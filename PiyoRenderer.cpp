#include "PiyoRenderer.h"
#include "DeepGlowEngine.h"

#include <sstream>
#include <iomanip>
#include <fstream>
#include <cmath>

namespace PiyoGui {

static constexpr float kPi = 3.14159265358979323846f;

static std::wstring GenerateRandomString(int len) {
    static const wchar_t charset[] = L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    static thread_local std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<size_t> dist(0, (sizeof(charset) / sizeof(wchar_t)) - 2);
    std::wstring out;
    out.reserve((size_t)len);
    for (int i = 0; i < len; ++i) out.push_back(charset[dist(rng)]);
    return out;
}

static bool PtInRectF(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

static D2D1_COLOR_F LerpColor(D2D1_COLOR_F a, D2D1_COLOR_F b, float t, float alphaOverride = -1.0f) {
    t = std::clamp(t, 0.0f, 1.0f);
    return D2D1::ColorF(
        a.r + (b.r - a.r) * t,
        a.g + (b.g - a.g) * t,
        a.b + (b.b - a.b) * t,
        alphaOverride >= 0.0f ? alphaOverride : (a.a + (b.a - a.a) * t)
    );
}

static bool ParseColorArray(const Json& arr, D2D1_COLOR_F& out) {
    if (!arr.isArray() || arr.asArray().size() < 3) return false;
    const auto& v = arr.asArray();
    float r = v[0].asFloat(255.0f);
    float g = v[1].asFloat(255.0f);
    float b = v[2].asFloat(255.0f);
    float a = (v.size() >= 4) ? v[3].asFloat(1.0f) : 1.0f;
    if (r > 1.0f || g > 1.0f || b > 1.0f) {
        r /= 255.0f; g /= 255.0f; b /= 255.0f;
    }
    if (a > 1.0f) a /= 255.0f;
    out = D2D1::ColorF(std::clamp(r, 0.0f, 1.0f), std::clamp(g, 0.0f, 1.0f), std::clamp(b, 0.0f, 1.0f), std::clamp(a, 0.0f, 1.0f));
    return true;
}

static WidgetType ParseWidgetType(const std::string& s) {
    if (s == "toggle") return WidgetType::Toggle;
    if (s == "slider") return WidgetType::Slider;
    if (s == "hue") return WidgetType::Hue;
    if (s == "dropdown") return WidgetType::Dropdown;
    if (s == "button") return WidgetType::Button;
    if (s == "input") return WidgetType::Input;
    if (s == "label") return WidgetType::Label;
    if (s == "progress") return WidgetType::Progress;
    if (s == "image") return WidgetType::Image;
    if (s == "tabs") return WidgetType::Tabs;
    if (s == "list") return WidgetType::List;
    if (s == "lyrics") return WidgetType::Lyrics;
    if (s == "section") return WidgetType::Section;
    if (s == "divider") return WidgetType::Divider;
    if (s == "spacer") return WidgetType::Spacer;
    return WidgetType::Label;
}

bool PiyoRenderer::initialize() {
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, pD2DFactory_.GetAddressOf()))) {
        return false;
    }
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(pDWriteFactory_.GetAddressOf())))) {
        return false;
    }
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pWICFactory_));

    if (SUCCEEDED(pD2DFactory_->CreatePathGeometry(&pUnitTriangleGeo_))) {
        Microsoft::WRL::ComPtr<ID2D1GeometrySink> pSink;
        if (SUCCEEDED(pUnitTriangleGeo_->Open(&pSink))) {
            D2D1_POINT_2F p0 = D2D1::Point2F(0.0f, -1.0f);
            D2D1_POINT_2F p1 = D2D1::Point2F(0.8660254f, 0.5f);
            D2D1_POINT_2F p2 = D2D1::Point2F(-0.8660254f, 0.5f);
            pSink->BeginFigure(p0, D2D1_FIGURE_BEGIN_FILLED);
            pSink->AddLine(p1);
            pSink->AddLine(p2);
            pSink->EndFigure(D2D1_FIGURE_END_CLOSED);
            pSink->Close();
        }
    }

    D2D1_STROKE_STYLE_PROPERTIES strokeProps = D2D1::StrokeStyleProperties(
        D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
    pD2DFactory_->CreateStrokeStyle(strokeProps, nullptr, 0, &pRoundStroke_);

    if (pDWriteFactory_) {
        pDWriteFactory_->CreateCustomRenderingParams(
            1.0f, 0.2f, 0.0f,
            DWRITE_PIXEL_GEOMETRY_FLAT,
            DWRITE_RENDERING_MODE_OUTLINE,
            pSmoothTextParams_.GetAddressOf());
    }

    return true;
}

void PiyoRenderer::shutdown() {
    fontCache_.clear();
    pSmoothTextParams_.Reset();
    pRoundStroke_.Reset();
    pUnitTriangleGeo_.Reset();
    pWICFactory_.Reset();
    pDWriteFactory_.Reset();
    pD2DFactory_.Reset();
}

IDWriteTextFormat* PiyoRenderer::getFont(float size, bool bold, int align, const wchar_t* family) {
    if (!pDWriteFactory_) return nullptr;
    int sz10 = static_cast<int>(std::round(size * 10.0f));
    std::string key = WideToUtf8(family) + "|" + std::to_string(sz10) + "|" + (bold ? "B" : "R") + "|" + std::to_string(align);
    auto it = fontCache_.find(key);
    if (it != fontCache_.end()) return it->second.Get();

    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmt;
    HRESULT hr = pDWriteFactory_->CreateTextFormat(
        family, nullptr,
        bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_SEMI_BOLD,
        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
        size, L"ja-jp", &fmt);
    if (FAILED(hr) || !fmt) return nullptr;

    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    if (align == 1) fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    else if (align == 2) fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
    else fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);

    auto* raw = fmt.Get();
    fontCache_[key] = std::move(fmt);
    return raw;
}

ID2D1SolidColorBrush* PiyoRenderer::getBrush(GuiWindow& win, D2D1_COLOR_F col) {
    if (!win.pDCRT) return nullptr;
    if (!win.pSharedBrush) {
        win.pDCRT->CreateSolidColorBrush(col, &win.pSharedBrush);
    }
    else {
        win.pSharedBrush->SetColor(col);
    }
    return win.pSharedBrush.Get();
}

bool PiyoRenderer::ensureSurface(GuiWindow& win, int w, int h) {
    w = std::max(1, w);
    h = std::max(1, h);
    if (win.pDCRT && win.hdcMem && win.hBitmap && win.surfaceW == w && win.surfaceH == h) {
        return true;
    }

    if (!win.hdcMem) {
        HDC hdcScr = GetDC(nullptr);
        win.hdcMem = CreateCompatibleDC(hdcScr);
        ReleaseDC(nullptr, hdcScr);
    }

    if (win.hBitmap) {
        SelectObject(win.hdcMem, win.hOldBitmap);
        DeleteObject(win.hBitmap);
        win.hBitmap = nullptr;
        win.hOldBitmap = nullptr;
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    win.hBitmap = CreateDIBSection(win.hdcMem, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!win.hBitmap) return false;
    win.hOldBitmap = (HBITMAP)SelectObject(win.hdcMem, win.hBitmap);
    win.surfaceW = w;
    win.surfaceH = h;

    if (!win.pDCRT) {
        D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
            96.0f, 96.0f);
        if (FAILED(pD2DFactory_->CreateDCRenderTarget(&props, &win.pDCRT))) {
            return false;
        }
    }
    return true;
}

void PiyoRenderer::initBgTriangles(GuiWindow& win) {
    win.triangles.clear();
    static thread_local std::mt19937 rng(std::random_device{}());
    std::uniform_real_distribution<float> rx(10.0f, std::max(20.0f, win.targetW - 10.0f));
    std::uniform_real_distribution<float> ry(10.0f, std::max(20.0f, win.targetH - 10.0f));
    std::uniform_real_distribution<float> rs(6.0f, 20.0f);
    std::uniform_real_distribution<float> rsp(12.0f, 34.0f);
    std::uniform_real_distribution<float> ra(0.0f, 6.28318f);
    std::uniform_real_distribution<float> rrot(-1.1f, 1.1f);
    std::uniform_real_distribution<float> rsw(0.8f, 2.2f);

    for (int i = 0; i < 16; ++i) {
        BgTriangle t;
        t.x = rx(rng);
        t.y = ry(rng);
        t.size = rs(rng);
        t.speedY = rsp(rng);
        t.angle = ra(rng);
        t.rotSpeed = rrot(rng);
        t.swayPhase = ra(rng);
        t.swaySpeed = rsw(rng);
        win.triangles.push_back(t);
    }
}

void PiyoRenderer::spawnClickParticles(GuiWindow& win, float x, float y) {
    static thread_local std::mt19937 rng(std::random_device{}());
    std::uniform_real_distribution<float> rAngle(0.0f, 6.28318f);
    std::uniform_real_distribution<float> rSpeed(65.0f, 210.0f);
    std::uniform_real_distribution<float> rSize(5.0f, 13.0f);
    std::uniform_real_distribution<float> rRot(-7.0f, 7.0f);
    std::uniform_real_distribution<float> rLife(0.45f, 0.78f);

    for (int i = 0; i < 10; ++i) {
        float ang = rAngle(rng);
        float spd = rSpeed(rng);
        ClickParticle p;
        p.x = p.prevX = x;
        p.y = p.prevY = y;
        p.vx = std::cos(ang) * spd;
        p.vy = std::sin(ang) * spd - 35.0f;
        p.size = rSize(rng);
        p.angle = p.prevAngle = rAngle(rng);
        p.rotSpeed = rRot(rng);
        p.maxLife = rLife(rng);
        p.life = 0.0f;
        win.particles.push_back(p);
    }
    if (win.particles.size() > 80) {
        win.particles.erase(win.particles.begin(), win.particles.begin() + (win.particles.size() - 80));
    }
}

void PiyoRenderer::updateWindowExStyles(GuiWindow& win) {
    if (!win.hwnd) return;
    LONG_PTR ex = GetWindowLongPtrW(win.hwnd, GWL_EXSTYLE);
    ex |= WS_EX_LAYERED | WS_EX_TOOLWINDOW;
    if (win.clickThrough) ex |= WS_EX_TRANSPARENT;
    else ex &= ~WS_EX_TRANSPARENT;
    SetWindowLongPtrW(win.hwnd, GWL_EXSTYLE, ex);

    SetWindowPos(win.hwnd, win.topmost ? HWND_TOPMOST : HWND_NOTOPMOST,
        0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);

    bool wantExclude = win.enableBlur || win.excludeFromCapture;
    if (wantExclude != win.affinityExcluded) {
        if (SetWindowDisplayAffinity(win.hwnd, wantExclude ? 0x00000011 : 0x00000000)) {
            win.affinityExcluded = wantExclude;
        }
    }
}

std::shared_ptr<GuiWindow> PiyoRenderer::createWindow(uint64_t clientId, const Json& msg, HINSTANCE hInstance, WNDPROC wndProc) {
    auto win = std::make_shared<GuiWindow>();
    win->ownerClientId = clientId;
    win->winId = msg.getString("id", "main");
    win->title = Utf8ToWide(msg.getString("title", "Piyo GUI"));
    win->badge = Utf8ToWide(msg.getString("badge", ""));
    win->statusText = Utf8ToWide(msg.getString("statusText", ""));
    win->showHeader = msg.getBool("showHeader", true);
    win->showCloseButton = msg.getBool("showCloseButton", true);
    win->autoHeight = msg.getBool("autoHeight", false);
    win->compact = msg.getBool("compact", false);
    win->accentBorder = msg.getBool("accentBorder", win->compact);
    win->bottomAccentWash = msg.getBool("bottomAccentWash", false);
    win->anchorBottom = msg.getBool("anchorBottom", false);
    win->followGeneralTheme = msg.getBool("followGeneralTheme", false);
    win->followGeneralEffects = msg.getBool("followGeneralEffects", false);
    win->layoutMode = msg.getString("layout", "stack");
    win->closeAction = msg.getString("closeAction", "hide");

    win->targetW = std::clamp(msg.getFloat("width", 360.0f), 120.0f, 1920.0f);
    if (msg.contains("minHeight")) win->minH = std::clamp(msg.getFloat("minHeight", win->minH), 60.0f, 1400.0f);
    if (msg.contains("maxHeight")) win->maxH = std::clamp(msg.getFloat("maxHeight", win->maxH), win->minH, 1600.0f);
    win->targetH = std::clamp(msg.getFloat("height", 460.0f), 60.0f, 1400.0f);
    win->currentH = win->targetH;
    win->cornerRadius = std::clamp(msg.getFloat("cornerRadius", 14.0f), 0.0f, 40.0f);
    win->padding = std::clamp(msg.getFloat("padding", 16.0f), 4.0f, 48.0f);
    win->itemGap = std::clamp(msg.getFloat("itemGap", 6.0f), 0.0f, 32.0f);
    win->cardInset = std::clamp(msg.getFloat("cardInset", 6.0f), 0.0f, 24.0f);

    win->darkMode = msg.getBool("darkMode", true);
    win->animDarkMode.setImmediate(win->darkMode ? 1.0f : 0.0f);
    win->bgAlpha = std::clamp(msg.getFloat("bgAlpha", 0.88f), 0.05f, 1.0f);
    if (msg.contains("bgColor")) {
        win->hasCustomBg = ParseColorArray(msg.at("bgColor"), win->customBg);
    }
    if (msg.contains("accent")) {
        D2D1_COLOR_F acc{};
        if (ParseColorArray(msg.at("accent"), acc)) {
            win->targetAccent = win->currentAccent = win->prevAccent = acc;
        }
    }
    win->multiAccentEnabled = msg.getBool("multiAccentEnabled", false);
    win->multiAccentRotation = msg.getFloat("multiAccentRotation", 45.0f);
    if (msg.contains("multiAccents") && msg.at("multiAccents").isArray()) {
        for (const auto& item : msg.at("multiAccents").asArray()) {
            D2D1_COLOR_F c{};
            if (ParseColorArray(item, c)) {
                win->multiAccentTargets.push_back(c);
                win->multiAccentCurrent.push_back(c);
                if (win->multiAccentTargets.size() >= 6) break;
            }
        }
    }
    win->multiAccentBlend = (win->multiAccentEnabled && win->multiAccentCurrent.size() > 1) ? 1.0f : 0.0f;
    win->colorTransMode = msg.getInt("colorTransMode", 0);
    win->colorTransAngle = msg.getFloat("colorTransAngle", 45.0f);

    win->enableBlur = msg.getBool("blur", false);
    win->blurStrength = std::clamp(msg.getFloat("blurStrength", 0.55f), 0.05f, 1.0f);
    win->glowQuality = std::clamp(msg.getInt("glowQuality", 1), 0, 3);
    win->glowSaturation = std::clamp(msg.getFloat("glowSaturation", 0.30f), 0.0f, 1.0f);
    win->glowSize = std::clamp(msg.getFloat("glowSize", 0.30f), 0.0f, 1.0f);
    win->bgTriangles = msg.getBool("bgTriangles", false);
    win->clickParticles = msg.getBool("clickParticles", false);
    win->physicsMotion = msg.getBool("physicsMotion", true);
    win->isGeneralSettingsWindow = msg.getBool("isGeneralSettings", false);
    win->subtitleBadge = Utf8ToWide(msg.getString("subtitleBadge", ""));
    win->topmost = msg.getBool("topmost", true);
    win->clickThrough = msg.getBool("clickThrough", false);
    win->draggable = msg.getBool("draggable", true);
    win->excludeFromCapture = msg.getBool("excludeFromCapture", false);
    win->closeOnBlur = msg.getBool("closeOnBlur", false);
    win->visible = msg.getBool("visible", true);

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    float initX = (screenW - win->targetW) * 0.5f;
    float initY = (screenH - win->targetH) * 0.5f;
    if (msg.contains("x") && msg.at("x").isNumber()) initX = msg.getFloat("x", initX);
    if (msg.contains("y") && msg.at("y").isNumber()) initY = msg.getFloat("y", initY);
    win->curX.setImmediate(initX);
    win->curY.setImmediate(initY);
    if (win->anchorBottom) {
        win->anchoredBottomY = msg.contains("anchorBottomY") ? msg.getFloat("anchorBottomY", initY + win->targetH) : (initY + win->targetH);
    }

    win->winAlpha.setImmediate(0.0f);
    win->winAlpha.target = win->visible ? 1.0f : 0.0f;
    win->winScale.setImmediate(win->visible ? 0.92f : 0.90f);
    win->winScale.target = win->visible ? 1.0f : 0.90f;

    std::wstring className = L"PiyoModernGuiWindowClass";
    static bool s_classRegistered = false;
    if (!s_classRegistered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_DBLCLKS;
        wc.lpfnWndProc = wndProc;
        wc.hInstance = hInstance;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.lpszClassName = className.c_str();
        RegisterClassExW(&wc);
        s_classRegistered = true;
    }

    std::wstring winTitle = msg.getBool("randomTitle", false) ? GenerateRandomString(14) : (win->title.empty() ? L"PiyoModernGUI" : win->title);
    DWORD exStyle = WS_EX_LAYERED | WS_EX_TOOLWINDOW | (win->topmost ? WS_EX_TOPMOST : 0) | (win->clickThrough ? WS_EX_TRANSPARENT : 0);

    win->hwnd = CreateWindowExW(
        exStyle, className.c_str(), winTitle.c_str(), WS_POPUP,
        static_cast<int>(initX), static_cast<int>(initY),
        static_cast<int>(win->targetW), static_cast<int>(win->targetH),
        nullptr, nullptr, hInstance, win.get());
    if (!win->hwnd) return nullptr;

    SetWindowLongPtrW(win->hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(win.get()));
    updateWindowExStyles(*win);

    if (win->bgTriangles) initBgTriangles(*win);

    if (win->visible) {
        ShowWindow(win->hwnd, win->closeOnBlur ? SW_SHOW : SW_SHOWNOACTIVATE);
        if (win->closeOnBlur) SetForegroundWindow(win->hwnd);
    }

    if (msg.contains("widgets") && msg.at("widgets").isArray()) {
        for (const auto& wj : msg.at("widgets").asArray()) {
            applyWidgetSet(*win, wj);
        }
    }

    if (win->autoHeight && win->layoutMode == "stack") {
        layoutWidgets(*win, 0.016f);
        win->currentH = win->targetH;
        if (win->anchorBottom) {
            float topY = std::max(8.0f, win->anchoredBottomY - win->currentH);
            win->curY.setImmediate(topY);
        }
    }

    ensureSurface(*win, static_cast<int>(win->targetW), static_cast<int>(win->currentH));
    win->needsRedraw = true;
    win->isAnimating = true;
    return win;
}

void PiyoRenderer::applyWindowUpdate(GuiWindow& win, const Json& msg) {
    if (msg.contains("title")) win.title = Utf8ToWide(msg.getString("title"));
    if (msg.contains("badge")) win.badge = Utf8ToWide(msg.getString("badge"));
    if (msg.contains("statusText")) win.statusText = Utf8ToWide(msg.getString("statusText"));
    if (msg.contains("showHeader")) win.showHeader = msg.getBool("showHeader", win.showHeader);
    if (msg.contains("showCloseButton")) win.showCloseButton = msg.getBool("showCloseButton", win.showCloseButton);
    if (msg.contains("autoHeight")) win.autoHeight = msg.getBool("autoHeight", win.autoHeight);
    if (msg.contains("minHeight")) win.minH = std::clamp(msg.getFloat("minHeight", win.minH), 60.0f, 1400.0f);
    if (msg.contains("maxHeight")) win.maxH = std::clamp(msg.getFloat("maxHeight", win.maxH), win.minH, 1600.0f);
    if (msg.contains("compact")) win.compact = msg.getBool("compact", win.compact);
    if (msg.contains("accentBorder")) win.accentBorder = msg.getBool("accentBorder", win.accentBorder);
    if (msg.contains("bottomAccentWash")) win.bottomAccentWash = msg.getBool("bottomAccentWash", win.bottomAccentWash);
    if (msg.contains("anchorBottom")) win.anchorBottom = msg.getBool("anchorBottom", win.anchorBottom);
    if (msg.contains("anchorBottomY")) win.anchoredBottomY = msg.getFloat("anchorBottomY", win.anchoredBottomY);
    if (msg.contains("followGeneralTheme")) win.followGeneralTheme = msg.getBool("followGeneralTheme", win.followGeneralTheme);
    if (msg.contains("followGeneralEffects")) win.followGeneralEffects = msg.getBool("followGeneralEffects", win.followGeneralEffects);
    if (msg.contains("width")) win.targetW = std::clamp(msg.getFloat("width", win.targetW), 120.0f, 1920.0f);
    if (msg.contains("height")) win.targetH = std::clamp(msg.getFloat("height", win.targetH), 60.0f, 1400.0f);
    if (msg.contains("x") && msg.at("x").isNumber()) {
        float nx = msg.getFloat("x", win.curX.target);
        if (msg.getBool("immediatePos", false)) win.curX.setImmediate(nx);
        else win.curX.target = nx;
    }
    if (msg.contains("y") && msg.at("y").isNumber()) {
        float ny = msg.getFloat("y", win.curY.target);
        if (msg.getBool("immediatePos", false)) win.curY.setImmediate(ny);
        else win.curY.target = ny;
    }
    if (msg.contains("darkMode")) win.darkMode = msg.getBool("darkMode", win.darkMode);
    if (msg.contains("bgAlpha")) win.bgAlpha = std::clamp(msg.getFloat("bgAlpha", win.bgAlpha), 0.05f, 1.0f);
    if (msg.contains("bgColor")) {
        if (msg.at("bgColor").isNull()) win.hasCustomBg = false;
        else win.hasCustomBg = ParseColorArray(msg.at("bgColor"), win.customBg);
    }
    if (msg.contains("accent")) {
        D2D1_COLOR_F acc{};
        if (ParseColorArray(msg.at("accent"), acc)) {
            if (std::abs(acc.r - win.targetAccent.r) > 0.005f ||
                std::abs(acc.g - win.targetAccent.g) > 0.005f ||
                std::abs(acc.b - win.targetAccent.b) > 0.005f) {
                win.prevAccent = win.currentAccent;
                win.targetAccent = acc;
                win.colorTransAnim = 0.0f;
            }
        }
    }
    if (msg.contains("colorTransMode")) win.colorTransMode = msg.getInt("colorTransMode", win.colorTransMode);
    if (msg.contains("colorTransAngle")) win.colorTransAngle = msg.getFloat("colorTransAngle", win.colorTransAngle);
    if (msg.contains("multiAccentEnabled")) win.multiAccentEnabled = msg.getBool("multiAccentEnabled", win.multiAccentEnabled);
    if (msg.contains("multiAccentRotation")) win.multiAccentRotation = msg.getFloat("multiAccentRotation", win.multiAccentRotation);
    if (msg.contains("multiAccents") && msg.at("multiAccents").isArray()) {
        std::vector<D2D1_COLOR_F> parsed;
        for (const auto& item : msg.at("multiAccents").asArray()) {
            D2D1_COLOR_F c{};
            if (ParseColorArray(item, c)) {
                parsed.push_back(c);
                if (parsed.size() >= 6) break;
            }
        }
        if (parsed.size() > 1) {
            win.multiAccentTargets = parsed;
            if (win.multiAccentCurrent.empty()) {
                win.multiAccentCurrent = parsed;
            }
            else if (win.multiAccentCurrent.size() < parsed.size()) {
                while (win.multiAccentCurrent.size() < parsed.size()) {
                    win.multiAccentCurrent.push_back(win.currentAccent);
                }
            }
            else if (win.multiAccentCurrent.size() > parsed.size()) {
                win.multiAccentCurrent.resize(parsed.size());
            }
        }
    }

    bool styleChanged = false;
    if (msg.contains("blur")) {
        bool nb = msg.getBool("blur", win.enableBlur);
        if (nb != win.enableBlur) { win.enableBlur = nb; styleChanged = true; win.lastBlurTick = 0; }
    }
    if (msg.contains("blurStrength")) {
        win.blurStrength = std::clamp(msg.getFloat("blurStrength", win.blurStrength), 0.05f, 1.0f);
        win.lastBlurTick = 0;
    }
    if (msg.contains("glowQuality")) {
        int nq = std::clamp(msg.getInt("glowQuality", win.glowQuality), 0, 3);
        if (nq != win.glowQuality) {
            win.glowQuality = nq;
            win.glowCache.clear();
        }
    }
    if (msg.contains("glowSaturation")) {
        float ns = std::clamp(msg.getFloat("glowSaturation", win.glowSaturation), 0.0f, 1.0f);
        if (std::abs(ns - win.glowSaturation) > 0.005f) {
            win.glowSaturation = ns;
            win.glowCache.clear();
        }
    }
    if (msg.contains("glowSize")) {
        float ns = std::clamp(msg.getFloat("glowSize", win.glowSize), 0.0f, 1.0f);
        if (std::abs(ns - win.glowSize) > 0.005f) {
            win.glowSize = ns;
            win.glowCache.clear();
            win.needsRedraw = true;
            win.isAnimating = true;
        }
    }
    if (msg.contains("bgTriangles")) {
        bool nt = msg.getBool("bgTriangles", win.bgTriangles);
        if (nt && !win.bgTriangles && win.triangles.empty()) initBgTriangles(win);
        win.bgTriangles = nt;
    }
    if (msg.contains("clickParticles")) win.clickParticles = msg.getBool("clickParticles", win.clickParticles);
    if (msg.contains("physicsMotion")) win.physicsMotion = msg.getBool("physicsMotion", win.physicsMotion);
    if (msg.contains("subtitleBadge")) win.subtitleBadge = Utf8ToWide(msg.getString("subtitleBadge"));
    if (msg.contains("topmost")) { win.topmost = msg.getBool("topmost", win.topmost); styleChanged = true; }
    if (msg.contains("clickThrough")) { win.clickThrough = msg.getBool("clickThrough", win.clickThrough); styleChanged = true; }
    if (msg.contains("draggable")) win.draggable = msg.getBool("draggable", win.draggable);
    if (msg.contains("excludeFromCapture")) { win.excludeFromCapture = msg.getBool("excludeFromCapture", win.excludeFromCapture); styleChanged = true; }
    if (msg.contains("closeOnBlur")) win.closeOnBlur = msg.getBool("closeOnBlur", win.closeOnBlur);
    if (msg.contains("visible")) {
        bool vis = msg.getBool("visible", win.visible);
        win.visible = vis;
        if (vis && win.hwnd) {
            ShowWindow(win.hwnd, win.closeOnBlur ? SW_SHOW : SW_SHOWNOACTIVATE);
            if (win.closeOnBlur) SetForegroundWindow(win.hwnd);
            win.winAlpha.target = 1.0f;
            win.winScale.target = 1.0f;
        }
        else {
            win.winAlpha.target = 0.0f;
            win.winScale.target = 0.92f;
        }
    }
    if (styleChanged) updateWindowExStyles(win);
    win.needsRedraw = true;
    win.isAnimating = true;
}

