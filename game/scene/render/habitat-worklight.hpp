#pragma once
#include "habitat-convoy.hpp"
#include "habitat-orbits.hpp"
#include "habitat-rays.hpp"
#include "habitat-emitters.hpp"
#include "metal.hpp"

namespace peri::yard {
// Exposure in Lambertian-white light units. The lamps move with the
// transfer spreaders, service tugs around the loading deck. No screen bloom.
struct WorkLight {
    Axes frame{};
    Pt spreader[2]{},tug[2]{};
    bool present=false;
    bool visiting=false;
    // These apertures travel with the ship, including the moving
    // spreaders. The diode aim differs from the mounting face.
    // Work in the latter's tangent frame when tracing the source.
    V source(Metal& finish,const paths::Scene* scene,V point,V checked,
             V L,V face,F range,F gain,float a,float b,F slide=0.f)const{
        using Lamps=metropolis::Lanterns;
        static const Lamps optics=[](){Lamps l;l.finite=Lamps::quality();return l;}();
        V normal=along(face);
        gain=gain*smooth(.001f,.14f,-dot(L,normal));
        auto live=gain>.00013f;
        if(!any(live))return V(0);
        gain=mask(gain,live);
        V shift=checked*.014f;
        if(scene&&scene->ready()){
            if(scene->visit){
                Surface hit(mask(range-.035f,live));
                scene->trace(hit,point+shift,L);
                gain=mask(gain,hit.skin<.5f);
            }else{
                Lamps::Lamp lens{{},{},{},{},a,0,.125f*b*b,0,0,0,1,b};
                V center=L*range-shift-V(frame.z.f())*slide;
                F open=optics.aperture(*scene,point+shift,lens,center,V(frame.z.f()),
                                       normal,L,range,mask(1.f,live),~0u,true);
                gain=gain*open;
            }
        }
        F initial=finish.alpha2;
        float size=a*a+b*b;
        finish.alpha2=lo(1.f,initial+size/(12.f*sq(range)+size));
        V value=finish.light(L)*gain;
        finish.alpha2=initial;
        return value;
    }
    void port(const Axes& ship,double half,const fleet::Track& track,double t){
        frame=ship.shift({0.,0.,.44*half});
        present=visiting=true;
        for(int i=0;i<2;++i){
            const auto o=fleet::launch(track,t,i);
            const double s=i?-1.:1.;
            tug[i]={o.x-9.36*s,o.y-.18,o.z-.44*half};
        }
    }
    // Backlit locks need practicals on their street side. Area fades
    // are confined to the die cutoffs. The same geometry that casts
    // daylight shadows screens each light from its receiver.
    __attribute__((noinline)) V berth(V point,Metal& finish,V checked,const paths::Scene* scene)const{
        V p=local(point);
        auto active=(absF(p.z)<118.f)&(absF(p.y)<76.f)&(absF(p.x)>84.f)&(absF(p.x)<328.f);
        if(!any(active))return V(0);
        F sign=signCopy(1.f,p.x);
        V result(0);
        auto lamp=[&](V at,V towards,V tint,float energy,float narrow,float outer,float far,V face,float a,float b){
            const V delta=at-p;
            const F length2=dot(delta,delta);
            if(!any(active&(length2<far*far)))return;
            F r=sqrtF(hi(1.e-6f,length2));
            const V unit=delta*(1/r),L=along(unit);
            F gain=mask(smooth(outer,narrow,-dot(unit,towards))*smooth(far,.79f*far,r)*
                        (energy/(18.f+length2)),active&(dot(L,finish.n)>.001f));
            result=result+source(finish,scene,point,checked,L,face,r,gain,a,b)*tint;
        };
        // Packet-level early exits use the analytic range. Never
        // reject a live lane based on a narrower centre-line test.
        for(int i=-1;i<=1;i++){
            const float z=i*37.f;
            if(Kit::tower()&4){
                for(float panel:{-1.94f,1.94f})
                    lamp(V(sign*180.f,32.062f,z+panel),V(-.682f*sign,-.731f,0),
                         i?V(.708f,.849f,1):V(.98f,.771f,.571f),146.5f,.930f,.52f,92.f,V(0,-1,0),1.71f,1.9f);
            }else lamp(V(sign*180.f,32.067f,z),V(-.682f*sign,-.731f,0),
                        i?V(.704f,.862f,1):V(1,.697f,.418f),179.f,.893f,.62f,92.f,V(0,-1,0),3.7f,1.9f);
        }
        if(Kit::tower()&4){
            // The cone cannot cross a bay midplane. Resolve the nearest
            // finite source per SIMD lane. Use the same hull shadow rays.
            F station=lo(1.f,hi(-1.f,floorF(p.z*(1.f/35)+.5f)));
            lamp(V(sign*160.31f,-10.023f,station*35.f),V(-.433f*sign,.901f,0),
                 V(1,.514f,.233f),47.f,.985f,.798f,26.5f,V(0,1,0),2.92f,.665f);
        }
        // A nose work light follows the launch towards each collar.
        const V at=sel(p.x>0,V(tug[0].f()),V(tug[1].f()));
        lamp(at,V(-sign,0,0),V(.63f,.83f,1),334.f,.997f,.922f,171.f,V(-sign,0,0),.30f,.192f);
        return result;
    }

