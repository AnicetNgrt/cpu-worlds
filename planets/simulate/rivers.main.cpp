// Runs rivers alone on one world. Usage: rivers <data> <planet> <level> [million years]
#include <cstdio>
#include <cstdlib>
#include "rivers.hpp"
int main(int argc, char** argv) {
  int planet = 0; while (argc > 2 && planet < cw::PLANETS && std::string(argv[2]) != cw::NAME[planet]) planet++;
  if (argc < 4 || planet == cw::PLANETS) return fprintf(stderr, "usage: rivers <data> <planet> <level> [million years]\n"), 2;
  cw::World world(argv[1], cw::Planet(planet), atoi(argv[3]));
  cw::RiverRules rules; if (argc > 4) rules.years = atof(argv[4]) * 1e6;
  cw::rivers(world, rules);
}
