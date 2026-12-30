#pragma once
#include "irradiance.hpp"

namespace peri::yard {
// Tags 30..54 and 60..84 encode a convoy's world and berth in the skin.
// Two points on one hull can straddle the terminator. Evaluate incident
// light where the ray hit, independently of the observer's own eclipse.
struct FleetLight {
    static V transit(int body,V pos,V light,float radius,float time){
        const float r=world[body].radius+radiometry::base(body);
        const F d2=dot(pos,pos),axis=dot(pos,light);
        const F tangent=hi(0,d2-sq(axis));
        const F arc=hi(.00001f,-axis*radius);
        // Reject direct-sky packets. Keep the angular footprint of the
        // stellar disc and the entire atmosphere on grazing chords.
        const float air=(body==1||body==2)?0.f:.136f;
        const auto candidate=(axis<0)&(tangent<sq(r+air+arc));
        if(!any(candidate))return V(1);
        auto dark=candidate&(tangent<sq(hi(0,r-arc)));
        if(all(dark))return V(0);
        const F range=sqrtF(hi(1.e-8f,d2));
        const F h=hi(0,range-r);
        const V attenuation=radiometry::beam(body,pos*(1/range),h,axis/range,radius,time);
        return sel(candidate,sel(dark,V(0),attenuation),V(1));
    }
    __attribute__((noinline)) static void incident(const radiometry::Context& sky,V point,F skin,V& key,V& fill){
        const F id=floorF((skin-1.f)*(1.f/64.f));
        const F slot=sel(id>59.5f,id-60.f,id-30.f);
        const V here=sky.fromEye(point);
        const V white=peri::key(),amber=peri::sunlight();
        const float a=::ephemeris::enabled()?float(::ephemeris::sun().mainAngle):.0055f;
        const float b=::ephemeris::enabled()?float(::ephemeris::sun().amberAngle):.0029f;
        for(int w=0;w<5;w++){
            const auto aboard=absF(slot-float(5*w+2))<2.5f;
            if(!any(aboard))continue;
            V pos=here;
            if(sky.body!=w){
                if(sky.body>=0)pos=pos+V(world[sky.body].pos);
                pos=pos-V(world[w].pos);
            }
            pos=sel(aboard,pos,V(0,world[w].radius+.4f,0));
            V main=transit(w,pos,white,a,sky.seconds);
            V rim=transit(w,pos,amber,b,sky.seconds);
            if(w==0||w==2){
                // The moon and ocean world share a rotating chart.
                // Either can hide a star as seen from the other's orbit.
                const int other=2-w;
                const V moon=pos+(V(world[w].pos)-V(world[other].pos));
                main=main*transit(other,moon,white,a,sky.seconds);
                rim=rim*transit(other,moon,amber,b,sky.seconds);
            }
            key=sel(aboard,radiometry::primary()*main,key);
            fill=sel(aboard,radiometry::amber()*rim,fill);
        }
    }
};
}
