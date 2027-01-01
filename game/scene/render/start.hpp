#pragma once
// What is made before the first picture, and before each of them. Its bodies are in parts/start.cpp only.
const peri::Maps& peri_host_maps(){static const peri::Maps saved;return saved;}
int surveyTowns(){
    using namespace peri::metropolis;
    if(!Skyline::enabled()||!(conurbation::policy()&2))return 2;
    int count=0;
    for(int id:{0,2,3,4})count+=conurbation::departures(settlements(id));
    return count?0:1;
}
void warmSettlements(){
    using namespace peri::metropolis;
    if(!Skyline::enabled()||!(conurbation::policy()&2))return;
#if defined(PERI_NATIVE) && defined(__cpp_exceptions)
    (void)peri::yard::paths::TreeStorage<peri::colonies::Primitive>::source();
    (void)peri::yard::paths::TreeStorage<peri::yard::paths::Tree::Node>::source();
#endif
    // The survey uses permanent terrain fields only. Simulation streams
    // and pilot cameras need not be connected at worker start.
    for(int id:{0,2,3,4})conurbation::Foundations::prepare(settlements(id));
}
void renderBeamBegin(const Camera* c,int count){const civtrim::Scope atWork;
    peri::geo::Garden::StandOptics::sources().advance(count>0&&!civtrim::scarce());
    const ephemeris::SolarScope solarClock(count>0?ephemeris::solarFrame(*c):ephemeris::SolarFrame{});
    peri::poles::settle();
    peri::sharedviews::begin(c,count);
    peri::staging::begin(c,count);
    peri::Aurelia::SharedBeams::begin(c,count);
    peri::pelagic::Beam::begin(c,count);
}
// civ{
#include "start-tables.hpp"
#include "town-tables.hpp"
#include "civ-prepare.hpp"
// civ}

#include "arriving.hpp"
#include <chrono>
#include <mutex>
// PERI_CIV_VESPERDOME=1. Mean over the sky, weighed for level ground, of what a ray from the place outwards collects: 64 fixed rays, the same for every camera, strip and player. No sun discs.
namespace peri::civcitydraw {
void domeAt(const Camera& c,const double* at,std::array<float,3>& to){
    static const bool on=[]{const char* q="1";return q&&*q=='1';}();if(!on||!volcanism::valid())return;
    // One answer for the same place, moment and weather. Rounded to a centimetre: the place is worked out from the eye.
    const auto& f=atmosphere::fields[0];const double when=c.preciseTime();std::array<double,8> key{std::round(at[0]*100),std::round(at[1]*100),std::round(at[2]*100),when,double(f.preciseFraction(when)),double(f.current.size()),0,0};
    {const size_t n=f.current.size();for(size_t i=0;i<16;++i)key[6]=key[6]*1.37+double(f.current[n*i/16]);}
    struct Held {std::array<double,8> key;std::array<float,3> light;};static std::mutex door;static std::vector<Held> held;static size_t next=0;std::lock_guard<std::mutex> hold(door);
    for(const Held& h:held)if(h.key==key){to=h.light;return;}
    const auto t0=std::chrono::steady_clock::now();
    const double x=std::round(at[0]*100)*.01,y=std::round(at[1]*100)*.01,z=std::round(at[2]*100)*.01,r=std::sqrt(x*x+y*y+z*z),s=(1.+60./r)*1e-6;      // 60 m over the place
    Camera q=c;q.nearBody=3;q.nearEye[0]=x*s;q.nearEye[1]=y*s;q.nearEye[2]=z*s;
    ephemeris::Scope scope(3,when);const auto air=std::make_unique<Weather>(q,3);const V up(float(x/r),float(y/r),float(z/r)),e=norm(cross(up,V(.123f,.871f,.476f))),n=cross(up,e);
    constexpr int rays=64;double sum[3]{};
    for(int i=0;i<rays;i+=lanes){
        V d;for(int k=0;k<lanes;++k){const double u=(i+k+.5)/rays,a=(i+k)*2.399963229728653,w=std::sqrt(u);d.x.v[k]=float(w*std::cos(a));d.y.v[k]=float(std::sqrt(1.-u));d.z.v[k]=float(w*std::sin(a));}
        V got(0.f);air->apply(norm(e*d.x+up*d.y+n*d.z),F(100000.f),F(.05f),got,F(1));for(int k=0;k<lanes;++k){sum[0]+=got.x.v[k];sum[1]+=got.y.v[k];sum[2]+=got.z.v[k];}
    }
    for(int k=0;k<3;++k)to[size_t(k)]=float(sum[k]/rays);
    if(held.size()<32)held.push_back({key,to});else held[next++%32]={key,to};
    static const bool say=std::getenv("PERI_CIV_SKYSAY")!=nullptr;if(say)std::fprintf(stderr,"VESPERDOME %.3f light %.5f %.5f %.5f in %.2f ms\n",when,to[0],to[1],to[2],std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count());
}
}
// Places are objects of their own: they ask by this name. at: metres, axes of the world this thread is drawing.
extern "C" void peri_civ_open(const double* at,double* share){
    const auto& o=peri::civcitydraw::openSky;const auto q=peri::arriving::at(o.body,{at[0],at[1],at[2]},o.seconds);share[0]=q.main;share[1]=q.second;
    static const bool tell=std::getenv("PERI_CIV_CHECK")!=nullptr;static thread_local double said=-1;
    if(tell&&said!=share[0]+2*share[1]){said=share[0]+2*share[1];std::fprintf(stderr,"PERI_CIV: of the two suns %.4f and %.4f arrive\n",share[0],share[1]);}
}

extern "C" const uint32_t* peri_live_annual(size_t* count){
    const auto& grid=peri::geo::climate::annual().grid;
    *count=grid.size();
    return grid.data();
}
