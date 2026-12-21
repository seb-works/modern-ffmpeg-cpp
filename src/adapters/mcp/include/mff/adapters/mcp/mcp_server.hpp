#pragma once

#include <filesystem>
#include <istream>
#include <ostream>
#include <string>
#include <vector>

namespace mff::adapters::mcp {

struct McpServerOptions {
    // Optional sandbox allowlist (--allow-dir, repeatable).
    // When empty, preserves backward-compatible unrestricted behavior.
    // When non-empty, all tool uri / output_dir / output_path arguments must resolve
    // inside at least one allowed directory (network URLs are also blocked in sandbox mode).
    std::vector<std::filesystem::path> allowed_dirs;
};

// Pure C++20 single-binary MCP server (JSON-RPC 2.0 over stdio).
// Exposes Clean Architecture media use cases (probe_media, extract_keyframes, extract_audio_wav)
// directly to AI agents (Antigravity, Claude Desktop, Cursor, VS Code) without Python or Node.js.
class McpStdioServer {
public:
    McpStdioServer() = default;
    explicit McpStdioServer(McpServerOptions options);

    void run(std::istream& in, std::ostream& out);

    // Process one JSON-RPC line; returns empty string for notifications (no response required).
    std::string handle_line(const std::string& line);

    const McpServerOptions& options() const noexcept { return options_; }

private:
    McpServerOptions options_;
};

}  // namespace mff::adapters::mcp
