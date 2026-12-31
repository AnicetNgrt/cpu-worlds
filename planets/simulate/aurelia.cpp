// The gas planet, step by step, each going on from the last:
//   aurelia <data> deep <rotations> <hurry>     jets of the deep air
//   aurelia <data> oval 0 1                     the great storm of the game joins them
//   aurelia <data> <level> <rotations> <hurry>  clouds on top of it; a new level starts from the one above
//   aurelia <data> film <level> <moments>       the next hours of weather for the live game, written to <data>/aurelia.film
#include <cstdlib>
#include "gas.hpp"
int main(int argc, char** argv) {
  using namespace cw;
  if (argc != 5) return fprintf(stderr, "aurelia <data> <deep, oval or a level> <rotations> <hurry>\n"), 2;
  World base(argv[1], AURELIA, 0); GasRules rules; rules.hurry = atof(argv[4]);
  if (std::string(argv[2]) == "deep") return gas_spin_up(base, rules, atof(argv[3])), 0;
  if (std::string(argv[2]) == "oval") return gas_oval(base, rules), 0;
  if (std::string(argv[2]) == "film") {
    const double apart = 4800; const int many = atoi(argv[4]); World world(argv[1], AURELIA, atoi(argv[3])); FILE* f = fopen((std::string(argv[1]) + "/aurelia.film").c_str(), "wb"); if (!f) return perror(argv[1]), 1;
    const uint32_t head[4] = {0x4d4c4641, uint32_t(many), 4096, uint32_t(apart)}; fwrite(head, 4, 4, f); rules.hurry = 1;
    for (int k = 0; k < many; k++) { if (k) gas(world, base, rules, apart * rules.spin / (2 * 3.14159265358979)); gas_frame(world, rules, f); }
    return fclose(f) ? perror(argv[1]), 1 : 0;
  }
  int level = atoi(argv[2]); World world(argv[1], AURELIA, level);
  if (level > 0 && !world.has("gas_thick")) { World wide(argv[1], AURELIA, level - 1); if (wide.has("gas_thick")) gas_finer(wide, world); }
  gas(world, base, rules, atof(argv[3]));
}
