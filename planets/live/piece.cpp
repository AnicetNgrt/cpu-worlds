// Rivers and slopes on one piece of the live Pelagos, cut from the cube grid: live_piece <data> <level> <face> <x> <y> <bits> <places> [million years] [level to go on from]
// Reads the live land and its climate, writes the fields of a World at that level, only inside the window. Fields that are there already (hardness, stack, buried) are used.
// A face of -1 stands for the whole globe. The edge of a window lies in the sea or on a watershed. Prints whether all water arrives somewhere.
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <omp.h>
#include "balance.hpp"
#include "frame.hpp"
#include "terrain.hpp"
#include "../simulate/rivers.hpp"
using namespace cw;
namespace game = peri::geo;
constexpr double R = 1e7, SEA = 7790;  // m
int main(int argc, char** argv) {
  if (argc < 8) return fprintf(stderr, "usage: live_piece <data> <level> <face> <x> <y> <bits> <places> [million years] [level to go on from]\n"), 2;
  if (!peri::plates::pelagos().header) return fprintf(stderr, "PERI_CRUST is missing\n"), 1;
  const double begun = omp_get_wtime(); World w(argv[1], PELAGOS, atoi(argv[2])); const Grid& g = w.grid; const bool whole = atoi(argv[3]) < 0; const Cell corner{whole ? 0 : atoi(argv[3]), atoll(argv[4]), atoll(argv[5])}; const int bits = whole ? 8 + atoi(argv[2]) : atoi(argv[6]); const int64_t side = int64_t(1) << bits; const size_t all = size_t(side) * size_t(side) * (whole ? 6 : 1);
  std::vector<std::array<double, 4>> places; { FILE* p = fopen(argv[7], "r"); std::array<double, 4> q; while (p && fscanf(p, "%lf %lf %lf %lf", &q[0], &q[1], &q[2], &q[3]) == 4) { const double r = 1 / std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]); places.push_back({q[0] * r, q[1] * r, q[2] * r, q[3]}); } if (p) fclose(p); } if (places.empty()) return fprintf(stderr, "no places\n"), 1;
  std::vector<int64_t> at(all); Fields f; for (const char* k : {"ground", "keep", "hardness", "buried", "runoff", "storm", "thirst", "shift_e", "shift_n"}) f[k].assign(all, 0); std::vector<float> free(all);
  auto soft = [](double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); }; const double cell = 1.5707963 * g.radius / double(g.n);
  auto noise = [&](uint64_t seed, V3 p) { const int64_t x = int64_t(std::floor(p.x)), y = int64_t(std::floor(p.y)), z = int64_t(std::floor(p.z)); const double a = soft(p.x - double(x)), b = soft(p.y - double(y)), c = soft(p.z - double(z)); double s = 0; for (int k = 0; k < 8; k++) s += (k & 1 ? a : 1 - a) * (k & 2 ? b : 1 - b) * (k & 4 ? c : 1 - c) * disturbance(seed + 1000 * uint64_t(z + (k >> 2) + 100000), 0, x + (k & 1), y + (k >> 1 & 1)); return s; };
