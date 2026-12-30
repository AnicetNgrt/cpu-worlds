// The air of a gas planet: two rotating layers on the sphere, driven by storms that inner heat sets off.
// Science and numbers: rules/aurelia.md. Every field of the state is listed in simulate/README.md.
#pragma once
#include <string>
#include "../state/world.hpp"
namespace cw {
struct GasRules {
  double spin = 2 * 3.14159265358979 / 28800;  // rad/s
  double wave = 126, wave_deep = 1000;         // m/s, speed of gravity waves on the cloud layer and on the deep air
  double charge = 30;                          // rotations of inner heat that one storm needs
  double storm_radius = 260e3;                 // m, half width of an anvil
  double storm_time = 1;                       // rotations a storm keeps rising
  double storm_mass = 0.55;                    // layer thicknesses added in the middle of a full storm
  double storm_deep = 0.05;                    // the same air leaving the much thicker deep layer
  double hurry = 1;                            // spin-up in hours instead of centuries: storms stir the deep air this much harder
  double cooling = 200, drag = 500;            // rotations: loss of heat to space, magnetic drag in the deep
  double snowfall = 12, sunburn = 60;          // rotations: ice clouds settle to balance, sunlight browns haze
};
// Goes on from the fields in the world, or starts at rest with a tiny disturbance. base: the same planet at level 0, home of the deep air.
void gas(World& world, World& base, const GasRules& rules, double rotations);
// The same air on cells half as wide.
void gas_finer(World& from, World& to);
}  // namespace cw
