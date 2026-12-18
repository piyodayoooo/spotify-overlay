
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "ScreenCapture.h"

#include <windows.h>
#include <dwmapi.h>
#include <shobjidl.h>
#include <wincodec.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>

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
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace ScreenCapture {

namespace {

using namespace winrt;
namespace Capture = winrt::Windows::Graphics::Capture;
namespace DX = winrt::Windows::Graphics::DirectX;
namespace D3 = DX::Direct3D11;

struct Region { int x, y, w, h; };

inline void Rows(const unsigned char* data, size_t pitch, int height, bool flip, Region r, unsigned char* dst) {
    for (int i = 0; i < r.h; ++i) {
        int y = flip ? height - 1 - r.y - i : r.y + i;
        std::memcpy(dst + size_t(i) * r.w * 4, data + size_t(y) * pitch + size_t(r.x) * 4, size_t(r.w) * 4);
    }
}

inline double QpcToMs(LONGLONG ticks) {
    static const double freq = []() {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return double(f.QuadPart);
    }();
    return ticks * 1000.0 / freq;
}

inline double ClockMs() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return QpcToMs(t.QuadPart);
}

inline BOOL MonitorBoundsForHandle(HMONITOR mon, RECT* bounds) {
    MONITORINFO info{ sizeof(info) };
    if (!bounds || !mon || !GetMonitorInfoW(mon, &info)) return FALSE;
    *bounds = info.rcMonitor;
    return TRUE;
}

struct FrameSource {
    int mode = -1;
    HMONITOR monitor = nullptr;
    RECT bounds{};
    int width = 0, height = 0;

    HDC screen = nullptr, memory = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ old = nullptr;
    void* bits = nullptr;
    int gdiW = 0, gdiH = 0;

    com_ptr<ID3D11Device> device;
    com_ptr<ID3D11DeviceContext> context;
    com_ptr<IDXGIOutputDuplication> dupe;
    com_ptr<ID3D11Texture2D> lastDesktopTex;
    com_ptr<ID3D11Texture2D> staging;
    UINT stagingW = 0, stagingH = 0;
    bool hasCachedFrame = false;
    uint64_t count = 0;

    Capture::Direct3D11CaptureFramePool pool{ nullptr };
    Capture::GraphicsCaptureSession session{ nullptr };
    std::shared_ptr<winrt::handle> arrival;
    winrt::event_token arrivalToken{};

    DXGI_MODE_ROTATION rotation{ DXGI_MODE_ROTATION_IDENTITY };

    ~FrameSource() {
        try {
            if (pool && arrivalToken.value) pool.FrameArrived(arrivalToken);
            if (session) session.Close();
            if (pool) pool.Close();
        }
        catch (...) {}
        if (old && memory) SelectObject(memory, old);
        if (bitmap) DeleteObject(bitmap);
        if (memory) DeleteDC(memory);
        if (screen) ReleaseDC(nullptr, screen);
    }

    void Init(int selected, HMONITOR mon) {
        mode = selected;
        monitor = mon;
        check_bool(MonitorBoundsForHandle(monitor, &bounds));
        width = bounds.right - bounds.left;
        height = bounds.bottom - bounds.top;
        if (width <= 0 || height <= 0) throw hresult_error(E_FAIL);

        if (mode == 0) {
            screen = GetDC(nullptr);
            check_bool(screen != nullptr);
            memory = CreateCompatibleDC(screen);
            check_bool(memory != nullptr);
            return;
        }

        com_ptr<IDXGIFactory1> factory;
        check_hresult(CreateDXGIFactory1(__uuidof(IDXGIFactory1), factory.put_void()));
        com_ptr<IDXGIOutput> chosen;
        com_ptr<IDXGIAdapter1> adapter;
        for (UINT a = 0; !chosen; ++a) {
            adapter = nullptr;
            check_hresult(factory->EnumAdapters1(a, adapter.put()));
            for (UINT o = 0;; ++o) {
                com_ptr<IDXGIOutput> output;
                auto hr = adapter->EnumOutputs(o, output.put());
                if (hr == DXGI_ERROR_NOT_FOUND) break;
                check_hresult(hr);
                DXGI_OUTPUT_DESC desc{};
                check_hresult(output->GetDesc(&desc));
                if (desc.Monitor == monitor) {
                    chosen = output;
                    rotation = desc.Rotation;
                    break;
                }
            }
        }

        check_hresult(D3D11CreateDevice(
            adapter.get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
            device.put(), nullptr, context.put()));

        if (mode == 2) {
            check_hresult(chosen.as<IDXGIOutput1>()->DuplicateOutput(device.get(), dupe.put()));
        }
        else {
            if (!Capture::GraphicsCaptureSession::IsSupported()) throw hresult_error(E_NOTIMPL);
            D3::IDirect3DDevice gpu{ nullptr };
            check_hresult(CreateDirect3D11DeviceFromDXGIDevice(
                device.as<IDXGIDevice>().get(),
                reinterpret_cast<::IInspectable**>(put_abi(gpu))));
            auto factory2 = get_activation_factory<Capture::GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
            Capture::GraphicsCaptureItem item{ nullptr };
            check_hresult(factory2->CreateForMonitor(monitor, guid_of<Capture::GraphicsCaptureItem>(), put_abi(item)));
            pool = Capture::Direct3D11CaptureFramePool::CreateFreeThreaded(
                gpu, DX::DirectXPixelFormat::B8G8R8A8UIntNormalized, 2, item.Size());
            session = pool.CreateCaptureSession(item);
            arrival = std::make_shared<winrt::handle>(CreateEventW(nullptr, FALSE, FALSE, nullptr));
            check_bool(bool(*arrival));
            arrivalToken = pool.FrameArrived([signal = arrival](auto const&, auto const&) {
                SetEvent(signal->get());
            });
            session.StartCapture();
        }
    }

    void EnsureCachedDesktopTexture(ID3D11Texture2D* srcTex) {
        D3D11_TEXTURE2D_DESC desc{};
        srcTex->GetDesc(&desc);
        auto rot = (mode == 2) ? rotation : DXGI_MODE_ROTATION_IDENTITY;
        bool turn = (rot == DXGI_MODE_ROTATION_ROTATE90 || rot == DXGI_MODE_ROTATION_ROTATE270);
        if (desc.Width != UINT(turn ? height : width) || desc.Height != UINT(turn ? width : height)) {
            throw hresult_error(DXGI_ERROR_ACCESS_LOST);
        }
        if (desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM) {
            throw hresult_error(E_NOTIMPL);
        }
        if (!lastDesktopTex) {
            D3D11_TEXTURE2D_DESC td = desc;
            td.Usage = D3D11_USAGE_DEFAULT;
            td.BindFlags = 0;
            td.MiscFlags = 0;
            td.CPUAccessFlags = 0;
            td.MipLevels = 1;
            td.ArraySize = 1;
            td.SampleDesc.Count = 1;
            td.SampleDesc.Quality = 0;
            check_hresult(device->CreateTexture2D(&td, nullptr, lastDesktopTex.put()));
        }
        context->CopyResource(lastDesktopTex.get(), srcTex);
        hasCachedFrame = true;
    }

    bool UpdateDesktopTexture() {
        if (mode == 0) return true;

        if (mode == 1) {
            auto frame = pool.TryGetNextFrame();
            if (!frame && !hasCachedFrame) {
                DWORD status = WaitForSingleObject(arrival->get(), 20);
                if (status == WAIT_FAILED) throw_last_error();
                if (status == WAIT_TIMEOUT) return false;
                frame = pool.TryGetNextFrame();
            }
            if (!frame) return hasCachedFrame;

            if (auto newer = pool.TryGetNextFrame()) {
                ++count;
                frame.Close();
                frame = std::move(newer);
            }
            auto access = frame.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
            com_ptr<ID3D11Texture2D> texture;
            check_hresult(access->GetInterface(__uuidof(ID3D11Texture2D), texture.put_void()));
            if (frame.ContentSize().Width != width || frame.ContentSize().Height != height) {
                throw hresult_error(DXGI_ERROR_ACCESS_LOST);
            }
            ++count;
            EnsureCachedDesktopTexture(texture.get());
            frame.Close();
            return true;
        }

        double deadlineMs = hasCachedFrame ? ClockMs() : (ClockMs() + 8.0);
        for (int tries = 0; tries < 8; ++tries) {
            double rem = deadlineMs - ClockMs();
            UINT wait = (!hasCachedFrame && rem > 0.0) ? UINT(std::ceil(rem)) : 0u;
            DXGI_OUTDUPL_FRAME_INFO info{};
            com_ptr<IDXGIResource> resource;
            auto hr = dupe->AcquireNextFrame(wait, &info, resource.put());
            if (hr == DXGI_ERROR_WAIT_TIMEOUT) {
                return hasCachedFrame;
            }
            check_hresult(hr);
            struct Release { IDXGIOutputDuplication* obj; ~Release() { obj->ReleaseFrame(); } } release{ dupe.get() };

            if (count > 0 && info.LastPresentTime.QuadPart == 0 && info.AccumulatedFrames == 0) {
                if (!hasCachedFrame && ClockMs() < deadlineMs) continue;
                return hasCachedFrame;
            }

            count += (info.AccumulatedFrames > 1) ? (info.AccumulatedFrames - 1) : 0;
            ++count;
            EnsureCachedDesktopTexture(resource.as<ID3D11Texture2D>().get());
            return true;
        }
        return hasCachedFrame;
    }

    bool CopyClampedRegion(Region r, unsigned char* out) {
        if (r.w <= 0 || r.h <= 0 || !lastDesktopTex) return false;
        D3D11_TEXTURE2D_DESC desc{};
        lastDesktopTex->GetDesc(&desc);
        auto rot = (mode == 2) ? rotation : DXGI_MODE_ROTATION_IDENTITY;

        Region src = r;
        if (rot == DXGI_MODE_ROTATION_ROTATE90)       src = { r.y, width - r.x - r.w, r.h, r.w };
        else if (rot == DXGI_MODE_ROTATION_ROTATE180) src = { width - r.x - r.w, height - r.y - r.h, r.w, r.h };
        else if (rot == DXGI_MODE_ROTATION_ROTATE270) src = { height - r.y - r.h, r.x, r.h, r.w };

        if (!staging || stagingW != UINT(src.w) || stagingH != UINT(src.h)) {
            staging = nullptr;
            D3D11_TEXTURE2D_DESC sd = desc;
            sd.Width = UINT(src.w);
            sd.Height = UINT(src.h);
            sd.Usage = D3D11_USAGE_STAGING;
            sd.BindFlags = 0;
            sd.MiscFlags = 0;
            sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            check_hresult(device->CreateTexture2D(&sd, nullptr, staging.put()));
            stagingW = UINT(src.w);
            stagingH = UINT(src.h);
        }

        D3D11_BOX box{ UINT(src.x), UINT(src.y), 0, UINT(src.x + src.w), UINT(src.y + src.h), 1 };
        context->CopySubresourceRegion(staging.get(), 0, 0, 0, 0, lastDesktopTex.get(), 0, &box);

        D3D11_MAPPED_SUBRESOURCE map{};
        check_hresult(context->Map(staging.get(), 0, D3D11_MAP_READ, 0, &map));
        auto data = static_cast<const unsigned char*>(map.pData);

        if (rot < DXGI_MODE_ROTATION_ROTATE90) {
            Rows(data, map.RowPitch, r.h, false, { 0, 0, r.w, r.h }, out);
        }
        else {
            for (int y = 0; y < r.h; ++y) {
                for (int x = 0; x < r.w; ++x) {
                    int sx, sy;
                    if (rot == DXGI_MODE_ROTATION_ROTATE90)       { sx = y; sy = r.w - 1 - x; }
                    else if (rot == DXGI_MODE_ROTATION_ROTATE180) { sx = r.w - 1 - x; sy = r.h - 1 - y; }
                    else                                          { sx = r.h - 1 - y; sy = x; }
                    std::memcpy(out + 4ull * (size_t(y) * r.w + x), data + size_t(sy) * map.RowPitch + 4ull * sx, 4);
                }
            }
        }

        context->Unmap(staging.get(), 0);
        return true;
    }

    bool ReadRect(int screenX, int screenY, int capW, int capH, uint8_t* outBgra) {
        if (capW <= 0 || capH <= 0 || !outBgra) return false;

        if (mode == 0) {
            if (!bitmap || gdiW != capW || gdiH != capH) {
                if (bitmap) {
                    SelectObject(memory, old);
                    DeleteObject(bitmap);
                    bitmap = nullptr;
                }
                BITMAPINFO info{};
                info.bmiHeader = { sizeof(BITMAPINFOHEADER), capW, -capH, 1, 32, BI_RGB };
                bitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
                check_bool(bitmap != nullptr);
                old = SelectObject(memory, bitmap);
                gdiW = capW;
                gdiH = capH;
            }
            ++count;
            BitBlt(memory, 0, 0, capW, capH, screen, screenX, screenY, SRCCOPY);
            GdiFlush();
            std::memcpy(outBgra, bits, size_t(capW) * size_t(capH) * 4);
            return true;
        }

        if (!UpdateDesktopTexture()) return false;

        int lx = screenX - bounds.left;
        int ly = screenY - bounds.top;

        int cx0 = std::clamp(lx, 0, width);
        int cy0 = std::clamp(ly, 0, height);
        int cx1 = std::clamp(lx + capW, 0, width);
        int cy1 = std::clamp(ly + capH, 0, height);

        int cw = cx1 - cx0;
        int ch = cy1 - cy0;
        if (cw <= 0 || ch <= 0) {
            std::memset(outBgra, 0, size_t(capW) * size_t(capH) * 4);
            return true;
        }

        if (cw == capW && ch == capH) {
            return CopyClampedRegion({ cx0, cy0, cw, ch }, outBgra);
        }

        std::vector<uint8_t> tmp(size_t(cw) * size_t(ch) * 4);
        if (!CopyClampedRegion({ cx0, cy0, cw, ch }, tmp.data())) return false;

        int dstOffX = cx0 - lx;
        int dstOffY = cy0 - ly;
        for (int y = 0; y < capH; ++y) {
            int sy = std::clamp(y - dstOffY, 0, ch - 1);
            const uint8_t* srcRow = tmp.data() + size_t(sy) * size_t(cw) * 4;
            uint8_t* dstRow = outBgra + size_t(y) * size_t(capW) * 4;

            for (int x = 0; x < dstOffX; ++x) {
                std::memcpy(dstRow + size_t(x) * 4, srcRow, 4);
            }

            std::memcpy(dstRow + size_t(dstOffX) * 4, srcRow, size_t(cw) * 4);

            const uint8_t* lastPx = srcRow + size_t(cw - 1) * 4;
            for (int x = dstOffX + cw; x < capW; ++x) {
                std::memcpy(dstRow + size_t(x) * 4, lastPx, 4);
            }
        }
        return true;
    }
};

std::unique_ptr<FrameSource> g_src;
HMONITOR g_activeMon = nullptr;
bool g_skipDxgiForMonitor = false;
auto g_lastReinitTry = std::chrono::steady_clock::now() - std::chrono::seconds(10);

com_ptr<ID3D11Device> g_sharedDev;
com_ptr<ID3D11DeviceContext> g_sharedCtx;
D3::IDirect3DDevice g_sharedGpu{ nullptr };
bool g_borderlessWgcChecked = false;
bool g_borderlessWgcSupported = true;

bool EnsureSharedWgcDevice() {
    if (g_sharedDev && g_sharedCtx && g_sharedGpu) return true;
    try {
        if (!Capture::GraphicsCaptureSession::IsSupported()) return false;
        check_hresult(D3D11CreateDevice(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
            g_sharedDev.put(), nullptr, g_sharedCtx.put()));
        check_hresult(CreateDirect3D11DeviceFromDXGIDevice(
            g_sharedDev.as<IDXGIDevice>().get(),
            reinterpret_cast<::IInspectable**>(put_abi(g_sharedGpu))));
        return true;
    }
    catch (...) {
        g_sharedGpu = nullptr;
        g_sharedCtx = nullptr;
        g_sharedDev = nullptr;
        return false;
    }
}

struct WindowFrameSource {
    HWND target = nullptr;
    com_ptr<ID3D11Texture2D> staging;
    UINT texW = 0, texH = 0;
    UINT stagingW = 0, stagingH = 0;
    bool hasCachedFrame = false;
    std::chrono::steady_clock::time_point lastUsed = std::chrono::steady_clock::now();

    int cachedOriginX = 0, cachedOriginY = 0;
    RECT cachedRawRect{};
    std::chrono::steady_clock::time_point lastOriginCheck = std::chrono::steady_clock::now() - std::chrono::seconds(10);
    int lastCropX = 0, lastCropY = 0, lastCropW = 0, lastCropH = 0;
    std::vector<uint8_t> cachedCropBgra;
    com_ptr<ID3D11Texture2D> lastTex;

    Capture::Direct3D11CaptureFramePool pool{ nullptr };
    Capture::GraphicsCaptureSession session{ nullptr };
    std::shared_ptr<winrt::handle> arrival;
    winrt::event_token arrivalToken{};
    winrt::Windows::Graphics::SizeInt32 lastPoolSize{ 0, 0 };

    ~WindowFrameSource() {
        try {
            if (pool && arrivalToken.value) pool.FrameArrived(arrivalToken);
            if (session) session.Close();
            if (pool) pool.Close();
        }
        catch (...) {}
    }

    void Init(HWND hwndTarget) {
        if (!hwndTarget || !IsWindow(hwndTarget) || !EnsureSharedWgcDevice()) {
            throw hresult_error(E_NOTIMPL);
        }
        target = hwndTarget;

        auto factory2 = get_activation_factory<Capture::GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
        Capture::GraphicsCaptureItem item{ nullptr };
        check_hresult(factory2->CreateForWindow(target, guid_of<Capture::GraphicsCaptureItem>(), put_abi(item)));
        auto sz = item.Size();
        if (sz.Width <= 0 || sz.Height <= 0) throw hresult_error(E_FAIL);

        lastPoolSize = sz;

        pool = Capture::Direct3D11CaptureFramePool::CreateFreeThreaded(
            g_sharedGpu, DX::DirectXPixelFormat::B8G8R8A8UIntNormalized, 1, sz);
        session = pool.CreateCaptureSession(item);

        try {
            session.IsBorderRequired(false);
            g_borderlessWgcChecked = true;
            g_borderlessWgcSupported = true;
        }
        catch (...) {
            g_borderlessWgcChecked = true;
            g_borderlessWgcSupported = false;
            throw;
        }
        try { session.IsCursorCaptureEnabled(false); } catch (...) {}

        arrival = std::make_shared<winrt::handle>(CreateEventW(nullptr, FALSE, FALSE, nullptr));
        check_bool(bool(*arrival));
        arrivalToken = pool.FrameArrived([signal = arrival](auto const&, auto const&) {
            SetEvent(signal->get());
        });
        session.StartCapture();
        lastUsed = std::chrono::steady_clock::now();
    }

    bool AcquireLatestFrame(com_ptr<ID3D11Texture2D>& outNewTex, Capture::Direct3D11CaptureFrame& outFrame) {
        lastUsed = std::chrono::steady_clock::now();
        auto frame = pool.TryGetNextFrame();
        if (!frame && !hasCachedFrame) {
            DWORD status = WaitForSingleObject(arrival->get(), 8);
            if (status == WAIT_FAILED) throw_last_error();
            if (status == WAIT_TIMEOUT) return false;
            frame = pool.TryGetNextFrame();
        }
        if (!frame) return hasCachedFrame;

        while (auto newer = pool.TryGetNextFrame()) {
            frame.Close();
            frame = std::move(newer);
        }

        auto contentSz = frame.ContentSize();
        if (contentSz.Width > 0 && contentSz.Height > 0 &&
            (contentSz.Width != lastPoolSize.Width || contentSz.Height != lastPoolSize.Height)) {
            lastPoolSize = contentSz;
            pool.Recreate(g_sharedGpu, DX::DirectXPixelFormat::B8G8R8A8UIntNormalized, 1, contentSz);
        }

        auto access = frame.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
        com_ptr<ID3D11Texture2D> texture;
        check_hresult(access->GetInterface(__uuidof(ID3D11Texture2D), texture.put_void()));

        D3D11_TEXTURE2D_DESC desc{};
        texture->GetDesc(&desc);
        if (desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM || desc.Width == 0 || desc.Height == 0) {
            frame.Close();
            throw hresult_error(E_NOTIMPL);
        }
        texW = desc.Width;
        texH = desc.Height;
        hasCachedFrame = true;
        outNewTex = std::move(texture);
        outFrame = std::move(frame);
        return true;
    }

    bool CopyRegionFromTex(ID3D11Texture2D* srcTex, Region r, unsigned char* out) {
        if (r.w <= 0 || r.h <= 0 || !srcTex) return false;
        if (!staging || stagingW != UINT(r.w) || stagingH != UINT(r.h)) {
            staging = nullptr;
            D3D11_TEXTURE2D_DESC sd{};
            srcTex->GetDesc(&sd);
            sd.Width = UINT(r.w);
            sd.Height = UINT(r.h);
            sd.Usage = D3D11_USAGE_STAGING;
            sd.BindFlags = 0;
            sd.MiscFlags = 0;
            sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            sd.MipLevels = 1;
            sd.ArraySize = 1;
            sd.SampleDesc.Count = 1;
            sd.SampleDesc.Quality = 0;
            check_hresult(g_sharedDev->CreateTexture2D(&sd, nullptr, staging.put()));
            stagingW = UINT(r.w);
            stagingH = UINT(r.h);
        }
        D3D11_BOX box{ UINT(r.x), UINT(r.y), 0, UINT(r.x + r.w), UINT(r.y + r.h), 1 };
        g_sharedCtx->CopySubresourceRegion(staging.get(), 0, 0, 0, 0, srcTex, 0, &box);
        D3D11_MAPPED_SUBRESOURCE map{};
        check_hresult(g_sharedCtx->Map(staging.get(), 0, D3D11_MAP_READ, 0, &map));
        Rows(static_cast<const unsigned char*>(map.pData), map.RowPitch, r.h, false, { 0, 0, r.w, r.h }, out);
        g_sharedCtx->Unmap(staging.get(), 0);
        return true;
    }

    void EnsureCachedBackupTex(ID3D11Texture2D* srcTex) {
        if (!srcTex) return;
        D3D11_TEXTURE2D_DESC desc{};
        srcTex->GetDesc(&desc);
        if (!lastTex) {
            D3D11_TEXTURE2D_DESC td = desc;
            td.Usage = D3D11_USAGE_DEFAULT;
            td.BindFlags = 0;
            td.MiscFlags = 0;
            td.CPUAccessFlags = 0;
            td.MipLevels = 1;
            td.ArraySize = 1;
            td.SampleDesc.Count = 1;
            td.SampleDesc.Quality = 0;
            if (FAILED(g_sharedDev->CreateTexture2D(&td, nullptr, lastTex.put()))) return;
        }
        else {
            D3D11_TEXTURE2D_DESC cur{};
            lastTex->GetDesc(&cur);
            if (cur.Width != desc.Width || cur.Height != desc.Height) {
                lastTex = nullptr;
                EnsureCachedBackupTex(srcTex);
                return;
            }
        }
        g_sharedCtx->CopyResource(lastTex.get(), srcTex);
    }

    void GetAlignedOrigin(int& originX, int& originY) {
        RECT winRect{};
        bool hasRaw = GetWindowRect(target, &winRect) != FALSE;
        RECT extRect{};
        bool hasExt = SUCCEEDED(DwmGetWindowAttribute(target, DWMWA_EXTENDED_FRAME_BOUNDS, &extRect, sizeof(extRect)));
        originX = hasRaw ? winRect.left : (hasExt ? extRect.left : 0);
        originY = hasRaw ? winRect.top : (hasExt ? extRect.top : 0);
        if (hasExt && hasRaw) {
            int extW = extRect.right - extRect.left;
            int extH = extRect.bottom - extRect.top;
            int rawW = winRect.right - winRect.left;
            int rawH = winRect.bottom - winRect.top;
            int errExt = std::abs(extW - (int)texW) + std::abs(extH - (int)texH);
            int errRaw = std::abs(rawW - (int)texW) + std::abs(rawH - (int)texH);
            if (errExt <= errRaw) {
                originX = extRect.left;
                originY = extRect.top;
            }
        }
        cachedRawRect = winRect;
        cachedOriginX = originX;
        cachedOriginY = originY;
    }

    bool ReadCropToCache(ID3D11Texture2D* newTex, int cx0, int cy0, int cw, int ch) {
        bool sameCrop = (!newTex && !cachedCropBgra.empty() &&
            cx0 == lastCropX && cy0 == lastCropY && cw == lastCropW && ch == lastCropH);
        if (sameCrop) {

            return true;
        }
        ID3D11Texture2D* src = newTex ? newTex : lastTex.get();
        if (!src) return !cachedCropBgra.empty();

        cachedCropBgra.resize(size_t(cw) * size_t(ch) * 4);
        if (!CopyRegionFromTex(src, { cx0, cy0, cw, ch }, cachedCropBgra.data())) return false;
        lastCropX = cx0; lastCropY = cy0; lastCropW = cw; lastCropH = ch;
        return true;
    }

    WindowCapResult ReadRect(int screenX, int screenY, int capW, int capH, uint8_t* outBgra) {
        if (capW <= 0 || capH <= 0 || !outBgra) return WindowCapResult::Failed;
        com_ptr<ID3D11Texture2D> newTex;
        Capture::Direct3D11CaptureFrame liveFrame{ nullptr };
        if (!AcquireLatestFrame(newTex, liveFrame)) return WindowCapResult::WaitingFrame;
        struct FrameClose { Capture::Direct3D11CaptureFrame& f; ~FrameClose() { if (f) f.Close(); } } fc{ liveFrame };

        int originX = 0, originY = 0;
        GetAlignedOrigin(originX, originY);

        int tw = static_cast<int>(texW);
        int th = static_cast<int>(texH);
        int lx = screenX - originX;
        int ly = screenY - originY;

        int cx0 = std::clamp(lx, 0, tw);
        int cy0 = std::clamp(ly, 0, th);
        int cx1 = std::clamp(lx + capW, 0, tw);
        int cy1 = std::clamp(ly + capH, 0, th);
        int cw = cx1 - cx0;
        int ch = cy1 - cy0;
        if (cw <= 0 || ch <= 0) {
            std::memset(outBgra, 0, size_t(capW) * size_t(capH) * 4);
            return WindowCapResult::Ok;
        }

        if (newTex && (cx0 != lastCropX || cy0 != lastCropY || cw != lastCropW || ch != lastCropH || !lastTex)) {
            EnsureCachedBackupTex(newTex.get());
        }
        if (!ReadCropToCache(newTex.get(), cx0, cy0, cw, ch)) return WindowCapResult::Failed;

        if (cw == capW && ch == capH) {
            std::memcpy(outBgra, cachedCropBgra.data(), size_t(capW) * size_t(capH) * 4);
            return WindowCapResult::Ok;
        }

        int dstOffX = cx0 - lx;
        int dstOffY = cy0 - ly;
        for (int y = 0; y < capH; ++y) {
            int sy = std::clamp(y - dstOffY, 0, ch - 1);
            const uint8_t* srcRow = cachedCropBgra.data() + size_t(sy) * size_t(cw) * 4;
            uint8_t* dstRow = outBgra + size_t(y) * size_t(capW) * 4;
            for (int x = 0; x < dstOffX; ++x) std::memcpy(dstRow + size_t(x) * 4, srcRow, 4);
            std::memcpy(dstRow + size_t(dstOffX) * 4, srcRow, size_t(cw) * 4);
            const uint8_t* lastPx = srcRow + size_t(cw - 1) * 4;
            for (int x = dstOffX + cw; x < capW; ++x) std::memcpy(dstRow + size_t(x) * 4, lastPx, 4);
        }
        return WindowCapResult::Ok;
    }

    WindowCapResult CompositeOnto(int screenX, int screenY, int capW, int capH, uint8_t* outBgra, bool isLayered, bool& outCoveredAll) {
        outCoveredAll = false;
        if (capW <= 0 || capH <= 0 || !outBgra) return WindowCapResult::Failed;
        com_ptr<ID3D11Texture2D> newTex;
        Capture::Direct3D11CaptureFrame liveFrame{ nullptr };
        if (!AcquireLatestFrame(newTex, liveFrame)) return WindowCapResult::WaitingFrame;
        struct FrameClose { Capture::Direct3D11CaptureFrame& f; ~FrameClose() { if (f) f.Close(); } } fc{ liveFrame };

        int originX = 0, originY = 0;
        GetAlignedOrigin(originX, originY);

        int tw = static_cast<int>(texW);
        int th = static_cast<int>(texH);
        int lx = screenX - originX;
        int ly = screenY - originY;

        int cx0 = std::clamp(lx, 0, tw);
        int cy0 = std::clamp(ly, 0, th);
        int cx1 = std::clamp(lx + capW, 0, tw);
        int cy1 = std::clamp(ly + capH, 0, th);
        int cw = cx1 - cx0;
        int ch = cy1 - cy0;
        if (cw <= 0 || ch <= 0) return WindowCapResult::Ok;

        if (newTex && (cx0 != lastCropX || cy0 != lastCropY || cw != lastCropW || ch != lastCropH || !lastTex)) {
            EnsureCachedBackupTex(newTex.get());
        }
        if (!ReadCropToCache(newTex.get(), cx0, cy0, cw, ch)) return WindowCapResult::Failed;

        if (!isLayered && cw == capW && ch == capH) {
            std::memcpy(outBgra, cachedCropBgra.data(), size_t(capW) * size_t(capH) * 4);
            outCoveredAll = true;
            return WindowCapResult::Ok;
        }

        int dstOffX = cx0 - lx;
        int dstOffY = cy0 - ly;
        for (int y = 0; y < ch; ++y) {
            const uint8_t* srcRow = cachedCropBgra.data() + size_t(y) * size_t(cw) * 4;
            uint8_t* dstRow = outBgra + (size_t(dstOffY + y) * size_t(capW) + size_t(dstOffX)) * 4;
            if (!isLayered) {
                std::memcpy(dstRow, srcRow, size_t(cw) * 4);
            }
            else {
                for (int x = 0; x < cw; ++x) {
                    const uint8_t* sp = srcRow + size_t(x) * 4;
                    uint8_t* dp = dstRow + size_t(x) * 4;
                    uint32_t a = sp[3];
                    if (a == 255) {
                        dp[0] = sp[0]; dp[1] = sp[1]; dp[2] = sp[2]; dp[3] = 255;
                    }
                    else if (a > 0) {
                        uint32_t inv = 255 - a;
                        dp[0] = static_cast<uint8_t>(std::min<uint32_t>(255, sp[0] + (dp[0] * inv) / 255));
                        dp[1] = static_cast<uint8_t>(std::min<uint32_t>(255, sp[1] + (dp[1] * inv) / 255));
                        dp[2] = static_cast<uint8_t>(std::min<uint32_t>(255, sp[2] + (dp[2] * inv) / 255));
                        dp[3] = 255;
                    }
                }
            }
        }
        return WindowCapResult::Ok;
    }
};

std::vector<std::unique_ptr<WindowFrameSource>> g_winPool;
std::unordered_map<HWND, std::chrono::steady_clock::time_point> g_failedWinUntil;

WindowFrameSource* GetOrCreatePooledWindowSource(HWND target) {
    if (!target || !IsWindow(target)) return nullptr;
    auto now = std::chrono::steady_clock::now();

    for (auto& s : g_winPool) {
        if (s && s->target == target) {
            s->lastUsed = now;
            return s.get();
        }
    }

    auto failIt = g_failedWinUntil.find(target);
    if (failIt != g_failedWinUntil.end() && now < failIt->second) {
        return nullptr;
    }

    g_winPool.erase(std::remove_if(g_winPool.begin(), g_winPool.end(), [&](const std::unique_ptr<WindowFrameSource>& s) {
        if (!s || !IsWindow(s->target)) return true;
        return std::chrono::duration_cast<std::chrono::milliseconds>(now - s->lastUsed).count() > 2500;
    }), g_winPool.end());

    while (g_winPool.size() >= 4) {
        auto oldest = std::min_element(g_winPool.begin(), g_winPool.end(), [](const auto& a, const auto& b) {
            return a->lastUsed < b->lastUsed;
        });
        g_winPool.erase(oldest);
    }

    if (g_src) {
        g_src.reset();
        g_activeMon = nullptr;
    }

    try {
        auto cand = std::make_unique<WindowFrameSource>();
        cand->Init(target);
        auto* raw = cand.get();
        g_winPool.push_back(std::move(cand));
        g_failedWinUntil.erase(target);
        return raw;
    }
    catch (...) {
        g_failedWinUntil[target] = now + std::chrono::seconds(2);
        return nullptr;
    }
}

void RemovePooledWindowSource(HWND target) {
    g_winPool.erase(std::remove_if(g_winPool.begin(), g_winPool.end(), [&](const std::unique_ptr<WindowFrameSource>& s) {
        return !s || s->target == target;
    }), g_winPool.end());
    g_failedWinUntil[target] = std::chrono::steady_clock::now() + std::chrono::seconds(2);
}

struct WallpaperCache {
    HMONITOR mon = nullptr;
    RECT bounds{};
    std::wstring path;
    DESKTOP_WALLPAPER_POSITION pos = DWPOS_FILL;
    COLORREF bgColor = RGB(20, 20, 26);
    int w = 0, h = 0;
    std::vector<uint8_t> bgra;
    std::chrono::steady_clock::time_point lastCheck = std::chrono::steady_clock::now() - std::chrono::seconds(60);

    bool Ensure(HMONITOR targetMon) {
        if (!targetMon) return false;
        RECT curBounds{};
        if (!MonitorBoundsForHandle(targetMon, &curBounds)) return false;
        int mw = curBounds.right - curBounds.left;
        int mh = curBounds.bottom - curBounds.top;
        if (mw <= 0 || mh <= 0) return false;

        auto now = std::chrono::steady_clock::now();
        if (mon == targetMon && w == mw && h == mh && !bgra.empty() &&
            std::chrono::duration_cast<std::chrono::seconds>(now - lastCheck).count() < 5) {
            return true;
        }
        lastCheck = now;

        std::wstring newPath;
        DESKTOP_WALLPAPER_POSITION newPos = DWPOS_FILL;
        COLORREF newBg = RGB(20, 20, 26);

        com_ptr<IDesktopWallpaper> dw;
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

        if (mon == targetMon && w == mw && h == mh && !bgra.empty() &&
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

        bgra.resize(size_t(mw) * size_t(mh) * 4);
        uint8_t br = GetRValue(bgColor), bg = GetGValue(bgColor), bb = GetBValue(bgColor);
        for (size_t i = 0; i < size_t(mw) * size_t(mh); ++i) {
            bgra[i * 4 + 0] = bb;
            bgra[i * 4 + 1] = bg;
            bgra[i * 4 + 2] = br;
            bgra[i * 4 + 3] = 255;
        }

        if (path.empty()) return true;

        try {
            com_ptr<IWICImagingFactory> wic;
            if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.put()))) || !wic) {
                return true;
            }
            com_ptr<IWICBitmapDecoder> dec;
            if (FAILED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, dec.put())) || !dec) {
                return true;
            }
            com_ptr<IWICBitmapFrameDecode> frame;
            if (FAILED(dec->GetFrame(0, frame.put())) || !frame) return true;

            UINT iw = 0, ih = 0;
            frame->GetSize(&iw, &ih);
            if (iw == 0 || ih == 0) return true;

            double scaleX = double(mw) / double(iw);
            double scaleY = double(mh) / double(ih);
            int drawW = mw, drawH = mh;
            if (pos == DWPOS_FILL || pos == DWPOS_SPAN) {
                double s = std::max(scaleX, scaleY);
                drawW = std::max(1, int(std::round(iw * s)));
                drawH = std::max(1, int(std::round(ih * s)));
            }
            else if (pos == DWPOS_FIT) {
                double s = std::min(scaleX, scaleY);
                drawW = std::max(1, int(std::round(iw * s)));
                drawH = std::max(1, int(std::round(ih * s)));
            }
            else if (pos == DWPOS_CENTER || pos == DWPOS_TILE) {
                drawW = int(iw);
                drawH = int(ih);
            }

            com_ptr<IWICBitmapScaler> scaler;
            wic->CreateBitmapScaler(scaler.put());
            scaler->Initialize(frame.get(), UINT(drawW), UINT(drawH), WICBitmapInterpolationModeFant);

            com_ptr<IWICFormatConverter> conv;
            wic->CreateFormatConverter(conv.put());
            conv->Initialize(scaler.get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);

            std::vector<uint8_t> scaled(size_t(drawW) * size_t(drawH) * 4);
            if (FAILED(conv->CopyPixels(nullptr, UINT(drawW * 4), UINT(scaled.size()), scaled.data()))) {
                return true;
            }

            if (pos == DWPOS_TILE) {
                for (int y = 0; y < mh; ++y) {
                    int sy = y % drawH;
                    uint8_t* dstRow = bgra.data() + size_t(y) * size_t(mw) * 4;
                    const uint8_t* srcRow = scaled.data() + size_t(sy) * size_t(drawW) * 4;
                    for (int x = 0; x < mw; ++x) {
                        std::memcpy(dstRow + size_t(x) * 4, srcRow + size_t(x % drawW) * 4, 4);
                    }
                }
            }
            else {
                int offX = (mw - drawW) / 2;
                int offY = (mh - drawH) / 2;
                for (int y = 0; y < mh; ++y) {
                    int sy = y - offY;
                    if (sy < 0 || sy >= drawH) continue;
                    int dstX0 = std::max(0, offX);
                    int dstX1 = std::min(mw, offX + drawW);
                    int copyW = dstX1 - dstX0;
                    if (copyW <= 0) continue;
                    int srcX0 = dstX0 - offX;
                    std::memcpy(
                        bgra.data() + (size_t(y) * size_t(mw) + size_t(dstX0)) * 4,
                        scaled.data() + (size_t(sy) * size_t(drawW) + size_t(srcX0)) * 4,
                        size_t(copyW) * 4);
                }
            }
        }
        catch (...) {}
        return true;
    }

    void FillRegion(int screenX, int screenY, int capW, int capH, uint8_t* outBgra) const {
        if (w <= 0 || h <= 0 || bgra.empty()) {
            std::memset(outBgra, 24, size_t(capW) * size_t(capH) * 4);
            return;
        }
        int lx = screenX - bounds.left;
        int ly = screenY - bounds.top;
        for (int y = 0; y < capH; ++y) {
            int sy = std::clamp(ly + y, 0, h - 1);
            const uint8_t* srcRow = bgra.data() + size_t(sy) * size_t(w) * 4;
            uint8_t* dstRow = outBgra + size_t(y) * size_t(capW) * 4;
            int cx0 = std::clamp(lx, 0, w);
            int cx1 = std::clamp(lx + capW, 0, w);
            int cw = cx1 - cx0;
            if (cw == capW) {
                std::memcpy(dstRow, srcRow + size_t(cx0) * 4, size_t(capW) * 4);
            }
            else {
                for (int x = 0; x < capW; ++x) {
                    int sx = std::clamp(lx + x, 0, w - 1);
                    std::memcpy(dstRow + size_t(x) * 4, srcRow + size_t(sx) * 4, 4);
                }
            }
        }
    }
};

