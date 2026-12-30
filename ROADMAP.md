# Roadmap (`modern-ffmpeg-cpp`)

> **🇰🇷 한국어 로드맵은 아래에 함께 포함되어 있습니다.** · Architecture: [ARCHITECTURE.md](./ARCHITECTURE.md) · Changelog: [CHANGELOG.md](./CHANGELOG.md)

`modern-ffmpeg-cpp` prioritizes delivering a clean, production-grade **v1.0.0** embeddable Modern C++20 media engine and frame-accurate analysis/playback toolkit before expanding into post-1.0 flagship features.

Every release follows the **`main` (development) + `release/vX.Y.Z` (frozen version branch; critical hotfixes only) + `vX.Y.Z` tag + GitHub Release** policy, broken down into small weekly shippable patches.

---

## Release Roadmap (English)

### ✅ `v0.1.x` — Pure C++20 Core + Flexible Native MCP Server + Automated QA *(Completed)*
- [x] **1-1 (`01_media_info`)**: Container & stream metadata probe (`--json`)
- [x] **1-2a (`02a_video_decode_png`)**: Fast keyframe & frame-accurate extraction (`--timestamps`, `--start`/`--end`, `--interval`, `--even`, `--max-width`, `--json`)
- [x] **1-2b (`02b_hw_decode`)**: Cross-platform GPU hardware decoding (`D3D11VA` / `CUDA` / `VideoToolbox` / `VAAPI`) with automatic SW fallback & benchmark (`--json`)
- [x] **1-2c (`02c_custom_avio`)**: Custom `AVIOContext` (`IByteStream`) in-memory stream decoding
- [x] **1-3 (`03_audio_to_wav`)**: `SwrContext` (`swr_alloc_set_opts2` + `AVChannelLayout`) resampling to RIFF/WAVE (`48kHz Stereo` / `16kHz Mono`, `--start`, `--json`)
- [x] **1-4 (`mff-mcp-server`)**: Single-binary native C++20 `stdio` JSON-RPC 2.0 MCP server (`probe_media`, `extract_keyframes`, `extract_audio_wav`)
- [x] **QA & Release**: CMake `CTest` (`mff_unit_tests`), GitHub Actions CI (Ubuntu/Windows), portable Win64 Release zip, GitHub Pages

### ✅ `v0.2.x` — SDL3 Native Player, Compliance, Hardening & Complete-Beginner Docs Sprint *(Completed)*
- [x] **`v0.2.0` (`04`–`07`)**: `04_sdl3_video_render` (direct YUV420P GPU upload + BT.709/BT.2020/BT.601 colorspace + `Tab`/`I` real-time `SDL_RenderDebugText` OSD), `05_sdl3_audio_output` (`SDL_AudioStream`), `06_sdl3_av_sync` (Audio Master Clock), `07_sdl3_seek_resync` (zero-drop seek, rapid-seek accumulation, paused preview), 15s demo GIF
- [x] **`v0.2.1`**: Formal license & compliance system (`THIRD_PARTY_NOTICES.md`, `licenses/{LGPL-3.0,GPL-3.0,SDL3-ZLIB}.txt`), pinned official FFmpeg/SDL3 builds with SHA-256 verification, version sync (`mff::domain::kVersion`), `release/vX.Y.Z` branch policy
- [x] **`v0.2.2`**: Security & stability hardening (`MiniJsonParser` depth limit/RFC 8259 numbers/UTF-16 surrogates, `noexcept` `AVIO` C callbacks, `mff-mcp-server --allow-dir` sandbox, network open timeout guard, `SwrContext` seek reset, transitive static-lib notice appendix), Official MCP Registry listing (`io.github.seb-works/modern-ffmpeg-cpp`)
- [x] **`v0.2.3`**: HW decode failure diagnostics (`hw_attempts`, `--hw-device`, `--verbose`/`--ffmpeg-log`, richer codec/`sws` error context), bilingual `docs/GETTING-STARTED.md`, Linux `apt` `libavfilter-dev` fix, doc drift cleanup
- [x] **`v0.2.4`**: Bilingual beginner guides (`docs/HW-DECODE-GUIDE.md`, `docs/FFMPEG-CONCEPTS.md`, `docs/FAQ-TROUBLESHOOTING.md`)
- [x] **`v0.2.5`**: `docs/TUTORIAL-PATH.md`, standardized bilingual example READMEs (`01`–`07` + `mcp_server`) with direct FFmpeg source links & Prev/Next navigation, expanded `check-docs.mjs` gates
- [x] **`v0.2.6`**: `docs/COOKBOOK-INDEX.md` task/API reverse index, `site/index.html` search & tag filter hub, expanded GitHub topics

