
// ============================================================================
//  Snake.io  -  part01: core math, colour, random, framebuffer
//  Single-file C++17 + pure Win32/GDI.  No third-party libraries.
// ============================================================================
#ifndef SNAKE_PART01_H
#define SNAKE_PART01_H

#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>
#include <deque>
#include <algorithm>

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int32_t  i32;

// ---------------------------------------------------------------- math
static const float PI = 3.14159265358979f;

static inline float clampf(float v, float a, float b){ return v < a ? a : (v > b ? b : v); }
static inline int   clampi(int v, int a, int b){ return v < a ? a : (v > b ? b : v); }
static inline float lerpf(float a, float b, float t){ return a + (b - a) * t; }
static inline float sqr(float v){ return v * v; }
static inline float sgnf(float v){ return v < 0 ? -1.0f : (v > 0 ? 1.0f : 0.0f); }

// Shortest signed angle from a to b, in (-PI, PI].
static inline float angleDiff(float a, float b){
    float d = b - a;
    while (d >  PI) d -= 2.0f * PI;
    while (d < -PI) d += 2.0f * PI;
    return d;
}

// ---------------------------------------------------------------- random
static u32 g_rngState = 0x12345678u;
static inline u32 rndU32(){
    // xorshift32 - fast and good enough for gameplay, no <random> bloat
    u32 x = g_rngState;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    g_rngState = x;
    return x;
}
static inline float rndf(){ return (float)(rndU32() >> 8) / 16777216.0f; }
static inline float rndf(float a, float b){ return a + (b - a) * rndf(); }
static inline int   rndi(int a, int b){ return a + (int)(rndU32() % (u32)(b - a + 1)); }

// ------------------------------------------------------- cosmetic random
// A SECOND, independent stream for anything purely visual.  Particle jitter and
// camera noise must never advance g_rngState: the regression scenarios draw
// from that stream, so a cosmetic change would silently shift every later
// random pick and break reproducibility.
static u32 g_fxRngState = 0x9E3779B9u;
static inline u32 fxRndU32(){
    u32 x = g_fxRngState;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    g_fxRngState = x;
    return x;
}
static inline float rndfFx(){ return (float)(fxRndU32() >> 8) / 16777216.0f; }
static inline float rndfFx(float a, float b){ return a + (b - a) * rndfFx(); }
static inline int   rndiFx(int a, int b){ return a + (int)(fxRndU32() % (u32)(b - a + 1)); }

// ---------------------------------------------------------------- colour
static inline u32 rgb(int r, int g, int b){ return 0xFF000000u | ((u32)(r & 255) << 16) | ((u32)(g & 255) << 8) | (u32)(b & 255); }
static inline int cr(u32 c){ return (int)((c >> 16) & 255); }
static inline int cg(u32 c){ return (int)((c >> 8) & 255); }
static inline int cb(u32 c){ return (int)(c & 255); }

// Linear blend between two colours, t in [0,1].
static inline u32 mixCol(u32 a, u32 b, float t){
    t = clampf(t, 0.0f, 1.0f);
    return rgb((int)lerpf((float)cr(a), (float)cr(b), t),
               (int)lerpf((float)cg(a), (float)cg(b), t),
               (int)lerpf((float)cb(a), (float)cb(b), t));
}
// Scale brightness, keeping alpha.
static inline u32 shade(u32 c, float f){
    return rgb((int)clampf(cr(c) * f, 0, 255), (int)clampf(cg(c) * f, 0, 255), (int)clampf(cb(c) * f, 0, 255));
}
// hsv helper for skin palettes and glowing food
static inline u32 hsv(float h, float s, float v){
    h = h - floorf(h);
    float i = floorf(h * 6.0f), f = h * 6.0f - i;
    float p = v * (1.0f - s), q = v * (1.0f - f * s), t = v * (1.0f - (1.0f - f) * s);
    float r = 0, g = 0, b = 0;
    switch ((int)i % 6){
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }
    return rgb((int)(r * 255), (int)(g * 255), (int)(b * 255));
}

// ---------------------------------------------------------------- framebuffer
// The game renders into this off-screen surface and it is stretched into the
// window, so the whole look is resolution independent.
//
// VW/VH are the LOGICAL design space: every layout constant in the renderer is
// tuned against 1280x720, so they stay fixed.  RW/RH are the actual framebuffer
// dimensions, which is the logical size times g_renderScale.  Drawing code
// works in logical units and the framebuffer helpers multiply by g_renderScale
// on the way in, which is what makes a 1080p internal render possible without
// re-tuning a single layout number.
static const int VW = 1280;
static const int VH = 720;

