// The gas planet, step by step, each going on from the last:
//   aurelia <data> deep <rotations> <hurry>     jets of the deep air
//   aurelia <data> <level> <rotations> <hurry>  clouds on top of it; a new level starts from the one above
#include <cstdlib>
#include "gas.hpp"
int main(int argc, char** argv) {
  using namespace cw;
  if (argc != 5) return fprintf(stderr, "aurelia <data> <deep, or a level> <rotations> <hurry>\n"), 2;
  World base(argv[1], AURELIA, 0); GasRules rules; rules.hurry = atof(argv[4]);
  if (std::string(argv[2]) == "deep") return gas_spin_up(base, rules, atof(argv[3])), 0;
  int level = atoi(argv[2]); World world(argv[1], AURELIA, level);
  if (level > 0 && !world.has("gas_thick")) { World wide(argv[1], AURELIA, level - 1); if (wide.has("gas_thick")) gas_finer(wide, world); }
  gas(world, base, rules, atof(argv[3]));
}
