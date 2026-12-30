// A block of Aurelia's air in three dimensions: towers, anvils, haze, falling snow. Science: rules/aurelia.md.
// gas_clouds start <folder> <cells along a side> <layers> <tile level> <minutes> <shear in m/s>
// gas_clouds finer <parent folder> <minute> <x> <y> <folder> <minutes>: cells half as wide, over 128 x 128 cells of the parent from (x, y)
// Writes every 10 minutes: clouds-<minute>.air for players (state/air.hpp) and state-<minute>.raw to go on from.
// Anelastic flow: sound is left out, so steps can follow the wind. Sides are joined left to right and front to back.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "../state/air.hpp"
#include "fft.hpp"
namespace {
using std::vector;
constexpr double g = 7.78, Rg = 3436, cp = 11450, Lw = 2.5e6, BOTTOM = -225e3, SPIN = 1.54e-4 * 2;
constexpr float HEAVY = 0.87f;  // water vapour weighs 7.4 times the hydrogen it replaces
enum { U, V, W, HEAT, VAPOUR, CLOUD, SNOW, AMMONIA, SULPHIDE, NV };

struct Block {
  int64_t n, m, line, sheet; int level; uint32_t x0, y0; double dx, dz, shear; cw::Fft fft;
  vector<float> now[NV], old[NV], push[NV], pressure;
  vector<double> T0, th0, p0, rho, rhow, pi, wind;  // the resting air at the middle of a layer; rhow at its floor
  static constexpr int H = 3;
  Block(int64_t n_, int64_t m_, int level_, uint32_t x_, uint32_t y_, double shear_) : n(n_), m(m_), line(n + 2 * H), sheet(line * (n + 2 * H)), level(level_), x0(x_), y0(y_), dx(cw::RADIUS[cw::AURELIA] * M_PI / 2 / double(256 << level)), dz(375e3 / double(m_)), shear(shear_), fft(int(n_)), T0(m), th0(m), p0(m), rho(m), rhow(m + 1), pi(m), wind(m) {
    // Dry adiabat through 165 K at 1 bar, bending to 105 K at the top. Pressure from the weight of the air above.
    double lp = 0, z = 0; auto temp = [](double lnp) { double a = 165 * std::exp(0.30 * lnp); return std::pow(std::pow(a, 6) + std::pow(104.0, 6), 1 / 6.0); };
    while (z > BOTTOM) { lp += 10 * g / (Rg * temp(lp)); z -= 10; }
    for (int64_t k = 0; k <= m; k++) {
      double zf = BOTTOM + double(k) * dz; while (z < zf) { lp -= 10 * g / (Rg * temp(lp)); z += 10; }
      rhow[k] = std::exp(lp) * 1e5 / (Rg * temp(lp)); if (k == m) break;
      while (z < zf + dz / 2) { lp -= 10 * g / (Rg * temp(lp)); z += 10; }
      p0[k] = std::exp(lp) * 1e5; T0[k] = temp(lp); rho[k] = p0[k] / (Rg * T0[k]); pi[k] = std::pow(p0[k] / 1e5, 0.30); th0[k] = T0[k] / pi[k];
      wind[k] = shear * std::tanh((zf + dz / 2 + 40e3) / 90e3);
    }
    size_t all = size_t((m + 2 * H) * sheet); for (int v = 0; v < NV; v++) now[v].assign(all, 0), old[v].assign(all, 0), push[v].assign(all, 0);
    pressure.assign(size_t(m * n * n), 0);
  }
  // Before the outbreak: damp air below, held down by its own weight under air that has cooled for decades.
  void start() {
    each([&](int64_t i, int64_t j, int64_t k, int64_t a) {
      double zc = height(k); bool low = zc < -198e3; const double wet = 0.037, cold = low ? 0 : -(8.0 + 2.0 * hump(i, j)) * std::clamp((20e3 - zc) / 100e3, 0.0, 1.0), T = T0[k] + cold * pi[k];
      now[HEAT][a] = float(cold + 0.05 * cw::disturbance(7, int(k), i, j));
      now[VAPOUR][a] = float(low ? wet : std::min(wet * 0.25, 0.5 * saturated(k, T))); now[AMMONIA][a] = float(std::min(4.9e-3, 0.5 * frost(k, T))); now[SULPHIDE][a] = float(T > 232 ? 3e-3 : 0);
      now[U][a] = float(wind[k]);
    });
  }
  // Stand-in until the globe gives it: the lid is weakest along a bent front.
  double hump(int64_t i, int64_t j) const { double x = 2 * M_PI * double(i) / double(n), y = 2 * M_PI * double(j) / double(n), d = std::sin(0.5 * (y - 0.9 * std::sin(x) - 0.4 * std::sin(2 * x + 1) - M_PI)); return std::exp(-d * d * 30) * (0.75 + 0.25 * std::cos(x - 2)); }
  double height(int64_t k) const { return BOTTOM + (double(k) + 0.5) * dz; }
  int64_t at(int64_t i, int64_t j, int64_t k) const { return (k + H) * sheet + (j + H) * line + i + H; }
  // Shares by weight at which water and ammonia start to condense.
  static float limit(float e, double p, float ratio) { return ratio * e / std::max(float(p) - e, 0.2f * float(p)); }
  float saturated(int64_t k, double T) const { float t = float(T), c = t - 273.15f; float e = t > 273.16f ? 611.21f * std::exp((18.678f - c / 234.5f) * (c / (257.14f + c))) : 611.15f * std::exp((23.036f - c / 333.7f) * (c / std::max(279.82f + c, 5.f))); return limit(e, p0[k], 7.44f); }
  float frost(int64_t k, double T) const { float t = float(T); return limit(1e5f * std::exp(10.53f - 2161 / t - 86596 / (t * t)), p0[k], 7.02f); }
  template <class F> void each(F f) {
#pragma omp parallel for collapse(2) schedule(dynamic, 16)
    for (int64_t k = 0; k < m; k++) for (int64_t j = 0; j < n; j++) { int64_t a = at(0, j, k);
#pragma omp simd
      for (int64_t i = 0; i < n; i++) f(i, j, k, a + i); }
  }
  void borders(vector<float>& f, bool upward) {
#pragma omp parallel for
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
    for (int v = 0; v < NV; v++) borders(now[v], v == W);
    const float ix = float(1 / dx), iz = float(1 / dz);
#pragma omp parallel
    {
      vector<float> fx(n + 1), fy0(n), fy1(n);
#pragma omp for collapse(2) schedule(dynamic)
      for (int v = 0; v < NV; v++) for (int64_t k = 0; k < m; k++) {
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
      auto lift = [&](int64_t c, int64_t l) { return float(g) * (now[HEAT][c] / float(th0[l]) - HEAVY * (now[VAPOUR][c]) - now[CLOUD][c] - now[SNOW][c]); };
      if (k) push[W][a] += 0.5f * (lift(a, k) + lift(a - sheet, k - 1));
      push[U][a] += float(SPIN) * 0.25f * (now[V][a] + now[V][a - 1] + now[V][a + line] + now[V][a + line - 1]);
      push[V][a] -= float(SPIN) * (0.25f * (now[U][a] + now[U][a + 1] + now[U][a - line] + now[U][a + 1 - line]) - float(wind[k]));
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
#pragma omp parallel for collapse(2)
    for (int64_t k = 0; k < m; k++) for (int64_t j = 0; j < n; j++) for (int64_t i = 0; i < n; i++) {
      int64_t a = at(i, j, k), c = (k * n + j) * n + i;
      now[U][a] -= (P[c] - P[i ? c - 1 : c + n - 1]) * ix; now[V][a] -= (P[c] - P[j ? c - n : c + nn - n]) * ix; if (k) now[W][a] -= (P[c] - P[c - nn]) * iz;
    }
  }
  void step(double dt) {  // three stages after Wicker and Skamarock 2002
    for (int v = 0; v < NV; v++) std::swap(old[v], now[v]), now[v] = old[v];
    for (int stage = 3; stage >= 1; stage--) {
      slopes(); const float d = float(dt / stage);
#pragma omp parallel for collapse(2)
      for (int v = 0; v < NV; v++) for (int64_t a = H * sheet; a < (m + H) * sheet; a++) now[v][a] = old[v][a] + d * push[v][a];
      project();
    }
    weather(dt);
  }
  void weather(double dt) {
    const float d = float(dt);
    each([&](int64_t, int64_t, int64_t k, int64_t a) {
      float &h = now[HEAT][a], &q = now[VAPOUR][a], &c = now[CLOUD][a], &s = now[SNOW][a]; const float P = float(pi[k]), lh = float(Lw / cp) / P;
      q = std::max(q, 0.f); c = std::max(c, 0.f); s = std::max(s, 0.f);
      for (int r = 0; r < 2; r++) {  // vapour above the limit turns into cloud and warms the air, or cloud dries up and cools it
        float T = float(T0[k]) + h * P, lim = saturated(k, T), e = (q - lim) / (1 + lim * float(Lw * Lw / 462 / cp) / (T * T)); e = std::max(e, -c); q -= e; c += e; h += lh * e;
      }
      float T = float(T0[k]) + h * P, lim = saturated(k, T), grow = std::min(c, d * (2e-3f * std::max(c - 3e-4f, 0.f) + 1.5f * c * std::pow(std::max(s, 1e-9f), 0.875f))); c -= grow; s += grow;
      float dry = std::min(s, d * 6e-3f * std::max(1 - q / std::max(lim, 1e-9f), 0.f) * std::sqrt(s * 0.01f)); s -= dry; q += dry; h -= lh * dry;
      h -= d * (k > m / 2 ? 3e-6f : 0.f);  // heat lost to space
      if (k < 3) { h += d * 1e-4f * (0 - h); q += d * 1e-4f * (0.037f - q); }  // the deep below
    });
    // Snow and rain fall, faster in thin air. Down through the layers, column by column, mass is kept.
#pragma omp parallel for
    for (int64_t j = 0; j < n; j++) for (int64_t k = 0; k < m; k++) for (int64_t i = 0; i < n; i++) {
      int64_t a = at(i, j, k); auto drop = [&](int64_t c, int64_t l) { return float(rho[l]) * now[SNOW][c] * std::min(float(18 * std::sqrt(0.5 / rho[l])) * (0.4f + 6 * std::sqrt(std::max(now[SNOW][c], 0.f))), float(0.9 * dz / dt)); };
      now[SNOW][a] += d / float(rho[k] * dz) * ((k + 1 < m ? drop(a + sheet, k + 1) : 0) - drop(a, k));
    }
  }
  void report(double t, double wall) {
    double up = 0, wind2 = 0, ice = 0, top = BOTTOM;
#pragma omp parallel for reduction(max : up, wind2, top) reduction(+ : ice)
    for (int64_t k = 0; k < m; k++) for (int64_t j = 0; j < n; j++) for (int64_t i = 0; i < n; i++) { int64_t a = at(i, j, k); up = std::max<double>(up, now[W][a]); wind2 = std::max<double>(wind2, std::hypot(now[U][a], now[V][a])); ice += now[CLOUD][a] * rho[k] * dz / double(n * n); if (now[CLOUD][a] > 1e-5) top = std::max(top, height(k)); }
    printf("minute %5.0f  updraft %5.0f m/s  wind %4.0f m/s  cloud water %.2f kg/m2  highest %4.0f km  %.0f s\n", t / 60, up, wind2, ice, top / 1e3, wall); fflush(stdout);
  }
  double fastest() { double s = 0;
#pragma omp parallel for reduction(max : s)
    for (int64_t a = H * sheet; a < (m + H) * sheet; a++) s = std::max<double>(s, (std::fabs(now[U][a]) + std::fabs(now[V][a])) / dx + std::fabs(now[W][a]) / dz);
    return s; }
  void save(const std::string& folder, double time) {
    for (int v = 0; v < NV; v++) borders(now[v], v == W);
    cw::AirHead h; h.planet = cw::AURELIA; h.face = 2; h.level = uint8_t(level); h.x = x0; h.y = y0; h.cells = uint32_t(n); h.layers = uint32_t(m); h.floor = BOTTOM; h.step = dz; h.time = time;
    h.kinds = 1 << cw::DROPS | 1 << cw::ICE_CRYSTALS | 1 << cw::FALLING | 1 << cw::AMMONIA_ICE | 1 << cw::SULPHIDE;
    // Extinction = 1.5 * mass / (density of the grain * its radius). Most ammonia and sulphide grows into flakes and falls; a small part stays up.
    auto get = [&](int kind, int x, int y, int layer) {
      int64_t k = std::min<int64_t>(layer, m - 1), a = at(x, y, k); const float T = float(T0[k]) + now[HEAT][a] * float(pi[k]), r = 1.5f * float(rho[k]);
      switch (kind) {
        case cw::DROPS: return T > 240 ? r * now[CLOUD][a] / (1000 * 1e-5f) : 0.f;
        case cw::ICE_CRYSTALS: return T > 240 ? 0.f : r * now[CLOUD][a] / (920 * 2e-5f);
        case cw::FALLING: return r * now[SNOW][a] / (300 * 5e-4f);
        case cw::AMMONIA_ICE: return r * 0.05f * std::max(now[AMMONIA][a] - frost(k, T), 0.f) / (820 * 1e-5f);
        default: return T < 226 ? r * 0.02f * std::max(now[SULPHIDE][a], 0.f) / (1170 * 5e-6f) : 0.f;
      }
    };
    cw::AirBlock b; b.fill(h, get, [&](int x, int y, int z, float* v) { int64_t a = at(std::min<int64_t>(x, n - 1), std::min<int64_t>(y, n - 1), std::min<int64_t>(z, m - 1)); v[0] = now[U][a]; v[1] = now[V][a]; v[2] = now[W][a]; });
    const std::string minute = std::to_string(int(time / 60 + 0.5)); b.write(folder + "/clouds-" + minute + ".air");
    FILE* f = fopen((folder + "/state-" + minute + ".raw").c_str(), "wb"); if (!f) { perror(folder.c_str()); exit(1); }
    double head[7] = {double(n), double(m), double(level), double(x0), double(y0), shear, time}; fwrite(head, 8, 7, f); for (auto& a : now) fwrite(a.data(), 4, a.size(), f); fclose(f);
  }
};
Block read(const std::string& folder, int minute) {
  FILE* f = fopen((folder + "/state-" + std::to_string(minute) + ".raw").c_str(), "rb"); double h[7]; if (!f || fread(h, 8, 7, f) != 7) { perror(folder.c_str()); exit(1); }
  Block b(int64_t(h[0]), int64_t(h[1]), int(h[2]), uint32_t(h[3]), uint32_t(h[4]), h[5]); for (auto& a : b.now) if (fread(a.data(), 4, a.size(), f) != a.size()) { fprintf(stderr, "short state\n"); exit(1); } fclose(f); return b;
}
// What the wide block says at the cells of the fine one, at some moment between two saved ones.
struct Parent {
  std::string folder; int minute, x, y; Block a, b;
  Parent(std::string f, int minute_, int x_, int y_) : folder(f), minute(minute_), x(x_), y(y_), a(read(f, minute_)), b(read(f, minute_ + 10)) {}
  void pull(Block& c, double time, bool all) {  // all: fill the whole block; otherwise only a rim of 16 cells, softly inward
    while (time > (minute + 10) * 60 + 1) { minute += 10; std::swap(a.now, b.now); Block next = read(folder, minute + 10); std::swap(b.now, next.now); }
    const float w = float(time / 600 - minute / 10.0); const int64_t rim = 16;
#pragma omp parallel for schedule(dynamic, 2)
    for (int64_t k = 0; k < c.m; k++) for (int v = 0; v < NV; v++) for (int64_t j = 0; j < c.n; j++) for (int64_t i = 0; i < c.n; i++) {
      int64_t in = std::min({i, j, c.n - 1 - i, c.n - 1 - j}); if (!all && in >= rim) { i = c.n - 1 - rim; continue; }
      // Middles of fine cells lie a quarter of a wide cell off; winds live on walls.
      double X = x + (double(i) + (v == U ? 0 : 0.5)) / 2 - (v == U ? 0 : 0.5), Y = y + (double(j) + (v == V ? 0 : 0.5)) / 2 - (v == V ? 0 : 0.5), Z = std::max(0.0, (double(k) + (v == W ? 0 : 0.5)) / 2 - (v == W ? 0 : 0.5));
      int64_t p = int64_t(std::floor(X)), q = int64_t(std::floor(Y)), r = std::min(int64_t(Z), a.m - 2); float fx = float(X - double(p)), fy = float(Y - double(q)), fz = float(Z - double(r)), s = 0; p &= a.n - 1; q &= a.n - 1; int64_t o = a.at(p, q, r);
      for (int z = 0; z < 2; z++) for (int t = 0; t < 2; t++) for (int u = 0; u < 2; u++) { int64_t e = o + u + t * a.line + z * a.sheet; s += (u ? fx : 1 - fx) * (t ? fy : 1 - fy) * (z ? fz : 1 - fz) * ((1 - w) * a.now[v][e] + w * b.now[v][e]); }
      float& g = c.now[v][c.at(i, j, k)]; float m = all ? 1 : float(std::pow(1 - double(in) / rim, 2)); g += m * (s - g);
    }
  }
};
}  // namespace
int main(int argc, char** argv) {
  const std::string what = argc > 1 ? argv[1] : ""; const bool finer = what == "finer";
  if (argc != 8 || (!finer && what != "start")) return fprintf(stderr, "gas_clouds start <folder> <cells> <layers> <level> <minutes> <shear>\ngas_clouds finer <parent folder> <minute> <x> <y> <folder> <minutes>\n"), 2;
  std::vector<Parent> parent; if (finer) { parent.emplace_back(argv[2], atoi(argv[3]), atoi(argv[4]), atoi(argv[5])); for (auto* p : {&parent[0].a, &parent[0].b}) for (int v = 0; v < NV; v++) p->borders(p->now[v], v == W); }
  const std::string folder = finer ? argv[6] : argv[2]; const int level = finer ? parent[0].a.level + 1 : atoi(argv[5]);
  Block b = finer ? Block(256, parent[0].a.m * 2, level, (parent[0].a.x0 + uint32_t(parent[0].x)) * 2, (parent[0].a.y0 + uint32_t(parent[0].y)) * 2, parent[0].a.shear)
                  : Block(atoi(argv[3]), atoi(argv[4]), level, (128u << level) - uint32_t(atoi(argv[3])) / 2, (128u << level) - uint32_t(atoi(argv[3])) / 2, atof(argv[7]));
  double t = finer ? atoi(argv[3]) * 60 : 0, end = t + atof(finer ? argv[7] : argv[6]) * 60, next = t; auto clock = std::chrono::steady_clock::now();
  if (finer) parent[0].pull(b, t, true), b.project(); else b.start();
  while (true) {
    if (t >= next - 1e-6) { b.report(t, std::chrono::duration<double>(std::chrono::steady_clock::now() - clock).count()); b.save(folder, t); next += 600; if (t >= end - 1e-6) break; }
    double dt = std::min({20.0, 1.0 / std::max(b.fastest(), 1e-9), next - t}); b.step(dt); t += dt; if (finer) parent[0].pull(b, t, false);
  }
}