### ✅ `v0.3.x` — Colorspace Metadata & Conversion Accuracy, Diagnostic Foundations, Filter Graphs & Quality Analysis *(Completed)*
- [x] **`v0.3.0` — `08_sw_scale_colorspace` (Software Scaling & Color Metadata Discipline)**: Reusable RAII `SoftwareScaler` (`sws_alloc_context` + `sws_init_context` + `sws_setColorspaceDetails`), refactored across all FFmpeg adapters, explicit pixel-format/scaling-flag selection, padded `linesize` safety, no silent guessing of unspecified color metadata, honest reporting of `libswscale` gamut/HDR limits + `--synthetic` / `--demo-errors` / `--json` CLI & unit tests *(GPU shader execution is handled in `v0.5.x`)*
- [x] **`v0.3.1` — Probe/MCP Diagnostic Expansion & Early Sanitizer CI**:
  - Expand `FfmpegMediaProbe` (`VideoStreamInfo`) with color metadata, bit depth, profile/level, VFR detection (`r_frame_rate` vs `avg_frame_rate`), `field_order`, and rotation/HDR10 side data
  - Expand `mff-mcp-server`: expose the new probe fields in `probe_media`, expose `hw_device` and `hw_attempts` in `extract_keyframes`, and add **baseline unified diagnostic summary & capability tools** (`diagnose_media` and `inspect_hw_capabilities`)
  - Add an Ubuntu `ASan` + `UBSan` CI job early for continuous memory-safety and undefined-behavior verification
- [x] **`v0.3.2` — `09_audio_filter_convert`**: Reusable RAII `AudioFilterPipeline` (`abuffer` → `volume`/`atempo`/`loudnorm`/custom filter graph → `aformat` → `abuffersink`, channel downmix `5.1 → Stereo/Mono`, EOF drain, `--synthetic` + WAV export + `--json` + SVG diagram + unit tests)
- [x] **`v0.3.3` — `10a_filtergraph_intro` (Filter Graph Intro — Beginner Template)**: Reusable RAII `VideoFilterGraph` (`avfilter_graph_alloc`, `buffer` → `scale`/`format` → `buffersink`, EOF flush, `--synthetic` + `--save-png` + `--json`, EN/KR template + SVG diagram + unit tests)
- [x] **`v0.3.4` — `10b_filtergraph_analysis`**: `libavfilter` video/audio quality analysis (`signalstats=stat=brng`, `scdet`, `blackdetect`, `freezedetect`, `silencedetect`, `ebur128=metadata=1:peak=true`) with pure C++20 **baseline rule-based QC evaluation (`PASS`/`WARN`/`FAIL`, JSON `schema_version: "1.0"`)**, per-frame CSV export, `--synthetic` demo, SVG diagram, unit tests, and MCP `analyze_video_quality`
- [x] **`v0.3.5` — Untagged Frame Colorspace Policy (`SoftwareScaler` / `08_sw_scale_colorspace`)**: Added `UnspecifiedColorPolicy` (`Strict` default with explicit BT.601 warning on untagged HD YUV→RGB vs opt-in `HdBt709Heuristic` configuring `sws_setColorspaceDetails()` to BT.709 for `>=1280x?`/`>=?x720` and SMPTE170M for SD), `--untagged-policy` / `--synthetic-untagged-hd` CLI flags, SDL3 display fallback comparison docs, and unit tests
- [x] **`v0.3.3` — Memory & Crash Debugging Guide (`docs/MEMORY-AND-CRASH-DEBUGGING.md`, EN/KR)**: Practical guide to diagnosing and preventing Top 8 C++ `libav*` memory leaks, lifetime bugs, and `ASan`/`UBSan`/`LSan` findings

### ✅ `v0.4.x` — Integer Timestamps, Encoding/Muxing (SW+HW), Timeline Inspection, Sync Guide & Benchmarks *(Completed)*
- [x] **`v0.4.0` — Integer Timestamp Model**: Exact `int64_t` PTS/DTS/duration + `Rational` `time_base` (`mff/domain/timestamp.hpp`, overflow-safe `rescale_timestamp()`, `pts_sec()`/`exact_pts_sec()`) wired across `VideoFrame`, `AudioBuffer`, and all FFmpeg decode/playback adapters
- [x] **`v0.4.0` — Clock Abstraction for Multi-Instance Sync**: Injectable shared `std::shared_ptr<domain::IClock>` (`external_clock` + `external_clock_is_follower`) in `PlaybackEngine` so multiple independent engine instances can synchronize cleanly without core rewrites
- [x] **`v0.4.1` — `10c_encode_mux` (Encoding & Muxing Intro — Beginner Template + HW Encoding)**: Reusable RAII `FfmpegVideoMuxEncoder` (`avcodec_send_frame`/`avcodec_receive_packet`, bitrate & GOP configuration, `av_packet_rescale_ts`, `av_interleaved_write_frame`, `av_write_trailer`) with **hardware encoding options (`nvenc`/`vaapi`/`videotoolbox`), SW fallback diagnostics, and `--compare-hw`** *(EN/KR template + SVG diagram + unit tests)*
- [x] **`v0.4.2` — `10d_timeline_inspect` (Packet/Frame/GOP Timeline & Side Data)**: Demux-only packet/GOP/bitrate timeline export (JSON/CSV) built on exact integer timestamps, DTS monotonicity/B-frame/VFR checks, stream/packet side data (rotation `DisplayMatrix`, HDR10 `MasteringDisplay` & `ContentLightLevel`), SVG diagram, unit tests, and MCP `inspect_timeline`
- [x] **`v0.4.0` — Analysis Player UX**: Single-frame step forward (`.` key / `PlayerEvent::StepForward`, auto-pause + master clock snap + `--auto-step-after`/`--auto-step-count` QA flags) *(general player convenience UX — fullscreen `F`, playback speed control, audio track switching — is kept and deferred to `v0.7`–`v0.8` candidates)*
- [x] **`v0.4.3` — `10e_decode_seek_bench` & `docs/SYNC-AND-DRIFT-GUIDE.md`**: Reproducible HW vs SW decode throughput & Seek accuracy/latency benchmark CLI (`--synthetic`, `--json`, `FfmpegBenchmarkRunner`) + bilingual EN/KR `docs/SYNC-AND-DRIFT-GUIDE.md` (Audio Master Clock, integer timestamps, shared `IClock`, 5-step Seek, empirical measurements) + SVG diagram & unit tests

