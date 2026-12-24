# Example 04: `04_sdl3_video_render`

> Prev: [`03_audio_to_wav`](../03_audio_to_wav/README.md) · Next: [`05_sdl3_audio_output`](../05_sdl3_audio_output/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md)

Direct planar **YUV420P GPU rendering** via SDL3 `SDL_Texture` (`SDL_PIXELFORMAT_IYUV`, zero CPU RGB conversion) with dynamic **BT.709/BT.2020/BT.601** colorspace selection and a hotkey-toggled (`Tab` / `I`) real-time telemetry OSD overlay built on `SDL_RenderDebugText` (zero font DLLs required).

---

## Part A — English

![SDL3 player pipeline diagram showing FFmpeg producer delivering planar YUV420P frames through a bounded queue to Sdl3VideoSink for direct GPU texture upload and Tab/I OSD rendering](../../docs/assets/diagrams/sdl3-av-sync-pipeline.svg)

### What You Will Learn
- Uploading planar `YUV420P` frames straight to an SDL3 GPU texture (`SDL_CreateTextureWithProperties` + `SDL_UpdateYUVTexture`).
- Dynamically applying `SDL_PROP_TEXTURE_CREATE_COLORSPACE_NUMBER` from FFmpeg's parsed `ColorInfo` metadata.
- Drawing a real-time OSD telemetry HUD (`Tab`/`I`) with zero font dependencies using `SDL_RenderDebugText()`, plus `--hw-device` and `--verbose` HW fallback diagnostics.

### Build & Run
```powershell
# Windows (after .\scripts\setup-deps.ps1)
.\build.bat 04_sdl3_video_render
.\build\examples\04_sdl3_video_render\04_sdl3_video_render.exe "sample_test.mp4"
.\build\examples\04_sdl3_video_render\04_sdl3_video_render.exe "sample_test.mp4" --hw auto --verbose --no-osd
```
```bash
# Headless Linux smoke test (no X11/Wayland display needed)
SDL_VIDEODRIVER=dummy ./build/examples/04_sdl3_video_render/04_sdl3_video_render sample_test.mp4 --max-frames 15 --fast
```

### Where to Read the FFmpeg Code
1. Composition root (0 FFmpeg / 0 SDL3 headers): [`main.cpp`](./main.cpp)
2. Playback orchestration: [`playback_engine.hpp`](../../src/application/include/mff/application/playback_engine.hpp)
3. FFmpeg YUV420P + color metadata producer: [`src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)
4. SDL3 YUV texture & OSD renderer (0 FFmpeg headers): [`src/adapters/sdl3/src/sdl3_video_sink.cpp`](../../src/adapters/sdl3/src/sdl3_video_sink.cpp)

### Key Takeaways & Common Pitfalls
- **Avoid BT.601 default color shift on HD video**: Plain `SDL_CreateTexture(..., SDL_PIXELFORMAT_IYUV, ...)` defaults to BT.601 Limited; use `SDL_CreateTextureWithProperties()` to apply BT.709/BT.2020 and Limited/Full accurately.
- **Zero-font OSD**: `SDL_RenderDebugText()` displays decode backend, codecs, resolution, live/source FPS, GOP length, live/average bitrate, color metadata, PTS, drift, and dropped frames without shipping FreeType/SDL_ttf.
- **Strict adapter isolation**: `mff::adapter_sdl3` never includes any FFmpeg header.

---

## Part B — 한국어

![FFmpeg 프로듀서가 평면 YUV420P 프레임을 Bounded Queue를 거쳐 Sdl3VideoSink로 전달해 GPU 텍스처 업로드 및 Tab/I OSD를 렌더링하는 SDL3 파이프라인 다이어그램](../../docs/assets/diagrams/sdl3-av-sync-pipeline.svg)

### 이 예제에서 배우는 것
- CPU RGB 변환 없이 평면 `YUV420P`를 SDL3 GPU 텍스처에 직접 업로드(`SDL_CreateTextureWithProperties` + `SDL_UpdateYUVTexture`)하는 방법.
- FFmpeg에서 파싱한 `ColorInfo` 메타데이터로 `BT.709`/`BT.2020`/`BT.601` 및 Limited/Full 색공간을 동적 지정하는 방법.
- 폰트 DLL 없이 `SDL_RenderDebugText()`로 `Tab`/`I` 실시간 OSD 텔레메트리를 그리는 방법과 `--hw-device`/`--verbose` HW 진단.

### 빌드 및 실행 방법
```powershell
# Windows 빌드 (.\scripts\setup-deps.ps1 실행 후)
.\build.bat 04_sdl3_video_render
.\build\examples\04_sdl3_video_render\04_sdl3_video_render.exe "sample_test.mp4"
.\build\examples\04_sdl3_video_render\04_sdl3_video_render.exe "sample_test.mp4" --hw auto --verbose --no-osd
```
```bash
# 헤드리스 리눅스 스모크 테스트
SDL_VIDEODRIVER=dummy ./build/examples/04_sdl3_video_render/04_sdl3_video_render sample_test.mp4 --max-frames 15 --fast
```

### 핵심 FFmpeg 구현 코드 바로가기
1. 진입점: [`main.cpp`](./main.cpp)
2. 재생 오케스트레이션: [`playback_engine.hpp`](../../src/application/include/mff/application/playback_engine.hpp)
3. FFmpeg YUV420P·색공간 메타데이터 공급자: [`src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)
4. SDL3 YUV 텍스처·OSD 렌더러 (FFmpeg 헤더 0개): [`src/adapters/sdl3/src/sdl3_video_sink.cpp`](../../src/adapters/sdl3/src/sdl3_video_sink.cpp)

### 핵심 포인트 및 자주 겪는 실수
- **HD 영상의 BT.601 색감 왜곡 방지**: `SDL_CreateTextureWithProperties()`로 `SDL_PROP_TEXTURE_CREATE_COLORSPACE_NUMBER`를 지정해 BT.709/BT.2020 색감을 정확히 재현합니다.
- **의존성 0 실시간 OSD**: 별도 폰트 DLL 없이 백엔드·코덱·해상도·FPS·GOP·실시간/평균 비트레이트·색공간·드리프트를 오버레이합니다.
- **완벽한 계층 격리**: `mff::adapter_sdl3`는 FFmpeg 헤더를 단 1줄도 포함하지 않습니다.
