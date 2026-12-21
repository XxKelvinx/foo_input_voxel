# foo_input_voxel

A [foobar2000](https://www.foobar2000.org/) component for **LX-VOXEL** (`.voxel`) files: play them, edit their tags
and cover pictures, and convert music to `.voxel` with foobar2000's own Converter.
For 64-bit foobar2000 v2.x on Windows.

What it does:

- **Plays `.voxel` files**, including whole albums in one file. Every track of an album file shows up as its own
  playlist entry with its exact length, and the tracks play back to back without a gap.
- **Reads and writes tags**: TITLE, ARTIST, ALBUM, TRACKNUMBER, DATE, GENRE and any other field, and ReplayGain.
  Editing tags never touches the sound: the audio is copied bit for bit.
- **Shows the cover pictures** (front, back, disc, artist) and lets you **attach and remove pictures** in foobar2000.
- **Works with the foobar2000 Converter** in both directions: `.voxel` to anything foobar2000 can write, and any
  file to `.voxel` with tags and covers carried over.
- Shows codec, bitrate, sample rate and the LX-VOXEL version in *Properties → Details*. Seeking works everywhere.

## Contents

- [Install](#install)
- [Playing files](#playing-files)
- [Editing tags](#editing-tags)
- [Cover pictures](#cover-pictures)
- [Converting music to .voxel in foobar2000](#converting-music-to-voxel-in-foobar2000)
- [Converting .voxel to other formats](#converting-voxel-to-other-formats)
- [Troubleshooting](#troubleshooting)
- [Good to know](#good-to-know)
- [Build](#build)
- [Licence](#licence)

## Install

1. Download `foo_input_voxel.fb2k-component` from [Releases](../../releases/latest).
2. Double-click the file. foobar2000 opens and asks whether to install the component: click *Yes*.
   Or, inside foobar2000: *File → Preferences → Components*, click *Install...*, pick the file and click *OK*.
3. foobar2000 restarts. Done: `.voxel` files now open like any other music file.

To check that it is installed: *File → Preferences → Components* lists **LX-VOXEL decoder**.

**Update:** install the new `.fb2k-component` the same way; it replaces the old one.
**Remove:** *File → Preferences → Components*, right-click **LX-VOXEL decoder → Remove**, *OK*, restart.

## Playing files

Drag `.voxel` files or folders into foobar2000, or use *File → Open...* / *File → Add files...*. An album stored in
one `.voxel` file appears as several playlist entries, one per track. Album files and single-track files play the
same way; consecutive tracks follow each other without a gap.

## Editing tags

1. Select one or more tracks in the playlist.
2. Right-click → *Properties* (or press *Alt+Enter*).
3. Change any field in the *Metadata* tab. *+ add new* adds a field of your own.
4. Click *Apply* or *OK*.

Everything works as with FLAC or MP3: several tracks at once, *Tools* in the Properties dialog, mass tagging,
*Tagging → ...* in the right-click menu, and ReplayGain scans (*ReplayGain → Scan per-file track gain* and so on),
which are saved into the file.

- The sound is not touched. foobar2000 rewrites the small tag packets of the file and copies the audio bit for bit.
- In an album file, each track has its own tags; changing track 2 changes only track 2.
- Unicode works (äöü, 日本語, ...).
- Tags can be changed while the file is playing.
- Writing tags rewrites the whole file, so for a large album file it takes a moment.

Without foobar2000, `lxvoxel-mux` from the [LX-VOXEL release](https://github.com/XxKelvinx/LX-VOXEL/releases)
sets tags from the command line (`--tag KEY=VALUE`, an empty value removes the tag; write the result to a new file):

```
lxvoxel-mux -o out.voxel in.voxel --tag "TITLE=My Song" --tag "ARTIST=Someone" --tag "GENRE="
```

## Cover pictures

The covers of a `.voxel` file show wherever foobar2000 shows album art: the album art panel, *Properties →
Artwork*, the Converter and so on. Nothing else has to be installed.

**Attach or replace a picture:** right-click the track(s) → *Properties* → *Artwork* tab, click **+** next to
*Front Cover*, *Back Cover*, *Artist* and so on, pick the picture file and click *Apply* or *OK*.
**Remove a picture:** the **×** next to it in the same tab, then *Apply*.

- `.voxel` stores every picture as **JPEG XL**. The component converts what you attach:
  - **JPEG** is repacked through JPEG XL's lossless JPEG recompression. It is the same picture, typically 10 to 20 %
    smaller, and the original JPEG can be restored from it bit for bit.
  - **PNG** and **BMP** become lossless JPEG XL, pixel for pixel.
  - **JPEG XL** is stored as it is.
  - Anything else Windows can open (**WebP**, **GIF**, TIFF, ...) is converted to lossless JPEG XL as well.
- In an **album file**, the pictures belong to the whole album: attaching or removing a picture changes it for every
  track of that file.

## Converting music to .voxel in foobar2000

foobar2000's Converter can encode FLAC, WAV, MP3 or anything else it plays into `.voxel`, and it copies the tags and
cover pictures into the new files.

**One-time setup:**

1. Download `LX-VOXEL-...-win64.zip` from the [LX-VOXEL releases](https://github.com/XxKelvinx/LX-VOXEL/releases)
   and unpack it to a folder of its own, for example `C:\Tools\LX-VOXEL`. Keep all files together:
   `lxvoxel-enc.exe` needs the `.dll` files next to it.
2. In foobar2000, select a track, right-click → *Convert → ...*. The *Converter Setup* opens.
3. Click *Output format*, then *Add New*.
4. Set *Encoder* to **Custom** and fill in:

   | Field | Value |
   |---|---|
   | Encoder file | the full path of `lxvoxel-enc.exe`, e.g. `C:\Tools\LX-VOXEL\lxvoxel-enc.exe` |
   | Extension | `voxel` |
   | Parameters | `- --kbps 128 -o %d` |
   | Format is | lossy |
   | Highest BPS mode supported | 32-bit float |
   | Encoder name | `LX-VOXEL` |
   | Bitrate (kbps) | `128` |
   | Settings | `128 kbps` |

5. Click *OK*, then *Back*.
6. Under *Other*, keep **Transfer tags and attached pictures** switched on (it is on by default).
7. Optional: under *Destination*, choose the output folder and the file name pattern.
8. To keep the setup: in the *Converter Setup* overview, click *Save <<* and give it a name, e.g. `LX-VOXEL 128`.

**Converting:** select the tracks, right-click → *Convert →* your saved preset (or *Convert → ...* and *Convert*).

About the parameters:

- `128` is the bitrate in kbit/s, any whole number from 16 up. Make one preset per bitrate you use.
- Add `--exact-fbr` (`- --kbps 128 --exact-fbr -o %d`) to hit the bitrate exactly; without it the encoder needs one
  pass and lands near the target.
- `-` means "read the audio from foobar2000" and `-o %d` "write to the file foobar2000 asks for". **Keep the `-o`**:
  without it the encoder writes no `.voxel` file when it reads from foobar2000.
- Every other encoder option works here too (`--mono`, `--stereo`, ...); `lxvoxel-enc --help` lists them.

A preset for album files is not needed: the Converter writes one `.voxel` per track. `lxvoxel-mux` joins tracks
into one gapless album file afterwards if you want that:
`lxvoxel-mux -o album.voxel --name "My Album" 01.voxel 02.voxel 03.voxel`.

## Converting .voxel to other formats

Select `.voxel` tracks → right-click → *Convert* and pick any output format (FLAC, MP3, Opus, ...). Tags and covers
are transferred as with any other source format. Album files are converted track by track.

## Troubleshooting

| Problem | What to do |
|---|---|
| `.voxel` files are not added, or foobar2000 says *Unsupported format* | Check *File → Preferences → Components* for **LX-VOXEL decoder**. If it is missing, install the component again. |
| A file plays only up to a point | The file is cut off or damaged. Everything up to the damage plays; *View → Console* says where the track ended. |
| Tags or pictures are not saved | The file may be read-only, on a read-only drive, or open in another program that blocks writing. *View → Console* shows the reason. |
| The Converter creates no `.voxel` file | Check that *Parameters* contains `-o %d`, that *Encoder file* points to `lxvoxel-enc.exe`, and that its `.dll` files are next to it. |
| The Converter reports an encoder error | The bitrate must be a whole number of at least 16. To see the encoder's own message, run `lxvoxel-enc --help` and the same parameters in a terminal. |
| An attached picture is refused | The picture format cannot be read. Save it as JPEG or PNG first. |

## Good to know

- **Seeking:** a track is decoded from its start into memory, much faster than real time, and playback reads from
  there. Seeking ahead of what has been decoded waits for it, a fraction of a second at most for normal tracks.
  Memory use is about 23 MB per minute of the current track, freed when the track ends.
- **Album files and covers:** foobar2000 asks for the pictures of a file, not of one track in it, so every track of
  an album file shows the same covers.
- **Older files** (LX-VOXEL v0.64 and earlier) play as usual. When you edit their tags or pictures, they are saved in
  the current file layout; the audio stays the same.
- One track decodes at a time per foobar2000 process (the LX-VOXEL decoder has process-wide state). Scans of many
  files at once (ReplayGain, Converter) still work, they just wait for each other.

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
submodules is in `third_party/libjxl`; the component uses its decoder (covers to PNG for foobar2000) and its encoder
with lossless JPEG recompression (pictures attached in foobar2000). LX-VOXEL comes in as the git submodule
`external/LX-VOXEL` (version 0.65.2 or newer; earlier versions do not build with MSVC).

`cmake --build build --config Release --target voxel_decode_test` builds a small test program that decodes a `.voxel`
through the component's own code path without foobar2000 (raw float32 output, the same as `lxvoxel-dec IN OUT.raw`).

## Licence

The component's own code: MIT (see [LICENSE](LICENSE)). The LX-VOXEL decoder is under the
[LX-VOXEL Source License](https://github.com/XxKelvinx/LX-VOXEL/blob/main/LICENSE), libjxl under the BSD licence
(with highway, brotli and skcms). The licence texts are in the `licenses` folder of the `.fb2k-component`.
The foobar2000 SDK is © Peter Pawlowski and not part of this repository.
