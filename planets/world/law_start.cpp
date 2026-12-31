// The land as the laws of water find it: the crust's, and round the places the live game's. See run_piece.hpp
// held: how far the live land counts here, 1 at a place, 0 from 9 km beyond it. free: the rest, how far the laws may change the ground.
#include "run_piece.hpp"
using namespace cw;
void start(Piece& p, const Facts& f) {
  const Floats &crust = p.in("ground_before_rivers"), &live = p.in("live_ground", 0), &held = p.in("held", 0); auto &first = p.out("ground_start"), &open = p.out("free"), &ground = p.out("ground"), &water = p.out("water"), &ice = p.out("ice");
#pragma omp parallel for schedule(static)
  for (size_t i = 0; i < first.size(); i++) first[i] = ground[i] = crust[i] + (live[i] - crust[i]) * held[i], open[i] = 1 - held[i], water[i] = f.rains() ? std::max(0.f, -ground[i]) : 0.f, ice[i] = 0;
}
int main(int argc, char** argv) { return run_piece(argc, argv, start); }
