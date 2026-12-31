// The live ground for the tools of the seat: the renderer's own land, asked at one point. Compiled from the scene's headers, no copy of any rule.
#include <cmath>
#include <cstring>
#include <memory>
#include "core.h"
#include "terrain.hpp"
namespace civcity {
static const peri::geo::Frame& frame(int body,double x,double y,double z){
    static thread_local const auto f=std::make_unique<peri::geo::Frame>();
    const double r=std::sqrt(x*x+y*y+z*z);f->init(body,x/r,y/r,z/r);return *f;
}
// Metres over the radius of the body, x y z from its centre in metres (any length). The second is the floor of the sea where there is one.
double landHeight(int body,double x,double y,double z){return frame(body,x,y,z).scalarHeight*1e6;}
double landFloor(int body,double x,double y,double z){const auto& f=frame(body,x,y,z);return f.scalarHeight*1e6+f.bedOffset;}
}
