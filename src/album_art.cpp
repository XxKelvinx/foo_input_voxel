// Covers of a .voxel for foobar2000: the pictures of the first track that has any (an album carries the same covers
// in every track), decoded from JPEG XL and handed over as PNG. Picture types as in ID3v2 / FLAC.
#include "fb2k_common.hpp"
#include "cover_png.hpp"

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

class album_art_voxel : public album_art_extractor_v2 {
public:
    bool is_our_path(const char*, const char* ext) override { return is_voxel_extension(ext); }
    GUID get_guid() override { return kInputGuid; }

    album_art_extractor_instance_ptr open(file_ptr hint, const char* path, abort_callback& abort) override {
        file_ptr f = hint;
        if (f.is_empty()) filesystem::g_open_read(f, path, abort);
        Index index;
        index_file(f, index, abort);
        const TrackEntry* with_covers = nullptr;
        for (const TrackEntry& t : index.tracks)
            if (!t.cover_packets.empty() || !t.covers.empty()) { with_covers = &t; break; }
        if (!with_covers) throw exception_album_art_not_found();

        FileSource src(f, abort);
        std::vector<c::Cover> covers;
        try { covers = read_covers(src, *with_covers); }
        catch (const std::runtime_error& e) { throw exception_io_data(pfc::string8("LX-VOXEL: ") + e.what()); }

        auto out = fb2k::service_new<album_art_extractor_instance_simple>();
        album_art_data_ptr first;
        for (const c::Cover& cv : covers) {
            abort.check();
            std::vector<uint8_t> png;
            std::string err;
            if (!jxl_to_png(cv.data.data(), cv.data.size(), png, err)) {
                FB2K_console_formatter() << "foo_input_voxel: cover " << unsigned(cv.index) << " of " << path << ": " << err.c_str();
                continue;
            }
            album_art_data_ptr data = album_art_data_impl::g_create(png.data(), png.size());
            if (first.is_empty()) first = data;
            const GUID* kind = art_kind(cv.picture_type);
            if (kind && !out->have_item(*kind)) out->set(*kind, data);
        }
        // a cover of type "other" still is the front cover when there is no explicit one
        if (!first.is_empty() && !out->have_item(album_art_ids::cover_front)) out->set(album_art_ids::cover_front, first);
        if (out->is_empty()) throw exception_album_art_not_found();
        return out;
    }
};

FB2K_SERVICE_FACTORY(album_art_voxel);

} // namespace

} // namespace fiv