// 1 = 1280x720 (fast), 2 = 2560x1440 (sharp).  Set from the settings screen.
static int   g_renderScale = 1;
static int   RW = VW;
static int   RH = VH;
static float g_rs = 1.0f;      // same as g_renderScale, as a float

static void setRenderScale(int s){
    if (s < 1) s = 1;
    if (s > 2) s = 2;
    if (s == g_renderScale) return;
    g_renderScale = s;
    g_rs = (float)s;
    RW = VW * s;
    RH = VH * s;
}

// Declared before FB so FB::alloc can resize the bloom buffer alongside the
// framebuffer; both must track the render scale together.
static void bloomAlloc();

struct FB {
    std::vector<u32> px;
    void alloc(){ px.assign((size_t)RW * RH, 0xFF000000u); bloomAlloc(); }
    // Logical -> framebuffer pixel.  Everything below funnels through these so
    // only they need to know about the scale factor.
    inline int sx(int x) const { return x * g_renderScale; }
    inline int sy(int y) const { return y * g_renderScale; }
    inline void put(int x, int y, u32 c){
        if (g_renderScale == 1){
            if ((unsigned)x < (unsigned)VW && (unsigned)y < (unsigned)VH) px[(size_t)y * VW + x] = c;
            return;
        }
        int rx = sx(x), ry = sy(y);
        if ((unsigned)rx >= (unsigned)RW || (unsigned)ry >= (unsigned)RH) return;
        u32* row = &px[(size_t)ry * RW];
        for (int j = 0; j < g_renderScale; j++){
            u32* r = row + (size_t)j * RW;
            for (int i = 0; i < g_renderScale; i++) r[rx + i] = c;
        }
    }
    // Read a logical pixel (top-left of its block); used by the bmp writer and
    // the flicker audit, which both want logical-space sampling.
    inline u32 get(int x, int y) const {
        if ((unsigned)x < (unsigned)VW && (unsigned)y < (unsigned)VH)
            return px[(size_t)sy(y) * RW + sx(x)];
        return 0;
    }
    void clear(u32 c){
        for (size_t i = 0; i < px.size(); i++) px[i] = c;
    }
    // alpha 0..1
    inline void blendPx(int x, int y, u32 c, float a){
        u32* d = &px[(size_t)y * RW + x];
        if (a >= 1.0f){ *d = c; return; }
        int r = (int)(cr(*d) + (cr(c) - cr(*d)) * a);
        int g = (int)(cg(*d) + (cg(c) - cg(*d)) * a);
        int b = (int)(cb(*d) + (cb(c) - cb(*d)) * a);
        *d = 0xFF000000u | ((u32)clampi(r,0,255) << 16) | ((u32)clampi(g,0,255) << 8) | (u32)clampi(b,0,255);
    }
    inline void blend(int x, int y, u32 c, float a){
        if (a <= 0.0f) return;
        if (g_renderScale == 1){
            if ((unsigned)x >= (unsigned)VW || (unsigned)y >= (unsigned)VH) return;
            blendPx(x, y, c, a);
            return;
        }
        int rx = sx(x), ry = sy(y);
        if ((unsigned)rx >= (unsigned)RW || (unsigned)ry >= (unsigned)RH) return;
        for (int j = 0; j < g_renderScale; j++){
            for (int i = 0; i < g_renderScale; i++) blendPx(rx + i, ry + j, c, a);
        }
    }
    void rect(int x0, int y0, int x1, int y1, u32 c){
        x0 = clampi(x0, 0, VW); x1 = clampi(x1, 0, VW);
        y0 = clampi(y0, 0, VH); y1 = clampi(y1, 0, VH);
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++) put(x, y, c);
    }
    void rectBlend(int x0, int y0, int x1, int y1, u32 c, float a){
        if (a <= 0.0f) return;
        x0 = clampi(x0, 0, VW); x1 = clampi(x1, 0, VW);
        y0 = clampi(y0, 0, VH); y1 = clampi(y1, 0, VH);
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++) blend(x, y, c, a);
    }
    void vgrad(int x0, int y0, int x1, int y1, u32 top, u32 bot){
        y0 = clampi(y0, 0, VH); y1 = clampi(y1, 0, VH);
        int h = (y1 - y0); if (h <= 0) return;
        for (int y = y0; y < y1; y++){
            float t = (float)(y - y0) / (float)h;
            u32 c = mixCol(top, bot, t);
            int a = clampi(x0, 0, VW), b = clampi(x1, 0, VW);
            for (int x = a; x < b; x++) put(x, y, c);
        }
    }
    // Anti-aliased filled circle.  The hot path for snakes and food.
    // Works in LOGICAL units: the coverage test runs against the scaled centre
    // and radius so a scale-2 framebuffer gets genuinely smoother edges rather
    // than a blocky upscale of the 720p image.
    void circle(float cxf, float cyf, float r, u32 c, float a = 1.0f){
        if (r <= 0.0f) return;
        int x0 = (int)clampi((int)floorf(cxf - r - 1), 0, VW);
        int x1 = (int)clampi((int)ceilf(cxf + r + 1), 0, VW);
        int y0 = (int)clampi((int)floorf(cyf - r - 1), 0, VH);
        int y1 = (int)clampi((int)ceilf(cyf + r + 1), 0, VH);
        if (x1 <= x0 || y1 <= y0) return;
        if (g_renderScale == 1){
            for (int y = y0; y < y1; y++){
                float dy = (float)y + 0.5f - cyf;
                for (int x = x0; x < x1; x++){
                    float dx = (float)x + 0.5f - cxf;
                    float d2 = dx * dx + dy * dy;
                    if (d2 > (r + 1.0f) * (r + 1.0f)) continue;
                    float cov = clampf(r + 0.5f - sqrtf(d2), 0.0f, 1.0f);
                    if (cov > 0.0f) blendPx(x, y, c, cov * a);
                }
            }
            return;
        }
        // Supersampled: evaluate coverage per real pixel, in logical space.
        float rx = cxf * g_rs, ry = cyf * g_rs, rr = r * g_rs;
        int px0 = x0 * g_renderScale, px1 = x1 * g_renderScale;
        int py0 = y0 * g_renderScale, py1 = y1 * g_renderScale;
        for (int y = py0; y < py1; y++){
            float dy = (float)y + 0.5f - ry;
            for (int x = px0; x < px1; x++){
                float dx = (float)x + 0.5f - rx;
                float d2 = dx * dx + dy * dy;
                if (d2 > (rr + 1.0f) * (rr + 1.0f)) continue;
                float cov = clampf(rr + 0.5f - sqrtf(d2), 0.0f, 1.0f);
                if (cov > 0.0f) blendPx(x, y, c, cov * a);
            }
        }
    }
    // Soft glow, used for boosts and glowing food.  Cheap: a few expanding rings.
    void glow(float cxf, float cyf, float r, u32 c, float a){
        if (r <= 0.0f || a <= 0.0f) return;
        int steps = 6;
        for (int i = steps; i >= 1; i--){
            float t = (float)i / (float)steps;
            circle(cxf, cyf, r * (0.45f + 0.55f * t), c, a * (1.0f - t) * 0.55f);
        }
        circle(cxf, cyf, r * 0.45f, mixCol(c, 0xFFFFFFFFu, 0.45f), a * 0.9f);
    }
    void line(float x0f, float y0f, float x1f, float y1f, float w, u32 c, float a = 1.0f){
        float dx = x1f - x0f, dy = y1f - y0f;
        float len = sqrtf(dx * dx + dy * dy);
        int steps = (int)(len * 0.7f) + 1;
        for (int i = 0; i <= steps; i++){
            float t = (float)i / (float)steps;
            circle(lerpf(x0f, x1f, t), lerpf(y0f, y1f, t), w * 0.5f, c, a);
        }
    }
    // Large soft radial pool, for backdrop haze.  glow() stacks only six rings
    // and reads as a hard-edged disc once the radius is in the hundreds of
    // pixels, so this evaluates a real falloff per pixel instead.  Only used on
    // menu screens where the cost is irrelevant.
    void softPool(float cxf, float cyf, float r, u32 c, float a){
        if (r <= 0.0f || a <= 0.0f) return;
        int x0 = (int)clampi((int)(cxf - r), 0, VW);
        int x1 = (int)clampi((int)(cxf + r) + 1, 0, VW);
        int y0 = (int)clampi((int)(cyf - r), 0, VH);
        int y1 = (int)clampi((int)(cyf + r) + 1, 0, VH);
        float inv = 1.0f / r;
        for (int y = y0; y < y1; y++){
            float dy = ((float)y + 0.5f - cyf) * inv;
            for (int x = x0; x < x1; x++){
                float dx = ((float)x + 0.5f - cxf) * inv;
                float d2 = dx * dx + dy * dy;
                if (d2 >= 1.0f) continue;
                float k = 1.0f - d2;
                blend(x, y, c, a * k * k);   // squared falloff, no hard rim
            }
        }
    }
    void ring(float cxf, float cyf, float r, float w, u32 c, float a = 1.0f){
        int steps = (int)(r * 6.0f) + 8;
        for (int i = 0; i < steps; i++){
            float th = (float)i / (float)steps * 2.0f * PI;
            circle(cxf + cosf(th) * r, cyf + sinf(th) * r, w * 0.5f, c, a);
        }
    }
    // Vertical gradient with per-row alpha, so a panel can fade out downwards
    // instead of ending on a hard edge.  alphaT/alphaB are the row alpha at the
    // top and bottom of the span.
    void vgradA(int x0, int y0, int x1, int y1, u32 top, u32 bot, float alphaT, float alphaB){
        y0 = clampi(y0, 0, VH); y1 = clampi(y1, 0, VH);
        int h = y1 - y0; if (h <= 0) return;
        for (int y = y0; y < y1; y++){
            float t = (float)(y - y0) / (float)h;
            u32 c = mixCol(top, bot, t);
            float a = lerpf(alphaT, alphaB, t);
            if (a <= 0.0f) continue;
            int lo = clampi(x0, 0, VW), hi = clampi(x1, 0, VW);
            for (int x = lo; x < hi; x++) blend(x, y, c, a);
        }
    }
    // Rounded rectangle, used for buttons and the settings panel.  Corners are
    // cut with the same coverage test as circle() so they antialias.
    void roundRect(int x0, int y0, int x1, int y1, int r, u32 c, float a){
        if (a <= 0.0f) return;
        if (r <= 0) { rectBlend(x0, y0, x1, y1, c, a); return; }
        x0 = clampi(x0, 0, VW); x1 = clampi(x1, 0, VW);
        y0 = clampi(y0, 0, VH); y1 = clampi(y1, 0, VH);
        if (x1 <= x0 || y1 <= y0) return;
        float rf = (float)r;
        if (rf * 2.0f > (float)(x1 - x0)) rf = (float)(x1 - x0) * 0.5f;
        if (rf * 2.0f > (float)(y1 - y0)) rf = (float)(y1 - y0) * 0.5f;
        for (int y = y0; y < y1; y++){
            for (int x = x0; x < x1; x++){
                float cx = (float)x + 0.5f, cy = (float)y + 0.5f;
                float qx = 0.0f, qy = 0.0f;
                if (cx < (float)x0 + rf)      qx = (float)x0 + rf - cx;
                else if (cx > (float)x1 - rf) qx = cx - ((float)x1 - rf);
                if (cy < (float)y0 + rf)      qy = (float)y0 + rf - cy;
                else if (cy > (float)y1 - rf) qy = cy - ((float)y1 - rf);
                if (qx <= 0.0f || qy <= 0.0f){ blend(x, y, c, a); continue; }
                float d = sqrtf(qx * qx + qy * qy);
                float cov = clampf(rf + 0.5f - d, 0.0f, 1.0f);
                if (cov > 0.0f) blend(x, y, c, cov * a);
            }
        }
    }
    // 1px rounded outline.
    void roundLine(int x0, int y0, int x1, int y1, int r, u32 c, float a){
        roundRect(x0, y0, x1, y0 + 1, r, c, a);
        roundRect(x0, y1 - 1, x1, y1, r, c, a);
        roundRect(x0, y0 + 1, x0 + 1, y1 - 1, r, c, a);
        roundRect(x1 - 1, y0 + 1, x1, y1 - 1, r, c, a);
    }
};
static FB g_fb;

