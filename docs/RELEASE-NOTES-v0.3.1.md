# Release Notes — `modern-ffmpeg-cpp v0.3.1`

> **Release Date**: 2026-12-27 · **Branch**: `release/v0.3.1` · **Tag**: `v0.3.1`

## Highlights

1. **Expanded `FfmpegMediaProbe` & `01_media_info` Video Diagnostics**
   - Added `bit_depth`, `color_space`, `color_range`, `color_transfer`, `color_primaries`, `profile`, `level`, `field_order`, `r_fps`, `avg_fps`, `is_vfr`, `start_time_sec`, `rotation_deg` (`AV_PKT_DATA_DISPLAYMATRIX`), and `has_hdr10_metadata` (`AV_PKT_DATA_MASTERING_DISPLAY_METADATA` / `AV_PKT_DATA_CONTENT_LIGHT_LEVEL`) via modern `codecpar->coded_side_data` + `av_packet_side_data_get()` (zero deprecated APIs).
2. **Baseline MCP Diagnostic Expansion (`mff-mcp-server`)**
   - `probe_media`: outputs all newly expanded color, VFR, profile/level, field order, rotation, and HDR10 fields.
   - `extract_keyframes`: accepts optional `hw_device` and returns `fell_back_to_sw` + structured `hw_attempts[]`.
   - New baseline tools: `inspect_hw_capabilities` (compiled HW device types + per-codec HW decoders/encoders) and `diagnose_media` (baseline unified probe + metadata findings + optional 1-frame decode fallback trace, honoring `--allow-dir`).
3. **Early Ubuntu `ASan` + `UBSan` + `LSan` CI Verification**
   - Added `build-ubuntu-asan` to `.github/workflows/ci.yml` verifying zero memory leaks and zero undefined behavior on every push/PR.

---

## Choosing This Version
- **Portable Win64 binary (no compiler)**: download `modern-ffmpeg-cpp-v0.3.1-win64.zip` from this release.
- **Version branch (hotfixes only)**: `git clone -b release/v0.3.1 https://github.com/seb-works/modern-ffmpeg-cpp.git`
- **Immutable tag**: `git clone --branch v0.3.1 --depth 1 https://github.com/seb-works/modern-ffmpeg-cpp.git`

---

## Bundled Third-Party Notices & Corresponding Source
- **`modern-ffmpeg-cpp` source code**: MIT License (`LICENSE` / `LICENSE-MIT.txt`, Copyright (c) 2026 `seb-works`).
- **FFmpeg shared DLLs** (`avcodec-62.dll`, `avdevice-62.dll`, `avfilter-11.dll`, `avformat-62.dll`, `avutil-60.dll`, `swresample-6.dll`, `swscale-9.dll`): GNU LGPL v3.0 (`licenses/LGPL-3.0.txt` + `licenses/GPL-3.0.txt`), pinned to `BtbN/FFmpeg-Builds` `autobuild-2026-11-30-12-45` (`ffmpeg-n8.1.3-1018-g945159fc5b-win64-lgpl-shared-8.1.zip`, SHA-256 `ee25bbe9f737686b2184ff119cada3f3db3371e73d9a5839c63feaee84537d4e`), Corresponding Source `https://github.com/FFmpeg/FFmpeg/tree/945159fc5ba05803b630b64bfe62ace6d50b85ad`, Build scripts `https://github.com/BtbN/FFmpeg-Builds/tree/c749f2e6531ef8ff4b83c5babe7af739d5243aa6`.
- **SDL3 (`SDL3.dll`)**: zlib License (`licenses/SDL3-ZLIB.txt`), pinned to `libsdl-org/SDL` `release-3.4.22` (`SDL3-devel-3.4.22-VC.zip`, SHA-256 `8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b`).
- Full details: [`THIRD_PARTY_NOTICES.md`](../THIRD_PARTY_NOTICES.md).
