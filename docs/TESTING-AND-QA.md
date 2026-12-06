# Testing, Manual QA Procedure & Test Automation (`modern-ffmpeg-cpp`)

> **🇰🇷 한국어 QA 절차·테스트 케이스·자동화 현황 및 로드맵이 포함되어 있습니다.**
> Related docs: [DESIGN-AND-IMPLEMENTATION.md](./DESIGN-AND-IMPLEMENTATION.md) · [MCP-GUIDE.md](./MCP-GUIDE.md)

---

## 1. 빠른 수동 QA 절차 (Windows PowerShell 기준)

### Step 0: 빌드 위치로 이동 & 테스트 영상 변수 지정
```powershell
cd C:\path\to\modern-ffmpeg-cpp

# (필요 시 빌드)
.\build.bat

# 테스트할 로컬 영상 경로 지정 (1080p / 4K / 임의 MP4)
$V1080 = "..\bbb_sunflower_1080p_30fps_normal.mp4"
$V4K   = "..\bbb_sunflower_2160p_30fps_normal.mp4"
```

### Step 1: `01_media_info` (메타데이터 & `--json` 확인)
```powershell
.\build\examples\01_media_info\01_media_info.exe $V1080
.\build\examples\01_media_info\01_media_info.exe $V1080 --json | ConvertFrom-Json
```
- **기대 결과**: 컨테이너 포맷, 길이, 비트레이트, 비디오(해상도/FPS/픽셀 포맷), 오디오(Hz/채널 레이아웃) 정상 출력 + JSON 파싱 성공.

### Step 2: `02a_video_decode_png` (키프레임 5장 PNG 추출)
```powershell
.\build\examples\02a_video_decode_png\02a_video_decode_png.exe $V1080 .\qa_png 5
explorer .\qa_png
```
- **기대 결과**: `qa_png\` 폴더에 5개의 `keyframe_0001_...s.png` 파일이 생성되며, 이미지 뷰어에서 깨짐/색상 반전 없이 정상 표시됨.

### Step 3: `02b_hw_decode` (GPU HWAccel + SW 폴백 & 4K 벤치마크)
```powershell
# 4K HW vs SW 30프레임 비교
.\build\examples\02b_hw_decode\02b_hw_decode.exe $V4K --benchmark --frames 30

# 특정 백엔드(cuda) 강제 지정 + JSON 확인
.\build\examples\02b_hw_decode\02b_hw_decode.exe $V4K --mode cuda --frames 5 --json

# Windows에 없는 백엔드(vaapi) 요청 -> SW 자동 폴백 검증!
.\build\examples\02b_hw_decode\02b_hw_decode.exe $V1080 --mode vaapi --frames 3 --json
```
- **기대 결과**:
  - `auto` → `HW (d3d11va)` (또는 지원 GPU 백엔드) 정상 디코딩
  - `vaapi` (Windows 미지원) → 크래시 없이 `"fell_back_to_sw":true`, `"backend":"SW (cpu)"`로 정상 완료!

### Step 4: `02c_custom_avio` (메모리 버퍼 직접 디코딩)
```powershell
.\build\examples\02c_custom_avio\02c_custom_avio.exe .\test_media\sample.mp4 --frames 4 --save-png .\qa_avio_png
explorer .\qa_avio_png
```
- **기대 결과**: 파일 경로를 FFmpeg에 넘기지 않고 RAM 버퍼에서 직접 디코딩해 PNG 정상 생성.

### Step 5: `03_audio_to_wav` (5.1 다운믹스 & WAV 재생 확인)
```powershell
# 기본 48kHz Stereo WAV (앞 10초)
.\build\examples\03_audio_to_wav\03_audio_to_wav.exe $V1080 .\qa_stereo.wav --max-sec 10

# 5.1 AC3 트랙(stream #2) -> 16kHz Mono WAV (음성 AI 규격)
.\build\examples\03_audio_to_wav\03_audio_to_wav.exe $V1080 .\qa_16k_mono.wav --stream 2 --16k-mono --max-sec 10

