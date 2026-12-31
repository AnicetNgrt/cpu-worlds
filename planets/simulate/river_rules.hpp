// How water, slopes and loose stones shape land. One set of rules for every scale: the whole planet (rivers.cpp) and the
// refinement down to 24 cm. Metres, years and m3/year inside the rules; discharge fields on disk are m3/s.
// Where the numbers come from: rules/pelagos.md, "Rivers and slopes".
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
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
// drops no more than makes the bed as steep as a `fan`, the rest travels on. Never steeper than `rest`.
// Steepest slope that running water builds: 3 degrees where a brook leaves its gully, a tenth of a degree for a river from a whole range. area: m2 upstream.
inline double fan_slope(double area) { return std::clamp(0.06 * std::pow(area / 1e6, -0.35), 5e-4, 0.05); }
inline double cut(double height, double below, double run, double wear, double flow, double years, double laid, double rest, double fan = 0.05) {
  laid = std::clamp(below + fan * run - height, 0.0, laid);
  double top = height + laid, f = wear * std::sqrt(flow) * years / run;
  below = std::min(below, top);  // water never lifts the ground
  return std::min((top + f * below) / (1 + f), below + rest * run);
}
// Share of its cutting power that water has where `water` m3 a year run together, short floods included. On a slope it runs as a thin sheet; only with some 6,000 m3, what a hectare and a half gives where it rains enough, more in hard rock and less in shale, is there a gully that keeps itself open. In dry land that takes three to ten times the area.
inline double bundled(double water, double hardness) { const double a = water / (6e3 * std::exp(2.5 * (hardness - 0.35))); return 1 - std::exp(-a * a); }
inline constexpr double LAND_RUNOFF = 0.17;  // m/year, mean of the land of Pelagos: 58,000 km3 on 349 million km2. The same for every window, so that neighbours agree
// Share of the passing load that a river drops within an area. flow: m3/year. runoff: m/year, planet's mean.
inline double drop_share(double area, double flow, double runoff) { return std::min(1.0, LAY * area * runoff / flow); }

// A pile of beds, from below: where each begins, m, and how hard it is. Hardness on average over `reach` m up and down from `height`.
struct Bed { double foot, hardness; };
inline double bed_hardness(const std::vector<Bed>& beds, double height, double reach) {
  double sum = 0; const double a = height - std::max(1.0, reach), b = height + std::max(1.0, reach);
  for (size_t k = 0; k < beds.size(); k++) { const double from = k ? std::max(a, beds[k].foot) : a, to = k + 1 < beds.size() ? std::min(b, beds[k + 1].foot) : b; if (to > from) sum += (to - from) * beds[k].hardness; }
  return sum / (b - a);
}

inline constexpr double STEP_HIGH = 250;  // m up and down, beds that a wide cell cuts through: as much as its hillsides are high, not as it is wide

// Width of the flat floor of a valley, m. area: m2 upstream. Grows a little slower than its root; four times wider in the softest rock than in the middle one.
inline constexpr double FLOOR_SLOPE = 0.012;  // m/m, from the hills to the river
inline constexpr double FOOT = 0.18;          // how fast the sides of a floor bend up into the wall
inline double floor_width(double area, double hardness) { return 480 * std::pow(area / 1e8, 0.42) * std::exp(3 * (0.45 - hardness)); }

// A river that cuts down has no time to cut sideways: at this many m/year its floor is half as wide. The faster, the more it is a gorge.
inline constexpr double GORGE = 1e-4;