void PiyoRenderer::applyWidgetSet(GuiWindow& win, const Json& msg, std::shared_ptr<DecodedImageData> preDecodedImage) {
    std::string id = msg.getString("id");
    if (id.empty()) return;

    GuiWidget* w = win.findWidget(id);
    bool isNew = false;
    if (!w) {
        auto nw = std::make_shared<GuiWidget>();
        nw->id = id;
        nw->type = ParseWidgetType(msg.getString("widget", msg.getString("kind", "label")));
        win.widgets.push_back(nw);
        w = nw.get();
        isNew = true;
    }
    else if (msg.contains("widget") || msg.contains("kind")) {
        w->type = ParseWidgetType(msg.getString("widget", msg.getString("kind", "label")));
    }

    applyWidgetPatch(win, msg, std::move(preDecodedImage));
    if (isNew) {
        w->toggleSpring.setImmediate(w->boolValue ? 1.0f : 0.0f);
        w->valueSpring.setImmediate(w->floatValue);
        w->hueSpring.setImmediate(w->hue);
        w->selectedIdxSpring.setImmediate(static_cast<float>(w->intValue));
        w->visibilityAnim = w->visible ? 1.0f : 0.0f;
    }
}

void PiyoRenderer::applyWidgetPatch(GuiWindow& win, const Json& msg, std::shared_ptr<DecodedImageData> preDecodedImage) {
    std::string id = msg.getString("id");
    if (id.empty()) return;
    GuiWidget* w = win.findWidget(id);
    if (!w) return;

    if (msg.contains("label")) {
        std::wstring nextText = Utf8ToWide(msg.getString("label"));
        if (w->type == WidgetType::Label && w->rollingText && nextText != w->label && !w->label.empty()) {
            w->prevText = w->label;
            w->textRollAnim = 0.0f;
        }
        w->label = std::move(nextText);
    }
    if (msg.contains("text")) {
        std::wstring nextText = Utf8ToWide(msg.getString("text"));
        if (w->type == WidgetType::Label && w->rollingText && nextText != w->label && !w->label.empty()) {
            w->prevText = w->label;
            w->textRollAnim = 0.0f;
        }
        w->label = std::move(nextText);
    }
    if (msg.contains("visible")) {
        w->visible = msg.getBool("visible", w->visible);
        if (!w->visible) w->expanded = false;
    }
    if (msg.contains("enabled")) {
        w->enabled = msg.getBool("enabled", w->enabled);
        if (!w->enabled) w->expanded = false;
    }
    if (msg.contains("height")) w->preferredHeight = msg.getFloat("height", w->preferredHeight);

    if (msg.contains("rect") && msg.at("rect").isArray() && msg.at("rect").asArray().size() >= 4) {
        const auto& r = msg.at("rect").asArray();
        w->hasExplicitRect = true;
        w->explicitRect = D2D1::RectF(r[0].asFloat(), r[1].asFloat(), r[0].asFloat() + r[2].asFloat(), r[1].asFloat() + r[3].asFloat());
    }

    if (msg.contains("value")) {
        const Json& v = msg.at("value");
        if (w->type == WidgetType::Toggle) {
            w->boolValue = v.asBool(w->boolValue);
        }
        else if (w->type == WidgetType::Slider || w->type == WidgetType::Progress) {
            w->floatValue = v.asFloat(w->floatValue);
        }
        else if (w->type == WidgetType::Hue) {
            w->hue = std::fmod(std::max(0.0f, v.asFloat(w->hue)), 360.0f);
        }
        else if (w->type == WidgetType::Dropdown || w->type == WidgetType::Tabs) {
            w->intValue = v.asInt(w->intValue);
        }
        else if (w->type == WidgetType::Input) {
            w->textValue = Utf8ToWide(v.asString());
        }
        else if (w->type == WidgetType::List) {
            w->selectedIndex = v.asInt(w->selectedIndex);
        }
    }

    if (msg.contains("min")) w->minVal = msg.getFloat("min", w->minVal);
    if (msg.contains("max")) w->maxVal = msg.getFloat("max", w->maxVal);
    if (msg.contains("step")) w->step = std::max(0.0001f, msg.getFloat("step", w->step));
    if (msg.contains("unit")) w->unit = Utf8ToWide(msg.getString("unit"));
    if (msg.contains("rollingNumbers")) w->rollingNumbers = msg.getBool("rollingNumbers", w->rollingNumbers);

    if (msg.contains("hue")) w->hue = std::fmod(std::max(0.0f, msg.getFloat("hue", w->hue)), 360.0f);
    if (msg.contains("rgb") && msg.at("rgb").isArray() && msg.at("rgb").asArray().size() >= 3) {
        D2D1_COLOR_F c{};
        if (ParseColorArray(msg.at("rgb"), c)) {
            w->hue = RgbToHue(c.r, c.g, c.b);
        }
    }

    if (msg.contains("multiSelect")) w->multiSelect = msg.getBool("multiSelect", w->multiSelect);
    if (msg.contains("options") && msg.at("options").isArray()) {
        w->options.clear();
        for (const auto& o : msg.at("options").asArray()) {
            w->options.push_back(Utf8ToWide(o.asString()));
        }
        w->optionSelectAnims.assign(w->options.size(), 0.0f);
        if (w->multiSelect) {
            for (size_t i = 0; i < w->options.size(); ++i) {
                bool on = (i == 0) ? (w->intValue == 0) : ((w->intValue & (1 << (static_cast<int>(i) - 1))) != 0);
                w->optionSelectAnims[i] = on ? 1.0f : 0.0f;
            }
        }
    }
    if (msg.contains("style")) w->buttonStyle = msg.getString("style", "default");
    if (msg.contains("placeholder")) w->placeholder = Utf8ToWide(msg.getString("placeholder"));
    if (msg.contains("password")) w->password = msg.getBool("password", w->password);

    if (msg.contains("fontSize")) w->fontSize = std::clamp(msg.getFloat("fontSize", w->fontSize), 8.0f, 48.0f);
    if (msg.contains("bold")) w->bold = msg.getBool("bold", w->bold);
    if (msg.contains("align")) {
        std::string a = msg.getString("align", "left");
        w->align = (a == "center") ? 1 : (a == "right" ? 2 : 0);
    }
    if (msg.contains("glow")) {
        bool g = msg.getBool("glow", false);
        w->textGlow = g;
        w->progressGlow = g;
        w->imageGlow = g;
    }
    if (msg.contains("color")) {
        if (msg.at("color").isNull()) w->hasCustomColor = false;
        else w->hasCustomColor = ParseColorArray(msg.at("color"), w->customColor);
    }
    if (msg.contains("rolling")) w->rollingText = msg.getBool("rolling", w->rollingText);
    if (msg.contains("marquee")) w->marquee = msg.getBool("marquee", w->marquee);

    if (msg.contains("leftText")) w->leftText = Utf8ToWide(msg.getString("leftText"));
    if (msg.contains("rightText")) w->rightText = Utf8ToWide(msg.getString("rightText"));
    if (msg.contains("barHeight")) w->barHeight = std::clamp(msg.getFloat("barHeight", w->barHeight), 2.0f, 16.0f);

    if (msg.contains("cornerRadius")) w->cornerRadius = msg.getFloat("cornerRadius", w->cornerRadius);
    if (msg.contains("alpha")) w->imageAlpha = std::clamp(msg.getFloat("alpha", w->imageAlpha), 0.0f, 1.0f);
    if (msg.contains("crossfade")) w->crossfade = msg.getBool("crossfade", w->crossfade);
    if (msg.contains("spin")) w->spin = msg.getBool("spin", w->spin);
    if (msg.contains("spinSpeed")) w->spinSpeed = msg.getFloat("spinSpeed", w->spinSpeed);
    if (msg.contains("autoAccent")) w->autoAccent = msg.getBool("autoAccent", w->autoAccent);

    std::shared_ptr<DecodedImageData> newlyLoaded = std::move(preDecodedImage);
    if (!newlyLoaded && msg.contains("path") && msg.at("path").isString()) {
        std::string p = msg.getString("path");
        bool forceReload = msg.getBool("forceReload", false);
        if (!p.empty() && (forceReload || p != w->imageKey)) {
            w->imageKey = p;
            newlyLoaded = loadImageFromFile(Utf8ToWide(p));
        }
    }
    else if (!newlyLoaded && msg.contains("base64") && msg.at("base64").isString()) {
        std::string b64 = msg.getString("base64");
        if (!b64.empty()) {
            auto bytes = Base64Decode(b64);
            if (!bytes.empty()) {
                newlyLoaded = loadImageFromBytes(bytes.data(), bytes.size());
            }
        }
    }
    else if (newlyLoaded && msg.contains("path") && msg.at("path").isString()) {
        w->imageKey = msg.getString("path");
    }
    if (newlyLoaded) {
        if (w->crossfade && w->currentImage) {
            w->oldImage = w->currentImage;
            w->crossfadeAnim = 0.0f;
        }
        else {
            w->oldImage.reset();
            w->crossfadeAnim = 1.0f;
        }
        w->currentImage = newlyLoaded;
        w->bitmapDirty = true;

        if (w->autoAccent) {
            win.prevAccent = win.currentAccent;
            win.targetAccent = D2D1::ColorF(newlyLoaded->accentR / 255.0f, newlyLoaded->accentG / 255.0f, newlyLoaded->accentB / 255.0f, 1.0f);
            win.colorTransAnim = 0.0f;

            Json ev = Json::object();
            ev["type"] = "win.accentExtracted";
            ev["win"] = win.winId;
            ev["id"] = w->id;
            ev["r"] = (int)newlyLoaded->accentR;
            ev["g"] = (int)newlyLoaded->accentG;
            ev["b"] = (int)newlyLoaded->accentB;
            ev["brightness"] = newlyLoaded->brightness;
            emitEvent(win.ownerClientId, ev);
        }
    }

    if (msg.contains("items") && msg.at("items").isArray()) {
        w->listItems.clear();
        for (const auto& it : msg.at("items").asArray()) {
            ListItemData row;
            row.id = it.getString("id");
            row.title = Utf8ToWide(it.getString("title"));
            row.subtitle = Utf8ToWide(it.getString("subtitle"));
            row.badge = Utf8ToWide(it.getString("badge"));
            w->listItems.push_back(std::move(row));
        }
        if (w->selectedIndex >= (int)w->listItems.size()) {
            w->selectedIndex = (int)w->listItems.size() - 1;
        }
    }
    if (msg.contains("rowHeight")) w->listRowHeight = std::clamp(msg.getFloat("rowHeight", w->listRowHeight), 24.0f, 80.0f);

    if (msg.contains("lines") && msg.at("lines").isArray()) {
        w->lyricLines.clear();
        for (const auto& ln : msg.at("lines").asArray()) {
            LyricLineData ld;
            ld.timeMs = ln.getInt("timeMs", 0);
            ld.text = Utf8ToWide(ln.getString("text"));
            w->lyricLines.push_back(std::move(ld));
        }
    }
    if (msg.contains("progressMs")) w->lyricProgressMs = msg.getInt("progressMs", w->lyricProgressMs);
    if (msg.contains("mode3d")) w->lyricMode3d = msg.getBool("mode3d", w->lyricMode3d);
    if (msg.contains("glowMode")) w->lyricGlowMode = msg.getInt("glowMode", w->lyricGlowMode);
    if (msg.contains("fetching")) w->lyricFetching = msg.getBool("fetching", w->lyricFetching);

    win.needsRedraw = true;
    win.isAnimating = true;
}

void PiyoRenderer::removeWidget(GuiWindow& win, const std::string& widgetId) {
    win.widgets.erase(
        std::remove_if(win.widgets.begin(), win.widgets.end(),
            [&](const std::shared_ptr<GuiWidget>& w) { return w && w->id == widgetId; }),
        win.widgets.end());
    win.needsRedraw = true;
    win.isAnimating = true;
}

D2D1_RECT_F PiyoRenderer::closeBtnRect(const GuiWindow& win) {
    float r = win.targetW - win.cardInset - 14.0f;
    float t = win.cardInset + 10.0f;
    return D2D1::RectF(r - 28.0f, t, r, t + 28.0f);
}

void PiyoRenderer::layoutWidgets(GuiWindow& win, float dt) {
    float left = win.cardInset + win.padding;
    float right = win.targetW - win.cardInset - win.padding;
    float headerH = win.showHeader ? (win.isGeneralSettingsWindow ? 64.0f : 50.0f) : (win.compact ? 12.0f : win.padding);
    float curY = win.cardInset + headerH;

    for (auto& sp : win.widgets) {
        if (!sp) continue;
        GuiWidget& w = *sp;

        float targetVis = w.visible ? 1.0f : 0.0f;
        w.visibilityAnim = DampLerp(w.visibilityAnim, targetVis, 16.0f, dt);

        if (w.type == WidgetType::Dropdown) {
            w.expandAnim = DampLerp(w.expandAnim, w.expanded ? 1.0f : 0.0f, 16.0f, dt);
        }

        if (w.hasExplicitRect || win.layoutMode == "absolute") {
            w.computedRect = w.explicitRect;
            if (w.type == WidgetType::Dropdown && !w.options.empty()) {
                float optStep = win.compact ? 28.0f : 26.0f;
                float extra = (optStep * (float)w.options.size() + 5.0f) * w.expandAnim;
                w.computedRect.bottom = w.explicitRect.bottom + extra;
            }
            continue;
        }

        float baseH = w.preferredHeight;
        if (baseH <= 0.0f) {
            if (win.compact) {
                switch (w.type) {
                case WidgetType::Toggle:   baseH = 28.0f; break;
                case WidgetType::Slider:   baseH = 28.0f; break;
                case WidgetType::Hue:      baseH = 28.0f; break;
                case WidgetType::Dropdown: baseH = 28.0f; break;
                case WidgetType::Button:   baseH = 28.0f; break;
                case WidgetType::Input:    baseH = 30.0f; break;
                case WidgetType::Label:    baseH = std::max(18.0f, w.fontSize + 6.0f); break;
                case WidgetType::Progress: baseH = (w.leftText.empty() && w.rightText.empty()) ? 14.0f : 24.0f; break;
                case WidgetType::Image:    baseH = 80.0f; break;
                case WidgetType::Tabs:     baseH = 28.0f; break;
                case WidgetType::List:     baseH = 160.0f; break;
                case WidgetType::Lyrics:   baseH = 96.0f; break;
                case WidgetType::Section:  baseH = 20.0f; break;
                case WidgetType::Divider:  baseH = 6.0f; break;
                case WidgetType::Spacer:   baseH = 8.0f; break;
                }
            }
            else {
                switch (w.type) {
                case WidgetType::Toggle:   baseH = 34.0f; break;
                case WidgetType::Slider:   baseH = 40.0f; break;
                case WidgetType::Hue:      baseH = 40.0f; break;
                case WidgetType::Dropdown: baseH = 32.0f; break;
                case WidgetType::Button:   baseH = 32.0f; break;
                case WidgetType::Input:    baseH = 36.0f; break;
                case WidgetType::Label:    baseH = std::max(20.0f, w.fontSize + 8.0f); break;
                case WidgetType::Progress: baseH = (w.leftText.empty() && w.rightText.empty()) ? 14.0f : 26.0f; break;
                case WidgetType::Image:    baseH = 84.0f; break;
                case WidgetType::Tabs:     baseH = 30.0f; break;
                case WidgetType::List:     baseH = 180.0f; break;
                case WidgetType::Lyrics:   baseH = 100.0f; break;
                case WidgetType::Section:  baseH = 22.0f; break;
                case WidgetType::Divider:  baseH = 8.0f; break;
                case WidgetType::Spacer:   baseH = 10.0f; break;
                }
            }
        }
        float optStep = win.compact ? 28.0f : 26.0f;
        float extraH = (w.type == WidgetType::Dropdown && !w.options.empty())
            ? ((optStep * (float)w.options.size() + 5.0f) * w.expandAnim)
            : 0.0f;
        float totalH = (baseH + extraH) * w.visibilityAnim;

        w.computedRect = D2D1::RectF(left, curY, right, curY + totalH);
        if (w.visibilityAnim > 0.01f) {
            curY += totalH + win.itemGap * w.visibilityAnim;
        }
    }

    float bottomPad = win.compact ? 12.0f : win.padding;
    float rawH = curY - win.itemGap + bottomPad + win.cardInset;
    win.contentH = rawH;

    if (win.autoHeight && win.layoutMode == "stack") {
        float desiredH = std::clamp(rawH, win.minH, win.maxH);
        win.targetH = desiredH;
    }

    float subPixPad = 0.0f;
    if (win.anchorBottom) {

        win.currentH = win.targetH;
        int renderH = std::max(1, static_cast<int>(std::ceil(win.currentH)));
        subPixPad = static_cast<float>(renderH) - win.currentH;
        if (!win.isDraggingWin) {
            float desiredTop = std::round(win.anchoredBottomY) - static_cast<float>(renderH);
            win.curY.setImmediate(desiredTop);
        }
    }
    else {
        win.currentH = DampLerp(win.currentH, win.targetH, 18.0f, dt);
    }

    win.maxScrollY = (win.layoutMode == "stack") ? std::max(0.0f, rawH - win.currentH) : 0.0f;
    win.targetScrollY = std::clamp(win.targetScrollY, 0.0f, win.maxScrollY);
    {

        constexpr float omega = 22.0f;
        float x = win.scrollY - win.targetScrollY;
        float expTerm = std::exp(-omega * dt);
        float newX = (x + (win.scrollVel + omega * x) * dt) * expTerm;
        win.scrollVel = (win.scrollVel - omega * (win.scrollVel + omega * x) * dt) * expTerm;
        win.scrollY = std::clamp(win.targetScrollY + newX, 0.0f, win.maxScrollY);
        if (std::abs(win.scrollY - win.targetScrollY) < 0.05f && std::abs(win.scrollVel) < 0.5f) {
            win.scrollY = win.targetScrollY;
            win.scrollVel = 0.0f;
        }
    }

    float yShift = subPixPad - win.scrollY;
    if (std::abs(yShift) > 0.0001f) {
        for (auto& sp : win.widgets) {
            if (sp && !sp->hasExplicitRect) {
                sp->computedRect.top += yShift;
                sp->computedRect.bottom += yShift;
            }
        }
    }
}

