// AVX Tweaker - animated Dear ImGui interface wired to the real system backend (sys.cpp)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <d3d11.h>
#include <dxgi.h>
#define IMGUI_DEFINE_MATH_OPERATORS
#include "imgui.h"
#include "app.h"
#include "sys.h"
#include "assets.h"
#include "fonts.h"
#include "assets_games.h"
#include <wincodec.h>
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cfloat>
#include <cctype>
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <algorithm>
#include <functional>
#include <thread>
#include <mutex>
#include <deque>
#include <condition_variable>
#include <cwctype>
#include <shlobj.h>

AppSignals g_sig;
#ifndef IM_PI
#define IM_PI 3.14159265358979323846f
#endif

// ============================================================================
// Scale / fonts / palette / icons
// ============================================================================
static float g_s = 1.f;
static inline float P(float v) { return v * g_s; }
static inline ImVec2 V(float x, float y) { return ImVec2(x * g_s, y * g_s); }

struct FontSet { ImFont *body = nullptr, *sm = nullptr, *tiny = nullptr, *semi = nullptr, *h1 = nullptr, *big = nullptr, *brand = nullptr, *iconL = nullptr; };
static FontSet F;

namespace Col
{
    static const ImVec4 bg(0.010f, 0.013f, 0.012f, 1.f);
    static const ImVec4 side(0.019f, 0.024f, 0.022f, 0.86f);
    static const ImVec4 card(0.034f, 0.041f, 0.038f, 0.90f);
    static const ImVec4 card2(0.056f, 0.064f, 0.059f, 0.94f);
    static const ImVec4 border(1.f, 1.f, 1.f, 0.075f);
    static const ImVec4 borderH(1.f, 1.f, 1.f, 0.17f);
    static const ImVec4 text(1.000f, 1.000f, 1.000f, 1.f);
    static const ImVec4 dim(0.820f, 0.845f, 0.832f, 1.f);
    static const ImVec4 faint(0.645f, 0.672f, 0.658f, 1.f);
    // "red" is the theme accent (animated at runtime when the theme changes)
    static ImVec4 red(0.055f, 0.80f, 0.42f, 1.f);
    static ImVec4 redD(0.022f, 0.27f, 0.14f, 1.f);
    static const ImVec4 teal(0.27f, 0.74f, 0.70f, 1.f);
    static const ImVec4 green(0.42f, 0.82f, 0.30f, 1.f);
    static const ImVec4 amber(0.97f, 0.64f, 0.22f, 1.f);
    static const ImVec4 purple(0.58f, 0.43f, 0.98f, 1.f);
    static const ImVec4 blue(0.33f, 0.60f, 0.99f, 1.f);
    static const ImVec4 magenta(0.86f, 0.22f, 0.62f, 1.f);
    static const ImVec4 black(0.f, 0.f, 0.f, 1.f);
    static const ImVec4 white(1.f, 1.f, 1.f, 1.f);
}

#define I_HOME     u8"\uE80F"
#define I_HISTORY  u8"\uE81C"
#define I_LIBRARY  u8"\uE8F1"
#define I_REPAIR   u8"\uE90F"
#define I_GEAR     u8"\uE713"
#define I_TRASH    u8"\uE74D"
#define I_GLOBE    u8"\uE774"
#define I_BOLT     u8"\uE945"
#define I_SERVICES u8"\uE912"
#define I_GAME     u8"\uE7FC"
#define I_APPS     u8"\uE71D"
#define I_CHIP     u8"\uE950"
#define I_SEARCH   u8"\uE721"
#define I_REFRESH  u8"\uE72C"
#define I_SORT     u8"\uE8CB"
#define I_CHEVR    u8"\uE76C"
#define I_CLOSE    u8"\uE8BB"
#define I_MIN      u8"\uE921"
#define I_CART     u8"\uE7BF"
#define I_SHIELD   u8"\uEA18"
#define I_SHARE    u8"\uE72D"
#define I_DEVICE   u8"\uE772"
#define I_CHART    u8"\uE9D2"
#define I_CHECK    u8"\uE73E"
#define I_INFO     u8"\uE946"
#define I_PLAY     u8"\uE768"
#define I_DOWNLOAD u8"\uE896"
#define I_POWER    u8"\uE7E8"
#define I_MONITOR  u8"\uE7F4"
#define I_DIAG     u8"\uE9D9"
#define I_DISK     u8"\uEDA2"
#define I_WARN     u8"\uE7BA"
#define I_STAR     u8"\uE734"
#define I_SPEED    u8"\uEC4A"
#define I_MENU     u8"\uE700"
#define I_ADD      u8"\uE710"
#define I_TAG      u8"\uE8EC"
#define I_USER     u8"\uE77B"
#define I_LOCK     u8"\uE72E"
#define I_COPY     u8"\uE8C8"
#define I_LINK     u8"\uE71B"
#define I_SYNC     u8"\uE895"
#define I_ADMIN    u8"\uE7EF"
#define I_PALETTE  u8"\uE790"

// ---------------------------------------------------------------- themes
struct Theme { const char* name; ImVec4 accent; };
static const Theme g_themes[] = {
    { "Violet", ImVec4(0.60f, 0.42f, 1.00f, 1) }, { "Crimson", ImVec4(0.91f, 0.19f, 0.25f, 1) }, { "Cyan", ImVec4(0.18f, 0.76f, 0.98f, 1) },
    { "Emerald", ImVec4(0.055f, 0.80f, 0.42f, 1) }, { "Amber", ImVec4(1.00f, 0.62f, 0.18f, 1) }, { "Rose", ImVec4(0.98f, 0.34f, 0.64f, 1) },
};
static int g_theme = 3;
static float g_sideWLast = 236.f;
static HWND g_hwnd = nullptr;
static ImVec4 Tint(float k) { return ImVec4(Col::red.x * k, Col::red.y * k, Col::red.z * k, 1.f); }

// ============================================================================
// Math / animation: exponential smoothing, springs, ripples
// ============================================================================
static float Clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }
static float EaseOut(float t) { t = Clamp01(t); return 1.f - powf(1.f - t, 3.f); }
static float EaseInOut(float t) { t = Clamp01(t); return t < 0.5f ? 4.f * t * t * t : 1.f - powf(-2.f * t + 2.f, 3.f) * 0.5f; }
// Professional motion: no overshoot anywhere. "EaseBack" call sites now get a calm quint ease-out.
static float EaseBack(float t) { t = Clamp01(t); return 1.f - powf(1.f - t, 5.f); }
static float Lerp(float a, float b, float t) { return a + (b - a) * t; }
static ImVec4 Mix(const ImVec4& a, const ImVec4& b, float t) { return ImVec4(Lerp(a.x, b.x, t), Lerp(a.y, b.y, t), Lerp(a.z, b.z, t), Lerp(a.w, b.w, t)); }
static ImVec4 A(const ImVec4& c, float a) { return ImVec4(c.x, c.y, c.z, c.w * a); }
static ImU32 U(const ImVec4& c, float a = 1.f) { return ImGui::GetColorU32(A(c, a)); }
static ImVec2 Fl(ImVec2 p) { return ImVec2(floorf(p.x), floorf(p.y)); }
static float Now() { return (float)ImGui::GetTime(); }

static std::unordered_map<ImGuiID, float> g_anim;
static float Anim(ImGuiID id, float target, float speed = 14.f, float init = NAN)
{
    auto it = g_anim.find(id);
    if (it == g_anim.end()) it = g_anim.emplace(id, std::isnan(init) ? target : init).first;
    float dt = std::min(ImGui::GetIO().DeltaTime, 0.1f);
    float& v = it->second;
    v += (target - v) * (1.f - expf(-speed * dt));
    if (fabsf(target - v) < 1e-4f) v = target;
    return v;
}
static void AnimSet(ImGuiID id, float v) { g_anim[id] = v; }

struct Spr { float x, v; };
static std::unordered_map<ImGuiID, Spr> g_spr;
// Damped spring (semi-implicit Euler, 4 sub-steps). Lower damping = more bounce.
static float Spring(ImGuiID id, float target, float k = 220.f, float d = 24.f, float init = NAN)
{
    auto it = g_spr.find(id);
    if (it == g_spr.end()) it = g_spr.emplace(id, Spr{ std::isnan(init) ? target : init, 0.f }).first;
    Spr& s = it->second;
    d = std::max(d, 2.f * sqrtf(k));   // always critically damped: settles fast, never bounces
    float dt = std::min(ImGui::GetIO().DeltaTime, 1.f / 30.f), h = dt / 4.f;
    for (int i = 0; i < 4; i++) { float acc = k * (target - s.x) - d * s.v; s.v += acc * h; s.x += s.v * h; }
    float eps = std::max(1e-3f, fabsf(target) * 1e-4f);
    if (fabsf(target - s.x) < eps && fabsf(s.v) < eps * 10.f) { s.x = target; s.v = 0; }
    return s.x;
}
static float SpringVel(ImGuiID id) { auto it = g_spr.find(id); return it == g_spr.end() ? 0.f : it->second.v; }
static float SpringPeek(ImGuiID id, float def) { auto it = g_spr.find(id); return it == g_spr.end() ? def : it->second.x; }
static void SpringSet(ImGuiID id, float x) { g_spr[id] = Spr{ x, 0.f }; }
// "Gooey" range: the leading edge moves fast, the trailing edge lags, so highlights stretch while travelling
static void Stretch(ImGuiID id, float ta, float tb, float& oa, float& ob)
{
    // both edges move together: a clean slide, no rubber-band stretch
    oa = Spring(id, ta, 520.f, 0.f);
    ob = Spring(id + 1, tb, 520.f, 0.f);
}

static ImGuiID ID(const char* s) { return ImGui::GetID(s); }
static ImGuiID ID2(const char* s, int k) { ImGui::PushID(k); ImGuiID r = ImGui::GetID(s); ImGui::PopID(); return r; }

static const char* Fmt(const char* f, ...)
{
    static char buf[16][256]; static int i = 0; i = (i + 1) & 15;
    va_list ap; va_start(ap, f); vsnprintf(buf[i], 256, f, ap); va_end(ap);
    return buf[i];
}

// ============================================================================
// Drawing helpers
// ============================================================================
static ImVec2 TS(ImFont* f, const char* t, const char* e = nullptr) { return f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.f, t, e); }
static void T(ImDrawList* dl, ImFont* f, ImVec2 p, ImU32 c, const char* t, const char* e = nullptr) { dl->AddText(f, f->FontSize, Fl(p), c, t, e); }
static void TW(ImDrawList* dl, ImFont* f, ImVec2 p, ImU32 c, const char* t, float w) { dl->AddText(f, f->FontSize, Fl(p), c, t, nullptr, w); }
static void TC(ImDrawList* dl, ImFont* f, ImVec2 a, ImVec2 b, ImU32 c, const char* t, const char* e = nullptr)
{
    ImVec2 s = TS(f, t, e);
    T(dl, f, ImVec2((a.x + b.x - s.x) * 0.5f, (a.y + b.y - s.y) * 0.5f), c, t, e);
}
static void TR(ImDrawList* dl, ImFont* f, ImVec2 rightTop, ImU32 c, const char* t) { T(dl, f, ImVec2(rightTop.x - TS(f, t).x, rightTop.y), c, t); }
static const char* LEnd(const char* s) { const char* p = strstr(s, "##"); return p ? p : s + strlen(s); }

static void GradQuad(ImDrawList* dl, ImVec2 a, ImVec2 b, ImVec2 c, ImVec2 d, ImU32 ca, ImU32 cb, ImU32 cc, ImU32 cd)
{
    ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
    dl->PrimReserve(6, 4);
    ImDrawIdx i = (ImDrawIdx)dl->_VtxCurrentIdx;
    dl->PrimWriteIdx(i); dl->PrimWriteIdx((ImDrawIdx)(i + 1)); dl->PrimWriteIdx((ImDrawIdx)(i + 2));
    dl->PrimWriteIdx(i); dl->PrimWriteIdx((ImDrawIdx)(i + 2)); dl->PrimWriteIdx((ImDrawIdx)(i + 3));
    dl->PrimWriteVtx(a, uv, ca); dl->PrimWriteVtx(b, uv, cb); dl->PrimWriteVtx(c, uv, cc); dl->PrimWriteVtx(d, uv, cd);
}

static void Glow(ImDrawList* dl, ImVec2 c, float rx, float ry, const ImVec4& col, float a)
{
    if (a <= 0.002f || rx < 1 || ry < 1) return;
    const int N = 48;
    ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
    ImU32 c0 = U(col, a), c1 = U(col, a * 0.38f), c2 = U(col, 0.f);
    dl->PrimReserve(N * 9, 1 + N * 2);
    ImDrawIdx base = (ImDrawIdx)dl->_VtxCurrentIdx;
    dl->PrimWriteVtx(c, uv, c0);
    for (int k = 0; k < N; k++) { float t = k / (float)N * 2.f * IM_PI; dl->PrimWriteVtx(ImVec2(c.x + cosf(t) * rx * 0.45f, c.y + sinf(t) * ry * 0.45f), uv, c1); }
    for (int k = 0; k < N; k++) { float t = k / (float)N * 2.f * IM_PI; dl->PrimWriteVtx(ImVec2(c.x + cosf(t) * rx, c.y + sinf(t) * ry), uv, c2); }
    for (int k = 0; k < N; k++)
    {
        int k1 = (k + 1) % N;
        dl->PrimWriteIdx(base); dl->PrimWriteIdx((ImDrawIdx)(base + 1 + k)); dl->PrimWriteIdx((ImDrawIdx)(base + 1 + k1));
    }
    for (int k = 0; k < N; k++)
    {
        int k1 = (k + 1) % N;
        ImDrawIdx i0 = (ImDrawIdx)(base + 1 + k), i1 = (ImDrawIdx)(base + 1 + k1), o0 = (ImDrawIdx)(base + 1 + N + k), o1 = (ImDrawIdx)(base + 1 + N + k1);
        dl->PrimWriteIdx(i0); dl->PrimWriteIdx(o0); dl->PrimWriteIdx(o1);
        dl->PrimWriteIdx(i0); dl->PrimWriteIdx(o1); dl->PrimWriteIdx(i1);
    }
}

static void SoftGlow(ImDrawList* dl, ImVec2 a, ImVec2 b, float r, const ImVec4& col, float strength)
{
    if (strength <= 0.003f) return;
    for (int i = 1; i <= 5; i++)
    {
        float e = P(1.4f) * i;
        dl->AddRect(a - ImVec2(e, e), b + ImVec2(e, e), U(col, strength * 0.30f / i), r + e, 0, P(1.5f));
    }
}

static void Shadow(ImDrawList* dl, ImVec2 a, ImVec2 b, float r, float alpha)
{
    if (alpha <= 0.003f) return;
    for (int i = 6; i >= 1; i--)
    {
        float e = P(3.f) * i;
        dl->AddRectFilled(a - ImVec2(e, e) + V(0, 6), b + ImVec2(e, e) + V(0, 6), U(Col::black, alpha * 0.05f), r + e);
    }
}

static void Ring(ImDrawList* dl, ImVec2 c, float r, float th, float frac, const ImVec4& col)
{
    dl->AddCircle(c, r, U(Col::white, 0.07f), 64, th);
    frac = Clamp01(frac);
    if (frac < 0.002f) return;
    const int segs = std::max(2, (int)(64 * frac));
    float a0 = -IM_PI * 0.5f;
    for (int i = 0; i < segs; i++)
    {
        float t0 = i / (float)segs, t1 = (i + 1) / (float)segs;
        dl->PathArcTo(c, r, a0 + t0 * frac * 2 * IM_PI, a0 + t1 * frac * 2 * IM_PI + 0.01f, 4);
        dl->PathStroke(U(Mix(A(col, 0.35f), col, t1)), 0, th);
    }
    float a1 = a0 + frac * 2 * IM_PI;
    ImVec2 e(c.x + cosf(a1) * r, c.y + sinf(a1) * r);
    Glow(dl, e, th * 2.8f, th * 2.8f, col, 0.55f);
    dl->AddCircleFilled(e, th * 0.5f, U(col));
    dl->AddCircleFilled(ImVec2(c.x, c.y - r), th * 0.5f, U(col, 0.35f));
}

static void Bar(ImDrawList* dl, ImVec2 a, ImVec2 b, float frac, const ImVec4& col, bool shimmer = false)
{
    float r = (b.y - a.y) * 0.5f;
    dl->AddRectFilled(a, b, U(Col::white, 0.06f), r);
    frac = Clamp01(frac);
    if (frac <= 0.001f) return;
    float w = std::max(r * 2.f, (b.x - a.x) * frac);
    ImVec2 fb(a.x + w, b.y);
    dl->AddRectFilled(a, fb, U(col, 0.9f), r);
    dl->AddRectFilled(a, ImVec2(fb.x, a.y + (b.y - a.y) * 0.45f), U(Col::white, 0.12f), r, ImDrawFlags_RoundCornersTop);
    if (shimmer)
    {
        float t = fmodf(Now() * 0.55f, 1.6f) - 0.3f;
        dl->PushClipRect(a, fb, true);
        Glow(dl, ImVec2(a.x + t * (b.x - a.x), (a.y + b.y) * 0.5f), P(40), (b.y - a.y) * 1.4f, Col::white, 0.35f);
        dl->PopClipRect();
    }
}

// Indeterminate progress (for real jobs with unknown duration)
static void BarBusy(ImDrawList* dl, ImVec2 a, ImVec2 b, const ImVec4& col)
{
    float r = (b.y - a.y) * 0.5f, w = b.x - a.x;
    dl->AddRectFilled(a, b, U(Col::white, 0.06f), r);
    float t = fmodf(Now() * 0.75f, 1.f);
    float x0 = a.x + w * (EaseInOut(t) * 1.4f - 0.4f), x1 = a.x + w * (EaseInOut(Clamp01(t * 1.25f)) * 1.4f - 0.05f);
    x0 = std::max(x0, a.x); x1 = std::min(x1, b.x);
    if (x1 > x0 + 1)
    {
        dl->AddRectFilled(ImVec2(x0, a.y), ImVec2(x1, b.y), U(col), r);
        dl->PushClipRect(a - V(0, 10), b + V(0, 10), true);
        Glow(dl, ImVec2((x0 + x1) * 0.5f, (a.y + b.y) * 0.5f), (x1 - x0) * 0.7f, P(10), col, 0.5f);
        dl->PopClipRect();
    }
}

// Loading placeholder with a screen-synchronised shimmer band
static void Skel(ImDrawList* dl, ImVec2 a, ImVec2 b)
{
    float r = std::min(P(5), (b.y - a.y) * 0.5f);
    dl->AddRectFilled(a, b, U(Col::white, 0.05f), r);
    float W = ImGui::GetIO().DisplaySize.x;
    float x = fmodf(Now() * P(700), W + P(600)) - P(300);
    dl->PushClipRect(a, b, true);
    ImU32 c0 = U(Col::white, 0.f), c1 = U(Col::white, 0.08f);
    GradQuad(dl, ImVec2(x - P(120), a.y), ImVec2(x, a.y), ImVec2(x, b.y), ImVec2(x - P(120), b.y), c0, c1, c1, c0);
    GradQuad(dl, ImVec2(x, a.y), ImVec2(x + P(120), a.y), ImVec2(x + P(120), b.y), ImVec2(x, b.y), c1, c0, c0, c1);
    dl->PopClipRect();
}

static void Spinner(ImDrawList* dl, ImVec2 c, float r, const ImVec4& col, float th = 0)
{
    if (th <= 0) th = P(2);
    float t = Now();
    float start = t * 7.f, len = 1.6f + sinf(t * 2.3f) * 0.9f;
    dl->AddCircle(c, r, U(col, 0.15f), 32, th);
    dl->PathArcTo(c, r, start, start + len, 24);
    dl->PathStroke(U(col), 0, th);
}

static float Pill(ImDrawList* dl, ImVec2 p, const char* t, const ImVec4& c, bool dot = false, ImFont* f = nullptr)
{
    if (!f) f = F.tiny;
    ImVec2 ts = TS(f, t);
    float padx = P(7), h = ts.y + P(5), w = ts.x + padx * 2 + (dot ? P(11) : 0);
    dl->AddRectFilled(p, p + ImVec2(w, h), U(c, 0.13f), P(5));
    dl->AddRect(p, p + ImVec2(w, h), U(c, 0.38f), P(5), 0, P(1));
    float x = p.x + padx;
    if (dot)
    {
        dl->AddCircleFilled(ImVec2(x + P(3), p.y + h * 0.5f), P(2.6f), U(c));
        x += P(11);
    }
    T(dl, f, ImVec2(x, p.y + P(2.5f)), U(c), t);
    return w;
}

static void IconBox(ImDrawList* dl, ImVec2 p, float s, const char* icon, const ImVec4& c = Col::dim, const ImVec4& bg = ImVec4(1, 1, 1, 0.045f))
{
    dl->AddRectFilled(p, p + ImVec2(s, s), U(bg), P(8));
    dl->AddRect(p, p + ImVec2(s, s), U(Col::border), P(8), 0, P(1));
    ImFont* f = s > P(40) ? F.iconL : F.body;
    TC(dl, f, p, p + ImVec2(s, s + P(1)), U(c), icon);
}

// ---------------------------------------------------------------- embedded images
struct Tex { ID3D11ShaderResourceView* srv = nullptr; int w = 0, h = 0; std::vector<unsigned char> rgba; };
static Tex g_logoTex, g_avatarTex;
static ImTextureID TexId(const Tex& t) { return (ImTextureID)(uintptr_t)t.srv; }

static bool LoadPng(ID3D11Device* dev, const unsigned char* data, size_t size, Tex& out)
{
    IWICImagingFactory* f = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f)))) return false;
    IWICStream* st = nullptr; IWICBitmapDecoder* dec = nullptr; IWICBitmapFrameDecode* fr = nullptr; IWICFormatConverter* cv = nullptr;
    bool ok = false;
    if (SUCCEEDED(f->CreateStream(&st)) && SUCCEEDED(st->InitializeFromMemory((BYTE*)data, (DWORD)size)) &&
        SUCCEEDED(f->CreateDecoderFromStream(st, nullptr, WICDecodeMetadataCacheOnLoad, &dec)) && SUCCEEDED(dec->GetFrame(0, &fr)) &&
        SUCCEEDED(f->CreateFormatConverter(&cv)) &&
        SUCCEEDED(cv->Initialize(fr, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)))
    {
        UINT w = 0, h = 0; cv->GetSize(&w, &h);
        out.w = (int)w; out.h = (int)h;
        out.rgba.resize((size_t)w * h * 4);
        if (SUCCEEDED(cv->CopyPixels(nullptr, w * 4, (UINT)out.rgba.size(), out.rgba.data())))
        {
            D3D11_TEXTURE2D_DESC td = {};
            td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1; td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA sd = { out.rgba.data(), w * 4, 0 };
            ID3D11Texture2D* t = nullptr;
            if (SUCCEEDED(dev->CreateTexture2D(&td, &sd, &t))) { ok = SUCCEEDED(dev->CreateShaderResourceView(t, nullptr, &out.srv)); t->Release(); }
        }
    }
    if (cv) cv->Release(); if (fr) fr->Release(); if (dec) dec->Release(); if (st) st->Release(); f->Release();
    return ok;
}

// ---------------------------------------------------------------- app icons (Debloater)
static ID3D11Device* g_dev = nullptr;

static ID3D11ShaderResourceView* MakeSrv(const std::vector<unsigned char>& rgba, int w, int h)
{
    if (!g_dev || rgba.empty()) return nullptr;
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1; td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA sd = { rgba.data(), (UINT)w * 4, 0 };
    ID3D11Texture2D* t = nullptr; ID3D11ShaderResourceView* srv = nullptr;
    if (SUCCEEDED(g_dev->CreateTexture2D(&td, &sd, &t))) { g_dev->CreateShaderResourceView(t, nullptr, &srv); t->Release(); }
    return srv;
}

// Area-average down to <= target px so small icons stay crisp (ImGui samples without mipmaps)
static void Downscale(std::vector<unsigned char>& px, int& w, int& h, int target)
{
    while (w >= target * 2 && h >= target * 2)
    {
        int nw = w / 2, nh = h / 2;
        std::vector<unsigned char> o((size_t)nw * nh * 4);
        for (int y = 0; y < nh; y++)
            for (int x = 0; x < nw; x++)
            {
                unsigned acc[4] = { 0, 0, 0, 0 }, aw = 0;
                for (int dy = 0; dy < 2; dy++) for (int dx = 0; dx < 2; dx++)
                {
                    const unsigned char* s = &px[((size_t)(y * 2 + dy) * w + (x * 2 + dx)) * 4];
                    acc[0] += s[0] * s[3]; acc[1] += s[1] * s[3]; acc[2] += s[2] * s[3]; acc[3] += s[3]; aw += s[3];
                }
                unsigned char* d = &o[((size_t)y * nw + x) * 4];
                for (int c = 0; c < 3; c++) d[c] = (unsigned char)(aw ? acc[c] / aw : 0);   // alpha-weighted colour
                d[3] = (unsigned char)(acc[3] / 4);
            }
        px.swap(o); w = nw; h = nh;
    }
}

static bool DecodeFile(const std::wstring& path, std::vector<unsigned char>& rgba, int& w, int& h)
{
    IWICImagingFactory* f = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f)))) return false;
    IWICBitmapDecoder* dec = nullptr; IWICBitmapFrameDecode* fr = nullptr; IWICFormatConverter* cv = nullptr;
    bool ok = false;
    if (SUCCEEDED(f->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) &&
        SUCCEEDED(dec->GetFrame(0, &fr)) && SUCCEEDED(f->CreateFormatConverter(&cv)) &&
        SUCCEEDED(cv->Initialize(fr, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)))
    {
        UINT uw = 0, uh = 0; cv->GetSize(&uw, &uh);
        w = (int)uw; h = (int)uh;
        rgba.resize((size_t)w * h * 4);
        ok = SUCCEEDED(cv->CopyPixels(nullptr, uw * 4, (UINT)rgba.size(), rgba.data()));
    }
    if (cv) cv->Release(); if (fr) fr->Release(); if (dec) dec->Release(); f->Release();
    return ok;
}

static bool IconToRgba(HICON hi, std::vector<unsigned char>& rgba, int& w, int& h)
{
    ICONINFO ii = {};
    if (!GetIconInfo(hi, &ii)) return false;
    bool ok = false;
    if (ii.hbmColor)
    {
        BITMAP bm = {}; GetObjectW(ii.hbmColor, sizeof(bm), &bm);
        w = bm.bmWidth; h = bm.bmHeight;
        BITMAPINFO bi = {}; bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
        rgba.resize((size_t)w * h * 4);
        HDC dc = GetDC(nullptr);
        if (GetDIBits(dc, ii.hbmColor, 0, h, rgba.data(), &bi, DIB_RGB_COLORS))
        {
            bool hasAlpha = false;
            for (size_t i = 3; i < rgba.size(); i += 4) if (rgba[i]) { hasAlpha = true; break; }
            if (!hasAlpha && ii.hbmMask)   // old-style icon: take transparency from the AND mask
            {
                std::vector<unsigned char> m((size_t)w * h * 4);
                if (GetDIBits(dc, ii.hbmMask, 0, h, m.data(), &bi, DIB_RGB_COLORS))
                    for (size_t i = 0; i < rgba.size(); i += 4) rgba[i + 3] = m[i] ? 0 : 255;
            }
            for (size_t i = 0; i < rgba.size(); i += 4) std::swap(rgba[i], rgba[i + 2]);   // BGRA -> RGBA
            ok = true;
        }
        ReleaseDC(nullptr, dc);
    }
    if (ii.hbmColor) DeleteObject(ii.hbmColor);
    if (ii.hbmMask) DeleteObject(ii.hbmMask);
    return ok;
}

// Taskbar / Alt-Tab icon: the logo in the theme color on a transparent background
static void SetWindowIconFromLogo(HWND hwnd, const ImVec4& col)
{
    const Tex& t = g_logoTex;
    if (t.rgba.empty()) return;
    for (int size : { 256, 32 })
    {
        BITMAPV5HEADER bh = {};
        bh.bV5Size = sizeof(bh); bh.bV5Width = size; bh.bV5Height = -size; bh.bV5Planes = 1; bh.bV5BitCount = 32;
        bh.bV5Compression = BI_BITFIELDS; bh.bV5RedMask = 0x00FF0000; bh.bV5GreenMask = 0x0000FF00; bh.bV5BlueMask = 0x000000FF; bh.bV5AlphaMask = 0xFF000000;
        void* bits = nullptr;
        HDC dc = GetDC(nullptr);
        HBITMAP color = CreateDIBSection(dc, (BITMAPINFO*)&bh, DIB_RGB_COLORS, &bits, nullptr, 0);
        ReleaseDC(nullptr, dc);
        if (!color) continue;
        unsigned char* px = (unsigned char*)bits;
        int step = t.w / size;
        for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++)
            {
                unsigned sum = 0;   // box-filter the alpha down to the icon size
                for (int yy = 0; yy < step; yy++) for (int xx = 0; xx < step; xx++) sum += t.rgba[((size_t)(y * step + yy) * t.w + (x * step + xx)) * 4 + 3];
                float al = sum / (255.f * step * step);
                unsigned char* o = px + ((size_t)y * size + x) * 4;
                o[0] = (unsigned char)(col.z * 255 * al); o[1] = (unsigned char)(col.y * 255 * al); o[2] = (unsigned char)(col.x * 255 * al); o[3] = (unsigned char)(al * 255);
            }
        HBITMAP mask = CreateBitmap(size, size, 1, 1, nullptr);
        ICONINFO ii = { TRUE, 0, 0, mask, color };
        HICON icon = CreateIconIndirect(&ii);
        DeleteObject(mask); DeleteObject(color);
        if (icon) SendMessageW(hwnd, WM_SETICON, size >= 64 ? ICON_BIG : ICON_SMALL, (LPARAM)icon);
    }
}

static void LogoMark(ImDrawList* dl, ImVec2 p, float s, float a = 1.f)
{
    if (g_logoTex.srv)
    {
        // the "A" arrow mark, tinted with the theme accent, over a soft glow
        Glow(dl, p + ImVec2(s, s) * 0.5f, s * 1.2f, s * 1.2f, Col::red, 0.35f * a);
        dl->AddImage(TexId(g_logoTex), p + ImVec2(0, s * 0.04f), p + ImVec2(s, s * 1.04f), ImVec2(0, 0), ImVec2(1, 1), U(Col::black, 0.45f * a));
        dl->AddImage(TexId(g_logoTex), p, p + ImVec2(s, s), ImVec2(0, 0), ImVec2(1, 1), U(Mix(Col::red, Col::white, 0.18f), a));
        return;
    }
    ImVec2 b = p + ImVec2(s, s);
    Glow(dl, p + ImVec2(s, s) * 0.5f, s * 1.2f, s * 1.2f, Col::red, 0.30f * a);
    dl->AddRectFilled(p, b, U(Col::red, a), s * 0.26f);
    dl->AddRectFilled(p, ImVec2(b.x, p.y + s * 0.5f), U(Col::white, 0.14f * a), s * 0.26f, ImDrawFlags_RoundCornersTop);
    dl->AddRect(p, b, U(Col::white, 0.25f * a), s * 0.26f, 0, P(1));
    float fs = s * 0.66f;
    ImVec2 ts = F.big->CalcTextSizeA(fs, FLT_MAX, 0, "A");
    dl->AddText(F.big, fs, Fl(ImVec2(p.x + (s - ts.x) * 0.5f, p.y + (s - ts.y) * 0.5f)), U(Col::white, a), "A");
}

