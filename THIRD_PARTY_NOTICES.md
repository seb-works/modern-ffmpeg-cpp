# Third-Party Notices & License Compliance (`modern-ffmpeg-cpp`)

This document clarifies the license boundary between **`modern-ffmpeg-cpp`** (source code) and the **third-party dynamic libraries** bundled in the official portable Windows x64 release archive (`modern-ffmpeg-cpp-<tag>-win64.zip`).

---

## 1. Project Source Code License

- **Project**: `modern-ffmpeg-cpp`
- **Copyright**: Copyright (c) 2026 `seb-works`
- **License**: **MIT License** (full text: [LICENSE](./LICENSE))
- **Scope**: Applies solely to the original C++20 source code, CMake scripts, tests, and documentation authored in this repository. It does **not** override the licenses of dynamically linked third-party libraries.

---

## 2. Bundled Third-Party Shared Libraries (Portable Win64 Release)

The portable Windows x64 release zip contains **8 third-party shared DLLs** (7 FFmpeg DLLs + 1 SDL3 DLL) under `bin/`. No FFmpeg CLI executables (`ffmpeg.exe`, `ffprobe.exe`, `ffplay.exe`) are bundled.

### 2.1 FFmpeg Shared Libraries (`LGPL-3.0-only`)

- **Bundled Files (`bin/`)**:
  - `avcodec-62.dll`
  - `avdevice-62.dll`
  - `avfilter-11.dll`
  - `avformat-62.dll`
  - `avutil-60.dll`
  - `swresample-6.dll`
  - `swscale-9.dll`
- **Copyright**: Copyright (c) FFmpeg developers and contributors (see upstream source `CREDITS` / `MAINTAINERS`).
- **License**: **GNU Lesser General Public License v3.0 (LGPL-3.0)**, which incorporates the **GNU General Public License v3.0 (GPL-3.0)** by reference.
  - Full LGPL-3.0 text: [licenses/LGPL-3.0.txt](./licenses/LGPL-3.0.txt)
  - Full GPL-3.0 text (required by LGPL-3.0 §4(b)): [licenses/GPL-3.0.txt](./licenses/GPL-3.0.txt)
- **Pinned Prebuilt Distribution**:
  - Provider: `BtbN/FFmpeg-Builds` (officially linked from `ffmpeg.org`, 2-year retained end-of-month build)
  - Release Tag: `autobuild-2026-11-30-12-45`
  - Archive: `ffmpeg-n8.1.3-1018-g945159fc5b-win64-lgpl-shared-8.1.zip`
  - URL: `https://github.com/BtbN/FFmpeg-Builds/releases/download/autobuild-2026-11-30-12-45/ffmpeg-n8.1.3-1018-g945159fc5b-win64-lgpl-shared-8.1.zip`
  - SHA-256: `ee25bbe9f737686b2184ff119cada3f3db3371e73d9a5839c63feaee84537d4e`
- **Corresponding Source & Build Scripts (LGPL-3.0 §4(d)(1) & §6)**:
  - **FFmpeg Source Code**: `https://git.ffmpeg.org/ffmpeg.git` (GitHub mirror: `https://github.com/FFmpeg/FFmpeg/tree/945159fc5ba05803b630b64bfe62ace6d50b85ad`)
    - Branch / Version: `release/8.1` (`n8.1.3-1018-g945159fc5b`)
    - Exact Commit SHA: `945159fc5ba05803b630b64bfe62ace6d50b85ad` (2026-11-29)
  - **Build Scripts & Dependency Recipes**: `https://github.com/BtbN/FFmpeg-Builds/tree/c749f2e6531ef8ff4b83c5babe7af739d5243aa6` (exact commit for tag `autobuild-2026-11-30-12-45`, recipes under `scripts.d/`)
  - **Verified Build Configuration** (extracted directly from `avutil-60.dll`):
    - Confirmed **`--enable-version3`** (LGPL-3.0), **NO `--enable-gpl`**, **NO `--enable-nonfree`**.
    - Explicitly disabled GPL/nonfree components include: `--disable-libx264 --disable-libx265 --disable-libxvid --disable-libxavs2 --disable-libdavs2 --disable-libdvdread --disable-libdvdnav --disable-libfdk-aac --disable-frei0r --disable-librubberband --disable-libvidstab --disable-avisynth`.
    - Full embedded configure flags:
      ```text
      --prefix=/ffbuild/prefix --pkg-config-flags=--static --pkg-config=pkg-config --cross-prefix=x86_64-w64-mingw32- --arch=x86_64 --target-os=mingw32 --enable-version3 --disable-debug --enable-shared --disable-static --disable-w32threads --enable-pthreads --enable-iconv --enable-zlib --enable-libxml2 --enable-libvmaf --enable-fontconfig --enable-libharfbuzz --enable-libfreetype --enable-libfribidi --enable-lcms2 --enable-vulkan --enable-libshaderc --enable-libdav1d --enable-libvorbis --enable-librav1e --enable-librsvg --disable-libxcb --disable-xlib --disable-libpulse --enable-gmp --enable-lzma --enable-liblcevc-dec --enable-opencl --enable-amf --enable-libaom --disable-avisynth --enable-chromaprint --disable-libdavs2 --disable-libdvdread --disable-libdvdnav --disable-libfdk-aac --enable-ffnvcodec --enable-cuda-llvm --disable-frei0r --enable-libgme --enable-libkvazaar --enable-libaribb24 --enable-libaribcaption --enable-libass --enable-libbluray --enable-libjxl --enable-libmp3lame --enable-libopus --enable-libplacebo --enable-librist --enable-libssh --enable-libtheora --enable-libvpx --enable-libwebp --enable-libzmq --enable-lv2 --enable-libvpl --enable-openal --enable-liboapv --enable-libopencore-amrnb --enable-libopencore-amrwb --enable-libopenh264 --enable-libopenjpeg --enable-libopenmpt --disable-librubberband --enable-schannel --enable-sdl2 --enable-libsnappy --enable-libsoxr --enable-libsrt --enable-libsvtav1 --enable-libtwolame --enable-libuavs3d --disable-libdrm --enable-vaapi --enable-vapoursynth --disable-libvidstab --enable-libvvenc --enable-whisper --disable-libx264 --disable-libx265 --disable-libxavs2 --disable-libxvid --enable-libzimg --disable-libzvbi --extra-cflags=-DLIBTWOLAME_STATIC --extra-cxxflags= --extra-libs=-lgomp --extra-ldflags=-pthread --extra-ldexeflags= --cc=x86_64-w64-mingw32-gcc --cxx=x86_64-w64-mingw32-g++ --ar=x86_64-w64-mingw32-gcc-ar --ranlib=x86_64-w64-mingw32-gcc-ranlib --nm=x86_64-w64-mingw32-gcc-nm --extra-version=20261130
      ```
