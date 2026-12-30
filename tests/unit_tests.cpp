// Pure C++20 CTest unit test suite for modern-ffmpeg-cpp (zero external test framework deps)

#include "mff/adapters/ffmpeg/ffmpeg_audio_filter.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_avio_decoder.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_benchmark.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_hw_capabilities.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_logging.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_media_probe.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_playback_source.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_quality_analyzer.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_timeline_inspector.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_video_decoder.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_video_encoder.hpp"
#include "mff/adapters/ffmpeg/software_scaler.hpp"
#include "mff/adapters/ffmpeg/video_filter_graph.hpp"
#include "mff/adapters/file/memory_byte_stream.hpp"
#include "mff/adapters/file/wav_file_sink.hpp"
#include "mff/adapters/mcp/mcp_server.hpp"
#include "mff/application/playback_engine.hpp"
#include "mff/domain/clock.hpp"
#include "mff/domain/json_util.hpp"
#include "mff/domain/telemetry.hpp"
#include "mff/domain/timestamp.hpp"
#include "mff/domain/version.hpp"

#include <atomic>
#include <cmath>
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
    EXPECT(init_resp.find(std::string("\"version\":\"") + mff::domain::kVersion + "\"") != std::string::npos);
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

void test_playback_clock() {
    double fake_mono = 100.0;
    mff::domain::PlaybackClock clock([&]() { return fake_mono; });

    EXPECT(std::abs(clock.now_sec() - 0.0) < 1e-6);
    fake_mono += 1.25;
    EXPECT(std::abs(clock.now_sec() - 1.25) < 1e-6);

    clock.set_paused(true);
    EXPECT(clock.is_paused());
    fake_mono += 5.0;
    EXPECT(std::abs(clock.now_sec() - 1.25) < 1e-6);

    clock.set_paused(false);
    EXPECT(!clock.is_paused());
    fake_mono += 0.5;
    EXPECT(std::abs(clock.now_sec() - 1.75) < 1e-6);

    clock.reset(10.0);
    EXPECT(std::abs(clock.now_sec() - 10.0) < 1e-6);
    fake_mono += 0.25;
    EXPECT(std::abs(clock.now_sec() - 10.25) < 1e-6);
}

void test_telemetry_tracker() {
    mff::domain::TelemetryTracker tracker;
    mff::domain::PlaybackTelemetry base;
    base.container_format = "mp4";
    base.video_codec = "h264";
    base.decode_backend = "HW (d3d11va)";
    base.width = 1920;
    base.height = 1080;
    base.source_fps = 30.0;
    tracker.init(base);

    // Feed 11 frames: keyframe at 0 and 10 -> GOP = 10, 10 intervals in 0.5s -> 20 fps
    for (int i = 0; i <= 10; ++i) {
        mff::domain::VideoFrame f;
        f.width = 1920;
        f.height = 1080;
        f.pts_sec = static_cast<double>(i) * 0.05;
        f.is_keyframe = (i == 0 || i == 10);
        f.packet_bytes = 5000;
        f.color.pixel_format = "yuv420p";
        f.color.bit_depth = 8;
        tracker.on_video_frame_presented(f, 10.0 + static_cast<double>(i) * 0.05, f.pts_sec - 0.01, false, true, 0);
    }

    const auto& t = tracker.current();
    EXPECT(t.frames_rendered == 11);
    EXPECT(t.gop_length == 10);
    EXPECT(std::abs(t.render_fps - 20.0) < 0.5);
    EXPECT(t.live_bitrate_kbps > 700.0);
    EXPECT(std::abs(t.av_drift_ms - 10.0) < 0.1);
}

void test_bounded_serial_queue() {
    mff::application::BoundedSerialQueue<int> q(4);
    const auto s1 = q.serial();
    EXPECT(q.push(10, s1));
    EXPECT(q.push(20, s1));
    EXPECT(q.size() == 2);

    // Bump serial flushes stale items
    const auto s2 = q.flush_and_bump_serial();
    EXPECT(s2 == s1 + 1);
    EXPECT(q.size() == 0);
    EXPECT(!q.push(30, s1));  // stale serial rejected
    EXPECT(q.push(40, s2));

    std::uint64_t pop_s = 0;
    auto val = q.pop(pop_s);
    EXPECT(val.has_value() && *val == 40 && pop_s == s2);
}

class MockPlaybackSource final : public mff::domain::IPlaybackSource {
public:
    mff::domain::PlaybackStreamMeta open(
        const std::string&,
        const mff::domain::PlaybackSourceOptions&) override {
        mff::domain::PlaybackStreamMeta meta;
        meta.container_format = "mock";
        meta.video_codec = "mock_v";
        meta.audio_codec = "mock_a";
        meta.decode_backend = "SW (mock)";
        meta.width = 64;
        meta.height = 64;
        meta.source_fps = 30.0;
        meta.duration_sec = 30.0;
        meta.has_video = true;
        meta.has_audio = true;
        meta.audio_sample_rate = 48000;
        meta.audio_channels = 2;
        step_ = 0;
        return meta;
    }

    mff::domain::DecodedItem read_next() override {
        mff::domain::DecodedItem item;
        if (step_ >= 40) {
            item.kind = mff::domain::DecodedItem::Kind::Eof;
            return item;
        }
        const int idx = step_++;
        if (idx % 2 == 0) {
            item.kind = mff::domain::DecodedItem::Kind::Video;
            item.video.width = 64;
            item.video.height = 64;
            item.video.format = mff::domain::PixelFormat::YUV420P;
            item.video.stride = 64;
            item.video.u_stride = 32;
            item.video.v_stride = 32;
            item.video.pts_sec = base_pts_ + static_cast<double>(idx / 2) * 0.033;
            item.video.is_keyframe = ((idx / 2) % 5 == 0);
            item.video.packet_bytes = 2000;
        } else {
            item.kind = mff::domain::DecodedItem::Kind::Audio;
            item.audio.sample_rate = 48000;
            item.audio.channels = 2;
            item.audio.num_samples_per_channel = 1024;
            item.audio.pts_sec = base_pts_ + static_cast<double>(idx / 2) * 0.033;
            item.audio.pcm_s16.assign(2048, 0);
        }
        return item;
    }

    double seek(double target_sec) override {
        base_pts_ = target_sec;
        step_ = 0;
        ++seek_calls;
        return target_sec;
    }

    void close() noexcept override {}

    int seek_calls = 0;

private:
    int step_ = 0;
    double base_pts_ = 0.0;
};

class MockVideoDisplay final : public mff::domain::IVideoDisplay {
public:
    void open(const std::string&, int, int) override {}
    void present(const mff::domain::VideoFrame&, const mff::domain::PlaybackTelemetry& tel) override {
        ++present_calls;
        last_telemetry = tel;
    }
    std::vector<mff::domain::PlayerEvent> poll_events() override { return {}; }
    void set_osd_visible(bool v) override { osd_ = v; }
    bool is_osd_visible() const noexcept override { return osd_; }
    void close() noexcept override {}

    int present_calls = 0;
    mff::domain::PlaybackTelemetry last_telemetry;

private:
    bool osd_ = true;
};

class MockAudioOutput final : public mff::domain::IAudioOutput {
public:
    void open(int, int) override {}
    void enqueue(const mff::domain::AudioBuffer&) override { ++enqueue_calls; }
    double queued_duration_sec() const override { return 0.02; }
    void set_paused(bool) override {}
    void flush() override { ++flush_calls; }
    void close() noexcept override {}

    std::atomic<int> enqueue_calls{ 0 };
    std::atomic<int> flush_calls{ 0 };
};

void test_playback_engine_mock_av_and_seek() {
    MockPlaybackSource src;
    MockVideoDisplay display;
    MockAudioOutput audio;
    mff::application::PlaybackEngine engine(src, &display, &audio);

    // Invalid start_sec must throw
    bool threw_negative = false;
    try {
        mff::application::PlaybackEngineOptions bad_opts;
        bad_opts.start_sec = -1.0;
        engine.run("mock.mp4", bad_opts);
    } catch (const std::invalid_argument&) {
        threw_negative = true;
    }
    EXPECT(threw_negative);

    // Run with deterministic auto-seek after 4 frames -> target 2.0s
    mff::application::PlaybackEngineOptions opts;
    opts.realtime_pacing = false;
    opts.auto_seek_after_frames = 4;
    opts.auto_seek_target_sec = 2.0;
    opts.max_frames = 10;

    const auto summary = engine.run("mock.mp4", opts);
    EXPECT(summary.frames_rendered == 10);
    EXPECT(summary.dropped_frames == 0);
    EXPECT(summary.seek_count >= 1);
    EXPECT(src.seek_calls >= 1);
    EXPECT(audio.flush_calls.load() >= 1);
    EXPECT(display.present_calls == 10);
    EXPECT(summary.last_pts_sec >= 2.0);
}