#pragma omp parallel for schedule(dynamic, 1024)
  for (size_t i = 0; i < all; i++) {
    const Cell c = whole ? g.cell(int64_t(i)) : Cell{corner.face, corner.x + int64_t(i) % side, corner.y + int64_t(i) / side}; at[i] = g.index(wrap(g.n, c)); const bool nothing = (c.x < 0 || c.x >= g.n) && (c.y < 0 || c.y >= g.n); const Cell own = g.cell(at[i]);
    double sum = 0; for (int k = 0; k < 4; k++) { const V3 d = live::to_game(direction(own.face, 2 * (double(own.x) + .25 + .5 * (k & 1)) / double(g.n) - 1, 2 * (double(own.y) + .25 + .5 * (k >> 1)) / double(g.n) - 1)) * R; sum += game::hydro::datum<true>(d.x, d.y, d.z) - SEA; }
    const V3 d = live::to_game(g.middle(at[i])); double open = 1; for (const auto& q : places) { const double far = std::sqrt((d.x - q[0]) * (d.x - q[0]) + (d.y - q[1]) * (d.y - q[1]) + (d.z - q[2]) * (d.z - q[2])) * R; open = std::min(open, soft((far - q[3] - 4000) / 40'000)); }
    const auto air = live::air(d.x, d.y, d.z); f["ground"][i] = float(sum / 4), free[i] = float(nothing ? 0 : open), f["keep"][i] = nothing || open <= 0 || (!whole && (int64_t(i) % side == 0 || int64_t(i) / side == 0 || int64_t(i) % side == side - 1 || int64_t(i) / side == side - 1));
    f["runoff"][i] = float(std::max(1e-3, air.runoff)), f["thirst"][i] = float(air.loss - air.rain), f["storm"][i] = float(air.rain * (0.22 + 0.9 * soft((0.65 - air.rain / std::max(0.05, air.loss)) / 0.45)));
    f["hardness"][i] = float(std::clamp(.5 + .25 * noise(1, d * (R / 90'000)) + .15 * noise(2, d * (R / 22'000)), .1, .9));  // stands in for the rock where the crust has given none
  }
  World rock(argv[1], PELAGOS, w.has("uplift") || argc < 10 ? g.level : atoi(argv[9])); const int less = g.level - rock.grid.level; const bool made = rock.has("uplift");  // the crust has made the big shape and its rock
  if (made) f["rock"].resize(all), f["solid"].resize(all);
  for (const char* k : {"hardness", "stack", "buried", "rock", "ground_before_rivers"}) if (made) { auto v = rock.field(k); f[k].resize(all); for (size_t i = 0; i < all; i++) { const Cell c = g.cell(at[i]); f[k][i] = v[size_t(rock.grid.index({c.face, c.x >> less, c.y >> less}))]; } }
  if (made) for (size_t i = 0; i < all; i++) { f["solid"][i] = f["rock"][i] == 1 || f["rock"][i] == 11; if (f["keep"][i] == 0) f["ground"][i] = f["ground_before_rivers"][i]; }
  const std::vector<float> old = f["ground"]; printf("land and climate read: %.0f s\n", omp_get_wtime() - begun), fflush(stdout);
  if (argc > 9) {  // goes on from that coarser level
    World wide(argv[1], PELAGOS, atoi(argv[9])); const int up = g.level - wide.grid.level; const int64_t half = side >> up; const char* const from[] = {"ground", "loose", "shift_e", "shift_n"}; const char* const to[] = {"start", "start_loose", "start_shift_e", "start_shift_n"};
    for (int k = 0; k < 4; k++) { const auto v = wide.field(from[k]); auto& z = f[to[k]]; z.resize(size_t(half * half)); for (int64_t i = 0; i < half * half; i++) z[size_t(i)] = v[size_t(wide.grid.index(wrap(wide.grid.n, {corner.face, (corner.x >> up) + i % half, (corner.y >> up) + i / half})))]; }
    const auto& z = f["start"]; for (size_t i = 0; i < all; i++) if (f["keep"][i] > 0 && free[i] > 0) f["ground"][i] = z[size_t((int64_t(i) / side >> up) * half + (int64_t(i) % side >> up))];
  }
  ValleyRules rules; rules.gravity = 9.80665, rules.push = 1.25e-3, rules.years = (argc > 8 ? atof(argv[8]) : 3) * 1e6, rules.widest = std::max(2 * cell, 7600.0), rules.smooth = made ? 0 : 120'000, rules.country = made ? 20'000 : 120'000;
  if (made) rules.beds = {{-1e9, 0.85}, {-4600, 0.4}, {-2000, 0.45}, {-1500, 0.3}, {0, 1.0}, {420, 0.06}, {1120, 0.7}, {1770, 0.06}, {2030, 0.5}, {2410, 0.06}, {2560, 0.7}, {2770, 0.06}, {3110, 0.5}, {3370, 0.06}, {3560, 0.5}, {4080, 0.4}};
  rivers(f, {bits, cell, &g, corner, whole}, rules);
  auto& ground = f["ground"]; const auto &water = f["water"], &flow = f["discharge"], &receiver = f["receiver"], &runoff = f["runoff"]; double area = 0, before = 0, after = 0, moved = 0, top = 0, rain = 0, wet = 0, to_sea = 0, to_kept = 0, to_basin = 0; size_t basins = 0;
  for (size_t i = 0; i < all; i++) {
    const double a = g.area(at[i]); const uint32_t r = std::bit_cast<uint32_t>(receiver[i]); const bool land = old[i] > 0 || ground[i] > 0; if (!land || (f["keep"][i] > 0 && free[i] == 0 && old[i] <= 0)) continue;
    const double now = old[i] + (ground[i] - old[i]) * free[i]; area += a, before += a * old[i], after += a * now, moved += a * std::fabs(now - old[i]), top = std::max(top, now), wet += a * (ground[i] > 0 && water[i] > 0.5);
    if (f["keep"][i] > 0) continue;
    if (ground[i] > 0) rain += a * runoff[i]; const double q = flow[i] * 31'557'600.0;
    if (r == i) { if (ground[i] > 0) to_basin += q, basins += q > 1e6; } else if (ground[r] <= 0) to_sea += q; else if (f["keep"][r] > 0) to_kept += q;
  }
  printf("land %.3f million km2, mean height %.0f m before and %.0f m now, highest %.0f m, changed by %.0f m on average, lakes and rivers %.1f%%\n", area / 1e12, before / area, after / area, top, moved / area, 100 * wet / area);
  { std::vector<uint32_t> down(all), end(all); for (size_t i = 0; i < all; i++) down[i] = std::bit_cast<uint32_t>(receiver[i]), end[i] = down[i]; for (int k = 0; k < 24; k++) { std::vector<uint32_t> next(all); for (size_t i = 0; i < all; i++) next[i] = end[end[i]]; end.swap(next); }  // where the water of each cell ends
    std::vector<double> size(all); double inward = 0, streams = 0, dry_streams = 0, dry = 0; for (size_t i = 0; i < all; i++) if (ground[i] > 0 && f["keep"][i] == 0) { const double a = g.area(at[i]); if (ground[end[i]] > 0 && f["keep"][end[i]] == 0) size[end[i]] += a, inward += a; const bool arid = runoff[i] < 0.03, stream = flow[i] > 1; (arid ? dry_streams : streams) += stream * std::sqrt(a), dry += arid * a; }
    size_t large = 0; for (double a : size) large += a > 2e9; printf("drains inward: %.1f%% of the land, %zu basins over 50 km. Rivers with more than 1 m3/s: %.1f km in 1000 km2 where it is dry, %.1f elsewhere\n", 100 * inward / area, large, dry_streams / std::max(dry, 1.0) * 1e6, streams / std::max(area - dry, 1.0) * 1e6); }
  { double salt = 0, clay = 0; for (size_t i = 0; i < all; i++) if (ground[i] > 0) salt += g.area(at[i]) * f["sulphur"][i], clay += g.area(at[i]) * (f["grain"][i] == -9 && water[i] == 0); printf("salt %.0f km2, old lake beds %.0f km2\n", salt / 1e6, clay / 1e6); }
  printf("water: %.0f km3 a year run off the land. Reaches the sea %.1f%%, places %.1f%%, ends in %zu closed basins %.1f%%\n", rain / 1e9, 100 * to_sea / rain, 100 * to_kept / rain, basins, 100 * to_basin / rain);
  f["ground_before_rivers"] = old; for (size_t i = 0; i < all; i++) ground[i] = float(old[i] + (ground[i] - old[i]) * free[i]);
  auto& to = f["drains_to"]; to.resize(all); for (size_t i = 0; i < all; i++) { const uint32_t r = std::bit_cast<uint32_t>(receiver[i]); int d = 0; if (whole) while (d < 8 && uint32_t(g.neighbour(int64_t(i), d)) != r) d++; else while (d < 8 && i + size_t(Grid::DY[d] * side + Grid::DX[d]) != size_t(r)) d++; to[i] = float(d); }
  const char* const names[] = {"ground_before_rivers", "ground", "water", "flow_e", "flow_n", "catchment", "wetness", "loose", "grain", "roundness", "sorting", "sediment", "discharge", "river_height", "drains_to", "shift_e", "shift_n", "thirst", "runoff", "sulphur"};
  for (const char* name : names) { const auto& v = f[name]; for (size_t i = 0; i < all; i++) if (!std::isfinite(v[i])) return fprintf(stderr, "%s is not a number at %zu, %zu. Nothing is written\n", name, i % size_t(side), i / size_t(side)), 1; }
  for (const char* name : names) { auto o = w.field(name); const auto& v = f[name]; for (size_t i = 0; i < all; i++) if (whole || !((int64_t(i) % side + corner.x < 0 || int64_t(i) % side + corner.x >= g.n) && (int64_t(i) / side + corner.y < 0 || int64_t(i) / side + corner.y >= g.n))) o[size_t(at[i])] = v[i]; }
  printf("done: %.0f s\n", omp_get_wtime() - begun);
}
