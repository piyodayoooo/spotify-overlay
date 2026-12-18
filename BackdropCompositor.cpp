#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "BackdropCompositor.h"

#include <windows.h>
#include <dwmapi.h>
#include <shobjidl.h>
#include <wincodec.h>
#include <unknwn.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <d2d1_1.h>
#include <d2d1effects.h>
#include <DispatcherQueue.h>
#include <windows.ui.composition.interop.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>

#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Numerics.h>
#include <winrt/Windows.Graphics.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/Windows.UI.Composition.Desktop.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "windowsapp.lib")

namespace BackdropCompositor {

namespace {

namespace WUC = winrt::Windows::UI::Composition;
namespace WUCD = winrt::Windows::UI::Composition::Desktop;
namespace WGD = winrt::Windows::Graphics::DirectX;
namespace WGD3 = winrt::Windows::Graphics::DirectX::Direct3D11;
namespace WGC = winrt::Windows::Graphics::Capture;
namespace WF = winrt::Windows::Foundation;
namespace WFN = winrt::Windows::Foundation::Numerics;

inline bool MonitorBoundsForHandle(HMONITOR mon, RECT* bounds) {
    MONITORINFO info{ sizeof(info) };
    if (!bounds || !mon || !GetMonitorInfoW(mon, &info)) return false;
    *bounds = info.rcMonitor;
    return true;
}

struct GpuWindowSource {
    HWND target = nullptr;
    WGC::Direct3D11CaptureFramePool pool{ nullptr };
    WGC::GraphicsCaptureSession session{ nullptr };
    std::shared_ptr<winrt::handle> arrival;
    winrt::event_token arrivalToken{};
    winrt::Windows::Graphics::SizeInt32 lastPoolSize{ 0, 0 };

    winrt::com_ptr<ID3D11Texture2D> lastTex;
    winrt::com_ptr<ID2D1Bitmap1> lastBmpOpaque;
    winrt::com_ptr<ID2D1Bitmap1> lastBmpPremul;
    UINT texW = 0, texH = 0;
    bool hasFrame = false;
    std::chrono::steady_clock::time_point lastUsed = std::chrono::steady_clock::now();

    ~GpuWindowSource() {
        try {
            if (pool && arrivalToken.value) pool.FrameArrived(arrivalToken);
            if (session) session.Close();
            if (pool) pool.Close();
        }
        catch (...) {}
    }

    bool Init(HWND hwndTarget, WGD3::IDirect3DDevice const& gpuDev) {
        if (!hwndTarget || !IsWindow(hwndTarget) || !gpuDev) return false;
        try {
            if (!WGC::GraphicsCaptureSession::IsSupported()) return false;
            target = hwndTarget;
            auto factory = winrt::get_activation_factory<WGC::GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
            WGC::GraphicsCaptureItem item{ nullptr };
            if (FAILED(factory->CreateForWindow(target, winrt::guid_of<WGC::GraphicsCaptureItem>(), winrt::put_abi(item))) || !item) {
                return false;
            }
            auto sz = item.Size();
            if (sz.Width <= 0 || sz.Height <= 0) return false;
            lastPoolSize = sz;

            pool = WGC::Direct3D11CaptureFramePool::CreateFreeThreaded(
                gpuDev, WGD::DirectXPixelFormat::B8G8R8A8UIntNormalized, 1, sz);
            session = pool.CreateCaptureSession(item);
            try { session.IsBorderRequired(false); } catch (...) { return false; }
            try { session.IsCursorCaptureEnabled(false); } catch (...) {}

            arrival = std::make_shared<winrt::handle>(CreateEventW(nullptr, FALSE, FALSE, nullptr));
            if (!*arrival) return false;
            arrivalToken = pool.FrameArrived([sig = arrival](auto const&, auto const&) {
                SetEvent(sig->get());
            });
            session.StartCapture();
            lastUsed = std::chrono::steady_clock::now();
            return true;
        }
        catch (...) {
            return false;
        }
    }

    bool UpdateGpuTexture(ID3D11Device* d3dDev, ID3D11DeviceContext* d3dCtx, ID2D1DeviceContext* bgDC, WGD3::IDirect3DDevice const& gpuDev) {
        lastUsed = std::chrono::steady_clock::now();
        try {
            auto frame = pool.TryGetNextFrame();
            if (!frame && !hasFrame) {
                DWORD st = WaitForSingleObject(arrival->get(), 4);
                if (st == WAIT_OBJECT_0) frame = pool.TryGetNextFrame();
            }
            if (!frame) return hasFrame;

            while (auto newer = pool.TryGetNextFrame()) {
                frame.Close();
                frame = std::move(newer);
            }

            auto contentSz = frame.ContentSize();
            if (contentSz.Width > 0 && contentSz.Height > 0 &&
                (contentSz.Width != lastPoolSize.Width || contentSz.Height != lastPoolSize.Height)) {
                lastPoolSize = contentSz;
                pool.Recreate(gpuDev, WGD::DirectXPixelFormat::B8G8R8A8UIntNormalized, 1, contentSz);
            }

            auto access = frame.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
            winrt::com_ptr<ID3D11Texture2D> srcTex;
            if (FAILED(access->GetInterface(__uuidof(ID3D11Texture2D), srcTex.put_void())) || !srcTex) {
                frame.Close();
                return hasFrame;
            }

            D3D11_TEXTURE2D_DESC desc{};
            srcTex->GetDesc(&desc);
            if (desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM || desc.Width == 0 || desc.Height == 0) {
                frame.Close();
                return false;
            }

            if (!lastTex || texW != desc.Width || texH != desc.Height) {
                lastTex = nullptr;
                lastBmpOpaque = nullptr;
                lastBmpPremul = nullptr;
                D3D11_TEXTURE2D_DESC td{};
                td.Width = desc.Width;
                td.Height = desc.Height;
                td.MipLevels = 1;
                td.ArraySize = 1;
                td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
                td.SampleDesc.Count = 1;
                td.Usage = D3D11_USAGE_DEFAULT;
                td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                if (FAILED(d3dDev->CreateTexture2D(&td, nullptr, lastTex.put())) || !lastTex) {
                    frame.Close();
                    return false;
                }
                texW = desc.Width;
                texH = desc.Height;

                winrt::com_ptr<IDXGISurface> dxgiSurf;
                if (SUCCEEDED(lastTex->QueryInterface(IID_PPV_ARGS(dxgiSurf.put()))) && dxgiSurf) {
                    D2D1_BITMAP_PROPERTIES1 bpOpaque = D2D1::BitmapProperties1(
                        D2D1_BITMAP_OPTIONS_NONE,
                        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
                        96.0f, 96.0f);
                    bgDC->CreateBitmapFromDxgiSurface(dxgiSurf.get(), &bpOpaque, lastBmpOpaque.put());

                    D2D1_BITMAP_PROPERTIES1 bpPremul = D2D1::BitmapProperties1(
                        D2D1_BITMAP_OPTIONS_NONE,
                        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
                        96.0f, 96.0f);
                    bgDC->CreateBitmapFromDxgiSurface(dxgiSurf.get(), &bpPremul, lastBmpPremul.put());
                }
            }

            d3dCtx->CopyResource(lastTex.get(), srcTex.get());
            frame.Close();
            hasFrame = (lastBmpOpaque != nullptr);
            return hasFrame;
        }
        catch (...) {
            return false;
        }
    }

