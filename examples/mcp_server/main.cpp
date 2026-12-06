// Native C++20 MCP Server (JSON-RPC 2.0 over stdio)
// Zero Python / Node.js runtime dependencies — single native executable.

#include "mff/adapters/mcp/mcp_server.hpp"

#include <iostream>

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    mff::adapters::mcp::McpStdioServer server;
    server.run(std::cin, std::cout);
    return 0;
}
