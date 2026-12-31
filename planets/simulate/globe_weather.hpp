// Reference cloud columns from PERI_CLOUD_GLOBE for the offline atlas packer.
#pragma once
#include <cstdint>
#include <vector>
namespace cw {
struct GlobeSky { float low = 0, high = 0, icy = 0; int32_t kind = 0; };  // share of the ground that a look from above finds covered by the clouds below and above 5 km; optical depth of those above where they cover it; heaps, open cells, closed cells, streets
std::vector<GlobeSky> globe_weather(int64_t cells);  // over the middle of every cell of six faces of cells x cells
}
