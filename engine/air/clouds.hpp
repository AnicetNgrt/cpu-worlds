// Clouds as volumes. Only for engine/air.
#pragma once
#include <atomic>
#include "weather.hpp"
namespace cw {
struct AirState;
inline constexpr int CELL = 4, CELLS_X = WIDTH / CELL, CELLS_Y = HEIGHT / CELL, NODES_X = CELLS_X / 4 + 1, NODES_Y = (CELLS_Y + 4) / 4;  // cells of 4 x 4 pixels; nodes at their corners, computed 4 x 4 at once
struct Haul { F16 light[3], left, front, back; };  // light of the clouds with the air in front, share of light let through, where cloud starts and ends (metres)
struct Clouds {
  CloudKind kind{}; float R = 1; bool any = false;
  std::vector<uint16_t> bumps;   // a block of round bumps that repeats, evenly spread over 0..1
  std::vector<uint32_t> map;     // weather on the six faces of a cube
  // for one picture
  double turn = 0; F3 up, toward; float axes[3][3], shift[4][3], scale[4], co = 1, si = 0, h = 0, r = 1;
  std::vector<std::atomic<uint8_t>> node_done, cell_done; std::vector<float> nodes, cells, fronts;
  void open(int planet, Pool& pool);
  void begin(const AirState& s);
  Haul march(const AirState& s, V16 d, F16 from, F16 until, float width) const;          // along rays from the camera
  F16 shade(const AirState& s, F16 x, F16 y, F16 z, F16 width) const;                    // share of sunlight let through to a point
  Haul pixels(const AirState& s, F16 px, F16 py) const;                                  // all cloud seen through these pixels
  void want(const AirState& s, int cell) const;                                          // makes the pixels of a cell ready
  void node_block(const AirState& s, int block) const;
};
}  // namespace cw
