#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <d2d1.h>
#include <d2d1_1.h>
#include <d2d1effects.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <functional>
#include <cmath>
#include <algorithm>
#include <random>
#include <cstdint>
#include <chrono>

#include "PiyoProtocol.h"

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "dwmapi.lib")

namespace PiyoGui {

struct SpringFloat {
    float value = 0.0f;
    float velocity = 0.0f;
    float target = 0.0f;

    void setImmediate(float v) {
        value = target = v;
        velocity = 0.0f;
    }

    bool isSettled() const {
        return std::abs(target - value) < 0.0008f && std::abs(velocity) < 0.0008f;
    }

    void update(float dt, float stiffness = 320.0f, float damping = 22.0f, bool usePhysics = true) {
        if (!usePhysics) {

            float speed = std::clamp(damping * 0.72f, 6.0f, 26.0f);
            float factor = 1.0f - std::exp(-speed * std::min(dt, 0.05f));
            value += (target - value) * factor;
            velocity = 0.0f;
            if (std::abs(target - value) < 0.0008f) value = target;
            return;
        }

        float effDamp = damping * 0.56f;
        float remaining = std::min(dt, 0.05f) * 0.78f;
        while (remaining > 0.0001f) {
            float step = std::min(remaining, 0.004f);
            float force = -stiffness * (value - target);
            float dampForce = -effDamp * velocity;
            velocity += (force + dampForce) * step;
            value += velocity * step;
            remaining -= step;
        }
        if (isSettled()) {
            value = target;
            velocity = 0.0f;
        }
    }
};

inline float DampLerp(float current, float target, float speed, float dt) {
    float factor = 1.0f - std::exp(-speed * dt);
    float next = current + (target - current) * factor;
    return (std::abs(target - next) < 0.0006f) ? target : next;
}

inline void HsvToRgb(float h, float s, float v, float& r, float& g, float& b) {
    h = std::fmod(std::max(0.0f, h), 360.0f);
    float c = v * s;
    float x = c * (1.0f - std::abs(std::fmod(h / 60.0f, 2.0f) - 1.0f));
    float m = v - c;
    if (h < 60.0f) { r = c; g = x; b = 0; }
    else if (h < 120.0f) { r = x; g = c; b = 0; }
    else if (h < 180.0f) { r = 0; g = c; b = x; }
    else if (h < 240.0f) { r = 0; g = x; b = c; }
    else if (h < 300.0f) { r = x; g = 0; b = c; }
    else { r = c; g = 0; b = x; }
    r += m; g += m; b += m;
}

inline float RgbToHue(float r, float g, float b) {
    float maxC = std::max({ r, g, b });
    float minC = std::min({ r, g, b });
    float delta = maxC - minC;
    if (delta < 0.0001f) return 0.0f;
    float h = 0.0f;
    if (maxC == r)      h = 60.0f * std::fmod((g - b) / delta, 6.0f);
    else if (maxC == g) h = 60.0f * (((b - r) / delta) + 2.0f);
    else                h = 60.0f * (((r - g) / delta) + 4.0f);
    if (h < 0.0f) h += 360.0f;
    return h;
}

inline double GetMonitorRefreshHz(HWND hwnd) {
    HMONITOR hMon = hwnd ? MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST) : nullptr;
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    if (hMon && GetMonitorInfoW(hMon, &mi)) {
        DEVMODEW dm{};
        dm.dmSize = sizeof(dm);
        if (EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency >= 30) {
            return static_cast<double>(dm.dmDisplayFrequency);
        }
    }
    return 144.0;
}

struct RollingNumber {
    SpringFloat digits[5];
    int lastVal = -999999;

    void update(int val, float dt, bool usePhysics = true) {
        val = std::max(0, val);
        int d[5] = {
            val % 10,
            (val / 10) % 10,
            (val / 100) % 10,
            (val / 1000) % 10,
            (val / 10000) % 10
        };
        if (lastVal == -999999) {
            for (int i = 0; i < 5; ++i) digits[i].setImmediate((float)d[i]);
        }
        else {
            for (int i = 0; i < 5; ++i) digits[i].target = (float)d[i];
        }
        lastVal = val;
        for (int i = 0; i < 5; ++i) {
            if (std::abs(digits[i].target - digits[i].value) > 10.0f) digits[i].setImmediate(digits[i].target);
            else digits[i].update(dt, 340.0f, 23.0f, usePhysics);
        }
    }
    bool isAnimating() const {
        for (int i = 0; i < 5; ++i) if (!digits[i].isSettled()) return true;
        return false;
    }
};

