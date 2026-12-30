# Example 10c: `10c_encode_mux`

> Prev: [`10b_filtergraph_analysis`](../10b_filtergraph_analysis/README.md) · Next: [`10d_timeline_inspect`](../10d_timeline_inspect/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md)

A complete-beginner Modern C++20 **video encoding & container muxing** example (`avcodec_send_frame` / `avcodec_receive_packet`, bitrate & GOP configuration, integer `av_packet_rescale_ts`, `av_interleaved_write_frame`, EOF flush & `av_write_trailer`), including **hardware encoding options (`nvenc` / `vaapi` / `videotoolbox`) and SW vs HW speed comparison (`--compare-hw`)**.

---

## Part A — English

![FFmpeg 7/8+ video encoding and container muxing pipeline diagram showing raw YUV420P/NV12 frames with integer PTS, SW/HW encoder with automatic fallback trace, av_packet_rescale_ts to muxer stream time_base, and av_interleaved_write_frame + av_write_trailer](../../docs/assets/diagrams/encode-mux-pipeline.svg)

### What You Will Learn
- Allocating an output container with `avformat_alloc_output_context2()`, setting `AV_CODEC_FLAG_GLOBAL_HEADER` for MP4/MKV, copying parameters via `avcodec_parameters_from_context()`, and opening output I/O via `avio_open()`.
- Encoding frames with `avcodec_send_frame()` / `avcodec_receive_packet()`, configuring `bit_rate`, `gop_size`, `time_base` (`1/fps`), and BT.709 color tags.
- Why **`av_packet_rescale_ts(pkt, codec_ctx->time_base, out_stream->time_base)`** is mandatory (the MP4 muxer often changes `out_stream->time_base` from `1/30` to `1/15360` inside `avformat_write_header()`!).
- Trying hardware encoders (`h264_nvenc`, `h264_vaapi` with `AVHWFramesContext` upload, `h264_videotoolbox`) with structured `hw_attempts` diagnostics and automatic LGPL-safe SW fallback (`mpeg4` / `libopenh264`).

### Build & Run
```powershell
# Windows (MSVC) — works with zero external media files via --synthetic!
.\build.bat 10c_encode_mux
.\build\examples\10c_encode_mux\10c_encode_mux.exe --synthetic .\out_demo.mp4 --bitrate 800000 --gop 15 --json
.\build\examples\10c_encode_mux\10c_encode_mux.exe --synthetic .\out_sw.mp4 --hw-encoder auto --compare-hw --json
```
```bash
# Linux / macOS
cmake --build build --target 10c_encode_mux
./build/examples/10c_encode_mux/10c_encode_mux --synthetic out_demo.mp4 --bitrate 800000 --gop 15 --json
./build/examples/10c_encode_mux/10c_encode_mux --synthetic out_sw.mp4 --hw-encoder auto --compare-hw --json
```

