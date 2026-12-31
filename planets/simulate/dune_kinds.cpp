// The kinds of dunes: square beds of sand grown by the winds of a year on a hard floor, for every kind of wind and every amount of sand.
// Little sand gives single crescents, more joins them to ridges across the wind; two winds draw long ridges between them, many winds build stars.
// Much sand begins on wide cells, where only giant dunes can grow, and goes on on finer ones: there small dunes grow on the giants.
// dune_kinds <out folder> [wind amount]   writes <wind><amount>.f32, m of sand, SIDE x SIDE cells of CELL m, joined at the edges, and kinds.txt: CELL, and for each wind the way of its sand over a year, degrees from the rows.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include "../refine/sand.hpp"
#include "../state/sphere.hpp"
using namespace cw;
namespace {
constexpr int SIDE = 1024, WINDS = 4, AMOUNTS = 4; constexpr double CELL = 6;
constexpr double AMOUNT[AMOUNTS] = {0.6, 2.5, 9, 30};  // m, if it lay flat
const std::vector<Wind> YEAR[WINDS] = {
  {{0, 14, 1.8, 24}, {17, 6, 1.6, 20}},  // one wind
  {{52, 9, 1.7, 26}, {-44, 7, 1.6, 26}, {4, 4, 1.8, 30}},  // two that meet at a right angle or less
  {{68, 10, 1.7, 24}, {-64, 8, 1.7, 24}, {-10, 3, 1.8, 30}},  // two that meet at a wide angle
  {{0, 8, 1.7, 20}, {118, 6, 1.7, 20}, {-123, 6, 1.6, 20}, {180, 2, 1.6, 20}}};  // from all sides
constexpr double OFF[WINDS] = {27, 31, 24, 38};  // degrees that the year of each is turned from the rows of cells, which would draw straight lines
// Every cell gives `share` of its sand to each neighbour in its row, then in its column, `times` over
void smooth(std::vector<float>& z, int n, float share = 0.25f, int times = 3) {
  std::vector<float> t(z.size());
  for (int pass = 0; pass < 2 * times; pass++, z.swap(t))
#pragma omp parallel for
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
      const auto at = [&](int d) { return pass & 1 ? z[size_t((y + d) & (n - 1)) * n + x] : z[size_t(y) * n + ((x + d) & (n - 1))]; };
      t[size_t(y) * n + x] = share * (at(-1) + at(1)) + (1 - 2 * share) * at(0);
    }
}
// Sand slides from cell to cell, so a crest that runs aslant to the rows ends as a chain of beads. Here each cell takes the mean of the sand along its crest or
// foot, four cells each way, and nothing from across: the line gets straight and its edge stays as sharp as it was. Where no line runs, nothing changes.
void along(std::vector<float>& z, int n) {
  const auto cell = [n](int x, int y) { return size_t(y & (n - 1)) * n + (x & (n - 1)); };
  std::vector<float> xx(z.size()), xy(z.size()), yy(z.size()), t(z.size());
#pragma omp parallel for
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    const float a = z[cell(x + 1, y)] - z[cell(x - 1, y)], b = z[cell(x, y + 1)] - z[cell(x, y - 1)]; const size_t i = cell(x, y); xx[i] = a * a; xy[i] = a * b; yy[i] = b * b;
  }
  for (int k = 0; k < 6; k++) smooth(xx, n), smooth(xy, n), smooth(yy, n);
  const auto cubic = [](float f, float* w) { w[0] = f * (-0.5f + f * (1 - 0.5f * f)); w[1] = 1 + f * f * (1.5f * f - 2.5f); w[2] = f * (0.5f + f * (2 - 1.5f * f)); w[3] = f * f * (0.5f * f - 0.5f); };
