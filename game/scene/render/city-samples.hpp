#pragma once
#include "footprint.hpp"
#include <algorithm>
#include <cmath>

namespace peri::civcitydraw::samples {
// A receiver is lit and depth sorted before its area is accumulated.
// Keep distance premultiplied by the weight of the visible surface.
template<class Colour,class Scalar> struct Return {
    footprint::Layer<Colour,Scalar> light;
    Scalar range;
    Return operator+(const Return& v)const{return {light+v.light,range+v.range};}
    Return operator*(Scalar w)const{return {light*w,range*w};}
};

// The leaf evaluator also supplies the solid angle of its perspective cell.
// Adjacent levels integrate the same physical aperture and the same scene.
using Cell=footprint::Square<float>;
template<class Read> inline auto integral(Cell q,int level,const Read& read)->decltype(read(q)){
    if(!level)return read(q);
    return q.sumOf([&](Cell sub){return integral(sub,level-1,read);});
}
template<class Read> inline auto filtered(float level,const Read& read){
    const int lower=int(level);
    const auto a=integral({0,0,1},lower,read).value();
    const float t=level-lower;
    if(!(t>0))return a;
    const auto b=integral({0,0,1},lower+1,read).value();
    const float w=t*t*(3-2*t);
    return a*(1-w)+b*w;
}

// A place can consist of several separately compiled layers anchored to
// exactly the same world location. The whole place determines the sampling
// rate. Adding a narrow layer cannot multiply every other layer's cost or
// change the apparent resolution of any background behind a missing part.
template<class Item,class List> inline double aperture(const Item& q,const List& layers){
    double span=q.half;
    for(const auto& p:layers)
        if(q.way[0]==p.way[0]&&q.way[1]==p.way[1]&&q.way[2]==p.way[2])
            span=std::max(span,p.half);
    return span;
}

// Keep a roughly constant quadrature budget across scales. Doubling a
// place's linear extent halves the number of children on each axis.
// At most eight per axis, all measured on this frame's geometry.
inline constexpr float detectorSamples=192.f;
inline float level(float diameter){
    if(!(diameter>0.f))return 3.f;
    // Do not dispatch a new fourfold level just for a fractional
    // change in magnification around an integral scale. The blend
    // is smooth at both ends of each transition.
    const float l=std::clamp(std::log2(detectorSamples/diameter),0.f,3.f);
    const float n=std::floor(l);
    return n+std::clamp((l-n-.1f)*1.25f,0.f,1.f);
}
}
