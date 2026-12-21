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
#include "mff/domain/version.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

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
           R"json("description":"Extract video keyframes or exact frames as PNG images with flexible timestamp seeking (timestamps_sec, start_sec/end_sec, interval_sec, even_spread), optional max_width downscaling, and automatic GPU HWAccel + SW fallback.",)json"
           R"json("inputSchema":{"type":"object","properties":{)json"
           R"json("uri":{"type":"string","description":"Local video file path or stream URL"},)json"
           R"json("output_dir":{"type":"string","description":"Directory to save PNG files (default: ./mff_keyframes)"},)json"
           R"json("timestamps_sec":{"type":"array","items":{"type":"number"},"description":"Explicit seek timestamps in seconds, e.g. [10, 20, 30]"},)json"
           R"json("start_sec":{"type":"number","description":"Start time in seconds for range or interval extraction (default: 0)"},)json"
           R"json("end_sec":{"type":"number","description":"End time in seconds (0 = end of video)"},)json"
           R"json("interval_sec":{"type":"number","description":"Extract one frame every N seconds across [start_sec, end_sec]"},)json"
           R"json("even_spread":{"type":"boolean","description":"Evenly sample max_frames across the video or [start_sec, end_sec] (default: false)"},)json"
           R"json("max_frames":{"type":"integer","description":"Maximum frames to extract (1-30, default: 5)"},)json"
           R"json("keyframes_only":{"type":"boolean","description":"True for ultra-fast keyframe decode, false for frame-accurate PTS decode (default: true)"},)json"
           R"json("max_width":{"type":"integer","description":"Optional max output width in pixels preserving aspect ratio (0 = original, e.g. 1280 for 4K AI analysis)"},)json"
           R"json("hw_accel":{"type":"string","description":"Hardware backend: auto, d3d11va, cuda, vaapi, videotoolbox, or none (default: auto)"})json"
           R"json(},"required":["uri"]}},)json"
           R"json({"name":"extract_audio_wav",)json"
           R"json("description":"Decode and resample audio from a media file into a clean RIFF/WAVE PCM file (defaults to 16kHz Mono for speech AI pipelines). Supports start_sec seeking and stream_index selection.",)json"
           R"json("inputSchema":{"type":"object","properties":{)json"
           R"json("uri":{"type":"string","description":"Local media file path or stream URL"},)json"
           R"json("output_path":{"type":"string","description":"Output WAV file path (default: ./mff_audio.wav)"},)json"
           R"json("sample_rate":{"type":"integer","description":"Target sample rate in Hz (8000-192000, default: 16000)"},)json"
           R"json("channels":{"type":"integer","description":"Target channel count: 1 (mono) or 2 (stereo), default: 1"},)json"
           R"json("start_sec":{"type":"number","description":"Start time in seconds to seek before extracting (default: 0)"},)json"
           R"json("max_seconds":{"type":"number","description":"Optional duration limit in seconds (0 = full audio)"},)json"
           R"json("stream_index":{"type":"integer","description":"Optional explicit audio stream index (-1 = auto best stream)"})json"
           R"json(},"required":["uri"]}})json"
           R"json(]})json";
}

bool has_uri_scheme(const std::string& s) noexcept {
    const auto pos = s.find("://");
    if (pos == std::string::npos || pos == 0 || pos > 12) {
        return false;
    }
    for (std::size_t i = 0; i < pos; ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (!std::isalnum(c) && c != '+' && c != '-' && c != '.') {
            return false;
        }
    }
    return true;
}

bool is_path_within_dir(const std::filesystem::path& candidate, const std::filesystem::path& base_dir) {
    std::error_code ec;
    const auto norm_base = std::filesystem::weakly_canonical(std::filesystem::absolute(base_dir, ec), ec);
    if (ec) return false;
    const auto norm_cand = std::filesystem::weakly_canonical(std::filesystem::absolute(candidate, ec), ec);
    if (ec) return false;

    auto base_it = norm_base.begin();
    auto cand_it = norm_cand.begin();
    for (; base_it != norm_base.end(); ++base_it, ++cand_it) {
        if (cand_it == norm_cand.end()) {
            return false;
        }
        if (*base_it != *cand_it) {
            return false;
        }
    }
    return true;
}

std::string validate_sandbox_path(
    const std::string& raw_path,
    const char* field_name,
    const McpServerOptions& options,
    bool reject_uri_scheme) {
    if (options.allowed_dirs.empty()) {
        return "";
    }
    if (reject_uri_scheme && has_uri_scheme(raw_path)) {
        return std::string("Access denied for ") + field_name +
               ": network/URI schemes are blocked when --allow-dir is active";
    }
    const std::filesystem::path p(raw_path);
    for (const auto& dir : options.allowed_dirs) {
        if (is_path_within_dir(p, dir)) {
            return "";
        }
    }
    return std::string("Access denied for ") + field_name +
           ": path escapes configured --allow-dir sandbox (" + raw_path + ")";
}

