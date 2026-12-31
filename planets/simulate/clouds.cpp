// See clouds.hpp. Alone, make sky: sky <data> pelagos|earth <level> <first weather file> <last> [how many moments to keep]
#include "clouds.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>
#include "../state/air.hpp"
namespace cw {
namespace {
using std::vector; using F = vector<float>;
constexpr int M = 24, H = 3;  // sheets of air; border around each face
constexpr float HEAP = 0.045e-3f;  // kg/m3, water over the ground that small heaps cover, from their lowest base to their highest top: few reach the top, and they narrow upwards (55 g/m2 in 1.2 km, Siebesma and others 2003)

// e^x to 2 parts in 10^7 and arc tangent to 10^-5 for |x| <= 1: short enough to run over all sheets at once.
inline float quick_exp(float x) { x = std::clamp(x, -80.f, 80.f) * 1.44269504f; const float n = std::floor(x + 0.5f), y = (x - n) * 0.69314718f; const int32_t bits = (int32_t(n) + 127) << 23; float two; std::memcpy(&two, &bits, 4); return two * (1 + y * (1 + y * (0.5f + y * (1.f / 6 + y * (1.f / 24 + y * (1.f / 120 + y / 720)))))); }
inline float quick_atan(float x) { const float a = x * x; return x * (0.99997726f + a * (-0.33262347f + a * (0.19354346f + a * (-0.11643287f + a * (0.05265332f - 0.01191935f * a))))); }

// The same even number from -1 to 1 for the same place and time, on every machine.
inline uint64_t stir(uint64_t x) { x = (x ^ x >> 30) * 0xbf58476d1ce4e5b9ull; x = (x ^ x >> 27) * 0x94d049bb133111ebull; return x ^ x >> 31; }
inline float chance(uint64_t place, uint64_t time) { return float(int64_t(stir(place * 0x9e3779b97f4a7c15ull + stir(time)) >> 40)) / float(1 << 23) - 1; }
// Height of a smooth random hill country with hills one unit wide, another one for each seed, and its slope.
inline float hills(V3 p, uint64_t seed) {
  const double fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z); auto w = [](double t) { return float(t * t * (3 - 2 * t)); }; const float x = w(p.x - fx), y = w(p.y - fy), z = w(p.z - fz); float o = 0;
  for (int c = 0; c < 8; c++) { const int i = c & 1, j = c >> 1 & 1, k = c >> 2; o += (i ? x : 1 - x) * (j ? y : 1 - y) * (k ? z : 1 - z) * chance(uint64_t(int64_t(fx) + i) * 73856093u ^ uint64_t(int64_t(fy) + j) * 19349663u ^ uint64_t(int64_t(fz) + k) * 83492791u, seed); }
  return o;
}
inline V3 slope(V3 p) {
  const double fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z), x = p.x - fx, y = p.y - fy, z = p.z - fz; V3 o{0, 0, 0};
  auto w = [](double t) { return t * t * t * (t * (t * 6 - 15) + 10); }; auto dw = [](double t) { return 30 * t * t * (t - 1) * (t - 1); };
  for (int c = 0; c < 8; c++) { const int i = c & 1, j = c >> 1 & 1, k = c >> 2; const double v = chance(uint64_t(int64_t(fx) + i) * 73856093u ^ uint64_t(int64_t(fy) + j) * 19349663u ^ uint64_t(int64_t(fz) + k) * 83492791u, 7);
    const double a = i ? w(x) : 1 - w(x), b = j ? w(y) : 1 - w(y), d = k ? w(z) : 1 - w(z); o.x += v * (i ? 1 : -1) * dw(x) * b * d; o.y += v * a * (j ? 1 : -1) * dw(y) * d; o.z += v * a * b * (k ? 1 : -1) * dw(z); }
  return o;
}

struct Weather {  // the coarse air, brought to our sheets
  int nlat = 0, nlon = 0; double time = 0; F e, n, rise, warm, wet, lnp, ts, hill, rain;  // [lat][lon][sheet], rain in mm/h; warm is the temperature the air would have at 10^5 Pa
};

struct Sky {
  World& world; const ClimateRules& c; const CloudRules& r; const Grid& grid; const int64_t n, w, cells; const double kappa, eps;
  double mid[M], edge[M + 1]; float exner[M];  // exner: sigma^kappa
  F warm, wet, nwarm, nwet, low, rainy, power, push, hill, luck, heaps, heap_base, heap_top, shower, share;  // [face][y][x][sheet] with borders; for each cell: the ground that the air feels, in m, pressure on it, rain of late, J/kg that lift a parcel there, and in the country round it; where wet air happens to rise, -1 to 1; share of the cell under small heaps, their base and top in m above the ground; rain in mm/h, and by how much what the sheets let fall is made larger to be the rain of the coarse air
  std::span<float> ground, water; struct Copy { int64_t to; int64_t from[16]; float weight[16]; }; vector<Copy> border;

