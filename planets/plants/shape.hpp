// Plants as triangles, in metres, z up, foot at the origin. Same input, same output, on every machine.
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
#include "../state/sphere.hpp"
namespace cw::plants {
struct F3 { float x = 0, y = 0, z = 0; };
inline F3 operator+(F3 a, F3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline F3 operator-(F3 a, F3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline F3 operator*(F3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(F3 a, F3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline F3 cross(F3 a, F3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(F3 a) { return std::sqrt(dot(a, a)); }
inline F3 unit(F3 a) { float l = length(a); return l > 1e-12f ? a * (1 / l) : F3{0, 0, 1}; }
inline F3 aside(F3 d) { return unit(std::fabs(d.z) < 0.9f ? cross({0, 0, 1}, d) : cross({1, 0, 0}, d)); }  // some direction square to d
inline F3 turn(F3 v, F3 axis, float angle) { float c = std::cos(angle), s = std::sin(angle); return v * c + cross(axis, v) * s + axis * (dot(axis, v) * (1 - c)); }

// What a triangle is made of. The materials function turns it, with `amount`, into colour and light behaviour.
enum Part : uint8_t { BARK, LEAF, NEEDLE, BLADE, STRAW, EAR };  // amount: BARK radius in mm, others 0-255 from old and dry to fresh
struct Mesh {
  std::vector<F3> at, normal; std::vector<uint32_t> index; std::vector<Part> part; std::vector<uint8_t> amount, sky;  // one part and amount per triangle. sky: share of open sky at each point, 0-255, for light from all around
  uint8_t open = 255;  // sky of the points that come next
  uint32_t point(F3 p, F3 n) { at.push_back(p); normal.push_back(n); sky.push_back(open); return uint32_t(at.size() - 1); }
  void triangle(uint32_t a, uint32_t b, uint32_t c, Part p, uint8_t v) { index.insert(index.end(), {a, b, c}); part.push_back(p); amount.push_back(v); }
  size_t bytes() const { return at.size() * 25 + index.size() * 4 + part.size() * 2; }
};
// Which of many equal things a coarser version keeps: a fixed order, so that finer versions only add.
inline float rank(uint64_t a, uint64_t b) { return float(mix(a * 0x9e3779b97f4a7c15ull ^ b) >> 40) * 0x1p-24f; }
}  // namespace cw::plants
