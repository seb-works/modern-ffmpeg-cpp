# Example 02b: `02b_hw_decode`

Hardware-accelerated video decoding (`D3D11VA` / `CUDA` on Windows, `VideoToolbox` on macOS, `VAAPI` on Linux) with automatic **Software (CPU) fallback**, GPU-to-CPU transfer (`av_hwframe_transfer_data`), benchmark mode, and `--json` output.

---

## Build & Run (English)

```powershell
# Build
.\build.bat 02b_hw_decode

# Auto-detect GPU decoder (fallback to SW if unavailable) on 5 keyframes
.\build\examples\02b_hw_decode\02b_hw_decode.exe "path\to\video.mp4"

# Benchmark HW vs SW on 30 sequential frames (great on 1080p / 4K!)
.\build\examples\02b_hw_decode\02b_hw_decode.exe "path\to\4k_video.mp4" --benchmark --frames 30

# Force specific backend & save decoded keyframes as PNG
.\build\examples\02b_hw_decode\02b_hw_decode.exe "path\to\video.mp4" --mode d3d11va --save-png .\out_hw_png

# Machine-readable JSON output for AI agents / scripts
.\build\examples\02b_hw_decode\02b_hw_decode.exe "path\to\video.mp4" --benchmark --json
```

---

## 빌드 및 실행 방법 (한국어)

```powershell
# 빌드
.\build.bat 02b_hw_decode

# 자동 GPU 감지 + 미지원 시 SW 자동 폴백 (기본 키프레임 5장)
.\build\examples\02b_hw_decode\02b_hw_decode.exe "C:\경로\영상.mp4"

# 1080p / 4K 영상에서 HW vs SW 순수 디코딩 속도 비교 (30프레임)
.\build\examples\02b_hw_decode\02b_hw_decode.exe "C:\경로\4k_영상.mp4" --benchmark --frames 30

# 특정 백엔드 지정 + PNG 저장
.\build\examples\02b_hw_decode\02b_hw_decode.exe "C:\경로\영상.mp4" --mode cuda --save-png .\out_hw_png

# AI 에이전트/자동화용 JSON 출력
.\build\examples\02b_hw_decode\02b_hw_decode.exe "C:\경로\영상.mp4" --benchmark --json
```

### 핵심 포인트
- **크로스플랫폼 HW 탐색**: `avcodec_get_hw_config()` + `av_hwdevice_ctx_create()` + `AVCodecContext::get_format` 콜백을 RAII(`BufferRefPtr`)로 안전하게 처리합니다.
- **자동 SW 폴백**: GPU가 없는 CI 환경이나 미지원 코덱에서는 에러로 죽지 않고 즉시 `SW (cpu)`로 전환되며 `DecodeStats::fell_back_to_sw`로 투명하게 보고합니다.
- **GPU→CPU 전송 주의점**: `av_hwframe_transfer_data()`는 타임스탬프(`pts`, `best_effort_timestamp`)와 `flags`(`AV_FRAME_FLAG_KEY`)를 복사하지 않으므로 반드시 명시적으로 복사해야 합니다.
- **실측 성능 교훈 (4K H.264 30프레임)**: HW 디코딩 후 매 프레임을 `av_hwframe_transfer_data()`로 CPU RAM에 복사하고 SW `sws_scale()`을 돌리면 PCIe 대역폭 병목 때문에 오히려 멀티코어 CPU SW 디코딩보다 느릴 수 있습니다. **진정한 HW 가속 효과는 GPU 메모리에 프레임을 유지한 채 렌더링/스케일링하는 Part 3(`11_hw_scale_cuda`, `12_sdl3_gpu_shader`)에서 극대화됩니다!**