  Sky(World& wo, const ClimateRules& cl, const CloudRules& ru) : world(wo), c(cl), r(ru), grid(wo.grid), n(grid.n), w(n + 2 * H), cells(grid.cells), kappa(cl.gas / cl.heat), eps(cl.gas / cl.vapour), ground(wo.field("ground")), water(wo.field("water")) {
    for (int k = 0; k <= M; k++) { double s = double(k) / M; edge[k] = 0.1 + 0.9 * s * (1.6 - 0.6 * s); }
    for (int k = 0; k < M; k++) { mid[k] = (edge[k] + edge[k + 1]) / 2; exner[k] = float(std::pow(mid[k], kappa)); }
    warm.assign(size_t(6 * w * w * M), 0); wet = nwarm = nwet = warm; low.assign(size_t(cells), 0); rainy = power = push = hill = luck = heaps = heap_base = heap_top = shower = low; share = F(size_t(cells), 1.f);
    // The border of a face lies on its neighbours, between their cells: remember where to read.
    for (int f = 0; f < 6; f++) for (int64_t y = -H; y < n + H; y++) for (int64_t x = -H; x < n + H; x++) {
      if (x >= 0 && y >= 0 && x < n && y < n) continue;
      Copy q; q.to = at(f, x, y); FacePoint p = locate(direction(f, (2 * double(x) + 1) / double(n) - 1, (2 * double(y) + 1) / double(n) - 1));
      double fx = (p.a + 1) * double(n) / 2 - 0.5, fy = (p.b + 1) * double(n) / 2 - 0.5; int64_t ix = std::clamp<int64_t>(int64_t(std::floor(fx)), 1, n - 3), iy = std::clamp<int64_t>(int64_t(std::floor(fy)), 1, n - 3);
      float wx[4], wy[4]; cubic(float(fx - double(ix)), wx); cubic(float(fy - double(iy)), wy);
      for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { q.from[j * 4 + i] = at(p.face, ix + i - 1, iy + j - 1); q.weight[j * 4 + i] = wx[i] * wy[j]; }
      border.push_back(q);
    }
  }
  int64_t at(int f, int64_t x, int64_t y) const { return ((f * w + y + H) * w + x + H) * M; }
  static void cubic(float x, float* o) { o[0] = -x * (x - 1) * (x - 2) / 6; o[1] = (x + 1) * (x - 1) * (x - 2) / 2; o[2] = -(x + 1) * x * (x - 2) / 2; o[3] = (x + 1) * x * (x - 1) / 6; }
  void borders(F& f) const {
#pragma omp parallel for schedule(static)
    for (size_t b = 0; b < border.size(); b++) { const Copy& q = border[b]; float o[M] = {0}; for (int i = 0; i < 16; i++) { const float* s = &f[size_t(q.from[i])]; for (int k = 0; k < M; k++) o[k] += q.weight[i] * s[k]; } std::copy(o, o + M, &f[size_t(q.to)]); }
  }
  float full(float t, float p) const { float e = 610.78f * quick_exp(float(c.latent / c.vapour) * (1 / 273.15f - 1 / t)); return e >= p ? 1.f : float(eps) * e / (p - (1 - float(eps)) * e); }

