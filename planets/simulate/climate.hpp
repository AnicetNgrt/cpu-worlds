// Climate: moving air, sea and rain, from sunlight, rotation, land and ice. The method: rules/pelagos.md.
#pragma once
#include <algorithm>
#include <functional>
#include <vector>
#include "../state/world.hpp"
#include "../world/facts.hpp"
namespace cw {
struct ClimateRules {
  double gravity = 11.7, day = 28 * 3600.0, tilt = 24, year = 380 * 86400.0;  // m/s2, s, degrees, s
  double sunlight = 1340, pressure = 1.2e5, gas = 287, heat = 1004;                                // W/m2, Pa, J/kg/K, J/kg/K
  double latent = 2.5e6, vapour = 461.5, melting = 3.34e5, freezing = 273.15;                      // of the liquid that rains: J/kg, J/kg/K, J/kg, K
  double grey_dry = 0.70, grey_wet = 700;    // heat the air holds back: optical depth per 10^4 kg/m2 of air, and more for each kg/kg of vapour. Form: Byrne and O'Gorman 2013. Set on the real Earth
  double sun_dry = 0.35, sun_wet = 25;       // sunlight the air takes, same units
  double cloud_white = 0.228, cloud_grey = 0.3;  // light a full cover sends back, and heat a cloudy layer holds. Set on the real Earth
  double haze_white = 0, steam = 0;          // light that haze above the clouds sends back; kg/m2 of vapour that the air holds where no sea sets it
  double mixed_layer = 40;                   // m of sea that follow the seasons
  std::vector<double> known_sea = {};        // C, yearly warmth of the sea where it is known, at even steps of the squared sine of latitude. Empty: the sea finds its own
  double deep = 40;                          // W/m2 for each K away from it (Haney 1971): warmth that the currents of the deep sea bring, which this climate does not follow
  double disturbance = 0.01;                 // K, at the start only
  uint64_t seed = 1;
  std::function<V3(double)> toward_sun = {};  // from a second to the direction of the sun, as seen from the turning planet. Empty: a round path from day, year and tilt
};
inline ClimateRules climate_rules(const Facts& f) {
  ClimateRules r; r.gravity = f.gravity; r.day = f.day; r.tilt = f.tilt; r.year = f.year * 86400; r.sunlight = f.sunlight; r.pressure = f.pressure; r.gas = f.gas; r.heat = f.heat; r.grey_dry = f.grey_dry; r.grey_wet = f.grey_wet; r.sun_dry = f.sun_dry; r.sun_wet = f.sun_wet;
  { const double x = 0.75 * (1 - 0.65) * f.haze; r.haze_white = x / (1 + x); }  // two streams; droplets smaller than the light is long throw 0.65 of it onward
  if (f.sea <= 0) r.steam = f.steam;
  if (f.liquid.freezes > 0) r.latent = f.liquid.latent, r.vapour = f.liquid.vapour, r.melting = f.liquid.melting, r.freezing = f.liquid.freezes;
  if (f.sea_warmth[0] != 0) r.known_sea.assign(f.sea_warmth.begin(), f.sea_warmth.end());
  return r;
}
// Heights in m as the air feels them, for each cell: ranges as wide as real ones, some 180 km. A wall one cell wide would lift air along its whole length and stand under a straight bar of cloud.
std::vector<float> air_ground(World& world);
// Water that sunlight of so many W/m2 could lift in a month from open water, mm (Priestley and Taylor 1972). t: C
inline double lifted(double t, double sunlight, const ClimateRules& r) {
  if (t <= -5) return 0;
  const double rise = 2.503e6 * std::exp(17.27 * t / (t + 237.3)) / ((t + 237.3) * (t + 237.3)), share = rise / (rise + 66 * r.pressure / 1.013e5);
  return 1.26 * share * std::max(0.0, 0.8 * sunlight - 0.6 * (107 - t)) * r.year / 12 / 2.45e6;  // light kept, less the heat a half clear sky lets out
}
// The same for a year, month by month: a leaning planet dries in summer.
inline float thirst(float warmth, float swing, float sunlight, float latitude, const ClimateRules& r) {
  const double la = std::fabs(latitude), tilt = r.tilt * M_PI / 180; double light[12], mean = 1e-6, sum = 0;
  for (int m = 0; m < 12; m++) { const double d = -tilt * std::cos(M_PI / 6 * m), h = std::acos(std::clamp(-std::tan(std::min(la, 1.5)) * std::tan(d), -1.0, 1.0)); light[m] = std::max(0.0, h * std::sin(la) * std::sin(d) + std::cos(la) * std::cos(d) * std::sin(h)); mean += light[m] / 12; }
  for (int m = 0; m < 12; m++) sum += lifted(warmth - 273.15 - swing * std::cos(M_PI / 6 * (m - 0.7)), sunlight * light[m] / mean, r);
  return float(std::max(20.0, sum));
}

// Reads ground, water, ice. Writes warmth, warmth_swing, rain, rain_swing, runoff, wind_e, wind_n, wind_turn, sunlight, frozen_days, cloudiness,
// and twelve months of warmth_1..12, rain_1..12, wind_e_1..12, wind_n_1..12 when `months` is set.
// `waves` is the finest wave number of the air; `years` are simulated, and their mean is written down, without the first half when the air starts from rest.
// The state of air and sea is kept beside the fields: the next call starts from it, so one year is enough after the land changed.
void climate(World& world, const ClimateRules& rules, int waves = 21, int years = 6, bool months = false);

// Goes on from the kept state for some days of 24 hours with day and night, and keeps the new state. The number of waves may change.
// When `until` is given, the last of these days ends at that second.
void days_on(World& world, const ClimateRules& rules, int waves, double days, double until = 0);
// The same for about `count` hours, and writes the moving air about every hour for the clouds: weather_1 to weather_<count>, and weather_0 when it does not yet hold the first moment.
void weather(World& world, const ClimateRules& rules, int waves, int count);
// The file: this head, then floats: sine of latitude [nlat], sigma at the middle [layers] and edges [layers + 1] of the layers, hills [nlat][nlon],
// log pressure, surface temperature, then [nlat][nlon][layers] of wind east and north (m/s), speed of sigma at the lower edge (1/s), temperature (K), vapour (kg/kg), then [nlat][nlon] of the rain since the file before (mm/h).
struct WeatherHead { int32_t nlat, nlon, layers, zero = 0; double time; };
double kept_second(World& world);                     // of the kept state, -1 without one
double weather_second(const World& world, int number);  // of a file, -1 without one
inline std::string weather_path(const World& world, int number) { return world.path("weather_" + std::to_string(number)); }
}  // namespace cw
