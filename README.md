# foo_input_voxel

A [foobar2000](https://www.foobar2000.org/) component that plays **LX-VOXEL** (`.voxel`) files.
64-bit foobar2000 v2.x on Windows.

- **Albums, gapless.** A `.voxel` can hold a whole album or playlist. Every track shows up as its own playlist entry
  (subsong) with its exact length, and the tracks play back to back without a gap.
- **Tags.** All tags of the file (TITLE, ARTIST, ALBUM, TRACKNUMBER, DATE, GENRE, ... and any other key), and
  ReplayGain (REPLAYGAIN_TRACK_GAIN / _PEAK, REPLAYGAIN_ALBUM_GAIN / _PEAK) as foobar2000's ReplayGain values.
- **Info.** Codec, bitrate, sample rate, channels and the LX-VOXEL bitstream version in *Properties → Details*.
- **Covers.** `.voxel` stores its pictures as JPEG XL. The component decodes them with a built-in libjxl and hands
  them to foobar2000 as PNG, so they show without any JPEG XL codec installed (front, back, disc, artist).
- **Seeking** works everywhere in a track.

## Install

1. Download `foo_input_voxel.fb2k-component` from [Releases](../../releases).
2. Double-click it (foobar2000 asks to install it), or in foobar2000: *File → Preferences → Components →
   Install...*, pick the file, click *OK* and let foobar2000 restart.

## Notes

- **How seeking works.** The LX-VOXEL decoder decodes a track from its start into memory, much faster than real
  time, and playback reads from there. A seek jumps inside that buffer; a position the decoder has not reached yet is
  waited for (a fraction of a second at most for normal tracks). Memory use is about 23 MB per minute of the
  current track, freed when the track ends.
- **Covers of an album file.** foobar2000 asks for the pictures of a file, not of a single track in it, so every
  track of a `.voxel` album shows the covers of the first track that has any (an album normally carries the same
  covers in every track).
- **Damaged files.** A cut-off or damaged file plays up to the damage; the foobar2000 console says where a track
  ended early.
- **Read-only.** Tags are read, never written.
- One track decodes at a time per foobar2000 process (the LX-VOXEL decoder has process-wide state); scans of many
  files at once (ReplayGain, converter) still work, they just wait for each other.

## Build

Needs Visual Studio 2022 (or its Build Tools) with the C++ workload, and CMake 3.21 or newer.

```
git clone --recursive https://github.com/XxKelvinx/foo_input_voxel.git
cd foo_input_voxel
```

1. Download the foobar2000 SDK from <https://www.foobar2000.org/SDK> (tested with `SDK-2026-12-03.7z`) and unpack it
   into `third_party/foobar2000-sdk` (so that `third_party/foobar2000-sdk/foobar2000/SDK/foobar2000.h` exists).
2. Build:

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

The result is `build/foo_input_voxel.fb2k-component`. libjxl 0.11.1 is downloaded by CMake unless a copy with its
submodules is in `third_party/libjxl`. LX-VOXEL comes in as the git submodule `external/LX-VOXEL` (version 0.65.2 or
newer; earlier versions do not build with MSVC).

`cmake --build build --config Release --target voxel_decode_test` builds a small test program that decodes a `.voxel`
through the component's own code path without foobar2000 (raw float32 output, the same as `lxvoxel-dec IN OUT.raw`).

## Licence

The component's own code: MIT (see [LICENSE](LICENSE)). The LX-VOXEL decoder is under the
[LX-VOXEL Source License](https://github.com/XxKelvinx/LX-VOXEL/blob/main/LICENSE), libjxl under the BSD licence
(with highway, brotli and skcms). The licence texts are in the `licenses` folder of the `.fb2k-component`.
The foobar2000 SDK is © Peter Pawlowski and not part of this repository.