  Weather read(int number) const {
    std::ifstream in(weather_path(world, number), std::ios::binary); WeatherHead h; if (!in.read(reinterpret_cast<char*>(&h), sizeof h)) throw std::runtime_error("no weather " + weather_path(world, number));
    auto get = [&](size_t size) { F f(size); in.read(reinterpret_cast<char*>(f.data()), std::streamsize(size * 4)); if (!in) throw std::runtime_error("short weather file"); return f; };
    Weather a; a.nlat = h.nlat; a.nlon = h.nlon; a.time = h.time; size_t g = size_t(h.nlat) * size_t(h.nlon), L = size_t(h.layers); get(size_t(h.nlat)); F sm = get(L), se = get(L + 1); a.hill = get(g); a.lnp = get(g); a.ts = get(g);
    F e = get(g * L), no = get(g * L), up = get(g * L), t = get(g * L), q = get(g * L); a.rain = get(g); smooth(a, a.rain, 8); for (F* f : {&a.e, &a.n, &a.rise, &a.warm, &a.wet}) f->assign(g * M, 0);
#pragma omp parallel for
    for (size_t i = 0; i < g; i++) { const float ps = std::exp(a.lnp[i]);
      for (int k = 0; k < M; k++) {
        size_t j = 0; while (j + 2 < L && sm[j + 1] < mid[k]) j++; const float x = std::clamp(float((std::log(mid[k]) - std::log(sm[j])) / (std::log(sm[j + 1]) - std::log(sm[j]))), 0.f, 1.2f); const size_t u = i * L + j, v = u + 1, o = i * M + size_t(k);
        a.e[o] = e[u] + x * (e[v] - e[u]); a.n[o] = no[u] + x * (no[v] - no[u]); auto heat = [&](size_t at, float s) { return t[at] * std::pow(1e5f / (ps * s), float(kappa)); };
        const float h0 = heat(u, sm[j]), h1 = heat(v, sm[j + 1]); a.warm[o] = h0 + x * (h1 - h0);
        const float p = ps * float(mid[k]), r0 = q[u] / full(t[u], ps * sm[j]), r1 = q[v] / full(t[v], ps * sm[j + 1]); a.wet[o] = std::clamp(r0 + x * (r1 - r0), 0.f, 1.f) * full(a.warm[o] * std::pow(p / 1e5f, float(kappa)), p);  // relative wetness is what stays smooth with height
        size_t b = 0; while (b + 1 < L && se[b + 1] < mid[k]) b++; const float below = up[i * L + b], above = b ? up[i * L + b - 1] : 0; a.rise[o] = above + (below - above) * float((mid[k] - se[b]) / (se[b + 1] - se[b]));
      } }
    // Rain in the coarse air makes up and down stripes as wide as its grid allows, whatever its grid: four passes of (1 2 1) take the last few wave lengths out.
    smooth(a, a.rise, 4); return a;
  }
  static void smooth(const Weather& a, F& f, int passes) {
    const size_t deep = f.size() / size_t(a.nlat) / size_t(a.nlon); F next(f.size());
    for (int pass = 0; pass < passes; pass++) {
#pragma omp parallel for
      for (int j = 0; j < a.nlat; j++) for (int i = 0; i < a.nlon; i++) { float* o = &next[(size_t(j) * size_t(a.nlon) + size_t(i)) * deep]; std::fill(o, o + deep, 0.f);
        for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) { const float part = float((2 - std::abs(y)) * (2 - std::abs(x))) / 16, *p = &f[(size_t(std::clamp(j + y, 0, a.nlat - 1)) * size_t(a.nlon) + size_t((i + x + a.nlon) % a.nlon)) * deep]; for (size_t k = 0; k < deep; k++) o[k] += part * p[k]; } }
      std::swap(f, next); }
  }
  // The coarse air knows how much rain falls over some 200 km: what its water balance allows. The sheets only know where. So that both are the same water, what the sheets let fall is made larger or smaller.
  void share_rain(const Weather& a) {
    const size_t g = size_t(a.nlat) * size_t(a.nlon); F fell(g, 0.f), size(g, 0.f);
    for (int64_t i = 0; i < cells; i++) { const size_t c = spot(a, grid.middle(i)).c[5]; const float w = float(grid.area(i)); fell[c] += w * shower[size_t(i)]; size[c] += w; }
    smooth(a, fell, 8); smooth(a, size, 8); for (size_t c = 0; c < g; c++) fell[c] = std::min(20.f, a.rain[c] * size[c] / std::max(fell[c], 1e-3f * size[c]));
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < cells; i++) { share[size_t(i)] = one(spot(a, grid.middle(i)), fell); shower[size_t(i)] *= share[size_t(i)]; }
  }

  // Smooth reading of the coarse air (cubic B-spline), so that its grid never shows.
  struct Spot { size_t c[16]; float w[16]; };
  Spot spot(const Weather& a, V3 d) const {
    double la = std::asin(std::clamp(d.z, -1.0, 1.0)), x = std::atan2(d.y, d.x) / (2 * M_PI) * a.nlon, y = (la / M_PI + 0.5) * (a.nlat + 0.5) - 0.75; int xi = int(std::floor(x)), yi = int(std::floor(y)); float wx[4], wy[4];
    auto spline = [](float t, float* o) { o[0] = (1 - t) * (1 - t) * (1 - t) / 6; o[1] = (3 * t * t * t - 6 * t * t + 4) / 6; o[2] = (-3 * t * t * t + 3 * t * t + 3 * t + 1) / 6; o[3] = t * t * t / 6; }; spline(float(x - xi), wx); spline(float(y - yi), wy);
    Spot s; for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { int jj = yi + j - 1, ii = xi + i - 1; if (jj < 0) { jj = -1 - jj; ii += a.nlon / 2; } if (jj >= a.nlat) { jj = 2 * a.nlat - 1 - jj; ii += a.nlon / 2; } s.c[j * 4 + i] = size_t(jj) * size_t(a.nlon) + size_t(((ii % a.nlon) + a.nlon) % a.nlon); s.w[j * 4 + i] = wx[i] * wy[j]; }
    return s;
  }
  static void sum(const Spot& s, const F& f, float* o) { std::fill(o, o + M, 0.f); for (int i = 0; i < 16; i++) { const float *p = &f[s.c[i] * M], q = s.w[i]; for (int k = 0; k < M; k++) o[k] += q * p[k]; } }
  static float one(const Spot& s, const F& f) { float o = 0; for (int i = 0; i < 16; i++) o += s.w[i] * f[s.c[i]]; return o; }
  float pressure(const Weather& a, const Spot& s, float lowest, int64_t i) const { return std::exp(one(s, a.lnp) - float(c.gravity) * (hill[size_t(i)] - one(s, a.hill)) / (float(c.gas) * lowest)); }

  // Cloud water in a cell whose vapour is a little uneven (Smith 1990), and the share of the cell it covers.
  float cloud(float heat, float total, float p, float ex, float& t, float& cover, float& missing) const {
    missing = 0; const float tl = heat * ex, q = full(tl, p), lc = float(c.latent / c.heat), a = 1 / (1 + lc * q * float(c.latent / c.vapour) / (tl * tl)), s = a * (total - q), b = a * float(r.uneven) * q; float l;
    if (s <= -b) { cover = 0; l = 0; missing = -b - s; } else if (s >= b) { cover = 1; l = s; } else { cover = (s + b) / (2 * b); l = (s + b) * (s + b) / (4 * b); }
    t = tl + lc * l; return l;
  }

  // Mean of a cell and its neighbours, over about 3 cells more with each pass.
  void spread(F& f, F& room, int passes) const {
    for (int p = 0; p < passes; p++) {
#pragma omp parallel for schedule(static)
      for (int64_t i = 0; i < cells; i++) { const Cell q = grid.cell(i); const bool inside = q.x > 0 && q.y > 0 && q.x < n - 1 && q.y < n - 1; float o = 0;
        for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) o += float((2 - std::abs(x)) * (2 - std::abs(y))) * f[size_t(inside ? i + y * n + x : grid.index(wrap(n, {q.face, q.x + x, q.y + y})))]; room[size_t(i)] = o / 16; }
      std::swap(f, room);
    }
  }

  int around(double km) const { const double c = M_PI / 2 / double(n) * grid.radius / 1000; return std::max(1, int(std::lround(2 * km * km / (c * c)))); }  // passes of spread() for a reach of so many km

  void start(const Weather& a) {
    for (int64_t i = 0; i < cells; i++) hill[size_t(i)] = std::max(0.f, ground[size_t(i)]);
    F room(hill.size()); spread(hill, room, around(40));  // air flows over ranges, not into every valley
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < cells; i++) { Cell q = grid.cell(i); auto s = spot(a, grid.middle(i)); int64_t o = at(q.face, q.x, q.y); sum(s, a.warm, &warm[size_t(o)]); sum(s, a.wet, &wet[size_t(o)]); }
  }

  // Wind of the eddies that the coarse air is too coarse for: from twice its shortest wave down to four cells, 2 m/s at 100 km, falling with the cube root of their size as measured on Earth. Turns round, never gathers.
  V3 eddies(const Weather& a, V3 here, int height) const {
    V3 o{0, 0, 0}; const double cell = M_PI / 2 / double(n) * grid.radius; int nr = 0;
    for (double wave = 6 * M_PI * grid.radius / a.nlon; wave > 4 * cell; wave /= 2, nr++) { const double speed = 2 * std::cbrt(wave / 1e5), turn = a.time * speed / wave; o = o + slope(here * (2 * grid.radius / wave) + V3{turn + 37 * nr, 91.7 * height, 0.6 * turn}) * (speed / 0.9); }
    return V3{here.y * o.z - here.z * o.y, here.z * o.x - here.x * o.z, here.x * o.y - here.y * o.x};
  }

  void step(const Weather& a, double dt) {
    borders(warm); borders(wet); const float d = float(dt);
    // Air over warm ground turns over in groups of all sizes from 45 to 720 km, the wider the stronger with the cube root of their size, new ones at every step.
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < cells; i++) { const V3 here = grid.middle(i); float sum = 0, size = 45; for (uint64_t k = 0; k < 5; k++, size *= 2) sum += std::cbrt(size / 45) * hills(here * (grid.radius / 1000 / size), stir(uint64_t(std::llround(a.time)) + k)); luck[size_t(i)] = std::clamp(0.41f * sum, -1.5f, 1.5f); }
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < cells; i++) {
      const Cell cell = grid.cell(i); const V3 here = grid.middle(i), east = Grid::east(here), north = Grid::north(here); auto s = spot(a, here);
      float e[M], no[M], rise[M], cw_[M], cq[M], heat[M], q[M]; sum(s, a.e, e); sum(s, a.n, no); sum(s, a.rise, rise); sum(s, a.warm, cw_); sum(s, a.wet, cq);
      for (int h = 0; h < 3; h++) { const V3 eddy = eddies(a, here, h); const float ee = float(dot(eddy, east)), en = float(dot(eddy, north)); for (int k = 0; k < M; k++) { const float share = std::max(0.f, 1 - std::fabs(float(mid[k]) * 3 - 0.6f - float(h))); e[k] += share * ee; no[k] += share * en; } }
      // Where was this air one step ago?
      float fxs[M], fys[M]; const float half = float(n) / 2, shift = half - 0.5f + H, hop = float(dt / grid.radius); int faces[M]; const V3 N = FACE_N[cell.face], U = FACE_U[cell.face], V = FACE_V[cell.face];
      { const float hn = float(dot(here, N)), hu = float(dot(here, U)), hv = float(dot(here, V)), en = float(dot(east, N)), eu = float(dot(east, U)), ev = float(dot(east, V)), nn = float(dot(north, N)), nu = float(dot(north, U)), nv = float(dot(north, V));
#pragma omp simd
        for (int k = 0; k < M; k++) { const float m = 1 / (hn - hop * (e[k] * en + no[k] * nn)); fxs[k] = quick_atan((hu - hop * (e[k] * eu + no[k] * nu)) * m) * 1.27323954f; fys[k] = quick_atan((hv - hop * (e[k] * ev + no[k] * nv)) * m) * 1.27323954f; } }
      for (int k = 0; k < M; k++) { faces[k] = cell.face; if (std::fabs(fxs[k]) > 1 || std::fabs(fys[k]) > 1) { const FacePoint was = locate(here - (east * e[k] + north * no[k]) * (dt / grid.radius)); faces[k] = was.face; fxs[k] = float(was.a); fys[k] = float(was.b); } }
      for (int k = 0; k < M; k++) {
        const float fx = fxs[k] * half + shift, fy = fys[k] * half + shift; const int64_t ix = std::clamp<int64_t>(int64_t(fx), 1, w - 3), iy = std::clamp<int64_t>(int64_t(fy), 1, w - 3);
        float wx[4], wy[4]; cubic(std::clamp(fx - float(ix), 0.f, 1.f), wx); cubic(std::clamp(fy - float(iy), 0.f, 1.f), wy); const int64_t b = ((faces[k] * w + iy) * w + ix) * M + k;
        auto look = [&](const F& f) { float o = 0; for (int j = 0; j < 4; j++) { const float* p = &f[size_t(b + (j - 1) * w * M)]; o += wy[j] * (wx[0] * p[-M] + wx[1] * p[0] + wx[2] * p[M] + wx[3] * p[2 * M]); } const float *p = &f[size_t(b)], *l = p + w * M; return std::clamp(o, std::min({p[0], p[M], l[0], l[M]}), std::max({p[0], p[M], l[0], l[M]})); };
        heat[k] = look(warm); q[k] = look(wet);
      }
      // Up and down.
      { float h0[M], q0[M]; std::copy(heat, heat + M, h0); std::copy(q, q + M, q0);
        for (int k = 0; k < M; k++) { const float back = std::clamp(-rise[k] * d, -0.03f, 0.03f), to = float(mid[k]) + back; int j = k; while (j > 0 && mid[j] > to) j--; while (j < M - 2 && mid[j + 1] <= to) j++; j = std::min(j, M - 2); const float x = std::clamp(float((to - mid[j]) / (mid[j + 1] - mid[j])), 0.f, 1.f); heat[k] = h0[j] + x * (h0[j + 1] - h0[j]); q[k] = q0[j] + x * (q0[j + 1] - q0[j]); } }
      const float ps = pressure(a, s, a.ts[s.c[5]], i); low[size_t(i)] = ps; const float all = std::pow(ps / 1e5f, float(kappa));  // times exner[k]: from the temperature at 10^5 Pa to the real one
      const bool sea = water[size_t(i)] > 1 && ground[size_t(i)] < 0; const float skin = one(s, a.ts) / all;
      for (int k = 0; k < M; k++) { const float lean = std::min(1.f, d / float(mid[k] > 0.85 ? r.hold / 4 : r.hold)); heat[k] += lean * (cw_[k] - heat[k]); q[k] += lean * (cq[k] - q[k]); }
      // Air warmed from below turns over until it meets a warmer lid.
      { float h = heat[M - 1] + 0.3f * std::max(0.f, skin - heat[M - 1]), m = float(edge[M] - edge[M - 1]), qa = q[M - 1]; if (sea) qa += 0.05f * std::max(0.f, 0.85f * full(one(s, a.ts), ps) - qa); h *= m; qa *= m; int top = M - 1;
        // Above the first warmer lid the mixed air eats its way up slowly. What it takes in an hour grows with the lid, never falls with it: else every sheet tips over to in or out, and low clouds show contour lines.
        float part[M]; for (part[top] = 1; top > M / 3; top--) { const float lid = std::max(0.f, heat[top - 1] - h / m), eat = (1 - std::exp(-d / 7200)) / (1 + lid), p = part[top] * std::max(eat, 1 - lid / 0.05f), x = p * float(edge[top] - edge[top - 1]); if (p < 0.01f) break; part[top - 1] = p; h += heat[top - 1] * x; qa += q[top - 1] * x; m += x; }
        heat[M - 1] = h / m; q[M - 1] = qa / m; for (int k = top; k < M - 1; k++) { heat[k] += part[k] * (h / m - heat[k]); q[k] += part[k] * (qa / m - q[k]); }
        // The turning comes in cells: wet air goes up in some places, dry air from above the lid comes down between them.
        if (top > 0) { const float gap = std::max(0.f, qa / m - q[top - 1]), lucky = luck[size_t(i)] * std::min(1.5f, std::sqrt(d / 1800)); for (int k = top; k < M - 1; k++) { const float high = float((mid[M - 1] - mid[k]) / (mid[M - 1] - mid[top] + 1e-6)); q[k] += 0.5f * part[k] * high * gap * lucky; } } }
      // Towers: a wet parcel that stays warmer than the air around it carries water up and spreads it below its top.
      { float t = heat[M - 1], v = q[M - 1], sum = 0, best = 0; int top = -1, wetted = -1; float parcel[M], in[M], reach = 0; const float lc = float(c.latent / c.heat);
        for (int k = M - 1; k >= 0; k--) { const float p = ps * float(mid[k]), ex = all * exner[k]; float tl = t * ex, l = 0; for (int it = 0; it < 3; it++) { const float tt = tl + lc * l, f = full(tt, p); l = std::max(0.f, l + (v - l - f) / (1 + lc * f * float(c.latent / c.vapour) / (tt * tt))); }
          if (l > 0 && wetted < 0) wetted = k; parcel[k] = tl + lc * l; const float lift = (parcel[k] - heat[k] * ex) / (heat[k] * ex); sum += lift * float(c.gas) * heat[k] * ex * float((edge[k + 1] - edge[k]) / mid[k]); if (lift > 0 && sum > 0) { top = k; best = std::max(best, sum); } if (sum < -60) break; }
        // How far a sheet takes part follows from how much warmer the parcel is there, so tops have no steps.
        if (top >= 0) for (int k = M - 1; k >= top; k--) { in[k] = std::clamp((parcel[k] - heat[k] * all * exner[k]) / 0.6f, 0.f, 1.f); reach += in[k] * float(edge[k + 1] - edge[k]); }
        // Small heaps: a parcel that makes cloud and still rises there. How much of the cell they cover follows from how wet the air is at their base (Cuijpers and Bechtold 1995).
        { float& c0 = heaps[size_t(i)]; c0 = 0; if (wetted > 0 && reach > 0) { const float t0 = t * all * exner[M - 1], near = std::min(1.f, v / full(t0, ps * float(mid[M - 1]))), dew = 1 / (1 / (t0 - 55) - std::log(near) / 2840) + 55, base = float(c.heat / c.gravity) * (t0 - dew), up = reach - base / (34 * t0);
            if (up > 0) { const float at = 1 - base / (34 * t0); int k = M - 2; while (k > 0 && mid[k] > at) k--; const float x = std::clamp((at - float(mid[k])) / float(mid[k + 1] - mid[k]), 0.f, 1.f), wetness = (q[k] + x * (q[k + 1] - q[k])) / full((heat[k] + x * (heat[k + 1] - heat[k])) * all * std::pow(at, float(kappa)), ps * at);
              c0 = std::clamp(0.5f + 0.36f * std::atan(1.55f * (wetness - 1) / 0.15f), 0.f, 1.f) * std::min(1.f, up / 0.04f); heap_base[size_t(i)] = base; heap_top[size_t(i)] = base + up * 34 * t0; } } }
        shower[size_t(i)] = 0; const float per_hour = ps / float(c.gravity) * 3600 / d;  // from a share of the air to mm/h
        const float deep = std::clamp((reach - 0.10f) / 0.10f, 0.f, 1.f); power[size_t(i)] = best * deep; const float driven = push[size_t(i)];  // rising air pulls in the country round it: towers stand in groups, not each for itself
        float& busy = rainy[size_t(i)]; busy *= std::exp(-d / 5400);
        if (deep > 0 && driven > 0) { const float go = 1 - std::exp(-d / 7200 * std::min(2.f, driven / 800) * std::clamp(driven / 150 - 0.5f, 0.f, 1.f) * deep); busy = std::max(busy, go * std::min(1.f, driven / 1500));
          for (int k = top; k < M - 3; k++) { const float p = ps * float(mid[k]), ex = all * exner[k], f = full(heat[k] * ex, p), high = std::clamp(float(mid[M - 1] - mid[k]) / reach, 0.f, 1.f), want = f * (0.5f + 0.6f * high * high * high * high); heat[k] += 0.5f * go * in[k] * std::max(0.f, parcel[k] / ex * 0.998f - heat[k]); q[k] += go * in[k] * std::max(0.f, want - q[k]); }
          for (int k = M - 3; k < M; k++) { shower[size_t(i)] += 0.25f * go * q[k] * float(edge[k + 1] - edge[k]) * per_hour; q[k] *= 1 - 0.25f * go; heat[k] -= 1.5f * go; }
          // For ten parts of rain one of ice leaves the towers under their top and is blown away as a veil.
          const int roof = std::min(top + 3, M - 3); for (int k = top; k < roof; k++) q[k] += 0.1f * shower[size_t(i)] * share[size_t(i)] / per_hour / float(edge[size_t(roof)] - edge[top]); }  // rain cools the air at the ground, which then has to recover
      }
      // Drops run together to drizzle, falling rain and snow sweep up more of them (Khairoutdinov and Kogan 2000, with the factors 3.2 and 1.2 of Morrison and Gettelman 2008 for cells that are not even). Crystals sink, the faster the more there are (Heymsfield and Donner 1990), through as many sheets as they reach, and are lost to the vapour in dry air.
      // The top of a cloud of drops loses heat to space, 75 W/m2 under dry air and less under damp air or other cloud. That keeps a closed deck cold, stirred and closed, while a gap warms and stays open: decks have borders.
      float sinking = 0, falling = 0, open = 1, damp = 0; const float many = std::pow(sea ? 80.f : 250.f, -1.79f);  // kg/m2 in this step; drops in each cm3
      for (int k = 0; k < M; k++) { const float p = ps * float(mid[k]), ex = all * exner[k], load = float(edge[k + 1] - edge[k]) * ps / float(c.gravity); q[k] += sinking / load; sinking = 0; const float above = damp; damp += q[k] * load;
        float t, cover, dry; const float l = cloud(heat[k], q[k], p, ex, t, cover, dry); if (l <= 0) continue;
        const float dense = p / (float(c.gas) * t), frozen = std::clamp((263 - t) / 25, 0.f, 1.f), ice = l * frozen, drops = l - ice, inside = drops / cover;
        const float down = 3.29f * std::pow(dense * ice / cover, 0.16f) * d * dense / load, out = ice * down / (1 + down);
        const float rain = falling / (d * dense * 5), rate = 4320 * many * std::pow(inside, 1.47f) + 80 * std::pow(inside, 0.15f) * std::pow(rain, 1.15f), run = drops * (1 - std::exp(-rate * d));
        q[k] -= out + run; heat[k] += float(c.latent / c.heat) * (out + run) / ex; falling += run * load; (t < 263 && k + 1 < M ? sinking : falling) += out * load;
        const float shut = cover * (1 - quick_exp(-1.5f * inside * load / (1000 * float(r.drop)))); heat[k] -= 75 * quick_exp(-above / 40) * open * shut * d / (float(c.heat) * load * ex); open *= 1 - cover * (1 - quick_exp(-1.5f * l / cover * load / (1000 * float(r.drop)))); }
      shower[size_t(i)] += (falling + sinking) * 3600 / d;
      const int64_t o = at(cell.face, cell.x, cell.y); std::copy(heat, heat + M, &nwarm[size_t(o)]); std::copy(q, q + M, &nwet[size_t(o)]);
    }
    std::swap(warm, nwarm); std::swap(wet, nwet); push = power; F room(power.size()); spread(push, room, around(25));
  }

  // Extinction in 1/m of drops and ice at a height above the sea, smooth between the sheets, so that a cloud has a base and a top and not a flat step.
  struct Column { float z[M], heat[M], q[M]; float busy, all; };
  Column column(int64_t i) const { const Cell cell = grid.cell(i); Column o; const int64_t b = at(cell.face, cell.x, cell.y); const float ps = low[size_t(i)]; float z = hill[size_t(i)], last = ps; o.all = std::pow(ps / 1e5f, float(kappa)); for (int k = M - 1; k >= 0; k--) { o.heat[k] = warm[size_t(b + k)]; o.q[k] = wet[size_t(b + k)]; const float p = ps * float(mid[k]), t = o.heat[k] * o.all * exner[k]; z += float(c.gas) * t / float(c.gravity) * std::log(last / p); o.z[k] = z; last = p; } o.busy = rainy[size_t(i)]; return o; }
  // Clear air gives a value below 0: the cloud that the missing water would make. Returns the share of the cell that is cloudy at this height.
  float light(const Column& a, int64_t i, float z, float& drops, float& ice) const {
    drops = ice = -1; if (z < a.z[M - 1] || z > a.z[0]) return 0; int k = M - 1; while (k > 1 && a.z[k - 1] < z) k--; const float x = (z - a.z[k]) / (a.z[k - 1] - a.z[k]), heat = a.heat[k] + x * (a.heat[k - 1] - a.heat[k]), q = a.q[k] + x * (a.q[k - 1] - a.q[k]), p = low[size_t(i)] * float(mid[k]) * std::pow(float(mid[k - 1] / mid[k]), x);
    float t, cover, dry; const float l = cloud(heat, q, p, a.all * (exner[k] + x * (exner[k - 1] - exner[k])), t, cover, dry); if (l <= 0) { drops = ice = -1.5f * dry * p / (float(c.gas) * t) / (1000 * float(r.drop)); return 0; } const float mass = l * p / (float(c.gas) * t), frozen = std::clamp((263 - t) / 25, 0.f, 1.f); drops = 1.5f * mass * (1 - frozen) / (1000 * float(r.drop)); ice = 1.5f * mass * frozen / (917 * float(r.crystal)); return cover;
  }
  // The clouds under 5 km and those above, each as one deck: what the finer clouds near a player grow from. Its base and top are those of an even layer with the same middle and the same spread of cloud, so that a thin film far above a deck does not lift its top in one step.
  void decks(const Weather& air, const std::string& moment) {
    std::vector<std::span<float>> o; for (const std::string& name : DECKS) o.push_back(world.field(name + moment));
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < cells; i++) {
      const Column a = column(i); float cover[2] = {}, base[2] = {}, top[2] = {}, thickness[2] = {}, first[2] = {}, second[2] = {}, lid = 0, thaw = 0; const float foot = hill[size_t(i)];
      auto add = [&](int d, float dark, float z, float deep) { thickness[d] += dark; first[d] += dark * z; second[d] += dark * (z * z + deep * deep / 12); };  // heights over the foot: small numbers keep their digits
      for (int k = M - 2; k >= 0; k--) {  // upwards
        if (a.z[k] < foot + 4000) lid = std::max(lid, a.heat[k] - a.heat[k + 1]);
        if (a.heat[k + 1] * a.all * exner[k + 1] > 273.15f) thaw = a.z[k + 1];
        for (int p = 2; p >= 0; p--) { const float dz = (a.z[k] - a.z[k + 1]) / 3, z = a.z[k] - (float(p) + 0.5f) * dz; float w1, w2; const float part = light(a, i, z, w1, w2); if (part <= 0) continue; const int d = z > 5000; cover[d] = std::max(cover[d], part); add(d, (std::max(w1, 0.f) + std::max(w2, 0.f)) * dz, z - foot, dz); }
      }
      if (const float h = heaps[size_t(i)]; h > 0) { const float lo = heap_base[size_t(i)], hi = heap_top[size_t(i)]; add(0, h * 1.5f * HEAP / (1000 * float(r.drop)) * (hi - lo), (lo + hi) / 2, hi - lo); cover[0] = 1 - (1 - cover[0]) * (1 - h); }
      for (int d = 0; d < 2; d++) if (thickness[d] > 0) { const float middle = first[d] / thickness[d], half = std::sqrt(3 * std::max(0.f, second[d] / thickness[d] - middle * middle)); base[d] = foot + std::max(0.f, middle - half); top[d] = foot + middle + half; }
      const auto s = spot(air, grid.middle(i)); float e[M], no[M]; sum(s, air.e, e); sum(s, air.n, no); auto sheet = [&](float z) { int k = M - 1; while (k > 0 && a.z[k] < z) k--; return k; }; const int k0 = sheet(cover[0] > 0 ? base[0] : foot + 800), k1 = sheet(cover[0] > 0 ? top[0] : foot + 1500), k2 = sheet(cover[1] > 0 ? (base[1] + top[1]) / 2 : 9000);
      const float all[] = {cover[0], base[0], top[0], cover[0] > 0 ? thickness[0] / cover[0] : 0, cover[1], base[1], top[1], cover[1] > 0 ? thickness[1] / cover[1] : 0, e[k0], no[k0], e[k1], no[k1], e[k2], no[k2], shower[size_t(i)], lid, thaw};
      for (size_t f = 0; f < DECKS.size(); f++) o[f][size_t(i)] = all[f];
    }
  }
  void write(const Weather& air, int number, bool blocks) {
    const std::string moment = blocks ? "_" + std::to_string(number) : ""; auto thick = world.field("cloud_thick" + moment), top = world.field("cloud_top" + moment); std::ranges::copy(heaps, world.field("heap_cover" + moment).begin()); std::ranges::copy(heap_base, world.field("heap_base" + moment).begin()); std::ranges::copy(heap_top, world.field("heap_top" + moment).begin());
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < cells; i++) { const Column a = column(i); float sum = 0, seen = 0; 
      for (int k = 0; k + 1 < M; k++) for (int p = 0; p < 3; p++) {  // three looks between two sheets: looks at fixed heights would show steps where a low cloud is thin
        const float dz = (a.z[k] - a.z[k + 1]) / 3, z = a.z[k] - (float(p) + 0.5f) * dz; float w1, w2; light(a, i, z, w1, w2); const float more = (std::max(w1, 0.f) + std::max(w2, 0.f)) * dz; if (sum < 1 && sum + more >= 1) seen = z + dz * (0.5f - (1 - sum) / more); sum += more; } thick[size_t(i)] = sum; top[size_t(i)] = seen; }
    if (const int layers = int(r.heights.size()) - 1; layers > 0) {
      std::vector<std::span<float>> drops, ice; for (int k = 0; k < layers; k++) { drops.push_back(world.field("drops_" + std::to_string(k) + moment)); ice.push_back(world.field("ice_" + std::to_string(k) + moment)); }
      auto thaw = world.field("thaw" + moment); std::ranges::copy(shower, world.field("shower" + moment).begin());
#pragma omp parallel for schedule(static)
      for (int64_t i = 0; i < cells; i++) {
        const Column a = column(i); F w(drops.size(), 0.f), f(drops.size(), 0.f); float zero = 0;
        for (int k = 0; k + 1 < M; k++) { if (a.heat[k + 1] * a.all * exner[k + 1] > 273.15f) zero = std::max(zero, a.z[k + 1]);
          for (int p = 0; p < 6; p++) { const float dz = (a.z[k] - a.z[k + 1]) / 6, z = a.z[k] - (float(p) + 0.5f) * dz; int o = 0; while (o < layers && z >= r.heights[size_t(o) + 1]) o++; if (o == layers) continue; float d1, d2; light(a, i, z, d1, d2); const float part = dz / float(r.heights[size_t(o) + 1] - r.heights[size_t(o)]); w[size_t(o)] += std::max(d1, 0.f) * part; f[size_t(o)] += std::max(d2, 0.f) * part; } }
        for (int k = 0; k < layers; k++) { const float lo = float(r.heights[size_t(k)]), hi = float(r.heights[size_t(k) + 1]), base = hill[size_t(i)] + heap_base[size_t(i)], top_ = hill[size_t(i)] + heap_top[size_t(i)], in = std::max(0.f, std::min(hi, top_) - std::max(lo, base)) / (hi - lo);
          drops[size_t(k)][size_t(i)] = w[size_t(k)] * float(r.drop) * 1e6f / 1.5f + 1000 * HEAP * heaps[size_t(i)] * in; ice[size_t(k)][size_t(i)] = f[size_t(k)] * float(r.crystal) * 917e3f / 1.5f; }
        thaw[size_t(i)] = zero;
      }
      decks(air, moment);
    }
    if (!blocks) return;
    const int level = grid.level; const int64_t across = int64_t(1) << level;