# 생성된 WAV 헤더 자체 검증 + 윈도우 기본 플레이어로 소리 직접 확인
.\build\examples\01_media_info\01_media_info.exe .\qa_16k_mono.wav
Start-Process .\qa_stereo.wav
```
- **기대 결과**: 잡음/속도 왜곡 없이 소리 정상 재생, `01_media_info`에서 `16000 Hz, 1 channels, pcm_s16le, 10.00s` 정확히 표시.

### Step 6: `mff-mcp-server.exe` (MCP JSON-RPC 2.0 수동 검증)
```powershell
$vPath = (Resolve-Path $V1080).Path.Replace('\', '/')
@(
  '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2024-11-05"}}',
  '{"jsonrpc":"2.0","method":"notifications/initialized"}',
  '{"jsonrpc":"2.0","id":2,"method":"tools/list","params":{}}',
  ('{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"probe_media","arguments":{"uri":"' + $vPath + '"}}}'),
  ('{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"extract_keyframes","arguments":{"uri":"' + $vPath + '","output_dir":"qa_mcp_png","max_frames":3,"hw_accel":"auto"}}}'),
  ('{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"extract_audio_wav","arguments":{"uri":"' + $vPath + '","output_path":"qa_mcp.wav","sample_rate":16000,"channels":1,"max_seconds":5}}}')
) -join "`n" | .\build\examples\mcp_server\mff-mcp-server.exe
```
- **기대 결과**: 총 **5줄**의 유효한 JSON 응답 출력 (`notifications/initialized`에는 응답 없음!), `isError: false`, `qa_mcp_png\`에 PNG 3장 및 `qa_mcp.wav` 정상 생성.

### Step 7: 테스트 임시 산출물 정리
```powershell
Remove-Item -Recurse -Force .\qa_png, .\qa_avio_png, .\qa_mcp_png, .\qa_stereo.wav, .\qa_16k_mono.wav, .\qa_mcp.wav -ErrorAction SilentlyContinue
```

---

## 2. 상세 테스트 케이스 매트릭스 (`v0.1.0` — 총 18건)

### A. 정상 기능 테스트 (Happy Path)
| ID | 대상 | 입력 조건 | 기대 결과 |
|---|---|---|---|
| **TC-01** | `01_media_info` | 1080p MP4 (H.264 + MP3 + AC3 5.1) | 3개 스트림, 해상도·FPS·채널 레이아웃 정확 출력 |
| **TC-02** | `01_media_info` | 4K MP4 + `--json` | 유효한 JSON, `width=3840`, `height=2160` |
| **TC-03** | `02a_video_decode_png` | 1080p MP4, 기본값 (키프레임 5장) | PNG 5장 생성, 육안 확인 시 색·비율 정상 |
| **TC-04** | `02a_video_decode_png` | `--all-frames` 5장 + `--json` | 연속 프레임 5장 생성, JSON `files[]` 길이 5 |
| **TC-05** | `02b_hw_decode` | 4K MP4, `--mode auto --benchmark --frames 30` | Windows에서 `HW (d3d11va)` & `SW (cpu)` 둘 다 30프레임 완료 |
| **TC-06** | `02b_hw_decode` | 4K MP4, `--mode cuda --frames 5` | NVIDIA GPU 환경에서 `HW (cuda)` 정상 디코딩 |
| **TC-07** | `02c_custom_avio` | `sample.mp4` 메모리 로드 (`MemoryByteStream`) | 경로 없이 RAM에서 4프레임 디코딩 & PNG 저장 정상 |
| **TC-08** | `03_audio_to_wav` | 1080p MP4 기본값 (`48kHz Stereo`, `--max-sec 10`) | 10.00초 스테레오 WAV 생성, 재생 시 정상 오디오 |
| **TC-09** | `03_audio_to_wav` | `--stream 2` (5.1 AC3) + `--16k-mono` + `--max-sec 5` | `16000 Hz, 1ch, pcm_s16le, 160,000 bytes` 정확 일치 |
| **TC-10** | `mff-mcp-server` | `initialize` + `notifications/initialized` + `tools/list` | 응답 정확히 2줄 (notification 무응답), 3개 Tool 스키마 반환 |
| **TC-11** | `mff-mcp-server` | `tools/call`: `probe_media`, `extract_keyframes`, `extract_audio_wav` | 모두 `isError: false`, 실제 PNG/WAV 파일 생성 |

### B. 경계·예외 조건 테스트 (Negative / Edge Cases)
| ID | 대상 | 입력 조건 | 기대 결과 |
|---|---|---|---|
| **TC-12** | 전 CLI 공통 | 인자 없이 실행 | Usage 안내 출력 + 종료코드 `1` (크래시 없음) |
| **TC-13** | `01_media_info` | 존재하지 않는 파일 경로 | `Error: avformat_open_input: ...` 출력 + 종료코드 `1` |
| **TC-14** | `02b_hw_decode` | 현재 OS 미지원 HW 백엔드 (예: Windows에서 `--mode vaapi`) | 크래시 없이 자동 `SW (cpu)` 폴백 + `fell_back_to_sw: true` |
| **TC-15** | `03_audio_to_wav` | 비디오 스트림 인덱스(`--stream 0`) 또는 범위 밖(`--stream 99`) 지정 | 명확한 에러 메시지 + 종료코드 `1` |
| **TC-16** | `mff-mcp-server` | 깨진 JSON 입력 (`{bad json`) | JSON-RPC 에러 `-32700 Parse error` 반환, 서버 프로세스 유지 |
| **TC-17** | `mff-mcp-server` | 미지원 메서드 (`"method":"foo/bar"`, `id:9`) | JSON-RPC 에러 `-32601 Method not found` 반환 |
| **TC-18** | `mff-mcp-server` | `tools/call`에 존재하지 않는 파일 또는 알 수 없는 툴 이름 | `isError: true` + 원인 텍스트 반환, 서버 프로세스 유지 |

---

## 3. 테스트 자동화 현황 & 향후 계획

### A. 현재 구축 완료된 자동화 (가동 중)
1. **GitHub Actions 크로스플랫폼 CI** (`.github/workflows/ci.yml`)
   - 매 푸시/PR마다 **Ubuntu (`ubuntu-latest`) + Windows (`windows-latest`)** 양쪽에서:
     - `node scripts/check-docs.mjs` (문서·링크·보안 검사)
     - 전체 CMake/Ninja 빌드 (컴파일 경고 0 확인)
     - 합성 MP4 생성 → `01_media_info` / `02a_video_decode_png` / `02b_hw_decode` / `02c_custom_avio` / `03_audio_to_wav` / `mff-mcp-server` 자동 스모크 테스트 실행
2. **로컬 Git `pre-push` 자동 게이트** (`scripts/check-docs.mjs` + `.git/hooks/pre-push`)
   - 푸시 전 UTF-8 깨짐, 깨진 상대 링크, 개인 경로/시크릿, 금지 바이너리 트래킹 자동 차단

### B. `v0.1.1`에서 추가할 테스트 자동화 3단계
1. **로컬 원클릭 통합 QA 스크립트 (`scripts/run-qa.ps1`)**
   - 위 **TC-01 ~ TC-18 전체(정상 + 예외/경계 케이스)**를 자동으로 돌리고 `PASS / FAIL` 표와 소요 시간을 한눈에 출력
2. **CMake `CTest` 단위 테스트 (`tests/`)**
   - 외부 미디어 파일 없이 0.1초 만에 도는 순수 단위 테스트:
     - `json_escape` & `MiniJsonParser` (특수문자·유니코드·배열·중첩 객체·잘못된 JSON 예외)
     - `MemoryByteStream` (`read`/`seek`/`EOF`/경계 초과)
     - `WavFileSink` (44바이트 RIFF/WAVE 헤더 바이트 정확성 검증)
     - `McpStdioServer::handle_line()` (프로토콜 오류 코드 `-32700`, `-32601`, notification 무응답, `v0.1.1` 조건 검증)
3. **Linux CI 메모리 누수·UB 자동 검증 (`ASan` / `UBSan`)**
   - Ubuntu CI에 `-fsanitize=address,undefined` 빌드 잡을 추가해 FFmpeg RAII 래퍼와 커스텀 `AVIOContext`의 **메모리 누수 0바이트**를 매 커밋마다 기계적으로 보증
