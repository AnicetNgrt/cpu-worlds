// The soil of a bed: one function for whoever draws the ground and for the plants that stand on it. No renderer types.
//   bedGround(bed, u, v, pixel, rise, soil)   bed = number in civ::growth().beds; u, v in metres on the bed's axes from its origin;
//   pixel = size of a pixel on the ground in metres, 0 = everything. rise = metres above the bed's plane, soil = 1 earth, 0 stone.
//   Returns false outside the bed. Forms smaller than two pixels fade out, so the mean height stays and nothing flickers.
#pragma once
#include <algorithm>
#include <cmath>
#include "civ.hpp"
namespace peri::civ {
// Smooth noise in planet space, -1..1: neighbouring pieces of one bed fit together without a seam.
inline double earthNoise(D3 p,double size,uint64_t salt){
    const double q[3]={p.x/size,p.y/size,p.z/size};int64_t c[3];double f[3];
    for(int k=0;k<3;k++){const double l=std::floor(q[k]);c[k]=int64_t(l);const double t=q[k]-l;f[k]=t*t*t*(t*(t*6-15)+10);}
    double sum=0;
    for(int k=0;k<8;k++){
        const uint64_t h=mix64(uint64_t(c[0]+(k&1))^mix64(uint64_t(c[1]+(k>>1&1))^mix64(uint64_t(c[2]+(k>>2))^salt)));
        sum+=(double(h>>11)*(2./9007199254740992.)-1)*(k&1?f[0]:1-f[0])*(k&2?f[1]:1-f[1])*(k&4?f[2]:1-f[2]);
    }
    return sum;
}
inline double earthStep(double x){x=std::min(1.,std::max(0.,x));return x*x*(3-2*x);}
inline bool bedSurface(const WorldPatch& w,double u,double v,double pixel,double& rise,double& soil){
    double edge=1e9;bool in=true;
    for(int e=0;e<w.count;e++){
        const double *p=w.outline[e],*q=w.outline[(e+1)%w.count],x=q[0]-p[0],y=q[1]-p[1],l=std::sqrt(x*x+y*y);
        if(l<1e-6)continue;
        const double d=(x*(v-p[1])-y*(u-p[0]))/l;
        if(d<-1e-6)in=false;
        if(!(w.seams>>e&1))edge=std::min(edge,d);
    }
    edge=std::max(0.,edge);
    const D3 at=w.origin+w.u*u+w.v*v;const uint64_t salt=w.bed;
    // Earth sinks along the kerb, where water runs down beside the stone, and is heaped a little towards the middle.
    rise=-.035+.075*earthStep(edge/.7);
    const double calm=.25+.75*earthStep(edge/.25);
    static constexpr double size[5]={.9,.33,.12,.045,.018},high[5]={.032,.017,.0085,.0038,.0015};
    for(int k=0;k<5;k++){
        const double seen=earthStep(size[k]/std::max(1e-9,2*pixel)-.5);
        if(seen>0)rise+=high[k]*calm*seen*earthNoise(at,size[k],salt+uint64_t(k));
    }
    // Small stones that rain has washed free, more of them along the edge. Far away only their mean share is left.
    const double few=.035+.05*(1-earthStep(edge/.3)),seen=earthStep(.05/std::max(1e-9,2*pixel)-.5);
    const double stone=earthStep((earthNoise(at,.05,salt+91)-.52)/.08);
    soil=1-(few*(1-seen)+std::min(1.,stone*few/.086)*seen);
    return in;
}
}
