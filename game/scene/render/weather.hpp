#pragma once
#include "parts.hpp"
#include <atomic>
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
        const Vec a=world[id].pos;
        const double x=c.nearBody==id?c.nearEye[0]:double(c.pos.x)-a.x;
        const double y=c.nearBody==id?c.nearEye[1]:double(c.pos.y)-a.y;
        const double z=c.nearBody==id?c.nearEye[2]:double(c.pos.z)-a.z;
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
        if(!beams||!c||c->nearBody!=id||c->w>4096||x<0||x>=c->w||y<0||y>=c->h)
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
    IN_AIR void apply(V d,F depth,F pixel,V& color,F celestial,pelagic::Beam* beams=nullptr,const Camera* camera=nullptr,int screenX=0,int screenY=0,F illuminated=0,F obscured=0,const daylight::LandSample* land=nullptr)const
#ifdef PART_AIR
    {
        const F t=-dot(p,d);
        const V q=p+d*t;
        const F r2=dot(q,q);
        const F airChord=sqrtF((R+air)*(R+air)-r2);
        F in=hi(0,t-airChord),out=lo(depth,t+airChord);
        if(!any(out>in))return;
        if(id==3&&volcanism::valid()){
            F distant=mask(F(1),depth>t+airChord);
            F chart=0;
            strata::Sample result;
            if(camera&&beams&&camera->nearBody==id&&camera->w<=4096&&screenY>=0&&screenY<camera->h&&screenX<camera->w){
                chart=interpolate(*beams,*camera,screenX,screenY,d,pixel,t,r2,depth,t+airChord,color,out-in,result);
            }
            const F disk=ephemeris::enabled()?distant*smooth(2.f,6.f,maxComp(color)):F(0);
            auto coarse=(chart<1.f)&(disk<1.f);
            if(any(coarse&(out>in))){
                F clip=sel(coarse,out,in);
                volcanism::Veil::Corridor path(volcanic,p,d,light,pixel,tau,in,clip,hi(in,lo(t,clip)));
                path.trace(t,distant,color,altitude,true);
                auto join=[&](V a,V b){return sel(chart>0.f,sel(chart<1.f,mix(a,b,chart),b),a);};
                result={join(path.radiance,result.source),join(path.through,result.through),0};
            }
            if(any(disk>0.f)){
                auto path=beamToStars(beams,camera,screenX,screenY,d,pixel,t,r2,disk);
                auto join=[&](V a,V b){return sel(disk>0.f,sel(disk<1.f,mix(a,b,disk),b),a);};
                result={join(result.source,path.source),join(result.through,path.through),0};
            }
            color=volcanism::Veil::Corridor::combine(distant,celestial,color,altitude,result.source,result.through,in,out);
            return;
        }
        const bool iceGrid=id==4&&dynamic&&strata::enabled(id);
        const pelagic::Radial columns(R,(id==0&&dynamic)||iceGrid?altitude:1.f,t);
        const F cloudChord=columns.root(outer,r2);
        const F coreChord=columns.root(inner,r2);
        F start=hi(in,columns.enter(outer,cloudChord));
        F finish=lo(out,columns.exit(outer,cloudChord));
        const F openStart=start,openFinish=finish;
        const F cut=indoors.any()&&any(finish>start)?indoors.clip(d,start,finish):F(0);
        // A mountain (or a ship) can sit above the base of the
        // cloud layer. A clamped negative inner discriminant has no
        // intersection, so the closest approach must never act as a
        // shadow boundary. Test the true receiver inside the air shell.
        // The object material can already contain the stellar pressure
        // shadow. It still receives the complete path radiance and extinction.
        const auto receiver=(depth>in)&(depth<t+airChord)&(illuminated<1);
        // A published precipitation volume supplies its own shadow,
        // attenuation and angular scattering, even for an orbital ray.
        const bool fallback=weather.active&&!nimbus::water();
        const auto incident=fallback?weather.illuminate(d,depth,pixel):sunshower::Beam{};
        if(any(receiver)){
            // Shade opaque ground using the same advected field at the
            // crossing with the sun ray. The short offset follows curvature.
            const V g=p+d*lo(depth,out);
            const F u=dot(g,light);
            const F receiverHeight=columns.height(g,lo(depth,out));
            if(any((u>-.06f*R)&(receiverHeight<outer))){
            const F h=R+(.55f*outer+.45f*hi(inner,lo(receiverHeight,outer)));
            const F range=hi(0,sqrtF(sq(u)+h*h-dot(g,g))-u);
            F cover;
            if(dynamic){
                const V at=g+light*range;
                if(id==0&&nimbus::water()){
                    // If the chart covers every sunlit receiver and
                    // its daylight factor is one, the coarse baseline
                    // has zero weight. Keep it through both transitions.
                    F shadow=0;
                    F cone=depth*pixel;
                    const F height=sel(receiver,receiverHeight,F(.04f));
                    const auto shape=eclipse.surface(g,height,cone);
                    if(any(receiver&((shape.direct>0.f)|(u<.09f*R)))){
                        nimbus::Stack column(seconds);
                        auto address=nimbus::uv(at);
                        auto wt=column.query(address,receiverHeight);
                        auto rain=column.query<true>(address,receiverHeight);
                        F path=wt.overhead*smooth(.02562f,.02283f,receiverHeight);
                        path=path+0.051300f*rain.overhead*smooth(.02499f,.02259f,receiverHeight);
                        shadow=1-nimbus::Stack::direct(path,u/R);
                    }
                    cover=1-eclipse.ground(g,height,1-shadow,cone,shape);
                }else if(id==0){
                    const F height=sel(receiver,receiverHeight,F(.04f));
                    const F cone=depth*pixel;
                    F shadow=0;
                    if(!eclipse.covered(g,height,cone)){
                        const F beam=met::transmission(atmosphere::fields[0],atmosphere::sea,tau,norm(g),receiverHeight);
                        shadow=mix(1-beam,.49f,.931f*smooth(.952f,.9996f,absF(norm(g).y)));
                    }
                    cover=1-eclipse.ground(g,height,1-shadow,cone);
                }else{
                    const F beam=met::transmission(atmosphere::fields[0],
                        id==3?atmosphere::basalt:atmosphere::polar,tau,norm(g),receiverHeight);
                    if(id==4&&nimbus::synopticWind()){
                        auto chart=nimbus::front(id,at,sat((receiverHeight-inner)/(outer-inner)),seconds,pressure);
                        cover=(1-beam)*sat(.82f+.36f*chart.path.advect(at,11.3f));
                        F depth=nimbus::Stack::direct(chart.through,u/R);
                        cover=1-depth*(1-.46f*cover);
                    }else cover=(1-beam)*sat(.82f+.36f*noise((at+offset)*11.3f));
                }
            }else cover=smooth(-.163f,.518f,humidity(g+light*range+offset,pixel*lo(depth,out)));
            const F shadow=cover*smooth(-.06f,.21f,u/R)*smooth(outer,outer-.003f,receiverHeight);
            F shade=mask(.41f*shadow*(1-illuminated),receiver);
            V coarse=color*(1-shade);
            if(id==0&&nimbus::water())
                coarse=coarse+color*(V(-.103f,-.019f,.163f)*shade);
            if(fallback){
                V fine=weather.lightGround(color,shadow,incident);
                F blend=mask(weather.launch*smooth(0.f,.097f,weather.intensity+weather.shower)*smooth(.047f,.021f,depth),receiver);
                coarse=mix(coarse,fine,blend*(1-illuminated));
            }
            color=coarse;
            }
        }
        F background=1,range=0,directClear=-1;
        V pass(-1.f);
        V clouds(0);
        const F activeSpan=iceGrid?
            hi(0,finish-hi(start,columns.exit(inner,coreChord)))+
            hi(0,lo(finish,columns.enter(inner,coreChord))-start):finish-start;
        if(any(activeSpan>0)){
            if(beams&&camera&&dynamic&&id==0){
                pelagic::Medium field{R,tau,seconds,p,light,&eclipse,nimbus::Stack(seconds),pressure,altitude};
                if(!any(cut>0.f))beams->resolve(field,*camera,screenX,screenY,d,pixel,start,finish,t,coreChord,cloudChord,r2,depth,clouds,background,range);
                else{
                    if(!all(cut>0.f))beams->resolve(field,*camera,screenX,screenY,d,pixel,openStart,sel(cut>0.f,openStart,openFinish),t,coreChord,cloudChord,r2,depth,clouds,background,range);
                    V light_(0);F clear_=1,range_=0;const F end=sel(cut>0.f,finish,start);
                    column(d,hi(start,columns.exit(inner,coreChord)),end,pixel,light_,clear_,range_);
                    column(d,start,lo(end,columns.enter(inner,coreChord)),pixel,light_,clear_,range_);
                    clouds=sel(cut>0.f,light_,clouds);background=sel(cut>0.f,clear_,background);range=sel(cut>0.f,range_,range);
                }
            }
            // Limit the neglected direct radiance, not only the attenuation.
            // At a physical photosphere the incident energy can be >10^4
            // times a diffuse white surface. A diffuse convergence bound
            // would leave a bright disc behind an opaque cloud.
            const F peak=maxComp(color);
            const auto stellar=(peak>2.f)&(depth>t+airChord)&(finish>start);
            const bool bright=ephemeris::enabled()&&any(stellar);
            F cutoff=.0004f;
            if(bright)cutoff=sel(stellar,0x1p-22f/hi(1.f,sq(peak)),cutoff);
            if(!(beams&&camera&&dynamic&&id==0)){
                F chart=0;
                strata::Sample result;
                if(iceGrid&&camera&&beams&&camera->nearBody==id&&camera->w<=4096&&screenY>=0&&screenY<camera->h&&screenX<camera->w){
                    chart=interpolate(*beams,*camera,screenX,screenY,d,pixel,t,r2,depth,columns.exit(outer,cloudChord),color,activeSpan,result);
                }
                // Do not interpolate a pressure path from neighboring rays in
                // front of a photosphere. The visible radiance can change
                // by orders of magnitude for a small optical depth error.
                // Keep both world-space integration lattices fixed. Only
                // the continuous energy weights change with disc coverage.
                F disk=iceGrid&&bright?mask(smooth(2.f,6.f,peak),stellar):F(0);
                auto coarse=(chart<1.f)&(disk<1.f);
                if(any(coarse&(finish>start))){
                    auto end=sel(coarse,finish,start);
                    column(d,hi(start,columns.exit(inner,coreChord)),end,pixel,clouds,background,range,incident.screen,cutoff);
                    column(d,start,lo(end,columns.enter(inner,coreChord)),pixel,clouds,background,range,incident.screen,cutoff);
                }
                auto merge=[&](auto a,auto b){return sel(chart>0.f,sel(chart<1.f,mix(a,b,chart),b),a);};
                clouds=merge(clouds,result.source);
                background=merge(background,result.through.x);
                range=merge(range,result.distance);
                if(any(disk>0.f)){
                    const auto solar=beamToStars(beams,camera,screenX,screenY,d,pixel,t,r2,disk);
                    auto combine=[&](auto a,auto b){return sel(disk>0.f,sel(disk<1.f,mix(a,b,disk),b),a);};
                    clouds=combine(clouds,solar.source);
                    background=combine(background,solar.through.x);
                    range=combine(range,solar.distance);
                }
            }
            if(bright&&dynamic&&id==0&&nimbus::water()){
                // A pressure beam averages in-scattered diffuse light
                // over neighboring rays. Its interpolated opacity cannot
                // resolve holes in front of an intense point source.
                pelagic::Medium field{R,tau,seconds,p,light,&eclipse,nimbus::Stack(seconds),pressure,altitude};
                V unused(0);
                F clear=1,moment=0;
                F end=sel(stellar,finish,start);
                // Resolve the part of the detector along the apparent
                // normal of the cloud surface. Only a source seen through
                // the entire atmospheric chord can use these end points.
                const V axis=q*(1.f/sqrtF(hi(1.f,r2)));
                const F du=pixel*(camera?sqrtF(hi(0.f,1.f-sq(dot(axis,V(camera->forward))))):F(1));
                const F footprint=du*hi(0.f,t);
                // A partially occluded detector sees the open part
                // of the column, including below the wide-pupil threshold.
                const F cover=mask(sat(obscured),stellar);
                const auto summit=cover>0.f;
                const F blur=smooth(.00018f,.00072f,footprint)*smooth(.80f,1.10f,out-in);
                const F amount=mask(blur,stellar);
                const F probe=sel(summit,F(1),amount);
                if(beams&&camera&&any(probe>0.f)){
                    const auto lamp=beams->observatory?*beams->observatory:
                        LightTransport::Binary(ephemeris::at(0,seconds));
                    // The foreground already owns the fractional coverage.
                    // Integrate over its exposed interval and normalize by
                    // the power of the star visible on that interval.
                    const F fraction=sat(.5f+(sqrtF(r2)-R-.00779f)/hi(.000001f,footprint));
                    const F pupil=sel(summit,1.f-cover,mix(1.f,fraction,amount));
                    // Resolve the upper edge and transverse variation
                    // together when several pressure knots fit inside the
                    // detector. Outside the cloud shell keep the original
                    // three-tap chromatic solve.
                    constexpr float onset=.0014f,limitPitch=.0030f;
                    constexpr int across=2;
                    const F elevation=sqrtF(r2)-R-.00779f;
                    const F span=.707106781187f*footprint;
                    const F gain=smooth(onset,limitPitch,footprint)*smooth(.020f,.014f,elevation-span)
                        *smooth(-.004f,.0f,elevation+span);
                    const F support=pixel*sqrtF(1.f-(1.f-1.f/(4*across))*sq(gain));
                    const V sx=camera->right,sy=camera->up;
                    const F ax=dot(axis,sx),ay=dot(axis,sy);
                    const F inverse=1.f/sqrtF(hi(1.e-10f,sq(ax)+sq(ay)));
                    const F nx=ax*inverse,ny=ay*inverse;
                    const V tangent=sy*nx-sx*ny;
                    const V radial=sx*nx+sy*ny;
                    // Deform the repeated middle point of a three-point
                    // Gaussian rule into the two inner points of a four-
                    // point rule. Preserve its mass and both even moments.
                    constexpr float m2=1.f/12.f,m4=1.f/80.f;
                    const F small=.169990521792f*gain;
                    const F large=sqrtF((m4-m2*sq(small))/(m2-sq(small)));
                    const F outerMass=.5f*(m2-sq(small))/(sq(large)-sq(small));
                    const F innerMass=.5f-outerMass;
                    const F row[4]{-large,large,-small,small};
                    const F column[4]{outerMass,outerMass,innerMass,innerMass};
                    constexpr float footprintX[across]{-.288675134595f,.288675134595f};
                    constexpr float mass[across]{.5f,.5f};
                    constexpr auto gasPath=radiometry::GasPath::mixture(0);
                    const V beta(float(gasPath.ray[0]),float(gasPath.ray[1]),float(gasPath.ray[2]));
                    const V ozone(float(gasPath.ozone[0]),float(gasPath.ozone[1]),float(gasPath.ozone[2]));
                    const V haze(float(gasPath.aerosol[0]),float(gasPath.aerosol[1]),float(gasPath.aerosol[2]));
                    struct StellarRay{V power=V(0);F energy=0.f,clear=1.f;};
                    auto direction=[&](int k){
                        const F shift=.5f*(1.f-pupil)+row[k%4]*amount*pupil;
                        const V base=axis*(du*shift);
                        const V offset=radial*shift+tangent*(amount*footprintX[k/4]);
                        return sel(probe>0.f,norm(d+mix(base,offset*pixel,gain)),d);
                    };
                    auto integrate=[&](V view,F support,F cutoff,F active){
                        const auto live=active>0.f;
                        const F center=sel(live,-dot(p,view),t);
                        const V closest=p+view*center;
                        const F impact=sel(live,dot(closest,closest),r2);
                        const pelagic::Radial limit(R,altitude,center);
                        const F upper=limit.root(outer,impact);
                        const F bottom=limit.root(inner,impact);
                        const F begin=sel(live,hi(0.f,limit.enter(outer,upper)),start);
                        const F exit=sel(live,limit.exit(outer,upper),end);
                        // Use the physical molecular and cloud path
                        // together on the same tilted direction.
                        const F chord=sqrtF(hi(0.f,sq(R+air)-impact));
                        const F enter=hi(0.f,center-chord);
                        const F length=hi(0.f,center+chord-enter);
                        const F centre=sat((center-enter)/hi(.000001f,length));
                        const F aerosol=particles(closest);
                        constexpr float compression=.672f;
                        const F bias=compression*cube(centre);
                        const F normal=1/(1-compression+bias+compression*cube(1-centre));
                        V tau(0);
                        for(auto knot:daylight::quadrature){
                            const F x=knot.t-centre;
                            const F distance=enter+length*((1-compression)*knot.t+bias+compression*cube(x))*normal;
                            const F ds=length*knot.fine*((1-compression)+3*compression*sq(x))*normal;
                            const F h=hi(0.f,sqrtF(impact+sq(center-distance))-(R+.00779f));
                            const F density=daylight::transmission(h*(1.f/float(gasPath.hm)));
                            const F dust=sq(cube(density))*ds*(1.f+aerosol);
                            const F gas=hi(0.f,1.f-absF(h-.025f)*(1.f/.015f))*ds;
                            tau=tau+(beta*(density*ds)+haze*dust+ozone*gas);
                        }
                        const F energy=maxComp(lamp.linear(view,support,V(0)));
                        const V transmission=daylight::transmission(tau);
                        // The total direct throughput is gas times the two
                        // cloud paths. Stop when that product is below the
                        // radiance budget, including the path already solved.
                        // A contributing tap weighs at least .086. Below
                        // this energy the single-direction fallback may be
                        // needed, so retain its original cloud-only cutoff.
                        const auto resolved=(energy>1.e-6f)&live;
                        const F first=sel(resolved,cutoff/hi(1.e-20f,maxComp(transmission)),cutoff);
                        F lightThrough=1.f,unusedMoment=0.f;
                        if(any(first<1.f))
                            field.column<true>(view,hi(begin,limit.exit(inner,bottom)),exit,support,
                                unused,lightThrough,unusedMoment,nullptr,first);
                        const F second=sel(resolved,first/hi(1.e-15f,lightThrough),first);
                        if(any(second<1.f))
                            field.column<true>(view,begin,lo(exit,limit.enter(inner,bottom)),support,
                                unused,lightThrough,unusedMoment,nullptr,second);
                        return StellarRay{transmission*(energy*lightThrough),energy,lightThrough};
                    };
                    constexpr int width=int(sizeof(F)/sizeof(float)),count=4*across;
                    const F taps=sel(gain>0.f,F(float(count)),sel(amount>0.f,F(3.f),F(1)));
                    const int order=any(gain>0.f)?count:any(amount>0.f)?3:1;
                    V rays[count];
                    for(int k=0;k<order;++k)rays[k]=direction(k);
                    StellarRay samples[count];
                    int index[count*width],used=0;
                    for(int i=0;i<width;i++)if(probe.v[i]>0.f){
                        for(int k=0;k<int(taps.v[i]);k++)index[used++]=k*width+i;
                    }
                    if(!any(stellar&(probe<1.e-30f))){
                        if(used>width){
                            // Similar impact parameters give similar chord
                            // lengths. Process neighboring rays together
                            // and restore each answer to its own detector.
                            F along[count];
                            for(int k=0;k<order;++k)along[k]=dot(p,rays[k]);
                            auto key=[&](int i){return along[i/width].v[i%width];};
                            std::sort(index,index+used,[&](int a,int b){return key(a)<key(b);});
                        }
                        // Pack directions, never coefficients. Each active
                        // detector retains its own cone, integration limits
                        // and maximum permissible radiance error.
                        for(int base=0;base<used;base+=width){
                            V ray;
                            F cone,bound;
                            for(int i=0;i<width;++i){
                                const int idx=index[std::min(base+i,used-1)],lane=idx%width;
                                const auto& original=rays[idx/width];
                                ray.x.v[i]=original.x.v[lane];
                                ray.y.v[i]=original.y.v[lane];
                                ray.z.v[i]=original.z.v[lane];
                                cone.v[i]=support.v[lane];
                                bound.v[i]=cutoff.v[lane];
                            }
                            auto sample=integrate(ray,cone,bound,F(1));
                            for(int i=0;i<width&&base+i<used;++i){
                                const int idx=index[base+i],lane=idx%width;
                                auto& target=samples[idx/width];
                                target.power.x.v[lane]=sample.power.x.v[i];
                                target.power.y.v[lane]=sample.power.y.v[i];
                                target.power.z.v[lane]=sample.power.z.v[i];
                                target.energy.v[lane]=sample.energy.v[i];
                                target.clear.v[lane]=sample.clear.v[i];
                            }
                        }
                    }else for(int i=0;i<order;i++)samples[i]=integrate(rays[i],support,cutoff,probe);
                    F sum=0.f;
                    V ray(0.f);
                    for(int k=0;k<order;++k){
                        const F weight=sel(gain>0.f,column[k%4]*mass[k/4],
                            sel(amount>0.f,k<2?outerMass:k==2?innerMass*2.f:F(0),F(k?0.f:1.f)));
                        sum=sum+weight*samples[k].energy;
                        ray=ray+samples[k].power*weight;
                    }
                    pass=sel((probe>0.f)&(sum>1.e-8f),ray*(1.f/hi(1.e-8f,sum)),V(-1.f));
                    clear=samples[0].clear;
                }else{
                    field.column<true>(d,hi(start,columns.exit(inner,coreChord)),end,pixel,unused,clear,moment,nullptr,cutoff);
                    field.column<true>(d,start,lo(end,columns.enter(inner,coreChord)),pixel,unused,clear,moment,nullptr,cutoff);
                }
                F blend=smooth(2.f,6.f,peak);
                directClear=sel(stellar,sel(blend>.9999999f,clear,mix(background,clear,blend)),background);
            }
        }
        if(id==0){
            F distant=mask(F(1),depth>t+airChord);
            if(fallback)weather.transport(d,light,incident,clouds,background,range);
            if(dynamic)clouds=daylight::root(clouds*(1-background));
            F aerosol=particles(p+d*hi(in,lo(out,t)));
            color=daylight::scatter(R,altitude,p,light,d,t,r2,in,out,distant,celestial,color,clouds,background,range,aerosol,incident.beam,directClear,&pass,land);
            return;
        }
        if(id==4&&dynamic&&ephemeris::enabled()){
            F distant=mask(F(1),depth>t+airChord);
            clouds=daylight::root(clouds*(1-background));
            color=daylight::scatter<4>(R,altitude,p,light,d,t,r2,in,out,distant,celestial,color,clouds,background,range);
            return;
        }
        // Compute molecular and aerosol optical lengths independently.
        // Gauss-Legendre on the clipped segment is symmetric whether the
        // camera or the surface is at the dense end of the column.
        F span=hi(0,out-in);
        F mid=(in+out)*.5f,step=span*.430568156f;
        const F radius=R;
        auto y=[&](F s){return hi(0,sqrtF(r2+sq(t-s))-radius-.0079f);};
        const F a=y(mid-step),b=y(mid+step),c=y(mid-.16999052f*span),e=y(mid+.16999052f*span);
        auto optical=[&](float invHeight){
            return span*(.173927423f*(transmit(a*invHeight)+transmit(b*invHeight))
                +.326072577f*(transmit(c*invHeight)+transmit(e*invHeight)));
        };
        F column=optical(id==1?19.f:id==3?90.f:97.f);
        F aerosols=optical(id==1?57.f:id==3?248.f:360.f);
        // Select the dense part of the column to evaluate sky hue near
        // sunset. The star can remain visible above the local terminator.
        const F nearest=hi(in,lo(t,out));
        const V n=(p+d*nearest)*(1/radius);
        const F solar=dot(n,light);
        const F mu=lo(dot(d,light),1);
        const F horizon=.093f/(.093f+absF(dot(n,d)));
        const F sunward=sat(.5f+.5f*mu);
        const F daylight=smooth(-.141f,.077f,solar);
        const F twilight=smooth(.214f,-.024f,solar);
        const F local=smooth(.111f,.016f,altitude);
        const F sunBehind=1-mu;
        const F phase=.012f/(.012f+sunBehind)+.12f/(.248f+sunBehind);
        const V base=LightTransport::zenith(id),rim=LightTransport::horizon(id);
        const V warmth=V(1,.477f,.239f);
        const F sunset=twilight*(.28f+.68f*sq(sunward));
        const V sun=mix(V(1.0f,.942f,.821f),V(1.32f,.457f,.117f),twilight);
        const V sunsetRim=mix(rim,warmth,sunset);
        const F airMass=id==1?5.8f:id==3?21.f:14.5f;
        F tau=column*airMass+(id==1?9.5f:id==3?48.f:17.f)*aerosols;
        F trans=transmit(tau);
        // Atmospheric scattering brightens against a sunlit sky as the
        // eye adapts. This exposure change never alters surface detail.
        const F elevated=1-transmit(column*72+aerosols*202);
        V sky=mix(base*(.927f+.164f*sq(mu)),sunsetRim,horizon);
        sky=sky+sun*(phase*(.214f+.132f*horizon));
        sky=mix(V(.007f,.019f,.047f)+base*(.07f+.126f*horizon),sky,daylight);
        F adapt=local*daylight;
        F distant=mask(F(1),depth>t+airChord);
        V glow=sky*mix(1-trans,sqrtF(elevated),adapt*distant);
        F starlight=mix(1,.018f+.69f*celestial,adapt*distant);
        V illuminant=color*(starlight*trans);
        // Soft additive scattering from the solar disc. Do not recover
        // the star when a cloud or opaque body blocks it.
        F glare=ephemeris::enabled()?smooth(2.f,6.f,maxComp(color)):
                                     sat(hi(0,maxComp(color)-.76f)*3.f);
        illuminant=illuminant+color*(adapt*distant*(1-celestial)*glare*sqrtF(trans));
        // A daylight object behind the air column contributes linear
        // energy to an already bright sky. Veiling luminance reduces its
        // contrast in every channel, including overlapping ring shadows.
        V irradiance=illuminant*illuminant+glow*glow;
        V through(sqrtF(irradiance.x),sqrtF(irradiance.y),sqrtF(irradiance.z));
        color=mix(illuminant+glow,through,adapt*distant);
        // Attenuate light scattered by cloud only on the part of its path
        // inside the atmosphere. Vacuum before entry contributes no air.
        F cloudRange=range/hi(.001f,1-background);
        F cloudAir=0;
        if(any(background<1.f)){
            F extent=hi(0,lo(out,cloudRange)-in);
            F center=in+extent*.5f;
            F a1=y(center-extent*.430568156f),a2=y(center+extent*.430568156f);
            F a3=y(center-extent*.16999052f),a4=y(center+extent*.16999052f);
            auto segment=[&](float invHeight){
                return extent*(.173927423f*(transmit(a1*invHeight)+transmit(a2*invHeight))
                    +.326072577f*(transmit(a3*invHeight)+transmit(a4*invHeight)));
            };
            F molecular=segment(id==1?19.f:id==3?90.f:97.f);
            F dust=segment(id==1?57.f:id==3?248.f:360.f);
            F head=molecular*airMass+(id==1?9.5f:id==3?48.f:17.f)*dust;
            cloudAir=1-transmit(head);
        }
        color=color*background+mix(clouds,sky*(1-background),cloudAir*daylight);
    }
#else
    ;
#endif
};
}
