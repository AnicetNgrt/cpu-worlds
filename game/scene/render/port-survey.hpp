#pragma once
#include "breakwater.hpp"
#include <cstdio>
namespace peri::metropolis::tide {
// Build candidate camera positions from the actual level-set contacts. The
// solver records at most one approach per pier. Nothing is sent to browsers
// except the position chosen by a pilot. Coordinates are tangent-plane SI.
inline int survey(){
    Tide::Mask mask;
    Tide water(&mask);
    const auto count=water.segments.size();
    auto open=[&](double x,double z){
        int u=Tide::cell(x),v=Tide::cell(z);
        if(!Tide::valid(u)||!Tide::valid(v))return false;
        int i=int(std::floor(x*(Tide::sub/Tide::dx)))&(Tide::sub-1);
        int j=int(std::floor(z*(Tide::sub/Tide::dx)))&(Tide::sub-1);
        return (mask.bits[v*Tide::N+u]&(1u<<(j*Tide::sub+i)))==0;
    };
    const double r=spindle::sea;
    auto level=[&](Point p){return std::sqrt(r*r-p.dot(p))-r;};
    unsigned candidates=0;
    for(size_t j=0;j<count;j++){
        if(water.segments[j].rho!=.72f)continue;
        if(j+16>count)return 2;
        Point anchor{};
        for(int k=0;k<16;k++){
            const auto& e=water.segments[j+k];
            if(e.rho!=.72f)return 2;
            anchor=anchor+Point{e.x,e.z}*(1./16.);
        }
        // Aim under the span, along the side with the greatest clear fetch.
        Point eye{},target{}; double best=-1.;
        for(int k=0;k<16;k++){
            const auto& e=water.segments[j+k];
            Point p{e.x+e.ux*e.length*.5,e.z+e.uz*e.length*.5};
            Point dir=(p-anchor)*(1./(p-anchor).length());
            Point origin=p+dir*22.;
            if(!open(origin.x,origin.z))continue;
            double quality=0.;
            for(double d:{4.,9.,15.,22.}){
                Point q=p+dir*d;
                const auto hit=water.nearest(q.x,q.z);
                if(hit.distance<.62*d){quality=-1.;break;}
                if(d>5.&&!open(q.x,q.z)){quality=-1.;break;}
                quality+=std::min(d,double(hit.distance))*.03;
            }
            if(quality<0.)continue;
            auto current=water.sample(origin.x,origin.z);
            quality+=2.6*current.mass;
            if(quality>best){
                best=quality;eye=origin;target=anchor+dir.right()*4.;
            }
        }
        if(best>0.){
            std::printf("%.4f %.4f %.4f %.4f %.4f %.4f %.4f\n",eye.x,level(eye)+2.36,eye.z,
                target.x,level(target)+4.45,target.z,best);
            candidates++;
        }
        j+=15;
    }
    return candidates?0:1;
}
}
