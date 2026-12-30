// Crust and rock: 4 thousand million years of plates, made by the flow of the mantle below them.
#pragma once
#include "../state/world.hpp"
namespace cw {
struct CrustRules {
  double gravity = 11.7, core = 3.9e6;         // m/s2, m
  double water = 2400;                         // m of water spread over the whole planet
  double age = 4.0e9;                          // years
  double mantle = 3300, crust = 2830, sediment = 2400, sea = 1030;  // kg/m3
  uint64_t seed = 1;                           // of the tiny disturbance in the young mantle
};
// Writes ground_start, uplift, crust, continent, crust_age, fold and all rock, bed and crack layers. See rules/pelagos.md.
// `from`: a saved history to go on from. A run saves history-0, history-1 ... before each finer stage, and history-end.
void crust(World&, const CrustRules&, const std::string& from = "");
}  // namespace cw
