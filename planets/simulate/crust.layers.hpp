// The last touch on the crust: plates bend under what lies on them, squeezed layers fold, and the pile of layers tells
// which rock lies at the surface, how it slopes and how it cracks. Works on the fields that the history of the plates leaves.
#pragma once
#include <vector>
#include "crust.hpp"
namespace cw {
struct Columns {  // one value for each cell of the world
  std::vector<float> cover, start;      // sediment, m, and the year when it began to gather
  std::vector<float> worn, quiet;       // rock worn off, m; years since the last heating or folding
  std::vector<float> along_e, along_n;  // direction of the squeeze as cos and sin of twice its angle from east, times the shortening
  std::vector<float> pull;              // N/m2, weight of the slab hanging on the edge of a diving plate
  std::vector<float> sea;               // height of the sea against the rock, m, every 10 million years
  double now;                           // years since the start
  Columns(int64_t cells, double now_) : now(now_) { for (auto* v : {&cover, &start, &worn, &quiet, &along_e, &along_n, &pull}) v->resize(size_t(cells)); }
};
void bend(World&, const CrustRules&, const Columns&);
void layers(World&, const CrustRules&, const Columns&);
}  // namespace cw
