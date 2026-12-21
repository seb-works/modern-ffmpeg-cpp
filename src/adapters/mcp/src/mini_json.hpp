#pragma once

// Minimal zero-dependency RFC 8259 JSON parser for stdio JSON-RPC 2.0 (MCP).
// Hardened with recursion depth limit, strict RFC 8259 number validation,
// and full UTF-16 surrogate pair decoding.

#include "mff/domain/json_util.hpp"

#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace mff::adapters::mcp {

struct JsonValue {
    using Object = std::map<std::string, JsonValue>;
    using Array  = std::vector<JsonValue>;
    using Storage = std::variant<std::nullptr_t, bool, double, std::string, Array, Object>;

    Storage value = nullptr;

    bool is_null()   const noexcept { return std::holds_alternative<std::nullptr_t>(value); }
    bool is_bool()   const noexcept { return std::holds_alternative<bool>(value); }
    bool is_number() const noexcept { return std::holds_alternative<double>(value); }
    bool is_string() const noexcept { return std::holds_alternative<std::string>(value); }
    bool is_array()  const noexcept { return std::holds_alternative<Array>(value); }
    bool is_object() const noexcept { return std::holds_alternative<Object>(value); }

    std::string as_string(const std::string& fallback = "") const {
        return is_string() ? std::get<std::string>(value) : fallback;
    }

    double as_number(double fallback = 0.0) const {
        return is_number() ? std::get<double>(value) : fallback;
    }

    int64_t as_int(int64_t fallback = 0) const {
        return is_number() ? static_cast<int64_t>(std::get<double>(value)) : fallback;
    }

    const JsonValue* find(const std::string& key) const {
        if (!is_object()) return nullptr;
        const auto& obj = std::get<Object>(value);
        auto it = obj.find(key);
        return (it != obj.end()) ? &it->second : nullptr;
    }

    std::string serialize() const {
        if (is_null()) return "null";
        if (is_bool()) return std::get<bool>(value) ? "true" : "false";
        if (is_number()) {
            const double d = std::get<double>(value);
            const auto i = static_cast<int64_t>(d);
            if (static_cast<double>(i) == d) {
                return std::to_string(i);
            }
            return std::to_string(d);
        }
        if (is_string()) {
            return "\"" + domain::json_escape(std::get<std::string>(value)) + "\"";
        }
        if (is_array()) {
            std::string out = "[";
            const auto& arr = std::get<Array>(value);
            for (std::size_t i = 0; i < arr.size(); ++i) {
                if (i > 0) out += ",";
                out += arr[i].serialize();
            }
            out += "]";
            return out;
        }
        std::string out = "{";
        const auto& obj = std::get<Object>(value);
        bool first = true;
        for (const auto& [k, v] : obj) {
            if (!first) out += ",";
            first = false;
            out += "\"" + domain::json_escape(k) + "\":" + v.serialize();
        }
        out += "}";
        return out;
    }
};

class MiniJsonParser {
public:
    static constexpr std::size_t kMaxDepth = 64;

    static JsonValue parse(const std::string& text) {
        MiniJsonParser p(text);
        p.skip_ws();
        JsonValue v = p.parse_value();
        p.skip_ws();
        if (p.pos_ != p.s_.size()) {
            throw std::runtime_error("Trailing characters in JSON");
        }
        return v;
    }

private:
    struct DepthGuard {
        std::size_t& depth;
        explicit DepthGuard(std::size_t& d) : depth(d) {
            if (++depth > kMaxDepth) {
                throw std::runtime_error("JSON nesting depth exceeds maximum (64)");
            }
        }
        ~DepthGuard() { --depth; }
    };

    explicit MiniJsonParser(const std::string& s) : s_(s) {}

    void skip_ws() {
        while (pos_ < s_.size() &&
               (s_[pos_] == ' ' || s_[pos_] == '\t' || s_[pos_] == '\r' || s_[pos_] == '\n')) {
            ++pos_;
        }
    }

    char peek() const {
        if (pos_ >= s_.size()) throw std::runtime_error("Unexpected end of JSON");
        return s_[pos_];
    }

    char get() {
        char c = peek();
        ++pos_;
        return c;
    }

    unsigned int parse_hex4() {
        if (pos_ + 4 > s_.size()) {
            throw std::runtime_error("Invalid \\u escape: truncated");
        }
        unsigned int code = 0;
        for (int i = 0; i < 4; ++i) {
            const char ch = s_[pos_++];
            code <<= 4;
            if (ch >= '0' && ch <= '9') {
                code |= static_cast<unsigned int>(ch - '0');
            } else if (ch >= 'a' && ch <= 'f') {
                code |= static_cast<unsigned int>(10 + (ch - 'a'));
            } else if (ch >= 'A' && ch <= 'F') {
                code |= static_cast<unsigned int>(10 + (ch - 'A'));
            } else {
                throw std::runtime_error("Invalid hex digit in \\u escape");
            }
        }
        return code;
    }

