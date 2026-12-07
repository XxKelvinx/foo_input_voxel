#include "track_decoder.hpp"

#include "bitstream/format.hpp"
#include "decoder/decoder_core.hpp"
#include "metadata/metadata.hpp"

#include <windows.h>

#include <chrono>
#include <cstring>
#include <istream>
#include <stdexcept>
#include <streambuf>

namespace fiv {

namespace c = lxvoxel::container;

namespace {

// the LX decoder has process-wide state (INF control): one decode at a time
std::mutex& lx_lock() { static std::mutex m; return m; }

constexpr SIZE_T kDecoderStack = SIZE_T(256) << 20;   // reserved, committed only as used

// header, then the superframes one by one; stops at the next superframe boundary once aborted
struct FrameBuf : std::streambuf {
    const std::vector<uint8_t>& header;
    const std::vector<std::vector<uint8_t>>& frames;
    const std::atomic<bool>& abort;
    size_t next = 0;
    bool header_done = false;
    FrameBuf(const std::vector<uint8_t>& h, const std::vector<std::vector<uint8_t>>& f, const std::atomic<bool>& a)
        : header(h), frames(f), abort(a) {}
    int_type underflow() override {
        while (gptr() >= egptr()) {
            if (abort.load(std::memory_order_relaxed)) return traits_type::eof();
            const std::vector<uint8_t>* cur = nullptr;
            if (!header_done) { header_done = true; cur = &header; }
            else if (next < frames.size()) cur = &frames[next++];
            else return traits_type::eof();
            char* p = const_cast<char*>(reinterpret_cast<const char*>(cur->data()));
            setg(p, p, p + cur->size());
        }
        return traits_type::to_int_type(*gptr());
    }
};

} // namespace

struct TrackDecoder::State { lxvoxel::DecodedAudio audio; };

TrackDecoder::TrackDecoder() = default;

TrackDecoder::~TrackDecoder() {
    abort();
    if (thread_) {
        WaitForSingleObject(static_cast<HANDLE>(thread_), INFINITE);
        CloseHandle(static_cast<HANDLE>(thread_));
    }
}

void TrackDecoder::abort() {
    abort_.store(true);
    cv_.notify_all();
}

std::string TrackDecoder::error() const { std::lock_guard<std::mutex> l(mu_); return error_; }

uint64_t TrackDecoder::wait_ready(uint64_t n, int ms) const {
    std::unique_lock<std::mutex> l(mu_);
    cv_.wait_for(l, std::chrono::milliseconds(ms), [&] { return ready() >= n || done(); });
    return ready();
}

bool TrackDecoder::start(const c::TrackInfo& info, std::vector<std::vector<uint8_t>> frames, std::string& err) {
    if (info.codec != c::CODEC_LX) { err = "codec " + std::to_string(info.codec) + " is not LX-VOXEL"; return false; }
    if (!c::split_setup(info.setup, header_, ext_inf_, ext_ps_) || header_.size() != sizeof(vox_beta::Header)) {
        err = "bad LX setup";
        return false;
    }
    vox_beta::Header h{};
    std::memcpy(&h, header_.data(), sizeof h);
    if (h.magic != vox_beta::MAGIC || h.major != vox_beta::MAJOR || (h.minor != vox_beta::MINOR && h.minor != 47)) {
        err = "LX-VOXEL bitstream " + std::to_string(h.major) + "." + std::to_string(h.minor)
            + " is not supported by this decoder (" + std::to_string(vox_beta::MAJOR) + "." + std::to_string(vox_beta::MINOR) + ")";
        return false;
    }
    samples_ = h.total_samples_per_channel;
    frames_ = std::move(frames);
    state_ = std::make_unique<State>();
    HANDLE th = CreateThread(nullptr, kDecoderStack, &TrackDecoder::thread_main, this, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    if (!th) { err = "cannot start the decoder thread"; return false; }
    thread_ = th;
    return true;
}

unsigned long __stdcall TrackDecoder::thread_main(void* self) {
    static_cast<TrackDecoder*>(self)->run();
    return 0;
}

void TrackDecoder::run() {
    auto& a = state_->audio;
    try {
        std::lock_guard<std::mutex> one(lx_lock());
        if (abort_.load()) throw std::runtime_error("aborted");
        FrameBuf buf(header_, frames_, abort_);
        std::istream in(&buf);
        a.progress = [&](uint64_t n) {
            if (!pcm_.load(std::memory_order_relaxed)) {
                channels_.store(a.channels ? a.channels : 2, std::memory_order_release);
                pcm_.store(a.pcm.data(), std::memory_order_release);
            }
            { std::lock_guard<std::mutex> l(mu_); ready_.store(n, std::memory_order_release); }
            cv_.notify_all();
        };
        lxvoxel::metadata::Metadata setup;
        setup.ext_inf = ext_inf_;
        setup.ext_ps = ext_ps_;
        lxvoxel::decode_stream_setup(in, a, setup);
        if (a.samples_per_channel != samples_ || ready() < samples_) throw std::runtime_error("stream ended early");
    } catch (const std::exception& e) {
        std::lock_guard<std::mutex> l(mu_);
        error_ = abort_.load() ? "aborted" : e.what();
        failed_.store(true);
    } catch (...) {
        std::lock_guard<std::mutex> l(mu_);
        error_ = "decoder error";
        failed_.store(true);
    }
    // the superframes are no longer needed; the PCM stays until the decoder is destroyed
    frames_.clear();
    frames_.shrink_to_fit();
    { std::lock_guard<std::mutex> l(mu_); done_.store(true, std::memory_order_release); }
    cv_.notify_all();
}

} // namespace fiv
