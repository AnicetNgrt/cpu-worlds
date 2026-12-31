// What a law may know about a world: the numbers of worlds.def, and the questions that follow from them. A law asks these, never which world it is.
#pragma once
#include <array>
#include "../state/sphere.hpp"
namespace cw {
struct Liquid { double density = 0, freezes = 0, boils = 0, latent = 0, vapour = 0, melting = 0; };  // kg/m3; K, at the ground's pressure; J/kg; gas constant of its vapour, J/kg/K; J/kg
struct Haze { std::array<double, 3> depth{}, sends{}; double height = 0, ahead = 0.74; };  // what floats in the air: optical thickness straight down for red, green and blue; share of the light it meets that it sends on; m over which it thins to 1/e; mean cosine of the angle by which it turns light: 0.74 sea haze, 0.85 crystals of ice
struct Facts {
  double radius = 0, gravity = 0, day = 0, tilt = 0, year = 0, sunlight = 0;  // m, m/s2, s, degrees, days, W/m2 above the air
  double warmth = 0, age = 0, inner_heat = 0;                // K, mean at the ground; years since the ground could last; W/m2 from inside
  double pressure = 0, gas = 0, heat = 0;                    // Pa at the ground; J/kg/K, gas constant and heat capacity of the air
  double carbon = 0;                                         // ppm of carbon dioxide in the air; plants save water by it
  double grey_dry = 0, grey_wet = 0, sun_dry = 0, sun_wet = 0;  // heat and sunlight that the air holds back, see ClimateRules
  double haze = 0, steam = 0;                                // optical thickness of the haze above the clouds; kg/m2 of vapour in the air of a world without a sea
  Haze dust{}; std::array<double, 3> ozone{};               // its optical thickness, between 10 and 40 km, most at 25
  double scatters = 1;                                       // how much more light a molecule of this air scatters than one of the Earth's: carbon dioxide 2.5
  double sea = 0; Liquid liquid{};                           // m of liquid spread over the whole world; what it is
  std::array<double, 17> sea_warmth{};                       // C, yearly, at even steps of the squared sine of latitude, where it is known; all 0: not known
  bool plates = false, life = false, no_ground = false;      // does the crust move in plates; are there plants; is it gas all the way down
  double crust = 0, mantle = 0, cold_crust = 0, hot_layer = 0;  // kg/m3, kg/m3; m; m
  double lava_per_year = 0, lava = 0, lava_warmth = 0;       // m, mean of the globe; kg/m3; K when it comes out
  double grain = 0, grain_density = 0, rests = 0, mixed = 0;  // of sand: m, kg/m3, slope at rest; m, height of the mixed layer of air
  double air() const { return gas > 0 ? pressure / (gas * warmth) : 0; }  // kg/m3 at the ground
  bool blows() const { return !no_ground && pressure > 1000; }            // wind strong enough to carry something
  bool rains() const { return blows() && sea > 0 && warmth > liquid.freezes; }
  bool shell() const { return !no_ground && sea > 0 && warmth < liquid.freezes; }  // the sea is under ice everywhere
  bool scarred() const { return !no_ground && pressure < 1000; }          // no air stops impacts, and nothing wipes them away
  bool erupts() const { return !no_ground && lava_per_year > 1e-3; }      // lava buries the ground faster than anything else works on it
};
inline const Facts& facts(Planet p) {
  static const auto all = [] {
    std::array<Facts, PLANETS> f{};
#define WORLD(name, ...) f[name] = Facts{__VA_ARGS__}, f[name].radius = RADIUS[name];
#include "../worlds.def"
#undef WORLD
    return f;
  }();
  return all[p];
}
}  // namespace cw
