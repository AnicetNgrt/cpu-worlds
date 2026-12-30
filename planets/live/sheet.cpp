// Writes the sheet that tells the game what a land is (PERI_LAND, format: game/scene/render/land-sheet.hpp) from the plain layers of a region.
// sheet <out> <latitude> <longitude> <cells across> <cell in m> <folder> [the same five for a finer square inside, ...]
// A folder holds <layer>.f32 (values in the unit of planets/state/layers.def) or <layer>.u8 (numbers as stored there), row by row, as in squares.hpp.
#include <array>
#include <filesystem>
#include <map>
#include <numeric>
#include <string_view>
#include "squares.hpp"
#include "core.h"
#include "terrain.hpp"
#include "land-sheet.hpp"
using namespace cw::live; namespace sheet = peri::landsheet;
struct Def { int number; std::string_view name, type; double scale, offset; std::string_view unit; };
constexpr Def DEFS[] = {
#define LAYER(number, name, type, scale, offset, unit, ...) {number, #name, #type, scale, offset, #unit},
#include "../state/layers.def"
#undef LAYER
};
constexpr int number(std::string_view name) { for (const Def& d : DEFS) if (d.name == name) return d.number; return -1; }
#define SAME(name) static_assert(number(#name) == sheet::name, "land-sheet.hpp and layers.def disagree");
SAME(ground) SAME(water) SAME(ice) SAME(lake) SAME(lake_level) SAME(known) SAME(bed_start) SAME(rock) SAME(hardness) SAME(bed_e) SAME(bed_n) SAME(bed_thickness) SAME(bed_height) SAME(crack_direction) SAME(crack_spacing) SAME(loose) SAME(grain) SAME(sorting) SAME(roundness) SAME(soil) SAME(dust)
SAME(catchment) SAME(wetness) SAME(tide) SAME(snow) SAME(snow_density) SAME(snow_age) SAME(snow_drift) SAME(warmth) SAME(warmth_swing) SAME(rain) SAME(wind_e) SAME(wind_n)
SAME(plant) SAME(cover) SAME(plant_height) SAME(plant_health) SAME(lichen) SAME(tree_cover) SAME(needle_share) SAME(shrub_share) SAME(sand) SAME(sand_grass) SAME(shore) SAME(wash) SAME(beach) SAME(cliff) SAME(red) SAME(green) SAME(blue)
// bed_start (8) is left out until the rock faces are good: without it land-rock.hpp draws none. To work on them, put it back.
constexpr int CARRIED[] = {1, 3, 4, 5, 6, 10, 11, 12, 13, 14, 15, 16, 17, 20, 21, 22, 23, 24, 25, 32, 33, 36, 40, 41, 42, 50, 51, 52, 53, 54, 58, 60, 61, 63, 65, 66, 67, 68, 69, 91, 93, 94, 95, 96, 97, 98};  // a layer comes in with the first line of the game that reads it
constexpr int SLOW[] = {12, 13, 17, 36, 41, 42, 50, 51, 52, 53, 54, 93, 94, 95};  // these change little from cell to cell: half as many cells each way

