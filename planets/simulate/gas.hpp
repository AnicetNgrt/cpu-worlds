// The air of a gas planet: two rotating layers on the sphere, driven by storms that inner heat sets off.
// Science and numbers: rules/aurelia.md. Every field of the state is listed in simulate/README.md.
#pragma once
#include "../state/world.hpp"
namespace cw {
struct GasRules {
  double spin = 2 * 3.14159265358979 / 28800;  // rad/s
  double wave = 126;                           // m/s, speed of gravity waves on the cloud layer
  double charge = 30;                          // rotations of inner heat that one storm needs
  double storm_radius = 260e3;                 // m, half width of an anvil
  double storm_time = 1;                       // rotations a storm keeps rising
  double storm_mass = 0.55;                    // cloud layer thicknesses added in the middle of a full storm
  double storm_deep = 0.05;                    // share of the deep column that it draws in
  double hurry = 1;                            // spin-up in hours instead of centuries: storms stir the deep air this much harder
  double cooling = 200, drag = 5000;           // rotations: loss of heat to space, magnetic drag in the deep
  double lift = 10;                            // cloud cover gained per (turning of the deep air / turning of the planet)
  double snowfall = 12, sunburn = 60;          // rotations: ice clouds settle to balance, sunlight browns haze
};
// The deep air alone, from rest and a tiny disturbance until it has its jets. base: the planet at level 0, home of the deep air.
void gas_spin_up(World& base, const GasRules& rules, double rotations);
// Clouds and deep air together. Goes on from the fields in `world`, or starts with an even cloud layer that moves with the deep air.
void gas(World& world, World& base, const GasRules& rules, double rotations);
// The same cloud layer on cells half as wide.
void gas_finer(World& from, World& to);
}  // namespace cw
