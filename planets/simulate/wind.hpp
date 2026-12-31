// Sand of a whole planet: the wind lifts it from dry river plains, lake floors and shores, carries it, and leaves it where the wind
// weakens, where plants or water stop it, or in front of mountains. The rules: rules/pelagos.md, "Wind and sand".
#pragma once
#include <algorithm>
#include <cmath>
#include "../refine/sand.hpp"
#include "../state/world.hpp"
namespace cw {
struct WindRules {
  Sand sand = planet_sand(PELAGOS);
  double gas = 287;        // J/kg/K
  double gusts = 2.6;      // m/s, how much each part of the wind changes from day to day
  double rough = 0.002;    // m, roughness of dry open ground: sets how much of the wind reaches the sand
  double reach = 60;       // m of it that floods turn over and lay open to the wind in the time below: 0.6 mm a year
  double years = 1e5;      // dry years since the deserts took their present place; in wet times plants hold the sand
};
// What a wind with this mean speed carries once the weather is added: a round Gaussian cloud of winds about the mean.
struct WindTable {
  static constexpr double YEAR = 3.156e7, TAU = 6.283185307179586, AIR = 1.2;  // s; kg/m3, density it is made for
  static constexpr int N = 256; static constexpr double TOP = 32; double all[N + 1], one[N + 1], time[N + 1];
  explicit WindTable(const WindRules& r) {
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
// The share of the wind's work that plants leave: from 5 % of the ground covered they slow the sand, from 25 % it lies still (field sites stop near 14 to 20 %).
inline double past_plants(double cover) { const double t = std::clamp((cover - 0.05) / 0.2, 0.0, 1.0); return 1 - t * t * (3 - 2 * t); }
// In, after rivers and climate: ground, water, loose, warmth, sunlight, rain, discharge, the wind of twelve months; ice and cover when they are there.
// Out: sand; changes ground, loose, grain, sorting, roundness, cause, cause2, cause_share. For the dunes: drift, m2 of sand that the wind can
// carry in a year, whatever its direction; drift_e and drift_n, what is left when all directions are added up; the same for four seasons, drift_1 ...
inline constexpr int SEASONS = 4;
void wind(World& world, const WindRules& rules);
}  // namespace cw
