#include "region.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include "../simulate/river_rules.hpp"
namespace cw {
namespace {
using namespace river;
using F = std::vector<float>;
constexpr double START = 240;       // m, cells of the first land
constexpr double STEP = 200'000, SHORT = 100'000;  // years, on the first land and on the finer ones
constexpr double FINER = 0.002;     // share of the time that each finer land gets, for each metre of its cells: small valleys are cut sooner
constexpr double HOLD = 0.3;        // share of the error of the big shape that uplift makes good in a step
constexpr double GULLY = 4;         // hill sizes, side of the square of ground whose water carries off half the soil that creeps into it
constexpr float QUANT = 1.0f / 32;  // m, heights are sorted this finely when water looks for its way

uint32_t hash(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ x >> 16; }
float chance(uint32_t x) { return float(hash(x) >> 8) * 0x1p-24f; }

F halve(const F& a, int n) {
  int m = n / 2; F o(size_t(m) * m);
#pragma omp parallel for
  for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) { const float* p = &a[size_t(2 * y) * n + 2 * x]; o[size_t(y) * m + x] = (p[0] + p[1] + p[n] + p[n + 1]) / 4; }
  return o;
}
F resize(const F& a, int m, int n) {  // m x m to n x n, straight lines between the middles of cells
  F o(size_t(n) * n); const float s = float(m) / n;
#pragma omp parallel for
  for (int y = 0; y < n; y++) { float v = std::clamp((y + 0.5f) * s - 0.5f, 0.0f, m - 1.001f); int j = int(v); v -= j;
    for (int x = 0; x < n; x++) { float u = std::clamp((x + 0.5f) * s - 0.5f, 0.0f, m - 1.001f); int i = int(u); u -= i; const float* p = &a[size_t(j) * m + i];
      o[size_t(y) * n + x] = (p[0] * (1 - u) + p[1] * u) * (1 - v) + (p[m] * (1 - u) + p[m + 1] * u) * v; } }
  return o;
}
F bent(const F& a, int m, uint32_t seed) {  // twice as fine, and bent a little sideways: a stream that ran straight along the coarse mesh winds on the finer one
  constexpr float WAVE = 5, FAR = 0.8f; const int n = 2 * m, g = int(m / WAVE) + 4; F o(size_t(n) * n);
  auto noise = [&](float x, float y, uint32_t s) { int i = int(x), j = int(y); x -= i, y -= j; x = x * x * (3 - 2 * x), y = y * y * (3 - 2 * y); auto at = [&](int u, int v) { return chance(s + uint32_t(v) * uint32_t(g) + uint32_t(u)) - 0.5f; };
    return 2 * ((at(i, j) * (1 - x) + at(i + 1, j) * x) * (1 - y) + (at(i, j + 1) * (1 - x) + at(i + 1, j + 1) * x) * y); };
#pragma omp parallel for
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    const float u0 = (x + 0.5f) / 2, v0 = (y + 0.5f) / 2, calm = std::min(1.0f, std::min({x, y, n - 1 - x, n - 1 - y}) / 32.0f) * FAR;
    float u = std::clamp(u0 + calm * noise(u0 / WAVE, v0 / WAVE, seed) - 0.5f, 0.0f, m - 1.001f), v = std::clamp(v0 + calm * noise(u0 / WAVE, v0 / WAVE, seed + 0x5000000u) - 0.5f, 0.0f, m - 1.001f);
    int i = int(u), j = int(v); u -= i, v -= j; const float* p = &a[size_t(j) * m + i]; o[size_t(y) * n + x] = (p[0] * (1 - u) + p[1] * u) * (1 - v) + (p[m] * (1 - u) + p[m + 1] * u) * v;
  }
  return o;
}
// Rock lies in beds, each with its own thickness and hardness: many thin ones, a few thick ones. The stack is tilted and gently folded.
struct Beds {
  static constexpr int COUNT = 512; static constexpr float FINE = 2;  // m, steps of the table
  F hard; float lean_x, lean_y;
  Beds() {
    float dip = 0.01f + 0.05f * chance(5), way = 6.2832f * chance(6); lean_x = dip * std::cos(way), lean_y = dip * std::sin(way);
    for (int b = 0; b < COUNT; b++) { float t = 6 * std::exp(2.6f * chance(b * 3 + 11)), v = chance(b * 3 + 12); for (float z = 0; z < t; z += FINE) hard.push_back(v); }
  }
  float at(float x, float y, float height, float mean) const {  // mean: hardness of the whole stack here
    float bend = 90 * std::sin(x / 2900 + 1.3f * std::sin(y / 5300)) + 40 * std::sin(y / 1700 + std::sin(x / 2300)), z = (height + lean_x * x + lean_y * y + bend) / FINE; int k = int(std::floor(z)) % int(hard.size()); if (k < 0) k += int(hard.size());
    return std::clamp(mean + 0.7f * (hard[k] - 0.5f), 0.0f, 1.0f);
  }
};
struct Wide {  // what is wider than `keep`, on a coarse mesh
  int m; F operator()(const F& a, int n) const {
    F s(size_t(m) * m), t(s); std::vector<float> w(s.size());
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { size_t i = size_t(int64_t(y) * m / n) * m + size_t(int64_t(x) * m / n); s[i] += a[size_t(y) * n + x]; w[i]++; }
    for (size_t i = 0; i < s.size(); i++) s[i] /= w[i];
    for (int turn = 0; turn < 4; turn++) for (int way = 0; way < 2; way++) { t = s; for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) {
      int d = way ? m : 1, k = way ? y : x; size_t i = size_t(y) * m + x; s[i] = 0.5f * t[i] + 0.25f * (t[k ? i - d : i] + t[k < m - 1 ? i + d : i]); } }
    return s;
  }
};
struct Land {
  int n; float cell; double wet; F h, wear, rest; std::vector<uint8_t> still;  // still: water and the edge
  std::vector<int> order, to, next; std::vector<uint8_t> state; F level, area, load, before; std::vector<int> head;
  // A cell stands for a point somewhere near its middle, not on it. So water on an even slope follows the slope and not the lines of the mesh.
  float run(int i, int j) const {
    float x = float(j % n - i % n) + 0.7f * (chance(j) - chance(i)), y = float(j / n - i / n) + 0.7f * (chance(j + 0x40000000u) - chance(i + 0x40000000u)); return cell * std::max(std::sqrt(x * x + y * y), 0.5f);
  }
  void route() {  // every cell gets the neighbour its water runs to, through the lowest pass if it lies in a hollow
    const int count = n * n; order.clear(); order.reserve(count); to.assign(count, -1); next.assign(count, -1); state.assign(count, 0); level = h;
    float low = 1e9, high = -1e9; for (float v : h) low = std::min(low, v), high = std::max(high, v);
    head.assign(size_t((high - low) / QUANT) + 2, -1); auto put = [&](int i) { int b = int((level[i] - low) / QUANT); next[i] = head[b]; head[b] = i; state[i] = 1; };
    for (int i = 0; i < count; i++) if (still[i]) put(i);
    const int D[8] = {1, n + 1, n, n - 1, -1, -n - 1, -n, -n + 1};
    for (size_t b = 0; b < head.size(); b++) while (head[b] >= 0) {
      int i = head[b]; head[b] = next[i]; state[i] = 2; order.push_back(i); float best = still[i] ? 1e9f : -1e9f; int x = i % n, y = i / n;
      for (int k = 0; k < 8; k++) {
        if ((x == 0 && k >= 3 && k <= 5) || (x == n - 1 && (k == 7 || k <= 1)) || (y == 0 && k >= 5) || (y == n - 1 && k >= 1 && k <= 3)) continue;
        int j = i + D[k];
        if (state[j] == 2) { float s = (level[i] - level[j]) / run(i, j); if (s > best) best = s, to[i] = j; }
        else if (!state[j]) { level[j] = std::max(h[j], level[i]); put(j); }
      }
    }
    area.assign(count, cell * cell); for (size_t k = order.size(); k--;) if (int i = order[k]; to[i] >= 0) area[to[i]] += area[i];
  }
  void rivers(double years) {
    const int count = n * n; load.assign(count, 0); before = h;
    for (int turn = 0; turn < 2; turn++) {  // the load of a turn is dropped in the next
      F dropped = load; 
      for (int i : order) { int j = to[i]; if (j < 0) continue;
        double laid = turn ? LAY * dropped[i] / area[i] : 0; const double most = h[j] + double(rest[i]) * run(i, j);
        h[i] = float(std::min({cut(before[i], h[j], run(i, j), wear[i], area[i] * wet, years, laid, rest[i]), before[i] + laid, std::max(most, double(h[j]))})); }
      if (turn) break;
      for (int i = 0; i < count; i++) load[i] = std::max(0.0f, before[i] - h[i]) * cell * cell;
      for (size_t k = order.size(); k--;) if (int i = order[k]; to[i] >= 0) load[to[i]] += load[i];
    }
    for (int i : order) if (int j = to[i]; j >= 0 && h[i] < h[j]) h[i] = h[j] + 1e-3f;  // hollows fill with what is washed into them
    load.swap(before); for (int i = 0; i < count; i++) before[i] = h[i] > load[i];  // where a stream lays its load it wanders, and the ground becomes even across
    level = h;
#pragma omp parallel for
    for (int y = 1; y < n - 1; y++) for (int x = 1; x < n - 1; x++) { size_t i = size_t(y) * n + x; if (still[i] || !before[i]) continue;
      float sum = 0, all = 0; for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) { size_t j = i + v * n + u; sum += before[j] * level[j]; all += before[j]; } h[i] = sum / all; }
  }
  void creeps(double years) {  // soil runs faster the steeper it lies, without limit toward the slope of rest
    int turns = std::max(1, int(std::ceil(years * 16 * CREEP / (cell * cell)))); const float a = float(years / turns * CREEP / (cell * cell)), q = 1 / float(REST * REST * cell * cell);
    // Soil that reaches a stream is loose and gone at once. Only where little water gathers does it stay and fill the hollow.
    F o = h, stay(h.size()); const float gone = float(1 / std::pow(GULLY * hill_size(river::wear(0.5, 9.81), wet), 2));
#pragma omp parallel for
    for (int i = 0; i < n * n; i++) stay[i] = 1 / (1 + area[i] * gone);
    for (int t = 0; t < turns; t++) {
#pragma omp parallel for
      for (int y = 1; y < n - 1; y++) { const float* p = &h[size_t(y) * n]; float* r = &o[size_t(y) * n]; const uint8_t* s = &still[size_t(y) * n];
#pragma omp simd
        for (int x = 1; x < n - 1; x++) { auto flow = [&](float d) { return d * (1 + std::min(1.0f, d * d * q)); };
          float sum = flow(p[x + 1] - p[x]) + flow(p[x - 1] - p[x]) + flow(p[x + n] - p[x]) + flow(p[x - n] - p[x]); r[x] = s[x] ? p[x] : p[x] + a * (sum > 0 ? sum * stay[size_t(y) * n + x] : sum); } }
      std::swap(h, o);
    }
  }
};
}  // namespace