class ScriptedEventDisplay final : public mff::domain::IVideoDisplay {
public:
    void open(const std::string&, int, int) override {}
    void present(const mff::domain::VideoFrame& frame, const mff::domain::PlaybackTelemetry& tel) override {
        ++present_calls;
        last_telemetry = tel;
        if (tel.paused && frame.pts_sec >= 9.5) {
            saw_paused_seek_preview = true;
        }
    }
    std::vector<mff::domain::PlayerEvent> poll_events() override {
        if (!injected_pause_seek && present_calls >= 1) {
            injected_pause_seek = true;
            // Pause and rapidly press SeekForward twice (+5s + +5s = +10s)
            return {
                mff::domain::PlayerEvent::TogglePause,
                mff::domain::PlayerEvent::SeekForward,
                mff::domain::PlayerEvent::SeekForward,
            };
        }
        if (saw_paused_seek_preview) {
            return { mff::domain::PlayerEvent::Quit };
        }
        return {};
    }
    void set_osd_visible(bool v) override { osd_ = v; }
    bool is_osd_visible() const noexcept override { return osd_; }
    void close() noexcept override {}

    int present_calls = 0;
    bool injected_pause_seek = false;
    bool saw_paused_seek_preview = false;
    mff::domain::PlaybackTelemetry last_telemetry;

private:
    bool osd_ = true;
};

void test_playback_engine_rapid_seek_and_paused_preview() {
    MockPlaybackSource src;
    ScriptedEventDisplay display;
    MockAudioOutput audio;
    mff::application::PlaybackEngine engine(src, &display, &audio);

    mff::application::PlaybackEngineOptions opts;
    opts.realtime_pacing = false;
    opts.seek_step_sec = 5.0;
    opts.max_duration_sec = 5.0;  // safety cap

    const auto summary = engine.run("mock.mp4", opts);
    EXPECT(display.saw_paused_seek_preview);
    EXPECT(display.last_telemetry.paused);
    EXPECT(display.last_telemetry.pts_sec >= 9.5);
    EXPECT(summary.seek_count >= 1);
}

void test_mini_json_hardening() {
    mff::adapters::mcp::McpStdioServer server;

    // 1. Deeply nested JSON (>64 levels) must fail cleanly without stack overflow
    std::string deep_arr;
    for (int i = 0; i < 120; ++i) deep_arr.push_back('[');
    for (int i = 0; i < 120; ++i) deep_arr.push_back(']');
    const auto deep_resp = server.handle_line(
        std::string(R"({"jsonrpc":"2.0","id":10,"method":"ping","params":)") + deep_arr + "}");
    EXPECT(deep_resp.find("-32700") != std::string::npos);

    // 2. Malformed numbers must be rejected
    EXPECT(server.handle_line(R"({"jsonrpc":"2.0","id":11,"method":"ping","params":---})").find("-32700") != std::string::npos);
    EXPECT(server.handle_line(R"({"jsonrpc":"2.0","id":12,"method":"ping","params":01})").find("-32700") != std::string::npos);
    EXPECT(server.handle_line(R"({"jsonrpc":"2.0","id":13,"method":"ping","params":1e999})").find("-32700") != std::string::npos);

    // 3. Valid UTF-16 surrogate pair (\uD83D\uDE00) succeeds; unpaired surrogate fails
    EXPECT(server.handle_line(R"({"jsonrpc":"2.0","id":14,"method":"ping","params":{"emoji":"\uD83D\uDE00"}})")
               .find("\"result\":{}") != std::string::npos);
    EXPECT(server.handle_line(R"({"jsonrpc":"2.0","id":15,"method":"ping","params":{"bad":"\uD83D"}})")
               .find("-32700") != std::string::npos);
}

class ThrowingByteStream final : public mff::domain::IByteStream {
public:
    int read(std::uint8_t*, int) override {
        throw std::runtime_error("simulated stream read exception");
    }
    std::int64_t seek(std::int64_t, mff::domain::SeekOrigin) override {
        throw std::runtime_error("simulated stream seek exception");
    }
    std::int64_t size() const noexcept override { return 1024; }
};

class NullVideoSink final : public mff::domain::IVideoSink {
public:
    bool on_frame(const mff::domain::VideoFrame&) override { return true; }
};

void test_avio_throwing_stream_caught() {
    ThrowingByteStream throwing_stream;
    NullVideoSink sink;
    mff::adapters::ffmpeg::FfmpegAvioVideoDecoder decoder;
    mff::domain::VideoDecodeOptions opts;

    bool caught_cleanly = false;
    try {
        decoder.decode_stream(throwing_stream, opts, sink);
    } catch (const std::runtime_error&) {
        caught_cleanly = true;
    }
    EXPECT(caught_cleanly);
}

void test_mcp_allow_dir_sandbox() {
    const auto base_tmp = std::filesystem::temp_directory_path() / "mff_sandbox_unit_test";
    const auto allowed = base_tmp / "allowed";
    const auto sibling = base_tmp / "allowed_evil";
    std::filesystem::remove_all(base_tmp);
    std::filesystem::create_directories(allowed);
    std::filesystem::create_directories(sibling);

    mff::adapters::mcp::McpServerOptions opts;
    opts.allowed_dirs.push_back(allowed);
    mff::adapters::mcp::McpStdioServer server(opts);

    auto esc = [](const std::filesystem::path& p) {
        return mff::domain::json_escape(p.generic_string());
    };

    // 1. Parent traversal (../) must be blocked
    const std::string trav_uri = esc(allowed / ".." / "secret.mp4");
    const auto r1 = server.handle_line(
        R"({"jsonrpc":"2.0","id":20,"method":"tools/call","params":{"name":"probe_media","arguments":{"uri":")" +
        trav_uri + R"("}}})");
    EXPECT(r1.find("\"isError\":true") != std::string::npos);
    EXPECT(r1.find("Access denied") != std::string::npos);

    // 2. Sibling prefix directory (allowed_evil) must NOT bypass sandbox
    const std::string sib_uri = esc(sibling / "clip.mp4");
    const auto r2 = server.handle_line(
        R"({"jsonrpc":"2.0","id":21,"method":"tools/call","params":{"name":"probe_media","arguments":{"uri":")" +
        sib_uri + R"("}}})");
    EXPECT(r2.find("\"isError\":true") != std::string::npos);
    EXPECT(r2.find("Access denied") != std::string::npos);

    // 3. Output path escape on extract_keyframes must be blocked
    const std::string ok_uri = esc(allowed / "video.mp4");
    const std::string bad_out = esc(allowed / ".." / "escaped_out");
    const auto r3 = server.handle_line(
        R"({"jsonrpc":"2.0","id":22,"method":"tools/call","params":{"name":"extract_keyframes","arguments":{"uri":")" +
        ok_uri + R"(","output_dir":")" + bad_out + R"("}}})");
    EXPECT(r3.find("\"isError\":true") != std::string::npos);
    EXPECT(r3.find("Access denied") != std::string::npos);

    // 4. Network URLs must be blocked when --allow-dir is active
    const auto r4 = server.handle_line(
        R"({"jsonrpc":"2.0","id":23,"method":"tools/call","params":{"name":"probe_media","arguments":{"uri":"http://127.0.0.1:9/stream.mp4"}}})");
    EXPECT(r4.find("\"isError\":true") != std::string::npos);
    EXPECT(r4.find("Access denied") != std::string::npos);

    // 5. Inside allowed dir passes sandbox guard (fails at FFmpeg open because file doesn't exist)
    const auto r5 = server.handle_line(
        R"({"jsonrpc":"2.0","id":24,"method":"tools/call","params":{"name":"probe_media","arguments":{"uri":")" +
        ok_uri + R"("}}})");
    EXPECT(r5.find("\"isError\":true") != std::string::npos);
    EXPECT(r5.find("Access denied") == std::string::npos);

    std::filesystem::remove_all(base_tmp);
}

