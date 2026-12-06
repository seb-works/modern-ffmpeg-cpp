# Example 01: `01_media_info`

Inspect container metadata and video/audio/subtitle stream details via Clean Architecture (`FfmpegMediaProbe` → `ProbeMediaUseCase`). Notice `main.cpp` includes **zero FFmpeg headers**.

---

## Build & Run (English)

### Windows (MSVC)
```powershell
.\build.bat 01_media_info
.\build\examples\01_media_info\01_media_info.exe "path\to\video.mp4"
```

### Linux / macOS
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target 01_media_info
./build/examples/01_media_info/01_media_info path/to/video.mp4
```

---

## 빌드 및 실행 방법 (한국어)

### Windows (MSVC)
```powershell
.\build.bat 01_media_info
.\build\examples\01_media_info\01_media_info.exe "C:\경로\영상.mp4"
```

### 핵심 포인트
- **`main.cpp`에 FFmpeg 헤더 0개**: `mff::domain::MediaInfo`와 `ProbeMediaUseCase`만 의존합니다.
- **최신 FFmpeg API**: `av_register_all()` 제거, `AVChannelLayout` + `av_channel_layout_describe()`, `av_guess_frame_rate()`, RAII 자동 해제.
