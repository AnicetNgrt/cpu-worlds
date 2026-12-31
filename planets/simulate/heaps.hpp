// The air in which the clouds of Pelagos' sea grow. The method: cloud_block.hpp. Science: rules/pelagos.md.
#pragma once
#include "cloud_block.hpp"
namespace cw {
// Heights as on Earth, from the pressure: measured air at the same pressures under Pelagos' gravity.
inline double earthly(double lnp) { return 8600 * (0.0149 - lnp); }
inline double line(double z, double z0, double a, double z1, double b) { return a + (b - a) * std::clamp((z - z0) / (z1 - z0), 0.0, 1.0); }
struct Kind { const char* name; Sky sky; double (*damp)(double); double (*wind)(double); };  // kg/kg at an earthly height; m/s along x at a height
inline const Kind KINDS[] = {
  // Small heaps in the trade winds (Van Zanten and others 2011).
  {"heaps", {PELAGOS, 11.7, 287, 1005, 3.18e-4, 3.18e-4 * 0.62, 1.015e5, 0, 5000, [](double lnp) { const double z = earthly(lnp); return (298 + std::max(z - 740, 0.0) * 19 / 3260) * std::exp(287.0 / 1005 * lnp); },
             0.0219, 0.622, 2.5e6, 0, 2.9e-5, -1, false, 1.2e-3, 0.6, 0.005, 1900, 5e-4},
   [](double z) { return z < 740 ? line(z, 0, 0.0160, 740, 0.0138) : z < 3260 ? line(z, 740, 0.0138, 3260, 0.0024) : line(z, 3260, 0.0024, 6000, 0.0010); }, [](double z) { return -9.9 + 2.4e-3 * z; }},
  // Sheets of low cloud under a lid. Round numbers chosen for each kind, near the measured days they stand for. Order: kg/kg of damp at the floor, ..., pull of the floor, warmth of the sea above the air, sinking, its height, rain from, heat lost by cloud tops, ride with the wind.
  // Closed cells: a deck over water a little warmer than the air, hardly any rain. Its tops cool, so cold air sinks at the rims (Stevens and others 2005).
  {"closed", {PELAGOS, 9.81, 287, 1005, 3.18e-4, 2e-4, 1.015e5, 0, 2800, [](double lnp) { const double z = earthly(lnp); return (283 + line(z, 1600, 0, 1800, 8) + std::max(z - 1800, 0.0) * 5 / 1000) * std::exp(287.0 / 1005 * lnp); },
              0.0084, 0.622, 2.5e6, 0, 2e-5, -1, false, 1.3e-3, 2.5, 0.005, 1700, 8e-4, 70, 9},
   [](double z) { return z < 1800 ? line(z, 1600, 0.0044, 1800, 0.0018) : 0.0018; }, [](double) { return 9.0; }},
  // Streets: a cold wind that grows with height over a warmer sea rolls up along itself (LeMone 1973; Etling and Brown 1993).
  {"streets", {PELAGOS, 9.81, 287, 1005, 3.18e-4, 2e-4, 1.015e5, 0, 2400, [](double lnp) { const double z = earthly(lnp); return (277 + line(z, 1200, 0, 1400, 7) + std::max(z - 1400, 0.0) * 5 / 1000) * std::exp(287.0 / 1005 * lnp); },
               0.0064, 0.622, 2.5e6, 0, 2e-5, -1, false, 1.4e-3, 3, 0.004, 1300, 6e-4, 40, 12},
   [](double z) { return z < 1400 ? line(z, 1200, 0.0040, 1400, 0.0012) : 0.0012; }, [](double z) { return 7 + 9 * std::min(z / 1200, 1.0); }},
  // Open cells: streets that last until their air is clean, so drops grow large and rain out. The air that the rain cools spreads below and tears the sheet (Savic-Jovcic and Stevens 2008). Run on from streets of 460 minutes.
  {"open", {PELAGOS, 9.81, 287, 1005, 3.18e-4, 2e-4, 1.015e5, 0, 2400, [](double lnp) { const double z = earthly(lnp); return (277 + line(z, 1200, 0, 1400, 7) + std::max(z - 1400, 0.0) * 5 / 1000) * std::exp(287.0 / 1005 * lnp); },
            0.0064, 0.622, 2.5e6, 0, 2e-5, -1, false, 1.4e-3, 3, 0.004, 1300, 1.5e-4, 40, 12},
   [](double z) { return z < 1400 ? line(z, 1200, 0.0040, 1400, 0.0012) : 0.0012; }, [](double z) { return 7 + 9 * std::min(z / 1200, 1.0); }},
};
inline const Kind& kind_of(const char* name) { for (const Kind& k : KINDS) if (!strcmp(name, k.name)) return k; throw std::runtime_error(std::string("no clouds of this name: ") + name); }
}  // namespace cw