    void GetLiveOrigin(int& originX, int& originY) const {
        RECT rawRect{};
        bool hasRaw = GetWindowRect(target, &rawRect) != FALSE;
        RECT extRect{};
        bool hasExt = SUCCEEDED(DwmGetWindowAttribute(target, DWMWA_EXTENDED_FRAME_BOUNDS, &extRect, sizeof(extRect)));
        originX = hasRaw ? rawRect.left : (hasExt ? extRect.left : 0);
        originY = hasRaw ? rawRect.top : (hasExt ? extRect.top : 0);
        if (hasExt && hasRaw) {
            int extW = extRect.right - extRect.left;
            int extH = extRect.bottom - extRect.top;
            int rawW = rawRect.right - rawRect.left;
            int rawH = rawRect.bottom - rawRect.top;
            int errExt = std::abs(extW - static_cast<int>(texW)) + std::abs(extH - static_cast<int>(texH));
            int errRaw = std::abs(rawW - static_cast<int>(texW)) + std::abs(rawH - static_cast<int>(texH));
            if (errExt <= errRaw) {
                originX = extRect.left;
                originY = extRect.top;
            }
        }
    }
};

struct GpuWallpaperCache {
    HMONITOR mon = nullptr;
    RECT bounds{};
    std::wstring path;
    DESKTOP_WALLPAPER_POSITION pos = DWPOS_FILL;
    COLORREF bgColor = RGB(20, 20, 26);
    int w = 0, h = 0;
    winrt::com_ptr<ID2D1Bitmap1> gpuBmp;
    std::chrono::steady_clock::time_point lastCheck = std::chrono::steady_clock::now() - std::chrono::seconds(60);

    void ResetGpu() {
        gpuBmp = nullptr;
        mon = nullptr;
        w = 0; h = 0;
        lastCheck = std::chrono::steady_clock::now() - std::chrono::seconds(60);
    }

    bool Ensure(HMONITOR targetMon, ID2D1DeviceContext* bgDC) {
        if (!targetMon || !bgDC) return false;
        RECT curBounds{};
        if (!MonitorBoundsForHandle(targetMon, &curBounds)) return false;
        int mw = curBounds.right - curBounds.left;
        int mh = curBounds.bottom - curBounds.top;
        if (mw <= 0 || mh <= 0) return false;

        auto now = std::chrono::steady_clock::now();
        if (mon == targetMon && w == mw && h == mh && gpuBmp &&
            std::chrono::duration_cast<std::chrono::seconds>(now - lastCheck).count() < 5) {
            return true;
        }
        lastCheck = now;

        std::wstring newPath;
        DESKTOP_WALLPAPER_POSITION newPos = DWPOS_FILL;
        COLORREF newBg = RGB(20, 20, 26);

        winrt::com_ptr<IDesktopWallpaper> dw;
        if (SUCCEEDED(CoCreateInstance(__uuidof(DesktopWallpaper), nullptr, CLSCTX_ALL, __uuidof(IDesktopWallpaper), dw.put_void())) && dw) {
            dw->GetPosition(&newPos);
            dw->GetBackgroundColor(&newBg);
            UINT count = 0;
            if (SUCCEEDED(dw->GetMonitorDevicePathCount(&count))) {
                for (UINT i = 0; i < count; ++i) {
                    LPWSTR monId = nullptr;
                    if (SUCCEEDED(dw->GetMonitorDevicePathAt(i, &monId)) && monId) {
                        RECT mr{};
                        if (SUCCEEDED(dw->GetMonitorRECT(monId, &mr)) &&
                            mr.left == curBounds.left && mr.top == curBounds.top &&
                            mr.right == curBounds.right && mr.bottom == curBounds.bottom) {
                            LPWSTR wp = nullptr;
                            if (SUCCEEDED(dw->GetWallpaper(monId, &wp)) && wp) {
                                newPath = wp;
                                CoTaskMemFree(wp);
                            }
                            CoTaskMemFree(monId);
                            break;
                        }
                        CoTaskMemFree(monId);
                    }
                }
            }
        }
        if (newPath.empty()) {
            wchar_t wpBuf[MAX_PATH]{};
            if (SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, wpBuf, 0) && wpBuf[0] != L'\0') {
                newPath = wpBuf;
            }
        }

        if (mon == targetMon && w == mw && h == mh && gpuBmp &&
            path == newPath && pos == newPos && bgColor == newBg) {
            return true;
        }

        mon = targetMon;
        bounds = curBounds;
        w = mw;
        h = mh;
        path = newPath;
        pos = newPos;
        bgColor = newBg;

        std::vector<uint8_t> bgra(static_cast<size_t>(mw) * static_cast<size_t>(mh) * 4);
        uint8_t br = GetRValue(bgColor), bg = GetGValue(bgColor), bb = GetBValue(bgColor);
        for (size_t i = 0; i < static_cast<size_t>(mw) * static_cast<size_t>(mh); ++i) {
            bgra[i * 4 + 0] = bb;
            bgra[i * 4 + 1] = bg;
            bgra[i * 4 + 2] = br;
            bgra[i * 4 + 3] = 255;
        }

