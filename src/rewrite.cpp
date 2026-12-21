#include "rewrite.hpp"
#include "fb2k_common.hpp"

#include "container/lx_track.hpp"

#include <cctype>

namespace fiv {

namespace c = lxvoxel::container;

namespace {

std::string upper(const char* s) {
    std::string r(s ? s : "");
    for (char& ch : r) if (ch >= 'a' && ch <= 'z') ch = char(ch - 'a' + 'A');
    return r;
}

} // namespace

void rewrite_file(file::ptr f, const std::function<void(c::File&)>& edit, abort_callback& abort) {
    FileSource src(f, abort);
    const uint64_t n = src.size();
    if (n > (uint64_t(1) << 32)) throw exception_io_data("LX-VOXEL: file too large to rewrite");
    std::vector<uint8_t> all(static_cast<size_t>(n));
    if (n) src.read(0, all.data(), all.size());

    c::File file; std::string err;
    if (!c::load_any(all.data(), all.size(), file, err)) throw exception_io_data(pfc::string8("LX-VOXEL: ") + err.c_str());
    // the same tracks the input lists (a track of which nothing survived is not a subsong)
    std::vector<c::Track> kept;
    for (auto& t : file.tracks) if (!t.frames.empty()) kept.push_back(std::move(t));
    file.tracks = std::move(kept);
    if (file.tracks.empty()) throw exception_io_data("LX-VOXEL: no track to write");
    all.clear(); all.shrink_to_fit();

    edit(file);
    abort.check();
    const std::vector<uint8_t> out = c::write(file);

    f->seek(0, abort);
    f->write_object(out.data(), out.size(), abort);
    f->set_eof(abort);
    f->flushFileBuffers_(abort);
}

std::vector<c::Tag> tags_from_info(const file_info& info) {
    std::vector<c::Tag> tags;
    for (t_size i = 0, n = info.meta_get_count(); i < n; ++i) {
        const std::string key = upper(info.meta_enum_name(i));
        if (key.empty()) continue;
        for (t_size j = 0, m = info.meta_enum_value_count(i); j < m; ++j)
            tags.push_back({key, info.meta_enum_value(i, j)});
    }
    info.get_replaygain().for_each([&](const char* name, const char* value) {
        if (name && value && *value) tags.push_back({upper(name), value});
    });
    return tags;
}

} // namespace fiv
