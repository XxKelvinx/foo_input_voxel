// Covers of a .voxel for foobar2000.
// Reading: the pictures of the first track that has any (an album carries the same covers in every track), decoded
// from JPEG XL and handed over as PNG. Picture types as in ID3v2 / FLAC.
// Editing (Attach image / Remove in foobar2000): the .voxel stores JPEG XL only, as lxvoxel-enc and lxvoxel-mux do:
// a JPEG through libjxl's lossless JPEG recompression (the original JPEG can be restored bit for bit), PNG and BMP
// coded losslessly, JPEG XL as it is, and any other picture Windows can read (WebP, GIF, ...) through a lossless PNG.
// The new set of covers goes to every track of the file; the audio is copied bit for bit (rewrite.cpp).
#include "fb2k_common.hpp"
#include "cover_png.hpp"
#include "rewrite.hpp"

#include "container/cover.hpp"

#include <algorithm>

namespace fiv {

namespace c = lxvoxel::container;

namespace {

const GUID* art_kind(uint8_t picture_type) {
    switch (picture_type) {
    case 3: return &album_art_ids::cover_front;
    case 4: return &album_art_ids::cover_back;
    case 6: return &album_art_ids::disc;
    case 7: case 8: return &album_art_ids::artist;
    case 1: case 2: return &album_art_ids::icon;
    default: return nullptr;
    }
}

int picture_type_of(const GUID& what) {
    if (what == album_art_ids::cover_front) return 3;
    if (what == album_art_ids::cover_back) return 4;
    if (what == album_art_ids::disc) return 6;
    if (what == album_art_ids::artist) return 8;
    if (what == album_art_ids::icon) return 1;
    return -1;
}

bool has_type(const std::vector<c::Cover>& covers, uint8_t type) {
    return std::any_of(covers.begin(), covers.end(), [&](const c::Cover& cv) { return cv.picture_type == type; });
}

// The cover foobar2000 sees for `what`: the first picture of that type; for the front cover, a picture of type
// "other" when there is no explicit front cover.
const c::Cover* find_cover(const std::vector<c::Cover>& covers, const GUID& what) {
    for (const c::Cover& cv : covers) {
        const GUID* kind = art_kind(cv.picture_type);
        if (kind && *kind == what) return &cv;
    }
    if (what == album_art_ids::cover_front && !covers.empty() && !has_type(covers, 3)) return &covers.front();
    return nullptr;
}

album_art_data_ptr to_art(const c::Cover& cv, const char* path) {
    std::vector<uint8_t> png;
    std::string err;
    if (!jxl_to_png(cv.data.data(), cv.data.size(), png, err)) {
        FB2K_console_formatter() << "foo_input_voxel: cover " << unsigned(cv.index) << " of " << path << ": " << err.c_str();
        return nullptr;
    }
    return album_art_data_impl::g_create(png.data(), png.size());
}

std::vector<c::Cover> load_covers(file_ptr f, abort_callback& abort) {
    Index index;
    index_file(f, index, abort);
    for (const TrackEntry& t : index.tracks) {
        if (t.cover_packets.empty() && t.covers.empty()) continue;
        FileSource src(f, abort);
        try { return read_covers(src, t); }
        catch (const std::runtime_error& e) { throw exception_io_data(pfc::string8("LX-VOXEL: ") + e.what()); }
    }
    return {};
}

class art_reader : public album_art_extractor_instance {
public:
    art_reader(std::vector<c::Cover> covers, const char* path) : m_covers(std::move(covers)), m_path(path) {}
    album_art_data_ptr query(const GUID& what, abort_callback& abort) override {
        abort.check();
        const c::Cover* cv = find_cover(m_covers, what);
        if (!cv) throw exception_album_art_not_found();
        album_art_data_ptr data = to_art(*cv, m_path);
        if (data.is_empty()) throw exception_album_art_not_found();
        return data;
    }
private:
    std::vector<c::Cover> m_covers;
    pfc::string8 m_path;
};

class album_art_voxel : public album_art_extractor_v2 {
public:
    bool is_our_path(const char*, const char* ext) override { return is_voxel_extension(ext); }
    GUID get_guid() override { return kInputGuid; }

