# Example 07: `07_sdl3_seek_resync`

> Prev: [`06_sdl3_av_sync`](../06_sdl3_av_sync/README.md) · Next: [`08_sw_scale_colorspace`](../08_sw_scale_colorspace/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md)

Full interactive native C++20 media player combining **YUV420P GPU rendering**, **real-time Telemetry OSD (`Tab`/`I`)**, **Audio Master Clock A/V sync**, **Pause/Resume (`Space`)**, **single-frame stepping (`.`)**, and **zero-drop Seek & Resync (`Left`/`Right` ±5s)** with generation-serial queue flushing, rapid-seek accumulation, and paused seek preview.

---

## Part A — English

![5-step zero-drop seek and resynchronization flow diagram: clamp target and bump serial, backward keyframe seek, flush codecs and SwrContext, fast-forward with local audio deque, clear SDL_AudioStream and reset PlaybackClock](../../docs/assets/diagrams/seek-resync-sequence.svg)

### What You Will Learn
- Executing the complete 5-step seek & resync sequence without stale frames, audio pops, or post-seek video drops.
- Accumulating rapid `Left`/`Right` key presses cleanly, stepping forward exactly 1 frame at a time with `.` (auto-pausing and snapping the master clock), and rendering a 1-frame preview when seeking while paused.
- Resetting `SwrContext` (`swr_close` + `swr_init`) alongside `avcodec_flush_buffers()` and `SDL_ClearAudioStream()`.

### Build & Run
```powershell
# Windows
.\build.bat 07_sdl3_seek_resync
.\build\examples\07_sdl3_seek_resync\07_sdl3_seek_resync.exe "sample_test.mp4"
.\build\examples\07_sdl3_seek_resync\07_sdl3_seek_resync.exe "sample_test.mp4" --start 1 --seek-step 5 --verbose
```
```bash
# Headless Linux smoke test with deterministic programmatic seek verification
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/examples/07_sdl3_seek_resync/07_sdl3_seek_resync \
  sample_test.mp4 --auto-seek-after 5 --auto-seek-to 1.5 --max-frames 15 --fast
```

### Where to Read the FFmpeg Code
1. Composition root: [`main.cpp`](./main.cpp)
2. Generation-serial queue flush, rapid-seek & paused preview logic: [`playback_engine.hpp`](../../src/application/include/mff/application/playback_engine.hpp)
3. FFmpeg `av_seek_frame` + `avcodec_flush_buffers` + `SwrContext` reset + local `saved_audio` fast-forward: [`src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)

### Key Takeaways & Common Pitfalls
- **The 5-step Seek & Resync sequence**: (1) clamp target PTS and bump queue `serial` → (2) `av_seek_frame(..., AVSEEK_FLAG_BACKWARD)` → (3) `avcodec_flush_buffers()` + `SwrContext` reset → (4) fast-forward to target PTS (buffering post-target audio in a separate local deque so `read_next()` does not spin on it!) → (5) `SDL_ClearAudioStream()` + `PlaybackClock::reset(actual_pts)`.
- **Reset `SwrContext` on seek**: Forgetting to clear resampler FIFO samples leaks tiny bursts of pre-seek audio after every seek.

---

## Part B — 한국어

![5단계 제로 드롭 Seek 및 재동기화 흐름도: 목표 시점 클램프 및 큐 serial 증가, AVSEEK_FLAG_BACKWARD 키프레임 이동, 디코더 및 SwrContext 플러시, 로컬 오디오 덱 fast-forward, SDL_ClearAudioStream 및 PlaybackClock 리셋](../../docs/assets/diagrams/seek-resync-sequence.svg)

### 이 예제에서 배우는 것
- 잔상·오디오 튐·Seek 직후 프레임 드롭 없이 깔끔하게 동작하는 **5단계 Seek & 재동기화 시퀀스**.
- `←`/`→` 빠른 연타 시 목표 시점 누적 계산, `.` 키로 정확히 1프레임씩 전진하는 프레임 스텝(자동 일시정지 및 클럭 스냅), 그리고 `Space` 일시정지 중 Seek 시 새 시점 첫 프레임 즉시 프리뷰 렌더링.
- `avcodec_flush_buffers()` · `SDL_ClearAudioStream()`과 함께 `SwrContext`(`swr_close` + `swr_init`)까지 완전 리셋하는 실전 패턴.

### 빌드 및 실행 방법
```powershell
# Windows 빌드
.\build.bat 07_sdl3_seek_resync
.\build\examples\07_sdl3_seek_resync\07_sdl3_seek_resync.exe "sample_test.mp4" --start 1 --seek-step 5 --verbose
```
```bash
# 헤드리스 리눅스 자동 Seek & 재동기화 스모크 테스트
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/examples/07_sdl3_seek_resync/07_sdl3_seek_resync \
  sample_test.mp4 --auto-seek-after 5 --auto-seek-to 1.5 --max-frames 15 --fast
```

### 핵심 FFmpeg 구현 코드 바로가기
1. 진입점: [`main.cpp`](./main.cpp)
2. 세대(`serial`) 큐 플러시·연타 누적·일시정지 프리뷰: [`playback_engine.hpp`](../../src/application/include/mff/application/playback_engine.hpp)
3. FFmpeg `av_seek_frame` + `avcodec_flush_buffers` + `SwrContext` 리셋 + fast-forward: [`src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)

### 핵심 포인트 및 자주 겪는 실수
- **Seek & 재동기화 5단계**: ① 목표 PTS 클램프 및 큐 세대(`serial`) 증가 → ② `av_seek_frame(AVSEEK_FLAG_BACKWARD)` → ③ 디코더·`SwrContext` 플러시 → ④ 목표 PTS까지 fast-forward(목표 이후 오디오는 별도 로컬 덱에 보관해 헛돌기·드롭 방지) → ⑤ `SDL_ClearAudioStream()` + `PlaybackClock::reset(actual_pts)`.
- **`SwrContext` 리셋 누락 주의**: 리샘플러 내부 FIFO를 비우지 않으면 Seek 직후 이전 시점 오디오 조각이 섞여 나옵니다.