#pragma omp parallel for
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    const size_t i = cell(x, y); const float d = xx[i] - yy[i], r = std::sqrt(d * d + 4 * xy[i] * xy[i]), one = r / (xx[i] + yy[i] + 1e-6f);  // 1: all slopes round here face one way or its opposite
    const float turn = 0.5f * std::atan2(2 * xy[i], d) + float(M_PI / 2), c = std::cos(turn), s = std::sin(turn); float sum = 0;
    for (int k = -4; k <= 4; k++) {
      const float px = x + k * c, py = y + k * s, fx = std::floor(px), fy = std::floor(py); float u[4], v[4], here = 0; cubic(px - fx, u); cubic(py - fy, v);
      for (int b = 0; b < 4; b++) for (int a = 0; a < 4; a++) here += u[a] * v[b] * z[cell(int(fx) + a - 1, int(fy) + b - 1)];
      sum += here * (5 - std::abs(k)) / 25;
    }
    t[i] = std::max(0.0f, z[i] + one * one * (sum - z[i]));
  }
  z.swap(t);
}
void grow(const std::string& out, int w, int a) {
  const Sand sand = planet_sand(PELAGOS); auto year = YEAR[w]; for (Wind& q : year) q.toward += OFF[w]; const int coarse = a == 0 ? 1 : a == 1 ? 2 : 4;  // wide cells need more sand than one hop of it
  SandPatch p(SIDE / coarse, CELL * coarse, sand, year);
  if (w == 0) p.least_lag = a < 2 ? 4.5 : 3;  // under one wind the smallest dunes that the cells can hold would cover every big one, and thin sand would look combed. Winds that turn break them up by themselves
  for (int y = 0; y < p.n; y++) for (int x = 0; x < p.n; x++) {
    double lumps = 0; for (int s = 1; s <= 16; s *= 4) lumps += disturbance(uint64_t(w * 8 + a), s, x / s, y / s);
    p.depth[size_t(y) * p.n + x] = float(std::max(0.0, AMOUNT[a] * (1 + (a < 2 ? 0.8 : 0.3) * lumps)));
  }
  // m2 of sand over each line until the dunes of the first cells are done: longer where one wind undoes the work of another
  const double grown = coarse == 1 ? (w ? 1.5e5 : 3e4) : (coarse == 2 ? 4e4 : 8e4) * (w == 3 ? 3 : 1);
  // On finer cells small dunes begin on their backs. In little time they are as high as the wind can build them, and all alike, so they get little of it.
  // Not so the long ridges between two winds, which only form on fine cells.
  const bool ridges = w == 2 && a < 3;
  for (int c = coarse;; c /= 2) {
    const double want = c == coarse ? grown : c == 2 ? (ridges ? 4e4 : 1e3) : ridges ? 1.2e4 : 150;
    p.run(int(want / p.step_sand())); printf("%d%d cells of %g m: uneven %.2f\n", w, a, p.cell, p.uneven()), fflush(stdout);
    p.settle(c == 1 ? 3000 : 1000); if (c == 1) break;
    p = p.finer(); smooth(p.depth, p.n);  // wide cells draw a slanting crest as stairs; the wind sharpens it again on finer cells
  }
  for (int k = 0; k < 3; k++) along(p.depth, p.n);
  smooth(p.depth, p.n, 0.1f, 1);  // an edge sharper than a cell would be drawn as a row of beads
  std::ofstream(out + "/" + std::to_string(w) + std::to_string(a) + ".f32", std::ios::binary).write(reinterpret_cast<const char*>(p.depth.data()), std::streamsize(p.depth.size() * 4));
}
}  // namespace
int main(int argc, char** argv) {
  if (argc < 2) return 2;
  { std::ofstream to(std::string(argv[1]) + "/kinds.txt"); to << CELL << "\n"; for (int w = 0; w < WINDS; w++) { double x = 0, y = 0; for (const Wind& q : YEAR[w]) x += q.moves * std::cos(q.toward * M_PI / 180), y += q.moves * std::sin(q.toward * M_PI / 180); to << OFF[w] + std::atan2(y, x) * 180 / M_PI << "\n"; } }
  if (argc > 3) return grow(argv[1], atoi(argv[2]), atoi(argv[3])), 0;
#pragma omp parallel for schedule(dynamic)
  for (int k = WINDS * AMOUNTS - 1; k >= 0; k--) grow(argv[1], k / AMOUNTS, k % AMOUNTS);
}
