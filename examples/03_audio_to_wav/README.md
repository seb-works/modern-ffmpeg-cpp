# Example 03: `03_audio_to_wav`

> Prev: [`02c_custom_avio`](../02c_custom_avio/README.md) · Next: [`04_sdl3_video_render`](../04_sdl3_video_render/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md)

Extract and resample audio from any media file into a clean **RIFF/WAVE (PCM S16LE)** file using modern `libswresample` (`swr_alloc_set_opts2` + `AVChannelLayout`) and a pure C++20 `WavFileSink`.

---

## Part A — English

![FFmpeg 7/8+ media pipeline diagram highlighting the libswresample audio resampling and WavFileSink output path used by 03_audio_to_wav](../../docs/assets/diagrams/media-pipeline.svg)

### What You Will Learn
- Resampling arbitrary sample rates & channel layouts (including 5.1 surround → 48 kHz Stereo or 16 kHz Mono for speech AI) via `swr_alloc_set_opts2()` and `AVChannelLayout`.
- Draining **both** the audio decoder and `SwrContext` (`swr_convert(..., nullptr, 0)`) at EOF.
- Writing a valid 44-byte RIFF/WAVE header in pure C++ (`WavFileSink`) with zero FFmpeg headers.

### Build & Run
```powershell
# Windows (MSVC)
.\build.bat 03_audio_to_wav
.\build\examples\03_audio_to_wav\03_audio_to_wav.exe "sample_test.mp4" .\out_stereo.wav
.\build\examples\03_audio_to_wav\03_audio_to_wav.exe "sample_test.mp4" .\out_16k.wav --16k-mono --start 1 --max-sec 3 --json
```
```bash
# Linux / macOS
cmake --build build --target 03_audio_to_wav
./build/examples/03_audio_to_wav/03_audio_to_wav sample_test.mp4 ./out_16k.wav --16k-mono --json
```

### Where to Read the FFmpeg Code
1. Composition root: [`main.cpp`](./main.cpp)
2. Use case: [`extract_audio.hpp`](../../src/application/include/mff/application/extract_audio.hpp)
3. Actual FFmpeg `libswresample` decoding & pure C++ WAV writer: [`src/adapters/ffmpeg/src/ffmpeg_audio_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_audio_decoder.cpp) · [`src/adapters/file/src/wav_file_sink.cpp`](../../src/adapters/file/src/wav_file_sink.cpp)

### Key Takeaways & Common Pitfalls
- **Always call `av_channel_layout_uninit()`**: Wrap `AVChannelLayout` in a small RAII guard so custom channel layouts never leak.
- **Drain the resampler at EOF**: Calling `swr_convert(swr, out, max_out, nullptr, 0)` flushes delayed filter samples left inside `SwrContext`.
- **FFmpeg 6 vs. 7/8 `swr_convert` const-ness**: `ffmpeg_audio_decoder.cpp` uses `#if LIBSWRESAMPLE_VERSION_MAJOR >= 5` to compile cleanly on both Ubuntu 24.04 (FFmpeg 6.1) and Windows/Debian Trixie (FFmpeg 7/8+).

---

## Part B — 한국어

![03_audio_to_wav의 libswresample 오디오 리샘플링 및 WavFileSink 출력 경로를 보여주는 FFmpeg 7/8+ 미디어 파이프라인 다이어그램](../../docs/assets/diagrams/media-pipeline.svg)

### 이 예제에서 배우는 것
- 최신 `swr_alloc_set_opts2()` + `AVChannelLayout`으로 임의의 샘플레이트·채널(5.1 → 48kHz 스테레오 / 음성 AI용 16kHz 모노)을 안전하게 리샘플링하는 방법.
- EOF 시 오디오 디코더와 `SwrContext`(`swr_convert(..., nullptr, 0)`)를 **모두 드레인**하는 정석 패턴.
- FFmpeg 헤더 없이 순수 C++20 `WavFileSink`로 44바이트 RIFF/WAVE 헤더 크기를 백패치하는 방법.

### 빌드 및 실행 방법
```powershell
# Windows (MSVC)
.\build.bat 03_audio_to_wav
.\build\examples\03_audio_to_wav\03_audio_to_wav.exe "sample_test.mp4" .\out_16k.wav --16k-mono --start 1 --max-sec 3 --json
```
```bash
# Linux / macOS
cmake --build build --target 03_audio_to_wav
./build/examples/03_audio_to_wav/03_audio_to_wav sample_test.mp4 ./out_16k.wav --16k-mono --json
```

### 핵심 FFmpeg 구현 코드 바로가기
1. 진입점: [`main.cpp`](./main.cpp)
2. 유즈케이스: [`extract_audio.hpp`](../../src/application/include/mff/application/extract_audio.hpp)
3. 실제 FFmpeg `libswresample` 구현 및 순수 C++ WAV 작성기: [`src/adapters/ffmpeg/src/ffmpeg_audio_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_audio_decoder.cpp) · [`src/adapters/file/src/wav_file_sink.cpp`](../../src/adapters/file/src/wav_file_sink.cpp)

### 핵심 포인트 및 자주 겪는 실수
- **`AVChannelLayout` RAII 해제**: `av_channel_layout_uninit()`을 소멸자 가드로 감싸 누수를 방지합니다.
- **리샘플러 드레인 필수**: EOF 시 `swr_convert(..., nullptr, 0)`를 호출해야 필터 버퍼에 남은 끝부분 오디오가 잘리지 않습니다.
- **FFmpeg 6 vs 7/8 호환**: `LIBSWRESAMPLE_VERSION_MAJOR >= 5` 가드로 FFmpeg 6.1(Ubuntu 24.04)과 FFmpeg 7/8+ 모두 경고 0건으로 빌드됩니다.
