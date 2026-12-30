#pragma once
#include "voxel.hpp"
#include "limnology.hpp"
namespace peri::geo {
#include "ranges-shelter.hpp"
}
// The action solver sends two-band moments rather than millions of
// individual short waves. Reconstruct the instantaneous displacement
// from earth-fixed plane waves dispersed by omega^2=g*k. Each carrier
// has two oppositely travelling components with independent phases.
namespace peri::geo::swellfield {
struct Components {
    F east,north,significant,shortSea,wet;
    inline Components blend(const Components& b,F s)const{
        return {mix(east,b.east,s),mix(north,b.north,s),mix(significant,b.significant,s),
                mix(shortSea,b.shortSea,s),mix(wet,b.wet,s)};
    }
};
inline Components decode(I word){
    F h=toF(shr(word,16)&ivec(255))*(1.f/255.f);
    F wet=sel(h>0,1,0);
    F u=(toF(word&ivec(255))-128.f)*(1.f/127.f);
    F v=(toF(shr(word,8)&ivec(255))-128.f)*(1.f/127.f);
    F q=toF(shr(word,24))*(1.f/255.f);
    return {u*wet,v*wet,20.f*sq(h),q*wet,wet};
}
// Most water pixels and spray samples address one pair of adjacent
// physical swell cells. Remember the exact decoded data, independent of
// location and epoch. Each hit still interpolates at its own position.
struct SwellRow {
    uint64_t words;
    bool valid;
    float low[5],step[5];
    __attribute__((noinline)) void record(uint64_t tag,const uint32_t* p){
        auto left=decode(ivec(int32_t(p[0]))),right=decode(ivec(int32_t(p[1])));
        auto put=[&](int k,F x,F y){
            low[k]=x.v[0];
            step[k]=y.v[0]-x.v[0];
        };
        put(0,left.east,right.east);
        put(1,left.north,right.north);
        put(2,left.significant,right.significant);
        put(3,left.shortSea,right.shortSea);
        put(4,left.wet,right.wet);
        words=tag;
        valid=true;
    }
    inline Components apply(const uint32_t* p,F u){
        uint64_t tag;
        std::memcpy(&tag,p,sizeof(tag));
        if(!valid||words!=tag)record(tag,p);
        auto value=[&](int k){return F(low[k])+F(step[k])*u;};
        return {value(0),value(1),value(2),value(3),value(4)};
    }
};
inline Components sample(V n,double time){
    using namespace atmosphere;
    const auto& field=fields[0];
    F x=frac(.5f+met::angle(n.x,n.z)*.15915494309f)*swell.w;
    F y=lo(swell.h-1,hi(0,(.5f+met::angle(n.y,sqrtF(sq(n.x)+sq(n.z)))*.31830988618f)*swell.h-.5f));
    F i=lo(swell.w-1,floorF(x)),j=lo(swell.h-2,floorF(y));
    I slot=addi(toI(i),muli(toI(j),swell.stride()));
    F u=x-i,v=y-j;
    int first;
    std::memcpy(&first,&slot,sizeof(first));
    bool shared=!any(absF(toF(xori(slot,ivec(first))))>0.f);
    auto read=[&](const std::vector<uint32_t>& image,int bank){
        const auto* p=image.data()+swell.offset;
        if(shared){
            static thread_local SwellRow pair[2][2]{};
            auto a=pair[bank][0].apply(p+first,u);
            auto b=pair[bank][1].apply(p+first+swell.stride(),u);
            return a.blend(b,v);
        }
        auto row=[&](int dy){
            auto a=decode(met::word(p+dy,slot)),b=decode(met::word(p+dy+1,slot));
            return a.blend(b,u);
        };
        return row(0).blend(row(swell.stride()),v);
    };
    float t=field.preciseFraction(time);
    auto now=read(field.current,0);
    auto q=t<1.f&&field.past.size()>=swells?read(field.past,1).blend(now,t):now;
    // Unresolved bays and islands can span coarse dry cells. Normalize
    // contributions by wet area, fading to sheltered water only where
    // there is too little local evidence for a wave direction.
    F fade=smooth(0,.27f,q.wet);
    F inv=fade/hi(.001f,q.wet);
    F height=1.64f*(1.f-fade)+q.significant*inv,local=.583f*(1.f-fade)+q.shortSea*inv;
    if(ranges::enabled()){const F open=newland::openness(n);height=height*open;local=mix(F(1.f),local,open);}
    return {q.east*inv,q.north*inv,height,local,q.wet};
}
struct Mode {Vec axis;float frequency,wavenumber;double rate,seed;};
inline constexpr Mode modes[]={
    {{0.000000000f,0.525731107f,0.850650811f},0.005032712632f,0.031621466f,0.088628106328,0.215100000},
    {{0.000000000f,-0.525731107f,0.850650811f},0.005878894768f,0.036938185f,0.095789575093,0.514100000},
    {{0.525731107f,0.850650811f,0.000000000f},0.003926187672f,0.024668965f,0.078280921811,0.818100000},
    {{-0.525731107f,0.850650811f,0.000000000f},0.004436557232f,0.027875711f,0.083213434610,0.983300000},
    {{0.850650811f,0.000000000f,0.525731107f},0.003514938489f,0.022085010f,0.074067769820,0.277200000},
    {{0.850650811f,0.000000000f,-0.525731107f},0.006553079948f,0.041174216f,0.101133057401,0.184500000},
    {{0.836144341f,-0.426295899f,0.345158583f},0.024691358025f,0.155140378f,0.196310211974,0.424500000},
    {{0.173482055f,-0.652803650f,0.737394990f},0.020746887967f,0.130356542f,0.179947942142,0.882400000},
    {{-0.583734011f,-0.170851858f,0.793765864f},0.017452006981f,0.109654194f,0.165041473590,0.141400000},
    {{-0.201906462f,0.824704861f,0.528295062f},0.015408320493f,0.096813333f,0.155077237214,0.997100000},
    {{0.943841742f,0.184323463f,-0.274203625f},0.031545741325f,0.198207738f,0.221891554400,0.015900000},
    {{0.574290159f,0.740333192f,0.349424640f},0.023148148148f,0.145444104f,0.190076545416,0.315400000},
};
// Shared by the refracted water surface and the material response
// of floating bodies. A band has two independent scalar potentials.
// Their chart cell is half the corresponding geodetic octave.
struct Refraction {
    struct Field {int layer;uint32_t seed;float gain;};
    static constexpr Field patches[4]={{7,0xacc8742bu,.7f},{7,0x86120059u,.64f},
                                       {8,0xed5aa8bbu,.65f},{8,0x39855e17u,.73f}};
    static constexpr float u[6]={1.f,-.463f,-.591f,.89f,-.217f,-.74f};
    static constexpr float v[6]={-.14f,.886f,-.807f,.456f,-.976f,.672f};
};
struct Spectrum {
    bool active=false;
    float height=0,local=0,runup=1,courseEast=0,courseNorth=0;
    struct Line {float phase,c,s,oldC,oldS;};
    Line waves[12];
    // Unweighted direction pairs at the same mechanical instant. The
    // observer-independent amplitudes are evaluated at a remote parcel.
    struct Pair {float c,s,b,t,oldC,oldS,oldB,oldT;};
    Pair phasePair[12];
    limnology::Basin inland;
    void prepare(double x,double y,double z,double scale,double time,bool lakes=true){
        const auto& fld=atmosphere::fields[0];
        active=fld.valid()&&fld.current.size()>=atmosphere::swells;
        if(!active)return;
        Vec n={float(x*scale*1.e-7),float(y*scale*1.e-7),float(z*scale*1.e-7)};
        if(lakes&&plates::pelagos().channels)inland.prepare(n,x*scale,y*scale,z*scale,time);
        auto energy=sample(V(n),time);
        height=energy.significant.v[0];
        local=energy.shortSea.v[0];
        float east=energy.east.v[0],north=energy.north.v[0];
        courseEast=east;
        courseNorth=north;
        float c=std::sqrt(n.x*n.x+n.z*n.z),inv=1.f/std::max(c,1.e-7f);
        Vec course={(east*n.z-north*n.x*n.y)*inv,north*c,(-east*n.x-north*n.z*n.y)*inv};
        runup=.743f+.082f*height/(1+.049f*height)+.113f*std::sqrt(local);
        carriers(height,local,n,course,[&](int bank,int j,float amplitude,float positive,float negative){
            const auto& m=modes[bank*6+j];
            auto& w=waves[bank*6+j];
            double f=(x*m.axis.x+y*m.axis.y+z*m.axis.z)*scale*m.frequency;
            w.phase=float(f-std::floor(f));
            double a=(m.seed-m.rate*time)*6.283185307179586;
            double b=(.173+.6322*m.seed+m.rate*time)*6.283185307179586;
            w.c=amplitude*float(positive*std::cos(a)+negative*std::cos(b));
            w.s=-amplitude*float(positive*std::sin(a)+negative*std::sin(b));
            double lag=m.rate*6.283185307179586*1.41;
            w.oldC=amplitude*float(positive*std::cos(a+lag)+negative*std::cos(b-lag));
            w.oldS=-amplitude*float(positive*std::sin(a+lag)+negative*std::sin(b-lag));
            phasePair[bank*6+j]={float(std::cos(a)),float(-std::sin(a)),float(std::cos(b)),float(-std::sin(b)),
                                 float(std::cos(a+lag)),float(-std::sin(a+lag)),float(std::cos(b-lag)),float(-std::sin(b-lag))};
        });
    }
    template<class Emit> static inline void carriers(float height,float local,Vec n,Vec course,Emit emit){
        // Keep absolute contact relief within the low-flight safety
        // envelope. Unresolved height energy remains in normal spread
        // and whitecaps, including when a high sea exceeds that limit.
        float rms=.25f*height/std::sqrt(1.f+height*height*.126f);
        for(int bank=0;bank<2;bank++){
            float norm=0,forward[6],backward[6];
            for(int j=0;j<6;j++){
                const auto& a=modes[bank*6+j].axis;
                float alignment=course.x*a.x+course.y*a.y+course.z*a.z;
                float normal=n.x*a.x+n.y*a.y+n.z*a.z;
                float energy=std::max(0.f,1.f-normal*normal);
                forward[j]=energy*(1+alignment)*(1+alignment);
                backward[j]=energy*(1-alignment)*(1-alignment);
                norm+=forward[j]*forward[j]+backward[j]*backward[j];
            }
            float fraction=std::clamp(bank?local:1-local,0.f,1.f);
            float amplitude=rms*std::sqrt(2.f*fraction/std::max(.001f,norm));
            for(int j=0;j<6;j++){
                emit(bank,j,amplitude,forward[j],backward[j]);
            }
        }
    }
};
} // namespace peri::geo::swellfield
