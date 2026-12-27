# Example 08: `08_sw_scale_colorspace`

> Prev: [`07_sdl3_seek_resync`](../07_sdl3_seek_resync/README.md) · Next: [`09_audio_filter_convert`](../09_audio_filter_convert/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md)

A focused Modern C++20 tutorial and reusable RAII **`SoftwareScaler`** (`libswscale`) example demonstrating explicit pixel-format conversion, software resizing, padded `linesize` handling, scaling filter trade-offs, and **honest color-metadata discipline** (never silently guessing unspecified matrix/range, and clearly reporting `libswscale`'s gamut/HDR boundaries).

---

## Part A — English

![SoftwareScaler RAII pipeline showing input validation, sws_alloc_context + sws_init_context configuration, explicit color matrix/range policy without silent guessing, stride-safe sws_scale, and when to choose libswscale vs libavfilter vs GPU shaders](../../docs/assets/diagrams/swscale-colorspace-flow.svg)

### What You Will Learn
- Managing `SwsContext` safely with Modern C++20 RAII ([`SoftwareScaler`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/software_scaler.hpp)): automatic lazy reinitialization on parameter change with **strong exception safety** and **zero global mutable state**.
- Why initializing via `sws_alloc_context()` + `av_opt_set_int("src_range"/"dst_range")` + `sws_init_context()` + `sws_setColorspaceDetails()` avoids the silent `planarCopy` range-conversion pitfall of legacy `sws_getContext()`.
- Respecting `AVFrame::linesize[]` row padding (and never assuming `linesize == width * bpp`).
- Preserving timestamps (`pts`, `pkt_dts`, `best_effort_timestamp`, `duration`, `flags`) and color metadata without silently guessing unspecified fields.
- Choosing between `libswscale` scaling flags, `libavfilter`, and GPU/shader scaling.

### Build & Run
```powershell
# Windows (MSVC) — works with zero external media files via --synthetic!
.\build.bat 08_sw_scale_colorspace
.\build\examples\08_sw_scale_colorspace\08_sw_scale_colorspace.exe --synthetic --flags lanczos --demo-errors
.\build\examples\08_sw_scale_colorspace\08_sw_scale_colorspace.exe --synthetic-untagged-hd --untagged-policy strict --json
.\build\examples\08_sw_scale_colorspace\08_sw_scale_colorspace.exe --synthetic-untagged-hd --untagged-policy hd-bt709 --json
.\build\examples\08_sw_scale_colorspace\08_sw_scale_colorspace.exe sample_test.mp4 --width 320 --height 180 --format rgb24 --flags bicubic --save-png .\out_scale --json
```
```bash
# Linux / macOS
cmake --build build --target 08_sw_scale_colorspace
./build/examples/08_sw_scale_colorspace/08_sw_scale_colorspace --synthetic --flags lanczos --demo-errors
./build/examples/08_sw_scale_colorspace/08_sw_scale_colorspace --synthetic-untagged-hd --untagged-policy strict --json
./build/examples/08_sw_scale_colorspace/08_sw_scale_colorspace --synthetic-untagged-hd --untagged-policy hd-bt709 --json
./build/examples/08_sw_scale_colorspace/08_sw_scale_colorspace sample_test.mp4 --width 320 --height 180 --format rgb24 --flags bicubic --json
```

### Scaling Flags Trade-Off Guide (`--flags`)

| Flag (`--flags`) | Speed | Quality / Characteristic | Typical Use Case |
|---|---|---|---|
| `SWS_POINT` (`point`) | Fastest | Nearest-neighbor (blocky edges) | Pixel art, debug masks, exact pixel duplication |
| `SWS_FAST_BILINEAR` (`fast_bilinear`) | Very fast | Soft; lower precision | Ultra-fast live thumbnails on low-power CPUs |
| `SWS_BILINEAR` (`bilinear`, default) | Fast | Balanced, smooth, minimal ringing | General real-time preview & adapter default |
| `SWS_AREA` (`area`) | Medium | Pixel-area averaging | Clean **downscaling** without aliasing/shimmer |
| `SWS_BICUBIC` (`bicubic`) | Medium | Sharper than bilinear; mild ringing | Good all-around resizing & upscaling |
| `SWS_SPLINE` (`spline`) | Slower | Smooth natural interpolation | High-quality editorial scaling |
| `SWS_LANCZOS` (`lanczos`) | Slowest | Highest sharpness; slight ringing on high-contrast edges | High-quality thumbnails, stills, and frame inspection |

### When to Use `libswscale` vs `libavfilter` vs GPU / Shaders

| Pipeline Choice | Best For | Limitations |
|---|---|---|
| **`libswscale` (`SoftwareScaler`, `v0.3.0`)** | Fast CPU resizing, pixel-format conversion (`YUV420P`/`NV12` ↔ `RGB24`/`RGBA`), YUV↔RGB matrix (`BT.601`/`BT.709`/`BT.2020`), and Limited(`tv`)↔Full(`pc`) range conversion. | Runs on CPU (bottlenecked on 4K60 if reading back from GPU); **does NOT perform color-primaries gamut conversion or HDR transfer/tone mapping**. |
| **`libavfilter` (planned `10a_filtergraph_intro`, `v0.3.x`)** | Multi-stage graphs (`scale`, `crop`, `pad`, `format`, `overlay`), accurate primaries/gamut and HDR transfer/tone mapping (`zscale` + `tonemap`), and quality metrics (`signalstats`, `ebur128`). | More setup boilerplate (`AVFilterGraph`, `buffersrc`/`buffersink`) than a single scaler call. |
| **GPU / Shaders (planned `11_hw_scale_cuda` & `12_sdl3_gpu_shader`, `v0.5.x`)** | Zero-copy 4K60 playback & rendering directly from HW-decoded GPU textures, plus single-pass colorspace/HDR tone mapping and real-time enhancement filters. | Requires GPU API / shader pipeline (`SDL_GPU`, CUDA, Vulkan, or D3D11). |

### Color Metadata Discipline, Untagged HD Policy & SDL3 Comparison
- **`Strict` (default, `--untagged-policy strict`)**: Never silently guesses `AVCOL_SPC_UNSPECIFIED`. Preserves unspecified metadata (`colorspace_inferred = false`) and, for untagged HD (`width >= 1280 || height >= 720`) YUV→RGB conversions, emits an explicit warning in `ScaleReport::colorspace_note` explaining that `libswscale` defaulted to `BT.601`.
- **`HdBt709Heuristic` (opt-in, `--untagged-policy hd-bt709`)**: When `src_colorspace == AVCOL_SPC_UNSPECIFIED`, explicitly calls `sws_setColorspaceDetails()` using **`BT.709`** for HD (`width >= 1280 || height >= 720`) and **`SMPTE170M` (BT.601)** for SD, recording `colorspace_inferred = true` and `effective_src_colorspace` in `ScaleReport`. Already-tagged streams are never overridden.
- **Explicit override when you know the source**: Pass `--src-cs bt709 --src-range limited` (or `SwsColorConfig` in C++) to configure `SwsContext` explicitly.
- **Difference vs. SDL3 Player (`Sdl3VideoSink`)**:

| Component | Untagged HD (`>= 720p`, `AVCOL_SPC_UNSPECIFIED`) | Rationale |
|---|---|---|
| **`SoftwareScaler` (`libswscale`, `02a`/`08`/MCP)** | Default **`Strict`**: does **not** guess; warns that `libswscale` uses `BT.601`. Opt-in **`HdBt709Heuristic`**: explicitly sets `BT.709` via `sws_setColorspaceDetails()` and flags `colorspace_inferred = true`. | Data-processing & inspection pipelines should never silently fabricate color tags without caller consent. |
| **`Sdl3VideoSink` (`04`–`07` SDL3 player)** | Automatic display fallback in [`resolve_sdl_colorspace()`](../../src/adapters/sdl3/src/sdl3_video_sink.cpp): `height >= 720` → `SDL_COLORSPACE_BT709_*`, `< 720` → `BT601`. | Interactive media players follow the broadcast/player display convention so untagged 1080p/4K files look visually right on screen. |

- **What `libswscale` does NOT do**: `sws_setColorspaceDetails()` handles **YUV↔RGB / YUV↔YUV matrix coefficients** and **Limited ↔ Full range scaling** only. It does **not** remap color primaries (e.g., `BT.2020` → `BT.709` gamut) or convert HDR transfer curves (`PQ`/`HLG` → `SDR`). `SoftwareScaler` preserves `color_primaries` and `color_trc` honestly and documents this in `ScaleReport::colorspace_note`.

### Where to Read the FFmpeg Code
1. Example CLI, synthetic color-bar frame & `--demo-errors`: [`main.cpp`](./main.cpp)
2. Reusable RAII `SoftwareScaler` header & API: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/software_scaler.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/software_scaler.hpp)
3. `sws_alloc_context` + `sws_init_context` + `sws_setColorspaceDetails` + `sws_scale` implementation: [`src/adapters/ffmpeg/src/software_scaler.cpp`](../../src/adapters/ffmpeg/src/software_scaler.cpp)
4. Refactored adapters using `SoftwareScaler`: [`ffmpeg_video_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`ffmpeg_avio_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_avio_decoder.cpp) · [`ffmpeg_playback_source.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)
5. Automated unit tests (identity, down/upscale, format conversion, reinit, errors, padded stride, color metadata): [`tests/unit_tests.cpp`](../../tests/unit_tests.cpp)

### Common Pitfalls
- **Untagged HD files (`AVCOL_SPC_UNSPECIFIED`) silently converted as BT.601 by `libswscale`**: Regardless of frame size (1080p/4K), `libswscale` defaults to BT.601 coefficients when `sws_setColorspaceDetails()` is not called, causing noticeable green/red color shift on untagged HD captures. Check `ScaleReport::colorspace_note` for the untagged HD warning, and pass `--src-cs bt709` or opt into `--untagged-policy hd-bt709` (`UnspecifiedColorPolicy::HdBt709Heuristic`).
- **Passing a GPU pixel format (`AV_PIX_FMT_CUDA` / `D3D11` / `VAAPI`) directly to `libswscale`**: Always transfer to CPU via `av_hwframe_transfer_data()` first (`SoftwareScaler` rejects HW formats with an explicit diagnostic).
- **Assuming `linesize[0] == width * bytes_per_pixel`**: FFmpeg aligns rows to 32/64 bytes for SIMD. Always copy row-by-row using `frame->linesize[plane]` (see `--save-png` in [`main.cpp`](./main.cpp)).
- **Calling `sws_setColorspaceDetails()` after `sws_getContext()` on same-size `YUV420P → YUV420P` range conversion**: FFmpeg's `sws_getContext()` may select a `planarCopy` fast path before range flags are set; initializing with `sws_alloc_context()` + `av_opt_set_int("src_range"/"dst_range")` + `sws_init_context()` avoids this bug.

---

## Part B — 한국어

![입력 검증, sws_alloc_context 및 sws_init_context 구성, 미지정 색 메타데이터를 임의 추정하지 않는 행렬·레인지 정책, 스트라이드 안전 sws_scale, 그리고 libswscale·libavfilter·GPU 셰이더 선택 기준을 정리한 SoftwareScaler RAII 흐름 다이어그램](../../docs/assets/diagrams/swscale-colorspace-flow.svg)

### 이 예제에서 배우는 것
- Modern C++20 RAII 클래스 [`SoftwareScaler`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/software_scaler.hpp)로 `SwsContext` 수명·재초기화(강한 예외 안전성)·전역 상태 없음 원칙을 안전하게 다루는 방법
- 구형 `sws_getContext()` 대신 `sws_alloc_context()` + `av_opt_set_int("src_range"/"dst_range")` + `sws_init_context()` + `sws_setColorspaceDetails()` 순서로 초기화해 동일 해상도 Limited↔Full 레인지 변환이 `planarCopy`로 무시되는 함정을 피하는 방법
- 패딩이 들어간 `AVFrame::linesize[]`를 깨뜨리지 않고 다루는 방법과 타임스탬프(`pts`, `pkt_dts`, `best_effort_timestamp`, `duration`, `flags`) 보존
- 색 메타데이터가 비어 있을 때 임의로 추정하지 않고 보존하거나 명시적으로 설정하며, `libswscale`의 한계(색역/HDR 미변환)를 정직하게 보고하는 패턴

### 빌드 및 실행
```powershell
# Windows (MSVC) — --synthetic 옵션으로 별도 영상 파일 없이 즉시 실행 가능
.\build.bat 08_sw_scale_colorspace
.\build\examples\08_sw_scale_colorspace\08_sw_scale_colorspace.exe --synthetic --flags lanczos --demo-errors
.\build\examples\08_sw_scale_colorspace\08_sw_scale_colorspace.exe --synthetic-untagged-hd --untagged-policy strict --json
.\build\examples\08_sw_scale_colorspace\08_sw_scale_colorspace.exe --synthetic-untagged-hd --untagged-policy hd-bt709 --json
.\build\examples\08_sw_scale_colorspace\08_sw_scale_colorspace.exe sample_test.mp4 --width 320 --height 180 --format rgb24 --flags bicubic --save-png .\out_scale --json
```
```bash
# Linux / macOS
cmake --build build --target 08_sw_scale_colorspace
./build/examples/08_sw_scale_colorspace/08_sw_scale_colorspace --synthetic --flags lanczos --demo-errors
./build/examples/08_sw_scale_colorspace/08_sw_scale_colorspace --synthetic-untagged-hd --untagged-policy strict --json
./build/examples/08_sw_scale_colorspace/08_sw_scale_colorspace --synthetic-untagged-hd --untagged-policy hd-bt709 --json
./build/examples/08_sw_scale_colorspace/08_sw_scale_colorspace sample_test.mp4 --width 320 --height 180 --format rgb24 --flags bicubic --json
```

### 스케일링 알고리즘(`--flags`) 품질·성능 비교

| 플래그 (`--flags`) | 속도 | 화질 / 특성 | 추천 용도 |
|---|---|---|---|
| `SWS_POINT` (`point`) | 가장 빠름 | 최근접 이웃(계단 현상) | 픽셀 아트, 디버그 마스크 |
| `SWS_FAST_BILINEAR` (`fast_bilinear`) | 매우 빠름 | 부드럽지만 정밀도 낮음 | 저사양 CPU 고속 썸네일 |
| `SWS_BILINEAR` (`bilinear`, 기본값) | 빠름 | 속도와 화질의 균형, 링잉 적음 | 일반 실시간 프리뷰·기본 변환 |
| `SWS_AREA` (`area`) | 보통 | 픽셀 면적 평균 | 모아레/계단 없는 깔끔한 **축소(Downscale)** |
| `SWS_BICUBIC` (`bicubic`) | 보통 | bilinear보다 선명, 약간의 링잉 | 범용 리사이즈 및 확대(Upscale) |
| `SWS_SPLINE` (`spline`) | 느림 | 자연스럽고 매끄러운 보간 | 고품질 정지 이미지 리사이즈 |
| `SWS_LANCZOS` (`lanczos`) | 가장 느림 | 최고 선명도, 고대비 경계에 미세 링잉 | 고화질 썸네일·프레임 분석 |

### 언제 `libswscale` vs `libavfilter` vs GPU 셰이더를 써야 할까?
- **`libswscale` (`SoftwareScaler`, 현재 `v0.3.0`)**: CPU 메모리 프레임의 리사이즈, 픽셀 포맷 변환(`YUV420P`/`NV12` ↔ `RGB24`/`RGBA`), YUV↔RGB 행렬(`BT.601`/`BT.709`/`BT.2020`) 및 Limited(`tv`)↔Full(`pc`) 레인지 변환에 적합합니다. 단, **색역(Primaries) 변환이나 HDR 톤매핑(PQ/HLG → SDR)은 수행하지 않습니다.**
- **`libavfilter` (`v0.3.x` 예정 `10a_filtergraph_intro`)**: `scale`·`crop`·`pad`·`overlay` 복합 필터 그래프, `zscale`/`tonemap` 기반 색역·HDR 톤매핑, 품질 측정(`signalstats`, `ebur128`)이 필요할 때 사용합니다.
- **GPU / 셰이더 (`v0.5.x` 예정 `11_hw_scale_cuda`·`12_sdl3_gpu_shader`)**: 4K60 실시간 재생·렌더링처럼 CPU 복사(PCIe readback) 없이 GPU 메모리 안에서 스케일·색변환·노이즈 제거·샤프닝을 단일 패스로 처리해야 할 때 사용합니다.

### 색 메타데이터 원칙, 태그 없는 HD 정책 및 SDL3 플레이어와 차이
- **`Strict` (기본값, `--untagged-policy strict`)**: `AVCOL_SPC_UNSPECIFIED`를 임의로 추정하지 않고 메타데이터를 그대로 보존합니다(`colorspace_inferred = false`). 단, 태그 없는 HD(`width >= 1280 || height >= 720`) YUV→RGB 변환에서는 `libswscale`이 기본 `BT.601` 행렬을 사용한다는 경고를 `ScaleReport::colorspace_note`에 구체적으로 출력합니다.
- **`HdBt709Heuristic` (선택 적용, `--untagged-policy hd-bt709`)**: 입력 `src_colorspace`가 `AVCOL_SPC_UNSPECIFIED`일 때 해상도 기준(`width >= 1280 || height >= 720` → **`BT.709`**, 미만 → **`SMPTE170M` (BT.601)**)으로 `sws_setColorspaceDetails()`를 명시 호출하고, 추정 적용 사실을 `ScaleReport`(`colorspace_inferred = true`, `effective_src_colorspace`)에 기록합니다. 이미 색 태그가 있는 스트림은 덮어쓰지 않습니다.
- **명시적 지정**: 원본 규격을 알고 있다면 `--src-cs bt709 --src-range limited`(또는 C++ `SwsColorConfig`)로 직접 지정할 수 있습니다.
- **SDL3 플레이어(`Sdl3VideoSink`)와의 처리 차이**:

| 구성 요소 | 태그 없는 HD (`>= 720p`, `AVCOL_SPC_UNSPECIFIED`) 처리 | 설계 이유 |
|---|---|---|
| **`SoftwareScaler` (`libswscale`, `02a`/`08`/MCP)** | 기본 **`Strict`**: 추정 금지 + `BT.601` 기본값 경고 출력. 선택 **`HdBt709Heuristic`**: `sws_setColorspaceDetails()`로 `BT.709` 명시 설정 및 `colorspace_inferred = true` 보고. | 프레임 변환·분석 파이프라인은 호출자 동의 없이 색 태그를 임의 추정하지 않는 투명성이 중요합니다. |
| **`Sdl3VideoSink` (`04`~`07` SDL3 플레이어)** | [`resolve_sdl_colorspace()`](../../src/adapters/sdl3/src/sdl3_video_sink.cpp)에서 `height >= 720` → `SDL_COLORSPACE_BT709_*`, 미만 → `BT601` 자동 화면 표시 폴백. | 대화형 플레이어는 태그 없는 1080p/4K 영상이 화면에서 자연스럽게 보이도록 업계 표시 관례를 따릅니다. |

- **정직한 한계 고지**: `libswscale`은 색역(`color_primaries`)과 감마/HDR 전달 특성(`color_trc`)을 변환하지 못하므로 `SoftwareScaler`는 해당 필드를 메타데이터로만 보존하고 `ScaleReport::colorspace_note`에 한계를 명시합니다.

### FFmpeg 핵심 코드 위치
1. CLI 예제·합성 컬러바·`--demo-errors`: [`main.cpp`](./main.cpp)
2. 재사용 가능한 RAII `SoftwareScaler` 헤더: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/software_scaler.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/software_scaler.hpp)
3. `sws_alloc_context` + `sws_init_context` + `sws_setColorspaceDetails` + `sws_scale` 구현: [`src/adapters/ffmpeg/src/software_scaler.cpp`](../../src/adapters/ffmpeg/src/software_scaler.cpp)
4. `SoftwareScaler`로 통합 리팩터링된 어댑터: [`ffmpeg_video_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`ffmpeg_avio_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_avio_decoder.cpp) · [`ffmpeg_playback_source.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)
5. 단위 테스트 6개 시나리오: [`tests/unit_tests.cpp`](../../tests/unit_tests.cpp)

