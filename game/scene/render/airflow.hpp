#pragma once
#include "parts.hpp"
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
// A pressure row reaches the geographic pole. Its redundant longitude
// cells receive slightly different histories from the weather solve.
// Integrate the published scalar state over that row at the actual
// interpolation time, preserving pressure and water units.
struct Skin {float cloud,shade,heat;};
inline Skin skin(const met::Gas& low,const met::Gas& high){
    return {.412f*low.liquid.v[0]+.588f*high.liquid.v[0],1.f-low.light.v[0],low.heat.v[0]};
}
__attribute__((noinline)) inline Skin polarSkin(const atmosphere::Field& f,float t,Vec up,Skin local){
    const auto& s=atmosphere::sea;
    constexpr int width=sizeof(F)/4;
    static_assert(atmosphere::sea.w%width==0);
    const int row=s.offset+(up.y<0.f?0:s.h-1)*s.stride();
    double cloud=0.,shade=0.,heat=0.;
    for(int i=0;i<s.w;i+=width){
        // Horizontal coordinates are integer knots. Only the two
        // bracketing heights contribute, with the same vertical and
        // temporal interpolation and normalization as met::grid.
        auto rowAt=[&](float h){
            float z=((h*1000.f-s.z0)*(1.f/(s.z1-s.z0)))*(s.d-1);
            int k=int(z);
            auto packet=[&](const std::vector<uint32_t>& image){
                auto sample=[&](int level){
                    I packed;
                    std::memcpy(&packed,image.data()+row+i+level*s.plane(),sizeof packed);
                    return met::decode(packed);
                };
                return sample(k).lerp(sample(k+1),z-k);
            };
            auto g=packet(f.current);
            return t<1.f?packet(f.past).lerp(g,t):g;
        };
        auto low=rowAt(.01068f),high=rowAt(.0153f);
        F q=.412f*sq(low.liquid*(1.f/255.f))+.588f*sq(high.liquid*(1.f/255.f));
        low.light=low.light*(1.f/255.f);
        low.heat=.16f+low.heat*(.72f/31.f);
        for(int j=0;j<width;j++){
            cloud+=q.v[j];shade+=1.f-low.light.v[j];heat+=low.heat.v[j];
        }
    }
    // Both height and radial derivative agree at the first distinct
    // latitude. The geographic pole retains no preferred longitude.
    constexpr float cell=3.141592653589793f/(atmosphere::sea.h-1);
    float r=std::min(1.f,std::sqrt(up.x*up.x+up.z*up.z)/std::sin(cell));
    float weight=(1.f-r)*(1.f-r)*(1.f+2.f*r);
    auto blend=[&](double total,float edge){
        float pole=float(total/s.w);
        return r<.5f?pole+(edge-pole)*(r*r*(3.f-2.f*r)):edge+(pole-edge)*weight;
    };
    return {blend(cloud,local.cloud),blend(shade,local.shade),blend(heat,local.heat)};
}
IN_AIR Skin surface(Vec up,double stamp)
#ifdef PART_AIR
{
    const auto& f=atmosphere::fields[0];
    float t=f.preciseFraction(stamp);
    V n(up);
    auto low=met::sphere<false,true>(f,atmosphere::sea,t,n,.01068f);
    auto high=met::sphere<false,true>(f,atmosphere::sea,t,n,.0153f);
    Skin local=skin(low,high);
    constexpr float cell=3.141592653589793f/(atmosphere::sea.h-1);
    if(up.x*up.x+up.z*up.z<cell*cell)return polarSkin(f,t,up,local);
    return local;
}
#else
;
#endif
}