WallpaperCache g_wpCache;

struct HitWindowInfo {
    HWND hwnd = nullptr;
    bool isLayered = false;
};

void CollectWindowsBehindOverlay(HWND overlayHwnd, const RECT& capRect, std::vector<HitWindowInfo>& outHits, bool& outFullyCovered) {
    static std::vector<HitWindowInfo> s_cachedHits;
    static bool s_cachedFull = false;
    static RECT s_cachedCapRect{};
    static HWND s_cachedFg = nullptr;
    static auto s_lastWalk = std::chrono::steady_clock::now() - std::chrono::seconds(10);

    auto now = std::chrono::steady_clock::now();
    HWND fgNow = GetForegroundWindow();
    bool sameRect = (capRect.left == s_cachedCapRect.left && capRect.top == s_cachedCapRect.top &&
        capRect.right == s_cachedCapRect.right && capRect.bottom == s_cachedCapRect.bottom);
    if (sameRect && fgNow == s_cachedFg &&
        std::chrono::duration_cast<std::chrono::milliseconds>(now - s_lastWalk).count() < 16) {
        bool allAlive = true;
        for (const auto& h : s_cachedHits) {
            if (!IsWindow(h.hwnd) || !IsWindowVisible(h.hwnd) || IsIconic(h.hwnd)) { allAlive = false; break; }
        }
        if (allAlive) {
            outHits = s_cachedHits;
            outFullyCovered = s_cachedFull;
            return;
        }
    }
    s_lastWalk = now;
    s_cachedCapRect = capRect;
    s_cachedFg = fgNow;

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
            if (GetLayeredWindowAttributes(w, nullptr, &alpha, &flags) && (flags & LWA_ALPHA) && alpha == 0) {
                continue;
            }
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
        if ((ex & WS_EX_TOOLWINDOW) && (ex & WS_EX_TRANSPARENT)) {
            continue;
        }

        RECT wr{};
        if (FAILED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &wr, sizeof(wr)))) {
            if (!GetWindowRect(w, &wr)) continue;
        }
        if (wr.right - wr.left < 8 || wr.bottom - wr.top < 8) continue;

        if (wr.right <= capRect.left || wr.left >= capRect.right ||
            wr.bottom <= capRect.top || wr.top >= capRect.bottom) {
            continue;
        }

        outHits.push_back({ w, isLayered });
        if (!isLayered &&
            wr.left <= capRect.left && wr.top <= capRect.top &&
            wr.right >= capRect.right && wr.bottom >= capRect.bottom) {
            outFullyCovered = true;
            break;
        }
        if (outHits.size() >= 4) break;
    }
    s_cachedHits = outHits;
    s_cachedFull = outFullyCovered;
}

