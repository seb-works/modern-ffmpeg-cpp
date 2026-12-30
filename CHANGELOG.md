# Changelog (`modern-ffmpeg-cpp`)

All notable changes to this project are documented in this file.

## Release Branch & Versioning Policy

`modern-ffmpeg-cpp` uses:
- **`main`**: active development branch.
- **`release/vX.Y.Z`**: per-version release branch frozen at release time (updated only for critical hotfixes).
- **`vX.Y.Z` tag + GitHub Release**: immutable snapshot and portable Win64 bundle with full license & third-party notices.

---

## [0.4.3] — 2026-12-30

### Added
- **Reproducible HW vs SW & Seek Accuracy Benchmark (`FfmpegBenchmarkRunner` & `10e_decode_seek_bench`)** ([`ffmpeg_benchmark.hpp`](./src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_benchmark.hpp), [`ffmpeg_benchmark.cpp`](./src/adapters/ffmpeg/src/ffmpeg_benchmark.cpp), [`examples/10e_decode_seek_bench/`](./examples/10e_decode_seek_bench/README.md)):
  - Measures SW vs HW decode throughput (`fps`, `ms_per_frame`, `hw_vs_sw_speedup`, `hw_attempts`) and multi-point Seek accuracy/latency (`mean_abs_error_ms`, `max_abs_error_ms`, `mean_latency_ms`, `p95_latency_ms`) in JSON (`schema_version: "1.0"`), with `--synthetic` mode and standardized EN/KR README + SVG diagram ([`sync-drift-bench.svg`](./docs/assets/diagrams/sync-drift-bench.svg)).
- **Synchronization & Drift Architecture Guide** ([`docs/SYNC-AND-DRIFT-GUIDE.md`](./docs/SYNC-AND-DRIFT-GUIDE.md)):
  - Bilingual EN/KR guide detailing Audio Master Clock pacing, integer `Timestamp`/`Rational`, injectable shared `IClock`, 5-step zero-drop Seek, `.` frame stepping, and empirical 1080p/4K measurements.
- **Unit Tests & Milestone Completion**:
  - Added `test_decode_and_seek_benchmark()` verified under Release and `ASan`+`UBSan`+`LSan`, plus Ubuntu/Windows CI smoke tests. Completes all `v0.4.x` roadmap items.

---

## [0.4.2] — 2026-12-30

### Added
- **Pure C++20 `TimelineReport` & RAII `FfmpegTimelineInspector`** ([`timeline_report.hpp`](./src/domain/include/mff/domain/timeline_report.hpp), [`ffmpeg_timeline_inspector.hpp`](./src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_timeline_inspector.hpp), [`ffmpeg_timeline_inspector.cpp`](./src/adapters/ffmpeg/src/ffmpeg_timeline_inspector.cpp)):
  - Zero-decode packet/GOP/bitrate timeline inspector using exact integer `Timestamp` (`int64_t` PTS/DTS/duration + `Rational` `time_base`), computing GOP frame bounds, peak GOP bitrate, DTS monotonicity, B-frame reordering, VFR detection, and stream/packet side data (`AV_PKT_DATA_DISPLAYMATRIX`, HDR10 `MasteringDisplay` & `ContentLightLevel`).
- **Example 10d (`10d_timeline_inspect`)** ([`examples/10d_timeline_inspect/`](./examples/10d_timeline_inspect/README.md)):
  - Runnable CLI supporting `<media-file>` or `--synthetic`, `--max-packets`, `--max-sec`, `--video-only`, `--csv`, `--gop-csv`, and `--json`, with standardized EN/KR README, SVG diagram ([`timeline-gop-inspect.svg`](./docs/assets/diagrams/timeline-gop-inspect.svg)), `TUTORIAL-PATH.md`, `COOKBOOK-INDEX.md`, and `site/index.html` integration.
- **MCP `inspect_timeline` Tool** ([`mcp_server.cpp`](./src/adapters/mcp/src/mcp_server.cpp), [`manifest.json`](./packaging/mcpb/manifest.json)):
  - Added `inspect_timeline` (`uri`, `max_packets`, `include_packets`) honoring `--allow-dir` sandboxing.
- **Unit Tests & CI**:
  - Added `test_timeline_inspector_and_mcp()` verified under Release and `ASan`+`UBSan`+`LSan`, plus Ubuntu/Windows CI smoke tests.

---

## [0.4.1] — 2026-12-30