void PiyoRenderer::drawBackgroundBlur(GuiWindow& win, const D2D1_RECT_F& cardRect, float radius) {
    if (!win.enableBlur || !win.pDCRT) return;

    int winX = static_cast<int>(std::round(win.curX.value));
    int winY = static_cast<int>(std::round(win.curY.value));
    int w = std::max(1, win.surfaceW);
    int h = std::max(1, win.surfaceH);
    const int pad = 24;
    int capW = w + pad * 2;
    int capH = h + pad * 2;

    ULONGLONG now = GetTickCount64();
    bool moved = (winX != win.lastBlurX || winY != win.lastBlurY);
    bool needRefresh = !win.pCachedBlurBmp || (moved && now - win.lastBlurTick >= 16) || (now - win.lastBlurTick >= 80);

    if (needRefresh) {
        win.lastBlurTick = now;
        win.lastBlurX = winX;
        win.lastBlurY = winY;

        if (win.blurCapW != capW || win.blurCapH != capH || !win.hdcBlurCap || !win.hBmpBlurCap) {
            win.cleanupBlur();
            HDC hdcScr = GetDC(nullptr);
            win.hdcBlurCap = CreateCompatibleDC(hdcScr);
            BITMAPINFO bmi{};
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = capW;
            bmi.bmiHeader.biHeight = -capH;
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;
            win.hBmpBlurCap = CreateDIBSection(win.hdcBlurCap, &bmi, DIB_RGB_COLORS, &win.pBlurBits, nullptr, 0);
            if (win.hBmpBlurCap) {
                win.hOldBlurCap = (HBITMAP)SelectObject(win.hdcBlurCap, win.hBmpBlurCap);
                win.blurCapW = capW;
                win.blurCapH = capH;
            }
            ReleaseDC(nullptr, hdcScr);
        }

        if (win.hdcBlurCap && win.pBlurBits) {
            HDC hdcScr = GetDC(nullptr);
            BitBlt(win.hdcBlurCap, 0, 0, capW, capH, hdcScr, winX - pad, winY - pad, SRCCOPY);
            ReleaseDC(nullptr, hdcScr);

            D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
            Microsoft::WRL::ComPtr<ID2D1Bitmap> pScreenBmp;
            if (SUCCEEDED(win.pDCRT->CreateBitmap(D2D1::SizeU((UINT32)capW, (UINT32)capH), win.pBlurBits, (UINT32)(capW * 4), &props, &pScreenBmp))) {
                if (!win.pCachedBlurRT || win.pCachedBlurRT->GetSize().width != (float)w || win.pCachedBlurRT->GetSize().height != (float)h) {
                    win.pCachedBlurRT.Reset();
                    win.pDCRT->CreateCompatibleRenderTarget(D2D1::SizeF((float)w, (float)h), &win.pCachedBlurRT);
                }
                if (win.pCachedBlurRT) {
                    Microsoft::WRL::ComPtr<ID2D1DeviceContext> pDC;
                    if (SUCCEEDED(win.pCachedBlurRT->QueryInterface(IID_PPV_ARGS(&pDC))) && pDC) {
                        Microsoft::WRL::ComPtr<ID2D1Effect> blur;
                        if (SUCCEEDED(pDC->CreateEffect(CLSID_D2D1GaussianBlur, &blur))) {
                            blur->SetInput(0, pScreenBmp.Get());
                            blur->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, 14.0f * win.blurStrength);
                            blur->SetValue(D2D1_GAUSSIANBLUR_PROP_BORDER_MODE, D2D1_BORDER_MODE_HARD);
                            pDC->BeginDraw();
                            pDC->Clear(D2D1::ColorF(0, 0, 0, 0));
                            D2D1_POINT_2F dst = D2D1::Point2F(0, 0);
                            D2D1_RECT_F src = D2D1::RectF((float)pad, (float)pad, (float)(pad + w), (float)(pad + h));
                            pDC->DrawImage(blur.Get(), &dst, &src, D2D1_INTERPOLATION_MODE_LINEAR);
                            pDC->EndDraw();
                            win.pCachedBlurRT->GetBitmap(&win.pCachedBlurBmp);
                        }
                    }
                }
            }
        }
    }

    if (win.pCachedBlurBmp) {
        (void)radius;
        win.pDCRT->DrawBitmap(win.pCachedBlurBmp.Get(), cardRect, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, cardRect);
    }
}

void PiyoRenderer::drawNeonTriangle(GuiWindow& win, float x, float y, float size, float angleRad, float alphaScale, const D2D1_MATRIX_3X2_F& baseMat) {
    if (!pUnitTriangleGeo_ || !win.pDCRT || size <= 0.3f || alphaScale <= 0.005f) return;

    float sizeRatio = std::clamp((size - 5.0f) / 19.0f, 0.0f, 1.0f);
    float weight = sizeRatio * sizeRatio;
    float fillAlpha = (0.025f + weight * 0.20f) * alphaScale;
    float lineAlpha = (0.055f + weight * 0.34f) * alphaScale;
    float glowBase = (0.012f + weight * 0.060f) * alphaScale;

    D2D1_MATRIX_3X2_F triMat =
        D2D1::Matrix3x2F::Scale(size, size) *
        D2D1::Matrix3x2F::Rotation(angleRad * (180.0f / kPi)) *
        D2D1::Matrix3x2F::Translation(x, y) *
        baseMat;
    win.pDCRT->SetTransform(triMat);

    for (int g = 4; g >= 1; --g) {
        float ratio = static_cast<float>(5 - g) / 4.0f;
        float strokeW = (1.5f + (float)g * (1.5f + sizeRatio * 2.0f)) / size;
        D2D1_COLOR_F c = win.currentAccent;
        c.a = glowBase * ratio;
        win.pDCRT->DrawGeometry(pUnitTriangleGeo_.Get(), getBrush(win, c), strokeW, pRoundStroke_.Get());
    }
    D2D1_COLOR_F fc = win.currentAccent; fc.a = fillAlpha;
    win.pDCRT->FillGeometry(pUnitTriangleGeo_.Get(), getBrush(win, fc));
    D2D1_COLOR_F lc = win.currentAccent; lc.a = lineAlpha;
    win.pDCRT->DrawGeometry(pUnitTriangleGeo_.Get(), getBrush(win, lc), 1.4f / size, pRoundStroke_.Get());
    win.pDCRT->SetTransform(baseMat);
}

bool PiyoRenderer::isMultiAccentActive(const GuiWindow& win) const {
    return (win.multiAccentBlend > 0.005f) && (win.multiAccentCurrent.size() > 1);
}

bool PiyoRenderer::createBlendedMultiAccentBrush(GuiWindow& win, D2D1_COLOR_F baseCol, float blend, float alpha, Microsoft::WRL::ComPtr<ID2D1Brush>& outBrush) {
    outBrush.Reset();
    if (!win.pDCRT || !isMultiAccentActive(win)) return false;
    int n = std::clamp(static_cast<int>(win.multiAccentCurrent.size()), 2, 6);
    float rad = win.multiAccentRotation * (kPi / 180.0f);
    float dx = std::cos(rad);
    float dy = std::sin(rad);
    float cycleLen = 110.0f * static_cast<float>(n);
    float offset = std::fmod(win.gradPhase, cycleLen);
    float cx = win.targetW * 0.5f;
    float cy = std::max(60.0f, win.currentH) * 0.5f;
    D2D1_POINT_2F gStart = D2D1::Point2F(cx + dx * (offset - cycleLen * 0.5f), cy + dy * (offset - cycleLen * 0.5f));
    D2D1_POINT_2F gEnd = D2D1::Point2F(cx + dx * (offset + cycleLen * 0.5f), cy + dy * (offset + cycleLen * 0.5f));

    D2D1_GRADIENT_STOP stops[7]{};
    float a = std::clamp(alpha, 0.0f, 1.0f);
    float mb = std::clamp(win.multiAccentBlend, 0.0f, 1.0f);
    float t = std::clamp(blend, 0.0f, 1.0f);
    for (int i = 0; i < n; ++i) {
        const auto& c = win.multiAccentCurrent[(size_t)i];
        float mr = win.currentAccent.r + (c.r - win.currentAccent.r) * mb;
        float mg = win.currentAccent.g + (c.g - win.currentAccent.g) * mb;
        float mbc = win.currentAccent.b + (c.b - win.currentAccent.b) * mb;
        stops[i].position = static_cast<float>(i) / static_cast<float>(n);
        stops[i].color = D2D1::ColorF(
            baseCol.r + (mr - baseCol.r) * t,
            baseCol.g + (mg - baseCol.g) * t,
            baseCol.b + (mbc - baseCol.b) * t,
            a);
    }
    stops[n].position = 1.0f;
    stops[n].color = stops[0].color;

    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pStops;
    if (FAILED(win.pDCRT->CreateGradientStopCollection(stops, static_cast<UINT32>(n + 1), D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_WRAP, &pStops)) || !pStops) {
        return false;
    }
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> pLin;
    if (FAILED(win.pDCRT->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(gStart, gEnd), pStops.Get(), &pLin)) || !pLin) {
        return false;
    }
    outBrush = pLin;
    return true;
}

bool PiyoRenderer::createMultiAccentBrush(GuiWindow& win, float alpha, Microsoft::WRL::ComPtr<ID2D1Brush>& outBrush) {
    return createBlendedMultiAccentBrush(win, win.currentAccent, 1.0f, alpha, outBrush);
}

void PiyoRenderer::drawBoxGlow(GuiWindow& win, const D2D1_RECT_F& rect, float radius, float intensity, D2D1_COLOR_F col) {
    if (!win.pDCRT || intensity <= 0.01f || win.glowQuality == 0) return;
    bool useMulti = isMultiAccentActive(win) &&
        std::abs(col.r - win.currentAccent.r) < 0.02f &&
        std::abs(col.g - win.currentAccent.g) < 0.02f &&
        std::abs(col.b - win.currentAccent.b) < 0.02f;
    Microsoft::WRL::ComPtr<ID2D1Brush> multiBrush;
    if (useMulti) createMultiAccentBrush(win, 1.0f, multiBrush);

    bool isDeep = (win.glowQuality >= 2);
    int steps = isDeep ? 10 : 8;
    float stepOff = isDeep ? 1.55f : 1.25f;
    for (int i = steps; i >= 1; --i) {
        float off = static_cast<float>(i) * stepOff;
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(
            D2D1::RectF(rect.left - off, rect.top - off, rect.right + off, rect.bottom + off),
            radius + off, radius + off);
        float t = static_cast<float>(i) / static_cast<float>(steps);
        float a = isDeep
            ? (std::exp(-t * 2.55f) * 0.058f * intensity)
            : (((9.0f - static_cast<float>(i)) / 8.0f) * ((9.0f - static_cast<float>(i)) / 8.0f) * 0.038f * intensity);
        if (multiBrush) {
            multiBrush->SetOpacity(std::clamp(a, 0.0f, 1.0f));
            win.pDCRT->FillRoundedRectangle(&rr, multiBrush.Get());
        }
        else {
            D2D1_COLOR_F gc = col;
            gc.a = a;
            win.pDCRT->FillRoundedRectangle(&rr, getBrush(win, gc));
        }
    }
    if (multiBrush) multiBrush->SetOpacity(1.0f);
}

ID2D1Bitmap* PiyoRenderer::getOrCreateDeepGlowBitmap(GuiWindow& win, IDWriteTextFormat* font, const std::wstring& text, float w, float h, BYTE r, BYTE g, BYTE b) {
    if (!win.pDCRT || !font || text.empty() || w <= 1.0f || h <= 1.0f || win.glowQuality == 0) return nullptr;

    for (const auto& item : win.glowCache) {
        if (item->text == text && item->font == font &&
            item->glowQuality == win.glowQuality &&
            std::abs(item->glowSat - win.glowSaturation) < 0.01f &&
            std::abs(item->glowSize - win.glowSize) < 0.01f &&
            std::abs(item->w - w) < 1.5f && std::abs(item->h - h) < 1.5f &&
            std::abs((int)item->r - (int)r) <= 4 &&
            std::abs((int)item->g - (int)g) <= 4 &&
            std::abs((int)item->b - (int)b) <= 4) {
            return item->pBmp.Get();
        }
    }

    if (win.glowCache.size() > 80) {
        win.glowCache.erase(win.glowCache.begin(), win.glowCache.begin() + 20);
    }

    auto entry = std::make_shared<GlowCacheEntry>();
    entry->text = text; entry->font = font; entry->w = w; entry->h = h;
    entry->r = r; entry->g = g; entry->b = b;
    entry->glowQuality = win.glowQuality;
    entry->glowSat = win.glowSaturation;
    entry->glowSize = win.glowSize;

    float bmpW = w + GLOW_PAD * 2.0f;
    float bmpH = h + GLOW_PAD * 2.0f;

    if (win.glowQuality == 2 || win.glowQuality == 3) {
        int ibW = std::max(4, static_cast<int>(std::ceil(bmpW)));
        int ibH = std::max(4, static_cast<int>(std::ceil(bmpH)));

        HDC hdcScr = GetDC(nullptr);
        HDC hdcTmp = CreateCompatibleDC(hdcScr);
        ReleaseDC(nullptr, hdcScr);
        if (!hdcTmp) return nullptr;

        BITMAPINFO bmi{};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = ibW;
        bmi.bmiHeader.biHeight = -ibH;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        void* pSrcBits = nullptr;
        HBITMAP hBmp = CreateDIBSection(hdcTmp, &bmi, DIB_RGB_COLORS, &pSrcBits, nullptr, 0);
        if (!hBmp || !pSrcBits) {
            if (hBmp) DeleteObject(hBmp);
            DeleteDC(hdcTmp);
            return nullptr;
        }
        HBITMAP hOld = static_cast<HBITMAP>(SelectObject(hdcTmp, hBmp));
        memset(pSrcBits, 0, static_cast<size_t>(ibW) * static_cast<size_t>(ibH) * 4);

        D2D1_RENDER_TARGET_PROPERTIES rtProps = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
        Microsoft::WRL::ComPtr<ID2D1DCRenderTarget> pTmpRT;
        if (pD2DFactory_ && SUCCEEDED(pD2DFactory_->CreateDCRenderTarget(&rtProps, &pTmpRT)) && pTmpRT) {
            RECT rc = { 0, 0, ibW, ibH };
            if (SUCCEEDED(pTmpRT->BindDC(hdcTmp, &rc))) {
                pTmpRT->BeginDraw();
                pTmpRT->Clear(D2D1::ColorF(0, 0, 0, 0));
                if (pSmoothTextParams_) pTmpRT->SetTextRenderingParams(pSmoothTextParams_.Get());
                pTmpRT->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
                Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> txtBrush;
                pTmpRT->CreateSolidColorBrush(D2D1::ColorF(r / 255.0f, g / 255.0f, b / 255.0f, 1.0f), &txtBrush);
                D2D1_RECT_F tr = D2D1::RectF(GLOW_PAD, GLOW_PAD, GLOW_PAD + w, GLOW_PAD + h);
                if (txtBrush) {
                    pTmpRT->DrawText(text.c_str(), (UINT32)text.length(), font, &tr, txtBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
                }
                pTmpRT->EndDraw();
            }
        }
        GdiFlush();

        DeepGlowEngine::GlowParams gp{};
        const bool isOfx = (win.glowQuality == 3);
        const float s = std::clamp(win.glowSize, 0.0f, 1.0f);
        const float sizeMult = (s <= 0.5f)
            ? (0.05f + (s / 0.5f) * 0.95f)
            : (1.0f + ((s - 0.5f) / 0.5f) * 1.0f);
        gp.radius = (isOfx ? 46.0f : 28.0f) * sizeMult;
        gp.exposure = 1.60f;
        gp.threshold = 0.0f;
        gp.thresholdSmooth = 0.12f;
        gp.falloff = 0.80f;
        gp.highlightRollOff = 0.45f;
        gp.coreColorPreserve = 0.52f;
        gp.useAlphaForText = true;
        gp.glowOnly = true;
        gp.fastHalfRes = true;
        gp.unmultAlpha = true;

        bool isWhiteMask = (r == 255 && g == 255 && b == 255);
        if (isWhiteMask) {
            gp.preSaturation = 1.0f;
            gp.postSaturation = 1.0f;
            gp.glowSaturation = 1.0f;
            gp.tintStrength = 0.0f;
            gp.haloTintStrength = 0.0f;
        }
        else {
            float cr = r / 255.0f;
            float cg = g / 255.0f;
            float cb = b / 255.0f;
            gp.preSaturation = 1.35f + win.glowSaturation * 1.15f;
            gp.postSaturation = 1.45f + win.glowSaturation * 1.15f;
            gp.glowSaturation = 1.0f;
            gp.tintR = cr; gp.tintG = cg; gp.tintB = cb;
            gp.tintStrength = 0.78f;
            gp.haloTintR = cr; gp.haloTintG = cg; gp.haloTintB = cb;
            gp.haloTintStrength = 0.92f;
            gp.highlightRollOff = 0.10f;
            gp.coreColorPreserve = 0.92f;
        }

        std::vector<uint8_t> outBgra(static_cast<size_t>(ibW) * static_cast<size_t>(ibH) * 4, 0);
        bool ok = (win.glowQuality == 3)
            ? DeepGlowEngine::RenderOfxBGRA(static_cast<const uint8_t*>(pSrcBits), outBgra.data(), ibW, ibH, gp)
            : DeepGlowEngine::RenderSimulationBGRA(static_cast<const uint8_t*>(pSrcBits), outBgra.data(), ibW, ibH, gp);

        SelectObject(hdcTmp, hOld);
        DeleteObject(hBmp);
        DeleteDC(hdcTmp);

        if (ok) {
            D2D1_BITMAP_PROPERTIES bp = D2D1::BitmapProperties(
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
            win.pDCRT->CreateBitmap(D2D1::SizeU(static_cast<UINT32>(ibW), static_cast<UINT32>(ibH)),
                outBgra.data(), static_cast<UINT32>(ibW * 4), &bp, &entry->pBmp);
        }

        if (!entry->pBmp) return nullptr;
        auto* ptr = entry->pBmp.Get();
        win.glowCache.push_back(std::move(entry));
        return ptr;
    }

    Microsoft::WRL::ComPtr<ID2D1BitmapRenderTarget> pTextRT;
    if (FAILED(win.pDCRT->CreateCompatibleRenderTarget(D2D1::SizeF(bmpW, bmpH), &pTextRT))) return nullptr;
    pTextRT->BeginDraw();
    pTextRT->Clear(D2D1::ColorF(0, 0, 0, 0));
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> txtBrush;
    pTextRT->CreateSolidColorBrush(D2D1::ColorF(r / 255.0f, g / 255.0f, b / 255.0f, 1.0f), &txtBrush);
    D2D1_RECT_F tr = D2D1::RectF(GLOW_PAD, GLOW_PAD, GLOW_PAD + w, GLOW_PAD + h);
    pTextRT->DrawText(text.c_str(), (UINT32)text.length(), font, &tr, txtBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
    pTextRT->EndDraw();

    Microsoft::WRL::ComPtr<ID2D1Bitmap> pRawBmp;
    pTextRT->GetBitmap(&pRawBmp);
    if (!pRawBmp) return nullptr;

    if (FAILED(win.pDCRT->CreateCompatibleRenderTarget(D2D1::SizeF(bmpW, bmpH), &entry->pRT))) return nullptr;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext> pDC;
    if (SUCCEEDED(entry->pRT->QueryInterface(IID_PPV_ARGS(&pDC))) && pDC) {
        Microsoft::WRL::ComPtr<ID2D1Effect> blur1, blur2, blur3, comp1, comp2;
        if (SUCCEEDED(pDC->CreateEffect(CLSID_D2D1GaussianBlur, &blur1)) &&
            SUCCEEDED(pDC->CreateEffect(CLSID_D2D1GaussianBlur, &blur2)) &&
            SUCCEEDED(pDC->CreateEffect(CLSID_D2D1GaussianBlur, &blur3)) &&
            SUCCEEDED(pDC->CreateEffect(CLSID_D2D1Composite, &comp1)) &&
            SUCCEEDED(pDC->CreateEffect(CLSID_D2D1Composite, &comp2))) {
            blur1->SetInput(0, pRawBmp.Get());
            blur1->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, 3.5f);
            blur1->SetValue(D2D1_GAUSSIANBLUR_PROP_BORDER_MODE, D2D1_BORDER_MODE_SOFT);

            blur2->SetInput(0, pRawBmp.Get());
            blur2->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, 10.0f);
            blur2->SetValue(D2D1_GAUSSIANBLUR_PROP_BORDER_MODE, D2D1_BORDER_MODE_SOFT);

            blur3->SetInput(0, pRawBmp.Get());
            blur3->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, 20.0f);
            blur3->SetValue(D2D1_GAUSSIANBLUR_PROP_BORDER_MODE, D2D1_BORDER_MODE_SOFT);

            comp1->SetValue(D2D1_COMPOSITE_PROP_MODE, D2D1_COMPOSITE_MODE_PLUS);
            comp2->SetValue(D2D1_COMPOSITE_PROP_MODE, D2D1_COMPOSITE_MODE_PLUS);
            comp1->SetInputEffect(0, blur1.Get());
            comp1->SetInputEffect(1, blur2.Get());
            comp2->SetInputEffect(0, comp1.Get());
            comp2->SetInputEffect(1, blur3.Get());

            pDC->BeginDraw();
            pDC->Clear(D2D1::ColorF(0, 0, 0, 0));
            pDC->DrawImage(comp2.Get());
            pDC->EndDraw();
            entry->pRT->GetBitmap(&entry->pBmp);
        }
    }

    if (!entry->pBmp) return nullptr;
    auto* ptr = entry->pBmp.Get();
    win.glowCache.push_back(std::move(entry));
    return ptr;
}

