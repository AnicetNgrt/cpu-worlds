#pragma once
#include "fields.hpp"
#include "riparian.hpp"
#include "life-store.hpp"
#include "land-plants.hpp"
#include "inventory.hpp"
#include "blade-measure.hpp"
namespace peri::geo {
#include "ecology.hpp"
#include "alluvial.hpp"
#include "stand-space.hpp"
#include "heath.hpp"
#include "plant-community.hpp"
#include "crown-population.hpp"
#include "regrowth.hpp"
#include "sediment.hpp"
// Use the terrain's double-precision phase anchors. Remove the domain warp
// at the origin before adding the ray offset so that each grid cell is fixed
// in the planet's 3D coordinate system. Distinct lattice salt for vegetation.
constexpr uint32_t plantSalt=0x07a8493bu;
inline float biomassAt(const Frame& f,ecology::Pools<double>* local=nullptr){
    auto phase=[&](int k){
        const auto& s=f.layers[k];
        float prev=f.layers[k-1].origin;
        float u=s.phaseX-.391f*prev,v=s.phaseY+.277f*prev,w=s.phaseZ-.197f*prev;
        int x=int(std::floor(u)),y=int(std::floor(v)),z=int(std::floor(w));
        uint32_t salt=uint32_t(s.salt)+plantSalt+uint32_t(x)*pitchX+uint32_t(y)*pitchY+uint32_t(z)*pitchZ;
        return float(scalar(0,salt,u-x,v-y,w-z).h);
    };
    float tissue=std::clamp(.53f+.36f*phase(8)+.41f*phase(9)+.38f*phase(10),0.f,1.f);
    if(f.id==0&&ecology::ready()){
        auto g=ecology::region(f.crust.xyz[0],f.crust.xyz[1],f.crust.xyz[2]);
        if(local)*local=g;
        float density=float(ecology::clamp(.131+.69*g.tree()+.96*g.shrubs()+.513*g.sedges));
        tissue=std::clamp(tissue*(.46f+.62f*density)+.188f*density,0.f,1.f);
    }
    return tissue;
}
inline F biomass(const Frame& f,V dp,F footprint){
    if(all(footprint>74.f))return .53f;
    auto phase=[&](int k){
        Stratum s=f.layers[k];
        s.kind=0;
        s.salt=int32_t(uint32_t(s.salt)+plantSalt);
        return sample<false>(s,dp,-f.layers[k-1].origin).h*smooth(.55f,.09f,footprint*s.scale);
    };
    F result=.53f+.36f*phase(8);
    if(any(footprint<16.6f))result=result+.41f*phase(9);
    if(any(footprint<4.2f))result=result+.38f*phase(10);
    return sat(result);
}
// The same regional 3D field controls exact stem locations and the
// unresolved overstory. The JS collision query uses identical cell salts.
constexpr uint32_t groveSalt=4580571u;
#include "succession.hpp"
inline double woodlandAt(double x,double y,double z){
    auto layer=[&](int k,uint32_t salt){
        const auto& axis=basis[k];
        double w=wavelength[k];
        double u=(x*axis[0]+y*axis[1]+z*axis[2])/w;
        double v=(x*axis[3]+y*axis[4]+z*axis[5])/w;
        double q=(x*axis[6]+y*axis[7]+z*axis[8])/w;
        int i=int(std::floor(u)),j=int(std::floor(v)),l=int(std::floor(q));
        uint32_t code=uint32_t(i)*pitchX+uint32_t(j)*pitchY+uint32_t(l)*pitchZ+salt+groveSalt;
        return scalar(0,code,u-i,v-j,q-l).h;
    };
    double p=std::clamp(.32+1.06*layer(8,0x0845d923u)+.88*layer(9,0x683991adu),0.,1.);
    return p*p*(3-2*p);
}
// The same two openings as woodlandAt, measured relative to the frame's
// double-precision anchor. Filter their wavelengths independently.
inline F woodlandOpening(const Frame& f,V dp,F footprint){
    const auto sampleZone=[&](int k,uint32_t seed){
        auto a=f.layers[k];
        a.kind=0;
        a.salt=int32_t(uint32_t(a.salt)+groveSalt+seed-uint32_t(6420+k*231)*0x29184e6du);
        return sample<false>(a,dp,-f.layers[k-1].origin).h*smooth(.82f,.144f,footprint*a.scale);
    };
    F x=.32f+1.06f*sampleZone(8,0x0845d923u);
    if(any(footprint<25.f))x=x+.88f*sampleZone(9,0x683991adu);
    return ease(sat(x));
}
inline F woodland(const Frame& f,V dp,F footprint){
    if(!ecology::ready()&&all(footprint>111.f))return .487f;
    F open=woodlandOpening(f,dp,footprint);
    if(ecology::ready()){
        F opening=mix(open,.437f,smooth(24.f,110.f,footprint));
        return succession::amount(f,dp,opening);
    }
    F cover=succession::amount(f,dp,open);
    return mix(cover,.487f,smooth(24.f,110.f,footprint));
}
// Foliage and contact-shadow energy measured by panels.cpp on Pelagos.
// View-dependent background transmittance and the color of the missing
// layers are fitted separately. All terms approach zero on handover to
// explicit geometry. Ground remains visible through the gaps at every LOD.
inline V canopy(V ground,F density,F cosineUp,F sunExposure,F eyeDotSun,F metres,
                F h=8700.f,F footprint=0.f,F grain=0.f,F terminator=1.f,
                F slope=0.f,V dp=V(0),const Frame* frame=nullptr){
    // Tidal mineral sorting is keyed to actual rock elevation. The wet
    // stripe retains cooler skylight and loses diffuse contrast. Dissolve
    // sand-sized glints and the narrow strand over their physical width.
    if(frame&&any((h<7812.f)&(footprint<5.f))){
        auto dune=[&](int k){
            Stratum a=frame->layers[k];
            a.kind=0;
            a.salt=int32_t(uint32_t(a.salt)+0xa71b672bu);
            return sample<false>(a,dp,-frame->layers[k-1].origin).h;
        };
        F substrate=dune(11)*smooth(.92f,.132f,footprint);
        F coarse=0,medium=0,basalt=0,grain=0;
        if(any(footprint<.221f))coarse=dune(12)*smooth(.221f,.042f,footprint);
        if(any(footprint<.049f))medium=dune(13)*smooth(.049f,.0095f,footprint);
        if(any(footprint<.011f))basalt=dune(14)*smooth(.011f,.002f,footprint);
        if(any(footprint<.0033f))grain=dune(15)*smooth(.0033f,.00075f,footprint);
        F dry=smooth(7790.05f,7790.99f,h+.116f*coarse+.036f*medium);
        F ripple=sediment::band((h-7790.f)*17.9f+3.16f*substrate+coarse*.97f,4961)*smooth(.081f,.024f,footprint);
        F grit=.19f*substrate+.16f*coarse+.12f*medium+.28f*basalt+.31f*grain+.058f*ripple;
        F albedo=sat(.56f+grit+.137f*dry);
        F quartz=smooth(.41f,.84f,grain+.96f*basalt+.21f*medium);
        F light=(.117f+.883f*terminator)*(.42f+.69f*sqrtF(sat(sunExposure)));
        V warm=mix(V(.316f,.204f,.141f),V(.972f,.832f,.596f),albedo);
        V shore=warm*((.593f+.426f*dry)*light);
        shore=shore+V(.117f,.199f,.262f)*((1.f-dry)*light*(.21f+.42f*sq(1.f-cosineUp)));
        shore=shore+V(.44f,.421f,.377f)*(quartz*light);
        F shoreWeight=.674f*smooth(7812.f,7791.f,h)*smooth(5.f,.61f,footprint);
        ground=mix(ground,shore,shoreWeight);
    }
    if(all(metres<6.f))return ground;
    F grass=smooth(6.174f,9.8f,metres);
    F shrub=smooth(11.34f,18.f,metres);
    F crown=smooth(21.42f,34.f,metres);
    F x=density-.5f,u=cosineUp-.5f,s=sunExposure-.4f,z=eyeDotSun;
    F variance=.012f*smooth(.67f,4.2f,footprint)+.013f*smooth(2.7f,16.6f,footprint)
               +.011f*smooth(12.f,74.f,footprint);
    F moment=x*x+variance;
    F coverage=grass*(.396f+.561f*x-.104f*u+.107f*moment)
              +shrub*(.189f+.145f*x-.005f*u-.288f*moment)
              +crown*(.096f+.028f*x+.001f*u-.232f*moment);
    F region=smooth(7790.16f,7793.386f,h)*smooth(11110.f,9800.f,h);
    // The azimuth term includes leaf transmission toward the light source.
    V tint=V(.257f,.319f,.141f)+V(.021f,.140f,.038f)*x
         -V(.020f,.032f,.011f)*u-V(.000f,.005f,.003f)*s
         -V(.069f,.034f,.008f)*z+V(.041f,.037f,.015f)*sq(z);
    V second=V(-.035f,-.041f,-.006f)+V(-.034f,-.045f,.001f)*x
         +V(.007f,.013f,.006f)*u+V(.006f,.009f,.004f)*s
         +V(.018f,.010f,.004f)*z+V(.005f,.011f,.004f)*sq(z);
    V third=V(-.016f,-.020f,-.004f)+V(-.021f,-.035f,-.011f)*x
         +V(.009f,.010f,.003f)*u+V(.006f,.010f,.002f)*s
         +V(.012f,.009f,.003f)*z-V(.003f,.000f,.000f)*sq(z);
    // Height and pigment fluctuations share three planet-fixed 3D fields,
    // resolving as individual tufts and finally the near blade silhouettes.
    // Filter the *projected* scale in metres before combining contrasts.
    F tuft=0,straw=0,blade=0,twig=0;
    if(frame&&any(footprint<.96f)){
        const auto texture=[&](int k){
            Stratum a=frame->layers[k];
            a.kind=0;
            a.salt=int32_t(uint32_t(a.salt)+plantSalt);
            return sample<false>(a,dp,-frame->layers[k-1].origin).h;
        };
        tuft=texture(11)*smooth(.96f,.14f,footprint);
        if(any(footprint<.235f))straw=texture(12)*smooth(.235f,.040f,footprint);
        if(any(footprint<.078f))blade=texture(13)*smooth(.078f,.011f,footprint);
        if(any(footprint<.019f))twig=texture(14)*smooth(.019f,.004f,footprint);
    }
    F opening=smooth(.38f,1.3f,slope);
    F patch=grass*(.223f*tuft+.354f*straw+.367f*blade+.164f*twig);
    coverage=coverage*(1.f-.601f*opening)+.53f*patch;
    F tone=1.f+.16f*grain*smooth(1.7f,.13f,footprint)+.987f*patch+.317f*s;
    F light=(.094f+.906f*terminator)*tone;
    V meadow=mix(ground,(tint+second*shrub+third*crown)*light,sat(coverage)*region);
    if(!frame||all(metres<104.f))return meadow;
    F trees=woodland(*frame,dp,footprint);
    F collar=smooth(biosphere::active.treeEnd,biosphere::active.treeBegin,absF(biosphere::latitude(V(frame->up))+biosphere::latitude(dp)/frame->r));
    F cover=(.013f+.845f*trees)*collar*smooth(7791.f,7810.f,h)*landplants::under(V(frame->up)+dp*(1.f/frame->r),h);
    F canopy=sat(cover*(.716f+.58f*sq(1-cosineUp)));
    F forestLight=(.31f+.77f*sunExposure+.14f*grain)*(.11f+.89f*terminator);
    V forest=V(.107f,.233f,.149f)*forestLight;
    return mix(meadow,forest,canopy*smooth(104.f,184.f,metres));
}
}
