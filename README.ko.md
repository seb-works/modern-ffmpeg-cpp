# modern-ffmpeg-cpp (한국어)

[![CI](https://github.com/seb-works/modern-ffmpeg-cpp/actions/workflows/ci.yml/badge.svg)](https://github.com/seb-works/modern-ffmpeg-cpp/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](./LICENSE)
[![seb-works/modern-ffmpeg-cpp MCP server](https://glama.ai/mcp/servers/seb-works/modern-ffmpeg-cpp/badges/score.svg)](https://glama.ai/mcp/servers/seb-works/modern-ffmpeg-cpp)

> **🇺🇸 English**: [README.md](./README.md) · **라이브 페이지**: [seb-works.github.io/modern-ffmpeg-cpp](https://seb-works.github.io/modern-ffmpeg-cpp/) · **시작 가이드**: [docs/GETTING-STARTED.md](./docs/GETTING-STARTED.md) · **학습 경로**: [docs/TUTORIAL-PATH.md](./docs/TUTORIAL-PATH.md) · **작업·API 역색인**: [docs/COOKBOOK-INDEX.md](./docs/COOKBOOK-INDEX.md) · **핵심 개념**: [docs/FFMPEG-CONCEPTS.md](./docs/FFMPEG-CONCEPTS.md) · **HW 디코딩 가이드**: [docs/HW-DECODE-GUIDE.md](./docs/HW-DECODE-GUIDE.md) · **FAQ**: [docs/FAQ-TROUBLESHOOTING.md](./docs/FAQ-TROUBLESHOOTING.md) · **메모리·크래시 디버깅**: [docs/MEMORY-AND-CRASH-DEBUGGING.md](./docs/MEMORY-AND-CRASH-DEBUGGING.md) · **동기화·드리프트 가이드**: [docs/SYNC-AND-DRIFT-GUIDE.md](./docs/SYNC-AND-DRIFT-GUIDE.md) · **설계·구현·활용 가이드**: [docs/DESIGN-AND-IMPLEMENTATION.md](./docs/DESIGN-AND-IMPLEMENTATION.md) · **MCP 완전 가이드**: [docs/MCP-GUIDE.md](./docs/MCP-GUIDE.md) · **테스트·QA 가이드**: [docs/TESTING-AND-QA.md](./docs/TESTING-AND-QA.md) · **아키텍처**: [ARCHITECTURE.md](./ARCHITECTURE.md) · **로드맵**: [ROADMAP.md](./ROADMAP.md) · **변경 이력**: [CHANGELOG.md](./CHANGELOG.md) · **서드파티 라이선스 고지**: [THIRD_PARTY_NOTICES.md](./THIRD_PARTY_NOTICES.md) · **AI 에이전트**: [AGENTS.md](./AGENTS.md) / [llms.txt](./llms.txt)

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

> 원하는 작업이나 FFmpeg API를 바로 찾으려면 **[작업·API 역색인 (`docs/COOKBOOK-INDEX.md`)](./docs/COOKBOOK-INDEX.md)** 또는 **[단계별 학습 경로 (`docs/TUTORIAL-PATH.md`)](./docs/TUTORIAL-PATH.md)**를 이용하세요 · 전체 로드맵: [ROADMAP.md](./ROADMAP.md)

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

### Release `v0.3.0` ~ `v0.3.5` — 소프트웨어 스케일링 · 진단 · 필터 그래프 · 자동 품질 분석 *(완료)*
| # | 예제 | 학습 및 구현 내용 | 상태 |
|---|---|---|---|
| 3-1 | [`08_sw_scale_colorspace`](./examples/08_sw_scale_colorspace) | 재사용형 RAII `SoftwareScaler` (`sws_alloc_context` + `sws_init_context` + `sws_setColorspaceDetails`), 스케일링 플래그 비교, 패딩 `linesize` 안전 복사, 정직한 색 메타데이터 처리 및 `libswscale` 한계 | ✅ 완료 |
| 3-2 | [`09_audio_filter_convert`](./examples/09_audio_filter_convert) | RAII `libavfilter` 오디오 필터 그래프 (`abuffer` → `volume`/`atempo`/`loudnorm` → `aformat` → `abuffersink`), `5.1 → Stereo/Mono` 다운믹스, EOF 플러시 & WAV 출력 (`--synthetic`) | ✅ 완료 |
| 3-3 | [`10a_filtergraph_intro`](./examples/10a_filtergraph_intro) | 단계별 RAII `libavfilter` 비디오 필터 그래프 (`buffer` → `scale`/`format`/`hflip` → `buffersink`), 강한 예외 안전성, EOF 플러시 & PNG 저장 (`--synthetic`) + [`MEMORY-AND-CRASH-DEBUGGING.md`](./docs/MEMORY-AND-CRASH-DEBUGGING.md) | ✅ 완료 |
| 3-4 | [`10b_filtergraph_analysis`](./examples/10b_filtergraph_analysis) | 자동 `libavfilter` 품질 분석 (`signalstats`, `scdet`, `blackdetect`, `freezedetect`, `silencedetect`, `ebur128`), 기본 `PASS`/`WARN`/`FAIL` QC JSON·CSV 및 MCP `analyze_video_quality` (`--synthetic`) | ✅ 완료 |

### Release `v0.4.0` ~ `v0.4.3` — 정수 타임스탬프 · 인코딩/먹싱(SW+HW) · 타임라인 · 벤치마크 *(완료)*
| # | 예제 | 학습 및 구현 내용 | 상태 |
|---|---|---|---|
| 4-1 | [`10c_encode_mux`](./examples/10c_encode_mux) | 입문자용 RAII 비디오 인코딩·MP4/MKV 먹싱 (`avcodec_send_frame`, `bit_rate`, `gop_size`, `av_packet_rescale_ts`, `av_write_trailer`) + HW 인코딩(`nvenc`/`vaapi`/`videotoolbox`) `--compare-hw` | ✅ 완료 |
| 4-2 | [`10d_timeline_inspect`](./examples/10d_timeline_inspect) | 디먹스 전용 패킷/GOP/비트레이트 타임라인, DTS 단조성·B프레임·VFR·회전/HDR10 사이드데이터 (JSON/CSV) 및 MCP `inspect_timeline` | ✅ 완료 |
| 4-3 | [`10e_decode_seek_bench`](./examples/10e_decode_seek_bench) | 재현 가능한 HW vs SW 디코딩 & Seek 정확도·지연시간 벤치마크 (`--synthetic`, `--json`) + [`SYNC-AND-DRIFT-GUIDE.md`](./docs/SYNC-AND-DRIFT-GUIDE.md) | ✅ 완료 |

### Release `v0.3.x` ~ `v1.0.0` — `v1.0` 완성 로드맵 (분석 · 정밀도 · GPU · 안정성)
| 버전 | 핵심 목표 | 상태 |
|---|---|---|
| `v0.2.x` | 라이선스(`v0.2.1`), 보안·MCP(`v0.2.2`), HW 진단(`v0.2.3`), HW/개념/FAQ(`v0.2.4`), `TUTORIAL-PATH`+예제 10종 동등화+`check-docs` 게이트(`v0.2.5`), `COOKBOOK-INDEX`+Pages 검색+Topics(`v0.2.6`) | ✅ 완료 |
| `v0.3.x` | `08_sw_scale_colorspace`(`v0.3.0`, 태그 없는 HD `UnspecifiedColorPolicy` `v0.3.5`), 프로브/MCP 진단 + `ASan`/`UBSan` CI(`v0.3.1`), `09_audio_filter_convert`(`v0.3.2`), `10a_filtergraph_intro` + `MEMORY-AND-CRASH-DEBUGGING.md`(`v0.3.3`), `10b_filtergraph_analysis`(`PASS`/`WARN`/`FAIL` QC JSON·CSV + MCP `analyze_video_quality`, `v0.3.4`) | ✅ 완료 |
| `v0.4.x` | 정수 `int64_t` PTS/`Rational` 타임스탬프·공유 `IClock`·프레임 스텝 `.`(`v0.4.0`), `10c_encode_mux` SW+HW(`v0.4.1`), `10d_timeline_inspect` + MCP `inspect_timeline`(`v0.4.2`), `10e_decode_seek_bench` + `SYNC-AND-DRIFT-GUIDE.md`(`v0.4.3`) | ✅ 완료 |
| `v0.5.x` | 다중 인스턴스 대비 프레임 풀 & GPU 제로카피 추상화, `11_hw_scale_cuda`, `12_sdl3_gpu_shader` (단일 패스 YUV→RGB·레인지·프라이머리/톤매핑 + 강도 조절형 **시간축 노이즈 제거[YUV] → 디블로킹 → CAS 계열 샤프닝[RGB]**, Quadro P620급 실시간 목표) | 📋 예정 |
| `v0.6.x` | 네트워크 진단(`AVIOInterruptCB`, RTSP/HLS 재연결, 손상/불연속 검출)을 **`mff-qc` CLI 코어**(기본 검사 + 파일명 마스킹 포함 기본 자립형 HTML/MD 리포터 + MCP `diagnose_media`)로 통합 | 📋 예정 |
| `v0.7.x` | **HLS/ABR 점검기 코어**(기본 매니페스트·GOP·키프레임 정렬 검사 + `HLS-NVENC-PRESET-GUIDE.md`), Linux x64 CLI 릴리스 아카이브·공식 `Dockerfile`, 기본 리포터 출력 예시 3종 | 📋 예정 |
| `v0.8.x` | 커뮤니티 피드백·이슈 기반 개선 + `v0.4.x`에서 후순위 이동한 일반 플레이어 편의 기능(전체화면·배속·오디오 트랙 전환) 선택 반영 | 📋 예정 |
| `v0.9`~`v1.0` | 안정 C++20 코어 API 동결, 합성 골든 테스트 코퍼스, 퍼징 + `TSan`, **`v1.0.0` GA 완성** *(범위 경계·비목표는 [ROADMAP.md](./ROADMAP.md) 참고)* | 📋 예정 |

### `v1.0` 이후 후속 비전 — 병렬 · 분산 · 멀티프로젝션 동기화 재생 (`v1.1` ~ `v3.0`)
**1순위 품질 기준: 여러 화면이 마치 한 장처럼 렌더링되는 프레임 정확 동기화**(멀티프로젝션·미디어 아트 시스템 급 상용제품 수준 목표)를 향해, **하나의 엔진 인스턴스가 `SyncCoordinator` 1개와 `StreamSession` 여러 개를 관리**하는 4계층 구조(**소스 → 세션 → 렌더링 → 분산 계층**)로 확장합니다:
- **`v1.1`**: 한 렌더 텍스처에 여러 영상 동시 합성 렌더링 (인코딩본 A/B 비교, ABR rendition 검증, 멀티캠 동기화)
- **`v1.2`**: 디스플레이별 독립 렌더링 창 (하나의 콘텐츠를 여러 창에서 공유 출력, 뷰별 크기·색공간·오버레이 제어)
- **`v1.3`**: 멀티 스트림 자유 선택 렌더링 (스트리밍 멀티 스트림 중 하나 또는 여러 스트림을 자유롭게 선택해 동시 렌더링, 전체/개별 seek·일시정지·속도)
- **`v2.0`**: 독립 서버 간 분산 병렬 동기화 재생 및 장애 대응 (모든 디스플레이가 같은 프레임 번호를 같은 순간 표시하는 프레임 동기화, 위상/vsync 동기화, 디코더·렌더러 지연 균등화, 장시간 드리프트 측정·보정, 노드 지연 시 전체 대기 또는 정책 기반 프레임 드롭·재동기화)
- **`v3.0`**: 멀티프로젝션 보정 (**엣지 블렌딩**, **기하 워핑**, **색상 캘리브레이션(색온도·감마)**)
- **기타 생태계 어댑터**: Electron N-API 래핑, `whisper.cpp` 로컬 AI 자막(`IAudioSink`), RTSP 멀티채널 관제 뷰어 *(상세 구조는 [ROADMAP.md](./ROADMAP.md) 참고)*

---

## 빠른 시작 (Quick Start)

> **FFmpeg C++이 처음이신가요?** Windows/Linux/macOS 설치, 5초 테스트 영상 만들기, 첫 실행 4단계가 담긴 [docs/GETTING-STARTED.md](./docs/GETTING-STARTED.md)부터 따라해 보세요.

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
*(컴파일러 없이 바로 써보고 싶다면 [GitHub Releases](https://github.com/seb-works/modern-ffmpeg-cpp/releases)에서 포터블 Win64 zip을 내려받아 `mff-mcp-server.exe`를 즉시 실행할 수 있습니다. 보안상 `--allow-dir C:/path/to/media` 옵션으로 허용 폴더를 제한하는 것을 권장합니다!)*
*(CMake는 `FFMPEG_DIR`/`SDL3_DIR` 환경변수 → `.\third_party\<lib>` 순으로 자동 탐색하며, 빌드 후 필요한 `.dll` 파일을 `.exe` 옆에 자동 복사합니다.)*

### 빌드 (Linux / macOS — `pkg-config`)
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

## 버전 선택 및 릴리스 브랜치 정책

`modern-ffmpeg-cpp`는 사용자가 원하는 버전을 안정적으로 선택해 쓸 수 있도록 **`main`(개발) + `release/vX.Y.Z`(버전별 브랜치) + `vX.Y.Z` 태그 + GitHub Release** 구조로 운영합니다.

| 선택 방식 | 명령어 / 위치 | 추천 대상 |
|---|---|---|
| **포터블 Win64 릴리스 zip** | [GitHub Releases](https://github.com/seb-works/modern-ffmpeg-cpp/releases) (`modern-ffmpeg-cpp-vX.Y.Z-win64.zip`) | 컴파일러 없이 CLI, SDL3 플레이어, `mff-mcp-server.exe`를 바로 체험하려는 사용자 |
| **특정 버전 브랜치 (`release/vX.Y.Z`)** | `git clone -b release/v0.4.3 https://github.com/seb-works/modern-ffmpeg-cpp.git` | 특정 버전을 기준으로 작업하면서 치명적 핫픽스만 받고 싶은 사용자 (평소에는 릴리스 시점 상태 유지) |
| **불변 릴리스 태그 (`vX.Y.Z`)** | `git clone --branch v0.4.3 --depth 1 https://github.com/seb-works/modern-ffmpeg-cpp.git` | CI·감사·재현 빌드를 위해 정확히 고정된 소스 스냅샷이 필요한 사용자 |
| **최신 개발 버전 (`main`)** | `git clone https://github.com/seb-works/modern-ffmpeg-cpp.git` | 최신 기능을 먼저 써보거나 PR로 기여하려는 개발자 |

전체 버전 변경 이력은 [CHANGELOG.md](./CHANGELOG.md)에서 확인할 수 있습니다.

---

## 라이선스 및 서드파티 고지

- **프로젝트 소스 코드 (`modern-ffmpeg-cpp`)**: **MIT 라이선스** ([LICENSE](./LICENSE), Copyright (c) 2026 `seb-works`).
- **번들된 FFmpeg 공유 DLL (포터블 Win64 릴리스)**: **GNU LGPL v3.0** ([licenses/LGPL-3.0.txt](./licenses/LGPL-3.0.txt) 및 [licenses/GPL-3.0.txt](./licenses/GPL-3.0.txt)).
  - 고정 빌드: `BtbN/FFmpeg-Builds` `autobuild-2026-11-30-12-45` (`ffmpeg-n8.1.3-1018-g945159fc5b-win64-lgpl-shared-8.1.zip`, `--enable-version3` 포함, **`--enable-gpl`/`--enable-nonfree` 미포함**, SHA-256 검증).
  - **대응 소스(Corresponding Source)**: FFmpeg `release/8.1` 커밋 `945159fc5ba05803b630b64bfe62ace6d50b85ad` (`https://github.com/FFmpeg/FFmpeg/tree/945159fc5ba05803b630b64bfe62ace6d50b85ad`) 및 `BtbN/FFmpeg-Builds` 빌드 스크립트 커밋 `c749f2e6531ef8ff4b83c5babe7af739d5243aa6`.
  - 공유 DLL(`bin/av*.dll`, `sw*.dll`) 동적 링크 방식이므로 사용자가 ABI 호환 FFmpeg 8.1 공유 라이브러리로 직접 교체할 수 있습니다(LGPL-3.0 §4(d)(1)).
- **번들된 SDL3 (`SDL3.dll`)**: **zlib 라이선스** ([licenses/SDL3-ZLIB.txt](./licenses/SDL3-ZLIB.txt)), 공식 `libsdl-org/SDL` `release-3.4.22` 고정(SHA-256 검증).
- **전체 고지·해시·주의사항**: [THIRD_PARTY_NOTICES.md](./THIRD_PARTY_NOTICES.md)에 전문과 SHA-256 해시, 대응 소스, 하위 정적 코덱 및 특허 주의사항이 정리되어 있으며 모든 포터블 Win64 릴리스 zip에 함께 동봉됩니다. 상용 재배포 시에는 하위 정적 코덱 고지 및 코덱 특허(H.264/HEVC/AAC 등)에 대한 별도 법률 검토가 필요합니다.
