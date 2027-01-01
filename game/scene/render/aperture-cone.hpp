#pragma once
#include "../core.h"
#include "simd.hpp"
namespace peri::footprint {
// The tangent vectors span the full pixel, not its half width. Preserve
// their directions when projecting a detector onto a surface or a layer.
// width = (2*tanHalf/height) * dot(direction,forward).
struct Cone {
    V right,up;
    Cone(V r,V u):right(r),up(u){}
    static V tangent(V axis,V direction,F width){
        return (axis-direction*dot(axis,direction))*width;
    }
    Cone(const Camera& c,V direction,F width):
        right(tangent(V(c.right),direction,width)),
        up(tangent(V(c.up),direction,width)){}
    inline F area()const{return len(cross(right,up));}
    inline F span(V axis)const{return absF(dot(axis,right))+absF(dot(axis,up));}
    inline V offset(F x,F y)const{return right*x+up*y;}
};
}
