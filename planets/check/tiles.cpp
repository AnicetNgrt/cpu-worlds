// Reads a folder of tiles and checks the promises of contracts/planet-state.md. Usage: tiles <folder>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <tuple>
#include "../refine/refine.hpp"
using namespace cw;
int bad = 0;
#define EXPECT(ok, ...) do { if (!(ok)) { bad++; printf(__VA_ARGS__); puts(""); } } while (0)
int main(int argc, char** argv) {
  for (int64_t n : {256, 1024}) for (int f = 0; f < 6; f++) for (int64_t i = 0; i < n; i += 17) for (Cell c : {Cell{f, -1, i}, Cell{f, n, i}, Cell{f, i, -1}, Cell{f, i, n}}) {
    Cell w = wrap(n, c); V3 in = cell_direction(n, {f, std::min(std::max(c.x, int64_t(0)), n - 1), std::min(std::max(c.y, int64_t(0)), n - 1)});
    EXPECT(length(cell_direction(n, w) - in) < 1.6 * 1.5708 / n, "wrap: face %d cell %ld %ld is not next to its neighbour", f, long(c.x), long(c.y));
    FacePoint p = locate(cell_direction(n, w)); EXPECT(p.face == w.face && std::fabs((p.a + 1) * n / 2 - w.x - 0.5) < 1e-6, "locate does not undo direction");
  }
  int count = 0;
  for (auto& e : std::filesystem::directory_iterator(argc > 1 ? argv[1] : ".")) if (e.path().extension() == ".tile") {
    Tile t = Tile::read(e.path()); count++; std::string name = e.path().filename();
    for (L l : t.layers()) for (int i = 0; i < AREA; i++) if (!std::isfinite(t.get(l, i))) { EXPECT(false, "%s: %s is not a number", name.c_str(), info(l).name); break; }
    int cliffs = 0; const double wall = 8 * t.id.cell_size();  // land that falls apart into steps shows as walls everywhere
    for (int y = 0; y < CELLS; y++) for (int x = 0; x < CELLS; x++) { int i = Tile::at(x, y); cliffs += std::hypot(t.height(i + 1) - t.height(i), t.height(i + SIDE) - t.height(i)) > wall; }
    EXPECT(cliffs < CELLS * CELLS / 100, "%s: %.1f%% of the land is steeper than 83 degrees", name.c_str(), 100.0 * cliffs / (CELLS * CELLS));
    if (t.id.level >= 22) continue;
    Tile a = refine(t, 0, 0), b = refine(t, 1, 0), c = refine(t, 0, 1); double worst = 0, seam = 0; std::vector<double> off;
    for (int y = 0; y < CELLS; y += 2) for (int x = 0; x < CELLS; x += 2) {
      double m = 0; for (int k = 0; k < 4; k++) m += a.height(Tile::at(x + k % 2, y + k / 2)) / 4;
      off.push_back(std::fabs(m - t.height(Tile::at(x / 2, y / 2)))); }
    std::sort(off.begin(), off.end()); worst = t.id.planet == VESPER ? off[off.size() * 99 / 100] : off.back();  // the front of a flow is a step: single cells there may move
    for (int y = -BORDER; y < CELLS + BORDER; y++) for (int x = -BORDER; x < BORDER; x++) {
      seam = std::max(seam, std::fabs(a.height(Tile::at(CELLS + x, y)) - b.height(Tile::at(x, y)))), seam = std::max(seam, std::fabs(a.height(Tile::at(y, CELLS + x)) - c.height(Tile::at(y, x)))); }
    Tile e = refine(a, 1, 1), f = refine(b, 0, 1), high = t, low;
    for (L l : {L::ground, L::river_height, L::lava_bed}) if (t.has(l)) for (int i = 0; i < AREA; i++) { float& v = high.raw<float>(l)[i]; v = std::nearbyint(v * 1024) / 1024; }  // whole steps, as in stored tiles
    low = high; low.base -= 37; for (L l : {L::ground, L::river_height, L::lava_bed}) if (t.has(l)) for (int i = 0; i < AREA; i++) low.raw<float>(l)[i] += 37;
    high = refine(high, 0, 0); low = refine(low, 0, 0); double far = 0, shift = 0;  // neighbours from two parents, and the same land counted from another base
    for (int y = -BORDER; y < CELLS + BORDER; y++) for (int x = -BORDER; x < BORDER; x++) far = std::max(far, std::fabs(e.height(Tile::at(CELLS + x, y)) - f.height(Tile::at(x, y))));
    for (int i = 0; i < AREA; i++) shift = std::max(shift, std::fabs(low.height(i) - high.height(i)));
    for (L l : {L::plant, L::cover, L::tree_cover, L::soil, L::wetness}) if (e.has(l)) { int other = 0; for (int y = -BORDER; y < CELLS + BORDER; y++) for (int x = -BORDER; x < BORDER; x++) other += e.get(l, Tile::at(CELLS + x, y)) != f.get(l, Tile::at(x, y)); EXPECT(!other, "%s: %s differs in %d cells between neighbours from two parents", name.c_str(), info(l).name, other); }
    EXPECT(far == 0, "%s: neighbours from two parents differ by %g m", name.c_str(), far); EXPECT(shift == 0, "%s: another base moves the land by %g m", name.c_str(), shift);
    if (t.has(L::drains_to)) {  // the river tree
      static const int DX[9] = {1, 1, 0, -1, -1, -1, 0, 1, 0}, DY[9] = {0, 1, 1, 1, 0, -1, -1, -1, 0}; int up = 0, lost = 0; double miss = 0;
      auto next = [&](const Tile& q, int x, int y) { int k = int(q.get(L::drains_to, Tile::at(x, y))); return std::pair{x + DX[k], y + DY[k]}; };
      for (int y = 0; y < CELLS; y += 2) for (int x = 0; x < CELLS; x += 2) {
        double most = -1e9; auto [px, py] = next(t, x / 2, y / 2);
        for (int k = 0; k < 4; k++) {
          int u = x + k % 2, v = y + k / 2; auto [m, n] = next(a, u, v); up += a.get(L::river_height, Tile::at(m, n)) > a.get(L::river_height, Tile::at(u, v)); most = std::max(most, a.get(L::catchment, Tile::at(u, v)));
          for (int s = 0; s < 5 && m >> 1 == x / 2 && n >> 1 == y / 2 && (m != u || n != v); s++) u = m, v = n, std::tie(m, n) = next(a, u, v);  // out of the parent cell
          lost += m >> 1 != px || n >> 1 != py;
        }
        miss = std::max(miss, std::fabs(most - t.get(L::catchment, Tile::at(x / 2, y / 2))));
      }
      EXPECT(!up, "%s: %d streams run uphill", name.c_str(), up); EXPECT(!lost, "%s: %d cells drain to the wrong place", name.c_str(), lost); EXPECT(miss < 1e-4, "%s: water is lost, %g in log2", name.c_str(), miss);
    }
    EXPECT(worst < (t.id.planet == VESPER ? std::max(0.1 * t.id.cell_size(), 1.2 * std::sqrt(t.id.cell_size())) : 0.002), "%s: a child differs from its parent by %g m", name.c_str(), worst);
    EXPECT(seam == 0, "%s: neighbours differ by %g m", name.c_str(), seam);
  }
  EXPECT(count, "no tiles"); printf("%d tiles, %d problems\n", count, bad); return bad > 0;
}
