# Step-by-Step Tutorial Path (`modern-ffmpeg-cpp`)

> **Jump to Korean / 한국어 학습 경로 바로가기:** [Part B — 단계별 학습 경로 (한국어)](#part-b--단계별-학습-경로-한국어)
> Prerequisites: [GETTING-STARTED.md](./GETTING-STARTED.md) · [FFMPEG-CONCEPTS.md](./FFMPEG-CONCEPTS.md) · [HW-DECODE-GUIDE.md](./HW-DECODE-GUIDE.md)

Official FFmpeg Doxygen tells you *what* a function signature looks like, not *which order to learn things* or *where to read first*. Follow this 3-track path to go from zero FFmpeg experience to building a hardware-accelerated SDL3 player and a native MCP server.

---

## Part A — English Learning Path

![modern-ffmpeg-cpp step-by-step learning path diagram connecting Track A (01_media_info -> 02a_video_decode_png -> 03_audio_to_wav), Track B (02b_hw_decode -> 02c_custom_avio -> mff-mcp-server), Track C (04 -> 05 -> 06 -> 07 SDL3 player), and the 3-File Reading Rule](./assets/diagrams/tutorial-path-map.svg)

### The 3-File Reading Rule (How to Read Clean Architecture Examples)

Every example in `examples/` intentionally keeps `main.cpp` free of FFmpeg headers so core logic stays reusable. When studying any example, always read **three files in order**:
1. **`examples/XX_<name>/main.cpp`** — CLI flags & Dependency Injection (how adapters plug into use cases)
2. **`src/application/include/mff/application/*.hpp`** — Pure C++20 orchestration logic (zero FFmpeg/SDL3 headers)
3. **`src/adapters/ffmpeg/src/*.cpp`** (and `src/adapters/sdl3/src/*.cpp`) — Actual FFmpeg 7/8+ (`libav*`) and SDL3 C API calls wrapped in RAII

---

### Track A — Core FFmpeg Decoding (~1 hour)

| Step | Example | Core FFmpeg APIs Learned | Read This FFmpeg File |
|---|---|---|---|
| **1** | [`01_media_info`](../examples/01_media_info/README.md) | `avformat_open_input`, `avformat_find_stream_info`, `AVChannelLayout`, `av_guess_frame_rate`, RAII deleters | [`ffmpeg_media_probe.cpp`](../src/adapters/ffmpeg/src/ffmpeg_media_probe.cpp) |
| **2** | [`02a_video_decode_png`](../examples/02a_video_decode_png/README.md) | `avcodec_send_packet` / `avcodec_receive_frame`, `AVDISCARD_NONKEY`, `AV_FRAME_FLAG_KEY`, multi-point `av_seek_frame`, `SwsContext`, PNG encoding | [`ffmpeg_video_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`ffmpeg_png_sink.cpp`](../src/adapters/ffmpeg/src/ffmpeg_png_sink.cpp) |
| **3** | [`03_audio_to_wav`](../examples/03_audio_to_wav/README.md) | `swr_alloc_set_opts2`, `AVChannelLayout`, EOF resampler draining, pure C++ RIFF/WAVE header backpatching | [`ffmpeg_audio_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_audio_decoder.cpp) · [`wav_file_sink.cpp`](../src/adapters/file/src/wav_file_sink.cpp) |

---

### Track B — Production Extensions & AI Agents (~1 hour)

| Step | Example | Core FFmpeg / System APIs Learned | Read This Implementation File |
|---|---|---|---|
| **4** | [`02b_hw_decode`](../examples/02b_hw_decode/README.md) | `avcodec_get_hw_config`, `av_hwdevice_ctx_create` (`--hw-device`), `get_format`, `av_hwframe_transfer_data`, `hw_attempts` fallback diagnostics, `av_log_set_level` | [`ffmpeg_video_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`ffmpeg_logging.cpp`](../src/adapters/ffmpeg/src/ffmpeg_logging.cpp) |
| **5** | [`02c_custom_avio`](../examples/02c_custom_avio/README.md) | Custom `AVIOContext` (`avio_alloc_context`, `AVFMT_FLAG_CUSTOM_IO`, `AVSEEK_SIZE`), `noexcept` C callbacks, safe buffer teardown order | [`ffmpeg_avio_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_avio_decoder.cpp) · [`memory_byte_stream.cpp`](../src/adapters/file/src/memory_byte_stream.cpp) |
| **6** | [`mff-mcp-server`](../examples/mcp_server/README.md) | Native C++20 `stdio` JSON-RPC 2.0 MCP server, `--allow-dir` path sandboxing, `AVIOInterruptCB` network open timeout | [`mcp_server.cpp`](../src/adapters/mcp/src/mcp_server.cpp) · [`ffmpeg_raii.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp) |

---

### Track C — Native SDL3 Media Player (~2 hours)

| Step | Example | Core Playback & Sync Concepts Learned | Read These Implementation Files |
|---|---|---|---|
| **7** | [`04_sdl3_video_render`](../examples/04_sdl3_video_render/README.md) | Direct planar `YUV420P` GPU upload (`SDL_UpdateYUVTexture`), dynamic BT.709/BT.2020/BT.601 colorspace, zero-font `SDL_RenderDebugText` OSD (`Tab`/`I`) | [`ffmpeg_playback_source.cpp`](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp) · [`sdl3_video_sink.cpp`](../src/adapters/sdl3/src/sdl3_video_sink.cpp) |
| **8** | [`05_sdl3_audio_output`](../examples/05_sdl3_audio_output/README.md) | SDL3 `SDL_AudioStream` push playback (`SDL_PutAudioStreamData`, `SDL_GetAudioStreamQueued`), latency accounting | [`sdl3_audio_sink.cpp`](../src/adapters/sdl3/src/sdl3_audio_sink.cpp) |
| **9** | [`06_sdl3_av_sync`](../examples/06_sdl3_av_sync/README.md) | 3-thread pipeline, bounded queues, **Audio Master Clock** (`PlaybackClock`), video pacing & late-frame dropping, live drift telemetry | [`playback_engine.hpp`](../src/application/include/mff/application/playback_engine.hpp) · [`clock.hpp`](../src/domain/include/mff/domain/clock.hpp) |
| **10** | [`07_sdl3_seek_resync`](../examples/07_sdl3_seek_resync/README.md) | Generation-serial queue flushing, `av_seek_frame(AVSEEK_FLAG_BACKWARD)` + `avcodec_flush_buffers`, `SwrContext` reset, rapid-seek accumulation & paused preview | [`playback_engine.hpp`](../src/application/include/mff/application/playback_engine.hpp) · [`ffmpeg_playback_source.cpp`](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp) |

---

### Track D — Software Scaling, Color Metadata & Analysis (`v0.3.x`)

| Step | Example | Core FFmpeg APIs & Concepts Learned | Read These Implementation Files |
|---|---|---|---|
| **11** | [`08_sw_scale_colorspace`](../examples/08_sw_scale_colorspace/README.md) | RAII `SoftwareScaler`, `sws_alloc_context` + `sws_init_context`, `sws_setColorspaceDetails`, padded `linesize`, scaling flag trade-offs, no silent color guessing & `libswscale` gamut/HDR boundaries | [`software_scaler.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/software_scaler.hpp) · [`software_scaler.cpp`](../src/adapters/ffmpeg/src/software_scaler.cpp) |
| **12** | [`09_audio_filter_convert`](../examples/09_audio_filter_convert/README.md) | RAII `AVFilterGraph` (`abuffer` → `volume`/`atempo`/`loudnorm` → `aformat` → `abuffersink`), `5.1 → Stereo/Mono` downmix, decoder + filtergraph EOF flush | [`ffmpeg_audio_filter.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_audio_filter.hpp) · [`ffmpeg_audio_filter.cpp`](../src/adapters/ffmpeg/src/ffmpeg_audio_filter.cpp) |
| **13** | [`10a_filtergraph_intro`](../examples/10a_filtergraph_intro/README.md) | Step-by-step `libavfilter` video graph (`avfilter_graph_alloc`, `buffer` → `scale`/`format` → `buffersink`), strong exception safety, EOF flush | [`video_filter_graph.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/video_filter_graph.hpp) · [`video_filter_graph.cpp`](../src/adapters/ffmpeg/src/video_filter_graph.cpp) |
| **14** | [`10b_filtergraph_analysis`](../examples/10b_filtergraph_analysis/README.md) | Automated `libavfilter` quality analysis (`signalstats`, `scdet`, `blackdetect`, `freezedetect`, `silencedetect`, `ebur128`), baseline `PASS`/`WARN`/`FAIL` QC JSON, CSV export & MCP `analyze_video_quality` | [`quality_report.hpp`](../src/domain/include/mff/domain/quality_report.hpp) · [`ffmpeg_quality_analyzer.cpp`](../src/adapters/ffmpeg/src/ffmpeg_quality_analyzer.cpp) |
| **15** | [`10c_encode_mux`](../examples/10c_encode_mux/README.md) | Beginner video encoding & container muxing (`avcodec_send_frame`/`avcodec_receive_packet`, bitrate/GOP, `av_packet_rescale_ts`, `av_interleaved_write_frame`, `av_write_trailer`) + HW encoding (`nvenc`/`vaapi`/`videotoolbox`) comparison | [`ffmpeg_video_encoder.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_video_encoder.hpp) · [`ffmpeg_video_encoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_encoder.cpp) |
| **16** | [`10d_timeline_inspect`](../examples/10d_timeline_inspect/README.md) | Demux-only packet/GOP/bitrate timeline & stream/packet side data (rotation, HDR10) on exact integer timestamps + CSV/JSON & MCP `inspect_timeline` | [`timeline_report.hpp`](../src/domain/include/mff/domain/timeline_report.hpp) · [`ffmpeg_timeline_inspector.cpp`](../src/adapters/ffmpeg/src/ffmpeg_timeline_inspector.cpp) |
| **17** | [`10e_decode_seek_bench`](../examples/10e_decode_seek_bench/README.md) | Reproducible HW vs SW decode throughput & Seek accuracy/latency benchmark (`--json`) + [`SYNC-AND-DRIFT-GUIDE.md`](./SYNC-AND-DRIFT-GUIDE.md) | [`ffmpeg_benchmark.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_benchmark.hpp) · [`ffmpeg_benchmark.cpp`](../src/adapters/ffmpeg/src/ffmpeg_benchmark.cpp) |

---

## Part B — 단계별 학습 경로 (한국어)

![예제 01부터 07 및 mff-mcp-server까지 트랙 A(기초 디코딩), 트랙 B(HW 디코딩·커스텀 AVIO·MCP), 트랙 C(SDL3 네이티브 플레이어) 연결 구조와 3-파일 읽기 법칙을 보여주는 학습 경로 다이어그램](./assets/diagrams/tutorial-path-map.svg)

### 3-파일 읽기 법칙 (클린 아키텍처 예제 읽는 법)

`examples/` 아래의 `main.cpp`는 의도적으로 FFmpeg 헤더를 숨겨 코어 로직의 재사용성을 지킵니다. 어떤 예제를 보든 아래 **3개 파일 순서**로 읽으면 전체 흐름이 한 번에 잡힙니다.
1. **`examples/XX_<이름>/main.cpp`** — CLI 인자 처리와 의존성 조립(어댑터 연결)
2. **`src/application/include/mff/application/*.hpp`** — 순수 C++20 유즈케이스·동기화 오케스트레이션(FFmpeg/SDL3 헤더 0개)
3. **`src/adapters/ffmpeg/src/*.cpp`** (및 `src/adapters/sdl3/src/*.cpp`) — 실제 최신 FFmpeg 7/8+(`libav*`)와 SDL3 API 호출부

### 트랙별 완주 코스

- **트랙 A — 기초 디코딩 (약 1시간)**:
  1. [`01_media_info`](../examples/01_media_info/README.md): 컨테이너·스트림 메타데이터 조회 (`ffmpeg_media_probe.cpp`)
  2. [`02a_video_decode_png`](../examples/02a_video_decode_png/README.md): `send_packet`/`receive_frame` 루프·키프레임 탐색·PNG 저장 (`ffmpeg_video_decoder.cpp`)
  3. [`03_audio_to_wav`](../examples/03_audio_to_wav/README.md): `swr_alloc_set_opts2` 리샘플링·EOF 드레인·WAV 저장 (`ffmpeg_audio_decoder.cpp`)
- **트랙 B — 실전 확장 & AI 에이전트 (약 1시간)**:
  4. [`02b_hw_decode`](../examples/02b_hw_decode/README.md): GPU HW 디코딩 + `--hw-device`·`--verbose`·`hw_attempts` 실패 진단 (`ffmpeg_video_decoder.cpp`, `ffmpeg_logging.cpp`)
  5. [`02c_custom_avio`](../examples/02c_custom_avio/README.md): 메모리 버퍼 커스텀 `AVIOContext` + `noexcept` 콜백 (`ffmpeg_avio_decoder.cpp`)
  6. [`mff-mcp-server`](../examples/mcp_server/README.md): 네이티브 C++20 `stdio` MCP 서버 + `--allow-dir` 샌드박스 (`mcp_server.cpp`)
- **트랙 C — 네이티브 SDL3 플레이어 (약 2시간)**:
  7. [`04_sdl3_video_render`](../examples/04_sdl3_video_render/README.md): 평면 `YUV420P` GPU 직접 렌더링 + `Tab`/`I` 실시간 OSD (`sdl3_video_sink.cpp`)
  8. [`05_sdl3_audio_output`](../examples/05_sdl3_audio_output/README.md): SDL3 `SDL_AudioStream` 실시간 오디오 출력 (`sdl3_audio_sink.cpp`)
  9. [`06_sdl3_av_sync`](../examples/06_sdl3_av_sync/README.md): 3-스레드 파이프라인 + 오디오 마스터 클럭 A/V 동기화 (`playback_engine.hpp`)
  10. [`07_sdl3_seek_resync`](../examples/07_sdl3_seek_resync/README.md): 세대(`serial`) 큐 플러시 + Seek/재동기화 + 일시정지 프리뷰 (`playback_engine.hpp`, `ffmpeg_playback_source.cpp`)
- **트랙 D — 소프트웨어 스케일링 · 색 메타데이터 · 분석 (`v0.3.x`)**:
  11. [`08_sw_scale_colorspace`](../examples/08_sw_scale_colorspace/README.md): RAII `SoftwareScaler` (`sws_alloc_context` + `sws_init_context` + `sws_setColorspaceDetails`), 패딩 `linesize` 안전 복사, 스케일링 플래그 비교, 미지정 색 메타데이터 임의 추정 금지 및 `libswscale` 한계 (`software_scaler.hpp`, `software_scaler.cpp`)
  12. [`09_audio_filter_convert`](../examples/09_audio_filter_convert/README.md): RAII `AVFilterGraph` 오디오 필터(`5.1 → Stereo`, `volume`, `atempo`, `loudnorm`) 및 EOF 플러시 (`ffmpeg_audio_filter.hpp`, `ffmpeg_audio_filter.cpp`)
  13. [`10a_filtergraph_intro`](../examples/10a_filtergraph_intro/README.md): 단계별 `libavfilter` 비디오 필터 그래프(`avfilter_graph_alloc` → `buffer` → `scale`/`format` → `buffersink`), 강한 예외 안전성 및 EOF 플러시 (`video_filter_graph.hpp`, `video_filter_graph.cpp`)
  14. [`10b_filtergraph_analysis`](../examples/10b_filtergraph_analysis/README.md): `libavfilter` 품질 분석(`signalstats`, `scdet`, `blackdetect`, `freezedetect`, `silencedetect`, `ebur128`) + 기본 `PASS`/`WARN`/`FAIL` QC JSON·CSV 및 MCP `analyze_video_quality` (`quality_report.hpp`, `ffmpeg_quality_analyzer.cpp`)
  15. [`10c_encode_mux`](../examples/10c_encode_mux/README.md): 프레임 인코딩·컨테이너 먹싱 입문(`avcodec_send_frame`/`avcodec_receive_packet`, `av_packet_rescale_ts`, `av_interleaved_write_frame`, `av_write_trailer`) + HW 인코딩(`nvenc`/`vaapi`/`videotoolbox`) 비교 (`ffmpeg_video_encoder.hpp`, `ffmpeg_video_encoder.cpp`)
  16. [`10d_timeline_inspect`](../examples/10d_timeline_inspect/README.md): 디먹스 전용 패킷·GOP·비트레이트 타임라인 및 사이드데이터(회전·HDR10) 검사 + JSON/CSV & MCP `inspect_timeline` (`timeline_report.hpp`, `ffmpeg_timeline_inspector.cpp`)
  17. [`10e_decode_seek_bench`](../examples/10e_decode_seek_bench/README.md): 재현 가능한 HW vs SW 디코딩 & Seek 정확도·지연시간 벤치마크(`--json`) + [`SYNC-AND-DRIFT-GUIDE.md`](./SYNC-AND-DRIFT-GUIDE.md) (`ffmpeg_benchmark.hpp`, `ffmpeg_benchmark.cpp`)
