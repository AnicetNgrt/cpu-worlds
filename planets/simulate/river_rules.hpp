// How water, slopes and loose stones shape land. One set of rules for every scale: the whole planet (rivers.cpp) and the
// refinement down to 24 cm. Metres, years and m3/year inside the rules; discharge fields on disk are m3/s.
// Where the numbers come from: rules/pelagos.md, "Rivers and slopes".
#pragma once
#include <algorithm>
#include <cmath>
namespace cw::river {
inline constexpr double YEAR = 3.156e7;      // seconds
inline constexpr double REST = 0.65;         // tangent of the resting angle of loose stones, 33 degrees
inline constexpr double LAY = 1.0;           // how readily a river drops its load. 0 never, 1 to 2 in real basins
inline constexpr double CREEP = 0.01;        // m2/year, soil moved per unit of slope
inline constexpr double SOIL_MADE = 1e-4;    // m/year, rock turned to loose material under no cover
inline constexpr double SOIL_DEPTH = 0.5;    // m, cover that slows this by a factor e
inline constexpr double LOOSE_WEAR = 3.0;    // loose material is cut this much faster than rock of hardness 0.5
inline constexpr double COVER = 5.0;         // m, loose material thick enough to shield the rock from the river
inline constexpr double STONE = 2650, WATER = 1000;  // kg/m3

// Cutting speed of a river: speed = wear * sqrt(yearly flow in m3) * slope. gravity in m/s2.
// Shale 1e-5, sandstone 4e-6, quartzite 1.2e-6 on Earth.
inline double wear(double hardness, double gravity) { return 1.28e-5 * std::exp(-2.37 * hardness) * gravity / 9.81; }
// The same with loose material on top: thin cover lets the river reach the rock.
inline double wear_covered(double hardness, double loose, double gravity) {
  double rock = wear(hardness, gravity), soft = LOOSE_WEAR * wear(0.5, gravity);
  return rock >= soft ? rock : soft + (rock - soft) * std::exp(-loose / COVER);
}
// Height at the end of a step of a river bed that is cut and laid upon, solved for the end of the step, so any step length is
// stable. below: the water level or ground it runs down to, `run` metres away. laid: metres the river would like to drop; it
// drops no more than makes the bed as steep as a FAN, the rest travels on. Never steeper than `rest`.
inline constexpr double FAN = 0.05;          // steepest slope that running water builds, 3 degrees
inline double cut(double height, double below, double run, double wear, double flow, double years, double laid, double rest) {
  laid = std::clamp(below + FAN * run - height, 0.0, laid);
  double top = height + laid, f = wear * std::sqrt(flow) * years / run;
  below = std::min(below, top);  // water never lifts the ground
  return std::min((top + f * below) / (1 + f), below + rest * run);
}
// Share of the passing load that a river drops within an area. flow: m3/year. runoff: m/year, planet's mean.
inline double drop_share(double area, double flow, double runoff) { return std::min(1.0, LAY * area * runoff / flow); }

// Steepest slope a hillside keeps. Solid rock stands steeper than its own rubble; under loose cover the rubble decides.
// run: metres over which the slope is measured. A mountain side of kilometres is cracked and wet inside and gives way at 20 degrees.
inline constexpr double MASSIF = 0.36;       // tangent of 20 degrees
inline constexpr double HILLSIDE = 900;      // m, a cell on a hillside of this length is no steeper on average, however small the cell
inline double rest_slope(double hardness, double loose, double run = 0) {
  double rock = REST + 0.7 * hardness, near = REST + (rock - REST) * std::exp(-loose / 2);
  return MASSIF + (near - MASSIF) * std::exp(-(run > 0 ? std::max(run, HILLSIDE) : 0) / 2000);
}
// Highest upright cliff of cracked rock, m. strength: MPa of an unbroken piece (rocks.def); cracks leave about 5% of it.
inline double cliff_height(double strength, double density, double gravity) { return 4 * (0.05 * strength * 1e6 / 4) / (density * gravity); }
// Soil moved downhill, m2/year for each metre of width. Rises without limit toward the resting angle.
inline double creep(double slope) { double s = std::min(std::fabs(slope) / REST, 0.99); return CREEP * slope / (1 - s * s); }
// Depth of loose material that stays on ground wearing down at `speed` m/year: made as fast as lost.
inline double soil_depth(double speed) { return speed >= SOIL_MADE ? 0 : SOIL_DEPTH * std::log(SOIL_MADE / std::max(speed, 1e-8)); }
// Size at which a hillside gives way to a valley: below it creep fills what water cuts. Valleys lie some 10 times this apart.
inline double hill_size(double wear, double runoff) { return std::sqrt(CREEP / (wear * std::sqrt(runoff))); }

// Shape of the river bed itself. flow in m3/s, yearly mean.
inline double width(double flow, double gravity) { return 7.2 * std::sqrt(flow) * std::pow(gravity / 9.81, -0.2); }
inline double depth(double flow, double gravity) { return 0.27 * std::pow(flow, 0.3) * std::pow(gravity / 9.81, -0.2); }
inline double bend_length(double width) { return 11 * width; }       // one full wave of bends
inline double bend_radius(double width) { return 2.4 * width; }
inline double plain_width(double width) { return 12 * width; }       // ground the bends sweep over when the land is flat

// Largest stone the river just moves, m: pull of the water on the bed against the weight of the stone.
inline double moved_stone(double depth, double slope) { return depth * slope / (0.045 * (STONE - WATER) / WATER); }
// Share of size left after `travel` metres: stones wear and the big ones stay behind.
inline double stone_left(double hardness, double travel) { return std::exp(-travel * 6e-5 * std::exp(-3.5 * hardness)); }
inline double roundness(double hardness, double travel) { return 0.1 + 0.85 * (1 - std::exp(-travel * 3e-4 * std::exp(-2.5 * hardness))); }

// Water that a lake loses to the air, m/year, from its warmth (K) and the sunlight on it (W/m2). Priestley and Taylor 1972.
inline double evaporation(double warmth, double sunlight) {
  double c = warmth - 273.15, full = 0.6108 * std::exp(17.27 * c / (c + 237.3)), rise = 4098 * full / ((c + 237.3) * (c + 237.3));
  return 1.26 * rise / (rise + 0.066) * std::max(0.0, 0.93 * sunlight - 60) / (2.45e6 * WATER) * YEAR;
}

// The sea takes the load. It spreads from the river mouths as a cloud and settles where waves do not lift it again: on the
// shelf below its profile, and more slowly in deep water, where it runs far.
inline constexpr double DELTA = 0.4;         // share of the load, its sand, that stays at the mouth when the river is stronger than the waves
inline constexpr double STORM_REACH = 3e7;   // m2, land that one storm wets. Hills in dry land are cut by such floods, which sink into the river beds further down
inline constexpr double SEA_STANDS = 8000;   // years since the sea rose to its level. Deltas are no older
inline constexpr double LAKE_LIFE = 5e4;     // years. A lake that its rivers fill in less than this is a flat valley floor today
inline constexpr double SMALL_LAKE = 2e7, SHALLOW = 30;  // m2, m. A lake with less water is full of mud after some thousand years, and a flat floor is left
inline constexpr double WAVES = 5e5;         // m3/year, load that waves carry away from one river mouth. Only more than this builds a delta
inline constexpr double SHELF_SLOPE = 0.0015, SHELF_EDGE = 130, CALM = 10, SEA_REST = 0.06;  // m/m, m deep, m deep where storms still let some mud rest, m/m
inline constexpr double PLANE = 1e-4;        // m/year, rock that waves take off a shoal
inline constexpr double SHELF_RUN = 50'000, DEEP_RUN = 300'000;  // m, how far the cloud gets before most of it has settled
inline double shelf_height(double from_shore) { return -std::min(SHELF_EDGE, 2 + SHELF_SLOPE * from_shore); }

// Bending of the crust under a load. stiff: m of crust that acts as a spring plate.
inline constexpr double PLATE = 25'000, MANTLE = 3300, CRUST = 2700;
inline double bend_reach(double gravity) { return std::pow(1e11 * PLATE * PLATE * PLATE / (12 * (1 - 0.0625)) / (MANTLE * gravity), 0.25); }  // m
}  // namespace cw::river
