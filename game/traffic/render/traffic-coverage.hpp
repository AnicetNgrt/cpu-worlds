#pragma once
#include "footprint.hpp"
#include <algorithm>
#include <cmath>

namespace peri::traffic::coverage {
using Cell=footprint::Square<double>;
inline constexpr double radius=1.5;
// The complete source may extend beyond the surface that carries it.
// Include the sensor radius so a lamp outside the view can illuminate a
// border detector. Test the sphere against the actual perspective planes.
struct Frustum {
    double x,y,nx,ny;
    Frustum(double pixel,int width,int height):
        x(pixel*(width-1+2*radius)),y(pixel*(height-1+2*radius)),
        nx(std::hypot(1.,x)),ny(std::hypot(1.,y)){}
    bool touches(double u,double v,double z,double r)const{
        return z>=-r&&std::abs(u)<=x*z+nx*r&&std::abs(v)<=y*z+ny*r;
    }
};
struct Support {
    double x,y,rx,ry;
    bool touches(Cell q)const{
        return std::abs(x-q.x)<rx+.5*q.side&&std::abs(y-q.y)<ry+.5*q.side;
    }
    // Project the sphere's two tangent slopes on each detector axis.
    static Support sphere(double x,double y,double z,double r,double focal,double cx,double cy){
        const double den=(z-r)*(z+r);
        const double k=focal/den;
        return {cx+k*x*z,cy-k*y*z,
                k*r*std::sqrt(x*x+den),k*r*std::sqrt(y*y+den)};
    }
    double density()const{
        const double diameter=std::max(1.e-9,2*std::max(rx,ry));
        // A small object has an aperture of its own. Allocate more
        // samples around its outline as that aperture shrinks. Both
        // sides of every scale change use the same physical rays.
        return std::max(16./diameter,std::min(2.,192./diameter));
    }
};

// Evaluate a perspective cell and a smooth blend to its four children.
// All branches, including empty sky, carry their own solid angle.
// Pass a conservative set of physical candidates down the footprint.
// Each child is a subset of its parent. A missed parent support cannot
// contribute to a child, even if a different object forces refinement.
template<class Set,class Refine,class Read> inline auto integrateSet(
    Cell q,Set set,const Refine& refine,const Read& read,double weight=1.)
    ->decltype(read(q,set,weight)){
    const double n=set.rate;
    if(!(n>1.)||q.side<1.e-9)return read(q,set,weight);
    const double a=n-1,w=n>=2.?1.:a*a*(3-2*a);
    const auto fine=q.sumOf([&](Cell sub){return integrateSet(sub,refine(sub,set),refine,read,weight*w);});
    if(n>=2)return fine;
    const auto coarse=read(q,set,weight*(1.-w));
    return {coarse.total*(1-w)+fine.total*w,coarse.area*(1-w)+fine.area*w};
}
template<class Query,class Sample> inline auto integrate(Cell q,const Query& query,const Sample& read){
    struct Count {double rate;};
    return integrateSet(q,Count{query(q)},[&](Cell sub,Count){return Count{query(sub)};},
        [&](Cell sub,Count count,double){return read(sub,count.rate>0.);});
}

// A point source has energy, not a prescribed pixel intensity. The
// three neighbouring detector weights sum to one at every phase.
inline double response(double a){
    a=std::abs(a);
    return a<.5?.75-a*a:a<1.5?.5*(1.5-a)*(1.5-a):0.;
}
}
