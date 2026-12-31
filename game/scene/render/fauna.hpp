#pragma once
#include "parts.hpp"
#include "fauna-survey.hpp"
#include "fauna-screen.hpp"

#include "fauna-coat.hpp"
#include "fauna-subject.hpp"
#include "habitat-window.hpp"
namespace peri::fauna {
// Authoritative view records are immutable after publication. An old
// region may complete while another camera is assembling its new roll.
struct Menagerie:HabitatWater {
    Camera camera;
    std::once_flag ready;
    Menagerie(const Camera& c,D beam,D other,colonies::Aperture region):HabitatWater(c,beam,other),camera(c){
        lens.window(region.x0,region.x1,region.y0,region.y1);
    }
    static int lightMode(){
        static const int value=[](){
            const char* s="2";
            return s && s[0]>='1' && s[0]<='2' && !s[1] ? s[0]-'0' : 0;
        }();
        return value;
    }
    static bool enabled(){
        static const bool on=[](){
            const char* s="1";
            return s&&s[0]=='1'&&!s[1];
        }();
        return on;
    }
    static D keyDirection(V k){
        auto first=[](F f){float v;std::memcpy(&v,&f,sizeof(v));return double(v);};
        return {first(k.x),first(k.y),first(k.z)};
    }
    bool matches(const Camera& c,D beam,D other,colonies::Aperture region)const{
        const auto& v=camera;
        const auto& area=lens.parcel;
        return area.l==region.x0&&area.r==region.x1&&area.t==region.y0&&area.b==region.y1
            &&v.nearBody==c.nearBody&&v.w==c.w&&v.h==c.h&&v.tanHalf==c.tanHalf
            &&v.preciseTime()==c.preciseTime()&&solar.x==beam.x&&solar.y==beam.y&&solar.z==beam.z
            &&companion.x==other.x&&companion.y==other.y&&companion.z==other.z
            &&!std::memcmp(v.nearEye,c.nearEye,sizeof c.nearEye)
            &&!std::memcmp(&v.forward,&c.forward,sizeof(Vec))
            &&!std::memcmp(&v.up,&c.up,sizeof(Vec))
            &&!std::memcmp(&v.right,&c.right,sizeof(Vec));
    }
    IN_FAUNA static std::shared_ptr<const Menagerie> get(const Camera& c,const geo::Frame* local)
#ifdef PART_FAUNA
    {
        if(!enabled()||c.nearBody<0||c.nearBody>4||c.w<1||c.h<1||!(c.tanHalf>0.))return {};
        const int id=c.nearBody;
        double clearance=0;
        if(id==1){
            auto e=c.nearEye;
            double radius=std::sqrt(e[0]*e[0]+e[1]*e[1]+e[2]*e[2]);
            if(!(radius>15.924&&radius<16.190))return {};
        }else{
            if(!local)return {};
            clearance=local->clearance;
            double limit=id==2?ground(id).fade*2.35:sky(id).fade*2.55;
            if(!(std::abs(clearance)<limit))return {};
        }
        const D beam=keyDirection(key());
        const D other=(id==0||id==2||id==3)?keyDirection(sunlight()):D{};
        const auto region=colonies::workerFrame.cover(c.w,c.h);
        struct Slot {
            uint64_t stamp=0;
            std::shared_ptr<Menagerie> value;
        };
        static Slot slots[4];
        static std::mutex guard;
        static uint64_t tick=0;
        std::shared_ptr<Menagerie> group;
        {
            std::lock_guard<std::mutex> l(guard);
            Slot* target=slots;
            for(auto& slot:slots){
                if(slot.value&&slot.value->matches(c,beam,other,region)){
                    group=slot.value;target=&slot;break;
                }
                if(slot.stamp<target->stamp)target=&slot;
            }
            if(!group)target->value=group=std::make_shared<Menagerie>(c,beam,other,region);
            target->stamp=++tick;
        }
        std::call_once(group->ready,[&]{group->populate(c,Vertical(id),clearance);});
        if(!group->inhabited())return {};
        return group;
    }
#else
    ;
#endif
    __attribute__((noinline)) V aerostat(const Surface& skin,const Aurelia& air,V p,V view,F maskSun,F maskAmber)const{
        V q=air.o+p*1.e-6f;
        F radius=len(q),h=radius-16.f;
        V n=q*(1.f/hi(.001f,radius));
        const auto& weather=atmosphere::fields[1];
        const float fraction=weather.valid()?weather.preciseFraction(air.pressureTime):1.f;
        auto wind=air.wind(n);
        met::Tracer tracers{.5f,.5f,0,0};
        F visible=1.f,pair=1.f,diffuse=0.f;
        if(weather.valid()){
            auto cell=met::material(n,air.u,air.axis);
            met::Drift circulation{V(0),V(0)};
            auto drift=air.travel.to?air.travel.query(cell,&circulation):met::Drift{V(0),V(0)};
            if(weather.hasPlumes())tracers=met::tracers(weather,fraction,cell);
            if(air.travel.gyres)wind=air.advected(tracers,circulation);
            Aurelia::Turbulence detail{};
            auto field=air.condensate<false>(q,n,h,F(.000013f),wind,weather,fraction,tracers,drift,detail);
            visible=sat(field.lit);pair=sel(field.rim<0.f,visible,sat(field.rim));diffuse=sat(field.bounce);
        }
        auto column=Aurelia::Molecular::column(h,dot(n,air.axis),wind,tracers);
        F white=(air.mainPower+air.rimPower)*air.mainPower;
        F amber=(air.mainPower+air.rimPower)*air.rimPower;
        F elevation=dot(n,air.k),other=dot(n,air.companion);
        V beam=Aurelia::Molecular::sampleLight(h,column,elevation,visible,white)*V(1.028f,1.f,.949f);
        V warm=Aurelia::Molecular::sampleLight(h,column,other,pair,amber)*V(1.301f,.841f,.516f);
        F day=white*smooth(-.119f,.094f,elevation)*(.34f+.66f*sat(elevation));
        // The cloud parcel and its visitor see the same stellar
        // apertures. Sample each at the physical skin position and
        // the illumination clock, before the independent viewing leg.
        if(lightMode())if(const auto* disc=Aurelia::EclipsingBodies::table(Aurelia::incidentDate(air.pressureTime))){
            V primary=disc->light(q,false);
            V companion=disc->light(q,true);
            beam=beam*primary;
            warm=warm*companion;
            day=day*radiometry::AtmosphereTransit::white(primary);
        }
        V sky=V(.65f,.79f,.97f)*(diffuse*day*.68f)+(beam+warm)*.093f;
        return beam*skin.response(air.k,view)*maskSun+warm*skin.response(air.companion,view)*maskAmber+
            sky*skin.color*skin.color*(skin.aperture*(.53f+.41f*dot(n,skin.normal)));
    }
    // A neighbouring hide can intercept either stellar beam. Use the same
    // caster support, penumbra, and fade as the illuminated ground. Ignore
    // the receiving animal here since self() already traced its own body.
    F neighbours(const Bin& bin,const Hit& hit,V p,V beam,F footprint,F clear,bool amber)const{
        for(auto j:bin.members){
            const auto& a=subjects[j];
            if(!(amber?a.amberCast:a.whiteCast))continue;
            auto tested=(hit.alpha>0.f)&(clear>0.f)&(absF(hit.who-float(j))>.5f);
            if(!any(tested))continue;
            V to=V(a.center)-p;
            F along=dot(to,beam);
            V miss=to-beam*along;
            F width=.61f*footprint;
            auto rays=tested&(along>-a.radius)&(along<7.f*a.size)&(dot(miss,miss)<sq(a.radius+width));
            if(!any(rays))continue;
            SolarQuery reach(light,-to,along,width);
            if(!amber&&!reach.possible(a.umbra))continue;
            F blocked=0.f;
            const float bias=.001f*a.size;
            for(int g=a.branches;g<a.stop;g++){
                const auto& b=branches[g];
                if(amber?!b.casts(p,beam,width,bias):!reach.possible(b.umbra))continue;
                for(int i=b.first;i<b.last;i++)
                    blocked=hi(blocked,parts[i].cast(p,beam,width,bias));
                if(!any(rays&(blocked<1.f)))break;
            }
            F fade=smooth(7.f,4.4f,along*(1.f/a.size));
            clear=lo(clear,1.f-mask(blocked*fade*a.alpha,rays));
        }
        return clear;
    }
    IN_FAUNA V illuminate(const geo::Frame* frames,const geo::Horizon* horizon,
                    const Aurelia& giant,const pelagic::Eclipse& eclipse,bool garden,
                    const Bin& bin,const Hit& hit,V d,F pixel)const
#ifdef PART_FAUNA
    {
        auto body=camera.nearBody;
        V view=-d;
        F metres=sel(hit.alpha>0.f,hit.t,F(.09f));
        V dp=d*metres;
        Surface skin(hit,pixel);
        const auto lampsOn=[&](){if(!metropolis::ShipLight::here())return V(0);const auto met=hit.alpha>0.f;const metropolis::LampWanted lampsFor_(met,23);
            return sel(met,metropolis::lampFront(dp,skin.normal,view,skin.roughness)*skin.color*skin.color,V(0));};
        V sun=body==1?giant.k:key(),second=body==1?giant.companion:sunlight();
        // A silhouette ray can touch just the filtered support. Keep the
        // normal on the eye hemisphere before the shared foliage field
        // faces it. Never let a sub-ulp sign flip turn a dark vane toward
        // the sun. The same normal drives direct, indirect and specular.
        F facing=dot(skin.normal,view);
        if(any((hit.alpha>0.f)&(facing<.0002f))){
            V edge=skin.normal+view*(.0002f-facing);
            F length2=dot(edge,edge);
            V bent=sel(length2>.0001f,edge*(1.f/sqrtF(hi(.0001f,length2))),view);
            skin.normal=sel(facing<.0002f,bent,skin.normal);
        }
        // Packet tests skip work only. Influence is per sample even on
        // refracting silhouettes and at the terminator.
        auto target=[&](V dir){
            return (hit.alpha>0.f)&((dot(skin.normal,dir)>0.f)|(skin.thin>0.f));
        };
        auto shadow=[&](V dir){
            auto live=target(dir);
            if(!any(live))return F(1.f);
            return sel(live,self(bin,hit,dp,dir,metres*pixel),1.f);
        };
        F white=shadow(sun),amber=shadow(second);
        if(body==1)return aerostat(skin,giant,dp,view,white,amber);
        if(lightMode()>=2 && bin.casts){
            if(any(target(sun)))white=neighbours(bin,hit,dp,sun,metres*pixel,white,false);
            if(any(target(second)))amber=neighbours(bin,hit,dp,second,metres*pixel,amber,true);
        }
        const auto& f=frames[body];
        auto pos=geo::Ray(f,d,pixel).at(metres);
        geo::Intersection touch{};
        touch.dp=pos.dp;
        touch.up=norm(V(f.up)+pos.dp*(1.f/f.r));
        touch.field.bed=pos.delta+f.clearance;
        touch.coverage=hit.alpha;
        touch.t=metres*1.e-6f;
        F altitude=f.level+touch.field.bed;
        geo::shadeworld::Lighting incident{};
        auto above=(hit.alpha>0.f)&(dot(touch.up,sun)>-.15f);
        if(any(above)){
            auto sample=geo::shadeworld::query(f,touch,horizon);
            incident={sel(above,sample.vis,1.f),sel(above,sample.open,1.f),sel(above,sample.hit,0.f)};
        }
        white=white*incident.vis;
        auto companion=target(second)&(dot(touch.up,second)>-.105f);
        if(body!=2&&any(companion))
            amber=amber*sel(companion,geo::shadeworld::query(f,touch,horizon,1).vis,1.f);
        const V n=skin.normal;
        if(body==0){
            foliage::Field fallback;
            auto& field=garden?foliage::flux:fallback;
            if(!garden)fallback.begin(f,eclipse,camera.time);
            const auto& sky=field.skyAt(dp);
            // Share the garden's two-star foliage transmittance at the
            // actual receiver. Apply it once to both diffuse and glossy
            // energy. Local electric light has no stellar occluder.
            auto shareDapple=field.resolve;
            field.resolve=nullptr;
            V total=field.shade<0>(skin.color,n,view,dp,1.f,skin.gloss,1.f,0.f,&sky);
            field.resolve=shareDapple;
            const auto& path=field.sample;
            V base=total-path.main-path.second-path.sky*(1.f-skin.aperture*incident.open);
            V day=(path.main+skin.sparkle(sun,view)*sky.keyLight)*white;
            V low=(path.second+skin.sparkle(second,view)*sky.red)*amber;
            // Hairs that stand out at the outline pass light from behind.
            const auto kind=[&](Tissue k){return absF(hit.material-float(k))<.5f;};
            const auto fur=(hit.alpha>0.f)&(kind(Tissue::hair)|kind(Tissue::mantle)|kind(Tissue::cheek)|kind(Tissue::limb));
            if(any(fur)){
                const F outline=mask(.3f*pow4(1.f-sat(dot(n,view))),fur);
                const auto fringe=[&](V star){return outline*pow4(sat(dot(d,star)))*sat(1.f+4.f*dot(n,star));};
                if(field.primary)day=day+sky.keyLight*skin.color*(fringe(sun)*white);
                if(field.warm)low=low+sky.red*skin.color*(fringe(second)*amber);
            }
            if(shareDapple)shareDapple(field.screenMap,dp,pixel,day,low);
            return foliage::positive(base+day+low);
        }
        if(body==2){
            F horizonGain=smooth(-.115f,.047f,dot(touch.up,sun));
            F bulk=dot(skin.color*skin.color,V(.299f,.587f,.114f));
            V radio=geo::regolith::secondary(f,touch,horizon,d,n,altitude,bulk,.515f,.233f,sat(dot(view,n)),
                          skin.roughness,skin.color,incident.open,camera.time,amber);
            V direct=skin.response(sun,view)*(white*horizonGain)*geo::shadeworld::watts();
            F down=sat(.49f-.49f*dot(n,touch.up));
            F gain=incident.hit+.213f*down*horizonGain*incident.vis;
            V bounced=V(.373f,.319f,.271f)*hi(0.f,gain)*geo::shadeworld::watts();
            V through=geo::lunarpass::transmission(touch.up,altitude);
            return direct*through+radio+skin.color*skin.color*bounced*through+lampsOn();
        }
        auto source=[&](V beam,bool companion){
            return body==3?radiometry::sample<3>(touch.up,altitude,beam,f.exposure,companion).direct:
                           radiometry::sample<4>(touch.up,altitude,beam,f.exposure,companion).direct;
        };
        V glint=n*(2.f*dot(n,view))-view;
        auto dome=geo::skylight::sample(f,dp,touch.up,n,glint,altitude,skin.roughness);
        V mains=skin.response(sun,view)*source(sun,false)*white+skin.response(second,view)*source(second,true)*amber;
        V diffuse=skin.color*skin.color*dome.ambient*(incident.open*skin.aperture);
        if(body==3&&any((hit.alpha>0.f)&(altitude<8890.f))){
            // Same two hot seams and visibility as a rock beside this
            // animal. Receive the finite emitter at its surface normal,
            // with local energy independent of stellar eclipse.
            F footprint=hi(metres*pixel,.009f);
            auto main=geo::igneous::tube(f,touch,n,footprint,altitude,F(camera.time),8);
            auto lower=geo::igneous::tube(f,touch,n,footprint,altitude,F(camera.time),10);
            V bounce=(main.indirect+lower.indirect)*V(1.41f,1.206f,.873f);
            diffuse=diffuse+skin.color*skin.color*(bounce*bounce)*skin.aperture;
        }
        return mains+diffuse+dome.environment*(.024f*skin.gloss)+lampsOn();
    }
#else
    ;
#endif
    // On dry planets keep sky and stellar apertures separate from
    // local emissions, ground bounce and artificial light.
    IN_FAUNA void occlude(int x,int y,V d,F pixel,F distance,F alpha,geo::littoral::LightAperture& path,
                 F& ashAmber,const geo::Intersection& hit)const
#ifdef PART_FAUNA
    {
        const auto& bin=packet(x,y);
        auto active=(alpha>0.f)&(distance<.007f);
        if(!bin.casts||!any(active))return;
        if(camera.nearBody==3||camera.nearBody==4){
            V grade=hit.field.normal-hit.up*dot(hit.up,hit.field.normal);
            path.skyClosure=contactSky(bin,x,y,d,pixel,distance,active,norm(hit.up-grade));
        }
        auto& aperture=path.transmission;
        if(any(active&(aperture[0]>0.f)))
            aperture[0]=aperture[0]*(1.f-mask(shade(bin,x,y,d,pixel,distance,key()),active));
        if(camera.nearBody==2&&any(active&(aperture[1]>0.f)))
            aperture[1]=aperture[1]*(1.f-mask(shade<true>(bin,x,y,d,pixel,distance,sunlight()),active));
        if(camera.nearBody==3)
            ashAmber=1.f-mask(shade<true>(bin,x,y,d,pixel,distance,sunlight()),active);
    }
#else
    ;
#endif
    F contactSky(const Bin& bin,int x,int y,V d,F pixel,F depth,Mask receivers,V normal)const{
        F metres=depth*1.e6f;
        V p=d*metres;
        // A square pixel on the bed has mean squared radius area/6.
        // Match the second-order footprint of the inverse-cube kernel
        // at normal incidence. Grazing pixels span a larger area.
        F spread=.25f*sq(pixel*metres)/hi(1.e-6f,absF(dot(d,normal)));
        F loss=0.f;
        for(auto j:bin.members){
            const auto& actor=subjects[j];
            if(actor.startContact==actor.endContact||!actor.shadow.packet(x,y))continue;
            V to=V(actor.center)-p;
            F d2=dot(to,to);
            float outer=actor.radius*actor.radius;
            Mask local=receivers&(d2<outer);
            if(!any(local))continue;
            // Keep the strongest lower bound. Adding separate limbs
            // would charge the same sky directions more than once.
            F hidden=0.f;
            for(int g=actor.startContact;g<actor.endContact;g++){
                const auto& set=contactSets[g];
                if(g!=actor.startContact&&!set.possible(p,spread,hidden))continue;
                for(int i=set.start;i<set.end;i++)
                    hidden=contactBalls[i].cover(p,normal,spread,hidden);
            }
            // Retire over the outer half of the existing survey sphere.
            F weight=smooth(outer,.25f*outer,d2)*actor.alpha;
            loss=hi(loss,mask(hidden*weight,local));
        }
        return loss;
    }
    // Grass can occlude a star while the animal's shadow falls on
    // the soil visible between the blades. A single mixed depth can
    // smear that shadow across the plant beside it. Trace each real
    // receiver once and reuse both beams when the ranges coincide.
    void intercept(const Bin& bin,int x,int y,V d,F pixel,F depth,V& color)const{
        auto& path=foliage::flux;
        auto crown=(path.coverage>.0001f)&(depth<.007f);
        auto ground=(path.soil>.0001f)&(path.coverage<.99999f)&(path.soilDepth<.007f);
        if(!any(crown|ground))return;
        auto split=crown&ground&(absF(depth-path.soilDepth)>1.e-12f);
        F range=sel(crown,depth,path.soilDepth);
        F main=shade(bin,x,y,d,pixel,range,key());
        F other=shade<true>(bin,x,y,d,pixel,range,sunlight());
        F bed=main,warm=other;
        if(any(split)){
            bed=sel(split,shade(bin,x,y,d,pixel,path.soilDepth,key()),main);
            warm=sel(split,shade<true>(bin,x,y,d,pixel,path.soilDepth,sunlight()),other);
        }
        auto upper=crown&((main>0.f)|(other>0.f));
        F closed=0.f;
        if(any(ground)){
            V normal=norm(V(lens.pole.f32())-path.projectedGrade);
            closed=contactSky(bin,x,y,d,pixel,path.soilDepth,ground,normal);
        }
        auto lower=ground&((bed>0.f)|(warm>0.f)|(closed>0.f));
        if(any(lower)){
            auto prior=color;
            path.screenBed(color,V(1),prior,mask(bed,lower),mask(warm,lower),true,closed);
            color=sel(lower,color,prior);
        }
        if(any(upper)){
            auto prior=color;
            auto base=path.visible;
            path.screen(color,1.f-mask(main,upper),1.f-mask(other,upper),1.f);
            // A neighbouring live lane must not normalize a different
            // plant's contribution or transcode an untouched sample.
            color=sel(upper,color,prior);
            path.visible.main=sel(upper,path.visible.main,base.main);
            path.visible.second=sel(upper,path.visible.second,base.second);
            path.visible.sky=sel(upper,path.visible.sky,base.sky);
        }
    }
    IN_FAUNA void packetDraw(const geo::Frame* frames,const geo::Horizon* horizon,
            const Aurelia& giant,const pelagic::Eclipse& eclipse,bool garden,const Bin& bin,
            int x,int y,V d,F pixel,V& color,F& depth,F& illuminated,foliage::Layers& leaf)const
#ifdef PART_FAUNA
    {
        int id=camera.nearBody;
        if(bin.casts&&id==0&&garden)intercept(bin,x,y,d,pixel,depth,color);
        auto receive=[&](const Hit& hit,bool solid){
            V power=illuminate(frames,horizon,giant,eclipse,garden,bin,hit,d,pixel);
            V incoming=foliage::display(power);
            // Trees and ground already carry the lit air of the wood up to
            // their own distance. The animal in front of them gets the same.
            if(id==0&&garden&&foliage::flux.resolve){
                static_cast<const geo::Garden*>(foliage::flux.screenMap)->dapple.air(d,sel(hit.alpha>0.f,hit.t,F(0.f)),incoming);
                power=incoming*incoming;
            }
            F near=hit.t*1.e-6f;
            if(id==0&&garden)leaf.urban(color,depth,illuminated,incoming,near,hit.alpha);
            V blend=foliage::display(mix(color*color,power,hit.alpha));
            color=sel(hit.alpha>0.f,blend,color);
            if(solid){
                auto body=hit.alpha>.5f;
                depth=sel(body,near,depth);
                illuminated=sel(body,1.f,illuminated);
            }
        };
        if(!bin.air&&bin.bead<0)return;
        F limit=bin.basin?aperture(depth):depth;
        if(bin.air){
            Hit hit;
            if(trace(bin,x,y,d,pixel,limit,hit))receive(hit,true);
        }
        if(bin.bead>=0){
            Hit spray;
            if(mist(bin,x,y,d,pixel,lo(limit,depth),spray))receive(spray,false);
        }
    }
#else
    ;
#endif
    inline void draw(const geo::Frame* frames,const geo::Horizon* horizon,
            const Aurelia& giant,const pelagic::Eclipse& eclipse,bool garden,
            int x,int y,V d,F pixel,V& color,F& depth,F& illuminated,foliage::Layers& leaf)const{
        const auto& bin=packet(x,y);
        if(bin.air||(bin.casts&&camera.nearBody==0)||bin.bead>=0)
            packetDraw(frames,horizon,giant,eclipse,garden,bin,x,y,d,pixel,color,depth,illuminated,leaf);
    }
};
}
