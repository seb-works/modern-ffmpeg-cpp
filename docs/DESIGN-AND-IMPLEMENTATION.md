# Design, Implementation & Framework Usage Guide (`modern-ffmpeg-cpp`)

> **🇰🇷 한국어 상세 가이드는 영문 섹션 바로 아래에 이어서 제공됩니다.**
> Related docs: [GETTING-STARTED.md](./GETTING-STARTED.md) · [ARCHITECTURE.md](../ARCHITECTURE.md) · [MCP-GUIDE.md](./MCP-GUIDE.md) · [ROADMAP.md](../ROADMAP.md)

---

## Part A — English Guide

### 1. Architectural Philosophy: Clean Architecture in Modern C++20

Most FFmpeg examples tangle container demuxing, codec setup, color conversion, file I/O, and UI rendering inside one 600-line `main()` function. That makes the code impossible to reuse when you move from a CLI tool to an SDL3 player, an MCP server, or an Electron native addon.

`modern-ffmpeg-cpp` enforces **Clean Architecture (Ports & Adapters)** at compile time through separate CMake targets:

```text
examples/ (Composition Roots — 50-150 lines each)
   ├── 01_media_info        ──► ProbeMediaUseCase   + FfmpegMediaProbe
   ├── 02a_video_decode_png ──► DecodeVideoUseCase  + FfmpegVideoDecoder + FfmpegPngSink
   ├── 02b_hw_decode        ──► DecodeVideoUseCase  + FfmpegVideoDecoder (HWAccel + SW fallback)
   ├── 02c_custom_avio      ──► FfmpegAvioVideoDecoder + MemoryByteStream (IByteStream)
   ├── 03_audio_to_wav      ──► ExtractAudioUseCase + FfmpegAudioDecoder + WavFileSink
   ├── mff-mcp-server       ──► McpStdioServer      + all Application Use Cases
   ├── 04_sdl3_video_render ──► PlaybackEngine      + FfmpegPlaybackSource + Sdl3VideoSink (YUV420P + OSD)
   ├── 05_sdl3_audio_output ──► PlaybackEngine      + FfmpegPlaybackSource + Sdl3AudioSink (SDL_AudioStream)
   ├── 06_sdl3_av_sync      ──► PlaybackEngine      + FfmpegPlaybackSource + Sdl3VideoSink + Sdl3AudioSink (Audio Master Clock)
   ├── 07_sdl3_seek_resync    ──► PlaybackEngine      + Interactive Seek/Pause/OSD + Serial Flush & Clock Resync
   ├── 08_sw_scale_colorspace ──► SoftwareScaler      + Color Metadata Discipline + Padded Linesize Safety
   ├── 09_audio_filter_convert──► FfmpegAudioFilterProcessor + AudioFilterPipeline (libavfilter) + WavFileSink
   ├── 10a_filtergraph_intro  ──► VideoFilterGraph (libavfilter buffer -> scale/format -> buffersink) + FfmpegPngSink
   ├── 10b_filtergraph_analysis─► FfmpegQualityAnalyzer (signalstats/scdet/black/freeze/silence/ebur128) + Baseline QC JSON/CSV
   ├── 10c_encode_mux         ──► FfmpegVideoMuxEncoder (SW + HW nvenc/vaapi/videotoolbox + av_packet_rescale_ts)
   ├── 10d_timeline_inspect   ──► FfmpegTimelineInspector (Packet/GOP/Bitrate & Side Data JSON/CSV + MCP)
   └── 10e_decode_seek_bench  ──► FfmpegBenchmarkRunner (HW vs SW Decode Throughput & Seek Accuracy JSON)

src/adapters/ (Infrastructure — isolates external C/C++ libraries)
   ├── mff::adapter_ffmpeg  ──► links mff::domain + ffmpeg::all (LGPL shared DLLs)
   ├── mff::adapter_file    ──► links ONLY mff::domain (pure C++20: WavFileSink, MemoryByteStream)
   ├── mff::adapter_mcp     ──► links mff::application + adapters (zero Python/Node stdio MCP)
   └── mff::adapter_sdl3    ──► links ONLY mff::domain + sdl3::shared (zero FFmpeg headers!)

src/application/ (mff::application — links ONLY mff::domain)
   └── ProbeMediaUseCase, DecodeVideoUseCase, ExtractAudioUseCase, PlaybackEngine (BoundedQueue + A/V Sync + Seek)

src/domain/ (mff::domain — pure C++20 STL, ZERO external dependencies)
   ├── Models: MediaInfo, VideoFrame (RGB24/RGBA32/YUV420P + ColorInfo), AudioBuffer, DecodeStats, PlaybackTelemetry, PlaybackClock
   └── Ports : IByteStream, IMediaProbe, IVideoDecoder, ICustomIoVideoDecoder, IVideoSink, IAudioDecoder, IAudioSink, IPlaybackSource, IVideoDisplay, IAudioOutput, IClock
```

