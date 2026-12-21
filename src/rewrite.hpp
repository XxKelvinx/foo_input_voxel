// Writing a .voxel: tags and covers are changed by rewriting the whole container (the audio packets are copied as
// they are, bit for bit). Files in the old layout (LX-VOXEL v0.64 and earlier) come out in the container layout.
#pragma once
#include <foobar2000/SDK/foobar2000.h>

#include "container/container.hpp"

#include <functional>
#include <vector>

namespace fiv {

// Reads the whole file, lets `edit` change it and writes it back in place. The tracks are numbered as the input
// shows them (subsongs). Throws foobar2000 I/O exceptions.
void rewrite_file(file::ptr f, const std::function<void(lxvoxel::container::File&)>& edit, abort_callback& abort);

// The tags of a foobar2000 file_info as .voxel tags (Vorbis-comment keys in upper case, one entry per value,
// ReplayGain as REPLAYGAIN_*).
std::vector<lxvoxel::container::Tag> tags_from_info(const file_info& info);

} // namespace fiv