// ---------------------------------------------------------------- bloom
// Additive light accumulation.  Bright things (food, boosted snakes, the wall,
// kill flashes) write their colour here instead of only onto the framebuffer;
// postBlit then smears it outwards and adds it back, which is what turns flat
// dots into a lit scene.
static std::vector<u32> g_bloom;
static int   g_bloomDiv  = 4;      // accumulation resolution divisor
static int   g_bloomW    = 0, g_bloomH = 0;
static float g_bloomAmt  = 1.0f;   // master strength, 0 disables the whole pass

static void bloomAlloc(){
    g_bloomW = RW / g_bloomDiv;
    g_bloomH = RH / g_bloomDiv;
    if (g_bloomW < 1) g_bloomW = 1;
    if (g_bloomH < 1) g_bloomH = 1;
    g_bloom.assign((size_t)g_bloomW * g_bloomH, 0u);
}

static inline void bloomClear(){
    if (!g_bloom.empty()) memset(g_bloom.data(), 0, g_bloom.size() * sizeof(u32));
}

// Add light at a LOGICAL position.  Accumulates with saturation so overlapping
// sources build towards white instead of wrapping around.
static void bloomAdd(float lx, float ly, float lr, u32 c, float a){
    if (g_bloom.empty() || a <= 0.0f || lr <= 0.0f) return;
    float inv = 1.0f / (float)g_bloomDiv;
    float bx = lx * g_rs * inv, by = ly * g_rs * inv, br = lr * g_rs * inv;
    int x0 = (int)floorf(bx - br), x1 = (int)ceilf(bx + br) + 1;
    int y0 = (int)floorf(by - br), y1 = (int)ceilf(by + br) + 1;
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
    if (x1 > g_bloomW) x1 = g_bloomW; if (y1 > g_bloomH) y1 = g_bloomH;
    if (x1 <= x0 || y1 <= y0) return;
    float invr = 1.0f / br;
    int cr8 = (int)cr(c), cg8 = (int)cg(c), cb8 = (int)cb(c);
    for (int y = y0; y < y1; y++){
        float dy = ((float)y + 0.5f - by) * invr;
        u32* row = &g_bloom[(size_t)y * g_bloomW];
        for (int x = x0; x < x1; x++){
            float dx = ((float)x + 0.5f - bx) * invr;
            float d2 = dx * dx + dy * dy;
            if (d2 >= 1.0f) continue;
            // smooth falloff, brightest at the centre
            float f = (1.0f - d2);
            f = f * f * a * 255.0f;
            u32* d = &row[x];
            int nr = (int)(*d & 0xFF)         + (int)(cr8 * f / 255.0f);
            int ng = (int)((*d >> 8) & 0xFF)  + (int)(cg8 * f / 255.0f);
            int nb = (int)((*d >> 16) & 0xFF) + (int)(cb8 * f / 255.0f);
            if (nr > 255) nr = 255; if (ng > 255) ng = 255; if (nb > 255) nb = 255;
            *d = (u32)nr | ((u32)ng << 8) | ((u32)nb << 16);
        }
    }
}

