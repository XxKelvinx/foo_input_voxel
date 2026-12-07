// Test of the component's own decode path without foobar2000: indexes a .voxel the way the input does, decodes every
// track (or one) with TrackDecoder, and writes the tracks back to back as raw float32 (interleaved stereo, 48 kHz),
// the same layout as `lxvoxel-dec IN.voxel OUT.raw`. Also writes the covers as PNG.
//   voxel_decode_test IN.voxel OUT.raw [--covers DIR] [--seek TRACK SECONDS]
#include "../src/cover_png.hpp"
#include "../src/track_decoder.hpp"
#include "../src/voxel_index.hpp"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>

namespace {

struct StdSource : fiv::Source {
    std::ifstream f;
    uint64_t n = 0;
    explicit StdSource(const char* path) : f(path, std::ios::binary) {
        if (!f) throw std::runtime_error("cannot open input");
        f.seekg(0, std::ios::end); n = uint64_t(f.tellg());
    }
    uint64_t size() override { return n; }
    void read(uint64_t off, void* dst, size_t len) override {
        f.seekg(std::streamoff(off));
        f.read(static_cast<char*>(dst), std::streamsize(len));
        if (size_t(f.gcount()) != len) throw std::runtime_error("short read");
    }
};

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: voxel_decode_test IN.voxel OUT.raw [--covers DIR] [--seek TRACK SECONDS]\n"); return 2; }
    std::string covers_dir;
    int seek_track = -1; double seek_sec = 0;
    for (int i = 3; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--covers") && i + 1 < argc) covers_dir = argv[++i];
        else if (!std::strcmp(argv[i], "--seek") && i + 2 < argc) { seek_track = std::atoi(argv[++i]); seek_sec = std::atof(argv[++i]); }
    }
    try {
        StdSource src(argv[1]);
        fiv::Index idx;
        fiv::build_index(src, idx, [] {});
        std::FILE* out = std::fopen(argv[2], "wb");
        if (!out) throw std::runtime_error("cannot write output");
        std::printf("stream '%s', %zu track(s)\n", idx.stream.name.c_str(), idx.tracks.size());
        for (size_t t = 0; t < idx.tracks.size(); ++t) {
            const fiv::TrackEntry& e = idx.tracks[t];
            std::printf("track %zu: %llu samples, %u bit/s, %zu audio packets, %zu covers%s\n", t + 1,
                (unsigned long long)e.info.samples, e.info.bitrate,
                e.in_memory ? e.frames.size() : e.audio_packets.size(),
                e.in_memory ? e.covers.size() : e.cover_packets.size(), e.in_memory ? " (whole-file reader)" : "");
            for (const auto& tag : e.info.tags) std::printf("  %s=%s\n", tag.key.c_str(), tag.value.c_str());
            if (!covers_dir.empty()) {
                auto covers = fiv::read_covers(src, e);
                for (const auto& c : covers) {
                    std::vector<uint8_t> png; std::string err;
                    if (!fiv::jxl_to_png(c.data.data(), c.data.size(), png, err)) { std::printf("  cover %u: %s\n", c.index, err.c_str()); continue; }
                    const std::string name = covers_dir + "/track" + std::to_string(t + 1) + "_cover" + std::to_string(c.index) + ".png";
                    std::FILE* pf = std::fopen(name.c_str(), "wb");
                    if (pf) { std::fwrite(png.data(), 1, png.size(), pf); std::fclose(pf); }
                    std::printf("  cover %u type %u -> %s (%zu bytes)\n", c.index, c.picture_type, name.c_str(), png.size());
                }
            }
            fiv::TrackDecoder dec;
            std::string err;
            if (!dec.start(e.info, fiv::read_frames(src, e, [] {}), err)) throw std::runtime_error(err);
            const uint64_t total = std::min<uint64_t>(e.info.samples, dec.samples());
            uint64_t pos = 0;
            if (int(t) + 1 == seek_track) pos = std::min<uint64_t>(uint64_t(seek_sec * 48000.0 + 0.5), total);
            while (pos < total) {
                const uint64_t want = std::min<uint64_t>(pos + 4096, total);
                while (dec.ready() < want && !dec.done()) dec.wait_ready(want, 50);
                const uint64_t have = std::min(dec.ready(), total);
                if (have <= pos) {
                    if (pos == 0) throw std::runtime_error("decode failed: " + dec.error());
                    std::printf("  track ends early at sample %llu: %s\n", (unsigned long long)pos, dec.error().c_str());
                    break;
                }
                const uint64_t n = std::min<uint64_t>(have - pos, 4096);
                std::fwrite(dec.pcm() + pos * dec.channels(), sizeof(float), size_t(n * dec.channels()), out);
                pos += n;
            }
        }
        std::fclose(out);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return 0;
}