void test_ffmpeg_logging_and_hw_fallback_diagnostics() {
    // 1. FFmpeg log level parsing & validation
    const int q = mff::adapters::ffmpeg::parse_ffmpeg_log_level("quiet");
    const int e = mff::adapters::ffmpeg::parse_ffmpeg_log_level("ERROR");
    const int v = mff::adapters::ffmpeg::parse_ffmpeg_log_level("verbose");
    const int d = mff::adapters::ffmpeg::parse_ffmpeg_log_level("debug");
    EXPECT(q < e);
    EXPECT(e < v);
    EXPECT(v < d);

    bool threw_bad_level = false;
    try {
        (void)mff::adapters::ffmpeg::parse_ffmpeg_log_level("not-a-level");
    } catch (const std::invalid_argument&) {
        threw_bad_level = true;
    }
    EXPECT(threw_bad_level);
    mff::adapters::ffmpeg::configure_ffmpeg_logging(false, "error");

    // 2. Deterministic synthetic 16x16 YUV4MPEG2 (.y4m) clip: rawvideo has no HW_DEVICE_CTX
    const auto y4m_path = std::filesystem::temp_directory_path() / "mff_hw_diag_test.y4m";
    {
        std::ofstream ofs(y4m_path, std::ios::binary | std::ios::trunc);
        const std::string hdr = "YUV4MPEG2 W16 H16 F30:1 Ip C420jpeg\nFRAME\n";
        ofs.write(hdr.data(), static_cast<std::streamsize>(hdr.size()));
        const std::vector<char> pixels(16 * 16 + 8 * 8 * 2, static_cast<char>(0x80));
        ofs.write(pixels.data(), static_cast<std::streamsize>(pixels.size()));
    }

    class CountingSink final : public mff::domain::IVideoSink {
    public:
        bool on_frame(const mff::domain::VideoFrame&) override {
            ++count;
            return true;
        }
        int count = 0;
    };

    {
        mff::adapters::ffmpeg::FfmpegVideoDecoder decoder;
        CountingSink sink;
        mff::domain::VideoDecodeOptions opts;
        opts.hw_accel = mff::domain::HwAccelMode::VAAPI;
        opts.hw_device = "/dev/dri/nonexistent";
        opts.keyframes_only = false;
        opts.max_frames = 1;

        const auto stats = decoder.decode_with_stats(y4m_path.string(), opts, sink);
        EXPECT(sink.count == 1);
        EXPECT(stats.frames_delivered == 1);
        EXPECT(!stats.used_hw_accel);
        EXPECT(stats.fell_back_to_sw);
        EXPECT(stats.backend_name == "SW (cpu)");
        EXPECT(!stats.hw_attempts.empty());
        if (!stats.hw_attempts.empty()) {
            EXPECT(stats.hw_attempts[0].backend == "vaapi");
            EXPECT(!stats.hw_attempts[0].stage.empty());
            EXPECT(!stats.hw_attempts[0].reason.empty());
        }
    }

    {
        mff::adapters::ffmpeg::FfmpegPlaybackSource source;
        mff::domain::PlaybackSourceOptions popts;
        popts.hw_accel = mff::domain::HwAccelMode::VAAPI;
        popts.hw_device = "/dev/dri/nonexistent";
        popts.enable_video = true;
        popts.enable_audio = false;

        const auto meta = source.open(y4m_path.string(), popts);
        EXPECT(meta.has_video);
        EXPECT(meta.fell_back_to_sw);
        EXPECT(meta.decode_backend == "SW (cpu)");
        EXPECT(!meta.hw_attempts.empty());
        if (!meta.hw_attempts.empty()) {
            EXPECT(meta.hw_attempts[0].backend == "vaapi");
            EXPECT(!meta.hw_attempts[0].stage.empty());
            EXPECT(!meta.hw_attempts[0].reason.empty());
        }
        source.close();
    }

    std::filesystem::remove(y4m_path);
}

