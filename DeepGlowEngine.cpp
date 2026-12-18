#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "DeepGlowEngine.h"

#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace DeepGlowEngine {

namespace {

constexpr float kPi = 3.14159265358979323846f;

struct RGBA {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 0.0f;
};

inline float clampf(float x, float lo, float hi) {
    return (x < lo) ? lo : ((x > hi) ? hi : x);
}

inline float smoothstep(float e0, float e1, float x) {
    if (e1 <= e0) return (x >= e1) ? 1.0f : 0.0f;
    float t = clampf((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float luminanceRec709(float r, float g, float b) {
    return 0.2126f * r + 0.7152f * g + 0.0722f * b;
}

inline float filmicRollOff(float x, float rollOff, float ceiling) {
    if (x <= 0.0f) return 0.0f;
    if (rollOff <= 1e-4f) return x;
    const float kneeStart = ceiling * (1.0f - rollOff * 0.75f);
    if (x <= kneeStart) return x;
    const float head = std::max(1e-4f, ceiling - kneeStart);
    const float over = (x - kneeStart) / head;
    return kneeStart + head * (1.0f - std::exp(-over));
}

struct ImageBuffer {
    int width = 0;
    int height = 0;
    std::vector<RGBA> data;

    ImageBuffer() = default;
    ImageBuffer(int w, int h) : width(w), height(h), data(static_cast<size_t>(std::max(0, w)) * std::max(0, h)) {}

    void resize(int w, int h) {
        width = std::max(0, w);
        height = std::max(0, h);
        data.resize(static_cast<size_t>(width) * height);
    }

    inline RGBA sampleBilinear(float fx, float fy) const {
        fx = clampf(fx, 0.0f, static_cast<float>(width - 1));
        fy = clampf(fy, 0.0f, static_cast<float>(height - 1));
        int x0 = static_cast<int>(fx);
        int y0 = static_cast<int>(fy);
        int x1 = std::min(x0 + 1, width - 1);
        int y1 = std::min(y0 + 1, height - 1);
        float tx = fx - static_cast<float>(x0);
        float ty = fy - static_cast<float>(y0);
        float omx = 1.0f - tx;
        float omy = 1.0f - ty;
        float w00 = omx * omy;
        float w10 = tx * omy;
        float w01 = omx * ty;
        float w11 = tx * ty;
        const RGBA* r0 = &data[static_cast<size_t>(y0) * width];
        const RGBA* r1 = &data[static_cast<size_t>(y1) * width];
        const RGBA& c00 = r0[x0];
        const RGBA& c10 = r0[x1];
        const RGBA& c01 = r1[x0];
        const RGBA& c11 = r1[x1];
        return RGBA{
            c00.r * w00 + c10.r * w10 + c01.r * w01 + c11.r * w11,
            c00.g * w00 + c10.g * w10 + c01.g * w01 + c11.g * w11,
            c00.b * w00 + c10.b * w10 + c01.b * w01 + c11.b * w11,
            c00.a * w00 + c10.a * w10 + c01.a * w01 + c11.a * w11
        };
    }
};

class FastGammaLUT {
public:
    void configure(float gamma) {
        gamma = std::max(0.1f, gamma);
        if (m_configured && std::fabs(m_gamma - gamma) < 1e-4f) return;
        m_gamma = gamma;
        m_invGamma = 1.0f / gamma;
        for (int i = 0; i < kSize; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(kSize - 1);
            m_toLin[i] = std::pow(t, m_gamma);
            m_toGam[i] = std::pow(t, m_invGamma);
        }
        m_configured = true;
    }

    inline float toLinear(float x) const {
        if (x <= 0.0f) return 0.0f;
        if (x >= 1.0f) return std::pow(x, m_gamma);
        float f = x * static_cast<float>(kSize - 1);
        int i = static_cast<int>(f);
        float t = f - static_cast<float>(i);
        return m_toLin[i] + (m_toLin[i + 1] - m_toLin[i]) * t;
    }

    inline float toGamma(float x) const {
        if (x <= 0.0f) return 0.0f;
        if (x >= 1.0f) return std::pow(x, m_invGamma);
        float f = x * static_cast<float>(kSize - 1);
        int i = static_cast<int>(f);
        float t = f - static_cast<float>(i);
        return m_toGam[i] + (m_toGam[i + 1] - m_toGam[i]) * t;
    }

private:
    static constexpr int kSize = 2048;
    bool m_configured = false;
    float m_gamma = 2.2f;
    float m_invGamma = 1.0f / 2.2f;
    std::array<float, kSize + 1> m_toLin{};
    std::array<float, kSize + 1> m_toGam{};
};

void tentBlur3x3(const ImageBuffer& src, ImageBuffer& dst, ImageBuffer& tmp) {
    const int w = src.width;
    const int h = src.height;
    tmp.resize(w, h);
    dst.resize(w, h);
    if (w <= 0 || h <= 0) return;

    for (int y = 0; y < h; ++y) {
        const RGBA* sRow = &src.data[static_cast<size_t>(y) * w];
        RGBA* tRow = &tmp.data[static_cast<size_t>(y) * w];
        for (int x = 0; x < w; ++x) {
            const RGBA& cL = sRow[std::max(0, x - 1)];
            const RGBA& cC = sRow[x];
            const RGBA& cR = sRow[std::min(w - 1, x + 1)];
            tRow[x] = RGBA{
                cL.r * 0.25f + cC.r * 0.50f + cR.r * 0.25f,
                cL.g * 0.25f + cC.g * 0.50f + cR.g * 0.25f,
                cL.b * 0.25f + cC.b * 0.50f + cR.b * 0.25f,
                cL.a * 0.25f + cC.a * 0.50f + cR.a * 0.25f
            };
        }
    }
    for (int y = 0; y < h; ++y) {
        const RGBA* rU = &tmp.data[static_cast<size_t>(std::max(0, y - 1)) * w];
        const RGBA* rC = &tmp.data[static_cast<size_t>(y) * w];
        const RGBA* rD = &tmp.data[static_cast<size_t>(std::min(h - 1, y + 1)) * w];
        RGBA* dRow = &dst.data[static_cast<size_t>(y) * w];
        for (int x = 0; x < w; ++x) {
            dRow[x] = RGBA{
                rU[x].r * 0.25f + rC[x].r * 0.50f + rD[x].r * 0.25f,
                rU[x].g * 0.25f + rC[x].g * 0.50f + rD[x].g * 0.25f,
                rU[x].b * 0.25f + rC[x].b * 0.50f + rD[x].b * 0.25f,
                rU[x].a * 0.25f + rC[x].a * 0.50f + rD[x].a * 0.25f
            };
        }
    }
}

void gaussianBlurSeparable(const ImageBuffer& src, ImageBuffer& dst, ImageBuffer& tmp, float sigmaX, float sigmaY) {
    const int w = src.width;
    const int h = src.height;
    tmp.resize(w, h);
    dst.resize(w, h);
    if (w <= 0 || h <= 0) return;

    auto buildKernel = [](float sigma, std::vector<float>& k) {
        int rad = std::clamp(static_cast<int>(std::ceil(sigma * 2.6f)), 1, 16);
        k.resize(static_cast<size_t>(rad * 2 + 1));
        float sum = 0.0f;
        float inv2s2 = 1.0f / (2.0f * std::max(0.1f, sigma) * std::max(0.1f, sigma));
        for (int i = -rad; i <= rad; ++i) {
            float v = std::exp(-static_cast<float>(i * i) * inv2s2);
            k[i + rad] = v;
            sum += v;
        }
        float inv = 1.0f / std::max(1e-6f, sum);
        for (float& v : k) v *= inv;
        return rad;
    };

    std::vector<float> kx, ky;
    int rx = buildKernel(sigmaX, kx);
    int ry = buildKernel(sigmaY, ky);

    for (int y = 0; y < h; ++y) {
        const RGBA* sRow = &src.data[static_cast<size_t>(y) * w];
        RGBA* tRow = &tmp.data[static_cast<size_t>(y) * w];
        for (int x = 0; x < w; ++x) {
            float r = 0, g = 0, b = 0, a = 0;
            for (int i = -rx; i <= rx; ++i) {
                const RGBA& c = sRow[std::clamp(x + i, 0, w - 1)];
                float wt = kx[i + rx];
                r += c.r * wt; g += c.g * wt; b += c.b * wt; a += c.a * wt;
            }
            tRow[x] = RGBA{ r, g, b, a };
        }
    }
    for (int y = 0; y < h; ++y) {
        RGBA* dRow = &dst.data[static_cast<size_t>(y) * w];
        for (int x = 0; x < w; ++x) {
            float r = 0, g = 0, b = 0, a = 0;
            for (int i = -ry; i <= ry; ++i) {
                const RGBA& c = tmp.data[static_cast<size_t>(std::clamp(y + i, 0, h - 1)) * w + x];
                float wt = ky[i + ry];
                r += c.r * wt; g += c.g * wt; b += c.b * wt; a += c.a * wt;
            }
            dRow[x] = RGBA{ r, g, b, a };
        }
    }
}

void downsampleSmoothFast(const ImageBuffer& src, ImageBuffer& dst, ImageBuffer& tmp1, ImageBuffer& tmp2) {
    const int sw = src.width;
    const int sh = src.height;
    const int dw = std::max(1, (sw + 1) / 2);
    const int dh = std::max(1, (sh + 1) / 2);
    tmp1.resize(dw, dh);
    for (int y = 0; y < dh; ++y) {
        int y0 = std::min(y * 2, sh - 1);
        int y1 = std::min(y * 2 + 1, sh - 1);
        const RGBA* r0 = &src.data[static_cast<size_t>(y0) * sw];
        const RGBA* r1 = &src.data[static_cast<size_t>(y1) * sw];
        RGBA* out = &tmp1.data[static_cast<size_t>(y) * dw];
        for (int x = 0; x < dw; ++x) {
            int x0 = std::min(x * 2, sw - 1);
            int x1 = std::min(x * 2 + 1, sw - 1);
            const RGBA& a = r0[x0];
            const RGBA& b = r0[x1];
            const RGBA& c = r1[x0];
            const RGBA& d = r1[x1];
            out[x] = RGBA{
                (a.r + b.r + c.r + d.r) * 0.25f,
                (a.g + b.g + c.g + d.g) * 0.25f,
                (a.b + b.b + c.b + d.b) * 0.25f,
                (a.a + b.a + c.a + d.a) * 0.25f
            };
        }
    }
    tentBlur3x3(tmp1, dst, tmp2);
}

void upsampleTentBlendFast(const ImageBuffer& src, ImageBuffer& dst,
                           ImageBuffer& tmp1, ImageBuffer& tmp2, ImageBuffer& blurredUp,
                           float srcWeight, float dstWeight,
                           float tintR, float tintG, float tintB) {
    const int dw = dst.width;
    const int dh = dst.height;
    const float scaleX = static_cast<float>(src.width) / static_cast<float>(dw);
    const float scaleY = static_cast<float>(src.height) / static_cast<float>(dh);

    tmp1.resize(dw, dh);
    for (int y = 0; y < dh; ++y) {
        const float fy = (static_cast<float>(y) + 0.5f) * scaleY - 0.5f;
        RGBA* out = &tmp1.data[static_cast<size_t>(y) * dw];
        for (int x = 0; x < dw; ++x) {
            const float fx = (static_cast<float>(x) + 0.5f) * scaleX - 0.5f;
            out[x] = src.sampleBilinear(fx, fy);
        }
    }
    tentBlur3x3(tmp1, blurredUp, tmp2);

    const float wR = srcWeight * tintR;
    const float wG = srcWeight * tintG;
    const float wB = srcWeight * tintB;
    const size_t n = static_cast<size_t>(dw) * dh;
    for (size_t i = 0; i < n; ++i) {
        dst.data[i].r = dst.data[i].r * dstWeight + blurredUp.data[i].r * wR;
        dst.data[i].g = dst.data[i].g * dstWeight + blurredUp.data[i].g * wG;
        dst.data[i].b = dst.data[i].b * dstWeight + blurredUp.data[i].b * wB;
        dst.data[i].a = dst.data[i].a * dstWeight + blurredUp.data[i].a * srcWeight;
    }
}

void premulBgraToStraightRgba(const uint8_t* srcBgra, float* dstRgba, int w, int h) {
    const size_t n = static_cast<size_t>(w) * h;
    constexpr float inv255 = 1.0f / 255.0f;
    for (size_t i = 0; i < n; ++i) {
        const uint8_t* s = srcBgra + i * 4;
        float a = static_cast<float>(s[3]) * inv255;
        float* d = dstRgba + i * 4;
        if (a > 1e-4f) {
            float invA = 1.0f / a;
            d[0] = clampf(static_cast<float>(s[2]) * inv255 * invA, 0.0f, 1.0f);
            d[1] = clampf(static_cast<float>(s[1]) * inv255 * invA, 0.0f, 1.0f);
            d[2] = clampf(static_cast<float>(s[0]) * inv255 * invA, 0.0f, 1.0f);
            d[3] = a;
        }
        else {
            d[0] = d[1] = d[2] = d[3] = 0.0f;
        }
    }
}

void glowRgbaToPremulBgra(const float* srcRgba, const float* origRgba, uint8_t* dstBgra, int w, int h, bool glowOnly, bool unmultAlpha) {
    const size_t n = static_cast<size_t>(w) * h;
    for (size_t i = 0; i < n; ++i) {
        const float* s = srcRgba + i * 4;
        float r = clampf(s[0], 0.0f, 1.0f);
        float g = clampf(s[1], 0.0f, 1.0f);
        float b = clampf(s[2], 0.0f, 1.0f);
        float a = clampf(s[3], 0.0f, 1.0f);
        if (glowOnly) {

            a = std::max({ a, r, g, b });
            r = std::min(r, a);
            g = std::min(g, a);
            b = std::min(b, a);
        }
        else if (unmultAlpha && origRgba) {
            float origA = clampf(origRgba[i * 4 + 3], 0.0f, 1.0f);
            if (origA < 0.02f) {
                a = std::max({ a, r, g, b });
                r = std::min(r, a);
                g = std::min(g, a);
                b = std::min(b, a);
            }
            else {
                r *= a; g *= a; b *= a;
            }
        }
        else {
            r *= a; g *= a; b *= a;
        }
        uint8_t* d = dstBgra + i * 4;
        d[0] = static_cast<uint8_t>(std::round(b * 255.0f));
        d[1] = static_cast<uint8_t>(std::round(g * 255.0f));
        d[2] = static_cast<uint8_t>(std::round(r * 255.0f));
        d[3] = static_cast<uint8_t>(std::round(a * 255.0f));
    }
}

struct OfxPropertySetStruct;
typedef OfxPropertySetStruct* OfxPropertySetHandle;
struct OfxImageEffectStruct;
typedef OfxImageEffectStruct* OfxImageEffectHandle;
struct OfxImageClipStruct;
typedef OfxImageClipStruct* OfxImageClipHandle;
struct OfxParamSetStruct;
typedef OfxParamSetStruct* OfxParamSetHandle;
struct OfxParamStruct;
typedef OfxParamStruct* OfxParamHandle;
struct OfxImageMemoryStruct;
typedef OfxImageMemoryStruct* OfxImageMemoryHandle;
struct OfxMutex;
typedef OfxMutex* OfxMutexHandle;

typedef int OfxStatus;
typedef double OfxTime;
struct OfxRangeD { double min, max; };
struct OfxRectD { double x1, y1, x2, y2; };

constexpr OfxStatus kOfxStatOK = 0;
constexpr OfxStatus kOfxStatFailed = 1;
constexpr OfxStatus kOfxStatErrFatal = 2;
constexpr OfxStatus kOfxStatErrUnknown = 3;
constexpr OfxStatus kOfxStatErrBadHandle = 6;
constexpr OfxStatus kOfxStatErrBadIndex = 7;
constexpr OfxStatus kOfxStatErrValue = 8;
constexpr OfxStatus kOfxStatReplyDefault = 14;

struct OfxHost {
    OfxPropertySetHandle host;
    const void* (*fetchSuite)(OfxPropertySetHandle host, const char* suiteName, int suiteVersion);
};

typedef OfxStatus(OfxPluginEntryPoint)(const char* action, const void* handle, OfxPropertySetHandle inArgs, OfxPropertySetHandle outArgs);

struct OfxPlugin {
    const char* pluginApi;
    int apiVersion;
    const char* pluginIdentifier;
    unsigned int pluginVersionMajor;
    unsigned int pluginVersionMinor;
    void (*setHost)(OfxHost* host);
    OfxPluginEntryPoint* mainEntry;
};

struct OfxPropertySuiteV1 {
    OfxStatus (*propSetPointer)(OfxPropertySetHandle, const char*, int, void*);
    OfxStatus (*propSetString)(OfxPropertySetHandle, const char*, int, const char*);
    OfxStatus (*propSetDouble)(OfxPropertySetHandle, const char*, int, double);
    OfxStatus (*propSetInt)(OfxPropertySetHandle, const char*, int, int);
    OfxStatus (*propSetPointerN)(OfxPropertySetHandle, const char*, int, void* const*);
    OfxStatus (*propSetStringN)(OfxPropertySetHandle, const char*, int, const char* const*);
    OfxStatus (*propSetDoubleN)(OfxPropertySetHandle, const char*, int, const double*);
    OfxStatus (*propSetIntN)(OfxPropertySetHandle, const char*, int, const int*);
    OfxStatus (*propGetPointer)(OfxPropertySetHandle, const char*, int, void**);
    OfxStatus (*propGetString)(OfxPropertySetHandle, const char*, int, char**);
    OfxStatus (*propGetDouble)(OfxPropertySetHandle, const char*, int, double*);
    OfxStatus (*propGetInt)(OfxPropertySetHandle, const char*, int, int*);
    OfxStatus (*propGetPointerN)(OfxPropertySetHandle, const char*, int, void**);
    OfxStatus (*propGetStringN)(OfxPropertySetHandle, const char*, int, char**);
    OfxStatus (*propGetDoubleN)(OfxPropertySetHandle, const char*, int, double*);
    OfxStatus (*propGetIntN)(OfxPropertySetHandle, const char*, int, int*);
    OfxStatus (*propReset)(OfxPropertySetHandle, const char*);
    OfxStatus (*propGetDimension)(OfxPropertySetHandle, const char*, int*);
};

struct OfxParameterSuiteV1 {
    OfxStatus (*paramDefine)(OfxParamSetHandle, const char*, const char*, OfxPropertySetHandle*);
    OfxStatus (*paramGetHandle)(OfxParamSetHandle, const char*, OfxParamHandle*, OfxPropertySetHandle*);
    OfxStatus (*paramSetGetPropertySet)(OfxParamSetHandle, OfxPropertySetHandle*);
    OfxStatus (*paramGetPropertySet)(OfxParamHandle, OfxPropertySetHandle*);
    OfxStatus (*paramGetValue)(OfxParamHandle, ...);
    OfxStatus (*paramGetValueAtTime)(OfxParamHandle, OfxTime, ...);
    OfxStatus (*paramGetDerivative)(OfxParamHandle, OfxTime, ...);
    OfxStatus (*paramGetIntegral)(OfxParamHandle, OfxTime, OfxTime, ...);
    OfxStatus (*paramSetValue)(OfxParamHandle, ...);
    OfxStatus (*paramSetValueAtTime)(OfxParamHandle, OfxTime, ...);
    OfxStatus (*paramGetNumKeys)(OfxParamHandle, unsigned int*);
    OfxStatus (*paramGetKeyTime)(OfxParamHandle, unsigned int, OfxTime*);
    OfxStatus (*paramGetKeyIndex)(OfxParamHandle, OfxTime, int, int*);
    OfxStatus (*paramDeleteKey)(OfxParamHandle, OfxTime);
    OfxStatus (*paramDeleteAllKeys)(OfxParamHandle);
    OfxStatus (*paramCopy)(OfxParamHandle, OfxParamHandle, OfxTime, const OfxRangeD*);
    OfxStatus (*paramEditBegin)(OfxParamSetHandle, const char*);
    OfxStatus (*paramEditEnd)(OfxParamSetHandle);
};

struct OfxImageEffectSuiteV1 {
    OfxStatus (*getPropertySet)(OfxImageEffectHandle, OfxPropertySetHandle*);
    OfxStatus (*getParamSet)(OfxImageEffectHandle, OfxParamSetHandle*);
    OfxStatus (*clipDefine)(OfxImageEffectHandle, const char*, OfxPropertySetHandle*);
    OfxStatus (*clipGetHandle)(OfxImageEffectHandle, const char*, OfxImageClipHandle*, OfxPropertySetHandle*);
    OfxStatus (*clipGetPropertySet)(OfxImageClipHandle, OfxPropertySetHandle*);
    OfxStatus (*clipGetImage)(OfxImageClipHandle, OfxTime, const OfxRectD*, OfxPropertySetHandle*);
    OfxStatus (*clipReleaseImage)(OfxPropertySetHandle);
    OfxStatus (*clipGetRegionOfDefinition)(OfxImageClipHandle, OfxTime, OfxRectD*);
    int (*abort)(OfxImageEffectHandle);
    OfxStatus (*imageMemoryAlloc)(OfxImageEffectHandle, size_t, OfxImageMemoryHandle*);
    OfxStatus (*imageMemoryFree)(OfxImageMemoryHandle);
    OfxStatus (*imageMemoryLock)(OfxImageMemoryHandle, void**);
    OfxStatus (*imageMemoryUnlock)(OfxImageMemoryHandle);
};

struct OfxMemorySuiteV1 {
    OfxStatus (*memoryAlloc)(void*, size_t, void**);
    OfxStatus (*memoryFree)(void*);
};

typedef void(OfxThreadFunctionV1)(unsigned int threadIndex, unsigned int threadMax, void* customArg);

struct OfxMultiThreadSuiteV1 {
    OfxStatus (*multiThread)(OfxThreadFunctionV1, unsigned int, void*);
    OfxStatus (*multiThreadNumCPUs)(unsigned int*);
    OfxStatus (*multiThreadIndex)(unsigned int*);
    int (*multiThreadIsSpawnedThread)(void);
    OfxStatus (*mutexCreate)(OfxMutexHandle*, int);
    OfxStatus (*mutexDestroy)(const OfxMutexHandle);
    OfxStatus (*mutexLock)(const OfxMutexHandle);
    OfxStatus (*mutexUnLock)(const OfxMutexHandle);
    OfxStatus (*mutexTryLock)(const OfxMutexHandle);
};

struct OfxMessageSuiteV1 {
    OfxStatus (*message)(void*, const char*, const char*, const char*, ...);
};

struct OfxPropertySetStruct {
    struct PropVal {
        std::vector<void*> ptrs;
        std::vector<std::string> strs;
        std::vector<double> dbls;
        std::vector<int> ints;
    };
    std::unordered_map<std::string, PropVal> map;

    void setInt(const char* k, int idx, int v) {
        auto& vec = map[k].ints;
        if (idx >= static_cast<int>(vec.size())) vec.resize(idx + 1, 0);
        vec[idx] = v;
    }
    void setDouble(const char* k, int idx, double v) {
        auto& vec = map[k].dbls;
        if (idx >= static_cast<int>(vec.size())) vec.resize(idx + 1, 0.0);
        vec[idx] = v;
    }
    void setString(const char* k, int idx, const char* v) {
        auto& vec = map[k].strs;
        if (idx >= static_cast<int>(vec.size())) vec.resize(idx + 1);
        vec[idx] = v ? v : "";
    }
    void setPointer(const char* k, int idx, void* v) {
        auto& vec = map[k].ptrs;
        if (idx >= static_cast<int>(vec.size())) vec.resize(idx + 1, nullptr);
        vec[idx] = v;
    }
};

struct OfxParamStruct {
    std::string name;
    std::string type;
    OfxPropertySetStruct props;
    double dVal[4]{ 0.0, 0.0, 0.0, 0.0 };
    int iVal = 0;
    std::string sVal;
};

struct OfxParamSetStruct {
    OfxPropertySetStruct props;
    std::unordered_map<std::string, std::unique_ptr<OfxParamStruct>> params;

    OfxParamStruct* getOrCreate(const char* name, const char* type) {
        auto it = params.find(name);
        if (it != params.end()) return it->second.get();
        auto p = std::make_unique<OfxParamStruct>();
        p->name = name;
        p->type = type ? type : "";
        p->props.setString("OfxPropName", 0, name);
        p->props.setString("OfxParamPropType", 0, p->type.c_str());
        OfxParamStruct* raw = p.get();
        params[name] = std::move(p);
        return raw;
    }
};

struct OfxImageClipStruct {
    std::string name;
    OfxPropertySetStruct props;
    void* pixelData = nullptr;
    int width = 0;
    int height = 0;
    int rowBytes = 0;
};

struct OfxImageEffectStruct {
    OfxPropertySetStruct props;
    OfxParamSetStruct paramSet;
    std::unordered_map<std::string, std::unique_ptr<OfxImageClipStruct>> clips;

    OfxImageClipStruct* getOrCreateClip(const char* name) {
        auto it = clips.find(name);
        if (it != clips.end()) return it->second.get();
        auto c = std::make_unique<OfxImageClipStruct>();
        c->name = name;
        c->props.setString("OfxPropName", 0, name);
        c->props.setString("OfxPropLabel", 0, name);
        c->props.setString("OfxImageEffectPropPixelDepth", 0, "OfxBitDepthFloat");
        c->props.setString("OfxImageEffectPropComponents", 0, "OfxImageComponentRGBA");
        c->props.setString("OfxImageClipPropUnmappedPixelDepth", 0, "OfxBitDepthFloat");
        c->props.setString("OfxImageClipPropUnmappedComponents", 0, "OfxImageComponentRGBA");
        c->props.setString("OfxImageEffectPropPreMultiplication", 0, "OfxImageAlphaUnPremultiplied");
        c->props.setString("OfxImageClipPropFieldOrder", 0, "OfxFieldNone");
        c->props.setInt("OfxImageClipPropConnected", 0, 1);
        c->props.setInt("OfxImageClipPropContinuousSamples", 0, 0);
        c->props.setDouble("OfxImagePropPixelAspectRatio", 0, 1.0);
        c->props.setDouble("OfxImageEffectPropFrameRate", 0, 60.0);
        c->props.setDouble("OfxImageEffectPropFrameRange", 0, 0.0);
        c->props.setDouble("OfxImageEffectPropFrameRange", 1, 100000.0);
        c->props.setDouble("OfxImageEffectPropUnmappedFrameRate", 0, 60.0);
        c->props.setDouble("OfxImageEffectPropUnmappedFrameRange", 0, 0.0);
        c->props.setDouble("OfxImageEffectPropUnmappedFrameRange", 1, 100000.0);
        c->props.setInt("OfxImageClipPropThumbnail", 0, 0);
        OfxImageClipStruct* raw = c.get();
        clips[name] = std::move(c);
        return raw;
    }
};

struct OfxImageMemoryStruct {
    void* ptr = nullptr;
};

struct OfxMutex {
    std::recursive_mutex mtx;
};

OfxStatus hostPropSetPointer(OfxPropertySetHandle h, const char* prop, int idx, void* v) {
    if (!h || !prop || idx < 0) return kOfxStatErrBadHandle;
    h->setPointer(prop, idx, v);
    return kOfxStatOK;
}
OfxStatus hostPropSetString(OfxPropertySetHandle h, const char* prop, int idx, const char* v) {
    if (!h || !prop || idx < 0) return kOfxStatErrBadHandle;
    h->setString(prop, idx, v);
    return kOfxStatOK;
}
OfxStatus hostPropSetDouble(OfxPropertySetHandle h, const char* prop, int idx, double v) {
    if (!h || !prop || idx < 0) return kOfxStatErrBadHandle;
    h->setDouble(prop, idx, v);
    return kOfxStatOK;
}
OfxStatus hostPropSetInt(OfxPropertySetHandle h, const char* prop, int idx, int v) {
    if (!h || !prop || idx < 0) return kOfxStatErrBadHandle;
    h->setInt(prop, idx, v);
    return kOfxStatOK;
}
OfxStatus hostPropSetPointerN(OfxPropertySetHandle h, const char* prop, int n, void* const* v) {
    if (!h || !prop || n < 0) return kOfxStatErrBadHandle;
    for (int i = 0; i < n; ++i) h->setPointer(prop, i, v[i]);
    return kOfxStatOK;
}
OfxStatus hostPropSetStringN(OfxPropertySetHandle h, const char* prop, int n, const char* const* v) {
    if (!h || !prop || n < 0) return kOfxStatErrBadHandle;
    for (int i = 0; i < n; ++i) h->setString(prop, i, v[i]);
    return kOfxStatOK;
}
OfxStatus hostPropSetDoubleN(OfxPropertySetHandle h, const char* prop, int n, const double* v) {
    if (!h || !prop || n < 0) return kOfxStatErrBadHandle;
    for (int i = 0; i < n; ++i) h->setDouble(prop, i, v[i]);
    return kOfxStatOK;
}
OfxStatus hostPropSetIntN(OfxPropertySetHandle h, const char* prop, int n, const int* v) {
    if (!h || !prop || n < 0) return kOfxStatErrBadHandle;
    for (int i = 0; i < n; ++i) h->setInt(prop, i, v[i]);
    return kOfxStatOK;
}
OfxStatus hostPropGetPointer(OfxPropertySetHandle h, const char* prop, int idx, void** out) {
    if (!h || !prop || !out) return kOfxStatErrBadHandle;
    auto it = h->map.find(prop);
    if (it == h->map.end() || idx < 0 || idx >= static_cast<int>(it->second.ptrs.size())) { *out = nullptr; return kOfxStatErrUnknown; }
    *out = it->second.ptrs[idx];
    return kOfxStatOK;
}
OfxStatus hostPropGetString(OfxPropertySetHandle h, const char* prop, int idx, char** out) {
    if (!h || !prop || !out) return kOfxStatErrBadHandle;
    auto it = h->map.find(prop);
    if (it == h->map.end() || idx < 0 || idx >= static_cast<int>(it->second.strs.size())) { *out = const_cast<char*>(""); return kOfxStatErrUnknown; }
    *out = const_cast<char*>(it->second.strs[idx].c_str());
    return kOfxStatOK;
}
OfxStatus hostPropGetDouble(OfxPropertySetHandle h, const char* prop, int idx, double* out) {
    if (!h || !prop || !out) return kOfxStatErrBadHandle;
    auto it = h->map.find(prop);
    if (it == h->map.end() || idx < 0 || idx >= static_cast<int>(it->second.dbls.size())) { *out = 0.0; return kOfxStatErrUnknown; }
    *out = it->second.dbls[idx];
    return kOfxStatOK;
}
OfxStatus hostPropGetInt(OfxPropertySetHandle h, const char* prop, int idx, int* out) {
    if (!h || !prop || !out) return kOfxStatErrBadHandle;
    auto it = h->map.find(prop);
    if (it == h->map.end() || idx < 0 || idx >= static_cast<int>(it->second.ints.size())) { *out = 0; return kOfxStatErrUnknown; }
    *out = it->second.ints[idx];
    return kOfxStatOK;
}
OfxStatus hostPropGetPointerN(OfxPropertySetHandle h, const char* prop, int n, void** out) {
    for (int i = 0; i < n; ++i) { OfxStatus s = hostPropGetPointer(h, prop, i, &out[i]); if (s != kOfxStatOK) return s; }
    return kOfxStatOK;
}
OfxStatus hostPropGetStringN(OfxPropertySetHandle h, const char* prop, int n, char** out) {
    for (int i = 0; i < n; ++i) { OfxStatus s = hostPropGetString(h, prop, i, &out[i]); if (s != kOfxStatOK) return s; }
    return kOfxStatOK;
}
OfxStatus hostPropGetDoubleN(OfxPropertySetHandle h, const char* prop, int n, double* out) {
    for (int i = 0; i < n; ++i) { OfxStatus s = hostPropGetDouble(h, prop, i, &out[i]); if (s != kOfxStatOK) return s; }
    return kOfxStatOK;
}
OfxStatus hostPropGetIntN(OfxPropertySetHandle h, const char* prop, int n, int* out) {
    for (int i = 0; i < n; ++i) { OfxStatus s = hostPropGetInt(h, prop, i, &out[i]); if (s != kOfxStatOK) return s; }
    return kOfxStatOK;
}
OfxStatus hostPropReset(OfxPropertySetHandle h, const char* prop) {
    if (!h || !prop) return kOfxStatErrBadHandle;
    h->map.erase(prop);
    return kOfxStatOK;
}
OfxStatus hostPropGetDimension(OfxPropertySetHandle h, const char* prop, int* out) {
    if (!h || !prop || !out) return kOfxStatErrBadHandle;
    auto it = h->map.find(prop);
    if (it == h->map.end()) { *out = 0; return kOfxStatOK; }
    int d = std::max({
        static_cast<int>(it->second.ptrs.size()),
        static_cast<int>(it->second.strs.size()),
        static_cast<int>(it->second.dbls.size()),
        static_cast<int>(it->second.ints.size())
    });
    *out = d;
    return kOfxStatOK;
}

static OfxPropertySuiteV1 g_propSuite = {
    hostPropSetPointer, hostPropSetString, hostPropSetDouble, hostPropSetInt,
    hostPropSetPointerN, hostPropSetStringN, hostPropSetDoubleN, hostPropSetIntN,
    hostPropGetPointer, hostPropGetString, hostPropGetDouble, hostPropGetInt,
    hostPropGetPointerN, hostPropGetStringN, hostPropGetDoubleN, hostPropGetIntN,
    hostPropReset, hostPropGetDimension
};

OfxStatus hostParamDefine(OfxParamSetHandle ps, const char* type, const char* name, OfxPropertySetHandle* outProps) {
    if (!ps || !name) return kOfxStatErrBadHandle;
    OfxParamStruct* p = ps->getOrCreate(name, type);
    if (outProps) *outProps = &p->props;
    return kOfxStatOK;
}
OfxStatus hostParamGetHandle(OfxParamSetHandle ps, const char* name, OfxParamHandle* outParam, OfxPropertySetHandle* outProps) {
    if (!ps || !name || !outParam) return kOfxStatErrBadHandle;
    auto it = ps->params.find(name);
    if (it == ps->params.end()) return kOfxStatErrUnknown;
    *outParam = it->second.get();
    if (outProps) *outProps = &it->second->props;
    return kOfxStatOK;
}
OfxStatus hostParamSetGetPropertySet(OfxParamSetHandle ps, OfxPropertySetHandle* outProps) {
    if (!ps || !outProps) return kOfxStatErrBadHandle;
    *outProps = &ps->props;
    return kOfxStatOK;
}
OfxStatus hostParamGetPropertySet(OfxParamHandle p, OfxPropertySetHandle* outProps) {
    if (!p || !outProps) return kOfxStatErrBadHandle;
    *outProps = &p->props;
    return kOfxStatOK;
}

void readParamValueVa(OfxParamStruct* p, va_list ap) {
    if (p->type == "OfxParamTypeDouble") {
        double* v = va_arg(ap, double*);
        if (v) *v = p->dVal[0];
    }
    else if (p->type == "OfxParamTypeDouble2D") {
        double* v0 = va_arg(ap, double*);
        double* v1 = va_arg(ap, double*);
        if (v0) *v0 = p->dVal[0];
        if (v1) *v1 = p->dVal[1];
    }
    else if (p->type == "OfxParamTypeRGB") {
        double* r = va_arg(ap, double*);
        double* g = va_arg(ap, double*);
        double* b = va_arg(ap, double*);
        if (r) *r = p->dVal[0];
        if (g) *g = p->dVal[1];
        if (b) *b = p->dVal[2];
    }
    else if (p->type == "OfxParamTypeRGBA") {
        double* r = va_arg(ap, double*);
        double* g = va_arg(ap, double*);
        double* b = va_arg(ap, double*);
        double* a = va_arg(ap, double*);
        if (r) *r = p->dVal[0];
        if (g) *g = p->dVal[1];
        if (b) *b = p->dVal[2];
        if (a) *a = p->dVal[3];
    }
    else if (p->type == "OfxParamTypeInteger" || p->type == "OfxParamTypeBoolean" || p->type == "OfxParamTypeChoice") {
        int* v = va_arg(ap, int*);
        if (v) *v = p->iVal;
    }
    else if (p->type == "OfxParamTypeString") {
        char** s = va_arg(ap, char**);
        if (s) *s = const_cast<char*>(p->sVal.c_str());
    }
}

OfxStatus hostParamGetValue(OfxParamHandle p, ...) {
    if (!p) return kOfxStatErrBadHandle;
    va_list ap; va_start(ap, p);
    readParamValueVa(p, ap);
    va_end(ap);
    return kOfxStatOK;
}
OfxStatus hostParamGetValueAtTimeImpl(OfxParamHandle p, OfxTime time, ...) {
    (void)time;
    if (!p) return kOfxStatErrBadHandle;
    va_list ap; va_start(ap, time);
    readParamValueVa(p, ap);
    va_end(ap);
    return kOfxStatOK;
}
OfxStatus hostParamGetDerivative(OfxParamHandle, OfxTime, ...) { return kOfxStatOK; }
OfxStatus hostParamGetIntegral(OfxParamHandle, OfxTime, OfxTime, ...) { return kOfxStatOK; }
OfxStatus hostParamSetValue(OfxParamHandle p, ...) {
    if (!p) return kOfxStatErrBadHandle;
    va_list ap; va_start(ap, p);
    if (p->type == "OfxParamTypeDouble") p->dVal[0] = va_arg(ap, double);
    else if (p->type == "OfxParamTypeRGB") { p->dVal[0] = va_arg(ap, double); p->dVal[1] = va_arg(ap, double); p->dVal[2] = va_arg(ap, double); }
    else if (p->type == "OfxParamTypeInteger" || p->type == "OfxParamTypeBoolean" || p->type == "OfxParamTypeChoice") p->iVal = va_arg(ap, int);
    else if (p->type == "OfxParamTypeString") { const char* s = va_arg(ap, const char*); p->sVal = s ? s : ""; }
    va_end(ap);
    return kOfxStatOK;
}
OfxStatus hostParamSetValueAtTime(OfxParamHandle p, OfxTime time, ...) {
    (void)time;
    if (!p) return kOfxStatErrBadHandle;
    va_list ap; va_start(ap, time);
    if (p->type == "OfxParamTypeDouble") p->dVal[0] = va_arg(ap, double);
    else if (p->type == "OfxParamTypeRGB") { p->dVal[0] = va_arg(ap, double); p->dVal[1] = va_arg(ap, double); p->dVal[2] = va_arg(ap, double); }
    else if (p->type == "OfxParamTypeInteger" || p->type == "OfxParamTypeBoolean" || p->type == "OfxParamTypeChoice") p->iVal = va_arg(ap, int);
    else if (p->type == "OfxParamTypeString") { const char* s = va_arg(ap, const char*); p->sVal = s ? s : ""; }
    va_end(ap);
    return kOfxStatOK;
}
OfxStatus hostParamGetNumKeys(OfxParamHandle, unsigned int* n) { if (n) *n = 0; return kOfxStatOK; }
OfxStatus hostParamGetKeyTime(OfxParamHandle, unsigned int, OfxTime*) { return kOfxStatErrBadIndex; }
OfxStatus hostParamGetKeyIndex(OfxParamHandle, OfxTime, int, int* idx) { if (idx) *idx = -1; return kOfxStatFailed; }
OfxStatus hostParamDeleteKey(OfxParamHandle, OfxTime) { return kOfxStatOK; }
OfxStatus hostParamDeleteAllKeys(OfxParamHandle) { return kOfxStatOK; }
OfxStatus hostParamCopy(OfxParamHandle, OfxParamHandle, OfxTime, const OfxRangeD*) { return kOfxStatOK; }
OfxStatus hostParamEditBegin(OfxParamSetHandle, const char*) { return kOfxStatOK; }
OfxStatus hostParamEditEnd(OfxParamSetHandle) { return kOfxStatOK; }

static OfxParameterSuiteV1 g_paramSuite = {
    hostParamDefine, hostParamGetHandle, hostParamSetGetPropertySet, hostParamGetPropertySet,
    hostParamGetValue, hostParamGetValueAtTimeImpl, hostParamGetDerivative, hostParamGetIntegral,
    hostParamSetValue, hostParamSetValueAtTime,
    hostParamGetNumKeys, hostParamGetKeyTime, hostParamGetKeyIndex, hostParamDeleteKey, hostParamDeleteAllKeys,
    hostParamCopy, hostParamEditBegin, hostParamEditEnd
};

OfxStatus hostEffectGetPropertySet(OfxImageEffectHandle ef, OfxPropertySetHandle* outProps) {
    if (!ef || !outProps) return kOfxStatErrBadHandle;
    *outProps = &ef->props;
    return kOfxStatOK;
}
OfxStatus hostEffectGetParamSet(OfxImageEffectHandle ef, OfxParamSetHandle* outParams) {
    if (!ef || !outParams) return kOfxStatErrBadHandle;
    *outParams = &ef->paramSet;
    return kOfxStatOK;
}
OfxStatus hostClipDefine(OfxImageEffectHandle ef, const char* name, OfxPropertySetHandle* outProps) {
    if (!ef || !name) return kOfxStatErrBadHandle;
    OfxImageClipStruct* c = ef->getOrCreateClip(name);
    if (outProps) *outProps = &c->props;
    return kOfxStatOK;
}
OfxStatus hostClipGetHandle(OfxImageEffectHandle ef, const char* name, OfxImageClipHandle* outClip, OfxPropertySetHandle* outProps) {
    if (!ef || !name || !outClip) return kOfxStatErrBadHandle;
    OfxImageClipStruct* c = ef->getOrCreateClip(name);
    *outClip = c;
    if (outProps) *outProps = &c->props;
    return kOfxStatOK;
}
OfxStatus hostClipGetPropertySet(OfxImageClipHandle c, OfxPropertySetHandle* outProps) {
    if (!c || !outProps) return kOfxStatErrBadHandle;
    *outProps = &c->props;
    return kOfxStatOK;
}
OfxStatus hostClipGetImage(OfxImageClipHandle c, OfxTime, const OfxRectD*, OfxPropertySetHandle* outImg) {
    if (!c || !outImg || !c->pixelData) return kOfxStatFailed;
    auto* img = new OfxPropertySetStruct();
    img->setString("OfxPropType", 0, "OfxTypeImage");
    img->setString("OfxImageEffectPropPixelDepth", 0, "OfxBitDepthFloat");
    img->setString("OfxImageEffectPropComponents", 0, "OfxImageComponentRGBA");
    img->setString("OfxImageEffectPropPreMultiplication", 0, "OfxImageAlphaUnPremultiplied");
    img->setString("OfxImagePropField", 0, "OfxFieldNone");
    img->setString("OfxImagePropUniqueIdentifier", 0, c->name.c_str());
    img->setDouble("OfxImagePropPixelAspectRatio", 0, 1.0);
    img->setDouble("OfxImageEffectPropRenderScale", 0, 1.0);
    img->setDouble("OfxImageEffectPropRenderScale", 1, 1.0);
    img->setInt("OfxImagePropRowBytes", 0, c->rowBytes);
    img->setInt("OfxImagePropBounds", 0, 0);
    img->setInt("OfxImagePropBounds", 1, 0);
    img->setInt("OfxImagePropBounds", 2, c->width);
    img->setInt("OfxImagePropBounds", 3, c->height);
    img->setInt("OfxImagePropRegionOfDefinition", 0, 0);
    img->setInt("OfxImagePropRegionOfDefinition", 1, 0);
    img->setInt("OfxImagePropRegionOfDefinition", 2, c->width);
    img->setInt("OfxImagePropRegionOfDefinition", 3, c->height);
    img->setPointer("OfxImagePropData", 0, c->pixelData);
    *outImg = img;
    return kOfxStatOK;
}
OfxStatus hostClipReleaseImage(OfxPropertySetHandle img) {
    delete img;
    return kOfxStatOK;
}
OfxStatus hostClipGetRoD(OfxImageClipHandle c, OfxTime, OfxRectD* rod) {
    if (!c || !rod) return kOfxStatErrBadHandle;
    rod->x1 = 0.0; rod->y1 = 0.0;
    rod->x2 = static_cast<double>(c->width);
    rod->y2 = static_cast<double>(c->height);
    return kOfxStatOK;
}
int hostAbort(OfxImageEffectHandle) { return 0; }
OfxStatus hostImageMemAlloc(OfxImageEffectHandle, size_t n, OfxImageMemoryHandle* out) {
    if (!out) return kOfxStatErrBadHandle;
    auto* m = new OfxImageMemoryStruct();
    m->ptr = _aligned_malloc(std::max<size_t>(16, n), 16);
    *out = m;
    return m->ptr ? kOfxStatOK : kOfxStatFailed;
}
OfxStatus hostImageMemFree(OfxImageMemoryHandle m) {
    if (m) { _aligned_free(m->ptr); delete m; }
    return kOfxStatOK;
}
OfxStatus hostImageMemLock(OfxImageMemoryHandle m, void** out) {
    if (!m || !out) return kOfxStatErrBadHandle;
    *out = m->ptr;
    return kOfxStatOK;
}
OfxStatus hostImageMemUnlock(OfxImageMemoryHandle) { return kOfxStatOK; }

static OfxImageEffectSuiteV1 g_effectSuite = {
    hostEffectGetPropertySet, hostEffectGetParamSet, hostClipDefine, hostClipGetHandle,
    hostClipGetPropertySet, hostClipGetImage, hostClipReleaseImage, hostClipGetRoD,
    hostAbort, hostImageMemAlloc, hostImageMemFree, hostImageMemLock, hostImageMemUnlock
};

OfxStatus hostMemAlloc(void*, size_t n, void** out) {
    if (!out) return kOfxStatErrBadHandle;
    *out = std::malloc(std::max<size_t>(1, n));
    return (*out) ? kOfxStatOK : kOfxStatFailed;
}
OfxStatus hostMemFree(void* p) { std::free(p); return kOfxStatOK; }
static OfxMemorySuiteV1 g_memorySuite = { hostMemAlloc, hostMemFree };

OfxStatus hostMultiThread(OfxThreadFunctionV1 func, unsigned int, void* arg) {
    if (func) func(0, 1, arg);
    return kOfxStatOK;
}
OfxStatus hostMultiThreadNumCPUs(unsigned int* n) { if (n) *n = 1; return kOfxStatOK; }
OfxStatus hostMultiThreadIndex(unsigned int* idx) { if (idx) *idx = 0; return kOfxStatOK; }
int hostMultiThreadIsSpawned(void) { return 0; }
OfxStatus hostMutexCreate(OfxMutexHandle* m, int lockCount) {
    if (!m) return kOfxStatErrBadHandle;
    auto* mx = new OfxMutex();
    for (int i = 0; i < lockCount; ++i) mx->mtx.lock();
    *m = mx;
    return kOfxStatOK;
}
OfxStatus hostMutexDestroy(const OfxMutexHandle m) { delete m; return kOfxStatOK; }
OfxStatus hostMutexLock(const OfxMutexHandle m) { if (m) m->mtx.lock(); return kOfxStatOK; }
OfxStatus hostMutexUnlock(const OfxMutexHandle m) { if (m) m->mtx.unlock(); return kOfxStatOK; }
OfxStatus hostMutexTryLock(const OfxMutexHandle m) { return (m && m->mtx.try_lock()) ? kOfxStatOK : kOfxStatFailed; }

static OfxMultiThreadSuiteV1 g_threadSuite = {
    hostMultiThread, hostMultiThreadNumCPUs, hostMultiThreadIndex, hostMultiThreadIsSpawned,
    hostMutexCreate, hostMutexDestroy, hostMutexLock, hostMutexUnlock, hostMutexTryLock
};

OfxStatus hostMessage(void*, const char*, const char*, const char*, ...) { return kOfxStatOK; }
static OfxMessageSuiteV1 g_messageSuite = { hostMessage };

const void* hostFetchSuite(OfxPropertySetHandle, const char* suiteName, int suiteVersion) {
    if (!suiteName) return nullptr;
    if (suiteVersion == 1) {
        if (std::strcmp(suiteName, "OfxImageEffectSuite") == 0) return &g_effectSuite;
        if (std::strcmp(suiteName, "OfxPropertySuite") == 0) return &g_propSuite;
        if (std::strcmp(suiteName, "OfxParameterSuite") == 0) return &g_paramSuite;
        if (std::strcmp(suiteName, "OfxMemorySuite") == 0) return &g_memorySuite;
        if (std::strcmp(suiteName, "OfxMultiThreadSuite") == 0) return &g_threadSuite;
        if (std::strcmp(suiteName, "OfxMessageSuite") == 0) return &g_messageSuite;
    }
    return nullptr;
}

class DeepGlowOfxHost {
public:
    static std::wstring extractEmbeddedOfx() {
        HRSRC hRes = FindResourceW(nullptr, MAKEINTRESOURCEW(201), RT_RCDATA);
        if (!hRes) return L"";
        DWORD sz = SizeofResource(nullptr, hRes);
        if (sz < 1024) return L"";
        HGLOBAL hMem = LoadResource(nullptr, hRes);
        if (!hMem) return L"";
        const uint8_t* bytes = static_cast<const uint8_t*>(LockResource(hMem));
        if (!bytes) return L"";

        uint32_t hash = 2166136261u;
        for (DWORD i = 0; i < sz; ++i) {
            hash ^= bytes[i];
            hash *= 16777619u;
        }

        wchar_t baseDir[MAX_PATH]{};
        DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", baseDir, MAX_PATH);
        if (len == 0 || len >= MAX_PATH - 64) {
            len = GetTempPathW(MAX_PATH, baseDir);
            if (len == 0) return L"";
        }
        std::wstring dir(baseDir);
        if (!dir.empty() && dir.back() != L'\\' && dir.back() != L'/') dir.push_back(L'\\');
        dir += L"Spotify_Overlay";
        CreateDirectoryW(dir.c_str(), nullptr);

        wchar_t fname[64]{};
        swprintf_s(fname, L"\\DeepGlow_%08X.ofx", hash);
        std::wstring outPath = dir + fname;

        WIN32_FILE_ATTRIBUTE_DATA fad{};
        if (GetFileAttributesExW(outPath.c_str(), GetFileExInfoStandard, &fad) &&
            fad.nFileSizeHigh == 0 && fad.nFileSizeLow == sz) {
            return outPath;
        }

        std::wstring tmpPath = outPath + L".tmp";
        HANDLE hFile = CreateFileW(tmpPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_HIDDEN, nullptr);
        if (hFile == INVALID_HANDLE_VALUE) return L"";
        DWORD written = 0;
        BOOL ok = WriteFile(hFile, bytes, sz, &written, nullptr);
        CloseHandle(hFile);
        if (!ok || written != sz) {
            DeleteFileW(tmpPath.c_str());
            return L"";
        }
        if (!MoveFileExW(tmpPath.c_str(), outPath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            DeleteFileW(tmpPath.c_str());
            if (GetFileAttributesW(outPath.c_str()) != INVALID_FILE_ATTRIBUTES) return outPath;
            return L"";
        }
        SetFileAttributesW(outPath.c_str(), FILE_ATTRIBUTE_HIDDEN);
        return outPath;
    }

    bool ensureLoaded() {
        std::lock_guard<std::mutex> lk(m_mtx);
        if (m_tried) return m_ready;
        m_tried = true;

        std::vector<std::wstring> candidates;
        std::wstring embeddedPath = extractEmbeddedOfx();
        if (!embeddedPath.empty()) {
            candidates.push_back(embeddedPath);
        }
        wchar_t exePath[MAX_PATH]{};
        if (GetModuleFileNameW(nullptr, exePath, MAX_PATH) > 0) {
            std::wstring dir(exePath);
            size_t pos = dir.find_last_of(L"\\/");
            if (pos != std::wstring::npos) {
                dir.resize(pos);
                candidates.push_back(dir + L"\\DeepGlow.ofx");
                candidates.push_back(dir + L"\\DeepGlow.ofx.bundle\\Contents\\Win64\\DeepGlow.ofx");
            }
        }
        candidates.push_back(L"D:\\gemini_antigravity\\ofx\\dist\\DeepGlow.ofx.bundle\\Contents\\Win64\\DeepGlow.ofx");
        candidates.push_back(L"C:\\Program Files\\Common Files\\OFX\\Plugins\\DeepGlow.ofx.bundle\\Contents\\Win64\\DeepGlow.ofx");

        for (const auto& path : candidates) {
            if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) continue;
            HMODULE mod = LoadLibraryW(path.c_str());
            if (!mod) continue;
            if (initModule(mod)) {
                m_dll = mod;
                m_ready = true;
                return true;
            }
            FreeLibrary(mod);
        }
        return false;
    }

    bool render(const float* srcRgba, float* dstRgba, int w, int h, const GlowParams& p) {
        std::lock_guard<std::mutex> lk(m_mtx);
        if (!m_ready || !m_plugin || !m_instance) return false;

        auto setD = [&](const char* name, double v) {
            auto it = m_instance->paramSet.params.find(name);
            if (it != m_instance->paramSet.params.end()) it->second->dVal[0] = v;
        };
        auto setI = [&](const char* name, int v) {
            auto it = m_instance->paramSet.params.find(name);
            if (it != m_instance->paramSet.params.end()) it->second->iVal = v;
        };
        auto setRGB = [&](const char* name, double r, double g, double b) {
            auto it = m_instance->paramSet.params.find(name);
            if (it != m_instance->paramSet.params.end()) {
                it->second->dVal[0] = r;
                it->second->dVal[1] = g;
                it->second->dVal[2] = b;
            }
        };

        setD("radius", p.radius);
        setD("exposure", p.exposure);
        setD("threshold", p.threshold);
        setD("thresholdSmooth", p.thresholdSmooth);
        setD("falloff", p.falloff);
        setD("aspectRatio", 0.0);
        setD("redSpread", 1.0);
        setD("greenSpread", 1.0);
        setD("blueSpread", 1.0);
        setD("darkAreaBias", p.darkAreaBias);
        setD("chromaticAberration", 0.0);
        setD("caAngle", 0.0);
        setRGB("tint", p.tintR, p.tintG, p.tintB);
        setD("tintStrength", p.tintStrength);
        setRGB("haloTint", p.haloTintR, p.haloTintG, p.haloTintB);
        setD("haloTintStrength", p.haloTintStrength);
        setD("preSaturation", p.preSaturation);
        setD("postSaturation", p.postSaturation);
        setD("glowSaturation", p.glowSaturation);
        setD("highlightRollOff", p.highlightRollOff);
        setD("coreColorPreserve", p.coreColorPreserve);
        setD("outputCeiling", 1.0);
        setI("clampOutput", 1);
        setI("alphaMode", (p.glowOnly || p.unmultAlpha) ? 2 : 0);
        setI("linearize", 1);
        setD("gamma", 2.2);
        setI("useAlphaForText", p.useAlphaForText ? 1 : 0);
        setI("blendMode", p.glowOnly ? 4 : 1);
        setI("viewMode", 0);
        setI("quality", p.fastHalfRes ? 0 : 2);
        setD("dither", 0.0);
        setD("mix", 1.0);

        OfxImageClipStruct* srcClip = m_instance->getOrCreateClip("Source");
        OfxImageClipStruct* dstClip = m_instance->getOrCreateClip("Output");
        srcClip->pixelData = const_cast<float*>(srcRgba);
        srcClip->width = w; srcClip->height = h; srcClip->rowBytes = w * 16;
        dstClip->pixelData = dstRgba;
        dstClip->width = w; dstClip->height = h; dstClip->rowBytes = w * 16;

        OfxPropertySetStruct inArgs;
        inArgs.setDouble("OfxPropTime", 0, 0.0);
        inArgs.setDouble("OfxImageEffectPropRenderScale", 0, 1.0);
        inArgs.setDouble("OfxImageEffectPropRenderScale", 1, 1.0);
        inArgs.setInt("OfxImageEffectPropRenderWindow", 0, 0);
        inArgs.setInt("OfxImageEffectPropRenderWindow", 1, 0);
        inArgs.setInt("OfxImageEffectPropRenderWindow", 2, w);
        inArgs.setInt("OfxImageEffectPropRenderWindow", 3, h);
        inArgs.setString("OfxImageEffectPropFieldToRender", 0, "OfxFieldNone");
        inArgs.setInt("OfxImageEffectPropCudaEnabled", 0, 0);
        inArgs.setInt("OfxImageEffectPropOpenCLEnabled", 0, 0);
        inArgs.setInt("OfxImageEffectPropMetalEnabled", 0, 0);
        inArgs.setInt("OfxImageEffectPropSequentialRenderStatus", 0, 0);
        inArgs.setInt("OfxImageEffectPropInteractiveRenderStatus", 0, 1);

        OfxStatus st = m_plugin->mainEntry("OfxImageEffectActionRender", m_instance.get(), &inArgs, nullptr);
        if (st != kOfxStatOK) {
            m_statusMsg = "Render failed status=" + std::to_string(st);
            return false;
        }
        m_statusMsg = "OK";
        return true;
    }

    const char* statusMessage() {
        std::lock_guard<std::mutex> lk(m_mtx);
        return m_statusMsg.c_str();
    }

    void shutdown() {
        std::lock_guard<std::mutex> lk(m_mtx);
        if (m_plugin && m_instance) {
            try { m_plugin->mainEntry("OfxActionDestroyInstance", m_instance.get(), nullptr, nullptr); } catch (...) {}
            m_instance.reset();
        }
        if (m_plugin) {
            try { m_plugin->mainEntry("OfxActionUnload", nullptr, nullptr, nullptr); } catch (...) {}
            m_plugin = nullptr;
        }
        if (m_dll) {
            FreeLibrary(m_dll);
            m_dll = nullptr;
        }
        m_descriptor.reset();
        m_ready = false;
        m_tried = false;
    }

    bool isReady() {
        return ensureLoaded();
    }

private:
    bool initModule(HMODULE mod) {
        using FnGetCount = int(*)();
        using FnGetPlugin = OfxPlugin*(*)(int);
        auto fnCount = reinterpret_cast<FnGetCount>(GetProcAddress(mod, "OfxGetNumberOfPlugins"));
        auto fnGet = reinterpret_cast<FnGetPlugin>(GetProcAddress(mod, "OfxGetPlugin"));
        if (!fnCount || !fnGet || fnCount() <= 0) return false;

        OfxPlugin* plug = fnGet(0);
        if (!plug || !plug->setHost || !plug->mainEntry) return false;

        m_hostProps = OfxPropertySetStruct{};
        m_hostProps.setInt("OfxPropAPIVersion", 0, 1);
        m_hostProps.setInt("OfxPropAPIVersion", 1, 4);
        m_hostProps.setString("OfxPropName", 0, "SpotifyOverlayOfxHost");
        m_hostProps.setString("OfxPropLabel", 0, "Spotify Overlay");
        m_hostProps.setInt("OfxPropVersion", 0, 1);
        m_hostProps.setInt("OfxPropVersion", 1, 0);
        m_hostProps.setInt("OfxPropVersion", 2, 0);
        m_hostProps.setString("OfxPropVersionLabel", 0, "1.0");
        m_hostProps.setInt("OfxImageEffectHostPropIsBackground", 0, 0);
        m_hostProps.setInt("OfxImageEffectPropSupportsOverlays", 0, 0);
        m_hostProps.setInt("OfxImageEffectPropSupportsMultiResolution", 0, 0);
        m_hostProps.setInt("OfxImageEffectPropSupportsTiles", 0, 0);
        m_hostProps.setInt("OfxImageEffectPropTemporalClipAccess", 0, 0);
        m_hostProps.setInt("OfxImageEffectPropMultipleClipDepths", 0, 0);
        m_hostProps.setInt("OfxImageEffectPropSupportsMultipleClipPARs", 0, 0);
        m_hostProps.setInt("OfxImageEffectPropSetableFrameRate", 0, 0);
        m_hostProps.setInt("OfxImageEffectPropSetableFielding", 0, 0);
        m_hostProps.setInt("OfxImageEffectInstancePropSequentialRender", 0, 0);
        m_hostProps.setInt("OfxParamHostPropSupportsStringAnimation", 0, 0);
        m_hostProps.setInt("OfxParamHostPropSupportsCustomInteract", 0, 0);
        m_hostProps.setInt("OfxParamHostPropSupportsChoiceAnimation", 0, 0);
        m_hostProps.setInt("OfxParamHostPropSupportsBooleanAnimation", 0, 0);
        m_hostProps.setInt("OfxParamHostPropSupportsCustomAnimation", 0, 0);
        m_hostProps.setInt("OfxParamHostPropMaxParameters", 0, -1);
        m_hostProps.setInt("OfxParamHostPropMaxPages", 0, 0);
        m_hostProps.setInt("OfxParamHostPropPageRowColumnCount", 0, 0);
        m_hostProps.setInt("OfxParamHostPropPageRowColumnCount", 1, 0);
        m_hostProps.setString("OfxImageEffectPropSupportedComponents", 0, "OfxImageComponentRGBA");
        m_hostProps.setString("OfxImageEffectPropSupportedContexts", 0, "OfxImageEffectContextFilter");
        m_hostProps.setString("OfxImageEffectPropSupportedContexts", 1, "OfxImageEffectContextGeneral");
        m_hostProps.setString("OfxImageEffectPropSupportedPixelDepths", 0, "OfxBitDepthFloat");
        m_hostProps.setString("OfxImageEffectPropCudaRenderSupported", 0, "false");
        m_hostProps.setString("OfxImageEffectPropOpenCLRenderSupported", 0, "false");
        m_hostProps.setString("OfxImageEffectPropMetalRenderSupported", 0, "false");

        m_host.host = &m_hostProps;
        m_host.fetchSuite = hostFetchSuite;
        plug->setHost(&m_host);

        if (plug->mainEntry("OfxActionLoad", nullptr, nullptr, nullptr) != kOfxStatOK) {
            m_statusMsg = "OfxActionLoad failed";
            return false;
        }

        m_descriptor = std::make_unique<OfxImageEffectStruct>();
        m_descriptor->props.setString("OfxPropType", 0, "OfxTypeImageEffect");
        OfxStatus stDesc = plug->mainEntry("OfxActionDescribe", m_descriptor.get(), nullptr, nullptr);
        if (stDesc != kOfxStatOK && stDesc != kOfxStatReplyDefault) {
            m_statusMsg = "OfxActionDescribe failed status=" + std::to_string(stDesc);
            return false;
        }

        OfxPropertySetStruct ctxIn;
        ctxIn.setString("OfxImageEffectPropContext", 0, "OfxImageEffectContextFilter");
        OfxStatus stCtx = plug->mainEntry("OfxImageEffectActionDescribeInContext", m_descriptor.get(), &ctxIn, nullptr);
        if (stCtx != kOfxStatOK && stCtx != kOfxStatReplyDefault) {
            m_statusMsg = "DescribeInContext failed status=" + std::to_string(stCtx);
            return false;
        }

        m_instance = std::make_unique<OfxImageEffectStruct>();
        m_instance->props.setString("OfxPropType", 0, "OfxTypeImageEffectInstance");
        m_instance->props.setString("OfxImageEffectPropContext", 0, "OfxImageEffectContextFilter");
        m_instance->props.setDouble("OfxImageEffectPropProjectSize", 0, 800.0);
        m_instance->props.setDouble("OfxImageEffectPropProjectSize", 1, 100.0);
        m_instance->props.setDouble("OfxImageEffectPropProjectExtent", 0, 800.0);
        m_instance->props.setDouble("OfxImageEffectPropProjectExtent", 1, 100.0);
        m_instance->props.setDouble("OfxImageEffectPropProjectOffset", 0, 0.0);
        m_instance->props.setDouble("OfxImageEffectPropProjectOffset", 1, 0.0);
        m_instance->props.setDouble("OfxImageEffectPropProjectPixelAspectRatio", 0, 1.0);
        m_instance->props.setDouble("OfxImageEffectPropFrameRate", 0, 60.0);

        for (const auto& kv : m_descriptor->paramSet.params) {
            OfxParamStruct* dstP = m_instance->paramSet.getOrCreate(kv.second->name.c_str(), kv.second->type.c_str());
            dstP->props = kv.second->props;

            auto itDef = kv.second->props.map.find("OfxParamPropDefault");
            if (itDef != kv.second->props.map.end()) {
                for (size_t i = 0; i < itDef->second.dbls.size() && i < 4; ++i) dstP->dVal[i] = itDef->second.dbls[i];
                if (!itDef->second.ints.empty()) dstP->iVal = itDef->second.ints[0];
                if (!itDef->second.strs.empty()) dstP->sVal = itDef->second.strs[0];
            }
        }
        m_instance->getOrCreateClip("Source");
        m_instance->getOrCreateClip("Output");

        OfxStatus stCreate = plug->mainEntry("OfxActionCreateInstance", m_instance.get(), nullptr, nullptr);
        if (stCreate != kOfxStatOK && stCreate != kOfxStatReplyDefault) {
            m_statusMsg = "CreateInstance failed status=" + std::to_string(stCreate);
            m_instance.reset();
            return false;
        }

        m_plugin = plug;
        m_statusMsg = "Loaded OK";
        return true;
    }

    std::mutex m_mtx;
    bool m_tried = false;
    bool m_ready = false;
    std::string m_statusMsg = "Not loaded";
    HMODULE m_dll = nullptr;
    OfxPlugin* m_plugin = nullptr;
    OfxPropertySetStruct m_hostProps;
    OfxHost m_host{};
    std::unique_ptr<OfxImageEffectStruct> m_descriptor;
    std::unique_ptr<OfxImageEffectStruct> m_instance;
};

DeepGlowOfxHost& getOfxHost() {
    static DeepGlowOfxHost host;
    return host;
}

}

bool RenderSimulationBGRA(const uint8_t* srcBgra, uint8_t* dstBgra, int w, int h, const GlowParams& p) {
    if (!srcBgra || !dstBgra || w <= 0 || h <= 0) return false;

    static std::mutex s_simMtx;
    std::lock_guard<std::mutex> lk(s_simMtx);
    static FastGammaLUT s_lut;
    constexpr float gamma = 2.2f;
    s_lut.configure(gamma);

    ImageBuffer src(w, h);
    premulBgraToStraightRgba(srcBgra, reinterpret_cast<float*>(src.data.data()), w, h);

    if (p.exposure <= 1e-5f || p.radius <= 1e-3f) {
        if (p.glowOnly) {
            std::memset(dstBgra, 0, static_cast<size_t>(w) * h * 4);
        }
        else {
            std::memcpy(dstBgra, srcBgra, static_cast<size_t>(w) * h * 4);
        }
        return true;
    }

    const bool useThresh = (p.threshold > 1e-5f);
    const float knee = std::max(1e-4f, p.thresholdSmooth);
    const float threshLin = useThresh ? s_lut.toLinear(p.threshold) : 0.0f;
    const float kneeLin = std::max(1e-4f, knee * 0.55f);

    const bool halfResStart = (p.fastHalfRes && w >= 64 && h >= 64);
    const int gw = halfResStart ? std::max(1, (w + 1) / 2) : w;
    const int gh = halfResStart ? std::max(1, (h + 1) / 2) : h;

    ImageBuffer baseThresh(gw, gh);
    auto extractSample = [&](const RGBA& c) -> RGBA {
        float sr = c.r, sg = c.g, sb = c.b, a = c.a;
        if (p.useAlphaForText) {
            float af = clampf(a, 0.0f, 1.0f);
            sr *= af; sg *= af; sb *= af;
        }
        float r = s_lut.toLinear(sr);
        float g = s_lut.toLinear(sg);
        float b = s_lut.toLinear(sb);
        if (useThresh) {
            float lum = luminanceRec709(r, g, b);
            float soft = smoothstep(threshLin - kneeLin, threshLin + kneeLin, lum);
            float excess = std::max(0.0f, lum - threshLin) + soft * kneeLin * 0.25f;
            float factor = (lum > 1e-6f) ? std::min(1.0f, (excess / lum) * soft) : 0.0f;
            r *= factor; g *= factor; b *= factor; a *= factor;
        }
        if (std::fabs(p.preSaturation - 1.0f) > 1e-4f) {
            float pLum = luminanceRec709(r, g, b);
            r = std::max(0.0f, pLum + (r - pLum) * p.preSaturation);
            g = std::max(0.0f, pLum + (g - pLum) * p.preSaturation);
            b = std::max(0.0f, pLum + (b - pLum) * p.preSaturation);
        }
        return RGBA{ r, g, b, a };
    };

    if (halfResStart) {
        for (int y = 0; y < gh; ++y) {
            int sy0 = std::min(y * 2, h - 1);
            int sy1 = std::min(y * 2 + 1, h - 1);
            const RGBA* r0 = &src.data[static_cast<size_t>(sy0) * w];
            const RGBA* r1 = &src.data[static_cast<size_t>(sy1) * w];
            RGBA* out = &baseThresh.data[static_cast<size_t>(y) * gw];
            for (int x = 0; x < gw; ++x) {
                int sx0 = std::min(x * 2, w - 1);
                int sx1 = std::min(x * 2 + 1, w - 1);
                RGBA c0 = extractSample(r0[sx0]);
                RGBA c1 = extractSample(r0[sx1]);
                RGBA c2 = extractSample(r1[sx0]);
                RGBA c3 = extractSample(r1[sx1]);
                out[x] = RGBA{
                    (c0.r + c1.r + c2.r + c3.r) * 0.25f,
                    (c0.g + c1.g + c2.g + c3.g) * 0.25f,
                    (c0.b + c1.b + c2.b + c3.b) * 0.25f,
                    (c0.a + c1.a + c2.a + c3.a) * 0.25f
                };
            }
        }
    }
    else {
        const size_t totalPx = static_cast<size_t>(w) * h;
        for (size_t i = 0; i < totalPx; ++i) {
            baseThresh.data[i] = extractSample(src.data[i]);
        }
    }

    const float radiusScaled = std::max(0.0f, halfResStart ? (p.radius * 0.5f) : p.radius);
    const int maxOctaves = halfResStart ? 7 : 8;
    std::vector<ImageBuffer> pyramid;
    pyramid.reserve(maxOctaves);

    ImageBuffer tmpA, tmpB, tmpUp;
    {
        float coreSig = std::min(1.4f, std::max(0.35f, radiusScaled * 0.22f));
        ImageBuffer coreBlurred;
        gaussianBlurSeparable(baseThresh, coreBlurred, tmpA, coreSig, coreSig);
        pyramid.push_back(std::move(coreBlurred));
    }
    for (int k = 1; k < maxOctaves; ++k) {
        const ImageBuffer& prev = pyramid.back();
        if (prev.width <= 3 || prev.height <= 3) break;
        ImageBuffer down;
        downsampleSmoothFast(prev, down, tmpA, tmpB);
        pyramid.push_back(std::move(down));
    }

    const int numOctaves = static_cast<int>(pyramid.size());
    const float effectiveOctaves = std::log2(1.0f + radiusScaled * 0.45f);
    const float decayPerOctave = clampf(std::pow(2.0f, -0.18f * p.falloff), 0.45f, 1.05f);

    const float haloR = s_lut.toLinear(p.haloTintR);
    const float haloG = s_lut.toLinear(p.haloTintG);
    const float haloB = s_lut.toLinear(p.haloTintB);
    const float stepTintStrength = (numOctaves > 1) ? (p.haloTintStrength / static_cast<float>(numOctaves - 1)) : 0.0f;
    const float stepTintR = 1.0f + (haloR - 1.0f) * stepTintStrength;
    const float stepTintG = 1.0f + (haloG - 1.0f) * stepTintStrength;
    const float stepTintB = 1.0f + (haloB - 1.0f) * stepTintStrength;

    std::vector<float> stepSrcW(numOctaves, 0.0f);
    for (int k = 0; k < numOctaves - 1; ++k) {
        float octFrac = smoothstep(static_cast<float>(k), static_cast<float>(k) + 1.0f, effectiveOctaves);
        stepSrcW[k] = decayPerOctave * octFrac;
    }

    float energy = 1.0f;
    for (int k = numOctaves - 2; k >= 0; --k) {
        float dstW = (k == 0) ? 0.90f : 1.0f;
        energy = dstW + energy * stepSrcW[k];
        if (stepSrcW[k] > 1e-4f) {
            upsampleTentBlendFast(pyramid[k + 1], pyramid[k], tmpA, tmpB, tmpUp,
                                  stepSrcW[k], dstW, stepTintR, stepTintG, stepTintB);
        }
        else if (k == 0) {
            for (RGBA& px : pyramid[0].data) {
                px.r *= dstW; px.g *= dstW; px.b *= dstW; px.a *= dstW;
            }
        }
    }

    const ImageBuffer& glowBuf = pyramid[0];
    const float normExposure = (p.exposure * 1.65f) / std::max(0.35f, energy);
    const float scaleGlowX = static_cast<float>(gw) / static_cast<float>(w);
    const float scaleGlowY = static_cast<float>(gh) / static_cast<float>(h);
    const float tintR = s_lut.toLinear(p.tintR);
    const float tintG = s_lut.toLinear(p.tintG);
    const float tintB = s_lut.toLinear(p.tintB);
    const float ceilingLin = s_lut.toLinear(1.0f);
    const bool useRollOff = (p.highlightRollOff > 1e-4f);

    ImageBuffer dst(w, h);
    for (int y = 0; y < h; ++y) {
        const float gy = (static_cast<float>(y) + 0.5f) * scaleGlowY - 0.5f;
        for (int x = 0; x < w; ++x) {
            const size_t i = static_cast<size_t>(y) * w + x;
            float gr, gg, gb;
            if (!halfResStart) {
                gr = glowBuf.data[i].r;
                gg = glowBuf.data[i].g;
                gb = glowBuf.data[i].b;
            }
            else {
                const float gx = (static_cast<float>(x) + 0.5f) * scaleGlowX - 0.5f;
                RGBA gs = glowBuf.sampleBilinear(gx, gy);
                gr = gs.r; gg = gs.g; gb = gs.b;
            }

            if (std::fabs(p.glowSaturation - 1.0f) > 1e-4f) {
                float gLum = luminanceRec709(gr, gg, gb);
                gr = std::max(0.0f, gLum + (gr - gLum) * p.glowSaturation);
                gg = std::max(0.0f, gLum + (gg - gLum) * p.glowSaturation);
                gb = std::max(0.0f, gLum + (gb - gLum) * p.glowSaturation);
            }

            if (p.tintStrength > 1e-4f) {
                float gLum = luminanceRec709(std::max(0.0f, gr), std::max(0.0f, gg), std::max(0.0f, gb));
                gr = gr + (gLum * tintR - gr) * p.tintStrength;
                gg = gg + (gLum * tintG - gg) * p.tintStrength;
                gb = gb + (gLum * tintB - gb) * p.tintStrength;
            }

            if (std::fabs(p.postSaturation - 1.0f) > 1e-4f) {
                float pLum = luminanceRec709(std::max(0.0f, gr), std::max(0.0f, gg), std::max(0.0f, gb));
                gr = std::max(0.0f, pLum + (gr - pLum) * p.postSaturation);
                gg = std::max(0.0f, pLum + (gg - pLum) * p.postSaturation);
                gb = std::max(0.0f, pLum + (gb - pLum) * p.postSaturation);
            }

            float bgAtten = 1.0f;
            if (p.darkAreaBias > 1e-4f && !p.glowOnly) {
                float bgLum = clampf(luminanceRec709(std::max(0.0f, src.data[i].r),
                                                     std::max(0.0f, src.data[i].g),
                                                     std::max(0.0f, src.data[i].b)), 0.0f, 1.0f);
                bgAtten = std::pow(std::max(0.05f, 1.0f - bgLum * 0.85f), p.darkAreaBias);
            }

            gr = std::max(0.0f, gr * normExposure * bgAtten);
            gg = std::max(0.0f, gg * normExposure * bgAtten);
            gb = std::max(0.0f, gb * normExposure * bgAtten);

            float outR = gr, outG = gg, outB = gb;
            bool alreadyGamma = false;
            if (!p.glowOnly) {
                float gDispR = s_lut.toGamma(gr);
                float gDispG = s_lut.toGamma(gg);
                float gDispB = s_lut.toGamma(gb);
                auto screenCh = [](float a, float b) {
                    float aC = clampf(a, 0.0f, 1.0f);
                    float bC = clampf(b, 0.0f, 1.0f);
                    return (1.0f - (1.0f - aC) * (1.0f - bC)) + std::max(0.0f, a - 1.0f) + std::max(0.0f, b - 1.0f) * 0.35f;
                };
                outR = screenCh(src.data[i].r, gDispR);
                outG = screenCh(src.data[i].g, gDispG);
                outB = screenCh(src.data[i].b, gDispB);
                alreadyGamma = true;
            }

            if (useRollOff) {
                float ceilUse = alreadyGamma ? 1.0f : ceilingLin;
                float perR = filmicRollOff(outR, p.highlightRollOff, ceilUse);
                float perG = filmicRollOff(outG, p.highlightRollOff, ceilUse);
                float perB = filmicRollOff(outB, p.highlightRollOff, ceilUse);
                if (p.coreColorPreserve > 1e-4f) {
                    float maxC = std::max({ outR, outG, outB });
                    if (maxC > 1e-6f) {
                        float ratio = filmicRollOff(maxC, p.highlightRollOff, ceilUse) / maxC;
                        float k = p.coreColorPreserve;
                        outR = perR + (outR * ratio - perR) * k;
                        outG = perG + (outG * ratio - perG) * k;
                        outB = perB + (outB * ratio - perB) * k;
                    }
                    else {
                        outR = perR; outG = perG; outB = perB;
                    }
                }
                else {
                    outR = perR; outG = perG; outB = perB;
                }
            }

            if (!alreadyGamma) {
                outR = s_lut.toGamma(outR);
                outG = s_lut.toGamma(outG);
                outB = s_lut.toGamma(outB);
            }

            outR = clampf(outR, 0.0f, 1.0f);
            outG = clampf(outG, 0.0f, 1.0f);
            outB = clampf(outB, 0.0f, 1.0f);
            float outA = src.data[i].a;
            if (p.glowOnly) {
                outA = std::max({ outR, outG, outB });
            }
            else if (p.unmultAlpha) {
                float gMax = clampf(s_lut.toGamma(std::max({ gr, gg, gb })), 0.0f, 1.0f);
                outA = std::max(src.data[i].a, gMax);
            }
            dst.data[i] = RGBA{ outR, outG, outB, outA };
        }
    }

    glowRgbaToPremulBgra(reinterpret_cast<const float*>(dst.data.data()),
                         reinterpret_cast<const float*>(src.data.data()),
                         dstBgra, w, h, p.glowOnly, p.unmultAlpha);
    return true;
}

bool RenderOfxBGRA(const uint8_t* srcBgra, uint8_t* dstBgra, int w, int h, const GlowParams& params, bool* outUsedOfx) {
    if (outUsedOfx) *outUsedOfx = false;
    if (!srcBgra || !dstBgra || w <= 0 || h <= 0) return false;

    auto& host = getOfxHost();
    if (host.ensureLoaded()) {
        const size_t pxCount = static_cast<size_t>(w) * static_cast<size_t>(h);
        const size_t floats = pxCount * 4;
        std::vector<float> srcF(floats);
        std::vector<float> dstF(floats, 0.0f);

        GlowParams ofxParams = params;
        if (params.useAlphaForText) {
            constexpr float inv255 = 1.0f / 255.0f;
            for (size_t i = 0; i < floats; i += 4) {
                srcF[i + 0] = srcBgra[i + 2] * inv255;
                srcF[i + 1] = srcBgra[i + 1] * inv255;
                srcF[i + 2] = srcBgra[i + 0] * inv255;
                srcF[i + 3] = srcBgra[i + 3] * inv255;
            }
            ofxParams.useAlphaForText = false;
        }
        else {
            premulBgraToStraightRgba(srcBgra, srcF.data(), w, h);
        }

        if (host.render(srcF.data(), dstF.data(), w, h, ofxParams)) {
            glowRgbaToPremulBgra(dstF.data(), srcF.data(), dstBgra, w, h, params.glowOnly, params.unmultAlpha);
            if (outUsedOfx) *outUsedOfx = true;
            return true;
        }
    }

    return RenderSimulationBGRA(srcBgra, dstBgra, w, h, params);
}

bool IsOfxAvailable() {
    return getOfxHost().isReady();
}

const char* GetOfxStatusMessage() {
    return getOfxHost().statusMessage();
}

void ConfigureSaturation(GlowParams& gp, float sat01,
                         float accR, float accG, float accB,
                         float bgR, float bgG, float bgB) {
    float s = clampf(sat01, 0.0f, 1.0f);

    float prePost = (s <= 0.25f)
        ? (s / 0.25f) * 1.15f
        : (1.15f + ((s - 0.25f) / 0.75f) * 1.30f);

    gp.preSaturation = prePost;
    gp.postSaturation = prePost;
    gp.glowSaturation = 1.0f;

    float bgLum = luminanceRec709(bgR, bgG, bgB);
    float accMax = std::max({ accR, accG, accB });
    float effAccR = accR, effAccG = accG, effAccB = accB;
    if (accMax < 0.36f) {
        if (accMax < 0.04f) {
            effAccR = effAccG = effAccB = (bgLum >= 0.55f) ? 0.35f : 0.72f;
        }
        else {
            float boost = 0.42f / accMax;
            effAccR = clampf(accR * boost, 0.0f, 1.0f);
            effAccG = clampf(accG * boost, 0.0f, 1.0f);
            effAccB = clampf(accB * boost, 0.0f, 1.0f);
        }
    }
    gp.tintR = clampf(effAccR, 0.0f, 1.0f);
    gp.tintG = clampf(effAccG, 0.0f, 1.0f);
    gp.tintB = clampf(effAccB, 0.0f, 1.0f);
    gp.tintStrength = 0.0f;
    gp.haloTintR = gp.tintR;
    gp.haloTintG = gp.tintG;
    gp.haloTintB = gp.tintB;
    gp.haloTintStrength = 0.0f;
}

void ScreenCompositeGlowBGRA(uint8_t* baseBgra, const uint8_t* glowBgra, int w, int h,
                             bool expandIntoTransparent, const uint8_t* emitterBgra) {
    ScreenCompositeInterpolatedGlowBGRA(baseBgra, nullptr, 0, 0, glowBgra, w, h, 1.0f, w, h, expandIntoTransparent, emitterBgra, w, h);
}

void ScreenCompositeInterpolatedGlowBGRA(uint8_t* baseBgra,
                                         const uint8_t* prevGlowBgra, int prevW, int prevH,
                                         const uint8_t* currGlowBgra, int currW, int currH,
                                         float t, int w, int h,
                                         bool expandIntoTransparent,
                                         const uint8_t* emitterBgra,
                                         int emitterW, int emitterH) {
    if (!baseBgra || w <= 0 || h <= 0) return;
    bool hasCurr = (currGlowBgra != nullptr && currW > 0 && currH > 0);
    bool hasPrev = (prevGlowBgra != nullptr && prevW > 0 && prevH > 0);
    if (!hasCurr && !hasPrev) return;

    float ft = clampf(t, 0.0f, 1.0f);
    if (!hasPrev) ft = 1.0f;
    else if (!hasCurr) ft = 0.0f;
    float it = 1.0f - ft;

    int maxY = std::min(h, std::max(hasCurr ? currH : 0, hasPrev ? prevH : 0));
    int maxX = std::min(w, std::max(hasCurr ? currW : 0, hasPrev ? prevW : 0));
    constexpr float inv255 = 1.0f / 255.0f;

    for (int y = 0; y < maxY; ++y) {
        const uint8_t* cRow = (hasCurr && y < currH) ? (currGlowBgra + static_cast<size_t>(y) * currW * 4) : nullptr;
        const uint8_t* pRow = (hasPrev && y < prevH) ? (prevGlowBgra + static_cast<size_t>(y) * prevW * 4) : nullptr;
        const uint8_t* eRow = (emitterBgra && y < emitterH) ? (emitterBgra + static_cast<size_t>(y) * emitterW * 4) : nullptr;
        uint8_t* bRow = baseBgra + static_cast<size_t>(y) * w * 4;

        for (int x = 0; x < maxX; ++x) {
            float gb = 0.0f, gg = 0.0f, gr = 0.0f, ga = 0.0f;
            if (cRow && x < currW) {
                const uint8_t* g = cRow + x * 4;
                gb += static_cast<float>(g[0]) * ft;
                gg += static_cast<float>(g[1]) * ft;
                gr += static_cast<float>(g[2]) * ft;
                ga += static_cast<float>(g[3]) * ft;
            }
            if (pRow && x < prevW && it > 1e-4f) {
                const uint8_t* g = pRow + x * 4;
                gb += static_cast<float>(g[0]) * it;
                gg += static_cast<float>(g[1]) * it;
                gr += static_cast<float>(g[2]) * it;
                ga += static_cast<float>(g[3]) * it;
            }
            if (ga < 0.5f && gb < 0.5f && gg < 0.5f && gr < 0.5f) continue;

            uint8_t* b = bRow + x * 4;
            float ba = static_cast<float>(b[3]) * inv255;
            if (!expandIntoTransparent && ba <= 1e-4f) continue;

            gb *= inv255;
            gg *= inv255;
            gr *= inv255;
            ga *= inv255;

            if (ba > 1e-4f) {
                float invBa = 1.0f / ba;
                float sb = clampf(static_cast<float>(b[0]) * inv255 * invBa, 0.0f, 1.0f);
                float sg = clampf(static_cast<float>(b[1]) * inv255 * invBa, 0.0f, 1.0f);
                float sr = clampf(static_cast<float>(b[2]) * inv255 * invBa, 0.0f, 1.0f);

                float scrB = 1.0f - (1.0f - sb) * (1.0f - gb);
                float scrG = 1.0f - (1.0f - sg) * (1.0f - gg);
                float scrR = 1.0f - (1.0f - sr) * (1.0f - gr);

                float baseLum = luminanceRec709(sr, sg, sb);
                float lightBgT = clampf((baseLum - 0.52f) / 0.30f, 0.0f, 1.0f);
                float ob = scrB, og = scrG, or_ = scrR;
                if (lightBgT > 1e-4f) {
                    float gMax = std::max({ gr, gg, gb, ga });
                    float emitA = (eRow && x < emitterW) ? (static_cast<float>(eRow[x * 4 + 3]) * inv255) : 0.0f;
                    float edgeCurve = std::pow(clampf(gMax, 0.0f, 1.0f), 0.56f);
                    float effGa = clampf(edgeCurve * 0.94f, 0.0f, 0.96f) * (1.0f - clampf(emitA * 1.15f, 0.0f, 1.0f));
                    float invGa = (gMax > 1e-4f) ? (1.0f / gMax) : 0.0f;
                    float sgr = clampf(gr * invGa, 0.0f, 1.0f);
                    float sgg = clampf(gg * invGa, 0.0f, 1.0f);
                    float sgb = clampf(gb * invGa, 0.0f, 1.0f);
                    float gLum = luminanceRec709(sgr, sgg, sgb);
                    if (gLum > 0.68f) {
                        float d = 0.68f / gLum;
                        sgr *= d; sgg *= d; sgb *= d;
                    }
                    float overR = sr * (1.0f - effGa) + sgr * effGa;
                    float overG = sg * (1.0f - effGa) + sgg * effGa;
                    float overB = sb * (1.0f - effGa) + sgb * effGa;
                    ob = scrB + (overB - scrB) * lightBgT;
                    og = scrG + (overG - scrG) * lightBgT;
                    or_ = scrR + (overR - scrR) * lightBgT;
                }

                float oa = expandIntoTransparent ? std::max(ba, ga) : std::clamp(ba + (1.0f - ba) * ga * 0.45f, 0.0f, 1.0f);
                b[0] = static_cast<uint8_t>(std::round(clampf(ob * oa, 0.0f, oa) * 255.0f));
                b[1] = static_cast<uint8_t>(std::round(clampf(og * oa, 0.0f, oa) * 255.0f));
                b[2] = static_cast<uint8_t>(std::round(clampf(or_ * oa, 0.0f, oa) * 255.0f));
                b[3] = static_cast<uint8_t>(std::round(oa * 255.0f));
            }
            else {

                float oa = std::max({ ga, gr, gg, gb });
                b[0] = static_cast<uint8_t>(std::round(std::min(gb, oa) * 255.0f));
                b[1] = static_cast<uint8_t>(std::round(std::min(gg, oa) * 255.0f));
                b[2] = static_cast<uint8_t>(std::round(std::min(gr, oa) * 255.0f));
                b[3] = static_cast<uint8_t>(std::round(oa * 255.0f));
            }
        }
    }
}

void Shutdown() {
    getOfxHost().shutdown();
}

}
