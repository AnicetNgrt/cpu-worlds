// The ground of Glacia for the live game (PERI_GLACIA_LAND, read by game/scene/render/glacia.hpp): how high the simulated shell stands, which way its ridges run, where its plates press it together, where hot water broke it, and what lies on it.
// glacia_map <data> <level> <new file>
// The planet is an octahedron folded open into n x n cells of some 8 km, as in game/scene/render/paleo-store.hpp. Heights count from their own mean, so the new ground has the mean height of the older one.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <vector>
#include "../state/world.hpp"
using namespace cw;
namespace {
constexpr int N = 2048, WIDE = N + 2, M = 4, FAR = 15;  // FAR: cells to each side over which snow and scour are a mean
constexpr size_t PART = size_t(WIDE) * WIDE;
double unit(double x) { return std::clamp(x, 0.0, 1.0); }
double smooth(double x) { x = unit(x); return x * x * (3 - 2 * x); }
V3 direction(double u, double v) {  // the game turns around y, the simulation around z
  double y = 1 - std::abs(u) - std::abs(v), x = u, z = v;
  if (y < 0) x = std::copysign(1 - std::abs(v), u), z = std::copysign(1 - std::abs(u), v);
  return cw::unit(V3{x, z, y});
}
}  // namespace
int main(int argc, char** argv) {
  if (argc != 4) return fprintf(stderr, "usage: glacia_map <data> <level> <new file>\n"), 2;
  World world(argv[1], GLACIA, atoi(argv[2])); const Grid& g = world.grid;
  auto ground = world.field("ground"), ice = world.field("ice"), snow = world.field("snow"), salt = world.field("sulphur"), high = world.field("line_height"), broad = world.field("line_width"), gain = world.field("gain"), chaos = world.field("chaos"), belt = world.field("belt"), band = world.field("band"), lee = world.field("lee"), strike = world.field("strike"), crevasse = world.field("crevasse");
  std::vector<uint32_t> map(32 + 3 * PART); std::vector<double> top(PART); double level = 0, mean[8] = {}, area = 0, broke = 0, folded = 0;
#pragma omp parallel for schedule(dynamic, 16) reduction(+ : mean, level, area, broke, folded)
  for (int j = 0; j < WIDE; j++) for (int i = 0; i < WIDE; i++) {
    int a = i - 1, b = j - 1;  // the outer rows repeat the cells across the fold
    if (a < 0 || a >= N) a = a < 0 ? -1 - a : 2 * N - 1 - a, b = N - 1 - b;
    if (b < 0 || b >= N) b = b < 0 ? -1 - b : 2 * N - 1 - b, a = N - 1 - a;
    double tall = 0, torn = 0, lies = 0, salts = 0, ridge = 0, press = 0, thin = 0, young = 0, blue = 0, split = 0, turn_a = 0, turn_b = 0;
    for (int k = 0; k < M * M; k++) {
      const FacePoint p = locate(direction(2 * (a + (k % M + 0.5) / M) / N - 1, 2 * (b + (k / M + 0.5) / M) / N - 1));
      const double x = (p.a + 1) / 2 * double(g.n) - 0.5, y = (p.b + 1) / 2 * double(g.n) - 0.5; const double fx = std::floor(x), fy = std::floor(y);
      auto cell = [&](double q) { return std::clamp(int64_t(q), int64_t(0), g.n - 1); }; const int64_t c = g.index({p.face, cell(std::round(x)), cell(std::round(y))});
      for (int s = 0; s < 4; s++) {  // between the four nearest cells, so no step of the simulation's grid shows
        const int64_t q = g.index({p.face, cell(fx + (s & 1)), cell(fy + (s >> 1))}); const double w = (s & 1 ? x - fx : 1 - x + fx) * (s >> 1 ? y - fy : 1 - y + fy);
        tall += w * std::max(0., double(ground[q]) + ice[q]); torn += w * chaos[q]; press += w * belt[q]; young += w * band[q];
      }
      salts += salt[c]; ridge += smooth(high[c] / 110) * unit(0.3 + broad[c] / 6000); thin += unit((5400 - ice[c]) / 2400); split += unit(crevasse[c] / 60); turn_a += std::cos(strike[c] * M_PI / 90); turn_b += std::sin(strike[c] * M_PI / 90);
    }
    // Snow behind a ridge lies some hundred metres wide, and the game lays it there itself. Here stands how much falls round about, so no ridge draws a white track as wide as a cell.
    double all = 0;
    for (int k = 0; k < (2 * FAR + 1) * (2 * FAR + 1); k++) {
      const int e = k % (2 * FAR + 1) - FAR, f = k / (2 * FAR + 1) - FAR; const double w = std::max(0.0, 1 - std::hypot(e, f) / (FAR + 0.5)); if (w == 0) continue;
      const FacePoint p = locate(direction(2 * (a + e + 0.5) / N - 1, 2 * (b + f + 0.5) / N - 1)); auto cell = [&](double q) { return std::clamp(int64_t((q + 1) / 2 * double(g.n)), int64_t(0), g.n - 1); };
      const int64_t c = g.index({p.face, cell(p.a), cell(p.b)}); lies += w * unit(snow[c] / 24); blue += w * unit(-gain[c] / 0.005); all += w;
    }
    lies /= all; blue /= all;
    const double q = 1.0 / (M * M), fold = smooth(press * q), look[8] = {salts * q, 1.5 * ridge * q, young * q, lies, 0.15 + 0.75 * thin * q, young * q, blue, 0.18 * split * q + 0.4 * ridge * q};  // salt, ridge, trough, snow | heat, activity, scour, strain
    const double u = 2 * (a + .5) / N - 1, v = 2 * (b + .5) / N - 1; double y = 1 - std::abs(u) - std::abs(v), x = u, z = v; if (y < 0) x = 1 - std::abs(v), z = 1 - std::abs(u);
    const bool inside = i > 0 && j > 0 && i <= N && j <= N; const double w = inside ? std::pow(x * x + y * y + z * z, -1.5) : 0;  // the cell's share of the planet
    const size_t to = size_t(j) * WIDE + i; top[to] = tall * q; level += w * top[to]; area += w; broke += w * torn * q; folded += w * fold;
    uint32_t t[2] = {}; for (int k = 0; k < 8; k++) t[k / 4] |= uint32_t(std::lround(255 * unit(look[k]))) << 8 * (k % 4), mean[k] += w * unit(look[k]);
    map[32 + to] = uint32_t(std::lround(255 * (torn > 0 ? .5 + .5 * unit(torn * q) : .4 * fold))) << 16 | uint32_t(std::lround(7.5 + 7 * turn_a * q)) << 24 | uint32_t(std::lround(7.5 + 7 * turn_b * q)) << 28; map[32 + to + PART] = t[0]; map[32 + to + 2 * PART] = t[1];
  }
  level /= area; double low = 1e9, most = -1e9;
  for (size_t k = 0; k < PART; k++) { const double h = top[k] - level; low = std::min(low, h); most = std::max(most, h); map[32 + k] |= uint32_t(std::clamp(std::lround(h * 4), -32768l, 32767l) + 32768); }
  uint32_t sum = 0x811c9dc5; for (size_t k = 32; k < map.size(); k++) sum = (sum ^ map[k]) * 0x01000193;
  const uint32_t head[] = {0x31414750, 1, 8502, 4, N, WIDE, 11000000, 3, 1, uint32_t(map.size()), sum}; std::copy(std::begin(head), std::end(head), map.begin());
  std::ofstream out(argv[3], std::ios::binary); if (!out.write(reinterpret_cast<const char*>(map.data()), std::streamsize(map.size() * 4))) return perror(argv[3]), 1;
  printf("mean height over the water %.0f m, from %.0f to %.0f round it; broken %.2f%%, pressed %.1f%%; mean salt %.2f ridge %.2f trough %.2f snow %.2f heat %.2f activity %.2f scour %.2f strain %.2f\n", level, low, most, 100 * broke / area, 100 * folded / area,
         mean[0] / area, mean[1] / area, mean[2] / area, mean[3] / area, mean[4] / area, mean[5] / area, mean[6] / area, mean[7] / area);
}
