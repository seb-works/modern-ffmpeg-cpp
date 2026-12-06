# Example 02a: `02a_video_decode_png`

Decode video frames via `FfmpegVideoDecoder` (`IVideoDecoder`) and save them as individual PNG images via `FfmpegPngSink` (`IVideoSink`).

By default, it extracts **5 keyframes** (`AVDISCARD_NONKEY` + `AV_FRAME_FLAG_KEY`) so you can verify decoding even on 1080p/4K videos in under a second without dumping thousands of PNGs.

---

## Build & Run (English)

### Windows (MSVC)
```powershell
.\build.bat 02a_video_decode_png

# Default: save 5 keyframes to .\out_png\
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe "path\to\video.mp4"

# v0.1.1: Extract keyframes at 10s, 20s, 30s and resize to max 1280px width (preserving aspect ratio)
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe "path\to\video.mp4" .\out_ts --timestamps 10,20,30 --max-width 1280 --hw auto --json

# v0.1.1: Extract 5 evenly spread keyframes across the video
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe "path\to\video.mp4" .\out_even 5 --even --max-width 640

# v0.1.1: Extract 1 keyframe every 10s between 10s and 60s
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe "path\to\video.mp4" .\out_range --start 10 --end 60 --interval 10

# Decode sequential frames instead of keyframes only:
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe "path\to\video.mp4" .\my_frames 5 --all-frames
```

### Linux / macOS
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target 02a_video_decode_png
./build/examples/02a_video_decode_png/02a_video_decode_png path/to/video.mp4 ./out_png 5
```

### Key Modern FFmpeg Takeaways
- **Non-blocking decode loop**: `avcodec_send_packet()` + `avcodec_receive_frame()` handling `AVERROR(EAGAIN)`, `AVERROR_EOF`, and final flush (`avcodec_send_packet(ctx, nullptr)`).
- **Modern keyframe check**: Uses `AVDISCARD_NONKEY` + `(frame->flags & AV_FRAME_FLAG_KEY)` instead of the deprecated `frame->key_frame` field.
- **Zero extra PNG libraries**: Uses FFmpeg's built-in LGPL `AV_CODEC_ID_PNG` encoder through an `IVideoSink` adapter.

---

## 빌드 및 실행 방법 (한국어)

### Windows (MSVC)
```powershell
.\build.bat 02a_video_decode_png

# 기본 실행: 키프레임 5장을 .\out_png\ 폴더에 PNG로 저장
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe "C:\경로\영상.mp4"

# v0.1.1: 10초·20초·30초 시점 키프레임을 가로 1280px 이하로 리사이즈 추출 (+ GPU 자동 가속)
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe "C:\경로\영상.mp4" .\out_ts --timestamps 10,20,30 --max-width 1280 --hw auto --json

# v0.1.1: 전체 구간에서 균등 간격 5장 추출
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe "C:\경로\영상.mp4" .\out_even 5 --even --max-width 640

# 키프레임 대신 연속 프레임 저장:
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe "C:\경로\영상.mp4" .\my_frames 5 --all-frames
```

### 핵심 포인트
- **최신 디코딩 루프**: `avcodec_send_packet` / `avcodec_receive_frame` + `EAGAIN`·`EOF`·드레인 정석 처리.
- **고속 키프레임 추출**: `AVDISCARD_NONKEY`로 P/B 프레임 디코딩을 건너뛰고, 구버전 `key_frame` 대신 최신 `AV_FRAME_FLAG_KEY` 플래그를 사용합니다.
- **클린 아키텍처**: `DecodeVideoUseCase`는 `IVideoDecoder`와 `IVideoSink` 인터페이스만 알기 때문에, 추후 `FfmpegPngSink`를 `Sdl3VideoSink`로 교체하기만 하면 화면 렌더링으로 확장됩니다.