        if (!path.empty()) {
            try {
                winrt::com_ptr<IWICImagingFactory> wic;
                if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.put()))) && wic) {
                    winrt::com_ptr<IWICBitmapDecoder> dec;
                    if (SUCCEEDED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, dec.put())) && dec) {
                        winrt::com_ptr<IWICBitmapFrameDecode> frame;
                        if (SUCCEEDED(dec->GetFrame(0, frame.put())) && frame) {
                            UINT iw = 0, ih = 0;
                            frame->GetSize(&iw, &ih);
                            if (iw > 0 && ih > 0) {
                                double sx = double(mw) / double(iw);
                                double sy = double(mh) / double(ih);
                                int drawW = mw, drawH = mh;
                                if (pos == DWPOS_FILL || pos == DWPOS_SPAN) {
                                    double s = std::max(sx, sy);
                                    drawW = std::max(1, int(std::round(iw * s)));
                                    drawH = std::max(1, int(std::round(ih * s)));
                                }
                                else if (pos == DWPOS_FIT) {
                                    double s = std::min(sx, sy);
                                    drawW = std::max(1, int(std::round(iw * s)));
                                    drawH = std::max(1, int(std::round(ih * s)));
                                }
                                else if (pos == DWPOS_CENTER || pos == DWPOS_TILE) {
                                    drawW = int(iw);
                                    drawH = int(ih);
                                }
                                winrt::com_ptr<IWICBitmapScaler> scaler;
                                wic->CreateBitmapScaler(scaler.put());
                                scaler->Initialize(frame.get(), UINT(drawW), UINT(drawH), WICBitmapInterpolationModeFant);

                                winrt::com_ptr<IWICFormatConverter> conv;
                                wic->CreateFormatConverter(conv.put());
                                conv->Initialize(scaler.get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);

                                std::vector<uint8_t> scaled(static_cast<size_t>(drawW) * static_cast<size_t>(drawH) * 4);
                                if (SUCCEEDED(conv->CopyPixels(nullptr, UINT(drawW * 4), UINT(scaled.size()), scaled.data()))) {
                                    if (pos == DWPOS_TILE) {
                                        for (int y = 0; y < mh; ++y) {
                                            int syi = y % drawH;
                                            uint8_t* dstRow = bgra.data() + static_cast<size_t>(y) * mw * 4;
                                            const uint8_t* srcRow = scaled.data() + static_cast<size_t>(syi) * drawW * 4;
                                            for (int x = 0; x < mw; ++x) std::memcpy(dstRow + static_cast<size_t>(x) * 4, srcRow + static_cast<size_t>(x % drawW) * 4, 4);
                                        }
                                    }
                                    else {
                                        int offX = (mw - drawW) / 2;
                                        int offY = (mh - drawH) / 2;
                                        for (int y = 0; y < mh; ++y) {
                                            int syi = y - offY;
                                            if (syi < 0 || syi >= drawH) continue;
                                            int x0 = std::max(0, offX);
                                            int x1 = std::min(mw, offX + drawW);
                                            int cw = x1 - x0;
                                            if (cw <= 0) continue;
                                            std::memcpy(
                                                bgra.data() + (static_cast<size_t>(y) * mw + x0) * 4,
                                                scaled.data() + (static_cast<size_t>(syi) * drawW + (x0 - offX)) * 4,
                                                static_cast<size_t>(cw) * 4);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            catch (...) {}
        }

        gpuBmp = nullptr;
        D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_NONE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
            96.0f, 96.0f);
        HRESULT hr = bgDC->CreateBitmap(D2D1::SizeU(UINT32(mw), UINT32(mh)), bgra.data(), UINT32(mw * 4), &bp, gpuBmp.put());
        return SUCCEEDED(hr) && gpuBmp != nullptr;
    }
};

struct HitWindowInfo {
    HWND hwnd = nullptr;
    bool isLayered = false;
};

struct State {
    bool active = false;
    HWND hwnd = nullptr;

    HMODULE hCoreMessaging = nullptr;
    winrt::Windows::System::DispatcherQueueController dqController{ nullptr };

    WUC::Compositor compositor{ nullptr };
    WUCD::DesktopWindowTarget target{ nullptr };
    WUC::ContainerVisual rootVisual{ nullptr };

    WUC::SpriteVisual contentVisual{ nullptr };
    WUC::CompositionGraphicsDevice gfxDevice{ nullptr };
    WUC::CompositionDrawingSurface drawingSurface{ nullptr };
    WUC::CompositionSurfaceBrush surfaceBrush{ nullptr };

    winrt::com_ptr<ID3D11Device> d3dDevice;
    winrt::com_ptr<ID3D11DeviceContext> d3dCtx;
    WGD3::IDirect3DDevice wgcGpuDevice{ nullptr };
    winrt::com_ptr<ID2D1Factory1> d2dFactory;
    winrt::com_ptr<ID2D1Device> d2dDevice;
    winrt::com_ptr<ID2D1DeviceContext> bgDC;

    winrt::com_ptr<ID3D11Texture2D> bgTex;
    winrt::com_ptr<ID2D1Bitmap1> bgTargetBmp;
    int bgW = 0, bgH = 0;

    winrt::com_ptr<ID2D1Bitmap> uploadBmp;
    int surfaceW = 0, surfaceH = 0;
    int bmpW = 0, bmpH = 0;

    ID2D1DeviceContext* blurEffectOwnerDC = nullptr;
    winrt::com_ptr<ID2D1Effect> blurEffect;

    std::vector<std::unique_ptr<GpuWindowSource>> winPool;
    std::unordered_map<HWND, std::chrono::steady_clock::time_point> failedWinUntil;
    GpuWallpaperCache wpCache;

    std::vector<HitWindowInfo> cachedHits;
    bool cachedFullyCovered = false;
    RECT cachedCapRect{};
    HWND cachedFg = nullptr;
    std::chrono::steady_clock::time_point lastWalk = std::chrono::steady_clock::now() - std::chrono::seconds(10);
};

State g_st;

void ClearGpuCapturePool() {
    g_st.winPool.clear();
    g_st.failedWinUntil.clear();
    g_st.bgTargetBmp = nullptr;
    g_st.bgTex = nullptr;
    g_st.bgW = 0;
    g_st.bgH = 0;
    g_st.blurEffect = nullptr;
    g_st.blurEffectOwnerDC = nullptr;
}

bool EnsureD2DDevice() {
    ClearGpuCapturePool();
    g_st.wpCache.ResetGpu();
    g_st.uploadBmp = nullptr;
    g_st.bmpW = 0;
    g_st.bmpH = 0;
    g_st.bgDC = nullptr;
    g_st.d2dDevice = nullptr;
    g_st.wgcGpuDevice = nullptr;
    g_st.d3dCtx = nullptr;
    g_st.d3dDevice = nullptr;

    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    D3D_FEATURE_LEVEL levels[] = {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0
    };
    HRESULT hr = D3D11CreateDevice(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
        levels, ARRAYSIZE(levels), D3D11_SDK_VERSION,
        g_st.d3dDevice.put(), nullptr, g_st.d3dCtx.put());
    if (FAILED(hr) || !g_st.d3dDevice || !g_st.d3dCtx) {
        hr = D3D11CreateDevice(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags,
            levels, ARRAYSIZE(levels), D3D11_SDK_VERSION,
            g_st.d3dDevice.put(), nullptr, g_st.d3dCtx.put());
        if (FAILED(hr) || !g_st.d3dDevice || !g_st.d3dCtx) return false;
    }

    if (!g_st.d2dFactory) {
        D2D1_FACTORY_OPTIONS opts{};
        hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), &opts, g_st.d2dFactory.put_void());
        if (FAILED(hr) || !g_st.d2dFactory) return false;
    }

    winrt::com_ptr<IDXGIDevice> dxgiDev;
    hr = g_st.d3dDevice->QueryInterface(IID_PPV_ARGS(dxgiDev.put()));
    if (FAILED(hr) || !dxgiDev) return false;

    hr = g_st.d2dFactory->CreateDevice(dxgiDev.get(), g_st.d2dDevice.put());
    if (FAILED(hr) || !g_st.d2dDevice) return false;

    hr = g_st.d2dDevice->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, g_st.bgDC.put());
    if (FAILED(hr) || !g_st.bgDC) return false;
    g_st.bgDC->SetDpi(96.0f, 96.0f);

    try {
        winrt::check_hresult(CreateDirect3D11DeviceFromDXGIDevice(
            dxgiDev.get(),
            reinterpret_cast<::IInspectable**>(winrt::put_abi(g_st.wgcGpuDevice))));
    }
    catch (...) {
        g_st.wgcGpuDevice = nullptr;
    }

    return true;
}

