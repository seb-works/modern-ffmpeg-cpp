# Example 02c: `02c_custom_avio`

> Prev: [`02b_hw_decode`](../02b_hw_decode/README.md) · Next: [`03_audio_to_wav`](../03_audio_to_wav/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md)

Decode video directly from an **in-memory byte stream (`IByteStream`)** via FFmpeg's custom **`AVIOContext` (`AVFMT_FLAG_CUSTOM_IO`)** without passing any filesystem path or URL to FFmpeg.

---

## Part A — English

![Custom AVIOContext diagram showing IByteStream wired through noexcept read and AVSEEK_SIZE seek callbacks into AVFormatContext and the 3-step leak-free RAII teardown order](../../docs/assets/diagrams/custom-avio-flow.svg)

### What You Will Learn
- Wiring a domain `IByteStream` (`read`, `seek`, `size`) into `avio_alloc_context()` with `AVSEEK_SIZE` support.
- Preventing C++ exceptions from crossing FFmpeg C frames (`noexcept` + `try/catch` → `AVERROR(EIO)`).
- Proper RAII teardown order when FFmpeg reallocates `avio->buffer` internally.

### Build & Run
```powershell
# Windows (MSVC)
.\build.bat 02c_custom_avio
.\build\examples\02c_custom_avio\02c_custom_avio.exe "sample_test.mp4"
.\build\examples\02c_custom_avio\02c_custom_avio.exe "sample_test.mp4" --save-png .\out_avio_png --json
```
```bash
# Linux / macOS
cmake --build build --target 02c_custom_avio
./build/examples/02c_custom_avio/02c_custom_avio sample_test.mp4 --json
```

### Where to Read the FFmpeg Code
1. Composition root: [`main.cpp`](./main.cpp)
2. Domain byte stream & memory adapter: [`ports.hpp`](../../src/domain/include/mff/domain/ports.hpp) · [`src/adapters/file/src/memory_byte_stream.cpp`](../../src/adapters/file/src/memory_byte_stream.cpp)
3. Actual FFmpeg custom `AVIOContext` callbacks & RAII: [`src/adapters/ffmpeg/src/ffmpeg_avio_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_avio_decoder.cpp)

### Key Takeaways & Common Pitfalls
- **Teardown order matters**: Close `AVFormatContext` **first**, then `av_freep(&avio->buffer)`, then `avio_context_free(&avio)` — FFmpeg may reallocate the buffer pointer internally.
- **Exception safety across C callbacks**: Throwing a C++ exception out of `read_packet`/`seek` into FFmpeg C code is undefined behavior; `ffmpeg_avio_decoder.cpp` catches all exceptions and returns `AVERROR(EIO)`.
- **Support `AVSEEK_SIZE`**: Returning total byte length for `whence == AVSEEK_SIZE` enables accurate MP4 `moov` atom seeking in memory.

---

## Part B — 한국어

![IByteStream을 noexcept read/seek(AVSEEK_SIZE) 콜백으로 AVIOContext와 AVFormatContext에 연결하는 구조 및 3단계 안전한 RAII 해제 순서 다이어그램](../../docs/assets/diagrams/custom-avio-flow.svg)

### 이 예제에서 배우는 것
- 파일 경로 없이 도메인 `IByteStream`(`read`, `seek`, `size`)을 `avio_alloc_context()`(`AVSEEK_SIZE` 지원)에 연결하는 방법.
- C++ 예외가 FFmpeg C 콜백 경계를 넘지 않도록 `noexcept` + `try/catch` → `AVERROR(EIO)`로 차단하는 안전 패턴.
- FFmpeg가 내부적으로 `avio->buffer`를 재할당할 때 누수 없이 해제하는 정확한 RAII 종료 순서.

### 빌드 및 실행 방법
```powershell
# Windows (MSVC)
.\build.bat 02c_custom_avio
.\build\examples\02c_custom_avio\02c_custom_avio.exe "sample_test.mp4" --save-png .\out_avio_png --json
```
```bash
# Linux / macOS
cmake --build build --target 02c_custom_avio
./build/examples/02c_custom_avio/02c_custom_avio sample_test.mp4 --json
```

### 핵심 FFmpeg 구현 코드 바로가기
1. 진입점: [`main.cpp`](./main.cpp)
2. 메모리 스트림 어댑터: [`src/adapters/file/src/memory_byte_stream.cpp`](../../src/adapters/file/src/memory_byte_stream.cpp)
3. 실제 FFmpeg 커스텀 `AVIOContext` 콜백 및 해제 구현: [`src/adapters/ffmpeg/src/ffmpeg_avio_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_avio_decoder.cpp)

### 핵심 포인트 및 자주 겪는 실수
- **종료 순서 엄수**: 반드시 `fmt_ctx`를 먼저 닫고 → `av_freep(&avio->buffer)` → `avio_context_free(&avio)` 순서로 해제해야 합니다.
- **C 콜백 예외 차단**: 사용자 `IByteStream`에서 던진 예외가 FFmpeg C 스택으로 넘어가면 UB이므로 `try/catch`로 감싸 `AVERROR(EIO)`를 반환합니다.
- **`AVSEEK_SIZE` 구현**: MP4 컨테이너의 `moov` 박스 탐색이 정상 동작하려면 `AVSEEK_SIZE` 요청에 전체 크기를 반환해야 합니다.
