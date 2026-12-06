#pragma once

// Minimal zero-dependency RFC 8259 JSON parser for stdio JSON-RPC 2.0 (MCP).

#include "mff/domain/json_util.hpp"

#include <cctype>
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
    explicit MiniJsonParser(const std::string& s) : s_(s) {}

    void skip_ws() {
        while (pos_ < s_.size() && std::isspace(static_cast<unsigned char>(s_[pos_]))) {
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
                        if (pos_ + 4 > s_.size()) throw std::runtime_error("Invalid \\u escape");
                        unsigned int code = static_cast<unsigned int>(
                            std::strtoul(s_.substr(pos_, 4).c_str(), nullptr, 16));
                        pos_ += 4;
                        if (code < 0x80) {
                            out.push_back(static_cast<char>(code));
                        } else if (code < 0x800) {
                            out.push_back(static_cast<char>(0xC0 | (code >> 6)));
                            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
                        } else {
                            out.push_back(static_cast<char>(0xE0 | (code >> 12)));
                            out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
                            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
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
        const std::size_t start = pos_;
        if (s_[pos_] == '-') ++pos_;
        while (pos_ < s_.size() && (std::isdigit(static_cast<unsigned char>(s_[pos_])) ||
               s_[pos_] == '.' || s_[pos_] == 'e' || s_[pos_] == 'E' ||
               s_[pos_] == '+' || s_[pos_] == '-')) {
            ++pos_;
        }
        const std::string num_str = s_.substr(start, pos_ - start);
        return JsonValue{ std::strtod(num_str.c_str(), nullptr) };
    }

    JsonValue parse_array() {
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
};

}  // namespace mff::adapters::mcp
