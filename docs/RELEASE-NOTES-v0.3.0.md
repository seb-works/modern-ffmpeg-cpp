# Release Notes — `modern-ffmpeg-cpp v0.3.0` (Release Candidate)

> **Status**: Release Candidate (Pending Approval) · **Planned Branch**: `release/v0.3.0` · **Planned Tag**: `v0.3.0`

## Highlights

1. **Reusable Modern C++20 RAII `SoftwareScaler` ([`software_scaler.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/software_scaler.hpp))**
   - Replaces duplicated ad-hoc `SwsContext` setup across `FfmpegVideoDecoder`, `FfmpegAvioVideoDecoder`, and `FfmpegPlaybackSource` with a single multi-instance-safe RAII wrapper (zero global mutable state, strong exception safety on lazy reinitialization).
   - Initializes via `sws_alloc_context()` + `av_opt_set_int("src_range"/"dst_range")` + `sws_init_context()` + `sws_setColorspaceDetails()`, avoiding FFmpeg's `planarCopy` pitfall on same-size Limited(`tv`)↔Full(`pc`) YUV conversions.
   - Enforces **color-metadata discipline**: never silently guesses `AVCOL_SPC_UNSPECIFIED` or `AVCOL_RANGE_UNSPECIFIED`, preserves timestamps (`pts`, `pkt_dts`, `best_effort_timestamp`, `duration`, `flags`) and `color_primaries`/`color_trc`, and reports honestly via `ScaleReport::colorspace_note` that `libswscale` does not perform primaries gamut conversion or HDR transfer/tone mapping.
2. **Beginner-Readable Tutorial & Example 08 ([`examples/08_sw_scale_colorspace/`](../examples/08_sw_scale_colorspace/README.md))**
   - Runs immediately with zero external media files (`--synthetic`) or on any real video file, printing before/after dimensions, pixel formats, padded `linesize[]`, timestamps, color metadata, and `colorspace_note` (human-readable & `--json`).
   - Includes `--flags` algorithm selection (`point`/`fast_bilinear`/`bilinear`/`area`/`bicubic`/`spline`/`lanczos`), explicit `--src-cs`/`--dst-cs`/`--src-range`/`--dst-range`, linesize-safe `--save-png`, `--demo-errors`, a new SVG diagram ([`swscale-colorspace-flow.svg`](./assets/diagrams/swscale-colorspace-flow.svg)), and bilingual EN/KR guidance comparing `libswscale` vs `libavfilter` vs GPU shaders.
3. **Comprehensive Automated Test Coverage & Bilingual Docs Sync**
   - Expanded `mff_unit_tests` (`CTest`) with 6 `SoftwareScaler` test groups (identity & context reuse, downscale/upscale, `YUV420P`/`RGB24`/`NV12` format conversions, strong exception safety & invalid/HW-format rejection, padded stride guard-byte verification, and color-metadata preservation + Limited→Full expansion).
   - Updated `TUTORIAL-PATH.md`, `COOKBOOK-INDEX.md`, `DESIGN-AND-IMPLEMENTATION.md`, `ROADMAP.md`, `README.md`, `README.ko.md`, `site/index.html`, `llms.txt`, and CI/Release workflows.

---

## Choosing This Version

- **Portable Win64 binary (no compiler)**: download `modern-ffmpeg-cpp-v0.3.0-win64.zip` from this release (once published).
- **Version branch (hotfixes only)**:
  ```bash
  git clone -b release/v0.3.0 https://github.com/seb-works/modern-ffmpeg-cpp.git
  ```
- **Exact immutable tag**:
  ```bash
  git clone --branch v0.3.0 --depth 1 https://github.com/seb-works/modern-ffmpeg-cpp.git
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