struct BgTriangle {
    float x = 0, y = 0, size = 10, speedY = 0.8f;
    float angle = 0, rotSpeed = 0.02f;
    float swayPhase = 0, swaySpeed = 0.02f;
};

struct ClickParticle {
    float prevX = 0, prevY = 0, prevAngle = 0;
    float x = 0, y = 0, vx = 0, vy = 0;
    float size = 10, angle = 0, rotSpeed = 0;
    float life = 0, maxLife = 0.72f;
};

struct GlowCacheEntry {
    std::wstring text;
    IDWriteTextFormat* font = nullptr;
    float w = 0, h = 0;
    BYTE r = 0, g = 0, b = 0;
    int glowQuality = 1;
    float glowSat = 0.30f;
    float glowSize = 0.30f;
    Microsoft::WRL::ComPtr<ID2D1BitmapRenderTarget> pRT;
    Microsoft::WRL::ComPtr<ID2D1Bitmap> pBmp;
};

enum class WidgetType {
    Toggle,
    Slider,
    Hue,
    Dropdown,
    Button,
    Input,
    Label,
    Progress,
    Image,
    Tabs,
    List,
    Lyrics,
    Section,
    Divider,
    Spacer
};

struct ListItemData {
    std::string id;
    std::wstring title;
    std::wstring subtitle;
    std::wstring badge;
};

struct LyricLineData {
    int timeMs = 0;
    std::wstring text;
};

struct DecodedImageData {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<uint8_t> bgra;
    BYTE accentR = 29, accentG = 185, accentB = 84;
    float brightness = 0.3f;
};

struct GuiWidget {
    std::string id;
    WidgetType type = WidgetType::Label;

    bool hasExplicitRect = false;
    D2D1_RECT_F explicitRect = { 0, 0, 0, 0 };
    D2D1_RECT_F computedRect = { 0, 0, 0, 0 };
    float preferredHeight = 0.0f;

    std::wstring label;
    bool visible = true;
    bool enabled = true;
    float hoverAnim = 0.0f;
    SpringFloat scaleSpring;
    float visibilityAnim = 1.0f;

    bool boolValue = false;
    SpringFloat toggleSpring;

    float floatValue = 0.0f;
    float minVal = 0.0f;
    float maxVal = 100.0f;
    float step = 1.0f;
    std::wstring unit;
    bool rollingNumbers = true;
    SpringFloat valueSpring;
    RollingNumber rollNum;

    float hue = 210.0f;
    SpringFloat hueSpring;

    std::vector<std::wstring> options;
    int intValue = 0;
    bool multiSelect = false;
    std::vector<float> optionSelectAnims;
    bool expanded = false;
    float expandAnim = 0.0f;
    SpringFloat selectedIdxSpring;

    std::string buttonStyle = "default";

    std::wstring textValue;
    std::wstring placeholder;
    bool password = false;
    bool focused = false;
    bool allSelected = false;
    float focusAnim = 0.0f;

    float fontSize = 13.0f;
    bool bold = false;
    int align = 0;
    bool textGlow = false;
    bool hasCustomColor = false;
    D2D1_COLOR_F customColor = D2D1::ColorF(1, 1, 1, 1);
    bool rollingText = false;
    bool marquee = false;
    std::wstring prevText;
    float textRollAnim = 1.0f;
    float marqueeTimer = 0.0f;

    std::wstring leftText;
    std::wstring rightText;
    bool progressGlow = true;
    float barHeight = 5.0f;

    std::string imageKey;
    float cornerRadius = 8.0f;
    float imageAlpha = 1.0f;
    bool imageGlow = false;
    bool crossfade = true;
    bool spin = false;
    float spinAngle = 0.0f;
    float spinSpeed = 30.0f;
    bool autoAccent = false;
    std::shared_ptr<DecodedImageData> currentImage;
    std::shared_ptr<DecodedImageData> oldImage;
    Microsoft::WRL::ComPtr<ID2D1Bitmap> d2dBitmap;
    Microsoft::WRL::ComPtr<ID2D1Bitmap> d2dOldBitmap;
    bool bitmapDirty = false;
    float crossfadeAnim = 1.0f;

