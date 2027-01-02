#pragma once
#include "parts.hpp"
#include "camera-space.hpp"
#include <atomic>
#include <memory>
#include <mutex>
#include <sched.h>
#include <sys/mman.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "transport.hpp"
#include "planet-air.hpp"
#include "voxel.hpp"
#include "cells.hpp"
#include "climate.hpp"
#include "marine.hpp"
#include "cloudstep.hpp"
#include "daylight.hpp"
#include "ringshine.hpp"
#include "airflow.hpp"
#include "spectral.hpp"
#include "ionlight.hpp"
// World-space participating media. All distances in scene units (1,000 km).
// No time history or noise indexed by the pixel, VM or player.
namespace peri {
inline F transmit(F optical){
    const F x=hi(optical,0);
    return 1/(1+x*(1+x*(.48f+x*.235f)));
}
#include "enclosed.hpp"
#include "airbank.hpp"
#include "near-sky.hpp"
#include "pelagic.hpp"
#include "sunshower.hpp"
#include "smoke.hpp"
#include "poles.hpp"
struct Weather {
    sunshower::Window weather;
    pelagic::Eclipse eclipse;
    volcanism::Veil volcanic;
    int id;
    float R,inner,outer,air;
    V p,light,offset;
    float altitude;
    F closeCloud=0;
    bool dynamic=false;
    float tau=1;
    double seconds;
    nimbus::Passage pressure,localAir;
    enclosed::Here indoors;                 // hulls, domes, halls: outdoor cloud does not count in them
    // At Glacia the broad ice sheet follows S3. Small crystals settle in
    // the same local C0 winds used by the near-camera precipitation.
    inline maritime::Footprint crystals(V pos)const{
        if(id==4&&airflow::valid())return localAir.gust(4,norm(pos),seconds);
        return maritime::Footprint(offset,offset,1.f);
    }
    template<bool defer=false> inline F stratus(V pos,F h,F liquid,F a,F b,F& transmission,F mu,F footprint)const{
        if(id==4&&nimbus::synopticWind()){
            auto chart=nimbus::front(id,pos,h,seconds,pressure);
            // The broad pressure and ice bands describe the same moving
            // structure. Combine their variances on one material path.
            // Here and in every band below, from 175 km down to 2 km, contrast falls with the cube root of size, as in real
            // clouds. From 0.5 to 2 km a pixel these cells shrink to a few pixels and lose the raise.
            F width=mix(F(1),F(1.82f),smooth(.001f,.00025f,footprint))*sqrtF(.321f*.321f+.064f*sq(a)+.028f*sq(b));
            transmission=defer?chart.through:nimbus::Stack::direct(chart.through,mu);
            return .69f*liquid+1.23f*chart.core*chart.shroud+width*chart.ridge-.67562f;
        }
        V q=(pos+offset)*V(9.7f,11.3f,9.7f);
        F body=noise(q);
        F cells=noise(q*2.9f+V(body,.53f*body,-.6f*body));
        return liquid*1.50f-.397f+.42f*body*a+.268f*cells*b;
    }
    IN_AIR Weather(const Camera& c,int planet)
#ifdef PART_AIR
    :id(planet),R(world[planet].radius),
        inner(planet==1?.018f:planet==0?.0115f:.0145f),
        outer(planet==1?.093f:planet==0?.0225f:.027f),
        air(planet==1?.315f:.143f),light(ephemeris::enabled()?lightVector(ephemeris::at(planet,c.preciseTime()).key):key()),
        seconds(c.preciseTime()),pressure(seconds),localAir(0.,4096.){
        const auto eye=camera_space::relative(c,id);
        const double x=eye.x,y=eye.y,z=eye.z;
        p=V(float(x),float(y),float(z));
        altitude=float(std::sqrt(x*x+y*y+z*z)-R);
        if(c.nearBody==id)indoors.prepare(id,x,y,z);
        if(planet!=1&&planet!=2&&atmosphere::fields[0].valid()){
            dynamic=true;
            const auto& f=atmosphere::fields[0];
            tau=f.preciseFraction(seconds);
            if(id==4)localAir=nimbus::Passage(nimbus::Passage::localTime(seconds,tau),4096.);
            inner=id==3?.0051f:id==0?.00749f:.0078f;
            outer=id==3?.042f:.0316f;
        }
#ifndef PERI_DENSITY_ONLY
        if(planet==0&&dynamic)eclipse.prepare(p,light,altitude,R,seconds,tau,&c);
#endif
        if(planet==3){
            // Warm the deterministic scattering integral at worker
            // startup, even when this camera is pointed at another world.
            (void)spectral::Vesper::ambient();
            if(volcanism::valid())volcanic.prepare(seconds);
        }
        if(planet==0&&airflow::valid()&&altitude<.143f){
            // Short marine paths include the hygroscopic growth of
            // particles in the local moist, wind-lifted boundary layer.
            double reciprocal=1./std::sqrt(x*x+y*y+z*z+1.e-36);
            Vec n{float(x*reciprocal),float(y*reciprocal),float(z*reciprocal)};
            auto wind=airflow::sample(0,n,seconds);
            nimbus::gust(n,seconds,wind);
            weather.prepare({x*1.e6,y*1.e6,z*1.e6},{light.x.v[0],light.y.v[0],light.z.v[0]},wind,seconds,altitude,tau);
        }
        // Same wind for every camera at a given simulation time.
        float t=seconds*(id==1?.000087f:.000031f);
        offset=V(t,.12f*t,-.65f*t);
        // The near end of each grazing column sees the same cloud as
        // the eye. Estimate its density once per view, in world space.
        if(dynamic&&id!=0&&altitude>inner&&altitude<outer){
            F h=sat((altitude-inner)/(outer-inner));
            V point=p+offset;
            F cap=smooth(0,.21f,h)*smooth(1,.61f,h);
            auto field=met::planet(id,tau,norm(p),altitude);
            F transmission=1;
            F density=stratus(p,h,field.liquid,1,1,transmission,1,0);
            auto weather=crystals(p);
            F thermals=weather.advect(p,57.f);
            density=density+(id==4?.236f:.52f)*thermals+(id==4?.171f:.281f)*weather.advect(p+V(thermals*.37f,0,thermals)*(1.f/148.f),148.f);
            // The broad support starts below the visible condensation
            // threshold so a clear boundary gains samples before entry.
            closeCloud=cap*smooth(-.337f,.131f,density-.44f*(1-cap));
        }
    }
#else
    ;
#endif
    // The humid aerosol layer is thin compared with the support of
    // the horizontal velocity cells. Anchor the whole column to the
    // densest parcel traversed by this ray, including from orbit.
    inline F particles(V closest)const{
        if(!airflow::valid())return 0;
        F radius=len(closest);
        F support=smooth(.028f,.018f,radius-R);
        if(!any(support>0))return 0;
        V n=closest*(1/hi(.001f,radius));
        auto wind=airflow::sample(0,n,seconds);
        if(nimbus::synopticWind()){
            auto flow=nimbus::state(0,nimbus::uv(n),seconds);
            wind.u=.59f*wind.u+.41f*flow.a;
            wind.v=.59f*wind.v+.41f*flow.b;
        }
        F speed=sqrtF(sq(wind.u)+sq(wind.v));
        return support*(.32f+2.18f*wind.q+.027f*lo(speed,18.f));
    }
    inline F extinction(F y)const{
        return transmit(hi(y-.007f,0)*(id==1?23.f:63.f))*smooth(air,air*.78f,y);
    }
    inline F humidity(V point,F footprint)const{
        V n=point*(1.f/R);
        if(id==1){
            auto axis=ringAxis();
            F latitude=dot(axis,n);
            F wind=.003f*sine(latitude*56+offset.x);
            V q=n+cross(axis,n)*wind;
            return -.17f+.47f*sine(latitude*113+noise(q*19)*1.4f)+.5f*noise(q*54);
        }
        // Planet-scale convergence, convection cells and their finer edges
        // are separate bands. Filter small bands by the ray's footprint.
        V q=n*12.f;
        F a=noise(q+V(12,-5,9));
        F b=noise(V(q.y,q.z,q.x)*2.61f+V(a*.67f,a,a*.31f));
        F coverage=-.213f+.74f*a+.60f*b;
        if(id==3)coverage=coverage-.12f;
        if(id==4)coverage=coverage-.06f;
        return coverage+.31f*noise(point*12.f+V(b,a,b*.5f))*smooth(.08f,.013f,footprint);
    }
    // Numerically integrate a clipped ray across one connected portion of
    // the water/ice shell. The ground or a ship can cut it off mid-column.
    inline void column(V d,F begin,F end,F pixel,V& radiance,F& background,F& range,F opening=0,F cutoff=.0004f,bool aggregate=false,bool photosphere=false)const{
        if(dynamic&&id==0){
            pelagic::Medium{R,tau,seconds,p,light,&eclipse,nimbus::Stack(seconds),pressure,altitude}.column(d,begin,end,pixel,radiance,background,range);
            return;
        }
        if(dynamic&&id==4)return condensed<true>(d,begin,end,pixel,radiance,background,range,opening,cutoff,aggregate,photosphere);
        return condensed<false>(d,begin,end,pixel,radiance,background,range,opening,cutoff,aggregate,photosphere);
    }
    // Dynamic ocean columns already returned through pelagic::Medium.
    // Share shell traversal between static decks and the moving ice layer.
    template<bool frost> void condensed(V d,F begin,F end,F pixel,V& radiance,F& background,F& range,F opening,F cutoff,bool aggregate,bool photosphere)const
#ifdef PART_AIR
    {
        const bool dynamic=frost||this->dynamic;
        const int id=frost?4:this->id;
        const F lenRay=mask(hi(0,end-begin),end-begin>.000001f);
        if(!any(lenRay>.000001f))return;
        const F mid=(begin+end)*.5f;
        const V at=p+d*mid;
        const F footprint=mid*pixel;
        const F cover=dynamic?F(0):humidity(at+offset,footprint);
        // Thermal structure is filtered by the projected cone on the
        // physical cloud. Empty space before entry cannot alter its phase.
        const F local=frost?smooth(.021f,.005f,footprint):smooth(1.75f,.05f,mid);
        const F hInv=1.f/(outer-inner);
        const F mu=dot(d,light);
        const F sun=dot(at,light)*(1/R);
        const F lit=smooth(-.11f,.23f,sun);
        const F phase=.027f/(.06f+1-mu)+.25f*sq(mu);
        const V tint=id==1?V(1,.761f,.482f):id==3?V(.87f,.52f,.392f):V(.95f,.97f,1);
        V direct=tint*(lit*(.78f+.27f*phase));
        if(id==0&&any(sun<.38f)&&any(lit>0)){
            V energy=daylight::sun(R).light(hi(0,len(at)-R-.00779f),sun);
            V tint=daylight::root(energy*V(1.073f,1.162f,1.31f)+V(.012f,.02f,.092f));
            direct=direct*mix(V(1),tint,smooth(.38f,-.03f,sun));
        }
        V indirect=mix(V(.022f,.038f,.082f),V(.18f,.248f,.394f),lit);
        V returnSky(0);
        const bool frostLight=frost&&ephemeris::enabled();
        bool prepared=!frostLight;
        auto illuminate=[&](){
            // Evaluate this slanted cloud segment under both finite
            // stellar discs. Diffuse radiance includes all orders of
            // the icy surface return, from the ground-light tables.
            const auto& path=radiometry::solar<4>();
            const radiometry::Coefficients field(4);
            const V pos=norm(at);
            const F altitude=hi(0,len(at)-R-.00741f);
            V ice(.639f,.728f,.772f);
            direct=V(0);
            indirect=V(0);
            auto add=[&](V lamp,V power,bool secondary){
                F cosine=dot(pos,lamp),mu=hi(-1,lo(1,dot(d,lamp)));
                const V opening=path.light(altitude,cosine,secondary);
                const V floor=field.lampSource(cosine,ice,path.light(0,cosine,secondary));
                const V upper=field.average(altitude,cosine,floor);
                const F phase=.034f/(1.037f-mu)+.18f*sq(mu);
                direct=direct+opening*power*(.426f+.447f*sat(cosine)+.256f*phase);
                indirect=indirect+power*upper*.931f;
            };
            add(light,radiometry::primary(),false);
            add(sunlight(),radiometry::amber(),true);
            returnSky=direct*.72f+indirect;
            indirect=indirect+V(.00017f,.00035f,.00079f)*nightfall::left(dot(pos,light));
            if(atmosphere::fields[0].current.size()>=atmosphere::boreal)
                indirect=indirect+polarLight::down(pos,pos,pos,altitude,F(0),seconds)*.62f;
        };
        const F density=id==1?15.f:id==3?38.f:97.f;
        F remaining=1;
        V scatter(0);
        F mean=0;
        // Deterministic midpoint samples make panning repeatable.
        // The far limit collapses each group onto a single site.
        // Its transmittance is the product of the group's steps.
        const bool paired=frost||altitude<.318f;
        // Long, shallow columns resolve a third interval per pair.
        // Each added cell grows from zero width to retain continuity in
        // motion. In a mixed packet the coarse lanes use coincident
        // boundaries and therefore integrate exactly zero extra weight.
        F extra=0;
        if(frost)extra=smooth(.048f,.084f,lenRay)*smooth(.014f,.004f,footprint);
        else if(dynamic&&altitude<.146f)
            extra=smooth(0.048f,0.084f,lenRay)*smooth(0.162f,.023f,begin)*smooth(.146f,.074f,altitude);
        const bool middle=any(extra>0);
        const int steps=middle?12:paired?8:4;
        const F step=lenRay*.125f;
        met::Column meridian;
        if(dynamic)meridian.prepare(at,d,lenRay);
        const F spread=frost?F(.5f):smooth(.318f,.146f,altitude)*.5f;
        // The 160×80 flow grid is much coarser than the cloud march.
        // Interpolate its displacement through fixed points on the ray,
        // retaining an independent origin for each material cohort.
        bool iceFlow=frost&&airflow::valid()&&any(local>0);
        V midFlow=iceFlow?localAir.velocity(4,norm(at),seconds):V(0);
        auto center=iceFlow?localAir.trace(midFlow):maritime::Footprint(offset,offset,1.f);
        // The advected field's gain is sqrt((1+s)/(1+k*s)) with
        // k=1-2t(1-t) in [.5,1] and s>=0. Its supremum is 1/sqrt(k).
        // The spatial separation changes under shear but t stays fixed.
        const float cohort=center.first;
        const float peak=frost?1.f/std::sqrt(1.f-2.f*cohort*(1.f-cohort))+.0005f:1.f;
        V slope(0),curve(0);
        if(iceFlow){
            V a=localAir.velocity(4,norm(p+d*begin),seconds);
            V b=localAir.velocity(4,norm(p+d*end),seconds);
            slope=(b-a)*.5f;
            curve=(a+b)*.5f-midFlow;
        }
        // Blend equally spaced nodes with an inverse-distance map.
        // Consecutive samples share interval boundaries. As the view
        // leaves the atmosphere, groups merge onto four midpoints.
        // Keep the integrated path length and filter width continuous.
        F blend=2*spread;
        F warp=.53713f*blend*smooth(-.05884f,.14076f,lenRay);
        F bend=lenRay*17.69131f;
        // A ray just above the local horizontal can stay within a
        // dense layer for hundreds of kilometres. Resolve its near end
        // on both sides of the closest-approach split.
        F inside=closeCloud*smooth(.064f,.001f,begin)*smooth(.131f,.469f,lenRay);
        warp=mix(warp,1,inside*.864f);
        bend=bend*(1+inside*2.42f);
        const bool curved=frost&&strata::enabled(id);
        strata::Planes axes(p,d,0.029f);
        V stored(0);
        F T=1,total=0;
        for(int family=0;family<(curved?3:1);family++){
        F ratio=axes.ratio[family];
        if(family>0&&!any(ratio>0.f))break;
        const float intervalScale=photosphere?0.125f:1.f;
        auto line=axes.curve(family,begin,intervalScale*(aggregate?9.0f*.001f:20.0f*.001f*(photosphere?1.f:0.72f)),intervalScale*(aggregate?2.4f*.001f:3.5f*.001f*(photosphere?1.f:0.96f)),R,p,d,mid);
        scatter=V(0);remaining=1;mean=0;
        F progress=0;
        F left=0;
        for(int i=0;i<(curved?(photosphere?2560:320):steps);i++){
            F t=paired?begin+step*(float((i&~1)+1)+spread*((i&1)?1.f:-1.f)):
                       begin+step*float(2*i+1);
            F interval=step;
            if(curved){
                auto active=(progress<lenRay)&(remaining>cutoff)&(ratio>0.f);
                if(!any(active))break;
                F stop=lo(lenRay,line.next());
                interval=mask(hi(0,stop-progress),active);
                t=begin+progress+.5f*interval;
                progress=stop;
                line.delta=line.delta+1;
            }else if(dynamic&&paired){
                F a=float(i+1)*.125f;
                if(middle){
                    float boundary=float(2*(i/3)+(i%3==2?2:1))*.125f;
                    a=mix(boundary,float(i+1)*(1.f/12),extra);
                }
                F right=mix(a,a/(1+bend*(1.f-a)),warp);
                interval=lenRay*(right-left);
                float shift=(float(i%2)-0.5f)*.125f;
                t=begin+lenRay*(.5f*(left+right)-shift*(1-blend));
                left=right;
            }
            F width=interval*(2-blend);
            width=sqrtF(sq(width)+sq(met::wholePixel*t*pixel));
            met::Segment filter{width};
            if constexpr(frost)filter.edge=.5f;
            const V pos=p+d*t;
            const F h=sat((len(pos)-R-inner)*hInv);
            const F cap=smooth(0,.21f,h)*smooth(1,.61f,h);
            // All later radiance and moment terms are multiplied by
            // the opacity in this interval. Inactive rays transmit one.
            auto active=(cap>0)&(interval>0)&(remaining>cutoff);
            if(!any(active))continue;
            const V q=pos+offset;
            F field=cover,visibilityFromSun=1,hot=0,bounce=0,relief=0;
            auto flow=center;
            F thermals=0,depth=1;
            met::Condensate::Lighting incident;
            if(dynamic){
                const F rad=len(pos);
                const auto gas=met::Condensate::read(id,tau,meridian.sample(pos,t-mid),rad-R,dot(pos,light)/hi(.01f,rad),&incident);
                visibilityFromSun=gas.light;
                bounce=gas.indirect;
                hot=hi(0,gas.heat-.50f);
                F a=filter.weight(4.927f,frost?.507f:.42f);
                F b=filter.weight(14.973f,frost?.344f:.268f);
                field=stratus<true>(pos,h,gas.liquid,a,b,depth,sun,footprint);
            }
            if(any(local>0)){
                if constexpr(frost){
                    const F storm=filter.weight(26.55f,.236f,local);
                    const F fine=smooth(.014f,.002f,footprint);
                    const F scale=filter.weight(59.78f,.171f,local*fine);
                    const F edge=smooth(.001f,.00014f,footprint);
                    const F fade=filter.weight(239.49f,.108f,edge);
                    // Invert the missing-variance response at the point where
                    // the condensation smoothstep leaves zero. Each advected
                    // sample is a convex interpolation of values in [-1,1]
                    // with normalization no larger than peak. Retain
                    // another 0.0005 margin at the smoothstep threshold.
                    const F limit=.213f-.305f*filter.edge*filter.spread();
                    const F room=limit+.44f*(1-cap)-field-.0005f;
                    const F tail=peak*(local*(.171f*scale*fine)+.108f*edge*fade);
                    // Maximum remaining thermal field.
                    if(!any((room<tail+peak*local*(.236f*storm))&active))continue;
                    if(iceFlow){
                        F u=(t-mid)*(2.f/hi(.000001f,lenRay));
                        V dv=(slope+curve*u)*u;
                        flow.a=flow.a-dv*localAir.left;
                        flow.b=flow.b-dv*localAir.right;
                        flow.separation=dot(flow.a-flow.b,flow.a-flow.b);
                    }
                    thermals=flow.advect(pos,57.f);
                    F details=.236f*thermals*storm;
                    // Maximum remaining fine bands.
                    if(!any((room<tail+details*local)&active))continue;
                    if(any(active&(footprint<.014f))){
                        V fold(thermals*.37f,0,thermals);
                        F secondary=.171f*flow.advect(pos+fold*(1.f/148.f),148.f);
                        details=details+(secondary*scale)*fine;
                    }
                    field=field+details*local;
                    if(any(active&(footprint<.001f)))field=field+.108f*edge*flow.advect(pos,593.f)*fade;
                }else{
                    // Keep the large formations anchored over the far horizon.
                    thermals=noise(q*57.f);
                    F details=.52f*thermals;
                    if(dynamic)details=details*filter.weight(26.55f,.52f,local);
                    V fold(thermals*.37f,0,thermals);
                    F secondary=.281f*noise(q*148.f+fold);
                    if(dynamic)secondary=secondary*filter.weight(59.78f,.281f,local);
                    field=field+(details+secondary)*local;
                    if(any(footprint<.001f)){
                        const F edge=smooth(.001f,.00014f,footprint);
                        F fade=dynamic?filter.weight(239.49f,.103f,edge):F(1);
                        field=field+.103f*edge*noise(V(q.z,q.x,q.y)*593.f)*fade;
                    }
                }
            }
            F coord=field-.44f*(1-cap);
            F missing=0;
            if(dynamic)coord=filter.resolve(coord,missing);
            const F cloud=smooth(-.092f,.518f,coord)*cap;
            F optical=density*interval*cloud*(dynamic?1.86f:1.f);
            if(weather.active)optical=optical*hi(.359f,1.f-.223f*opening*smooth(.52f,.18f,h));
            if(curved&&!any(optical>0))continue;
            const F halfTrans=dynamic?sq(sq(transmit(optical*.25f))):transmit(optical);
            // Extinction is local to each ray. A transparent neighbor must
            // never extend the march of a converged ray.
            const F visibility=sel(remaining>cutoff,paired?halfTrans:sq(halfTrans),1);
            // Unit transmission contributes no source or depth.
            if(!any(visibility<1.f))continue;
            if(!prepared){illuminate();prepared=true;}
            if(dynamic){
                incident.resolve(visibilityFromSun,bounce);
                if(id==4&&nimbus::synopticWind()){
                    depth=nimbus::Stack::direct(depth,sun);
                    visibilityFromSun=depth*(.51f+.49f*visibilityFromSun);
                    bounce=.069f+.14f*(1-depth)+.62f*bounce;
                }
            }
            const F contribution=remaining*(1-visibility);
            // Approximate sun visibility from local density and the
            // remaining depth to the top of the cloud along the light.
            // The denser fraction of an unresolved interval contributes
            // disproportionately to attenuation inside the illuminated slab.
            F conditional=cloud+(cap-cloud)*(.26812f*missing);
            const F overhead=dynamic?visibilityFromSun*transmit(conditional*.69f/(.37f+hi(0,sun))):
                transmit((1-h)*cloud*2.99f/(.32f+hi(0,sun)));
            V source=indirect*(.72f+.34f*h)+direct*(.46f+.61f*overhead);
            if(dynamic){
                F diffuse=.26f+.74f*sqrtF(visibilityFromSun);
                const V fill=mix(V(.076f,.086f,.132f),tint,lit);
                source=indirect*(.62f+.26f*diffuse)+direct*(.06f+1.12f*overhead)+fill*(.83f*bounce);
                if(frostLight){
                    if(any((visibility<1.f)&(footprint<.014f))){
                        // Integrate a short solar chord through the very same
                        // moving eddy. Its exposed face receives more direct
                        // light than the crystal curtain immediately behind.
                        F side=flow.advect(pos+light*.00541f,57.f);
                        relief=hi(-.47f,lo(.47f,met::sides(footprint,.69f,2.6f)*(thermals-side)))*
                            smooth(.014f,.001f,footprint)*local/(1.f+sq(filter.width*26.55f));
                    }
                    F exposed=transmit((.69f-.91f*relief)*conditional/(.37f+hi(0,sun)));
                    F lit=visibilityFromSun*exposed*(1.f+.917f*relief);
                    source=indirect*(.65f+.39f*diffuse)+direct*(.031f+.912f*lit)+returnSky*(.821f*bounce);
                }
                if(id==3)source=source+V(.76f,.174f,.026f)*(hot*(1-h)*.68f);
            }
            scatter=scatter+source*contribution;
            F intercept=t;
            if(any(inside>0)){
                // For constant extinction, the mean absorbed fraction
                // of a step is 1/tau - 1/(exp(tau)-1). Use the stable
                // continued fraction of coth(tau/2) near zero.
                F z=sq(optical);
                F shift=optical/(12+z/(5+z/(28+z/(9+z/44))));
                intercept=t-interval*(lo(.447f,shift)*inside);
            }
            mean=mean+intercept*contribution;
            remaining=remaining*visibility;
            if(!any(remaining>cutoff))break;
        }
        stored=family?mix(stored,scatter,ratio):scatter;
        T=family?mix(T,remaining,ratio):remaining;
        total=family?mix(total,mean,ratio):mean;
        }
        remaining=T;scatter=stored;mean=total;
        radiance=scatter+radiance*remaining;
        background=background*remaining;
        range=mean+range*remaining;
    }
#else
    ;
#endif
    // The projected angular footprint widens over a grazing column.
    // Fall back to the physical ray at the base silhouette, bright cores,
    // a clipped path, or a rapidly changing projected shell intersection.
    inline F allow(F pixel,F center,F impact,F depth,F end,V color,F stride,F integrated)const{
        const float h=R+(id==3?.00772f:inner);
        const bool glacial=id==4;
        const pelagic::Radial shell(R,glacial?altitude:1.f,center);
        const F shape=glacial?-shell.side(inner,impact,center):h*h-impact;
        const F size=hi(.000001f,2*R*pixel*hi(0,center));
        F support=smooth(.74f,2.1f,absF(shape)/(stride*size));
        // Only a forward entry is a valid opaque endpoint. When the
        // camera is below the cloud base both sides of the optical
        // horizon use the same outgoing transfer. A negative entry
        // would leak sky radiance onto terrain near the local tangent.
        F chordBase=sqrtF(hi(0.f,shape));
        F entry=glacial?shell.enter(inner,chordBase):center-chordBase;
        F reference=sel((shape>0.f)&(entry>0.f),entry,F(1.e5f));
        F err=absF(lo(reference,end)-lo(depth,end));
        if(glacial){
            // The interpolator stores the first complete pressure path.
            // Compare cloud distance rather than receiver distance. Two
            // different receivers inside clear ice can use the same path.
            // A grazing ray which reaches the far deck cannot.
            F from=hi(0,shell.enter(outer,shell.root(outer,impact)));
            F to=lo(reference,end);
            F length=hi(0,to-hi(from,shell.exit(inner,chordBase)))
                   + hi(0,lo(to,entry)-from);
            err=absF(length-integrated);
        }
        F reach=smooth(.001f,.00005f,err);
        F direct=smooth(1.95f,1.43f,maxComp(color));
        F margin=smooth(.00015f,.003f,end);
        constexpr float merge=4.8f*.001f;
        F chord=sqrtF(hi(0,sq(R+(id==3?.042f:.0316f))-impact));
        F cone=pixel*hi(0,center-chord);
        const F height=R+(id==3?.02675f:.02291f);
        const F slope=hi(0.f,sq(height)-impact)/(R*R);
        const F slant=cone/sqrtF(slope+(2.f/R)*cone+1.e-9f);
        const F isolated=smooth(merge,.68f*merge,slant);
        // A steep descent can have a small radial lever even while one
        // four-pixel cell spans multiple storm filaments on the surface.
        // Keep the arc spanned by the detector in the same footprint bound.
        F span=lo(isolated,smooth(.0013f,.00105f,cone));
        return support*direct*reach*margin*span;
    }
    inline F interpolate(pelagic::Beam& beams,const Camera& camera,int x,int y,V d,F pixel,
                         F center,F impact,F depth,F end,V color, F span,strata::Sample& output)const{
        constexpr float merge=.00325f;
        constexpr int pitch=strata::stride,telescope=strata::focal;
        const F chord=sqrtF(hi(0,sq(R+(id==3?.042f:.0316f))-impact));
        const F h=R+(id==3?.02675f:.02291f);
        const F slope=hi(0.f,sq(h)-impact)/(R*R);
        const F width=hi(.21f,lo(end,center+chord))*pixel;
        const F shear=width/sqrtF(slope+(2.f/R)*width+.000424f);
        const F fine=smooth(.55f*merge,merge,float(telescope)*shear);
        const F stride=mix(F(telescope),F(pitch),fine);
        const F use=mask(allow(pixel,center,impact,depth,end,color,stride,span),span>0);
        auto trace=[&](V u,F w){return wave(u,w);};
        if(any((use>0)&(fine<1.f)))output=beams.strataBank[0].at(camera,x,y,telescope,trace);
        if(any((use>0)&(fine>0.f))){
            const auto peak=beams.strataBank[1].at(camera,x,y,pitch,trace);
            auto select=[&](auto a,auto b){return sel(fine>0,sel(fine<1.f,mix(a,b,fine),b),a);};
            output={select(output.source,peak.source),select(output.through,peak.through),select(output.distance,peak.distance)};
        }
        if(id==3){
            // On a very narrow aperture the foreground intercept can
            // shorten the pressure path substantially. Interpolate the
            // transfer of the camera-to-hit segment at adjacent depths.
            constexpr float spacing=0.0078125f;
            F extent=smooth(.08f,.122f,span)*smooth(1.335f,1.104f,depth);
            F clipped=(1.f-fine)*(1.f-use)*extent*smooth(1.95f,1.42f,maxComp(color));
            if(any(clipped>0)){
                constexpr int count=sizeof(F)/4;
                F a=hi(0.f,lo(1023.f,depth/spacing));
                F layer=floorF(a),phase=a-layer;
                strata::Sample near,far;
                const auto fetch=[&](int k){
                    return beams.depthBank[k&7].at(camera,x,y,telescope,[&](V u,F w){return wave(u,w,float(k)*spacing);},k+1);
                };
                int previous=-1,ids[count],seen=0;
                for(int i=0;i<count;i++){
                    if(!(clipped.v[i]>0.f))continue;
                    int level=int(layer.v[i]);
                    if(level==previous)continue;
                    previous=level;
                    bool duplicate=false;
                    for(int j=0;j<seen;j++)if(ids[j]==level)duplicate=true;
                    if(duplicate)continue;
                    ids[seen++]=level;
                    auto lo=fetch(level),hi=fetch(level+1);
                    auto sel0=absF(layer-float(level))<.5f;
                    near.source=sel(sel0,lo.source,near.source);
                    near.through=sel(sel0,lo.through,near.through);
                    far.source=sel(sel0,hi.source,far.source);
                    far.through=sel(sel0,hi.through,far.through);
                }
                F amount=use+clipped;
                F wt=clipped/hi(1.e-10f,amount);
                output.source=mix(output.source,mix(near.source,far.source,phase),wt);
                output.through=mix(output.through,mix(near.through,far.through,phase),wt);
                return lo(1.f,amount);
            }
        }
        return use;
    }
    inline strata::Sample wave(V d,F pixel,float endpoint=-1.f,bool solar=false)const{
        F center=-dot(p,d);
        V anchor=p+d*center;
        F impact=dot(anchor,anchor);
        if(id==3){
            F arc=sqrtF(hi(0,(R+air)*(R+air)-impact));
            const F in=hi(0,center-arc);
            F solid=sq(R+.00772f)-impact;
            F entry=center-sqrtF(hi(0,solid));
            F end=solar?center+arc:sel((solid>0)&(entry>0),entry,center+arc);
            end=hi(in,endpoint>=0?lo(center+arc,F(endpoint)):end);
            volcanism::Veil::Corridor path(volcanic,p,d,light,pixel,tau,in,end,hi(in,lo(center,end)));
            path.trace(center,F(0),V(0),altitude,true,!solar,solar);
            return {path.radiance,path.through,0};
        }
        const pelagic::Radial shell(R,altitude,center);
        F arc=shell.root(outer,impact),core=shell.root(inner,impact);
        F begin=hi(0,shell.enter(outer,arc));
        F entry=shell.enter(inner,core);
        F finish=solar?shell.exit(outer,arc):sel((core>0)&(entry>0),entry,shell.exit(outer,arc));
        V source(0);
        F clear=1,moment=0;
        F cutoff=solar?0x1p-42f:.0004f;
        column(d,hi(begin,shell.exit(inner,core)),finish,pixel,source,clear,moment,0,cutoff,!solar,solar);
        column(d,begin,lo(finish,shell.enter(inner,core)),pixel,source,clear,moment,0,cutoff,!solar,solar);
        return {source,V(clear,clear,clear),moment};
    }
    // Resolve only the medium. Source geometry and both photospheres
    // are still evaluated on every detector ray. Interpolation support
    // is measured at the far end of the pressure-bearing shell, so the
    // nearest image of a lens never decides the admissible footprint.
    inline strata::Sample beamToStars(pelagic::Beam* beams,const Camera* c,int x,int y,
                                      V d,F pixel,F center,F impact,F disk)const{
        auto trace=[&](V ray,F cone){return wave(ray,cone,-1.f,true);};
        // For bright sources a linear interpolation of transmission
        // strongly favors a clear corner of an otherwise opaque cell.
        // T^(1/8) compresses the optical-depth range without logarithms,
        // stays finite at zero, and leaves source radiance untouched.
        auto chartTrace=[&](V ray,F cone){
            auto a=trace(ray,cone);
            V q=a.through;
            a.through=spectral::root(spectral::root(spectral::root(q)));
            return a;
        };
        if(!beams||!c||beams->strataBody!=id||c->w>4096||x<0||x>=c->w||y<0||y>=c->h)
            return trace(d,pixel);
        constexpr int pitch=strata::stride,wide=strata::focal;
        constexpr float lower=0.00087f,upper=0.00142f;
        F extent=hi(.002f,center+sqrtF(sq(R+(id==3?.0421f:outer))-impact));
        F width=extent*pixel;
        F fine=smooth(lower,upper,width*float(wide));
        F direct=smooth(lower,upper,width*float(pitch));
        strata::Sample chart;
        auto pair=[](strata::Sample a,strata::Sample b,F ratio){
            auto join=[&](auto x,auto y){return sel(ratio>0,sel(ratio<1,mix(x,y,ratio),y),x);};
            return strata::Sample{join(a.source,b.source),join(a.through,b.through),join(a.distance,b.distance)};
        };
        if(any((disk>0)&(fine<1.f)))
            chart=beams->photosphere[0].at(*c,x,y,wide,chartTrace,0,true);
        if(any((disk>0)&(fine>0.f)&(direct<1.f)))
            chart=pair(chart,beams->photosphere[1].at(*c,x,y,pitch,chartTrace,0,true),fine);
        auto restore=[](F q){return sq(sq(sq(q)));};
        V tx=chart.through;
        chart.through=V(restore(tx.x),restore(tx.y),restore(tx.z));
        if(any((disk>0)&(direct>0.f)))
            chart=pair(chart,trace(d,pixel),direct);
        return chart;
    }
    inline bool above()const{return altitude>=airbank::overview;}
    inline airbank::Fall gasFall()const{return {std::min(altitude,air),.00749f,airbank::gasRows,true};}
    inline airbank::Fall cloudFall()const{return {std::min(altitude,outer),inner,airbank::cloudRows,false};}
    // Where a ray stands at row i: at a distance, or going down through a height.
    template<class Reach> inline F stand(const Reach& reach,const airbank::Fall& fall,const pelagic::Radial& ray,F impact,int i)const{
        if(!above())return F(reach.at[i]);
        const float h=fall.at(i);
        return hi(0.f,ray.enter(h,ray.root(h,impact)));
    }
    // How steeply a ray meets the ground, for a camera above. Near the edge of the planet every pixel has its own ray.
    inline F steep(F r2,F t,float from=.05f,float to=.09f)const{return mask(smooth(from,to,sqrtF(1.f-lo(1.f,r2/sq(R+inner)))),t>0.f);}
    // Filling and reading the shared rays: air.hpp.
    template<class Use> void gasProfile(airbank::Bank& bank,const Camera& c,const airbank::Spot& spot,V d,F t,F r2,F in,F out,F own,const Use& use)const;
    void gasRows(const airbank::Rays& ray,F* rows,int from,int to)const;
    template<class At> void gasAlong(V d,F t,F r2,const At& at,F* rows,int from,int to,int parts)const;
    void cloudRows(airbank::Bank& bank,const pelagic::Medium& air,const Camera& lens,V d,F width,const F* at,F* rows,int to)const;
    template<class Read> void volume(const pelagic::Medium& air,V d,F width,const F* at,F* rows,int to,F begin,const V* right,const V* up,const Read& read)const;
    template<class Read> void compose(V d,F depth,F t,F in,F out,const pelagic::Flux& cloud,V& color,const daylight::LandSample* land,F r2,V* surfacePass,const Read& read)const;
    void fromReceiver(V d,F width,F depth,F t,F r2,F in,F out,F start,F finish,F cut,V& color,const daylight::LandSample* land,V* surfacePass)const;
    void nearRows(airbank::Bank& bank,const pelagic::Medium& air,const Camera& lens,V d,F width,const F* at,F* rows,int to)const;
    pelagic::Flux cloudAt(airbank::Bank& bank,const pelagic::Medium& air,const Camera& c,const airbank::Spot& spot,V d,F s,F alone,F begin=F(0))const;
    void fromBank(airbank::Bank& bank,const Camera& c,V d,F depth,F t,F in,F out,F start,F finish,F cut,V& color,const daylight::LandSample* land,F r2,V* surfacePass)const;
    // Clear air of the shared rays over a pixel, with its clouds between. own: how much of the air the pixel gathers itself.
    void behind(airbank::Bank& bank,const Camera& c,const airbank::Spot& spot,V d,F depth,F t,F in,F out,const pelagic::Flux& cloud,F own,V& color,const daylight::LandSample* land,F r2,V* surfacePass)const;
    // Optional RGB transmittance for linear surface radiance. Excludes
    // incident shadows, added airlight, white balance and exposure.
    // Unity on an empty segment, negative where no linear pass exists.
    void apply(V d,F depth,F pixel,V& color,F celestial,pelagic::Beam* beams=nullptr,const Camera* camera=nullptr,int screenX=0,int screenY=0,F illuminated=0,F obscured=0,const daylight::LandSample* land=nullptr,V* surfacePass=nullptr)const;
    // Every pixel marches its own ray.
    void direct(V d,F depth,F pixel,V& color,F celestial,pelagic::Beam* beams,const Camera* camera,int screenX,int screenY,F obscured,const daylight::LandSample* land,
            F t,V q,F r2,F airChord,F in,F out,const pelagic::Radial& columns,F cloudChord,F coreChord,F start,F finish,F openStart,F openFinish,F cut,bool iceGrid,const sunshower::Beam& incident,bool fallback,V* surfacePass)const;
};
}
#ifdef PART_AIR
#include "air.hpp"
#endif