**Why this matters**: If `mff::application` accidentally tries `#include <libavformat/avformat.h>`, CMake fails the build immediately because `mff::application` does not inherit FFmpeg include paths.

---

### 2. Core FFmpeg 7/8+ Implementation Patterns

#### 2.1 Zero-Leak RAII Wrappers (`ffmpeg_raii.hpp`)
Every FFmpeg C handle is wrapped in a `std::unique_ptr` with an exact custom deleter:
- `FormatContextPtr` → `avformat_close_input(&ctx)`
- `CodecContextPtr` → `avcodec_free_context(&ctx)`
- `PacketPtr` → `av_packet_free(&pkt)`
- `FramePtr` → `av_frame_free(&frame)`
- `SwsContextPtr` → `sws_freeContext(ctx)`
- `SwrContextPtr` → `swr_free(&ctx)`
- `BufferRefPtr` → `av_buffer_unref(&ref)` (for `AVBufferRef*` hardware device contexts)
- `FilterGraphPtr` → `avfilter_graph_free(&graph)` & `FilterInOutPtr` → `avfilter_inout_free(&inout)` (`libavfilter`)

And for error reporting, C99's `av_err2str()` fails in C++ — we replace it with `mff::adapters::ffmpeg::error_string(int)` built on `av_strerror()`.

#### 2.2 Modern Non-Blocking Decode Loop (`02a_video_decode_png`)
1. Submit compressed packets with `avcodec_send_packet(codec_ctx, packet)` and immediately call `av_packet_unref(packet)`.
2. Loop `avcodec_receive_frame(codec_ctx, frame)` until `AVERROR(EAGAIN)` or `AVERROR_EOF`.
3. On normal EOF, send a flush packet `avcodec_send_packet(codec_ctx, nullptr)` and drain remaining buffered frames.
4. For fast keyframe extraction, set `codec_ctx->skip_frame = AVDISCARD_NONKEY` and verify `(frame->flags & AV_FRAME_FLAG_KEY) != 0` (replacing deprecated `frame->key_frame`).

#### 2.3 Hardware Acceleration & Automatic SW Fallback (`02b_hw_decode`)
1. Query codec hardware support via `avcodec_get_hw_config(decoder, i)` (`AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX`).
2. Create the GPU device via `av_hwdevice_ctx_create(&raw_hw, hw_type, ...)` and attach `codec_ctx->get_format` to negotiate the hardware pixel format (`D3D11`, `CUDA`, `VAAPI`, `VideoToolbox`).
3. If GPU init or `avcodec_open2` fails (e.g. headless CI server), seamlessly fall back to `SW (cpu)`, report `DecodeStats::fell_back_to_sw = true`, and record every failed backend attempt (`backend`, `stage`, `error_code`, `reason`) in `hw_attempts` (with optional `--hw-device` and `--verbose`/`--ffmpeg-log` diagnostics).
4. When transferring GPU frames to CPU RAM via `av_hwframe_transfer_data(sw_frame, raw_frame, 0)`, **explicitly copy `pts`, `best_effort_timestamp`, and `flags`** — FFmpeg does not copy them automatically.
5. **Measured 4K Performance Insight**: GPU decoding + per-frame PCIe readback (`av_hwframe_transfer_data`) + CPU `sws_scale` can be slower than multicore CPU decoding because of PCIe bandwidth overhead. True GPU wins happen when frames stay on GPU (coming in `v0.5.x`: `11_hw_scale_cuda` and `12_sdl3_gpu_shader` single-pass color conversion + enhancement shaders).

