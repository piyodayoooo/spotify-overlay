#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <cstdint>

namespace DeepGlowEngine {

struct GlowParams {
    float radius = 42.0f;
    float exposure = 1.35f;
    float threshold = 0.0f;
    float thresholdSmooth = 0.18f;
    float falloff = 0.85f;
    float preSaturation = 1.0f;
    float postSaturation = 1.15f;
    float glowSaturation = 1.10f;
    float tintR = 1.0f, tintG = 1.0f, tintB = 1.0f;
    float tintStrength = 0.0f;
    float haloTintR = 1.0f, haloTintG = 1.0f, haloTintB = 1.0f;
    float haloTintStrength = 0.0f;
    float highlightRollOff = 0.42f;
    float coreColorPreserve = 0.55f;
    float darkAreaBias = 0.0f;
    bool useAlphaForText = true;
    bool glowOnly = true;
    bool fastHalfRes = true;
    bool unmultAlpha = false;
};

bool RenderSimulationBGRA(const uint8_t* srcBgra, uint8_t* dstBgra, int w, int h, const GlowParams& params);

bool RenderOfxBGRA(const uint8_t* srcBgra, uint8_t* dstBgra, int w, int h, const GlowParams& params, bool* outUsedOfx = nullptr);

bool IsOfxAvailable();

const char* GetOfxStatusMessage();

void ConfigureSaturation(GlowParams& gp, float sat01,
                         float accR, float accG, float accB,
                         float bgR, float bgG, float bgB);

void ScreenCompositeGlowBGRA(uint8_t* baseBgra, const uint8_t* glowBgra, int w, int h,
                             bool expandIntoTransparent, const uint8_t* emitterBgra = nullptr);

void ScreenCompositeInterpolatedGlowBGRA(uint8_t* baseBgra,
                                         const uint8_t* prevGlowBgra, int prevW, int prevH,
                                         const uint8_t* currGlowBgra, int currW, int currH,
                                         float t, int w, int h,
                                         bool expandIntoTransparent,
                                         const uint8_t* emitterBgra = nullptr,
                                         int emitterW = 0, int emitterH = 0);

void Shutdown();

}
