# Roadmap (`modern-ffmpeg-cpp`)

> **🇰🇷 한국어 로드맵은 아래에 함께 포함되어 있습니다.** · Architecture: [ARCHITECTURE.md](./ARCHITECTURE.md)

Organized into **shippable milestone releases** so every stage delivers runnable value without scope bloat.

---

## 🚀 Release `v0.1.0` — Pure C++20 Core + Native MCP Server (Zero UI Deps)

- [x] **Architecture & Official DLL Build**: `mff_domain` ← `mff_application` ← `mff_adapter_ffmpeg`, `scripts/setup-deps.ps1`, Ubuntu/Windows CI
- [x] **1-1 (`01_media_info`)**: Media container & stream inspection (`ProbeMediaUseCase`, `--json` supported)
- [x] **1-2a (`02a_video_decode_png`)**: Fast keyframe extraction (default 5 keyframes via `AVDISCARD_NONKEY` / `AV_FRAME_FLAG_KEY`) to PNG (`--json` supported)
- [x] **1-2b (`02b_hw_decode`)**: Hardware-accelerated decoding (`D3D11VA` / `CUDA` / `VideoToolbox` / `VAAPI`) with automatic SW fallback & 4K benchmark (`--json` supported)
- [x] **1-2c (`02c_custom_avio`)**: Custom `AVIOContext` (`IByteStream`) — decode directly from memory buffers / custom byte streams
- [x] **1-3 (`03_audio_to_wav`)**: Audio decoding & `SwrContext` (`swr_alloc_set_opts2`) resampling to standalone WAV (`48kHz Stereo` / `16kHz Mono`)
- [x] **1-4 (`mff-mcp-server`)**: Zero Python/Node single-binary **Native C++20 MCP Server** (`stdio` JSON-RPC 2.0) exposing `probe_media`, HW-accelerated `extract_keyframes` (for Multimodal LLMs), and `extract_audio_wav`

## 🔧 Release `v0.1.1` — Flexible Query Parameters, Edge-Case Validation & Test Automation

- [x] **Flexible Video Extraction (`02a` & MCP)**: Support `timestamps_sec` (e.g. `[10, 20, 30]`), `start_sec`/`end_sec` range, `interval_sec`, `even_spread`, `keyframes_only` toggle, and aspect-preserving `max_width` resize via fast `av_seek_frame`
- [x] **Flexible Audio Extraction (`03` & MCP)**: Support `start_sec` seeking and `stream_index` selection
- [x] **Strict Input & Boundary Validation**: Safe handling for negative timestamps, inverted ranges (`end < start`), out-of-duration seeks, invalid stream indices, and clamped limits
- [x] **Automated Testing & Release Packaging**: Local one-click 12-case QA suite (`scripts/run-qa.ps1`), CMake `CTest` unit tests (`mff_unit_tests`), GitHub Actions portable Win64 Release zip (`.github/workflows/release.yml`), and GitHub Pages site (`site/index.html`)

## 🎬 Release `v0.2.0` — Pure C++20 Native Playback (`SDL3` + Real-time OSD)

- [ ] **2-1 (`04_sdl3_video_render`)**: Direct YUV420P GPU rendering via SDL3 `SDL_Texture` + **hotkey-toggled (`Tab`/`I`) real-time OSD telemetry overlay** (SW/HW decode backend, codec, container, FPS, live GOP, live bitrate, color space, range, bit depth)
- [ ] **2-2 (`05_sdl3_audio_output`)**: Real-time PCM playback via SDL3 `SDL_AudioStream` (`Sdl3AudioSink`)
- [ ] **2-3 (`06_sdl3_av_sync`)**: Multithreaded queues + Audio Master Clock A/V synchronization (`PlaybackEngine`)
- [ ] **2-4 (`07_sdl3_seek_resync`)**: Interactive seeking (`av_seek_frame` + `avcodec_flush_buffers`) with queue flush & clock resynchronization

## ⚡ Release `v0.3.0` — Scaling, Filters, Frame Analysis, CUDA & SDL3 GPU Color Shaders

- [ ] **3-1 (`08_sw_scale_colorspace`)**: Software scaling (`SwsContext`) + color space & range conversion (`BT.601`/`BT.709`, Limited↔Full)
- [ ] **3-2 (`09_audio_filter_convert`)**: Audio conversion (`SwrContext` 5.1 → Stereo) & `libavfilter` chains (`volume`, `atempo`, `loudnorm`)
- [ ] **3-3 (`10_filtergraph_analysis`)**: Frame data analysis via `libavfilter` metadata (`signalstats`, `scdet`, `blackdetect`, `ebur128`) + add `analyze_video_quality` tool to `mff-mcp-server`
- [ ] **3-4 (`11_hw_scale_cuda`)**: CUDA hardware GPU scaling (`scale_cuda`, `hwupload_cuda`) with automatic SW fallback
- [ ] **3-5 (`12_sdl3_gpu_shader`)**: SDL3 `SDL_GPU` custom **color-conversion & post-processing shaders** (GPU YUV420P/NV12/P010 → RGB, BT.601/709/2020 matrix, Limited↔Full range, real-time effects)

## 🌐 Release `v1.0.0+` — Ecosystem Follow-up Adapters (Zero Core Changes)

