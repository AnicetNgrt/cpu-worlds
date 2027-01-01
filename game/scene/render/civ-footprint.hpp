#pragma once
#include <algorithm>
#include <cmath>

namespace civ::texture {
// Combine the continuous parts of a material. The other fields, including
// the geometric normal and material tags, belong to the first sample.
template<class Read> inline auto average(int count,Read read){
    auto s=read(0);
    if(count==1)return s;
    auto colour=s.colour,normal=s.normal.unit();
    double rough=s.rough,metal=s.metal;
    for(int q=1;q<count;++q){
        const auto& a=read(q);
        colour=colour+a.colour;
        normal=normal+a.normal.unit();
        rough+=a.rough;
        metal+=a.metal;
    }
    s.colour=colour*(1./count);
    s.normal=normal.unit();
    s.rough=rough/count;
    s.metal=metal/count;
    return s;
}

// A pixel projected on a surface has a long and a short axis. Use the
// nearest whole number of short widths along the long axis. Rounding up
// would evaluate even an almost square footprint twice.
struct Footprint {
    int count;
    double width,span;
    static Footprint project(double major,double minor,bool single){
        if(single||minor>.7||!(minor>0&&major>minor))return {1,major,0};
        const int n=int(std::min(6.,major/minor+.5));
        if(n==1)return {1,std::sqrt(minor*major),0}; // keep the projected area
        // The long axis has variance major^2/12. Each material filter
        // contributes minor^2/12. The spacing of the centres supplies the
        // remaining variance, including when the ratio is fractional.
        return {n,minor,std::sqrt((major*major-minor*minor)/(1.-1./(n*n)))};
    }
    template<class P,class Axes> P along(P ray,P normal,const Axes& axes)const{
        if(count==1)return {0,0,0};
        P run=ray-normal*ray.dot(normal);
        run=run*(span/std::max(1e-9,run.size()));
        return {run.dot(axes[0]),run.dot(axes[1]),run.dot(axes[2])};
    }
    template<class P,class Skin> auto filter(P step,Skin skin)const{
        if(count==1)return skin(P{0,0,0},width);
        return average(count,[&](int q){return skin(step*((q+.5)/count-.5),width);});
    }
};
}