### Added
- **Reusable RAII `FfmpegVideoMuxEncoder`** ([`ffmpeg_video_encoder.hpp`](./src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_video_encoder.hpp), [`ffmpeg_video_encoder.cpp`](./src/adapters/ffmpeg/src/ffmpeg_video_encoder.cpp)):
  - Complete RAII video encode & mux pipeline (`avformat_alloc_output_context2`, `AV_CODEC_FLAG_GLOBAL_HEADER`, `bit_rate`, `gop_size`, BT.709 color tags, `avcodec_send_frame`/`avcodec_receive_packet`, integer `av_packet_rescale_ts`, `av_interleaved_write_frame`, EOF flush, `av_write_trailer`).
  - Hardware encoder support (`nvenc`/`vaapi`/`videotoolbox`) with structured `hw_attempts` fallback diagnostics and LGPL-safe SW fallback (`mpeg4`/`libopenh264`), plus `compare_sw_vs_hw()`.
- **Example 10c (`10c_encode_mux`)** ([`examples/10c_encode_mux/`](./examples/10c_encode_mux/README.md)):
  - Beginner CLI supporting `--synthetic` MP4/MKV creation, input video transcoding, `--bitrate`, `--gop`, `--hw-encoder`, `--compare-hw`, and `--json`, complete with bilingual EN/KR README, SVG diagram ([`encode-mux-pipeline.svg`](./docs/assets/diagrams/encode-mux-pipeline.svg)), `TUTORIAL-PATH.md`, `COOKBOOK-INDEX.md`, and `site/index.html` integration.
- **Unit Tests & CI**:
  - Added `test_video_encode_mux()` (synthetic encode + `FfmpegMediaProbe` round-trip check + SW/HW fallback comparison) verified under Release and `ASan`+`UBSan`+`LSan`, plus Ubuntu/Windows CI smoke tests.

### Fixed
- Auto-resume deterministic `--auto-step-count` QA mode in `PlaybackEngine` once all requested frames finish stepping (also applied to `release/v0.4.0`).

---

## [0.4.0] — 2026-12-30

### Added
- **Exact Integer Timestamp Model (`Rational` + `Timestamp`)** ([`timestamp.hpp`](./src/domain/include/mff/domain/timestamp.hpp), [`frames.hpp`](./src/domain/include/mff/domain/frames.hpp)):
  - Added pure C++20 `Rational`, `kNoPts`, `Timestamp` (`int64_t pts`, `dts`, `duration`, `Rational time_base`), and overflow-safe `rescale_timestamp()` with zero FFmpeg headers.
  - Added `Timestamp timestamp` and `exact_pts_sec()` to `VideoFrame` and `AudioBuffer`, populated across `FfmpegPlaybackSource`, `FfmpegVideoDecoder`, `FfmpegAvioVideoDecoder`, and `FfmpegAudioDecoder`.
- **Injectable Shared `IClock` for Multi-Instance Sync** ([`playback_engine.hpp`](./src/application/include/mff/application/playback_engine.hpp)):
  - Added `PlaybackEngineOptions::external_clock` (`std::shared_ptr<domain::IClock>`) and `external_clock_is_follower` so multiple independent `PlaybackEngine` instances can synchronize to a shared master clock without core rewrites.
- **Analysis Player Frame Step (`.`)** ([`ports.hpp`](./src/domain/include/mff/domain/ports.hpp), [`sdl3_video_sink.cpp`](./src/adapters/sdl3/src/sdl3_video_sink.cpp), [`playback_engine.hpp`](./src/application/include/mff/application/playback_engine.hpp), [`examples/07_sdl3_seek_resync/`](./examples/07_sdl3_seek_resync/README.md)):
  - Added `PlayerEvent::StepForward` bound to `.` (`SDLK_PERIOD`), auto-pausing playback, advancing exactly 1 frame, snapping the master clock to the stepped frame's PTS, and updating OSD telemetry, plus `--auto-step-after`/`--auto-step-count` QA flags.
- **Unit Tests & CI**:
  - Added `test_integer_timestamp_shared_clock_and_frame_step()` covering integer timestamp rescaling (including 10-hour 90 kHz non-overflow), `.` frame stepping, and multi-engine shared `IClock` follower behavior, plus Ubuntu/Windows headless frame-step CI smoke checks.

---

## [0.3.5] — 2026-12-28