template <class T> std::vector<T> load(const std::string& path) {
  FILE* f = fopen(path.c_str(), "rb"); if (!f) throw std::runtime_error("cannot read " + path);
  fseek(f, 0, SEEK_END); std::vector<T> v(size_t(ftell(f)) / sizeof(T)); rewind(f); const bool ok = fread(v.data(), sizeof(T), v.size(), f) == v.size(); fclose(f); if (!ok) throw std::runtime_error("cannot read " + path); return v;
}
// Lakes: which cells lie under still water, and how high it stands. Still: a cell in a block of 2 x 2 that is all water of one level. A chain of single cells is a river, whose water falls.
// A cell next to a lake knows the level too, so the ground between the two draws the shore.
void lakes(const std::vector<float>& ground, const std::vector<float>& water, int n, std::vector<float>& share, std::vector<float>& level) {
  share.assign(ground.size(), 0), level.assign(ground.size(), 0);
  const auto still = [&](int x, int y) {
    for (int b = std::max(1, y); b <= std::min(n - 1, y + 1); b++) for (int a = std::max(1, x); a <= std::min(n - 1, x + 1); a++) {
      float low = 1e30f, high = -1e30f; bool wet = true; for (const size_t j : {size_t(b - 1) * n + a - 1, size_t(b - 1) * n + a, size_t(b) * n + a - 1, size_t(b) * n + a}) { const float z = ground[j] + water[j]; wet &= water[j] > 0.2f && z > 0.5f, low = std::min(low, z), high = std::max(high, z); }
      if (wet && high - low < 0.1f) return true;
    }
    return false;
  };
#pragma omp parallel for
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const size_t i = size_t(y) * n + x; if (water[i] > 0.2f && still(x, y)) share[i] = 1, level[i] = ground[i] + water[i]; }
#pragma omp parallel for
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const size_t i = size_t(y) * n + x; if (share[i] > 0) continue;
    for (int b = std::max(0, y - 1); b <= std::min(n - 1, y + 1); b++) for (int a = std::max(0, x - 1); a <= std::min(n - 1, x + 1); a++) { const size_t j = size_t(b) * n + a; if (share[j] > 0) level[i] = std::max(level[i], ground[j] + water[j]); }
  }
}
double wave(double x, double y, int salt) {  // smooth, -1 to 1, one swing over two cells or so
  const double i = std::floor(x), j = std::floor(y), t = x - i, v = y - j, a = t * t * t * (t * (6 * t - 15) + 10), b = v * v * v * (v * (6 * v - 15) + 10); double sum = 0;
  for (int k = 0; k < 4; k++) { uint32_t h = uint32_t(int(i) + (k & 1)) * 0x1f123bb5u + uint32_t(int(j) + (k >> 1)) * 0x5a3b9c71u + uint32_t(salt) * 0x3d4d51cbu; h = (h ^ h >> 15) * 0x5bd1e995u, h = (h ^ h >> 13) * 0x2545f491u, h ^= h >> 16; sum += (k & 1 ? a : 1 - a) * (k >> 1 ? b : 1 - b) * (h * 2. / 4294967295. - 1); }
  return sum;
}
// How far this land counts against the older land round it: 1 in the middle, 0 at the edge, over some 50 km of uneven width. High ground reaches further out than the valleys between.
std::vector<float> known(const std::vector<float>& ground, int n, double cell, int m) {
  const int q = n / m; const double wide = cell * q, half = m * wide / 2; std::vector<double> g(size_t(m) * m), mean;
#pragma omp parallel for
  for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) { double s = 0; for (int b = 0; b < q; b++) for (int a = 0; a < q; a++) s += std::max(-50.f, ground[size_t(y * q + b) * n + x * q + a]); g[size_t(y) * m + x] = s / (q * q); }
  mean = g; const int reach = std::max(1, int(12e3 / wide));
  for (int pass = 0; pass < 4; pass++) { const auto from = mean; const int dx = pass & 1 ? 0 : 1, dy = 1 - dx;
#pragma omp parallel for
    for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) { double s = 0; for (int k = -reach; k <= reach; k++) s += from[size_t(std::clamp(y + k * dy, 0, m - 1)) * m + std::clamp(x + k * dx, 0, m - 1)]; mean[size_t(y) * m + x] = s / (2 * reach + 1); } }
  const auto ease = [](double t) { t = std::clamp(t, 0., 1.); return t * t * (3 - 2 * t); }; std::vector<float> out(g.size());