### 자주 하는 실수
- **태그 없는 HD 영상(`AVCOL_SPC_UNSPECIFIED`)을 `libswscale`에 그대로 넣어 BT.601로 색이 틀어지는 문제**: `libswscale`은 1080p/4K라도 `sws_setColorspaceDetails()`를 호출하지 않으면 내부 기본값 BT.601 행렬을 적용해 녹색·적색 색감이 미세하게 어긋납니다. `ScaleReport::colorspace_note` 경고를 확인하고 `--src-cs bt709` 또는 `--untagged-policy hd-bt709`(`UnspecifiedColorPolicy::HdBt709Heuristic`)를 선택해 적용하세요.
- **GPU 픽셀 포맷(`AV_PIX_FMT_CUDA`/`D3D11`/`VAAPI`)을 `libswscale`에 바로 전달**: 반드시 `av_hwframe_transfer_data()`로 CPU 프레임으로 내린 뒤 호출해야 합니다(`SoftwareScaler`가 즉시 명확한 예외로 차단합니다).
- **`linesize[0] == width * bpp`로 가정하고 `memcpy` 한 번에 복사**: SIMD 정렬 패딩 때문에 화면이 대각선으로 밀리거나 버퍼 경계를 침범할 수 있습니다. 반드시 행 단위로 `linesize[0]`을 더해 복사하세요.
- **동일 크기 `YUV420P → YUV420P` 레인지 변환에서 `sws_getContext()` 후 `sws_setColorspaceDetails()`만 호출**: FFmpeg가 초기 `planarCopy` 경로를 선택해 레인지 변환이 무시될 수 있으므로 `sws_alloc_context()` + `av_opt_set_int` + `sws_init_context()` 순서를 사용합니다.
