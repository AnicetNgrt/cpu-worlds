// The rain, the thirst of the air and what runs off, for any point of the live Pelagos, from the game's map of yearly rain.
#pragma once
#include "core.h"
#include "rainfall.hpp"
namespace cw::live {
struct Air { double rain, loss, runoff, dryness; };  // metres a year: rain, evaporation from open water, what the land lets run off
inline Air air(double x, double y, double z) {
  const auto w = peri::rain::yearly(x, y, z); return {w.rain / 1000, w.evaporation / 1000, peri::rain::runoff(w.rain, w.evaporation) / 1000, w.dryness};
}
}  // namespace cw::live
