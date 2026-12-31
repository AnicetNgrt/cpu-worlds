// What today's game gives the laws to start from, as fields of a World: given <data> <level> <places> [<face> <x> <y> <bits>]   the whole globe, or one window (world/piece.hpp)
// ground_start: the big shape of the land that the crust has made (ground_before_rivers), and round the places the live land, mean of four looks into a cell; between them softly from one to the other. free: 0 where a place keeps its ground, 1 from 44 km beyond, soft between.
// places: lines of x y z in the game's metres and how far around it, see places.py. Needs the game's maps, named as in its settings. No law after this one does.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <omp.h>
#include "core.h"
#include "frame.hpp"
#include "terrain.hpp"
#include "../state/world.hpp"
using namespace cw; namespace game = peri::geo;
constexpr double R = 1e7, SEA = 7790;  // m
int main(int argc, char** argv) {
  if (argc != 4 && argc != 8) return fprintf(stderr, "usage: given <data> <level> <places> [<face> <x> <y> <bits>]\n"), 2;
  if (!peri::plates::pelagos().header) return fprintf(stderr, "PERI_CRUST is missing\n"), 1;
  const double begun = omp_get_wtime(); std::vector<std::array<double, 4>> places;
  { FILE* p = fopen(argv[3], "r"); std::array<double, 4> q; while (p && fscanf(p, "%lf %lf %lf %lf", &q[0], &q[1], &q[2], &q[3]) == 4) { const double r = 1 / std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]); places.push_back({q[0] * r, q[1] * r, q[2] * r, q[3]}); } if (p) fclose(p); }
  if (places.empty()) return fprintf(stderr, "no places in %s\n", argv[3]), 1;
  World w(argv[1], PELAGOS, atoi(argv[2])); const Grid& g = w.grid; const bool window = argc == 8; const Cell corner = window ? Cell{atoi(argv[4]), atoll(argv[5]), atoll(argv[6])} : Cell{0, 0, 0}; const int64_t side = window ? int64_t(1) << atoi(argv[7]) : 0, cells = window ? side * side : g.cells;
  auto ground = w.field("ground_start"), open = w.field("free"); if (!w.has("ground_before_rivers")) return fprintf(stderr, "the crust has not made ground_before_rivers\n"), 1; const auto before = w.field("ground_before_rivers");
  const auto soft = [](double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); }; double land = 0, area = 0;
#pragma omp parallel for schedule(dynamic, 1024) reduction(+ : land, area)
  for (int64_t k = 0; k < cells; k++) {
    Cell c = window ? Cell{corner.face, corner.x + k % side, corner.y + k / side} : g.cell(k); if ((c.x < 0 || c.x >= g.n) && (c.y < 0 || c.y >= g.n)) continue;  // round a corner of the cube there is no such land
    c = wrap(g.n, c); const int64_t i = g.index(c); double sum = 0;
    for (int q = 0; q < 4; q++) { const V3 d = live::to_game(direction(c.face, 2 * (double(c.x) + .25 + .5 * (q & 1)) / double(g.n) - 1, 2 * (double(c.y) + .25 + .5 * (q >> 1)) / double(g.n) - 1)) * R; sum += game::hydro::datum<true>(d.x, d.y, d.z) - SEA; }
    const V3 d = live::to_game(g.middle(i)); double much = 1; for (const auto& q : places) much = std::min(much, soft((std::sqrt((d.x - q[0]) * (d.x - q[0]) + (d.y - q[1]) * (d.y - q[1]) + (d.z - q[2]) * (d.z - q[2])) * R - q[3] - 4000) / 40'000));
    ground[size_t(i)] = float(sum / 4 + (before[size_t(i)] - sum / 4) * much), open[size_t(i)] = float(much); const double a = g.area(i); area += a; if (ground[size_t(i)] > 0) land += a;
  }
  printf("given: %lld cells, %.1f of %.1f million km2 are land, %zu places, %.0f s\n", (long long)cells, land / 1e12, area / 1e12, places.size(), omp_get_wtime() - begun);
}