### Added
- **Untagged Frame Colorspace Policy (`UnspecifiedColorPolicy`) in `SoftwareScaler`** ([`software_scaler.hpp`](./src/adapters/ffmpeg/include/mff/adapters/ffmpeg/software_scaler.hpp), [`software_scaler.cpp`](./src/adapters/ffmpeg/src/software_scaler.cpp)):
  - **`Strict` (default)**: Preserves `AVCOL_SPC_UNSPECIFIED` without silent guessing and emits a concrete warning in `ScaleReport::colorspace_note` when untagged HD (`width >= 1280 || height >= 720`) YUV→RGB conversions fall back to `libswscale`'s BT.601 default.
  - **`HdBt709Heuristic` (opt-in)**: Explicitly calls `sws_setColorspaceDetails()` using `AVCOL_SPC_BT709` for untagged HD (`width >= 1280 || height >= 720`) and `AVCOL_SPC_SMPTE170M` (BT.601) for untagged SD, recording `colorspace_inferred = true` and `effective_src_colorspace` in `ScaleReport` (never overriding already-tagged streams).
- **Example 08 (`08_sw_scale_colorspace`) CLI & Docs** ([`examples/08_sw_scale_colorspace/`](./examples/08_sw_scale_colorspace/README.md), [`docs/COOKBOOK-INDEX.md`](./docs/COOKBOOK-INDEX.md)):
  - Added `--untagged-policy <strict|hd-bt709>` and `--synthetic-untagged-hd` (1280×720 untagged color bars) flags plus `untagged_policy`, `colorspace_inferred`, and `effective_src_colorspace` fields in CLI text/`--json` output.
  - Documented the untagged HD `libswscale` BT.601 pitfall and the behavioral difference vs. `Sdl3VideoSink::resolve_sdl_colorspace()` in EN/KR README and `COOKBOOK-INDEX.md`.
- **Unit Tests & CI**:
  - Added 3 untagged-policy test cases in `test_software_scaler_suite()` (`Strict` HD warning, `HdBt709Heuristic` HD BT.709 pixel match vs BT.601 diff, SD SMPTE170M & tagged-HD non-override) and CI smoke coverage.

---

## [0.3.4] — 2026-12-27

### Added
- **Pure C++20 Baseline QC Model & Evaluator** ([`quality_report.hpp`](./src/domain/include/mff/domain/quality_report.hpp)):
  - Added `MediaQualityReport` (`schema_version: "1.0"`), `VideoQualityMetrics`, `AudioQualityMetrics`, `QualityMetricCheck`, `evaluate_baseline_qc()` (`PASS`/`WARN`/`FAIL`), and `format_quality_report_json()` with zero FFmpeg dependencies.
- **RAII `FfmpegQualityAnalyzer` & Example 10b (`10b_filtergraph_analysis`)** ([`ffmpeg_quality_analyzer.hpp`](./src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_quality_analyzer.hpp), [`ffmpeg_quality_analyzer.cpp`](./src/adapters/ffmpeg/src/ffmpeg_quality_analyzer.cpp), [`examples/10b_filtergraph_analysis/`](./examples/10b_filtergraph_analysis/README.md)):
  - Combines `libavfilter` video (`signalstats=stat=brng`, `scdet`, `blackdetect`, `freezedetect`) and audio (`silencedetect`, `ebur128=metadata=1:peak=true`) analysis with `--synthetic`, `--max-sec`, per-frame `--csv` export, and `--json`.
  - Standardized bilingual EN/KR beginner README, SVG diagram ([`quality-analysis-pipeline.svg`](./docs/assets/diagrams/quality-analysis-pipeline.svg)), `TUTORIAL-PATH.md`, `COOKBOOK-INDEX.md`, and `site/index.html` integration.
- **MCP `analyze_video_quality` Tool** ([`mcp_server.cpp`](./src/adapters/mcp/src/mcp_server.cpp), [`manifest.json`](./packaging/mcpb/manifest.json)):
  - Exposed baseline `PASS`/`WARN`/`FAIL` quality analysis to AI agents over native C++20 `stdio` MCP while honoring `--allow-dir` sandboxing.
- **Unit Tests & Milestone Completion**:
  - Added `test_quality_analysis_and_mcp_qc()` verified under Release and `ASan`+`UBSan`+`LSan`, plus Ubuntu & Windows CI smoke tests. Completes all `v0.3.x` roadmap items.

---

## [0.3.3] — 2026-12-27

### Added
- **Reusable RAII `VideoFilterGraph`** ([`video_filter_graph.hpp`](./src/adapters/ffmpeg/include/mff/adapters/ffmpeg/video_filter_graph.hpp), [`video_filter_graph.cpp`](./src/adapters/ffmpeg/src/video_filter_graph.cpp)):
  - Wraps the 5-step `libavfilter` video pipeline (`avfilter_graph_alloc` → `buffer` → `avfilter_graph_parse_ptr` → `buffersink` → EOF flush) with strong exception safety, zero global mutable state, and explicit rejection of hardware pixel formats before `av_hwframe_transfer_data()`.
