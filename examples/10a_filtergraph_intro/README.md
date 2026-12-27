# Example 10a: `10a_filtergraph_intro`

> Prev: [`09_audio_filter_convert`](../09_audio_filter_convert/README.md) · Next: [`10b_filtergraph_analysis`](../10b_filtergraph_analysis/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md)

A step-by-step **complete-beginner introduction to FFmpeg's `libavfilter` video filter graph** (`avfilter_graph_alloc` → `buffer` → `scale`/`format` → `buffersink` → EOF flush) wrapped in a reusable, zero-leak C++20 RAII class (`VideoFilterGraph`).

---

## Part A — English

![libavfilter video filter graph 5-step pipeline diagram showing buffer source, avfilter_graph_parse_ptr with scale and format filters, buffersink drain, linesize-safe consumer, and EOF flush with RAII safety](../../docs/assets/diagrams/video-filtergraph-intro.svg)

### What You Will Learn
- How `libavfilter` connects `buffer` (`buffersrc`) → arbitrary filter expressions (`scale=160:120,format=rgb24`, `hflip`, `transpose`, etc.) → `buffersink` using **zero deprecated APIs**.
- Why **`FilterGraphPtr`** and **`FilterInOutPtr`** prevent leaks even when `avfilter_graph_parse_ptr()` fails on a typo in the filter string (strong exception safety).
- Why CPU filter graphs reject hardware pixel formats (`D3D11`, `CUDA`, `VAAPI`) unless you call `av_hwframe_transfer_data()` first, and why `av_frame_unref()` + `linesize[0]`-safe row copies are mandatory when reading output frames.

### Build & Run
```powershell
# Windows (MSVC) — works with zero external media files via --synthetic!
.\build.bat 10a_filtergraph_intro
.\build\examples\10a_filtergraph_intro\10a_filtergraph_intro.exe --synthetic --filter "scale=160:120,format=rgb24" --json
.\build\examples\10a_filtergraph_intro\10a_filtergraph_intro.exe sample_test.mp4 --filter "scale=320:-2,hflip,format=rgb24" --save-png .\out_fg --json
```
```bash
# Linux / macOS
cmake --build build --target 10a_filtergraph_intro
./build/examples/10a_filtergraph_intro/10a_filtergraph_intro --synthetic --filter "scale=160:120,format=rgb24" --json
./build/examples/10a_filtergraph_intro/10a_filtergraph_intro sample_test.mp4 --filter "scale=320:-2,hflip,format=rgb24" --save-png ./out_fg --json
```

### The 5-Step `libavfilter` Recipe
1. **Allocate graph**: `FilterGraphPtr graph(avfilter_graph_alloc())`.
2. **Create `buffer` source & `buffersink`**: Pass exact `video_size`, `pix_fmt`, `time_base`, and `pixel_aspect` to `buffer`.
3. **Parse & link filter chain**: Wire `AVFilterInOut` endpoints (`"in"` / `"out"`), call `avfilter_graph_parse_ptr()`, then `avfilter_graph_config()`.
4. **Push & drain loop**: Push each decoded `AVFrame*` with `av_buffersrc_add_frame_flags(..., AV_BUFFERSRC_FLAG_KEEP_REF)` and loop `av_buffersink_get_frame()` until `AVERROR(EAGAIN)`.
5. **Flush EOF**: Push `nullptr` into `buffersrc` and drain remaining frames so temporal filters (such as `fps`, `scdet`, or `freezedetect`) emit their tail frames.

### Where to Read the FFmpeg Code
1. Beginner CLI + synthetic 320×240 BT.709 color-bar generator + linesize-safe PNG export: [`main.cpp`](./main.cpp)
2. Reusable RAII `VideoFilterGraph` header: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/video_filter_graph.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/video_filter_graph.hpp)
3. 5-step `libavfilter` implementation with strong exception safety: [`src/adapters/ffmpeg/src/video_filter_graph.cpp`](../../src/adapters/ffmpeg/src/video_filter_graph.cpp)
4. RAII `FilterGraphPtr` & `FilterInOutPtr` deleters: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp)
5. Automated unit tests (scaling, format conversion, EOF drain, HW-format rejection, invalid filter rejection): [`tests/unit_tests.cpp`](../../tests/unit_tests.cpp)

