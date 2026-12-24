# Example 01: `01_media_info`

> **Start** · Next: [`02a_video_decode_png`](../02a_video_decode_png/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md)

Inspect container metadata and video/audio/subtitle stream details via Clean Architecture (`FfmpegMediaProbe` → `ProbeMediaUseCase`). Notice `main.cpp` includes **zero FFmpeg headers**.

---

## Part A — English

![FFmpeg 7/8+ media pipeline diagram highlighting Stage 1 and Stage 2 (Input Source to libavformat Demuxer) used by 01_media_info](../../docs/assets/diagrams/media-pipeline.svg)

### What You Will Learn
- Opening a media file or URL safely with RAII `FormatContextPtr` (`avformat_open_input` + `avformat_find_stream_info`).
- Reading modern `AVChannelLayout` via `av_channel_layout_describe()` (replacing deprecated `channels`/`channel_layout`).
- Computing accurate FPS via `av_guess_frame_rate()` and outputting structured `--json`.

### Build & Run
```powershell
# Windows (MSVC)
.\build.bat 01_media_info
.\build\examples\01_media_info\01_media_info.exe "sample_test.mp4"
.\build\examples\01_media_info\01_media_info.exe "sample_test.mp4" --json
```
```bash
# Linux / macOS
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target 01_media_info
./build/examples/01_media_info/01_media_info sample_test.mp4 --json
```

### Where to Read the FFmpeg Code
1. Composition root (0 FFmpeg headers): [`main.cpp`](./main.cpp)
2. Use case: [`src/application/include/mff/application/probe_media.hpp`](../../src/application/include/mff/application/probe_media.hpp)
3. Actual FFmpeg `libavformat` calls & RAII: [`src/adapters/ffmpeg/src/ffmpeg_media_probe.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_media_probe.cpp) · [`ffmpeg_raii.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp)

### Key Takeaways & Common Pitfalls
- **No `av_register_all()`**: Removed since FFmpeg 4.0; never call it in modern code.
- **Network URL timeout guard**: `open_input()` attaches a 15-second `AVIOInterruptCB` deadline and `rw_timeout` for `http://`/`rtsp://` URLs so broken streams do not hang forever.
- **C++ error strings**: Never use FFmpeg's C99 `av_err2str()` macro in C++; use `av_strerror()` (`error_string()` in `ffmpeg_raii.hpp`).

---

## Part B — 한국어

![01_media_info가 담당하는 입력 소스 및 libavformat 디먹서 단계를 포함한 FFmpeg 7/8+ 미디어 파이프라인 다이어그램](../../docs/assets/diagrams/media-pipeline.svg)

### 이 예제에서 배우는 것
- RAII `FormatContextPtr`로 안전하게 파일/URL을 열고(`avformat_open_input` + `avformat_find_stream_info`) 메타데이터를 조회하는 방법.
- 구버전 `channels`/`channel_layout` 대신 최신 `AVChannelLayout` + `av_channel_layout_describe()` 사용법.
- `av_guess_frame_rate()` 기반 FPS 계산 및 `--json` 구조화 출력.

### 빌드 및 실행 방법
```powershell
# Windows (MSVC)
.\build.bat 01_media_info
.\build\examples\01_media_info\01_media_info.exe "sample_test.mp4" --json
```
```bash
# Linux / macOS
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target 01_media_info
./build/examples/01_media_info/01_media_info sample_test.mp4 --json
```

### 핵심 FFmpeg 구현 코드 바로가기
1. 진입점 (FFmpeg 헤더 0개): [`main.cpp`](./main.cpp)
2. 유즈케이스: [`probe_media.hpp`](../../src/application/include/mff/application/probe_media.hpp)
3. 실제 FFmpeg `libavformat` 호출부: [`src/adapters/ffmpeg/src/ffmpeg_media_probe.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_media_probe.cpp) · [`ffmpeg_raii.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp)

### 핵심 포인트 및 자주 겪는 실수
- **`av_register_all()` 제거**: FFmpeg 4.0 이후 완전히 불필요하며 최신 버전에서 컴파일 오류가 납니다.
- **네트워크 타임아웃 방어**: `open_input()`이 네트워크 URL에 15초 `AVIOInterruptCB` 타임아웃을 자동 적용해 무한 대기를 방지합니다.
- **C++ 에러 문자열**: C99 매크로 `av_err2str()` 대신 `av_strerror()` 기반 `error_string()`을 사용합니다.
