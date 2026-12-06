# Native C++20 MCP Server (`mff-mcp-server`)

> **Full Guide (What is MCP, stdio JSON-RPC 2.0 flow, client setup, prompts & custom tools — EN/KR)**: [docs/MCP-GUIDE.md](../../docs/MCP-GUIDE.md)

A **zero-Python, zero-Node.js** single-binary **Model Context Protocol (MCP)** server (`stdio` JSON-RPC 2.0) powered directly by `modern-ffmpeg-cpp`'s Clean Architecture C++20 core (`libavformat`, `libavcodec`, `libswscale`, `libswresample`, GPU HWAccel).

### Exposed MCP Tools (`v0.1.0`)
| Tool | Description |
|---|---|
| `probe_media` | Returns structured container/stream metadata (codec, resolution, FPS, audio channels, bitrate) |
| `extract_keyframes` | Extracts video keyframes as PNG files using GPU HWAccel (`D3D11VA`/`CUDA`/`VAAPI`/`VideoToolbox`) + SW fallback — ideal for Multimodal LLMs inspecting large 4K videos |
| `extract_audio_wav` | Resamples and exports audio as clean RIFF/WAVE PCM (defaults to `16kHz Mono` for speech AI / `whisper.cpp`) |

---

## Build & Register (English)

```powershell
.\build.bat mff-mcp-server
```

Add to your `mcp_config.json` (Antigravity, Claude Desktop, Cursor, or VS Code):
```json
{
  "mcpServers": {
    "modern-ffmpeg": {
      "command": "C:/path/to/modern-ffmpeg-cpp/build/examples/mcp_server/mff-mcp-server.exe"
    }
  }
}
```

---

## 빌드 및 AI 에이전트 등록 방법 (한국어)

```powershell
.\build.bat mff-mcp-server
```

Antigravity / Claude Desktop / Cursor의 `mcp_config.json`에 위 JSON 블록 한 줄만 등록하면 Python이나 Node.js 설치 없이 네이티브 속도로 바로 사용할 수 있습니다.