    static void append_utf8(std::string& out, unsigned int cp) {
        if (cp < 0x80) {
            out.push_back(static_cast<char>(cp));
        } else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0x10FFFF) {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            throw std::runtime_error("Invalid Unicode code point");
        }
    }

    JsonValue parse_value() {
        skip_ws();
        const char c = peek();
        if (c == '{') return parse_object();
        if (c == '[') return parse_array();
        if (c == '"') return JsonValue{ parse_string() };
        if (c == 't') { expect("true");  return JsonValue{ true }; }
        if (c == 'f') { expect("false"); return JsonValue{ false }; }
        if (c == 'n') { expect("null");  return JsonValue{ nullptr }; }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return parse_number();
        throw std::runtime_error(std::string("Unexpected JSON token: ") + c);
    }

    void expect(const char* lit) {
        for (const char* p = lit; *p; ++p) {
            if (get() != *p) throw std::runtime_error(std::string("Expected ") + lit);
        }
    }

    std::string parse_string() {
        if (get() != '"') throw std::runtime_error("Expected '\"'");
        std::string out;
        while (true) {
            char c = get();
            if (c == '"') break;
            if (static_cast<unsigned char>(c) < 0x20) {
                throw std::runtime_error("Unescaped control character in JSON string");
            }
            if (c == '\\') {
                char e = get();
                switch (e) {
                    case '"':  out.push_back('"');  break;
                    case '\\': out.push_back('\\'); break;
                    case '/':  out.push_back('/');  break;
                    case 'b':  out.push_back('\b'); break;
                    case 'f':  out.push_back('\f'); break;
                    case 'n':  out.push_back('\n'); break;
                    case 'r':  out.push_back('\r'); break;
                    case 't':  out.push_back('\t'); break;
                    case 'u': {
                        unsigned int code = parse_hex4();
                        if (code >= 0xD800 && code <= 0xDBFF) {
                            // High surrogate must be followed by \uXXXX low surrogate
                            if (pos_ + 2 > s_.size() || s_[pos_] != '\\' || s_[pos_ + 1] != 'u') {
                                throw std::runtime_error("Unpaired UTF-16 high surrogate in JSON string");
                            }
                            pos_ += 2;
                            const unsigned int low = parse_hex4();
                            if (low < 0xDC00 || low > 0xDFFF) {
                                throw std::runtime_error("Invalid UTF-16 low surrogate in JSON string");
                            }
                            const unsigned int cp = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                            append_utf8(out, cp);
                        } else if (code >= 0xDC00 && code <= 0xDFFF) {
                            throw std::runtime_error("Unpaired UTF-16 low surrogate in JSON string");
                        } else {
                            append_utf8(out, code);
                        }
                        break;
                    }
                    default:
                        throw std::runtime_error("Invalid JSON escape sequence");
                }
            } else {
                out.push_back(c);
            }
        }
        return out;
    }

    JsonValue parse_number() {
        // Strict RFC 8259 number grammar: -?(0|[1-9][0-9]*)(\.[0-9]+)?([eE][+-]?[0-9]+)?
        const std::size_t start = pos_;
        if (pos_ < s_.size() && s_[pos_] == '-') {
            ++pos_;
        }
        if (pos_ >= s_.size()) {
            throw std::runtime_error("Invalid JSON number: missing digits");
        }
        if (s_[pos_] == '0') {
            ++pos_;
            if (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
                throw std::runtime_error("Invalid JSON number: leading zero");
            }
        } else if (s_[pos_] >= '1' && s_[pos_] <= '9') {
            while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
                ++pos_;
            }
        } else {
            throw std::runtime_error("Invalid JSON number: expected digit");
        }

        if (pos_ < s_.size() && s_[pos_] == '.') {
            ++pos_;
            if (pos_ >= s_.size() || !std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
                throw std::runtime_error("Invalid JSON number: missing fractional digits");
            }
            while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
                ++pos_;
            }
        }

        if (pos_ < s_.size() && (s_[pos_] == 'e' || s_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < s_.size() && (s_[pos_] == '+' || s_[pos_] == '-')) {
                ++pos_;
            }
            if (pos_ >= s_.size() || !std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
                throw std::runtime_error("Invalid JSON number: missing exponent digits");
            }
            while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
                ++pos_;
            }
        }

        const std::string num_str = s_.substr(start, pos_ - start);
        char* endptr = nullptr;
        const double val = std::strtod(num_str.c_str(), &endptr);
        if (endptr != num_str.c_str() + num_str.size() || !std::isfinite(val)) {
            throw std::runtime_error("Invalid JSON number: out of range");
        }
        return JsonValue{ val };
    }

    JsonValue parse_array() {
        DepthGuard guard(depth_);
        get();  // '['
        JsonValue::Array arr;
        skip_ws();
        if (peek() == ']') { get(); return JsonValue{ std::move(arr) }; }
        while (true) {
            arr.push_back(parse_value());
            skip_ws();
            char c = get();
            if (c == ']') break;
            if (c != ',') throw std::runtime_error("Expected ',' or ']' in JSON array");
        }
        return JsonValue{ std::move(arr) };
    }

    JsonValue parse_object() {
        DepthGuard guard(depth_);
        get();  // '{'
        JsonValue::Object obj;
        skip_ws();
        if (peek() == '}') { get(); return JsonValue{ std::move(obj) }; }
        while (true) {
            skip_ws();
            std::string key = parse_string();
            skip_ws();
            if (get() != ':') throw std::runtime_error("Expected ':' in JSON object");
            obj.emplace(std::move(key), parse_value());
            skip_ws();
            char c = get();
            if (c == '}') break;
            if (c != ',') throw std::runtime_error("Expected ',' or '}' in JSON object");
        }
        return JsonValue{ std::move(obj) };
    }

    const std::string& s_;
    std::size_t pos_ = 0;
    std::size_t depth_ = 0;
};

}  // namespace mff::adapters::mcp
