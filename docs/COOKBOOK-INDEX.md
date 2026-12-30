# Task & FFmpeg API Reverse Index (`modern-ffmpeg-cpp`)

> **Jump to Korean / 한국어 역색인 바로가기:** [Part B — 작업별 · FFmpeg API 역색인 (한국어)](#part-b--작업별--ffmpeg-api-역색인-한국어)
> Related docs: [GETTING-STARTED.md](./GETTING-STARTED.md) · [TUTORIAL-PATH.md](./TUTORIAL-PATH.md) · [HW-DECODE-GUIDE.md](./HW-DECODE-GUIDE.md) · [FFMPEG-CONCEPTS.md](./FFMPEG-CONCEPTS.md) · [FAQ-TROUBLESHOOTING.md](./FAQ-TROUBLESHOOTING.md)

Need to solve a specific FFmpeg C++ problem right now? Jump straight from **what you want to do** or **which FFmpeg 7/8+ API you are looking for** directly to the working example and CI-verified implementation file.

---

## Part A — English Reverse Index

![Visual map of modern-ffmpeg-cpp examples 01 through 07 plus mff-mcp-server grouped into Core Decoding, Production Extensions, and Native SDL3 Player tracks](./assets/diagrams/tutorial-path-map.svg)

### 1. "I Want To..." (Task-Oriented Cookbook Index)

| What You Want To Do | Runnable Example | Implementation File(s) |
|---|---|---|
| **Inspect container/stream metadata as JSON** (codecs, FPS, resolution, `AVChannelLayout`) | [`01_media_info`](../examples/01_media_info/README.md) | [`ffmpeg_media_probe.cpp`](../src/adapters/ffmpeg/src/ffmpeg_media_probe.cpp) |
| **Extract keyframes or exact timestamps as resized PNGs** (`--timestamps`, `--even`, `--max-width`) | [`02a_video_decode_png`](../examples/02a_video_decode_png/README.md) | [`ffmpeg_video_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`ffmpeg_png_sink.cpp`](../src/adapters/ffmpeg/src/ffmpeg_png_sink.cpp) |
| **Use GPU hardware decoding (`D3D11VA`/`CUDA`/`VAAPI`/`VideoToolbox`) with SW fallback & diagnostics** | [`02b_hw_decode`](../examples/02b_hw_decode/README.md) | [`ffmpeg_video_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`ffmpeg_logging.cpp`](../src/adapters/ffmpeg/src/ffmpeg_logging.cpp) · [HW-DECODE-GUIDE.md](./HW-DECODE-GUIDE.md) |
| **Diagnose why HW decode fell back to CPU** (`hw_attempts`, `--hw-device`, `--verbose`, `--ffmpeg-log`) | [`02b_hw_decode`](../examples/02b_hw_decode/README.md) | [`ffmpeg_video_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`ffmpeg_playback_source.cpp`](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp) |
| **Decode video from an in-memory buffer / custom stream** (no file path, exception-safe C callbacks) | [`02c_custom_avio`](../examples/02c_custom_avio/README.md) | [`ffmpeg_avio_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_avio_decoder.cpp) · [`memory_byte_stream.cpp`](../src/adapters/file/src/memory_byte_stream.cpp) |
| **Resample 5.1/48kHz audio to 16kHz Mono or 48kHz Stereo WAV** | [`03_audio_to_wav`](../examples/03_audio_to_wav/README.md) | [`ffmpeg_audio_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_audio_decoder.cpp) · [`wav_file_sink.cpp`](../src/adapters/file/src/wav_file_sink.cpp) |
| **Render planar `YUV420P` directly on GPU with accurate BT.709/BT.2020 colorspace & live OSD** | [`04_sdl3_video_render`](../examples/04_sdl3_video_render/README.md) | [`sdl3_video_sink.cpp`](../src/adapters/sdl3/src/sdl3_video_sink.cpp) · [`ffmpeg_playback_source.cpp`](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp) |
| **Play decoded PCM audio via SDL3 `SDL_AudioStream`** | [`05_sdl3_audio_output`](../examples/05_sdl3_audio_output/README.md) | [`sdl3_audio_sink.cpp`](../src/adapters/sdl3/src/sdl3_audio_sink.cpp) |
| **Synchronize video & audio with an Audio Master Clock** (multithreaded queues, drift telemetry) | [`06_sdl3_av_sync`](../examples/06_sdl3_av_sync/README.md) | [`playback_engine.hpp`](../src/application/include/mff/application/playback_engine.hpp) · [`clock.hpp`](../src/domain/include/mff/domain/clock.hpp) |
| **Implement zero-drop interactive Seek & Resync** (queue serial flush, `SwrContext` reset, paused preview) | [`07_sdl3_seek_resync`](../examples/07_sdl3_seek_resync/README.md) | [`playback_engine.hpp`](../src/application/include/mff/application/playback_engine.hpp) · [`ffmpeg_playback_source.cpp`](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp) |
| **Scale frames, convert pixel formats & handle padded `linesize` / color metadata honestly** (`SoftwareScaler`, `--flags`, `--src-cs`/`--src-range`, `--demo-errors`) | [`08_sw_scale_colorspace`](../examples/08_sw_scale_colorspace/README.md) | [`software_scaler.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/software_scaler.hpp) · [`software_scaler.cpp`](../src/adapters/ffmpeg/src/software_scaler.cpp) |
| **Fix untagged HD (`>=720p`) BT.601 color shift in `libswscale`** (`UnspecifiedColorPolicy::Strict` warning vs opt-in `HdBt709Heuristic` / `--untagged-policy hd-bt709`) | [`08_sw_scale_colorspace`](../examples/08_sw_scale_colorspace/README.md) | [`software_scaler.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/software_scaler.hpp) · [`software_scaler.cpp`](../src/adapters/ffmpeg/src/software_scaler.cpp) |
| **Apply `libavfilter` audio filters (`volume`, `atempo`, `loudnorm`) & `5.1 → Stereo/Mono` downmix to WAV** | [`09_audio_filter_convert`](../examples/09_audio_filter_convert/README.md) | [`ffmpeg_audio_filter.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_audio_filter.hpp) · [`ffmpeg_audio_filter.cpp`](../src/adapters/ffmpeg/src/ffmpeg_audio_filter.cpp) |
| **Build a `libavfilter` video filter graph (`buffer` → `scale`/`format`/`hflip` → `buffersink`)** | [`10a_filtergraph_intro`](../examples/10a_filtergraph_intro/README.md) | [`video_filter_graph.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/video_filter_graph.hpp) · [`video_filter_graph.cpp`](../src/adapters/ffmpeg/src/video_filter_graph.cpp) |
| **Run automated video/audio quality analysis (`signalstats`, `scdet`, `blackdetect`, `freezedetect`, `silencedetect`, `ebur128`) + baseline `PASS`/`WARN`/`FAIL` QC JSON & CSV** | [`10b_filtergraph_analysis`](../examples/10b_filtergraph_analysis/README.md) · [`mff-mcp-server`](../examples/mcp_server/README.md) | [`quality_report.hpp`](../src/domain/include/mff/domain/quality_report.hpp) · [`ffmpeg_quality_analyzer.cpp`](../src/adapters/ffmpeg/src/ffmpeg_quality_analyzer.cpp) |
| **Encode frames & mux to MP4/MKV (`bit_rate`, `gop_size`, `av_packet_rescale_ts`, HW `nvenc`/`vaapi`/`videotoolbox` comparison)** | [`10c_encode_mux`](../examples/10c_encode_mux/README.md) | [`ffmpeg_video_encoder.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_video_encoder.hpp) · [`ffmpeg_video_encoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_encoder.cpp) |
| **Inspect packet/GOP/bitrate timelines, B-frames, DTS monotonicity & rotation/HDR10 side data (JSON/CSV & MCP `inspect_timeline`)** | [`10d_timeline_inspect`](../examples/10d_timeline_inspect/README.md) · [`mff-mcp-server`](../examples/mcp_server/README.md) | [`timeline_report.hpp`](../src/domain/include/mff/domain/timeline_report.hpp) · [`ffmpeg_timeline_inspector.cpp`](../src/adapters/ffmpeg/src/ffmpeg_timeline_inspector.cpp) |
| **Benchmark HW vs SW decode speed & Seek accuracy/latency (`--json`) + study A/V sync & shared `IClock`** | [`10e_decode_seek_bench`](../examples/10e_decode_seek_bench/README.md) · [`SYNC-AND-DRIFT-GUIDE.md`](./SYNC-AND-DRIFT-GUIDE.md) | [`ffmpeg_benchmark.cpp`](../src/adapters/ffmpeg/src/ffmpeg_benchmark.cpp) · [`timestamp.hpp`](../src/domain/include/mff/domain/timestamp.hpp) · [`playback_engine.hpp`](../src/application/include/mff/application/playback_engine.hpp) |
| **Debug C++ `libav*` memory leaks, crashes & run `ASan`/`UBSan`/`LSan`** | [`MEMORY-AND-CRASH-DEBUGGING.md`](./MEMORY-AND-CRASH-DEBUGGING.md) | [`ffmpeg_raii.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp) · [`tests/unit_tests.cpp`](../tests/unit_tests.cpp) |
| **Guard network URL opens against indefinite hangs** (`AVIOInterruptCB` + `rw_timeout`) | [`01_media_info`](../examples/01_media_info/README.md) · [`mff-mcp-server`](../examples/mcp_server/README.md) | [`ffmpeg_raii.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp) |
| **Expose FFmpeg tools to AI agents over native C++20 `stdio` MCP with `--allow-dir` sandbox** | [`mff-mcp-server`](../examples/mcp_server/README.md) | [`mcp_server.cpp`](../src/adapters/mcp/src/mcp_server.cpp) · [`mini_json.hpp`](../src/adapters/mcp/src/mini_json.hpp) · [MCP-GUIDE.md](./MCP-GUIDE.md) |

### 2. FFmpeg 7/8+ & SDL3 API Reverse Index

| API / Pattern | Where Used in This Repo |
|---|---|
| RAII `std::unique_ptr` deleters (`AVFormatContext`, `AVCodecContext`, `AVFrame`, `AVPacket`, `SwsContext`, `SwrContext`, `AVBufferRef`) | [`ffmpeg_raii.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp) |
| `avformat_open_input` + `AVIOInterruptCB` timeout + `av_strerror` | [`ffmpeg_raii.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp) |
| `avio_alloc_context` + `AVFMT_FLAG_CUSTOM_IO` + `AVSEEK_SIZE` + `noexcept` callbacks | [`ffmpeg_avio_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_avio_decoder.cpp) |
| `avcodec_send_packet` / `avcodec_receive_frame` + `AV_FRAME_FLAG_KEY` + EOF flush | [`ffmpeg_video_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) |
| `avcodec_get_hw_config` + `av_hwdevice_ctx_create` + `get_format` + `av_hwframe_transfer_data` | [`ffmpeg_video_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`ffmpeg_playback_source.cpp`](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp) |
| `av_log_set_level` (wrapped with zero FFmpeg headers exposed to callers) | [`ffmpeg_logging.cpp`](../src/adapters/ffmpeg/src/ffmpeg_logging.cpp) |
| `sws_alloc_context` + `av_opt_set_int` + `sws_init_context` + `sws_setColorspaceDetails` + `sws_scale` (RAII `SoftwareScaler`) | [`software_scaler.cpp`](../src/adapters/ffmpeg/src/software_scaler.cpp) · [`ffmpeg_video_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`ffmpeg_playback_source.cpp`](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp) |
| `swr_alloc_set_opts2` + `AVChannelLayout` + EOF drain + seek reset (`swr_close`/`swr_init`) | [`ffmpeg_audio_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_audio_decoder.cpp) · [`ffmpeg_playback_source.cpp`](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp) |
| `avfilter_graph_alloc` + `abuffer`/`abuffersink` + `volume`/`atempo`/`loudnorm` + `aformat` EOF flush | [`ffmpeg_audio_filter.cpp`](../src/adapters/ffmpeg/src/ffmpeg_audio_filter.cpp) |
| `avfilter_graph_alloc` + `buffer`/`buffersink` + `avfilter_graph_parse_ptr` (`scale`/`format` video graph) | [`video_filter_graph.cpp`](../src/adapters/ffmpeg/src/video_filter_graph.cpp) |
| `AVFrame::metadata` (`av_dict_get`) for `signalstats`, `scdet`, `blackdetect`, `freezedetect`, `silencedetect`, `ebur128=metadata=1` | [`ffmpeg_quality_analyzer.cpp`](../src/adapters/ffmpeg/src/ffmpeg_quality_analyzer.cpp) |
| `avformat_alloc_output_context2` + `avcodec_send_frame`/`avcodec_receive_packet` + `av_packet_rescale_ts` + `av_interleaved_write_frame` + `av_write_trailer` | [`ffmpeg_video_encoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_encoder.cpp) |
| `av_read_frame` packet/GOP timeline + `codecpar->coded_side_data` (`AV_PKT_DATA_DISPLAYMATRIX`, HDR10) | [`ffmpeg_timeline_inspector.cpp`](../src/adapters/ffmpeg/src/ffmpeg_timeline_inspector.cpp) |
| Exact integer `Timestamp`/`Rational` rescaling, injectable shared `IClock`, `.` frame step & HW/SW + Seek benchmarks | [`timestamp.hpp`](../src/domain/include/mff/domain/timestamp.hpp) · [`playback_engine.hpp`](../src/application/include/mff/application/playback_engine.hpp) · [`ffmpeg_benchmark.cpp`](../src/adapters/ffmpeg/src/ffmpeg_benchmark.cpp) |
| `av_seek_frame(AVSEEK_FLAG_BACKWARD)` + `avcodec_flush_buffers` + fast-forward resync | [`ffmpeg_playback_source.cpp`](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp) |
| `SDL_CreateTextureWithProperties` (`SDL_COLORSPACE_BT709_LIMITED` / `BT2020` / `BT601`) + `SDL_UpdateYUVTexture` + `SDL_RenderDebugText` | [`sdl3_video_sink.cpp`](../src/adapters/sdl3/src/sdl3_video_sink.cpp) |
| `SDL_OpenAudioDeviceStream` + `SDL_PutAudioStreamData` + `SDL_GetAudioStreamQueued` + `SDL_ClearAudioStream` | [`sdl3_audio_sink.cpp`](../src/adapters/sdl3/src/sdl3_audio_sink.cpp) |

---

## Part B — 작업별 · FFmpeg API 역색인 (한국어)

![예제 01~07 및 mff-mcp-server를 기초 디코딩, 실전 확장, SDL3 네이티브 플레이어 트랙으로 연결한 전체 기능 지도 다이어그램](./assets/diagrams/tutorial-path-map.svg)

원하는 작업이나 찾고 싶은 FFmpeg 7/8+ API 이름에서 곧바로 실행 가능한 예제와 CI 검증 소스 파일로 이동할 수 있는 역색인입니다.

### 1. “~하고 싶다” 작업별 역색인

| 해결하려는 작업 | 실행 예제 | 핵심 구현 파일 |
|---|---|---|
| **컨테이너·스트림 메타데이터를 JSON으로 조회** (코덱·FPS·해상도·`AVChannelLayout`) | [`01_media_info`](../examples/01_media_info/README.md) | [`ffmpeg_media_probe.cpp`](../src/adapters/ffmpeg/src/ffmpeg_media_probe.cpp) |
| **지정 타임스탬프·균등 간격 키프레임 PNG 추출 및 리사이즈** | [`02a_video_decode_png`](../examples/02a_video_decode_png/README.md) | [`ffmpeg_video_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`ffmpeg_png_sink.cpp`](../src/adapters/ffmpeg/src/ffmpeg_png_sink.cpp) |
| **GPU 하드웨어 디코딩(`D3D11VA`/`CUDA`/`VAAPI`/`VideoToolbox`) + SW 자동 폴백** | [`02b_hw_decode`](../examples/02b_hw_decode/README.md) | [`ffmpeg_video_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [HW-DECODE-GUIDE.md](./HW-DECODE-GUIDE.md) |
| **HW 폴백 원인 진단** (`hw_attempts`, `--hw-device`, `--verbose`, `--ffmpeg-log`) | [`02b_hw_decode`](../examples/02b_hw_decode/README.md) | [`ffmpeg_video_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`ffmpeg_logging.cpp`](../src/adapters/ffmpeg/src/ffmpeg_logging.cpp) |
| **파일 경로 없이 메모리 버퍼에서 커스텀 `AVIOContext` 디코딩** | [`02c_custom_avio`](../examples/02c_custom_avio/README.md) | [`ffmpeg_avio_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_avio_decoder.cpp) · [`memory_byte_stream.cpp`](../src/adapters/file/src/memory_byte_stream.cpp) |
| **5.1/48kHz 오디오를 16kHz 모노·48kHz 스테레오 WAV로 리샘플링** | [`03_audio_to_wav`](../examples/03_audio_to_wav/README.md) | [`ffmpeg_audio_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_audio_decoder.cpp) · [`wav_file_sink.cpp`](../src/adapters/file/src/wav_file_sink.cpp) |
| **평면 `YUV420P` GPU 직접 렌더링 + BT.709/BT.2020 색공간 + `Tab`/`I` 실시간 OSD** | [`04_sdl3_video_render`](../examples/04_sdl3_video_render/README.md) | [`sdl3_video_sink.cpp`](../src/adapters/sdl3/src/sdl3_video_sink.cpp) · [`ffmpeg_playback_source.cpp`](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp) |
| **SDL3 `SDL_AudioStream`으로 실시간 오디오 출력** | [`05_sdl3_audio_output`](../examples/05_sdl3_audio_output/README.md) | [`sdl3_audio_sink.cpp`](../src/adapters/sdl3/src/sdl3_audio_sink.cpp) |
| **오디오 마스터 클럭 기반 멀티스레드 A/V 동기화** | [`06_sdl3_av_sync`](../examples/06_sdl3_av_sync/README.md) | [`playback_engine.hpp`](../src/application/include/mff/application/playback_engine.hpp) · [`clock.hpp`](../src/domain/include/mff/domain/clock.hpp) |
| **제로 드롭 Seek & 재동기화 + 일시정지 중 Seek 프리뷰** | [`07_sdl3_seek_resync`](../examples/07_sdl3_seek_resync/README.md) | [`playback_engine.hpp`](../src/application/include/mff/application/playback_engine.hpp) · [`ffmpeg_playback_source.cpp`](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp) |
| **프레임 리사이즈·픽셀 포맷 변환·패딩 `linesize` 및 정직한 색 메타데이터 처리** (`SoftwareScaler`, `--flags`, `--demo-errors`) | [`08_sw_scale_colorspace`](../examples/08_sw_scale_colorspace/README.md) | [`software_scaler.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/software_scaler.hpp) · [`software_scaler.cpp`](../src/adapters/ffmpeg/src/software_scaler.cpp) |
| **태그 없는 HD(`>=720p`) 영상이 `libswscale`에서 BT.601로 색이 틀어지는 문제 해결** (`Strict` 경고 vs 선택형 `--untagged-policy hd-bt709`) | [`08_sw_scale_colorspace`](../examples/08_sw_scale_colorspace/README.md) | [`software_scaler.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/software_scaler.hpp) · [`software_scaler.cpp`](../src/adapters/ffmpeg/src/software_scaler.cpp) |
| **`libavfilter` 오디오 필터(`volume`, `atempo`, `loudnorm`) 및 `5.1 → Stereo/Mono` 다운믹스 WAV 저장** | [`09_audio_filter_convert`](../examples/09_audio_filter_convert/README.md) | [`ffmpeg_audio_filter.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_audio_filter.hpp) · [`ffmpeg_audio_filter.cpp`](../src/adapters/ffmpeg/src/ffmpeg_audio_filter.cpp) |
| **`libavfilter` 비디오 필터 그래프 구성 (`buffer` → `scale`/`format`/`hflip` → `buffersink`)** | [`10a_filtergraph_intro`](../examples/10a_filtergraph_intro/README.md) | [`video_filter_graph.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/video_filter_graph.hpp) · [`video_filter_graph.cpp`](../src/adapters/ffmpeg/src/video_filter_graph.cpp) |
| **자동 비디오/오디오 품질 분석 (`signalstats`, `scdet`, `blackdetect`, `freezedetect`, `silencedetect`, `ebur128`) + 기본 `PASS`/`WARN`/`FAIL` QC JSON·CSV** | [`10b_filtergraph_analysis`](../examples/10b_filtergraph_analysis/README.md) · [`mff-mcp-server`](../examples/mcp_server/README.md) | [`quality_report.hpp`](../src/domain/include/mff/domain/quality_report.hpp) · [`ffmpeg_quality_analyzer.cpp`](../src/adapters/ffmpeg/src/ffmpeg_quality_analyzer.cpp) |
| **프레임 인코딩 및 MP4/MKV 먹싱 (`bit_rate`, `gop_size`, `av_packet_rescale_ts`, HW `nvenc`/`vaapi`/`videotoolbox` 비교)** | [`10c_encode_mux`](../examples/10c_encode_mux/README.md) | [`ffmpeg_video_encoder.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_video_encoder.hpp) · [`ffmpeg_video_encoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_encoder.cpp) |
| **패킷/GOP/비트레이트 타임라인·B프레임·DTS 단조성·회전/HDR10 사이드데이터 검사 (JSON/CSV & MCP `inspect_timeline`)** | [`10d_timeline_inspect`](../examples/10d_timeline_inspect/README.md) · [`mff-mcp-server`](../examples/mcp_server/README.md) | [`timeline_report.hpp`](../src/domain/include/mff/domain/timeline_report.hpp) · [`ffmpeg_timeline_inspector.cpp`](../src/adapters/ffmpeg/src/ffmpeg_timeline_inspector.cpp) |
| **HW vs SW 디코딩 속도·Seek 정확도/지연시간 벤치마크 (`--json`) & A/V 동기화·공유 `IClock` 아키텍처** | [`10e_decode_seek_bench`](../examples/10e_decode_seek_bench/README.md) · [`SYNC-AND-DRIFT-GUIDE.md`](./SYNC-AND-DRIFT-GUIDE.md) | [`ffmpeg_benchmark.cpp`](../src/adapters/ffmpeg/src/ffmpeg_benchmark.cpp) · [`timestamp.hpp`](../src/domain/include/mff/domain/timestamp.hpp) · [`playback_engine.hpp`](../src/application/include/mff/application/playback_engine.hpp) |
| **C++ `libav*` 메모리 누수·크래시 디버깅 및 `ASan`/`UBSan`/`LSan` 검증** | [`MEMORY-AND-CRASH-DEBUGGING.md`](./MEMORY-AND-CRASH-DEBUGGING.md) | [`ffmpeg_raii.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp) · [`tests/unit_tests.cpp`](../tests/unit_tests.cpp) |
| **네트워크 URL 오픈 무한 대기 방지 (`AVIOInterruptCB` + `rw_timeout`)** | [`01_media_info`](../examples/01_media_info/README.md) · [`mff-mcp-server`](../examples/mcp_server/README.md) | [`ffmpeg_raii.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp) |
| **AI 에이전트용 네이티브 C++20 `stdio` MCP 서버 + `--allow-dir` 샌드박스** | [`mff-mcp-server`](../examples/mcp_server/README.md) | [`mcp_server.cpp`](../src/adapters/mcp/src/mcp_server.cpp) · [MCP-GUIDE.md](./MCP-GUIDE.md) |

### 2. FFmpeg 7/8+ · SDL3 주요 API 바로가기

- **RAII 래퍼 & `av_strerror` & 네트워크 타임아웃**: [`ffmpeg_raii.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp)
- **`avcodec_send_packet` / `avcodec_receive_frame` / `AV_FRAME_FLAG_KEY` / HW 초기화 & `hw_attempts`**: [`ffmpeg_video_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp)
- **`av_log_set_level` 래퍼**: [`ffmpeg_logging.cpp`](../src/adapters/ffmpeg/src/ffmpeg_logging.cpp)
- **커스텀 `AVIOContext` (`AVSEEK_SIZE`, `noexcept` 콜백)**: [`ffmpeg_avio_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_avio_decoder.cpp)
- **`swr_alloc_set_opts2` + `AVChannelLayout` + EOF 드레인**: [`ffmpeg_audio_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_audio_decoder.cpp)
- **RAII `SoftwareScaler` (`sws_alloc_context` + `sws_init_context` + `sws_setColorspaceDetails` + `sws_scale`)**: [`software_scaler.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/software_scaler.hpp) · [`software_scaler.cpp`](../src/adapters/ffmpeg/src/software_scaler.cpp)
- **RAII `AudioFilterPipeline` (`abuffer` → `volume`/`atempo`/`loudnorm` → `aformat` → `abuffersink`)**: [`ffmpeg_audio_filter.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_audio_filter.hpp) · [`ffmpeg_audio_filter.cpp`](../src/adapters/ffmpeg/src/ffmpeg_audio_filter.cpp)
- **RAII `VideoFilterGraph` (`buffer` → `scale`/`format` → `buffersink`)**: [`video_filter_graph.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/video_filter_graph.hpp) · [`video_filter_graph.cpp`](../src/adapters/ffmpeg/src/video_filter_graph.cpp)
- **품질 분석 `AVFrame::metadata` (`signalstats`, `scdet`, `blackdetect`, `freezedetect`, `silencedetect`, `ebur128`) & 기본 QC 판정**: [`ffmpeg_quality_analyzer.cpp`](../src/adapters/ffmpeg/src/ffmpeg_quality_analyzer.cpp) · [`quality_report.hpp`](../src/domain/include/mff/domain/quality_report.hpp)
- **비디오 인코딩·먹싱 (`avcodec_send_frame`, `av_packet_rescale_ts`, `av_interleaved_write_frame`, HW `nvenc`/`vaapi`/`videotoolbox`)**: [`ffmpeg_video_encoder.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_video_encoder.hpp) · [`ffmpeg_video_encoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_video_encoder.cpp)
- **패킷/GOP/비트레이트 타임라인 & `codecpar->coded_side_data` (회전·HDR10)**: [`ffmpeg_timeline_inspector.cpp`](../src/adapters/ffmpeg/src/ffmpeg_timeline_inspector.cpp) · [`timeline_report.hpp`](../src/domain/include/mff/domain/timeline_report.hpp)
- **정수 타임스탬프·공유 `IClock`·HW/SW & Seek 벤치마크**: [`timestamp.hpp`](../src/domain/include/mff/domain/timestamp.hpp) · [`ffmpeg_benchmark.cpp`](../src/adapters/ffmpeg/src/ffmpeg_benchmark.cpp) · [SYNC-AND-DRIFT-GUIDE.md](./SYNC-AND-DRIFT-GUIDE.md)
- **`av_seek_frame` + `avcodec_flush_buffers` + `SwrContext` 리셋**: [`ffmpeg_playback_source.cpp`](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)
- **SDL3 YUV420P 동적 색공간 + `SDL_RenderDebugText` OSD**: [`sdl3_video_sink.cpp`](../src/adapters/sdl3/src/sdl3_video_sink.cpp)
- **SDL3 `SDL_AudioStream` 출력 및 지연 계산**: [`sdl3_audio_sink.cpp`](../src/adapters/sdl3/src/sdl3_audio_sink.cpp)
