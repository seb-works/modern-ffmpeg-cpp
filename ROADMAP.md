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

### 🚧 `v0.2.x` — SDL3 Native Player, Compliance, Hardening & Cross-Platform Foundation
- [x] **`v0.2.0` (`04`–`07`)**: `04_sdl3_video_render` (direct YUV420P GPU upload + BT.709/BT.2020/BT.601 colorspace + `Tab`/`I` real-time `SDL_RenderDebugText` OSD), `05_sdl3_audio_output` (`SDL_AudioStream`), `06_sdl3_av_sync` (Audio Master Clock), `07_sdl3_seek_resync` (zero-drop seek, rapid-seek accumulation, paused preview), 15s demo GIF
- [x] **`v0.2.1`**: Formal license & compliance system (`THIRD_PARTY_NOTICES.md`, `licenses/{LGPL-3.0,GPL-3.0,SDL3-ZLIB}.txt`), pinned official FFmpeg/SDL3 builds with SHA-256 verification, version sync (`mff::domain::kVersion`), `release/vX.Y.Z` branch policy
- [x] **`v0.2.2`**: Security & stability hardening (`MiniJsonParser` depth limit/RFC 8259 numbers/UTF-16 surrogates, `noexcept` `AVIO` C callbacks, `mff-mcp-server --allow-dir` sandbox, network open timeout guard, `SwrContext` seek reset, transitive static-lib notice appendix), Official MCP Registry listing (`io.github.seb-works/modern-ffmpeg-cpp`)
- [ ] **`v0.2.3`**: OSS governance (`CONTRIBUTING.md`, `SECURITY.md`, issue/PR templates), Linux SDL3 setup script (`scripts/setup-deps.sh`), one-click `.mcpb` bundle packaging in `release.yml`
- [ ] **`v0.2.4`**: Linux `ASan`/`UBSan` CI job + `macos-latest` (Homebrew FFmpeg/SDL3) CI verification

### ⚡ `v0.3.x` — Colorspace, Audio Filters & Automated Quality Analysis
- [ ] **`08_sw_scale_colorspace`**: Explicit software scaling (`SwsContext`) + color space & range conversion (`BT.601`↔`BT.709`, Limited↔Full) with `--json` verification
- [ ] **`09_audio_filter_convert`**: `SwrContext` (`5.1 → Stereo`) + `libavfilter` audio filter graphs (`loudnorm`, `atempo`, `volume`)
- [ ] **`10_filtergraph_analysis`**: `libavfilter` frame/audio quality analysis (`signalstats`, `scdet`, `blackdetect`, `silencedetect`, `ebur128`) with versioned JSON & CSV report export
- [ ] **MCP Expansion**: Expose `analyze_video_quality` and anomaly detection tools in `mff-mcp-server`

### 🎯 `v0.4.x` — Integer Timestamps, Timeline Inspection, Frame-Stepping & Benchmarks
- [ ] **Integer Timestamp Model**: Introduce exact `int64_t` PTS/DTS + `Rational` `time_base` across `mff::domain` (with `pts_sec()` helper) for frame-accurate VFR/B-frame accuracy
- [ ] **Clock Abstraction for Multi-Instance Sync**: Design `IClock` / injectable shared master clock so multiple independent `PlaybackEngine` instances can synchronize cleanly later without core rewrites
- [ ] **Packet/Frame/GOP Timeline & Side Data**: Export packet/frame/GOP/bitrate timelines (JSON/CSV) and side data (rotation, HDR10/Mastering Display) + MCP `inspect_timeline`
- [ ] **Analysis Player UX**: Frame step (`.`), playback speed control, audio track switching, fullscreen (`F`)
- [ ] **Benchmarks**: Reproducible HW vs SW decode & Seek accuracy benchmark CLI (`--json`)

### 🎨 `v0.5.x` — GPU Zero-Copy Path, Frame Pool & 10-bit/HDR `SDL_GPU` Shaders
- [ ] **Multi-Instance-Ready Frame Pool & GPU Surface Abstraction**: Replace per-frame CPU `std::vector` allocations with reusable buffer pools and opaque GPU surface handles designed for both single-stream and future parallel multi-stream playback
- [ ] **`11_hw_scale_cuda`**: CUDA hardware GPU scaling (`scale_cuda`, `hwupload_cuda`) with automatic SW fallback
- [ ] **`12_sdl3_gpu_shader`**: SDL3 `SDL_GPU` custom fragment shaders for YUV420P/NV12/P010 → RGB color conversion (`BT.601`/`709`/`2020`, Limited↔Full), real-time post-processing, and basic HDR tone mapping