- **Example 10a (`10a_filtergraph_intro`)** ([`examples/10a_filtergraph_intro/`](./examples/10a_filtergraph_intro/README.md)):
  - Complete-beginner `libavfilter` video filter graph example supporting real media or `--synthetic` 320×240 BT.709 color bars, arbitrary `--filter <expr>`, linesize-safe `--save-png <dir>`, `--max-frames`, and `--json`.
  - Standardized EN/KR beginner README, SVG diagram ([`video-filtergraph-intro.svg`](./docs/assets/diagrams/video-filtergraph-intro.svg)), `TUTORIAL-PATH.md`, `COOKBOOK-INDEX.md`, and `site/index.html` integration.
- **C++ `libav*` Memory Leak & Crash Debugging Guide** ([`docs/MEMORY-AND-CRASH-DEBUGGING.md`](./docs/MEMORY-AND-CRASH-DEBUGGING.md)):
  - Bilingual EN/KR handbook covering Top 8 real-world `libav*` memory leaks & crashes plus local/CI `ASan`+`UBSan`+`LSan` reproduction commands.
- **Unit Tests & CI**:
  - Added `test_video_filter_graph()` in `tests/unit_tests.cpp` verified under Release and `ASan`+`UBSan`+`LSan`, plus Ubuntu & Windows CI smoke tests and `QUICKSTART.txt` entry.

---

## [0.3.2] — 2026-12-27

### Added
- **Reusable RAII `AudioFilterPipeline` & `FfmpegAudioFilterProcessor`** ([`ffmpeg_raii.hpp`](./src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp), [`ffmpeg_audio_filter.hpp`](./src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_audio_filter.hpp), [`ffmpeg_audio_filter.cpp`](./src/adapters/ffmpeg/src/ffmpeg_audio_filter.cpp)):
  - Added `FilterGraphPtr` (`avfilter_graph_free`) and `FilterInOutPtr` (`avfilter_inout_free`) RAII wrappers.
  - Built a reusable `libavfilter` audio graph (`abuffer` → `volume`/`atempo`/`loudnorm`/custom filter string → `aformat` → `abuffersink`) supporting `5.1 → Stereo/Mono` channel downmix and sample-rate/format normalization without deprecated FFmpeg 6/7/8 sink options.
  - Properly drains both the decoder (`avcodec_send_packet(nullptr)`) and filter graph (`av_buffersrc_add_frame_flags(nullptr)`) at EOF.
- **Example 09 (`09_audio_filter_convert`)** ([`examples/09_audio_filter_convert/`](./examples/09_audio_filter_convert/README.md)):
  - Runnable CLI supporting real media files or `--synthetic` 440 Hz stereo audio, `--volume`, `--atempo`, `--loudnorm`, `--filter`, `--16k-mono`, `--rate`, `--channels`, `--start`, `--max-sec`, and `--json`, writing clean RIFF/WAVE via `WavFileSink`.
  - Full bilingual EN/KR beginner README, SVG pipeline diagram ([`audio-filter-graph.svg`](./docs/assets/diagrams/audio-filter-graph.svg)), `TUTORIAL-PATH.md`, `COOKBOOK-INDEX.md`, and `site/index.html` integration.
- **Unit Tests & CI**:
  - Added `test_audio_filter_pipeline()` (`volume=0.5,atempo=2.0`, 48 kHz Stereo → 16 kHz Mono, `loudnorm`, and invalid filter rejection) verified under Release and `ASan`+`UBSan`+`LSan`.
  - Added Ubuntu & Windows `09_audio_filter_convert --synthetic` smoke checks in CI and `QUICKSTART.txt` entry in Release packaging.

---

## [0.3.1] — 2026-12-27

### Added
- **Expanded `FfmpegMediaProbe` & `01_media_info` Diagnostics** (`media_info.hpp`, `ffmpeg_media_probe.cpp`, `examples/01_media_info/main.cpp`):
  - Added `bit_depth`, `color_space`, `color_range`, `color_transfer`, `color_primaries`, `profile`, `level`, `field_order`, `r_fps`, `avg_fps`, `is_vfr`, `start_time_sec`, `rotation_deg` (`AV_PKT_DATA_DISPLAYMATRIX` + `av_display_rotation_get`), and `has_hdr10_metadata` (`AV_PKT_DATA_MASTERING_DISPLAY_METADATA` / `AV_PKT_DATA_CONTENT_LIGHT_LEVEL`) using zero-deprecated `codecpar->coded_side_data` + `av_packet_side_data_get`.
