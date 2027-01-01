#pragma once
#include <cmath>
#include <cstddef>
#include "footprint.hpp"
namespace peri::footprint {
// Signed screen coordinates lie in the focal plane z=1. The determinant
// of either triangle in this rectangle is its planar area. Retaining that
// factor avoids subtracting nearly equal solid angles at high magnification.
struct Region {
    double x,y,width,height;
    Region child(unsigned k)const {
        return {x+(k&1)*width*.5,y+((k>>1)&1)*height*.5,width*.5,height*.5};
    }
    double area()const {
        const double r=x+width, t=y+height;
        const double a=std::sqrt(1+x*x+y*y),b=std::sqrt(1+r*r+y*y);
        const double c=std::sqrt(1+r*r+t*t),d=std::sqrt(1+x*x+t*t);
        const double diag=1+x*r+y*t,k=width*height;
        return 2*(std::atan2(k,a*b*c+c*(1+x*r+y*y)+a*(1+r*r+y*t)+b*diag)+
                  std::atan2(k,a*d*c+c*(1+x*x+y*t)+a*(1+x*r+t*t)+d*diag));
    }
    template<class Ray> auto sample(Ray&& ray)const{
        return integrate(ray(x+width*.5,y+height*.5),area());
    }
    template<class Ray> auto resolve(Ray&& ray,unsigned levels)const
        -> decltype(sample(ray)) {
        if(!levels)return sample(ray);
        return sum(child(0).resolve(ray,levels-1),child(1).resolve(ray,levels-1),
                   child(2).resolve(ray,levels-1),child(3).resolve(ray,levels-1));
    }
};
struct Lens {
    int w,h;
    double step;
    Lens(int width,int height,double tanHalf):w(width),h(height),step(2.*tanHalf/height){}
    Region pixel(int x,int y)const {
        return {(x-.5*w)*step,(.5*h-y-1)*step,step,step};
    }
};
}