### 🌐 `v0.6.x` — Network Streaming Diagnostics & Self-Contained HTML Reports
- [ ] **Cancellation & Network Diagnostics**: Unified `CancellationToken` ↔ `AVIOInterruptCB`, RTSP/HLS/HTTP auto-reconnect, packet loss / PTS-DTS discontinuity / decode corruption detection
- [ ] **Self-Contained HTML Diagnostic Report**: Single-file browser-viewable report (no external CDN) plotting bitrate, GOP, A/V drift, and detected anomalies

### 🧩 `v0.7.x` – `v0.8.x` — User-Driven Refinements & Prioritized Extensions
- [ ] Prioritized features, format/codec edge-case fixes, and analysis/MCP improvements driven directly by community feedback, GitHub Issues, and real-world usage metrics

### 🏁 `v0.9.x` – `v1.0.0` — Stable Core API Freeze, Golden Corpus & Fuzzing (GA)
- [ ] Freeze SemVer-stable C++20 core headers (`mff::domain`, `mff::application`) and structured `ErrorCode`/result boundary
- [ ] Synthetic deterministic test corpus (VFR, B-frame, 10-bit BT.709/2020, 5.1 audio, black/silence/corrupted segments) with golden JSON regression tests
- [ ] Fuzzing harnesses (`MiniJsonParser`, custom `AVIO` paths) + `TSan` concurrency verification
- [ ] **`v1.0.0` GA Release** with complete architecture/migration documentation

### 🚀 Post-`v1.0` Flagship Candidates (Zero Core Rewrites)
- **Synchronized Parallel Playback (Flagship Candidate)**:
  - Side-by-side / synchronized multi-instance playback built on the no-global-state core, `v0.4` shared `IClock` abstraction, and `v0.5` multi-instance frame pool:
    - Encoded output **A/B visual & telemetry comparison** (source vs transcoded / codec shootout)
    - **ABR rendition verification** across bitrate/resolution ladders
    - **Multi-cam synchronized playback**
    - **Per-track timing comparison**
- **Ecosystem Adapters**:
  - Electron N-API bridge (`node-addon-api`)
  - Local AI subtitles (`FFmpeg + whisper.cpp` via `IAudioSink`)
  - RTSP multi-channel low-latency monitoring viewer

### Architectural Guardrails Enforced Now (for `v1.0` & Post-`v1.0` Parallel Playback)
- **No Global Mutable State / No Singletons**: Never introduce global/singleton state that blocks running multiple independent player, decoder, or analyzer instances in the same process.
- **Injectable Shared Clock (`v0.4`)**: Keep clock ownership injectable via `IClock` so multiple playback instances can bind to a common master clock cleanly.
- **Multi-Instance-Aware Frame Pool (`v0.5`)**: Design frame pools and GPU surface handles to avoid allocator contention across concurrent streams.

---

## 로드맵 (한국어)

`modern-ffmpeg-cpp`는 후속 확장 기능보다 **임베더블 Modern C++20 미디어 엔진 및 프레임 정확 분석·재생 도구킷의 `v1.0.0` 완성**을 최우선 목표로 합니다.

모든 릴리스는 **`main`(개발) + `release/vX.Y.Z`(버전별 고정 브랜치, 치명적 핫픽스 전용) + `vX.Y.Z` 태그 + GitHub Release** 정책을 따르며, 매주 릴리스 가능한 작은 패치 단위로 진행합니다.

### ✅ `v0.1.x` — 순수 C++20 코어 + 유연한 네이티브 MCP 서버 + 자동화 QA *(완료)*
- [x] `01_media_info`, `02a_video_decode_png`, `02b_hw_decode`, `02c_custom_avio`, `03_audio_to_wav`, `mff-mcp-server`, `CTest`, Ubuntu/Windows CI, 포터블 Win64 릴리스, GitHub Pages

### 🚧 `v0.2.x` — SDL3 네이티브 플레이어 · 라이선스 · 보안 하드닝 · 크로스플랫폼 기반
- [x] **`v0.2.0`**: SDL3 플레이어 4종(`04`~`07`), 동적 BT.709/2020/601 색공간, `Tab`/`I` 실시간 OSD, 오디오 마스터 클럭 A/V 동기화, 제로 드롭 Seek & 일시정지 프리뷰, 15초 데모 GIF
- [x] **`v0.2.1`**: `THIRD_PARTY_NOTICES.md` · `licenses/{LGPL-3.0,GPL-3.0,SDL3-ZLIB}.txt`, 공식 FFmpeg/SDL3 핀닝 + SHA-256 검증, 단일 버전 상수, `release/vX.Y.Z` 브랜치 정책 도입
- [x] **`v0.2.2`**: `MiniJsonParser` 깊이/숫자/서로게이트 하드닝, `AVIO` C 콜백 `noexcept`/`try-catch`, `mff-mcp-server --allow-dir` 샌드박스, 네트워크 오픈 타임아웃 가드, `SwrContext` Seek 리셋, 정적 라이브러리 고지 부록, Official MCP Registry(`io.github.seb-works/modern-ffmpeg-cpp`) 등재
- [ ] **`v0.2.3`**: `CONTRIBUTING.md`/`SECURITY.md`/이슈·PR 템플릿, Linux SDL3 설치 스크립트(`setup-deps.sh`), `release.yml` 원클릭 `.mcpb` 번들 자동 생성
- [ ] **`v0.2.4`**: Linux `ASan`/`UBSan` CI + `macos-latest` CI 검증

