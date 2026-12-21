# MCP Bundle (`.mcpb`) Packaging Plan (`modern-ffmpeg-cpp`)

This directory prepares the **MCP Bundle (`.mcpb`, Manifest Spec v0.3)** configuration for one-click installation of `mff-mcp-server` in MCPB-compatible clients (such as Claude Desktop) and `registryType: "mcpb"` registration in the Official MCP Registry (`registry.modelcontextprotocol.io`).

---

## 1. Bundle Archive Layout (`modern-ffmpeg-cpp-vX.Y.Z-win64.mcpb`)

An `.mcpb` file is a standard ZIP archive containing `manifest.json` at the root alongside the compiled binary, dynamically linked FFmpeg LGPL-3.0 DLLs, and mandatory license/compliance notices:

```text
modern-ffmpeg-cpp-v0.2.3-win64.mcpb (ZIP)
├── manifest.json                 # Copied from packaging/mcpb/manifest.json
├── LICENSE-MIT.txt               # Project MIT license (LICENSE)
├── THIRD_PARTY_NOTICES.md        # Full FFmpeg LGPL-3.0 + Corresponding Source + SHA-256 notices
├── licenses/
│   ├── LGPL-3.0.txt              # Verbatim GNU LGPL v3.0 text
│   └── GPL-3.0.txt               # Verbatim GNU GPL v3.0 text (required by LGPL-3.0 §4(b))
└── server/
    ├── mff-mcp-server.exe        # Native C++20 MCP server binary (no SDL3 needed)
    ├── avcodec-62.dll            # Pinned BtbN FFmpeg LGPL-3.0 shared DLLs
    ├── avdevice-62.dll
    ├── avfilter-11.dll
    ├── avformat-62.dll
    ├── avutil-60.dll
    ├── swresample-6.dll
    └── swscale-9.dll
```

> **Note**: `SDL3.dll` is intentionally omitted from the `.mcpb` bundle because `mff-mcp-server.exe` does not link SDL3.

---

## 2. Two-Step Official MCP Registry Strategy

### Phase 1 (Immediate — `v0.2.2`, No Extra Release Needed)
- Root [`server.json`](../../server.json) uses the official **Custom Installation Path** (`websiteUrl` without `packages`/`remotes`, permitted by `official-registry-requirements.md`).
- Can be published immediately for `v0.2.2` via `mcp-publisher login github` and `mcp-publisher publish` so downstream aggregators (such as PulseMCP) index `io.github.seb-works/modern-ffmpeg-cpp` right away.

### Phase 2 (One-Click MCPB Upgrade — Planned for `v0.2.3`)
1. Extend `.github/workflows/release.yml` to build and upload `modern-ffmpeg-cpp-v0.2.3-win64.mcpb` (and compute its SHA-256) alongside the portable Win64 zip.
2. Update root `server.json` to `"version": "0.2.3"` and add the `packages` entry:
   ```json
   "packages": [
     {
       "registryType": "mcpb",
       "identifier": "https://github.com/seb-works/modern-ffmpeg-cpp/releases/download/v0.2.3/modern-ffmpeg-cpp-v0.2.3-win64.mcpb",
       "fileSha256": "<64-hex-sha256-of-uploaded-mcpb>",
       "transport": {
         "type": "stdio"
       }
     }
   ]
   ```
   *(Per `modelcontextprotocol/registry` `mcpb.go`: omit `registryBaseUrl`, ensure the GitHub release asset URL is publicly accessible before publishing, and include `fileSha256`.)*
3. Run `mcp-publisher validate` and `mcp-publisher publish` (or automate via GitHub Actions OIDC).
