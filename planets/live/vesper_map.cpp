// Fills the live game's map of Vesper (PERI_VESPER) from the simulated planet, so that its land, lava and colours follow from one history.
// vesper_map <data> <level> <old map> <places> <new map> <n>   n: cells across the map, 128 to 8192, a power of two
// places: lines of "x y z radius": a unit vector and metres. The old map stays there, cell for cell when n is that of the old map.
// The game draws: height = 7700 + map height + share * (17 bands of noise). The share is the one thing the map can turn down, and never below 0.185.
// So the wide bands, which the cells can hold, are taken off the map height: what is left of them is the simulated land. The fine bands stay as roughness.
#include "core.h"
#include "terrain.hpp"
#include <algorithm>
#include "vesper.hpp"
using namespace live;
namespace {
constexpr double STEP = 0.25, LEAST = 0.185, SPAN = 1.062;  // m; the least share of noise, and how much more of it the map can ask for
struct Cell { double height, share; double paint[8]; };  // paint, 0 to 1: thickness, broken banks, buried, recent | heat, vents, overflow, rubble

// The map is an octahedron folded open into a square. One more row of cells on each side repeats the cells across the fold.
struct Square {
  int n, wide; std::vector<uint32_t> words;
  explicit Square(int n) : n(n), wide(n + 2), words(size_t(32) + size_t(3) * wide * wide) {}
  size_t at(int i, int j) const { return 32 + size_t(j + 1) * wide + i + 1; }  // i, j from -1 to n
  static cw::V3 direction(double u, double v) {  // the game's y axis is the one through the middle of the square
    double y = 1 - std::abs(u) - std::abs(v), x = u, z = v; if (y < 0) x = std::copysign(1 - std::abs(v), u), z = std::copysign(1 - std::abs(u), v);
    double r = std::sqrt(x * x + y * y + z * z); return {x / r, y / r, z / r};
  }
  cw::V3 middle(int i, int j) const { return direction((2 * i + 1.0) / n - 1, (2 * j + 1.0) / n - 1); }
  void fold(int& i, int& j) const { if (i < 0 || i >= n) i = i < 0 ? -1 - i : 2 * n - 1 - i, j = n - 1 - j; if (j < 0 || j >= n) j = j < 0 ? -1 - j : 2 * n - 1 - j, i = n - 1 - i; }
  Cell read(int i, int j) const {
    fold(i, j); size_t k = at(i, j), all = size_t(wide) * wide; uint32_t w = words[k]; Cell c; c.height = (int(w & 65535) - 32768) * STEP;
    double r = LEAST + SPAN * (w >> 16 & 255) / 255; c.share = r + 0.467 * (w >> 24) / 255 * (1.148 - r); for (int b = 0; b < 8; b++) c.paint[b] = (words[k + all * (1 + b / 4)] >> 8 * (b % 4) & 255) / 255.0; return c;
  }
  Cell at(cw::V3 d) const {  // between the cells
    double s = std::abs(d.x) + std::abs(d.y) + std::abs(d.z), f = std::max(0.0, -d.y), u = (d.x + std::copysign(f, d.x)) / s, v = (d.z + std::copysign(f, d.z)) / s, x = (1 + u) * n / 2 - 0.5, y = (1 + v) * n / 2 - 0.5; int i = int(std::floor(x)), j = int(std::floor(y)); Cell c{};
    for (int k = 0; k < 4; k++) { double w = (k % 2 ? x - i : 1 - x + i) * (k / 2 ? y - j : 1 - y + j); Cell q = read(i + k % 2, j + k / 2); c.height += w * q.height; c.share += w * q.share; for (int b = 0; b < 8; b++) c.paint[b] += w * q.paint[b]; } return c;
  }
};

// The game's own noise at a place, m: its widest bands, added up, and each by itself.
double noise(cw::V3 d, int bands, double* each = nullptr) {
  using namespace peri; static thread_local auto f = std::make_unique<geo::Frame>(); double before = 0, sum = 0; Vec slope{};
  for (int k = 0; k < bands; k++) { auto& l = f->layers[k]; before = l.template setup<false>(BODY, k, d.x * RADIUS_M, d.y * RADIUS_M, d.z * RADIUS_M, before, slope, nullptr); double h = before * geo::amplitude(BODY, k); sum += h; if (each) each[k] = h; slope = {l.gradient.x / l.amp, l.gradient.y / l.amp, l.gradient.z / l.amp}; }
  return sum;
}
}  // namespace

