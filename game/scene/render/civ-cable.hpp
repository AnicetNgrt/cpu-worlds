#pragma once
// The space elevator between render() and its geometry. Plain arrays; scene.cpp sees only this file, the shapes are compiled with civ-city.cpp.
// Frame: metres, x along spindle::side, y height above the sea at the foot along spindle::up, z along spindle::pole (spindle-state.hpp).
// PERI_CIV_CABLE=1 switches it on. Off: not one pixel changes.
#include <memory>
namespace cable {
inline namespace v1 {
constexpr int most=16;
struct alignas(64) Rays {float d[3][most],far[most],pixel[most];};     // unit directions; metres to what is there already; width of a pixel per metre
struct alignas(64) First {float t[most],height[most],up[3][most];};    // where the light field is needed: distance, height above the sea, direction away from the planet's centre
// Light there, linear, in the engine's units. key, second: beams after air, cloud and planet shadow; dome: up, rim, down.
struct alignas(64) Light {float to[2][3],beam[2][3][most],up[3][most],rim[3][most],down[3][most];};
struct Stack;                                                           // the layers one packet met, kept between the two calls
struct View;
std::shared_ptr<const View> prepare(const double eye[3],double time,double pixel);
// Rides: the viewer's own car in full (lane -1: he rides in none) and the cars of up to 64 others from outside. The traffic makes room for them.
// Lanes as trunk.hpp counts them in THIS object's axes (z along spindle::pole, laneAngle(lane) taken as it is, not reversed).
struct Rider {int lane=-1,type=0;unsigned seed=61;double height=0,roll=0;};     // lane 0..5, type 0..2, height over the sea in metres, roll in radians (0 up, pi after the turn)
struct Riders {Rider own;const Rider* others=nullptr;int count=0;};
std::shared_ptr<const View> prepare(const double eye[3],double time,double pixel,const Riders*);     // null: exactly the call above
double lamplight(const View&);double lamplight(const View&,float* rgb);                                          // mean brightness round the eye that comes from the lamps of a car or a hall; white under 250 lux = 1; 0 away from them
double warm();                                                          // builds everything now (some 17 s, all cores); call before a worker joins. Gives the seconds it took, or -1: ring town not built, it stays plain bodies
bool boxed(const View&,const Rays&,int lanes);                          // the viewer rides inside a car and every ray ends on a solid thing in it
unsigned trace(const View&,const Rays&,int lanes,First&);               // bit i: ray i meets something of the elevator
// rgb: light of all layers, already times their share. alpha: share of the pixel they cover. depth: metres, only where alpha>.5, else 0.
void shade(const View&,const Rays&,int lanes,const Light&,float rgb[3][most],float alpha[most],float depth[most]);
}
}
