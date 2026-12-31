// The climate that a cell of a finer level feels: the months of the planet run (simulate/climate.hpp, level 3) brought onto its heights.
#pragma once
#include "../world/piece.hpp"
namespace cw {
// Reads ground, and from the planet run sunlight and twelve months of warmth, rain, wind_e, wind_n, wind_square, air_2500 and air_5000. Finer than level 5 also the rain of level 5.
// Writes, for the year: warmth, warmth_swing, rain, rain_swing, sunlight, wind_e, wind_n (wind of the dry months), wind_strong_e, wind_strong_n (the fastest 2 hours of a hundred), wind_turn,
// wind_snow_e, wind_snow_n, wind_snow_share (the wind that moves snow, and how often it blows), frozen_days, snow_left (mm of water a year that no summer melts), melt_sun (MJ/m2), evaporation (mm), sand_dryness.
// Looks 400 km around at level 5 and coarser, 60 km below.
void local_climate(Piece& p, const Facts& f);
}  // namespace cw
