# MCP (Model Context Protocol) & `mff-mcp-server` Complete Guide

> **🇰🇷 한국어 완전 가이드 (MCP 개념부터 실전 연동·디버깅·확장까지)는 아래 Part B에 상세히 정리되어 있습니다.**
> Related docs: [DESIGN-AND-IMPLEMENTATION.md](./DESIGN-AND-IMPLEMENTATION.md) · [ARCHITECTURE.md](../ARCHITECTURE.md)

---

## Part A — English Guide

### 1. What Is MCP (Model Context Protocol)?

**MCP (Model Context Protocol)** is an open standard (originally introduced by Anthropic and now widely adopted across Antigravity, Claude Desktop, Cursor, VS Code, and other AI tools) that acts like **"USB-C for AI models."**

Instead of writing custom glue code for every AI app to access local files, databases, or media engines, you build **one MCP server** that exposes standardized **Tools** (executable functions with JSON Schemas). Any MCP-compatible AI Host can immediately discover and invoke those tools.

```text
┌──────────────────────────────────────────────────────────┐
│  AI Host / IDE (Antigravity, Claude Desktop, Cursor...)  │
│  ┌──────────────┐          ┌──────────────────────────┐  │
│  │  LLM Model   │◄────────►│      MCP Client          │  │
│  └──────────────┘          └────────────┬─────────────┘  │
└─────────────────────────────────────────┼────────────────┘
                                          │ stdio (JSON-RPC 2.0, 1 JSON line per message)
                                          ▼
┌──────────────────────────────────────────────────────────┐
│  mff-mcp-server.exe (Single Native C++20 Binary)         │
│  ├── probe_media       ──► ProbeMediaUseCase  (libav*)   │
│  ├── extract_keyframes ──► DecodeVideoUseCase (HWAccel)  │
│  └── extract_audio_wav ──► ExtractAudioUseCase (SwrCtx)  │
└──────────────────────────────────────────────────────────┘
```

#### How `stdio` JSON-RPC 2.0 Works Under the Hood
1. **Handshake (`initialize`)**: The Host spawns `mff-mcp-server` as a child process and sends an `initialize` JSON-RPC request over `stdin`. The server replies with its protocol version, capabilities (`{"tools":{}}`), and server info.
2. **Ready (`notifications/initialized`)**: The Host sends a notification (no `"id"` field). Per JSON-RPC 2.0, the server **must not** emit a response for notifications.
3. **Discovery (`tools/list`)**: The Host asks what tools exist. The server returns each tool's `name`, `description`, and JSON Schema `inputSchema`.
4. **Execution (`tools/call`)**: When the user asks *"Inspect this 4K video and extract 5 keyframes"*, the LLM chooses `probe_media` / `extract_keyframes`, the Host sends `tools/call`, and `mff-mcp-server` runs native C++20 `libav*` code and returns structured JSON results over `stdout`.

> **Golden Rule of `stdio` MCP Servers**: `stdout` is strictly reserved for JSON-RPC messages. Never print debug logs to `stdout` (use `stderr` if logging is needed).

---

### 2. Why a Pure Native C++20 MCP Server Instead of Python/Node?

| Aspect | Typical FFmpeg MCP (Python / Node) | `mff-mcp-server` (Native C++20) |
|---|---|---|
| **Runtime required** | Python 3.x + `uv`/`pip` or Node.js + `npm` | **Zero** — single native executable + official FFmpeg DLLs |
| **Execution method** | Spawns `ffmpeg.exe` / `ffprobe.exe` subprocess via shell strings | Calls `libavformat` / `libavcodec` / `libswscale` / `libswresample` directly in-process |
| **GPU Hardware Acceleration** | Manual CLI flag string building | Automatic cross-platform `D3D11VA`/`CUDA`/`VAAPI`/`VideoToolbox` + SW fallback |
| **Multimodal AI Value** | Slow startup per command | Extracts 4K metadata & keyframes in milliseconds so Multimodal LLMs can inspect huge videos without uploading gigabytes |

---

### 3. Build & Register `mff-mcp-server` in AI Clients

#### Step 1: Build
```powershell
# Windows (first run .\scripts\setup-deps.ps1 if FFmpeg DLLs are not set up yet)
.\build.bat mff-mcp-server
```
Executable location (Windows):
`<path-to-repo>/build/examples/mcp_server/mff-mcp-server.exe`

