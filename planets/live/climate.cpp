// The climate of the live game's Pelagos: live_climate <data> <level> [waves] [years] [ice]. Its land comes from live_land.
#include "frame.hpp"
int main(int argc, char** argv) {
  if (argc < 3) return 2;
  cw::World world(argv[1], cw::PELAGOS, atoi(argv[2]));
  cw::climate(world, cw::live::climate_rules(argc > 5), argc > 3 ? atoi(argv[3]) : 85, argc > 4 ? atoi(argv[4]) : 4, true);
}
