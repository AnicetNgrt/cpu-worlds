#pragma once
#include <algorithm>
#include <cmath>

namespace peri::detector {
// A detector square sends D = d + x*u + y*v, with x and y between
// -1/2 and 1/2. For a sphere seen in front of the camera the tangent
// cone has equation |p cross D|^2 - R^2 |D|^2 = 0. Keep that cone
// intact when one detector is wider than the relief of the body.
struct Direction {
    double x,y,z;
    Direction cross(Direction q)const{return {y*q.z-z*q.y,z*q.x-x*q.z,x*q.y-y*q.x};}
    double dot(Direction q)const{return x*q.x+y*q.y+z*q.z;}
    Direction operator*(double k)const{return {x*k,y*k,z*k};}
};
struct XY {
    double x,y;
    XY operator+(XY q)const{return {x+q.x,y+q.y};}
    XY operator-(XY q)const{return {x-q.x,y-q.y};}
    XY operator*(double k)const{return {x*k,y*k};}
    double dot(XY q)const{return x*q.x+y*q.y;}
    double cross(XY q)const{return x*q.y-y*q.x;}
};

// Twice the signed area of one triangle, clipped to a disc. A piece
// outside the circle sweeps a sector; an interior piece is straight.
inline double triangle(XY a,XY b,double r2){
    const XY edge=b-a;
    const double length=edge.dot(edge),t=-a.dot(edge)/length;
    const XY nearest=a+edge*t;
    const double reach=r2-nearest.dot(nearest);
    const auto arc=[=](XY p,XY q){return r2*std::atan2(p.cross(q),p.dot(q));};
    if(reach<=0.)return arc(a,b);
    const double half=std::sqrt(reach/length);
    const double lo=std::max(0.,t-half),hi=std::min(1.,t+half);
    if(!(lo<hi))return arc(a,b);
    const XY p=a+edge*lo,q=a+edge*hi;
    return (lo>0?arc(a,p):0.)+p.cross(q)+(hi<1?arc(q,b):0.);
}

inline double coverage(Direction p,Direction d,Direction u,Direction v,double radius,double tangent){
    const Direction a=p.cross(u),b=p.cross(v),c=p.cross(d);
    const double r=radius*radius;
    const double xx=a.dot(a)-r*u.dot(u),xy=a.dot(b)-r*u.dot(v),yy=b.dot(b)-r*v.dot(v);
    // When the cone intersects the eye plane its image is not a
    // closed ellipse. Use the local tangent in that near-camera case.
    const double det=xx*yy-xy*xy;
    if(!(xx>0.&&det>1.e-9*xx*yy))return tangent;
    const double l=std::sqrt(xx),m=xy/l,n=std::sqrt(det/xx);
    const double x=(a.dot(c)-r*u.dot(d))/l,y=(b.dot(c)-r*v.dot(d)-x*m)/n;
    const double r2=x*x+y*y-(c.dot(c)-r*d.dot(d));
    if(!(r2>0.))return tangent;
    // This linear transform changes the ellipse to a circle and
    // the detector to a parallelogram of area l*n.
    XY start{x-.5*(l+m),y-.5*n},right{l,0.},up{m,n};
    const XY last=start+right+up;
    const double area=triangle(start,start+right,r2)+triangle(start+right,last,r2)
                     +triangle(last,start+up,r2)+triangle(start+up,start,r2);
    return std::clamp(area/(2.*l*n),0.,1.);
}
}
