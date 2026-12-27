# Example 09: `09_audio_filter_convert`

> Prev: [`08_sw_scale_colorspace`](../08_sw_scale_colorspace/README.md) · Next: [`10a_filtergraph_intro`](../10a_filtergraph_intro/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md)

A Modern C++20 RAII **`libavfilter` audio filter graph** example demonstrating `5.1 → Stereo/Mono` downmix, `volume`, `atempo` (speed without pitch shift), and `loudnorm` (EBU R128 loudness normalization) streaming cleanly to a standalone RIFF/WAVE file (`WavFileSink`).

---

## Part A — English

![Audio filter graph pipeline diagram showing abuffer input with AVChannelLayout, audio filter chain (volume, atempo, loudnorm), aformat + abuffersink with automatic aresample downmix, and EOF flush to WavFileSink](../../docs/assets/diagrams/audio-filter-graph.svg)

### What You Will Learn
- Building a reusable RAII `AVFilterGraph` ([`AudioFilterPipeline`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_audio_filter.hpp)) using `abuffer` → custom audio filters → `aformat` → `abuffersink` with **zero deprecated FFmpeg APIs** and **zero global mutable state**.
- Letting `libavfilter`'s `aformat` negotiate automatic `aresample` (`5.1 → Stereo` or `16kHz Mono`) portably across FFmpeg 6.1, 7.x, and 8.x.
- Flushing **both** the decoder (`avcodec_send_packet(nullptr)`) and the filter graph (`av_buffersrc_add_frame_flags(src, nullptr, 0)`) so stateful filters like `loudnorm` and `atempo` never truncate the tail of your audio.

### Build & Run
```powershell
# Windows (MSVC) — works with zero external media files via --synthetic!
.\build.bat 09_audio_filter_convert
.\build\examples\09_audio_filter_convert\09_audio_filter_convert.exe --synthetic .\out_norm.wav --volume 0.8 --atempo 1.25 --loudnorm --json
.\build\examples\09_audio_filter_convert\09_audio_filter_convert.exe sample_test.mp4 .\out_speech.wav --loudnorm --16k-mono --json
```
```bash
# Linux / macOS
cmake --build build --target 09_audio_filter_convert
./build/examples/09_audio_filter_convert/09_audio_filter_convert --synthetic out_norm.wav --volume 0.8 --atempo 1.25 --loudnorm --json
./build/examples/09_audio_filter_convert/09_audio_filter_convert sample_test.mp4 out_speech.wav --loudnorm --16k-mono --json
```

### Common Audio Filters Covered
| Flag | Underlying `libavfilter` Expression | Typical Use Case |
|---|---|---|
| `--volume 0.5` / `--volume -3dB` | `volume=<gain>` | Gain adjustment / attenuation |
| `--atempo 1.25` | `atempo=<0.5..2.0>` | Speed up / slow down speech without chipmunk pitch shift |
| `--loudnorm` | `loudnorm=I=-16:TP=-1.5:LRA=11` | Broadcast/podcast/web EBU R128 loudness normalization |
| `--16k-mono` | `aformat=sample_fmts=s16:sample_rates=16000:channel_layouts=mono` | 5.1/Stereo downmix to speech-AI ready 16 kHz Mono WAV |

