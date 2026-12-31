// What today's game gives the laws to start from, as two fields of a World: given <data> <level> <places>
// live_ground: the live land round the places, mean of four looks into a cell. held: how far it counts, 1 at a place, 0 from 9 km beyond it, soft between; the crust has lifted its land to meet each place. Both are 0 everywhere else and take no room there.
// places: lines of x y z in the game's metres and how far around it, see places.py. Needs the game's maps, named as in its settings. No law after this one does; world/law_start.cpp joins the two lands.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <omp.h>
#include "core.h"
#include "frame.hpp"
#include "terrain.hpp"
#include "../state/world.hpp"
using namespace cw; namespace game = peri::geo;
constexpr double R = 1e7, SEA = 7790, WHOLE = 4000, SOFT = 5000; constexpr int64_t BLOCK = 64;  // m; cells that are looked at together
int main(int argc, char** argv) {
  if (argc != 4) return fprintf(stderr, "usage: given <data> <level> <places>\n"), 2;
  if (!peri::plates::pelagos().header) return fprintf(stderr, "PERI_CRUST is missing\n"), 1;
  const double begun = omp_get_wtime(); struct Place { V3 at; double wide; }; std::vector<Place> places;
  { FILE* p = fopen(argv[3], "r"); V3 q; double wide; while (p && fscanf(p, "%lf %lf %lf %lf", &q.x, &q.y, &q.z, &wide) == 4) places.push_back({unit(q), wide}); if (p) fclose(p); }
  if (places.empty()) return fprintf(stderr, "no places in %s\n", argv[3]), 1;
  World w(argv[1], PELAGOS, atoi(argv[2])); const Grid& g = w.grid; auto ground = w.field("live_ground"), held = w.field("held"); const int64_t many = g.n / BLOCK; double area = 0;
  const auto soft = [](double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); };
#pragma omp parallel for schedule(dynamic, 16) reduction(+ : area)
  for (int64_t b = 0; b < 6 * many * many; b++) {
    const Cell corner{int(b / many / many), b % many * BLOCK, b / many % many * BLOCK}; const auto at = [&](double x, double y) { return live::to_game(direction(corner.face, 2 * (double(corner.x) + x) / double(g.n) - 1, 2 * (double(corner.y) + y) / double(g.n) - 1)); };
    const V3 middle = at(BLOCK / 2, BLOCK / 2); double reach = 0; for (int k = 0; k < 4; k++) reach = std::max(reach, length(at(double(k & 1) * BLOCK, double(k >> 1) * BLOCK) - middle) * R); std::vector<Place> here; for (const Place& q : places) if (length(q.at - middle) * R < q.wide + WHOLE + SOFT + reach) here.push_back(q);
    if (!here.empty()) for (int64_t y = 0; y < BLOCK; y++) for (int64_t x = 0; x < BLOCK; x++) {
      const V3 d = at(double(x) + .5, double(y) + .5); double open = 1; for (const Place& q : here) open = std::min(open, soft((length(d - q.at) * R - q.wide - WHOLE) / SOFT)); if (open >= 1) continue;
      const int64_t i = g.index({corner.face, corner.x + x, corner.y + y}); double sum = 0; for (int q = 0; q < 4; q++) { const V3 s = at(double(x) + .25 + .5 * (q & 1), double(y) + .25 + .5 * (q >> 1)) * R; sum += game::hydro::datum<true>(s.x, s.y, s.z) - SEA; }
      ground[size_t(i)] = float(sum / 4), held[size_t(i)] = float(1 - open), area += g.area(i); }
  }
  printf("given: %.2f million km2 round %zu places, %.0f s\n", area / 1e12, places.size(), omp_get_wtime() - begun);
}
