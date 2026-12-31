// Layers of land in squares (squares.hpp): reading them, lakes, the share `known`, the soft edge of a finer square in a wider one, and values between cells.
// A folder holds <layer>.f32 (values in the unit of planets/state/layers.def) or <layer>.u8 (numbers as stored there), row by row.
#pragma once
#include <algorithm>
#include <array>
#include <filesystem>
#include <string_view>
#include "squares.hpp"
namespace cw::live {
inline constexpr float CORE = .66f;  // `known` is 1 up to here, in parts of the way from the middle of a square to its edge
struct Def { int number; std::string_view name, type; double scale, offset; std::string_view unit; };
inline constexpr Def DEFS[] = {
#define LAYER(number, name, type, scale, offset, unit, ...) {number, #name, #type, scale, offset, #unit},
#include "../state/layers.def"
#undef LAYER
};
constexpr int number(std::string_view name) { for (const Def& d : DEFS) if (d.name == name) return d.number; return -1; }
// bed_start (8) is left out until its walls are judged: without it rock-walls.hpp draws none on this map. To work on them, put it back.
inline constexpr int CARRIED[] = {1, 3, 4, 5, 6, 10, 11, 12, 13, 14, 15, 16, 17, 20, 21, 22, 23, 24, 25, 32, 33, 36, 40, 41, 42, 50, 51, 52, 53, 54, 58, 60, 61, 63, 65, 66, 67, 68, 69, 91, 93, 94, 95, 96, 97, 98};  // a layer comes in with the first line of the game that reads it
inline const Def& def(int number) { return *std::find_if(std::begin(DEFS), std::end(DEFS), [&](const Def& d) { return d.number == number; }); }
template <class T> std::vector<T> load(const std::string& path) {
  FILE* f = fopen(path.c_str(), "rb"); if (!f) throw std::runtime_error("cannot read " + path);
  fseek(f, 0, SEEK_END); std::vector<T> v(size_t(ftell(f)) / sizeof(T)); rewind(f); const bool ok = fread(v.data(), sizeof(T), v.size(), f) == v.size(); fclose(f); if (!ok) throw std::runtime_error("cannot read " + path); return v;
}
// The sea runs in wherever the bed lies below it and nothing stands between. A river's water there falls to the level of the sea, unless it still stands higher than tide and waves reach.
inline void sea(const std::vector<float>& ground, std::vector<float>& water, int n) {
  std::vector<size_t> open; const auto take = [&](size_t i) { water[i] = 0; open.push_back(i); };
  for (size_t i = 0; i < water.size(); i++) if (ground[i] + water[i] < 0.01f) { water[i] = 0; if (ground[i] < 0) open.push_back(i); }
  while (!open.empty()) {
    const size_t i = open.back(), x = i % n, y = i / n; open.pop_back();
    for (const size_t j : {x > 0 ? i - 1 : i, x + 1 < size_t(n) ? i + 1 : i, y > 0 ? i - n : i, y + 1 < size_t(n) ? i + n : i}) if (water[j] > 0 && ground[j] < 0 && ground[j] + water[j] < 1.5f) take(j);
  }
}
// Lakes: which cells lie under still water, and how high it stands. Still: a cell in a block of 2 x 2 that is all water of one level. A chain of single cells is a river, whose water falls.
// A cell next to a lake knows the level too, so the ground between the two draws the shore.
inline void lakes(const std::vector<float>& ground, const std::vector<float>& water, int n, std::vector<float>& share, std::vector<float>& level) {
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
inline double wave(double x, double y, int salt) {  // smooth, -1 to 1, one swing over two cells or so
  const double i = std::floor(x), j = std::floor(y), t = x - i, v = y - j, a = t * t * t * (t * (6 * t - 15) + 10), b = v * v * v * (v * (6 * v - 15) + 10); double sum = 0;
  for (int k = 0; k < 4; k++) { uint32_t h = uint32_t(int(i) + (k & 1)) * 0x1f123bb5u + uint32_t(int(j) + (k >> 1)) * 0x5a3b9c71u + uint32_t(salt) * 0x3d4d51cbu; h = (h ^ h >> 15) * 0x5bd1e995u, h = (h ^ h >> 13) * 0x2545f491u, h ^= h >> 16; sum += (k & 1 ? a : 1 - a) * (k >> 1 ? b : 1 - b) * (h * 2. / 4294967295. - 1); }
  return sum;
}
// How far this land counts against the older land round it: 1 in the middle, 0 at the edge, over some 50 km of uneven width. High ground reaches further out than the valleys between.
inline std::vector<float> known(const std::vector<float>& ground, int n, double cell, int m) {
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
    out[size_t(y) * m + x] = float(std::max(ease(way / 50e3) * ease(in / 14e3), ease((in - half * (1 - CORE) + 26e3) / 24e3)));
  }
  return out;
}
enum Mean { MEAN, KIND, LEVEL };  // of a number, of a kind (the most common one), of the level of a lake (0: no lake)
inline int side(const std::vector<float>& v) { return int(std::lround(std::sqrt(double(v.size())))); }
inline std::vector<float> halved(const std::vector<float>& v, int m, Mean how) {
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
inline int around(const std::vector<Square>& list, const std::vector<std::vector<float>>& all, int k) {  // the next wider square that holds square k and has this layer, -1: none
  for (int j = k - 1; j >= 0; j--) { const Square &s = list[size_t(j)], &q = list[size_t(k)]; double d[3] = {}; for (int i = 0; i < 3; i++) d[0] += q.c[i] * s.c[i], d[1] += q.c[i] * s.e[i], d[2] += q.c[i] * s.f[i];
    if (!all[size_t(j)].empty() && s.cell > q.cell && d[0] > 0 && std::max(std::fabs(d[1]), std::fabs(d[2])) * RADIUS + q.n * q.cell / 2 <= s.n * s.cell / 2 + s.cell) return j; }
  return -1;
}
inline void place(const Square& from, double cell, int n, int x, int y, const Square& to, double* at) {  // the middle of cell x, y (n along a side, this wide) in metres from the middle of the square `to`
  const double u = (x + .5 - .5 * n) * cell, v = (y + .5 - .5 * n) * cell, up = std::sqrt(RADIUS * RADIUS - u * u - v * v); at[0] = at[1] = 0;
  for (int i = 0; i < 3; i++) { const double p = from.c[i] * up + from.e[i] * u + from.f[i] * v; at[0] += p * to.e[i], at[1] += p * to.f[i]; }
}
// The value of a layer between its cells: cubic through 4 x 4 of them, never outside their range. a, b: in cells, 0 is the middle of the first one.
inline double between(const std::vector<float>& v, int m, double a, double b) {
  const double i = std::floor(a), l = std::floor(b); const auto weights = [](double f, double* c) { c[0] = f * (f * (2 - f) - 1) / 2, c[1] = (f * f * (3 * f - 5) + 2) / 2, c[2] = f * (f * (4 - 3 * f) + 1) / 2, c[3] = f * f * (f - 1) / 2; };
  double cx[4], cy[4], sum = 0, least = 1e30, most = -1e30; weights(a - i, cx), weights(b - l, cy);
  for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) { const double z = v[size_t(std::clamp(int(l) + r - 1, 0, m - 1)) * m + std::clamp(int(i) + c - 1, 0, m - 1)]; sum += cx[c] * cy[r] * z, least = std::min(least, z), most = std::max(most, z); }
  return std::clamp(sum, least, most);
}
// The land of a finer square comes from its own run and need not fit the wider one round it: over the outer tenth of its width it turns into it, metre by metre.
inline void rim(const std::vector<Square>& list, std::vector<std::vector<float>>& all, int k, bool kind) {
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
using Layers = std::vector<std::vector<float>>;  // one layer of every square; empty: the square does not have it
inline Layers read_layer(const std::vector<Square>& list, const std::vector<std::string>& folders, int number) {
  const Def& d = def(number); Layers all(list.size());
  for (size_t k = 0; k < list.size(); k++) { const std::string name = folders[k] + "/" + std::string(d.name); auto& v = all[k];
    if (std::filesystem::exists(name + ".f32")) v = load<float>(name + ".f32");
    else if (std::filesystem::exists(name + ".u8")) { const auto b = load<uint8_t>(name + ".u8"); v.resize(b.size()); for (size_t i = 0; i < b.size(); i++) v[i] = d.unit == "id" ? b[i] : float(d.scale * (d.type == "i8" ? int8_t(b[i]) : b[i]) + d.offset); }
    if (v.empty()) continue;
    const int n = side(v); if (size_t(n) * n != v.size() || n < 4 || n > list[k].n || list[k].n % n || (n & (n - 1))) throw std::runtime_error(name + ": not a square of cells that fits " + std::to_string(list[k].n));
    const auto bad = std::count_if(v.begin(), v.end(), [](float x) { return !std::isfinite(x); }); if (bad) throw std::runtime_error(name + ": " + std::to_string(bad) + " cells are not numbers");
    rim(list, all, int(k), d.unit == "id"); }
  return all;
}
}  // namespace cw::live