- **User Relinking / DLL Replacement (LGPL-3.0 §4(d)(1))**:
  - All `modern-ffmpeg-cpp` executables dynamically link FFmpeg via shared DLLs (`avcodec-62.dll`, `avformat-62.dll`, `avutil-60.dll`, `swscale-9.dll`, `swresample-6.dll`, `avfilter-11.dll`, `avdevice-62.dll`).
  - End users may replace these DLLs in `bin/` with any ABI-compatible FFmpeg 8.1 shared build, or rebuild `modern-ffmpeg-cpp` from this MIT repository against their own FFmpeg build (`-DFFMPEG_DIR=...`).
- **Transitive Static Libraries Notice**:
  - The prebuilt `BtbN/FFmpeg-Builds` `lgpl-shared` DLLs statically incorporate numerous open-source codec/media libraries listed in the configure line above (see `scripts.d/` in `BtbN/FFmpeg-Builds` at commit `c749f2e6531ef8ff4b83c5babe7af739d5243aa6` for exact upstream repositories and versions).
  - If you redistribute FFmpeg in a commercial product, perform your own legal review of transitive third-party notices and codec patent obligations (e.g., H.264/AVC, HEVC, AAC), or build a minimal custom LGPL FFmpeg shared build containing only the codecs you require.

---

### 2.2 Simple DirectMedia Layer — SDL3 (`Zlib`)

- **Bundled File (`bin/`)**:
  - `SDL3.dll`
- **Copyright**: Copyright (C) 1997-2026 Sam Lantinga `<slouken@libsdl.org>`
- **License**: **zlib License** (full text: [licenses/SDL3-ZLIB.txt](./licenses/SDL3-ZLIB.txt))
- **Pinned Official Distribution**:
  - Release Tag: `release-3.4.22` (commit `4efb4a0d95e8187a77f2574d197e6843e483c5bf`)
  - Windows VC Devel Archive: `SDL3-devel-3.4.22-VC.zip`
    - URL: `https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-VC.zip`
    - SHA-256: `8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b`
  - Linux Source Archive (used by Ubuntu CI): `SDL3-3.4.22.tar.gz`
    - URL: `https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz`
    - SHA-256: `60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427`
  - Source Code: `https://github.com/libsdl-org/SDL/tree/release-3.4.22`

---

## 3. System Runtimes (Not Bundled)

- **Windows MSVC C/C++ Runtime & UCRT** (`vcruntime140.dll`, `msvcp140.dll`, Windows Universal CRT): Dynamically linked via MSVC `/MD` and **not bundled** inside the release archive. Provided by Windows / Microsoft Visual C++ Redistributable.
- **Linux System Libraries** (in source builds): Dynamically linked against the host OS packages (`libav*`, `glibc`, `libstdc++`, etc.).

---

## Appendix A. Transitive Static Libraries Inside Bundled `BtbN/FFmpeg-Builds` DLLs

The pinned `BtbN/FFmpeg-Builds` `lgpl-shared` DLLs (`autobuild-2026-11-30-12-45`, commit `c749f2e6531ef8ff4b83c5babe7af739d5243aa6`) are compiled with `--pkg-config-flags=--static`, embedding the external libraries enabled in the configure string above.

### A.1 Directly Enabled Libraries (Verified from `avutil-60.dll` `--enable-*` Flags)