std::vector<float> grow(const Region& r, const F& shape, const F& hardness, float sea) {
  std::vector<F> given{shape}, hard{hardness.empty() ? F(shape.size(), 0.5f) : hardness}; std::vector<int> size{r.n};
  while (size.back() % 2 == 0 && r.cell * (2 << (size.size() - 1)) <= START * 1.5) given.push_back(halve(given.back(), size.back())), hard.push_back(halve(hard.back(), size.back())), size.push_back(size.back() / 2);
  const Wide wide{std::max(4, int(r.n * r.cell / (r.keep / 4)))}; const F aim = wide(shape, r.n);
  Land l; l.wet = r.runoff; const Beds beds;
  for (size_t k = size.size(); k--;) {
    const int n = l.n = size[k], count = n * n; l.cell = float(r.cell * (1 << k)); auto start = std::chrono::steady_clock::now();
    if (l.h.empty()) l.h = resize(aim, wide.m, n); else l.h = bent(l.h, n / 2, uint32_t(k) * 0x1234567u);
    l.wear.resize(count); l.rest.resize(count); l.still.assign(count, 0);
#pragma omp parallel for
    for (int i = 0; i < count; i++) {
      int x = i % n, y = i / n; bool edge = x == 0 || y == 0 || x == n - 1 || y == n - 1; l.still[i] = edge || given[k][i] <= sea; if (l.still[i]) l.h[i] = given[k][i]; else l.h[i] += 0.02f * l.cell * (chance(i + 77u) - 0.5f);
    }
    const bool first = k + 1 == size.size(); const double step = first ? STEP : SHORT; const int steps = std::max(3, int(first ? r.years / STEP : FINER * l.cell * r.years / SHORT));
    for (int s = 0; s < steps; s++) {
      const F now = wide(l.h, n); F lift(now.size()); for (size_t i = 0; i < now.size(); i++) lift[i] = float(HOLD) * (aim[i] - now[i]); lift = resize(lift, wide.m, n);
#pragma omp parallel for
      for (int i = 0; i < count; i++) {
        if (!l.still[i]) l.h[i] += lift[i];
        const float hard_here = beds.at(i % n * l.cell, i / n * l.cell, l.h[i], hard[k][i]); l.wear[i] = float(wear(hard_here, r.gravity)); l.rest[i] = float(rest_slope(hard_here, 0));
      }
      l.route(); l.rivers(step); l.creeps(step);
    }
    fprintf(stderr, "cells of %.1f m: %d steps, %.1f s\n", l.cell, steps, std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
  }
  return l.h;
}
}  // namespace cw
#ifdef REGION_MAIN
// region <heights.f32> <cells across> <cell in m> <out.f32> [keep in m] [years] [hardness]
int main(int argc, char** argv) {
  if (argc < 5) return fprintf(stderr, "usage: region <heights.f32> <cells across> <cell in m> <out.f32> [keep in m] [years] [hardness]\n"), 2;
  cw::Region r{atoi(argv[2]), atof(argv[3])}; if (argc > 5) r.keep = atof(argv[5]); if (argc > 6) r.years = atof(argv[6]);
  std::vector<float> z(size_t(r.n) * r.n); FILE* f = fopen(argv[1], "rb"); if (!f || fread(z.data(), 4, z.size(), f) != z.size()) return fprintf(stderr, "cannot read %s\n", argv[1]), 1; fclose(f);
  auto out = cw::grow(r, z, std::vector<float>(argc > 7 ? z.size() : 0, argc > 7 ? float(atof(argv[7])) : 0), -1e9f); f = fopen(argv[4], "wb"); return !f || fwrite(out.data(), 4, out.size(), f) != out.size() || fclose(f);
}
#endif
