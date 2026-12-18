#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <sddl.h>
#include <string>
#include <vector>
#include <map>
#include <variant>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <stdexcept>

#pragma comment(lib, "advapi32.lib")

namespace PiyoGui {

inline constexpr const wchar_t* PIPE_NAME = L"\\\\.\\pipe\\piyosmordengui_v1";
inline constexpr const wchar_t* SERVER_MUTEX_NAME = L"Local\\PiyoModernGuiServer_v1";
inline constexpr int PROTOCOL_VERSION = 1;

inline std::wstring Utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) return L"";
    int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), (int)utf8.size(), nullptr, 0);
    if (needed <= 0) return L"";
    std::wstring out((size_t)needed, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), (int)utf8.size(), out.data(), needed);
    return out;
}

inline std::string WideToUtf8(const std::wstring& wide) {
    if (wide.empty()) return "";
    int needed = WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return "";
    std::string out((size_t)needed, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(), out.data(), needed, nullptr, nullptr);
    return out;
}

class PermissiveSecurity {
public:
    SECURITY_ATTRIBUTES sa{};
    PSECURITY_DESCRIPTOR pSD = nullptr;

    PermissiveSecurity() {
        sa.nLength = sizeof(SECURITY_ATTRIBUTES);
        sa.bInheritHandle = FALSE;

        if (ConvertStringSecurityDescriptorToSecurityDescriptorW(
                L"D:(A;;GA;;;WD)S:(ML;;NW;;;LW)",
                SDDL_REVISION_1, &pSD, nullptr)) {
            sa.lpSecurityDescriptor = pSD;
        }
        else {
            sa.lpSecurityDescriptor = nullptr;
        }
    }

    ~PermissiveSecurity() {
        if (pSD) LocalFree(pSD);
    }

    PermissiveSecurity(const PermissiveSecurity&) = delete;
    PermissiveSecurity& operator=(const PermissiveSecurity&) = delete;

    LPSECURITY_ATTRIBUTES get() { return pSD ? &sa : nullptr; }
};

class Json {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    using Array = std::vector<Json>;
    using Object = std::map<std::string, Json>;

private:
    Type type_ = Type::Null;
    bool bool_val_ = false;
    double num_val_ = 0.0;
    std::string str_val_;
    Array arr_val_;
    Object obj_val_;

public:
    Json() : type_(Type::Null) {}
    Json(std::nullptr_t) : type_(Type::Null) {}
    Json(bool b) : type_(Type::Bool), bool_val_(b) {}
    Json(int v) : type_(Type::Number), num_val_(static_cast<double>(v)) {}
    Json(int64_t v) : type_(Type::Number), num_val_(static_cast<double>(v)) {}
    Json(uint32_t v) : type_(Type::Number), num_val_(static_cast<double>(v)) {}
    Json(float v) : type_(Type::Number), num_val_(static_cast<double>(v)) {}
    Json(double v) : type_(Type::Number), num_val_(v) {}
    Json(const char* s) : type_(Type::String), str_val_(s ? s : "") {}
    Json(std::string s) : type_(Type::String), str_val_(std::move(s)) {}
    Json(Array a) : type_(Type::Array), arr_val_(std::move(a)) {}
    Json(Object o) : type_(Type::Object), obj_val_(std::move(o)) {}

    static Json object() { return Json(Object{}); }
    static Json array() { return Json(Array{}); }

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isBool() const { return type_ == Type::Bool; }
    bool isNumber() const { return type_ == Type::Number; }
    bool isString() const { return type_ == Type::String; }
    bool isArray() const { return type_ == Type::Array; }
    bool isObject() const { return type_ == Type::Object; }

    bool asBool(bool def = false) const { return isBool() ? bool_val_ : def; }
    double asDouble(double def = 0.0) const { return isNumber() ? num_val_ : def; }
    float asFloat(float def = 0.0f) const { return isNumber() ? static_cast<float>(num_val_) : def; }
    int asInt(int def = 0) const { return isNumber() ? static_cast<int>(std::llround(num_val_)) : def; }
    int64_t asInt64(int64_t def = 0) const { return isNumber() ? static_cast<int64_t>(std::llround(num_val_)) : def; }
    const std::string& asString() const { static const std::string empty; return isString() ? str_val_ : empty; }
    std::string asStringOr(const std::string& def) const { return isString() ? str_val_ : def; }
    const Array& asArray() const { static const Array empty; return isArray() ? arr_val_ : empty; }
    Array& asArrayMut() { if (!isArray()) { type_ = Type::Array; arr_val_.clear(); } return arr_val_; }
    const Object& asObject() const { static const Object empty; return isObject() ? obj_val_ : empty; }
    Object& asObjectMut() { if (!isObject()) { type_ = Type::Object; obj_val_.clear(); } return obj_val_; }

