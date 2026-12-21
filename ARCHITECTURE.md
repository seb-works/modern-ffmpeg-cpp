# Architecture (`modern-ffmpeg-cpp`)

> **🇰🇷 한국어 아키텍처 설명은 하단에 함께 포함되어 있습니다.**

---

## Clean Architecture (Ports & Adapters) for Modern C++20 Media

`modern-ffmpeg-cpp` is designed not just as isolated snippets, but as a **reusable, extensible C++20 media framework**. Dependency direction strictly points inward and is enforced at compile time via CMake targets.

```text
examples/ (Composition Root: CLI tools, SDL3 player, future UIs)
    │  wires adapters into use cases
    ▼
src/adapters/ (Infrastructure — isolates external C/C++ libraries)
  ├── ffmpeg/     → mff_adapter_ffmpeg (FFmpeg libav*, libavfilter, HWAccel, CUDA, AVIOContext)
  ├── file/       → mff_adapter_file   (WavFileSink, MemoryByteStream — zero external deps)
  ├── mcp/        → mff_adapter_mcp    (Native C++20 stdio JSON-RPC 2.0 MCP Server)
  ├── sdl3/       → mff_adapter_sdl3   (Sdl3VideoSink+OSD, Sdl3AudioSink, Sdl3GpuShaderSink)
  └── [v1.0+]     → Electron N-API, whisper.cpp, RTSP...
    │  implements ports
    ▼
src/application/ (mff_application — Use Cases & PlaybackEngine)
    │  depends ONLY on mff_domain
    ▼
src/domain/ (mff_domain — Pure C++20 Models & Port Interfaces, ZERO external deps)
```

### Core Engineering Rules
1. **Strict Header Isolation**: `mff_domain` and `mff_application` NEVER include `<libav*>` or `<SDL3/*>` headers. Any external project can link `mff_domain` + `mff_application` + `mff_adapter_ffmpeg` and plug in its own renderer, audio backend, or AI pipeline without touching core logic.
2. **Performance-Conscious Abstractions**: Frame and PCM buffers move across boundaries via move semantics and `std::span` to avoid unnecessary copies.
3. **RAII Ownership Everywhere**: All FFmpeg handles (`AVFormatContext`, `AVCodecContext`, `AVIOContext`, `AVPacket`, `AVFrame`, `SwsContext`, `SwrContext`) are wrapped in custom-deleter `std::unique_ptr`s inside `adapters/ffmpeg/`.
4. **Framework-First Examples**: Every example under `examples/` is a thin composition root (50–150 lines) showing how to assemble domain ports and concrete adapters.
5. **Official Prebuilt Dynamic Libraries Only (DLL / `.so` / `.dylib`)**: Third-party open-source dependencies (FFmpeg LGPL-3.0 shared, SDL3 official VC devel) are always dynamically linked from pinned official distributions with SHA-256 verification (never bundled in Git or statically compiled via `FetchContent`). Resolution order: `CMake/Env var (FFMPEG_DIR, SDL3_DIR)` → local gitignored `third_party/<lib>` → system package manager.
6. **Multi-Instance Safety (No Global Mutable State / No Singletons)**: Core engines (`PlaybackEngine`), clocks (`IClock`), telemetry trackers, and adapters must hold per-instance state without global singletons so multiple independent streams can coexist in one process. Both the `v0.4` clock abstraction (injectable shared master clock) and the `v0.5` frame pool are designed with post-`v1.0` synchronized parallel playback (A/B encode comparison, ABR rendition checks, multi-cam sync, per-track timing) in mind.

