#pragma once
#include "parts.hpp"
#include <memory>
#include <mutex>
#include <new>
#include "weather.hpp"
#include "rings.hpp"
#include "ringshine.hpp"
#include "neighbours.hpp"
#include "advection.hpp"
#ifndef PERI_KNOT
#define PERI_KNOT 0
#endif
#ifndef PERI_RAYMAP
#define PERI_RAYMAP 0
#endif
#ifndef PERI_COARSE
#define PERI_COARSE 0
#endif
#ifndef PERI_VIS
#define PERI_VIS 0
#endif
#ifndef PERI_REFINE
#define PERI_REFINE 0
#endif
#ifndef PERI_PERIOD
#define PERI_PERIOD 0
#endif
// Aurelia is an optically thick fluid. The boundary of the simulation
// encloses tenuous haze. There is no sphere material or solid ground.
// 1 unit = 1000 km. Coordinates here are relative to the planet.
namespace peri {
struct Aurelia {
    static constexpr float R=16, top=.214f, bottom=-.113f;
    static constexpr Vec eye={-.512852086f,.260681562f,-.817941233f};
    V o,axis,k,u,v;
    V companion=V(0);
    float mainPower=1,rimPower=0;
    float mainDisc=-1,amberDisc=-1;
    float time;
    double pressureTime;
    float newLighting=0;
    // A pressure knot is staggered over the atmosphere's own clock.
    // The rolling geometry still follows that physical epoch. An
    // accelerated sun must not amplify a tile's scheduling offset.
    static bool accelerated(){
        return atmosphere::OpticalColumns::enabled()&&ephemeris::solarSpeed()>1.;
    }
    static double incidentDate(double time){
        return accelerated()?time+ephemeris::solarOffset():ephemeris::solarTime(time);
    }
    void lightAtTime(double seconds){
        pressureTime=seconds;
        time=float(seconds);
        if(!ephemeris::enabled())return;
        const double date=incidentDate(seconds);
        // The current eye and the staggered pressure samples interleave
        // stellar epochs. Keep only exact dates for this body's lights.
        struct Sample {double date; ephemeris::Light value; bool valid;};
        static thread_local Sample epochs[64]{};
        uint64_t bits;
        std::memcpy(&bits,&date,sizeof bits);
        auto& q=epochs[(bits*11400714819323198485ull)>>58];
        if(!q.valid||q.date!=date)q={date,ephemeris::atSolar(1,date),true};
        const auto& pair=q.value;
        // The arriving C1 field can lag the astronomical epoch even at
        // normal rate. Its direct and diffuse channels belong to the
        // climate solar plate. Reconstruct both stellar paths through
        // the actual condensate at every effective observation time.
        newLighting=atmosphere::OpticalColumns::enabled()?1.f:0.f;
        // Angular beam caches can evaluate the suns at a different
        // physical instant from the surrounding scene. The penumbra
        // must use the same stellar radii as those two incident beams.
        mainDisc=float(pair.mainAngle);amberDisc=float(pair.amberAngle);
        k=lightVector(pair.key);
        companion=lightVector(pair.amber);
        // Existing cloud source terms are in display space. Divide the
        // stellar pair by one shared square-root exposure, preserving
        // their relative physical power through an occultation.
        double second=pair.amberFlux*.112;
        double scale=1./std::sqrt(std::max(.000001,pair.mainFlux+second));
        mainPower=float(pair.mainFlux*scale);
        rimPower=float(second*scale);
    }
    met::Transport travel;
    // Clouds and winds of that moment, as seen from o.
    void carried(double when){
        travel=met::Transport(atmosphere::fields[1],when,std::sqrt(o.x.v[0]*o.x.v[0]+o.y.v[0]*o.y.v[0]+o.z.v[0]*o.z.v[0])-R);
    }
#include "flash.hpp"
    explicit Aurelia(const Camera& c,bool strikes=true):axis(ringAxis()),k(key()),time(c.time),arcs(c,strikes){
        lightAtTime(c.preciseTime());
        V loc=V(c.pos)-V(world[1].pos);
        o=c.nearBody==1?V(float(c.nearEye[0]),float(c.nearEye[1]),float(c.nearEye[2])):loc;
        carried(c.preciseTime());
        u=norm(cross(axis,V(eye)));
        v=cross(V(eye),u);
    }
    struct Column {V tone,flow; F ceiling,crown,dark,wall,heat;};
    struct Cloud {F distance,density,cover;};
    static inline Column blend(const Column& a,const Column& b,F t){
        return {mix(a.tone,b.tone,t),mix(a.flow,b.flow,t),mix(a.ceiling,b.ceiling,t),
                mix(a.crown,b.crown,t),mix(a.dark,b.dark,t),mix(a.wall,b.wall,t),mix(a.heat,b.heat,t)};
    }
    template<class M> static inline Column where(M m,const Column& a,const Column& b){
        return {sel(m,a.tone,b.tone),sel(m,a.flow,b.flow),sel(m,a.ceiling,b.ceiling),
                sel(m,a.crown,b.crown),sel(m,a.dark,b.dark),sel(m,a.wall,b.wall),sel(m,a.heat,b.heat)};
    }
#include "columns.hpp"
    static inline V spin(V p,V center,float width,float strength){
        V d=p-center;
        F a=strength*bell(len(d)/width);
        V tangent=cross(center,p);
        F s=sine(a),c=sine(a+1.57079633f);
        return p+tangent*s+cross(center,tangent)*(1-c);
    }
    // A material parcel has a zonal velocity and a vortex velocity.
    // Backward characteristic for a thin, stratified, rotating cloud deck.
    // Use Cartesian coordinates throughout so the longitude seam is inert.
    inline Column column(V n)const{
        const F latitude=dot(n,axis);
        const F jet=sine(latitude*40.f)+.41f*sine(latitude*87.f)+.37f*sine(latitude*131.f);
        const F rate=.0000085f*time;
        V flow=cross(axis,n)*jet;
        V p;
        const F x=dot(n,u)*(R/1.82f),y=dot(n,v)*(R/1.09f);
        F q=sqrtF(sq(x)+sq(y)+hi(0,-dot(n,V(eye)))*9);
        const F strength=smooth(2.42f,1.10f,q);
        const F angle=(5.47f+.00013f*time)*strength/(1+sq(q)*1.12f);
        F s=sine(angle),c=sine(angle+1.570796327f);
        V cyclonic=(u*(-y*1.82f)+v*(x*1.09f))*(1.13f/(1+sq(q)*1.12f));
        flow=mix(flow,cyclonic,strength);
        p=n+flow*(rate*.35f)+u*((x*c-y*s-x)*(1.82f/R))+v*((x*s+y*c-y)*(1.09f/R));
        p=spin(p,norm(V(-.21f,-.39f,-1)),.094f,-4.92f);
        p=spin(p,norm(V(-.38f,.46f,-.86f)),.082f,-4.21f);
        p=spin(p,norm(V(.8f,.3f,.6f)),.141f,-3.18f);
        p=spin(p,norm(V(.32f,-.53f,.82f)),.177f,5.071f);
        const F conv=noise(p*11.f+V(12,13,71));
        F lat=dot(p,axis);
        const V z=V(dot(p,u),dot(p,v)*.38f+p.z*.62f,lat);
        V st=z*V(12.f,12.f,89.f)+V(conv*.48f,conv*.94f,conv*1.93f);
        const F billow=noise(st);
        const F curl=noise(p*54.f+V(billow*.33f,conv,billow));
        V woven=st*2.15f+V(curl,.65f*billow,curl*.51f);
        const F filament=noise(woven);
        F l=lat+.0176f*conv+.0082f*billow+.004f*curl+.0031f*filament;
        F bands=.36f*sine(38*l)+.22f*sine(70*l)+.14f*sine(177*l)+.086f*sine(376*l);
        F scalar=bands+.391f*billow+.195f*curl+.14f*filament;
        F r=q+strength*(.041f*billow+.027f*curl+.021f*filament);
        F spot=strength*smooth(1.055f,.876f,r);
        F wall=bell(9.4f*(r-1.11f))*strength;
        F heart=bell(5.18f*(r-.626f))*spot;
        F calm=smooth(.442f,.185f,mix(r,q,.73f))*spot;
        F striation=strength*sine(35*r+2.7f*billow+curl);
        F crest=smooth(-.32f,.647f,scalar);
        F cloud=sat(.46f+scalar);
        F h=mix(.055f,.144f,crest)+.013f*filament+.0095f*curl;
        h=mix(h,.17f+.011f*curl,wall);
        h=mix(h,.058f+.032f*heart-.095f*calm+.017f*filament+.009f*striation+.008f*curl,spot);
        V tone=mix(V(.259f,.122f,.092f),V(.962f,.704f,.452f),cloud);
        tone=mix(tone,V(1.15f,1.083f,.962f),.88f*smooth(.149f,.724f,scalar));
        tone=mix(tone,V(.185f,.255f,.353f),.71f*smooth(.53f,.97f,absF(l)));
        tone=mix(tone,V(1.109f,1.038f,.942f),wall);
        V red=mix(V(.534f,.122f,.074f),V(1.191f,.575f,.262f),sat(.548f+.196f*striation+.28f*billow+.25f*filament));
        red=mix(red,V(.187f,.089f,.087f),calm*.84f);
        tone=mix(tone,red,spot);
        return {tone,flow,h,cloud,calm,wall,.85f*heart+.36f*spot+.19f*wall};
    }
    // Locally evaluate the 3D condensation boundary in physical units. A
    // negative distance implies supersaturation. The transition has finite
    // thickness, and the lapse rate increases toward the hot lower deck.
    inline Cloud field(const Column& parcel,V pos,F height,F width,bool light)const{
#if PERI_COARSE
        if(all(height>parcel.ceiling+.049f))
            return {height-parcel.ceiling-.009f,0,.5f};
#endif
        V adv=pos+parcel.flow*(time*.000164f+height*.31f);
        V p=adv*17.24f;
        F a=noise(p+V(51,85,32));
        F b=noise(V(p.z,p.x,p.y)*2.65f+V(a*.65f,a*.19f,a*.47f));
        F e=smooth(.020f,.0038f,width);
        F lift=.024f*a+.012f*b+.0031f;
        if(!light&&any(e>0)
#if PERI_VIS
           &&any(absF(height-parcel.ceiling-lift)<.025f)
#endif
        ){
            V w=adv*137.f+V(a,b,b*.53f);
            F f=noise(w);
            F micro=smooth(.0049f,.00051f,width);
            F detail=.0057f*f;
            if(any(micro>0)){
                F l=noise(V(w.z,w.x,w.y)*2.81f+V(b,a,f));
                F fine=noise(w*7.719f);
                detail=detail+micro*(l*.00218f+.00112f*fine);
            }
            lift=lift+e*(detail-.0019f*absF(b));
        }
        F distance=height-parcel.ceiling-lift;
        F density=smooth(.0039f,-.0158f,distance);
        F core=smooth(-.008f,-.066f,height);
        F body=density*(.77f+.3f*a+.12f*b)+core;
        return {distance,body,sat(.49f+.42f*a+.38f*b)};
    }
    // Shadow rays use the same moving parcel and the same condensate
    // envelope as the eye. Derive incident light and a broader approximation
    // of multiply scattered skylight from two different optical paths.
    inline V lightAt(const Column& parcel,Cloud hit,V pos,F height,F width,F mu,F solar,F ring)const{
        auto cast=[&](float t){
            V sample=pos+k*t;
            F h=len(sample)-R;
            return field(parcel,sample,h,hi(width,.42f*t),true).density;
        };
        F s1=cast(.0049f),s2=cast(.017f),s3=cast(.043f);
        F shade=transmit(1.59f*s1+2.86f*s2+6.04f*s3);
        F diffuse=transmit(.221f*s1+.33f*s2+.52f*s3);
        const F sun=smooth(-.111f,.176f,solar);
        const F hot=smooth(.058f,-.026f,height);
        const F night=smooth(.112f,-.15f,solar);
        const F warm=smooth(.39f,-.018f,solar);
        const F peak=smooth(.054f,.174f,height);
        const F edge=smooth(-.005f,.003f,hit.distance);
        const F phase=.029f/(1.037f-mu)+.062f*sq(mu);
        const F low=.41f+.59f*sat(solar);
        V lamp=mix(V(1.014f,.973f,.894f),V(1.476f,.568f,.245f),warm);
        V volume=mix(parcel.tone,V(.835f,.597f,.438f),.18f)*(1.02f+.142f*hit.cover);
        V milk=mix(volume,V(.972f,.911f,.839f),peak*(.12f+.21f*hit.cover));
        V amb=mix(V(.336f,.33f,.492f),V(.682f,.658f,.689f),peak);
        F ambient=(.292f+.44f*diffuse)*(.42f+.58f*low);
        F silver=phase*shade*(.31f+1.37f*edge);
        V direct=lamp*(low*(.179f+.686f*shade)+silver);
        V c=(milk*(direct+amb*ambient)+V(.023f,.037f,.075f)*(.47f+.58f*diffuse))*sun*(1-.79f*ring);
        V deep=mix(V(.111f,.048f,.072f),V(.80f,.226f,.068f),.55f*parcel.heat+.34f*parcel.dark);
        V glow=deep*(.41f+.486f*hit.cover);
        return (c+volume*(.092f+.042f*night))*(1-.6f*hot)+glow*hot;
    }
#include "convection.hpp"
    IN_GIANT void trace(V d,F pixel,V& color,F& depth)const
#ifdef PART_GIANT
    {
        if(atmosphere::fields[1].valid()){
            volume(d,pixel,color,depth);
            return;
        }
        const F center=-dot(o,d);
        const V atClosest=o+d*center;
        const F radial2=dot(atClosest,atClosest);
        constexpr float envelope=R+top;
        const F chord=sqrtF(envelope*envelope-radial2);
        F start=hi(0,center-chord),end=center+chord;
        const F core=sq(R+bottom)-radial2;
        end=sel((core>0)&(center>0),center-sqrtF(core),end);
        end=lo(end,depth);
        auto active=(end>start);
        if(!any(active))return;
        const F mu=lo(dot(d,k),1);
        F range=start;
        V initial=norm(o+d*start);
        V sum(0);
        F remain=mask(1,active),opacity=0;
        F first=depth;
        F rings=ringsim::shadow(initial,k,start*pixel*(1.f/16));
#if PERI_RAYMAP && defined(__AVX512F__)
        Columns profile;
        if(any(active&(start<1.6f)))profile.initialize(*this,d,start,initial);
#endif
#if PERI_KNOT
        // Bound the *tangential* spacing of meteorological samples. The
        // multiscale condensation terms still run on the original rays.
        const F dT=(PERI_KNOT*.001f)/hi(.108f,sqrtF(1-sq(dot(initial,d))));
        const F invDT=1/dT;
        F knot=start;
        Column here=column(initial),next=column(norm(o+d*(start+dT)));
#endif
#if PERI_PERIOD
        V last(0);
        F seen=0;
#endif

        for(int i=0;i<42;i++){
            auto live=(remain>.0031f)&(range<end);
            if(!any(live))break;
            F width=hi(.000018f,range*pixel);
            V pos=o+d*range;
            const F radius=len(pos);
            const F h=radius-R;
            const V up=pos*(1/radius);
            const F solar=dot(up,k);
#if PERI_KNOT
            auto advance=(range>knot+dT)&live;
            if(any(advance)){
                F interval=hi(1,floorF((range-knot)*invDT));
                Column prev=next;
                auto skipped=(interval>1)&advance;
                if(any(skipped))prev=where(skipped,column(norm(o+d*(knot+interval*dT))),prev);
                knot=sel(advance,knot+interval*dT,knot);
                here=where(advance,prev,here);
                next=where(advance,column(norm(o+d*(knot+dT))),next);
            }
            const Column parcel=blend(here,next,sat((range-knot)*invDT));
#elif PERI_RAYMAP && defined(__AVX512F__)
            Column parcel;
            if(any(live&(start<1.6f))){
                const F accept=lo(smooth(1.6f,.68f,start),smooth(15.f,12.f,(range-start)*profile.scale));
                parcel=profile.sample(range);
                if(any((accept<1)&live))parcel=blend(column(up),parcel,accept);
            }else parcel=column(up);
#else
            const Column parcel=column(up);
#endif
            Cloud cloud=field(parcel,pos,h,width,false);
            // Distance-aware marching. Thin edges are never skipped by
            // an orbital pixel's footprint. A hard ceiling bounds work
            // inside a dense region, transparency controls early exit.
            F gap=cloud.distance;
            F step=lo(.054f,hi(.00282f+lo(.0041f,width*.16f),gap*.70f));
#if PERI_REFINE
            step=hi(PERI_REFINE*.0001f,step);
#endif
            step=mask(lo(step,hi(0,end-range)),live);
            F haze=.082f+.72f*smooth(.211f,.047f,h)+4.91f*smooth(.081f,-.014f,h);
            F clear=smooth(top,.175f,h);
            haze=haze*clear;
            F fog=transmit(step*haze);
            F hot=smooth(.073f,-.014f,h);
            F sun=smooth(-.161f,.27f,solar)*(1-.76f*rings);
            F phase=.021f/(1.016f-mu);
            V mist=mix(V(.025f,.03f,.061f),V(.813f,.48f,.25f),sun);
            mist=mist+V(1.336f,.863f,.429f)*(sun*phase);
            mist=mix(mist,V(.46f,.125f,.041f),hot*.661f);
            F veil=remain*(1-fog);
            sum=sum+mist*veil;
            opacity=opacity+veil;
            remain=remain*fog;
            auto cloudy=(cloud.density>.0001f)&live;
            if(any(cloudy)){
#if PERI_PERIOD
                auto refresh=(cloud.density>.0001f)&(range+1>seen)&live;
                if(any(refresh)){
                    V a=lightAt(parcel,cloud,pos,h,width,mu,solar,rings);
                    last=sel(refresh,a,last);
                    seen=sel(refresh,range+1+.001f*PERI_PERIOD,seen);
                }
                const V tint=last;
#else
                V tint=lightAt(parcel,cloud,pos,h,width,mu,solar,rings);
#endif
                F through=sel(cloudy,transmit(step*cloud.density*236.f),F(1));
                F absorb=remain*(1-through);
                sum=sum+tint*absorb;
                opacity=opacity+absorb;
                remain=remain*through;
            }

            // A neighbouring cloud must never change this ray's haze depth.
            first=sel(live&(first>range)&(opacity>.44f),range,first);
            range=range+step;
        }
        // At tangent angles a ray can remain in very dilute gas for many
        // kilometres. Integrate residual molecular haze to the exit.
        F residual=hi(0,end-range);
        const F day=smooth(-.146f,.32f,dot(initial,k));
        const F extinction=sel((core>0)&(center>0)&(depth>center-sqrtF(core)),F(0),transmit(residual*.38f));
        V endTone=mix(V(.016f,.021f,.046f),V(.711f,.454f,.296f),day);
        const F farDye=remain*(1-extinction);
        sum=sum+endTone*farDye;
        opacity=opacity+farDye;
        const F shoulder=hi(0,maxComp(sum)-.78f);
        V bright=sum*((.78f+shoulder/(1+3.1f*shoulder))/(.78f+shoulder));
        color=bright+color*sat(1-opacity);
        depth=first;
    }
#else
    ;
#endif
};
}
