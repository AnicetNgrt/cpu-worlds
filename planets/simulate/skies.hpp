// The air in which each kind of sky of Pelagos grows. The method: cloud_block.hpp. Science: rules/pelagos.md, "Skies".
#pragma once
#include "cloud_block.hpp"
namespace cw {
// Heights as on Earth, from the pressure: measured air at the same pressures under Pelagos' gravity.
inline double earthly(double lnp) { return 8600 * (0.0149 - lnp); }
// A profile given at some heights, straight lines between them.
struct Line { double z[6], v[6]; double at(double h) const { if (h <= z[0]) return v[0]; for (int i = 1; i < 6 && z[i] > z[i - 1]; i++) if (h < z[i]) return v[i - 1] + (v[i] - v[i - 1]) * (h - z[i - 1]) / (z[i] - z[i - 1]); int e = 0; while (e < 5 && z[e + 1] > z[e]) e++; return v[e]; } };
struct Kind {
  const char* name; double bottom, height;  // m
  double (*potential)(double);              // K at an earthly height: temperature the air would have at 1 bar
  Line damp;                                // kg/kg at an earthly height, or the share of saturation where below `soaked`
  bool share;                               // damp is a share of saturation
  double sideways, most_damp;               // m/s of wind across at the lid; kg/kg, no damper than this
  Line wind;                                // m/s along x at a height, over the floor
  double wet, rub, warm, sink, sink_full, glow, cooling, rain_from, along;
  double lumps, lumps_z;                    // K, warm lumps 10 km wide at the start and the height of their middles: storms need a push over the lid. Else 0
};
inline const Kind KINDS[] = {
  // Small heaps in the trade winds (RICO, Van Zanten and others 2011; their wind turns round with height and lays every heap on its side, here it only slackens).
  {"trade", 0, 4000, [](double z) { return 298 + std::max(z - 740, 0.0) * 19 / 3260; }, {{0, 740, 3260, 6000}, {.0160, .0138, .0024, .0010}}, false, 1, 1, {{0, 6000}, {-9, -5}}, .0219, 1.2e-3, .6, .005, 1900, 0, 2.9e-5, 5e-4, -8.4, 0, 0},
  // Fair weather over warm land at noon: dry air mixed up to 1.2 km, a weak lid at 2 km (after the ARM day of 21 June 1997, Brown and others 2002, rounded).
  {"fair", 0, 4200, [](double z) { return z < 1100 ? 303 : z < 2100 ? 303 + (z - 1100) * .0031 : 306.1 + (z - 2100) * .0055; }, {{0, 1100, 2100, 2500, 5000}, {.0142, .0132, .0088, .0050, .0020}}, false, 1, 1, {{0, 1000, 5000}, {3, 5, 7}}, .0240, 5e-3, 5, .002, 1500, 0, 1e-5, 1.5e-3, 4.5, 0, 0},
  // Streets: strong wind that grows with height under a lid, over a surface a little warmer (round numbers for a cold outbreak near its shore).
  {"streets", 0, 3400, [](double z) { return z < 1100 ? 285 : z < 1300 ? 285 + (z - 1100) * .02 : 289 + (z - 1300) * .005; }, {{0, 1100, 1300, 4000}, {.0068, .0060, .0025, .0010}}, false, 4, 1, {{0, 200, 1100, 4000}, {7, 11, 16, 18}}, .0115, 1.6e-3, 3.5, .003, 1200, 25, 1e-5, 5e-4, 13, 0, 0},
  // Swelling heaps: damp air to 5 km and little to hold it down.
  {"towers", 0, 9000, [](double z) { return z < 600 ? 299 : z < 5500 ? 299 + (z - 600) * .0038 : 317.6 + (z - 5500) * .006; }, {{0, 600, 3000, 5500, 9000}, {.0170, .0160, .0098, .0040, .0008}}, false, 2, 1, {{0, 9000}, {-6, 4}}, .0225, 1.4e-3, 1.5, 0, 1, 0, 4e-5, 8e-4, -4, 0, 0},
  // Storms with anvils (Weisman and Klemp 1982, wind that turns less than theirs).
  {"storm", 0, 17500, [](double z) { return z < 12000 ? 300 + 43 * std::pow(std::max(z, 0.0) / 12000, 1.25) : 343 * std::exp(9.81 / (1005 * 213) * (z - 12000)); }, {{0, 1500, 4000, 8000, 12000, 20000}, {.95, .93, .81, .55, .25, .2}}, true, 4, .0145, {{0, 3000, 6000, 12000}, {0, 9, 13, 18}}, .0190, 1.4e-3, 1, 0, 1, 0, 1e-5, 1e-3, 8, 2.2, 1400},
  // Closed cells: a deck under a strong lid, cooled at its top (DYCOMS RF01, Stevens and others 2005).
  {"closed", 0, 1600, [](double z) { return z < 840 ? 289 : 297.5 + std::cbrt(z - 840); }, {{0, 840, 841, 3000}, {.0090, .0090, .0015, .0015}}, false, -3, 1, {{0, 3000}, {7, 7}}, .0117, 1.1e-3, 1.2, .0031, 840, 70, 0, 4e-4, 7, 0, 0},
  // Open cells: cold air far out over a warm sea, showers that spread and lift the next ring.
  {"open", 0, 5000, [](double z) { return z < 700 ? 276 : z < 2600 ? 276 + (z - 700) * .0022 : z < 2900 ? 280.2 + (z - 2600) * .02 : 286.2 + (z - 2900) * .005; }, {{0, 700, 2600, 2900, 6000}, {.0042, .0038, .0021, .0007, .0002}}, false, 1, 1, {{0, 5000}, {8, 10}}, .0072, 1.6e-3, 7, .004, 2000, 25, 1e-5, 2e-4, 8.5, 0, 0},
  // A layer at 4 km that is stirred from its cooling top: rolls and patches. The block hangs in the air.
  {"layer", 2600, 2000, [](double z) { return z < 3950 ? 312 - (3950 - z) * .0045 : z < 4450 ? 312 : z < 4550 ? 312 + (z - 4450) * .025 : 314.5 + (z - 4550) * .005; }, {{0, 3300, 3800, 4450, 4550, 9000}, {.0078, .00665, .0065, .0065, .0026, .0002}}, false, 0, 1, {{0, 3300, 3750, 6000}, {0, 0, 4, 5}}, 0, 0, 0, 0, 1, 60, 0, 1, 2, 0, 0},
  // Ice in fibres: air a little too damp for ice is stirred at 9 to 10 km; its flakes fall for an hour through drier air whose wind is slower the lower.
  {"ice", 6300, 5600, [](double z) { return z < 9000 ? 331 - (9000 - z) * .0045 : z < 10000 ? 331 - (z - 9000) * .0006 : z < 10200 ? 330.4 + (z - 10000) * .02 : 334.4 + (z - 10200) * .008; }, {{0, 7600, 8900, 9000, 10000, 10200}, {.40, .62, .90, 1.22, 1.22, .3}}, true, 0, 1, {{0, 6300, 8300, 11000}, {0, 0, 13, 17}}, 0, 0, 0, 0, 1, 60, 0, 2e-6, 14, 0, 0},
  // The new boundary conditions have separate names so archived skies
  // can still be regrown with their original profiles.
  // Moist daytime boundary layer, with a temperature inversion above.
  {"land", 0, 4200, [](double z) { return z < 1100 ? 303 : z < 1950 ? 303 + (z - 1100) * .0032 : z < 2375 ? 305.72 + (z - 1950) * .010 : 309.97 + (z - 2375) * .0055; }, {{0, 1100, 1950, 2375, 2800, 5000}, {.01505, .01428, .01172, .0083, .0052, .0020}}, false, 1, 1, {{0, 1000, 2300, 5000}, {3, 5, 8.5, 9.5}}, .0240, 5e-3, 5, .002, 1500, 0, 1e-5, .85e-3, 4.5, 0, 0},
  // Marine air mixed by the trades beneath subsiding dry air.
  {"marine", 0, 4000, [](double z) { return 298 + std::max(z-720,0.)*.0055 + std::clamp(z-1680,0.,400.)*.009; }, {{0, 740, 1680, 2080, 3260, 6000}, {.0160, .01393, .0100, .00620, .0024, .0010}}, false, 1, 1, {{0, 600, 2200, 6000}, {-9, -8.6, -6.1, -5}}, .0221, 1.2e-3, .75, .005, 1900, 0, 2.9e-5, 6e-4, -8.4, 0, 0},
  // Keep the deep sounding, with lifting now seeded by the low-level winds.
  {"congestus", 0, 9000, [](double z) { return z < 600 ? 299 : z < 5500 ? 299 + (z - 600) * .0038 : 317.6 + (z - 5500) * .006; }, {{0, 600, 3000, 5500, 9000}, {.0170, .0160, .0098, .0040, .0008}}, false, 2, 1, {{0, 9000}, {-6, 4}}, .0225, 1.4e-3, 1.5, 0, 1, 0, 4e-5, 8e-4, -4, 0, 0},
  {"gaps", 0, 4200, [](double z) { return 303.+std::max(z-1100.,0.)*.0032+std::clamp(z-1930.,0.,520.)*.011+std::max(z-2450.,0.)*.0025; }, {{0, 1100, 1930, 2450, 2800, 5000}, {0.0151, 0.0143, .01166, .0076, .0049, .0020}}, false, 1, 1, {{0, 900, 2450, 5000}, {3, 5, 8.8, 12}}, .024, 4.8e-3, 5., .0021, 1450, 0, 1.e-5, .85e-3, 4.5, 0, 0},
  // A cool boundary layer capped by an inversion. The warmer of the
  // two surfaces drives a deeper mixed layer. Vapor is concentrated
  // around the lifting condensation level and detrains below the cap.
  {"shelf", 0, 2160, [](double z) { return 288.3 + .0021*std::max(0.,z-210.) + std::clamp(z-1370.,0.,255.)*.024 + std::max(z-1625.,0.)*.006; }, {{0,350,820,1120,1370,1690}, {.00927,.00806,.00845,.00921,.00953,.00340}}, false, -1.6, 1, {{0,510,1350,2300}, {5.4,6.9,8.1,10.8}}, .0098, .87e-3, .26, .0011, 1370, 44, 0, 9.5e-4, 7.3, 0, 0},
  {"curl", 0, 2940, [](double z) { return 286.2 + .0034*std::max(0.,z-390.) + std::clamp(z-1820.,0.,320.)*.019; }, {{0,450,990,1430,1800,2510}, {.00779,.00692,.00681,.00747,.00728,.00241}}, false, 1.7, 1, {{0,440,1200,1810,2610}, {4.8,5.6,6.3,7.4,12.3}}, .0108, 1.12e-3, .96, .0021, 1800, 48, 1.e-5, 6.3e-4, 6.2, 0, 0},
  // A moist storm environment with speed and direction shear. The cap
  // holds a well mixed inflow below the freezing level. Trigger several
  // rising plumes along a surface boundary instead of one warm bubble.
  {"squall",0,17500,[](double z){
    return z<12000?299.5+43.5*std::pow(std::max(z,0.)/12000.,1.25):
      343.*std::exp(9.81/(1005.*213.)*(z-12000.));
  },{{0,1500,4000,8000,12000,20000},{.94,.97,.87,.71,.40,.22}},
    true,3.8,.0152,{{0,1300,3600,6500,9400,12000},{1.,4.7,9.,12.,16.8,20.}},.0201,1.42e-3,1.2,0,1,0,1.e-5,1.1e-3,9.,0.,0.},
  // Ice in a cold weakly stable layer below a stronger lid.
  {"cirrus", 7350, 2496, [](double z) { return z < 10600 ? 335 - (10600 - z) * .00385 : z < 12140 ? 335 + (z - 10600) * .0004 : z < 12490 ? 335.616 + (z - 12140) * .020 : 342.616 + (z - 12490) * .008; }, {{0, 10400, 10830, 11165, 11880, 12170}, {.12, .29, .68, 1.29, 1.26, .30}}, true, 0, 1, {{0, 7300, 8100, 8850, 9600, 10800}, {8, 10, 14, 18, 19.5, 20.5}}, 0, 0, 0, 0, 1, 52, 0, 17e-6, 16, 0, 0},
  {"streak", 7350, 2496, [](double z) { return z < 10600 ? 335 - (10600 - z) * .00385 : z < 12140 ? 335 + (z - 10600) * .00304 : z < 12490 ? 339.6816 + (z - 12140) * .020 : 346.6816 + (z - 12490) * .008; }, {{0, 10400, 10830, 11165, 11880, 12170}, {.12, .29, .68, 1.20, 1.16, .30}}, true, 0, 1, {{0, 7300, 8100, 8850, 9600, 10800}, {8, 10, 14, 18, 19.5, 20.5}}, 0, 0, 0, 0, 1, 52, 0, 17e-6, 16, 0, 0},
};
inline const Kind& kind_of(const std::string& name) { for (const Kind& k : KINDS) if (name == k.name) return k; throw std::runtime_error("no sky of this name: " + name); }
inline const Kind* chosen = nullptr;
inline Sky sky_of(const Kind& k) {
  chosen = &k; Sky s{PELAGOS, 11.7, 287, 1005, 3.18e-4, 3.18e-4 * .62, 1.015e5, k.bottom, k.height, [](double lnp) { return chosen->potential(earthly(lnp)) * std::exp(287.0 / 1005 * lnp); }, k.wet, .622, 2.5e6, 0, k.cooling, -1, false};
  s.rub = k.rub; s.warm = k.warm; s.sink = k.sink; s.sink_full = k.sink_full; s.glow = k.glow; s.along = k.along; s.rain_from = k.rain_from; return s;
}
inline void blow(CloudBlock& b, const Kind& k) { for (int64_t l = 0; l < b.m; l++) b.wind[size_t(l)] = k.wind.at(b.height(l)) - k.along; }
}  // namespace cw