- [ ] **Electron N-API Bridge & Desktop Service**: Wrap `mff_domain` + `mff_application` + `mff_adapter_ffmpeg` with `node-addon-api`
- [ ] **Local AI Subtitles (`FFmpeg + whisper.cpp`)**: Implement `IAudioSink` for in-memory 16kHz PCM speech-to-text
- [ ] **RTSP Low-Latency Multi-Stream Viewer**: Implement network-reconnecting `IMediaSource` for IP cameras & monitoring

---

## 로드맵 (한국어)

### 🚀 `v0.1.0` — 순수 C++20 코어 + 네이티브 MCP 서버 (UI 의존성 0)
- [x] **아키텍처 & 공식 DLL 빌드**: `mff_domain` ← `mff_application` ← `mff_adapter_ffmpeg`, `setup-deps.ps1`, CI 통과
- [x] **1-1 (`01_media_info`)**: 컨테이너·스트림 조회 (`--json` 지원 완료)
- [x] **1-2a (`02a_video_decode_png`)**: 키프레임 5장 PNG 저장 (`--json` 지원 완료)
- [x] **1-2b (`02b_hw_decode`)**: 하드웨어 가속 디코딩 (`D3D11VA` / `CUDA` / `VideoToolbox` / `VAAPI`) + SW 폴백 & 4K 벤치마크 (`--json` 지원 완료)
- [x] **1-2c (`02c_custom_avio`)**: 커스텀 `AVIOContext` (메모리 버퍼/스트림 직접 디코딩)
- [x] **1-3 (`03_audio_to_wav`)**: 오디오 추출·리샘플링 → 개별 WAV 저장
- [x] **1-4 (`mff-mcp-server`)**: Python/Node 없는 단일 바이너리 **네이티브 C++20 MCP 서버** (`probe_media`, 멀티모달 LLM용 HW `extract_keyframes`, `extract_audio_wav`)

### 🔧 `v0.1.1` — 유연한 조건/인자 처리, 경계 예외 검증 & 테스트 자동화
- [x] **비디오·MCP 조건 확장**: 지정 시점(`timestamps_sec: [10, 20, 30]`), 구간(`start_sec`/`end_sec`), 간격(`interval_sec`), 균등 샘플링(`even_spread`), `keyframes_only`, `max_width` 리사이즈
- [x] **오디오·MCP 조건 확장**: `start_sec` 시작 시점 Seek + `stream_index` 선택
- [x] **경계·예외 조건 검증**: 음수/역전 구간/길이 초과 시점/잘못된 스트림 등 안전한 검증 및 에러 처리
- [x] **테스트 자동화 & 배포 자동화**: 원클릭 12케이스 QA 스크립트(`scripts/run-qa.ps1`), CMake `CTest` 단위 테스트(`mff_unit_tests`), GitHub Release Win64 포터블 zip 자동 패키징, GitHub Pages 랜딩 페이지

### 🎬 `v0.2.0` — 순수 C++20 네이티브 플레이어 (`SDL3` + 실시간 OSD)
- [ ] **2-1 (`04_sdl3_video_render`)**: SDL3 `SDL_Texture` 비디오 렌더링 + **단축키(`Tab`/`I`) 실시간 OSD 오버레이** (SW/HW 디코딩 모드·백엔드, 코덱·컨테이너·FPS·GOP·비트레이트·색공간·색심도)
- [ ] **2-2 (`05_sdl3_audio_output`)**: SDL3 `SDL_AudioStream` 오디오 출력
- [ ] **2-3 (`06_sdl3_av_sync`)**: **오디오 마스터 클럭 기준** 비디오/오디오 동기화
- [ ] **2-4 (`07_sdl3_seek_resync`)**: **탐색(Seek) 및 재동기화** (버퍼/큐 플러시 + 클럭 리셋)

### ⚡ `v0.3.0` — 스케일, 필터 분석, CUDA & SDL3 GPU 색변환 셰이더
- [ ] **3-1 (`08_sw_scale_colorspace`)**: SW 스케일링(`SwsContext`) & 색공간/범위 변환 (`BT.601`/`BT.709`, Limited↔Full)
- [ ] **3-2 (`09_audio_filter_convert`)**: 오디오 변환(`5.1 → Stereo`) 및 오디오 필터 (`volume`, `atempo`, `loudnorm`)
- [ ] **3-3 (`10_filtergraph_analysis`)**: `libavfilter` 프레임 데이터 분석 (`signalstats`, `scdet`, `blackdetect`, `ebur128`) + MCP `analyze_video_quality` 연동
- [ ] **3-4 (`11_hw_scale_cuda`)**: CUDA 하드웨어 스케일(`scale_cuda`) + SW 폴백
- [ ] **3-5 (`12_sdl3_gpu_shader`)**: SDL3 `SDL_GPU` **색변환·후처리 셰이더 가속** (GPU YUV420P/NV12/P010 → RGB, BT.601/709/2020, Limited↔Full + 실시간 후처리)

### 🌐 `v1.0.0+` — 후속 생태계 확장 (코어 수정 0줄)
- [ ] **Electron N-API 래핑 & 서비스화**
- [ ] **`whisper.cpp` 로컬 AI 자동 자막** (`IAudioSink` 확장)
- [ ] **RTSP 멀티채널 저지연 관제 뷰어** (`IMediaSource` 확장)
