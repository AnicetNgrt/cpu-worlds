// Grass as single curved blades. Each tuft is one plant that fought its neighbours for ground (zone of influence model, Weiner and others 2001).
#pragma once
#include <functional>
#include "shape.hpp"
namespace cw::plants {
struct Meadow { float water = 0.6f, soil = 0.4f, cover = 0.9f, height = 0.45f, health = 0.85f; };  // from the layers wetness, soil, cover, plant_height, plant_health
struct Blade { F3 foot; float length, width, round, lean, bend; uint8_t fresh; bool stalk; };        // round: compass direction it leans to. bend: how far it curves over
inline constexpr float TUFT = 0.12f;  // metres between places where a tuft can start
// Tufts x0 .. x0+n-1, y0 .. y0+n-1 of a cube face. Feet are relative to the first corner. `state` answers for one tuft.
// A tuft is the same, bit for bit, whichever square asks for it.
std::vector<Blade> grass(uint64_t seed, int face, int64_t x0, int64_t y0, int n, const std::function<Meadow(int64_t x, int64_t y)>& state);
Mesh shape(const std::vector<Blade>&, float keep, int parts);  // keep as for trees; parts: pieces along a blade
}  // namespace cw::plants
