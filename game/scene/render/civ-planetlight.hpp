#pragma once
#include "parts.hpp"
// LIGHT FROM BELOW for everything that hangs high over Pelagos: hulls, petals, undersides. One function for all of them, no setting, no colour of its own.
// Under the point lies what the terrain itself says (soil, plants, rock, snow; the sea), covered by the clouds of this moment that hang between the ground and the point,
// each lit by both suns as they stand THERE (dusk: far bright land still counts), then the air's own light between ground and point.
// No sun and no night sky: exactly 0. The night comes from foliage::NightBudget alone. Lamps of towns and landing fields are NOT in it (they are lamps: civ-lampvalue.hpp).
//   planetlight::apply(field, up, metres, seconds)                             directly behind field.at(), and behind any later rule that sets field.down anew: replaces field.down, and in field.rim the half that came from below; returns its share (0 to 1)
//   planetlight::below(normal, metres, seconds, key axis, amber axis, share)   for bodies with a light of their own; units: day units on white (1 = 106,500 lux), full for a face looking straight down
// `metres` counts as everywhere here, the sea at 7790. Begins 1.5 km above the ground, whole from 6 km; below that the light of the place itself holds.
// SAME VALUE FOR EVERY PACKET, WIDTH AND PLAYER: it is worked out at points fixed in the world (a cube grid, 2048 to a side, about 8 km; heights in steps of the root of 2) and blended
// between the eight around each lane. A thread keeps what it has worked out; the full name (point, moment, suns, weather) stands beside it, so a kept value is always the value of that name.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
namespace peri::planetlight {
constexpr int lanes=int(sizeof(F)/sizeof(float)),points=8,side=2048,steps=40;
static_assert(lanes%points==0);
struct Soil {int64_t name=-1;float at[3][points],colour[3][points],ground;};                             // does not change with the hour: eight places under one point
struct Kept {int64_t name=-1;float seconds,key[3];const void* weather;float back[3],ground;};              // what comes back from them at this moment
inline float sum8(F q){float a=0;for(int k=0;k<points;++k)a+=q.v[k];return a;}
inline F eight(const float* p){F v;for(int k=0;k<lanes;++k)v.v[k]=p[k%points];return v;}
inline void place(int64_t name,double* n,double& high){       // name = level, face, row, column
    const int x=int(name&0xfff),y=int(name>>12&0xfff),f=int(name>>24&7),a=f>>1;high=1500.*std::exp2(double(name>>27)*.5);
    double d[3];d[a]=f&1?-1:1;d[(a+1)%3]=double(x)*2/side-1;d[(a+2)%3]=double(y)*2/side-1;const double l=1/std::sqrt(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);for(int k=0;k<3;++k)n[k]=d[k]*l;
}
inline V earth(V site,F& rise){
    const auto c=geo::terrestrial::sample(site);const V leaf=c.foliage*c.foliage;V q=foliage::positive(mix(geo::terrestrial::floorPower(c),leaf,sat(c.crowns)));
    const V sea=mix(V(.019f,.063f,.151f),V(.713f,.806f,.893f),sat((absF(site.y)-.77f)*9.4f));             // sea and sea ice as planetglow.hpp has them
    const auto land=c.elevation>0.f;rise=hi(0.f,c.elevation);return V(sel(land,q.x,sea.x),sel(land,q.y,sea.y),sel(land,q.z,sea.z));
}
inline const Soil& soil(int64_t name){
    static thread_local std::vector<Soil> kept(1<<12);Soil& s=kept[size_t(uint64_t(name)*0x9e3779b97f4a7c15ull>>52)];if(s.name==name)return s;
    double n[3],high;place(name,n,high);const double radius=geo::planets[0][0]*1.e6;
    const F rise0=[&]{F r;earth(V(float(n[0]),float(n[1]),float(n[2])),r);return r;}();s.ground=rise0.v[0];
    const double over=std::max(high-s.ground,1500.),horizon=std::acos(radius/(radius+over));
    double e[3]={n[2],0,-n[0]},m=std::hypot(e[0],e[2]);if(m<1.e-6){e[0]=1;e[2]=0;m=1;}e[0]/=m;e[2]/=m;      // east and north of the point
    const double g[3]={n[1]*e[2]-n[2]*e[1],n[2]*e[0]-n[0]*e[2],n[0]*e[1]-n[1]*e[0]};
    for(int i=0;i<points;++i){                                                                          // two rings, each with half of what a face looking straight down receives
        const double a=std::min((i<4?.577:1.732)*over/radius,.95*horizon),w=(i%4+(i<4?.25:.75))*6.283185307179586/4,c=std::cos(a),p=std::sin(a)*std::cos(w),o=std::sin(a)*std::sin(w);
        for(int k=0;k<3;++k)s.at[k][i]=float(n[k]*c+e[k]*p+g[k]*o);
    }
    F rise;const V q=earth(V(eight(s.at[0]),eight(s.at[1]),eight(s.at[2])),rise);
    for(int i=0;i<points;++i){s.colour[0][i]=q.x.v[i];s.colour[1][i]=q.y.v[i];s.colour[2][i]=q.z.v[i];}
    s.name=geo::ecology::ready()?name:-1;return s;                                                      // before the plants are loaded nothing is kept
}
inline const Kept& corner(int64_t name,float seconds,V key,V amber,const nimbus::Stack& stack){
    static thread_local std::vector<Kept> kept(1<<13);Kept& s=kept[size_t(uint64_t(name)*0x9e3779b97f4a7c15ull>>51)];
    if(s.name==name&&s.seconds==seconds&&s.key[0]==key.x.v[0]&&s.key[1]==key.y.v[0]&&s.key[2]==key.z.v[0]&&s.weather==stack.fresh)return s;
    const Soil& land=soil(name);double n[3],high;place(name,n,high);const double radius=geo::planets[0][0]*1.e6,over=std::max(high-land.ground,1500.);
    const V site(eight(land.at[0]),eight(land.at[1]),eight(land.at[2])),bare(eight(land.colour[0]),eight(land.colour[1]),eight(land.colour[2]));
    F deep(0.f);if(stack.fresh){const auto uv=nimbus::uv(site);deep=hi(0.f,stack.query(uv,F((7850.f+land.ground)*1.e-6f)).overhead-stack.query(uv,F((7790.f+float(high))*1.e-6f)).overhead);}      // only what hangs between the ground and us
    const F cloud=deep*.15f/(deep*.15f+2.f);                                                            // two-stream answer of water droplets
    const auto both=[&](F a){const F t=1.f-cloud;return cloud+a*t*t/(1.f-a*cloud);};const V white(both(bare.x),both(bare.y),both(bare.z));
    const float facing=float((radius/(radius+over))*(radius/(radius+over)))*.92f;                      // the planet fills less than half the sky from high up; air on the way
    const radiometry::Coefficients table(0);V back=white*foliage::NightBudget::glow(site);
    const auto star=[&](V axis,V incident,bool second){const F there=dot(site,axis);const V beam=foliage::boundary::gas(there,second);back=back+white*(beam*hi(0.f,there)+table.read(F(0.f),there,V(.15f),beam).sky)*incident;};
    star(key,radiometry::primary(),false);star(amber,radiometry::amber(),true);
    s.back[0]=sum8(back.x)*facing/points;s.back[1]=sum8(back.y)*facing/points;s.back[2]=sum8(back.z)*facing/points;s.ground=land.ground;
    s.seconds=seconds;s.key[0]=key.x.v[0];s.key[1]=key.y.v[0];s.key[2]=key.z.v[0];s.weather=stack.fresh;s.name=geo::ecology::ready()?name:-1;return s;
}
IN_CITYLIGHT V below(V normal,F metres,float seconds,V key,V amber,F& share)
#ifdef PART_CITYLIGHT
{
    share=F(0.f);V out(0.f);if(!any(metres>9290.f))return out;                                         // 1.5 km over the sea: below that never
    const nimbus::Stack stack{double(seconds)};F ground(0.f);
    for(int i=0;i<lanes;++i){
        const double d[3]={normal.x.v[i],normal.y.v[i],normal.z.v[i]},h=double(metres.v[i])-7790.;if(!(h>1500.)||!std::isfinite(h))continue;
        int a=0;for(int k=1;k<3;++k)if(std::fabs(d[k])>std::fabs(d[a]))a=k;const double big=std::fabs(d[a]);if(!(big>.5))continue;
        const double u=(d[(a+1)%3]/big+1)*.5*side,v=(d[(a+2)%3]/big+1)*.5*side,w=std::min(steps-1e-6,2*std::log2(h/1500.));
        const int x=std::clamp(int(u),0,side-1),y=std::clamp(int(v),0,side-1),z=int(w),f=a*2+(d[a]<0);const double p[3]={u-x,v-y,w-z};double sum[4]={0,0,0,0};
        for(int k=0;k<8;++k){
            const double part=(k&1?p[0]:1-p[0])*(k&2?p[1]:1-p[1])*(k&4?p[2]:1-p[2]);if(!(part>0))continue;
            const Kept& q=corner(int64_t(z+(k>>2))<<27|int64_t(f)<<24|int64_t(y+(k>>1&1))<<12|int64_t(x+(k&1)),seconds,key,amber,stack);for(int j=0;j<3;++j)sum[j]+=part*q.back[j];sum[3]+=part*q.ground;
        }
        out.x.v[i]=float(sum[0]);out.y.v[i]=float(sum[1]);out.z.v[i]=float(sum[2]);ground.v[i]=float(sum[3]);
    }
    share=sel(metres>9290.f,smooth(1500.f,6000.f,metres-7790.f-ground),F(0.f));if(!any(share>0.f))return out;
    const F air=hi(0.f,metres*1.e-6f-.00779f);const radiometry::Coefficients table(0);                 // the air's own light between the ground and us
    const auto haze=[&](V axis,V incident,bool second){const F mu=dot(normal,axis);out=out+incident*table.read(air,mu,V(0.f),foliage::boundary::gas(mu,second)).ground;};
    haze(key,radiometry::primary(),false);haze(amber,radiometry::amber(),true);return out;
}
#else
;
#endif
template<class Field> inline F apply(Field& q,V up,F metres,float seconds){       // returns how much of it is in: 0 below, 1 from 6 km
    F share;const V now=below(up,metres,seconds,q.sun,q.amber,share);if(!any(share>0.f))return F(0.f);
    const V more=(now-q.down)*share;q.down=foliage::positive(q.down+more);q.rim=foliage::positive(q.rim+more*.5f);return share;
}
}
