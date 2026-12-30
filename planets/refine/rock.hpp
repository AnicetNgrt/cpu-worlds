// Ledges and cliffs: a hillside is steep where it crosses hard layers and gentle where it crosses soft ones.
// Layers come in bundles. The orbit of a planet changes its climate in cycles of about 21, 100 and 405 thousand years, and mud, sand and
// lime record them one above the other (Hinnov 2013). So a bed, a bundle of 4.8 beds and a bundle of 19 beds each have a hard middle.
// A layer of the tile remembers the height won or lost by ledges. Every level starts again from the plain hillside without them.
#pragma once
#include <algorithm>
#include <cmath>
namespace cw::rock {
struct Cycle { float beds, hard, steeper; };  // length in beds; share of the hillside, seen from above, that is hard; how much steeper it is
inline constexpr float SEEN = 3;   // cells; a cycle shows from this length on, fully at twice this
inline constexpr Cycle CYCLE[3] = {{19.3f, 0.15f, 4}, {4.76f, 0.15f, 2}, {1, 0.25f, 1.2f}};
inline constexpr float CLIFF = 4;  // tangent of the steepest wall. Cracked rock breaks back to about this
// How far a hillside at `place` of a cycle of length 1 stands above the plain slope. It repeats, and is 0 between two cycles.
inline float step_shape(float place, float hard, float steeper) {
  float u = place - std::floor(place) - 0.5f, a = std::fabs(u), gentle = (1 - hard * steeper) / (1 - hard), v = std::min((steeper - 1) * a, (1 - gentle) * (0.5f - a)); return u < 0 ? -v : v;
}
// Height won or lost by ledges in beds of one thickness. plain: position in the stack of the hillside without ledges, m. thickness: of one bed, m.
// slope: of the plain hillside against the layers. cell, loose (cover of soil and rubble): m.
inline float ledges_of(float thickness, float plain, float slope, float cell, float loose) {
  float bed = plain, rise = std::clamp((slope - 0.1f) * 2.5f, 0.0f, 1.0f), steep = rise * rise * (3 - 2 * rise);  // flat land is covered by soil
  for (const Cycle& c : CYCLE) {
    float t = thickness * c.beds, wide = t / (slope * cell + 1e-6f), seen = std::clamp((wide - SEEN) / SEEN, 0.0f, 1.0f), bare = std::clamp(1.5f - 2 * loose / t, 0.0f, 1.0f);
    float steeper = 1 + (std::clamp(CLIFF / (slope + 1e-6f), 1.0f, c.steeper) - 1) * seen * bare * steep;
    bed += t * step_shape(bed / t, c.hard, steeper);
  }
  return bed - plain;
}
// The same where the thickness (log2 m) changes from place to place. The stack is kilometres high: its height divided by a thickness that varies a
// little would jump by hundreds of beds from cell to cell. So beds are 1, 2, 4... m thick, and one kind fades into the next.
inline float ledge(float plain, float log_thickness, float slope, float cell, float loose) {
  float k = std::floor(log_thickness), next = log_thickness - k, t = std::exp2(k), thin = ledges_of(t, plain, slope, cell, loose);
  return next > 0 ? thin + next * (ledges_of(2 * t, plain, slope, cell, loose) - thin) : thin;
}
}  // namespace cw::rock
