// One track of a .voxel decoded on its own thread into memory (interleaved float32, 48 kHz). The LX decoder writes
// the whole track into one buffer and reports how much of it is final; the reader takes samples from there as soon
// as they are ready. Seeking is a jump inside that buffer: a position the decoder has not reached yet is waited for
// (the decoder always runs from the start of the track, much faster than real time).
//
// The decode runs on a thread with a 256 MiB stack reservation (the LX decoder keeps large arrays on the stack; the
// host's threads have 1 MiB), and one track decodes at a time per process (the LX decoder has process-wide state).
#pragma once
#include "container/container.hpp"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace fiv {

class TrackDecoder {
public:
    TrackDecoder();
    ~TrackDecoder();
    TrackDecoder(const TrackDecoder&) = delete;
    TrackDecoder& operator=(const TrackDecoder&) = delete;

    // frames: the superframes of the track in order
    bool start(const lxvoxel::container::TrackInfo& info, std::vector<std::vector<uint8_t>> frames, std::string& err);
    void abort();

    uint64_t samples() const { return samples_; }          // exact length of the track
    unsigned channels() const { return channels_.load(std::memory_order_acquire); }
    uint64_t ready() const { return ready_.load(std::memory_order_acquire); }
    const float* pcm() const { return pcm_.load(std::memory_order_acquire); }
    bool done() const { return done_.load(std::memory_order_acquire); }
    bool failed() const { return failed_.load(std::memory_order_acquire); }
    std::string error() const;
    // until ready() >= n, the end of the decode, or ms milliseconds
    uint64_t wait_ready(uint64_t n, int ms) const;

private:
    struct State;
    static unsigned long __stdcall thread_main(void* self);
    void run();

    std::vector<uint8_t> header_, ext_inf_, ext_ps_;
    std::vector<std::vector<uint8_t>> frames_;
    uint64_t samples_ = 0;
    void* thread_ = nullptr;
    std::unique_ptr<State> state_;
    mutable std::mutex mu_;
    mutable std::condition_variable cv_;
    std::string error_;
    std::atomic<bool> abort_{false}, done_{false}, failed_{false};
    std::atomic<uint64_t> ready_{0};
    std::atomic<unsigned> channels_{2};
    std::atomic<const float*> pcm_{nullptr};
};

} // namespace fiv