    std::vector<ListItemData> listItems;
    int selectedIndex = -1;
    int hoverListIndex = -1;
    float scrollOffset = 0.0f;
    float targetScrollOffset = 0.0f;
    float listRowHeight = 36.0f;

    std::vector<LyricLineData> lyricLines;
    int lyricProgressMs = 0;
    bool lyricMode3d = false;
    int lyricGlowMode = 0;
    bool lyricFetching = false;
    float lyricScrollAnim = 0.0f;

    GuiWidget() {
        scaleSpring.setImmediate(1.0f);
        toggleSpring.setImmediate(0.0f);
        valueSpring.setImmediate(0.0f);
        hueSpring.setImmediate(210.0f);
        selectedIdxSpring.setImmediate(0.0f);
    }
};

struct GuiWindow {
    uint64_t ownerClientId = 0;
    std::string winId;
    HWND hwnd = nullptr;

    HDC hdcMem = nullptr;
    HBITMAP hBitmap = nullptr;
    HBITMAP hOldBitmap = nullptr;
    int surfaceW = 0;
    int surfaceH = 0;
    Microsoft::WRL::ComPtr<ID2D1DCRenderTarget> pDCRT;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> pSharedBrush;

    HDC hdcBlurCap = nullptr;
    HBITMAP hBmpBlurCap = nullptr;
    HBITMAP hOldBlurCap = nullptr;
    void* pBlurBits = nullptr;
    int blurCapW = 0;
    int blurCapH = 0;
    Microsoft::WRL::ComPtr<ID2D1BitmapRenderTarget> pCachedBlurRT;
    Microsoft::WRL::ComPtr<ID2D1Bitmap> pCachedBlurBmp;
    ULONGLONG lastBlurTick = 0;
    int lastBlurX = INT_MIN;
    int lastBlurY = INT_MIN;
    bool affinityExcluded = false;

    std::vector<std::shared_ptr<GlowCacheEntry>> glowCache;

    std::wstring title;
    std::wstring badge;
    std::wstring statusText;
    bool showHeader = true;
    bool showCloseButton = true;
    bool autoHeight = false;
    bool compact = false;
    bool accentBorder = false;
    bool bottomAccentWash = false;
    bool anchorBottom = false;
    float anchoredBottomY = 0.0f;
    bool followGeneralTheme = false;
    bool followGeneralEffects = false;
    std::string layoutMode = "stack";
    std::string closeAction = "hide";

    float targetW = 360.0f;
    float targetH = 480.0f;
    float currentH = 480.0f;
    float contentH = 480.0f;
    float scrollY = 0.0f;
    float targetScrollY = 0.0f;
    float scrollVel = 0.0f;
    float maxScrollY = 0.0f;
    float scrollbarAlpha = 0.0f;
    std::chrono::steady_clock::time_point lastMenuScrollTime{};
    bool hasMenuScrollLock = false;
    float minH = 80.0f;
    float maxH = 920.0f;
    float cornerRadius = 14.0f;
    float padding = 16.0f;
    float itemGap = 6.0f;
    float cardInset = 6.0f;

    bool darkMode = true;
    SpringFloat animDarkMode;
    float bgAlpha = 0.88f;
    bool hasCustomBg = false;
    D2D1_COLOR_F customBg = D2D1::ColorF(0.06f, 0.06f, 0.08f, 0.90f);

    D2D1_COLOR_F targetAccent = D2D1::ColorF(0.35f, 0.72f, 1.0f, 1.0f);
    D2D1_COLOR_F currentAccent = D2D1::ColorF(0.35f, 0.72f, 1.0f, 1.0f);
    D2D1_COLOR_F prevAccent = D2D1::ColorF(0.35f, 0.72f, 1.0f, 1.0f);
    bool multiAccentEnabled = false;
    float multiAccentBlend = 0.0f;
    float multiAccentRotation = 45.0f;
    float gradSpeedMult = 1.0f;
    std::vector<D2D1_COLOR_F> multiAccentTargets;
    std::vector<D2D1_COLOR_F> multiAccentCurrent;
    int colorTransMode = 0;
    float colorTransAngle = 45.0f;
    float colorTransAnim = 1.0f;

