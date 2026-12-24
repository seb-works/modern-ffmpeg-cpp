# Example 02b: `02b_hw_decode`

> Prev: [`02a_video_decode_png`](../02a_video_decode_png/README.md) · Next: [`02c_custom_avio`](../02c_custom_avio/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md) · Deep Dive: [HW-DECODE-GUIDE.md](../../docs/HW-DECODE-GUIDE.md)

Hardware-accelerated video decoding (`D3D11VA` / `CUDA` on Windows, `VideoToolbox` on macOS, `VAAPI` / `CUDA` on Linux) with automatic **Software (CPU) fallback**, structured **`hw_attempts` failure diagnostics**, explicit **`--hw-device`**, **`--verbose`/`--ffmpeg-log`** control, benchmark mode, and `--json` output.

---

## Part A — English

![Cross-platform FFmpeg 7/8+ hardware video decode 5-step flow across D3D11VA, CUDA, VAAPI, and VideoToolbox with hw_attempts failure diagnostics and automatic SW fallback](../../docs/assets/diagrams/hw-decode-flow.svg)

### What You Will Learn
- Cross-platform HW initialization (`avcodec_get_hw_config` → `av_hwdevice_ctx_create` → `get_format` callback → `av_hwframe_transfer_data`).
- Diagnosing *why* a GPU backend fell back to `SW (cpu)` using `DecodeStats::hw_attempts`, `--hw-device`, and `--verbose`/`--ffmpeg-log`.
- Benchmarking HW decode + CPU readback vs. pure SW CPU decode (`--benchmark`).

### Build & Run
```powershell
# Windows (MSVC)
.\build.bat 02b_hw_decode
.\build\examples\02b_hw_decode\02b_hw_decode.exe "sample_test.mp4" --mode auto --verbose
.\build\examples\02b_hw_decode\02b_hw_decode.exe "sample_test.mp4" --benchmark --frames 30
.\build\examples\02b_hw_decode\02b_hw_decode.exe "sample_test.mp4" --mode d3d11va --save-png .\out_hw_png --json
```
```bash
# Linux / macOS (explicit VAAPI device + verbose driver diagnostics)
cmake --build build --target 02b_hw_decode
./build/examples/02b_hw_decode/02b_hw_decode sample_test.mp4 --mode vaapi --hw-device /dev/dri/renderD128 --verbose
./build/examples/02b_hw_decode/02b_hw_decode sample_test.mp4 --mode auto --json
```

### Where to Read the FFmpeg Code
1. Composition root & diagnostics formatting: [`main.cpp`](./main.cpp)
2. FFmpeg HW negotiation, `hw_attempts` recording & transfer: [`src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp)
3. FFmpeg `av_log` control wrapper: [`src/adapters/ffmpeg/src/ffmpeg_logging.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_logging.cpp)

### Key Takeaways & Common Pitfalls
- **Copy metadata after `av_hwframe_transfer_data()`**: FFmpeg does **not** copy `pts`, `best_effort_timestamp`, or `flags` (`AV_FRAME_FLAG_KEY`) from the GPU frame to the CPU frame — you must copy them manually.
- **No silent fallback**: Every failed HW candidate records `{backend, stage, error_code, reason}` in `hw_attempts`. See [HW-DECODE-GUIDE.md](../../docs/HW-DECODE-GUIDE.md) for OS-specific fixes.
- **4K PCIe readback lesson**: GPU decode + per-frame `av_hwframe_transfer_data()` + CPU `sws_scale` can benchmark slower than multicore SW decode; zero-copy GPU rendering arrives in `v0.5.x`.

---

## Part B — 한국어

![D3D11VA, CUDA, VAAPI, VideoToolbox 백엔드별 5단계 하드웨어 디코딩 초기화와 hw_attempts 실패 진단 및 SW 자동 폴백 흐름도](../../docs/assets/diagrams/hw-decode-flow.svg)

### 이 예제에서 배우는 것
- 크로스플랫폼 HW 초기화(`avcodec_get_hw_config` → `av_hwdevice_ctx_create` → `get_format` 콜백 → `av_hwframe_transfer_data`).
- `DecodeStats::hw_attempts`, `--hw-device`, `--verbose`/`--ffmpeg-log`를 사용해 **GPU 폴백 원인을 정확히 진단**하는 방법.
- HW vs SW 순수 디코딩 처리량 비교 벤치마크(`--benchmark`).

### 빌드 및 실행 방법
```powershell
# Windows (MSVC)
.\build.bat 02b_hw_decode
.\build\examples\02b_hw_decode\02b_hw_decode.exe "sample_test.mp4" --mode auto --verbose
.\build\examples\02b_hw_decode\02b_hw_decode.exe "sample_test.mp4" --benchmark --frames 30 --json
```
```bash
# Linux / macOS (VAAPI 장치 지정 + 상세 진단 로그)
cmake --build build --target 02b_hw_decode
./build/examples/02b_hw_decode/02b_hw_decode sample_test.mp4 --mode vaapi --hw-device /dev/dri/renderD128 --verbose
```

### 핵심 FFmpeg 구현 코드 바로가기
1. 진입점 및 진단 출력: [`main.cpp`](./main.cpp)
2. 실제 FFmpeg HW 협상·`hw_attempts` 기록·전송 구현: [`src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp)
3. FFmpeg `av_log` 제어 래퍼: [`src/adapters/ffmpeg/src/ffmpeg_logging.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_logging.cpp)

### 핵심 포인트 및 자주 겪는 실수
- **`av_hwframe_transfer_data()` 메타데이터 수동 복사**: GPU→CPU 전송 시 `pts`, `best_effort_timestamp`, `flags`가 복사되지 않으므로 반드시 명시적으로 복사해야 합니다.
- **침묵 폴백 제거**: 실패한 모든 HW 후보는 `{backend, stage, error_code, reason}`으로 기록됩니다. 백엔드별 처방은 [HW-DECODE-GUIDE.md](../../docs/HW-DECODE-GUIDE.md)를 참고하세요.
- **4K PCIe 복사 병목 교훈**: 매 프레임 CPU RAM으로 복사해 `sws_scale`을 돌리면 멀티코어 CPU보다 느릴 수 있으며, 제로카피 GPU 경로는 `v0.5.x`에서 구현됩니다.
