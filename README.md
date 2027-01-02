# huz-c62tool

[日本語](./README_jp.md)

Utility tools for Huz on HuC62 chipset Emulation System.

This is an unofficial project made by fans. It is not affiliated with, endorsed by, or supported by the rights holders of the original hardware and software. Company and product names belong to their respective owners. No original ROM, SDK binary or manual is included.

## Repositories
| Repository | Contents | License |
|---|---|---|
| [huz-c62emu](https://github.com/nekonekotaiyaki/huz-c62emu) | The emulator, `huz` | GPLv3 or later |
| [huz-c62manip](https://github.com/nekonekotaiyaki/huz-c62manip) | GUI application for settings and launching | GPLv3 or later |
| [huz-c62env](https://github.com/nekonekotaiyaki/huz-c62env) | ROMs, configuration templates, and `make_huz.sh`, which collects everything | GPLv3 or later |
| [huz-c62dev](https://github.com/nekonekotaiyaki/huz-c62dev) | Development tools (compiler, assembler, linker, debugger) | GPLv3 or later |
| [huz-c62sdk](https://github.com/nekonekotaiyaki/huz-c62sdk) | Libraries, headers and sample games that go into your game | zlib |
| **huz-c62tool** | Image, audio, movie and 3D model converters, and the CD image builder | GPLv3 or later |

To play or to write a game, start from [huz-c62env](https://github.com/nekonekotaiyaki/huz-c62env): its `make_huz.sh` collects the output of every repository into one `huz/` folder that is ready to use.

## Contents

This repository builds the following executables:

- `imageconv` — image conversion tool
- `audioconv` — audio conversion tool
- `movieconv` — movie conversion tool (requires ffmpeg, see below)
- `modelconv` — 3D model converter (glTF `.glb` → `.amdl` and `.amot` for HuC6273)
- `cdmake` — CD Emulator (CDEM.INF → CDEM.CDE) builder, restored from the available documents
- `imageviewer` — image/audio viewer (SDL2 + DirectX11). The transparent color is shown in its original color so that it stands out. For HuC6273 pictures, the K key switches it to transparent

## Build Requirements

- [MSYS2](https://www.msys2.org/) UCRT64 environment
- CMake 3.16+
- A C++17-capable compiler (tested with MSYS2 UCRT64 GCC toolchain)

### MSYS2 packages

```bash
pacman -S mingw-w64-ucrt-x86_64-cmake
pacman -S mingw-w64-ucrt-x86_64-ninja
pacman -S mingw-w64-ucrt-x86_64-toolchain
pacman -S mingw-w64-ucrt-x86_64-SDL2
pacman -S mingw-w64-ucrt-x86_64-libsamplerate
pacman -S mingw-w64-ucrt-x86_64-directxmath
```

`argtable3` is vendored: its source is compiled directly as part of
this project and statically linked (no separate package install
required).

### Runtime requirement: ffmpeg (movieconv only)

`movieconv` invokes `ffmpeg` as an external process at runtime. ffmpeg
is **not bundled** with this project. You must install it separately
and make sure `ffmpeg` is available on your `PATH`.

- Download: https://ffmpeg.org/download.html

Other tools (`imageconv`, `audioconv`, `modelconv`, `cdmake`, `imageviewer`) do
not require ffmpeg.

## Building

```bash
cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -B build
cmake --build build
```

Executables are output to the `bin/` directory.

### Making a bootable CD (cdmake)

`cdmake --regist REGIST.BIN` writes the registration block. Put it at the head
of the data track, followed by the information block (`INFO.BIN`) and the
program.

```ini
[data.track2]
mode = 1
	info:regist.bin
	prog:info.bin
	prog:program.bin
```

The contents are original to this project and free to use. The BIOS ROM of
huz-c62env boots only CDs that contain it.

### Converting a 3D model (modelconv)

```bash
modelconv model.glb
```

This writes `model.amdl` and the pictures stored in the model (`model_0.png`
and so on). The input is a binary glTF file (`.glb`), exported from Blender or
similar. Turn compression off when you export.

- Triangles are split into parts by bone and material, and joined into triangle
  strips. HuC6273 cannot change the matrix in the middle of a strip, so each
  vertex follows the one bone that pulls it most.
- Triangles shared by two or more bones, such as those at a knee, are kept apart.
  They are stored in the coordinates of one of the bones, and the player moves
  only the vertices of the other bones with the CPU. No gaps open next to the
  parts. The number of these vertices is shown when you convert.
- Each part is a ready-made list of HuC6273 commands. Put it in the texture
  memory and run it as a macro. There is no end word (`0xBEEF`).
- Pictures can be up to 256x256. A texture that repeats inside one triangle is
  not supported.
- Pictures are only taken out as they are. Convert them to BMP, then to `.apic`
  with `imageconv`.
- Each animation becomes one `.amot`. Animations in other files can be added with
  `--motion=walk.glb`, as many as you like. Bones are matched by name.
- Keys are removed while the error stays small. `--error=0.002` sets the allowed
  error in meters.
- `--bones=24` reduces the bones to that number. All motions are examined, and the
  bones whose merging into their parents causes the least error go first. This means
  fewer matrices, smaller motion data and fewer shared triangles. Use
  `--keep=RightHand` for bones that must stay, such as hands that hold things.
- Animated scale and morph targets are not converted.

Contents of `.amdl` (all numbers are little-endian):

| Order | Contents |
|---|---|
| Header (16 bytes) | type (25), 0, number of bones, number of materials, number of parts, number of shared-triangle parts (2 bytes each), number of bytes that follow (4 bytes) |
| Scale (8 bytes) | length of 1.0 in vertex coordinates (4 bytes, 1 m = 65536), place of the bone names (4 bytes, counted in bytes from the top of the file) |
| Bones (24 bytes each) | parent (2 bytes, -1 if none), name (2 bytes, counted in bytes from the place of the names), rotation from the parent (quaternion x y z w, 2 bytes each, 1.0 = 32767), position from the parent (x y z, 4 bytes each, 1 m = 65536). A parent always comes first |
| Materials (8 bytes each) | picture number (2 bytes, 0xFFFF if none), 0 (2 bytes), color (R G B A, 1 byte each) |
| Parts (12 bytes each) | bone, material (2 bytes each), start and length of the commands (4 bytes each, counted in 2-byte words) |
| Commands | triangle strips. `u v x y z nx ny nz` with a picture, `x y z nx ny nz` without one. Coordinates are seen from the bone |
| Shared triangles | only if there are any. See the next table. Starts on a 4-byte boundary |
| Names | bone names (UTF-8), each ended by 0 |

Contents of the shared triangles:

| Order | Contents |
|---|---|
| Header (8 bytes) | number of vertices to move, number of groups (2 bytes each), total length of the commands (4 bytes, counted in 2-byte words, up to 65535) |
| Parts (12 bytes each) | same as the parts above |
| Groups (8 bytes each) | bone of the part, bone the vertices follow, number of vertices, 0 (2 bytes each) |
| Vertices (12 bytes each) | `x y z nx ny nz` (2 bytes each), seen from the bone they follow, in the order of the groups |
| Commands | same as the commands above. Vertices to move hold their values in the rest pose |
| Places | for each vertex, the number of places, then that many positions of `x`, counted in 2-byte words from the top of the commands (2 bytes each) |

Move each vertex from the bone it follows to the bone of the part, write
`x y z nx ny nz` at its places, and the part can be drawn like any other. The
length of 1.0 is chosen so that the coordinates never overflow, however the
joints bend.

Contents of `.amot` (time is in 1/60 second):

| Order | Contents |
|---|---|
| Header (16 bytes) | type (24), 0, number of moving bones, length (2 bytes each), number of rotation keys, number of bytes that follow (4 bytes each) |
| Index (16 bytes each) | bone, number of rotation keys, number of position keys, 0 (2 bytes each), first rotation key, first position key (4 bytes each) |
| Rotation keys (12 bytes each) | time, reciprocal of the time to the next key (1.0 = 32768, 0 for the last key), rotation from the parent (quaternion x y z w, 1.0 = 32767) (2 bytes each) |
| Position keys (16 bytes each) | time, reciprocal of the time to the next key (2 bytes each), position from the parent (x y z, 4 bytes each, 1 m = 65536). Starts on a 4-byte boundary |

Between two keys, use `a + (b - a) * (now - time of a) * reciprocal`. No division
is needed. Rotations are mixed in the same way and do not have to be normalized:
the keys are placed with that error taken into account.

### Linking notes

- All executables are statically linked (`-static -static-libgcc
  -static-libstdc++`), so no MSYS2/mingw runtime DLLs are required at
  runtime.
- `SDL2`, `libsamplerate` and `argtable3` are also statically linked, so
  no DLLs need to be placed alongside the executables.
- DirectX11 headers and import libraries (required to build
  `imageviewer`) are provided by the `mingw-w64-ucrt-x86_64-toolchain`
  package — no separate install needed, but the toolchain package is
  a **required** dependency for compilation, not just for the base
  compiler.

## License

GNU General Public License v3.0 or later (GPL-3.0-or-later). You may use this under the terms of version 3, or, at your option, any later version. It comes with no warranty.
See [`LICENSE`](./LICENSE) for the full text.

This project uses several third-party libraries under their own
licenses (BSD, zlib, etc.). See
[`THIRD_PARTY_LICENSES.txt`](./THIRD_PARTY_LICENSES.txt) for full
details.

(C)2026 Huz Project
