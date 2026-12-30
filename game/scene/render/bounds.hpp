#pragma once
// Where a body can stand in the picture: a box, narrowed row by row.
#include "core.h"
#include "maps.hpp"
#include "rings.hpp"
#include <algorithm>
#include <cmath>
namespace peri {
constexpr float farT=100000.f;
// The two roots along a ray multiply to |center-eye|^2 - R^2. The
// non-overlapping globes can be composed front-to-back in that order.
struct Bounds {
    int id, x0, x1, y0, y1;
    float order;
    float local=0;
    bool row(int y)const {return y>=y0 && y<y1;}
    bool packet(int x)const {return x+15>=x0 && x<x1;}
};
inline Bounds project(const Camera& c,int id,Vec center,float r) {
    Vec p{center.x-c.pos.x,center.y-c.pos.y,center.z-c.pos.z};
    auto dotp=[p](Vec v){return p.x*v.x+p.y*v.y+p.z*v.z;};
    float z=dotp(c.forward);
    Bounds b{id,0,c.w,0,c.h,dotp(p)-r*r};
    if(z<=-r){b.y1=0;return b;}
    if(z<=r+.0001f)return b;
    float zz=z*z-r*r, f=.5f*c.h/(c.tanHalf*zz);
    auto axis=[&](float a,int span,int& min,int& max){
        float offset=f*r*std::sqrt(zz+a*a),midpoint=span*.5f+f*z*a;
        min=int(std::max(-16.f,std::min(float(span+16),midpoint-offset-2.f)));
        max=int(std::max(-16.f,std::min(float(span+16),midpoint+offset+2.f)));
    };
    axis(dotp(c.right),c.w,b.x0,b.x1);axis(-dotp(c.up),c.h,b.y0,b.y1);
    return b;
}
// Outside an enclosing sphere the visible interval on a scanline
// satisfies a*x*x + 2*b*x + c <= 0. Keep the original rectangle when
// the interval can cross the eye plane.
inline Bounds interval(Bounds box,const Camera& cam,double a,double b,double c){
    if(a<=.000001)return box;
    double d=b*b-a*c;
    if(d<0){
        box.x0=cam.w+32; box.x1=-32;return box;
    }
    double s=std::sqrt(d);
    double scale=.5*cam.h/(double(cam.tanHalf)*a);
    double mid=.5*cam.w-scale*b;
    int x0=int(std::clamp(mid-scale*s-2.,-16.,double(cam.w+16)));
    int x1=int(std::clamp(mid+scale*s+2.,-16.,double(cam.w+16)));
    box.x0=std::max(box.x0,x0);box.x1=std::min(box.x1,x1);
    return box;
}
inline double dp(Vec a,Vec b){return double(a.x)*b.x+double(a.y)*b.y+double(a.z)*b.z;}
inline Vec offset(Vec a,Vec b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Bounds sphereRow(Bounds box,const Camera& cam,Vec row,Vec center,double radius){
    Vec u=cam.right,p=offset(cam.pos,center);
    double q=dp(p,p)-radius*radius;
    if(q<=0)return box;
    double x=dp(p,u),z=dp(p,row);
    return interval(box,cam,q*dp(u,u)-x*x,q*dp(u,row)-x*z,q*dp(row,row)-z*z);
}
inline Bounds discRow(Bounds box,const Camera& cam,Vec row){
    Vec u=cam.right,p=offset(cam.pos,world[1].pos);
    double a=dp(u,ringNormal),b=dp(row,ringNormal),s=dp(p,ringNormal);
    if(std::abs(s)<1.9)return box;
    double radius=world[1].radius*2.19+(std::sqrt(dp(p,p))+35.04)*ringsim::dustHalf/(std::abs(s)-ringsim::dustHalf);
    double v=dp(p,p)-radius*radius,pu=dp(p,u),pz=dp(p,row);
    double aa=a*a*v-2*a*s*pu+s*s*dp(u,u);
    double ab=a*b*v-(a*pz+b*pu)*s+s*s*dp(u,row);
    double bb=b*b*v-2*b*s*pz+s*s*dp(row,row);
    return interval(box,cam,aa,ab,bb);
}
}
