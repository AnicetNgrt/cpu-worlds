// A square of land worked out as a whole: water gathers and cuts, drops its load, steep ground slides, soil creeps. For land that is stored,
// so it may take minutes. The big shape is given and kept, everything smaller follows from the rules in simulate/river_rules.hpp.
#pragma once
#include <vector>
namespace cw {
struct Region {
  int n; double cell;                 // cells across, m
  double keep = 15000;                 // m, shapes wider than this stay as given
  double runoff = 0.4, gravity = 9.81;  // m/year, m/s2
  double years = 20e6;                // how long water works on the first, coarse land
};
// shape: n x n heights in m. hardness: 0 to 1, or empty for even rock. Cells below `sea` are water and stay. The edge stays.
std::vector<float> grow(const Region&, const std::vector<float>& shape, const std::vector<float>& hardness, float sea);
}