#pragma omp parallel for schedule(dynamic) collapse(3)
    for (int f = 0; f < 6; f++) for (int64_t ty = 0; ty < across; ty++) for (int64_t tx = 0; tx < across; tx++) {
      AirHead h; h.planet = grid.planet; h.face = uint8_t(f); h.level = uint8_t(level); h.x = uint32_t(tx); h.y = uint32_t(ty); h.kinds = 1 << DROPS | 1 << ICE_CRYSTALS; h.layers = 72; h.floor = 0; h.step = 250; h.time = air.time;
      constexpr int S = 258, T = 74; auto spot_of = [](int x, int y, int z) { return size_t(((z + 1) * S + y + 1) * S + x + 1) * 2; };  // one cell more on every side
      F both(size_t(S * S * T * 2)); for (int y = -1; y < S - 1; y++) for (int x = -1; x < S - 1; x++) { const int64_t i = grid.index(wrap(n, {f, tx * 256 + x, ty * 256 + y})); const Column a = column(i); for (int z = -1; z < T - 1; z++) { float* o = &both[spot_of(x, y, z)]; light(a, i, float(z) * 250, o[0], o[1]); } }
      AirBlock b; b.fill(h, [&](int kind, int x, int y, int z) { return both[spot_of(x, y, z) + (kind == ICE_CRYSTALS)]; }, [&](int x, int y, int z, float* v) {
        const int64_t gx = tx * 256 + x, gy = ty * 256 + y, i = grid.index(wrap(n, {f, gx, gy})); const V3 here = grid.middle(i), along = unit(cell_direction(n, {f, gx + 1, gy}) - cell_direction(n, {f, gx - 1, gy})), up = unit(cell_direction(n, {f, gx, gy + 1}) - cell_direction(n, {f, gx, gy - 1}));
        const Column a = column(i); int k = M - 1; while (k > 0 && a.z[k] < float(z) * 250) k--; const auto s = spot(air, here); float e = 0, no = 0; for (int p = 0; p < 16; p++) { e += s.w[p] * air.e[s.c[p] * M + size_t(k)]; no += s.w[p] * air.n[s.c[p] * M + size_t(k)]; }
        const V3 w = Grid::east(here) * e + Grid::north(here) * no; const float c = float(dot(along, up)), a1 = float(dot(w, along)), b1 = float(dot(w, up)), q = 1 / (1 - c * c); v[0] = (a1 - c * b1) * q; v[1] = (b1 - c * a1) * q; v[2] = v[3] = 0;  // the lines of a face do not cross at right angles. No small eddies: cells far wider than high hold flat motion, which `Eddies` is not
      });
      b.write(air_path(world, f, tx, ty, number));
    }
  }
};
}  // namespace