### Domain Ports Overview
| Port | Responsibility | Planned Adapters |
|---|---|---|
| `IMediaProbe` | Inspect container & stream metadata | `FfmpegMediaProbe` |
| `IByteStream` | Abstract readable/seekable byte source for custom I/O | `MemoryByteStream`, encrypted/network streams |
| `IVideoDecoder` | Decode compressed packets into `VideoFrame` (SW / HWAccel) | `FfmpegVideoDecoder`, `FfmpegHwVideoDecoder` |
| `IAudioDecoder` | Decode & resample audio into normalized `AudioBuffer` | `FfmpegAudioDecoder` |
| `IVideoSink` | Consume decoded video frames | `FfmpegPngSink`, *(future: Electron N-API)* |
| `IVideoDisplay` | Render `YUV420P` frames with OSD overlay & poll player commands | `Sdl3VideoSink`, *(v0.3: `Sdl3GpuShaderSink`)* |
| `IAudioSink` / `IAudioOutput` | Consume decoded PCM audio / real-time audio stream playback | `WavFileSink`, `Sdl3AudioSink`, *(future: `whisper.cpp`)* |
| `IPlaybackSource` | Streaming demux/decode source with color metadata & `av_seek_frame` | `FfmpegPlaybackSource`, *(future: RTSP source)* |
| `IVideoFilter` / `IAudioFilter` | Transform frames/PCM (SW scale, color space, CUDA scale, audio filters) | `FfmpegSwScaler`, `FfmpegFilterGraph`, `FfmpegCudaScaler` |
| `IFrameAnalyzer` | Extract per-frame quality/signal metrics via filter metadata | `FfmpegSignalAnalyzer` (`signalstats`, `scdet`, `ebur128`) |
| `IClock` | Master playback clock for A/V sync & resync after seeking | `PlaybackClock` (Audio Master / System) |

---

## 클린 아키텍처 설계 (한국어)

`modern-ffmpeg-cpp`는 단순한 일회성 예제가 아니라 **실무에 바로 프레임워크로 활용할 수 있는 확장형 C++20 미디어 아키텍처**를 지향합니다. 의존성 방향은 항상 안쪽(`domain`)을 향하며, CMake 타겟 분리를 통해 컴파일 시점에 강제됩니다.

### 4계층 구조
1. **`src/domain/` (`mff_domain`)**: 외부 라이브러리 의존성 0%. 순수 C++20 미디어 모델(`MediaInfo`, `VideoFrame`, `AudioBuffer`, `PlaybackTelemetry`)과 포트 인터페이스(`IMediaProbe`, `IByteStream`, `IVideoDecoder`, `IAudioDecoder`, `IVideoSink`, `IAudioSink`, `IClock`)만 정의합니다.
2. **`src/application/` (`mff_application`)**: `mff_domain`에만 의존하는 유즈케이스(`ProbeMediaUseCase`, `DecodeVideoUseCase`, `ExtractAudioUseCase`)와 멀티스레드/동기화/탐색/실시간 텔레메트리 집계(`PlaybackEngine`)를 담당합니다.
3. **`src/adapters/` (인프라 계층)**: FFmpeg(`libav*`), 파일 저장(`WAV`), SDL3(`SDL_Texture`/`SDL_AudioStream`/`SDL_GPU`/단축키 실시간 OSD 오버레이) 등 외부 라이브러리 의존성을 완전히 격리합니다. 추후 **Electron N-API, `whisper.cpp`, RTSP** 확장 시 코어를 건드리지 않고 새 어댑터만 추가하면 됩니다.
4. **`examples/` (조립 계층)**: 각 예제는 필요한 어댑터를 유즈케이스에 주입해 실행하는 50~150줄짜리 진입점으로, 프레임워크 사용법을 직관적으로 보여줍니다.
5. **다중 인스턴스 안전성 (전역 상태 · 싱글턴 금지)**: 플레이어·디코더·클럭·텔레메트리에 전역 가변 상태나 싱글턴을 두지 않아 한 프로세스에서 여러 인스턴스를 동시에 실행할 수 있게 유지합니다. `v0.4` 클럭 추상화(공유 마스터 클럭 주입)와 `v0.5` 프레임 풀 역시 `v1.0` 이후 병렬 재생 동기화(A/B 인코딩 비교, ABR rendition 검증, 멀티캠, 트랙 타이밍 비교)를 고려해 설계합니다.