#### 2.4 Custom `AVIOContext` In-Memory Decoding (`02c_custom_avio`)
1. Allocate buffer with `av_malloc()` and pass `IByteStream*` as `opaque` to `avio_alloc_context(...)` with `read_packet` and `seek` (`AVSEEK_SIZE` supported!) callbacks.
2. Assign `fmt_ctx->pb = avio_ctx.get()` and `fmt_ctx->flags |= AVFMT_FLAG_CUSTOM_IO`.
3. **Critical Cleanup Order**: Close `fmt_ctx` FIRST, then free `av_freep(&avio->buffer)` (FFmpeg may reallocate the buffer internally!), then call `avio_context_free(&avio)`.

#### 2.5 Modern Audio Resampling & WAV Export (`03_audio_to_wav`)
1. Configure `SwrContext` with `swr_alloc_set_opts2()` and modern `AVChannelLayout` (`av_channel_layout_default` + `av_channel_layout_uninit` RAII guard).
2. Size output buffers safely via `swr_get_out_samples()`.
3. On EOF, flush BOTH the decoder (`avcodec_send_packet(ctx, nullptr)`) AND the resampler (`swr_convert(..., nullptr, 0)`).
4. Stream S16LE PCM into pure-C++ `WavFileSink`, which writes a 44-byte RIFF/WAVE header and backpatches exact chunk sizes on `finish()`.

#### 2.6 SDL3 Native Playback, Real-time Telemetry OSD, A/V Sync & Seek (`v0.2.0`: `04`–`07`)
1. **Strict Adapter Boundary**: `mff::adapter_sdl3` links ONLY `mff::domain` + `sdl3::shared`. It never sees FFmpeg types, and `mff::application::PlaybackEngine` never sees FFmpeg or SDL3 headers.
2. **Direct Planar YUV420P GPU Upload (`04_sdl3_video_render`)**: `FfmpegPlaybackSource` outputs planar `PixelFormat::YUV420P` frames (with hardware decoding + automatic SW fallback) alongside full color metadata (`bit_depth`, `color_space`, `color_range`, `color_transfer`, `color_primaries`). `Sdl3VideoSink` uploads planes directly via `SDL_UpdateYUVTexture()` onto `SDL_PIXELFORMAT_IYUV`, avoiding CPU RGB conversion.
3. **Zero-Dependency Real-time OSD (`Tab` / `I`)**: `Sdl3VideoSink` draws a translucent HUD panel using SDL3's built-in `SDL_RenderDebugText()` (zero TTF/font DLL dependencies) displaying decode backend (`SW (cpu)` vs `HW (...)`), container, video/audio codecs, resolution, source/render FPS, live GOP length, average & live sliding-window bitrate, pixel format, bit depth, color space/range/transfer/primaries, PTS, A/V drift (ms), and dropped frames.
4. **Audio Master Clock & Multithreaded Queues (`05`–`06`)**: `PlaybackEngine` coordinates a producer thread (`IPlaybackSource::read_next()`), bounded serial-tagged video/audio queues, an audio consumer thread pushing S16LE PCM into `SDL_AudioStream` (`Sdl3AudioSink`), and the main render thread (required by OS windowing). The audio thread updates `PlaybackClock` as `buf.pts_sec - audio_output->queued_duration_sec()`, and the video loop paces frames against `clock.now_sec()` (sleeping when early, dropping when >100 ms late).
5. **Generation-Tagged Seek & Resync (`07_sdl3_seek_resync`)**: On `Left`/`Right` (±5 s) or programmatic seek, `PlaybackEngine` records the target timestamp and bumps the queue `serial`. The producer executes `av_seek_frame(AVSEEK_FLAG_BACKWARD)` + `avcodec_flush_buffers()` + fast-forward to target PTS, flushes video/audio queues and `SDL_ClearAudioStream()`, and resets `PlaybackClock` cleanly without stale frames leaking across seeks.

