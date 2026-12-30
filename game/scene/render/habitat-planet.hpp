#pragma once
#include "parts.hpp"
#include "irradiance.hpp"
#include "city-lights.hpp"
#include "weather.hpp"
#include "foliage-path.hpp"
#include "moment-shared.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include <cstdlib>

namespace peri::yard {
// The threads of one picture wait while one of them builds its hulls. Whoever
// waits in such a team takes part in the work that the builder hands out, in
// every team the builder stands in: the window, the shared model, its light.
struct Hands {
    static constexpr int depth=4;
    struct Chain {momentshared::Team* team[depth]{};int n=0;};
    static Chain& mine(){static thread_local Chain chain;return chain;}
    template<class Make> static void make(momentshared::Team& team,Make&& f){
        team.make([&]{
            auto& chain=mine();
            const bool room=chain.n<depth;
            if(room)chain.team[chain.n++]=&team;
            f();
            if(room)--chain.n;
        });
    }
    // Any number of threads runs the work. It takes its pieces from a counter
    // of its own, and all of them have left it when this returns.
    static void share(const std::function<void()>& work){
        const Chain chain=mine();
        run(chain,0,work,std::this_thread::get_id());
    }
    static void run(const Chain& chain,int i,const std::function<void()>& work,std::thread::id maker){
        if(i==chain.n){
            // A table asked for inside the work belongs to its own team.
            momentshared::Team* const before=momentshared::Team::mine();
            momentshared::Team::mine()=nullptr;work();momentshared::Team::mine()=before;
            return;
        }
        const std::function<void()> next=[&]{
            if(std::this_thread::get_id()==maker)run(chain,i+1,work,maker);
            else work();
        };
        chain.team[i]->share(next);
    }
};
// Planet radiance incident on a hull. Sample the body-fixed terrain,
// cooling surface and cloud fields with the same clock as the primary
// rays. The projected solid angle of each octahedral texel enters the
// diffuse convolution. A ship has no persistent lighting history.
struct PlanetProbe {
    using Pt=colonies::Pt;
    const Camera& camera;
    int id;
    V p,center;
    float radius,weight=1;
    const radiometry::Context& context;
    std::unique_ptr<geo::Frame> ground;
    std::unique_ptr<Weather> sky;
    std::shared_ptr<const geo::skylight::Dome> environment;
    // The complete octahedral survey runs on the thread constructing
    // the observatory. A camera prepass can arrive before that thread
    // has bound the ground's cloud field or after a different flight.
    // Isolate both the eclipse pointer and the terrain's scratch values.
    struct ProbeLight {
        foliage::Field saved=foliage::flux;
        explicit ProbeLight(const Weather& air){
            foliage::flux=foliage::Field{};
            foliage::flux.aperture=&air.eclipse;
        }
        ~ProbeLight(){foliage::flux=saved;}
    };
    std::unique_ptr<ProbeLight> lighting;
    static int policy(){
        static const int result=[](){
            const char* a="2";
            return a&&(a[0]=='1'||a[0]=='2')&&!a[1]?a[0]-'0':0;
        }();
        return result;
    }
    static bool possible(const Camera& c,bool local){
        if(!policy()||local||c.nearBody<0||c.nearBody>4)return false;
        auto& a=c.nearEye;
        double h=std::sqrt(a[0]*a[0]+a[1]*a[1]+a[2]*a[2])-world[c.nearBody].radius;
        return h>(c.nearBody==1?.215:.098)&&h<1.702;
    }
    PlanetProbe(const Camera& c,const radiometry::Context& air,int side):
        camera(c),id(c.nearBody),p(air.eye),center(-norm(p)),radius(world[id].radius+radiometry::base(id)),context(air){
        auto ease=[](double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);};
        const auto& a=c.nearEye;
        const double h=std::sqrt(a[0]*a[0]+a[1]*a[1]+a[2]*a[2])-world[id].radius;
        weight=float(ease((1.702-h)/.212)*ease((h-(id==1?.215:.098))/(id==1?.06:.025)));
        if(id==1)return;
        ground=std::make_unique<geo::Frame>();
        // Ground shadow pyramids use the receiving camera's nominal
        // footprint. A square octahedron integrates 4 pi steradians.
        Camera cue=c;
        cue.h=cue.w=side;
        cue.tanHalf=1.77245385091f;
        ground->camera(id,cue);
        if(id!=2){
            environment=geo::skylight::Dome::forGround(*ground,c.time);
            ground->dome=environment.get();
            sky=std::make_unique<Weather>(c,id);
            if(id==0)lighting=std::make_unique<ProbeLight>(*sky);
        }
    }
    // Incoming irradiance divided by pi for each RGB channel. The first
    // nine spherical moments approximate the clamped cosine kernel using
    // 1/4 + x/2 + 5/16 P2(x). No cubemap energy normalization is fitted
    // to the current view or to a particular world.
    Pt C{},X{},Y{},Z{},XX{},YY{},ZZ{},XY{},XZ{},YZ{};
    void integrate(V power,V d,F solid){
        for(int i=0;i<int(sizeof(F)/4);++i){
            Pt L{power.x.v[i],power.y.v[i],power.z.v[i]};
            double x=d.x.v[i],y=d.y.v[i],z=d.z.v[i];
            L=L*double(solid.v[i]);
            C=C+L*.09375;
            X=X+L*(.5*x);Y=Y+L*(.5*y);Z=Z+L*(.5*z);
            XX=XX+L*(.46875*x*x);YY=YY+L*(.46875*y*y);ZZ=ZZ+L*(.46875*z*z);
            XY=XY+L*(.9375*x*y);XZ=XZ+L*(.9375*x*z);YZ=YZ+L*(.9375*y*z);
        }
    }
    IN_YARD V trace(V ray,F pixel)const
#ifdef PART_YARD
    {
        F z=-dot(p,ray);
        V h=p+ray*z;
        F dist=sqrtF(dot(h,h));
        F cone=hi(.00005f,pixel*z);
        F area=sat(.5f+(radius-dist)/cone);
        auto maskSky=(z>0)&(area>0);
        if(!any(maskSky))return V(0);
        V d=sel(maskSky,ray,center);
        if(id==1){
            auto radial=norm(h-ray*sqrtF(hi(0,radius*radius-dist*dist)));
            V tint=context.paint(1,radial);
            F primary=sat(dot(radial,peri::key()));
            F secondary=sat(dot(radial,sunlight()));
            V light=radiometry::primary()*primary+radiometry::amber()*secondary;
            return mask(tint*light*area,maskSky);
        }
        auto contact=geo::trace(*ground,d,pixel,nullptr);
        // The terrain shadow cache resolves individual ridgelines.
        // Above a 2.048 km footprint use only the integrated
        // macro normal, slope and altitude in the material path.
        // Policy 2 also resolves all ridge rays for comparisons.
        // The primary camera and its daylight cache remain unchanged.
        if(policy()==1)contact.coverage=mask(contact.coverage,contact.t*pixel<.002048f);
        V rgb=geo::material(*ground,contact,d,pixel,camera.time,nullptr);
        rgb=metropolis::unresolved(id,contact.up,pixel*contact.t*1.e6f,rgb,d,contact.t*1.e6f);
        if(sky)sky->apply(d,contact.t,pixel,rgb,F(1));
        V value=rgb*rgb;
        // The native shader stores square-root radiance. Suppress only
        // invalid samples; hot, optically visible lava can exceed white.
        auto valid=maskSky&(maxComp(value)<128.f);
        return mask(value*area,valid);
    }
#else
    ;
#endif
    V other(V d,F pixel)const{
        V value(.00019f,.00034f,.00067f);
        if(id!=0&&id!=2)return value;
        const int sibling=2-id;
        const V q=V(world[id].pos)-V(world[sibling].pos)+p;
        const float r=world[sibling].radius+radiometry::base(sibling);
        F z=-dot(q,d);
        V h=q+d*z;
        F dist=sqrtF(dot(h,h));
        F cone=hi(.00005f,pixel*z);
        F area=sat(.5f+(r-dist)/cone);
        auto seen=(z>0)&(area>0);
        if(!any(seen))return value;
        auto radial=norm(h-d*sqrtF(hi(0,r*r-dist*dist)));
        V light=radiometry::primary()*sat(dot(radial,peri::key()))+
                radiometry::amber()*sat(dot(radial,sunlight()));
        return value+mask(context.paint(sibling,radial)*light*area,seen);
    }
    // Rays are independent and may be traced on any thread. Only the
    // sums of integrate() depend on the order, so they come afterwards.
    struct Packet {V planet,ray;F solid;};
    Packet look(V d,V raw,int side)const{
        F inv=1/sqrtF(dot(raw,raw));
        F area=(4.f/(side*side))*cube(inv);
        F pixel=sqrtF(area);
        F z=-dot(p,d);
        F visible=sel(z>0,sat(.5f+(len(p+d*z)-radius)/hi(.00001f,z*pixel)),1);
        V planet=trace(d,pixel)+other(d,pixel)*visible;
        return {planet,d,area*(1.f/3.141592653589793f)};
    }
};
}
