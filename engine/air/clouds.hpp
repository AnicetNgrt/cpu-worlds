// Clouds as volumes. Only for engine/air.
#pragma once
#include <atomic>
#include "weather.hpp"
namespace cw {
struct AirState;
inline constexpr int CELL = 4, CELLS_X = WIDTH / CELL, CELLS_Y = HEIGHT / CELL;  // cells of 4 x 4 pixels
inline constexpr int SCALES = 7;
struct Haul { F16 light[3], left, front, back; };  // light of the clouds with the air in front, share of light let through, where cloud starts and ends (metres)
struct Veil { F16 share, cover; };
struct Grid { int step, nx, ny; std::vector<std::atomic<uint8_t>> done; std::vector<float> nodes; };  // rays every `step` pixels, computed 4 x 4 at once
struct Clouds {
  CloudKind kind{}; float R = 1; bool any = false;
  std::vector<uint32_t> bumps, drifts;  // blocks of round bumps and of formless drifts that repeat, evenly spread over 0..1
  std::vector<uint32_t> map;            // weather on the six faces of a cube
  // for one picture
  double turn = 0; F3 up, toward, upward; float axes[3][3], shift[SCALES][3], scale[SCALES], along[SCALES], street_shift = 0, co = 1, si = 0, h = 0, r = 1;
  Grid grids[2]; std::vector<std::atomic<uint8_t>> cell_done; std::vector<float> cells, fronts;
  void open(int planet, Pool& pool);
  void begin(const AirState& s);
  Haul march(const AirState& s, V16 d, F16 from, F16 until, float width) const;          // along rays from the camera
  F16 shade(const AirState& s, F16 x, F16 y, F16 z, F16 width) const;                    // share of sunlight let through to a point
  Veil veil(F16 x, F16 y, F16 z, V16 d, F16 height, F16 rise, F16 spread) const;        // share of cloud met along d from below, smoothly
  F16 cover(F16 x, F16 y, F16 z) const;                                                  // share of the sky covered above a point
  Haul pixels(const AirState& s, F16 px, F16 py) const;                                  // all cloud seen through these pixels
  void want(const AirState& s, int cell) const;                                          // makes the pixels of a cell ready
  const float* node(const AirState& s, int level, int x, int y) const;
  void span_of(float near, float far, float& from, float& until) const;
};
}  // namespace cw
