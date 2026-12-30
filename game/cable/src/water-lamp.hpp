#pragma once
// A small lamp mirrored in rough water, as the mean of infinitely many mirror rays: no chance ray, so no grain. Needs nothing of the place; the formula of lakelamp4.py (ark), doubles, metres, y up.
//   radiance towards the eye = lampMirror(...) * candela * visible * waterMirrors(...)          (candela of the lamp towards the water, in your units of light; visible 0..1: is the lamp hidden from the water?)
// Lamps smaller than about the width of your mirror rays go through here; then your mirror rays must NOT see their bodies, or their light counts twice.
#include <algorithm>
#include <cmath>
namespace waterlamp {
struct V3 {double x,y,z;};
inline double dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
// d: unit way from eye to water; t: distance eye to water; n: unit normal of the waves you draw (y > 0); var: variance, on EACH of the two axes, of the slopes too small to be drawn;
// lamp: place of the lamp minus the point on the water; half: half size of the lamp; pix: width of a pixel at 1 m (2 * tanHalf / height). Result: 1 / m2.
inline double lampMirror(V3 d,double t,V3 n,double var,V3 lamp,double half,double pix){
    const double far=std::sqrt(dot(lamp,lamp));if(!(lamp.y>0)||!(far>1e-3))return 0;V3 h{lamp.x/far-d.x,lamp.y/far-d.y,lamp.z/far-d.z};const double hl=std::sqrt(dot(h,h));if(!(hl>1e-12))return 0;h={h.x/hl,h.y/hl,h.z/hl};
    const double dh=std::max(1e-3,std::abs(dot(d,h)));if(!(h.y>1e-3))return 0;const double nf=std::max(.05,n.y),g=nf/h.y,mx=h.x*g-n.x,mz=h.z*g-n.z,l=std::sqrt(d.x*d.x+d.z*d.z),ax=l>1e-6?d.x/l:1,az=l>1e-6?d.z/l:0,x=mx*ax+mz*az,y=mz*ax-mx*az;
    const double a=.1443*pix*(t+far)/far,b=.29*half/far,own=a*a+b*b,va=var+own,vb=var+own/(dh*dh),q=x*x/va+y*y/vb;if(q>18)return 0;      // a: spread by the pixel, b: by the lamp's size
    return std::exp(-.5*q)*nf*nf/(2*3.14159265358979*std::sqrt(va*vb))/(4*dh*h.y*h.y*h.y)/(far*far);}
inline double waterMirrors(V3 d,V3 n){return .02+.98*std::pow(1-std::min(1.,std::abs(dot(d,n))),5);}      // share of light that water mirrors
// Quick no for a whole group of lamps (ball of radius r round `mid`, from the water): waves tilted by a turn the mirrored way by at most 2a. away: d - 2 n (d.n). Never throws out a lamp that lampMirror() would count, as long as dh in the lobe stays over half of |d.n|.
inline bool outOfReach(V3 d,V3 n,V3 away,double t,double var,V3 mid,double r,double halfMost,double pix){
    const double far=std::sqrt(dot(mid,mid)),dn=std::max(1e-3,std::abs(dot(d,n))),R=r+2.5*halfMost/dn;if(far<=1.5*R)return false;const double a=.1443*pix*(t+far)/std::max(1e-3,far-R),dh=std::max(1e-3,dn*.5),tilt=2*std::atan(std::sqrt(18*(var+a*a/(dh*dh))));if(tilt>1.5)return false;
    const double b=R/far;return dot(mid,away)<(std::cos(tilt)*std::sqrt(1-b*b)-std::sin(tilt)*b)*far;}
}
