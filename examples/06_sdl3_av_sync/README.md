# Example 06: `06_sdl3_av_sync`

> Prev: [`05_sdl3_audio_output`](../05_sdl3_audio_output/README.md) · Next: [`07_sdl3_seek_resync`](../07_sdl3_seek_resync/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md)

Multithreaded **Audio Master Clock A/V synchronization** player (`PlaybackEngine` + `FfmpegPlaybackSource` + `Sdl3VideoSink` + `Sdl3AudioSink`) with bounded queues, late-frame dropping, and live A/V drift (`ms`) displayed in the `Tab`/`I` OSD overlay.

---

## Part A — English

![3-thread SDL3 A/V synchronization architecture diagram: Producer thread owning FFmpeg, BoundedSerialQueue for video and audio, Audio Consumer updating PlaybackClock, and Main Thread pacing video frames](../../docs/assets/diagrams/sdl3-av-sync-pipeline.svg)

### What You Will Learn
- Structuring a 3-thread playback pipeline: Producer (sole FFmpeg owner) → bounded video/audio queues → Audio Consumer + Main Video Render loop.
- Driving an **Audio Master Clock** (`buf.pts_sec - audio_output->queued_duration_sec()`) and pacing video frames (wait when early > 5 ms, drop when late > 100 ms).
- Monitoring real-time A/V drift (`ms`) and dropped frames in the OSD, plus `--hw-device` / `--verbose` diagnostics.

### Build & Run
```powershell
# Windows
.\build.bat 06_sdl3_av_sync
.\build\examples\06_sdl3_av_sync\06_sdl3_av_sync.exe "sample_test.mp4"
```
```bash
# Headless Linux smoke test (dummy video & audio drivers)
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/examples/06_sdl3_av_sync/06_sdl3_av_sync sample_test.mp4 --max-frames 20 --fast
```

### Where to Read the FFmpeg Code
1. Composition root: [`main.cpp`](./main.cpp)
2. Pure C++20 multithreaded sync engine & clock: [`playback_engine.hpp`](../../src/application/include/mff/application/playback_engine.hpp) · [`clock.hpp`](../../src/domain/include/mff/domain/clock.hpp)
3. FFmpeg demux/decode producer: [`src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)
4. SDL3 video & audio sinks: [`src/adapters/sdl3/src/sdl3_video_sink.cpp`](../../src/adapters/sdl3/src/sdl3_video_sink.cpp) · [`src/adapters/sdl3/src/sdl3_audio_sink.cpp`](../../src/adapters/sdl3/src/sdl3_audio_sink.cpp)

### Key Takeaways & Common Pitfalls
- **Single-thread FFmpeg ownership**: Never call `av_read_frame()` / `avcodec_*` concurrently from two threads on the same context; isolate FFmpeg inside the producer thread and pass pure C++ `VideoFrame`/`AudioBuffer` objects through bounded queues.
- **Keep OS window events on the main thread**: SDL3 rendering and `SDL_PollEvent()` run on the main thread for Windows/macOS/Linux compatibility.

---

## Part B — 한국어

![3-스레드 SDL3 A/V 동기화 아키텍처 다이어그램: FFmpeg 단독 소유 Producer, 비디오·오디오 BoundedSerialQueue, PlaybackClock을 갱신하는 Audio 스레드, 프레임 페이싱을 수행하는 Main 비디오 렌더 루프](../../docs/assets/diagrams/sdl3-av-sync-pipeline.svg)

### 이 예제에서 배우는 것
- 3-스레드 재생 파이프라인 구조: Producer(FFmpeg 단독 소유) → Bounded Video/Audio Queue → Audio Consumer + Main Video Render 루프.
- **오디오 마스터 클럭**(`buf.pts_sec - audio_output->queued_duration_sec()`) 갱신과 비디오 페이싱(>5ms 빠르면 대기, >100ms 늦으면 드롭).
- `Tab`/`I` OSD에서 `PTS`, `Clock`, `Drift (ms)`, `Dropped` 실시간 모니터링 및 `--hw-device` / `--verbose` 진단.

### 빌드 및 실행 방법
```powershell
# Windows 빌드
.\build.bat 06_sdl3_av_sync
.\build\examples\06_sdl3_av_sync\06_sdl3_av_sync.exe "sample_test.mp4"
```
```bash
# 헤드리스 리눅스 스모크 테스트
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/examples/06_sdl3_av_sync/06_sdl3_av_sync sample_test.mp4 --max-frames 20 --fast
```

### 핵심 FFmpeg 구현 코드 바로가기
1. 진입점: [`main.cpp`](./main.cpp)
2. 순수 C++20 멀티스레드 동기화 엔진 및 클럭: [`playback_engine.hpp`](../../src/application/include/mff/application/playback_engine.hpp) · [`clock.hpp`](../../src/domain/include/mff/domain/clock.hpp)
3. FFmpeg 디먹스·디코딩 공급자: [`src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)
4. SDL3 비디오·오디오 어댑터: [`src/adapters/sdl3/src/sdl3_video_sink.cpp`](../../src/adapters/sdl3/src/sdl3_video_sink.cpp) · [`src/adapters/sdl3/src/sdl3_audio_sink.cpp`](../../src/adapters/sdl3/src/sdl3_audio_sink.cpp)

### 핵심 포인트 및 자주 겪는 실수
- **FFmpeg 단일 스레드 소유권**: 같은 `AVFormatContext`를 여러 스레드에서 동시 호출하지 않고, Producer 스레드 하나가 디코딩한 뒤 순수 C++ 프레임/오디오 청크를 큐로 전달합니다.
- **메인 스레드 렌더링**: OS 창 이벤트 호환성을 위해 SDL3 이벤트 폴링과 렌더링은 항상 메인 스레드에서 수행합니다.