### Common Pitfalls
- **Leaking `AVFilterInOut*` on parse error**: `avfilter_graph_parse_ptr()` mutates the `inputs`/`outputs` pointers in-place; wrap them back into `FilterInOutPtr` right after the call so both success and error paths free every node cleanly.
- **Forgetting `AV_BUFFERSRC_FLAG_KEEP_REF`**: Without it, `buffersrc` steals your frame's buffer reference, causing unexpected empty frames if your caller reuses or inspects the input `AVFrame`.

---

## Part B — 한국어

![buffer 입력, scale·format 필터를 연결하는 avfilter_graph_parse_ptr, buffersink 드레인, linesize 안전 출력, RAII EOF 플러시를 보여주는 libavfilter 비디오 필터 그래프 5단계 다이어그램](../../docs/assets/diagrams/video-filtergraph-intro.svg)

### 이 예제에서 배우는 것
- Deprecated API 없이 `libavfilter`의 핵심 5단계(`avfilter_graph_alloc` → `buffer` → `scale`/`format` 파싱 → `buffersink` → EOF 플러시)를 재사용형 C++20 RAII 클래스 [`VideoFilterGraph`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/video_filter_graph.hpp)로 구성하는 방법
- 필터 문자열 오타로 `avfilter_graph_parse_ptr()`가 실패하더라도 `FilterGraphPtr`·`FilterInOutPtr` 덕분에 메모리 누수가 0건인 강한 예외 안전성 패턴
- GPU 하드웨어 프레임(`D3D11`/`CUDA`/`VAAPI`)은 CPU `buffer` 소스에 바로 넣을 수 없다는 제약과, 출력 프레임에서 `av_frame_unref()` 및 `linesize[0]` 행 단위 복사가 필수인 이유

### 빌드 및 실행
```powershell
# Windows (MSVC) — --synthetic 옵션으로 외부 영상 파일 없이 즉시 실행 가능
.\build.bat 10a_filtergraph_intro
.\build\examples\10a_filtergraph_intro\10a_filtergraph_intro.exe --synthetic --filter "scale=160:120,format=rgb24" --json
.\build\examples\10a_filtergraph_intro\10a_filtergraph_intro.exe sample_test.mp4 --filter "scale=320:-2,hflip,format=rgb24" --save-png .\out_fg --json
```
```bash
# Linux / macOS
cmake --build build --target 10a_filtergraph_intro
./build/examples/10a_filtergraph_intro/10a_filtergraph_intro --synthetic --filter "scale=160:120,format=rgb24" --json
./build/examples/10a_filtergraph_intro/10a_filtergraph_intro sample_test.mp4 --filter "scale=320:-2,hflip,format=rgb24" --save-png ./out_fg --json
```

### FFmpeg 핵심 코드 위치
1. CLI, 합성 320×240 BT.709 컬러바 생성기 및 `linesize` 안전 PNG 저장: [`main.cpp`](./main.cpp)
2. 재사용형 RAII `VideoFilterGraph` 헤더: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/video_filter_graph.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/video_filter_graph.hpp)
3. 5단계 `libavfilter` 구현: [`src/adapters/ffmpeg/src/video_filter_graph.cpp`](../../src/adapters/ffmpeg/src/video_filter_graph.cpp)
4. RAII `FilterGraphPtr` / `FilterInOutPtr` 딜리터: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_raii.hpp)
5. 단위 테스트: [`tests/unit_tests.cpp`](../../tests/unit_tests.cpp)

### 자주 하는 실수
- **파싱 실패 시 `AVFilterInOut*` 누수**: `avfilter_graph_parse_ptr()`는 포인터를 제자리에서 수정하므로, 반환 직후 반드시 `FilterInOutPtr`에 다시 소유권을 돌려주어야 성공·실패 어느 경로에서도 누수가 발생하지 않습니다.
- **`AV_BUFFERSRC_FLAG_KEEP_REF` 누락**: 이 플래그를 빼면 `buffersrc`가 호출자의 `AVFrame` 참조를 가져가 버려, 이후 입력 프레임을 재사용할 때 예기치 않은 빈 버퍼 버그가 생길 수 있습니다.
