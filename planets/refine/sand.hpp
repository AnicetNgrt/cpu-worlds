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
struct Wind { double toward, moves, speed; };  // degrees from +x toward +y; sand it moves in a year, m2; friction speed over the threshold

// One thread for each patch: many patches at once are far faster than many threads on one.
class SandPatch {  // n x n cells, n a power of two; its edges are joined, which does not matter beyond the reach of the steps
 public:
  int n; double cell; Sand sand;
  std::vector<float> rock, depth;  // height of the hard floor and depth of sand on it, m; (y * n + x)
  std::vector<Wind> year;                // the winds that take turns
  std::vector<std::vector<float>> load;  // how full of sand each of them was when it last blew, 1 = as over flat sand
  SandPatch(int n, double cell, Sand sand, std::vector<Wind> year);
  void run(int steps);       // the winds change as often as a year of them moves the sand of a step
  SandPatch finer() const;   // the same land on cells half as wide, with the same sand in every old cell
  void settle(int passes);   // slides only
  double step_sand() const { return carried * cell; }  // m2 of sand that crosses a line during one step at full flux
  double total() const;      // m3
 private:
  static constexpr int EDGE = 2, PASSES = 3;
  static constexpr double HOP = 0.45;
  double unit_depth, carried; int stride;
  struct Plane { int n, stride; std::vector<float> v; float* row(int y) { return v.data() + (y + EDGE) * stride + EDGE; } void join(); };
  Plane height, cover, press, next;
  std::vector<float> new_depth, new_load;
  double clock = 0;                      // part of the year
  std::vector<Plane> small, sum;
  Plane plane(int size) const;
  void lift();                         // height = rock + sand
  void shelter(double ux, double uy);
  void pressure();
  void step(int wind);
  void move(int wind);                 // sand in motion, then slides; -1: only slides
};
}  // namespace cw