### 🎨 `v0.5.x` — GPU Zero-Copy Path, Frame Pool & 10-bit/HDR `SDL_GPU` Shaders
- [ ] **Multi-Instance-Ready Frame Pool & GPU Surface Abstraction**: Replace per-frame CPU `std::vector` allocations with reusable buffer pools and opaque GPU surface handles designed for both single-stream and future parallel multi-stream playback
- [ ] **`11_hw_scale_cuda`**: CUDA hardware GPU scaling (`scale_cuda`, `hwupload_cuda`) with automatic SW fallback
- [ ] **`12_sdl3_gpu_shader`**: SDL3 `SDL_GPU` custom fragment shader combining **colorspace conversion** (`YUV420P`/`NV12`/`P010` → RGB matrix, Limited↔Full range expansion, primaries / HDR tone mapping) and a **real-time video enhancement filter chain** in the **same shader pass**:
  - Filter order & domains: **Temporal Denoise (YUV domain) → Deblocking (YUV domain) → Contrast-Adaptive Sharpening (CAS-style, RGB domain)**
  - Performance & control: lightweight filters designed to run in real time even on entry-level GPUs (**Quadro P620-class**), with per-stage **tunable strength** controls

### 🌐 `v0.6.x` — Network Diagnostics & Unified Diagnostic/QC CLI Core (`mff-qc`)
- [ ] **Cancellation & Network Diagnostics**: Unified `CancellationToken` ↔ `AVIOInterruptCB`, RTSP/HLS/HTTP auto-reconnect, packet loss / PTS-DTS discontinuity / decode corruption detection
- [ ] **Unified Diagnostic & QC CLI Core (`mff-qc`) + Baseline Reporters**: Consolidate baseline checks (probe + quality analysis + timeline + network health check + baseline `PASS`/`WARN`/`FAIL` schema) into a single CLI core with **baseline self-contained HTML and Markdown reporters** (zero external CDN, including a filename masking option for safe log/report sharing), wired into MCP `diagnose_media`

### 🧰 `v0.7.x` — HLS/ABR Checker Core, Linux CLI/Docker Packaging & Baseline Report Samples
- [ ] **HLS/ABR Checker Core**: Baseline HLS manifest, GOP, and keyframe-alignment checks (plus bitrate ladder and colorspace tag sanity checks), paired with bilingual `docs/HLS-NVENC-PRESET-GUIDE.md`
- [ ] **Cross-Platform CLI Packaging**: Portable Linux x64 CLI release archive and official `Dockerfile` for reproducible CI, server, and MCP environments
- [ ] **Public Sample Outputs from Baseline Reporters (3 Sets)**: Reproducible output examples generated by the baseline reporters from synthetic media (HW fallback diagnostic, baseline QC HTML report, and HW vs SW / Seek benchmark)

### 🧩 `v0.8.x` — Community-Driven Refinements & Deferred Player Convenience UX
- [ ] Prioritized features, format/codec edge-case fixes, and analysis/MCP improvements driven directly by community feedback, GitHub Issues, and real-world usage metrics
- [ ] Selective inclusion of general player convenience UX deferred from `v0.4.x` (fullscreen `F`, playback speed control, audio track switching)

### 🏁 `v0.9.x` – `v1.0.0` — Stable Core API Freeze, Golden Corpus & Fuzzing (GA)
- [ ] Freeze SemVer-stable C++20 core headers (`mff::domain`, `mff::application`) and structured `ErrorCode`/result boundary
- [ ] Synthetic deterministic test corpus (VFR, B-frame, 10-bit BT.709/2020, 5.1 audio, black/silence/corrupted segments) with golden JSON regression tests
- [ ] Fuzzing harnesses (`MiniJsonParser`, custom `AVIO` paths) + `TSan` concurrency verification
- [ ] **`v1.0.0` GA Release** with complete architecture/migration documentation

### 🧭 Repository Scope Boundary
This repository covers the reusable **C++20 core engine**, **runnable examples**, **baseline diagnostic tools and reporters**, and **technical documentation**.
Domain-specific QC rule packs, organization-specific deployment/CI templates, and external operational workflow tools are outside the scope of this repository and may be maintained separately.

