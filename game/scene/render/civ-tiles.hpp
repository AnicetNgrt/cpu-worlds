#pragma once
#include <algorithm>
#include <cmath>
#include "footprint.hpp"

namespace civ::texture {
// An axis of a regular surface pattern, clipped to the actual face.
// The projection is the local line-of-sight differential of this UV
// coordinate. Its variance matches that axis of a square detector.
struct Interval {
    double lo,hi,pitch,border;
    template<class P> static Interval face(double at,double half,double period,double inset,
                                           double width,P ray,P normal,P axis) {
        const double point=std::clamp(at,-half,half);
        const double incidence=normal.dot(ray);
        double radius=0;
        if(width>0&&std::abs(axis.dot(normal))<1.-1.e-12){
            radius=std::abs(incidence)>1.e-12
                ?.5*width*(axis-normal*(axis.dot(ray)/incidence)).size()
                :2*half;
        }
        return {std::max(-half,point-radius),std::min(half,point+radius),period,inset};
    }

    // Visit each reached cell with its total width and its width inside
    // the untinted interior. A constant coordinate on a side face remains a point.
    template<class F> void pieces(const F& f)const{
        const int first=int(std::floor(lo/pitch));
        if(hi-lo<1.e-10*pitch){
            const double x=lo-first*pitch;
            f(first,1.,double(x>=border&&x<=pitch-border));
            return;
        }
        const int last=int(std::floor(hi/pitch));
        const double scale=1./(hi-lo);
        for(int i=first;i<=last;++i){
            const double u=i*pitch,v=(i+1)*pitch;
            const double a=std::max(lo,u),b=std::min(hi,v);
            if(!(b>a))continue;
            const double inner=std::min(b,v-border)-std::max(a,u+border);
            f(i,(b-a)*scale,std::max(0.,inner)*scale);
        }
    }
};

struct TileResponse {
    double colour=0.,light=0.;
    constexpr TileResponse operator*(double area)const{return {colour*area,light*area};}
    constexpr TileResponse operator+(const TileResponse& r)const{return {colour+r.colour,light+r.light};}
};
// Light is an integrated radiance multiplier, including colour. Callers
// applying the averaged colour a second time should divide it back out.
template<class Read> inline TileResponse tiles(Interval x,Interval y,Read read,
                                              double jointColour,double jointLight){
    peri::footprint::Integral<TileResponse,double> result{};
    x.pieces([&](int i,double a,double inside){
        y.pieces([&](int j,double b,double across){
            const double cell=inside*across;
            const double response=read(i,j);
            result=result+peri::footprint::integrate(TileResponse{1.,response},cell)
                         +peri::footprint::integrate(TileResponse{jointColour,response*jointColour*jointLight},
                                                    std::max(0.,a*b-cell));
        });
    });
    return result.value();
}
}
