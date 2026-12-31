#pragma once
// The ground under a town of Cinder, from the town's seat (places/seat/seat.hpp), in a flat chart: x east, z north, y over the site's zero.
#include "seat.hpp"
#include <vector>
#include <cmath>
namespace civcity { namespace my { namespace moon {
constexpr double Radius=1420000,Zero=7666.2525;                          // the capital's zero: ground at the anchor
struct Foot {double y;bool real;};
struct Site {                                                           // a flat chart on Cinder: x east, z north, y over its zero, bend of the moon included
    double u[3],e[3],n[3],zero;
    Site(double lat,double lon,double zero_):zero(zero_){const double a=lat*M_PI/180,o=lon*M_PI/180;const double U[3]={std::cos(a)*std::sin(o),std::sin(a),std::cos(a)*std::cos(o)},E[3]={std::cos(o),0,-std::sin(o)},N[3]={-std::sin(a)*std::sin(o),std::cos(a),-std::sin(a)*std::cos(o)};for(int i=0;i<3;++i)u[i]=U[i],e[i]=E[i],n[i]=N[i];}
    double foot(double x,double z,double guess=1e300,bool calm=false)const{             // guess: a height near by saves half the work. calm: see seat.hpp
        double y=guess<1e299?guess:-(x*x+z*z)/(2*(Radius+zero));for(int k=guess<1e299?2:0;k<4;++k){double p[3];for(int i=0;i<3;++i)p[i]=u[i]*(Radius+zero+y)+e[i]*x+n[i]*z;const double r=Radius+seat::file().over(p[0],p[1],p[2],calm);y=std::sqrt(r*r-x*x-z*z)-Radius-zero;}return y;}
    // For the skylight city and every later place: zero is the ground at its middle.
    static Site here(double lat,double lon){Site s(lat,lon,0);s.zero=seat::file().over(s.u[0],s.u[1],s.u[2]);return s;}
    std::vector<float> field(int n_,double step)const{std::vector<float> h(size_t(n_)*n_);double y=0;for(int j=0;j<n_;++j){y=foot(-(n_-1)*.5*step,(j-(n_-1)*.5)*step);for(int i=0;i<n_;++i)h[size_t(j)*n_+i]=float(y=foot((i-(n_-1)*.5)*step,(j-(n_-1)*.5)*step,y));}return h;}      // rows from south to north
};
inline Foot foot(double x,double z,double guess=1e300){static const Site s(-37.45328277172962,-45.,Zero);return {s.foot(x,z,guess),true};}
}}}
