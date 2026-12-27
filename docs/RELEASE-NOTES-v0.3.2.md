# Release Notes — `v0.3.2` (2026-12-27)

> **Audio Filter Graphs (`09_audio_filter_convert`) — Reusable RAII `libavfilter` Audio Pipeline (`volume`, `atempo`, `loudnorm`, `5.1 → Stereo/Mono`)**

## Highlights

1. **RAII `libavfilter` Wrappers & `AudioFilterPipeline`**
   - Added `FilterGraphPtr` (`avfilter_graph_free`) and `FilterInOutPtr` (`avfilter_inout_free`) in `src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp`.
   - Implemented `AudioFilterPipeline` (`abuffer` → filter chain → `aformat` → `abuffersink`) and `FfmpegAudioFilterProcessor` with clean two-stage EOF draining (decoder flush followed by `av_buffersrc_add_frame_flags(nullptr)`).
   - Uses `aformat=sample_fmts=s16:sample_rates=R:channel_layouts=stereo|mono` inside the graph so channel downmixing (`5.1 → Stereo` / `16 kHz Mono`) and format conversion stay 100% portable across FFmpeg 6.1, 7.x, and 8.x with zero deprecated APIs.

2. **New Beginner Example: `09_audio_filter_convert`**
   - Run with any media file or zero external files using `--synthetic`:
     ```bash
     ./build/examples/09_audio_filter_convert/09_audio_filter_convert --synthetic out.wav --volume 0.8 --atempo 1.25 --loudnorm --json
     ```
   - Supports `--volume`, `--atempo`, `--loudnorm`, arbitrary `--filter <desc>`, `--16k-mono`, `--rate`, `--channels`, `--start`, `--max-sec`, and `--json`.
   - Includes a full bilingual EN/KR beginner README, SVG diagram (`docs/assets/diagrams/audio-filter-graph.svg`), direct `src/adapters/` links, and `TUTORIAL-PATH.md` / `COOKBOOK-INDEX.md` integration.

3. **Verified under Release + `ASan`/`UBSan`/`LSan`**
   - Added `test_audio_filter_pipeline()` in `tests/unit_tests.cpp` verifying `volume=0.5,atempo=2.0`, 48 kHz Stereo → 16 kHz Mono downmix/resampling, `loudnorm`, and invalid filter rejection with zero leaks.

## Third-Party Licensing & Compliance

- **`modern-ffmpeg-cpp` source code**: MIT License (`LICENSE`).
- **Portable Win64 release bundle**: includes pinned official FFmpeg 8.1 LGPL-3.0 shared DLLs (`BtbN/FFmpeg-Builds` `autobuild-2026-11-30-12-45`, SHA-256 verified, no `--enable-gpl`, no `--enable-nonfree`) and official SDL3 `release-3.4.22` (`SDL3.dll`, zlib License).
- Full notices, hashes, and FFmpeg Corresponding Source details are bundled in `THIRD_PARTY_NOTICES.md` and `licenses/`.
