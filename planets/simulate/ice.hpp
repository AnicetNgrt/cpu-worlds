// Glaciers and ice sheets: ice piles up where more snow falls than melts, flows by Glen's law and by sliding, grinds its bed,
// carries the stones and drops them where it melts. For a planet (six faces of the cube) or for one square region.
// Formulas, sources and checks: rules/pelagos.md, "Ice".
#pragma once
#include <vector>
#include "../refine/snow.hpp"
#include "../state/world.hpp"
namespace cw::ice {
inline constexpr float DENSITY = 917;             // kg/m3
inline constexpr float SOFTNESS = 7.57e-17f;      // Glen's A at the melting point, 1/(Pa3 year) (Cuffey and Paterson 2010)
inline constexpr float SLIDING = 2.7e-9f;         // m/year for each Pa2 of drag, on a thawed bed: 60 m/year at 1.5 bar
inline constexpr float FASTEST = 2000;            // m/year, about the quickest steady glaciers on Earth
inline constexpr float WEAR = 2.7e-7f;            // bed lost = WEAR * sliding^2, m/year (Herman and others 2015), rock of hardness 0.5
inline constexpr float CLIMBS = 1.5f;             // where the bed rises this many times steeper than the ice falls, water under it freezes, stones settle and wear ends (Alley and others 2003)
inline constexpr float REACHES = 300;             // m: stiff ice pushes and pulls its neighbours over 1 to 3 times its thickness, so its speed evens out over that way (Kamb and Echelmeyer 1986)
inline constexpr float STAYS = 0.25f;             // share of the dropped load that is too coarse for the meltwater and stays as moraine
inline constexpr float LAPSE = 0.006f;            // K/m
inline constexpr float REFREEZE = 159;            // K: summer water that freezes again in the snow warms it by its share of the snow times this (334 kJ/kg over 2.1 kJ/kg K)

struct Climate { std::vector<float> warmth, swing, rain, wind_e, wind_n, wind_turn, latitude, height; };  // warmth holds at `height`, K and m

// Square patches with a rim of 2 cells. Cell i = ((face * W) + y + 2) * W + x + 2 with W = n + 4.
class Sheet {
 public:
  int faces, n, W; float gravity, cell; size_t size;
  std::vector<float> bed, ice, loose, hardness;   // m (bed includes loose), m, m, 0-1
  std::vector<float> load;                        // m of rock carried by the ice of a cell
  std::vector<float> gain, soaked;                // m of ice a year; share of the year's snow that melts
  std::vector<float> slide, speed_e, speed_n;     // m/year: along the bed; at the surface
  std::vector<float> crevasse, crevasse_direction, worn;  // m deep; degrees from east toward north; m of rock ground off so far
  Climate air; std::vector<snow::Frame> frame;
  double gone_to_rivers = 0, melted = 0, fallen = 0, drifted = 0;  // m3, since the start; the last is the error of the solver

  Sheet(int size, float cell, float gravity);     // a region; ice and stones that reach its edge leave
  explicit Sheet(const Grid& grid);               // a planet
  int at(int face, int x, int y) const { return (face * W + y + 2) * W + x + 2; }
  void weather(float colder);                     // new yearly gain on the present surface, `colder` K below today
  // Runs `years` of ice. The rock wears `hurry` times faster, because ice settles in 1,000 years and valleys take 100,000.
  void run(double years, double hurry);
  void calve();                                   // ice that floats breaks off
  void finish();                                  // surface speeds and crevasses
 private:
  static constexpr int SWEEPS = 30;
  std::vector<float> xx, xy, yy, area, qx, qy, kx, ky, surface;  // shape of the cells; ice through the sides, m3/year; the same for each metre of height between them; m
  std::vector<float> thaw, dropped, next_ice, next_load, share, give;
  std::vector<float> cut;                         // 1 where ice has stood, or a wall has fallen since
  std::vector<std::pair<int, int>> rim;           // rim cell, cell it copies
  bool planet; float chill = 0;
  struct Motion; Motion motion(int i) const;
  void copy_rim(std::vector<float>& v) const;
  void flow();                                    // fills kx, ky, and the part of qx, qy that comes from cells with slanted sides
  void settle_surface(float dt);                  // completes qx, qy
  void grind(double years);
  void crumble();
  void allocate();
  template <class F> void each(F f) const;
  template <class F> void busy(F f) const;
  void find_spans(int steps);
  std::vector<std::pair<int, int>> spans;         // of each row: the part with ice, from and to
  int workers = 1;                                // threads worth waking for so many cells
};
}  // namespace cw::ice
namespace cw { void ice_sheets(World& world, double years); }  // reads ground, warmth, warmth_swing, rain, wind_*; writes ice, ice_flow_*, ground, loose
