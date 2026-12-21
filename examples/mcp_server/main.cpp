// Native C++20 MCP Server (JSON-RPC 2.0 over stdio)
// Zero Python / Node.js runtime dependencies — single native executable.

#include "mff/adapters/mcp/mcp_server.hpp"
#include "mff/domain/version.hpp"

#include <iostream>
#include <string>

namespace {

void print_usage() {
    std::cerr << "Usage: mff-mcp-server [--allow-dir <PATH>]... [--version] [--help]\n"
              << "Options:\n"
              << "  --allow-dir <PATH>  Restrict uri/output_dir/output_path to PATH (repeatable; recommended)\n"
              << "  --version           Print version and exit\n"
              << "  --help, -h          Show this help message\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    mff::adapters::mcp::McpServerOptions opts;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--allow-dir") {
            if (i + 1 >= argc) {
                std::cerr << "Error: --allow-dir requires a directory path\n";
                print_usage();
                return 1;
            }
            opts.allowed_dirs.emplace_back(argv[++i]);
        } else if (arg == "--version") {
            std::cout << "modern-ffmpeg-cpp " << mff::domain::kVersion << "\n";
            return 0;
        } else if (arg == "--help" || arg == "-h") {
            print_usage();
            return 0;
        } else {
            std::cerr << "Unknown argument: " << arg << "\n";
            print_usage();
            return 1;
        }
    }

    mff::adapters::mcp::McpStdioServer server(std::move(opts));
    server.run(std::cin, std::cout);
    return 0;
}
