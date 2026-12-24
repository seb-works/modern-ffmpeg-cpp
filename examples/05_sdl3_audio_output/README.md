# Example 05: `05_sdl3_audio_output`

> Prev: [`04_sdl3_video_render`](../04_sdl3_video_render/README.md) · Next: [`06_sdl3_av_sync`](../06_sdl3_av_sync/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md)

Real-time PCM audio playback via **SDL3 `SDL_AudioStream`** (`Sdl3AudioSink`) backed by FFmpeg `SwrContext` (`swr_alloc_set_opts2` + modern `AVChannelLayout`) resampling to 48 kHz Stereo S16LE.

---

## Part A — English

![SDL3 player pipeline diagram highlighting the Audio Thread pushing 48kHz S16LE PCM into SDL_AudioStream and reporting queued_duration_sec for the Audio Master Clock](../../docs/assets/diagrams/sdl3-av-sync-pipeline.svg)

### What You Will Learn
- Pushing decoded PCM chunks into SDL3's thread-safe `SDL_AudioStream` (`SDL_OpenAudioDeviceStream`, `SDL_PutAudioStreamData`, `SDL_GetAudioStreamQueued`).
- Measuring speaker queue latency (`queued_duration_sec()`) as the foundation for Audio Master Clock A/V synchronization in Example `06`.
- Starting audio playback from an arbitrary offset (`--start`) with duration cap (`--max-sec`).

### Build & Run
```powershell
# Windows
.\build.bat 05_sdl3_audio_output
.\build\examples\05_sdl3_audio_output\05_sdl3_audio_output.exe "sample_test.mp4"
.\build\examples\05_sdl3_audio_output\05_sdl3_audio_output.exe "sample_test.mp4" --start 1 --max-sec 3
```
```bash
# Headless Linux smoke test (dummy audio driver)
SDL_AUDIODRIVER=dummy ./build/examples/05_sdl3_audio_output/05_sdl3_audio_output sample_test.mp4 --max-sec 1.0 --fast
```

### Where to Read the FFmpeg Code
1. Composition root: [`main.cpp`](./main.cpp)
2. FFmpeg audio decode + `SwrContext` resampler: [`src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)
3. SDL3 `SDL_AudioStream` output sink (0 FFmpeg headers): [`src/adapters/sdl3/src/sdl3_audio_sink.cpp`](../../src/adapters/sdl3/src/sdl3_audio_sink.cpp)

### Key Takeaways & Common Pitfalls
- **Push model replaces SDL2 callbacks**: `SDL_AudioStream` eliminates lock-heavy audio callbacks and simplifies pausing (`SDL_PauseAudioStreamDevice`) and flushing (`SDL_ClearAudioStream`).
- **Queued latency matters for A/V sync**: `SDL_GetAudioStreamQueued()` tells you how many seconds of audio are still buffered before hitting the speakers.

---

## Part B — 한국어

![오디오 스레드가 48kHz S16LE PCM을 SDL_AudioStream으로 푸시하고 queued_duration_sec을 계산하는 SDL3 오디오 출력 파이프라인 다이어그램](../../docs/assets/diagrams/sdl3-av-sync-pipeline.svg)

### 이 예제에서 배우는 것
- 스레드 안전한 SDL3 `SDL_AudioStream` 푸시 모델(`SDL_OpenAudioDeviceStream`, `SDL_PutAudioStreamData`, `SDL_GetAudioStreamQueued`) 사용법.
- 스피커 버퍼에 남은 지연 시간(`queued_duration_sec()`)을 계산해 `06_sdl3_av_sync`의 오디오 마스터 클럭 기준점으로 활용하는 방법.
- 시작 시점(`--start`) 및 재생 길이 제한(`--max-sec`) 오디오 재생.

### 빌드 및 실행 방법
```powershell
# Windows 빌드
.\build.bat 05_sdl3_audio_output
.\build\examples\05_sdl3_audio_output\05_sdl3_audio_output.exe "sample_test.mp4" --start 1 --max-sec 3
```
```bash
# 헤드리스 리눅스 스모크 테스트
SDL_AUDIODRIVER=dummy ./build/examples/05_sdl3_audio_output/05_sdl3_audio_output sample_test.mp4 --max-sec 1.0 --fast
```

### 핵심 FFmpeg 구현 코드 바로가기
1. 진입점: [`main.cpp`](./main.cpp)
2. FFmpeg 오디오 디코딩 및 `SwrContext` 리샘플링: [`src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)
3. SDL3 `SDL_AudioStream` 출력 어댑터 (FFmpeg 헤더 0개): [`src/adapters/sdl3/src/sdl3_audio_sink.cpp`](../../src/adapters/sdl3/src/sdl3_audio_sink.cpp)

### 핵심 포인트 및 자주 겪는 실수
- **SDL3 푸시 모델의 장점**: 구형 SDL2 콜백 없이 일시정지(`SDL_PauseAudioStreamDevice`)와 Seek 시 버퍼 비우기(`SDL_ClearAudioStream`)가 간결해집니다.
- **오디오 지연 보정**: `queued_duration_sec()`를 빼주지 않으면 비디오가 오디오 버퍼 크기만큼 앞서 나가는 싱크 오차가 생깁니다.
