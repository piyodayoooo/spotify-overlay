#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstdint>

namespace BackdropCompositor {

    bool Initialize(HWND hwnd);

    bool IsActive();

    bool Present(
        const uint8_t* bgraPixels, int width, int height,
        int screenX, int screenY,
        bool showBlur, bool showRawBackdrop, HWND gameWindow, bool clipToRoundedCard,
        float cardLeft, float cardRight, float exactCardH, float cardRadius,
        float blurStdDev, float offsetY, float globalAlpha,
        bool isGameActive);

    void ReleaseCaptureSessions();

    void SetHidden();

    void Shutdown();
}
