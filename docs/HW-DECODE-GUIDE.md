# Hardware Video Decoding & Failure Diagnostics Guide (`modern-ffmpeg-cpp`)

> **Jump to Korean / 한국어 가이드 바로가기:** [Part B — 한국어 하드웨어 디코딩 가이드](#part-b--한국어-하드웨어-디코딩-가이드)
> Related docs: [GETTING-STARTED.md](./GETTING-STARTED.md) · [FFMPEG-CONCEPTS.md](./FFMPEG-CONCEPTS.md) · [FAQ-TROUBLESHOOTING.md](./FAQ-TROUBLESHOOTING.md) · Example: [02b_hw_decode](../examples/02b_hw_decode/README.md)

Hardware acceleration is one of the sharpest pain points in FFmpeg C/C++ development: initialization differs across OSes and GPUs, and FFmpeg often fails without explaining *which* step failed. This guide documents the exact 5-step initialization sequence, per-backend prerequisites, and how to diagnose fallback reasons with `hw_attempts`, `--hw-device`, and `--verbose`.

---

## Part A — English Guide

### 1. The 5-Step FFmpeg 7/8+ HW Decode Sequence

![Cross-platform FFmpeg 7/8+ hardware decode 5-step initialization flow for D3D11VA, CUDA, VAAPI, and VideoToolbox: avcodec_get_hw_config, av_hwdevice_ctx_create with --hw-device, get_format callback, avcodec_open2, av_hwframe_transfer_data with manual pts/flags copy, and failure diagnostic recording into hw_attempts before SW fallback](./assets/diagrams/hw-decode-flow.svg)

Actual implementation: [src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp](../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) & [src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)

```text
1. avcodec_get_hw_config(decoder, i)
     └─ Find AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX matching target AVHWDeviceType → target hw_pix_fmt
2. av_hwdevice_ctx_create(&raw_hw, hw_type, device_or_null, nullptr, 0)
     └─ Open GPU device context (wrapped in RAII BufferRefPtr)
3. ctx->hw_device_ctx = av_buffer_ref(hw_device_ctx); ctx->get_format = select_hw_pixel_format;
     └─ Tell FFmpeg to negotiate the hardware pixel format
4. avcodec_open2(ctx, decoder, nullptr)
     └─ Open hardware-backed decoder; if any step fails, record HwInitAttempt and try next backend → SW fallback
5. av_hwframe_transfer_data(sw_frame, raw_frame, 0)
     └─ Download GPU frame to CPU RAM (MUST manually copy pts, best_effort_timestamp, flags, and color metadata!)
```

### 2. Platform & Backend Reference Matrix

| Backend (`--mode`) | OS | Typical `--hw-device` | Prerequisites & Verification | Validation Status in This Repo |
|---|---|---|---|---|
| **`d3d11va`** | Windows | Usually omit (`nullptr`, default adapter) or adapter index `"0"`, `"1"` | Standard Windows GPU driver (NVIDIA/AMD/Intel); no extra SDK required | **Measured & verified** (1080p & 4K H.264 on Windows) |
| **`cuda`** | Windows / Linux | GPU index `"0"`, `"1"` | NVIDIA driver exposing `nvcuda.dll` / `libcuda.so.1` + FFmpeg built with NVDEC/CUDA | **Verified on Windows**; headless Linux fallback tested |
| **`vaapi`** | Linux | `/dev/dri/renderD128` (or `renderD129`) | `mesa-va-drivers` (AMD) or `intel-media-va-driver` (Intel), user in `video`/`render` group, verify with `vainfo` | Official FFmpeg API path implemented; **real Linux GPU community reports welcome** |
| **`videotoolbox`** | macOS | Omit (`nullptr`) | macOS built-in VideoToolbox framework (Apple Silicon / Intel) | Official FFmpeg API path implemented; **macOS hardware community reports welcome** |
| **`none` / `sw`** | All | N/A | Always available CPU software decoder | **Verified on Windows & Ubuntu CI** |

> **Auto-selection order (`--mode auto`)**:
> - Windows: `d3d11va` → `cuda` → `SW (cpu)`
> - macOS: `videotoolbox` → `SW (cpu)`
> - Linux: `vaapi` → `cuda` → `SW (cpu)`

### 3. Reading Failure Diagnostics (`--verbose`, `--ffmpeg-log`, `--json`)

Since `v0.2.3`, failed hardware attempts are **never silently swallowed**. Every failed candidate is recorded in `DecodeStats::hw_attempts` / `PlaybackSummary::hw_attempts` with four fields: `backend`, `stage`, `error_code`, and `reason`.

```bash
# Show both FFmpeg's internal driver log (av_log verbose) and structured [hw-diag] trace:
./build/examples/02b_hw_decode/02b_hw_decode sample_test.mp4 --mode vaapi --hw-device /dev/dri/renderD128 --verbose

# Machine-readable JSON with hw_attempts[]:
./build/examples/02b_hw_decode/02b_hw_decode sample_test.mp4 --mode auto --json
```

Example diagnostic output on a headless Linux server:
```text
[AVHWDeviceContext @ ...] Failed to open /dev/dri/renderD128 as DRM device node.
[Decode] backend=SW (cpu) (fallback), codec=h264, 640x360, frames=3, elapsed=12.6 ms
  [hw-diag] backend=vaapi stage=hwdevice_ctx_create err=-22 reason=Invalid argument (device='/dev/dri/renderD128')
```

Log levels accepted by `--ffmpeg-log`: `quiet`, `panic`, `fatal`, `error`, `warning`, `info`, `verbose`, `debug`, `trace`.

### 4. Common HW Decode Failures & Fixes

| Stage / Symptom | Likely Cause | How to Fix |
|---|---|---|
| `stage=hw_config` (`err=0`) | The stream's codec (e.g. `rawvideo`, `png`, or unsupported codec) does not expose `HW_DEVICE_CTX` for that backend | Expected behavior; SW fallback is automatic |
| `stage=hwdevice_ctx_create` + `No VA display found` / `EINVAL` | Missing `/dev/dri/renderD128`, headless VM, or wrong device path | Run `ls -l /dev/dri` and `vainfo`; pass `--hw-device /dev/dri/renderD128` |
| `stage=hwdevice_ctx_create` + `Permission denied` (`EACCES`) | Linux user lacks permission to open DRM render node | Add user to `render` and `video` groups (`sudo usermod -aG render,video $USER`) and re-login |
| `Cannot load libcuda.so.1` / `Operation not permitted` | No NVIDIA driver installed or container lacks `--gpus all` | Install NVIDIA driver / pass `--gpus all` in Docker, or use `--mode d3d11va` / `vaapi` / `none` |
| `stage=avcodec_open2` fails after device creation | Codec profile or bit depth (e.g. 10-bit 4:2:2 H.264) not supported by GPU hardware | Let SW fallback handle it or transcode to 8-bit/10-bit 4:2:0 |
| Timestamps (`pts`) become `0` or keyframes disappear in custom code | `av_hwframe_transfer_data()` does **not** copy `pts`, `best_effort_timestamp`, `flags`, or color metadata | Copy those fields manually from the HW `AVFrame` to the SW `AVFrame` (see `ffmpeg_video_decoder.cpp`) |
| 4K HW decode benchmarks *slower* than SW CPU in `02b_hw_decode` | Per-frame PCIe readback (`av_hwframe_transfer_data`) + CPU `sws_scale` overhead | Expected for CPU-readback benchmarks; zero-copy GPU rendering (`v0.5.x`) eliminates readback |

---

## Part B — 한국어 하드웨어 디코딩 가이드

하드웨어 가속 디코딩은 OS·GPU·드라이버마다 초기화 방식이 다르고, 실패해도 FFmpeg가 이유를 불친절하게 숨기기 쉬워 초보자가 가장 많이 막히는 구간입니다. 이 문서는 5단계 초기화 흐름, 백엔드별 사전 조건, 그리고 `v0.2.3`의 `hw_attempts` · `--hw-device` · `--verbose` 진단 도구를 정리합니다.

### 1. FFmpeg 7/8+ 하드웨어 디코딩 5단계 시퀀스

![D3D11VA, CUDA, VAAPI, VideoToolbox 백엔드별 FFmpeg 7/8+ 5단계 하드웨어 디코딩 초기화 흐름도: avcodec_get_hw_config, av_hwdevice_ctx_create(--hw-device), get_format, avcodec_open2, av_hwframe_transfer_data 및 실패 시 hw_attempts 기록 후 SW 자동 폴백](./assets/diagrams/hw-decode-flow.svg)

실제 구현 파일: [src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp](../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)

1. **`avcodec_get_hw_config(decoder, i)`**: 디코더가 `AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX` 방식으로 지원하는 목표 백엔드의 `hw_pix_fmt` 조회
2. **`av_hwdevice_ctx_create(&raw_hw, hw_type, device, nullptr, 0)`**: GPU 장치 컨텍스트 생성 (RAII `BufferRefPtr`로 감싸 누수 차단)
3. **`ctx->hw_device_ctx` & `ctx->get_format` 콜백 연결**: 협상 단계에서 HW 픽셀 포맷 선택
4. **`avcodec_open2(ctx, decoder, nullptr)`**: 디코더 오픈. 어느 단계든 실패하면 `HwInitAttempt`를 기록하고 다음 후보 → `SW (cpu)`로 자동 폴백
5. **`av_hwframe_transfer_data(sw_frame, raw_frame, 0)`**: GPU 프레임을 CPU 메모리로 전송할 때 **`pts`, `best_effort_timestamp`, `flags`, 색공간 메타데이터를 반드시 수동 복사**

### 2. 플랫폼·백엔드별 체크리스트 및 검증 상태

| 백엔드 (`--mode`) | OS | 대표 `--hw-device` | 사전 조건 및 확인 방법 | 이 저장소의 검증 상태 |
|---|---|---|---|---|
| **`d3d11va`** | Windows | 생략(기본 GPU) 또는 `"0"`, `"1"` | 표준 Windows GPU 드라이버(NVIDIA/AMD/Intel), 별도 SDK 불필요 | **실측 검증 완료** (Windows 1080p·4K H.264) |
| **`cuda`** | Windows / Linux | GPU 인덱스 `"0"`, `"1"` | NVIDIA 드라이버(`nvcuda.dll` / `libcuda.so.1`) + NVDEC/CUDA 포함 FFmpeg | **Windows 실측 검증** · Linux 헤드리스 폴백 검증 |
| **`vaapi`** | Linux | `/dev/dri/renderD128` 등 | `mesa-va-drivers`(AMD) 또는 `intel-media-va-driver`(Intel), `video`/`render` 그룹 권한, `vainfo` 확인 | 공식 FFmpeg API 경로 구현 완료 (**Linux 실GPU 리포트 환영**) |
| **`videotoolbox`** | macOS | 생략 | macOS 내장 VideoToolbox 프레임워크 (Apple Silicon / Intel) | 공식 FFmpeg API 경로 구현 완료 (**macOS 실기기 리포트 환영**) |
| **`none` / `sw`** | 전체 | 해당 없음 | 항상 동작하는 CPU 소프트웨어 디코더 | **Windows & Ubuntu CI 검증 완료** |

### 3. 실패 진단 로그 읽는 법 (`--verbose`, `--ffmpeg-log`, `--json`)

`v0.2.3`부터는 HW 초기화 실패를 조용히 건너뛰지 않고 `hw_attempts`(`backend`, `stage`, `error_code`, `reason`)에 모두 기록합니다:

```bash
# FFmpeg 내부 드라이버 로그(av_log verbose) + 구조화 [hw-diag] 동시 출력:
./build/examples/02b_hw_decode/02b_hw_decode sample_test.mp4 --mode vaapi --hw-device /dev/dri/renderD128 --verbose

# JSON으로 실패 이력(hw_attempts[]) 확인:
./build/examples/02b_hw_decode/02b_hw_decode sample_test.mp4 --mode auto --json
```

`--ffmpeg-log` 허용 값: `quiet`, `panic`, `fatal`, `error`, `warning`, `info`, `verbose`, `debug`, `trace`.

### 4. 대표 실패 증상과 해결책

- **`stage=hw_config` (`err=0`)**: 해당 코덱(`rawvideo`, `png` 등)이 요청한 HW 가속 방식을 지원하지 않는 정상 상황 → 자동 SW 폴백.
- **`stage=hwdevice_ctx_create` + `No VA display found` / `Invalid argument`**: `/dev/dri/renderD128` 부재 또는 장치 경로 오타 → `ls -l /dev/dri` 및 `vainfo` 확인 후 `--hw-device` 지정.
- **`Permission denied` (`EACCES`)**: Linux 계정에 DRM 접근 권한 없음 → `sudo usermod -aG render,video $USER` 후 재로그인.
- **`Cannot load libcuda.so.1`**: NVIDIA 드라이버 미설치 또는 Docker `--gpus all` 누락.
- **4K HW 디코딩이 `02b_hw_decode`에서 SW보다 느리게 측정됨**: GPU 디코딩 후 매 프레임 PCIe로 CPU에 복사(`av_hwframe_transfer_data`)하고 SW `sws_scale`을 돌리는 대역폭 비용 때문입니다. 프레임을 GPU에 유지하는 제로카피 경로는 `v0.5.x`에서 구현됩니다.
