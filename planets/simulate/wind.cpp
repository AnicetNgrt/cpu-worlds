#include "wind.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <array>
#include <vector>
namespace cw {
namespace {
constexpr double FULL = 2;      // m of sand, mean of a cell, at which sand covers it all
constexpr double HARD = 2;      // hard ground throws grains back, so thin sand travels faster (Bagnold 1941): sand gathers on sand
constexpr double WALL = 0.015;  // rise of the land, as a mean over some 100 km, that halves what gets up. Dunes climb single hills and valley sides; wide mountains stop them
constexpr int TURNS = 5;        // the winds of ice ages and of warm times differ: over the long time below they swing this often to either side of today's
constexpr double SWING = 0.5;   // radians, how far. It spreads the sand sideways, so that a sand sea thins out over many cells
constexpr double WASH = 3e-5;   // m3 of sand that a m3 of river water takes along: 80 g
// The share of loose ground that is sand, 0.1 to 1 mm, by its middle grain (log2 mm) and how well one size was sorted out.
double sand_share(double grain, double sorting) {
  const double spread = 0.7 + 3.3 * (1 - sorting); const auto finer = [&](double than) { return 0.5 * std::erfc((grain - than) / (spread * std::sqrt(2.0))); };
  return finer(0) - finer(-3.32);
}
// Sand that lasts is quartz: granite, gneiss, schist, sandstone, conglomerate and quartzite give it; what other rock gives soon wears to dust.
double lasting(int rock) { return rock == 0 || rock == 1 || rock == 3 || rock == 4 || rock == 6 || rock == 9 || rock == 10 ? 1 : 0.3; }
// The ground without what is narrower than about 100 km, by way of the globe with cells of 60 km.
std::vector<float> broad(const Grid& g, std::span<const float> fine) {
  std::vector<float> z(fine.begin(), fine.end()), t;
  const auto even = [&](int level) { const Grid at(g.planet, level); t.resize(z.size());
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < at.cells; i++) t[size_t(i)] = (z[size_t(i)] + z[size_t(at.neighbour(i, 0))] + z[size_t(at.neighbour(i, 2))] + z[size_t(at.neighbour(i, 4))] + z[size_t(at.neighbour(i, 6))]) / 5;
    z.swap(t); };
  for (int level = g.level; level > 0; level--) { const Grid at(g.planet, level - 1); t.resize(size_t(at.cells));
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < at.cells; i++) { const Cell c = at.cell(i); const size_t o = size_t((c.face * 2 * at.n + 2 * c.y) * 2 * at.n + 2 * c.x), row = size_t(2 * at.n); t[size_t(i)] = (z[o] + z[o + 1] + z[o + row] + z[o + row + 1]) / 4; }
    z.swap(t); }
  even(0); even(0);
  for (int level = 1; level <= g.level; level++) { const Grid at(g.planet, level); t.resize(size_t(at.cells));
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < at.cells; i++) { const Cell c = at.cell(i); t[size_t(i)] = z[size_t((c.face * (at.n / 2) + c.y / 2) * (at.n / 2) + c.x / 2)]; }
    z.swap(t); even(level); }
  return z;
}
}  // namespace