| Category | Library / Flag | Typical Upstream License Family | Notes |
|---|---|---|---|
| **Core / Text / Font / Color** | `iconv` (`libiconv`) | LGPL-2.1+ | Character set conversion |
| | `zlib` | Zlib | Compression |
| | `lzma` (`xz`) | 0BSD / Public Domain | Compression |
| | `libxml2` | MIT | XML parsing (DASH/IMF) |
| | `fontconfig`, `libharfbuzz`, `lcms2` | MIT | Font discovery, text shaping, ICC color management |
| | `libfreetype` | FreeType License (FTL) / GPL-2.0 | LGPL-compatible under FTL |
| | `libfribidi`, `librsvg` | LGPL-2.1+ | BiDi text, SVG rendering |
| | `libass` | ISC | Subtitle rendering |
| | `libsnappy` | BSD-3-Clause | Fast compression |
| | `gmp` | LGPL-3.0+ / GPL-2.0+ | Requires `--enable-version3` (LGPL-3.0) |
| **Video Codecs & Processing** | `libdav1d`, `libaom`, `librav1e`, `libopenjpeg`, `libopenh264` | BSD-2-Clause | AV1 / JPEG2000 / H.264 |
| | `libvpx`, `libtheora`, `libwebp`, `libjxl`, `libkvazaar`, `liboapv`, `libuavs3d` | BSD-3-Clause | VP8/VP9, Theora, WebP, JPEG XL, HEVC, APV, AVS3 |
| | `libsvtav1`, `libvvenc`, `liblcevc-dec` | BSD-3-Clause Clear | AV1, VVC, LCEVC |
| | `libvmaf` | BSD-2-Clause-Patent | Perceptual video quality |
| | `libplacebo` | LGPL-2.1+ | GPU/color video processing |
| | `libshaderc` | Apache-2.0 | GLSL→SPIR-V shader compiler (LGPL-3.0 compatible) |
| | `libzimg` | WTFPL | Scaling / colorspace |
| **Audio Codecs & DSP** | `libopus`, `libvorbis`, `libopenmpt` | BSD-3-Clause | Opus, Vorbis, tracker audio |
| | `libmp3lame`, `libtwolame`, `libsoxr`, `libgme`, `openal` | LGPL-2.0+ / LGPL-2.1+ | MP3/MP2, resampling, game music, audio |
| | `libopencore-amrnb`, `libopencore-amrwb` | Apache-2.0 | AMR-NB/WB (requires `--enable-version3`) |
| | `chromaprint` | LGPL-2.1+ / MIT | Audio fingerprinting |
| | `lv2` (`lilv`) | ISC | Audio plugin host |
| | `whisper` (`whisper.cpp`) | MIT | Speech recognition filter |
| **Broadcast / Subtitle / Network** | `libaribb24` | LGPL-3.0+ | ARIB STD-B24 captions |
| | `libaribcaption` | MIT | ARIB caption decoder |
| | `libzvbi`, `libbluray`, `libssh` | LGPL-2.0+ / LGPL-2.1+ | Teletext, Blu-ray, SFTP/SSH |
| | `librist` | BSD-2-Clause | RIST transport |
| | `libsrt`, `libzmq` | MPL-2.0 | SRT transport, ZeroMQ |
| | `sdl2` | Zlib | FFmpeg `ffplay`/SDL2 output support (not used by `modern-ffmpeg-cpp`) |
| **HW / API Headers & Bridges** | `amf`, `ffnvcodec`, `libvpl` (`oneVPL`), `vaapi` | MIT | GPU codec interface headers/loaders |
| | `vulkan`, `opencl` | Apache-2.0 | GPU API headers/loaders |
| | `vapoursynth` | LGPL-2.1+ | Frame server interface |
| | `schannel` | Windows OS API | Native Windows TLS (no bundled OpenSSL needed for HTTPS) |

### A.2 Unverified / Indirect Items (Explicitly Distinguished)

- **Indirect transitive libraries** present in `BtbN/FFmpeg-Builds` `scripts.d/` at commit `c749f2e6531ef8ff4b83c5babe7af739d5243aa6` (such as `brotli`, `fftw3`, `libffi`, `libogg`, `libpng`, `libudfread`, `libunibreak`, `openssl`, `pcre2`, `pixman`, `xxhash`, `zstd`, and MinGW runtime helpers) may be statically linked as sub-dependencies of the libraries in A.1. **Exact per-library binary inclusion and exact upstream commit/version for every indirect sub-dependency have NOT been individually audited from symbol tables in this release.**
- **Individual verbatim copyright/license files** for the ~50+ transitive static libraries are **not** bundled inside the upstream `BtbN/FFmpeg-Builds` zip archive and have **not** been individually extracted into `licenses/`.
- **Recommendation for commercial redistribution**: Either audit and collect verbatim notices for every enabled sub-library from `https://github.com/BtbN/FFmpeg-Builds/tree/c749f2e6531ef8ff4b83c5babe7af739d5243aa6/scripts.d`, or build a minimal custom LGPL FFmpeg shared DLL with only the codecs your product requires.