void PiyoRenderer::drawGlowText(GuiWindow& win, const std::wstring& text, IDWriteTextFormat* font, const D2D1_RECT_F& rect, D2D1_COLOR_F textCol, D2D1_COLOR_F accentCol, float glowStrength, float alphaMult, bool useAccentText, bool drawGlow, bool drawText) {
    if (!win.pDCRT || !font || text.empty() || alphaMult <= 0.01f) return;

    float availW = std::max(1.0f, rect.right - rect.left);
    float availH = std::max(1.0f, rect.bottom - rect.top);
    float measuredW = availW;
    bool overflowsRight = false;

    if (pDWriteFactory_ && font->GetTextAlignment() == DWRITE_TEXT_ALIGNMENT_LEADING) {
        Microsoft::WRL::ComPtr<IDWriteTextLayout> tl;
        if (SUCCEEDED(pDWriteFactory_->CreateTextLayout(text.c_str(), (UINT32)text.length(), font, 4096.0f, availH, &tl)) && tl) {
            DWRITE_TEXT_METRICS tm{};
            if (SUCCEEDED(tl->GetMetrics(&tm))) {
                measuredW = tm.widthIncludingTrailingWhitespace;
                overflowsRight = (tm.width > availW - 0.5f);
            }
        }
    }

    bool pushedFadeLayer = false;
    Microsoft::WRL::ComPtr<ID2D1Layer> pFadeLayer;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> pFadeBrush;
    if (overflowsRight) {
        float fadeW = std::clamp(availW * 0.24f, 16.0f, 30.0f);
        D2D1_GRADIENT_STOP fStops[2] = {
            { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f) },
            { 1.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pFStops;
        if (SUCCEEDED(win.pDCRT->CreateGradientStopCollection(fStops, 2, D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, &pFStops)) && pFStops &&
            SUCCEEDED(win.pDCRT->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(rect.right - fadeW, 0.0f), D2D1::Point2F(rect.right, 0.0f)),
                pFStops.Get(), &pFadeBrush)) && pFadeBrush &&
            SUCCEEDED(win.pDCRT->CreateLayer(nullptr, &pFadeLayer)) && pFadeLayer) {
            D2D1_LAYER_PARAMETERS lp = D2D1::LayerParameters(
                D2D1::RectF(rect.left - GLOW_PAD, rect.top - GLOW_PAD, rect.right + 1.0f, rect.bottom + GLOW_PAD),
                nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::IdentityMatrix(), 1.0f, pFadeBrush.Get());
            win.pDCRT->PushLayer(&lp, pFadeLayer.Get());
            pushedFadeLayer = true;
        }
    }

    bool useMulti = isMultiAccentActive(win) &&
        std::abs(accentCol.r - win.currentAccent.r) < 0.02f &&
        std::abs(accentCol.g - win.currentAccent.g) < 0.02f &&
        std::abs(accentCol.b - win.currentAccent.b) < 0.02f;

    if (drawGlow && glowStrength > 0.01f && win.glowQuality != 0) {
        float glowW = overflowsRight ? std::max(availW, std::min(measuredW + 2.0f, availW + 240.0f)) : availW;
        float glowOp = std::clamp(alphaMult * glowStrength * (win.glowQuality >= 2 ? 0.92f : 0.85f), 0.0f, 1.0f);
        float s = std::clamp(win.glowSize, 0.0f, 1.0f);
        float sizeMult = (win.glowQuality >= 2)
            ? ((s <= 0.5f) ? (0.05f + (s / 0.5f) * 0.95f) : (1.0f + ((s - 0.5f) / 0.5f) * 1.0f))
            : 1.0f;
        float pad = GLOW_PAD * sizeMult;
        D2D1_RECT_F dst = D2D1::RectF(rect.left - GLOW_PAD, rect.top - GLOW_PAD, rect.left + glowW + GLOW_PAD, rect.bottom + GLOW_PAD);
        if (useMulti) {
            ID2D1Bitmap* pMask = getOrCreateDeepGlowBitmap(win, font, text, glowW, availH, 255, 255, 255);
            Microsoft::WRL::ComPtr<ID2D1Brush> mBrush;
            if (pMask && createMultiAccentBrush(win, glowOp, mBrush)) {
                win.pDCRT->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
                win.pDCRT->FillOpacityMask(pMask, mBrush.Get(), D2D1_OPACITY_MASK_CONTENT_GRAPHICS, &dst);
                win.pDCRT->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            }
        }
        else {
            BYTE gr = (BYTE)std::clamp(accentCol.r * 255.0f, 0.0f, 255.0f);
            BYTE gg = (BYTE)std::clamp(accentCol.g * 255.0f, 0.0f, 255.0f);
            BYTE gb = (BYTE)std::clamp(accentCol.b * 255.0f, 0.0f, 255.0f);
            ID2D1Bitmap* pGlow = getOrCreateDeepGlowBitmap(win, font, text, glowW, availH, gr, gg, gb);
            if (pGlow) {
                win.pDCRT->DrawBitmap(pGlow, dst, glowOp, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            }
        }
    }

    if (!drawText) {
        if (pushedFadeLayer) win.pDCRT->PopLayer();
        return;
    }

    D2D1_RECT_F textDrawRect = overflowsRight
        ? D2D1::RectF(rect.left, rect.top, rect.left + measuredW + 8.0f, rect.bottom)
        : rect;
    float colorLerp = useAccentText ? std::clamp(glowStrength, 0.0f, 1.0f) : 0.0f;
    if (useMulti && useAccentText && colorLerp > 0.005f) {
        Microsoft::WRL::ComPtr<ID2D1Brush> textMultiBrush;
        if (createBlendedMultiAccentBrush(win, textCol, colorLerp, textCol.a * alphaMult, textMultiBrush)) {
            win.pDCRT->DrawText(text.c_str(), (UINT32)text.length(), font, &textDrawRect, textMultiBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
            if (pushedFadeLayer) win.pDCRT->PopLayer();
            return;
        }
    }

    D2D1_COLOR_F finalCol = D2D1::ColorF(
        textCol.r + (accentCol.r - textCol.r) * colorLerp,
        textCol.g + (accentCol.g - textCol.g) * colorLerp,
        textCol.b + (accentCol.b - textCol.b) * colorLerp,
        textCol.a * alphaMult);
    win.pDCRT->DrawText(text.c_str(), (UINT32)text.length(), font, &textDrawRect, getBrush(win, finalCol), D2D1_DRAW_TEXT_OPTIONS_NO_SNAP, DWRITE_MEASURING_MODE_NATURAL);
    if (pushedFadeLayer) win.pDCRT->PopLayer();
}

void PiyoRenderer::drawRollingNumber(GuiWindow& win, const RollingNumber& rn, int value, const std::wstring& unit, const D2D1_RECT_F& rect, D2D1_COLOR_F textCol, D2D1_COLOR_F accentCol, float hover, float alphaMult, float fontSize) {
    auto* digitFont = getFont(fontSize, true, 1);
    auto* unitFont = getFont(fontSize, true, 2);
    if (!digitFont) return;

    float scale = fontSize / 13.0f;
    float unitW = 0.0f;
    if (!unit.empty()) {
        if (unit == L" CPS") unitW = 35.0f * scale;
        else if (unit == L"%") unitW = 12.5f * scale;
        else if (unit == L"\u00B0") unitW = 7.5f * scale;
        else unitW = (static_cast<float>(unit.size()) * 8.5f + 4.0f) * scale;
    }
    if (!unit.empty() && unitFont) {
        D2D1_RECT_F uRect = D2D1::RectF(rect.right - unitW, rect.top, rect.right, rect.bottom);
        drawGlowText(win, unit, unitFont, uRect, textCol, accentCol, hover, alphaMult, true);
    }

    int absVal = std::max(0, value);
    int numDigits = 1;
    if (absVal >= 10000) numDigits = 5;
    else if (absVal >= 1000) numDigits = 4;
    else if (absVal >= 100) numDigits = 3;
    else if (absVal >= 10) numDigits = 2;

    float cellW = 8.4f * scale;
    float cellH = rect.bottom - rect.top;
    float unitLeft = rect.right - unitW;

    if (hover > 0.01f && win.glowQuality != 0) {
        for (int k = 0; k < numDigits; ++k) {
            int slot = numDigits - 1 - k;
            float dx = unitLeft - (numDigits - k) * cellW;
            float val = rn.digits[slot].value;
            int num1 = static_cast<int>(std::floor(val)) % 10;
            if (num1 < 0) num1 += 10;
            int num2 = (num1 + 1) % 10;
            float off = val - std::floor(val);

            float a1 = (1.0f - off) * (1.0f - off) * alphaMult;
            float a2 = off * off * alphaMult;

            if (a1 > 0.01f) {
                D2D1_RECT_F r1 = D2D1::RectF(dx - 2.0f, rect.top - off * cellH, dx + cellW + 2.0f, rect.bottom - off * cellH);
                drawGlowText(win, std::to_wstring(num1), digitFont, r1, textCol, accentCol, hover, a1, true, true, false);
            }
            if (a2 > 0.01f) {
                D2D1_RECT_F r2 = D2D1::RectF(dx - 2.0f, rect.top + cellH - off * cellH, dx + cellW + 2.0f, rect.bottom + cellH - off * cellH);
                drawGlowText(win, std::to_wstring(num2), digitFont, r2, textCol, accentCol, hover, a2, true, true, false);
            }
        }
    }

    bool needClip = rn.isAnimating();
    if (needClip) {
        float clipPadY = (fontSize < 12.5f) ? 2.5f : 6.0f;
        D2D1_RECT_F clip = D2D1::RectF(unitLeft - numDigits * cellW - 8.0f, rect.top - clipPadY, unitLeft + 8.0f, rect.bottom + clipPadY);
        win.pDCRT->PushAxisAlignedClip(&clip, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    }

    for (int k = 0; k < numDigits; ++k) {
        int slot = numDigits - 1 - k;
        float dx = unitLeft - (numDigits - k) * cellW;
        float val = rn.digits[slot].value;
        int num1 = static_cast<int>(std::floor(val)) % 10;
        if (num1 < 0) num1 += 10;
        int num2 = (num1 + 1) % 10;
        float off = val - std::floor(val);

        float a1 = (1.0f - off) * (1.0f - off) * alphaMult;
        float a2 = off * off * alphaMult;

        if (a1 > 0.01f) {
            D2D1_RECT_F r1 = D2D1::RectF(dx - 2.0f, rect.top - off * cellH, dx + cellW + 2.0f, rect.bottom - off * cellH);
            drawGlowText(win, std::to_wstring(num1), digitFont, r1, textCol, accentCol, hover, a1, true, false, true);
        }
        if (a2 > 0.01f) {
            D2D1_RECT_F r2 = D2D1::RectF(dx - 2.0f, rect.top + cellH - off * cellH, dx + cellW + 2.0f, rect.bottom + cellH - off * cellH);
            drawGlowText(win, std::to_wstring(num2), digitFont, r2, textCol, accentCol, hover, a2, true, false, true);
        }
    }
    if (needClip) {
        win.pDCRT->PopAxisAlignedClip();
    }
}

void PiyoRenderer::drawWidget(GuiWindow& win, GuiWidget& w, const D2D1_MATRIX_3X2_F& baseMat, D2D1_COLOR_F textCol, D2D1_COLOR_F accentCol, D2D1_COLOR_F bgCol, float dt) {
    (void)bgCol;
    if (w.visibilityAnim <= 0.01f) return;

    const D2D1_RECT_F& r = w.computedRect;
    float alphaMult = w.visibilityAnim * (w.enabled ? 1.0f : 0.38f);
    float hov = w.enabled ? w.hoverAnim : 0.0f;
    float cx = (r.left + r.right) * 0.5f;
    float cy = (r.top + r.bottom) * 0.5f;

    auto applyScale = [&]() {
        float sc = w.enabled ? w.scaleSpring.value : 1.0f;
        win.pDCRT->SetTransform(D2D1::Matrix3x2F::Scale(sc, sc, D2D1::Point2F(cx, cy)) * baseMat);
    };

    bool multiAcc = isMultiAccentActive(win);
    auto fillAccent = [&](const D2D1_ROUNDED_RECT& rr, float a) {
        if (multiAcc) {
            Microsoft::WRL::ComPtr<ID2D1Brush> mb;
            if (createMultiAccentBrush(win, a, mb)) { win.pDCRT->FillRoundedRectangle(&rr, mb.Get()); return; }
        }
        win.pDCRT->FillRoundedRectangle(&rr, getBrush(win, D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, a)));
    };
    auto drawAccentBorder = [&](const D2D1_ROUNDED_RECT& rr, float baseA, float hovBlend, float strokeW = 1.0f) {
        if (multiAcc && hovBlend > 0.005f) {
            Microsoft::WRL::ComPtr<ID2D1Brush> mb;
            if (createBlendedMultiAccentBrush(win, textCol, hovBlend, (baseA + hovBlend * 0.70f) * alphaMult, mb)) {
                win.pDCRT->DrawRoundedRectangle(&rr, mb.Get(), strokeW);
                return;
            }
        }
        D2D1_COLOR_F bCol = LerpColor(
            D2D1::ColorF(textCol.r, textCol.g, textCol.b, baseA * alphaMult),
            accentCol, hovBlend, (baseA + hovBlend * 0.70f) * alphaMult);
        win.pDCRT->DrawRoundedRectangle(&rr, getBrush(win, bCol), strokeW);
    };

    switch (w.type) {
    case WidgetType::Toggle: {
        applyScale();
        float rad = win.compact ? 6.0f : 7.0f;
        drawBoxGlow(win, r, rad, hov * alphaMult, accentCol);
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, rad, rad);
        float tv = std::clamp(w.toggleSpring.value, 0.0f, 1.0f);

        win.pDCRT->FillRoundedRectangle(&rr, getBrush(win, D2D1::ColorF(textCol.r, textCol.g, textCol.b, (0.05f + tv * 0.04f) * alphaMult)));
        if (hov > 0.01f) {
            fillAccent(rr, 0.14f * hov * alphaMult);
        }
        drawAccentBorder(rr, 0.14f + tv * 0.12f, hov, 1.0f);

        float padL = win.compact ? 10.0f : 14.0f;
        float padR = win.compact ? 30.0f : 45.0f;
        float fSize = win.compact ? 11.5f : 13.0f;
        D2D1_RECT_F tr = D2D1::RectF(r.left + padL, r.top, r.right - padR, r.bottom);
        drawGlowText(win, w.label, getFont(fSize, true, 0), tr, textCol, accentCol, hov, alphaMult);

        D2D1_POINT_2F dotC = D2D1::Point2F(r.right - (win.compact ? 15.0f : 20.0f), cy);
        if (win.compact) {
            float dotR = 4.5f;
            if (tv > 0.01f && hov > 0.01f && win.glowQuality != 0) {
                if (multiAcc) {
                    Microsoft::WRL::ComPtr<ID2D1Brush> mb;
                    if (createMultiAccentBrush(win, 0.28f * tv * hov * alphaMult, mb)) {
                        win.pDCRT->FillEllipse(D2D1::Ellipse(dotC, dotR + 3.0f, dotR + 3.0f), mb.Get());
                    }
                }
                else {
                    win.pDCRT->FillEllipse(D2D1::Ellipse(dotC, dotR + 3.0f, dotR + 3.0f),
                        getBrush(win, D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.28f * tv * hov * alphaMult)));
                }
            }
            D2D1_COLOR_F offDot = D2D1::ColorF(textCol.r * 0.5f + 0.2f, textCol.g * 0.5f + 0.2f, textCol.b * 0.5f + 0.2f, 0.5f * alphaMult);
            if (multiAcc && tv > 0.01f) {
                Microsoft::WRL::ComPtr<ID2D1Brush> mb;
                if (createBlendedMultiAccentBrush(win, offDot, tv, (0.5f + 0.5f * tv) * alphaMult, mb)) {
                    win.pDCRT->FillEllipse(D2D1::Ellipse(dotC, dotR, dotR), mb.Get());
                }
            }
            else {
                D2D1_COLOR_F activeDot = D2D1::ColorF(0.4f + (accentCol.r - 0.4f) * tv, 0.4f + (accentCol.g - 0.4f) * tv, 0.4f + (accentCol.b - 0.4f) * tv, alphaMult);
                win.pDCRT->FillEllipse(D2D1::Ellipse(dotC, dotR, dotR), getBrush(win, tv > 0.01f ? activeDot : offDot));
            }
        }
        else {
            float dotScale = 0.75f + 0.25f * w.toggleSpring.value;
            if (w.toggleSpring.value > 0.001f && hov > 0.01f && win.glowQuality != 0) {
                if (multiAcc) {
                    Microsoft::WRL::ComPtr<ID2D1Brush> mb;
                    if (createMultiAccentBrush(win, 0.36f * tv * hov * alphaMult, mb)) {
                        win.pDCRT->FillEllipse(D2D1::Ellipse(dotC, 8.8f * dotScale, 8.8f * dotScale), mb.Get());
                    }
                }
                else {
                    win.pDCRT->FillEllipse(D2D1::Ellipse(dotC, 8.8f * dotScale, 8.8f * dotScale),
                        getBrush(win, D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.36f * tv * hov * alphaMult)));
                }
            }
            if (multiAcc && tv > 0.01f) {
                win.pDCRT->FillEllipse(D2D1::Ellipse(dotC, 5.0f * dotScale, 5.0f * dotScale), getBrush(win, D2D1::ColorF(0.5f, 0.5f, 0.5f, 0.5f * alphaMult)));
                Microsoft::WRL::ComPtr<ID2D1Brush> mb;
                if (createMultiAccentBrush(win, tv * alphaMult, mb)) {
                    win.pDCRT->FillEllipse(D2D1::Ellipse(dotC, 5.0f * dotScale, 5.0f * dotScale), mb.Get());
                }
            }
            else {
                win.pDCRT->FillEllipse(D2D1::Ellipse(dotC, 5.0f * dotScale, 5.0f * dotScale),
                    getBrush(win, D2D1::ColorF(
                        0.5f + (accentCol.r - 0.5f) * tv,
                        0.5f + (accentCol.g - 0.5f) * tv,
                        0.5f + (accentCol.b - 0.5f) * tv,
                        (0.5f + 0.5f * tv) * alphaMult)));
            }
        }

        win.pDCRT->SetTransform(baseMat);
        break;
    }

    case WidgetType::Slider: {

        applyScale();
        float span = std::max(0.0001f, w.maxVal - w.minVal);
        float norm = std::clamp((w.valueSpring.value - w.minVal) / span, 0.0f, 1.0f);

        if (win.compact) {
            D2D1_RECT_F labelR = D2D1::RectF(r.left + 2.0f, r.top, r.right - 52.0f, r.top + 14.0f);
            drawGlowText(win, w.label, getFont(11.5f, true, 0), labelR, textCol, accentCol, hov, alphaMult, true);

            D2D1_RECT_F valR = D2D1::RectF(r.right - 64.0f, r.top, r.right - 2.0f, r.top + 14.0f);
            if (w.rollingNumbers && w.step >= 1.0f && w.minVal >= 0.0f) {
                drawRollingNumber(win, w.rollNum, static_cast<int>(std::round(w.floatValue)), w.unit, valR, textCol, accentCol, hov, alphaMult, 11.5f);
            }
            else {
                wchar_t valBuf[64];
                if (w.step >= 1.0f) swprintf_s(valBuf, L"%d%s", (int)std::round(w.floatValue), w.unit.c_str());
                else swprintf_s(valBuf, L"%.2f%s", w.floatValue, w.unit.c_str());
                drawGlowText(win, valBuf, getFont(11.5f, true, 2), valR, textCol, accentCol, hov, alphaMult, true);
            }

            float barX = r.left + 2.0f;
            float barY = r.top + 18.0f;
            float barW = std::max(8.0f, (r.right - r.left) - 4.0f);
            float barH = 5.0f;
            D2D1_ROUNDED_RECT rail = D2D1::RoundedRect(D2D1::RectF(barX, barY, barX + barW, barY + barH), 2.5f, 2.5f);
            win.pDCRT->FillRoundedRectangle(&rail, getBrush(win, D2D1::ColorF(textCol.r, textCol.g, textCol.b, 0.18f * alphaMult)));

            float actW = barW * norm;
            if (actW > 0.5f) {
                if (win.glowQuality != 0 && hov > 0.01f) {
                    for (int i = 4; i >= 1; --i) {
                        float off = (float)i * 1.5f;
                        D2D1_ROUNDED_RECT gr = D2D1::RoundedRect(D2D1::RectF(barX - off, barY - off, barX + actW + off, barY + barH + off), 2.5f + off, 2.5f + off);
                        fillAccent(gr, ((0.26f * hov) / (float)i) * alphaMult);
                    }
                }
                D2D1_ROUNDED_RECT act = D2D1::RoundedRect(D2D1::RectF(barX, barY, barX + actW, barY + barH), 2.5f, 2.5f);
                fillAccent(act, alphaMult);
            }
        }
        else {
            D2D1_RECT_F labelR = D2D1::RectF(r.left + 2.0f, r.top, r.right - 90.0f, r.top + 20.0f);
            drawGlowText(win, w.label, getFont(13.0f, true, 0), labelR, textCol, accentCol, hov, alphaMult, true);

            D2D1_RECT_F valR = D2D1::RectF(r.right - 96.0f, r.top, r.right - 4.0f, r.top + 20.0f);
            if (w.rollingNumbers && w.step >= 1.0f && w.minVal >= 0.0f) {
                drawRollingNumber(win, w.rollNum, static_cast<int>(std::round(w.floatValue)), w.unit, valR, textCol, accentCol, hov, alphaMult);
            }
            else {
                wchar_t buf[64];
                if (w.step >= 1.0f) swprintf_s(buf, L"%d%s", (int)std::round(w.floatValue), w.unit.c_str());
                else swprintf_s(buf, L"%.2f%s", w.floatValue, w.unit.c_str());
                drawGlowText(win, buf, getFont(13.0f, true, 2), valR, textCol, accentCol, hov, alphaMult, true);
            }

            float barX = r.left + 4.0f;
            float barY = r.top + 27.0f;
            float barW = std::max(10.0f, (r.right - r.left) - 8.0f);
            float barH = 6.0f;
            D2D1_ROUNDED_RECT rail = D2D1::RoundedRect(D2D1::RectF(barX, barY, barX + barW, barY + barH), 3.0f, 3.0f);
            win.pDCRT->FillRoundedRectangle(&rail, getBrush(win, D2D1::ColorF(textCol.r, textCol.g, textCol.b, 0.16f * alphaMult)));

            float actW = barW * norm;
            if (actW > 0.5f) {
                if (win.glowQuality != 0 && hov > 0.01f) {
                    for (int i = 7; i >= 1; --i) {
                        float off = (float)i * 1.2f;
                        D2D1_ROUNDED_RECT gr = D2D1::RoundedRect(D2D1::RectF(barX - off, barY - off, barX + actW + off, barY + barH + off), 3.0f + off, 3.0f + off);
                        float ratio = (8.0f - (float)i) / 7.0f;
                        fillAccent(gr, ratio * ratio * (0.09f * hov) * alphaMult);
                    }
                }
                D2D1_ROUNDED_RECT act = D2D1::RoundedRect(D2D1::RectF(barX, barY, barX + actW, barY + barH), 3.0f, 3.0f);
                fillAccent(act, alphaMult);
            }
        }

        win.pDCRT->SetTransform(baseMat);
        break;
    }

    case WidgetType::Hue: {

        applyScale();
        D2D1_RECT_F labelR = D2D1::RectF(r.left + 2.0f, r.top, r.right - 76.0f, r.top + 20.0f);
        drawGlowText(win, w.label.empty() ? L"Accent Color" : w.label, getFont(win.compact ? 11.5f : 13.0f, true, 0), labelR, textCol, accentCol, hov, alphaMult, true);

        float hr = 1, hg = 1, hb = 1;
        HsvToRgb(w.hueSpring.value, 0.75f, 1.0f, hr, hg, hb);
        if (win.isGeneralSettingsWindow) {
            wchar_t hexBuf[16];
            swprintf_s(hexBuf, L"#%02X%02X%02X",
                (int)std::round(hr * 255.0f), (int)std::round(hg * 255.0f), (int)std::round(hb * 255.0f));
            D2D1_RECT_F hexR = D2D1::RectF(r.right - 74.0f, r.top, r.right - 4.0f, r.top + 20.0f);
            drawGlowText(win, hexBuf, getFont(11.5f, true, 2, L"Segoe UI"), hexR, textCol, accentCol, hov, alphaMult, true);
        }

        float barX = r.left + 4.0f;
        float barY = r.top + (win.compact ? 18.0f : 27.0f);
        float barW = std::max(10.0f, (r.right - r.left) - 8.0f);
        float barH = 6.0f;
        D2D1_RECT_F barRect = D2D1::RectF(barX, barY, barX + barW, barY + barH);

        drawBoxGlow(win, barRect, 3.0f, hov * 0.75f * alphaMult, accentCol);

        D2D1_GRADIENT_STOP stops[7] = {
            { 0.000f, D2D1::ColorF(0.95f, 0.15f, 0.15f, alphaMult) },
            { 0.167f, D2D1::ColorF(0.95f, 0.95f, 0.15f, alphaMult) },
            { 0.333f, D2D1::ColorF(0.15f, 0.95f, 0.15f, alphaMult) },
            { 0.500f, D2D1::ColorF(0.15f, 0.95f, 0.95f, alphaMult) },
            { 0.667f, D2D1::ColorF(0.15f, 0.15f, 0.95f, alphaMult) },
            { 0.833f, D2D1::ColorF(0.95f, 0.15f, 0.95f, alphaMult) },
            { 1.000f, D2D1::ColorF(0.95f, 0.15f, 0.15f, alphaMult) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pStops;
        win.pDCRT->CreateGradientStopCollection(stops, 7, &pStops);
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> hueBrush;
        if (pStops) {
            win.pDCRT->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(barX, barY), D2D1::Point2F(barX + barW, barY)),
                pStops.Get(), &hueBrush);
        }
        D2D1_ROUNDED_RECT barRR = D2D1::RoundedRect(barRect, 3.0f, 3.0f);
        if (hueBrush) win.pDCRT->FillRoundedRectangle(&barRR, hueBrush.Get());

        float norm = std::clamp(w.hueSpring.value / 360.0f, 0.0f, 1.0f);
        float thumbX = barX + barW * norm;
        float thumbY = barY + barH * 0.5f;
        win.pDCRT->FillEllipse(D2D1::Ellipse(D2D1::Point2F(thumbX, thumbY), 6.0f, 6.0f),
            getBrush(win, D2D1::ColorF(1, 1, 1, alphaMult)));
        win.pDCRT->FillEllipse(D2D1::Ellipse(D2D1::Point2F(thumbX, thumbY), 3.8f, 3.8f),
            getBrush(win, D2D1::ColorF(hr, hg, hb, alphaMult)));

        win.pDCRT->SetTransform(baseMat);
        break;
    }

    case WidgetType::Dropdown: {
        applyScale();
        float rad = win.compact ? 6.0f : 7.0f;
        float headerH = win.compact ? 28.0f : 32.0f;
        float fSize = win.compact ? 11.5f : 12.2f;
        drawBoxGlow(win, r, rad, hov * alphaMult, accentCol);
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, rad, rad);
        win.pDCRT->FillRoundedRectangle(&rr, getBrush(win, D2D1::ColorF(textCol.r, textCol.g, textCol.b, 0.07f * alphaMult)));
        if (hov > 0.01f) {
            fillAccent(rr, 0.14f * hov * alphaMult);
        }

        if (w.expandAnim > 0.01f && !w.options.empty()) {

            Microsoft::WRL::ComPtr<ID2D1RoundedRectangleGeometry> pDropGeo;
            Microsoft::WRL::ComPtr<ID2D1Layer> pDropLayer;
            bool pushedDropLayer = false;
            if (pD2DFactory_ &&
                SUCCEEDED(pD2DFactory_->CreateRoundedRectangleGeometry(rr, &pDropGeo)) &&
                SUCCEEDED(win.pDCRT->CreateLayer(nullptr, &pDropLayer))) {
                win.pDCRT->PushLayer(D2D1::LayerParameters(r, pDropGeo.Get()), pDropLayer.Get());
                pushedDropLayer = true;
            }
            else {
                win.pDCRT->PushAxisAlignedClip(&r, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            }

            const float rowH = win.compact ? 28.0f : 26.0f;
            if (w.multiSelect) {
                for (size_t i = 0; i < w.options.size(); ++i) {
                    bool isOn = (i == 0) ? (w.intValue == 0) : ((w.intValue & (1 << (static_cast<int>(i) - 1))) != 0);
                    float selAnim = (i < w.optionSelectAnims.size()) ? w.optionSelectAnims[i] : (isOn ? 1.0f : 0.0f);
                    float iy = r.top + headerH + 2.0f + static_cast<float>(i) * rowH;
                    if (selAnim > 0.01f) {
                        D2D1_RECT_F selR = D2D1::RectF(r.left + 4.0f, iy + 1.0f, r.right - 4.0f, iy + rowH - 1.0f);
                        D2D1_ROUNDED_RECT selRR = D2D1::RoundedRect(selR, 4.0f, 4.0f);
                        drawBoxGlow(win, selR, 4.0f, 0.45f * selAnim * w.expandAnim * alphaMult, accentCol);
                        fillAccent(selRR, 0.20f * selAnim * w.expandAnim * alphaMult);
                        if (multiAcc) {
                            Microsoft::WRL::ComPtr<ID2D1Brush> mb;
                            if (createMultiAccentBrush(win, 0.70f * selAnim * w.expandAnim * alphaMult, mb)) {
                                win.pDCRT->DrawRoundedRectangle(&selRR, mb.Get(), 1.0f);
                            }
                        }
                        else {
                            win.pDCRT->DrawRoundedRectangle(&selRR, getBrush(win, D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.70f * selAnim * w.expandAnim * alphaMult)), 1.0f);
                        }
                    }
                    D2D1_RECT_F optR = D2D1::RectF(r.left + 15.0f, iy + 2.0f, r.right - 26.0f, iy + rowH - 2.0f);
                    std::wstring optLbl = (isOn ? L"\u30FB " : L"   ") + w.options[i];
                    drawGlowText(win, optLbl, getFont(fSize, true, 0), optR, textCol, accentCol, selAnim, w.expandAnim * alphaMult);

                    if (i > 0) {
                        D2D1_POINT_2F dotC = D2D1::Point2F(r.right - 14.0f, iy + rowH * 0.5f);
                        if (selAnim > 0.01f && win.glowQuality != 0) {
                            if (multiAcc) {
                                Microsoft::WRL::ComPtr<ID2D1Brush> mb;
                                if (createMultiAccentBrush(win, 0.24f * selAnim * w.expandAnim * alphaMult, mb)) {
                                    win.pDCRT->FillEllipse(D2D1::Ellipse(dotC, 6.2f, 6.2f), mb.Get());
                                }
                            }
                            else {
                                win.pDCRT->FillEllipse(D2D1::Ellipse(dotC, 6.2f, 6.2f),
                                    getBrush(win, D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.24f * selAnim * w.expandAnim * alphaMult)));
                            }
                        }
                        D2D1_COLOR_F offDot = D2D1::ColorF(textCol.r * 0.5f + 0.2f, textCol.g * 0.5f + 0.2f, textCol.b * 0.5f + 0.2f, 0.35f * w.expandAnim * alphaMult);
                        if (multiAcc && selAnim > 0.01f) {
                            Microsoft::WRL::ComPtr<ID2D1Brush> mb;
                            if (createBlendedMultiAccentBrush(win, offDot, selAnim, (0.35f + 0.65f * selAnim) * w.expandAnim * alphaMult, mb)) {
                                win.pDCRT->FillEllipse(D2D1::Ellipse(dotC, 3.6f, 3.6f), mb.Get());
                            }
                        }
                        else {
                            D2D1_COLOR_F dCol = LerpColor(offDot, accentCol, selAnim, (0.35f + 0.65f * selAnim) * w.expandAnim * alphaMult);
                            win.pDCRT->FillEllipse(D2D1::Ellipse(dotC, 3.6f, 3.6f), getBrush(win, dCol));
                        }
                    }
                }
            }
            else {
                float selY = r.top + headerH + 2.0f + w.selectedIdxSpring.value * rowH;
                D2D1_RECT_F selR = D2D1::RectF(r.left + 4.0f, selY + 1.0f, r.right - 4.0f, selY + rowH - 1.0f);
                D2D1_ROUNDED_RECT selRR = D2D1::RoundedRect(selR, 4.0f, 4.0f);
                drawBoxGlow(win, selR, 4.0f, 0.55f * w.expandAnim * alphaMult, accentCol);
                fillAccent(selRR, 0.22f * w.expandAnim * alphaMult);
                if (multiAcc) {
                    Microsoft::WRL::ComPtr<ID2D1Brush> mb;
                    if (createMultiAccentBrush(win, 0.75f * w.expandAnim * alphaMult, mb)) {
                        win.pDCRT->DrawRoundedRectangle(&selRR, mb.Get(), 1.0f);
                    }
                }
                else {
                    win.pDCRT->DrawRoundedRectangle(&selRR, getBrush(win, D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.75f * w.expandAnim * alphaMult)), 1.0f);
                }

                for (size_t i = 0; i < w.options.size(); ++i) {
                    float iy = r.top + headerH + 2.0f + static_cast<float>(i) * rowH;
                    D2D1_RECT_F optR = D2D1::RectF(r.left + 15.0f, iy + 2.0f, r.right - 15.0f, iy + rowH - 2.0f);
                    std::wstring optLbl = ((int)i == w.intValue ? L"\u30FB " : L"   ") + w.options[i];
                    float g = std::clamp(1.0f - std::abs((float)i - w.selectedIdxSpring.value), 0.0f, 1.0f);
                    drawGlowText(win, optLbl, getFont(fSize, true, 0), optR, textCol, accentCol, g, w.expandAnim * alphaMult);
                }
            }

            if (pushedDropLayer) win.pDCRT->PopLayer();
            else win.pDCRT->PopAxisAlignedClip();
        }

        drawAccentBorder(rr, 0.20f, hov, 1.0f);

        std::wstring curOpt;
        if (w.multiSelect && !w.options.empty()) {
            if (w.intValue == 0) {
                curOpt = w.options[0];
            }
            else {
                for (size_t i = 1; i < w.options.size(); ++i) {
                    if ((w.intValue & (1 << (static_cast<int>(i) - 1))) != 0) {
                        if (!curOpt.empty()) curOpt += L", ";
                        curOpt += w.options[i];
                    }
                }
                if (curOpt.empty()) curOpt = w.options[0];
            }
        }
        else {
            curOpt = (w.intValue >= 0 && w.intValue < (int)w.options.size()) ? w.options[(size_t)w.intValue] : L"";
        }
        std::wstring titleTxt = w.label + L" : " + curOpt;
        D2D1_RECT_F hRect = D2D1::RectF(r.left + 10.0f, r.top, r.right - 24.0f, r.top + headerH);
        drawGlowText(win, titleTxt, getFont(fSize, true, 0), hRect, textCol, accentCol, hov, alphaMult);

        {
            float cx = r.right - 13.5f;
            float cy = r.top + headerH * 0.5f;
            float flip = 1.0f - 2.0f * w.expandAnim;
            float hw = 3.8f;
            float hh = 2.1f * flip;
            ID2D1SolidColorBrush* chevBr = getBrush(win, D2D1::ColorF(textCol.r, textCol.g, textCol.b, (0.72f + 0.25f * hov) * alphaMult));
            win.pDCRT->DrawLine(D2D1::Point2F(cx - hw, cy - hh), D2D1::Point2F(cx, cy + hh), chevBr, 1.5f, pRoundStroke_.Get());
            win.pDCRT->DrawLine(D2D1::Point2F(cx, cy + hh), D2D1::Point2F(cx + hw, cy - hh), chevBr, 1.5f, pRoundStroke_.Get());
        }

        win.pDCRT->SetTransform(baseMat);
        break;
    }

    case WidgetType::Button: {
        applyScale();
        float rad = win.compact ? 6.0f : 7.0f;
        bool isAccentBtn = (w.buttonStyle != "danger" && w.buttonStyle != "warning");
        D2D1_COLOR_F hi = accentCol;
        D2D1_COLOR_F baseBg = D2D1::ColorF(textCol.r, textCol.g, textCol.b, 0.05f * alphaMult);
        if (w.buttonStyle == "danger") {
            hi = D2D1::ColorF(1.0f, 0.25f, 0.25f, 1.0f);
            baseBg = D2D1::ColorF(0.40f, 0.10f, 0.10f, 0.25f * alphaMult);
        }
        else if (w.buttonStyle == "warning") {
            hi = D2D1::ColorF(1.0f, 0.62f, 0.18f, 1.0f);
            baseBg = D2D1::ColorF(0.40f, 0.22f, 0.08f, 0.28f * alphaMult);
        }
        else if (w.buttonStyle == "accent") {
            baseBg = D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.22f * alphaMult);
        }

        drawBoxGlow(win, r, rad, hov * alphaMult, hi);
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, rad, rad);
        if (multiAcc && w.buttonStyle == "accent") {
            fillAccent(rr, 0.22f * alphaMult);
        }
        else {
            win.pDCRT->FillRoundedRectangle(&rr, getBrush(win, baseBg));
        }
        if (hov > 0.01f) {
            if (multiAcc && isAccentBtn) fillAccent(rr, 0.16f * hov * alphaMult);
            else win.pDCRT->FillRoundedRectangle(&rr, getBrush(win, D2D1::ColorF(hi.r, hi.g, hi.b, 0.16f * hov * alphaMult)));
        }
        if (multiAcc && isAccentBtn) {
            drawAccentBorder(rr, (w.buttonStyle == "accent" ? 0.35f : 0.15f), hov, 1.0f);
        }
        else {
            D2D1_COLOR_F bCol = LerpColor(D2D1::ColorF(textCol.r, textCol.g, textCol.b, 0.15f * alphaMult), hi, hov, (0.15f + 0.70f * hov) * alphaMult);
            win.pDCRT->DrawRoundedRectangle(&rr, getBrush(win, bCol), 1.0f);
        }

        D2D1_RECT_F tr = D2D1::RectF(r.left + 10.0f, r.top, r.right - 10.0f, r.bottom);
        int btnAlign = win.compact ? 0 : (w.align == 0 ? 1 : w.align);
        drawGlowText(win, w.label, getFont(win.compact ? 11.5f : 12.5f, true, btnAlign), tr, textCol, hi, hov, alphaMult);
        win.pDCRT->SetTransform(baseMat);
        break;
    }

    case WidgetType::Input: {
        applyScale();
        float glow = std::max(hov * 0.5f, w.focusAnim * 0.9f);
        drawBoxGlow(win, r, 7.0f, glow * alphaMult, accentCol);
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, 7.0f, 7.0f);
        win.pDCRT->FillRoundedRectangle(&rr, getBrush(win, D2D1::ColorF(0.0f, 0.0f, 0.0f, (win.darkMode ? 0.35f : 0.08f) * alphaMult)));
        D2D1_COLOR_F bCol = LerpColor(D2D1::ColorF(textCol.r, textCol.g, textCol.b, 0.20f * alphaMult), accentCol, glow, (0.22f + 0.75f * glow) * alphaMult);
        win.pDCRT->DrawRoundedRectangle(&rr, getBrush(win, bCol), 1.2f);

        D2D1_RECT_F tr = D2D1::RectF(r.left + 10.0f, r.top, r.right - 10.0f, r.bottom);
        win.pDCRT->PushAxisAlignedClip(&tr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        auto* fmt = getFont(12.5f, false, 0);
        if (w.textValue.empty() && !w.focused) {
            D2D1_COLOR_F phCol = textCol; phCol.a *= 0.42f * alphaMult;
            win.pDCRT->DrawText(w.placeholder.c_str(), (UINT32)w.placeholder.length(), fmt, &tr, getBrush(win, phCol));
        }
        else {
            std::wstring disp = w.password ? std::wstring(w.textValue.size(), L'\u2022') : w.textValue;
            if (w.focused && ((GetTickCount64() / 500) % 2) == 0) disp.push_back(L'|');
            if (w.allSelected && !w.textValue.empty()) {
                D2D1_RECT_F selBg = D2D1::RectF(tr.left, r.top + 6.0f, tr.right, r.bottom - 6.0f);
                win.pDCRT->FillRectangle(&selBg, getBrush(win, D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.28f * alphaMult)));
            }
            D2D1_COLOR_F tc = textCol; tc.a *= alphaMult;
            win.pDCRT->DrawText(disp.c_str(), (UINT32)disp.length(), fmt, &tr, getBrush(win, tc));
        }
        win.pDCRT->PopAxisAlignedClip();
        win.pDCRT->SetTransform(baseMat);
        break;
    }

    case WidgetType::Label: {
        auto* fmt = getFont(w.fontSize, w.bold, w.align);
        D2D1_COLOR_F tc = w.hasCustomColor ? w.customColor : textCol;
        if (w.rollingText && w.textRollAnim < 0.99f && !w.prevText.empty()) {
            float t = w.textRollAnim;
            D2D1_RECT_F oldR = D2D1::RectF(r.left, r.top - t * 12.0f, r.right, r.bottom - t * 12.0f);
            D2D1_RECT_F newR = D2D1::RectF(r.left, r.top + (1.0f - t) * 12.0f, r.right, r.bottom + (1.0f - t) * 12.0f);
            win.pDCRT->PushAxisAlignedClip(&r, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            drawGlowText(win, w.prevText, fmt, oldR, tc, accentCol, w.textGlow ? 0.65f : 0.0f, (1.0f - t) * alphaMult);
            drawGlowText(win, w.label, fmt, newR, tc, accentCol, w.textGlow ? 0.65f : 0.0f, t * alphaMult);
            win.pDCRT->PopAxisAlignedClip();
        }
        else if (w.marquee && fmt && pDWriteFactory_) {
            Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
            float boxW = std::max(1.0f, r.right - r.left);
            pDWriteFactory_->CreateTextLayout(w.label.c_str(), (UINT32)w.label.length(), fmt, 4000.0f, r.bottom - r.top, &layout);
            DWRITE_TEXT_METRICS tm{};
            if (layout && SUCCEEDED(layout->GetMetrics(&tm)) && tm.width > boxW + 2.0f) {
                w.marqueeTimer += dt;
                float cycle = tm.width + 48.0f;
                float shift = std::fmod(w.marqueeTimer * 32.0f, cycle);
                win.pDCRT->PushAxisAlignedClip(&r, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                D2D1_RECT_F r1 = D2D1::RectF(r.left - shift, r.top, r.left - shift + tm.width + 8.0f, r.bottom);
                D2D1_RECT_F r2 = D2D1::RectF(r1.left + cycle, r.top, r1.left + cycle + tm.width + 8.0f, r.bottom);
                drawGlowText(win, w.label, fmt, r1, tc, accentCol, w.textGlow ? 0.6f : 0.0f, alphaMult);
                drawGlowText(win, w.label, fmt, r2, tc, accentCol, w.textGlow ? 0.6f : 0.0f, alphaMult);
                win.pDCRT->PopAxisAlignedClip();
            }
            else {
                drawGlowText(win, w.label, fmt, r, tc, accentCol, w.textGlow ? 0.65f : 0.0f, alphaMult);
            }
        }
        else {
            drawGlowText(win, w.label, fmt, r, tc, accentCol, w.textGlow ? 0.65f : 0.0f, alphaMult);
        }
        break;
    }

    case WidgetType::Progress: {
        float barX = r.left;
        float barW = std::max(1.0f, r.right - r.left);
        float barY = r.top + 3.0f;
        float barH = w.barHeight;
        float rad = barH * 0.5f;
        float norm = std::clamp(w.valueSpring.value, 0.0f, 1.0f);

        D2D1_ROUNDED_RECT rail = D2D1::RoundedRect(D2D1::RectF(barX, barY, barX + barW, barY + barH), rad, rad);
        win.pDCRT->FillRoundedRectangle(&rail, getBrush(win, D2D1::ColorF(textCol.r, textCol.g, textCol.b, 0.22f * alphaMult)));

        float actW = barW * norm;
        if (actW > 0.5f) {
            if (w.progressGlow) {
                for (int i = 5; i >= 1; --i) {
                    float off = (float)i * 1.4f;
                    D2D1_ROUNDED_RECT gr = D2D1::RoundedRect(D2D1::RectF(barX - off, barY - off, barX + actW + off, barY + barH + off), rad + off, rad + off);
                    win.pDCRT->FillRoundedRectangle(&gr, getBrush(win, D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, (0.20f / (float)i) * alphaMult)));
                }
            }
            D2D1_ROUNDED_RECT act = D2D1::RoundedRect(D2D1::RectF(barX, barY, barX + actW, barY + barH), rad, rad);
            win.pDCRT->FillRoundedRectangle(&act, getBrush(win, D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, alphaMult)));
        }

        if (!w.leftText.empty() || !w.rightText.empty()) {
            D2D1_RECT_F tr = D2D1::RectF(barX, barY + barH + 3.0f, barX + barW, r.bottom);
            D2D1_COLOR_F tc = textCol; tc.a *= 0.78f * alphaMult;
            if (!w.leftText.empty()) {
                win.pDCRT->DrawText(w.leftText.c_str(), (UINT32)w.leftText.length(), getFont(10.5f, false, 0, L"Segoe UI"), &tr, getBrush(win, tc));
            }
            if (!w.rightText.empty()) {
                win.pDCRT->DrawText(w.rightText.c_str(), (UINT32)w.rightText.length(), getFont(10.5f, false, 2, L"Segoe UI"), &tr, getBrush(win, tc));
            }
        }
        break;
    }

    case WidgetType::Image: {
        if (w.bitmapDirty) {
            w.bitmapDirty = false;
            w.d2dOldBitmap = w.d2dBitmap;
            w.d2dBitmap.Reset();
            if (w.currentImage && !w.currentImage->bgra.empty()) {
                D2D1_BITMAP_PROPERTIES bp = D2D1::BitmapProperties(
                    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
                win.pDCRT->CreateBitmap(D2D1::SizeU(w.currentImage->width, w.currentImage->height),
                    w.currentImage->bgra.data(), w.currentImage->width * 4, &bp, &w.d2dBitmap);
            }
        }

        if (w.imageGlow && w.imageAlpha > 0.01f) {
            float pulse = 0.5f + 0.5f * std::sin(win.elapsedSec * 2.2f);
            for (int i = 6; i >= 1; --i) {
                float off = (float)i * 1.6f + pulse * 2.5f;
                D2D1_ROUNDED_RECT sr = D2D1::RoundedRect(
                    D2D1::RectF(r.left - off, r.top - off, r.right + off, r.bottom + off),
                    w.cornerRadius + off, w.cornerRadius + off);
                win.pDCRT->FillRoundedRectangle(&sr, getBrush(win, D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, (0.045f * (7 - i) / 6.0f) * w.imageAlpha * alphaMult)));
            }
        }

        if (w.spin) {
            w.spinAngle = std::fmod(w.spinAngle + w.spinSpeed * dt, 360.0f);
            win.pDCRT->SetTransform(D2D1::Matrix3x2F::Rotation(w.spinAngle, D2D1::Point2F(cx, cy)) * baseMat);
        }

        auto drawImg = [&](ID2D1Bitmap* bmp, float op) {
            if (!bmp || op <= 0.01f) return;
            D2D1_SIZE_F sz = bmp->GetSize();
            if (sz.width <= 0 || sz.height <= 0) return;
            Microsoft::WRL::ComPtr<ID2D1BitmapBrush> bb;
            D2D1_BITMAP_BRUSH_PROPERTIES bbp = D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP);
            if (SUCCEEDED(win.pDCRT->CreateBitmapBrush(bmp, bbp, &bb)) && bb) {
                float rw = r.right - r.left;
                float rh = r.bottom - r.top;
                bb->SetTransform(D2D1::Matrix3x2F::Scale(rw / sz.width, rh / sz.height) * D2D1::Matrix3x2F::Translation(r.left, r.top));
                bb->SetOpacity(op * w.imageAlpha * alphaMult);
                D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, w.cornerRadius, w.cornerRadius);
                win.pDCRT->FillRoundedRectangle(&rr, bb.Get());
            }
        };

        if (w.d2dOldBitmap && w.crossfadeAnim < 0.99f) drawImg(w.d2dOldBitmap.Get(), 1.0f - w.crossfadeAnim);
        if (w.d2dBitmap) drawImg(w.d2dBitmap.Get(), w.crossfadeAnim);
        else {
            D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, w.cornerRadius, w.cornerRadius);
            win.pDCRT->FillRoundedRectangle(&rr, getBrush(win, D2D1::ColorF(textCol.r, textCol.g, textCol.b, 0.08f * alphaMult)));
        }

        if (w.spin) win.pDCRT->SetTransform(baseMat);
        break;
    }

    case WidgetType::Tabs: {
        if (w.options.empty()) break;
        D2D1_ROUNDED_RECT bg = D2D1::RoundedRect(r, 7.0f, 7.0f);
        win.pDCRT->FillRoundedRectangle(&bg, getBrush(win, D2D1::ColorF(textCol.r, textCol.g, textCol.b, 0.06f * alphaMult)));

        float tabW = (r.right - r.left) / static_cast<float>(w.options.size());
        float selX = r.left + w.selectedIdxSpring.value * tabW;
        D2D1_RECT_F pillR = D2D1::RectF(selX + 2.0f, r.top + 2.0f, selX + tabW - 2.0f, r.bottom - 2.0f);
        D2D1_ROUNDED_RECT pillRR = D2D1::RoundedRect(pillR, 5.0f, 5.0f);
        drawBoxGlow(win, pillR, 5.0f, 0.55f * alphaMult, accentCol);
        win.pDCRT->FillRoundedRectangle(&pillRR, getBrush(win, D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.24f * alphaMult)));
        win.pDCRT->DrawRoundedRectangle(&pillRR, getBrush(win, D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.75f * alphaMult)), 1.0f);

        for (size_t i = 0; i < w.options.size(); ++i) {
            D2D1_RECT_F tr = D2D1::RectF(r.left + i * tabW, r.top, r.left + (i + 1) * tabW, r.bottom);
            float g = std::clamp(1.0f - std::abs((float)i - w.selectedIdxSpring.value), 0.0f, 1.0f);
            drawGlowText(win, w.options[i], getFont(11.5f, true, 1), tr, textCol, accentCol, g, alphaMult);
        }
        break;
    }

    case WidgetType::List: {
        D2D1_ROUNDED_RECT bg = D2D1::RoundedRect(r, 8.0f, 8.0f);
        win.pDCRT->FillRoundedRectangle(&bg, getBrush(win, D2D1::ColorF(0, 0, 0, (win.darkMode ? 0.24f : 0.05f) * alphaMult)));
        win.pDCRT->DrawRoundedRectangle(&bg, getBrush(win, D2D1::ColorF(textCol.r, textCol.g, textCol.b, 0.14f * alphaMult)), 1.0f);

        win.pDCRT->PushAxisAlignedClip(&r, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        float y0 = r.top + 4.0f - w.scrollOffset;
        for (int i = 0; i < (int)w.listItems.size(); ++i) {
            float ry = y0 + i * w.listRowHeight;
            if (ry + w.listRowHeight < r.top || ry > r.bottom) continue;
            D2D1_RECT_F rowR = D2D1::RectF(r.left + 5.0f, ry + 1.0f, r.right - 5.0f, ry + w.listRowHeight - 2.0f);
            D2D1_ROUNDED_RECT rowRR = D2D1::RoundedRect(rowR, 5.0f, 5.0f);

            bool sel = (i == w.selectedIndex);
            bool rhov = (i == w.hoverListIndex);
            if (sel) {
                win.pDCRT->FillRoundedRectangle(&rowRR, getBrush(win, D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.22f * alphaMult)));
                win.pDCRT->DrawRoundedRectangle(&rowRR, getBrush(win, D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.72f * alphaMult)), 1.0f);
            }
            else if (rhov) {
                win.pDCRT->FillRoundedRectangle(&rowRR, getBrush(win, D2D1::ColorF(textCol.r, textCol.g, textCol.b, 0.08f * alphaMult)));
            }

            const auto& item = w.listItems[(size_t)i];
            float badgeW = item.badge.empty() ? 0.0f : 56.0f;
            if (item.subtitle.empty()) {
                D2D1_RECT_F tr = D2D1::RectF(rowR.left + 8.0f, rowR.top, rowR.right - badgeW - 8.0f, rowR.bottom);
                drawGlowText(win, item.title, getFont(12.0f, sel, 0), tr, textCol, accentCol, sel ? 0.65f : 0.0f, alphaMult);
            }
            else {
                D2D1_RECT_F tr = D2D1::RectF(rowR.left + 8.0f, rowR.top + 2.0f, rowR.right - badgeW - 8.0f, rowR.top + 18.0f);
                D2D1_RECT_F sr = D2D1::RectF(rowR.left + 8.0f, rowR.top + 18.0f, rowR.right - badgeW - 8.0f, rowR.bottom - 2.0f);
                drawGlowText(win, item.title, getFont(11.8f, true, 0), tr, textCol, accentCol, sel ? 0.65f : 0.0f, alphaMult);
                D2D1_COLOR_F sc = textCol; sc.a *= 0.65f * alphaMult;
                win.pDCRT->DrawText(item.subtitle.c_str(), (UINT32)item.subtitle.length(), getFont(10.0f, false, 0), &sr, getBrush(win, sc));
            }
            if (!item.badge.empty()) {
                D2D1_RECT_F br = D2D1::RectF(rowR.right - badgeW, rowR.top, rowR.right - 8.0f, rowR.bottom);
                D2D1_COLOR_F bc = accentCol; bc.a *= 0.85f * alphaMult;
                win.pDCRT->DrawText(item.badge.c_str(), (UINT32)item.badge.length(), getFont(10.0f, true, 2), &br, getBrush(win, bc));
            }
        }
        win.pDCRT->PopAxisAlignedClip();
        break;
    }

    case WidgetType::Lyrics: {
        win.pDCRT->PushAxisAlignedClip(&r, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        if (w.lyricFetching) {
            D2D1_COLOR_F fc = textCol; fc.a *= 0.65f * alphaMult;
            win.pDCRT->DrawText(L"Fetching lyrics...", 18, getFont(12.0f, false, 1), &r, getBrush(win, fc));
        }
        else if (!w.lyricLines.empty()) {
            int curIdx = 0;
            for (int i = 0; i < (int)w.lyricLines.size(); ++i) {
                if (w.lyricProgressMs >= w.lyricLines[(size_t)i].timeMs) curIdx = i;
                else break;
            }
            w.lyricScrollAnim = DampLerp(w.lyricScrollAnim, static_cast<float>(curIdx), 8.0f, dt);
            float centerY = (r.top + r.bottom) * 0.5f;
            float lineH = 26.0f;

            for (int i = std::max(0, curIdx - 3); i <= std::min((int)w.lyricLines.size() - 1, curIdx + 3); ++i) {
                float rel = static_cast<float>(i) - w.lyricScrollAnim;
                float dist = std::abs(rel);
                float y = centerY + rel * lineH;
                float scale = w.lyricMode3d ? std::max(0.68f, 1.08f - dist * 0.16f) : std::max(0.84f, 1.04f - dist * 0.08f);
                float alpha = std::clamp(1.0f - dist * 0.42f, 0.0f, 1.0f) * alphaMult;
                if (alpha <= 0.02f) continue;

                D2D1_RECT_F lr = D2D1::RectF(r.left + 8.0f, y - 13.0f, r.right - 8.0f, y + 13.0f);
                win.pDCRT->SetTransform(D2D1::Matrix3x2F::Scale(scale, scale, D2D1::Point2F(cx, y)) * baseMat);
                float glow = (dist < 0.5f) ? (1.0f - dist * 2.0f) : 0.0f;
                drawGlowText(win, w.lyricLines[(size_t)i].text, getFont(14.5f, dist < 0.5f, 1), lr, textCol, accentCol, glow * 0.9f, alpha);
            }
            win.pDCRT->SetTransform(baseMat);
        }
        win.pDCRT->PopAxisAlignedClip();
        break;
    }

    case WidgetType::Section: {
        auto* secFont = getFont(10.0f, true, 0, L"Segoe UI");
        float textW = 60.0f;
        if (secFont && !w.label.empty() && pDWriteFactory_) {
            Microsoft::WRL::ComPtr<IDWriteTextLayout> tl;
            pDWriteFactory_->CreateTextLayout(w.label.c_str(), (UINT32)w.label.length(), secFont, 300.0f, 20.0f, &tl);
            DWRITE_TEXT_METRICS tm{};
            if (tl && SUCCEEDED(tl->GetMetrics(&tm))) textW = tm.width;
        }
        D2D1_COLOR_F secCol = LerpColor(textCol, accentCol, 0.45f, 0.72f * alphaMult);
        D2D1_RECT_F tr = D2D1::RectF(r.left + 2.0f, r.top + 3.0f, r.right, r.bottom);
        if (secFont && !w.label.empty()) {
            win.pDCRT->DrawText(w.label.c_str(), (UINT32)w.label.length(), secFont, &tr, getBrush(win, secCol));
        }
        float lineX = r.left + textW + 10.0f;
        float lineY = (tr.top + tr.bottom) * 0.5f;
        if (lineX < r.right - 6.0f) {
            D2D1_GRADIENT_STOP ls[2] = {
                { 0.0f, D2D1::ColorF(accentCol.r, accentCol.g, accentCol.b, 0.36f * alphaMult) },
                { 1.0f, D2D1::ColorF(textCol.r, textCol.g, textCol.b, 0.04f * alphaMult) }
            };
            Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pLS;
            win.pDCRT->CreateGradientStopCollection(ls, 2, &pLS);
            Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> lb;
            if (pLS) {
                win.pDCRT->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(lineX, lineY), D2D1::Point2F(r.right, lineY)), pLS.Get(), &lb);
                if (lb) win.pDCRT->DrawLine(D2D1::Point2F(lineX, lineY), D2D1::Point2F(r.right, lineY), lb.Get(), 1.0f);
            }
        }
        break;
    }

    case WidgetType::Divider: {
        float ly = cy;
        win.pDCRT->DrawLine(D2D1::Point2F(r.left, ly), D2D1::Point2F(r.right, ly),
            getBrush(win, D2D1::ColorF(textCol.r, textCol.g, textCol.b, 0.15f * alphaMult)), 1.0f);
        break;
    }

    case WidgetType::Spacer:
        break;
    }
}

