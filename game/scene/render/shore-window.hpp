#include "parts.hpp"
// An optically narrow view can resolve the full point of contact when
// the observer is too far away to stand on the corresponding pressure
// grid. Place that same grid at the footprint on the mean sphere. The
// usual near grid remains available to other rays in the exposure.
namespace mooring { inline float gust(const Frame& f); }

struct WaterWindow {
    using Patch=ShorePatch;
    Vec offset;
    float weight,eyeHeight;
    Patch water;
    struct Surge {
        shoal::Response::WorkingSet waves;
        float offsetX,offsetY,blend,force;
        Surge(const Frame& target,const shoal::Response& chart,float coverage):blend(coverage){
            const auto key=chart.key;
            const int a=key.face/2;
            auto at=[&](int side,int index){
                return float(shoal::Key::axis(target.chart.base,side)-double(index)*shoal::origin+
                             shoal::Key::axis(target.chart.rest,side));
            };
            offsetX=at((a+1)%3,key.i);
            offsetY=at((a+2)%3,key.j);
            force=shoreForce(target,target.wind?std::clamp(target.wind->gain,.45f,1.71f):1.f);
            waves.fill(chart,shoal::pulse(target.sea.epoch));
        }
    };
    std::unique_ptr<const Surge> surge;
    WaterWindow(Vec p,float a,float altitude):offset(p),weight(a),eyeHeight(altitude){}
    // Once the sheet is there: one thread adds the surge near a surveyed shore.
    void finish(const Frame& target,const shoal::Response* chart){
        if(chart&&water.fade>0.f){
            // The active pressure sheet has radius 49 m. Within it
            // the 69 m inner radius of the shore chart is fully open.
            float support=chart->influence(target,V(0),F(1)).v[0];
            if(support>0.f)surge=std::make_unique<Surge>(target,*chart,support);
        }
    }
    struct Aim {
        double xyz[3];
        Vec offset,delta;
        float gain,height;
        bool select(const Camera& c,const Frame& f){
            if(!(Patch::policy()&1)||c.nearBody!=0||!f.sea.weather.active||!f.chart.active||
               f.altitude<=7790.31f||!(c.tanHalf>0.f))return false;
            // The slant-range and footprint fades below already close the
            // window. A separate height cutoff would truncate resolved
            // pressure during a steep descent with a long lens.
            double direction[3]={c.forward.x,c.forward.y,c.forward.z};
            double rr=0,dd=0,dot=0;
            for(int i=0;i<3;i++){
                double p=c.nearEye[i];
                rr+=p*p;dd+=direction[i]*direction[i];dot+=p*direction[i];
            }
            constexpr double radius=10.007790;
            const double level=rr-radius*radius;
            const double discriminant=dot*dot-level*dd;
            if(!(level>0&&dot<0&&discriminant>0))return false;
            const double landfall=std::sqrt(discriminant);
            const double t=level/(landfall-dot),metres=t*1.e6;
            float incidence=float(landfall/(radius*std::sqrt(dd)));
            float radiusY=float(metres*c.tanHalf);
            if(!(radiusY<34.f&&incidence>.032f&&metres>18.&&metres<56000.))return false;
            // Do not pay for a patch that spans too few picture samples.
            // At grazing incidence the inner aperture can remain resolved
            // even as the distant part of the footprint becomes broad.
            float fidelity=shoal::ramp((34.f-radiusY)*(1.f/24.f))*
                shoal::ramp((172.f-radiusY/incidence)*(1.f/116.f))*
                shoal::ramp((incidence-.032f)*(1.f/.055f));
            float speed=std::sqrt(f.shutter.x*f.shutter.x+f.shutter.y*f.shutter.y+f.shutter.z*f.shutter.z);
            gain=fidelity*shoal::ramp(float((metres-18.)/16.))*shoal::ramp(float((56000.-metres)/18000.))*
                shoal::ramp((610.f-speed)*(1.f/355.f));
            if(!(gain>0.f))return false;
            double eye=std::sqrt(rr);
            height=float((eye-radius)*1.e6);
            double diff[3],rel[3];
            for(int i=0;i<3;i++){
                const double up=(c.nearEye[i]+t*direction[i])/radius;
                // The solver origin sits three metres above the support.
                // All moving wall queries still use actual eye offsets.
                xyz[i]=up*(radius+.000003);
                diff[i]=(up-c.nearEye[i]/eye)*1.e7;
                rel[i]=(xyz[i]-c.nearEye[i])*1.e6;
            }
            offset={float(diff[0]),float(diff[1]),float(diff[2])};
            delta={float(rel[0]),float(rel[1]),float(rel[2])};
            return true;
        }
    };
    struct Quay {
        WaterBoundary source;
        Vec delta;
        static Anchorage ask(const void* ptr,V q,F width){
            const auto& b=*static_cast<const Quay*>(ptr);
            return b.source.sample(b.source.data,q+V(b.delta),width);
        }
    };
    IN_WATER static std::shared_ptr<const WaterWindow> get(const Camera& c,const Frame& f,
                               const std::shared_ptr<const void>& harbor={})
#ifdef PART_WATER
    {
        Aim aim;
        if(!aim.select(c,f))return {};
        // The hydraulic survey depends only on the physical site,
        // like the immutable part of WaterStation. Reuse it across
        // repeated strips but always sample the current atmosphere
        // and moving boundary again before admitting a pressure key.
        struct Survey {
            double xyz[3]{};
            Frame bed{};
        };
        static thread_local Survey site;
        if(site.xyz[0]!=aim.xyz[0]||site.xyz[1]!=aim.xyz[1]||site.xyz[2]!=aim.xyz[2]){
            site.bed=Frame{};
            site.bed.init(0,aim.xyz[0],aim.xyz[1],aim.xyz[2]);
            for(int i=0;i<3;i++)site.xyz[i]=aim.xyz[i];
        }
        Frame local=site.bed;
        if(local.lakeStage>0.f||!local.chart.active||local.level+local.raw>=7837.f)return {};
        double instant=c.preciseTime();
        local.sea.prepare(aim.xyz[0],aim.xyz[1],aim.xyz[2],instant,true);
        if(!local.sea.weather.active)return {};
        WindFronts breeze{};
        breeze.gain=mooring::gust(local);
        local.wind=&breeze;
        Quay b{f.boundary,aim.delta};
        if(f.boundary)local.boundary={&b,Quay::ask};
        const auto& weather=local.sea.weather;
        struct Pressure {
            std::once_flag build,close;
            std::shared_ptr<const shoal::Response> chart;
            std::shared_ptr<WaterWindow> result;
            Patch::Crew crew;
        };
        struct Record {
            std::array<double,3> eye,target;
            double time;
            float weatherHeight,energy,wind,gain;
            bool quay;
            std::weak_ptr<const void> vessel;
            std::array<unsigned char,sizeof(weather.waves)> incident{};
            std::shared_ptr<Pressure> pending;
        };
        auto reuse=[&](const Record& q){
            if(!q.pending||q.time!=instant||q.weatherHeight!=weather.height||q.energy!=weather.local||
               q.wind!=breeze.gain||q.gain!=aim.gain||q.quay!=bool(f.boundary)||
               q.vessel.owner_before(harbor)||harbor.owner_before(q.vessel))return false;
            for(int i=0;i<3;i++)if(q.eye[i]!=c.nearEye[i]||q.target[i]!=aim.xyz[i])return false;
            return !std::memcmp(q.incident.data(),weather.waves,q.incident.size());
        };
        static Record frames[4]{};
        static unsigned hand=0;
        static std::mutex guard;
        for(;;){
        std::shared_ptr<Pressure> task;
        {
            std::lock_guard<std::mutex> hold(guard);
            for(const auto& q:frames)if(reuse(q)){task=q.pending;break;}
            if(!task){
                task=std::make_shared<Pressure>();
                Record& out=frames[(hand++)%4];
                for(int i=0;i<3;i++){
                    out.eye[i]=c.nearEye[i];out.target[i]=aim.xyz[i];
                }
                out.time=instant;out.weatherHeight=weather.height;out.energy=weather.local;
                out.wind=breeze.gain;out.gain=aim.gain;out.quay=bool(f.boundary);
                out.vessel=harbor;
                std::memcpy(out.incident.data(),weather.waves,out.incident.size());
                out.pending=task;
            }
        }
        // Independent views can now solve simultaneously. One cold
        // request fetches the pressure chart; the sheet itself is made by
        // everybody who needs it, each with its own frame and boundary.
        std::call_once(task->build,[&](){
            task->chart=shoal::Response::get(local);
            task->result=std::make_shared<WaterWindow>(aim.offset,aim.gain,aim.height);
        });
        auto drop=[&]{std::lock_guard<std::mutex> hold(guard);for(auto& q:frames)if(q.pending==task)q.pending.reset();};
        bool whole=false;
        try{whole=task->result->water.help(local,task->chart.get(),task->crew);}
        catch(...){drop();throw;}
        if(!whole){drop();continue;}
        std::call_once(task->close,[&](){task->result->finish(local,task->chart.get());});
        return task->result;
        }
    }
#else
    ;
#endif
    inline F influence(V p)const{return weight*water.influence(p-V(offset));}
    inline F wetting(V p)const{return weight*water.line(p-V(offset));}

