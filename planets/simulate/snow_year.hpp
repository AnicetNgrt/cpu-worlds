// The snow that lies on level ground through a year, from the warmth and the rain of its twelve months.
#pragma once
#include <algorithm>
#include <cmath>
namespace cw {
struct SnowYear { double lies[12], share[12], kept, water[12]; };  // mm of water in the snow, mean of the month; how much of the ground it covers; mm that no summer melts; mm of rain and melt that reach the ground in the month
// warmth: C, the mean of each month. rain: what falls in each month as a yearly rate, mm. bright: sun against level ground, 1 where nothing stands round it. year: days.
// Single days differ by 4 K round the mean of their month. What falls below 1 C is snow; each degree above 0 melts 2.5 mm a day, more in the sun: with it the measured warmth and rain of the Earth give the snow that is seen there (check/snow_months.py).
// Counted in steps of about five days with the warmth going evenly from one month to the next: a month a little above 0 C on the mean still has snow at one end of it.
inline SnowYear snow_year(const double* warmth, const double* rain, const double* bright, double year) {
  constexpr int STEPS = 6; const double days = year / 12 / STEPS, SPREAD = 4; SnowYear s{}; double snow = 0;
  for (int turn = 0; turn < 3; turn++) {
    const double before = snow; std::fill(s.lies, s.lies + 12, 0.0); std::fill(s.share, s.share + 12, 0.0); std::fill(s.water, s.water + 12, 0.0);
    for (int m = 0; m < 12; m++) for (int k = 0; k < STEPS; k++) {
      const double at = (k + 0.5) / STEPS - 0.5, w = std::fabs(at), t = (1 - w) * warmth[m] + w * warmth[(m + (at < 0 ? 11 : 1)) % 12], u = t / SPREAD;
      const double warmer = SPREAD * (std::exp(-u * u / 2) / std::sqrt(2 * M_PI) + u * 0.5 * std::erfc(-u / M_SQRT2));  // mean of the degrees above 0
      const double was = snow; snow = std::max(0.0, snow + rain[m] / (12 * STEPS) * 0.5 * std::erfc((t - 1) / (SPREAD * M_SQRT2)) - 2.5 * warmer * days * (0.4 + 0.6 * bright[m]));
      s.water[m] += rain[m] / (12 * STEPS) + was - snow; s.lies[m] += snow / STEPS; s.share[m] += (1 - std::exp(-snow / 8)) / STEPS;
    }
    s.kept = snow - before;
  }
  return s;
}
}  // namespace cw
