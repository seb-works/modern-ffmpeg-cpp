# Example 10b: `10b_filtergraph_analysis`

> Prev: [`10a_filtergraph_intro`](../10a_filtergraph_intro/README.md) · Next: [`10c_encode_mux`](../10c_encode_mux/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md)

Automated **video & audio quality analysis** using FFmpeg `libavfilter` (`signalstats`, `scdet`, `blackdetect`, `freezedetect`, `silencedetect`, `ebur128`) combined with a pure C++20 **baseline rule-based QC evaluator (`PASS` / `WARN` / `FAIL`, JSON `schema_version: "1.0"`)**, optional per-frame **CSV export**, and the **`analyze_video_quality` MCP tool**.

---

## Part A — English

![libavfilter video and audio quality analysis diagram showing signalstats, scdet, blackdetect, freezedetect, silencedetect, and ebur128 feeding the pure C++20 evaluate_baseline_qc PASS/WARN/FAIL evaluator for CLI JSON, CSV, and MCP analyze_video_quality](../../docs/assets/diagrams/quality-analysis-pipeline.svg)

### What You Will Learn
- Reading per-frame metadata (`AVFrame::metadata` via `av_dict_get`) emitted by `libavfilter` analysis filters:
  - **Video**: `signalstats=stat=brng` (`YAVG`, `YMIN`, `YMAX`, `SATAVG`, `BRNG`), `scdet` (scene cuts), `blackdetect` (`lavfi.black_start`/`black_end`), `freezedetect` (`lavfi.freezedetect.freeze_start`/`freeze_end`).
  - **Audio**: `silencedetect` (`lavfi.silence_start`/`silence_end`), `ebur128=metadata=1:peak=true` (`lavfi.r128.I`, `LRA`, `true_peak` → dBTP).
- Keeping **QC rule evaluation completely decoupled** from FFmpeg in pure C++20 (`mff/domain/quality_report.hpp` — zero FFmpeg headers, 100% unit-testable).
- Exporting both structured baseline QC JSON (`--json`, also exposed via MCP `analyze_video_quality`) and per-frame time-series CSV (`--csv`).

### Build & Run
```powershell
# Windows (MSVC) — works immediately with --synthetic (2s clip with 0.5s black+silence + 1.5s color bars+tone)!
.\build.bat 10b_filtergraph_analysis
.\build\examples\10b_filtergraph_analysis\10b_filtergraph_analysis.exe --synthetic --json
.\build\examples\10b_filtergraph_analysis\10b_filtergraph_analysis.exe sample_test.mp4 --max-sec 30 --csv .\qc_frames.csv
```
```bash
# Linux / macOS
cmake --build build --target 10b_filtergraph_analysis
./build/examples/10b_filtergraph_analysis/10b_filtergraph_analysis --synthetic --json
./build/examples/10b_filtergraph_analysis/10b_filtergraph_analysis sample_test.mp4 --max-sec 30 --csv ./qc_frames.csv
```