    bool contains(const std::string& key) const {
        return isObject() && obj_val_.find(key) != obj_val_.end();
    }

    const Json& at(const std::string& key) const {
        static const Json nullVal;
        if (!isObject()) return nullVal;
        auto it = obj_val_.find(key);
        return (it != obj_val_.end()) ? it->second : nullVal;
    }

    Json& operator[](const std::string& key) {
        if (!isObject()) {
            type_ = Type::Object;
            obj_val_.clear();
        }
        return obj_val_[key];
    }

    void push_back(Json v) {
        if (!isArray()) {
            type_ = Type::Array;
            arr_val_.clear();
        }
        arr_val_.push_back(std::move(v));
    }

    std::string getString(const std::string& key, const std::string& def = "") const {
        auto it = isObject() ? obj_val_.find(key) : obj_val_.end();
        return (isObject() && it != obj_val_.end() && it->second.isString()) ? it->second.str_val_ : def;
    }
    bool getBool(const std::string& key, bool def = false) const {
        auto it = isObject() ? obj_val_.find(key) : obj_val_.end();
        return (isObject() && it != obj_val_.end() && it->second.isBool()) ? it->second.bool_val_ : def;
    }
    int getInt(const std::string& key, int def = 0) const {
        auto it = isObject() ? obj_val_.find(key) : obj_val_.end();
        return (isObject() && it != obj_val_.end() && it->second.isNumber()) ? it->second.asInt(def) : def;
    }
    float getFloat(const std::string& key, float def = 0.0f) const {
        auto it = isObject() ? obj_val_.find(key) : obj_val_.end();
        return (isObject() && it != obj_val_.end() && it->second.isNumber()) ? it->second.asFloat(def) : def;
    }
    double getDouble(const std::string& key, double def = 0.0) const {
        auto it = isObject() ? obj_val_.find(key) : obj_val_.end();
        return (isObject() && it != obj_val_.end() && it->second.isNumber()) ? it->second.asDouble(def) : def;
    }

    std::string dump() const {
        std::string out;
        out.reserve(128);
        dumpTo(out);
        return out;
    }