int main(int argc, char** argv) {
  if (argc != 7) return fprintf(stderr, "usage: vesper_map <data> <level> <old map> <places> <new map> <n>\n"), 2;
  const int n = atoi(argv[6]); if (n < 128 || n > 8192 || n & (n - 1)) return fprintf(stderr, "n must be a power of two, 128 to 8192\n"), 2;
  Square old(128); { std::ifstream f(argv[3], std::ios::binary); uint32_t head[32]{}; f.read(reinterpret_cast<char*>(head), 128); if (!f || head[0] != 0x31414750 || head[3] != BODY || head[5] != head[4] + 2) return fprintf(stderr, "not a map of Vesper: %s\n", argv[3]), 1; old = Square(int(head[4])); f.seekg(0); if (!f.read(reinterpret_cast<char*>(old.words.data()), std::streamsize(old.words.size() * 4))) return fprintf(stderr, "short map\n"), 1; }
  const Places places(argv[4]); Land land(argv[1], atoi(argv[2])); const cw::Grid& g = land.g; auto& ground = land.ground;
  auto age = land.world.field("surface_age"), vent = land.world.field("vent"), east = land.world.field("lava_e"), north = land.world.field("lava_n"), rise = land.world.field("supply");
  const double now = *std::max_element(vent.begin(), vent.end());

  // How rough our land is between one cell and three, against the noise of the same width: that is the share of noise it gets.
  const double cell = RADIUS_M * std::sqrt(4 * 3.14159265) / n; int bands = 0;
  while (bands < 17 && peri::geo::wavelength[bands] * (peri::geo::wavelength[bands] < 0 ? -RADIUS_M : 1) > 1.2 * cell) bands++;
  const size_t all = size_t(n) * n; std::vector<float> height(all), share(all), wide(all); std::vector<std::array<float, 8>> paint(all);
  double fine = 0; { double each[17]; for (int k = 0; k < 20000; k++) { double u = 2 * std::fmod(0.7548776662 * k, 1) - 1, v = 2 * std::fmod(0.5698402910 * k, 1) - 1; noise(Square::direction(u, v), 17, each); double s = 0; for (int b = bands; b < 17; b++) s += each[b]; fine += s * s / 20000; } fine = std::sqrt(fine); }
  Square map(n);
#pragma omp parallel for schedule(dynamic, 16)
  for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
    double h = 0, h2 = 0, a = 0, v = 0, s = 0, r = 0; const int m = std::max(2, int(std::ceil(1.5 * cell / (g.radius * 1.5708 / g.n))));
    for (int k = 0; k < m * m; k++) { cw::V3 p = swapped(Square::direction(2 * (i + (k % m + 0.5) / m) / n - 1, 2 * (j + (k / m + 0.5) / m) / n - 1)); double q = land.at(p, [&](int64_t c) { return double(ground[c]); }); h += q; h2 += q * q;
      a += land.at(p, [&](int64_t c) { return double(age[c]); }); v += land.at(p, [&](int64_t c) { return vent[c] > 0 ? std::exp2(-(now - vent[c]) / 20e3) : 0.0; }); s += land.at(p, [&](int64_t c) { return std::hypot(double(east[c]), double(north[c])); }); r += land.at(p, [&](int64_t c) { return double(rise[c]); }); }
    const double q = 1.0 / (m * m); h *= q; a *= q; v *= q; s *= q; r *= q; const double rough = std::sqrt(std::max(0.0, h2 * q - h * h)); size_t k = size_t(j) * n + i;
    height[k] = float(h); share[k] = float(rough);
    const double recent = unit(1 - a / 17), steep = unit(s / 0.03), young = unit(1 - a / 8);  // log2 of years since the last flow; a slope of 3 in 100 is a steep flank at this size
    paint[k] = {float(unit(1.1 - 1.5 * steep) * (0.35 + 0.65 * unit(a / 14))), float(steep), float(unit(1 - 2 * steep) * unit(a / 16)), float(recent), float(unit((r - 0.3) / 0.8)), float(std::max(unit(3 * v), young)), float(recent * unit(0.4 + steep)), float(unit(0.2 + 0.8 * steep))};
  }