#pragma omp parallel for
  for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) {
    const double u = (x + .5) * wide - half, v = (y + .5) * wide - half, in = half - std::pow(std::pow(std::fabs(u), 6) + std::pow(std::fabs(v), 6), 1 / 6.), ridge = std::clamp((g[size_t(y) * m + x] - mean[size_t(y) * m + x]) / 600, -1., 1.);
    const double way = in + 24e3 * wave(u / 65e3, v / 65e3, 1) + 12e3 * wave(u / 29e3, v / 29e3, 2) + 6e3 * wave(u / 12e3, v / 12e3, 3) + 10e3 * ridge - 24e3;
    out[size_t(y) * m + x] = float(std::max(ease(way / 50e3) * ease(in / 14e3), ease((in - half * (1 - sheet::CORE) + 26e3) / 24e3)));
  }
  return out;
}
enum Mean { MEAN, KIND, LEVEL };  // of a number, of a kind (the most common one), of the level of a lake (0: no lake)
int side(const std::vector<float>& v) { return int(std::lround(std::sqrt(double(v.size())))); }
std::vector<float> halved(const std::vector<float>& v, int m, Mean how) {
  std::vector<float> half(size_t(m / 2) * (m / 2));
#pragma omp parallel for
  for (int y = 0; y < m / 2; y++) for (int x = 0; x < m / 2; x++) {
    const float *p = &v[size_t(2 * y) * m + 2 * x], c[4] = {p[0], p[1], p[m], p[m + 1]}; float& o = half[size_t(y) * (m / 2) + x];
    if (how == KIND) { int most = 0; for (int i = 0; i < 4; i++) { int same = 0; for (int j = 0; j < 4; j++) same += c[j] == c[i]; if (same > most) most = same, o = c[i]; } }
    else if (how == LEVEL) { int many = 0; for (float z : c) if (z > 0) o += z, many++; if (many) o /= float(many); }
    else o = (c[0] + c[1] + c[2] + c[3]) / 4;
  }
  return half;
}
int around(const std::vector<Square>& list, const std::vector<std::vector<float>>& all, int k) {  // the next wider square that holds square k and has this layer, -1: none
  for (int j = k - 1; j >= 0; j--) { const Square &s = list[size_t(j)], &q = list[size_t(k)]; double d[3] = {}; for (int i = 0; i < 3; i++) d[0] += q.c[i] * s.c[i], d[1] += q.c[i] * s.e[i], d[2] += q.c[i] * s.f[i];
    if (!all[size_t(j)].empty() && s.cell > q.cell && d[0] > 0 && std::max(std::fabs(d[1]), std::fabs(d[2])) * RADIUS + q.n * q.cell / 2 <= s.n * s.cell / 2 + s.cell) return j; }
  return -1;
}
void place(const Square& from, double cell, int n, int x, int y, const Square& to, double* at) {  // the middle of cell x, y (n along a side, this wide) in metres from the middle of the square `to`
  const double u = (x + .5 - .5 * n) * cell, v = (y + .5 - .5 * n) * cell, up = std::sqrt(RADIUS * RADIUS - u * u - v * v); at[0] = at[1] = 0;
  for (int i = 0; i < 3; i++) { const double p = from.c[i] * up + from.e[i] * u + from.f[i] * v; at[0] += p * to.e[i], at[1] += p * to.f[i]; }
}
// The value of a layer between its cells: cubic through 4 x 4 of them, never outside their range. a, b: in cells, 0 is the middle of the first one.
double between(const std::vector<float>& v, int m, double a, double b) {
  const double i = std::floor(a), l = std::floor(b); const auto weights = [](double f, double* c) { c[0] = f * (f * (2 - f) - 1) / 2, c[1] = (f * f * (3 * f - 5) + 2) / 2, c[2] = f * (f * (4 - 3 * f) + 1) / 2, c[3] = f * f * (f - 1) / 2; };
  double cx[4], cy[4], sum = 0, least = 1e30, most = -1e30; weights(a - i, cx), weights(b - l, cy);
  for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) { const double z = v[size_t(std::clamp(int(l) + r - 1, 0, m - 1)) * m + std::clamp(int(i) + c - 1, 0, m - 1)]; sum += cx[c] * cy[r] * z, least = std::min(least, z), most = std::max(most, z); }
  return std::clamp(sum, least, most);
}
// The land of a finer square comes from its own run and need not fit the wider one round it: over the outer tenth of its width it turns into it, metre by metre.
void rim(const std::vector<Square>& list, std::vector<std::vector<float>>& all, int k, bool kind) {
  const int j = around(list, all, k); if (j < 0) return;
  const Square &q = list[size_t(k)], &s = list[size_t(j)]; auto& v = all[size_t(k)]; const auto& wide = all[size_t(j)]; const int n = side(v), m = side(wide); const double cell = q.cell * q.n / n, big = s.cell * s.n / m;
#pragma omp parallel for schedule(dynamic, 16)
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    const double in = (std::min({x, y, n - 1 - x, n - 1 - y}) + .5) / n; if (in >= .1) continue;
    const double t = std::clamp((in - 1 / 32.) / (.1 - 1 / 32.), 0., 1.), w = t * t * t * (t * (6 * t - 15) + 10); float& o = v[size_t(y) * n + x]; double at[2]; place(q, cell, n, x, y, s, at);
    const double a = at[0] / big + .5 * m - .5, b = at[1] / big + .5 * m - .5;
    if (!kind) o = float(o * w + between(wide, m, a, b) * (1 - w)); else if (w < .5) o = wide[size_t(std::clamp(int(std::lround(b)), 0, m - 1)) * m + std::clamp(int(std::lround(a)), 0, m - 1)];
  }
}
// Rivers as lines: one smooth curve through the points where the water runs (river_x, river_y), each cell one piece of it from halfway to its donor to halfway to the cell it drains to.
// The water falls along it and never rises. A tile of 2 x 2 cells lists the pieces that reach it, in metres from its own middle. Read by game/scene/render/land-river.hpp.
struct River { std::vector<uint32_t> tiles; std::vector<float> pieces; double kilometres = 0; };
River river(const Square& s, const std::string& folder, const std::vector<float>& ground, const std::vector<float>& share, const std::vector<float>& level) {
  River out; const int n = s.n; const size_t all = size_t(n) * n; if (ground.size() != all || s.cell > 200) return out;  // wider cells know valleys, not rivers
  const auto field = [&](const char* name) { std::vector<float> v; if (std::filesystem::exists(folder + "/" + name + ".f32")) v = load<float>(folder + "/" + name + ".f32"); if (v.size() != all) v.clear(); return v; };
  std::vector<float> flow = field("discharge"), way = field("drains_to"), dx = field("river_x"), dy = field("river_y"), bed = field("river_height"); constexpr int X[8] = {1, 1, 0, -1, -1, -1, 0, 1}, Y[8] = {0, 1, 1, 1, 0, -1, -1, -1};
  if (flow.empty() || way.empty()) {
    const auto e = field("flow_e"), f = field("flow_n"); if (e.empty() || f.empty()) return out; flow.resize(all), way.resize(all);
#pragma omp parallel for
    for (size_t i = 0; i < all; i++) flow[i] = float(std::hypot(e[i], f[i]) * s.cell), way[i] = float(int(std::lround(std::atan2(f[i], e[i]) / 0.7853981633974483) + 8) % 8);
  }
  const auto wide = [&](size_t i) { return 4.5 * std::sqrt(std::max(0.f, flow[i])); };  // m, of a river at its mean flow
  const auto next = [&](size_t i) -> int64_t { const int k = int(way[i]); if (k < 0 || k > 7) return -1; const int x = int(i % n) + X[k], y = int(i / n) + Y[k]; return x < 0 || y < 0 || x >= n || y >= n ? -1 : int64_t(y) * n + x; };
  const auto lake = [&](size_t i) { return !share.empty() && share[i] > 0; }; const double least = std::max(.6, s.cell / 40);
  const auto inner = [&](size_t i) { const int x = int(i % n), y = int(i / n); return (std::min({x, y, n - 1 - x, n - 1 - y}) + .5) / n; };
  std::vector<uint8_t> runs(all), donors(all); std::vector<float> high(all, 1e9f); std::vector<size_t> order;
#pragma omp parallel for
  for (size_t i = 0; i < all; i++) runs[i] = inner(i) >= sheet::OWN && wide(i) >= least && ground[i] > -20;
  for (size_t i = 0; i < all; i++) if (runs[i]) if (const auto k = next(i); k >= 0 && runs[size_t(k)]) donors[size_t(k)]++;
  for (size_t i = 0; i < all; i++) if (runs[i] && !donors[i]) order.push_back(i);
  std::vector<std::vector<uint32_t>> list(size_t(n / 2) * (n / 2)); std::vector<std::array<double, sheet::PIECE>> pieces; std::vector<uint8_t> left = donors;
  for (size_t at = 0; at < order.size(); at++) if (const auto k = next(order[at]); k >= 0 && runs[size_t(k)] && !--left[size_t(k)]) order.push_back(size_t(k));  // from the springs down: every donor comes before the cell it drains to
  std::vector<std::array<float, 2>> spot(all); std::vector<int32_t> main(all, -1);  // in cells from the corner; the donor that brings the most water
  for (const size_t i : order) { spot[i] = {float(i % n) + .5f + (dx.empty() ? 0 : dx[i]), float(i / n) + .5f + (dy.empty() ? 0 : dy[i])}; if (const auto k = next(i); k >= 0) if (auto& m = main[size_t(k)]; m < 0 || flow[i] > flow[size_t(m)]) m = int32_t(i); }
  const auto under = [&](double x, double y) { return between(ground, n, x - .5, y - .5); };
  for (int pass = 0; pass < 10; pass++) {  // the way from cell to cell is a stair: water runs in bends, along the lowest ground there; the last passes only smooth
    const auto was = spot;
#pragma omp parallel for
    for (size_t at = 0; at < order.size(); at++) if (const size_t i = order[at]; main[i] >= 0) if (const auto k = next(i); k >= 0 && runs[size_t(k)]) {
      const auto &a = was[size_t(main[i])], &c = was[size_t(k)]; const double x = .5 * was[i][0] + .25 * (a[0] + c[0]), y = .5 * was[i][1] + .25 * (a[1] + c[1]), ax = c[1] - a[1], ay = a[0] - c[0], w = .3 / std::max(1e-3, std::hypot(ax, ay));
      const double low = under(x - ax * w, y - ay * w), here = under(x, y), high = under(x + ax * w, y + ay * w), step = pass > 6 || (here <= low && here <= high) ? 0 : low < high ? -w : w;
      const double bx = i % n + .5, by = double(i / n) + .5; spot[i] = {float(std::clamp(x + ax * step, bx - 1, bx + 1)), float(std::clamp(y + ay * step, by - 1, by + 1))};
    }
  }
  for (const size_t i : order) {  // the water: never over the ground that it runs on, and never up
    const double deep = .3 * std::pow(double(flow[i]), .36); const float top = float(under(spot[i][0], spot[i][1]) - .3); high[i] = std::max(0.f, std::min(high[i], lake(i) ? level[i] : bed.empty() || inner(i) < .1 ? top : std::min(top, float(bed[i] + deep))));
    if (const auto k = next(i); k >= 0 && runs[size_t(k)]) high[size_t(k)] = std::min(high[size_t(k)], high[i]);
  }
  const auto point = [&](size_t i, double* p) { p[0] = spot[i][0], p[1] = spot[i][1]; };
  const auto piece = [&](int64_t from, size_t i, int64_t to) {
    double p[2], a[2], c[2]; point(i, p), point(from < 0 ? i : size_t(from), a), point(to < 0 || !runs[size_t(to)] ? i : size_t(to), c); const auto h = [&](int64_t j) { return double(high[j < 0 || high[size_t(j)] > 1e8f ? i : size_t(j)]); };  // a cell without a river of its own: level from here on
    const double w = wide(i), deep = .3 * std::pow(double(flow[i]), .36), reach = .375 * 2 + w / s.cell / 2; std::array<double, sheet::PIECE> q{}; for (int d = 0; d < 2; d++) q[size_t(d)] = (a[d] + p[d]) / 2, q[size_t(2 + d)] = p[d], q[size_t(4 + d)] = (c[d] + p[d]) / 2;
    const auto joint = [&](double x, double y, double above, double below) { return std::max(below, std::min((above + below) / 2, under(x, y) - .1)); };  // not over the ground between two cells either
    q[6] = joint(q[0], q[1], h(from), h(int64_t(i))), q[7] = h(int64_t(i)), q[8] = joint(q[4], q[5], h(int64_t(i)), h(to)), q[9] = w / 2, q[10] = deep;
    const auto over = [&](double x, double y, double water) { return between(ground, n, x - .5, y - .5) - water - .1 - .15 * deep; }; q[11] = over(q[0], q[1], q[6]), q[13] = over(q[4], q[5], q[8]);  // how far the ground on the line stands over its bank
    q[12] = 2 * over((q[0] + 2 * q[2] + q[4]) / 4, (q[1] + 2 * q[3] + q[5]) / 4, (q[6] + 2 * q[7] + q[8]) / 4) - (q[11] + q[13]) / 2; const auto id = uint32_t(pieces.size()); pieces.push_back(q);
    out.kilometres += (std::hypot(q[2] - q[0], q[3] - q[1]) + std::hypot(q[4] - q[2], q[5] - q[3])) * s.cell / 1000;
    const auto span = [&](int d) { return std::pair(int(std::floor((std::min({q[size_t(d)], q[size_t(2 + d)], q[size_t(4 + d)]}) - reach) / 2)), int(std::floor((std::max({q[size_t(d)], q[size_t(2 + d)], q[size_t(4 + d)]}) + reach) / 2))); }; const auto [x0, x1] = span(0); const auto [y0, y1] = span(1);
    for (int y = std::max(0, y0); y <= std::min(n / 2 - 1, y1); y++) for (int x = std::max(0, x0); x <= std::min(n / 2 - 1, x1); x++) list[size_t(y) * (n / 2) + x].push_back(id);
  };
  for (const size_t i : order) if (!lake(i)) {
    const int64_t to = next(i); bool any = false; const int x = int(i % n), y = int(i / n);
    for (int k = 0; k < 8; k++) { const int a = x - X[k], b = y - Y[k]; if (a < 0 || b < 0 || a >= n || b >= n) continue; const size_t j = size_t(b) * n + a; if (runs[j] && int(way[j]) == k) piece(int64_t(j), i, to), any = true; }
    if (!any) piece(-1, i, to);
  }
  out.tiles.resize(list.size()); size_t most = 0;
  for (size_t t = 0; t < list.size(); t++) {
    auto& l = list[t]; most = std::max(most, l.size()); if (l.size() > 31) std::nth_element(l.begin(), l.begin() + 31, l.end(), [&](uint32_t a, uint32_t b) { return pieces[a][9] > pieces[b][9]; }), l.resize(31);  // the widest ones
    out.tiles[t] = uint32_t(out.pieces.size() / sheet::PIECE) << 5 | uint32_t(l.size()); const double mx = double(t % size_t(n / 2)) * 2 + 1, my = double(t / size_t(n / 2)) * 2 + 1;
    for (const uint32_t id : l) for (int k = 0; k < sheet::PIECE; k++) { const double v = pieces[id][size_t(k)]; out.pieces.push_back(float(k < 6 ? (v - (k & 1 ? my : mx)) * s.cell : v)); }
  }
  const auto cut = std::ranges::count_if(pieces, [](const auto& q) { return std::max(q[11], q[13]) > 5; }), over = std::ranges::count_if(pieces, [](const auto& q) { return std::min(q[11], q[13]) < -2; });
  printf("%s: %.0f km of rivers in %zu pieces, at most %zu in a tile. %.2f%% cut more than 5 m into the ground, %.2f%% stand more than 2 m over it\n", folder.c_str(), out.kilometres, pieces.size(), most, 100. * cut / pieces.size(), 100. * over / pieces.size()); return out;
}
int main(int argc, char** argv) try {
  if (argc < 7 || (argc - 2) % 5) return fprintf(stderr, "usage: sheet <out> <latitude> <longitude> <cells> <cell in m> <folder> [...]\n"), 2;
  std::vector<uint32_t> head(16); std::string part = std::string(argv[1]) + ".part", body = part + ".data"; FILE* data = fopen(body.c_str(), "wb"); if (!data) throw std::runtime_error("cannot write"); uint64_t at = 0;
  const auto put = [&](const void* p, size_t bytes) { if (fwrite(p, 1, bytes, data) != bytes) throw std::runtime_error("cannot write"); at += bytes; };
  const auto align = [&](size_t to) { static const char zero[4096]{}; put(zero, (to - at % to) % to); };
  const int squares = (argc - 2) / 5; head[0] = sheet::MAGIC, head[1] = sheet::VERSION, head[2] = uint32_t(squares);
  std::vector<std::vector<sheet::Row>> each(static_cast<size_t>(squares)); std::vector<Square> list; for (int k = 0; k < squares; k++) { char** a = argv + 2 + 5 * k; list.push_back(square(atof(a[0]), atof(a[1]), atoi(a[2]), atof(a[3]))); }
  const auto def = [](int number) -> const Def& { return *std::find_if(std::begin(DEFS), std::end(DEFS), [&](const Def& q) { return q.number == number; }); };
  const auto file = [&](int k, const Def& d) { return std::string(argv[6 + 5 * k]) + "/" + std::string(d.name); };
  using Layers = std::vector<std::vector<float>>;  // one layer of every square; empty: the square does not have it
  const auto read = [&](int number) {
    const Def& d = def(number); Layers all(list.size());
    for (int k = 0; k < squares; k++) { const std::string name = file(k, d); auto& v = all[size_t(k)];
      if (std::filesystem::exists(name + ".f32")) v = load<float>(name + ".f32");
      else if (std::filesystem::exists(name + ".u8")) { const auto b = load<uint8_t>(name + ".u8"); v.resize(b.size()); for (size_t i = 0; i < b.size(); i++) v[i] = d.unit == "id" ? b[i] : float(d.scale * (d.type == "i8" ? int8_t(b[i]) : b[i]) + d.offset); }
      if (v.empty()) continue;
      const int n = side(v); if (size_t(n) * n != v.size() || n < 4 || n > list[size_t(k)].n || list[size_t(k)].n % n || (n & (n - 1))) throw std::runtime_error(name + ": not a square of cells that fits " + argv[4 + 5 * k]);
      const auto bad = std::count_if(v.begin(), v.end(), [](float x) { return !std::isfinite(x); }); if (bad) throw std::runtime_error(name + ": " + std::to_string(bad) + " cells are not numbers");
      rim(list, all, k, d.unit == "id"); }
    return all;
  };
  Layers ground = read(sheet::ground), water = read(sheet::water), share(list.size()), level(list.size());
  for (size_t k = 0; k < list.size(); k++) if (!water[k].empty() && ground[k].size() == water[k].size()) {
    for (size_t i = 0; i < water[k].size(); i++) if (ground[k][i] + water[k][i] < 0.01f) water[k][i] = 0;  // the game draws the sea itself: here only lakes and rivers
    lakes(ground[k], water[k], side(water[k]), share[k], level[k]);
  }
  for (int k = 0; k < squares; k++) if (const River r = river(list[size_t(k)], argv[6 + 5 * k], ground[size_t(k)], share[size_t(k)], level[size_t(k)]); !r.pieces.empty()) {
    align(4096); sheet::Row row{}; row.layer = sheet::river_lines, row.type = sheet::LINES, row.n = uint32_t(list[size_t(k)].n / 2), row.levels = 1, row.scale = float(2 * list[size_t(k)].cell), row.offset = float(list[size_t(k)].cell), row.at = at;
    put(r.tiles.data(), r.tiles.size() * 4), align(64), row.start[1] = at - row.at, put(r.pieces.data(), r.pieces.size() * 4), row.start[2] = at - row.at; each[size_t(k)].push_back(row);
  }
  const std::vector<float> widest = ground[0];
  for (const int number : CARRIED) {
    const Def& d = def(number); const bool kind = d.unit == "id"; const Mean how = kind ? KIND : number == sheet::lake_level ? LEVEL : MEAN; Layers all;
    if (number == sheet::ground) all.swap(ground); else if (number == sheet::lake) all.swap(share); else if (number == sheet::lake_level) all.swap(level);
    else if (number == sheet::known) { all.resize(list.size()); if (!widest.empty()) all[0] = known(widest, list[0].n, list[0].cell, std::min(list[0].n, 256)); }
    else if (number == sheet::bed_start) { all = read(sheet::bed_height); for (auto& v : all) if (v.size() == widest.size()) for (size_t i = 0; i < v.size(); i++) v[i] = widest[i] - v[i]; else v.clear(); }  // smooth where the ground is rough, so it holds between the cells
    else all = read(number);
    for (int k = 0; k < squares; k++) {
      std::vector<float>& v = all[size_t(k)]; if (v.empty()) continue;
      if (std::ranges::count(SLOW, number)) v = halved(v, side(v), how);
      const std::string name = file(k, d); const int n = side(v); const auto [least, most] = std::minmax_element(v.begin(), v.end()); const float low = *least, high = *most;
      sheet::Row r{}; r.layer = uint32_t(number), r.n = uint32_t(n), r.scale = float(d.scale), r.offset = float(d.offset); r.type = number == 1 ? sheet::F32 : d.type == "u8" ? sheet::U8 : d.type == "i8" ? sheet::I8 : d.type == "u16" ? sheet::U16 : sheet::I16;
      if (kind) r.type = sheet::U8, r.scale = 1, r.offset = 0;
      if (d.type == "f32" && number != 1) r.offset = (low + high) / 2, r.scale = std::max(1e-6f, (high - low) / 65000);  // whole steps over the range that is there
      if (number == 1) {
#pragma omp parallel for
        for (int y = 0; y < n; y++) solve(&v[size_t(y) * n], n, 1);
#pragma omp parallel for
        for (int x = 0; x < n; x++) solve(&v[x], n, n);
      }
      align(4096); r.at = at;
      for (int m = n; m >= 4 && r.levels < uint32_t(sheet::LEVELS); m /= 2) {
        r.start[r.levels++] = at - r.at; const double lo = r.type == sheet::U8 || r.type == sheet::U16 ? 0 : r.type == sheet::I8 ? -128 : -32768, hi = r.type == sheet::U8 ? 255 : r.type == sheet::I8 ? 127 : r.type == sheet::U16 ? 65535 : 32767;
        const auto whole = [&](float x) { return std::clamp(std::round((double(x) - r.offset) / r.scale), lo, hi); };
        if (r.type == sheet::F32) put(v.data(), v.size() * 4);
        else if (r.type <= sheet::I8) { std::vector<uint8_t> b(v.size()); for (size_t i = 0; i < v.size(); i++) b[i] = uint8_t(int(whole(v[i]))); put(b.data(), b.size()); }
        else { std::vector<uint16_t> b(v.size()); for (size_t i = 0; i < v.size(); i++) b[i] = uint16_t(int(whole(v[i]))); put(b.data(), b.size() * 2); }
        align(64); v = halved(v, m, how);
      }
      each[size_t(k)].push_back(r); printf("%s: %d x %d, %.4g to %.4g %s\n", name.c_str(), n, n, low, high, std::string(d.unit).c_str());
    }
  }
  std::vector<sheet::Row> rows;
  for (int k = 0; k < squares; k++) {
    const Square& s = list[size_t(k)]; std::vector<uint32_t> w(32); w[0] = uint32_t(s.n), w[1] = uint32_t(rows.size()), w[2] = uint32_t(each[size_t(k)].size()); rows.insert(rows.end(), each[size_t(k)].begin(), each[size_t(k)].end());
    const double g[10] = {s.cell, s.c[0], s.c[1], s.c[2], s.e[0], s.e[1], s.e[2], s.f[0], s.f[1], s.f[2]}; std::memcpy(&w[4], g, sizeof g); head.insert(head.end(), w.begin(), w.end());
  }
  align(4096); if (fclose(data)) throw std::runtime_error("cannot write"); head[3] = uint32_t(rows.size());
  const size_t front = head.size() * 4 + rows.size() * sizeof(sheet::Row), begin = (front + 4095) / 4096 * 4096; for (auto& r : rows) r.at += begin;
  std::vector<char> top(begin); std::memcpy(top.data(), head.data(), head.size() * 4), std::memcpy(top.data() + head.size() * 4, rows.data(), rows.size() * sizeof(sheet::Row));
  FILE *out = fopen(part.c_str(), "wb"), *in = fopen(body.c_str(), "rb"); if (!out || !in || fwrite(top.data(), 1, begin, out) != begin) throw std::runtime_error("cannot write");
  std::vector<char> block(1 << 24); for (size_t got; (got = fread(block.data(), 1, block.size(), in)) > 0;) if (fwrite(block.data(), 1, got, out) != got) throw std::runtime_error("cannot write");
  if (fclose(out) || fclose(in) || std::rename(part.c_str(), argv[1])) throw std::runtime_error("cannot write"); std::remove(body.c_str());
  return printf("%s: %d squares, %zu layers, %.0f MB\n", argv[1], squares, rows.size(), double(begin + at) / 1e6), 0;
} catch (const std::exception& e) { return fprintf(stderr, "%s\n", e.what()), 1; }