void test_software_scaler_suite() {
    using namespace mff::adapters::ffmpeg;

    auto make_solid_yuv420p = [](int w, int h, uint8_t y_val, uint8_t u_val, uint8_t v_val) {
        auto f = make_frame();
        f->width = w;
        f->height = h;
        f->format = AV_PIX_FMT_YUV420P;
        check(av_frame_get_buffer(f.get(), 32), "test_sws av_frame_get_buffer");
        check(av_frame_make_writable(f.get()), "test_sws av_frame_make_writable");
        for (int row = 0; row < h; ++row) {
            std::memset(f->data[0] + row * f->linesize[0], y_val, static_cast<std::size_t>(w));
        }
        for (int row = 0; row < h / 2; ++row) {
            std::memset(f->data[1] + row * f->linesize[1], u_val, static_cast<std::size_t>(w / 2));
            std::memset(f->data[2] + row * f->linesize[2], v_val, static_cast<std::size_t>(w / 2));
        }
        return f;
    };

    // 1. Identity-size conversion + context reuse (no redundant reinitialization)
    {
        SoftwareScaler scaler;
        auto src = make_solid_yuv420p(64, 48, 120, 128, 128);
        auto dst = make_frame();
        const auto r1 = scaler.scale_frame(*src, *dst, 64, 48, AV_PIX_FMT_YUV420P, SWS_BILINEAR);
        EXPECT(r1.reinitialized);
        EXPECT(r1.output_slice_height == 48);
        EXPECT(scaler.reinit_count() == 1);
        EXPECT(dst->width == 64 && dst->height == 48 && dst->format == AV_PIX_FMT_YUV420P);
        EXPECT(dst->data[0][0] == 120);

        const auto r2 = scaler.scale_frame(*src, *dst, 64, 48, AV_PIX_FMT_YUV420P, SWS_BILINEAR);
        EXPECT(!r2.reinitialized);
        EXPECT(scaler.reinit_count() == 1);
    }

    // 2. Downscale & upscale + parameter-change reinitialization
    {
        SoftwareScaler scaler;
        auto src = make_solid_yuv420p(64, 48, 180, 128, 128);
        ScaleReport rep_down{};
        auto down = scaler.scale_to_new_frame(*src, 32, 24, AV_PIX_FMT_YUV420P, SWS_AREA, nullptr, &rep_down);
        EXPECT(rep_down.reinitialized);
        EXPECT(rep_down.output_slice_height == 24);
        EXPECT(down->width == 32 && down->height == 24);
        EXPECT(std::abs(static_cast<int>(down->data[0][0]) - 180) <= 2);

        ScaleReport rep_up{};
        auto up = scaler.scale_to_new_frame(*down, 96, 72, AV_PIX_FMT_YUV420P, SWS_LANCZOS, nullptr, &rep_up);
        EXPECT(rep_up.reinitialized);
        EXPECT(rep_up.output_slice_height == 72);
        EXPECT(up->width == 96 && up->height == 72);
        EXPECT(scaler.reinit_count() == 2);
        EXPECT(std::abs(static_cast<int>(up->data[0][0]) - 180) <= 3);
    }

    // 3. Pixel-format conversions (YUV420P -> RGB24 -> YUV420P, and NV12 -> YUV420P)
    {
        SoftwareScaler scaler;
        auto yuv = make_solid_yuv420p(32, 32, 235, 128, 128);
        yuv->colorspace = AVCOL_SPC_BT709;
        yuv->color_range = AVCOL_RANGE_MPEG;
        auto rgb = scaler.scale_to_new_frame(*yuv, 32, 32, AV_PIX_FMT_RGB24, SWS_BILINEAR);
        EXPECT(rgb->format == AV_PIX_FMT_RGB24);
        EXPECT(rgb->colorspace == AVCOL_SPC_RGB);
        EXPECT(rgb->color_range == AVCOL_RANGE_JPEG);
        // BT.709 limited white (Y=235, U=128, V=128) -> near-white RGB (>= 245)
        EXPECT(rgb->data[0][0] >= 245 && rgb->data[0][1] >= 245 && rgb->data[0][2] >= 245);

        SwsColorConfig to_yuv{};
        to_yuv.dst_colorspace = AVCOL_SPC_BT709;
        to_yuv.dst_range = AVCOL_RANGE_MPEG;
        auto back = scaler.scale_to_new_frame(*rgb, 32, 32, AV_PIX_FMT_YUV420P, SWS_BICUBIC, &to_yuv);
        EXPECT(back->format == AV_PIX_FMT_YUV420P);
        EXPECT(back->colorspace == AVCOL_SPC_BT709);
        EXPECT(back->color_range == AVCOL_RANGE_MPEG);
        EXPECT(back->data[0][0] >= 225);

        // NV12 -> YUV420P
        auto nv12 = scaler.scale_to_new_frame(*yuv, 32, 32, AV_PIX_FMT_NV12, SWS_BILINEAR);
        EXPECT(nv12->format == AV_PIX_FMT_NV12);
        auto from_nv12 = scaler.scale_to_new_frame(*nv12, 32, 32, AV_PIX_FMT_YUV420P, SWS_BILINEAR);
        EXPECT(from_nv12->format == AV_PIX_FMT_YUV420P);
        EXPECT(std::abs(static_cast<int>(from_nv12->data[0][0]) - 235) <= 4);
    }

    // 4. Strong exception safety on invalid reinitialization & error handling
    {
        SoftwareScaler scaler;
        ScaleSpec valid{ 32, 32, AV_PIX_FMT_YUV420P, 16, 16, AV_PIX_FMT_RGB24, SWS_BILINEAR, {} };
        EXPECT(scaler.configure(valid));
        EXPECT(scaler.reinit_count() == 1);

        auto expect_invalid_arg = [](const auto& fn) {
            bool threw = false;
            try { fn(); } catch (const std::invalid_argument&) { threw = true; }
            EXPECT(threw);
        };

        expect_invalid_arg([&]() {
            ScaleSpec bad = valid;
            bad.dst_width = 0;
            scaler.configure(bad);
        });
        expect_invalid_arg([&]() {
            ScaleSpec bad = valid;
            bad.src_height = -16;
            scaler.configure(bad);
        });
        expect_invalid_arg([&]() {
            ScaleSpec bad = valid;
            bad.src_format = AV_PIX_FMT_NONE;
            scaler.configure(bad);
        });
        expect_invalid_arg([&]() {
            ScaleSpec bad = valid;
            bad.src_format = AV_PIX_FMT_CUDA;
            scaler.configure(bad);
        });
        expect_invalid_arg([&]() {
            ScaleSpec bad = valid;
            bad.flags = 0;
            scaler.configure(bad);
        });
        expect_invalid_arg([&]() {
            (void)SoftwareScaler::parse_scaling_flags("not_a_real_filter");
        });
        expect_invalid_arg([&]() {
            auto empty_src = make_frame();
            auto dst = make_frame();
            scaler.scale_frame(*empty_src, *dst, 16, 16, AV_PIX_FMT_RGB24);
        });

        // Previous valid context must remain intact after failed configure() calls
        EXPECT(scaler.is_configured());
        EXPECT(scaler.reinit_count() == 1);
        EXPECT(scaler.spec() == valid);

        // Parsing & describing valid flag names
        EXPECT(SoftwareScaler::parse_scaling_flags("LANCZOS") == SWS_LANCZOS);
        EXPECT(SoftwareScaler::parse_scaling_flags("bicubic") == SWS_BICUBIC);
        EXPECT(SoftwareScaler::describe_scaling_flags(SWS_LANCZOS) == "SWS_LANCZOS");
    }

    // 5. Padded stride / linesize behavior (guard bytes must remain untouched)
    {
        constexpr int w = 16;
        constexpr int h = 12;
        constexpr int src_stride = w * 3 + 37;  // Deliberately unaligned extra padding
        constexpr int dst_stride = w * 3 + 29;  // Deliberately padded output rows
        constexpr uint8_t kGuard = 0xA5;

        std::vector<uint8_t> src_buf(static_cast<std::size_t>(src_stride * h), kGuard);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                uint8_t* px = src_buf.data() + y * src_stride + x * 3;
                px[0] = 40;
                px[1] = 120;
                px[2] = 200;
            }
        }
        std::vector<uint8_t> dst_buf(static_cast<std::size_t>(dst_stride * h), kGuard);

        SoftwareScaler scaler(ScaleSpec{ w, h, AV_PIX_FMT_RGB24, w, h, AV_PIX_FMT_RGB24, SWS_POINT, {} });
        const uint8_t* src_data[4] = { src_buf.data(), nullptr, nullptr, nullptr };
        const int src_linesize[4] = { src_stride, 0, 0, 0 };
        uint8_t* dst_data[4] = { dst_buf.data(), nullptr, nullptr, nullptr };
        const int dst_linesize[4] = { dst_stride, 0, 0, 0 };

        const int out_h = scaler.scale(src_data, src_linesize, dst_data, dst_linesize);
        EXPECT(out_h == h);

        bool pixels_ok = true;
        bool guard_ok = true;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const uint8_t* px = dst_buf.data() + y * dst_stride + x * 3;
                if (px[0] != 40 || px[1] != 120 || px[2] != 200) {
                    pixels_ok = false;
                }
            }
            for (int p = w * 3; p < dst_stride; ++p) {
                if (dst_buf[static_cast<std::size_t>(y * dst_stride + p)] != kGuard) {
                    guard_ok = false;
                }
            }
        }
        EXPECT(pixels_ok);
        EXPECT(guard_ok);
    }

    // 6. Color metadata discipline (no silent guessing) + timestamp preservation + Limited->Full range
    {
        SoftwareScaler scaler;

        // 6a. Unspecified input must stay unspecified (never guessed)
        auto unspec = make_solid_yuv420p(32, 32, 100, 128, 128);
        unspec->colorspace = AVCOL_SPC_UNSPECIFIED;
        unspec->color_range = AVCOL_RANGE_UNSPECIFIED;
        unspec->pts = 98765;
        unspec->best_effort_timestamp = 98765;
        ScaleReport r_unspec{};
        auto dst_unspec = scaler.scale_to_new_frame(
            *unspec, 16, 16, AV_PIX_FMT_YUV420P, SWS_BILINEAR, nullptr, &r_unspec);
        EXPECT(!r_unspec.colorspace_details_applied);
        EXPECT(dst_unspec->colorspace == AVCOL_SPC_UNSPECIFIED);
        EXPECT(dst_unspec->color_range == AVCOL_RANGE_UNSPECIFIED);
        EXPECT(dst_unspec->pts == 98765);
        EXPECT(dst_unspec->best_effort_timestamp == 98765);

        // 6b. Explicit BT.709 Limited -> Full range conversion + primaries/transfer preserved honestly
        auto src_tv = make_solid_yuv420p(32, 32, 235, 128, 128);
        src_tv->colorspace = AVCOL_SPC_BT709;
        src_tv->color_range = AVCOL_RANGE_MPEG;
        src_tv->color_primaries = AVCOL_PRI_BT709;
        src_tv->color_trc = AVCOL_TRC_BT709;
        src_tv->pts = 4242;
        src_tv->flags = AV_FRAME_FLAG_KEY;

        SwsColorConfig tv_to_pc{};
        tv_to_pc.src_colorspace = AVCOL_SPC_BT709;
        tv_to_pc.dst_colorspace = AVCOL_SPC_BT709;
        tv_to_pc.src_range = AVCOL_RANGE_MPEG;
        tv_to_pc.dst_range = AVCOL_RANGE_JPEG;

        ScaleReport r_pc{};
        auto dst_pc = scaler.scale_to_new_frame(
            *src_tv, 32, 32, AV_PIX_FMT_YUV420P, SWS_BILINEAR, &tv_to_pc, &r_pc);
        EXPECT(r_pc.colorspace_details_applied);
        EXPECT(r_pc.colorspace_note.find("does not convert gamut") != std::string::npos);
        EXPECT(dst_pc->pts == 4242);
        EXPECT((dst_pc->flags & AV_FRAME_FLAG_KEY) != 0);
        EXPECT(dst_pc->colorspace == AVCOL_SPC_BT709);
        EXPECT(dst_pc->color_range == AVCOL_RANGE_JPEG);
        EXPECT(dst_pc->color_primaries == AVCOL_PRI_BT709);
        EXPECT(dst_pc->color_trc == AVCOL_TRC_BT709);
        // Limited-range peak white (Y=235) expanded into full range should reach ~255
        EXPECT(dst_pc->data[0][0] >= 250);
    }

    // 7. UnspecifiedColorPolicy (Strict default warning vs opt-in HdBt709Heuristic)
    {
        // 7a. Untagged HD (1280x720) under Strict (default): no silent guessing, explicit BT.601 warning
        // Use BT.709-encoded saturated green (Y=173, U=42, V=26) where BT.601 vs BT.709 RGB clearly differs.
        auto hd_untagged = make_solid_yuv420p(1280, 720, 173, 42, 26);
        hd_untagged->colorspace = AVCOL_SPC_UNSPECIFIED;
        hd_untagged->color_range = AVCOL_RANGE_UNSPECIFIED;

        SoftwareScaler strict_scaler;
        ScaleReport r_strict{};
        auto rgb_strict = strict_scaler.scale_to_new_frame(
            *hd_untagged, 16, 16, AV_PIX_FMT_RGB24, SWS_BILINEAR, nullptr, &r_strict);
        EXPECT(!r_strict.colorspace_details_applied);
        EXPECT(!r_strict.colorspace_inferred);
        EXPECT(r_strict.effective_src_colorspace == AVCOL_SPC_UNSPECIFIED);
        EXPECT(r_strict.colorspace_note.find("BT.601") != std::string::npos);
        EXPECT(r_strict.colorspace_note.find("hd-bt709") != std::string::npos);

        // 7b. Untagged HD (1280x720) under HdBt709Heuristic (opt-in): infers BT.709, applies sws_setColorspaceDetails,
        // and matches explicit BT.709 RGB output (differing from Strict/BT.601).
        SwsColorConfig heur_cfg{};
        heur_cfg.src_colorspace = AVCOL_SPC_UNSPECIFIED;
        heur_cfg.dst_colorspace = AVCOL_SPC_RGB;
        heur_cfg.unspecified_policy = UnspecifiedColorPolicy::HdBt709Heuristic;

        SoftwareScaler heur_scaler;
        ScaleReport r_heur{};
        auto rgb_heur = heur_scaler.scale_to_new_frame(
            *hd_untagged, 16, 16, AV_PIX_FMT_RGB24, SWS_BILINEAR, &heur_cfg, &r_heur);
        EXPECT(r_heur.colorspace_details_applied);
        EXPECT(r_heur.colorspace_inferred);
        EXPECT(r_heur.effective_src_colorspace == AVCOL_SPC_BT709);
        EXPECT(r_heur.colorspace_note.find("HdBt709Heuristic") != std::string::npos);

        SwsColorConfig explicit_709{};
        explicit_709.src_colorspace = AVCOL_SPC_BT709;
        explicit_709.dst_colorspace = AVCOL_SPC_RGB;
        SoftwareScaler ref_scaler;
        auto rgb_ref709 = ref_scaler.scale_to_new_frame(
            *hd_untagged, 16, 16, AV_PIX_FMT_RGB24, SWS_BILINEAR, &explicit_709, nullptr);
        EXPECT(rgb_heur->data[0][0] == rgb_ref709->data[0][0]);
        EXPECT(rgb_heur->data[0][1] == rgb_ref709->data[0][1]);
        EXPECT(rgb_heur->data[0][2] == rgb_ref709->data[0][2]);
        // Saturated green differs noticeably between BT.601 (Strict default) and BT.709 (Heuristic)
        const bool rgb_differs =
            (rgb_heur->data[0][0] != rgb_strict->data[0][0]) ||
            (rgb_heur->data[0][1] != rgb_strict->data[0][1]) ||
            (rgb_heur->data[0][2] != rgb_strict->data[0][2]);
        EXPECT(rgb_differs);

        // 7c. Untagged SD (640x480) under HdBt709Heuristic -> SMPTE170M; explicitly tagged HD -> tag respected (not inferred)
        auto sd_untagged = make_solid_yuv420p(640, 480, 173, 42, 26);
        sd_untagged->colorspace = AVCOL_SPC_UNSPECIFIED;
        ScaleReport r_sd{};
        auto rgb_sd = heur_scaler.scale_to_new_frame(
            *sd_untagged, 16, 16, AV_PIX_FMT_RGB24, SWS_BILINEAR, &heur_cfg, &r_sd);
        EXPECT(r_sd.colorspace_details_applied);
        EXPECT(r_sd.colorspace_inferred);
        EXPECT(r_sd.effective_src_colorspace == AVCOL_SPC_SMPTE170M);
        (void)rgb_sd;

        SwsColorConfig tagged_hd_601{};
        tagged_hd_601.src_colorspace = AVCOL_SPC_SMPTE170M;
        tagged_hd_601.dst_colorspace = AVCOL_SPC_RGB;
        tagged_hd_601.unspecified_policy = UnspecifiedColorPolicy::HdBt709Heuristic;
        ScaleReport r_tagged{};
        (void)heur_scaler.scale_to_new_frame(
            *hd_untagged, 16, 16, AV_PIX_FMT_RGB24, SWS_BILINEAR, &tagged_hd_601, &r_tagged);
        EXPECT(r_tagged.colorspace_details_applied);
        EXPECT(!r_tagged.colorspace_inferred);
        EXPECT(r_tagged.effective_src_colorspace == AVCOL_SPC_SMPTE170M);

        EXPECT(SoftwareScaler::parse_unspecified_policy("strict") == UnspecifiedColorPolicy::Strict);
        EXPECT(SoftwareScaler::parse_unspecified_policy("hd-bt709") == UnspecifiedColorPolicy::HdBt709Heuristic);
        bool bad_pol_threw = false;
        try {
            (void)SoftwareScaler::parse_unspecified_policy("invalid_policy");
        } catch (const std::invalid_argument&) {
            bad_pol_threw = true;
        }
        EXPECT(bad_pol_threw);
    }
}

