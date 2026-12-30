// Makes the sample tiles: 61 km of a rising mountain range cut by rivers down to the sea, 2 million years long, then a chain
// of refined tiles down to 24 cm cells under one river bank. Usage: sample <folder>. Takes a few seconds.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <queue>
#include "../refine/refine.hpp"
#include "world.hpp"
using namespace cw;
namespace {
constexpr int N = SIDE;
constexpr double DT = 20'000, YEARS = 4e6, RAIN = 1.2, CREEP = 0.01, REST = 0.65;  // years, m/year, m2/year, tangent of the resting angle
struct Order { std::vector<int> down, list; std::vector<double> run; };
Order drain(const std::vector<double>& z, double cell, std::vector<double>& filled) {  // every cell flows to the sea through the lowest pass
  Order o{std::vector<int>(AREA, -1), {}, std::vector<double>(AREA, 1)};
  using Q = std::pair<double, int>; std::priority_queue<Q, std::vector<Q>, std::greater<>> open; std::vector<char> seen(AREA);
  filled = z;
  for (int i = 0; i < AREA; i++) if (z[i] <= 0 || i < N) { open.push({z[i], i}); seen[i] = 1; }
  while (!open.empty()) {
    auto [h, i] = open.top(); open.pop(); o.list.push_back(i); int x = i % N, y = i / N;
    if (o.down[i] >= 0) {  // steepest way among cells already reached
      double best = -1; for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int u = x + dx, v = y + dy, j = v * N + u;
        if ((dx || dy) && u >= 0 && v >= 0 && u < N && v < N && seen[j] == 2) { double r = dx && dy ? M_SQRT2 : 1, s = (filled[i] - filled[j]) / r; if (s > best) best = s, o.down[i] = j, o.run[i] = r * cell; } }
    }
    seen[i] = 2;
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int u = x + dx, v = y + dy, j = v * N + u;
      if (u < 0 || v < 0 || u >= N || v >= N || seen[j]) continue;
      seen[j] = 1; filled[j] = std::max(z[j], h + 1e-4); o.down[j] = i; open.push({filled[j], j}); }
  }
  return o;
}
}  // namespace
int main(int argc, char** argv) {
  if (argc != 2) return fprintf(stderr, "usage: sample <folder>\n"), 2;
  Tile t; t.id = {PELAGOS, 0, 8, 140, 190}; const double cell = t.id.cell_size();
  std::vector<double> z(AREA), filled, area(AREA), laid(AREA), slide(AREA); Order o;
  auto rise = [&](int y) { double km = (y - 60) * cell / 1000; return km < 0 ? 0 : 1.2e-3 * std::min(1.0, km / 25); };  // m/year, a block tilted up from a hinge at the coast
  auto bed = [&](int i) { return z[i] + (i % N) * cell * 0.08 + (i / N) * cell * 0.17; };                            // layers tilted by the same push
  auto hard = [&](int i) { double b = std::fmod(bed(i) + 1e5, 900.0); return b < 300 ? 0 : b < 420 ? 1 : 2; };        // shale, quartzite, sandstone in turn
  const double wear[3] = {9e-6, 1.2e-6, 4e-6}; const int rock[3] = {7, 10, 6};
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) z[y * N + x] = (y - 60) * cell * 0.004 + 0.5 * disturbance(1, 0, x, y);
  for (double year = 0; year < YEARS; year += DT) {
    for (int i = 0; i < AREA; i++) z[i] += rise(i / N) * DT;
    o = drain(z, cell, filled);
    std::fill(area.begin(), area.end(), cell * cell);
    for (int k = AREA - 1; k >= 0; k--) { int i = o.list[k]; if (o.down[i] >= 0) area[o.down[i]] += area[i]; }
    for (int i : o.list) {  // rivers: wear = K sqrt(rain * area) * slope, solved upstream from the sea
      int d = o.down[i]; if (d < 0 || z[i] <= 0) continue;
      if (z[i] < filled[i]) { laid[i] += filled[i] - z[i]; z[i] = filled[i]; continue; }  // basins fill up
      double f = wear[hard(i)] * std::sqrt(RAIN * area[i]) * DT / o.run[i], n = (z[i] + f * z[d]) / (1 + f);
      if (n < z[i]) laid[i] = std::max(0.0, laid[i] - (z[i] - n)), z[i] = n;
    }
    for (int pass = 0; pass < 8; pass++) {  // slopes: slow creep, and sliding above the resting angle; what leaves one cell enters the next
      std::vector<double> next = z;
      auto pair = [&](int i, int j) { double s = (z[i] - z[j]) / cell, m = CREEP * DT / 8 * s / cell; if (std::fabs(s) > REST) { double e = (s - std::copysign(REST, s)) * cell * 0.2; m += e; slide[s > 0 ? j : i] += std::fabs(e); } next[i] -= m, next[j] += m; };
      for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { int i = y * N + x; if (x + 1 < N) pair(i, i + 1); if (y + 1 < N) pair(i, i + N); }
      z = next;
    }
  }
  o = drain(z, cell, filled); std::fill(area.begin(), area.end(), cell * cell);
  for (int k = AREA - 1; k >= 0; k--) { int i = o.list[k]; if (o.down[i] >= 0) area[o.down[i]] += area[i]; }
  double low = 1e9; for (double h : z) low = std::min(low, h);
  t.base = std::floor(low);
  for (int i = 0; i < AREA; i++) {
    int x = i % N, y = i / N, d = o.down[i]; double sea = std::max(0.0, -z[i]), flow = RAIN * area[i] / 3.156e7;  // m3/s
    double gx = (z[y * N + std::min(N - 1, x + 1)] - z[y * N + std::max(0, x - 1)]) / (2 * cell), gy = (z[std::min(N - 1, y + 1) * N + x] - z[std::max(0, y - 1) * N + x]) / (2 * cell), slope = std::hypot(gx, gy);
    double warm = 281 - 0.0065 * std::max(0.0, z[i]), steep = std::clamp((slope - 0.4) / 0.4, 0.0, 1.0);
    int r = rock[hard(i)]; double soft = std::max(laid[i], sea > 0 ? 20.0 : 1.5 * (1 - steep));
    t.set(L::ground, i, z[i] - t.base); t.set(L::water, i, sea > 0 ? sea : filled[i] - z[i] > 0.5 ? filled[i] - z[i] : 0);
    t.set(L::rock, i, r); t.set(L::hardness, i, r == 7 ? 0.15 : r == 10 ? 1 : 0.5); t.set(L::bed_e, i, -0.08); t.set(L::bed_n, i, -0.17);
    t.set(L::bed_thickness, i, r == 7 ? -3 : r == 10 ? 1 : 0); t.set(L::bed_height, i, bed(i)); t.set(L::crack_direction, i, 65); t.set(L::crack_spacing, i, r == 7 ? -3 : r == 10 ? 0.6 : -0.2);
    t.set(L::rock_age, i, 28); t.set(L::loose, i, soft); t.set(L::grain, i, sea > 0 ? -2 : flow > 1 ? 5 - 0.5 * std::log2(1 + flow) : steep > 0 ? 6 : -4); t.set(L::roundness, i, flow > 1 ? 0.8 : 0.1);
    if (d >= 0 && sea == 0) { double w = flow / cell, l = std::hypot(d % N - x, d / N - y); t.set(L::flow_e, i, w * (d % N - x) / l); t.set(L::flow_n, i, w * (d / N - y) / l); }
    t.set(L::catchment, i, std::log2(area[i])); t.set(L::wetness, i, sea > 0 ? 1 : std::clamp(0.1 * std::log(area[i] / cell / std::max(slope, 1e-3)) - 0.5, 0.05, 1.0));
    t.set(L::warmth, i, warm); t.set(L::warmth_swing, i, 9); t.set(L::rain, i, RAIN * 1000); t.set(L::wind_n, i, 8); t.set(L::sunlight, i, 160);
    t.set(L::snow, i, std::max(0.0, (277 - warm) * 0.25) * (1 - steep)); t.set(L::snow_density, i, 300);
    bool tree = warm > 276 && steep < 0.8 && sea == 0; t.set(L::plant, i, sea > 0 ? 0 : tree ? 2 : warm > 273 ? 12 : 0);
    t.set(L::cover, i, sea > 0 ? 0 : tree ? 0.8 * (1 - steep) : warm > 273 ? 0.6 * (1 - steep) : 0); t.set(L::tree_cover, i, sea == 0 && tree ? 0.8 * (1 - steep) : 0); t.set(L::plant_height, i, tree ? 4 : -3); t.set(L::plant_health, i, 0.8);
    t.set(L::cause, i, sea > 0 ? 15 : laid[i] > 1 ? 5 : flow > 1 ? 4 : slide[i] > 30 ? 6 : 7); t.set(L::cause2, i, 1); t.set(L::cause_share, i, 0.7);
  }
  for (int i = 0; i < AREA; i++) {  // the simulated height is that of the stream; the average ground stands higher by the depth of its valley
    int x = i % N, y = i / N, d = o.down[i], k = 8; double deep = 0; const int64_t gx = int64_t(t.id.x) * CELLS + x - BORDER, gy = int64_t(t.id.y) * CELLS + y - BORDER;
    if (d >= 0 && z[i] > 0) { for (k = 0; Grid::DX[k] != d % N - x || Grid::DY[k] != d / N - y;) k++; deep = stream_depth((filled[i] - filled[d]) / o.run[i], RAIN * area[i], t.get(L::hardness, i), cell, RAIN, 9.81); }
    t.set(L::drains_to, i, k); t.set(L::river_x, i, 0.4 * disturbance(101 + t.id.level, t.id.face, gx, gy)); t.set(L::river_y, i, 0.4 * disturbance(201 + t.id.level, t.id.face, gx, gy));
    t.set(L::river_height, i, z[i] - t.base); t.set(L::ground, i, z[i] + deep - t.base);
  }
  int best = 0; for (int y = 100; y < 200; y++) for (int x = 60; x < 200; x++) if (int i = Tile::at(x, y); area[i] > area[best] && z[i] > 20) best = i;
  double fx = best % N - BORDER + 0.7, fy = best / N - BORDER + 0.7;  // the spot, in cells of the current tile
  for (;;) {
    char name[64]; snprintf(name, sizeof name, "/pelagos-0-%d-%u-%u.tile", t.id.level, t.id.x, t.id.y); t.write(argv[1] + std::string(name)); puts(name + 1);
    if (t.id.level == 18) break;
    int qx = fx >= CELLS / 2, qy = fy >= CELLS / 2; t = refine(t, qx, qy); fx = 2 * (fx - qx * CELLS / 2); fy = 2 * (fy - qy * CELLS / 2);
  }
}