void wind(World& w, const WindRules& r) {
  for (const char* name : {"ground", "water", "loose", "warmth", "sunlight", "rain", "discharge", "wind_e_12"}) if (!w.has(name)) throw std::runtime_error(std::string("wind needs ") + name);
  const Grid& g = w.grid; const int64_t N = g.cells; const WindTable table(r);
  auto ground = w.field("ground"), water = w.field("water"), loose = w.field("loose"), warmth = w.field("warmth"), sunlight = w.field("sunlight"), rain = w.field("rain"), discharge = w.field("discharge");
  const std::span<float> free = w.has("free") ? w.field("free") : std::span<float>();  // how far laws may change the ground: 0 at a place
  auto sand = w.field("sand"), drift = w.field("drift"), de = w.field("drift_e"), dn = w.field("drift_n");
  std::span<float> season[SEASONS][3]; for (int k = 0; k < SEASONS; k++) for (int c = 0; c < 3; c++) season[k][c] = w.field((c == 0 ? "drift_" : c == 1 ? "drift_e_" : "drift_n_") + std::to_string(k + 1));
  std::span<float> ice, cover, rock; if (w.has("ice")) ice = w.field("ice"); if (w.has("cover")) cover = w.field("cover"); if (w.has("rock")) rock = w.field("rock");
  auto grain = w.field("grain"), sorting = w.field("sorting"), round = w.field("roundness"), cause = w.field("cause"), cause2 = w.field("cause2"), share = w.field("cause_share");
  std::vector<std::span<float>> we, wn; for (int m = 1; m <= 12; m++) we.push_back(w.field("wind_e_" + std::to_string(m))), wn.push_back(w.field("wind_n_" + std::to_string(m)));

  const auto wet = [&](int64_t i) { return water[size_t(i)] > 0.5f || (water[size_t(i)] > 0 && ground[size_t(i)] <= 0); };  // also the shallow sea in the mouth of a river
  const bool sea = std::any_of(water.begin(), water.end(), [](float d) { return d > 0.5f; });

  // 1. What the wind of each month could carry here, and how much of the ground lies open to it.
#pragma omp parallel for schedule(static)
  for (int64_t i = 0; i < N; i++) {
    double part[SEASONS][3] = {}, time = 0; sand[i] = 0;
    if (!(wet(i) || (!ice.empty() && ice[i] > 1))) {
      double thin = std::exp(-std::max(0.f, ground[i]) * r.sand.gravity / (r.gas * warmth[i])) * r.sand.air / WindTable::AIR, push = std::sqrt(thin);  // thin air pushes less: only wind speed times the root of density counts
      for (int m = 0; m < 12; m++) {
        double x = we[size_t(m)][i], y = wn[size_t(m)][i], u = std::hypot(x, y), a = std::atan2(y, x), q = WindTable::at(table.one, u * push); double* p = part[(m + 1) % 12 * SEASONS / 12];  // the season of the longest days is in the middle of one part
        p[0] += WindTable::at(table.all, u * push); p[1] += q * std::cos(a); p[2] += q * std::sin(a); time += WindTable::at(table.time, u * push) / 12;
      }
      double thirst = std::max(1.0, sunlight[i] / 0.55 * WindTable::YEAR / 2.45e6 * std::max(0.0, warmth[i] - 268.15) / 100);  // mm/year that air and sun could dry (Oudin 2005; 0.55 of sunlight reaches the ground)
      double moves = 100 * time * thirst / std::max(1.f, rain[i]), t = std::clamp((moves - 50) / 150, 0.0, 1.0), open = t * t * (3 - 2 * t);  // Lancaster 1988: over 200 all sand is free, then plants take the lower ground, under 100 the slopes, under 50 the crests
      if (!cover.empty()) open *= past_plants(cover[i]);
      for (auto& p : part) for (double& q : p) q *= open / (12 * push);
    }
    drift[i] = de[i] = dn[i] = 0; for (int k = 0; k < SEASONS; k++) { for (int c = 0; c < 3; c++) season[k][c][i] = float(part[k][c]); drift[i] += float(part[k][0]); de[i] += float(part[k][1]); dn[i] += float(part[k][2]); }
  }

  // What moves the sand of a whole land: a strip of bushes along a dry river is buried in time, a wide steppe is not. Over seas and ice no mean is taken.
  std::vector<float> solid(static_cast<size_t>(N)); for (int64_t i = 0; i < N; i++) solid[size_t(i)] = wet(i) || (!ice.empty() && ice[i] > 1) ? 0 : 1;
  const std::vector<float> share_of_land = broad(g, solid); std::vector<float> goes = broad(g, drift), goes_e = broad(g, de), goes_n = broad(g, dn);
#pragma omp parallel for schedule(static)
  for (int64_t i = 0; i < N; i++) { const float k = solid[size_t(i)] > 0 ? 1 / std::max(share_of_land[size_t(i)], 0.05f) : 0; goes[size_t(i)] *= k; const float moves = goes[size_t(i)] < 0.1f ? 0 : k; goes[size_t(i)] *= moves > 0; goes_e[size_t(i)] *= moves; goes_n[size_t(i)] *= moves; }

  // 2. The cells that matter: those with moving sand, and their neighbours, which may catch it.
  std::vector<int32_t> place(size_t(N), -1); std::vector<int64_t> cells;
  for (int64_t i = 0; i < N; i++) { bool near = goes[size_t(i)] > 0; for (int k = 0; k < 8 && !near; k += 2) near = goes[size_t(g.neighbour(i, k))] > 0; if (near) place[size_t(i)] = int32_t(cells.size()), cells.push_back(i); }
  const size_t size = cells.size(); const int64_t A = int64_t(size); std::vector<double> depth(size), stock(size), lifted(size), area(size); std::vector<std::array<float, 3>> speed(size * 4); std::vector<float> wash(size), out(size * 4); std::vector<float> wall(size * 4); std::vector<int32_t> beyond(size * 4), from(size * 4, -1);  // from: which outflow comes in on this side
#pragma omp parallel for schedule(static)
  for (int64_t a = 0; a < A; a++) {
    int64_t i = cells[size_t(a)]; V3 d = g.middle(i), east = Grid::east(d), north = Grid::north(d); area[size_t(a)] = g.area(i);
    const Cell at = g.cell(i); const auto corner = [&](int k) { return direction(at.face, 2.0 * double(at.x + (k % 4 == 0 || k % 4 == 1)) / double(g.n) - 1, 2.0 * double(at.y + (k % 4 == 1 || k % 4 == 2)) / double(g.n) - 1); };  // from the lower one on the side of x, round the cell
    for (int k = 0; k < 4; k++) {
      const V3 one = corner(k), two = corner(k + 1), out = cross(two - one, unit(one + two));  // square to the wall between the two cells and as long as it: the same wall for both, also where the grid bends at the edge of a face, so sand that blows straight on piles up nowhere
      int64_t j = g.neighbour(i, 2 * k); double run = length(g.middle(j) - d), x = goes_e[size_t(i)], y = goes_n[size_t(i)], along = dot(east * x + north * y, out), aside = dot(north * x - east * y, out);
      wall[size_t(4 * a + k)] = float(1 / (run * g.radius * WALL)); beyond[size_t(4 * a + k)] = place[size_t(j)]; if (int32_t p = place[size_t(j)]; p >= 0) for (int q = 0; q < 4; q++) if (g.neighbour(j, 2 * q) == i) from[size_t(4 * a + k)] = 4 * p + q;
      for (int t = 0; t < 3; t++) speed[size_t(4 * a + k)][size_t(t)] = float(std::max(0.0, along * std::cos((t - 1) * SWING) + aside * std::sin((t - 1) * SWING)) * g.radius / area[size_t(a)]);
    }
    const double dry = sea ? std::max(0.0, ground[i] - 1.0) : 1e9;  // the ground water of a coast stands at the sea, and wet sand does not blow
    stock[size_t(a)] = wet(i) ? 0 : sand_share(grain[i], sorting[i]) * lasting(rock.empty() ? 0 : int(rock[i])) * std::min({double(loose[i]), r.reach, dry}); wash[size_t(a)] = float(wet(i) ? 0 : discharge[i] * WindTable::YEAR * WASH / area[size_t(a)]);
  }

  // 3. A long time of wind. What leaves one cell enters the next; seas, lakes and rivers keep what falls in.
  const std::vector<float> land_shape = broad(g, ground); constexpr int STEPS = 1000; const double years = r.years / STEPS, opens = 1 - std::exp(-10.0 / STEPS); double in_water = 0, in_rivers = 0, given = 0;
  std::vector<float> pile(size), round_it(size);  // height won or lost so far; depth, the mean with the four neighbours: sand gathers in seas, not in single cells
  for (int s = 0; s < STEPS; s++) {
#pragma omp parallel for schedule(static)
    for (int64_t a = 0; a < A; a++) { const size_t c = size_t(a); pile[c] = float(depth[c] - lifted[c]); double all = depth[c]; for (size_t k = 0; k < 4; k++) if (int32_t b = beyond[4 * c + k]; b >= 0) all += depth[size_t(b)]; round_it[c] = float(all / 5); }
    const double phase = 2 * M_PI * TURNS * (s + 0.5) / STEPS, turn = std::sin(phase); const size_t blows = turn < -0.5 ? 0 : turn > 0.5 ? 2 : 1;
#pragma omp parallel for schedule(static) reduction(+ : in_rivers, given)
    for (int64_t a = 0; a < A; a++) {
      size_t c = size_t(a); double fresh = drift[cells[c]] > 0 ? stock[c] * opens : 0; stock[c] -= fresh; lifted[c] += fresh; given += fresh * area[c]; depth[c] += fresh;
      double lost = depth[c] * (1 - std::exp(-wash[c] * years / std::max(depth[c], FULL))); depth[c] -= lost; in_rivers += lost * area[c];
      double v[4]; for (size_t k = 0; k < 4; k++) { int32_t b = beyond[4 * c + k]; double up = b < 0 || speed[4 * c + k][blows] == 0 ? 0 : std::max(0.f, land_shape[size_t(cells[size_t(b)])] + pile[size_t(b)] - land_shape[size_t(cells[c])] - pile[c]) * wall[4 * c + k]; v[k] = speed[4 * c + k][blows] / (1 + up * up); }  // sand can bury a wall
      double f = std::min(1.0, round_it[c] / FULL), all = v[0] + v[1] + v[2] + v[3], go = all * years * (1 + HARD * (1 - f)) / std::max(depth[c], FULL);  // share of the sand that wants to leave
      double leaves = go > 0 ? depth[c] * (1 - std::exp(-go)) : 0; for (size_t k = 0; k < 4; k++) out[4 * c + k] = leaves > 0 ? float(leaves * v[k] / all * area[c]) : 0;  // it cannot leave faster than it is there
    }
#pragma omp parallel for schedule(static) reduction(+ : in_water)
    for (int64_t a = 0; a < A; a++) {
      size_t c = size_t(a); double all = 0; for (size_t k = 0; k < 4; k++) { all -= out[4 * c + k]; if (from[4 * c + k] >= 0) all += out[size_t(from[4 * c + k])]; }
      if (wet(cells[c])) in_water += all, depth[c] = 0; else depth[c] = std::max(0.0, depth[c] + all / area[c]);
    }
  }

  // 4. Written down. Bare ground that lost its sand keeps the stones.
  double lies = 0, seas = 0, open = 0, land = 0, deep = 0;
#pragma omp parallel for schedule(static) reduction(+ : lies, seas, open, deep)
  for (int64_t a = 0; a < A; a++) {
    size_t c = size_t(a); int64_t i = cells[c]; if (wet(i)) continue;
    float s = float(depth[c]), gone = float(lifted[c]), f = std::min(1.f, s / float(FULL)); sand[i] = s; const float grows = (s - gone) * (free.empty() ? 1 : free[i]); ground[i] += grows; loose[i] = std::max(0.f, loose[i] + grows); lies += s * area[c]; if (drift[i] > 0) open += area[c]; if (s > 5) seas += area[c], deep += s * area[c];
    grain[i] += f * (float(std::log2(1000 * r.sand.grain)) - grain[i]); sorting[i] += f * (0.9f - sorting[i]); round[i] += f * (0.8f - round[i]);
    float made = s > 1 ? 13 : gone > 0.5f && drift[i] > 0 ? 14 : 0; if (made > 0 && cause[i] != made) cause2[i] = cause[i], cause[i] = made, share[i] = 0.6f;
    if (made == 14) grain[i] = std::max(grain[i], 3.f);
  }
#pragma omp parallel for schedule(static) reduction(+ : land)
  for (int64_t i = 0; i < N; i++) if (!wet(i)) land += g.area(i);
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
