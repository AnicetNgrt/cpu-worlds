#pragma once
#include <algorithm>
#include <cmath>
#include "game.h"
namespace play {
inline constexpr double PI = 3.14159265358979323846, DEG = PI / 180;
inline Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec operator-(Vec a) { return {-a.x, -a.y, -a.z}; }
inline Vec operator*(Vec a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline Vec& operator+=(Vec& a, Vec b) { return a = a + b; }
inline double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double length(Vec a) { return std::sqrt(dot(a, a)); }
inline Vec unit(Vec a) { double l = length(a); return l > 0 ? a * (1 / l) : Vec{0, 0, 1}; }
inline Vec without(Vec a, Vec n) { return a - n * dot(a, n); }  // the part of a that is square to n
inline Quat operator*(Quat a, Quat b) {
  return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
          a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
inline Quat inverse(Quat q) { return {-q.x, -q.y, -q.z, q.w}; }
inline Quat unit(Quat q) { double s = 1 / std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w); return {q.x * s, q.y * s, q.z * s, q.w * s}; }
inline Vec rotate(Quat q, Vec v) { Vec u{q.x, q.y, q.z}, t = cross(u, v) * 2; return v + t * q.w + cross(u, t); }
inline Quat about(Vec axis, double angle) { double s = std::sin(angle / 2); return {axis.x * s, axis.y * s, axis.z * s, std::cos(angle / 2)}; }
inline Quat from_axes(Vec x, Vec y, Vec z) {  // columns of a rotation
  double t = x.x + y.y + z.z; Quat q;
  if (t > 0) q = {y.z - z.y, z.x - x.z, x.y - y.x, 1 + t};
  else if (x.x > y.y && x.x > z.z) q = {1 + x.x - y.y - z.z, y.x + x.y, z.x + x.z, y.z - z.y};
  else if (y.y > z.z) q = {y.x + x.y, 1 + y.y - x.x - z.z, z.y + y.z, z.x - x.z};
  else q = {z.x + x.z, z.y + y.z, 1 + z.z - x.x - y.y, x.y - y.x};
  return unit(q);
}
inline double smoothstep(double x) { x = std::clamp(x, 0., 1.); return x * x * (3 - 2 * x); }
inline double ease(double dt, double tau) { return 1 - std::exp(-dt / tau); }

inline Vec direction(double lat, double lon) { return {std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)}; }
inline Vec east_of(Vec up) { double r = std::hypot(up.x, up.y); return r < 1e-12 ? Vec{0, 1, 0} : Vec{-up.y / r, up.x / r, 0}; }
// Level camera. Heading 0 is north, 90 degrees is east. Pitch is up from the horizon.
inline Quat looking(Vec up, double heading, double pitch) {
  Vec e = east_of(up), n = cross(up, e), h = n * std::cos(heading) + e * std::sin(heading);
  Vec f = h * std::cos(pitch) + up * std::sin(pitch), r = cross(h, up);
  return from_axes(r, cross(r, f), -f);
}
inline Quat looking_along(Vec up, Vec f) {
  Vec side = cross(f, up); double s = length(side);
  Vec r = s > 1e-9 ? side * (1 / s) : east_of(up);
  return from_axes(r, cross(r, f), -f);
}
// A point fixed to one planet's turning frame, seen from another's.
struct Hop { Quat rot; Vec shift; Vec point(Vec p) const { return rotate(rot, p) + shift; }  Vec shift_back() const { return rotate(inverse(rot), -shift); } };  // shift_back: the other centre, in the first frame
inline Hop hop(const Planets& all, int from, int to, double time) {
  Quat back_to = inverse(all.frame(to, time).rot);
  return {unit(back_to * all.frame(from, time).rot), -rotate(back_to, all.between(from, to, time))};
}
}  // namespace play
