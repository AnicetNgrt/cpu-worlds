// Co-rotating tether finite-volume model. Kinematic cabins exert a
// reaction on the flexible line. All integration distances are in metres.
#include "spindle.hpp"
#include "spindle-restart.hpp"
#include <chrono>
#include <thread>
#include <cstdio>
#include <cstdlib>
#include <cassert>
#include <string>

using namespace spindle;
static constexpr int steps=320;
struct Prefix { uint32_t n,seq; double seconds; };
static_assert(sizeof(Prefix)==16);

static void validate(String& sim){
    for(auto& q:sim.site){
        if(!std::isfinite(q.p.dot(q.p))||!std::isfinite(q.v.dot(q.v))||
           q.p.y < -1e-4 || q.p.y > span+1e-4 ||std::hypot(q.p.x,q.p.z)>200000)std::exit(13);
    }
    for(auto& e:sim.rope){
        if(!(e.force>0&&e.force/e.area<32e9))std::exit(14);
    }
}
int main(int argc,char** argv){
    using Clock=std::chrono::steady_clock;
    const int frames=argc>1?std::atoi(argv[1]):3;
    const int ms=argc>2?std::atoi(argv[2]):0;
    const int interval=argc>3?std::max(1,std::atoi(argv[3])):1;
    const char* file=argc>4?argv[4]:nullptr;
    const bool test=std::getenv("PERI_LIFT_STUDY");
    auto start=Clock::now();
    if(test){
        String rest;
        for(int i=0;i<24000;i++)rest.advance(false);
        double error=0;
        for(auto& q:rest.site)error=std::max(error,(q.p-Vec{0,q.y,0}).length());
        std::fprintf(stderr,"unforced drift %.9g m\n",error);
        if(error>.01)return 7;
    }
    String sim;
    uint32_t prior=restore(sim,file);
    if(prior)validate(sim);
    double mass=0,peak=0,maxd=0,stretch=0,high=0;
    for(auto& q:sim.site)mass+=q.m;
    for(int i=0;frames<=0||i<frames;i++){
        std::this_thread::sleep_until(start+std::chrono::milliseconds(int64_t(i)*ms));
        if(i||prior)for(int j=0;j<steps;j++)sim.advance();
        validate(sim);
        auto snap=sim.capture(prior+uint32_t(i+1));
        if(test){
            for(auto& q:sim.site){
                stretch=std::max(stretch,std::abs(q.p.y-q.y));
                high=std::max(high,q.v.length());
            }
            peak=std::max(peak,sim.maxStress);
            maxd=std::max(maxd,snap.deflection);
            continue;
        }
        if(i%interval!=0)continue;
        persist(sim,snap.seq,file);
        Prefix prefix{sizeof(snap),snap.seq,double(snap.seq-1)};
        if(std::fwrite(&prefix,sizeof(prefix),1,stdout)!=1||
           std::fwrite(&snap,sizeof(snap),1,stdout)!=1||std::fflush(stdout)!=0)return 5;
    }
    if(test)std::fprintf(stderr,"t %.1f s, kg %.6e, maxGPa %.7f, minT %.6g, max deflection %.3f m, axial %.3f m, max speed %.4f m/s, %.6f ms/step\n",
           sim.t,mass,peak*1.e-9,sim.minForce,maxd,stretch,high,
           std::chrono::duration<double,std::milli>(Clock::now()-start).count()/frames);
}
