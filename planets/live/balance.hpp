// The rain, the thirst of the air and what runs off, for any point of the live Pelagos, from the climate map of the game.
#pragma once
#include "core.h"
#include "rainfall.hpp"
namespace cw::live {
struct Air { double rain, loss, runoff; };  // metres a year: rain, evaporation from open water, what the land lets run off
inline Air air(double x, double y, double z) {
  const auto& map = peri::geo::climate::annual(); const float fx = map.width * (.5 + std::atan2(x, z) / (2 * M_PI)), fy = (map.height - 1) * (.5 + std::atan2(y, std::hypot(x, z)) / M_PI);
  const auto s = map.at(std::clamp(fx, 0.f, float(map.width)), std::clamp(fy, 0.f, float(map.height - 1)));
  const double rain = 2.4 * std::pow(double(s.rain), 1.5), loss = .25 + 1.5 * s.temperature, d = loss / std::max(rain, 1e-3);  // d: dryness
  return {rain, loss, rain * (1 - std::sqrt(d * std::tanh(1 / d) * (1 - std::exp(-d))))};  // Budyko: how much of the rain a land gives back to the air
}
}  // namespace cw::live
