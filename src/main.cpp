#include <foobar2000/SDK/foobar2000.h>

#include "lxvoxel/version.h"

#define FIV_STR2(x) #x
#define FIV_STR(x) FIV_STR2(x)

DECLARE_COMPONENT_VERSION(
    "LX-VOXEL Decoder",
    FOO_INPUT_VOXEL_VERSION,
    "Plays LX-VOXEL (.voxel) files: single tracks and whole albums (every track a subsong, gapless), "
    "with tags, ReplayGain and JPEG XL covers.\n\n"
    "LX-VOXEL decoder " LXVOXEL_VERSION_STRING " (bitstream " FIV_STR(LXVOXEL_BITSTREAM_MAJOR) "." FIV_STR(LXVOXEL_BITSTREAM_MINOR) "), libjxl 0.11.1.\n"
    "https://github.com/XxKelvinx/foo_input_voxel\n"
    "https://github.com/XxKelvinx/LX-VOXEL\n\n"
    "Component code: MIT License. The LX-VOXEL decoder inside is under the LX-VOXEL Source License; "
    "libjxl under the BSD License. Built with the foobar2000 SDK (c) Peter Pawlowski.");

VALIDATE_COMPONENT_FILENAME("foo_input_voxel.dll");
