#pragma once
#include "voxel.hpp"
#include "limnology.hpp"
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
inline Components sample(V n,float time){
    using namespace atmosphere;
    const auto& field=fields[0];
    F x=frac(.5f+met::angle(n.x,n.z)*.15915494309f)*swell.w;
    F y=lo(swell.h-1,hi(0,(.5f+met::angle(n.y,sqrtF(sq(n.x)+sq(n.z)))*.31830988618f)*swell.h-.5f));
    F i=lo(swell.w-1,floorF(x)),j=lo(swell.h-2,floorF(y));
    I slot=addi(toI(i),muli(toI(j),swell.stride()));
    F u=x-i,v=y-j;
    auto read=[&](const std::vector<uint32_t>& image){
        const auto* p=image.data()+swell.offset;
        auto row=[&](int dy){
            auto a=decode(met::word(p+dy,slot)),b=decode(met::word(p+dy+1,slot));
            return a.blend(b,u);
        };
        return row(0).blend(row(swell.stride()),v);
    };
    float t=field.fraction(time);
    auto now=read(field.current);
    auto q=t<1.f&&field.past.size()>=swells?read(field.past).blend(now,t):now;
    // Unresolved bays and islands can span coarse dry cells. Normalize
    // contributions by wet area, fading to sheltered water only where
    // there is too little local evidence for a wave direction.
    F fade=smooth(0,.27f,q.wet);
    F inv=fade/hi(.001f,q.wet);
    return {q.east*inv,q.north*inv,1.64f*(1.f-fade)+q.significant*inv,
            .583f*(1.f-fade)+q.shortSea*inv,q.wet};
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
struct Spectrum {
    bool active=false;
    float height=0,local=0,runup=1;
    struct Line {float phase,c,s,oldC,oldS;};
    Line waves[12];
    limnology::Basin inland;
    void prepare(double x,double y,double z,double scale,double time){
        const auto& fld=atmosphere::fields[0];
        active=fld.valid()&&fld.current.size()>=atmosphere::swells;
        if(!active)return;
        Vec n={float(x*scale*1.e-7),float(y*scale*1.e-7),float(z*scale*1.e-7)};
        if(plates::pelagos().channels)inland.prepare(n,x*scale,y*scale,z*scale,time);
        auto energy=sample(V(n),float(time));
        height=energy.significant.v[0];
        local=energy.shortSea.v[0];
        float east=energy.east.v[0],north=energy.north.v[0];
        float c=std::sqrt(n.x*n.x+n.z*n.z),inv=1.f/std::max(c,1.e-7f);
        Vec course={(east*n.z-north*n.x*n.y)*inv,north*c,(-east*n.x-north*n.z*n.y)*inv};
        runup=.743f+.082f*height/(1+.049f*height)+.113f*std::sqrt(local);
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
                const auto& m=modes[bank*6+j];
                auto& w=waves[bank*6+j];
                double f=(x*m.axis.x+y*m.axis.y+z*m.axis.z)*scale*m.frequency;
                w.phase=float(f-std::floor(f));
                double a=(m.seed-m.rate*time)*6.283185307179586;
                double b=(.173+.6322*m.seed+m.rate*time)*6.283185307179586;
                w.c=amplitude*float(forward[j]*std::cos(a)+backward[j]*std::cos(b));
                w.s=-amplitude*float(forward[j]*std::sin(a)+backward[j]*std::sin(b));
                double lag=m.rate*6.283185307179586*1.41;
                w.oldC=amplitude*float(forward[j]*std::cos(a+lag)+backward[j]*std::cos(b-lag));
                w.oldS=-amplitude*float(forward[j]*std::sin(a+lag)+backward[j]*std::sin(b-lag));
            }
        }
    }
};
} // namespace peri::geo::swellfield