### Where to Read the FFmpeg Code
1. CLI & synthetic 440Hz stereo sine generator: [`main.cpp`](./main.cpp)
2. Reusable RAII `AudioFilterPipeline` & `FfmpegAudioFilterProcessor` header: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_audio_filter.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_audio_filter.hpp)
3. `avfilter_graph_alloc` + `avfilter_graph_parse_ptr` + `avfilter_graph_config` + EOF flush implementation: [`src/adapters/ffmpeg/src/ffmpeg_audio_filter.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_audio_filter.cpp)
4. RAII `FilterGraphPtr` & `FilterInOutPtr` deleters: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp)
5. Automated unit tests (`volume`, `atempo`, `loudnorm`, invalid filter rejection): [`tests/unit_tests.cpp`](../../tests/unit_tests.cpp)

### Common Pitfalls
- **Forgetting to flush the filter graph at EOF**: `loudnorm` and `atempo` buffer frames internally; calling `push_frame(nullptr)` and draining `pull_frame()` until `EOF` is mandatory.
- **Using legacy integer `channel_layout` bitmasks**: Always format channel layouts with `av_channel_layout_describe()` (e.g. `5.1(side)`, `stereo`, `mono`).

---

## Part B — 한국어

![AVChannelLayout 기반 abuffer 입력, volume·atempo·loudnorm 필터 체인, 자동 aresample 다운믹스를 수행하는 aformat·abuffersink, 그리고 EOF 플러시 후 WavFileSink로 출력되는 오디오 필터 그래프 다이어그램](../../docs/assets/diagrams/audio-filter-graph.svg)

### 이 예제에서 배우는 것
- Modern C++20 RAII 클래스 [`AudioFilterPipeline`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_audio_filter.hpp)로 `abuffer` → 오디오 필터 체인(`volume`, `atempo`, `loudnorm`) → `aformat` → `abuffersink` 그래프를 Deprecated API 없이 안전하게 구성하는 방법
- `aformat`을 그래프 말단에 두어 `5.1 → Stereo` / `16kHz Mono` 다운믹스와 리샘플링을 FFmpeg 6.1/7/8에서 동일하게 자동 처리하는 패턴
- 디코더 EOF 플러시와 **필터 그래프 EOF 플러시(`push_frame(nullptr)`)**를 모두 수행해 `loudnorm`·`atempo` 내부 버퍼 끝부분이 잘리지 않게 하는 방법

### 빌드 및 실행
```powershell
# Windows (MSVC) — --synthetic 옵션으로 별도 파일 없이 즉시 실행 가능
.\build.bat 09_audio_filter_convert
.\build\examples\09_audio_filter_convert\09_audio_filter_convert.exe --synthetic .\out_norm.wav --volume 0.8 --atempo 1.25 --loudnorm --json
.\build\examples\09_audio_filter_convert\09_audio_filter_convert.exe sample_test.mp4 .\out_speech.wav --loudnorm --16k-mono --json
```
```bash
# Linux / macOS
cmake --build build --target 09_audio_filter_convert
./build/examples/09_audio_filter_convert/09_audio_filter_convert --synthetic out_norm.wav --volume 0.8 --atempo 1.25 --loudnorm --json
./build/examples/09_audio_filter_convert/09_audio_filter_convert sample_test.mp4 out_speech.wav --loudnorm --16k-mono --json
```

### FFmpeg 핵심 코드 위치
1. CLI 및 합성 440Hz 스테레오 사인파 생성기: [`main.cpp`](./main.cpp)
2. 재사용형 RAII `AudioFilterPipeline` 헤더: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_audio_filter.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_audio_filter.hpp)
3. `libavfilter` 그래프 구성·EOF 플러시 구현: [`src/adapters/ffmpeg/src/ffmpeg_audio_filter.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_audio_filter.cpp)
4. RAII `FilterGraphPtr` / `FilterInOutPtr` 딜리터: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp)
5. 단위 테스트: [`tests/unit_tests.cpp`](../../tests/unit_tests.cpp)

### 자주 하는 실수
- **필터 그래프 EOF 플러시 누락**: `loudnorm`이나 `atempo`는 내부 지연 버퍼를 가지므로, 디코더가 끝난 뒤 반드시 `push_frame(nullptr)`로 끝까지 드레인해야 합니다.
- **구형 정수 비트마스크 `channel_layout` 사용**: FFmpeg 7/8+에서는 `av_channel_layout_describe()` 문자열(`5.1(side)`, `stereo`, `mono`)을 사용해야 합니다.