    void prepare(const Axes& ship,double t){
        frame=ship;
        present=true;
        for(int i=0;i<2;++i){
            spreader[i]=Convoy::head(t,i?1:-1);
            tug[i]=Convoy::escort(t,i?1:-1)+Pt{9.31,-.18,.0};
        }
    }
    V local(V position)const{
        return frame.local(position-V(frame.base.f()));
    }
    V along(V v)const{
        return V(frame.x.f())*v.x+V(frame.y.f())*v.y+V(frame.z.f())*v.z;
    }
    __attribute__((noinline)) V deck(V point,Metal& finish,V checked,const paths::Scene* scene)const{
        if(visiting)return berth(point,finish,checked,scene);
        V here=local(point);
        auto inside=(absF(here.z)<394.f)&(absF(here.y)<162.f)&(here.x<34.f)&(here.x>-245.f);
        if(!any(inside))return V(0);
        V result(0);
        auto lamp=[&](V at,V aim,V tint,float energy,float narrow,float outer,float far,V face,float a,float b){
            V relative=at-here;
            F r2=dot(relative,relative);
            if(!any(inside&(r2<far*far)))return;
            F distance=sqrtF(hi(.00001f,r2));
            V unit=relative*(1/distance),L=along(unit);
            F gain=smooth(outer,narrow,-dot(unit,aim))*smooth(far,.79f*far,distance)*(energy/(22.f+r2));
            gain=mask(gain,inside&(dot(L,finish.n)>.001f));
            result=result+source(finish,scene,point,checked,L,face,distance,gain,a,b)*tint;
        };
        // One pair of overlapping floodlights on the headers of each
        // service bay. Their mounts are 56 m apart along the boat deck.
        F index=floorF((here.z+308.f)*(1.f/56));
        // The two service strips illuminate the recessed gallery and
        // its window returns. A 38 m panel is never a point source.
        // Integrate the luminous line, then trace its actual extent.
        auto gallery=inside&(here.x>-24.f)&(here.x<8.f)&(absF(here.y)<11.72f);
        if(any(gallery)){
            F station=floorF((here.z+336.f)*(1.f/56))*56.f-308.f;
            F x=here.z-station;
            for(float side:{-1.f,1.f}){
                V delta=V(-2.63f,11.718f*side,station)-here;
                F nearest=sq(hi(0.f,absF(x)-19.345f))+sq(delta.x)+sq(delta.y);
                auto facing=gallery&(absF(station)<309.f)&(nearest<20.f*20.f);
                if(!any(facing))continue;
                F slide;
                F integral=metropolis::Lanterns::strip(x,sq(delta.x)+sq(delta.y)+.261f,19.345f,slide);
                V r=delta+V(0,0,slide);
                F r2=hi(.00001f,dot(r,r)),range=sqrtF(r2);
                V unit=r*(1.f/range),L=along(unit);
                F reach=smooth(20.f,12.f,sqrtF(nearest))*smooth(28.f,21.f,absF(x));
                F gain=mask(15.6f*integral*r2*sat(side*unit.y)*reach,facing&(dot(finish.n,L)>0.f));
                result=result+source(finish,scene,point,checked,L,V(0,-side,0),range,gain,19.345f,.73f,slide)
                             *V(.42f,.869f,1.f);
            }
        }
        for(int j=0;j<2;j++){
            F z=(index+j)*56.f-308.f;
            z=sel(absF(z)<309.f,z,F(-1.e4f));
            lamp(V(-9.326f,14.64f,z),V(-.895f,-.446f,0),V(.72f,.886f,1.f),73.f,.884f,.495f,95.f,V(-1,0,0),2.22f,.405f);
            lamp(V(-9.326f,-14.64f,z),V(-.895f,.446f,0),V(1.f,.661f,.317f),63.f,.889f,.449f,86.f,V(-1,0,0),2.22f,.405f);
        }
        for(int i=0;i<2;i++){
            const float s=i?1.f:-1.f;
            lamp(V(spreader[i].f())+V(-16.98f,-13.271f*s,0),V(.33f,-.944f*s,0),
                 V(1,.57f,.228f),43.f,.807f,.329f,52.f,V(0,-s,0),4.35f,.74f);
            lamp(V(tug[i].f()),V(1,0,0),V(.647f,.814f,1),144.f,.992f,.851f,166.f,V(1,0,0),.30f,.192f);
        }
        return result;
    }
};
}
