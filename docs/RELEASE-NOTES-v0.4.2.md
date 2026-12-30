# Release Notes — `v0.4.2` (2026-12-30)

> **Packet / GOP / Bitrate Timeline & Side Data Inspector (`10d_timeline_inspect`) + MCP `inspect_timeline`**

## Highlights

1. **Pure C++20 `TimelineReport` Model (`mff/domain/timeline_report.hpp`) & RAII `FfmpegTimelineInspector`**
   - Demux-only packet timeline inspection (`av_read_frame`) built on exact integer `Timestamp` (`int64_t` PTS/DTS/duration + `Rational` `time_base`) with zero decode overhead.
   - Computes GOP count, min/avg/max GOP frames, per-GOP bitrate & peak GOP bitrate (`peak_gop_bitrate_kbps`), DTS monotonicity, B-frame presence (`pts != dts`), and VFR detection.
   - Extracts stream `codecpar->coded_side_data` and packet side data (`AV_PKT_DATA_DISPLAYMATRIX` rotation, `AV_PKT_DATA_MASTERING_DISPLAY_METADATA`, `AV_PKT_DATA_CONTENT_LIGHT_LEVEL`).

2. **New Beginner Example: `10d_timeline_inspect`**
   - Run with any media file or zero external files via `--synthetic`:
     ```bash
     ./build/examples/10d_timeline_inspect/10d_timeline_inspect --synthetic --json
     ./build/examples/10d_timeline_inspect/10d_timeline_inspect sample.mp4 --csv packets.csv --gop-csv gops.csv
     ```
   - Includes standardized bilingual EN/KR beginner README, SVG diagram (`docs/assets/diagrams/timeline-gop-inspect.svg`), `TUTORIAL-PATH.md`, and `COOKBOOK-INDEX.md` integration.

3. **Native MCP Tool: `inspect_timeline`**
   - Added `inspect_timeline` (`uri`, optional `max_packets` default `500`, `include_packets` default `false`, honoring `--allow-dir` sandbox) to `mff-mcp-server` and `packaging/mcpb/manifest.json`.

## Third-Party Licensing & Compliance

- **`modern-ffmpeg-cpp` source code**: MIT License (`LICENSE`).
- **Portable Win64 release bundle**: includes pinned official FFmpeg 8.1 LGPL-3.0 shared DLLs (`BtbN/FFmpeg-Builds` `autobuild-2026-11-30-12-45`, SHA-256 verified, no `--enable-gpl`, no `--enable-nonfree`) and official SDL3 `release-3.4.22` (`SDL3.dll`, zlib License).
- Full notices, hashes, and FFmpeg Corresponding Source details are bundled in `THIRD_PARTY_NOTICES.md` and `licenses/`.