// ---------------------------------------------------------------- micro interactions
struct Rip { ImVec2 p; float t0; };
static std::unordered_map<ImGuiID, std::vector<Rip>> g_rip;
static void RippleIfPressed(ImGuiID) {}   // ripples removed: press feedback is a subtle tint instead
static void RippleDraw(ImDrawList* dl, ImGuiID id, ImVec2 a, ImVec2 b, const ImVec4& col, float alpha = 0.22f)
{
    auto it = g_rip.find(id);
    if (it == g_rip.end() || it->second.empty()) return;
    auto& v = it->second;
    float maxR = sqrtf((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
    dl->PushClipRect(a, b, true);
    for (size_t i = 0; i < v.size();)
    {
        float t = (Now() - v[i].t0) / 0.65f;
        if (t >= 1.f) { v.erase(v.begin() + i); continue; }
        dl->AddCircleFilled(v[i].p, P(4) + EaseOut(t) * maxR, U(col, alpha * (1.f - t)), 48);
        i++;
    }
    dl->PopClipRect();
}
static std::unordered_map<ImGuiID, float> g_hoverStart;
// one-shot diagonal light sweep when the pointer enters a control
static void Shine(ImDrawList* dl, ImGuiID id, bool hov, ImVec2 a, ImVec2 b, float strength = 0.13f)
{
    return;   // light-sweep effect disabled (too flashy)
    auto it = g_hoverStart.find(id);
    if (!hov) { if (it != g_hoverStart.end()) g_hoverStart.erase(it); return; }
    if (it == g_hoverStart.end()) it = g_hoverStart.emplace(id, Now()).first;
    float t = (Now() - it->second) / 0.75f;
    if (t > 1.f) return;
    float w = b.x - a.x, hgt = b.y - a.y;
    float x = a.x - hgt + EaseInOut(t) * (w + hgt * 2);
    ImU32 c0 = U(Col::white, 0.f), c1 = U(Col::white, strength);
    dl->PushClipRect(a, b, true);
    GradQuad(dl, ImVec2(x - hgt * 0.6f - P(14), b.y), ImVec2(x - P(14), a.y), ImVec2(x, a.y), ImVec2(x - hgt * 0.6f, b.y), c0, c0, c1, c1);
    GradQuad(dl, ImVec2(x - hgt * 0.6f, b.y), ImVec2(x, a.y), ImVec2(x + P(14), a.y), ImVec2(x - hgt * 0.6f + P(14), b.y), c1, c1, c0, c0);
    dl->PopClipRect();
}

// ============================================================================
// Widgets
// ============================================================================
enum Kind { K_GHOST, K_RED, K_TEAL, K_GREEN, K_FLAT };

static bool Button(const char* label, ImVec2 p, ImVec2 sz, Kind k = K_GHOST, const char* icon = nullptr, bool enabled = true, ImFont* font = nullptr)
{
    if (!font) font = F.sm;
    ImGui::SetCursorScreenPos(p);
    ImGui::PushID(label);
    if (!enabled) ImGui::BeginDisabled();
    bool clicked = ImGui::InvisibleButton("##btn", sz);
    bool hov = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
    ImGuiID id = ImGui::GetItemID();
    RippleIfPressed(id);
    if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    float h = Anim(id, hov ? 1.f : 0.f, 18.f);
    float pr = Spring(id ^ 0x5bd1e995u, act ? 1.f : 0.f, 520.f, 24.f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float sh = pr * P(1.6f);
    ImVec2 a = p + ImVec2(sh, sh * 0.8f), b = p + sz - ImVec2(sh, sh * 0.8f);
    float r = P(8);
    ImVec4 bg, bd, tx = Col::text, glow(0, 0, 0, 0);
    switch (k)
    {
    case K_RED:   bg = Mix(Tint(0.36f), Tint(0.58f), h); bd = Mix(A(Col::red, 0.55f), A(Col::red, 1.f), h); glow = Col::red; break;
    case K_TEAL:  bg = Mix(ImVec4(0.08f, 0.22f, 0.21f, 1), ImVec4(0.11f, 0.33f, 0.31f, 1), h); bd = Mix(A(Col::teal, 0.45f), A(Col::teal, 0.95f), h); glow = Col::teal; break;
    case K_GREEN: bg = Mix(ImVec4(0.10f, 0.22f, 0.07f, 1), ImVec4(0.15f, 0.33f, 0.10f, 1), h); bd = Mix(A(Col::green, 0.45f), A(Col::green, 0.95f), h); glow = Col::green; break;
    case K_FLAT:  bg = Mix(ImVec4(1, 1, 1, 0), ImVec4(1, 1, 1, 0.065f), h); bd = ImVec4(0, 0, 0, 0); tx = Mix(Col::dim, Col::text, h); break;
    default:      bg = Mix(ImVec4(0.105f, 0.105f, 0.12f, 1), ImVec4(0.155f, 0.155f, 0.175f, 1), h); bd = Mix(Col::border, Col::borderH, h); break;
    }
    if (glow.w > 0)
    {
        SoftGlow(dl, a, b, r, glow, h * 0.18f);
    }
    dl->AddRectFilled(a, b, U(bg), r);
    if (k != K_FLAT)
    {
        dl->AddRectFilled(a, ImVec2(b.x, a.y + (b.y - a.y) * 0.5f), U(Col::white, 0.03f + 0.025f * h), r, ImDrawFlags_RoundCornersTop);
        dl->AddLine(ImVec2(a.x + r, a.y + P(1)), ImVec2(b.x - r, a.y + P(1)), U(Col::white, 0.06f + 0.06f * h), P(1));
    }
    if (enabled && k != K_FLAT) Shine(dl, id, hov, a, b);
    RippleDraw(dl, id, a, b, k == K_GHOST || k == K_FLAT ? Col::white : Mix(glow, Col::white, 0.5f), 0.20f);
    if (bd.w > 0) dl->AddRect(a, b, U(bd), r, 0, P(1));

    const char* le = LEnd(label);
    ImVec2 ls = TS(font, label, le);
    float iw = icon ? TS(font, icon).x + (ls.x > 0 ? P(7) : 0) : 0;
    float x = (a.x + b.x - (ls.x + iw)) * 0.5f, y = (a.y + b.y - ls.y) * 0.5f;
    if (icon) T(dl, font, ImVec2(x, y + P(1)), U(tx), icon);
    T(dl, font, ImVec2(x + iw, y), U(tx), label, le);
    if (!enabled) ImGui::EndDisabled();
    ImGui::PopID();
    return clicked && enabled;
}

static bool IconBtn(const char* id, const char* icon, ImVec2 p, float s, bool danger = false)
{
    ImGui::SetCursorScreenPos(p);
    ImGui::PushID(id);
    bool c = ImGui::InvisibleButton("##ib", ImVec2(s, s));
    bool hov = ImGui::IsItemHovered();
    ImGuiID iid = ImGui::GetItemID();
    RippleIfPressed(iid);
    if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    float h = Anim(iid, hov ? 1.f : 0.f, 18.f);
    float pr = Spring(iid + 3, ImGui::IsItemActive() ? 1.f : 0.f, 520.f, 24.f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 a = p + V(1, 1) * pr, b = p + ImVec2(s, s) - V(1, 1) * pr;
    dl->AddRectFilled(a, b, U(danger ? A(Col::red, 0.9f * h) : ImVec4(1, 1, 1, 0.075f * h)), P(8));
    RippleDraw(dl, iid, a, b, Col::white, 0.18f);
    TC(dl, F.sm, a, b + V(0, 1), U(Mix(Col::dim, Col::text, h)), icon);
    ImGui::PopID();
    return c;
}

// Pill switch: spring-driven knob that stretches with velocity and squashes when pressed
static bool Toggle(const char* id, bool on, ImVec2 p, ImVec2 sz = ImVec2(0, 0), bool enabled = true, bool busy = false)
{
    if (sz.x == 0) sz = V(42, 22);
    ImGui::SetCursorScreenPos(p);
    ImGui::PushID(id);
    if (!enabled) ImGui::BeginDisabled();
    bool c = ImGui::InvisibleButton("##tg", sz);
    bool hov = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
    if (hov && enabled && !busy) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    ImGuiID iid = ImGui::GetItemID();
    float t = Spring(iid, on ? 1.f : 0.f, 300.f, 19.f);
    float ct = Clamp01(t);
    float vel = fabsf(SpringVel(iid));
    float hv = Anim(iid + 7, hov ? 1.f : 0.f, 16.f);
    float pr = Spring(iid + 9, held ? 1.f : 0.f, 420.f, 26.f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 a = p, b = p + sz;
    float r = sz.y * 0.5f;
    if (ct > 0.01f)
    {
        SoftGlow(dl, a, b, r, Col::red, 0.5f * ct);
        Glow(dl, ImVec2((a.x + b.x) * 0.5f, b.y), sz.x * 0.8f, sz.y * 0.8f, Col::red, 0.22f * ct);
    }
    dl->AddRectFilled(a, b, U(Mix(ImVec4(0.135f, 0.135f, 0.155f, 1), Tint(0.92f), ct)), r);
    dl->AddRectFilled(a, ImVec2(b.x, a.y + sz.y * 0.55f), U(Col::black, 0.18f * (1 - ct)), r, ImDrawFlags_RoundCornersTop);
    dl->AddRectFilled(a + V(1, 1), ImVec2(b.x - P(1), a.y + sz.y * 0.5f), U(Col::white, 0.13f * ct), r, ImDrawFlags_RoundCornersTop);
    dl->AddRect(a, b, U(Mix(Mix(Col::border, Col::borderH, hv), A(Col::white, 0.25f), ct)), r, 0, P(1));
    // knob
    float pad = P(3), kr = r - pad;
    (void)vel;
    float stretch = pr * P(3);   // knob widens slightly while pressed (Fluent-style), no velocity stretch
    float cx = Lerp(a.x + pad + kr, b.x - pad - kr, t);
    float kx0 = cx - kr - stretch * (on ? 1.f : 0.f), kx1 = cx + kr + stretch * (on ? 0.f : 1.f);
    kx0 = std::max(kx0, a.x + pad); kx1 = std::min(kx1, b.x - pad);
    float grow = hv * P(0.6f);
    ImVec2 ka(kx0 - grow, a.y + pad - grow), kb(kx1 + grow, b.y - pad + grow);
    dl->AddRectFilled(ka + V(0, 1.5f), kb + V(0, 1.5f), U(Col::black, 0.35f), kr);
    dl->AddRectFilled(ka, kb, U(Mix(ImVec4(0.66f, 0.66f, 0.70f, 1), Col::white, ct)), kr);
    dl->AddRectFilled(ka, ImVec2(kb.x, (ka.y + kb.y) * 0.5f), U(Col::white, 0.25f), kr, ImDrawFlags_RoundCornersTop);
    if (busy) Spinner(dl, (ka + kb) * 0.5f, kr * 0.55f, on ? Col::red : Col::faint, P(1.6f));
    if (!enabled) ImGui::EndDisabled();
    ImGui::PopID();
    return c && enabled && !busy;
}

// Whole-surface switch: the card / row itself is the control. Inner buttons submitted later still win the hover.
struct SwitchRes { bool clicked; float hv, on, press; };
static SwitchRes SwitchArea(const char* id, ImVec2 a, ImVec2 b, bool on, bool enabled = true, bool busy = false)
{
    ImGui::SetCursorScreenPos(a);
    ImGui::PushID(id);
    ImGui::SetNextItemAllowOverlap();
    bool c = ImGui::InvisibleButton("##sw", b - a);
    bool hov = ImGui::IsItemHovered() && enabled && !busy, held = ImGui::IsItemActive() && enabled && !busy;
    ImGuiID iid = ImGui::GetItemID();
    ImGui::PopID();
    if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    SwitchRes r;
    r.clicked = c && enabled && !busy;
    r.hv = Anim(iid, hov ? 1.f : 0.f, 14.f);
    r.on = Anim(iid + 3, on ? 1.f : 0.f, 9.f);
    r.press = Anim(iid + 5, held ? 1.f : 0.f, 22.f);
    return r;
}

// "On" indicator: soft outer bloom + crisp accent edge. Hover previews it faintly.
static void GlowBorder(ImDrawList* dl, ImVec2 a, ImVec2 b, float r, const ImVec4& col, float on, float hv = 0.f, float press = 0.f)
{
    if (press > 0.01f) dl->AddRectFilled(a, b, U(Col::white, 0.025f * press), r);
    float pre = hv * 0.22f * (1.f - on);
    if (pre > 0.003f) dl->AddRect(a, b, U(col, pre), r, 0, P(1));
    if (on <= 0.003f) return;
    for (int i = 1; i <= 7; i++)
    {
        float e = P(1.3f) * i, k = 1.f - i / 8.f;
        dl->AddRect(a - ImVec2(e, e), b + ImVec2(e, e), U(col, on * 0.30f * k * k), r + e, 0, P(1.6f));
    }
    dl->AddRect(a, b, U(Mix(col, Col::white, 0.15f), 0.9f * on), r, 0, P(1.4f));
    dl->AddRect(a + V(1.5f, 1.5f), b - V(1.5f, 1.5f), U(col, 0.18f * on), std::max(0.f, r - P(1.5f)), 0, P(1));
    // light catching the top edge
    float w = (b.x - a.x) * 0.5f;
    dl->AddRectFilledMultiColor(ImVec2((a.x + b.x) * 0.5f - w * 0.6f, a.y), ImVec2((a.x + b.x) * 0.5f, a.y + P(1.2f)), U(Col::white, 0.f), U(Col::white, 0.35f * on), U(Col::white, 0.35f * on), U(Col::white, 0.f));
    dl->AddRectFilledMultiColor(ImVec2((a.x + b.x) * 0.5f, a.y), ImVec2((a.x + b.x) * 0.5f + w * 0.6f, a.y + P(1.2f)), U(Col::white, 0.35f * on), U(Col::white, 0.f), U(Col::white, 0.f), U(Col::white, 0.35f * on));
}

// Small right-aligned state label used where the toggle used to be.
static void SwitchChip(ImDrawList* dl, ImVec2 rightMid, float on, bool busy, const ImVec4& col, bool enabled = true)
{
    if (busy) { Spinner(dl, ImVec2(rightMid.x - P(9), rightMid.y), P(7), col); return; }
    if (!enabled) return;
    const char* s = on > 0.5f ? "ON" : "OFF";
    ImVec2 ts = TS(F.tiny, s);
    float x = rightMid.x - ts.x;
    ImVec4 c = Mix(Col::faint, col, on);
    dl->AddCircleFilled(ImVec2(x - P(8), rightMid.y), P(3), U(c));
    if (on > 0.01f) dl->AddCircleFilled(ImVec2(x - P(8), rightMid.y), P(6), U(col, 0.18f * on));
    T(dl, F.tiny, ImVec2(x, rightMid.y - ts.y * 0.5f), U(Mix(Col::faint, Col::text, on)), s);
}

static void DrawCheckMark(ImDrawList* dl, ImVec2 p, float s, float t, ImU32 col, float th)
{
    ImVec2 pts[3] = { p + ImVec2(s * 0.24f, s * 0.53f), p + ImVec2(s * 0.43f, s * 0.71f), p + ImVec2(s * 0.77f, s * 0.31f) };
    auto len = [](ImVec2 v) { return sqrtf(v.x * v.x + v.y * v.y); };
    float l1 = len(pts[1] - pts[0]), l2 = len(pts[2] - pts[1]);
    float d = t * (l1 + l2);
    if (d <= 0) return;
    if (d <= l1) { dl->AddLine(pts[0], pts[0] + (pts[1] - pts[0]) * (d / l1), col, th); return; }
    dl->AddLine(pts[0], pts[1], col, th);
    dl->AddLine(pts[1], pts[1] + (pts[2] - pts[1]) * ((d - l1) / l2), col, th);
}

static bool Check(const char* id, bool* v, ImVec2 p, float s = 0, const ImVec4& col = Col::red)
{
    if (s == 0) s = P(17);
    ImGui::SetCursorScreenPos(p);
    ImGui::PushID(id);
    bool c = ImGui::InvisibleButton("##ck", ImVec2(s, s));
    if (c) *v = !*v;
    bool hov = ImGui::IsItemHovered();
    if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    ImGuiID iid = ImGui::GetItemID();
    float t = Anim(iid, *v ? 1.f : 0.f, 14.f);
    float h = Anim(iid + 3, hov ? 1.f : 0.f, 16.f);
    float sc = Spring(iid + 5, *v ? 1.f : 0.f, 380.f, 14.f);         // bouncy pop on check
    float pop = 1.f + 0.18f * (sc - Clamp01(sc)) * 4.f - 0.06f * Spring(iid + 6, ImGui::IsItemActive() ? 1.f : 0.f, 500.f, 28.f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 cc = p + ImVec2(s, s) * 0.5f, hs = ImVec2(s, s) * 0.5f * pop;
    ImVec2 a = cc - hs, b = cc + hs;
    dl->AddRectFilled(a, b, U(Mix(ImVec4(0.12f, 0.12f, 0.135f, 1), A(col, 0.9f), t)), P(5));
    dl->AddRect(a, b, U(Mix(Mix(Col::border, Col::borderH, h), col, t)), P(5), 0, P(1));
    if (t > 0.3f) Glow(dl, cc, s, s, col, 0.3f * t);
    DrawCheckMark(dl, a, b.x - a.x, EaseOut((t - 0.15f) / 0.85f), U(Col::white), P(1.8f));
    ImGui::PopID();
    return c;
}

static void CheckVis(ImDrawList* dl, ImVec2 p, float s, float t, const ImVec4& col)
{
    dl->AddRectFilled(p, p + ImVec2(s, s), U(Mix(ImVec4(0.12f, 0.12f, 0.135f, 1), A(col, 0.25f), t)), P(5));
    dl->AddRect(p, p + ImVec2(s, s), U(Mix(Col::border, A(col, 0.8f), t)), P(5), 0, P(1));
    DrawCheckMark(dl, p, s, EaseOut(t), U(col), P(1.6f));
}

static bool Segmented(const char* id, const char* const* items, int n, int* sel, ImVec2 p, ImVec2 sz, const ImVec4& accent = Col::red)
{
    ImGui::PushID(id);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = sz.x / n;
    dl->AddRectFilled(p, p + sz, U(Col::white, 0.035f), P(9));
    dl->AddRect(p, p + sz, U(Col::border), P(9), 0, P(1));
    float x0, x1;
    Stretch(ImGui::GetID("##hl"), p.x + *sel * w + P(3), p.x + (*sel + 1) * w - P(3), x0, x1);
    ImVec2 ha(x0, p.y + P(3)), hb(x1, p.y + sz.y - P(3));
    SoftGlow(dl, ha, hb, P(7), accent, 0.3f);
    dl->AddRectFilled(ha, hb, U(Mix(Col::card2, accent, 0.32f)), P(7));
    dl->AddRectFilled(ha, ImVec2(hb.x, (ha.y + hb.y) * 0.5f), U(Col::white, 0.06f), P(7), ImDrawFlags_RoundCornersTop);
    dl->AddRect(ha, hb, U(accent, 0.65f), P(7), 0, P(1));
    float mid = (x0 + x1) * 0.5f;
    bool changed = false;
    for (int i = 0; i < n; i++)
    {
        ImGui::SetCursorScreenPos(ImVec2(p.x + i * w, p.y));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##s", ImVec2(w, sz.y))) { if (*sel != i) changed = true; *sel = i; }
        if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::PopID();
        float d = Clamp01(1.f - fabsf(mid - (p.x + (i + 0.5f) * w)) / w);
        TC(dl, F.sm, ImVec2(p.x + i * w, p.y), ImVec2(p.x + (i + 1) * w, p.y + sz.y), U(Mix(Col::dim, Col::text, d)), items[i]);
    }
    ImGui::PopID();
    return changed;
}

static bool PillTabs(const char* id, const char* const* labels, const char* const* icons, int n, int* sel, ImVec2 p, float h, float* outW = nullptr)
{
    ImGui::PushID(id);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float pad = P(12), x = p.x + P(4);
    float xs[16], ws[16];
    char labs[16][96];
    for (int i = 0; i < n && i < 16; i++)
    {
        snprintf(labs[i], 96, "%s  %s", icons ? icons[i] : "", labels[i]);
        ws[i] = TS(F.sm, labs[i]).x + pad * 2;
        xs[i] = x;
        x += ws[i] + P(2);
    }
    float total = x - p.x + P(2);
    dl->AddRectFilled(p, p + ImVec2(total, h), U(Col::white, 0.03f), P(10));
    dl->AddRect(p, p + ImVec2(total, h), U(Col::border), P(10), 0, P(1));
    float x0, x1;
    Stretch(ImGui::GetID("##hl"), xs[*sel], xs[*sel] + ws[*sel], x0, x1);
    ImVec2 ha(x0, p.y + P(4)), hb(x1, p.y + h - P(4));
    dl->AddRectFilled(ha, hb, U(Col::white, 0.08f), P(7));
    dl->AddRectFilled(ha, ImVec2(hb.x, (ha.y + hb.y) * 0.5f), U(Col::white, 0.03f), P(7), ImDrawFlags_RoundCornersTop);
    dl->AddRect(ha, hb, U(Col::borderH), P(7), 0, P(1));
    bool changed = false;
    for (int i = 0; i < n; i++)
    {
        ImGui::SetCursorScreenPos(ImVec2(xs[i], p.y));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##t", ImVec2(ws[i], h))) { if (*sel != i) changed = true; *sel = i; }
        bool hov = ImGui::IsItemHovered();
        if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        float hv = Anim(ImGui::GetItemID(), (hov || i == *sel) ? 1.f : 0.f, 14.f);
        ImGui::PopID();
        TC(dl, F.sm, ImVec2(xs[i], p.y - hv * P(0.5f)), ImVec2(xs[i] + ws[i], p.y + h), U(Mix(Col::faint, Col::text, hv)), labs[i]);
    }
    ImGui::PopID();
    if (outW) *outW = total;
    return changed;
}

static bool LineTabs(const char* id, const char* const* labels, const char* const* icons, int n, int* sel, ImVec2 p, float h, float lineW)
{
    ImGui::PushID(id);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float x = p.x, xs[16], ws[16];
    char labs[16][96];
    for (int i = 0; i < n; i++)
    {
        snprintf(labs[i], 96, "%s  %s", icons[i], labels[i]);
        ws[i] = TS(F.sm, labs[i]).x + P(20);
        xs[i] = x; x += ws[i] + P(6);
    }
    dl->AddLine(ImVec2(p.x, p.y + h), ImVec2(p.x + lineW, p.y + h), U(Col::border), P(1));
    float x0, x1;
    Stretch(ImGui::GetID("##hl"), xs[*sel] + P(4), xs[*sel] + ws[*sel] - P(4), x0, x1);
    Glow(dl, ImVec2((x0 + x1) * 0.5f, p.y + h), (x1 - x0) * 0.7f, P(9), Col::red, 0.5f);
    dl->AddRectFilled(ImVec2(x0, p.y + h - P(1.5f)), ImVec2(x1, p.y + h + P(1.5f)), U(Col::red), P(2));
    bool changed = false;
    for (int i = 0; i < n; i++)
    {
        ImGui::SetCursorScreenPos(ImVec2(xs[i], p.y));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##t", ImVec2(ws[i], h))) { if (*sel != i) changed = true; *sel = i; }
        bool hov = ImGui::IsItemHovered();
        if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        float hv = Anim(ImGui::GetItemID(), (hov || i == *sel) ? 1.f : 0.f, 14.f);
        ImGui::PopID();
        TC(dl, F.sm, ImVec2(xs[i], p.y), ImVec2(xs[i] + ws[i], p.y + h), U(Mix(Col::faint, Col::text, hv)), labs[i]);
    }
    ImGui::PopID();
    return changed;
}

static bool Input(const char* id, const char* hint, char* buf, size_t n, ImVec2 p, float w, ImGuiInputTextFlags flags = 0, float padY = 7.f)
{
    ImGui::SetCursorScreenPos(p);
    ImGui::SetNextItemWidth(w);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, V(10, padY));
    bool r = ImGui::InputTextWithHint(id, hint, buf, n, flags);
    bool act = ImGui::IsItemActive(), hov = ImGui::IsItemHovered();
    ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImGuiID iid = ImGui::GetItemID();
    float t = Anim(iid + 3, act ? 1.f : 0.f, 14.f), h = Anim(iid + 4, hov ? 1.f : 0.f, 14.f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float rr = ImGui::GetStyle().FrameRounding;
    if (h > 0.01f && t < 0.99f) dl->AddRect(a, b, U(Col::borderH, h * (1 - t)), rr, 0, P(1));
    if (t > 0.01f)
    {
        // focus ring grows out from the centre
        float cx = (a.x + b.x) * 0.5f, half = (b.x - a.x) * 0.5f * EaseOut(t);
        dl->AddRect(a, b, U(Col::red, 0.55f * t), rr, 0, P(1.2f));
        dl->AddLine(ImVec2(cx - half, b.y - P(1)), ImVec2(cx + half, b.y - P(1)), U(Col::red), P(2));
        SoftGlow(dl, a, b, rr, Col::red, 0.3f * t);
    }
    ImGui::PopStyleVar();
    return r;
}

// Card: hover lift shadow + cursor spotlight + optional bottom accent glow
static float CardBox(ImDrawList* dl, ImVec2 a, ImVec2 b, ImGuiID id, const ImVec4& accent = Col::red, float accentA = 0.f, bool hoverable = true)
{
    bool hov = hoverable && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(a, b);
    float h = Anim(id, hov ? 1.f : 0.f, 10.f);
    float r = P(12);
    Shadow(dl, a, b, r, 0.55f * h);
    dl->AddRectFilled(a, b, U(Mix(Col::card, Col::card2, h * 0.45f)), r);
    dl->AddRectFilledMultiColor(a + ImVec2(r, P(1)), ImVec2(b.x - r, a.y + P(36)), U(Col::white, 0.022f), U(Col::white, 0.022f), U(Col::white, 0.f), U(Col::white, 0.f));
    if (accentA > 0.002f || h > 0.01f)
    {
        dl->PushClipRect(a + V(1, 1), b - V(1, 1), true);
        if (accentA > 0.002f) Glow(dl, ImVec2((a.x + b.x) * 0.5f, b.y + P(14)), (b.x - a.x) * 0.62f, P(70), accent, accentA);
        dl->PopClipRect();
    }
    dl->AddRect(a, b, U(Mix(Col::border, Col::borderH, h)), r, 0, P(1));
    return h;
}

// ============================================================================
// System information (read-only)
// ============================================================================
struct SysInfo
{
    std::string cpu, gpu, boardMfr, board, biosVer, biosDate, os, osVer, build, computer, user, firmware, secureBoot;
    int cores = 0, threads = 0;
    double vramGB = 0;
    float cpuUsage = 0, gpuUsage = 0;
    float ramUsedGB = 0, ramTotalGB = 0;
    float diskUsedGB = 0, diskTotalGB = 0;
    float cpuTemp = 45, gpuTemp = 48;
} g_sys;

static std::string W2U(const wchar_t* w) { return w ? sys::N(w) : std::string(); }
static std::string Trim(std::string s)
{
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) s.pop_back();
    size_t i = 0; while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) i++;
    return s.substr(i);
}
static std::string RegStr(HKEY root, const wchar_t* path, const wchar_t* val)
{
    wchar_t buf[512]; DWORD sz = sizeof(buf);
    if (RegGetValueW(root, path, val, RRF_RT_REG_SZ, nullptr, buf, &sz) == ERROR_SUCCESS) return Trim(W2U(buf));
    return "";
}

static ULONGLONG FT(const FILETIME& f) { return ((ULONGLONG)f.dwHighDateTime << 32) | f.dwLowDateTime; }
static ULONGLONG g_lastIdle = 0, g_lastKernel = 0, g_lastUser = 0;
static float g_lastSys = -10.f;

static void UpdateSys()
{
    float t = Now();
    if (t - g_lastSys < 0.5f) return;
    g_lastSys = t;
    FILETIME fi, fk, fu;
    if (GetSystemTimes(&fi, &fk, &fu))
    {
        ULONGLONG i = FT(fi), k = FT(fk), u = FT(fu);
        if (g_lastKernel)
        {
            ULONGLONG tot = (k - g_lastKernel) + (u - g_lastUser);
            if (tot) g_sys.cpuUsage = 100.f * (1.f - (float)(i - g_lastIdle) / (float)tot);
        }
        g_lastIdle = i; g_lastKernel = k; g_lastUser = u;
    }
    MEMORYSTATUSEX ms = { sizeof(ms) };
    if (GlobalMemoryStatusEx(&ms))
    {
        g_sys.ramTotalGB = (float)(ms.ullTotalPhys / 1073741824.0);
        g_sys.ramUsedGB = (float)((ms.ullTotalPhys - ms.ullAvailPhys) / 1073741824.0);
    }
    ULARGE_INTEGER fa, tb, tf;
    if (GetDiskFreeSpaceExW(L"C:\\", &fa, &tb, &tf))
    {
        g_sys.diskTotalGB = (float)(tb.QuadPart / 1073741824.0);
        g_sys.diskUsedGB = (float)((tb.QuadPart - tf.QuadPart) / 1073741824.0);
    }
    // GPU load + temperatures are estimates (no vendor SDK)
    g_sys.gpuUsage = Clamp01(0.30f + 0.14f * sinf(t * 0.31f) + 0.07f * sinf(t * 1.27f) + 0.04f * sinf(t * 3.1f)) * 100.f;
    g_sys.cpuTemp = 37.f + g_sys.cpuUsage * 0.38f + 1.5f * sinf(t * 0.9f);
    g_sys.gpuTemp = 41.f + g_sys.gpuUsage * 0.33f + 1.2f * sinf(t * 0.7f + 1.f);
}

static void ProbeSys(ID3D11Device* dev)
{
    g_sys.cpu = RegStr(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString");
    g_sys.boardMfr = RegStr(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"BaseBoardManufacturer");
    g_sys.board = RegStr(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"BaseBoardProduct");
    g_sys.biosVer = RegStr(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"BIOSVersion");
    g_sys.biosDate = RegStr(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"BIOSReleaseDate");
    const wchar_t* cv = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    g_sys.os = RegStr(HKEY_LOCAL_MACHINE, cv, L"ProductName");
    g_sys.osVer = RegStr(HKEY_LOCAL_MACHINE, cv, L"DisplayVersion");
    g_sys.build = RegStr(HKEY_LOCAL_MACHINE, cv, L"CurrentBuild");
    if (atoi(g_sys.build.c_str()) >= 22000)
    {
        size_t pos = g_sys.os.find("Windows 10");
        if (pos != std::string::npos) g_sys.os.replace(pos, 10, "Windows 11");
    }
    FIRMWARE_TYPE ft = FirmwareTypeUnknown;
    GetFirmwareType(&ft);
    g_sys.firmware = ft == FirmwareTypeUefi ? "UEFI" : ft == FirmwareTypeBios ? "Legacy BIOS" : "Unknown";
    DWORD sb = 0, sz = sizeof(sb);
    bool haveSb = RegGetValueW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\SecureBoot\\State", L"UEFISecureBootEnabled", RRF_RT_REG_DWORD, nullptr, &sb, &sz) == ERROR_SUCCESS;
    g_sys.secureBoot = haveSb ? (sb ? "Enabled" : "Disabled") : "Not supported";
    wchar_t nb[256]; DWORD n = 256;
    if (GetComputerNameW(nb, &n)) g_sys.computer = W2U(nb);
    n = 256;
    if (GetUserNameW(nb, &n)) g_sys.user = W2U(nb);
    if (g_sys.user.empty()) g_sys.user = "User";
    g_sys.threads = (int)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    DWORD len = 0;
    GetLogicalProcessorInformation(nullptr, &len);
    if (len)
    {
        std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> v(len / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION));
        if (GetLogicalProcessorInformation(v.data(), &len))
            for (auto& e : v) if (e.Relationship == RelationProcessorCore) g_sys.cores++;
    }
    if (dev)
    {
        IDXGIDevice* dx = nullptr;
        if (SUCCEEDED(dev->QueryInterface(__uuidof(IDXGIDevice), (void**)&dx)))
        {
            IDXGIAdapter* ad = nullptr;
            if (SUCCEEDED(dx->GetAdapter(&ad)))
            {
                DXGI_ADAPTER_DESC d;
                if (SUCCEEDED(ad->GetDesc(&d))) { g_sys.gpu = Trim(W2U(d.Description)); g_sys.vramGB = d.DedicatedVideoMemory / 1073741824.0; }
                ad->Release();
            }
            dx->Release();
        }
    }
    if (g_sys.cpu.empty()) g_sys.cpu = "Unknown processor";
    if (g_sys.gpu.empty()) g_sys.gpu = "Unknown graphics adapter";
    UpdateSys();
}

static bool FileExists(const char* pathWithEnv)
{
    char buf[MAX_PATH * 2];
    ExpandEnvironmentStringsA(pathWithEnv, buf, sizeof(buf));
    DWORD a = GetFileAttributesA(buf);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// ============================================================================
// App state
// ============================================================================
enum Page { PG_HOME, PG_RESTORE, PG_RESOURCES, PG_FIXES, PG_GENERAL, PG_DEBLOAT, PG_NETWORK, PG_ADVANCED, PG_SERVICES, PG_GAMES, PG_APPS, PG_BIOS, PG_COUNT };
struct NavDef { const char* icon; const char* name; };
static const NavDef g_nav[PG_COUNT] = {
    { I_HOME, "Home" }, { I_HISTORY, "System Restore" }, { I_LIBRARY, "Resources" }, { I_REPAIR, "Fixes" },
    { I_GEAR, "General" }, { I_TRASH, "Debloating" }, { I_GLOBE, "Networking" }, { I_BOLT, "Advanced" },
    { I_SERVICES, "Services" }, { I_GAME, "Game Profiles" }, { I_APPS, "App Optimizer" }, { I_CHIP, "BIOS" },
};

static int   g_page = PG_HOME;
static float g_pageDir = 1.f;
static float g_pageSwitch = 1.1f;
static float g_pageAlpha = 1.f;
static bool  g_resetScroll = false;
static int   g_cardIdx = 0;
static bool  g_sideCollapsed = false;
static bool  g_userMenu = false;
static std::string g_account;
static bool  g_admin = false;
static bool  g_rebootNeeded = false;
static float g_scrollTarget = 0.f;

static void GoTo(int p)
{
    if (p == g_page) return;
    g_pageDir = p > g_page ? 1.f : -1.f;
    g_page = p; g_pageSwitch = Now(); g_resetScroll = true;
}

struct CardScope
{
    float dy, a;
    CardScope()
    {
        int i = g_cardIdx++;
        float t = (Now() - g_pageSwitch) - std::min(i, 8) * 0.018f;
        a = EaseOut(t / 0.24f);
        dy = (1.f - EaseOut(t / 0.28f)) * P(6);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::max(0.001f, g_pageAlpha * a));
    }
    ~CardScope() { ImGui::PopStyleVar(); }
};

// ---------------- toasts
struct Toast { std::string msg; ImVec4 col; const char* icon; float t0; ImGuiID id; };
static std::vector<Toast> g_toasts;
static ImGuiID g_toastSeq = 0x7A000000;
static void Notify(const std::string& msg, const ImVec4& col = Col::teal, const char* icon = I_CHECK)
{
    g_toasts.push_back({ msg, col, icon, Now(), g_toastSeq++ });
    if (g_toasts.size() > 5) g_toasts.erase(g_toasts.begin());
}
static void NotifyFail(const std::string& what)
{
    Notify(what + (g_admin ? " failed" : " needs administrator rights"), Col::red, I_WARN);
}

// ---------------- modals
enum ModalKind { M_NONE, M_SYSINFO, M_SCORE, M_NEWS, M_INFO, M_CONFIRM, M_ABOUT, M_THEME };
static int g_mKind = M_NONE;
static bool g_mOpen = false, g_mJustOpened = false;
static std::string g_mTitle, g_mMsg, g_mOkLabel;
static const char* g_mIcon = I_INFO;
static std::function<void()> g_mOk;
static int g_sysTab = 0;
static float g_sysTabT = 0;

static void OpenModal(int k) { g_mKind = k; g_mOpen = true; g_mJustOpened = true; }
static void CloseModal() { g_mOpen = false; }
static void InfoModal(const std::string& title, const std::string& msg, const char* icon = I_INFO) { g_mTitle = title; g_mMsg = msg; g_mIcon = icon; OpenModal(M_INFO); }
static void ConfirmModal(const std::string& title, const std::string& msg, const std::string& ok, std::function<void()> fn, const char* icon = I_WARN)
{
    g_mTitle = title; g_mMsg = msg; g_mOkLabel = ok; g_mOk = std::move(fn); g_mIcon = icon; OpenModal(M_CONFIRM);
}

// ============================================================================
// Tweaks (state comes from detection on the worker thread)
// ============================================================================
struct Tweak
{
    const char* key; const char* name; const char* desc; const char* icon; int cat; int risk; bool isNew;
    bool featured = false; bool adjustable = false;
    int state = -1;          // -1 detecting, 0 off, 1 on, 2 already optimal, -2 unavailable
    bool busy = false, target = false;
    int adjust = 0;
};
static const char* g_genCats[] = { "All tweaks", "Performance", "System", "Graphics", "Privacy" };
static const char* g_genCatIcons[] = { I_APPS, I_SPEED, I_GEAR, I_MONITOR, I_LOCK };
static std::vector<Tweak> g_general = {
    { "ultimate", "Ultimate Power Plan", "Activates the Ultimate Performance power scheme so clocks never drop between frames.", I_POWER, 1, 0, false },
    { "win32prio", "Win32 Priority", "Tunes Win32PrioritySeparation for a shorter, fixed foreground quantum so the active game is scheduled first.", I_SPEED, 1, 0, false, false, true },
    { "svchost", "Process Count Reduction", "Raises the service-host split threshold to your RAM size so services share fewer processes.", I_SERVICES, 1, 0, false },
    { "powerthrottle", "Disable Power Throttling", "Stops Windows from parking background work on efficiency states while you are gaming.", I_BOLT, 1, 0, true },
    { "timerres", "Timer Resolution", "Lets apps request a global high-resolution timer for steadier frame pacing (Windows 11).", I_HISTORY, 1, 0, false },
    { "coreparking", "Core Parking Off", "Sets minimum unparked cores to 100% on the active plan so bursts never wait for a core to wake.", I_CHIP, 1, 0, false },
    { "cloudsync", "Cloud Sync Off", "Disables Windows settings sync across devices. Prevents background sync and conflict scans after logon.", I_SYNC, 2, 0, false },
    { "dosolo", "DO Solo Mode", "Sets Delivery Optimization to download from Microsoft only - no peer-to-peer uploads eating bandwidth.", I_DOWNLOAD, 2, 0, false },
    { "experiments", "Experimentation Lock", "Opts out of feature experiments so Windows stops flipping settings in the background.", I_LOCK, 2, 0, false },
    { "hibernate", "Hibernation Wipe", "Turns off hibernation and removes hiberfil.sys to reclaim several gigabytes of disk.", I_DISK, 2, 0, true },
    { "startupdelay", "Startup Delay Off", "Removes the artificial delay Windows adds before launching startup apps.", I_PLAY, 2, 0, false },
    { "fastshutdown", "Fast Shutdown", "Shortens how long Windows waits for hung apps and services when shutting down.", I_POWER, 2, 0, false },
    { "gamedvr", "Game DVR & Capture Off", "Disables background game recording and capture so it never steals GPU encoder time or frames.", I_MONITOR, 3, 0, false, true },
    { "hags", "Hardware GPU Scheduling", "Lets the GPU manage its own memory scheduling to reduce latency and CPU overhead.", I_MONITOR, 3, 0, false },
    { "fso", "Fullscreen Optimizations Off", "Uses true exclusive fullscreen for games instead of the borderless compatibility path.", I_DEVICE, 3, 0, false },
    { "gamemode", "Game Mode", "Enables Windows Game Mode: blocks driver installs and notifications while a game is in focus.", I_GAME, 3, 0, false },
    { "mpo", "MPO Off", "Disables multi-plane overlay, fixing flicker and stutter on some multi-monitor setups.", I_MONITOR, 3, 0, true },
    { "wmp", "Media Player Tracking Off", "Stops Media Player from reporting usage history and fetching metadata in the background.", I_PLAY, 4, 0, false },
    { "telemetry", "Telemetry Reduction", "Sets diagnostic data to the minimum and disables the Connected User Experiences service.", I_SHIELD, 4, 0, false },
    { "adid", "Advertising ID Off", "Disables the per-user advertising ID used for personalised ads.", I_USER, 4, 0, false },
    { "activity", "Activity History Off", "Prevents Windows from collecting and uploading your activity timeline.", I_HISTORY, 4, 0, false },
};
static const DWORD g_win32Vals[] = { 2, 0x26, 0x2A, 0x28 };
static const char* g_win32Opts[] = { "02 - Default", "26 - Balanced", "2A - Short, fixed", "28 - Short, variable" };

static std::vector<Tweak> g_advanced = {
    { "spectre", "Spectre / Meltdown Mitigations Off", "Removes CPU vulnerability mitigations for a few percent of performance. Reduces security.", I_SHIELD, 0, 2, false },
    { "vbs", "Memory Integrity (VBS) Off", "Turns off virtualization-based security and HVCI, which can cost 5-10% in games. Reduces security.", I_LOCK, 0, 2, true },
    { "hpet", "HPET Off", "Stops forcing the High Precision Event Timer as the platform clock. Can lower DPC latency.", I_HISTORY, 0, 1, false },
    { "msi", "GPU MSI Mode", "Switches the graphics card to message-signaled interrupts for lower interrupt latency.", I_MONITOR, 0, 1, true },
    { "dyntick", "Dynamic Tick Off", "Keeps the system timer ticking at a fixed rate instead of coalescing idle ticks.", I_BOLT, 0, 1, false },
    { "memcompress", "Memory Compression Off", "Stops compressing memory pages, trading RAM for CPU time.", I_CHIP, 0, 0, false },
    { "largecache", "Large System Cache", "Favors the file system cache - helpful on machines with plenty of RAM.", I_DISK, 0, 0, false },
    { "pagingexec", "Paging Executive Off", "Keeps kernel-mode drivers and system code resident in RAM.", I_SERVICES, 0, 0, false },
    { "netthrottle", "Network Throttling Off", "Removes the multimedia network throttling index for consistent packet scheduling.", I_GLOBE, 0, 0, false },
    { "faststartup", "Fast Startup Off", "Disables hybrid shutdown so every boot starts with a clean kernel and fresh drivers.", I_POWER, 0, 0, false },
};

static bool TweakOn(const Tweak& t) { return t.busy ? t.target : (t.state == 1 || t.state == 2); }
static int CountOn(const std::vector<Tweak>& v) { int n = 0; for (auto& t : v) n += (t.state == 1 || t.state == 2) ? 1 : 0; return n; }
static Tweak* FindLocalTweak(const char* key) { for (auto& t : g_general) if (!strcmp(t.key, key)) return &t; for (auto& t : g_advanced) if (!strcmp(t.key, key)) return &t; return nullptr; }

static void DetectTweak(Tweak* t)
{
    const sys::TweakImpl* im = sys::FindTweak(t->key);
    if (!im) { t->state = -2; return; }
    if (t->adjustable)
    {
        auto v = std::make_shared<DWORD>(2);
        sys::Post([v] { *v = sys::GetWin32Priority(); }, [t, v]
        {
            t->adjust = 0;
            for (int i = 0; i < 4; i++) if (g_win32Vals[i] == *v) t->adjust = i;
            t->state = *v != 2 ? 1 : 0;
        });
        return;
    }
    auto r = std::make_shared<int>(-2);
    sys::Post([im, r] { *r = im->detect(); }, [t, r] { t->state = *r; });
}

static void SetTweak(Tweak* t, bool on, bool quiet = false)
{
    const sys::TweakImpl* im = sys::FindTweak(t->key);
    if (!im || t->busy || t->state < 0 || t->state == 2) return;
    t->busy = true; t->target = on;
    auto ok = std::make_shared<bool>(false);
    auto st = std::make_shared<int>(-2);
    sys::Post([im, on, ok, st] { *ok = on ? im->apply() : im->revert(); *st = im->detect(); },
              [t, on, ok, st, im, quiet]
    {
        t->busy = false; t->state = *st;
        bool reached = (*st == 1 || *st == 2) == on;
        if (*ok && reached)
        {
            if (im->reboot) g_rebootNeeded = true;
            if (!quiet) Notify(std::string(t->name) + (on ? " applied" : " reverted") + (im->reboot ? " - restart to finish" : ""), on ? Col::red : Col::dim, on ? I_CHECK : I_REFRESH);
        }
        else NotifyFail(t->name);
    });
}

static void SetAll(std::vector<Tweak>& v, bool on)
{
    int n = 0;
    for (auto& t : v) if (t.risk < 2 && !t.adjustable && !t.busy && t.state >= 0 && t.state != 2 && (t.state == 1) != on) { SetTweak(&t, on, true); n++; }
    if (!n) { Notify(on ? "Everything here is already applied" : "Nothing to revert", Col::dim, I_INFO); return; }
    Notify(Fmt(on ? "Applying %d tweaks..." : "Reverting %d tweaks...", n), on ? Col::red : Col::dim, I_BOLT);
    sys::Post(nullptr, [n, on] { Notify(Fmt(on ? "%d tweaks processed" : "%d tweaks reverted", n), on ? Col::teal : Col::dim, I_CHECK); });
}

// ---------------- services
struct SvcRow { const char* name; const char* desc; const char* icon; int lvl; std::vector<std::wstring> svcs; int state = -1; bool busy = false, target = false; };
struct SvcGroup { const char* name; const char* icon; ImVec4 col; std::vector<SvcRow> rows; };
static std::vector<SvcGroup> g_svc = {
    { "User Features", I_USER, Col::red, {
        { "Disable Platform & Devices", "Hyper-V, mixed reality and perception services.", I_DEVICE, 2, { L"HvHost", L"vmickvpexchange", L"vmicguestinterface", L"vmicshutdown", L"vmicheartbeat", L"vmicvmsession", L"vmicrdv", L"vmictimesync", L"vmicvss", L"MixedRealityOpenXRSvc", L"spectrum" } },
        { "Disable Communication & Data", "Phone, messaging and contact sync services.", I_SHARE, 1, { L"PhoneSvc", L"MessagingService", L"OneSyncSvc", L"PimIndexMaintenanceSvc" } },
        { "Disable Biometrics", "Windows Hello face and fingerprint service.", I_USER, 3, { L"WbioSrvc" } } } },
    { "Connectivity", I_SHARE, Col::amber, {
        { "Disable Local & Discovery", "Function discovery, SSDP and UPnP device host.", I_GLOBE, 1, { L"FDResPub", L"fdPHost", L"SSDPSRV", L"upnphost" } },
        { "Disable Remote & Sharing", "Remote desktop, registry, routing and sharing.", I_LINK, 2, { L"RemoteRegistry", L"RemoteAccess", L"TermService", L"SessionEnv", L"UmRdpService", L"SharedAccess" } },
        { "Disable Bluetooth Support", "Bluetooth, audio gateway and AVCTP.", I_SYNC, 3, { L"bthserv", L"BTAGService", L"BthAvctpSvc" } } } },
    { "Hardware & Peripherals", I_DEVICE, Col::teal, {
        { "Disable Printing", "Print spooler, notifications and fax.", I_COPY, 1, { L"Spooler", L"PrintNotify", L"Fax" } },
        { "Disable Pen Service", "Pen and ink input support service.", I_DEVICE, 2, { L"PenService" } },
        { "Disable Sensors & Location", "Sensors and geolocation services.", I_DIAG, 2, { L"SensorService", L"SensrSvc", L"SensorDataService", L"lfsvc" } } } },
    { "Windows Extras", I_APPS, Col::purple, {
        { "Disable Diagnostics Tracking", "Telemetry, WAP push and error reporting.", I_CHART, 1, { L"DiagTrack", L"dmwappushservice", L"WerSvc" } },
        { "Disable Search Indexing", "Search indexing for Windows.", I_SEARCH, 2, { L"WSearch" } },
        { "Disable Xbox Services", "Xbox Live, game saves and networking.", I_GAME, 3, { L"XblAuthManager", L"XblGameSave", L"XboxNetApiSvc", L"XboxGipSvc" } } } },
};
static int  g_svcLevel = 0;
static char g_svcFilter[64] = "";
struct DefState { int state = -1; bool busy = false, target = false; } g_def;

static void DetectSvc(SvcRow* r)
{
    auto st = std::make_shared<int>(-2);
    auto names = r->svcs;
    sys::Post([st, names] { *st = sys::SvcRowDetect(names); }, [r, st] { r->state = *st; });
}
static bool SvcOn(const SvcRow& r) { return r.busy ? r.target : r.state == 1; }
static void SetSvc(SvcRow* r, bool on, bool quiet = false)
{
    if (r->busy || r->state < 0) return;
    r->busy = true; r->target = on;
    auto names = r->svcs;
    auto ok = std::make_shared<bool>(false); auto st = std::make_shared<int>(-2);
    sys::Post([names, on, ok, st] { *ok = sys::SvcRowApply(names, on); *st = sys::SvcRowDetect(names); },
              [r, on, ok, st, quiet]
    {
        r->busy = false; r->state = *st;
        if (*ok && (*st == 1) == on) { if (!quiet) Notify(std::string(r->name).substr(on ? 0 : 0) + (on ? " - done" : " - restored"), on ? Col::red : Col::dim, I_SERVICES); }
        else NotifyFail(r->name);
    });
}
static int CountSvcOn() { int n = 0; for (auto& g : g_svc) for (auto& r : g.rows) n += r.state == 1; return n; }

// ---------------- debloat
struct AppEntry
{
    std::string name, pub; float mb = 0; bool sel = false, removing = false, rec = false, busy = false, gone = false;
    bool store = false; std::string full;
    std::wstring uninstall, keyPath; HKEY root = nullptr; REGSAM wow = 0;
    // icon: desktop apps use DisplayIcon ("path,index"), Store apps their manifest logo PNG
    std::wstring iconPath; int iconIndex = 0; std::wstring logoFile;
    ID3D11ShaderResourceView* icon = nullptr; bool iconQueued = false; float iconT0 = 0;
};
using AppPtr = std::shared_ptr<AppEntry>;
static std::vector<AppPtr> g_desktopApps, g_storeApps;
static bool g_storeLoading = false;
static int g_debloatTab = 1;
static char g_debloatSearch[64] = "";

static void EnumUninstall(HKEY root, REGSAM wow, std::vector<AppPtr>& out)
{
    const wchar_t* base = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall";
    HKEY h;
    if (RegOpenKeyExW(root, base, 0, KEY_READ | wow, &h) != ERROR_SUCCESS) return;
    wchar_t name[256];
    for (DWORD i = 0;; i++)
    {
        DWORD nl = 256;
        if (RegEnumKeyExW(h, i, name, &nl, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        HKEY sk;
        if (RegOpenKeyExW(h, name, 0, KEY_READ | wow, &sk) != ERROR_SUCCESS) continue;
        wchar_t dn[512], us[1024], pb[512]; DWORD sz = sizeof(dn), su = sizeof(us), sp = sizeof(pb);
        bool ok = RegGetValueW(sk, nullptr, L"DisplayName", RRF_RT_REG_SZ, nullptr, dn, &sz) == ERROR_SUCCESS;
        bool hasUn = RegGetValueW(sk, nullptr, L"UninstallString", RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr, us, &su) == ERROR_SUCCESS;
        DWORD sysc = 0, s4 = sizeof(sysc);
        RegGetValueW(sk, nullptr, L"SystemComponent", RRF_RT_REG_DWORD, nullptr, &sysc, &s4);
        DWORD pkLen = 0;
        bool child = RegGetValueW(sk, nullptr, L"ParentKeyName", RRF_RT_REG_SZ, nullptr, nullptr, &pkLen) == ERROR_SUCCESS;
        if (ok && hasUn && !sysc && !child)
        {
            auto e = std::make_shared<AppEntry>();
            e->name = Trim(W2U(dn));
            if (RegGetValueW(sk, nullptr, L"Publisher", RRF_RT_REG_SZ, nullptr, pb, &sp) == ERROR_SUCCESS) e->pub = Trim(W2U(pb));
            DWORD es = 0; s4 = sizeof(es);
            RegGetValueW(sk, nullptr, L"EstimatedSize", RRF_RT_REG_DWORD, nullptr, &es, &s4);
            e->mb = es / 1024.f;
            e->uninstall = us; e->root = root; e->wow = wow;
            wchar_t di[1024]; DWORD sdi = sizeof(di);
            if (RegGetValueW(sk, nullptr, L"DisplayIcon", RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr, di, &sdi) == ERROR_SUCCESS)
            {
                std::wstring s = di;
                size_t comma = s.find_last_of(L',');
                if (comma != std::wstring::npos && comma + 1 < s.size() && (iswdigit(s[comma + 1]) || s[comma + 1] == L'-'))
                {
                    e->iconIndex = _wtoi(s.c_str() + comma + 1);
                    s = s.substr(0, comma);
                }
                s.erase(std::remove(s.begin(), s.end(), L'"'), s.end());
                while (!s.empty() && s.back() == L' ') s.pop_back();
                e->iconPath = s;
            }
            e->keyPath = std::wstring(base) + L"\\" + name;
            bool dup = false;
            for (auto& x : out) if (x->name == e->name) { dup = true; break; }
            if (!dup && !e->name.empty()) out.push_back(e);
        }
        RegCloseKey(sk);
    }
    RegCloseKey(h);
}
// Background icon loader: decodes on its own STA thread; textures are created on the UI thread.
struct IconResult { AppPtr app; std::vector<unsigned char> rgba; int w = 0, h = 0; };
static std::mutex g_iconM;
static std::condition_variable g_iconCv;
static std::deque<AppPtr> g_iconQueue;
static std::vector<IconResult> g_iconDone;
static bool g_iconThread = false;

static void IconThread()
{
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    for (;;)
    {
        AppPtr e;
        {
            std::unique_lock<std::mutex> l(g_iconM);
            g_iconCv.wait(l, [] { return !g_iconQueue.empty(); });
            e = g_iconQueue.front(); g_iconQueue.pop_front();
        }
        IconResult r; r.app = e;
        bool ok = false;
        if (!e->logoFile.empty()) ok = DecodeFile(e->logoFile, r.rgba, r.w, r.h);
        if (!ok && !e->iconPath.empty())
        {
            HICON hi = nullptr;
            if (SUCCEEDED(SHDefExtractIconW(e->iconPath.c_str(), e->iconIndex, 0, &hi, nullptr, MAKELONG(64, 16))) && hi)
            {
                ok = IconToRgba(hi, r.rgba, r.w, r.h);
                DestroyIcon(hi);
            }
        }
        if (ok)
        {
            Downscale(r.rgba, r.w, r.h, 48);
            std::lock_guard<std::mutex> l(g_iconM);
            g_iconDone.push_back(std::move(r));
        }
    }
}
static void QueueIcons(const std::vector<AppPtr>& list)
{
    if (!g_iconThread) { g_iconThread = true; std::thread(IconThread).detach(); }
    std::lock_guard<std::mutex> l(g_iconM);
    for (auto& e : list)
        if (!e->iconQueued && (!e->logoFile.empty() || !e->iconPath.empty())) { e->iconQueued = true; g_iconQueue.push_back(e); }
    g_iconCv.notify_one();
}
static void PumpIcons()
{
    std::vector<IconResult> done;
    { std::lock_guard<std::mutex> l(g_iconM); done.swap(g_iconDone); }
    for (auto& r : done) { r.app->icon = MakeSrv(r.rgba, r.w, r.h); r.app->iconT0 = Now(); }
}

static void LoadDesktopApps()
{
    g_desktopApps.clear();
    EnumUninstall(HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY, g_desktopApps);
    EnumUninstall(HKEY_LOCAL_MACHINE, KEY_WOW64_32KEY, g_desktopApps);
    EnumUninstall(HKEY_CURRENT_USER, 0, g_desktopApps);
    std::sort(g_desktopApps.begin(), g_desktopApps.end(), [](const AppPtr& a, const AppPtr& b) { return _stricmp(a->name.c_str(), b->name.c_str()) < 0; });
    QueueIcons(g_desktopApps);
}
struct Friendly { const char* pkg; const char* name; bool rec; };
static const Friendly g_friendly[] = {
    { "Microsoft.BingNews", "Microsoft News", true }, { "Microsoft.BingWeather", "Weather", true }, { "Microsoft.GetHelp", "Get Help", true },
    { "Microsoft.Getstarted", "Tips", true }, { "Microsoft.MicrosoftSolitaireCollection", "Solitaire Collection", true },
    { "Microsoft.WindowsFeedbackHub", "Feedback Hub", true }, { "Microsoft.ZuneVideo", "Movies & TV", true }, { "Microsoft.ZuneMusic", "Media Player", false },
    { "Clipchamp.Clipchamp", "Clipchamp", true }, { "Microsoft.549981C3F5F10", "Cortana", true }, { "Microsoft.MixedReality.Portal", "Mixed Reality Portal", true },
    { "Microsoft.People", "People", true }, { "Microsoft.PowerAutomateDesktop", "Power Automate", true }, { "Microsoft.Todos", "Microsoft To Do", false },
    { "Microsoft.WindowsMaps", "Maps", true }, { "Microsoft.MicrosoftStickyNotes", "Sticky Notes", false }, { "Microsoft.YourPhone", "Phone Link", false },
    { "Microsoft.XboxGamingOverlay", "Xbox Game Bar", false }, { "Microsoft.BingSearch", "Bing Search", true }, { "Microsoft.MicrosoftOfficeHub", "Microsoft 365 (Office) Hub", true },
    { "Microsoft.Windows.DevHome", "Dev Home", true }, { "MicrosoftTeams", "Microsoft Teams (personal)", true }, { "MSTeams", "Microsoft Teams", false },
    { "Microsoft.OutlookForWindows", "Outlook (new)", false }, { "Microsoft.WindowsAlarms", "Clock", false }, { "Microsoft.WindowsSoundRecorder", "Sound Recorder", false },
    { "Microsoft.WindowsCamera", "Camera", false }, { "Microsoft.Windows.Photos", "Photos", false }, { "Microsoft.Copilot", "Copilot", true },
    { "Microsoft.XboxApp", "Xbox Console Companion", true }, { "Microsoft.Xbox.TCUI", "Xbox TCUI", false }, { "Microsoft.GamingApp", "Xbox", false },
    { "Microsoft.WindowsCalculator", "Calculator", false }, { "Microsoft.Paint", "Paint", false }, { "Microsoft.WindowsNotepad", "Notepad", false },
    { "Microsoft.ScreenSketch", "Snipping Tool", false }, { "Microsoft.WindowsTerminal", "Terminal", false }, { "Microsoft.MicrosoftEdge.Stable", "Microsoft Edge", false },
};
static const char* g_keepPkgs[] = { "Microsoft.WindowsStore", "Microsoft.DesktopAppInstaller", "Microsoft.StorePurchaseApp", "Microsoft.SecHealthUI",
                                    "Microsoft.Windows.ShellExperienceHost", "Microsoft.Windows.StartMenuExperienceHost", "Microsoft.AAD.BrokerPlugin", "Microsoft.Winget.Source" };
static void LoadStoreApps()
{
    if (g_storeLoading) return;
    g_storeLoading = true;
    auto list = std::make_shared<std::vector<sys::AppxPkg>>();
    sys::Post([list] { sys::ListAppx(*list); }, [list]
    {
        g_storeApps.clear();
        for (auto& p : *list)
        {
            bool keep = false;
            for (auto k : g_keepPkgs) if (p.name == k) keep = true;
            if (keep) continue;
            auto e = std::make_shared<AppEntry>();
            e->store = true; e->full = p.fullName; e->logoFile = p.logoFile;
            e->name = p.name;
            size_t dot = p.name.find('.');
            if (dot != std::string::npos && dot + 1 < p.name.size()) e->name = p.name.substr(dot + 1);
            for (auto& f : g_friendly) if (p.name == f.pkg) { e->name = f.name; e->rec = f.rec; }
            size_t u = p.fullName.find('_');
            e->pub = u != std::string::npos ? "Store package" : "";
            bool dup = false;
            for (auto& x : g_storeApps) if (x->name == e->name) dup = true;
            if (!dup) g_storeApps.push_back(e);
        }
        std::sort(g_storeApps.begin(), g_storeApps.end(), [](const AppPtr& a, const AppPtr& b) { if (a->rec != b->rec) return a->rec; return _stricmp(a->name.c_str(), b->name.c_str()) < 0; });
        g_storeLoading = false;
        QueueIcons(g_storeApps);
    });
}

// ---------------- restore points
struct RestorePt { int seq; std::string name, date, desc; int color = 0; std::vector<std::string> tags; };
static std::vector<RestorePt> g_restore;
static bool g_rpLoading = false, g_rpCreating = false, g_rpLoaded = false;
static char g_rpName[96] = "", g_rpDesc[160] = "";
static int g_rpColor = 0;
static std::vector<std::string> g_rpTags;
static const ImVec4 g_bannerCols[] = { Col::teal, Col::amber, Col::magenta, Col::red, Col::blue };
static std::string g_rpPendingMeta, g_rpPendingName;

static void LoadRestorePoints()
{
    if (g_rpLoading) return;
    g_rpLoading = true;
    auto list = std::make_shared<std::vector<sys::RestoreInfo>>();
    sys::Post([list] { sys::ListRestorePoints(*list); }, [list]
    {
        g_restore.clear();
        for (auto& r : *list)
        {
            RestorePt p; p.seq = r.seq; p.name = r.desc; p.date = r.date;
            std::wstring key = std::to_wstring(r.seq);
            std::string meta = sys::N(sys::Setting(L"rpmeta", key.c_str()));
            if (meta.empty() && !g_rpPendingMeta.empty() && r.desc == g_rpPendingName)
            {
                meta = g_rpPendingMeta; sys::SetSetting(L"rpmeta", key.c_str(), sys::W(meta));
                g_rpPendingMeta.clear();
            }
            // meta: color|tag1,tag2|description
            size_t a = meta.find('|'), b = a == std::string::npos ? std::string::npos : meta.find('|', a + 1);
            if (a != std::string::npos)
            {
                p.color = std::clamp(atoi(meta.substr(0, a).c_str()), 0, 4);
                std::string tags = meta.substr(a + 1, b == std::string::npos ? std::string::npos : b - a - 1);
                size_t s = 0;
                while (s < tags.size()) { size_t e = tags.find(',', s); if (e == std::string::npos) e = tags.size(); if (e > s) p.tags.push_back(tags.substr(s, e - s)); s = e + 1; }
                if (b != std::string::npos) p.desc = meta.substr(b + 1);
            }
            g_restore.push_back(p);
        }
        g_rpLoading = false; g_rpLoaded = true;
    });
}

// ---------------- jobs
static std::atomic<int> g_fixPhase[6];   // 0 idle, 1 queued, 2 running, 3 ok, 4 failed
static std::atomic<int> g_autoPhase[3];
static std::atomic<int> g_autoStep[3];
static bool g_cleanBusy = false;
static std::string g_lastCleanup = "Not recorded";
static int g_tempSrc = 0;
static float g_temps[2][121];
static float g_tempLast = 0;
static bool g_tempInit = false;
static int g_genCat = 0, g_genSort = 0;
static char g_genSearch[64] = "";
static int g_resTab = 0;
static bool g_guideOpen[4] = { true, false, false, false };
static sys::NetLive g_net;
static int g_netPrevPhase = 0;
static bool g_netOptBusy = false;

struct Game { const char* name; ImVec4 c1, c2; std::vector<std::wstring> exes; int state = -1; bool busy = false, target = false; Tex art; };
static std::vector<Game> g_games = {
    { "Valorant", Col::red, Col::magenta, { L"VALORANT-Win64-Shipping.exe" } },
    { "Fortnite", Col::blue, Col::purple, { L"FortniteClient-Win64-Shipping.exe" } },
    { "Counter-Strike 2", Col::amber, Col::red, { L"cs2.exe" } },
    { "Apex Legends", Col::red, Col::amber, { L"r5apex.exe", L"r5apex_dx12.exe" } },
    { "Minecraft", Col::green, Col::teal, { L"javaw.exe", L"Minecraft.Windows.exe" } },
    { "Rocket League", Col::blue, Col::teal, { L"RocketLeague.exe" } },
    { "Overwatch 2", Col::amber, Col::purple, { L"Overwatch.exe" } },
    { "Call of Duty", Col::teal, Col::green, { L"cod.exe" } },
};

struct OptApp { const char* key; const char* name; const char* letter; ImVec4 col; const char* desc; const char* paths[3]; bool found = false; int state = -1; bool busy = false, target = false; AppPtr ico; };
static std::vector<OptApp> g_optApps = {
    { "app_edge", "Microsoft Edge", "E", Col::teal, "Turns off Startup Boost and background mode so Edge stops running after you close it.", { "%ProgramFiles(x86)%\\Microsoft\\Edge\\Application\\msedge.exe", "%ProgramFiles%\\Microsoft\\Edge\\Application\\msedge.exe", nullptr } },
    { "app_chrome", "Google Chrome", "C", Col::amber, "Disables background mode so Chrome and its extensions stop running when the window is closed.", { "%ProgramFiles%\\Google\\Chrome\\Application\\chrome.exe", "%ProgramFiles(x86)%\\Google\\Chrome\\Application\\chrome.exe", "%LOCALAPPDATA%\\Google\\Chrome\\Application\\chrome.exe" } },
    { "app_brave", "Brave Browser", "B", Col::red, "Disables background mode so Brave fully exits when you close it.", { "%ProgramFiles%\\BraveSoftware\\Brave-Browser\\Application\\brave.exe", "%LOCALAPPDATA%\\BraveSoftware\\Brave-Browser\\Application\\brave.exe", nullptr } },
    { "app_operagx", "Opera GX", "O", Col::magenta, "Removes Opera GX and its browser assistant from startup.", { "%LOCALAPPDATA%\\Programs\\Opera GX\\opera.exe", nullptr, nullptr } },
    { "app_opera", "Opera", "O", Col::red, "Removes Opera and its browser assistant from startup.", { "%LOCALAPPDATA%\\Programs\\Opera\\opera.exe", nullptr, nullptr } },
    { "app_firefox", "Firefox", "F", Col::amber, "Disables background update tasks and telemetry through Firefox policies.", { "%ProgramFiles%\\Mozilla Firefox\\firefox.exe", "%ProgramFiles(x86)%\\Mozilla Firefox\\firefox.exe", nullptr } },
    { "app_discord", "Discord", "D", Col::purple, "Stops Discord from launching at sign-in (restored exactly when reverted).", { "%LOCALAPPDATA%\\Discord\\Update.exe", nullptr, nullptr } },
    { "app_spotify", "Spotify", "S", Col::green, "Stops Spotify from launching at sign-in.", { "%APPDATA%\\Spotify\\Spotify.exe", nullptr, nullptr } },
    { "app_steam", "Steam", "S", Col::blue, "Stops Steam from launching at sign-in.", { "%ProgramFiles(x86)%\\Steam\\steam.exe", "%ProgramFiles%\\Steam\\steam.exe", nullptr } },
};

struct BiosCat { const char* name; std::vector<std::pair<const char*, const char*>> opts; };
static std::vector<BiosCat> g_bios = {
    { "Memory", { { "Enable XMP / EXPO profile", "Runs RAM at its rated speed instead of the JEDEC default." }, { "Gear / FCLK sync", "Keep memory and fabric clocks 1:1 where supported." } } },
    { "CPU", { { "Precision Boost Overdrive / Turbo", "Let the CPU boost as high as cooling allows." }, { "Global C-States", "Disable only if you see latency spikes - raises idle power." }, { "CPPC Preferred Cores", "Helps Windows schedule games on the fastest cores." } } },
    { "PCIe", { { "Resizable BAR", "Lets the CPU access all VRAM at once - often +5% FPS." }, { "Above 4G Decoding", "Required for Resizable BAR." }, { "PCIe ASPM Off", "Prevents link power saving from adding latency." } } },
    { "Boot", { { "Fast Boot", "Skips some hardware checks during POST." }, { "CSM Off (UEFI only)", "Required for Secure Boot and Resizable BAR." } } },
    { "Other", { { "Spread Spectrum Off", "Keeps clocks exact instead of slightly modulated." }, { "Unused onboard devices off", "Disable serial ports, extra controllers or RGB you do not use." } } },
};
static int g_biosStage = 0, g_biosCat = 0;
static float g_biosT0 = 0;
static std::unordered_map<std::string, bool> g_biosDone;
static bool BiosDone(const char* k)
{
    auto it = g_biosDone.find(k);
    if (it == g_biosDone.end()) it = g_biosDone.emplace(k, sys::Setting(L"bios", sys::W(k).c_str()) == L"1").first;
    return it->second;
}
static void BiosSet(const char* k, bool v) { g_biosDone[k] = v; sys::SetSetting(L"bios", sys::W(k).c_str(), v ? L"1" : L"0"); }

static int ComputeScore()
{
    int s = 148;
    s += CountOn(g_general) * 22;
    s += CountOn(g_advanced) * 14;
    s += CountSvcOn() * 9;
    for (auto& a : g_optApps) s += (a.state == 1 || a.state == 2) ? 6 : 0;
    for (auto& g : g_games) s += g.state == 1 ? 4 : 0;
    if (!g_restore.empty()) s += 20;
    for (auto& j : g_fixPhase) s += j == 3 ? 10 : 0;
    return std::min(s, 1000);
}
static const char* ScoreLabel(int s) { return s < 300 ? "Needs tuning" : s < 600 ? "Getting there" : s < 850 ? "Well optimized" : "Fully optimized"; }

// ============================================================================
// Pages
// ============================================================================
static void PageTitle(ImDrawList* dl, ImVec2 o, const char* t, const char* sub)
{
    CardScope cs;
    T(dl, F.h1, o + ImVec2(0, P(2) + cs.dy), U(Col::text), t);
    T(dl, F.sm, o + ImVec2(0, P(34) + cs.dy), U(Col::dim), sub);
}
static void EndPage(ImVec2 o, float h)
{
    ImGui::SetCursorScreenPos(ImVec2(o.x, o.y + h));
    ImGui::Dummy(V(1, 24));
}

// ---------------------------------------------------------------- HOME
static void PageHome(ImDrawList* dl, ImVec2 o, float W)
{
    PageTitle(dl, o, Fmt("Welcome back, %s", g_account.empty() ? g_sys.user.c_str() : g_account.c_str()), "Performance, optimization and troubleshooting - all in one place.");
    {
        CardScope cs;
        if (Button("What's New", o + ImVec2(W - P(252), P(4) + cs.dy), V(118, 34), K_GHOST, I_STAR)) OpenModal(M_NEWS);
        if (Button("System Info", o + ImVec2(W - P(126), P(4) + cs.dy), V(126, 34), K_RED, I_INFO)) { g_sysTab = 0; g_sysTabT = Now(); OpenModal(M_SYSINFO); }
    }
    const float g = P(14);
    float y = P(66);
    int score = ComputeScore();
    {
        CardScope cs;
        ImVec2 a = o + ImVec2(0, y + cs.dy), b = a + ImVec2(W, P(134));
        CardBox(dl, a, b, ID("c_score"));
        dl->PushClipRect(a + V(1, 1), b - V(1, 1), true);
        Glow(dl, a + V(72, 67), P(190), P(130), Col::teal, 0.16f);
        dl->PopClipRect();
        float sc = Spring(ID("scoreAnim"), (float)score, 30.f, 9.f, 0.f);
        ImVec2 c = a + V(72, 67);
        Ring(dl, c, P(45), P(7), sc / 1000.f, Col::teal);
        TC(dl, F.h1, c - V(40, 18), c + V(40, 6), U(Col::text), Fmt("%d", std::max(0, (int)(sc + 0.5f))));
        TC(dl, F.tiny, c + V(-40, 6), c + V(40, 22), U(Col::dim), "/ 1000");
        float x = a.x + P(144);
        T(dl, F.sm, ImVec2(x, a.y + P(22)), U(Col::dim), "Optimization score");
        T(dl, F.h1, ImVec2(x, a.y + P(40)), U(Col::text), ScoreLabel(score));
        float tx = x + P(176);
        int areas = (int)(g_general.size() - CountOn(g_general));
        int pending = sys::PendingJobs();
        const char* labels[3] = { "Last cleanup", "Mode", "Areas to review" };
        std::string vals[3] = { g_lastCleanup, pending ? Fmt("Working (%d)", pending) : (g_admin ? "Administrator" : "Limited"), Fmt("%d", areas) };
        ImVec4 acc[3] = { Col::faint, g_admin ? Col::teal : Col::red, Col::amber };
        for (int i = 0; i < 3; i++)
        {
            float xx = tx + i * P(138);
            dl->AddRectFilled(ImVec2(xx, a.y + P(24)), ImVec2(xx + P(2), a.y + P(58)), U(acc[i], 0.9f), P(1));
            T(dl, F.tiny, ImVec2(xx + P(10), a.y + P(24)), U(Col::faint), labels[i]);
            T(dl, F.sm, ImVec2(xx + P(10), a.y + P(40)), U(Col::text), vals[i].c_str());
        }
        if (Button("Review", ImVec2(b.x - P(130), a.y + P(24)), V(112, 34), K_TEAL, I_CHART)) OpenModal(M_SCORE);
        Bar(dl, ImVec2(x, b.y - P(34)), ImVec2(b.x - P(18), b.y - P(26)), sc / 1000.f, Col::teal);
        TR(dl, F.tiny, ImVec2(b.x - P(18), b.y - P(52)), U(Col::faint), Fmt("%d%% optimized", std::max(0, (int)(sc / 10.f))));
    }
    y += P(134) + g;
    {
        float cw = (W - g * 3) / 4, ch = P(122);
        struct Stat { const char* icon; const char* label; const char* big; const char* sub; float frac; int tab; };
        float cpu = Anim(ID("a_cpu"), g_sys.cpuUsage, 4.f), gpu = Anim(ID("a_gpu"), g_sys.gpuUsage, 4.f);
        float ram = Anim(ID("a_ram"), g_sys.ramUsedGB, 4.f);
        float rf = g_sys.ramTotalGB > 0 ? ram / g_sys.ramTotalGB : 0;
        float df = g_sys.diskTotalGB > 0 ? g_sys.diskUsedGB / g_sys.diskTotalGB : 0;
        Stat st[4] = {
            { I_CHIP, "CPU usage", Fmt("%d%%", (int)cpu), Fmt("%d cores", g_sys.cores), cpu / 100.f, 0 },
            { I_MONITOR, "GPU usage", Fmt("%d%%", (int)gpu), "estimate", gpu / 100.f, 3 },
            { I_DIAG, "Memory", Fmt("%.1f GB", ram), Fmt("of %.0f GB", g_sys.ramTotalGB), rf, 2 },
            { I_DISK, "Storage C:", Fmt("%d%%", (int)(df * 100)), Fmt("%.0f / %.0f GB", g_sys.diskUsedGB, g_sys.diskTotalGB), df, 4 },
        };
        for (int i = 0; i < 4; i++)
        {
            CardScope cs;
            ImVec2 a = o + ImVec2(i * (cw + g), y + cs.dy), b = a + ImVec2(cw, ch);
            ImGui::PushID(i);
            float h = CardBox(dl, a, b, ID("c_stat"), Col::red, 0.12f + 0.38f * st[i].frac);
            ImGui::SetCursorScreenPos(a);
            if (ImGui::InvisibleButton("##stat", b - a)) { g_sysTab = st[i].tab; g_sysTabT = Now(); OpenModal(M_SYSINFO); }
            ImGuiID sid = ImGui::GetItemID();
            RippleIfPressed(sid);
            if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::PopID();
            RippleDraw(dl, sid, a, b, Col::white, 0.07f);
            IconBox(dl, a + V(14, 14), P(30), st[i].icon, Mix(Col::dim, Col::text, h));
            T(dl, F.tiny, ImVec2(a.x + P(52) + h * P(3), a.y + P(22)), U(Col::faint, 0.6f + 0.4f * h), "View details " I_CHEVR);
            Ring(dl, ImVec2(b.x - P(36), a.y + P(50)), P(19), P(4), st[i].frac, Col::red);
            T(dl, F.big, ImVec2(a.x + P(14), b.y - P(60)), U(Col::text), st[i].big);
            T(dl, F.sm, ImVec2(a.x + P(14), b.y - P(26)), U(Col::dim), st[i].label);
            TR(dl, F.tiny, ImVec2(b.x - P(14), b.y - P(24)), U(Col::faint), st[i].sub);
        }
        y += ch + g;
    }
    float leftW = floorf(W * 0.63f);
    {
        CardScope cs;
        ImVec2 a = o + ImVec2(0, y + cs.dy), b = a + ImVec2(leftW, P(252));
        CardBox(dl, a, b, ID("c_temp"), Col::red, 0.0f, false);
        IconBox(dl, a + V(14, 14), P(30), I_CHART);
        T(dl, F.semi, a + V(54, 18), U(Col::text), "Temperature Monitor");
        T(dl, F.tiny, a + V(54 + 0.f, 38), U(Col::faint), "Estimated from load");
        static const char* src[] = { "CPU", "GPU" };
        Segmented("tsrc", src, 2, &g_tempSrc, ImVec2(b.x - P(132), a.y + P(15)), V(116, 28));
        float t = Now();
        if (!g_tempInit) { for (int i = 0; i < 121; i++) { g_temps[0][i] = g_sys.cpuTemp; g_temps[1][i] = g_sys.gpuTemp; } g_tempInit = true; g_tempLast = t; }
        while (t - g_tempLast >= 0.5f)
        {
            memmove(g_temps[0], g_temps[0] + 1, sizeof(float) * 120); memmove(g_temps[1], g_temps[1] + 1, sizeof(float) * 120);
            g_temps[0][120] = g_sys.cpuTemp + 0.6f * sinf(t * 3.3f); g_temps[1][120] = g_sys.gpuTemp + 0.5f * sinf(t * 2.1f);
            g_tempLast += 0.5f;
        }
        float frac = (t - g_tempLast) / 0.5f;
        float mix = Anim(ID("tmix"), (float)g_tempSrc, 7.f);
        ImVec2 pa = a + V(46, 62), pb = b - V(16, 30);
        float ph = pb.y - pa.y, pw = pb.x - pa.x;
        for (int i = 0; i <= 5; i++)
        {
            float yy = pb.y - ph * i / 5.f;
            dl->AddLine(ImVec2(pa.x, yy), ImVec2(pb.x, yy), U(Col::white, 0.04f), P(1));
            TR(dl, F.tiny, ImVec2(pa.x - P(8), yy - P(7)), U(Col::faint), Fmt("%d", i * 20));
        }
        const char* xl[] = { "60s", "45s", "30s", "15s", "Now" };
        for (int i = 0; i < 5; i++)
        {
            float xx = pa.x + pw * i / 4.f;
            ImVec2 s = TS(F.tiny, xl[i]);
            T(dl, F.tiny, ImVec2(xx - s.x * (i == 4 ? 1.f : i == 0 ? 0.f : 0.5f), pb.y + P(8)), U(Col::faint), xl[i]);
        }
        const int N = 121;
        float step = pw / (N - 2);
        ImVec2 pts[N];
        for (int i = 0; i < N; i++)
            pts[i] = ImVec2(pb.x - ((N - 1 - i) + frac - 1.f) * step, pb.y - Clamp01(Lerp(g_temps[0][i], g_temps[1][i], mix) / 100.f) * ph);
        dl->PushClipRect(pa, pb + V(0, 1), true);
        for (int i = 0; i < N - 1; i++)
            GradQuad(dl, pts[i], pts[i + 1], ImVec2(pts[i + 1].x, pb.y), ImVec2(pts[i].x, pb.y), U(Col::red, 0.30f), U(Col::red, 0.30f), U(Col::red, 0.f), U(Col::red, 0.f));
        dl->AddPolyline(pts, N, U(Col::red), 0, P(2.f));
        ImVec2 last = pts[N - 2] + (pts[N - 1] - pts[N - 2]) * (1.f - frac);
        Glow(dl, last, P(12), P(12), Col::red, 0.7f);
        dl->AddCircleFilled(last, P(3), U(Col::red));
        ImVec2 m = ImGui::GetIO().MousePos;
        if (ImGui::IsWindowHovered() && m.x > pa.x && m.x < pb.x && m.y > pa.y && m.y < pb.y)
        {
            int idx = std::clamp((int)roundf(N - 1 - (pb.x - m.x) / step), 0, N - 1);
            float cx = Spring(ID("chart_cx"), pts[idx].x, 600.f, 40.f), cy = Spring(ID("chart_cy"), pts[idx].y, 600.f, 40.f);
            dl->AddLine(ImVec2(cx, pa.y), ImVec2(cx, pb.y), U(Col::white, 0.15f), P(1));
            dl->AddCircleFilled(ImVec2(cx, cy), P(4), U(Col::red));
            dl->AddCircle(ImVec2(cx, cy), P(7), U(Col::red, 0.35f), 0, P(1.5f));
            const char* s = Fmt("%.0f\xC2\xB0" "C", Lerp(g_temps[0][idx], g_temps[1][idx], mix));
            ImVec2 ts = TS(F.sm, s);
            ImVec2 ta(cx + P(10), cy - P(30));
            if (ta.x + ts.x + P(16) > pb.x) ta.x = cx - ts.x - P(26);
            dl->AddRectFilled(ta, ta + ts + V(16, 8), U(Col::card2), P(6));
            dl->AddRect(ta, ta + ts + V(16, 8), U(Col::borderH), P(6));
            T(dl, F.sm, ta + V(8, 4), U(Col::text), s);
        }
        dl->PopClipRect();
        float cur = Lerp(g_sys.cpuTemp, g_sys.gpuTemp, mix);
        ImVec2 ba(b.x - P(84), a.y + P(58));
        dl->AddRectFilled(ba, ba + V(68, 44), U(Col::card2, 0.95f), P(8));
        dl->AddRect(ba, ba + V(68, 44), U(Col::border), P(8));
        T(dl, F.tiny, ba + V(10, 5), U(Col::faint), g_tempSrc ? "GPU" : "CPU");
        T(dl, F.semi, ba + V(10, 19), U(cur > 70 ? Col::amber : Col::text), Fmt("%d\xC2\xB0" "C", (int)cur));
    }
    {
        float rx = leftW + g, rw = W - rx;
        Tweak* gm = FindLocalTweak("gamemode");
        {
            CardScope cs;
            bool on = gm && TweakOn(*gm);
            ImVec2 a = o + ImVec2(rx, y + cs.dy), b = a + ImVec2(rw, P(119));
            CardBox(dl, a, b, ID("c_gm"), Col::teal, on ? 0.25f : 0.f);
            SwitchRes sw = SwitchArea("gm", a, b, on, gm && gm->state >= 0, gm && gm->busy);
            if (sw.clicked) SetTweak(gm, !on);
            GlowBorder(dl, a, b, P(12), Col::teal, sw.on, sw.hv, sw.press);
            IconBox(dl, a + V(14, 14), P(30), I_GAME, on ? Col::teal : Col::dim);
            T(dl, F.semi, a + V(54, 18), U(Col::text), "Game Mode");
            if (gm && gm->state == -1) Skel(dl, ImVec2(b.x - P(84), a.y + P(19)), ImVec2(b.x - P(16), a.y + P(37)));
            else Pill(dl, ImVec2(b.x - P(84), a.y + P(19)), on ? "ACTIVE" : "INACTIVE", on ? Col::teal : Col::faint, true);
            TW(dl, F.tiny, a + V(16, 54), U(Col::dim), "Windows Game Mode: prioritizes the focused game and pauses driver installs.", rw - P(32));
            if (Button("Learn more", ImVec2(a.x + P(10), b.y - P(38)), V(98, 28), K_FLAT, I_INFO))
                InfoModal("Game Mode", "This switch controls the real Windows Game Mode setting (Settings > Gaming > Game Mode). While a game is focused, Windows gives it priority, holds back Windows Update driver installs and suppresses restart notifications.", I_GAME);
            if (gm) SwitchChip(dl, ImVec2(b.x - P(16), b.y - P(24)), sw.on, gm->busy, Col::teal, gm->state >= 0);
        }
        {
            CardScope cs;
            float yy = y + P(119) + g;
            ImVec2 a = o + ImVec2(rx, yy + cs.dy), b = a + ImVec2(rw, P(119));
            CardBox(dl, a, b, ID("c_disk"));
            IconBox(dl, a + V(14, 14), P(30), I_DISK);
            T(dl, F.semi, a + V(54, 18), U(Col::text), "Storage");
            if (g_cleanBusy)
            {
                Spinner(dl, ImVec2(b.x - P(98), a.y + P(29)), P(7), Col::red);
                T(dl, F.sm, ImVec2(b.x - P(84), a.y + P(20)), U(Col::dim), "Cleaning...");
            }
            else if (Button("Clean up", ImVec2(b.x - P(100), a.y + P(15)), V(86, 28), K_RED, I_TRASH))
            {
                g_cleanBusy = true;
                auto freed = std::make_shared<unsigned long long>(0);
                sys::Post([freed] { *freed = sys::CleanTemp(); }, [freed]
                {
                    g_cleanBusy = false;
                    SYSTEMTIME st; GetLocalTime(&st);
                    g_lastCleanup = Fmt("%02d/%02d %02d:%02d", st.wMonth, st.wDay, st.wHour, st.wMinute);
                    sys::SetSetting(L"app", L"lastCleanup", sys::W(g_lastCleanup));
                    g_lastSys = -10.f;
                    Notify(Fmt("Freed %.1f MB of temporary files", *freed / 1048576.0), Col::teal, I_TRASH);
                });
            }
            T(dl, F.sm, a + V(16, 58), U(Col::dim), Fmt("%.0f GB of %.0f GB used", g_sys.diskUsedGB, g_sys.diskTotalGB));
            ImVec2 ba = ImVec2(a.x + P(16), b.y - P(32)), bb = ImVec2(b.x - P(16), b.y - P(20));
            if (g_cleanBusy) BarBusy(dl, ba, bb, Col::red);
            else
            {
                float used = g_sys.diskTotalGB > 0 ? g_sys.diskUsedGB / g_sys.diskTotalGB : 0.5f;
                float anim = Spring(ID("diskbar"), used, 60.f, 12.f, 0.f);
                dl->AddRectFilled(ba, bb, U(Col::white, 0.06f), P(4));
                float segs[3] = { 0.22f, 0.48f, 0.30f };
                ImVec4 sc[3] = { Col::teal, Col::amber, Col::dim };
                float x = ba.x, total = (bb.x - ba.x) * Clamp01(anim);
                for (int i = 0; i < 3; i++) { float w = total * segs[i]; dl->AddRectFilled(ImVec2(x, ba.y), ImVec2(x + w, bb.y), U(sc[i], 0.85f), P(3)); x += w; }
            }
        }
    }
    y += P(252);
    EndPage(o, y);
}

// ---------------------------------------------------------------- RESTORE
static void PageRestore(ImDrawList* dl, ImVec2 o, float W)
{
    PageTitle(dl, o, "Restore Points", "Real Windows System Restore snapshots - create one before you change anything.");
    const float g = P(14);
    float y = P(66);
    float lw = floorf(W * 0.6f), rw = W - lw - g;
    {
        CardScope cs;
        ImVec2 a = o + ImVec2(0, y + cs.dy), b = a + ImVec2(lw, P(236));
        CardBox(dl, a, b, ID("c_rpc"), g_bannerCols[g_rpColor], 0.12f, false);
        IconBox(dl, a + V(14, 14), P(30), I_HISTORY, g_bannerCols[g_rpColor]);
        T(dl, F.semi, a + V(54, 18), U(Col::text), "Create restore point");
        if (g_rpCreating)
        {
            Spinner(dl, ImVec2(b.x - P(120), a.y + P(30)), P(7), Col::red);
            T(dl, F.sm, ImVec2(b.x - P(104), a.y + P(21)), U(Col::dim), "Creating...");
        }
        else
        {
            if (Button("Clear", ImVec2(b.x - P(192), a.y + P(15)), V(70, 30), K_FLAT)) { g_rpName[0] = 0; g_rpDesc[0] = 0; g_rpTags.clear(); }
            if (Button("Create", ImVec2(b.x - P(114), a.y + P(15)), V(98, 30), K_RED, I_ADD))
            {
                g_rpCreating = true;
                std::string name = g_rpName[0] ? g_rpName : "AVX Tweaker snapshot";
                std::string tags;
                for (size_t i = 0; i < g_rpTags.size(); i++) tags += (i ? "," : "") + g_rpTags[i];
                g_rpPendingName = name;
                g_rpPendingMeta = std::to_string(g_rpColor) + "|" + tags + "|" + g_rpDesc;
                auto ok = std::make_shared<bool>(false); auto err = std::make_shared<std::string>();
                sys::Post([name, ok, err] { *ok = sys::CreateRestorePoint(name, err.get()); }, [ok, err]
                {
                    g_rpCreating = false;
                    if (*ok) { Notify("Restore point created", Col::teal, I_HISTORY); g_rpName[0] = 0; g_rpDesc[0] = 0; g_rpTags.clear(); LoadRestorePoints(); }
                    else { g_rpPendingMeta.clear(); Notify("Restore point failed: " + *err, Col::red, I_WARN); }
                });
            }
        }
        if (g_rpCreating) BarBusy(dl, ImVec2(a.x + P(16), a.y + P(52)), ImVec2(b.x - P(16), a.y + P(55)), g_bannerCols[g_rpColor]);
        T(dl, F.sm, a + V(16, 64), U(Col::dim), "Banner color");
        for (int i = 0; i < 5; i++)
        {
            ImVec2 c = a + V(112 + i * 24.f, 72);
            ImGui::SetCursorScreenPos(c - V(9, 9));
            ImGui::PushID(i);
            if (ImGui::InvisibleButton("##col", V(18, 18))) g_rpColor = i;
            bool hov = ImGui::IsItemHovered();
            if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            float s = Spring(ImGui::GetItemID(), g_rpColor == i ? 1.f : 0.f, 300.f, 15.f);
            float hv = Anim(ImGui::GetItemID() + 1, hov ? 1.f : 0.f, 14.f);
            ImGui::PopID();
            if (s > 0.01f) { dl->AddCircle(c, P(6) + P(3.5f) * s, U(g_bannerCols[i], Clamp01(s)), 24, P(1.5f)); Glow(dl, c, P(16), P(16), g_bannerCols[i], 0.4f * Clamp01(s)); }
            dl->AddCircleFilled(c, P(5.5f) + hv * P(1), U(g_bannerCols[i]));
        }
        Input("##rpname", "Name (shown in Windows System Restore)", g_rpName, sizeof(g_rpName), a + V(16, 92), lw - P(32));
        Input("##rpdesc", "Notes (optional, kept by AVX Tweaker)", g_rpDesc, sizeof(g_rpDesc), a + V(16, 132), lw - P(32));
        static const char* tagPool[] = { "Before tweaks", "Drivers", "Gaming", "Stable", "Backup", "BIOS" };
        float tx = a.x + P(16), ty = a.y + P(186);
        for (size_t i = 0; i < g_rpTags.size(); i++)
        {
            ImGui::PushID((int)i);
            float w = Pill(dl, ImVec2(tx, ty + P(4)), g_rpTags[i].c_str(), g_bannerCols[g_rpColor], false, F.sm);
            ImGui::SetCursorScreenPos(ImVec2(tx, ty + P(4)));
            bool rm = ImGui::InvisibleButton("##tag", ImVec2(w, P(22)));
            if (ImGui::IsItemHovered()) { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); ImGui::SetTooltip("Click to remove"); }
            ImGui::PopID();
            if (rm) { g_rpTags.erase(g_rpTags.begin() + i); break; }
            tx += w + P(6);
        }
        if (g_rpTags.size() < 4 && Button("Add tag", ImVec2(tx, ty), V(90, 30), K_FLAT, I_TAG))
            g_rpTags.push_back(tagPool[(g_rpTags.size() + g_restore.size()) % 6]);
    }
    {
        CardScope cs;
        ImVec2 a = o + ImVec2(lw + g, y + cs.dy), b = a + ImVec2(rw, P(236));
        CardBox(dl, a, b, ID("c_rpw"), Col::red, 0.0f, false);
        ImVec2 la = a + V(12, 12), lb = ImVec2(b.x - P(12), a.y + P(50));
        ImGui::SetCursorScreenPos(la);
        bool lc = ImGui::InvisibleButton("##learn", lb - la);
        bool lh = ImGui::IsItemHovered();
        ImGuiID lid = ImGui::GetItemID();
        RippleIfPressed(lid);
        if (lh) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        float h = Anim(lid, lh ? 1.f : 0.f, 12.f);
        dl->AddRectFilled(la, lb, U(Col::redD, 0.55f + 0.3f * h), P(8));
        dl->PushClipRect(la, lb, true);
        Glow(dl, ImVec2(la.x + P(40) + h * P(30), (la.y + lb.y) * 0.5f), P(160), P(50), Col::red, 0.35f + 0.2f * h);
        dl->PopClipRect();
        Shine(dl, lid, lh, la, lb, 0.08f);
        RippleDraw(dl, lid, la, lb, Col::white, 0.12f);
        dl->AddRect(la, lb, U(Col::red, 0.4f + 0.3f * h), P(8));
        T(dl, F.sm, la + V(14, 10), U(Col::text), I_INFO "   Open Windows System Restore");
        TR(dl, F.tiny, ImVec2(lb.x - P(12) + h * P(3), la.y + P(13)), U(Col::text, 0.5f + 0.5f * h), "OPEN " I_CHEVR);
        if (lc) ShellExecuteW(nullptr, L"open", L"rstrui.exe", nullptr, nullptr, SW_SHOWNORMAL);
        T(dl, F.semi, a + V(16, 64), U(Col::text), "Why create a restore point?");
        const char* why[] = { "Undo any change that affects system performance", "Protects your configuration against an unexpected power outage", "Lets you revert every change this app makes, at any time" };
        for (int i = 0; i < 3; i++)
        {
            float t = EaseOut((Now() - g_pageSwitch - 0.35f - i * 0.22f) / 0.35f);
            CheckVis(dl, a + V(16, 100 + i * 42.f), P(18), t, Col::teal);
            TW(dl, F.sm, a + V(44, 99 + i * 42.f), U(Col::dim), why[i], rw - P(60));
        }
    }
    y += P(236) + P(26);
    {
        CardScope cs;
        T(dl, F.semi, o + ImVec2(0, y + cs.dy), U(Col::text), I_LIBRARY "  Catalog");
        Pill(dl, o + ImVec2(P(88), y + P(1) + cs.dy), Fmt("%d", (int)g_restore.size()), Col::dim);
        if (Button(g_rpLoading ? "##rl" : "Reload", o + ImVec2(W - P(100), y - P(6) + cs.dy), V(100, 30), K_FLAT, g_rpLoading ? nullptr : I_REFRESH, !g_rpLoading)) LoadRestorePoints();
        if (g_rpLoading) Spinner(dl, o + ImVec2(W - P(50), y + P(9) + cs.dy), P(6), Col::red);
    }
    y += P(34);
    if (!g_rpLoaded)
    {
        for (int i = 0; i < 3; i++)
        {
            ImVec2 a = o + ImVec2(0, y), b = a + ImVec2(W, P(66));
            CardBox(dl, a, b, ID2("skrp", i), Col::red, 0, false);
            Skel(dl, a + V(28, 14), a + V(260, 30)); Skel(dl, a + V(28, 40), a + V(420, 50));
            y += P(76);
        }
    }
    else if (g_restore.empty())
    {
        CardScope cs;
        ImVec2 a = o + ImVec2(0, y + cs.dy), b = a + ImVec2(W, P(90));
        for (float x = a.x; x < b.x; x += P(10)) { dl->AddLine(ImVec2(x, a.y), ImVec2(std::min(x + P(5), b.x), a.y), U(Col::borderH)); dl->AddLine(ImVec2(x, b.y), ImVec2(std::min(x + P(5), b.x), b.y), U(Col::borderH)); }
        TC(dl, F.sm, a, b, U(Col::faint), g_admin ? "No restore points yet - create one above before applying tweaks." : "Restore points can only be listed and created when running as administrator.");
        y += P(90);
    }
    for (size_t i = 0; i < g_restore.size(); i++)
    {
        RestorePt& r = g_restore[i];
        ImGui::PushID(r.seq);
        float life = Spring(ImGui::GetID("##life"), 1.f, 160.f, 20.f, 0.f);
        float st = EaseOut((Now() - g_pageSwitch) * 2.f - i * 0.12f);
        float al = Clamp01(std::min(life, st));
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::max(0.001f, g_pageAlpha * al));
        ImVec2 a = o + ImVec2((1 - al) * P(30), y), b = a + ImVec2(W, P(66));
        CardBox(dl, a, b, ImGui::GetID("##card"));
        ImVec4 cc = g_bannerCols[r.color];
        dl->AddRectFilled(a + V(10, 14), ImVec2(a.x + P(14), b.y - P(14)), U(cc), P(2));
        Glow(dl, ImVec2(a.x + P(12), (a.y + b.y) * 0.5f), P(20), P(30), cc, 0.4f);
        T(dl, F.semi, a + V(28, 12), U(Col::text), r.name.c_str());
        std::string sub = (r.desc.empty() ? std::string("Windows restore point #") + std::to_string(r.seq) : r.desc) + "   \xE2\x80\xA2   " + r.date;
        T(dl, F.tiny, a + V(28, 38), U(Col::dim), sub.c_str());
        float tx = a.x + P(28) + TS(F.semi, r.name.c_str()).x + P(12);
        for (auto& tg : r.tags) tx += Pill(dl, ImVec2(tx, a.y + P(14)), tg.c_str(), cc) + P(5);
        std::string nm = r.name;
        if (Button("Restore", ImVec2(b.x - P(124), a.y + P(18)), V(108, 30), K_GHOST, I_HISTORY))
            ConfirmModal("Roll back to this point?", "Windows System Restore will open. Choose \"" + nm + "\" there to restore system files, drivers and registry settings. Your documents are not affected.", "Open System Restore",
                         [] { ShellExecuteW(nullptr, L"open", L"rstrui.exe", nullptr, nullptr, SW_SHOWNORMAL); }, I_HISTORY);
        ImGui::PopStyleVar();
        ImGui::PopID();
        y += P(76);
    }
    EndPage(o, y);
}

// ---------------------------------------------------------------- RESOURCES
static void PageResources(ImDrawList* dl, ImVec2 o, float W)
{
    const float g = P(14);
    float y = 0;
    {
        CardScope cs;
        static const char* tabs[] = { "Automation", "Shortcuts", "Guides" };
        static const char* icons[] = { I_BOLT, I_LINK, I_LIBRARY };
        LineTabs("restabs", tabs, icons, 3, &g_resTab, o + ImVec2(0, y + cs.dy), P(34), W);
    }
    y += P(48);
    if (g_resTab == 0)
    {
        struct Auto { const char* title; const char* sub; const char* desc; const char* bullets[3]; const char* badge; };
        static const Auto au[3] = {
            { "Component Store Cleanup", "DISM + temp files", "Analyzes and cleans the WinSxS component store, removing superseded updates, then clears temporary files.", { "DISM StartComponentCleanup", "Temp + crash dump cleanup", "Safe - nothing user-facing removed" }, nullptr },
            { "Runtime & DirectX Installer", "Install all required runtimes for games & apps", "Uses winget to install or update Visual C++, DirectX and .NET Desktop Runtime. Fixes missing DLL errors.", { "Visual C++ 2015-2022 x64", "DirectX End-User Runtime", ".NET Desktop Runtime 8" }, "NEW" },
            { "System Corruption Check", "Scan and repair Windows system files", "Runs SFC, then DISM ScanHealth and RestoreHealth to detect and repair corrupted Windows components. Can take 10+ minutes.", { "System File Checker", "DISM health scan", "DISM image repair" }, nullptr },
        };
        static const char* steps[3][4] = {
            { "Analyzing component store...", "Cleaning superseded components...", "Removing temporary files...", "Finishing..." },
            { "Installing Visual C++ runtimes...", "Installing DirectX runtime...", "Installing .NET Desktop Runtime...", "Finishing..." },
            { "Running System File Checker...", "Scanning image health...", "Repairing image...", "Finishing..." },
        };
        for (int i = 0; i < 3; i++)
        {
            CardScope cs;
            int ph = g_autoPhase[i];
            bool running = ph == 1 || ph == 2;
            float hgt = P(208);
            ImVec2 a = o + ImVec2(0, y + cs.dy), b = a + ImVec2(W, hgt);
            ImGui::PushID(i);
            CardBox(dl, a, b, ImGui::GetID("##c"), ph == 3 ? Col::teal : Col::red, running ? 0.18f : (ph == 3 ? 0.14f : 0.f));
            IconBox(dl, a + V(16, 16), P(36), I_BOLT, running ? Col::red : (ph == 3 ? Col::teal : Col::dim));
            T(dl, F.semi, a + V(64, 16), U(Col::text), au[i].title);
            if (au[i].badge) Pill(dl, a + ImVec2(P(72) + TS(F.semi, au[i].title).x, P(17)), au[i].badge, Col::teal);
            T(dl, F.tiny, a + V(64, 38), U(Col::faint), au[i].sub);
            TW(dl, F.sm, a + V(18, 68), U(Col::dim), au[i].desc, W - P(36));
            for (int k = 0; k < 3; k++)
            {
                bool doneStep = running && g_autoStep[i] > k;
                T(dl, F.tiny, a + V(20, 112 + k * 18.f), U(doneStep || ph == 3 ? Col::teal : Col::faint), I_CHECK);
                T(dl, F.tiny, a + V(38, 112 + k * 18.f), U(Col::dim), au[i].bullets[k]);
            }
            if (running)
            {
                int si = std::min(3, (int)g_autoStep[i]);
                Spinner(dl, ImVec2(a.x + P(26), b.y - P(38)), P(6), Col::blue);
                T(dl, F.sm, ImVec2(a.x + P(40), b.y - P(46)), U(Col::text), ph == 1 ? "Waiting for other tasks..." : steps[i][si]);
                BarBusy(dl, ImVec2(a.x + P(18), b.y - P(24)), ImVec2(b.x - P(18), b.y - P(18)), Col::blue);
            }
            else if (ph >= 3)
            {
                T(dl, F.sm, ImVec2(a.x + P(18), b.y - P(40)), U(ph == 3 ? Col::teal : Col::red), ph == 3 ? I_CHECK "  Completed" : I_WARN "  Finished with errors");
                if (Button("Run again", ImVec2(b.x - P(120), b.y - P(48)), V(102, 30), K_GHOST, I_REFRESH)) g_autoPhase[i] = 0;
            }
            else if (Button("Begin automation", ImVec2(b.x - P(170), b.y - P(48)), V(152, 32), K_RED, I_PLAY))
            {
                g_autoPhase[i] = 1; g_autoStep[i] = 0;
                auto msg = std::make_shared<std::string>(); auto ok = std::make_shared<bool>(false);
                sys::Post([i, msg, ok] { g_autoPhase[i] = 2; *ok = sys::RunAutomation(i, &g_autoStep[i], msg.get()); },
                          [i, msg, ok] { g_autoPhase[i] = *ok ? 3 : 4; Notify(*msg, *ok ? Col::teal : Col::red, *ok ? I_CHECK : I_WARN); });
            }
            ImGui::PopID();
            y += hgt + g;
        }
    }
    else if (g_resTab == 1)
    {
        struct Sc { const char* name; const char* desc; const char* icon; const char* cmd; };
        static const Sc sc[] = {
            { "Device Manager", "Drivers and hardware", I_DEVICE, "devmgmt.msc" }, { "Power Options", "Power plans", I_POWER, "powercfg.cpl" },
            { "Services", "Windows services", I_SERVICES, "services.msc" }, { "Task Manager", "Processes and startup", I_CHART, "taskmgr.exe" },
            { "System Properties", "Performance and paging", I_GEAR, "sysdm.cpl" }, { "Network Connections", "Adapters", I_GLOBE, "ncpa.cpl" },
            { "Sound", "Playback devices", I_PLAY, "mmsys.cpl" }, { "Disk Cleanup", "Free up space", I_TRASH, "cleanmgr.exe" },
            { "Display", "Resolution and refresh", I_MONITOR, "ms-settings:display" }, { "Graphics Settings", "Per-app GPU preference", I_MONITOR, "ms-settings:display-advancedgraphics" },
            { "Game Mode", "Windows gaming settings", I_GAME, "ms-settings:gaming-gamemode" }, { "Startup Apps", "Launch at sign-in", I_BOLT, "ms-settings:startupapps" },
        };
        int cols = 3;
        float cw = (W - g * (cols - 1)) / cols, ch = P(74);
        for (int i = 0; i < 12; i++)
        {
            CardScope cs;
            ImVec2 a = o + ImVec2((i % cols) * (cw + g), y + (i / cols) * (ch + g) + cs.dy), b = a + ImVec2(cw, ch);
            ImGui::PushID(i);
            float h = CardBox(dl, a, b, ImGui::GetID("##c"), Col::red, 0.f);
            ImGui::SetCursorScreenPos(a);
            if (ImGui::InvisibleButton("##sc", b - a)) { ShellExecuteA(nullptr, "open", sc[i].cmd, nullptr, nullptr, SW_SHOWNORMAL); Notify(Fmt("Opened %s", sc[i].name), Col::teal, I_LINK); }
            ImGuiID sid = ImGui::GetItemID();
            RippleIfPressed(sid);
            if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::PopID();
            RippleDraw(dl, sid, a, b, Col::red, 0.12f);
            IconBox(dl, a + V(16, 20), P(34), sc[i].icon, Mix(Col::dim, Col::red, h));
            T(dl, F.semi, a + V(62, 17), U(Col::text), sc[i].name);
            T(dl, F.tiny, a + V(62, 41), U(Col::faint), sc[i].desc);
            T(dl, F.sm, ImVec2(b.x - P(26) + h * P(4), a.y + P(28)), U(Col::dim, 0.4f + 0.6f * h), I_CHEVR);
        }
        y += 4 * (ch + g);
    }
    else
    {
        struct Gd { const char* title; const char* body; };
        static const Gd gd[4] = {
            { "Where should I start?", "Create a restore point first, then open General and apply the performance and system tweaks. Restart once, then review the Home score to see what is left. Advanced tweaks are optional and carry more risk." },
            { "What is bufferbloat?", "Bufferbloat is latency that appears only when your connection is busy. Run the test on the Networking page while nothing else is downloading - a grade below B usually means your router queues too much traffic." },
            { "Are service tweaks safe?", "Minimum only disables services almost nobody uses. Medium and Extreme also turn off features like Bluetooth, printing or Xbox services - pick them only if you know you do not need those features. Every service is restored to its original startup type when you switch it back." },
            { "How do I undo everything?", "Every toggle stores the original value in %LOCALAPPDATA%\\AVXTweaker\\backup.ini and restores it exactly when switched back. Revert All resets a page, and a restore point rolls back the whole system in one step." },
        };
        for (int i = 0; i < 4; i++)
        {
            CardScope cs;
            ImGui::PushID(i);
            float open = Spring(ImGui::GetID("##open"), g_guideOpen[i] ? 1.f : 0.f, 200.f, 22.f);
            float bodyH = F.sm->CalcTextSizeA(F.sm->FontSize, FLT_MAX, W - P(40), gd[i].body).y + P(18);
            float hgt = P(54) + bodyH * std::max(0.f, open);
            ImVec2 a = o + ImVec2(0, y + cs.dy), b = a + ImVec2(W, hgt);
            CardBox(dl, a, b, ImGui::GetID("##c"), Col::red, 0.08f * Clamp01(open));
            ImGui::SetCursorScreenPos(a);
            if (ImGui::InvisibleButton("##hdr", ImVec2(W, P(54)))) g_guideOpen[i] = !g_guideOpen[i];
            if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            T(dl, F.semi, a + V(18, 16), U(Col::text), gd[i].title);
            ImVec2 c(b.x - P(26), a.y + P(27));
            float ang = open * IM_PI;
            ImVec2 p1(-P(5), -P(2.5f)), p2(0, P(2.5f)), p3(P(5), -P(2.5f));
            auto rot = [&](ImVec2 v) { return ImVec2(c.x + v.x * cosf(ang) - v.y * sinf(ang), c.y + v.x * sinf(ang) + v.y * cosf(ang)); };
            dl->AddLine(rot(p1), rot(p2), U(Col::dim), P(1.6f)); dl->AddLine(rot(p2), rot(p3), U(Col::dim), P(1.6f));
            if (open > 0.01f)
            {
                dl->PushClipRect(a, b, true);
                ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * Clamp01(open));
                TW(dl, F.sm, a + V(20, 50) + ImVec2(0, (1 - Clamp01(open)) * -P(8)), U(Col::dim), gd[i].body, W - P(40));
                ImGui::PopStyleVar();
                dl->PopClipRect();
            }
            ImGui::PopID();
            y += hgt + P(10);
        }
    }
    EndPage(o, y);
}

// ---------------------------------------------------------------- FIXES
static void RunFixJob(int i)
{
    if (g_fixPhase[i] == 1 || g_fixPhase[i] == 2) return;
    g_fixPhase[i] = 1;
    auto msg = std::make_shared<std::string>(); auto ok = std::make_shared<bool>(false);
    sys::Post([i, msg, ok] { g_fixPhase[i] = 2; *ok = sys::RunFix(i, msg.get()); },
              [i, msg, ok]
    {
        g_fixPhase[i] = *ok ? 3 : 4;
        if (*ok && i == 0) g_rebootNeeded = true;
        Notify(*msg, *ok ? Col::teal : Col::red, *ok ? I_CHECK : I_WARN);
    });
}
static void PageFixes(ImDrawList* dl, ImVec2 o, float W)
{
    PageTitle(dl, o, "Fixes", "One-click repairs for the most common Windows problems.");
    struct Fx { const char* name; const char* desc; const char* icon; };
    static const Fx fx[6] = {
        { "Reset Network Stack", "Resets Winsock and TCP/IP and flushes the DNS cache to fix connection drops. Restart required.", I_GLOBE },
        { "Repair Windows Update", "Stops update services, rebuilds SoftwareDistribution and catroot2, then restarts them.", I_SYNC },
        { "Rebuild Icon Cache", "Fixes blank or wrong icons on the desktop and in Explorer.", I_APPS },
        { "Fix Microsoft Store", "Runs wsreset to clear the Store cache (the Store opens when done).", I_CART },
        { "Rebuild Search Index", "Tells Windows Search to rebuild its index from scratch.", I_SEARCH },
        { "Clear Shader Cache", "Removes DirectX, NVIDIA, AMD and Intel shader caches so games rebuild them fresh.", I_MONITOR },
    };
    bool any = false;
    for (auto& j : g_fixPhase) any |= (j == 1 || j == 2);
    {
        CardScope cs;
        if (Button("Run all fixes", o + ImVec2(W - P(140), P(4) + cs.dy), V(140, 34), K_RED, I_PLAY, !any))
            for (int i = 0; i < 6; i++) if (i != 3) RunFixJob(i);
    }
    const float g = P(14);
    float y = P(66);
    float cw = (W - g) / 2, ch = P(132);
    for (int i = 0; i < 6; i++)
    {
        CardScope cs;
        int ph = g_fixPhase[i];
        bool running = ph == 2, queued = ph == 1;
        ImVec2 a = o + ImVec2((i % 2) * (cw + g), y + (i / 2) * (ch + g) + cs.dy), b = a + ImVec2(cw, ch);
        ImGui::PushID(i);
        CardBox(dl, a, b, ImGui::GetID("##c"), ph == 3 ? Col::teal : Col::red, running ? 0.2f : (ph == 3 ? 0.15f : 0.f));
        IconBox(dl, a + V(16, 16), P(34), fx[i].icon, ph == 3 ? Col::teal : (running ? Col::red : Col::dim));
        T(dl, F.semi, a + V(62, 22), U(Col::text), fx[i].name);
        TW(dl, F.sm, a + V(18, 62), U(Col::dim), fx[i].desc, cw - P(36));
        if (running || queued)
        {
            Spinner(dl, ImVec2(b.x - P(30), a.y + P(32)), P(8), queued ? Col::faint : Col::red);
            if (queued) T(dl, F.tiny, ImVec2(b.x - P(92), a.y + P(26)), U(Col::faint), "Queued");
            if (running) BarBusy(dl, ImVec2(a.x + P(18), b.y - P(18)), ImVec2(b.x - P(18), b.y - P(13)), Col::red);
        }
        else if (ph >= 3)
        {
            float t = Spring(ImGui::GetID("##ok"), 1.f, 260.f, 16.f, 0.f);
            Pill(dl, ImVec2(b.x - P(100) + (1 - t) * P(14), a.y + P(22)), ph == 3 ? "Completed" : "Failed", ph == 3 ? Col::teal : Col::red, true);
            if (Button("Run again", ImVec2(b.x - P(108), b.y - P(44)), V(92, 30), K_FLAT, I_REFRESH)) { SpringSet(ImGui::GetID("##ok"), 0.f); RunFixJob(i); }
        }
        else if (Button("Run fix", ImVec2(b.x - P(102), b.y - P(44)), V(86, 30), K_RED, I_PLAY)) RunFixJob(i);
        ImGui::PopID();
    }
    y += 3 * (ch + g);
    EndPage(o, y);
}

// ---------------------------------------------------------------- TWEAK GRID
static void ToggleTweak(Tweak& tw, bool adv)
{
    bool on = TweakOn(tw);
    if (adv && !on && tw.risk == 2)
    {
        Tweak* tp = &tw;
        ConfirmModal(std::string("Enable ") + tw.name + "?", "This is a high-risk tweak. It reduces system security. Make sure you have a restore point before continuing - it can be reverted here at any time.", "Enable anyway",
                     [tp] { SetTweak(tp, true); });
        return;
    }
    SetTweak(&tw, !on);
}

static float TweakGrid(ImDrawList* dl, ImVec2 o, float y0, float W, std::vector<Tweak>& v, const std::vector<int>& vis, bool adv)
{
    const float g = P(14);
    int cols = W > P(760) ? 3 : 2;
    float cw = (W - g * (cols - 1)) / cols, ch = P(164);
    std::vector<char> shown(v.size(), 0);
    for (int k : vis) shown[k] = 1;
    for (size_t i = 0; i < v.size(); i++) if (!shown[i]) AnimSet(ID2("##appear", (int)i), 0.f);
    for (size_t k = 0; k < vis.size(); k++)
    {
        int idx = vis[k];
        Tweak& tw = v[idx];
        float tx = (k % cols) * (cw + g), ty = y0 + (k / cols) * (ch + g);
        ImGui::PushID(idx);
        float px = Spring(ImGui::GetID("##px"), tx, 170.f, 20.f), py = Spring(ImGui::GetID("##py"), ty, 170.f, 20.f);
        ImGui::PopID();
        float ap = Anim(ID2("##appear", idx), 1.f, 9.f, 0.f);
        float tt = (Now() - g_pageSwitch) - std::min((int)k, 9) * 0.015f;
        float stag = EaseOut(tt / 0.24f);
        float lift = (1.f - EaseOut(tt / 0.28f)) * P(6);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::max(0.001f, g_pageAlpha * stag * ap));
        ImGui::PushID(idx);
        ImVec2 a = o + ImVec2(px, py + lift + (1 - ap) * P(10)), b = a + ImVec2(cw, ch);
        bool on = TweakOn(tw);
        float onT = Anim(ImGui::GetID("##on"), on ? 1.f : 0.f, 10.f);
        ImVec4 acc = tw.featured ? Col::green : Col::red;
        float h = CardBox(dl, a, b, ImGui::GetID("##c"), acc, tw.featured ? 0.30f + 0.25f * onT : 0.22f * onT);
        bool swOk = !tw.featured && !tw.adjustable && tw.state >= 0 && tw.state != 2;
        SwitchRes sw = SwitchArea("sw", a, b, on, swOk, tw.busy);
        if (sw.clicked) ToggleTweak(tw, adv);
        GlowBorder(dl, a, b, P(12), acc, tw.featured || tw.adjustable ? 0.f : sw.on, swOk ? sw.hv : 0.f, sw.press);
        if (tw.featured)
        {
            dl->PushClipRect(a + V(1, 1), b - V(1, 1), true);
            for (float yy = b.y - P(70); yy < b.y; yy += P(4))
                for (float xx = a.x + P(8); xx < b.x; xx += P(4))
                    if (((int)(xx / P(4)) + (int)(yy / P(4))) % 3 == 0) dl->AddRectFilled(ImVec2(xx, yy), ImVec2(xx + P(1), yy + P(1)), U(Col::green, 0.12f * (1 - (b.y - yy) / P(70))));
            dl->PopClipRect();
        }
        IconBox(dl, a + V(16, 16), P(34), tw.icon, Mix(Mix(Col::dim, Col::text, h), acc, onT));
        dl->PushClipRect(a, ImVec2(b.x - (tw.isNew ? P(56) : P(12)), b.y), true);
        T(dl, F.semi, a + V(62, 23), U(Col::text), tw.name);
        dl->PopClipRect();
        if (tw.isNew) Pill(dl, ImVec2(b.x - P(48), a.y + P(10)), "NEW", Col::teal);
        dl->AddLine(ImVec2(a.x + P(1), a.y + P(64)), ImVec2(b.x - P(1), a.y + P(64)), U(Col::border));
        if (tw.state == -1)
        {
            Skel(dl, a + V(16, 78), ImVec2(b.x - P(16), a.y + P(88)));
            Skel(dl, a + V(16, 96), ImVec2(b.x - P(70), a.y + P(106)));
            Skel(dl, ImVec2(a.x + P(16), b.y - P(32)), ImVec2(a.x + P(90), b.y - P(22)));
            Skel(dl, ImVec2(b.x - P(58), b.y - P(37)), ImVec2(b.x - P(16), b.y - P(15)));
            ImGui::PopID(); ImGui::PopStyleVar();
            continue;
        }
        TW(dl, F.tiny, a + V(16, 76), U(Col::dim), tw.desc, cw - P(32));
        float statusX = 0;
        if (adv)
        {
            static const char* rl[] = { "Low risk", "Medium risk", "High risk" };
            ImVec4 rc = tw.risk == 0 ? Col::teal : tw.risk == 1 ? Col::amber : Col::red;
            statusX = Pill(dl, ImVec2(a.x + P(16), b.y - P(35)), rl[tw.risk], rc) + P(8);
        }
        const sys::TweakImpl* im = sys::FindTweak(tw.key);
        const char* status = tw.busy ? (tw.target ? "Applying..." : "Reverting...")
                           : tw.state == -2 ? "Not available on this PC"
                           : tw.state == 2 ? I_CHECK "  Already optimal"
                           : tw.state == 1 ? (im && im->reboot && g_rebootNeeded ? I_CHECK "  Applied - restart pending" : I_CHECK "  Applied")
                           : "Not applied";
        ImVec4 scol = tw.busy ? Col::text : tw.state == -2 ? Col::faint : Mix(Col::faint, acc, onT);
        if (tw.adjustable)
        {
            T(dl, F.tiny, ImVec2(a.x + P(16), b.y - P(30)), U(Col::faint), tw.busy ? "Updating..." : Fmt("Current: %s", g_win32Opts[tw.adjust]));
            if (Button("Adjust", ImVec2(b.x - P(84), b.y - P(40)), V(68, 28), K_RED, nullptr, !tw.busy))
            {
                int ni = (tw.adjust + 1) % 4;
                Tweak* tp = &tw; tp->busy = true; tp->target = ni != 0;
                auto ok = std::make_shared<bool>(false);
                sys::Post([ni, ok] { *ok = sys::SetWin32Priority(g_win32Vals[ni]); }, [tp, ni, ok]
                {
                    tp->busy = false;
                    if (*ok) { tp->adjust = ni; tp->state = ni != 0; Notify(Fmt("Win32PrioritySeparation set to %s", g_win32Opts[ni]), Col::red, I_SPEED); }
                    else NotifyFail("Win32 priority change");
                });
            }
        }
        else if (tw.featured)
        {
            T(dl, F.tiny, ImVec2(a.x + P(16), b.y - P(32)), U(scol), status);
            if (tw.busy) Spinner(dl, ImVec2(b.x - P(40), b.y - P(26)), P(7), Col::green);
            else if (on) { if (Button("Applied", ImVec2(b.x - P(98), b.y - P(42)), V(82, 30), K_GREEN, I_CHECK, tw.state != 2)) SetTweak(&tw, false); }
            else if (Button("Apply", ImVec2(b.x - P(84), b.y - P(42)), V(68, 30), K_GREEN, nullptr, tw.state >= 0)) SetTweak(&tw, true);
        }
        else
        {
            T(dl, F.tiny, ImVec2(a.x + P(16) + statusX, b.y - P(32)), U(scol), status);
            SwitchChip(dl, ImVec2(b.x - P(16), b.y - P(25)), sw.on, tw.busy, acc, tw.state >= 0 && tw.state != 2);
        }
        ImGui::PopID();
        ImGui::PopStyleVar();
    }
    int rows = ((int)vis.size() + cols - 1) / cols;
    float h = Spring(ID(adv ? "##gridHadv" : "##gridH"), rows * (ch + g), 170.f, 26.f);
    if (vis.empty())
    {
        TC(dl, F.sm, o + ImVec2(0, y0), o + ImVec2(W, y0 + P(80)), U(Col::faint), "No tweaks match your search.");
        h = std::max(h, P(80));
    }
    return y0 + h;
}

static void TweakToolbar(ImDrawList* dl, ImVec2 o, float W, std::vector<Tweak>& v, const char* const* cats, const char* const* icons, int ncat, int* cat, char* search, size_t searchN, int* sort, float y)
{
    {
        CardScope cs;
        if (cats) PillTabs("cats", cats, icons, ncat, cat, o + ImVec2(0, y + cs.dy), P(36));
        int on = CountOn(v);
        float shown = Spring(ImGui::GetID("##cnt"), (float)on, 120.f, 16.f);
        int busy = 0; for (auto& t : v) busy += t.busy;
        const char* s = busy ? Fmt("Working on %d...", busy) : Fmt("%d/%d applied", std::max(0, (int)(shown + 0.5f)), (int)v.size());
        TR(dl, F.sm, o + ImVec2(W - P(228), y + P(9) + cs.dy), U(busy ? Col::text : Col::dim), s);
        if (busy) Spinner(dl, o + ImVec2(W - P(228) - TS(F.sm, s).x - P(12), y + P(18) + cs.dy), P(5), Col::red);
        if (Button("Apply All", o + ImVec2(W - P(206), y + cs.dy), V(100, 36), K_RED, I_CHECK)) SetAll(v, true);
        if (Button("Revert All", o + ImVec2(W - P(100), y + cs.dy), V(100, 36), K_GHOST, I_REFRESH)) SetAll(v, false);
    }
    y += P(48);
    {
        CardScope cs;
        Input("##search", I_SEARCH "   Search tweaks", search, searchN, o + ImVec2(0, y + cs.dy), P(240));
        static const char* sorts[] = { "Sort: Default", "Sort: A-Z", "Sort: Applied" };
        if (Button(sorts[*sort], o + ImVec2(P(252), y + cs.dy), V(124, 32), K_GHOST, I_SORT)) *sort = (*sort + 1) % 3;
        if (Button("Re-check", o + ImVec2(W - P(110), y + cs.dy), V(110, 32), K_GHOST, I_REFRESH))
        {
            for (auto& t : v) if (!t.busy) { t.state = -1; DetectTweak(&t); }
            sys::Post(nullptr, [] { Notify("Tweak states re-read from the system", Col::teal, I_REFRESH); });
        }
    }
}

static std::vector<int> FilterTweaks(std::vector<Tweak>& v, int cat, const char* search, int sort)
{
    std::vector<int> vis;
    std::string q = search; std::transform(q.begin(), q.end(), q.begin(), ::tolower);
    for (size_t i = 0; i < v.size(); i++)
    {
        if (cat > 0 && v[i].cat != cat) continue;
        if (!q.empty()) { std::string n = v[i].name; std::transform(n.begin(), n.end(), n.begin(), ::tolower); if (n.find(q) == std::string::npos) continue; }
        vis.push_back((int)i);
    }
    if (sort == 1) std::stable_sort(vis.begin(), vis.end(), [&](int a, int b) { return strcmp(v[a].name, v[b].name) < 0; });
    if (sort == 2) std::stable_sort(vis.begin(), vis.end(), [&](int a, int b) { return TweakOn(v[a]) > TweakOn(v[b]); });
    return vis;
}

static void PageGeneral(ImDrawList* dl, ImVec2 o, float W)
{
    PageTitle(dl, o, "General Tweaks", "Real registry, power and policy changes. Each one stores your original value and can be reverted.");
    TweakToolbar(dl, o, W, g_general, g_genCats, g_genCatIcons, 5, &g_genCat, g_genSearch, sizeof(g_genSearch), &g_genSort, P(64));
    std::vector<int> vis = FilterTweaks(g_general, g_genCat, g_genSearch, g_genSort);
    EndPage(o, TweakGrid(dl, o, P(166), W, g_general, vis, false));
}

static int g_advSort = 0, g_advCat = 0;
static char g_advSearch[64] = "";
static void PageAdvanced(ImDrawList* dl, ImVec2 o, float W)
{
    PageTitle(dl, o, "Advanced Tweaks", "Low-level kernel, boot and security settings. Most need a restart.");
    {
        CardScope cs;
        ImVec2 a = o + ImVec2(0, P(64) + cs.dy), b = a + ImVec2(W, P(48));
        dl->AddRectFilled(a, b, U(Col::amber, 0.07f), P(10));
        dl->AddRect(a, b, U(Col::amber, 0.35f), P(10));
        T(dl, F.sm, a + V(16, 15), U(Col::amber), I_WARN);
        T(dl, F.sm, a + V(42, 15), U(Col::text), "These change boot configuration and security features. Create a restore point first.");
        if (Button("Create one", ImVec2(b.x - P(120), a.y + P(9)), V(108, 30), K_GHOST, I_HISTORY)) GoTo(PG_RESTORE);
    }
    TweakToolbar(dl, o, W, g_advanced, nullptr, nullptr, 0, &g_advCat, g_advSearch, sizeof(g_advSearch), &g_advSort, P(126));
    std::vector<int> vis = FilterTweaks(g_advanced, 0, g_advSearch, g_advSort);
    EndPage(o, TweakGrid(dl, o, P(228), W, g_advanced, vis, true));
}

// ---------------------------------------------------------------- DEBLOAT
static void UninstallSelected()
{
    std::vector<AppPtr>& list = g_debloatTab == 0 ? g_desktopApps : g_storeApps;
    std::vector<AppPtr> todo;
    for (auto& e : list) if (e->sel && !e->removing && !e->busy) todo.push_back(e);
    if (todo.empty()) return;
    auto removed = std::make_shared<int>(0);
    for (auto& e : todo)
    {
        e->busy = true;
        auto ok = std::make_shared<bool>(false);
        sys::Post([e, ok] { *ok = e->store ? sys::RemoveAppx(e->full) : sys::UninstallDesktop(e->uninstall, e->root, e->wow, e->keyPath); },
                  [e, ok, removed] { e->busy = false; if (*ok) { e->removing = true; e->sel = false; (*removed)++; } else NotifyFail("Removing " + e->name); });
    }
    int n = (int)todo.size();
    sys::Post(nullptr, [removed, n] { Notify(Fmt("Removed %d of %d app%s", *removed, n, n == 1 ? "" : "s"), *removed ? Col::red : Col::dim, I_TRASH); });
}

static void PageDebloat(ImDrawList* dl, ImVec2 o, float W)
{
    PageTitle(dl, o, "Debloater", "Really uninstall apps: Store packages are removed for your account, desktop apps run their own uninstaller.");
    std::vector<AppPtr>& list = g_debloatTab == 0 ? g_desktopApps : g_storeApps;
    int nsel = 0, nbusy = 0;
    for (auto& e : list) { nsel += (e->sel && !e->removing && !e->busy); nbusy += e->busy; }
    float y = P(64);
    {
        CardScope cs;
        Input("##dsearch", I_SEARCH "   Search apps", g_debloatSearch, sizeof(g_debloatSearch), o + ImVec2(0, y + cs.dy), P(200));
        bool loading = g_storeLoading;
        if (Button(loading ? "##r" : "Refresh", o + ImVec2(P(210), y + cs.dy), V(100, 32), K_GHOST, loading ? nullptr : I_REFRESH, !loading && !nbusy)) { LoadDesktopApps(); LoadStoreApps(); }
        if (loading) Spinner(dl, o + ImVec2(P(260), y + P(16) + cs.dy), P(7), Col::red);
        static const char* tabs[] = { "Desktop apps", "Store apps" };
        Segmented("dtab", tabs, 2, &g_debloatTab, o + ImVec2(P(322), y + cs.dy), V(230, 32));
        if (Button(nbusy ? Fmt("Removing %d...##un", nbusy) : Fmt("Uninstall (%d)##un", nsel), o + ImVec2(W - P(244), y + cs.dy), V(118, 32), K_GHOST, nbusy ? nullptr : I_TRASH, nsel > 0 && !nbusy))
        {
            int n = nsel;
            bool desk = g_debloatTab == 0;
            ConfirmModal(Fmt("Uninstall %d app%s?", n, n == 1 ? "" : "s"),
                         desk ? "Each program's own uninstaller will open one after another - follow its prompts. Programs can be reinstalled from their publisher."
                              : "The selected Store packages will be removed for your account. You can reinstall them from the Microsoft Store.",
                         "Uninstall", [] { UninstallSelected(); }, I_TRASH);
        }
        if (Button("Auto Debloat", o + ImVec2(W - P(118), y + cs.dy), V(118, 32), K_RED, I_BOLT))
        {
            g_debloatTab = 1; int k = 0;
            for (auto& e : g_storeApps) if (e->rec && !e->removing) { e->sel = true; k++; }
            Notify(k ? Fmt("Selected %d recommended apps - review, then Uninstall", k) : "No recommended bloat found", Col::red, I_BOLT);
        }
    }
    y += P(48);
    std::string q = g_debloatSearch; std::transform(q.begin(), q.end(), q.begin(), ::tolower);
    std::vector<AppPtr> vis;
    for (auto& e : list)
    {
        if (e->gone) continue;
        std::string n = e->name; std::transform(n.begin(), n.end(), n.begin(), ::tolower);
        if (q.empty() || n.find(q) != std::string::npos) vis.push_back(e);
    }
    CardScope cs;
    float rowH = P(42);
    float tabT = Anim(ID2("##dtabT", g_debloatTab), 1.f, 8.f, 0.f);
    for (int t = 0; t < 2; t++) if (t != g_debloatTab) AnimSet(ID2("##dtabT", t), 0.f);
    std::vector<float> lifes;
    float listH = 0;
    for (auto& e : vis)
    {
        ImGuiID lid = ImGui::GetID(e.get());
        float l = Spring(lid, e->removing ? 0.f : 1.f, 180.f, 24.f, 1.f);
        if (e->removing && l < 0.01f) e->gone = true;
        lifes.push_back(Clamp01(l));
        listH += rowH * Clamp01(l);
    }
    bool loadingRows = g_debloatTab == 1 && g_storeLoading && g_storeApps.empty();
    if (loadingRows) listH = rowH * 8;
    float hgt = P(44) + listH + P(8);
    ImVec2 a = o + ImVec2(0, y + cs.dy), b = a + ImVec2(W, hgt);
    CardBox(dl, a, b, ID("c_tbl"), Col::red, 0.f, false);
    bool all = !vis.empty();
    for (auto& e : vis) if (!e->sel) { all = false; break; }
    bool allPrev = all;
    Check("all", &all, a + V(16, 14));
    if (all != allPrev) for (auto& e : vis) if (!e->busy) e->sel = all;
    float cName = a.x + P(84), cPub = a.x + W * 0.48f, cSize = b.x - P(200), cStat = b.x - P(110);
    T(dl, F.tiny, ImVec2(cName, a.y + P(16)), U(Col::faint), "NAME");
    T(dl, F.tiny, ImVec2(cPub, a.y + P(16)), U(Col::faint), "PUBLISHER");
    T(dl, F.tiny, ImVec2(cSize, a.y + P(16)), U(Col::faint), "SIZE");
    T(dl, F.tiny, ImVec2(cStat, a.y + P(16)), U(Col::faint), "STATUS");
    dl->AddLine(ImVec2(a.x, a.y + P(44)), ImVec2(b.x, a.y + P(44)), U(Col::border));
    float ry = a.y + P(48);
    dl->PushClipRect(a, b, true);
    if (loadingRows)
        for (int k = 0; k < 8; k++)
        {
            float yy = ry + k * rowH;
            Skel(dl, ImVec2(a.x + P(16), yy + P(12)), ImVec2(a.x + P(33), yy + P(29)));
            Skel(dl, ImVec2(a.x + P(48), yy + P(8)), ImVec2(a.x + P(74), yy + P(34)));
            Skel(dl, ImVec2(cName, yy + P(14)), ImVec2(cName + P(160) + (k % 3) * P(30), yy + P(26)));
            Skel(dl, ImVec2(cPub, yy + P(14)), ImVec2(cPub + P(120), yy + P(26)));
        }
    int k = 0;
    for (size_t vi = 0; vi < vis.size(); vi++)
    {
        AppEntry& e = *vis[vi];
        float life = EaseOut(lifes[vi]);
        float st = EaseOut((tabT * 1.6f) - k * 0.03f);
        float h = rowH * lifes[vi];
        if (h > 0.5f && ry < b.y)
        {
            ImGui::PushID(vis[vi].get());
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::max(0.001f, ImGui::GetStyle().Alpha * life * Clamp01(st)));
            ImVec2 ra(a.x + P(6) + (1 - Clamp01(st)) * P(16) + (1 - life) * P(40), ry), rb(b.x - P(6), ry + rowH - P(2));
            ImGui::SetCursorScreenPos(ImVec2(a.x + P(44), ry));
            bool click = ImGui::InvisibleButton("##row", ImVec2(W - P(50), rowH - P(2)));
            bool hov = ImGui::IsItemHovered();
            ImGuiID rid = ImGui::GetItemID();
            RippleIfPressed(rid);
            float hv = Anim(rid, hov ? 1.f : 0.f, 14.f);
            float sv = Anim(rid + 9, e.sel ? 1.f : 0.f, 12.f);
            dl->AddRectFilled(ra, rb, U(Mix(ImVec4(1, 1, 1, 0.045f * hv), A(Col::red, 0.10f), sv)), P(8));
            RippleDraw(dl, rid, ra, rb, Col::red, 0.12f);
            if (click && !e.busy) e.sel = !e.sel;
            if (e.busy) Spinner(dl, ImVec2(a.x + P(24), ry + P(20)), P(6), Col::red);
            else Check("ck", &e.sel, ImVec2(a.x + P(16), ry + P(12)));
            ImVec2 av(a.x + P(48), ry + P(8));
            unsigned hsh = 0; for (char c : e.name) hsh = hsh * 31 + (unsigned char)c;
            static const ImVec4 pal[] = { Col::red, Col::teal, Col::amber, Col::purple, Col::blue, Col::magenta, Col::green };
            ImVec4 pc = pal[hsh % 7];
            float it = e.icon ? EaseOut((Now() - e.iconT0) / 0.2f) : 0.f;   // icon fades in over the placeholder
            if (it < 1.f)
            {
                dl->AddRectFilled(av, av + V(26, 26), U(pc, 0.18f * (1 - it)), P(6));
                char letter[2] = { (char)toupper((unsigned char)e.name[0]), 0 };
                TC(dl, F.sm, av, av + V(26, 26), U(pc, 1 - it), letter);
            }
            if (e.icon)
            {
                dl->AddRectFilled(av, av + V(26, 26), U(Col::white, 0.04f * it), P(6));
                dl->AddImage((ImTextureID)(uintptr_t)e.icon, av + V(3, 3), av + V(23, 23), ImVec2(0, 0), ImVec2(1, 1), U(Col::white, it));
            }
            dl->PushClipRect(ImVec2(cName, ry), ImVec2(cPub - P(10), ry + rowH), true);
            T(dl, F.sm, ImVec2(cName + hv * P(2), ry + P(12)), U(Col::text), e.name.c_str());
            dl->PopClipRect();
            dl->PushClipRect(ImVec2(cPub, ry), ImVec2(cSize - P(10), ry + rowH), true);
            T(dl, F.sm, ImVec2(cPub, ry + P(12)), U(Col::dim), e.pub.empty() ? "Unknown" : e.pub.c_str());
            dl->PopClipRect();
            T(dl, F.sm, ImVec2(cSize, ry + P(12)), U(Col::dim), e.mb > 0 ? (e.mb >= 1024 ? Fmt("%.1f GB", e.mb / 1024) : Fmt("%.0f MB", e.mb)) : "-");
            if (e.busy) Pill(dl, ImVec2(cStat, ry + P(11)), "Removing", Col::red, true);
            else if (e.rec) Pill(dl, ImVec2(cStat, ry + P(11)), "Recommended", Col::amber);
            else Pill(dl, ImVec2(cStat, ry + P(11)), "Installed", Col::faint);
            ImGui::PopStyleVar();
            ImGui::PopID();
        }
        ry += h;
        k++;
    }
    dl->PopClipRect();
    if (vis.empty() && !loadingRows) TC(dl, F.sm, a + V(0, 44), ImVec2(b.x, a.y + P(110)), U(Col::faint), "No applications match your search.");
    EndPage(o, y + std::max(hgt, P(120)));
}

// ---------------------------------------------------------------- NETWORK
static const char* NetGrade(float bloat) { return bloat < 5 ? "A+" : bloat < 30 ? "A" : bloat < 60 ? "B" : bloat < 200 ? "C" : "D"; }
static void PageNetwork(ImDrawList* dl, ImVec2 o, float W)
{
    sys::NetLive& n = g_net;
    int phase = n.phase;
    float idle = Anim(ID("n_idle"), n.idle, 8.f), loadD = Anim(ID("n_ld"), n.loadD, 8.f), loadU = Anim(ID("n_lu"), n.loadU, 8.f);
    float down = Anim(ID("n_dn"), n.down, 6.f), up = Anim(ID("n_up"), n.up, 6.f);
    PageTitle(dl, o, "Bufferbloat Test", "Live test: ping 1.1.1.1 while downloading and uploading against speed.cloudflare.com.");
    bool running = phase > 0 && phase < 4;
    {
        CardScope cs;
        if (Button("Learn more", o + ImVec2(W - P(240), P(4) + cs.dy), V(112, 32), K_FLAT, I_INFO))
            InfoModal("Bufferbloat", "Bufferbloat is extra latency that only appears while your connection is busy. The test measures ping at idle, then again while saturating download and upload. The bigger the jump, the worse your grade. It transfers roughly 100-500 MB of test data.", I_GLOBE);
        if (running) { Spinner(dl, o + ImVec2(W - P(104), P(20) + cs.dy), P(7), Col::red); T(dl, F.sm, o + ImVec2(W - P(88), P(11) + cs.dy), U(Col::dim), phase == 1 ? "Idle ping..." : phase == 2 ? "Download..." : "Upload..."); }
        else if (Button(phase == 4 ? "Run again" : "Run test", o + ImVec2(W - P(120), P(4) + cs.dy), V(120, 32), K_RED, I_PLAY)) sys::StartNetTest(&g_net);
    }
    const float g = P(14);
    float y = P(66);
    float cw = (W - g * 2) / 3, ch = P(150);
    float bloat = std::max(loadD, loadU) - idle;
    {
        CardScope cs;
        ImVec2 a = o + ImVec2(0, y + cs.dy), b = a + ImVec2(cw, ch);
        CardBox(dl, a, b, ID("c_grade"), Col::magenta, phase == 4 ? 0.2f : 0.f);
        IconBox(dl, a + V(14, 14), P(30), I_SHIELD);
        T(dl, F.semi, a + V(54, 18), U(Col::text), "Bufferbloat Grade");
        float lf = Clamp01(std::max(loadD, loadU) / 150.f), df = Clamp01(idle / 150.f);
        ImVec2 ba = a + V(16, 62);
        float bw = cw - P(32);
        dl->AddRectFilled(ba, ba + ImVec2(bw, P(18)), U(Col::white, 0.05f), P(4));
        dl->AddRectFilled(ba, ba + ImVec2(std::max(P(4), bw * 0.5f * lf), P(18)), U(Col::magenta, 0.75f), P(4));
        dl->AddRectFilled(ba + ImVec2(bw * 0.52f, 0), ba + ImVec2(bw * 0.52f + std::max(P(4), bw * 0.48f * df), P(18)), U(Col::teal, 0.6f), P(4));
        const char* gr = phase == 4 && !n.failed ? NetGrade(bloat) : "--";
        float gs = Spring(ID("g_s"), phase == 4 ? 1.f : 0.f, 260.f, 14.f);
        ImVec4 gc = phase == 4 && !n.failed ? (bloat < 30 ? Col::teal : bloat < 60 ? Col::amber : Col::red) : Col::faint;
        if (gs > 0.01f) Glow(dl, a + V(36, 108), P(40), P(30), gc, 0.4f * Clamp01(gs));
        float fs = F.big->FontSize * (0.8f + 0.2f * gs);
        dl->AddText(F.big, fs, Fl(a + V(16, 92)), U(gc), gr);
        T(dl, F.tiny, a + V(70, 98), U(Col::magenta), I_STAR " Loaded");
        T(dl, F.tiny, a + V(130, 98), U(Col::teal), I_STAR " Idle");
        TW(dl, F.tiny, a + V(70, 116), U(Col::faint), n.failed ? "Test failed - check your connection." : phase == 4 ? Fmt("+%.0f ms under load", bloat) : "Run a test to measure.", cw - P(86));
    }
    {
        CardScope cs;
        ImVec2 a = o + ImVec2(cw + g, y + cs.dy), b = a + ImVec2(cw, ch);
        CardBox(dl, a, b, ID("c_speed"), Col::red, phase == 2 || phase == 3 ? 0.25f : 0.f);
        IconBox(dl, a + V(14, 14), P(30), I_GLOBE);
        T(dl, F.semi, a + V(54, 18), U(Col::text), "Internet Speed");
        float mx = std::max(100.f, std::max(down, up) * 1.15f);
        float smx = Spring(ID("n_mx"), mx, 60.f, 14.f);
        const char* lab[2] = { I_DOWNLOAD "  Download", I_SHARE "  Upload" };
        float val[2] = { down, up };
        ImVec4 cc[2] = { Col::red, Col::blue };
        for (int i = 0; i < 2; i++)
        {
            float yy = a.y + P(60) + i * P(42);
            T(dl, F.sm, ImVec2(a.x + P(16), yy), U(Col::dim), lab[i]);
            TR(dl, F.sm, ImVec2(b.x - P(16), yy), U(Col::text), Fmt("%.0f Mbps", val[i]));
            Bar(dl, ImVec2(a.x + P(16), yy + P(22)), ImVec2(b.x - P(16), yy + P(27)), val[i] / smx, cc[i], (phase == 2 && i == 0) || (phase == 3 && i == 1));
        }
    }
    {
        CardScope cs;
        ImVec2 a = o + ImVec2((cw + g) * 2, y + cs.dy), b = a + ImVec2(cw, ch);
        CardBox(dl, a, b, ID("c_lat"), Col::amber, phase == 1 ? 0.25f : 0.f);
        IconBox(dl, a + V(14, 14), P(30), I_SPEED);
        T(dl, F.semi, a + V(54, 18), U(Col::text), "Latency");
        const char* lab[3] = { "Unloaded", "Download", "Upload" };
        float val[3] = { idle, std::max(0.f, loadD - idle), std::max(0.f, loadU - idle) };
        ImVec4 cc[3] = { Col::amber, Col::teal, Col::purple };
        float sw = (cw - P(32)) / 3;
        for (int i = 0; i < 3; i++)
        {
            float x = a.x + P(16) + i * sw;
            dl->AddRectFilled(ImVec2(x, a.y + P(64)), ImVec2(x + P(8), a.y + P(72)), U(cc[i]), P(2));
            T(dl, F.tiny, ImVec2(x + P(13), a.y + P(60)), U(Col::dim), lab[i]);
            const char* s = i == 0 ? Fmt("%.0f", val[i]) : Fmt("+%.0f", val[i]);
            T(dl, F.h1, ImVec2(x, a.y + P(92)), U(Col::text), s);
            T(dl, F.tiny, ImVec2(x + TS(F.h1, s).x + P(3), a.y + P(102)), U(Col::faint), "ms");
            Bar(dl, ImVec2(x, b.y - P(18)), ImVec2(x + sw - P(12), b.y - P(14)), Clamp01(val[i] / 80.f), cc[i], false);
        }
    }
    y += ch + g;
    float lw = floorf((W - g) * 0.55f), rw = W - lw - g;
    {
        CardScope cs;
        ImVec2 a = o + ImVec2(0, y + cs.dy), b = a + ImVec2(lw, P(196));
        CardBox(dl, a, b, ID("c_conn"));
        IconBox(dl, a + V(14, 14), P(30), I_CHART);
        T(dl, F.semi, a + V(54, 18), U(Col::text), "Your Connection");
        const char* rows[] = { "Web browsing", "Audio calls", "4K video streaming", "Video conferencing", "Low latency gaming" };
        float needLat[] = { 999, 150, 999, 100, 40 }, needDown[] = { 1, 0.5f, 25, 4, 5 };
        float cI = a.x + lw * 0.52f, cC = a.x + lw * 0.78f;
        TC(dl, F.tiny, ImVec2(cI - P(40), a.y + P(52)), ImVec2(cI + P(40), a.y + P(64)), U(Col::faint), "IDEAL");
        TC(dl, F.tiny, ImVec2(cC - P(40), a.y + P(52)), ImVec2(cC + P(40), a.y + P(64)), U(Col::faint), "CURRENTLY");
        static float doneAt = 0;
        if (phase != 4) doneAt = 0; else if (doneAt == 0) doneAt = Now();
        for (int i = 0; i < 5; i++)
        {
            float yy = a.y + P(72) + i * P(24);
            T(dl, F.sm, ImVec2(a.x + P(16), yy), U(Col::dim), rows[i]);
            CheckVis(dl, ImVec2(cI - P(8), yy + P(1)), P(16), 1.f, Col::teal);
            if (phase == 4 && !n.failed)
            {
                float t = EaseOut((Now() - doneAt - i * 0.15f) / 0.3f);
                bool ok = (idle + bloat) < needLat[i] && down >= needDown[i];
                if (ok) CheckVis(dl, ImVec2(cC - P(8), yy + P(1)), P(16), t, Col::teal);
                else { ImVec2 c(cC, yy + P(9)); float s = P(4) * t; dl->AddLine(c - ImVec2(s, s), c + ImVec2(s, s), U(Col::red), P(1.8f)); dl->AddLine(c + ImVec2(-s, s), c + ImVec2(s, -s), U(Col::red), P(1.8f)); }
            }
            else dl->AddLine(ImVec2(cC - P(8), yy + P(9)), ImVec2(cC + P(8), yy + P(9)), U(Col::faint), P(1.5f));
        }
    }
    {
        CardScope cs;
        ImVec2 a = o + ImVec2(lw + g, y + cs.dy), b = a + ImVec2(rw, P(196));
        CardBox(dl, a, b, ID("c_dist"));
        IconBox(dl, a + V(14, 14), P(30), I_DIAG);
        T(dl, F.semi, a + V(54, 18), U(Col::text), "Latency Distribution");
        const char* lab[3] = { "Unloaded", "Download active", "Upload active" };
        ImVec4 cc[3] = { Col::amber, Col::teal, Col::purple };
        std::vector<float> s[3];
        { std::lock_guard<std::mutex> l(n.m); for (int i = 0; i < 3; i++) s[i] = n.samples[i]; }
        float mxl = 60.f;
        for (auto& v : s) for (float x : v) mxl = std::max(mxl, x * 1.1f);
        float smx = Spring(ID("dist_mx"), mxl, 80.f, 16.f);
        for (int i = 0; i < 3; i++)
        {
            float yy = a.y + P(62) + i * P(42);
            T(dl, F.tiny, ImVec2(a.x + P(16), yy), U(Col::dim), lab[i]);
            if (!s[i].empty()) TR(dl, F.tiny, ImVec2(b.x - P(16), yy), U(Col::faint), Fmt("%d samples", (int)s[i].size()));
            float x0 = a.x + P(16), x1 = b.x - P(16);
            dl->AddLine(ImVec2(x0, yy + P(26)), ImVec2(x1, yy + P(26)), U(Col::white, 0.06f));
            for (size_t k = 0; k < s[i].size(); k++)
            {
                float xx = x0 + Clamp01(s[i][k] / smx) * (x1 - x0);
                float age = Clamp01((float)(s[i].size() - k) / 6.f);
                dl->AddRectFilled(ImVec2(xx, yy + P(14) + (1 - age) * P(4)), ImVec2(xx + P(2), yy + P(26)), U(cc[i], 0.35f + 0.5f * (1 - age * 0.5f)), P(1));
            }
        }
        if (phase == 0) TR(dl, F.tiny, ImVec2(b.x - P(16), a.y + P(24)), U(Col::faint), "No samples yet");
        else TR(dl, F.tiny, ImVec2(b.x - P(16), a.y + P(24)), U(Col::faint), Fmt("0 - %.0f ms", smx));
    }
    y += P(196) + g;
    {
        CardScope cs;
        if (g_netOptBusy)
        {
            Spinner(dl, o + ImVec2(P(16), y + P(17) + cs.dy), P(7), Col::red);
            T(dl, F.sm, o + ImVec2(P(32), y + P(8) + cs.dy), U(Col::dim), "Optimizing TCP settings...");
        }
        else if (Button("Optimize Network", o + ImVec2(0, y + cs.dy), V(150, 36), K_GHOST, I_BOLT))
        {
            g_netOptBusy = true;
            auto ok = std::make_shared<bool>(false);
            sys::Post([ok] { *ok = sys::OptimizeNetwork(); }, [ok] { g_netOptBusy = false; if (*ok) Notify("TCP auto-tuning, RSS and heuristics optimized", Col::teal, I_GLOBE); else NotifyFail("Network optimization"); });
        }
        if (Button("Network Reset", o + ImVec2(P(162), y + cs.dy), V(140, 36), K_GHOST, I_REFRESH))
            ConfirmModal("Reset network stack?", "This resets Winsock and TCP/IP to defaults and flushes the DNS cache. Custom adapter settings (static IPs, VPN shims) may need to be set again. A restart is required.", "Reset",
                         [] { RunFixJob(0); }, I_GLOBE);
        if (Button("Flush DNS cache", o + ImVec2(W - P(150), y + cs.dy), V(150, 36), K_RED, I_SYNC))
        {
            auto ok = std::make_shared<bool>(false);
            sys::Post([ok] { *ok = sys::FlushDns(); }, [ok] { if (*ok) Notify("DNS resolver cache flushed", Col::teal, I_SYNC); else NotifyFail("DNS flush"); });
        }
    }
    y += P(36);
    EndPage(o, y);
}

// ---------------------------------------------------------------- SERVICES
static void SetLevel(int i)
{
    static const char* lv[] = { "Off", "Minimum", "Medium", "Extreme" };
    g_svcLevel = i;
    sys::SetSetting(L"app", L"svcLevel", std::to_wstring(i));
    int n = 0;
    for (auto& G : g_svc) for (auto& R : G.rows)
    {
        if (R.state < 0) continue;
        bool want = i > 0 && R.lvl <= i;
        if ((R.state == 1) != want) { SetSvc(&R, want, true); n++; }
    }
    Notify(Fmt("Service level: %s (%d change%s)", lv[i], n, n == 1 ? "" : "s"), i ? Col::red : Col::dim, I_SERVICES);
}

static void PageServices(ImDrawList* dl, ImVec2 o, float W)
{
    const float g = P(14);
    PageTitle(dl, o, "Services", "Changes real service startup types. Originals are saved and restored when you switch back.");
    {
        CardScope cs;
        Input("##sfilter", I_SEARCH "   Filter services", g_svcFilter, sizeof(g_svcFilter), o + ImVec2(0, P(64) + cs.dy), P(240));
    }
    {
        CardScope cs;
        float dw = P(340);
        bool off = g_def.busy ? g_def.target : g_def.state == 1;
        ImVec2 a = o + ImVec2(W - dw, P(-2) + cs.dy), b = a + ImVec2(dw, P(100));
        CardBox(dl, a, b, ID("c_def"), Col::amber, off ? 0.2f : 0.f);
        SwitchRes sw = SwitchArea("def", a, b, off, g_def.state >= 0, g_def.busy);
        GlowBorder(dl, a, b, P(12), Col::amber, sw.on, sw.hv, sw.press);
        // left: shield badge that turns from protected (blue) to disabled (amber)
        ImVec2 ic = a + V(16, 16), ie = ic + V(44, 44);
        ImVec4 bc = Mix(Col::blue, Col::amber, sw.on);
        Glow(dl, (ic + ie) * 0.5f, P(34), P(34), bc, 0.18f);
        dl->AddRectFilled(ic, ie, U(bc, 0.16f), P(11));
        dl->AddRect(ic, ie, U(bc, 0.55f), P(11), 0, P(1));
        TC(dl, F.iconL, ic, ie + V(0, 1), U(bc), I_SHIELD);
        // right: title, state line, description
        float tx = a.x + P(74);
        T(dl, F.semi, ImVec2(tx, a.y + P(15)), U(Col::text), "Microsoft Defender");
        const char* st = g_def.state == -2 ? "Status unavailable" : g_def.busy ? (g_def.target ? "Disabling..." : "Enabling...")
                       : off ? "Real-time protection OFF" : "Real-time protection ON";
        if (g_def.state == -1) Skel(dl, ImVec2(tx, a.y + P(40)), ImVec2(tx + P(140), a.y + P(50)));
        else
        {
            ImVec4 sc = g_def.state == -2 ? Col::faint : off ? Col::amber : Col::teal;
            dl->AddCircleFilled(ImVec2(tx + P(3), a.y + P(45)), P(3), U(sc));
            T(dl, F.tiny, ImVec2(tx + P(12), a.y + P(38)), U(sc), st);
        }
        TW(dl, F.tiny, ImVec2(tx, a.y + P(60)), U(Col::faint), off ? "Click the card to turn protection back on." : "Click the card to disable. Tamper Protection must be off first.", b.x - tx - P(40));
        if (g_def.busy) Spinner(dl, ImVec2(b.x - P(22), a.y + P(24)), P(7), Col::amber);
        else if (g_def.state >= 0) TC(dl, F.sm, ImVec2(b.x - P(36), a.y + P(12)), ImVec2(b.x - P(10), a.y + P(36)), U(Mix(Col::faint, Col::amber, std::max(sw.on, sw.hv))), I_POWER);
        if (sw.clicked)
        {
            auto run = [](bool wantOff)
            {
                g_def.busy = true; g_def.target = wantOff;
                auto ok = std::make_shared<bool>(false); auto st = std::make_shared<int>(-2);
                sys::Post([wantOff, ok, st] { *ok = sys::DefenderSetOff(wantOff); *st = sys::DefenderDetectOff(); }, [wantOff, ok, st]
                {
                    g_def.busy = false; g_def.state = *st;
                    if (*ok) Notify(wantOff ? "Defender real-time protection disabled" : "Defender real-time protection enabled", wantOff ? Col::amber : Col::teal, I_SHIELD);
                    else Notify("Blocked - turn off Tamper Protection in Windows Security first", Col::red, I_WARN);
                });
            };
            if (!off) ConfirmModal("Disable Microsoft Defender?", "Your PC will have no real-time antivirus protection until you turn it back on. Windows may re-enable it automatically after a while.", "Disable", [run] { run(true); }, I_SHIELD);
            else run(false);
        }
    }
    float y = P(114);
    std::string q = g_svcFilter; std::transform(q.begin(), q.end(), q.begin(), ::tolower);
    float cw = (W - g) / 2;
    float colY[2] = { y, y };
    for (size_t gi = 0; gi < g_svc.size(); gi++)
    {
        SvcGroup& G = g_svc[gi];
        std::vector<int> rows;
        for (size_t r = 0; r < G.rows.size(); r++)
        {
            std::string nm = G.rows[r].name; std::transform(nm.begin(), nm.end(), nm.begin(), ::tolower);
            if (q.empty() || nm.find(q) != std::string::npos) rows.push_back((int)r);
        }
        if (rows.empty()) continue;
        int col = colY[0] <= colY[1] ? 0 : 1;
        CardScope cs;
        float hgt = P(118) + rows.size() * P(64) + P(6);
        ImVec2 a = o + ImVec2(col * (cw + g), colY[col] + cs.dy), b = a + ImVec2(cw, hgt);
        ImGui::PushID((int)gi);
        CardBox(dl, a, b, ImGui::GetID("##c"), G.col, 0.f, false);
        int on = 0, avail = 0, busy = 0;
        for (auto& r : G.rows) { on += SvcOn(r); avail += r.state >= 0; busy += r.busy; }
        float onT = Anim(ImGui::GetID("##onT"), on / (float)G.rows.size(), 8.f);
        ImVec2 ba = a + V(10, 10), bb = ImVec2(b.x - P(10), a.y + P(78));
        dl->AddRectFilled(ba, bb, U(Col::card2), P(10));
        dl->PushClipRect(ba, bb, true);
        Glow(dl, ImVec2(ba.x + (bb.x - ba.x) * 0.35f, (ba.y + bb.y) * 0.5f), (bb.x - ba.x) * 0.6f, P(80), G.col, 0.16f + 0.2f * onT);
        float drift = 0.f;
        for (float x = ba.x - P(12) + drift; x < bb.x + P(40); x += P(12)) dl->AddLine(ImVec2(x, ba.y), ImVec2(x - P(40), bb.y), U(Col::white, 0.015f));
        dl->PopClipRect();
        dl->AddRect(ba, bb, U(G.col, 0.15f + 0.3f * onT), P(10));
        ImVec2 ic = ba + V(12, 18);
        dl->AddRectFilled(ic, ic + V(32, 32), U(G.col, 0.25f), P(8));
        dl->AddRect(ic, ic + V(32, 32), U(G.col, 0.6f), P(8));
        TC(dl, F.body, ic, ic + V(32, 33), U(G.col), G.icon);
        bool all = avail > 0 && on == avail;
        {
            SwitchRes ms = SwitchArea("master", ba, bb, all, avail > 0, busy > 0);
            if (ms.clicked) for (auto& r : G.rows) if (r.state >= 0 && (r.state == 1) == all) SetSvc(&r, !all, true);
            GlowBorder(dl, ba, bb, P(10), G.col, ms.on, ms.hv, ms.press);
            const char* lab = all ? "ALL DISABLED" : "DISABLE ALL";
            ImVec2 ts = TS(F.tiny, lab);
            if (busy > 0) Spinner(dl, ImVec2(bb.x - P(24), (ba.y + bb.y) * 0.5f), P(7), G.col);
            else
            {
                T(dl, F.tiny, ImVec2(bb.x - P(16) - ts.x, (ba.y + bb.y) * 0.5f - ts.y * 0.5f), U(Mix(Col::faint, Col::text, std::max(ms.on, ms.hv * 0.6f))), lab);
                TC(dl, F.sm, ImVec2(bb.x - P(44) - ts.x, ba.y), ImVec2(bb.x - P(22) - ts.x, bb.y), U(Mix(Col::faint, G.col, ms.on)), I_POWER);
            }
        }
        T(dl, F.semi, a + V(16, 88), U(Col::text), G.name);
        TR(dl, F.tiny, ImVec2(b.x - P(16), a.y + P(92)), U(Col::faint), busy ? Fmt("Applying %d...", busy) : Fmt("%d / %d disabled", on, (int)G.rows.size()));
        float ry = a.y + P(118);
        for (int ri : rows)
        {
            SvcRow& R = G.rows[ri];
            bool ron = SvcOn(R);
            ImGui::PushID(ri);
            ImVec2 ra(a.x + P(10), ry), rb(b.x - P(10), ry + P(58));
            SwitchRes rs = SwitchArea("row", ra, rb, ron, R.state >= 0, R.busy);
            if (rs.clicked) SetSvc(&R, !ron);
            float hv = rs.hv, rt = rs.on;
            dl->AddRectFilled(ra, rb, U(Mix(ImVec4(1, 1, 1, 0.025f + 0.025f * hv), A(G.col, 0.07f), rt)), P(9));
            dl->AddRect(ra, rb, U(Col::border, 1.f - rt), P(9));
            GlowBorder(dl, ra, rb, P(9), G.col, rt, hv, rs.press);
            IconBox(dl, ra + V(10, 14), P(30), R.icon, Mix(Col::dim, G.col, rt));
            T(dl, F.sm, ra + V(50, 10), U(R.state == -2 ? Col::faint : Col::text), R.name);
            dl->PushClipRect(ra, ImVec2(rb.x - P(120), rb.y), true);
            T(dl, F.tiny, ra + V(50, 32), U(Col::faint), R.desc);
            dl->PopClipRect();
            static const char* lv[] = { "", "Min", "Med", "Ext" };
            if (R.state == -1) Skel(dl, ImVec2(rb.x - P(60), ra.y + P(23)), ImVec2(rb.x - P(16), ra.y + P(35)));
            else if (R.busy) Spinner(dl, ImVec2(rb.x - P(24), (ra.y + rb.y) * 0.5f), P(7), G.col);
            else TR(dl, F.tiny, ImVec2(rb.x - P(16), ra.y + P(22)), U(Mix(Col::faint, G.col, rt)), R.state == -2 ? "Not installed" : ron ? I_CHECK "  Disabled" : lv[R.lvl]);
            ImGui::PopID();
            ry += P(64);
        }
        ImGui::PopID();
        colY[col] += hgt + g;
    }
    EndPage(o, std::max(colY[0], colY[1]) + P(80));
}

static void ServicesLevelBar(float sideW)
{
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    float bw = P(500), bh = P(60);
    float t = (Now() - g_pageSwitch - 0.1f) / 0.25f;
    float ap = EaseOut(t);
    ImVec2 p(floorf(sideW + (ds.x - sideW - bw) * 0.5f), floorf(ds.y - bh - P(18) + (1 - EaseOut(t)) * P(12)));
    ImGui::SetCursorScreenPos(p);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::max(0.001f, ap));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::BeginChild("##lvlbar", ImVec2(bw, bh), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 a = p, b = p + ImVec2(bw, bh);
    dl->AddRectFilled(a, b, U(ImVec4(0.06f, 0.06f, 0.07f, 0.97f)), P(14));
    dl->PushClipRect(a, b, true);
    Glow(dl, ImVec2((a.x + b.x) * 0.5f, b.y + P(10)), bw * 0.6f, P(40), Col::red, 0.15f + 0.1f * g_svcLevel);
    dl->PopClipRect();
    dl->AddRect(a, b, U(Col::borderH), P(14));
    static const char* lv[] = { "Off", "Minimum", "Medium", "Extreme" };
    float pad = P(8), sw = (bw - pad * 2 - P(6) * 3) / 4;
    float x0, x1;
    Stretch(ImGui::GetID("##lvh"), a.x + pad + g_svcLevel * (sw + P(6)), a.x + pad + g_svcLevel * (sw + P(6)) + sw, x0, x1);
    float hx = (x0 - a.x - pad) / (sw + P(6));
    ImVec2 ha(x0, a.y + pad), hb(x1, b.y - pad);
    float redness = Clamp01(hx);
    SoftGlow(dl, ha, hb, P(9), Col::red, 0.5f * redness);
    dl->AddRectFilled(ha, hb, U(Mix(Col::card2, Tint(0.6f), redness)), P(9));
    dl->AddRectFilled(ha, ImVec2(hb.x, (ha.y + hb.y) * 0.5f), U(Col::white, 0.06f), P(9), ImDrawFlags_RoundCornersTop);
    if (hx > 2.5f)
    {
        dl->PushClipRect(ha, hb, true);
        float off = fmodf(Now() * P(30), P(10));
        for (float x = ha.x - P(40) + off; x < hb.x + P(10); x += P(10))
            dl->AddLine(ImVec2(x, hb.y), ImVec2(x + P(30), ha.y), U(Col::white, 0.08f * (hx - 2.5f) * 2), P(3));
        dl->PopClipRect();
    }
    dl->AddRect(ha, hb, U(Mix(Col::borderH, Col::red, redness)), P(9));
    for (int i = 0; i < 4; i++)
    {
        ImVec2 sa(a.x + pad + i * (sw + P(6)), a.y + pad), sb = sa + ImVec2(sw, bh - pad * 2);
        ImGui::SetCursorScreenPos(sa);
        ImGui::PushID(i);
        bool c = ImGui::InvisibleButton("##lv", sb - sa);
        bool hov = ImGui::IsItemHovered();
        ImGuiID lid = ImGui::GetItemID();
        RippleIfPressed(lid);
        if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        float hv = Anim(lid, hov ? 1.f : 0.f, 14.f);
        ImGui::PopID();
        if (i != g_svcLevel && hv > 0.01f) dl->AddRectFilled(sa, sb, U(Col::white, 0.04f * hv), P(9));
        RippleDraw(dl, lid, sa, sb, Col::white, 0.15f);
        float d = Clamp01(1.f - fabsf(hx - i));
        TC(dl, F.body, sa, sb, U(Mix(Col::dim, Col::text, std::max(d, hv))), lv[i]);
        if (c && g_svcLevel != i)
        {
            if (i == 3) ConfirmModal("Apply Extreme service level?", "Extreme also disables Bluetooth, biometrics (Windows Hello) and Xbox services. Only continue if you do not use them - every service can be restored by choosing a lower level.", "Apply Extreme", [] { SetLevel(3); }, I_SERVICES);
            else SetLevel(i);
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
}

// ---------------------------------------------------------------- GAMES
static void DetectGame(Game* gm)
{
    auto st = std::make_shared<int>(0); auto ex = gm->exes;
    sys::Post([st, ex] { *st = sys::IfeoDetect(ex); }, [gm, st] { gm->state = *st; });
}
static void SetGame(Game* gm, bool on)
{
    if (gm->busy || gm->state < 0) return;
    gm->busy = true; gm->target = on;
    auto ok = std::make_shared<bool>(false); auto st = std::make_shared<int>(0); auto ex = gm->exes;
    sys::Post([ex, on, ok, st] { *ok = sys::IfeoApply(ex, on); *st = sys::IfeoDetect(ex); }, [gm, on, ok, st]
    {
        gm->busy = false; gm->state = *st;
        if (*ok) Notify(Fmt(on ? "%s will now launch with high CPU priority" : "%s profile removed", gm->name), on ? Col::teal : Col::dim, I_GAME);
        else NotifyFail(std::string(gm->name) + " profile");
    });
}
static void PageGames(ImDrawList* dl, ImVec2 o, float W)
{
    PageTitle(dl, o, "Game Profiles", "Sets the game's executable to launch with High CPU priority (Image File Execution Options).");
    const float g = P(14);
    float y = P(66);
    int cols = 4;
    float cw = (W - g * (cols - 1)) / cols, ch = P(206);
    for (size_t i = 0; i < g_games.size(); i++)
    {
        CardScope cs;
        Game& G = g_games[i];
        bool on = G.busy ? G.target : G.state == 1;
        ImGui::PushID((int)i);
        ImVec2 base = o + ImVec2((i % cols) * (cw + g), y + (i / cols) * (ch + g) + cs.dy);
        bool hov = ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(base, base + ImVec2(cw, ch));
        float hv = Spring(ImGui::GetID("##hv"), hov ? 1.f : 0.f, 260.f, 18.f);
        float at = Anim(ImGui::GetID("##ap"), on ? 1.f : 0.f, 10.f);
        ImVec2 a = base - ImVec2(0, hv * P(2)), b = a + ImVec2(cw, ch);
        CardBox(dl, a, b, ImGui::GetID("##c"), G.c1, 0.f, false);
        if (hv > 0.01f) Shadow(dl, a, b, P(12), 0.6f * Clamp01(hv));
        if (at > 0.01f) dl->AddRect(a, b, U(G.c1, 0.6f * at), P(12), 0, P(1.5f));
        ImVec2 aa = a + V(8, 8), ab = ImVec2(b.x - P(8), a.y + P(118));
        dl->AddRectFilled(aa, ab, U(Col::card2), P(9));
        if (G.art.srv)
        {
            // cover-fit the artwork, with a gentle zoom on hover
            float rw = ab.x - aa.x, rh = ab.y - aa.y;
            float ta = (float)G.art.w / G.art.h, ra = rw / rh;
            ImVec2 uv0(0, 0), uv1(1, 1);
            if (ta > ra) { float u = ra / ta; uv0.x = (1 - u) * 0.5f; uv1.x = 1 - uv0.x; }
            else { float v = ta / ra; uv0.y = (1 - v) * 0.5f; uv1.y = 1 - uv0.y; }
            float z = 0.025f * Clamp01(hv);
            ImVec2 c = (uv0 + uv1) * 0.5f, hs = (uv1 - uv0) * (0.5f - z);
            dl->AddImageRounded(TexId(G.art), aa, ab, c - hs, c + hs, U(Col::white, 0.92f + 0.08f * hv), P(9));
            dl->PushClipRect(aa, ab, true);
            dl->AddRectFilledMultiColor(ImVec2(aa.x, ab.y - P(44)), ab, U(Col::black, 0.f), U(Col::black, 0.f), U(Col::black, 0.55f), U(Col::black, 0.55f));
            dl->PopClipRect();
        }
        else
        {
        dl->PushClipRect(aa, ab, true);
        float t = Now() * 0.4f + i;
        ImVec2 m = ImGui::GetIO().MousePos;
        ImVec2 par = hov ? (m - (aa + ab) * 0.5f) * 0.06f : ImVec2(0, 0);
        par = ImVec2(0, 0);   // no parallax
        Glow(dl, ImVec2(aa.x + (ab.x - aa.x) * (0.3f + 0.1f * sinf(t)), aa.y + P(30)) + par * 2.f, P(120), P(90), G.c1, 0.45f + 0.2f * hv);
        Glow(dl, ImVec2(aa.x + (ab.x - aa.x) * (0.8f + 0.1f * cosf(t)), ab.y) - par * 1.5f, P(110), P(70), G.c2, 0.40f + 0.2f * hv);
        for (float x = aa.x - P(120); x < ab.x; x += P(16)) dl->AddLine(ImVec2(x, ab.y), ImVec2(x + P(110), aa.y), U(Col::white, 0.03f));
        char ini[4] = { 0 }; int ni = 0;
        for (const char* c = G.name; *c && ni < 2; c++) if ((c == G.name || c[-1] == ' ' || c[-1] == '-') && isupper((unsigned char)*c)) ini[ni++] = *c;
        float fs = P(52) * (1 + 0.06f * hv);
        ImVec2 isz = F.big->CalcTextSizeA(fs, FLT_MAX, 0, ini);
        dl->AddText(F.big, fs, Fl((aa + ab) * 0.5f - isz * 0.5f + par), U(Col::white, 0.85f), ini);
        dl->PopClipRect();
        }
        dl->AddRect(aa, ab, U(Col::white, 0.06f + 0.06f * hv), P(9));
        if (at > 0.01f) Pill(dl, aa + V(8, 8), "HIGH PRIORITY", Col::teal, true);
        T(dl, F.semi, ImVec2(a.x + P(14), a.y + P(128)), U(Col::text), G.name);
        std::string exe = sys::N(G.exes[0]);
        dl->PushClipRect(a, b - V(8, 0), true);
        T(dl, F.tiny, ImVec2(a.x + P(14), a.y + P(150)), U(Col::faint), exe.c_str());
        dl->PopClipRect();
        if (G.state == -1) Skel(dl, ImVec2(a.x + P(12), b.y - P(40)), ImVec2(b.x - P(12), b.y - P(10)));
        else if (G.busy) { BarBusy(dl, ImVec2(a.x + P(14), b.y - P(26)), ImVec2(b.x - P(14), b.y - P(22)), Col::teal); }
        else if (on) { if (Button("Applied", ImVec2(a.x + P(12), b.y - P(40)), ImVec2(cw - P(24), P(30)), K_TEAL, I_CHECK)) SetGame(&G, false); }
        else if (Button("Apply profile", ImVec2(a.x + P(12), b.y - P(40)), ImVec2(cw - P(24), P(30)), K_GHOST, I_PLAY)) SetGame(&G, true);
        ImGui::PopID();
    }
    y += ((g_games.size() + cols - 1) / cols) * (ch + g);
    EndPage(o, y);
}

// ---------------------------------------------------------------- APP OPTIMIZER
static void DetectOptApp(OptApp* a)
{
    const sys::TweakImpl* im = sys::FindTweak(a->key);
    if (!im) { a->state = -2; return; }
    auto st = std::make_shared<int>(-2);
    sys::Post([im, st] { *st = im->detect(); }, [a, st] { a->state = *st; });
}
static void SetOptApp(OptApp* a, bool on)
{
    const sys::TweakImpl* im = sys::FindTweak(a->key);
    if (!im || a->busy || a->state < 0) return;
    a->busy = true; a->target = on;
    auto ok = std::make_shared<bool>(false); auto st = std::make_shared<int>(-2);
    sys::Post([im, on, ok, st] { *ok = on ? im->apply() : im->revert(); *st = im->detect(); }, [a, on, ok, st]
    {
        a->busy = false; a->state = *st;
        if (*ok) Notify(Fmt("%s %s", a->name, on ? "optimized" : "restored"), on ? a->col : Col::dim, I_APPS);
        else NotifyFail(a->name);
    });
}
static void PageApps(ImDrawList* dl, ImVec2 o, float W)
{
    PageTitle(dl, o, "App Optimizer", "Stops browsers and launchers from running in the background or at sign-in.");
    int found = 0; for (auto& a : g_optApps) found += a.found;
    {
        CardScope cs;
        Pill(dl, o + ImVec2(W - P(150), P(10) + cs.dy), Fmt("%d of %d apps detected", found, (int)g_optApps.size()), Col::teal, true, F.tiny);
    }
    const float g = P(14);
    float y = P(66);
    int cols = 3;
    float cw = (W - g * (cols - 1)) / cols, ch = P(170);
    for (size_t i = 0; i < g_optApps.size(); i++)
    {
        CardScope cs;
        OptApp& Ap = g_optApps[i];
        bool on = Ap.busy ? Ap.target : (Ap.state == 1 || Ap.state == 2);
        ImGui::PushID((int)i);
        ImVec2 a = o + ImVec2((i % cols) * (cw + g), y + (i / cols) * (ch + g) + cs.dy), b = a + ImVec2(cw, ch);
        float onT = Anim(ImGui::GetID("##on"), on && Ap.found ? 1.f : 0.f, 10.f);
        float h = CardBox(dl, a, b, ImGui::GetID("##c"), Ap.col, 0.25f * onT);
        SwitchRes sw = SwitchArea("sw", a, b, on, Ap.found && Ap.state >= 0 && Ap.state != 2, Ap.busy);
        if (sw.clicked) SetOptApp(&Ap, !on);
        GlowBorder(dl, a, b, P(12), Ap.col, Ap.found ? sw.on : 0.f, sw.hv, sw.press);
        ImVec2 c = a + V(32, 32);
        float pulse = Spring(ImGui::GetID("##pulse"), on ? 1.f : 0.f, 300.f, 12.f);
        Glow(dl, c, P(26) + h * P(6), P(26) + h * P(6), Ap.col, 0.25f + 0.25f * onT);
        float it = Ap.ico && Ap.ico->icon ? EaseOut((Now() - Ap.ico->iconT0) / 0.25f) : 0.f;   // real icon fades in over the letter
        (void)pulse;
        if (it < 1.f)
        {
            dl->AddCircleFilled(c, P(15), U(Ap.col, (Ap.found ? 0.9f : 0.3f) * (1 - it)), 32);
            dl->AddCircle(c, P(15), U(Col::white, 0.2f * (1 - it)), 32, P(1));
            TC(dl, F.semi, c - V(15, 15), c + V(15, 15), U(Col::white, 1 - it), Ap.letter);
        }
        if (it > 0.f)
        {
            dl->AddRectFilled(c - V(17, 17), c + V(17, 17), U(Col::card2, it), P(9));
            dl->AddRect(c - V(17, 17), c + V(17, 17), U(Ap.col, (0.25f + 0.35f * onT) * it), P(9), 0, P(1));
            dl->AddImage((ImTextureID)(uintptr_t)Ap.ico->icon, c - V(12, 12), c + V(12, 12), ImVec2(0, 0), ImVec2(1, 1), U(Col::white, it));
        }
        T(dl, F.semi, a + V(58, 14), U(Col::text), Ap.name);
        T(dl, F.tiny, a + V(58, 36), U(Col::faint), "Optimization");
        if (Ap.found)
        {
            TW(dl, F.tiny, a + V(16, 64), U(Col::dim), Ap.desc, cw - P(32));
            const char* st = Ap.busy ? "Working..." : Ap.state == -1 ? "" : Ap.state == 2 ? I_CHECK "  Not in startup - nothing to do" : Ap.state == 1 ? I_CHECK "  Optimized" : "Detected";
            if (Ap.state == -1) Skel(dl, ImVec2(a.x + P(16), b.y - P(32)), ImVec2(a.x + P(100), b.y - P(22)));
            T(dl, F.tiny, ImVec2(a.x + P(16), b.y - P(30)), U(Mix(Col::faint, Ap.col, onT)), st);
            SwitchChip(dl, ImVec2(b.x - P(16), b.y - P(24)), sw.on, Ap.busy, Ap.col, Ap.state >= 0 && Ap.state != 2);
        }
        else
        {
            ImVec2 na = a + V(14, 62), nb = ImVec2(b.x - P(14), b.y - P(14));
            dl->AddRectFilled(na, nb, U(Col::white, 0.03f), P(8));
            dl->AddRect(na, nb, U(Col::border), P(8));
            T(dl, F.sm, na + V(12, 10), U(Col::text), I_WARN "  App not found");
            TW(dl, F.tiny, na + V(12, 34), U(Col::faint), "This app was not detected on this PC, so it cannot be optimized.", nb.x - na.x - P(24));
        }
        ImGui::PopID();
    }
    y += ((g_optApps.size() + cols - 1) / cols) * (ch + g);
    EndPage(o, y);
}

// ---------------------------------------------------------------- BIOS
static void PageBios(ImDrawList* dl, ImVec2 o, float W)
{
    float avail = ImGui::GetContentRegionAvail().y;
    if (g_biosStage < 2)
    {
        CardScope cs;
        float hgt = std::max(P(520), avail - P(10));
        ImVec2 a = o + ImVec2(0, cs.dy), b = a + ImVec2(W, hgt);
        float t = Now();
        // backdrop: dark plate with a fine dot grid and one soft accent light
        dl->AddRectFilled(a, b, U(ImVec4(0.03f, 0.03f, 0.035f, 0.82f)), P(12));
        dl->PushClipRect(a, b, true);
        for (float yy = a.y + P(14); yy < b.y; yy += P(22))
            for (float xx = a.x + P(14); xx < b.x; xx += P(22))
                dl->AddRectFilled(ImVec2(xx, yy), ImVec2(xx + P(1.2f), yy + P(1.2f)), U(Col::white, 0.05f));
        Glow(dl, ImVec2((a.x + b.x) * 0.5f, a.y + hgt * 0.5f), W * 0.45f, hgt * 0.45f, Col::red, 0.10f);
        dl->PopClipRect();
        dl->AddRect(a, b, U(Col::border), P(12));

        float e = g_biosStage == 1 ? t - g_biosT0 : 0.f;
        float pw = std::min(W - P(40), P(700)), ph = P(330), lw = P(250);
        ImVec2 pa((a.x + b.x - pw) * 0.5f, a.y + (hgt - ph) * 0.5f), pb = pa + ImVec2(pw, ph);
        Shadow(dl, pa, pb, P(16), 0.85f);
        dl->AddRectFilled(pa, pb, U(ImVec4(0.06f, 0.06f, 0.068f, 0.97f)), P(16));
        // left column (emblem) gets a faint accent wash
        dl->AddRectFilled(pa, ImVec2(pa.x + lw, pb.y), U(Col::red, 0.05f), P(16), ImDrawFlags_RoundCornersLeft);
        dl->AddLine(ImVec2(pa.x + lw, pa.y + P(20)), ImVec2(pa.x + lw, pb.y - P(20)), U(Col::border));
        GlowBorder(dl, pa, pb, P(16), Col::red, 0.55f);

        // ---- left: chip emblem with traces fanning out to the edge
        ImVec2 lc(pa.x + lw * 0.5f, pa.y + P(108));
        for (int k = 0; k < 4; k++)
        {
            float yy = lc.y - P(18) + k * P(12);
            for (int s = -1; s <= 1; s += 2)
            {
                ImVec2 p0(lc.x + s * P(34), yy), p1(lc.x + s * P(56), yy), p2(lc.x + s * P(76), yy + (k - 1.5f) * P(14));
                dl->AddLine(p0, p1, U(Col::red, 0.45f), P(1));
                dl->AddLine(p1, p2, U(Col::red, 0.45f), P(1));
                dl->AddCircleFilled(p2, P(2.2f), U(Col::red, 0.85f));
            }
        }
        dl->AddCircle(lc, P(48), U(Col::red, 0.10f), 64, P(1));
        Glow(dl, lc, P(70), P(70), Col::red, 0.30f);
        dl->AddRectFilled(lc - V(30, 30), lc + V(30, 30), U(Col::card2), P(12));
        GlowBorder(dl, lc - V(30, 30), lc + V(30, 30), P(12), Col::red, 1.f);
        TC(dl, F.iconL, lc - V(30, 30), lc + V(30, 31), U(Col::red), I_CHIP);
        TC(dl, F.semi, ImVec2(pa.x, pa.y + P(170)), ImVec2(pa.x + lw, pa.y + P(192)), U(Col::text), "B I O S   I N T E R F A C E");
        TC(dl, F.tiny, ImVec2(pa.x, pa.y + P(194)), ImVec2(pa.x + lw, pa.y + P(212)), U(Col::faint), "UEFI firmware access");
        {
            ImVec2 ia(pa.x + P(22), pb.y - P(64)), ib(pa.x + lw - P(22), pb.y - P(30));
            dl->AddRectFilled(ia, ib, U(Col::black, 0.35f), P(7));
            dl->AddRect(ia, ib, U(Col::border), P(7));
            const char* msg = g_biosStage == 0 ? "> awaiting input" : e < 1.6f ? "> reading firmware" : "> done";
            ImVec2 ts = TS(F.tiny, msg);
            T(dl, F.tiny, ImVec2(ia.x + P(10), (ia.y + ib.y - ts.y) * 0.5f), U(Mix(Col::faint, Col::red, g_biosStage == 1 ? 0.7f : 0.f)), msg);
            float blink = fmodf(t, 1.f) < 0.55f ? 1.f : 0.f;
            float cx = ia.x + P(14) + ts.x;
            dl->AddRectFilled(ImVec2(cx, (ia.y + ib.y) * 0.5f - P(6)), ImVec2(cx + P(6), (ia.y + ib.y) * 0.5f + P(6)), U(Col::red, blink));
        }

        // ---- right: firmware details as a key / value table
        float rx = pa.x + lw + P(24), rr = pb.x - P(24);
        T(dl, F.semi, ImVec2(rx, pa.y + P(24)), U(Col::text), "Detected firmware");
        Pill(dl, ImVec2(rr - TS(F.tiny, g_sys.firmware.c_str()).x - P(14), pa.y + P(25)), g_sys.firmware.c_str(), Col::red);
        const char* keys[5] = { "Board", "Vendor", "BIOS version", "Release date", "Secure Boot" };
        std::string vals[5] = { g_sys.board, g_sys.boardMfr, g_sys.biosVer, g_sys.biosDate, g_sys.secureBoot };
        float ry = pa.y + P(64), rh = P(36);
        for (int k = 0; k < 5; k++)
        {
            ImVec2 ka(rx, ry + k * rh), kb(rr, ry + k * rh + rh - P(4));
            float scan = g_biosStage == 1 ? Clamp01((e - k * 0.28f) / 0.22f) : 0.f;           // 0..1 as this row is read
            float act = g_biosStage == 1 ? Clamp01(1.f - fabsf((e - k * 0.28f - 0.11f) / 0.2f)) : 0.f;
            dl->AddRectFilled(ka, kb, U(Col::white, 0.025f), P(7));
            if (act > 0.01f) GlowBorder(dl, ka, kb, P(7), Col::red, act);
            T(dl, F.tiny, ImVec2(ka.x + P(12), ka.y + P(9)), U(Col::faint), keys[k]);
            dl->PushClipRect(ImVec2(ka.x + P(110), ka.y), ImVec2(kb.x - P(30), kb.y), true);
            T(dl, F.sm, ImVec2(ka.x + P(110), ka.y + P(7)), U(Mix(Col::dim, Col::text, g_biosStage == 1 ? scan : 1.f)), vals[k].empty() ? "-" : vals[k].c_str());
            dl->PopClipRect();
            if (scan > 0.f) T(dl, F.tiny, ImVec2(kb.x - P(22), ka.y + P(9)), U(Col::teal, scan), I_CHECK);
        }
        ImVec2 ba(rx, pb.y - P(64)), bsz(rr - rx, P(38));
        if (g_biosStage == 0)
        {
            if (Button("Read firmware info", ba, bsz, K_RED, I_POWER)) { g_biosStage = 1; g_biosT0 = Now(); }
        }
        else
        {
            float p = Clamp01(e / 1.8f);
            T(dl, F.tiny, ImVec2(ba.x, ba.y + P(4)), U(Col::dim), "Reading firmware tables");
            TR(dl, F.tiny, ImVec2(ba.x + bsz.x, ba.y + P(4)), U(Col::text), Fmt("%d%%", (int)(p * 100)));
            Bar(dl, ImVec2(ba.x, ba.y + P(26)), ImVec2(ba.x + bsz.x, ba.y + P(32)), p, Col::red);
            if (e > 2.0f) { g_biosStage = 2; g_pageSwitch = Now(); }
        }
        EndPage(o, hgt);
        return;
    }
    PageTitle(dl, o, "BIOS Settings", "Windows cannot change firmware settings - use this checklist, then restart straight into BIOS setup.");
    {
        CardScope cs;
        if (Button("Restart into BIOS", o + ImVec2(W - P(160), P(4) + cs.dy), V(160, 32), K_RED, I_POWER))
            ConfirmModal("Restart into firmware setup?", "Your PC will restart in 3 seconds and open the UEFI/BIOS setup screen. Save your work first.", "Restart now",
                         [] { auto ok = std::make_shared<bool>(false); sys::Post([ok] { *ok = sys::RestartToFirmware(); }, [ok] { if (!*ok) Notify("Firmware restart not supported here (needs UEFI and administrator)", Col::red, I_WARN); }); }, I_CHIP);
    }
    float y = P(60);
    {
        CardScope cs;
        T(dl, F.tiny, o + ImVec2(0, y + cs.dy), U(Col::faint), (std::string(I_CHIP "  ") + g_sys.boardMfr + " " + g_sys.board + "     BIOS " + g_sys.biosVer + "     " + g_sys.firmware + "     Secure Boot " + g_sys.secureBoot).c_str());
    }
    y += P(28);
    const float g = P(14);
    float lw = P(250), rw = W - lw - g;
    float hgt = P(360);
    {
        CardScope cs;
        ImVec2 a = o + ImVec2(0, y + cs.dy), b = a + ImVec2(lw, hgt);
        CardBox(dl, a, b, ID("c_bcat"), Col::red, 0.f, false);
        float y0, y1;
        Stretch(ID("bios_sel"), a.y + P(8) + g_biosCat * P(58), a.y + P(8) + g_biosCat * P(58) + P(52), y0, y1);
        ImVec2 ha(a.x + P(8), y0), hb(a.x + lw - P(8), y1);
        dl->AddRectFilled(ha, hb, U(Col::redD, 0.6f), P(9));
        dl->AddRect(ha, hb, U(Col::red, 0.5f), P(9));
        float sy = (y0 - a.y - P(8)) / P(58);
        for (size_t i = 0; i < g_bios.size(); i++)
        {
            ImVec2 ra = a + V(8, 8) + ImVec2(0, i * P(58)), rb = ra + ImVec2(lw - P(16), P(52));
            ImGui::SetCursorScreenPos(ra);
            ImGui::PushID((int)i);
            if (ImGui::InvisibleButton("##cat", rb - ra)) g_biosCat = (int)i;
            bool hov = ImGui::IsItemHovered();
            if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            float hv = Anim(ImGui::GetItemID(), hov ? 1.f : 0.f, 14.f);
            ImGui::PopID();
            if (hv > 0.01f && (int)i != g_biosCat) dl->AddRectFilled(ra, rb, U(Col::white, 0.04f * hv), P(9));
            int cnt = 0;
            for (size_t k = 0; k < g_bios[i].opts.size(); k++) cnt += BiosDone(g_bios[i].opts[k].first);
            float act = Clamp01(1.f - fabsf(sy - i));
            dl->AddRectFilled(ra + V(10, 14), ra + V(40, 38), U(Mix(Tint(0.22f), Col::red, act)), P(5));
            T(dl, F.sm, ra + V(52, 8), U(Col::text), g_bios[i].name);
            T(dl, F.tiny, ra + V(52, 28), U(Col::faint), Fmt("%d / %d done", cnt, (int)g_bios[i].opts.size()));
        }
    }
    {
        CardScope cs;
        ImVec2 a = o + ImVec2(lw + g, y + cs.dy), b = a + ImVec2(rw, hgt);
        CardBox(dl, a, b, ID("c_bopt"), Col::red, 0.f, false);
        BiosCat& C = g_bios[g_biosCat];
        float sw = Anim(ID2("bios_sw", g_biosCat), 1.f, 9.f, 0.f);
        for (int i = 0; i < (int)g_bios.size(); i++) if (i != g_biosCat) AnimSet(ID2("bios_sw", i), 0.f);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::max(0.001f, ImGui::GetStyle().Alpha * sw));
        float dx = (1 - sw) * P(16);
        T(dl, F.semi, a + V(18, 16) + ImVec2(dx, 0), U(Col::text), C.name);
        T(dl, F.tiny, a + V(18, 44) + ImVec2(dx, 0), U(Col::faint), "TICK EACH ITEM ONCE YOU HAVE SET IT IN YOUR BIOS - NAMES VARY BY BOARD VENDOR");
        for (size_t i = 0; i < C.opts.size(); i++)
        {
            float st = EaseOut(sw * 1.4f - i * 0.08f);
            ImVec2 ra = a + V(14, 70 + i * 56.f) + ImVec2((1 - st) * P(20), 0), rb = ImVec2(b.x - P(14), ra.y + P(50));
            bool done = BiosDone(C.opts[i].first);
            ImGui::PushID((int)i);
            ImGui::SetCursorScreenPos(ra);
            bool clk = ImGui::InvisibleButton("##opt", rb - ra);
            bool hov = ImGui::IsItemHovered();
            ImGuiID oid = ImGui::GetItemID();
            RippleIfPressed(oid);
            if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            float hv = Anim(oid, hov ? 1.f : 0.f, 14.f);
            if (clk) { done = !done; BiosSet(C.opts[i].first, done); }
            float on = Anim(oid + 2, done ? 1.f : 0.f, 12.f);
            dl->AddRectFilled(ra, rb, U(Mix(ImVec4(1, 1, 1, 0.025f + 0.03f * hv), A(Col::red, 0.10f), on)), P(8));
            RippleDraw(dl, oid, ra, rb, Col::red, 0.12f);
            CheckVis(dl, ra + V(12, 15), P(20), on, Col::red);
            T(dl, F.sm, ra + V(44, 8), U(Col::text), C.opts[i].first);
            T(dl, F.tiny, ra + V(44, 28), U(Col::faint), C.opts[i].second);
            ImGui::PopID();
        }
        ImGui::PopStyleVar();
    }
    EndPage(o, y + hgt);
}

// ============================================================================
// Shell: background, sidebar, header, modals, toasts, splash
// ============================================================================
static void DrawBackground(ImDrawList* dl, ImVec2 ds, float sideW)
{
    float t = Now();
    // the Prism shader is rendered underneath by the D3D host; only light accents here
    (void)t;
    Glow(dl, ImVec2(ds.x * 0.88f, -P(60)), P(560), P(280), Col::red, 0.06f);
    Glow(dl, ImVec2(sideW + P(120), ds.y + P(80)), P(520), P(220), Col::red, 0.035f);
    dl->AddRect(ImVec2(0, 0), ds, U(Col::white, 0.07f));
}

static void DrawSidebar(ImDrawList* dl, float sideW, float H)
{
    float t = Now();
    float exp = Clamp01((sideW - P(80)) / (P(236) - P(80)));
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(sideW, H), U(Col::side));
    dl->PushClipRect(ImVec2(0, 0), ImVec2(sideW, H), true);
    {
        ImVec4 rb[7];   // accent light streak (follows the theme)
        for (int k = 0; k < 7; k++) rb[k] = Mix(Col::red, Col::white, fabsf(k - 3.f) * 0.12f);
        float baseY = H * 0.50f;
        float bw = P(14);
        float sweep = 0.8f;
        for (int k = 0; k < 7; k++)
        {
            float y0 = baseY + k * bw, y1 = y0 + bw;
            float edge = (k == 0 || k == 6) ? 0.5f : 1.f;
            ImU32 c0 = U(rb[k], 0.0f), c1 = U(rb[k], 0.09f * sweep * edge);
            GradQuad(dl, ImVec2(-P(30), y0 + P(170)), ImVec2(sideW + P(60), y0 - P(150)), ImVec2(sideW + P(60), y1 - P(150)), ImVec2(-P(30), y1 + P(170)), c0, c1, c1, c0);
        }
        Glow(dl, ImVec2(sideW * 0.75f, baseY - P(20)), P(160), P(90), Col::white, 0.04f * sweep);
    }
    dl->PopClipRect();
    dl->AddLine(ImVec2(sideW - 1, 0), ImVec2(sideW - 1, H), U(Col::border));

    LogoMark(dl, V(18, 15), P(28));
    if (exp > 0.02f)
    {
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, exp);
        dl->PushClipRect(ImVec2(0, 0), ImVec2(sideW - P(40), P(60)), true);
        T(dl, F.brand, V(56, 17) - ImVec2((1 - exp) * P(10), 0), U(Col::text), "AVX");
        T(dl, F.brand, V(56, 17) + ImVec2(TS(F.brand, "AVX ").x - (1 - exp) * P(10), 0), U(Col::dim), "Tweaker");
        dl->PopClipRect();
        ImGui::PopStyleVar();
    }
    float cbx = exp > 0.5f ? sideW - P(42) : (sideW - P(30)) * 0.5f;
    float cby = exp > 0.5f ? P(16) : P(52);
    if (IconBtn("collapse", I_MENU, ImVec2(cbx, cby), P(28))) g_sideCollapsed = !g_sideCollapsed;

    float y = P(64) + (1 - exp) * P(18);
    float ix = P(10), iw = sideW - P(20), ih = P(34);
    float ys[PG_COUNT], secY[2] = { 0, 0 };
    for (int i = 0; i < PG_COUNT; i++)
    {
        if (i == 0) { secY[0] = y; y += P(22); }
        if (i == PG_GENERAL) { y += P(8); secY[1] = y; y += P(22); }
        ys[i] = y; y += ih + P(2);
    }
    for (int s = 0; s < 2; s++)
    {
        if (exp > 0.3f) T(dl, F.tiny, ImVec2(P(22), secY[s] + P(4)), U(Col::faint, exp), s ? "TWEAKS" : "GENERAL");
        else dl->AddLine(ImVec2(P(24), secY[s] + P(11)), ImVec2(sideW - P(24), secY[s] + P(11)), U(Col::border));
    }
    float y0, y1;
    Stretch(0xC0FFEE50u, ys[g_page], ys[g_page] + ih, y0, y1);
    ImVec2 ha(ix, y0), hb(ix + iw, y1);
    dl->AddRectFilled(ha, hb, U(Col::white, 0.065f), P(9));
    dl->AddRectFilled(ha, ImVec2(hb.x, (ha.y + hb.y) * 0.5f), U(Col::white, 0.02f), P(9), ImDrawFlags_RoundCornersTop);
    dl->AddRect(ha, hb, U(Col::white, 0.07f), P(9));
    float mid = (y0 + y1) * 0.5f, barH = std::max(P(10), (y1 - y0) - P(16));
    Glow(dl, ImVec2(sideW, mid), P(10), barH * 0.7f, Col::red, 0.85f);
    dl->AddRectFilled(ImVec2(sideW - P(2.5f), mid - barH * 0.5f), ImVec2(sideW + P(0.5f), mid + barH * 0.5f), U(Col::red), P(2));

    int genOn = CountOn(g_general), advOn = CountOn(g_advanced);
    bool genBusy = false, advBusy = false;
    for (auto& tw : g_general) genBusy |= tw.busy;
    for (auto& tw : g_advanced) advBusy |= tw.busy;
    for (int i = 0; i < PG_COUNT; i++)
    {
        ImVec2 a(ix, ys[i]), b(ix + iw, ys[i] + ih);
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##nav", b - a)) GoTo(i);
        bool hov = ImGui::IsItemHovered();
        ImGuiID nid = ImGui::GetItemID();
        RippleIfPressed(nid);
        if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        float hv = Anim(nid, hov ? 1.f : 0.f, 16.f);
        float sel = Anim(nid + 1, g_page == i ? 1.f : 0.f, 14.f);
        ImGui::PopID();
        if (hov && exp < 0.5f) ImGui::SetTooltip("%s", g_nav[i].name);
        if (hv > 0.01f && g_page != i) dl->AddRectFilled(a, b, U(Col::white, 0.035f * hv), P(9));
        RippleDraw(dl, nid, a, b, Col::white, 0.08f);
        ImVec4 ic = Mix(Mix(Col::faint, Col::dim, hv), Col::text, sel);
        float pop = 0.f;   // no icon pop
        float isz = F.body->FontSize * (1.f + 0.28f * sinf(pop * IM_PI));
        float iconX = Lerp((sideW - P(16)) * 0.5f - P(2), a.x + P(12), exp);
        ImVec2 gsz = F.body->CalcTextSizeA(isz, FLT_MAX, 0, g_nav[i].icon);
        ImVec2 gbase = F.body->CalcTextSizeA(F.body->FontSize, FLT_MAX, 0, g_nav[i].icon);
        if (sel > 0.5f) Glow(dl, ImVec2(iconX + gbase.x * 0.5f, a.y + ih * 0.5f), P(14), P(14), Col::red, 0.18f * sel);
        dl->AddText(F.body, isz, Fl(ImVec2(iconX - (gsz.x - gbase.x) * 0.5f, a.y + P(9) - (gsz.y - gbase.y) * 0.5f)), U(ic), g_nav[i].icon);
        if (exp > 0.02f)
        {
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, exp);
            dl->PushClipRect(a, b, true);
            T(dl, F.body, ImVec2(a.x + P(40) + hv * P(2) - (1 - exp) * P(12), a.y + P(8)), U(Mix(Mix(Col::dim, Col::text, hv), Col::text, sel)), g_nav[i].name);
            float rx = b.x - P(8);
            if (i == PG_GENERAL || i == PG_ADVANCED)
            {
                bool busy = i == PG_GENERAL ? genBusy : advBusy;
                const char* cnt = i == PG_GENERAL ? Fmt("%d/%d", genOn, (int)g_general.size()) : Fmt("%d/%d", advOn, (int)g_advanced.size());
                float w = TS(F.tiny, cnt).x + P(14);
                if (busy) Spinner(dl, ImVec2(rx - w * 0.5f, a.y + ih * 0.5f), P(5), Col::red);
                else Pill(dl, ImVec2(rx - w, a.y + P(9)), cnt, Col::dim);
                if (i == PG_GENERAL) Pill(dl, ImVec2(rx - w - P(42), a.y + P(9)), "NEW", Col::teal);
            }
            else if (i == PG_BIOS) { float w = TS(F.tiny, "Check").x + P(14); Pill(dl, ImVec2(rx - w, a.y + P(9)), "Check", Col::red); }
            else if (i == PG_RESOURCES) { float w = TS(F.tiny, "NEW").x + P(14); Pill(dl, ImVec2(rx - w, a.y + P(9)), "NEW", Col::teal); }
            dl->PopClipRect();
            ImGui::PopStyleVar();
        }
    }

    float mt = Spring(0xC0FFEE02u, g_userMenu ? 1.f : 0.f, 260.f, 22.f);
    float uy = H - P(62);
    if (mt > 0.01f)
    {
        const char* items[] = { "Theme", "Collapse sidebar", "About AVX Tweaker", "Exit" };
        const char* icons[] = { I_PALETTE, I_MENU, I_INFO, I_POWER };
        float ma_ = Clamp01(mt);
        float mh = P(154) * std::max(0.f, mt);
        ImVec2 ma(P(10), uy - P(8) - mh), mb(sideW - P(10), uy - P(8));
        Shadow(dl, ma, mb, P(10), 0.6f * ma_);
        dl->AddRectFilled(ma, mb, U(ImVec4(0.09f, 0.09f, 0.10f, 1), ma_), P(10));
        dl->AddRect(ma, mb, U(Col::borderH, ma_), P(10));
        dl->PushClipRect(ma, mb, true);
        for (int k = 0; k < 4; k++)
        {
            ImVec2 ra(ma.x + P(6), ma.y + P(6) + k * P(36)), rb(mb.x - P(6), ra.y + P(34));
            ImGui::SetCursorScreenPos(ra);
            ImGui::PushID(100 + k);
            bool c = ImGui::InvisibleButton("##m", rb - ra);
            bool hov = ImGui::IsItemHovered();
            float hv = Anim(ImGui::GetItemID(), hov ? 1.f : 0.f, 16.f);
            ImGui::PopID();
            if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            dl->AddRectFilled(ra, rb, U(k == 3 ? A(Col::red, 0.25f) : ImVec4(1, 1, 1, 0.06f), hv * ma_), P(7));
            T(dl, F.sm, ra + V(10, 9), U(Mix(Col::dim, (k == 3 || k == 0) ? Col::red : Col::text, hv), ma_), icons[k]);
            if (exp > 0.5f) T(dl, F.sm, ra + V(34 + (1 - ma_) * 10.f, 8), U(Mix(Col::dim, Col::text, hv), ma_), items[k]);
            if (c && g_userMenu)
            {
                g_userMenu = false;
                if (k == 0) OpenModal(M_THEME);
                if (k == 1) g_sideCollapsed = !g_sideCollapsed;
                if (k == 2) OpenModal(M_ABOUT);
                if (k == 3) g_sig.wantClose = true;
            }
        }
        dl->PopClipRect();
    }
    {
        ImVec2 a(P(10), uy), b(sideW - P(10), uy + P(50));
        ImGui::SetCursorScreenPos(a);
        bool c = ImGui::InvisibleButton("##user", b - a);
        bool hov = ImGui::IsItemHovered();
        ImGuiID uid = ImGui::GetItemID();
        RippleIfPressed(uid);
        if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        float hv = Anim(uid, hov ? 1.f : 0.f, 14.f);
        if (c) g_userMenu = !g_userMenu;
        if (g_userMenu && ImGui::IsMouseClicked(0) && !hov && !ImGui::IsMouseHoveringRect(ImVec2(P(10), uy - P(212)), ImVec2(sideW - P(10), uy))) g_userMenu = false;
        dl->AddRectFilled(a, b, U(Col::white, 0.035f + 0.03f * hv), P(10));
        RippleDraw(dl, uid, a, b, Col::white, 0.08f);
        dl->AddRect(a, b, U(Mix(Col::border, Col::borderH, hv)), P(10));
        ImVec2 ac = a + V(24, 25);
        float ar = P(14) + hv * P(1);
        if (g_avatarTex.srv)
        {
            Glow(dl, ac, ar * 1.8f, ar * 1.8f, Col::red, 0.25f + 0.2f * hv);
            dl->AddImageRounded(TexId(g_avatarTex), ac - ImVec2(ar, ar), ac + ImVec2(ar, ar), ImVec2(0, 0), ImVec2(1, 1), U(Col::white), ar);
            dl->AddCircle(ac, ar, U(Col::red, 0.8f), 32, P(1.5f));
        }
        else
        {
            dl->AddCircleFilled(ac, P(14), U(Col::redD), 32);
            dl->AddCircle(ac, P(14), U(Col::red, 0.7f), 32, P(1.5f));
            char ini[3] = { (char)toupper(g_sys.user.empty() ? 'U' : (unsigned char)g_sys.user[0]), 0, 0 };
            TC(dl, F.sm, ac - V(14, 14), ac + V(14, 14), U(Col::text), ini);
        }
        dl->AddCircleFilled(ac + V(10, 10), P(4), U(Col::side));
        dl->AddCircleFilled(ac + V(10, 10), P(2.6f), U(g_admin ? Col::teal : Col::amber));
        if (exp > 0.3f)
        {
            dl->PushClipRect(a, b - V(30, 0), true);
            T(dl, F.sm, a + V(46, 8), U(Col::text, exp), g_account.empty() ? g_sys.user.c_str() : g_account.c_str());
            T(dl, F.tiny, a + V(46, 27), U(Col::faint, exp), g_admin ? "Administrator" : "Standard rights");
            dl->PopClipRect();
            ImVec2 cc(b.x - P(18), a.y + P(25));
            float ang = Clamp01(mt) * IM_PI;
            auto rot = [&](float x, float y) { return ImVec2(cc.x + x * cosf(ang) - y * sinf(ang), cc.y + x * sinf(ang) + y * cosf(ang)); };
            dl->AddLine(rot(-P(4), P(2)), rot(0, -P(2)), U(Col::dim), P(1.5f));
            dl->AddLine(rot(0, -P(2)), rot(P(4), P(2)), U(Col::dim), P(1.5f));
        }
    }
}