### 🚫 Non-Goals (Explicitly Out of Scope)
To keep the framework focused, maintainable, and true to its Clean Architecture C++20 mission, the following are intentionally **not** goals of `modern-ffmpeg-cpp`:
- **GUI batch video converter desktop apps** (general consumer transcoding GUIs)
- **Automated short-form / subtitle generator tools** (consumer social-media video generators)
- **DRM integration** (Widevine, FairPlay, PlayReady)
- **Hosted cloud SaaS or always-on managed API servers** (the project ships as local C++20 libraries, standalone CLIs, and local `stdio` MCP binaries)
- **Exhaustive coverage of legacy or obscure codecs** (focus remains on modern mainstream codecs/containers such as H.264/HEVC/AV1/VP9, AAC/Opus/PCM, MP4/MKV/TS/HLS/RTSP)
- **Implementing codecs from scratch or building a full non-linear video editor (NLE)**

### 🚀 Post-`v1.0` Vision: Synchronized Parallel, Distributed & Multi-Projection Playback (`v1.1` – `v3.0`)

After completing `v1.0.0`, the flagship post-1.0 roadmap expands `modern-ffmpeg-cpp` into a synchronized multi-stream, multi-window, distributed, and multi-projection playback architecture built on the no-global-state core, `v0.4` shared `IClock` abstraction, and `v0.5` multi-instance frame pool.

- **#1 Quality Bar**: **Frame-accurate synchronization where multiple displays render as a single unified canvas**, targeting **commercial-grade multi-projection and media-art system** reliability.

| Version | Milestone | Scope |
|---|---|---|
| **`v1.1`** | **Single Render-Texture Multi-Video Compositing** | Decode and composite multiple video sources simultaneously onto a single GPU render texture (side-by-side / grid / overlay layouts) for encoded A/B comparison, ABR rendition inspection, and multi-cam sync |
| **`v1.2`** | **Independent Per-Display Rendering Windows** | Render multiple synchronized outputs across independent windows per display, including projecting a single shared source onto multiple windows with per-view sizing, colorspace, and OSD telemetry |
| **`v1.3`** | **Flexible Multi-Stream Selection & Rendering** | Select one or multiple streams freely from multi-stream media or live streaming sources and render them concurrently with independent or grouped transport controls |
| **`v2.0`** | **Distributed Parallel Synchronized Playback & Fault Handling** | Synchronize playback across independent servers at frame-accurate single-canvas precision: **frame sync** (every display presents the exact same frame number at the exact same instant), **phase/VSync sync**, **decoder & renderer latency equalization**, **long-duration drift measurement & compensation**, and **fault handling** (global wait on node delay or policy-based frame drop & resynchronization) |
| **`v3.0`** | **Multi-Projection Calibration** | Commercial multi-projection optical/display calibration: **edge blending**, **geometric warping**, and **color calibration** (color temperature & gamma) |

- **Functional Scope**:
  - Load and play multiple distinct media contents concurrently under synchronized timing (A/B comparison, ABR rendition verification, multi-cam sync, per-track timing comparison)
  - Render a single decoded/shared content source across multiple independent windows
  - Select one or multiple streams from multi-stream streaming media and render them concurrently in flexible layouts
- **4-Layer Parallel Playback Architecture**:
  - **Source Layer**: Content and stream selection, fan-out, and zero-duplicate source sharing
  - **Session Layer**: Per-stream demuxer, decoder, and packet/frame queues; shared master clock synchronization; both global (grouped) and per-session `seek`, `pause`, and playback speed control
  - **Rendering Layer**: Single composited render texture (`v1.1`), independent multi-window/per-display outputs (`v1.2`), per-view sizing/colorspace/OSD overlays, and multi-projection calibration passes (`v3.0`: edge blending, geometric warping, color temperature & gamma)
  - **Distribution Layer (`v2.0`)**: Cross-server clock synchronization, playback command propagation, scheduled start timestamps, frame & phase/VSync sync, decoder/renderer latency equalization, long-duration drift measurement & compensation, and fault handling (global wait vs. policy-based frame drop & resync)
- **Engine Instance Topology**:
  - One **Engine** instance manages **1 `SyncCoordinator`** and **N `StreamSession`** instances (`1 Engine → 1 SyncCoordinator + N StreamSession`), keeping synchronization policy centralized per engine while isolating per-stream decoding and buffering state.
- **Additional Ecosystem Adapters**:
  - Electron N-API bridge (`node-addon-api`), local AI subtitles (`FFmpeg + whisper.cpp` via `IAudioSink`), RTSP multi-channel low-latency monitoring viewer

### Architectural Guardrails Enforced Now (for `v1.0` & Post-`v1.0` Parallel Playback)
- **No Global Mutable State / No Singletons**: Never introduce global/singleton state that blocks running multiple independent engine, coordinator, `StreamSession`, decoder, or analyzer instances in the same process.
- **Injectable Shared Clock (`v0.4`)**: Keep clock ownership injectable via `IClock` so a `SyncCoordinator` can bind multiple `StreamSession` instances to a common master clock cleanly.
- **Multi-Instance-Aware Frame Pool (`v0.5`)**: Design frame pools and GPU surface handles to avoid allocator contention across concurrent streams and shared multi-window views.