bool PiyoRenderer::updateAndRenderWindow(GuiWindow& win, float dt) {
    if (!win.hwnd) return false;

    win.elapsedSec += dt;
    win.gradPhase += 65.0f * dt * std::clamp(win.gradSpeedMult, 0.1f, 4.0f);
    if (win.gradPhase > 100000.0f) win.gradPhase = std::fmod(win.gradPhase, 10000.0f);

    bool animating = false;

    bool usePhys = win.physicsMotion;

    if (win.pendingDestroy || !win.visible) {
        win.winAlpha.target = 0.0f;
        win.winScale.target = 0.92f;
        win.winAlpha.update(dt, 280.0f, 26.0f, false);
        win.winScale.update(dt, 280.0f, 24.0f, usePhys);
        if (win.winAlpha.value < 0.02f) {
            if (win.pendingDestroy) {
                return false;
            }
            ShowWindow(win.hwnd, SW_HIDE);
            win.isAnimating = false;
            return true;
        }
        animating = true;
    }
    else {
        win.winAlpha.target = 1.0f;
        win.winScale.target = 1.0f;
        win.winAlpha.update(dt, 320.0f, 21.0f, false);
        win.winScale.update(dt, 320.0f, 19.0f, usePhys);
        if (!win.winAlpha.isSettled() || !win.winScale.isSettled()) animating = true;
    }

    win.curX.update(dt, 520.0f, 30.0f, usePhys);
    if (!win.anchorBottom) {
        win.curY.update(dt, 520.0f, 30.0f, usePhys);
    }
    if (!win.curX.isSettled() || (!win.anchorBottom && !win.curY.isSettled()) || win.isDraggingWin) animating = true;

    win.animDarkMode.target = win.darkMode ? 1.0f : 0.0f;
    win.animDarkMode.update(dt, 260.0f, 22.0f, false);
    if (!win.animDarkMode.isSettled()) animating = true;

    if (win.colorTransAnim < 1.0f) {
        win.colorTransAnim = std::min(1.0f, win.colorTransAnim + dt * 2.4f);
        animating = true;
    }
    win.currentAccent.r = DampLerp(win.currentAccent.r, win.targetAccent.r, 12.0f, dt);
    win.currentAccent.g = DampLerp(win.currentAccent.g, win.targetAccent.g, 12.0f, dt);
    win.currentAccent.b = DampLerp(win.currentAccent.b, win.targetAccent.b, 12.0f, dt);
    if (std::abs(win.currentAccent.r - win.targetAccent.r) > 0.002f ||
        std::abs(win.currentAccent.g - win.targetAccent.g) > 0.002f ||
        std::abs(win.currentAccent.b - win.targetAccent.b) > 0.002f) {
        animating = true;
    }
    float targetMultiBlend = (win.multiAccentEnabled && win.multiAccentCurrent.size() > 1) ? 1.0f : 0.0f;
    float prevMultiBlend = win.multiAccentBlend;
    win.multiAccentBlend = DampLerp(win.multiAccentBlend, targetMultiBlend, 12.0f, dt);
    if (std::abs(win.multiAccentBlend - prevMultiBlend) > 0.002f) {
        animating = true;
    }
    if (win.multiAccentCurrent.size() == win.multiAccentTargets.size()) {
        for (size_t i = 0; i < win.multiAccentCurrent.size(); ++i) {
            float pr = win.multiAccentCurrent[i].r;
            float pg = win.multiAccentCurrent[i].g;
            float pb = win.multiAccentCurrent[i].b;
            win.multiAccentCurrent[i].r = DampLerp(pr, win.multiAccentTargets[i].r, 12.0f, dt);
            win.multiAccentCurrent[i].g = DampLerp(pg, win.multiAccentTargets[i].g, 12.0f, dt);
            win.multiAccentCurrent[i].b = DampLerp(pb, win.multiAccentTargets[i].b, 12.0f, dt);
            if (std::abs(win.multiAccentCurrent[i].r - pr) > 0.001f ||
                std::abs(win.multiAccentCurrent[i].g - pg) > 0.001f ||
                std::abs(win.multiAccentCurrent[i].b - pb) > 0.001f) {
                animating = true;
            }
        }
    }
    if (isMultiAccentActive(win)) {
        animating = true;
    }

    float prevH = win.currentH;
    float prevScrollY = win.scrollY;
    layoutWidgets(win, dt);
    if (std::abs(win.currentH - prevH) > 0.25f) animating = true;
    if (std::abs(win.scrollY - prevScrollY) > 0.04f || std::abs(win.scrollY - win.targetScrollY) > 0.05f || std::abs(win.scrollVel) > 0.5f) animating = true;

    bool scrollRecentlyActive = (std::abs(win.scrollY - win.targetScrollY) > 0.25f || std::abs(win.scrollVel) > 1.0f);
    if (win.hasMenuScrollLock) {
        float sinceLock = std::chrono::duration<float>(std::chrono::steady_clock::now() - win.lastMenuScrollTime).count();
        if (sinceLock < 0.85f) scrollRecentlyActive = true;
    }
    float targetSbAlpha = (win.maxScrollY > 1.0f) ? (scrollRecentlyActive ? 0.85f : 0.30f) : 0.0f;
    float prevSbAlpha = win.scrollbarAlpha;
    win.scrollbarAlpha = DampLerp(win.scrollbarAlpha, targetSbAlpha, 10.0f, dt);
    if (std::abs(win.scrollbarAlpha - prevSbAlpha) > 0.004f || (win.maxScrollY > 1.0f && scrollRecentlyActive)) {
        animating = true;
    }

    POINT pt{};
    GetCursorPos(&pt);
    ScreenToClient(win.hwnd, &pt);

    float contentTop = win.showHeader ? (win.cardInset + (win.isGeneralSettingsWindow ? 64.0f : 50.0f)) : (win.cardInset + 2.0f);
    float contentBottom = win.currentH - win.cardInset - 2.0f;
    bool cursorInContent = ((float)pt.y >= contentTop && (float)pt.y <= contentBottom);

    if (win.showHeader && win.showCloseButton) {
        bool chov = win.mouseInWindow && !win.clickThrough && PtInRectF(closeBtnRect(win), (float)pt.x, (float)pt.y);
        float prevC = win.closeHoverAnim;
        win.closeHoverAnim = DampLerp(win.closeHoverAnim, chov ? 1.0f : 0.0f, 18.0f, dt);
        win.closeScaleSpring.target = chov ? 1.06f : 1.0f;
        win.closeScaleSpring.update(dt, 420.0f, 22.0f, usePhys);
        if (std::abs(win.closeHoverAnim - prevC) > 0.002f || !win.closeScaleSpring.isSettled()) animating = true;
    }

    for (auto& sp : win.widgets) {
        if (!sp) continue;
        GuiWidget& w = *sp;

        bool hov = win.mouseInWindow && !win.clickThrough && w.enabled && w.visible &&
            ((cursorInContent && PtInRectF(w.computedRect, (float)pt.x, (float)pt.y)) || win.activeDragWidgetId == w.id);
        float prevHov = w.hoverAnim;
        w.hoverAnim = DampLerp(w.hoverAnim, hov ? 1.0f : 0.0f, 16.0f, dt);
        w.scaleSpring.target = (hov && w.type != WidgetType::List && w.type != WidgetType::Label && w.type != WidgetType::Section && w.type != WidgetType::Divider && w.type != WidgetType::Spacer && w.type != WidgetType::Image && w.type != WidgetType::Lyrics && w.type != WidgetType::Progress) ? 1.024f : 1.0f;
        w.scaleSpring.update(dt, 420.0f, 22.0f, usePhys);
        if (std::abs(w.hoverAnim - prevHov) > 0.002f || !w.scaleSpring.isSettled()) animating = true;

        if (w.type == WidgetType::Toggle) {
            w.toggleSpring.target = w.boolValue ? 1.0f : 0.0f;
            w.toggleSpring.update(dt, 380.0f, 20.0f, usePhys);
            if (!w.toggleSpring.isSettled()) animating = true;
        }
        else if (w.type == WidgetType::Slider) {
            w.valueSpring.target = w.floatValue;
            w.valueSpring.update(dt, 360.0f, 24.0f, usePhys);
            w.rollNum.update(static_cast<int>(std::round(w.floatValue)), dt, usePhys);
            if (!w.valueSpring.isSettled() || w.rollNum.isAnimating()) animating = true;
        }
        else if (w.type == WidgetType::Hue) {
            w.hueSpring.target = w.hue;
            w.hueSpring.update(dt, 360.0f, 24.0f, usePhys);
            if (!w.hueSpring.isSettled()) animating = true;
        }
        else if (w.type == WidgetType::Dropdown || w.type == WidgetType::Tabs) {
            if (w.type == WidgetType::Dropdown && w.multiSelect) {
                if (w.optionSelectAnims.size() != w.options.size()) {
                    w.optionSelectAnims.assign(w.options.size(), 0.0f);
                }
                for (size_t i = 0; i < w.options.size(); ++i) {
                    bool isOn = (i == 0) ? (w.intValue == 0) : ((w.intValue & (1 << (static_cast<int>(i) - 1))) != 0);
                    float target = isOn ? 1.0f : 0.0f;
                    w.optionSelectAnims[i] = DampLerp(w.optionSelectAnims[i], target, 16.0f, dt);
                    if (std::abs(w.optionSelectAnims[i] - target) > 0.005f) animating = true;
                }
                if (w.expandAnim > 0.01f && w.expandAnim < 0.99f) animating = true;
            }
            else {
                w.selectedIdxSpring.target = static_cast<float>(w.intValue);
                w.selectedIdxSpring.update(dt, 360.0f, 24.0f, usePhys);
                if (!w.selectedIdxSpring.isSettled() || (w.expandAnim > 0.01f && w.expandAnim < 0.99f)) animating = true;
            }
        }
        else if (w.type == WidgetType::Progress) {
            w.valueSpring.target = w.floatValue;
            w.valueSpring.update(dt, 220.0f, 24.0f, usePhys);
            if (!w.valueSpring.isSettled()) animating = true;
        }
        else if (w.type == WidgetType::Input) {
            w.focusAnim = DampLerp(w.focusAnim, w.focused ? 1.0f : 0.0f, 16.0f, dt);
            if (w.focused) animating = true;
        }
        else if (w.type == WidgetType::Label) {
            if (w.textRollAnim < 1.0f) { w.textRollAnim = std::min(1.0f, w.textRollAnim + dt * 5.0f); animating = true; }
            if (w.marquee) animating = true;
        }
        else if (w.type == WidgetType::Image) {
            if (w.crossfadeAnim < 1.0f) { w.crossfadeAnim = std::min(1.0f, w.crossfadeAnim + dt * 3.2f); animating = true; }
            if (w.spin || w.imageGlow) animating = true;
        }
        else if (w.type == WidgetType::List) {
            float maxScroll = std::max(0.0f, w.listItems.size() * w.listRowHeight - (w.computedRect.bottom - w.computedRect.top) + 8.0f);
            w.targetScrollOffset = std::clamp(w.targetScrollOffset, 0.0f, maxScroll);
            float prevS = w.scrollOffset;
            w.scrollOffset = DampLerp(w.scrollOffset, w.targetScrollOffset, 16.0f, dt);
            if (std::abs(w.scrollOffset - prevS) > 0.1f) animating = true;
            if (hov) {
                int idx = static_cast<int>((pt.y - w.computedRect.top - 4.0f + w.scrollOffset) / w.listRowHeight);
                w.hoverListIndex = (idx >= 0 && idx < (int)w.listItems.size()) ? idx : -1;
            }
            else {
                w.hoverListIndex = -1;
            }
        }
        else if (w.type == WidgetType::Lyrics && !w.lyricLines.empty()) {
            animating = true;
        }
    }

    if (win.bgTriangles || !win.particles.empty() || win.showHeader || win.enableBlur) {
        animating = true;
    }

    win.isAnimating = animating;
    if (!animating && !win.needsRedraw) {
        return true;
    }
    win.needsRedraw = false;

    int renderW = std::max(1, static_cast<int>(std::round(win.targetW)));
    int renderH = std::max(1, static_cast<int>(std::ceil(win.currentH)));
    if (!ensureSurface(win, renderW, renderH)) return true;

    RECT bindRc = { 0, 0, renderW, renderH };
    if (FAILED(win.pDCRT->BindDC(win.hdcMem, &bindRc))) return true;

    win.pDCRT->BeginDraw();
    win.pDCRT->Clear(D2D1::ColorF(0, 0, 0, 0));
    win.pDCRT->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    win.pDCRT->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    if (pSmoothTextParams_) win.pDCRT->SetTextRenderingParams(pSmoothTextParams_.Get());

    float sc = std::max(0.01f, win.winScale.value);
    D2D1_POINT_2F scalePivot = win.anchorBottom
        ? D2D1::Point2F(renderW * 0.5f, static_cast<float>(renderH) - win.cardInset)
        : D2D1::Point2F(renderW * 0.5f, renderH * 0.5f);
    D2D1_MATRIX_3X2_F baseMat = D2D1::Matrix3x2F::Scale(sc, sc, scalePivot);
    win.pDCRT->SetTransform(baseMat);

    float dm = std::clamp(win.animDarkMode.value, 0.0f, 1.0f);
    float baseGlassAlpha = win.enableBlur ? (0.78f + (0.88f - 0.78f) * dm) : win.bgAlpha;
    D2D1_COLOR_F bgCol = win.hasCustomBg
        ? D2D1::ColorF(win.customBg.r, win.customBg.g, win.customBg.b, win.customBg.a * win.bgAlpha)
        : D2D1::ColorF(
            0.96f + (0.02f - 0.96f) * dm,
            0.96f + (0.02f - 0.96f) * dm,
            0.98f + (0.03f - 0.98f) * dm,
            baseGlassAlpha);
    D2D1_COLOR_F textCol = D2D1::ColorF(
        0.10f + (0.95f - 0.10f) * dm,
        0.10f + (0.95f - 0.10f) * dm,
        0.13f + (0.96f - 0.13f) * dm,
        1.0f);

    float subPixPad = win.anchorBottom ? std::max(0.0f, static_cast<float>(renderH) - win.currentH) : 0.0f;
    D2D1_RECT_F cardRect = D2D1::RectF(win.cardInset, win.cardInset + subPixPad, renderW - win.cardInset, renderH - win.cardInset);
    D2D1_ROUNDED_RECT roundedCard = D2D1::RoundedRect(cardRect, win.cornerRadius, win.cornerRadius);

    Microsoft::WRL::ComPtr<ID2D1RoundedRectangleGeometry> pCardGeo;
    pD2DFactory_->CreateRoundedRectangleGeometry(roundedCard, &pCardGeo);
    Microsoft::WRL::ComPtr<ID2D1Layer> pCardLayer;
    bool pushedClip = false;
    if (pCardGeo && SUCCEEDED(win.pDCRT->CreateLayer(nullptr, &pCardLayer))) {
        win.pDCRT->PushLayer(D2D1::LayerParameters(cardRect, pCardGeo.Get()), pCardLayer.Get());
        pushedClip = true;
    }

    drawBackgroundBlur(win, cardRect, win.cornerRadius);

    win.pDCRT->FillRoundedRectangle(&roundedCard, getBrush(win, bgCol));

    if (win.bottomAccentWash) {
        D2D1_GRADIENT_STOP stops[3] = {
            { 0.0f, D2D1::ColorF(0, 0, 0, 0) },
            { 0.55f, D2D1::ColorF(0, 0, 0, 0) },
            { 1.0f, D2D1::ColorF(win.currentAccent.r, win.currentAccent.g, win.currentAccent.b, 0.16f * win.bgAlpha) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pStops;
        win.pDCRT->CreateGradientStopCollection(stops, 3, &pStops);
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> wash;
        if (pStops) {
            win.pDCRT->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, cardRect.top), D2D1::Point2F(0, cardRect.bottom)),
                pStops.Get(), &wash);
            if (wash) win.pDCRT->FillRoundedRectangle(&roundedCard, wash.Get());
        }
    }

    if (win.bgTriangles) {
        if (win.triangles.empty()) initBgTriangles(win);
        for (auto& t : win.triangles) {
            t.y -= t.speedY * dt;
            t.angle += t.rotSpeed * dt;
            t.swayPhase += t.swaySpeed * dt;
            float drawX = t.x + std::sin(t.swayPhase) * 14.0f;
            if (t.y < -t.size * 2.0f) {
                t.y = renderH + t.size * 2.0f;
            }
            drawNeonTriangle(win, drawX, t.y, t.size, t.angle, 0.9f, baseMat);
        }
    }

    if (win.showHeader) {
        float cycleW = 160.0f;
        float offset = std::fmod(win.gradPhase, cycleW);
        float tx = win.cardInset + win.padding;
        D2D1_POINT_2F gStart = D2D1::Point2F(tx - cycleW + offset, 20.0f);
        D2D1_POINT_2F gEnd = D2D1::Point2F(tx + offset, 36.0f);

        D2D1_COLOR_F midCol = D2D1::ColorF(
            bgCol.r * 0.55f + win.currentAccent.r * 0.45f,
            bgCol.g * 0.55f + win.currentAccent.g * 0.45f,
            bgCol.b * 0.55f + win.currentAccent.b * 0.45f, 1.0f);
        D2D1_GRADIENT_STOP tStops[3] = { { 0.0f, win.currentAccent }, { 0.5f, midCol }, { 1.0f, win.currentAccent } };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pTStops;
        win.pDCRT->CreateGradientStopCollection(tStops, 3, D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_MIRROR, &pTStops);
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> titleBrush;
        if (pTStops) {
            win.pDCRT->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(gStart, gEnd), pTStops.Get(), &titleBrush);
        }

        D2D1_GRADIENT_STOP maskStops[5] = {
            { 0.00f, D2D1::ColorF(1, 1, 1, 1.00f) },
            { 0.25f, D2D1::ColorF(1, 1, 1, 0.35f) },
            { 0.50f, D2D1::ColorF(1, 1, 1, 0.00f) },
            { 0.75f, D2D1::ColorF(1, 1, 1, 0.35f) },
            { 1.00f, D2D1::ColorF(1, 1, 1, 1.00f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pMaskStops;
        win.pDCRT->CreateGradientStopCollection(maskStops, 5, D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_MIRROR, &pMaskStops);
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> glowMaskBrush;
        if (pMaskStops) {
            win.pDCRT->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(gStart, gEnd), pMaskStops.Get(), &glowMaskBrush);
        }

        float titleRight = win.showCloseButton ? (closeBtnRect(win).left - 8.0f) : (renderW - win.cardInset - win.padding);
        D2D1_RECT_F titleRc = D2D1::RectF(tx, win.cardInset + 10.0f, titleRight, win.cardInset + 42.0f);
        auto* titleFont = getFont(20.0f, true, 0, L"Segoe UI");
        auto* badgeFont = getFont(13.5f, true, 0, L"Segoe UI");

        float titleW = 80.0f;
        if (titleFont && !win.title.empty() && pDWriteFactory_) {
            Microsoft::WRL::ComPtr<IDWriteTextLayout> tl;
            pDWriteFactory_->CreateTextLayout(win.title.c_str(), (UINT32)win.title.length(), titleFont, 400.0f, 32.0f, &tl);
            DWRITE_TEXT_METRICS tm{};
            if (tl && SUCCEEDED(tl->GetMetrics(&tm))) titleW = tm.width;
        }
        D2D1_RECT_F badgeRc = D2D1::RectF(tx + titleW + 8.0f, win.cardInset + 7.0f, titleRight, win.cardInset + 29.0f);
        D2D1_RECT_F stRc = D2D1::RectF(tx, win.cardInset + 7.0f, titleRight - 2.0f, win.cardInset + 29.0f);

        Microsoft::WRL::ComPtr<ID2D1Layer> pGlowLayer;
        if (glowMaskBrush && SUCCEEDED(win.pDCRT->CreateLayer(nullptr, &pGlowLayer))) {
            D2D1_LAYER_PARAMETERS lp = D2D1::LayerParameters();
            lp.contentBounds = D2D1::InfiniteRect();
            lp.opacityBrush = glowMaskBrush.Get();
            win.pDCRT->PushLayer(&lp, pGlowLayer.Get());

            BYTE gr = (BYTE)std::clamp(win.currentAccent.r * 255.0f, 0.0f, 255.0f);
            BYTE gg = (BYTE)std::clamp(win.currentAccent.g * 255.0f, 0.0f, 255.0f);
            BYTE gb = (BYTE)std::clamp(win.currentAccent.b * 255.0f, 0.0f, 255.0f);

            if (titleFont && !win.title.empty()) {
                ID2D1Bitmap* pGlow = getOrCreateDeepGlowBitmap(win, titleFont, win.title, titleRc.right - titleRc.left, titleRc.bottom - titleRc.top, gr, gg, gb);
                if (pGlow) {
                    D2D1_RECT_F dst = D2D1::RectF(titleRc.left - GLOW_PAD, titleRc.top - GLOW_PAD, titleRc.right + GLOW_PAD, titleRc.bottom + GLOW_PAD);
                    win.pDCRT->DrawBitmap(pGlow, dst, 0.85f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                }
            }
            if (badgeFont && !win.badge.empty()) {
                ID2D1Bitmap* pGlow = getOrCreateDeepGlowBitmap(win, badgeFont, win.badge, badgeRc.right - badgeRc.left, badgeRc.bottom - badgeRc.top, gr, gg, gb);
                if (pGlow) {
                    D2D1_RECT_F dst = D2D1::RectF(badgeRc.left - GLOW_PAD, badgeRc.top - GLOW_PAD, badgeRc.right + GLOW_PAD, badgeRc.bottom + GLOW_PAD);
                    win.pDCRT->DrawBitmap(pGlow, dst, 0.85f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                }
            }
            if (!win.statusText.empty()) {
                auto* stFont = getFont(13.0f, true, 2, L"Segoe UI");
                ID2D1Bitmap* pGlow = getOrCreateDeepGlowBitmap(win, stFont, win.statusText, stRc.right - stRc.left, stRc.bottom - stRc.top, gr, gg, gb);
                if (pGlow) {
                    D2D1_RECT_F dst = D2D1::RectF(stRc.left - GLOW_PAD, stRc.top - GLOW_PAD, stRc.right + GLOW_PAD, stRc.bottom + GLOW_PAD);
                    win.pDCRT->DrawBitmap(pGlow, dst, 0.85f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                }
            }
            win.pDCRT->PopLayer();
        }

        if (titleBrush) {
            if (titleFont && !win.title.empty()) {
                win.pDCRT->DrawText(win.title.c_str(), (UINT32)win.title.length(), titleFont, &titleRc, titleBrush.Get());
            }
            if (badgeFont && !win.badge.empty()) {
                if (win.isGeneralSettingsWindow) {

                    D2D1_RECT_F pillR = D2D1::RectF(tx + titleW + 8.0f, win.cardInset + 14.0f, tx + titleW + 88.0f, win.cardInset + 34.0f);
                    D2D1_ROUNDED_RECT pillRR = D2D1::RoundedRect(pillR, 9.0f, 9.0f);
                    win.pDCRT->FillRoundedRectangle(&pillRR, getBrush(win, D2D1::ColorF(win.currentAccent.r, win.currentAccent.g, win.currentAccent.b, 0.18f)));
                    win.pDCRT->DrawRoundedRectangle(&pillRR, getBrush(win, D2D1::ColorF(win.currentAccent.r, win.currentAccent.g, win.currentAccent.b, 0.65f)), 1.0f);
                    win.pDCRT->DrawText(win.badge.c_str(), (UINT32)win.badge.length(), getFont(10.0f, true, 1, L"Segoe UI"), &pillR,
                        getBrush(win, D2D1::ColorF(win.currentAccent.r, win.currentAccent.g, win.currentAccent.b, 0.95f)));
                }
                else {
                    win.pDCRT->DrawText(win.badge.c_str(), (UINT32)win.badge.length(), badgeFont, &badgeRc, titleBrush.Get());
                }
            }
            if (!win.statusText.empty()) {
                win.pDCRT->DrawText(win.statusText.c_str(), (UINT32)win.statusText.length(),
                    getFont(13.0f, true, 2, L"Segoe UI"), &stRc, titleBrush.Get());
            }
        }

        if (win.isGeneralSettingsWindow) {

            if (!win.subtitleBadge.empty()) {
                D2D1_RECT_F subR = D2D1::RectF(tx + 1.0f, win.cardInset + 40.0f, titleRight, win.cardInset + 56.0f);
                D2D1_COLOR_F scCol = textCol; scCol.a *= 0.60f;
                win.pDCRT->DrawText(win.subtitleBadge.c_str(), (UINT32)win.subtitleBadge.length(),
                    getFont(10.8f, false, 0, L"Segoe UI"), &subR, getBrush(win, scCol));
            }
            float divY = win.cardInset + 60.0f;
            D2D1_GRADIENT_STOP ds[3] = {
                { 0.0f, D2D1::ColorF(win.currentAccent.r, win.currentAccent.g, win.currentAccent.b, 0.0f) },
                { 0.3f, D2D1::ColorF(win.currentAccent.r, win.currentAccent.g, win.currentAccent.b, 0.45f) },
                { 1.0f, D2D1::ColorF(win.currentAccent.r, win.currentAccent.g, win.currentAccent.b, 0.0f) }
            };
            Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> pDS;
            win.pDCRT->CreateGradientStopCollection(ds, 3, &pDS);
            Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> dBrush;
            if (pDS) {
                win.pDCRT->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(cardRect.left, divY), D2D1::Point2F(cardRect.right, divY)), pDS.Get(), &dBrush);
                if (dBrush) win.pDCRT->DrawLine(D2D1::Point2F(cardRect.left + 8.0f, divY), D2D1::Point2F(cardRect.right - 8.0f, divY), dBrush.Get(), 1.0f);
            }
        }

        if (win.showCloseButton) {
            D2D1_RECT_F cb = closeBtnRect(win);
            float cx = (cb.left + cb.right) * 0.5f;
            float cy = (cb.top + cb.bottom) * 0.5f;
            float ch = win.closeHoverAnim;
            win.pDCRT->SetTransform(
                D2D1::Matrix3x2F::Rotation(ch * 90.0f, D2D1::Point2F(cx, cy)) *
                D2D1::Matrix3x2F::Scale(win.closeScaleSpring.value, win.closeScaleSpring.value, D2D1::Point2F(cx, cy)) *
                baseMat);
            drawBoxGlow(win, cb, 6.0f, ch, win.currentAccent);
            D2D1_ROUNDED_RECT crr = D2D1::RoundedRect(cb, 6.0f, 6.0f);
            win.pDCRT->FillRoundedRectangle(&crr, getBrush(win, D2D1::ColorF(win.currentAccent.r, win.currentAccent.g, win.currentAccent.b, 0.16f * ch)));
            win.pDCRT->DrawRoundedRectangle(&crr, getBrush(win, LerpColor(D2D1::ColorF(textCol.r, textCol.g, textCol.b, 0.2f), win.currentAccent, ch, 0.2f + 0.6f * ch)), 1.0f);
            auto* lb = getBrush(win, LerpColor(textCol, win.currentAccent, ch, 0.85f + 0.15f * ch));
            float p = 9.0f;
            win.pDCRT->DrawLine(D2D1::Point2F(cb.left + p, cb.top + p), D2D1::Point2F(cb.right - p, cb.bottom - p), lb, 1.8f, pRoundStroke_.Get());
            win.pDCRT->DrawLine(D2D1::Point2F(cb.right - p, cb.top + p), D2D1::Point2F(cb.left + p, cb.bottom - p), lb, 1.8f, pRoundStroke_.Get());
            win.pDCRT->SetTransform(baseMat);
        }
    }

    bool pushedContentClip = false;
    if (win.showHeader && win.maxScrollY > 0.5f) {
        win.pDCRT->PushAxisAlignedClip(D2D1::RectF(cardRect.left, contentTop, cardRect.right, cardRect.bottom), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        pushedContentClip = true;
    }
    for (auto& sp : win.widgets) {
        if (!sp) continue;
        if (!sp->hasExplicitRect && (sp->computedRect.bottom < cardRect.top - 24.0f || sp->computedRect.top > cardRect.bottom + 24.0f)) {
            continue;
        }
        drawWidget(win, *sp, baseMat, textCol, win.currentAccent, bgCol, dt);
    }
    if (pushedContentClip) {
        win.pDCRT->PopAxisAlignedClip();
    }

    if (win.maxScrollY > 1.0f && win.scrollbarAlpha > 0.01f) {
        float trackTop = win.showHeader ? (contentTop + 4.0f) : (cardRect.top + 8.0f);
        float trackBot = cardRect.bottom - 8.0f;
        float trackH = std::max(24.0f, trackBot - trackTop);
        float visRatio = std::clamp(win.currentH / std::max(win.contentH, 1.0f), 0.12f, 1.0f);
        float thumbH = std::max(24.0f, trackH * visRatio);
        float scrollRatio = std::clamp(win.scrollY / std::max(win.maxScrollY, 1.0f), 0.0f, 1.0f);
        float thumbY = trackTop + (trackH - thumbH) * scrollRatio;

        D2D1_ROUNDED_RECT sbTrack = D2D1::RoundedRect(
            D2D1::RectF(cardRect.right - 5.5f, trackTop, cardRect.right - 2.5f, trackBot), 1.5f, 1.5f);
        win.pDCRT->FillRoundedRectangle(&sbTrack, getBrush(win, D2D1::ColorF(textCol.r, textCol.g, textCol.b, 0.07f * win.scrollbarAlpha)));

        D2D1_ROUNDED_RECT sbThumb = D2D1::RoundedRect(
            D2D1::RectF(cardRect.right - 5.5f, thumbY, cardRect.right - 2.5f, thumbY + thumbH), 1.5f, 1.5f);
        if (isMultiAccentActive(win)) {
            Microsoft::WRL::ComPtr<ID2D1Brush> sbBrush;
            if (createMultiAccentBrush(win, win.scrollbarAlpha, sbBrush)) {
                win.pDCRT->FillRoundedRectangle(&sbThumb, sbBrush.Get());
            }
        }
        else {
            win.pDCRT->FillRoundedRectangle(&sbThumb, getBrush(win, D2D1::ColorF(win.currentAccent.r, win.currentAccent.g, win.currentAccent.b, win.scrollbarAlpha)));
        }
    }

    if (!win.particles.empty()) {
        for (auto it = win.particles.begin(); it != win.particles.end(); ) {
            it->life += dt;
            if (it->life >= it->maxLife) {
                it = win.particles.erase(it);
                continue;
            }
            it->prevX = it->x; it->prevY = it->y; it->prevAngle = it->angle;
            it->vy += 260.0f * dt;
            it->vx *= std::exp(-2.8f * dt);
            it->x += it->vx * dt;
            it->y += it->vy * dt;
            it->angle += it->rotSpeed * dt;
            float fade = 1.0f - (it->life / it->maxLife);
            drawNeonTriangle(win, it->x, it->y, it->size * (0.4f + 0.6f * fade), it->angle, fade * 1.4f, baseMat);
            ++it;
        }
    }

    if (pushedClip) {
        win.pDCRT->PopLayer();
    }

    if (win.accentBorder && isMultiAccentActive(win)) {
        Microsoft::WRL::ComPtr<ID2D1Brush> rimBrush;
        if (createMultiAccentBrush(win, 0.55f, rimBrush)) {
            win.pDCRT->DrawRoundedRectangle(&roundedCard, rimBrush.Get(), 1.0f);
        }
    }
    else {
        D2D1_COLOR_F rimCol = win.accentBorder
            ? D2D1::ColorF(win.currentAccent.r, win.currentAccent.g, win.currentAccent.b, 0.45f)
            : D2D1::ColorF(textCol.r, textCol.g, textCol.b, 0.12f + dm * 0.04f);
        win.pDCRT->DrawRoundedRectangle(&roundedCard, getBrush(win, rimCol), 1.0f);
    }

    HRESULT hr = win.pDCRT->EndDraw();
    if (FAILED(hr)) {
        win.cleanupSurface();
        win.needsRedraw = true;
        win.isAnimating = true;
        return true;
    }

    HDC hdcScreen = GetDC(nullptr);
    POINT ptWinPos = { static_cast<int>(std::round(win.curX.value)), static_cast<int>(std::round(win.curY.value)) };
    SIZE szWin = { renderW, renderH };
    POINT ptSrc = { 0, 0 };
    BYTE alphaByte = static_cast<BYTE>(std::clamp(win.winAlpha.value * 255.0f, 0.0f, 255.0f));
    BLENDFUNCTION blend = { AC_SRC_OVER, 0, alphaByte, AC_SRC_ALPHA };
    UpdateLayeredWindow(win.hwnd, hdcScreen, &ptWinPos, &szWin, win.hdcMem, &ptSrc, 0, &blend, ULW_ALPHA);
    ReleaseDC(nullptr, hdcScreen);

    return true;
}

void PiyoRenderer::emitEvent(uint64_t clientId, const Json& msg) {
    if (eventEmitter_) eventEmitter_(clientId, msg);
}

void PiyoRenderer::updateSliderFromCursor(GuiWindow& win, GuiWidget& w, int mx) {
    float pad = win.compact ? 2.0f : 4.0f;
    float barX = w.computedRect.left + pad;
    float barW = std::max(1.0f, (w.computedRect.right - w.computedRect.left) - pad * 2.0f);
    float norm = std::clamp((static_cast<float>(mx) - barX) / barW, 0.0f, 1.0f);
    float raw = w.minVal + norm * (w.maxVal - w.minVal);
    float stepped = std::round((raw - w.minVal) / w.step) * w.step + w.minVal;
    stepped = std::clamp(stepped, w.minVal, w.maxVal);

    if (std::abs(stepped - w.floatValue) > 0.0001f) {
        w.floatValue = stepped;
        win.needsRedraw = true;
        win.isAnimating = true;

        Json ev = Json::object();
        ev["type"] = "widget.change";
        ev["win"] = win.winId;
        ev["id"] = w.id;
        ev["value"] = (w.step >= 1.0f) ? Json((int)std::round(stepped)) : Json(stepped);
        emitEvent(win.ownerClientId, ev);
    }
}

void PiyoRenderer::updateHueFromCursor(GuiWindow& win, GuiWidget& w, int mx) {
    float barX = w.computedRect.left + 4.0f;
    float barW = std::max(1.0f, (w.computedRect.right - w.computedRect.left) - 8.0f);
    float norm = std::clamp((static_cast<float>(mx) - barX) / barW, 0.0f, 1.0f);
    float nextHue = norm * 359.5f;
    if (std::abs(nextHue - w.hue) > 0.25f) {
        w.hue = nextHue;
        float r = 1, g = 1, b = 1;
        HsvToRgb(w.hue, 0.75f, 1.0f, r, g, b);
        win.targetAccent = D2D1::ColorF(r, g, b, 1.0f);
        win.needsRedraw = true;
        win.isAnimating = true;

        Json ev = Json::object();
        ev["type"] = "widget.change";
        ev["win"] = win.winId;
        ev["id"] = w.id;
        ev["hue"] = w.hue;
        ev["r"] = (int)std::round(r * 255.0f);
        ev["g"] = (int)std::round(g * 255.0f);
        ev["b"] = (int)std::round(b * 255.0f);
        emitEvent(win.ownerClientId, ev);
    }
}

void PiyoRenderer::handleMouseMove(GuiWindow& win, int x, int y) {
    (void)y;
    if (!win.trackingMouse) {
        TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, win.hwnd, 0 };
        TrackMouseEvent(&tme);
        win.trackingMouse = true;
    }
    win.mouseInWindow = true;
    win.needsRedraw = true;
    win.isAnimating = true;

    if (win.isDraggingWin) {
        POINT scr{};
        GetCursorPos(&scr);
        win.curX.target = win.dragStartWinX + (scr.x - win.dragStartCursor.x);
        win.curY.target = win.dragStartWinY + (scr.y - win.dragStartCursor.y);
        return;
    }

    if (!win.activeDragWidgetId.empty()) {
        GuiWidget* w = win.findWidget(win.activeDragWidgetId);
        if (w) {
            if (w->type == WidgetType::Slider) updateSliderFromCursor(win, *w, x);
            else if (w->type == WidgetType::Hue) updateHueFromCursor(win, *w, x);
        }
    }
}

void PiyoRenderer::handleMouseLeave(GuiWindow& win) {
    win.trackingMouse = false;
    win.mouseInWindow = false;
    win.needsRedraw = true;
    win.isAnimating = true;
}

void PiyoRenderer::handleLButtonDown(GuiWindow& win, int x, int y) {
    SetCapture(win.hwnd);
    if (win.clickParticles) spawnClickParticles(win, (float)x, (float)y);
    win.needsRedraw = true;
    win.isAnimating = true;

    if (win.showHeader && win.showCloseButton && PtInRectF(closeBtnRect(win), (float)x, (float)y)) {
        ReleaseCapture();
        if (win.closeAction == "destroy") win.pendingDestroy = true;
        else win.visible = false;
        Json ev = Json::object();
        ev["type"] = "win.closed";
        ev["win"] = win.winId;
        emitEvent(win.ownerClientId, ev);
        return;
    }

    for (auto& sp : win.widgets) {
        if (sp && sp->type == WidgetType::Input) {
            sp->focused = false;
            sp->allSelected = false;
        }
    }

    float contentTop = win.showHeader ? (win.cardInset + (win.isGeneralSettingsWindow ? 64.0f : 50.0f)) : (win.cardInset + 2.0f);
    float contentBottom = win.currentH - win.cardInset - 2.0f;
    bool inContentY = ((float)y >= contentTop && (float)y <= contentBottom);

    for (int i = (int)win.widgets.size() - 1; i >= 0; --i) {
        auto& sp = win.widgets[(size_t)i];
        if (!sp || !sp->visible || !sp->enabled) continue;
        GuiWidget& w = *sp;
        if (!w.hasExplicitRect && !inContentY) continue;
        if (!PtInRectF(w.computedRect, (float)x, (float)y)) continue;

        switch (w.type) {
        case WidgetType::Toggle: {
            w.boolValue = !w.boolValue;
            Json ev = Json::object();
            ev["type"] = "widget.change";
            ev["win"] = win.winId;
            ev["id"] = w.id;
            ev["value"] = w.boolValue;
            emitEvent(win.ownerClientId, ev);
            return;
        }
        case WidgetType::Slider:
            win.activeDragWidgetId = w.id;
            updateSliderFromCursor(win, w, x);
            return;
        case WidgetType::Hue:
            win.activeDragWidgetId = w.id;
            updateHueFromCursor(win, w, x);
            return;
        case WidgetType::Button: {
            Json ev = Json::object();
            ev["type"] = "widget.click";
            ev["win"] = win.winId;
            ev["id"] = w.id;
            emitEvent(win.ownerClientId, ev);
            return;
        }
        case WidgetType::Dropdown: {
            float headerH = win.compact ? 28.0f : 32.0f;
            float headerBottom = w.computedRect.top + headerH;
            if ((float)y <= headerBottom) {
                w.expanded = !w.expanded;
                if (w.expanded && !w.options.empty() && win.layoutMode == "stack") {
                    float optStep = win.compact ? 28.0f : 26.0f;
                    float projectedBottom = headerBottom + optStep * (float)w.options.size() + 11.0f;
                    float overflow = projectedBottom - contentBottom;
                    if (overflow > 0.0f) {
                        win.targetScrollY = std::max(0.0f, win.targetScrollY + overflow);
                    }
                }
            }
            else if (w.expanded && !w.options.empty()) {
                float optStep = win.compact ? 28.0f : 26.0f;
                int idx = std::clamp(static_cast<int>(((float)y - headerBottom - 2.0f) / optStep), 0, (int)w.options.size() - 1);
                if (w.multiSelect) {
                    int nextMask = (idx == 0) ? 0 : (w.intValue ^ (1 << (idx - 1)));
                    if (nextMask != w.intValue) {
                        w.intValue = nextMask;
                        Json ev = Json::object();
                        ev["type"] = "widget.change";
                        ev["win"] = win.winId;
                        ev["id"] = w.id;
                        ev["value"] = nextMask;
                        ev["label"] = WideToUtf8(w.options[(size_t)idx]);
                        emitEvent(win.ownerClientId, ev);
                    }
                }
                else if (idx != w.intValue) {
                    w.intValue = idx;
                    Json ev = Json::object();
                    ev["type"] = "widget.change";
                    ev["win"] = win.winId;
                    ev["id"] = w.id;
                    ev["value"] = idx;
                    ev["label"] = WideToUtf8(w.options[(size_t)idx]);
                    emitEvent(win.ownerClientId, ev);
                }
            }
            return;
        }
        case WidgetType::Tabs: {
            if (!w.options.empty()) {
                float tabW = (w.computedRect.right - w.computedRect.left) / (float)w.options.size();
                int idx = std::clamp(static_cast<int>(((float)x - w.computedRect.left) / tabW), 0, (int)w.options.size() - 1);
                if (idx != w.intValue) {
                    w.intValue = idx;
                    Json ev = Json::object();
                    ev["type"] = "widget.change";
                    ev["win"] = win.winId;
                    ev["id"] = w.id;
                    ev["value"] = idx;
                    emitEvent(win.ownerClientId, ev);
                }
            }
            return;
        }
        case WidgetType::Input: {
            w.focused = true;
            SetForegroundWindow(win.hwnd);
            SetFocus(win.hwnd);
            return;
        }
        case WidgetType::List: {
            int idx = static_cast<int>(((float)y - w.computedRect.top - 4.0f + w.scrollOffset) / w.listRowHeight);
            if (idx >= 0 && idx < (int)w.listItems.size()) {
                w.selectedIndex = idx;
                Json ev = Json::object();
                ev["type"] = "widget.change";
                ev["win"] = win.winId;
                ev["id"] = w.id;
                ev["value"] = idx;
                ev["itemId"] = w.listItems[(size_t)idx].id;
                emitEvent(win.ownerClientId, ev);
            }
            return;
        }
        default:
            break;
        }
    }

    if (win.draggable) {
        win.isDraggingWin = true;
        GetCursorPos(&win.dragStartCursor);
        win.dragStartWinX = win.curX.target;
        win.dragStartWinY = win.curY.target;
    }
}

void PiyoRenderer::handleLButtonDblClk(GuiWindow& win, int x, int y) {
    for (int i = (int)win.widgets.size() - 1; i >= 0; --i) {
        auto& sp = win.widgets[(size_t)i];
        if (!sp || !sp->visible || !sp->enabled || sp->type != WidgetType::List) continue;
        if (!PtInRectF(sp->computedRect, (float)x, (float)y)) continue;
        int idx = static_cast<int>(((float)y - sp->computedRect.top - 4.0f + sp->scrollOffset) / sp->listRowHeight);
        if (idx >= 0 && idx < (int)sp->listItems.size()) {
            Json ev = Json::object();
            ev["type"] = "widget.activate";
            ev["win"] = win.winId;
            ev["id"] = sp->id;
            ev["value"] = idx;
            ev["itemId"] = sp->listItems[(size_t)idx].id;
            emitEvent(win.ownerClientId, ev);
        }
        return;
    }

    handleLButtonDown(win, x, y);
}

void PiyoRenderer::handleLButtonUp(GuiWindow& win, int x, int y) {
    (void)x; (void)y;
    ReleaseCapture();
    if (win.isDraggingWin) {
        win.isDraggingWin = false;
        Json ev = Json::object();
        ev["type"] = "win.moved";
        ev["win"] = win.winId;
        ev["x"] = (int)std::round(win.curX.target);
        ev["y"] = (int)std::round(win.curY.target);
        emitEvent(win.ownerClientId, ev);
    }
    win.activeDragWidgetId.clear();
}

void PiyoRenderer::handleRButtonUp(GuiWindow& win, int x, int y) {
    POINT pt = { x, y };
    ClientToScreen(win.hwnd, &pt);
    Json ev = Json::object();
    ev["type"] = "win.rightClick";
    ev["win"] = win.winId;
    ev["x"] = x;
    ev["y"] = y;
    ev["screenX"] = (int)pt.x;
    ev["screenY"] = (int)pt.y;
    emitEvent(win.ownerClientId, ev);
}

void PiyoRenderer::handleMouseWheel(GuiWindow& win, int delta, int x, int y) {
    auto now = std::chrono::steady_clock::now();
    bool inMenuScrollLock = false;
    if (win.hasMenuScrollLock) {
        float sinceLock = std::chrono::duration<float>(now - win.lastMenuScrollTime).count();
        if (sinceLock < 0.50f) {
            inMenuScrollLock = true;
        }
        else {
            win.hasMenuScrollLock = false;
        }
    }

    auto scrollMenu = [&]() {
        if (win.maxScrollY <= 0.5f) return false;
        float gapSec = win.hasMenuScrollLock
            ? std::chrono::duration<float>(now - win.lastMenuScrollTime).count()
            : 1.0f;
        float stepPx = (gapSec < 0.14f) ? 46.0f : 38.0f;
        win.targetScrollY = std::clamp(win.targetScrollY - (delta / 120.0f) * stepPx, 0.0f, win.maxScrollY);
        win.lastMenuScrollTime = now;
        win.hasMenuScrollLock = true;
        win.needsRedraw = true;
        win.isAnimating = true;
        return true;
    };

    if (inMenuScrollLock && scrollMenu()) {
        return;
    }

    float contentTop = win.showHeader ? (win.cardInset + (win.isGeneralSettingsWindow ? 64.0f : 50.0f)) : (win.cardInset + 2.0f);
    float contentBottom = win.currentH - win.cardInset - 2.0f;
    bool inContentY = ((float)y >= contentTop && (float)y <= contentBottom);

    int steps = delta / WHEEL_DELTA;
    for (int i = (int)win.widgets.size() - 1; i >= 0; --i) {
        auto& sp = win.widgets[(size_t)i];
        if (!sp || !sp->visible || !sp->enabled) continue;
        if (!sp->hasExplicitRect && !inContentY) continue;
        if (!PtInRectF(sp->computedRect, (float)x, (float)y)) continue;

        if (sp->type == WidgetType::List) {
            sp->targetScrollOffset -= (delta / 120.0f) * sp->listRowHeight * 1.8f;
            win.needsRedraw = true;
            win.isAnimating = true;
            return;
        }
        if (sp->type == WidgetType::Slider) {
            if (steps != 0) {
                float nextVal = std::clamp(sp->floatValue + static_cast<float>(steps) * sp->step, sp->minVal, sp->maxVal);
                if (std::abs(nextVal - sp->floatValue) > 0.0001f) {
                    sp->floatValue = nextVal;
                    win.needsRedraw = true;
                    win.isAnimating = true;
                    Json ev = Json::object();
                    ev["type"] = "widget.change";
                    ev["win"] = win.winId;
                    ev["id"] = sp->id;
                    ev["value"] = (sp->step >= 1.0f) ? Json((int)std::round(nextVal)) : Json(nextVal);
                    emitEvent(win.ownerClientId, ev);
                }
            }
            return;
        }
        if (sp->type == WidgetType::Hue) {
            if (steps != 0) {
                float nextHue = std::clamp(sp->hue + static_cast<float>(steps) * 2.0f, 0.0f, 359.5f);
                if (std::abs(nextHue - sp->hue) > 0.1f) {
                    sp->hue = nextHue;
                    float r = 1, g = 1, b = 1;
                    HsvToRgb(sp->hue, 0.78f, 1.0f, r, g, b);
                    win.targetAccent = D2D1::ColorF(r, g, b, 1.0f);
                    win.needsRedraw = true;
                    win.isAnimating = true;
                    Json ev = Json::object();
                    ev["type"] = "widget.change";
                    ev["win"] = win.winId;
                    ev["id"] = sp->id;
                    ev["hue"] = sp->hue;
                    ev["r"] = (int)std::round(r * 255.0f);
                    ev["g"] = (int)std::round(g * 255.0f);
                    ev["b"] = (int)std::round(b * 255.0f);
                    emitEvent(win.ownerClientId, ev);
                }
            }
            return;
        }
    }

    scrollMenu();
}

void PiyoRenderer::handleActivate(GuiWindow& win, bool active) {
    if (!active && win.closeOnBlur && win.visible && !win.pendingDestroy) {
        if (win.closeAction == "destroy") win.pendingDestroy = true;
        else win.visible = false;
        win.needsRedraw = true;
        win.isAnimating = true;
        Json ev = Json::object();
        ev["type"] = "win.closed";
        ev["win"] = win.winId;
        emitEvent(win.ownerClientId, ev);
    }
}

void PiyoRenderer::handleChar(GuiWindow& win, wchar_t ch) {
    for (auto& sp : win.widgets) {
        if (!sp || sp->type != WidgetType::Input || !sp->focused) continue;
        GuiWidget& w = *sp;
        if (ch == L'\r' || ch == L'\n') {
            Json ev = Json::object();
            ev["type"] = "widget.submit";
            ev["win"] = win.winId;
            ev["id"] = w.id;
            ev["value"] = WideToUtf8(w.textValue);
            emitEvent(win.ownerClientId, ev);
            return;
        }
        if (ch == L'\b') {
            if (w.allSelected) { w.textValue.clear(); w.allSelected = false; }
            else if (!w.textValue.empty()) w.textValue.pop_back();
        }
        else if (ch >= 32) {
            if (w.allSelected) { w.textValue.clear(); w.allSelected = false; }
            w.textValue.push_back(ch);
        }
        else {
            return;
        }
        win.needsRedraw = true;
        win.isAnimating = true;
        Json ev = Json::object();
        ev["type"] = "widget.change";
        ev["win"] = win.winId;
        ev["id"] = w.id;
        ev["value"] = WideToUtf8(w.textValue);
        emitEvent(win.ownerClientId, ev);
        return;
    }
}

void PiyoRenderer::handleKeyDown(GuiWindow& win, WPARAM vk) {
    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    for (auto& sp : win.widgets) {
        if (!sp || sp->type != WidgetType::Input || !sp->focused) continue;
        GuiWidget& w = *sp;
        if (ctrl && vk == 'A') {
            w.allSelected = true;
            win.needsRedraw = true;
        }
        else if (ctrl && vk == 'V') {
            if (OpenClipboard(win.hwnd)) {
                HANDLE hData = GetClipboardData(CF_UNICODETEXT);
                if (hData) {
                    const wchar_t* psz = static_cast<const wchar_t*>(GlobalLock(hData));
                    if (psz) {
                        if (w.allSelected) { w.textValue.clear(); w.allSelected = false; }
                        for (const wchar_t* p = psz; *p; ++p) {
                            if (*p >= 32) w.textValue.push_back(*p);
                        }
                        GlobalUnlock(hData);
                        win.needsRedraw = true;
                        Json ev = Json::object();
                        ev["type"] = "widget.change";
                        ev["win"] = win.winId;
                        ev["id"] = w.id;
                        ev["value"] = WideToUtf8(w.textValue);
                        emitEvent(win.ownerClientId, ev);
                    }
                }
                CloseClipboard();
            }
        }
        return;
    }
}

std::shared_ptr<DecodedImageData> PiyoRenderer::decodeWicSource(IWICBitmapSource* source) {
    if (!pWICFactory_ || !source) return nullptr;
    Microsoft::WRL::ComPtr<IWICFormatConverter> conv;
    if (FAILED(pWICFactory_->CreateFormatConverter(&conv))) return nullptr;
    if (FAILED(conv->Initialize(source, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
        return nullptr;
    }
    UINT w = 0, h = 0;
    if (FAILED(conv->GetSize(&w, &h)) || w == 0 || h == 0) return nullptr;

    auto out = std::make_shared<DecodedImageData>();
    out->width = w;
    out->height = h;
    out->bgra.resize(static_cast<size_t>(w) * h * 4);
    if (FAILED(conv->CopyPixels(nullptr, w * 4, static_cast<UINT>(out->bgra.size()), out->bgra.data()))) {
        return nullptr;
    }
    extractAccentColor(*out);
    return out;
}

std::shared_ptr<DecodedImageData> PiyoRenderer::loadImageFromFileOffThread(const std::wstring& path) {
    if (path.empty()) return nullptr;
    Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) || !factory) {
        return nullptr;
    }
    Microsoft::WRL::ComPtr<IWICBitmapDecoder> dec;
    if (FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &dec))) return nullptr;
    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(dec->GetFrame(0, &frame))) return nullptr;
    Microsoft::WRL::ComPtr<IWICFormatConverter> conv;
    if (FAILED(factory->CreateFormatConverter(&conv))) return nullptr;
    if (FAILED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) return nullptr;
    UINT w = 0, h = 0;
    if (FAILED(conv->GetSize(&w, &h)) || w == 0 || h == 0) return nullptr;
    auto out = std::make_shared<DecodedImageData>();
    out->width = w; out->height = h;
    out->bgra.resize(static_cast<size_t>(w) * h * 4);
    if (FAILED(conv->CopyPixels(nullptr, w * 4, static_cast<UINT>(out->bgra.size()), out->bgra.data()))) return nullptr;
    extractAccentColor(*out);
    return out;
}