    // Foam is driven by the breaking response of the same pressure
    // field as its carrier. Only the unresolved shore uses the larger
    // scale shelf approximation and the original observer's chart.
    inline shoal::Wave breaker(const Frame& f,const shoal::Response* chart,V p,V n,F delta,V bed,F amount)const{
        auto prior=[&](){return surf(f,chart,p,n,delta,bed);};
        if(!surge)return prior();
        F gate=amount*surge->blend*smooth(-.659f,-.362f,-delta)*smooth(8.7f,3.8f,-delta);
        if(!any(gate>0.f))return prior();
        V q=p-V(offset);
        auto index=[](F x,float offset){
            return lo(float(shoal::pitch-38),hi(38.f,(x+offset)*(1.f/shoal::dx)+float(shoal::pitch/2)));
        };
        F x=index(water.first(q),surge->offsetX),y=index(water.second(q),surge->offsetY);
        auto wave=shoal::Response::evaluate(surge->waves,x,y,surge->waves.chart,n);
        auto crest=breakWith(delta,wave,surge->force);
        if(!any(gate<1.f))return crest;
        auto base=prior();
        auto merge=[&](auto a,auto b){return sel(gate<1.f,mix(a,b,gate),b);};
        return {merge(base.height,crest.height),merge(base.velocity,crest.velocity),merge(base.gradient,crest.gradient)};
    }