---

## 로드맵 (한국어)

`modern-ffmpeg-cpp`는 후속 확장 기능보다 **임베더블 Modern C++20 미디어 엔진 및 프레임 정확 분석·재생 도구킷의 `v1.0.0` 완성**을 최우선 목표로 합니다.

모든 릴리스는 **`main`(개발) + `release/vX.Y.Z`(버전별 고정 브랜치, 치명적 핫픽스 전용) + `vX.Y.Z` 태그 + GitHub Release** 정책을 따르며, 매주 릴리스 가능한 작은 패치 단위로 진행합니다.

### ✅ `v0.1.x` — 순수 C++20 코어 + 유연한 네이티브 MCP 서버 + 자동화 QA *(완료)*
- [x] `01_media_info`, `02a_video_decode_png`, `02b_hw_decode`, `02c_custom_avio`, `03_audio_to_wav`, `mff-mcp-server`, `CTest`, Ubuntu/Windows CI, 포터블 Win64 릴리스, GitHub Pages

### ✅ `v0.2.x` — SDL3 네이티브 플레이어 · 라이선스 · 보안 하드닝 · 초보자 문서 보강 스프린트 *(완료)*
- [x] **`v0.2.0`**: SDL3 플레이어 4종(`04`~`07`), 동적 BT.709/2020/601 색공간, `Tab`/`I` 실시간 OSD, 오디오 마스터 클럭 A/V 동기화, 제로 드롭 Seek & 일시정지 프리뷰, 15초 데모 GIF
- [x] **`v0.2.1`**: `THIRD_PARTY_NOTICES.md` · `licenses/{LGPL-3.0,GPL-3.0,SDL3-ZLIB}.txt`, 공식 FFmpeg/SDL3 핀닝 + SHA-256 검증, 단일 버전 상수, `release/vX.Y.Z` 브랜치 정책 도입
- [x] **`v0.2.2`**: `MiniJsonParser` 깊이/숫자/서로게이트 하드닝, `AVIO` C 콜백 `noexcept`/`try-catch`, `mff-mcp-server --allow-dir` 샌드박스, 네트워크 오픈 타임아웃 가드, `SwrContext` Seek 리셋, 정적 라이브러리 고지 부록, Official MCP Registry(`io.github.seb-works/modern-ffmpeg-cpp`) 등재
- [x] **`v0.2.3`**: HW 실패 진단 로그(`hw_attempts`, `--hw-device`, `--verbose`/`--ffmpeg-log`, 코덱/`sws` 에러 컨텍스트), 영/한 `docs/GETTING-STARTED.md`, Linux `apt` `libavfilter-dev` 누락 수정, 문서 드리프트 정리
- [x] **`v0.2.4`**: 초보자 핵심 가이드 3종 영/한 신설(`docs/HW-DECODE-GUIDE.md`, `docs/FFMPEG-CONCEPTS.md`, `docs/FAQ-TROUBLESHOOTING.md`)
- [x] **`v0.2.5`**: `docs/TUTORIAL-PATH.md` 신설, 예제 README 10종 표준 템플릿 영/한 동등화(FFmpeg 코드 직링크·Prev/Next), `check-docs.mjs` 확장 게이트
- [x] **`v0.2.6`**: `docs/COOKBOOK-INDEX.md` 작업·API 역색인 신설, `site/index.html` 검색·태그 필터 허브 최신화, GitHub Topics 확충

### ✅ `v0.3.x` — 색공간 메타데이터·변환 정확도 · 진단 기반 · 필터 그래프 · 자동 품질 분석 *(완료)*
- [x] **`v0.3.0` — `08_sw_scale_colorspace`** (**소프트웨어 스케일링 & 색 메타데이터 규율**: 재사용형 RAII `SoftwareScaler`, 어댑터 통합 리팩터링, 명시적 픽셀 포맷·스케일링 플래그·패딩 `linesize` 안전 처리, 미지정 색 메타데이터 임의 추정 금지 및 `libswscale` 색역/HDR 한계 고지 + `--synthetic`/`--demo-errors`/`--json` CLI & 단위 테스트; GPU 셰이더 수행은 `v0.5.x`)
- [x] **`v0.3.1` — 프로브/MCP 진단 확장 & `ASan`+`UBSan` CI 조기 도입**:
  - `FfmpegMediaProbe` 확장: 색공간 메타데이터, 색심도(`bit_depth`), `profile`/`level`, VFR 탐지(`r_frame_rate` vs `avg_frame_rate`), `field_order`, 회전/HDR10 사이드데이터
  - `mff-mcp-server` 진단 확장: `probe_media`에 위 항목 반영, `extract_keyframes`에 `hw_device`·`hw_attempts` 노출, **기본 통합 진단 요약 도구(`diagnose_media`) 및 HW 가용성 점검 도구(`inspect_hw_capabilities`)** 추가
  - Ubuntu `ASan` + `UBSan` CI 잡 조기 도입 (메모리 안전성·미정의 동작 지속 검증)