static void RelaunchAsAdmin()
{
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    if ((INT_PTR)ShellExecuteW(nullptr, L"runas", path, L"--no-elevate", nullptr, SW_SHOWNORMAL) > 32) g_sig.wantClose = true;
    else Notify("Elevation was cancelled", Col::dim, I_ADMIN);
}

static void DrawHeader(ImDrawList* dl, ImVec2 a, ImVec2 b)
{
    float hy = P(52);
    dl->AddLine(ImVec2(a.x, hy), ImVec2(b.x, hy), U(Col::border));
    float x = a.x + P(22);
    T(dl, F.sm, ImVec2(x, P(18)), U(Col::faint), g_nav[g_page].icon);
    T(dl, F.tiny, ImVec2(x + P(24), P(20)), U(Col::faint), I_CHEVR);
    float nt = EaseOut((Now() - g_pageSwitch) / 0.3f);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::max(0.001f, nt));
    T(dl, F.sm, ImVec2(x + P(40) + (1 - nt) * P(8), P(17)), U(Col::dim), g_nav[g_page].name);
    ImGui::PopStyleVar();
    // status pill: elevation > restart > score
    const char* st; ImVec4 sc; int action;
    if (!g_admin) { st = "Limited mode - click to run as administrator"; sc = Col::red; action = 1; }
    else if (g_rebootNeeded) { st = "Restart required to finish changes"; sc = Col::amber; action = 2; }
    else { int score = ComputeScore(); st = score > 600 ? "System optimized" : "Optimization available"; sc = score > 600 ? Col::teal : Col::amber; action = 0; }
    float pw = TS(F.tiny, st).x + P(25);
    float pwA = Spring(ID("pillw"), pw, 220.f, 22.f);
    ImVec2 pp(b.x - P(134) - pwA, P(15));
    if (IconBtn("theme", I_PALETTE, ImVec2(b.x - P(122), P(11)), P(30))) OpenModal(M_THEME);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Theme");
    ImGui::SetCursorScreenPos(pp);
    if (ImGui::InvisibleButton("##status", ImVec2(pwA, P(22))))
    {
        if (action == 1) RelaunchAsAdmin();
        else if (action == 2) ConfirmModal("Restart now?", "Some changes (boot settings, drivers, memory and security options) only take effect after a restart. Your PC will restart in 5 seconds.", "Restart",
                                           [] { auto ok = std::make_shared<bool>(false); sys::Post([ok] { *ok = sys::RestartPc(); }, [ok] { if (!*ok) NotifyFail("Restart"); }); }, I_POWER);
        else OpenModal(M_SCORE);
    }
    bool ph = ImGui::IsItemHovered();
    if (ph) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    dl->PushClipRect(pp - V(2, 2), pp + ImVec2(pwA, P(22)) + V(2, 2), true);
    Pill(dl, pp, st, sc, true);
    dl->PopClipRect();
    if (ph) SoftGlow(dl, pp, pp + ImVec2(pwA, P(21)), P(5), sc, 0.4f);
    if (IconBtn("min", I_MIN, ImVec2(b.x - P(84), P(11)), P(30))) g_sig.wantMinimize = true;
    if (IconBtn("close", I_CLOSE, ImVec2(b.x - P(46), P(11)), P(30), true)) g_sig.wantClose = true;
}

