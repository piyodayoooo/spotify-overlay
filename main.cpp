#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif

#define _CRT_SECURE_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS

#define USE_MOCK_MODE 0

#include <winsock2.h>
#include <windows.h>
#include <windowsx.h>
#include <gdiplus.h>
#include <timeapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <d2d1.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <regex>
#include <memory>
#include <condition_variable>
#include <d2d1effects.h>
#include <d2d1effects.h>
#include <dwmapi.h>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/base.h>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "windowsapp")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "dxguid.lib")

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "Normaliz.lib")
#pragma comment(lib, "Wldap32.lib")
#pragma comment(lib, "Crypt32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "Secur32.lib")
#pragma comment(lib, "Iphlpapi.lib")
#pragma comment(lib, "Bcrypt.lib")
#pragma comment(lib, "avrt.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "msimg32.lib")
#pragma comment(linker, "/subsystem:windows")

#define CURL_STATICLIB

#include <avrt.h>
#include <thread>
#include <functional>
#include <chrono>
#include <string>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <fstream>
#include <mutex>
#include <vector>
#include <algorithm>
#include <cmath>
#include <atomic>
#include <cctype>
#include <deque>
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include "UIWidgets.h"
#include "resource.h"
#include "LyricsManager.h"
#include "PiyoRenderer.h"
#include "ScreenCapture.h"
#include "DeepGlowEngine.h"

#define ID_TRAY_TOGGLE_LYRICS_MGR 1006
#define ID_TRAY_RESET_IDS 1010
#define ID_TRAY_CHECK_UPDATE 1011

using json = nlohmann::json;
using namespace Gdiplus;

std::string UrlEncode(const std::string& value) {
    std::ostringstream escaped;
    escaped.fill('0');
    escaped << std::hex;
    for (std::string::const_iterator i = value.begin(), n = value.end(); i != n; ++i) {
        std::string::value_type c = (*i);
        if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.' || c == '~') {
            escaped << c;
        }
        else {
            escaped << std::uppercase << '%' << std::setw(2) << int((unsigned char)c) << std::nouppercase;
        }
    }
    return escaped.str();
}

std::string UrlDecode(const std::string& str) {
    std::string ret;
    for (size_t i = 0; i < str.length(); i++) {
        if (str[i] == '%') {
            if (i + 2 < str.length()) {
                int ii;
                std::istringstream iss(str.substr(i + 1, 2));
                if (iss >> std::hex >> ii) { ret += static_cast<char>(ii); i += 2; }
            }
        }
        else if (str[i] == '+') ret += ' ';
        else ret += str[i];
    }
    return ret;
}

std::wstring Utf8ToWide(const std::string& utf8Str) {
    std::string decoded = UrlDecode(utf8Str);
    if (decoded.empty()) return L"";
    int size_needed = MultiByteToWideChar(CP_UTF8, 0, &decoded[0], (int)decoded.size(), NULL, 0);
    std::wstring wstrTo(size_needed, 0);
    MultiByteToWideChar(CP_UTF8, 0, &decoded[0], (int)decoded.size(), &wstrTo[0], size_needed);
    return wstrTo;
}

std::string Base64Encode(const std::string& in) {
    std::string out;
    int val = 0, valb = -6;
    for (unsigned char c : in) {
        val = (val << 8) + c;
        valb += 8;
        while (valb >= 0) {
            out.push_back("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"[(val >> valb) & 0x3F]);
            valb -= 6;
        }
    }
    if (valb > -6) out.push_back("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"[((val << 8) >> (valb + 8)) & 0x3F]);
    while (out.size() % 4) out.push_back('=');
    return out;
}

std::wstring SanitizeFileName(std::wstring name) {
    std::wstring invalid = L"\\/:*?\"<>|";
    for (wchar_t& c : name) {
        if (invalid.find(c) != std::wstring::npos) c = L'_';
    }
    return name;
}

int GetEncoderClsid(const WCHAR* format, CLSID* pClsid) {
    UINT num = 0, size = 0;
    Gdiplus::GetImageEncodersSize(&num, &size);
    if (size == 0) return -1;
    Gdiplus::ImageCodecInfo* pImageCodecInfo = (Gdiplus::ImageCodecInfo*)(malloc(size));
    if (pImageCodecInfo == NULL) return -1;
    Gdiplus::GetImageEncoders(num, size, pImageCodecInfo);
    for (UINT j = 0; j < num; ++j) {
        if (wcscmp(pImageCodecInfo[j].MimeType, format) == 0) {
            *pClsid = pImageCodecInfo[j].Clsid;
            free(pImageCodecInfo);
            return j;
        }
    }
    free(pImageCodecInfo);
    return -1;
}

std::string CLIENT_ID = "";
std::string CLIENT_SECRET = "";

std::wstring g_base_dir;
std::wstring g_config_file;
std::wstring g_token_file;
std::wstring g_lyrics_dir;

bool g_is_3d_lyrics = false;
bool g_show_lyrics = true;
bool g_use_accent_color = true;
bool g_hide_on_pause = false;
int g_api_mode = 1;
float g_bg_alpha = 0.9f;
float g_album_alpha = 1.0f;
int g_uiStyle = 0;
int g_lyrics_glow_mode = 0;
int g_glow_quality = 1;
inline int GetEffectiveGlowQuality() {
    return (g_uiStyle == 1) ? 1 : g_glow_quality;
}
float g_glow_saturation = 0.30f;
float g_glow_size = 0.30f;
int g_object_glow_mask = 0;
std::atomic<uint64_t> g_glow_cache_gen{ 0 };
bool g_enable_blur = false;
float g_blur_strength = 0.5f;
bool g_physics_motion = true;
int g_color_trans_mode = 0;
bool g_multi_accent_color = false;
float g_multi_accent_rotation = 45.0f;
bool g_album_motion = false;
int g_album_blur = 0;
float g_anim_speed = 0.5f;
constexpr int MAX_MULTI_ACCENT_COLORS = 6;
struct AccentRgb { BYTE r = 240, g = 240, b = 240; };

inline float GetAnimSpeedMultiplier() {
    float s = std::clamp(g_anim_speed, 0.0f, 1.0f);

    if (s <= 0.5f) {
        return 0.2f + (s / 0.5f) * 0.8f;
    }
    return 1.0f + ((s - 0.5f) / 0.5f) * 2.0f;
}

constexpr UINT WM_APP_PREMIUM_REQUIRED = WM_APP + 20;
constexpr UINT WM_APP_TRAY_NOTIFY = WM_APP + 21;
constexpr UINT WM_APP_ALREADY_RUNNING = WM_APP + 22;
std::atomic<HWND> g_main_hwnd{ nullptr };
std::atomic<int> g_current_visual_h{ 120 };
std::atomic<bool> g_fast_update_exit{ false };

std::mutex g_single_instance_mtx;
HANDLE g_single_instance_mutex = nullptr;
constexpr const wchar_t* kSingleInstanceMutexName = L"Local\\SpotifyOverlay_SingleInstance_Mutex";

static bool AcquireSingleInstanceMutex() {
    std::lock_guard<std::mutex> lock(g_single_instance_mtx);
    if (g_single_instance_mutex) return true;
    HANDLE h = CreateMutexW(nullptr, FALSE, kSingleInstanceMutexName);
    if (!h) return false;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(h);
        return false;
    }
    g_single_instance_mutex = h;
    return true;
}

static void ReleaseSingleInstanceMutex() {
    std::lock_guard<std::mutex> lock(g_single_instance_mtx);
    if (g_single_instance_mutex) {
        CloseHandle(g_single_instance_mutex);
        g_single_instance_mutex = nullptr;
    }
}

enum class AppUpdateState {
    Idle = 0,
    Checking = 1,
    Available = 2,
    Updating = 3
};

std::atomic<int> g_update_state{ static_cast<int>(AppUpdateState::Idle) };
std::mutex g_update_mtx;
std::string g_update_download_url = "https://github.com/piyodayoooo/spotify-overlay/releases/latest/download/Spotify_Overlay.exe";
std::string g_update_tag_name = "";
uint64_t g_update_remote_size = 0;

std::mutex g_tray_notify_mtx;
std::wstring g_tray_notify_title;
std::wstring g_tray_notify_msg;

std::deque<std::pair<std::wstring, std::wstring>> g_tray_notify_queue;

static void PostTrayNotification(const std::wstring& title, const std::wstring& message) {
    {
        std::lock_guard<std::mutex> lock(g_tray_notify_mtx);
        g_tray_notify_queue.emplace_back(title, message);
    }
    HWND hMain = g_main_hwnd.load();
    if (hMain) {
        PostMessageW(hMain, WM_APP_TRAY_NOTIFY, 0, 0);
    }
}

inline void HideFromTaskbarForObs(HWND hwnd) {
    if (!hwnd) return;
    ITaskbarList* pTbl = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pTbl))) && pTbl) {
        if (SUCCEEDED(pTbl->HrInit())) {
            pTbl->DeleteTab(hwnd);
        }
        pTbl->Release();
    }
}

inline POINT GetSafeObsMirrorPos() {
    RECT bestMon = { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR, HDC, LPRECT lprc, LPARAM dwData) -> BOOL {
        if (!lprc) return TRUE;
        RECT* best = reinterpret_cast<RECT*>(dwData);
        if (lprc->bottom > best->bottom) {
            *best = *lprc;
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&bestMon));
    return POINT{ bestMon.left, bestMon.bottom - 1 };
}

inline HBITMAP Create32BitDIB(HDC hdc, int w, int h, void** outBits = nullptr) {
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = std::max(1, w);
    bmi.bmiHeader.biHeight = -std::max(1, h);
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP hbm = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (outBits) *outBits = bits;
    return hbm;
}
float g_color_trans_rotation = 45.0f;
static float s_globalSweepStart = 0.0f;
static float s_globalSweepEnd = 0.0f;
static std::string s_lastSweepTrack = "";
static int s_render_glow_mode = 0;
static int s_targetGlowMode = 0;
static float s_targetSweepStart = 0.0f;
static float s_targetSweepEnd = 0.0f;
static float s_smoothSweepStart = 0.0f;
static float s_smoothSweepEnd = 0.0f;
static int s_lastSweepLineIndex = -1;

inline float EaseOutQuint(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    float inv = 1.0f - t;
    return 1.0f - (inv * inv * inv * inv * inv);
}
inline float EaseInQuint(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * t * t * t;
}
inline float EaseOut(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return (t >= 1.0f) ? 1.0f : 1.0f - std::pow(2.0f, -10.0f * t);
}

inline float EaseIn(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return (t <= 0.0f) ? 0.0f : std::pow(2.0f, 10.0f * (t - 1.0f));
}

enum AppState { STATE_INIT, STATE_INPUT_ID, STATE_INPUT_SECRET, STATE_RUNNING };
AppState g_app_state = STATE_INIT;
std::string g_input_buffer = "";
std::string g_error_message = "";

std::string g_refresh_token = "";
std::string g_redirect_uri = "http://127.0.0.1:8888/callback";

#define ID_TRAY_RESET_POS 1004
#define ID_TRAY_TOGGLE_MOVE_MODE 1005
#define ID_TRAY_TOGGLE_USE_ACCENT 1007

bool g_move_mode = false;
bool g_is_attracted = false;
int g_init_pos_x = -1;
int g_init_pos_y = -1;
float g_pos_x = 0.0f;
float g_pos_y = 0.0f;
float g_target_x = 0.0f;
float g_target_y = 0.0f;
bool g_is_moving = false;
int g_saved_pos_x = -9999;
int g_saved_pos_y = -9999;
int g_lyrics_pos_x = -9999;
int g_lyrics_pos_y = -9999;
float g_overlay_alpha = 0.0f;
float g_overlay_offset_y = 30.0f;
bool g_is_exiting = false;

const wchar_t* FontFileName = L"font.ttc";
const wchar_t* NormalFontFileName = L"Norfont.ttc";
const wchar_t* NumberFontFileName = L"Numfont.ttc";
const wchar_t* EnglishFontFileName = L"Engfont.ttc";

std::vector<char> g_image_bytes;
bool g_image_updated = false;
std::mutex g_image_mtx;

std::wstring g_last_state_file;
std::wstring g_album_art_file;
std::wstring g_debug_status = L"Initializing...";

std::atomic<int> g_current_request_id{ 0 };

struct HeaderUserData {
    int retry_after = -1;
};

size_t HeaderCallback(char* buffer, size_t size, size_t nitems, void* userdata) {
    size_t numbytes = size * nitems;
    std::string header(buffer, numbytes);
    size_t pos = header.find("Retry-After:");
    if (pos == std::string::npos) pos = header.find("retry-after:");
    if (pos != std::string::npos) {
        std::string val = header.substr(pos + 12);
        std::string digits = "";
        for (char c : val) {
            if (std::isdigit(static_cast<unsigned char>(c))) digits += c;
            else if (!digits.empty()) break;
        }
        if (!digits.empty()) {
            try {
                HeaderUserData* hd = static_cast<HeaderUserData*>(userdata);
                if (hd) hd->retry_after = std::stoi(digits);
            }
            catch (...) {}
        }
    }
    return numbytes;
}

void InitPaths() {
    wchar_t* appDataPath = nullptr;
    size_t len = 0;
    if (_wdupenv_s(&appDataPath, &len, L"APPDATA") == 0 && appDataPath != nullptr) {
        std::wstring baseDir = std::wstring(appDataPath) + L"\\Spotify_Overlay";
        CreateDirectoryW(baseDir.c_str(), NULL);
        g_base_dir = baseDir;
        g_config_file = baseDir + L"\\config.json";
        g_token_file = baseDir + L"\\spotify_token.txt";
        g_lyrics_dir = baseDir + L"\\lyrics";
        g_last_state_file = baseDir + L"\\last_state.json";
        g_album_art_file = baseDir + L"\\album_art.png";

        CreateDirectoryW(g_lyrics_dir.c_str(), NULL);
        free(appDataPath);
    }
    else {
        g_base_dir = L".";
        g_config_file = L"config.json";
        g_token_file = L"spotify_token.txt";
        g_lyrics_dir = L"lyrics";
        g_last_state_file = L"last_state.json";
        g_album_art_file = L"album_art.png";
        CreateDirectoryW(g_lyrics_dir.c_str(), NULL);
    }
}

std::mutex g_config_mtx;

void LoadConfig() {
    std::lock_guard<std::mutex> cfgLock(g_config_mtx);
    std::ifstream ifs(g_config_file);
    if (ifs) {
        try {
            json j; ifs >> j;
            if (!j.is_object()) return;
            CLIENT_ID = j.value("client_id", "");
            CLIENT_SECRET = j.value("client_secret", "");
            g_is_3d_lyrics = j.value("is_3d_lyrics", false);
            g_show_lyrics = j.value("show_lyrics", true);
            g_use_accent_color = j.value("use_accent_color", true);

            if (j.contains("api_mode")) g_api_mode = j.value("api_mode", 1);
            else g_api_mode = j.value("use_api", true) ? 1 : 0;

            g_lyrics_glow_mode = j.value("lyrics_glow_mode", 0);
            g_glow_quality = std::clamp(j.value("glow_quality", 1), 0, 3);
            g_glow_saturation = std::clamp(j.value("glow_saturation", 0.30f), 0.0f, 1.0f);
            g_glow_size = std::clamp(j.value("glow_size", 0.30f), 0.0f, 1.0f);
            if (j.contains("object_glow_mask")) {
                g_object_glow_mask = j.value("object_glow_mask", 0) & 0x0F;
            }
            else {
                g_object_glow_mask = j.value("all_object_glow", false) ? 0x0F : 0;
            }
            g_enable_blur = j.value("enable_blur", false);
            g_blur_strength = j.value("blur_strength", 0.5f);
            g_physics_motion = j.value("physics_motion", true);
            g_color_trans_mode = j.value("color_trans_mode", 0);
            g_color_trans_rotation = j.value("color_trans_rotation", 45.0f);
            g_multi_accent_color = j.value("multi_accent_color", false);
            g_multi_accent_rotation = j.value("multi_accent_rotation", 45.0f);
            g_album_motion = j.value("album_motion", false);
            if (j.contains("album_blur")) {
                if (j["album_blur"].is_boolean()) {
                    g_album_blur = j["album_blur"].get<bool>() ? 0 : 2;
                }
                else if (j["album_blur"].is_number_integer()) {
                    g_album_blur = std::clamp(j["album_blur"].get<int>(), 0, 2);
                }
            }
            g_anim_speed = std::clamp(j.value("anim_speed", 0.5f), 0.0f, 1.0f);

            g_saved_pos_x = j.value("pos_x", -9999);
            g_saved_pos_y = j.value("pos_y", -9999);
            g_lyrics_pos_x = j.value("lyrics_pos_x", -9999);
            g_lyrics_pos_y = j.value("lyrics_pos_y", -9999);
            g_bg_alpha = j.value("bg_alpha", 0.9f);
            g_album_alpha = j.value("album_alpha", 1.0f);
            g_uiStyle = j.value("uistyle", 1);
            g_hide_on_pause = j.value("hide_on_pause", false);
        }
        catch (...) {}
    }
}

void SaveConfig() {
    std::lock_guard<std::mutex> cfgLock(g_config_mtx);
    try {
        json j = json::object();
        {
            std::ifstream ifs(g_config_file);
            if (ifs) {
                try {
                    json parsed;
                    ifs >> parsed;
                    if (parsed.is_object()) j = std::move(parsed);
                }
                catch (...) {}
            }
        }

        j["client_id"] = CLIENT_ID;
        j["client_secret"] = CLIENT_SECRET;
        j["is_3d_lyrics"] = g_is_3d_lyrics;
        j["show_lyrics"] = g_show_lyrics;
        j["use_accent_color"] = g_use_accent_color;
        j["api_mode"] = g_api_mode;

        j["lyrics_glow_mode"] = g_lyrics_glow_mode;
        j["glow_quality"] = g_glow_quality;
        j["glow_saturation"] = g_glow_saturation;
        j["glow_size"] = g_glow_size;
        j["object_glow_mask"] = g_object_glow_mask;
        j["enable_blur"] = g_enable_blur;
        j["blur_strength"] = g_blur_strength;
        j["physics_motion"] = g_physics_motion;
        j["color_trans_mode"] = g_color_trans_mode;
        j["color_trans_rotation"] = g_color_trans_rotation;
        j["multi_accent_color"] = g_multi_accent_color;
        j["multi_accent_rotation"] = g_multi_accent_rotation;
        j["album_motion"] = g_album_motion;
        j["album_blur"] = g_album_blur;
        j["anim_speed"] = g_anim_speed;

        j["pos_x"] = (int)g_pos_x;
        j["pos_y"] = (int)g_pos_y;
        j["lyrics_pos_x"] = g_lyrics_pos_x;
        j["lyrics_pos_y"] = g_lyrics_pos_y;
        j["uistyle"] = (int)g_uiStyle;
        j["bg_alpha"] = g_bg_alpha;
        j["album_alpha"] = g_album_alpha;
        j["hide_on_pause"] = g_hide_on_pause;

        std::ofstream ofs(g_config_file);
        if (ofs.is_open()) {
            ofs << j.dump(4);
        }
    }
    catch (...) {}
}

struct SpotifyTrackInfo {
    std::string track_name = "";
    std::string artist_name = "";
    std::vector<std::string> artist_list;
    std::string image_url = "";
    std::string timestamp = "";
    bool is_spotify_api = false;
    bool is_local = false;
};

struct SpotifyOverlayState {
    std::chrono::steady_clock::time_point last_update;
    std::mutex mtx;
    SpotifyTrackInfo current_track;
    int progress_ms = 0;
    int duration_ms = 0;
    bool is_playing = false;
    bool track_changed = false;
    std::vector<SpotifyTrackInfo> track_history;
};

static SpotifyOverlayState g_spotify_overlay_state;

struct LrcLine { int time_ms; std::wstring text; };
struct LyricsData { bool has_lyrics = false; std::vector<LrcLine> lines; };

LyricsData g_current_lyrics;
std::mutex g_lyrics_mtx;
std::mutex g_unknowns_file_mtx;
std::mutex g_lyrics_dispatch_mtx;
bool g_needs_lyrics_fetch = false;
bool g_is_fetching_lyrics = false;
bool g_lyrics_fetch_silent = false;
bool g_lyrics_fetch_has_cache = false;
int g_last_dispatched_lyrics_req_id = -1;
std::string g_last_dispatched_lyrics_key = "";

static bool IsValidLyricsTrackName(const std::string& trackName) {
    return !trackName.empty() && trackName != "Waiting for Spotify...";
}

static bool AreLyricsIdentical(const LyricsData& a, const LyricsData& b) {
    if (a.has_lyrics != b.has_lyrics || a.lines.size() != b.lines.size()) return false;
    for (size_t i = 0; i < a.lines.size(); ++i) {
        if (a.lines[i].time_ms != b.lines[i].time_ms || a.lines[i].text != b.lines[i].text) return false;
    }
    return true;
}

static bool IsTrackInUnknownsFile(const std::string& trackName, const std::string& allArtists) {
    try {
        std::lock_guard<std::mutex> lock(g_unknowns_file_mtx);
        std::ifstream unk_ifs(g_lyrics_dir + L"\\unknowns.txt");
        if (!unk_ifs.is_open()) return false;
        std::string line;
        std::string targetLine = "Track: " + trackName + " | Artist: " + allArtists;
        while (std::getline(unk_ifs, line)) {
            if (line.find(targetLine) != std::string::npos) return true;
        }
    }
    catch (...) {}
    return false;
}

static bool RemoveFromUnknownsFile(const std::string& trackName, const std::string& allArtists) {
    try {
        std::lock_guard<std::mutex> lock(g_unknowns_file_mtx);
        std::wstring unknownFilePath = g_lyrics_dir + L"\\unknowns.txt";
        std::ifstream ifs(unknownFilePath);
        if (!ifs.is_open()) return false;
        std::string searchLine = "Track: " + trackName + " | Artist: " + allArtists;
        std::vector<std::string> keptLines;
        bool removedAny = false;
        std::string line;
        while (std::getline(ifs, line)) {
            if (line.empty()) continue;
            if (line.find(searchLine) != std::string::npos) {
                removedAny = true;
                continue;
            }
            keptLines.push_back(line);
        }
        ifs.close();
        if (removedAny) {
            std::ofstream ofs(unknownFilePath, std::ios::trunc);
            if (ofs.is_open()) {
                for (const auto& l : keptLines) ofs << l << "\n";
                ofs.close();
            }
        }
        return removedAny;
    }
    catch (...) {}
    return false;
}

static bool AddToUnknownsFileIfMissing(const std::string& trackName, const std::string& allArtists, bool isSpotifyApi) {
    try {
        std::lock_guard<std::mutex> lock(g_unknowns_file_mtx);
        std::wstring unknownFilePath = g_lyrics_dir + L"\\unknowns.txt";
        std::string apiStr = isSpotifyApi ? "API: Yes" : "API: No";
        std::string targetLine = "Track: " + trackName + " | Artist: " + allArtists + " | " + apiStr;
        std::string searchLine = "Track: " + trackName + " | Artist: " + allArtists;
        bool alreadyExists = false;
        std::ifstream ifs(unknownFilePath);
        if (ifs.is_open()) {
            std::string line;
            while (std::getline(ifs, line)) {
                if (line.find(searchLine) != std::string::npos) { alreadyExists = true; break; }
            }
            ifs.close();
        }
        if (!alreadyExists) {
            std::ofstream ofs(unknownFilePath, std::ios::app);
            if (ofs.is_open()) { ofs << targetLine << "\n"; ofs.close(); }
            return true;
        }
    }
    catch (...) {}
    return false;
}

void ParseLrc(const std::string& lrcStr, LyricsData& lyricsData, const std::string& trackName = "");

struct ColorInfo { BYTE r, g, b; float brightness; };
std::vector<ColorInfo> g_color_history;
std::mutex g_color_mtx;

class SmoothColor {
public:
    float r = 0, g = 0, b = 0;
    float tr = 0, tg = 0, tb = 0;
    float or_ = 0, og_ = 0, ob_ = 0;
    float speed = 0.10f;

    void setImmediate(BYTE R, BYTE G, BYTE B) {
        r = tr = or_ = R; g = tg = og_ = G; b = tb = ob_ = B;
    }

    void snapshot() {
        or_ = r; og_ = g; ob_ = b;
    }

    bool willChange(BYTE R, BYTE G, BYTE B) const {
        return (std::abs(tr - R) > 6.0f || std::abs(tg - G) > 6.0f || std::abs(tb - B) > 6.0f);
    }
    void setTarget(BYTE R, BYTE G, BYTE B) {
        tr = R; tg = G; tb = B;
    }
    void update(float dt = 0.0166f) {
        float factor = 1.0f - std::exp(-speed * 60.0f * dt);
        r += (tr - r) * factor;
        g += (tg - g) * factor;
        b += (tb - b) * factor;
    }
    Color getColor(BYTE alpha = 255) const {
        return Color(alpha, (BYTE)std::clamp(r, 0.0f, 255.0f), (BYTE)std::clamp(g, 0.0f, 255.0f), (BYTE)std::clamp(b, 0.0f, 255.0f));
    }
    Color getOldColor(BYTE alpha = 255) const {
        return Color(alpha, (BYTE)std::clamp(or_, 0.0f, 255.0f), (BYTE)std::clamp(og_, 0.0f, 255.0f), (BYTE)std::clamp(ob_, 0.0f, 255.0f));
    }
    Color getTargetColor(BYTE alpha = 255) const {
        return Color(alpha, (BYTE)std::clamp(tr, 0.0f, 255.0f), (BYTE)std::clamp(tg, 0.0f, 255.0f), (BYTE)std::clamp(tb, 0.0f, 255.0f));
    }
};

void BoostColorDensity(BYTE& r, BYTE& g, BYTE& b, float depthFactor) {
    int maxVal = std::max({ r, g, b }); int minVal = std::min({ r, g, b });
    int chroma = maxVal - minVal;
    if (chroma < 10) {
        r = static_cast<BYTE>(maxVal * 0.2f); g = static_cast<BYTE>(maxVal * 0.3f); b = static_cast<BYTE>(maxVal * 0.5f);
        return;
    }
    int avg = (r + g + b) / 3;
    float expandFactor = 2.5f;
    int nr = avg + static_cast<int>((r - avg) * expandFactor);
    int ng = avg + static_cast<int>((g - avg) * expandFactor);
    int nb = avg + static_cast<int>((b - avg) * expandFactor);
    r = static_cast<BYTE>(std::clamp(nr, 0, 255) * depthFactor);
    g = static_cast<BYTE>(std::clamp(ng, 0, 255) * depthFactor);
    b = static_cast<BYTE>(std::clamp(nb, 0, 255) * depthFactor);
}

static float RgbToHueDeg(BYTE r, BYTE g, BYTE b) {
    float rf = r / 255.0f, gf = g / 255.0f, bf = b / 255.0f;
    float mx = std::max({ rf, gf, bf });
    float mn = std::min({ rf, gf, bf });
    float d = mx - mn;
    if (d < 0.0001f) return 0.0f;
    float h = 0.0f;
    if (mx == rf) h = 60.0f * std::fmod((gf - bf) / d, 6.0f);
    else if (mx == gf) h = 60.0f * (((bf - rf) / d) + 2.0f);
    else h = 60.0f * (((rf - gf) / d) + 4.0f);
    if (h < 0.0f) h += 360.0f;
    return h;
}

static float HueDiffDeg(float h1, float h2) {
    float d = std::abs(h1 - h2);
    return (d > 180.0f) ? (360.0f - d) : d;
}

static bool IsDefaultPlaceholderAlbumArt(Bitmap* bmp, bool isLocalHint = false) {
    if (!bmp || bmp->GetWidth() == 0 || bmp->GetHeight() == 0) return true;

    constexpr int S = 64;
    Bitmap smallBmp(S, S, PixelFormat32bppARGB);
    {
        Graphics g(&smallBmp);
        g.SetInterpolationMode(InterpolationModeBilinear);
        g.DrawImage(bmp, Rect(0, 0, S, S));
    }

    Rect lockRect(0, 0, S, S);
    BitmapData bd{};
    if (smallBmp.LockBits(&lockRect, ImageLockModeRead, PixelFormat32bppARGB, &bd) != Ok) return false;

    const BYTE* base = static_cast<const BYTE*>(bd.Scan0);
    float lum[S * S]{};
    int coloredPx = 0;
    int maxChroma = 0;

    double borderSum = 0.0, borderSqSum = 0.0;
    int borderCnt = 0;

    for (int y = 0; y < S; ++y) {
        const BYTE* row = base + y * bd.Stride;
        for (int x = 0; x < S; ++x) {
            BYTE b = row[x * 4 + 0];
            BYTE g = row[x * 4 + 1];
            BYTE r = row[x * 4 + 2];
            int chroma = std::max({ r, g, b }) - std::min({ r, g, b });
            if (chroma > maxChroma) maxChroma = chroma;
            if (chroma > 10) coloredPx++;

            float l = 0.299f * r + 0.587f * g + 0.114f * b;
            lum[y * S + x] = l;

            bool inCorner = (x < 6 || x >= S - 6) && (y < 6 || y >= S - 6);
            if (inCorner) {
                borderSum += l;
                borderSqSum += double(l) * double(l);
                borderCnt++;
            }
        }
    }
    smallBmp.UnlockBits(&bd);

    if (coloredPx > (S * S) / 160 || maxChroma > (isLocalHint ? 20 : 14)) {
        return false;
    }

    double bgMean = borderSum / std::max(1, borderCnt);
    double bgVar = std::max(0.0, (borderSqSum / std::max(1, borderCnt)) - bgMean * bgMean);
    double bgStd = std::sqrt(bgVar);

    if (bgMean < 24.0 || bgMean > 185.0 || bgStd > (isLocalHint ? 6.0 : 4.5)) {
        return false;
    }

    int borderNearBg = 0;
    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            bool inCorner = (x < 6 || x >= S - 6) && (y < 6 || y >= S - 6);
            if (inCorner) {
                if (std::abs(lum[y * S + x] - bgMean) <= 14.0) borderNearBg++;
            }
        }
    }
    if (double(borderNearBg) / std::max(1, borderCnt) < 0.95) return false;

    int bgCount = 0;
    int darkBelowBgCount = 0;
    int fgCount = 0;
    int fgOutsideCenter = 0;
    int minFgX = S, maxFgX = -1, minFgY = S, maxFgY = -1;
    double coreFgSum = 0.0, coreFgSqSum = 0.0;
    int coreFgCount = 0;

    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            float l = lum[y * S + x];
            if (std::abs(l - bgMean) <= 14.0) {
                bgCount++;
            }
            else if (l < bgMean - 18.0) {
                darkBelowBgCount++;
            }
            else if (l >= bgMean + 24.0) {
                fgCount++;
                if (x < minFgX) minFgX = x;
                if (x > maxFgX) maxFgX = x;
                if (y < minFgY) minFgY = y;
                if (y > maxFgY) maxFgY = y;

                if (x < 2 || x >= S - 2 || y < 2 || y >= S - 2) {
                    fgOutsideCenter++;
                }
                else if (x > 0 && x < S - 1 && y > 0 && y < S - 1) {
                    if (l >= bgMean + 30.0 &&
                        lum[y * S + (x - 1)] >= bgMean + 22.0 &&
                        lum[y * S + (x + 1)] >= bgMean + 22.0 &&
                        lum[(y - 1) * S + x] >= bgMean + 22.0 &&
                        lum[(y + 1) * S + x] >= bgMean + 22.0) {
                        coreFgSum += l;
                        coreFgSqSum += double(l) * double(l);
                        coreFgCount++;
                    }
                }
            }
        }
    }

    float bgRatio = float(bgCount) / float(S * S);

    if (bgRatio >= 0.985f) return true;

    if (darkBelowBgCount > (S * S) / 140) return false;

    if (bgRatio < 0.35f || fgCount < 30) return false;
    if (float(fgOutsideCenter) / float(fgCount) > 0.025f) return false;

    if (maxFgX >= minFgX && maxFgY >= minFgY) {
        float bw = float(maxFgX - minFgX + 1);
        float bh = float(maxFgY - minFgY + 1);
        float cx = (minFgX + maxFgX) * 0.5f;
        float cy = (minFgY + maxFgY) * 0.5f;
        float aspect = (bh > 0.0f) ? (bw / bh) : 0.0f;
        if (std::abs(cx - (S - 1) * 0.5f) > 7.5f || std::abs(cy - (S - 1) * 0.5f) > 7.5f) {
            return false;
        }
        if (aspect < 0.62f || aspect > 1.62f) {
            return false;
        }
    }

    if (coreFgCount >= 10) {
        double fgMean = coreFgSum / coreFgCount;
        double fgVar = std::max(0.0, (coreFgSqSum / coreFgCount) - fgMean * fgMean);
        double fgStd = std::sqrt(fgVar);

        int nonAaMidCount = 0;
        for (int y = 1; y < S - 1; ++y) {
            for (int x = 1; x < S - 1; ++x) {
                float l = lum[y * S + x];
                if (l > bgMean + 16.0 && l < fgMean - 16.0) {
                    bool nearEdge =
                        (std::abs(lum[y * S + (x - 1)] - l) > 18.0) ||
                        (std::abs(lum[y * S + (x + 1)] - l) > 18.0) ||
                        (std::abs(lum[(y - 1) * S + x] - l) > 18.0) ||
                        (std::abs(lum[(y + 1) * S + x] - l) > 18.0);
                    if (!nearEdge) nonAaMidCount++;
                }
            }
        }
        if (float(nonAaMidCount) / float(S * S) > 0.045f) return false;

        if (fgMean >= bgMean + 55.0 && fgStd <= (isLocalHint ? 16.0 : 12.0)) {
            return true;
        }
        return false;
    }

    return (bgRatio >= 0.70f);
}

void ExtractAccentColor(Bitmap* bmp, BYTE& outR, BYTE& outG, BYTE& outB, float& outBrightness, std::vector<AccentRgb>* outPalette = nullptr) {
    if (outPalette) outPalette->clear();
    if (!bmp || bmp->GetWidth() == 0 || bmp->GetHeight() == 0) {
        outR = 240; outG = 240; outB = 240; outBrightness = 0.3f;
        if (outPalette) outPalette->push_back({ outR, outG, outB });
        return;
    }

    const int SAMPLE_SIZE = 64;
    Bitmap resized(SAMPLE_SIZE, SAMPLE_SIZE, PixelFormat32bppARGB);
    {
        Graphics g(&resized);
        g.SetInterpolationMode(InterpolationModeBilinear);
        g.DrawImage(bmp, Rect(0, 0, SAMPLE_SIZE, SAMPLE_SIZE));
    }

    struct ColorBucket {
        double score = 0.0;
        double weightedR = 0.0;
        double weightedG = 0.0;
        double weightedB = 0.0;
        int count = 0;
    };

    std::vector<ColorBucket> buckets(4096);

    unsigned long long allSumR = 0, allSumG = 0, allSumB = 0;
    int allCount = 0;
    int vibrantCount = 0;

    Rect lockRect(0, 0, SAMPLE_SIZE, SAMPLE_SIZE);
    BitmapData bmpData;
    if (resized.LockBits(&lockRect, ImageLockModeRead, PixelFormat32bppARGB, &bmpData) == Ok) {
        const BYTE* pixels = static_cast<const BYTE*>(bmpData.Scan0);
        int stride = bmpData.Stride;

        for (int y = 0; y < SAMPLE_SIZE; ++y) {
            const BYTE* row = pixels + y * stride;

            float dy = (y - SAMPLE_SIZE * 0.5f) / (SAMPLE_SIZE * 0.5f);
            for (int x = 0; x < SAMPLE_SIZE; ++x) {
                BYTE b = row[x * 4 + 0];
                BYTE g = row[x * 4 + 1];
                BYTE r = row[x * 4 + 2];

                allSumR += r; allSumG += g; allSumB += b;
                allCount++;

                int maxVal = std::max({ r, g, b });
                int minVal = std::min({ r, g, b });
                int chroma = maxVal - minVal;
                float sat = (maxVal > 0) ? (float(chroma) / float(maxVal)) : 0.0f;
                float val = maxVal / 255.0f;

                if (chroma >= 40 && sat >= 0.24f && val >= 0.16f) {
                    vibrantCount++;

                    float dx = (x - SAMPLE_SIZE * 0.5f) / (SAMPLE_SIZE * 0.5f);
                    float distSq = std::min(1.0f, (dx * dx + dy * dy) * 0.5f);
                    float centerWeight = 1.2f - 0.4f * distSq;

                    float valWeight = std::clamp(1.0f - std::abs(val - 0.72f) * 1.15f, 0.25f, 1.0f);

                    float palePenalty = (minVal > 185) ? 0.15f : ((minVal > 155) ? 0.45f : 1.0f);

                    float chromaNorm = chroma / 255.0f;
                    float chromaWeight = (sat * sat) * (0.35f + 0.65f * chromaNorm);

                    double pixelScore = (chromaWeight * 100.0) * valWeight * centerWeight * palePenalty;

                    int qr = r >> 4;
                    int qg = g >> 4;
                    int qb = b >> 4;
                    int key = (qr << 8) | (qg << 4) | qb;

                    buckets[key].score += pixelScore;
                    buckets[key].weightedR += r * pixelScore;
                    buckets[key].weightedG += g * pixelScore;
                    buckets[key].weightedB += b * pixelScore;
                    buckets[key].count++;
                }
            }
        }
        resized.UnlockBits(&bmpData);
    }

    float avgR = allCount > 0 ? static_cast<float>(allSumR) / allCount : 0.0f;
    float avgG = allCount > 0 ? static_cast<float>(allSumG) / allCount : 0.0f;
    float avgB = allCount > 0 ? static_cast<float>(allSumB) / allCount : 0.0f;
    float avgBrightness = (0.299f * avgR + 0.587f * avgG + 0.114f * avgB) / 255.0f;

    if (g_use_accent_color && (vibrantCount > (allCount * 0.008))) {
        struct ClusterCand {
            double score = 0.0;
            int qr = 0, qg = 0, qb = 0;
        };
        std::vector<ClusterCand> cands;
        cands.reserve(256);

        int bestR = -1, bestG = -1, bestB = -1;
        double maxClusterScore = -1.0;

        for (int qr = 0; qr < 16; ++qr) {
            for (int qg = 0; qg < 16; ++qg) {
                for (int qb = 0; qb < 16; ++qb) {
                    int centerKey = (qr << 8) | (qg << 4) | qb;
                    if (buckets[centerKey].count == 0) continue;

                    double clusterScore = 0.0;
                    for (int dr = -1; dr <= 1; ++dr) {
                        int nr = qr + dr; if (nr < 0 || nr >= 16) continue;
                        for (int dg = -1; dg <= 1; ++dg) {
                            int ng = qg + dg; if (ng < 0 || ng >= 16) continue;
                            for (int db = -1; db <= 1; ++db) {
                                int nb = qb + db; if (nb < 0 || nb >= 16) continue;
                                int nKey = (nr << 8) | (ng << 4) | nb;

                                double neighborFactor = (dr == 0 && dg == 0 && db == 0) ? 1.0 : 0.5;
                                clusterScore += buckets[nKey].score * neighborFactor;
                            }
                        }
                    }

                    if (clusterScore > 0.0) {
                        cands.push_back({ clusterScore, qr, qg, qb });
                    }
                    if (clusterScore > maxClusterScore) {
                        maxClusterScore = clusterScore;
                        bestR = qr; bestG = qg; bestB = qb;
                    }
                }
            }
        }

        auto evalClusterColor = [&](int cr, int cg, int cb, BYTE& rOut, BYTE& gOut, BYTE& bOut) -> bool {
            double totalWeight = 0.0;
            double finalR = 0.0, finalG = 0.0, finalB = 0.0;
            for (int dr = -1; dr <= 1; ++dr) {
                int nr = cr + dr; if (nr < 0 || nr >= 16) continue;
                for (int dg = -1; dg <= 1; ++dg) {
                    int ng = cg + dg; if (ng < 0 || ng >= 16) continue;
                    for (int db = -1; db <= 1; ++db) {
                        int nb = cb + db; if (nb < 0 || nb >= 16) continue;
                        int nKey = (nr << 8) | (ng << 4) | nb;
                        if (buckets[nKey].score > 0.0) {
                            totalWeight += buckets[nKey].score;
                            finalR += buckets[nKey].weightedR;
                            finalG += buckets[nKey].weightedG;
                            finalB += buckets[nKey].weightedB;
                        }
                    }
                }
            }
            if (totalWeight <= 0.0) return false;
            rOut = static_cast<BYTE>(std::clamp(finalR / totalWeight, 0.0, 255.0));
            gOut = static_cast<BYTE>(std::clamp(finalG / totalWeight, 0.0, 255.0));
            bOut = static_cast<BYTE>(std::clamp(finalB / totalWeight, 0.0, 255.0));
            return true;
        };

        auto polishVividColor = [](BYTE& cr, BYTE& cg, BYTE& cb, bool isLightBg) -> bool {
            int maxV = std::max({ cr, cg, cb });
            int minV = std::min({ cr, cg, cb });
            float val = maxV / 255.0f;
            float sat = (maxV > 0) ? (float(maxV - minV) / float(maxV)) : 0.0f;
            float lum = (0.299f * cr + 0.587f * cg + 0.114f * cb) / 255.0f;

            if (isLightBg && lum > 0.86f && sat < 0.30f) return false;
            if (!isLightBg && val < 0.18f) return false;

            if (!isLightBg && val < 0.58f && sat >= 0.30f && maxV > 0) {
                float scale = (0.62f * 255.0f) / float(maxV);
                cr = static_cast<BYTE>(std::clamp(std::round(cr * scale), 0.0f, 255.0f));
                cg = static_cast<BYTE>(std::clamp(std::round(cg * scale), 0.0f, 255.0f));
                cb = static_cast<BYTE>(std::clamp(std::round(cb * scale), 0.0f, 255.0f));
            }
            BoostColorDensity(cr, cg, cb, isLightBg ? 0.85f : 0.92f);
            return true;
        };

        BYTE origR = 0, origG = 0, origB = 0;
        if (bestR != -1 && evalClusterColor(bestR, bestG, bestB, origR, origG, origB)) {

            outBrightness = avgBrightness;
            bool isLightBg = (avgBrightness >= 0.68f);

            bool primaryFallback = false;
            BYTE pR = origR, pG = origG, pB = origB;
            if (!polishVividColor(pR, pG, pB, isLightBg)) {
                if (isLightBg) { outR = 30; outG = 30; outB = 30; }
                else { outR = 240; outG = 240; outB = 240; }
                primaryFallback = true;
            }
            else {
                outR = pR; outG = pG; outB = pB;
            }

            if (outPalette) {
                outPalette->push_back({ outR, outG, outB });

                if (!primaryFallback && maxClusterScore > 0.0 && cands.size() > 1) {
                    std::sort(cands.begin(), cands.end(), [](const ClusterCand& a, const ClusterCand& b) {
                        return a.score > b.score;
                    });
                    struct PickedBin { int qr, qg, qb; };
                    std::vector<PickedBin> pickedBins;
                    pickedBins.push_back({ bestR, bestG, bestB });

                    const double minScoreThresh = std::max(100.0, maxClusterScore * 0.20);
                    for (const auto& c : cands) {
                        if (static_cast<int>(outPalette->size()) >= MAX_MULTI_ACCENT_COLORS) break;
                        if (c.score < minScoreThresh) break;

                        bool tooCloseBin = false;
                        for (const auto& pb : pickedBins) {
                            if (std::abs(c.qr - pb.qr) <= 2 && std::abs(c.qg - pb.qg) <= 2 && std::abs(c.qb - pb.qb) <= 2) {
                                tooCloseBin = true;
                                break;
                            }
                        }
                        if (tooCloseBin) continue;

                        BYTE cr = 0, cg = 0, cb = 0;
                        if (!evalClusterColor(c.qr, c.qg, c.qb, cr, cg, cb)) continue;
                        if (!polishVividColor(cr, cg, cb, isLightBg)) continue;

                        float cHue = RgbToHueDeg(cr, cg, cb);
                        int cChroma = std::max({ cr, cg, cb }) - std::min({ cr, cg, cb });
                        bool distinct = true;
                        for (const auto& existing : *outPalette) {
                            double dr = double(cr) - double(existing.r);
                            double dg = double(cg) - double(existing.g);
                            double db = double(cb) - double(existing.b);
                            double rgbDist = std::sqrt(dr * dr + dg * dg + db * db);
                            if (rgbDist < 72.0) { distinct = false; break; }

                            int exChroma = std::max({ existing.r, existing.g, existing.b }) - std::min({ existing.r, existing.g, existing.b });
                            if (cChroma >= 40 && exChroma >= 40) {
                                float hDiff = HueDiffDeg(cHue, RgbToHueDeg(existing.r, existing.g, existing.b));
                                if (hDiff < 26.0f && rgbDist < 120.0) { distinct = false; break; }
                            }
                        }
                        if (!distinct) continue;

                        pickedBins.push_back({ c.qr, c.qg, c.qb });
                        outPalette->push_back({ cr, cg, cb });
                    }
                }
            }
            return;
        }
    }

    if (avgBrightness < 0.68f) { outR = 240; outG = 240; outB = 240; outBrightness = avgBrightness; }
    else { outR = 30; outG = 30; outB = 30; outBrightness = avgBrightness; }
    if (outPalette) outPalette->push_back({ outR, outG, outB });
}

void SaveTrackToHistory(const SpotifyTrackInfo& track) {
    if (track.track_name.empty()) return;
    std::wstring filePath = g_config_file;
    wchar_t* appDataPath = nullptr; size_t len = 0;
    if (_wdupenv_s(&appDataPath, &len, L"APPDATA") == 0 && appDataPath != nullptr) {
        std::wstring dirPath = std::wstring(appDataPath) + L"\\Spotify_Overlay";
        filePath = dirPath + L"\\history.txt";
        free(appDataPath);
    }
    std::ofstream ofs(filePath, std::ios::app);
    if (ofs.is_open()) {
        ofs << "Track: " << track.track_name << " | Artist: " << track.artist_name << " | Time: " << track.timestamp << "\n";
        ofs.close();
    }
}

void AddRoundRect(GraphicsPath& path, float x, float y, float w, float h, float radius) {
    float d = radius * 2.0f;
    path.AddArc(x, y, d, d, 180, 90); path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90); path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
}

class RollingDigitAnimation {
public:
    float current = 0.0f; float target = 0.0f; float velocity = 0.0f; float speed = 0.06f;
    void setTarget(float t) { target = t; }
    void setImmediate(float t) { current = target = t; velocity = 0.0f; }
    bool isSettled() const { return std::abs(target - current) < 0.0008f && std::abs(velocity) < 0.0008f; }
    void update(float dt = 0.0166f) {
        if (std::abs(target - current) > 10.0f) {
            current = target;
            velocity = 0.0f;
            return;
        }
        if (!g_physics_motion) {
            float factor = 1.0f - std::exp(-speed * 60.0f * dt);
            current += (target - current) * factor;
            velocity = 0.0f;
            if (std::abs(target - current) < 0.0008f) current = target;
            return;
        }
        float remaining = std::clamp(dt, 0.0001f, 0.05f);
        while (remaining > 0.0001f) {
            float step = std::min(remaining, 0.004f);
            float force = -145.0f * (current - target);
            float damp = -8.2f * velocity;
            velocity += (force + damp) * step;
            current += velocity * step;
            remaining -= step;
        }
        if (isSettled()) {
            current = target;
            velocity = 0.0f;
        }
    }
};

class RollingTimeRenderer {
public:
    RollingDigitAnimation m1, m2, s1, s2; int last_total_seconds = -1;
    bool isSettled() const { return m1.isSettled() && m2.isSettled() && s1.isSettled() && s2.isSettled(); }
    void update(int total_seconds, float dt = 0.0166f) {
        int cur_m1 = total_seconds / 600; int cur_m2 = (total_seconds / 60) % 10;
        int cur_s1 = (total_seconds % 60) / 10; int cur_s2 = total_seconds % 10;
        if (last_total_seconds == -1) {
            m1.setImmediate((float)cur_m1); m2.setImmediate((float)cur_m2);
            s1.setImmediate((float)cur_s1); s2.setImmediate((float)cur_s2);
        }
        else {
            m1.setTarget((float)cur_m1); m2.setTarget((float)cur_m2);
            s1.setTarget((float)cur_s1); s2.setTarget((float)cur_s2);
        }
        last_total_seconds = total_seconds;
        m1.update(dt); m2.update(dt); s1.update(dt); s2.update(dt);
    }
};

class RollingTextRenderer {
public:
    std::wstring currentText = L""; std::wstring targetText = L""; Animation rollAnim;
    bool hasPassedTarget = true;
    RollingTextRenderer() { rollAnim.speed = 0.06f; rollAnim.setImmediate(1.0f); }
    void setText(const std::wstring& newText) {
        if (targetText != newText) {
            if (targetText.empty()) { currentText = targetText = newText; rollAnim.setImmediate(1.0f); hasPassedTarget = true; }
            else { currentText = targetText; targetText = newText; rollAnim.setImmediate(0.0f); rollAnim.set(1.0f); hasPassedTarget = false; }
        }
    }
    bool isSettled() const { return rollAnim.isSettled(); }
    void update(float dt = 0.0166f) {
        rollAnim.updateSpring(dt, 130.0f, 7.6f, g_physics_motion);
        if (rollAnim.current >= 0.98f) hasPassedTarget = true;
    }
};

size_t WriteCallback(void* contents, size_t size, size_t nmemb, std::string* userp) {
    userp->append((char*)contents, size * nmemb);
    return size * nmemb;
}

struct MemoryBuffer { std::vector<char> data; };
size_t ImageWriteCallback(void* contents, size_t size, size_t nmemb, void* userp) {
    size_t total_size = size * nmemb;
    MemoryBuffer* mem = (MemoryBuffer*)userp;
    mem->data.insert(mem->data.end(), (char*)contents, (char*)contents + total_size);
    return total_size;
}

std::vector<char> DownloadImageBytes(const std::string& url) {
    std::vector<char> buffer;
    if (url.empty()) return buffer;

    for (int retry = 0; retry < 3; ++retry) {
        CURL* curl = curl_easy_init();
        if (curl) {
            MemoryBuffer mem;
            curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
            curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
            curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, ImageWriteCallback);
            curl_easy_setopt(curl, CURLOPT_WRITEDATA, &mem);
            curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
            curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 5L);
            curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);

            CURLcode res = curl_easy_perform(curl);
            long response_code = 0;
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
            curl_easy_cleanup(curl);

            if (res == CURLE_OK && response_code == 200 && !mem.data.empty()) {
                buffer = std::move(mem.data);
                break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(300 * (retry + 1)));
    }
    return buffer;
}

struct PreparedAlbumArt {
    std::shared_ptr<Gdiplus::Bitmap> bitmap;
    BYTE r = 240, g = 240, b = 240;
    std::vector<AccentRgb> multi_accents;
    float brightness = 0.3f;
    std::string track_key = "";
    bool is_spotify_api = false;
    bool force_recalc = false;
    bool is_empty_art = false;
    bool hasThumb = false;
    BYTE thumbRgb[16 * 16 * 3]{};
};

inline bool BuildAlbumThumb16(Gdiplus::Bitmap* bmp, BYTE outRgb[16 * 16 * 3]) {
    if (!bmp || bmp->GetWidth() == 0 || bmp->GetHeight() == 0) return false;
    constexpr int N = 16;
    Gdiplus::Bitmap smallBmp(N, N, PixelFormat32bppARGB);
    {
        Gdiplus::Graphics g(&smallBmp);
        g.SetInterpolationMode(Gdiplus::InterpolationModeBilinear);
        g.DrawImage(bmp, Gdiplus::Rect(0, 0, N, N));
    }
    Gdiplus::Rect rc(0, 0, N, N);
    Gdiplus::BitmapData bd{};
    if (smallBmp.LockBits(&rc, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &bd) != Gdiplus::Ok) return false;
    const BYTE* base = static_cast<const BYTE*>(bd.Scan0);
    int idx = 0;
    for (int y = 0; y < N; ++y) {
        const BYTE* row = base + y * bd.Stride;
        for (int x = 0; x < N; ++x) {
            outRgb[idx++] = row[x * 4 + 2];
            outRgb[idx++] = row[x * 4 + 1];
            outRgb[idx++] = row[x * 4 + 0];
        }
    }
    smallBmp.UnlockBits(&bd);
    return true;
}

inline bool IsAlbumArtSimilar(
    const BYTE a[16 * 16 * 3], BYTE aAccR, BYTE aAccG, BYTE aAccB, float aBright,
    const BYTE b[16 * 16 * 3], BYTE bAccR, BYTE bAccG, BYTE bAccB, float bBright)
{
    constexpr int N = 16;
    constexpr int P = N * N;

    double diffSum = 0.0;
    double cellDiff[16]{};
    float lumA[P]{}, lumB[P]{};
    double meanR_A = 0.0, meanG_A = 0.0, meanB_A = 0.0, meanL_A = 0.0;
    double meanR_B = 0.0, meanG_B = 0.0, meanB_B = 0.0, meanL_B = 0.0;

    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            int p = y * N + x;
            int idx = p * 3;
            double rA = a[idx], gA = a[idx + 1], bA = a[idx + 2];
            double rB = b[idx], gB = b[idx + 1], bB = b[idx + 2];

            double d = (std::abs(rA - rB) + std::abs(gA - gB) + std::abs(bA - bB)) / 3.0;
            diffSum += d;
            cellDiff[(y / 4) * 4 + (x / 4)] += d;

            float lA = static_cast<float>(0.299 * rA + 0.587 * gA + 0.114 * bA);
            float lB = static_cast<float>(0.299 * rB + 0.587 * gB + 0.114 * bB);
            lumA[p] = lA;
            lumB[p] = lB;

            meanR_A += rA; meanG_A += gA; meanB_A += bA; meanL_A += lA;
            meanR_B += rB; meanG_B += gB; meanB_B += bB; meanL_B += lB;
        }
    }

    float pixelSim = static_cast<float>(1.0 - (diffSum / (P * 255.0)));

    std::sort(std::begin(cellDiff), std::end(cellDiff), std::greater<double>());
    double worst2Mae = (cellDiff[0] + cellDiff[1]) / (2.0 * 16.0);
    float localPatchSim = static_cast<float>(1.0 - (worst2Mae / 255.0));

    meanR_A /= P; meanG_A /= P; meanB_A /= P; meanL_A /= P;
    meanR_B /= P; meanG_B /= P; meanB_B /= P; meanL_B /= P;

    double covRGB = 0.0, varA_RGB = 0.0, varB_RGB = 0.0;
    double covL = 0.0, varA_L = 0.0, varB_L = 0.0;
    for (int p = 0; p < P; ++p) {
        int idx = p * 3;
        double drA = a[idx] - meanR_A, drB = b[idx] - meanR_B;
        double dgA = a[idx + 1] - meanG_A, dgB = b[idx + 1] - meanG_B;
        double dbA = a[idx + 2] - meanB_A, dbB = b[idx + 2] - meanB_B;
        covRGB += drA * drB + dgA * dgB + dbA * dbB;
        varA_RGB += drA * drA + dgA * dgA + dbA * dbA;
        varB_RGB += drB * drB + dgB * dgB + dbB * dbB;

        double dlA = lumA[p] - meanL_A, dlB = lumB[p] - meanL_B;
        covL += dlA * dlB;
        varA_L += dlA * dlA;
        varB_L += dlB * dlB;
    }

    auto calcZncc = [&](double cov, double varA, double varB, double flatEps) -> float {
        bool flatA = (varA < flatEps);
        bool flatB = (varB < flatEps);
        if (flatA && flatB) return pixelSim;
        if (flatA != flatB) return 0.0f;
        double denom = std::sqrt(varA * varB);
        if (denom < 1e-6) return 0.0f;
        return std::clamp(static_cast<float>(cov / denom), 0.0f, 1.0f);
    };

    float structRgbSim = calcZncc(covRGB, varA_RGB, varB_RGB, 768.0 * 16.0);
    float structLumSim = calcZncc(covL, varA_L, varB_L, 256.0 * 16.0);

    double gradDot = 0.0, gradNormA = 0.0, gradNormB = 0.0;
    for (int y = 1; y < N - 1; ++y) {
        for (int x = 1; x < N - 1; ++x) {
            float gxA = lumA[y * N + (x + 1)] - lumA[y * N + (x - 1)];
            float gyA = lumA[(y + 1) * N + x] - lumA[(y - 1) * N + x];
            float gxB = lumB[y * N + (x + 1)] - lumB[y * N + (x - 1)];
            float gyB = lumB[(y + 1) * N + x] - lumB[(y - 1) * N + x];
            gradDot += gxA * gxB + gyA * gyB;
            gradNormA += gxA * gxA + gyA * gyA;
            gradNormB += gxB * gxB + gyB * gyB;
        }
    }
    float edgeSim = 0.0f;
    {
        constexpr double flatGradEps = 196.0 * 2.0 * 16.0;
        bool flatA = (gradNormA < flatGradEps);
        bool flatB = (gradNormB < flatGradEps);
        if (flatA && flatB) edgeSim = pixelSim;
        else if (flatA != flatB) edgeSim = 0.0f;
        else {
            double denom = std::sqrt(gradNormA * gradNormB);
            edgeSim = (denom > 1e-6) ? std::clamp(static_cast<float>(gradDot / denom), 0.0f, 1.0f) : 0.0f;
        }
    }

    double dAccR = static_cast<double>(aAccR) - static_cast<double>(bAccR);
    double dAccG = static_cast<double>(aAccG) - static_cast<double>(bAccG);
    double dAccB = static_cast<double>(aAccB) - static_cast<double>(bAccB);
    double accDist = std::sqrt(dAccR * dAccR + dAccG * dAccG + dAccB * dAccB) / 441.6729559;
    float accentColorSim = std::clamp(static_cast<float>(1.0 - accDist), 0.0f, 1.0f);
    float brightSim = std::clamp(1.0f - std::abs(aBright - bBright), 0.0f, 1.0f);
    float accentSim = accentColorSim * 0.75f + brightSim * 0.25f;

    float layoutSim = structRgbSim * 0.55f + structLumSim * 0.20f + edgeSim * 0.25f;
    float colorSim = pixelSim * 0.45f + localPatchSim * 0.55f;
    float combined = layoutSim * 0.48f + colorSim * 0.34f + accentSim * 0.18f;

    return (combined >= 0.87f) &&
           (layoutSim >= 0.80f) &&
           (localPatchSim >= 0.78f) &&
           (accentSim >= 0.82f);
}

std::shared_ptr<PreparedAlbumArt> g_prepared_art = nullptr;
std::shared_ptr<Gdiplus::Bitmap> g_latest_raw_bitmap = nullptr;
std::string g_latest_art_track_key = "";
bool g_latest_art_is_spotify_api = false;
int g_latest_art_req_id = -1;
std::mutex g_art_mtx;
std::mutex g_render_mtx;
std::atomic<int> g_active_gdiplus_workers{ 0 };

void NotifyNoAlbumArt(std::string trackKey, bool isSpotifyApi, int reqId = -1) {
    if (g_is_exiting) return;
    if (reqId > 0 && reqId != g_current_request_id.load()) return;
    auto prep = std::make_shared<PreparedAlbumArt>();
    prep->bitmap = nullptr;
    prep->r = 240; prep->g = 240; prep->b = 240;
    prep->multi_accents = { { 240, 240, 240 } };
    prep->brightness = 0.2f;
    prep->track_key = std::move(trackKey);
    prep->is_spotify_api = isSpotifyApi;
    prep->force_recalc = false;
    prep->is_empty_art = true;
    prep->hasThumb = false;

    std::lock_guard<std::mutex> lock(g_art_mtx);
    if (g_is_exiting) return;
    if (reqId > 0 && reqId != g_current_request_id.load()) return;
    if (!isSpotifyApi && g_latest_art_is_spotify_api && g_latest_art_track_key == prep->track_key && g_latest_raw_bitmap != nullptr) {
        return;
    }
    g_latest_raw_bitmap = nullptr;
    g_latest_art_track_key = prep->track_key;
    g_latest_art_is_spotify_api = isSpotifyApi;
    if (reqId > 0) g_latest_art_req_id = reqId;
    g_prepared_art = prep;
}

void ProcessAlbumArtAsync(std::vector<char> bytes, std::string trackKey, bool isSpotifyApi, bool saveToFile = true, bool isLocalHint = false, int reqId = -1) {
    if (reqId > 0 && reqId != g_current_request_id.load()) return;
    if (bytes.empty() || g_is_exiting) {
        if (!g_is_exiting) NotifyNoAlbumArt(std::move(trackKey), isSpotifyApi, reqId);
        return;
    }
    struct WorkerScope {
        WorkerScope() { g_active_gdiplus_workers.fetch_add(1); }
        ~WorkerScope() { g_active_gdiplus_workers.fetch_sub(1); }
    } workerScope;
    if (g_is_exiting) return;
    try {

    std::shared_ptr<Gdiplus::Bitmap> decodedBmp = nullptr;
    HGLOBAL hGlob = GlobalAlloc(GMEM_MOVEABLE, bytes.size());
    if (hGlob) {
        void* pData = GlobalLock(hGlob);
        if (pData) {
            memcpy(pData, bytes.data(), bytes.size());
            GlobalUnlock(hGlob);
            IStream* pStream = nullptr;
            if (CreateStreamOnHGlobal(hGlob, TRUE, &pStream) == S_OK) {
                Gdiplus::Bitmap* tempBmp = Gdiplus::Bitmap::FromStream(pStream);
                if (tempBmp && tempBmp->GetLastStatus() == Gdiplus::Ok && tempBmp->GetWidth() > 0) {
                    Gdiplus::Bitmap* cloned = tempBmp->Clone(0, 0, tempBmp->GetWidth(), tempBmp->GetHeight(), PixelFormat32bppARGB);
                    decodedBmp = std::shared_ptr<Gdiplus::Bitmap>(cloned);
                }
                if (tempBmp) delete tempBmp;
                pStream->Release();
            }
        }
        else {
            GlobalFree(hGlob);
        }
    }

    if (reqId > 0 && reqId != g_current_request_id.load()) return;

    if (!decodedBmp || g_is_exiting) {
        if (!g_is_exiting) NotifyNoAlbumArt(std::move(trackKey), isSpotifyApi, reqId);
        return;
    }

    if ((!isSpotifyApi || isLocalHint) && IsDefaultPlaceholderAlbumArt(decodedBmp.get(), isLocalHint)) {
        NotifyNoAlbumArt(std::move(trackKey), isSpotifyApi, reqId);
        return;
    }

    BYTE r = 240, g = 240, b = 240;
    float bright = 0.3f;
    std::vector<AccentRgb> palette;
    ExtractAccentColor(decodedBmp.get(), r, g, b, bright, &palette);

    if (reqId > 0 && reqId != g_current_request_id.load()) return;

    if (saveToFile && !g_is_exiting) {
        CLSID pngClsid;
        if (GetEncoderClsid(L"image/png", &pngClsid) != -1) {
            decodedBmp->Save(g_album_art_file.c_str(), &pngClsid, NULL);
        }
    }

    if (g_is_exiting) return;

    auto prep = std::make_shared<PreparedAlbumArt>();
    prep->bitmap = decodedBmp;
    prep->r = r; prep->g = g; prep->b = b;
    prep->multi_accents = std::move(palette);
    prep->brightness = bright;
    prep->track_key = trackKey;
    prep->is_spotify_api = isSpotifyApi;
    prep->force_recalc = false;
    prep->is_empty_art = false;
    prep->hasThumb = BuildAlbumThumb16(decodedBmp.get(), prep->thumbRgb);

    std::lock_guard<std::mutex> lock(g_art_mtx);
    if (g_is_exiting) return;
    if (reqId > 0 && reqId != g_current_request_id.load()) return;
    if (!isSpotifyApi && g_latest_art_is_spotify_api && g_latest_art_track_key == trackKey && g_latest_raw_bitmap != nullptr) {
        return;
    }
    g_latest_raw_bitmap = decodedBmp;
    g_latest_art_track_key = trackKey;
    g_latest_art_is_spotify_api = isSpotifyApi;
    if (reqId > 0) g_latest_art_req_id = reqId;
    g_prepared_art = prep;
    }
    catch (...) {}
}

void RecalculateCurrentArtColorAsync() {
    if (g_is_exiting) return;
    std::shared_ptr<Gdiplus::Bitmap> bmpCopy;
    std::string keyCopy;
    {
        std::lock_guard<std::mutex> lock(g_art_mtx);
        bmpCopy = g_latest_raw_bitmap;
        keyCopy = g_latest_art_track_key;
    }
    if (!bmpCopy) return;

    g_active_gdiplus_workers.fetch_add(1);
    try {
        std::thread([bmpCopy = std::move(bmpCopy), keyCopy = std::move(keyCopy)]() mutable {
            struct WorkerRelease {
                ~WorkerRelease() { g_active_gdiplus_workers.fetch_sub(1); }
            } releaseGuard;
            try {
                if (!g_is_exiting && bmpCopy) {
                    BYTE r = 240, g = 240, b = 240;
                    float bright = 0.3f;
                    std::vector<AccentRgb> palette;
                    ExtractAccentColor(bmpCopy.get(), r, g, b, bright, &palette);

                    if (!g_is_exiting) {
                        auto prep = std::make_shared<PreparedAlbumArt>();
                        prep->bitmap = bmpCopy;
                        prep->r = r; prep->g = g; prep->b = b;
                        prep->multi_accents = std::move(palette);
                        prep->brightness = bright;
                        prep->track_key = keyCopy;
                        prep->is_spotify_api = true;
                        prep->force_recalc = true;
                        prep->is_empty_art = false;

                        std::lock_guard<std::mutex> lock(g_art_mtx);
                        if (!g_is_exiting) g_prepared_art = prep;
                    }
                }
            }
            catch (...) {}
            bmpCopy.reset();
        }).detach();
    }
    catch (...) {
        bmpCopy.reset();
        g_active_gdiplus_workers.fetch_sub(1);
    }
}

void ParseLrc(const std::string& lrcStr, LyricsData& lyricsData, const std::string& trackName) {
    lyricsData.lines.clear(); lyricsData.has_lyrics = false;
    std::istringstream iss(lrcStr); std::string line;
    std::wstring wTrackName = Utf8ToWide(trackName);
    std::transform(wTrackName.begin(), wTrackName.end(), wTrackName.begin(), ::towlower);
    bool in_metadata_header = true;

    std::vector<LrcLine> rawLines;

    while (std::getline(iss, line)) {
        if (line.size() >= 10 && line[0] == '[') {
            size_t endBracket = line.find(']');
            if (endBracket != std::string::npos && endBracket >= 9) {
                std::string timeStr = line.substr(1, endBracket - 1);
                std::string textStr = line.substr(endBracket + 1);
                int min = 0; float sec = 0.0f;
                if (sscanf(timeStr.c_str(), "%d:%f", &min, &sec) == 2) {
                    std::wstring wText = Utf8ToWide(textStr);
                    while (!wText.empty() && (wText.front() == L' ' || wText.front() == L'\t')) wText.erase(wText.begin());
                    while (!wText.empty() && (wText.back() == L' ' || wText.back() == L'\t' || wText.back() == L'\r' || wText.back() == L'\n')) wText.pop_back();
                    if (wText.empty()) continue;

                    if (in_metadata_header) {
                        std::wstring wTextLower = wText;
                        std::transform(wTextLower.begin(), wTextLower.end(), wTextLower.begin(), ::towlower);
                        bool is_metadata = false;
                        std::vector<std::wstring> keywords = { L"作词", L"作詞", L"作曲", L"编曲", L"編曲", L"填词", L"谱曲", L"演唱", L"歌手", L"lyric", L"composer", L"arranger", L"vocal", L"prod", L"by:" };
                        for (const auto& kw : keywords) { if (wTextLower.find(kw) != std::wstring::npos) { is_metadata = true; break; } }
                        if (!is_metadata && !wTrackName.empty() && wTextLower.find(wTrackName) != std::wstring::npos) is_metadata = true;
                        if (!is_metadata && (wTextLower.find(L":") != std::wstring::npos || wTextLower.find(L"：") != std::wstring::npos || wTextLower.find(L"|") != std::wstring::npos)) is_metadata = true;

                        if (is_metadata) continue;
                        else in_metadata_header = false;
                    }

                    LrcLine lrcLine;
                    lrcLine.time_ms = min * 60000 + static_cast<int>(sec * 1000);
                    lrcLine.text = wText;
                    rawLines.push_back(lrcLine);
                }
            }
        }
    }

    if (rawLines.empty()) return;

    std::sort(rawLines.begin(), rawLines.end(), [](const LrcLine& a, const LrcLine& b) {
        return a.time_ms < b.time_ms;
        });

    if (rawLines.front().time_ms >= 2000) {
        lyricsData.lines.push_back({ 0, L"前奏" });
    }

    for (size_t i = 0; i < rawLines.size(); ++i) {
        lyricsData.lines.push_back(rawLines[i]);
    }

    if (!lyricsData.lines.empty()) lyricsData.has_lyrics = true;
}

int ProgressCallback(void* clientp, curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal, curl_off_t ulnow) {
    int myRequestId = *static_cast<int*>(clientp);
    if (myRequestId != g_current_request_id.load()) return 1;
    return 0;
}

void FetchLyrics(const std::string& trackName, const std::string& allArtists, const std::vector<std::string>& artistList, int requestId, bool isSpotifyApi, bool silentBackground = false, bool hasExistingCache = false) {
    try {
    if (!IsValidLyricsTrackName(trackName)) {
        if (!silentBackground) {
            std::lock_guard<std::mutex> lock(g_lyrics_mtx);
            if (requestId == g_current_request_id.load()) g_is_fetching_lyrics = false;
        }
        return;
    }

    std::vector<std::string> searchArtists;
    if (!artistList.empty()) searchArtists.push_back(artistList[0]);
    if (std::find(searchArtists.begin(), searchArtists.end(), allArtists) == searchArtists.end()) searchArtists.push_back(allArtists);
    for (size_t i = 1; i < artistList.size(); ++i) {
        if (std::find(searchArtists.begin(), searchArtists.end(), artistList[i]) == searchArtists.end()) searchArtists.push_back(artistList[i]);
    }

    bool lyricsFound = false; bool explicitNotFound = false; bool hasNetworkError = false; LyricsData finalLyricsData;
    std::string fetchedRawLrc;

    std::string apiTag = isSpotifyApi ? "[by: Spotify API]\r\n" : "[by: No Use API (GSMTC)]\r\n";

    for (const auto& artist : searchArtists) {
        if (requestId != g_current_request_id.load()) return;
        int retryCount = 0; int notFoundCount = 0;

        while (retryCount < 3) {
            if (requestId != g_current_request_id.load()) return;

            std::string url = "https://lrclib.net/api/get?track_name=" + UrlEncode(trackName) + "&artist_name=" + UrlEncode(artist);
            CURL* curl = curl_easy_init(); std::string response_string; HeaderUserData header_data;
            if (curl) {
                curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
                curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
                curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
                curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
                curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback); curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_string);
                curl_easy_setopt(curl, CURLOPT_IPRESOLVE, CURL_IPRESOLVE_V4); curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L); curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
                curl_easy_setopt(curl, CURLOPT_USERAGENT, "SpotifyOverlayLyricsFetcher/1.0");
                curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, ProgressCallback); curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &requestId); curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
                curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, HeaderCallback); curl_easy_setopt(curl, CURLOPT_HEADERDATA, &header_data);

                CURLcode res = curl_easy_perform(curl);
                long response_code = 0; curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
                curl_easy_cleanup(curl);

                if (requestId != g_current_request_id.load()) return;

                if (response_code == 429) {
                    int wait_sec = (header_data.retry_after > 0) ? header_data.retry_after : 2;
                    std::this_thread::sleep_for(std::chrono::seconds(wait_sec) + std::chrono::milliseconds(300));
                    retryCount++; continue;
                }

                if (res == CURLE_OK && response_code == 200) {
                    try {
                        auto js = json::parse(response_string);
                        if (js.contains("syncedLyrics") && !js["syncedLyrics"].is_null()) {
                            std::string rawSynced = js["syncedLyrics"].get<std::string>();
                            ParseLrc(rawSynced, finalLyricsData, trackName);
                            if (finalLyricsData.has_lyrics) {
                                fetchedRawLrc = std::move(rawSynced);
                                lyricsFound = true;
                            }
                        }
                    }
                    catch (...) {}
                    break;
                }
                else if (response_code == 404) {
                    notFoundCount++;
                    if (notFoundCount < 2) { std::this_thread::sleep_for(std::chrono::milliseconds(300)); retryCount++; continue; }
                    explicitNotFound = true; break;
                }
                else if (res == CURLE_ABORTED_BY_CALLBACK) return;
                else {
                    hasNetworkError = true;
                    break;
                }
            }
            else break;
        }
        if (lyricsFound) break;
    }

    if (!lyricsFound) {
        if (requestId != g_current_request_id.load()) return;
        std::string mainArtist = artistList.empty() ? "" : artistList[0];
        std::string neteaseSearchUrl = "https://music.163.com/api/search/get/web?s=" + UrlEncode(trackName + " " + mainArtist) + "&type=1";

        CURL* curl = curl_easy_init(); std::string search_response;
        if (curl) {
            curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
            curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
            curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
            curl_easy_setopt(curl, CURLOPT_URL, neteaseSearchUrl.c_str());
            curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback); curl_easy_setopt(curl, CURLOPT_WRITEDATA, &search_response);
            curl_easy_setopt(curl, CURLOPT_IPRESOLVE, CURL_IPRESOLVE_V4); curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L); curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
            curl_easy_setopt(curl, CURLOPT_USERAGENT, "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36"); curl_easy_setopt(curl, CURLOPT_REFERER, "https://music.163.com/");
            curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, ProgressCallback); curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &requestId); curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);

            CURLcode res = curl_easy_perform(curl);
            long response_code = 0; curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
            curl_easy_cleanup(curl);

            if (requestId != g_current_request_id.load()) return;

            if (res == CURLE_OK && response_code == 200) {
                try {
                    auto js = json::parse(search_response); std::vector<std::string> songIds;
                    if (js.contains("trp") && js["trp"].contains("rules") && js["trp"]["rules"].is_array()) {
                        std::regex re(R"(::(\d+)::)");
                        for (const auto& rule : js["trp"]["rules"]) {
                            std::string ruleStr = rule.get<std::string>(); std::smatch match;
                            if (std::regex_search(ruleStr, match, re) && match.size() > 1) songIds.push_back(match[1].str());
                        }
                    }
                    auto StrToLower = [](std::string s) { std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); }); return s; };
                    std::string targetArtistLower = StrToLower(mainArtist); std::string targetTrackLower = StrToLower(trackName);
                    std::string finalLrcText = ""; LyricsData finalLrcData; bool foundExactMatch = false;

                    for (size_t idx = 0; idx < songIds.size(); ++idx) {
                        std::string songId = songIds[idx]; if (requestId != g_current_request_id.load()) return;
                        std::string detailUrl = "https://music.163.com/api/song/detail/?id=" + songId + "&ids=[" + songId + "]";
                        CURL* curlDetail = curl_easy_init(); std::string detail_response; bool titleVerified = false; std::string actualSongName = "";

                        if (curlDetail) {

                            curl_easy_setopt(curlDetail, CURLOPT_NOSIGNAL, 1L);
                            curl_easy_setopt(curlDetail, CURLOPT_TIMEOUT, 20L);
                            curl_easy_setopt(curlDetail, CURLOPT_CONNECTTIMEOUT, 10L);
                            curl_easy_setopt(curlDetail, CURLOPT_URL, detailUrl.c_str()); curl_easy_setopt(curlDetail, CURLOPT_WRITEFUNCTION, WriteCallback); curl_easy_setopt(curlDetail, CURLOPT_WRITEDATA, &detail_response);
                            curl_easy_setopt(curlDetail, CURLOPT_IPRESOLVE, CURL_IPRESOLVE_V4); curl_easy_setopt(curlDetail, CURLOPT_SSL_VERIFYPEER, 0L); curl_easy_setopt(curlDetail, CURLOPT_SSL_VERIFYHOST, 0L);
                            curl_easy_setopt(curlDetail, CURLOPT_USERAGENT, "Mozilla/5.0");
                            curl_easy_setopt(curlDetail, CURLOPT_XFERINFOFUNCTION, ProgressCallback); curl_easy_setopt(curlDetail, CURLOPT_XFERINFODATA, &requestId); curl_easy_setopt(curlDetail, CURLOPT_NOPROGRESS, 0L);
                            CURLcode resDetail = curl_easy_perform(curlDetail); curl_easy_cleanup(curlDetail);
                            if (resDetail == CURLE_ABORTED_BY_CALLBACK || requestId != g_current_request_id.load()) return;
                            if (resDetail == CURLE_OK) {
                                try {
                                    auto detailJs = json::parse(detail_response);
                                    if (detailJs.contains("songs") && detailJs["songs"].is_array() && !detailJs["songs"].empty()) {
                                        actualSongName = detailJs["songs"][0].contains("name") ? detailJs["songs"][0]["name"].get<std::string>() : "";
                                        std::string actualLower = StrToLower(actualSongName);
                                        if (actualLower.find(targetTrackLower) != std::string::npos || targetTrackLower.find(actualLower) != std::string::npos) titleVerified = true;
                                    }
                                }
                                catch (...) {}
                            }
                        }

                        if (!titleVerified) continue;

                        std::string lyricUrl = "https://music.163.com/api/song/lyric?id=" + songId + "&lv=1&kv=1&tv=-1";
                        CURL* curlLrc = curl_easy_init(); std::string lyric_response;
                        if (curlLrc) {
                            curl_easy_setopt(curlLrc, CURLOPT_NOSIGNAL, 1L);
                            curl_easy_setopt(curlLrc, CURLOPT_TIMEOUT, 20L);
                            curl_easy_setopt(curlLrc, CURLOPT_CONNECTTIMEOUT, 10L);
                            curl_easy_setopt(curlLrc, CURLOPT_URL, lyricUrl.c_str()); curl_easy_setopt(curlLrc, CURLOPT_WRITEFUNCTION, WriteCallback); curl_easy_setopt(curlLrc, CURLOPT_WRITEDATA, &lyric_response);
                            curl_easy_setopt(curlLrc, CURLOPT_IPRESOLVE, CURL_IPRESOLVE_V4); curl_easy_setopt(curlLrc, CURLOPT_SSL_VERIFYPEER, 0L); curl_easy_setopt(curlLrc, CURLOPT_SSL_VERIFYHOST, 0L);
                            curl_easy_setopt(curlLrc, CURLOPT_USERAGENT, "Mozilla/5.0"); curl_easy_setopt(curlLrc, CURLOPT_REFERER, "https://music.163.com/");
                            curl_easy_setopt(curlLrc, CURLOPT_XFERINFOFUNCTION, ProgressCallback); curl_easy_setopt(curlLrc, CURLOPT_XFERINFODATA, &requestId); curl_easy_setopt(curlLrc, CURLOPT_NOPROGRESS, 0L);
                            CURLcode resLrc = curl_easy_perform(curlLrc); long lrc_code = 0; curl_easy_getinfo(curlLrc, CURLINFO_RESPONSE_CODE, &lrc_code);
                            curl_easy_cleanup(curlLrc);
                            if (resLrc == CURLE_ABORTED_BY_CALLBACK || requestId != g_current_request_id.load()) return;

                            if (resLrc == CURLE_OK && lrc_code == 200) {
                                auto lrcJs = json::parse(lyric_response);
                                if (lrcJs.contains("lrc") && lrcJs["lrc"].contains("lyric") && !lrcJs["lrc"]["lyric"].is_null()) {
                                    std::string lrcText = lrcJs["lrc"]["lyric"].get<std::string>();
                                    if (!lrcText.empty()) {
                                        std::wstring wLrcText = Utf8ToWide(lrcText); std::wstring wTargetArtist = Utf8ToWide(targetArtistLower);
                                        std::transform(wLrcText.begin(), wLrcText.end(), wLrcText.begin(), ::towlower);
                                        std::transform(wTargetArtist.begin(), wTargetArtist.end(), wTargetArtist.begin(), ::towlower);

                                        if (wLrcText.find(L"纯音乐") != std::wstring::npos || wLrcText.find(L"请欣赏") != std::wstring::npos || wLrcText.find(L"instrumental") != std::wstring::npos) continue;

                                        std::wistringstream wiss(wLrcText); std::wstring wLine; size_t actual_lyrics_lines = 0; bool artist_found_in_credits = false;
                                        while (std::getline(wiss, wLine)) {
                                            size_t endBracket = wLine.find(L']'); std::wstring content = (endBracket != std::wstring::npos) ? wLine.substr(endBracket + 1) : wLine;
                                            while (!content.empty() && (content.front() == L' ' || content.front() == L'\t' || content.front() == L'\r' || content.front() == L'\n')) content.erase(content.begin());
                                            while (!content.empty() && (content.back() == L' ' || content.back() == L'\t' || content.back() == L'\r' || content.back() == L'\n')) content.pop_back();
                                            if (content.empty()) continue;

                                            bool is_credit_line = false;
                                            std::vector<std::wstring> credit_keywords = { L"作词", L"作詞", L"作曲", L"编曲", L"編曲", L"填词", L"谱曲", L"演唱", L"歌手", L"vocal", L"lyric", L"composer", L"arranger" };
                                            for (const auto& kw : credit_keywords) { if (content.find(kw) != std::wstring::npos) { is_credit_line = true; break; } }
                                            if (is_credit_line) { if (!wTargetArtist.empty() && content.find(wTargetArtist) != std::wstring::npos) artist_found_in_credits = true; }
                                            else actual_lyrics_lines++;
                                        }

                                        if (actual_lyrics_lines <= 3) continue;
                                        bool artistMatches = false;
                                        if (targetArtistLower.empty() || targetArtistLower == "unknown") artistMatches = true;
                                        else if (artist_found_in_credits) artistMatches = true;

                                        if (artistMatches) {
                                            LyricsData localData; ParseLrc(lrcText, localData, trackName);
                                            finalLrcText = lrcText; finalLrcData = localData; foundExactMatch = true; break;
                                        }
                                    }
                                }
                            }
                        }
                    }

                    if (foundExactMatch && !finalLrcText.empty() && finalLrcData.has_lyrics) {
                        fetchedRawLrc = std::move(finalLrcText);
                        finalLyricsData = std::move(finalLrcData);
                        lyricsFound = true;
                    }
                }
                catch (...) {}
            }
            else if (res == CURLE_ABORTED_BY_CALLBACK) {
                return;
            }
            else {

                hasNetworkError = true;
            }
        }
    }

    if (lyricsFound && finalLyricsData.has_lyrics) {
        std::wstring safeArtist = SanitizeFileName(Utf8ToWide(allArtists));
        std::wstring safeTrack = SanitizeFileName(Utf8ToWide(trackName));
        std::wstring filePath = g_lyrics_dir + L"\\" + safeArtist + L" - " + safeTrack + L".lrc";
        std::wstring noApiFilePath = g_lyrics_dir + L"\\NoAPI_" + safeArtist + L" - " + safeTrack + L".lrc";
        if (GetFileAttributesW(noApiFilePath.c_str()) != INVALID_FILE_ATTRIBUTES) filePath = noApiFilePath;

        bool shouldUpdate = true;
        {
            std::lock_guard<std::mutex> lock(g_lyrics_mtx);
            if (requestId != g_current_request_id.load()) return;
            if (hasExistingCache && AreLyricsIdentical(g_current_lyrics, finalLyricsData)) {
                shouldUpdate = false;
            }
            else {
                g_current_lyrics = finalLyricsData;
            }
            if (!silentBackground) {
                g_is_fetching_lyrics = false;
            }
        }

        if (shouldUpdate && !fetchedRawLrc.empty()) {
            std::ofstream ofs(filePath, std::ios::binary | std::ios::trunc);
            if (ofs.is_open()) {
                std::string lrcText = apiTag + fetchedRawLrc;
                ofs.write(lrcText.c_str(), lrcText.size());
                ofs.close();
            }
        }

        bool removedUnknown = RemoveFromUnknownsFile(trackName, allArtists);
        if (shouldUpdate || removedUnknown) {
            LyricsManager::Refresh();
        }
        return;
    }

    if (hasExistingCache) {
        if (!silentBackground) {
            std::lock_guard<std::mutex> lock(g_lyrics_mtx);
            if (requestId == g_current_request_id.load()) {
                g_is_fetching_lyrics = false;
            }
        }
        return;
    }

    bool addedUnknown = false;
    if (!hasNetworkError && requestId == g_current_request_id.load()) {
        addedUnknown = AddToUnknownsFileIfMissing(trackName, allArtists, isSpotifyApi);
    }

    {
        std::lock_guard<std::mutex> lock(g_lyrics_mtx);
        if (requestId == g_current_request_id.load()) {
            if (!silentBackground) {
                g_current_lyrics.has_lyrics = false;
                g_current_lyrics.lines.clear();
                g_is_fetching_lyrics = false;
            }
        }
    }
    if (!silentBackground || addedUnknown) {
        LyricsManager::Refresh();
    }
    }
    catch (...) {
        try {
            if (!silentBackground) {
                std::lock_guard<std::mutex> lock(g_lyrics_mtx);
                if (requestId == g_current_request_id.load()) {
                    g_is_fetching_lyrics = false;
                }
            }
        }
        catch (...) {}
    }
}

static void DispatchPendingLyricsFetch() {
    std::string tName, aName;
    std::vector<std::string> aList;
    int reqId = 0;
    bool isApi = false;
    bool silent = false;
    bool hasCache = false;
    {
        std::scoped_lock lock(g_spotify_overlay_state.mtx, g_lyrics_mtx);
        if (!g_needs_lyrics_fetch) return;
        g_needs_lyrics_fetch = false;
        silent = g_lyrics_fetch_silent;
        hasCache = g_lyrics_fetch_has_cache;
        tName = g_spotify_overlay_state.current_track.track_name;
        aName = g_spotify_overlay_state.current_track.artist_name;
        aList = g_spotify_overlay_state.current_track.artist_list;
        reqId = g_current_request_id.load();
        isApi = g_spotify_overlay_state.current_track.is_spotify_api;
    }

    if (!IsValidLyricsTrackName(tName)) return;

    {
        std::lock_guard<std::mutex> dlock(g_lyrics_dispatch_mtx);
        std::string key = tName + "\n" + aName;
        if (reqId == g_last_dispatched_lyrics_req_id && key == g_last_dispatched_lyrics_key) {
            return;
        }
        g_last_dispatched_lyrics_req_id = reqId;
        g_last_dispatched_lyrics_key = key;
    }

    std::thread([tName, aName, aList, reqId, isApi, silent, hasCache]() {
        FetchLyrics(tName, aName, aList, reqId, isApi, silent, hasCache);
    }).detach();
}

std::string getCurrentTimestamp() {
    auto now = std::chrono::system_clock::now(); auto in_time_t = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss; ss << std::put_time(std::localtime(&in_time_t), "%Y-%m-%d %H:%M:%S"); return ss.str();
}

void SaveRefreshToken(const std::string& token) { std::ofstream ofs(g_token_file); if (ofs) ofs << token; }
void LoadRefreshToken() { std::ifstream ifs(g_token_file); if (ifs) std::getline(ifs, g_refresh_token); }

bool AuthFlow() {
    g_debug_status = L"AuthFlow started...";
    WSADATA wsaData; WSAStartup(MAKEWORD(2, 2), &wsaData);
    SOCKET listenSocket = INVALID_SOCKET;

    int candidatePorts[] = { 8888, 9999, 54321 };
    int boundPort = 8888;

    for (int port : candidatePorts) {
        SOCKET tempSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (tempSocket == INVALID_SOCKET) continue;

        char optval = 1;
        setsockopt(tempSocket, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof(optval));

        sockaddr_in serverAddr = { 0 };
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_addr.s_addr = inet_addr("127.0.0.1");
        serverAddr.sin_port = htons(port);

        if (bind(tempSocket, (SOCKADDR*)&serverAddr, sizeof(serverAddr)) == 0) {
            if (listen(tempSocket, 1) == 0) {
                listenSocket = tempSocket;
                boundPort = port;
                break;
            }
        }
        closesocket(tempSocket);
    }

    if (listenSocket == INVALID_SOCKET) {
        g_debug_status = L"[ERR] All ports are busy";
        WSACleanup();
        return false;
    }

    std::string host_accounts = "accounts.spotify.com";

    std::string redirect_uri = "http://127.0.0.1:" + std::to_string(boundPort) + "/callback";

    std::string authUrl = "https://" + host_accounts + "/authorize?client_id=" + CLIENT_ID +
        "&response_type=code&redirect_uri=" + UrlEncode(redirect_uri) +
        "&scope=user-read-currently-playing%20user-read-playback-state%20user-read-recently-played";
    ShellExecuteA(NULL, "open", authUrl.c_str(), NULL, NULL, SW_SHOWNORMAL);

    std::string code = "";
    for (int attempt = 0; attempt < 5; ++attempt) {
        SOCKET clientSocket = accept(listenSocket, NULL, NULL);
        if (clientSocket == INVALID_SOCKET) break;

        char buffer[4096] = { 0 };
        int received = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
        if (received > 0) {
            std::string request(buffer, received);
            size_t codePos = request.find("code=");
            if (codePos != std::string::npos) {
                size_t endPos = request.find(' ', codePos);
                size_t ampPos = request.find('&', codePos);
                endPos = (std::min)(endPos, ampPos);
                if (endPos != std::string::npos) {
                    code = request.substr(codePos + 5, endPos - (codePos + 5));
                }
            }
            if (!code.empty() || request.find("error=") != std::string::npos) {
                std::string response = "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\n\r\n<html><body style='font-family:sans-serif; text-align:center; margin-top:50px;'><h2>Spotify Authentication Completed!</h2><p>You can close this window now.</p></body></html>";
                send(clientSocket, response.c_str(), (int)response.length(), 0);
                closesocket(clientSocket);
                break;
            }
        }
        closesocket(clientSocket);
    }
    closesocket(listenSocket); WSACleanup();

    if (code.empty()) {
        g_debug_status = L"[ERR] Auth code empty";
        g_error_message = "Auth canceled or failed. Check Redirect URI.";
        g_app_state = STATE_INPUT_ID;
        return false;
    }

    CURL* curl = curl_easy_init(); std::string response_string;
    if (curl) {
        std::string token_url = "https://" + host_accounts + "/api/token";
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 6L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 4L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
        curl_easy_setopt(curl, CURLOPT_URL, token_url.c_str());
        struct curl_slist* headers = nullptr;
        std::string auth_header = "Authorization: Basic " + Base64Encode(CLIENT_ID + ":" + CLIENT_SECRET);
        headers = curl_slist_append(headers, auth_header.c_str());
        headers = curl_slist_append(headers, "Content-Type: application/x-www-form-urlencoded");
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        std::string post_data = "grant_type=authorization_code&code=" + code + "&redirect_uri=" + UrlEncode(redirect_uri);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, post_data.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback); curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_string);
        CURLcode res = curl_easy_perform(curl);
        curl_slist_free_all(headers); curl_easy_cleanup(curl);

        if (res == CURLE_OK) {
            try {
                auto js = json::parse(response_string);
                if (js.contains("refresh_token")) {
                    g_refresh_token = js["refresh_token"].get<std::string>();
                    SaveRefreshToken(g_refresh_token); g_debug_status = L"Auth success, token saved."; g_error_message = ""; return true;
                }
                if (js.contains("error")) {
                    SaveRefreshToken("");
                    g_error_message = "Auth Error: " + js["error"].get<std::string>();
                    g_app_state = STATE_INPUT_ID; CLIENT_ID = ""; CLIENT_SECRET = ""; SaveConfig(); return false;
                }
            }
            catch (...) {}
        }
    }
    g_debug_status = L"[ERR] Auth token exchange failed";
    g_error_message = "Token exchange failed. Check ID/Secret.";
    g_app_state = STATE_INPUT_ID;
    return false;
}

std::string getAccessToken() {
    if (g_refresh_token.empty()) return "";
    CURL* curl = curl_easy_init(); std::string response_string;
    if (curl) {
        std::string host_accounts = "accounts.spotify.com";
        std::string token_url = "https://" + host_accounts + "/api/token";
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 6L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 4L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
        curl_easy_setopt(curl, CURLOPT_URL, token_url.c_str());
        struct curl_slist* headers = nullptr;
        std::string auth_header = "Authorization: Basic " + Base64Encode(CLIENT_ID + ":" + CLIENT_SECRET);
        headers = curl_slist_append(headers, auth_header.c_str());
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        std::string post_data = "grant_type=refresh_token&refresh_token=" + g_refresh_token;
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, post_data.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback); curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_string);
        CURLcode res = curl_easy_perform(curl);
        curl_slist_free_all(headers); curl_easy_cleanup(curl);

        if (res == CURLE_OK) {
            try {
                auto js = json::parse(response_string);
                if (js.contains("error") && js["error"] == "invalid_client") {
                    g_error_message = "Invalid Client ID or Secret!";
                    g_app_state = STATE_INPUT_ID; CLIENT_ID = ""; CLIENT_SECRET = ""; SaveConfig(); return "";
                }
                if (js.contains("refresh_token")) { g_refresh_token = js["refresh_token"].get<std::string>(); SaveRefreshToken(g_refresh_token); }
                if (js.contains("access_token")) return js["access_token"].get<std::string>();
            }
            catch (...) {}
        }
    }
    return "";
}

static bool IsSpotifyPremiumRequiredError(long responseCode, const std::string& responseBody) {
    if (responseCode != 403) return false;
    try {
        auto errJs = json::parse(responseBody);
        if (errJs.contains("error") && errJs["error"].is_object()) {
            const auto& errObj = errJs["error"];
            if (errObj.contains("reason") && errObj["reason"].is_string()) {
                std::string reason = errObj["reason"].get<std::string>();
                std::transform(reason.begin(), reason.end(), reason.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (reason.find("premium") != std::string::npos) return true;
            }
            if (errObj.contains("message") && errObj["message"].is_string()) {
                std::string msg = errObj["message"].get<std::string>();
                std::transform(msg.begin(), msg.end(), msg.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (msg.find("premium") != std::string::npos) return true;
            }
        }
    }
    catch (...) {}

    std::string lowerBody = responseBody;
    std::transform(lowerBody.begin(), lowerBody.end(), lowerBody.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return lowerBody.find("premium") != std::string::npos;
}

static void HandleSpotifyPremiumRequired() {
    if (g_api_mode != 0) {
        g_api_mode = 0;
        SaveConfig();
    }
    g_debug_status = L"OK";
    HWND hMain = g_main_hwnd.load();
    if (hMain) {
        PostMessageW(hMain, WM_APP_PREMIUM_REQUIRED, 0, 0);
    }
}

bool updateSpotifyImageOnly(const std::string& access_token) {
    if (access_token.empty()) return false;
    CURL* curl = curl_easy_init(); std::string response_string; bool success = false;
    if (curl) {
        std::string play_url = "https://api.spotify.com/v1/me/player/currently-playing";
        struct curl_slist* headers = nullptr;
        headers = curl_slist_append(headers, ("Authorization: Bearer " + access_token).c_str());
        curl_easy_setopt(curl, CURLOPT_URL, play_url.c_str());
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 6L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 4L);
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_string);

        CURLcode res = curl_easy_perform(curl);
        long response_code = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);

        if (res == CURLE_OK && IsSpotifyPremiumRequiredError(response_code, response_string)) {
            HandleSpotifyPremiumRequired();
            curl_slist_free_all(headers); curl_easy_cleanup(curl);
            return false;
        }

        if (res == CURLE_OK && response_code == 200) {
            try {
                auto js = json::parse(response_string);
                if (js.contains("item") && !js["item"].is_null()) {
                    auto item_obj = js["item"];
                    std::string image_url = "";
                    if (item_obj.contains("album") && item_obj["album"].is_object() && item_obj["album"].contains("images") && item_obj["album"]["images"].is_array() && !item_obj["album"]["images"].empty()) {
                        if (item_obj["album"]["images"][0].contains("url") && item_obj["album"]["images"][0]["url"].is_string()) {
                            image_url = item_obj["album"]["images"][0]["url"].get<std::string>();
                        }
                    }
                    if (!image_url.empty()) {
                        std::vector<char> downloaded_bytes = DownloadImageBytes(image_url);
                        {
                            std::lock_guard<std::mutex> img_lock(g_image_mtx);
                            g_image_bytes = std::move(downloaded_bytes);
                            g_image_updated = true;
                        }
                        success = true;
                    }
                }
            }
            catch (...) {}
        }
        curl_slist_free_all(headers); curl_easy_cleanup(curl);
    }
    return success;
}

void SaveLastState(const std::string& track_name, const std::string& artist_name, int progress_ms, int duration_ms, bool is_playing) {
    static std::string s_lastSavedTrack;
    static std::string s_lastSavedArtist;
    static bool s_lastSavedPlaying = false;
    static auto s_lastSaveTime = std::chrono::steady_clock::now() - std::chrono::seconds(10);
    auto now = std::chrono::steady_clock::now();
    bool stateChanged = (track_name != s_lastSavedTrack) || (artist_name != s_lastSavedArtist) || (is_playing != s_lastSavedPlaying);
    if (!stateChanged && std::chrono::duration_cast<std::chrono::milliseconds>(now - s_lastSaveTime).count() < 2000) {
        return;
    }
    s_lastSavedTrack = track_name;
    s_lastSavedArtist = artist_name;
    s_lastSavedPlaying = is_playing;
    s_lastSaveTime = now;
    try {
        json j;
        j["track_name"] = track_name;
        j["artist_name"] = artist_name;
        j["progress_ms"] = progress_ms;
        j["duration_ms"] = duration_ms;
        j["is_playing"] = is_playing;

        std::ofstream ofs(g_last_state_file);
        if (ofs.is_open()) {
            ofs << j.dump();
        }
    }
    catch (...) {}
}

bool LoadLastState(std::string& current_track_id) {
    std::string loaded_track_name = "";
    {
        std::lock_guard<std::mutex> lock(g_spotify_overlay_state.mtx);
        if (!g_spotify_overlay_state.current_track.track_name.empty()) {
            return false;
        }

        std::ifstream ifs(g_last_state_file);
        if (ifs.is_open()) {
            try {
                json j; ifs >> j;
                g_spotify_overlay_state.progress_ms = j.value("progress_ms", 0);
                g_spotify_overlay_state.duration_ms = j.value("duration_ms", 100000);
                g_spotify_overlay_state.is_playing = false;
                g_spotify_overlay_state.last_update = std::chrono::steady_clock::now();

                std::string t_name = j.value("track_name", "");
                std::string a_name = j.value("artist_name", "");
                if (!t_name.empty()) {
                    SpotifyTrackInfo cached_track;
                    cached_track.track_name = t_name;
                    cached_track.artist_name = a_name;
                    cached_track.artist_list = { a_name };
                    cached_track.timestamp = getCurrentTimestamp();
                    cached_track.is_spotify_api = false;
                    g_spotify_overlay_state.current_track = cached_track;

                    g_spotify_overlay_state.track_changed = true;
                    current_track_id = t_name + "_" + a_name;
                    loaded_track_name = t_name;
                }
            }
            catch (...) {}
        }
    }

    if (!loaded_track_name.empty()) {
        std::ifstream img_ifs(g_album_art_file, std::ios::binary | std::ios::ate);
        if (img_ifs.is_open()) {
            std::streamsize size = img_ifs.tellg();
            if (size > 0) {
                img_ifs.seekg(0, std::ios::beg);
                std::vector<char> buffer(static_cast<size_t>(size));
                if (img_ifs.read(buffer.data(), size)) {
                    ProcessAlbumArtAsync(std::move(buffer), loaded_track_name, false, false, false, -1);
                }
            }
        }
        return true;
    }
    return false;
}

static std::chrono::steady_clock::time_point g_gsmtc_play_edge_time{};
static bool g_gsmtc_play_edge_valid = false;
static bool g_gsmtc_play_edge_playing = false;

static bool IsSpotifySessionAppId(std::wstring_view appId) {
    std::wstring lower;
    lower.reserve(appId.size());
    for (wchar_t ch : appId) lower.push_back(static_cast<wchar_t>(towlower(ch)));
    return (lower.find(L"spotify") != std::wstring::npos) && (lower.find(L"overlay") == std::wstring::npos);
}

static HANDLE g_api_wake_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
static HANDLE g_gsmtc_wake_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
static std::atomic<bool> g_gsmtc_force_refresh{ false };
static std::mutex g_gsmtc_latest_mtx;
static std::string g_gsmtc_latest_track_name;

static void PollLocalSpotifyPlaybackEdge(bool resetState = false) {
    static int s_lastLocalState = -1;
    static std::wstring s_lastLocalTitle;
    if (resetState) {
        s_lastLocalState = -1;
        s_lastLocalTitle.clear();
        return;
    }

    static auto s_lastErr = std::chrono::steady_clock::now() - std::chrono::seconds(10);
    if (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - s_lastErr).count() < 3000) {
        return;
    }
    static winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionManager s_edgeMgr = nullptr;
    static winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSession s_edgeHookedSession = nullptr;
    static winrt::event_token s_edgeMediaToken{};
    static winrt::event_token s_edgePlayToken{};
    static bool s_edgeTokensAttached = false;

    auto DetachEdgeHooks = [&]() {
        if (s_edgeTokensAttached && s_edgeHookedSession) {
            try { s_edgeHookedSession.MediaPropertiesChanged(s_edgeMediaToken); } catch (...) {}
            try { s_edgeHookedSession.PlaybackInfoChanged(s_edgePlayToken); } catch (...) {}
        }
        s_edgeTokensAttached = false;
        s_edgeHookedSession = nullptr;
    };

    try {
        if (!s_edgeMgr) {
            auto op = winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionManager::RequestAsync();
            if (op) s_edgeMgr = op.get();
        }
        if (!s_edgeMgr) return;

        auto sessions = s_edgeMgr.GetSessions();
        if (!sessions) return;

        int curState = -1;
        winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSession foundSession = nullptr;
        for (auto session : sessions) {
            try {
                winrt::hstring appId = session.SourceAppUserModelId();
                if (IsSpotifySessionAppId(std::wstring_view(appId))) {
                    foundSession = session;
                    auto playbackInfo = session.GetPlaybackInfo();
                    auto status = playbackInfo.PlaybackStatus();
                    curState = (status == winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing) ? 1 : 0;
                    break;
                }
            }
            catch (...) { continue; }
        }

        if (foundSession) {
            if (foundSession != s_edgeHookedSession) {
                DetachEdgeHooks();
                try {
                    s_edgeMediaToken = foundSession.MediaPropertiesChanged([](auto const&, auto const&) {
                        if (g_gsmtc_wake_event) SetEvent(g_gsmtc_wake_event);
                        if (g_api_wake_event) SetEvent(g_api_wake_event);
                    });
                    s_edgePlayToken = foundSession.PlaybackInfoChanged([](auto const&, auto const&) {
                        if (g_gsmtc_wake_event) SetEvent(g_gsmtc_wake_event);
                        if (g_api_wake_event) SetEvent(g_api_wake_event);
                    });
                    s_edgeHookedSession = foundSession;
                    s_edgeTokensAttached = true;
                }
                catch (...) {
                    DetachEdgeHooks();
                }
            }

            try {
                auto props = foundSession.TryGetMediaPropertiesAsync().get();
                if (props) {
                    std::wstring curTitle(props.Title().c_str());
                    if (!curTitle.empty() && !s_lastLocalTitle.empty() && curTitle != s_lastLocalTitle) {
                        if (g_api_wake_event) SetEvent(g_api_wake_event);
                    }
                    if (!curTitle.empty()) s_lastLocalTitle = curTitle;
                }
            }
            catch (...) {}
        }
        else if (s_edgeTokensAttached) {
            DetachEdgeHooks();
        }

        if (curState != -1) {
            if (s_lastLocalState != -1 && curState != s_lastLocalState) {
                {
                    std::lock_guard<std::mutex> lock(g_spotify_overlay_state.mtx);
                    auto nowTp = std::chrono::steady_clock::now();
                    g_spotify_overlay_state.is_playing = (curState == 1);
                    g_spotify_overlay_state.last_update = nowTp;
                    g_gsmtc_play_edge_time = nowTp;
                    g_gsmtc_play_edge_valid = true;
                    g_gsmtc_play_edge_playing = (curState == 1);
                }
                if (g_api_wake_event) SetEvent(g_api_wake_event);
            }
            s_lastLocalState = curState;
        }
        else {
            if (s_lastLocalState == 1) {
                std::lock_guard<std::mutex> lock(g_spotify_overlay_state.mtx);
                auto nowTp = std::chrono::steady_clock::now();
                g_spotify_overlay_state.is_playing = false;
                g_spotify_overlay_state.last_update = nowTp;
                g_gsmtc_play_edge_time = nowTp;
                g_gsmtc_play_edge_valid = true;
                g_gsmtc_play_edge_playing = false;
            }
            s_lastLocalState = -1;
        }
    }
    catch (...) {
        s_lastErr = std::chrono::steady_clock::now();
        DetachEdgeHooks();
        s_edgeMgr = nullptr;
    }
}

bool updateGSMTCData(std::string& current_track_id, bool forceRefresh = false) {
    static auto last_error_time = std::chrono::steady_clock::now() - std::chrono::seconds(10);
    static auto last_found_time = std::chrono::steady_clock::now();
    static int s_prevGsmtcPlaying = -1;
    static auto s_thumbRetryUntil = std::chrono::steady_clock::now();
    static auto s_thumbRetryStart = std::chrono::steady_clock::now();
    static bool s_thumbRetryActive = false;
    static bool s_thumbMidNotified = false;
    static auto s_lastPeriodicThumbCheck = std::chrono::steady_clock::now();
    static std::vector<char> s_last_gsmtc_bytes;

    if (forceRefresh) {
        s_last_gsmtc_bytes.clear();
        auto nowTp = std::chrono::steady_clock::now();
        s_thumbRetryStart = nowTp;
        s_thumbRetryUntil = nowTp + std::chrono::milliseconds(4000);
        s_thumbRetryActive = true;
        s_thumbMidNotified = false;
        s_lastPeriodicThumbCheck = nowTp - std::chrono::seconds(2);
    }

    bool in_cooldown = (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - last_error_time).count() < 2000);

    static winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionManager s_manager = nullptr;
    static winrt::event_token s_sessionsChangedToken{};
    static bool s_mgrHooked = false;
    static winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSession s_hookedSession = nullptr;
    static winrt::event_token s_mediaPropsToken{};
    static winrt::event_token s_playbackInfoToken{};
    static bool s_sessionHooked = false;

    auto DetachSessionHooks = [&]() {
        if (s_sessionHooked && s_hookedSession) {
            try { s_hookedSession.MediaPropertiesChanged(s_mediaPropsToken); } catch (...) {}
            try { s_hookedSession.PlaybackInfoChanged(s_playbackInfoToken); } catch (...) {}
        }
        s_sessionHooked = false;
        s_hookedSession = nullptr;
    };
    auto DetachManagerHooks = [&]() {
        DetachSessionHooks();
        if (s_mgrHooked && s_manager) {
            try { s_manager.SessionsChanged(s_sessionsChangedToken); } catch (...) {}
        }
        s_mgrHooked = false;
        s_manager = nullptr;
    };

    if (!in_cooldown) {
        try {
            if (!s_manager) {
                auto managerOp = winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionManager::RequestAsync();
                if (managerOp) {
                    s_manager = managerOp.get();
                    if (s_manager && !s_mgrHooked) {
                        try {
                            s_sessionsChangedToken = s_manager.SessionsChanged([](auto const&, auto const&) {
                                if (g_gsmtc_wake_event) SetEvent(g_gsmtc_wake_event);
                            });
                            s_mgrHooked = true;
                        }
                        catch (...) {}
                    }
                }
            }

            if (s_manager) {
                auto WideToUtf8 = [](const std::wstring& wstr) -> std::string {
                    if (wstr.empty()) return "";
                    int size_needed = WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), NULL, 0, NULL, NULL);
                    std::string strTo(size_needed, 0);
                    WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), &strTo[0], size_needed, NULL, NULL);
                    return strTo;
                    };

                winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSession bestSession{ nullptr };
                winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionMediaProperties bestProps{ nullptr };
                int bestScore = 0;

                auto considerSession = [&](const winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSession& session) {
                    if (!session) return;
                    try {
                        winrt::hstring appId = session.SourceAppUserModelId();
                        if (!IsSpotifySessionAppId(std::wstring_view(appId))) return;

                        auto mediaProps = session.TryGetMediaPropertiesAsync().get();
                        auto playbackInfo = session.GetPlaybackInfo();
                        bool playing = playbackInfo &&
                            (playbackInfo.PlaybackStatus() == winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing);
                        bool hasTitle = mediaProps && !mediaProps.Title().empty();
                        int score = (playing && hasTitle) ? 3 : (hasTitle ? 2 : 1);
                        if (score > bestScore) {
                            bestScore = score;
                            bestSession = session;
                            bestProps = mediaProps;
                        }
                    }
                    catch (...) {}
                };

                auto sessions = s_manager.GetSessions();
                if (sessions) {
                    for (auto session : sessions) {
                        considerSession(session);
                    }
                }
                if (!bestSession) {
                    try {
                        auto curSess = s_manager.GetCurrentSession();
                        considerSession(curSess);
                    }
                    catch (...) {}
                }

                if (bestSession) {

                    if (bestSession != s_hookedSession) {
                        DetachSessionHooks();
                        try {
                            s_mediaPropsToken = bestSession.MediaPropertiesChanged([](auto const&, auto const&) {
                                if (g_gsmtc_wake_event) SetEvent(g_gsmtc_wake_event);
                            });
                            s_playbackInfoToken = bestSession.PlaybackInfoChanged([](auto const&, auto const&) {
                                if (g_gsmtc_wake_event) SetEvent(g_gsmtc_wake_event);
                            });
                            s_hookedSession = bestSession;
                            s_sessionHooked = true;
                        }
                        catch (...) {
                            DetachSessionHooks();
                        }
                    }

                    last_found_time = std::chrono::steady_clock::now();
                    auto timeline = bestSession.GetTimelineProperties();
                    auto playbackInfo = bestSession.GetPlaybackInfo();
                    auto status = playbackInfo.PlaybackStatus();
                    bool is_playing = (status == winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing);
                    int curPlayInt = is_playing ? 1 : 0;
                    bool playEdge = (s_prevGsmtcPlaying != -1 && curPlayInt != s_prevGsmtcPlaying);
                    s_prevGsmtcPlaying = curPlayInt;

                    std::string track_name = bestProps ? WideToUtf8(bestProps.Title().c_str()) : "";
                    std::string artist_name = bestProps ? WideToUtf8(bestProps.Artist().c_str()) : "";
                    std::string generated_id = track_name + "_" + artist_name;

                    if (track_name.empty()) {
                        std::lock_guard<std::mutex> lock(g_spotify_overlay_state.mtx);
                        g_spotify_overlay_state.is_playing = is_playing;
                        if (playEdge) {
                            g_gsmtc_play_edge_time = std::chrono::steady_clock::now();
                            g_gsmtc_play_edge_valid = true;
                            g_gsmtc_play_edge_playing = is_playing;
                            if (g_api_wake_event) SetEvent(g_api_wake_event);
                        }
                        g_debug_status = L"OK";
                        return true;
                    }

                    {
                        std::lock_guard<std::mutex> lk(g_gsmtc_latest_mtx);
                        g_gsmtc_latest_track_name = track_name;
                    }

                    auto basePos = timeline.Position();
                    auto lastUpdated = timeline.LastUpdatedTime();
                    auto now = winrt::clock::now();
                    auto actualPos = basePos;
                    if (is_playing && now > lastUpdated) actualPos = basePos + (now - lastUpdated);
                    if (timeline.EndTime().count() > 0 && actualPos > timeline.EndTime()) actualPos = timeline.EndTime();

                    auto currentSec = std::chrono::duration_cast<std::chrono::milliseconds>(actualPos).count();
                    auto endSec = std::chrono::duration_cast<std::chrono::milliseconds>(timeline.EndTime()).count();

                    bool curTrackIsSpotifyApi = false;
                    bool curTrackLocalNoUrl = false;
                    bool trackChangedWakeApi = false;
                    {
                        std::lock_guard<std::mutex> lock(g_spotify_overlay_state.mtx);
                        auto nowTp = std::chrono::steady_clock::now();
                        g_spotify_overlay_state.progress_ms = (int)currentSec;
                        g_spotify_overlay_state.duration_ms = endSec > 0 ? (int)endSec : 100000;
                        g_spotify_overlay_state.is_playing = is_playing;
                        g_spotify_overlay_state.last_update = nowTp;
                        if (playEdge) {
                            g_gsmtc_play_edge_time = nowTp;
                            g_gsmtc_play_edge_valid = true;
                            g_gsmtc_play_edge_playing = is_playing;
                            trackChangedWakeApi = true;
                        }

                        SaveLastState(track_name, artist_name, (int)currentSec, g_spotify_overlay_state.duration_ms, is_playing);

                        if (generated_id != current_track_id) {
                            bool is_really_changed = true;

                            if (g_spotify_overlay_state.current_track.is_spotify_api) {
                                if (g_spotify_overlay_state.current_track.track_name == track_name) {
                                    if (g_spotify_overlay_state.current_track.artist_name.find(artist_name) != std::string::npos) {
                                        is_really_changed = false;
                                    }
                                }
                            }
                            else {
                                if (g_spotify_overlay_state.current_track.track_name == track_name &&
                                    g_spotify_overlay_state.current_track.artist_name == artist_name) {
                                    is_really_changed = false;
                                }
                            }

                            current_track_id = generated_id;
                            if (is_really_changed) {
                                g_current_request_id++;

                                SpotifyTrackInfo new_track;
                                new_track.track_name = track_name;
                                new_track.artist_name = artist_name;
                                new_track.artist_list = { artist_name };
                                new_track.timestamp = getCurrentTimestamp();
                                new_track.is_spotify_api = false;

                                g_spotify_overlay_state.current_track = new_track;
                                g_spotify_overlay_state.track_changed = true;
                                s_thumbRetryStart = nowTp;
                                s_thumbRetryUntil = nowTp + std::chrono::milliseconds(4000);
                                s_thumbRetryActive = true;
                                s_thumbMidNotified = false;
                                s_lastPeriodicThumbCheck = nowTp;
                                trackChangedWakeApi = true;
                            }
                        }
                        curTrackIsSpotifyApi = g_spotify_overlay_state.current_track.is_spotify_api;
                        curTrackLocalNoUrl = g_spotify_overlay_state.current_track.is_local && g_spotify_overlay_state.current_track.image_url.empty();
                    }

                    if (trackChangedWakeApi && g_api_wake_event) {
                        SetEvent(g_api_wake_event);
                    }

                    bool is_img_empty = false;
                    bool art_mismatch_track = false;
                    {
                        std::lock_guard<std::mutex> art_lock(g_art_mtx);
                        is_img_empty = (g_latest_raw_bitmap == nullptr);
                        art_mismatch_track = (g_latest_art_track_key != track_name);
                    }
                    bool allow_gsmtc_img = (g_api_mode == 0) || g_refresh_token.empty() || curTrackLocalNoUrl || is_img_empty || !curTrackIsSpotifyApi;
                    bool isLocalHintGsmtc = curTrackLocalNoUrl || artist_name.empty() || (artist_name == "Unknown Artist");
                    auto nowThumb = std::chrono::steady_clock::now();
                    bool periodicCheck = (std::chrono::duration_cast<std::chrono::milliseconds>(nowThumb - s_lastPeriodicThumbCheck).count() >= 1000);
                    if (periodicCheck) s_lastPeriodicThumbCheck = nowThumb;

                    if (allow_gsmtc_img && (is_img_empty || art_mismatch_track)) {
                        int gsmtcReqId = g_current_request_id.load();
                        bool retryExpired = s_thumbRetryActive && (nowThumb >= s_thumbRetryUntil);
                        auto thumbnail = bestProps ? bestProps.Thumbnail() : nullptr;
                        if (thumbnail) {
                            try {
                                auto streamRef = thumbnail.OpenReadAsync().get();
                                auto size = streamRef.Size();
                                if (size > 0) {
                                    auto buffer = winrt::Windows::Storage::Streams::Buffer(static_cast<uint32_t>(size));
                                    auto readOp = streamRef.ReadAsync(buffer, static_cast<uint32_t>(size), winrt::Windows::Storage::Streams::InputStreamOptions::None).get();
                                    auto reader = winrt::Windows::Storage::Streams::DataReader::FromBuffer(readOp);
                                    std::vector<char> imgData(reader.UnconsumedBufferLength());
                                    reader.ReadBytes(winrt::array_view<uint8_t>(reinterpret_cast<uint8_t*>(imgData.data()), imgData.size()));

                                    if (!imgData.empty()) {
                                        if (imgData != s_last_gsmtc_bytes || is_img_empty) {
                                            s_last_gsmtc_bytes = imgData;
                                            s_thumbRetryActive = false;
                                            std::thread(ProcessAlbumArtAsync, std::move(imgData), track_name, false, true, isLocalHintGsmtc, gsmtcReqId).detach();
                                        }
                                        else if (retryExpired) {

                                            s_thumbRetryActive = false;
                                            std::thread(ProcessAlbumArtAsync, std::move(imgData), track_name, false, false, isLocalHintGsmtc, gsmtcReqId).detach();
                                        }
                                    }
                                    else if (retryExpired) {
                                        s_thumbRetryActive = false;
                                        if (art_mismatch_track || is_img_empty) NotifyNoAlbumArt(track_name, false, gsmtcReqId);
                                    }
                                }
                                else if (retryExpired) {
                                    s_thumbRetryActive = false;
                                    if (art_mismatch_track || is_img_empty) NotifyNoAlbumArt(track_name, false, gsmtcReqId);
                                }
                            }
                            catch (...) {
                                if (retryExpired) {
                                    s_thumbRetryActive = false;
                                    if (art_mismatch_track || is_img_empty) NotifyNoAlbumArt(track_name, false, gsmtcReqId);
                                }
                            }
                        }
                        else if (retryExpired) {
                            s_thumbRetryActive = false;
                            if (art_mismatch_track || is_img_empty) NotifyNoAlbumArt(track_name, false, gsmtcReqId);
                        }
                    }

                    g_debug_status = L"OK";
                    return true;
                }
                else {
                    DetachSessionHooks();

                    if (std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - last_found_time).count() >= 5) {
                        DetachManagerHooks();
                        last_found_time = std::chrono::steady_clock::now();
                    }
                }
            }
        }
        catch (...) {
            last_error_time = std::chrono::steady_clock::now();
            DetachManagerHooks();
        }
    }

    {
        std::lock_guard<std::mutex> lock(g_spotify_overlay_state.mtx);
        g_spotify_overlay_state.is_playing = false;
        if (s_prevGsmtcPlaying == 1) {
            g_gsmtc_play_edge_time = std::chrono::steady_clock::now();
            g_gsmtc_play_edge_valid = true;
            g_gsmtc_play_edge_playing = false;
        }
        s_prevGsmtcPlaying = -1;
        g_debug_status = L"OK";
    }

    LoadLastState(current_track_id);

    {
        std::lock_guard<std::mutex> lock(g_spotify_overlay_state.mtx);
        if (g_spotify_overlay_state.current_track.track_name.empty()) {
            SpotifyTrackInfo default_track;
            default_track.track_name = "Waiting for Spotify...";
            default_track.artist_name = "Play music or check API mode";
            default_track.artist_list = { "Waiting" };
            default_track.timestamp = getCurrentTimestamp();
            default_track.is_spotify_api = false;

            g_spotify_overlay_state.current_track = default_track;
            g_spotify_overlay_state.duration_ms = 100000;
            g_spotify_overlay_state.progress_ms = 0;
            g_spotify_overlay_state.is_playing = false;
            g_spotify_overlay_state.track_changed = true;
            current_track_id = "WAITING_STATE";
        }
    }

    return false;
}

bool updateSpotifyData(const std::string& access_token, std::string& current_track_id, int& out_wait_ms) {
    out_wait_ms = 0;
    if (access_token.empty()) { g_debug_status = L"OK"; return false; }

    static CURL* s_apiCurl = nullptr;
    if (!s_apiCurl) {
        s_apiCurl = curl_easy_init();
        if (s_apiCurl) {
            curl_easy_setopt(s_apiCurl, CURLOPT_NOSIGNAL, 1L);
            curl_easy_setopt(s_apiCurl, CURLOPT_TCP_KEEPALIVE, 1L);
            curl_easy_setopt(s_apiCurl, CURLOPT_TCP_KEEPIDLE, 30L);
            curl_easy_setopt(s_apiCurl, CURLOPT_TCP_KEEPINTVL, 15L);
            curl_easy_setopt(s_apiCurl, CURLOPT_ACCEPT_ENCODING, "");
            curl_easy_setopt(s_apiCurl, CURLOPT_TIMEOUT, 5L);
            curl_easy_setopt(s_apiCurl, CURLOPT_CONNECTTIMEOUT, 3L);
            curl_easy_setopt(s_apiCurl, CURLOPT_WRITEFUNCTION, WriteCallback);
            curl_easy_setopt(s_apiCurl, CURLOPT_HEADERFUNCTION, HeaderCallback);
        }
    }
    CURL* curl = s_apiCurl;
    std::string response_string; bool success = false; HeaderUserData header_data;
    if (curl) {
        std::string host_api = "api.spotify.com"; std::string play_url = "https://" + host_api + "/v1/me/player/currently-playing";
        struct curl_slist* headers = nullptr; headers = curl_slist_append(headers, ("Authorization: Bearer " + access_token).c_str());
        curl_easy_setopt(curl, CURLOPT_URL, play_url.c_str());
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_string);
        curl_easy_setopt(curl, CURLOPT_HEADERDATA, &header_data);

        long response_code = 0; CURLcode res = curl_easy_perform(curl); curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);

        auto releaseReqHeaders = [&](bool resetHandle) {
            if (s_apiCurl) {
                curl_easy_setopt(s_apiCurl, CURLOPT_HTTPHEADER, nullptr);
                curl_easy_setopt(s_apiCurl, CURLOPT_WRITEDATA, nullptr);
                curl_easy_setopt(s_apiCurl, CURLOPT_HEADERDATA, nullptr);
                if (resetHandle) {
                    curl_easy_cleanup(s_apiCurl);
                    s_apiCurl = nullptr;
                }
            }
            if (headers) {
                curl_slist_free_all(headers);
                headers = nullptr;
            }
        };

        if (res == CURLE_OK) {
            if (response_code == 429) {
                int wait_sec = (header_data.retry_after > 0) ? header_data.retry_after : 5; out_wait_ms = wait_sec * 1000 + 300;
                g_debug_status = L"Rate Limited (Waiting...)";
                releaseReqHeaders(false); return false;
            }
            if (IsSpotifyPremiumRequiredError(response_code, response_string)) {
                HandleSpotifyPremiumRequired();
                releaseReqHeaders(false); return false;
            }

            json js; bool is_recent = false;
            if (response_code == 200) {
                try { auto temp_js = json::parse(response_string); if (temp_js.contains("item") && !temp_js["item"].is_null()) js = temp_js; else response_code = 204; }
                catch (...) { response_code = 204; }
            }
            if (response_code == 204) {
                bool has_local_track = false;
                {
                    std::lock_guard<std::mutex> lock(g_spotify_overlay_state.mtx);
                    has_local_track = !g_spotify_overlay_state.current_track.track_name.empty();
                    if (g_api_mode == 1) {
                        g_spotify_overlay_state.is_playing = false;
                    }
                }

                if (!has_local_track) {
                    response_string.clear(); std::string recent_url = "https://" + host_api + "/v1/me/player/recently-played?limit=1";
                    curl_easy_setopt(curl, CURLOPT_URL, recent_url.c_str());
                    res = curl_easy_perform(curl); curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
                    if (res == CURLE_OK && IsSpotifyPremiumRequiredError(response_code, response_string)) {
                        HandleSpotifyPremiumRequired();
                        releaseReqHeaders(false); return false;
                    }
                    if (res == CURLE_OK && response_code == 200) {
                        try { auto recent_js = json::parse(response_string); if (recent_js.contains("items") && !recent_js["items"].empty()) { js = recent_js["items"][0]; is_recent = true; } }
                        catch (...) {}
                    }
                }
                else {

                    success = true;
                    g_debug_status = L"OK";
                }
            }

            if (!js.empty() && (is_recent ? (js.contains("track") && !js["track"].is_null()) : (js.contains("item") && !js["item"].is_null()))) {
                try {
                    success = true; g_debug_status = L"OK"; auto item_obj = is_recent ? js["track"] : js["item"];

                    std::string track_id = "";
                    if (item_obj.contains("id") && !item_obj["id"].is_null() && item_obj["id"].is_string()) track_id = item_obj["id"].get<std::string>();

                    std::string track_name = "Unknown Track";
                    if (item_obj.contains("name") && !item_obj["name"].is_null() && item_obj["name"].is_string()) track_name = item_obj["name"].get<std::string>();

                    bool is_local_track = (item_obj.contains("is_local") && item_obj["is_local"].is_boolean()) ? item_obj["is_local"].get<bool>() : false;
                    if (track_id.empty()) { track_id = "LOCAL_" + track_name; is_local_track = true; }

                    std::string all_artists = ""; std::vector<std::string> artist_list;
                    if (item_obj.contains("artists") && item_obj["artists"].is_array()) {
                        for (size_t i = 0; i < item_obj["artists"].size(); ++i) {
                            if (item_obj["artists"][i].contains("name") && !item_obj["artists"][i]["name"].is_null() && item_obj["artists"][i]["name"].is_string()) {
                                std::string name = item_obj["artists"][i]["name"].get<std::string>(); artist_list.push_back(name);
                                if (i > 0) all_artists += ", "; all_artists += name;
                            }
                        }
                    }
                    if (all_artists.empty()) all_artists = "Unknown Artist";

                    std::string image_url = "";
                    if (item_obj.contains("album") && item_obj["album"].is_object() && item_obj["album"].contains("images") && item_obj["album"]["images"].is_array() && !item_obj["album"]["images"].empty()) {
                        if (item_obj["album"]["images"][0].contains("url") && item_obj["album"]["images"][0]["url"].is_string()) {
                            image_url = item_obj["album"]["images"][0]["url"].get<std::string>();
                        }
                    }

                    static std::mutex s_dlUrlMtx;
                    static std::string s_last_downloaded_img_url = "";
                    static std::string s_in_flight_img_url = "";
                    bool need_image_download = false;

                    {
                        std::lock_guard<std::mutex> lock(g_spotify_overlay_state.mtx);

                        int prev_duration_ms = g_spotify_overlay_state.duration_ms;

                        if (g_api_mode == 2 && (all_artists == "Unknown Artist" || all_artists.empty())) {
                            if (!g_spotify_overlay_state.current_track.artist_name.empty() &&
                                g_spotify_overlay_state.current_track.artist_name != "Unknown Artist") {
                                all_artists = g_spotify_overlay_state.current_track.artist_name;
                                artist_list = g_spotify_overlay_state.current_track.artist_list;
                            }
                        }

                        bool override_time = (g_api_mode == 1) ||
                            g_spotify_overlay_state.current_track.track_name.empty() ||
                            (g_spotify_overlay_state.current_track.track_name != track_name);

                        if (override_time) {
                            bool api_is_playing = false;
                            if (is_recent) {
                                g_spotify_overlay_state.progress_ms = 0;
                                api_is_playing = false;
                                g_spotify_overlay_state.duration_ms = (item_obj.contains("duration_ms") && item_obj["duration_ms"].is_number()) ? item_obj["duration_ms"].get<int>() : 100000;
                            }
                            else {
                                g_spotify_overlay_state.progress_ms = (js.contains("progress_ms") && js["progress_ms"].is_number()) ? js["progress_ms"].get<int>() : 0;
                                g_spotify_overlay_state.duration_ms = (item_obj.contains("duration_ms") && item_obj["duration_ms"].is_number()) ? item_obj["duration_ms"].get<int>() : 100000;
                                api_is_playing = (js.contains("is_playing") && js["is_playing"].is_boolean()) ? js["is_playing"].get<bool>() : false;
                            }

                            auto nowTp = std::chrono::steady_clock::now();
                            bool recentLocalEdge = g_gsmtc_play_edge_valid &&
                                (std::chrono::duration_cast<std::chrono::milliseconds>(nowTp - g_gsmtc_play_edge_time).count() < 2500);
                            if (recentLocalEdge && track_id == current_track_id) {
                                g_spotify_overlay_state.is_playing = g_gsmtc_play_edge_playing;
                            }
                            else {
                                g_spotify_overlay_state.is_playing = api_is_playing;
                            }
                        }

                        g_spotify_overlay_state.last_update = std::chrono::steady_clock::now();
                        SaveLastState(track_name, all_artists, g_spotify_overlay_state.progress_ms, g_spotify_overlay_state.duration_ms, g_spotify_overlay_state.is_playing);

                        if (track_id != current_track_id) {
                            bool is_really_changed = true;
                            if (g_spotify_overlay_state.current_track.track_name == track_name &&
                                g_spotify_overlay_state.current_track.artist_name == all_artists) {
                                is_really_changed = false;
                            }
                            current_track_id = track_id;
                            need_image_download = true;
                            g_spotify_overlay_state.current_track.is_spotify_api = true;
                            g_spotify_overlay_state.current_track.image_url = image_url;
                            g_spotify_overlay_state.current_track.is_local = is_local_track;

                            if (is_really_changed) {
                                g_current_request_id++;

                                SpotifyTrackInfo new_track;
                                new_track.track_name = track_name;
                                new_track.artist_name = all_artists;
                                new_track.artist_list = artist_list;
                                new_track.image_url = image_url;
                                new_track.timestamp = getCurrentTimestamp();
                                new_track.is_spotify_api = true;
                                new_track.is_local = is_local_track;

                                bool preserve_lyrics = false;
                                {
                                    std::lock_guard<std::mutex> lrc_lock(g_lyrics_mtx);
                                    if (g_current_lyrics.has_lyrics && !g_spotify_overlay_state.current_track.track_name.empty()) {
                                        std::string old_t = g_spotify_overlay_state.current_track.track_name;
                                        auto toLower = [](std::string s) { std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); }); return s; };
                                        std::string lt1 = toLower(old_t), lt2 = toLower(track_name);
                                        bool name_match = (!lt1.empty() && !lt2.empty() && (lt1.find(lt2) != std::string::npos || lt2.find(lt1) != std::string::npos));

                                        int new_dur = g_spotify_overlay_state.duration_ms;
                                        bool dur_match = (prev_duration_ms > 0 && std::abs(prev_duration_ms - new_dur) < 4000);

                                        if (name_match && dur_match) {
                                            preserve_lyrics = true;
                                        }
                                    }
                                }

                                g_spotify_overlay_state.current_track = new_track;
                                g_spotify_overlay_state.track_changed = true;

                                std::wstring safeArtist = SanitizeFileName(Utf8ToWide(all_artists));
                                std::wstring safeTrack = SanitizeFileName(Utf8ToWide(track_name));
                                std::wstring filePath = g_lyrics_dir + L"\\" + safeArtist + L" - " + safeTrack + L".lrc";
                                std::wstring noApiFilePath = g_lyrics_dir + L"\\NoAPI_" + safeArtist + L" - " + safeTrack + L".lrc";
                                if (GetFileAttributesW(noApiFilePath.c_str()) != INVALID_FILE_ATTRIBUTES) filePath = noApiFilePath;

                                std::ifstream ifs(filePath, std::ios::binary);
                                bool isValidTrack = IsValidLyricsTrackName(track_name);
                                if (ifs.is_open()) {
                                    std::string lrcText((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
                                    ifs.close();
                                    LyricsData localData;

                                    ParseLrc(lrcText, localData, track_name);
                                    std::lock_guard<std::mutex> lrc_lock(g_lyrics_mtx);
                                    g_current_lyrics = localData;
                                    g_is_fetching_lyrics = false;

                                    g_needs_lyrics_fetch = g_show_lyrics && isValidTrack;
                                    g_lyrics_fetch_silent = true;
                                    g_lyrics_fetch_has_cache = localData.has_lyrics;
                                }
                                else {
                                    bool is_unknown = IsTrackInUnknownsFile(track_name, all_artists);

                                    std::lock_guard<std::mutex> lrc_lock(g_lyrics_mtx);
                                    if (!preserve_lyrics) {
                                        g_current_lyrics.has_lyrics = false;
                                        g_current_lyrics.lines.clear();
                                        if (g_show_lyrics && isValidTrack) {
                                            if (!is_unknown) {
                                                g_is_fetching_lyrics = true;
                                                g_needs_lyrics_fetch = true;
                                                g_lyrics_fetch_silent = false;
                                                g_lyrics_fetch_has_cache = false;
                                            }
                                            else {

                                                g_is_fetching_lyrics = false;
                                                g_needs_lyrics_fetch = true;
                                                g_lyrics_fetch_silent = true;
                                                g_lyrics_fetch_has_cache = false;
                                            }
                                        }
                                        else {
                                            g_is_fetching_lyrics = false;
                                            g_needs_lyrics_fetch = false;
                                        }
                                    }
                                    else {
                                        g_is_fetching_lyrics = false;
                                        g_needs_lyrics_fetch = g_show_lyrics && isValidTrack;
                                        g_lyrics_fetch_silent = true;
                                        g_lyrics_fetch_has_cache = g_current_lyrics.has_lyrics;
                                    }
                                }
                            }
                        }
                    }
                    bool hasSameTrackArt = false;
                    {
                        std::lock_guard<std::mutex> art_lock(g_art_mtx);
                        hasSameTrackArt = (g_latest_raw_bitmap != nullptr && g_latest_art_track_key == track_name);
                    }
                    if (!hasSameTrackArt) {
                        need_image_download = true;
                    }
                    if (image_url.empty()) {
                        bool hadUrl = false;
                        {
                            std::lock_guard<std::mutex> ulk(s_dlUrlMtx);
                            hadUrl = !s_last_downloaded_img_url.empty();
                            s_last_downloaded_img_url.clear();
                            s_in_flight_img_url.clear();
                        }
                        if (!hasSameTrackArt && (need_image_download || hadUrl)) {
                            NotifyNoAlbumArt(track_name, !(g_api_mode == 2 && is_local_track), g_current_request_id.load());
                        }
                    }
                    else {
                        bool shouldDownload = false;
                        {
                            std::lock_guard<std::mutex> ulk(s_dlUrlMtx);
                            if (!hasSameTrackArt && s_in_flight_img_url != image_url && (need_image_download || image_url != s_last_downloaded_img_url)) {
                                s_in_flight_img_url = image_url;
                                shouldDownload = true;
                            }
                        }
                        if (shouldDownload) {
                            int imgReqId = g_current_request_id.load();
                            std::thread([image_url, imgReqId, track_name, is_local_track]() {
                                std::vector<char> downloaded_bytes = DownloadImageBytes(image_url);
                                bool ok = false;
                                if (imgReqId == g_current_request_id.load()) {
                                    if (!downloaded_bytes.empty()) {
                                        ProcessAlbumArtAsync(std::move(downloaded_bytes), track_name, true, true, is_local_track, imgReqId);
                                        ok = true;
                                    }
                                    else {
                                        NotifyNoAlbumArt(track_name, true, imgReqId);
                                    }
                                }
                                std::lock_guard<std::mutex> ulk(s_dlUrlMtx);
                                if (s_in_flight_img_url == image_url) s_in_flight_img_url.clear();
                                if (ok) s_last_downloaded_img_url = image_url;
                                }).detach();
                        }
                    }
                }
                catch (...) { success = false; }
            }
        }
        else {
            g_debug_status = L"OK";
            releaseReqHeaders(true);
            return false;
        }
        releaseReqHeaders(false);
    }
    return success;
}

void RunMockMode() {
    g_app_state = STATE_RUNNING; g_debug_status = L"OK (MOCK MODE)";
    std::string mock_track_id = "mock_track_1"; std::string current_mock_id = "";
    while (true) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        {
            std::lock_guard<std::mutex> lock(g_spotify_overlay_state.mtx);
            if (current_mock_id != mock_track_id) {
                current_mock_id = mock_track_id; g_current_request_id++;
                std::lock_guard<std::mutex> lrc_lock(g_lyrics_mtx);
                if (mock_track_id == "mock_track_1") {
                    g_spotify_overlay_state.current_track.track_name = "Mock Track 1"; g_spotify_overlay_state.current_track.artist_name = "Artist Alpha, Artist Beta";
                    g_spotify_overlay_state.current_track.artist_list = { "Artist Alpha", "Artist Beta" }; g_spotify_overlay_state.duration_ms = 30000; g_spotify_overlay_state.progress_ms = 0; g_spotify_overlay_state.is_playing = true;
                    g_spotify_overlay_state.last_update = std::chrono::steady_clock::now();
                    g_current_lyrics.has_lyrics = false; g_current_lyrics.lines.clear(); g_is_fetching_lyrics = true; g_needs_lyrics_fetch = true;
                }
                else {
                    g_spotify_overlay_state.current_track.track_name = "Mock Track 2"; g_spotify_overlay_state.current_track.artist_name = "Solo Artist";
                    g_spotify_overlay_state.current_track.artist_list = { "Solo Artist" }; g_spotify_overlay_state.duration_ms = 30000; g_spotify_overlay_state.progress_ms = 0; g_spotify_overlay_state.is_playing = true;
                    g_spotify_overlay_state.last_update = std::chrono::steady_clock::now();
                    LyricsData mockData; mockData.has_lyrics = true;
                    for (int i = 0; i < 20; ++i) mockData.lines.push_back({ i * 2500, L"Mock Instant Cache Line " + std::to_wstring(i + 1) });
                    g_current_lyrics = mockData; g_is_fetching_lyrics = false; g_needs_lyrics_fetch = false;
                }
                g_spotify_overlay_state.track_changed = true;
            }
            if (g_spotify_overlay_state.is_playing) {
                g_spotify_overlay_state.progress_ms; g_spotify_overlay_state.last_update = std::chrono::steady_clock::now();
                if (g_spotify_overlay_state.progress_ms >= g_spotify_overlay_state.duration_ms) mock_track_id = mock_track_id == "mock_track_1" ? "mock_track_2" : "mock_track_1";
            }
        }
        if (g_needs_lyrics_fetch) {
            g_needs_lyrics_fetch = false; int reqId = g_current_request_id.load();
            std::thread([reqId]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(1000));
                if (reqId != g_current_request_id.load()) return;
                LyricsData mockData; mockData.has_lyrics = true;
                for (int i = 0; i < 20; ++i) mockData.lines.push_back({ i * 2500, L"Mock Web Lyrics Line " + std::to_wstring(i + 1) });
                std::lock_guard<std::mutex> lock(g_lyrics_mtx);
                if (reqId == g_current_request_id.load()) { g_current_lyrics = mockData; g_is_fetching_lyrics = false; }
                }).detach();
        }
    }
}

void GsmtcMonitorThread() {
    try {
        winrt::init_apartment();
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

        std::string current_gsmtc_id = "";
        int last_api_mode = -1;

        while (!g_is_exiting) {
            try {
                if (g_app_state != STATE_RUNNING) {
                    if (g_gsmtc_wake_event) WaitForSingleObject(g_gsmtc_wake_event, 150);
                    else std::this_thread::sleep_for(std::chrono::milliseconds(150));
                    continue;
                }

                int mode = g_api_mode;
                bool forceRefresh = g_gsmtc_force_refresh.exchange(false) || (last_api_mode != mode);
                if (forceRefresh) {
                    current_gsmtc_id.clear();
                    PollLocalSpotifyPlaybackEdge(true);
                    last_api_mode = mode;
                }

                if (mode == 0 || mode == 2) {
                    updateGSMTCData(current_gsmtc_id, forceRefresh);
                }
                else if (mode == 1) {
                    PollLocalSpotifyPlaybackEdge(false);
                }

                DispatchPendingLyricsFetch();

                if (g_gsmtc_wake_event) {
                    WaitForSingleObject(g_gsmtc_wake_event, 60);
                }
                else {
                    std::this_thread::sleep_for(std::chrono::milliseconds(60));
                }
            }
            catch (...) {
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
            }
        }
    }
    catch (...) {}
}

void SpotifyTrackerThread() {
    try {
    winrt::init_apartment();

    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    DWORD taskIndex = 0;
    AvSetMmThreadCharacteristicsW(L"Pro Audio", &taskIndex);

    LoadConfig();
    LoadRefreshToken();

#if USE_MOCK_MODE == 1
    RunMockMode();
    return;
#endif

    if (g_api_mode != 0 && (CLIENT_ID.empty() || CLIENT_SECRET.empty() || g_refresh_token.empty())) {
        g_app_state = STATE_INPUT_ID;
        CLIENT_ID = "";
        CLIENT_SECRET = "";
        g_refresh_token = "";
        DeleteFileW(g_token_file.c_str());
        SaveConfig();
        g_app_state = STATE_INPUT_ID;
        g_input_buffer = "";
        g_error_message = "IDs reset. Enter new Client ID.";
    }
    else {
        g_app_state = STATE_RUNNING;
    }

    std::string current_id = "";
    std::string loaded_last_id = "";
    int last_api_mode = g_api_mode;

    if (g_app_state == STATE_RUNNING) {
        LoadLastState(loaded_last_id);
        if (g_gsmtc_wake_event) SetEvent(g_gsmtc_wake_event);
    }

    while (!g_is_exiting) {
        try {
        if (g_app_state != STATE_RUNNING) {
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            continue;
        }

        bool apiModeChanged = (last_api_mode != g_api_mode);
        if (apiModeChanged) {
            current_id = "";
            g_gsmtc_force_refresh.store(true);
            if (g_gsmtc_wake_event) SetEvent(g_gsmtc_wake_event);
            last_api_mode = g_api_mode;
            if (g_api_mode != 0 && (CLIENT_ID.empty() || CLIENT_SECRET.empty() || g_refresh_token.empty())) {
                g_app_state = STATE_INPUT_ID; g_input_buffer = ""; g_error_message = "";
                ShellExecuteW(NULL, L"open", L"https://developer.spotify.com/dashboard", NULL, NULL, SW_SHOWNORMAL);
                continue;
            }
        }

        if (g_api_mode == 0) {
            DispatchPendingLyricsFetch();
            if (g_api_wake_event) WaitForSingleObject(g_api_wake_event, 200);
            else std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }

        LoadRefreshToken();
        if (g_refresh_token.empty()) {
            if (!AuthFlow()) {
                if (g_app_state != STATE_RUNNING) continue;
                std::this_thread::sleep_for(std::chrono::seconds(2));
                continue;
            }
        }

        std::string token = getAccessToken();
        if (token.empty() && g_app_state == STATE_RUNNING) {
            if (!AuthFlow()) continue;
            token = getAccessToken();
        }

        int fastSyncRetries = 0;
        while (g_app_state == STATE_RUNNING && (g_api_mode == 1 || g_api_mode == 2)) {

            DispatchPendingLyricsFetch();

            int api_wait_ms = 0;
            if (!updateSpotifyData(token, current_id, api_wait_ms)) {
                if (g_api_mode == 0) break;
                if (api_wait_ms > 0) {
                    int elapsed_wait = 0;
                    while (elapsed_wait < api_wait_ms && !g_is_exiting && g_app_state == STATE_RUNNING && g_api_mode != 0) {
                        DispatchPendingLyricsFetch();
                        std::this_thread::sleep_for(std::chrono::milliseconds(150));
                        elapsed_wait += 150;
                    }
                    continue;
                }
                token = getAccessToken();
                if (token.empty() && g_api_mode == 1) { AuthFlow(); token = getAccessToken(); }
                for (int w = 0; w < 2000 && !g_is_exiting && g_app_state == STATE_RUNNING && (g_api_mode == 1 || g_api_mode == 2); w += 150) {
                    DispatchPendingLyricsFetch();
                    std::this_thread::sleep_for(std::chrono::milliseconds(150));
                }
                continue;
            }

            int wait_ms = (g_api_mode == 1) ? 750 : 950;
            if (g_api_mode == 2) {
                std::string gsmtcTrack;
                {
                    std::lock_guard<std::mutex> lk(g_gsmtc_latest_mtx);
                    gsmtcTrack = g_gsmtc_latest_track_name;
                }
                std::string stateTrack;
                bool stateIsApi = false;
                {
                    std::lock_guard<std::mutex> lock(g_spotify_overlay_state.mtx);
                    stateTrack = g_spotify_overlay_state.current_track.track_name;
                    stateIsApi = g_spotify_overlay_state.current_track.is_spotify_api;
                }
                if (!gsmtcTrack.empty() && (!stateIsApi || stateTrack != gsmtcTrack)) {
                    if (fastSyncRetries < 3) {
                        fastSyncRetries++;
                        wait_ms = 240;
                    }
                }
                else {
                    fastSyncRetries = 0;
                }
            }

            DispatchPendingLyricsFetch();

            if (g_api_wake_event) {
                DWORD wr = WaitForSingleObject(g_api_wake_event, static_cast<DWORD>(wait_ms));
                if (wr == WAIT_OBJECT_0) {
                    fastSyncRetries = 0;
                }
            }
            else {
                std::this_thread::sleep_for(std::chrono::milliseconds(wait_ms));
            }
        }
        }
        catch (...) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
    }
    }
    catch (...) {}
}

#define WM_TRAYICON (WM_USER + 1)
#define ID_TRAY_EXIT 1001
#define ID_TRAY_TOGGLE_LYRICS 1002
#define ID_TRAY_TOGGLE_SHOW_LYRICS 1003
#define ID_TRAY_TOGGLE_HIDE_PAUSE 1008
#define ID_TRAY_TOGGLE_BLUR 1009

const int OVERLAY_W = 400;
const int OVERLAY_H = 120;
const int OVERLAY_MARGIN = 30;
const int OVERLAY_POS_X = -1;
const int OVERLAY_POS_Y = -1;

NOTIFYICONDATA nid = {};

struct LyricDrawInfo { std::wstring trackName; std::wstring text; float targetY; float scaleX; float scaleY; float alpha; float z3d; BYTE r, g, b; BYTE gr, gg, gb; float glowIntensity; float sweepStart; float sweepEnd; };
struct RenderItem { std::wstring text; float x, y, scaleX, scaleY; float alpha; BYTE r, g, b; BYTE gr, gg, gb; float glowIntensity; };
struct SceneState { std::vector<RenderItem> lyrics2D; std::vector<RenderItem> lyrics3D; int currentOverlayH; float progressBarPct; };

namespace MyOverlayMenu {
    constexpr UINT WM_APP_MENU_WAKE = WM_APP + 10;

    inline std::mutex s_mtx;
    inline std::mutex s_cmdMtx;
    inline std::deque<std::function<void()>> s_cmds;
    inline std::thread s_thread;
    inline DWORD s_threadId = 0;
    inline HANDLE s_readyEvent = nullptr;
    inline std::atomic<bool> s_started{ false };
    inline std::atomic<bool> s_isOpen{ false };
    inline std::atomic<bool> s_shuttingDown{ false };

    inline PiyoGui::PiyoRenderer s_renderer;
    inline std::shared_ptr<PiyoGui::GuiWindow> s_win;
    inline HWND s_hParent = nullptr;
    inline bool s_configDirty = false;
    inline std::chrono::steady_clock::time_point s_lastDirtyTime{};

    inline D2D1_COLOR_F s_bgColor = D2D1::ColorF(0.08f, 0.08f, 0.08f, 0.95f);
    inline D2D1_COLOR_F s_textColor = D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f);
    inline D2D1_COLOR_F s_accentColor = D2D1::ColorF(0.11f, 0.73f, 0.33f, 1.0f);
    inline int s_sentAccR = -1, s_sentAccG = -1, s_sentAccB = -1;
    inline bool s_sentDark = true;
    inline bool s_multiEnabled = false;
    inline float s_multiRot = 45.0f;
    inline std::vector<D2D1_COLOR_F> s_multiColors;
    inline bool s_sentMultiEnabled = false;
    inline float s_sentMultiRot = -999.0f;
    inline std::vector<D2D1_COLOR_F> s_sentMultiColors;

    inline double GetMonitorRefreshHz(HWND hwnd) {
        HMONITOR hMon = hwnd ? MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST)
                             : MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(hMon, &mi)) {
            DEVMODEW dm{};
            dm.dmSize = sizeof(dm);
            if (EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency >= 30) {
                return static_cast<double>(dm.dmDisplayFrequency);
            }
        }
        return 120.0;
    }

    inline void PostUiTask(std::function<void()> fn) {
        if (s_shuttingDown.load()) return;
        {
            std::lock_guard<std::mutex> lock(s_cmdMtx);
            s_cmds.push_back(std::move(fn));
        }
        DWORD tid = s_threadId;
        if (tid != 0) PostThreadMessageW(tid, WM_APP_MENU_WAKE, 0, 0);
    }

    inline void SyncConditionalRowsOnUi() {
        if (!s_win || s_win->pendingDestroy) return;

        bool isModern = (::g_uiStyle == 0);
        bool isClean = (::g_uiStyle == 1);
        int effGlow = ::GetEffectiveGlowQuality();
        {
            PiyoGui::Json p = PiyoGui::Json::object();
            p["id"] = "blur";
            p["label"] = isModern ? "Blur" : "Blur (Modern Only)";
            p["enabled"] = isModern;
            p["value"] = (::g_enable_blur && isModern);
            s_renderer.applyWidgetPatch(*s_win, p);
        }
        {
            PiyoGui::Json p = PiyoGui::Json::object();
            p["id"] = "blur_strength";
            p["visible"] = (::g_enable_blur && isModern);
            s_renderer.applyWidgetPatch(*s_win, p);
        }
        {
            PiyoGui::Json p = PiyoGui::Json::object();
            p["id"] = "multi_accent_rot";
            p["visible"] = ::g_multi_accent_color;
            s_renderer.applyWidgetPatch(*s_win, p);
        }
        {
            PiyoGui::Json p = PiyoGui::Json::object();
            p["id"] = "glow_quality";
            p["value"] = effGlow;
            p["enabled"] = !isClean;
            s_renderer.applyWidgetPatch(*s_win, p);
        }
        {
            PiyoGui::Json p = PiyoGui::Json::object();
            p["id"] = "glow_saturation";
            p["visible"] = (effGlow >= 2);
            s_renderer.applyWidgetPatch(*s_win, p);
        }
        {
            PiyoGui::Json p = PiyoGui::Json::object();
            p["id"] = "glow_size";
            p["visible"] = (effGlow >= 2);
            s_renderer.applyWidgetPatch(*s_win, p);
        }
        {
            PiyoGui::Json p = PiyoGui::Json::object();
            p["id"] = "object_glow";
            p["visible"] = (effGlow >= 2);
            s_renderer.applyWidgetPatch(*s_win, p);
        }
        {
            PiyoGui::Json p = PiyoGui::Json::object();
            p["id"] = "album_blur";
            p["visible"] = isModern;
            s_renderer.applyWidgetPatch(*s_win, p);
        }
        {
            PiyoGui::Json p = PiyoGui::Json::object();
            p["id"] = "rotation";
            p["visible"] = (::g_color_trans_mode == 2);
            s_renderer.applyWidgetPatch(*s_win, p);
        }
        bool showOpacity = (::g_uiStyle != 1);
        {
            PiyoGui::Json p = PiyoGui::Json::object();
            p["id"] = "bg_alpha";
            p["visible"] = showOpacity;
            s_renderer.applyWidgetPatch(*s_win, p);
        }
        {
            PiyoGui::Json p = PiyoGui::Json::object();
            p["id"] = "album_alpha";
            p["visible"] = showOpacity;
            s_renderer.applyWidgetPatch(*s_win, p);
        }
    }

    inline void SyncApiMode(int mode) {
        if (!s_isOpen.load()) return;
        PostUiTask([mode]() {
            if (!s_win || s_win->pendingDestroy) return;
            PiyoGui::Json p = PiyoGui::Json::object();
            p["id"] = "api_mode";
            p["value"] = mode;
            s_renderer.applyWidgetPatch(*s_win, p);
        });
    }

    inline void SyncUpdateButton() {
        if (!s_isOpen.load()) return;
        int st = ::g_update_state.load();
        std::string label = "Check Update";
        std::string style = "default";
        bool enabled = true;
        if (st == static_cast<int>(AppUpdateState::Checking)) {
            label = "Checking...";
            enabled = false;
        }
        else if (st == static_cast<int>(AppUpdateState::Available)) {
            label = "Confirm Update";
            style = "accent";
            enabled = true;
        }
        else if (st == static_cast<int>(AppUpdateState::Updating)) {
            label = "Updating...";
            style = "accent";
            enabled = false;
        }
        PostUiTask([label, style, enabled]() {
            if (!s_win || s_win->pendingDestroy) return;
            PiyoGui::Json p = PiyoGui::Json::object();
            p["id"] = "check_update";
            p["label"] = label;
            p["style"] = style;
            p["enabled"] = enabled;
            s_renderer.applyWidgetPatch(*s_win, p);
        });
    }

    inline void HandleMenuEventOnUi(const PiyoGui::Json& ev) {
        std::string type = ev.getString("type");
        std::string id = ev.getString("id");
        HWND hParent = s_hParent;

        if (type == "win.closed") {
            s_isOpen.store(false);
            if (s_configDirty) {
                s_configDirty = false;
                SaveConfig();
            }
            return;
        }

        if (type == "widget.change") {
            if (id == "show_lyrics") {
                PostMessage(hParent, WM_COMMAND, ID_TRAY_TOGGLE_SHOW_LYRICS, 0);
            }
            else if (id == "use_accent") {
                PostMessage(hParent, WM_COMMAND, ID_TRAY_TOGGLE_USE_ACCENT, 0);
            }
            else if (id == "multi_accent") {
                ::g_multi_accent_color = ev.getBool("value", !::g_multi_accent_color);
                ::g_glow_cache_gen.fetch_add(1);
                SaveConfig();
                SyncConditionalRowsOnUi();
                RecalculateCurrentArtColorAsync();
            }
            else if (id == "multi_accent_rot") {
                ::g_multi_accent_rotation = std::clamp(ev.getFloat("value", ::g_multi_accent_rotation), 0.0f, 360.0f);
                if (s_win && !s_win->pendingDestroy) {
                    s_win->multiAccentRotation = ::g_multi_accent_rotation;
                    s_win->isAnimating = true;
                }
                s_configDirty = true;
                s_lastDirtyTime = std::chrono::steady_clock::now();
            }
            else if (id == "album_motion") {
                ::g_album_motion = ev.getBool("value", !::g_album_motion);
                SaveConfig();
            }
            else if (id == "album_blur") {
                if (::g_uiStyle == 0) {
                    ::g_album_blur = std::clamp(ev.getInt("value", ::g_album_blur), 0, 2);
                    SaveConfig();
                }
            }
            else if (id == "anim_speed") {
                ::g_anim_speed = std::clamp(ev.getFloat("value", ::g_anim_speed * 100.0f) / 100.0f, 0.0f, 1.0f);
                s_configDirty = true;
                s_lastDirtyTime = std::chrono::steady_clock::now();
            }
            else if (id == "move_mode") {
                PostMessage(hParent, WM_COMMAND, ID_TRAY_TOGGLE_MOVE_MODE, 0);
            }
            else if (id == "hide_pause") {
                PostMessage(hParent, WM_COMMAND, ID_TRAY_TOGGLE_HIDE_PAUSE, 0);
            }
            else if (id == "blur") {
                if (::g_uiStyle == 0) {
                    ::g_enable_blur = ev.getBool("value", !::g_enable_blur);
                    SaveConfig();
                    SyncConditionalRowsOnUi();
                }
            }
            else if (id == "blur_strength") {
                ::g_blur_strength = std::clamp(ev.getFloat("value", ::g_blur_strength * 100.0f) / 100.0f, 0.01f, 1.0f);
                s_configDirty = true;
                s_lastDirtyTime = std::chrono::steady_clock::now();
            }
            else if (id == "physics_motion") {
                ::g_physics_motion = ev.getBool("value", !::g_physics_motion);
                SaveConfig();
                if (s_win && !s_win->pendingDestroy) {
                    PiyoGui::Json u = PiyoGui::Json::object();
                    u["physicsMotion"] = ::g_physics_motion;
                    s_renderer.applyWindowUpdate(*s_win, u);
                }
            }
            else if (id == "lyrics_mode") {
                ::g_is_3d_lyrics = (ev.getInt("value", 0) == 1);
                SaveConfig();
            }

            else if (id == "ui_style") {
                ::g_uiStyle = std::clamp(ev.getInt("value", ::g_uiStyle), 0, 2);
                ::g_glow_cache_gen.fetch_add(1);
                SaveConfig();
                SyncConditionalRowsOnUi();
                int effGlow = ::GetEffectiveGlowQuality();
                if (s_win && !s_win->pendingDestroy) {
                    PiyoGui::Json u = PiyoGui::Json::object();
                    u["glowQuality"] = effGlow;
                    u["glowSaturation"] = ::g_glow_saturation;
                    u["glowSize"] = ::g_glow_size;
                    s_renderer.applyWindowUpdate(*s_win, u);
                }
                LyricsManager::UpdateGlowSettings(effGlow, ::g_glow_saturation);
            }
            else if (id == "api_mode") {
                ::g_api_mode = std::clamp(ev.getInt("value", ::g_api_mode), 0, 2);
                SaveConfig();
                g_gsmtc_force_refresh.store(true);
                if (g_api_wake_event) SetEvent(g_api_wake_event);
                if (g_gsmtc_wake_event) SetEvent(g_gsmtc_wake_event);
            }
            else if (id == "glow_mode") {
                ::g_lyrics_glow_mode = std::clamp(ev.getInt("value", ::g_lyrics_glow_mode), 0, 2);
                SaveConfig();
            }
            else if (id == "glow_quality") {
                if (::g_uiStyle == 1) return;
                ::g_glow_quality = std::clamp(ev.getInt("value", ::g_glow_quality), 0, 3);
                ::g_glow_cache_gen.fetch_add(1);
                SaveConfig();
                SyncConditionalRowsOnUi();
                if (s_win && !s_win->pendingDestroy) {
                    PiyoGui::Json u = PiyoGui::Json::object();
                    u["glowQuality"] = ::g_glow_quality;
                    u["glowSaturation"] = ::g_glow_saturation;
                    u["glowSize"] = ::g_glow_size;
                    s_renderer.applyWindowUpdate(*s_win, u);
                }
                LyricsManager::UpdateGlowSettings(::g_glow_quality, ::g_glow_saturation);
            }
            else if (id == "glow_size") {
                ::g_glow_size = std::clamp(ev.getFloat("value", ::g_glow_size * 100.0f) / 100.0f, 0.0f, 1.0f);
                ::g_glow_cache_gen.fetch_add(1);
                if (s_win && !s_win->pendingDestroy) {
                    PiyoGui::Json u = PiyoGui::Json::object();
                    u["glowSize"] = ::g_glow_size;
                    s_renderer.applyWindowUpdate(*s_win, u);
                }
                s_configDirty = true;
                s_lastDirtyTime = std::chrono::steady_clock::now();
            }
            else if (id == "glow_saturation") {
                ::g_glow_saturation = std::clamp(ev.getFloat("value", ::g_glow_saturation * 100.0f) / 100.0f, 0.0f, 1.0f);
                ::g_glow_cache_gen.fetch_add(1);
                if (s_win && !s_win->pendingDestroy) {
                    PiyoGui::Json u = PiyoGui::Json::object();
                    u["glowSaturation"] = ::g_glow_saturation;
                    s_renderer.applyWindowUpdate(*s_win, u);
                }
                LyricsManager::UpdateGlowSettings(::g_glow_quality, ::g_glow_saturation);
                s_configDirty = true;
                s_lastDirtyTime = std::chrono::steady_clock::now();
            }
            else if (id == "object_glow") {
                ::g_object_glow_mask = ev.getInt("value", 0) & 0x0F;
                SaveConfig();
            }
            else if (id == "color_trans") {
                ::g_color_trans_mode = std::clamp(ev.getInt("value", ::g_color_trans_mode), 0, 2);
                SaveConfig();
                SyncConditionalRowsOnUi();
            }
            else if (id == "rotation") {
                ::g_color_trans_rotation = std::clamp(ev.getFloat("value", ::g_color_trans_rotation), 0.0f, 360.0f);
                s_configDirty = true;
                s_lastDirtyTime = std::chrono::steady_clock::now();
            }
            else if (id == "bg_alpha") {
                ::g_bg_alpha = std::clamp(ev.getFloat("value", ::g_bg_alpha * 100.0f) / 100.0f, 0.05f, 1.0f);
                s_configDirty = true;
                s_lastDirtyTime = std::chrono::steady_clock::now();
            }
            else if (id == "album_alpha") {
                ::g_album_alpha = std::clamp(ev.getFloat("value", ::g_album_alpha * 100.0f) / 100.0f, 0.05f, 1.0f);
                s_configDirty = true;
                s_lastDirtyTime = std::chrono::steady_clock::now();
            }
        }
        else if (type == "widget.click") {
            if (id == "lyrics_mgr") {
                PostMessage(hParent, WM_COMMAND, ID_TRAY_TOGGLE_LYRICS_MGR, 0);
                if (s_win && !s_win->pendingDestroy) {
                    PiyoGui::Json p = PiyoGui::Json::object();
                    p["id"] = "lyrics_mgr";
                    p["label"] = LyricsManager::IsOpen() ? "Lyrics List" : "Close Lyrics List";
                    s_renderer.applyWidgetPatch(*s_win, p);
                }
            }
            else if (id == "reset_pos") {
                PostMessage(hParent, WM_COMMAND, ID_TRAY_RESET_POS, 0);
            }
            else if (id == "check_update") {
                PostMessage(hParent, WM_COMMAND, ID_TRAY_CHECK_UPDATE, 0);
            }
            else if (id == "reset_ids") {
                PostMessage(hParent, WM_COMMAND, ID_TRAY_RESET_IDS, 0);
                if (s_win) {
                    s_win->pendingDestroy = true;
                    s_win->visible = false;
                    s_win->isAnimating = true;
                    s_isOpen.store(false);
                }
            }
            else if (id == "exit_app") {
                if (s_win) {
                    s_win->pendingDestroy = true;
                    s_win->visible = false;
                    s_win->isAnimating = true;
                    s_isOpen.store(false);
                }
                PostMessage(hParent, WM_COMMAND, ID_TRAY_EXIT, 0);
            }
        }
    }

    inline LRESULT CALLBACK MenuWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        auto* win = reinterpret_cast<PiyoGui::GuiWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (!win) return DefWindowProcW(hwnd, msg, wParam, lParam);

        switch (msg) {
        case WM_MOUSEMOVE:
            s_renderer.handleMouseMove(*win, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_MOUSELEAVE:
            s_renderer.handleMouseLeave(*win);
            return 0;
        case WM_LBUTTONDOWN:
            s_renderer.handleLButtonDown(*win, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_LBUTTONDBLCLK:
            s_renderer.handleLButtonDblClk(*win, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_LBUTTONUP:
            s_renderer.handleLButtonUp(*win, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            if (s_configDirty) {
                s_configDirty = false;
                SaveConfig();
            }
            return 0;
        case WM_RBUTTONUP:
            s_renderer.handleRButtonUp(*win, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_MOUSEWHEEL: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hwnd, &pt);
            s_renderer.handleMouseWheel(*win, GET_WHEEL_DELTA_WPARAM(wParam), pt.x, pt.y);
            return 0;
        }
        case WM_CHAR:
            s_renderer.handleChar(*win, static_cast<wchar_t>(wParam));
            return 0;
        case WM_KEYDOWN:
            s_renderer.handleKeyDown(*win, wParam);
            return 0;
        case WM_ACTIVATE:
            s_renderer.handleActivate(*win, LOWORD(wParam) != WA_INACTIVE);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    inline void MenuThreadMain() {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        try {
            MSG initMsg{};
            PeekMessageW(&initMsg, nullptr, 0, 0, PM_NOREMOVE);
            s_threadId = GetCurrentThreadId();

            s_renderer.initialize();
            s_renderer.setEventEmitter([](uint64_t, const PiyoGui::Json& ev) {
                try {
                    HandleMenuEventOnUi(ev);
                }
                catch (...) {}
            });

            if (s_readyEvent) SetEvent(s_readyEvent);

            auto lastTick = std::chrono::steady_clock::now();
            MSG msg{};

            while (!s_shuttingDown.load()) {
                try {
                    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                        if (msg.message == WM_QUIT) {
                            s_shuttingDown.store(true);
                            break;
                        }
                        TranslateMessage(&msg);
                        DispatchMessageW(&msg);
                    }
                    if (s_shuttingDown.load()) break;

                    std::deque<std::function<void()>> batch;
                    {
                        std::lock_guard<std::mutex> lock(s_cmdMtx);
                        batch.swap(s_cmds);
                    }
                    for (auto& fn : batch) {
                        try { if (fn) fn(); }
                        catch (const std::exception& e) {
                            OutputDebugStringA((std::string("[MenuBatch ERR] ") + e.what() + "\n").c_str());
                        }
                        catch (...) {
                            OutputDebugStringA("[MenuBatch ERR] unknown exception\n");
                        }
                    }

                if (s_configDirty) {
                    auto nowChk = std::chrono::steady_clock::now();
                    if (std::chrono::duration_cast<std::chrono::milliseconds>(nowChk - s_lastDirtyTime).count() >= 250) {
                        s_configDirty = false;
                        SaveConfig();
                    }
                }

                auto now = std::chrono::steady_clock::now();
                float dt = std::chrono::duration<float>(now - lastTick).count();
                lastTick = now;
                dt = std::clamp(dt, 0.001f, 0.05f);

                if (s_win) {
                    s_win->gradSpeedMult = ::GetAnimSpeedMultiplier();
                    bool alive = s_renderer.updateAndRenderWindow(*s_win, dt);
                    if (!alive) {
                        if (s_win->hwnd) {
                            SetWindowLongPtrW(s_win->hwnd, GWLP_USERDATA, 0);
                            DestroyWindow(s_win->hwnd);
                            s_win->hwnd = nullptr;
                        }
                        s_win.reset();
                        s_isOpen.store(false);
                        if (s_configDirty) {
                            s_configDirty = false;
                            SaveConfig();
                        }
                    }
                }
                }
                catch (const std::exception& e) {
                    OutputDebugStringA((std::string("[MenuLoop ERR] ") + e.what() + "\n").c_str());
                    if (s_win) s_win->cleanupSurface();
                }
                catch (...) {
                    OutputDebugStringA("[MenuLoop ERR] unknown exception\n");
                    if (s_win) s_win->cleanupSurface();
                }
            }

            if (s_configDirty) {
                s_configDirty = false;
                SaveConfig();
            }
            if (s_win) {
                if (s_win->hwnd) {
                    SetWindowLongPtrW(s_win->hwnd, GWLP_USERDATA, 0);
                    DestroyWindow(s_win->hwnd);
                    s_win->hwnd = nullptr;
                }
                s_win.reset();
            }
            s_renderer.shutdown();
        }
        catch (...) {}
        CoUninitialize();
    }

    inline void EnsureThreadStarted() {
        std::lock_guard<std::mutex> lock(s_mtx);
        if (s_shuttingDown.load() || s_started.load()) return;
        s_readyEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        s_started.store(true);
        s_thread = std::thread([]() { MenuThreadMain(); });
        if (s_readyEvent) {
            WaitForSingleObject(s_readyEvent, 2000);
            CloseHandle(s_readyEvent);
            s_readyEvent = nullptr;
        }
    }

    inline void InitClientAsync() {
        std::thread([]() {
            try { EnsureThreadStarted(); } catch (...) {}
        }).detach();
    }

    inline void UpdateTheme(D2D1_COLOR_F bg, D2D1_COLOR_F txt, D2D1_COLOR_F acc) {
        int r = 0, g = 0, b = 0;
        bool isDark = true;
        bool shouldSend = false;
        {
            std::lock_guard<std::mutex> lock(s_mtx);
            s_bgColor = bg;
            s_textColor = txt;
            s_accentColor = acc;

            if (!s_isOpen.load()) return;

            r = std::clamp(static_cast<int>(std::round(acc.r * 255.0f)), 0, 255);
            g = std::clamp(static_cast<int>(std::round(acc.g * 255.0f)), 0, 255);
            b = std::clamp(static_cast<int>(std::round(acc.b * 255.0f)), 0, 255);
            isDark = ((bg.r + bg.g + bg.b) / 3.0f) < 0.5f;

            if (std::abs(r - s_sentAccR) >= 1 || std::abs(g - s_sentAccG) >= 1 ||
                std::abs(b - s_sentAccB) >= 1 || isDark != s_sentDark) {
                s_sentAccR = r; s_sentAccG = g; s_sentAccB = b; s_sentDark = isDark;
                shouldSend = true;
            }
        }
        if (shouldSend) {
            PostUiTask([r, g, b, isDark]() {
                if (!s_win || s_win->pendingDestroy) return;
                PiyoGui::Json u = PiyoGui::Json::object();
                u["darkMode"] = isDark;
                u["accent"] = PiyoGui::Json(PiyoGui::Json::Array{ r, g, b });
                s_renderer.applyWindowUpdate(*s_win, u);
            });
        }
    }

    inline void UpdateMultiAccent(bool enabled, float rotDeg, const std::vector<D2D1_COLOR_F>& colors) {
        bool shouldSend = false;
        std::vector<D2D1_COLOR_F> sendColors;
        {
            std::lock_guard<std::mutex> lock(s_mtx);
            s_multiEnabled = enabled;
            s_multiRot = rotDeg;
            s_multiColors = colors;

            if (!s_isOpen.load()) return;

            bool changed = (s_sentMultiEnabled != enabled) ||
                (std::abs(s_sentMultiRot - rotDeg) > 0.25f) ||
                (s_sentMultiColors.size() != colors.size());
            if (!changed) {
                for (size_t i = 0; i < colors.size(); ++i) {
                    if (std::abs(s_sentMultiColors[i].r - colors[i].r) > 0.004f ||
                        std::abs(s_sentMultiColors[i].g - colors[i].g) > 0.004f ||
                        std::abs(s_sentMultiColors[i].b - colors[i].b) > 0.004f) {
                        changed = true;
                        break;
                    }
                }
            }
            if (changed) {
                s_sentMultiEnabled = enabled;
                s_sentMultiRot = rotDeg;
                s_sentMultiColors = colors;
                sendColors = colors;
                shouldSend = true;
            }
        }
        if (shouldSend) {
            PostUiTask([enabled, rotDeg, sendColors]() {
                if (!s_win || s_win->pendingDestroy) return;
                PiyoGui::Json u = PiyoGui::Json::object();
                u["multiAccentEnabled"] = enabled;
                u["multiAccentRotation"] = rotDeg;
                PiyoGui::Json::Array arr;
                for (const auto& c : sendColors) {
                    int cr = std::clamp(static_cast<int>(std::round(c.r * 255.0f)), 0, 255);
                    int cg = std::clamp(static_cast<int>(std::round(c.g * 255.0f)), 0, 255);
                    int cb = std::clamp(static_cast<int>(std::round(c.b * 255.0f)), 0, 255);
                    arr.emplace_back(PiyoGui::Json(PiyoGui::Json::Array{ cr, cg, cb }));
                }
                u["multiAccents"] = PiyoGui::Json(std::move(arr));
                s_renderer.applyWindowUpdate(*s_win, u);
            });
        }
    }

    inline void CloseMenu() {
        if (!s_isOpen.exchange(false)) return;
        PostUiTask([]() {
            if (s_win) {
                s_win->pendingDestroy = true;
                s_win->visible = false;
                s_win->isAnimating = true;
            }
        });
    }

    inline void Shutdown() {
        s_shuttingDown.store(true);
        s_isOpen.store(false);
        DWORD tid = s_threadId;
        if (tid != 0) PostThreadMessageW(tid, WM_QUIT, 0, 0);
        if (s_thread.joinable()) s_thread.join();
    }
}

static std::wstring GetCurrentExePathW() {
    wchar_t buf[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return std::wstring(buf, len);
}

static uint64_t GetLocalFileSize64(const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) return 0;
    return (static_cast<uint64_t>(fad.nFileSizeHigh) << 32) | static_cast<uint64_t>(fad.nFileSizeLow);
}

static void CleanupOldUpdateFilesAsync() {
    std::wstring exePath = GetCurrentExePathW();
    if (exePath.empty()) return;
    std::thread([exePath]() {
        try {
            std::wstring exeDir = exePath;
            size_t slashPos = exeDir.find_last_of(L"\\/");
            exeDir = (slashPos != std::wstring::npos) ? exeDir.substr(0, slashPos + 1) : L"";
            std::wstring newPath = exePath + L".new";
            std::wstring oldPattern = exePath + L"*.old";

            for (int i = 0; i < 15; ++i) {
                bool anyRemaining = false;

                if (GetFileAttributesW(newPath.c_str()) != INVALID_FILE_ATTRIBUTES) {
                    SetFileAttributesW(newPath.c_str(), FILE_ATTRIBUTE_NORMAL);
                    if (!DeleteFileW(newPath.c_str())) anyRemaining = true;
                }

                WIN32_FIND_DATAW ffd{};
                HANDLE hFind = FindFirstFileW(oldPattern.c_str(), &ffd);
                if (hFind != INVALID_HANDLE_VALUE) {
                    do {
                        if (!(ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                            std::wstring fullOld = exeDir + ffd.cFileName;
                            SetFileAttributesW(fullOld.c_str(), FILE_ATTRIBUTE_NORMAL);
                            if (!DeleteFileW(fullOld.c_str())) anyRemaining = true;
                        }
                    } while (FindNextFileW(hFind, &ffd));
                    FindClose(hFind);
                }

                if (!anyRemaining) break;
                Sleep(300);
            }
        }
        catch (...) {}
    }).detach();
}

static void CheckForUpdateAsync(bool silentIfUpToDate = false) {
    int expected = static_cast<int>(AppUpdateState::Idle);
    if (!g_update_state.compare_exchange_strong(expected, static_cast<int>(AppUpdateState::Checking))) {
        return;
    }
    if (!silentIfUpToDate) {
        MyOverlayMenu::SyncUpdateButton();
    }

    std::thread([silentIfUpToDate]() {
        try {
            if (silentIfUpToDate) {

                for (int i = 0; i < 18 && !g_is_exiting; ++i) Sleep(100);
                if (g_is_exiting) {
                    g_update_state.store(static_cast<int>(AppUpdateState::Idle));
                    return;
                }
            }

            std::wstring exePath = GetCurrentExePathW();
            uint64_t localSize = GetLocalFileSize64(exePath);
            if (localSize == 0) {
                g_update_state.store(static_cast<int>(AppUpdateState::Idle));
                MyOverlayMenu::SyncUpdateButton();
                if (!silentIfUpToDate) {
                    PostTrayNotification(L"Update Check Failed", L"Could not read local Spotify_Overlay.exe size.");
                }
                return;
            }

            uint64_t remoteSize = 0;
            std::string downloadUrl = "https://github.com/piyodayoooo/spotify-overlay/releases/latest/download/Spotify_Overlay.exe";
            std::string tagName = "";

            {
                CURL* curl = curl_easy_init();
                if (curl) {
                    std::string apiResp;
                    struct curl_slist* hdrs = nullptr;
                    hdrs = curl_slist_append(hdrs, "Accept: application/vnd.github+json");
                    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
                    curl_easy_setopt(curl, CURLOPT_URL, "https://api.github.com/repos/piyodayoooo/spotify-overlay/releases/latest");
                    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
                    curl_easy_setopt(curl, CURLOPT_USERAGENT, "SpotifyOverlayUpdater/1.0");
                    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
                    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
                    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
                    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
                    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
                    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
                    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &apiResp);

                    CURLcode res = curl_easy_perform(curl);
                    long code = 0;
                    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
                    curl_slist_free_all(hdrs);
                    curl_easy_cleanup(curl);

                    if (res == CURLE_OK && code == 200 && !apiResp.empty()) {
                        try {
                            auto js = json::parse(apiResp);
                            if (js.contains("tag_name") && js["tag_name"].is_string()) {
                                tagName = js["tag_name"].get<std::string>();
                            }
                            if (js.contains("assets") && js["assets"].is_array()) {
                                for (const auto& asset : js["assets"]) {
                                    if (!asset.contains("name") || !asset["name"].is_string()) continue;
                                    std::string name = asset["name"].get<std::string>();
                                    std::string lowerName = name;
                                    std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(),
                                        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                                    if (lowerName == "spotify_overlay.exe") {
                                        if (asset.contains("size") && asset["size"].is_number_unsigned()) {
                                            remoteSize = asset["size"].get<uint64_t>();
                                        }
                                        else if (asset.contains("size") && asset["size"].is_number_integer()) {
                                            int64_t s = asset["size"].get<int64_t>();
                                            if (s > 0) remoteSize = static_cast<uint64_t>(s);
                                        }
                                        if (asset.contains("browser_download_url") && asset["browser_download_url"].is_string()) {
                                            downloadUrl = asset["browser_download_url"].get<std::string>();
                                        }
                                        break;
                                    }
                                }
                            }
                        }
                        catch (...) {}
                    }
                }
            }

            if (remoteSize == 0) {
                struct RangeHeaderData {
                    uint64_t totalSize = 0;
                    uint64_t contentLen = 0;
                } rhd;

                auto rangeHeaderCb = [](char* buffer, size_t size, size_t nitems, void* userdata) -> size_t {
                    size_t total = size * nitems;
                    auto* data = static_cast<RangeHeaderData*>(userdata);
                    std::string line(buffer, total);
                    std::string lower = line;
                    std::transform(lower.begin(), lower.end(), lower.begin(),
                        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                    if (lower.rfind("content-range:", 0) == 0) {
                        size_t slash = line.find('/');
                        if (slash != std::string::npos) {
                            try {
                                uint64_t val = std::stoull(line.substr(slash + 1));
                                if (val > 0) data->totalSize = val;
                            }
                            catch (...) {}
                        }
                    }
                    else if (lower.rfind("content-length:", 0) == 0) {
                        try {
                            uint64_t val = std::stoull(line.substr(15));
                            if (val > 0) data->contentLen = val;
                        }
                        catch (...) {}
                    }
                    return total;
                };

                auto discardOneByteCb = [](void*, size_t size, size_t nmemb, void*) -> size_t {
                    size_t total = size * nmemb;
                    return (total <= 16) ? total : 0;
                };

                CURL* curl = curl_easy_init();
                if (curl) {
                    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
                    curl_easy_setopt(curl, CURLOPT_URL, downloadUrl.c_str());
                    curl_easy_setopt(curl, CURLOPT_USERAGENT, "SpotifyOverlayUpdater/1.0");
                    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
                    curl_easy_setopt(curl, CURLOPT_RANGE, "0-0");
                    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
                    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
                    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
                    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
                    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, static_cast<size_t(*)(char*, size_t, size_t, void*)>(rangeHeaderCb));
                    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &rhd);
                    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, static_cast<size_t(*)(void*, size_t, size_t, void*)>(discardOneByteCb));

                    CURLcode res = curl_easy_perform(curl);
                    long code = 0;
                    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
                    curl_easy_cleanup(curl);

                    if ((res == CURLE_OK || res == CURLE_WRITE_ERROR) && (code == 206 || code == 200)) {
                        if (rhd.totalSize > 0) remoteSize = rhd.totalSize;
                        else if (code == 200 && rhd.contentLen > 0) remoteSize = rhd.contentLen;
                    }
                }
            }

            if (remoteSize == 0) {
                g_update_state.store(static_cast<int>(AppUpdateState::Idle));
                MyOverlayMenu::SyncUpdateButton();
                if (!silentIfUpToDate) {
                    PostTrayNotification(L"Update Check Failed", L"Could not retrieve latest Spotify_Overlay.exe from GitHub.");
                }
                return;
            }

            if (remoteSize != localSize) {
                {
                    std::lock_guard<std::mutex> lock(g_update_mtx);
                    g_update_download_url = downloadUrl;
                    g_update_tag_name = tagName;
                    g_update_remote_size = remoteSize;
                }
                g_update_state.store(static_cast<int>(AppUpdateState::Available));
                MyOverlayMenu::SyncUpdateButton();

                std::wstring msg = L"Update found!";
                if (!tagName.empty()) {
                    msg = L"Update found (" + Utf8ToWide(tagName) + L")! Click \"Confirm Update\" to install.";
                }
                else {
                    msg = L"Update found! Click \"Confirm Update\" to install.";
                }
                PostTrayNotification(L"Spotify Overlay Update", msg);
            }
            else {
                g_update_state.store(static_cast<int>(AppUpdateState::Idle));
                MyOverlayMenu::SyncUpdateButton();
                if (!silentIfUpToDate) {
                    PostTrayNotification(L"Spotify Overlay", L"You are already using the latest version.");
                }
            }
        }
        catch (...) {
            g_update_state.store(static_cast<int>(AppUpdateState::Idle));
            MyOverlayMenu::SyncUpdateButton();
            if (!silentIfUpToDate) {
                PostTrayNotification(L"Update Check Failed", L"An error occurred while checking for updates.");
            }
        }
    }).detach();
}

static void ConfirmAndApplyUpdateAsync() {
    int expected = static_cast<int>(AppUpdateState::Available);
    if (!g_update_state.compare_exchange_strong(expected, static_cast<int>(AppUpdateState::Updating))) {
        return;
    }
    MyOverlayMenu::SyncUpdateButton();

    std::thread([]() {
        auto failBackToAvailable = [](const std::wstring& reason) {
            g_update_state.store(static_cast<int>(AppUpdateState::Available));
            MyOverlayMenu::SyncUpdateButton();
            PostTrayNotification(L"Update Failed", reason);
        };

        try {
            std::string url;
            uint64_t expectedSize = 0;
            {
                std::lock_guard<std::mutex> lock(g_update_mtx);
                url = g_update_download_url;
                expectedSize = g_update_remote_size;
            }

            std::wstring exePath = GetCurrentExePathW();
            if (exePath.empty() || url.empty()) {
                failBackToAvailable(L"Invalid executable path or download URL.");
                return;
            }

            std::wstring newPath = exePath + L".new";
            std::wstring oldPath = exePath + L".old";
            SetFileAttributesW(newPath.c_str(), FILE_ATTRIBUTE_NORMAL);
            DeleteFileW(newPath.c_str());

            std::ofstream ofs(newPath, std::ios::binary | std::ios::trunc);
            if (!ofs.is_open()) {
                failBackToAvailable(L"Could not write update file to app folder.");
                return;
            }
            SetFileAttributesW(newPath.c_str(), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY);

            auto fileWriteCb = [](void* ptr, size_t size, size_t nmemb, void* userdata) -> size_t {
                auto* stream = static_cast<std::ofstream*>(userdata);
                size_t total = size * nmemb;
                stream->write(static_cast<const char*>(ptr), static_cast<std::streamsize>(total));
                return stream->good() ? total : 0;
            };

            CURL* curl = curl_easy_init();
            CURLcode res = CURLE_FAILED_INIT;
            long code = 0;
            if (curl) {
                curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
                curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
                curl_easy_setopt(curl, CURLOPT_USERAGENT, "SpotifyOverlayUpdater/1.0");
                curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
                curl_easy_setopt(curl, CURLOPT_TIMEOUT, 180L);
                curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
                curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
                curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
                curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, static_cast<size_t(*)(void*, size_t, size_t, void*)>(fileWriteCb));
                curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ofs);

                res = curl_easy_perform(curl);
                curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
                curl_easy_cleanup(curl);
            }
            ofs.flush();
            ofs.close();

            uint64_t dlSize = GetLocalFileSize64(newPath);
            bool validPe = false;
            if (res == CURLE_OK && code == 200 && dlSize >= 65536 && (expectedSize == 0 || dlSize == expectedSize)) {
                std::ifstream chk(newPath, std::ios::binary);
                char mz[2]{};
                if (chk.read(mz, 2) && mz[0] == 'M' && mz[1] == 'Z') {
                    validPe = true;
                }
            }

            if (!validPe) {
                DeleteFileW(newPath.c_str());
                failBackToAvailable(L"Downloaded file verification failed. Please try again.");
                return;
            }

            SetFileAttributesW(oldPath.c_str(), FILE_ATTRIBUTE_NORMAL);
            DeleteFileW(oldPath.c_str());
            if (!MoveFileExW(exePath.c_str(), oldPath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
                oldPath = exePath + L"." + std::to_wstring(GetCurrentProcessId()) + L".old";
                if (!MoveFileExW(exePath.c_str(), oldPath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
                    DeleteFileW(newPath.c_str());
                    failBackToAvailable(L"Could not replace running Spotify_Overlay.exe.");
                    return;
                }
            }
            SetFileAttributesW(oldPath.c_str(), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY);

            if (!MoveFileExW(newPath.c_str(), exePath.c_str(), MOVEFILE_REPLACE_EXISTING)) {

                SetFileAttributesW(oldPath.c_str(), FILE_ATTRIBUTE_NORMAL);
                MoveFileExW(oldPath.c_str(), exePath.c_str(), MOVEFILE_REPLACE_EXISTING);
                DeleteFileW(newPath.c_str());
                failBackToAvailable(L"Could not move new Spotify_Overlay.exe into place.");
                return;
            }
            SetFileAttributesW(exePath.c_str(), FILE_ATTRIBUTE_NORMAL);

            MoveFileExW(oldPath.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);

            std::wstring exeDir = exePath;
            size_t slashPos = exeDir.find_last_of(L"\\/");
            if (slashPos != std::wstring::npos) exeDir = exeDir.substr(0, slashPos);

            STARTUPINFOW si{};
            si.cb = sizeof(si);
            PROCESS_INFORMATION pi{};
            ReleaseSingleInstanceMutex();
            if (CreateProcessW(exePath.c_str(), nullptr, nullptr, nullptr, FALSE, 0, nullptr, exeDir.c_str(), &si, &pi)) {
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                MyOverlayMenu::CloseMenu();
                g_fast_update_exit.store(true);
                g_is_exiting = true;
            }
            else {
                AcquireSingleInstanceMutex();
                failBackToAvailable(L"Updated successfully, but failed to restart automatically.");
            }
        }
        catch (...) {
            failBackToAvailable(L"An unexpected error occurred during update.");
        }
    }).detach();
}

void ShowCustomMenu(HWND hParent, int mouseX, int mouseY) {
    if (MyOverlayMenu::s_isOpen.load()) {
        MyOverlayMenu::CloseMenu();
        return;
    }

    MyOverlayMenu::EnsureThreadStarted();
    if (MyOverlayMenu::s_shuttingDown.load()) return;

    constexpr int menuW = 220;
    bool isModern = (::g_uiStyle == 0);
    int effGlow = ::GetEffectiveGlowQuality();
    int visibleRows = 20
        + (isModern ? 1 : 0)
        + (::g_multi_accent_color ? 1 : 0)
        + ((::g_enable_blur && isModern) ? 1 : 0)
        + (effGlow >= 2 ? 3 : 0)
        + (::g_color_trans_mode == 2 ? 1 : 0)
        + (::g_uiStyle != 1 ? 2 : 0);
    POINT mousePt = { mouseX, mouseY };
    HMONITOR hMon = MonitorFromPoint(mousePt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = { sizeof(MONITORINFO) };
    RECT workArea = { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
    if (GetMonitorInfo(hMon, &mi)) workArea = mi.rcWork;

    int workH = std::max(260, static_cast<int>(workArea.bottom - workArea.top) - 24);
    int maxMenuH = std::min(720, workH);
    int initH = std::min(maxMenuH, 20 + 24 + visibleRows * 33 - 5);

    int posX = std::clamp(mouseX - menuW / 2, (int)workArea.left + 8, (int)workArea.right - menuW - 8);
    int desiredBottom = std::min((int)workArea.bottom - 8, mouseY - 4);
    if (desiredBottom - initH < workArea.top + 8) {
        desiredBottom = std::min((int)workArea.bottom - 8, (int)workArea.top + initH + 8);
    }
    int posY = std::max((int)workArea.top + 8, desiredBottom - initH);

    int accR = 29, accG = 185, accB = 84;
    bool isDark = true;
    bool multiEnabled = false;
    float multiRot = ::g_multi_accent_rotation;
    std::vector<D2D1_COLOR_F> multiColors;
    {
        std::lock_guard<std::mutex> lock(MyOverlayMenu::s_mtx);
        accR = std::clamp(static_cast<int>(std::round(MyOverlayMenu::s_accentColor.r * 255.0f)), 0, 255);
        accG = std::clamp(static_cast<int>(std::round(MyOverlayMenu::s_accentColor.g * 255.0f)), 0, 255);
        accB = std::clamp(static_cast<int>(std::round(MyOverlayMenu::s_accentColor.b * 255.0f)), 0, 255);
        isDark = ((MyOverlayMenu::s_bgColor.r + MyOverlayMenu::s_bgColor.g + MyOverlayMenu::s_bgColor.b) / 3.0f) < 0.5f;
        multiEnabled = MyOverlayMenu::s_multiEnabled;
        multiRot = MyOverlayMenu::s_multiRot;
        multiColors = MyOverlayMenu::s_multiColors;
        MyOverlayMenu::s_sentAccR = accR;
        MyOverlayMenu::s_sentAccG = accG;
        MyOverlayMenu::s_sentAccB = accB;
        MyOverlayMenu::s_sentDark = isDark;
        MyOverlayMenu::s_sentMultiEnabled = multiEnabled;
        MyOverlayMenu::s_sentMultiRot = multiRot;
        MyOverlayMenu::s_sentMultiColors = multiColors;
    }

    MyOverlayMenu::s_isOpen.store(true);
    MyOverlayMenu::PostUiTask([hParent, posX, posY, initH, maxMenuH, desiredBottom, accR, accG, accB, isDark, multiEnabled, multiRot, multiColors]() {
        using PiyoGui::Json;
        MyOverlayMenu::s_hParent = hParent;

        if (MyOverlayMenu::s_win) {
            if (MyOverlayMenu::s_win->hwnd) {
                SetWindowLongPtrW(MyOverlayMenu::s_win->hwnd, GWLP_USERDATA, 0);
                DestroyWindow(MyOverlayMenu::s_win->hwnd);
                MyOverlayMenu::s_win->hwnd = nullptr;
            }
            MyOverlayMenu::s_win.reset();
        }

        Json create = Json::object();
        create["id"] = "spotify_menu";
        create["title"] = "";
        create["showHeader"] = false;
        create["showCloseButton"] = false;
        create["autoHeight"] = true;
        create["compact"] = true;
        create["accentBorder"] = true;
        create["bottomAccentWash"] = false;
        create["anchorBottom"] = true;
        create["anchorBottomY"] = static_cast<float>(desiredBottom);
        create["width"] = static_cast<float>(menuW);
        create["height"] = static_cast<float>(initH);
        create["maxHeight"] = static_cast<float>(maxMenuH);
        create["x"] = static_cast<float>(posX);
        create["y"] = static_cast<float>(posY);
        create["cornerRadius"] = 10.0f;
        create["cardInset"] = 10.0f;
        create["padding"] = 10.0f;
        create["itemGap"] = 5.0f;
        create["darkMode"] = isDark;
        create["bgAlpha"] = 0.95f;
        create["accent"] = Json(Json::Array{ accR, accG, accB });
        create["multiAccentEnabled"] = multiEnabled;
        create["multiAccentRotation"] = multiRot;
        {
            Json::Array mArr;
            for (const auto& c : multiColors) {
                int cr = std::clamp(static_cast<int>(std::round(c.r * 255.0f)), 0, 255);
                int cg = std::clamp(static_cast<int>(std::round(c.g * 255.0f)), 0, 255);
                int cb = std::clamp(static_cast<int>(std::round(c.b * 255.0f)), 0, 255);
                mArr.emplace_back(Json(Json::Array{ cr, cg, cb }));
            }
            create["multiAccents"] = Json(std::move(mArr));
        }
        create["blur"] = false;
        create["glowQuality"] = ::g_glow_quality;
        create["glowSaturation"] = ::g_glow_saturation;
        create["glowSize"] = ::g_glow_size;
        create["bgTriangles"] = false;
        create["clickParticles"] = false;
        create["physicsMotion"] = ::g_physics_motion;
        create["topmost"] = true;
        create["draggable"] = false;
        create["closeOnBlur"] = true;
        create["closeAction"] = "destroy";
        create["visible"] = true;

        auto win = MyOverlayMenu::s_renderer.createWindow(0, create, GetModuleHandleW(nullptr), MyOverlayMenu::MenuWndProc);
        if (!win) {
            MyOverlayMenu::s_isOpen.store(false);
            return;
        }
        MyOverlayMenu::s_win = win;

        auto addToggle = [&](const std::string& id, const std::string& label, bool val, bool enabled = true, bool vis = true) {
            Json w = Json::object();
            w["id"] = id; w["widget"] = "toggle"; w["label"] = label; w["value"] = val; w["enabled"] = enabled; w["visible"] = vis;
            MyOverlayMenu::s_renderer.applyWidgetSet(*win, w);
        };
        auto addDropdown = [&](const std::string& id, const std::string& label, std::initializer_list<const char*> opts, int idx, bool vis = true, bool multiSelect = false, bool enabled = true) {
            Json w = Json::object();
            w["id"] = id; w["widget"] = "dropdown"; w["label"] = label; w["value"] = idx; w["visible"] = vis; w["multiSelect"] = multiSelect; w["enabled"] = enabled;
            Json::Array arr;
            for (const char* o : opts) arr.emplace_back(std::string(o));
            w["options"] = Json(std::move(arr));
            MyOverlayMenu::s_renderer.applyWidgetSet(*win, w);
            };
        auto addSlider = [&](const std::string& id, const std::string& label, float val, float mn, float mx, float step, const std::string& unit, bool vis) {
            Json w = Json::object();
            w["id"] = id; w["widget"] = "slider"; w["label"] = label; w["value"] = val;
            w["min"] = mn; w["max"] = mx; w["step"] = step; w["unit"] = unit;
            w["rollingNumbers"] = true; w["visible"] = vis;
            MyOverlayMenu::s_renderer.applyWidgetSet(*win, w);
        };
        auto addButton = [&](const std::string& id, const std::string& label, const std::string& style, bool enabled = true) {
            Json w = Json::object();
            w["id"] = id; w["widget"] = "button"; w["label"] = label; w["style"] = style; w["enabled"] = enabled;
            MyOverlayMenu::s_renderer.applyWidgetSet(*win, w);
        };

        bool modern = (::g_uiStyle == 0);
        addToggle("show_lyrics", "Show Lyrics", ::g_show_lyrics);
        addToggle("use_accent", "Accent Color", ::g_use_accent_color);
        addToggle("multi_accent", "Multi Accent Color", ::g_multi_accent_color);
        addSlider("multi_accent_rot", "Accent Rotation", std::round(::g_multi_accent_rotation), 0.0f, 360.0f, 1.0f, "°", ::g_multi_accent_color);
        addToggle("move_mode", "Move Mode", ::g_move_mode);
        addToggle("hide_pause", "Hide on Pause", ::g_hide_on_pause);
        addToggle("blur", modern ? "Blur" : "Blur (Modern Only)", ::g_enable_blur && modern, modern);
        addSlider("blur_strength", "Blur Strength", std::round(::g_blur_strength * 100.0f), 1.0f, 100.0f, 1.0f, "%", ::g_enable_blur && modern);
        addToggle("physics_motion", "Physics Motion", ::g_physics_motion);
        addToggle("album_motion", "Album Motion", ::g_album_motion);
        addSlider("anim_speed", "Anim Speed", std::round(::g_anim_speed * 100.0f), 0.0f, 100.0f, 1.0f, "%", true);

        addDropdown("lyrics_mode", "Lyrics Mode", { "2D Mode", "3D Mode" }, ::g_is_3d_lyrics ? 1 : 0);
        addDropdown("ui_style", "UI Style", { "Modern", "Clean", "Retro" }, ::g_uiStyle);
        addDropdown("api_mode", "API Mode", { "No Use API", "Spotify API", "Both API" }, ::g_api_mode);
        addDropdown("glow_mode", "Glow Mode", { "Default", "Fixed Sweep", "Line Sweep" }, ::g_lyrics_glow_mode);
        int effGlow = ::GetEffectiveGlowQuality();
        bool isClean = (::g_uiStyle == 1);
        addDropdown("glow_quality", "Glow Quality", { "Off", "Default Glow", "Simulation Glow", "OFX Glow" }, effGlow, true, false, !isClean);
        addSlider("glow_saturation", "Saturation", std::round(::g_glow_saturation * 100.0f), 0.0f, 100.0f, 1.0f, "%", effGlow >= 2);
        addSlider("glow_size", "Glow Size", std::round(::g_glow_size * 100.0f), 0.0f, 100.0f, 1.0f, "%", effGlow >= 2);
        addDropdown("object_glow", "Object Glow", { "Off", "Album", "Song Name", "Artist", "Time" }, ::g_object_glow_mask, effGlow >= 2, true);
        addDropdown("color_trans", "Color Trans", { "Default", "Radial", "Direction" }, ::g_color_trans_mode);
        addDropdown("album_blur", "Album Blur", { "Accent Color", "Static", "Off" }, ::g_album_blur, modern);

        addSlider("rotation", "Rotation", std::round(::g_color_trans_rotation), 0.0f, 360.0f, 1.0f, "°", ::g_color_trans_mode == 2);
        addSlider("bg_alpha", "BG Opacity", std::round(::g_bg_alpha * 100.0f), 5.0f, 100.0f, 1.0f, "%", ::g_uiStyle != 1);
        addSlider("album_alpha", "Album Opacity", std::round(::g_album_alpha * 100.0f), 5.0f, 100.0f, 1.0f, "%", ::g_uiStyle != 1);

        addButton("lyrics_mgr", LyricsManager::IsOpen() ? "Close Lyrics List" : "Lyrics List", "default");
        addButton("reset_pos", "Reset Position", "default");
        {
            int st = ::g_update_state.load();
            std::string updLabel = "Check Update";
            std::string updStyle = "default";
            bool updEnabled = true;
            if (st == static_cast<int>(AppUpdateState::Checking)) { updLabel = "Checking..."; updEnabled = false; }
            else if (st == static_cast<int>(AppUpdateState::Available)) { updLabel = "Confirm Update"; updStyle = "accent"; }
            else if (st == static_cast<int>(AppUpdateState::Updating)) { updLabel = "Updating..."; updStyle = "accent"; updEnabled = false; }
            addButton("check_update", updLabel, updStyle, updEnabled);
        }
        addButton("reset_ids", "Reset IDs", "warning");
        addButton("exit_app", "Exit App", "danger");

        MyOverlayMenu::SyncConditionalRowsOnUi();
    });
}
SceneState g_currentScene;

struct LyricGlowCacheItem {
    std::wstring trackName;
    std::wstring text;
    BYTE gr, gg, gb;
    Microsoft::WRL::ComPtr<ID2D1BitmapRenderTarget> pBmpRT;
    Microsoft::WRL::ComPtr<ID2D1Bitmap> pBitmap;
};

static std::vector<std::shared_ptr<LyricGlowCacheItem>> s_glowCaches;
static BYTE s_lastTargetR = 0, s_lastTargetG = 0, s_lastTargetB = 0;

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_NCHITTEST: {
        if (g_app_state == STATE_RUNNING && !g_move_mode) {
            return HTTRANSPARENT;
        }
        LRESULT hit = DefWindowProc(hwnd, msg, wParam, lParam);
        if (hit == HTCLIENT && g_app_state != STATE_RUNNING) {
            POINT pt; pt.x = GET_X_LPARAM(lParam); pt.y = GET_Y_LPARAM(lParam); ScreenToClient(hwnd, &pt);

            if (pt.x >= 18 && pt.x <= (OVERLAY_W - 16) && pt.y >= 62 && pt.y <= 97) return HTCLIENT;
            return HTCAPTION;
        }
        return hit;
    }
    case WM_LBUTTONDOWN:
        if (g_app_state == STATE_INPUT_ID || g_app_state == STATE_INPUT_SECRET) {
            SetForegroundWindow(hwnd);
            SetFocus(hwnd);
            POINT pt; GetCursorPos(&pt); ScreenToClient(hwnd, &pt);

            if (pt.x >= 262 && pt.x <= 322 && pt.y >= 62 && pt.y <= 97) {
                SendMessage(hwnd, WM_KEYDOWN, VK_RETURN, 0);
                return 0;
            }

            if (pt.x >= 328 && pt.x <= 384 && pt.y >= 62 && pt.y <= 97) {
                g_api_mode = 0; SaveConfig();
                g_app_state = STATE_RUNNING; g_error_message = ""; g_input_buffer = "";
                return 0;
            }
        }
        if (g_move_mode) { g_is_attracted = true; SetCapture(hwnd); }
        break;
    case WM_LBUTTONUP:
        if (g_is_attracted) {
            g_is_attracted = false; ReleaseCapture();
            OutputDebugStringW(L"[SpotifyOverlay] Window Drag Stopped\n");
            SaveConfig();
        }
        break;
    case WM_EXITSIZEMOVE: {
        RECT rc; GetWindowRect(hwnd, &rc);
        g_pos_x = (float)rc.left; g_pos_y = (float)rc.top; g_target_x = g_pos_x; g_target_y = g_pos_y;
        SaveConfig();
        break;
    }
    case WM_KEYDOWN:
        if (g_app_state == STATE_INPUT_ID || g_app_state == STATE_INPUT_SECRET) {
            if (wParam == VK_BACK && !g_input_buffer.empty()) g_input_buffer.pop_back();
            else if (wParam == 'V' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                if (OpenClipboard(hwnd)) {
                    HANDLE hData = GetClipboardData(CF_TEXT);
                    if (hData) {
                        char* pszText = static_cast<char*>(GlobalLock(hData));
                        if (pszText) {
                            for (char* p = pszText; *p != '\0'; ++p) {
                                if (*p != '\r' && *p != '\n' && *p != ' ' && *p != '\t') {
                                    g_input_buffer += *p;
                                }
                            }
                        }
                        GlobalUnlock(hData);
                    }
                    CloseClipboard();
                }
            }
            else if (wParam == VK_RETURN) {
                if (g_input_buffer.empty()) {
                    g_error_message = "Please enter a value or click Skip.";
                }
                else if (g_app_state == STATE_INPUT_ID) {
                    CLIENT_ID = g_input_buffer; g_input_buffer = ""; g_app_state = STATE_INPUT_SECRET; g_error_message = "";
                }
                else if (g_app_state == STATE_INPUT_SECRET) {
                    CLIENT_SECRET = g_input_buffer; g_input_buffer = ""; SaveConfig(); g_app_state = STATE_RUNNING; g_error_message = "Connecting...";
                }
            }
        }
        break;
    case WM_CHAR:
        if (g_app_state == STATE_INPUT_ID || g_app_state == STATE_INPUT_SECRET) {
            if (wParam >= 32 && wParam <= 126) g_input_buffer += static_cast<char>(wParam);
        }
        break;
    case WM_TRAYICON:
        if (lParam == WM_RBUTTONUP) { POINT pt; GetCursorPos(&pt); ShowCustomMenu(hwnd, pt.x, pt.y); }
        break;
    case WM_APP_PREMIUM_REQUIRED:
    {
        NOTIFYICONDATA nidNotify = { 0 };
        nidNotify.cbSize = sizeof(NOTIFYICONDATA);
        nidNotify.hWnd = hwnd;
        nidNotify.uID = 1;
        nidNotify.uFlags = NIF_INFO;
        nidNotify.dwInfoFlags = NIIF_INFO;
        wcscpy_s(nidNotify.szInfoTitle, L"Spotify Premium Required");
        wcscpy_s(nidNotify.szInfo, L"If you plan to use either the API or the Spotify API, please subscribe to Spotify Premium.");
        Shell_NotifyIcon(NIM_MODIFY, &nidNotify);
        MyOverlayMenu::SyncApiMode(0);
        return 0;
    }
    case WM_APP_ALREADY_RUNNING:
    {
        NOTIFYICONDATA nidNotify = { 0 };
        nidNotify.cbSize = sizeof(NOTIFYICONDATA);
        nidNotify.hWnd = hwnd;
        nidNotify.uID = 1;
        nidNotify.uFlags = NIF_INFO;
        nidNotify.dwInfoFlags = NIIF_INFO;
        wcscpy_s(nidNotify.szInfoTitle, L"Spotify Overlay");
        wcscpy_s(nidNotify.szInfo, L"Spotify Overlay is already running.");
        Shell_NotifyIcon(NIM_MODIFY, &nidNotify);
        return 0;
    }
    case WM_APP_TRAY_NOTIFY:
    {
        std::pair<std::wstring, std::wstring> item;
        bool hasItem = false;
        {
            std::lock_guard<std::mutex> lock(g_tray_notify_mtx);
            if (!g_tray_notify_queue.empty()) {
                item = std::move(g_tray_notify_queue.front());
                g_tray_notify_queue.pop_front();
                hasItem = true;
            }
        }
        if (hasItem && !item.second.empty()) {
            NOTIFYICONDATA nidNotify = { 0 };
            nidNotify.cbSize = sizeof(NOTIFYICONDATA);
            nidNotify.hWnd = hwnd;
            nidNotify.uID = 1;
            nidNotify.uFlags = NIF_INFO;
            nidNotify.dwInfoFlags = NIIF_INFO;
            wcsncpy_s(nidNotify.szInfoTitle, item.first.c_str(), _TRUNCATE);
            wcsncpy_s(nidNotify.szInfo, item.second.c_str(), _TRUNCATE);
            Shell_NotifyIcon(NIM_MODIFY, &nidNotify);
        }
        return 0;
    }

    case WM_COMMAND:
        if (LOWORD(wParam) == ID_TRAY_TOGGLE_SHOW_LYRICS) {
            g_show_lyrics = !g_show_lyrics; SaveConfig();
            if (g_show_lyrics) {
                std::string track_name, all_artists;
                {
                    std::lock_guard<std::mutex> lock(g_spotify_overlay_state.mtx);
                    track_name = g_spotify_overlay_state.current_track.track_name;
                    all_artists = g_spotify_overlay_state.current_track.artist_name;
                }
                if (IsValidLyricsTrackName(track_name)) {
                    {
                        std::lock_guard<std::mutex> dlock(g_lyrics_dispatch_mtx);
                        g_last_dispatched_lyrics_req_id = -1;
                    }
                    std::wstring safeArtist = SanitizeFileName(Utf8ToWide(all_artists));
                    std::wstring safeTrack = SanitizeFileName(Utf8ToWide(track_name));
                    std::wstring filePath = g_lyrics_dir + L"\\" + safeArtist + L" - " + safeTrack + L".lrc";
                    std::wstring noApiFilePath = g_lyrics_dir + L"\\NoAPI_" + safeArtist + L" - " + safeTrack + L".lrc";
                    if (GetFileAttributesW(noApiFilePath.c_str()) != INVALID_FILE_ATTRIBUTES) filePath = noApiFilePath;

                    std::ifstream ifs(filePath, std::ios::binary);
                    if (ifs.is_open()) {
                        std::string lrcText((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
                        ifs.close();
                        LyricsData localData; ParseLrc(lrcText, localData, track_name);
                        std::lock_guard<std::mutex> lrc_lock(g_lyrics_mtx);
                        g_current_lyrics = localData;
                        g_is_fetching_lyrics = false;
                        g_needs_lyrics_fetch = true;
                        g_lyrics_fetch_silent = true;
                        g_lyrics_fetch_has_cache = localData.has_lyrics;
                    }
                    else {
                        bool is_unknown = IsTrackInUnknownsFile(track_name, all_artists);
                        std::lock_guard<std::mutex> lrc_lock(g_lyrics_mtx);
                        g_current_lyrics.has_lyrics = false; g_current_lyrics.lines.clear();
                        if (!is_unknown) {
                            g_is_fetching_lyrics = true;
                            g_needs_lyrics_fetch = true;
                            g_lyrics_fetch_silent = false;
                            g_lyrics_fetch_has_cache = false;
                        }
                        else {
                            g_is_fetching_lyrics = false;
                            g_needs_lyrics_fetch = true;
                            g_lyrics_fetch_silent = true;
                            g_lyrics_fetch_has_cache = false;
                        }
                    }
                }
            }
        }
        else if (LOWORD(wParam) == ID_TRAY_RESET_IDS) {
            CLIENT_ID = "";
            CLIENT_SECRET = "";
            g_refresh_token = "";
            DeleteFileW(g_token_file.c_str());
            SaveConfig();

            g_app_state = STATE_INPUT_ID;
            g_input_buffer = "";
            g_error_message = "IDs reset. Enter new Client ID.";

            ShellExecuteW(NULL, L"open", L"https://developer.spotify.com/dashboard", NULL, NULL, SW_SHOWNORMAL);
        }
        else if (LOWORD(wParam) == ID_TRAY_TOGGLE_LYRICS_MGR) { LyricsManager::ToggleWindow(); }
        else if (LOWORD(wParam) == ID_TRAY_TOGGLE_LYRICS) { g_is_3d_lyrics = !g_is_3d_lyrics; SaveConfig(); }
        else if (LOWORD(wParam) == ID_TRAY_TOGGLE_MOVE_MODE) {
            g_move_mode = !g_move_mode; LONG exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
            if (g_move_mode) { SetWindowLong(hwnd, GWL_EXSTYLE, exStyle & ~WS_EX_TRANSPARENT); }
            else { g_is_attracted = false; ReleaseCapture(); SetWindowLong(hwnd, GWL_EXSTYLE, exStyle | WS_EX_TRANSPARENT); }
            SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED);
            HideFromTaskbarForObs(hwnd);
        }
        else if (LOWORD(wParam) == ID_TRAY_TOGGLE_HIDE_PAUSE) {
            g_hide_on_pause = !g_hide_on_pause;
            SaveConfig();

            s_lastTargetR = s_lastTargetG = s_lastTargetB = 0;
            s_glowCaches.clear();
            RecalculateCurrentArtColorAsync();
        }
        else if (LOWORD(wParam) == ID_TRAY_RESET_POS) {
            g_pos_x = (float)g_init_pos_x; g_pos_y = (float)g_init_pos_y; g_target_x = (float)g_init_pos_x; g_target_y = (float)g_init_pos_y; g_is_moving = false;
            SetWindowPos(hwnd, HWND_TOPMOST, g_init_pos_x, g_init_pos_y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
            SaveConfig();
        }
        else if (LOWORD(wParam) == ID_TRAY_CHECK_UPDATE) {
            int st = g_update_state.load();
            if (st == static_cast<int>(AppUpdateState::Idle)) {
                CheckForUpdateAsync();
            }
            else if (st == static_cast<int>(AppUpdateState::Available)) {
                ConfirmAndApplyUpdateAsync();
            }
        }
        else if (LOWORD(wParam) == ID_TRAY_EXIT) { g_is_exiting = true; }
        else if (LOWORD(wParam) == ID_TRAY_TOGGLE_USE_ACCENT) {
            g_use_accent_color = !g_use_accent_color; SaveConfig();

            s_lastTargetR = s_lastTargetG = s_lastTargetB = 0;
            s_glowCaches.clear();
            RecalculateCurrentArtColorAsync();
        }
        else if (LOWORD(wParam) == ID_TRAY_TOGGLE_BLUR) {
            if (g_uiStyle == 0) {
                g_enable_blur = !g_enable_blur;
                SaveConfig();
            }
        }
        break;
    case WM_DESTROY:
        Shell_NotifyIcon(NIM_DELETE, &nid); PostQuitMessage(0); return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

void CreateTrayIcon(HWND hwnd) {
    nid.cbSize = sizeof(NOTIFYICONDATA); nid.hWnd = hwnd; nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; nid.uCallbackMessage = WM_TRAYICON;
    nid.hIcon = LoadIcon(GetModuleHandle(NULL), MAKEINTRESOURCE(IDI_ICON1));
    wcscpy_s(nid.szTip, L"Spotify Overlay");
    Shell_NotifyIcon(NIM_ADD, &nid);
}

void ShowFirstRunNotification(HWND hwnd) {
    NOTIFYICONDATA nidNotify = { 0 }; nidNotify.cbSize = sizeof(NOTIFYICONDATA); nidNotify.hWnd = hwnd; nidNotify.uID = 1;
    nidNotify.uFlags = NIF_INFO; nidNotify.dwInfoFlags = NIIF_INFO;
    wcscpy_s(nidNotify.szInfoTitle, L"Spotify App Required");
    wcscpy_s(nidNotify.szInfo, L"please create an app at:\nhttps://developer.spotify.com/dashboard");
    Shell_NotifyIcon(NIM_MODIFY, &nidNotify);

    ShellExecuteW(NULL, L"open", L"https://developer.spotify.com/dashboard", NULL, NULL, SW_SHOWNORMAL);
}

struct FrameData {
    int currentOverlayH;
    float exactOverlayH = 120.0f;
    int progress_ms;
    int duration_ms;
    bool hasLyrics;
    bool isFetching;
    float extensionRatio;
    float lyricsChangeProgress;
    bool isEcoDraw;
    std::vector<LyricDrawInfo> list2D;
    std::vector<LyricDrawInfo> list3D;
};

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    if (!AcquireSingleInstanceMutex()) {
        HWND hExisting = FindWindowW(L"SpotifyModernOverlay", nullptr);
        if (hExisting) {
            PostMessageW(hExisting, WM_APP_ALREADY_RUNNING, 0, 0);
        }
        return 0;
    }
    struct SingleInstanceGuard {
        ~SingleInstanceGuard() { ReleaseSingleInstanceMutex(); }
    } singleInstanceGuard;

    curl_global_init(CURL_GLOBAL_ALL);
    struct ComScopeGuard {
        HRESULT hr;
        ComScopeGuard() : hr(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)) {}
        ~ComScopeGuard() { if (SUCCEEDED(hr)) CoUninitialize(); }
    } comScopeGuard;

    struct GdiplusScopeGuard {
        ULONG_PTR token = 0;
        bool active = false;
        GdiplusScopeGuard() {
            GdiplusStartupInput input;
            active = (GdiplusStartup(&token, &input, nullptr) == Gdiplus::Ok);
        }
        ~GdiplusScopeGuard() {
            g_is_exiting = true;
            for (int i = 0; i < 100 && g_active_gdiplus_workers.load() > 0; ++i) {
                Sleep(5);
            }
            {
                std::lock_guard<std::mutex> artLock(g_art_mtx);
                g_prepared_art.reset();
                g_latest_raw_bitmap.reset();
            }
            if (active && g_active_gdiplus_workers.load() == 0) {
                ::GdiplusShutdown(token);
            }
        }
    } gdiplusScopeGuard;

    timeBeginPeriod(1);
    InitPaths();
    CleanupOldUpdateFilesAsync();
    LoadConfig();

    SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    SetProcessPriorityBoost(GetCurrentProcess(), FALSE);
    {
        PROCESS_POWER_THROTTLING_STATE ppts{};
        ppts.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
        ppts.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED | 0x4;
        ppts.StateMask = 0;
        SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &ppts, sizeof(ppts));
    }
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    DWORD mmcssTaskIndex = 0;
    HANDLE hMmTask = AvSetMmThreadCharacteristicsW(L"Games", &mmcssTaskIndex);

    PrivateFontCollection collTrack;  collTrack.AddFontFile(FontFileName);
    PrivateFontCollection collNormal; collNormal.AddFontFile(NormalFontFileName);
    PrivateFontCollection collNum;    collNum.AddFontFile(NumberFontFileName);
    PrivateFontCollection collEng;    collEng.AddFontFile(EnglishFontFileName);

    auto GetFamilyFromColl = [](PrivateFontCollection& coll) -> std::unique_ptr<FontFamily> {
        int count = coll.GetFamilyCount();
        if (count > 0) {
            std::vector<FontFamily> families(count); int numFound = 0;
            coll.GetFamilies(count, families.data(), &numFound);
            if (numFound > 0) return std::unique_ptr<FontFamily>(families[0].Clone());
        }
        return std::make_unique<FontFamily>(L"Segoe UI");
        };

    std::unique_ptr<FontFamily> famTrack = GetFamilyFromColl(collTrack);
    std::unique_ptr<FontFamily> famNormal = GetFamilyFromColl(collNormal);
    std::unique_ptr<FontFamily> famNum = GetFamilyFromColl(collNum);
    std::unique_ptr<FontFamily> famEng = GetFamilyFromColl(collEng);

    WNDCLASS wc = { 0 }; wc.lpfnWndProc = WndProc; wc.hInstance = hInstance; wc.lpszClassName = L"SpotifyModernOverlay"; RegisterClass(&wc);

    int screenW = GetSystemMetrics(SM_CXSCREEN); int screenH = GetSystemMetrics(SM_CYSCREEN);
    int overlayW = OVERLAY_W; int overlayH = OVERLAY_H;
    int posX = screenW - overlayW - OVERLAY_MARGIN; int posY = (screenH - overlayH) / 2;

    HWND hwnd = CreateWindowEx(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        L"SpotifyModernOverlay", L"Spotify Overlay", WS_POPUP, posX, posY, overlayW, overlayH, nullptr, nullptr, hInstance, nullptr);
    g_main_hwnd.store(hwnd);

    WNDCLASSW wcObs{};
    wcObs.lpfnWndProc = DefWindowProcW;
    wcObs.hInstance = hInstance;
    wcObs.lpszClassName = L"SpotifyModernOverlayObs";
    RegisterClassW(&wcObs);

    POINT ptObsPos = GetSafeObsMirrorPos();
    HWND hwndObs = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE,
        L"SpotifyModernOverlayObs", L"Spotify Overlay", WS_POPUP,
        ptObsPos.x, ptObsPos.y, overlayW, overlayH, nullptr, nullptr, hInstance, nullptr);
    if (hwndObs) {
        SetWindowDisplayAffinity(hwndObs, 0x00000000);
        SetWindowPos(hwndObs, HWND_BOTTOM, ptObsPos.x, ptObsPos.y, overlayW, overlayH, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        HideFromTaskbarForObs(hwndObs);
    }

    if (g_saved_pos_x != -9999 && g_saved_pos_y != -9999) {
        g_pos_x = (float)g_saved_pos_x; g_pos_y = (float)g_saved_pos_y;
        SetWindowPos(hwnd, HWND_TOPMOST, g_saved_pos_x, g_saved_pos_y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
    }
    else {
        g_pos_x = (float)posX; g_pos_y = (float)posY;
    }
    g_init_pos_x = posX; g_init_pos_y = posY;
    g_target_x = g_pos_x; g_target_y = g_pos_y;
    LyricsManager::Initialize(hInstance, hwnd, g_lyrics_dir);

    ShowWindow(hwnd, SW_SHOW);
    CreateTrayIcon(hwnd);
    CheckForUpdateAsync(true);
    MyOverlayMenu::InitClientAsync();

    LoadRefreshToken();
#if USE_MOCK_MODE == 0
    if (g_api_mode != 0 && (CLIENT_ID.empty() || CLIENT_SECRET.empty() || g_refresh_token.empty())) {
        ShowFirstRunNotification(hwnd);
    }
#endif

    std::thread bgWorker(SpotifyTrackerThread); bgWorker.detach();
#if USE_MOCK_MODE == 0
    std::thread gsmtcWorker(GsmtcMonitorThread); gsmtcWorker.detach();
#endif

    Animation smoothProgress; smoothProgress.setImmediate(0.0f); smoothProgress.speed = 0.08f;
    Animation albumScaleAnim; albumScaleAnim.setImmediate(1.0f); albumScaleAnim.speed = 0.02f;
    Animation albumRevealAnim; albumRevealAnim.setImmediate(g_album_motion ? 0.0f : 1.0f); albumRevealAnim.speed = 0.085f;
    Animation textScaleAnim;  textScaleAnim.setImmediate(1.0f);  textScaleAnim.speed = 0.02f;
    Animation textAlphaAnim;  textAlphaAnim.setImmediate(1.0f);  textAlphaAnim.speed = 0.02f;
    Animation progressBarAnim;progressBarAnim.setImmediate(0.0f);progressBarAnim.speed = 0.015f;
    Animation overlayHeightAnim; overlayHeightAnim.setImmediate((float)OVERLAY_H); overlayHeightAnim.speed = 0.08f;
    Animation lyricsScrollAnim;  lyricsScrollAnim.setImmediate(0.0f); lyricsScrollAnim.speed = 0.04f;
    Animation fetchOutAnim; fetchOutAnim.setImmediate(1.0f); fetchOutAnim.speed = 0.06f;
    Animation modeAnim; modeAnim.setImmediate(g_is_3d_lyrics ? 1.0f : 0.0f); modeAnim.speed = 0.08f;
    Animation oldAlbumAlpha; oldAlbumAlpha.setImmediate(0.0f);
    Animation lyricsChangeAnim; lyricsChangeAnim.setImmediate(1.0f); lyricsChangeAnim.speed = 0.04f;
    Animation oldLyricsAlphaAnim; oldLyricsAlphaAnim.setImmediate(0.0f); oldLyricsAlphaAnim.speed = 0.04f;
    Animation colorTransAnim; colorTransAnim.setImmediate(1.0f); colorTransAnim.speed = 0.025f;
    Animation albumBlurAccentAnim; albumBlurAccentAnim.setImmediate(g_album_blur == 0 ? 1.0f : 0.0f); albumBlurAccentAnim.speed = 0.08f;
    Animation albumBlurStaticAnim; albumBlurStaticAnim.setImmediate(g_album_blur == 1 ? 1.0f : 0.0f); albumBlurStaticAnim.speed = 0.08f;
    Animation multiAccentBlendAnim; multiAccentBlendAnim.setImmediate(0.0f); multiAccentBlendAnim.speed = 0.08f;

    std::vector<LrcLine> g_old_lyrics_lines;
    float g_old_lyrics_scroll = 0.0f;
    bool g_old_lyrics_has = false;
    bool g_old_lyrics_is_3d = false;
    Color g_old_txt_color(255, 255, 255), g_old_acc_color(29, 185, 84);
    std::wstring g_old_track_name = L"";

    RollingTimeRenderer progressTimer; RollingTimeRenderer durationTimer; RollingTimeRenderer sysClockTimer;
    SmoothColor accentColorAnim; accentColorAnim.setImmediate(29, 185, 84);
    SmoothColor multiAccentAnims[MAX_MULTI_ACCENT_COLORS];
    for (int i = 0; i < MAX_MULTI_ACCENT_COLORS; ++i) multiAccentAnims[i].setImmediate(29, 185, 84);
    int multiAccentCount = 1;
    int oldMultiAccentCount = 1;
    bool oldMultiAccentActive = false;
    bool wasMultiAccentWanted = false;
    float multiAccentGradPhase = 0.0f;
    SmoothColor bgColorAnim;     bgColorAnim.setImmediate(15, 15, 15);
    SmoothColor textColorAnim;  textColorAnim.setTarget(255, 255, 255);
    SmoothColor blurColorAnim;  blurColorAnim.setImmediate(255, 255, 255);
    float targetBrightness = 0.3f;

    RollingTextRenderer trackRoll; RollingTextRenderer artistRoll;
    std::shared_ptr<Gdiplus::Bitmap> g_album_art = nullptr;
    std::shared_ptr<Gdiplus::Bitmap> g_old_album_art = nullptr;
    bool g_has_valid_album_art = false;
    bool g_art_state_initialized = false;
    bool g_album_motion_shrinking = false;
    float g_album_shrink_elapsed = 0.0f;
    std::shared_ptr<PreparedAlbumArt> g_staged_album_art = nullptr;
    std::string g_last_displayed_art_url = "";
    std::string g_displayed_art_track_key = "";
    uint64_t g_rtGeneration = 1;

    const int TARGET_FPS = 120; const double MS_PER_FRAME = 1000.0 / TARGET_FPS;
    AppState lastState = STATE_INIT;
    MSG msg;

    struct CalcDcGuard {
        HDC hdc;
        CalcDcGuard() : hdc(CreateCompatibleDC(nullptr)) {}
        ~CalcDcGuard() { if (hdc) DeleteDC(hdc); }
    } calcDcGuard;
    Graphics calcGraphics(calcDcGuard.hdc);
    Font calcLyricsFont(famNormal.get(), 16.0f, FontStyleBold, UnitPixel);

    static constexpr AccentRgb kRainbowPalette[MAX_MULTI_ACCENT_COLORS] = {
        { 255,  65, 105 },
        { 255, 175,  45 },
        { 125, 240,  75 },
        {  45, 220, 255 },
        {  95, 115, 255 },
        { 225,  75, 255 }
    };
    std::vector<AccentRgb> savedAlbumPalette = { { 29, 185, 84 } };
    bool wasRainbowActive = false;

    auto IsRainbowAccentActive = [&]() -> bool {
        return (g_art_state_initialized && !g_has_valid_album_art) || (!g_use_accent_color && g_multi_accent_color);
        };

    auto IsMultiAccentWanted = [&]() -> bool {
        return IsRainbowAccentActive() || (g_multi_accent_color && g_use_accent_color && (multiAccentCount > 1));
        };

    auto ComputeCardHorizontalBounds = [&](float& outLeft, float& outRight) {

        outLeft = 0.0f;
        outRight = (float)OVERLAY_W;
        };

    auto UpdateScene = [&](FrameData& frame, float dt) {
        float targetMode = g_is_3d_lyrics ? 1.0f : 0.0f;
        if (modeAnim.target != targetMode) modeAnim.set(targetMode);
        modeAnim.updateSpring(dt, 125.0f, 7.6f, g_physics_motion);

        frame.progress_ms = 0;
        frame.duration_ms = 100000;

        std::shared_ptr<PreparedAlbumArt> newArt = nullptr;
        {
            std::lock_guard<std::mutex> art_lock(g_art_mtx);
            if (g_prepared_art) {
                newArt = g_prepared_art;
                g_prepared_art = nullptr;
            }
        }

        static BYTE s_prevArtThumb[16 * 16 * 3]{};
        static bool s_hasPrevArtThumb = false;
        static BYTE s_prevArtAccR = 240, s_prevArtAccG = 240, s_prevArtAccB = 240;
        static float s_prevArtBright = 0.3f;
        static std::string s_last_colored_track_key = "";
        static bool s_last_colored_was_empty = true;

        auto ApplyArtColors = [&](const std::shared_ptr<PreparedAlbumArt>& art, bool forceColorUpdate = false) {
            if (!art) return;
            bool needColorUpdate = forceColorUpdate || art->force_recalc || art->track_key.empty() ||
                (s_last_colored_track_key == "__STARTUP_CACHE__") ||
                (s_last_colored_was_empty && !art->is_empty_art) ||
                (art->track_key != s_last_colored_track_key);
            if (needColorUpdate) {
                s_last_colored_track_key = art->track_key;
                s_last_colored_was_empty = art->is_empty_art;

                BYTE r = art->r, g = art->g, b = art->b;
                float bright = art->brightness;
                targetBrightness = bright;

                BYTE nextBg = (bright >= 0.68f) ? 240 : 15;
                BYTE nextTxt = (bright >= 0.68f) ? 40 : 250;
                BYTE nextBlur = (bright >= 0.68f) ? 0 : 255;

                std::vector<AccentRgb> pal = art->multi_accents;
                if (pal.empty()) pal.push_back({ r, g, b });
                savedAlbumPalette = pal;

                bool rainbowNow = IsRainbowAccentActive();
                if (rainbowNow) {
                    pal.assign(std::begin(kRainbowPalette), std::end(kRainbowPalette));
                }
                int newPalCount = std::clamp(static_cast<int>(pal.size()), 1, MAX_MULTI_ACCENT_COLORS);

                bool palChanged = (newPalCount != multiAccentCount);
                for (int i = 0; !palChanged && i < newPalCount; ++i) {
                    if (multiAccentAnims[i].willChange(pal[i].r, pal[i].g, pal[i].b)) palChanged = true;
                }
                bool nextMultiWanted = rainbowNow || (g_multi_accent_color && g_use_accent_color && (newPalCount > 1));
                bool multiModeChanged = (nextMultiWanted != wasMultiAccentWanted);

                if (accentColorAnim.willChange(r, g, b) || bgColorAnim.willChange(nextBg, nextBg, nextBg) || palChanged || multiModeChanged) {
                    accentColorAnim.snapshot();
                    for (int i = 0; i < MAX_MULTI_ACCENT_COLORS; ++i) multiAccentAnims[i].snapshot();
                    oldMultiAccentCount = multiAccentCount;
                    oldMultiAccentActive = wasMultiAccentWanted;
                    bgColorAnim.snapshot();
                    textColorAnim.snapshot();
                    blurColorAnim.snapshot();
                    colorTransAnim.setImmediate(0.0f);
                    colorTransAnim.set(1.0f);
                }
                accentColorAnim.setTarget(r, g, b);
                multiAccentCount = newPalCount;
                for (int i = 0; i < MAX_MULTI_ACCENT_COLORS; ++i) {
                    const auto& col = pal[i % newPalCount];
                    multiAccentAnims[i].setTarget(col.r, col.g, col.b);
                }
                wasRainbowActive = rainbowNow;
                wasMultiAccentWanted = nextMultiWanted;
                bgColorAnim.setTarget(nextBg, nextBg, nextBg);
                textColorAnim.setTarget(nextTxt, nextTxt, nextTxt);
                blurColorAnim.setTarget(nextBlur, nextBlur, nextBlur);
            }
        };

        auto ApplyValidAlbumArt = [&](const std::shared_ptr<PreparedAlbumArt>& art, bool isSimilarArt) {
            if (!art || !art->bitmap) return;

            if (art->force_recalc) {
                ApplyArtColors(art, true);
                return;
            }

            bool wasUninitialized = !g_art_state_initialized;
            bool revealingFromHidden = (!g_has_valid_album_art || albumRevealAnim.current <= 0.15f);
            if (revealingFromHidden) {
                g_old_album_art = nullptr;
                oldAlbumAlpha.setImmediate(0.0f);
                albumScaleAnim.setImmediate(1.0f);
            }
            else if (g_album_art && g_album_art != art->bitmap) {
                g_old_album_art = g_album_art;
                oldAlbumAlpha.setImmediate(1.0f); oldAlbumAlpha.set(0.0f);

                if (!isSimilarArt) {
                    albumScaleAnim.setImmediate(0.9f); albumScaleAnim.set(1.0f);
                }
            }
            else if (!g_album_art) {
                albumScaleAnim.setImmediate(0.9f); albumScaleAnim.set(1.0f);
            }

            g_album_art = art->bitmap;
            g_has_valid_album_art = true;
            g_art_state_initialized = true;
            g_album_motion_shrinking = false;
            g_album_shrink_elapsed = 0.0f;
            g_displayed_art_track_key = art->track_key;
            if (g_album_motion) albumRevealAnim.set(1.0f);
            else albumRevealAnim.setImmediate(1.0f);

            {
                std::lock_guard<std::mutex> stLock(g_spotify_overlay_state.mtx);
                g_last_displayed_art_url = g_spotify_overlay_state.current_track.image_url;
            }

            if (art->hasThumb) {
                memcpy(s_prevArtThumb, art->thumbRgb, sizeof(s_prevArtThumb));
                s_hasPrevArtThumb = true;
            }
            s_prevArtAccR = art->r;
            s_prevArtAccG = art->g;
            s_prevArtAccB = art->b;
            s_prevArtBright = art->brightness;

            ApplyArtColors(art, !isSimilarArt || wasUninitialized);
        };

        {
            std::lock_guard<std::mutex> lock(g_spotify_overlay_state.mtx);
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - g_spotify_overlay_state.last_update).count();
            frame.progress_ms = g_spotify_overlay_state.is_playing ? g_spotify_overlay_state.progress_ms + elapsed : g_spotify_overlay_state.progress_ms;
            frame.duration_ms = g_spotify_overlay_state.duration_ms > 0 ? g_spotify_overlay_state.duration_ms : 100000;

            frame.progress_ms = std::min(frame.progress_ms, frame.duration_ms);

            if (g_spotify_overlay_state.track_changed) {
                static std::string s_prev_track_name = "";
                bool is_minor_update = false;

                auto toLower = [](std::string s) { std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); }); return s; };
                std::string lt1 = toLower(s_prev_track_name);
                std::string lt2 = toLower(g_spotify_overlay_state.current_track.track_name);
                if (!lt1.empty() && !lt2.empty() && (lt1.find(lt2) != std::string::npos || lt2.find(lt1) != std::string::npos)) {
                    is_minor_update = true;
                }
                s_prev_track_name = g_spotify_overlay_state.current_track.track_name;

                trackRoll.setText(Utf8ToWide(g_spotify_overlay_state.current_track.track_name));
                artistRoll.setText(Utf8ToWide(g_spotify_overlay_state.current_track.artist_name));

                if (!is_minor_update) {
                    progressBarAnim.set(0.0f);
                    lyricsScrollAnim.setImmediate(0.0f);

                    if (g_album_motion && g_art_state_initialized) {
                        const std::string& nextUrl = g_spotify_overlay_state.current_track.image_url;
                        const std::string& nextTrackKey = g_spotify_overlay_state.current_track.track_name;
                        bool sameKnownUrl = (!nextUrl.empty() && nextUrl == g_last_displayed_art_url && g_has_valid_album_art);
                        bool alreadyDisplayedTrack = (!nextTrackKey.empty() && nextTrackKey == g_displayed_art_track_key && g_has_valid_album_art);
                        if (!sameKnownUrl && !alreadyDisplayedTrack) {
                            g_album_motion_shrinking = true;
                            g_album_shrink_elapsed = 0.0f;
                            g_staged_album_art = nullptr;
                            albumRevealAnim.set(0.0f);
                        }
                    }

                    bool fetchingNow = false;
                    {
                        std::lock_guard<std::mutex> lrc_lock(g_lyrics_mtx);
                        fetchingNow = g_is_fetching_lyrics;
                    }
                    fetchOutAnim.setImmediate(fetchingNow ? 0.0f : 1.0f);
                }
                g_spotify_overlay_state.track_changed = false;
            }
        }

        if (newArt) {
            if (newArt->is_empty_art || !newArt->bitmap) {

                g_staged_album_art = nullptr;
                g_album_motion_shrinking = false;
                g_album_shrink_elapsed = 0.0f;
                g_has_valid_album_art = false;
                g_art_state_initialized = true;
                g_last_displayed_art_url.clear();
                g_displayed_art_track_key.clear();
                s_hasPrevArtThumb = false;
                if (g_album_motion) albumRevealAnim.set(0.0f);
                else {
                    albumRevealAnim.setImmediate(0.0f);
                    g_album_art.reset();
                    g_old_album_art.reset();
                }
                ApplyArtColors(newArt);
            }
            else {
                bool isSimilarArt = newArt->force_recalc || (g_has_valid_album_art && g_album_art && g_album_art == newArt->bitmap);
                if (!isSimilarArt && g_has_valid_album_art && s_hasPrevArtThumb && newArt->hasThumb) {
                    isSimilarArt = IsAlbumArtSimilar(
                        s_prevArtThumb, s_prevArtAccR, s_prevArtAccG, s_prevArtAccB, s_prevArtBright,
                        newArt->thumbRgb, newArt->r, newArt->g, newArt->b, newArt->brightness);
                }

                std::string curTrackNow;
                {
                    std::lock_guard<std::mutex> stLock(g_spotify_overlay_state.mtx);
                    curTrackNow = g_spotify_overlay_state.current_track.track_name;
                }
                bool isForCurrentTrack = newArt->track_key.empty() ||
                    (newArt->track_key == "__STARTUP_CACHE__") ||
                    (newArt->track_key == curTrackNow);

                if (!isForCurrentTrack) {

                }
                else if (!newArt->force_recalc && g_has_valid_album_art && !newArt->track_key.empty() && newArt->track_key == g_displayed_art_track_key) {

                    if (g_album_motion && g_album_motion_shrinking) {
                        g_staged_album_art = nullptr;
                        g_album_motion_shrinking = false;
                        g_album_shrink_elapsed = 0.0f;
                        albumRevealAnim.set(1.0f);
                    }
                }
                else if (!newArt->force_recalc && g_album_motion && g_album_motion_shrinking) {
                    if (isSimilarArt) {

                        g_staged_album_art = nullptr;
                        g_album_motion_shrinking = false;
                        g_album_shrink_elapsed = 0.0f;
                        albumRevealAnim.set(1.0f);
                        ApplyArtColors(newArt, false);
                    }
                    else {

                        g_staged_album_art = newArt;
                    }
                }
                else if (!newArt->force_recalc && g_album_motion && !albumRevealAnim.isSettled() && albumRevealAnim.current > 0.03f) {

                    if (isSimilarArt) {
                        g_displayed_art_track_key = newArt->track_key;
                        ApplyArtColors(newArt, false);
                    }
                    else {
                        g_album_motion_shrinking = true;
                        g_album_shrink_elapsed = 0.0f;
                        g_staged_album_art = newArt;
                        albumRevealAnim.set(0.0f);
                    }
                }
                else {
                    g_staged_album_art = nullptr;
                    ApplyValidAlbumArt(newArt, isSimilarArt);
                }
            }
        }

        std::vector<LrcLine> currentLines;
        {
            std::lock_guard<std::mutex> lock(g_lyrics_mtx);
            frame.hasLyrics = g_current_lyrics.has_lyrics && g_show_lyrics;
            if (frame.hasLyrics) currentLines = g_current_lyrics.lines;
            frame.isFetching = g_is_fetching_lyrics && g_show_lyrics;
        }

        if (frame.isFetching) fetchOutAnim.setImmediate(0.0f);
        else if (fetchOutAnim.target == 0.0f) fetchOutAnim.set(1.0f);
        fetchOutAnim.update(dt);

        float targetH = (float)OVERLAY_H;
        if (g_show_lyrics) {
            if (frame.hasLyrics) targetH = (float)OVERLAY_H + 100.0f;
            else if (frame.isFetching || fetchOutAnim.current < 0.99f) targetH = (float)OVERLAY_H + 35.0f;
        }
        overlayHeightAnim.set(targetH);

        bool useHeightPhysics = g_physics_motion && (targetH > (float)OVERLAY_H);
        overlayHeightAnim.updateSpring(dt, 130.0f, 7.8f, useHeightPhysics);
        if (overlayHeightAnim.current < (float)OVERLAY_H) {
            overlayHeightAnim.current = (float)OVERLAY_H;
            if (overlayHeightAnim.velocity < 0.0f) overlayHeightAnim.velocity = 0.0f;
        }
        frame.exactOverlayH = std::max((float)OVERLAY_H, overlayHeightAnim.current);
        frame.currentOverlayH = std::max(OVERLAY_H, static_cast<int>(std::ceil(frame.exactOverlayH)));

        int currentLrcIndex = 0;
        if (frame.hasLyrics && !currentLines.empty()) {
            for (int i = 0; i < (int)currentLines.size(); ++i) {
                if (frame.progress_ms >= currentLines[i].time_ms) currentLrcIndex = i;
                else break;
            }
        }

        static std::string lastRawTrackName = "";
        static std::wstring cachedTrackNameW = L"";
        std::string rawTrackName;
        {
            std::lock_guard<std::mutex> spot_lock(g_spotify_overlay_state.mtx);
            rawTrackName = g_spotify_overlay_state.current_track.track_name;
        }
        if (rawTrackName != lastRawTrackName) {
            cachedTrackNameW = Utf8ToWide(rawTrackName);
            lastRawTrackName = rawTrackName;
        }
        std::wstring currentTrackName = cachedTrackNameW;
        static std::wstring lastTrackName = L"";

        bool rainbowNowFrame = IsRainbowAccentActive();
        bool rainbowToggled = (rainbowNowFrame != wasRainbowActive);
        if (rainbowToggled) {
            wasRainbowActive = rainbowNowFrame;
            for (int i = 0; i < MAX_MULTI_ACCENT_COLORS; ++i) multiAccentAnims[i].snapshot();
            oldMultiAccentCount = multiAccentCount;
            if (rainbowNowFrame) {
                multiAccentCount = MAX_MULTI_ACCENT_COLORS;
                for (int i = 0; i < MAX_MULTI_ACCENT_COLORS; ++i) {
                    multiAccentAnims[i].setTarget(kRainbowPalette[i].r, kRainbowPalette[i].g, kRainbowPalette[i].b);
                }
            }
            else {
                int cnt = std::clamp(static_cast<int>(savedAlbumPalette.size()), 1, MAX_MULTI_ACCENT_COLORS);
                multiAccentCount = cnt;
                for (int i = 0; i < MAX_MULTI_ACCENT_COLORS; ++i) {
                    const auto& col = savedAlbumPalette[i % cnt];
                    multiAccentAnims[i].setTarget(col.r, col.g, col.b);
                }
            }
        }

        bool multiWantedNow = IsMultiAccentWanted();
        if (multiWantedNow != wasMultiAccentWanted || rainbowToggled) {
            if (!rainbowToggled) {
                for (int i = 0; i < MAX_MULTI_ACCENT_COLORS; ++i) multiAccentAnims[i].snapshot();
                oldMultiAccentCount = multiAccentCount;
            }
            accentColorAnim.snapshot();
            oldMultiAccentActive = wasMultiAccentWanted;
            bgColorAnim.snapshot();
            textColorAnim.snapshot();
            blurColorAnim.snapshot();
            colorTransAnim.setImmediate(0.0f);
            colorTransAnim.set(1.0f);
            wasMultiAccentWanted = multiWantedNow;
        }

        float targetMultiBlend = multiWantedNow ? 1.0f : 0.0f;
        if (multiAccentBlendAnim.target != targetMultiBlend) multiAccentBlendAnim.set(targetMultiBlend);
        multiAccentBlendAnim.update(dt);

        accentColorAnim.update(dt);
        for (int i = 0; i < MAX_MULTI_ACCENT_COLORS; ++i) multiAccentAnims[i].update(dt);
        multiAccentGradPhase += 65.0f * dt;
        if (multiAccentGradPhase > 100000.0f) multiAccentGradPhase = std::fmod(multiAccentGradPhase, 10000.0f);
        bgColorAnim.update(dt);
        textColorAnim.update(dt);
        blurColorAnim.update(dt);
        colorTransAnim.update(dt);
        float targetBlurAcc = (g_uiStyle == 0 && g_album_blur == 0) ? 1.0f : 0.0f;
        float targetBlurStatic = (g_uiStyle == 0 && g_album_blur == 1) ? 1.0f : 0.0f;
        if (albumBlurAccentAnim.target != targetBlurAcc) albumBlurAccentAnim.set(targetBlurAcc);
        if (albumBlurStaticAnim.target != targetBlurStatic) albumBlurStaticAnim.set(targetBlurStatic);
        albumBlurAccentAnim.update(dt);
        albumBlurStaticAnim.update(dt);

        Gdiplus::Color txt = textColorAnim.getColor();
        Gdiplus::Color acc = accentColorAnim.getColor();
        Gdiplus::Color bg = bgColorAnim.getColor();

        BYTE tgtR = static_cast<BYTE>(accentColorAnim.tr);
        BYTE tgtG = static_cast<BYTE>(accentColorAnim.tg);
        BYTE tgtB = static_cast<BYTE>(accentColorAnim.tb);

        D2D1_COLOR_F themeBg = D2D1::ColorF(bg.GetR() / 255.0f, bg.GetG() / 255.0f, bg.GetB() / 255.0f, 0.95f);
        D2D1_COLOR_F themeTxt = D2D1::ColorF(txt.GetR() / 255.0f, txt.GetG() / 255.0f, txt.GetB() / 255.0f, 1.0f);
        D2D1_COLOR_F themeAcc = D2D1::ColorF(acc.GetR() / 255.0f, acc.GetG() / 255.0f, acc.GetB() / 255.0f, 1.0f);
        LyricsManager::UpdateTheme(themeBg, themeTxt, themeAcc);
        MyOverlayMenu::UpdateTheme(themeBg, themeTxt, themeAcc);

        {
            bool multiOn = rainbowNowFrame || (g_multi_accent_color && g_use_accent_color && (multiAccentCount > 1));
            int cnt = std::clamp(multiAccentCount, 1, MAX_MULTI_ACCENT_COLORS);
            std::vector<D2D1_COLOR_F> curMultiCols;
            curMultiCols.reserve((size_t)cnt);
            for (int i = 0; i < cnt; ++i) {
                Gdiplus::Color mc = multiAccentAnims[i].getColor();
                curMultiCols.push_back(D2D1::ColorF(mc.GetR() / 255.0f, mc.GetG() / 255.0f, mc.GetB() / 255.0f, 1.0f));
            }
            LyricsManager::UpdateMultiAccent(multiOn, g_multi_accent_rotation, curMultiCols);
            LyricsManager::UpdateGlowSettings(g_glow_quality, g_glow_saturation);
            MyOverlayMenu::UpdateMultiAccent(multiOn, g_multi_accent_rotation, curMultiCols);
        }

        static std::vector<LrcLine> lastFrameLines;
        static float lastFrameScroll = 0.0f;
        static bool lastFrameHasLyrics = false;
        static bool lastFrameIs3D = false;
        static Gdiplus::Color lastFrameTxtColor(255, 255, 255), lastFrameAccColor(29, 185, 84);

        static bool lastShowLyrics = true;
        if (g_show_lyrics != lastShowLyrics) {
            if (!g_show_lyrics) {
                if (lastFrameHasLyrics && !lastFrameLines.empty()) {
                    g_old_lyrics_lines = lastFrameLines;
                    g_old_lyrics_scroll = lastFrameScroll;
                    g_old_lyrics_has = true;
                    g_old_lyrics_is_3d = lastFrameIs3D;
                    g_old_txt_color = lastFrameTxtColor;
                    g_old_acc_color = lastFrameAccColor;
                    g_old_track_name = lastTrackName;
                    oldLyricsAlphaAnim.setImmediate(1.0f);
                    oldLyricsAlphaAnim.set(0.0f);
                }
            }
            lastShowLyrics = g_show_lyrics;
        }

        if (currentTrackName != lastTrackName) {
            if (lastFrameHasLyrics && !lastFrameLines.empty()) {
                g_old_lyrics_lines = lastFrameLines;
                g_old_lyrics_scroll = lastFrameScroll;
                g_old_lyrics_has = true;
                g_old_lyrics_is_3d = lastFrameIs3D;
                g_old_txt_color = lastFrameTxtColor;
                g_old_acc_color = lastFrameAccColor;
                g_old_track_name = lastTrackName;
                oldLyricsAlphaAnim.setImmediate(1.0f);
                oldLyricsAlphaAnim.set(0.0f);
            }
            else {
                g_old_lyrics_has = false;
                oldLyricsAlphaAnim.setImmediate(0.0f);
            }

            lyricsChangeAnim.setImmediate(0.0f);
            lyricsChangeAnim.set(1.0f);
            lyricsScrollAnim.setImmediate((float)currentLrcIndex);
            lastTrackName = currentTrackName;
        }
        else {
            lyricsScrollAnim.set((float)currentLrcIndex);
        }

        lyricsScrollAnim.updateSpring(dt, 120.0f, 7.2f, g_physics_motion); oldLyricsAlphaAnim.update(dt); lyricsChangeAnim.update(dt);
        frame.lyricsChangeProgress = lyricsChangeAnim.current;
        albumScaleAnim.updateSpring(dt, 135.0f, 7.4f, g_physics_motion); textScaleAnim.updateSpring(dt, 135.0f, 7.4f, g_physics_motion); textAlphaAnim.update(dt); oldAlbumAlpha.update(dt);

        if (g_album_motion) {
            bool useAlbumRevealPhysics = g_physics_motion && (albumRevealAnim.target > 0.5f);
            albumRevealAnim.updateSpring(dt, 130.0f, 7.6f, useAlbumRevealPhysics);
            if (albumRevealAnim.current < 0.0f) {
                albumRevealAnim.current = 0.0f;
                if (albumRevealAnim.velocity < 0.0f) albumRevealAnim.velocity = 0.0f;
            }
            if (g_album_motion_shrinking) {
                g_album_shrink_elapsed += dt;
                if (!g_staged_album_art && g_album_shrink_elapsed > 3.5f && g_has_valid_album_art && g_album_art) {
                    g_album_motion_shrinking = false;
                    g_album_shrink_elapsed = 0.0f;
                    albumRevealAnim.set(1.0f);
                }
            }
            if (g_staged_album_art && albumRevealAnim.current <= 0.03f) {
                auto staged = g_staged_album_art;
                g_staged_album_art = nullptr;
                g_album_motion_shrinking = false;
                g_album_shrink_elapsed = 0.0f;
                ApplyValidAlbumArt(staged, false);
            }
        }
        else {
            if (g_staged_album_art) {
                auto staged = g_staged_album_art;
                g_staged_album_art = nullptr;
                g_album_motion_shrinking = false;
                ApplyValidAlbumArt(staged, false);
            }
            g_album_motion_shrinking = false;
            albumRevealAnim.setImmediate((!g_art_state_initialized || g_has_valid_album_art) ? 1.0f : 0.0f);
        }
        if (!g_has_valid_album_art && !g_staged_album_art && albumRevealAnim.current <= 0.005f) {
            g_album_art.reset();
            g_old_album_art.reset();
            g_staged_album_art.reset();
        }

        smoothProgress.set((float)frame.progress_ms);
        smoothProgress.update(dt);
        int displayProgressMs = (int)smoothProgress.current;

        float targetPct = std::clamp((float)displayProgressMs / (float)frame.duration_ms, 0.0f, 1.0f);
        progressBarAnim.set(targetPct); progressBarAnim.update(dt);

        progressTimer.update(displayProgressMs / 1000, dt);
        durationTimer.update(frame.duration_ms / 1000, dt);

        auto now = std::chrono::system_clock::now(); auto in_time_t = std::chrono::system_clock::to_time_t(now);
        struct tm sys_tm; localtime_s(&sys_tm, &in_time_t);
        sysClockTimer.update(sys_tm.tm_hour * 60 + sys_tm.tm_min, dt);

        trackRoll.update(dt); artistRoll.update(dt);

        if (g_app_state == STATE_RUNNING) {
            if (g_is_attracted) {
                POINT mousePt; GetCursorPos(&mousePt);
                float t_x = (float)(mousePt.x - overlayW / 2);
                float t_y = (float)(mousePt.y - frame.currentOverlayH / 2);

                HMONITOR hMonitor = MonitorFromPoint(mousePt, MONITOR_DEFAULTTONEAREST);
                MONITORINFO mi = { sizeof(MONITORINFO) };
                if (GetMonitorInfo(hMonitor, &mi)) {
                    if (t_x < mi.rcWork.left) t_x = (float)mi.rcWork.left;
                    if (t_x + overlayW > mi.rcWork.right) t_x = (float)(mi.rcWork.right - overlayW);
                    if (t_y < mi.rcWork.top) t_y = (float)mi.rcWork.top;
                    if (t_y + frame.currentOverlayH > mi.rcWork.bottom) t_y = (float)(mi.rcWork.bottom - frame.currentOverlayH);
                }
                g_target_x = t_x; g_target_y = t_y; g_is_moving = true;
            }

            static float s_posVx = 0.0f, s_posVy = 0.0f;
            if (g_is_moving) {
                if (g_physics_motion) {
                    float rem = std::clamp(dt, 0.0001f, 0.05f);
                    while (rem > 0.0001f) {
                        float step = std::min(rem, 0.004f);
                        s_posVx += (-130.0f * (g_pos_x - g_target_x) - 7.8f * s_posVx) * step;
                        s_posVy += (-130.0f * (g_pos_y - g_target_y) - 7.8f * s_posVy) * step;
                        g_pos_x += s_posVx * step;
                        g_pos_y += s_posVy * step;
                        rem -= step;
                    }
                    if (!g_is_attracted &&
                        std::abs(g_target_x - g_pos_x) < 0.5f && std::abs(g_target_y - g_pos_y) < 0.5f &&
                        std::abs(s_posVx) < 1.0f && std::abs(s_posVy) < 1.0f) {
                        g_pos_x = g_target_x; g_pos_y = g_target_y; s_posVx = 0.0f; s_posVy = 0.0f; g_is_moving = false; SaveConfig();
                    }
                }
                else {
                    s_posVx = 0.0f; s_posVy = 0.0f;
                    float factor = 1.0f - std::exp(-0.07f * 60.0f * dt);
                    g_pos_x += (g_target_x - g_pos_x) * factor;
                    g_pos_y += (g_target_y - g_pos_y) * factor;

                    if (std::abs(g_target_x - g_pos_x) < 0.5f && std::abs(g_target_y - g_pos_y) < 0.5f) {
                        g_pos_x = g_target_x; g_pos_y = g_target_y; g_is_moving = false; SaveConfig();
                    }
                }
            }
            else {
                s_posVx = 0.0f; s_posVy = 0.0f;
            }
        }

        bool isLyricsActive = frame.hasLyrics || (g_old_lyrics_has && oldLyricsAlphaAnim.current > 0.01f);
        float maxTargetAddH = isLyricsActive ? 100.0f : 35.0f;
        float extensionHeight = (float)frame.currentOverlayH - (float)OVERLAY_H;
        frame.extensionRatio = std::clamp(extensionHeight / maxTargetAddH, 0.0f, 1.0f);

        frame.list2D.clear(); frame.list3D.clear();

        float targetSweepStart = 0.0f;
        float targetSweepEnd = 1.0f;

        if (s_render_glow_mode != 0 && frame.hasLyrics && !currentLines.empty()) {
            int i = currentLrcIndex;
            int lineStartMs = currentLines[i].time_ms;
            int lineNextMs = (i + 1 < (int)currentLines.size()) ? currentLines[i + 1].time_ms : (lineStartMs + 4000);
            int lineDuration = std::max(400, lineNextMs - lineStartMs);
            int elapsedLineMs = std::max(0, frame.progress_ms - lineStartMs);
            float lineProgress = std::clamp((float)elapsedLineMs / (float)lineDuration, 0.0f, 1.0f);

            if (s_render_glow_mode == 1) {
                float inFixedDuration = 1000.0f;
                float tIn = std::clamp((float)elapsedLineMs / inFixedDuration, 0.0f, 1.0f);
                targetSweepEnd = EaseOut(tIn);
                targetSweepStart = (lineProgress < 0.85f) ? 0.0f : EaseIn((lineProgress - 0.85f) / 0.15f);
            }
            else if (s_render_glow_mode == 2) {
                if (lineProgress <= 0.20f) {
                    targetSweepEnd = EaseOutQuint(lineProgress / 0.20f);
                    targetSweepStart = 0.0f;
                }
                else if (lineProgress >= 0.50f) {
                    targetSweepEnd = 1.0f;
                    targetSweepStart = EaseIn((lineProgress - 0.50f) / 0.50f);
                }
                else {
                    targetSweepEnd = 1.0f;
                    targetSweepStart = 0.0f;
                }
            }
            if (targetSweepStart >= targetSweepEnd) targetSweepStart = targetSweepEnd;
        }

        float globalTargetStart = (float)currentLrcIndex + targetSweepStart;
        float globalTargetEnd = (float)currentLrcIndex + targetSweepEnd;

        if (rawTrackName != s_lastSweepTrack || currentLines.empty()) {
            s_globalSweepStart = globalTargetStart;
            s_globalSweepEnd = globalTargetEnd;
            s_lastSweepTrack = rawTrackName;
        }
        else {
            float sweepFactor = 1.0f - std::exp(-0.12f * 60.0f * dt);
            s_globalSweepStart += (globalTargetStart - s_globalSweepStart) * sweepFactor;
            s_globalSweepEnd += (globalTargetEnd - s_globalSweepEnd) * sweepFactor;
        }

        if (s_render_glow_mode != g_lyrics_glow_mode) {
            bool canSwitch = false;
            if (s_render_glow_mode == 0 || !frame.hasLyrics || currentLines.empty()) {
                canSwitch = true;
            }
            else {
                if (targetSweepEnd >= 0.999f) canSwitch = true;
            }
            if (canSwitch) s_render_glow_mode = g_lyrics_glow_mode;
        }

        if (frame.currentOverlayH > OVERLAY_H + 5) {
            float lyricsAreaY = OVERLAY_H - 2.0f + 5.0f;
            float lyricsAreaH = frame.currentOverlayH - lyricsAreaY - 2.0f;
            float centerY = lyricsAreaY + (lyricsAreaH / 2.0f) + 4.0f;

            if (oldLyricsAlphaAnim.current > 0.01f && g_old_lyrics_has && !g_old_lyrics_lines.empty()) {
                auto generateOldLyricsList = [&](std::vector<LyricDrawInfo>& list, bool is3D) {
                    if (is3D) {
                        float cylinderRadius = lyricsAreaH / 2.0f - 2.0f;
                        float cameraZ = cylinderRadius * 2.8f;
                        for (int i = 0; i < (int)g_old_lyrics_lines.size(); ++i) {
                            float diff = (float)i - g_old_lyrics_scroll; const float PI = 3.14159265f; float theta = diff * (PI / 6.0f);
                            float rotOffset = -(1.0f - oldLyricsAlphaAnim.current) * 1.2f; theta += rotOffset;
                            if (std::abs(theta) >= PI / 2.0f) continue;
                            float y3d = cylinderRadius * std::sin(theta); float z3d = cylinderRadius * std::cos(theta);
                            float distance = cameraZ + cylinderRadius - z3d; float perspectiveScale = cameraZ / distance;
                            float targetY = centerY + (y3d * perspectiveScale); float scaleX = perspectiveScale * 1.0f; float scaleY = scaleX * std::cos(theta);
                            float alpha = std::clamp(((z3d + cylinderRadius) / (cylinderRadius * 2.0f) - 0.5f) / 0.5f, 0.0f, 1.0f);
                            alpha *= oldLyricsAlphaAnim.current; if (alpha <= 0.01f) continue;
                            RectF boundingBox; calcGraphics.MeasureString(g_old_lyrics_lines[i].text.c_str(), -1, &calcLyricsFont, PointF(0, 0), &boundingBox);
                            float textWidth = boundingBox.Width * scaleX; float maxAvailableWidth = (float)overlayW - 120.0f;
                            if (textWidth > maxAvailableWidth) { float shrink = maxAvailableWidth / textWidth; scaleX *= shrink; scaleY *= shrink; }
                            float glowIntensity = std::max(0.0f, (std::cos(theta) - 0.86f) / 0.14f);
                            float coreRatio = 0.7f;
                            BYTE tr = static_cast<BYTE>(std::clamp(255.0f * coreRatio + g_old_acc_color.GetR() * (1.0f - coreRatio), 0.0f, 255.0f));
                            BYTE tg = static_cast<BYTE>(std::clamp(255.0f * coreRatio + g_old_acc_color.GetG() * (1.0f - coreRatio), 0.0f, 255.0f));
                            BYTE tb = static_cast<BYTE>(std::clamp(255.0f * coreRatio + g_old_acc_color.GetB() * (1.0f - coreRatio), 0.0f, 255.0f));
                            BYTE r = static_cast<BYTE>(std::clamp(g_old_txt_color.GetR() * (1.0f - glowIntensity) + tr * glowIntensity, 0.0f, 255.0f));
                            BYTE g_c = static_cast<BYTE>(std::clamp(g_old_txt_color.GetG() * (1.0f - glowIntensity) + tg * glowIntensity, 0.0f, 255.0f));
                            BYTE b = static_cast<BYTE>(std::clamp(g_old_txt_color.GetB() * (1.0f - glowIntensity) + tb * glowIntensity, 0.0f, 255.0f));

                            list.push_back({ g_old_track_name, g_old_lyrics_lines[i].text, targetY, scaleX, scaleY, alpha, z3d, r, g_c, b, g_old_acc_color.GetR(), g_old_acc_color.GetG(), g_old_acc_color.GetB(), glowIntensity, 0.0f, 1.0f });
                        }
                    }
                    else {
                        for (int i = 0; i < (int)g_old_lyrics_lines.size(); ++i) {
                            float diff = (float)i - g_old_lyrics_scroll; if (std::abs(diff) > 2.5f) continue;
                            float targetY = centerY + (diff * 32.0f); float scale = 0.85f + std::max(0.0f, 1.0f - std::abs(diff)) * 0.15f;
                            float exitProgress = 1.0f - oldLyricsAlphaAnim.current; scale *= (1.0f + 0.3f * exitProgress);
                            float alpha = std::clamp(1.0f - std::abs(diff) * 0.5f, 0.0f, 1.0f); alpha *= oldLyricsAlphaAnim.current; if (alpha <= 0.01f) continue;
                            float glowIntensity = std::max(0.0f, 1.0f - std::abs(diff));
                            float coreRatio = 0.7f;
                            BYTE tr = static_cast<BYTE>(std::clamp(255.0f * coreRatio + g_old_acc_color.GetR() * (1.0f - coreRatio), 0.0f, 255.0f));
                            BYTE tg = static_cast<BYTE>(std::clamp(255.0f * coreRatio + g_old_acc_color.GetG() * (1.0f - coreRatio), 0.0f, 255.0f));
                            BYTE tb = static_cast<BYTE>(std::clamp(255.0f * coreRatio + g_old_acc_color.GetB() * (1.0f - coreRatio), 0.0f, 255.0f));
                            BYTE r = static_cast<BYTE>(std::clamp(g_old_txt_color.GetR() * (1.0f - glowIntensity) + tr * glowIntensity, 0.0f, 255.0f));
                            BYTE g_c = static_cast<BYTE>(std::clamp(g_old_txt_color.GetG() * (1.0f - glowIntensity) + tg * glowIntensity, 0.0f, 255.0f));
                            BYTE b = static_cast<BYTE>(std::clamp(g_old_txt_color.GetB() * (1.0f - glowIntensity) + tb * glowIntensity, 0.0f, 255.0f));

                            list.push_back({ g_old_track_name, g_old_lyrics_lines[i].text, targetY, scale, scale, alpha, 0.0f, r, g_c, b, g_old_acc_color.GetR(), g_old_acc_color.GetG(), g_old_acc_color.GetB(), glowIntensity, 0.0f, 1.0f });
                        }
                    }
                    };
                if (modeAnim.current < 0.999f) generateOldLyricsList(frame.list2D, false);
                if (modeAnim.current > 0.001f) generateOldLyricsList(frame.list3D, true);
            }

            if (frame.hasLyrics) {
                auto generateLyricsList = [&](std::vector<LyricDrawInfo>& list, bool is3D) {
                    if (is3D) {
                        float cylinderRadius = lyricsAreaH / 2.0f - 2.0f;
                        float cameraZ = cylinderRadius * 2.8f;
                        for (int i = 0; i < (int)currentLines.size(); ++i) {
                            float diff = (float)i - lyricsScrollAnim.current; const float PI = 3.14159265f; float theta = diff * (PI / 6.0f);
                            float rotOffset = (1.0f - frame.lyricsChangeProgress) * 1.2f; theta += rotOffset;
                            if (std::abs(theta) >= PI / 2.0f) continue;
                            float y3d = cylinderRadius * std::sin(theta); float z3d = cylinderRadius * std::cos(theta);
                            float distance = cameraZ + cylinderRadius - z3d; float perspectiveScale = cameraZ / distance;
                            float targetY = centerY + (y3d * perspectiveScale); float scaleX = perspectiveScale * 1.0f; float scaleY = scaleX * std::cos(theta);
                            float alpha = std::clamp(((z3d + cylinderRadius) / (cylinderRadius * 2.0f) - 0.5f) / 0.5f, 0.0f, 1.0f);
                            alpha *= frame.lyricsChangeProgress; if (alpha <= 0.01f) continue;
                            RectF boundingBox; calcGraphics.MeasureString(currentLines[i].text.c_str(), -1, &calcLyricsFont, PointF(0, 0), &boundingBox);
                            float textWidth = boundingBox.Width * scaleX; float maxAvailableWidth = (float)overlayW - 120.0f;
                            if (textWidth > maxAvailableWidth) { float shrink = maxAvailableWidth / textWidth; scaleX *= shrink; scaleY *= shrink; }
                            float glowIntensity = std::max(0.0f, (std::cos(theta) - 0.86f) / 0.14f);
                            float coreRatio = 0.7f;
                            BYTE tr = static_cast<BYTE>(std::clamp(255.0f * coreRatio + acc.GetR() * (1.0f - coreRatio), 0.0f, 255.0f));
                            BYTE tg = static_cast<BYTE>(std::clamp(255.0f * coreRatio + acc.GetG() * (1.0f - coreRatio), 0.0f, 255.0f));
                            BYTE tb = static_cast<BYTE>(std::clamp(255.0f * coreRatio + acc.GetB() * (1.0f - coreRatio), 0.0f, 255.0f));
                            BYTE r = static_cast<BYTE>(std::clamp(txt.GetR() * (1.0f - glowIntensity) + tr * glowIntensity, 0.0f, 255.0f));
                            BYTE g_c = static_cast<BYTE>(std::clamp(txt.GetG() * (1.0f - glowIntensity) + tg * glowIntensity, 0.0f, 255.0f));
                            BYTE b = static_cast<BYTE>(std::clamp(txt.GetB() * (1.0f - glowIntensity) + tb * glowIntensity, 0.0f, 255.0f));

                            float sweepStart = 0.0f;
                            float sweepEnd = 1.0f;

                            if (s_render_glow_mode != 0) {
                                sweepStart = std::clamp(s_globalSweepStart - (float)i, 0.0f, 1.0f);
                                sweepEnd = std::clamp(s_globalSweepEnd - (float)i, 0.0f, 1.0f);
                                if (sweepStart >= sweepEnd) sweepStart = sweepEnd;
                            }

                            list.push_back({ currentTrackName, currentLines[i].text, targetY, scaleX, scaleY, alpha, z3d, r, g_c, b, tgtR, tgtG, tgtB, glowIntensity, sweepStart, sweepEnd });
                        }
                    }
                    else {
                        for (int i = 0; i < (int)currentLines.size(); ++i) {
                            float diff = (float)i - lyricsScrollAnim.current; if (std::abs(diff) > 2.5f) continue;
                            float targetY = centerY + (diff * 32.0f); float scale = 0.85f + std::max(0.0f, 1.0f - std::abs(diff)) * 0.15f;
                            scale *= (0.6f + 0.4f * frame.lyricsChangeProgress);
                            RectF boundingBox; calcGraphics.MeasureString(currentLines[i].text.c_str(), -1, &calcLyricsFont, PointF(0, 0), &boundingBox);
                            float textWidth = boundingBox.Width * scale; float maxAvailableWidth = (float)overlayW - 60.0f;
                            if (textWidth > maxAvailableWidth) scale *= (maxAvailableWidth / textWidth);
                            float alpha = std::clamp(1.0f - std::abs(diff) * 0.5f, 0.0f, 1.0f); alpha *= frame.lyricsChangeProgress; if (alpha <= 0.01f) continue;
                            float glowIntensity = std::max(0.0f, 1.0f - std::abs(diff));
                            float coreRatio = 0.7f;
                            BYTE tr = static_cast<BYTE>(std::clamp(255.0f * coreRatio + acc.GetR() * (1.0f - coreRatio), 0.0f, 255.0f));
                            BYTE tg = static_cast<BYTE>(std::clamp(255.0f * coreRatio + acc.GetG() * (1.0f - coreRatio), 0.0f, 255.0f));
                            BYTE tb = static_cast<BYTE>(std::clamp(255.0f * coreRatio + acc.GetB() * (1.0f - coreRatio), 0.0f, 255.0f));
                            BYTE r = static_cast<BYTE>(std::clamp(txt.GetR() * (1.0f - glowIntensity) + tr * glowIntensity, 0.0f, 255.0f));
                            BYTE g_c = static_cast<BYTE>(std::clamp(txt.GetG() * (1.0f - glowIntensity) + tg * glowIntensity, 0.0f, 255.0f));
                            BYTE b = static_cast<BYTE>(std::clamp(txt.GetB() * (1.0f - glowIntensity) + tb * glowIntensity, 0.0f, 255.0f));

                            float sweepStart = 0.0f;
                            float sweepEnd = 1.0f;

                            if (s_render_glow_mode != 0) {
                                sweepStart = std::clamp(s_globalSweepStart - (float)i, 0.0f, 1.0f);
                                sweepEnd = std::clamp(s_globalSweepEnd - (float)i, 0.0f, 1.0f);
                                if (sweepStart >= sweepEnd) sweepStart = sweepEnd;
                            }

                            list.push_back({ currentTrackName, currentLines[i].text, targetY, scale, scale, alpha, 0.0f, r, g_c, b, tgtR, tgtG, tgtB, glowIntensity, sweepStart, sweepEnd });
                        }
                    }
                    };
                if (modeAnim.current < 0.999f) generateLyricsList(frame.list2D, false);
                if (modeAnim.current > 0.001f) generateLyricsList(frame.list3D, true);
            }
            std::sort(frame.list3D.begin(), frame.list3D.end(), [](const LyricDrawInfo& a, const LyricDrawInfo& b) { return a.z3d < b.z3d; });
        }

        lastFrameLines = currentLines;
        lastFrameScroll = lyricsScrollAnim.current;
        lastFrameHasLyrics = frame.hasLyrics;
        lastFrameIs3D = g_is_3d_lyrics;
        lastFrameTxtColor = txt;
        lastFrameAccColor = acc;
        };

    using Microsoft::WRL::ComPtr;
    ComPtr<ID2D1Factory> pD2DFactory;
    ComPtr<IDWriteFactory> pDWriteFactory;
    ComPtr<ID2D1DCRenderTarget> pDCRT;

    HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, pD2DFactory.GetAddressOf());
    if (FAILED(hr)) { OutputDebugStringW(L"[Direct2D] Failed to create Factory\n"); return 0; }

    hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(pDWriteFactory.GetAddressOf()));
    if (FAILED(hr)) { OutputDebugStringW(L"[DirectWrite] Failed to create Factory\n"); return 0; }

    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        0.0f, 0.0f,
        D2D1_RENDER_TARGET_USAGE_GDI_COMPATIBLE,
        D2D1_FEATURE_LEVEL_DEFAULT
    );

    hr = pD2DFactory->CreateDCRenderTarget(&props, pDCRT.GetAddressOf());
    if (FAILED(hr)) { OutputDebugStringW(L"[Direct2D] Failed to create DCRenderTarget\n"); return 0; }

    ComPtr<IDWriteRenderingParams> pSmoothTextParams;
    pDWriteFactory->CreateCustomRenderingParams(
        1.32f, 0.35f, 0.0f,
        DWRITE_PIXEL_GEOMETRY_FLAT,
        DWRITE_RENDERING_MODE_OUTLINE,
        pSmoothTextParams.GetAddressOf());
    if (pSmoothTextParams) {
        pDCRT->SetTextRenderingParams(pSmoothTextParams.Get());
    }

    Microsoft::WRL::ComPtr<IDWriteTextFormat> g_pFontTrack, g_pFontArtist, g_pFontTime, g_pFontClock, g_pFontNormal, g_pFontLyrics;
    pDWriteFactory->CreateTextFormat(L"Yu Gothic", NULL, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 14.5f, L"ja-jp", &g_pFontTrack);
    pDWriteFactory->CreateTextFormat(L"Segoe UI", NULL, DWRITE_FONT_WEIGHT_REGULAR, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 10.0f, L"ja-jp", &g_pFontArtist);
    pDWriteFactory->CreateTextFormat(L"Segoe UI", NULL, DWRITE_FONT_WEIGHT_REGULAR, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 9.0f, L"ja-jp", &g_pFontTime);
    pDWriteFactory->CreateTextFormat(L"Segoe UI", NULL, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 9.0f, L"ja-jp", &g_pFontClock);
    pDWriteFactory->CreateTextFormat(L"Yu Gothic", NULL, DWRITE_FONT_WEIGHT_REGULAR, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 9.0f, L"ja-jp", &g_pFontNormal);
    pDWriteFactory->CreateTextFormat(L"Yu Gothic", NULL, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 16.0f, L"ja-jp", &g_pFontLyrics);

    g_pFontTrack->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    g_pFontArtist->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    DWRITE_TRIMMING dwriteTrimming = { DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
    g_pFontTrack->SetTrimming(&dwriteTrimming, NULL);
    g_pFontArtist->SetTrimming(&dwriteTrimming, NULL);

    g_pFontLyrics->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    g_pFontLyrics->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    g_pFontLyrics->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);

    Microsoft::WRL::ComPtr<IDWriteTextFormat> g_pFontHeaderClean, g_pFontTimeClean;
    pDWriteFactory->CreateTextFormat(L"Yu Gothic", NULL, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 16.5f, L"ja-jp", &g_pFontHeaderClean);
    pDWriteFactory->CreateTextFormat(L"Segoe UI", NULL, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.0f, L"en-us", &g_pFontTimeClean);
    g_pFontHeaderClean->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    g_pFontHeaderClean->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    g_pFontTimeClean->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);

    auto GetOrCreateLyricGlowBitmap = [&](ID2D1DCRenderTarget* target, const std::wstring& trackName, const std::wstring& text, BYTE gr, BYTE gg, BYTE gb, bool isMultiMode = false) -> ID2D1Bitmap* {
        for (auto& item : s_glowCaches) {
            if (item->trackName == trackName && item->text == text && item->gr == gr && item->gg == gg && item->gb == gb) {
                return item->pBitmap.Get();
            }
        }

        if (s_glowCaches.size() > 100) {
            s_glowCaches.erase(s_glowCaches.begin(), s_glowCaches.begin() + 30);
        }

        auto newItem = std::make_shared<LyricGlowCacheItem>();
        newItem->trackName = trackName;
        newItem->text = text;
        newItem->gr = gr;
        newItem->gg = gg;
        newItem->gb = gb;

        float cacheW = 800.0f;
        float cacheH = 100.0f;
        D2D1_SIZE_F rtSize = D2D1::SizeF(cacheW, cacheH);

        HRESULT hrBmp = target->CreateCompatibleRenderTarget(rtSize, newItem->pBmpRT.GetAddressOf());

        if (SUCCEEDED(hrBmp) && newItem->pBmpRT) {
            Microsoft::WRL::ComPtr<ID2D1DeviceContext> pContext;
            newItem->pBmpRT.As(&pContext);

            if (pContext) {

                newItem->pBmpRT->BeginDraw();
                newItem->pBmpRT->Clear(D2D1::ColorF(0, 0, 0, 0));

                Microsoft::WRL::ComPtr<IDWriteTextLayout> pLayout;
                pDWriteFactory->CreateTextLayout(text.c_str(), (UINT32)text.length(), g_pFontLyrics.Get(), cacheW, cacheH, &pLayout);
                if (pLayout) {
                    pLayout->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                    pLayout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    pLayout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);

                    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> baseBrush;
                    newItem->pBmpRT->CreateSolidColorBrush(D2D1::ColorF(gr / 255.0f, gg / 255.0f, gb / 255.0f, 0.9f), &baseBrush);
                    newItem->pBmpRT->DrawTextLayout(D2D1::Point2F(0, 0), pLayout.Get(), baseBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP);
                }
                newItem->pBmpRT->EndDraw();

                Microsoft::WRL::ComPtr<ID2D1Bitmap> pInputBmp;
                newItem->pBmpRT->GetBitmap(&pInputBmp);

                Microsoft::WRL::ComPtr<ID2D1BitmapRenderTarget> pFinalRT;
                target->CreateCompatibleRenderTarget(rtSize, &pFinalRT);

                Microsoft::WRL::ComPtr<ID2D1DeviceContext> pFinalContext;
                pFinalRT.As(&pFinalContext);

                if (pFinalContext) {

                    Microsoft::WRL::ComPtr<ID2D1Effect> blur1, blur2, blur3;
                    pFinalContext->CreateEffect(CLSID_D2D1GaussianBlur, &blur1);
                    pFinalContext->CreateEffect(CLSID_D2D1GaussianBlur, &blur2);
                    pFinalContext->CreateEffect(CLSID_D2D1GaussianBlur, &blur3);

                    blur1->SetInput(0, pInputBmp.Get());
                    blur1->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, 2.0f);

                    blur2->SetInput(0, pInputBmp.Get());
                    blur2->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, 8.0f);

                    blur3->SetInput(0, pInputBmp.Get());
                    blur3->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, 24.0f);

                    Microsoft::WRL::ComPtr<ID2D1Effect> comp1, comp2;
                    pFinalContext->CreateEffect(CLSID_D2D1Composite, &comp1);
                    pFinalContext->CreateEffect(CLSID_D2D1Composite, &comp2);

                    comp1->SetValue(D2D1_COMPOSITE_PROP_MODE, D2D1_COMPOSITE_MODE_PLUS);
                    comp2->SetValue(D2D1_COMPOSITE_PROP_MODE, D2D1_COMPOSITE_MODE_PLUS);

                    comp1->SetInputEffect(0, blur1.Get());
                    comp1->SetInputEffect(1, blur2.Get());

                    comp2->SetInputEffect(0, comp1.Get());
                    comp2->SetInputEffect(1, blur3.Get());

                    pFinalRT->BeginDraw();
                    pFinalRT->Clear(D2D1::ColorF(0, 0, 0, 0));
                    pFinalContext->DrawImage(comp2.Get());
                    pFinalRT->EndDraw();

                    pFinalRT->GetBitmap(newItem->pBitmap.GetAddressOf());
                    newItem->pBmpRT = pFinalRT;
                }
            }
            else {

                newItem->pBmpRT->BeginDraw();
                newItem->pBmpRT->Clear(D2D1::ColorF(0, 0, 0, 0));
                Microsoft::WRL::ComPtr<IDWriteTextLayout> pLayout;
                pDWriteFactory->CreateTextLayout(text.c_str(), (UINT32)text.length(), g_pFontLyrics.Get(), cacheW, cacheH, &pLayout);
                if (pLayout) {
                    pLayout->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                    pLayout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    pLayout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);

                    int layers = 4;
                    for (int i = layers; i >= 1; --i) {
                        float r = (float)i * 3.5f;
                        float gAlpha = (1.0f - (float)i / (layers + 1)) * 0.08f;
                        if (gAlpha <= 0.002f) continue;

                        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> gBrush;
                        newItem->pBmpRT->CreateSolidColorBrush(D2D1::ColorF(gr / 255.0f, gg / 255.0f, gb / 255.0f, gAlpha), &gBrush);

                        int numDirs = 8 + (i * 2);
                        for (int d = 0; d < numDirs; ++d) {
                            float angle = (3.14159265f * 2.0f * d) / numDirs;
                            newItem->pBmpRT->DrawTextLayout(D2D1::Point2F(std::cos(angle) * r, std::sin(angle) * r), pLayout.Get(), gBrush.Get());
                        }
                    }
                }
                newItem->pBmpRT->EndDraw();
                newItem->pBmpRT->GetBitmap(newItem->pBitmap.GetAddressOf());
            }

            ID2D1Bitmap* pResult = newItem->pBitmap.Get();
            s_glowCaches.push_back(newItem);
            return pResult;
        }
        return nullptr;
        };

    auto IsSpatialColorTransActive = [&]() -> bool {
        return (g_color_trans_mode == 1 || g_color_trans_mode == 2) && (colorTransAnim.current < 0.999f);
        };

    auto IsMultiAccentActive = [&]() -> bool {
        return IsMultiAccentWanted() || (multiAccentBlendAnim.current > 0.005f) ||
            (IsSpatialColorTransActive() && oldMultiAccentActive);
        };

    auto CreateMultiAccentBrush = [&](ID2D1RenderTarget* target, BYTE alpha, float w, float h, ID2D1Brush** outBrush, bool useOld = false, bool useTarget = false) {
        int n = useOld ? oldMultiAccentCount : multiAccentCount;
        float blend = useOld ? (oldMultiAccentActive ? 1.0f : 0.0f)
            : (useTarget ? (IsMultiAccentWanted() ? 1.0f : 0.0f)
                : std::clamp(multiAccentBlendAnim.current, 0.0f, 1.0f));
        if (blend <= 0.005f || n <= 1) {
            Gdiplus::Color c = useOld ? accentColorAnim.getOldColor(alpha)
                : (useTarget ? accentColorAnim.getTargetColor(alpha) : accentColorAnim.getColor(alpha));
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> pSolid;
            target->CreateSolidColorBrush(D2D1::ColorF(c.GetR() / 255.0f, c.GetG() / 255.0f, c.GetB() / 255.0f, alpha / 255.0f), &pSolid);
            *outBrush = pSolid.Detach();
            return;
        }
        n = std::clamp(n, 2, MAX_MULTI_ACCENT_COLORS);
        float rad = g_multi_accent_rotation * 3.14159265f / 180.0f;
        float dx = std::cos(rad);
        float dy = std::sin(rad);
        float cycleLen = 110.0f * static_cast<float>(n);
        float offset = std::fmod(multiAccentGradPhase, cycleLen);
        float cx = w * 0.5f;
        float cy = h * 0.5f;
        D2D1_POINT_2F gradStart = D2D1::Point2F(cx + dx * (offset - cycleLen * 0.5f), cy + dy * (offset - cycleLen * 0.5f));
        D2D1_POINT_2F gradEnd = D2D1::Point2F(cx + dx * (offset + cycleLen * 0.5f), cy + dy * (offset + cycleLen * 0.5f));

        Gdiplus::Color baseAcc = useOld ? accentColorAnim.getOldColor(alpha)
            : (useTarget ? accentColorAnim.getTargetColor(alpha) : accentColorAnim.getColor(alpha));
        float br = baseAcc.GetR() / 255.0f;
        float bg = baseAcc.GetG() / 255.0f;
        float bb = baseAcc.GetB() / 255.0f;

        D2D1_GRADIENT_STOP stops[MAX_MULTI_ACCENT_COLORS + 1]{};
        for (int i = 0; i < n; ++i) {
            Gdiplus::Color c = useOld ? multiAccentAnims[i].getOldColor(alpha)
                : (useTarget ? multiAccentAnims[i].getTargetColor(alpha) : multiAccentAnims[i].getColor(alpha));
            float cr = c.GetR() / 255.0f;
            float cg = c.GetG() / 255.0f;
            float cb = c.GetB() / 255.0f;
            stops[i].position = static_cast<float>(i) / static_cast<float>(n);
            stops[i].color = D2D1::ColorF(
                br + (cr - br) * blend,
                bg + (cg - bg) * blend,
                bb + (cb - bb) * blend,
                alpha / 255.0f);
        }
        stops[n].position = 1.0f;
        stops[n].color = stops[0].color;

        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pStops;
        target->CreateGradientStopCollection(stops, static_cast<UINT32>(n + 1), D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_WRAP, &pStops);
        if (pStops) {
            Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> pLin;
            target->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(gradStart, gradEnd), pStops.Get(), &pLin);
            *outBrush = pLin.Detach();
        }
        };

    auto DrawLyricGlow = [&](ID2D1DCRenderTarget* rt, const LyricDrawInfo& item, const D2D1_RECT_F& destRect, float glowAlpha, float cardH) {

        if (g_glow_quality != 1 || glowAlpha <= 0.005f) return;
        if (IsMultiAccentActive()) {
            ID2D1Bitmap* pMaskBmp = GetOrCreateLyricGlowBitmap(rt, item.trackName, item.text, 255, 255, 255);
            if (pMaskBmp) {
                Microsoft::WRL::ComPtr<ID2D1Brush> pMultiBrush;
                CreateMultiAccentBrush(rt, static_cast<BYTE>(std::clamp(glowAlpha * 255.0f, 0.0f, 255.0f)), (float)OVERLAY_W, cardH, &pMultiBrush);
                if (pMultiBrush) {
                    rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
                    rt->FillOpacityMask(pMaskBmp, pMultiBrush.Get(), D2D1_OPACITY_MASK_CONTENT_GRAPHICS, &destRect);
                    rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                }
            }
            return;
        }
        ID2D1Bitmap* pGlowBmp = GetOrCreateLyricGlowBitmap(rt, item.trackName, item.text, item.gr, item.gg, item.gb);
        if (pGlowBmp) {
            rt->DrawBitmap(pGlowBmp, destRect, glowAlpha, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        }
        };

    auto CreateColorTransMaskBrush = [&](ID2D1DCRenderTarget* target, float w, float h, ID2D1Brush** outBrush, bool invert = false) {
        const float feather = 0.35f;
        float p = EaseOut(colorTransAnim.current) * (1.0f + feather);
        float stop1 = std::clamp(p - feather, 0.0f, 1.0f);
        float stop2 = std::clamp(p, 0.0001f, 1.0f);
        if (stop1 >= stop2) stop1 = std::max(0.0f, stop2 - 0.0001f);

        float aIn = invert ? 0.0f : 1.0f;
        float aOut = invert ? 1.0f : 0.0f;
        D2D1_GRADIENT_STOP stops[3] = {
            { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, aIn) },
            { stop1, D2D1::ColorF(1.0f, 1.0f, 1.0f, aIn) },
            { stop2, D2D1::ColorF(1.0f, 1.0f, 1.0f, aOut) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pStops;
        target->CreateGradientStopCollection(stops, 3, &pStops);

        float cx = w / 2.0f; float cy = h / 2.0f;
        if (g_color_trans_mode == 1) {
            float maxR = std::hypot(cx, cy);
            Microsoft::WRL::ComPtr<ID2D1RadialGradientBrush> pRad;
            target->CreateRadialGradientBrush(
                D2D1::RadialGradientBrushProperties(D2D1::Point2F(cx, cy), D2D1::Point2F(0, 0), maxR, maxR),
                pStops.Get(), &pRad);
            *outBrush = pRad.Detach();
        }
        else {
            float rad = g_color_trans_rotation * 3.14159265f / 180.0f;
            float dx = std::cos(rad); float dy = std::sin(rad);
            float halfLen = std::max(1.0f, cx * std::abs(dx) + cy * std::abs(dy));
            D2D1_POINT_2F startPt = D2D1::Point2F(cx - dx * halfLen, cy - dy * halfLen);
            D2D1_POINT_2F endPt = D2D1::Point2F(cx + dx * halfLen, cy + dy * halfLen);
            Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> pLin;
            target->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(startPt, endPt),
                pStops.Get(), &pLin);
            *outBrush = pLin.Detach();
        }
        };

    auto CreateColorTransBrush = [&](ID2D1DCRenderTarget* target, const SmoothColor& sc, BYTE alpha, float w, float h, ID2D1Brush** outBrush) {
        auto toD2D = [](const Gdiplus::Color& c) { return D2D1::ColorF(c.GetR() / 255.0f, c.GetG() / 255.0f, c.GetB() / 255.0f, c.GetA() / 255.0f); };
        if (!IsSpatialColorTransActive()) {
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> pSolid;
            target->CreateSolidColorBrush(toD2D(sc.getColor(alpha)), &pSolid);
            *outBrush = pSolid.Detach();
            return;
        }
        const float feather = 0.35f;
        float p = EaseOut(colorTransAnim.current) * (1.0f + feather);
        float stop1 = std::clamp(p - feather, 0.0f, 1.0f);
        float stop2 = std::clamp(p, 0.0001f, 1.0f);
        if (stop1 >= stop2) stop1 = std::max(0.0f, stop2 - 0.0001f);

        D2D1_COLOR_F newCol = toD2D(sc.getTargetColor(alpha));
        D2D1_COLOR_F oldCol = toD2D(sc.getOldColor(alpha));
        D2D1_GRADIENT_STOP stops[3] = { { 0.0f, newCol }, { stop1, newCol }, { stop2, oldCol } };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pStops;
        target->CreateGradientStopCollection(stops, 3, &pStops);

        float cx = w / 2.0f; float cy = h / 2.0f;
        if (g_color_trans_mode == 1) {
            float maxR = std::hypot(cx, cy);
            Microsoft::WRL::ComPtr<ID2D1RadialGradientBrush> pRad;
            target->CreateRadialGradientBrush(
                D2D1::RadialGradientBrushProperties(D2D1::Point2F(cx, cy), D2D1::Point2F(0, 0), maxR, maxR),
                pStops.Get(), &pRad);
            *outBrush = pRad.Detach();
        }
        else {
            float rad = g_color_trans_rotation * 3.14159265f / 180.0f;
            float dx = std::cos(rad); float dy = std::sin(rad);
            float halfLen = std::max(1.0f, cx * std::abs(dx) + cy * std::abs(dy));
            Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> pLin;
            target->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(cx - dx * halfLen, cy - dy * halfLen), D2D1::Point2F(cx + dx * halfLen, cy + dy * halfLen)),
                pStops.Get(), &pLin);
            *outBrush = pLin.Detach();
        }
        };

    auto RenderScene1 = [&](ID2D1DCRenderTarget* pDCRT, IDWriteFactory* pDWriteFactory, const FrameData& frame, bool glowEmitterPass = false) {
        float barGlowBrightness = 0.35f;
        float lineGlowBrightness = 1.0f;
        float albumBlurSizePulse = 0.2f;
        float albumBlurOpacity = 0.5f;

        pDCRT->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        pDCRT->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

        auto GetD2DColor = [](const Gdiplus::Color& c, BYTE alpha = 255) { return D2D1::ColorF(c.GetR() / 255.0f, c.GetG() / 255.0f, c.GetB() / 255.0f, (c.GetA() == 255 ? alpha : c.GetA()) / 255.0f); };
        auto GetD2DColorFromRGB = [](BYTE r, BYTE g, BYTE b, BYTE a = 255) { return D2D1::ColorF(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f); };

        auto CreateD2DBitmap = [](ID2D1DCRenderTarget* target, Gdiplus::Bitmap* gdiBmp, ID2D1Bitmap** d2dBmp) -> HRESULT {
            if (!gdiBmp) return E_POINTER;
            UINT w = gdiBmp->GetWidth(); UINT h = gdiBmp->GetHeight();
            Gdiplus::Rect rect(0, 0, w, h); Gdiplus::BitmapData bmpData;
            if (gdiBmp->LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &bmpData) != Gdiplus::Ok) return E_FAIL;
            D2D1_SIZE_U size = D2D1::SizeU(w, h);
            D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
            HRESULT hr = target->CreateBitmap(size, bmpData.Scan0, bmpData.Stride, &props, d2dBmp);
            gdiBmp->UnlockBits(&bmpData); return hr;
            };

        auto DrawRollingText = [&](RollingTextRenderer& roller, IDWriteTextFormat* pFormat, ID2D1Brush* pBrush, const D2D1_RECT_F& rect) {
            if (roller.isSettled()) { pDCRT->DrawText(roller.targetText.c_str(), (UINT32)roller.targetText.length(), pFormat, &rect, pBrush, D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL); return; }
            float overshootPad = roller.hasPassedTarget ? 10.0f : 0.0f;
            D2D1_RECT_F clipRect = D2D1::RectF(rect.left, rect.top - overshootPad, rect.right, rect.bottom + overshootPad);
            pDCRT->PushAxisAlignedClip(&clipRect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            float h = rect.bottom - rect.top; float yOffset = roller.rollAnim.current * h;
            if (!roller.hasPassedTarget && roller.rollAnim.current < 1.0f) {
                D2D1_RECT_F oldRect = D2D1::RectF(rect.left, rect.top - yOffset, rect.right, rect.bottom - yOffset);
                pDCRT->DrawText(roller.currentText.c_str(), (UINT32)roller.currentText.length(), pFormat, &oldRect, pBrush, D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
            }
            D2D1_RECT_F newRect = D2D1::RectF(rect.left, rect.top + (h - yOffset), rect.right, rect.bottom + (h - yOffset));
            pDCRT->DrawText(roller.targetText.c_str(), (UINT32)roller.targetText.length(), pFormat, &newRect, pBrush, D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
            pDCRT->PopAxisAlignedClip();
            };

        auto DrawRollingTime = [&](RollingTimeRenderer& timer, IDWriteTextFormat* pFormat, ID2D1Brush* pBrush, float startX, float startY, float digitW, float digitH, bool rightAlign = false) {
            float totalW = 4.5f * digitW; float x = rightAlign ? (startX - totalW) : startX;
            auto renderDigit = [&](RollingDigitAnimation& anim, float dx, int base) {
                float val = anim.current; int num1 = static_cast<int>(floor(val)) % base; if (num1 < 0) num1 += base; int num2 = (num1 + 1) % base; float off = val - floor(val);
                D2D1_RECT_F digitRect = D2D1::RectF(dx, startY, dx + digitW, startY + digitH); pDCRT->PushAxisAlignedClip(&digitRect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                std::wstring n1 = std::to_wstring(num1); std::wstring n2 = std::to_wstring(num2);
                D2D1_RECT_F r1 = D2D1::RectF(dx, startY - off * digitH, dx + digitW, startY + digitH - off * digitH); pDCRT->DrawText(n1.c_str(), (UINT32)n1.length(), pFormat, &r1, pBrush, D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                D2D1_RECT_F r2 = D2D1::RectF(dx, startY + digitH - off * digitH, dx + digitW, startY + digitH * 2.0f - off * digitH); pDCRT->DrawText(n2.c_str(), (UINT32)n2.length(), pFormat, &r2, pBrush, D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                pDCRT->PopAxisAlignedClip();
                };
            renderDigit(timer.m1, x, 10); renderDigit(timer.m2, x + digitW, 10);
            D2D1_RECT_F colonRect = D2D1::RectF(x + digitW * 2.0f, startY, x + digitW * 2.5f, startY + digitH); pDCRT->DrawText(L":", 1, pFormat, &colonRect, pBrush, D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
            renderDigit(timer.s1, x + digitW * 2.5f, 6); renderDigit(timer.s2, x + digitW * 3.5f, 10);
            };

        float cardLeft = 0.0f, cardRight = (float)OVERLAY_W;
        ComputeCardHorizontalBounds(cardLeft, cardRight);
        float curCardW = std::max(120.0f, cardRight - cardLeft);
        float cardCX = cardLeft + curCardW * 0.5f;

        float cardRadius = 18.0f; D2D1_RECT_F cardRect = D2D1::RectF(cardLeft + 1.0f, 1.0f, cardRight - 1.0f, frame.exactOverlayH - 1.0f);
        D2D1_ROUNDED_RECT roundedCard = D2D1::RoundedRect(cardRect, cardRadius, cardRadius);

        Microsoft::WRL::ComPtr<ID2D1RoundedRectangleGeometry> pCardClipGeo;
        Microsoft::WRL::ComPtr<ID2D1Layer> pCardClipLayer;
        bool pushedCardClip = false;
        if (!glowEmitterPass && pD2DFactory &&
            SUCCEEDED(pD2DFactory->CreateRoundedRectangleGeometry(roundedCard, &pCardClipGeo)) &&
            SUCCEEDED(pDCRT->CreateLayer(nullptr, &pCardClipLayer))) {
            pDCRT->PushLayer(D2D1::LayerParameters(cardRect, pCardClipGeo.Get()), pCardClipLayer.Get());
            pushedCardClip = true;
        }

        float reveal = std::max(0.0f, albumRevealAnim.current);
        float revealClamped = std::clamp(reveal, 0.0f, 1.0f);
        float imgSize = 80.0f; float imgX = cardLeft + 20.0f; float imgRadius = 10.0f;
        float curImgSize = imgSize * reveal;
        float curImgX = imgX;
        float curImgY = (OVERLAY_H - curImgSize) * 0.5f;
        float curImgRadius = imgRadius * revealClamped;
        D2D1_RECT_F imgRect = D2D1::RectF(curImgX, curImgY, curImgX + curImgSize, curImgY + curImgSize);
        D2D1_ROUNDED_RECT imgRoundedRect = D2D1::RoundedRect(imgRect, curImgRadius, curImgRadius);

        float glowPulse = (sinf((float)(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()) * 3.14159265f / 1750.0f) + 1.0f) / 2.0f;

        float colorTintFactor = g_enable_blur ? 0.65f : 1.0f;
        BYTE bgAlpha = static_cast<BYTE>(std::clamp(220.0f * g_bg_alpha, 0.0f, 255.0f));
        BYTE glowAlpha = static_cast<BYTE>(std::clamp((40.0f + glowPulse * 55.0f) * g_bg_alpha, 0.0f, 255.0f));

        bool multiActiveNow = IsMultiAccentActive();
        bool spatialTransNow = IsSpatialColorTransActive();
        Microsoft::WRL::ComPtr<ID2D1Brush> pCardTransMask, pCardInvTransMask;
        Microsoft::WRL::ComPtr<ID2D1Layer> pSharedTransLayer;
        if (multiActiveNow && spatialTransNow) {
            CreateColorTransMaskBrush(pDCRT, (float)OVERLAY_W, (float)frame.currentOverlayH, &pCardTransMask, false);
            CreateColorTransMaskBrush(pDCRT, (float)OVERLAY_W, (float)frame.currentOverlayH, &pCardInvTransMask, true);
            pDCRT->CreateLayer(NULL, &pSharedTransLayer);
        }

        if (!glowEmitterPass) {
            Microsoft::WRL::ComPtr<ID2D1Brush> cardBgBrush;
            CreateColorTransBrush(pDCRT, bgColorAnim, bgAlpha, (float)OVERLAY_W, (float)frame.currentOverlayH, &cardBgBrush);
            if (cardBgBrush) {
                pDCRT->FillRoundedRectangle(&roundedCard, cardBgBrush.Get());
            }

            auto DrawAccentGlow = [&](const Gdiplus::Color& accCol) {
                Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pGlowStops;
                D2D1_GRADIENT_STOP glowStops[3] = { { 0.0f, D2D1::ColorF(0,0,0,0) }, { 0.4f, D2D1::ColorF(0,0,0,0) }, { 1.0f, GetD2DColor(accCol) } };
                pDCRT->CreateGradientStopCollection(glowStops, 3, &pGlowStops);
                Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> accentGlowBrush;
                pDCRT->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0), D2D1::Point2F(0, (float)frame.currentOverlayH)), pGlowStops.Get(), &accentGlowBrush);
                pDCRT->FillRoundedRectangle(&roundedCard, accentGlowBrush.Get());
                };

            auto DrawMultiAccentGlow = [&](BYTE alpha, bool useOld, bool useTarget) {
                Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pMaskStops;
                D2D1_GRADIENT_STOP maskStops[3] = {
                    { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f) },
                    { 0.4f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f) },
                    { 1.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f) }
                };
                pDCRT->CreateGradientStopCollection(maskStops, 3, &pMaskStops);
                Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> pFadeMask;
                if (pMaskStops) {
                    pDCRT->CreateLinearGradientBrush(
                        D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0), D2D1::Point2F(0, (float)frame.currentOverlayH)),
                        pMaskStops.Get(), &pFadeMask);
                }
                Microsoft::WRL::ComPtr<ID2D1Brush> pMultiBrush;
                CreateMultiAccentBrush(pDCRT, alpha, (float)OVERLAY_W, (float)frame.currentOverlayH, &pMultiBrush, useOld, useTarget);
                Microsoft::WRL::ComPtr<ID2D1Layer> pGlowLayer;
                if (pFadeMask && pMultiBrush && SUCCEEDED(pDCRT->CreateLayer(NULL, &pGlowLayer))) {
                    D2D1_LAYER_PARAMETERS lp = D2D1::LayerParameters();
                    lp.contentBounds = cardRect;
                    lp.opacityBrush = pFadeMask.Get();
                    pDCRT->PushLayer(&lp, pGlowLayer.Get());
                    pDCRT->FillRoundedRectangle(&roundedCard, pMultiBrush.Get());
                    pDCRT->PopLayer();
                }
                };

            if (g_glow_quality != 0) {
                if (multiActiveNow) {
                    if (!spatialTransNow) {
                        DrawMultiAccentGlow(glowAlpha, false, false);
                    }
                    else if (pCardTransMask && pCardInvTransMask && pSharedTransLayer) {
                        D2D1_LAYER_PARAMETERS lpOld = D2D1::LayerParameters();
                        lpOld.contentBounds = cardRect;
                        lpOld.opacityBrush = pCardInvTransMask.Get();
                        pDCRT->PushLayer(&lpOld, pSharedTransLayer.Get());
                        DrawMultiAccentGlow(glowAlpha, true, false);
                        pDCRT->PopLayer();

                        D2D1_LAYER_PARAMETERS lpNew = D2D1::LayerParameters();
                        lpNew.contentBounds = cardRect;
                        lpNew.opacityBrush = pCardTransMask.Get();
                        pDCRT->PushLayer(&lpNew, pSharedTransLayer.Get());
                        DrawMultiAccentGlow(glowAlpha, false, true);
                        pDCRT->PopLayer();
                    }
                }
                else if (!spatialTransNow) {
                    DrawAccentGlow(accentColorAnim.getColor(glowAlpha));
                }
                else {
                    DrawAccentGlow(accentColorAnim.getOldColor(static_cast<BYTE>(glowAlpha * (1.0f - colorTransAnim.current))));
                    Microsoft::WRL::ComPtr<ID2D1Brush> pTransMask;
                    CreateColorTransMaskBrush(pDCRT, (float)OVERLAY_W, (float)frame.currentOverlayH, &pTransMask);
                    Microsoft::WRL::ComPtr<ID2D1Layer> pTransLayer;
                    if (pTransMask && SUCCEEDED(pDCRT->CreateLayer(NULL, &pTransLayer))) {
                        D2D1_LAYER_PARAMETERS lp = D2D1::LayerParameters();
                        lp.contentBounds = cardRect;
                        lp.opacityBrush = pTransMask.Get();
                        pDCRT->PushLayer(&lp, pTransLayer.Get());
                        DrawAccentGlow(accentColorAnim.getTargetColor(glowAlpha));
                        pDCRT->PopLayer();
                    }
                }
            }

            BYTE borderAlpha = static_cast<BYTE>(90 * g_bg_alpha);
            if (multiActiveNow && spatialTransNow && pCardTransMask && pCardInvTransMask && pSharedTransLayer) {
                Microsoft::WRL::ComPtr<ID2D1Brush> oldBorderBrush, newBorderBrush;
                CreateMultiAccentBrush(pDCRT, borderAlpha, (float)OVERLAY_W, (float)frame.currentOverlayH, &oldBorderBrush, true, false);
                CreateMultiAccentBrush(pDCRT, borderAlpha, (float)OVERLAY_W, (float)frame.currentOverlayH, &newBorderBrush, false, true);
                if (oldBorderBrush) {
                    D2D1_LAYER_PARAMETERS lpOld = D2D1::LayerParameters();
                    lpOld.contentBounds = cardRect;
                    lpOld.opacityBrush = pCardInvTransMask.Get();
                    pDCRT->PushLayer(&lpOld, pSharedTransLayer.Get());
                    pDCRT->DrawRoundedRectangle(&roundedCard, oldBorderBrush.Get(), 1.0f);
                    pDCRT->PopLayer();
                }
                if (newBorderBrush) {
                    D2D1_LAYER_PARAMETERS lpNew = D2D1::LayerParameters();
                    lpNew.contentBounds = cardRect;
                    lpNew.opacityBrush = pCardTransMask.Get();
                    pDCRT->PushLayer(&lpNew, pSharedTransLayer.Get());
                    pDCRT->DrawRoundedRectangle(&roundedCard, newBorderBrush.Get(), 1.0f);
                    pDCRT->PopLayer();
                }
            }
            else {
                Microsoft::WRL::ComPtr<ID2D1Brush> borderBrush;
                if (multiActiveNow) {
                    CreateMultiAccentBrush(pDCRT, borderAlpha, (float)OVERLAY_W, (float)frame.currentOverlayH, &borderBrush);
                }
                else {
                    CreateColorTransBrush(pDCRT, accentColorAnim, borderAlpha, (float)OVERLAY_W, (float)frame.currentOverlayH, &borderBrush);
                }
                if (borderBrush) {
                    pDCRT->DrawRoundedRectangle(&roundedCard, borderBrush.Get(), 1.0f);
                }
            }
        }

        D2D1_MATRIX_3X2_F orgTransform; pDCRT->GetTransform(&orgTransform);

        static Gdiplus::Bitmap* s_lastModernBmp = nullptr;
        static Gdiplus::Bitmap* s_lastModernOldBmp = nullptr;
        static uint64_t s_lastModernRtGen = 0;
        static Microsoft::WRL::ComPtr<ID2D1Bitmap> s_modernD2DBmp;
        static Microsoft::WRL::ComPtr<ID2D1Bitmap> s_modernOldD2DBmp;

        if (s_lastModernRtGen != g_rtGeneration) {
            s_lastModernRtGen = g_rtGeneration;
            s_lastModernBmp = nullptr;
            s_lastModernOldBmp = nullptr;
            s_modernD2DBmp.Reset();
            s_modernOldD2DBmp.Reset();
        }
        if (g_album_art.get() != s_lastModernBmp) {
            s_lastModernBmp = g_album_art.get();
            s_modernD2DBmp.Reset();
            if (s_lastModernBmp) CreateD2DBitmap(pDCRT, s_lastModernBmp, &s_modernD2DBmp);
        }
        if (g_old_album_art.get() != s_lastModernOldBmp) {
            s_lastModernOldBmp = g_old_album_art.get();
            s_modernOldD2DBmp.Reset();
            if (s_lastModernOldBmp) CreateD2DBitmap(pDCRT, s_lastModernOldBmp, &s_modernOldD2DBmp);
        }

        const bool emitAlbum = (g_object_glow_mask & 1) != 0;
        const bool emitSongName = (g_object_glow_mask & 2) != 0;
        const bool emitArtist = (g_object_glow_mask & 4) != 0;
        const bool emitTime = (g_object_glow_mask & 8) != 0;
        const bool occludeAlbumInGlow = (g_glow_quality >= 2) && !emitAlbum;
        Gdiplus::Color curBgC1 = bgColorAnim.getColor();
        const float bgLum1 = (0.2126f * curBgC1.GetR() + 0.7152f * curBgC1.GetG() + 0.0722f * curBgC1.GetB()) / 255.0f;
        const float lightBgT1 = std::clamp((bgLum1 - 0.45f) / 0.25f, 0.0f, 1.0f);

        static Microsoft::WRL::ComPtr<ID2D1Bitmap> s_albumDeepGlowMaskBmp;
        static int s_lastAlbMaskQuality = -1;
        static float s_lastAlbMaskSize = -1.0f;
        static uint64_t s_lastAlbMaskRtGen = 0;

        auto GetAlbumDeepGlowMask = [&](ID2D1DCRenderTarget* rt) -> ID2D1Bitmap* {
            if (g_glow_quality < 2) return nullptr;
            if (s_lastAlbMaskRtGen != g_rtGeneration) {
                s_lastAlbMaskRtGen = g_rtGeneration;
                s_albumDeepGlowMaskBmp.Reset();
            }
            if (s_albumDeepGlowMaskBmp && s_lastAlbMaskQuality == g_glow_quality && std::abs(s_lastAlbMaskSize - g_glow_size) < 0.005f) {
                return s_albumDeepGlowMaskBmp.Get();
            }
            s_lastAlbMaskQuality = g_glow_quality;
            s_lastAlbMaskSize = g_glow_size;
            s_albumDeepGlowMaskBmp.Reset();

            constexpr int M_SIZE = 200;
            constexpr float M_PAD = 60.0f;
            HDC hdcScr = GetDC(nullptr);
            HDC hdcTmp = CreateCompatibleDC(hdcScr);
            ReleaseDC(nullptr, hdcScr);
            if (!hdcTmp) return nullptr;

            void* pSrcBits = nullptr;
            HBITMAP hBmp = Create32BitDIB(hdcTmp, M_SIZE, M_SIZE, &pSrcBits);
            if (!hBmp || !pSrcBits) {
                if (hBmp) DeleteObject(hBmp);
                DeleteDC(hdcTmp);
                return nullptr;
            }
            HBITMAP hOld = (HBITMAP)SelectObject(hdcTmp, hBmp);
            memset(pSrcBits, 0, M_SIZE * M_SIZE * 4);

            D2D1_RENDER_TARGET_PROPERTIES rtProps = D2D1::RenderTargetProperties(
                D2D1_RENDER_TARGET_TYPE_DEFAULT,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
            Microsoft::WRL::ComPtr<ID2D1DCRenderTarget> pTmpRT;
            if (pD2DFactory && SUCCEEDED(pD2DFactory->CreateDCRenderTarget(&rtProps, &pTmpRT)) && pTmpRT) {
                RECT rc = { 0, 0, M_SIZE, M_SIZE };
                if (SUCCEEDED(pTmpRT->BindDC(hdcTmp, &rc))) {
                    pTmpRT->BeginDraw();
                    pTmpRT->Clear(D2D1::ColorF(0, 0, 0, 0));
                    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> wBrush;
                    pTmpRT->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f), &wBrush);
                    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(D2D1::RectF(M_PAD, M_PAD, M_PAD + 80.0f, M_PAD + 80.0f), 10.0f, 10.0f);
                    if (wBrush) pTmpRT->FillRoundedRectangle(&rr, wBrush.Get());
                    pTmpRT->EndDraw();
                }
            }
            GdiFlush();

            DeepGlowEngine::GlowParams gp{};
            const bool isOfx = (g_glow_quality == 3);
            const float s = std::clamp(g_glow_size, 0.0f, 1.0f);
            const float sizeMult = (s <= 0.5f)
                ? (0.05f + (s / 0.5f) * 0.95f)
                : (1.0f + ((s - 0.5f) / 0.5f) * 0.25f);
            gp.radius = (isOfx ? 32.0f : 26.0f) * sizeMult;
            gp.exposure = 1.45f;
            gp.threshold = 0.0f;
            gp.thresholdSmooth = 0.12f;
            gp.falloff = isOfx ? 0.72f : 0.80f;
            gp.highlightRollOff = 0.45f;
            gp.coreColorPreserve = 0.52f;
            gp.useAlphaForText = true;
            gp.glowOnly = true;
            gp.fastHalfRes = false;
            gp.unmultAlpha = true;

            std::vector<uint8_t> outBgra(M_SIZE * M_SIZE * 4, 0);
            bool ok = isOfx
                ? DeepGlowEngine::RenderOfxBGRA(static_cast<const uint8_t*>(pSrcBits), outBgra.data(), M_SIZE, M_SIZE, gp)
                : DeepGlowEngine::RenderSimulationBGRA(static_cast<const uint8_t*>(pSrcBits), outBgra.data(), M_SIZE, M_SIZE, gp);

            SelectObject(hdcTmp, hOld);
            DeleteObject(hBmp);
            DeleteDC(hdcTmp);

            if (ok) {
                D2D1_BITMAP_PROPERTIES bp = D2D1::BitmapProperties(
                    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
                rt->CreateBitmap(D2D1::SizeU(M_SIZE, M_SIZE), outBgra.data(), M_SIZE * 4, &bp, &s_albumDeepGlowMaskBmp);
            }
            return s_albumDeepGlowMaskBmp.Get();
            };

        if ((!glowEmitterPass || emitAlbum || occludeAlbumInGlow) && curImgSize > 0.5f && revealClamped > 0.005f && (s_modernD2DBmp || s_modernOldD2DBmp)) {
            float imgCX = curImgX + curImgSize / 2.0f; float imgCY = curImgY + curImgSize / 2.0f;
            D2D1_MATRIX_3X2_F imgScaleTrans = D2D1::Matrix3x2F::Scale(albumScaleAnim.current, albumScaleAnim.current, D2D1::Point2F(imgCX, imgCY));
            pDCRT->SetTransform(imgScaleTrans * orgTransform);

            if (!glowEmitterPass) {
                float blurAccW = std::clamp(albumBlurAccentAnim.current, 0.0f, 1.0f);
                float blurStaticW = std::clamp(albumBlurStaticAnim.current, 0.0f, 1.0f);

                if (g_glow_quality >= 2) {
                    ID2D1Bitmap* pMask = GetAlbumDeepGlowMask(pDCRT);
                    if (pMask && (blurAccW > 0.005f || blurStaticW > 0.005f)) {
                        float scale = curImgSize / 80.0f;
                        float pad = 60.0f * scale;
                        D2D1_RECT_F maskDst = D2D1::RectF(curImgX - pad, curImgY - pad, curImgX + curImgSize + pad, curImgY + curImgSize + pad);
                        float pulseMul = 0.65f + glowPulse * 0.35f;

                        pDCRT->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);

                        if (blurAccW > 0.005f) {
                            BYTE aByte = static_cast<BYTE>(std::clamp(210.0f * pulseMul * g_album_alpha * revealClamped * blurAccW, 0.0f, 255.0f));
                            if (multiActiveNow && spatialTransNow && pCardTransMask && pCardInvTransMask && pSharedTransLayer) {
                                Microsoft::WRL::ComPtr<ID2D1Brush> oldB, newB;
                                CreateMultiAccentBrush(pDCRT, aByte, (float)OVERLAY_W, frame.exactOverlayH, &oldB, true, false);
                                CreateMultiAccentBrush(pDCRT, aByte, (float)OVERLAY_W, frame.exactOverlayH, &newB, false, true);
                                if (oldB) {
                                    D2D1_LAYER_PARAMETERS lpOld = D2D1::LayerParameters();
                                    lpOld.contentBounds = maskDst;
                                    lpOld.opacityBrush = pCardInvTransMask.Get();
                                    pDCRT->PushLayer(&lpOld, pSharedTransLayer.Get());
                                    pDCRT->FillOpacityMask(pMask, oldB.Get(), D2D1_OPACITY_MASK_CONTENT_GRAPHICS, &maskDst);
                                    pDCRT->PopLayer();
                                }
                                if (newB) {
                                    D2D1_LAYER_PARAMETERS lpNew = D2D1::LayerParameters();
                                    lpNew.contentBounds = maskDst;
                                    lpNew.opacityBrush = pCardTransMask.Get();
                                    pDCRT->PushLayer(&lpNew, pSharedTransLayer.Get());
                                    pDCRT->FillOpacityMask(pMask, newB.Get(), D2D1_OPACITY_MASK_CONTENT_GRAPHICS, &maskDst);
                                    pDCRT->PopLayer();
                                }
                            }
                            else {
                                Microsoft::WRL::ComPtr<ID2D1Brush> albGlowBrush;
                                if (multiActiveNow) {
                                    CreateMultiAccentBrush(pDCRT, aByte, (float)OVERLAY_W, frame.exactOverlayH, &albGlowBrush);
                                }
                                else {
                                    CreateColorTransBrush(pDCRT, accentColorAnim, aByte, (float)OVERLAY_W, frame.exactOverlayH, &albGlowBrush);
                                }
                                if (albGlowBrush) {
                                    pDCRT->FillOpacityMask(pMask, albGlowBrush.Get(), D2D1_OPACITY_MASK_CONTENT_GRAPHICS, &maskDst);
                                }
                            }
                        }

                        if (blurStaticW > 0.005f) {
                            float stAlpha = std::clamp(0.65f * pulseMul * g_album_alpha * revealClamped * blurStaticW, 0.0f, 1.0f);
                            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> stBrush;
                            pDCRT->CreateSolidColorBrush(D2D1::ColorF(blurColorAnim.r / 255.0f, blurColorAnim.g / 255.0f, blurColorAnim.b / 255.0f, stAlpha), &stBrush);
                            if (stBrush) {
                                pDCRT->FillOpacityMask(pMask, stBrush.Get(), D2D1_OPACITY_MASK_CONTENT_GRAPHICS, &maskDst);
                            }
                        }

                        pDCRT->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                    }
                }
                else {

                    float blurAccSpread = std::clamp(albumBlurAccentAnim.current, 0.0f, 1.12f);
                    if (blurAccW > 0.005f) {
                        float shadowSizePulse = glowPulse * 10.0f * albumBlurSizePulse * revealClamped;
                        float maxOffset = (18.0f * revealClamped + shadowSizePulse) * blurAccSpread;
                        auto DrawAlbumGlowPass = [&](ID2D1Brush* glowBrush) {
                            if (!glowBrush) return;
                            constexpr int GLOW_LAYERS = 28;
                            for (int i = GLOW_LAYERS; i >= 1; --i) {
                                float t = static_cast<float>(i) / static_cast<float>(GLOW_LAYERS);
                                float offset = t * maxOffset;
                                float falloff = (1.0f - t) * (1.0f - t) * 0.82f + (1.0f - t) * 0.18f;
                                float layerAlpha = std::clamp(0.155f * falloff * albumBlurOpacity * g_album_alpha * revealClamped * blurAccW, 0.0f, 1.0f);
                                if (layerAlpha <= 0.0005f) continue;
                                D2D1_ROUNDED_RECT shadowRect = D2D1::RoundedRect(
                                    D2D1::RectF(curImgX - offset, curImgY - offset, curImgX + curImgSize + offset, curImgY + curImgSize + offset),
                                    curImgRadius + offset, curImgRadius + offset);
                                glowBrush->SetOpacity(layerAlpha);
                                pDCRT->FillRoundedRectangle(&shadowRect, glowBrush);
                            }
                            glowBrush->SetOpacity(1.0f);
                            };
                        if (multiActiveNow && spatialTransNow && pCardTransMask && pCardInvTransMask && pSharedTransLayer) {
                            Microsoft::WRL::ComPtr<ID2D1Brush> oldAlbGlowBrush, newAlbGlowBrush;
                            CreateMultiAccentBrush(pDCRT, 255, (float)OVERLAY_W, frame.exactOverlayH, &oldAlbGlowBrush, true, false);
                            CreateMultiAccentBrush(pDCRT, 255, (float)OVERLAY_W, frame.exactOverlayH, &newAlbGlowBrush, false, true);
                            D2D1_RECT_F glowBounds = D2D1::RectF(curImgX - maxOffset - 2.0f, curImgY - maxOffset - 2.0f, curImgX + curImgSize + maxOffset + 2.0f, curImgY + curImgSize + maxOffset + 2.0f);
                            if (oldAlbGlowBrush) {
                                D2D1_LAYER_PARAMETERS lpOld = D2D1::LayerParameters();
                                lpOld.contentBounds = glowBounds;
                                lpOld.opacityBrush = pCardInvTransMask.Get();
                                pDCRT->PushLayer(&lpOld, pSharedTransLayer.Get());
                                DrawAlbumGlowPass(oldAlbGlowBrush.Get());
                                pDCRT->PopLayer();
                            }
                            if (newAlbGlowBrush) {
                                D2D1_LAYER_PARAMETERS lpNew = D2D1::LayerParameters();
                                lpNew.contentBounds = glowBounds;
                                lpNew.opacityBrush = pCardTransMask.Get();
                                pDCRT->PushLayer(&lpNew, pSharedTransLayer.Get());
                                DrawAlbumGlowPass(newAlbGlowBrush.Get());
                                pDCRT->PopLayer();
                            }
                        }
                        else {
                            Microsoft::WRL::ComPtr<ID2D1Brush> albumGlowBrush;
                            if (multiActiveNow) {
                                CreateMultiAccentBrush(pDCRT, 255, (float)OVERLAY_W, frame.exactOverlayH, &albumGlowBrush);
                            }
                            else {
                                CreateColorTransBrush(pDCRT, accentColorAnim, 255, (float)OVERLAY_W, frame.exactOverlayH, &albumGlowBrush);
                            }
                            DrawAlbumGlowPass(albumGlowBrush.Get());
                        }
                    }

                    float blurStaticSpread = std::clamp(albumBlurStaticAnim.current, 0.0f, 1.12f);
                    if (blurStaticW > 0.005f) {
                        float shadowSizePulse = glowPulse * 8.0f * albumBlurSizePulse * revealClamped;
                        for (int i = 8; i >= 1; --i) {
                            float offset = ((float)i * 1.5f * revealClamped + shadowSizePulse) * blurStaticSpread;
                            D2D1_ROUNDED_RECT shadowRect = D2D1::RoundedRect(
                                D2D1::RectF(curImgX - offset, curImgY - offset, curImgX + curImgSize + offset, curImgY + curImgSize + offset),
                                curImgRadius + offset, curImgRadius + offset);
                            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> sBrush;
                            float baseAlpha = (10.0f - (float)i) * 0.015f * albumBlurOpacity * g_album_alpha * revealClamped * blurStaticW;
                            pDCRT->CreateSolidColorBrush(D2D1::ColorF(blurColorAnim.r / 255.0f, blurColorAnim.g / 255.0f, blurColorAnim.b / 255.0f, baseAlpha), &sBrush);
                            pDCRT->FillRoundedRectangle(&shadowRect, sBrush.Get());
                        }
                    }
                }
            }

            auto DrawRoundedD2DImage = [&](ID2D1Bitmap* pD2DBmp, float opacity) {
                if (!pD2DBmp || g_album_alpha <= 0.001f || opacity <= 0.001f) return;
                D2D1_SIZE_F bmpSize = pD2DBmp->GetSize();
                Microsoft::WRL::ComPtr<ID2D1BitmapBrush> pBmpBrush;
                D2D1_BITMAP_BRUSH_PROPERTIES bmpBrushProps = D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP);
                pDCRT->CreateBitmapBrush(pD2DBmp, bmpBrushProps, &pBmpBrush);
                D2D1_MATRIX_3X2_F brushMat = D2D1::Matrix3x2F::Scale(curImgSize / bmpSize.width, curImgSize / bmpSize.height) * D2D1::Matrix3x2F::Translation(curImgX, curImgY);
                pBmpBrush->SetTransform(brushMat);
                pBmpBrush->SetOpacity(opacity * g_album_alpha * revealClamped);
                pDCRT->FillRoundedRectangle(&imgRoundedRect, pBmpBrush.Get());
                };

            if (glowEmitterPass && occludeAlbumInGlow) {

                Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> maskBrush;
                pDCRT->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, g_album_alpha * revealClamped), &maskBrush);
                if (maskBrush) pDCRT->FillRoundedRectangle(&imgRoundedRect, maskBrush.Get());
            }
            else {
                if (s_modernOldD2DBmp) DrawRoundedD2DImage(s_modernOldD2DBmp.Get(), oldAlbumAlpha.current);
                if (s_modernD2DBmp) DrawRoundedD2DImage(s_modernD2DBmp.Get(), 1.0f - oldAlbumAlpha.current);
            }
            pDCRT->SetTransform(orgTransform);
        }

        float curGap = 16.0f * reveal;
        float textX = imgX + curImgSize + curGap; float textW = std::max(40.0f, (cardRight - 20.0f) - textX); float textCX = textX + textW / 2.0f; float textCY = 45.0f;
        D2D1_MATRIX_3X2_F textScale = D2D1::Matrix3x2F::Scale(textScaleAnim.current, textScaleAnim.current, D2D1::Point2F(textCX, textCY));
        pDCRT->SetTransform(textScale * orgTransform);

        float subBaseAlpha = 200.0f + (1.0f - g_bg_alpha) * 50.0f;
        BYTE alphaText = static_cast<BYTE>(std::clamp(textAlphaAnim.current * 255.0f, 0.0f, 255.0f));
        BYTE alphaSub = static_cast<BYTE>(std::clamp(textAlphaAnim.current * subBaseAlpha, 0.0f, 255.0f));

        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> textBrush, artistBrush, timerBrush, sysTimeBrush;
        Microsoft::WRL::ComPtr<ID2D1Brush> accentBrush;
        pDCRT->CreateSolidColorBrush(GetD2DColor(textColorAnim.getColor(alphaText), alphaText), &textBrush);
        pDCRT->CreateSolidColorBrush(GetD2DColor(textColorAnim.getColor(alphaSub), alphaSub), &artistBrush);
        pDCRT->CreateSolidColorBrush(GetD2DColor(textColorAnim.getColor(alphaSub), alphaSub), &timerBrush);
        pDCRT->CreateSolidColorBrush(GetD2DColor(textColorAnim.getColor(alphaSub), alphaSub), &sysTimeBrush);
        if (IsMultiAccentActive()) {
            CreateMultiAccentBrush(pDCRT, 255, (float)OVERLAY_W, (float)frame.currentOverlayH, &accentBrush);
        }
        else {
            CreateColorTransBrush(pDCRT, accentColorAnim, 255, (float)OVERLAY_W, (float)frame.currentOverlayH, &accentBrush);
        }

        D2D1_RECT_F trackRect = D2D1::RectF(textX, 20.0f, textX + textW - 55.0f, 42.0f); D2D1_RECT_F artistRect = D2D1::RectF(textX, 44.0f, textX + textW, 62.0f);

        Microsoft::WRL::ComPtr<ID2D1Brush> emitTextBrush, emitSubBrush;
        if (glowEmitterPass && (emitSongName || emitArtist || emitTime)) {
            if (multiActiveNow) {
                CreateMultiAccentBrush(pDCRT, alphaText, (float)OVERLAY_W, (float)frame.currentOverlayH, &emitTextBrush);
                CreateMultiAccentBrush(pDCRT, static_cast<BYTE>(std::clamp(alphaSub * 0.85f, 0.0f, 255.0f)), (float)OVERLAY_W, (float)frame.currentOverlayH, &emitSubBrush);
            }
            else {
                Gdiplus::Color ac = accentColorAnim.getColor();
                float er = ac.GetR() / 255.0f, eg = ac.GetG() / 255.0f, eb = ac.GetB() / 255.0f;
                float mx = std::max({ er, eg, eb });
                if (mx < 0.36f) { if (mx < 0.04f) er = eg = eb = (lightBgT1 > 0.5f ? 0.42f : 0.72f); else { float k = 0.42f / mx; er = std::min(1.0f, er * k); eg = std::min(1.0f, eg * k); eb = std::min(1.0f, eb * k); } }
                Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> w1, w2;
                pDCRT->CreateSolidColorBrush(D2D1::ColorF(er, eg, eb, alphaText / 255.0f), &w1);
                pDCRT->CreateSolidColorBrush(D2D1::ColorF(er, eg, eb, (alphaSub / 255.0f) * 0.85f), &w2);
                emitTextBrush = w1; emitSubBrush = w2;
            }
        }

        if (!glowEmitterPass || emitSongName) {
            ID2D1Brush* useTrackBrush = (glowEmitterPass && emitTextBrush) ? emitTextBrush.Get() : textBrush.Get();
            DrawRollingText(trackRoll, g_pFontTrack.Get(), useTrackBrush, trackRect);
        }
        if (!glowEmitterPass || emitArtist) {
            ID2D1Brush* useArtistBrush = (glowEmitterPass && emitSubBrush) ? emitSubBrush.Get() : artistBrush.Get();
            if (g_debug_status != L"OK" && g_debug_status != L"OK (MOCK MODE)") {
                if (!glowEmitterPass) {
                    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> debugBrush; pDCRT->CreateSolidColorBrush(D2D1::ColorF(1.0f, 0.4f, 0.4f, 1.0f), &debugBrush);
                    pDCRT->DrawText(g_debug_status.c_str(), (UINT32)g_debug_status.length(), g_pFontNormal.Get(), &artistRect, debugBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                }
            }
            else {
                DrawRollingText(artistRoll, g_pFontArtist.Get(), useArtistBrush, artistRect);
            }
        }
        pDCRT->SetTransform(orgTransform);

        if (!glowEmitterPass || emitTime) {
            ID2D1Brush* useClockBrush = (glowEmitterPass && emitSubBrush) ? emitSubBrush.Get() : sysTimeBrush.Get();
            g_pFontClock->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            DrawRollingTime(sysClockTimer, g_pFontClock.Get(), useClockBrush, cardRight - 20.0f, 20.0f, 8.0f, 14.0f, true);
        }

        float barX = textX; float barY = 74.0f; float barW = textW; float barH = 4.0f; float barRadius = 2.0f;
        if (!glowEmitterPass) {
            D2D1_ROUNDED_RECT railRect = D2D1::RoundedRect(D2D1::RectF(barX, barY, barX + barW, barY + barH), barRadius, barRadius);
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> railBrush; pDCRT->CreateSolidColorBrush(GetD2DColor(textColorAnim.getColor(80), 80), &railBrush);
            pDCRT->FillRoundedRectangle(&railRect, railBrush.Get());
        }

        float activeBarW = barW * progressBarAnim.current;
        if (activeBarW > 0) {
            auto DrawBarGlowLayers = [&](bool useMulti, bool useOld, bool useTarget) {
                if (g_glow_quality != 1) return;
                for (int i = 6; i >= 1; --i) {
                    float offset = (float)i * 1.5f; D2D1_ROUNDED_RECT gRect = D2D1::RoundedRect(D2D1::RectF(barX - offset, barY - offset, barX + activeBarW + offset, barY + barH + offset), barRadius + offset, barRadius + offset);
                    float alphaFactor = (7.0f - (float)i) * 0.05f * barGlowBrightness;
                    BYTE glowA = static_cast<BYTE>(std::clamp(alphaFactor * 255.0f, 0.0f, 255.0f));
                    if (useMulti) {
                        Microsoft::WRL::ComPtr<ID2D1Brush> activeGlowBrush;
                        CreateMultiAccentBrush(pDCRT, glowA, (float)OVERLAY_W, (float)frame.currentOverlayH, &activeGlowBrush, useOld, useTarget);
                        if (activeGlowBrush) pDCRT->FillRoundedRectangle(&gRect, activeGlowBrush.Get());
                    }
                    else {
                        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> activeGlowBrush;
                        pDCRT->CreateSolidColorBrush(GetD2DColor(accentColorAnim.getColor(), glowA), &activeGlowBrush);
                        if (activeGlowBrush) pDCRT->FillRoundedRectangle(&gRect, activeGlowBrush.Get());
                    }
                }
            };
            D2D1_ROUNDED_RECT activeRect = D2D1::RoundedRect(D2D1::RectF(barX, barY, barX + activeBarW, barY + barH), barRadius, barRadius);
            if (multiActiveNow && spatialTransNow && pCardTransMask && pCardInvTransMask && pSharedTransLayer) {
                D2D1_RECT_F barGlowBounds = D2D1::RectF(barX - 12.0f, barY - 12.0f, barX + activeBarW + 12.0f, barY + barH + 12.0f);
                D2D1_LAYER_PARAMETERS lpOld = D2D1::LayerParameters();
                lpOld.contentBounds = barGlowBounds;
                lpOld.opacityBrush = pCardInvTransMask.Get();
                pDCRT->PushLayer(&lpOld, pSharedTransLayer.Get());
                DrawBarGlowLayers(true, true, false);
                pDCRT->PopLayer();

                D2D1_LAYER_PARAMETERS lpNew = D2D1::LayerParameters();
                lpNew.contentBounds = barGlowBounds;
                lpNew.opacityBrush = pCardTransMask.Get();
                pDCRT->PushLayer(&lpNew, pSharedTransLayer.Get());
                DrawBarGlowLayers(true, false, true);
                pDCRT->PopLayer();

                Microsoft::WRL::ComPtr<ID2D1Brush> oldBarBrush, newBarBrush;
                CreateMultiAccentBrush(pDCRT, 255, (float)OVERLAY_W, (float)frame.currentOverlayH, &oldBarBrush, true, false);
                CreateMultiAccentBrush(pDCRT, 255, (float)OVERLAY_W, (float)frame.currentOverlayH, &newBarBrush, false, true);
                if (oldBarBrush) pDCRT->FillRoundedRectangle(&activeRect, oldBarBrush.Get());
                if (newBarBrush) {
                    D2D1_LAYER_PARAMETERS lpBar = D2D1::LayerParameters();
                    lpBar.contentBounds = activeRect.rect;
                    lpBar.opacityBrush = pCardTransMask.Get();
                    pDCRT->PushLayer(&lpBar, pSharedTransLayer.Get());
                    pDCRT->FillRoundedRectangle(&activeRect, newBarBrush.Get());
                    pDCRT->PopLayer();
                }
            }
            else {
                DrawBarGlowLayers(multiActiveNow, false, false);
                if (accentBrush) pDCRT->FillRoundedRectangle(&activeRect, accentBrush.Get());
            }
        }

        if (!glowEmitterPass || emitTime) {
            ID2D1Brush* useTimerBrush = (glowEmitterPass && emitSubBrush) ? emitSubBrush.Get() : timerBrush.Get();
            g_pFontTime->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            DrawRollingTime(progressTimer, g_pFontTime.Get(), useTimerBrush, barX, barY + 6.0f, 7.5f, 14.0f);
            g_pFontTime->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            DrawRollingTime(durationTimer, g_pFontTime.Get(), useTimerBrush, barX + barW, barY + 6.0f, 7.5f, 14.0f, true);
        }

        if (!glowEmitterPass && fetchOutAnim.current < 0.99f) {
            float currentScale = 1.0f + fetchOutAnim.current * 0.4f; BYTE alpha = static_cast<BYTE>(std::clamp(180.0f * (1.0f - fetchOutAnim.current), 0.0f, 255.0f));
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> fetchBrush; pDCRT->CreateSolidColorBrush(glowEmitterPass ? D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha / 255.0f) : GetD2DColor(textColorAnim.getColor(alpha)), &fetchBrush);
            D2D1_RECT_F fetchRect = D2D1::RectF(cardLeft, (float)OVERLAY_H + 4.0f, cardRight, (float)OVERLAY_H + 24.0f);
            float cx = fetchRect.left + (fetchRect.right - fetchRect.left) / 2.0f; float cy = fetchRect.top + (fetchRect.bottom - fetchRect.top) / 2.0f;
            D2D1_MATRIX_3X2_F fetchMat = D2D1::Matrix3x2F::Scale(currentScale, currentScale, D2D1::Point2F(cx, cy)); pDCRT->SetTransform(fetchMat * orgTransform);
            g_pFontNormal->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); pDCRT->DrawText(L"Fetching lyrics...", 18, g_pFontNormal.Get(), fetchRect, fetchBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
            pDCRT->SetTransform(orgTransform);
        }

        bool isLineVisible = frame.hasLyrics || (g_old_lyrics_has && oldLyricsAlphaAnim.current > 0.01f);
        if (!glowEmitterPass && isLineVisible && frame.extensionRatio > 0.01f && fetchOutAnim.current > 0.01f) {
            float lineW = (curCardW - 60.0f) * frame.extensionRatio * fetchOutAnim.current;
            float lineH_thick = 3.0f; float lineX_pos = cardLeft + (curCardW - lineW) / 2.0f; float lineY_pos = OVERLAY_H - 2.0f; float lineRad = 1.5f;
            if (g_glow_quality != 0) {
                Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> lineGlowBrush;
                for (int i = 6; i >= 1; --i) {
                    float offset = (float)i * 1.5f; D2D1_ROUNDED_RECT gLineRect = D2D1::RoundedRect(D2D1::RectF(lineX_pos - offset, lineY_pos - offset, lineX_pos + lineW + offset, lineY_pos + lineH_thick + offset), lineRad + offset, lineRad + offset);
                    float baseAlpha = std::max(0.0f, (15.0f - (float)i * 2.0f) / 255.0f); float finalAlpha = baseAlpha * frame.extensionRatio * fetchOutAnim.current * lineGlowBrightness;
                    pDCRT->CreateSolidColorBrush(GetD2DColor(textColorAnim.getColor(), static_cast<BYTE>(std::clamp(finalAlpha * 255.0f, 0.0f, 255.0f))), &lineGlowBrush);
                    pDCRT->FillRoundedRectangle(&gLineRect, lineGlowBrush.Get());
                }
            }
            D2D1_ROUNDED_RECT coreLine = D2D1::RoundedRect(D2D1::RectF(lineX_pos, lineY_pos, lineX_pos + lineW, lineY_pos + lineH_thick), lineRad, lineRad);
            BYTE lineC = static_cast<BYTE>((textColorAnim.getColor().GetR() > 128) ? 200 : 50); Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> lineBrush;
            pDCRT->CreateSolidColorBrush(D2D1::ColorF(lineC / 255.0f, lineC / 255.0f, lineC / 255.0f, 140.0f * frame.extensionRatio * fetchOutAnim.current / 255.0f), &lineBrush);
            pDCRT->FillRoundedRectangle(&coreLine, lineBrush.Get());
        }

        auto DrawD2DList = [&](const std::vector<LyricDrawInfo>& list, float offsetX, float clipY, float clipH) {
            D2D1_RECT_F clipRect = D2D1::RectF(cardLeft + 2.0f, clipY, cardRight - 2.0f, clipY + clipH);
            pDCRT->PushAxisAlignedClip(&clipRect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

            Microsoft::WRL::ComPtr<ID2D1Layer> pSweepLayer;
            pDCRT->CreateLayer(NULL, &pSweepLayer);

            float widthFitScale = std::clamp(curCardW / (float)OVERLAY_W, 0.72f, 1.0f);
            for (const auto& item : list) {
                if (item.alpha <= 0.01f) continue;
                float cx = cardCX;
                float sx = item.scaleX * widthFitScale;
                float sy = item.scaleY * widthFitScale;
                D2D1_MATRIX_3X2_F itemMat = D2D1::Matrix3x2F::Scale(sx, sy, D2D1::Point2F(cx, item.targetY)) * D2D1::Matrix3x2F::Translation(offsetX, 0.0f) * orgTransform;
                pDCRT->SetTransform(itemMat);

                D2D1_RECT_F textRect = D2D1::RectF(cardLeft + 10.0f, item.targetY - 15.0f, cardRight - 10.0f, item.targetY + 15.0f);

                if (!glowEmitterPass) {
                    float dimFade = (s_render_glow_mode == 0) ? (1.0f - std::clamp(item.glowIntensity, 0.0f, 1.0f)) : 1.0f;
                    float dimAlpha = item.alpha * 0.35f * dimFade;
                    if (dimAlpha > 0.005f) {
                        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> dimBrush;
                        pDCRT->CreateSolidColorBrush(D2D1::ColorF(textColorAnim.getColor().GetR() / 255.0f, textColorAnim.getColor().GetG() / 255.0f, textColorAnim.getColor().GetB() / 255.0f, dimAlpha), &dimBrush);
                        pDCRT->DrawText(item.text.c_str(), (UINT32)item.text.length(), g_pFontLyrics.Get(), &textRect, dimBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                    }
                }

                auto DrawActiveLyricStroke = [&](float strokeAlpha) {
                    if (glowEmitterPass) {
                        if (multiActiveNow) {
                            Microsoft::WRL::ComPtr<ID2D1Brush> mLrcBrush;
                            CreateMultiAccentBrush(pDCRT, static_cast<BYTE>(std::clamp(strokeAlpha * 255.0f, 0.0f, 255.0f)), (float)OVERLAY_W, (float)frame.currentOverlayH, &mLrcBrush);
                            if (mLrcBrush) {
                                pDCRT->DrawText(item.text.c_str(), (UINT32)item.text.length(), g_pFontLyrics.Get(), &textRect, mLrcBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                                return;
                            }
                        }
                        Gdiplus::Color ac = accentColorAnim.getColor();
                        float ar = ac.GetR() / 255.0f, ag = ac.GetG() / 255.0f, ab = ac.GetB() / 255.0f;
                        float mx = std::max({ ar, ag, ab });
                        if (mx < 0.36f) { if (mx < 0.04f) ar = ag = ab = (lightBgT1 > 0.5f ? 0.42f : 0.72f); else { float k = 0.42f / mx; ar = std::min(1.0f, ar * k); ag = std::min(1.0f, ag * k); ab = std::min(1.0f, ab * k); } }
                        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> accEmitBrush;
                        pDCRT->CreateSolidColorBrush(D2D1::ColorF(ar, ag, ab, strokeAlpha), &accEmitBrush);
                        pDCRT->DrawText(item.text.c_str(), (UINT32)item.text.length(), g_pFontLyrics.Get(), &textRect, accEmitBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                        return;
                    }

                    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brightWhiteBrush;
                    pDCRT->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, strokeAlpha), &brightWhiteBrush);
                    pDCRT->DrawText(item.text.c_str(), (UINT32)item.text.length(), g_pFontLyrics.Get(), &textRect, brightWhiteBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                };

                if (s_render_glow_mode == 0) {
                    if (item.glowIntensity > 0.01f) {
                        if (!glowEmitterPass) {
                            float glowAlpha = std::clamp(item.alpha * item.glowIntensity, 0.0f, 1.0f);
                            float cacheW = 800.0f; float cacheH = 100.0f;
                            D2D1_RECT_F destRect = D2D1::RectF(cardCX - cacheW / 2.0f, item.targetY - cacheH / 2.0f, cardCX + cacheW / 2.0f, item.targetY + cacheH / 2.0f);
                            DrawLyricGlow(pDCRT, item, destRect, glowAlpha, (float)frame.currentOverlayH);
                        }
                        DrawActiveLyricStroke(item.alpha * item.glowIntensity);
                    }
                }
                else {
                    if ((item.sweepEnd - item.sweepStart) > 0.001f && pSweepLayer) {

                        float invScale = 1.0f / std::max(0.05f, sx);
                        float localW = curCardW * invScale;
                        float textLeft = cx - (localW / 2.0f) - (120.0f * invScale);
                        float textRight = cx + (localW / 2.0f) + (120.0f * invScale);
                        float totalW = textRight - textLeft;

                        float feather = 80.0f * invScale;
                        float xStart = textLeft + totalW * item.sweepStart - feather;
                        float xEnd = textLeft + totalW * item.sweepEnd + feather;

                        if (xEnd > xStart) {
                            float sweepLen = xEnd - xStart;
                            float fRatio = std::clamp(feather / sweepLen, 0.01f, 0.49f);

                            D2D1_GRADIENT_STOP stops[4] = {
                                { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f) },
                                { fRatio, D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f) },
                                { 1.0f - fRatio, D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f) },
                                { 1.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f) }
                            };

                            Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pStops;
                            pDCRT->CreateGradientStopCollection(stops, 4, &pStops);

                            Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> pMaskBrush;
                            pDCRT->CreateLinearGradientBrush(
                                D2D1::LinearGradientBrushProperties(D2D1::Point2F(xStart, item.targetY), D2D1::Point2F(xEnd, item.targetY)),
                                pStops.Get(), &pMaskBrush
                            );

                            D2D1_LAYER_PARAMETERS layerParams = D2D1::LayerParameters();
                            layerParams.contentBounds = D2D1::InfiniteRect();
                            layerParams.opacityBrush = pMaskBrush.Get();

                            pDCRT->PushLayer(&layerParams, pSweepLayer.Get());

                            if (!glowEmitterPass) {
                                float glowAlpha = std::clamp(item.alpha * item.glowIntensity, 0.0f, 1.0f);
                                float cacheW = 800.0f; float cacheH = 100.0f;
                                D2D1_RECT_F destRect = D2D1::RectF(cardCX - cacheW / 2.0f, item.targetY - cacheH / 2.0f, cardCX + cacheW / 2.0f, item.targetY + cacheH / 2.0f);
                                DrawLyricGlow(pDCRT, item, destRect, glowAlpha, (float)frame.currentOverlayH);
                            }

                            DrawActiveLyricStroke(glowEmitterPass ? std::clamp(item.alpha * item.glowIntensity, 0.0f, 1.0f) : item.alpha);

                            pDCRT->PopLayer();
                        }
                    }
                }

                pDCRT->SetTransform(orgTransform);
            }
            pDCRT->PopAxisAlignedClip();
            };

            if (frame.currentOverlayH > OVERLAY_H + 5) {
                float lyricsAreaY = OVERLAY_H - 2.0f + 5.0f; float lyricsAreaH = frame.currentOverlayH - lyricsAreaY - 2.0f; float modeVal = modeAnim.current;
                if (modeVal < 0.999f) DrawD2DList(frame.list2D, -(modeVal * overlayW), lyricsAreaY, lyricsAreaH);
                if (modeVal > 0.001f) DrawD2DList(frame.list3D, (1.0f - modeVal) * overlayW, lyricsAreaY, lyricsAreaH);
            }

            if (pushedCardClip) {
                pDCRT->PopLayer();
            }
        };

    auto RenderScene2 = [&](ID2D1DCRenderTarget* pDCRT, IDWriteFactory* pDWriteFactory, const FrameData& frame, bool glowEmitterPass = false) {
        pDCRT->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        pDCRT->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

        float globalScale = 0.85f;
        D2D1_MATRIX_3X2_F orgTransform = D2D1::Matrix3x2F::Scale(globalScale, globalScale, D2D1::Point2F((float)OVERLAY_W / 2.0f, (float)OVERLAY_H / 2.0f));

        Gdiplus::Color txtCol = textColorAnim.getColor();
        float txtR = txtCol.GetR() / 255.0f; float txtG = txtCol.GetG() / 255.0f; float txtB = txtCol.GetB() / 255.0f;

        Gdiplus::Color accGdi = accentColorAnim.getColor();
        float accR = accGdi.GetR() / 255.0f; float accG = accGdi.GetG() / 255.0f; float accB = accGdi.GetB() / 255.0f;

        bool isTextBlack = (txtCol.GetR() < 100 && txtCol.GetG() < 100 && txtCol.GetB() < 100);
        float shadowR = isTextBlack ? 1.0f : 0.0f;
        float shadowG = isTextBlack ? 1.0f : 0.0f;
        float shadowB = isTextBlack ? 1.0f : 0.0f;
        BYTE shadowByte = isTextBlack ? 255 : 0;

        float uiShadowAlpha = isTextBlack ? 0.35f : 0.8f;
        float uiGlowAlpha = isTextBlack ? 0.5f : 1.0f;
        float lrcShadowMult = isTextBlack ? 0.5f : 1.5f;
        float lrcGlowMult = isTextBlack ? 0.6f : 1.0f;

        auto measureScale = [&](const std::wstring& text, IDWriteTextFormat* format) {
            Microsoft::WRL::ComPtr<IDWriteTextLayout> pLayout; pDWriteFactory->CreateTextLayout(text.c_str(), (UINT32)text.length(), format, 10000.0f, 100.0f, &pLayout);
            if (!pLayout) return 1.0f; DWRITE_TEXT_METRICS metrics; pLayout->GetMetrics(&metrics);
            float maxW = (float)OVERLAY_W - 20.0f;
            return (metrics.width > maxW) ? (maxW / metrics.width) : 1.0f;
            };

        auto DrawAllUI = [&](ID2D1RenderTarget* rt, D2D1_COLOR_F baseColor, ID2D1Brush* overrideBrush = nullptr) {
            auto drawWithAlpha = [&](const std::wstring& str, IDWriteTextFormat* fmt, const D2D1_RECT_F& rc, float alphaMul) {
                if (overrideBrush) {
                    overrideBrush->SetOpacity(std::clamp(alphaMul, 0.0f, 1.0f));
                    rt->DrawText(str.c_str(), (UINT32)str.length(), fmt, &rc, overrideBrush, D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                    overrideBrush->SetOpacity(1.0f);
                }
                else {
                    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> b;
                    rt->CreateSolidColorBrush(D2D1::ColorF(baseColor.r, baseColor.g, baseColor.b, baseColor.a * alphaMul), &b);
                    rt->DrawText(str.c_str(), (UINT32)str.length(), fmt, &rc, b.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                }
                };

            auto DrawFadingRollingText = [&](const std::wstring& currentText, const std::wstring& targetText, float animProgress, IDWriteTextFormat* format, const D2D1_RECT_F& rect, float baseAlpha) {
                if (baseAlpha <= 0.01f) return;
                if (trackRoll.isSettled() && artistRoll.isSettled()) { drawWithAlpha(targetText, format, rect, baseAlpha); return; }

                float slideDist = (rect.bottom - rect.top) * 1.0f;
                float oldAlpha = trackRoll.hasPassedTarget ? 0.0f : (baseAlpha * std::clamp(1.0f - animProgress, 0.0f, 1.0f));
                if (oldAlpha > 0.01f) {
                    float oldY = animProgress * slideDist; D2D1_RECT_F oldRect = D2D1::RectF(rect.left, rect.top - oldY, rect.right, rect.bottom - oldY);
                    drawWithAlpha(currentText, format, oldRect, oldAlpha);
                }
                float newAlpha = trackRoll.hasPassedTarget ? baseAlpha : (baseAlpha * std::clamp(animProgress, 0.0f, 1.0f));
                if (newAlpha > 0.01f) {
                    float newY = (1.0f - animProgress) * slideDist; D2D1_RECT_F newRect = D2D1::RectF(rect.left, rect.top + newY, rect.right, rect.bottom + newY);
                    drawWithAlpha(targetText, format, newRect, newAlpha);
                }
                };

            auto DrawFadingRollingTime = [&](RollingTimeRenderer& timer, IDWriteTextFormat* format, float startX, float startY, float digitW, float digitH, float alpha, bool rightAlign = false) {
                float totalW = 4.5f * digitW; float x = rightAlign ? (startX - totalW) : startX;
                auto renderDigit = [&](RollingDigitAnimation& anim, float dx, int base) {
                    float val = anim.current; int num1 = static_cast<int>(floor(val)) % base; if (num1 < 0) num1 += base; int num2 = (num1 + 1) % base; float off = val - floor(val);
                    std::wstring n1 = std::to_wstring(num1); std::wstring n2 = std::to_wstring(num2);
                    g_pFontTimeClean->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING); float slideDist = digitH * 1.0f;
                    float alpha1 = alpha * (1.0f - off);
                    if (alpha1 > 0.01f) {
                        D2D1_RECT_F r1 = D2D1::RectF(dx, startY - off * slideDist, dx + digitW, startY + digitH - off * slideDist);
                        drawWithAlpha(n1, format, r1, alpha1);
                    }
                    float alpha2 = alpha * off;
                    if (alpha2 > 0.01f) {
                        D2D1_RECT_F r2 = D2D1::RectF(dx, startY + slideDist - off * slideDist, dx + digitW, startY + digitH + slideDist - off * slideDist);
                        drawWithAlpha(n2, format, r2, alpha2);
                    }
                    };

                rt->PushAxisAlignedClip(D2D1::RectF(x - 30.0f, startY, x + totalW + 30.0f, startY + digitH), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                renderDigit(timer.m1, x, 10); renderDigit(timer.m2, x + digitW, 10);
                g_pFontTimeClean->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                D2D1_RECT_F colonRect = D2D1::RectF(x + digitW * 2.0f, startY, x + digitW * 2.5f, startY + digitH);
                drawWithAlpha(L":", format, colonRect, alpha);
                renderDigit(timer.s1, x + digitW * 2.5f, 6); renderDigit(timer.s2, x + digitW * 3.5f, 10);
                rt->PopAxisAlignedClip();
                };

            float cx = (float)OVERLAY_W / 2.0f;
            std::wstring curTrackArtist = trackRoll.currentText + L" - " + artistRoll.currentText;
            std::wstring tgtTrackArtist = trackRoll.targetText + L" - " + artistRoll.targetText;

            D2D1_RECT_F headerRect = D2D1::RectF(0.0f, 20.0f, (float)OVERLAY_W, 50.0f);
            float headerScale = measureScale(tgtTrackArtist, g_pFontHeaderClean.Get()) * textScaleAnim.current;

            rt->SetTransform(D2D1::Matrix3x2F::Scale(headerScale, headerScale, D2D1::Point2F(cx, 35.0f)) * orgTransform);
            DrawFadingRollingText(curTrackArtist, tgtTrackArtist, trackRoll.rollAnim.current, g_pFontHeaderClean.Get(), headerRect, textAlphaAnim.current);

            rt->SetTransform(D2D1::Matrix3x2F::Scale(textScaleAnim.current, textScaleAnim.current, D2D1::Point2F(cx, 65.0f)) * orgTransform);
            float timeY = 55.0f; float digitW = 7.5f; float digitH = 15.0f;
            DrawFadingRollingTime(progressTimer, g_pFontTimeClean.Get(), cx - 12.0f, timeY, digitW, digitH, textAlphaAnim.current, true);
            g_pFontTimeClean->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);

            drawWithAlpha(L"/", g_pFontTimeClean.Get(), D2D1::RectF(cx - 12.0f, timeY, cx + 12.0f, timeY + digitH), textAlphaAnim.current * 0.6f);

            DrawFadingRollingTime(durationTimer, g_pFontTimeClean.Get(), cx + 12.0f, timeY, digitW, digitH, textAlphaAnim.current, false);
            rt->SetTransform(orgTransform);
            };

        struct UICacheState {
            float trackAnim, progM1, progM2, progS1, progS2;
            float durM1, durM2, durS1, durS2, alpha, scale;
            BYTE tR, tG, tB, aR, aG, aB;
            float sR, sG, sB, shadowAlpha, glowAlpha;
            bool multiAccent;
            int multiPhaseStep;
            int multiRotDeg;
            int multiBlendStep;
            int glowQuality;
            std::wstring curTrack, tgtTrack, curArtist, tgtArtist;

            bool operator!=(const UICacheState& o) const {
                return std::abs(trackAnim - o.trackAnim) > 0.001f ||
                    std::abs(progM1 - o.progM1) > 0.001f || std::abs(progM2 - o.progM2) > 0.001f ||
                    std::abs(progS1 - o.progS1) > 0.001f || std::abs(progS2 - o.progS2) > 0.001f ||
                    std::abs(durM1 - o.durM1) > 0.001f || std::abs(durM2 - o.durM2) > 0.001f ||
                    std::abs(durS1 - o.durS1) > 0.001f || std::abs(durS2 - o.durS2) > 0.001f ||
                    std::abs(alpha - o.alpha) > 0.001f || std::abs(scale - o.scale) > 0.001f ||
                    tR != o.tR || tG != o.tG || tB != o.tB || aR != o.aR || aG != o.aG || aB != o.aB ||
                    std::abs(sR - o.sR) > 0.001f || std::abs(sG - o.sG) > 0.001f || std::abs(sB - o.sB) > 0.001f ||
                    std::abs(shadowAlpha - o.shadowAlpha) > 0.001f || std::abs(glowAlpha - o.glowAlpha) > 0.001f ||
                    multiAccent != o.multiAccent || multiPhaseStep != o.multiPhaseStep || multiRotDeg != o.multiRotDeg ||
                    multiBlendStep != o.multiBlendStep || glowQuality != o.glowQuality ||
                    curTrack != o.curTrack || tgtTrack != o.tgtTrack ||
                    curArtist != o.curArtist || tgtArtist != o.tgtArtist;
            }
        };

        static Microsoft::WRL::ComPtr<ID2D1BitmapRenderTarget> s_uiShadowRT;
        static Microsoft::WRL::ComPtr<ID2D1BitmapRenderTarget> s_uiGlowRT;
        static Microsoft::WRL::ComPtr<ID2D1BitmapRenderTarget> s_uiCompRT;
        static int s_lastH = 0;
        static uint64_t s_lastCleanRtGen = 0;
        static UICacheState s_lastUIState = {};

        bool rtRecreated = false;
        if (!s_uiShadowRT || s_lastH != frame.currentOverlayH || s_lastCleanRtGen != g_rtGeneration) {
            s_uiShadowRT.Reset();
            s_uiGlowRT.Reset();
            s_uiCompRT.Reset();
            D2D1_SIZE_F size = D2D1::SizeF((float)OVERLAY_W, (float)frame.currentOverlayH);
            pDCRT->CreateCompatibleRenderTarget(size, &s_uiShadowRT);
            pDCRT->CreateCompatibleRenderTarget(size, &s_uiGlowRT);
            pDCRT->CreateCompatibleRenderTarget(size, &s_uiCompRT);
            if (s_uiShadowRT) {
                s_uiShadowRT->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
                if (pSmoothTextParams) s_uiShadowRT->SetTextRenderingParams(pSmoothTextParams.Get());
            }
            if (s_uiGlowRT) {
                s_uiGlowRT->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
                if (pSmoothTextParams) s_uiGlowRT->SetTextRenderingParams(pSmoothTextParams.Get());
            }
            s_lastH = frame.currentOverlayH;
            s_lastCleanRtGen = g_rtGeneration;
            rtRecreated = true;
        }

        const int effGlow = GetEffectiveGlowQuality();
        bool cleanMultiActive = IsMultiAccentActive();
        UICacheState currentState = {
            trackRoll.rollAnim.current, progressTimer.m1.current, progressTimer.m2.current, progressTimer.s1.current, progressTimer.s2.current,
            durationTimer.m1.current, durationTimer.m2.current, durationTimer.s1.current, durationTimer.s2.current, textAlphaAnim.current, textScaleAnim.current,
            static_cast<BYTE>(txtR * 255.0f), static_cast<BYTE>(txtG * 255.0f), static_cast<BYTE>(txtB * 255.0f),
            static_cast<BYTE>(accR * 255.0f), static_cast<BYTE>(accG * 255.0f), static_cast<BYTE>(accB * 255.0f),
            shadowR, shadowG, shadowB, uiShadowAlpha, uiGlowAlpha,
            cleanMultiActive,
            cleanMultiActive ? static_cast<int>(multiAccentGradPhase * 0.5f) : 0,
            cleanMultiActive ? static_cast<int>(std::round(g_multi_accent_rotation)) : 0,
            static_cast<int>(std::round(std::clamp(multiAccentBlendAnim.current, 0.0f, 1.0f) * 255.0f)),
            effGlow,
            trackRoll.currentText, trackRoll.targetText, artistRoll.currentText, artistRoll.targetText
        };

        bool needsUIUpdate = rtRecreated || (currentState != s_lastUIState);

        if (!glowEmitterPass && s_uiShadowRT && s_uiGlowRT && s_uiCompRT) {
            Microsoft::WRL::ComPtr<ID2D1DeviceContext> pCompCtx;
            s_uiCompRT.As(&pCompCtx);

            if (pCompCtx) {

                if (needsUIUpdate) {
                    s_uiShadowRT->BeginDraw();
                    s_uiShadowRT->Clear(D2D1::ColorF(0, 0, 0, 0));
                    DrawAllUI(s_uiShadowRT.Get(), D2D1::ColorF(shadowR, shadowG, shadowB, uiShadowAlpha));
                    s_uiShadowRT->EndDraw();

                    if (effGlow == 1) {
                        s_uiGlowRT->BeginDraw();
                        s_uiGlowRT->Clear(D2D1::ColorF(0, 0, 0, 0));
                        if (cleanMultiActive) {
                            Microsoft::WRL::ComPtr<ID2D1Brush> pMultiGlowBrush;
                            CreateMultiAccentBrush(s_uiGlowRT.Get(), static_cast<BYTE>(std::clamp(uiGlowAlpha * 255.0f, 0.0f, 255.0f)), (float)OVERLAY_W, (float)frame.currentOverlayH, &pMultiGlowBrush);
                            DrawAllUI(s_uiGlowRT.Get(), D2D1::ColorF(accR, accG, accB, uiGlowAlpha), pMultiGlowBrush.Get());
                        }
                        else {
                            DrawAllUI(s_uiGlowRT.Get(), D2D1::ColorF(accR, accG, accB, uiGlowAlpha));
                        }
                        s_uiGlowRT->EndDraw();
                    }

                    pCompCtx->BeginDraw();
                    pCompCtx->Clear(D2D1::ColorF(0, 0, 0, 0));
                    pCompCtx->SetTransform(D2D1::Matrix3x2F::Identity());

                    Microsoft::WRL::ComPtr<ID2D1Effect> shadowBlur;
                    pCompCtx->CreateEffect(CLSID_D2D1GaussianBlur, &shadowBlur);
                    Microsoft::WRL::ComPtr<ID2D1Bitmap> shadowBmp;
                    s_uiShadowRT->GetBitmap(&shadowBmp);
                    shadowBlur->SetInput(0, shadowBmp.Get());
                    shadowBlur->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, 3.5f);
                    pCompCtx->DrawImage(shadowBlur.Get());

                    if (effGlow == 1) {
                        Microsoft::WRL::ComPtr<ID2D1Effect> glowBlur;
                        pCompCtx->CreateEffect(CLSID_D2D1GaussianBlur, &glowBlur);
                        Microsoft::WRL::ComPtr<ID2D1Bitmap> glowBmp;
                        s_uiGlowRT->GetBitmap(&glowBmp);
                        glowBlur->SetInput(0, glowBmp.Get());
                        glowBlur->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, 6.0f);
                        pCompCtx->DrawImage(glowBlur.Get(), D2D1_INTERPOLATION_MODE_LINEAR, D2D1_COMPOSITE_MODE_PLUS);
                    }
                    pCompCtx->EndDraw();

                    s_lastUIState = currentState;
                }

                pDCRT->SetTransform(D2D1::Matrix3x2F::Identity());
                Microsoft::WRL::ComPtr<ID2D1Bitmap> finalCompBmp;
                s_uiCompRT->GetBitmap(&finalCompBmp);
                pDCRT->DrawBitmap(finalCompBmp.Get(), D2D1::RectF(0, 0, (float)OVERLAY_W, (float)frame.currentOverlayH));
            }
        }

        if (glowEmitterPass) {
            if (cleanMultiActive) {
                Microsoft::WRL::ComPtr<ID2D1Brush> pMultiEmit;
                CreateMultiAccentBrush(pDCRT, static_cast<BYTE>(std::clamp(uiGlowAlpha * 255.0f, 0.0f, 255.0f)), (float)OVERLAY_W, (float)frame.currentOverlayH, &pMultiEmit);
                DrawAllUI(pDCRT, D2D1::ColorF(1.0f, 1.0f, 1.0f, uiGlowAlpha), pMultiEmit.Get());
            }
            else {
                float er = accR, eg = accG, eb = accB;
                float mx = std::max({ er, eg, eb });
                if (mx < 0.36f) { if (mx < 0.04f) er = eg = eb = 0.72f; else { float k = 0.42f / mx; er = std::min(1.0f, er * k); eg = std::min(1.0f, eg * k); eb = std::min(1.0f, eb * k); } }
                DrawAllUI(pDCRT, D2D1::ColorF(er, eg, eb, uiGlowAlpha));
            }
        }
        else {
            DrawAllUI(pDCRT, D2D1::ColorF(txtR, txtG, txtB, 1.0f));
        }

        auto DrawLyrics = [&](const std::vector<LyricDrawInfo>& list, float offsetX, float globalAlpha) {
            if (globalAlpha <= 0.001f) return;

            float clipY = OVERLAY_H - 45.0f;
            float clipH = frame.currentOverlayH - clipY;
            if (clipH <= 5.0f) return;

            D2D1_RECT_F clipRect = D2D1::RectF(-2000.0f, clipY, (float)OVERLAY_W + 2000.0f, clipY + clipH);
            pDCRT->PushAxisAlignedClip(&clipRect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

            float lyricShiftY = -35.0f;
            Microsoft::WRL::ComPtr<ID2D1Layer> pSweepLayer;
            pDCRT->CreateLayer(NULL, &pSweepLayer);

            for (const auto& item : list) {
                float finalAlpha = item.alpha * globalAlpha;
                if (finalAlpha <= 0.01f) continue;

                float cx = (float)OVERLAY_W / 2.0f;
                pDCRT->SetTransform(D2D1::Matrix3x2F::Scale(item.scaleX, item.scaleY, D2D1::Point2F(cx, item.targetY)) * D2D1::Matrix3x2F::Translation(offsetX, lyricShiftY) * orgTransform);
                D2D1_RECT_F textRect = D2D1::RectF(10.0f, item.targetY - 15.0f, (float)OVERLAY_W - 10.0f, item.targetY + 15.0f);

                if (!glowEmitterPass) {
                    ID2D1Bitmap* pShadowBmp = GetOrCreateLyricGlowBitmap(pDCRT, item.trackName, item.text, shadowByte, shadowByte, shadowByte);
                    if (pShadowBmp) {
                        float cacheW = 800.0f; float cacheH = 100.0f;
                        D2D1_RECT_F destRect = D2D1::RectF((OVERLAY_W - cacheW) / 2.0f, item.targetY - cacheH / 2.0f, (OVERLAY_W + cacheW) / 2.0f, item.targetY + cacheH / 2.0f);
                        pDCRT->DrawBitmap(pShadowBmp, destRect, std::clamp(finalAlpha * lrcShadowMult, 0.0f, 1.0f), D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                    }

                    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> dimBrush;
                    pDCRT->CreateSolidColorBrush(D2D1::ColorF(txtR, txtG, txtB, finalAlpha * 0.35f), &dimBrush);
                    pDCRT->DrawText(item.text.c_str(), (UINT32)item.text.length(), g_pFontLyrics.Get(), &textRect, dimBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                }

                auto DrawCleanActiveStroke = [&](float strokeAlpha) {
                    if (glowEmitterPass) {
                        if (cleanMultiActive) {
                            Microsoft::WRL::ComPtr<ID2D1Brush> mLrc;
                            CreateMultiAccentBrush(pDCRT, static_cast<BYTE>(std::clamp(strokeAlpha * 255.0f, 0.0f, 255.0f)), (float)OVERLAY_W, (float)frame.currentOverlayH, &mLrc);
                            if (mLrc) {
                                pDCRT->DrawText(item.text.c_str(), (UINT32)item.text.length(), g_pFontLyrics.Get(), &textRect, mLrc.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                                return;
                            }
                        }
                        float ar = accR, ag = accG, ab = accB;
                        float mx = std::max({ ar, ag, ab });
                        if (mx < 0.36f) { if (mx < 0.04f) ar = ag = ab = 0.72f; else { float k = 0.42f / mx; ar = std::min(1.0f, ar * k); ag = std::min(1.0f, ag * k); ab = std::min(1.0f, ab * k); } }
                        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> accEmit;
                        pDCRT->CreateSolidColorBrush(D2D1::ColorF(ar, ag, ab, strokeAlpha), &accEmit);
                        pDCRT->DrawText(item.text.c_str(), (UINT32)item.text.length(), g_pFontLyrics.Get(), &textRect, accEmit.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                        return;
                    }
                    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brightWhiteBrush;
                    pDCRT->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, strokeAlpha), &brightWhiteBrush);
                    pDCRT->DrawText(item.text.c_str(), (UINT32)item.text.length(), g_pFontLyrics.Get(), &textRect, brightWhiteBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                };

                if (s_render_glow_mode == 0) {
                    if (item.glowIntensity > 0.01f) {
                        if (!glowEmitterPass) {
                            float glowAlpha = std::clamp(finalAlpha * item.glowIntensity * lrcGlowMult, 0.0f, 1.0f);
                            float cacheW = 800.0f; float cacheH = 100.0f;
                            D2D1_RECT_F destRect = D2D1::RectF((OVERLAY_W - cacheW) / 2.0f, item.targetY - cacheH / 2.0f, (OVERLAY_W + cacheW) / 2.0f, item.targetY + cacheH / 2.0f);
                            DrawLyricGlow(pDCRT, item, destRect, glowAlpha, (float)frame.currentOverlayH);
                        }
                        DrawCleanActiveStroke(finalAlpha * item.glowIntensity);
                    }
                }
                else {
                    if (item.sweepEnd - item.sweepStart > 0.001f && pSweepLayer) {
                        float invScale = 1.0f / item.scaleX;
                        float localW = OVERLAY_W * invScale;
                        float textLeft = cx - (localW / 2.0f) - (120.0f * invScale);
                        float textRight = cx + (localW / 2.0f) + (120.0f * invScale);
                        float totalW = textRight - textLeft;
                        float feather = 80.0f * invScale;
                        float xStart = textLeft + totalW * item.sweepStart - feather;
                        float xEnd = textLeft + totalW * item.sweepEnd + feather;

                        if (xEnd > xStart) {
                            float sweepLen = xEnd - xStart;
                            float fRatio = std::clamp(feather / sweepLen, 0.01f, 0.49f);
                            D2D1_GRADIENT_STOP stops[4] = {
                                { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f) },
                                { fRatio, D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f) },
                                { 1.0f - fRatio, D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f) },
                                { 1.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f) }
                            };
                            Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pStops;
                            pDCRT->CreateGradientStopCollection(stops, 4, &pStops);
                            Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> pMaskBrush;
                            pDCRT->CreateLinearGradientBrush(
                                D2D1::LinearGradientBrushProperties(D2D1::Point2F(xStart, item.targetY), D2D1::Point2F(xEnd, item.targetY)),
                                pStops.Get(), &pMaskBrush
                            );
                            D2D1_LAYER_PARAMETERS layerParams = D2D1::LayerParameters();
                            layerParams.contentBounds = D2D1::InfiniteRect();
                            layerParams.opacityBrush = pMaskBrush.Get();

                            pDCRT->PushLayer(&layerParams, pSweepLayer.Get());
                            if (!glowEmitterPass) {
                                float glowAlpha = std::clamp(finalAlpha * item.glowIntensity * lrcGlowMult, 0.0f, 1.0f);
                                float cacheW = 800.0f; float cacheH = 100.0f;
                                D2D1_RECT_F destRect = D2D1::RectF((OVERLAY_W - cacheW) / 2.0f, item.targetY - cacheH / 2.0f, (OVERLAY_W + cacheW) / 2.0f, item.targetY + cacheH / 2.0f);
                                DrawLyricGlow(pDCRT, item, destRect, glowAlpha, (float)frame.currentOverlayH);
                            }
                            DrawCleanActiveStroke(glowEmitterPass ? std::clamp(finalAlpha * item.glowIntensity * lrcGlowMult, 0.0f, 1.0f) : finalAlpha);
                            pDCRT->PopLayer();
                        }
                    }
                }
                pDCRT->SetTransform(orgTransform);
            }
            pDCRT->PopAxisAlignedClip();
            };

        if (frame.currentOverlayH > OVERLAY_H + 5) {
            float modeVal = modeAnim.current;
            if (modeVal < 0.999f) DrawLyrics(frame.list2D, -(modeVal * (float)OVERLAY_W * 1.5f), std::clamp(1.0f - modeVal, 0.0f, 1.0f));
            if (modeVal > 0.001f) DrawLyrics(frame.list3D, (1.0f - modeVal) * (float)OVERLAY_W * 1.5f, std::clamp(modeVal, 0.0f, 1.0f));
        }

        pDCRT->SetTransform(D2D1::Matrix3x2F::Identity());
        };

    auto RenderScene3 = [&](ID2D1DCRenderTarget* pDCRT, IDWriteFactory* pDWriteFactory, const FrameData& frame, bool glowEmitterPass = false) {
        Microsoft::WRL::ComPtr<ID2D1Factory> pD2DFactory; if (pDCRT) pDCRT->GetFactory(&pD2DFactory);
        pDCRT->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE); pDCRT->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

        static Gdiplus::Bitmap* lastGdiPtr = nullptr; static Microsoft::WRL::ComPtr<ID2D1Bitmap> currentD2DBitmap; static Microsoft::WRL::ComPtr<ID2D1Bitmap> oldD2DBitmap;
        auto GetOrCreateD2DBitmap = [&](Gdiplus::Bitmap* gdiBmp, Microsoft::WRL::ComPtr<ID2D1Bitmap>& outBmp) {
            if (!gdiBmp) return; UINT w = gdiBmp->GetWidth(); UINT h = gdiBmp->GetHeight();
            Gdiplus::Rect rect(0, 0, w, h); Gdiplus::BitmapData bmpData;
            if (gdiBmp->LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &bmpData) == Gdiplus::Ok) {
                D2D1_SIZE_U size = D2D1::SizeU(w, h); D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
                pDCRT->CreateBitmap(size, bmpData.Scan0, bmpData.Stride, &props, &outBmp); gdiBmp->UnlockBits(&bmpData);
            }
            };

        if (g_album_art.get() != lastGdiPtr) { lastGdiPtr = g_album_art.get(); currentD2DBitmap.Reset(); GetOrCreateD2DBitmap(g_album_art.get(), currentD2DBitmap); }

        Gdiplus::Color txtCol = textColorAnim.getColor(); Gdiplus::Color accCol = accentColorAnim.getColor(); Gdiplus::Color bgCol = bgColorAnim.getColor();
        float txtR = txtCol.GetR() / 255.0f; float txtG = txtCol.GetG() / 255.0f; float txtB = txtCol.GetB() / 255.0f;
        float accR = accCol.GetR() / 255.0f; float accG = accCol.GetG() / 255.0f; float accB = accCol.GetB() / 255.0f;
        float bgR = bgCol.GetR() / 255.0f;   float bgG = bgCol.GetG() / 255.0f;   float bgB = bgCol.GetB() / 255.0f;

        static auto lastTime = std::chrono::steady_clock::now();
        static float currentRotation = 0.0f; static float rotationSpeed = 0.0f; static float armLift = 1.0f;
        static float recordSwapProgress = 1.0f; static bool isSwapping = false; static std::wstring lastTrackName = L"";
        static int lastProgress = frame.progress_ms;

        bool playing = g_spotify_overlay_state.is_playing;
        if (!glowEmitterPass) {
            auto now = std::chrono::steady_clock::now();
            float rawDt = std::chrono::duration<float>(now - lastTime).count(); lastTime = now; if (rawDt > 0.1f) rawDt = 0.016f;
            float dt = std::clamp(rawDt * GetAnimSpeedMultiplier(), 0.0001f, 0.12f);

            std::wstring curTrack = Utf8ToWide(g_spotify_overlay_state.current_track.track_name);
            if (!curTrack.empty() && curTrack != lastTrackName) { lastTrackName = curTrack; isSwapping = true; recordSwapProgress = 0.0f; oldD2DBitmap = currentD2DBitmap; }
            int progressDiff = frame.progress_ms - lastProgress; if (std::abs(progressDiff) > 1000) { currentRotation += (progressDiff / 10000.0f) * 360.0f; } lastProgress = frame.progress_ms;

            if (isSwapping) {
                armLift += (1.0f - armLift) * 8.0f * dt;
                if (armLift > 0.8f) { recordSwapProgress += dt * 0.5f; if (recordSwapProgress >= 1.0f) { recordSwapProgress = 1.0f; isSwapping = false; } }
            }
            else { float targetArmLift = playing ? 0.0f : 1.0f; armLift += (targetArmLift - armLift) * 6.0f * dt; }

            float targetSpeed = (playing && !isSwapping) ? 36.0f : 0.0f; rotationSpeed += (targetSpeed - rotationSpeed) * 3.0f * dt; currentRotation += rotationSpeed * dt;
        }

        auto GetD2DColor = [](const Gdiplus::Color& c, BYTE alpha = 255) { return D2D1::ColorF(c.GetR() / 255.0f, c.GetG() / 255.0f, c.GetB() / 255.0f, (c.GetA() == 255 ? alpha : c.GetA()) / 255.0f); };

        auto DrawShadowText = [&](const std::wstring& text, UINT32 len, IDWriteTextFormat* format, const D2D1_RECT_F& rect, ID2D1Brush* brush) {
            if (!glowEmitterPass) {
                Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> shadowBrush; float baseAlpha = brush->GetOpacity();
                pDCRT->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, baseAlpha * 0.5f), &shadowBrush);
                D2D1_RECT_F sRect = D2D1::RectF(rect.left - 1.5f, rect.top + 1.5f, rect.right - 1.5f, rect.bottom + 1.5f);
                pDCRT->DrawText(text.c_str(), len, format, &sRect, shadowBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
            }
            pDCRT->DrawText(text.c_str(), len, format, &rect, brush, D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
            };

        auto DrawRollingText = [&](RollingTextRenderer& roller, IDWriteTextFormat* pFormat, ID2D1Brush* pBrush, const D2D1_RECT_F& rect) {
            if (roller.isSettled()) { DrawShadowText(roller.targetText, (UINT32)roller.targetText.length(), pFormat, rect, pBrush); return; }
            float overshootPad = roller.hasPassedTarget ? 10.0f : 0.0f;
            D2D1_RECT_F clipRect = D2D1::RectF(rect.left, rect.top - overshootPad, rect.right, rect.bottom + overshootPad);
            pDCRT->PushAxisAlignedClip(&clipRect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            float h = rect.bottom - rect.top; float yOffset = roller.rollAnim.current * h;
            if (!roller.hasPassedTarget && roller.rollAnim.current < 1.0f) {
                D2D1_RECT_F oldRect = D2D1::RectF(rect.left, rect.top - yOffset, rect.right, rect.bottom - yOffset);
                DrawShadowText(roller.currentText, (UINT32)roller.currentText.length(), pFormat, oldRect, pBrush);
            }
            D2D1_RECT_F newRect = D2D1::RectF(rect.left, rect.top + (h - yOffset), rect.right, rect.bottom + (h - yOffset));
            DrawShadowText(roller.targetText, (UINT32)roller.targetText.length(), pFormat, newRect, pBrush);
            pDCRT->PopAxisAlignedClip();
            };

        auto DrawRollingTime = [&](RollingTimeRenderer& timer, IDWriteTextFormat* pFormat, ID2D1Brush* pBrush, float startX, float startY, float digitW, float digitH, bool rightAlign = false) {
            float totalW = 4.5f * digitW; float x = rightAlign ? (startX - totalW) : startX;
            auto renderDigit = [&](RollingDigitAnimation& anim, float dx, int base) {
                float val = anim.current; int num1 = static_cast<int>(floor(val)) % base; if (num1 < 0) num1 += base; int num2 = (num1 + 1) % base; float off = val - floor(val);
                D2D1_RECT_F digitRect = D2D1::RectF(dx, startY, dx + digitW, startY + digitH); pDCRT->PushAxisAlignedClip(&digitRect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                std::wstring n1 = std::to_wstring(num1); std::wstring n2 = std::to_wstring(num2);
                D2D1_RECT_F r1 = D2D1::RectF(dx, startY - off * digitH, dx + digitW, startY + digitH - off * digitH); DrawShadowText(n1, (UINT32)n1.length(), pFormat, r1, pBrush);
                D2D1_RECT_F r2 = D2D1::RectF(dx, startY + digitH - off * digitH, dx + digitW, startY + digitH * 2.0f - off * digitH); DrawShadowText(n2, (UINT32)n2.length(), pFormat, r2, pBrush);
                pDCRT->PopAxisAlignedClip();
                };
            renderDigit(timer.m1, x, 10); renderDigit(timer.m2, x + digitW, 10);
            D2D1_RECT_F colonRect = D2D1::RectF(x + digitW * 2.0f, startY, x + digitW * 2.5f, startY + digitH); DrawShadowText(L":", 1, pFormat, colonRect, pBrush);
            renderDigit(timer.s1, x + digitW * 2.5f, 6); renderDigit(timer.s2, x + digitW * 3.5f, 10);
            };

        D2D1_MATRIX_3X2_F orgTransform; pDCRT->GetTransform(&orgTransform);

        float cardLeft = 0.0f, cardRight = (float)OVERLAY_W;
        ComputeCardHorizontalBounds(cardLeft, cardRight);
        float curCardW = std::max(120.0f, cardRight - cardLeft);
        float cardCX = cardLeft + curCardW * 0.5f;

        float cardRadius = 18.0f; D2D1_RECT_F cardRect = D2D1::RectF(cardLeft + 1.0f, 1.0f, cardRight - 1.0f, frame.exactOverlayH - 1.0f);
        D2D1_ROUNDED_RECT roundedCard = D2D1::RoundedRect(cardRect, cardRadius, cardRadius);

        float reveal = std::max(0.0f, albumRevealAnim.current);
        float revealClamped = std::clamp(reveal, 0.0f, 1.0f);
        float imgSize = 80.0f; float imgX = cardLeft + 20.0f;
        float curImgSize = imgSize * reveal;
        float curImgX = imgX;
        float curImgY = (OVERLAY_H - curImgSize) * 0.5f;
        float imgCX = curImgX + curImgSize / 2.0f; float imgCY = curImgY + curImgSize / 2.0f;

        Microsoft::WRL::ComPtr<ID2D1RoundedRectangleGeometry> fullCardGeom; pD2DFactory->CreateRoundedRectangleGeometry(&roundedCard, &fullCardGeom);
        Microsoft::WRL::ComPtr<ID2D1PathGeometry> recordGeom;
        if (curImgSize > 0.5f) {
            Microsoft::WRL::ComPtr<ID2D1EllipseGeometry> outerCircle, innerCircle;
            pD2DFactory->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(imgCX, imgCY), curImgSize / 2.0f, curImgSize / 2.0f), &outerCircle);
            pD2DFactory->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(imgCX, imgCY), curImgSize / 8.0f, curImgSize / 8.0f), &innerCircle);

            pD2DFactory->CreatePathGeometry(&recordGeom);
            Microsoft::WRL::ComPtr<ID2D1GeometrySink> recSink; recordGeom->Open(&recSink);
            outerCircle->CombineWithGeometry(innerCircle.Get(), D2D1_COMBINE_MODE_EXCLUDE, NULL, recSink.Get()); recSink->Close();
        }

        if (!glowEmitterPass) {
            BYTE bgAlpha1 = static_cast<BYTE>(std::clamp(230.0f * g_bg_alpha, 0.0f, 255.0f)); BYTE bgAlpha2 = static_cast<BYTE>(std::clamp(200.0f * g_bg_alpha, 0.0f, 255.0f));
            Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pBgStops; D2D1_GRADIENT_STOP bgStops[2] = { { 0.0f, GetD2DColor(bgCol, bgAlpha1) }, { 1.0f, GetD2DColor(bgCol, bgAlpha2) } };
            pDCRT->CreateGradientStopCollection(bgStops, 2, &pBgStops); Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> cardBgBrush;
            pDCRT->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0), D2D1::Point2F(0, (float)frame.currentOverlayH)), pBgStops.Get(), &cardBgBrush);
            pDCRT->FillRoundedRectangle(&roundedCard, cardBgBrush.Get());

            auto nowForNoise = std::chrono::steady_clock::now().time_since_epoch(); unsigned int noiseSeed = (unsigned int)(std::chrono::duration_cast<std::chrono::milliseconds>(nowForNoise).count() / 60); srand(noiseSeed);
            std::vector<Microsoft::WRL::ComPtr<ID2D1SolidColorBrush>> noiseBrushes;
            for (int i = 0; i < 16; ++i) {
                float mix = (rand() % 20 + 10) / 100.0f; float diff = ((rand() % 100) / 100.0f - 0.5f) * 0.12f;
                float r = std::clamp(bgR * (1.0f - mix) + accR * mix + diff, 0.0f, 1.0f); float g = std::clamp(bgG * (1.0f - mix) + accG * mix + diff, 0.0f, 1.0f); float b = std::clamp(bgB * (1.0f - mix) + accB * mix + diff, 0.0f, 1.0f);
                Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> bBrush; pDCRT->CreateSolidColorBrush(D2D1::ColorF(r, g, b, 0.3f * g_bg_alpha), &bBrush); noiseBrushes.push_back(bBrush);
            }

            Microsoft::WRL::ComPtr<ID2D1Layer> pLayer; pDCRT->CreateLayer(NULL, &pLayer);
            pDCRT->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), fullCardGeom.Get()), pLayer.Get());
            for (int i = 0; i < 1200; ++i) {
                float nx = (float)(rand() % OVERLAY_W); float ny = (float)(rand() % frame.currentOverlayH); int bIdx = rand() % noiseBrushes.size();
                D2D1_RECT_F dotRect = D2D1::RectF(nx, ny, nx + 1.5f, ny + 1.5f); pDCRT->FillRectangle(&dotRect, noiseBrushes[bIdx].Get());
            }
            pDCRT->PopLayer();

            {
                float retroMultiW = std::clamp(multiAccentBlendAnim.current, 0.0f, 1.0f);
                if (retroMultiW < 0.995f) {
                    float singleW = 1.0f - retroMultiW;
                    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pBorderStops;
                    D2D1_GRADIENT_STOP borderStops[2] = {
                        { 0.0f, GetD2DColor(txtCol, static_cast<BYTE>(60 * g_bg_alpha * singleW)) },
                        { 1.0f, GetD2DColor(accCol, static_cast<BYTE>(100 * g_bg_alpha * singleW)) }
                    };
                    pDCRT->CreateGradientStopCollection(borderStops, 2, &pBorderStops);
                    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> borderBrush;
                    pDCRT->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0), D2D1::Point2F(0, (float)frame.currentOverlayH)), pBorderStops.Get(), &borderBrush);
                    if (borderBrush) pDCRT->DrawRoundedRectangle(&roundedCard, borderBrush.Get(), 1.0f);
                }
                if (retroMultiW > 0.005f) {
                    Microsoft::WRL::ComPtr<ID2D1Brush> retroBorderBrush;
                    CreateMultiAccentBrush(pDCRT, static_cast<BYTE>(100 * g_bg_alpha * retroMultiW), (float)OVERLAY_W, (float)frame.currentOverlayH, &retroBorderBrush);
                    if (retroBorderBrush) pDCRT->DrawRoundedRectangle(&roundedCard, retroBorderBrush.Get(), 1.0f);
                }
            }
        }

        const bool emitAlbum3 = (g_object_glow_mask & 1) != 0;
        const bool emitSongName3 = (g_object_glow_mask & 2) != 0;
        const bool emitArtist3 = (g_object_glow_mask & 4) != 0;
        const bool emitTime3 = (g_object_glow_mask & 8) != 0;
        const float bgLum3 = 0.2126f * bgR + 0.7152f * bgG + 0.0722f * bgB;
        const float lightBgT3 = std::clamp((bgLum3 - 0.45f) / 0.25f, 0.0f, 1.0f);

        if ((!glowEmitterPass || emitAlbum3) && recordGeom && curImgSize > 0.5f && revealClamped > 0.005f) {
            float recOffX = 0.0f; float recOffY = 0.0f; float recScale = 1.0f; float recAlpha = 1.0f; Microsoft::WRL::ComPtr<ID2D1Bitmap> targetBmp = currentD2DBitmap;
            if (recordSwapProgress < 1.0f && !g_album_motion) {
                if (recordSwapProgress < 0.5f) { float p = recordSwapProgress * 2.0f; float ep = p * p; recOffX = -ep * 120.0f; recOffY = -ep * 25.0f; recScale = 1.0f + ep * 0.2f; recAlpha = 1.0f - ep; targetBmp = oldD2DBitmap; }
                else { float p = (recordSwapProgress - 0.5f) * 2.0f; float ep = 1.0f - (1.0f - p) * (1.0f - p); recOffX = (1.0f - ep) * 120.0f; recOffY = -(1.0f - ep) * 25.0f; recScale = 1.2f - ep * 0.2f; recAlpha = ep; targetBmp = currentD2DBitmap; }
            }

            D2D1_MATRIX_3X2_F recordTrans = D2D1::Matrix3x2F::Scale(recScale, recScale, D2D1::Point2F(imgCX, imgCY)) * D2D1::Matrix3x2F::Translation(recOffX, recOffY);
            if (!glowEmitterPass) {
                Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> albShadowBrush; pDCRT->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.45f * g_album_alpha * recAlpha * revealClamped), &albShadowBrush);
                D2D1_MATRIX_3X2_F shadowTrans = recordTrans * D2D1::Matrix3x2F::Translation(-2.5f * revealClamped, 3.5f * revealClamped); Microsoft::WRL::ComPtr<ID2D1TransformedGeometry> shadowGeom;
                pD2DFactory->CreateTransformedGeometry(recordGeom.Get(), shadowTrans, &shadowGeom); pDCRT->FillGeometry(shadowGeom.Get(), albShadowBrush.Get());
            }

            auto DrawRecordImage = [&](Microsoft::WRL::ComPtr<ID2D1Bitmap> bmp, float opacity) {
                if (!bmp || g_album_alpha <= 0.001f || opacity <= 0.001f) return;
                Microsoft::WRL::ComPtr<ID2D1BitmapBrush> pBmpBrush; D2D1_BITMAP_BRUSH_PROPERTIES bmpBrushProps = D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP);
                pDCRT->CreateBitmapBrush(bmp.Get(), bmpBrushProps, &pBmpBrush);
                D2D1_SIZE_F size = bmp->GetSize(); D2D1_MATRIX_3X2_F brushScale = D2D1::Matrix3x2F::Scale(curImgSize / size.width, curImgSize / size.height);
                D2D1_MATRIX_3X2_F brushTrans = D2D1::Matrix3x2F::Translation(curImgX, curImgY); D2D1_MATRIX_3X2_F brushRot = D2D1::Matrix3x2F::Rotation(currentRotation, D2D1::Point2F(imgCX, imgCY));
                pBmpBrush->SetTransform(brushScale * brushTrans * brushRot * recordTrans); pBmpBrush->SetOpacity(opacity * g_album_alpha * revealClamped);
                Microsoft::WRL::ComPtr<ID2D1TransformedGeometry> transRecGeom; pD2DFactory->CreateTransformedGeometry(recordGeom.Get(), recordTrans, &transRecGeom);
                pDCRT->FillGeometry(transRecGeom.Get(), pBmpBrush.Get());
                };
            DrawRecordImage(targetBmp, recAlpha);

            float pivotX = imgCX + curImgSize * 0.45f; float pivotY = curImgY - 8.0f * revealClamped; float armTargetX = imgCX - curImgSize * 0.05f; float armTargetY = imgCY + curImgSize * 0.1f; float bounce = 0.0f;
            if (playing && rotationSpeed > 10.0f && armLift < 0.1f) { srand((unsigned int)(frame.progress_ms / 120)); if (rand() % 100 > 85) bounce = -(rand() % 10) * 0.25f; }

            float armAngle = armLift * 25.0f; float arm3DScale = 1.0f + armLift * 0.35f; D2D1_MATRIX_3X2_F curTrans; pDCRT->GetTransform(&curTrans);
            D2D1_MATRIX_3X2_F armMat = D2D1::Matrix3x2F::Rotation(armAngle, D2D1::Point2F(pivotX, pivotY)) * D2D1::Matrix3x2F::Scale(arm3DScale, arm3DScale, D2D1::Point2F(pivotX, pivotY));
            float shadowDistX = (-2.0f - armLift * 4.0f) * revealClamped; float shadowDistY = (3.0f + armLift * 6.0f) * revealClamped; D2D1_MATRIX_3X2_F shadowMat = D2D1::Matrix3x2F::Rotation(armAngle, D2D1::Point2F(pivotX, pivotY)) * D2D1::Matrix3x2F::Translation(shadowDistX, shadowDistY);

            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> armBrush, armShadowBrush;
            pDCRT->CreateSolidColorBrush(D2D1::ColorF(0.85f, 0.85f, 0.85f, 1.0f * g_album_alpha * revealClamped), &armBrush); pDCRT->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, (0.5f - armLift * 0.15f) * g_album_alpha * revealClamped), &armShadowBrush);

            D2D1_POINT_2F p1 = D2D1::Point2F(pivotX, pivotY); D2D1_POINT_2F p2 = D2D1::Point2F(armTargetX, armTargetY + bounce);
            if (!glowEmitterPass) {
                pDCRT->SetTransform(shadowMat * curTrans); pDCRT->DrawLine(p1, p2, armShadowBrush.Get(), 2.0f * revealClamped); pDCRT->FillEllipse(D2D1::Ellipse(p2, 4.0f * revealClamped, 6.0f * revealClamped), armShadowBrush.Get()); pDCRT->FillEllipse(D2D1::Ellipse(p1, 6.0f * revealClamped, 6.0f * revealClamped), armShadowBrush.Get());
            }
            pDCRT->SetTransform(armMat * curTrans); pDCRT->DrawLine(p1, p2, armBrush.Get(), 2.0f * revealClamped); pDCRT->FillEllipse(D2D1::Ellipse(p2, 4.0f * revealClamped, 6.0f * revealClamped), armBrush.Get()); pDCRT->FillEllipse(D2D1::Ellipse(p1, 6.0f * revealClamped, 6.0f * revealClamped), armBrush.Get());
            pDCRT->DrawLine(p2, D2D1::Point2F(p2.x - 2.5f * revealClamped, p2.y + 5.0f * revealClamped), armBrush.Get(), 1.5f * revealClamped); pDCRT->SetTransform(curTrans);
        }

        float curGap = 16.0f * reveal;
        float textX = imgX + curImgSize + curGap; float textW = std::max(40.0f, (cardRight - 20.0f) - textX); float textCX = textX + textW / 2.0f; float textCY = 45.0f;
        D2D1_MATRIX_3X2_F textScale = D2D1::Matrix3x2F::Scale(textScaleAnim.current, textScaleAnim.current, D2D1::Point2F(textCX, textCY)); pDCRT->SetTransform(textScale * orgTransform);

        BYTE alphaText = static_cast<BYTE>(std::clamp(textAlphaAnim.current * 255.0f, 0.0f, 255.0f)); BYTE alphaSub = static_cast<BYTE>(std::clamp(textAlphaAnim.current * 200.0f, 0.0f, 255.0f));

        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> textBrush, artistBrush, timerBrush, sysTimeBrush;
        Microsoft::WRL::ComPtr<ID2D1Brush> accentBrush;
        pDCRT->CreateSolidColorBrush(GetD2DColor(textColorAnim.getColor(alphaText), alphaText), &textBrush); pDCRT->CreateSolidColorBrush(GetD2DColor(textColorAnim.getColor(alphaSub), alphaSub), &artistBrush);
        pDCRT->CreateSolidColorBrush(GetD2DColor(textColorAnim.getColor(alphaSub), alphaSub), &timerBrush); pDCRT->CreateSolidColorBrush(GetD2DColor(textColorAnim.getColor(alphaSub), alphaSub), &sysTimeBrush);
        if (IsMultiAccentActive()) {
            CreateMultiAccentBrush(pDCRT, 255, (float)OVERLAY_W, (float)frame.currentOverlayH, &accentBrush);
        }
        else {
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> solidAcc;
            pDCRT->CreateSolidColorBrush(GetD2DColor(accCol, 255), &solidAcc);
            accentBrush = solidAcc;
        }

        D2D1_RECT_F trackRect = D2D1::RectF(textX, 20.0f, textX + textW - 55.0f, 42.0f); D2D1_RECT_F artistRect = D2D1::RectF(textX, 44.0f, textX + textW, 62.0f);

        bool retroMultiActive = IsMultiAccentActive();
        Microsoft::WRL::ComPtr<ID2D1Brush> retroEmitTxt, retroEmitSub;
        if (glowEmitterPass && (emitSongName3 || emitArtist3 || emitTime3)) {
            if (retroMultiActive) {
                CreateMultiAccentBrush(pDCRT, alphaText, (float)OVERLAY_W, (float)frame.currentOverlayH, &retroEmitTxt);
                CreateMultiAccentBrush(pDCRT, static_cast<BYTE>(std::clamp(alphaSub * 0.85f, 0.0f, 255.0f)), (float)OVERLAY_W, (float)frame.currentOverlayH, &retroEmitSub);
            }
            else {
                float er = accR, eg = accG, eb = accB;
                float mx = std::max({ er, eg, eb });
                if (mx < 0.36f) { if (mx < 0.04f) er = eg = eb = (lightBgT3 > 0.5f ? 0.42f : 0.72f); else { float k = 0.42f / mx; er = std::min(1.0f, er * k); eg = std::min(1.0f, eg * k); eb = std::min(1.0f, eb * k); } }
                Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> w1, w2;
                pDCRT->CreateSolidColorBrush(D2D1::ColorF(er, eg, eb, alphaText / 255.0f), &w1);
                pDCRT->CreateSolidColorBrush(D2D1::ColorF(er, eg, eb, (alphaSub / 255.0f) * 0.85f), &w2);
                retroEmitTxt = w1; retroEmitSub = w2;
            }
        }

        if (!glowEmitterPass || emitSongName3) {
            ID2D1Brush* useTrackBrush = (glowEmitterPass && retroEmitTxt) ? retroEmitTxt.Get() : textBrush.Get();
            DrawRollingText(trackRoll, g_pFontTrack.Get(), useTrackBrush, trackRect);
        }
        if (!glowEmitterPass || emitArtist3) {
            ID2D1Brush* useArtistBrush = (glowEmitterPass && retroEmitSub) ? retroEmitSub.Get() : artistBrush.Get();
            if (g_debug_status != L"OK" && g_debug_status != L"OK (MOCK MODE)") {
                if (!glowEmitterPass) {
                    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> debugBrush; pDCRT->CreateSolidColorBrush(D2D1::ColorF(1.0f, 0.4f, 0.4f), &debugBrush);
                    DrawShadowText(g_debug_status, (UINT32)g_debug_status.length(), g_pFontNormal.Get(), artistRect, debugBrush.Get());
                }
            }
            else {
                DrawRollingText(artistRoll, g_pFontArtist.Get(), useArtistBrush, artistRect);
            }
        }
        pDCRT->SetTransform(orgTransform);

        if (!glowEmitterPass || emitTime3) {
            ID2D1Brush* useClockBrush = (glowEmitterPass && retroEmitSub) ? retroEmitSub.Get() : sysTimeBrush.Get();
            g_pFontClock->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            DrawRollingTime(sysClockTimer, g_pFontClock.Get(), useClockBrush, cardRight - 20.0f, 20.0f, 8.0f, 14.0f, true);
        }

        float barX = textX; float barY = 74.0f; float barW = textW; float barH = 4.0f; float barRadius = 2.0f;
        if (!glowEmitterPass) {
            D2D1_ROUNDED_RECT railRect = D2D1::RoundedRect(D2D1::RectF(barX, barY, barX + barW, barY + barH), barRadius, barRadius);
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> railBrush; pDCRT->CreateSolidColorBrush(D2D1::ColorF(txtR, txtG, txtB, 35.0f / 255.0f), &railBrush);
            pDCRT->FillRoundedRectangle(&railRect, railBrush.Get());
        }

        float activeBarW = barW * progressBarAnim.current;
        if (activeBarW > 0) {
            D2D1_ROUNDED_RECT activeRect = D2D1::RoundedRect(D2D1::RectF(barX, barY, barX + activeBarW, barY + barH), barRadius, barRadius);
            pDCRT->FillRoundedRectangle(&activeRect, accentBrush.Get());
        }

        float nx = barX + activeBarW; float ny = barY - 1.0f;
        Microsoft::WRL::ComPtr<ID2D1PathGeometry> needleGeom; pD2DFactory->CreatePathGeometry(&needleGeom);
        Microsoft::WRL::ComPtr<ID2D1GeometrySink> nSink; needleGeom->Open(&nSink);
        nSink->BeginFigure(D2D1::Point2F(nx, ny), D2D1_FIGURE_BEGIN_FILLED);
        nSink->AddLine(D2D1::Point2F(nx - 3.5f, ny - 5.0f)); nSink->AddLine(D2D1::Point2F(nx + 3.5f, ny - 5.0f)); nSink->EndFigure(D2D1_FIGURE_END_CLOSED); nSink->Close();

        if (!glowEmitterPass) {
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> pinShadowBrush; pDCRT->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.6f * g_album_alpha), &pinShadowBrush);
            Microsoft::WRL::ComPtr<ID2D1TransformedGeometry> nShadowGeom; D2D1_MATRIX_3X2_F nShadowTrans = D2D1::Matrix3x2F::Translation(-1.5f, 1.5f);
            pD2DFactory->CreateTransformedGeometry(needleGeom.Get(), nShadowTrans, &nShadowGeom);
            pDCRT->FillGeometry(nShadowGeom.Get(), pinShadowBrush.Get());
        }
        pDCRT->FillGeometry(needleGeom.Get(), accentBrush.Get());

        if (!glowEmitterPass || emitTime3) {
            ID2D1Brush* useTimerBrush = (glowEmitterPass && retroEmitSub) ? retroEmitSub.Get() : timerBrush.Get();
            g_pFontTime->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            DrawRollingTime(progressTimer, g_pFontTime.Get(), useTimerBrush, barX, barY + 6.0f, 7.5f, 14.0f);
            g_pFontTime->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            DrawRollingTime(durationTimer, g_pFontTime.Get(), useTimerBrush, barX + barW, barY + 6.0f, 7.5f, 14.0f, true);
        }

        if (!glowEmitterPass && fetchOutAnim.current < 0.99f) {
            float currentScale = 1.0f + fetchOutAnim.current * 0.4f; BYTE alpha = static_cast<BYTE>(std::clamp(180.0f * (1.0f - fetchOutAnim.current), 0.0f, 255.0f));
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> fetchBrush; pDCRT->CreateSolidColorBrush(glowEmitterPass ? D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha / 255.0f) : D2D1::ColorF(txtR, txtG, txtB, alpha / 255.0f), &fetchBrush);
            D2D1_RECT_F fetchRect = D2D1::RectF(cardLeft, (float)OVERLAY_H + 4.0f, cardRight, (float)OVERLAY_H + 24.0f);
            float cx = fetchRect.left + (fetchRect.right - fetchRect.left) / 2.0f; float cy = fetchRect.top + (fetchRect.bottom - fetchRect.top) / 2.0f;
            D2D1_MATRIX_3X2_F fetchMat = D2D1::Matrix3x2F::Scale(currentScale, currentScale, D2D1::Point2F(cx, cy)); pDCRT->SetTransform(fetchMat * orgTransform);
            g_pFontNormal->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); DrawShadowText(L"Fetching lyrics...", 18, g_pFontNormal.Get(), fetchRect, fetchBrush.Get());
            pDCRT->SetTransform(orgTransform);
        }

        bool isLineVisible = frame.hasLyrics || (g_old_lyrics_has && oldLyricsAlphaAnim.current > 0.01f);
        if (!glowEmitterPass && isLineVisible && frame.extensionRatio > 0.01f && fetchOutAnim.current > 0.01f) {
            float lineW = (curCardW - 60.0f) * frame.extensionRatio * fetchOutAnim.current;
            float lineH_thick = 2.0f; float lineX_pos = cardLeft + (curCardW - lineW) / 2.0f; float lineY_pos = OVERLAY_H - 2.0f; float lineRad = 1.0f;
            D2D1_ROUNDED_RECT coreLine = D2D1::RoundedRect(D2D1::RectF(lineX_pos, lineY_pos, lineX_pos + lineW, lineY_pos + lineH_thick), lineRad, lineRad);
            BYTE lineC = static_cast<BYTE>((txtCol.GetR() > 128) ? 200 : 50);
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> lineBrush, lineShadowBrush;
            pDCRT->CreateSolidColorBrush(D2D1::ColorF(lineC / 255.0f, lineC / 255.0f, lineC / 255.0f, 140.0f * frame.extensionRatio * fetchOutAnim.current / 255.0f), &lineBrush);
            pDCRT->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, 100.0f * frame.extensionRatio * fetchOutAnim.current / 255.0f), &lineShadowBrush);
            D2D1_ROUNDED_RECT sLine = D2D1::RoundedRect(D2D1::RectF(lineX_pos - 1.0f, lineY_pos + 1.0f, lineX_pos + lineW - 1.0f, lineY_pos + lineH_thick + 1.0f), lineRad, lineRad);
            pDCRT->FillRoundedRectangle(&sLine, lineShadowBrush.Get()); pDCRT->FillRoundedRectangle(&coreLine, lineBrush.Get());
        }

        auto DrawD2DList = [&](const std::vector<LyricDrawInfo>& list, float offsetX, float clipY, float clipH) {
            D2D1_RECT_F clipRect = D2D1::RectF(cardLeft + 2.0f, clipY, cardRight - 2.0f, clipY + clipH);
            pDCRT->PushAxisAlignedClip(&clipRect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

            Microsoft::WRL::ComPtr<ID2D1Layer> pSweepLayer;
            pDCRT->CreateLayer(NULL, &pSweepLayer);

            float widthFitScale = std::clamp(curCardW / (float)OVERLAY_W, 0.72f, 1.0f);
            for (const auto& item : list) {
                if (item.alpha <= 0.01f) continue;
                float cx = cardCX;
                float sx = item.scaleX * widthFitScale;
                float sy = item.scaleY * widthFitScale;
                D2D1_MATRIX_3X2_F itemMat = D2D1::Matrix3x2F::Scale(sx, sy, D2D1::Point2F(cx, item.targetY)) * D2D1::Matrix3x2F::Translation(offsetX, 0.0f) * orgTransform;
                pDCRT->SetTransform(itemMat);

                D2D1_RECT_F textRect = D2D1::RectF(cardLeft + 10.0f, item.targetY - 15.0f, cardRight - 10.0f, item.targetY + 15.0f);
                D2D1_RECT_F sRectLrc = D2D1::RectF(textRect.left - 1.5f, textRect.top + 1.5f, textRect.right - 1.5f, textRect.bottom + 1.5f);

                if (!glowEmitterPass) {
                    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> shadowBrush, dimLrcBrush;
                    pDCRT->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, item.alpha * 0.3f), &shadowBrush);
                    pDCRT->CreateSolidColorBrush(D2D1::ColorF(txtR, txtG, txtB, item.alpha * 0.35f), &dimLrcBrush);

                    pDCRT->DrawText(item.text.c_str(), (UINT32)item.text.length(), g_pFontLyrics.Get(), &sRectLrc, shadowBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                    pDCRT->DrawText(item.text.c_str(), (UINT32)item.text.length(), g_pFontLyrics.Get(), &textRect, dimLrcBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                }

                auto DrawRetroActiveStroke = [&](float strokeAlpha) {
                    if (glowEmitterPass) {
                        if (retroMultiActive) {
                            Microsoft::WRL::ComPtr<ID2D1Brush> mLrc;
                            CreateMultiAccentBrush(pDCRT, static_cast<BYTE>(std::clamp(strokeAlpha * 255.0f, 0.0f, 255.0f)), (float)OVERLAY_W, (float)frame.currentOverlayH, &mLrc);
                            if (mLrc) {
                                pDCRT->DrawText(item.text.c_str(), (UINT32)item.text.length(), g_pFontLyrics.Get(), &textRect, mLrc.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                                return;
                            }
                        }
                        float ar = accR, ag = accG, ab = accB;
                        float mx = std::max({ ar, ag, ab });
                        if (mx < 0.36f) { if (mx < 0.04f) ar = ag = ab = (lightBgT3 > 0.5f ? 0.42f : 0.72f); else { float k = 0.42f / mx; ar = std::min(1.0f, ar * k); ag = std::min(1.0f, ag * k); ab = std::min(1.0f, ab * k); } }
                        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> accEmit;
                        pDCRT->CreateSolidColorBrush(D2D1::ColorF(ar, ag, ab, strokeAlpha), &accEmit);
                        pDCRT->DrawText(item.text.c_str(), (UINT32)item.text.length(), g_pFontLyrics.Get(), &textRect, accEmit.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                        return;
                    }
                    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brightWhiteBrush;
                    pDCRT->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, strokeAlpha), &brightWhiteBrush);
                    pDCRT->DrawText(item.text.c_str(), (UINT32)item.text.length(), g_pFontLyrics.Get(), &textRect, brightWhiteBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                };

                if (s_render_glow_mode == 0) {
                    if (item.glowIntensity > 0.01f) {
                        if (!glowEmitterPass) {
                            float glowAlpha = std::clamp(item.alpha * item.glowIntensity, 0.0f, 1.0f);
                            float cacheW = 800.0f; float cacheH = 100.0f;
                            D2D1_RECT_F destRect = D2D1::RectF(cardCX - cacheW / 2.0f, item.targetY - cacheH / 2.0f, cardCX + cacheW / 2.0f, item.targetY + cacheH / 2.0f);
                            DrawLyricGlow(pDCRT, item, destRect, glowAlpha, (float)frame.currentOverlayH);
                        }
                        DrawRetroActiveStroke(item.alpha * item.glowIntensity);
                    }
                }
                else {
                    if (item.sweepEnd - item.sweepStart > 0.001f && pSweepLayer) {
                        float invScale = 1.0f / std::max(0.05f, sx);
                        float localW = curCardW * invScale;
                        float textLeft = cx - (localW / 2.0f) - (120.0f * invScale);
                        float textRight = cx + (localW / 2.0f) + (120.0f * invScale);
                        float totalW = textRight - textLeft;

                        float feather = 80.0f * invScale;
                        float xStart = textLeft + totalW * item.sweepStart - feather;
                        float xEnd = textLeft + totalW * item.sweepEnd + feather;

                        if (xEnd > xStart) {
                            float sweepLen = xEnd - xStart;
                            float fRatio = std::clamp(feather / sweepLen, 0.01f, 0.49f);

                            D2D1_GRADIENT_STOP stops[4] = {
                                { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f) },
                                { fRatio, D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f) },
                                { 1.0f - fRatio, D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f) },
                                { 1.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f) }
                            };

                            Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pStops;
                            pDCRT->CreateGradientStopCollection(stops, 4, &pStops);

                            Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> pMaskBrush;
                            pDCRT->CreateLinearGradientBrush(
                                D2D1::LinearGradientBrushProperties(D2D1::Point2F(xStart, item.targetY), D2D1::Point2F(xEnd, item.targetY)),
                                pStops.Get(), &pMaskBrush
                            );

                            D2D1_LAYER_PARAMETERS layerParams = D2D1::LayerParameters();
                            layerParams.contentBounds = D2D1::InfiniteRect();
                            layerParams.opacityBrush = pMaskBrush.Get();

                            pDCRT->PushLayer(&layerParams, pSweepLayer.Get());

                            if (!glowEmitterPass) {
                                float glowAlpha = std::clamp(item.alpha * item.glowIntensity, 0.0f, 1.0f);
                                float cacheW = 800.0f; float cacheH = 100.0f;
                                D2D1_RECT_F destRect = D2D1::RectF(cardCX - cacheW / 2.0f, item.targetY - cacheH / 2.0f, cardCX + cacheW / 2.0f, item.targetY + cacheH / 2.0f);
                                DrawLyricGlow(pDCRT, item, destRect, glowAlpha, (float)frame.currentOverlayH);
                            }

                            DrawRetroActiveStroke(glowEmitterPass ? std::clamp(item.alpha * item.glowIntensity, 0.0f, 1.0f) : item.alpha);

                            pDCRT->PopLayer();
                        }
                    }
                }

                pDCRT->SetTransform(orgTransform);
            }
            pDCRT->PopAxisAlignedClip();
            };

        if (frame.currentOverlayH > OVERLAY_H + 5) {
            float lyricsAreaY = OVERLAY_H - 2.0f + 5.0f; float lyricsAreaH = frame.currentOverlayH - lyricsAreaY - 2.0f; float modeVal = modeAnim.current;
            if (modeVal < 0.999f) DrawD2DList(frame.list2D, -(modeVal * OVERLAY_W), lyricsAreaY, lyricsAreaH);
            if (modeVal > 0.001f) DrawD2DList(frame.list3D, (1.0f - modeVal) * OVERLAY_W, lyricsAreaY, lyricsAreaH);
        }
        };

        auto RenderScene = [&](ID2D1DCRenderTarget* pDCRT, IDWriteFactory* pDWriteFactory, const FrameData& frame, bool glowEmitterPass = false) {
            if (g_app_state == STATE_INPUT_ID || g_app_state == STATE_INPUT_SECRET) {
                if (glowEmitterPass) return;
                pDCRT->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                pDCRT->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

                D2D1_MATRIX_3X2_F baseTransform;
                pDCRT->GetTransform(&baseTransform);

                const D2D1_COLOR_F accentCol = D2D1::ColorF(29.0f / 255.0f, 185.0f / 255.0f, 84.0f / 255.0f, 1.0f);
                float pulse = (sinf((float)(GetTickCount64() % 3500) * 3.14159265f / 1750.0f) + 1.0f) * 0.5f;

                auto DrawBoxGlow = [&](const D2D1_RECT_F& rect, float radius, float intensity, D2D1_COLOR_F col) {
                    if (intensity <= 0.01f) return;
                    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> gBrush;
                    for (int i = 6; i >= 1; --i) {
                        float offset = (float)i * 1.5f;
                        D2D1_ROUNDED_RECT gRect = D2D1::RoundedRect(
                            D2D1::RectF(rect.left - offset, rect.top - offset, rect.right + offset, rect.bottom + offset),
                            radius + offset, radius + offset);
                        float a = (7.0f - (float)i) * 0.032f * intensity;
                        pDCRT->CreateSolidColorBrush(D2D1::ColorF(col.r, col.g, col.b, a), &gBrush);
                        pDCRT->FillRoundedRectangle(&gRect, gBrush.Get());
                    }
                    };

                D2D1_RECT_F cardRect = D2D1::RectF(1.0f, 1.0f, (float)OVERLAY_W - 1.0f, (float)OVERLAY_H - 1.0f);
                D2D1_ROUNDED_RECT roundedCard = D2D1::RoundedRect(cardRect, 18.0f, 18.0f);

                Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> bgBrush, borderBrush, textBrush, subBrush, errBrush, boxBrush;
                pDCRT->CreateSolidColorBrush(D2D1::ColorF(0.06f, 0.06f, 0.06f, 0.94f), &bgBrush);
                pDCRT->CreateSolidColorBrush(D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.55f + pulse * 0.25f), &borderBrush);
                pDCRT->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f), &textBrush);
                pDCRT->CreateSolidColorBrush(D2D1::ColorF(0.75f, 0.78f, 0.76f, 0.9f), &subBrush);
                pDCRT->CreateSolidColorBrush(D2D1::ColorF(1.0f, 0.42f, 0.42f, 1.0f), &errBrush);
                pDCRT->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.07f), &boxBrush);

                pDCRT->FillRoundedRectangle(&roundedCard, bgBrush.Get());

                Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pGlowStops;
                D2D1_GRADIENT_STOP glowStops[3] = {
                    { 0.0f, D2D1::ColorF(0, 0, 0, 0) },
                    { 0.35f, D2D1::ColorF(0, 0, 0, 0) },
                    { 1.0f, D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.16f + pulse * 0.14f) }
                };
                pDCRT->CreateGradientStopCollection(glowStops, 3, &pGlowStops);
                Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> cardGlowBrush;
                pDCRT->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0), D2D1::Point2F(0, (float)OVERLAY_H)),
                    pGlowStops.Get(), &cardGlowBrush);
                pDCRT->FillRoundedRectangle(&roundedCard, cardGlowBrush.Get());
                pDCRT->DrawRoundedRectangle(&roundedCard, borderBrush.Get(), 1.2f);

                std::wstring title = (g_app_state == STATE_INPUT_ID)
                    ? L"Step 1/2 : Enter Spotify Client ID"
                    : L"Step 2/2 : Enter Spotify Client Secret";
                D2D1_RECT_F titleRect = D2D1::RectF(18.0f, 13.0f, (float)OVERLAY_W - 18.0f, 35.0f);

                Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> titleGlowBrush;
                pDCRT->CreateSolidColorBrush(D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.25f), &titleGlowBrush);
                for (int d = 0; d < 4; ++d) {
                    float ox = (d == 0 ? -1.2f : (d == 1 ? 1.2f : 0.0f));
                    float oy = (d == 2 ? -1.2f : (d == 3 ? 1.2f : 0.0f));
                    D2D1_RECT_F gr = D2D1::RectF(titleRect.left + ox, titleRect.top + oy, titleRect.right + ox, titleRect.bottom + oy);
                    pDCRT->DrawText(title.c_str(), (UINT32)title.length(), g_pFontTrack.Get(), &gr, titleGlowBrush.Get());
                }
                pDCRT->DrawText(title.c_str(), (UINT32)title.length(), g_pFontTrack.Get(), &titleRect, textBrush.Get());

                D2D1_RECT_F subRect = D2D1::RectF(18.0f, 37.0f, (float)OVERLAY_W - 18.0f, 55.0f);
                if (!g_error_message.empty()) {
                    std::wstring errW = Utf8ToWide(g_error_message);
                    pDCRT->DrawText(errW.c_str(), (UINT32)errW.length(), g_pFontArtist.Get(), &subRect, errBrush.Get());
                }
                else {
                    std::wstring hint = L"Ctrl+V to Paste  •  Click Next or Press Enter";
                    pDCRT->DrawText(hint.c_str(), (UINT32)hint.length(), g_pFontArtist.Get(), &subRect, subBrush.Get());
                }

                static float s_inputGlowAnim = 0.0f;
                float targetInputGlow = g_input_buffer.empty() ? (0.35f + pulse * 0.25f) : 0.95f;
                s_inputGlowAnim += (targetInputGlow - s_inputGlowAnim) * 0.15f;

                D2D1_RECT_F inputRect = D2D1::RectF(18.0f, 62.0f, 254.0f, 97.0f);
                D2D1_ROUNDED_RECT roundedInput = D2D1::RoundedRect(inputRect, 6.0f, 6.0f);
                DrawBoxGlow(inputRect, 6.0f, s_inputGlowAnim * 0.7f, accentCol);
                pDCRT->FillRoundedRectangle(&roundedInput, boxBrush.Get());
                pDCRT->DrawRoundedRectangle(&roundedInput, borderBrush.Get(), 1.2f);

                std::wstring dispInput = Utf8ToWide(g_input_buffer);
                if (((GetTickCount64() / 500) % 2) == 0) dispInput += L"|";

                D2D1_RECT_F inputTextRect = D2D1::RectF(inputRect.left + 8.0f, inputRect.top + 8.0f, inputRect.right - 8.0f, inputRect.bottom - 4.0f);
                pDCRT->PushAxisAlignedClip(&inputRect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                pDCRT->DrawText(dispInput.c_str(), (UINT32)dispInput.length(), g_pFontArtist.Get(), &inputTextRect, textBrush.Get());
                pDCRT->PopAxisAlignedClip();

                POINT pt; GetCursorPos(&pt); ScreenToClient(hwnd, &pt);
                bool hoverNext = (pt.x >= 262 && pt.x <= 322 && pt.y >= 62 && pt.y <= 97);
                bool hoverSkip = (pt.x >= 328 && pt.x <= 384 && pt.y >= 62 && pt.y <= 97);

                static float s_nextHoverAnim = 0.0f;
                static float s_skipHoverAnim = 0.0f;
                s_nextHoverAnim += ((hoverNext ? 1.0f : 0.0f) - s_nextHoverAnim) * 0.2f;
                s_skipHoverAnim += ((hoverSkip ? 1.0f : 0.0f) - s_skipHoverAnim) * 0.2f;

                Microsoft::WRL::ComPtr<IDWriteTextFormat> pBtnFont;
                pDWriteFactory->CreateTextFormat(L"Segoe UI", NULL, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.0f, L"en-us", &pBtnFont);
                if (pBtnFont) {
                    pBtnFont->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                    pBtnFont->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                }

                auto DrawGlowButton = [&](D2D1_RECT_F rect, const wchar_t* label, float hoverVal, bool isPrimary) {
                    float cx = (rect.left + rect.right) * 0.5f;
                    float cy = (rect.top + rect.bottom) * 0.5f;
                    float scale = 1.0f + hoverVal * 0.05f;
                    pDCRT->SetTransform(D2D1::Matrix3x2F::Scale(scale, scale, D2D1::Point2F(cx, cy)) * baseTransform);

                    D2D1_COLOR_F glowCol = isPrimary ? accentCol : D2D1::ColorF(0.7f, 0.85f, 1.0f, 1.0f);
                    float baseGlow = isPrimary ? (0.3f + hoverVal * 0.7f) : (hoverVal * 0.85f);
                    DrawBoxGlow(rect, 6.0f, baseGlow, glowCol);

                    D2D1_ROUNDED_RECT rRect = D2D1::RoundedRect(rect, 6.0f, 6.0f);
                    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> btnBg, btnBorder;

                    if (isPrimary) {
                        pDCRT->CreateSolidColorBrush(D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.25f + hoverVal * 0.30f), &btnBg);
                        pDCRT->CreateSolidColorBrush(D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.75f + hoverVal * 0.25f), &btnBorder);
                    }
                    else {
                        pDCRT->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.08f + hoverVal * 0.16f), &btnBg);
                        pDCRT->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.25f + hoverVal * 0.55f), &btnBorder);
                    }

                    pDCRT->FillRoundedRectangle(&rRect, btnBg.Get());
                    pDCRT->DrawRoundedRectangle(&rRect, btnBorder.Get(), 1.2f);

                    if (pBtnFont) {
                        pDCRT->DrawText(label, (UINT32)wcslen(label), pBtnFont.Get(), &rect, textBrush.Get());
                    }
                    pDCRT->SetTransform(baseTransform);
                    };

                D2D1_RECT_F nextRect = D2D1::RectF(262.0f, 62.0f, 322.0f, 97.0f);
                D2D1_RECT_F skipRect = D2D1::RectF(328.0f, 62.0f, 384.0f, 97.0f);

                DrawGlowButton(nextRect, L"Next", s_nextHoverAnim, true);
                DrawGlowButton(skipRect, L"Skip", s_skipHoverAnim, false);
                return;
            }

            switch (g_uiStyle) {
            case 0: RenderScene1(pDCRT, pDWriteFactory, frame, glowEmitterPass); break;
            case 1: RenderScene2(pDCRT, pDWriteFactory, frame, glowEmitterPass); break;
            case 2: RenderScene3(pDCRT, pDWriteFactory, frame, glowEmitterPass); break;
            default: RenderScene1(pDCRT, pDWriteFactory, frame, glowEmitterPass); break;
            }
            };

            FrameData sharedFrameData = {};
            sharedFrameData.currentOverlayH = OVERLAY_H;
            std::atomic<bool> g_logic_running{ true };
            std::atomic<bool> g_needs_high_fps{ true };

            std::thread logicWorker([&]() {
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
                auto lastLogicTime = std::chrono::steady_clock::now();
                float pause_timer = 0.0f;
                std::string lastLoadedTrack = "";
                std::string lastLoadedArtist = "";
                int lastLoadedDuration = 0;

                while (g_logic_running.load()) {
                    try {
                    auto logicStart = std::chrono::steady_clock::now();
                    float dt = std::chrono::duration<float>(logicStart - lastLogicTime).count();
                    lastLogicTime = logicStart;
                    if (dt > 0.1f) dt = 0.016f;

                    std::wstring refetchTrack, refetchArtist;
                    bool refetchIsUnknown = false;
                    if (LyricsManager::PopRefetchRequest(refetchTrack, refetchArtist, refetchIsUnknown)) {
                        auto WideToUtf8 = [](const std::wstring& wstr) -> std::string {
                            if (wstr.empty()) return "";
                            int size_needed = WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), NULL, 0, NULL, NULL);
                            std::string strTo(size_needed, 0);
                            WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), &strTo[0], size_needed, NULL, NULL);
                            return strTo;
                            };

                        std::string tName = WideToUtf8(refetchTrack);
                        std::string aName = WideToUtf8(refetchArtist);

                        g_current_request_id++;
                        int reqId = g_current_request_id.load();
                        std::vector<std::string> aList = { aName };
                        bool isApi = false;

                        {
                            std::scoped_lock lock(g_spotify_overlay_state.mtx, g_lyrics_mtx);
                            if (Utf8ToWide(g_spotify_overlay_state.current_track.track_name) == refetchTrack) {
                                g_current_lyrics.has_lyrics = false;
                                g_current_lyrics.lines.clear();
                                g_is_fetching_lyrics = true;
                                g_needs_lyrics_fetch = false;
                                isApi = g_spotify_overlay_state.current_track.is_spotify_api;
                            }
                        }

                        std::thread([tName, aName, aList, reqId, isApi]() {
                            FetchLyrics(tName, aName, aList, reqId, isApi);
                            }).detach();
                    }

                    bool is_playing_now = false;
                    bool has_track = false;
                    std::string tName = "";
                    std::string aName = "";
                    int current_dur_ms = 0;
                    {
                        std::lock_guard<std::mutex> lock(g_spotify_overlay_state.mtx);
                        is_playing_now = g_spotify_overlay_state.is_playing;
                        has_track = !g_spotify_overlay_state.current_track.track_name.empty();
                        if (has_track) {
                            tName = g_spotify_overlay_state.current_track.track_name;
                            aName = g_spotify_overlay_state.current_track.artist_name;
                            current_dur_ms = g_spotify_overlay_state.duration_ms;
                        }
                    }

                    if (!is_playing_now && has_track) { pause_timer += dt; }
                    else { pause_timer = 0.0f; }

                    if (has_track && (tName != lastLoadedTrack || aName != lastLoadedArtist)) {
                        bool preserve_lyrics = false;
                        {
                            std::lock_guard<std::mutex> lrc_lock(g_lyrics_mtx);
                            if (g_current_lyrics.has_lyrics && !lastLoadedTrack.empty()) {
                                bool artist_improved = (lastLoadedArtist == "Unknown Artist" && aName != "Unknown Artist");
                                if (!artist_improved) {
                                    auto toLower = [](std::string s) { std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); }); return s; };
                                    std::string lt1 = toLower(lastLoadedTrack), lt2 = toLower(tName);
                                    bool name_match = (!lt1.empty() && !lt2.empty() && (lt1.find(lt2) != std::string::npos || lt2.find(lt1) != std::string::npos));
                                    bool dur_match = (lastLoadedDuration > 0 && std::abs(lastLoadedDuration - current_dur_ms) < 4000);
                                    if (name_match && dur_match) {
                                        preserve_lyrics = true;
                                    }
                                }
                            }
                        }

                        lastLoadedTrack = tName;
                        lastLoadedArtist = aName;
                        lastLoadedDuration = current_dur_ms;

                        std::wstring safeArtist = SanitizeFileName(Utf8ToWide(aName));
                        std::wstring safeTrack = SanitizeFileName(Utf8ToWide(tName));
                        std::wstring filePath = g_lyrics_dir + L"\\" + safeArtist + L" - " + safeTrack + L".lrc";

                        std::wstring noApiFilePath = g_lyrics_dir + L"\\NoAPI_" + safeArtist + L" - " + safeTrack + L".lrc";
                        if (GetFileAttributesW(noApiFilePath.c_str()) != INVALID_FILE_ATTRIBUTES) {
                            filePath = noApiFilePath;
                        }

                        std::ifstream ifs(filePath, std::ios::binary);
                        bool isValidTrack = IsValidLyricsTrackName(tName);
                        if (ifs.is_open()) {
                            std::string lrcText((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
                            ifs.close();
                            LyricsData localData;
                            ParseLrc(lrcText, localData, tName);
                            std::lock_guard<std::mutex> lrc_lock(g_lyrics_mtx);
                            g_current_lyrics = localData;
                            g_is_fetching_lyrics = false;

                            g_needs_lyrics_fetch = g_show_lyrics && isValidTrack;
                            g_lyrics_fetch_silent = true;
                            g_lyrics_fetch_has_cache = localData.has_lyrics;
                        }
                        else {
                            bool is_unknown = IsTrackInUnknownsFile(tName, aName);

                            std::lock_guard<std::mutex> lrc_lock(g_lyrics_mtx);
                            if (!preserve_lyrics) {
                                g_current_lyrics.has_lyrics = false;
                                g_current_lyrics.lines.clear();
                                if (g_show_lyrics && isValidTrack) {
                                    if (!is_unknown) {
                                        g_is_fetching_lyrics = true;
                                        g_needs_lyrics_fetch = true;
                                        g_lyrics_fetch_silent = false;
                                        g_lyrics_fetch_has_cache = false;
                                    }
                                    else {

                                        g_is_fetching_lyrics = false;
                                        g_needs_lyrics_fetch = true;
                                        g_lyrics_fetch_silent = true;
                                        g_lyrics_fetch_has_cache = false;
                                    }
                                }
                                else {
                                    g_is_fetching_lyrics = false;
                                    g_needs_lyrics_fetch = false;
                                }
                            }
                            else {
                                g_is_fetching_lyrics = false;
                                g_needs_lyrics_fetch = g_show_lyrics && isValidTrack;
                                g_lyrics_fetch_silent = true;
                                g_lyrics_fetch_has_cache = g_current_lyrics.has_lyrics;
                            }
                        }
                    }

                    FrameData localFrame;
                    {
                        std::lock_guard<std::mutex> render_lock(g_render_mtx);
                        float animDt = std::clamp(dt * GetAnimSpeedMultiplier(), 0.0001f, 0.12f);
                        bool shouldHide = g_is_exiting || (g_app_state == STATE_RUNNING && g_hide_on_pause && !g_move_mode && !is_playing_now && pause_timer > 0.5f);
                        if (shouldHide) {
                            float fadeFactor = 1.0f - std::exp(-0.20f * 60.0f * animDt);
                            g_overlay_alpha += (0.0f - g_overlay_alpha) * fadeFactor;
                            g_overlay_offset_y += (30.0f - g_overlay_offset_y) * fadeFactor;
                            if (g_overlay_alpha < 0.003f) {
                                g_overlay_alpha = 0.0f;
                                g_overlay_offset_y = 30.0f;
                            }
                        }
                        else {
                            float fadeFactor = 1.0f - std::exp(-0.14f * 60.0f * animDt);
                            g_overlay_alpha += (1.0f - g_overlay_alpha) * fadeFactor;
                            g_overlay_offset_y += (0.0f - g_overlay_offset_y) * fadeFactor;
                            if (g_overlay_alpha > 0.997f) {
                                g_overlay_alpha = 1.0f;
                                g_overlay_offset_y = 0.0f;
                            }
                        }

                        localFrame.isEcoDraw = (pause_timer > 10.0f) && (lyricsChangeAnim.current >= 0.999f) &&
                            lyricsScrollAnim.isSettled() && overlayHeightAnim.isSettled() &&
                            albumBlurAccentAnim.isSettled() && albumBlurStaticAnim.isSettled() &&
                            multiAccentBlendAnim.isSettled() &&
                            trackRoll.isSettled() && artistRoll.isSettled() &&
                            progressTimer.isSettled() && durationTimer.isSettled() && sysClockTimer.isSettled();
                        UpdateScene(localFrame, animDt);
                        sharedFrameData = localFrame;

                        bool isInputMode = (g_app_state == STATE_INPUT_ID || g_app_state == STATE_INPUT_SECRET);
                        bool isFading = (g_overlay_alpha > 0.0f && g_overlay_alpha < 1.0f);
                        bool isColorChanging = (colorTransAnim.current < 0.999f) ||
                            !multiAccentBlendAnim.isSettled() ||
                            (std::abs(accentColorAnim.r - accentColorAnim.tr) > 0.5f) ||
                            (std::abs(accentColorAnim.g - accentColorAnim.tg) > 0.5f) ||
                            (std::abs(accentColorAnim.b - accentColorAnim.tb) > 0.5f) ||
                            (std::abs(bgColorAnim.r - bgColorAnim.tr) > 0.5f);
                        for (int mi = 0; !isColorChanging && mi < multiAccentCount; ++mi) {
                            if (std::abs(multiAccentAnims[mi].r - multiAccentAnims[mi].tr) > 0.5f ||
                                std::abs(multiAccentAnims[mi].g - multiAccentAnims[mi].tg) > 0.5f ||
                                std::abs(multiAccentAnims[mi].b - multiAccentAnims[mi].tb) > 0.5f) {
                                isColorChanging = true;
                            }
                        }
                        bool isMotionActive = !overlayHeightAnim.isSettled() || !lyricsScrollAnim.isSettled() ||
                            !modeAnim.isSettled() || !albumScaleAnim.isSettled() || !albumRevealAnim.isSettled() ||
                            !albumBlurAccentAnim.isSettled() || !albumBlurStaticAnim.isSettled() ||
                            g_album_motion_shrinking || !textScaleAnim.isSettled() ||
                            (oldAlbumAlpha.current > 0.005f) ||
                            !trackRoll.isSettled() || !artistRoll.isSettled() ||
                            !progressTimer.isSettled() || !durationTimer.isSettled() || !sysClockTimer.isSettled();

                        bool isMultiFlowing = IsMultiAccentActive() && (g_overlay_alpha > 0.005f);
                        g_needs_high_fps.store(isInputMode || is_playing_now || isFading || g_is_moving || g_is_attracted ||
                            localFrame.isFetching || isColorChanging || isMotionActive || isMultiFlowing || lyricsChangeAnim.current < 0.98f || modeAnim.current > 0.01f);
                    }

                    if (g_needs_high_fps.load()) {

                        auto logicEnd = std::chrono::steady_clock::now();
                        double elapsedMs = std::chrono::duration<double, std::milli>(logicEnd - logicStart).count();
                        if (elapsedMs < MS_PER_FRAME) {
                            double remain = MS_PER_FRAME - elapsedMs;
                            if (remain >= 2.0) Sleep(static_cast<DWORD>(remain - 1.0));
                            while (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - logicStart).count() < MS_PER_FRAME) {
                                std::this_thread::yield();
                            }
                        }
                    }
                    else {
                        Sleep(16);
                    }
                    }
                    catch (...) {
                        Sleep(16);
                    }
                }
                });

            auto FindActiveFullscreenGameWindow = [](HWND overlayHwnd, HWND obsHwnd) -> HWND {
                static auto s_lastCheck = std::chrono::steady_clock::now() - std::chrono::seconds(10);
                static HWND s_cached = nullptr;
                auto now = std::chrono::steady_clock::now();
                if (std::chrono::duration_cast<std::chrono::milliseconds>(now - s_lastCheck).count() < 400) {
                    if (s_cached && (!IsWindow(s_cached) || !IsWindowVisible(s_cached) || IsIconic(s_cached))) {
                        s_cached = nullptr;
                    }
                    return s_cached;
                }
                s_lastCheck = now;

                HMONITOR overlayMon = MonitorFromWindow(overlayHwnd, MONITOR_DEFAULTTOPRIMARY);
                POINT ovCenter = { static_cast<LONG>(g_pos_x) + OVERLAY_W / 2, static_cast<LONG>(g_pos_y) + OVERLAY_H / 2 };

                auto isWindowDirectlyUnderOverlay = [&](HWND candidate) -> bool {
                    if (!candidate || !IsWindowVisible(candidate) || IsIconic(candidate)) return false;
                    if (GetForegroundWindow() == candidate) return true;

                    for (HWND w = GetWindow(candidate, GW_HWNDPREV); w != nullptr; w = GetWindow(w, GW_HWNDPREV)) {
                        if (w == overlayHwnd || w == obsHwnd) continue;
                        if (!IsWindowVisible(w) || IsIconic(w)) continue;
                        DWORD cloaked = 0;
                        if (SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked) continue;
                        LONG_PTR ex = GetWindowLongPtrW(w, GWL_EXSTYLE);
                        if (ex & WS_EX_TOOLWINDOW) continue;
                        RECT wr{};
                        if (GetWindowRect(w, &wr) && PtInRect(&wr, ovCenter)) {
                            if ((wr.right - wr.left) > 80 && (wr.bottom - wr.top) > 80) {
                                return false;
                            }
                        }
                    }
                    return true;
                };

                HWND hApex = FindWindowW(L"Respawn001", nullptr);
                if (hApex && IsWindowVisible(hApex) && !IsIconic(hApex)) {
                    if (MonitorFromWindow(hApex, MONITOR_DEFAULTTONEAREST) == overlayMon &&
                        isWindowDirectlyUnderOverlay(hApex)) {
                        s_cached = hApex;
                        return hApex;
                    }
                }

                HWND hFg = GetForegroundWindow();
                if (hFg && hFg != overlayHwnd && hFg != obsHwnd && IsWindowVisible(hFg) && !IsIconic(hFg)) {
                    DWORD pid = 0;
                    GetWindowThreadProcessId(hFg, &pid);
                    std::wstring exeLower;
                    if (pid != 0) {
                        HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
                        if (hProc) {
                            wchar_t pathBuf[MAX_PATH]{};
                            DWORD len = MAX_PATH;
                            if (QueryFullProcessImageNameW(hProc, 0, pathBuf, &len)) {
                                std::wstring full(pathBuf, len);
                                size_t sl = full.find_last_of(L"\\/");
                                exeLower = (sl != std::wstring::npos) ? full.substr(sl + 1) : full;
                                for (wchar_t& ch : exeLower) ch = static_cast<wchar_t>(towlower(ch));
                            }
                            CloseHandle(hProc);
                        }
                    }

                    if ((exeLower == L"r5apex.exe" || exeLower == L"r5apex_dx12.exe") &&
                        MonitorFromWindow(hFg, MONITOR_DEFAULTTONEAREST) == overlayMon) {
                        s_cached = hFg;
                        return hFg;
                    }

                    if (MonitorFromWindow(hFg, MONITOR_DEFAULTTONEAREST) == overlayMon) {
                        wchar_t clsBuf[128]{};
                        GetClassNameW(hFg, clsBuf, 128);
                        std::wstring clsName(clsBuf);
                        bool isShellClass =
                            (clsName == L"Progman" || clsName == L"WorkerW" ||
                             clsName == L"Shell_TrayWnd" || clsName == L"Shell_SecondaryTrayWnd");
                        bool isDesktopApp = isShellClass ||
                            (exeLower == L"explorer.exe" || exeLower == L"dwm.exe" ||
                             exeLower == L"spotify_overlay.exe" || exeLower == L"applicationframehost.exe" ||
                             exeLower == L"shellexperiencehost.exe" || exeLower == L"searchhost.exe" ||
                             exeLower == L"chrome.exe" || exeLower == L"msedge.exe" ||
                             exeLower == L"firefox.exe" || exeLower == L"brave.exe" ||
                             exeLower == L"opera.exe" || exeLower == L"vivaldi.exe" ||
                             exeLower == L"discord.exe" || exeLower == L"code.exe" ||
                             exeLower == L"devenv.exe" || exeLower == L"obs64.exe" ||
                             exeLower == L"spotify.exe");
                        if (!isDesktopApp) {
                            RECT rcWin{};
                            MONITORINFO mi{ sizeof(mi) };
                            if (GetWindowRect(hFg, &rcWin) && GetMonitorInfoW(overlayMon, &mi)) {
                                if (rcWin.left <= mi.rcMonitor.left + 2 &&
                                    rcWin.top <= mi.rcMonitor.top + 2 &&
                                    rcWin.right >= mi.rcMonitor.right - 2 &&
                                    rcWin.bottom >= mi.rcMonitor.bottom - 2) {
                                    s_cached = hFg;
                                    return hFg;
                                }
                            }
                        }
                    }
                }

                s_cached = nullptr;
                return nullptr;
            };

            auto RenderDesktopCapturedBg = [&](ID2D1DCRenderTarget* rt, int renderH, float exactH, bool applyBlur, float blurFadeOpacity, HWND gameWindow, bool& gameWinCapFailed, bool& desktopBehindCapFailed) -> bool {
                Microsoft::WRL::ComPtr<ID2D1Factory> pFac;
                if (rt) rt->GetFactory(&pFac);
                if (!pFac) return false;

                float blurSigma = 14.0f * g_blur_strength;
                const int pad = applyBlur ? std::clamp(static_cast<int>(std::ceil(blurSigma * 3.0f)), 8, 36) : 0;
                int capW = OVERLAY_W + pad * 2;
                int capH = std::max(1, renderH) + pad * 2;

                static std::vector<uint8_t> s_capBuf;
                size_t needBytes = static_cast<size_t>(capW) * static_cast<size_t>(capH) * 4;
                if (s_capBuf.size() < needBytes) s_capBuf.resize(needBytes);

                int winX = static_cast<int>(g_pos_x) - pad;
                int winY = static_cast<int>(g_pos_y) + static_cast<int>(std::round(g_overlay_offset_y)) - pad;

                const uint8_t* srcPixels = s_capBuf.data();
                if (!gameWindow) {
                    if (!desktopBehindCapFailed) {
                        auto bRes = ScreenCapture::CaptureBehindOverlayBGRA(hwnd, winX, winY, capW, capH, s_capBuf.data());
                        if (bRes == ScreenCapture::WindowCapResult::WaitingFrame) {
                            return false;
                        }
                        if (bRes == ScreenCapture::WindowCapResult::Failed) {
                            desktopBehindCapFailed = true;
                            return false;
                        }
                    }
                    else {
                        if (!ScreenCapture::CaptureRegionBGRA(hwnd, winX, winY, capW, capH, s_capBuf.data())) {
                            return false;
                        }
                    }
                }
                else if (!gameWinCapFailed) {
                    auto wRes = ScreenCapture::CaptureWindowRegionBGRA(gameWindow, winX, winY, capW, capH, s_capBuf.data());
                    if (wRes == ScreenCapture::WindowCapResult::WaitingFrame) {
                        return false;
                    }
                    if (wRes == ScreenCapture::WindowCapResult::Failed) {
                        gameWinCapFailed = true;
                        return false;
                    }
                }
                else {
                    if (!ScreenCapture::CaptureRegionBGRA(hwnd, winX, winY, capW, capH, s_capBuf.data())) {
                        return false;
                    }
                }

                D2D1_BITMAP_PROPERTIES bmpProps = D2D1::BitmapProperties(
                    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
                Microsoft::WRL::ComPtr<ID2D1Bitmap> pBgScreenBmp;
                if (FAILED(rt->CreateBitmap(D2D1::SizeU(capW, capH), srcPixels, capW * 4, &bmpProps, &pBgScreenBmp)) || !pBgScreenBmp) {
                    return false;
                }

                float capCardLeft = 0.0f, capCardRight = (float)OVERLAY_W;
                ComputeCardHorizontalBounds(capCardLeft, capCardRight);

                if (applyBlur) {
                    Microsoft::WRL::ComPtr<ID2D1DeviceContext> pDC;
                    rt->QueryInterface(IID_PPV_ARGS(&pDC));
                    if (!pDC) return false;

                    Microsoft::WRL::ComPtr<ID2D1Effect> blurEffect;
                    if (FAILED(pDC->CreateEffect(CLSID_D2D1GaussianBlur, &blurEffect)) || !blurEffect) return false;

                    blurEffect->SetInput(0, pBgScreenBmp.Get());
                    blurEffect->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, blurSigma);
                    blurEffect->SetValue(D2D1_GAUSSIANBLUR_PROP_OPTIMIZATION, D2D1_GAUSSIANBLUR_OPTIMIZATION_SPEED);
                    blurEffect->SetValue(D2D1_GAUSSIANBLUR_PROP_BORDER_MODE, D2D1_BORDER_MODE_HARD);

                    D2D1_RECT_F cardRect = D2D1::RectF(capCardLeft + 1.0f, 1.0f, capCardRight - 1.0f, exactH - 1.0f);
                    D2D1_ROUNDED_RECT roundedCard = D2D1::RoundedRect(cardRect, 18.0f, 18.0f);
                    Microsoft::WRL::ComPtr<ID2D1RoundedRectangleGeometry> pCardGeom;
                    pFac->CreateRoundedRectangleGeometry(roundedCard, &pCardGeom);
                    Microsoft::WRL::ComPtr<ID2D1Layer> pBlurClipLayer;
                    if (pCardGeom && SUCCEEDED(rt->CreateLayer(NULL, &pBlurClipLayer))) {
                        D2D1_LAYER_PARAMETERS blurLp = D2D1::LayerParameters(
                            cardRect, pCardGeom.Get(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                            D2D1::IdentityMatrix(), 1.0f);
                        rt->PushLayer(&blurLp, pBlurClipLayer.Get());
                        D2D1_POINT_2F targetOffset = D2D1::Point2F(0.0f, 0.0f);
                        D2D1_RECT_F srcRect = D2D1::RectF((float)pad, (float)pad, (float)(pad + OVERLAY_W), (float)(pad + renderH));
                        if (blurFadeOpacity < 0.999f) {
                            D2D1_RECT_F dstRect = D2D1::RectF(0.0f, 0.0f, (float)OVERLAY_W, (float)renderH);
                            rt->DrawBitmap(pBgScreenBmp.Get(), dstRect, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR, srcRect);
                            Microsoft::WRL::ComPtr<ID2D1Layer> pFadeLayer;
                            if (SUCCEEDED(rt->CreateLayer(NULL, &pFadeLayer))) {
                                D2D1_LAYER_PARAMETERS fadeLp = D2D1::LayerParameters(
                                    cardRect, nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                                    D2D1::IdentityMatrix(), blurFadeOpacity);
                                rt->PushLayer(&fadeLp, pFadeLayer.Get());
                                pDC->DrawImage(blurEffect.Get(), &targetOffset, &srcRect, D2D1_INTERPOLATION_MODE_LINEAR);
                                rt->PopLayer();
                            }
                        }
                        else {
                            pDC->DrawImage(blurEffect.Get(), &targetOffset, &srcRect, D2D1_INTERPOLATION_MODE_LINEAR);
                        }
                        rt->PopLayer();
                        return true;
                    }
                    return false;
                }
                else {

                    D2D1_RECT_F dstRect = D2D1::RectF(0.0f, 0.0f, (float)OVERLAY_W, (float)renderH);
                    if (g_uiStyle == 1) {

                        rt->DrawBitmap(pBgScreenBmp.Get(), dstRect, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
                        return true;
                    }
                    D2D1_RECT_F cardRect = D2D1::RectF(capCardLeft + 1.0f, 1.0f, capCardRight - 1.0f, exactH - 1.0f);
                    D2D1_ROUNDED_RECT roundedCard = D2D1::RoundedRect(cardRect, 18.0f, 18.0f);
                    Microsoft::WRL::ComPtr<ID2D1RoundedRectangleGeometry> pCardGeom;
                    pFac->CreateRoundedRectangleGeometry(roundedCard, &pCardGeom);
                    Microsoft::WRL::ComPtr<ID2D1Layer> pClipLayer;
                    if (pCardGeom && SUCCEEDED(rt->CreateLayer(NULL, &pClipLayer))) {
                        D2D1_LAYER_PARAMETERS lp = D2D1::LayerParameters(
                            cardRect, pCardGeom.Get(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                            D2D1::IdentityMatrix(), 1.0f);
                        rt->PushLayer(&lp, pClipLayer.Get());
                        rt->DrawBitmap(pBgScreenBmp.Get(), dstRect, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
                        rt->PopLayer();
                        return true;
                    }
                    return false;
                }
            };

            HDC hdcScreen = GetDC(nullptr);
            HDC hdcMem = CreateCompatibleDC(hdcScreen);
            HBITMAP hBitmap = nullptr;
            HBITMAP hOldBitmap = nullptr;
            HDC hdcObsMem = CreateCompatibleDC(hdcScreen);
            HBITMAP hObsBitmap = nullptr;
            HBITMAP hOldObsBitmap = nullptr;
            void* pObsMemBits = nullptr;
            HDC hdcGlowSrc = CreateCompatibleDC(hdcScreen);
            HBITMAP hGlowSrcBitmap = nullptr;
            HBITMAP hOldGlowSrcBitmap = nullptr;
            void* pGlowSrcBits = nullptr;

            struct AsyncGlowContext {
                std::mutex jobMtx;
                std::condition_variable jobCv;
                bool running = true;
                bool jobPending = false;
                bool jobWorking = false;
                std::vector<uint8_t> inSrc;
                int inW = 0, inH = 0, inQuality = 2;
                DeepGlowEngine::GlowParams inParams{};
                uint64_t inSessionGen = 0;

                std::mutex outMtx;
                std::vector<uint8_t> prevBuf;
                std::vector<uint8_t> currBuf;
                int prevW = 0, prevH = 0;
                int currW = 0, currH = 0;
                std::chrono::steady_clock::time_point lastPublishTime = std::chrono::steady_clock::now();
                float smoothedIntervalSec = 0.012f;
                uint64_t sessionGen = 1;
            };
            AsyncGlowContext asyncGlow;
            std::vector<uint8_t> lastEmitterSnap;
            int lastEmitterW = 0, lastEmitterH = 0;

            std::thread glowWorker([&]() {
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
                std::vector<uint8_t> localSrc;
                std::vector<uint8_t> localOut;
                while (true) {
                    int w = 0, h = 0, quality = 2;
                    uint64_t jobGen = 0;
                    DeepGlowEngine::GlowParams params{};
                    {
                        std::unique_lock<std::mutex> lk(asyncGlow.jobMtx);
                        asyncGlow.jobCv.wait(lk, [&]() { return !asyncGlow.running || asyncGlow.jobPending; });
                        if (!asyncGlow.running) break;
                        localSrc.swap(asyncGlow.inSrc);
                        w = asyncGlow.inW;
                        h = asyncGlow.inH;
                        quality = asyncGlow.inQuality;
                        params = asyncGlow.inParams;
                        jobGen = asyncGlow.inSessionGen;
                        asyncGlow.jobPending = false;
                        asyncGlow.jobWorking = true;
                    }

                    auto tStart = std::chrono::steady_clock::now();
                    size_t bytes = static_cast<size_t>(w) * static_cast<size_t>(h) * 4;
                    if (localOut.size() < bytes) localOut.resize(bytes);
                    std::memset(localOut.data(), 0, bytes);

                    bool ok = false;
                    if (w > 0 && h > 0 && localSrc.size() >= bytes) {
                        if (quality == 3) {
                            ok = DeepGlowEngine::RenderOfxBGRA(localSrc.data(), localOut.data(), w, h, params);
                        }
                        else {
                            ok = DeepGlowEngine::RenderSimulationBGRA(localSrc.data(), localOut.data(), w, h, params);
                        }
                    }
                    auto tEnd = std::chrono::steady_clock::now();
                    float computeSec = std::clamp(std::chrono::duration<float>(tEnd - tStart).count(), 0.005f, 0.065f);

                    if (ok) {
                        std::lock_guard<std::mutex> olk(asyncGlow.outMtx);
                        if (asyncGlow.sessionGen == jobGen) {

                            float rawInterval = std::chrono::duration<float>(tEnd - asyncGlow.lastPublishTime).count();
                            float targetInterval = (rawInterval > 0.004f && rawInterval < 0.090f)
                                ? std::max(computeSec, rawInterval)
                                : computeSec;
                            asyncGlow.smoothedIntervalSec = asyncGlow.smoothedIntervalSec * 0.72f + targetInterval * 0.28f;
                            asyncGlow.smoothedIntervalSec = std::clamp(asyncGlow.smoothedIntervalSec, 0.006f, 0.065f);

                            asyncGlow.prevBuf.swap(asyncGlow.currBuf);
                            asyncGlow.prevW = asyncGlow.currW;
                            asyncGlow.prevH = asyncGlow.currH;

                            asyncGlow.currBuf.swap(localOut);
                            asyncGlow.currW = w;
                            asyncGlow.currH = h;
                            asyncGlow.lastPublishTime = tEnd;
                        }
                    }

                    {
                        std::lock_guard<std::mutex> lk(asyncGlow.jobMtx);
                        asyncGlow.jobWorking = false;
                    }
                }
            });
            HDC hdcObsOut = CreateCompatibleDC(hdcScreen);
            HBITMAP hObsOutBitmap = nullptr;
            HBITMAP hOldObsOutBitmap = nullptr;
            void* pObsOutBits = nullptr;
            bool obsOutCleared = false;
            int lastCreatedH = 0;

            bool isHighResTimerActive = true;
            timeBeginPeriod(1);

            while (true) {
                auto frameStart = std::chrono::steady_clock::now();

                while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
                    if (msg.message == WM_QUIT) goto EXIT_MAIN_LOOP;
                    TranslateMessage(&msg);
                    DispatchMessage(&msg);
                }

                if (g_app_state != lastState) {
                    LONG exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
                    if (g_app_state == STATE_RUNNING) {
                        SetWindowLong(hwnd, GWL_EXSTYLE, (exStyle | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE));
                    }
                    else {
                        SetWindowLong(hwnd, GWL_EXSTYLE, (exStyle & ~(WS_EX_TRANSPARENT | WS_EX_NOACTIVATE)));
                        SetForegroundWindow(hwnd);
                    }
                    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
                    lastState = g_app_state;
                }

                if (g_fast_update_exit.load() || (g_is_exiting && g_overlay_alpha < 0.02f)) break;

                HWND targetGameHwnd = FindActiveFullscreenGameWindow(hwnd, hwndObs);
                static HWND s_lastGameHwnd = nullptr;
                static bool s_gameWinCapFailed = false;
                static bool s_desktopBehindCapFailed = false;
                if (targetGameHwnd != s_lastGameHwnd) {
                    s_lastGameHwnd = targetGameHwnd;
                    s_gameWinCapFailed = false;
                }

                bool isGameActive = (targetGameHwnd != nullptr);
                bool wantDesktopBlur = g_enable_blur && (g_uiStyle == 0) && (g_app_state == STATE_RUNNING);
                bool wantGameBgComposite = isGameActive && !wantDesktopBlur && (g_app_state == STATE_RUNNING);
                bool needDesktopCapture = wantDesktopBlur || wantGameBgComposite;

                bool useNonSelfCap = (isGameActive && !s_gameWinCapFailed) || (!isGameActive && !s_desktopBehindCapFailed);
                {
                    static int s_lastAffinityMode = -1;
                    int wantExclude = (needDesktopCapture && !useNonSelfCap) ? 1 : 0;
                    if (wantExclude != s_lastAffinityMode) {
                        SetWindowDisplayAffinity(hwnd, wantExclude ? 0x00000011 : 0x00000000);
                        s_lastAffinityMode = wantExclude;
                    }
                }

                if (!needDesktopCapture && ScreenCapture::GetActiveMode() != -1) {
                    ScreenCapture::Shutdown();
                }

                int renderH = OVERLAY_H;
                float exactRenderH = (float)OVERLAY_H;
                BYTE currentAlpha = 255;
                float currentFloatAlpha = 1.0f;
                float currentOffsetY = 0.0f;
                POINT ptWinPos = { 0, 0 };
                POINT ptBaseWinPos = { 0, 0 };
                bool doDesktopBlur = false;
                bool doGameBgComposite = false;
                bool usedCapturedBg = false;
                HDC hdcDesktopSrc = hdcObsMem;
                HDC hdcObsSrc = hdcObsMem;

                {
                    std::lock_guard<std::mutex> render_lock(g_render_mtx);
                    renderH = std::max(1, sharedFrameData.currentOverlayH);
                    exactRenderH = std::max(1.0f, sharedFrameData.exactOverlayH);
                    currentFloatAlpha = std::clamp(g_overlay_alpha, 0.0f, 1.0f);
                    currentAlpha = static_cast<BYTE>(std::clamp(std::round(currentFloatAlpha * 255.0f), 0.0f, 255.0f));
                    currentOffsetY = g_overlay_offset_y;
                    doDesktopBlur = wantDesktopBlur && (currentAlpha > 0);
                    doGameBgComposite = wantGameBgComposite && (currentAlpha > 0);

                    BYTE tr = static_cast<BYTE>(accentColorAnim.tr);
                    BYTE tg = static_cast<BYTE>(accentColorAnim.tg);
                    BYTE tb = static_cast<BYTE>(accentColorAnim.tb);
                    BYTE btr = static_cast<BYTE>(bgColorAnim.tr);
                    BYTE btg = static_cast<BYTE>(bgColorAnim.tg);
                    BYTE btb = static_cast<BYTE>(bgColorAnim.tb);
                    static BYTE s_lastBgTargetR = 0, s_lastBgTargetG = 0, s_lastBgTargetB = 0;
                    static uint64_t s_lastGlowCacheGen = 0;
                    uint64_t curGlowGen = g_glow_cache_gen.load();
                    if (s_lastTargetR != tr || s_lastTargetG != tg || s_lastTargetB != tb ||
                        s_lastBgTargetR != btr || s_lastBgTargetG != btg || s_lastBgTargetB != btb ||
                        s_lastGlowCacheGen != curGlowGen) {
                        s_glowCaches.clear();
                        s_lastTargetR = tr; s_lastTargetG = tg; s_lastTargetB = tb;
                        s_lastBgTargetR = btr; s_lastBgTargetG = btg; s_lastBgTargetB = btb;
                        s_lastGlowCacheGen = curGlowGen;
                    }

                    if (lastCreatedH != renderH || !hBitmap || !hObsBitmap || !hGlowSrcBitmap || !hObsOutBitmap) {
                        if (hBitmap) {
                            SelectObject(hdcMem, hOldBitmap);
                            DeleteObject(hBitmap);
                        }
                        if (hObsBitmap) {
                            SelectObject(hdcObsMem, hOldObsBitmap);
                            DeleteObject(hObsBitmap);
                        }
                        if (hGlowSrcBitmap) {
                            SelectObject(hdcGlowSrc, hOldGlowSrcBitmap);
                            DeleteObject(hGlowSrcBitmap);
                        }
                        if (hObsOutBitmap) {
                            SelectObject(hdcObsOut, hOldObsOutBitmap);
                            DeleteObject(hObsOutBitmap);
                        }
                        hBitmap = Create32BitDIB(hdcScreen, overlayW, renderH);
                        hOldBitmap = (HBITMAP)SelectObject(hdcMem, hBitmap);
                        hObsBitmap = Create32BitDIB(hdcScreen, overlayW, renderH, &pObsMemBits);
                        hOldObsBitmap = (HBITMAP)SelectObject(hdcObsMem, hObsBitmap);
                        hGlowSrcBitmap = Create32BitDIB(hdcScreen, overlayW, renderH, &pGlowSrcBits);
                        hOldGlowSrcBitmap = (HBITMAP)SelectObject(hdcGlowSrc, hGlowSrcBitmap);
                        hObsOutBitmap = Create32BitDIB(hdcScreen, overlayW, renderH, &pObsOutBits);
                        hOldObsOutBitmap = (HBITMAP)SelectObject(hdcObsOut, hObsOutBitmap);
                        obsOutCleared = false;
                        lastCreatedH = renderH;
                    }

                    if (currentAlpha == 0) {

                        if (pObsOutBits && !obsOutCleared) {
                            GdiFlush();
                            ZeroMemory(pObsOutBits, static_cast<size_t>(overlayW) * static_cast<size_t>(renderH) * 4);
                            obsOutCleared = true;
                        }
                        hdcDesktopSrc = hdcObsOut;
                        hdcObsSrc = hdcObsOut;
                    }
                    else {

                        if (pDCRT) {
                            RECT rc = { 0, 0, overlayW, renderH };
                            hr = pDCRT->BindDC(hdcObsMem, &rc);
                            if (SUCCEEDED(hr)) {
                                pDCRT->BeginDraw();
                                pDCRT->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
                                RenderScene(pDCRT.Get(), pDWriteFactory.Get(), sharedFrameData);
                                hr = pDCRT->EndDraw();

                                if (hr == D2DERR_RECREATE_TARGET) {
                                    pDCRT.Reset();
                                    s_glowCaches.clear();
                                    g_rtGeneration++;
                                    pD2DFactory->CreateDCRenderTarget(&props, pDCRT.GetAddressOf());
                                    if (pDCRT && pSmoothTextParams) pDCRT->SetTextRenderingParams(pSmoothTextParams.Get());
                                }
                                else if (const int effGlow = GetEffectiveGlowQuality();
                                    SUCCEEDED(hr) && (effGlow == 2 || effGlow == 3) && g_app_state == STATE_RUNNING && pObsMemBits && pGlowSrcBits) {

                                    bool canSubmit = false;
                                    {
                                        std::lock_guard<std::mutex> jlk(asyncGlow.jobMtx);
                                        canSubmit = (!asyncGlow.jobPending && !asyncGlow.jobWorking);
                                    }

                                    if (canSubmit) {
                                        HRESULT hrEmit = pDCRT->BindDC(hdcGlowSrc, &rc);
                                        if (SUCCEEDED(hrEmit)) {
                                            pDCRT->BeginDraw();
                                            pDCRT->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
                                            RenderScene(pDCRT.Get(), pDWriteFactory.Get(), sharedFrameData, true);
                                            pDCRT->EndDraw();
                                        }
                                        GdiFlush();

                                        size_t bytes = static_cast<size_t>(overlayW) * static_cast<size_t>(renderH) * 4;
                                        if (lastEmitterSnap.size() < bytes) lastEmitterSnap.resize(bytes);
                                        std::memcpy(lastEmitterSnap.data(), pGlowSrcBits, bytes);
                                        lastEmitterW = overlayW;
                                        lastEmitterH = renderH;

                                        Gdiplus::Color accNow = accentColorAnim.getColor();
                                        Gdiplus::Color bgNow = bgColorAnim.getColor();
                                        float accR = accNow.GetR() / 255.0f;
                                        float accG = accNow.GetG() / 255.0f;
                                        float accB = accNow.GetB() / 255.0f;
                                        float bgR = bgNow.GetR() / 255.0f;
                                        float bgG = bgNow.GetG() / 255.0f;
                                        float bgB = bgNow.GetB() / 255.0f;

                                        DeepGlowEngine::GlowParams gp{};
                                        gp.radius = 48.0f;
                                        gp.exposure = 1.48f;
                                        gp.threshold = 0.0f;
                                        gp.thresholdSmooth = 0.14f;
                                        gp.falloff = 0.82f;
                                        gp.darkAreaBias = 0.0f;
                                        gp.highlightRollOff = 0.24f;
                                        gp.coreColorPreserve = 0.78f;
                                        gp.useAlphaForText = true;
                                        gp.glowOnly = true;
                                        gp.fastHalfRes = true;
                                        gp.unmultAlpha = true;

                                        DeepGlowEngine::ConfigureSaturation(gp, g_glow_saturation, accR, accG, accB, bgR, bgG, bgB);
                                        if (IsMultiAccentActive()) {
                                            gp.tintStrength = 0.0f;
                                            gp.haloTintStrength = 0.0f;
                                        }
                                        if (effGlow >= 2) {
                                            float s = std::clamp(g_glow_size, 0.0f, 1.0f);

                                            float sizeMult = (s <= 0.5f)
                                                ? (0.05f + (s / 0.5f) * 0.95f)
                                                : (1.0f + ((s - 0.5f) / 0.5f) * 1.0f);
                                            gp.radius *= sizeMult;
                                        }

                                        uint64_t curSessGen = 0;
                                        {
                                            std::lock_guard<std::mutex> olk(asyncGlow.outMtx);
                                            curSessGen = asyncGlow.sessionGen;
                                        }
                                        {
                                            std::lock_guard<std::mutex> jlk(asyncGlow.jobMtx);
                                            if (asyncGlow.inSrc.size() < bytes) asyncGlow.inSrc.resize(bytes);
                                            std::memcpy(asyncGlow.inSrc.data(), pGlowSrcBits, bytes);
                                            asyncGlow.inW = overlayW;
                                            asyncGlow.inH = renderH;
                                            asyncGlow.inQuality = effGlow;
                                            asyncGlow.inParams = gp;
                                            asyncGlow.inSessionGen = curSessGen;
                                            asyncGlow.jobPending = true;
                                        }
                                        asyncGlow.jobCv.notify_one();
                                    }

                                    GdiFlush();
                                    {
                                        std::lock_guard<std::mutex> olk(asyncGlow.outMtx);
                                        if (asyncGlow.currW > 0 && asyncGlow.currH > 0) {
                                            auto nowT = std::chrono::steady_clock::now();
                                            float elapsed = std::chrono::duration<float>(nowT - asyncGlow.lastPublishTime).count();
                                            float interpT = std::clamp(elapsed / std::max(0.004f, asyncGlow.smoothedIntervalSec), 0.0f, 1.0f);
                                            const uint8_t* prevPtr = (asyncGlow.prevW > 0 && asyncGlow.prevH > 0) ? asyncGlow.prevBuf.data() : nullptr;
                                            const uint8_t* emitPtr = (lastEmitterW > 0 && lastEmitterH > 0) ? lastEmitterSnap.data() : nullptr;
                                            DeepGlowEngine::ScreenCompositeInterpolatedGlowBGRA(
                                                static_cast<uint8_t*>(pObsMemBits),
                                                prevPtr, asyncGlow.prevW, asyncGlow.prevH,
                                                asyncGlow.currBuf.data(), asyncGlow.currW, asyncGlow.currH,
                                                interpT, overlayW, renderH, (g_uiStyle == 1),
                                                emitPtr, lastEmitterW, lastEmitterH);
                                        }
                                    }
                                }
                                else {

                                    std::lock_guard<std::mutex> olk(asyncGlow.outMtx);
                                    if (asyncGlow.currW != 0 || asyncGlow.prevW != 0) {
                                        asyncGlow.sessionGen++;
                                        asyncGlow.prevW = asyncGlow.prevH = 0;
                                        asyncGlow.currW = asyncGlow.currH = 0;
                                    }
                                }
                            }

                            if ((doDesktopBlur || doGameBgComposite) && pDCRT) {
                                hr = pDCRT->BindDC(hdcMem, &rc);
                                if (SUCCEEDED(hr)) {
                                    pDCRT->BeginDraw();
                                    pDCRT->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
                                    float blurFadeOp = (doDesktopBlur && isGameActive) ? (currentAlpha / 255.0f) : 1.0f;
                                    bool capOk = RenderDesktopCapturedBg(pDCRT.Get(), renderH, exactRenderH, doDesktopBlur, blurFadeOp, targetGameHwnd, s_gameWinCapFailed, s_desktopBehindCapFailed);
                                    pDCRT->EndDraw();

                                    if (capOk) {
                                        BYTE overlayCompAlpha = isGameActive ? currentAlpha : 255;
                                        BLENDFUNCTION compBlend = { AC_SRC_OVER, 0, overlayCompAlpha, AC_SRC_ALPHA };
                                        AlphaBlend(hdcMem, 0, 0, overlayW, renderH, hdcObsMem, 0, 0, overlayW, renderH, compBlend);
                                        usedCapturedBg = true;
                                    }
                                }
                            }
                        }

                        hdcDesktopSrc = usedCapturedBg ? hdcMem : hdcObsMem;

                        int obsSlideY = std::clamp(static_cast<int>(std::round(currentOffsetY)), 0, renderH);
                        if (currentAlpha == 255 && obsSlideY == 0) {
                            hdcObsSrc = hdcObsMem;
                        }
                        else {
                            if (pObsOutBits) {
                                GdiFlush();
                                ZeroMemory(pObsOutBits, static_cast<size_t>(overlayW) * static_cast<size_t>(renderH) * 4);
                                obsOutCleared = false;
                                int copyH = renderH - obsSlideY;
                                if (copyH > 0) {
                                    BLENDFUNCTION obsFadeBlend = { AC_SRC_OVER, 0, currentAlpha, AC_SRC_ALPHA };
                                    AlphaBlend(hdcObsOut, 0, obsSlideY, overlayW, copyH, hdcObsMem, 0, 0, overlayW, copyH, obsFadeBlend);
                                }
                            }
                            hdcObsSrc = hdcObsOut;
                        }
                    }

                    ptBaseWinPos = { (int)g_pos_x, (int)g_pos_y };
                    ptWinPos = { (int)g_pos_x, (int)g_pos_y + (int)std::round(currentOffsetY) };
                }

                g_current_visual_h.store(renderH);

                SIZE szWin = { overlayW, renderH };
                POINT ptSrc = { 0, 0 };

                BYTE desktopSca = (usedCapturedBg && isGameActive && currentAlpha > 0) ? 255 : currentAlpha;
                BLENDFUNCTION blend = { AC_SRC_OVER, 0, desktopSca, AC_SRC_ALPHA };
                BLENDFUNCTION obsBlend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };

                UpdateLayeredWindow(hwnd, hdcScreen, &ptWinPos, &szWin, hdcDesktopSrc, &ptSrc, 0, &blend, ULW_ALPHA);

                if (hwndObs) {
                    UpdateLayeredWindow(hwndObs, hdcScreen, &ptObsPos, &szWin, hdcObsSrc, &ptSrc, 0, &obsBlend, ULW_ALPHA);
                }

                if ((doDesktopBlur || doGameBgComposite) && currentAlpha > 0) {

                    if (FAILED(DwmFlush())) {
                        Sleep(4);
                    }
                }
                else if (g_needs_high_fps.load()) {
                    if (!isHighResTimerActive) {
                        timeBeginPeriod(1);
                        isHighResTimerActive = true;
                    }
                    auto frameEnd = std::chrono::steady_clock::now();
                    double elapsedMs = std::chrono::duration<double, std::milli>(frameEnd - frameStart).count();
                    if (elapsedMs < MS_PER_FRAME) {
                        double remain = MS_PER_FRAME - elapsedMs;
                        if (remain >= 2.0) Sleep(static_cast<DWORD>(remain - 1.0));
                        while (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - frameStart).count() < MS_PER_FRAME) {
                            std::this_thread::yield();
                        }
                    }
                }
                else {
                    if (isHighResTimerActive) {
                        timeEndPeriod(1);
                        isHighResTimerActive = false;
                    }
                    Sleep(33);
                }
            }

        EXIT_MAIN_LOOP:
            g_is_exiting = true;
            {
                std::lock_guard<std::mutex> jlk(asyncGlow.jobMtx);
                asyncGlow.running = false;
            }
            asyncGlow.jobCv.notify_all();
            if (glowWorker.joinable()) glowWorker.join();
            DeepGlowEngine::Shutdown();
            ScreenCapture::Shutdown();
            Shell_NotifyIcon(NIM_DELETE, &nid);
            MyOverlayMenu::Shutdown();
            g_logic_running.store(false);
            if (logicWorker.joinable()) logicWorker.join();

            if (isHighResTimerActive) {
                timeEndPeriod(1);
            }
            s_glowCaches.clear();
            s_glowCaches.shrink_to_fit();

            if (hwndObs) { DestroyWindow(hwndObs); hwndObs = nullptr; }
            if (hObsOutBitmap) { SelectObject(hdcObsOut, hOldObsOutBitmap); DeleteObject(hObsOutBitmap); }
            DeleteDC(hdcObsOut);
            if (hGlowSrcBitmap) { SelectObject(hdcGlowSrc, hOldGlowSrcBitmap); DeleteObject(hGlowSrcBitmap); }
            DeleteDC(hdcGlowSrc);
            if (hObsBitmap) { SelectObject(hdcObsMem, hOldObsBitmap); DeleteObject(hObsBitmap); }
            DeleteDC(hdcObsMem);
            if (hBitmap) { SelectObject(hdcMem, hOldBitmap); DeleteObject(hBitmap); }
            DeleteDC(hdcMem);
            ReleaseDC(nullptr, hdcScreen);

            g_album_art.reset();
            g_old_album_art.reset();
            g_staged_album_art.reset();
            {
                std::lock_guard<std::mutex> artLock(g_art_mtx);
                g_prepared_art.reset();
                g_latest_raw_bitmap.reset();
            }
            if (hMmTask) AvRevertMmThreadCharacteristics(hMmTask);

            return 0;
}