- [x] **`v0.3.2` — `09_audio_filter_convert`**: 재사용형 RAII `AudioFilterPipeline` (`abuffer` → `volume`/`atempo`/`loudnorm`/사용자 필터 그래프 → `aformat` → `abuffersink`, 채널 다운믹스 `5.1 → Stereo/Mono`, EOF 드레인, `--synthetic`·WAV 출력·`--json`·다이어그램·단위 테스트)
- [x] **`v0.3.3` — `10a_filtergraph_intro` (필터 그래프 입문 — 초보자 문서 템플릿 적용)**: 재사용형 RAII `VideoFilterGraph` (`avfilter_graph_alloc`, `buffer` → `scale`/`format` → `buffersink`, EOF 플러시, `--synthetic`·`--save-png`·`--json`, 영/한 템플릿·다이어그램·단위 테스트)
- [x] **`v0.3.4` — `10b_filtergraph_analysis`**: `libavfilter` 비디오/오디오 품질 분석(`signalstats=stat=brng`, `scdet`, `blackdetect`, `freezedetect`, `silencedetect`, `ebur128=metadata=1:peak=true`) + 순수 C++20 **기본 규칙 기반 QC 판정(`PASS`/`WARN`/`FAIL`, JSON `schema_version: "1.0"`)**, 프레임별 CSV 내보내기, `--synthetic` 데모, 다이어그램, 단위 테스트 및 MCP `analyze_video_quality`
- [x] **`v0.3.5` — 태그 없는 프레임 색공간 정책 (`SoftwareScaler` / `08_sw_scale_colorspace`)**: `UnspecifiedColorPolicy` 도입(`Strict` 기본값: 미추정 + 태그 없는 HD YUV→RGB BT.601 경고, 선택형 `HdBt709Heuristic`: `>=1280`/`>=720` BT.709 · 미만 SMPTE170M으로 `sws_setColorspaceDetails()` 명시 설정 및 `ScaleReport` 기록), `--untagged-policy`·`--synthetic-untagged-hd`, SDL3 렌더러 폴백 비교 문서화 및 단위 테스트
- [x] **`v0.3.3` — `docs/MEMORY-AND-CRASH-DEBUGGING.md` (영/한)**: C++ `libav*` 메모리 누수·수명 오류·크래시 8대 패턴 및 `ASan`/`UBSan`/`LSan` 실무 디버깅 가이드

### ✅ `v0.4.x` — 정수 타임스탬프 · 인코딩/먹싱(SW+HW) · 타임라인 · 동기화 가이드 · 벤치마크 *(완료)*
- [x] **`v0.4.0`** — 정수 `int64_t` PTS/DTS/duration + `Rational` `time_base` 모델(`mff/domain/timestamp.hpp`, 오버플로 안전 `rescale_timestamp()`, `exact_pts_sec()`) 도입 및 전 어댑터 연동
- [x] **`v0.4.0`** — **병렬 재생 확장을 고려한 클럭 추상화(`IClock` 외부 마스터 클럭 주입 `external_clock` / `external_clock_is_follower`)** 구현 및 다중 엔진 단위 테스트
- [x] **`v0.4.1` — `10c_encode_mux` (인코딩·먹싱 입문 — 초보자 문서 템플릿 + HW 인코딩)**: 재사용형 RAII `FfmpegVideoMuxEncoder` (`avcodec_send_frame`/`avcodec_receive_packet`, 비트레이트·GOP 설정, 정수 타임스탬프 기반 `av_packet_rescale_ts`·`av_interleaved_write_frame`·`av_write_trailer`), **HW 인코딩(`nvenc`/`vaapi`/`videotoolbox`) 폴백 진단 및 `--compare-hw` SW vs HW 비교** *(영/한 템플릿·다이어그램·단위 테스트)*
- [x] **`v0.4.2` — `10d_timeline_inspect` (패킷/프레임/GOP 타임라인 & 사이드데이터)**: 정수 타임스탬프 기반 디먹스 전용 패킷·GOP·비트레이트 타임라인(JSON/CSV), DTS 단조성·B-프레임·VFR 판별, 회전(`DisplayMatrix`)·HDR10 사이드데이터 파싱, 다이어그램, 단위 테스트 및 MCP `inspect_timeline`
- [x] **`v0.4.0`** — 플레이어 프레임 스텝(`.`: `PlayerEvent::StepForward`, 자동 일시정지 + 마스터 클럭 스냅 + `--auto-step-after`/`--auto-step-count`) *(일반 플레이어 편의 UX — 전체화면 `F`, 배속, 오디오 트랙 전환 등 — 은 삭제하지 않고 `v0.7`~`v0.8` 후보로 후순위 이동)*
- [x] **`v0.4.3` — `10e_decode_seek_bench` & `docs/SYNC-AND-DRIFT-GUIDE.md`**: 재현 가능한 HW vs SW 디코딩 & Seek 정확도·지연시간 벤치마크 CLI (`--synthetic`, `--json`, `FfmpegBenchmarkRunner`) + 영/한 `docs/SYNC-AND-DRIFT-GUIDE.md` (오디오 마스터 클럭·정수 타임스탬프·공유 `IClock`·실측 벤치마크) + 다이어그램·단위 테스트

