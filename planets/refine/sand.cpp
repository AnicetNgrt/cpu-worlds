#include "sand.hpp"
#include "../state/sphere.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace cw {
// Bagnold's threshold: wind drag against weight, 0.1 for a wind that already carries grains (0.8 of the still-bed value).
double Sand::threshold() const { return 0.1 * 0.8 * std::sqrt((grain_density - air) / air * gravity * grain) ; }
// Andreotti, Claudin and Pouliquen 2010: a grain needs about 2.2 (density of grain / density of air) diameters to reach the speed of the wind.
double Sand::lag() const { return 2.2 * grain_density / air * grain; }
// Kawamura: cube of the wind speed above the threshold. 0.6 is the share of solid in settled sand.
double Sand::flux(double u) const { double t = threshold(); return u <= t ? 0 : 2.6 * air / gravity / (0.6 * grain_density) * (u - t) * (u + t) * (u + t); }

Sand planet_sand(int planet) {  // gravity, air, grain density, grain, height of the mixed layer, resting slope
  if (planet == PELAGOS) return {11.7, 1.4, 2650, 0.00025, 1300, 0.65};
  return {9.81, 1.2, 2650, 0.00025, 1500, 0.65};  // Earth, to compare with
}

namespace {
constexpr float PUSH = 3.6f, LEAD = 1.8f;  // stress over a hump: in phase with it, and ahead of it (Hunt, Leibovich and Richards 1988; Andreotti and others 2010)
constexpr float LEE = 0.13f;               // behind a steep face the wind touches ground again after 7.7 heights
constexpr double LAG = 1.1;                // in cells: a shorter lag is lost between cells, and the grid would choose the direction of dunes
}

SandPatch::Plane SandPatch::plane(int size) const { return {size, size + 2 * EDGE, std::vector<float>(size_t(size + 2 * EDGE) * (size + 2 * EDGE))}; }
void SandPatch::Plane::join() {
  for (int y = 0; y < n; y++) { float* r = row(y); for (int e = 0; e < EDGE; e++) r[-1 - e] = r[n - 1 - e], r[n + e] = r[e]; }
  for (int e = 0; e < EDGE; e++) std::copy_n(row(n - 1 - e) - EDGE, stride, row(-1 - e) - EDGE), std::copy_n(row(e) - EDGE, stride, row(n + e) - EDGE);
}
SandPatch::SandPatch(int n, double cell, Sand s, const std::vector<Wind>& seasons) : n(n), cell(cell), sand(s), rock(size_t(n) * n), depth(size_t(n) * n) {
  blow(seasons);
  unit_depth = 0.1 * cell; carried = unit_depth * HOP * PASSES; stride = n + 2 * EDGE;
  for (Plane* p : {&height, &cover, &press, &next}) *p = plane(n);
  new_depth.resize(depth.size()); new_load.resize(depth.size());
  for (int m = n; m >= 4 && cell * n / m < 4 * s.layer; m /= 2) small.push_back(plane(m)), sum.push_back(plane(m));
}
void SandPatch::blow(const std::vector<Wind>& seasons) {
  year.clear(); for (const Wind& w : seasons) for (int side : {-1, 0, 1}) year.push_back({w.toward + side * w.swing, w.moves / 3, w.speed, 0});
  load.assign(year.size(), std::vector<float>(depth.size()));
}
double SandPatch::total() const { double t = 0; for (float d : depth) t += d; return t * cell * cell; }
double SandPatch::uneven() const { double a = 0, b = 0; for (float d : depth) a += d, b += double(d) * d; a /= double(depth.size()); return std::sqrt(std::max(0.0, b / double(depth.size()) - a * a)) / a; }

