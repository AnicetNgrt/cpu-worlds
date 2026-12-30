#pragma once
#include "civ-city.hpp"
namespace civcity {
inline namespace v8 {
// Rays from anywhere, for lamp light and baking: no camera, no time of day, houses and ways in full detail, any thread. Up to `most` at once.
// City's metres: x east, y above the sea, z NORTH, from the corner's middle. Directions of unit length. Forms (people, craft) are not in here.
unsigned blocked(const Probe& p,int count);                  // bit i: something between .001 and far
unsigned nearest(const Probe& p,int count,float t[],float normal[3][most],int material[]);   // bit i: hit; true normal, turned towards the ray's start
}
}