    album_art_extractor_instance_ptr open(file_ptr hint, const char* path, abort_callback& abort) override {
        file_ptr f = hint;
        if (f.is_empty()) filesystem::g_open_read(f, path, abort);
        std::vector<c::Cover> covers = load_covers(f, abort);
        if (covers.empty()) throw exception_album_art_not_found();
        return new service_impl_t<art_reader>(std::move(covers), path);
    }
};

class art_editor : public album_art_editor_instance_v2 {
public:
    art_editor(file_ptr f, std::vector<c::Cover> covers, const char* path)
        : m_file(std::move(f)), m_covers(std::move(covers)), m_path(path) {}

    album_art_data_ptr query(const GUID& what, abort_callback& abort) override {
        abort.check();
        const c::Cover* cv = find_cover(m_covers, what);
        if (!cv) throw exception_album_art_not_found();
        album_art_data_ptr data = to_art(*cv, m_path);
        if (data.is_empty()) throw exception_album_art_not_found();
        return data;
    }

    void set(const GUID& what, album_art_data_ptr data, abort_callback& abort) override {
        const int type = picture_type_of(what);
        if (type < 0) throw exception_album_art_unsupported_entry();
        abort.check();
        std::vector<uint8_t> in(static_cast<const uint8_t*>(data->get_ptr()),
                                static_cast<const uint8_t*>(data->get_ptr()) + data->get_size());
        c::Cover cv;
        std::string err;
        if (c::img::detect(in.data(), in.size()) == c::img::SRC_UNKNOWN) {
            std::vector<uint8_t> png;   // WebP, GIF, ...: through a lossless PNG
            if (!image_to_png(in.data(), in.size(), png, err)) throw exception_io_unsupported_format(pfc::string8("LX-VOXEL cover: ") + err.c_str());
            in = std::move(png);
        }
        if (!c::img::to_jxl(in, c::img::T_JXL_LOSSLESS, 0.0, cv, err))
            throw exception_io_data(pfc::string8("LX-VOXEL cover: ") + err.c_str());
        cv.picture_type = uint8_t(type);
        drop(what);
        // front cover first, the others in the order they come
        if (type == 3) m_covers.insert(m_covers.begin(), std::move(cv));
        else m_covers.push_back(std::move(cv));
        m_changed = true;
    }

    void remove(const GUID& what) override { if (drop(what)) m_changed = true; }
    void remove_all() override { if (!m_covers.empty()) { m_covers.clear(); m_changed = true; } }

    void commit(abort_callback& abort) override {
        if (!m_changed) return;
        for (size_t i = 0; i < m_covers.size(); ++i) m_covers[i].index = uint8_t(i);
        if (m_covers.size() > 255) m_covers.resize(255);
        rewrite_file(m_file, [&](c::File& f) {
            for (auto& t : f.tracks) t.covers = m_covers;
        }, abort);
        m_changed = false;
    }

private:
    // removes the pictures foobar2000 shows for `what` (for the front cover also a picture of type "other" that
    // stood in for it)
    bool drop(const GUID& what) {
        const size_t before = m_covers.size();
        const bool explicit_front = has_type(m_covers, 3);
        m_covers.erase(std::remove_if(m_covers.begin(), m_covers.end(), [&](const c::Cover& cv) {
            const GUID* kind = art_kind(cv.picture_type);
            if (kind && *kind == what) return true;
            return what == album_art_ids::cover_front && !explicit_front && !art_kind(cv.picture_type);
        }), m_covers.end());
        return m_covers.size() != before;
    }

    file_ptr m_file;
    std::vector<c::Cover> m_covers;
    pfc::string8 m_path;
    bool m_changed = false;
};

class album_art_voxel_editor : public album_art_editor_v2 {
public:
    bool is_our_path(const char*, const char* ext) override { return is_voxel_extension(ext); }
    GUID get_guid() override { return kInputGuid; }

    album_art_editor_instance_ptr open(file_ptr hint, const char* path, abort_callback& abort) override {
        file_ptr f = hint;
        if (f.is_empty()) filesystem::g_open(f, path, filesystem::open_mode_write_existing, abort);
        std::vector<c::Cover> covers = load_covers(f, abort);
        return new service_impl_t<art_editor>(f, std::move(covers), path);
    }
};

FB2K_SERVICE_FACTORY(album_art_voxel);
FB2K_SERVICE_FACTORY(album_art_voxel_editor);

} // namespace

} // namespace fiv