static void DrawToasts()
{
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    float t = Now();
    const float dur = 3.8f;
    float y = ds.y - P(22);
    for (int i = (int)g_toasts.size() - 1; i >= 0; i--)
    {
        Toast& to = g_toasts[i];
        float life = t - to.t0;
        if (life > dur) { g_toasts.erase(g_toasts.begin() + i); continue; }
        float out = EaseOut((dur - life) / 0.35f);
        ImVec2 ts = TS(F.sm, to.msg.c_str());
        float w = ts.x + P(62), h = P(46);
        float xs = Spring(to.id, 0.f, 240.f, 19.f, 1.f);
        float yy = Spring(to.id + 0x100000, y - h, 260.f, 24.f, y - h + P(30));
        float a = std::min(Clamp01(1.f - xs * 1.2f), out);
        ImVec2 p(ds.x - P(22) - w + xs * (w + P(30)) + (1 - out) * P(30), yy);
        Shadow(dl, p, p + ImVec2(w, h), P(10), 0.7f * a);
        dl->AddRectFilled(p, p + ImVec2(w, h), U(ImVec4(0.085f, 0.085f, 0.095f, 0.98f), a), P(10));
        dl->PushClipRect(p, p + ImVec2(w, h), true);
        Glow(dl, p + V(22, 23), P(50), P(40), to.col, 0.30f * a);
        dl->PopClipRect();
        dl->AddRect(p, p + ImVec2(w, h), U(to.col, 0.35f * a), P(10));
        float ip = 1.f;
        ImVec2 ic = p + V(23, 23), ih = V(11, 11) * ip;
        dl->AddRectFilled(ic - ih, ic + ih, U(to.col, 0.18f * a), P(6));
        TC(dl, F.sm, ic - ih, ic + ih + V(0, 1), U(to.col, a), to.icon);
        T(dl, F.sm, p + ImVec2(P(46), (h - ts.y) * 0.5f), U(Col::text, a), to.msg.c_str());
        float lf = 1.f - life / dur;
        dl->AddRectFilled(ImVec2(p.x + P(10), p.y + h - P(3)), ImVec2(p.x + P(10) + (w - P(20)) * lf, p.y + h - P(1.5f)), U(to.col, 0.6f * a), P(1));
        y -= (h + P(8)) * a;
    }
}

