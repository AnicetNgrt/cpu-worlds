#pragma once
#include "habitat-apertures.hpp"

namespace peri::metropolis {
// A photocell measures the light already reaching its work plane.
// Its footprint is attached to the installation. Camera direction,
// worker bounds and the previous shutter play no role in the circuit.
struct Photocell {
    using Lamp=Lanterns::Lamp;
    using Scene=yard::paths::Scene;
    using Pt=colonies::Pt;
    static constexpr int lanes=sizeof(F)/4;
    static float Y(V v){return .2126f*v.x.v[0]+.7152f*v.y.v[0]+.0722f*v.z.v[0];}
    struct Stamp {Pt center;float value;size_t index;};
    struct Probes {V sky;F along,across;};
    static Probes probes(){
        Probes p;
        for(int i=0;i<lanes;i++){
            int j=i%8;
            float r=std::sqrt((float(j)+.5f)*.125f);
            float a=2.39996323f*j;
            p.sky.x.v[i]=r*std::cos(a);p.sky.y.v[i]=std::sqrt(1.f-r*r);p.sky.z.v[i]=r*std::sin(a);
            p.along.v[i]=float(j*5%8-3.5)*.25f;
            p.across.v[i]=float(j-3.5)*.25f;
        }
        return p;
    }
    static float mean(F a){
        float s=0;
        for(int i=0;i<8;i++)s+=a.v[i];
        return s*.125f;
    }
    static float measure(const Lamp& l,const Scene& local,const Scene& sky,float white,float amber,float dome){
        static const Probes taps=probes();
        V axis(l.tangent),normal(l.normal),side=cross(axis,normal);
        V p=V(l.at)+normal*(l.depth+.047f);
        if(l.road){
            // Estimate deck elevation across the lane, rejecting the
            // nearest parked vehicle and the occasional open edge.
            p=p+side*(taps.along*2.83f)+axis*(.89f+taps.across*1.25f);
            colonies::Surface floor(F(8.43f));
            local.trace<false>(floor,p,normal);
            float heights[8];
            for(int j=0;j<8;j++)heights[j]=floor.t.v[j];
            std::sort(heights,heights+8);
            float h=.5f*(heights[3]+heights[4]);
            p=p+normal*std::clamp(h-.83f,.37f,6.78f);
        }else{
            // The bench, sign and stair share the aperture's axis.
            // A strip in a low reveal uses a smaller sampling plane.
            float h=l.riser?.111f:l.half<.235f?.317f:1.04f;
            p=p+axis*(taps.along*l.half*.81f)+side*(taps.across*h*.27f)+normal*h;
        }
        V point=sky.eye+p;
        F light=0;
        F width=l.road?.91f:.29f;
        if(white>.00001f)light=sky.visibility(point,V(0,1,0),width)*white;
        if(amber>.00001f)light=light+sky.companion(point,V(0,1,0),width)*amber;
        if(dome>.00001f){
            auto view=Lanterns::shadowOf(local,p,taps.sky,F(21.3f));
            light=light+mask(dome,view>0.f);
        }
        return mean(light);
    }
    // A work plane reads immutable shadows. A street controller then
    // combines those readings in fixture order. Keep the two stages
    // separate so neighboring apertures can be sampled concurrently.
    struct Readings {
        struct Sample {std::once_flag taken;float value=0;};
        std::unique_ptr<Sample[]> samples;
        std::once_flag ready;
        std::atomic<size_t> next{0};
        size_t count=0;
        Scene local,stationary;
        float white=0,amber=0,dome=0,night=0;
        Readings(const Passage& passage,const Scene& sky,const yard::Observatory& survey,
                 double mu,double amberMu,float dark):local(passage.scene),stationary(sky),night(dark){
            if(passage.directory&&night>=.9999f)return;
            count=passage.lights.bulbs.size();
            if(!count)return;
            samples=std::make_unique<Sample[]>(count);
            // Pedestrians and vehicles still cast direct and bounce
            // shadows. They do not operate the street controls.
            local.actors=nullptr;
            stationary.mobile=nullptr;stationary.moving=nullptr;
            white=Y(survey.main)*float(std::max(0.,mu));
            amber=Y(survey.rim)*float(std::max(0.,amberMu));
            dome=Y(survey.ambient(V(0,1,0)));
        }
        void scan(const Passage& passage){
            if(!count)return;
            auto sample=[&](size_t i){
                auto& probe=samples[i];
                std::call_once(probe.taken,[&]{
                    const auto& l=passage.lights.bulbs[i];
                    if(Lanterns::controlled(l)){
                        Pt c=colonies::point(l.at);
                        if(passage.circuit&&l.road){
                            probe.value=passage.circuit->watts(l,passage.circuit->atlas.eye+c);
                            return;
                        }
                        if(c.dp(c)<=75.*75.)probe.value=measure(l,local,stationary,white,amber,dome);
                    }
                });
            };
            for(;;){
                size_t i=next.fetch_add(1,std::memory_order_relaxed);
                if(i>=count)break;
                sample(i);
            }
            // An unstarted interval may belong to a delayed thread.
            // Finish it before the circuit is allowed to change power.
            std::call_once(ready,[&]{for(size_t i=0;i<count;i++)sample(i);});
        }
    };
    static void balance(Passage& passage,const Readings& readings){
        if(!readings.count)return;
        auto& lights=passage.lights;
        const bool day=passage.directory==nullptr;
        float night=readings.night;
        std::vector<Stamp> work;
        for(size_t i=0;i<lights.bulbs.size();i++){
            auto& l=lights.bulbs[i];
            if(!Lanterns::controlled(l))continue;
            Pt c=colonies::point(l.at);
            if(passage.circuit&&l.road){
                float watts=readings.samples[i].value;
                float ratio=watts/lights.exposure;
                l.power={l.power.x*ratio,l.power.y*ratio,l.power.z*ratio};
                if(day)l.peak*=watts;
                float r=std::sqrt(l.half*l.half+l.breadth*l.breadth+l.depth*l.depth)+.016f;
                lights.meters.push_back({l.at,r*r,std::sqrt(watts)});
                continue;
            }
            if(c.dp(c)>75.*75.)continue;
            float power=readings.samples[i].value;
            work.push_back({c,power,i});
        }
        for(const auto& cell:work){
            auto& l=lights.bulbs[cell.index];
            float reading=cell.value;
            if(l.road){
                // One controller serves the nearby heads on a street.
                // Keep upper-deck and transverse circuits separate.
                double s=cell.value,w=1.;
                Pt tangent=colonies::point(l.tangent);
                for(const auto& a:work){
                    auto& q=lights.bulbs[a.index];
                    if(!q.road||a.index==cell.index)continue;
                    Pt d=cell.center-a.center;
                    double k=1.-d.dp(d)/(23.*23.)-d.y*d.y/(2.4*2.4);
                    if(k<=0.||std::abs(tangent.dp(colonies::point(q.tangent)))<.9)continue;
                    s+=k*k*a.value;w+=k*k;
                }
                reading=float(s/w);
            }
            // Dim continuously against the sampled light. Lobby
            // diffusers have a staffed standby level of .64 in sqrt units.
            float a=std::clamp((.092f-reading)/.084f,0.f,1.f);
            float level=std::max(night,a*a*(3.f-2.f*a));
            float base=l.road?night:.64f+.36f*night;
            float watts=l.road?level:(base*base+(1.f-base*base)*level);
            float fade=std::clamp((69.f-float(cell.center.size()))/22.f,0.f,1.f);
            fade=fade*fade*(3.f-2.f*fade);
            float face=base*base+(watts-base*base)*fade;
            if(day)watts*=fade;
            else watts=lights.exposure+(watts-lights.exposure)*fade;
            if(day)l.peak*=watts;
            float ratio=watts/lights.exposure;
            l.power={l.power.x*ratio,l.power.y*ratio,l.power.z*ratio};
            float r=std::sqrt(l.half*l.half+l.breadth*l.breadth+l.depth*l.depth)+.016f;
            lights.meters.push_back({l.at,r*r,std::sqrt(std::max(0.f,face))});
        }
        if(day){
            auto dark=[](const Lamp& l){return std::max({l.power.x,l.power.y,l.power.z})<.0005f;};
            lights.bulbs.erase(std::remove_if(lights.bulbs.begin(),lights.bulbs.end(),dark),lights.bulbs.end());
            lights.prepare({0,0,0},{},{},Lanterns::quality());
        }
    }
    static void balance(Passage& passage,const Scene& sky,const yard::Observatory& survey,
                        double mu,double amberMu,float night){
        Readings readings(passage,sky,survey,mu,amberMu,night);
        readings.scan(passage);
        balance(passage,readings);
    }
};
}
