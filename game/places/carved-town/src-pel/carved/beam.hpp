#pragma once
// Rays to the sun through one rock. From every cube of half a metre and for every direction (steps of a quarter of a degree) one beam wide enough to hold all such rays is followed once:
// does solid rock cut it off as a whole, and if not, from which distance on is it wholly in air? Later rays only look at the stretch before that. Nothing is guessed: an unsure stretch is looked at as before. Same answers, so same pixels.
#include "carved/brick.hpp"
#include <atomic>
#include <memory>
namespace carved {
constexpr double SKIN=.58;      // rock whose rim() is less is a skin over the land that the eye does not see: it throws no shadow
struct Beams {
    static constexpr uint32_t SIZE=1u<<20;static constexpr double CUBE=.5,STEP=1/256.;std::unique_ptr<std::atomic<uint64_t>[]> kept{new std::atomic<uint64_t>[SIZE]()};
    static uint32_t mix(uint32_t a){a^=a>>16;a*=0x7feb352du;a^=a>>15;a*=0x846ca68bu;return a^a>>16;}
    // Follows the beam. -1: cut off; else metres after which it is free
    static double follow(const Pack& p,V3 o,V3 d){
        double b=1e9;for(int k=0;k<3;++k)if(std::abs(d[k])>1e-12)b=std::min(b,std::max((p.lo[k]-o[k])/d[k],(p.hi[k]-o[k])/d[k]));double s=0,unsure=0;
        for(int n=0;n<4000&&s<b;++n){const V3 q=o+d*s;const Pack::Spot t=p.find(q);double v=p.value(t,q);if(t.ref>>30!=2){const double c=(q-t.lo-V3{t.size/2,t.size/2,t.size/2}).size();v=v>0?std::max(0.,v-c):std::min(0.,v+c);}
            const double need=(.45+.0036*s)*1.25+.08;if(v<=-need){if(rim(q,p.lo,p.hi)>SKIN+.02)return -1;s+=.5;unsure=s;continue;}if(v>=need){s+=std::max(v*.85-need,.10);continue;}s+=std::max(.12,(need-std::abs(v))*.5);unsure=s;}
        return s<b?1e9:unsure;}
    // true: the ray is cut off. Else `far` is made shorter where the rest of the way is known to be free
    bool cut(const Pack& p,V3 o,V3 d,double& far)const{
        const V3 a=o-p.lo;int c[3];for(int k=0;k<3;++k){c[k]=int(std::floor(a[k]/CUBE));if(c[k]<0||c[k]>=p.head.n[k]*8)return false;}
        const uint64_t cube=(uint64_t(c[1])*uint64_t(p.head.n[2]*8)+uint64_t(c[2]))*uint64_t(p.head.n[0]*8)+uint64_t(c[0]);const int x=int(std::lround(d.x/STEP)),y=int(std::lround(d.y/STEP)),z=int(std::lround(d.z/STEP));
        const uint32_t way=mix(uint32_t(x)*0x9e3779b1u^mix(uint32_t(y)*0x85ebca6bu^mix(uint32_t(z)+77u)));const uint64_t name=(cube<<24|(way&0xffffffu))+1;auto& e=kept[mix(uint32_t(cube)^way)&(SIZE-1)];const uint64_t had=e.load(std::memory_order_relaxed);uint32_t say;
        if(had>>11==name)say=uint32_t(had&2047u);else{const double f=follow(p,p.lo+V3{(c[0]+.5)*CUBE,(c[1]+.5)*CUBE,(c[2]+.5)*CUBE},V3{x*STEP,y*STEP,z*STEP}.unit());say=f<0?2047u:f>500?2046u:uint32_t(std::ceil(f*4));e.store(name<<11|say,std::memory_order_relaxed);}
        if(say==2047u)return true;if(say<2046u)far=std::min(far,say*.25+.9);return false;}
};
}
