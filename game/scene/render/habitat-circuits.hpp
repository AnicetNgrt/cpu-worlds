#pragma once
#include "habitat-pages.hpp"
#include "habitat-watch.hpp"
#include "habitat-radiance.hpp"

namespace peri::metropolis {
// The entitlement and the meter belong to the street, not to the
// observer's rendering page. Keep one value for the lens, the direct
// integral and the secondary distribution on both sides of the handoff.
struct StreetSupply {
    using Lamp=Lanterns::Lamp;
    using Pt=colonies::Pt;
    using Atlas=paging::Atlas;
    using Surface=colonies::Surface;
    const Atlas& atlas;
    const yard::Observatory& sky;
    const Watch& duty;
    Pt first,second;
    float exposure,dome=0,goal;
    bool daylight;
    static constexpr int lanes=sizeof(F)/4,count=16,packets=count/lanes;
    struct Sample {V sky;F along,across,weight,cylinder;};
    Sample taps[packets];
    static F brightness(V a){return .2126f*a.x+.7152f*a.y+.0722f*a.z;}
    // Visit all sixteen strata in physical order on both kernels.
    // A packet boundary must not introduce another rounded partial sum.
    static void append(float& total,F v){
        for(int i=0;i<lanes;i++)total+=v.v[i];
    }
    StreetSupply(const Atlas& index,const yard::Observatory& survey,const Watch& time,
                 Pt key,Pt companion,float gain,bool day)
        :atlas(index),sky(survey),duty(time),first(key),second(companion),exposure(gain),daylight(day){
        // Public crossings and occupied frontage share the same service.
        // Set points use the same diffuse-white units as Metal::light.
        float demand=.42f*time.shops+.33f*time.work+.25f*time.homes;
        goal=.142f+.092f*demand;
        dome=brightness(sky.ambient(V(0,1,0))).v[0];
        float norm=0.f;
        for(int j=0;j<count;j++){
            auto& t=taps[j/lanes];int k=j%lanes;
            float r=std::sqrt((float(j)+.5f)/count);
            float a=2.39996323f*j;
            float mu=std::sqrt(1.f-r*r);
            t.sky.x.v[k]=r*std::cos(a);t.sky.y.v[k]=mu;t.sky.z.v[k]=r*std::sin(a);
            t.along.v[k]=float(j*7%16-7.5f)*.125f;
            t.across.v[k]=float(j-7.5f)*.125f;
            // Mean cosine of a uniformly oriented upright face, divided
            // by the horizontal cosine used to sample this direction.
            t.cylinder.v[k]=r/(3.141592654f*mu);
        }
        for(auto& t:taps){
            t.weight=brightness(sky.lookup(t.sky));
            append(norm,t.weight);
        }
        // Keep the calibrated cosine integral, including the horizon.
        for(auto& t:taps)t.weight=norm>1.e-9f?t.weight*(dome/norm):F(dome/count);
    }
    // A fixed grade-zero obstruction survey contains the permanent
    // masses and decks, with no passing people, vehicles or LOD history.
    // The top-level tree and its pages are shared by all observers.
    template<bool deck=false> F trace(V p,V d,F limit)const{
        auto& city=atlas.city;
        if(city.tree.empty())return limit;
        unsigned stack[48],n=0,j=0;
        V inv=Atlas::reciprocal(d);
        Surface floor(limit);
        for(;;){
            const auto& node=city.tree[j];
            if(Atlas::meets(node.box,p,inv,limit)){
                if(node.count>=8){
                    stack[n++]=(node.count-8)>>1;++j;continue;
                }
                for(unsigned k=0;k<node.count;k++){
                    unsigned id=city.address[node.end+k];
                    const auto& foot=city.feet[id];
                    if(!Atlas::meets(foot.box,p,inv,limit))continue;
                    auto page=atlas.library.get(id,0);
                    V at=p-V(foot.base);
                    if constexpr(deck){
                        page->mesh.intersect(floor,at,d);
                        limit=floor.t;
                    }else{
                        yard::paths::Scene fixed;
                        fixed.architecture=&page->mesh;
                        limit=Lanterns::shadowOf(fixed,at,d,limit,id);
                        if(!any(limit>0))return limit;
                    }
                }
            }
            if(!n)break;
            j=stack[--n];
        }
        return limit;
    }
    // At a moving hard shadow, blend the measured area between three
    // neighbouring directions on a triangular angular lattice. The
    // stellar angular radius sets the pitch. All workers see the same
    // finite response, even when the clock is scrubbed backwards.
    using Cover=std::array<F,packets>;
    Cover transmission(Pt sun,float radius,const V* plane)const{
        double pitch=std::max(.004,double(radius)*1.51);
        unsigned steps=unsigned(std::ceil(6.283185307179586/pitch));
        pitch=6.283185307179586/steps;
        double a=std::atan2(sun.z,sun.x)/pitch;
        double b=std::asin(std::min(1.,std::max(0.,sun.y)))/pitch;
        double x=std::floor(a),y=std::floor(b),u=a-x,v=b-y;
        int dir=1;
        if(u+v>1.){x+=1.;y+=1.;u=1.-u;v=1.-v;dir=-1;}
        auto at=[&](double az,double elevation){
            double h=std::min(elevation*pitch,1.5707963267948966),r=std::cos(h);
            V d(float(r*std::cos(az*pitch)),float(std::sin(h)),float(r*std::sin(az*pitch)));
            Cover visible;
            for(int j=0;j<packets;j++){
                // Long, low shadows include distant tall structures.
                // The indexed city bounds reject everything above them.
                visible[j]=mask(1.f,trace(plane[j],d,F(8192.f))>0.f);
            }
            return visible;
        };
        Cover a0=at(x,y),a1=at(x+dir,y),a2=at(x,y+dir);
        for(int i=0;i<packets;i++)a0[i]=a0[i]+(a1[i]-a0[i])*float(u)+(a2[i]-a0[i])*float(v);
        return a0;
    }
    // Sum occupied frontage within one crossing interval. The parcel
    // occupancy is permanent. The fractions at work, at home and in
    // public rooms are continuous functions of the local clock.
    float frontage(Pt p)const{
        double weight=1.,people=.36;
        atlas.city.swept({1,0,0},{0,0,1},p.x,p.z,36.,36.,[&](unsigned id){
            const auto& q=atlas.city.lots[id];
            if(q.family>=8&&q.family!=13)return;
            auto& box=atlas.city.feet[id].box;
            auto gap=[](double t,double a,double b){return std::max({a-t,0.,t-b});};
            double x=gap(p.x,box.low.x,box.high.x),y=gap(p.y,box.low.y,box.high.y),
                   z=gap(p.z,box.low.z,box.high.z);
            double a=1.-(x*x+z*z+4.*y*y)/(36.*36.);
            if(a<=0.)return;
            double shift=q.family==1?duty.homes:q.family==2||q.family==3||q.family==13?duty.shops:
                         !q.family||q.family==7?.34*duty.homes+.44*duty.work+.22*duty.shops:duty.work;
            double w=a*a*std::clamp(q.width*.075,.36,1.9);
            people+=w*std::clamp(q.occupancy,0.,1.)*shift;weight+=w;
        });
        return float(people/weight);
    }
    float watts(const Lamp& lamp,Pt center)const{
        // A centimetre grid removes cancellation in eye-relative float
        // coordinates without snapping the fixture or its cast shadow.
        auto anchor=[](double x){return float(std::round(x*100.)*.01);};
        V fixed(anchor(center.x),anchor(center.y),anchor(center.z));
        V across(lamp.tangent),normal(lamp.normal),along=cross(across,normal);
        V plane[packets];
        float heights[count];
        for(int j=0;j<packets;j++){
            auto& t=taps[j];
            V p=fixed+normal*(lamp.depth+.054f)+along*(t.along*4.86f)+across*(.78f+t.across*1.72f);
            F travel=trace<true>(p,normal,F(8.43f));
            for(int i=0;i<lanes;i++)heights[j*lanes+i]=travel.v[i];
            plane[j]=p;
        }
        std::sort(heights,heights+count);
        float h=.5f*(heights[7]+heights[8]);
        float horizontal=0.f,vertical=0.f;
        for(int j=0;j<packets;j++){
            plane[j]=plane[j]+normal*std::clamp(h-1.11f,.53f,6.65f);
            if(dome>1.e-6f){
                auto& t=taps[j];
                F w=mask(t.weight,trace(plane[j],t.sky,F(76.f))>0.f);
                append(horizontal,w);append(vertical,w*t.cylinder);
            }
        }
        // A pool of full sun cannot meet the demand of a shaded
        // crossing. Measure the shortfall at each person height before
        // averaging it. Keep the two stellar shadows correlated.
        float target=goal+.054f*frontage({fixed.x.v[0],fixed.y.v[0],fixed.z.v[0]});
        Cover deck,standing;
        for(int j=0;j<packets;j++){deck[j]=horizontal;standing[j]=vertical;}
        auto star=[&](Pt sun,float power,float radius){
            if(power<=.00001f||sun.y<=0.)return;
            Cover path=transmission(sun,radius,plane);
            float slope=float(std::sqrt(sun.x*sun.x+sun.z*sun.z)/3.141592653589793);
            for(int j=0;j<packets;j++){
                deck[j]=deck[j]+path[j]*(power*float(sun.y));
                standing[j]=standing[j]+path[j]*(power*slope);
            }
        };
        V main=sky.main,companion=sky.rim;
        if(sky.site){
            auto light=sky.site->receive(fixed+normal*h);
            main=light.key;companion=light.secondary;
        }
        star(first,brightness(main).v[0],sky.primaryRadius);
        star(second,brightness(companion).v[0],sky.companionRadius);
        // The receiving floor contributes its Lambertian lower half
        // to the cylindrical meter. This estimates the available light,
        // never an extra radiance term injected into the image.
        float shortfall=0;
        for(int j=0;j<packets;j++){
            F upright=standing[j]+.065f*deck[j];
            append(shortfall,hi(0.f,target-lo(deck[j],2.52f*upright)));
        }
        float request=std::clamp(shortfall/(count*.122f),0.f,1.f);
        float drive=std::max(duty.night,request*request*(3.f-2.f*request));
        return drive;
    }
    // Distant observers shade the parcel directly. Publish both the
    // powered copy of its emitters and the corresponding optical faces.
    // Never edit a permanent Page, which may serve simultaneous clocks.
    struct Supply {
        unsigned id,level;
        Lanterns bank;
        std::unique_ptr<Supply> next;
    };
    struct Slot {
        std::mutex guard;
        std::atomic<const Supply*> head{nullptr};
        std::unique_ptr<Supply> owned;
    };
    mutable std::array<Slot,128> slots;
    const Lanterns& load(unsigned id,const paging::Page& page)const{
        auto& s=slots[id%slots.size()];
        auto prior=[&]()->const Lanterns*{
            for(auto q=s.head.load(std::memory_order_acquire);q;q=q->next.get())
                if(q->id==id&&q->level==page.level)return &q->bank;
            return nullptr;
        };
        if(auto p=prior())return *p;
        std::lock_guard<std::mutex> hold(s.guard);
        if(auto p=prior())return *p;
        auto q=std::make_unique<Supply>();
        q->id=id;q->level=page.level;
        Pt base=atlas.city.lots[id].p;
        for(auto l:page.standards){
            if(l.road){
                float drive=watts(l,base+colonies::point(l.at));
                float r=std::sqrt(l.half*l.half+l.breadth*l.breadth+l.depth*l.depth)+.016f;
                q->bank.meters.push_back({l.at,r*r,std::sqrt(drive)});
                if(drive<=0.f)continue;
                float gain=drive/exposure;
                l.power={l.power.x*gain,l.power.y*gain,l.power.z*gain};
            }else if(daylight)continue;
            q->bank.bulbs.push_back(l);
        }
        q->next=std::move(s.owned);s.owned=std::move(q);
        s.head.store(s.owned.get(),std::memory_order_release);
        return s.owned->bank;
    }
};
}
