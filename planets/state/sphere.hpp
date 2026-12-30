// The cube pushed onto a sphere: tile addresses, positions, neighbours. Used by everything in planets/ and by the engine.
#pragma once
#include <cmath>
#include <cstdint>
namespace cw {
struct V3 { double x, y, z; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double length(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 unit(V3 a) { return a * (1 / length(a)); }

enum Planet : uint8_t { PELAGOS, AURELIA, CINDER, VESPER, GLACIA, EARTH, MOON, MARS, PLANETS };  // the last three hold measured land, to compare with
inline constexpr double RADIUS[PLANETS] = {10'000'000, 16'000'000, 1'420'000, 14'000'000, 11'000'000, 6'371'000, 1'737'400, 3'389'500};
inline constexpr const char* NAME[PLANETS] = {"pelagos", "aurelia", "cinder", "vesper", "glacia", "earth", "moon", "mars"};

// Faces: 0 +X, 1 -X, 2 +Y, 3 -Y, 4 +Z (north), 5 -Z. The planet turns around Z. U grows with x, V with y, U × V points out.
inline constexpr V3 FACE_N[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
inline constexpr V3 FACE_U[6] = {{0, 1, 0}, {0, -1, 0}, {-1, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 1, 0}};
inline constexpr V3 FACE_V[6] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}};

// a, b in [-1, 1] across the face. Equal steps are equal angles, so cell areas differ by at most 1.41.
inline V3 direction(int face, double a, double b) {
  const double q = 0.78539816339744830962;
  return unit(FACE_N[face] + FACE_U[face] * std::tan(q * a) + FACE_V[face] * std::tan(q * b));
}
struct FacePoint { int face; double a, b; };
inline FacePoint locate(V3 d) {
  double ax = std::fabs(d.x), ay = std::fabs(d.y), az = std::fabs(d.z);
  int f = ax >= ay && ax >= az ? (d.x > 0 ? 0 : 1) : ay >= az ? (d.y > 0 ? 2 : 3) : (d.z > 0 ? 4 : 5);
  double n = dot(d, FACE_N[f]);
  const double q = 1.27323954473516268615;
  return {f, q * std::atan(dot(d, FACE_U[f]) / n), q * std::atan(dot(d, FACE_V[f]) / n)};
}

// A face at `level` has 256 << level cells along each side. Global cell numbers run 0 .. n-1.
struct Cell { int face; int64_t x, y; };
inline V3 cell_direction(int64_t n, Cell c) { return direction(c.face, (2 * c.x + 1) / double(n) - 1, (2 * c.y + 1) / double(n) - 1); }

// Names a cell that may lie outside its face by its real owner. Two sides out at once (a cube corner) has no owner:
// the nearest cell across the x side is given.
inline Cell wrap(int64_t n, Cell c) {
  bool ox = c.x < 0 || c.x >= n, oy = c.y < 0 || c.y >= n;
  if (!ox && !oy) return c;
  if (ox && oy) { c.y = c.y < 0 ? 0 : n - 1; oy = false; }
  int64_t out = ox ? (c.x < 0 ? -1 - c.x : c.x - n) : (c.y < 0 ? -1 - c.y : c.y - n);  // cells beyond the edge, from 0
  int64_t along = ox ? c.y : c.x;
  V3 side = ox ? FACE_U[c.face] * (c.x < 0 ? -1 : 1) : FACE_V[c.face] * (c.y < 0 ? -1 : 1);
  V3 run = ox ? FACE_V[c.face] : FACE_U[c.face];
  int f = 0;
  while (dot(FACE_N[f], side) < 0.5) f++;
  auto put = [&](V3 axis) -> int64_t {  // coordinate on the new face along one of its axes
    double in = dot(axis, FACE_N[c.face]), al = dot(axis, run);
    if (in > 0.5) return n - 1 - out;
    if (in < -0.5) return out;
    return al > 0 ? along : n - 1 - along;
  };
  return {f, put(FACE_U[f]), put(FACE_V[f])};
}

// The only allowed source of chance: a tiny disturbance at the start of a simulation. Same place, same value, on every machine.
inline uint64_t mix(uint64_t h) { h ^= h >> 30; h *= 0xbf58476d1ce4e5b9ull; h ^= h >> 27; h *= 0x94d049bb133111ebull; return h ^ (h >> 31); }
inline double disturbance(uint64_t seed, int face, int64_t x, int64_t y) {  // in [-1, 1)
  return double(int64_t(mix(mix(mix(seed + 0x9e3779b97f4a7c15ull * (face + 1)) ^ uint64_t(x)) ^ uint64_t(y) * 0x9e3779b97f4a7c15ull))) * 0x1p-63;
}
}  // namespace cw
