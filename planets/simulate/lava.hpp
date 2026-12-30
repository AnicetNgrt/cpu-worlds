// Lava: a store of magma under a volcano, dykes that look for the easiest way out, and flows that spread, cool, crust over and stop.
// Rules and sources: rules/vesper.md. Works on a square piece of ground of any cell size.
#pragma once
#include <cstdint>
#include <utility>
#include <vector>
namespace cw {
struct LavaRules {
  // planet
  double gravity = 18.0, air = 320;                     // m/s2, K
  double rock = 2700, mantle = 3250;                    // kg/m3: piled lava, soft rock below the crust
  double stiff = 7500, young = 6e10;                    // m, Pa: elastic part of the crust
  // lava
  double hot = 1450;                                    // K
  double conduct = 2.0, crusting = 1.69e-6;             // W/m/K; m2/s: crust = sqrt(crusting * time)
  double front = 6000, deepest = 25;                    // Pa, strength of a lobe at rest; m, thickest lobe
  double reach = 540;                                   // m for 1 m3/s, grows as rate^0.47
  double roofed = 800, tube_loss = 0.012;               // m3/s below which a channel grows a roof; metres of pressure lost per metre of tube
  double tube_end = 80e3;                               // m: 100 K of cooling at 1.2 K per km
  double spacing = 45e3, late = 0.25;                   // m from which one store gathers melt; share of the first store's melt below which no other opens
  // magma store. Pressure is counted in metres of magma
  double swell = 2e7, tear = 120;                      // m3 per metre; metres to open new rock
  double cold_tear = 1;                                 // cold rock needs this many times more on top
  double dyke_loss = 0.05, worn = 0.35, dyke_heat = 900; // metres per metre in cold rock; share of that in warm rock and in an open dyke; m
  double squeeze = 100, forget = 150e9;                 // metres of squeeze by one dyke; m3 of lava until rock forgets by e
  double pull = 0.02,  pull_way = 0.6;                  // metres per metre more for a dyke square to the stretch lines of the crust; their direction, radians from east
  double outflow = 10 * 86400.0;                        // s
  double store_depth = 4000;                            // m
  double roof = 250, roof_heat = 0.35;                  // metres of missing pressure that the roof can bear; warmth above which the roof breaks
  double spatter = 0.002, throw_speed = 80;             // share of the lava; m/s
};

struct Ground {  // n x n cells, row by row
  int n; double cell;                                   // m
  std::vector<float> height, first, loose;              // m: ground now, at the start, loose cinder on top
  std::vector<float> thick, born, way_x, way_y;         // last flow: thickness m, number of the eruption, direction it ran
  std::vector<uint8_t> cause;
  Ground(int n, double cell);
  void refine();                                        // cells half as wide
  void crop(int x, int y, int cells);                   // keep only a square from cell (x, y)
};

class Crust {  // a stiff plate on soft rock: it bends under every load of lava
 public:
  Crust(Ground& ground, const LavaRules& rules);
  void sink();
 private:
  Ground& g; LavaRules r; int step, blocks; std::vector<float> sunk; std::vector<double> bend;
};

struct Eruption { int number; double x, y, volume, away, area, fallen; };  // vent in m; m3; m from the store; m2 covered; m3 of roof that fell

class Volcano {
 public:
  double x0, y0;                                        // m, place of the store
  Volcano(Ground& ground, const LavaRules& rules, double x, double y);
  Eruption erupt(int number);                                  // waits until the pressure opens a dyke, then runs the eruption to its end
  void refine();                                        // call after the ground was refined
  void crop(int n, int x, int y);                       // call after the ground, n cells wide, was cropped from (x, y)
  double erupted = 0;                                   // m3
 private:
  void size();
  Ground& g; LavaRules r; double pressure; int count = 0;
  std::vector<float> stress, hot, loss; std::vector<std::pair<int, float>> marks; std::vector<char> seen; std::vector<int> outlet, filled;
  int lake(int from, double& left);
  double flow(const std::vector<int>& crack, int vent, double volume);
  double warmth(int i) const { return hot[i] / (hot[i] + 2.0); }  // 0 cold, 1 always hot
  void warm(double x, double y);
  void ways();
  void press(double x, double y);
  void settle(std::vector<int> cells, double steepest, bool only_loose);
  double drop_roof();
  void fountain(int cell, double volume);
};
}  // namespace cw
