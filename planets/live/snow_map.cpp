// The snow of Pelagos for the live game (PERI_SNOW, read by game/scene/render/snow.hpp), from the months of simulate/snow_year.
// snow_map <months> <ground.f32> <level> <month> <pelagos.rain> <new file>      months: bytes [12][share of the land that is white, water in the snow][cells]; month: 0 to 12, where two months are blended by their nearness
// One number a cell: how many degrees the land there, brought down to the height of the sea, is colder than what just keeps snow. The game adds what each spot's own height, slope and sun do.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <vector>
#include "frame.hpp"
using namespace cw;
namespace {
constexpr int N = 2560, WIDE = N + 2;      // an octahedron folded flat, one cell more all round, as in yearly-rain.hpp
constexpr double LAPSE = 0.00553;          // degrees a metre, as in snow-map.hpp
constexpr double SWING = 15, COLDEST = 1;  // degrees between the yearly mean and the coldest month at the pole; the north's coldest month
constexpr double EDGE = 1.2, MELTS = 75, MOST = 12;  // degrees for a factor e in white against bare; mm of snow that one degree more would melt by now; degrees
template <class T> std::vector<T> read(const char* path, size_t count) {
  std::vector<T> v(count); std::ifstream in(path, std::ios::binary); if (!in.read(reinterpret_cast<char*>(v.data()), std::streamsize(count * sizeof(T)))) perror(path), exit(1); return v;
}
V3 middle(int x, int y) {  // of a cell, in the game's axes
  double u = (x - 0.5) / (N / 2.) - 1, v = (y - 0.5) / (N / 2.) - 1;
  auto fold = [](double& a, double& b) { if (std::fabs(a) > 1) { a = (a > 0 ? 2 : -2) - a; b = -b; } }; fold(u, v); fold(v, u);
  double up = 1 - std::fabs(u) - std::fabs(v), a = u, c = v; if (up < 0) a = (1 - std::fabs(v)) * (u < 0 ? -1 : 1), c = (1 - std::fabs(u)) * (v < 0 ? -1 : 1);
  return unit(V3{a, up, c});
}
}  // namespace
int main(int argc, char** argv) {
  if (argc != 7) return fprintf(stderr, "usage: snow_map <months> <ground.f32> <level> <month> <pelagos.rain> <new file>\n"), 2;
  const int64_t n = int64_t(256) << atoi(argv[3]); const size_t cells = size_t(6 * n * n); const double when = atof(argv[4]) + 11.5; const int first = int(when) % 12, next = (first + 1) % 12; const double t = when - std::floor(when);
  const auto months = read<uint8_t>(argv[1], 24 * cells); const auto ground = read<float>(argv[2], cells);
  const auto rain = read<uint32_t>(argv[5], 32 + 3 * size_t(WIDE) * WIDE); const double season = SWING * std::cos(2 * M_PI * (atof(argv[4]) - 0.5 - COLDEST) / 12);
  auto air = [&](V3 d) {  // degrees C at the height of the sea in this month; d: our axes
    const V3 g = live::to_game(d); const double r = std::fabs(g.x) + std::fabs(g.y) + std::fabs(g.z), f = std::max(0., -g.y);
    const int x = std::clamp(int((1 + (g.x + (g.x < 0 ? -f : f)) / r) * (N / 2) + 1), 1, N), y = std::clamp(int((1 + (g.z + (g.z < 0 ? -f : f)) / r) * (N / 2) + 1), 1, N);
    return 0.5 * (rain[32 + size_t(WIDE) * WIDE + size_t(y) * WIDE + size_t(x)] & 255) - 64 - season * d.z;
  };
  auto at = [&](Cell c) { c = wrap(n, c); return size_t((c.face * n + c.y) * n + c.x); };
  std::vector<float> cold(cells), known(cells), more(cells), sure(cells); double white = 0, land = 0;
#pragma omp parallel for reduction(+ : white, land)
  for (size_t c = 0; c < cells; c++) {
    if (ground[c] <= 0) continue;
    auto two = [&](int layer) { return (1 - t) * months[(size_t(first) * 2 + size_t(layer)) * cells + c] + t * months[(size_t(next) * 2 + size_t(layer)) * cells + c]; };
    const double share = two(0) / 255, part = 0.002 + 0.996 * share, water = 4 * (std::exp2(two(1) / 32) - 1);
    cold[c] = float(std::min(MOST, EDGE * std::log(part / (1 - part)) + water / MELTS) - LAPSE * ground[c]);
    // Where the climate has next to no snow only height can bring it: up to where the month's air is near freezing.
    const V3 d = cell_direction(n, {int(c / size_t(n * n)), int64_t(c) % n, int64_t(c) / n % n}); const double some = std::clamp((share - 0.002) / 0.03, 0., 1.); cold[c] = float(some * cold[c] + (1 - some) * std::min(double(cold[c]), 1 - air(d))); known[c] = 1; white += share; land++;
  }
  // The sea takes the numbers of the nearest coasts, so that every island and spit has some.
  for (int pass = 0; pass < 400; pass++) {
#pragma omp parallel for
    for (int64_t i = 0; i < int64_t(cells); i++) {
      more[size_t(i)] = cold[size_t(i)]; sure[size_t(i)] = known[size_t(i)]; if (known[size_t(i)] > 0) continue;
      const Cell c{int(i / n / n), i % n, i / n % n}; double sum = 0, all = 0; for (int k = 0; k < 9; k++) { const size_t o = at({c.face, c.x + k % 3 - 1, c.y + k / 3 - 1}); sum += known[o] * cold[o]; all += known[o]; }
      if (all > 0) more[size_t(i)] = float(sum / all), sure[size_t(i)] = 1;
    }
    cold.swap(more); known.swap(sure);
  }
  std::vector<uint16_t> map(64 + size_t(WIDE) * WIDE); const uint32_t head[] = {0x574f4e53, 1, N}; std::copy_n(reinterpret_cast<const uint16_t*>(head), 6, map.begin());
#pragma omp parallel for
  for (int y = 0; y < WIDE; y++) for (int x = 0; x < WIDE; x++) {
    const V3 d = live::from_game(middle(x, y)); const FacePoint p = locate(d); const double a = (p.a + 1) / 2 * double(n) - 0.5, b = (p.b + 1) / 2 * double(n) - 0.5; const int64_t i = int64_t(std::floor(a)), j = int64_t(std::floor(b)); double sum = 0, all = 0;
    for (int k = 0; k < 4; k++) { const size_t o = at({p.face, i + (k & 1), j + (k >> 1)}); const double w = (k & 1 ? a - double(i) : 1 - a + double(i)) * (k >> 1 ? b - double(j) : 1 - b + double(j)) * known[o]; sum += w * cold[o]; all += w; }
    map[64 + size_t(y) * WIDE + size_t(x)] = uint16_t(std::clamp(std::lround(512 * ((all > 0 ? sum / all : -40) + 64)), 0l, 65535l));
  }
  std::ofstream out(argv[6], std::ios::binary); if (!out.write(reinterpret_cast<const char*>(map.data()), std::streamsize(map.size() * 2))) return perror(argv[6]), 1;
  printf("%.1f%% of the land is white\n", 100 * white / land);
}