void test_probe_v031_and_mcp_diagnostics() {
    // 1. HW capabilities inspection
    const auto cap = mff::adapters::ffmpeg::inspect_hw_capabilities();
    EXPECT(!cap.codecs.empty());
    EXPECT(cap.codecs[0].codec_name == "h264");
    const auto h264_only = mff::adapters::ffmpeg::inspect_hw_capabilities("h264");
    EXPECT(h264_only.codecs.size() == 1);

    // 2. Synthetic Y4M file with explicit progressive + full-range pixel format
    const auto y4m_path = std::filesystem::temp_directory_path() / "mff_v031_probe_test.y4m";
    {
        std::ofstream ofs(y4m_path, std::ios::binary | std::ios::trunc);
        const std::string hdr = "YUV4MPEG2 W32 H16 F30:1 Ip C420jpeg\nFRAME\n";
        ofs.write(hdr.data(), static_cast<std::streamsize>(hdr.size()));
        const std::vector<char> pixels(32 * 16 + 16 * 8 * 2, static_cast<char>(0x80));
        ofs.write(pixels.data(), static_cast<std::size_t>(pixels.size()));
    }

    mff::adapters::ffmpeg::FfmpegMediaProbe probe;
    const auto info = probe.probe(y4m_path.string());
    EXPECT(info.streams.size() == 1);
    EXPECT(info.streams[0].video.has_value());
    if (info.streams[0].video) {
        const auto& v = *info.streams[0].video;
        EXPECT(v.width == 32 && v.height == 16);
        EXPECT(v.bit_depth == 8);
        EXPECT(v.field_order == "progressive");
        EXPECT(std::abs(v.r_fps - 30.0) < 0.1);
        EXPECT(!v.is_vfr);
        EXPECT(v.rotation_deg == 0.0);
        EXPECT(!v.has_hdr10_metadata);
    }

    // 3. MCP tools/list, inspect_hw_capabilities, diagnose_media + --allow-dir sandbox
    mff::adapters::mcp::McpStdioServer server;
    const auto list_resp = server.handle_line(R"({"jsonrpc":"2.0","id":1,"method":"tools/list","params":{}})");
    EXPECT(list_resp.find("inspect_hw_capabilities") != std::string::npos);
    EXPECT(list_resp.find("diagnose_media") != std::string::npos);
    EXPECT(list_resp.find("hw_device") != std::string::npos);

    const auto cap_resp = server.handle_line(
        R"({"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"inspect_hw_capabilities","arguments":{"codec":"h264"}}})");
    EXPECT(cap_resp.find("\"isError\":false") != std::string::npos);
    EXPECT(cap_resp.find("compiled_hw_device_types") != std::string::npos);

    const std::string diag_req =
        std::string(R"({"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"diagnose_media","arguments":{"uri":")") +
        mff::domain::json_escape(y4m_path.string()) +
        R"(","hw_accel":"none","test_decode":true}}})";
    const auto diag_resp = server.handle_line(diag_req);
    EXPECT(diag_resp.find("\"isError\":false") != std::string::npos);
    EXPECT(diag_resp.find("field_order") != std::string::npos);
    EXPECT(diag_resp.find("findings") != std::string::npos);
    EXPECT(diag_resp.find("SW (cpu)") != std::string::npos);

    // Sandbox blocks diagnose_media outside allowed_dirs
    mff::adapters::mcp::McpServerOptions sb_opts;
    sb_opts.allowed_dirs.push_back(std::filesystem::temp_directory_path() / "mff_nonexistent_sandbox_v031");
    mff::adapters::mcp::McpStdioServer sb_server(sb_opts);
    const auto blocked_resp = sb_server.handle_line(diag_req);
    EXPECT(blocked_resp.find("Access denied") != std::string::npos);

    std::filesystem::remove(y4m_path);
}