### 🎨 `v0.5.x` — GPU 제로카피 · 프레임 풀 · 10-bit/HDR `SDL_GPU` 셰이더 & 화질 개선 체인
- [ ] **다중 인스턴스 병렬 재생을 고려한 프레임 풀(Frame Pool)** 및 불투명 GPU 표면 핸들 추상화
- [ ] `11_hw_scale_cuda` (CUDA GPU 스케일 + SW 폴백)
- [ ] `12_sdl3_gpu_shader` (`SDL_GPU` 단일 셰이더 패스 결합):
  - **색공간 변환**: `YUV420P`/`NV12`/`P010` → RGB 행렬, 레인지 확장, 프라이머리/HDR 톤매핑
  - **화질 개선 필터 체인**: **시간축 노이즈 제거(YUV 도메인) → 디블로킹(YUV 도메인) → 적응형 샤프닝(CAS 계열, RGB 도메인)**을 색공간 변환과 **같은 셰이더 패스**에서 수행
  - **성능·제어 목표**: 저사양 GPU(**Quadro P620급**)에서도 실시간 동작하는 가벼운 필터 위주 설계 및 단계별 **강도 조절 가능**

### 🌐 `v0.6.x` — 네트워크 진단 · 통합 진단/QC CLI 코어 (`mff-qc`) 및 기본 리포터
- [ ] `CancellationToken` ↔ `AVIOInterruptCB` 통합, RTSP/HLS/HTTP 자동 재연결, 패킷 손실·PTS/DTS 불연속·손상 프레임 검출
- [ ] **통합 진단·QC CLI 코어 (`mff-qc`) + 기본 리포터**: 기본 검사(프로브 + 품질 분석 + 타임라인 + 네트워크 헬스체크 + 기본 `PASS`/`WARN`/`FAIL` 판정)와 **기본 자립형 HTML/Markdown 리포터(파일명 마스킹 옵션 포함)** 통합 및 MCP `diagnose_media` 연동

### 🧰 `v0.7.x` — HLS/ABR 점검기 코어 · Linux CLI/Docker 패키징 · 기본 리포터 출력 예시
- [ ] **HLS/ABR 점검기 코어**: 기본 매니페스트·GOP·키프레임 정렬 검사(및 비트레이트 래더·색공간 태그 기본 검사) + 영/한 `docs/HLS-NVENC-PRESET-GUIDE.md`
- [ ] **Linux x64 CLI 릴리스 아카이브 & 공식 `Dockerfile`** (서버·CI·MCP 재현 배포 지원)
- [ ] **기본 리포터 출력 예시 3종** (합성 테스트 영상으로 생성한 HW 폴백 진단, 기본 QC HTML 리포트, 벤치마크 리포트 출력 예시)

### 🧩 `v0.8.x` — 커뮤니티 피드백 및 후순위 플레이어 편의 기능 선택 반영
- [ ] 커뮤니티 피드백·GitHub 이슈·실사용 지표 기반 우선 기능·포맷/엣지케이스 개선
- [ ] `v0.4.x`에서 후순위 이동한 일반 플레이어 편의 기능(전체화면 `F`, 배속, 오디오 트랙 전환 등) 선택 반영

### 🏁 `v0.9.x` ~ `v1.0.0` — 코어 API 동결 · 골든 테스트 코퍼스 · 퍼징 (GA)
- [ ] SemVer 기준 C++20 코어 API 및 에러 모델 동결, 합성 테스트 코퍼스 + 골든 JSON 회귀 테스트, 파서/AVIO 퍼징 + `TSan` 검증 후 **`v1.0.0` GA 완성**

### 🧭 저장소 범위 경계 (Repository Scope Boundary)
이 저장소는 재사용 가능한 **C++20 코어 엔진**, **실행 예제**, **기본 진단 도구 및 기본 리포터**, **기술 문서**를 포함합니다.
도메인별 QC 규칙 팩, 환경별 배포·운영 템플릿, 외부 운영 워크플로 도구는 이 저장소의 범위 밖이며 별도로 유지될 수 있습니다.

### 🚫 비목표 (명시적 범위 제외)
프로젝트의 클린 아키텍처 C++20 정체성과 유지보수성을 지키기 위해 아래 영역은 명시적으로 다루지 않습니다:
- **GUI 일괄 변환기 데스크톱 앱** (일반 소비자용 GUI 변환기)
- **쇼츠·자막 자동 생성 툴** (SNS 숏폼 자동 제작기)
- **DRM 연동** (Widevine, FairPlay, PlayReady)
- **클라우드 SaaS · 상시 운영 API 서버** (로컬 C++20 라이브러리·단독 CLI·로컬 `stdio` MCP 바이너리 원칙 유지)
- **구형·비표준 코덱 전수 대응** (H.264/HEVC/AV1/VP9, AAC/Opus/PCM, MP4/MKV/TS/HLS/RTSP 등 현대 표준 포맷 중심)
- **코덱 자체 구현 및 범용 비선형 영상 편집기(NLE)**

