// Writes the sheet that tells the game what a land is (PERI_LAND, format: game/scene/render/land-sheet.hpp) from the plain layers of a region.
// sheet <out> <latitude> <longitude> <cells across> <cell in m> <folder> [the same five for a finer square inside, ...]
// A folder holds <layer>.f32 (values in the unit of planets/state/layers.def) or <layer>.u8 (numbers as stored there), row by row, as in squares.hpp.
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
SAME(ground) SAME(water) SAME(ice) SAME(lake) SAME(lake_level) SAME(known) SAME(rock) SAME(hardness) SAME(bed_e) SAME(bed_n) SAME(bed_thickness) SAME(bed_height) SAME(crack_direction) SAME(crack_spacing) SAME(surface_age) SAME(loose) SAME(grain) SAME(sorting) SAME(roundness) SAME(soil) SAME(dust)
SAME(flow_e) SAME(flow_n) SAME(catchment) SAME(wetness) SAME(wave_height) SAME(tide) SAME(snow) SAME(snow_density) SAME(snow_age) SAME(snow_drift) SAME(ice_flow_e) SAME(ice_flow_n) SAME(crevasse) SAME(crevasse_direction) SAME(warmth) SAME(warmth_swing) SAME(rain) SAME(wind_e) SAME(wind_n) SAME(wind_turn) SAME(sunlight)
SAME(plant) SAME(cover) SAME(plant_height) SAME(plant_health) SAME(lichen) SAME(tree_cover) SAME(needle_share) SAME(shrub_share) SAME(sand) SAME(shore) SAME(wash) SAME(beach) SAME(cliff) SAME(red) SAME(green) SAME(blue)
constexpr int CARRIED[] = {1, 2, 3, 4, 5, 6, 10, 11, 12, 13, 14, 15, 16, 17, 19, 20, 21, 22, 23, 24, 25, 30, 31, 32, 33, 34, 36, 40, 41, 42, 43, 44, 46, 47, 48, 50, 51, 52, 53, 54, 55, 56, 60, 61, 62, 63, 65, 66, 67, 68, 69, 91, 93, 94, 95, 96, 97, 98};

template <class T> std::vector<T> load(const std::string& path) {
  FILE* f = fopen(path.c_str(), "rb"); if (!f) throw std::runtime_error("cannot read " + path);
  fseek(f, 0, SEEK_END); std::vector<T> v(size_t(ftell(f)) / sizeof(T)); rewind(f); const bool ok = fread(v.data(), sizeof(T), v.size(), f) == v.size(); fclose(f); if (!ok) throw std::runtime_error("cannot read " + path); return v;
}
// Lakes: which cells lie under still water, and how high it stands. A cell next to a lake knows the level too, so the ground between the two draws the shore.
void lakes(const std::vector<float>& ground, const std::vector<float>& water, int n, std::vector<float>& share, std::vector<float>& level) {
  share.assign(ground.size(), 0), level.assign(ground.size(), 0);
  const auto wet = [&](size_t i) { return water[i] > 0.2f && ground[i] + water[i] > 0.5f; };
#pragma omp parallel for
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    const size_t i = size_t(y) * n + x; if (wet(i)) { share[i] = 1, level[i] = ground[i] + water[i]; continue; }
    for (int b = std::max(0, y - 1); b <= std::min(n - 1, y + 1); b++) for (int a = std::max(0, x - 1); a <= std::min(n - 1, x + 1); a++) { const size_t j = size_t(b) * n + a; if (wet(j)) level[i] = std::max(level[i], ground[j] + water[j]); }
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
// The land of a finer square comes from its own run and need not fit the wider one round it: over the outer tenth of its width it turns into it, metre by metre.
void rim(const std::vector<Square>& list, std::vector<std::vector<float>>& all, int k, bool kind) {
  const int j = around(list, all, k); if (j < 0) return;
  const Square &q = list[size_t(k)], &s = list[size_t(j)]; auto& v = all[size_t(k)]; const auto& wide = all[size_t(j)]; const int n = side(v), m = side(wide); const double cell = q.cell * q.n / n, big = s.cell * s.n / m;
#pragma omp parallel for schedule(dynamic, 16)
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    const double in = (std::min({x, y, n - 1 - x, n - 1 - y}) + .5) / n; if (in >= .1) continue;
    const double t = std::clamp((in - 1 / 32.) / (.1 - 1 / 32.), 0., 1.), w = t * t * t * (t * (6 * t - 15) + 10); float& o = v[size_t(y) * n + x]; double at[2]; place(q, cell, n, x, y, s, at);
    const double a = at[0] / big + .5 * m - .5, b = at[1] / big + .5 * m - .5, i = std::floor(a), l = std::floor(b);
    const auto cellOf = [&](int c, int r) { return double(wide[size_t(std::clamp(int(l) + r, 0, m - 1)) * m + std::clamp(int(i) + c, 0, m - 1)]); };
    if (kind) { if (w < .5) o = float(cellOf(a - i > .5, b - l > .5)); continue; }
    const auto weights = [](double f, double* c) { c[0] = f * (f * (2 - f) - 1) / 2, c[1] = (f * f * (3 * f - 5) + 2) / 2, c[2] = f * (f * (4 - 3 * f) + 1) / 2, c[3] = f * f * (f - 1) / 2; };
    double cx[4], cy[4], sum = 0, least = 1e30, most = -1e30; weights(a - i, cx), weights(b - l, cy); for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) { const double z = cellOf(c - 1, r - 1); sum += cx[c] * cy[r] * z, least = std::min(least, z), most = std::max(most, z); }
    o = float(o * w + std::clamp(sum, least, most) * (1 - w));
  }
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
  const std::vector<float> widest = ground[0];
  for (const int number : CARRIED) {
    const Def& d = def(number); const bool kind = d.unit == "id"; const Mean how = kind ? KIND : number == sheet::lake_level ? LEVEL : MEAN; Layers all;
    if (number == sheet::ground) all.swap(ground); else if (number == sheet::water) all.swap(water); else if (number == sheet::lake) all.swap(share); else if (number == sheet::lake_level) all.swap(level);
    else if (number == sheet::known) { all.resize(list.size()); if (!widest.empty()) all[0] = known(widest, list[0].n, list[0].cell, std::min(list[0].n, 256)); }
    else all = read(number);
    for (int k = 0; k < squares; k++) {
      std::vector<float>& v = all[size_t(k)]; if (v.empty()) continue;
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
