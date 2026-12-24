# FFmpeg 7/8+ Core Concepts for Complete Beginners (`modern-ffmpeg-cpp`)

> **Jump to Korean / 한국어 개념서 바로가기:** [Part B — 완전 초보자용 FFmpeg 7/8+ 핵심 개념](#part-b--완전-초보자용-ffmpeg-78-핵심-개념)
> Related docs: [GETTING-STARTED.md](./GETTING-STARTED.md) · [HW-DECODE-GUIDE.md](./HW-DECODE-GUIDE.md) · [FAQ-TROUBLESHOOTING.md](./FAQ-TROUBLESHOOTING.md)

FFmpeg's official Doxygen documentation is an API reference — it tells you a function's signature *after* you already know which function you need. This page gives complete beginners the **mental model** of how FFmpeg 7/8+ works and maps each concept directly to working C++20 code in this repository.

---

## Part A — English Guide

### 1. The Media Pipeline in One Diagram

![FFmpeg 7/8+ full media pipeline diagram showing Container to libavformat Demuxer to AVPacket to libavcodec Decoder to AVFrame, branching to libswscale/SDL3 video sinks and libswresample/WAV/SDL_AudioStream audio sinks](./assets/diagrams/media-pipeline.svg)

```text
  .mp4 / .mkv / RTSP / Memory Buffer
                  │
                  ▼  [libavformat: Demuxer] (AVFormatContext)
         Compressed AVPacket (video stream #0, audio stream #1, ...)
                  │
                  ▼  [libavcodec: Decoder] (AVCodecContext: send_packet / receive_frame)
         Raw Uncompressed AVFrame (YUV420P / NV12 pixels, or float/S16 PCM audio)
                  │
                  ├─► Video: [libswscale] (SwsContext) → RGB24 / resized / YUV420P → PNG or SDL3 GPU Texture
                  └─► Audio: [libswresample] (SwrContext) → 48kHz Stereo / 16kHz Mono S16LE → WAV or SDL_AudioStream
```

### 2. What the 6 `libav*` Libraries Do

| Library | One-Line Role | Used In This Repo |
|---|---|---|
| **`libavformat`** | Opens files/URLs/custom `AVIOContext`, reads container headers (MP4/MKV/MOV), splits streams into `AVPacket`s, performs `av_seek_frame` | `ffmpeg_media_probe.cpp`, `ffmpeg_avio_decoder.cpp`, `ffmpeg_video_decoder.cpp`, `ffmpeg_playback_source.cpp` |
| **`libavcodec`** | Decodes compressed `AVPacket` → raw `AVFrame` (H.264/HEVC/AV1/AAC/MP3) and encodes PNG snapshots | `ffmpeg_video_decoder.cpp`, `ffmpeg_audio_decoder.cpp`, `ffmpeg_png_sink.cpp` |
| **`libavutil`** | Core building blocks: `AVFrame`, `AVRational`, `AVChannelLayout`, `AVBufferRef` (HW contexts), `av_strerror`, `av_log` | `ffmpeg_raii.hpp`, `ffmpeg_logging.cpp` |
| **`libswscale`** | Software pixel format conversion (`YUV420P`/`NV12` → `RGB24`) and image resizing | `ffmpeg_video_decoder.cpp`, `ffmpeg_playback_source.cpp` |
| **`libswresample`** | Audio sample format, sample rate (e.g. `48kHz → 16kHz`), and channel layout (`5.1 → Stereo/Mono`) resampling | `ffmpeg_audio_decoder.cpp`, `ffmpeg_playback_source.cpp` |
| **`libavfilter`** | Filter graphs for video/audio analysis & effects (`signalstats`, `loudnorm`, `blackdetect`, `ebur128` — coming in `v0.3.x`) | Linked via `CMakeLists.txt` (`v0.3.x` active use) |

### 3. Six Concepts Every Beginner Trips Over

1. **Container vs. Codec**:
   - An `.mp4` or `.mkv` file is a **shipping box (container)** holding multiple tracks (video, audio, subtitles).
   - Inside that box, the video is compressed with a **codec** (`h264`, `hevc`, `av1`) and audio with another (`aac`, `opus`, `mp3`). You open the box with `libavformat`, then decode each track with `libavcodec`.
2. **`AVPacket` vs. `AVFrame`**:
   - **`AVPacket`** = compressed bytes straight from the container (small, cannot be drawn on screen directly).
   - **`AVFrame`** = uncompressed pixels (e.g. `1920×1080` YUV/RGB) or raw PCM audio samples (large, ready for rendering or WAV export).
   - *Rule*: Always call `av_packet_unref()` and `av_frame_unref()` after each iteration, or memory explodes within seconds.
3. **`PTS`, `DTS`, and `time_base`**:
   - FFmpeg stores timestamps as exact integers (`int64_t pts`) in ticks of `stream->time_base` (`AVRational{num, den}`, e.g. `1/90000`).
   - Seconds = `pts * av_q2d(stream->time_base)`.
   - `DTS` (Decode Timestamp) is decode order; `PTS` (Presentation Timestamp) is display order (they differ when B-frames are present). Prefer `frame->best_effort_timestamp` when `pts == AV_NOPTS_VALUE`.

![PTS vs DTS, AVRational time_base conversion formula, B-frame decode vs display reordering (I-P-B-B-I to I-B-B-P-I), and why seeking uses AVSEEK_FLAG_BACKWARD to jump to the nearest prior keyframe](./assets/diagrams/pts-dts-timebase.svg)

4. **Keyframes (I-frames), GOP, and Why Seeking Uses `AVSEEK_FLAG_BACKWARD`**:
   - Most video frames (P/B-frames) store only *differences* from earlier/later frames. Only **keyframes (I-frames)** can be decoded standalone; the interval between keyframes is the **GOP** (e.g. 30–250 frames).
   - Seeking directly to `25.0s` cannot start decoding on a P-frame. You call `av_seek_frame(..., AVSEEK_FLAG_BACKWARD)` to jump to the nearest *earlier* keyframe, call `avcodec_flush_buffers()` to clear old reference frames, and fast-forward decode until `pts >= 25.0s`.
5. **The Non-Blocking `send_packet` / `receive_frame` Loop (`EAGAIN` & Flush)**:
   - Decoders buffer frames internally (especially with B-frames and multithreading): 1 packet may produce **0, 1, or multiple frames**.
   - Always push 1 packet with `avcodec_send_packet()`, then loop `avcodec_receive_frame()` until it returns `AVERROR(EAGAIN)` (need more packets) or `AVERROR_EOF`.
   - At end-of-file, send a **flush packet** `avcodec_send_packet(ctx, nullptr)` and drain remaining buffered frames — otherwise you lose the last few frames of every video!
6. **Pixel Formats (`YUV420P`/`NV12` vs `RGB24`) & Color Spaces (`BT.601`/`BT.709`, Limited vs Full)**:
   - Video codecs store pixels in **YUV** (luma `Y` + subsampled chroma `U`/`V`), not RGB. Converting every 4K frame to RGB on the CPU is slow — `04_sdl3_video_render` uploads `YUV420P` planes straight to the GPU (`SDL_UpdateYUVTexture`).
   - HD/4K video typically uses **BT.709 Limited (`tv`)**, while legacy SD uses **BT.601**. Using the wrong matrix shifts reds/greens subtly; `Sdl3VideoSink` reads `ColorInfo` metadata and sets the matching SDL3 texture colorspace.

#### Hardware Decode Path Overview
When GPU decoding is enabled (`02b_hw_decode`, `04`–`07`), FFmpeg adds a hardware negotiation and transfer stage with automatic SW fallback (full details in [HW-DECODE-GUIDE.md](./HW-DECODE-GUIDE.md)):

![Cross-platform FFmpeg 7/8+ hardware decode 5-step flow across D3D11VA, CUDA, VAAPI, and VideoToolbox showing hw_config, hwdevice_ctx_create, get_format, avcodec_open2, hwframe_transfer_data, structured hw_attempts failure recording, and automatic SW fallback](./assets/diagrams/hw-decode-flow.svg)

### 4. Legacy Tutorial (FFmpeg 3/4) → Modern FFmpeg 7/8+ Cheat Sheet

| Deprecated / Removed API (Old Tutorials) | Modern FFmpeg 7/8+ Replacement (Used Here) |
|---|---|
| `av_register_all()` | **Remove completely** (auto-registered since FFmpeg 4.0) |
| `avcodec_decode_video2()` / `avcodec_decode_audio4()` | `avcodec_send_packet()` + `avcodec_receive_frame()` loop |
| `frame->key_frame` | `(frame->flags & AV_FRAME_FLAG_KEY) != 0` |
| `codecpar->channels` / `channel_layout` (`uint64_t`) | `codecpar->ch_layout` (`AVChannelLayout`) + `av_channel_layout_describe()` |
| `swr_alloc_set_opts()` | `swr_alloc_set_opts2()` with `AVChannelLayout` |
| `av_err2str(ret)` (breaks in C++) | `av_strerror(ret, buf, sizeof(buf))` (`error_string()` in `ffmpeg_raii.hpp`) |

---

## Part B — 완전 초보자용 FFmpeg 7/8+ 핵심 개념

FFmpeg 공식 Doxygen 문서는 이미 함수 이름을 아는 사람을 위한 API 사전입니다. 이 문서는 완전 초보자가 **FFmpeg 7/8+의 동작 원리(멘탈 모델)**를 그림과 비유로 이해하고, 곧바로 이 저장소의 C++20 코드로 이어갈 수 있도록 정리했습니다.

### 1. 한눈에 보는 미디어 파이프라인

![FFmpeg 7/8+ 전체 미디어 파이프라인 다이어그램: 컨테이너 입력에서 libavformat 디먹서, AVPacket, libavcodec 디코더, AVFrame을 거쳐 libswscale/SDL3 비디오 및 libswresample/WAV 오디오로 전달되는 흐름](./assets/diagrams/media-pipeline.svg)

```text
  .mp4 / .mkv / RTSP / 메모리 버퍼
                  │
                  ▼  [libavformat: 디먹서] (AVFormatContext)
         압축된 AVPacket (비디오 스트림 #0, 오디오 스트림 #1 ...)
                  │
                  ▼  [libavcodec: 디코더] (AVCodecContext: send_packet / receive_frame)
         압축 해제된 AVFrame (YUV420P / NV12 픽셀, 또는 PCM 오디오)
                  │
                  ├─► 비디오: [libswscale] (SwsContext) → RGB24 / 리사이즈 / YUV420P → PNG 또는 SDL3 GPU 텍스처
                  └─► 오디오: [libswresample] (SwrContext) → 48kHz 스테레오 / 16kHz 모노 PCM → WAV 또는 SDL_AudioStream
```

### 2. `libav*` 6개 라이브러리 역할 요약

- **`libavformat`**: 파일·URL·커스텀 메모리 스트림(`AVIOContext`)을 열고 컨테이너(MP4/MKV)를 해석해 스트림별 `AVPacket`으로 분리 및 `av_seek_frame` 수행.
- **`libavcodec`**: 압축된 `AVPacket`을 원본 `AVFrame`으로 디코딩(H.264/HEVC/AV1/AAC/MP3) 또는 PNG 인코딩.
- **`libavutil`**: `AVFrame`, `AVRational`, `AVChannelLayout`, HW 장치 `AVBufferRef`, `av_strerror`, `av_log` 등 공용 기반 유틸리티.
- **`libswscale`**: 소프트웨어 픽셀 포맷 변환(`YUV420P`/`NV12` → `RGB24`) 및 해상도 리사이징.
- **`libswresample`**: 오디오 샘플레이트(`48kHz → 16kHz`)·채널 레이아웃(`5.1 → Stereo/Mono`)·샘플 포맷 리샘플링.
- **`libavfilter`**: 비디오·오디오 필터 그래프(`signalstats`, `blackdetect`, `loudnorm`, `ebur128` — `v0.3.x`에서 본격 활용).

### 3. 초보자가 반드시 짚어야 할 6가지 개념

1. **컨테이너 vs 코덱**: `.mp4`/`.mkv`는 비디오·오디오·자막 트랙을 담는 **포장 상자(컨테이너)**이고, 그 안의 영상 압축 방식(`h264`, `hevc`, `av1`)과 음성 압축 방식(`aac`, `opus`)이 **코덱**입니다.
2. **`AVPacket` vs `AVFrame`**: `AVPacket`은 아직 압축된 바이트 덩어리이고, `AVFrame`은 화면에 그리거나 스피커로 내보낼 수 있는 압축 해제 원본 데이터입니다. 매 루프마다 `av_packet_unref` / `av_frame_unref`를 호출하지 않으면 순식간에 메모리가 폭증합니다.
3. **`PTS`, `DTS`, `time_base`**: FFmpeg는 시간을 부동소수 대신 정수 틱(`int64_t pts`)과 단위(`AVRational time_base`)로 저장합니다. 초 단위 시간은 `pts * av_q2d(stream->time_base)`로 계산하며, B-프레임 때문에 디코딩 순서(`DTS`)와 표시 순서(`PTS`)가 다릅니다.

![PTS와 DTS의 차이, AVRational time_base 초 변환 공식, B-프레임 디코딩 순서와 표시 순서 재배치, 그리고 Seek 시 AVSEEK_FLAG_BACKWARD로 이전 키프레임으로 이동해야 하는 이유를 보여주는 다이어그램](./assets/diagrams/pts-dts-timebase.svg)

4. **키프레임(I-frame), GOP, 그리고 `AVSEEK_FLAG_BACKWARD`**: 대부분의 프레임(P/B)은 이전/이후 프레임과의 차이만 저장하므로 독립 디코딩이 불가능합니다. 따라서 25초로 Seek할 때는 `AVSEEK_FLAG_BACKWARD`로 직전 키프레임으로 이동 → `avcodec_flush_buffers()`로 구버전 버퍼 초기화 → 25초에 도달할 때까지 빠르게 디코딩(fast-forward)합니다.
5. **비블로킹 `send_packet` / `receive_frame` 루프와 Flush**: 패킷 1개를 넣어도 프레임이 0개, 1개, 혹은 여러 개 나올 수 있습니다. `avcodec_receive_frame()`이 `AVERROR(EAGAIN)`을 반환할 때까지 반복 호출하고, 파일 끝(EOF)에서는 반드시 `avcodec_send_packet(ctx, nullptr)`로 플러시해야 영상 마지막 몇 프레임이 잘리지 않습니다.
6. **YUV vs RGB 및 색공간(`BT.601`/`BT.709`, Limited vs Full)**: 영상 코덱은 RGB가 아닌 YUV(`YUV420P`/`NV12`)로 저장됩니다. `04_sdl3_video_render`는 CPU RGB 변환 없이 `YUV420P` 평면을 GPU에 직접 올리고, 스트림의 `BT.709`/`BT.601`·Limited/Full 메타데이터를 읽어 색감 왜곡을 방지합니다.

#### 하드웨어 디코딩 경로 한눈에 보기
GPU 가속 디코딩(`02b_hw_decode`, `04`~`07`)을 켜면 아래 5단계 협상과 진단 기반 SW 폴백 경로를 거칩니다(상세 안내는 [HW-DECODE-GUIDE.md](./HW-DECODE-GUIDE.md)):

![크로스플랫폼 FFmpeg 7/8+ 하드웨어 디코딩 5단계 초기화 흐름도: D3D11VA, CUDA, VAAPI, VideoToolbox 탐색부터 hw_config, av_hwdevice_ctx_create, get_format, avcodec_open2, av_hwframe_transfer_data와 실패 시 hw_attempts 기록 및 SW 자동 폴백 경로](./assets/diagrams/hw-decode-flow.svg)

### 4. 구버전 튜토리얼(FFmpeg 3/4) → 최신 FFmpeg 7/8+ 치환표

| 옛날 튜토리얼 코드 (컴파일 에러/경고) | 최신 FFmpeg 7/8+ 정석 코드 (본 저장소 기준) |
|---|---|
| `av_register_all()` | **삭제** (FFmpeg 4.0+ 자동 등록) |
| `avcodec_decode_video2()` / `avcodec_decode_audio4()` | `avcodec_send_packet()` + `avcodec_receive_frame()` 루프 |
| `frame->key_frame` | `(frame->flags & AV_FRAME_FLAG_KEY) != 0` |
| `codecpar->channels` / `channel_layout` | `codecpar->ch_layout` (`AVChannelLayout`) + `av_channel_layout_describe()` |
| `swr_alloc_set_opts()` | `swr_alloc_set_opts2()` (`AVChannelLayout` 사용) |
| `av_err2str(ret)` (C++ 컴파일 실패) | `av_strerror(ret, buf, sizeof(buf))` (`ffmpeg_raii.hpp`의 `error_string()`) |
