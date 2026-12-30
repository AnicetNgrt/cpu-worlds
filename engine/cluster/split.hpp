// Who draws what. Cost is remembered per cell of 32 x 32 pixels. Each VM owns one compact region with straight borders (a power diagram:
// a tile goes to the VM with the smallest distance² - weight). Weights move until every region costs what its VM can do, then they rest.
#pragma once
#include <algorithm>
#include <numeric>
#include "../shared/core.hpp"
#include "../shared/simd.hpp"
namespace cw {
inline constexpr int CELL = 32, ACROSS = WIDTH / CELL, DOWN = (HEIGHT + CELL - 1) / CELL, GRID = ACROSS * DOWN;
using Cells = std::vector<float>;
struct Tiled { Rect at; float cost; int owner; };                       // cost: predicted CPU-seconds
struct Site { int vm; float x, y, weight; };                            // pixels, pixels²
inline Rect cell_rect(int i) { int x = i % ACROSS * CELL, y = i / ACROSS * CELL; return {x, y, x + CELL, std::min(y + CELL, HEIGHT)}; }
template <class Use> void each_cell(Rect r, Use use) { for (int y = r.y0 / CELL; y < DOWN && y * CELL < r.y1; y++) for (int x = r.x0 / CELL; x < ACROSS && x * CELL < r.x1; x++) use(y * ACROSS + x); }

// What the cells of `from` cost, seen by the camera `to`. Only turning and zooming count, which is what moves cost across the picture fast.
inline Cells turn(const Cells& cells, const Camera& from, const Camera& to) {
  auto same = [](V3 a, V3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; };
  if (same(from.right, to.right) && same(from.up, to.up) && same(from.back, to.back) && from.fov_y == to.fov_y) return cells;
  Cells r(GRID); double k = 1 / from.pixel();
  for (int i = 0; i < GRID; i++) {
    Rect c = cell_rect(i); F3 q = to.ray((c.x0 + c.x1) * 0.5f, (c.y0 + c.y1) * 0.5f); V3 d{q.x, q.y, q.z}; double ahead = -dot(d, from.back); float x = -1, y = -1;
    if (ahead > 0.01) x = float(WIDTH / 2.0 + dot(d, from.right) / ahead * k) / CELL - 0.5f, y = float(HEIGHT / 2.0 - dot(d, from.up) / ahead * k) / CELL - 0.5f;
    x = std::clamp(x, 0.f, ACROSS - 1.f); y = std::clamp(y, 0.f, DOWN - 1.f); int a = std::min(int(x), ACROSS - 2), b = std::min(int(y), DOWN - 2); x -= float(a); y -= float(b); const float* p = &cells[size_t(b * ACROSS + a)];
    r[size_t(i)] = (p[0] * (1 - x) + p[1] * x) * (1 - y) + (p[ACROSS] * (1 - x) + p[ACROSS + 1] * x) * y;
  }
  return r;
}

// Tiles of 64 x 64. A tile that costs more than `most` is given out as its four quarters.
inline std::vector<Tiled> cut(const Cells& cost, float most) {
  std::vector<Tiled> r;
  for (int y = 0; y < HEIGHT; y += 64) for (int x = 0; x < WIDTH; x += 64) {
    Rect t{x, y, x + 64, std::min(y + 64, HEIGHT)}; float sum = 0; each_cell(t, [&](int c) { sum += cost[size_t(c)]; });
    if (sum <= most) r.push_back({t, sum, -1}); else each_cell(t, [&](int c) { r.push_back({cell_rect(c), cost[size_t(c)], -1}); });
  }
  return r;
}

class Regions {
 public:
  std::vector<Site> sites;
  std::vector<int> owner = std::vector<int>(GRID, -1);                  // per cell, as last given out
  // Gives every tile an owner. can[vm]: share of the work each VM should get; 0: none. Shares add up to 1.
  void give(std::vector<Tiled>& tiles, const std::vector<double>& can) {
    double total = 1e-12; for (auto& t : tiles) total += t.cost;
    bool changed = false; std::vector<char> here(can.size());
    for (size_t i = 0; i < sites.size();) { size_t v = size_t(sites[i].vm); if (v < can.size() && can[v] > 0) here[v] = 1, i++; else sites.erase(sites.begin() + long(i)), changed = true; }
    if (sites.empty()) for (auto& o : owner) o = -1;
    for (size_t v = 0; v < can.size(); v++) if (can[v] > 0 && !here[v]) { add(int(v), tiles); changed = true; }
    if (sites.empty()) return;
    const size_t n = sites.size(); std::vector<double> want(n), load(n), area(n); for (size_t i = 0; i < n; i++) want[i] = can[size_t(sites[i].vm)] * total;
    std::vector<int> pick(tiles.size()), place(can.size(), -1); for (size_t i = 0; i < n; i++) place[size_t(sites[i].vm)] = int(i);
    auto worst = [&] { double w = 0; for (size_t i = 0; i < n; i++) w = std::max(w, load[i] / want[i]); return w; };
    auto weigh = [&] { std::fill(load.begin(), load.end(), 0); std::fill(area.begin(), area.end(), 0); for (size_t t = 0; t < tiles.size(); t++) { Rect r = tiles[t].at; load[size_t(pick[t])] += tiles[t].cost; area[size_t(pick[t])] += (r.x1 - r.x0) * (r.y1 - r.y0); } };
    if (!changed) {  // rest: keep the regions of the last picture while they are good enough
      bool whole = true;
      for (size_t t = 0; t < tiles.size(); t++) { int o = owner[size_t(tiles[t].at.y0 / CELL * ACROSS + tiles[t].at.x0 / CELL)]; int p = o >= 0 && size_t(o) < place.size() ? place[size_t(o)] : -1; if (p < 0) { whole = false; break; } pick[t] = p; }
      if (whole) { weigh(); if (worst() < 1.06) { finish(tiles, pick); return; } }
    }
    std::vector<int> best; double least = 1e30; std::vector<Site> kept;
    for (int round = 0; round < 60; round++) {
      nearest(tiles, pick); weigh(); double w = worst(); if (w < least) least = w, best = pick, kept = sites; if (w < 1.03) break;
      std::vector<double> cx(n), cy(n); for (size_t t = 0; t < tiles.size(); t++) { Rect r = tiles[t].at; double a = (r.x1 - r.x0) * (r.y1 - r.y0); size_t p = size_t(pick[t]); cx[p] += a * (r.x0 + r.x1) / 2; cy[p] += a * (r.y0 + r.y1) / 2; }
      for (size_t i = 0; i < n; i++) {
        if (area[i] <= 0) { size_t big = 0; for (size_t j = 0; j < n; j++) if (load[j] / want[j] > load[big] / want[big]) big = j; sites[i].x = sites[big].x + float(i % 7) * 5 - 15; sites[i].y = sites[big].y + float(i % 5) * 6 - 12; sites[i].weight = sites[big].weight; continue; }
        sites[i].weight += float((std::clamp(want[i] / std::max(load[i], 1e-9), 0.5, 2.0) - 1) * area[i] / M_PI * (round < 30 ? 0.6 : 0.25));
        if (round < 20) sites[i].x += float(cx[i] / area[i] - sites[i].x) * 0.25f, sites[i].y += float(cy[i] / area[i] - sites[i].y) * 0.25f;
      }
      double mean = 0; for (auto& s : sites) mean += s.weight / double(n); for (auto& s : sites) s.weight -= float(mean);
    }
    pick = best; sites = kept; weigh(); even_out(tiles, pick, load, want); finish(tiles, pick);
  }
 private:
  static float gap(const Site& s, const Rect& r) { float x = float(r.x0 + r.x1) / 2 - s.x, y = float(r.y0 + r.y1) / 2 - s.y; return x * x + y * y - s.weight; }
  void add(int vm, const std::vector<Tiled>& tiles) {  // a new VM starts on the costliest spot of the VM that has most to do
    std::vector<double> load; for (auto& t : tiles) { int o = owner[size_t(t.at.y0 / CELL * ACROSS + t.at.x0 / CELL)]; if (o < 0) continue; if (size_t(o) >= load.size()) load.resize(size_t(o) + 1); load[size_t(o)] += t.cost; }
    int busy = load.empty() ? -1 : int(std::max_element(load.begin(), load.end()) - load.begin()); double x = 0, y = 0, sum = 0; Rect top{0, 0, WIDTH, HEIGHT}; float most = -1;
    for (auto& t : tiles) if (busy < 0 || owner[size_t(t.at.y0 / CELL * ACROSS + t.at.x0 / CELL)] == busy) { x += t.cost * t.at.x0; y += t.cost * t.at.y0; sum += t.cost; if (t.cost > most) most = t.cost, top = t.at; }
    float weight = 0; for (auto& s : sites) if (s.vm == busy) weight = s.weight;
    sites.push_back({vm, float(top.x0 + top.x1) / 2, float(top.y0 + top.y1) / 2, weight}); int other = busy;
    if (other >= 0) for (auto& t : tiles) { const Site* old = nullptr; for (auto& s : sites) if (s.vm == other) old = &s; if (old && gap(sites.back(), t.at) < gap(*old, t.at)) each_cell(t.at, [&](int c) { if (owner[size_t(c)] == other) owner[size_t(c)] = vm; }); }
    else for (auto& o : owner) o = vm;
  }
  void nearest(const std::vector<Tiled>& tiles, std::vector<int>& pick) const {
    size_t n = sites.size(), wide = (n + 15) / 16 * 16; std::vector<float> x(wide, 1e9f), y(wide, 1e9f), w(wide, 0.f); for (size_t i = 0; i < n; i++) x[i] = sites[i].x, y[i] = sites[i].y, w[i] = sites[i].weight;
    for (size_t t = 0; t < tiles.size(); t++) {
      const Rect& r = tiles[t].at; F16 px = float(r.x0 + r.x1) / 2, py = float(r.y0 + r.y1) / 2, least = 1e30f; I16 at = 0;
      for (size_t i = 0; i < wide; i += 16) { F16 a = px - F16::load(&x[i]), b = py - F16::load(&y[i]), d = mad(a, a, mad(b, b, -F16::load(&w[i]))); M16 m = d < least; least = pick16(m, d, least); at = cw::pick(m, STEPS + I16(int(i)), at); }
      alignas(64) float d[16]; alignas(64) int k[16]; least.store(d); at.store(k); int b = 0; for (int i = 1; i < 16; i++) if (d[i] < d[b] || (d[i] == d[b] && k[i] < k[b])) b = i;
      pick[t] = k[b];
    }
  }
  static F16 pick16(M16 m, F16 a, F16 b) { return cw::pick(m, a, b); }
  // Straight borders cannot split a tile. Move single tiles at the border from the fullest VM to the neighbour that gains least by it.
  void even_out(const std::vector<Tiled>& tiles, std::vector<int>& pick, std::vector<double>& load, const std::vector<double>& want) const {
    for (size_t step = 0; step < sites.size() * 8; step++) {
      size_t full = 0; for (size_t i = 0; i < sites.size(); i++) if (load[i] / want[i] > load[full] / want[full]) full = i;
      double now = load[full] / want[full], score = 1e30; size_t tile = 0; int to = -1; if (now < 1.01) return;
      for (size_t t = 0; t < tiles.size(); t++) if (pick[t] == int(full)) for (size_t j = 0; j < sites.size(); j++) {
        double then = (load[j] + tiles[t].cost) / want[j]; if (j == full || then >= now - 0.002) continue;
        double s = double(gap(sites[j], tiles[t].at) - gap(sites[full], tiles[t].at)) + 20000 * std::max(0.0, then - 1); if (s < score) score = s, tile = t, to = int(j);
      }
      if (to < 0) return; load[full] -= tiles[tile].cost; load[size_t(to)] += tiles[tile].cost; pick[tile] = to;
    }
  }
  void finish(std::vector<Tiled>& tiles, const std::vector<int>& pick) { for (size_t t = 0; t < tiles.size(); t++) { int vm = sites[size_t(pick[t])].vm; tiles[t].owner = vm; each_cell(tiles[t].at, [&](int c) { owner[size_t(c)] = vm; }); } }
};
}  // namespace cw
