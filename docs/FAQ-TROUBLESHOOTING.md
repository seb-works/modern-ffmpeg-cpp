# FAQ & Troubleshooting (`modern-ffmpeg-cpp`)

> **Jump to Korean / 한국어 FAQ 바로가기:** [Part B — 한국어 FAQ 및 트러블슈팅](#part-b--한국어-faq-및-트러블슈팅)
> Related docs: [GETTING-STARTED.md](./GETTING-STARTED.md) · [HW-DECODE-GUIDE.md](./HW-DECODE-GUIDE.md) · [MCP-GUIDE.md](./MCP-GUIDE.md)

Symptom-first answers for the most common installation, build, hardware decoding, playback, MCP, and licensing questions.

---

## Part A — English FAQ & Troubleshooting

### 1. Installation & Build

- **Q: CMake fails on Ubuntu/Debian with `No package 'libavfilter' found`.**
  - **Fix**: `CMakeLists.txt` requires all 6 FFmpeg dev libraries. Install `libavfilter-dev` alongside the other 5:
    `sudo apt install -y libavformat-dev libavcodec-dev libavutil-dev libswscale-dev libswresample-dev libavfilter-dev`
- **Q: CMake prints `SDL3 not detected — skipping v0.2.0 SDL3 player examples (04..07)`. Is my build broken?**
  - **No.** SDL3 is optional. Part 1 examples (`01`–`03`), `mff-mcp-server`, and `mff_unit_tests` build and run cleanly without SDL3. On Windows, run `.\scripts\setup-deps.ps1` to auto-download both FFmpeg and SDL3.
- **Q: On Windows, the `.exe` fails to start with `avformat-62.dll was not found`.**
  - **Fix**: Build via `.\build.bat` (or ensure `FFMPEG_DIR` / `.\third_party\ffmpeg` contains `bin/*.dll`). CMake's `mff_copy_runtime_dlls()` automatically copies runtime DLLs next to every `.exe`.
- **Q: Why does `01_media_info/main.cpp` contain zero `#include <libavformat/avformat.h>` lines?**
  - **By design (Clean Architecture).** `examples/*/main.cpp` is a thin composition root; actual FFmpeg API calls live inside `src/adapters/ffmpeg/src/*.cpp` so core logic stays reusable and unit-testable without FFmpeg headers.

### 2. Hardware Decoding & Performance

![Hardware decode initialization and diagnostic SW fallback flow showing where hw_config, hwdevice_ctx_create, and avcodec_open2 failures are recorded in hw_attempts](./assets/diagrams/hw-decode-flow.svg)

- **Q: Why did `02b_hw_decode` or `07_sdl3_seek_resync` fall back to `SW (cpu) (fallback)`?**
  - Run with `--verbose` (or `--json` on `02b_hw_decode` / `02a_video_decode_png`) to inspect every failed candidate's `backend`, `stage`, `error_code`, and `reason`, plus FFmpeg's internal driver log. See [HW-DECODE-GUIDE.md](./HW-DECODE-GUIDE.md) for per-OS fixes.
- **Q: Why is 4K HW decoding sometimes *slower* than SW CPU in `02b_hw_decode --benchmark`?**
  - `02b_hw_decode` downloads each decoded GPU frame over PCIe to CPU RAM (`av_hwframe_transfer_data`) and runs CPU `sws_scale`. On fast multicore CPUs, PCIe copy overhead can outweigh decode savings. True zero-copy GPU pipelines stay on GPU (planned for `v0.5.x`).

### 3. Playback, SDL3 & Headless Servers

![5-step zero-drop seek and resynchronization sequence: clamp target and bump serial, backward keyframe seek, flush codecs and SwrContext, fast-forward with local audio deque, clear SDL_AudioStream and reset PlaybackClock](./assets/diagrams/seek-resync-sequence.svg)

- **Q: How do I run the SDL3 player examples (`04`–`07`) on a headless Linux server or CI without X11/Wayland?**
  - Set SDL3's built-in dummy drivers and `--fast`:
    `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/examples/07_sdl3_seek_resync/07_sdl3_seek_resync sample_test.mp4 --max-frames 15 --fast`
- **Q: Why do colors look slightly washed out or shifted in some custom YUV players?**
  - Treating HD **BT.709** video as default **BT.601** shifts reds/greens. `Sdl3VideoSink` creates its YUV texture via `SDL_CreateTextureWithProperties()` using the frame's parsed `ColorInfo` (`BT.709`/`BT.2020`/`BT.601` + Limited/Full).

### 4. MCP Server & Licensing

- **Q: Why did `mff-mcp-server` return `Access denied: network/URI schemes are blocked when --allow-dir is active`?**
  - When `--allow-dir <PATH>` sandboxing is enabled, `mff-mcp-server` blocks both `../` path escapes and `http://`/`https://` URLs to prevent SSRF and arbitrary filesystem access. Omit `--allow-dir` only in isolated sandboxes/containers where unrestricted probing is intended.
- **Q: Can I use `modern-ffmpeg-cpp` in a commercial closed-source product?**
  - The repository's own C++20 code is **MIT**. The portable Win64 release bundles official **LGPL-3.0** FFmpeg shared DLLs (`--enable-version3`, no `--enable-gpl`) and **zlib** `SDL3.dll`. Commercial redistributors must keep dynamic linking so users can replace FFmpeg DLLs, ship `THIRD_PARTY_NOTICES.md` + `licenses/`, and independently review codec patent obligations (e.g. H.264/HEVC/AAC). See [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md).

---

## Part B — 한국어 FAQ 및 트러블슈팅

### 1. 설치 및 빌드

- **Q: Ubuntu/Debian에서 CMake 실행 시 `No package 'libavfilter' found` 오류가 납니다.**
  - **해결**: `CMakeLists.txt`는 FFmpeg 개발 패키지 6종을 모두 요구합니다. 아래 명령으로 `libavfilter-dev`까지 함께 설치하세요:
    `sudo apt install -y libavformat-dev libavcodec-dev libavutil-dev libswscale-dev libswresample-dev libavfilter-dev`
- **Q: `SDL3 not detected — skipping v0.2.0 SDL3 player examples (04..07)` 메시지가 뜹니다. 실패인가요?**
  - **아니요.** SDL3는 선택 의존성입니다. Part 1 CLI 도구(`01`~`03`), `mff-mcp-server`, `mff_unit_tests`는 SDL3 없이도 정상 빌드·통과합니다. Windows에서는 `.\scripts\setup-deps.ps1`이 FFmpeg와 SDL3를 함께 설치합니다.
- **Q: Windows에서 `.exe` 실행 시 `avformat-62.dll`을 찾을 수 없다고 나옵니다.**
  - **해결**: `.\scripts\setup-deps.ps1` 후 `.\build.bat`으로 빌드하면 CMake의 `mff_copy_runtime_dlls()`가 필요한 DLL을 각 `.exe` 옆에 자동 복사합니다.
- **Q: `01_media_info/main.cpp`를 열었는데 FFmpeg 헤더와 API 호출이 하나도 안 보입니다.**
  - **의도된 클린 아키텍처 설계입니다.** `examples/*/main.cpp`는 조립(Composition Root)만 담당하고, 실제 FFmpeg 호출 코드는 모두 `src/adapters/ffmpeg/src/*.cpp`에 격리되어 있습니다.

### 2. 하드웨어 디코딩 및 성능

![하드웨어 디코딩 5단계 초기화 및 실패 단계별 hw_attempts 기록과 SW 자동 폴백 흐름 다이어그램](./assets/diagrams/hw-decode-flow.svg)

- **Q: `02b_hw_decode`나 `07_sdl3_seek_resync`가 `SW (cpu) (fallback)`으로 떨어졌습니다. 원인을 어떻게 보나요?**
  - `--verbose`(또는 `02b_hw_decode`/`02a_video_decode_png`의 `--json`)를 붙여 실행하면 실패한 각 백엔드의 `stage`·`error_code`·`reason`과 FFmpeg 내부 드라이버 로그가 함께 출력됩니다. 백엔드별 해결책은 [HW-DECODE-GUIDE.md](./HW-DECODE-GUIDE.md)를 참고하세요.
- **Q: `02b_hw_decode --benchmark`에서 4K HW 디코딩이 SW CPU보다 느리게 나올 때가 있습니다.**
  - 매 프레임을 GPU에서 CPU RAM으로 PCIe 복사(`av_hwframe_transfer_data`)한 뒤 SW `sws_scale`을 돌리기 때문입니다. GPU 메모리에 프레임을 유지하는 제로카피 경로는 `v0.5.x`에서 도입됩니다.

### 3. 재생 · SDL3 · 헤드리스 서버

![5단계 제로 드롭 Seek 및 재동기화 시퀀스 다이어그램: 큐 serial 증가, 역방향 키프레임 Seek, 디코더 및 SwrContext 플러시, 로컬 오디오 버퍼링 fast-forward, SDL_ClearAudioStream 및 PlaybackClock 리셋](./assets/diagrams/seek-resync-sequence.svg)

- **Q: 모니터(X11/Wayland)가 없는 Linux 서버에서 `04`~`07` SDL3 예제를 테스트할 수 있나요?**
  - 네, SDL3 더미 드라이버로 실행할 수 있습니다:
    `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/examples/07_sdl3_seek_resync/07_sdl3_seek_resync sample_test.mp4 --max-frames 15 --fast`
- **Q: YUV 영상을 직접 렌더링할 때 색감이 미묘하게 달라 보이는 이유는?**
  - HD **BT.709** 영상을 기본 **BT.601** 행렬로 변환하면 적색/녹색 편차가 생깁니다. `Sdl3VideoSink`는 `ColorInfo` 메타데이터를 읽어 `SDL_CreateTextureWithProperties()`로 정확한 색공간과 범위(Limited/Full)를 동적 지정합니다.

### 4. MCP 서버 및 라이선스

- **Q: `mff-mcp-server`에 `--allow-dir`을 켰더니 `http://`/`https://` URL 프로브가 차단됩니다.**
  - `--allow-dir` 샌드박스 모드에서는 `../` 경로 탈출과 SSRF 방지를 위해 네트워크 URI 스킴도 함께 차단합니다. 컨테이너 등 별도 격리 환경에서 URL 프로브가 필요할 때만 `--allow-dir`을 생략하세요.
- **Q: 상용 비공개 제품에 `modern-ffmpeg-cpp`를 써도 되나요?**
  - 프로젝트 자체 C++20 소스는 **MIT**이고, Win64 번들 FFmpeg DLL은 **LGPL-3.0**(`--enable-gpl` 미포함), `SDL3.dll`은 **zlib**입니다. 상용 재배포 시 동적 링크 유지(사용자가 FFmpeg DLL 교체 가능), `THIRD_PARTY_NOTICES.md` 및 `licenses/` 동봉, 그리고 H.264/HEVC/AAC 등 코덱 특허에 대한 별도 법률 검토가 필요합니다([THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) 참고).