- **Baseline HW Capabilities & Unified MCP Diagnostic Tools** (`ffmpeg_hw_capabilities.hpp`/`.cpp`, `mcp_server.cpp`):
  - Exposed all new `VideoStreamInfo` fields in MCP `probe_media`.
  - Added `hw_device` input and `fell_back_to_sw` / `hw_attempts[]` diagnostics to MCP `extract_keyframes`.
  - Added baseline MCP tools `inspect_hw_capabilities` and `diagnose_media` (honoring `--allow-dir` sandboxing).
- **Early Ubuntu `ASan` + `UBSan` + `LSan` CI Job** (`.github/workflows/ci.yml`):
  - Added `build-ubuntu-asan` running `CTest` under `-fsanitize=address,undefined` with `detect_leaks=1` for continuous memory-safety verification.
- **Documentation**:
  - Roadmap alignment (`ROADMAP.md`, `README.md`, `README.ko.md`) with explicit Repository Scope Boundary and Non-Goals.

---

## [0.3.0] — 2026-12-25

### Added
- **Reusable Modern C++20 RAII `SoftwareScaler`** ([`software_scaler.hpp`](./src/adapters/ffmpeg/include/mff/adapters/ffmpeg/software_scaler.hpp), [`software_scaler.cpp`](./src/adapters/ffmpeg/src/software_scaler.cpp)):
  - Wraps `SwsContext` with explicit `ScaleSpec` (input/output dimensions, `AVPixelFormat`, scaling flags defaulting to `SWS_BILINEAR`, and `SwsColorConfig`), zero global mutable state, and strong exception safety on lazy reinitialization.
  - Uses `sws_alloc_context()` + `av_opt_set_int("src_range"/"dst_range")` + `sws_init_context()` + `sws_setColorspaceDetails()` so identical-size Limited(`tv`)↔Full(`pc`) YUV conversions are not silently bypassed by FFmpeg's `planarCopy` fast path.
  - Validates dimensions (`> 0`), pixel formats (explicitly rejecting `AV_PIX_FMT_NONE`, unsupported formats, and GPU/HW pixel formats before `av_hwframe_transfer_data()`), scaling flags, and `sws_scale()` output slice height.
  - Preserves timestamps (`pts`, `pkt_dts`, `best_effort_timestamp`, `duration`, `flags`, `pict_type`) and color metadata without silently guessing unspecified fields; reports `libswscale`'s non-conversion of color primaries and HDR transfer curves honestly via `ScaleReport::colorspace_note`.
- **Example 08 (`08_sw_scale_colorspace`)** ([`examples/08_sw_scale_colorspace/`](./examples/08_sw_scale_colorspace/README.md)):
  - Focused beginner-readable CLI scaling a decoded video frame or built-in `--synthetic` 320×240 BT.709 YUV420P color-bar frame, reporting before/after dimensions, pixel format, linesizes, timestamps, and color metadata (text & `--json`), plus `--flags`, `--src-cs`/`--dst-cs`, `--src-range`/`--dst-range`, linesize-safe `--save-png`, and `--demo-errors`.
- **Unit Tests & Visual Diagram**:
  - Added `test_software_scaler_suite()` in [`tests/unit_tests.cpp`](./tests/unit_tests.cpp) covering identity conversion & context reuse, downscale/upscale, pixel-format conversion (`YUV420P`/`RGB24`/`NV12`), reinitialization + strong exception safety, invalid parameter & HW-format rejection, padded `linesize` guard-byte safety, and color-metadata preservation / Limited→Full range expansion.
  - Added [`docs/assets/diagrams/swscale-colorspace-flow.svg`](./docs/assets/diagrams/swscale-colorspace-flow.svg) and updated bilingual EN/KR docs (`examples/08_sw_scale_colorspace/README.md`, `TUTORIAL-PATH.md`, `COOKBOOK-INDEX.md`, `DESIGN-AND-IMPLEMENTATION.md`, `ROADMAP.md`, `README.md`, `README.ko.md`, `site/index.html`, `llms.txt`).

### Changed
- **Adapter Refactoring**: Unified ad-hoc `SwsContext` management across `FfmpegVideoDecoder`, `FfmpegAvioVideoDecoder`, and `FfmpegPlaybackSource` onto `SoftwareScaler`, copying HW frame color metadata on `av_hwframe_transfer_data()` in `FfmpegVideoDecoder` and checking `sws_scale()` return values consistently.
- Unified version strings to `0.3.0` across `CMakeLists.txt`, `version.hpp`, `server.json`, `packaging/mcpb/manifest.json`, `llms.txt`, and `site/index.html`.

---

## [0.2.6] — 2026-12-24

