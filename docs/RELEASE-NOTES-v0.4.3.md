# Release Notes — `v0.4.3` (2026-12-30)

> **Completing `v0.4.x`: Reproducible HW vs SW & Seek Accuracy Benchmarks (`10e_decode_seek_bench`) + Synchronization & Drift Architecture Guide (`docs/SYNC-AND-DRIFT-GUIDE.md`)**

## Highlights

1. **Reproducible Benchmark Suite (`FfmpegBenchmarkRunner` & `10e_decode_seek_bench`)**
   - Measures SW vs HW video decode throughput (`fps`, `ms_per_frame`, `hw_vs_sw_speedup`, transparent `hw_attempts` fallback trace) and multi-point Seek accuracy & latency (`mean_abs_error_ms`, `max_abs_error_ms`, `mean_latency_ms`, `p95_latency_ms`) in structured JSON (`schema_version: "1.0"`).
   - Run with zero external media files via `--synthetic` or on any real video:
     ```bash
     ./build/examples/10e_decode_seek_bench/10e_decode_seek_bench --synthetic --json
     ```
   - Includes standardized bilingual EN/KR beginner README, SVG diagram (`docs/assets/diagrams/sync-drift-bench.svg`), `TUTORIAL-PATH.md`, and `COOKBOOK-INDEX.md` integration.

2. **Bilingual Synchronization & Drift Architecture Guide (`docs/SYNC-AND-DRIFT-GUIDE.md`)**
   - Explains Audio Master Clock pacing & drift thresholds, exact integer `Timestamp`/`Rational` VFR accuracy, injectable shared `IClock` for multi-instance sync, 5-step zero-drop Seek & `.` frame stepping, and empirical Windows/synthetic benchmark numbers.

3. **`v0.4.x` Milestone Complete**
   - All `v0.4.x` roadmap items (Integer Timestamps, Injectable Shared `IClock`, Single-Frame Step `.`, `10c_encode_mux` SW+HW, `10d_timeline_inspect` + MCP `inspect_timeline`, and `10e_decode_seek_bench` + `docs/SYNC-AND-DRIFT-GUIDE.md`) are now implemented, verified, and released.

## Third-Party Licensing & Compliance

- **`modern-ffmpeg-cpp` source code**: MIT License (`LICENSE`).
- **Portable Win64 release bundle**: includes pinned official FFmpeg 8.1 LGPL-3.0 shared DLLs (`BtbN/FFmpeg-Builds` `autobuild-2026-11-30-12-45`, SHA-256 verified, no `--enable-gpl`, no `--enable-nonfree`) and official SDL3 `release-3.4.22` (`SDL3.dll`, zlib License).
- Full notices, hashes, and FFmpeg Corresponding Source details are bundled in `THIRD_PARTY_NOTICES.md` and `licenses/`.
