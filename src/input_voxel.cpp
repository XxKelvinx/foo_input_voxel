// The .voxel input: every track of the container is a subsong (an album plays gaplessly track after track), with its
// exact length, tags, ReplayGain and bitrate. Tags are written by rewriting the container (rewrite.cpp): the audio
// packets are copied bit for bit, so editing tags never touches the sound.
#include "fb2k_common.hpp"
#include "track_decoder.hpp"
#include "rewrite.hpp"

#include "bitstream/format.hpp"

#include <cstring>
#include <map>
#include <memory>

namespace fiv {

namespace c = lxvoxel::container;

namespace {

constexpr size_t kChunkFrames = 4096;
constexpr int kWaitSliceMs = 50;

// "LX-VOXEL 0.48" from the LX header in the track setup
pfc::string8 bitstream_version(const c::TrackInfo& info) {
    std::vector<uint8_t> h, inf, ps;
    if (!c::split_setup(info.setup, h, inf, ps) || h.size() != sizeof(vox_beta::Header)) return "";
    vox_beta::Header hd{};
    std::memcpy(&hd, h.data(), sizeof hd);
    pfc::string8 s;
    s << hd.major << "." << hd.minor;
    return s;
}

bool header_flags(const c::TrackInfo& info, uint16_t& flags) {
    std::vector<uint8_t> h, inf, ps;
    if (!c::split_setup(info.setup, h, inf, ps) || h.size() != sizeof(vox_beta::Header)) return false;
    vox_beta::Header hd{};
    std::memcpy(&hd, h.data(), sizeof hd);
    flags = hd.flags;
    return true;
}

} // namespace

class input_voxel : public input_stubs {
public:
    void open(file::ptr hint, const char* path, t_input_open_reason reason, abort_callback& abort) {
        m_file = hint;
        m_path = path;
        input_open_file_helper(m_file, path, reason, abort);
        index_file(m_file, m_index, abort);
    }

    unsigned get_subsong_count() { return unsigned(m_index.tracks.size()); }
    t_uint32 get_subsong(unsigned index) { return index; }

    void get_info(t_uint32 subsong, file_info& info, abort_callback&) {
        const TrackEntry& t = track(subsong);
        const c::TrackInfo& ti = t.info;
        const uint32_t rate = ti.sample_rate ? ti.sample_rate : 48000;
        info.set_length(audio_math::samples_to_time(ti.samples, rate));
        info.info_set_int("samplerate", rate);
        info.info_set_int("channels", 2);   // LX-VOXEL always decodes to stereo (a mono core is upmixed)
        info.info_set("codec", "LX-VOXEL");
        info.info_set("encoding", "lossy");
        const pfc::string8 bs = bitstream_version(ti);
        if (!bs.is_empty()) info.info_set("codec_profile", pfc::string8("bitstream ") + bs);
        uint16_t flags = 0;
        if (header_flags(ti, flags)) {
            pfc::string8 tool;
            if (flags & 0x0800) tool = "mono core";
            std::vector<uint8_t> h, inf, ps;
            if (c::split_setup(ti.setup, h, inf, ps)) {
                if (!ps.empty()) tool << (tool.is_empty() ? "" : " + ") << "PS";
                if (!inf.empty()) tool << (tool.is_empty() ? "" : " + ") << "INF";
            }
            if (!tool.is_empty()) info.info_set("tool", tool);
        }
        // bitrate: the audio of the track (as the encoder counts it), else from the payload sizes
        uint64_t bps = ti.bitrate;
        if (!bps && ti.samples) bps = uint64_t(double(ti.audio_bytes) * 8.0 * rate / double(ti.samples) + 0.5);
        if (bps) info.info_set_bitrate((bps + 500) / 1000);
        if (m_index.tracks.size() > 1) {
            info.info_set_int("voxel_track", subsong + 1);
            info.info_set_int("voxel_tracks", m_index.tracks.size());
        }
        if (!m_index.stream.name.empty()) info.info_set("voxel_stream_name", m_index.stream.name.c_str());

        replaygain_info rg = replaygain_info_invalid;
        for (const c::Tag& tag : ti.tags) {
            if (tag.key.empty()) continue;
            if (rg.set_from_meta(tag.key.c_str(), tag.value.c_str())) continue;
            info.meta_add(tag.key.c_str(), tag.value.c_str());
        }
        info.set_replaygain(rg);
    }

    t_filestats2 get_stats2(uint32_t f, abort_callback& abort) { return m_file->get_stats2_(f, abort); }
    t_filestats get_file_stats(abort_callback& abort) { return m_file->get_stats(abort); }

