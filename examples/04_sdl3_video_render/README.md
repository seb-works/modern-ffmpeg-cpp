# Example 04: `04_sdl3_video_render`

Direct planar **YUV420P GPU rendering** via SDL3 `SDL_Texture` (`SDL_PIXELFORMAT_IYUV`, zero CPU RGB conversion) with a **hotkey-toggled (`Tab` / `I`) real-time telemetry OSD overlay** built on `SDL_RenderDebugText` (zero font DLLs required).

---

## Build & Run (English)

```powershell
# Windows (ensure official FFmpeg + SDL3 DLLs via .\scripts\setup-deps.ps1)
.\build.bat 04_sdl3_video_render

# Play with real-time OSD telemetry enabled (press Tab or I to toggle OSD, Space to pause, Esc/Q to quit)
.\build\examples\04_sdl3_video_render\04_sdl3_video_render.exe "C:\path\to\video.mp4"

# Force software decoding & start with OSD hidden
.\build\examples\04_sdl3_video_render\04_sdl3_video_render.exe "C:\path\to\video.mp4" --hw none --no-osd
```

```bash
# Headless Linux smoke test (no X11/Wayland display needed)
SDL_VIDEODRIVER=dummy ./build/examples/04_sdl3_video_render/04_sdl3_video_render test_clip.mp4 --max-frames 15 --fast
```

### Real-time OSD Telemetry Fields (`Tab` / `I`)
- Decode backend (`SW (cpu)` vs `HW (d3d11va / cuda / videotoolbox / vaapi)`), container, video/audio codecs
- Resolution, live render FPS vs source FPS, live GOP length (keyframe interval)
- Live sliding-window bitrate & average bitrate (`kbps` / `Mbps`)
- Pixel format, bit depth (`8-bit` / `10-bit`), color space (`BT.601`/`BT.709`/`BT.2020`), range (`tv`/`pc`), transfer, primaries
- PTS, master clock, A/V drift (`ms`), rendered/dropped frame counters, play/pause state

---

## 빌드 및 실행 방법 (한국어)

```powershell
# Windows 빌드 (.\scripts\setup-deps.ps1 실행 후)
.\build.bat 04_sdl3_video_render

# 실시간 OSD 텔레메트리와 함께 재생 (Tab / I: OSD 토글, Space: 일시정지, Esc / Q: 종료)
.\build\examples\04_sdl3_video_render\04_sdl3_video_render.exe "C:\path\to\video.mp4"

# SW 디코딩 강제 + OSD 숨김 상태로 시작
.\build\examples\04_sdl3_video_render\04_sdl3_video_render.exe "C:\path\to\video.mp4" --hw none --no-osd
```

```bash
# 헤드리스 리눅스 스모크 테스트
SDL_VIDEODRIVER=dummy ./build/examples/04_sdl3_video_render/04_sdl3_video_render test_clip.mp4 --max-frames 15 --fast
```

### 핵심 포인트
- **CPU RGB 변환 제로**: `FfmpegPlaybackSource`가 평면 `YUV420P`를 전달하면 `Sdl3VideoSink`가 `SDL_UpdateYUVTexture(SDL_PIXELFORMAT_IYUV)`로 GPU 텍스처에 직접 업로드합니다.
- **의존성 0 실시간 OSD**: 추가 폰트/TTF DLL 없이 SDL3 내장 `SDL_RenderDebugText`만으로 SW/HW 백엔드·코덱·FPS·실시간 GOP·비트레이트·색공간·색심도를 실시간 오버레이합니다.
- **완벽한 계층 격리**: `mff::adapter_sdl3`는 FFmpeg 헤더를 단 1줄도 포함하지 않습니다.
