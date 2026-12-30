// Waves, cliffs, sand and mud along a shore. The rules and their sources: planets/rules/pelagos.md, "Coasts and water".
#pragma once
#include <cmath>
#include <vector>
namespace cw {
// One kind of weather at sea. Waves come from `from`, counted from east toward north, in radians.
struct SeaState { double from, height, period, level, share; };  // significant height m, peak period s, water level m, share of the year

// A piece of coast on a flat square grid, heights from mean sea level, row 0 in the south.
struct Coast {
  int nx, ny; double cell, gravity, tide;  // m, m/s2, m between low and high water
  std::vector<SeaState> climate;
  std::vector<float> rock, mud, sand, hardness;           // top of solid rock m; thickness of mud and of sand m; 0-1
  std::vector<float> wave_height, power, drift_x, drift_y;  // made by waves(): mean height m, power lost W/m2, and its direction
  std::vector<float> grain;                               // middle sand grain, mm
  struct Mouth { int at; double load; };                  // where a river meets the sea, and the m3 of sand and mud it leaves there each year
  std::vector<Mouth> mouths;
  std::vector<float> swash;                               // highest wash that reached this cell, m
  Coast(int nx, int ny, double cell);
  double ground(int i) const { return double(rock[i]) + mud[i] + sand[i]; }
  void waves();              // the wave field over the present ground
  void run(double years);    // waves cut, carry and lay down
  // What finer levels need to draw the shore. Made by outline().
  std::vector<float> shore, shore_time;    // distance to the still water line, m, positive at sea; s a wave needs to reach it
  std::vector<float> cliff, wash, beach;  // at the nearest shore: height of the land behind it, m; highest reach of waves, m; share of sand, 0-1
  void outline();
  struct { double cut = 0, to_sand = 0, to_mud = 0, washed_out = 0; } moved;  // m3
 private:
  void deltas(double years, int turn);
  struct Sea { std::vector<float> flux, total, high, p, x, y, hit, swash; };  // one kind of weather
  std::vector<Sea> seas;
  std::vector<float> stood, top, notch, hit;  // ground at the start m, cliff top m, share of the cell already cut, power on the cliff W/m
  void cut(double years); void carry(double years); void settle(double years); void slide();
};

// Sea made by wind of speed u (m/s, at 10 m) over `fetch` metres of deep water: JONSWAP growth up to the full sea of Pierson and Moskowitz.
struct WindSea { double height, period; };
inline WindSea wind_sea(double u, double fetch, double g) {
  double x = g * fetch / (u * u);
  return {std::fmin(0.0016 * std::sqrt(x), 0.243) * u * u / g, std::fmin(0.2857 * std::cbrt(x), 8.13) * u / g};
}
// A year of weather from the usual strongest wind and how much it turns (0 to 1).
std::vector<SeaState> sea_climate(double wind_x, double wind_y, double turn, double fetch, double tide, double g);
}  // namespace cw
