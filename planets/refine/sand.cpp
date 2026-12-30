#include "sand.hpp"
#include <algorithm>
#include <cmath>
namespace cw {
// Bagnold's threshold: wind drag against weight, 0.1 for a wind that already carries grains (0.8 of the still-bed value).
double Sand::threshold() const { return 0.1 * 0.8 * std::sqrt((grain_density - air) / air * gravity * grain) ; }
// Andreotti, Claudin and Pouliquen 2010: a grain needs about 2.2 (density of grain / density of air) diameters to reach the speed of the wind.
double Sand::lag() const { return 2.2 * grain_density / air * grain; }
// Kawamura: cube of the wind speed above the threshold. 0.6 is the share of solid in settled sand.
double Sand::flux(double u) const { double t = threshold(); return u <= t ? 0 : 2.6 * air / gravity / (0.6 * grain_density) * (u - t) * (u + t) * (u + t); }

namespace {
constexpr float PUSH = 3.6f, LEAD = 1.8f;  // stress over a hump: in phase with it, and ahead of it (Hunt, Leibovich and Richards 1988; Andreotti and others 2010)
constexpr float LEE = 0.2f;                // behind a steep face the wind touches ground again after 5 heights
}

SandPatch::Plane SandPatch::plane(int size) const { return {size, size + 2 * EDGE, std::vector<float>(size_t(size + 2 * EDGE) * (size + 2 * EDGE))}; }
void SandPatch::Plane::join() {
#pragma omp parallel for
  for (int y = 0; y < n; y++) { float* r = row(y); for (int e = 0; e < EDGE; e++) r[-1 - e] = r[n - 1 - e], r[n + e] = r[e]; }
  for (int e = 0; e < EDGE; e++) std::copy_n(row(n - 1 - e) - EDGE, stride, row(-1 - e) - EDGE), std::copy_n(row(e) - EDGE, stride, row(n + e) - EDGE);
}
SandPatch::SandPatch(int n, double cell, Sand s) : n(n), cell(cell), sand(s), rock(size_t(n) * n), depth(size_t(n) * n), air(size_t(n) * n) {
  unit_depth = 0.06 * cell; carried = unit_depth * HOP * PASSES; stride = n + 2 * EDGE;
  for (Plane* p : {&height, &cover, &press, &next, &goal, &vx, &vy, &fx, &fy}) *p = plane(n);
  for (int m = n; m >= 4 && cell * n / m < 4 * s.layer; m /= 2) small.push_back(plane(m)), sum.push_back(plane(m));
}
double SandPatch::total() const { double t = 0; for (size_t i = 0; i < depth.size(); i++) t += depth[i] + unit_depth * air[i]; return t * cell * cell; }

// The surface the wind feels: the ground, bridged behind steep faces. Highest line falling at LEE from any point upwind.
void SandPatch::shelter(double ux, double uy) {
  cover.v = height.v;
  for (int run = 1; run <= 64; run *= 2) {
    double px = -ux * run, py = -uy * run; int ix = int(std::floor(px)), iy = int(std::floor(py)); float a = float(px - ix), b = float(py - iy), drop = float(LEE * run * cell);
    int mask = n - 1;
#pragma omp parallel for
    for (int y = 0; y < n; y++) {
      const float *r0 = cover.row((y + iy) & mask), *r1 = cover.row((y + iy + 1) & mask), *own = cover.row(y); float* to = next.row(y);
      auto span = [&](int from, int end, int shift) { for (int x = from; x < end; x++) { const float *p = r0 + x + shift, *q = r1 + x + shift;
        to[x] = std::max(own[x], (1 - b) * ((1 - a) * p[0] + a * p[1]) + b * ((1 - a) * q[0] + a * q[1]) - drop); } };
      int s = ix & mask; span(0, n - s, s); span(n - s, n, s - n);
    }
    next.join(); std::swap(cover.v, next.v);
  }
}
// press = cover convolved with 1/(2 pi r), that is divided by wave number, as a sum of blurs each twice as wide. The mixed layer ends the sum.
void SandPatch::pressure() {
  small[0].v = cover.v; int top = int(small.size()) - 1;
  for (int j = 1; j <= top; j++) {
    Plane &f = small[j - 1], &c = small[j];
#pragma omp parallel for
    for (int y = 0; y < c.n; y++) { const float *a = f.row(2 * y - 1), *b = f.row(2 * y), *d = f.row(2 * y + 1), *e = f.row(2 * y + 2); float* to = c.row(y);
      for (int x = 0; x < c.n; x++) { auto h = [&](const float* r) { return r[2 * x - 1] + 3 * (r[2 * x] + r[2 * x + 1]) + r[2 * x + 2]; }; to[x] = (h(a) + 3 * (h(b) + h(d)) + h(e)) * (1 / 64.f); } }
    c.join();
  }
  for (int j = top; j >= 0; j--) {
    double wide = cell * (j ? 0.5 * std::sqrt(std::pow(4.0, j) * 1.75 - 1) : 0.45); float w = float(0.553 * wide * std::exp(-0.5 * wide * wide / (sand.layer * sand.layer)));
    Plane &s = sum[j], &f = small[j];
#pragma omp parallel for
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
void SandPatch::slide() {  // what lies steeper than the resting angle moves down, never more than there is
  const float rest = float(sand.rest * cell);
#pragma omp parallel for
  for (int y = 0; y < n; y++) { const float *d = height.row(y - 1), *h = height.row(y), *u = height.row(y + 1); float *gx = fx.row(y), *gy = fy.row(y); const float* s = &depth[size_t(y) * n]; const float* su = &depth[size_t((y + 1) & (n - 1)) * n];
    for (int x = 0; x < n; x++) {
      float a = h[x] - h[x + 1], b = 0.25f * (d[x] - u[x] + d[x + 1] - u[x + 1]), m = std::sqrt(a * a + b * b), f = m > rest ? 0.22f * (1 - rest / m) * a : 0;
      gx[x] = f > 0 ? std::min(f, 0.25f * s[x]) : std::max(f, -0.25f * s[x + 1 < n ? x + 1 : 0]);
      a = h[x] - u[x]; b = 0.25f * (h[x - 1] - h[x + 1] + u[x - 1] - u[x + 1]); m = std::sqrt(a * a + b * b); f = m > rest ? 0.22f * (1 - rest / m) * a : 0;
      gy[x] = f > 0 ? std::min(f, 0.25f * s[x]) : std::max(f, -0.25f * su[x]);
    } }
  fx.join(); fy.join();
#pragma omp parallel for
  for (int y = 0; y < n; y++) { const float *gx = fx.row(y), *gy = fy.row(y), *gd = fy.row(y - 1); float *s = &depth[size_t(y) * n], *h = height.row(y); const float* r = &rock[size_t(y) * n];
    for (int x = 0; x < n; x++) s[x] = std::max(0.f, s[x] + gx[x - 1] - gx[x] + gd[x] - gy[x]), h[x] = r[x] + s[x]; }
  height.join();
}
void SandPatch::settle(int passes) {
#pragma omp parallel for
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) height.row(y)[x] = rock[size_t(y) * n + x] + depth[size_t(y) * n + x];
  height.join(); while (passes--) slide();
}
void SandPatch::step(const Wind& w) {
  const double turn = w.toward * 0.01745329251994329577; const float ux = float(std::cos(turn)), uy = float(std::sin(turn));
  const float still = float(1 / (w.speed * w.speed)), per = float(1 / cell), hop = float(HOP), rest = float(1 / sand.rest);
  const float follow = float(1 - std::exp(-HOP * cell / sand.lag())), unit = float(unit_depth), lift = 1 / unit;
  settle(0); shelter(ux, uy); pressure();
#pragma omp parallel for
  for (int y = 0; y < n; y++) {
    const float *pd = press.row(y - 1), *p = press.row(y), *pu = press.row(y + 1), *cd = cover.row(y - 1), *c = cover.row(y), *cu = cover.row(y + 1), *h = height.row(y); float *to = goal.row(y), *tx = vx.row(y), *ty = vy.row(y);
    for (int x = 0; x < n; x++) {
      float xx = p[x + 1] - 2 * p[x] + p[x - 1], yy = pu[x] - 2 * p[x] + pd[x], xy = 0.25f * (pu[x + 1] - pu[x - 1] - pd[x + 1] + pd[x - 1]), k = per * per;
      float along = -k * (ux * ux * xx + 2 * ux * uy * xy + uy * uy * yy), across = -k * (ux * uy * (yy - xx) + (ux * ux - uy * uy) * xy);
      float gx = 0.5f * per * (c[x + 1] - c[x - 1]), gy = 0.5f * per * (cu[x] - cd[x]), up = ux * gx + uy * gy, side = ux * gy - uy * gx;
      float stress = std::clamp(1 + PUSH * along + LEAD * up, 0.f, 3.f), open = std::max(0.f, 1 - (c[x] - h[x]) * per * 20);
      to[x] = open * std::max(0.f, stress - still * std::max(0.f, 1 + rest * up)) / (1 - still);
      float veer = std::clamp(PUSH * across / std::max(stress, 0.3f) - still * rest * side, -0.8f, 0.8f), len = hop / std::sqrt(1 + veer * veer);
      tx[x] = len * (ux - veer * uy); ty[x] = len * (uy + veer * ux);
    }
  }
  for (int pass = 0; pass < PASSES; pass++) {
#pragma omp parallel for
    for (int y = 0; y < n; y++) { float *gx = fx.row(y), *gy = fy.row(y); const float *q = &air[size_t(y) * n], *tx = vx.row(y), *ty = vy.row(y); for (int x = 0; x < n; x++) gx[x] = q[x] * tx[x], gy[x] = q[x] * ty[x]; }
    fx.join(); fy.join();
#pragma omp parallel for
    for (int y = 0; y < n; y++) {
      const float *gx = fx.row(y), *gy = fy.row(y), *gd = fy.row(y - 1), *gu = fy.row(y + 1), *to = goal.row(y); float *q = &air[size_t(y) * n], *s = &depth[size_t(y) * n];
      for (int x = 0; x < n; x++) {
        float now = q[x] - std::fabs(gx[x]) - std::fabs(gy[x]) + std::max(0.f, gx[x - 1]) + std::max(0.f, -gx[x + 1]) + std::max(0.f, gd[x]) + std::max(0.f, -gu[x]);
        float up = std::min((to[x] - now) * follow, s[x] * lift);
        now += up; q[x] = now > 1e-12f ? now : 0; s[x] = std::max(0.f, s[x] - up * unit);
      }
    }
  }
  settle(3);
}
void SandPatch::run(const std::vector<Wind>& year, int steps, int turn) {
  for (int i = 0; i < steps; i++) {
    double at = (i % turn + 0.5) / turn; size_t k = 0;
    while (k + 1 < year.size() && at > year[k].share) at -= year[k++].share;
    step(year[k]);
  }
}
}  // namespace cw
