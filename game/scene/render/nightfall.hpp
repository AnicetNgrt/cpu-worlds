#pragma once
// Night, one rule for every world. Many formulas for ground, ice, gas and mist carry a small light of their own, so that shade by day is not black. It stands for what the
// surroundings send back, so it has to go down with the sun: a fixed light of .006 is that of a bright office, and an eye used to the dark shows it as day.
namespace peri::nightfall {
// What is left of that light. sun: sine of the main sun's height at the lit spot. From 6.3 degrees up exactly 1, so that a view with the sun at 10 degrees stays as it is, far air included; at 11 degrees under the horizon what stars, ring and moons give.
inline F left(F sun){return sel(sun<.11f,mix(F(.04f),F(1.f),smooth(-.19f,.11f,sun)),F(1.f));}
}
