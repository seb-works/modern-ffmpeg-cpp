# Synchronization, Drift & Empirical Benchmark Guide (`modern-ffmpeg-cpp`)

> **🇰🇷 한국어 상세 가이드는 영문 섹션 바로 아래(Part B)에 이어서 제공됩니다.**
> Related docs: [ARCHITECTURE.md](../ARCHITECTURE.md) · [FFMPEG-CONCEPTS.md](./FFMPEG-CONCEPTS.md) · [MEMORY-AND-CRASH-DEBUGGING.md](./MEMORY-AND-CRASH-DEBUGGING.md) · [10e_decode_seek_bench](../examples/10e_decode_seek_bench/README.md)

![Sync architecture and reproducible HW vs SW decode and Seek accuracy benchmark diagram](./assets/diagrams/sync-drift-bench.svg)

---

## Part A — English

### 1. Why Audio Is the Master Clock (and Why Drift Happens)
Human hearing notices a 15–20 ms audio glitch or sample drop immediately, while human vision tolerates ±30 ms of video frame timing jitter. Therefore `modern-ffmpeg-cpp` anchors playback to an **Audio Master Clock**:
1. The audio thread pushes resampled PCM into `SDL_AudioStream` (`IAudioOutput::enqueue`) and queries how much audio is still buffered (`queued_duration_sec()`).
2. The true audible clock position is `audio_clock_pts = max(0.0, chunk.exact_pts_sec() - queued_sec)` and updates `master_clock.set_sec(audio_clock_pts)`.
3. The video thread computes `drift_sec = video_frame.exact_pts_sec() - master_clock.now_sec()`:
   - **`drift_sec > +0.005s` (early)**: sleep in short `<= 10 ms` slices so UI events (`Space`, `.`, `←`/`→`, `Esc`) stay immediately responsive.
   - **`-0.10s <= drift_sec <= +0.005s` (in sync)**: present immediately.
   - **`drift_sec < -0.10s` (late)**: drop the frame to catch up (exempting the very first frame and the first frame right after a seek).

### 2. Integer Timestamps (`Rational` + `int64_t`) & VFR Accuracy
Accumulating `pts += 1.0 / 29.97` in floating point drifts over long recordings and fails on Variable Frame Rate (VFR) streams. Since `v0.4.0`:
- Every `VideoFrame` and `AudioBuffer` carries `mff::domain::Timestamp` (`int64_t pts`, `dts`, `duration`, `Rational time_base`) alongside `exact_pts_sec()` and overflow-safe `rescale_timestamp()` ([`timestamp.hpp`](../src/domain/include/mff/domain/timestamp.hpp)).
- Encoders (`10c_encode_mux`) rescale integer timestamps explicitly via `av_packet_rescale_ts(pkt, codec_tb, stream_tb)`, and `10d_timeline_inspect` validates DTS monotonicity, B-frames (`pts != dts`), and VFR frame-duration variance without decoding.

### 3. Multi-Instance Shared `IClock` Architecture (Road to `v1.1`–`v2.0`)
`PlaybackEngineOptions` accepts an injectable `std::shared_ptr<domain::IClock> external_clock` and `external_clock_is_follower`:
- **Single-instance mode** (`external_clock == nullptr`): the engine owns a local `PlaybackClock`.
- **Multi-instance synchronized mode** (foundation for `1 Engine → 1 SyncCoordinator + N StreamSession`): one coordinator/leader drives `shared_clock`, while N follower engines pass `external_clock = shared_clock` and `external_clock_is_follower = true` so they pace video frames to the exact same timeline without mutating the shared clock.

### 4. Zero-Drop Seek & Single-Frame Stepping (`.`)
A seek triggers a strict 5-step sequence ([`playback_engine.hpp`](../src/application/include/mff/application/playback_engine.hpp), [`ffmpeg_playback_source.cpp`](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)):
1. Clamp target PTS and bump queue generation `serial` (instantly invalidating stale pre-seek items in bounded queues).
2. `av_seek_frame(..., AVSEEK_FLAG_BACKWARD)` to the preceding keyframe.
3. Flush both `avcodec_flush_buffers()` and `SwrContext` (`swr_close` + `swr_init`).
4. Fast-forward video to `target_sec` while buffering post-target audio in a separate local `std::deque` (preventing the classic seek-drain spin bug that drops 10+ frames right after seek).
5. Clear `SDL_AudioStream` and reset `master_clock` to the exact reached PTS.
6. Pressing `.` (`PlayerEvent::StepForward`) enters pause, advances exactly 1 video frame, snaps `master_clock` to `frame.exact_pts_sec()`, and refreshes OSD telemetry.

### 5. Empirical Measurements & Reproducing Benchmarks

