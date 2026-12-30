# Release Notes — `v0.4.1` (2026-12-30)

> **Video Encoding & Container Muxing (`10c_encode_mux`) — Beginner RAII Encode/Mux + Hardware Encoding (`nvenc`/`vaapi`/`videotoolbox`) Comparison**

## Highlights

1. **Reusable RAII `FfmpegVideoMuxEncoder`** (`ffmpeg_video_encoder.hpp` / `.cpp`)
   - Complete zero-leak C++20 encode & mux flow: `avformat_alloc_output_context2` → `avcodec_open2` (with `AV_CODEC_FLAG_GLOBAL_HEADER`, `bit_rate`, `gop_size`, BT.709 color tags) → `avformat_write_header` → `avcodec_send_frame`/`avcodec_receive_packet` → integer `av_packet_rescale_ts` → `av_interleaved_write_frame` → EOF flush → `av_write_trailer`.
   - Supports hardware encoders (`h264_nvenc`, `h264_vaapi` with `AVHWFramesContext` upload, `h264_videotoolbox`) with structured `hw_attempts` fallback diagnostics and LGPL-safe software fallback (`mpeg4` / `libopenh264`).

2. **New Beginner Example: `10c_encode_mux`**
   - Run with zero external media files via `--synthetic` or transcode any input video, and compare SW vs HW via `--compare-hw`:
     ```bash
     ./build/examples/10c_encode_mux/10c_encode_mux --synthetic out_demo.mp4 --bitrate 800000 --gop 15 --json
     ./build/examples/10c_encode_mux/10c_encode_mux --synthetic out_sw.mp4 --hw-encoder auto --compare-hw --json
     ```
   - Includes standardized bilingual EN/KR beginner README, SVG diagram (`docs/assets/diagrams/encode-mux-pipeline.svg`), direct `src/adapters/` links, and `TUTORIAL-PATH.md` / `COOKBOOK-INDEX.md` integration.

3. **Unit Tests & Sanitizer Verification**
   - Added `test_video_encode_mux()` encoding a real MP4, round-trip verifying codec/dimensions/duration/BT.709 color metadata via `FfmpegMediaProbe`, and testing SW vs HW fallback diagnostics under both Release and `ASan`+`UBSan`+`LSan`.

## Third-Party Licensing & Compliance

- **`modern-ffmpeg-cpp` source code**: MIT License (`LICENSE`).
- **Portable Win64 release bundle**: includes pinned official FFmpeg 8.1 LGPL-3.0 shared DLLs (`BtbN/FFmpeg-Builds` `autobuild-2026-11-30-12-45`, SHA-256 verified, no `--enable-gpl`, no `--enable-nonfree`) and official SDL3 `release-3.4.22` (`SDL3.dll`, zlib License).
- Full notices, hashes, and FFmpeg Corresponding Source details are bundled in `THIRD_PARTY_NOTICES.md` and `licenses/`.