static void SysInfoFields(int tab, std::vector<std::pair<std::string, std::string>>& f)
{
    switch (tab)
    {
    case 0: f = { { "Processor", g_sys.cpu }, { "Cores / Threads", Fmt("%d cores  /  %d threads", g_sys.cores, g_sys.threads) }, { "Current load", Fmt("%.0f %%", g_sys.cpuUsage) }, { "Temperature (est.)", Fmt("%.0f \xC2\xB0" "C", g_sys.cpuTemp) } }; break;
    case 1: f = { { "Manufacturer", g_sys.boardMfr }, { "Product", g_sys.board }, { "BIOS version", g_sys.biosVer + "  (" + g_sys.biosDate + ")" }, { "Firmware / Secure Boot", g_sys.firmware + "  /  " + g_sys.secureBoot } }; break;
    case 2: f = { { "Installed", Fmt("%.1f GB", g_sys.ramTotalGB) }, { "In use", Fmt("%.1f GB", g_sys.ramUsedGB) }, { "Available", Fmt("%.1f GB", g_sys.ramTotalGB - g_sys.ramUsedGB) }, { "Load", Fmt("%.0f %%", g_sys.ramTotalGB > 0 ? g_sys.ramUsedGB / g_sys.ramTotalGB * 100 : 0) } }; break;
    case 3: f = { { "Adapter", g_sys.gpu }, { "Dedicated memory", Fmt("%.1f GB", g_sys.vramGB) }, { "Load (estimate)", Fmt("%.0f %%", g_sys.gpuUsage) }, { "Temperature (estimate)", Fmt("%.0f \xC2\xB0" "C", g_sys.gpuTemp) } }; break;
    case 4: f = { { "Drive", "C:\\" }, { "Capacity", Fmt("%.0f GB", g_sys.diskTotalGB) }, { "Used", Fmt("%.0f GB", g_sys.diskUsedGB) }, { "Free", Fmt("%.0f GB", g_sys.diskTotalGB - g_sys.diskUsedGB) } }; break;
    default: f = { { "Edition", g_sys.os }, { "Version", g_sys.osVer }, { "Build", g_sys.build }, { "Computer name", g_sys.computer } }; break;
    }
    for (auto& p : f) if (p.second.empty()) p.second = "Unknown";
}

