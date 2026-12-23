# Release Notes — `modern-ffmpeg-cpp v0.2.3`

> **Release Date**: 2026-12-24 · **Branch**: `release/v0.2.3` · **Tag**: `v0.2.3`

## Highlights

1. **Transparent Hardware Decode Failure Diagnostics (`hw_attempts`)**
   - Added `mff::domain::HwInitAttempt` (`backend`, `stage`, `error_code`, `reason`) to `DecodeStats`, `PlaybackStreamMeta`, and `PlaybackSummary`.
   - `FfmpegVideoDecoder` and `FfmpegPlaybackSource` no longer silently skip failed HW candidates: every failed stage (`hw_config`, `hwdevice_ctx_create`, `parameters_to_context`, `hw_device_ref`, `avcodec_open2`) records its FFmpeg error code and `av_strerror` reason.
   - `02b_hw_decode` and `02a_video_decode_png` emit `hw_attempts[]` in `--json` mode and `[hw-diag]` lines on `stderr` whenever falling back to `SW (cpu)` or running with `--verbose`.
2. **Explicit HW Device Selection & FFmpeg `av_log` Control**
   - Added `--hw-device <path-or-index>` (e.g. `/dev/dri/renderD128` on Linux VAAPI or `"0"` on CUDA) forwarded to `av_hwdevice_ctx_create()`.
   - Added `--verbose` and `--ffmpeg-log <quiet|panic|fatal|error|warning|info|verbose|debug|trace>` powered by zero-FFmpeg-header `mff/adapters/ffmpeg/ffmpeg_logging.hpp` across `02a`, `02b`, `04`, `06`, and `07`.
   - Enriched unsupported codec and `sws_getContext` failure exceptions with codec name/ID, dimensions, and pixel format names.
3. **Complete-Beginner Getting Started Guide & Doc Sync**
   - Added [`docs/GETTING-STARTED.md`](./GETTING-STARTED.md) (English Part A + Korean Part B): Windows/Linux/macOS setup, 5-second synthetic test video command, first 4 runs, and direct links to the FFmpeg implementation files.
   - Fixed missing `libavfilter-dev` in Linux `apt install` commands in [`README.md`](../README.md) and [`README.ko.md`](../README.ko.md).
   - Cleaned up stale version/roadmap drift in [`llms.txt`](../llms.txt) and [`docs/DESIGN-AND-IMPLEMENTATION.md`](./DESIGN-AND-IMPLEMENTATION.md).

---

## Choosing This Version

- **Portable Win64 binary (no compiler)**: download `modern-ffmpeg-cpp-v0.2.3-win64.zip` from this release.
- **Version branch (hotfixes only)**:
  ```bash
  git clone -b release/v0.2.3 https://github.com/seb-works/modern-ffmpeg-cpp.git
  ```
- **Exact immutable tag**:
  ```bash
  git clone --branch v0.2.3 --depth 1 https://github.com/seb-works/modern-ffmpeg-cpp.git
  ```

---

## Bundled Third-Party Notices & Corresponding Source

- **`modern-ffmpeg-cpp` source code**: MIT License (`LICENSE` / `LICENSE-MIT.txt`, Copyright (c) 2026 `seb-works`).
- **FFmpeg shared DLLs** (`avcodec-62.dll`, `avdevice-62.dll`, `avfilter-11.dll`, `avformat-62.dll`, `avutil-60.dll`, `swresample-6.dll`, `swscale-9.dll`):
  - License: **GNU LGPL v3.0** (`licenses/LGPL-3.0.txt` + `licenses/GPL-3.0.txt`, built with `--enable-version3`, no `--enable-gpl`, no `--enable-nonfree`).
  - Pinned package: `ffmpeg-n8.1.3-1018-g945159fc5b-win64-lgpl-shared-8.1.zip` (`BtbN/FFmpeg-Builds` tag `autobuild-2026-11-30-12-45`)
  - Archive SHA-256: `ee25bbe9f737686b2184ff119cada3f3db3371e73d9a5839c63feaee84537d4e`
  - **Corresponding Source (FFmpeg `release/8.1`)**: `https://github.com/FFmpeg/FFmpeg/tree/945159fc5ba05803b630b64bfe62ace6d50b85ad`
  - **Build Scripts & Recipes (`BtbN/FFmpeg-Builds`)**: `https://github.com/BtbN/FFmpeg-Builds/tree/c749f2e6531ef8ff4b83c5babe7af739d5243aa6`
  - Dynamically linked and user-replaceable per LGPL-3.0 §4(d)(1).
- **SDL3** (`SDL3.dll`):
  - License: **zlib License** (`licenses/SDL3-ZLIB.txt`)
  - Pinned package: `SDL3-devel-3.4.22-VC.zip` (`libsdl-org/SDL` tag `release-3.4.22`)
  - Archive SHA-256: `8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b`
  - Source: `https://github.com/libsdl-org/SDL/tree/release-3.4.22`
- **Full details & transitive static library appendix**: see [`THIRD_PARTY_NOTICES.md`](../THIRD_PARTY_NOTICES.md).
