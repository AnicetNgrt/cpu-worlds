// The glow of lights brighter than white, laid over a finished picture as the page does it (cameraLight in game/page/finish.js).
// The drawing program uses it, so that a saved picture is what a player sees. Smoothed edges are not included.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
namespace page_glow {
inline void lay(const peri_glow::Grid& lights, uint8_t* rgb, int w, int h) {
    constexpr int pad = 4, levels = 5; constexpr float strength = .05f, highest = 800, share[levels] = {.34f, .26f, .19f, .13f, .08f};
    if (lights.empty()) return;
    struct Level { int w, h; std::vector<float> in, out; float* at(std::vector<float>& v, int x, int y) { return &v[3 * (size_t(y) * w + x)]; } } l[levels];
    for (int k = 0, a = (w + 7) / 8, b = (h + 7) / 8; k < levels; ++k, a = (a + 1) / 2, b = (b + 1) / 2) l[k].w = a + 2 * pad, l[k].h = b + 2 * pad, l[k].in.assign(3 * size_t(l[k].w) * l[k].h, 0), l[k].out = l[k].in;
    // Each cell's light, spread around its own middle.
    for (int cy = 0; cy < l[0].h - 2 * pad; ++cy) for (int cx = 0; cx < l[0].w - 2 * pad; ++cx) {
        const auto& s = lights.at(cx, cy); const double y = s.light(); if (!(y > 0)) continue;
        const double u = s.u / y, v = s.v / y, c[3] = {s.r, s.g, s.b}, X[3] = {.5 * (1 - u) * (1 - u), .75 - (u - .5) * (u - .5), .5 * u * u}, Y[3] = {.5 * (1 - v) * (1 - v), .75 - (v - .5) * (v - .5), .5 * v * v};
        for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i) for (int k = 0; k < 3; ++k) l[0].at(l[0].in, cx + pad + i - 1, cy + pad + j - 1)[k] += float(X[i] * Y[j] * c[k]);
    }
    {   // Very bright places add less and less.
        auto& f = l[0]; auto was = f.in; auto light = [&](int x, int y) { const float* q = f.at(was, x, y); return .2126f * q[0] + .7152f * q[1] + .0722f * q[2]; };
        for (int y = 2; y < f.h - 2; ++y) for (int x = 2; x < f.w - 2; ++x) if (light(x, y) > 0) { float sum = 0; for (int j = -2; j <= 2; ++j) for (int i = -2; i <= 2; ++i) sum += light(x + i, y + j);
            for (int k = 0; k < 3; ++k) f.at(f.in, x, y)[k] *= highest / (highest + sum); }
    }
    for (int k = 1; k < levels; ++k) for (int y = 0; y < l[k - 1].h; ++y) for (int x = 0; x < l[k - 1].w; ++x) {
        const float v = (y - pad + .5f) / 2 - .5f + pad, u = (x - pad + .5f) / 2 - .5f + pad; const int j = int(std::floor(v)), i = int(std::floor(u)); const float t = v - j, s = u - i; const float* q = l[k - 1].at(l[k - 1].in, x, y);
        for (int m = 0; m < 4; ++m) { const int a = i + (m & 1), b = j + (m >> 1); if (a < 0 || b < 0 || a >= l[k].w || b >= l[k].h) continue; for (int c = 0; c < 3; ++c) l[k].at(l[k].in, a, b)[c] += (m & 1 ? s : 1 - s) * (m & 2 ? t : 1 - t) * q[c]; }
    }
    float area = 64; const float bell[5] = {1, 4, 6, 4, 1};
    for (int k = 0; k < levels; ++k, area *= 4) { auto& f = l[k]; auto mid = f.out;
        for (int y = 0; y < f.h; ++y) for (int x = 2; x < f.w - 2; ++x) for (int i = -2; i <= 2; ++i) for (int c = 0; c < 3; ++c) f.at(mid, x, y)[c] += bell[i + 2] * f.at(f.in, x + i, y)[c];
        for (int y = 2; y < f.h - 2; ++y) for (int x = 0; x < f.w; ++x) for (int i = -2; i <= 2; ++i) for (int c = 0; c < 3; ++c) f.at(f.out, x, y)[c] += strength * share[k] / area / 256 * bell[i + 2] * f.at(mid, x, y + i)[c];
    }
    // Read every level as a smooth surface at the pixel and add the sum in display light, as a screen does.
    auto spline = [](float t, float* q) { q[0] = (1 - t) * (1 - t) * (1 - t) / 6; q[1] = (3 * t * t * t - 6 * t * t + 4) / 6; q[2] = (-3 * t * t * t + 3 * t * t + 3 * t + 1) / 6; q[3] = t * t * t / 6; };
    auto shown = [](float x) { x = -std::expm1(-x); return x > .0031308f ? 1.055f * std::pow(x, 1 / 2.4f) - .055f : 12.92f * x; };
    #pragma omp parallel for
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        float sum[3]{}, cell = 8;
        for (int k = 0; k < levels; ++k, cell *= 2) { const float u = (x + .5f) / cell - .5f + pad, v = (y + .5f) / cell - .5f + pad; const int i = int(u), j = int(v); float a[4], b[4]; spline(u - i, a); spline(v - j, b);
            for (int m = 0; m < 4; ++m) for (int n = 0; n < 4; ++n) { const float* q = l[k].at(l[k].out, std::min(i + n - 1, l[k].w - 1), std::min(j + m - 1, l[k].h - 1)); for (int c = 0; c < 3; ++c) sum[c] += a[n] * b[m] * q[c]; } }
        uint8_t* p = rgb + 3 * (size_t(y) * w + x);
        for (int c = 0; c < 3; ++c) if (sum[c] > 0) p[c] = uint8_t(255.5f - (1 - shown(sum[c])) * (255 - p[c]));
    }
}
}
