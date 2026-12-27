# C++ `libav*` Memory Leak & Crash Debugging Guide (`modern-ffmpeg-cpp`)

> **🇰🇷 한국어 상세 가이드는 영문 섹션 바로 아래(Part B)에 이어서 제공됩니다.**
> Related docs: [FFMPEG-CONCEPTS.md](./FFMPEG-CONCEPTS.md) · [HW-DECODE-GUIDE.md](./HW-DECODE-GUIDE.md) · [FAQ-TROUBLESHOOTING.md](./FAQ-TROUBLESHOOTING.md) · [TESTING-AND-QA.md](./TESTING-AND-QA.md)

---

## Part A — English

Real-world FFmpeg C++ bugs rarely come from complex math — they come from **C ownership contracts, buffer lifetime rules, exception boundaries, and silent state left over after seeks**. This guide documents the 8 most common `libav*` memory leaks and crashes and shows the exact RAII and sanitizer practices used in `modern-ffmpeg-cpp`.

### 1. The Top 8 C++ `libav*` Memory Leaks & Crashes

| # | Bug Pattern | Symptom | Root Cause | How `modern-ffmpeg-cpp` Prevents It |
|---|---|---|---|---|
| 1 | **Missing `av_packet_unref` / `av_frame_unref`** | Steady RAM growth (GBs/hour) until OOM | `AVPacket` and `AVFrame` hold reference-counted `AVBufferRef` buffers. Reusing the struct without unref leaks previous buffers (especially on skipped streams or `continue` branches). | Always call `av_packet_unref(pkt.get())` on **every** loop exit (including non-matching streams) and `av_frame_unref(frame.get())` after each `receive_frame` / `pull_frame`. |
| 2 | **Wrong Custom `AVIOContext` Teardown Order** | Heap use-after-free or double-free on close | `avformat_close_input()` reads `fmt_ctx->pb` during teardown, and FFmpeg may internally reallocate `avio->buffer`. Freeing the original `av_malloc` pointer or freeing `AVIOContext` before closing `AVFormatContext` crashes. | Close `FormatContextPtr` **first**, then `av_freep(&avio->buffer)`, then `avio_context_free(&avio)` ([`ffmpeg_avio_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_avio_decoder.cpp)). |
| 3 | **C++ Exception Crossing an FFmpeg C Callback** | Instant `std::terminate()` / stack corruption | Throwing a C++ exception out of `AVIOContext::read_packet`, `seek`, or `AVIOInterruptCB` unwinds across C stack frames compiled without C++ EH tables — undefined behavior. | Mark callbacks `noexcept`, wrap user `IByteStream` calls in `try { ... } catch (...)`, and return negative `AVERROR(...)` codes ([`ffmpeg_avio_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_avio_decoder.cpp)). |
| 4 | **Ignoring `linesize[p]` Padding (Stride Overrun)** | Diagonal shear, green bands, or heap-buffer-overflow crash in `ASan` | FFmpeg aligns each image row to 16/32/64 bytes for SIMD (`linesize[0] >= width * bpp`). A single `memcpy(dst, frame->data[0], width * height * 3)` reads past valid pixels or past the end of the heap buffer. | Always copy row-by-row using `data[p] + y * linesize[p]` ([`software_scaler.cpp`](../src/adapters/ffmpeg/src/software_scaler.cpp), [`examples/10a_filtergraph_intro/main.cpp`](../examples/10a_filtergraph_intro/main.cpp)). |
| 5 | **Passing GPU HW Pixel Formats to CPU APIs** | Crash or silent black output in `sws_scale` / `libavfilter` | After GPU decode, `frame->data[0..3]` holds an opaque GPU handle (`AV_PIX_FMT_D3D11`, `CUDA`, `VAAPI`), not CPU pixels. | Check `AV_PIX_FMT_FLAG_HWACCEL` explicitly, transfer via `av_hwframe_transfer_data(sw, hw, 0)`, and explicitly copy `pts`, `flags`, and color metadata (`ffmpeg_video_decoder.cpp`, `software_scaler.cpp`, `video_filter_graph.cpp`). |
| 6 | **Stale State After `av_seek_frame()`** | Glitched frames, audio pops, or permanent A/V drift | Seeking repositions the demuxer, not the decoder's reorder queue, `SwrContext`'s internal delay buffer, or downstream thread queues. | Call `avcodec_flush_buffers()`, reset `SwrContext` (`swr_close` + `swr_init`), bump a queue generation `serial`, and discard stale items ([`ffmpeg_playback_source.cpp`](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)). |
| 7 | **Leaking `AVFilterInOut*` on Parse Error** | LeakSanitizer reports leaked `AVFilterInOut` on bad filter strings | `avfilter_graph_parse_ptr()` modifies `inputs`/`outputs` in-place; if you throw before calling `avfilter_inout_free()`, nodes leak. | Wrap handles in `FilterGraphPtr` and `FilterInOutPtr`, re-adopt raw pointers immediately after `avfilter_graph_parse_ptr()` before calling `check()` ([`video_filter_graph.cpp`](../src/adapters/ffmpeg/src/video_filter_graph.cpp)). |
| 8 | **Raw Pointers & Manual `goto cleanup` in C++** | Leaks on any early `return` or `throw` | Mixing C `av*_alloc` pointers with C++ exceptions breaks manual cleanup unless every handle is RAII-owned. | Wrap every handle in [`ffmpeg_raii.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp) (`FormatContextPtr`, `CodecContextPtr`, `PacketPtr`, `FramePtr`, `SwsContextPtr`, `SwrContextPtr`, `BufferRefPtr`, `FilterGraphPtr`, `FilterInOutPtr`). |

### 2. Running `ASan` + `UBSan` + `LSan` Locally (Linux / CI)

`modern-ffmpeg-cpp` runs an automated `build-ubuntu-asan` CI job on every push to `main` and `release/*`. You can run the exact same sanitizer check locally in under 30 seconds:

```bash
cmake -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -Wall -Wextra" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-asan

ASAN_OPTIONS="detect_leaks=1:halt_on_error=1:abort_on_error=1" \
UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1" \
  ctest --test-dir build-asan --output-on-failure
```

### 3. Quick Diagnostic Checklist When a Crash or Leak Happens
1. **Reproduce with `--synthetic` or a 2-second test clip** first (eliminates corrupt input files from the equation).
2. **Run under `ASan` + `UBSan` + `LSan`** before guessing with print statements — it pinpoints the exact allocation and overrun line.
3. **Turn on FFmpeg native logs** (`--verbose` or `--ffmpeg-log debug`) to see whether the failure originates inside FFmpeg (e.g. driver/VAAPI/codec) or in your C++ wrapper.
4. **Check every `continue` / `break` / `catch`** inside your packet and frame loops for missing `av_packet_unref()` / `av_frame_unref()`.
5. **Verify EOF flush** (`avcodec_send_packet(nullptr)` and `av_buffersrc_add_frame_flags(nullptr)`) — skipped flushes often mask tail-frame bugs.

---

## Part B — 한국어

실무 FFmpeg C++ 장애의 대부분은 복잡한 알고리즘이 아니라 **C 소유권 계약, 버퍼 수명 규칙, C↔C++ 예외 경계, Seek 이후 남은 잔류 상태**에서 발생합니다. 이 문서는 C++ `libav*` 코드에서 가장 자주 발생하는 메모리 누수·크래시 8가지와 `modern-ffmpeg-cpp`가 이를 RAII와 Sanitizer로 방지하는 방법을 정리합니다.

### 1. C++ `libav*` 메모리 누수·크래시 대표 8대 패턴

| # | 버그 패턴 | 증상 | 근본 원인 | `modern-ffmpeg-cpp` 방지 패턴 |
|---|---|---|---|---|
| 1 | **`av_packet_unref` / `av_frame_unref` 누락** | 장시간 실행 시 RAM이 계속 증가해 OOM | `AVPacket`·`AVFrame`은 참조 카운트 기반 `AVBufferRef`를 가집니다. 스트림 필터링 `continue` 분기에서 `unref`를 빼먹으면 이전 버퍼가 누수됩니다. | **모든** 루프 탈출 경로(다른 스트림 스킵 포함)에서 `av_packet_unref()`를 호출하고, 프레임 처리 직후 `av_frame_unref()`를 수행합니다. |
| 2 | **커스텀 `AVIOContext` 해제 순서 오류** | 종료 시 Use-After-Free 또는 Double-Free 크래시 | `avformat_close_input()`이 내부적으로 `fmt_ctx->pb`를 참조하며, FFmpeg가 `avio->buffer`를 내부 재할당할 수 있습니다. | 반드시 `FormatContextPtr`를 **먼저** 닫은 뒤 `av_freep(&avio->buffer)` → `avio_context_free(&avio)` 순서로 해제합니다([`ffmpeg_avio_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_avio_decoder.cpp)). |
| 3 | **FFmpeg C 콜백 경계를 넘는 C++ 예외** | 즉시 `std::terminate()` 또는 스택 손상 | `AVIOContext::read_packet`/`seek` 같은 C 콜백 밖으로 C++ 예외를 던지면 미정의 동작(UB)이 발생합니다. | 콜백에 `noexcept`를 붙이고 `try { ... } catch (...)`로 감싸 음수 `AVERROR(...)` 코드로 변환합니다([`ffmpeg_avio_decoder.cpp`](../src/adapters/ffmpeg/src/ffmpeg_avio_decoder.cpp)). |
| 4 | **`linesize[p]` 패딩(Stride) 무시** | 화면이 대각선으로 밀리거나 `ASan` 힙 버퍼 오버플로 크래시 | FFmpeg는 SIMD 정렬을 위해 행 끝에 패딩을 둡니다(`linesize[0] >= width * bpp`). 전체를 한 번에 `memcpy`하면 패딩을 침범하거나 버퍼 끝을 넘깁니다. | 항상 `data[p] + y * linesize[p]`로 행 단위 복사합니다([`software_scaler.cpp`](../src/adapters/ffmpeg/src/software_scaler.cpp), [`examples/10a_filtergraph_intro/main.cpp`](../examples/10a_filtergraph_intro/main.cpp)). |
| 5 | **GPU HW 픽셀 포맷을 CPU API에 그대로 전달** | `sws_scale` / `libavfilter` 크래시 또는 검은 화면 | GPU 디코딩 직후 `frame->data`에는 CPU 픽셀이 아니라 GPU 표면 핸들(`D3D11`/`CUDA`/`VAAPI`)이 들어 있습니다. | `AV_PIX_FMT_FLAG_HWACCEL`을 검사해 거부하거나, `av_hwframe_transfer_data()`로 내려받은 뒤 `pts`·`flags`·색 메타데이터를 명시적으로 복사합니다. |
| 6 | **`av_seek_frame()` 후 잔류 상태 미초기화** | 깨진 프레임, 오디오 팝 노이즈, 영구 A/V 싱크 어긋남 | Seek는 디먹서 위치만 바꿀 뿐 디코더 내부 큐, `SwrContext` 지연 버퍼, 스레드 큐를 비우지 않습니다. | `avcodec_flush_buffers()`, `SwrContext` 리셋(`swr_close`+`swr_init`), 큐 세대 번호(`serial`) 증가로 이전 패킷을 일괄 폐기합니다([`ffmpeg_playback_source.cpp`](../src/adapters/ffmpeg/src/ffmpeg_playback_source.cpp)). |
| 7 | **필터 파싱 실패 시 `AVFilterInOut*` 누수** | 잘못된 필터 문자열 입력 시 `LSan` 누수 검출 | `avfilter_graph_parse_ptr()`는 `inputs`/`outputs` 포인터를 제자리에서 수정합니다. 실패 직후 예외를 던지면 노드가 남습니다. | `FilterGraphPtr`·`FilterInOutPtr`를 사용하고, `avfilter_graph_parse_ptr()` 반환 즉시 소유권을 재회수한 뒤 `check()`를 호출합니다([`video_filter_graph.cpp`](../src/adapters/ffmpeg/src/video_filter_graph.cpp)). |
| 8 | **C++에서 원시 포인터 + 수동 `goto cleanup` 혼용** | 조기 `return`·예외 발생 시 리소스 누수 | 예외가 발생하는 C++ 코드에서 원시 `av*_alloc` 포인터는 수동 해제 지점을 건너뛰기 쉽습니다. | 모든 FFmpeg 핸들을 [`ffmpeg_raii.hpp`](../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp)의 `std::unique_ptr` 커스텀 딜리터로 감쌉니다. |

### 2. 로컬에서 `ASan` + `UBSan` + `LSan` 즉시 실행하기 (Linux / CI 동일)

`modern-ffmpeg-cpp`는 모든 `main`·`release/*` 푸시마다 `build-ubuntu-asan` CI 잡을 실행합니다. 로컬에서도 아래 명령으로 30초 안에 누수·오버플로·미정의 동작을 검출할 수 있습니다:

```bash
cmake -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -Wall -Wextra" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-asan

ASAN_OPTIONS="detect_leaks=1:halt_on_error=1:abort_on_error=1" \
UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1" \
  ctest --test-dir build-asan --output-on-failure
```

### 3. 장애 발생 시 5단계 점검 체크리스트
1. **`--synthetic` 또는 2초 합성 클립으로 먼저 재현**해 입력 파일 손상 여부와 코드 버그를 분리합니다.
2. **추측 전에 `ASan`+`UBSan`+`LSan`을 먼저 실행**해 정확한 할당·오버런 라인을 확인합니다.
3. **`--verbose` / `--ffmpeg-log debug`**로 FFmpeg 내부 로그를 켜 드라이버/코덱 오류인지 래퍼 오류인지 구분합니다.
4. **패킷/프레임 루프의 모든 `continue`·`break`·`catch` 분기**에서 `av_packet_unref()` / `av_frame_unref()` 누락을 확인합니다.
5. **EOF 플러시(`avcodec_send_packet(nullptr)`, `av_buffersrc_add_frame_flags(nullptr)`)** 호출 여부를 점검합니다.
