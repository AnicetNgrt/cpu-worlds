#pragma once
#include "skyenergy.hpp"
#include "atmosphere-transit.hpp"
#include "film.hpp"
// The Pelagos air column. All quantities are per scene unit (1,000 km).
// The finite main star illuminates the curved shell through a static
// transmission field. The view integral clips to either ship or terrain
// geometry and treats an advected cloud as a partial occluder at its
// extinction centroid. There is no screen history or pixel-indexed noise.
#ifdef __AVX512F__
// Static radiometric programs for the zero-height Lambertian boundary.
// No dependence on pixel, view identifier, screen dimensions or angular bins
// outside the existing atmosphere tables. Dynamic and high-altitude callers
// elsewhere keep using the general column and energy equations.
namespace peri::radiometry {
template<int body> struct Floor90 {
    static_assert(body==0 || body==4);
    static constexpr Vec albedo = body==4 ? Vec{.639f,.728f,.772f} : Vec{.122f,.168f,.114f};
    static constexpr unsigned lamp = (body==4 ? data::p4::reflection : data::p0::reflection)[data::ny];
    static constexpr float returnFactor(unsigned code,float reflectance){
        float x=float(code&1023);
        return 1.f-((x*x)*(1.f/(1023.f*1023.f)))*reflectance;
    }
    static constexpr Vec divisor{
        returnFactor(lamp,albedo.x),returnFactor(lamp>>10,albedo.y),returnFactor(lamp>>20,albedo.z)
    };
    static_assert(lamp<(1u<<30));
    static constexpr auto atlas=body==4?data::p4::light:data::p0::light;
    static constexpr int row=data::nx*data::ny;
    static_assert(atlas[row]==0 && atlas[row+1]==0 && atlas[row+2]==0);
    struct Answer {V key,rim;};
    // A hit needs equality of both actual inputs in all 16 lanes. Cache only
    // unweighted, pre-transit returns. Both fluxes and occultation remain live.
    struct Constant {
        float a,b;
        Vec key,rim;
        bool present;
    };
    static inline thread_local Constant last{};
    static inline bool same(F x,float y){
        return all(_mm512_cmpeq_epi32_mask(_mm512_castps_si512(x.v),_mm512_castps_si512(F(y).v)));
    }
    static inline Vec scalar(V x){return {x.x.v[0],x.y.v[0],x.z.v[0]};}
    // At h=0, cut=0, v=0, so no higher row contributes to either
    // interpolant. Every row value is finite and nonnegative.
    template<int source> static inline V beam(const GasPath& path,F mu){
        constexpr int nx=GasPath::nx;
        constexpr float step=GasPath::step,disk=GasPath::disk;
        constexpr float extent=1.f+step/(1.f+disk);
        F d=hi(0,mu+disk);
        if(!any(d>0))return V(0);
        F x=lo(nx-1,d/(d+step)*(nx-1)*extent);
        F i=lo(nx-2,floorF(x));
        V q;
        if(same(i,i.v[0])){
            const auto& c=path.decoded[source][int(i.v[0])];
            q=V(c.start)+V(c.delta)*(x-i);
        }else{
            const unsigned* row=path.ray[source];
            I k=toI(i);
            q=mix(Coefficients::unpack(row,k),Coefficients::unpack(row+1,k),x-i);
        }
        q=q*(1.f/1023);
        return q*q;
    }
    static inline V surface(const Coefficients& energy,F mu){
        constexpr int n=data::nx,plane=n*data::ny;
        F x=Coefficients::angle(mu);
        F i=lo(n-2,floorF(x));
        V q;
        if(same(i,i.v[0])){
            const auto& c=energy.grid->surface[int(i.v[0])];
            q=V(c.start)+V(c.delta)*(x-i);
        }else{
            I k=toI(i);
            V a=Coefficients::unpack(energy.a+plane,k);
            V b=Coefficients::unpack(energy.a+plane+1,k);
            q=mix(a*a,b*b,x-i);
        }
        return q*(.5f/(1023.f*1023.f));
    }
    template<int source> static inline V lampSource(const GasPath& path,const Coefficients& energy,F mu){
        // angle(-.25) is the lowest surface knot. Its first two
        // adjacent intervals evaluate to zero for both materials.
        if(all(mu<-.25f))return V(0);
        V upper=surface(energy,mu);
        if(any(mu>0))upper=upper+beam<source>(path,mu)*hi(0,mu);
        V intensity=V(albedo)*upper;
        return V(intensity.x/divisor.x,intensity.y/divisor.y,intensity.z/divisor.z);
    }
    static inline Answer run(const GasPath& path,const Coefficients& energy,F a,F b){
        if(last.present && same(a,last.a) && same(b,last.b))return {V(last.key),V(last.rim)};
        if(!all((absF(a)<2)&(absF(b)<2))){
            const auto light=path.both(0,a,b);
            return {energy.lampSource(a,V(albedo),light.key),energy.lampSource(b,V(albedo),light.rim)};
        }
        Answer r{lampSource<0>(path,energy,a),lampSource<1>(path,energy,b)};
        if(same(a,a.v[0]) && same(b,b.v[0]))last={a.v[0],b.v[0],scalar(r.key),scalar(r.rim),true};
        return r;
    }
};
} // namespace peri::radiometry
#endif
namespace peri::daylight {
constexpr float sea=.00779f,cap=.143f-sea;
constexpr float H=.0087f,A=.00145f;
inline F transmission(F x){
    // Split exp(-x) at binary powers. The residual is positive and
    // bounded by log(2), well inside the fifth-order expansion. The last
    // factor makes both ends of a power meet: nothing lets more than all through.
    F e=hi(-123.f,lo(0,x*(-1.442695040888963f)));
    F q=floorF(e),f=(e-q)*.69314718056f;
#ifdef __AVX512F__
    F scale=_mm512_castsi512_ps(muli(toI(q+127),8388608));
#else
    F scale=_mm512_castsi256_ps(muli(toI(q+127),8388608));
#endif
    return scale*(1+f*(1+f*(.5f+f*(.1666666667f+f*(.0416666667f+f*.0094f)))));
}
// What air of depth x takes away, 1-exp(-x), and that as a share of x. The
// difference from one is noise where the air is thin: there a series.
inline F thinly(F x){return 1-x*(.5f-x*(.1666666667f-x*.0416666667f));}
inline F taken(F x){x=hi(0,x);return sel(x>.05f,1-transmission(x),x*thinly(x));}
inline F takenShare(F x){x=hi(0,x);return sel(x>.05f,(1-transmission(x))/hi(.05f,x),thinly(x));}
inline V taken(V t){return V(taken(t.x),taken(t.y),taken(t.z));}
inline V takenShare(V t){return V(takenShare(t.x),takenShare(t.y),takenShare(t.z));}
inline V transmission(V t){return V(transmission(t.x),transmission(t.y),transmission(t.z));}
inline V root(V t){return V(sqrtF(t.x),sqrtF(t.y),sqrtF(t.z));}
inline const radiometry::GasPath& sun(float){
    return radiometry::solar<0>();
}
struct Point {float t,coarse,fine;};
constexpr Point quadrature[]={
    {0.007957319953f,0.000000000000f,0.021291018376f},
    {0.046910077031f,0.118463442528f,0.057616658311f},
    {0.122916636715f,0.000000000000f,0.093400398278f},
    {0.230765344947f,0.239314335250f,0.120520169615f},
    {0.360184793419f,0.000000000000f,0.136424900956f},
    {0.500000000000f,0.284444444444f,0.141493708929f},
    {0.639815206581f,0.000000000000f,0.136424900956f},
    {0.769234655053f,0.239314335250f,0.120520169615f},
    {0.877083363285f,0.000000000000f,0.093400398278f},
    {0.953089922969f,0.118463442528f,0.057616658311f},
    {0.992042680047f,0.000000000000f,0.021291018376f}
};
// The same pixel can include a dry bank, an open channel and the sea.
// Track the dry fractions of area and linear surface power separately.
// Only a matching foreground hit can use the record at the detector.
struct LandSample {
    F range=0.f,area=0.f;
    V part=V(0);
    float horizon=1.f;
    V develop(V radiance,V surface,V path,V through,F clear,F height,
              F solar,F exit,F distant)const{
        constexpr auto gas=radiometry::GasPath::mixture(0);
        // Keep low-sun chromaticity while the slant blue optical
        // depth exceeds one. A short ray samples little of the column.
        constexpr float depth=float(gas.ray[2]*gas.hm);
        F day=smooth(0.f,depth,solar);
        F open=mask(sat(clear)*day*horizon,(area>0.f)&(absF(exit-range)<1.e-12f)&(distant<.5f));
        if(!any(open>0.f))return radiance;
        const F column=taken(height*(1.f/float(gas.hm)));
        F amount=open*column*sat(dot(through,V(.2126f,.7152f,.0722f)));
        // In the daylight white balance of Iris::developNeutral,
        // restore the bank's original luminance after removing part
        // of its airlight. The vapour and wet powers cancel identically.
        using White=radiometry::Daylight;
        const V observer(.2126f/White::red,.7152f/White::green,.0722f/White::blue);
        V land=surface*part,veil=path*area;
        const F bed=dot(land,observer),air=dot(veil,observer);
        // The air that sends this light to the eye has taken the same blue out of the land's. Who looks past the
        // one must give back the other, or white snow comes out cream and brown land orange.
        const V whole(land.x/hi(.02f,through.x),land.y/hi(.02f,through.y),land.z/hi(.02f,through.z));
        const V own=whole*(bed/hi(1.e-12f,dot(whole,observer)));radiance=radiance+(own-land)*amount;land=mix(land,own,amount);
        F scale=amount/hi(1.e-12f,bed+(1.f-amount)*air);
        V change=(land*air-veil*bed)*scale;
        return sel(amount>0.f,radiance+change,radiance);
    }
};
template<int body=0>
inline V scatter(float R,float altitude,V p,V light,V d,F t,F r2,F enter,F exit,
                 F distant,F celestial,V background,V clouds,F clear,F moment,F aerosol=0,F beamTransfer=1,F directClear=-1,const V* pass=nullptr,const LandSample* sample=nullptr,V* surfacePass=nullptr){
    static_assert(body==0||body==4);
    constexpr auto gasPath=radiometry::GasPath::mixture(body);
    constexpr float sea=body==0?.00779f:.00741f,H=float(gasPath.hm);
    static_assert(body==0||H>0);
    const auto& table=radiometry::solar<body>();
    F span=hi(0,exit-enter);
    V tau(0),cold(0),air(0);
    F k=dot(p,light);
    F c=lo(1,hi(-1,dot(d,light)));
    const V companion=sunlight();
    F amberK=dot(p,companion),amberC=lo(1,hi(-1,dot(d,companion)));
    const auto lit=(hi(k+enter*c,k+exit*c)>-2.8f)|(hi(amberK+enter*amberC,amberK+exit*amberC)>-2.8f);
    const bool behind=!any(lit);
    auto rayleigh=[](F mu){return .75f*(1+sq(mu));};
    constexpr float ahead=body==4?.85f:.74f;      // crystals of ice turn light less than sea haze: white round the sun, blue away from it
    constexpr float turned=body==4?1.f-ahead:1.f;      // so of the light that comes from all sides, most of it up from the snow, they send little back down
    auto phase=[](F mu){
        F x=(1.f+ahead*ahead)-(2.f*ahead)*mu;
        return (1.f-ahead*ahead)/(x*sqrtF(x));
    };
    F rayPhase=rayleigh(c),miePhase=phase(c);
    F amberRay=rayleigh(amberC),amberMie=phase(amberC);
    const V beta(float(gasPath.ray[0]),float(gasPath.ray[1]),float(gasPath.ray[2]));
    const V ozone(float(gasPath.ozone[0]),float(gasPath.ozone[1]),float(gasPath.ozone[2]));
    const V haze(float(gasPath.aerosol[0]),float(gasPath.aerosol[1]),float(gasPath.aerosol[2]));
    const V single=body==4?haze*.985f:V(3.42f);
    F nearest=hi(enter,lo(exit,t));
    F zenith=dot(p+d*nearest,light)*(1/R);
    F second=dot(p+d*nearest,companion)*(1/R);
    F day=smooth(-.141f,.077f,zenith);

    const radiometry::Coefficients energy(body);
    const V primary=radiometry::primary(),amber=radiometry::amber();
    // A fully dark long chord accumulates extinction alone. Short
    // segments and mixed packets retain their usual surface source.
    F full=smooth(0.001f,0.009f,span);
    const radiometry::AtmosphereTransit* visit=nullptr;
    if constexpr(body==0)visit=radiometry::AtmosphereTransit::get(ephemeris::time());
    V bounce(0),keyGround(0),rimGround(0);
    if(!behind||!all(full>.9999999f)){
#ifdef __AVX512F__
        const auto floorPair=radiometry::Floor90<body>::run(table,energy,zenith,second);
        V keyBounce=floorPair.key,rimBounce=floorPair.rim;
#else
        V floor=body==4?V(.639f,.728f,.772f):V(.122f,.168f,.114f);
        const auto floorLight=table.both(0,zenith,second);
        V keyBounce=energy.lampSource(zenith,floor,floorLight.key);
        V rimBounce=energy.lampSource(second,floor,floorLight.rim);
#endif
        keyGround=keyBounce*primary;rimGround=rimBounce*amber;
        bounce=keyGround+rimGround;
    }
    auto source=[&](F s,F h,F mu,F ray,F dust){
        F rim=(amberK+s*amberC)/(R+sea+h);
        const auto disks=table.both(h,mu,rim);
        V main=primary,secondary=amber,ground=bounce;
        if(visit){
            auto through=visit->at(p+d*s);
            main=main*through.key;secondary=secondary*through.rim;
            ground=keyGround*through.key+rimGround*through.rim;
        }
        V lamp=disks.key*main;
        V fill=disks.rim*secondary;
        // Clear-air mean incident energy of scattered orders 1..18
        // and the return from a Lambertian surface. The angular phase
        // functions have unit mean so the higher orders enter as 4J.
        radiometry::Coefficients::Position a(energy,h,mu),b(energy,h,rim);
        V diffuse=(a.read<0>(energy.a)*main+b.read<0>(energy.a)*secondary
                   +a.reflected<0>(energy.b)*ground)*4.f;
        V gas=beta*ray;
        V spray=single*dust;
        return (gas*rayPhase+spray*miePhase)*lamp+(gas*amberRay+spray*amberMie)*fill+
               (gas+spray*turned)*diffuse;
    };
    F cover=1-clear;
    F cluster=moment/hi(.00001f,cover);
    // Pelagos has a short marine aerosol scale, while suspended
    // crystals on Glacia extend through a much thicker column.
    auto particles=[&](F h,F density){
        if constexpr(body==0)return sq(cube(density));
        return transmission(h*(1.f/float(gasPath.ha)));
    };
    // For short unobstructed segments a midpoint source and an
    // integrated absorption factor converge to the long path solver.
    if(any(full>0)){
        F centre=sat((t-enter)/hi(.000001f,span));
        F compression=0.672f;
        F bias=compression*cube(centre);
        F norm=1/(1-compression+bias+compression*cube(1-centre));
        F previous=enter;
        F high=smooth(.26f,.71f,span);
        bool refine=any(high>0);
        // The odd nodes form a five-point Gauss rule, nested in an
        // eleven-point Kronrod rule. Fade in the other six weights
        // along long grazing chords without disturbing the phase.
        int stride=refine?1:2;
        for(int i=stride-1;i<int(sizeof(quadrature)/sizeof(Point));i+=stride){
            const auto& q=quadrature[i];
            F weight=mix(q.coarse,q.fine,high);
            // Cubically warp toward the deepest point of the chord. A
            // single continuous map works above, inside and below the layer.
            F a=q.t-centre;
            F s=enter+span*((1-compression)*q.t+bias+compression*cube(a))*norm;
            F ds=span*weight*((1-compression)+3*compression*sq(a))*norm;
            F h=hi(0,sqrtF(r2+sq(t-s))-(R+sea));
            F sun=(k+s*c)*(1/(R+sea+h));
            F density=transmission(h*(1/H));
            F ray=density*ds;
            F dust=particles(h,density)*ds*(1+aerosol);
            F gas=hi(0,1-absF(h-.025f)*(1/.015f))*ds;
            V ext=beta*ray+haze*dust+ozone*gas;
            if(behind){
                F front=sat((cluster-previous)/hi(.000001f,ds));
                cold=cold+ext*front;
                tau=tau+ext;
                previous=previous+ds;
                continue;
            }
            V through=transmission(tau+ext*.5f);
            V xx=ext*ext;
            through=through*(V(1)+xx*(V(.04166666667f)+xx*.00052083333f));
            V amount=source(s,h,sun,ray,dust);
            F front=sat((cluster-previous)/hi(.000001f,ds));
            air=air+through*amount*(V(1)*(clear+cover*front)+ext*(.5f*cover*front*(1-front)));
            cold=cold+ext*front;
            tau=tau+ext;
            previous=previous+ds;
        }
        // The first angular knot still carries faint high-altitude light.
        // Apply the same dark-chord limit to each ray in a mixed packet
        // before blending the independent short-path approximation.
        air=mask(air,lit);
    }
    if(!all(full>.9999999f)){
        F s=(enter+exit)*.5f;
        F h=hi(0,sqrtF(r2+sq(t-s))-(R+sea));
        F sun=(k+s*c)*(1/(R+sea+h));
        F density=transmission(h*(1/H));
        F ray=density*span;
        F dust=particles(h,density)*span*(1+aerosol);
        F gas=hi(0,1-absF(h-.025f)*(1/.015f))*span;
        V ext=beta*ray+haze*dust+ozone*gas;
        V amount=source(s,h,sun,ray,dust);
        F front=sat((cluster-enter)/hi(.000001f,span));
        V trans=V(1)-ext*.5f+ext*ext*(1.f/6);
        V light=amount*trans*(V(1)*(clear+cover*front)+ext*(.5f*cover*front*(1-front)));
        auto blend=[&](V a,V b){return sel(full>0,sel(full>.9999999f,b,mix(a,b,full)),a);};
        tau=blend(ext,tau);
        cold=blend(ext*front,cold);
        air=blend(light,air);
    }
    // One radiance convention from the ground to vacuum. A white
    // Lambertian surface under unit normal irradiance has radiance
    // 1/pi. The phase functions have unit spherical mean, so the
    // direct scattering source in these units carries a factor 1/4.
    // The sensor white point is the primary star. The visibility of
    // faint stars depends on light reaching this ray, never altitude.
    F eye=smooth(.003f,.149f,air.y);
    // Normal catalogue highlights can exceed display white. Only
    // preserve a stellar image at the physical photosphere scale.
    F glare=ephemeris::enabled()?smooth(2.f,6.f,maxComp(background)):
                                sat((maxComp(background)-.76f)*3.f);
    const bool linear=meter::linear();
    F stars=linear&&ephemeris::travelling()?F(1):mix(1.f,.018f,eye*distant*(1-celestial)*(1-glare));
    F through=sel(directClear>-.000001f,directClear,clear);
    const V direct=transmission(tau);
    if(surfacePass)*surfacePass=sel(span>0.f,direct*through,V(1.f));
    V surface=background*background*direct*(through*sq(stars));
    if constexpr(body==0)if(pass&&any(pass->x>-.5f)){
        const F weight=smooth(2.f,6.f,maxComp(background));
        const V attenuation=mix(direct*clear,*pass,weight);
        if(surfacePass)*surfacePass=sel((span>0.f)&(pass->x>-.5f),attenuation,*surfacePass);
        surface=sel(pass->x>-.5f,background*background*attenuation*sq(stars),surface);
    }
    V vapour=clouds*clouds*transmission(cold)*(1/hi(.00001f,cover));
    // The photometric sensor applies the daylight white point once.
    V scattered=linear?air*.25f:air*V(0.25000000f,0.26500000f,0.29700000f);
    F share=.146f+.849f*pow4(sat(c));
    scattered=scattered*(V(1)+V(1.122f,1.016f,.817f)*(share*(beamTransfer-1.f)));
    // Surface, vapour and air are radiances in the same transport space.
    // The scattering integral also supplies light to reflective materials.
    if(linear){
        V radiance=surface+vapour+scattered;
        if constexpr(body==0)if(sample){
            F height=(R+altitude)-sqrtF(r2+sq(t-exit));
            radiance=sample->develop(radiance,surface,scattered,direct,clear,height,zenith,exit,distant);
        }
        return sel(span>0,root(radiance),background);
    }
    // Surface and condensed water are already encoded by their
    // material response. Unroll the same fixed luminance response,
    // add the molecular radiance and expose once, with no camera-side
    // auto-exposure. H(q)=q+Cq/(b+q) has an analytic positive inverse.
    auto roll=[](F x){
        F y=hi(x-.41f,0.f);
        return x-y*(y/(.698f+y));
    };
    V base=surface+V(roll(vapour.x),roll(vapour.y),roll(vapour.z));
    V sensor(.2126f,.7152f,.0722f);
    constexpr float b=.074f,C=body==0?.094f:.26f;
    F y=dot(base,sensor);
    F shift=y-(b+C);
    F incident=hi(0,(shift+sqrtF(sq(shift)+4*b*y))*.5f);
    F gainIn=1+C/(b+incident);
    F gainOut=1+C/(b+incident+dot(scattered,sensor));
    return sel(span>0,root(base*(gainOut/gainIn)+scattered*gainOut),background);
}
} // namespace peri::daylight
