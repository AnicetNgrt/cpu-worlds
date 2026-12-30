// The gas planet. aurelia <data> <level> <rotations> <hurry>: goes on at this level, or starts it from the level above.
#include <cstdlib>
#include "gas.hpp"
int main(int argc, char** argv) {
  using namespace cw;
  if (argc != 5) return fprintf(stderr, "aurelia <data> <level> <rotations> <hurry>\n"), 2;
  int level = atoi(argv[2]); World world(argv[1], AURELIA, level);
  if (level > 0 && !world.has("gas_thick")) { World wide(argv[1], AURELIA, level - 1); if (wide.has("gas_thick")) gas_finer(wide, world); }
  GasRules rules; rules.hurry = atof(argv[4]); World base(argv[1], AURELIA, 0); gas(world, base, rules, atof(argv[3]));
}