bool EnsureDispatcherQueue() {
    if (g_st.dqController) return true;
    using CreateDqFn = HRESULT(WINAPI*)(DispatcherQueueOptions, PDISPATCHERQUEUECONTROLLER*);
    if (!g_st.hCoreMessaging) {
        g_st.hCoreMessaging = LoadLibraryW(L"CoreMessaging.dll");
    }
    if (!g_st.hCoreMessaging) return false;
    auto fn = reinterpret_cast<CreateDqFn>(GetProcAddress(g_st.hCoreMessaging, "CreateDispatcherQueueController"));
    if (!fn) return false;

    DispatcherQueueOptions opts{};
    opts.dwSize = sizeof(DispatcherQueueOptions);
    opts.threadType = DQTYPE_THREAD_CURRENT;
    opts.apartmentType = DQTAT_COM_NONE;

    PDISPATCHERQUEUECONTROLLER rawCtrl = nullptr;
    HRESULT hr = fn(opts, &rawCtrl);
    if (FAILED(hr) || !rawCtrl) return false;

    winrt::attach_abi(g_st.dqController, rawCtrl);
    return static_cast<bool>(g_st.dqController);
}

bool EnsureBgTarget(int capW, int capH) {
    if (g_st.bgTargetBmp && g_st.bgTex && g_st.bgW == capW && g_st.bgH == capH) return true;
    g_st.bgTargetBmp = nullptr;
    g_st.bgTex = nullptr;
    g_st.bgW = 0;
    g_st.bgH = 0;

    D3D11_TEXTURE2D_DESC td{};
    td.Width = UINT(capW);
    td.Height = UINT(capH);
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(g_st.d3dDevice->CreateTexture2D(&td, nullptr, g_st.bgTex.put())) || !g_st.bgTex) return false;

    winrt::com_ptr<IDXGISurface> dxgiSurf;
    if (FAILED(g_st.bgTex->QueryInterface(IID_PPV_ARGS(dxgiSurf.put()))) || !dxgiSurf) return false;

    D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.0f, 96.0f);
    if (FAILED(g_st.bgDC->CreateBitmapFromDxgiSurface(dxgiSurf.get(), &bp, g_st.bgTargetBmp.put())) || !g_st.bgTargetBmp) {
        g_st.bgTex = nullptr;
        return false;
    }

    g_st.bgW = capW;
    g_st.bgH = capH;
    return true;
}

GpuWindowSource* GetOrCreateGpuWindowSource(HWND target) {
    if (!target || !IsWindow(target) || !g_st.wgcGpuDevice) return nullptr;
    auto now = std::chrono::steady_clock::now();

    for (auto& s : g_st.winPool) {
        if (s && s->target == target) {
            s->lastUsed = now;
            return s.get();
        }
    }

    auto fit = g_st.failedWinUntil.find(target);
    if (fit != g_st.failedWinUntil.end() && now < fit->second) return nullptr;

    g_st.winPool.erase(std::remove_if(g_st.winPool.begin(), g_st.winPool.end(), [&](const std::unique_ptr<GpuWindowSource>& s) {
        if (!s || !IsWindow(s->target)) return true;
        return std::chrono::duration_cast<std::chrono::milliseconds>(now - s->lastUsed).count() > 2500;
    }), g_st.winPool.end());

    while (g_st.winPool.size() >= 4) {
        auto oldest = std::min_element(g_st.winPool.begin(), g_st.winPool.end(), [](const auto& a, const auto& b) {
            return a->lastUsed < b->lastUsed;
        });
        g_st.winPool.erase(oldest);
    }

    auto cand = std::make_unique<GpuWindowSource>();
    if (!cand->Init(target, g_st.wgcGpuDevice)) {
        g_st.failedWinUntil[target] = now + std::chrono::seconds(2);
        return nullptr;
    }
    auto* raw = cand.get();
    g_st.winPool.push_back(std::move(cand));
    g_st.failedWinUntil.erase(target);
    return raw;
}

