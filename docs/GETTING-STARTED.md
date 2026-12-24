# Getting Started (`modern-ffmpeg-cpp`)

> **Jump to Korean / 한국어 가이드 바로가기:** [Part B — 한국어 시작 가이드](#part-b--한국어-시작-가이드)
> Related docs: [README.md](../README.md) · [DESIGN-AND-IMPLEMENTATION.md](./DESIGN-AND-IMPLEMENTATION.md) · [MCP-GUIDE.md](./MCP-GUIDE.md) · [ROADMAP.md](../ROADMAP.md)

This guide takes a complete beginner from **zero setup** to **building, generating a test clip, and running your first modern FFmpeg 7/8+ C++20 examples** in under 10 minutes.

---

## Part A — English Getting Started Guide

### 1. Choose Your Path

| Path | Best For | Time |
|---|---|---|
| **Option A: Portable Win64 Release Zip** *(no compiler)* | Trying the CLI tools, SDL3 player, or `mff-mcp-server.exe` immediately on Windows | ~2 min |
| **Option B: Build from Source** *(Windows / Linux / macOS)* | Reading, modifying, and embedding C++20 FFmpeg code in your own project | ~5–10 min |

- For **Option A**, download `modern-ffmpeg-cpp-vX.Y.Z-win64.zip` from [GitHub Releases](https://github.com/seb-works/modern-ffmpeg-cpp/releases), extract it, and skip directly to [Step 4 (Create a 5-Second Test Video)](#4-no-video-file-handy-generate-a-5-second-test-clip).

---

### 2. Install Dependencies (Official Shared Libraries Only)

`modern-ffmpeg-cpp` dynamically links official prebuilt FFmpeg (LGPL shared) and optional SDL3 shared libraries.

#### Windows (MSVC 2022 + CMake 3.20+ + Ninja)
1. Install **Visual Studio 2022** (or Build Tools) with **Desktop development with C++**, plus `cmake` and `ninja`.
2. Clone the repository and run the pinned SHA-256 dependency installer:
```powershell
git clone https://github.com/seb-works/modern-ffmpeg-cpp.git
cd modern-ffmpeg-cpp
.\scripts\setup-deps.ps1
```
This downloads official pinned FFmpeg LGPL shared DLLs into `.\third_party\ffmpeg` and SDL3 VC devel into `.\third_party\sdl3`.

#### Ubuntu / Debian (Linux)
Install the C++20 toolchain and **all 6 required FFmpeg `-dev` libraries** (including `libavfilter-dev`):
```bash
sudo apt update
sudo apt install -y build-essential cmake ninja-build pkg-config \
  libavformat-dev libavcodec-dev libavutil-dev \
  libswscale-dev libswresample-dev libavfilter-dev
```
*(Optional: install `ffmpeg` CLI if you want to generate synthetic test clips, and install SDL3 dev packages or build SDL3 into `./third_party/sdl3` if you want the `04`–`07` SDL3 player examples. Without SDL3, CMake automatically builds Part 1 CLI tools, `mff-mcp-server`, and unit tests cleanly.)*

#### macOS (Homebrew)
```bash
brew install cmake ninja pkg-config ffmpeg sdl3
```

---

### 3. Build & Verify with `CTest`

#### Windows
```powershell
# Auto-loads MSVC x64 environment, builds all targets, and copies runtime DLLs next to .exe
.\build.bat
ctest --test-dir build --output-on-failure
```

#### Linux / macOS
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Expected test result:
```text
1/1 Test #1: mff_unit_tests ...................   Passed
```

> **Seeing `SDL3 not detected — skipping v0.2.0 SDL3 player examples (04..07)`?**
> That is **not an error**. Part 1 examples (`01`–`03`), `mff-mcp-server`, and `mff_unit_tests` do not depend on SDL3 and still build and pass normally.

---

### 4. No Video File Handy? Generate a 5-Second Test Clip

If you have the `ffmpeg` CLI installed, generate a tiny 720p H.264 + AAC test video with visible moving test bars and a 440 Hz tone in 1 second:

```bash
ffmpeg -y -f lavfi -i testsrc2=size=1280x720:rate=30:duration=5 \
  -f lavfi -i sine=frequency=440:sample_rate=48000:duration=5 \
  -c:v libx264 -pix_fmt yuv420p -g 30 -c:a aac -shortest sample_test.mp4
```

*(Note: this command only creates a local temporary file for testing — never commit `.mp4` files to Git.)*

---

### 5. Your First 4 Runs (Step-by-Step)

![FFmpeg 7/8+ full media pipeline diagram: input container or custom AVIO stream demuxed by libavformat into AVPacket, decoded by libavcodec into AVFrame, and routed to libswscale/SDL3 video or libswresample/WAV audio outputs](./assets/diagrams/media-pipeline.svg)

Replace `./build/...` with `.\build\...\<name>.exe` on Windows.

#### Run 1 — Inspect Container & Streams (`01_media_info`)
```bash
./build/examples/01_media_info/01_media_info sample_test.mp4
# Machine-readable JSON output:
./build/examples/01_media_info/01_media_info sample_test.mp4 --json
```
*Where to read the FFmpeg code*: [src/adapters/ffmpeg/src/ffmpeg_media_probe.cpp](../src/adapters/ffmpeg/src/ffmpeg_media_probe.cpp)

#### Run 2 — Extract Keyframes to PNG (`02a_video_decode_png`)
```bash
./build/examples/02a_video_decode_png/02a_video_decode_png sample_test.mp4 ./out_png --timestamps 1,2.5,4 --max-width 640
```
*Where to read the FFmpeg code*: [src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp](../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp)

#### Run 3 — Test Hardware Decoding + Diagnostic Fallback Logs (`02b_hw_decode`)
```bash
./build/examples/02b_hw_decode/02b_hw_decode sample_test.mp4 --mode auto --verbose
# Or inspect exact HW attempt diagnostics as JSON:
./build/examples/02b_hw_decode/02b_hw_decode sample_test.mp4 --mode auto --json
```
If your machine has no compatible GPU (e.g., headless server or VM), `02b_hw_decode` safely falls back to `SW (cpu)` and prints exact `[hw-diag]` failure reasons (backend, stage, FFmpeg error code, and `av_strerror` text). On Linux with multiple GPUs, pass `--hw-device /dev/dri/renderD128`.

#### Run 4 — Play Video + Audio + Live OSD + Seek (`07_sdl3_seek_resync`, requires SDL3)
```bash
./build/examples/07_sdl3_seek_resync/07_sdl3_seek_resync sample_test.mp4
```
- `Tab` / `I`: Toggle real-time telemetry OSD (backend, codec, FPS, GOP, bitrate, colorspace, A/V drift)
- `Space`: Pause / Resume · `Left` / `Right`: Seek ±5s · `Esc` / `Q`: Quit
- Headless Linux verification: `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/examples/07_sdl3_seek_resync/07_sdl3_seek_resync sample_test.mp4 --max-frames 15 --fast`

---

### 6. Quick Troubleshooting & Next Steps

- **`Package 'libavfilter' not found` on Linux**: Make sure `libavfilter-dev` is installed alongside the other 5 `lib*-dev` packages.
- **Want to understand the Clean Architecture and FFmpeg 7/8+ idioms?** Read [DESIGN-AND-IMPLEMENTATION.md](./DESIGN-AND-IMPLEMENTATION.md) and [ARCHITECTURE.md](../ARCHITECTURE.md).
- **Want to connect AI agents (`Antigravity`, `Claude Desktop`, `Cursor`)?** Read [MCP-GUIDE.md](./MCP-GUIDE.md).
- **Want to see what comes next?** Read [ROADMAP.md](../ROADMAP.md).

---

## Part B — 한국어 시작 가이드

이 문서는 FFmpeg C++ 개발이 처음인 분도 **설치 → 빌드 → 테스트 영상 생성 → 첫 예제 실행**까지 10분 안에 성공할 수 있도록 정리한 입문 가이드입니다.

### 1. 시작 방식 선택

| 방식 | 추천 대상 | 소요 시간 |
|---|---|---|
| **방법 A: 포터블 Win64 릴리스 Zip** *(컴파일 불필요)* | Windows에서 CLI·SDL3 플레이어·`mff-mcp-server.exe`를 바로 체험하고 싶은 경우 | 약 2분 |
| **방법 B: 소스 직접 빌드** *(Windows / Linux / macOS)* | C++20 FFmpeg 코드를 직접 읽고 수정하거나 내 프로젝트에 임베딩하려는 경우 | 약 5~10분 |

- **방법 A**는 [GitHub Releases](https://github.com/seb-works/modern-ffmpeg-cpp/releases)에서 `modern-ffmpeg-cpp-vX.Y.Z-win64.zip`을 받아 압축을 푼 뒤 [4단계(5초 테스트 영상 만들기)](#4-테스트할-영상이-없다면-5초-합성-클립-만들기)로 바로 넘어가면 됩니다.

---

### 2. 의존성 설치 (공식 동적 라이브러리 전용)

`modern-ffmpeg-cpp`는 공식 배포처의 FFmpeg(LGPL 공유 라이브러리)와 선택적 SDL3 공유 라이브러리만 동적 링크합니다.

#### Windows (MSVC 2022 + CMake 3.20+ + Ninja)
1. **Visual Studio 2022**(또는 Build Tools)의 **C++를 사용한 데스크톱 개발** 워크로드, `cmake`, `ninja`를 설치합니다.
2. 저장소를 클론하고 SHA-256 검증이 포함된 의존성 설치 스크립트를 실행합니다:
```powershell
git clone https://github.com/seb-works/modern-ffmpeg-cpp.git
cd modern-ffmpeg-cpp
.\scripts\setup-deps.ps1
```
공식 FFmpeg LGPL DLL은 `.\third_party\ffmpeg`, SDL3 VC 개발 패키지는 `.\third_party\sdl3`에 자동 배치됩니다.

#### Ubuntu / Debian (Linux)
C++20 빌드 도구와 **필수 FFmpeg `-dev` 패키지 6종(`libavfilter-dev` 포함)**을 모두 설치합니다:
```bash
sudo apt update
sudo apt install -y build-essential cmake ninja-build pkg-config \
  libavformat-dev libavcodec-dev libavutil-dev \
  libswscale-dev libswresample-dev libavfilter-dev
```
*(선택: 테스트 영상을 직접 만들려면 `ffmpeg` 패키지를 함께 설치하세요. SDL3가 없어도 Part 1 CLI 도구·`mff-mcp-server`·단위 테스트는 오류 없이 정상 빌드됩니다.)*

#### macOS (Homebrew)
```bash
brew install cmake ninja pkg-config ffmpeg sdl3
```

---

### 3. 빌드 및 `CTest` 검증

#### Windows
```powershell
# MSVC x64 환경 자동 로드 + 전체 빌드 + .exe 옆에 런타임 DLL 자동 복사
.\build.bat
ctest --test-dir build --output-on-failure
```

#### Linux / macOS
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

정상 통과 시 출력:
```text
1/1 Test #1: mff_unit_tests ...................   Passed
```

> **`SDL3 not detected — skipping v0.2.0 SDL3 player examples (04..07)` 메시지가 보인다면?**
> **에러가 아닙니다.** Part 1 예제(`01`~`03`), `mff-mcp-server`, `mff_unit_tests`는 SDL3 없이도 정상 빌드·실행됩니다.

---

### 4. 테스트할 영상이 없다면? 5초 합성 클립 만들기

`ffmpeg` CLI가 설치되어 있다면 1초 만에 720p H.264 영상 + 440Hz 오디오가 들어 있는 테스트 MP4를 만들 수 있습니다:

```bash
ffmpeg -y -f lavfi -i testsrc2=size=1280x720:rate=30:duration=5 \
  -f lavfi -i sine=frequency=440:sample_rate=48000:duration=5 \
  -c:v libx264 -pix_fmt yuv420p -g 30 -c:a aac -shortest sample_test.mp4
```

*(생성된 `.mp4` 파일은 로컬 테스트 전용이며 Git에 커밋하지 마세요.)*

---

### 5. 첫 실행 4단계 따라하기

![FFmpeg 7/8+ 전체 미디어 파이프라인 다이어그램: 입력 컨테이너 또는 커스텀 AVIO에서 libavformat 디먹싱으로 AVPacket 분리, libavcodec 디코딩으로 AVFrame 생성 후 libswscale/SDL3 비디오 및 libswresample/WAV 오디오 출력으로 이어지는 흐름](./assets/diagrams/media-pipeline.svg)

Windows에서는 `./build/...` 대신 `.\build\...\<이름>.exe`를 실행하세요.

#### 1단계 — 컨테이너·스트림 메타데이터 확인 (`01_media_info`)
```bash
./build/examples/01_media_info/01_media_info sample_test.mp4
# 자동화·스크립트용 JSON 출력:
./build/examples/01_media_info/01_media_info sample_test.mp4 --json
```
*실제 FFmpeg 구현 코드 읽기*: [src/adapters/ffmpeg/src/ffmpeg_media_probe.cpp](../src/adapters/ffmpeg/src/ffmpeg_media_probe.cpp)

#### 2단계 — 지정 시점 키프레임 PNG 추출 (`02a_video_decode_png`)
```bash
./build/examples/02a_video_decode_png/02a_video_decode_png sample_test.mp4 ./out_png --timestamps 1,2.5,4 --max-width 640
```
*실제 FFmpeg 구현 코드 읽기*: [src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp](../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp)

#### 3단계 — 하드웨어 디코딩 & 실패 진단 로그 확인 (`02b_hw_decode`)
```bash
./build/examples/02b_hw_decode/02b_hw_decode sample_test.mp4 --mode auto --verbose
# JSON으로 HW 시도 이력(hw_attempts) 확인:
./build/examples/02b_hw_decode/02b_hw_decode sample_test.mp4 --mode auto --json
```
GPU가 없는 서버·VM 환경에서는 에러로 죽지 않고 `SW (cpu)`로 자동 전환되며, 각 백엔드가 **어느 단계(`hw_config`, `hwdevice_ctx_create`, `avcodec_open2`)에서 어떤 FFmpeg 에러 코드로 실패했는지** `[hw-diag]`로 투명하게 출력합니다. Linux 다중 GPU 환경에서는 `--hw-device /dev/dri/renderD128`처럼 장치를 지정할 수 있습니다.

#### 4단계 — 실시간 OSD·A/V 싱크·Seek 플레이어 실행 (`07_sdl3_seek_resync`, SDL3 필요)
```bash
./build/examples/07_sdl3_seek_resync/07_sdl3_seek_resync sample_test.mp4
```
- `Tab` / `I`: 실시간 OSD 텔레메트리 토글(디코드 백엔드, 코덱, FPS, GOP, 비트레이트, 색공간, A/V Drift)
- `Space`: 일시정지/재개 · `←` / `→`: ±5초 탐색 · `Esc` / `Q`: 종료
- 화면 없는 Linux 서버 스모크 테스트: `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/examples/07_sdl3_seek_resync/07_sdl3_seek_resync sample_test.mp4 --max-frames 15 --fast`

---

### 6. 자주 겪는 첫 빌드 문제 & 다음 문서

- **Linux에서 `Package 'libavfilter' not found` 오류**: 6개 패키지 중 `libavfilter-dev`가 빠진 경우입니다. 위 `apt install` 명령으로 함께 설치하세요.
- **클린 아키텍처와 최신 FFmpeg 7/8+ 패턴을 깊이 보고 싶다면**: [DESIGN-AND-IMPLEMENTATION.md](./DESIGN-AND-IMPLEMENTATION.md) · [ARCHITECTURE.md](../ARCHITECTURE.md)
- **AI 에이전트(`Antigravity`, `Claude Desktop`, `Cursor`)에 MCP로 연결하려면**: [MCP-GUIDE.md](./MCP-GUIDE.md)
- **앞으로의 개발 계획이 궁금하다면**: [ROADMAP.md](../ROADMAP.md)