    void decode_initialize(t_uint32 subsong, unsigned, abort_callback& abort) {
        const TrackEntry& t = track(subsong);
        FileSource src(m_file, abort);
        std::vector<std::vector<uint8_t>> frames;
        try {
            frames = read_frames(src, t, [&] { abort.check(); });
        } catch (const std::runtime_error& e) {
            throw exception_io_data(pfc::string8("LX-VOXEL: ") + e.what());
        }
        m_decoder = std::make_unique<TrackDecoder>();
        std::string err;
        if (!m_decoder->start(t.info, std::move(frames), err)) {
            m_decoder.reset();
            throw exception_io_data(pfc::string8("LX-VOXEL: ") + err.c_str());
        }
        m_rate = t.info.sample_rate ? t.info.sample_rate : 48000;
        m_total = std::min<uint64_t>(t.info.samples, m_decoder->samples());
        m_pos = 0;
        m_reported = false;
    }

    bool decode_run(audio_chunk& chunk, abort_callback& abort) {
        if (!m_decoder || m_pos >= m_total) return false;
        const uint64_t want = std::min<uint64_t>(m_pos + kChunkFrames, m_total);
        uint64_t have = m_decoder->ready();
        while (have < want && !m_decoder->done()) {
            abort.check();
            have = m_decoder->wait_ready(want, kWaitSliceMs);
        }
        have = std::min(m_decoder->ready(), m_total);
        if (have <= m_pos) {
            if (m_decoder->failed()) {
                // a damaged or cut file: what could be decoded has been played; nothing at all is an error
                if (m_pos == 0) throw exception_io_data(pfc::string8("LX-VOXEL: ") + m_decoder->error().c_str());
                if (!m_reported) {
                    m_reported = true;
                    FB2K_console_formatter() << "foo_input_voxel: track ends early at " << pfc::format_time_ex(double(m_pos) / m_rate, 3)
                        << " (" << m_decoder->error().c_str() << "): " << m_path;
                }
            }
            return false;
        }
        const uint64_t n = std::min<uint64_t>(have - m_pos, kChunkFrames);
        const unsigned nch = m_decoder->channels();
        chunk.set_data_32(m_decoder->pcm() + size_t(m_pos) * nch, size_t(n), nch, m_rate);
        m_pos += n;
        return true;
    }

    // The decoder runs from the start of the track into memory; a seek moves the read position, and a position not
    // decoded yet is waited for in decode_run().
    void decode_seek(double seconds, abort_callback&) {
        if (!m_decoder) throw exception_io_data();
        uint64_t target = audio_math::time_to_samples(seconds, m_rate);
        m_pos = std::min(target, m_total);
    }
    bool decode_can_seek() { return true; }

    // Tag editing: the new tags of every changed track are collected and written in one go by retag_commit().
    void retag_set_info(t_uint32 subsong, const file_info& info, abort_callback&) {
        track(subsong);
        m_pending[subsong] = tags_from_info(info);
    }
    void retag_commit(abort_callback& abort) {
        if (m_pending.empty()) return;
        rewrite_file(m_file, [&](lxvoxel::container::File& f) {
            for (const auto& [subsong, tags] : m_pending)
                if (subsong < f.tracks.size()) f.tracks[subsong].info.tags = tags;
        }, abort);
        m_pending.clear();
        index_file(m_file, m_index, abort);
    }
    void remove_tags(abort_callback& abort) {
        m_pending.clear();
        rewrite_file(m_file, [](lxvoxel::container::File& f) {
            for (auto& t : f.tracks) t.info.tags.clear();
        }, abort);
        index_file(m_file, m_index, abort);
    }

    static bool g_is_our_content_type(const char* type) { return stricmp_utf8(type, "audio/x-voxel") == 0; }
    static bool g_is_our_path(const char*, const char* ext) { return is_voxel_extension(ext); }
    static const char* g_get_name() { return "LX-VOXEL decoder"; }
    static GUID g_get_guid() { return kInputGuid; }

private:
    const TrackEntry& track(t_uint32 subsong) const {
        if (subsong >= m_index.tracks.size()) throw exception_io_data("LX-VOXEL: no such track in the file");
        return m_index.tracks[subsong];
    }

    file::ptr m_file;
    Index m_index;
    std::unique_ptr<TrackDecoder> m_decoder;
    uint32_t m_rate = 48000;
    uint64_t m_total = 0, m_pos = 0;
    pfc::string8 m_path;
    bool m_reported = false;
    std::map<t_uint32, std::vector<lxvoxel::container::Tag>> m_pending;
};

static input_factory_t<input_voxel> g_input_voxel_factory;

} // namespace fiv

DECLARE_FILE_TYPE("LX-VOXEL files", "*.VOXEL");
