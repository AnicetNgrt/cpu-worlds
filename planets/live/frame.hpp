// The live game's Pelagos turned so that our z axis is its spin axis. Our simulations then run on its own land, sea and sun.
#pragma once
#include "../simulate/climate.hpp"
#include "../state/world.hpp"
namespace cw::live {
inline constexpr V3 AXIS = {.4300017810761546, -.793849441986747, -.4300017810761546};  // ephemeris::polar
inline const V3 SIDE = unit(cross(V3{0, 1, 0}, AXIS)), THIRD = cross(AXIS, SIDE);
inline V3 to_game(V3 d) { return SIDE * d.x + THIRD * d.y + AXIS * d.z; }
inline V3 from_game(V3 d) { return {dot(d, SIDE), dot(d, THIRD), dot(d, AXIS)}; }
// Its sky, from ephemeris.hpp: a day of 5.49 hours (locked to Cinder), 41 degrees of tilt, 386 days around two suns.
// Its suns as drawn would give 1850 W/m2: with our air the ground is at 36 C after 46 days and still warming fast. 1400 keeps the warmth that its plants and seasons were made for.
inline ClimateRules climate_rules() { ClimateRules r; r.gravity = 9.80665; r.day = 2 * M_PI / .00031796685304709426; r.tilt = 41; r.year = 386 * 86400.0; r.sunlight = 1400; r.pressure = 1.0e5; return r; }
}  // namespace cw::live