void test_audio_filter_pipeline() {
    using namespace mff::adapters::ffmpeg;

    auto make_sine_frame = [](int rate, int channels, int n_samples, int64_t pts, double amp) {
        auto f = make_frame();
        f->format = AV_SAMPLE_FMT_S16;
        f->sample_rate = rate;
        f->nb_samples = n_samples;
        av_channel_layout_default(&f->ch_layout, channels);
        check(av_frame_get_buffer(f.get(), 0), "test_af av_frame_get_buffer");
        check(av_frame_make_writable(f.get()), "test_af av_frame_make_writable");
        auto* pcm = reinterpret_cast<std::int16_t*>(f->data[0]);
        constexpr double kTwoPi = 6.28318530717958647692;
        for (int i = 0; i < n_samples; ++i) {
            const double t = static_cast<double>(pts + i) / static_cast<double>(rate);
            const auto s = static_cast<std::int16_t>(amp * std::sin(kTwoPi * 440.0 * t));
            for (int ch = 0; ch < channels; ++ch) {
                pcm[i * channels + ch] = s;
            }
        }
        f->pts = pts;
        return f;
    };

    // 1. volume=0.5,atempo=2.0 + 48kHz Stereo -> 16kHz Mono conversion
    {
        AudioFilterSpec spec;
        spec.src_sample_rate = 48000;
        spec.src_sample_fmt = "s16";
        spec.src_channel_layout = "stereo";
        spec.filter_desc = "volume=0.5,atempo=2.0";
        spec.dst_sample_rate = 16000;
        spec.dst_channels = 1;

        AudioFilterPipeline pipe;
        pipe.configure(spec);
        EXPECT(pipe.is_configured());

        auto out = make_frame();
        std::size_t out_samples = 0;
        int max_abs = 0;
        auto drain = [&]() {
            while (pipe.pull_frame(*out)) {
                EXPECT(out->sample_rate == 16000);
                EXPECT(out->ch_layout.nb_channels == 1);
                EXPECT(out->format == AV_SAMPLE_FMT_S16);
                const auto* pcm = reinterpret_cast<const std::int16_t*>(out->data[0]);
                for (int i = 0; i < out->nb_samples; ++i) {
                    const int v = std::abs(static_cast<int>(pcm[i]));
                    if (v > max_abs) max_abs = v;
                }
                out_samples += static_cast<std::size_t>(out->nb_samples);
                av_frame_unref(out.get());
            }
        };

        // Push 1.0 second of 48kHz audio (48000 samples) -> atempo=2.0 should yield ~0.5s (~8000 samples @ 16kHz)
        for (int off = 0; off < 48000; off += 1024) {
            const int n = std::min(1024, 48000 - off);
            auto f = make_sine_frame(48000, 2, n, off, 16000.0);
            pipe.push_frame(f.get());
            drain();
        }
        pipe.push_frame(nullptr);
        drain();

        EXPECT(out_samples >= 6500 && out_samples <= 9500);
        // Amplitude 16000 * volume 0.5 ~= 8000 (allow filter transient margin)
        EXPECT(max_abs >= 4000 && max_abs <= 11000);
    }

    // 2. loudnorm filter smoke pass
    {
        AudioFilterSpec spec;
        spec.src_sample_rate = 48000;
        spec.src_sample_fmt = "s16";
        spec.src_channel_layout = "stereo";
        spec.filter_desc = "loudnorm=I=-16:TP=-1.5:LRA=11";
        spec.dst_sample_rate = 48000;
        spec.dst_channels = 2;

        AudioFilterPipeline pipe;
        pipe.configure(spec);
        auto out = make_frame();
        std::size_t out_samples = 0;
        for (int off = 0; off < 48000; off += 1024) {
            auto f = make_sine_frame(48000, 2, std::min(1024, 48000 - off), off, 12000.0);
            pipe.push_frame(f.get());
            while (pipe.pull_frame(*out)) {
                out_samples += static_cast<std::size_t>(out->nb_samples);
                av_frame_unref(out.get());
            }
        }
        pipe.push_frame(nullptr);
        while (pipe.pull_frame(*out)) {
            out_samples += static_cast<std::size_t>(out->nb_samples);
            av_frame_unref(out.get());
        }
        EXPECT(out_samples > 20000);
    }

    // 3. Invalid filter spec rejected cleanly
    {
        AudioFilterSpec bad;
        bad.filter_desc = "definitely_not_a_real_audio_filter=42";
        AudioFilterPipeline pipe;
        bool threw = false;
        try {
            pipe.configure(bad);
        } catch (const std::runtime_error&) {
            threw = true;
        }
        EXPECT(threw);
        EXPECT(!pipe.is_configured());
    }
}

void test_video_filter_graph() {
    using namespace mff::adapters::ffmpeg;

    auto make_yuv = [](int w, int h, int64_t pts, uint8_t y_val) {
        auto f = make_frame();
        f->width = w;
        f->height = h;
        f->format = AV_PIX_FMT_YUV420P;
        f->pts = pts;
        check(av_frame_get_buffer(f.get(), 32), "test_vfg av_frame_get_buffer");
        check(av_frame_make_writable(f.get()), "test_vfg av_frame_make_writable");
        for (int r = 0; r < h; ++r) {
            std::memset(f->data[0] + r * f->linesize[0], y_val, static_cast<std::size_t>(w));
        }
        for (int r = 0; r < h / 2; ++r) {
            std::memset(f->data[1] + r * f->linesize[1], 128, static_cast<std::size_t>(w / 2));
            std::memset(f->data[2] + r * f->linesize[2], 128, static_cast<std::size_t>(w / 2));
        }
        return f;
    };

    // 1. scale=16:12,format=rgb24 multi-frame + EOF drain
    {
        VideoFilterSpec spec;
        spec.src_width = 32;
        spec.src_height = 24;
        spec.src_pix_fmt = AV_PIX_FMT_YUV420P;
        spec.time_base = AVRational{1, 30};
        spec.filter_desc = "scale=16:12,format=rgb24";

        VideoFilterGraph fg;
        fg.configure(spec);
        EXPECT(fg.is_configured());

        auto out = make_frame();
        int count = 0;
        for (int i = 0; i < 4; ++i) {
            auto in = make_yuv(32, 24, i, static_cast<uint8_t>(60 + i * 30));
            fg.push_frame(in.get());
            while (fg.pull_frame(*out)) {
                EXPECT(out->width == 16);
                EXPECT(out->height == 12);
                EXPECT(out->format == AV_PIX_FMT_RGB24);
                ++count;
                av_frame_unref(out.get());
            }
        }
        fg.push_frame(nullptr);
        while (fg.pull_frame(*out)) {
            ++count;
            av_frame_unref(out.get());
        }
        EXPECT(count == 4);
    }

    // 2. HW pixel format rejected with clear error; strong exception safety preserves valid graph
    {
        VideoFilterSpec good;
        good.src_width = 32;
        good.src_height = 24;
        good.src_pix_fmt = AV_PIX_FMT_YUV420P;
        good.filter_desc = "scale=16:12";

        VideoFilterGraph fg;
        fg.configure(good);
        EXPECT(fg.is_configured());

        VideoFilterSpec hw_bad = good;
        hw_bad.src_pix_fmt = AV_PIX_FMT_CUDA;
        bool hw_threw = false;
        try {
            fg.configure(hw_bad);
        } catch (const std::runtime_error&) {
            hw_threw = true;
        }
        EXPECT(hw_threw);
        EXPECT(fg.is_configured());
        EXPECT(fg.spec().src_pix_fmt == AV_PIX_FMT_YUV420P);

        VideoFilterSpec bad_filter = good;
        bad_filter.filter_desc = "nonexistent_video_filter_xyz=99";
        bool bad_threw = false;
        try {
            fg.configure(bad_filter);
        } catch (const std::runtime_error&) {
            bad_threw = true;
        }
        EXPECT(bad_threw);
        EXPECT(fg.is_configured());
    }
}