*(Required FFmpeg `.dll` files are automatically copied into the same folder so the binary runs standalone without global PATH edits.)*

#### Step 2: Register in Your AI Host

- **Antigravity** (`C:\Users\<user>\.gemini\config\mcp_config.json` or `~/.gemini/config/mcp_config.json`):
```json
{
  "mcpServers": {
    "modern-ffmpeg": {
      "command": "C:/path/to/modern-ffmpeg-cpp/build/examples/mcp_server/mff-mcp-server.exe",
      "args": [
        "--allow-dir",
        "C:/path/to/your/media-workspace"
      ]
    }
  }
}
```

> **Security Tip (`--allow-dir`, recommended)**: Pass `--allow-dir <PATH>` (repeatable for multiple folders) to restrict `uri`, `output_dir`, and `output_path` strictly inside those directories (blocks `../` traversal and network URLs). Omitting `--allow-dir` preserves backward-compatible unrestricted access.

- **Claude Desktop** (`%APPDATA%\Claude\claude_desktop_config.json` on Windows / `~/Library/Application Support/Claude/claude_desktop_config.json` on macOS):
  Uses the exact same `mcpServers` JSON block above.

- **Cursor** (`.cursor/mcp.json`) / **VS Code** (`.vscode/mcp.json`):
  Add the same `command` entry under `mcpServers` (or `servers` in VS Code).

> **Windows Tip**: Always use forward slashes `/` (or escaped `\\`) in JSON paths.

---

### 4. Exposed Tools Reference (`v0.1.1`)

#### Tool 1: `probe_media`
- **Arguments**: `uri` *(string, required)* — local media path or stream URL
- **Returns**: JSON with `format`, `duration_sec`, `bitrate`, and every stream's `type`, `codec`, `width`, `height`, `pix_fmt`, `fps`, `sample_rate`, `channels`, `channel_layout`.

#### Tool 2: `extract_keyframes`
- **Arguments**:
  - `uri` *(string, required)*
  - `output_dir` *(string, optional, default `"mff_keyframes"`)*
  - `timestamps_sec` *(number[], optional)* — explicit seek timestamps in seconds, e.g. `[10, 20, 30]`
  - `start_sec` *(number, optional, default `0`)* — range/interval start time in seconds
  - `end_sec` *(number, optional, default `0` = end of video)* — range/interval end time in seconds
  - `interval_sec` *(number, optional)* — extract one frame every N seconds across `[start_sec, end_sec]`
  - `even_spread` *(boolean, optional, default `false`)* — evenly sample `max_frames` across the video or `[start_sec, end_sec]`
  - `max_frames` *(integer, optional, 1–30, default `5`)*
  - `keyframes_only` *(boolean, optional, default `true`)* — `true` for ultra-fast keyframe decode, `false` for frame-accurate PTS decode
  - `max_width` *(integer, optional, default `0` = original)* — optional aspect-preserving downscale width in pixels (e.g. `1280` or `640` for 4K AI analysis)
  - `hw_accel` *(string, optional: `"auto"`, `"d3d11va"`, `"cuda"`, `"vaapi"`, `"videotoolbox"`, `"none"`, default `"auto"`)*
- **Validation**: Negative timestamps, inverted ranges (`end_sec < start_sec`), out-of-duration seeks, and invalid types return clean MCP `isError: true` responses without crashing.
- **Returns**: JSON with `backend` (e.g. `"HW (d3d11va)"`), `used_hw_accel`, `width`, `height`, `frames`, `elapsed_ms`, and absolute PNG `files[]` paths.

#### Tool 3: `extract_audio_wav`
- **Arguments**:
  - `uri` *(string, required)*
  - `output_path` *(string, optional, default `"mff_audio.wav"`)*
  - `sample_rate` *(integer, optional, 8000–192000, default `16000`)*
  - `channels` *(integer, optional, `1` or `2`, default `1`)*
  - `start_sec` *(number, optional, default `0`)* — seek start position in seconds
  - `max_seconds` *(number, optional, `0` = full stream)* — duration limit in seconds from `start_sec`
  - `stream_index` *(integer, optional, `-1` = auto best stream)* — explicit audio stream index
