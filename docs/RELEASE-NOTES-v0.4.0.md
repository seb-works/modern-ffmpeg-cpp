# Release Notes — `v0.4.0` (2026-12-30)

> **Precision Foundations for `v0.4.x`: Exact Integer Timestamps (`Rational` + `Timestamp`), Injectable Shared `IClock`, and Single-Frame Stepping (`.`)**

## Highlights

1. **Exact Integer Timestamp Model (`mff/domain/timestamp.hpp`)**
   - Introduced pure C++20 `Rational`, `kNoPts`, `Timestamp` (`int64_t pts`, `dts`, `duration`, `Rational time_base`), and overflow-safe `rescale_timestamp()` with zero FFmpeg header leakage.
   - Wired exact stream `time_base` + integer `pts`/`dts`/`duration` into `VideoFrame` and `AudioBuffer` across `FfmpegPlaybackSource`, `FfmpegVideoDecoder`, `FfmpegAvioVideoDecoder`, and `FfmpegAudioDecoder`, while keeping `pts_sec` and `exact_pts_sec()` backwards-compatible.

2. **Injectable Shared Master Clock (`IClock`) for Multi-Instance Sync**
   - `PlaybackEngineOptions` now accepts `std::shared_ptr<domain::IClock> external_clock` and `external_clock_is_follower`, laying the foundation for synchronized multi-stream playback (`v1.1`+) without any global mutable state.

3. **Analysis Player Single-Frame Step (`.`)**
   - Pressing `.` in `07_sdl3_seek_resync` (`PlayerEvent::StepForward` / `SDLK_PERIOD`) pauses playback, advances exactly one decoded video frame, snaps the master clock to the frame's exact PTS, and refreshes the OSD telemetry.
   - Added `--auto-step-after <N>` and `--auto-step-count <K>` for deterministic headless CI verification.

4. **Verified under Release + `ASan`/`UBSan`/`LSan`**
   - Added `test_integer_timestamp_shared_clock_and_frame_step()` in `tests/unit_tests.cpp`.

## Third-Party Licensing & Compliance

- **`modern-ffmpeg-cpp` source code**: MIT License (`LICENSE`).
- **Portable Win64 release bundle**: includes pinned official FFmpeg 8.1 LGPL-3.0 shared DLLs (`BtbN/FFmpeg-Builds` `autobuild-2026-11-30-12-45`, SHA-256 verified, no `--enable-gpl`, no `--enable-nonfree`) and official SDL3 `release-3.4.22` (`SDL3.dll`, zlib License).
- Full notices, hashes, and FFmpeg Corresponding Source details are bundled in `THIRD_PARTY_NOTICES.md` and `licenses/`.