void RemoveGpuWindowSource(HWND target) {
    g_st.winPool.erase(std::remove_if(g_st.winPool.begin(), g_st.winPool.end(), [&](const std::unique_ptr<GpuWindowSource>& s) {
        return !s || s->target == target;
    }), g_st.winPool.end());
    g_st.failedWinUntil[target] = std::chrono::steady_clock::now() + std::chrono::seconds(2);
}

void CollectWindowsBehindOverlayFast(HWND overlayHwnd, const RECT& capRect, std::vector<HitWindowInfo>& outHits, bool& outFullyCovered) {
    auto now = std::chrono::steady_clock::now();
    HWND fgNow = GetForegroundWindow();
    bool sameRect = (capRect.left == g_st.cachedCapRect.left && capRect.top == g_st.cachedCapRect.top &&
        capRect.right == g_st.cachedCapRect.right && capRect.bottom == g_st.cachedCapRect.bottom);
    if (sameRect && fgNow == g_st.cachedFg &&
        std::chrono::duration_cast<std::chrono::milliseconds>(now - g_st.lastWalk).count() < 16) {
        bool allAlive = true;
        for (const auto& h : g_st.cachedHits) {
            if (!IsWindow(h.hwnd) || !IsWindowVisible(h.hwnd) || IsIconic(h.hwnd)) { allAlive = false; break; }
        }
        if (allAlive) {
            outHits = g_st.cachedHits;
            outFullyCovered = g_st.cachedFullyCovered;
            return;
        }
    }
    g_st.lastWalk = now;
    g_st.cachedCapRect = capRect;
    g_st.cachedFg = fgNow;

    outHits.clear();
    outFullyCovered = false;
    DWORD selfPid = GetCurrentProcessId();

    for (HWND w = GetTopWindow(nullptr); w != nullptr; w = GetWindow(w, GW_HWNDNEXT)) {
        if (w == overlayHwnd) continue;
        DWORD pid = 0;
        GetWindowThreadProcessId(w, &pid);
        if (pid == selfPid) continue;
        if (!IsWindowVisible(w) || IsIconic(w)) continue;

        DWORD cloaked = 0;
        if (SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked) continue;

        LONG_PTR ex = GetWindowLongPtrW(w, GWL_EXSTYLE);
        bool isLayered = (ex & WS_EX_LAYERED) != 0;
        if (isLayered) {
            BYTE alpha = 255;
            DWORD flags = 0;
            if (GetLayeredWindowAttributes(w, nullptr, &alpha, &flags) && (flags & LWA_ALPHA) && alpha == 0) continue;
        }

        wchar_t cls[64]{};
        GetClassNameW(w, cls, 64);
        if (wcscmp(cls, L"Progman") == 0 || wcscmp(cls, L"WorkerW") == 0) {
            HWND child = FindWindowExW(w, nullptr, nullptr, nullptr);
            while (child) {
                wchar_t cCls[64]{};
                GetClassNameW(child, cCls, 64);
                if (wcscmp(cCls, L"SHELLDLL_DefView") != 0 && IsWindowVisible(child)) {
                    RECT cr{};
                    if (GetWindowRect(child, &cr) &&
                        cr.right > capRect.left && cr.left < capRect.right &&
                        cr.bottom > capRect.top && cr.top < capRect.bottom &&
                        (cr.right - cr.left) > 100 && (cr.bottom - cr.top) > 100) {
                        outHits.push_back({ child, false });
                        if (cr.left <= capRect.left && cr.top <= capRect.top &&
                            cr.right >= capRect.right && cr.bottom >= capRect.bottom) {
                            outFullyCovered = true;
                        }
                        break;
                    }
                }
                child = FindWindowExW(w, child, nullptr, nullptr);
            }
            if (outFullyCovered) break;
            continue;
        }
        if ((ex & WS_EX_TOOLWINDOW) && (ex & WS_EX_TRANSPARENT)) continue;

        RECT wr{};
        if (FAILED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &wr, sizeof(wr)))) {
            if (!GetWindowRect(w, &wr)) continue;
        }
        if (wr.right - wr.left < 8 || wr.bottom - wr.top < 8) continue;
        if (wr.right <= capRect.left || wr.left >= capRect.right ||
            wr.bottom <= capRect.top || wr.top >= capRect.bottom) continue;

        outHits.push_back({ w, isLayered });
        if (!isLayered &&
            wr.left <= capRect.left && wr.top <= capRect.top &&
            wr.right >= capRect.right && wr.bottom >= capRect.bottom) {
            outFullyCovered = true;
            break;
        }
        if (outHits.size() >= 4) break;
    }
    g_st.cachedHits = outHits;
    g_st.cachedFullyCovered = outFullyCovered;
}