    static bool parse(const std::string& text, Json& out) {
        size_t pos = 0;
        skipWs(text, pos);
        if (!parseValue(text, pos, out, 0)) return false;
        skipWs(text, pos);
        return pos == text.size();
    }

private:
    static void escapeString(const std::string& s, std::string& out) {
        out.push_back('"');
        for (unsigned char c : s) {
            switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", (unsigned int)c);
                    out += buf;
                }
                else {
                    out.push_back(static_cast<char>(c));
                }
                break;
            }
        }
        out.push_back('"');
    }

    void dumpTo(std::string& out) const {
        switch (type_) {
        case Type::Null:
            out += "null";
            break;
        case Type::Bool:
            out += bool_val_ ? "true" : "false";
            break;
        case Type::Number: {
            if (!std::isfinite(num_val_)) {
                out += "0";
            }
            else if (std::floor(num_val_) == num_val_ && std::abs(num_val_) < 9007199254740992.0) {
                out += std::to_string(static_cast<int64_t>(num_val_));
            }
            else {
                char buf[64];
                snprintf(buf, sizeof(buf), "%.6g", num_val_);
                out += buf;
            }
            break;
        }
        case Type::String:
            escapeString(str_val_, out);
            break;
        case Type::Array:
            out.push_back('[');
            for (size_t i = 0; i < arr_val_.size(); ++i) {
                if (i > 0) out.push_back(',');
                arr_val_[i].dumpTo(out);
            }
            out.push_back(']');
            break;
        case Type::Object: {
            out.push_back('{');
            bool first = true;
            for (const auto& [k, v] : obj_val_) {
                if (!first) out.push_back(',');
                first = false;
                escapeString(k, out);
                out.push_back(':');
                v.dumpTo(out);
            }
            out.push_back('}');
            break;
        }
        }
    }

    static void skipWs(const std::string& s, size_t& pos) {
        while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t' || s[pos] == '\r' || s[pos] == '\n')) {
            ++pos;
        }
    }

    static void appendUtf8CodePoint(std::string& out, uint32_t cp) {
        if (cp <= 0x7F) {
            out.push_back(static_cast<char>(cp));
        }
        else if (cp <= 0x7FF) {
            out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
        else if (cp <= 0xFFFF) {
            out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
        else if (cp <= 0x10FFFF) {
            out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    static bool parseHex4(const std::string& s, size_t& pos, uint32_t& out) {
        if (pos + 4 > s.size()) return false;
        out = 0;
        for (int i = 0; i < 4; ++i) {
            char c = s[pos++];
            out <<= 4;
            if (c >= '0' && c <= '9') out |= (uint32_t)(c - '0');
            else if (c >= 'a' && c <= 'f') out |= (uint32_t)(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') out |= (uint32_t)(c - 'A' + 10);
            else return false;
        }
        return true;
    }

    static bool parseString(const std::string& s, size_t& pos, std::string& out) {
        if (pos >= s.size() || s[pos] != '"') return false;
        ++pos;
        out.clear();
        while (pos < s.size()) {
            char c = s[pos++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos >= s.size()) return false;
                char esc = s[pos++];
                switch (esc) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    uint32_t cp = 0;
                    if (!parseHex4(s, pos, cp)) return false;

                    if (cp >= 0xD800 && cp <= 0xDBFF && pos + 2 <= s.size() && s[pos] == '\\' && s[pos + 1] == 'u') {
                        pos += 2;
                        uint32_t low = 0;
                        if (!parseHex4(s, pos, low)) return false;
                        if (low >= 0xDC00 && low <= 0xDFFF) {
                            cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                        }
                    }
                    appendUtf8CodePoint(out, cp);
                    break;
                }
                default: return false;
                }
            }
            else {
                out.push_back(c);
            }
        }
        return false;
    }

    static bool parseNumber(const std::string& s, size_t& pos, double& out) {
        size_t start = pos;
        if (pos < s.size() && s[pos] == '-') ++pos;
        if (pos >= s.size()) return false;
        if (s[pos] == '0') {
            ++pos;
        }
        else if (s[pos] >= '1' && s[pos] <= '9') {
            while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9') ++pos;
        }
        else {
            return false;
        }
        if (pos < s.size() && s[pos] == '.') {
            ++pos;
            if (pos >= s.size() || s[pos] < '0' || s[pos] > '9') return false;
            while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9') ++pos;
        }
        if (pos < s.size() && (s[pos] == 'e' || s[pos] == 'E')) {
            ++pos;
            if (pos < s.size() && (s[pos] == '+' || s[pos] == '-')) ++pos;
            if (pos >= s.size() || s[pos] < '0' || s[pos] > '9') return false;
            while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9') ++pos;
        }
        try {
            out = std::stod(s.substr(start, pos - start));
            return true;
        }
        catch (...) {
            return false;
        }
    }

    static bool parseValue(const std::string& s, size_t& pos, Json& out, int depth) {
        if (depth > 64) return false;
        skipWs(s, pos);
        if (pos >= s.size()) return false;
        char c = s[pos];
        if (c == '"') {
            std::string str;
            if (!parseString(s, pos, str)) return false;
            out = Json(std::move(str));
            return true;
        }
        if (c == '{') {
            ++pos;
            Object obj;
            skipWs(s, pos);
            if (pos < s.size() && s[pos] == '}') {
                ++pos;
                out = Json(std::move(obj));
                return true;
            }
            while (pos < s.size()) {
                skipWs(s, pos);
                std::string key;
                if (!parseString(s, pos, key)) return false;
                skipWs(s, pos);
                if (pos >= s.size() || s[pos] != ':') return false;
                ++pos;
                Json val;
                if (!parseValue(s, pos, val, depth + 1)) return false;
                obj[std::move(key)] = std::move(val);
                skipWs(s, pos);
                if (pos < s.size() && s[pos] == ',') {
                    ++pos;
                    continue;
                }
                if (pos < s.size() && s[pos] == '}') {
                    ++pos;
                    out = Json(std::move(obj));
                    return true;
                }
                return false;
            }
            return false;
        }
        if (c == '[') {
            ++pos;
            Array arr;
            skipWs(s, pos);
            if (pos < s.size() && s[pos] == ']') {
                ++pos;
                out = Json(std::move(arr));
                return true;
            }
            while (pos < s.size()) {
                Json val;
                if (!parseValue(s, pos, val, depth + 1)) return false;
                arr.push_back(std::move(val));
                skipWs(s, pos);
                if (pos < s.size() && s[pos] == ',') {
                    ++pos;
                    continue;
                }
                if (pos < s.size() && s[pos] == ']') {
                    ++pos;
                    out = Json(std::move(arr));
                    return true;
                }
                return false;
            }
            return false;
        }
        if (c == 't' && s.compare(pos, 4, "true") == 0) {
            pos += 4;
            out = Json(true);
            return true;
        }
        if (c == 'f' && s.compare(pos, 5, "false") == 0) {
            pos += 5;
            out = Json(false);
            return true;
        }
        if (c == 'n' && s.compare(pos, 4, "null") == 0) {
            pos += 4;
            out = Json(nullptr);
            return true;
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            double num = 0.0;
            if (!parseNumber(s, pos, num)) return false;
            out = Json(num);
            return true;
        }
        return false;
    }
};

inline std::vector<uint8_t> Base64Decode(const std::string& in) {
    static const int8_t T[256] = {
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,
        52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-1,-1,-1,
        -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,
        15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
        -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,
        41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1
    };
    std::vector<uint8_t> out;
    out.reserve((in.size() * 3) / 4);
    int val = 0, valb = -8;
    for (unsigned char c : in) {
        if (T[c] == -1) {
            if (c == '=') break;
            continue;
        }
        val = (val << 6) + T[c];
        valb += 6;
        if (valb >= 0) {
            out.push_back(static_cast<uint8_t>((val >> valb) & 0xFF));
            valb -= 8;
        }
    }
    return out;
}

inline std::string Base64EncodeBytes(const uint8_t* data, size_t len) {
    static const char* B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    int val = 0, valb = -6;
    for (size_t i = 0; i < len; ++i) {
        val = (val << 8) + data[i];
        valb += 8;
        while (valb >= 0) {
            out.push_back(B64[(val >> valb) & 0x3F]);
            valb -= 6;
        }
    }
    if (valb > -6) out.push_back(B64[((val << 8) >> (valb + 8)) & 0x3F]);
    while (out.size() % 4) out.push_back('=');
    return out;
}

inline bool WritePipeLine(HANDLE hPipe, const std::string& jsonLine, DWORD timeoutMs = 3000) {
    if (hPipe == INVALID_HANDLE_VALUE || hPipe == nullptr) return false;
    std::string payload = jsonLine;
    payload.push_back('\n');

    HANDLE hEv = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!hEv) return false;

    const char* ptr = payload.data();
    size_t remaining = payload.size();
    bool ok = true;

    while (remaining > 0) {
        ResetEvent(hEv);
        OVERLAPPED ov{};
        ov.hEvent = hEv;
        DWORD toWrite = static_cast<DWORD>(std::min<size_t>(remaining, 65536));
        DWORD written = 0;
        BOOL res = WriteFile(hPipe, ptr, toWrite, &written, &ov);
        if (!res) {
            DWORD err = GetLastError();
            if (err == ERROR_IO_PENDING) {
                DWORD waitRes = WaitForSingleObject(hEv, timeoutMs);
                if (waitRes != WAIT_OBJECT_0) {
                    if (CancelIoEx(hPipe, &ov) || GetLastError() != ERROR_NOT_FOUND) {
                        DWORD cancelBytes = 0;
                        GetOverlappedResult(hPipe, &ov, &cancelBytes, TRUE);
                    }
                    ok = false;
                    break;
                }
                if (!GetOverlappedResult(hPipe, &ov, &written, FALSE) || written == 0) {
                    ok = false;
                    break;
                }
            }
            else {
                ok = false;
                break;
            }
        }
        else if (written == 0) {
            ok = false;
            break;
        }
        ptr += written;
        remaining -= written;
    }

    CloseHandle(hEv);
    return ok;
}