    // Wind and origin displacement both use the same absolute pressure
    // surface at this instant. Walk exact cells only in the short interval
    // surrounding the surveyed sea crossing. A miss restores the regular
    // predictor, including the original near-camera shoreline.
    template<class Predictor>
    inline void contact(const Frame& f,V d,Intersection& hit,const Intersection& flat,Predictor&& predict)const{
        if(!(water.fade>0.f))return predict();
        V n=flat.up;
        F nv=-dot(d,n);
        F distance=flat.t*1.e6f;
        V rel=flat.dp-V(offset);
        F channel=shoal::channel(f,flat.field);
        F original=f.level-7790.f+flat.field.raw-channel;
        auto allowed=(flat.coverage>0.f)&(original<.68f)&(flat.field.lake<.1f)&
                     (nv>.032f)&(distance>0.f)&(dot(rel,rel)<73.f*73.f);
        if(!any(allowed))return predict();
        // Preserve the eye's low bits. At a tangent a quarter millimetre
        // changes which of two nearby crests occludes the farther one.
        F h=eyeHeight+Ray(f,d,F(0)).at(distance).delta;
        F before=lo(24.f,hi(0.f,distance-.001f));
        V course=(d+n*nv)*.9992216f;
        V start=rel-course*before;
        V up=norm(n-course*(before*1.e-7f));
        F altitude=h+nv*before+sq(before)*(1.f-sq(nv))*(.5f/10007790.f);
        F limit=mask(before+24.f,allowed);
        F root=water.firstContact<true>(d,up,limit,start,altitude);
        auto found=allowed&(root<limit)&(root>.0001f);
        if(!any(found))return predict();
        F slip=mask(root-before,found);
        V step=course*slip;
        V p=flat.dp+step;
        V here=rel+step;
        const auto q=water.locate(here);
        F rise=Patch::bilinear(water.surface,q.index,q.u,q.v);
        F seabed=-Patch::bilinear(water.depth,q.index,q.u,q.v);
        F estimate=original+dot(flat.field.bedGradient,step);
        // Extrapolate the fine bed only inside its cell of support.
        // On a neighbouring pressure cell sample the actual sounding
        // instead of extending a dry tangent across a submerged slope.
        F travel=dot(step,step);
        F leave=smooth(.16f*Patch::spacing*Patch::spacing,1.96f*Patch::spacing*Patch::spacing,travel);
        F ground=mix(estimate,mix(seabed,original,smooth(2.f,6.f,-original)),leave);
        F amount=mask((weight*water.influence(here))*smooth(-.015f,.074f,rise-ground),found);
        if(any(amount<1.f))predict();
        F measured=(distance+slip)*1.e-6f;
        F bed=(ground+channel)-(f.level-7790.f);
        auto select=[&](auto prior,auto actual){
            return sel(amount>0.f,sel(amount<1.f,mix(prior,actual,amount),actual),prior);
        };
        hit.t=select(hit.t,measured);
        hit.dp=select(hit.dp,p);
        hit.field.raw=select(hit.field.raw,bed);
        hit.up=sel(amount>0.f,norm(V(f.up)+hit.dp*1.e-7f),hit.up);
    }
};
