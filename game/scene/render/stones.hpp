#pragma once
#include "land-sheet.hpp"
// Loose stones as bodies of their own, from 8 cm to 50 m, wherever the land is known step by step (land-sheet.hpp).
// How many lie on a square metre, how large, how round and of which rock follows from the cell they stand in: loose, grain, sorting, roundness, rock and slope.
// Grains of loose ground spread over sizes like a bell on a scale of doublings (log-normal), round the middle `grain`, wide where the sorting is poor.
// The coarse side is steeper than the fine one, which runs down to sand: a river that moves the middle stone leaves few much larger ones. How steep is chosen by eye, not measured.
namespace peri::stones {
struct Bed {float inside=0.f,cover=0.f,middle=0.f,fine=1.f,coarse=1.f,round=0.f,snow=0.f,earth=0.f;int rock=0;Vec slope{};};      // earth: depth of the soil that lies over them, metres; cover: share of the ground that is loose; middle: log2 mm; fine, coarse: doublings to that side
inline float stored(const landsheet::Square& q,const landsheet::Row& r,int i,int j){
    const char* at=q.data(r,0);const size_t k=size_t(j)*r.n+size_t(i);
    const float v=r.type==landsheet::U8?float(reinterpret_cast<const uint8_t*>(at)[k]):r.type==landsheet::I8?float(reinterpret_cast<const int8_t*>(at)[k]):
        r.type==landsheet::U16?float(reinterpret_cast<const uint16_t*>(at)[k]):float(reinterpret_cast<const int16_t*>(at)[k]);
    return v*r.scale+r.offset;
}
// One layer at one point, from the finest square that has it, else from the tiles of the world: between the four cells round it, or the nearest one for a kind.
inline float value(double x,double y,double z,landsheet::Layer layer,bool kind=false){
    for(int k=landsheet::active.count-1;k>=0;k--){
        const auto& q=landsheet::active.list[k];const auto* r=q.of[layer];if(!r||x*q.c[0]+y*q.c[1]+z*q.c[2]<=0)continue;
        const double u=x*q.e[0]+y*q.e[1]+z*q.e[2],v=x*q.f[0]+y*q.f[1]+z*q.f[2];if(std::max(std::abs(u),std::abs(v))>=q.half*(31./32))continue;
        const int n=int(r->n);const double s=n/(2*q.half),a=(u+q.half)*s-(kind?0.:.5),b=(v+q.half)*s-(kind?0.:.5);const int i=int(std::floor(a)),j=int(std::floor(b));
        const auto at=[&](int c,int d){return stored(q,*r,std::clamp(c,0,n-1),std::clamp(d,0,n-1));};
        if(kind)return at(i,j);
        const float p=float(a-i),t=float(b-j);return (at(i,j)*(1.f-p)+at(i+1,j)*p)*(1.f-t)+(at(i,j+1)*(1.f-p)+at(i+1,j+1)*p)*t;
    }
    const double r=1/std::sqrt(x*x+y*y+z*z),d[3]={x*r,y*r,z*r};return landsheet::world.value(d,layer,kind);
}
// x, y, z: metres from the middle of the planet, on its datum.
inline Bed bed(double x,double y,double z){
    Bed b;double inside=0;const double own=landsheet::height(x,y,z,inside);b.inside=float(inside);if(b.inside<=.5f)return b;
    const float loose=value(x,y,z,landsheet::loose);if(loose<=.005f)return b;
    b.middle=value(x,y,z,landsheet::grain);{const float mixed=1.f-value(x,y,z,landsheet::sorting);b.fine=.35f+3.2f*mixed;b.coarse=.35f+1.2f*mixed;}b.round=value(x,y,z,landsheet::roundness);
    b.snow=value(x,y,z,landsheet::snow);b.rock=int(value(x,y,z,landsheet::rock,true));
    b.earth=value(x,y,z,landsheet::soil)*std::max(0.f,1.f-2.f*b.round);      // a river washes the soil off its stones
    const double r=std::sqrt(x*x+y*y+z*z),n[3]={x/r,y/r,z/r},step=2.;double g[3];
    for(int k=0;k<3;k++){double p[3]={x,y,z},there=0;p[k]+=step;const double h=landsheet::height(p[0],p[1],p[2],there);g[k]=there>0?(h-own)/step:0.;}
    const double up=g[0]*n[0]+g[1]*n[1]+g[2]*n[2];b.slope={float(g[0]-up*n[0]),float(g[1]-up*n[1]),float(g[2]-up*n[2])};
    // Stones roll off where it is steeper than about 40 degrees.
    const float flat=1.f/std::sqrt(1.f+b.slope.x*b.slope.x+b.slope.y*b.slope.y+b.slope.z*b.slope.z),holds=std::clamp((flat-.68f)/.12f,0.f,1.f);
    b.cover=(1.f-std::exp(-loose/(.02f+.001f*std::exp2(b.middle))))*holds*holds*(3.f-2.f*holds);
    return b;
}
// Of the stones between two sizes (m): how many lie on a square metre, and how wide the one is that has the share `u` (0 to 1) of them below it.
struct Lot {float count=0.f,width=0.f;};
constexpr float FILLS=.6f;      // of the square round a stone
inline Lot lot(const Bed& b,float from,float to,float u){
    constexpr int parts=8;const float low=std::log2(from)+9.96578f,step=(std::log2(to)-std::log2(from))/parts;float many[parts],all=0.f;
    for(int i=0;i<parts;i++){
        const float x=low+(i+.5f)*step,z=(x-b.middle)/(x>b.middle?b.coarse:b.fine),area=.79788f/(b.fine+b.coarse)*std::exp(-.5f*z*z)*step,d=.001f*std::exp2(x);
        many[i]=area/(FILLS*d*d);all+=many[i];
    }
    Lot out;out.count=all*b.cover;if(!(out.count>0.f))return out;
    float left=u*all;int i=0;while(i<parts-1&&left>many[i])left-=many[i++];
    out.width=.001f*std::exp2(low+(i+std::clamp(left/many[i],0.f,1.f))*step);return out;
}
// Share of the ground that lies under stones wider than 6 cm: nothing takes root there. dir: of length 1.
inline float paved(const landsheet::Eye& eye,const double* dir){
    if(!(eye.inside>.5))return 0.f;
    const double x=dir[0]*1.e7,y=dir[1]*1.e7,z=dir[2]*1.e7;const float middle=value(x,y,z,landsheet::grain);if(middle<1.f)return 0.f;
    const float mixed=1.f-value(x,y,z,landsheet::sorting),fine=.35f+3.2f*mixed,coarse=.35f+1.2f*mixed,at=5.9f-middle;
    const float wider=at>0.f?coarse*std::erfc(at/(1.41421f*coarse)):fine+coarse-fine*std::erfc(-at/(1.41421f*fine));
    return wider/(fine+coarse)*(1.f-std::exp(-value(x,y,z,landsheet::loose)/(.02f+.001f*std::exp2(middle))));
}
// River stones have travelled, so some come from other rocks: quartzite, basalt, sandstone.
inline int rockOf(const Bed& b,float u){const float foreign=.5f*b.round;const int others[3]={10,2,6};return u<foreign?others[std::min(2,int(3.f*u/foreign))]:b.rock;}
// Share of light sent back by the weathered skin of each rock of rocks.def, as in planets/materials/table.hpp.
constexpr float SKIN[24][3]={
    {.201f,.165f,.117f},{.289f,.243f,.192f},{.089f,.079f,.068f},{.256f,.229f,.186f},{.184f,.158f,.113f},{.103f,.097f,.086f},
    {.365f,.325f,.278f},{.267f,.235f,.186f},{.377f,.338f,.287f},{.304f,.267f,.224f},{.384f,.283f,.202f},{.128f,.114f,.095f},
    {.193f,.173f,.136f},{.230f,.140f,.071f},{.347f,.274f,.186f},{.114f,.098f,.084f},{.432f,.427f,.378f},{.194f,.189f,.173f},
    {.750f,.750f,.750f},{.750f,.750f,.750f},{.407f,.350f,.180f},{.440f,.387f,.319f},{.655f,.594f,.507f},{.561f,.527f,.464f}};
inline Vec colour(int rock){const float* c=SKIN[std::clamp(rock,0,23)];return {c[0],c[1],c[2]};}
// Up to how many metres the stones of a layer of seeds stand as bodies, through the usual lens. Known land has more large ones, and they end where they are 5 pixels wide.
inline double range(int layer,bool known){
    if(known&&layer<3)return layer==2?200.:layer==1?50.:15.;
    return layer==4?1900.:layer==3?340.:layer==2?72.:layer==1?23.:9.7;
}
constexpr int OWN=32;      // from here on the number a stone carries is its rock in rocks.def plus this
}