### Added
- **Task & FFmpeg API Reverse Index** ([docs/COOKBOOK-INDEX.md](./docs/COOKBOOK-INDEX.md)): Bilingual EN/KR reverse index linking 12 real-world tasks and FFmpeg 7/8+ / SDL3 APIs directly to runnable examples and `src/adapters/` source files.
- **Interactive Cookbook Search & Tag Filter Hub on GitHub Pages** ([site/index.html](./site/index.html)): Added zero-dependency client-side search and topic filters (`Beginner`, `HWAccel`, `AVIO`, `Audio`, `SDL3`, `A/V Sync & Seek`, `MCP`, `RAII`), updated `v0.2.6`–`v3.0` roadmap, and Official MCP Registry / Glama links.
- **Discoverability & Gate Completion**: Expanded GitHub repository topics (`hwaccel`, `d3d11va`, `vaapi`, `cuda`, `videotoolbox`, `av-sync`, `video-player`, `libavformat`, `cpp-tutorial`), added `docs/COOKBOOK-INDEX.md` and `site/index.html` freshness gates to `scripts/check-docs.mjs`, and unified version strings to `0.2.6`.

---

## [0.2.5] — 2026-12-24

### Added
- **Step-by-Step Tutorial Path** ([docs/TUTORIAL-PATH.md](./docs/TUTORIAL-PATH.md)): Bilingual EN/KR 3-track learning path (`01`→`07` + `mff-mcp-server`) introducing the **3-File Reading Rule** (`examples/XX/main.cpp` → `src/application/` → `src/adapters/ffmpeg/src/`).
- **10 Standardized Bilingual Example READMEs**: Upgraded all 10 `examples/*/README.md` files (`01`–`07` + `mcp_server`) to a symmetric `Part A — English` / `Part B — 한국어` template with direct `src/adapters/` FFmpeg code links, common pitfalls, and `Prev`/`Next` + `TUTORIAL-PATH.md` navigation.
- **Expanded `scripts/check-docs.mjs` Quality Gates**:
  - Recursive `docs/` scanning.
  - Automatic `CMakeLists.txt` `pkg_check_modules(FFMPEG ...)` ↔ `README.md`/`README.ko.md`/`docs/GETTING-STARTED.md` Linux `apt` package sync check.
  - Mandatory beginner guide presence & README cross-link check.
  - Example README EN/KR parity, `src/adapters/` code link, and `TUTORIAL-PATH.md` navigation enforcement.
  - `llms.txt` version sync & stale `RC` marker check, plus `site/index.html` local relative asset verification.
- Unified version strings to `0.2.5` across `CMakeLists.txt`, `version.hpp`, `server.json`, `packaging/mcpb/manifest.json`, and docs.

---

## [0.2.4] — 2026-12-24

### Added
- **Hardware Decode & Failure Diagnostics Guide** ([docs/HW-DECODE-GUIDE.md](./docs/HW-DECODE-GUIDE.md)): Bilingual EN/KR guide detailing the 5-step FFmpeg 7/8+ hardware decode sequence, per-backend matrix (`D3D11VA`, `CUDA`, `VAAPI`, `VideoToolbox`, `SW`), validation-status transparency, `--verbose`/`--hw-device`/`hw_attempts` diagnostic reading, and common failure fixes.
- **Complete-Beginner FFmpeg 7/8+ Concepts Guide** ([docs/FFMPEG-CONCEPTS.md](./docs/FFMPEG-CONCEPTS.md)): Bilingual EN/KR mental model (ASCII pipeline diagram, 6 `libav*` roles, 6 core beginner concepts, legacy FFmpeg 3/4 → 7/8+ API cheat sheet).
- **Symptom-First FAQ & Troubleshooting** ([docs/FAQ-TROUBLESHOOTING.md](./docs/FAQ-TROUBLESHOOTING.md)): Bilingual EN/KR solutions for Linux/Windows build issues, HW fallback & 4K PCIe benchmarks, headless SDL3 dummy drivers, MCP `--allow-dir`, and MIT/LGPL redistribution rules.
- Unified version strings to `0.2.4` across `CMakeLists.txt`, `version.hpp`, `server.json`, `packaging/mcpb/manifest.json`, and docs.

---

## [0.2.3] — 2026-12-24

