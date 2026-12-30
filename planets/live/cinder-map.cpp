// Packs the simulated moon into the file the live game reads for Cinder (planets/live/cinder.hpp).
// cinder-map <data> <level> <n> <file> [<lat> <lon> <km>] ...   n: cells on one side, a power of two; then up to five places that keep their old land
// The planet is an octahedron laid flat, y is north. One word for each cell: height, clock and nothing. Then two sheets with four colours each, whose cells are four times as wide.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>
#include "../refine/craters.hpp"
using namespace cw;
int main(int argc, char** argv) {
  if (argc < 5 || (argc - 5) % 3 || argc > 20) return fprintf(stderr, "usage: cinder-map <data> <level> <n> <file> [<lat> <lon> <km>] ...\n"), 2;
  World world(argv[1], CINDER, atoi(argv[2])); const Grid& g = world.grid; const int64_t n = atoi(argv[3]), side = n + 2;
  auto ground = world.field("ground"), since = world.field("impacts"), dust = world.field("dust_age"), rock = world.field("rock"), loose = world.field("loose");
  constexpr float LIFT = -700;  // brings the mean of the land to the datum. The game cuts all land below 100 m, 7,450 m under it
  constexpr int FINE = 4;      // points on a side of a cell
  constexpr float BASALT = 2;  // state/rocks.def
  // The game makes the craters of single impacts under 4 km itself, but not those of thrown rock, which lie in clusters round their parent.
  std::vector<float> land(size_t(g.cells)); const int small = int(std::floor(std::log2(g.radius * M_PI / 2 / double(g.n)))) - 1; const int64_t tiles = g.n / 256;
#pragma omp parallel for schedule(dynamic) collapse(3)
  for (int f = 0; f < 6; f++) for (int64_t ty = 0; ty < tiles; ty++) for (int64_t tx = 0; tx < tiles; tx++) {
    constexpr size_t N = 256 * 256; auto at = [&](int64_t y) { return size_t((f * g.n + ty * 256 + y) * g.n + tx * 256); };
    std::vector<float> all(N), thrown(N), born(N), age(N), blocks(N), solid(N); for (int y = 0; y < 256; y++) std::copy_n(&since[at(y)], 256, &born[size_t(y) * 256]);
    auto make = [&](std::vector<float>& h, int own) { std::fill(blocks.begin(), blocks.end(), 0.f); Ground w{f, g.n, tx * 256, ty * 256, 256, 256, h.data(), born.data(), age.data(), blocks.data(), solid.data()}; add_craters(w, small, STORED_CRATERS - 1, own); };
    make(all, small); make(thrown, STORED_CRATERS);
    for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) { const size_t i = at(y) + size_t(x), c = size_t(y) * 256 + size_t(x); land[i] = ground[i] - all[c] + thrown[c]; }
  }
  // Impacts throw rock both ways over the edge of a lava plain: its colour fades within some 4 km (Li and Mustard 2000).
  std::vector<float> dark(size_t(g.cells)), mixed(dark.size());
#pragma omp parallel for
  for (int64_t i = 0; i < g.cells; i++) dark[i] = rock[i] == BASALT;
  for (int step : {1, 2, 4, 6, 1, 2, 4, 6}) {
#pragma omp parallel for
    for (int64_t i = 0; i < g.cells; i++) {
      const int64_t f = i / (g.n * g.n), y = i / g.n % g.n, x = i % g.n; auto at = [&](int64_t a, int64_t b) { return dark[size_t(a >= 0 && b >= 0 && a < g.n && b < g.n ? (f * g.n + b) * g.n + a : g.index(wrap(g.n, {int(f), a, b})))]; };
      mixed[size_t(i)] = 0.2f * (dark[size_t(i)] + at(x - step, y) + at(x + step, y) + at(x, y - step) + at(x, y + step));
    }
    dark.swap(mixed);
  }
  struct Point { float height, clock, fresh, age, lava, soil; };
  auto look = [&](double u, double v, int64_t n) {  // the average over one cell of a sheet of n x n
    Point s{};
    for (int k = 0; k < FINE * FINE; k++) {
      double a = u + ((k % FINE + 0.5) / FINE - 0.5) * 2 / double(n), b = v + ((k / FINE + 0.5) / FINE - 0.5) * 2 / double(n);
      if (std::abs(a) > 1) a = std::copysign(2, a) - a, b = -b;  // over the edge the sheet goes on upside down
      if (std::abs(b) > 1) b = std::copysign(2, b) - b, a = -a;
      const double y = 1 - std::abs(a) - std::abs(b), fold = std::max(0.0, -y); a -= std::copysign(fold, a); b -= std::copysign(fold, b);
      const FacePoint f = locate(unit(V3{b, a, y})); const double x = (f.a + 1) / 2 * double(g.n) - 0.5, z = (f.b + 1) / 2 * double(g.n) - 0.5, x0 = std::floor(x), z0 = std::floor(z);
      for (int c = 0; c < 4; c++) {
        const int64_t i = g.index(wrap(g.n, {f.face, int64_t(x0) + (c & 1), int64_t(z0) + (c >> 1)})); const float w = float((c & 1 ? x - x0 : 1 - (x - x0)) * (c >> 1 ? z - z0 : 1 - (z - z0))) / (FINE * FINE);
        const float years = std::exp2(dust[i]) * 1e-9f, fresh = std::exp(-years / 0.5f);  // dust darkens by e in 500 million years
        s.height += w * land[size_t(i)]; s.clock += w * since[i]; s.fresh += w * fresh; s.age += w * std::min(1.f, years / 4.2f); s.lava += w * dark[size_t(i)]; s.soil += w * std::min(1.f, loose[i] / 8);
      }
    }
    return s;
  };
  const int64_t m = n / 4, across = m + 2;
  std::vector<float> want(size_t(side * side)), have; std::vector<uint32_t> words(size_t(32 + side * side + 2 * across * across)); uint32_t *shape = &words[32], *colour = shape + side * side, *state = colour + across * across;
  auto byte = [](float v) { return uint32_t(std::clamp(v, 0.f, 1.f) * 255 + 0.5f); };
