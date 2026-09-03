// Muse JSON toolkit — minimal, deterministic, hand-written.
// No external dependency: keeps the wasm deliverable self-contained and small.
// Aviation law: total parse (never throws across a boundary), Refusal on error.
#ifndef MUSE_JSON_H
#define MUSE_JSON_H

#include <cctype>
#include <cmath>
#include <cstdint>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <functional>
#include <variant>
#include <vector>

namespace muse {

struct Refusal {
    std::string where;
    std::string what;
    bool ok() const { return what.empty(); }
    static Refusal none() { return {"", ""}; }
};

// Closed value kind — the only shapes the substrate carries.
struct JVal;
using JObj = std::map<std::string, JVal>;
using JArr = std::vector<JVal>;
struct JVal : std::variant<std::nullptr_t, bool, double, std::string, JArr, JObj> {
    using variant::variant;
    bool is_null() const { return std::holds_alternative<std::nullptr_t>(*this); }
    bool is_bool() const { return std::holds_alternative<bool>(*this); }
    bool is_num()  const { return std::holds_alternative<double>(*this); }
    bool is_str()  const { return std::holds_alternative<std::string>(*this); }
    bool is_arr()  const { return std::holds_alternative<JArr>(*this); }
    bool is_obj()  const { return std::holds_alternative<JObj>(*this); }
    const bool&         as_bool() const { return std::get<bool>(*this); }
    const double&       as_num()  const { return std::get<double>(*this); }
    const std::string&  as_str()  const { return std::get<std::string>(*this); }
    const JArr&         as_arr()  const { return std::get<JArr>(*this); }
    const JObj&         as_obj()  const { return std::get<JObj>(*this); }
    // Identity-addressed access: a field is a name, never a position.
    const JVal& operator[](const std::string& k) const {
        static const JVal null_v = nullptr;
        auto& m = std::get<JObj>(*this);
        auto it = m.find(k);
        return it == m.end() ? null_v : it->second;
    }
    const JVal& operator[](size_t i) const {
        static const JVal null_v = nullptr;
        return i < std::get<JArr>(*this).size() ? std::get<JArr>(*this)[i] : null_v;
    }
    bool has(const std::string& k) const {
        return is_obj() && std::get<JObj>(*this).count(k);
    }
};

// Decode. Returns {value, refusal}. A refusal is data, never an exception.
inline std::pair<JVal, Refusal> json_decode(std::string_view s) {
    size_t i = 0;
    auto skip_ws = [&]() {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    };
    std::pair<JVal, Refusal> err_pair = {nullptr, {"json_decode", ""}};

    std::function<JVal()> parse_value;
    auto fail = [&](const std::string& w) { err_pair.second.what = w; };

    auto parse_string = [&]() -> JVal {
        ++i; // opening quote
        std::string out;
        out.reserve(32);
        while (i < s.size() && s[i] != '"') {
            if (s[i] == '\\') {
                if (i + 1 >= s.size()) { fail("trailing backslash"); return out; }
                char c = s[++i];
                switch (c) {
                    case '"': case '\\': case '/': out += c; break;
                    case 'n': out += '\n'; break;
                    case 't': out += '\t'; break;
                    case 'r': out += '\r'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    default: out += '\\'; out += c; break;
                }
            } else {
                out += s[i];
            }
            ++i;
        }
        if (i < s.size()) ++i; // closing quote
        return out;
    };

    auto parse_number = [&]() -> JVal {
        size_t start = i;
        if (s[i] == '-') ++i;
        while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) ++i;
        if (i < s.size() && s[i] == '.') {
            ++i;
            while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) ++i;
        }
        if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
            ++i;
            if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
            while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) ++i;
        }
        return std::stod(std::string(s.substr(start, i - start)));
    };

    parse_value = [&]() -> JVal {
        skip_ws();
        if (i >= s.size()) { fail("unexpected end of input"); return nullptr; }
        char c = s[i];
        if (c == '"') return parse_string();
        if (c == '{') {
            ++i; skip_ws();
            JObj m;
            if (i < s.size() && s[i] == '}') { ++i; return m; }
            while (true) {
                skip_ws();
                if (i >= s.size() || s[i] != '"') { fail("expected string key"); return m; }
                std::string key = std::get<std::string>(parse_string());
                skip_ws();
                if (i >= s.size() || s[i] != ':') { fail("expected ':'"); return m; }
                ++i;
                m.emplace(std::move(key), parse_value());
                skip_ws();
                if (i >= s.size()) { fail("unterminated object"); return m; }
                if (s[i] == '}') { ++i; return m; }
                if (s[i] != ',') { fail("expected ',' or '}'"); return m; }
                ++i;
            }
        }
        if (c == '[') {
            ++i; skip_ws();
            JArr a;
            if (i < s.size() && s[i] == ']') { ++i; return a; }
            while (true) {
                a.push_back(parse_value());
                skip_ws();
                if (i >= s.size()) { fail("unterminated array"); return a; }
                if (s[i] == ']') { ++i; return a; }
                if (s[i] != ',') { fail("expected ',' or ']'"); return a; }
                ++i;
            }
        }
        if (c == 't' && s.substr(i, 4) == "true")  { i += 4; return true; }
        if (c == 'f' && s.substr(i, 5) == "false") { i += 5; return false; }
        if (c == 'n' && s.substr(i, 4) == "null")  { i += 4; return nullptr; }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return parse_number();
        fail(std::string("unexpected character: ") + c);
        return nullptr;
    };

    JVal root = parse_value();
    skip_ws();
    if (err_pair.second.what.empty() && i != s.size()) err_pair.second.what = "trailing content";
    if (err_pair.second.what.empty()) err_pair.second = Refusal::none();
    err_pair.first = root;
    return err_pair;
}

// Encode. Deterministic: no whitespace, stable key order (std::map is sorted).
inline std::string json_encode(const JVal& v) {
    return std::visit([](auto&& arg) -> std::string {
        using T = std::decay_t<decltype(arg)>;
        if constexpr (std::is_same_v<T, std::nullptr_t>) return "null";
        else if constexpr (std::is_same_v<T, bool>) return arg ? "true" : "false";
        else if constexpr (std::is_same_v<T, double>) {
            if (std::isfinite(arg) && std::floor(arg) == arg &&
                std::abs(arg) < 1e15) {
                return std::to_string(static_cast<int64_t>(arg));
            }
            std::ostringstream o;
            o << arg;
            return o.str();
        } else if constexpr (std::is_same_v<T, std::string>) {
            std::string out = "\"";
            for (char c : arg) {
                switch (c) {
                    case '"': out += "\\\""; break;
                    case '\\': out += "\\\\"; break;
                    case '\n': out += "\\n"; break;
                    case '\t': out += "\\t"; break;
                    case '\r': out += "\\r"; break;
                    default: out += c; break;
                }
            }
            out += "\"";
            return out;
        } else if constexpr (std::is_same_v<T, JArr>) {
            std::string out = "[";
            for (size_t k = 0; k < arg.size(); ++k) {
                if (k) out += ",";
                out += json_encode(arg[k]);
            }
            return out + "]";
        } else if constexpr (std::is_same_v<T, JObj>) {
            std::string out = "{";
            size_t k = 0;
            for (auto& [key, val] : arg) {
                if (k++) out += ",";
                out += "\"" + key + "\":" + json_encode(val);
            }
            return out + "}";
        }
    }, v);
}

} // namespace muse
#endif // MUSE_JSON_H
