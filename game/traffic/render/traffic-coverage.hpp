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
template<class Query,class Sample> inline auto integrate(Cell q,const Query& query,const Sample& read)
    ->decltype(read(q,false)){
    const double n=query(q);
    if(!(n>1.)||q.side<1.e-9)return read(q,n>0.);
    const auto fine=q.sumOf([&](Cell sub){return integrate(sub,query,read);});
    if(n>=2)return fine;
    const auto coarse=read(q,true);
    const double a=n-1,w=a*a*(3-2*a);
    return {coarse.total*(1-w)+fine.total*w,coarse.area*(1-w)+fine.area*w};
}

// A point source has energy, not a prescribed pixel intensity. The
// three neighbouring detector weights sum to one at every phase.
inline double response(double a){
    a=std::abs(a);
    return a<.5?.75-a*a:a<1.5?.5*(1.5-a)*(1.5-a):0.;
}
}
