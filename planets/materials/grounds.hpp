// Well-known grounds, to test and to look at.
#pragma once
#include <cstring>
#include "material.hpp"
namespace cw::material {
inline constexpr const char* GROUNDS[] = {"river_pebbles", "gravel", "scree", "beach_sand", "gravelly_sand", "red_sand", "mud", "farm_soil", "granite", "granite_snow", "basalt", "sandstone", "snow", "moon", "wet_sand", "shale_beds", "desert_rock", "old_ice", "young_ice", "sulphur", "warm_lava", "new_lava", "meadow", "mossy_rock", "pale_sandstone", "yellow_sandstone", "orange_sandstone", "red_sandstone", "slate", "schist", "marble", "forest_soil", "laterite", "old_snow", "pack_ice", "thin_ice", "wet_rock"};
inline constexpr float PALE = 4, YELLOW = 28, ORANGE = 60, RED = 12;  // heights in the stack of layers where sandstone has that colour, see KIND
inline bool ground(const char* name, Spot& s) {
  auto is = [&](const char* n) { return !strcmp(name, n); };
  auto set = [](auto& to, float v) { to = to * 0 + v; };
  auto loose = [&](int rock, float mm, float sorting, float roundness) { s.rock = I{} + rock; set(s.loose, 3); set(s.grain, std::log2(mm)); set(s.sorting, sorting); set(s.roundness, roundness); set(s.surface_age, 9); };
  set(s.warmth, 285); set(s.rain, 600); set(s.wind_e, 7); set(s.wind_n, 3);
  if (is("river_pebbles")) loose(3, 40, 0.75f, 1);
  else if (is("gravel")) loose(8, 14, 0.5f, 0.35f);
  else if (is("scree")) { loose(1, 90, 0.45f, 0); set(s.surface_age, 12); }
  else if (is("beach_sand")) { loose(6, 0.4f, 0.9f, 0.8f); set(s.surface_age, 3); }
  else if (is("gravelly_sand")) { loose(6, 0.7f, 0.3f, 0.6f); set(s.surface_age, 14); set(s.warmth, 290); }
  else if (is("red_sand")) { loose(6, 0.3f, 0.95f, 0.9f); set(s.surface_age, 17); set(s.warmth, 298); set(s.rain, 100); }
  else if (is("mud")) { loose(7, 0.01f, 0.8f, 0.5f); set(s.loose, 0.4f); s.cause = I{} + 5; }
  else if (is("farm_soil")) { loose(7, 0.05f, 0.3f, 0.3f); set(s.soil, 0.4f); set(s.surface_age, 13); }
  else if (is("granite") || is("granite_snow")) { s.rock = I{} + 1; set(s.surface_age, 10); set(s.crack_spacing, 0.5f); set(s.crack_direction, 25); set(s.loose, 0.003f); set(s.grain, 1); set(s.lichen, 0.15f); if (is("granite_snow")) { set(s.snow, 0.01f); set(s.warmth, 265); } }
  else if (is("basalt")) { s.rock = I{} + 2; set(s.surface_age, 8); set(s.crack_spacing, -0.7f); set(s.crack_direction, 60); }
  else if (is("sandstone")) { s.rock = I{} + 6; set(s.surface_age, 12); set(s.crack_spacing, 1); }
  else if (is("snow")) { s.rock = I{} + 1; set(s.snow, 1); set(s.warmth, 262); set(s.snow_age, 5); }
  else if (is("moon")) { loose(17, 0.07f, 0.1f, 0.1f); set(s.warmth, 250); set(s.rain, 0); set(s.surface_age, 29); s.cause = I{} + 3; }
  else if (is("wet_sand")) { loose(6, 0.4f, 0.9f, 0.8f); set(s.surface_age, 3); set(s.wetness, 1); }
  else if (is("shale_beds")) { s.rock = I{} + 7; set(s.surface_age, 9); set(s.crack_spacing, -1); set(s.bed_thickness, -3); set(s.bed_height, 100); }
  else if (is("desert_rock")) { s.rock = I{} + 11; set(s.surface_age, 17); set(s.rain, 40); set(s.warmth, 297); set(s.crack_spacing, 0.4f); }
  else if (is("old_ice")) { s.rock = I{} + 1; set(s.ice, 80); set(s.surface_age, 12); set(s.warmth, 265); }
  else if (is("young_ice")) { s.rock = I{} + 1; set(s.ice, 3); set(s.surface_age, 1); set(s.warmth, 265); }
  else if (is("sulphur")) { s.rock = I{} + 2; set(s.surface_age, 5); set(s.sulphur, 0.6f); set(s.heat, 350); s.cause = I{} + 2; }
  else if (is("warm_lava")) { s.rock = I{} + 2; set(s.surface_age, 0); set(s.melt, 0.8f); set(s.heat, 900); s.cause = I{} + 2; }
  else if (is("new_lava")) { s.rock = I{} + 2; set(s.surface_age, 0); set(s.melt, 1); set(s.heat, 1450); s.cause = I{} + 2; }
  else if (is("meadow")) { loose(7, 0.05f, 0.3f, 0.3f); set(s.soil, 0.4f); set(s.cover, 0.8f); set(s.plant_health, 0.8f); s.plant = I{} + 5; }
  else if (is("mossy_rock")) { s.rock = I{} + 1; set(s.surface_age, 12); set(s.rain, 2000); set(s.lichen, 0.5f); set(s.crack_spacing, 0.5f); set(s.wetness, 0.6f); }
  else if (is("pale_sandstone") || is("yellow_sandstone") || is("orange_sandstone") || is("red_sandstone")) {
    s.rock = I{} + 6; set(s.surface_age, 9); set(s.rain, 200); set(s.crack_spacing, 1); set(s.bed_thickness, -1); set(s.bed_height, is("pale_sandstone") ? PALE : is("yellow_sandstone") ? YELLOW : is("orange_sandstone") ? ORANGE : RED);
  }
  else if (is("slate")) { s.rock = I{} + 5; set(s.surface_age, 8); set(s.crack_spacing, -1); set(s.bed_thickness, -4); }
  else if (is("schist")) { s.rock = I{} + 4; set(s.surface_age, 10); set(s.crack_spacing, 0); set(s.bed_thickness, -4); }
  else if (is("marble")) { s.rock = I{} + 21; set(s.surface_age, 12); set(s.crack_spacing, -1); }
  else if (is("forest_soil")) { loose(7, 0.05f, 0.3f, 0.3f); set(s.soil, 0.6f); set(s.surface_age, 13); set(s.warmth, 280); set(s.rain, 900); }
  else if (is("laterite")) { loose(7, 0.03f, 0.4f, 0.3f); set(s.soil, 0.2f); set(s.surface_age, 19); set(s.warmth, 299); set(s.rain, 1800); }
  else if (is("old_snow")) { s.rock = I{} + 1; set(s.snow, 1); set(s.warmth, 273); set(s.snow_age, 40); set(s.snow_density, 450); }
  else if (is("pack_ice")) { set(s.water, 900); set(s.ice, 1.8f); set(s.warmth, 262); set(s.snow, 0.05f); set(s.snow_age, 12); }
  else if (is("wet_rock")) { s.rock = I{} + 12; set(s.surface_age, 6); set(s.wetness, 0.8f); set(s.crack_spacing, 0); }
  else if (is("thin_ice")) { set(s.water, 900); set(s.ice, 0.25f); set(s.warmth, 267); }
  else return false;
  return true;
}
}  // namespace cw::material