### Added
- **Hardware Decode Failure Diagnostics & Log Control** (`frames.hpp`, `ports.hpp`, `playback_engine.hpp`, `ffmpeg_logging.hpp`/`.cpp`, `ffmpeg_video_decoder.cpp`, `ffmpeg_playback_source.cpp`):
  - Added `mff::domain::HwInitAttempt` (`backend`, `stage`, `error_code`, `reason`) and exposed `hw_attempts` in `DecodeStats`, `PlaybackStreamMeta`, and `PlaybackSummary` so failed HW initialization attempts are no longer silently swallowed.
  - Added `--hw-device <path-or-index>` (passed through to `av_hwdevice_ctx_create`) and `--verbose` / `--ffmpeg-log <quiet|error|warning|info|verbose|debug>` (`av_log_set_level` via zero-FFmpeg-header `ffmpeg_logging.hpp`) across `02b_hw_decode`, `02a_video_decode_png`, `04_sdl3_video_render`, `06_sdl3_av_sync`, and `07_sdl3_seek_resync`.
  - Exposed structured `hw_attempts[]` in `--json` output of `02b_hw_decode` and `02a_video_decode_png`, and `[hw-diag]` diagnostic lines on `stderr` when falling back to SW or running with `--verbose`.
- **Beginner Getting Started Guide**:
  - Added [docs/GETTING-STARTED.md](./docs/GETTING-STARTED.md) (bilingual `Part A — English` / `Part B — 한국어`) covering Windows/Linux/macOS installation, 5-second synthetic test clip generation (`ffmpeg -f lavfi`), first 4 runs with direct links to `src/adapters/ffmpeg/src/`, and quick troubleshooting.

### Fixed
- **Richer Codec & Scaler Error Context**: Included codec name/ID (`avcodec_get_name` + `codec_id`) on unsupported codec errors and source/destination dimensions + pixel format names on `sws_getContext` failures across `ffmpeg_video_decoder.cpp`, `ffmpeg_playback_source.cpp`, `ffmpeg_audio_decoder.cpp`, and `ffmpeg_avio_decoder.cpp`.
- **Documentation & Build Sync**:
  - Added missing `libavfilter-dev` to the Linux `apt install` command in [README.md](./README.md) and [README.ko.md](./README.ko.md) (required by `CMakeLists.txt`).
  - Cleaned up stale version/roadmap references in [llms.txt](./llms.txt) and [docs/DESIGN-AND-IMPLEMENTATION.md](./docs/DESIGN-AND-IMPLEMENTATION.md).
  - Unified version strings to `0.2.3` across `CMakeLists.txt`, `version.hpp`, `server.json`, and docs.

---

## [0.2.2] — 2026-12-21

### Security & Stability Hardening
- **`MiniJsonParser` Hardening** (`src/adapters/mcp/src/mini_json.hpp`):
  - Enforced recursion nesting depth limit (`kMaxDepth = 64`) to prevent stack overflow on deeply nested inputs.
  - Added strict RFC 8259 number validation (rejecting leading zeros, malformed tokens like `"---"`, truncated exponents, and non-finite `strtod` overflow).
  - Added full UTF-16 surrogate pair decoding (`\uD800`–`\uDBFF` + `\uDC00`–`\uDFFF` → 4-byte UTF-8) and rejected lone surrogates.
- **Exception-Safe Custom AVIO Callbacks** (`src/adapters/ffmpeg/src/ffmpeg_avio_decoder.cpp`):
  - Wrapped `avio_read_callback` and `avio_seek_callback` in `noexcept` + `try/catch (...)` so exceptions thrown by user `IByteStream` implementations never cross FFmpeg C frames (converted cleanly to `AVERROR(EIO)`).
- **`mff-mcp-server` Directory Sandbox & Network Hang Guard** (`mcp_server.hpp`/`.cpp`, `examples/mcp_server/main.cpp`, `ffmpeg_raii.hpp`):
  - Added repeatable `--allow-dir <PATH>` CLI option (plus `--version` / `--help`). When set, all `uri`, `output_dir`, and `output_path` arguments are verified via `weakly_canonical` path-component prefix matching to block `../` traversal and block network URI schemes; default behavior without `--allow-dir` remains backward-compatible.
  - Added a 15-second `AVIOInterruptCB` deadline and `rw_timeout`/`timeout` dictionary options to `open_input()` for network URLs (`http://`, `https://`, `rtsp://`, etc.) to guard against indefinite open/probe hangs.
- **Playback Seek & Error Propagation Fixes** (`src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp`):
  - Reset `SwrContext` (`swr_close` + `swr_init`) during `seek()` so stale resampler FIFO samples do not leak across seeks.
  - Stopped silently ignoring non-`EAGAIN` / non-`EOF` `avcodec_send_packet()` errors (and properly drain-retry on `EAGAIN`).
- **Build & Compliance Cleanup**:
  - Removed hardcoded personal fallback paths (`D:\tools\...`) from `build.bat`.
  - Expanded [THIRD_PARTY_NOTICES.md](./THIRD_PARTY_NOTICES.md) with Appendix A documenting directly enabled static libraries inside the pinned `BtbN/FFmpeg-Builds` DLLs, their license families, and explicitly separated unverified indirect sub-dependencies.
  - Unified version strings to `0.2.2` across `CMakeLists.txt`, `version.hpp`, `mff-mcp-server`, SDL3 OSD, and docs.