#### 2.7 Reusable RAII `SoftwareScaler` & Color Metadata Discipline (`v0.3.0`: `08_sw_scale_colorspace`)
1. **Single Reusable RAII Wrapper (`software_scaler.hpp` / `.cpp`)**: Replaces ad-hoc `SwsContext` boilerplate across `FfmpegVideoDecoder`, `FfmpegAvioVideoDecoder`, and `FfmpegPlaybackSource`. Validates dimensions, pixel formats (explicitly rejecting GPU/HW formats before `av_hwframe_transfer_data()`), and scaling flags, with strong exception safety on lazy reinitialization and zero global mutable state.
2. **Modern `sws_alloc_context` + `sws_init_context` Path**: Sets explicit `src_range` / `dst_range` AVOptions *before* `sws_init_context()`, preventing FFmpeg's `planarCopy` fast path from silently skipping same-size Limited↔Full YUV range conversions, then applies explicit BT.601/BT.709/BT.2020 matrix coefficients via `sws_setColorspaceDetails()`.
3. **Honest Color Metadata Discipline**: Never silently guesses `AVCOL_SPC_UNSPECIFIED` or `AVCOL_RANGE_UNSPECIFIED`. Preserves timestamps (`pts`, `pkt_dts`, `best_effort_timestamp`, `duration`, `flags`) and `color_primaries`/`color_trc`, and explicitly reports in `ScaleReport::colorspace_note` that `libswscale` does not perform primaries gamut conversion or HDR transfer/tone mapping (delegated to `libavfilter` / `v0.5.x` GPU shaders).

---

### 3. Reusing `modern-ffmpeg-cpp` as a Framework in Your Own Project

Add this repository as a subdirectory in your `CMakeLists.txt`:

```cmake
add_subdirectory(external/modern-ffmpeg-cpp)

add_executable(my_media_app main.cpp)
target_link_libraries(my_media_app PRIVATE
    mff::application
    mff::adapter_ffmpeg
    mff::adapter_file
)
mff_copy_runtime_dlls(my_media_app)
```

Plug in your own custom `IVideoSink` (e.g., feed RGB frames directly into OpenCV, ONNX Runtime, or your UI framework) with **zero FFmpeg headers**:

```cpp
#include "mff/adapters/ffmpeg/ffmpeg_video_decoder.hpp"
#include "mff/application/decode_video.hpp"

class MyAiFrameSink final : public mff::domain::IVideoSink {
public:
    bool on_frame(const mff::domain::VideoFrame& frame) override {
        // frame.data holds RGB24/RGBA32 pixels, frame.pts_sec holds timestamp
        // Return false anytime to stop decoding early.
        return true;
    }
};

int main() {
    mff::adapters::ffmpeg::FfmpegVideoDecoder decoder;
    MyAiFrameSink sink;
    mff::application::DecodeVideoUseCase use_case(decoder, sink);

    mff::domain::VideoDecodeOptions opts;
    opts.hw_accel = mff::domain::HwAccelMode::Auto;
    opts.keyframes_only = true;
    opts.max_frames = 5;

    auto stats = use_case.execute_with_stats("video.mp4", opts);
}
```

### 4. Official Prebuilt DLLs & LGPL Compliance
- All external open-source libraries (FFmpeg LGPL Shared, SDL3 VC Devel) are **dynamically linked** from official releases (`scripts/setup-deps.ps1`).
- No `.dll` or `.lib` binaries are committed to Git.
- For commercial closed-source distribution with LGPL FFmpeg: keep dynamic linking (`.dll`/`.so`/`.dylib`), ship an LGPL build (no `--enable-gpl` / `libx264`), include the LGPL license notice, and ensure end users can replace the FFmpeg shared libraries.

---

## Part B — 한국어 상세 가이드

