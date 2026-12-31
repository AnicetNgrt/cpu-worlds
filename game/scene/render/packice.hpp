#include "parts.hpp"
// Included from terrain.hpp within peri::geo.
// A plate overlain by recent snow floats near the hydrostatic waterline.
// Deformation at converging seams builds a bright sail. Diverging
// interfaces expose dark water and the refracting walls of the keel.
namespace packice {
struct Layer {F value;V gradient;};
template<int K> inline Layer relief(const Frame& f,V dp,F cone){
    Stratum field=f.layers[K];
    field.salt=int32_t(uint32_t(field.salt)+0x19a53f4bu);
    auto a=sample<true,true>(field,dp,-f.layers[K-1].origin);
    F weight=smooth(.91f,.154f,cone*field.scale);
    V gradient=V(field.axisU)*a.du+V(field.axisV)*a.dv+V(field.axisW)*a.dw;
    return {weight*a.h,gradient*weight};
}
struct Seam {F opening,sail,bank,age;V gradient;};
// Fold the exact 32 m planetary origin into the cell index. Only the
// small residual changes as a camera crosses the middle of a plate.
template<int Span> inline Seam layer(const Frame& f,const Intersection& hit,F cone,F swell,F pack,F heat,F warpX,F warpZ){
    F weight=smooth(.82f,.19f,cone*(1.f/Span));
    if(!any(weight>0.f))return {0,0,0,0,V(0)};
    const bool local=f.chart.active;
    float bx=local?f.chart.base.x:f.up.x*f.r;
    float bz=local?f.chart.base.z:f.up.z*f.r;
    constexpr float inv=1.f/Span;
    float X=std::floor(bx*inv),Z=std::floor(bz*inv);
    F x=((bx-X*Span)+(local?f.chart.rest.x:0.f)+hit.dp.x+warpX)*inv;
    F z=((bz-Z*Span)+(local?f.chart.rest.z:0.f)+hit.dp.z+warpZ)*inv;
    F ix=floorF(x),iz=floorF(z);
    x=x-ix;z=z-iz;
    I root=addi(muli(toI(ix+X),pitchX),muli(toI(iz+Z),pitchY));
    root=addi(root,ivec(Span*9139+0x159e5f91));
    F first=12,second=12,ax=0,az=0,bx2=0,bz2=0;
    F vx=0,vz=0,ux=0,uz=0;
    #pragma GCC unroll 1
    for(int q=0;q<9;q++){
        int dx=q%3-1,dz=q/3-1;
        I seed=addi(root,ivec(int32_t(uint32_t(dx)*pitchX+uint32_t(dz)*pitchY)));
        F a=corner(seed),b=corner(addi(seed,ivec(0x71a65439)));
        F mx=(dx+.5f)+.381f*a-x,mz=(dz+.5f)+.381f*b-z;
        F dist=sq(mx)+sq(mz);
        auto near=dist<first,next=dist<second;
        second=sel(near,first,lo(second,dist));
        first=lo(dist,first);
        bx2=sel(next,sel(near,ax,mx),bx2);
        bz2=sel(next,sel(near,az,mz),bz2);
        ax=sel(near,mx,ax);az=sel(near,mz,az);
        F u=corner(addi(seed,ivec(0x1af73c17)));
        F v=corner(addi(seed,ivec(0x5778d3c5)));
        ux=sel(next,sel(near,vx,u),ux);uz=sel(next,sel(near,vz,v),uz);
        vx=sel(near,u,vx);vz=sel(near,v,vz);
    }
    F invR=1.f/sqrtF(hi(.003f,sq(bx2-ax)+sq(bz2-az)));
    F nx=(bx2-ax)*invR,nz=(bz2-az)*invR;
    F dist=.5f*Span*(second-first)*invR;
    F relative=(vx-ux)*nx+(vz-uz)*nz;
    F stress=.816f*relative+.63f*(pack-.47f);
    F squeeze=smooth(-.21f,.95f,stress),pull=smooth(.093f,-1.13f,stress);
    F reach=(.004f+.029f*pull+.019f*heat)*Span*(.29f+1.28f*swell);
    F gauge=reach+.53f*cone;
    F cover=(reach/gauge)*smooth(1.11f,.28f,dist/gauge);
    F sail=(Span<60?.683f:1.55f)+squeeze*(Span<60?1.24f:4.29f);
    F width=sail+.49f*cone;
    F radial=dist/width;
    F band=(sail/width)*smooth(1.f,.029f,radial);
    F tip=(sail/width)*smooth(.81f,.24f,radial)*smooth(.018f,.35f,radial);
    F pressure=squeeze*(.51f+.49f*swell);
    F slope=(Span<60?.47f:.62f)*pressure*tip;
    F open=sat(cover*pull*1.421f*smooth(.063f,.72f,swell+.43f*pull));
    F edge=sat(band*(.18f+.82f*squeeze)*(.47f+.82f*swell));
    return {weight*open,weight*pressure*band,weight*edge,weight*(.67f*vx+.33f*vz),V(nx,0,nz)*(slope*weight)};
}
// The old maps are in geographic y. LEY2 expresses the annual
// thermal knots in sin² of the physical rotation latitude. Keep
// terrain tilts, stream addresses and the ice fracture lattice fixed.
// Depth, wet transfer and albedo all read this same fractional area.
struct ThermalPack { F fraction, warmth; };
inline ThermalPack field(V n,F ridges,F lake) {
    if(!biosphere::seasonal())
        return {smooth(.803f,.965f,absF(n.y)+ridges*.048f),F(0)};
    // Lake is the elevation of the free surface over the datum.
    // The sea is saline. Fade to fresh water across mixed outlets.
    F rim=hi(0.f,lake);
    F mean=ecology::temperature(biosphere::latitude(n),rim);
    F freezing=-1.8f*(1.f-smooth(0.f,1.f,rim));
    // Distribution of unresolved seasonal cooling, with a small
    // advective ridge bias. No dependence on pixel or thread order.
    F fraction=smooth(-2.2f,3.8f,freezing-mean+.8f*ridges);
    return {fraction,sat(.174f+.034f*(mean-freezing))};
}
// The same temperature and mixed-water mask drive the submerged
// receiver, the raised ice contact and the independent station query.
// A positive limit permits a phase claim when the area saturates.
// Both water temperatures must clear their limits at mixed outlets.
struct Limits {F liquid,frozen;};
inline ThermalPack at(V n,F ridges,F lake,double clock,Limits* margin=nullptr){
    if(!biosphere::seasonal()){
        if(margin){
            F polar=absF(n.y)+ridges*.048f;
            // Keep the mixed classification through float direction rounding.
            *margin={.802998f-polar,polar-.965002f};
        }
        return field(n,ridges,lake);
    }
    F rim=hi(0.f,lake);
    F fresh=smooth(0.f,1.f,rim);
#if __has_include("season-field.hpp")
    auto water=season::waterField(n,rim,ephemeris::seasonStands);
    if(any(fresh>0.f)){water.freshC=-1.5f-.6f*snowmap::degrees(n,rim);water.lakeIce=smooth(.55f,-3.6f,water.freshC);}      // a lake freezes and thaws with the snow on the land round it
    // At a mixed mouth both phases must clear their transition
    // before the entire footprint can support an open-water berth.
    if(margin){
        F wet=water.freshC-.55f,salt=water.seaC+1.45f;
        F frozen=-3.6f-water.freshC,pack=-4.65f-water.seaC;
        // A cubic blend can round to 1 before the final saline
        // contribution disappears. Use the surveyed head for support.
        auto lower=[&](F a,F b){return sel(rim>0.f,sel(rim<1.f,lo(a,b),b),a);};
        *margin={lower(salt,wet)-.001f,lower(pack,frozen)-.001f};
    }
    F area=sel(fresh<1.f,mix(water.seaIce,water.lakeIce,fresh),water.lakeIce);
    F excess=mix(water.seaC+1.8f,water.freshC,fresh);
    return {area,sat(.174f+.034f*excess)};
#else
    (void)clock;
    if(margin){
        F deficit=-1.8f*(1.f-fresh)-ecology::temperature(biosphere::latitude(n),rim)+.8f*ridges;
        *margin={-2.201f-deficit,deficit-3.801f};
    }
    return field(n,ridges,lake);
#endif
}

// The thermal response is the area of frozen water. Place the ice on
// the thicker parts of the same relief that gives the plate its visible
// edge. A falling temperature therefore expands an existing floe.
struct Prepared {
    bool ready=false;
    ThermalPack pack;
};
inline F rank(F value){
    // Empirical CDF of the weighted, independent cubic carriers. Use
    // symmetry so opposite relief has exactly complementary support.
    // A [2/2] fit in squared relief avoids a per-pixel lookup.
    // Peak CDF error on 4,194,304 samples was 0.00023.
    F x=absF(value),s=sq(x);
    F top=x*(.9269636f+s*(.1989211f+s*.105144f));
    F area=lo(.5f,top/(1.f+s*(.9920453f+s*.4867446f)));
    return sel(value<0.f,.5f+area,.5f-area);
}
inline F fraction(F rank,F thermal,F width){
    // Integrate a quadratic filter over a reflected distribution at
    // both boundaries. This retains zero and unit occupancy exactly,
    // with average frozen area equal to the thermal concentration.
    F slope=.5f/width;
    auto edge=[&](F x){return ease(sat(.5f+x*slope));};
    F area=edge(thermal-rank)-edge(-thermal-rank)+edge(thermal+rank-2.f);
    return sat(area);
}
template<int K> inline F thickness(const Frame& f,V dp){
    Stratum field=f.layers[K];
    field.salt=int32_t(uint32_t(field.salt)+0x19a53f4bu);
    return sample<false,true>(field,dp,-f.layers[K-1].origin).h;
}
__attribute__((noinline)) inline F floes(const Frame& f,V dp,F cone,F area){
    // Thickness at 134, 30, 7.53 and 1.85 m. These bands have the
    // same seed, phase and orientation as relief<K>. Smaller contours
    // give way to a broader distribution under a long optical exposure.
    F h=thickness<8>(f,dp)+.401f*thickness<9>(f,dp)+
         .194f*thickness<10>(f,dp)+.061f*thickness<11>(f,dp);
    F half=lo(.52f,sqrtF(.000676f+.000281f*sq(cone)));
    F wet=fraction(rank(h),area,half);
    F gain=smooth(87.f,8.f,cone);
    return sel((area>0.f)&(area<1.f),mix(area,wet,gain),area);
}
inline ThermalPack surface(const Frame& f,const Intersection& hit,V d){
    auto field=at(hit.up,hit.field.ridges,hit.field.lake,f.exposure);
    if(f.id==0&&banquise::standing){field.fraction=sel(hit.field.lake>1.f,field.fraction,F(0));if(!any(field.fraction>0.f))return field;}      // the sea's ice is drawn by banquise.hpp; lakes keep theirs
#if __has_include("season-field.hpp")
    if(!biosphere::seasonal())return field;
    F depth=(f.level-7790.f-hit.field.lake)+hit.field.raw;
    F width=hit.t*(1.e6f*f.projection/2.52f);
    auto active=(field.fraction>0.f)&(field.fraction<1.f)&(depth<2.f)&(width<87.f)&(hit.coverage>0.f);
    if(!any(active))return field;
    F nv=sat(-dot(d,hit.up));
    // The sensor sweep is the same on liquid and solid water.
    V sweep=littoral::footprintTravel(f,d,hit.up,nv,hit.field.lake,1.f/56.f);
    F cone=sqrtF(sq(width/hi(.14f,nv))+.5f*dot(sweep,sweep));
    F cover=floes(f,hit.dp,cone,field.fraction);
    field.fraction=sel(active,cover,field.fraction);
#endif
    return field;
}

// Gate on the actual angular cone and water column. A telephoto
// barrel retains the same physical aperture across the terrain horizon.
// At grazing incidence the oblique footprint can only be larger.
IN_WATER void contact(const Frame& f,const Horizon* horizon,V d,Intersection& hit,Prepared* prepared=nullptr)
#ifdef PART_WATER
{
    if(prepared)prepared->ready=false;
    F width=hit.t*(1.e6f*f.projection/2.52f);
    F delta=(f.level-7790.f-hit.field.lake)+hit.field.raw;
    if(!any((width<22.f)&(delta<.68f)&(hit.coverage>0.f)))return;
    auto pack=surface(f,hit,d);
    if(prepared){prepared->pack=pack;prepared->ready=true;}
    F area=pack.fraction;
    if(!any(area>0.f)){
        littoral::swellContact(f,horizon,d,hit);
        return;
    }
    auto base=hit;
    littoral::swellContact(f,horizon,d,hit);
    F wet=(f.level-7790.f-base.field.lake)+base.field.raw;
    F cap=area*smooth(.3f,-1.57f,wet);
    F nv=sat(-dot(d,base.up));
    F cone=base.t*(1.e6f*f.projection/2.52f)/hi(.14f,nv);
    cap=cap*smooth(22.f,4.7f,cone)*smooth(.04f,.226f,nv);
    if(!any(cap>0.f))return;
    // The short wind sea is filtered by stiff ice. The snow load and
    // ice freeboard are sub-metre displacements, like the water swell.
    auto drift=relief<10>(f,base.dp,cone);
    auto sheet=relief<9>(f,base.dp,cone);
    F height=.194f+.141f*sheet.value+.078f*drift.value;
    V tangent=(d+base.up*nv)*(f.r/f.eye);
    F slip=height*(-nv)/(.017f+nv*nv);
    F raw=dot(base.field.bedGradient,tangent);
    hit.t=mix(hit.t,hi(.00000000001f,base.t+slip*1.e-6f),cap);
    hit.dp=mix(hit.dp,base.dp+tangent*slip,cap);
    hit.field.raw=mix(hit.field.raw,base.field.raw+raw*slip,cap);
}
#else
;
#endif
__attribute__((noinline)) inline V material(const Frame& f,const Intersection& hit,V d,V ng,V c,
       const climate::Air& air,F warmth,F ice,F land,F h,F grain,F visibility,F terminator,F pixel,
       summit::Light rays,const littoral::Swash::Plate* source=nullptr){
    V n=hit.up;
    F axial=dot(n,key());
    F snow=smooth(.44f,.039f,warmth)*smooth(.312f,.95f,ice);
    F heat=sat(.082f+1.53f*warmth+.108f*grain);
    F mean=sat(.173f+ice*.79f+snow*.103f-.28f*heat);
    F nv=sat(-dot(n,d));
    F cone=hi(.0001f,pixel/hi(.111f,nv));
    F support=ice*(1.f-land);
    F active=smooth(213.f,26.f,cone)*support;
    Seam a{0,0,0,0,V(0)},b=a;
    Layer k9{0,V(0)},k10=k9,k11=k9,k12=k9,k13=k9,k14=k9;
    if(any(active>0.f)){
        auto k8=relief<8>(f,hit.dp,cone);
        k9=relief<9>(f,hit.dp,cone);
        k10=relief<10>(f,hit.dp,cone);
        k11=relief<11>(f,hit.dp,cone);
        F swell=sat(.435f+.58f*k8.value+.64f*k9.value+.39f*k10.value+.267f*k11.value);
        F wx=32.1f*k8.value+9.81f*k9.value+2.55f*k10.value+.47f*k11.value;
        F wz=13.9f*k8.value-9.08f*k9.value+2.31f*k10.value-.39f*k11.value;
        a=layer<256>(f,hit,cone,swell,air.convergence,heat,wx,wz);
        b=layer<32>(f,hit,cone,swell,air.convergence,heat,wx*.47f+1.86f*k10.value,wz*.47f-.58f*k11.value);
        if(any((cone<.63f)&(support>0.f))){
            k12=relief<12>(f,hit.dp,cone);
            if(any((cone<.117f)&(support>0.f))){
                k13=relief<13>(f,hit.dp,cone);
                k14=relief<14>(f,hit.dp,cone);
            }
        }
    }
    F pressure=sat(a.sail+.71f*b.sail);
    F edge=sat(.81f*a.bank+.79f*b.bank);
    F rime=sat(.54f+.54f*k11.value+.31f*k12.value+.24f*k13.value+.18f*k14.value);
    F fragment=sat(.547f+.74f*k10.value+.91f*k11.value+.43f*k12.value);
    F crust=sat(.516f+.28f*a.age+.163f*b.age+.26f*k9.value+.21f*k10.value-.16f*grain);
    F pond=smooth(.142f,-.194f,k9.value*.57f+k10.value*.43f+.216f*a.age+.227f) * heat;
    F dust=sat(.196f+snow*.36f+crust*.41f+.173f*rime-.617f*edge-.49f*pond);
    F gate=1.f-smooth(15.f,87.f,cone);
    F crack=sat((a.opening+.581f*b.opening)*(.817f+.67f*heat)*(.56f+.85f*fragment));
    F open=mix(.027f+.092f*heat,crack,gate);
    // Flat leads between fractured plates keep the existing sea
    // spectrum, transmitted floor and reflection of the real sky.
    V gradient=k9.gradient*.174f+k10.gradient*.215f;
    gradient=gradient+a.gradient+b.gradient;
    V local=k11.gradient*.057f+k12.gradient*.016f+k13.gradient*.00371f+k14.gradient*.00086f;
    gradient=gradient+local*(1.04f+3.99f*edge+2.97f*pressure);
    gradient=gradient-n*dot(n,gradient);
    V normal=norm(n-gradient);
    F sunlight=sat(dot(normal,key()));
    F slope=sat(dot(n,normal));
    F enclosure=1.f-.413f*edge*(1.f-.79f*fragment);
    F scatter=.138f+.581f*rime+.11f*crust;
    const bool wetOnly=biosphere::seasonal();
    F micro=smooth(36.f,6.f,cone);
    V hard=V(.174f,.381f,.506f)*(.49f+.63f*scatter);
    V base=mix(hard,V(.728f,.854f,.914f)*(.828f+.24f*scatter),dust);
    base=mix(base,V(.028f,.188f,.293f),sat(pond+.134f*edge));
#if __has_include("season-field.hpp")
    if(wetOnly&&source){
        // A pack covering half a pixel contains intact ice on one side
        // and a liquid lead on the other. Mix their linear powers exactly
        // once. The plate's own transmission depends only on its state.
        F plate=sat(.963f+snow*.103f-.28f*heat);
        F area=ice*plate*(1.f-open);
        V wet=skylight::energy(c);
        // Snow, clear ice and pressure ridges receive exactly the
        // incident field on this water column. Deep ridges redirect
        // a portion through thicker blue ice, without intrinsic glow.
        V dusted=base*(enclosure*(.93f+.183f*pressure));
        V crystal=V(.103f,.434f,.596f)*(.64f+.31f*rime);
        V tint=mix(dusted,crystal,pressure*(.74f-.21f*dust));
        V cool=tint*sunlight;
        V warm=tint*sat(dot(normal,peri::sunlight()));
        V diffuse=tint*(source->sky*(.729f+.25f*slope)+source->artificial);
        if(any((micro>0.f)&(support>0.f))){
            // Split the power entering the ice from the light
            // reflected by the outer facets. Clear ice has index 1.31.
            F cosine=sat(-dot(normal,d));
            F square=lo(.891f,.071f+.144f*dust+.037f*edge+.011f*sq(cone));
            F f0=.018f+.013f*dust;
            F breadth=micro*(.59f+.38f*pond);
            auto reflectance=[&](F c){
                return f0+(1.f-f0)*pow4(1.f-c)*(1.f-c);
            };
            auto star=[&](V axis,float radius,V through,V flux){
                F ci=sat(dot(axis,normal));
                // Skip a hidden star only if every contributing detector
                // has zero directional power or the facet faces away.
                if(!any((ci>0.f)&(flux.x+flux.y+flux.z>0.f)))return through;
                V bisector=axis-d;
                F q=hi(.00001f,dot(bisector,bisector));
                F A=lo(.92f,square+(.25f*sq(F(radius)))/q);
                F h=sat(dot(normal,bisector)/sqrtF(q));
                F density=A/sq(1.f+(A-1.f)*sq(h));
                F nl=cosine*sqrtF(A+(1.f-A)*sq(ci));
                F nv=ci*sqrtF(A+(1.f-A)*sq(cosine));
                F scale=ci*density/hi(.003f,2.f*(nl+nv));
                F polished=reflectance(sat(.5f*sqrtF(q)))*breadth;
                return through*(1.f-polished)+littoral::monoWater(scale*polished);
            };
            cool=star(key(),shadeworld::sourceRadius(),cool,source->primary);
            warm=star(peri::sunlight(),shadeworld::sourceRadius(1),warm,source->secondary);
            V mirror=d-normal*(2.f*dot(d,normal));
            V skyEnergy=source->sky;
            F local=smooth(84000.f,37000.f,f.altitude)*smooth(38.f,7.f,cone);
            if(f.dome&&any((local>0.f)&(skyEnergy.x+skyEnergy.y+skyEnergy.z>0.f))){
                // Use the directional dome response relative to
                // its own mean. The local column sets the power.
                V directional=f.dome->specular(mirror,lo(.65f,sqrtF(square)));
                V mean=f.dome->ambient(n);
                auto relative=[](F a,F b){return a/hi(.0000001f,b);};
                V shape(relative(directional.x,mean.x),relative(directional.y,mean.y),
                        relative(directional.z,mean.z));
                skyEnergy=mix(skyEnergy,skyEnergy*shape,local);
            }
            F reflected=reflectance(cosine)*breadth/(1.f+.51f*square);
            F opening=rays.open*smooth(-.24f,.33f,dot(n,mirror));
            diffuse=mix(diffuse,skyEnergy*opening,reflected);
        }
        cool=cool*source->primary;
        warm=warm*source->secondary;
        V solid=skylight::positive(cool+warm+diffuse);
        V combined=mix(wet,solid,area);
        // Retain the per-star proportions used by pressure screens
        // and by a partially obscuring bank on this same detector.
        auto& field=foliage::flux;
        V liquid=wet*(1.f-area);
        F fraction=(1.f-land)*area;
        auto update=[&](V prior,V direct){
            V sum=liquid*prior+direct*fraction;
            auto ratio=[](F part,F total){return sat(part/hi(.0000001f,total));};
            V next(ratio(sum.x,combined.x),ratio(sum.y,combined.y),ratio(sum.z,combined.z));
            return sel(fraction>0.f,next,prior);
        };
        field.soilKey=update(field.soilKey,cool);
        field.soilWarm=update(field.soilWarm,warm);
        return sel(area>0.f,skylight::display(skylight::positive(combined)),c);
    }
#endif
    F clear=visibility*smooth(-.024f,.119f,axial);
    V sky=V(.147f,.257f,.436f)*terminator;
    F influence=smooth(.127f,.031f,hit.t);
    // On seasonal maps the land receiver already integrated its snow
    // history, exposed substrate and the canopy in front of it. Pack
    // ice can replace only the unoccluded water part of this sample.
    V landSky=sky;
    if(f.dome&&any(influence>0.f)){
        if(any(support>0.f))sky=mix(sky,f.dome->ambient(normal),influence);
        if(!wetOnly&&any(land>0.f))landSky=mix(landSky,f.dome->ambient(ng),influence);
    }
    V light=V(1.08f,1.015f,.953f)*(sunlight*clear)*shadeworld::watts()+sky*(.729f+.25f*slope)+V(.004f,.007f,.014f)*nightfall::left(axial);
    V transmission=V(.024f,.113f,.147f)*(pressure*(1.f-sunlight)*terminator);
    V spec=V(0);
    if(any((micro>0.f)&(support>0.f)))
        spec=summit::reflection(f,d,normal,n,rays,terminator,.06f+.124f*edge,1.f-.44f*dust,cone);
    V energy=base*light*(enclosure*(.93f+.183f*pressure))+transmission+spec*(micro*(.59f+.38f*pond));
    V sea=skylight::display(skylight::positive(energy));
    if(wetOnly){
        // The caller supplies only the aquatic part of a mixed footprint.
#if __has_include("season-field.hpp")
        // A pack covering half a pixel contains intact ice on one side
        // and a liquid lead on the other. Mix their linear powers exactly
        // once. The plate's own transmission depends only on its state.
        F plate=sat(.963f+snow*.103f-.28f*heat);
        F area=ice*plate*(1.f-open);
        V wet=skylight::energy(c);
        V joined=mix(wet,skylight::positive(energy),area);
        return sel(area>0.f,skylight::display(skylight::positive(joined)),c);
#else
        V water=mix(c,sea,mean*(1.f-open));
        return mix(c,water,ice);
#endif
    }
    // Mountain summits and cliffs retain their actual relief, stratigraphy,
    // reflected light and the shadow from each neighboring wall.
    F facing=sat(dot(ng,n));
    F deposit=smooth(.31f,.92f,facing)*sat(.49f+snow*.54f+.217f*grain);
    F cover=smooth(7790.f,7825.f,h);
    V landLight=V(1.049f,1.013f,.939f)*(sat(dot(ng,key()))*clear)+landSky+V(.004f,.006f,.009f)*nightfall::left(axial);
    V glaze=skylight::display(skylight::positive(landLight*V(.663f,.816f,.906f)));
    V dry=mix(c,glaze,deposit*(.47f+.25f*cover));
    V combined=mix(c,sea,mean*(1.f-open));
    combined=sel(land<1.f,combined,c);
    return mix(c,mix(combined,dry,land),ice);
}
}
