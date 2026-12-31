// What of the rain runs off in a year, from the twelve months of a place.
#pragma once
#include "snow_year.hpp"
namespace cw {
// Budyko's curve in the form of Fu (Zhang and others 2004): of what the ground could take, in shares of the water that is there, the part that it does take.
inline double takes(double could, double bend) { const double w = 1 / (1 - bend); return 1 + could - std::pow(1 + std::pow(could, w), 1 / w); }
// mm a year. snow: of snow_year(). warmth: C. lifts: mm that the sun could lift in each month from open water. year: days.
// Each month the ground takes in rain and melted snow, plants and sun take from its store, and what is left runs off (the balance of Zhang and others 2008). Three things make cold land run:
// frozen ground takes in no water, where it never thaws only the metres that thaw in summer hold any (Stefan), and plants in cold air give off little (Jarvis 1976).
// The five numbers are fitted to the measured runoff of the Earth, check/runs_off.py.
inline double runs_off(const SnowYear& snow, const double* warmth, const double* lifts, double year) {
  constexpr double SOAKS = 0.45, DRINKS = 0.7, STORE = 300, COLD = 0.4, WARMER = 0.04;  // bends of the two curves; mm of water that 2 m of ground hold; share that plants lift at 0 C, more for each degree
  double off = 0, mean = 0, thaw = 0; for (int m = 0; m < 12; m++) mean += warmth[m] / 12, thaw += std::max(0.0, warmth[m]) * year / 12;
  const double store = STORE * (1 - 0.5 * std::erfc((mean + 3) / 3) * (1 - std::min(1.0, 0.02 * std::sqrt(thaw)))); double held = store / 2, room[12], pull[12];
  for (int m = 0; m < 12; m++) room[m] = 1 - 0.5 * std::erfc((warmth[m] - 1) / 4), pull[m] = std::max(0.01, lifts[m] * std::clamp(COLD + WARMER * warmth[m], 0.1, 1.5) * (1 - snow.share[m]));
  for (int turn = 0; turn < 4; turn++) {
    const double before = held; off = snow.kept;  // what no summer melts leaves as ice, and melts further down
    for (int m = 0; m < 12; m++) {
      const double wet = std::max(1e-6, snow.water[m]), in = wet * takes(((store - held) * room[m] + pull[m]) / wet, SOAKS), have = in + held, keeps = have * takes((pull[m] + store) / have, DRINKS);
      held = std::max(0.0, keeps - have * takes(pull[m] / have, DRINKS)); off += wet - in + have - keeps;
    }
    if (std::fabs(held - before) < 0.5) break;
  }
  return off;
}
}  // namespace cw
