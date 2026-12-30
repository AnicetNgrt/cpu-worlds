// Reads a folder of tiles and checks the promises of contracts/planet-state.md. Usage: tiles <folder>
#include <cmath>
#include <cstdio>
#include <filesystem>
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
    if (t.id.level >= 22) continue;
    Tile a = refine(t, 0, 0), b = refine(t, 1, 0), c = refine(t, 0, 1); double worst = 0, seam = 0;
    for (int y = 0; y < CELLS; y += 2) for (int x = 0; x < CELLS; x += 2) {
      double m = 0; for (int k = 0; k < 4; k++) m += a.height(Tile::at(x + k % 2, y + k / 2)) / 4;
      worst = std::max(worst, std::fabs(m - t.height(Tile::at(x / 2, y / 2)))); }
    for (int y = -BORDER; y < CELLS + BORDER; y++) for (int x = -BORDER; x < BORDER; x++) {
      seam = std::max(seam, std::fabs(a.height(Tile::at(CELLS + x, y)) - b.height(Tile::at(x, y)))), seam = std::max(seam, std::fabs(a.height(Tile::at(y, CELLS + x)) - c.height(Tile::at(y, x)))); }
    EXPECT(worst < 0.002, "%s: a child differs from its parent by %g m", name.c_str(), worst);
    EXPECT(seam == 0, "%s: neighbours differ by %g m", name.c_str(), seam);
  }
  EXPECT(count, "no tiles"); printf("%d tiles, %d problems\n", count, bad); return bad > 0;
}