### Where to Read the FFmpeg Code
1. CLI & SW vs HW comparison runner: [`main.cpp`](./main.cpp)
2. Reusable RAII `FfmpegVideoMuxEncoder` header: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_video_encoder.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_video_encoder.hpp)
3. Full encode/mux implementation (`avformat_alloc_output_context2`, HW `nvenc`/`vaapi`/`videotoolbox` init + SW fallback, `av_packet_rescale_ts`, `av_interleaved_write_frame`, EOF flush, `av_write_trailer`): [`src/adapters/ffmpeg/src/ffmpeg_video_encoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_video_encoder.cpp)
4. Exact integer timestamp model (`Rational` + `Timestamp`): [`src/domain/include/mff/domain/timestamp.hpp`](../../src/domain/include/mff/domain/timestamp.hpp)

### Common Pitfalls
- **Skipping `av_packet_rescale_ts()`**: `avformat_write_header()` is allowed to rewrite `out_stream->time_base` (e.g. `1/30` → `1/15360`). Writing unrescaled packets produces a 0.01-second MP4 or broken playback.
- **Forgetting `avcodec_send_frame(nullptr)` or `av_write_trailer()`**: Without flushing the encoder and writing the trailer, MP4 files lack the `moov` atom and cannot be opened by any player.
- **Forgetting `AV_CODEC_FLAG_GLOBAL_HEADER`**: Formats like MP4/MKV require extradata in the container header (`oformat->flags & AVFMT_GLOBALHEADER`), which must be set **before** `avcodec_open2()`.

---

## Part B — 한국어

![정수 PTS를 가진 원시 YUV420P/NV12 프레임, 자동 폴백 진단을 갖춘 SW/HW 인코더, av_packet_rescale_ts 타임베이스 변환, av_interleaved_write_frame 및 av_write_trailer로 이어지는 인코딩·먹싱 파이프라인 다이어그램](../../docs/assets/diagrams/encode-mux-pipeline.svg)

### 이 예제에서 배우는 것
- `avformat_alloc_output_context2()`로 출력 컨테이너를 열고 MP4/MKV용 `AV_CODEC_FLAG_GLOBAL_HEADER` 설정, `avcodec_parameters_from_context()`, `avio_open()`, `avformat_write_header()` 호출 순서.
- `avcodec_send_frame()` / `avcodec_receive_packet()` 기반 인코딩과 비트레이트(`bit_rate`), 키프레임 간격(`gop_size`), 정수 `time_base`(`1/fps`), BT.709 색 메타데이터 설정.
- `avformat_write_header()`가 `out_stream->time_base`를 `1/30`에서 `1/15360` 등으로 바꿀 수 있기 때문에 **`av_packet_rescale_ts()`가 필수인 이유**.
- HW 인코더(`h264_nvenc`, `AVHWFramesContext` 업로드를 포함한 `h264_vaapi`, `h264_videotoolbox`) 시도 및 실패 시 `hw_attempts` 기록 후 LGPL 안전 SW 인코더(`mpeg4`)로 자동 폴백하고 `--compare-hw`로 속도를 비교하는 패턴.

### 빌드 및 실행
```powershell
# Windows (MSVC) — --synthetic으로 외부 파일 없이 즉시 MP4 생성!
.\build.bat 10c_encode_mux
.\build\examples\10c_encode_mux\10c_encode_mux.exe --synthetic .\out_demo.mp4 --bitrate 800000 --gop 15 --json
.\build\examples\10c_encode_mux\10c_encode_mux.exe --synthetic .\out_sw.mp4 --hw-encoder auto --compare-hw --json
```
```bash
# Linux / macOS
cmake --build build --target 10c_encode_mux
./build/examples/10c_encode_mux/10c_encode_mux --synthetic out_demo.mp4 --bitrate 800000 --gop 15 --json
./build/examples/10c_encode_mux/10c_encode_mux --synthetic out_sw.mp4 --hw-encoder auto --compare-hw --json
```

### FFmpeg 핵심 코드 위치
1. CLI 및 SW vs HW 비교 실행기: [`main.cpp`](./main.cpp)
2. 재사용형 RAII `FfmpegVideoMuxEncoder` 헤더: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_video_encoder.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_video_encoder.hpp)
3. 인코딩·먹싱·HW 폴백·`av_packet_rescale_ts`·EOF 플러시 전체 구현: [`src/adapters/ffmpeg/src/ffmpeg_video_encoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_video_encoder.cpp)
4. 정수 타임스탬프 모델 (`Rational` + `Timestamp`): [`src/domain/include/mff/domain/timestamp.hpp`](../../src/domain/include/mff/domain/timestamp.hpp)

### 자주 하는 실수
- **`av_packet_rescale_ts()` 누락**: MP4 먹서는 헤더 작성 시 `out_stream->time_base`를 임의로 변경합니다. 인코더 `time_base`에서 스트림 `time_base`로 리스케일하지 않으면 재생 시간이 비정상적으로 짧아지거나 깨집니다.
- **EOF 플러시(`avcodec_send_frame(nullptr)`) 또는 `av_write_trailer()` 누락**: 트레일러를 쓰지 않으면 MP4 `moov` 아톰이 빠져 어떤 플레이어에서도 열리지 않습니다.
- **`AV_CODEC_FLAG_GLOBAL_HEADER` 설정 시점 오류**: 반드시 `avcodec_open2()` **이전**에 설정해야 컨테이너 헤더에 `extradata`가 기록됩니다.
