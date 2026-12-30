#pragma once
#include "iceflow.hpp"
#include "firn.hpp"
#include "lineae.hpp"
#include "icewall.hpp"
// Included after Intersection, inside peri::geo.
// Distances here are metres. The ice has a rough snow layer, a scattering
// body and a polished outer surface. All structures are fixed in the
// planet's local 3D frame. Scale filtering is based on projected area.
inline F frostField(const Frame& frame,V dp,int k){
    auto layer=frame.layers[k];
    layer.salt=int32_t(uint32_t(layer.salt)+0x3c517df9u);
    layer.kind=0;
    return sample<false,true>(layer,dp,-frame.layers[k-1].origin).h;
}
// Tetrahedral interpolation leaves the long, straight facets characteristic
// of fracture networks. Eight corners are shared by all six simplex orders,
// so the field stays continuous even where the order of the axes changes.
inline F iceJoint(const Frame& f,V dp,int k,F inv,V& face){
    const auto& a=f.layers[k];
    float q=f.layers[k-1].origin;
    F u=(a.phaseX-.391f*q)+dot(V(a.axisU),dp);
    F v=(a.phaseY+.277f*q)+dot(V(a.axisV),dp);
    F w=(a.phaseZ-.197f*q)+dot(V(a.axisW),dp);
    F i=floorF(u),j=floorF(v),m=floorF(w);
    F x=u-i,y=v-j,z=w-m;
    I t=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(m),pitchZ),ivec(int32_t(uint32_t(a.salt)+0x3c517df9u))));
    I tx=addi(t,ivec(pitchX)),ty=addi(t,ivec(pitchY)),tz=addi(t,ivec(pitchZ));
    F start=corner(t),end=corner(addi(tz,ivec(pitchX+pitchY)));
    F px=corner(tx),py=corner(ty),pz=corner(tz);
    F xy=corner(addi(tx,ivec(pitchY))),xz=corner(addi(tx,ivec(pitchZ))),yz=corner(addi(ty,ivec(pitchZ)));
    F first=sel(x>y,sel(x>z,px,pz),sel(y>z,py,pz));
    F second=sel(x>y,sel(y>z,xy,xz),sel(x>z,xy,yz));
    F minimum=lo(lo(x,y),z),maximum=hi(hi(x,y),z);
    F middle=x+y+z-maximum-minimum;
    // Each derivative is the difference of the two corners spanning
    // that axis in this tetrahedron. Blend adjacent orders over the
    // footprint and ease the normal component at a shared cube face.
    const F ab=sat(.5f+(x-y)*inv),ac=sat(.5f+(x-z)*inv),bc=sat(.5f+(y-z)*inv);
    const F du=mix(mix(end-yz,xz-pz,ab),mix(xy-py,px-start,ab),ac);
    const F dv=mix(mix(yz-pz,end-xz,ab),mix(py-start,xy-px,ab),bc);
    const F dw=mix(mix(pz-start,yz-py,bc),mix(xz-px,end-xy,bc),ac);
    auto edge=[&](F t){return sat((t-t*t)*(2.f*inv)-1.f);};
    face=(V(a.axisU)*(du*edge(x))+V(a.axisV)*(dv*edge(y))+V(a.axisW)*(dw*edge(z)))*a.wavelengthMeters;
    return start+(first-start)*maximum+(second-first)*middle+(end-second)*minimum;
}
inline V icePass(F thickness){
    // Blue light penetrates the body much farther than red light. The
    // reciprocal quadratic keeps the attenuation smooth and finite.
    F red=1.86f*thickness,green=.55f*thickness,blue=.246f*thickness;
    return V(1/(1+red+.5f*sq(red)),1/(1+green+.5f*sq(green)),1/(1+blue+.5f*sq(blue)));
}
inline V iceDome(V out,V up,F terminator){
    F y=dot(out,up);
    F air=smooth(-.11f,.36f,y);
    V sky=mix(V(.603f,.816f,.96f),V(.057f,.163f,.316f),sqrtF(sat(.12f+1.23f*y)));
    // Only the sky belongs here. The sun is evaluated once, with
    // atmospheric and local visibility, in the microfacet return.
    V earth=mix(V(.078f,.16f,.246f),V(.326f,.488f,.61f),sat(1+y));
    return mix(earth,sky,air)*(.095f+.905f*terminator);
}
// Every Glacia light volume installed in the frame extends the shared
// stellar projection with the lips of the exposed vents. Marks occupy
// only the nearest hydraulic widths and fall to zero before culling.
struct IceShadow : igneous::AshShadow {
    struct Mouth {Vec center,along,across;float invWidth,fade;};
    std::vector<Mouth> marks;
};
// The resolved chip has already displaced the ground and tilted its
// lighting normal. Surface accumulation uses the supporting sheet, with
// the same unresolved energy as the geometric grade in terrain.hpp.
struct FirnContact {
    BedFace dust;
    F grade,mass;
    FirnContact(const Surface& bed,V up,V ray,V normal,F footprint,F slope,F water)
        :dust(bed,ray,normal,footprint,.0037f),grade(slope),mass(water){
        const auto present=bed.jointGain>0.f;
        if(!any(present))return;
        V chip=bed.jointSlope-up*dot(bed.jointSlope,up);
        grade=sel(present,sqrtF(sq(slope)+dot(chip,chip-2.f*bed.normal)),slope);
        // The settled density in snow-exposure.hpp gives 0.00285 m per
        // kg/m2 of water. A protruding tip spends that much of the
        // column before powder can cover it. A hollow retains its load.
        F tip=hi(0.f,bed.jointChip)*dust.local;
        mass=hi(0.f,water-tip*(1.f/.00285f));
    }
    F sort(F cover,F stripping)const{
        // Only a mixed footprint can redistribute the coating. Keep
        // full firn and bare ice intact as the projected relief fades.
        F bias=dust.relief*(.162f+.218f*stripping)+dust.edge*.044f;
        return cover-bias*cover*(1.f-cover);
    }
};
// A resolved layer of skimming snow. The mass, aperture and velocity
// come from the same wind and pressure records as the lofted crystals.
// Advect two overlapping populations of grains through the fixed ice
// frame. Neither sample time nor texture phase depends on the viewer.
inline V skimmingSnow(const Frame& frame,V dp,V n,V ng,F width,F distance,F mu,
                      const glaciology::Sheet& cell,const paleo::Chemistry& bed,
                      F slope,F snow,F light,V powder,V ground,V shelf){
    F support=smooth(346.f,126.f,distance)*smooth(.711f,.081f,width);
    if(!any(support>0.f))return ground;
    auto flow=airflow::sample(4,n,frame.glacierTime());
    F inv=1/sqrtF(hi(.00001f,n.x*n.x+n.z*n.z));
    V east=V(n.z,0,-n.x)*inv;
    V north=cross(n,east);
    V advection=east*flow.u+north*flow.v;
    advection=advection-ng*dot(ng,advection);
    F speed=sqrtF(hi(.0001f,dot(advection,advection)));
    F mobilized=smooth(4.4f,11.3f,speed);
    V direction=advection*(1/hi(1.f,speed));
    V slip=advection*(.081f+.048f*bed.strain);
    constexpr float duration=2.7f;
    double wave=frame.glacierTime()/duration;
    int tick=int(std::floor(wave));
    float f=float(wave-tick);
    auto channelAt=[&](int k,V p,uint32_t seed){
        auto layer=frame.layers[k];
        layer.kind=0;layer.salt=int32_t(uint32_t(layer.salt)+seed);
        return sample<false,true>(layer,p,-frame.layers[k-1].origin).h;
    };
    // Airborne ice follows the resolved wind. The coarse fraction
    // remains near a fractured lip and creeps along it at a lower
    // speed. Both populations use the same release times and each
    // horizontal field is tied to the planet rather than the eye.
    F sheetLoad=0;
    if(iceplates::enabled){
        F stress=sat(.51f*cell.stress+.39f*cell.pressure+.31f*cell.aperture+.15f*bed.strain);
        F exposed=sat(.45f*shelf.x+.61f*shelf.y+.11f*absF(shelf.z));
        F mass=sat(14.f*cell.drift+1.93f*cell.crystal+.31f*snow);
        sheetLoad=stress*exposed*mass*smooth(.163f,.043f,width);
    }
    const bool skids=any(sheetLoad>0.f);
    auto material=[&](int epoch,float age,F& chips){
        uint32_t salt=uint32_t(epoch)*0x92221355u+0x682338f9u;
        V p=dp-slip*(age*duration);
        F drift=channelAt(10,p,salt);
        V along=direction*(1.147f+.43f*drift);
        F lane=.47f*channelAt(11,p,salt)+.31f*channelAt(11,p+along,salt)+
               .22f*channelAt(11,p-along,salt);
        F fray=channelAt(12,p+direction*(.277f*lane),salt+0x319c7a6bu);
        F ripples=lane+fray*.279f*smooth(.28f,.071f,width);
        F plume=smooth(-.69f,.43f,drift+.423f*ripples);
        if(skids){
            V offset=dp-slip*(age*duration*(.136f+.18f*cell.stress));
            F tongue=channelAt(11,offset,salt+0x72198115u);
            F flecks=channelAt(12,offset+direction*(.28f*tongue),salt+0xaa4f1039u);
            F load=smooth(-.08f,.52f,tongue+.374f*flecks);
            chips=load*smooth(.033f,.41f,flecks+.33f*tongue);
        }
        return sq(plume)*(.216f+1.52f*smooth(-.13f,.61f,ripples+.17f*drift));
    };
    // The drift reservoir in sim/cryosphere.hpp::sources covers a
    // column. A passing gust cannot move that entire column into a new
    // random patch. Resolve its stationary shelter on the same relief
    // and advect only the replenished, wind-stripped fraction. The
    // model's lift asymptote is .046 kg/m^2, erosion time 117 air s.
    const F swept=lo(cell.drift,F(.046f*(-std::expm1(-duration/117.f))));
    const F share=swept/hi(.000001f,cell.drift);
    F older=0,newer=0,baseChips=0;
    F bedDensity=material(0,0.f,baseChips);
    F pulse=mix(material(tick-1,f+1,older),material(tick,f,newer),f*f*(3.f-2.f*f));
    F column=(cell.drift-swept)*bedDensity+swept*pulse;
    if(skids){
        F fragments=mix(older,newer,f*f*(3.f-2.f*f));
        F fraction=support*mobilized*sheetLoad*mix(baseChips,fragments,share);
        V ice=powder*V(.716f,.915f,.977f)+V(.023f,.057f,.079f)*light;
        ground=mix(ground,ice,.87f*fraction);
    }
    // For spherical grains 3/(4 rho a) is the extinction from geometric
    // area per unit mass. A 67 micrometre grain gives about 12 m²/kg.
    F optical=11.91f*column+.91f*cell.crystal*bedDensity;
    optical=optical*hi(.19f,1.f-.53f*slope)*(.82f+.39f*snow);
    F slant=optical/hi(.086f,mu+.12f);
    F coverage=support*mobilized*(1-iceflow::extinction(slant));
    V veil=powder*(.71f+.31f*light)+V(.086f,.117f,.144f)*light;
    return iceflow::display(mix(iceflow::linear(ground),iceflow::linear(veil),coverage));
}
// The buried salt and fracture records are cell means. A distant pixel
// covers several of them, especially along its foreshortened radial axis.
// Stretch a world-fixed tangent basis by 1/mu in that direction only.
// This is the symmetric square root of the projected covariance, regular
// at normal incidence. The near limit is exactly the original interpolant.
inline paleo::Chemistry iceColumnMean(const paleo::Archive& table,V n,V ray,F width){
    const auto centre=paleo::sample(table,n);
    const F cosView=-dot(ray,n),mu=hi(.163f,cosView);
    const F cells=(.5f*table.n)*width/mu;
    if(!any(cells>.125f))return centre;
    const V axis=sel(absF(n.y)<.999999f,V(0,1,0),V(1,0,0));
    V east=cross(axis,n);
    east=east*(1/sqrtF(hi(1.e-10f,dot(east,east))));
    const V north=cross(n,east),along=ray+n*cosView;
    const F stretch=1/(mu*(1+mu));
    auto offset=[&](V v){
        return (v+along*(dot(along,v)*stretch))*(width*(1.f/3.f));
    };
    // Centre weight 1/4 and four weights 3/16 at (+/-1/3,+/-1/3)
    // have the pixel's mean and second moment 1/12 on both axes.
    const V a=offset(east+north),b=offset(east-north);
    const auto p=paleo::sample(table,n+a),q=paleo::sample(table,n-a);
    const auto r=paleo::sample(table,n+b),s=paleo::sample(table,n-b);
    const F blend=.75f*smooth(.125f,.5f,cells);
    auto mean=[&](F paleo::Chemistry::* v){
        return mix(centre.*v,((p.*v+q.*v)+(r.*v+s.*v))*.25f,blend);
    };
    using C=paleo::Chemistry;
    return {mean(&C::salt),mean(&C::ridge),mean(&C::trough),mean(&C::snow),
            mean(&C::heat),mean(&C::activity),mean(&C::scour),mean(&C::strain)};
}
inline V glacial(const Frame& frame,const Intersection& hit,V d,V ng,F footprint,
        F slope,F rough,F pigment,F veinNode,F veinWeight,F visibility,F terminator,
        F diffuse,F direct,F light,F cast,F grain,F lamina,F h,F time,const Horizon* horizon,F skyClosure=0.f){
    (void)time;
    V n=hit.up,k=key(),dp=hit.dp;
    const F columnWidth=footprint*hi(.163f,-dot(d,ng))/frame.r;
    V wallTone(1.f);F wallSteep=0,wallFrost=0;const bool walls=frame.id==4;if(walls){const auto look=icewall::at(frame,dp,n,ng,h,footprint);ng=look.n;wallTone=look.tone;wallSteep=look.steep;wallFrost=look.frost;}
    bool coupled=glaciology::valid();
    glaciology::Sheet cell{};
    if(coupled)cell=glaciology::sample(n,frame.glacierTime());
    const auto& s=hit.field;
    F t=hit.t*1.e6f;
    F split=mix(s.vein,hi(s.vein,veinNode),veinWeight);
    // The first double ridges follow the same regional compression as
    // the 858 km contact stratum. Mineralized bands straddle the older
    // crack, interrupted by subsequent fractures and frost deposition.
    auto continent=mineral::read(frame,dp,footprint,0,0);
    auto shelf=mineral::read(frame,dp,footprint,1,0,continent.value);
    auto joint=mineral::read(frame,dp,footprint,2,0xa2878f3u,.53f*shelf.value);
    auto boundary=mineral::fracture(frame,dp,footprint,1,0x43f379abu,.93f*continent.value);
    F concentration=smooth(-.33f,.49f,.69f*continent.value+joint.value+.18f*grain+.67f*boundary.field);
    F age,stress,rime,band,chaos,pressure;
    lineae::Ribbon track{};
    paleo::Chemistry layer{};
    const auto* cap=frame.evolution.table;
    if(cap){
        layer=iceColumnMean(*cap,n,d,columnWidth);
        // Fissures are sampled where the crack tip reached, with
        // opposing shoulders and buried lenses left by older cycles.
        // Compressive and tensile provinces divide a long fracture into
        // old, welded sections and fresh openings. Both retain the salts
        // of the previous cycle. Local pressure can remobilise the lens.
        F stressWeight=1/sqrtF(1+7.13f*sq(joint.cone));
        F fracture=.61f*shelf.value+.472f*boundary.field+.33f*continent.value;
        F shear=smooth(-.241f,.418f,fracture+stressWeight*(.36f*joint.value+.107f*grain));
        // The archive retains the largest historical opening at each
        // column. A refrozen lid can weld two banks without removing that
        // record. Thermal stress reopens only a fraction of those slots.
        F tension=.617f*shear+.23f*layer.activity-.27f*layer.snow+.31f*layer.heat;
        // The weather cell carries the present opening. The archive is
        // a maximum over many orbital cycles, including welded faults.
        const F breach=coupled?cell.aperture:smooth(.121f,.762f,tension);
        // cryosphere.hpp uses compliance * pressure * aperture^3 / 432 s.
        // Sheet::discharge already includes this conductance, in mg/m²/s.
        // Normalize by the 210 kPa full-slot rate and bound the releasing
        // area by the aperture. Without a solved column use the same cubic law.
        constexpr float inverseRate=432.f/(.000078f*210.f*1.e6f);
        const F release=coupled?lo(breach,sat(cell.discharge*inverseRate)):sq(breach)*breach;
        layer.salt=layer.salt*release;
        track.damage=sat(.71f*layer.activity+.61f*layer.trough+.16f*layer.strain)*breach;
        track.open=sat(layer.trough*(.19f+.79f*layer.activity))*breach;
        track.stain=sat(layer.salt*(.56f-.13f*layer.trough+.38f*layer.heat+.29f*concentration));
        track.rim=sat(1.33f*layer.ridge)*(.36f+.64f*shear);
        stress=sat(.68f*layer.activity+.32f*layer.strain+.31f*layer.trough);
        rime=sat(.66f*layer.snow+.34f*layer.ridge);
        chaos=sat(.89f*layer.heat+.34f*layer.salt-.27f*layer.snow);
        // Mineral loading colors the substrate. It cannot change
        // mechanical pressure, the contact geometry or powder coverage.
        const F thawStrain=sat(.89f*layer.heat-.27f*layer.snow);
        pressure=sat(.291f*stress+.57f*track.rim+.29f*layer.strain+.13f*thawStrain);
        band=layer.salt;
        age=1.f-layer.activity;
    }else{
        auto radial=mineral::fracture(frame,dp,footprint,0,0x7613a63u,.23f*shelf.value);
        F brackish=smooth(.012f,.28f,-s.crust);
        F highIce=smooth(.025f,.255f,s.crust);
        stress=boundary.aperture(.017f)*concentration+.39f*brackish;
        rime=bell((boundary.gap-.062f)/(.014f+boundary.cone))*boundary.filter*concentration+.41f*highIce;
        band=smooth(.07f,.42f,joint.value+.18f*shelf.value)*joint.weight;
        chaos=radial.aperture(.013f)*(.44f+.61f*concentration);
        pressure=sat(.784f*stress+.368f*band+.57f*chaos);
        age=sat(.49f+.66f*continent.value+.26f*joint.value);
        track=lineae::trace(frame,n,footprint,shelf.value,joint.value);
    }
    // Unroofed ice is renewed on the uplifted shoulders. In a split the
    // depressions can collect older brine and expose optically thick
    // blue ice. Resolve both sides of the actual contact, from the buried
    // sill down to the shattered rafts, before integrating the snowpack.
    if(iceplates::enabled){
        // The displaced surface supplies the actual heel and ridge at
        // this hit. A rupture can cross an older refrozen structure.
        // Keep the salt and current discharge of their archive column.
        V shelf=s.glacialFracture();
        F crushed=shelf.x,crest=shelf.y;
        F healed=sat(.71f*layer.snow+.18f*layer.scour-.13f*layer.heat);
        F fresh=sat(.38f+.31f*layer.activity+.44f*layer.ridge+.22f*cell.stress-.35f*shelf.z);
        F bare=crushed*(1.f-.61f*healed)*(.33f+.74f*fresh);
        track.damage=sat(track.damage+(1-track.damage)*(.63f*crushed+.27f*crest));
        track.open=sat(track.open+(.49f+.28f*cell.aperture)*bare);
        track.rim=sat(track.rim+crest*(.44f+.32f*healed));
        track.stain=sat(track.stain+bare*(.33f*layer.salt+.12f*layer.heat));
        pressure=sat(pressure+.18f*crushed+.23f*crest);
        age=sat(age+.37f*shelf.z-.21f*crushed);
        stress=sat(stress+.19f*crushed+.13f*crest);
    }
    F undercut=sat(-2.87f*s.residual.x)+.58f*sat(-2.71f*s.residual.y)+.41f*sat(-3.39f*s.residual.z);
    F heave=sat(5.41f*s.residual.x)+.47f*sat(3.21f*s.residual.y)+.32f*sat(3.96f*s.residual.z);
    F thaw=cap?sat(.76f*layer.heat+.31f*layer.scour+.37f*track.open-.26f*layer.snow):chaos;
    F splitIce=sat(undercut*(.21f+.43f*thaw+.41f*track.damage));
    F clean=sat(heave*(.28f+.47f*track.damage+.29f*thaw));
    pressure=sat(pressure+.61f*track.damage+.27f*track.open+.26f*splitIce);
    ng=mineral::lean(ng,n,track.rise,1);
    F occluded=sat(.43f*stress+.62f*chaos+.45f*band+.72f*split);
    V rise(0);
    F powderScale=0,stain=0,brine=0,drift=0,crest=0,collection=0;
    for(int j:{5,7,9,11,13,15}){
        if(!any(footprint<frame.layers[j].wavelengthMeters))break;
        auto crush=mineral::read(frame,dp,footprint,j,0xf142c105u,.57f*drift);
        F width=j<8?.026f:.043f;
        auto fracture=mineral::fracture(frame,dp,footprint,j,0x665a99bu,.51f*drift+.176f*crush.value);
        F streak=fracture.aperture(.72f*width);
        // Fines wash off both shoulders into the existing split. The
        // wider catchment has four times the line integral at any
        // projection. The difference vanishes at the unresolved mean.
        if(j>=7&&j<=11){
            const F shoulders=fracture.aperture(4.f*.72f*width);
            const float share=j==7?.375f:j==9?.5f:.125f;
            collection=collection+(4.f*streak-shoulders)*(share/3.f);
        }
        F taper=smooth(.498f,.087f,crush.cone);
        F local=crush.value;
        F signedResponse=2.f*sat(.5f+6.f*local)-1.f;
        rise=rise+crush.rise*((.037f-.068f*signedResponse)*taper);
        F scale=crush.weight;
        brine=hi(brine,streak*scale*smooth(-.459f,.318f,local+.29f*fracture.field));
        F burn=crush.joint(.151f+.074f*drift,.078f);
        stain=hi(stain,sq(burn)*scale);
        powderScale=powderScale+(.371f*local+(.117f-absF(local)*.37f))*scale;
        crest=crest+burn*(.42f*scale);
        drift=local;
    }
    ng=mineral::lean(ng,n,rise,.83f+.84f*split);
    // An exposed cross-section shows ice bands. Wind-packed powder instead
    // scatters at the surface. Resolve strata on scarps and at opened seams:
    // the fine sequence belongs to the underlying ice, not to the powder
    // deposited over it.
    const F scarp=smooth(.15f,.84f,slope),bared=sat(scarp+(1.f-scarp)*hi(splitIce,track.open));
    lamina=lamina*bared;
    F hue=sat(.47f+.371f*powderScale+.26f*lamina-.41f*age+.15f*crest);
    // Flow and pressure break the sheet into differently sized lobes. Each
    // fracture is a two-sided distance in ice space. Narrow seams retain
    // fractional coverage as the footprint crosses their widths.
    F field=0,crack=0,bevel=0,plumes=0,texture=0,crystals=0;
    V flanks(0);
    F missing=4.f;
    auto fissure=[&](int level,F distortion,float width,float scale){
        F projected=footprint*frame.layers[level].scale;
        const F span=.044f+1.1f*projected,inv=1.f/span;
        V face;
        F x=iceJoint(frame,dp,level,2.f*inv,face)+distortion+.029f*grain+.012f*s.fine;
        F filter=smooth(.74f,.067f,projected);
        F margin=width*(1.f+.51f*s.sediment+.31f*grain);
        F widthPx=hi(.003f,margin)+projected*1.1f;
        F signedDistance=absF(x)/hi(.001f,widthPx);
        F stress=smooth(-.42f,.61f,grain+.92f*s.sediment+.33f*s.vein+.64f*lamina);
        F intensity=(hi(.003f,margin)/widthPx)*filter*scale*(.27f+.73f*stress);
        F channel=bell(signedDistance);
        F edge=bell((signedDistance-1.42f)*2.34f);
        crack=hi(crack,channel*intensity);
        bevel=hi(bevel,edge*intensity);
        // The banks rise away from the slot to an intact shelf. The
        // difference of the clipped heights integrates the two opposed
        // slopes over one footprint, including a rounded inner lip.
        const F bank=.101f+4.f*hi(.003f,margin);
        const F grade=(lo(bank,absF(x+.5f*span))-lo(bank,absF(x-.5f*span)))*inv;
        flanks=flanks+face*(grade*filter*(.46f+.54f*stress));
        missing=missing-sq(sat(1.f-2.9f*projected));
        return x*filter;
    };
    if(any(footprint<1300.f)){
        field=.4f*fissure(6,.058f*s.ridges,.011f,.34f);
        if(any(footprint<99.2f)){
            F shelf=fissure(8,.375f*field,.014f,.66f);
            field=field+.6f*shelf;
            if(any(footprint<5.6f)){
                F patch=fissure(10,.092f*shelf,.013f,.88f);
                plumes=patch;
                if(any(footprint<.32f)){
                    texture=fissure(12,.073f*patch,.016f,.62f);
                    if(any(footprint<.012f))
                        crystals=frostField(frame,dp,14)*smooth(.012f,.002f,footprint);
                }
            }
        }
    }
    F bore=0.f,apron=0.f;
    if(frame.ashShadow){
        auto& light=*static_cast<const IceShadow*>(frame.ashShadow);
        for(const auto& lip:light.marks){
            V offset=(d*t-V(lip.center))*lip.invWidth;
            F along=dot(offset,V(lip.along)),across=dot(offset,V(lip.across));
            F range=dot(offset,offset);
            if(!any(range<131.f))continue;
            F cone=footprint*lip.invWidth;
            F filter=smooth(131.f,59.f,range)*smooth(1.6f,.37f,cone)*lip.fade;
            F tear=.164f*grain+.153f*s.ridges+.098f*lamina;
            F cut=absF(across+tear+.13f*field);
            F local=hi(.083f,.213f+.131f*s.sediment+.193f*cell.aperture+.077f*texture);
            F width=local+cone;
            F radius=sqrtF(sq(cut/width)+sq(along*.341f));
            F vent=filter*(local/width);
            F vein=vent*smooth(1.37f,.54f,radius);
            bore=hi(bore,vein*sat(.79f+.46f*tear+.19f*field));
            apron=hi(apron,vent*smooth(4.31f,1.2f,radius)*smooth(.81f,1.79f,radius));
        }
    }
    F frost=sat(.49f+.156f*grain+.145f*s.sediment+.076f*s.fine+.114f*plumes);
    F striae=.20f*lamina+.109f*texture+.116f*crystals;
    F bank=smooth(6340.f,9420.f,h+340.f*s.ridges+690.f*absF(n.y));
    F fracture=sat(.83f*crack+.43f*split+.49f*s.rock+.144f*lamina+.29f*pressure+.277f*brine);
    // Powder remains in sheltered deposits, peels off steep faces and
    // exposes polished blue ice along the glacial stress lines.
    F polar=smooth(.353f,.789f,absF(n.y)+.241f*continent.value+.087f*joint.value);
    F region=smooth(-.542f,.359f,continent.value+.281f*shelf.value+.134f*joint.value);
    const FirnContact coat(s,n,d,ng,footprint,slope,cell.snow);
    F deposit=.649f+.317f*bank+.12f*field+.20f*plumes+.162f*grain
              -.31f*pressure+.08f*rime+.238f*powderScale-.124f*brine
              -.434f*coat.grade-.539f*fracture-.16f*s.rock+striae;
    deposit=deposit+.192f*polar+.186f*region-.083f+.24f*track.rim-.387f*track.damage-.226f*track.open;
    // Rapid fracture exposes deep, compact ice. Steep cuts
    // accumulate the least snow. Interior shelves keep a layer of firn.
    F deep=smooth(-.32f,.374f,-s.crust+.31f*s.ridges+.218f*s.sediment);
    F scour=smooth(.156f,.779f,coat.grade+.31f*pressure+.17f*brine);
    F bare=sat(.86f*deep+.39f*scour+.44f*brine+.31f*crack-.14f*bank);
    deposit=deposit+0.94f*(.273f-.737f*bare+.123f*deposit-.137f*scour+.158f*polar);
    if(cap){
        F cover=.343f+.674f*layer.snow+.182f*bank+.067f*polar-.141f*layer.heat;
        F balance=cover+.21f*track.rim-.33f*track.damage-.51f*track.open-.11f*brine;
        F deposition=.74f*balance+.26f*deposit-.133f*layer.scour;
        deposit=deposition-.213f*coat.grade+.156f*striae;
        brine=sat(brine*.64f+.12f*layer.heat);
        fracture=sat(.61f*fracture+.36f*layer.activity+.30f*track.open);
    }
    if(coupled){
        // Compress accumulated snow into firn. An active fault sheds
        // some cover and exposes a darker translucent shoulder.
        F powder=smooth(2.f,26.f,coat.mass);
        F scour=sat((.38f*cell.stress+.72f*cell.pressure)*track.damage);
        F rift=cell.aperture*sat(.79f*fracture+.54f*brine+.81f*track.open);
        F layer=(.078f+.317f*powder)*sat(1.f-.897f*coat.grade);
        deposit=deposit+layer-.276f*scour-.397f*rift+apron*.847f-1.397f*bore;
        brine=hi(brine,bore);
        fracture=hi(fracture,bore);
        crack=hi(crack,.574f*rift);
        bevel=hi(bevel,.238f*rift);
    }
    // Strongly scoured corrugations lose powder before the plate interior
    // does. The bed controls this process even when weather is absent.
    F ablation=smooth(.274f,.759f,thaw+.16f*brine+.109f*grain);
    deposit=deposit-.398f*splitIce+.171f*clean-.33f*ablation;
    brine=sat(brine+.51f*splitIce-.19f*clean);
    fracture=sat(fracture+.44f*splitIce);
    F wall=0,cleft=0,packed=0,seal=0,lens=0;
    if(iceplates::enabled){
        V shelf=s.glacialFracture();
        // Wind-exposed scarps shed snow. Refreezing preserves a
        // bubble-rich ridge beside the more absorbing basal ice.
        F contact=sat(shelf.x*(.42f+.24f*cell.aperture+
                                       .21f*cell.stress+.23f*layer.heat-.27f*shelf.z));
        F berm=shelf.y*(1.f-smooth(.22f,.9f,slope));
        F scour=smooth(.19f,.81f,slope)*sat(contact+.41f*shelf.y);
        deposit=deposit+.19f*shelf.z+.19f*berm-.29f*contact-.29f*scour;
        fracture=sat(fracture+.33f*contact+.24f*berm);
        brine=sat(brine+.41f*contact-.097f*berm+.23f*scour);
        crack=hi(crack,.62f*contact);
        bevel=hi(bevel,.16f*berm);
        // Broken strata at the front. Height is the physical contact
        // above the datum in metres. Advected crust bends the inclusions.
        // Each entrapment has its own age and surviving layer thickness.
        V stamp=s.glacialContact();
        F tilt=smooth(.143f,.81f,slope);
        wall=sat((.14f+.86f*tilt)*stamp.x+.194f*stamp.y);
        F precipitate=sat(.77f*layer.salt+.12f*layer.snow+.38f*cell.stress);
        // Old compressed blocks are welded. Re-open only a fraction of
        // their length where salt and younger joints intersect the cut.
        F damage=smooth(.09f,.73f,crack+.47f*brine+.21f*plumes+.13f*grain);
        F surviving=sat(.49f*stamp.y+.39f*stamp.x+.18f*contact);
        cleft=surviving*(.32f+.68f*damage)*(.19f+.62f*tilt+.19f*splitIce);
        F healed=sat(.71f*layer.snow+.18f*layer.scour-.13f*layer.heat);
        packed=sat(stamp.z*(.66f+.56f*healed)-.37f*cleft);
        if(any(wall>0)){
            // A whole inclusion lies inside one depositional interval.
            // Filter in layer space to keep long lenses stable at range.
            F hz=.084f*h+.924f*field+.89f*shelf.z+.116f*plumes+.024f*texture;
            F j=floorF(hz),depth=hz-j;
            F age=corner(addi(muli(toI(j),pitchY),ivec(0x5924241f)));
            F center=.51f+.19f*age;
            F span=.017f+.066f*sq(age)+.044f*precipitate;
            F blur=.136f*footprint*(1.27f+.53f*tilt);
            F base=lo(.28f,span+blur);
            F subpixel=smooth(.47f,.021f,blur)*span/base;
            F bank=sat(1.f-sq((depth-center)/base));
            seal=sq(bank)*subpixel*wall*sat(.45f+.55f*age+.41f*packed);
            // Under the entrapment the mass is more compressed. Use a
            // wider lens, leaving the seam itself unfilled at its edge.
            F glacier=sq(sat(1-sq((depth-center)*3.11f)));
            lens=wall*smooth(.65f,.129f,blur)*glacier*sat(.32f-.39f*age+.27f*damage);
        }
        F exposed=sat(wall+.64f*cleft);
        deposit=deposit-.26f*tilt*wall-.12f*cleft+.33f*packed;
        crack=hi(crack,.81f*cleft);
        bevel=hi(bevel,.09f*packed+.106f*seal);
        // Heel material remains packed between powder and clear ice.
        brine=sat(brine+.194f*lens+.23f*cleft-.23f*packed);
        track.rim=track.rim*(1-.83f*exposed);
        clean=clean*(1-.83f*exposed);
    }
    // A compact shoulder sheds the youngest scattering grains.
    // Fine drift returns to sheltered glazed hollows. Keep the brine
    // concentration and the original physical aperture of a lead.
    F stripping=sat(.279f+scour*.37f+.419f*bare+.317f*pressure);
    F snow=coat.sort(smooth(.105f,.857f,.5f+(deposit-0.579f)/sqrtF(1+1.88f*pigment)),stripping);
    if(dunes::enabled(4)&&frame.desert.q)snow=mix(snow,F(1.f),smooth(.15f,1.6f,s.desertSand));
    // A snow grain backscatters near opposition and preferentially
    // returns sunlight traveling forward through its thin edges.
    F eyeSun=dot(d,k);
    F wet=sat(.173f+.241f*frost+.386f*brine+.163f*s.fine);

    if(coupled){
        F warmth=smooth(248.f,271.f,cell.temperature);
        wet=sat(wet*.56f+.556f*warmth);
    }
    const F aperture=hi(hi(track.open,cell.aperture),hi(splitIce,hi(cleft,bore)));
    // Load-bearing ice beneath powder and the liquid inside an opening
    // do not present a fractured outer face. Preserve the graded pad.
    const F dry=(1.f-snow)*(1.f-wet)*(1.f-sat(aperture))*(1.f-frame.grade.weight(dp));
    const F dust=.31f*stain+.137f*age-.25f*hue+.274f*splitIce-.19f*clean;
    // Entrained grit abrades the banks as scoured ice creeps. Use
    // the dust in the solid before dissolved salts enter the slab.
    const F eroded=dry*sat(.79f*scour+.42f*scarp+.36f*track.damage)*smooth(.015f,.22f,dust);
    const F tilt=dry*(.151f+.149f*fracture+.076f*pressure)+.124f*eroded;
    const auto visible=(tilt>0.f)&(dot(flanks,flanks)>0.f);
    if(any(visible)){
        // Downhill creep preferentially opens transverse cuts. Use the
        // slope of the supporting sheet, regular even on a level divide.
        const V flow=n*dot(n,s.bedGradient)-s.bedGradient;
        const V bank=flanks-n*dot(n,flanks)+flow*(.42f*dot(flow,flanks)/(.09f+dot(flow,flow)));
        // Keep the deflection under atan(1/sqrt(6)) at crossing cuts.
        const V delta=(bank-ng*dot(ng,bank))*tilt;
        ng=sel(visible,norm(ng*sqrtF(1.f+6.f*dot(delta,delta))-delta),ng);
    }
    // A resolved band contributes about .19 mean squared tangent slope
    // before scaling. Return its lost variance to the frosted interface.
    const F iceRough=rough+sq(.26f*frost*dry)+.19f*missing*sq(tilt);
    F mu=sat(-dot(d,ng));
    F incidence=sat(dot(ng,k));
    // The disk reaches the whole surface along one atmospheric path.
    // Energy terms use its transmittance. Legacy square-root terms use
    // its amplitude, retaining the existing diffuse normalization.
    F beam=0.f;
    if(any(terminator>0.f))beam=skylight::direct(frame,n,h,dp);
    const F rootBeam=sqrtF(sat(beam));
    const F solar=visibility*beam;
    F fineLight=sqrtF(sat(dot(ng,k)+.061f))*terminator*visibility;
    F correction=.713f*(fineLight-diffuse)/(1.f+rough);
    light=light+correction*rootBeam+1.013f*diffuse*(rootBeam-1.f);
    diffuse=(diffuse+correction)*rootBeam;
    F bend=sqrtF(sat(.41f+.59f*dot(ng,k)))*terminator*rootBeam;
    F scatter=.094f+.54f*diffuse+.339f*bend*(.45f+.55f*visibility);
    if(ephemeris::enabled()){
        light=light*shadeworld::displayGain();
        scatter=scatter*shadeworld::displayGain();
    }
    F spark=pow4(sat((crystals+.029f)*1.24f))*(.21f+.79f*diffuse);
    V out=d-ng*(2.f*dot(d,ng));
    F angle=dot(n,out);
    F scatterWidth=.047f+.186f*iceRough+.084f*fracture;
    auto sky=skylight::sample(frame,dp,n,ng,out,h,scatterWidth);
    // Incoming world light is attenuated before it joins the existing
    // powder and ice transfer. Keep the obscuration and wall exchange.
    if(const auto* arc=planetbounce::Sources<4>::get()){
        const F high=hi(0.f,h*1.e-6f-radiometry::base(4));
        auto pass=[&](F,V axis){
            return radiometry::solar<4>().light(high,hi(0.f,dot(n,axis)));
        };
        V incoming=planetbounce::irradiance(*arc,ng,n,h,pass);
        F drift=transmit(1.34f*cell.drift+17.f*cell.crystal);
        sky.ambient=sky.ambient+incoming*drift;
    }
    V skyFill=sky.ambient;
    if(coupled){
        // Diffuse exchange across a snow-covered slope. The locally
        // sheltered fraction sees nearby firn on the opposite wall.
        F cover=smooth(2.f,24.f,cell.snow);
        F cavity=sat(.24f+.46f*slope+.17f*fracture);
        F ground=.69f+.243f*cover;
        F pair=cavity*ground;
        F exchange=pair/hi(.461f,1.f-sq(pair));
        V bounce=skyFill*V(.893f,.924f,.947f)+V(.062f,.068f,.072f)*(terminator*solar);
        skyFill=skyFill+bounce*(.467f*exchange);
    }
    // Exchange from the surrounding firn remains visible under the body.
    if(any(skyClosure>0.f))skyFill=skyFill-sky.ambient*skyClosure;
    F polish=sat(.377f+.221f*frost+.251f*powderScale+.286f*rime-.11f*crack);
    // The archived contact already carries its fractional outflow.
    // Apply area once. Uncharted cracks only provide a local opening.
    const F exposedSalt=cap?track.stain:track.stain*sat(aperture);
    F rust=sat(dust+.64f*exposedSalt);
    F exposure=sat(slope+.29f*pressure+.19f*fracture);
    F patch=hi(.683f,1+.083f*striae+.087f*powderScale-.079f*brine+.039f*s.fine);
    // Ice walls, fracture lips and wind ridges bend the normal after
    // the generic mineral pass. Aim snow and bare-ice glints together.
    const F sun=sat(dot(ng,norm(k-d)));
    const F specWidth=1/(1+8*rough);
    const F specular=pow16(1-(1-sun)*specWidth)*specWidth;
    // Only wet bridges form a continuous glaze on the firn. Resolved
    // crystals still glitter independently in the direct beam.
    V powder=firn::powder(eyeSun,mu,dot(ng,k),rough,wet,exposure,sat(.47f+.25f*grain),
               terminator*solar*shadeworld::watts(),terminator,skyFill,sat(dust),polish,(.048f*wet+.659f*spark)*specular,firn::hueOf(h,dot(n,k)));
    powder=powder*(patch*hi(.68f,1+.329f*striae-.247f*brine+.081f*grain));
    // Bulk ice. Estimate where a refracted solar path enters the
    // porous top layer, then sample that displaced receiver's actual
    // terrain and its own fraction of the finite solar disk.
    // Dissolved minerals belong to the optical path through the ice.
    // Keep them out of surface moisture and all light returned by firn.
    const F solution=sat(brine+.37f*layer.salt);
    F porosity=sat(.41f+.293f*fracture+.238f*powderScale+.171f*grain+.221f*frost-.312f*pressure);
    F buried=sat(.48f+.233f*stain+.19f*occluded+.27f*solution-.284f*hue);
    F compression=sat(.781f*bare+.343f*solution+.152f*occluded);
    porosity=porosity*(1-.793f*compression);
    buried=buried+(1-buried)*compression;
    if(iceplates::enabled){
        porosity=sat(porosity+.28f*packed+.29f*seal-.101f*cleft-.083f*lens);
        buried=sat(buried+.34f*lens+.27f*cleft-.11f*seal);
        rust=sat(rust+.11f*seal+.22f*cleft*layer.salt);
    }
    F angleIce=sqrtF(hi(0,1-.582f*(1-sq(mu))));
    F depth=(1.14f+5.23f*buried+3.56f*fracture+2.671f*pressure)/hi(.19f,angleIce);
    F scatterRate=.064f+1.37f*sq(porosity)+.473f*crack;
    F radius=1/(.173f+scatterRate);
    F filter=smooth(2.84f,.37f,footprint/radius)*smooth(.97f,.61f,snow)*terminator;
    F solarFlux=solar*sat(.28f+.72f*dot(ng,k));
    F returnFlux=solarFlux;
    F prism=0;
    if(any(filter>0)){
        V s0=iceflow::inward(-k,ng);
        V along=s0-n*dot(n,s0);
        V dp2=dp-along*radius;
        F area=hi(footprint,.184f*radius);
        F reach=hi(t,len(dp2));
        auto sample=evaluate<true>(frame,dp2,reach,area,1.36f);
        V up=norm(V(frame.up)+dp2*(1/frame.r));
        V slope=sample.normal-up*dot(sample.normal,up);
        V normal=norm(up-slope);
        Intersection other{};
        other.dp=dp2;other.field.bed=sample.bed;
        other.t=(area/frame.projection)*1.e-6f;
        other.up=up;other.coverage=filter*hit.coverage;
        auto transfer=shadeworld::query(frame,other,horizon);
        F side=sat(.19f+.81f*dot(normal,k));
        // The shifted entrance may see over a ridge, but must still
        // receive the local body mask and projected plume at that point.
        F through=cast;
        if(frame.ashShadow&&any(side*transfer.vis*through>0.f)){
            // dp is on the reference sphere. Reconstruct the short
            // displacement from the actual receiver in eye metres.
            V entrance=d*t+(dp2-dp)*(1.f+h/frame.r)+up*(sample.bed-s.bed);
            through=through*frame.ashShadow->integrate<3>(entrance,F(1.f));
        }
        F back=sat(side*transfer.vis*through*beam+.147f*transfer.hit);
        returnFlux=mix(solarFlux,back,filter);
        // Trace the spread of two adjacent refracted shafts. Compression
        // raises flux, divergence reduces it. Grain scattering smooths the
        // caustic near the fold and limits the geometric gain.
        V s1=iceflow::inward(-k,normal);
        F contrast=dot(along,s1-s0)/(dot(along,along)+.127f);
        F gain=1/(.287f+sq(1+contrast));
        prism=filter*sat(.89f-.72f*porosity)*(.19f+.79f*returnFlux)*(gain-.777f);
    }
    auto slab=iceflow::slab(scatterRate,depth,.035f+.169f*solution+.35f*rust);
    F forward=sat(dot(d,k));
    V land=V(.028f,.068f,.128f)*sq(direct)*terminator+V(.0012f,.0027f,.0062f)
          +skyFill*V(.559f,.746f,.854f);
    V frontLight=land+V(.893f,.959f,1.023f)*(terminator*(.677f*solarFlux+.323f*returnFlux))*shadeworld::watts();
    V backLight=land+V(.754f,1.064f,1.061f)*(terminator*returnFlux*(.32f+1.35f*pow4(forward)))*shadeworld::watts();
    backLight=backLight*hi(.332f,1+.934f*prism);
    frontLight=frontLight*hi(.526f,1+.347f*prism);
    // Skylight and snow around the struck surface illuminate
    // the rear of a translucent shelf through a colder band of ice.
    V opposite=skylight::energy(powder)*(.217f+.673f*compression)*(.32f+.68f*terminator);
    V lightPipe=V(.019f,.228f,.316f)*(terminator*sat(.11f+.74f*returnFlux+.17f*direct));
    V backing=icePass(.36f+1.96f*compression)*(opposite+lightPipe);
    backLight=backLight+(backing+skyFill*.27f)*0.571f;
    if(iceplates::enabled){
        // A deep fissure occludes the open hemisphere. Along the banks
        // compressed clear ice transmits blue light from the thin lip.
        F masking=1/(1+.67f*cleft+.39f*lens);
        frontLight=frontLight*masking;
        backLight=backLight*icePass(.29f*wall+.41f*cleft);
    }
    V under=slab.reflectance*frontLight+(slab.transmittance-slab.clear)*backLight;
    under=under+slab.clear*V(.058f,.367f,.522f)*(backLight+land);
    // Broad green channel catches light escaping the upper cyan
    // shoulder. Preserve energy within the passband.
    F shoulder=hi(0,under.z-under.y)*(0.213f*compression);
    under=V(under.x,under.y+shoulder,under.z-shoulder);
    V ice=iceflow::display(under)*mix(V(.524f,.983f,1.036f),V(.843f,1.064f,1.041f),hue);
    F absorption=1.f/(1.f+0.934f*crack+.36f*solution+.235f*pressure);
    // Redistribute the existing skin absorption in linear energy.
    // T - T(1-T)*transfer stays in [0,1] and leaves the integral of
    // a uniform cut unchanged. The solar return sits above this skin.
    absorption=absorption*sqrtF(1.f-(1.f-sq(absorption))*eroded*collection);
    ice=ice*absorption+V(.293f,.792f,.996f)*(bevel+.083f*crest)*(.134f+.632f*diffuse);

    F chemical=sat((.063f+.35f*age)*(.33f*chaos+.21f*rime+.38f*stress+.23f*band)*(.72f+.47f*stain+.37f*grain));
    F salt=exposedSalt*(1.46f+.47f*grain+.62f*stain+.61f*splitIce-.57f*clean);
    chemical=sat(.61f*chemical+salt);
    if(walls)chemical=chemical*(1-.95f*wallSteep);      // on a wall salt and dust lie in its layers, not in loose lines
    V fines=mix(V(.262f,.111f,.076f),V(.819f,.467f,.251f),hue)*(.79f*light+.193f*scatter);
    ice=mix(ice,fines,chemical*.938f);
    // Reflection rays sample the same metric terrain at increasing
    // footprints. Distant rough ice integrates the reflected hemisphere.
    F grazing=1.f-mu;
    F fresnel=.018f+.982f*pow4(grazing)*grazing;
    const F openSky=sqrtF(sat(1.f-skyClosure));
    const V skyReturn=skylight::display(sky.environment)*openSky;
    V reflection=mix(iceDome(out,n,terminator)*openSky,skyReturn,
                     smooth(-.12f,.227f,angle));
    F trace=smooth(36.f,6.f,t)*smooth(.46f,.10f,angle)*smooth(.83f,.39f,snow)*smooth(.07f,.18f,fresnel);
    if(any(trace>0)){
        V tangent=out-n*angle;
        F covered=0;
        for(float reach:{6.f,127.f,3100.f}){
            F curvature=.5f*reach*reach*(1-sq(angle))/frame.r;
            V probe=dp+tangent*reach-n*curvature;
            F object=evaluate<false>(frame,probe,len(probe),reach*scatterWidth+footprint).bed;
            F gap=(object+frame.level-h-curvature)/reach-angle;
            covered=hi(covered,smooth(-1.f,1.f,gap/scatterWidth));
        }
        V ridge=mix(V(.076f,.153f,.232f),V(.31f,.483f,.607f),sat(incidence+.2f))*(.13f+.87f*terminator);
        reflection=mix(reflection,ridge,covered*trace);
    }
    F lit=solar*terminator;
    F star=skylight::solar(k,-d,ng,.081f+.182f*fracture+.053f*porosity,iceRough,.018f);
    // Smith masking reduces the contribution of grazing facets
    // when unresolved slopes terminate the reflected path.
    F a2=sq(.064f+.184f*fracture+.059f*porosity)+iceRough*.53f;
    F shadow=2*mu/hi(.0001f,mu+sqrtF(sq(mu)+a2*sat(1-sq(mu))));
    F reflected=sat(shadow*fresnel/(1+.842f*iceRough));
    V spec=V(.962f,.948f,.877f)*(star*lit*(1+.69f*compression))*shadeworld::watts();
    ice=skylight::display(mix(skylight::energy(ice),skylight::energy(reflection),reflected)+spec);
    F glass=sat((.61f*track.open+.19f*track.damage+.73f*splitIce)*(1-.67f*chemical));
    V floor=V(.027f,.219f,.325f)*(.043f+.967f*light);
    if(iceplates::enabled){
        // Fresnel return from the outer face is not attenuated a
        // second time by the path already integrated within the slab.
        glass=glass*(1-.48f*wall);
        floor=floor*(1/(1+.26f*wall+.74f*cleft+.141f*lens));
    }
    // Resolve the fissure and its floor within the ice first. Powder
    // returns its own light over both intact and broken ice.
    ice=mix(ice,floor,glass);
    V combined=sel(snow<1.f,mix(ice,powder,snow),powder);
    if(frame.ashShadow){
        V shaft=V(.027f,.186f,.279f)*(.26f+.834f*light);
        V edge=skyReturn*(.076f+.194f*wet);
        combined=mix(combined,shaft+edge,bore*.731f);
    }
    combined=mix(combined,powder,sat(.592f*track.rim+.46f*clean)*(1-.87f*splitIce));
    combined=combined*mix(V(.91f,.946f,.996f),V(.96f,.984f,1.03f),polar);
    // A band seen through the cover has to reach the ice and return.
    // Preserve the snow's own grain, cracks, drift and skylight.
    const F bandLight=lamina*sq(1-snow);
    F sheen=1.042f+.156f*grain+.328f*powderScale+.451f*bandLight;
    if(iceplates::enabled)sheen=mix(sheen,F(1.042f),.57f*wall);
    combined=combined*hi(.671f,sheen);
    // Reserve room for atmospheric path radiance above bright
    // ice. A shoulder per passband preserves detail near saturation.
    F lum=dot(combined,V(.2126f,.7152f,.0722f));
    if(coupled){
        // Young ice is cleaner at high strain. The broad illumination
        // component stays saturated even at the long end of the mip cone.
        F clear=sat(.23f+.58f*brine+.42f*compression+.47f*cell.stress)*(1-chemical);
        V blue=V(.547f,.947f,1.057f);
        combined=mix(combined,combined*blue,clear*(1-snow));
        combined=combined*(1.f-.089f*terminator);
    }
    if(polarLight::active()){
        // Recovered sky flux accompanies the projected curtains.
        // Snow redirects the broad component while exposed, smooth ice
        // reflects a narrower portion of the same off-axis emission.
        F optical=(1.34f*cell.drift+17.f*cell.crystal);
        F coated=sat(.64f*snow+.241f*rime+.227f*lamina);
        V albedo=mix(V(.076f,.246f,.339f),V(.832f,.921f,.987f),coated);
        V received=polarLight::down(n,ng,out,h*1.e-6f,reflected*(1-coated),frame.now);
        F pass=.623f*transmit(optical)*(.32f+.68f*sat(.79f+.46f*grain+.27f*patch));
        V light=received*albedo*(pass*.318309886f);
        combined=spectral::root(combined*combined+light);
    }
    if(cap&&coupled){
        F fluid=sat(2.6f*cell.discharge+.312f*cell.aperture);
        F throat=sat(1.38f*crack+.69f*bore+.463f*brine);
        F advancing=smooth(.41f,.84f,throat+.213f*stress+.129f*cell.pressure);
        F oxide=fluid*advancing*smooth(360.f,39.f,t);
        combined=mix(combined,V(.162f,.491f,.58f)*light+reflection*.36f,oxide*.58f);
        combined=skimmingSnow(frame,dp,n,ng,footprint,t,mu,cell,layer,slope,snow,light,powder,combined,s.glacialFracture());
    }
    if(walls){combined=combined*wallTone;const V fresh=powder*wallTone;const F shine=mix(dot(combined,V(.2126f,.7152f,.0722f)),.80f*dot(fresh,V(.2126f,.7152f,.0722f)),.75f*wallSteep);combined=mix(combined,V(1.005f,1.f,.995f)*(shine*1.10f),wallFrost);lum=dot(combined,V(.2126f,.7152f,.0722f));}
    F desat=(coupled?.168f:0.37f)*smooth(.28f,.97f,lum);
    combined=mix(combined,V(lum,lum,lum),desat);
    auto display=[](F x){
        F y=.927f*x;
        F excess=hi(0,y-0.729f);
        return y-excess+excess/sqrtF(1+sq(excess*4.8780488f));
    };
    V unlit(display(combined.x),display(combined.y),display(combined.z));
    if(metropolis::worldLamps(4)){
        V rho=mineralLight::ice(.64f*snow+.241f*rime+.227f*lamina);
        V extra=mineralLight::stone(d,t,ng,sat(rough),rho);
        V lit=mineralLight::add(combined,extra);
        return mineralLight::retain(hit.t,unlit,V(display(lit.x),display(lit.y),display(lit.z)));
    }
    return unlit;
}
