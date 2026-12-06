#include "mff/adapters/mcp/mcp_server.hpp"
#include "mini_json.hpp"

#include "mff/adapters/ffmpeg/ffmpeg_audio_decoder.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_media_probe.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_png_sink.hpp"
#include "mff/adapters/ffmpeg/ffmpeg_video_decoder.hpp"
#include "mff/adapters/file/wav_file_sink.hpp"
#include "mff/application/decode_video.hpp"
#include "mff/application/extract_audio.hpp"
#include "mff/application/probe_media.hpp"
#include "mff/domain/json_util.hpp"

#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>

namespace mff::adapters::mcp {

namespace {

using domain::json_escape;

std::string jsonrpc_ok(const std::string& id_json, const std::string& result_json) {
    return "{\"jsonrpc\":\"2.0\",\"id\":" + id_json + ",\"result\":" + result_json + "}";
}

std::string jsonrpc_error(const std::string& id_json, int code, const std::string& message) {
    return "{\"jsonrpc\":\"2.0\",\"id\":" + id_json + ",\"error\":{\"code\":" +
           std::to_string(code) + ",\"message\":\"" + json_escape(message) + "\"}}";
}

std::string tool_text_result(const std::string& text, bool is_error = false) {
    return "{\"content\":[{\"type\":\"text\",\"text\":\"" + json_escape(text) +
           "\"}],\"isError\":" + (is_error ? "true" : "false") + "}";
}

domain::HwAccelMode parse_hw_mode(const std::string& s) {
    if (s == "none" || s == "sw") return domain::HwAccelMode::None;
    if (s == "d3d11va")           return domain::HwAccelMode::D3D11VA;
    if (s == "cuda")              return domain::HwAccelMode::CUDA;
    if (s == "vaapi")             return domain::HwAccelMode::VAAPI;
    if (s == "videotoolbox")      return domain::HwAccelMode::VideoToolbox;
    return domain::HwAccelMode::Auto;
}

std::string format_media_info_json(const domain::MediaInfo& info) {
    std::ostringstream oss;
    oss << "{"
        << "\"input\":\"" << json_escape(info.input_uri) << "\","
        << "\"format\":\"" << json_escape(info.format_name) << "\","
        << "\"format_long\":\"" << json_escape(info.format_long_name) << "\","
        << "\"duration_sec\":" << std::fixed << std::setprecision(3) << info.duration_sec << ","
        << "\"bitrate\":" << info.bitrate << ","
        << "\"streams\":[";
    for (std::size_t i = 0; i < info.streams.size(); ++i) {
        const auto& s = info.streams[i];
        if (i > 0) oss << ",";
        oss << "{"
            << "\"index\":" << s.index << ","
            << "\"type\":\"" << domain::to_string(s.type) << "\","
            << "\"codec\":\"" << json_escape(s.codec_name) << "\","
            << "\"bitrate\":" << s.bitrate;
        if (s.video) {
            oss << ",\"width\":" << s.video->width
                << ",\"height\":" << s.video->height
                << ",\"pix_fmt\":\"" << json_escape(s.video->pixel_format) << "\""
                << ",\"fps\":" << std::fixed << std::setprecision(3) << s.video->fps;
        } else if (s.audio) {
            oss << ",\"sample_rate\":" << s.audio->sample_rate
                << ",\"channels\":" << s.audio->channels
                << ",\"channel_layout\":\"" << json_escape(s.audio->channel_layout) << "\""
                << ",\"sample_fmt\":\"" << json_escape(s.audio->sample_format) << "\"";
        }
        oss << "}";
    }
    oss << "]}";
    return oss.str();
}

std::string build_tools_list_json() {
    return R"json({"tools":[)json"
           R"json({"name":"probe_media",)json"
           R"json("description":"Inspect container format, duration, bitrate, and video/audio/subtitle stream metadata via native FFmpeg libavformat/libavcodec.",)json"
           R"json("inputSchema":{"type":"object","properties":{"uri":{"type":"string","description":"Local media file path or stream URL"}},"required":["uri"]}},)json"
           R"json({"name":"extract_keyframes",)json"
           R"json("description":"Extract video keyframes as individual PNG images using native FFmpeg decoding with automatic GPU hardware acceleration and SW fallback.",)json"
           R"json("inputSchema":{"type":"object","properties":{)json"
           R"json("uri":{"type":"string","description":"Local video file path or stream URL"},)json"
           R"json("output_dir":{"type":"string","description":"Directory to save PNG keyframes (default: ./mff_keyframes)"},)json"
           R"json("max_frames":{"type":"integer","description":"Maximum number of keyframes to extract (1-20, default: 5)"},)json"
           R"json("hw_accel":{"type":"string","description":"Hardware backend: auto, d3d11va, cuda, vaapi, videotoolbox, or none (default: auto)"})json"
           R"json(},"required":["uri"]}},)json"
           R"json({"name":"extract_audio_wav",)json"
           R"json("description":"Decode and resample audio from a media file into a clean RIFF/WAVE PCM file (defaults to 16kHz Mono for speech AI pipelines).",)json"
           R"json("inputSchema":{"type":"object","properties":{)json"
           R"json("uri":{"type":"string","description":"Local media file path or stream URL"},)json"
           R"json("output_path":{"type":"string","description":"Output WAV file path (default: ./mff_audio.wav)"},)json"
           R"json("sample_rate":{"type":"integer","description":"Target sample rate in Hz (default: 16000)"},)json"
           R"json("channels":{"type":"integer","description":"Target channel count: 1 (mono) or 2 (stereo), default: 1"},)json"
           R"json("max_seconds":{"type":"number","description":"Optional duration limit in seconds (0 = full audio)"})json"
           R"json(},"required":["uri"]}})json"
           R"json(]})json";
}

std::string call_tool(const std::string& name, const JsonValue* args) {
    auto get_str = [&](const char* key, const std::string& def = "") -> std::string {
        if (!args) return def;
        const auto* v = args->find(key);
        return v ? v->as_string(def) : def;
    };
    auto get_int = [&](const char* key, int64_t def) -> int64_t {
        if (!args) return def;
        const auto* v = args->find(key);
        return v ? v->as_int(def) : def;
    };
    auto get_num = [&](const char* key, double def) -> double {
        if (!args) return def;
        const auto* v = args->find(key);
        return v ? v->as_number(def) : def;
    };

    if (name == "probe_media") {
        const std::string uri = get_str("uri");
        if (uri.empty()) return tool_text_result("Missing required argument: uri", true);

        adapters::ffmpeg::FfmpegMediaProbe probe_adapter;
        application::ProbeMediaUseCase use_case(probe_adapter);
        const auto info = use_case.execute(uri);
        return tool_text_result(format_media_info_json(info));
    }

    if (name == "extract_keyframes") {
        const std::string uri = get_str("uri");
        if (uri.empty()) return tool_text_result("Missing required argument: uri", true);

        const std::filesystem::path output_dir = get_str("output_dir", "mff_keyframes");
        const int64_t raw_max = std::clamp<int64_t>(get_int("max_frames", 5), 1, 20);
        const std::string hw = get_str("hw_accel", "auto");

        domain::VideoDecodeOptions opts;
        opts.output_format = domain::PixelFormat::RGB24;
        opts.keyframes_only = true;
        opts.max_frames = static_cast<std::size_t>(raw_max);
        opts.hw_accel = parse_hw_mode(hw);

        adapters::ffmpeg::FfmpegVideoDecoder decoder;
        adapters::ffmpeg::FfmpegPngSink png_sink(output_dir);
        application::DecodeVideoUseCase use_case(decoder, png_sink);
        const auto stats = use_case.execute_with_stats(uri, opts);

        std::ostringstream oss;
        oss << "{"
            << "\"input\":\"" << json_escape(uri) << "\","
            << "\"output_dir\":\"" << json_escape(std::filesystem::absolute(output_dir).string()) << "\","
            << "\"backend\":\"" << json_escape(stats.backend_name) << "\","
            << "\"used_hw_accel\":" << (stats.used_hw_accel ? "true" : "false") << ","
            << "\"width\":" << stats.width << ","
            << "\"height\":" << stats.height << ","
            << "\"frames\":" << stats.frames_delivered << ","
            << "\"elapsed_ms\":" << std::fixed << std::setprecision(2) << stats.elapsed_ms << ","
            << "\"files\":[";
        for (std::size_t i = 0; i < png_sink.saved_files().size(); ++i) {
            if (i > 0) oss << ",";
            oss << "\"" << json_escape(std::filesystem::absolute(png_sink.saved_files()[i]).string()) << "\"";
        }
        oss << "]}";
        return tool_text_result(oss.str());
    }

    if (name == "extract_audio_wav") {
        const std::string uri = get_str("uri");
        if (uri.empty()) return tool_text_result("Missing required argument: uri", true);

        const std::filesystem::path output_path = get_str("output_path", "mff_audio.wav");
        domain::AudioDecodeOptions opts;
        opts.target_sample_rate = static_cast<int>(std::clamp<int64_t>(get_int("sample_rate", 16000), 8000, 192000));
        opts.target_channels = static_cast<int>(std::clamp<int64_t>(get_int("channels", 1), 1, 2));
        opts.max_duration_sec = std::max(0.0, get_num("max_seconds", 0.0));

        adapters::ffmpeg::FfmpegAudioDecoder decoder;
        adapters::file::WavFileSink wav_sink(output_path);
        application::ExtractAudioUseCase use_case(decoder, wav_sink);
        const auto stats = use_case.execute(uri, opts);

        std::ostringstream oss;
        oss << "{"
            << "\"input\":\"" << json_escape(uri) << "\","
            << "\"output_wav\":\"" << json_escape(std::filesystem::absolute(wav_sink.output_path()).string()) << "\","
            << "\"codec\":\"" << json_escape(stats.codec_name) << "\","
            << "\"output_sample_rate\":" << stats.output_sample_rate << ","
            << "\"output_channels\":" << stats.output_channels << ","
            << "\"duration_sec\":" << std::fixed << std::setprecision(3) << stats.duration_sec << ","
            << "\"pcm_bytes\":" << wav_sink.bytes_written() << ","
            << "\"elapsed_ms\":" << std::fixed << std::setprecision(2) << stats.elapsed_ms
            << "}";
        return tool_text_result(oss.str());
    }

    return tool_text_result("Unknown tool: " + name, true);
}

}  // namespace

std::string McpStdioServer::handle_line(const std::string& line) {
    if (line.empty()) {
        return "";
    }

    JsonValue req;
    try {
        req = MiniJsonParser::parse(line);
    } catch (const std::exception& ex) {
        return jsonrpc_error("null", -32700, std::string("Parse error: ") + ex.what());
    }

    const JsonValue* id_val = req.find("id");
    const JsonValue* method_val = req.find("method");
    if (!method_val || !method_val->is_string()) {
        if (!id_val) return "";
        return jsonrpc_error(id_val->serialize(), -32600, "Invalid Request: missing method");
    }

    // JSON-RPC 2.0 notifications omit "id" and must NOT receive a response.
    if (!id_val) {
        return "";
    }

    const std::string id_json = id_val->serialize();
    const std::string method = method_val->as_string();
    const JsonValue* params = req.find("params");

    try {
        if (method == "initialize") {
            std::string proto = "2024-11-05";
            if (params) {
                if (const auto* pv = params->find("protocolVersion"); pv && pv->is_string()) {
                    proto = pv->as_string();
                }
            }
            const std::string result =
                "{\"protocolVersion\":\"" + json_escape(proto) +
                "\",\"capabilities\":{\"tools\":{}},"
                "\"serverInfo\":{\"name\":\"modern-ffmpeg-cpp\",\"version\":\"0.1.0\"}}";
            return jsonrpc_ok(id_json, result);
        }

        if (method == "ping") {
            return jsonrpc_ok(id_json, "{}");
        }

        if (method == "tools/list") {
            return jsonrpc_ok(id_json, build_tools_list_json());
        }

        if (method == "tools/call") {
            if (!params || !params->is_object()) {
                return jsonrpc_error(id_json, -32602, "Invalid params for tools/call");
            }
            const auto* name_val = params->find("name");
            if (!name_val || !name_val->is_string()) {
                return jsonrpc_error(id_json, -32602, "Missing tool name");
            }
            const JsonValue* args = params->find("arguments");
            return jsonrpc_ok(id_json, call_tool(name_val->as_string(), args));
        }

        return jsonrpc_error(id_json, -32601, "Method not found: " + method);
    } catch (const std::exception& ex) {
        if (method == "tools/call") {
            return jsonrpc_ok(id_json, tool_text_result(ex.what(), true));
        }
        return jsonrpc_error(id_json, -32603, ex.what());
    }
}

void McpStdioServer::run(std::istream& in, std::ostream& out) {
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) {
            continue;
        }
        const std::string response = handle_line(line);
        if (!response.empty()) {
            out << response << "\n";
            out.flush();
        }
    }
}

}  // namespace mff::adapters::mcp