### 1. 설계 철학: C++20 클린 아키텍처 (Ports & Adapters)

일반적인 FFmpeg 예제는 디먹싱·디코딩·색공간 변환·파일 저장·화면 출력이 600줄짜리 `main()` 하나에 뒤섞여 있어, CLI 도구에서 SDL3 플레이어나 MCP 서버, Electron 네이티브 모듈로 확장할 때 코드를 통째로 다시 짜야 합니다.

`modern-ffmpeg-cpp`는 CMake 타겟 분리를 통해 **의존성이 항상 안쪽(`domain`)으로만 향하도록 컴파일 시점에 강제**합니다:
- **`mff::domain`** (`src/domain`): 외부 라이브러리 의존성 **0%**. 순수 C++20 모델(`MediaInfo`, `VideoFrame(YUV420P+ColorInfo)`, `AudioBuffer`, `DecodeStats`, `PlaybackTelemetry`, `PlaybackClock`)과 포트 인터페이스(`IByteStream`, `IMediaProbe`, `IVideoDecoder`, `IVideoSink`, `IAudioDecoder`, `IAudioSink`, `IPlaybackSource`, `IVideoDisplay`, `IAudioOutput`, `IClock`)만 정의.
- **`mff::application`** (`src/application`): 오직 `mff::domain`만 의존하는 유즈케이스(`ProbeMediaUseCase`, `DecodeVideoUseCase`, `ExtractAudioUseCase`) 및 멀티스레드 재생·A/V 동기화·Seek 엔진(`PlaybackEngine`). FFmpeg나 SDL3 헤더를 실수로 `#include`하면 즉시 컴파일 에러 발생.
- **`mff::adapter_ffmpeg` / `mff::adapter_file` / `mff::adapter_mcp` / `mff::adapter_sdl3`**: 외부 라이브러리와 입출력 구현을 각각 독립 어댑터로 격리.
- **`examples/`**: 필요한 어댑터를 유즈케이스에 조립(Composition Root)해 실행하는 50~150줄짜리 진입점.

---

### 2. FFmpeg 7/8+ 실무 핵심 구현 포인트

1. **RAII 자동 해제 (`ffmpeg_raii.hpp`)**: `AVFormatContext`, `AVCodecContext`, `AVPacket`, `AVFrame`, `SwsContext`, `SwrContext`, `AVBufferRef` 전부 커스텀 딜리터 `std::unique_ptr`로 감싸 예외가 발생해도 메모리 누수가 0입니다. C++에서 깨지는 `av_err2str()` 대신 `av_strerror()` 기반 `error_string()`을 사용합니다.
2. **비블로킹 디코딩 + 고속 키프레임 추출 (`02a_video_decode_png`)**: `avcodec_send_packet` / `avcodec_receive_frame` 루프와 `EAGAIN`/`EOF`/최종 플러시(`nullptr`)를 정석대로 처리합니다. 키프레임만 뽑을 때는 `AVDISCARD_NONKEY`로 P/B 프레임 디코딩 자체를 건너뛰고, Deprecated된 `frame->key_frame` 대신 최신 `AV_FRAME_FLAG_KEY`를 확인합니다.
3. **하드웨어 디코딩 + SW 자동 폴백 및 실패 진단 (`02b_hw_decode`)**: `avcodec_get_hw_config` → `av_hwdevice_ctx_create`(선택적 `--hw-device` 지원) → `get_format` 콜백으로 플랫폼별 GPU(`D3D11VA`/`CUDA`/`VAAPI`/`VideoToolbox`)를 자동 탐색하고, 실패 시 각 백엔드의 단계·에러 코드·원인을 `hw_attempts`에 기록한 뒤 즉시 `SW (cpu)`로 전환합니다(`--verbose` / `--ffmpeg-log`로 FFmpeg 내부 로그 제어 가능). `av_hwframe_transfer_data()` 후에는 **반드시 `pts`, `best_effort_timestamp`, `flags`를 수동 복사**해야 타임스탬프와 키프레임 정보가 유지됩니다.
   - *4K 실측 교훈*: GPU 디코딩 후 매 프레임을 PCIe로 CPU에 복사하고 SW `sws_scale`을 돌리면 오히려 CPU보다 느릴 수 있습니다. 진정한 GPU 가속은 프레임을 GPU에 유지하는 `v0.5.x`(`11_hw_scale_cuda`, `12_sdl3_gpu_shader` 단일 패스 색변환·화질 개선 셰이더)에서 완성됩니다.
