#pragma once
// Included by terrain.hpp in namespace peri::geo after canyon-strata.hpp, used by stands.hpp and terrain.hpp. Land cut by ice (PERI_RANGES, kind 2)
// lies where the year is cold (yearly mean under 0 degrees, calculated for every land of the file). Umbrella and broad crowns do not grow there:
// their seeds come up as conifers, the single tree and the far canopy alike. With PERI_BIRCH=1 the birch rule goes first (stands.hpp); what it leaves is a conifer.
namespace newland {
inline bool conifersOnly(){return ranges::enabled();}
inline float within(const double* dir){
    if(!ranges::enabled())return 0.f;
    constexpr double R=1.e7;float in=0.f;
    for(const auto& q:ranges::active.list){
        if(q.body!=0||q.kind!=2)continue;
        if(dir[0]*q.c[0]+dir[1]*q.c[1]+dir[2]*q.c[2]<=0)continue;
        const double u=(dir[0]*q.e[0]+dir[1]*q.e[1]+dir[2]*q.e[2])*R/q.half,v=(dir[0]*q.f[0]+dir[1]*q.f[1]+dir[2]*q.f[2])*R/q.half;
        const float t=std::clamp(float((1.-std::max(std::abs(u),std::abs(v)))*10.),0.f,1.f);in=std::max(in,t*t*(3.f-2.f*t));
    }
    return in;
}
inline float cold(const double* dir){return conifersOnly()?within(dir):0.f;}
// type: under .266 a conifer, over .81 an umbrella (stands.hpp).
inline float settled(float type,const double* dir,uint32_t tree){
    if(type<.266f)return type;
    const float c=cold(dir);if(c<=0.f)return type;
    uint32_t k=tree^0x3b9ac52fu;k^=k>>16;k*=0x7feb352du;k^=k>>15;k*=0x846ca68bu;k^=k>>16;
    return float(k>>8)*(1.f/16777216.f)<c?type*.26f:type;
}
// The same for a packet of rays: 1 on land cut by ice, 0 everywhere else.
inline F iced(V n){
    F in(0.f);
    for(const auto& l:shelter.lands){
        const auto& q=*l.q;
        if(q.kind!=2)continue;
        F up=n.x*float(q.c[0])+n.y*float(q.c[1])+n.z*float(q.c[2]);
        F u=(n.x*float(q.e[0])+n.y*float(q.e[1])+n.z*float(q.e[2]))*float(1e7/q.half),v=(n.x*float(q.f[0])+n.y*float(q.f[1])+n.z*float(q.f[2]))*float(1e7/q.half);
        in=hi(in,mask(smooth(1.f,.9f,hi(absF(u),absF(v))),up>0.f));
    }
    return in;
}
}