| Environment / Workload | Backend | Measured Result | Source / How to Reproduce |
|---|---|---|---|
| **Windows 1080p30 real MP4 (`06_sdl3_av_sync`, 60f)** | `HW (d3d11va)` | **0 drops**, A/V Drift **`+3.98 ms`** | `06_sdl3_av_sync sample_1080p.mp4 --max-frames 60` |
| **Windows 4K30 real MP4 (`06_sdl3_av_sync`, 90f)** | `HW (d3d11va)` | **0 drops**, A/V Drift **`+1.18 ms`** | `06_sdl3_av_sync sample_4k.mp4 --hw auto --max-frames 90` |
| **Windows 4K30 real MP4 (`06_sdl3_av_sync`, 90f)** | `SW (cpu)` | **0 drops**, A/V Drift **`-0.21 ms`** | `06_sdl3_av_sync sample_4k.mp4 --hw none --max-frames 90` |
| **Synthetic 3s 30fps GOP=15 (`10e_decode_seek_bench`)** | `SW (cpu)` | Seek accuracy **`<= 1 frame (<= 33.3 ms)`**, mean seek latency **`< 5 ms`** | `10e_decode_seek_bench --synthetic --json` |

---

## Part B — 한국어

### 1. 왜 오디오가 마스터 클럭인가? (그리고 드리프트가 생기는 이유)
사람의 귀는 15~20 ms 수준의 오디오 끊김·샘플 누락도 즉시 알아채지만, 눈은 ±30 ms 내외의 비디오 지터를 거의 인지하지 못합니다. 그래서 `modern-ffmpeg-cpp`는 **오디오 마스터 클럭(Audio Master Clock)**을 기준으로 삼습니다:
1. 오디오 스레드가 리샘플된 PCM을 `SDL_AudioStream`에 넣고, 현재 버퍼에 남은 지연 시간(`queued_duration_sec()`)을 뺀 `audio_clock_pts = max(0.0, chunk.exact_pts_sec() - queued_sec)`로 `master_clock`을 갱신합니다.
2. 비디오 스레드는 `drift_sec = frame.exact_pts_sec() - master_clock.now_sec()`를 계산합니다:
   - **`drift_sec > +5 ms` (빠름)**: UI 반응성(`Space`, `.`, `←`/`→`)을 유지하기 위해 최대 `10 ms` 단위로 짧게 대기합니다.
   - **`-100 ms <= drift_sec <= +5 ms` (정상)**: 즉시 렌더링합니다.
   - **`drift_sec < -100 ms` (지연)**: 싱크 회복을 위해 늦은 프레임을 드롭합니다(첫 프레임 및 Seek 직후 첫 프레임은 면제).

### 2. 정수 타임스탬프 (`Rational` + `int64_t`)와 VFR 정확도
부동소수점으로 `pts += 1.0 / 29.97`을 누적하면 장시간 재생·VFR(가변 프레임률)·B-프레임 스트림에서 미세한 오차가 쌓입니다. `v0.4.0`부터 모든 `VideoFrame`과 `AudioBuffer`는 `mff::domain::Timestamp`(`int64_t pts`, `dts`, `duration`, `Rational time_base`)와 오버플로 안전 `rescale_timestamp()`를 보유합니다([`timestamp.hpp`](../src/domain/include/mff/domain/timestamp.hpp)).

### 3. 다중 인스턴스 공유 `IClock` 아키텍처 (`v1.1`~`v2.0` 기반)
`PlaybackEngineOptions`는 외부 클럭 주입(`external_clock`, `external_clock_is_follower`)을 지원합니다.
- 단일 재생 시에는 엔진 내부 `PlaybackClock`을 사용하고,
- 다중 화면·병렬 동기화 재생(`1 Engine → 1 SyncCoordinator + N StreamSession`)에서는 코디네이터가 공유 `IClock`을 제어하고 팔로워 엔진들이 `external_clock_is_follower = true`로 동일 타임라인을 추종합니다.

### 4. 제로 드롭 Seek & 단일 프레임 스텝 (`.`)
Seek는 ① 목표 PTS 클램프 + 큐 `serial` 증가 → ② `av_seek_frame(AVSEEK_FLAG_BACKWARD)` → ③ `avcodec_flush_buffers()` + `SwrContext` 리셋 → ④ 로컬 `saved_audio` 덱을 분리 유지하며 목표 PTS까지 fast-forward → ⑤ `SDL_AudioStream` 비우기 + `master_clock` 리셋 5단계로 수행됩니다. `.` 키(`PlayerEvent::StepForward`)는 자동 일시정지 후 정확히 1프레임씩 전진하며 `master_clock`을 해당 프레임 PTS에 스냅합니다.

### 5. 실측 벤치마크 및 재현 방법
위 영문 표의 Windows 1080p/4K 실측치(드롭 0, A/V Drift `-0.21 ~ +3.98 ms`)와 동일하게, 어떤 머신에서도 아래 1줄로 HW vs SW 디코드 처리량과 Seek 오차·지연시간(`mean_abs_error_ms`, `p95_latency_ms`)을 JSON으로 바로 실측할 수 있습니다:
```bash
./build/examples/10e_decode_seek_bench/10e_decode_seek_bench --synthetic --json
./build/examples/10e_decode_seek_bench/10e_decode_seek_bench path/to/video.mp4 --frames 120 --json
```
