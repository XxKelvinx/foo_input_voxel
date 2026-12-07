#include "voxel_index.hpp"

#include "container/lx_track.hpp"

#include <stdexcept>

namespace fiv {

namespace c = lxvoxel::container;

namespace {

uint32_t rd32(const uint8_t* p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }
uint16_t rd16(const uint8_t* p) { return uint16_t(p[0] | (p[1] << 8)); }

std::vector<uint8_t> read_payload(Source& src, const Span& s) {
    std::vector<uint8_t> v(size_t(s.bytes) + 4);
    src.read(s.offset, v.data(), v.size());
    if (rd32(v.data() + s.bytes) != c::crc32(v.data(), s.bytes)) throw std::runtime_error("damaged packet (CRC)");
    v.resize(s.bytes);
    return v;
}

// The whole file through LX-VOXEL's own reader: damaged containers (it resynchronises) and the old file layout.
void index_whole_file(Source& src, Index& out) {
    const uint64_t n = src.size();
    if (n > (uint64_t(1) << 32)) throw std::runtime_error("file too large");
    std::vector<uint8_t> all(static_cast<size_t>(n));
    if (n) src.read(0, all.data(), all.size());
    c::File f; std::string err;
    if (!c::load_any(all.data(), all.size(), f, err)) throw std::runtime_error(err);
    out = Index{};
    out.stream = f.stream;
    for (auto& t : f.tracks) {
        if (t.frames.empty()) continue;   // nothing of it survived
        TrackEntry e;
        e.info = std::move(t.info);
        e.covers = std::move(t.covers);
        e.frames = std::move(t.frames);
        e.in_memory = true;
        out.tracks.push_back(std::move(e));
    }
}

// Packet by packet with the headers only; false on anything unusual (then the whole-file reader takes over).
bool index_packets(Source& src, Index& out, const std::function<void()>& check) {
    out = Index{};
    const uint64_t size = src.size();
    uint64_t pos = 0;
    TrackEntry* cur = nullptr;
    uint16_t expect = 0;
    bool ended = false;
    unsigned since_check = 0;
    while (pos + c::OVERHEAD <= size) {
        if (++since_check == 256) { since_check = 0; check(); }
        uint8_t h[c::HEADER_BYTES];
        src.read(pos, h, sizeof h);
        const uint8_t type = h[4];
        const uint32_t n = rd32(h + 8);
        const bool ok = rd32(h) == c::SYNC && rd16(h + 12) == uint16_t(c::crc32(h, 12)) && rd16(h + 14) == 0
            && n <= (type == c::AUDIO ? c::MAX_AUDIO_PAYLOAD : c::MAX_PAYLOAD) && pos + c::OVERHEAD + n <= size;
        if (!ok) return false;
        const Span span{pos + c::HEADER_BYTES, n};
        const uint16_t seq = rd16(h + 6);
        pos += c::OVERHEAD + uint64_t(n);
        switch (type) {
        case c::STREAM:
            if (!c::decode(read_payload(src, span), out.stream)) return false;
            break;
        case c::TRACK: {
            TrackEntry e;
            if (!c::decode(read_payload(src, span), e.info)) return false;
            out.tracks.push_back(std::move(e));
            cur = &out.tracks.back();
            expect = uint16_t(seq + 1);
            break;
        }
        case c::COVER:
        case c::AUDIO:
        case c::TRACK_END:
            if (!cur || seq != expect) return false;
            expect = uint16_t(seq + 1);
            if (type == c::COVER) cur->cover_packets.push_back(span);
            else if (type == c::AUDIO) cur->audio_packets.push_back(span);
            else {
                if (cur->audio_packets.size() != cur->info.packets) return false;
                cur = nullptr;
            }
            break;
        case c::END:
            ended = true;
            pos = size;
            break;
        default:
            return false;
        }
    }
    // a file cut short inside a track: the whole-file reader keeps what is left of it
    (void)ended;
    return !cur && !out.tracks.empty();
}

} // namespace

void build_index(Source& src, Index& out, const std::function<void()>& check) {
    uint8_t magic[4] = {};
    if (src.size() < 4) throw std::runtime_error("not a .voxel file (too short)");
    src.read(0, magic, 4);
    if (rd32(magic) == c::SYNC && index_packets(src, out, check)) return;
    check();
    index_whole_file(src, out);
}

std::vector<std::vector<uint8_t>> read_frames(Source& src, const TrackEntry& t, const std::function<void()>& check) {
    if (t.in_memory) return t.frames;
    std::vector<std::vector<uint8_t>> frames;
    frames.reserve(t.audio_packets.size());
    // neighbouring packets in one read: payload, its CRC and the next header follow each other
    size_t i = 0;
    while (i < t.audio_packets.size()) {
        check();
        size_t j = i + 1;
        uint64_t end = t.audio_packets[i].offset + t.audio_packets[i].bytes + 4;
        while (j < t.audio_packets.size() && end - t.audio_packets[i].offset < (4u << 20)
               && t.audio_packets[j].offset == end + c::HEADER_BYTES) {
            end = t.audio_packets[j].offset + t.audio_packets[j].bytes + 4;
            ++j;
        }
        const uint64_t base = t.audio_packets[i].offset;
        std::vector<uint8_t> block(size_t(end - base));
        src.read(base, block.data(), block.size());
        for (size_t k = i; k < j; ++k) {
            const Span& s = t.audio_packets[k];
            const uint8_t* p = block.data() + (s.offset - base);
            // damaged packet: the track plays up to here (the decoder needs the superframes without a gap)
            if (rd32(p + s.bytes) != c::crc32(p, s.bytes)) return frames;
            frames.emplace_back(p, p + s.bytes);
        }
        i = j;
    }
    return frames;
}

std::vector<c::Cover> read_covers(Source& src, const TrackEntry& t) {
    if (t.in_memory) return t.covers;
    std::vector<c::Cover> covers;
    for (const Span& s : t.cover_packets) {
        c::Cover cv;
        if (c::decode(read_payload(src, s), cv)) covers.push_back(std::move(cv));
    }
    return covers;
}

} // namespace fiv
