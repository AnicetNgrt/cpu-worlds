// The plates of the live Pelagos and how they moved. Every place near a border, now or long ago, was pushed or torn there.
// Include after core.h and terrain.hpp of the game. In the game's axes.
#pragma once
#include "../simulate/plates.hpp"
namespace cw::live {
using namespace drift; namespace lith = peri::geo::lithosphere;
inline const std::vector<Plate>& plates() { static const std::vector<Plate> all = [] { std::vector<Plate> v; for (auto& k : lith::knots) v.push_back({unit({double(k[0]), double(k[1]), double(k[2])}), V3{double(k[3]), double(k[4]), double(k[5])} * (1 / 4096.)}); return v; }(); return all; }
}  // namespace cw::live