void test_quality_analysis_and_mcp_qc() {
    using namespace mff::adapters::ffmpeg;
    using namespace mff::domain;

    // 1. Pure-domain baseline QC evaluator rules (PASS, WARN, FAIL)
    {
        MediaQualityReport r;
        r.uri = "unit-pass";
        r.video.present = true;
        r.video.frames_analyzed = 60;
        r.video.duration_sec = 2.0;
        r.video.black_ratio = 0.0;
        r.video.freeze_ratio = 0.0;
        r.video.mean_brng = 0.0;
        r.audio.present = true;
        r.audio.frames_analyzed = 50;
        r.audio.duration_sec = 2.0;
        r.audio.integrated_lufs = -16.0;
        r.audio.true_peak_dbtp = -2.0;
        r.audio.silence_ratio = 0.0;
        evaluate_baseline_qc(r);
        EXPECT(r.overall_status == QcStatus::Pass);

        r.audio.true_peak_dbtp = 0.5;  // clipping -> FAIL
        evaluate_baseline_qc(r);
        EXPECT(r.overall_status == QcStatus::Fail);
    }

    // 2. Synthetic libavfilter analysis (0.5s black+silence, 1.5s color bars+tone)
    {
        FfmpegQualityAnalyzer analyzer;
        QualityAnalyzeOptions opts;
        opts.collect_frame_samples = true;
        const auto report = analyzer.analyze_synthetic(opts);
        EXPECT(report.schema_version == "1.0");
        EXPECT(report.video.present);
        EXPECT(report.video.frames_analyzed == 50);
        EXPECT(report.video.samples.size() == 50);
        EXPECT(!report.video.black_segments.empty());
        EXPECT(report.video.black_total_sec >= 0.3);
        EXPECT(!report.video.scene_cuts_sec.empty());
        EXPECT(report.audio.present);
        EXPECT(!report.audio.silence_segments.empty());
        EXPECT(report.audio.integrated_lufs > -40.0 && report.audio.integrated_lufs < -5.0);
        EXPECT(report.audio.true_peak_dbtp < 0.0);
        EXPECT(!report.checks.empty());
        const std::string json = format_quality_report_json(report);
        EXPECT(json.find("\"schema_version\":\"1.0\"") != std::string::npos);
        EXPECT(json.find("\"overall_status\":\"") != std::string::npos);
    }

    // 3. MCP analyze_video_quality registration + --allow-dir sandbox enforcement
    {
        const auto sandbox = std::filesystem::temp_directory_path() / "mff_v034_mcp_sandbox";
        std::filesystem::create_directories(sandbox);
        mff::adapters::mcp::McpServerOptions sopts;
        sopts.allowed_dirs.push_back(sandbox);
        mff::adapters::mcp::McpStdioServer server(sopts);

        const auto list_resp = server.handle_line(
            R"({"jsonrpc":"2.0","id":1,"method":"tools/list","params":{}})");
        EXPECT(list_resp.find("\"analyze_video_quality\"") != std::string::npos);

        const auto escape_resp = server.handle_line(
            R"({"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"analyze_video_quality","arguments":{"uri":"../outside.mp4"}}})");
        EXPECT(escape_resp.find("\"isError\":true") != std::string::npos);
        EXPECT(escape_resp.find("Access denied") != std::string::npos);

        std::filesystem::remove_all(sandbox);
    }
}

void test_integer_timestamp_shared_clock_and_frame_step() {
    using namespace mff::domain;
    using namespace mff::application;

    // 1. Exact integer Timestamp + Rational rescaling (90kHz <-> 1/1000s & 1001/30000 NTSC)
    {
        Timestamp ts{};
        ts.pts = 90000;
        ts.dts = 87000;
        ts.duration = 3000;
        ts.time_base = Rational{1, 90000};
        EXPECT(ts.has_pts());
        EXPECT(ts.has_dts());
        EXPECT(ts.has_time_base());
        EXPECT(std::abs(ts.pts_sec() - 1.0) < 1e-9);
        EXPECT(std::abs(ts.duration_sec() - (1.0 / 30.0)) < 1e-9);
        EXPECT(ts.rescale_pts(Rational{1, 1000}) == 1000);
        EXPECT(ts.rescale_dts(Rational{1, 1000}) == 967);

        // Large PTS (10 hours at 90kHz = 3,240,000,000) rescaled without 32-bit overflow
        Timestamp big{};
        big.pts = 3240000000LL;
        big.time_base = Rational{1, 90000};
        EXPECT(big.rescale_pts(Rational{1, 1000}) == 36000000LL);

        VideoFrame vf{};
        vf.pts_sec = 0.0;
        vf.timestamp = ts;
        EXPECT(std::abs(vf.exact_pts_sec() - 1.0) < 1e-9);
    }

    // 2. Injectable shared IClock + Frame Step (PlayerEvent::StepForward)
    {
        class StepMockSource final : public IPlaybackSource {
        public:
            PlaybackStreamMeta open(const std::string&, const PlaybackSourceOptions&) override {
                idx_ = 0;
                PlaybackStreamMeta m;
                m.has_video = true;
                m.has_audio = false;
                m.width = 16;
                m.height = 16;
                m.source_fps = 25.0;
                m.duration_sec = 1.0;
                return m;
            }
            DecodedItem read_next() override {
                if (idx_ >= 10) return DecodedItem{};
                DecodedItem item;
                item.kind = DecodedItem::Kind::Video;
                item.video.width = 16;
                item.video.height = 16;
                item.video.format = PixelFormat::YUV420P;
                item.video.frame_index = static_cast<std::size_t>(idx_);
                item.video.timestamp.time_base = Rational{1, 25};
                item.video.timestamp.pts = idx_;
                item.video.timestamp.dts = idx_;
                item.video.timestamp.duration = 1;
                item.video.pts_sec = item.video.timestamp.pts_sec();
                ++idx_;
                return item;
            }
            double seek(double t) override { return t; }
            void close() noexcept override {}
        private:
            int64_t idx_ = 0;
        };

        class StepMockDisplay final : public IVideoDisplay {
        public:
            std::vector<double> presented_pts;
            std::vector<bool> presented_paused;
            void open(const std::string&, int, int) override {}
            void present(const VideoFrame& f, const PlaybackTelemetry& tel) override {
                presented_pts.push_back(f.exact_pts_sec());
                presented_paused.push_back(tel.paused);
            }
            std::vector<PlayerEvent> poll_events() override {
                // After 2 normal frames, send 2 StepForward events (first pauses & steps 1, second steps 1), then Quit
                if (presented_pts.size() == 2 && step_events_sent_ == 0) {
                    ++step_events_sent_;
                    return { PlayerEvent::StepForward };
                }
                if (presented_pts.size() == 3 && step_events_sent_ == 1) {
                    ++step_events_sent_;
                    return { PlayerEvent::StepForward };
                }
                if (presented_pts.size() >= 4 && step_events_sent_ == 2) {
                    ++step_events_sent_;
                    return { PlayerEvent::Quit };
                }
                return {};
            }
            void set_osd_visible(bool) override {}
            bool is_osd_visible() const noexcept override { return true; }
            void close() noexcept override {}
        private:
            int step_events_sent_ = 0;
        };

        auto shared_clock = std::make_shared<PlaybackClock>();
        StepMockSource src;
        StepMockDisplay disp;
        PlaybackEngine engine(src, &disp, nullptr);

        PlaybackEngineOptions opts;
        opts.enable_audio = false;
        opts.realtime_pacing = false;
        opts.external_clock = shared_clock;

        const auto summary = engine.run("mock://step", opts);
        EXPECT(summary.frames_rendered == 4);
        EXPECT(summary.step_count == 2);
        EXPECT(shared_clock->is_paused());
        EXPECT(std::abs(shared_clock->now_sec() - (3.0 / 25.0)) < 1e-6);
        EXPECT(disp.presented_paused.size() == 4);
        EXPECT(disp.presented_paused[2]);
        EXPECT(disp.presented_paused[3]);

        // 3. Second independent PlaybackEngine following the same shared_clock without mutating it
        shared_clock->set_paused(false);
        shared_clock->set_sec(0.5);
        StepMockSource src2;
        StepMockDisplay disp2;
        PlaybackEngine follower(src2, &disp2, nullptr);
        PlaybackEngineOptions fopts;
        fopts.enable_audio = false;
        fopts.realtime_pacing = false;
        fopts.max_frames = 3;
        fopts.external_clock = shared_clock;
        fopts.external_clock_is_follower = true;
        const auto fsum = follower.run("mock://follower", fopts);
        EXPECT(fsum.frames_rendered == 3);
        // Follower did not reset shared_clock back to 0.0
        EXPECT(shared_clock->now_sec() >= 0.49);

        // 4. Deterministic auto-step mode resumes automatically once auto_step_count finishes
        class QuietDisplay final : public IVideoDisplay {
        public:
            void open(const std::string&, int, int) override {}
            void present(const VideoFrame&, const PlaybackTelemetry&) override {}
            std::vector<PlayerEvent> poll_events() override { return {}; }
            void set_osd_visible(bool) override {}
            bool is_osd_visible() const noexcept override { return true; }
            void close() noexcept override {}
        };
        StepMockSource src3;
        QuietDisplay disp3;
        PlaybackEngine auto_step_engine(src3, &disp3, nullptr);
        PlaybackEngineOptions aopts;
        aopts.enable_audio = false;
        aopts.realtime_pacing = false;
        aopts.auto_step_after_frames = 2;
        aopts.auto_step_count = 2;
        aopts.max_frames = 6;  // > 2 + 2; must auto-resume and finish 6 frames without hanging
        const auto asum = auto_step_engine.run("mock://auto-step-resume", aopts);
        EXPECT(asum.frames_rendered == 6);
        EXPECT(asum.step_count == 2);
    }
}

