// Measures land and checks what must hold. Real and simulated land go through the same code, so the ranges come from real land.
// laws patch <planet> <data or -> <level of the World> <tiles or -> <latitude> <longitude> <cell size in metres>...   one line of numbers for each size
// laws world <planet> <data> <level of the World>                                                                    water, balance and grid of the whole planet
// laws chain <planet> <data or -> <level of the World> <tiles or -> <latitude> <longitude>                          each level against the one above
// laws coarse <planet> <data or -> <level of the World> <tiles or -> <latitude> <longitude> <level> <out folder>    forgets all but this level of measured
//                                                     land, finds its rivers and writes the tile, so that refine() can grow the rest and be compared with the truth
#include <complex>
#include <cstdlib>
#include <cstring>
#include <map>
#include <numeric>
#include <queue>
#include "../materials/material.hpp"
#include "land.hpp"
using namespace cw;
namespace {
constexpr double RAD = 0.01745329251994329577;
void print(const char* name, double v) { printf(" \"%s\": %.5g,", name, std::isfinite(v) ? v : -999.0); }
struct Line { double slope, scatter; };
Line fit(const std::vector<double>& x, const std::vector<double>& y) {
  double n = double(x.size()), mx = 0, my = 0, xx = 0, xy = 0, r = 0; if (n < 3) return {NAN, NAN};
  for (size_t i = 0; i < x.size(); i++) mx += x[i] / n, my += y[i] / n;
  for (size_t i = 0; i < x.size(); i++) xx += (x[i] - mx) * (x[i] - mx), xy += (x[i] - mx) * (y[i] - my);
  for (size_t i = 0; i < x.size(); i++) r += std::pow(y[i] - my - xy / xx * (x[i] - mx), 2);
  return {xy / xx, std::sqrt(r / n)};
}
double share(std::vector<float> v, double p) { if (v.empty()) return NAN; auto i = v.begin() + int64_t(p * double(v.size() - 1)); std::nth_element(v.begin(), i, v.end()); return *i; }
void fft(std::complex<float>* a, int n, int step, std::vector<std::complex<float>>& t) {  // length a power of two
  t.resize(n); for (int i = 0; i < n; i++) t[i] = a[i * step];
  for (int i = 1, j = 0; i < n; i++) { int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(t[i], t[j]); }
  for (int l = 2; l <= n; l <<= 1) for (int k = 0; k < l / 2; k++) { auto w = std::polar(1.f, float(-2 * M_PI * k / l)); for (int i = k; i < n; i += l) { auto u = t[i], v = t[i + l / 2] * w; t[i] = u + v, t[i + l / 2] = u - v; } }
  for (int i = 0; i < n; i++) a[i * step] = t[i];
}
void fft2(std::vector<std::complex<float>>& a, int n) {
#pragma omp parallel
  { std::vector<std::complex<float>> t;
#pragma omp for
    for (int y = 0; y < n; y++) fft(&a[size_t(y) * n], n, 1, t);
#pragma omp for
    for (int x = 0; x < n; x++) fft(&a[x], n, n, t); }
}
// Every cell drains to the edge or the sea through the lowest pass, then by the steepest way.
struct Drain { std::vector<int> down, order; std::vector<float> filled; };
Drain drain(const std::vector<float>& z, const std::vector<uint8_t>& wet, int n) {
  Drain d{std::vector<int>(z.size(), -1), {}, z}; d.order.reserve(z.size()); using Q = std::pair<float, int>; std::priority_queue<Q, std::vector<Q>, std::greater<>> open; std::vector<uint8_t> seen(z.size());
  for (int i = 0; i < int(z.size()); i++) if (wet[i] || i % n == 0 || i % n == n - 1 || i < n || i >= n * (n - 1)) open.push({z[i], i}), seen[i] = 1;
  while (!open.empty()) {
    auto [h, i] = open.top(); open.pop(); d.order.push_back(i); int x = i % n, y = i / n; double best = 0;
    for (int k = 0; k < 8; k++) {
      int u = x + Grid::DX[k], v = y + Grid::DY[k], j = v * n + u; if (u < 0 || v < 0 || u >= n || v >= n) continue;
      if (!seen[j]) seen[j] = 1, d.filled[j] = std::max(z[j], h), d.down[j] = i, open.push({d.filled[j], j});
      else if (seen[j] == 2 && d.down[i] >= 0) { double s = (d.filled[i] - d.filled[j]) / (k % 2 ? M_SQRT2 : 1); if (s > best) best = s, d.down[i] = j; }
    }
    seen[i] = 2;
  }
  return d;
}
void patch(Land& land, V3 spot, double size) {
  const int level = int(std::lround(std::log2(land.cell(0) / size))), n = 1024; const int64_t all = int64_t(256) << level; if (level < 2 || level > land.finest) return;
  const Spot s = land.spot(spot, level); const int64_t x0 = std::clamp(int64_t(s.x) - n / 2, int64_t(0), all - n), y0 = std::clamp(int64_t(s.y) - n / 2, int64_t(0), all - n);
  std::vector<float> z(n * n), loose(n * n); std::vector<uint8_t> wet(n * n); const double cell = land.cell(level); const size_t cells = z.size();
  const double base = land.node({uint8_t(land.planet), uint8_t(s.face), uint8_t(level), uint32_t(x0 >> 8), uint32_t(y0 >> 8)}).tile.base;
#pragma omp parallel for schedule(dynamic, 16)
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    const int64_t gx = x0 + x, gy = y0 + y; const Node& t = land.node({uint8_t(land.planet), uint8_t(s.face), uint8_t(level), uint32_t(gx >> 8), uint32_t(gy >> 8)}); const int c = Tile::at(int(gx & 255), int(gy & 255));
    z[y * n + x] = float(t.top[c] + (t.tile.base - base)), wet[y * n + x] = t.wet[c], loose[y * n + x] = t.tile.has(L::loose) ? float(t.tile.get(L::loose, c)) : 0; }
  std::vector<float> slope, dry, curve; double g4 = 0, g8 = 0, weight = 0, pits = 0, detail = 0, steep = 0, covered = 0; size_t land_cells = 0;
  for (int y = 1; y < n - 1; y++) for (int x = 1; x < n - 1; x++) {
    const int i = y * n + x; if (wet[i]) continue; land_cells++; dry.push_back(z[i]);
    const double gx = (z[i + 1] - z[i - 1]) / (2 * cell), gy = (z[i + n] - z[i - n]) / (2 * cell), g = std::hypot(gx, gy), turn = std::atan2(gy, gx), c = (z[i - 1] + z[i + 1] + z[i - n] + z[i + n] - 4.0 * z[i]) / cell;
    slope.push_back(float(g)); g4 += g * std::cos(4 * turn), g8 += g * std::cos(8 * turn), weight += g; curve.push_back(float(c));
    bool low = true; for (int k = 0; k < 8; k++) low &= z[i + Grid::DY[k] * n + Grid::DX[k]] > z[i]; pits += low;
    if (loose[i] > 2) covered++, steep += g > 0.8;
    if (x % 2 && y % 2 && x < n - 3 && y < n - 3) {  // what this level adds to the one above: the cell against the mean of its 2 x 2, smoothed
      double m = 0; for (int b = -2; b < 4; b++) for (int a = -2; a < 4; a++) if (x + a >= 0 && y + b >= 0) m += z[i + b * n + a] * (a < 0 ? 3 : a < 2 ? 9 : 0) * (b < 0 ? 3 : b < 2 ? 9 : 0); double w = 0; for (int b = -2; b < 2; b++) for (int a = -2; a < 2; a++) if (x + a >= 0 && y + b >= 0) w += (a < 0 ? 3 : 9) * (b < 0 ? 3 : 9);
      detail += std::pow(z[i] - m / w, 2) * 4; }
  }
  const double m = double(land_cells); printf("{\"cell\": %.4g, \"land\": %.3g,", cell, m / double((n - 2) * (n - 2))); if (m < 20000) { puts(" \"sea\": 1}"); return; }
  const double lo = share(dry, 0.01), mid = share(dry, 0.5), hi = share(dry, 0.99), mean = std::accumulate(dry.begin(), dry.end(), 0.0) / m;
  const double hollow = share(curve, 0.95), ridge = share(curve, 0.05);  // rivers cut sharp hollows, noise is the same upside down
  print("relief", hi - lo); print("fill", (mean - lo) / (hi - lo)); print("median_height", (mid - lo) / (hi - lo)); print("slope_middle", share(slope, 0.5)); print("slope_steepest_1pc", share(slope, 0.99));
  print("grid4", g4 / weight); print("grid8", g8 / weight); print("pits_per_1000", 1000 * pits / m); print("valley_ridge_skew", (hollow + ridge - 2 * share(curve, 0.5)) / (hollow - ridge)); print("detail", std::sqrt(detail / m) / cell);
  if (covered > 1000) print("loose_too_steep", steep / covered);
  // Rivers.
  const Drain d = drain(z, wet, n); std::vector<float> area(cells, 1), run(cells); std::vector<uint8_t> strahler(cells), twice(cells); constexpr int STREAM = 100;
  std::map<int, std::pair<double, double>> by_area; std::map<int, std::pair<double, double>> hack; double ways[8] = {}; std::vector<double> streams(16);
  for (size_t k = d.order.size(); k-- > 0;) {
    const int i = d.order[k], j = d.down[i]; if (strahler[i] == 0 && area[i] >= STREAM) strahler[i] = 1; if (twice[i]) strahler[i]++;
    if (j < 0) { if (strahler[i]) streams[strahler[i]]++; continue; }
    const double r = j % n != i % n && j / n != i / n ? M_SQRT2 : 1; area[j] += area[i]; run[j] = std::max(run[j], float(run[i] + r));
    if (area[i] >= STREAM) {
      const int bin = int(std::floor(2 * std::log2(area[i]))); by_area[bin].first += (d.filled[i] - d.filled[j]) / (r * cell), by_area[bin].second++; hack[bin].first += std::log2(run[i] + 1.0), hack[bin].second++;
      for (int q = 0; q < 8; q++) if (j == i + Grid::DY[q] * n + Grid::DX[q]) ways[q]++;
      if (strahler[i] > strahler[j]) strahler[j] = strahler[i], twice[j] = 0; else if (strahler[i] == strahler[j]) twice[j] = 1;
    }
  }
  for (int i = 0; i < int(cells); i++) if (int j = d.down[i]; j >= 0 && strahler[i] && strahler[j] > strahler[i]) streams[strahler[i]]++;
  std::vector<double> lx, ly, hx, hy, ox, oy;
  for (auto& [b, v] : by_area) if (v.second > 30 && v.first > 0) lx.push_back(b / 2.0), ly.push_back(std::log2(v.first / v.second));
  for (auto& [b, v] : hack) if (v.second > 30) hx.push_back(b / 2.0), hy.push_back(v.first / v.second);
  for (int o = 1; o < 16; o++) if (streams[o] >= 3) ox.push_back(o), oy.push_back(std::log2(streams[o]));
  double all_ways = 0, square = 0; for (int q = 0; q < 8; q++) all_ways += ways[q], square += q % 2 ? 0 : ways[q];
  print("concavity", -fit(lx, ly).slope); print("concavity_scatter", fit(lx, ly).scatter); print("hack", fit(hx, hy).slope); print("branching", std::exp2(-fit(ox, oy).slope)); print("streams_along_axes", square / std::max(1.0, all_ways));
  // Hollows without a way out: craters, dune valleys, sinkholes.
  std::vector<uint8_t> done(cells); std::vector<double> sizes; std::vector<float> depths; std::vector<int> todo;
  for (int i = 0; i < int(cells); i++) if (!done[i] && d.filled[i] - z[i] > 0.002 * cell) {
    double count = 0, deep = 0; todo = {i}; done[i] = 1;
    while (!todo.empty()) { const int c = todo.back(); todo.pop_back(); count++; deep = std::max(deep, double(d.filled[c] - z[c])); for (int k = 0; k < 8; k += 2) { const int u = c % n + Grid::DX[k], v = c / n + Grid::DY[k], j = v * n + u; if (u >= 0 && v >= 0 && u < n && v < n && !done[j] && d.filled[j] - z[j] > 0.002 * cell) done[j] = 1, todo.push_back(j); } }
    if (count >= 30) sizes.push_back(2 * std::sqrt(count / M_PI) * cell), depths.push_back(float(deep / sizes.back()));
  }
  std::sort(sizes.rbegin(), sizes.rend()); std::vector<double> sx, sy; for (size_t i = 9; i < sizes.size(); i = i * 5 / 4 + 1) sx.push_back(std::log2(sizes[i])), sy.push_back(std::log2(double(i + 1)));
  print("hollows", double(sizes.size())); if (sizes.size() > 40) print("hollow_sizes", fit(sx, sy).slope), print("hollow_depth", share(depths, 0.5));
  // Repeats and spacing.
  std::vector<std::complex<float>> f(cells); double sum = 0; for (float v : z) sum += v / double(cells);
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) f[y * n + x] = float((z[y * n + x] - sum) * (0.5 - 0.5 * std::cos(2 * M_PI * (x + 0.5) / n)) * (0.5 - 0.5 * std::cos(2 * M_PI * (y + 0.5) / n)));
  fft2(f, n); std::map<int, std::pair<double, double>> ring;
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const double k = std::hypot(std::min(x, n - x), std::min(y, n - y)); if (k >= 1) { auto& r = ring[int(std::floor(4 * std::log2(k)))]; r.first += std::norm(f[y * n + x]), r.second++; } }
  std::vector<double> px, py; for (auto& [b, v] : ring) if (b >= 8 && b <= 34) px.push_back(b / 4.0), py.push_back(std::log2(v.first / v.second + 1e-30));
  const Line power = fit(px, py); double bump = -99, at = 0; for (size_t i = 2; i + 2 < px.size(); i++) if (double v = py[i] - (py[i - 2] + py[i + 2]) / 2; v > bump) bump = v, at = px[i];
  print("spectrum", -power.slope); print("spectrum_bump", bump); print("bump_length", n * cell / std::exp2(at));
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const double k = std::hypot(std::min(x, n - x), std::min(y, n - y)); f[y * n + x] = float(k < 12 ? 0 : std::norm(f[y * n + x]) * std::pow(k, -power.slope - 1)); }  // evened out, so that only repeats stand up
  fft2(f, n); const double whole = f[0].real(); double again = 0, where = 0; for (int y = 0; y < n / 2; y++) for (int x = 0; x < n; x++) { const double r = std::hypot(std::min(x, n - x), y); if (r > 24 && r < n / 2) if (double v = f[y * n + x].real() / whole; v > again) again = v, where = r * cell; }
  print("repeat", again); printf(" \"repeat_length\": %.4g}\n", where);
}
void coarse(Land& land, V3 spot, int level, const std::string& out) {
  const Spot s = land.spot(spot, level); const int n = 1024; const int64_t all = int64_t(256) << level, x0 = std::clamp(int64_t(s.x) - n / 2, int64_t(0), all - n), y0 = std::clamp(int64_t(s.y) - n / 2, int64_t(0), all - n);
  if (level < 2 || level > 6) throw std::runtime_error("the level must be 2 to 6: cell numbers of finer worlds do not fit");
  std::vector<float> z(size_t(n) * n); std::vector<uint8_t> wet(z.size());
#pragma omp parallel for schedule(dynamic, 16)
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {  // a stream lies at the lowest place of its cell
    float low = 1e9f; for (int k = 0; k < 16; k++) { double a, b; const Node& t = land.under({s.face, (x0 + x) * 4.0 + k % 4, (y0 + y) * 4.0 + k / 4}, level + 2, a, b); const int c = Tile::at(int(a), int(b)); low = std::min(low, float(t.tile.base + t.top[c])), wet[y * n + x] |= t.wet[c]; }
    z[y * n + x] = low; }
  const std::string folder = out + "/world"; std::filesystem::create_directories(out); const int64_t x1 = int64_t(s.x) >> 8, y1 = int64_t(s.y) >> 8;
  { World w(folder, land.planet, level); auto ground = w.field("ground"), receiver = w.field("receiver"), discharge = w.field("discharge"), catchment = w.field("catchment"); const Drain d = drain(z, wet, n); std::vector<double> area(z.size(), land.cell(level) * land.cell(level));
    for (size_t k = d.order.size(); k-- > 0;) {
      const int i = d.order[k], j = d.down[i] < 0 ? i : d.down[i]; auto number = [&](int c) { return w.grid.index({s.face, x0 + c % n, y0 + c / n}); }; const int64_t c = number(i); if (j != i) area[j] += area[i];
      ground[c] = d.filled[i], receiver[c] = std::bit_cast<float>(uint32_t(number(j))), discharge[c] = float(area[i] * 0.5 / river::YEAR), catchment[c] = float(std::log2(area[i])); }
    for (int64_t ty = y1 - 1; ty <= y1 + 1; ty++) for (int64_t tx = x1 - 1; tx <= x1 + 1; tx++) {
      if (tx * 256 - 9 < x0 || ty * 256 - 9 < y0 || tx * 256 + 265 >= x0 + n || ty * 256 + 265 >= y0 + n) continue;
      Tile t; t.id = {uint8_t(land.planet), uint8_t(s.face), uint8_t(level), uint32_t(tx), uint32_t(ty)}; std::vector<int64_t> from(AREA); double low = 1e9;
      for (int y = -BORDER; y < CELLS + BORDER; y++) for (int x = -BORDER; x < CELLS + BORDER; x++) { const int64_t c = w.grid.index({s.face, tx * 256 + x, ty * 256 + y}); from[Tile::at(x, y)] = c, low = std::min(low, double(ground[c])); }
      t.base = std::floor(low); for (int i = 0; i < AREA; i++) t.set(L::catchment, i, catchment[from[i]]), t.set(L::hardness, i, 0.5); add_streams(w, from, 9.81, t);
      t.write(out + "/" + NAME[land.planet] + "-" + std::to_string(s.face) + "-" + std::to_string(level) + "-" + std::to_string(tx) + "-" + std::to_string(ty) + ".tile"); } }
  std::filesystem::remove_all(folder);  // this function made it, only to hold what add_streams reads
}
void whole(const std::string& data, Planet planet, int level) {
  World w(data, planet, level); const Grid& g = w.grid; auto ground = w.field("ground"); const bool sea = planet == PELAGOS || planet == EARTH, has_water = w.has("water"); std::span<float> water; if (has_water) water = w.field("water");
  auto top = [&](int64_t i) { return has_water ? ground[i] + water[i] : sea ? std::max(0.f, ground[i]) : ground[i]; }; auto is_wet = [&](int64_t i) { return has_water ? water[i] > 0 : sea && ground[i] <= 0; };
  double g4 = 0, g8 = 0, weight = 0, wet = 0, bad = 0, area = 0;
#pragma omp parallel for reduction(+ : g4, g8, weight, wet, bad, area)
  for (int64_t i = 0; i < g.cells; i++) {
    const double a = g.area(i); area += a; if (!std::isfinite(ground[i])) { bad++; continue; } if (is_wet(i)) { wet += a; continue; }
    const double gx = ground[g.neighbour(i, 0)] - ground[g.neighbour(i, 4)], gy = ground[g.neighbour(i, 2)] - ground[g.neighbour(i, 6)], s = std::hypot(gx, gy), t = std::atan2(gy, gx); g4 += s * std::cos(4 * t), g8 += s * std::cos(8 * t), weight += s; }
  std::vector<float> sample; for (int64_t i = 0; i < g.cells; i += std::max(int64_t(1), g.cells / 2'000'000)) sample.push_back(ground[i]);
  printf("{\"planet\": \"%s\", \"level\": %d,", NAME[planet], level); print("not_a_number", bad); print("wet_share", wet / area); print("grid4", g4 / weight); print("grid8", g8 / weight);
  for (double p : {0.001, 0.05, 0.25, 0.5, 0.75, 0.95, 0.999}) { char name[32]; snprintf(name, sizeof name, "height_%g", p); print(name, share(sample, p)); }
  if (const bool way = w.has("drains_to"); way || w.has("receiver")) {
    auto down = w.field(way ? "drains_to" : "receiver"); auto next = [&](int64_t i) { if (way) { const int k = int(down[i]); return k < 0 || k > 7 ? i : g.neighbour(i, k); } uint32_t j; memcpy(&j, &down[i], 4); return int64_t(j); };
    std::vector<uint32_t> end(g.cells, UINT32_MAX); std::vector<int64_t> path; double loops = 0, dry = 0, up = 0, land = 0, out_of_range = 0;
    for (int64_t i = 0; i < g.cells; i++) {
      path.clear(); int64_t j = i; while (end[j] == UINT32_MAX) { end[j] = UINT32_MAX - 1; path.push_back(j); int64_t k = next(j); if (k >= g.cells) { out_of_range++; k = j; } if (k == j) { end[j] = uint32_t(j); break; } j = k; }
      if (end[j] == UINT32_MAX - 1) loops++, end[j] = uint32_t(j);
      for (int64_t p : path) end[p] = end[j];
    }
    for (int64_t i = 0; i < g.cells; i++) if (!is_wet(i)) { const double a = g.area(i); land += a; if (!is_wet(end[i])) dry += a; const int64_t j = std::min(next(i), g.cells - 1); if (top(j) > top(i) + 0.01) up += a; }
    print("river_loops", loops); print("receivers_out_of_range", out_of_range); print("land_draining_to_dry_ends", dry / land); print("land_flowing_uphill", up / land);
    if (w.has("discharge") && w.has("runoff")) { auto q = w.field("discharge"), r = w.field("runoff"); double in = 0, out = 0;  // both in m3/s. Out is what reaches the sea or a basin without a way out; lakes on the way pass it on
      auto sea = [&](int64_t i) { return is_wet(i) && next(i) == i && q[i] <= 0; };
      for (int64_t i = 0; i < g.cells; i++) if (!sea(i)) { in += double(r[i]) * g.area(i) / 3.156e7; const int64_t j = next(i); if (j == i || j >= g.cells || sea(j)) out += q[i]; }
      print("rain_to_rivers", in); print("rivers_to_ends", out); }
  }
  puts(" \"cells\": 1}");
}
void chain(Land& land, V3 spot) {
  for (int level = 0; level < land.finest; level++) {
    const Spot s = land.spot(spot, level); const TileId id{uint8_t(land.planet), uint8_t(s.face), uint8_t(level), uint32_t(std::floor(s.x + 0.5)) >> 8, uint32_t(std::floor(s.y + 0.5)) >> 8}; const Tile& p = land.node(id).tile;
    const Tile* q[4]; for (int k = 0; k < 4; k++) q[k] = &land.node({id.planet, id.face, uint8_t(level + 1), id.x * 2 + k % 2, id.y * 2 + k / 2}).tile;
    double worst = 0, seam = 0, colour = 0; std::map<L, std::pair<double, double>> sums; int lost = 0, rivers = 0;
    auto paint = [](const Tile& t, int c) { material::Spot s{}; material::Look o;
#define TAKE(name) s.name[0] = float(t.get(L::name, c));
      TAKE(surface_age) TAKE(loose) TAKE(grain) TAKE(sorting) TAKE(roundness) TAKE(soil) TAKE(dust) TAKE(wetness) TAKE(snow) TAKE(snow_density) TAKE(snow_age) TAKE(ice) TAKE(warmth) TAKE(rain) TAKE(cover) TAKE(plant_health) TAKE(lichen) TAKE(heat) TAKE(sulphur) TAKE(melt)
#undef TAKE
      s.rock[0] = int(t.get(L::rock, c)), s.plant[0] = int(t.get(L::plant, c)), s.cause[0] = int(t.get(L::cause, c)); s.pixel[0] = float(t.id.cell_size()); s.nx[0] = s.ux[0] = 1; material::look(s, o); return std::array<double, 3>{o.red[0], o.green[0], o.blue[0]}; };
    for (int y = 0; y < CELLS; y++) for (int x = 0; x < CELLS; x++) {
      const int c = Tile::at(x, y); const Tile& t = *q[(y / 128) * 2 + x / 128]; const int f[4] = {Tile::at(2 * x & 255, 2 * y & 255), Tile::at((2 * x & 255) + 1, 2 * y & 255), Tile::at(2 * x & 255, (2 * y & 255) + 1), Tile::at((2 * x & 255) + 1, (2 * y & 255) + 1)};
      double m = 0; for (int i : f) m += t.height(i) / 4; worst = std::max(worst, std::fabs(m - p.height(c)));
      for (L l : {L::water, L::loose, L::snow, L::ice}) if (p.has(l)) { sums[l].first += p.get(l, c); for (int i : f) sums[l].second += t.get(l, i) / 4; }
      if (x % 4 == 0 && y % 4 == 0) { auto a = paint(p, c); std::array<double, 3> b{}; for (int i : f) { auto v = paint(t, i); for (int k = 0; k < 3; k++) b[k] += v[k] / 4; } for (int k = 0; k < 3; k++) colour += std::pow(a[k] - b[k], 2) / 3 / 4096; }
      if (p.has(L::catchment)) { const double a = p.get(L::catchment, c); if (a > std::log2(300 * p.id.cell_size() * p.id.cell_size()) && p.get(L::water, c) == 0) { rivers++; double best = 0; for (int i : f) best = std::max(best, t.get(L::catchment, i)); lost += best < a - 1; } }
    }
    for (int i = -BORDER; i < CELLS + BORDER; i++) for (int j = 0; j < BORDER; j++) seam = std::max(seam, std::fabs(q[0]->height(Tile::at(CELLS + j, std::min(i, 255))) - q[1]->height(Tile::at(j, std::min(i, 255)))));
    printf("{\"level\": %d,", level); print("cell", p.id.cell_size()); print("height_off", worst); print("seam", seam); print("colour_off", std::sqrt(colour)); if (rivers) print("rivers_lost", double(lost) / rivers);
    for (auto& [l, v] : sums) if (v.first > 0) { std::string name = std::string(info(l).name) + "_kept"; print(name.c_str(), v.second / v.first); }
    puts(" \"tile\": 1}");
  }
}
}  // namespace
int main(int argc, char** argv) {
  const std::string what = argc > 4 ? argv[1] : ""; int planet = 0; while (what.size() && planet < PLANETS && strcmp(NAME[planet], argv[2])) planet++;
  if (what == "world" && planet < PLANETS) return whole(argv[3], Planet(planet), atoi(argv[4])), 0;
  if ((what != "patch" && what != "chain" && what != "coarse") || argc < (what == "coarse" ? 10 : 8) || planet == PLANETS) return fprintf(stderr, "usage: see the top of laws.cpp\n"), 2;
  auto folder = [&](int i) { return strcmp(argv[i], "-") ? std::string(argv[i]) : std::string(); }; Land land(Planet(planet), folder(3), atoi(argv[4]), folder(5));
  const double lat = atof(argv[6]) * RAD, lon = atof(argv[7]) * RAD; const V3 spot{std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)};
  if (what == "coarse") return coarse(land, spot, atoi(argv[8]), argv[9]), 0;
  if (what == "chain") chain(land, spot); else for (int i = 8; i < argc; i++) patch(land, spot, atof(argv[i]));
}
