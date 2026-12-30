#pragma once
// Travelling ships in the picture (A229). Switch PERI_TRAFFIC=1; unset: nothing is asked, no pixel changes. The work is in traffic-draw.cpp.
#include "../core.h"
#include <memory>
#include <vector>
namespace peri::traffic {
struct Box {int x0,x1,y0,y1;};                                               // pixels, x1 and y1 not included
struct Picture;
bool on();
// Everything of this picture; the threads of one picture share it. The boxes of the ships that touch rows y0..y1 follow in `seen`.
std::shared_ptr<const Picture> prepare(const Camera& c,double seconds,int left,int right,int y0,int y1,std::vector<Box>& seen);
// Landing fields on a world, metres from its middle: nothing wild may root there. at, up, ahead (to the ramp), radius of the level surface with its rim, end of the ramp.
struct Clearing {double at[3],up[3],ahead[3],radius,ramp;bool square;};
std::vector<Clearing> clearings(int body);
// n pixels from x on, linear light: adds what the ships cover. depth: units (1 = 1000 km). Returns whether anything changed.
bool draw(const Picture& p,int x,int y,int n,float* r,float* g,float* b,float* depth);
}