bool CaptureBehindIntoGpuTarget(int capX, int capY, int capW, int capH, HWND gameWindow) {
    if (!g_st.bgDC || !g_st.wgcGpuDevice || !EnsureBgTarget(capW, capH)) return false;

    auto drawWindowOnBg = [&](GpuWindowSource* src, bool isLayered, bool& outCoveredAll) -> bool {
        outCoveredAll = false;
        if (!src) return false;
        if (!src->UpdateGpuTexture(g_st.d3dDevice.get(), g_st.d3dCtx.get(), g_st.bgDC.get(), g_st.wgcGpuDevice)) {
            return false;
        }
        ID2D1Bitmap1* bmp = isLayered ? src->lastBmpPremul.get() : src->lastBmpOpaque.get();
        if (!bmp) return false;

        int originX = 0, originY = 0;
        src->GetLiveOrigin(originX, originY);

        int tw = static_cast<int>(src->texW);
        int th = static_cast<int>(src->texH);
        int lx = capX - originX;
        int ly = capY - originY;

        int cx0 = std::clamp(lx, 0, tw);
        int cy0 = std::clamp(ly, 0, th);
        int cx1 = std::clamp(lx + capW, 0, tw);
        int cy1 = std::clamp(ly + capH, 0, th);
        int cw = cx1 - cx0;
        int ch = cy1 - cy0;
        if (cw <= 0 || ch <= 0) return true;

        int dstX = cx0 - lx;
        int dstY = cy0 - ly;
        D2D1_RECT_F srcR = D2D1::RectF(float(cx0), float(cy0), float(cx1), float(cy1));
        D2D1_RECT_F dstR = D2D1::RectF(float(dstX), float(dstY), float(dstX + cw), float(dstY + ch));

        g_st.bgDC->SetPrimitiveBlend(isLayered ? D2D1_PRIMITIVE_BLEND_SOURCE_OVER : D2D1_PRIMITIVE_BLEND_COPY);
        g_st.bgDC->DrawBitmap(bmp, &dstR, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR, &srcR);
        g_st.bgDC->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);

        if (!isLayered && cw == capW && ch == capH) outCoveredAll = true;
        return true;
    };

    if (gameWindow) {
        GpuWindowSource* gSrc = GetOrCreateGpuWindowSource(gameWindow);
        if (!gSrc) return false;
        g_st.bgDC->SetTarget(g_st.bgTargetBmp.get());
        g_st.bgDC->BeginDraw();
        g_st.bgDC->Clear(D2D1::ColorF(0.08f, 0.08f, 0.10f, 1.0f));
        bool cov = false;
        bool ok = drawWindowOnBg(gSrc, false, cov);
        g_st.bgDC->EndDraw();
        g_st.bgDC->SetTarget(nullptr);
        return ok;
    }

    POINT centerPt{ capX + capW / 2, capY + capH / 2 };
    HMONITOR mon = MonitorFromPoint(centerPt, MONITOR_DEFAULTTONEAREST);
    if (!mon && g_st.hwnd) mon = MonitorFromWindow(g_st.hwnd, MONITOR_DEFAULTTOPRIMARY);

    RECT capRect{ capX, capY, capX + capW, capY + capH };
    std::vector<HitWindowInfo> hits;
    bool fullyCovered = false;
    CollectWindowsBehindOverlayFast(g_st.hwnd, capRect, hits, fullyCovered);

    g_st.bgDC->SetTarget(g_st.bgTargetBmp.get());
    g_st.bgDC->BeginDraw();

    if (fullyCovered && hits.size() == 1) {
        GpuWindowSource* src = GetOrCreateGpuWindowSource(hits[0].hwnd);
        bool cov = false;
        if (src && drawWindowOnBg(src, false, cov) && cov) {
            g_st.bgDC->EndDraw();
            g_st.bgDC->SetTarget(nullptr);
            return true;
        }
    }

    if (g_st.wpCache.Ensure(mon, g_st.bgDC.get()) && g_st.wpCache.gpuBmp) {
        int lx = capX - g_st.wpCache.bounds.left;
        int ly = capY - g_st.wpCache.bounds.top;
        int cx0 = std::clamp(lx, 0, g_st.wpCache.w);
        int cy0 = std::clamp(ly, 0, g_st.wpCache.h);
        int cx1 = std::clamp(lx + capW, 0, g_st.wpCache.w);
        int cy1 = std::clamp(ly + capH, 0, g_st.wpCache.h);
        if (cx1 > cx0 && cy1 > cy0) {
            g_st.bgDC->Clear(D2D1::ColorF(0.08f, 0.08f, 0.10f, 1.0f));
            D2D1_RECT_F sR = D2D1::RectF(float(cx0), float(cy0), float(cx1), float(cy1));
            D2D1_RECT_F dR = D2D1::RectF(float(cx0 - lx), float(cy0 - ly), float(cx1 - lx), float(cy1 - ly));
            g_st.bgDC->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);
            g_st.bgDC->DrawBitmap(g_st.wpCache.gpuBmp.get(), &dR, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR, &sR);
            g_st.bgDC->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
        }
        else {
            g_st.bgDC->Clear(D2D1::ColorF(0.08f, 0.08f, 0.10f, 1.0f));
        }
    }
    else {
        g_st.bgDC->Clear(D2D1::ColorF(0.08f, 0.08f, 0.10f, 1.0f));
    }

    for (auto it = hits.rbegin(); it != hits.rend(); ++it) {
        GpuWindowSource* src = GetOrCreateGpuWindowSource(it->hwnd);
        if (!src) continue;
        bool cov = false;
        if (!drawWindowOnBg(src, it->isLayered, cov)) {
            if (!src->hasFrame) continue;
            RemoveGpuWindowSource(it->hwnd);
        }
    }

    g_st.bgDC->EndDraw();
    g_st.bgDC->SetTarget(nullptr);
    return true;
}

bool RecreateGraphicsSurface(int w, int h) {
    if (!g_st.gfxDevice) return false;
    try {
        if (!g_st.drawingSurface) {
            g_st.drawingSurface = g_st.gfxDevice.CreateDrawingSurface(
                WF::Size{ static_cast<float>(w), static_cast<float>(h) },
                WGD::DirectXPixelFormat::B8G8R8A8UIntNormalized,
                WGD::DirectXAlphaMode::Premultiplied);
            g_st.surfaceBrush = g_st.compositor.CreateSurfaceBrush(g_st.drawingSurface);
            g_st.surfaceBrush.Stretch(WUC::CompositionStretch::None);
            g_st.surfaceBrush.HorizontalAlignmentRatio(0.0f);
            g_st.surfaceBrush.VerticalAlignmentRatio(0.0f);
            g_st.contentVisual.Brush(g_st.surfaceBrush);
            g_st.surfaceW = w;
            g_st.surfaceH = h;
            return true;
        }
        if (g_st.surfaceW != w || g_st.surfaceH != h) {
            auto interop = g_st.drawingSurface.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>();
            SIZE sz{ w, h };
            if (FAILED(interop->Resize(sz))) return false;
            g_st.surfaceW = w;
            g_st.surfaceH = h;
        }
        return true;
    }
    catch (...) {
        return false;
    }
}