---

## [0.2.1] — 2026-12-21

### Added
- **Formal Third-Party License & Notice System**:
  - Added [THIRD_PARTY_NOTICES.md](./THIRD_PARTY_NOTICES.md) separating project MIT source code from bundled FFmpeg (`LGPL-3.0-only`) and SDL3 (`Zlib`) shared DLLs, with exact upstream Corresponding Source commits, `BtbN/FFmpeg-Builds` script commit, embedded `--configure` proof, and system runtime boundaries.
  - Added verbatim upstream license texts under `licenses/`: [LGPL-3.0.txt](./licenses/LGPL-3.0.txt), [GPL-3.0.txt](./licenses/GPL-3.0.txt) (required by LGPL-3.0 §4(b)), and [SDL3-ZLIB.txt](./licenses/SDL3-ZLIB.txt).
  - Added [docs/RELEASE-NOTES-v0.2.1.md](./docs/RELEASE-NOTES-v0.2.1.md) release notes template with complete compliance notices.
- **Version Branching & Selection Guide**:
  - Documented `main` + `release/vX.Y.Z` + `vX.Y.Z` tag + GitHub Release workflow in [README.md](./README.md) and [README.ko.md](./README.ko.md).
  - Enabled GitHub Actions CI triggers on `release/v*` branches.
- **Automated Compliance & Version Consistency Gate**:
  - Extended [scripts/check-docs.mjs](./scripts/check-docs.mjs) to fail if `LICENSE`, `THIRD_PARTY_NOTICES.md`, `licenses/{LGPL-3.0,GPL-3.0,SDL3-ZLIB}.txt`, or `CHANGELOG.md` are missing/invalid, if `release.yml` omits required notices or uses floating `latest` URLs, or if `CMakeLists.txt` and `version.hpp` disagree.
  - Extended [.github/workflows/release.yml](./.github/workflows/release.yml) to assert `--enable-gpl` / `--enable-nonfree` absence at bundle time and fail if any required notice or license file is missing from the release stage.

### Changed
- **Pinned Upstream Dependencies + SHA-256 Verification**:
  - Replaced floating `latest` URLs in [scripts/setup-deps.ps1](./scripts/setup-deps.ps1), [.github/workflows/ci.yml](./.github/workflows/ci.yml), and [.github/workflows/release.yml](./.github/workflows/release.yml) with pinned official artifacts and mandatory SHA-256 checks:
    - FFmpeg LGPL-3.0 Shared: `BtbN/FFmpeg-Builds` `autobuild-2026-11-30-12-45` (`ffmpeg-n8.1.3-1018-g945159fc5b-win64-lgpl-shared-8.1.zip`, 2-year retained monthly build).
    - SDL3 VC Devel & Source: `libsdl-org/SDL` `release-3.4.22`.
- **Single-Source Version String (`0.2.1`)**:
  - Added [src/domain/include/mff/domain/version.hpp](./src/domain/include/mff/domain/version.hpp) (`mff::domain::kVersion = "0.2.1"`).
  - Updated `mff-mcp-server` `initialize` response (`serverInfo.version`, previously hardcoded `0.1.1`) and `Sdl3VideoSink` OSD banner to read `mff::domain::kVersion`.

---

## [0.2.0] — 2026-12-21
- Added SDL3 native player examples (`04_sdl3_video_render`, `05_sdl3_audio_output`, `06_sdl3_av_sync`, `07_sdl3_seek_resync`), `mff::adapter_sdl3`, `PlaybackEngine`, `FfmpegPlaybackSource`, real-time `Tab`/`I` OSD overlay, dynamic BT.709/BT.2020/BT.601 YUV texture colorspace, zero-drop seek & paused seek preview, and 15-second demo GIF in README & GitHub Pages.

## [0.1.1] — 2026-12-13
- Added flexible seek/resize extraction options (`timestamps_sec`, `start_sec`/`end_sec`, `interval_sec`, `even_spread`, `max_width`), input validation, CMake `CTest` (`mff_unit_tests`), 12-case QA script, automated Win64 Release zip, and GitHub Pages showcase.

## [0.1.0] — 2026-12-06
- Initial Clean Architecture C++20 FFmpeg core (`01_media_info`, `02a_video_decode_png`, `02b_hw_decode`, `02c_custom_avio`, `03_audio_to_wav`) and single-binary native C++20 MCP server (`mff-mcp-server`).
