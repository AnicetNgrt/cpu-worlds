// What today's game gives the laws to start from, as fields of a World: given <data> <level> <places> [<face> <x> <y> <bits>]   the whole globe, or one window (world/piece.hpp)
// ground_start: the live land, mean of four looks into a cell. free: 0 where a place keeps its ground, 1 from 44 km beyond, soft between. rain, thirst (what a lake loses beyond its rain), runoff, storm (short floods from hills): m a year.
// hardness: only where the crust has given none yet; a smooth stand-in, 0.1 to 0.9.
// places: lines of x y z in the game's metres and how far around it, see places.py. Needs the game's maps, named as in its settings. No law after this one does.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <omp.h>
#include "balance.hpp"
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
  auto ground = w.field("ground_start"), open = w.field("free"), rain = w.field("rain"), thirst = w.field("thirst"), runoff = w.field("runoff"), storm = w.field("storm"); const bool crust = w.has("hardness"); auto hardness = w.field("hardness");
  const auto soft = [](double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); }; double land = 0, area = 0;
  auto noise = [&](uint64_t seed, V3 p) { const int64_t x = int64_t(std::floor(p.x)), y = int64_t(std::floor(p.y)), z = int64_t(std::floor(p.z)); const double a = soft(p.x - double(x)), b = soft(p.y - double(y)), c = soft(p.z - double(z)); double s = 0; for (int k = 0; k < 8; k++) s += (k & 1 ? a : 1 - a) * (k & 2 ? b : 1 - b) * (k & 4 ? c : 1 - c) * disturbance(seed + 1000 * uint64_t(z + (k >> 2) + 100000), 0, x + (k & 1), y + (k >> 1 & 1)); return s; };
#pragma omp parallel for schedule(dynamic, 1024) reduction(+ : land, area)
  for (int64_t k = 0; k < cells; k++) {
    Cell c = window ? Cell{corner.face, corner.x + k % side, corner.y + k / side} : g.cell(k); if ((c.x < 0 || c.x >= g.n) && (c.y < 0 || c.y >= g.n)) continue;  // round a corner of the cube there is no such land
    c = wrap(g.n, c); const int64_t i = g.index(c); double sum = 0;
    for (int q = 0; q < 4; q++) { const V3 d = live::to_game(direction(c.face, 2 * (double(c.x) + .25 + .5 * (q & 1)) / double(g.n) - 1, 2 * (double(c.y) + .25 + .5 * (q >> 1)) / double(g.n) - 1)) * R; sum += game::hydro::datum<true>(d.x, d.y, d.z) - SEA; }
    const V3 d = live::to_game(g.middle(i)); double much = 1; for (const auto& q : places) much = std::min(much, soft((std::sqrt((d.x - q[0]) * (d.x - q[0]) + (d.y - q[1]) * (d.y - q[1]) + (d.z - q[2]) * (d.z - q[2])) * R - q[3] - 4000) / 40'000));
    const auto air = live::air(d.x, d.y, d.z); ground[size_t(i)] = float(sum / 4), open[size_t(i)] = float(much), rain[size_t(i)] = float(air.rain), thirst[size_t(i)] = float(air.loss - air.rain), runoff[size_t(i)] = float(std::max(1e-3, air.runoff));
    storm[size_t(i)] = float(air.rain * (0.22 + 0.9 * soft((0.65 - air.rain / std::max(0.05, air.loss)) / 0.45))); if (!crust) hardness[size_t(i)] = float(std::clamp(.5 + .25 * noise(1, d * (R / 90'000)) + .15 * noise(2, d * (R / 22'000)), .1, .9)); const double a = g.area(i); area += a; if (sum > 0) land += a;
  }
  printf("given: %lld cells, %.1f of %.1f million km2 are land, %zu places, %.0f s\n", (long long)cells, land / 1e12, area / 1e12, places.size(), omp_get_wtime() - begun);
}