4. **커스텀 `AVIOContext` (`02c_custom_avio`)**: 파일 경로 없이 `IByteStream` 인터페이스(메모리 버퍼, 암호화 스트림 등)로 디코딩합니다. 종료 시 반드시 **`fmt_ctx`를 먼저 닫고 → `av_freep(&avio->buffer)` → `avio_context_free(&avio)`** 순서를 지켜야 안전합니다.
5. **최신 오디오 리샘플링 & WAV 저장 (`03_audio_to_wav`)**: `swr_alloc_set_opts2` + `AVChannelLayout`으로 5.1 AC3도 16kHz Mono/48kHz Stereo로 안전하게 다운믹스하며, EOF 시 디코더와 리샘플러를 모두 드레인한 뒤 순수 C++ `WavFileSink`로 44바이트 RIFF/WAVE 헤더 크기를 정확히 기록합니다.
6. **SDL3 네이티브 재생 · 실시간 OSD · A/V 동기화 · Seek (`v0.2.0`: `04`~`07`)**: `FfmpegPlaybackSource`가 평면 `YUV420P` 프레임(HW 가속 + SW 폴백)과 색공간·색심도·패킷 메타데이터를 공급하면, `PlaybackEngine`이 세대(`serial`) 태그가 붙은 Bounded Queue와 **오디오 마스터 클럭(`PlaybackClock`)**으로 A/V를 동기화합니다. `Sdl3VideoSink`는 `SDL_UpdateYUVTexture(SDL_PIXELFORMAT_IYUV)`로 GPU 직접 렌더링과 `SDL_RenderDebugText` 기반 단축키(`Tab`/`I`) 실시간 OSD 오버레이를 추가 폰트 DLL 없이 제공하고, `Sdl3AudioSink`는 `SDL_AudioStream`으로 PCM을 출력하며 Seek 시 큐·디코더·오디오 스트림·클럭을 일괄 플러시해 재동기화합니다.
7. **재사용형 RAII `SoftwareScaler` 및 정직한 색 메타데이터 처리 (`v0.3.0`: `08_sw_scale_colorspace`)**: `FfmpegVideoDecoder`·`FfmpegAvioVideoDecoder`·`FfmpegPlaybackSource`의 중복 `SwsContext` 코드를 단일 `SoftwareScaler`로 통합했습니다. `sws_alloc_context()` + `av_opt_set_int` + `sws_init_context()` + `sws_setColorspaceDetails()` 순서로 초기화해 동일 해상도 Limited↔Full 변환 누락을 방지하고, 미지정 색공간/레인지는 임의로 추정하지 않으며 `libswscale`이 색역(primaries)·HDR 톤매핑을 수행하지 않음을 `ScaleReport::colorspace_note`로 정직하게 보고합니다.

---

### 3. 내 프로젝트에서 프레임워크로 바로 활용하기

- 상단 Part A의 CMake `add_subdirectory` 예시처럼 `mff::application`과 `mff::adapter_ffmpeg`을 링크한 뒤, **`IVideoSink` / `IAudioSink` / `IByteStream` 인터페이스만 구현**하면 FFmpeg 헤더를 한 줄도 보지 않고 본인만의 AI 추론·렌더링·암호화 스트림 파이프라인을 구축할 수 있습니다.
- 모든 외부 라이브러리(FFmpeg LGPL Shared, SDL3 VC Devel)는 `scripts/setup-deps.ps1`로 공식 배포처에서 DLL 형태로 자동 구성되며, `mff_copy_runtime_dlls()`가 `.exe` 옆에 필요한 DLL을 자동 복사합니다.