bool RecoverDevice(int w, int h) {
    try {
        if (!EnsureD2DDevice()) return false;
        if (g_st.gfxDevice) {
            auto gdInterop = g_st.gfxDevice.as<ABI::Windows::UI::Composition::ICompositionGraphicsDeviceInterop>();
            if (FAILED(gdInterop->SetRenderingDevice(g_st.d2dDevice.get()))) return false;
        }
        g_st.drawingSurface = nullptr;
        g_st.surfaceBrush = nullptr;
        g_st.surfaceW = 0;
        g_st.surfaceH = 0;
        return RecreateGraphicsSurface(w, h);
    }
    catch (...) {
        return false;
    }
}

}

bool Initialize(HWND hwnd) {
    Shutdown();
    if (!hwnd || !IsWindow(hwnd)) return false;

    try {
        if (!EnsureDispatcherQueue()) return false;
        if (!EnsureD2DDevice()) return false;

        g_st.hwnd = hwnd;
        g_st.compositor = WUC::Compositor();

        auto desktopInterop = g_st.compositor.as<ABI::Windows::UI::Composition::Desktop::ICompositorDesktopInterop>();
        ABI::Windows::UI::Composition::Desktop::IDesktopWindowTarget* rawTarget = nullptr;
        if (FAILED(desktopInterop->CreateDesktopWindowTarget(hwnd, TRUE, &rawTarget)) || !rawTarget) {
            Shutdown();
            return false;
        }
        winrt::attach_abi(g_st.target, rawTarget);

        g_st.rootVisual = g_st.compositor.CreateContainerVisual();
        g_st.target.Root(g_st.rootVisual);

        auto compInterop = g_st.compositor.as<ABI::Windows::UI::Composition::ICompositorInterop>();
        ABI::Windows::UI::Composition::ICompositionGraphicsDevice* rawGfxDev = nullptr;
        if (FAILED(compInterop->CreateGraphicsDevice(g_st.d2dDevice.get(), &rawGfxDev)) || !rawGfxDev) {
            Shutdown();
            return false;
        }
        winrt::attach_abi(g_st.gfxDevice, rawGfxDev);

        g_st.contentVisual = g_st.compositor.CreateSpriteVisual();
        g_st.contentVisual.IsVisible(true);
        g_st.rootVisual.Children().InsertAtTop(g_st.contentVisual);

        g_st.active = true;
        return true;
    }
    catch (...) {
        Shutdown();
        return false;
    }
}

bool IsActive() {
    return g_st.active;
}

void ReleaseCaptureSessions() {
    if (!g_st.winPool.empty()) {
        g_st.winPool.clear();
        g_st.failedWinUntil.clear();
    }
}