static void DrawModal()
{
    if (g_mKind == M_NONE) return;
    float a = Anim(0xC0FFEE10u, g_mOpen ? 1.f : 0.f, g_mOpen ? 18.f : 24.f, 0.f);
    if (g_mJustOpened) SpringSet(0xC0FFEE13u, 0.97f);
    float scale = Spring(0xC0FFEE13u, g_mOpen ? 1.f : 0.98f, 600.f, 0.f, 0.97f);   // 97% -> 100%, no overshoot
    if (!g_mOpen && a < 0.01f) { g_mKind = M_NONE; AnimSet(0xC0FFEE10u, 0.f); return; }
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ds);
    if (g_mJustOpened) { ImGui::SetNextWindowFocus(); g_mJustOpened = false; }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    ImGui::Begin("##modal", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground);
    ImGui::PopStyleVar(2);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(0, 0), ds, U(Col::black, 0.62f * a));
    int vtxStart = dl->VtxBuffer.Size;
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::max(0.001f, a));
    ImVec2 sz;
    switch (g_mKind)
    {
    case M_SYSINFO: sz = V(660, 400); break;
    case M_SCORE: sz = V(480, 520); break;
    case M_NEWS: sz = V(480, 420); break;
    case M_ABOUT: sz = V(440, 390); break;
    case M_THEME: sz = V(500, 340); break;
    default:
    {
        float th = F.sm->CalcTextSizeA(F.sm->FontSize, FLT_MAX, P(380), g_mMsg.c_str()).y;
        sz = ImVec2(P(420), P(132) + th);
    }
    }
    ImVec2 pa = Fl((ds - sz) * 0.5f), pb = pa + sz;
    Glow(dl, (pa + pb) * 0.5f, sz.x * 0.8f, sz.y * 0.7f, Col::red, 0.08f * a);
    Shadow(dl, pa, pb, P(14), 1.f);
    dl->AddRectFilled(pa, pb, U(ImVec4(0.068f, 0.068f, 0.078f, 1)), P(14));
    dl->AddRectFilledMultiColor(pa + V(14, 1), ImVec2(pb.x - P(14), pa.y + P(60)), U(Col::white, 0.03f), U(Col::white, 0.03f), U(Col::white, 0.f), U(Col::white, 0.f));
    dl->AddRect(pa, pb, U(Col::borderH), P(14));
    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) CloseModal();
    if (ImGui::IsMouseClicked(0) && !ImGui::IsMouseHoveringRect(pa, pb) && ImGui::IsWindowHovered()) CloseModal();
    if (IconBtn("mclose", I_CLOSE, ImVec2(pb.x - P(42), pa.y + P(12)), P(30))) CloseModal();

    if (g_mKind == M_SYSINFO)
    {
        static const char* tabs[] = { "CPU", "Mainboard", "Memory", "Graphics", "Storage", "Windows" };
        static const char* icons[] = { I_CHIP, I_DEVICE, I_DIAG, I_MONITOR, I_DISK, I_APPS };
        float lw = P(190);
        dl->AddRectFilled(pa, ImVec2(pa.x + lw, pb.y), U(Col::white, 0.02f), P(14), ImDrawFlags_RoundCornersLeft);
        dl->AddLine(ImVec2(pa.x + lw, pa.y), ImVec2(pa.x + lw, pb.y), U(Col::border));
        IconBox(dl, pa + V(16, 14), P(30), I_GEAR);
        T(dl, F.semi, pa + V(56, 19), U(Col::text), "System");
        float y0, y1;
        Stretch(0xC0FFEE60u, pa.y + P(64) + g_sysTab * P(38), pa.y + P(64) + g_sysTab * P(38) + P(34), y0, y1);
        ImVec2 ha(pa.x + P(10), y0), hb(pa.x + lw - P(10), y1);
        dl->AddRectFilled(ha, hb, U(Col::white, 0.07f), P(8));
        dl->AddRectFilled(ImVec2(ha.x, ha.y + P(8)), ImVec2(ha.x + P(3), hb.y - P(8)), U(Col::red), P(2));
        float sy = (y0 - pa.y - P(64)) / P(38);
        for (int i = 0; i < 6; i++)
        {
            ImVec2 ra = pa + V(10, 64) + ImVec2(0, i * P(38)), rb = ra + ImVec2(lw - P(20), P(34));
            ImGui::SetCursorScreenPos(ra);
            ImGui::PushID(i);
            if (ImGui::InvisibleButton("##st", rb - ra) && g_sysTab != i) { g_sysTab = i; g_sysTabT = Now(); }
            bool hov = ImGui::IsItemHovered();
            if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            float hv = Anim(ImGui::GetItemID(), hov ? 1.f : 0.f, 15.f);
            ImGui::PopID();
            float d = Clamp01(1.f - fabsf(sy - i));
            ImVec4 c = Mix(Mix(Col::dim, Col::text, hv), Col::text, d);
            T(dl, F.sm, ra + V(14 + d * 2.f, 9), U(c), icons[i]);
            T(dl, F.sm, ra + V(40 + d * 2.f, 8), U(c), tabs[i]);
        }
        if (Button("Copy all", ImVec2(pa.x + P(14), pb.y - P(46)), ImVec2(lw - P(28), P(32)), K_GHOST, I_COPY))
        {
            std::string s;
            std::vector<std::pair<std::string, std::string>> f;
            for (int t = 0; t < 6; t++) { SysInfoFields(t, f); s += std::string("[") + tabs[t] + "]\n"; for (auto& p : f) s += p.first + ": " + p.second + "\n"; s += "\n"; }
            ImGui::SetClipboardText(s.c_str());
            Notify("System info copied to clipboard", Col::teal, I_COPY);
        }
        float ct = EaseOut((Now() - g_sysTabT) / 0.3f);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::max(0.001f, a * ct));
        float cx = pa.x + lw + P(24) + (1 - ct) * P(14);
        T(dl, F.h1, ImVec2(cx, pa.y + P(16)), U(Col::text), tabs[g_sysTab]);
        std::vector<std::pair<std::string, std::string>> f;
        SysInfoFields(g_sysTab, f);
        ImVec2 fa(cx, pa.y + P(64)), fb(pb.x - P(20), pb.y - P(20));
        dl->AddRectFilled(fa - V(8, 0), fb, U(Col::white, 0.025f), P(10));
        dl->AddRect(fa - V(8, 0), fb, U(Col::border), P(10));
        for (size_t i = 0; i < f.size(); i++)
        {
            float rowT = EaseOut(ct * 1.6f - i * 0.12f);
            float yy = fa.y + P(16) + i * P(66) + (1 - rowT) * P(8);
            std::string lab = f[i].first; std::transform(lab.begin(), lab.end(), lab.begin(), ::toupper);
            T(dl, F.tiny, ImVec2(fa.x + P(8), yy), U(Col::faint, rowT), lab.c_str());
            dl->PushClipRect(ImVec2(fa.x, yy), ImVec2(fb.x - P(10), yy + P(50)), true);
            T(dl, F.body, ImVec2(fa.x + P(8), yy + P(18)), U(Col::text, rowT), f[i].second.c_str());
            dl->PopClipRect();
            if (i + 1 < f.size()) dl->AddLine(ImVec2(fa.x + P(8), fa.y + P(16) + i * P(66) + P(52)), ImVec2(fb.x - P(16), fa.y + P(16) + i * P(66) + P(52)), U(Col::border));
        }
        ImGui::PopStyleVar();
    }
    else if (g_mKind == M_SCORE)
    {
        IconBox(dl, pa + V(18, 16), P(30), I_CHART);
        T(dl, F.semi, pa + V(58, 14), U(Col::text), "Optimization score breakdown");
        T(dl, F.tiny, pa + V(58, 36), U(Col::faint), "Live state read from Windows");
        ImVec2 ca = pa + V(18, 64), cb = ImVec2(pb.x - P(18), pa.y + P(152));
        dl->AddRectFilled(ca, cb, U(ImVec4(0.10f, 0.30f, 0.29f, 1)), P(10));
        dl->PushClipRect(ca, cb, true);
        Glow(dl, ImVec2(cb.x - P(60), ca.y), P(220), P(120), Col::teal, 0.45f);
        dl->PopClipRect();
        dl->AddRect(ca, cb, U(Col::teal, 0.6f), P(10));
        int score = ComputeScore();
        float sc = Spring(0xC0FFEE12u, (float)score, 40.f, 11.f, 0.f);
        const char* num = Fmt("%d", std::max(0, (int)(sc + 0.5f)));
        T(dl, F.tiny, ca + V(14, 10), U(Col::white, 0.7f), "Optimization score");
        T(dl, F.big, ca + V(14, 26), U(Col::white), num);
        T(dl, F.sm, ca + ImVec2(P(20) + TS(F.big, num).x, P(40)), U(Col::white, 0.6f), "/ 1,000");
        T(dl, F.tiny, ca + V(14, 66), U(Col::white, 0.7f), Fmt("Cleanup: %s   \xE2\x80\xA2   %s", g_lastCleanup.c_str(), g_admin ? "Administrator" : "Limited mode"));
        if (Button("Fix all", ImVec2(cb.x - P(96), ca.y + P(26)), V(82, 32), K_GHOST, I_BOLT)) { SetAll(g_general, true); CloseModal(); GoTo(PG_GENERAL); }
        TW(dl, F.tiny, pa + V(18, 166), U(Col::dim), "The score combines applied tweaks, disabled services, optimized apps, game profiles, completed fixes and restore points. Remaining points are normalized to 1,000.", sz.x - P(36));
        struct Cat { const char* name; const char* icon; int got, max; int page; };
        int svcOn = CountSvcOn(), apps = 0, games = 0, fixes = 0;
        for (auto& x : g_optApps) apps += (x.state == 1 || x.state == 2);
        for (auto& x : g_games) games += x.state == 1;
        for (auto& j : g_fixPhase) fixes += j == 3;
        Cat cats[5] = {
            { "Maintenance", I_REPAIR, fixes * 10 + (g_restore.empty() ? 0 : 20), 80, PG_FIXES },
            { "General tweaks", I_GEAR, CountOn(g_general) * 22, (int)g_general.size() * 22, PG_GENERAL },
            { "Advanced tweaks", I_BOLT, CountOn(g_advanced) * 14, (int)g_advanced.size() * 14, PG_ADVANCED },
            { "Services", I_SERVICES, svcOn * 9, 12 * 9, PG_SERVICES },
            { "Apps & games", I_GAME, apps * 6 + games * 4, (int)g_optApps.size() * 6 + (int)g_games.size() * 4, PG_APPS },
        };
        for (int i = 0; i < 5; i++)
        {
            float st = EaseOut(a * 1.4f - i * 0.1f);
            ImVec2 ra = pa + V(18, 214 + i * 58.f) + ImVec2((1 - st) * P(20), 0), rb = ImVec2(pb.x - P(18), ra.y + P(50));
            ImGui::SetCursorScreenPos(ra);
            ImGui::PushID(i);
            bool c = ImGui::InvisibleButton("##cat", rb - ra);
            bool hov = ImGui::IsItemHovered();
            ImGuiID cid = ImGui::GetItemID();
            RippleIfPressed(cid);
            if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            float hv = Anim(cid, hov ? 1.f : 0.f, 15.f);
            ImGui::PopID();
            if (c) { CloseModal(); GoTo(cats[i].page); }
            dl->AddRectFilled(ra, rb, U(Col::white, 0.03f + 0.03f * hv), P(9));
            RippleDraw(dl, cid, ra, rb, Col::white, 0.08f);
            dl->AddRect(ra, rb, U(Mix(Col::border, Col::borderH, hv)), P(9));
            float fr = cats[i].max ? (float)cats[i].got / cats[i].max : 0;
            T(dl, F.sm, ra + V(12, 8), U(Col::dim), cats[i].icon);
            T(dl, F.sm, ra + V(36, 7), U(Col::text), cats[i].name);
            const char* stx = fr >= 1.f ? "Complete" : fr > 0 ? "Needs attention" : "Not started";
            ImVec4 stc = fr >= 1.f ? Col::teal : Col::amber;
            const char* ptx = Fmt("%d/%d pts  " I_CHEVR, cats[i].got, cats[i].max);
            float pw = TS(F.tiny, ptx).x;
            T(dl, F.tiny, ImVec2(rb.x - P(12) - pw + hv * P(2), ra.y + P(10)), U(Col::faint), ptx);
            Pill(dl, ImVec2(rb.x - P(24) - pw - (TS(F.tiny, stx).x + P(14)), ra.y + P(7)), stx, stc);
            Bar(dl, ImVec2(ra.x + P(12), rb.y - P(13)), ImVec2(rb.x - P(12), rb.y - P(9)), Spring(ID2("##sbar", i), fr, 90.f, 14.f, 0.f), fr >= 1 ? Col::teal : Col::amber, false);
        }
    }
    else if (g_mKind == M_NEWS)
    {
        IconBox(dl, pa + V(18, 16), P(30), I_STAR, Col::amber);
        T(dl, F.semi, pa + V(58, 21), U(Col::text), "What's new");
        struct Nw { const char* ver; const char* items[3]; };
        static const Nw news[3] = {
            { "v1.1  -  Today", { "Every toggle now changes Windows for real - with exact backups", "Live bufferbloat test against Cloudflare", "Real restore points, uninstalls and repairs" } },
            { "v1.0", { "Spring-physics toggles, ripples and stretchy tabs", "Smooth scrolling and scaled page transitions", "Loading skeletons while settings are read" } },
            { "v0.9", { "Debloater lists your real installed apps", "App Optimizer detects installed browsers", "Shortcut launcher for common Windows tools" } },
        };
        float yy = pa.y + P(66);
        for (int i = 0; i < 3; i++)
        {
            float st = EaseOut(a * 1.5f - i * 0.15f);
            float x = pa.x + P(24) + (1 - st) * P(16);
            dl->AddCircleFilled(ImVec2(pa.x + P(30), yy + P(9)), P(4), U(i == 0 ? Col::red : Col::faint));
            if (i < 2) dl->AddLine(ImVec2(pa.x + P(30), yy + P(16)), ImVec2(pa.x + P(30), yy + P(108)), U(Col::border), P(1));
            T(dl, F.semi, ImVec2(x + P(20), yy), U(i == 0 ? Col::text : Col::dim), news[i].ver);
            for (int k = 0; k < 3; k++) T(dl, F.sm, ImVec2(x + P(20), yy + P(28) + k * P(22)), U(Col::dim), (std::string("\xE2\x80\xA2  ") + news[i].items[k]).c_str());
            yy += P(112);
        }
    }
    else if (g_mKind == M_THEME)
    {
        IconBox(dl, pa + V(18, 16), P(30), I_PALETTE, Col::red);
        T(dl, F.semi, pa + V(58, 14), U(Col::text), "Theme");
        T(dl, F.tiny, pa + V(58, 36), U(Col::faint), "Accent color for the interface and the light tunnel background");
        const int cols = 3;
        float gx = P(12), cw = (sz.x - P(36) - gx * (cols - 1)) / cols, chh = P(116);
        for (int i = 0; i < (int)IM_ARRAYSIZE(g_themes); i++)
        {
            const Theme& th = g_themes[i];
            float st = EaseOut(a * 1.5f - i * 0.07f);
            ImVec2 ca = pa + V(18, 66) + ImVec2((i % cols) * (cw + gx), (i / cols) * (chh + gx) + (1 - st) * P(12)), cb = ca + ImVec2(cw, chh);
            ImGui::SetCursorScreenPos(ca);
            ImGui::PushID(i);
            bool c = ImGui::InvisibleButton("##th", cb - ca);
            bool hov = ImGui::IsItemHovered();
            ImGuiID tid = ImGui::GetItemID();
            RippleIfPressed(tid);
            if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            float hv = Anim(tid, hov ? 1.f : 0.f, 15.f);
            float sel = Spring(tid + 1, g_theme == i ? 1.f : 0.f, 300.f, 17.f);
            ImGui::PopID();
            if (c && g_theme != i)
            {
                g_theme = i;
                sys::SetSetting(L"app", L"theme", std::to_wstring(i));
                SetWindowIconFromLogo(g_hwnd, th.accent);
                Notify(std::string("Theme: ") + th.name, th.accent, I_PALETTE);
            }
            dl->AddRectFilled(ca, cb, U(Col::card2), P(10));
            dl->PushClipRect(ca, cb, true);
            ImVec2 cc = ImVec2((ca.x + cb.x) * 0.5f, ca.y + P(46));
            Glow(dl, cc, P(90) + hv * P(20), P(60), th.accent, 0.35f + 0.2f * hv);
            // mini tunnel: concentric rings + rotating spokes in the theme color
            for (int r = 0; r < 4; r++) dl->AddCircle(cc, P(8) + r * P(8), U(th.accent, 0.5f - r * 0.1f), 32, P(1));
            float rot = 0.26f;
            for (int s = 0; s < 12; s++)
            {
                float ang = rot + s * (IM_PI * 2 / 12);
                dl->AddLine(cc + ImVec2(cosf(ang), sinf(ang)) * P(9), cc + ImVec2(cosf(ang), sinf(ang)) * P(34), U(th.accent, 0.35f), P(1));
            }
            dl->AddCircleFilled(cc, P(4), U(Col::white, 0.9f));
            RippleDraw(dl, tid, ca, cb, th.accent, 0.18f);
            dl->PopClipRect();
            T(dl, F.sm, ImVec2(ca.x + P(12), cb.y - P(26)), U(Col::text), th.name);
            float s01 = Clamp01(sel);
            if (s01 > 0.01f)
            {
                SoftGlow(dl, ca, cb, P(10), th.accent, 0.6f * s01);
                ImVec2 kc(cb.x - P(18), cb.y - P(18));
                dl->AddCircleFilled(kc, P(8) * sel, U(th.accent));
                DrawCheckMark(dl, kc - V(7, 7), P(14), s01, U(Col::white), P(1.6f));
            }
            dl->AddRect(ca, cb, U(Mix(Mix(Col::border, Col::borderH, hv), th.accent, s01)), P(10), 0, P(1 + s01));
        }
    }
    else if (g_mKind == M_ABOUT)
    {
        ImVec2 c((pa.x + pb.x) * 0.5f, pa.y + P(80));
        float pulse = 0.9f;
        Glow(dl, c, P(120) * pulse, P(80) * pulse, Col::red, 0.3f);
        LogoMark(dl, c - V(30, 30), P(60));
        TC(dl, F.h1, ImVec2(pa.x, pa.y + P(124)), ImVec2(pb.x, pa.y + P(156)), U(Col::text), "AVX Tweaker");
        TC(dl, F.sm, ImVec2(pa.x, pa.y + P(156)), ImVec2(pb.x, pa.y + P(178)), U(Col::dim), "Version 1.1  \xE2\x80\xA2  Dear ImGui + DirectX 11");
        TC(dl, F.tiny, ImVec2(pa.x, pa.y + P(184)), ImVec2(pb.x, pa.y + P(204)), U(Col::faint), Fmt("%s  \xE2\x80\xA2  %s", g_sys.os.c_str(), g_sys.cpu.c_str()));
        // developer card
        ImVec2 da = ImVec2(pa.x + P(24), pa.y + P(218)), db = ImVec2(pb.x - P(24), pa.y + P(296));
        dl->AddRectFilled(da, db, U(Col::white, 0.035f), P(12));
        dl->AddRect(da, db, U(Col::border), P(12));
        ImVec2 avc = da + V(39, 39);
        float pop = Spring(ID("about_av"), 1.f, 260.f, 14.f, 0.f);
        float ar = P(26) * pop;
        Glow(dl, avc, P(46), P(46), Col::red, 0.35f);
        if (g_avatarTex.srv && ar > 1) dl->AddImageRounded(TexId(g_avatarTex), avc - ImVec2(ar, ar), avc + ImVec2(ar, ar), ImVec2(0, 0), ImVec2(1, 1), U(Col::white), ar);
        dl->AddCircle(avc, P(28), U(Col::red, 0.7f), 48, P(1.5f));
        T(dl, F.tiny, da + V(80, 20), U(Col::faint), "DEVELOPER");
        T(dl, F.semi, da + V(80, 36), U(Col::text), "goatzen");
        Pill(dl, ImVec2(db.x - P(86), da.y + P(28)), "Creator", Col::red, true);
        if (Button("Close", ImVec2((pa.x + pb.x) * 0.5f - P(60), pb.y - P(56)), V(120, 34), K_RED)) CloseModal();
    }
    else
    {
        bool confirm = g_mKind == M_CONFIRM;
        ImVec4 ic = confirm ? Col::amber : Col::teal;
        IconBox(dl, pa + V(20, 18), P(34), g_mIcon, ic);
        dl->PushClipRect(pa, ImVec2(pb.x - P(48), pb.y), true);
        T(dl, F.semi, pa + V(66, 24), U(Col::text), g_mTitle.c_str());
        dl->PopClipRect();
        TW(dl, F.sm, pa + V(20, 70), U(Col::dim), g_mMsg.c_str(), sz.x - P(40));
        if (confirm)
        {
            float okW = std::max(P(110), TS(F.sm, g_mOkLabel.c_str()).x + P(36));
            if (Button("Cancel", ImVec2(pb.x - P(20) - okW - P(108), pb.y - P(52)), V(100, 34), K_GHOST)) CloseModal();
            if (Button(g_mOkLabel.c_str(), ImVec2(pb.x - P(20) - okW, pb.y - P(52)), ImVec2(okW, P(34)), K_RED)) { if (g_mOk) g_mOk(); g_mOk = nullptr; CloseModal(); }
        }
        else if (Button("Got it", ImVec2(pb.x - P(112), pb.y - P(52)), V(92, 34), K_RED)) CloseModal();
    }
    ImGui::PopStyleVar();
    // spring "pop": scale everything drawn for the panel around its centre
    ImVec2 cc = (pa + pb) * 0.5f;
    for (int i = vtxStart; i < dl->VtxBuffer.Size; i++) { ImDrawVert& v = dl->VtxBuffer[i]; v.pos = cc + (v.pos - cc) * scale; }
    ImGui::End();
}

