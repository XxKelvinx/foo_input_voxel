// Shared between the input and the album art reader: the foobar2000 file behind fiv::Source, and the index of a file.
#pragma once
#include <foobar2000/SDK/foobar2000.h>

#include "voxel_index.hpp"

#include <stdexcept>

namespace fiv {

class FileSource : public Source {
public:
    FileSource(file::ptr f, abort_callback& abort) : file_(std::move(f)), abort_(abort) {}
    uint64_t size() override {
        const t_filesize s = file_->get_size(abort_);
        if (s == filesize_invalid) throw exception_io_object_not_seekable();
        return s;
    }
    void read(uint64_t offset, void* dst, size_t n) override {
        file_->seek(offset, abort_);
        file_->read_object(dst, n, abort_);
    }
    void check() { abort_.check(); }
private:
    file::ptr file_;
    abort_callback& abort_;
};

// LX-VOXEL errors become foobar2000's "unsupported format or corrupted file" with the reason
inline void index_file(file::ptr f, Index& out, abort_callback& abort) {
    FileSource src(f, abort);
    try {
        build_index(src, out, [&] { abort.check(); });
    } catch (const std::runtime_error& e) {
        throw exception_io_data(pfc::string8("LX-VOXEL: ") + e.what());
    }
}

inline bool is_voxel_extension(const char* ext) { return ext && stricmp_utf8(ext, "voxel") == 0; }

// GUID of the input (album art reader refers to it)
constexpr GUID kInputGuid = {0x6e2b9a51, 0x3c47, 0x4d8e, {0x9f, 0x12, 0x58, 0xa4, 0xc7, 0x0e, 0x3b, 0x91}};
constexpr GUID kAlbumArtGuid = {0x0b7d3e64, 0x92a1, 0x4f5c, {0xa8, 0x6b, 0x1d, 0xe2, 0x47, 0x93, 0xc5, 0x08}};

} // namespace fiv
