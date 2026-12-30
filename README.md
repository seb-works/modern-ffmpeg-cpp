# modern-ffmpeg-cpp

[![CI](https://github.com/seb-works/modern-ffmpeg-cpp/actions/workflows/ci.yml/badge.svg)](https://github.com/seb-works/modern-ffmpeg-cpp/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](./LICENSE)
[![seb-works/modern-ffmpeg-cpp MCP server](https://glama.ai/mcp/servers/seb-works/modern-ffmpeg-cpp/badges/score.svg)](https://glama.ai/mcp/servers/seb-works/modern-ffmpeg-cpp)

> **🇰🇷 한국어 문서**: [README.ko.md](./README.ko.md) · **Live Page**: [seb-works.github.io/modern-ffmpeg-cpp](https://seb-works.github.io/modern-ffmpeg-cpp/) · **Getting Started**: [docs/GETTING-STARTED.md](./docs/GETTING-STARTED.md) · **Tutorial Path**: [docs/TUTORIAL-PATH.md](./docs/TUTORIAL-PATH.md) · **Cookbook Index**: [docs/COOKBOOK-INDEX.md](./docs/COOKBOOK-INDEX.md) · **FFmpeg Concepts**: [docs/FFMPEG-CONCEPTS.md](./docs/FFMPEG-CONCEPTS.md) · **HW Decode Guide**: [docs/HW-DECODE-GUIDE.md](./docs/HW-DECODE-GUIDE.md) · **FAQ**: [docs/FAQ-TROUBLESHOOTING.md](./docs/FAQ-TROUBLESHOOTING.md) · **Memory & Crash Guide**: [docs/MEMORY-AND-CRASH-DEBUGGING.md](./docs/MEMORY-AND-CRASH-DEBUGGING.md) · **Sync & Drift Guide**: [docs/SYNC-AND-DRIFT-GUIDE.md](./docs/SYNC-AND-DRIFT-GUIDE.md) · **Design & Usage**: [docs/DESIGN-AND-IMPLEMENTATION.md](./docs/DESIGN-AND-IMPLEMENTATION.md) · **MCP Guide**: [docs/MCP-GUIDE.md](./docs/MCP-GUIDE.md) · **Testing & QA**: [docs/TESTING-AND-QA.md](./docs/TESTING-AND-QA.md) · **Architecture**: [ARCHITECTURE.md](./ARCHITECTURE.md) · **Roadmap**: [ROADMAP.md](./ROADMAP.md) · **Changelog**: [CHANGELOG.md](./CHANGELOG.md) · **Third-Party Notices**: [THIRD_PARTY_NOTICES.md](./THIRD_PARTY_NOTICES.md) · **AI Agents**: [AGENTS.md](./AGENTS.md) / [llms.txt](./llms.txt)

**A Clean Architecture Modern C++20 media framework & hands-on cookbook built on FFmpeg 7/8+ (`libav*`) and SDL3 — zero deprecated APIs, RAII memory-safe, one-click CMake build.**

<p align="center">
  <img src="./docs/assets/v0.2.0-sdl3-osd-demo.gif" alt="modern-ffmpeg-cpp v0.2.0 — SDL3 Native Player with Real-time OSD Telemetry, Audio-Master A/V Sync, and Zero-Drop Seek" width="720" />
  <br />
  <sub><strong>v0.2.0 Live Demo (<code>07_sdl3_seek_resync</code>)</strong>: 1080p <code>HW (d3d11va)</code> decode, <code>Tab</code>/<code>I</code> real-time OSD telemetry, <code>←</code>/<code>→</code> ±5s zero-drop seek &amp; paused preview, and <code>Space</code> pause/resume.</sub>
</p>

Most FFmpeg C/C++ tutorials online are 10+ years old, full of removed APIs (`av_register_all`, `avcodec_decode_video2`, `AVPicture`), leak memory, and tangle decoding with UI code.

`modern-ffmpeg-cpp` solves this with a clean **Ports & Adapters** C++20 framework where every step is both a **runnable, self-contained example** and a **reusable library layer** ready for custom players, hardware decoding, custom `AVIOContext` streams, and future bindings (Electron N-API, AI pipelines, RTSP).

---

## Why This Repo?

- **Zero deprecated APIs**: Built against modern FFmpeg 7/8+ (`avcodec_send_packet` / `avcodec_receive_frame`, `AVChannelLayout`, `swr_alloc_set_opts2`, `av_hwdevice_ctx_create`) with C++20 RAII wrappers.
- **Clean Architecture framework**: `domain` and `application` layers have **zero FFmpeg or SDL3 headers** — swap sinks (`PNG`, `WAV`, `SDL3`, or your own UI/AI backend) without changing core logic.
- **Real-world production topics**: Covers hardware decoding, custom `AVIOContext` memory streams, SDL3 GPU video & `SDL_AudioStream`, audio-master A/V sync, and seek + resync.

---

## Roadmap & Examples

> Looking for a specific task or FFmpeg API? Jump straight to the **["I Want To..." Reverse Index (`docs/COOKBOOK-INDEX.md`)](./docs/COOKBOOK-INDEX.md)** or follow the **[Step-by-Step Tutorial Path (`docs/TUTORIAL-PATH.md`)](./docs/TUTORIAL-PATH.md)** · Full roadmap: [ROADMAP.md](./ROADMAP.md)

### Release `v0.1.1` — Pure C++20 Core + Flexible Native MCP Server + Automated QA
| # | Example | What You Learn | Status |
|---|---|---|---|
| 1-1 | [`01_media_info`](./examples/01_media_info) | RAII wrappers, container metadata, streams, modern `AVChannelLayout` | ✅ Done |
| 1-2a | [`02a_video_decode_png`](./examples/02a_video_decode_png) | `send_packet` / `receive_frame`, multi-point `av_seek_frame` (`--timestamps 10,20,30`, `--even`, `--max-width`) | ✅ Done |
| 1-2b | [`02b_hw_decode`](./examples/02b_hw_decode) | GPU hardware decoding (`D3D11VA` / `CUDA` / `VideoToolbox` / `VAAPI`) + SW fallback | ✅ Done |
| 1-2c | [`02c_custom_avio`](./examples/02c_custom_avio) | Custom `AVIOContext` — decode directly from memory buffers / custom streams | ✅ Done |
| 1-3 | [`03_audio_to_wav`](./examples/03_audio_to_wav) | Audio seeking (`--start`), `SwrContext` resampling to standalone WAV (`48kHz Stereo` / `16kHz Mono`) | ✅ Done |
| 1-4 | [`mff-mcp-server`](./examples/mcp_server) | Single-binary Native C++20 MCP server (`timestamps_sec`, `even_spread`, `max_width`, audio `start_sec`) | ✅ Done |
| QA | [`tests/`](./tests) & [`scripts/run-qa.ps1`](./scripts/run-qa.ps1) | CMake `CTest` unit tests (`mff_unit_tests`) + 12-case automated QA & portable Win64 Release zip | ✅ Done |

### Release `v0.2.0` — Pure C++20 Native Playback (`SDL3` + Real-time OSD)
| # | Example | What You Learn | Status |
|---|---|---|---|
| 2-1 | [`04_sdl3_video_render`](./examples/04_sdl3_video_render) | Direct YUV420P GPU rendering (`SDL_Texture`) + `Tab`/`I` real-time OSD telemetry | ✅ Done |
| 2-2 | [`05_sdl3_audio_output`](./examples/05_sdl3_audio_output) | Real-time PCM playback via SDL3 `SDL_AudioStream` | ✅ Done |
| 2-3 | [`06_sdl3_av_sync`](./examples/06_sdl3_av_sync) | Multithreaded queues + Audio Master Clock A/V synchronization | ✅ Done |
| 2-4 | [`07_sdl3_seek_resync`](./examples/07_sdl3_seek_resync) | Seeking (`av_seek_frame` + `avcodec_flush_buffers`) & clock resynchronization | ✅ Done |

### Release `v0.3.0` – `v0.3.5` — Software Scaling, Diagnostics, Filter Graphs & Quality Analysis *(Completed)*
| # | Example | What You Learn | Status |
|---|---|---|---|
| 3-1 | [`08_sw_scale_colorspace`](./examples/08_sw_scale_colorspace) | Reusable RAII `SoftwareScaler` (`sws_alloc_context` + `sws_init_context` + `sws_setColorspaceDetails`), scaling flags, padded `linesize`, honest color metadata & `libswscale` limits | ✅ Done |
| 3-2 | [`09_audio_filter_convert`](./examples/09_audio_filter_convert) | RAII `libavfilter` audio filter graph (`abuffer` → `volume`/`atempo`/`loudnorm` → `aformat` → `abuffersink`), `5.1 → Stereo/Mono` downmix, EOF flush & WAV export (`--synthetic`) | ✅ Done |
| 3-3 | [`10a_filtergraph_intro`](./examples/10a_filtergraph_intro) | Step-by-step RAII `libavfilter` video graph (`buffer` → `scale`/`format`/`hflip` → `buffersink`), strong exception safety, EOF flush & PNG export (`--synthetic`) + [`MEMORY-AND-CRASH-DEBUGGING.md`](./docs/MEMORY-AND-CRASH-DEBUGGING.md) | ✅ Done |
| 3-4 | [`10b_filtergraph_analysis`](./examples/10b_filtergraph_analysis) | Automated `libavfilter` quality analysis (`signalstats`, `scdet`, `blackdetect`, `freezedetect`, `silencedetect`, `ebur128`), baseline `PASS`/`WARN`/`FAIL` QC JSON, CSV export & MCP `analyze_video_quality` (`--synthetic`) | ✅ Done |

### Release `v0.4.0` – `v0.4.3` — Precision Timestamps, Encoding/Muxing (SW+HW), Timeline & Benchmarks *(Completed)*
| # | Example | What You Learn | Status |
|---|---|---|---|
| 4-1 | [`10c_encode_mux`](./examples/10c_encode_mux) | Beginner RAII video encoding & MP4/MKV muxing (`avcodec_send_frame`, `bit_rate`, `gop_size`, `av_packet_rescale_ts`, `av_write_trailer`) + HW encoding (`nvenc`/`vaapi`/`videotoolbox`) `--compare-hw` | ✅ Done |
| 4-2 | [`10d_timeline_inspect`](./examples/10d_timeline_inspect) | Demux-only packet/GOP/bitrate timeline, DTS monotonicity, B-frames, VFR, rotation/HDR10 side data (JSON/CSV) & MCP `inspect_timeline` | ✅ Done |
| 4-3 | [`10e_decode_seek_bench`](./examples/10e_decode_seek_bench) | Reproducible HW vs SW decode throughput & Seek accuracy/latency benchmark (`--synthetic`, `--json`) + [`SYNC-AND-DRIFT-GUIDE.md`](./docs/SYNC-AND-DRIFT-GUIDE.md) | ✅ Done |

### Release `v0.3.x` – `v1.0.0` — Path to `v1.0` GA (Analysis, Precision, GPU & Stability)
| Version | Focus | Status |
|---|---|---|
| `v0.2.x` | Compliance (`v0.2.1`), hardening & MCP Registry (`v0.2.2`), HW diagnostics (`v0.2.3`), HW/Concepts/FAQ guides (`v0.2.4`), `TUTORIAL-PATH` + 10 standardized READMEs + `check-docs` gates (`v0.2.5`), `COOKBOOK-INDEX` + Pages search + topics (`v0.2.6`) | ✅ Done |
| `v0.3.x` | `08_sw_scale_colorspace` (`v0.3.0`, untagged HD `UnspecifiedColorPolicy` `v0.3.5`), Probe/MCP diagnostics + `ASan`/`UBSan` CI (`v0.3.1`), `09_audio_filter_convert` (`v0.3.2`), `10a_filtergraph_intro` + `MEMORY-AND-CRASH-DEBUGGING.md` (`v0.3.3`), `10b_filtergraph_analysis` (`PASS`/`WARN`/`FAIL` QC JSON/CSV + MCP `analyze_video_quality`, `v0.3.4`) | ✅ Done |
| `v0.4.x` | Integer `int64_t` PTS/`Rational` timestamps, injectable shared `IClock`, frame step `.` (`v0.4.0`), `10c_encode_mux` SW+HW (`v0.4.1`), `10d_timeline_inspect` + MCP `inspect_timeline` (`v0.4.2`), `10e_decode_seek_bench` + `SYNC-AND-DRIFT-GUIDE.md` (`v0.4.3`) | ✅ Done |
| `v0.5.x` | Multi-instance-ready frame pool & GPU zero-copy abstraction, `11_hw_scale_cuda`, `12_sdl3_gpu_shader` (single-pass YUV→RGB/range/primaries/HDR + lightweight tunable **Temporal Denoise [YUV] → Deblocking → CAS-style Sharpening [RGB]**, real-time on Quadro P620-class GPUs) | 📋 Planned |
| `v0.6.x` | Network diagnostics (`AVIOInterruptCB`, RTSP/HLS reconnect, corruption/discontinuity detection) consolidated into **`mff-qc` CLI core** (baseline checks + baseline self-contained HTML/MD reporters with filename masking + MCP `diagnose_media`) | 📋 Planned |
| `v0.7.x` | **HLS/ABR checker core** (baseline manifest/GOP/keyframe alignment checks + `HLS-NVENC-PRESET-GUIDE.md`), Linux x64 CLI release archive & official `Dockerfile`, and 3 baseline reporter output samples | 📋 Planned |
| `v0.8.x` | Community-driven refinements from Issues/feedback + selective deferred player convenience UX from `v0.4.x` (fullscreen, speed, audio track switch) | 📋 Planned |
| `v0.9`–`v1.0` | Stable C++20 core API freeze, synthetic golden test corpus, fuzzing + `TSan`, **`v1.0.0` GA** *(scope boundaries & Non-Goals in [ROADMAP.md](./ROADMAP.md))* | 📋 Planned |

### Post-`v1.0` Vision — Synchronized Parallel, Distributed & Multi-Projection Playback (`v1.1` – `v3.0`)
Targeting **commercial-grade multi-projection & media-art system** quality — **#1 priority: frame-accurate synchronization where multiple displays render as a single unified canvas** — built with **1 Engine managing 1 `SyncCoordinator` + N `StreamSession` instances** across four layers (**Source** → **Session** → **Rendering** → **Distribution**):
- **`v1.1`**: Multi-video composited rendering onto a single render texture (A/B comparison, ABR rendition verification, multi-cam sync)
- **`v1.2`**: Independent rendering windows per display (including sharing a single content source across multiple windows with per-view sizing, colorspace, and overlays)
- **`v1.3`**: Flexible multi-stream selection & concurrent rendering from multi-stream streaming media (global and per-session seek/pause/speed)
- **`v2.0`**: Distributed parallel synchronized playback across independent servers + fault handling (exact same frame number at the same instant across displays, phase/VSync sync, decoder/renderer latency equalization, long-duration drift measurement & compensation, global wait or policy-based frame drop & resync on node delay)
- **`v3.0`**: Multi-projection calibration (**edge blending**, **geometric warping**, **color calibration** — color temperature & gamma)
- **Additional Ecosystem Adapters**: Electron N-API bridge, local AI subtitles (`whisper.cpp` via `IAudioSink`), RTSP multi-stream monitoring viewer *(full breakdown in [ROADMAP.md](./ROADMAP.md))*

---

## Quick Start

> **New to FFmpeg C++?** Follow the step-by-step [docs/GETTING-STARTED.md](./docs/GETTING-STARTED.md) guide (Windows / Linux / macOS install, 5-second synthetic test video, and first 4 runs).

### Prerequisites (Official Prebuilt Dynamic Libraries Only)
All third-party open-source dependencies are **dynamically linked (`DLL` / `.so` / `.dylib`)** from official distributions — no binaries committed to Git, no static source vendoring.
- C++20 compiler (MSVC 2022, GCC 11+, or Clang 14+)
- CMake 3.20+ & Ninja
- **FFmpeg 7.x / 8.x LGPL Shared** (Windows: official [BtbN/FFmpeg-Builds](https://github.com/BtbN/FFmpeg-Builds/releases) linked from [ffmpeg.org](https://ffmpeg.org/download.html), Linux/macOS: `apt`/`brew`)
- **SDL3 Shared** *(for Part 2+)* (Windows: official [libsdl-org/SDL Releases](https://github.com/libsdl-org/SDL/releases) `SDL3-devel-*-VC.zip`, Linux/macOS: `apt`/`brew`)

### Build (Windows — MSVC + Official DLLs)
```powershell
# Option 1 (Recommended): auto-download official FFmpeg LGPL + SDL3 VC DLL packages into .\third_party\
.\scripts\setup-deps.ps1

# Option 2 (Manual): extract official packages into .\third_party\ffmpeg and .\third_party\sdl3
#                    OR point FFMPEG_DIR / SDL3_DIR environment variables to your existing folders.

# One-command build (auto-loads MSVC x64 environment & copies runtime DLLs next to .exe):
.\build.bat
.\build\examples\01_media_info\01_media_info.exe path\to\video.mp4
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe path\to\video.mp4 .\out_ts --timestamps 10,20,30 --max-width 1280

# Run unit tests + 12-case automated QA suite:
.\scripts\run-qa.ps1
```
*(No compiler? Download the prebuilt portable Win64 zip from [GitHub Releases](https://github.com/seb-works/modern-ffmpeg-cpp/releases) to run `mff-mcp-server.exe` immediately — passing `--allow-dir C:/path/to/media` is strongly recommended to sandbox MCP file access!)*
*(CMake resolves each dependency in order: `FFMPEG_DIR`/`SDL3_DIR` env var → `.\third_party\<lib>`, and automatically copies required `.dll` files next to each executable.)*

### Build (Linux / macOS — `pkg-config`)
```bash
sudo apt install build-essential cmake ninja-build pkg-config \
  libavformat-dev libavcodec-dev libavutil-dev \
  libswscale-dev libswresample-dev libavfilter-dev

cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/examples/01_media_info/01_media_info path/to/video.mp4
./build/examples/02a_video_decode_png/02a_video_decode_png path/to/video.mp4
```

---

## Versioning & Choosing a Release

`modern-ffmpeg-cpp` uses a **`main` + `release/vX.Y.Z` branch + `vX.Y.Z` tag + GitHub Release** model so you can choose between latest development and a pinned release line:

| Option | Command / Location | Best For |
|---|---|---|
| **Portable Win64 Release Zip** | [GitHub Releases](https://github.com/seb-works/modern-ffmpeg-cpp/releases) (`modern-ffmpeg-cpp-vX.Y.Z-win64.zip`) | Zero-compile evaluation of CLI tools, SDL3 player, and `mff-mcp-server.exe` |
| **Pinned Version Branch** (`release/vX.Y.Z`) | `git clone -b release/v0.4.3 https://github.com/seb-works/modern-ffmpeg-cpp.git` | Staying on a specific minor/patch release (frozen at release; receives critical hotfixes only) |
| **Immutable Release Tag** (`vX.Y.Z`) | `git clone --branch v0.4.3 --depth 1 https://github.com/seb-works/modern-ffmpeg-cpp.git` | Exact, reproducible source snapshot for CI or audits |
| **Latest Development (`main`)** | `git clone https://github.com/seb-works/modern-ffmpeg-cpp.git` | Tracking upcoming features and contributing PRs |

See [CHANGELOG.md](./CHANGELOG.md) for version history and upgrade notes.

---

## License & Third-Party Notices

- **Project Source Code (`modern-ffmpeg-cpp`)**: Licensed under the **MIT License** ([LICENSE](./LICENSE), Copyright (c) 2026 `seb-works`).
- **Bundled FFmpeg Shared DLLs (Portable Win64 Release)**: Licensed under **GNU LGPL v3.0** ([licenses/LGPL-3.0.txt](./licenses/LGPL-3.0.txt) and [licenses/GPL-3.0.txt](./licenses/GPL-3.0.txt)).
  - Pinned build: `BtbN/FFmpeg-Builds` `autobuild-2026-11-30-12-45` (`ffmpeg-n8.1.3-1018-g945159fc5b-win64-lgpl-shared-8.1.zip`, verified with `--enable-version3`, **no** `--enable-gpl`, **no** `--enable-nonfree`, SHA-256 verified).
  - **Corresponding Source**: FFmpeg `release/8.1` commit `945159fc5ba05803b630b64bfe62ace6d50b85ad` (`https://github.com/FFmpeg/FFmpeg/tree/945159fc5ba05803b630b64bfe62ace6d50b85ad`) and `BtbN/FFmpeg-Builds` scripts at commit `c749f2e6531ef8ff4b83c5babe7af739d5243aa6`.
  - Dynamically linked via shared DLLs (`bin/av*.dll`, `sw*.dll`) so end users can replace them with any ABI-compatible FFmpeg 8.1 shared build (LGPL-3.0 §4(d)(1)).
- **Bundled SDL3 (`SDL3.dll`)**: Licensed under the **zlib License** ([licenses/SDL3-ZLIB.txt](./licenses/SDL3-ZLIB.txt)), pinned to official `libsdl-org/SDL` `release-3.4.22` (SHA-256 verified).
- **Full Notices, Hashes & Compliance Details**: See [THIRD_PARTY_NOTICES.md](./THIRD_PARTY_NOTICES.md) (included verbatim in every portable Win64 release zip alongside `licenses/`). Commercial redistributors should independently review transitive static codec notices and media patent obligations.