std::shared_ptr<DecodedImageData> PiyoRenderer::loadImageFromBytesOffThread(const uint8_t* data, size_t size) {
    if (!data || size == 0) return nullptr;
    Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) || !factory) {
        return nullptr;
    }
    Microsoft::WRL::ComPtr<IWICStream> stream;
    if (FAILED(factory->CreateStream(&stream))) return nullptr;
    if (FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(data), static_cast<DWORD>(size)))) return nullptr;
    Microsoft::WRL::ComPtr<IWICBitmapDecoder> dec;
    if (FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &dec))) return nullptr;
    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(dec->GetFrame(0, &frame))) return nullptr;
    Microsoft::WRL::ComPtr<IWICFormatConverter> conv;
    if (FAILED(factory->CreateFormatConverter(&conv))) return nullptr;
    if (FAILED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) return nullptr;
    UINT w = 0, h = 0;
    if (FAILED(conv->GetSize(&w, &h)) || w == 0 || h == 0) return nullptr;
    auto out = std::make_shared<DecodedImageData>();
    out->width = w; out->height = h;
    out->bgra.resize(static_cast<size_t>(w) * h * 4);
    if (FAILED(conv->CopyPixels(nullptr, w * 4, static_cast<UINT>(out->bgra.size()), out->bgra.data()))) return nullptr;
    extractAccentColor(*out);
    return out;
}

