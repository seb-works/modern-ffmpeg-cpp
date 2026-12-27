# Release Notes — `v0.3.4` (2026-12-27)

> **Completing `v0.3.x`: Automated Quality Analysis (`10b_filtergraph_analysis`), Baseline Rule-Based QC (`PASS`/`WARN`/`FAIL`), CSV Export & MCP `analyze_video_quality`**

## Highlights

1. **Pure C++20 Baseline QC Model & Evaluator (`mff/domain/quality_report.hpp`)**
   - Introduces `MediaQualityReport` (`schema_version: "1.0"`), `VideoQualityMetrics`, `AudioQualityMetrics`, `QualityMetricCheck`, and `evaluate_baseline_qc()` with zero FFmpeg headers.
   - Evaluates baseline checks (`video_stream_present`, `video_black_ratio`, `video_freeze_ratio`, `video_broadcast_range`, `audio_loudness_integrated`, `audio_true_peak`, `audio_silence_ratio`) into `PASS` / `WARN` / `FAIL`.

2. **RAII `FfmpegQualityAnalyzer` (`libavfilter`) & Example `10b_filtergraph_analysis`**
   - Video analysis graph: `format=yuv420p,signalstats=stat=brng,scdet,blackdetect,freezedetect` (reusing `VideoFilterGraph`).
   - Audio analysis graph: `silencedetect,ebur128=metadata=1:peak=true` (Integrated LUFS, LRA, True Peak dBTP).
   - Run with any media file or zero external files via `--synthetic` (2-second test clip with 0.5s black+silence followed by moving BT.709 bars+tone):
     ```bash
     ./build/examples/10b_filtergraph_analysis/10b_filtergraph_analysis --synthetic --json
     ```
   - Supports `--max-sec <S>`, per-frame `--csv <out.csv>`, and `--json`, with a standardized EN/KR beginner README and SVG diagram (`docs/assets/diagrams/quality-analysis-pipeline.svg`).

3. **Native MCP Tool: `analyze_video_quality`**
   - Added `analyze_video_quality` (`uri`, optional `max_seconds` default `30.0`, honoring `--allow-dir` sandbox) to `mff-mcp-server` and `packaging/mcpb/manifest.json`.

4. **`v0.3.x` Milestone Complete**
   - All `v0.3.x` roadmap items (`08_sw_scale_colorspace`, Probe/MCP diagnostic expansion & Ubuntu `ASan`/`UBSan` CI, `09_audio_filter_convert`, `10a_filtergraph_intro`, `docs/MEMORY-AND-CRASH-DEBUGGING.md`, and `10b_filtergraph_analysis` + MCP `analyze_video_quality`) are now implemented, verified, and released.

## Third-Party Licensing & Compliance

- **`modern-ffmpeg-cpp` source code**: MIT License (`LICENSE`).
- **Portable Win64 release bundle**: includes pinned official FFmpeg 8.1 LGPL-3.0 shared DLLs (`BtbN/FFmpeg-Builds` `autobuild-2026-11-30-12-45`, SHA-256 verified, no `--enable-gpl`, no `--enable-nonfree`) and official SDL3 `release-3.4.22` (`SDL3.dll`, zlib License).
- Full notices, hashes, and FFmpeg Corresponding Source details are bundled in `THIRD_PARTY_NOTICES.md` and `licenses/`.
