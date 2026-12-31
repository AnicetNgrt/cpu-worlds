#include "wind.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
namespace cw {
namespace {
constexpr double YEAR = 3.156e7, TAU = 6.283185307179586;
constexpr double FULL = 2;      // m of sand, mean of a cell, at which sand covers it all
constexpr double HARD = 2;      // hard ground throws grains back, so thin sand travels faster (Bagnold 1941): sand gathers on sand
constexpr double WALL = 0.015;  // rise of a whole cell that halves what gets up
constexpr double WASH = 3e-4;   // m3 of sand that a m3 of river water takes along
constexpr double AIR = 1.2;     // kg/m3, density the table is made for

// What a wind with this mean speed carries once the weather is added: a round Gaussian cloud of winds about the mean.
struct Table {
  static constexpr int N = 256; static constexpr double TOP = 32; double all[N + 1], one[N + 1], time[N + 1];
  Table(const WindRules& r) {
    Sand s = r.sand; s.air = AIR; const double drag = 0.4 / std::log(10 / r.rough);
    for (int i = 0; i <= N; i++) {
      double mean = TOP * i / N; all[i] = one[i] = time[i] = 0;
      for (double u = 0.25; u < TOP + 4 * r.gusts; u += 0.5) { double q = s.flux(u * drag) * YEAR; if (q <= 0) continue;
        for (int k = 0; k < 64; k++) { double a = TAU * k / 64, x = u * std::cos(a) - mean, y = u * std::sin(a), p = std::exp(-(x * x + y * y) / (2 * r.gusts * r.gusts)) / (TAU * r.gusts * r.gusts) * u * 0.5 * TAU / 64;
          all[i] += p * q; one[i] += p * q * std::cos(a); time[i] += p; } }
    }
  }
  static double at(const double* t, double u) { double f = std::min(u / TOP, 0.9999) * N; int i = int(f); return t[i] + (f - i) * (t[i + 1] - t[i]); }
};
}  // namespace

void wind(World& w, const WindRules& r) {
  for (const char* name : {"ground", "water", "loose", "warmth", "sunlight", "rain", "discharge", "wind_e_12"}) if (!w.has(name)) throw std::runtime_error(std::string("wind needs ") + name);
  const Grid& g = w.grid; const int64_t N = g.cells; const Table table(r);
  auto ground = w.field("ground"), water = w.field("water"), loose = w.field("loose"), warmth = w.field("warmth"), sunlight = w.field("sunlight"), rain = w.field("rain"), discharge = w.field("discharge");
  auto sand = w.field("sand"), drift = w.field("drift"), de = w.field("drift_e"), dn = w.field("drift_n");
  std::span<float> season[SEASONS][3]; for (int k = 0; k < SEASONS; k++) for (int c = 0; c < 3; c++) season[k][c] = w.field((c == 0 ? "drift_" : c == 1 ? "drift_e_" : "drift_n_") + std::to_string(k + 1));
  std::span<float> ice, cover; if (w.has("ice")) ice = w.field("ice"); if (w.has("cover")) cover = w.field("cover");
  std::vector<std::span<float>> we, wn; for (int m = 1; m <= 12; m++) we.push_back(w.field("wind_e_" + std::to_string(m))), wn.push_back(w.field("wind_n_" + std::to_string(m)));

  // 1. What the wind of each month could carry here, and how much of the ground lies open to it.
#pragma omp parallel for schedule(static)
  for (int64_t i = 0; i < N; i++) {
    double part[SEASONS][3] = {}, time = 0; sand[i] = 0;
    if (!(water[i] > 0.5 || (!ice.empty() && ice[i] > 1))) {
      double thin = std::exp(-std::max(0.f, ground[i]) * r.sand.gravity / (r.gas * warmth[i])) * r.sand.air / AIR, push = std::sqrt(thin);  // thin air pushes less: only wind speed times the root of density counts
      for (int m = 0; m < 12; m++) {
        double x = we[size_t(m)][i], y = wn[size_t(m)][i], u = std::hypot(x, y), a = std::atan2(y, x), q = Table::at(table.one, u * push); double* p = part[(m + 1) % 12 * SEASONS / 12];  // the season of the longest days is in the middle of one part
        p[0] += Table::at(table.all, u * push); p[1] += q * std::cos(a); p[2] += q * std::sin(a); time += Table::at(table.time, u * push) / 12;
      }
      double thirst = std::max(1.0, sunlight[i] / 0.55 * YEAR / 2.45e6 * std::max(0.0, warmth[i] - 268.15) / 100);  // mm/year that air and sun could dry (Oudin 2005; 0.55 of sunlight reaches the ground)
      double moves = 100 * time * thirst / std::max(1.f, rain[i]), open = std::clamp((moves - 100) / 100, 0.0, 1.0);  // Lancaster 1988: over 200 all sand is free, from 200 to 100 plants take the lower ground, then the crests
      if (!cover.empty()) open *= std::clamp(1 - cover[i] / 0.2, 0.0, 1.0);
      for (auto& p : part) for (double& q : p) q *= open / (12 * push);
    }
    drift[i] = de[i] = dn[i] = 0; for (int k = 0; k < SEASONS; k++) { for (int c = 0; c < 3; c++) season[k][c][i] = float(part[k][c]); drift[i] += float(part[k][0]); de[i] += float(part[k][1]); dn[i] += float(part[k][2]); }
  }

  // 2. The cells that matter: those with moving sand, and their neighbours, which may catch it.
  std::vector<int32_t> place(size_t(N), -1); std::vector<int64_t> cells;
  for (int64_t i = 0; i < N; i++) { bool near = drift[i] > 0; for (int k = 0; k < 8 && !near; k += 2) near = drift[g.neighbour(i, k)] > 0; if (near) place[size_t(i)] = int32_t(cells.size()), cells.push_back(i); }
  const size_t size = cells.size(); const int64_t A = int64_t(size); std::vector<double> depth(size), stock(size), lifted(size), area(size); std::vector<float> speed(size * 4), wash(size), out(size * 4); std::vector<float> wall(size * 4); std::vector<int32_t> beyond(size * 4), from(size * 4, -1);  // from: which outflow comes in on this side
#pragma omp parallel for schedule(static)
  for (int64_t a = 0; a < A; a++) {
    int64_t i = cells[size_t(a)]; V3 d = g.middle(i), east = Grid::east(d), north = Grid::north(d); area[size_t(a)] = g.area(i);
    const Cell at = g.cell(i); const auto corner = [&](int k) { return direction(at.face, 2.0 * double(at.x + (k % 4 == 0 || k % 4 == 1)) / double(g.n) - 1, 2.0 * double(at.y + (k % 4 == 1 || k % 4 == 2)) / double(g.n) - 1); };  // from the lower one on the side of x, round the cell
    for (int k = 0; k < 4; k++) {
      const V3 one = corner(k), two = corner(k + 1), out = cross(two - one, unit(one + two));  // square to the wall between the two cells and as long as it: the same wall for both, also where the grid bends at the edge of a face, so sand that blows straight on piles up nowhere
      int64_t j = g.neighbour(i, 2 * k); double run = length(g.middle(j) - d), v = std::max(0.0, dot(east * de[i] + north * dn[i], out)) * g.radius / area[size_t(a)];
      wall[size_t(4 * a + k)] = float(1 / (run * g.radius * WALL)); beyond[size_t(4 * a + k)] = place[size_t(j)]; if (int32_t p = place[size_t(j)]; p >= 0) for (int q = 0; q < 4; q++) if (g.neighbour(j, 2 * q) == i) from[size_t(4 * a + k)] = 4 * p + q;
      speed[size_t(4 * a + k)] = float(v);
    }
    bool wet = water[i] > 0.5;
    stock[size_t(a)] = wet ? 0 : r.sandy * std::min(double(loose[i]), r.reach); wash[size_t(a)] = float(wet ? 0 : discharge[i] * YEAR * WASH / area[size_t(a)]);
  }

  // 3. A long time of wind. What leaves one cell enters the next; seas, lakes and rivers keep what falls in.
  constexpr int STEPS = 1000; const double years = r.years / STEPS, opens = 1 - std::exp(-10.0 / STEPS); double in_water = 0, in_rivers = 0, given = 0;
  std::vector<float> pile(size);  // height won or lost so far
  for (int s = 0; s < STEPS; s++) {
#pragma omp parallel for schedule(static)
    for (int64_t a = 0; a < A; a++) pile[size_t(a)] = float(depth[size_t(a)] - lifted[size_t(a)]);
#pragma omp parallel for schedule(static) reduction(+ : in_rivers, given)
    for (int64_t a = 0; a < A; a++) {
      size_t c = size_t(a); double fresh = drift[cells[c]] > 0 ? stock[c] * opens : 0; stock[c] -= fresh; lifted[c] += fresh; given += fresh * area[c]; depth[c] += fresh;
      double lost = depth[c] * (1 - std::exp(-wash[c] * years / std::max(depth[c], FULL))); depth[c] -= lost; in_rivers += lost * area[c];
      double v[4]; for (size_t k = 0; k < 4; k++) { int32_t b = beyond[4 * c + k]; double up = b < 0 || speed[4 * c + k] == 0 ? 0 : std::max(0.f, ground[cells[size_t(b)]] + pile[size_t(b)] - ground[cells[c]] - pile[c]) * wall[4 * c + k]; v[k] = speed[4 * c + k] / (1 + up * up); }  // sand can bury a wall
      double f = std::min(1.0, depth[c] / FULL), all = v[0] + v[1] + v[2] + v[3], go = all * years * (1 + HARD * (1 - f)) / std::max(depth[c], FULL);  // share of the sand that wants to leave
      double leaves = go > 0 ? depth[c] * (1 - std::exp(-go)) : 0; for (size_t k = 0; k < 4; k++) out[4 * c + k] = leaves > 0 ? float(leaves * v[k] / all * area[c]) : 0;  // it cannot leave faster than it is there
    }
#pragma omp parallel for schedule(static) reduction(+ : in_water)
    for (int64_t a = 0; a < A; a++) {
      size_t c = size_t(a); double all = 0; for (size_t k = 0; k < 4; k++) { all -= out[4 * c + k]; if (from[4 * c + k] >= 0) all += out[size_t(from[4 * c + k])]; }
      if (water[cells[c]] > 0.5) in_water += all, depth[c] = 0; else depth[c] = std::max(0.0, depth[c] + all / area[c]);
    }
  }

  // 4. Written down. Bare ground that lost its sand keeps the stones.
  auto grain = w.field("grain"), sorting = w.field("sorting"), round = w.field("roundness"), cause = w.field("cause"), cause2 = w.field("cause2"), share = w.field("cause_share");
  double lies = 0, seas = 0, open = 0, land = 0, deep = 0;
#pragma omp parallel for schedule(static) reduction(+ : lies, seas, open, deep)
  for (int64_t a = 0; a < A; a++) {
    size_t c = size_t(a); int64_t i = cells[c]; if (water[i] > 0.5) continue;
    float s = float(depth[c]), gone = float(lifted[c]), f = std::min(1.f, s / float(FULL)); sand[i] = s; ground[i] += s - gone; loose[i] = std::max(0.f, loose[i] + s - gone); lies += s * area[c]; if (drift[i] > 0) open += area[c]; if (s > 5) seas += area[c], deep += s * area[c];
    grain[i] += f * (float(std::log2(1000 * r.sand.grain)) - grain[i]); sorting[i] += f * (0.9f - sorting[i]); round[i] += f * (0.8f - round[i]);
    float made = s > 1 ? 13 : gone > 0.5f && drift[i] > 0 ? 14 : 0; if (made > 0 && cause[i] != made) cause2[i] = cause[i], cause[i] = made, share[i] = 0.6f;
    if (made == 14) grain[i] = std::max(grain[i], 3.f);
  }
#pragma omp parallel for schedule(static) reduction(+ : land)
  for (int64_t i = 0; i < N; i++) if (water[i] <= 0.5) land += g.area(i);
  printf("wind: %.1f%% of the land lies open to the wind, up to %.0f m2 of sand a year\n", 100 * open / land, *std::max_element(drift.begin(), drift.end()));
  printf("sand: %.0f km3 lifted = %.0f lying + %.0f in water + %.0f in rivers, off by %.1e of all\n", given / 1e9, lies / 1e9, in_water / 1e9, in_rivers / 1e9, (lies + in_water + in_rivers) / std::max(given, 1.0) - 1);
  printf("sand seas over 5 m: %.1f%% of the land, %.0f m deep on average\n", 100 * seas / land, deep / std::max(seas, 1.0));
}
}  // namespace cw

#ifdef WIND_MAIN
int main(int argc, char** argv) {
  if (argc < 4) return fprintf(stderr, "usage: wind <data> pelagos|earth <level> [years]\n"), 2;
  const bool earth = argv[2] == std::string("earth"); cw::World world(argv[1], earth ? cw::EARTH : cw::PELAGOS, atoi(argv[3])); cw::WindRules rules;
  if (earth) rules.sand = cw::planet_sand(cw::EARTH);
  if (argc > 4) rules.years = atof(argv[4]);
  cw::wind(world, rules);
}
#endif
