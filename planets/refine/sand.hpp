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
// The sand of a planet.
Sand planet_sand(int planet);
struct Wind { double toward, moves, speed, swing = 25; };  // a season. Degrees from +x toward +y; sand it moves in a year, m2; friction speed over the threshold; spread of the direction from day to day, degrees

// Many small patches at once are faster than many threads on one, so do that in a parallel loop of your own; a single large patch uses all threads.
class SandPatch {  // n x n cells, n a power of two; its edges are joined, which does not matter beyond the reach of the steps
 public:
  int n; double cell; Sand sand;
  std::vector<float> rock, depth;  // height of the hard floor and depth of sand on it, m; (y * n + x)
  std::vector<Wind> year;                // the winds that take turns
  std::vector<std::vector<float>> load;  // how full of sand each of them was when it last blew, 1 = as over flat sand
  std::vector<float> open;               // for each cell, 0: plants, damp or water hold the sand, 1: free; empty: 1
  SandPatch(int n, double cell, Sand sand, const std::vector<Wind>& seasons);
  // Winds that differ from place to place: one for each knot, 64 cells apart, rows of n / 64 knots, joined at the edges like the patch.
  struct Knot { float x, y, rate; };         // direction, and how much it moves against the wind of `year`
  std::vector<std::vector<Knot>> winds;      // for each wind of the year; empty: the same everywhere
  std::vector<float> ripe;                   // for each knot, 0: too thin for dunes on cells of this size, 1: free to grow; empty: 1
  void blow(const std::vector<Wind>& seasons);  // from now on. In each season the wind comes from three sides, `swing` apart
  void run(int steps);       // the winds change as often as a year of them moves the sand of a step
  double uneven() const;     // spread of the depth over its mean: 0 for a flat bed, 0.6 to 1 in real dune fields rich in sand, 2 in poor ones
  SandPatch finer() const;   // the same land on cells half as wide, with the same sand in every old cell
  void settle(int passes);   // slides only
  double least_lag = 1.1;    // of the load behind the wind, in cells: a shorter one is lost between cells, and the grid would choose the direction of dunes. A longer one lets no small dune grow on the back of a big one
  double step_sand() const { return carried * cell; }  // m2 of sand that crosses a line during one step at full flux
  double total() const;      // m3
 private:
  static constexpr int EDGE = 2, PASSES = 3, KNOT = 64;
  static constexpr double HOP = 0.45;
  double unit_depth, carried; int stride;
  struct Plane { int n, stride; std::vector<float> v; float* row(int y) { return v.data() + (y + EDGE) * stride + EDGE; } void join(); };
  Plane height, cover, press, next;
  std::vector<float> new_depth, new_load;
  double clock = 0; uint64_t days = 0;   // part of the year, and steps so far
  std::vector<Plane> small, sum;
  Plane plane(int size) const;
  void lift();                         // height = rock + sand
  void shelter(int season, double ux, double uy);
  void pressure();
  void local(int season, int y0, int x0, int size, float ux, float uy, float* x, float* y, float* rate, float* grow) const;
  void step(int season);
  void move(int season, const Wind* today);  // sand in motion, then slides; no wind: only slides
};
}  // namespace cw