bool Present(
    const uint8_t* bgraPixels, int width, int height,
    int screenX, int screenY,
    bool showBlur, bool showRawBackdrop, HWND gameWindow, bool clipToRoundedCard,
    float cardLeft, float cardRight, float exactCardH, float cardRadius,
    float blurStdDev, float offsetY, float globalAlpha,
    bool isGameActive)
{
    if (!g_st.active || !bgraPixels || width <= 0 || height <= 0) return false;

    try {
        float clampedAlpha = std::clamp(globalAlpha, 0.0f, 1.0f);
        if (clampedAlpha <= 0.002f) {
            SetHidden();
            return true;
        }

        if (!RecreateGraphicsSurface(width, height)) {
            if (!RecoverDevice(width, height)) return false;
        }

        bool needBg = (showBlur || showRawBackdrop);
        float clampedSigma = std::clamp(blurStdDev, 0.0f, 36.0f);
        int pad = showBlur ? std::clamp(static_cast<int>(std::ceil(clampedSigma * 3.0f)), 8, 48) : 0;
        int capW = width + pad * 2;
        int capH = height + pad * 2;

        bool hasGpuBg = false;
        if (needBg) {
            hasGpuBg = CaptureBehindIntoGpuTarget(screenX - pad, screenY - pad, capW, capH, gameWindow);
        }
        else {
            ReleaseCaptureSessions();
        }

        auto surfInterop = g_st.drawingSurface.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>();
        winrt::com_ptr<ID2D1DeviceContext> surfDC;
        POINT updateOffset{};
        HRESULT hr = surfInterop->BeginDraw(nullptr, __uuidof(ID2D1DeviceContext), surfDC.put_void(), &updateOffset);
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET || hr == D2DERR_RECREATE_TARGET) {
            if (!RecoverDevice(width, height)) return false;
            surfInterop = g_st.drawingSurface.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>();
            hr = surfInterop->BeginDraw(nullptr, __uuidof(ID2D1DeviceContext), surfDC.put_void(), &updateOffset);
        }
        if (FAILED(hr) || !surfDC) return false;

        surfDC->SetDpi(96.0f, 96.0f);

        if (!g_st.uploadBmp || g_st.bmpW != width || g_st.bmpH != height) {
            g_st.uploadBmp = nullptr;
            D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
                96.0f, 96.0f);
            hr = surfDC->CreateBitmap(D2D1::SizeU(UINT32(width), UINT32(height)),
                bgraPixels, UINT32(width * 4), &props, g_st.uploadBmp.put());
            if (SUCCEEDED(hr) && g_st.uploadBmp) {
                g_st.bmpW = width;
                g_st.bmpH = height;
            }
        }
        else {
            D2D1_RECT_U dstU = D2D1::RectU(0, 0, UINT32(width), UINT32(height));
            hr = g_st.uploadBmp->CopyFromMemory(&dstU, bgraPixels, UINT32(width * 4));
            if (FAILED(hr)) {
                g_st.uploadBmp = nullptr;
                D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
                    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
                    96.0f, 96.0f);
                hr = surfDC->CreateBitmap(D2D1::SizeU(UINT32(width), UINT32(height)),
                    bgraPixels, UINT32(width * 4), &props, g_st.uploadBmp.put());
            }
        }

        surfDC->SetTransform(D2D1::Matrix3x2F::Translation(
            static_cast<float>(updateOffset.x), static_cast<float>(updateOffset.y)));

        D2D1_RECT_F fullDst = D2D1::RectF(0.0f, 0.0f, float(width), float(height));

        if (hasGpuBg && g_st.bgTargetBmp) {

            surfDC->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));

            D2D1_RECT_F cardRect = D2D1::RectF(cardLeft + 1.0f, 1.0f, cardRight - 1.0f, std::max(2.0f, exactCardH - 1.0f));
            D2D1_ROUNDED_RECT roundedCard = D2D1::RoundedRect(cardRect, cardRadius, cardRadius);

            bool clipped = false;
            winrt::com_ptr<ID2D1Layer> clipLayer;
            if (clipToRoundedCard) {
                winrt::com_ptr<ID2D1RoundedRectangleGeometry> cardGeom;
                if (SUCCEEDED(g_st.d2dFactory->CreateRoundedRectangleGeometry(roundedCard, cardGeom.put())) && cardGeom &&
                    SUCCEEDED(surfDC->CreateLayer(nullptr, clipLayer.put())) && clipLayer) {
                    D2D1_LAYER_PARAMETERS lp = D2D1::LayerParameters(
                        cardRect, cardGeom.get(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                        D2D1::IdentityMatrix(), 1.0f);
                    surfDC->PushLayer(&lp, clipLayer.get());
                    clipped = true;
                }
            }

            D2D1_RECT_F srcCrop = D2D1::RectF(float(pad), float(pad), float(pad + width), float(pad + height));
            if (showBlur && clampedSigma > 0.02f) {
                if (g_st.blurEffectOwnerDC != surfDC.get() || !g_st.blurEffect) {
                    g_st.blurEffect = nullptr;
                    surfDC->CreateEffect(CLSID_D2D1GaussianBlur, g_st.blurEffect.put());
                    g_st.blurEffectOwnerDC = surfDC.get();
                }
                if (g_st.blurEffect) {
                    g_st.blurEffect->SetInput(0, g_st.bgTargetBmp.get());
                    g_st.blurEffect->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, clampedSigma);
                    g_st.blurEffect->SetValue(D2D1_GAUSSIANBLUR_PROP_OPTIMIZATION, D2D1_GAUSSIANBLUR_OPTIMIZATION_SPEED);
                    g_st.blurEffect->SetValue(D2D1_GAUSSIANBLUR_PROP_BORDER_MODE, D2D1_BORDER_MODE_HARD);
                    D2D1_POINT_2F origin = D2D1::Point2F(0.0f, 0.0f);
                    if (isGameActive && clampedAlpha < 0.999f) {

                        surfDC->DrawBitmap(g_st.bgTargetBmp.get(), &fullDst, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR, &srcCrop);
                        winrt::com_ptr<ID2D1Layer> fadeLayer;
                        if (SUCCEEDED(surfDC->CreateLayer(nullptr, fadeLayer.put())) && fadeLayer) {
                            D2D1_LAYER_PARAMETERS flp = D2D1::LayerParameters(cardRect, nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::IdentityMatrix(), clampedAlpha);
                            surfDC->PushLayer(&flp, fadeLayer.get());
                            surfDC->DrawImage(g_st.blurEffect.get(), &origin, &srcCrop, D2D1_INTERPOLATION_MODE_LINEAR);
                            surfDC->PopLayer();
                        }
                    }
                    else {
                        surfDC->DrawImage(g_st.blurEffect.get(), &origin, &srcCrop, D2D1_INTERPOLATION_MODE_LINEAR);
                    }
                }
            }
            else {
                surfDC->DrawBitmap(g_st.bgTargetBmp.get(), &fullDst, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR, &srcCrop);
            }

            if (clipped) surfDC->PopLayer();

            if (g_st.uploadBmp) {
                float fgOpacity = isGameActive ? clampedAlpha : 1.0f;
                surfDC->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
                surfDC->DrawBitmap(g_st.uploadBmp.get(), &fullDst, fgOpacity, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
            }
        }
        else {
            if (g_st.uploadBmp) {
                surfDC->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);
                surfDC->DrawBitmap(g_st.uploadBmp.get(), &fullDst, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
                surfDC->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
            }
            else {
                surfDC->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
            }
        }

        surfDC->SetTransform(D2D1::Matrix3x2F::Identity());
        surfDC = nullptr;
        hr = surfInterop->EndDraw();
        if (FAILED(hr)) return false;

        g_st.rootVisual.IsVisible(true);
        g_st.rootVisual.Offset(WFN::float3{ 0.0f, offsetY, 0.0f });
        g_st.rootVisual.Opacity((hasGpuBg && isGameActive) ? 1.0f : clampedAlpha);
        g_st.contentVisual.Size(WFN::float2{ float(width), float(height) });
        g_st.contentVisual.IsVisible(true);
        return true;
    }
    catch (...) {
        return false;
    }
}

void SetHidden() {
    if (!g_st.active) return;
    try {
        if (g_st.rootVisual) g_st.rootVisual.IsVisible(false);
    }
    catch (...) {}
}

void Shutdown() {
    g_st.active = false;
    ClearGpuCapturePool();
    g_st.wpCache.ResetGpu();
    g_st.uploadBmp = nullptr;
    g_st.bmpW = 0;
    g_st.bmpH = 0;
    g_st.surfaceW = 0;
    g_st.surfaceH = 0;

    try {
        if (g_st.target) { g_st.target.Root(nullptr); g_st.target.Close(); }
    }
    catch (...) {}
    g_st.target = nullptr;
    g_st.surfaceBrush = nullptr;
    g_st.drawingSurface = nullptr;
    g_st.gfxDevice = nullptr;
    g_st.contentVisual = nullptr;
    g_st.rootVisual = nullptr;
    try {
        if (g_st.compositor) g_st.compositor.Close();
    }
    catch (...) {}
    g_st.compositor = nullptr;

    g_st.bgDC = nullptr;
    g_st.d2dDevice = nullptr;
    g_st.d2dFactory = nullptr;
    g_st.wgcGpuDevice = nullptr;
    g_st.d3dCtx = nullptr;
    g_st.d3dDevice = nullptr;
    g_st.dqController = nullptr;
    g_st.hwnd = nullptr;
}

}