void test_video_encode_mux() {
    using namespace mff::adapters::ffmpeg;

    const auto tmp_dir = std::filesystem::temp_directory_path() / "mff_v041_encode_test";
    std::filesystem::create_directories(tmp_dir);
    const auto mp4_path = (tmp_dir / "syn_enc.mp4").string();
    const auto hw_mp4_path = (tmp_dir / "syn_hw.mp4").string();

    EncodeMuxOptions opts;
    opts.output_path = mp4_path;
    opts.width = 160;
    opts.height = 120;
    opts.fps = 25;
    opts.frame_count = 30;
    opts.bitrate_bps = 400000;
    opts.gop_size = 10;
    opts.tag_bt709 = true;

    FfmpegVideoMuxEncoder encoder;
    const auto rep = encoder.encode_synthetic(opts);
    EXPECT(rep.frames_encoded == 30);
    EXPECT(rep.packets_written >= 28);
    EXPECT(rep.output_bytes > 1000);
    EXPECT(rep.codec_time_base.num == 1 && rep.codec_time_base.den == 25);
    EXPECT(rep.stream_time_base.valid());

    // Round-trip probe verification via FfmpegMediaProbe
    FfmpegMediaProbe probe;
    const auto info = probe.probe(mp4_path);
    EXPECT(info.duration_sec >= 1.0);
    bool found_video = false;
    for (const auto& s : info.streams) {
        if (s.type == mff::domain::MediaType::Video && s.video) {
            found_video = true;
            EXPECT(s.video->width == 160);
            EXPECT(s.video->height == 120);
        }
    }
    EXPECT(found_video);

    // SW vs HW compare smoke (falls back gracefully to SW with hw_attempts if no GPU encoder)
    opts.hw_encoder = "vaapi";
    const auto cmp = encoder.compare_sw_vs_hw(opts, mp4_path, hw_mp4_path);
    EXPECT(cmp.sw.frames_encoded == 30);
    EXPECT(cmp.hw.frames_encoded == 30);
    EXPECT(cmp.hw.used_hw_encoder || (cmp.hw.fell_back_to_sw && !cmp.hw.hw_attempts.empty()));

    std::filesystem::remove_all(tmp_dir);
}

void test_timeline_inspector_and_mcp() {
    using namespace mff::adapters::ffmpeg;

    // 1. Synthetic 60-frame GOP=15 timeline inspection
    {
        FfmpegTimelineInspector inspector;
        TimelineInspectOptions opts;
        opts.max_packets = 200;
        opts.include_packets = true;
        const auto rep = inspector.inspect_synthetic(opts);
        EXPECT(rep.schema_version == "1.0");
        EXPECT(rep.video_packets == 60);
        EXPECT(rep.keyframe_count == 4);
        EXPECT(rep.gops.size() == 4);
        EXPECT(rep.min_gop_frames == 15);
        EXPECT(rep.max_gop_frames == 15);
        EXPECT(rep.dts_monotonic);
        EXPECT(rep.video_time_base.valid());
        EXPECT(rep.packets.size() == 60);
        const std::string json = mff::domain::format_timeline_report_json(rep, false);
        EXPECT(json.find("\"gop_count\":4") != std::string::npos);
    }

    // 2. MCP inspect_timeline registration + --allow-dir sandbox enforcement
    {
        const auto sandbox = std::filesystem::temp_directory_path() / "mff_v042_mcp_sandbox";
        std::filesystem::create_directories(sandbox);
        mff::adapters::mcp::McpServerOptions sopts;
        sopts.allowed_dirs.push_back(sandbox);
        mff::adapters::mcp::McpStdioServer server(sopts);

        const auto list_resp = server.handle_line(
            R"({"jsonrpc":"2.0","id":1,"method":"tools/list","params":{}})");
        EXPECT(list_resp.find("\"inspect_timeline\"") != std::string::npos);

        const auto escape_resp = server.handle_line(
            R"({"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"inspect_timeline","arguments":{"uri":"../outside.mp4"}}})");
        EXPECT(escape_resp.find("\"isError\":true") != std::string::npos);
        EXPECT(escape_resp.find("Access denied") != std::string::npos);

        std::filesystem::remove_all(sandbox);
    }
}

void test_decode_and_seek_benchmark() {
    using namespace mff::adapters::ffmpeg;

    FfmpegBenchmarkRunner runner;
    BenchmarkOptions opts;
    opts.decode_frames = 30;
    opts.hw_mode = mff::domain::HwAccelMode::Auto;
    opts.seek_targets_sec = { 0.45, 1.35, 2.25 };

    const auto rep = runner.run_synthetic(opts);
    EXPECT(rep.schema_version == "1.0");
    EXPECT(rep.sw_decode.frames_decoded == 30);
    EXPECT(rep.sw_decode.fps > 0.0);
    EXPECT(rep.hw_decode.frames_decoded == 30);
    EXPECT(rep.seek_samples.size() == 3);
    // 30fps frame duration is 33.3ms; seek accuracy should stay within ~2 frames
    EXPECT(rep.max_abs_seek_error_ms < 80.0);
    EXPECT(rep.mean_seek_latency_ms >= 0.0);

    const std::string json = format_benchmark_report_json(rep);
    EXPECT(json.find("\"schema_version\":\"1.0\"") != std::string::npos);
    EXPECT(json.find("\"mean_abs_error_ms\":") != std::string::npos);
}

}  // namespace

int main() {
    try {
        test_json_escape();
        test_memory_byte_stream();
        test_wav_file_sink_header();
        test_mcp_protocol_and_validation();
        test_playback_clock();
        test_telemetry_tracker();
        test_bounded_serial_queue();
        test_playback_engine_mock_av_and_seek();
        test_playback_engine_rapid_seek_and_paused_preview();
        test_mini_json_hardening();
        test_avio_throwing_stream_caught();
        test_mcp_allow_dir_sandbox();
        test_ffmpeg_logging_and_hw_fallback_diagnostics();
        test_software_scaler_suite();
        test_probe_v031_and_mcp_diagnostics();
        test_audio_filter_pipeline();
        test_video_filter_graph();
        test_quality_analysis_and_mcp_qc();
        test_integer_timestamp_shared_clock_and_frame_step();
        test_video_encode_mux();
        test_timeline_inspector_and_mcp();
        test_decode_and_seek_benchmark();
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
