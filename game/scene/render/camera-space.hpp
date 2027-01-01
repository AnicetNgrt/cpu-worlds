#pragma once
#include "../core.h"
#include <cmath>

namespace peri::camera_space {
struct Point {
    double x,y,z;
    Vec packed()const{return {float(x),float(y),float(z)};}
};

// The same three doubles carry either a body-relative position or a
// sector position. Keep the low bits until after subtracting the centre.
// Old recordings sometimes leave this field empty. A converted view may
// also have inherited the eye of a different chart.
inline Point sector(const Camera& c){
    if(c.nearBody==-1||(c.nearBody<=-16&&c.nearBody>=-21)){
        const auto& q=c.nearEye;
        if(std::isfinite(q[0])&&std::isfinite(q[1])&&std::isfinite(q[2])&&
           float(q[0])==c.pos.x&&float(q[1])==c.pos.y&&float(q[2])==c.pos.z)
            return {q[0],q[1],q[2]};
    }
    return {c.pos.x,c.pos.y,c.pos.z};
}

inline Point relative(const Camera& c,int body){
    if(c.nearBody==body)return {c.nearEye[0],c.nearEye[1],c.nearEye[2]};
    const Point p=sector(c);
    const Vec origin=world[body].pos;
    return {p.x-origin.x,p.y-origin.y,p.z-origin.z};
}

// For solvers expressed in the body's coordinates. This is a change of
// origin on the same chart, never a rotation into a different chart.
inline Camera onBody(const Camera& c,int body){
    Camera v=c;
    const Point p=relative(c,body);
    v.nearBody=body;
    v.nearEye[0]=p.x;v.nearEye[1]=p.y;v.nearEye[2]=p.z;
    return v;
}
}
