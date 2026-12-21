# modern-ffmpeg-cpp (한국어)

[![CI](https://github.com/seb-works/modern-ffmpeg-cpp/actions/workflows/ci.yml/badge.svg)](https://github.com/seb-works/modern-ffmpeg-cpp/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](./LICENSE)

> **🇺🇸 English**: [README.md](./README.md) · **라이브 페이지**: [seb-works.github.io/modern-ffmpeg-cpp](https://seb-works.github.io/modern-ffmpeg-cpp/) · **설계·구현·활용 가이드**: [docs/DESIGN-AND-IMPLEMENTATION.md](./docs/DESIGN-AND-IMPLEMENTATION.md) · **MCP 완전 가이드**: [docs/MCP-GUIDE.md](./docs/MCP-GUIDE.md) · **테스트·QA 가이드**: [docs/TESTING-AND-QA.md](./docs/TESTING-AND-QA.md) · **아키텍처**: [ARCHITECTURE.md](./ARCHITECTURE.md) · **로드맵**: [ROADMAP.md](./ROADMAP.md) · **AI 에이전트**: [AGENTS.md](./AGENTS.md) / [llms.txt](./llms.txt)

**최신 FFmpeg 7/8+ (`libav*`) & SDL3 기반 클린 아키텍처 Modern C++20 미디어 프레임워크 & 실전 쿡북 — Deprecated API 제로, RAII 메모리 안전, CMake 원클릭 빌드.**

<p align="center">
  <img src="./docs/assets/v0.2.0-sdl3-osd-demo.gif" alt="modern-ffmpeg-cpp v0.2.0 — SDL3 네이티브 플레이어 + 실시간 OSD 텔레메트리 + 오디오 마스터 A/V 동기화 + 제로 드롭 Seek" width="720" />
  <br />
  <sub><strong>v0.2.0 실영상 데모 (<code>07_sdl3_seek_resync</code>)</strong>: 1080p <code>HW (d3d11va)</code> 가속 디코딩, <code>Tab</code>/<code>I</code> 실시간 OSD 토글, <code>←</code>/<code>→</code> ±5초 제로 드롭 Seek &amp; 일시정지 프리뷰, <code>Space</code> 일시정지/재개.</sub>
</p>

인터넷의 FFmpeg C/C++ 예제 대부분은 구버전 API(`av_register_all`, `avcodec_decode_video2`, `AVPicture`)라 최신 버전에서 컴파일되지 않거나, 메모리 누수와 UI 코드 뒤섞임 때문에 실무에 바로 쓰기 어렵습니다.

`modern-ffmpeg-cpp`는 **클린 아키텍처(Ports & Adapters)**로 계층을 분리해, 각 단계가 **바로 실행해 볼 수 있는 독립 예제**이면서 동시에 **실무 프로젝트에 그대로 가져다 쓰는 확장형 C++20 미디어 프레임워크**가 되도록 설계했습니다.

---

## 이 프로젝트의 목적

- **Deprecated API 제로**: 최신 FFmpeg 7/8+ API(`avcodec_send_packet` / `avcodec_receive_frame`, `AVChannelLayout`, `swr_alloc_set_opts2`, `av_hwdevice_ctx_create`)와 C++20 RAII 래퍼로 안전하게 구현합니다.
- **프레임워크형 클린 아키텍처**: `domain`과 `application` 계층에 FFmpeg·SDL3 헤더를 완전히 격리해, 출력 어댑터(`PNG`, `WAV`, `SDL3`, 추후 Electron/AI 파이프라인)만 교체해 확장할 수 있습니다.
- **실무 핵심 주제 집중**: 하드웨어 디코딩, 커스텀 `AVIOContext` 메모리 스트림, SDL3 GPU 비디오·`SDL_AudioStream`, 오디오 기준 A/V 동기화, 탐색 및 재동기화까지 단계별로 다룹니다.

---

## 로드맵 & 예제 구성

> 전체 단계별 로드맵 및 후속 과제: [ROADMAP.md](./ROADMAP.md)

### Release `v0.1.1` — 순수 C++20 코어 + 유연한 네이티브 MCP 서버 + 자동화 QA
| # | 예제 | 학습 및 구현 내용 | 상태 |
|---|---|---|---|
| 1-1 | [`01_media_info`](./examples/01_media_info) | RAII 래퍼, 컨테이너·스트림 정보 조회, 최신 `AVChannelLayout` | ✅ 완료 |
| 1-2a | [`02a_video_decode_png`](./examples/02a_video_decode_png) | `send_packet` / `receive_frame`, 다중 `av_seek_frame` (`--timestamps 10,20,30`, `--even`, `--max-width`) | ✅ 완료 |
| 1-2b | [`02b_hw_decode`](./examples/02b_hw_decode) | 하드웨어 가속 디코딩 (`D3D11VA` / `CUDA` / `VideoToolbox` / `VAAPI`) + SW 폴백 | ✅ 완료 |
| 1-2c | [`02c_custom_avio`](./examples/02c_custom_avio) | 커스텀 `AVIOContext` — 파일 경로 없이 메모리 버퍼/스트림에서 직접 디코딩 | ✅ 완료 |
| 1-3 | [`03_audio_to_wav`](./examples/03_audio_to_wav) | 오디오 시작 시점 탐색(`--start`) & `SwrContext` 리샘플링 → 개별 WAV 저장 | ✅ 완료 |
| 1-4 | [`mff-mcp-server`](./examples/mcp_server) | Python/Node 없는 단일 바이너리 네이티브 C++20 MCP 서버 (`timestamps_sec`, `even_spread`, `max_width`, `start_sec`) | ✅ 완료 |
| QA | [`tests/`](./tests) & [`scripts/run-qa.ps1`](./scripts/run-qa.ps1) | CMake `CTest` 단위 테스트(`mff_unit_tests`) + 12케이스 원클릭 QA & 포터블 Win64 릴리스 zip | ✅ 완료 |

### Release `v0.2.0` — 순수 C++20 네이티브 플레이어 (`SDL3` + 실시간 OSD)
| # | 예제 | 학습 및 구현 내용 | 상태 |
|---|---|---|---|
| 2-1 | [`04_sdl3_video_render`](./examples/04_sdl3_video_render) | SDL3 `SDL_Texture` YUV420P GPU 렌더링 + `Tab`/`I` 실시간 OSD 텔레메트리 | ✅ 완료 |
| 2-2 | [`05_sdl3_audio_output`](./examples/05_sdl3_audio_output) | SDL3 `SDL_AudioStream`을 이용한 실시간 오디오 출력 | ✅ 완료 |
| 2-3 | [`06_sdl3_av_sync`](./examples/06_sdl3_av_sync) | 멀티스레드 큐 + **오디오 마스터 클럭 기준** 비디오/오디오 동기화 | ✅ 완료 |
| 2-4 | [`07_sdl3_seek_resync`](./examples/07_sdl3_seek_resync) | **탐색(Seek) 및 재동기화** (`av_seek_frame` + `avcodec_flush_buffers` + 클럭 리셋) | ✅ 완료 |

### Release `v0.3.0` — 스케일, 필터 분석, CUDA & SDL3 GPU 색변환 셰이더
| # | 예제 | 학습 및 구현 내용 | 상태 |
|---|---|---|---|
| 3-1 | `08_sw_scale_colorspace` | SW 스케일(`SwsContext`) & 색공간·색범위 변환 (`BT.601`/`BT.709`) | 📋 예정 |
| 3-2 | `09_audio_filter_convert` | 오디오 변환 & `libavfilter` 필터 (`5.1→Stereo`, `loudnorm`, `atempo`) | 📋 예정 |
| 3-3 | `10_filtergraph_analysis` | `libavfilter` 기반 프레임 데이터 분석 (`signalstats`, `scdet`, `ebur128`) + MCP 연동 | 📋 예정 |
| 3-4 | `11_hw_scale_cuda` | CUDA 하드웨어 스케일(`scale_cuda`) + SW 폴백 | 📋 예정 |
| 3-5 | `12_sdl3_gpu_shader` | SDL3 `SDL_GPU` 색변환·후처리 셰이더 가속 (YUV/NV12/P010→RGB, BT.601/709/2020, Limited↔Full, 실시간 후처리) | 📋 예정 |

### Release `v1.0.0+` — 후속 생태계 확장 (완성된 순수 C++ 프레임워크 재활용)
- **Electron N-API 래핑 & 서비스화**: 완성된 C++ 코어 라이브러리를 `node-addon-api`로 래핑해 Electron 앱/서비스로 확장
- **로컬 AI 자동 자막 (`whisper.cpp`)**: `IAudioSink` 구현체 추가로 메모리 내 실시간 자막 생성
- **RTSP 멀티채널 관제 뷰어**: 네트워크 재연결 `IMediaSource` 구현체 확장

---

## 빠른 시작 (Quick Start)

### 사전 준비 (공식 배포처 프리빌드 동적 라이브러리 전용)
모든 외부 오픈소스 라이브러리는 소스 정적 빌드 대신 **공식 배포처의 동적 라이브러리(`DLL` / `.so` / `.dylib`) + 헤더** 형태로 링크하며, 바이너리는 Git에 포함하지 않습니다.
- **FFmpeg 7.x / 8.x LGPL Shared**: Windows는 [ffmpeg.org](https://ffmpeg.org/download.html) 공식 안내 [BtbN/FFmpeg-Builds](https://github.com/BtbN/FFmpeg-Builds/releases) (`win64-lgpl-shared`), Linux/macOS는 `apt`/`brew`
- **SDL3 Shared** *(Part 2+)*: Windows는 [libsdl-org/SDL 공식 릴리스](https://github.com/libsdl-org/SDL/releases) (`SDL3-devel-*-VC.zip`), Linux/macOS는 `apt`/`brew`

### 빌드 (Windows — MSVC + 공식 DLL)
```powershell
# 방법 1 (추천): 공식 배포처에서 FFmpeg LGPL + SDL3 VC 패키지를 .\third_party\에 자동 설치
.\scripts\setup-deps.ps1

# 방법 2 (수동): 공식 압축 파일을 .\third_party\ffmpeg, .\third_party\sdl3에 풀거나
#                환경변수 FFMPEG_DIR / SDL3_DIR로 기존 경로를 지정

# 한 줄 빌드 (MSVC x64 환경 자동 로드 + 실행 파일 옆에 런타임 DLL 자동 복사):
.\build.bat
.\build\examples\01_media_info\01_media_info.exe path\to\video.mp4
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe path\to\video.mp4 .\out_ts --timestamps 10,20,30 --max-width 1280

# 단위 테스트 + 12케이스 자동화 QA 실행:
.\scripts\run-qa.ps1
```
*(컴파일러 없이 바로 써보고 싶다면 [GitHub Releases](https://github.com/seb-works/modern-ffmpeg-cpp/releases)에서 포터블 Win64 zip을 내려받아 `mff-mcp-server.exe`를 즉시 실행할 수 있습니다!)*
*(CMake는 `FFMPEG_DIR`/`SDL3_DIR` 환경변수 → `.\third_party\<lib>` 순으로 자동 탐색하며, 빌드 후 필요한 `.dll` 파일을 `.exe` 옆에 자동 복사합니다.)*

### 빌드 (Linux / macOS — `pkg-config`)
```bash
sudo apt install build-essential cmake ninja-build pkg-config libavformat-dev libavcodec-dev libavutil-dev libswscale-dev libswresample-dev

cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/examples/01_media_info/01_media_info path/to/video.mp4
./build/examples/02a_video_decode_png/02a_video_decode_png path/to/video.mp4
```

---

## 라이선스 & FFmpeg LGPL 주의사항

- 이 저장소의 소스 코드는 **MIT 라이선스**를 따릅니다.
- **FFmpeg 라이선스**: 상용 비공개 앱에 배포할 때는 `--enable-gpl` 옵션이 없는 **LGPL 동적 링크(Shared) 빌드**를 사용하고, LGPL 요구사항(동적 링크, 라이선스 고지, 사용자가 FFmpeg 공유 라이브러리 교체 가능)을 준수해야 합니다.