### Where to Read the FFmpeg Code
1. CLI & CSV writer: [`main.cpp`](./main.cpp)
2. Pure C++20 QC data model, baseline `PASS`/`WARN`/`FAIL` evaluator & JSON serializer: [`src/domain/include/mff/domain/quality_report.hpp`](../../src/domain/include/mff/domain/quality_report.hpp)
3. `libavfilter` video + audio analysis adapter (`signalstats`, `scdet`, `blackdetect`, `freezedetect`, `silencedetect`, `ebur128`): [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_quality_analyzer.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_quality_analyzer.hpp) · [`src/adapters/ffmpeg/src/ffmpeg_quality_analyzer.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_quality_analyzer.cpp)
4. Reusable RAII `VideoFilterGraph`: [`src/adapters/ffmpeg/src/video_filter_graph.cpp`](../../src/adapters/ffmpeg/src/video_filter_graph.cpp)
5. MCP `analyze_video_quality` tool wiring (with `--allow-dir` sandbox): [`src/adapters/mcp/src/mcp_server.cpp`](../../src/adapters/mcp/src/mcp_server.cpp)

### Common Pitfalls
- **Forgetting `metadata=1` on `ebur128`**: Without `ebur128=metadata=1:peak=true`, `ebur128` only prints summary logs and does **not** attach `lavfi.r128.*` keys to `AVFrame::metadata`.
- **Treating `lavfi.r128.true_peak` as dBTP directly**: FFmpeg emits `lavfi.r128.true_peak` as linear amplitude; convert via `20 * log10(val)` for dBTP.
- **Unclosed segments at EOF**: If a black/freeze/silence region continues to the end of the clip, close the open segment at `duration_sec` during finalization.

---

## Part B — 한국어

![signalstats·scdet·blackdetect·freezedetect 비디오 그래프와 silencedetect·ebur128 오디오 그래프가 순수 C++20 evaluate_baseline_qc PASS/WARN/FAIL 평가기로 합류해 CLI JSON·CSV·MCP analyze_video_quality로 출력되는 다이어그램](../../docs/assets/diagrams/quality-analysis-pipeline.svg)

### 이 예제에서 배우는 것
- `libavfilter` 분석 필터가 `AVFrame::metadata`(`av_dict_get`)에 기록하는 프레임 단위 품질 지표 수집:
  - **비디오**: `signalstats=stat=brng` (휘도·채도·방송범위 이탈률), `scdet` (장면 전환), `blackdetect` (블랙 구간), `freezedetect` (정지 화면 구간).
  - **오디오**: `silencedetect` (무음 구간), `ebur128=metadata=1:peak=true` (통합 라우드니스 LUFS, LRA, True Peak dBTP).
- FFmpeg 헤더가 전혀 없는 순수 C++20 도메인 계층([`quality_report.hpp`](../../src/domain/include/mff/domain/quality_report.hpp))에서 기본 규칙 기반 `PASS`/`WARN`/`FAIL` QC 판정(`schema_version: "1.0"`)을 수행하는 클린 아키텍처 패턴.
- CLI `--json` / 프레임별 `--csv` 내보내기 및 `mff-mcp-server`의 `analyze_video_quality` 도구 연동.

### 빌드 및 실행
```powershell
# Windows (MSVC) — --synthetic으로 외부 영상 없이 블랙·무음·장면전환·라우드니스 검출 즉시 체험!
.\build.bat 10b_filtergraph_analysis
.\build\examples\10b_filtergraph_analysis\10b_filtergraph_analysis.exe --synthetic --json
.\build\examples\10b_filtergraph_analysis\10b_filtergraph_analysis.exe sample_test.mp4 --max-sec 30 --csv .\qc_frames.csv
```
```bash
# Linux / macOS
cmake --build build --target 10b_filtergraph_analysis
./build/examples/10b_filtergraph_analysis/10b_filtergraph_analysis --synthetic --json
./build/examples/10b_filtergraph_analysis/10b_filtergraph_analysis sample_test.mp4 --max-sec 30 --csv ./qc_frames.csv
```

### FFmpeg 핵심 코드 위치
1. CLI 및 프레임별 CSV 저장: [`main.cpp`](./main.cpp)
2. 순수 C++20 QC 모델·기본 `PASS`/`WARN`/`FAIL` 평가기·JSON 직렬화: [`src/domain/include/mff/domain/quality_report.hpp`](../../src/domain/include/mff/domain/quality_report.hpp)
3. `libavfilter` 비디오/오디오 분석 어댑터: [`src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_quality_analyzer.hpp`](../../src/adapters/ffmpeg/include/mff/adapters/ffmpeg/ffmpeg_quality_analyzer.hpp) · [`src/adapters/ffmpeg/src/ffmpeg_quality_analyzer.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_quality_analyzer.cpp)
4. 재사용형 RAII `VideoFilterGraph`: [`src/adapters/ffmpeg/src/video_filter_graph.cpp`](../../src/adapters/ffmpeg/src/video_filter_graph.cpp)
5. MCP `analyze_video_quality` 도구 연동: [`src/adapters/mcp/src/mcp_server.cpp`](../../src/adapters/mcp/src/mcp_server.cpp)

### 자주 하는 실수
- **`ebur128`에 `metadata=1` 누락**: `ebur128=metadata=1:peak=true`를 지정하지 않으면 프레임 `AVFrame::metadata`에 `lavfi.r128.*` 키가 붙지 않습니다.
- **`lavfi.r128.true_peak` 단위 혼동**: FFmpeg는 선형 진폭(`0..1+`)을 기록하므로 dBTP로 보려면 `20 * log10(val)` 변환이 필요합니다.
- **EOF 시점 미종료 구간**: 블랙·프리즈·무음이 파일 끝까지 이어지면 `*_end` 키가 오지 않으므로 종료 시 `duration_sec`으로 닫아 주어야 합니다.
