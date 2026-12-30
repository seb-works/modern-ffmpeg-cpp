# Example 10d: `10d_timeline_inspect`

> Prev: [`10c_encode_mux`](../10c_encode_mux/README.md) · Next: [`10e_decode_seek_bench`](../10e_decode_seek_bench/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md)

Fast **packet, GOP, bitrate timeline & side-data inspector** built on exact integer timestamps (`int64_t` PTS/DTS + `Rational` `time_base`) with **zero decode overhead**, exporting structured JSON (`schema_version: "1.0"`), packet/GOP CSV files, and exposed to AI agents via the native MCP **`inspect_timeline`** tool.

---

## Part A — English

![Packet, GOP, bitrate timeline and stream side-data inspection diagram showing av_read_frame demux-only packet scan, GOP/VFR/B-frame aggregation, DisplayMatrix/HDR10 side-data extraction, pure C++20 TimelineReport, and JSON/CSV/MCP inspect_timeline outputs](../../docs/assets/diagrams/timeline-gop-inspect.svg)

### What You Will Learn
- Inspecting exact integer `AVPacket::pts`, `dts`, `duration`, `AV_PKT_FLAG_KEY`, and `AVStream::time_base` directly at the demuxer level (`av_read_frame`) without paying video decoding CPU cost.
- Grouping packets into GOPs to compute **min/avg/max GOP length**, **per-GOP bitrate spikes (`peak_gop_bitrate_kbps`)**, **DTS monotonicity**, **B-frame reordering (`pts != dts`)**, and **VFR detection**.
- Parsing stream `codecpar->coded_side_data` and packet side data (`AV_PKT_DATA_DISPLAYMATRIX` rotation, `AV_PKT_DATA_MASTERING_DISPLAY_METADATA`, `AV_PKT_DATA_CONTENT_LIGHT_LEVEL`) with zero deprecated APIs.

### Build & Run
```powershell
# Windows (MSVC) — works with zero external media files via --synthetic!
.\build.bat 10d_timeline_inspect
.\build\examples\10d_timeline_inspect\10d_timeline_inspect.exe --synthetic --json
.\build\examples\10d_timeline_inspect\10d_timeline_inspect.exe sample_test.mp4 --csv .\packets.csv --gop-csv .\gops.csv
```
```bash
# Linux / macOS
cmake --build build --target 10d_timeline_inspect
./build/examples/10d_timeline_inspect/10d_timeline_inspect --synthetic --json
./build/examples/10d_timeline_inspect/10d_timeline_inspect sample_test.mp4 --csv packets.csv --gop-csv gops.csv
```

### Where to Read the FFmpeg Code
1. CLI & packet/GOP CSV exporters: [`main.cpp`](./main.cpp)
2. Pure C++20 `TimelineReport` domain model & JSON serializer: [`src/domain/include/mff/domain/timeline_report.hpp`](../../src/domain/include/mff/domain/timeline_report.hpp)
3. Exact integer `Timestamp` & `Rational` model: [`src/domain/include/mff/domain/timestamp.hpp`](../../src/domain/include/mff/domain/timestamp.hpp)
4. Demux-only packet/GOP/side-data inspector: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_timeline_inspector.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_timeline_inspector.hpp) · [`src/adapters/ffmpeg/src/ffmpeg_timeline_inspector.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_timeline_inspector.cpp)
5. MCP `inspect_timeline` tool wiring (with `--allow-dir` sandbox): [`src/adapters/mcp/src/mcp_server.cpp`](../../src/adapters/mcp/src/mcp_server.cpp)

### Common Pitfalls
- **Reading deprecated `AVStream::side_data`**: FFmpeg 7/8+ uses `AVStream::codecpar->coded_side_data` (`nb_coded_side_data`).
- **Assuming `PTS == DTS`**: Streams with B-frames have `PTS != DTS` and non-monotonic packet PTS order while DTS remains monotonically non-decreasing.

---

## Part B — 한국어

![av_read_frame 디먹스 전용 패킷 스캔, GOP·비트레이트·VFR·B프레임 집계, DisplayMatrix·HDR10 사이드데이터 추출, 순수 C++20 TimelineReport 및 JSON·CSV·MCP inspect_timeline 출력 다이어그램](../../docs/assets/diagrams/timeline-gop-inspect.svg)

### 이 예제에서 배우는 것
- 비디오 디코딩 CPU 비용 없이 디먹서(`av_read_frame`) 단계에서 정수 `AVPacket::pts`/`dts`/`duration`/`AV_PKT_FLAG_KEY`와 `AVStream::time_base`를 고속으로 스캔하는 방법.
- 키프레임 기준으로 패킷을 GOP 단위로 묶어 **최소/평균/최대 GOP 길이**, **GOP별 피크 비트레이트(`peak_gop_bitrate_kbps`)**, **DTS 단조성**, **B-프레임(`pts != dts`)**, **VFR 여부**를 분석하는 방법.
- Deprecated API 없이 `codecpar->coded_side_data`에서 회전 행렬(`AV_PKT_DATA_DISPLAYMATRIX`), HDR10 마스터링 디스플레이, MaxCLL/MaxFALL 사이드데이터를 파싱하고 MCP `inspect_timeline`으로 노출하는 패턴.

### 빌드 및 실행
```powershell
# Windows (MSVC) — --synthetic으로 외부 영상 없이 즉시 60프레임 GOP=15 타임라인 검사!
.\build.bat 10d_timeline_inspect
.\build\examples\10d_timeline_inspect\10d_timeline_inspect.exe --synthetic --json
.\build\examples\10d_timeline_inspect\10d_timeline_inspect.exe sample_test.mp4 --csv .\packets.csv --gop-csv .\gops.csv
```
```bash
# Linux / macOS
cmake --build build --target 10d_timeline_inspect
./build/examples/10d_timeline_inspect/10d_timeline_inspect --synthetic --json
./build/examples/10d_timeline_inspect/10d_timeline_inspect sample_test.mp4 --csv packets.csv --gop-csv gops.csv
```

### FFmpeg 핵심 코드 위치
1. CLI 및 패킷/GOP CSV 저장기: [`main.cpp`](./main.cpp)
2. 순수 C++20 `TimelineReport` 도메인 모델 & JSON 직렬화: [`src/domain/include/mff/domain/timeline_report.hpp`](../../src/domain/include/mff/domain/timeline_report.hpp)
3. 정수 `Timestamp`·`Rational` 모델: [`src/domain/include/mff/domain/timestamp.hpp`](../../src/domain/include/mff/domain/timestamp.hpp)
4. 디먹스 전용 타임라인·사이드데이터 분석 어댑터: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_timeline_inspector.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_timeline_inspector.hpp) · [`src/adapters/ffmpeg/src/ffmpeg_timeline_inspector.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_timeline_inspector.cpp)
5. MCP `inspect_timeline` 도구 연동: [`src/adapters/mcp/src/mcp_server.cpp`](../../src/adapters/mcp/src/mcp_server.cpp)

### 자주 하는 실수
- **구형 `AVStream::side_data` 사용**: FFmpeg 7/8+에서는 `codecpar->coded_side_data`를 사용해야 합니다.
- **`PTS == DTS`로 가정**: B-프레임이 포함된 스트림은 패킷 PTS가 재정렬되어 DTS와 다르며, DTS 단조성 검사로 손상·불연속 여부를 판별해야 합니다.