#pragma omp parallel for schedule(dynamic, 16)
  for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
    size_t k = size_t(j) * n + i; cw::V3 d = map.middle(i, j); wide[k] = float(noise(d, bands)); double b = std::clamp(std::round((share[k] / fine - LEAST) / SPAN * 255), 0.0, 255.0); const double keep = places.keeps(d); const Cell was = old.at(d);
    double r = LEAST + SPAN * b / 255, to = r + keep * (was.share - r); b = std::clamp(std::round((to - LEAST) / SPAN * 255), 0.0, 255.0); share[k] = float(LEAST + SPAN * b / 255);
    height[k] = float((1 - keep) * (height[k] + land.raise - peri::geo::planets[BODY][1]) + keep * (was.height + was.share * wide[k])); for (int c = 0; c < 8; c++) paint[k][c] += float(keep * (was.paint[c] - paint[k][c]));
  }
  // The game draws a smooth curve near the cells, not through them. Lift each cell by what the curve misses.
  std::vector<float> knot(all), next(all); for (size_t k = 0; k < all; k++) knot[k] = height[k] - share[k] * wide[k]; const std::vector<float> goal = knot;
  for (int pass = 0; pass < 4; pass++) {
#pragma omp parallel for
    for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) { double s = 0; for (int y = -1; y < 2; y++) for (int x = -1; x < 2; x++) { int a = i + x, b = j + y; map.fold(a, b); s += (x ? 0.125 : 0.75) * (y ? 0.125 : 0.75) * knot[size_t(b) * n + a]; } size_t k = size_t(j) * n + i; next[k] = float(knot[k] + goal[k] - s); }
    knot.swap(next);
  }
  const size_t part = size_t(map.wide) * map.wide; int64_t cut = 0, kept = 0;
#pragma omp parallel for reduction(+ : cut, kept)
  for (int j = -1; j <= n; j++) for (int i = -1; i <= n; i++) {
    int a = i, b = j; map.fold(a, b); size_t k = size_t(b) * n + a, to = map.at(i, j); double h = std::round(knot[k] / STEP); cut += std::abs(h) > 32767; h = std::clamp(h, -32768.0, 32767.0);
    uint32_t w[3] = {uint32_t(int(h) + 32768) | uint32_t(std::lround((share[k] - LEAST) / SPAN * 255)) << 16, 0, 0}; for (int c = 0; c < 8; c++) w[1 + c / 4] |= uint32_t(std::lround(unit(paint[k][c]) * 255)) << 8 * (c % 4);
    const bool same = n == old.n && places.within(map.middle(a, b), 3 * cell);
    kept += same; for (int c = 0; c < 3; c++) map.words[to + c * part] = same ? old.words[to + c * part] : w[c];
  }
  uint32_t sum = 0x811c9dc5; for (size_t k = 32; k < map.words.size(); k++) sum = (sum ^ map.words[k]) * 0x01000193;
  std::copy_n(old.words.begin(), 32, map.words.begin()); map.words[4] = uint32_t(n); map.words[5] = uint32_t(n + 2); map.words[9] = uint32_t(map.words.size()); map.words[10] = sum;
  std::ofstream f(argv[5], std::ios::binary); if (!f.write(reinterpret_cast<const char*>(map.words.data()), std::streamsize(map.words.size() * 4))) return perror(argv[5]), 1;
  std::vector<float> s(share); std::sort(s.begin(), s.end());
  printf("cells of %.1f km, %d bands of noise taken off, share of the others (%.0f m): middle %.3f, 1 in 100 above %.3f; %lld cells of %zu kept, %lld too high or low\n", cell / 1000, bands, fine, s[all / 2], s[all * 99 / 100], (long long)kept, all, (long long)cut);
}