- **Returns**: JSON with `output_wav`, `codec`, `start_sec`, `output_sample_rate`, `output_channels`, `duration_sec`, `pcm_bytes`, `elapsed_ms`.

---

### 5. Manual Testing & Debugging from Terminal

You can test `mff-mcp-server` directly without any AI client by piping JSON-RPC lines:

```powershell
@(
  '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2024-11-05"}}',
  '{"jsonrpc":"2.0","method":"notifications/initialized"}',
  '{"jsonrpc":"2.0","id":2,"method":"tools/list","params":{}}',
  '{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"extract_keyframes","arguments":{"uri":"C:/path/to/video.mp4","output_dir":"./mcp_ts","timestamps_sec":[10,20,30],"max_width":1280,"hw_accel":"auto"}}}'
) -join "`n" | .\build\examples\mcp_server\mff-mcp-server.exe
```

---

## Part B — 한국어 완전 가이드 (MCP 개념 · 실전 활용 · 확장)

### 1. MCP (Model Context Protocol)란 무엇인가?

**MCP**는 AI 모델(LLM)이 외부 프로그램·로컬 파일·데이터베이스·미디어 엔진과 통신하는 방식을 통일한 **개방형 표준 프로토콜**입니다. 쉽게 말해 **"AI 에이전트를 위한 USB-C 표준 포트"**입니다.

- **예전 방식**: Claude용 플러그인 따로, Cursor용 스크립트 따로, Antigravity용 도구 따로 매번 연동 코드를 새로 짜야 했습니다.
- **MCP 방식**: 표준 MCP 서버(`mff-mcp-server.exe`)를 **딱 한 번만 만들어 두면**, Antigravity · Claude Desktop · Cursor · VS Code 등 MCP를 지원하는 모든 AI 앱에서 설정 파일 3줄만으로 즉시 도구를 인식하고 호출할 수 있습니다.

#### `stdio` MCP의 실제 동작 4단계
1. **실행 및 핸드셰이크 (`initialize`)**: AI 앱(Host)이 `mff-mcp-server.exe`를 백그라운드 자식 프로세스로 실행하고, 표준 입력(`stdin`)으로 `initialize` JSON을 보냅니다. 서버는 지원하는 기능(`tools`)과 버전을 `stdout`으로 답합니다.
2. **초기화 완료 알림 (`notifications/initialized`)**: `"id"`가 없는 알림 메시지로, 서버는 응답을 출력하지 않고 대기합니다.
3. **도구 목록 탐색 (`tools/list`)**: AI가 *"네가 할 수 있는 일이 뭐야?"*라고 물으면, 서버가 `probe_media`, `extract_keyframes`, `extract_audio_wav`의 이름·설명·입력 스키마(JSON Schema)를 알려줍니다.
4. **도구 호출 (`tools/call`)**: 사용자가 자연어로 영상 작업을 시키면, LLM이 알맞은 도구를 골라 인자를 채워 호출하고, `mff-mcp-server.exe`가 네이티브 C++ FFmpeg로 초고속 처리한 결과를 JSON으로 돌려줍니다.

---

### 2. 왜 `mff-mcp-server`가 멀티모달 AI 시대에 강력한가?

1. **Python / Node.js 설치 불필요**: 기존 FFmpeg MCP들은 대부분 Python이나 Node.js 환경 세팅 후 `ffmpeg.exe`를 외부 쉘로 실행합니다. 반면 `mff-mcp-server.exe`는 **단일 네이티브 C++20 바이너리**가 `libav*` DLL을 프로세스 내부에서 직접 호출합니다.
2. **대용량 4K 영상 분석의 핵심 병목 해결**:
   - 멀티모달 AI(Gemini, Claude, GPT)는 5GB짜리 4K 영상을 통째로 업로드하거나 토큰으로 처리하기 어렵습니다.
   - `mff-mcp-server`를 연결해 두면:
     - AI가 `probe_media`로 해상도·코덱·길이를 0.05초 만에 파악하고,
     - `extract_keyframes`(GPU 하드웨어 디코딩 `D3D11VA`/`CUDA` 자동 가속!)로 대표 키프레임 3~5장만 PNG로 뽑아 시각적으로 장면을 이해하며,
     - `extract_audio_wav`로 16kHz Mono WAV를 뽑아 음성 AI(`whisper.cpp` 등)에 바로 넘길 수 있습니다!

---

### 3. 실제 AI 에이전트에서 이렇게 활용해 보세요 (프롬프트 예시 5선)

`mcp_config.json`에 `mff-mcp-server.exe`를 등록한 뒤, AI 채팅창에 자연어로 그대로 말하면 됩니다:

1. **영상 스펙 정밀 점검**:
   > *"D:/videos/sample_4k.mp4 파일의 코덱, 해상도, FPS, 오디오 트랙 구성을 분석해서 표로 정리해 줘."* → AI가 `probe_media` 자동 호출
2. **대용량 영상 특정 시점 내용 빠른 파악 (멀티모달 조합, `v0.1.1`)**:
   > *"이 4K 영상에서 키프레임 기준으로 10초, 20초, 30초 구간의 이미지를 가로 1280px PNG로 추출한 뒤, 직접 읽어서 영상이 어떤 내용인지 요약해 줘."* → AI가 `extract_keyframes(timestamps_sec: [10, 20, 30], max_width: 1280)` 호출 후 생성된 PNG 이미지를 `read_file`로 확인해 요약!
3. **음성 AI / 자막 전처리 원클릭 (`start_sec` 지원)**:
   > *"이 영상에서 10초부터 60초 구간 오디오만 whisper.cpp 입력 규격(16kHz 모노 WAV)으로 뽑아줘."* → AI가 `extract_audio_wav(start_sec: 10, max_seconds: 60, sample_rate: 16000, channels: 1)` 호출
4. **폴더 내 여러 영상 일괄 검수**:
   > *"D:/videos 폴더의 모든 mp4 파일을 `probe_media`로 검사해서 1080p 미만이나 오디오가 없는 파일만 골라내 줘."*
5. **향후 `v0.3.0` 확장 시 (`analyze_video_quality` 추가 예정)**:
   > *"이 영상에 블랙 프레임 구간이 있는지, 오디오 라우드니스가 유튜브 기준(-14 LUFS)에 맞는지 분석해 줘."*

---

### 4. 등록 및 트러블슈팅 체크리스트

- **Antigravity 등록 위치**: `C:\Users\<사용자명>\.gemini\config\mcp_config.json`
- **경로 표기**: Windows 경로는 반드시 슬래시(`/`) 사용 (`"C:/path/to/modern-ffmpeg-cpp/build/examples/mcp_server/mff-mcp-server.exe"`).
- **보안 권장 (`--allow-dir`)**: `"args": ["--allow-dir", "C:/path/to/media"]`(여러 폴더 반복 지정 가능)를 함께 설정하면 AI 에이전트가 허용 폴더 밖(`../` 경로 탈출 포함)이나 외부 네트워크 URL에 접근하지 못하도록 안전하게 차단합니다.
- **DLL 누락 확인**: `mff-mcp-server.exe`와 같은 폴더(`build/examples/mcp_server/`)에 FFmpeg `.dll` 파일들이 함께 있어야 합니다 (`.\build.bat`이 자동 복사).
- **수동 디버깅**: AI 앱에서 도구가 안 보이면, 상단 Part A의 5번 PowerShell 파이프 명령으로 `mff-mcp-server.exe`가 3줄의 유효한 JSON을 출력하는지 바로 확인할 수 있습니다.

---

### 5. 나만의 커스텀 MCP Tool 추가하기 (개발자 확장법)

클린 아키텍처 덕분에 새 기능을 MCP Tool로 노출하는 것은 매우 단순합니다:
1. `src/domain/`과 `src/application/`에 새 유즈케이스 추가 (예: `v0.3.0`의 `AnalyzeMediaUseCase`).
2. `src/adapters/mcp/src/mcp_server.cpp`에서 딱 2곳만 추가:
   - `build_tools_list_json()`에 새 Tool의 이름·설명·`inputSchema` 등록
   - `call_tool()`에 해당 Tool 분기문 추가 후 유즈케이스 호출 결과를 JSON 문자열로 반환
3. `.\build.bat mff-mcp-server` 재빌드 후 AI 앱에서 MCP 재연결하면 즉시 새 도구가 활성화됩니다!