bool EnsureSourceForMonitor(HMONITOR mon) {
    if (!mon) return false;
    if (g_src && g_activeMon == mon) {
        RECT curBounds{};
        if (MonitorBoundsForHandle(mon, &curBounds) &&
            (curBounds.right - curBounds.left) == g_src->width &&
            (curBounds.bottom - curBounds.top) == g_src->height) {
            return true;
        }
        g_src.reset();
    }

    auto now = std::chrono::steady_clock::now();
    if (g_activeMon == mon &&
        std::chrono::duration_cast<std::chrono::milliseconds>(now - g_lastReinitTry).count() < 250) {
        return false;
    }
    if (g_activeMon != mon) {
        g_skipDxgiForMonitor = false;
    }
    g_lastReinitTry = now;
    g_src.reset();
    g_activeMon = mon;

    const int modesToTry[3] = { 2, 1, 0 };
    for (int m : modesToTry) {
        if (m == 2 && g_skipDxgiForMonitor) continue;
        try {
            auto candidate = std::make_unique<FrameSource>();
            candidate->Init(m, mon);
            g_src = std::move(candidate);
            return true;
        }
        catch (...) {
            continue;
        }
    }
    return false;
}

}

bool CaptureRegionBGRA(HWND refWindow, int screenX, int screenY, int capW, int capH, uint8_t* outBgra) {
    if (capW <= 0 || capH <= 0 || !outBgra) return false;
    if (!g_winPool.empty()) {
        g_winPool.clear();
    }

    POINT centerPt{ screenX + capW / 2, screenY + capH / 2 };
    HMONITOR mon = MonitorFromPoint(centerPt, MONITOR_DEFAULTTONEAREST);
    if (!mon && refWindow) mon = MonitorFromWindow(refWindow, MONITOR_DEFAULTTOPRIMARY);
    if (!EnsureSourceForMonitor(mon)) return false;

    try {
        return g_src->ReadRect(screenX, screenY, capW, capH, outBgra);
    }
    catch (const winrt::hresult_error& e) {
        if (g_src && g_src->mode == 2 && e.code() == E_NOTIMPL) {

            g_skipDxgiForMonitor = true;
        }
        g_src.reset();
        g_lastReinitTry = std::chrono::steady_clock::now() - std::chrono::seconds(1);
        if (EnsureSourceForMonitor(mon)) {
            try {
                return g_src->ReadRect(screenX, screenY, capW, capH, outBgra);
            }
            catch (...) {
                g_src.reset();
            }
        }
        return false;
    }
    catch (...) {

        g_src.reset();
        g_lastReinitTry = std::chrono::steady_clock::now() - std::chrono::seconds(1);
        if (EnsureSourceForMonitor(mon)) {
            try {
                return g_src->ReadRect(screenX, screenY, capW, capH, outBgra);
            }
            catch (...) {
                g_src.reset();
            }
        }
        return false;
    }
}

