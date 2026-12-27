# Release Notes — `v0.3.5` (2026-12-28)

> **Untagged Frame Colorspace Policy (`SoftwareScaler` & `08_sw_scale_colorspace`) — Solving the Untagged HD BT.601 `libswscale` Pitfall Transparently**

## Highlights

1. **Explicit `UnspecifiedColorPolicy` in `SoftwareScaler`**
   - **`Strict` (default)**: Keeps `SoftwareScaler`'s strict metadata discipline (never silently guesses `AVCOL_SPC_UNSPECIFIED`), and now emits an explicit warning in `ScaleReport::colorspace_note` whenever an untagged HD (`width >= 1280 || height >= 720`) YUV→RGB conversion falls back to `libswscale`'s internal BT.601 matrix.
   - **`HdBt709Heuristic` (opt-in)**: When `src_colorspace == AVCOL_SPC_UNSPECIFIED`, explicitly configures `sws_setColorspaceDetails()` using `AVCOL_SPC_BT709` for HD (`width >= 1280 || height >= 720`) and `AVCOL_SPC_SMPTE170M` (BT.601) for SD, recording `colorspace_inferred = true` and `effective_src_colorspace` in `ScaleReport` (never overriding already-tagged frames).

2. **Updated Example `08_sw_scale_colorspace` & Bilingual Docs**
   - Added `--untagged-policy <strict|hd-bt709>` and `--synthetic-untagged-hd` so you can reproduce and resolve the untagged HD BT.601 color shift with zero external media files:
     ```bash
     ./build/examples/08_sw_scale_colorspace/08_sw_scale_colorspace --synthetic-untagged-hd --untagged-policy strict --json
     ./build/examples/08_sw_scale_colorspace/08_sw_scale_colorspace --synthetic-untagged-hd --untagged-policy hd-bt709 --json
     ```
   - Added EN/KR Common Pitfalls, `COOKBOOK-INDEX.md` reverse-index entries, and a comparison table documenting the difference between `SoftwareScaler` (`Strict` default + opt-in `HdBt709Heuristic`) and `Sdl3VideoSink::resolve_sdl_colorspace()` (automatic `height >= 720` → BT.709 display fallback).

3. **Unit Tests & Sanitizer Verification**
   - Added 3 unit test cases in `tests/unit_tests.cpp` verifying `Strict` untagged HD warnings, `HdBt709Heuristic` pixel-exact BT.709 conversion vs. BT.601 default, SD `SMPTE170M` inference, and preservation of explicit tags on HD frames.

## Third-Party Licensing & Compliance

- **`modern-ffmpeg-cpp` source code**: MIT License (`LICENSE`).
- **Portable Win64 release bundle**: includes pinned official FFmpeg 8.1 LGPL-3.0 shared DLLs (`BtbN/FFmpeg-Builds` `autobuild-2026-11-30-12-45`, SHA-256 verified, no `--enable-gpl`, no `--enable-nonfree`) and official SDL3 `release-3.4.22` (`SDL3.dll`, zlib License).
- Full notices, hashes, and FFmpeg Corresponding Source details are bundled in `THIRD_PARTY_NOTICES.md` and `licenses/`.
