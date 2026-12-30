// Sand of a whole planet: the wind lifts it from dry river plains, lake floors and shores, carries it, and leaves it where the wind
// weakens, where plants or water stop it, or in front of mountains. The rules: rules/pelagos.md, "Wind and sand".
#pragma once
#include "../refine/sand.hpp"
#include "../state/world.hpp"
namespace cw {
struct WindRules {
  Sand sand{11.7, 1.4, 2650, 0.00025, 1300, 0.65};  // gravity m/s2, air kg/m3, grain kg/m3, grain m, height of the mixed layer m, resting slope
  double gas = 287;        // J/kg/K
  double gusts = 2.6;      // m/s, how much each part of the wind changes from day to day
  double rough = 0.002;    // m, roughness of dry open ground: sets how much of the wind reaches the sand
  double sandy = 0.25;     // share of river-laid ground that is dune sand
  double reach = 20;       // m of it that floods turn over and lay open to the wind in the time below
  double years = 1e5;      // dry years since the deserts took their present place; in wet times plants hold the sand
};
// In, after rivers and climate: ground, water, loose, warmth, sunlight, rain, discharge, the wind of twelve months; ice and cover when they are there.
// Out: sand; changes ground, loose, grain, sorting, roundness, cause, cause2, cause_share. For the dunes: drift, m2 of sand that the wind can
// carry in a year, whatever its direction; drift_e and drift_n, what is left when all directions are added up; the same for four seasons, drift_1 ...
inline constexpr int SEASONS = 4;
void wind(World& world, const WindRules& rules);
}  // namespace cw