// Cracks, thin beds and slides differ from place to place. A wide cell holds many of them, and they even out.
inline double even_in(double cell) { return std::min(1.0, 20 / cell); }
// Steepest slope a hillside keeps. Solid rock stands steeper than its own rubble, 27 degrees in soft shale to 65 in quartzite; under loose cover the rubble decides.
// run: metres over which the slope is measured. A mountain side of kilometres is cracked and wet inside and gives way at 20 degrees.
inline constexpr double MASSIF = 0.36;       // tangent of 20 degrees
inline constexpr double HILLSIDE = 900;      // m, a cell of 128 m stands on a hillside of this length. On narrower cells the short steep slopes show: 450 m at 16
inline double rest_slope(double hardness, double loose, double run = 0) {
  double rock = 0.5 + 1.7 * hardness * hardness, near = REST + (rock - REST) * std::exp(-loose / 2);
  return MASSIF + (near - MASSIF) * std::exp(-(run > 0 ? std::max(run, HILLSIDE * std::min(1.0, std::cbrt(run / 128))) : 0) / 2000);
}
// Steepest bed of a gully as a share of the steepest hillside. Floods of mud and stones run through it and cut it flatter than the slopes beside it, long before it carries a stream (Stock and Dietrich 2003). Below some 3 km2 of land they come to rest and the river takes over. area: m2 upstream.
// A cell half a kilometre wide holds the hillsides too and stands on average as steep as they do. cell: its m2.
inline double gully_rest(double area, double cell) { return 1 / (1 + 0.15 * std::pow(cell / 256, 1. / 6) * std::exp(-cell / 9e4) * std::sqrt(std::min(area, 3e6) / 1e5)); }
// Highest upright cliff of cracked rock, m. strength: MPa of an unbroken piece (rocks.def); cracks leave about 5% of it.
inline double cliff_height(double strength, double density, double gravity) { return 4 * (0.05 * strength * 1e6 / 4) / (density * gravity); }
// Soil moved downhill, m2/year for each metre of width. Rises without limit toward the resting angle.
inline double creep(double slope) { double s = std::min(std::fabs(slope) / REST, 0.99); return CREEP * slope / (1 - s * s); }
inline double creep_speed(double hardness) { return CREEP * (0.5 + 6 * (1 - hardness) * (1 - hardness)); }  // m2/year, soft rock gives more soil
// Depth of loose material that stays on ground wearing down at `speed` m/year: made as fast as lost.
inline double soil_depth(double speed) { return speed >= SOIL_MADE ? 0 : SOIL_DEPTH * std::log(SOIL_MADE / std::max(speed, 1e-8)); }
// Size at which a hillside gives way to a valley: below it creep fills what water cuts. Valleys lie some 10 times this apart.
inline double hill_size(double wear, double runoff) { return std::sqrt(CREEP / (wear * std::sqrt(runoff))); }

// Shape of the river bed itself. flow in m3/s, yearly mean.
inline double width(double flow, double gravity) { return 7.2 * std::sqrt(flow) * std::pow(gravity / 9.81, -0.2); }
inline double depth(double flow, double gravity) { return 0.27 * std::pow(flow, 0.3) * std::pow(gravity / 9.81, -0.2); }
inline double bend_length(double width) { return 11 * width; }       // one full wave of bends
inline double bend_radius(double width) { return 2.4 * width; }
inline double stream(double area, double cell) { return 1 - std::exp(-area / (16 * cell * cell)); }  // 0 on a hillside, 1 where so much land drains through a cell that its river makes the shape
inline double plain_width(double width) { return 12 * width; }       // ground the bends sweep over when the land is flat
inline constexpr double WET_BANK = 25;        // m to each side of any stream that its water wets. Beyond, the ground that the bends sweep over is wet, as far as the valley floor goes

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
inline constexpr double LOW_SEA = 100;        // m under today's level: where the sea stood through most of the ice ages, when rivers cut their mouths
inline constexpr double SEA_STANDS = 8000;   // years since the sea rose to its level. Deltas are no older
inline constexpr double WET_TIMES = 5;        // every hundred thousand years dry land has a wet age: three times the water in its rivers, and lakes lose 0.6 of what they lose today. Lake Chad and the Great Basin overflowed then. A way out that was cut once stays
inline constexpr double SALT_PAN = 4, OLD_LAKE = 5 * SALT_PAN;  // widths of the salt and of the clay round it, as shares of the ground on which today's water dries up in a mean year. Floods of one year in twenty bring some four times the water
inline constexpr double OLD_RUNOFF = 0.03;    // m/year that even the driest land gave its lakes in the wet ages; old shorelines lie round some hundredths of such basins
inline constexpr double INLAND_SEA = 1.6e9;   // m2, low ground of this size is sea, smaller is a hollow that rivers fill or drain
inline constexpr double LAKE_LIFE = 5e4;     // years. A lake that its rivers fill in less than this is a flat valley floor today
inline constexpr double LAKE_SHORE = 4;       // m, ground this little above a lake is washed away
inline constexpr double WIDE_CELL = 1500;  // m, a cell that is wider than most gorges
inline constexpr double OLD_RIVER_CUT = 1400, OLD_RIVER_FALL = 5e-5, OLD_RIVER_FILL = 60, OLD_RIVER_LEAST = 1, OLD_RIVER_EASE = 4.3e6;  // m, how high a range may rise across an old river that keeps its way through; how much its floor falls at least; m, how deep a hollow of its bed it fills; m3/s, with less it is a brook that the land turns aside; m, so many metres below a place its bed lies at most the square of the way divided by this lower: 6 m after 5 km, 370 m after 40 km
inline constexpr double WIDEST_END = 0.3;  // of its basin, the largest lake that a river may end in. Earth's stay well below: the Caspian 0.1, Titicaca 0.15, from memory
inline constexpr float PLACE_SIDE = 20;  // land is wholly new where it is free to change by a twentieth, some 5 km from the ground that stays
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
