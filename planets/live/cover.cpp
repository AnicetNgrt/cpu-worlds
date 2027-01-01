// The live game's fine list of ground cover (PERI_COVER, inventory.hpp), made again for a new plant map with the game's own colour rule.
// live_cover <out file>. The game's data files are read as in the game: PERI_CRUST, PERI_BIOSPHERE, PERI_CLIMATE, PERI_RIVERS and so on.
#include <fstream>
#include <vector>
#include "core.h"
#include "terrain.hpp"
#include "habitat-window.hpp"
#include "aurelia.hpp"
#include "iris.hpp"
#include "ring-path.hpp"
#include "bounds.hpp"
#include "garden.hpp"
int main(int argc, char** argv) {
  using namespace peri; if (argc < 2 || !plates::pelagos().header || !biosphere::active.header) return 2;
  constexpr int n = cover::size, lanes = 16; std::vector<cover::Parent> all(size_t(n) * n);
#pragma omp parallel for schedule(dynamic, 8)
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x += lanes) { cover::Index at[lanes]; for (int k = 0; k < lanes; k++) at[k] = {x + k, y}; geo::newland::bakeRoots(at, lanes, &all[size_t(y) * n + x]); }
  cover::Header h; h.crust = plates::pelagos().header->check; h.biome = biosphere::active.header->check; h.checksum = plates::check(reinterpret_cast<const uint32_t*>(all.data()), size_t(n) * n * 5);
  h.reserved[0] = cover::projectedCrowns; h.reserved[1] = cover::standPigments; h.reserved[2] = cover::regionalHerb;
  std::ofstream out(argv[1], std::ios::binary); out.write(reinterpret_cast<const char*>(&h), sizeof h); out.write(reinterpret_cast<const char*>(all.data()), std::streamsize(all.size() * sizeof all[0]));
}
