// Index of a .voxel file: the tracks of the container with their information, tags and where their cover and audio
// packets are in the file. Only the small packets (stream, track, cover headers) are read; the audio is read when a
// track is decoded. Damaged files and files in the old layout (LX-VOXEL v0.64 and earlier) are read whole and parsed
// by LX-VOXEL itself.
#pragma once
#include "container/container.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace fiv {

// Random access to the file (foobar2000's file object behind it). read() reads exactly n bytes or throws.
struct Source {
    virtual ~Source() = default;
    virtual uint64_t size() = 0;
    virtual void read(uint64_t offset, void* dst, size_t n) = 0;
};

struct Span { uint64_t offset = 0; uint32_t bytes = 0; };   // payload of a packet (its CRC-32 follows)

struct TrackEntry {
    lxvoxel::container::TrackInfo info;
    std::vector<Span> cover_packets;    // COVER payloads in the file
    std::vector<Span> audio_packets;    // AUDIO payloads in the file (LX superframes)
    // whole-file fallback: covers and superframes already in memory (then the spans are empty)
    std::vector<lxvoxel::container::Cover> covers;
    std::vector<std::vector<uint8_t>> frames;
    bool in_memory = false;
};

struct Index {
    lxvoxel::container::StreamInfo stream;
    std::vector<TrackEntry> tracks;
};

// Throws std::runtime_error when the file is not a usable .voxel. `check` is called now and then (abort).
void build_index(Source& src, Index& out, const std::function<void()>& check);

// The superframes of a track (payload CRCs checked) and its covers.
std::vector<std::vector<uint8_t>> read_frames(Source& src, const TrackEntry& t, const std::function<void()>& check);
std::vector<lxvoxel::container::Cover> read_covers(Source& src, const TrackEntry& t);

} // namespace fiv