static void DrawSplash()
{
    float t = Now();
    // calm splash: logo + wordmark fade in together, then the whole layer fades out
    const float total = 1.3f;
    if (t > total) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    float out = EaseOut((total - t) / 0.3f);
    float in = EaseOut(t / 0.35f);
    dl->AddRectFilled(ImVec2(0, 0), ds, U(Col::bg, out));
    ImVec2 c = ds * 0.5f - V(0, 24);
    Glow(dl, c, P(220), P(160), Col::red, 0.18f * out * in);
    float s = P(64);
    LogoMark(dl, c - ImVec2(s, s) * 0.5f + V(0, (1 - in) * 4.f), s, out * in);
    TC(dl, F.semi, ImVec2(0, c.y + P(48)), ImVec2(ds.x, c.y + P(70)), U(Col::text, out * in), "A V X   T W E A K E R");
    ImVec2 ba(c.x - P(70), c.y + P(88)), bb(c.x + P(70), c.y + P(90));
    dl->AddRectFilled(ba, bb, U(Col::white, 0.08f * out), P(1));
    dl->AddRectFilled(ba, ImVec2(ba.x + (bb.x - ba.x) * EaseInOut(t / 1.0f), bb.y), U(Col::red, out), P(1));
}

// ============================================================================
// Public entry points
// ============================================================================
void App_Setup(float dpiScale)
{
    g_s = dpiScale;
    ImGuiIO& io = ImGui::GetIO();
    // AVX type system: Titillium Web for UI text, Chakra Petch for display headings.
    // Both are embedded, so the app looks identical on every Windows install.
    const char* fReg = GetFileAttributesA("C:\\Windows\\Fonts\\SegUIVar.ttf") != INVALID_FILE_ATTRIBUTES ? "C:\\Windows\\Fonts\\SegUIVar.ttf" : "C:\\Windows\\Fonts\\segoeui.ttf";
    const char* fIcon = GetFileAttributesA("C:\\Windows\\Fonts\\SegoeIcons.ttf") != INVALID_FILE_ATTRIBUTES ? "C:\\Windows\\Fonts\\SegoeIcons.ttf" : "C:\\Windows\\Fonts\\segmdl2.ttf";
    static const ImWchar iconRange[] = { 0xE700, 0xF8FF, 0 };
    static const ImWchar textRange[] = { 0x0020, 0x00FF, 0x2010, 0x2027, 0 };
    auto add = [&](const unsigned char* data, unsigned int dataSize, float size) -> ImFont*
    {
        ImFontConfig cfg;
        cfg.OversampleH = 2; cfg.OversampleV = 2; cfg.PixelSnapH = true;
        cfg.RasterizerDensity = 1.4f;    // gentle supersampling keeps strokes solid without a soft, hazy look
        cfg.RasterizerMultiply = 1.06f;  // slightly fuller stems: much easier to read on dark backgrounds
        cfg.FontDataOwnedByAtlas = false;
        ImFont* f = io.Fonts->AddFontFromMemoryTTF((void*)data, (int)dataSize, size * g_s, &cfg, textRange);
        if (!f) f = io.Fonts->AddFontFromFileTTF(fReg, size * g_s, &cfg, textRange);   // safety fallback
        ImFontConfig ic; ic.MergeMode = true; ic.PixelSnapH = true; ic.GlyphOffset = ImVec2(0, size * 0.10f * g_s);
        io.Fonts->AddFontFromFileTTF(fIcon, size * 0.92f * g_s, &ic, iconRange);
        return f;
    };
    // SemiBold across the UI: thicker strokes stay readable on the deep-black theme.
    F.body = add(kTitilliumSemiBold, kTitilliumSemiBoldSize, 18.f);
    F.sm = add(kTitilliumSemiBold, kTitilliumSemiBoldSize, 16.5f);
    F.tiny = add(kTitilliumSemiBold, kTitilliumSemiBoldSize, 15.f);
    F.semi = add(kTitilliumSemiBold, kTitilliumSemiBoldSize, 19.f);
    F.h1 = add(kChakraSemiBold, kChakraSemiBoldSize, 27.f);
    F.big = add(kChakraSemiBold, kChakraSemiBoldSize, 35.f);
    F.brand = add(kChakraSemiBold, kChakraSemiBoldSize, 21.f);
    {
        ImFontConfig cfg;
        cfg.GlyphOffset = ImVec2(0, 2.f * g_s);
        F.iconL = io.Fonts->AddFontFromFileTTF(fIcon, 22.f * g_s, &cfg, iconRange);
    }
    if (!F.body) { io.Fonts->AddFontDefault(); ImFont* d = io.Fonts->Fonts[0]; F.body = F.sm = F.tiny = F.semi = F.h1 = F.big = F.brand = F.iconL = d; }
    io.FontDefault = F.body;

    ImGuiStyle& s = ImGui::GetStyle();
    s.AntiAliasedLines = true; s.AntiAliasedFill = true;
    s.WindowRounding = 0; s.ChildRounding = 0; s.FrameRounding = 8; s.PopupRounding = 8; s.GrabRounding = 4;
    s.ScrollbarSize = 6; s.ScrollbarRounding = 4; s.FrameBorderSize = 1; s.WindowBorderSize = 0; s.ChildBorderSize = 0;
    s.WindowPadding = ImVec2(10, 10); s.FramePadding = ImVec2(10, 7); s.ItemSpacing = ImVec2(8, 6);
    s.DisabledAlpha = 0.45f;
    s.ScaleAllSizes(g_s);
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = Col::text;
    c[ImGuiCol_TextDisabled] = Col::faint;
    c[ImGuiCol_WindowBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = ImVec4(0.036f, 0.043f, 0.040f, 0.98f);
    c[ImGuiCol_Border] = ImVec4(1, 1, 1, 0.08f);
    c[ImGuiCol_FrameBg] = ImVec4(0.052f, 0.060f, 0.056f, 1);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.062f, 0.072f, 0.067f, 1);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.074f, 0.086f, 0.080f, 1);
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = ImVec4(1, 1, 1, 0.08f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(1, 1, 1, 0.16f);
    c[ImGuiCol_ScrollbarGrabActive] = A(Col::red, 0.8f);
    c[ImGuiCol_TextSelectedBg] = A(Col::red, 0.35f);
    c[ImGuiCol_NavHighlight] = ImVec4(0, 0, 0, 0);
}

