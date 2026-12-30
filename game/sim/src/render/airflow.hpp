#pragma once
#include "voxel.hpp"
// Boundary winds of the shared pressure solve. Sample normals point away
// from the centre of the relevant body, in its world-space orientation.
// u and v are eastward and northward speed, w is up, all in metres per
// second. q is the solver's vapor mixing ratio in local reference units.
namespace peri::airflow {
struct Gust { float u,v,w,q; };
struct Gusts {
    F u,v,w,q;
    inline Gusts lerp(const Gusts& b,F t)const{
        return {mix(u,b.u,t),mix(v,b.v,t),mix(w,b.w,t),mix(q,b.q,t)};
    }
};
inline bool valid(){
    const auto& f=atmosphere::fields[0];
    return f.valid()&&f.current.size()>=atmosphere::gusted;
}
inline Gusts unpack(I p){
    auto horizontal=[](F x){return x*(.125f+absF(x)*(15.f/1024.f));};
    F u=toF(p&ivec(255))-128.f;
    F v=toF(shr(p,8)&ivec(255))-128.f;
    F w=toF(shr(p,16)&ivec(255))-128.f;
    F q=toF(shr(p,24))*(1.21f/255.f);
    return {horizontal(u),horizontal(v),w*((19.f/1024.f)+absF(w)*(1.f/1024.f)),q};
}
inline Gusts sample(int id,V n,double time){
    using namespace atmosphere;
    const auto& field=fields[0];
    if(!valid()||(id!=0&&id!=3&&id!=4))return {0,0,0,0};
    F x=frac(.5f+met::angle(n.x,n.z)*.15915494309f)*sea.w;
    F y=sat(.5f+met::angle(n.y,sqrtF(sq(n.x)+sq(n.z)))*.31830988618f)*(sea.h-1);
    F i=lo(sea.w-1,floorF(x)),j=lo(sea.h-2,floorF(y));
    I slot=addi(toI(i),muli(toI(j),sea.stride()));
    F u=x-i,v=y-j;
    auto read=[&](const std::vector<uint32_t>& image){
        const auto* p=image.data()+windPlane(id);
        auto row=[&](int dy){
            auto a=unpack(met::word(p+dy,slot)),b=unpack(met::word(p+dy+1,slot));
            return a.lerp(b,u);
        };
        return row(0).lerp(row(sea.stride()),v);
    };
    auto current=read(field.current);
    float t=field.preciseFraction(time);
    return t<1.f&&field.past.size()>=gusted?read(field.past).lerp(current,t):current;
}
inline Gust sample(int id,Vec n,double time){
    auto g=sample(id,V(n),time);
    return {g.u.v[0],g.v.v[0],g.w.v[0],g.q.v[0]};
}
}
