#pragma once
#include "nightfall.hpp"
#include "ephemeris.hpp"
// What still lights open ground when both suns are down, one rule for every world: the stars, the band of the galaxy, the glow of the air where there is air, and what the ground sends back to its own slopes.
// Light of other worlds and of the ring is NOT in it: they have a size and a phase of their own (planet-bounce.hpp, planet-return.hpp, planetglow.hpp).
// Starlight is a hundred million times weaker than day. An eye used to the dark sees by it all the same, because it opens far wider than the picture's own iris can. `open` is what such an eye makes of it,
// in the units of daylight on level ground of the darkest world. Pale ground sends more light back and closes the eye again; how fast (`pale`) is fitted to pictures: snow stays a night, dust and lava can be walked on.
namespace peri::nightfall {
constexpr float ground[5]={.30f,.51f,.11f,.21f,.56f};      // mean share of light that the ground of each world sends back, as the meter of the eye has it (iris.hpp)
constexpr float open=.0115f,counted=.30f;      // counted: share of the starlit ground that the meter of the picture answers to; with all of it the stars would go out
inline float pale(int world){const float k=ground[2]/ground[std::clamp(world,0,4)];return k*k*std::sqrt(k);}
inline F lightOf(V a){return a.x*.2126f+a.y*.7152f+a.z*.0722f;}
// How far the night has come at this spot: exactly 0 from 6.3 degrees of sun up, nearly 1 in full night.
inline F depth(V up){return sq(1.f-left(dot(up,key())));}
// Light that the other worlds send to level ground here, in units of daylight: how large each looks, how much of its day side it shows and how high it stands. An eye that sees by it has closed too far for the stars.
inline float otherWorlds(int here,ephemeris::Vector up,double solar){
    struct Kept {int here=-1;double x=0.,y=0.,z=0.,solar=0.;float sum=0.f;};static thread_local Kept kept;      // a picture asks once for every strip
    if(kept.here==here&&kept.x==up.x&&kept.y==up.y&&kept.z==up.z&&kept.solar==solar)return kept.sum;
    const auto home=ephemeris::positionSolar(here,solar);const auto suns=ephemeris::starsSolar(solar);double sum=0.;
    for(int i=0;i<5;++i)if(i!=here){
        const auto there=ephemeris::positionSolar(i,solar);const auto way=there.center-home.center-home.local.forward(up)*(::world[here].radius*1.e6);
        const double d=way.length(),size=::world[i].radius*1.e6/d,high=home.local.inverse(way*(1./d)).dot(up);
        if(high<=-size)continue;
        const auto light=ephemeris::observe(there,suns);const auto back=there.local.inverse(way*(-1./d));
        const auto phase=[&](double mu){mu=std::clamp(mu,-1.,1.);return (std::sqrt(1.-mu*mu)+(M_PI-std::acos(mu))*mu)*(2./(3.*M_PI));};      // a matt globe
        sum+=ground[i]*size*size*(light.mainFlux*phase(light.key.dot(back))+.11*light.amberFlux*phase(light.amber.dot(back)))*std::clamp((high+size)/(1.+size),0.,1.);
    }
    kept={here,up.x,up.y,up.z,solar,float(sum)};return kept.sum;
}
// The eye of this picture. It belongs to who looks, not to the place: somebody in daylight, or high up in dark space beside a sunlit world, sees no starlit ground. The sun takes minutes to set, so the eye follows it without a memory of its own.
struct Eye {
    static inline thread_local float used=0.f,night=0.f;      // night: how far it is night for this eye. used: how far it sees by the stars, less where other worlds shine
    float before=used,beforeNight=night;
    explicit Eye(const Camera& c){
        used=night=0.f;if(c.nearBody<0||c.nearBody>4||!ephemeris::enabled())return;
        const double x=c.nearEye[0],y=c.nearEye[1],z=c.nearEye[2],far=std::sqrt(x*x+y*y+z*z),high=std::max(0.,far-::world[c.nearBody].radius);      // thousands of km
        if(!(far>0.)||!std::isfinite(far))return;
        const float near=float(std::clamp(1.-(high-.03)/.57,0.,1.));      // whole up to 30 km, gone at 600 km
        night=near*near*(3.f-2.f*near)*depth(V(float(x/far),float(y/far),float(z/far))).v[0];
        if(!(night>0.f))return;
        const float own=open*pale(c.nearBody);used=night*own/(own+otherWorlds(c.nearBody,{x/far,y/far,z/far},ephemeris::solarTime(c.preciseTime())));
    }
    ~Eye(){used=before;night=beforeNight;}
    Eye(const Eye&)=delete;Eye& operator=(const Eye&)=delete;
};
// The band of the galaxy, in the axes of the world that is being drawn: its pole and its bright middle (galaxy.hpp).
struct Band {V pole,middle;};
inline const Band& band(){
    struct Kept {int body=-1;double time=0.;Band band;};static thread_local Kept kept;const int body=ephemeris::body();const double time=ephemeris::time();
    if(kept.body==body&&kept.time==time)return kept.band;
    const auto& axes=ephemeris::axes(body,time);const V x=lightVector(axes.x),y=lightVector(axes.y),z=lightVector(axes.z);
    const auto turn=[&](V v){return V(dot(x,v),dot(y,v),dot(z,v));};
    kept={body,time,{turn(V(-.4243f,.9009f,-.0910f)),turn(V(.0077f,.1041f,.9945f))}};return kept.band;
}
// The glow of a sky that shines by itself, as it is drawn over this place, on a face with normal n: clouds of ash over lava. It comes from above: a face that looks sideways has a quarter, one that hangs over has none. A little over half of it, fitted to pictures: with more the lava no longer stands out. Only within the reach of the solved sky, and only as far as the day is gone.
template<class Frame> inline V skyglow(const Frame& f,V dp,V n,V up){
    if(!f.dome||!(Eye::night>0.f))return V(0.f);
    return f.dome->ambient(n)*(.55f*Eye::night*sq(sat(.5f+.5f*dot(n,up)))*depth(up)*smooth(47200.f*47200.f,4900.f*4900.f,dot(dp,dp)));
}
// Light on a face with normal n. The band is always up somewhere: its highest point, drawn towards the bright middle, stands for all of it and gives slopes and stones a bright and a dark side.
inline V starlit(V n,V up,int world){
    if(!(Eye::used>0.f))return V(0.f);
    const F gone=depth(up);if(!any(gone>0.f))return V(0.f);
    const Band& sky=band();
    V high=up-sky.pole*dot(up,sky.pole)+sky.middle*.85f;high=high+up*hi(0.f,.45f-dot(high,up));high=high*(1.f/sqrtF(hi(1.e-6f,dot(high,high))));
    const F level=dot(n,up),toBand=dot(n,high);
    return V(.93f,.98f,1.10f)*(gone*(Eye::used*open*pale(world))*(.15f*(.5f+.5f*level)+1.20f*sq(sat(.25f+.75f*toBand))+.05f*(.5f-.5f*level)));
}
// The one strength of the night sky, on level ground and on clouds.
inline V nightSky(V up,int world){return starlit(up,up,world);}
}
