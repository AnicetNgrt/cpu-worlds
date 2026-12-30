// Dunes grown from a nearly flat bed of sand by the wind. The rule behind every sandy or snowy spot, on every planet.
// The wind presses hardest just upwind of a crest, moving sand needs a distance (`lag`) to follow the wind, steep faces slide.
// Each step reads only nearby cells, so a patch with enough margin gives the same dunes whichever tile asks for it.
#pragma once
#include <array>
#include <cstdint>
#include <vector>
namespace cw {
struct Sand {  // what the planet gives
  double gravity = 9.81, air = 1.2, grain_density = 2650, grain = 0.00025;  // m/s2, kg/m3, kg/m3, m
  double layer = 1500;       // height of the mixed air layer, m: dunes cannot grow longer than a few times this
  double rest = 0.65;        // tangent of the resting angle, 33 degrees
  double threshold() const;  // friction speed of the wind at which grains keep moving, m/s
  double lag() const;        // distance the sand flux needs to follow the wind, m
  double flux(double friction_speed) const;  // sand moved by a steady wind over flat sand, m2/s of settled sand
};
struct Wind { double toward, share, speed; };  // degrees from +x toward +y; share of the sand it moves; friction speed over the threshold

class SandPatch {  // n x n cells, n a power of two; its edges are joined, which does not matter beyond the reach of the steps
 public:
  int n; double cell; Sand sand;
  std::vector<float> rock, depth;  // height of the hard floor and depth of sand on it, m; (y * n + x)
  std::vector<float> air;          // sand in motion, 1 = as much as the wind carries over flat sand
  SandPatch(int n, double cell, Sand sand);
  void step(const Wind& w);  // one bed step
  void run(const std::vector<Wind>& year, int steps, int turn);  // the winds of the year in turn, `turn` steps for a whole year
  void settle(int passes);   // slides only
  double step_sand() const { return carried * cell; }  // m2 of sand that crosses a line during one step at full flux
  double total() const;      // m3, sand on the ground and in motion
 private:
  static constexpr int EDGE = 2, PASSES = 3;
  static constexpr double HOP = 0.45;
  double unit_depth, carried; int stride;
  struct Plane { int n, stride; std::vector<float> v; float* row(int y) { return v.data() + (y + EDGE) * stride + EDGE; } void join(); };
  Plane height, cover, press, next, goal, vx, vy, fx, fy;
  std::vector<Plane> small, sum;
  Plane plane(int size) const;
  void shelter(double ux, double uy);
  void pressure();
  void slide();
};
}  // namespace cw
