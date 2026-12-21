// A JPEG XL cover of a .voxel as a PNG file in memory (libjxl decodes, Windows Imaging Component writes the PNG),
// so foobar2000 can show it without a JPEG XL codec of its own.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace fiv {

bool jxl_to_png(const uint8_t* jxl, size_t bytes, std::vector<uint8_t>& png, std::string& err);
bool image_to_png(const uint8_t* p, size_t n, std::vector<uint8_t>& png, std::string& err);

} // namespace fiv