    bool enableBlur = false;
    float blurStrength = 0.55f;
    int glowQuality = 1;
    float glowSaturation = 0.30f;
    float glowSize = 0.30f;
    bool bgTriangles = false;
    bool clickParticles = false;
    bool physicsMotion = true;
    bool isGeneralSettingsWindow = false;
    std::wstring subtitleBadge;
    bool topmost = true;
    bool clickThrough = false;
    bool draggable = true;
    bool excludeFromCapture = false;
    bool closeOnBlur = false;
    bool visible = true;
    bool pendingDestroy = false;

    SpringFloat winAlpha;
    SpringFloat winScale;
    SpringFloat curX;
    SpringFloat curY;
    bool isDraggingWin = false;
    POINT dragStartCursor = { 0, 0 };
    float dragStartWinX = 0.0f;
    float dragStartWinY = 0.0f;

    bool mouseInWindow = false;
    bool trackingMouse = false;
    std::string activeDragWidgetId;
    float closeHoverAnim = 0.0f;
    SpringFloat closeScaleSpring;

    float elapsedSec = 0.0f;
    float gradPhase = 0.0f;
    std::vector<BgTriangle> triangles;
    std::vector<ClickParticle> particles;

    std::vector<std::shared_ptr<GuiWidget>> widgets;

    bool needsRedraw = true;
    bool isAnimating = true;

    GuiWindow() {
        winAlpha.setImmediate(0.0f);
        winAlpha.target = 1.0f;
        winScale.setImmediate(0.92f);
        winScale.target = 1.0f;
        animDarkMode.setImmediate(1.0f);
        closeScaleSpring.setImmediate(1.0f);
    }

    ~GuiWindow() {
        cleanupSurface();
        cleanupBlur();
    }

    void cleanupSurface() {
        glowCache.clear();
        pSharedBrush.Reset();
        pDCRT.Reset();
        if (hBitmap) {
            if (hdcMem && hOldBitmap) SelectObject(hdcMem, hOldBitmap);
            DeleteObject(hBitmap);
            hBitmap = nullptr;
            hOldBitmap = nullptr;
        }
        if (hdcMem) {
            DeleteDC(hdcMem);
            hdcMem = nullptr;
        }
        surfaceW = surfaceH = 0;
    }

    void cleanupBlur() {
        pCachedBlurBmp.Reset();
        pCachedBlurRT.Reset();
        if (hBmpBlurCap) {
            if (hdcBlurCap && hOldBlurCap) SelectObject(hdcBlurCap, hOldBlurCap);
            DeleteObject(hBmpBlurCap);
            hBmpBlurCap = nullptr;
            hOldBlurCap = nullptr;
            pBlurBits = nullptr;
        }
        if (hdcBlurCap) {
            DeleteDC(hdcBlurCap);
            hdcBlurCap = nullptr;
        }
        blurCapW = blurCapH = 0;
    }

    GuiWidget* findWidget(const std::string& id) {
        for (auto& w : widgets) {
            if (w && w->id == id) return w.get();
        }
        return nullptr;
    }
};

using EventEmitter = std::function<void(uint64_t clientId, const Json& eventMsg)>;

class PiyoRenderer {
public:
    bool initialize();
    void shutdown();

    void setEventEmitter(EventEmitter emitter) { eventEmitter_ = std::move(emitter); }

    std::shared_ptr<GuiWindow> createWindow(uint64_t clientId, const Json& msg, HINSTANCE hInstance, WNDPROC wndProc);
    void applyWindowUpdate(GuiWindow& win, const Json& msg);
    void applyWidgetSet(GuiWindow& win, const Json& msg, std::shared_ptr<DecodedImageData> preDecodedImage = nullptr);
    void applyWidgetPatch(GuiWindow& win, const Json& msg, std::shared_ptr<DecodedImageData> preDecodedImage = nullptr);
    void removeWidget(GuiWindow& win, const std::string& widgetId);

    bool updateAndRenderWindow(GuiWindow& win, float dt);

    void handleMouseMove(GuiWindow& win, int x, int y);
    void handleMouseLeave(GuiWindow& win);
    void handleLButtonDown(GuiWindow& win, int x, int y);
    void handleLButtonDblClk(GuiWindow& win, int x, int y);
    void handleLButtonUp(GuiWindow& win, int x, int y);
    void handleRButtonUp(GuiWindow& win, int x, int y);
    void handleMouseWheel(GuiWindow& win, int delta, int x, int y);
    void handleActivate(GuiWindow& win, bool active);
    void handleChar(GuiWindow& win, wchar_t ch);
    void handleKeyDown(GuiWindow& win, WPARAM vk);

