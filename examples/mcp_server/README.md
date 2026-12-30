# Native C++20 MCP Server (`mff-mcp-server`)

> Prev: [`10e_decode_seek_bench`](../10e_decode_seek_bench/README.md) · Learning Path: [TUTORIAL-PATH.md](../../docs/TUTORIAL-PATH.md) · Full MCP Guide: [docs/MCP-GUIDE.md](../../docs/MCP-GUIDE.md)

A **zero-Python, zero-Node.js** single-binary **Model Context Protocol (MCP)** server (`stdio` JSON-RPC 2.0) powered directly by `modern-ffmpeg-cpp`'s Clean Architecture C++20 core (`libavformat`, `libavcodec`, `libswscale`, `libswresample`, GPU HWAccel), listed on the **Official MCP Registry** (`io.github.seb-works/modern-ffmpeg-cpp`) and **Glama**.

---

## Part A — English

### What You Will Learn
- Exposing native C++20 FFmpeg use cases (`probe_media`, `extract_keyframes`, `extract_audio_wav`, `inspect_hw_capabilities`, `diagnose_media`, `analyze_video_quality`, `inspect_timeline`) over `stdio` JSON-RPC 2.0 without Python/Node or subprocess shell calls.
- Sandboxing filesystem access with repeatable `--allow-dir <PATH>` (blocking `../` traversal and network URIs in sandbox mode).
- Hardening JSON parsing (nesting depth limit `64`, RFC 8259 numbers, UTF-16 surrogates).

### Build & Run
```powershell
# Windows (MSVC)
.\build.bat mff-mcp-server
.\build\examples\mcp_server\mff-mcp-server.exe --version
```
```bash
# Linux / macOS
cmake --build build --target mff-mcp-server
./build/examples/mcp_server/mff-mcp-server --version
```

Register in `mcp_config.json` (Antigravity, Claude Desktop, Cursor, or VS Code):
```json
{
  "mcpServers": {
    "modern-ffmpeg": {
      "command": "C:/path/to/modern-ffmpeg-cpp/build/examples/mcp_server/mff-mcp-server.exe",
      "args": ["--allow-dir", "C:/path/to/your/media-workspace"]
    }
  }
}
```

### Where to Read the FFmpeg Code
1. CLI entrypoint (`--allow-dir`, `--version`, `--help`): [`main.cpp`](./main.cpp)
2. MCP `stdio` JSON-RPC 2.0 server & sandbox guard: [`src/adapters/mcp/src/mcp_server.cpp`](../../src/adapters/mcp/src/mcp_server.cpp) · [`mini_json.hpp`](../../src/adapters/mcp/src/mini_json.hpp)
3. Underlying FFmpeg adapters: [`src/adapters/ffmpeg/src/ffmpeg_media_probe.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_media_probe.cpp) · [`ffmpeg_video_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`ffmpeg_audio_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_audio_decoder.cpp)

### Key Takeaways & Common Pitfalls
- **Never write logs to `stdout`**: `stdio` MCP reserves `stdout` strictly for 1-line JSON-RPC 2.0 messages; diagnostics always go to `stderr`.
- **Use `--allow-dir` in local desktops**: Restricts all input/output paths to approved folders and blocks `../` path escapes.

---

## Part B — 한국어

### 이 예제에서 배우는 것
- Python/Node나 `ffmpeg.exe` 서브프로세스 없이 순수 C++20 `libav*` 유즈케이스(`probe_media`, `extract_keyframes`, `extract_audio_wav`, `inspect_hw_capabilities`, `diagnose_media`, `analyze_video_quality`, `inspect_timeline`)를 `stdio` JSON-RPC 2.0 MCP 도구로 노출하는 방법.
- 반복 지정 가능한 `--allow-dir <PATH>`로 로컬 경로 탈출(`../`)과 원치 않는 네트워크 요청을 차단하는 샌드박스 가드.
- 중첩 깊이 제한(`64`)·RFC 8259 숫자·UTF-16 서로게이트를 검증하는 경량 C++ JSON 파서(`mini_json.hpp`).

### 빌드 및 실행 방법
```powershell
# Windows 빌드
.\build.bat mff-mcp-server
.\build\examples\mcp_server\mff-mcp-server.exe --version
```
```bash
# Linux / macOS
cmake --build build --target mff-mcp-server
./build/examples/mcp_server/mff-mcp-server --version
```

Antigravity / Claude Desktop / Cursor의 `mcp_config.json`에 위 JSON 블록(`--allow-dir` 권장)을 등록하면 즉시 연동됩니다. 전체 설정·프롬프트·확장법은 [docs/MCP-GUIDE.md](../../docs/MCP-GUIDE.md)를 참고하세요.

### 핵심 FFmpeg 구현 코드 바로가기
1. CLI 진입점: [`main.cpp`](./main.cpp)
2. MCP `stdio` 서버 및 `--allow-dir` 샌드박스: [`src/adapters/mcp/src/mcp_server.cpp`](../../src/adapters/mcp/src/mcp_server.cpp) · [`mini_json.hpp`](../../src/adapters/mcp/src/mini_json.hpp)
3. 내부 FFmpeg 어댑터: [`src/adapters/ffmpeg/src/ffmpeg_media_probe.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_media_probe.cpp) · [`ffmpeg_video_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_video_decoder.cpp) · [`ffmpeg_audio_decoder.cpp`](../../src/adapters/ffmpeg/src/ffmpeg_audio_decoder.cpp)

### 핵심 포인트 및 자주 겪는 실수
- **`stdout` 출력 금지**: `stdio` MCP에서는 `stdout`이 JSON-RPC 전용이므로 디버그 로그는 반드시 `stderr`로만 출력해야 합니다.
- **로컬 환경 `--allow-dir` 권장**: 허용된 미디어 폴더 밖의 파일 읽기·쓰기를 원천 차단합니다.