void App_Init(ID3D11Device* dev, void* hwnd)
{
    g_hwnd = (HWND)hwnd;
    g_dev = dev;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    LoadPng(dev, kLogoPng, sizeof(kLogoPng), g_logoTex);
    LoadPng(dev, kAvatarPng, sizeof(kAvatarPng), g_avatarTex);
    for (size_t i = 0; i < g_games.size() && i < 8; i++) LoadPng(dev, kGameArt[i], kGameArtSize[i], g_games[i].art);   // WIC decodes the JPGs too
    sys::Init();
    g_admin = sys::IsAdmin();
    ProbeSys(dev);
    LoadDesktopApps();
    {   // App Optimizer: detect installs and pull each app's own icon from its exe
        std::vector<AppPtr> icons;
        for (auto& a : g_optApps)
            for (const char* p : a.paths)
                if (p && FileExists(p))
                {
                    a.found = true;
                    wchar_t ex[MAX_PATH * 2];
                    ExpandEnvironmentStringsW(sys::W(p).c_str(), ex, MAX_PATH * 2);
                    a.ico = std::make_shared<AppEntry>();
                    a.ico->name = a.name; a.ico->iconPath = ex;
                    if (!strcmp(a.key, "app_discord"))   // Update.exe has no icon; use the newest app-*\Discord.exe
                    {
                        std::wstring dir = ex; dir = dir.substr(0, dir.find_last_of(L'\\') + 1);
                        WIN32_FIND_DATAW fd; HANDLE fh = FindFirstFileW((dir + L"app-*").c_str(), &fd);
                        std::wstring best;
                        if (fh != INVALID_HANDLE_VALUE)
                        {
                            do if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && std::wstring(fd.cFileName) > best) best = fd.cFileName;
                            while (FindNextFileW(fh, &fd));
                            FindClose(fh);
                        }
                        if (!best.empty() && GetFileAttributesW((dir + best + L"\\Discord.exe").c_str()) != INVALID_FILE_ATTRIBUTES)
                            a.ico->iconPath = dir + best + L"\\Discord.exe";
                    }
                    icons.push_back(a.ico);
                    break;
                }
        QueueIcons(icons);
    }
    g_account = sys::N(sys::Setting(L"account", L"user"));
    std::wstring lc = sys::Setting(L"app", L"lastCleanup");
    if (!lc.empty()) g_lastCleanup = sys::N(lc);
    g_svcLevel = std::clamp(_wtoi(sys::Setting(L"app", L"svcLevel", L"0").c_str()), 0, 3);
    g_theme = std::clamp(_wtoi(sys::Setting(L"app", L"theme", L"3").c_str()), 0, (int)IM_ARRAYSIZE(g_themes) - 1);
    Col::red = g_themes[g_theme].accent;
    Col::redD = Tint(0.44f);
    SetWindowIconFromLogo(g_hwnd, Col::red);

    // read the real state of everything (worker thread; cards show skeletons meanwhile)
    for (auto& t : g_general) DetectTweak(&t);
    for (auto& G : g_svc) for (auto& r : G.rows) DetectSvc(&r);
    for (auto& a : g_optApps) if (a.found) DetectOptApp(&a); else a.state = -2;
    for (auto& gm : g_games) DetectGame(&gm);
    for (auto& t : g_advanced) DetectTweak(&t);
    sys::Post([] {}, nullptr);
    {
        auto st = std::make_shared<int>(-2);
        sys::Post([st] { *st = sys::DefenderDetectOff(); }, [st] { g_def.state = *st; });
    }
    LoadStoreApps();
    LoadRestorePoints();
}

// ---------------------------------------------------------------- Prism driver
// Port of the React Bits <Prism/> JS loop: animationType "rotate", timeScale 0.5, height 3.5,
// baseWidth 5.5, scale 3.6, glow 1, saturation 1.5, cursor tilt (hoverStrength 2, inertia 0.05), 1.4 s intro.
static float g_pTime = 0, g_pIntro = 0, g_pYaw = 0, g_pPitch = 0, g_pRoll = 0;
static void PrismRot(float yaw, float pitch, float roll, float* m)
{
    float cy = cosf(yaw), sy = sinf(yaw), cx = cosf(pitch), sx = sinf(pitch), cz = cosf(roll), sz = sinf(roll);
    float r[9] = { cy * cz + sy * sx * sz, cx * sz, -sy * cz + cy * sx * sz,
                   -cy * sz + sy * sx * cz, cx * cz, sy * sz + cy * sx * cz,
                   sy * cx, -sx, cy * cx };
    memcpy(m, r, sizeof(r));
}
static void PrismMul(const float* a, const float* b, float* out)   // column-major 3x3
{
    for (int c = 0; c < 3; c++)
        for (int r = 0; r < 3; r++)
            out[c * 3 + r] = a[r] * b[c * 3] + a[3 + r] * b[c * 3 + 1] + a[6 + r] * b[c * 3 + 2];
}
void App_FillTunnel(TunnelCB& c, float w, float h)
{
    ImGuiIO& io = ImGui::GetIO();
    float dt = std::clamp(io.DeltaTime, 0.001f, 0.05f);
    const float timeScale = 0.5f, glow = 0.42f, scale = 3.6f, height = 3.5f, baseWidth = 5.5f;
    const float colorFreq = 1.f, saturation = 1.08f, hoverStrength = 2.f, inertia = 0.05f;
    g_pTime += dt;
    if (Now() > 0.9f) g_pIntro = std::min(1.f, g_pIntro + dt / 1.4f);   // lights up as the splash fades

    // cursor tilt (the whole window is the container)
    bool inside = io.MousePos.x >= 0 && io.MousePos.y >= 0 && io.MousePos.x <= w && io.MousePos.y <= h;
    float px = std::clamp(io.MousePos.x / std::max(1.f, w) * 2.f - 1.f, -1.f, 1.f);
    float py = std::clamp(io.MousePos.y / std::max(1.f, h) * 2.f - 1.f, -1.f, 1.f);
    float reach = 0.09f * hoverStrength;
    float follow = 1.f - powf(1.f - inertia, dt * 60.f);
    g_pYaw += ((inside ? -px * reach : 0.f) - g_pYaw) * follow;
    g_pPitch += ((inside ? py * reach : 0.f) - g_pPitch) * follow;
    g_pRoll += (0.f - g_pRoll) * (1.f - powf(0.9f, dt * 60.f));

    float tilt[9], spin[9], m[9];
    PrismRot(g_pYaw, g_pPitch, g_pRoll, tilt);
    float t = g_pTime * timeScale;
    float c0 = cosf(t), c1 = cosf(t + 33.f), c2 = cosf(t + 11.f);
    float sp[9] = { c0, 0, c2, 0, 1, 0, c1, 0, c0 };
    memcpy(spin, sp, sizeof(sp));
    PrismMul(tilt, spin, m);
    for (int k = 0; k < 3; k++) { c.ray0[k] = m[k]; c.ray1[k] = m[3 + k]; c.ray2[k] = m[6 + k]; }
    c.ray0[3] = c.ray1[3] = c.ray2[3] = 0;
    // AVX brand grade: the Prism spectrum is mapped toward premium emerald/teal
    float hue[3][4] = { { 0.20f, 0.45f, 0.25f, 0 }, { 0.28f, 0.90f, 0.55f, 0 }, { 0.12f, 0.55f, 0.38f, 0 } };
    memcpy(c.hue0, hue[0], 16); memcpy(c.hue1, hue[1], 16); memcpy(c.hue2, hue[2], 16);

    float ig = g_pIntro * g_pIntro * (3 - 2 * g_pIntro);
    float half = baseWidth * 0.5f;
    c.res[0] = w; c.res[1] = h;
    static float off = 0.f; off += (g_sideWLast * 0.5f - off) * (1.f - expf(-dt * 6.f));
    c.offset[0] = off; c.offset[1] = 0;        // centre the prism on the content area
    c.glow = glow * ig * ig; c.colorFreq = colorFreq; c.centerShift = height * 0.25f; c.invBaseHalf = 1.f / half;
    c.invHeight = 1.f / height; c.minAxis = std::min(half, height); c.pxScale = 1.f / (h * 0.1f * scale); c.time = g_pTime;
    c.noise = 0; c.saturation = saturation; c.useHue = 1; c.pad0 = 0;
}

void App_Frame()
{
    ImGuiIO& io = ImGui::GetIO();
    sys::PumpUI();
    PumpIcons();
    UpdateSys();
    {   // smooth theme crossfade
        float k = 1.f - expf(-std::min(io.DeltaTime, 0.1f) * 7.f);
        Col::red = Mix(Col::red, g_themes[g_theme].accent, k);
        Col::redD = Tint(0.44f);
    }
    int np = g_net.phase;
    if (np == 4 && g_netPrevPhase != 4 && g_netPrevPhase != 0)
        Notify(g_net.failed ? "Speed test failed - check your connection" : Fmt("Test complete: %.0f / %.0f Mbps", (float)g_net.down, (float)g_net.up), g_net.failed ? Col::red : Col::teal, I_GLOBE);
    g_netPrevPhase = np;

    ImVec2 ds = io.DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ds);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##root", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                    ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground);
    ImGui::PopStyleVar();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    float sideW = floorf(Spring(0xC0FFEE20u, g_sideCollapsed ? P(72) : P(236), 200.f, 23.f));
    g_sideWLast = sideW;
    DrawBackground(dl, ds, sideW);
    DrawSidebar(dl, sideW, ds.y);
    DrawHeader(dl, ImVec2(sideW, 0), ds);

    if (ImGui::IsMouseClicked(0) && !ImGui::IsAnyItemHovered() && ImGui::IsWindowHovered() && io.MousePos.y < P(52) && g_mKind == M_NONE)
        g_sig.wantDrag = true;

    // content with smooth (spring) scrolling
    const ImGuiID SCR = 0xC0FFEE30u;
    ImGui::SetCursorScreenPos(ImVec2(sideW, P(53)));
    if (g_resetScroll) { ImGui::SetNextWindowScroll(ImVec2(0, 0)); g_scrollTarget = 0; SpringSet(SCR, 0); g_resetScroll = false; }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, V(24, 18));
    ImGui::BeginChild("##content", ImVec2(ds.x - sideW, ds.y - P(53)), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    {
        float maxY = ImGui::GetScrollMaxY();
        ImVec2 wp = ImGui::GetWindowPos(), wsz = ImGui::GetWindowSize();
        bool barDrag = ImGui::IsMouseDown(0) && io.MouseClickedPos[0].x > wp.x + wsz.x - P(16) && io.MouseClickedPos[0].y > wp.y;
        if (barDrag) { g_scrollTarget = ImGui::GetScrollY(); SpringSet(SCR, g_scrollTarget); }
        else
        {
            if (g_mKind == M_NONE && io.MouseWheel != 0.f && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows)) g_scrollTarget -= io.MouseWheel * P(150);
            g_scrollTarget = std::clamp(g_scrollTarget, 0.f, std::max(0.f, maxY));
            float sy = Spring(SCR, g_scrollTarget, 170.f, 26.f);
            if (fabsf(sy - ImGui::GetScrollY()) > 0.25f) ImGui::SetScrollY(sy);
        }
    }
    g_pageAlpha = EaseOut((Now() - g_pageSwitch) / 0.2f);
    g_cardIdx = 0;
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::max(0.001f, g_pageAlpha));
    ImDrawList* cdl = ImGui::GetWindowDrawList();
    int vtxStart = cdl->VtxBuffer.Size;
    ImVec2 o = ImGui::GetCursorScreenPos() + ImVec2(0, (1.f - g_pageAlpha) * P(8) * g_pageDir);
    float W = ImGui::GetContentRegionAvail().x;
    switch (g_page)
    {
    case PG_HOME: PageHome(cdl, o, W); break;
    case PG_RESTORE: PageRestore(cdl, o, W); break;
    case PG_RESOURCES: PageResources(cdl, o, W); break;
    case PG_FIXES: PageFixes(cdl, o, W); break;
    case PG_GENERAL: PageGeneral(cdl, o, W); break;
    case PG_DEBLOAT: PageDebloat(cdl, o, W); break;
    case PG_NETWORK: PageNetwork(cdl, o, W); break;
    case PG_ADVANCED: PageAdvanced(cdl, o, W); break;
    case PG_SERVICES: PageServices(cdl, o, W); break;
    case PG_GAMES: PageGames(cdl, o, W); break;
    case PG_APPS: PageApps(cdl, o, W); break;
    case PG_BIOS: PageBios(cdl, o, W); break;
    }
    // page enter: subtle zoom from 98.5% around the visible centre
    float zs = 1.f;   // no page zoom - plain fade + short slide
    if (zs < 0.9999f)
    {
        ImVec2 wp = ImGui::GetWindowPos(), wsz = ImGui::GetWindowSize();
        ImVec2 cc = wp + wsz * 0.5f;
        for (int i = vtxStart; i < cdl->VtxBuffer.Size; i++) { ImDrawVert& v = cdl->VtxBuffer[i]; v.pos = cc + (v.pos - cc) * zs; }
    }
    ImGui::PopStyleVar();
    ImGui::EndChild();

    if (g_page == PG_SERVICES) ServicesLevelBar(sideW);
    ImGui::End();

    DrawModal();
    DrawToasts();
    DrawSplash();
}
