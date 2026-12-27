# Release Notes — `v0.3.3` (2026-12-27)

> **Video Filter Graph Intro (`10a_filtergraph_intro`) & C++ `libav*` Memory/Crash Debugging Guide**

## Highlights

1. **Reusable RAII `VideoFilterGraph` (`libavfilter`)**
   - Added `VideoFilterGraph` (`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/video_filter_graph.hpp` / `.cpp`) wrapping the 5-step `libavfilter` video pipeline (`avfilter_graph_alloc` → `buffer` → `avfilter_graph_parse_ptr` → `buffersink` → EOF flush) with strong exception safety and zero global state.
   - Explicitly rejects hardware pixel formats (`AV_PIX_FMT_FLAG_HWACCEL`) with actionable diagnostics reminding callers to transfer frames via `av_hwframe_transfer_data()` first.

2. **New Beginner Example: `10a_filtergraph_intro`**
   - Run immediately with zero external media files via `--synthetic` or on any video file:
     ```bash
     ./build/examples/10a_filtergraph_intro/10a_filtergraph_intro --synthetic --filter "scale=160:120,format=rgb24" --json
     ```
   - Supports arbitrary `--filter <expr>`, `--max-frames <N>`, linesize-safe `--save-png <dir>`, and `--json`.
   - Includes a complete bilingual EN/KR beginner README, SVG diagram (`docs/assets/diagrams/video-filtergraph-intro.svg`), direct `src/adapters/` links, and `TUTORIAL-PATH.md` / `COOKBOOK-INDEX.md` integration.

3. **Bilingual C++ `libav*` Memory & Crash Debugging Guide (`docs/MEMORY-AND-CRASH-DEBUGGING.md`)**
   - Practical EN/KR handbook covering the Top 8 real-world `libav*` memory leaks and crashes (`unref`, custom `AVIO` teardown order, `noexcept` C callbacks, `linesize` stride overruns, HW pixel formats, seek flush/reset, `AVFilterInOut` leak traps, RAII) plus exact local/CI `ASan` + `UBSan` + `LSan` verification commands.

4. **Unit Tests & CI**
   - Added `test_video_filter_graph()` in `tests/unit_tests.cpp` verifying scaling + pixel-format conversion, multi-frame reuse, EOF drain, HW pixel format rejection, and invalid filter rejection under both Release and `ASan`+`UBSan`+`LSan`.

## Third-Party Licensing & Compliance

- **`modern-ffmpeg-cpp` source code**: MIT License (`LICENSE`).
- **Portable Win64 release bundle**: includes pinned official FFmpeg 8.1 LGPL-3.0 shared DLLs (`BtbN/FFmpeg-Builds` `autobuild-2026-11-30-12-45`, SHA-256 verified, no `--enable-gpl`, no `--enable-nonfree`) and official SDL3 `release-3.4.22` (`SDL3.dll`, zlib License).
- Full notices, hashes, and FFmpeg Corresponding Source details are bundled in `THIRD_PARTY_NOTICES.md` and `licenses/`.
