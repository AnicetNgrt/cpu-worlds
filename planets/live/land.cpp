// The live game's own land and sea on our cells, as the game's code gives them, and the sand its old map of 60 km squares starts from. Four looks into a cell. live_land <data> <level>
// Reads the game's data files, named as in its settings (PERI_CRUST, PERI_RANGES, PERI_ISLES and so on).
#include <fstream>
#include "core.h"
#include "terrain.hpp"
#include "frame.hpp"
int main(int argc, char** argv) {
  if (argc < 3) return 2;
  cw::World w(argv[1], cw::PELAGOS, atoi(argv[2])); auto ground = w.field("ground"), water = w.field("water"), ice = w.field("ice"), sand = w.field("sand"), fines = w.field("sand_fines"), flow = w.field("sand_flow"); const auto& g = w.grid; double land = 0, all = 0, top = 0, deep = 0;
#pragma omp parallel for schedule(dynamic, 256) reduction(+ : land, all) reduction(max : top) reduction(min : deep)
  for (int64_t i = 0; i < g.cells; i++) {
    const auto c = g.cell(i); double h = 0; peri::rain::Sand<float> bed{0, 0, 0}; const double a = g.area(i), r = 1e7;
    for (int k = 0; k < 4; k++) { const cw::V3 d = cw::live::to_game(cw::direction(c.face, (2 * double(c.x) + 0.5 + (k & 1)) / double(g.n) - 1, (2 * double(c.y) + 0.5 + (k >> 1)) / double(g.n) - 1)); h += 0.25 * (peri::geo::hydro::elevation(d.x * r, d.y * r, d.z * r) - peri::geo::hydro::sea); 
      peri::dunes::weights(peri::dunes::locate({d.x, d.y, d.z}), [&](const peri::dunes::Station& s, float part) { bed.metres += part * s.thickness / 4; bed.fines += part * s.fines / 4; bed.flow += part * s.flow / 4; }); }
    ground[i] = float(h); water[i] = float(std::max(0.0, -h)); ice[i] = 0; sand[i] = bed.metres; fines[i] = bed.fines; flow[i] = bed.flow; all += a; if (h > 0) land += a; top = std::max(top, h); deep = std::min(deep, h);
  }
  printf("land %.1f%%, %.0f to %.0f m\n", 100 * land / all, deep, top);
}
