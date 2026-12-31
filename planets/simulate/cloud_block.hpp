// Clouds in depth for any planet: towers, anvils, falling snow and rain, from the equations of motion. Nothing draws them.
// A planet gives its Sky and the air to start with. Aurelia: gas_clouds.cpp, rules/aurelia.md. Small heaps of Pelagos: heaps.cpp, rules/pelagos.md.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "../state/air.hpp"
#include "fft.hpp"
namespace cw {
using std::vector;
// What a planet's air is made of. Everything else in this file is the same for all planets.
struct Sky {
  Planet planet;
  double g, gas, cp;             // m/s2, J/kg/K, J/kg/K
  double spin, turn;             // 1/s, of the planet; and twice that times the sine of the latitude
  double zero;                   // Pa at height 0
  double bottom, height;         // m, floor of the block and how high it is
  double (*temperature)(double);  // K at ln(pressure / 1 bar), the resting air
  double wet, water, latent;     // damp air at the floor (kg/kg), weight of water vapour against the air, J/kg
  double floor_pull;             // 1/s, how fast the floor brings its own warmth and damp back
  double cooling, cooling_from;  // K/s lost to space, above this height
  bool ammonia;                  // ammonia and hydrosulphide are there too
  // A floor of land or sea under slow air. Left out where there is none.
  double rub = 0, warm = 0;        // share of the wind at the floor that trades momentum, warmth and damp with it; K, how much warmer it is than the resting air
  double sink = 0, sink_full = 1;  // m/s, how fast the wide air sinks, and the height from which on it does so
  double rain_from = 3e-4;         // kg/kg, cloud water that starts to fall
  double glow = 0;                 // W/m2 that the top of a thick cloud loses to the sky as heat; a third of it reaches the cloud's floor from below. This keeps sheets of cloud turning over
  double along = 0;                // m/s, the block rides along x with the wind at this speed, so the grid does not draw lines into what stands still in the air
  // Drops that are counted. Rain uses them up, few drops grow large and rain more, so a sheet can rain itself open. 0: rain by rain_from alone.
  double drops = 0, spray = 0;     // per cm3, what the air brings; per cm3 and m/s, what the sea gives back
  double sun = 0;                  // W/m2 that a thick cloud keeps of the light of noon
  double ahead = 0;                // K/s, how fast the sea under the block grows warmer on its way with the wind
};

enum { U, V, W, HEAT, VAPOUR, CLOUD, SNOW, NH3, NH4SH, NV, COUNT = NH3 };  // COUNT: drops per cm3, where they are counted

// A block of air in three dimensions: how clouds rise, spread, rain and dry up. Anelastic: sound is left out, so steps follow the wind.
// Sides are joined left to right and front to back.
struct CloudBlock {
  int kinds; int64_t n, m, line, sheet; int face = 2, level; uint32_t x0, y0; double dx, dz, shear; Sky sky; float heavy; Fft fft; double clock = 0;
  vector<float> now[NV], old[NV], push[NV], pressure;
  vector<double> T0, th0, p0, rho, rhow, pi, wind;  // the resting air at the middle of a layer; rhow at its floor
  static constexpr int H = 3;
  CloudBlock(const Sky& sky_, int64_t n_, int64_t m_, int level_, uint32_t x_, uint32_t y_, double shear_) : kinds(sky_.ammonia ? NV : sky_.drops > 0 ? COUNT + 1 : NH3), n(n_), m(m_), line(n + 2 * H), sheet(line * (n + 2 * H)), level(level_), x0(x_), y0(y_), dx(RADIUS[sky_.planet] * M_PI / 2 / double(256 << level)), dz(sky_.height / double(m_)), shear(shear_), sky(sky_), heavy(float(1 - 1 / sky_.water)), fft(int(n_)), T0(m), th0(m), p0(m), rho(m), rhow(m + 1), pi(m), wind(m) {
    // Pressure of the resting air from the weight above, in steps of a thousandth of the block.
    const double fine = sky.height / 40000, k0 = sky.gas / sky.cp; double lp = std::log(sky.zero / 1e5), z = 0; auto fall = [&] { return fine * sky.g / (sky.gas * sky.temperature(lp)); };
    while (z > sky.bottom) lp += fall(), z -= fine;
    for (int64_t k = 0; k <= m; k++) {
      const double zf = sky.bottom + double(k) * dz; while (z < zf) lp -= fall(), z += fine;
      rhow[k] = std::exp(lp) * 1e5 / (sky.gas * sky.temperature(lp)); if (k == m) break;
      while (z < zf + dz / 2) lp -= fall(), z += fine;
      p0[k] = std::exp(lp) * 1e5; T0[k] = sky.temperature(lp); rho[k] = p0[k] / (sky.gas * T0[k]); pi[k] = std::pow(p0[k] / 1e5, k0); th0[k] = T0[k] / pi[k];
    }
    size_t all = size_t((m + 2 * H) * sheet); for (int v = 0; v < kinds; v++) now[v].assign(all, 0), old[v].assign(all, 0), push[v].assign(all, 0);
    pressure.assign(size_t(m * n * n), 0);
  }
  double height(int64_t k) const { return sky.bottom + (double(k) + 0.5) * dz; }
  int64_t at(int64_t i, int64_t j, int64_t k) const { return (k + H) * sheet + (j + H) * line + i + H; }
  // Shares by weight at which water and ammonia start to condense.
  static float limit(float e, double p, float ratio) { return ratio * e / std::max(float(p) - e, 0.2f * float(p)); }
  float saturated(int64_t k, double T) const { float t = float(T), c = t - 273.15f; float e = t > 273.16f ? 611.21f * std::exp((18.678f - c / 234.5f) * (c / (257.14f + c))) : 611.15f * std::exp((23.036f - c / 333.7f) * (c / std::max(279.82f + c, 5.f))); return limit(e, p0[k], float(sky.water)); }
  float frost(int64_t k, double T) const { float t = float(T); return limit(1e5f * std::exp(10.53f - 2161 / t - 86596 / (t * t)), p0[k], 7.02f); }
  template <class F> void each(F f) {
#pragma omp parallel for collapse(2) schedule(dynamic, 16)
    for (int64_t k = 0; k < m; k++) for (int64_t j = 0; j < n; j++) { int64_t a = at(0, j, k);
#pragma omp simd
      for (int64_t i = 0; i < n; i++) f(i, j, k, a + i); }
  }
  void borders(vector<float>& f, bool upward) {
#pragma omp parallel for schedule(dynamic, 4)
    for (int64_t k = 0; k < m; k++) {
      float* s = &f[(k + H) * sheet];
      for (int64_t j = H; j < n + H; j++) for (int h = 0; h < H; h++) s[j * line + h] = s[j * line + n + h], s[j * line + n + H + h] = s[j * line + H + h];
      for (int h = 0; h < H; h++) std::copy_n(s + (n + h) * line, line, s + h * line), std::copy_n(s + (H + h) * line, line, s + (n + H + h) * line);
    }
    for (int h = 0; h < H; h++) {  // closed floor and lid
      if (upward) { std::fill_n(&f[h * sheet], sheet, 0.f); std::fill_n(&f[(m + H + h) * sheet], sheet, 0.f); if (!h) std::fill_n(&f[H * sheet], sheet, 0.f); }
      else std::copy_n(&f[H * sheet], sheet, &f[h * sheet]), std::copy_n(&f[(m + H - 1) * sheet], sheet, &f[(m + H + h) * sheet]);
    }
  }
  // Value carried through a wall by wind c; fifth order toward the wind. q points at the first cell after the wall, S is one step back.
  static inline float carried(const float* q, int64_t S, float c, bool calm) {
    float a = q[-3 * S], b = q[-2 * S], d = q[-S], e = q[0], f = q[S], h = q[2 * S];
    float l = (2 * a - 13 * b + 47 * d + 27 * e - 3 * f) * (1 / 60.f), r = (2 * h - 13 * f + 47 * e + 27 * d - 3 * b) * (1 / 60.f);
    if (calm) {
      auto least = [](float x, float y) { return std::max(0.f, std::min(x, y)) + std::min(0.f, std::max(x, y)); };
      float x = d + least(e - d, 4 * (d - b)), y = e + least(d - e, 4 * (e - f)); l = std::min(std::max(l, std::min(d, x)), std::max(d, x)); r = std::min(std::max(r, std::min(e, y)), std::max(e, y));
    }
    return c > 0 ? c * l : c * r;
  }
  void slopes() {
    for (int v = 0; v < kinds; v++) borders(now[v], v == W);
    const float ix = float(1 / dx), iz = float(1 / dz);
#pragma omp parallel
    {
      vector<float> fx(n + 1), fy0(n), fy1(n);
#pragma omp for collapse(2) schedule(dynamic)
      for (int v = 0; v < kinds; v++) for (int64_t k = 0; k < m; k++) {
        if (v == W && k == 0) { std::fill_n(&push[W][at(0, 0, 0) - H * line - H], sheet, 0.f); continue; }
        const bool calm = v > W; const float *q = now[v].data(), *u = now[U].data(), *vv = now[V].data(), *w = now[W].data();
        // Momentum lives on the walls of the cells, so the wind that carries it is the mean of two walls.
        const int64_t shift = v == U ? 1 : v == V ? line : v == W ? sheet : 0;
        const float r = float(v == W ? rhow[k] : rho[k]), rt = float(v == W ? rho[k] : rhow[k + 1]) / r, rb = float(v == W ? rho[k - 1] : rhow[k]) / r;
        auto side = [&](int64_t j, vector<float>& f) { int64_t a = at(0, j, k); 
#pragma omp simd
          for (int64_t i = 0; i < n; i++) f[i] = carried(q + a + i, line, 0.5f * (vv[a + i] + vv[a + i - shift]), calm); };
        side(0, fy0);
        for (int64_t j = 0; j < n; j++) {
          int64_t a = at(0, j, k); side(j + 1, fy1); float* o = &push[v][a];
#pragma omp simd
          for (int64_t i = 0; i <= n; i++) fx[i] = carried(q + a + i, 1, 0.5f * (u[a + i] + u[a + i - shift]), calm);
#pragma omp simd
          for (int64_t i = 0; i < n; i++) {
            float wt = v == W ? 0.5f * (w[a + i] + w[a + i + sheet]) : 0.5f * (w[a + i + sheet] + w[a + i + sheet - shift]), wb = v == W ? 0.5f * (w[a + i] + w[a + i - sheet]) : 0.5f * (w[a + i] + w[a + i - shift]);
            const float* top = q + a + i + sheet; const float* bottom = q + a + i;
            float ft = carried(top, sheet, wt, calm), fb = carried(bottom, sheet, wb, calm);
            // What flows in minus out, minus the value times the net inflow, so that an even field stays even.
            float net = (0.5f * (u[a + i + 1] + u[a + i + 1 - shift]) - 0.5f * (u[a + i] + u[a + i - shift]) + 0.5f * (vv[a + i + line] + vv[a + i + line - shift]) - 0.5f * (vv[a + i] + vv[a + i - shift])) * ix + (rt * wt - rb * wb) * iz;
            o[i] = (fx[i] - fx[i + 1] + fy0[i] - fy1[i]) * ix + (rb * fb - rt * ft) * iz + q[a + i] * net;
          }
          std::swap(fy0, fy1);
        }
      }
    }
    // Weight and lift, and the turning of the planet.
    each([&](int64_t, int64_t, int64_t k, int64_t a) {
      auto lift = [&](int64_t c, int64_t l) { return float(sky.g) * (now[HEAT][c] / float(th0[l]) - heavy * now[VAPOUR][c] - now[CLOUD][c] - now[SNOW][c]); };
      if (k) push[W][a] += 0.5f * (lift(a, k) + lift(a - sheet, k - 1));
      // Heat is counted from the resting air of its own layer, so air that rises into lighter layers falls behind them.
      push[HEAT][a] -= float(0.5 / (rho[k] * dz)) * (float(rhow[k] * (th0[k] - th0[std::max<int64_t>(k - 1, 0)])) * now[W][a] + (k + 1 < m ? float(rhow[k + 1] * (th0[k + 1] - th0[k])) * now[W][a + sheet] : 0.f));
      push[U][a] += float(sky.turn) * 0.25f * (now[V][a] + now[V][a - 1] + now[V][a + line] + now[V][a + line - 1]);
      push[V][a] -= float(sky.turn) * (0.25f * (now[U][a] + now[U][a + 1] + now[U][a - line] + now[U][a + 1 - line]) - float(wind[k]));
      if (k > m * 9 / 10) { float s = float(0.01 * (double(k) / double(m) - 0.9) / 0.1); for (int v = U; v <= HEAT; v++) push[v][a] -= s * (now[v][a] - (v == U ? float(wind[k]) : 0)); }  // waves leave through the top
    });
  }
  // Pressure that keeps the flow free of pile-ups: waves along x and y, a chain of equations upward for each.
  void project() {
    for (int v = U; v <= W; v++) borders(now[v], v == W);
    const int64_t nn = n * n; static vector<float> re, im; re.resize(size_t(m * nn)); im.assign(size_t(m * nn), 0);
    const float ix = float(1 / dx), iz = float(1 / dz);
#pragma omp parallel
    {
      vector<float> a1(nn), b1(nn);
      auto flip = [&](float* s, vector<float>& t) { for (int64_t b = 0; b < n; b += 16) for (int64_t j = 0; j < n; j++) for (int64_t i = b; i < b + 16; i++) t[i * n + j] = s[j * n + i]; std::copy(t.begin(), t.end(), s); };
#pragma omp for schedule(dynamic)
      for (int64_t k = 0; k < m; k++) {
        float *x = &re[k * nn], *y = &im[k * nn];
        for (int64_t j = 0; j < n; j++) { int64_t a = at(0, j, k); for (int64_t i = 0; i < n; i++) x[j * n + i] = float(rho[k]) * ((now[U][a + i + 1] - now[U][a + i]) + (now[V][a + i + line] - now[V][a + i])) * ix + (float(rhow[k + 1]) * (k + 1 < m ? now[W][a + i + sheet] : 0.f) - float(rhow[k]) * now[W][a + i]) * iz; }
        fft.run(x, y, n, false); flip(x, a1); flip(y, b1); fft.run(x, y, n, false);
      }
#pragma omp for schedule(dynamic)
      for (int64_t row = 0; row < n; row++) {
        vector<float> c(m * n), d(n); 
        for (int64_t k = 0; k < m; k++) {
          float up = k + 1 < m ? float(rhow[k + 1]) * iz * iz : 0, dn = k ? float(rhow[k]) * iz * iz : 0; float *x = &re[k * nn + row * n], *y = &im[k * nn + row * n];
          double ky = 2 - 2 * std::cos(2 * M_PI * double(row) / double(n));
#pragma omp simd
          for (int64_t i = 0; i < n; i++) {
            float wave = float((2 - 2 * std::cos(2 * float(M_PI) * float(i) / float(n)) + ky)) * ix * ix * float(rho[k]);
            float diag = -(up + dn + wave) - (row == 0 && i == 0 && k == 0 ? 1e-3f * up : 0.f), q = 1 / (diag - (k ? dn * c[(k - 1) * n + i] : 0.f));
            c[k * n + i] = up * q; x[i] = (x[i] - (k ? dn * x[i - nn] : 0.f)) * q; y[i] = (y[i] - (k ? dn * y[i - nn] : 0.f)) * q;
          }
        }
        for (int64_t k = m - 2; k >= 0; k--) { float *x = &re[k * nn + row * n], *y = &im[k * nn + row * n];
#pragma omp simd
          for (int64_t i = 0; i < n; i++) x[i] -= c[k * n + i] * x[i + nn], y[i] -= c[k * n + i] * y[i + nn]; }
      }
#pragma omp for schedule(dynamic)
      for (int64_t k = 0; k < m; k++) { float *x = &re[k * nn], *y = &im[k * nn], s = 1 / float(nn); fft.run(x, y, n, true); flip(x, a1); flip(y, b1); fft.run(x, y, n, true); for (int64_t i = 0; i < nn; i++) x[i] *= s; }
    }
    const float* P = re.data();
#pragma omp parallel for collapse(2) schedule(dynamic, 8)
    for (int64_t k = 0; k < m; k++) for (int64_t j = 0; j < n; j++) for (int64_t i = 0; i < n; i++) {
      int64_t a = at(i, j, k), c = (k * n + j) * n + i;
      now[U][a] -= (P[c] - P[i ? c - 1 : c + n - 1]) * ix; now[V][a] -= (P[c] - P[j ? c - n : c + nn - n]) * ix; if (k) now[W][a] -= (P[c] - P[c - nn]) * iz;
    }
  }
  void step(double dt) {  // three stages after Wicker and Skamarock 2002
    for (int v = 0; v < kinds; v++) std::swap(old[v], now[v]), now[v] = old[v];
    for (int stage = 3; stage >= 1; stage--) {
      slopes(); const float d = float(dt / stage);
#pragma omp parallel for collapse(2) schedule(dynamic, 8)
      for (int v = 0; v < kinds; v++) for (int64_t k = H; k < m + H; k++) for (int64_t a = k * sheet; a < (k + 1) * sheet; a++) now[v][a] = old[v][a] + d * push[v][a];
      project();
    }
    weather(dt);
  }
  void weather(double dt) {
    const float d = float(dt), warmer = float(sky.ahead * clock), wet = float(sky.wet * std::exp(0.065 * warmer));  // warm sea gives 6.5 % more damp for each K
    clock += dt; const bool counting = sky.drops > 0;
    auto change = [&](auto counted) { each([&, counted](int64_t, int64_t, int64_t k, int64_t a) {
      float &h = now[HEAT][a], &q = now[VAPOUR][a], &c = now[CLOUD][a], &s = now[SNOW][a]; const float P = float(pi[k]), lh = float(sky.latent / sky.cp) / P;
      q = std::max(q, 0.f); c = std::max(c, 0.f); s = std::max(s, 0.f);
      for (int r = 0; r < 2; r++) {  // vapour above the limit turns into cloud and warms the air, or cloud dries up and cools it
        float T = float(T0[k]) + h * P, lim = saturated(k, T), e = (q - lim) / (1 + lim * float(sky.latent * sky.latent / 462 / sky.cp) / (T * T)); e = std::max(e, -c); q -= e; c += e; h += lh * e;
      }
      float T = float(T0[k]) + h * P, lim = saturated(k, T), grow;
      if constexpr (counted) {  // Khairoutdinov and Kogan 2000: many small drops hardly meet. A drop that joins the rain is gone
        const float many = std::max(now[COUNT][a], 1.f); grow = std::min(c, d * (1350 * std::pow(c, 2.47f) * std::pow(many, -1.79f) + 67 * std::pow(c * s, 1.15f))); now[COUNT][a] = many * (1 - grow / std::max(c, 1e-7f));
      } else grow = std::min(c, d * (2e-3f * std::max(c - float(sky.rain_from), 0.f) + 1.5f * c * std::pow(std::max(s, 1e-9f), 0.875f)));
      c -= grow; s += grow;
      float dry = std::min(s, d * 6e-3f * std::max(1 - q / std::max(lim, 1e-9f), 0.f) * std::sqrt(s * 0.01f)); s -= dry; q += dry; h -= lh * dry;
      h -= d * (height(k) > sky.cooling_from ? float(sky.cooling) : 0.f);
      if (sky.sink > 0 && k + 1 < m) {  // drier and lighter air comes down from above
        const float f = d * float(sky.sink * std::min(height(k) / sky.sink_full, 1.0) / dz); h += f * (old[HEAT][a + sheet] - old[HEAT][a] + float(th0[k + 1] - th0[k])); q += f * (old[VAPOUR][a + sheet] - old[VAPOUR][a]); if constexpr (counted) now[COUNT][a] += f * (old[COUNT][a + sheet] - old[COUNT][a]);
      }
      if (k == 0 && sky.rub > 0) {
        const float f = d * float(sky.rub / dz) * std::hypot(now[U][a] + float(sky.along), now[V][a], 0.5f); h += f * (float(sky.warm) + warmer - h); q += f * (wet - q); now[U][a] -= f * (now[U][a] + float(sky.along)); now[V][a] *= 1 - f;
      }
      if constexpr (counted) if (k == 0) now[COUNT][a] += d * float(sky.spray / dz);
      if (k < 3) { float f = d * float(sky.floor_pull); h -= f * (h - warmer); q += f * (wet - q); }
    }); };
    if (counting) change(std::true_type{}); else change(std::false_type{});
    if (sky.glow > 0) {  // heat radiation: a cloud cools within some metres of its top and warms a little at its floor (Stevens and others 2005)
#pragma omp parallel for
      for (int64_t j = 0; j < n; j++) {
        vector<float> over(n, 0.f), under(n, 0.f); for (int64_t k = 0; k < m; k++) for (int64_t i = 0; i < n; i++) under[i] += float(85 * rho[k] * dz) * now[CLOUD][at(i, j, k)];
        for (int64_t k = m - 1; k >= 0; k--) { const float f = d * float(sky.glow / (rho[k] * sky.cp * dz * pi[k])); int64_t a = at(0, j, k);
#pragma omp simd
          for (int64_t i = 0; i < n; i++) { const float t = float(85 * rho[k] * dz) * now[CLOUD][a + i], down = std::exp(-over[i]), up = std::exp(-under[i]); over[i] += t; under[i] -= t; now[HEAT][a + i] += f * (0.31f * (std::exp(-std::max(under[i], 0.f)) - up) - (down - std::exp(-over[i]))); }
        }
      }
    }
    // Sunlight that drops keep, down through the cloud. The day is the planet's own.
    if (const float noon = float(sky.sun * std::sin(sky.spin * clock)); noon > 0)
#pragma omp parallel for
      for (int64_t j = 0; j < n; j++) { vector<float> left(size_t(n), noon); for (int64_t k = m - 1; k >= 0; k--) for (int64_t i = 0; i < n; i++) { const int64_t a = at(i, j, k); const float under = left[size_t(i)] * std::exp(-10 * now[CLOUD][a] * float(rho[k] * dz)); now[HEAT][a] += d * (left[size_t(i)] - under) / float(rho[k] * dz * sky.cp * pi[k]); left[size_t(i)] = under; } }
    // Snow and rain fall, faster in thin air; flakes four times slower than drops. Down through the layers, column by column, mass is kept.
#pragma omp parallel for
    for (int64_t j = 0; j < n; j++) for (int64_t k = 0; k < m; k++) for (int64_t i = 0; i < n; i++) {
      int64_t a = at(i, j, k); auto drop = [&](int64_t c, int64_t l) { if (counting) return float(rho[l]) * now[SNOW][c] * std::min(12.8f * std::sqrt(std::sqrt(std::sqrt(float(rho[l]) * std::max(now[SNOW][c], 0.f)))), float(0.9 * dz / dt)); return float(rho[l]) * now[SNOW][c] * std::min(float((sky.ammonia || T0[l] > 273 ? 18 : 4.5) * std::sqrt(0.5 / rho[l])) * (0.4f + 6 * std::sqrt(std::max(now[SNOW][c], 0.f))), float(0.9 * dz / dt)); };
      now[SNOW][a] += d / float(rho[k] * dz) * ((k + 1 < m ? drop(a + sheet, k + 1) : 0) - drop(a, k));
    }
  }
  void report(double t, double wall) {
    double up = 0, wind2 = 0, ice = 0, rain = 0, many = 0, open = 0, top = sky.bottom;
#pragma omp parallel for reduction(max : up, wind2, top) reduction(+ : ice, rain, many)
    for (int64_t k = 0; k < m; k++) for (int64_t j = 0; j < n; j++) for (int64_t i = 0; i < n; i++) { int64_t a = at(i, j, k); up = std::max<double>(up, now[W][a]); wind2 = std::max<double>(wind2, std::hypot(now[U][a], now[V][a])); ice += now[CLOUD][a] * rho[k] * dz / double(n * n); if (now[CLOUD][a] > 1e-5) top = std::max(top, height(k)); if (kinds == COUNT + 1 && height(k) < 1200) many += now[COUNT][a]; if (k == 1) rain += now[SNOW][a] * rho[k] * 4 * 3600 / double(n * n); }
    if (kinds == COUNT + 1) {
#pragma omp parallel for reduction(+ : open)
      for (int64_t j = 0; j < n; j++) for (int64_t i = 0; i < n; i++) { double water = 0; for (int64_t k = 0; k < m; k++) water += now[CLOUD][at(i, j, k)] * rho[k] * dz; open += water < 0.01; }
      int64_t low = 0; while (height(low) < 1200) low++; printf("clear %3.0f %%  rain %5.2f mm/h  drops %4.0f /cm3  ", 100 * open / double(n * n), rain, many / double(n * n * low));
    }
    printf("minute %5.0f  updraft %5.0f m/s  wind %4.0f m/s  cloud water %.2f kg/m2  highest %4.0f km  %.0f s\n", t / 60, up, wind2, ice, top / 1e3, wall); fflush(stdout);
  }
  double fastest() { double s = 0;
#pragma omp parallel for reduction(max : s)
    for (int64_t a = H * sheet; a < (m + H) * sheet; a++) s = std::max<double>(s, (std::fabs(now[U][a]) + std::fabs(now[V][a])) / dx + std::fabs(now[W][a]) / dz);
    return s; }
  // How fast eddies as wide as a cell turn, squared (1/s2). Shear drives them; layers that lie light on heavy hold them down.
  double unrest(int64_t i, int64_t j, int64_t k) const {
    const int64_t a = at(i, j, k), step[3] = {1, line, sheet}; const double wide[3] = {dx, dx, dz}; double pull = 0;
    for (int v = U; v <= W; v++) for (int s = 0; s < 3; s++) { double d = (now[v][a + step[s]] - now[v][a - step[s]]) / (2 * wide[s]); pull += d * d; }
    const double heavier = sky.g * ((th0[k + 1] - th0[k - 1] + now[HEAT][a + sheet] - now[HEAT][a - sheet]) / th0[k] - heavy * (now[VAPOUR][a + sheet] - now[VAPOUR][a - sheet])) / (2 * dz);
    return pull - (now[CLOUD][a] > 1e-6f ? 0 : heavier);
  }
  static float turn(double unrest) { return float(std::min(300 / (2 * M_PI) * std::sqrt(std::max(unrest, 0.0)), 1.0)); }  // turns in 5 minutes, up to one
  float turns(int x, int y, int z) const {  // the most in the brick round this cell
    double most = 0; for (int k = std::max(z - 4, 1); k < std::min<int64_t>(z + 4, m - 1); k += 2) for (int j = y - 4; j < y + 4; j += 2) for (int i = x - 4; i < x + 4; i += 2) most = std::max(most, unrest(i, j, k));
    return turn(most);
  }
  void save(const std::string& folder, double time) {
    for (int v = 0; v < kinds; v++) borders(now[v], v == W);
    AirHead h; h.planet = sky.planet; h.face = uint8_t(face); h.level = uint8_t(level); h.x = x0; h.y = y0; h.cells = uint32_t(n); h.layers = uint32_t(m); h.floor = sky.bottom; h.step = dz; h.time = time;
    h.kinds = uint8_t(1 << DROPS | 1 << ICE_CRYSTALS | 1 << FALLING | (sky.ammonia ? 1 << AMMONIA_ICE | 1 << SULPHIDE : 0));
    // Extinction = 1.5 * mass / (density of the grain * its radius). Most ammonia and sulphide grows into flakes and falls; a small part stays up.
    // Clear air gives what it lacks to make cloud, as a number below 0.
    auto get = [&](int kind, int x, int y, int layer) {
      int64_t k = std::clamp<int64_t>(layer, 0, m - 1), a = at(x, y, k); const float T = float(T0[k]) + now[HEAT][a] * float(pi[k]), r = 1.5f * float(rho[k]), cloud = r * (now[CLOUD][a] > 0 ? now[CLOUD][a] : now[VAPOUR][a] - saturated(k, T)), liquid = std::clamp((T - 235) / 20, 0.f, 1.f);
      switch (kind) {
        case DROPS: return liquid * cloud / (1000 * 1e-5f);
        case ICE_CRYSTALS: return (1 - liquid) * cloud / (920 * 2e-5f);
        case FALLING: return r * now[SNOW][a] / (300 * 5e-4f);
        case AMMONIA_ICE: return r * 0.05f * (now[NH3][a] - frost(k, T)) / (820 * 1e-5f);
        default: return r * 0.02f * std::max(now[NH4SH][a], 0.f) * std::clamp((228 - T) / 8, 0.f, 1.f) / (1170 * 5e-6f);
      }
    };
    AirBlock b; b.fill(h, get, [&](int x, int y, int z, float* v) { int64_t a = at(std::min<int64_t>(x, n - 1), std::min<int64_t>(y, n - 1), std::min<int64_t>(z, m - 1)); v[0] = now[U][a]; v[1] = now[V][a]; v[2] = now[W][a]; v[3] = turns(x, y, z); });
    const std::string minute = std::to_string(int(time / 60 + 0.5)); b.write(folder + "/clouds-" + minute + ".air");
    FILE* f = fopen((folder + "/state-" + minute + ".raw").c_str(), "wb"); if (!f) { perror(folder.c_str()); exit(1); }
    double head[7] = {double(n), double(m), double(level), double(x0), double(y0), shear, time}; fwrite(head, 8, 7, f); for (int v = 0; v < kinds; v++) fwrite(now[v].data(), 4, now[v].size(), f); fclose(f);
  }
};
inline CloudBlock read_state(const Sky& sky, const std::string& folder, int minute) {
  FILE* f = fopen((folder + "/state-" + std::to_string(minute) + ".raw").c_str(), "rb"); double h[7]; if (!f || fread(h, 8, 7, f) != 7) { perror(folder.c_str()); exit(1); }
  CloudBlock b(sky, int64_t(h[0]), int64_t(h[1]), int(h[2]), uint32_t(h[3]), uint32_t(h[4]), h[5]); for (int v = 0; v < b.kinds; v++) if (auto& a = b.now[v]; fread(a.data(), 4, a.size(), f) != a.size()) { if (v == COUNT) { std::fill(a.begin(), a.end(), float(sky.drops)); continue; } fprintf(stderr, "short state\n"); exit(1); } fclose(f); return b;
}
// What the wide block says at the cells of the fine one, at some moment between two saved ones.
struct WideClouds {
  std::string folder; int minute, x, y; CloudBlock a, b;
  WideClouds(const Sky& sky, std::string f, int minute_, int x_, int y_) : folder(f), minute(minute_), x(x_), y(y_), a(read_state(sky, f, minute_)), b(read_state(sky, f, minute_ + 10)) { for (auto* p : {&a, &b}) for (int v = 0; v < a.kinds; v++) p->borders(p->now[v], v == W); }
  void pull(CloudBlock& c, double time, bool all) {  // all: fill the whole block; otherwise only a rim of 16 cells, softly inward
    while (time > (minute + 10) * 60 + 1) { minute += 10; std::swap(a.now, b.now); CloudBlock next = read_state(a.sky, folder, minute + 10); std::swap(b.now, next.now); for (int v = 0; v < a.kinds; v++) b.borders(b.now[v], v == W); }
    const float w = float(time / 600 - minute / 10.0); const int64_t rim = 16;
#pragma omp parallel for schedule(dynamic, 2)
    for (int64_t k = 0; k < c.m; k++) for (int v = 0; v < c.kinds; v++) for (int64_t j = 0; j < c.n; j++) for (int64_t i = 0; i < c.n; i++) {
      int64_t in = std::min({i, j, c.n - 1 - i, c.n - 1 - j}); if (!all && in >= rim) { i = c.n - 1 - rim; continue; }
      // Middles of fine cells lie a quarter of a wide cell off; winds live on walls.
      double X = x + (double(i) + (v == U ? 0 : 0.5)) / 2 - (v == U ? 0 : 0.5), Y = y + (double(j) + (v == V ? 0 : 0.5)) / 2 - (v == V ? 0 : 0.5), Z = std::max(0.0, (double(k) + (v == W ? 0 : 0.5)) * double(a.m) / double(c.m) - (v == W ? 0 : 0.5));
      int64_t p = int64_t(std::floor(X)), q = int64_t(std::floor(Y)), r = std::min(int64_t(Z), a.m - 2); float fx = float(X - double(p)), fy = float(Y - double(q)), fz = float(Z - double(r)), s = 0; p &= a.n - 1; q &= a.n - 1; int64_t o = a.at(p, q, r);
      for (int z = 0; z < 2; z++) for (int t = 0; t < 2; t++) for (int u = 0; u < 2; u++) { int64_t e = o + u + t * a.line + z * a.sheet; s += (u ? fx : 1 - fx) * (t ? fy : 1 - fy) * (z ? fz : 1 - fz) * ((1 - w) * a.now[v][e] + w * b.now[v][e]); }
      float& g = c.now[v][c.at(i, j, k)]; float m = all ? 1 : float(std::pow(1 - double(in) / rim, 2)); g += m * (s - g);
    }
  }
};
// Runs a block and writes every 10 minutes: clouds-<minute>.air for players (state/air.hpp), state-<minute>.raw to go on from.
inline void run_clouds(CloudBlock& b, WideClouds* wide, const std::string& folder, double from, double minutes) {
  double t = from * 60, end = t + minutes * 60, next = t; b.clock = t; auto clock = std::chrono::steady_clock::now(); b.project();
  while (true) {
    if (t >= next - 1e-6) { b.report(t, std::chrono::duration<double>(std::chrono::steady_clock::now() - clock).count()); b.save(folder, t); next += 600; if (t >= end - 1e-6) break; }
    double dt = std::min({20.0, 1.0 / std::max(b.fastest(), 1e-9), next - t}); b.step(dt); t += dt; if (wide) wide->pull(b, t, false);
  }
}
}  // namespace cw