std::shared_ptr<DecodedImageData> PiyoRenderer::loadImageFromFile(const std::wstring& path) {
    if (!pWICFactory_ || path.empty()) return nullptr;
    Microsoft::WRL::ComPtr<IWICBitmapDecoder> dec;
    if (FAILED(pWICFactory_->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &dec))) {
        return nullptr;
    }
    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(dec->GetFrame(0, &frame))) return nullptr;
    return decodeWicSource(frame.Get());
}

std::shared_ptr<DecodedImageData> PiyoRenderer::loadImageFromBytes(const uint8_t* data, size_t size) {
    if (!pWICFactory_ || !data || size == 0) return nullptr;
    Microsoft::WRL::ComPtr<IWICStream> stream;
    if (FAILED(pWICFactory_->CreateStream(&stream))) return nullptr;
    if (FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(data), static_cast<DWORD>(size)))) return nullptr;
    Microsoft::WRL::ComPtr<IWICBitmapDecoder> dec;
    if (FAILED(pWICFactory_->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &dec))) return nullptr;
    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(dec->GetFrame(0, &frame))) return nullptr;
    return decodeWicSource(frame.Get());
}

void PiyoRenderer::extractAccentColor(DecodedImageData& img) {
    if (img.width == 0 || img.height == 0 || img.bgra.empty()) return;
    double sumR = 0, sumG = 0, sumB = 0, weightSum = 0;
    double totalBright = 0;
    size_t brightCount = 0;
    UINT stepX = std::max(1u, img.width / 40);
    UINT stepY = std::max(1u, img.height / 40);

    for (UINT y = 0; y < img.height; y += stepY) {
        for (UINT x = 0; x < img.width; x += stepX) {
            size_t idx = (static_cast<size_t>(y) * img.width + x) * 4;
            float b = img.bgra[idx + 0] / 255.0f;
            float g = img.bgra[idx + 1] / 255.0f;
            float r = img.bgra[idx + 2] / 255.0f;
            float a = img.bgra[idx + 3] / 255.0f;
            if (a < 0.2f) continue;
            float maxC = std::max({ r, g, b });
            float minC = std::min({ r, g, b });
            float sat = (maxC > 0.001f) ? ((maxC - minC) / maxC) : 0.0f;
            float lum = 0.299f * r + 0.587f * g + 0.114f * b;
            totalBright += lum;
            ++brightCount;

            double w = 0.1 + sat * sat * 4.0 * (1.0 - std::abs(lum - 0.55f));
            sumR += r * w;
            sumG += g * w;
            sumB += b * w;
            weightSum += w;
        }
    }

    if (brightCount > 0) img.brightness = static_cast<float>(totalBright / brightCount);
    if (weightSum > 0.001) {
        float ar = static_cast<float>(sumR / weightSum);
        float ag = static_cast<float>(sumG / weightSum);
        float ab = static_cast<float>(sumB / weightSum);

        float maxC = std::max({ ar, ag, ab, 0.01f });
        if (maxC < 0.72f) {
            float boost = 0.72f / maxC;
            ar = std::min(1.0f, ar * boost);
            ag = std::min(1.0f, ag * boost);
            ab = std::min(1.0f, ab * boost);
        }
        img.accentR = static_cast<BYTE>(std::clamp(ar * 255.0f, 0.0f, 255.0f));
        img.accentG = static_cast<BYTE>(std::clamp(ag * 255.0f, 0.0f, 255.0f));
        img.accentB = static_cast<BYTE>(std::clamp(ab * 255.0f, 0.0f, 255.0f));
    }
}

}