WindowCapResult CaptureWindowRegionBGRA(HWND targetWindow, int screenX, int screenY, int capW, int capH, uint8_t* outBgra) {
    if (!targetWindow || capW <= 0 || capH <= 0 || !outBgra) return WindowCapResult::Failed;
    WindowFrameSource* src = GetOrCreatePooledWindowSource(targetWindow);
    if (!src) return WindowCapResult::Failed;
    try {
        return src->ReadRect(screenX, screenY, capW, capH, outBgra);
    }
    catch (...) {
        RemovePooledWindowSource(targetWindow);
        return WindowCapResult::Failed;
    }
}

WindowCapResult CaptureBehindOverlayBGRA(HWND overlayHwnd, int screenX, int screenY, int capW, int capH, uint8_t* outBgra) {
    if (capW <= 0 || capH <= 0 || !outBgra) return WindowCapResult::Failed;
    if (g_borderlessWgcChecked && !g_borderlessWgcSupported) return WindowCapResult::Failed;

    POINT centerPt{ screenX + capW / 2, screenY + capH / 2 };
    HMONITOR mon = MonitorFromPoint(centerPt, MONITOR_DEFAULTTONEAREST);
    if (!mon && overlayHwnd) mon = MonitorFromWindow(overlayHwnd, MONITOR_DEFAULTTOPRIMARY);

    RECT capRect{ screenX, screenY, screenX + capW, screenY + capH };
    std::vector<HitWindowInfo> hits;
    bool fullyCovered = false;
    CollectWindowsBehindOverlay(overlayHwnd, capRect, hits, fullyCovered);

    if (fullyCovered && hits.size() == 1) {
        WindowFrameSource* src = GetOrCreatePooledWindowSource(hits[0].hwnd);
        if (src) {
            try {
                bool covered = false;
                auto res = src->CompositeOnto(screenX, screenY, capW, capH, outBgra, false, covered);
                if (res == WindowCapResult::Ok && covered) return WindowCapResult::Ok;
                if (res == WindowCapResult::WaitingFrame) {
                    if (g_wpCache.Ensure(mon)) g_wpCache.FillRegion(screenX, screenY, capW, capH, outBgra);
                    return WindowCapResult::Ok;
                }
            }
            catch (...) {
                RemovePooledWindowSource(hits[0].hwnd);
            }
        }
        if (g_borderlessWgcChecked && !g_borderlessWgcSupported) return WindowCapResult::Failed;
    }

    if (g_wpCache.Ensure(mon)) {
        g_wpCache.FillRegion(screenX, screenY, capW, capH, outBgra);
    }
    else {
        std::memset(outBgra, 24, size_t(capW) * size_t(capH) * 4);
    }

    for (auto it = hits.rbegin(); it != hits.rend(); ++it) {
        WindowFrameSource* src = GetOrCreatePooledWindowSource(it->hwnd);
        if (!src) {
            if (g_borderlessWgcChecked && !g_borderlessWgcSupported) return WindowCapResult::Failed;
            continue;
        }
        try {
            bool covered = false;
            src->CompositeOnto(screenX, screenY, capW, capH, outBgra, it->isLayered, covered);
        }
        catch (...) {
            RemovePooledWindowSource(it->hwnd);
        }
    }
    return WindowCapResult::Ok;
}

int GetActiveMode() {
    if (!g_winPool.empty()) return 3;
    return g_src ? g_src->mode : -1;
}

void Shutdown() {
    g_winPool.clear();
    g_failedWinUntil.clear();
    g_sharedGpu = nullptr;
    g_sharedCtx = nullptr;
    g_sharedDev = nullptr;
    g_src.reset();
    g_activeMon = nullptr;
    g_skipDxgiForMonitor = false;
}

}
