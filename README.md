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
| **huz-c62tool** | Image, audio and movie converters, and the CD image builder | GPLv3 or later |

To play or to write a game, start from [huz-c62env](https://github.com/nekonekotaiyaki/huz-c62env): its `make_huz.sh` collects the output of every repository into one `huz/` folder that is ready to use.

## Contents

This repository builds the following executables:

- `imageconv` — image conversion tool
- `audioconv` — audio conversion tool
- `movieconv` — movie conversion tool (requires ffmpeg, see below)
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

Other tools (`imageconv`, `audioconv`, `cdmake`, `imageviewer`) do not require
ffmpeg.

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
