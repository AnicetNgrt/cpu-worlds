#pragma once
#include "parts.hpp"
#include "land-irradiance.hpp"
#include "moment-shared.hpp"
#include "crescent.hpp"
#include "tree-screen.hpp"
namespace peri::foliage {
// The solar solution uses the current shutter, while crown locations
// are fixed by their planting chart. Build the angular envelope once
// per Cartesian cell even when the frame uses independent worker tiles.
struct Stand {
    using D=::ephemeris::Vector;
    D anchor;
    TreeScreen trees;
    Shell cover;
    std::once_flag prepared;
    static std::shared_ptr<const Stand> at(const Camera& c,D eye){
        static std::mutex mutex;
        static std::shared_ptr<Stand> slots[8];
        static unsigned next;
        auto requested=Shell::lattice(eye);
        std::shared_ptr<Stand> hit;
        {
            std::lock_guard<std::mutex> lock(mutex);
            for(auto& q:slots){
                if(q&&q->anchor.x==requested.x&&q->anchor.y==requested.y&&q->anchor.z==requested.z){
                    hit=q;break;
                }
            }
            if(!hit){
                hit=std::make_shared<Stand>();
                hit->anchor=requested;
                slots[next++%8]=hit;
            }
        }
        std::call_once(hit->prepared,[&](){
            hit->trees.prepare(c,requested,1.732051f*(Shell::radius+9.f));
            hit->cover.build(hit->trees);
        });
        return hit;
    }
};
struct GroveReturn {
    using D=::ephemeris::Vector;
    using Key=std::array<double,23>;
    Key stamp{};
    LandTransport land{};
    std::shared_ptr<const Stand> stand;
    static Vec value(V v){return {v.x.v[0],v.y.v[0],v.z.v[0]};}
    static float soft(float u){u=std::clamp(u,0.f,1.f);return u*u*(3.f-2.f*u);}
    void air(const geo::Frame& f){
        if(!f.dome)return;
        D n=D{f.up.x,f.up.y,f.up.z}.unit();
        D e=(std::abs(n.y)<.98?D{0,1,0}:D{1,0,0}).cross(n).unit();
        D b=n.cross(e);
        V up=LandIncident::v(n);
        const V night=NightBudget::glow(up);
        auto sample=[&](D d){
            auto axis=LandIncident::v(d);
            auto result=geo::skylight::sample(f,V(0),up,axis,up,F(f.level),F(.51f)).ambient;
            return result+night*(.5f+.5f*dot(up,axis))+nightfall::starlit(axis,up,0);
        };
        V E=sample(e),W=sample(e*(-1.)),B=sample(b),S=sample(b*(-1.));
        land.sky=value(sample(n));
        land.edge=value((E+W+B+S)*.25f);
        V x=(E-W)*.5f,y=(B-S)*.5f;
        land.dipole[0]=value(x*float(e.x)+y*float(b.x));
        land.dipole[1]=value(x*float(e.y)+y*float(b.y));
        land.dipole[2]=value(x*float(e.z)+y*float(b.z));
        land.skyFade=soft((84000.f-f.altitude)/47000.f);
        // The four horizontal samples cannot see zenith x tangent terms.
        // Recover the tangent gradient of the dome's RGB quadratic at up.
        // Its local weight at the eye is the same one as skylight::sample.
        const auto* q=f.dome->diffuse;
        const V gx=V(q[4])*(2.f*up.x)+V(q[6])*up.y+V(q[8])*up.z;
        const V gy=V(q[5])*(2.f*up.y)+V(q[6])*up.x+V(q[7])*up.z;
        const V gz=V(q[7])*up.y+V(q[8])*up.x;
        const V radial=gx*up.x+gy*up.y+gz*up.z;
        land.mixed[0]=value((gx-radial*up.x)*land.skyFade);
        land.mixed[1]=value((gy-radial*up.y)*land.skyFade);
        land.mixed[2]=value((gz-radial*up.z)*land.skyFade);
    }
    using Planet=void(*)(LandTransport&,const Camera&,const geo::Frame&,float);
    static float luminance(V a){return .2126f*a.x.v[0]+.7152f*a.y.v[0]+.0722f*a.z.v[0];}
    // Compare the open horizontal field under this weather with the
    // same field in clear air. Keep transits, gas and ground reflection
    // on both sides. The solved dome already includes cloud scattering.
    float weatherPass(const geo::Frame& f,const Field& light,float beam,float total,float planets)const{
        if(!f.dome||land.fade<=0.f||!atmosphere::fields[0].valid())return 1.f;
        const V n(f.up);
        const F a=dot(n,light.sun),b=dot(n,light.amber);
        if(!any(hi(a,b)>0.f))return 1.f;
        const F height=std::max(7790.f,f.level)*1.e-6f,z=hi(0.f,height-.00779f);
        V key=radiometry::primary(),rim=radiometry::amber();
        if(const auto* path=radiometry::AtmosphereTransit::get(::ephemeris::time())){
            const auto open=path->at(n*(10.f+height));
            key=key*open.key;rim=rim*open.rim;
        }
        const auto clear=radiometry::solar<0>().both(z,a,b);
        const float direct=luminance(key*clear.key*sat(a)+rim*clear.rim*sat(b));
        if(!(direct>beam))return 1.f;
        V floor(.087f,.142f,.063f);if(Field::landFloor)floor=Field::landFloor(n,floor);
        const radiometry::Coefficients gas(0);
        const V sky=key*gas.read(z,a,floor,boundary::gas(a,false)).sky+
                    rim*gas.read(z,b,floor,boundary::gas(b,true)).sky;
        const float open=direct+luminance(sky+NightBudget::glow(n))+planets;
        // A visible beam leaves no evidence of extra extinction. Gate by
        // the obstructed fraction to avoid adapting to a sky-fit residual.
        return 1.f-land.fade*std::clamp(1.f-beam/direct,0.f,1.f)*
                             std::clamp(1.f-total/open,0.f,1.f);
    }
    static float sensitivity(float admitted,float diffuse,float total){
        if(!(total>.000001f))return 0.f;
        const float limit=1.65f+1.65f*std::clamp(diffuse/total,0.f,1.f);
        // Unit slope at full admission prevents increasing measured
        // brightness as the first part of the sky is covered.
        const float loss=-std::log2(std::clamp(admitted,.0001f,1.f));
        const float response=soft((total-.000001f)/.00043f);
        return std::exp2(limit*std::tanh(loss/limit)*response)-1.f;
    }
    IN_LIGHT void build(const Camera& c,const geo::Frame& f,const Field& light,Planet receiver)
#ifdef PART_LIGHT
    {
        const auto& eye=c.nearEye;
        land={};stand.reset();
        land.normal=f.up;
        air(f);
        Field local=light;
        if(receiver&&seePlanets()&&land.skyFade>0.f&&ephemeris::compact()&&ephemeris::travelling()){
            receiver(land,c,f,1.68f);
            if(land.worlds)local.lightFrom(land,land.skyFade);
        }
        land.fade=soft((2000.f-f.clearance)*(1.f/1100.f));
        // Sky replacement uses the transmitted and reflected response of
        // this shutter's leaves. Integrate ground light after that solve.
        auto ground=[&]{
            if(!(land.fade>0.f))return;
            auto profile=LandIncident::solve(f,local,std::clamp(f.clearance,4.f,130.f),
                                             land,stand?&stand->trees:nullptr);
            land.lower=value(LandIncident::v(profile.lower));
            land.horizontal=value(LandIncident::v(profile.horizontal));
            for(int i=0;i<3;i++)land.first[i]=value(LandIncident::v(profile.gradient[i]));
        };
        const V n(f.up);
        const float a=luminance(light.keyLight)*sat(dot(n,light.sun)).v[0];
        const float b=luminance(light.red)*sat(dot(n,light.amber)).v[0];
        // Match reflectLand at the eye. The crown and weather ratios
        // share this exact horizontal irradiance, including planet light.
        const float planets=std::max(0.f,luminance(local.up)-luminance(light.up));
        const float s=luminance(mix(light.up,V(land.sky),F(land.skyFade)))+planets;
        const float total=a+b+s;
        const float pass=weatherPass(f,light,a+b,total,planets);
        land.adaptation=sensitivity(pass,s,total);
        if(f.clearance>=148.f){ground();return;}
        D point{eye[0]*1.e6,eye[1]*1.e6,eye[2]*1.e6};
        stand=Stand::at(c,point);
        land.cover=&stand->cover;
        land.shift=TreeScreen::dir(point-stand->anchor);
        auto cover=geo::terrestrial::sample<true>(n,geo::climate::sample(n),geo::ecology::region(n));
        (void)geo::terrestrial::close(cover,f,V(0),F(6.f),F(1));
        // The global field's previous wetness belongs to another
        // receiver. Reconstruct the instantaneous leaf state here.
        Field angular=local;
        auto air=geo::Garden::SurfaceAir::sample(c,f);
        angular.wet=F(std::clamp(.646f*air.flow.q+.354f*air.cloud,0.f,1.f));
        (void)angular.shade<4>(cover.foliage,V(0),-n,V(0),.8f,.53f,.7f,0.f,&angular);
        V leaf=angular.sample.sky+angular.sample.main+angular.sample.second;
        land.leaf=value(leaf);
        ground();
        if(!land.cover->filled)return;
        if(!(total>.000001f))return;
        // A broad photometric support estimates the field around the
        // observer, not the instantaneous aperture of one passing leaf.
        constexpr float pupil=6.f;
        constexpr float angularRadius=.167f;
        // For the single eye sample, resolve overlapping silhouettes
        // on the actual sky. The 2 m support matches the street meter.
        // Keep the 9 m lattice for the many material receivers.
        const float blocked=1.f-stand->trees.sky<8,4>(point,f.up,2.f);
        float key=stand->trees.beam(point,value(light.sun),pupil,angularRadius);
        float other=stand->trees.beam(point,value(light.amber),pupil,angularRadius);
        const float received=s*(1.f-blocked)+luminance(leaf)*blocked+a*key+b*other;
        // With full cloud cover the admission is (total/open) times
        // (received/total), so the cloud loss enters exactly once.
        land.adaptation=sensitivity(pass*std::clamp(received/total,0.f,1.f),s,total);
    }
#else
    ;
#endif
};
IN_LIGHT void bindLand(const Camera& c,const geo::Frame& f,GroveReturn::Planet receiver=nullptr)
#ifdef PART_LIGHT
{
    if(!landEnabled()||f.altitude>=84000.f||c.nearBody!=0||!::ephemeris::enabled())return;
    // The local beams may be unchanged while the sky dome sees new aerosol,
    // a pressure front or a changing neighbour. Use one key in both caches.
    using Key=GroveReturn::Key;
    static auto& all=*new momentshared::Once<Key,GroveReturn,8>;
    static thread_local std::shared_ptr<const GroveReturn> kept;
    const Vec a=GroveReturn::value(flux.keyLight),b=GroveReturn::value(flux.red),s=GroveReturn::value(flux.up);
    const auto& sea=atmosphere::fields[0];
    const auto& gas=atmosphere::fields[1];
    const double t=c.preciseTime();
    const Key key{t,::ephemeris::solarTime(t),c.nearEye[0],c.nearEye[1],c.nearEye[2],
        NightBudget::resolved,a.x,a.y,a.z,b.x,b.y,b.z,s.x,s.y,s.z,receiver?1.:0.,
        double(::synoptic::revision()),
        double(sea.active),double(sea.previousActive),sea.preciseFraction(t),
        double(gas.active),double(gas.previousActive),gas.preciseFraction(t)};
    if(!kept||kept->stamp!=key)
        kept=all.get(key,[&](GroveReturn& q){q.stamp=key;q.build(c,f,flux,receiver);});
    localReturn=&kept->land;
    flux.reflectLand();
    flux.fill=display(flux.up);
}
#else
;
#endif
}