// Sum a region of the bloom buffer onto the framebuffer at FULL resolution.
// A cheap separable box blur, run twice, gives a wide soft halo without the
// cost of a real gaussian.
static void bloomApply(float amt){
    if (g_bloom.empty() || amt <= 0.0f) return;
    static std::vector<u32> tmp;
    tmp.resize(g_bloom.size());

    // A box blur of radius k leaves a ramp k wide; the source blobs are already
    // smooth, so the kernel has to be wide enough to actually dissolve their
    // falloff.  Three passes: two narrow (crisp core for gameplay lights) and
    // one wide (the soft outer haze that makes big menu glows read as light
    // rather than as concentric rings).
    const int k  = 3;
    const int k2 = 11;

    // horizontal pass -> tmp
    for (int y = 0; y < g_bloomH; y++){
        u32* src = &g_bloom[(size_t)y * g_bloomW];
        u32* dst = &tmp[(size_t)y * g_bloomW];
        for (int x = 0; x < g_bloomW; x++){
            int r = 0, g = 0, b = 0, n = 0;
            int a0 = x - k; if (a0 < 0) a0 = 0;
            int a1 = x + k; if (a1 >= g_bloomW) a1 = g_bloomW - 1;
            for (int i = a0; i <= a1; i++){
                u32 s = src[i];
                r += (int)(s & 0xFF); g += (int)((s >> 8) & 0xFF); b += (int)((s >> 16) & 0xFF);
                n++;
            }
            dst[x] = (u32)(r / n) | ((u32)(g / n) << 8) | ((u32)(b / n) << 16);
        }
    }
    // vertical pass, straight onto the framebuffer with additive blending.
    // Two reads per output: the narrow column (crisp) and the wide column
    // (haze), mixed so the core keeps its punch while the skirt goes smooth.
    for (int y = 0; y < g_bloomH; y++){
        int a0 = y - k; if (a0 < 0) a0 = 0;
        int a1 = y + k; if (a1 >= g_bloomH) a1 = g_bloomH - 1;
        int n = a1 - a0 + 1;
        int w0 = y - k2; if (w0 < 0) w0 = 0;
        int w1 = y + k2; if (w1 >= g_bloomH) w1 = g_bloomH - 1;
        int wn = w1 - w0 + 1;
        // The bloom buffer is at reduced resolution; map this row onto the
        // matching span of real pixels.
        int py0 = y * g_bloomDiv, py1 = py0 + g_bloomDiv;
        if (py0 >= RH) break;
        if (py1 > RH) py1 = RH;
        for (int x = 0; x < g_bloomW; x++){
            int r = 0, g = 0, b = 0;
            for (int i = a0; i <= a1; i++){
                u32 s = tmp[(size_t)i * g_bloomW + x];
                r += (int)(s & 0xFF); g += (int)((s >> 8) & 0xFF); b += (int)((s >> 16) & 0xFF);
            }
            int r2 = 0, g2 = 0, b2 = 0;
            for (int i = w0; i <= w1; i++){
                u32 s = tmp[(size_t)i * g_bloomW + x];
                r2 += (int)(s & 0xFF); g2 += (int)((s >> 8) & 0xFF); b2 += (int)((s >> 16) & 0xFF);
            }
            // 55% tight core, 45% wide skirt: the mix is what removes the
            // concentric stepping without washing the source out.
            r = (int)((r / (float)n * 0.55f + r2 / (float)wn * 0.45f) * amt);
            g = (int)((g / (float)n * 0.55f + g2 / (float)wn * 0.45f) * amt);
            b = (int)((b / (float)n * 0.55f + b2 / (float)wn * 0.45f) * amt);
            if (r == 0 && g == 0 && b == 0) continue;
            int px0 = x * g_bloomDiv, px1 = px0 + g_bloomDiv;
            if (px0 >= RW) break;
            if (px1 > RW) px1 = RW;
            for (int py = py0; py < py1; py++){
                u32* row = &g_fb.px[(size_t)py * RW];
                for (int pxx = px0; pxx < px1; pxx++){
                    u32 d = row[pxx];
                    int nr = (int)(d & 0xFF) + r;
                    int ng = (int)((d >> 8) & 0xFF) + g;
                    int nb = (int)((d >> 16) & 0xFF) + b;
                    if (nr > 255) nr = 255; if (ng > 255) ng = 255; if (nb > 255) nb = 255;
                    row[pxx] = 0xFF000000u | ((u32)nb << 16) | ((u32)ng << 8) | (u32)nr;
                }
            }
        }
    }
}

// Vignette.  Applied to the finished frame so the corners fall away and the
// eye is pulled toward the middle of the arena.
static void postVignette(){
    float invW = 1.0f / (float)RW, invH = 1.0f / (float)RH;
    for (int y = 0; y < RH; y++){
        float ny = ((float)y + 0.5f) * invH * 2.0f - 1.0f;
        u32* row = &g_fb.px[(size_t)y * RW];
        for (int x = 0; x < RW; x++){
            float nx = ((float)x + 0.5f) * invW * 2.0f - 1.0f;
            float d = sqrtf(nx * nx + ny * ny) * 0.72f;
            if (d <= 0.55f) continue;
            float t = (d - 0.55f) / 0.45f;
            if (t > 1.0f) t = 1.0f;
            float k = 1.0f - t * t * 0.55f;
            u32 s = row[x];
            int r = (int)((s & 0xFF) * k);
            int g = (int)(((s >> 8) & 0xFF) * k);
            int b = (int)(((s >> 16) & 0xFF) * k);
            row[x] = 0xFF000000u | ((u32)b << 16) | ((u32)g << 8) | (u32)r;
        }
    }
}

#endif
