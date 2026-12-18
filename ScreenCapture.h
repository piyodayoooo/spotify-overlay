#pragma once
#include <windows.h>
#include <cstdint>

namespace ScreenCapture {
    enum class WindowCapResult {
        Ok = 0,
        WaitingFrame = 1,
        Failed = 2
    };

    bool CaptureRegionBGRA(HWND refWindow, int screenX, int screenY, int capW, int capH, uint8_t* outBgra);

    WindowCapResult CaptureWindowRegionBGRA(HWND targetWindow, int screenX, int screenY, int capW, int capH, uint8_t* outBgra);

    WindowCapResult CaptureBehindOverlayBGRA(HWND overlayHwnd, int screenX, int screenY, int capW, int capH, uint8_t* outBgra);

    int GetActiveMode();

    void Shutdown();
}
