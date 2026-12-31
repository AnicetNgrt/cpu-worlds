#pragma once
#include "parts.hpp"
// Scattering in the two suspended particle populations. The diffuse
// mass transport uses a reduced extinction for the unresolved forward
// lobe. The brightest paths resolve refraction in hexagonal ice Ih.
namespace peri::glaciology {
struct Crystals {
    bool on=false;
    V up,glow{0};
    F elevation,altitude,light,sun,crystal,drift,height,quiet;
    F grazing,orientation,transition;
    IN_LOFT void init(const Camera& c,const geo::Frame& f)
#ifdef PART_LOFT
    {
        if(!valid()||f.clearance>14500.f)return;
        up=V(f.up);
        auto u=sample(up,c.preciseTime());
        if(polarLight::active())glow=polarLight::down(up,up,up,0,0,c.time);
        elevation=dot(up,key());
        altitude=hi(0,f.clearance);
        light=geo::skylight::direct(f,up,F(f.level)+hi(671.f,altitude),V(0));
        sun=smooth(-.097f,.28f,elevation);
        F warm=smooth(231.f,271.f,u.temperature);
        F top=smooth(14500.f,7100.f,altitude);
        transition=top;
        crystal=u.crystal*(15.6f*top);
        drift=u.drift*(.791f*top);
        height=785.f+750.f*sqrtF(sat(u.discharge*.127f))+195.f*u.pressure;
        quiet=(1-.67f*warm)*(.27f+.73f*smooth(.031f,.008f,u.drift));
        auto gust=airflow::sample(4,up,c.preciseTime());
        F shear=absF(gust.w)*.34f+sqrtF(sq(gust.u)+sq(gust.v))*.031f;
        orientation=1/(1+sq(shear));
        grazing=transmit((drift+crystal)/sqrtF(sq(elevation)+.000763f));
        on=true;
    }
#else
    ;
#endif
    // Fits to finite equant prisms traced to 32 interfaces, including
    // unpolarized Fresnel weights. The two paths cross side-side and
    // side-base faces respectively. Angular coordinates are linearized
    // in the cosine about the minimum deviation in each spectral band.
    static inline V rings(F mu,F pixel){
        F spread=lo(1.8f,hi(1.f,pixel*180.f));
        auto phase=[&](float x0,float scale,float a,float b,float c,float d,float e,float f,float g,float h){
            F x=(x0-mu)*scale;
            F z=hi(0,x+c);
            F gate=sat(.5f+((x+a)*(1.f/b)-.5f)/spread);
            gate=sq(gate)*(3-2*gate);
            return gate*smooth(h,g,x)*d/(1+z*(e+z*f));
        };
        V response(0);
        if(any((mu<.938f)&(mu>.714f))){
            response=V(
                phase(.929211692f,155.042915f,.52888579f,1.0419028f,-.14944502f,15.380099f,.37351153f,.033903904f,.57443259f,31.364782f),
                phase(.927935152f,153.714446f,.5270309f,1.0323582f,-.1449083f,14.984803f,.34655794f,.044745221f,3.7787495f,31.35057f),
                phase(.925996122f,151.763624f,.52692367f,1.0313837f,-.15029609f,14.55134f,.34266507f,.043433859f,3.7966945f,31.312736f));
        }
        if(any((mu<.721f)&(mu>.448f))){
            response=response+V(
                phase(.703329491f,80.6001985f,.52335437f,1.0548563f,-.10761457f,1.9881655f,.15960677f,.03549655f,3.459124f,18.583112f),
                phase(.696380919f,79.8355666f,.52193005f,1.0453118f,-.098054432f,1.8753984f,.14542595f,.038465799f,3.6372172f,18.500107f),
                phase(.685672420f,78.7126978f,.52350864f,1.0337698f,-.16673154f,1.6989714f,.13351745f,.041275538f,3.7662595f,18.315355f));
        }
        return response;
    }
    // Horizontally oriented plates. Conservation of vertical wave
    // number changes the effective index of the 60 degree prism in
    // the horizontal plane. The limiting azimuth therefore moves
    // outward with solar elevation. Small tilts give a finite width.
    inline V plates(F y,F mu)const{
        F altitude=y-elevation;
        F align=1/(1+sq(altitude/(.011f+.022f*(1.f-quiet))));
        F ce=hi(.00001f,1-sq(elevation));
        F azimuth=(mu-y*elevation)/sqrtF(hi(.00001f,ce*(1-sq(y))));
        auto dog=[&](float eta){
            F t=.25f*(eta*eta-sq(elevation))/ce;
            F cosine=(.5f-t)+1.7320508f*sqrtF(sat(t*(1-t)));
            F x=cosine-azimuth;
            F filter=smooth(-.021f,.0057f,x)/(1+sq(hi(0,x)*17.3f));
            return filter*align*smooth(.99f,.71f,t);
        };
        V dogs=V(dog(1.3080f),dog(1.3106f),dog(1.3145f))*orientation;
        // A basal reflection requires an almost vertical half vector.
        F tilt=sat(1.f-.5f*sq(altitude)/hi(.000001f,1.f-mu));
        F pillar=1/sq(1+tilt*179.f);
        return (dogs*17.84f+V(.91f,.86f,.78f)*(16.8f*pillar))*sq(quiet);
    }
    static inline F column(F span,F up,F high,F height){
        // Integrate an exponential profile over a sloped interval.
        // The small-argument ratio stays finite on a flat horizon.
        F b=hi(0,high+up*span);
        F x=absF(high-b)*(.25f/height);
        F p=1+x*(.48f+.235f*x);
        F r=1/(1+x*p);
        F weight=.25f*(1+r)*(1+sq(r))*p*r;
        F value=pow4(transmit(lo(high,b)*(.25f/height)));
        return value*weight*span/height;
    }
    inline void apply(V d,F depth,F pixel,V& color)const{
        F y=dot(up,d);
        F span=lo(47000.f,depth*1.e6f);
        F a=crystal*column(span,y,altitude,height);
        F b=drift*column(span,y,altitude,F(416));
        F t=a+b;
        F tr=pow4(transmit(t*.25f));
        F mu=dot(d,key());
        F spot=hi(.003f,1.552f-1.486f*mu);
        F forward=.45f/(spot*sqrtF(spot));
        V day=V(.970f,.958f,.916f)*(light*grazing);
        V ambient=V(.003f,.006f,.011f)*nightfall::left(F(elevation))+V(.124f,.219f,.382f)*sun;
        V source=ambient+glow*.411f+day*(.063f+.082f*forward);
        if(any(mu>.448f)){
            V phase=rings(mu,pixel);
            if(any(absF(y-elevation)<.33f))phase=phase+plates(y,mu)*smooth(.33f,.21f,absF(y-elevation))*smooth(.448f,.592f,mu);
            F clean=.554f*quiet*a/hi(.000001f,t);
            source=source+phase*day*(clean*.25f);
        }
        V intensity=color*color*tr+source*(1-tr);
        // Preserve hues in the upper shoulder, including where the
        // dispersed halo crosses the broad solar aureole.
        F peak=maxComp(intensity);
        F excess=hi(0.f,peak-.556f);
        F gain=(peak-excess+excess/(1.f+2.157f*excess))/hi(.000001f,peak);
        intensity=intensity*mix(F(1),gain,transition);
        color=V(sqrtF(intensity.x),sqrtF(intensity.y),sqrtF(intensity.z));
    }
};
}
