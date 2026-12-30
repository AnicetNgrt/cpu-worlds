// The simulated planet Vesper as the live game sees it: the same place on both, the same middle height, and the places where the old ground stays.
#pragma once
#include <algorithm>
#include <cmath>
#include <fstream>
#include <string>
#include <vector>
#include "../state/world.hpp"
namespace live {
constexpr int BODY = 3; constexpr double RADIUS_M = 14e6, MIDDLE = 8024;  // m: middle height of the live planet. Its open lava stands at 7878 m, so that stays right as well
struct Place { double x, y, z, radius; };                                  // unit vector in the game's axes, m
inline double unit(double x) { return std::clamp(x, 0.0, 1.0); }
inline double smooth(double x) { x = unit(x); return x * x * (3 - 2 * x); }
struct Places {
  std::vector<Place> all;
  explicit Places(const std::string& path) { std::ifstream f(path); if (!f) throw std::runtime_error("cannot read " + path); for (Place p; f >> p.x >> p.y >> p.z >> p.radius;) all.push_back(p); }
  double far(const Place& p, cw::V3 d) const { return std::acos(std::clamp(d.x * p.x + d.y * p.y + d.z * p.z, -1.0, 1.0)) * RADIUS_M; }
  double keeps(cw::V3 d) const { double k = 0; for (auto& p : all) k = std::max(k, smooth(2 - far(p, d) / p.radius)); return k; }  // 1: the old ground, up to the radius; 0: the new one, from twice the radius
  bool within(cw::V3 d, double more) const { for (auto& p : all) if (far(p, d) < p.radius + more) return true; return false; }
};
inline cw::V3 swapped(cw::V3 d) { return {d.x, d.z, d.y}; }  // the game turns around y, the simulation around z
struct Land {
  cw::World world; const cw::Grid& g; std::span<float> ground; double raise;  // m, from heights of the simulation to heights of the game
  Land(const std::string& data, int level) : world(data, cw::VESPER, level), g(world.grid), ground(world.field("ground")) { std::vector<float> h(ground.begin(), ground.end()); std::nth_element(h.begin(), h.begin() + int64_t(h.size() / 2), h.end()); raise = MIDDLE - h[h.size() / 2]; }
  template <class Get> double at(cw::V3 d, Get get) const {  // between the cells; d in the axes of the simulation
    cw::FacePoint f = cw::locate(d); double x = (f.a + 1) * double(g.n) / 2 - 0.5, y = (f.b + 1) * double(g.n) / 2 - 0.5, i = std::floor(x), j = std::floor(y), s = 0;
    for (int k = 0; k < 4; k++) s += (k % 2 ? x - i : 1 - x + i) * (k / 2 ? y - j : 1 - y + j) * get(g.index(cw::wrap(g.n, {f.face, int64_t(i) + k % 2, int64_t(j) + k / 2}))); return s;
  }
};
}  // namespace live