double clouds_second(World& world) { std::ifstream in(world.path("cloud_state"), std::ios::binary); double t; return in.read(reinterpret_cast<char*>(&t), 8) ? t : -1; }
void clouds(World& world, const ClimateRules& climate, const CloudRules& rules, int first, int last, int keep) {
  Sky sky(world, climate, rules); Weather a = sky.read(first); sky.start(a);
  const std::string kept = world.path("cloud_state"); const std::vector<F*> sheets = {&sky.warm, &sky.wet, &sky.low, &sky.rainy, &sky.push, &sky.share};
  if (clouds_second(world) == a.time) { std::ifstream in(kept, std::ios::binary); in.seekg(8); for (F* f : sheets) in.read(reinterpret_cast<char*>(f->data()), std::streamsize(f->size() * 4)); if (!in) throw std::runtime_error("short cloud_state"); }
  for (int m = first + 1; m <= last; m++) {
    Weather b = sky.read(m); const double span = b.time - a.time; const int parts = std::max(1, int(std::ceil(span / 3000)));
    for (int p = 0; p < parts; p++) {  // the coarse air changes evenly between two files
      Weather now = b; const float x = (float(p) + 0.5f) / float(parts); auto mix = [&](F& o, const F& l) { for (size_t i = 0; i < o.size(); i++) o[i] = l[i] + x * (o[i] - l[i]); };
      mix(now.e, a.e); mix(now.n, a.n); mix(now.rise, a.rise); mix(now.warm, a.warm); mix(now.wet, a.wet); mix(now.lnp, a.lnp); mix(now.ts, a.ts); now.rain = b.rain; sky.step(now, span / parts); sky.share_rain(now);
    }
    a = std::move(b); if (rules.each) { sky.write(a, m, false); rules.each(m, a.time); } else if (m > last - keep || m == last) sky.write(a, m, m > last - keep);
  }
  { std::ofstream out(kept + ".part", std::ios::binary); out.write(reinterpret_cast<const char*>(&a.time), 8); for (F* f : sheets) out.write(reinterpret_cast<const char*>(f->data()), std::streamsize(f->size() * 4)); }
  std::filesystem::rename(kept + ".part", kept);
  double cover = 0, all = 0; auto thick = world.field(keep > 0 && !rules.each ? "cloud_thick_" + std::to_string(last) : "cloud_thick"); for (int64_t i = 0; i < world.grid.cells; i++) { double w = world.grid.area(i); all += w; cover += w * (thick[size_t(i)] > 0.3f); }
  printf("clouds cover %.0f%%\n", 100 * cover / all);
}
}  // namespace cw

#ifdef CLOUDS_MAIN
int main(int argc, char** argv) {
  const bool earth = argc > 2 && !strcmp(argv[2], "earth"); if (argc < 6) { fprintf(stderr, "sky <data> pelagos|earth <level> <first weather file> <last> [moments to keep]\n"); return 2; }
  cw::World world(argv[1], earth ? cw::EARTH : cw::PELAGOS, atoi(argv[3])); cw::clouds(world, cw::climate_rules(cw::facts(earth ? cw::EARTH : cw::PELAGOS)), cw::CloudRules{}, atoi(argv[4]), atoi(argv[5]), argc > 6 ? atoi(argv[6]) : 0);
}
#endif
