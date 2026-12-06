#pragma once

#include <istream>
#include <ostream>
#include <string>

namespace mff::adapters::mcp {

// Pure C++20 single-binary MCP server (JSON-RPC 2.0 over stdio).
// Exposes Clean Architecture media use cases (probe_media, extract_keyframes, extract_audio_wav)
// directly to AI agents (Antigravity, Claude Desktop, Cursor, VS Code) without Python or Node.js.
class McpStdioServer {
public:
    void run(std::istream& in, std::ostream& out);

    // Process one JSON-RPC line; returns empty string for notifications (no response required).
    std::string handle_line(const std::string& line);
};

}  // namespace mff::adapters::mcp