// The surface the wind feels: the ground, bridged behind steep faces. Highest line falling at LEE from any point upwind.
void SandPatch::shelter(int season, double ux, double uy) {
  const float dip = float(cell); const int mask = n - 1, block = std::min(KNOT, n), m = n / block;
  auto each = [&](auto&& f) {  // squares of cells that share one direction
#pragma omp parallel for schedule(static)
    for (int by = 0; by < m; by++) for (int bx = 0; bx < m; bx++) {
      double x = ux, y = uy; if (!winds.empty()) { x = y = 0; for (int c = 0; c < 4; c++) { const Knot& q = winds[season][size_t((by + (c >> 1)) % m * m + (bx + (c & 1)) % m)]; x += q.x, y += q.y; } double l = std::hypot(x, y) + 1e-9; x /= l; y /= l; }
      f(bx * block, by * block, x, y); }
  };
  each([&](int x0, int y0, double ux, double uy) {
    const int sx = int(std::lround(ux * 1.2)), sy = int(std::lround(uy * 1.2)); const float reach = float(1 / (std::hypot(sx, sy) * cell));
    for (int y = y0; y < y0 + block; y++) { const float *h = height.row(y), *lee = height.row(y + sy) + sx; float* to = cover.row(y);  // only faces steeper than 14 to 20 degrees throw a shelter
      for (int x = x0; x < x0 + block; x++) to[x] = h[x] - 3 * dip * std::clamp((0.36f - (h[x] - lee[x]) * reach) * 9, 0.f, 1.f); }
  });
  cover.join();
  for (int run = 1; run <= 16; run *= 4) {  // three passes look 63 cells upwind
    each([&](int x0, int y0, double ux, double uy) {
      int ix[3], iy[3]; float w[3][4], drop[3];
      for (int k = 0; k < 3; k++) { double r = run * (k + 1), px = -ux * r, py = -uy * r; ix[k] = int(std::floor(px)); iy[k] = int(std::floor(py)); float a = float(px - ix[k]), b = float(py - iy[k]);
        w[k][0] = (1 - b) * (1 - a), w[k][1] = (1 - b) * a, w[k][2] = b * (1 - a), w[k][3] = b * a, drop[k] = float(LEE * r * cell); }
      for (int y = y0; y < y0 + block; y++) {
        float* to = next.row(y); std::memcpy(to + x0, cover.row(y) + x0, size_t(block) * 4);
        for (int k = 0; k < 3; k++) {
          const float *r0 = cover.row((y + iy[k]) & mask), *r1 = cover.row((y + iy[k] + 1) & mask), a = w[k][0], b = w[k][1], c = w[k][2], d = w[k][3], e = drop[k];
          for (int from = x0; from < x0 + block;) { int at = (from + ix[k]) & mask, some = std::min(x0 + block - from, n - at); const float *p = r0 + at, *q = r1 + at; float* o = to + from;
            for (int x = 0; x < some; x++) { float v = a * p[x] + b * p[x + 1] + c * q[x] + d * q[x + 1] - e; o[x] = v > o[x] ? v : o[x]; } from += some; }
        }
      }
    });
    next.join(); std::swap(cover.v, next.v);
  }
  for (int y = 0; y < n; y++) { const float* h = height.row(y); float* c = cover.row(y); for (int x = 0; x < n; x++) c[x] = std::max(c[x], h[x]); }
  cover.join();
}
// press = cover convolved with 1/(2 pi r), that is divided by wave number, as a sum of blurs each twice as wide. The mixed layer ends the sum.
void SandPatch::pressure() {
  small[0].v = cover.v; int top = int(small.size()) - 1;
  for (int j = 1; j <= top; j++) {
    Plane &f = small[j - 1], &c = small[j];
#pragma omp parallel for schedule(static) if (c.n >= 256)
    for (int y = 0; y < c.n; y++) { const float *a = f.row(2 * y - 1), *b = f.row(2 * y), *d = f.row(2 * y + 1), *e = f.row(2 * y + 2); float* to = c.row(y);
      for (int x = 0; x < c.n; x++) { auto h = [&](const float* r) { return r[2 * x - 1] + 3 * (r[2 * x] + r[2 * x + 1]) + r[2 * x + 2]; }; to[x] = (h(a) + 3 * (h(b) + h(d)) + h(e)) * (1 / 64.f); } }
    c.join();
  }
  for (int j = top; j >= 0; j--) {
    double wide = 0.5 * cell * std::sqrt(std::pow(4.0, j) * 1.75 - 1), far = 3 * wide / sand.layer;  // width of this blur, and how much of it lies above the mixed layer
    float w = float(j ? 0.7355 * wide * std::exp(-0.5 * far * far) : 0.65 * cell);                 // fitted: 0.85 to 1.07 of the exact sum from 6 cells up
    Plane &s = sum[j], &f = small[j];
#pragma omp parallel for schedule(static) if (s.n >= 256)
    for (int y = 0; y < s.n; y++) { float* to = s.row(y); const float* own = f.row(y);
      if (j == top) { for (int x = 0; x < s.n; x++) to[x] = w * own[x]; continue; }
      const float *mid = sum[j + 1].row(y / 2), *near = sum[j + 1].row(y / 2 + (y & 1 ? 1 : -1)), *far = sum[j + 1].row(y / 2 + (y & 1 ? -1 : 1));
      for (int x = 0; x < s.n / 2; x++) {  // 1 5 10 10 5 1 in both directions: smooth enough to take slopes of slopes
        float l = 10 * mid[x - 1] + 5 * near[x - 1] + far[x - 1], m = 10 * mid[x] + 5 * near[x] + far[x], r = 10 * mid[x + 1] + 5 * near[x + 1] + far[x + 1];
        to[2 * x] = w * own[2 * x] + (10 * m + 5 * l + r) * (1 / 256.f); to[2 * x + 1] = w * own[2 * x + 1] + (10 * m + 5 * r + l) * (1 / 256.f); } }
    s.join();
  }
  std::swap(press.v, sum[0].v);
}
void SandPatch::lift() {
  for (int y = 0; y < n; y++) { float* h = height.row(y); const float *r = &rock[size_t(y) * n], *s = &depth[size_t(y) * n]; for (int x = 0; x < n; x++) h[x] = r[x] + s[x]; }
  height.join();
}
// Wind and ripeness of every cell of a square, straight lines between the knots.
void SandPatch::local(int k, int y0, int x0, int size, float ux, float uy, float* x, float* y, float* rate, float* grow) const {
  if (winds.empty()) return std::fill_n(x, size * size, ux), std::fill_n(y, size * size, uy), std::fill_n(rate, size * size, 1.f), void(std::fill_n(grow, size * size, 1.f));
  const int m = n / KNOT;
  for (int j = 0; j < size; j++) for (int i = 0; i < size;) {
    int at = (x0 + i) & (n - 1), row = (y0 + j) & (n - 1), some = std::min(size - i, KNOT - at % KNOT), a = at / KNOT, b = (a + 1) % m, c = row / KNOT, d = (c + 1) % m; const float f = float(row % KNOT) / KNOT;
    auto line = [&](auto&& get, float* out) { float l = get(c * m + a) + f * (get(d * m + a) - get(c * m + a)), r = get(c * m + b) + f * (get(d * m + b) - get(c * m + b)), step = (r - l) / KNOT; l += step * float(at % KNOT); for (int q = 0; q < some; q++) out[j * size + i + q] = l + step * float(q); };
    const Knot* w = winds[size_t(k)].data(); line([&](int q) { return w[q].x; }, x); line([&](int q) { return w[q].y; }, y); line([&](int q) { return w[q].rate; }, rate); line([&](int q) { return ripe[size_t(q)]; }, grow); i += some;
  }
}
// Works on blocks that fit in the cache, each with a rim as wide as the reach of all passes together.
void SandPatch::move(int k, const Wind* wind) {
  constexpr int RIM = 8, IN = 128, W = IN + 2 * RIM; const int block = std::min(IN, n), mask = n - 1;
  const double turn = wind ? wind->toward * 0.01745329251994329577 : 0; const double tx0 = std::cos(turn), ty0 = std::sin(turn);
  const float still = wind ? float(1 / (wind->speed * wind->speed)) : 0, per = float(1 / cell), hop = float(HOP), steep = float(1 / sand.rest), rest = float(sand.rest * cell);
  const float creep = float(0.025 * HOP * PASSES * still * steep);  // uphill more wind is needed, downhill less: moving grains drift down the slope
  const double smear = 0.5 * cell * (std::fabs(tx0 * tx0 * tx0) + std::fabs(ty0 * ty0 * ty0));  // the lag that passing sand from cell to cell adds by itself
  const float follow = float(1 - std::exp(-HOP * cell / (std::max(sand.lag(), LAG * cell) - smear))), unit = float(unit_depth), lift = 1 / unit, calm = std::sqrt(still), full = 1 / ((1 - still) * (1 + calm));
#pragma omp parallel for collapse(2) schedule(dynamic)
  for (int by = 0; by < n; by += block) for (int bx = 0; bx < n; bx += block) {
    alignas(64) static thread_local float h[W * W], c[W * W], p[W * W], r[W * W], s[W * W], q[W * W], to[W * W], tx[W * W], ty[W * W], fx[W * W], fy[W * W], wx[W * W], wy[W * W], rate[W * W], grow[W * W], bare[W * W];
    auto get = [&](float* out, auto&& line) { for (int y = 0; y < W; y++) { const float* in = line((by + y - RIM) & mask); for (int x = 0; x < W;) { int from = (bx + x - RIM) & mask, some = std::min(W - x, n - from); std::memcpy(out + y * W + x, in + from, size_t(some) * 4); x += some; } } };
    get(r, [&](int y) { return &rock[size_t(y) * n]; }); get(s, [&](int y) { return &depth[size_t(y) * n]; }); 
    if (wind) local(k, by - RIM, bx - RIM, W, float(tx0), float(ty0), wx, wy, rate, grow);
    if (wind && !open.empty()) { get(bare, [&](int y) { return &open[size_t(y) * n]; }); for (int i = 0; i < W * W; i++) rate[i] *= bare[i]; }
    if (std::all_of(s, s + W * W, [](float d) { return d == 0; }) || (wind && std::all_of(grow, grow + W * W, [](float g) { return g == 0; }))) {  // nothing moves here
      for (int y = 0; y < block; y++) { std::memcpy(&new_depth[size_t(by + y) * n + bx], s + (y + RIM) * W + RIM, size_t(block) * 4); if (wind) std::memcpy(&new_load[size_t(by + y) * n + bx], &load[k][size_t(by + y) * n + bx], size_t(block) * 4); }
      continue;
    }
    if (!wind) {  // nothing steep, nothing slides
      bool any = false; for (int i = 0; i < W * W; i++) h[i] = r[i] + s[i];
      for (int y = 1; y < W - 1; y++) { float most = 0; for (int i = y * W + 1, end = i + W - 2; i < end; i++) { const float a = h[i] - h[i + 1], b = h[i] - h[i + W], c = 0.25f * (h[i - W] - h[i + W] + h[i - W + 1] - h[i + W + 1]), d = 0.25f * (h[i - 1] - h[i + 1] + h[i + W - 1] - h[i + W + 1]); most = std::max(most, std::max(a * a + c * c, b * b + d * d)); } any |= most > rest * rest; }
      if (!any) { for (int y = 0; y < block; y++) std::memcpy(&new_depth[size_t(by + y) * n + bx], s + (y + RIM) * W + RIM, size_t(block) * 4); continue; }
    }
    int m = 1;  // rows and columns at the rim that are out of date
    if (wind) {
      get(q, [&](int y) { return &load[k][size_t(y) * n]; }); get(c, [&](int y) { return cover.row(y); }); get(p, [&](int y) { return press.row(y); }); get(h, [&](int y) { return height.row(y); });
      for (int y = 1; y < W - 1; y++) for (int i = y * W + 1, end = i + W - 2; i < end; i++) {
        const float ux = wx[i], uy = wy[i];
        float xx = p[i + 1] - 2 * p[i] + p[i - 1], yy = p[i + W] - 2 * p[i] + p[i - W], xy = 0.25f * (p[i + W + 1] - p[i + W - 1] - p[i - W + 1] + p[i - W - 1]), k = per * per;
        float along = -k * (ux * ux * xx + 2 * ux * uy * xy + uy * uy * yy), across = -k * (ux * uy * (yy - xx) + (ux * ux - uy * uy) * xy);
        float ne = c[i + W + 1] - c[i - W - 1], se = c[i - W + 1] - c[i + W - 1];
        float gx = 0.125f * per * (2 * (c[i + 1] - c[i - 1]) + ne + se), gy = 0.125f * per * (2 * (c[i + W] - c[i - W]) + ne - se), up = ux * gx + uy * gy;
        float part = std::clamp(1 + 0.25f * grow[i] * (PUSH * along + LEAD * up), 0.f, 1.5f), stress = part * part * part * part;  // small dunes disturb the wind that the big ones leave, so effects multiply
        float lee = std::max(0.f, 1 - (c[i] - h[i]) * per * 20);
        to[i] = rate[i] * lee * std::max(0.f, stress - still) * (std::sqrt(stress) + calm) * full;  // Kawamura: cube of the wind speed
        float veer = std::clamp(PUSH * across / std::max(stress, 0.3f), -0.8f, 0.8f), len = hop / std::sqrt(1 + veer * veer);
        tx[i] = len * (ux - veer * uy); ty[i] = len * (uy + veer * ux);
      }
      for (int i = 0; i < W * W; i++) q[i] = std::min(q[i], s[i] * lift), s[i] -= q[i] * unit;  // the wind takes up its load
      for (int pass = 0; pass < PASSES; pass++, m++) {
        for (int y = m; y < W - m; y++) for (int i = y * W + m, end = i + W - 2 * m; i < end; i++) fx[i] = q[i] * tx[i], fy[i] = q[i] * ty[i];
        for (int y = m + 1; y < W - m - 1; y++) for (int i = y * W + m + 1, end = i + W - 2 * m - 2; i < end; i++) {
          float now = q[i] - std::fabs(fx[i]) - std::fabs(fy[i]) + std::max(0.f, fx[i - 1]) + std::max(0.f, -fx[i + 1]) + std::max(0.f, fy[i - W]) + std::max(0.f, -fy[i + W]);
          float up = std::min((to[i] - now) * follow, s[i] * lift);
          now += up; q[i] = now > 1e-12f ? now : 0; s[i] = std::max(0.f, s[i] - up * unit);
        }
      }
    }
    for (int i = 0; i < W * W; i++) s[i] += wind ? q[i] * unit : 0, h[i] = r[i] + s[i];  // and puts it down
    for (int pass = 0; pass < 3; pass++, m++) {  // what lies steeper than the resting angle moves down, never more than there is. Over 0.25 of the drop in one pass would swing back and forth
      auto fall = [&](float a, float b, float from, float into, float moving) { float g = std::sqrt(a * a + b * b), f = std::max(g > rest ? 0.22f * (1 - rest / g) : 0, wind ? std::min(creep * moving, 0.15f) : 0) * a; return f > 0 ? std::min(f, 0.25f * from) : std::max(f, -0.25f * into); };
      for (int y = m; y < W - m - 1; y++) for (int i = y * W + m, end = i + W - 2 * m - 1; i < end; i++) {
        fx[i] = fall(h[i] - h[i + 1], 0.25f * (h[i - W] - h[i + W] + h[i - W + 1] - h[i + W + 1]), s[i], s[i + 1], q[i] + q[i + 1]);
        fy[i] = fall(h[i] - h[i + W], 0.25f * (h[i - 1] - h[i + 1] + h[i + W - 1] - h[i + W + 1]), s[i], s[i + W], q[i] + q[i + W]);
      }
      for (int y = m + 1; y < W - m - 1; y++) for (int i = y * W + m + 1, end = i + W - 2 * m - 2; i < end; i++) s[i] = std::max(0.f, s[i] + fx[i - 1] - fx[i] + fy[i - W] - fy[i]), h[i] = r[i] + s[i];
    }
    for (int y = 0; y < block; y++) { std::memcpy(&new_depth[size_t(by + y) * n + bx], s + (y + RIM) * W + RIM, size_t(block) * 4); if (wind) std::memcpy(&new_load[size_t(by + y) * n + bx], q + (y + RIM) * W + RIM, size_t(block) * 4); }
  }
  std::swap(depth, new_depth); if (wind) std::swap(load[k], new_load);
}
void SandPatch::settle(int passes) { for (; passes > 0; passes -= 3) move(0, nullptr); }
void SandPatch::step(int k) {  // gales and breezes in an order without a period
  const double even = double(++days) * 0.5497004779; Wind today = year[k]; today.speed = 1 + (today.speed - 1) * (0.5 + even - std::floor(even));
  const double turn = today.toward * 0.01745329251994329577, ux = std::cos(turn), uy = std::sin(turn);
  lift(); shelter(k, ux, uy); pressure(); move(k, &today);
}
SandPatch SandPatch::finer() const {
  SandPatch f(2 * n, cell / 2, sand, {}); f.year = year; f.load.assign(year.size(), std::vector<float>(f.depth.size())); f.clock = clock; f.days = days; const int mask = n - 1;
  auto up = [&](const std::vector<float>& a, std::vector<float>& b, float scale) {
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
      auto at = [&](int i, int j) { return a[size_t((y + j) & mask) * n + ((x + i) & mask)]; };
      float v[4], mean = 0, own = at(0, 0);
      for (int k = 0; k < 4; k++) { int i = k & 1 ? 1 : -1, j = k & 2 ? 1 : -1; mean += v[k] = 9 * own + 3 * (at(i, 0) + at(0, j)) + at(i, j); }
      for (int k = 0; k < 4; k++) b[size_t(2 * y + (k >> 1)) * 2 * n + 2 * x + (k & 1)] = scale * (mean > 0 ? v[k] * 4 * own / mean : own);
    }
  };
  up(rock, f.rock, 1); up(depth, f.depth, 1); for (size_t k = 0; k < load.size(); k++) up(load[k], f.load[k], 1);
  return f;
}
void SandPatch::run(int steps) {
  double all = 0; for (const Wind& w : year) all += w.moves;
  const double part = std::min(step_sand() / all, 0.381966011);  // of a year; when a step takes years, the winds alternate evenly
  for (; steps > 0; steps--) {
    clock += part; clock -= std::floor(clock); double at = clock * all; int k = 0;
    while (k + 1 < int(year.size()) && at > year[k].moves) at -= year[k++].moves;
    step(k);
  }
}
}  // namespace cw
