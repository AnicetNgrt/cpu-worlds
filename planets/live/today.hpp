// The ground that a player finds today on Pelagos, m over the sea, with its volcanoes, craters, lakes and rivers; under water its bed. at: from the middle of the world, in the game's axes.
// Asks the game's own code, some 0.1 ms a point. Build with -DWITH_DUNES -DWITH_CRATERS -ffp-contract=off and the game's maps named as in its settings.
#pragma once
#include <algorithm>
#include <memory>
#include "core.h"
#include "frame.hpp"
#include "terrain.hpp"
namespace peri { using namespace std; }
#include "simd.hpp"
#include "ranges.hpp"
#include "erosion.hpp"
#include "craters.hpp"
#include "dunes.hpp"
namespace cw::live {
inline double today(const V3& at) {
  static thread_local auto frame = std::make_unique<peri::geo::Frame>(); const V3 p = unit(at) * 10.0178; frame->init(0, p.x, p.y, p.z);
  return frame->scalarHeight * 1e6 - 7790 - std::max(-double(frame->bedOffset), frame->riverWet > 0.5 ? double(frame->riverDepth) : 0.0);
}
}  // namespace cw::live
