// The ten test flights, as functions of time. Positions are east, north and height above the ground (or the sea) around the middle of face 0.
#pragma once
#include "standin.hpp"
namespace cw {
struct Key { double t, e, n, h, turn, tilt, fov, hour; };  // turn: degrees from north toward east; tilt: degrees above the horizon; fov: degrees
struct Flight { const char* name; std::vector<Key> keys; };
inline const std::vector<Flight> FLIGHTS = {
  {"dive", {{0, 0, -9e6, 2.4e7, 0, -72, 45, 11}, {4, 0, -3e5, 1.2e6, 5, -60, 50, 11}, {7, -900, -9000, 9000, 8, -28, 60, 11}, {10, 0, -60, 2, 15, -4, 65, 11}}},
  {"grass", {{0, -40, -20, 1.6, 20, -10, 65, 9}, {5, -30, 20, 1.2, 60, -14, 65, 9}, {10, 0, 40, 0.4, 10, -6, 65, 9}}},
  {"forest-edge", {{0, 40, 60, 1.7, 350, 4, 65, 16}, {5, 50, 125, 1.7, 20, 6, 65, 16}, {10, 70, 220, 1.7, 70, 8, 65, 16}}},
  {"shore", {{0, -330, -30, 1.7, 250, -6, 65, 17.3}, {5, -420, 60, 3, 280, -8, 65, 17.3}, {10, -700, 200, 40, 60, -12, 65, 17.3}}},
  {"clouds", {{0, -3000, 1500, 700, 20, 14, 65, 10}, {5, -2000, 3500, 2200, 30, 2, 65, 10}, {10, 0, 6500, 4200, 40, -10, 65, 10}}},
  {"city-day", {{0, 420, -160, 60, 125, -16, 65, 14}, {5, 560, -230, 30, 135, -10, 65, 14}, {10, 728, -300, 3, 180, 8, 65, 14}}},
  {"city-night", {{0, 728, -200, 3, 180, 6, 65, 22}, {5, 728, -330, 3, 182, 10, 65, 22}, {10, 728, -470, 90, 330, -30, 65, 22}}},
  {"zoom", {{0, 728, -120000, 60000, 0, -26.2, 60, 14}, {5, 728, -120000, 60000, 0, -26.9, 1.9, 14}, {10, 728, -120000, 60000, 0, -26.9, 0.06, 14}}},
  {"low-fast", {{0, -9000, 1200, 60, 60, -3, 70, 8}, {5, 0, 3500, 120, 50, -2, 70, 8}, {10, 9000, 9000, 900, 80, -6, 70, 8}}},
  {"night-orbit", {{0, 0, -40000, 90000, 0, -50, 60, 22}, {5, 0, -9000, 12000, 5, -40, 60, 22}, {10, 500, -1100, 400, 15, -22, 60, 22}}},
};
inline V3 sun_direction(double hour) { double a = (hour - 12) * 0.26179938779914943654, tilt = -0.42; return {std::cos(a) * std::cos(tilt), -std::sin(a) * std::cos(tilt), std::sin(tilt)}; }
inline Camera camera_at(const Flight& f, double t, const Standin& world, double& hour) {
  size_t i = 0; while (i + 2 < f.keys.size() && t > f.keys[i + 1].t) i++;
  const Key &a = f.keys[i], &b = f.keys[i + 1]; double s = std::clamp((t - a.t) / (b.t - a.t), 0.0, 1.0); s = s * s * (3 - 2 * s);
  auto line = [&](double p, double q) { return p + (q - p) * s; }; auto curve = [&](double p, double q) { return p * std::pow(q / p, s); };
  double far = std::fabs(a.n) > 20 * std::fabs(b.n) + 1000 ? -curve(-a.n, std::max(1.0, -b.n)) : line(a.n, b.n), turn = line(a.turn, b.turn) * M_PI / 180, tilt = line(a.tilt, b.tilt) * M_PI / 180; hour = line(a.hour, b.hour);
  const double R = RADIUS[PELAGOS]; double e = line(a.e, b.e) / R, n = far / R; V3 d{std::cos(n) * std::cos(e), std::cos(n) * std::sin(e), std::sin(n)}, east = unit(V3{-d.y, d.x, 0}), north = cross(d, east);
  Camera c; c.at = d * (R + std::max(0.0, world.height(d)) + curve(a.h, b.h)); V3 level = north * std::cos(turn) + east * std::sin(turn), ahead = level * std::cos(tilt) + d * std::sin(tilt);
  c.back = ahead * -1; c.right = unit(cross(ahead, d)); c.up = cross(c.right, ahead); c.fov_y = curve(a.fov, b.fov) * M_PI / 180; c.time = hour * 3600 + t; return c;
}
}  // namespace cw
