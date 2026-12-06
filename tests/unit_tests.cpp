// Pure C++20 CTest unit test suite for modern-ffmpeg-cpp (zero external test framework deps)

#include "mff/adapters/file/memory_byte_stream.hpp"
#include "mff/adapters/file/wav_file_sink.hpp"
#include "mff/adapters/mcp/mcp_server.hpp"
#include "mff/domain/json_util.hpp"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void expect(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "[FAIL] line " << line << ": " << expr << "\n";
        ++g_failures;
    }
}

#define EXPECT(expr) expect((expr), #expr, __LINE__)

void test_json_escape() {
    EXPECT(mff::domain::json_escape("hello") == "hello");
    EXPECT(mff::domain::json_escape("a\"b\\c\nd\te") == "a\\\"b\\\\c\\nd\\te");
    EXPECT(mff::domain::json_escape(std::string(1, '\x01')) == "\\u0001");
}

void test_memory_byte_stream() {
    using mff::adapters::file::MemoryByteStream;
    using mff::domain::SeekOrigin;

    MemoryByteStream s({10, 20, 30, 40, 50});
    EXPECT(s.size() == 5);

    std::uint8_t buf[3]{};
    EXPECT(s.read(buf, 3) == 3);
    EXPECT(buf[0] == 10 && buf[1] == 20 && buf[2] == 30);

    EXPECT(s.seek(-1, SeekOrigin::Current) == 2);
    EXPECT(s.read(buf, 3) == 3);
    EXPECT(buf[0] == 30 && buf[1] == 40 && buf[2] == 50);
    EXPECT(s.read(buf, 1) == 0);  // EOF

    EXPECT(s.seek(0, SeekOrigin::Begin) == 0);
    EXPECT(s.seek(-1, SeekOrigin::Begin) == -1);
    EXPECT(s.seek(10, SeekOrigin::Begin) == -1);
    EXPECT(s.seek(0, SeekOrigin::End) == 5);
}

void test_wav_file_sink_header() {
    const auto tmp = std::filesystem::temp_directory_path() / "mff_unit_test_audio.wav";
    std::filesystem::remove(tmp);

    {
        mff::adapters::file::WavFileSink sink(tmp);
        mff::domain::AudioBuffer chunk;
        chunk.sample_rate = 16000;
        chunk.channels = 1;
        chunk.num_samples_per_channel = 4;
        chunk.pcm_s16 = { 0, 1000, -1000, 0 };
        EXPECT(sink.on_audio(chunk));
        sink.finish();
        EXPECT(sink.bytes_written() == 8);
    }

    std::vector<std::uint8_t> bytes;
    {
        std::ifstream ifs(tmp, std::ios::binary);
        bytes.assign((std::istreambuf_iterator<char>(ifs)), {});
    }
    std::filesystem::remove(tmp);

    EXPECT(bytes.size() == 44 + 8);
    EXPECT(std::memcmp(bytes.data(), "RIFF", 4) == 0);
    EXPECT(std::memcmp(bytes.data() + 8, "WAVE", 4) == 0);
    EXPECT(std::memcmp(bytes.data() + 12, "fmt ", 4) == 0);
    EXPECT(std::memcmp(bytes.data() + 36, "data", 4) == 0);

    auto read_u32 = [&](std::size_t off) -> std::uint32_t {
        return static_cast<std::uint32_t>(bytes[off]) |
               (static_cast<std::uint32_t>(bytes[off + 1]) << 8) |
               (static_cast<std::uint32_t>(bytes[off + 2]) << 16) |
               (static_cast<std::uint32_t>(bytes[off + 3]) << 24);
    };
    EXPECT(read_u32(4) == 36 + 8);
    EXPECT(read_u32(24) == 16000);
    EXPECT(read_u32(40) == 8);
}

void test_mcp_protocol_and_validation() {
    mff::adapters::mcp::McpStdioServer server;

    const auto init_resp = server.handle_line(
        R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2024-11-05"}})");
    EXPECT(init_resp.find("\"version\":\"0.1.1\"") != std::string::npos);
    EXPECT(init_resp.find("\"tools\":{}") != std::string::npos);

    // Notification must produce NO response
    EXPECT(server.handle_line(R"({"jsonrpc":"2.0","method":"notifications/initialized"})").empty());

    // Ping
    EXPECT(server.handle_line(R"({"jsonrpc":"2.0","id":2,"method":"ping"})").find("\"result\":{}") != std::string::npos);

    // tools/list includes v0.1.1 flexible parameters
    const auto list_resp = server.handle_line(R"({"jsonrpc":"2.0","id":3,"method":"tools/list","params":{}})");
    EXPECT(list_resp.find("\"timestamps_sec\"") != std::string::npos);
    EXPECT(list_resp.find("\"even_spread\"") != std::string::npos);
    EXPECT(list_resp.find("\"max_width\"") != std::string::npos);
    EXPECT(list_resp.find("\"start_sec\"") != std::string::npos);

    // Parse error (-32700)
    EXPECT(server.handle_line("{bad json").find("-32700") != std::string::npos);

    // Method not found (-32601)
    EXPECT(server.handle_line(R"({"jsonrpc":"2.0","id":4,"method":"unknown/method"})").find("-32601") != std::string::npos);

    // Unknown tool -> isError:true
    EXPECT(server.handle_line(R"({"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"nope","arguments":{}}})")
               .find("\"isError\":true") != std::string::npos);

    // Invalid timestamps_sec type -> isError:true
    EXPECT(server.handle_line(
               R"({"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"extract_keyframes","arguments":{"uri":"a.mp4","timestamps_sec":"not_an_array"}}})")
               .find("\"isError\":true") != std::string::npos);
}

}  // namespace

int main() {
    try {
        test_json_escape();
        test_memory_byte_stream();
        test_wav_file_sink_header();
        test_mcp_protocol_and_validation();
    } catch (const std::exception& ex) {
        std::cerr << "[FATAL] Uncaught exception: " << ex.what() << "\n";
        return 1;
    }

    if (g_failures > 0) {
        std::cerr << "\n[FAIL] " << g_failures << " assertion(s) failed.\n";
        return 1;
    }
    std::cout << "[PASS] All mff_unit_tests passed!\n";
    return 0;
}
