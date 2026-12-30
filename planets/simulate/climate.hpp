// Climate: moving air, sea and rain, from sunlight, rotation, land and ice. The method: rules/pelagos.md.
#pragma once
#include <vector>
#include "../state/world.hpp"
namespace cw {
struct ClimateRules {
  double gravity = 11.7, day = 28 * 3600.0, tilt = 24, year = 380 * 86400.0;  // m/s2, s, degrees, s
  double sunlight = 1340, pressure = 1.2e5, gas = 287, heat = 1004;                                // W/m2, Pa, J/kg/K, J/kg/K
  double latent = 2.5e6, vapour = 461.5, melting = 3.34e5, freezing = 273.15;                      // of the liquid that rains: J/kg, J/kg/K, J/kg, K
  double grey_dry = 0.70, grey_wet = 700;    // heat the air holds back: optical depth per 10^4 kg/m2 of air, and more for each kg/kg of vapour. Form: Byrne and O'Gorman 2013. Set on the real Earth
  double sun_dry = 0.35, sun_wet = 25;       // sunlight the air takes, same units
  double cloud_white = 0.245, cloud_grey = 0.3;  // light a full cover sends back, and heat a cloudy layer holds. Set on the real Earth
  double mixed_layer = 40;                   // m of sea that follow the seasons
  std::vector<double> known_sea = {};        // C, yearly warmth of the sea where it is known, at even steps of the squared sine of latitude. Empty: the sea finds its own
  double deep = 40;                          // W/m2 for each K away from it (Haney 1971): warmth that the currents of the deep sea bring, which this climate does not follow
  double disturbance = 0.01;                 // K, at the start only
  uint64_t seed = 1;
};
inline ClimateRules earth_climate() { ClimateRules r; r.gravity = 9.81; r.day = 86400; r.tilt = 23.44; r.year = 365.25 * 86400; r.sunlight = 1361; r.pressure = 1.0e5; return r; }

// Reads ground, water, ice. Writes warmth, warmth_swing, rain, rain_swing, runoff, wind_e, wind_n, wind_turn, sunlight, frozen_days, cloudiness,
// and twelve months of warmth_1..12, rain_1..12, wind_e_1..12, wind_n_1..12 when `months` is set.
// `waves` is the finest wave number of the air; `years` are simulated, and their mean is written down, without the first half when the air starts from rest.
// The state of air and sea is kept beside the fields: the next call starts from it, so one year is enough after the land changed.
void climate(World& world, const ClimateRules& rules, int waves = 21, int years = 6, bool months = false);

// Goes on from the kept state with day and night, and writes the moving air about every hour, `count` times, for the clouds.
void weather(World& world, const ClimateRules& rules, int waves, int count);
// The file: this head, then floats: sine of latitude [nlat], sigma at the middle [layers] and edges [layers + 1] of the layers, hills [nlat][nlon],
// log pressure, surface temperature, then [nlat][nlon][layers] of wind east and north (m/s), speed of sigma at the lower edge (1/s), temperature (K), vapour (kg/kg).
struct WeatherHead { int32_t nlat, nlon, layers, zero = 0; double time; };
inline std::string weather_path(const World& world, int number) { return world.path("weather_" + std::to_string(number)); }
}  // namespace cw
