# Example 10e: `10e_decode_seek_bench`

> Prev: [`10d_timeline_inspect`](../10d_timeline_inspect/README.md) · Next: [`mff-mcp-server`](../mcp_server/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md) · Architecture Guide: [SYNC-AND-DRIFT-GUIDE.md](../../docs/SYNC-AND-DRIFT-GUIDE.md)

Reproducible **HW vs SW video decode throughput** and **Seek accuracy & latency benchmark** CLI (`--json`, `schema_version: "1.0"`), supporting both real media files and a built-in `--synthetic` 3-second GOP=15 test clip.

---

## Part A — English

![Sync architecture and reproducible HW vs SW decode and Seek accuracy benchmark diagram](../../docs/assets/diagrams/sync-drift-bench.svg)

### What You Will Learn
- Measuring **SW vs HW decode throughput** (`fps`, `ms_per_frame`, `hw_vs_sw_speedup`) on the exact same input while capturing transparent `hw_attempts` fallback diagnostics.
- Measuring **frame-accurate Seek error (`error_ms`, `mean_abs_error_ms`, `max_abs_error_ms`)** and **Seek latency (`mean_latency_ms`, `p95_latency_ms`)** across multiple non-keyframe timestamps using `FfmpegPlaybackSource::seek()`.
- Why 4K GPU decoding + CPU readback (`av_hwframe_transfer_data`) can measure slower than multicore CPU decoding — and how to verify your real hardware numbers instead of guessing.

### Build & Run
```powershell
# Windows (MSVC) — works with zero external media files via --synthetic!
.\build.bat 10e_decode_seek_bench
.\build\examples\10e_decode_seek_bench\10e_decode_seek_bench.exe --synthetic --json
.\build\examples\10e_decode_seek_bench\10e_decode_seek_bench.exe sample_test.mp4 --frames 120 --seek-points 0.5,1.25,2.7,0.9 --json
```
```bash
# Linux / macOS
cmake --build build --target 10e_decode_seek_bench
./build/examples/10e_decode_seek_bench/10e_decode_seek_bench --synthetic --json
./build/examples/10e_decode_seek_bench/10e_decode_seek_bench sample_test.mp4 --frames 120 --seek-points 0.5,1.25,2.7,0.9 --json
```

### Where to Read the FFmpeg Code
1. Benchmark CLI: [`main.cpp`](./main.cpp)
2. Reusable `FfmpegBenchmarkRunner` header & implementation: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_benchmark.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_benchmark.hpp) · [`src/adapters/ffmpeg/src/ffmpeg_benchmark.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_benchmark.cpp)
3. Underlying decode & seek adapters: [`src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)
4. Full synchronization, drift & empirical benchmark guide: [`docs/SYNC-AND-DRIFT-GUIDE.md`](../../docs/SYNC-AND-DRIFT-GUIDE.md)

### Common Pitfalls
- **Benchmarking only keyframe timestamps**: Seeking to `0.0s` or exact keyframe timestamps hides fast-forward decode cost; always test mid-GOP timestamps (such as `0.42*dur`, `0.71*dur`).
- **Confusing GPU decode + PCIe readback with zero-copy GPU rendering**: `02b_hw_decode` / `10e_decode_seek_bench` transfer frames to CPU RAM (`av_hwframe_transfer_data`), so 4K benchmarks include PCIe bandwidth; zero-copy GPU rendering arrives in `v0.5.x`.

---

## Part B — 한국어

![오디오 마스터 클럭 동기화 아키텍처와 HW vs SW 디코딩 및 Seek 정확도·지연시간 벤치마크 구조 다이어그램](../../docs/assets/diagrams/sync-drift-bench.svg)

### 이 예제에서 배우는 것
- 동일 입력에서 **SW vs HW 디코딩 처리량(`fps`, `ms_per_frame`, `hw_vs_sw_speedup`)**과 폴백 진단(`hw_attempts`)을 재현 가능하게 실측하는 방법.
- 여러 비키프레임 시점에 대해 `FfmpegPlaybackSource::seek()`의 **목표 대비 실제 PTS 오차(`mean_abs_error_ms`, `max_abs_error_ms`)**와 **Seek 지연시간(`mean_latency_ms`, `p95_latency_ms`)**을 정량 측정하는 방법.
- 왜 4K GPU 디코딩 + CPU 리드백(`av_hwframe_transfer_data`)이 멀티코어 CPU보다 느리게 측정될 수 있는지 실측 숫자로 확인하는 방법.

### 빌드 및 실행
```powershell
# Windows (MSVC) — --synthetic으로 외부 파일 없이 3초 GOP=15 클립을 즉시 벤치마크!
.\build.bat 10e_decode_seek_bench
.\build\examples\10e_decode_seek_bench\10e_decode_seek_bench.exe --synthetic --json
.\build\examples\10e_decode_seek_bench\10e_decode_seek_bench.exe sample_test.mp4 --frames 120 --seek-points 0.5,1.25,2.7,0.9 --json
```
```bash
# Linux / macOS
cmake --build build --target 10e_decode_seek_bench
./build/examples/10e_decode_seek_bench/10e_decode_seek_bench --synthetic --json
./build/examples/10e_decode_seek_bench/10e_decode_seek_bench sample_test.mp4 --frames 120 --seek-points 0.5,1.25,2.7,0.9 --json
```

### FFmpeg 핵심 코드 위치
1. 벤치마크 CLI: [`main.cpp`](./main.cpp)
2. 재사용형 `FfmpegBenchmarkRunner` 헤더·구현: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_benchmark.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_benchmark.hpp) · [`src/adapters/ffmpeg/src/ffmpeg_benchmark.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_benchmark.cpp)
3. 내부 디코드·Seek 어댑터: [`src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)
4. 동기화·드리프트 아키텍처 & 실측 가이드: [`docs/SYNC-AND-DRIFT-GUIDE.md`](../../docs/SYNC-AND-DRIFT-GUIDE.md)

### 자주 하는 실수
- **키프레임 시점만 벤치마크**: `0.0s` 같은 키프레임 위치만 테스트하면 GOP 중간 fast-forward 디코딩 지연이 드러나지 않습니다. 반드시 비키프레임 중간 시점을 포함하세요.
- **PCIe 리드백 비용 혼동**: GPU 디코딩 후 CPU 메모리로 복사(`av_hwframe_transfer_data`)하는 경로는 PCIe 대역폭이 포함되므로, 순수 GPU 제로카피 성능은 `v0.5.x` 셰이더 파이프라인에서 분리 측정해야 합니다.
