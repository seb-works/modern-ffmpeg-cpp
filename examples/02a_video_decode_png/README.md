# Example 02a: `02a_video_decode_png`

> Prev: [`01_media_info`](../01_media_info/README.md) · Next: [`02b_hw_decode`](../02b_hw_decode/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md)

Decode video frames via `FfmpegVideoDecoder` (`IVideoDecoder`) and save them as individual PNG images via `FfmpegPngSink` (`IVideoSink`), with flexible timestamp seeking, downscaling, optional HW acceleration, and `--json` output.

---

## Part A — English

![FFmpeg 7/8+ media pipeline diagram showing demuxing into AVPacket, libavcodec send_packet/receive_frame decoding into AVFrame, and libswscale RGB24 PNG export](../../docs/assets/diagrams/media-pipeline.svg)

### What You Will Learn
- Modern non-blocking `avcodec_send_packet()` / `avcodec_receive_frame()` loop with `EAGAIN`, `EOF`, and final `nullptr` flush.
- Fast keyframe-only extraction using `AVDISCARD_NONKEY` and `(frame->flags & AV_FRAME_FLAG_KEY)` (replacing deprecated `frame->key_frame`).
- Multi-point seeking (`--timestamps`, `--start`/`--end`, `--interval`, `--even`) and aspect-preserving resize (`--max-width`) via `SwsContext`.

### Build & Run
```powershell
# Windows (MSVC)
.\build.bat 02a_video_decode_png
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe "sample_test.mp4"
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe "sample_test.mp4" .\out_ts --timestamps 1,2.5,4 --max-width 640 --hw auto --json
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe "sample_test.mp4" .\out_even 5 --even --max-width 640
```
```bash
# Linux / macOS
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target 02a_video_decode_png
./build/examples/02a_video_decode_png/02a_video_decode_png sample_test.mp4 ./out_png --timestamps 1,2.5,4 --hw auto --verbose --json
```

### Where to Read the FFmpeg Code
1. Composition root: [`main.cpp`](./main.cpp)
2. Use case: [`decode_video.hpp`](../../src/application/include/mff/application/decode_video.hpp)
3. Actual FFmpeg decode, seek & PNG encode calls: [`src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`src/adapters/ffmpeg/src/ffmpeg_png_sink.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_png_sink.cpp)

### Key Takeaways & Common Pitfalls
- **Always flush at EOF**: Sending `avcodec_send_packet(ctx, nullptr)` drains buffered B-frames; skipping it drops the tail of the stream.
- **No external PNG library needed**: Uses FFmpeg's built-in LGPL `AV_CODEC_ID_PNG` encoder inside `FfmpegPngSink`.
- **Inspect HW fallback**: Pass `--hw auto --verbose` (or `--json`) to see `hw_attempts[]` if GPU decode falls back to `SW (cpu)`.

---

## Part B — 한국어

![AVPacket 디먹싱, libavcodec send_packet/receive_frame 디코딩, libswscale RGB24 PNG 저장까지 이어지는 FFmpeg 7/8+ 미디어 파이프라인 다이어그램](../../docs/assets/diagrams/media-pipeline.svg)

### 이 예제에서 배우는 것
- 최신 비블로킹 `avcodec_send_packet()` / `avcodec_receive_frame()` 루프와 `EAGAIN` · `EOF` · 최종 `nullptr` 드레인 처리.
- `AVDISCARD_NONKEY`와 `AV_FRAME_FLAG_KEY` 플래그를 활용한 고속 키프레임 추출.
- 다중 시점 탐색(`--timestamps`, `--start`/`--end`, `--interval`, `--even`) 및 `SwsContext` 비율 유지 리사이즈(`--max-width`).

### 빌드 및 실행 방법
```powershell
# Windows (MSVC)
.\build.bat 02a_video_decode_png
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe "sample_test.mp4" .\out_ts --timestamps 1,2.5,4 --max-width 640 --hw auto --json
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe "sample_test.mp4" .\out_even 5 --even --max-width 640
```
```bash
# Linux / macOS
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target 02a_video_decode_png
./build/examples/02a_video_decode_png/02a_video_decode_png sample_test.mp4 ./out_png --timestamps 1,2.5,4 --hw auto --verbose --json
```

### 핵심 FFmpeg 구현 코드 바로가기
1. 진입점: [`main.cpp`](./main.cpp)
2. 유즈케이스: [`decode_video.hpp`](../../src/application/include/mff/application/decode_video.hpp)
3. 실제 FFmpeg 디코딩·Seek·PNG 인코딩 구현: [`src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`src/adapters/ffmpeg/src/ffmpeg_png_sink.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_png_sink.cpp)

### 핵심 포인트 및 자주 겪는 실수
- **EOF 플러시 필수**: 파일 끝에서 `avcodec_send_packet(ctx, nullptr)`를 보내지 않으면 B-프레임 버퍼에 남은 마지막 프레임들이 유실됩니다.
- **별도 PNG 라이브러리 불필요**: FFmpeg 내장 LGPL `AV_CODEC_ID_PNG` 인코더를 `IVideoSink` 어댑터로 격리해 사용합니다.
- **HW 폴백 진단**: `--hw auto --verbose` 또는 `--json`으로 폴백 원인을 `hw_attempts[]`로 바로 확인할 수 있습니다.
