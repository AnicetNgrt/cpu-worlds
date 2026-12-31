// Direct sun on a slope in each month, against level ground, for a small region of the live Pelagos. The sun is the one the player sees.
//   live::SlopeSun sun(square, live::climate_rules());
//   double a = sun.on(gx, gy, month);          gx, gy: rise per metre along the square's x and y. month 0-11, 0 is the first month after midwinter in the north, as in the planet run
//   double b = sun.on(gx, gy, 5, 8);           mean of months 5 to 8, weighed by how much sun they have
// 1 is as much as level ground gets. Shade of other land is not in it; simulate/local_climate.cpp counts it.
#pragma once
#include <vector>
#include "frame.hpp"
#include "squares.hpp"
namespace cw::live {
struct SlopeSun {
  struct Ray { float x, y, z; };  // toward the sun, in the square's axes and up
  std::vector<Ray> sky[12]; double level[12] = {}, latitude;
  SlopeSun(const Square& s, const ClimateRules& r) {
    const V3 up{s.c[0], s.c[1], s.c[2]}, ax{s.e[0], s.e[1], s.e[2]}, ay{s.f[0], s.f[1], s.f[2]}, north = unit(AXIS - up * dot(AXIS, up)), east = cross(AXIS, up) * (1 / std::sqrt(dot(cross(AXIS, up), cross(AXIS, up)))); latitude = std::asin(dot(AXIS, up));
    for (int m = 0; m < 12; m++) for (int k = 0; k < 48; k++) {
      const double d = std::asin(-std::sin(r.tilt * M_PI / 180) * std::cos(M_PI / 6 * (m + 0.83))), h = 2 * M_PI * (k + 0.5) / 48; const V3 q = east * (-std::cos(d) * std::sin(h)) + north * (std::sin(d) * std::cos(latitude) - std::cos(d) * std::sin(latitude) * std::cos(h)) + up * (std::sin(d) * std::sin(latitude) + std::cos(d) * std::cos(latitude) * std::cos(h));
      const double z = dot(q, up); if (z > 0.01) sky[m].push_back({float(dot(q, ax)), float(dot(q, ay)), float(z)}), level[m] += z;
    }
  }
  template <class Open> double sum(double gx, double gy, int m, Open open) const { double s = 0; const double up = 1 / std::sqrt(1 + gx * gx + gy * gy); for (const Ray& q : sky[m]) if (open(q)) s += std::max(0.0, up * (q.z - gx * q.x - gy * q.y)); return s; }
  double on(double gx, double gy, int first, int last = -1) const { double a = 0, b = 0; for (int m = first; m <= std::max(first, last); m++) a += sum(gx, gy, m, [](const Ray&) { return true; }), b += level[m]; return a / b; }
};
}  // namespace cw::live
