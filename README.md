# huz-c62tool

Utility tools for c62emu.

This repository builds the following executables:

- `imageconv` — image conversion tool
- `audioconv` — audio conversion tool
- `movieconv` — movie conversion tool (requires ffmpeg, see below)
- `cdmake` — CD Emulator (CDEM.INF → CDEM.CDE) builder, restored from the available documents
- `imageviewer` — image/audio viewer (SDL2 + DirectX11)

## Build Requirements

- [MSYS2](https://www.msys2.org/) UCRT64 environment
- CMake 3.16+
- A C++17-capable compiler (tested with MSYS2 UCRT64 GCC toolchain)

### MSYS2 packages

```bash
pacman -S mingw-w64-ucrt-x86_64-cmake
pacman -S mingw-w64-ucrt-x86_64-toolchain
pacman -S mingw-w64-ucrt-x86_64-SDL2
pacman -S mingw-w64-ucrt-x86_64-libsamplerate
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
mkdir build && cd build
cmake -G "MinGW Makefiles" ..
cmake --build . --config Release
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
- `imageviewer` dynamically links SDL2. **`SDL2.dll` must be placed
  alongside the executable** (already copied into `bin/` as part of
  the build in this repository's setup).
- `libsamplerate` and `argtable3` are statically linked.
- DirectX11 headers and import libraries (required to build
  `imageviewer`) are provided by the `mingw-w64-ucrt-x86_64-toolchain`
  package — no separate install needed, but the toolchain package is
  a **required** dependency for compilation, not just for the base
  compiler.

## License

This project is licensed under the **GNU General Public License v3.0
(GPLv3)**. See [`LICENSE`](./LICENSE) for the full text.

This project uses several third-party libraries under their own
licenses (LGPL, BSD, zlib, etc.). See
[`THIRD_PARTY_LICENSES.txt`](./THIRD_PARTY_LICENSES.txt) for full
details, including notes on static/dynamic linking and LGPL
compliance for `libsamplerate`.