#pragma omp parallel for schedule(dynamic, 8)
  for (int64_t j = 0; j < side; j++) for (int64_t i = 0; i < side; i++) {
    const Point p = look(double(2 * i - 1) / double(n) - 1, double(2 * j - 1) / double(n) - 1, n); const size_t k = size_t(j * side + i);
    want[k] = p.height + LIFT; shape[k] = byte((p.clock + 17) / 15) << 16;
  }
#pragma omp parallel for schedule(dynamic, 8)
  for (int64_t j = 0; j < across; j++) for (int64_t i = 0; i < across; i++) {
    const Point p = look(double(2 * i - 1) / double(m) - 1, double(2 * j - 1) / double(m) - 1, m); const size_t k = size_t(j * across + i);
    const float tone = 0.45f + 0.55f * std::clamp((0.92f - p.age) / 0.19f, 0.f, 1.f);  // older lava has taken up more pale dust from the land around it
    colour[k] = byte(p.lava * tone) | byte(p.fresh) << 8 | byte(0.1f + 0.5f * p.fresh) << 16 | byte(0.1f + 0.75f * p.lava * tone) << 24;
    state[k] = byte(0) | byte(p.lava * tone) << 8 | byte(p.age) << 16 | byte(p.soil * (1 - p.fresh)) << 24;
  }
  have = want;  // the game draws a quadratic spline through these numbers, which blurs them; so sharpen them until the spline passes through the land
  std::vector<float> next(have);
  for (int round = 0; round < 2; round++) {
#pragma omp parallel for
    for (int64_t j = 1; j < side - 1; j++) for (int64_t i = 1; i < side - 1; i++) {
      const float* h = &have[size_t(j * side + i)]; auto row = [&](int64_t d) { return (h[d - 1] + 6 * h[d] + h[d + 1]) / 8; };
      next[size_t(j * side + i)] = h[0] + want[size_t(j * side + i)] - (row(-side) + 6 * row(0) + row(side)) / 8;
    }
    std::swap(have, next);
  }
  float low = 1e9f, high = -1e9f; for (float h : have) low = std::min(low, h), high = std::max(high, h);
  if (low < -8192 || high > 8191) return fprintf(stderr, "land from %.0f to %.0f m does not fit\n", low, high), 1;
  for (size_t k = 0; k < have.size(); k++) shape[k] |= uint32_t(std::lround(have[k] * 4) + 32768);
  uint32_t sum = 0x811c9dc5u; for (size_t k = 32; k < words.size(); k++) sum = (sum ^ words[k]) * 0x01000193u;
  const uint32_t head[12] = {0x31414750u, 1, 8702, 2, uint32_t(n), uint32_t(side), 1420000, 3, 1, uint32_t(words.size()), sum, uint32_t(m)}; std::copy(head, head + 12, words.begin());
  for (int k = 5, w = 12; k < argc; k += 3, w += 4) {
    const double a = atof(argv[k]) * M_PI / 180, o = atof(argv[k + 1]) * M_PI / 180; const float place[4] = {float(std::cos(a) * std::sin(o)), float(std::sin(a)), float(std::cos(a) * std::cos(o)), float(atof(argv[k + 2]) * 1000)};
    memcpy(&words[size_t(w)], place, 16);
  }
  FILE* f = fopen(argv[4], "wb"); if (!f || fwrite(words.data(), 4, words.size(), f) != words.size() || fclose(f)) return fprintf(stderr, "cannot write %s\n", argv[4]), 1;
  printf("%lld x %lld, land from %.0f to %.0f m\n", (long long)n, (long long)n, low + 7550, high + 7550);
}