    static std::shared_ptr<DecodedImageData> loadImageFromFileOffThread(const std::wstring& path);
    static std::shared_ptr<DecodedImageData> loadImageFromBytesOffThread(const uint8_t* data, size_t size);
    std::shared_ptr<DecodedImageData> loadImageFromFile(const std::wstring& path);
    std::shared_ptr<DecodedImageData> loadImageFromBytes(const uint8_t* data, size_t size);

    static constexpr float GLOW_PAD = 80.0f;

private:
    Microsoft::WRL::ComPtr<ID2D1Factory> pD2DFactory_;
    Microsoft::WRL::ComPtr<IDWriteFactory> pDWriteFactory_;
    Microsoft::WRL::ComPtr<IDWriteRenderingParams> pSmoothTextParams_;
    Microsoft::WRL::ComPtr<IWICImagingFactory> pWICFactory_;
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> pUnitTriangleGeo_;
    Microsoft::WRL::ComPtr<ID2D1StrokeStyle> pRoundStroke_;

    std::unordered_map<std::string, Microsoft::WRL::ComPtr<IDWriteTextFormat>> fontCache_;
    EventEmitter eventEmitter_;

    IDWriteTextFormat* getFont(float size, bool bold = false, int align = 0, const wchar_t* family = L"Yu Gothic UI");
    ID2D1SolidColorBrush* getBrush(GuiWindow& win, D2D1_COLOR_F col);
    bool isMultiAccentActive(const GuiWindow& win) const;
    bool createBlendedMultiAccentBrush(GuiWindow& win, D2D1_COLOR_F baseCol, float blend, float alpha, Microsoft::WRL::ComPtr<ID2D1Brush>& outBrush);
    bool createMultiAccentBrush(GuiWindow& win, float alpha, Microsoft::WRL::ComPtr<ID2D1Brush>& outBrush);

    bool ensureSurface(GuiWindow& win, int w, int h);
    void initBgTriangles(GuiWindow& win);
    void spawnClickParticles(GuiWindow& win, float x, float y);
    void layoutWidgets(GuiWindow& win, float dt);
    void updateWindowExStyles(GuiWindow& win);

    void drawBackgroundBlur(GuiWindow& win, const D2D1_RECT_F& cardRect, float radius);
    void drawNeonTriangle(GuiWindow& win, float x, float y, float size, float angleRad, float alphaScale, const D2D1_MATRIX_3X2_F& baseMat);
    void drawBoxGlow(GuiWindow& win, const D2D1_RECT_F& rect, float radius, float intensity, D2D1_COLOR_F col);
    ID2D1Bitmap* getOrCreateDeepGlowBitmap(GuiWindow& win, IDWriteTextFormat* font, const std::wstring& text, float w, float h, BYTE r, BYTE g, BYTE b);
    void drawGlowText(GuiWindow& win, const std::wstring& text, IDWriteTextFormat* font, const D2D1_RECT_F& rect, D2D1_COLOR_F textCol, D2D1_COLOR_F accentCol, float glowStrength, float alphaMult = 1.0f, bool useAccentText = false, bool drawGlow = true, bool drawText = true);
    void drawRollingNumber(GuiWindow& win, const RollingNumber& rn, int value, const std::wstring& unit, const D2D1_RECT_F& rect, D2D1_COLOR_F textCol, D2D1_COLOR_F accentCol, float hover, float alphaMult, float fontSize = 13.0f);

    void drawWidget(GuiWindow& win, GuiWidget& w, const D2D1_MATRIX_3X2_F& baseMat, D2D1_COLOR_F textCol, D2D1_COLOR_F accentCol, D2D1_COLOR_F bgCol, float dt);
    void updateSliderFromCursor(GuiWindow& win, GuiWidget& w, int mx);
    void updateHueFromCursor(GuiWindow& win, GuiWidget& w, int mx);
    void emitEvent(uint64_t clientId, const Json& msg);

    std::shared_ptr<DecodedImageData> decodeWicSource(IWICBitmapSource* source);
    static void extractAccentColor(DecodedImageData& img);
    static D2D1_RECT_F closeBtnRect(const GuiWindow& win);
};

}