### 🚀 `v1.0` 이후 후속 비전: 병렬 · 분산 · 멀티프로젝션 동기화 재생 (`v1.1` ~ `v3.0`)

`v1.0.0` 완성 이후에는 무전역/무싱글턴 코어 + `v0.4` 공유 클럭 추상화(`IClock`) + `v0.5` 다중 인스턴스 프레임 풀을 바탕으로 단계적인 **병렬·분산·멀티프로젝션 재생 아키텍처**로 확장합니다.

- **1순위 품질 기준**: **여러 화면이 마치 한 장처럼 렌더링되는 프레임 정확 동기화** — **멀티프로젝션·미디어 아트 시스템 급 상용제품 수준**을 목표로 합니다.

| 버전 | 단계 | 핵심 내용 |
|---|---|---|
| **`v1.1`** | **단일 렌더 텍스처 다중 영상 합성 렌더링** | 한 렌더 텍스처 위에 여러 영상을 동시에 합성 렌더링(A/B 인코딩본 비교, ABR rendition 검증, 멀티캠 동기화, 트랙별 타이밍 비교) |
| **`v1.2`** | **디스플레이별 독립 렌더링 창** | 디스플레이마다 독립된 렌더링 창을 구성하고, 단일 콘텐츠의 다중 창 공유 출력 및 뷰별 크기·색공간·오버레이 제어 지원 |
| **`v1.3`** | **멀티 스트림 자유 선택 렌더링** | 멀티 스트림 미디어·스트리밍 중 하나 또는 여러 스트림을 자유롭게 선택해 동시 렌더링(전체/개별 제어 포함) |
| **`v2.0`** | **독립 서버 간 분산 병렬 동기화 재생 & 장애 대응** | 모든 디스플레이가 **같은 프레임 번호를 같은 순간 표시**하는 프레임 동기화, **위상/vsync 동기화**, **디코더·렌더러 지연 균등화**, **장시간 드리프트 측정·보정**, **장애 대응**(노드 지연 시 전체 대기 또는 정책 기반 프레임 드롭과 재동기화) |
| **`v3.0`** | **멀티프로젝션 보정** | **엣지 블렌딩**, **기하 워핑**, **색상 캘리브레이션(색온도·감마)** 등 상용 멀티프로젝션 디스플레이 보정 |

- **기능 범위**:
  - 여러 콘텐츠 동시 로드·재생
  - 하나의 콘텐츠를 여러 창에서 렌더링
  - 스트리밍 멀티 스트림 중 하나 또는 여러 스트림을 선택해 자유롭게 동시 렌더링
- **4계층 아키텍처**:
  - **소스 계층 (Source Layer)**: 콘텐츠/스트림 선택·공유
  - **세션 계층 (Session Layer)**: 스트림별 디먹서·디코더·큐, 공통 클럭 동기화, 전체/개별 seek·일시정지·속도 제어
  - **렌더링 계층 (Rendering Layer)**: 합성 텍스처(`v1.1`), 다중 창(`v1.2`), 뷰별 크기·색공간·오버레이, 멀티프로젝션 보정 패스(`v3.0`: 엣지 블렌딩·기하 워핑·색온도/감마 캘리브레이션)
  - **분산 계층 (Distribution Layer, `v2.0`)**: 서버 간 클럭 동기화, 재생 명령 전파, 시작 시각 예약, 프레임·위상/vsync 동기화, 디코더·렌더러 지연 균등화, 장시간 드리프트 측정·보정, 노드 지연 시 장애 대응(전체 대기 또는 정책 기반 프레임 드롭·재동기화)
- **엔진 인스턴스 구조**:
  - **하나의 엔진 인스턴스가 `SyncCoordinator` 1개와 `StreamSession` 여러 개를 관리하는 구조** (`1 Engine → 1 SyncCoordinator + N StreamSession`)로 설계하여 동기화 정책은 일관되게 통합하고 스트림별 디코딩·버퍼 상태는 완전히 격리합니다.
- **기타 생태계 어댑터**: Electron N-API 브리지, `whisper.cpp` 로컬 AI 자막, RTSP 멀티채널 관제 뷰어

### 지금부터 지키는 핵심 설계 원칙 (`v1.0` 및 병렬 재생 대비)
- **전역 상태 · 싱글턴 금지**: 한 프로세스 안에서 여러 엔진/`SyncCoordinator`/`StreamSession`/디코더/분석기 인스턴스를 동시에 실행하는 것을 막는 전역 가변 상태나 싱글턴을 두지 않습니다.
- **`v0.4` 클럭 추상화 & `v0.5` 프레임 풀**: `SyncCoordinator`가 여러 `StreamSession`에 공통 마스터 클럭(`IClock`)을 주입하고 다중 인스턴스·다중 창이 프레임 풀을 안전하게 사용할 수 있도록 설계합니다.
