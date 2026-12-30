// Real land, made coarse and refined again, to compare with itself.
// refined coarse <heights.f32> <side> <level> <coarse level> <out folder>   once for a place: writes coarse.tile, and the real land as real.f32
// refined refine <level> <folder> [m]                                        writes the middle of coarse.tile, refined back to <level>, as made.f32; m: thickness of its flat layers
// The input is a square of <side> x <side> floats, row 0 in the south, with the cells of <level>. Its river tree is made coarse with it.
// Both results are the middle half of the tile, the same place.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <numeric>
#include <queue>
#include "../refine/refine.hpp"
#include "../state/world.hpp"
using namespace cw;
namespace {
void save(const std::string& path, const std::vector<float>& v) { FILE* o = fopen(path.c_str(), "wb"); if (!o || fwrite(v.data(), 4, v.size(), o) != v.size() || fclose(o)) throw std::runtime_error("cannot write " + path); }
int refined(int level, const std::string& folder, double beds) {
  std::vector<Tile> tiles{Tile::read(folder + "/coarse.tile")}; const TileId top = tiles[0].id;
  for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {  // soil on gentle ground, bare rock on steep ground
    Tile& t = tiles[0]; auto h = [&](int u, int v) { return t.height(std::clamp(v, 0, SIDE - 1) * SIDE + std::clamp(u, 0, SIDE - 1)); }; const int i = y * SIDE + x;
    t.set(L::loose, i, std::clamp(4 - 5 * std::hypot(h(x + 1, y) - h(x - 1, y), h(x, y + 1) - h(x, y - 1)) / (2 * top.cell_size()), 0.0, 1.5));
    if (beds > 0) t.set(L::bed_height, i, t.height(i)), t.set(L::bed_thickness, i, std::log2(beds));
  }
  double seconds = 0; int count = 0;
  for (int l = top.level; l < level; l++) {
    std::vector<std::pair<int, int>> want; const int k = l + 1 - top.level, side = 1 << k;  // only what lies in the middle half
    for (int i = 0; i < int(tiles.size()); i++) for (int q = 0; q < 4; q++) {
      int x = int(tiles[i].id.x * 2 + q % 2 - (top.x << k)), y = int(tiles[i].id.y * 2 + q / 2 - (top.y << k));
      if (k < 2 || (x >= side / 4 && x < side * 3 / 4 && y >= side / 4 && y < side * 3 / 4)) want.push_back({i, q});
    }
    std::vector<Tile> next(want.size()); auto start = std::chrono::steady_clock::now();
#pragma omp parallel for schedule(dynamic)
    for (size_t i = 0; i < want.size(); i++) next[i] = refine(tiles[want[i].first], want[i].second % 2, want[i].second / 2);
    seconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); count += int(next.size()); tiles = std::move(next);
  }
  const int f = 1 << (level - top.level), s = CELLS * f / 2; std::vector<float> made(size_t(s) * s);
  for (Tile& c : tiles) { int ox = int(c.id.x - top.x * f) * CELLS - s / 2, oy = int(c.id.y - top.y * f) * CELLS - s / 2;
    for (int y = std::max(0, -oy); y < std::min(CELLS, s - oy); y++) for (int x = std::max(0, -ox); x < std::min(CELLS, s - ox); x++) made[size_t(oy + y) * s + ox + x] = float(c.height(Tile::at(x, y))); }
  save(folder + "/made.f32", made); printf("%d tiles in %.2f s on all cores\n", count, seconds); return 0;
}
}  // namespace
int main(int argc, char** argv) {
  if (argc >= 4 && std::string(argv[1]) == "refine") return refined(atoi(argv[2]), argv[3], argc > 4 ? atof(argv[4]) : 0);
  if (argc != 7 || std::string(argv[1]) != "coarse") return fprintf(stderr, "usage: refined coarse <heights.f32> <side> <level> <coarse level> <out>   or   refined refine <level> <out> [thickness of flat layers, m]\n"), 2;
  argv++; const int n = atoi(argv[2]), level = atoi(argv[3]), low = atoi(argv[4]), f = 1 << (level - low), m = n / f; const std::string out = argv[5];
  std::filesystem::create_directories(out); std::vector<float> z(size_t(n) * n);
  FILE* in = fopen(argv[1], "rb"); if (!in || fread(z.data(), 4, z.size(), in) != z.size()) return fprintf(stderr, "cannot read %s\n", argv[1]), 1; fclose(in);
  if (m < SIDE) return fprintf(stderr, "too small\n"), 1;
  // Water on the fine land: every cell flows to the edge through the lowest pass.
  std::vector<int> down(z.size(), -1), order; order.reserve(z.size()); std::vector<float> filled = z; std::vector<char> seen(z.size());
  using Q = std::pair<float, int>; std::priority_queue<Q, std::vector<Q>, std::greater<>> open;
  for (int i = 0; i < n * n; i++) if (i < n || i >= n * n - n || i % n == 0 || i % n == n - 1) open.push({z[i], i}), seen[i] = 1;
  while (!open.empty()) {
    auto [h, i] = open.top(); open.pop(); order.push_back(i); int x = i % n, y = i / n; float best = 0;
    for (int k = 0; k < 8; k++) { static const int X[8] = {1, 1, 0, -1, -1, -1, 0, 1}, Y[8] = {0, 1, 1, 1, 0, -1, -1, -1}; int u = x + X[k], v = y + Y[k], j = v * n + u; if (u < 0 || v < 0 || u >= n || v >= n) continue;
      if (seen[j] == 2) { float s = (filled[i] - filled[j]) * (X[k] && Y[k] ? 0.7071f : 1); if (down[i] >= 0 && s > best) best = s, down[i] = j; }
      else if (!seen[j]) seen[j] = 1, filled[j] = std::max(z[j], h), down[j] = i, open.push({filled[j], j}); }
    seen[i] = 2;
  }
  std::vector<float> area(z.size(), 1), longest(z.size()); std::vector<int> up(z.size(), -1);
  for (size_t k = order.size(); k--;) { int i = order[k], d = down[i]; if (d < 0) continue; area[d] += area[i]; if (up[d] < 0 || area[i] > area[up[d]]) up[d] = i; }
  // Coarse cells: the largest stream that leaves a cell gives its water line, half way along its run through the cell.
  auto big = [&](int i) { return i / n / f * m + i % n / f; };
  std::vector<double> ground(m * m); std::vector<int> leave(m * m, -1), mid(m * m), to(m * m, -1);
  for (int i = 0; i < m * f * n; i++) if (i % n < m * f) { int b = big(i); ground[b] += double(z[i]) / (f * f); if (leave[b] < 0 || area[i] > area[leave[b]]) leave[b] = i; }
  for (int b = 0; b < m * m; b++) {
    int len = 0, i = leave[b]; for (int j = i; j >= 0 && big(j) == b; j = up[j]) len++;
    mid[b] = i; for (int k = 0; k < len / 2; k++) mid[b] = up[mid[b]];
    int j = down[i], steps = 0; if (j >= 0 && j % n < m * f && j / n < m * f) { to[b] = big(j); for (int k = j; k >= 0 && big(k) == to[b]; k = down[k]) steps++;
      if (steps < f / 4) { int k = j; while (k >= 0 && big(k) == to[b]) k = down[k]; if (k >= 0 && k % n < m * f && k / n < m * f) { int c = big(k); if (std::abs(c % m - b % m) <= 1 && std::abs(c / m - b / m) <= 1 && c != b) to[b] = c; } } }  // only clips a corner
  }
  const double cell = TileId{0, 0, uint8_t(level), 0, 0}.cell_size(); Tile t; t.id = {PELAGOS, 0, uint8_t(low), uint32_t(1 << low) / 2, uint32_t(1 << low) / 2}; t.base = std::floor(*std::min_element(z.begin(), z.end()));
  std::vector<double> catchment(m * m, cell * cell * f * f), bed(m * m); std::vector<int> list(m * m), wait(m * m);
  for (int b = 0; b < m * m; b++) { bed[b] = std::min<double>(filled[mid[b]], ground[b]); if (to[b] >= 0) wait[to[b]]++; }
  list.clear(); for (int b = 0; b < m * m; b++) if (!wait[b]) list.push_back(b);
  for (size_t k = 0; k < list.size(); k++) { int b = list[k], d = to[b]; if (d < 0) continue; catchment[d] += catchment[b]; bed[d] = std::min(bed[d], bed[b]); if (!--wait[d]) list.push_back(d); }
  if (list.size() != size_t(m) * m) printf("%zu coarse cells flow in circles\n", size_t(m) * m - list.size());
  const int x0 = (m - SIDE) / 2;
  for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
    int i = y * SIDE + x, b = (y + x0) * m + x + x0, d = to[b], k = 8; if (d >= 0) for (k = 0; k < 8 && (x + x0 + Grid::DX[k] != d % m || y + x0 + Grid::DY[k] != d / m);) k++;
    t.set(L::ground, i, ground[b] - t.base); t.set(L::drains_to, i, k); t.set(L::river_height, i, bed[b] - t.base); t.set(L::catchment, i, std::log2(catchment[b]));
    t.set(L::river_x, i, (mid[b] % n % f + 0.5) / f - 0.5); t.set(L::river_y, i, (mid[b] / n % f + 0.5) / f - 0.5); t.set(L::hardness, i, 0.5);
  }
  t.write(out + "/coarse.tile");
  const int s = CELLS * f / 2, r0 = (x0 + BORDER + CELLS / 4) * f; std::vector<float> real(size_t(s) * s);
  for (int y = 0; y < s; y++) for (int x = 0; x < s; x++) real[size_t(y) * s + x] = z[size_t(y + r0) * n + x + r0];
  save(out + "/real.f32", real);
}