std::string call_tool(
    const std::string& name,
    const JsonValue* args,
    const McpServerOptions& options) {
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
    auto get_bool = [&](const char* key, bool def) -> bool {
        if (!args) return def;
        const auto* v = args->find(key);
        return (v && v->is_bool()) ? std::get<bool>(v->value) : def;
    };

    if (name == "probe_media") {
        const std::string uri = get_str("uri");
        if (uri.empty()) return tool_text_result("Missing required argument: uri", true);
        if (const auto err = validate_sandbox_path(uri, "uri", options, true); !err.empty()) {
            return tool_text_result(err, true);
        }

        adapters::ffmpeg::FfmpegMediaProbe probe_adapter;
        application::ProbeMediaUseCase use_case(probe_adapter);
        const auto info = use_case.execute(uri);
        return tool_text_result(format_media_info_json(info));
    }

    if (name == "extract_keyframes") {
        const std::string uri = get_str("uri");
        if (uri.empty()) return tool_text_result("Missing required argument: uri", true);

        const std::string out_dir_str = get_str("output_dir", "mff_keyframes");
        if (const auto err = validate_sandbox_path(uri, "uri", options, true); !err.empty()) {
            return tool_text_result(err, true);
        }
        if (const auto err = validate_sandbox_path(out_dir_str, "output_dir", options, false); !err.empty()) {
            return tool_text_result(err, true);
        }
        const std::filesystem::path output_dir = out_dir_str;
        const int64_t raw_max = std::clamp<int64_t>(get_int("max_frames", 5), 1, 30);

        domain::VideoDecodeOptions opts;
        opts.output_format = domain::PixelFormat::RGB24;
        opts.keyframes_only = get_bool("keyframes_only", true);
        opts.max_frames = static_cast<std::size_t>(raw_max);
        opts.hw_accel = parse_hw_mode(get_str("hw_accel", "auto"));
        opts.start_sec = get_num("start_sec", 0.0);
        opts.end_sec = get_num("end_sec", 0.0);
        opts.interval_sec = get_num("interval_sec", 0.0);
        opts.even_spread = get_bool("even_spread", false);
        opts.max_width = static_cast<int>(get_int("max_width", 0));

        if (args) {
            if (const auto* ts_val = args->find("timestamps_sec")) {
                if (!ts_val->is_array()) {
                    return tool_text_result("Invalid timestamps_sec: expected an array of numbers", true);
                }
                const auto& arr = std::get<JsonValue::Array>(ts_val->value);
                for (const auto& item : arr) {
                    if (!item.is_number()) {
                        return tool_text_result("Invalid timestamps_sec element: expected number", true);
                    }
                    opts.timestamps_sec.push_back(item.as_number());
                }
                if (opts.timestamps_sec.size() > opts.max_frames && !args->find("max_frames")) {
                    opts.max_frames = std::min<std::size_t>(opts.timestamps_sec.size(), 30);
                }
            }
        }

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

        const std::string out_path_str = get_str("output_path", "mff_audio.wav");
        if (const auto err = validate_sandbox_path(uri, "uri", options, true); !err.empty()) {
            return tool_text_result(err, true);
        }
        if (const auto err = validate_sandbox_path(out_path_str, "output_path", options, false); !err.empty()) {
            return tool_text_result(err, true);
        }
        const std::filesystem::path output_path = out_path_str;
        domain::AudioDecodeOptions opts;
        opts.target_sample_rate = static_cast<int>(std::clamp<int64_t>(get_int("sample_rate", 16000), 8000, 192000));
        opts.target_channels = static_cast<int>(get_int("channels", 1));
        opts.start_sec = get_num("start_sec", 0.0);
        opts.max_duration_sec = get_num("max_seconds", 0.0);
        opts.stream_index = static_cast<int>(get_int("stream_index", -1));

        adapters::ffmpeg::FfmpegAudioDecoder decoder;
        adapters::file::WavFileSink wav_sink(output_path);
        application::ExtractAudioUseCase use_case(decoder, wav_sink);
        const auto stats = use_case.execute(uri, opts);

        std::ostringstream oss;
        oss << "{"
            << "\"input\":\"" << json_escape(uri) << "\","
            << "\"output_wav\":\"" << json_escape(std::filesystem::absolute(wav_sink.output_path()).string()) << "\","
            << "\"codec\":\"" << json_escape(stats.codec_name) << "\","
            << "\"start_sec\":" << std::fixed << std::setprecision(3) << opts.start_sec << ","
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

McpStdioServer::McpStdioServer(McpServerOptions options)
    : options_(std::move(options)) {}

std::string McpStdioServer::handle_line(const std::string& line) {
    if (line.empty()) return "";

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
    if (!id_val) return "";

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
                "\"serverInfo\":{\"name\":\"modern-ffmpeg-cpp\",\"version\":\"" +
                std::string(domain::kVersion) + "\"}}";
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
            return jsonrpc_ok(id_json, call_tool(name_val->as_string(), args, options_));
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
        if (line.empty()) continue;
        const std::string response = handle_line(line);
        if (!response.empty()) {
            out << response << "\n";
            out.flush();
        }
    }
}

}  // namespace mff::adapters::mcp