### ⚡ `v0.3.x` — 색공간 · 오디오 필터 · 자동 품질 분석
- [ ] `08_sw_scale_colorspace` (`BT.601`↔`BT.709`, Limited↔Full), `09_audio_filter_convert` (`5.1 → Stereo`, `loudnorm`, `atempo`), `10_filtergraph_analysis` (`signalstats`, `scdet`, `blackdetect`, `silencedetect`, `ebur128`) + JSON/CSV 리포트 + MCP `analyze_video_quality`

### 🎯 `v0.4.x` — 정수 타임스탬프 · 타임라인 · 프레임 스텝 · 벤치마크
- [ ] 정수 `int64_t` PTS/DTS + `Rational` `time_base` 모델 도입
- [ ] **병렬 재생 확장을 고려한 클럭 추상화(`IClock` 외부 마스터 클럭 주입 구조)** 정리
- [ ] 패킷/프레임/GOP/비트레이트 타임라인 및 사이드데이터(회전·HDR10) 덤프 + MCP `inspect_timeline`
- [ ] 플레이어 프레임 스텝(`.`), 배속, 오디오 트랙 전환, 전체화면(`F`) + HW vs SW & Seek 정확도 벤치마크 CLI

### 🎨 `v0.5.x` — GPU 제로카피 · 프레임 풀 · 10-bit/HDR `SDL_GPU` 셰이더
- [ ] **다중 인스턴스 병렬 재생을 고려한 프레임 풀(Frame Pool)** 및 불투명 GPU 표면 핸들 추상화
- [ ] `11_hw_scale_cuda` (CUDA GPU 스케일 + SW 폴백), `12_sdl3_gpu_shader` (`SDL_GPU` YUV420P/NV12/P010 색변환·후처리·기본 HDR 톤매핑 셰이더)

### 🌐 `v0.6.x` — 네트워크 진단 · 자립형 HTML 리포트
- [ ] `CancellationToken` ↔ `AVIOInterruptCB` 통합, RTSP/HLS/HTTP 자동 재연결, 패킷 손실·PTS/DTS 불연속·손상 프레임 검출, 단일 파일 HTML 진단 리포트

### 🧩 `v0.7.x` ~ `v0.8.x` — 사용자 요구 기반 확장
- [ ] 커뮤니티 피드백·GitHub 이슈·실사용 지표에 따라 우선순위가 높은 기능·포맷 대응·분석/MCP 개선 집중 반영

### 🏁 `v0.9.x` ~ `v1.0.0` — 코어 API 동결 · 골든 테스트 코퍼스 · 퍼징 (GA)
- [ ] SemVer 기준 C++20 코어 API 및 에러 모델 동결, 합성 테스트 코퍼스 + 골든 JSON 회귀 테스트, 파서/AVIO 퍼징 + `TSan` 검증 후 **`v1.0.0` GA 완성**

### 🚀 `v1.0` 이후 후속 대표 기능 후보 (코어 무수정 확장)
- **병렬 재생 동기화 (후속 대표 기능 후보)**:
  - 무전역/무싱글턴 코어 + `v0.4` 공유 클럭 추상화 + `v0.5` 프레임 풀 위에서 구현하는 다중 인스턴스 동기화 재생:
    - **인코딩본 A/B 비교** (원본 vs 트랜스코딩/코덱 화질·지표 비교)
    - **ABR rendition 검증** (다중 비트레이트/해상도 레더 동시 확인)
    - **멀티캠(Multi-cam) 동기화**
    - **트랙별 타이밍 비교**
- **생태계 어댑터**: Electron N-API 브리지, `whisper.cpp` 로컬 AI 자막, RTSP 멀티채널 관제 뷰어

### 지금부터 지키는 핵심 설계 원칙 (`v1.0` 및 병렬 재생 대비)
- **전역 상태 · 싱글턴 금지**: 한 프로세스 안에서 여러 플레이어/디코더/분석기 인스턴스를 동시에 실행하는 것을 막는 전역 가변 상태나 싱글턴을 두지 않습니다.
- **`v0.4` 클럭 추상화 & `v0.5` 프레임 풀**: 병렬 재생 동기화를 전제로 외부 마스터 클럭 주입(`IClock`)과 다중 인스턴스 친화적 프레임 풀을 설계합니다.