inline bool ReadPipeOverlapped(HANDLE hPipe, void* buf, DWORD bufSize, DWORD& outRead, HANDLE hReadEvent, HANDLE hStopEvent = nullptr) {
    outRead = 0;
    if (hPipe == INVALID_HANDLE_VALUE || !hReadEvent) return false;

    ResetEvent(hReadEvent);
    OVERLAPPED ov{};
    ov.hEvent = hReadEvent;

    BOOL res = ReadFile(hPipe, buf, bufSize, &outRead, &ov);
    if (res) {
        return outRead > 0;
    }
    DWORD err = GetLastError();
    if (err != ERROR_IO_PENDING) {
        return false;
    }

    if (hStopEvent) {
        HANDLE handles[2] = { hReadEvent, hStopEvent };
        DWORD waitRes = WaitForMultipleObjects(2, handles, FALSE, INFINITE);
        if (waitRes != WAIT_OBJECT_0) {
            if (CancelIoEx(hPipe, &ov) || GetLastError() != ERROR_NOT_FOUND) {
                DWORD cancelBytes = 0;
                GetOverlappedResult(hPipe, &ov, &cancelBytes, TRUE);
            }
            return false;
        }
    }
    else {
        if (WaitForSingleObject(hReadEvent, INFINITE) != WAIT_OBJECT_0) {
            if (CancelIoEx(hPipe, &ov) || GetLastError() != ERROR_NOT_FOUND) {
                DWORD cancelBytes = 0;
                GetOverlappedResult(hPipe, &ov, &cancelBytes, TRUE);
            }
            return false;
        }
    }

    if (!GetOverlappedResult(hPipe, &ov, &outRead, FALSE) || outRead == 0) {
        return false;
    }
    return true;
}

}
