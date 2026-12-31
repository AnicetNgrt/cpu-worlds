#pragma once
#include "parts.hpp"
#include "canyon-beds.hpp"
#include "crew-pieces.hpp"
#include "earth.hpp"
#include <optional>
#include "earth9.hpp"
#include "civ-ground.hpp"
#include "simd.hpp"
#include "earth.hpp"
#include "screen-size.hpp"
#include <algorithm>
#include <atomic>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>
#include "polar.hpp"
#include "simd.hpp"
#include "ground-material.hpp"
#if __has_include("season-field.hpp")
#include "season-field.hpp"
#endif
#include "biome-suitability.hpp"
#include "biome-suitability.hpp"
#include "voxel.hpp"
#include "weather.hpp"
#include "airlight.hpp"
#include "foliage-path.hpp"
#if __has_include("airflow.hpp")
#include "airflow.hpp"
#endif
#include "glaciology.hpp"
#include "river-echo.hpp"
#include "transport.hpp"
#include "biomass.hpp"
#include "climate.hpp"
#include "seedbed.hpp"
#include "riparian.hpp"
#include "submerged.hpp"
#include "wash-scope.hpp"
#include "materials/material.hpp"
namespace peri::geo {
struct Point {
    V dp;
    F delta;
};
// PERI_FAR_GROUND=1, see far-ground3-patch.py
inline bool farGround(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
struct Ray {
    const Frame& frame;
    V ray,up;
    F cosine,dd;
    static constexpr int wide=int(sizeof(F)/4);
    bool exact=false;double along[wide],square[wide],stand=0;      // up.ray and ray.ray as they really are, not as unit vectors; the eye's distance
    __attribute__((noinline)) void sharpen(){
        alignas(64) float d[3][wide];std::memcpy(d[0],&ray.x,sizeof(F));std::memcpy(d[1],&ray.y,sizeof(F));std::memcpy(d[2],&ray.z,sizeof(F));
        const double u[3]={frame.up.x,frame.up.y,frame.up.z},l=std::sqrt(u[0]*u[0]+u[1]*u[1]+u[2]*u[2]);stand=frame.eye;exact=true;
        for(int i=0;i<wide;++i){along[i]=(d[0][i]*u[0]+d[1][i]*u[1]+d[2][i]*u[2])/l;square[i]=double(d[0][i])*d[0][i]+double(d[1][i])*d[1][i]+double(d[2][i])*d[2][i];}
    }
    __attribute__((noinline)) F rise(F metres)const{
        alignas(64) float t[wide];std::memcpy(t,&metres,sizeof(F));
        for(int i=0;i<wide;++i){const double m=t[i],twice=m*(m*square[i]+2*stand*along[i]);t[i]=float(twice/(std::sqrt(std::max(0.,stand*stand+twice))+stand));}
        F r;std::memcpy(&r,t,sizeof(F));return r;
    }
    // First meeting with the sphere `deep` metres under the eye; where there is none, the nearest point.
    __attribute__((noinline)) F meet(F deep,F& root)const{
        alignas(64) float t[wide],h[wide];std::memcpy(h,&deep,sizeof(F));
        for(int i=0;i<wide;++i){const double c=-stand*along[i],k=c*c-square[i]*h[i]*(2*stand-h[i]);h[i]=float(k>0?1:-1);t[i]=float(k>0?square[i]>0?(double(c)-std::sqrt(k))/square[i]:0:c/std::max(1e-9,square[i]));}
        std::memcpy(&root,h,sizeof(F));F r;std::memcpy(&r,t,sizeof(F));return r;
    }
    Ray(const Frame& f,V d,F pixel):frame(f),ray(d),up(f.up){
        cosine=dot(ray,up);
        dd=f.projection;
        if((farGround()||Frame::byPixel())&&__builtin_expect(6.e-8f*f.eye>.1f*f.r*f.projection&&f.projection>0.f,0))sharpen();
    }
    inline Point at(F metres)const{
        if(__builtin_expect(exact,0)){const F dr=rise(metres);return {(ray*metres-up*dr)*(frame.r/hi(.001f,frame.eye+dr)),dr};}
        // |eye + ray*t| - |eye|, rationalized to retain local precision.
        F twice=metres*(metres+2*frame.eye*cosine);
        F dr=twice/(sqrtF(frame.eye*frame.eye+twice)+frame.eye);
        V dp=(ray*metres-up*dr)*(frame.r/hi(.001f,frame.eye+dr));
        return {dp,dr};
    }
    inline F footprint(F t)const{return hi(.00003f,t*dd);}
    // The full lighting sample already carries the gradient. Close the
    // residual from the last bounded secant against its local tangent
    // plane. Cap this step to the detector support and keep the original
    // still-water boundary through inland reservoirs and ocean shelves.
    inline void settle(F& t,Point& p,F footprint,const Surface& field)const{
        if(frame.altitude>=105000.f)return;
        F gap=frame.clearance+p.delta-field.bed;
        F radial=dot(ray,up+p.dp*(1/frame.r));
        F gradient=dot(field.normal,ray-up*radial)-radial;
        F use=smooth(0.05f,.184f,gradient)*0.967f;
        if(frame.id==0)use=use*smooth(0.f,.67f,field.raw-frame.low-field.lake);
        if(frame.altitude>92000.f)use=use*smooth(105000.f,92000.f,frame.altitude);
        F step=gap*gradient/hi(.00001f,sq(gradient)+0.0042250f);
        F cap=footprint*1.34f;
        t=hi(.00001f,t+lo(cap,hi(-cap,step))*use);
        p=at(t);
    }
};
struct Intersection {
    F t,coverage;
    Surface field;
    V up;
    F light,az,rank;
    V dp;
    V cutAt=V(0.f),cutSide=V(0.f);F cutDown=F(-1.f),cutFoot=F(99.f),cutLean=F(0.f);      // the side of a cut, civ-cut-land.hpp: true point, into the bank, metres below the edge and above the floor
};
// A ray that misses the ground, or only grazes it, has no ground to speak of. While the ground is shaded it borrows that of a ray beside it:
// many questions are asked of all sixteen rays at once, and empty sky must not answer them.
inline void borrow(Intersection& hit,V& d){
    const unsigned here=(hit.coverage>.5f);if(!here||here==0xffffu)return;
    alignas(64) int from[16];
    for(int i=0;i<16;++i){int best=i;for(int k=0;k<16&&!(here>>best&1u);++k){if(i-k>=0&&(here>>(i-k)&1u))best=i-k;else if(i+k<16&&(here>>(i+k)&1u))best=i+k;}from[i]=best;}
    const I take=_mm512_load_si512(from);
    const auto move=[&](void* at,size_t size){F v;for(size_t k=0;k<size;k+=sizeof(F)){std::memcpy(&v,static_cast<char*>(at)+k,sizeof v);v=F(_mm512_permutexvar_ps(take,v.v));std::memcpy(static_cast<char*>(at)+k,&v,sizeof v);}};
    static_assert(sizeof(Intersection)%sizeof(F)==0);const F share_=hit.coverage;move(&hit,sizeof hit);hit.coverage=share_;move(&d,sizeof d);
}
#include "umbra.hpp"
#include "skylight.hpp"
#include "beacons.hpp"
#include "mineral-lamp.hpp"
#include "drift.hpp"
#include "mineral.hpp"
#include "volcano-near.hpp"
#include "ashshadow.hpp"
#include "bed-face.hpp"
#include "planet-bounce.hpp"
#include "igneous.hpp"
#include "lake-crust.hpp"
#if __has_include("glacial.hpp")
#include "glacial.hpp"
#endif
#include "lunar.hpp"
#include "made-of.hpp"
#include "land-look.hpp"
#include "rain-film.hpp"
#include "whitewater.hpp"
#include "ocean.hpp"
#include "water-contact.hpp"
#include "province.hpp"
#include "terrestrial.hpp"
#include "land-floor.hpp"
#include "ranges-cover.hpp"
#include "closure.hpp"
#include "bankcoat.hpp"
#include "landcover.hpp"
#include "landcover9.hpp"
#include "snow.hpp"
#include "canyon-strata.hpp"
#include "cut-earth.hpp"
#include "wall-beds.hpp"
#include "ranges-trees.hpp"
#include "alpine.hpp"
#include "brook.hpp"
#include "ranges-seep.hpp"
#include "ranges-beach.hpp"
#include "turf.hpp"
#include "open-earth.hpp"
#include "herb-cover.hpp"
#include "lacustrine.hpp"
#include "ranges-rock.hpp"
#include "ranges-falls.hpp"
#include "broad-biome.hpp"
#include "summit.hpp"
#include "banquise.hpp"
#include "packice.hpp"
#include "water-ice.hpp"
// One detector cone controls geometry, solar footprints and replacement
// of unresolved foliage by the actual set of trees. At grazing incidence
// avoid scanning a long strip of terrain by transferring the far part to
// the on-demand crown integrator. It looks up the very same root cells.
inline bool standVolume(){
    static const bool on=screen::by("trees");
    return on;
}
// Height in pixels below which a tree belongs to the volume. 0 = the old rule in metres.
inline float treeSize(){
    return standVolume()?6.f:0.f;
}
// Share of a tree that stands alone, over the logarithm of its height in pixels.
inline float standsAlone(float pixels){
    const float n=treeSize();
    if(pixels<=n)return 0.f;
    if(pixels>=1.5f*n)return 1.f;
    const float x=std::log(pixels/n)*2.4663035f;
    return x*x*(3.f-2.f*x);
}
// A crown may leave the list of individual trees only after its full
// weight has passed to the stand. Use the growth law's bound here and
// in the optical walk so their supports cannot end at different trees.
namespace wild {
inline constexpr double cell=6.125;
inline constexpr float TALLEST=56.f,GIANT=46.f,BIRCH=1.12f;
}
constexpr float tallestTree=std::max(wild::TALLEST*wild::BIRCH,wild::GIANT),smallestTree=2.4f;
// Even a tall tree belongs to the integrated stand once the pixel
// covers its root cell. The same aperture owns the broad phase, the
// individual tree, and the complementary area in eye and shadow rays.
inline float individualWidth(){
    return std::min(tallestTree/treeSize(),float(wild::cell));
}
inline float individualTree(const Camera& c,float height,float distance){
    const float pitch=float(screen::metres(c,distance));
    const float limit=individualWidth();
    if(pitch>=limit)return 0.f;
    const float extent=std::min(std::max(height,smallestTree),limit*treeSize());
    return standsAlone(extent/std::max(pitch,1.e-9f));
}
struct GroveLens {
    float geometry=1.f, optical=1.f, shell=1.f, fine=0.f;
    GroveLens()=default;
    explicit GroveLens(const Frame& frame){
        auto ramp=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3.f-2.f*x);};
        float pitch=frame.projection*(2.f/2.52f);
        // A 1.0185 mrad reference pixel at 1080p. A narrow, grazing
        // detector requests the same world cells as a nadir observer
        // with equal projected support. TreeRange::Scope restricts the
        // visit to the inhabited portions of this worker's cone.
        optical=std::clamp(.001018518519f/std::max(.000001f,pitch),1.f,1000.f);
        float altitude=frame.altitude-7790.f;
        float detail=ramp((1.28f-altitude*pitch)/.74f);
        fine=detail*ramp((frame.altitude-108000.f)/23000.f);
        geometry=treeSize()>0.f?std::clamp(individualWidth()/(std::max(1.e-9f,pitch)*2140.f),.25f,4000.f):optical;
        shell=ramp((182000.f-frame.altitude)/31000.f);
    }
    bool beyondHorizon(const Frame& f)const{
        return f.altitude>182000.f&&f.altitude<=10420.f+2140.f*geometry;
    }
    float reach()const{return (standVolume()?18600.f:9600.f)*optical;}
    F moments(F meters,F pitch)const{
        F radial=standVolume()?sat((18600.f*optical-meters)/(3400.f*optical)):sat((9600.f*optical-meters)/(3400.f*optical));
        F projected=sat((10.4f-pitch)*(1.f/4.3f));
        // A detector cannot exceed either support, but both tests
        // describe the same ray. Give the limiting support one ramp.
        F transfer=shell*ease(lo(radial,projected));
        if(fine>0.f)transfer=transfer*(1.f-fine*smooth(1.42f,.61f,pitch));
        return transfer;
    }
    static F shadow(F range,F transfer,F fraction){
        // Resolved shadows retire before the projected branches. The
        // global area integral already blocked fraction*(1-transfer)
        // of each beam. Fill only the remaining aperture.
        F moved=ease(sat((range-921.f)/719.f));
        return sat(moved-fraction*(1.f-transfer));
    }
    F unresolved(F meters,F pitch)const{
        return (treeSize()>0.f?F(1.f):smooth(1274.f,2140.f,meters/geometry))*(1.f-moments(meters,pitch));
    }
};
// The continuous distribution below is the population represented
// by TreeRange, after integrating local root acceptance and the
// projected area of each crown. It returns area, never a color.
inline F occupiedCrown(F cover,F accepted){
    F c=sat(cover);
    if(!any((accepted>0.f)&(accepted<1.f)))return c*accepted;
    // Thin the roots before projecting overlapping crowns. For a Poisson
    // stand, the open fraction (1-c) becomes pow(1-c,accepted). This [2/2]
    // approximation stays monotone at a closed canopy and preserves both
    // root limits. Evaluate as two nonnegative terms to avoid cancellation.
    F roots=accepted*(1.f-.5f*c);
    F gaps=(1.f-accepted)*((1.f-c)+sq(c)*(2.f-accepted)*(1.f/12.f));
    return c*(roots/(roots+gaps));
}
inline F woodlandArea(F cover,const Intersection& hit,F h,F width=F(0.f)){
    V bed=hit.field.bedGradient;
    V tangent=bed-hit.up*dot(hit.up,bed);
    // Use the exposed parent hillslope, never subpixel grass or gravel
    // normals. Reduce cover on actual cliffs and across the wet channel.
    F rooted=smooth(1.228f,.709f,len(tangent));
    F wet=smooth(.15f,.0f,hit.field.riverWet);
    const F away=community::landward(hit.field.strand,h-7790.f,F(0.f),hit.field.coast);      // salt and wind of the sea
    const F local=occupiedCrown(cover,rooted*wet*away*landplants::under(hit.up,h));
    if(!::peri::cover::active.projected())return local;
    // The first coarse mip already integrates the treeline, dry banks
    // and root acceptance. One height cannot veto an entire valley.
    constexpr float cell=float(::peri::cover::spacing);
    return mix(local,cover,smooth(.5f*cell,cell,width));
}
#include "birch.hpp"
#include "wild-tree.hpp"
#include "seed-dispersal.hpp"
#include "field-stone.hpp"
#include "rock-coast.hpp"
#include "forest-floor.hpp"
#include "field-floor.hpp"
#include "snow-exposure.hpp"
// Reweight only the occupied living material in the linear bed spectrum.
// Preserve the inherited mineral, soil and ice terms, including at a
// partially occluded shoreline. No live weather enters the cached field.
inline V plantMaterial(terrestrial::Column& c,V soil,V n,F h,F water,F support,const Frame& frame,const Intersection& hit,const regrowth::Event<F>& opening,const F* planted=nullptr,const F* density=nullptr){
    c.sward=0.f;
    // Every inventory carries the shares of herb, soil and rock that the floor is mixed from, so every one has its sward.
    if(!any(c.cover>0.f))return soil;
    auto leaf=community::field(n,h,c.guilds,c.guilds.tree(),water,support);
    F herb=c.grass+c.trees*cover::undergrowth;
    V old=c.herb*c.herb;
    // The permanent colony is sampled once per physical contact, before
    // lighting, using the same two growth scales as the moving leaves.
    F wind=1.f;
    if(density)wind=*density;
    else if(any(support<52.f))wind=community::density(frame.crust.xyz,hit.dp,h,support);
    // Replace the inherited share against the archived spectrum below.
    // Count the extra runners only in the new colony.
    F runners=sat(c.grass+c.trees*cover::runnerCover);
    F area=community::standing(runners,c.trees,c.dry,wind);
    F colonised=opening.gap*smooth(1840.f,928.f,support);
    area=regrowth::reseed(area,runners,c.guilds.tree(),ecology::drought(c.guilds),colonised,opening.damage);
    V up=hit.up,grade=hit.field.bedGradient;
    F slope2=dot(grade,grade)-sq(dot(grade,up));
    F limit=smooth(1.34f,.384f,slope2)*smooth(.56f,.051f,hit.field.riverWet);
    limit=limit*smooth(7790.16f,7793.5f,h)*smooth(11110.f,9800.f,h);
    // The woodland floor can carry leaves in the open ground between
    // trunks. Erosion, ice and inherited stone remain explicit exclusions.
    F ground=sat(1.f-c.frost-.85f*c.rock);
    // A placed bed already measured local population, moisture,
    // height and root support. Avoid applying the wild hill limit twice.
    c.sward=planted?*planted:lo(ground,area)*limit;
    // Kept turf is closed, as its seeds are. Elsewhere the desert map takes the
    // same share of the sward as of the roots: see community::standing().
    const F coast=planted?F(0.f):forestFloor::coastTurf(frame,hit,c,h,support),town=planted?F(0.f):forestFloor::townTurf(frame,hit,h);
    if(!planted){
        // None on the open sand of a beach.
        const F above=h-7790.f,river=hit.field.riverCover,sandy=warmcoast::on()?mask((1.f-hit.field.coast)*community::sandy(sq(biosphere::latitude(n)),above,river),(hit.field.islet<1.f)&(h>7776.f)):F(0.f);
        const F turf_=community::turfed(sandy,any(sandy>0.f)?community::lump(frame.crust.xyz,hit.dp,support):F(0.f))*community::unsalted(above,river)*(1.f-hit.field.beachSand());
        const F under=turf_*community::underwood(hi(c.trees,c.guilds.tree()),biosphere::seasonal()?ecology::drought(c.guilds):c.dry)*limit;
        const F kept=hi(hi(hi(coast,town),community::bank(hit.field.riverCover,hit.field.margin)),under);
        if(dunes::enabled()&&frame.id==0)c.sward=c.sward*community::standing(dunes::barren(n)*(1.f-landplants::inside(n)),kept);
        c.sward=hi(c.sward,lo(ground,.95f*kept)*smooth(1.34f,.384f,slope2)*smooth(.56f,.051f,hit.field.riverWet));
    }
    // The map stores cover and the botanical spectrum, independent of geometry.
    // The field records the part of the ground that can carry the crop.
    // Calculate its living colour from the surveyed guilds. The earth seen
    // through gaps has its own reflectance. Do this before the light pass.
    auto g=c.guilds;
    const F wood=g.tree();
    auto tint=heath::colony(g,biosphere::latitude(n));
    const F drought=biosphere::seasonal()?ecology::drought(g):c.dry;
    // The turf of a warm coast has the colour of its blades, see Garden::seedbed().
    // Water in the ground wins over dry scrub: the scrub's red goes, that of cold heath stays.
    const F verdant=hi(coast,town),bank=planted?F(0.f):community::bank(hit.field.riverCover,hit.field.margin),living=hi(verdant,bank);
    if(any(living>0.f)){
        tint.red=tint.red*(1.f-bank*community::scrubRed(g,sq(biosphere::latitude(n))));
        tint.red=mix(tint.red,lo(tint.red,F(.10f)),verdant);tint.wax=mix(tint.wax,F(.15f),coast);
        const F scrub=g.scrub*living;
        g.scrub=g.scrub-scrub;g.grass=g.grass+.6f*scrub;
    }
    // Resolve the seasonal drought once. Mean storage is the root
    // survey at its neutral detail level, not the rainfall map again.
    const F season=planted?c.dry:drought*((1.f-.87f*community::ramp(.229f))*(1.f-.917f*water));
    const F stress=landplants::asleep(n,mix(season,lo(season,.10f),verdant));
    const F patch=leaf.vigor()-.5f;
    const F moist=community::shootWater(stress,water,patch);
    const F richness=sat((g.grass+.60f*g.tundra+.37f*g.scrub+g.sedges)*(255.f/193.f));
    const F crop=community::shootAge(leaf.vigor(),moist,richness,patch);
    const V spectrum=community::culm<V>(moist,crop,255.f*g.grass,255.f*g.tundra,
                                          255.f*g.scrub,255.f*g.sedges);
    const V blades=community::tipAverage(tint.apply(spectrum),moist);
    const auto growth=community::meadow(c.sward,wood,c.dry);
    // Mean intercepted power. The bright distal blade and its shaded
    // lower half share the same light as the actual upright clumps.
    const F filled=sat(growth.live/hi(.001f,c.sward));
    const F shelter=sat(.12f+.38f*c.sward+.25f*wood);
    const V livePower=blades*blades*(1.f-.49f*shelter);
    const V litter=V(.520f,.455f,.345f);
    const V spent=mix(c.soil*c.soil,litter*litter,.47f+.36f*c.dry);
    const V population=terrestrial::rootPower(mix(spent,livePower,filled));
    c.herb=newland::sward(population,frame,hit,n,h,support);
    V bed=soil*soil;
    V live=old*herb;
    // The projected opening need not contain the same fraction of
    // herb as the district. Limit replacement to the power it owns.
    V share=V(lo(1.f,bed.x/hi(.000001f,live.x)),lo(1.f,bed.y/hi(.000001f,live.y)),
              lo(1.f,bed.z/hi(.000001f,live.z)));
    bed=bed+share*((c.herb*c.herb-old)*herb);
    // Move only the newly occupied part of the remaining opening.
    // Thinning exposes the parent earth without erasing its local strata.
    F extra=sat((c.sward-herb)/hi(1.e-5f,1.f-herb));
    F shed=hi(0.f,herb-c.sward);
    bed=mix(bed,c.herb*c.herb,extra)+(c.soil*c.soil-c.herb*c.herb)*shed;
    bed=V(hi(0.f,bed.x),hi(0.f,bed.y),hi(0.f,bed.z));
    // The crowns of an older inventory keep the pigments it was stored with.
    if(cover::active.grouped())c.foliage=community::foliage(c.foliage,leaf.vigor());
    c.albedo=terrestrial::rootPower(mix(bed,c.foliage*c.foliage,c.crowns));
    return terrestrial::rootPower(bed);
}

// Climate has already conditioned each plant guild. Mineral weathering
// replaces only exposed rock and soil. Transported sand has a separate,
// measured area and displaces the vegetation on that area once.
inline V mineralFloor(terrestrial::Column& c,V exposed,V residue,V grains,F sand,F dry){
    const auto changed=(sand+dry)>0.f;
    const F keep=1.f-sand;
    const F room=sat(1.f-c.frost-c.trees-hi(c.grass,c.sward));
    const F rock=lo(room,c.rock),soil=lo(hi(0.f,room-rock),c.soilCover);
    const V old=exposed*exposed;
    const V base=c.bedrock*c.bedrock*rock+c.soil*c.soil*soil;
    // The projected opening and its centre may differ. Never subtract
    // more material than the opening contains in a spectral band.
    const V owned(lo(old.x,base.x),lo(old.y,base.y),lo(old.z,base.z));
    const V dryBed=old*keep+(residue*(rock+soil)-owned)*dry;
    const V sum=dryBed+mix(grains,c.snow*c.snow,c.frost)*sand;
    const V floor(sat(sum.x),sat(sum.y),sat(sum.z));
    auto layer=[&](V root){return sel(changed,terrestrial::rootPower(root*root*hi(0.f,keep-dry)+residue*dry+grains*sand),root);};
    c.soil=layer(c.soil);c.bedrock=layer(c.bedrock);
    c.grass=c.grass*keep;c.trees=c.trees*keep;c.crowns=c.crowns*keep;c.sward=c.sward*keep;
    c.cover=c.cover*keep;c.rock=c.rock*keep;
    c.soilCover=sel(sand>0.f,sat(1.f-c.cover-c.rock-c.frost),c.soilCover);
    c.albedo=sel(changed,terrestrial::rootPower(mix(floor,c.foliage*c.foliage,c.crowns)),c.albedo);
    return sel(changed,terrestrial::rootPower(floor),exposed);
}

#include "sea-floor.hpp"
// The blended orbital trace must approach the same intersection as
// the polar trace at its lower boundary. A single residual prediction
// can be several detector widths from the signed contact on a scarp.
IN_GROUND F polarEndpoint(const Frame& frame,const Horizon& horizon,const Ray& ray,
                       const Horizon::Interval& interval)
#ifdef PART_GROUND
{
    F x=hi(.00001f,interval.guess);
    F dc=hi(.081f,interval.fall);
    Point p=ray.at(x);
    F footprint=hi(.00001f,x*horizon.key.projection);
    F altitude=horizon.pressure.sampleBed(frame,p.dp,x,footprint);
    F residual=frame.clearance+p.delta-altitude;
    F next=lo(hi(x+residual/dc,interval.t0*.944f),interval.t1*1.061f);
    F x0=x;
    x=sel(interval.t0<.0000001f,x+residual,next);
    // A bounded secant correction resolves rocks between profile
    // radii. Use the denser radial lattice on higher passes.
    F confidence=1;
    for(int q=0;q<3;q++){
        // Stop individual lanes coherently. A neighboring hard ray may
        // prolong the packet, but cannot re-enable a converged ray.
        F weight=lo(confidence,smooth(q==2?.21f:.03f,q==2?.61f:.12f,absF(residual)/footprint));
        confidence=weight;
        if(!any(weight>0))break;
        p=ray.at(x);
        footprint=hi(.00001f,x*horizon.key.projection);
        F f=frame.clearance+p.delta-horizon.pressure.sampleBed(frame,p.dp,x,footprint);
        F dx=x-x0;
        F inverse=dx/hi(.0000001f,sq(dx));
        F angle=hi(.106f,lo(3.21f,(residual-f)*inverse));
        F trust=hi(.0001f,footprint*(q?.83f:1.75f)+absF(dx)*1.12f);
        F step=f/(.081f*dc+.919f*angle);
        x0=x;residual=f;
        x=x+lo(trust,hi(-trust,step))*weight;
    }
    return x;
}
#else
;
#endif
// Expose the still-water root to the stationary-pose cache in metres.
IN_GROUND Intersection polarTrace(const Frame& frame,Horizon& horizon,V d,F pixel,F* still=nullptr,F* fraction=nullptr,int sx=-1,int sy=-1)
#ifdef PART_GROUND
{
    Ray ray(frame,d,pixel);
    auto interval=horizon.bracket(d,pixel,ray.cosine,fraction,sx,sy,&frame.detector);
    if(!any(interval.alpha>0))return {0,0,{},V(0),1,0,0,V(0)};
    F x=polarEndpoint(frame,horizon,ray,interval);
    Point p=ray.at(x);
    F footprint=hi(.00001f,x*horizon.key.projection);
    Surface field;
    const auto floor=[&](V way,Surface& to,V& at){
        const Ray r(frame,way,pixel);const auto span=horizon.bracket(way,pixel,r.cosine,nullptr,-1,-1,&frame.detector);at=V(0.f);if(!any(span.alpha>0.f))return F(0.f);
        const F far=polarEndpoint(frame,horizon,r,span);at=r.at(far).dp;to=evaluate<true>(frame,at,far,hi(.00001f,far*horizon.key.projection),1+.83f*smooth(.65f,.129f,absF(r.cosine)));return span.alpha;};
    if(!seafloor::read(frame,d,sx,sy,field,floor))field=evaluate<true>(frame,p.dp,x,footprint,1+.83f*smooth(.65f,.129f,absF(ray.cosine)));
    ray.settle(x,p,footprint,field);
    V radial=norm(ray.up+p.dp*(1/frame.r));
    if(frame.id==0&&any(field.riverWet>0.f))brook::thin(frame,p.dp,radial,footprint,field);
    if(still)*still=x;
    else if(frame.id==0&&any((field.riverWet>0)&(x<126.f))){
        auto shift=brook::displace(frame,p.dp,d,radial,x,field);
        x=hi(.00001f,x+shift);
        p=ray.at(x);
    }
    return {x*1.e-6f,interval.alpha,field,radial,interval.light,interval.az,interval.rank,p.dp};
}
#else
;
#endif
IN_GROUND Intersection trace(const Frame& frame,V d,F pixel,Horizon* horizon,int sx=-1,int sy=-1)
#ifdef PART_GROUND
{
    if(horizon && frame.altitude<=105000.f)return polarTrace(frame,*horizon,d,pixel,nullptr,nullptr,sx,sy);
    Ray ray(frame,d,pixel);
    F center=-ray.cosine*frame.eye;
    F base=hi(.0001f,frame.clearance);
    F inner=hi(.0001f,base-frame.low);
    F shell=inner*(2*frame.eye-inner);
    F k=sq(center)-shell;
    auto always=(center>0)&(k>0);
    F end=sel(always,shell/hi(.001f,center+sqrtF(k)),center);
    F limit=hi(.0001f,end);
    if(__builtin_expect(ray.exact,0)){F root;const F deep=ray.meet(inner,root);always=(center>0)&(root>0.f);limit=hi(.0001f,sel(always,deep,center));}
    // A ray missing the lower shell can still meet a ridge beyond
    // closest approach. Search through the outer shell on both sides
    // of its altitude. A negative discriminant ends at the tangent,
    // retaining support for fractional coverage just outside the limb.
    F upper=frame.high-frame.clearance;
    F gap=upper*(2*frame.eye+upper);
    F reach=sqrtF(sq(center)+gap);
    F shellExit=sel(center>0,center+reach,gap/hi(.001f,reach-center));
    limit=sel(always,limit,hi(.0001f,shellExit));
    F nominal=base*(2*frame.eye-base);
    F initial=nominal/hi(.001f,center+sqrtF(sq(center)-nominal));
    F first=base/hi(.145f,.067f-ray.cosine);
    F x=lo(limit,sel((center>0)&(sq(center)>nominal),mix(first,initial,smooth(15.f,2400.f,base)),first));
    if(__builtin_expect(ray.exact,0)){F root;const F even=ray.meet(base,root);x=lo(limit,sel((center>0)&(root>0.f),even,x));}
    F a=0,fa=base,b=limit,fb=1.e10f;
    F best=1.e12f,nearest=x;
    F approach=-ray.cosine;
    MarinePressure ocean;
    if(frame.id==0)ocean.envelope=horizon?horizon->pressure.envelope:frame.offshore2;
    // A lower bound may visit the same point again before the final
    // step. Keep executing the bracket update. Only replay the bed
    // after proving that every input distance is bit-identical.
    F previous=0.f,priorBed=0.f;
    int attempts=frame.altitude<1300000.f?3:2;
    F refine=smooth(1300000.f,510000.f,frame.altitude);
    const bool until=farGround()||Frame::byPixel();const int most_=until?10:attempts;      // the search ends when it is within half a pixel, not after a number of steps that depends on height in metres
    if(until&&attempts==2)refine=1.f;
    auto seeking=base>0.f;
    #pragma GCC unroll 1
    for(int i=0;i<most_;i++){
        Point p=ray.at(x);
        F h;
        if(i&&frame.id==0&&!std::memcmp(&previous,&x,sizeof x))h=priorBed;
        else {
            F band=ray.footprint(x);
            bool water=ocean.envelope>0.f&&ocean.blue(frame,p.dp,x,band);
            if(!water&&frame.offshoreFocus2>0.f){
                V u=p.dp-V(frame.offshoreAim);
                // Beyond 200 km, distance/19 and the radial survey
                // both lie beyond the local 10300 m support. Keep the
                // full remote drainage guard for every active packet.
                if(all((dot(u,u)<frame.offshoreFocus2)&(x>200000.f)&(band<4096.f)))
                    water=!hydro::trunks::atlas.data||!hydro::regional::possible(frame.chart,p.dp,band);
            }
            h=water?F(0.f):evaluate<false>(frame,p.dp,x,band).bed;
            previous=x;priorBed=h;
        }
        F f=base+p.delta-h;
        Mask outside=f>0;
        F cone=hi(.00001f,x*pixel);
        // Each ray owns its stopping point. Another lane still searching
        // must not change its distance, silhouette or estimated approach.
        const bool extra=until&&i>=attempts;
        if(extra){
            seeking=seeking&(absF(f)>.5f*cone)&(x<limit);
            if(!any(seeking))break;
        }
        F angle=extra?sel(seeking,f/cone,best):f/cone;
        nearest=sel(angle<best,x,nearest);
        best=i==2?mix(best,lo(best,angle),refine):lo(best,angle);
        F secant=(fa-f)/hi(.00001f,x-a);
        F nextFall=sel(x-a>cone*.32f,secant,approach);
        F fallNext=i==2?mix(approach,nextFall,refine):nextFall;
        approach=extra?sel(seeking,fallNext,approach):fallNext;
        b=sel(outside,b,x);
        fb=sel(outside,fb,f);
        a=sel(outside,x,a);
        fa=sel(outside,f,fa);
        F next=mix(a,b,sat(fa/hi(.0000001f,fa-fb)));
        F forward=x+hi(cone*2.7f,f/hi(.105f,secant));
        forward=lo(forward,x*4.6f+base);
        F step=lo(limit,sel(fb<.0000001f,next,forward));
        F candidate=i==2?mix(x,step,refine):step;
        x=extra?sel(seeking,candidate,x):candidate;
    }
    // A ray's first root can split into several crossings on approach.
    // Blend *distances* over a finite physical interval, then evaluate
    // the full-resolution material once at the corrected 3D position.
    Horizon::Interval iv{};
    F polarWeight=0;
    if(horizon){
        iv=horizon->bracket(d,pixel,ray.cosine,nullptr,sx,sy,&frame.detector);
        polarWeight=smooth(182000.f,105000.f,frame.altitude);
        if(any(iv.alpha>0.f)){
            F near=polarEndpoint(frame,*horizon,ray,iv);
            x=sel(iv.alpha>0.f,x*(1.f-polarWeight)+near*polarWeight,x);
        }
    }
    Point p=ray.at(x);
    Surface field=evaluate<true>(frame,p.dp,x,ray.footprint(x),1+.83f*smooth(.65f,.129f,absF(ray.cosine)));
    F residual=base+p.delta-field.bed;
    F cone=hi(.00001f,x*pixel);
    F m=lo(best,residual/cone);
    F nd=dot(field.normal,d-ray.up*ray.cosine)-ray.cosine;
    F fall=hi(0,lo(nd,approach));
    m=lo(m,residual/cone-fall*6.f*smooth(0,1,(limit-x)/cone));
    F alpha=sel(always,1,sat(.5f-m));
    V radial=norm(ray.up+p.dp*(1/frame.r));
    if(horizon){
        F cov=mix(alpha,iv.alpha,polarWeight);
        return {x*1.e-6f,cov,field,radial,iv.light,iv.az,iv.rank,p.dp};
    }
    return {x*1.e-6f,alpha,field,radial,1,0,0,p.dp};
}
#else
;
#endif
// An immutable geometric contact can have a changing sky. Preserve
// only its geological response and intrinsic pigments with live stars.
// Keep the separately keyed fixed-light archive for static sessions.
// A mixed tide or animated stream vetoes reuse of the whole packet.
struct DrySample {
    std::atomic<uint8_t> state{0};
    V soil,bedrock,herb;
    F growth,dry,frost,trees,grass,sward,rock,moisture,temperature,elevation;
    struct Fixed {V background,ground;F openness,bounce,shade;};
    struct Intrinsic {V albedo,foliage,snow,exposed;F rock,soilCover,grit,lamina,crowns;};
    // A fully dry receiver uses only the exposed pigment, not the
    // separate tree-covered and bare estimates. Once cover and the
    // tide datum are fixed, all geological attributes are
    // independent of both stars, the live sky and the lamps.
    struct Relief {
        V receiver,foliage;
        F height,grit,lamina,crowns;
        alpine::Fragment pattern;      // without any light: what the sun makes of clods, stones and ledges is worked out for every picture
        F rock,soilCover;V snow;       // of the finished receiver
        F wildGrass,wildSward,wildRock,wildSoil,wildFrost;      // before a town worked the ground: what clods, stones and ledges are made from
    };
    union {Fixed fixed;Intrinsic intrinsic;Relief relief;};
    DrySample() noexcept{}
};
IN_GROUND V material(const Frame& frame,const Intersection& hit,V d,F pixel,F time,const Horizon* horizon,const sunshower::Window* storm=nullptr,DrySample* prior=nullptr,F cast=1,F companion=1,littoral::Surroundings district={},
                  const packice::Prepared* sheet=nullptr,igneous::Ember* ember=nullptr,F skyClosure=0.f,daylight::LandSample* receipt=nullptr)
#ifdef PART_GROUND
{
    // Archive only the static-daylight path. A dry pixel can keep its
    // geometric intersection while the irradiance changes overhead.
    auto* archive=ephemeris::enabled()?prior:nullptr;
    if(ephemeris::enabled()||any(cast<1.f))prior=nullptr;
    auto s=hit.field;
    int id=frame.id;
    V n=hit.up;
    F t=hit.t;
    V g=s.normal-n*dot(n,s.normal);
    F slope=len(g);
    V ng=norm(n-g);
    V k=key(),l=sunlight();
    F nv=sat(-dot(n,d)),kd=dot(n,k),sd=dot(n,l);
    F column=hi(smooth(1.3f,4.7f,t),smooth(360000.f,1800000.f,frame.altitude));
    F day=sat(kd+.14f),fres=sq(1-nv)*column,warm=hi(0,sd+.1f)*sq(fres);
    F terminator=smooth(-.21f,.164f,kd);
    F visibility=mix(1,hit.light,smooth(182000.f,105000.f,frame.altitude));
    shadeworld::Lighting radiance;
    const bool ready=prior&&prior->state.load(std::memory_order_acquire)==2;
    if(id==0){
        F dry=smooth(7768.f,7788.f,s.raw+frame.level);
        // Only the planet-fixed solid-angle integral is static. Local
        // leaves and atmospheric shadow paths still run for this epoch.
        radiance=ready?shadeworld::Lighting{prior->fixed.shade,prior->fixed.openness,prior->fixed.bounce}:summit::sample(frame,hit,horizon,visibility,dry,kd);
        visibility=radiance.vis;
        if(volcano::enabled()&&frame.ashShadow&&any(visibility>0.f))visibility=visibility*frame.ashShadow->project(d,t*1.e6f);      // the smoke of a volcano
    }
    if(id>=2){
        if(id==2){
            F horizonWeight=smooth(-.159f,-.087f,kd);
            if(any(horizonWeight>0))
                radiance=shadeworld::blend({},shadeworld::query(frame,hit,horizon),horizonWeight);
        }else radiance=shadeworld::query(frame,hit,horizon);
        visibility=radiance.vis;
        if(id==3&&frame.ashShadow&&any(visibility>0.f))
            visibility=visibility*frame.ashShadow->project(d,t*1.e6f);
        if(id==4&&frame.ashShadow&&any(visibility>0.f))
            visibility=visibility*frame.ashShadow->integrate<3>(d,t*1.e6f);
    }
    // A tower in front of one star does not dim the other. Preserve
    // the unmodified terrain and ambient terms for independent paths.
    F withoutCity=visibility;
    visibility=visibility*cast;
    // Integrate the unresolved distribution of facet directions.
    // The projected variance shrinks near normal incidence. The three
    // nodes recover the value, first, second and third moments.
    F rough=s.slopeVariance/(1+sq(slope));
    F normFactor=1/sqrtF(1+rough);
    F mu=dot(ng,k)*normFactor;
    F spread=sqrtF(1.5f*rough*sat(1-sq(mu)));
    F lambert=mu+.061f;
    F diffuse=(sqrtF(sat(lambert))*4+sqrtF(sat(lambert-spread))+sqrtF(sat(lambert+spread)))
                *(1.f/6.f)*terminator*visibility;
    F direct=sqrtF(sat(kd+.103f));
    F grain=s.grain*.783f+s.sediment*.41f;
    F pigment=s.pigmentVariance;
    slope=sqrtF(sq(slope)+.71f*s.slopeVariance);
    F detail=s.fine;
    F grazing=sat(dot(n,ng))*normFactor;
    F bounce=sqrtF(sat(.48f+.51f*kd))*grazing;
    F skylight=(.077f+.255f*bounce)*terminator*(1-.41f*direct);
    F light=(.063f+1.013f*diffuse)+skylight;
    F bronze=smooth(-.32f,.34f,s.sediment);
    F spots=sat(.5f+(-.03f+.44f*grain+.36f*s.sediment)/sqrtF(1+2.7f*pigment));
    F h=frame.level+s.raw;
    if(id==2)return lunar(frame,hit,d,ng,rough,pixel,visibility,h,slope,horizon,radiance,time,companion);
    F e=sat(.47f+(h-7700.f)*.000205f);
    const bool cutWall=id==0&&any(hit.cutDown>0.f);cutearth::Face cutFace;
    F pixelMeters=hi(.00001f,pixel*t*1.e6f);
    F footprint=pixelMeters/hi(.163f,-dot(d,ng));
    // How far canyon country reaches at this point: asked once, used by every rule below.
    F shareKept(0.f);bool shareKnown=false;const auto shareHere=[&]{if(!shareKnown){shareKept=canyonstrata::share(frame,hit.dp,sqrtF(pixelMeters*footprint));shareKnown=true;}return shareKept;};
    if(id==0&&canyonstrata::on()){
        F part=smooth(.65f,1.10f,slope);
        if(any(part>.01f)){
            const F wide=sqrtF(pixelMeters*footprint);part=part*shareHere();
            if(any(part>.01f)){
                const V solid=hit.dp+n*(s.raw-frame.low+canyonstrata::struck(frame,h,d,hit.t)-h);
                auto at=[&](double metres,int salt){return landcover9::field(frame,solid,metres,salt,wide);};
                grain=mix(grain,.34f*at(5.3,81)+.26f*at(1.7,82)+.22f*at(.52,83)+.18f*at(.17,84),part);
                detail=mix(detail,.42f*at(.11,85)+.34f*at(.037,86),part);
            }
        }
    }
    // The same on the steep ground of an island: a grain that is laid from above would run down the slope in streaks.
    if(id==0&&any(s.islet>0.f)){
        const F part=smooth(.28f,.72f,slope)*sat(s.islet);
        if(any(part>.01f)){
            const F wide=sqrtF(pixelMeters*footprint);const V solid=hit.dp+n*(s.raw-frame.low);
            auto at=[&](double metres,int salt){return landcover::field(frame,solid,metres,salt,wide);};
            grain=mix(grain,.14f*at(5.3,81)+.20f*at(1.7,82)+.24f*at(.52,83)+.20f*at(.17,84),part);
            detail=mix(detail,.42f*at(.11,85)+.34f*at(.037,86),part);
        }
    }
    F slopeMeters=footprint*hi(.023f,slope);
    // Folded strata have a common geological orientation, but expose a
    // different oxidation and mineral mix in each layer of the outcrop.
    F outcrop=smooth(.238f,1.21f,slope+s.rock*.82f);
    F weathered=s.sediment*2.7f+grain*1.6f;
    // Use the nearest terrain datum before the thinnest bed is exposed.
    // This retains sub-millimetre offsets close to sea level.
    F lamina=0,grit=0;
    F bareSand=0,dryLand=0;
    const bool maySand=dunes::enabled(0)&&id==0&&frame.desert.possible(hit.dp);
    if(maySand){
        const F dry=dunes::barren(n);bareSand=sat(s.desertSand)*smooth(.15f,.6f,dry)*sat(1.f-s.riverWet-s.riverCover*smooth(45.f,4.f,s.margin));
        if(any(bareSand<1.f))dryLand=dry*(1.f-bareSand)*sat(1.f-s.riverWet-s.riverCover*smooth(45.f,4.f,s.margin));
    }else if(id==0&&landsheet::on())bareSand=sat(s.desertSand);      // dunes of the land sheet
    auto strataDetail=[&](){
        F level=(frame.level-7790.f)+s.raw;
        F visible=slopeMeters;
        if(id==0){
            level=(s.raw-frame.low)-s.section;
            F grade=alpine::sectionExtent(n,ng,d,s.sectionSlope);
            visible=pixelMeters*sqrtF(grade*grade+.71f*s.slopeVariance);
        }
        if(id==4){
            // The layers of old snow follow the broad ground, so they come to light only where the surface cuts them at an angle. Metres of layers in one pixel: from the angle between the two, along and across the view; where that is more than a layer is thick, it fades (below).
            level=s.section;
            F grade=alpine::sectionExtent(n,ng,d,s.normal-s.sectionSlope);
            visible=pixelMeters*sqrtF(grade*grade+.71f*s.slopeVariance);
        }
        F fold=.05271f*level+weathered;
        lamina=sediment::band(fold,4117)*.17f*smooth(38.f,5.f,visible);
        if(any(visible<3.9f))
            lamina=lamina+sediment::band(.5811f*level+s.sediment*7.7f,29781)*.16f*smooth(3.9f,.4f,visible);
        if(any(visible<.28f))
            lamina=lamina+sediment::band(6.081f*level+grain*5.7f,7481)*.22f*smooth(.28f,.05f,visible);
        if(any(visible<.044f))
            lamina=lamina+sediment::band(36.7f*level+s.sediment*13.8f,5183)*.21f*smooth(.044f,.006f,visible);
        if(id==4)lamina=lamina*smooth(.577f,1.f,slope);      // younger snow lies over them up to the angle at which it slides off: 30 to 45 degrees
        grit=sat(.5f+(-.01f+.39f*grain+.26f*s.sediment+.21f*lamina+.163f*detail)/sqrtF(1+2.16f*pigment));
    };
    if(id!=0)strataDetail();
    F coarseness=hi(.41f,.968f+.117f*grain-.063f*slope+.141f*lamina*outcrop+.141f*detail);
    F sun=sat(dot(ng,norm(k-d)));
    // A wider microfacet lobe has the same integrated specular energy.
    F specWidth=1/(1+8*rough);
    F specular=pow16(1-(1-sun)*specWidth)*specWidth;
    // Two-point nonnegative distribution with the measured mean and
    // second moment. Use separate crust and hot fracture evaluations.
    F veinNode=0,veinWeight=0;
    if(id==3 || id==4){
        veinNode=sat(s.veinMean+s.veinVariance/hi(.00001f,s.veinMean));
        veinWeight=sat(s.veinMean/hi(.00001f,veinNode));
    }
    V c(0);
    if(id==0){
        // Read the original surface sample before swell displacement.
        // Secondary contacts have no prepared primary and sample here.
        auto pack=sheet&&sheet->ready?sheet->pack:packice::surface(frame,hit,d);
        F ice=pack.fraction;
        const auto air=climate::sample(n);
        const auto coat=stormfilm::sample(frame,hit,storm,d,pixelMeters);
        // One geodetic illumination sample spans the sediment and
        // water interface. A wholly submerged packet can let the
        // ocean's shorter-range approximation handle the water alone.
        auto& opticalState=foliage::flux;
        // A projected forest is composited after the bed. The receiver
        // remains live for this packet only, on this worker thread.
        static thread_local foliage::Field source;
        opticalState.receiver=nullptr;
        opticalState.soilSky=V(0);
        if(foliage::localReturn)opticalState.groundBounce=V(foliage::localReturn->leaf);
        const bool coupled=littoral::energySea();
        F waterline=7790.f+s.lake;
        bool exposedColumn=coupled&&any((h>waterline-1.6f)|(pixelMeters>27.f));
        if(exposedColumn)source.at(n,hi(waterline,h),frame.now,opticalState.aperture,pixelMeters);
        littoral::Swash swash;
        littoral::Swash::Plate crystals;
        if(coupled){
            district.front=&swash;
            if(biosphere::seasonal()&&any(ice>0.f))swash.ice=&crystals;
        }
        auto sea=littoral::traceSea(frame,hit,d,ng,g,pixelMeters,slopeMeters,direct,
                                    visibility,terminator,grain,horizon,air,coat,withoutCity*companion,district,withoutCity,exposedColumn?&source:nullptr);
        V water=sea.water;
        F shore=sea.shore; F resolved=0.f;
        // The entire packet can resolve to water, bypassing dry soil.
        // Set the tangent for every ray here. Only the exposed bank
        // contributes a hillside term along the water margin.
        V grade=s.divideGradient-n*dot(n,s.divideGradient);
        opticalState.projectedGrade=grade*(sat(shore)*sat(1.f-s.riverWet));
        h=sea.height;
        // Freeze the water receiver before shoreline filtering. Ice cannot
        // brighten adjacent land or obscure trees standing on that land.
        const bool seasonalPack=biosphere::seasonal();
        if(seasonalPack&&any((shore<1.f)&(ice>0.f)))
            water=packice::material(frame,hit,d,ng,water,air,pack.warmth,ice,shore,h,grain,visibility,terminator,pixelMeters,radiance,
                                    crystals.received?&crystals:nullptr);
        if(any(shore>0)){
            const F h=sea.height-s.carved;      // soil and plants go by the height of the land, also on the banks that a stream cut into it
            // The sea receiver has already recorded a fractional
            // direct contribution on mixed pixels. Preserve its weight
            // when the complementary dry fraction is evaluated.
            const bool mixed=any(shore<1.f);
            V waterKey=V(0),waterWarm=V(0);
            if(mixed){
                // Save the sea's own fractions. A water-only packet
                // keeps these exact values without a power conversion.
                waterKey=opticalState.soilKey;
                waterWarm=opticalState.soilWarm;
            }
            F detailWeight=smooth(62.f,11.f,pixelMeters);
            F streamDetail=brook::projected(s,footprint,detailWeight);
            // Once the optically solved column fills the receiver it is
            // also the direct-shadow receiver. Do not construct a second
            // dry surface or soil spectrum below the river. Mixed
            // footprints evaluate each side with the same per-ray rules.
            F exposedWet=sel(sea.routed>-.5f,sea.routed,s.riverWet);
            // A wall film can be present without a mapped jet. Decide
            // whether its substrate can be skipped using the very same
            // discharge and velocity that the optical path will see.
            const newland::Poured poured(frame,hit,n);
            const auto& channel=poured.hit().field;
            auto columnRay=(brook::regional(channel)>.99999994f)&(exposedWet>.99999994f)&(s.riverCover>0.f)
                          &(streamDetail>.99999994f)&(frame.level+s.raw>7791.83f)&(shore>0.f)&(s.bank.gravel<.001f);      // a river of the land sheet shows its stones through the water (brook.hpp)
            // A pressure-driven film can transmit a fraction of the bank
            // even while its regional coverage still reports one.
            // Below the detached onset both curtain terms are zero.
            // Keep the receiver wherever either can reach the eye.
            const bool waterOnly=coupled&&all(columnRay&(channel.jet<.08f));
            V background(0),ground(0);F dry=0,growth=0;
            landcover::stand(s,n);
            const rockCoast::Spot wild=frame.id==0&&any(s.islet>0.f)?rockCoast::at(frame.crust.xyz,hit.dp+V(frame.up)*frame.clearance):rockCoast::Spot{};
            const F seaRock=mask(wild.crag,s.islet>0.f);landcover::volcanic=seaRock;
            // kinds() ends with the footing from stand(). Skip its province
            // lookup only if every lane has zero footing or zero regional area.
            // Keep the product order on mixed packets and the island override.
            const F soilArea=1.f-newland::own(n);
            const bool supportsSoil=any((absF(soilArea)>0.f)&(absF(landcover::footing)>0.f));
            const F soilKinds=hi((supportsSoil?landcover::kinds(n,sqrtF(pixelMeters*footprint)/frame.r):F(0.f))*soilArea,seaRock);
            landcover::use(soilKinds,seaRock);
            brook::Face wall;
            terrestrial::Column column{};
            V exposed(0.f);
            seedbedLight::Patch soil;
            alpine::Fragment pattern;
            if(ephemeris::enabled()){
                if(coupled){
                    resolved=sel(shore>0.f,F(1),F(0));
                    if(!exposedColumn)source.at(n,hi(waterline,frame.level+s.raw),frame.now,opticalState.aperture,pixelMeters);
                }else{
                    F inland=smooth(7790.69f,7798.52f,h)*(1.f-sat(s.riverWet+s.riverCover));
                    resolved=mask(inland,sat(shore)>.999999f);
                    if(any(resolved>0.f))source.at(n,hi(7790.f,h),frame.now,opticalState.aperture,pixelMeters);
                }
            }
            if((prior||archive)&&(any(shore<1.f)||!any(detailWeight>0))){
                prior=nullptr;archive=nullptr;
            }
            static const bool own=[]{const char* v="1";return v&&*v=='1';}();
            F roomToRoot(1.f);
            const bool plots=!waterOnly&&any(resolved>0.f);
            if(plots){
                // One soft edge for everything that asks for room below: colour, turf, leaves, stones, snow. Before, only the colour was softened, over 25 cm.
                roomToRoot=turf::tilled(frame,hit,d);
                const F near_=smooth(.60f,.30f,hit.t*(frame.projection*1.e6f));const auto close=near_>0.f;
                if(any(close))roomToRoot=mix(roomToRoot,turf::tilledEdge(frame,hit,d,roomToRoot,close),near_);
            }
            openEarth::Spot mine;      // the earth between the houses of a town
            if(own&&plots&&openEarth::on())mine=openEarth::spot(frame,hit,d);
            bool prepared=false;
            auto work=[&](F plot){
                terrestrial::Column wild;V wildExposed;F wildGrowth;if(mine.any){wild=column;wildExposed=exposed;wildGrowth=growth;}
                // Where a town keeps plants out the ground is this place's own soil, as damp as the place.
                const F open=plot;
                if(any(open<1.f)){
                    const V earth=mix(terrestrial::workedSoil(column),column.albedo,.30f);      // never clean: feet carry the soil and litter of the ground beside it in
                    column.albedo=mix(earth,column.albedo,open);exposed=mix(earth,exposed,open);
                    column.herb=mix(earth,column.herb,open);column.foliage=mix(earth,column.foliage,open);column.sward=column.sward*open;
                    column.grass=column.grass*open;column.trees=column.trees*open;column.crowns=column.crowns*open;column.cover=column.cover*open;growth=growth*open;
                }
                if(mine.any)openEarth::lay(mine,wild,wildExposed,wildGrowth,roomToRoot,pixelMeters,footprint,column,exposed,ng,growth);
            };
            F recruitment=0.f,seeded=0.f;bool fromStore=false;      // seeded: before the sand thins it, as the clearings are asked where the ground is worked out fresh
            regrowth::Event<F> event{0.f,0.f,0.f,0.f,0.f,0.f};
            F unresolved=0.f;
            bool visited=false;
            if(waterOnly){
                prior=nullptr;archive=nullptr;
            }else if(prior&&ready){
                background=prior->fixed.background;ground=prior->fixed.ground;
                column.soil=prior->soil;column.bedrock=prior->bedrock;column.herb=prior->herb;
                growth=prior->growth;column.dry=dry=prior->dry;
                column.frost=prior->frost;column.trees=prior->trees;column.grass=prior->grass;column.sward=prior->sward;column.rock=prior->rock;column.moisture=prior->moisture;column.temperature=prior->temperature;
            }else{
                const uint8_t saved=archive?archive->state.load(std::memory_order_acquire):0;
                const bool relief=saved==4&&coupled&&
                    !__builtin_memcmp(&archive->relief.height,&h,sizeof(F));
                const bool intrinsic=saved==3||relief;
                if(intrinsic){
                if(maySand&&any((bareSand+dryLand)>0.f)){
                    outcrop=outcrop*(1.f-bareSand);
                    grain=grain*(1.f-.76f*bareSand);
                    detail=detail*(1.f-.78f*bareSand);
                }
                    column.soil=archive->soil;column.bedrock=archive->bedrock;column.herb=archive->herb;
                    growth=archive->growth;column.dry=archive->dry;
                    column.frost=archive->frost;column.trees=archive->trees;column.grass=archive->grass;column.sward=archive->sward;column.rock=archive->rock;column.moisture=archive->moisture;column.temperature=archive->temperature;
                    column.cover=column.grass+column.trees;
                    // Every field of the column has its value here, as after sample(). What the
                    // slot does not hold follows from the place alone. A new field belongs here too.
                    column.air=air;column.elevation=archive->elevation;
                    column.guilds=ecology::region(n,footprint);
                    landplants::day(n,footprint).dress(column);
                    recruitment=alluvial::restore(column.guilds,frame,s,n,h,hit.dp,hit.t*1.e6f);
                    seeded=recruitment;fromStore=true;
                    if(maySand)recruitment=recruitment*(1.f-bareSand);
                    if(relief){
                        const auto& p=archive->relief;
                        column.albedo=exposed=p.receiver;
                        column.foliage=p.foliage;column.crowns=p.crowns;
                        grit=p.grit;lamina=p.lamina;pattern=p.pattern;column.snow=p.snow;
                        column.grass=p.wildGrass;column.sward=p.wildSward;column.rock=p.wildRock;column.soilCover=p.wildSoil;
                    }else{
                        const auto& p=archive->intrinsic;
                        column.albedo=p.albedo;column.foliage=p.foliage;column.snow=p.snow;
                        column.rock=p.rock;column.soilCover=p.soilCover;
                        column.crowns=p.crowns;
                        grit=p.grit;lamina=p.lamina;exposed=p.exposed;
                    }
                }else{
                    strataDetail();
                    auto guilds=ecology::region(n,footprint);
                    const auto continent=[&](terrestrial::Column& column,V& exposed){
                        column=terrestrial::sample<true>(n,air,guilds);
                        exposed=terrestrial::close(column,frame,hit.dp,sqrtF(pixelMeters*footprint),shore);
                        if(warmcoast::on()&&any((h<7910.f)&(s.islet<1.f))){
                            const F thin=mask(smooth(.27f,.17f,sq(biosphere::latitude(n)))*smooth(7850.f,7810.f,h)*(1.f-sat(1.6f*s.riverCover)),(s.islet<1.f)&(h>7776.f));
                            // The same turf as the seeds of the garden have, see community::coastal().
                            const F lush=mask(community::seaAir(sq(biosphere::latitude(n)),h-7790.f),(s.islet<1.f)&(h>7776.f))*
                                community::coastal(sat(column.grass+column.trees*cover::undergrowth))*
                                (1.f-community::parched(biosphere::seasonal()?ecology::drought(guilds):column.dry));
                            column.grass=hi(column.grass,lush*sat(1.f-column.trees-column.frost));
                            column.rock=lo(column.rock,sat(1.f-column.trees-column.frost-column.grass));
                            // In patches, not as a thin film: turf that carries its whole sward on brown earth, and open sand between.
                            const F town=turf::settled(id,n)*community::kept(guilds.shrubs()+.34f*guilds.tree());
                            F open=0.f;
                            if(any(thin>0.f))open=1.f-hi(community::turfed(mask(community::sandy(sq(biosphere::latitude(n)),h-7790.f,s.riverCover),thin>0.f),community::lump(frame.crust.xyz,hit.dp,sqrtF(pixelMeters*footprint))),
                                town);      // no sand patches on the grass of a town
                            open=mask(1.f-(1.f-open)*community::watered(h-7790.f,s.riverCover,town),(s.islet<1.f)&(h>7776.f));
                            column.grass=column.grass*(1.f-open);column.cover=column.trees+column.grass;column.soil=mix(column.soil,V(.80f,.72f,.57f),.8f*lo(open,thin));
                            column.dry=column.dry*(1.f-hi(.25f*thin,.75f*lush));      // damp air from the sea
                            const F bare=mask(s.coral*(1.f-column.cover)*open,s.islet<1.f);
                            column.soil=mix(column.soil,V(.905f,.862f,.775f),bare);column.rock=column.rock*(1.f-.9f*bare);column.soilCover=hi(0.f,1.f-column.cover-column.frost-column.rock);
                            exposed=mix(exposed,terrestrial::rootPower(terrestrial::floorPower(column)),hi(bare,hi(open,hi(thin,lush))));
                        }
                    };
                    if(isles::on()&&any(s.islet>0.f)){
                        // An island of the deep sea: the plant map knows only sea floor here. The same soil and plant rules, fed with the island's own height, rain and slope.
                        const F up=h-7790.f,steep=len(s.bedGradient-n*dot(n,s.bedGradient));auto supply=province::district7302(n);
                        supply.elevation=hi(0.f,up)+17.f*isles::soil(up);const F known=mask(F(1),s.far.rain>0.f),dry=known*smooth(1.7f,.5f,s.far.rain),black=smooth(.30f,.85f,s.far.lava);supply.rain=.82f-.50f*dry;supply.flux=F(8.f);const F bare=hi(black,smooth(.84f,1.24f,steep+1.1f*(s.islet-1.45f)));supply.relief=.05f+.40f*bare;      // the mountain takes the rain out of the wind: its lee is dry
                        const terrestrial::BedWater damp{F(.08f),F(1.f),F(.74f)};
                        column=terrestrial::sample<false>(n,air,guilds,supply,true,&damp);
                        {       // rock on the ribs, green in the hollows: the shape decides, not patches of one size
                            const F chill=isles::cool(frame.crust.xyz,hit.dp+V(frame.up)*frame.clearance);      // an island of the cool sea: dark rock down to the wash
                            const F high=hi(smooth(10.f,40.f,up),chill*smooth(.8f,4.f,up)),want=(1.f-.96f*bare)*smooth(2.7f,.75f,steep*steep),fit=mix(F(1),lo(F(1),want/hi(.05f,column.cover)),high);
                            column.trees=column.trees*fit;column.grass=column.grass*fit;column.sward=column.sward*fit;column.crowns=column.crowns*fit;const F lack=high*hi(0.f,.94f*want-column.trees-column.grass);
                            column.grass=column.grass+lack;column.cover=column.trees+column.grass;column.rock=mix(column.rock,lo(1.f-want,1.f-column.cover),high);
                            column.bedrock=mix(mix(column.bedrock,V(.190f,.178f,.162f),.92f*high),V(.062f,.057f,.055f),black);column.herb=mix(column.herb,V(.235f,.195f,.092f),.8f*dry);      // yellow grass in the lee, black flows where the mountain still grows
                            column.bedrock=isles::beds(column.bedrock,frame.crust.xyz,hit.dp+V(frame.up)*frame.clearance,up,sqrtF(pixelMeters*footprint),high*(1.f-chill)*smooth(.50f,1.05f,steep));
                            column.soil=mix(column.soil,V(.205f,.180f,.145f),high*smooth(.25f,.75f,steep));      // where no plant holds on, dark weathered rock shows and not pale earth
                            column.soil=mix(column.soil,V(.070f,.063f,.060f),black*(1.f-s.coral));
                            const F rim=(1.f-smooth(3.2f,9.5f,up))*(1.f-high)*(1.f-chill);      // under the first palms lie sand and dry fronds, few plants
                            column.grass=column.grass*(1.f-.68f*rim);column.sward=column.sward*(1.f-.68f*rim);column.cover=column.trees+column.grass;column.soil=mix(column.soil,V(.60f,.50f,.36f),.85f*rim);
                            if(any(chill>0.f)){
                                const F lat=biosphere::latitude(n),warmth=ecology::temperature(lat,hi(0.f,up)),pale=chill*smooth(12.f,2.f,warmth);
                                column.soil=mix(column.soil,V(.120f,.108f,.095f),.85f*chill);column.bedrock=mix(column.bedrock,V(.128f,.122f,.116f),.8f*chill);
                                column.herb=column.herb*mix(V(1.f),V(.97f,.86f,.79f),chill);column.herb=mix(column.herb,V(.150f,.128f,.058f),.75f*pale);column.foliage=mix(column.foliage,V(.120f,.110f,.052f),.6f*pale);
                            }
                        }
                        column.soil=mix(column.soil,V(.905f,.862f,.775f),s.coral);column.rock=column.rock*(1.f-.97f*s.coral);
                        column.soilCover=hi(0.f,1.f-column.cover-column.frost-column.rock);
                        column.albedo=terrestrial::reflectance(column);exposed=terrestrial::rootPower(terrestrial::floorPower(column));
                        // Each island belongs to one patch of the ocean floor. Rays sharing a
                        // vector can hit different islands, a mainland or open water.
                        // Use the landform's own support, saturated because a rib adds
                        // height beyond unit support. Mix reflected power, never gamma.
                        if(any(s.islet<1.f)){
                            [&]() __attribute__((noinline)) {
                                terrestrial::Column old;
                                V bed;
                                continent(old,bed);
                                const F w=sat(s.islet);
                                auto area=[&](F a,F b){
                                    return sel(w>0.f,sel(w<1.f,mix(a,b,w),b),a);
                                };
                                auto light=[&](V a,V b){
                                    return sel(w>0.f,sel(w<1.f,terrestrial::rootPower(mix(a*a,b*b,w)),b),a);
                                };
                                column.elevation=area(old.elevation,column.elevation);
                                column.temperature=area(old.temperature,column.temperature);
                                column.moisture=area(old.moisture,column.moisture);
                                column.dry=area(old.dry,column.dry);
                                column.frost=area(old.frost,column.frost);
                                column.trees=area(old.trees,column.trees);
                                column.grass=area(old.grass,column.grass);
                                column.rock=area(old.rock,column.rock);
                                column.soilCover=area(old.soilCover,column.soilCover);
                                column.crowns=area(old.crowns,column.crowns);
                                column.sward=area(old.sward,column.sward);
                                column.soil=light(old.soil,column.soil);
                                column.bedrock=light(old.bedrock,column.bedrock);
                                column.herb=light(old.herb,column.herb);
                                column.foliage=light(old.foliage,column.foliage);
                                column.snow=light(old.snow,column.snow);
                                column.albedo=light(old.albedo,column.albedo);
                                column.cover=column.grass+column.trees;
                                exposed=light(bed,exposed);
                            }();
                        }
                    }else continent(column,exposed);
                    if(id==0)if(const Mask some=snow::lay(column,frame,s,n,h,hit.dp,sqrtF(pixelMeters*footprint))){
                        column.albedo=sel(some,terrestrial::reflectance(column),column.albedo);
                        exposed=sel(some,terrestrial::rootPower(terrestrial::floorPower(column)),exposed);
                    }
                    if(id==0&&any(s.scree>.01f)){
                        const F tongue=smooth(-.12f,.38f,landcover9::field(frame,hit.dp,41.,415,footprint)+.45f*landcover9::field(frame,hit.dp,11.,416,footprint)),bare=sat(1.15f*s.scree)*tongue,green=column.grass*bare,off=green+.8f*column.soilCover*bare;
                        column.grass=column.grass-green;column.rock=column.rock+off;column.cover=column.trees+column.grass;column.soilCover=hi(0.f,1.f-column.grass-column.trees-column.rock-column.frost);
                        const auto some=off>0.f;column.albedo=sel(some,terrestrial::reflectance(column),column.albedo);exposed=sel(some,terrestrial::rootPower(terrestrial::floorPower(column)),exposed);
                    }
                    exposed=newland::dress(column,exposed,frame,hit,n,ng,h,sqrtF(pixelMeters*footprint));
                    exposed=alluvial::roots(column,exposed,frame,s,n,h,&recruitment,hit.dp,hit.t*1.e6f);
                    landcover::use(soilKinds,seaRock);
                    if(landcover::on()||canyonstrata::on()){landcover::Strata cut;const bool beds=canyonstrata::on();if(beds)cut=canyonstrata::at(frame,s,n,canyonstrata::struck(frame,h,d,hit.t),hit.dp,hit.dp+n*(s.raw-frame.low+canyonstrata::struck(frame,h,d,hit.t)-h),sqrtF(pixelMeters*footprint));exposed=landcover::on()?landcover::apply(column,exposed,frame,s,n,h,hit.dp,sqrtF(pixelMeters*footprint),beds?&cut:nullptr):landcover9::apply(column,exposed,frame,s,n,h,hit.dp,sqrtF(pixelMeters*footprint),beds?&cut:nullptr);}
                    F habitatSpan=sqrtF(pixelMeters*footprint);
                    visited=regrowth::active()&&any((habitatSpan<1840.f)&(column.cover>0.f));
                    F density=1.f;
                    if(visited)
                        event=regrowth::field(frame,hit.dp,n,h,ecology::drought(column.guilds),recruitment,
                                              hit.field.riverWet,hit.field.bedGradient,habitatSpan,&unresolved,&density);
                    exposed=plantMaterial(column,exposed,n,h,recruitment,habitatSpan,frame,hit,event,nullptr,visited?&density:nullptr);
                    landcover::use(soilKinds,seaRock);
                    if(landcover::on())exposed=landcover::bleach(column,exposed);
                    else if(canyonstrata::on()){const F part=shareHere();if(any(part>0.f)){const V herb=column.herb,albedo=column.albedo,pale=landcover9::bleach(column,exposed);column.herb=mix(herb,column.herb,part);column.albedo=mix(albedo,column.albedo,part);exposed=mix(exposed,pale,part);}}
                    if(any(seaRock>0.f)){exposed=rockCoast::dress(column,exposed,frame,s,n,h,hit.dp,sqrtF(pixelMeters*footprint),{seaRock,wild.storm});}
                    if(cutWall){
                        cutFace=cutearth::wall(frame,hit.cutAt,hit.cutSide,n,hit.cutDown,hit.cutFoot,hit.cutLean,pixelMeters,column.soil,column.bedrock,(column.herb*(.8f*column.grass)+column.soil*(column.soilCover+.3f*column.grass+1e-3f))*(1.f/(1.1f*column.grass+column.soilCover+1e-3f)));
                        const F w=cutFace.share,keep=1.f-w;const V lay=cutFace.colour;
                        column.soil=mix(column.soil,lay,w);column.bedrock=mix(column.bedrock,lay,w);column.herb=mix(column.herb,lay,w);column.foliage=mix(column.foliage,lay,w);exposed=mix(exposed,lay,w);column.albedo=mix(column.albedo,lay,w);
                        column.grass=column.grass*keep;column.trees=column.trees*keep;column.crowns=column.crowns*keep;column.sward=column.sward*keep;column.cover=column.cover*keep;column.frost=column.frost*keep;column.rock=column.rock*keep;column.soilCover=hi(0.f,1.f-column.grass-column.trees-column.rock-column.frost);
                        recruitment=recruitment*keep;outcrop=outcrop*keep;lamina=lamina*keep;grit=mix(grit,F(.5f),w);grain=grain*keep;detail=detail*keep;
                    }
                    // Bedding affects exposed faces. A continuous mat
                    // or loose till on a gentle slope hides the seams.
                    if(maySand&&any((bareSand+dryLand)>0.f)){
                        // Exposed substrate and sand inherit the local mineralogy.
                        // Colours entering the aperture are square roots of power.
                        const V axis=norm(n);
                        earth::Spot<F> spot{};
                        spot.metres=column.elevation;
                        spot.dry=sat(bareSand+dryLand);
                        spot.celsius=column.temperature;
                        spot.slope=slope;
                        const auto geo=earth::ground<F>(axis.x,axis.y,axis.z,spot,sqrtF(pixelMeters*footprint)/frame.r);
                        auto power=[](auto a){return V(a.x*a.x,a.y*a.y,a.z*a.z);};
                        const F sorted=sat(.5f*s.desertPan+.5f*s.desertRock);
                        const F armor=(1.f-sat(s.desertSand))*(1.f-sorted);
                        const V floorPower=mix(power(geo.rock),power(geo.scree),sat(1.f-slope));
                        const F ledge=sat(.16f+.57f*slope+.25f*armor);
                        // Water, warmth and age make the soil; the rock under it adds a fifth of the colour, more where the ground is bare and steep.
                        V residue=mix(mix(power(column.soil),power(geo.soil),.20f),mix(power(column.bedrock),floorPower,.30f+.45f*sat(1.6f*slope)),ledge);
                        const auto blown=earth::blown(geo.weight,column.temperature);
                        const V dune(blown.x,blown.y,blown.z);      // open sand is sand in every climate: where soil has formed on it, plants stand and hide it
                        const V grains=mix(dune,power(geo.scree),armor*.66f);
                        residue=mix(residue,dune,.7f*smooth(0.f,3.f,rain::sand(axis).metres)*smooth(.35f,.05f,slope)*smooth(.55f,.95f,dunes::barren(axis)));      // between the dunes lies a thin sheet of the same sand, and soil where it rains enough
                        exposed=mineralFloor(column,exposed,residue,grains,bareSand,dryLand);
                        recruitment=recruitment*(1.f-bareSand);
                        outcrop=outcrop*(1.f-bareSand);lamina=lamina*(1.f-bareSand);
                        grit=mix(grit,1.f-sorted,bareSand);
                        grain=grain*(1.f-.76f*bareSand);
                        detail=detail*(1.f-.78f*bareSand);
                    }
                    F scar=sat(.214f*absF(s.bedStep));
                    F exposure=sat(.47f*column.rock+(outcrop+.59f*scar)*(1.f-column.grass-column.frost));
                    F reveal=.194f+.806f*exposure;
                    // Grain contrast is joined to the same exposed
                    // fraction, including the lamina already in grit.
                    grit=mix(F(.5f),grit,.42f+.58f*reveal);
                    lamina=lamina*reveal;
                    if(canyonstrata::on()){const F flat=hi(smooth(.95f,.40f,slope),smooth(.65f,1.10f,slope));if(any(flat>.01f))lamina=lamina*(1.f-.85f*flat*shareHere());}
                }
                V parent=coupled?V(0):terrestrial::illuminate(column,diffuse,direct,visibility,terminator);
                background=relief?parent:alpine::shade(frame,hit,d,ng,parent,h,pixelMeters,footprint,
                    visibility,terminator,grain,column,any(resolved>0.f)?&pattern:nullptr,!coupled);
                if(canyonstrata::on()&&!relief){V fall=s.bedGradient-n*dot(n,s.bedGradient);F part=sat(column.rock)*smooth(.65f,1.10f,len(fall));if(any(part>.01f)){part=part*shareHere();if(coupled)pattern.gain=mix(pattern.gain,V(1),.85f*part);else background=mix(background,parent,.6f*part);}}
                landcover::use(soilKinds,seaRock);const V gainToday=pattern.gain,slopeToday=pattern.slope;const F wildGrass=column.grass,wildSward=column.sward,wildRock=column.rock,wildSoil=column.soilCover,wildFrost=relief?archive->relief.wildFrost:column.frost;
                if(landcover::on()&&any(bareSand<1.f)){const auto o=landcover::broken(frame,s,column,n,hit.dp,sqrtF(pixelMeters*footprint),k,visibility);// Only the loose mantle takes on the averaged grain response.
        // On exposed rock the bed's own projected bands set its width.
        const F matrix=sat(column.rock)*(1.f-sat(wildFrost));
        V gain=mix(landcover::calm(pattern.gain,pixelMeters),pattern.gain,matrix)*o.light,tilt=o.tilt;
                    if(canyonstrata::on()){const F far=sqrtF(pixelMeters*footprint),share=shareHere(),bareWall=share*sat(column.rock)*smooth(.50f,.95f,len(s.bedGradient-n*dot(n,s.bedGradient)));landcover9::Bed bedding;
                        if(any(bareWall>0.f)&&canyonstrata::bed(frame,bedding)){const auto w=landcover9::broken(frame,s,column,n,hit.dp,far,k,share,canyonstrata::struck(frame,h,d,hit.t)-h,&bedding);gain=mix(gain,landcover9::calm(pattern.gain,pixelMeters)*hi(w.light,mix(F(.90f),F(.66f),sat(visibility))),bareWall);tilt=mix(tilt,w.tilt,bareWall);}}
                    pattern.gain=gain;pattern.slope=pattern.slope-tilt;}
                if(landcover::on()){const F ownKinds=volcano::enabled()&&frame.solved.count?soilKinds*volcano::wild(frame.solved,hit.dp,footprint):soilKinds;pattern.gain=mix(gainToday,pattern.gain,ownKinds);pattern.slope=mix(slopeToday,pattern.slope,ownKinds);}
                if(!landcover::on()&&canyonstrata::on()){const F part=shareHere();if(any(part>0.f)){landcover9::Bed bedding;const bool bedded=canyonstrata::bed(frame,bedding);const auto o=landcover9::broken(frame,s,column,n,hit.dp,sqrtF(pixelMeters*footprint),k,part,canyonstrata::struck(frame,h,d,hit.t)-h,bedded?&bedding:nullptr);pattern.gain=mix(pattern.gain,landcover9::calm(pattern.gain,pixelMeters)*hi(o.light,mix(F(.90f),F(.66f),sat(visibility))),part);pattern.slope=pattern.slope-o.tilt*part;}}
                if(canyonstrata::on()){
                    V fall=s.bedGradient-n*dot(n,s.bedGradient);const F S=len(fall);F part=sat(column.rock)*smooth(.50f,.95f,S);
                    if(any(part>.01f)){
                        const F wide=sqrtF(pixelMeters*footprint),high=wide*lo(S+.05f,F(1.f));part=part*shareHere();
                        if(any(part>.01f)){
                            const V solid=hit.dp+n*(s.raw-frame.low+canyonstrata::struck(frame,h,d,hit.t)-h);
                            // Joints stand upright: their planes hold the local vertical, whatever the place on the planet.
                            double one[3]={.81,-.31,.50},two[3]={-.22,.85,.48};
                            for(const auto& q:ranges::active.list){if(q.kind!=1||q.body!=frame.id)continue;const auto& x=frame.crust.xyz;if(x[0]*q.c[0]+x[1]*q.c[1]+x[2]*q.c[2]<=0)continue;for(int a=0;a<3;a++){one[a]=.88*q.e[a]+.47*q.f[a];two[a]=-.36*q.e[a]+.93*q.f[a];}break;}
                            // No joint runs as straight as a ruler: the rock is read a little to the side, more over metres, less over hands.
                            const V climb=fall*(1.f/hi(S,.05f)),across=cross(n,climb);      // n is the local vertical here: climb points up the slope, across runs level along the wall
                            auto square=[&](const double (&q)[3]){return smooth(.80f,.94f,absF(dot(across,V(Vec{float(q[0]),float(q[1]),float(q[2])}))))*smooth(1.0f,2.0f,S);};
                            const F onA=square(one),onB=square(two);
                            const F along=canyonstrata::struck(frame,h,d,hit.t)-7790.f+canyonstrata::sway(frame,hit.dp,wide),jump=1.3f*landcover9::beds(along,6.3f,179,high)+.5f*landcover9::beds(along,1.9f,180,high);
                            const bool split=any(onA+onB>0.f);const landcover9::Block none{F(0.f),F(0.f),F(0.f)};
                            const F stray=!split?F(0.f):.30f*landcover9::field(frame,solid,6.1,111,wide)+.11f*landcover9::field(frame,solid,1.3,112,wide)+.04f*landcover9::field(frame,solid,.31,113,wide)+jump;
                            const V rough=solid+V(Vec{float(one[0]+two[0]),float(one[1]+two[1]),float(one[2]+two[2])})*stray;
                            const F agape=!split?F(0.f):.45f+1.1f*smooth(-.45f,.45f,landcover9::field(frame,solid,3.4,120,wide));const auto wideA=!any(onA>0.f)?none:landcover9::block(frame,rough,one,13.,97,wide,agape),wideB=!any(onB>0.f)?none:landcover9::block(frame,rough,two,19.,98,wide,agape),nearA=!any(onA>0.f)?none:landcover9::block(frame,rough,one,2.9,99,wide,agape),nearB=!any(onB>0.f)?none:landcover9::block(frame,rough,two,4.3,100,wide,agape);
                            // An upright plane leaves an upright line only on a steep wall that it meets square on; elsewhere its line runs slanting across the slope and two sets cross like scratches. So each wall shows the one set that splits it.
                            // Beds lie level; only from block to block they stand a little higher or lower.
                            const F z=canyonstrata::struck(frame,h,d,hit.t)-7790.f+.16f*(onA*wideA.own+onB*wideB.own)+.05f*(onA*nearA.own+onB*nearB.own);
                            // A ledge runs on for some tens of metres, then it has broken off or lies under dust.
                            const F lastA=.30f+.85f*smooth(-.35f,.45f,landcover9::field(frame,solid,71.,114,wide)),lastB=.15f+1.05f*smooth(-.25f,.45f,landcover9::field(frame,solid,17.,115,wide));
                            const F bedA=landcover9::beds(z,6.3f,93,high),bedB=landcover9::beds(z,1.9f,94,high);auto ledge=[&](const F& here,float metres,int salt){return here-landcover9::beds(z+.16f*metres,metres,salt,high);};
                            const F big=ledge(bedA,6.3f,93)*(1.f+.45f*(onA*wideA.own+onB*wideB.own)),step=.20f*big*lastA;const auto shelves=wallbeds::ledges(frame,solid,z+canyonstrata::sway(frame,hit.dp,wide),wide,high);
                            // A joint belongs to the strong bed it splits and ends at the soft one above and below.
                            const F strong=smooth(-.25f,.20f,bedA),firm=smooth(-.10f,.35f,bedB),many=!split?F(0.f):smooth(-.20f,.45f,landcover9::field(frame,solid,41.,96,wide));
                            const F depth=!split?F(0.f):.35f+.75f*smooth(-.40f,.40f,landcover9::field(frame,solid,8.3,116,wide)),massive=!split?F(0.f):smooth(-.35f,.45f,landcover9::beds(z+canyonstrata::sway(frame,hit.dp,wide),27.f,148,high)),few=1.35f-.95f*massive,gap=depth*hi(1.05f*strong*(.25f+.75f*massive)*hi(onA*wideA.gap,onB*wideB.gap),.60f*many*firm*few*hi(onA*nearA.gap,onB*nearB.gap));
                            const V upwall=(climb+n*S)*(1.f/sqrtF(1.f+S*S));auto way=[&](const double (&q)[3]){return sel(dot(across,V(Vec{float(q[0]),float(q[1]),float(q[2])}))>0.f,F(1.f),F(-1.f));};
                            const F flank=depth*(onA*way(one)*(strong*(.25f+.75f*massive)*wideA.flank+.7f*many*firm*few*nearA.flank)+onB*way(two)*(strong*(.25f+.75f*massive)*wideB.flank+.7f*many*firm*few*nearB.flank));
                            pattern.slope=pattern.slope+upwall*(part*(.60f*big*lastA+shelves.tilt))-across*(part*.95f*lo(F(1.f),hi(F(-1.f),flank)));
                            const F light=lo(F(1.40f),hi(F(.55f),1.f+part*step))*(1.f-.34f*part*gap)*mix(F(1.f),shelves.light,part);
                            if(coupled)pattern.gain=pattern.gain*light;else background=background*light;
                        }
                    }
                }
                if(relief){column.grass=archive->grass;column.sward=archive->sward;column.rock=archive->relief.rock;column.soilCover=archive->relief.soilCover;}
                if(cutWall&&!relief){const F w=cutFace.share;pattern.gain=mix(pattern.gain,V(cutFace.light,cutFace.light,cutFace.light),w);pattern.slope=mix(pattern.slope,cutFace.tilt,w);pattern.cavity=pattern.cavity*(1.f-w);if(!coupled)background=mix(background,parent*cutFace.light,w);}
                ground=background;
                // Resolve waves, soil, facets and plants around a single
                // radiometric parent. The handover uses ray width in metres.
                if(any(detailWeight>0.f)){
                    dry=column.dry;
                    if(!intrinsic){
                        growth=biomass(frame,hit.dp,footprint);
                        F density=sat(.131f+.69f*column.trees+.96f*column.grass+.513f*column.guilds.sedges);
                        growth=sat(growth*(.46f+.62f*density)+.188f*density);
                    }
                    if(own&&coupled&&plots){
                        // The relief slot retains the finished receiver. Apply
                        // the fixed paving once while snow, rock and soil
                        // coverage are all available to the ground model.
                        if(!relief)work(roomToRoot);
                        else if(mine.any)openEarth::bend(mine,roomToRoot,pixelMeters,footprint,ng);      // the colours are in the slot, the small relief and the room for turf are not
                        prepared=true;
                    }
                    if(archive&&!intrinsic){
                        uint8_t expected=0;
                        if(archive->state.compare_exchange_strong(expected,1,std::memory_order_acq_rel)){
                            archive->soil=column.soil;archive->bedrock=column.bedrock;archive->herb=column.herb;
                            archive->growth=growth;archive->dry=dry;
                            archive->frost=column.frost;archive->trees=column.trees;archive->grass=column.grass;archive->sward=column.sward;archive->rock=column.rock;archive->moisture=column.moisture;archive->temperature=column.temperature;archive->elevation=column.elevation;
                            if(coupled){
                                V receiver=sel(column.trees>0.f,exposed,column.albedo);
                                new(&archive->relief) DrySample::Relief{receiver,column.foliage,h,grit,
                                    lamina,column.crowns,{gainToday,slopeToday,pattern.cavity},column.rock,column.soilCover,column.snow,wildGrass,wildSward,wildRock,wildSoil,wildFrost};
                                archive->state.store(4,std::memory_order_release);
                            }else{
                                new(&archive->intrinsic) DrySample::Intrinsic{column.albedo,column.foliage,column.snow,
                                    exposed,column.rock,column.soilCover,grit,lamina,column.crowns};
                                archive->state.store(3,std::memory_order_release);
                            }
                        }
                    }
                    if(!coupled){
                        if(any(column.trees>0.f)){
                            V replacement=exposed*(.039f+.143f*terminator+.837f*diffuse+.077f*direct*visibility);
                            ground=sel(column.trees>0.f,background*alpine::divide(replacement,parent),background);
                        }
                        // A coast is a local sediment and moisture response.
                        // Its support is the true contact elevation.
                        if(any((h<7812.f)&(footprint<5.f)))
                        {
                            const V inland=ground;
                            ground=canopy(ground,growth,nv,diffuse,dot(-d,k),0.f,h,footprint,s.grain,terminator,slope,hit.dp,&frame);
                            if(!newland::shelter.lands.empty())ground=mix(ground,inland,newland::iced(n));
                        }
                        F strata=hi(.314f,1.f+.061f*grain+.118f*detail+.262f*lamina);
                        ground=ground*strata;
                        ground=steppe(frame,hit,dry,ground,h,grain,diffuse,terminator,direct,visibility,grit,lamina,column);
                        ground=outcropBeds(frame,hit,ng,ground,h,grain,diffuse,terminator,direct,visibility,grit,lamina,dry,footprint,pixelMeters,column);
                    }
                    if(prior){
                        uint8_t expected=0;
                        if(prior->state.compare_exchange_strong(expected,1,std::memory_order_acq_rel)){
                            new(&prior->fixed) DrySample::Fixed{background,ground,radiance.open,radiance.hit,radiance.vis};
                            prior->soil=column.soil;prior->bedrock=column.bedrock;prior->herb=column.herb;
                            prior->growth=growth;prior->dry=dry;
                            prior->frost=column.frost;prior->trees=column.trees;prior->grass=column.grass;prior->sward=column.sward;prior->rock=column.rock;prior->moisture=column.moisture;prior->temperature=column.temperature;
                            prior->state.store(2,std::memory_order_release);
                        }
                    }
                }
            }
            if(!prepared&&plots){
                const F plot=roomToRoot;
                if(own){
                    work(plot);
                }else if(any(plot<1.f)){                                // as bright as the ground beside it, in the colour of dry earth
                    const auto bare=[](V c){return V(.8f,.74f,.65f)*(.3f*c.x+.59f*c.y+.11f*c.z);};
                    column.albedo=mix(bare(column.albedo),column.albedo,plot);exposed=mix(bare(exposed),exposed,plot);
                    column.grass=column.grass*plot;column.trees=column.trees*plot;column.crowns=column.crowns*plot;column.cover=column.cover*plot;growth=growth*plot;
                }
            }
            if(cutWall)growth=growth*(1.f-cutFace.share);
            if(any(bareSand+dryLand>0.f))growth=growth*(1.f-bareSand)*(1.f-.93f*dryLand);
        if(const F buried=hi(bareSand,s.beachSand());any(buried>0.f)){
            // Unsorted clasts stop showing through when buried. Retain
            // the actual microfacet variance from the exposed material.
            const F exposedFraction=1.f-buried;
            pattern.gain=mix(pattern.gain,V(1.f),buried);
            pattern.slope=pattern.slope*exposedFraction;
            pattern.cavity=pattern.cavity*exposedFraction;
        }
            if(!waterOnly&&id==0&&any((bareSand<1.f)&(pixelMeters<14.f))){const auto g=landcover::gravel(frame,s,column,n,hit.dp,sqrtF(pixelMeters*footprint),k,visibility);const F there=(1.f-bareSand)*(1.f-s.beachSand());
        const F mantle=there*(1.f-sat(column.rock)*(1.f-sat(column.frost)));
        {const F even=.30f*pattern.gain.x+.59f*pattern.gain.y+.11f*pattern.gain.z;pattern.gain=mix(pattern.gain,V(even,even,even),(.28f*mantle)*smooth(14.f,5.f,pixelMeters));}      // clouds of colour with no cause: only their light and dark stays
            pattern.gain=pattern.gain*mix(V(1.f),g.hue*g.light,there);pattern.slope=pattern.slope*mix(F(1.f),g.calm,mantle)-g.tilt*there;}      // the common bumps, round and of one size, make way for the grit
            F ours(0.f),unseen(0.f);struct{F sunlit=1.f,open=1.f;}lit;      // how far the small shapes, their light and their roughness are those of the known land
            // Where the land is known step by step, its sheet says the colour, and from about a metre wide on all the rest: no old rule adds plants, snow or shapes there.
            landlook::Surface land;
            if(!waterOnly&&id==0&&landsheet::on()){
                land=landlook::at(frame,hit.dp,h-7790.f,n,ng,k,sqrtF(pixelMeters*footprint),F(0.f),s.snow,s.bank);
                {const F rest=1.f-s.beachSand();land.share=land.share*rest;land.shape=land.shape*rest;}      // the sand of a beach has its own colour, below
                if(any(land.share>0.f)){
                    // Two colours stand for one ground: `albedo` with its plants, `exposed` as it lies under standing trees. Close by, both leave the grass its own colour, or cells with and without a tree would show as squares.
                    const F old=1.f-land.shape,grass=sat(column.grass),plants=sat(column.grass+column.trees),mine=mix(land.share*(1.f-plants),land.share*(1.f-column.crowns),land.shape);const V root=terrestrial::rootPower(land.bare.colour);
                    bareSand=hi(bareSand*old,land.dune);dryLand=dryLand*old;
                    column.grass=column.grass*old;column.frost=column.frost*old;      // the crowns stay: the same stand is drawn over this floor at every distance
                    column.albedo=mix(column.albedo,root,mine);exposed=mix(exposed,root,mix(land.share*(1.f-grass),land.share,land.shape));column.soil=mix(column.soil,root,land.share);column.bedrock=mix(column.bedrock,root,land.share);
                }
            }
            if(!waterOnly&&id==0){      // snow lies over the small bumps of the ground and has shapes of its own
                const F deep=smooth(.55f,1.f,column.frost)*(1.f-land.shape),wide=sqrtF(pixelMeters*footprint);
                if(any(deep>0.f)){pattern.gain=mix(pattern.gain,V(1.f),.85f*deep);pattern.slope=pattern.slope*(1.f-.85f*deep)-snow::skin(frame,hit.dp,n,s.bedGradient-n*dot(n,s.bedGradient),h-7790.f,wide,deep);}
            }
            if(volcano::enabled()){volcano::openRock=F(0);volcano::blackSand=id==0&&waterOnly&&frame.solved.count?volcano::at(frame.solved,hit.dp,footprint).cover:F(0);}
            if(isles::on()&&isles::chart().anyCool)volcano::blackSand=hi(volcano::enabled()?volcano::blackSand:F(0),id==0?isles::cool(frame.crust.xyz,hit.dp+V(frame.up)*frame.clearance):F(0));      // the sea grinds dark sand from dark rock
            if(volcano::enabled()&&id==0&&!waterOnly&&frame.solved.count){
                const auto rock=volcano::at(frame.solved,hit.dp,footprint);
                if(rock.any){
                    const V solidAt=volcano::solid(hit.dp,n,h);
                    // Plants come back with age, last where loose ash slides.
                    const F patch=mineral::read(frame,solidAt,footprint,8,0x6c1e52d3u).value,spot=mineral::read(frame,solidAt,footprint,9,0x19d7a34fu).value,tuft=mineral::read(frame,solidAt,footprint,10,0x2d90b3e7u).value;
                    const F cut=volcano::wall(rock,slope)*rock.cover,steepRock=smooth(.30f,.75f,slope);
                    const F bare=hi(.95f*cut,volcano::bare<F>(rock.age+.05f*grain-.14f*sat(.6f*patch+.7f*spot+.3f*tuft)*smooth(.95f,.70f,rock.age)+.12f*rock.form*smooth(.98f,.80f,rock.age)*-1.f,rock.ash,rock.cover));
                    V stone=volcano::colour(rock,mix(grain,.75f*mineral::read(frame,solidAt,footprint,10,0x5b17e2c9u).value+.45f*mineral::read(frame,solidAt,footprint,11,0x2ce90b13u).value,steepRock),mix(s.fine,mineral::read(frame,solidAt,footprint,12,0x4d02a7f1u).value,steepRock),patch,spot,1.f,F(0.f),h,slope,footprint);
                    // Young soil carries a patchwork, not a lawn: dark fern and scrub in the hollows, short grass, dry straw on the ribs.
                    const V weave=mix(mix(V(1),V(.66f,.76f,.70f),smooth(.0f,.75f,-.9f*rock.form-.25f*patch-.3f*tuft)),V(1.22f,1.04f,.92f),.8f*smooth(.10f,.80f,.9f*rock.form+.25f*patch+.3f*tuft));
                    column.herb=mix(column.herb,column.herb*weave,rock.cover);column.foliage=mix(column.foliage,column.foliage*weave,rock.cover);column.albedo=mix(column.albedo,column.albedo*weave,rock.cover);
                    volcano::blackSand=rock.cover;volcano::openRock=bare;
                    {const F plainGain=.30f*pattern.gain.x+.59f*pattern.gain.y+.11f*pattern.gain.z,calmGain=hi(plainGain,.72f+.28f*plainGain);pattern.gain=mix(pattern.gain,V(calmGain,calmGain,calmGain),bare);}      // the common ground tints itself with moss and herbs: none grow here, only light and dark stay
                    F tone;ng=clinker::near(frame,solidAt,footprint,ng,n,rock,slope,bare,grain,tone,h);stone=stone*tone;
                    column.soil=mix(column.soil,stone,bare);column.bedrock=mix(column.bedrock,stone,bare);
                    column.albedo=mix(column.albedo,stone,bare);exposed=mix(exposed,stone,bare);
                    column.herb=mix(column.herb,stone,bare);column.foliage=mix(column.foliage,stone,bare);
                    const F left=1.f-bare;column.sward=column.sward*left;column.grass=column.grass*left;column.trees=column.trees*left;column.crowns=column.crowns*left;column.cover=column.cover*left;growth=growth*left;column.frost=column.frost*(1.f-bare);column.snow=column.snow*(1.f-bare);      // young ash and lava are warm and dark: snow does not stay
                }
            }
            if(!waterOnly&&any(s.strand<400.f)){      // behind the beach: blown sand with its grass, then shrubs bent by the wind, then the wood
                const F grass=s.coast*community::duneGrass(s.strand),shrubs=s.coast*community::scrub(s.strand),wood=1.f-s.coast*(1.f-community::wood(s.strand)),tufts=.52f*grass+.10f*sat(column.dry)*shrubs;
                const F green=hi(column.grass*(1.f-grass),lo(tufts+.72f*shrubs*(1.f-.5f*grass),1.f-column.frost)),blown=grass*(1.f-.55f*shrubs);
                const V sand=landsheet::beachSand(column.bedrock,newland::shelter.lands.empty()?F(0.f):newland::iced(n),s.surveyed);
                column.herb=mix(mix(column.herb,V(.33f,.36f,.21f),.75f*shrubs),V(.47f,.46f,.31f),blown);column.soil=mix(column.soil,sand,.85f*blown);
                const F touched=hi(hi(grass,shrubs),1.f-wood);column.trees=column.trees*wood;column.crowns=column.crowns*wood;column.grass=mix(column.grass,lo(green,1.f-column.trees-column.frost),hi(hi(grass,shrubs),s.coast*smooth(8.f,0.f,s.strand)));column.sward=mix(column.sward,column.grass,grass);
                column.rock=column.rock*(1.f-hi(grass,shrubs));column.cover=column.trees+column.grass;column.soilCover=hi(0.f,1.f-column.cover-column.frost-column.rock);
                column.albedo=mix(column.albedo,terrestrial::reflectance(column),touched);exposed=mix(exposed,terrestrial::rootPower(terrestrial::floorPower(column)),touched);growth=growth*(1.f-.5f*grass);recruitment=recruitment*wood;
            }
            if(const F open=s.beachSand();any(open>0.f)){      // a beach: the waves decide what lies there, not the soil and plants round it
                const F rest=1.f-open;const V sand=mix(V(.905f,.862f,.775f),landsheet::beachSand(column.bedrock,newland::shelter.lands.empty()?F(0.f):newland::iced(n),s.surveyed),s.washed)*landsheet::soaked(s.seaWet);
                column.grass=column.grass*rest;column.trees=column.trees*rest;column.crowns=column.crowns*rest;column.sward=column.sward*rest;column.cover=column.cover*rest;column.rock=column.rock*rest;growth=growth*rest;recruitment=recruitment*rest;
                column.soilCover=mix(column.soilCover,1.f-column.frost,open);column.soil=mix(column.soil,sand,open);column.albedo=mix(column.albedo,sand,open);exposed=mix(exposed,sand,open);
            }
    if(!waterOnly&&any(detailWeight>0.f)){
                F nominal=t*frame.pixelScale();
                if(any((h>7789.59f)&(nominal<.00048f))&&!(coupled&&!any(bareSand<1.f)))
                    ground=turf::surface(frame,hit,d,ng,ground,h,pixelMeters,footprint,visibility,terminator,diffuse,growth,slope,dry,column,any(resolved>0.f)?&soil:nullptr,nullptr,turf::turfGridEnabled()&&any(resolved>0.f)?&roomToRoot:nullptr);
                // Loose sand has no crust, no cracks, no felt of roots and no rock pattern: only its grain and its ripples.
                if(any(dryLand>0.f)){
                    const F keep=1.f-.93f*dryLand;
                    soil.carpet=soil.carpet*keep;soil.herb=soil.herb*keep;
                }
                if(cutWall)soil.thin(1.f-cutFace.share);
                if(any(bareSand>0.f)){
                    soil.thin(1.f-bareSand);
                    if(!coupled)ground=mix(ground,background,bareSand);
                }
                if(!coupled){
                    if(frame.dome){
                        F influence=smooth(47.2f,4.9f,pixelMeters);
                        V sky=frame.dome->ambient(ng);
                        V tint=daylight::root(sky*V(2.46f,2.127f,1.614f)+V(.096f,.137f,.183f));
                        F weight=influence*(.074f+.504f*sq(1-sat(1.13f*diffuse)));
                        ground=ground*mix(V(1),tint,weight);
                    }
                    ground=littoral::wetSand(ground,ng,d,h,sea.wet,rough,grain);
                    if(coat.damp>0.f)ground=stormfilm::settle(frame,hit,coat,ground,ng,d,grain,slope,rough,sea.wet,visibility,terminator,growth);
                    landcover::use(soilKinds,seaRock);
                    if(landcover::on()){brook::countryRock=column.bedrock;brook::ownShare=soilKinds;brook::ownRock=true;}
                    ground=brook::shade(frame,poured.hit(),d,ng,ground,pixelMeters,diffuse,visibility,direct,terminator,grain,time,horizon,dry,wall,coat);
                    brook::ownRock=false;
                    ground=ground*mix(1.f,shadeworld::displayGain(),terminator);
                    ground=summit::surface(frame,hit,d,ng,ground,h,grain,slope,outcrop,visibility,direct,diffuse,
                                           coat.damp,growth,pixelMeters,rough,radiance,column.frost,wall);
                    background=background*mix(1.f,shadeworld::displayGain(),terminator);
                    ground=sel(detailWeight>0.f,mix(background,ground,detailWeight),background);
                }
            }
            if(ephemeris::enabled()){
                if(!coupled&&!any(detailWeight>0.f))ground=ground*mix(1.f,shadeworld::displayGain(),terminator);
                F meters=t*1.e6f;
                // Only a camera using the planet-local wind and precise
                // position has a matching explicit branch layer here.
                F remote=frame.altitude>182000.f&&!frame.wind?
                         F(1):GroveLens(frame).unresolved(meters,pixelMeters);
                F optical=foliage::landEnabled()?woodlandArea(column.crowns,hit,h,sqrtF(pixelMeters*footprint)):F(0),ocular=-1.f;
                V spectral=column.foliage;
                bladeSense::Optics scattering;
                crownPopulation::Profile profile;
                auto distant=(column.trees>0.f)&(remote>0.f)&(resolved>0.f);
                if(any(distant)){
                    auto bank=column.guilds;      // whole on both paths, see above
                    F support=sqrtF(pixelMeters*footprint);
                    bool changing=regrowth::active();
                    if(changing&&!visited)event=regrowth::field(frame,hit.dp,n,h,ecology::drought(bank),fromStore?seeded:recruitment,
                                                       hit.field.riverWet,hit.field.bedGradient,support,&unresolved);
                    auto mixOfTrees=crownPopulation::distribution(bank,biosphere::latitude(n),h,event.exposure);
                    if(birch::on())birch::boreal(mixOfTrees,n,h);
                    newland::conifers(mixOfTrees,n);
                    if(any(recruitment>0.f))alluvial::competition(mixOfTrees,bank,biosphere::latitude(n),h,recruitment);
                    profile=mixOfTrees.profile();
                    F cover=column.crowns,opening=.437f;
                    if(any(support<110.f)){
                        // The lens now resolves gaps and clusters within
                        // the parent stand. Condition its branch area on
                        // the opening seen by the corresponding roots.
                        opening=woodlandOpening(frame,hit.dp,support);
                        F local=terrestrial::conditioned(bank,column.trees,cover,opening,mixOfTrees.section,biosphere::latitude(n));
                        cover=mix(cover,local,smooth(110.f,9.f,support));
                        // Recruitment uses the whole patch's mean as its
                        // last measured openings pass out of the footprint.
                        // A neighbouring ray may still resolve that patch.
                        opening=mix(F(.437f),opening,smooth(110.f,24.f,support));
                    }
                    F standRatio=1.f;
                    if(changing){
                        F population=regrowth::density(bank,column.trees,opening,h,biosphere::latitude(n),recruitment);
                        standRatio=regrowth::ratio(population,event.share,event.gap);
                        cover=regrowth::mixedArea(cover,standRatio,population,event,unresolved,support);
                    }
                    // Preserve the local sky aperture on a fully resolved
                    // ray, even when its neighbour uses an aggregate crown.
                    optical=sel(distant,woodlandArea(cover,hit,h,support),optical);
                    if(cover::active.grouped())
                        seedFront::canopy(frame,bank,mixOfTrees,biosphere::latitude(n),h,nv,support,
                                          mask(F(1.f),distant&(optical>0.f)),spectral,scattering);
                    if(cover::active.grouped()&&any(support<186.f)){
                        seedFront::update(frame,hit,-d,n,h,pixelMeters,support,remote,bank,mixOfTrees,profile,
                                          recruitment,column.trees,column.crowns,resolved,opening,optical,ocular,spectral,scattering,standRatio,event.damage);
                    }
                }
                // The companion rises and sets independently. Its
                // contribution follows the actual mineral and plant
                // fractions of this column at the receiver footprint.
                F amberVisible=withoutCity*companion;
                F incidence=sat(dot(ng,l))*smooth(-.007f,.009f,sd);
                if(any((incidence>0.f)|((sd>-.059f)&(resolved>0.f)))){
                    F weight=hi(smooth(.618f,.341f,sd),resolved*sat(210.f*incidence));
                    F clear=withoutCity;
                    if(any(weight>0.f)){
                        auto q=shadeworld::query(frame,hit,horizon,1);
                        clear=mix(clear,q.vis,weight);
                    }
                    amberVisible=clear*companion;
                    if(!coupled){
                        F power=.112f*shadeworld::companion()*clear*incidence*companion;
                        V reflectance=mix(column.albedo*column.albedo,wall.reflectance,wall.area);
                        ground=daylight::root(ground*ground+reflectance*V(1.f,.59f,.27f)*power);
                    }
                }
                resolved=resolved*(1.f-wall.area);
                if(any(resolved>0.f)){
                    V receiver=sel(column.trees>0.f,exposed,column.albedo);
                    rockCoast::share=seaRock;rockCoast::tone=column.herb;
                    forestFloor::herbs=F(1.f);if(!waterOnly)forestFloor::lay(frame,hit,column,pixelMeters,footprint,h,resolved,roomToRoot,shore,coupled?hi(sea.wet,coat.damp):F(coat.damp),receiver,soil);
                    if(!waterOnly)forestFloor::trodden(frame,hit,column,pixelMeters,footprint,h,resolved,roomToRoot,receiver,soil);
                    if(!waterOnly&&id==0)forestFloor::meadow(frame,hit,d,column,pixelMeters,footprint,resolved,roomToRoot,receiver,soil);
                    const F snowHere=waterOnly?F(0.f):snowbed::expose(frame,hit,ng,pixelMeters,column,h,outcrop,resolved,receiver,soil,pattern,
                        footprint,roomToRoot,shore,coupled?hi(sea.wet,coat.damp):F(coat.damp));
        if(!waterOnly&&regionalHerbs::enabled()&&cover::active.roots&&
                       any((resolved>0.f)&(meters>6.174f)&(column.grass+column.trees>0.f))){
                        auto shrub=column.guilds;
                        F allowed=mask(sat(1.f-s.riverWet-s.jet)*smooth(.21f,.95f,shore),resolved>0.f);
                        receiver=regionalHerbs::receive(frame,receiver,n,d,ng,h,allowed,meters,
                                  sqrtF(pixelMeters*footprint),column.grass,column.trees,shrub);
                    }
                    landcover::use(soilKinds,seaRock);
                    if(landcover::on()&&!waterOnly&&!mine.any){seedbedLight::nearShare=smooth(.30f,.05f,sqrtF(pixelMeters*footprint))*sat(roomToRoot)*(1.f-snowHere)*soilKinds;if(volcano::enabled())seedbedLight::nearShare=seedbedLight::nearShare*(1.f-volcano::openRock);seedbedLight::nearGround=true;}
                    V contactNormal=ng;
                    if(!waterOnly&&fieldStone::enabled())
                        fieldStone::lay(frame,hit,pixelMeters,footprint,h,coupled?hi(sea.wet,coat.damp):F(coat.damp),
                                        roomToRoot,resolved,contactNormal,column,snowHere,soil);
                    if(wetEdge()&&coupled)receiver=receiver*mix(V(1),V(.80f,.79f,.80f),smooth(.4f,1.f,sea.wet));      // soaked ground is less than half as bright as dry ground
                    if(id==0&&!waterOnly&&canyonstrata::on()&&any((column.rock>.32f)&(resolved>0.f))){
                        // roomToRoot already excludes worked town soil per ray.
                        // A neighbouring ray may see paving in the same packet.
                        const F wetRock=coupled?hi(sea.wet,coat.damp):F(coat.damp);
                        F open=mask(shareHere()*sat(resolved)*sat(roomToRoot)*sat(shore)
                             *smooth(.32f,.78f,column.rock)*smooth(.10f,.012f,wetRock)
                             *sat(1.f-soil.slab-bareSand-seaRock-s.coral)
                             *sat(1.f-snowHere-column.frost-column.trees-column.grass)
                             *sat(1.f-s.riverWet-s.riverCover-s.jet-s.inundation),hit.cutDown<0.f);
                        if(volcano::enabled())open=open*sat(1.f-volcano::openRock);
                        if(any(open>0.f)){
                            const auto face=canyonstrata::breaks(frame,hit,d,contactNormal,h,pixelMeters,sqrtF(pixelMeters*footprint),open);
                            soil.rind=face.rind;
                            // Both the exposed film and the column behind it
                            // receive the same fractional change in power.
                            const F power=1.f+face.pigment;
                            pattern.gain=pattern.gain*sqrtF(power);
                            soil.mineral=sel(face.rind>0.f,foliage::saturate(soil.mineral*power),soil.mineral);
                            pattern.slope=pattern.slope-face.slope;
                        }
                    }
                    // The relief of bare steep rock turns the light in full, at every distance; the softening in seedbedLight is for soil and turf.
                    if(id==0&&!waterOnly&&!mine.any){
                        const F full=smooth(.60f,1.10f,slope)*smooth(.15f,.60f,column.rock)*(1.f-snowHere);
                        if(any(full>0.f)){if(!seedbedLight::nearGround)seedbedLight::nearShare=F(0.f);seedbedLight::nearShare=hi(seedbedLight::nearShare,full);seedbedLight::nearGround=true;}
                    }
                    if(cutWall&&!waterOnly){if(!seedbedLight::nearGround)seedbedLight::nearShare=F(0.f);seedbedLight::nearShare=mix(seedbedLight::nearShare,F(1.f),cutFace.share);seedbedLight::nearGround=true;}
                    soil.pitch=sqrtF(hi(0.f,pixelMeters*footprint));
                    if(jointbed::enabled&&jointbed::landForms&&!waterOnly&&any(snowHere>0.f)){
                        soil.powder=snowHere*smooth(.45f,.019f,soil.pitch);
                    }
                    if(any(land.shape>0.f)){
                        const F old=1.f-land.shape;const auto fade=[&](F& v){v=v*old;};
                        const F shown=soil.exposed*old+land.shape;soil.mineral=(soil.mineral*(soil.exposed*old)+land.bare.colour*land.shape)*(1.f/hi(shown,1.e-6f));soil.exposed=shown;
                        soil.thin(old);fade(soil.powder);fade(soil.slab);fade(soil.rind);fade(pattern.cavity);
                        pattern.gain=mix(pattern.gain,V(1.f),land.shape);pattern.slope=mix(pattern.slope,land.bare.tilt,land.shape);contactNormal=norm(mix(contactNormal,ng,land.shape));receiver=mix(receiver,terrestrial::rootPower(land.bare.colour),land.shape);
                        ours=land.shape;lit.sunlit=mix(lit.sunlit,land.bare.sunlit,land.shape);lit.open=mix(lit.open,land.bare.open,land.shape);unseen=mix(unseen,land.bare.rough,land.shape);
                        if(!seedbedLight::nearGround)seedbedLight::nearShare=F(0.f);seedbedLight::nearShare=hi(seedbedLight::nearShare,land.shape);seedbedLight::nearGround=true;
                    }
                    if(!waterOnly&&any((s.washed>0.f)&(pixelMeters<.02f)))receiver=receiver*mix(V(1.f),landsheet::grit(frame.landSheet,hit.dp,sqrtF(pixelMeters*footprint),s.seaWet,k),s.coral*s.washed);
                    F mainPitch=visibility*lit.sunlit,secondPitch=amberVisible;
                    if(!waterOnly&&maySand){
                        soil.sand=bareSand*sat(1.f-column.frost)*(1.f-land.dune);      // the sheet has ripples of its own
                        dunes::ripplepacket::illuminate(frame.desert,hit.dp,contactNormal,d,h,pixelMeters,
                                                 soil.sand,pattern.slope);
                    }
                    if(!waterOnly)ground=seedbedLight::receive(frame,hit,d,contactNormal,coupled?V(0):ground,receiver,resolved,soil,pattern,
                                grain*(1.f-ours),mix(grit,F(.5f),ours),lamina*(1.f-ours),outcrop,rough+unseen,coupled?hi(sea.wet,coat.damp):F(coat.damp),mainPitch,secondPitch,
                                radiance.open*lit.open,radiance.hit,h,optical,ocular,remote,scattering,spectral,source,profile,district,shore,
                                column.grass+.61f*column.trees+.53f*column.frost);
                    // The shared field is also the sky and wet-film input to
                    // projected foliage. A full stream skips the substrate
                    // BSDF, so publish its wetness here just as receive()
                    // would. Never inherit another packet or camera.
                    else source.wet=hi(sea.wet,coat.damp);
                    opticalState.receiver=&source;
                    opticalState.receiverMask=resolved;
                    if(coupled){
                        if(receipt){receipt->area=sat(shore);receipt->part=V(1);}
                        // A broad gauge still spans multiple pixels after
                        // the metre-scale gravel has integrated away. Use
                        // its measured bank margin to bound projected area.
                        if(any((streamDetail>0.f)&(s.riverCover>0.f)&(shore>0.f))){
                            F opening=sat(radiance.open+.156f*radiance.hit);
                            brook::Lamp current(frame,hit,d,ng,source,visibility,amberVisible,opening);
                            landcover::use(soilKinds,seaRock);
                            if(landcover::on()){brook::countryRock=column.bedrock;brook::ownShare=soilKinds;brook::ownRock=true;}
                            V stream=brook::shade(frame,poured.hit(),d,ng,ground,pixelMeters,diffuse,visibility,direct,
                                                  terminator,grain,time,horizon,dry,wall,coat,&current,&air,sea.routed);
                            brook::ownRock=false;
                            if(submerged::view.active&&submerged::view.current.ready){
                                auto& sample=submerged::view.current;
                                sample.cover=sample.cover*shore*mask(streamDetail,s.riverCover>0.f);
                            }
                            if(any(columnRay)){
                                auto& f=current.field;
                                V p=f.primary*sat(dot(n,k)),power=f.power(n);
                                auto fraction=[](F a,F b){return sat(a/hi(.0000001f,b));};
                                V ratio{fraction(p.x,power.x),fraction(p.y,power.y),fraction(p.z,power.z)};
                                opticalState.soilKey=sel(columnRay,ratio,opticalState.soilKey);
                                V q=f.secondary*sat(dot(n,current.source.amber));
                                V warm{fraction(q.x,power.x),fraction(q.y,power.y),fraction(q.z,power.z)};
                                opticalState.soilWarm=sel(columnRay,warm,opticalState.soilWarm);
                                opticalState.soilDepth=hit.t;
                            }
                            V area=sel(columnRay,stream,foliage::display(mix(ground*ground,stream*stream,streamDetail)));
                            // Only the remaining dry substrate can lose
                            // diffuse skylight to a nearby surface.
                            auto streamRay=(s.riverCover>0.f)&(streamDetail>0.f);
                            V dry=ground*ground*(1.f-streamDetail);
                            V sum=area*area;
                            V inv(1.f/hi(.000001f,sum.x),1.f/hi(.000001f,sum.y),1.f/hi(.000001f,sum.z));
                            V fraction=sel(columnRay,V(0),dry*inv);
                            if(receipt){
                                receipt->area=sel(streamRay,receipt->area*(1.f-streamDetail),receipt->area);
                                receipt->part=sel(streamRay,foliage::saturate(fraction),receipt->part);
                            }
                            opticalState.soilSky=sel(streamRay,opticalState.soilSky*fraction,opticalState.soilSky);
                            ground=sel(streamRay,area,ground);
                        }
                        if(mixed){
                            // Average the intercepted powers before
                            // recovering fractions of the combined pixel.
                            V dryPower=ground*ground*shore;
                            V wetPower=water*water;
                            V sum=dryPower+wetPower*(1.f-shore);
                            V inv(1.f/hi(.000001f,sum.x),1.f/hi(.000001f,sum.y),1.f/hi(.000001f,sum.z));
                            // Only a pixel with both materials needs a
                            // power conversion. At either endpoint keep
                            // the same fraction as a one-material packet.
                            auto directMix=[&](V dry,V wet){
                                V mixed=(dry*dryPower+wetPower*wet)*inv;
                                return sel(shore>0.f,sel(shore<1.f,mixed,dry),wet);
                            };
                            opticalState.soilKey=directMix(opticalState.soilKey,waterKey);
                            opticalState.soilWarm=directMix(opticalState.soilWarm,waterWarm);
                            V sky=opticalState.soilSky;
                            if(receipt)receipt->part=foliage::saturate(directMix(receipt->part,V(0)));
                            opticalState.soilSky=sel(shore<1.f,sky*dryPower*inv,sky);
                        }
                        // A complete water column owns its own shadow
                        // and the local crown return. No dry stand may
                        // leak from a neighbouring ray into its footprint.
                        if(foliage::localReturn){
                            auto wet=columnRay|(resolved<1.e-30f);
                            opticalState.standGap=sel(wet,F(0),opticalState.standGap);
                            opticalState.groundBounce=sel(wet,V(foliage::localReturn->leaf),opticalState.groundBounce);
                        }
                        opticalState.soil=F(1);
                    }
                }
            }
            if(coupled){
                if(all(shore>.99999994f))c=ground;
                else c=sel(shore>.99999994f,ground,sel(shore>0.f,
                       foliage::display(mix(water*water,ground*ground,shore)),water));
            }else c=sel(shore>.9999999f,ground,mix(water,ground,shore));
        }else c=water;
        if(!seasonalPack&&any(ice>0.f))
            c=packice::material(frame,hit,d,ng,c,air,air.temperature,ice,shore,h,grain,visibility,terminator,pixelMeters,radiance);
        if(submerged::view.active&&coupled){
            auto& view=submerged::view;
            if(view.current.ready)view.current.cover=biosphere::seasonal()?view.current.cover*(1.f-ice):sel(ice>0.f,F(0),view.current.cover);
            if(view.still.ready)view.still.cover=biosphere::seasonal()?view.still.cover*(1.f-ice):sel(ice>0.f,F(0),view.still.cover);
            view.receiver=hit.t*1.e6f;
            view.publish();
        }
        // Chromatic attenuation along the stellar beam, before
        // applying the camera path. Preserve the diffuse sky floor.
        F inclination=smooth(.410f,-.062f,kd);
        if(!coupled&&any((inclination>0)&(shore>0)&(kd>-.065f))){
            V solar=daylight::sun(10.f).light(hi(0,(h-7790.f)*1.e-6f),kd);
            V tint=daylight::root(solar*V(1.09f,1.21f,1.396f)+V(.023f,.032f,.066f));
            F dose=shore*inclination*visibility*smooth(-.065f,.011f,kd)*(.66f+.18f*direct);
            c=c*mix(V(1),tint,dose*(1.f-resolved));
        }
        if(!coupled)c=c+V(.068f,.415f,.991f)*fres*(.13f+.21f*day)+V(.692f,.796f,.991f)*(.17f*warm+.061f*sq(fres));
    }else if(id==3){
        c=igneous::lava(frame,hit,d,ng,footprint,slope,rough,pigment,veinNode,veinWeight,visibility,terminator,diffuse,direct,light,specular,grain,lamina,h,time,horizon,nullptr,ember,companion,skyClosure);
        if(frame.melt.count)lakes::crust(frame,hit,d,ng,footprint,h,visibility,terminator,c);
    }else{
#if __has_include("glacial.hpp")
        c=glacial(frame,hit,d,ng,footprint,slope,rough,pigment,veinNode,veinWeight,visibility,terminator,diffuse,direct,light,cast,grain,lamina,h,time,horizon,skyClosure);
#else
        F fracture=sat(.71f*mix(s.vein,hi(s.vein,veinNode),veinWeight)+.41f*outcrop+.183f*(1-grit));
        F ice=sat(.5f+(-.29f+.633f*e+.228f*grain+.258f*spots-.39f*fracture)/sqrtF(1+1.35f*pigment));
        V blueIce=mix(V(.021f,.211f,.353f),V(.217f,.591f,.717f),spots);
        V snow=mix(blueIce,V(.874f,.947f,1.038f),ice);
        snow=mix(snow,V(.064f,.287f,.416f),.71f*pow4(fracture));
        F wrap=sqrtF(sat(.47f+.53f*dot(ng,k)))*terminator;
        F frozenLight=.62f*light+.33f*wrap*(.55f+.45f*visibility);
        c=snow*(mix(1,coarseness,.648f)*frozenLight);
        c=c+V(.041f,.389f,.536f)*(.066f+.377f*pow4(fracture))*direct;
        c=c+V(.352f,.464f,.581f)*(specular*(.279f+fracture*.507f)*visibility);

#endif
    }
    if(id==0){
        if(volcano::enabled()&&frame.solved.count){
            const auto rock=volcano::at(frame.solved,hit.dp,footprint);
            if(rock.any){
                // Open melt lights the ground round it: what faces it and lies near takes most.
                const V glow_=igneous::incandescent(F(1345.f)),power=c*c+glow_*glow_*volcano::melt(frame.solved,hit.dp,footprint,n,ng);c=V(sqrtF(power.x),sqrtF(power.y),sqrtF(power.z));
            }
            if(any(rock.heat>.01f)){
                const V solidAt=volcano::solid(hit.dp,n,h);
                // A cooling skin breaks into plates over the melt; where the stream runs fastest it stays open.
                const auto big=mineral::fracture(frame,solidAt,footprint,9,0x3b1d6f05u,0.f),small=mineral::fracture(frame,solidAt,footprint,10,0x51c9e2a7u,0.f),hand=mineral::fracture(frame,solidAt,footprint,11,0x18a6d2c9u,0.f);
                const auto tear=mineral::read(frame,solidAt,footprint,9,0x2f6e2b1u),fray=mineral::read(frame,solidAt,footprint,10,0x6b43a9b5u),skin=mineral::read(frame,solidAt,footprint,11,0x73c1f04du),fleck=mineral::read(frame,solidAt,footprint,12,0x0b5e93a7u),splint=mineral::read(frame,solidAt,footprint,13,0x46d1b8e3u);
                // Seen from close by a crust breaks with a true edge: jagged down to centimetres, no softer than the pixel. From afar the same crack is its mean.
                const F jag=.30f*skin.value+.34f*fleck.value+.24f*splint.value;const auto crack=[&](const mineral::Slab& p,F w){return volcano::crack(p.gap,p.cone,w,jag,p.aperture(w));};
                const F hot=rock.heat*rock.cover,open=smooth(.60f,1.15f,hot+.42f*tear.value+.26f*fray.value),ragged=.35f+1.15f*sat(.5f+1.1f*skin.value+.9f*fleck.value),few=sat((.95f*hot-.24f+.65f*tear.value+.35f*fray.value)*3.6f),vein=(.10f+1.05f*sq(sat(.50f+.85f*tear.value+.35f*fray.value)))*ragged,seam=few*sat(crack(big,(.004f+.027f*sq(hot))*vein)+.7f*crack(small,(.010f+.050f*hot)*(.30f+1.1f*sat(.5f+.9f*fray.value))*ragged)+.35f*crack(hand,F(.02f))*smooth(.4f,.9f,hot))*smooth(.04f,.30f,hot);
                // What glows has a skin of its own: the middle of a seam is hottest, its edges and floating flakes are dull red or black.
                const F crisp=smooth(.12f,.015f,footprint),plate=.95f*big.field+.62f*small.field+.30f*hand.field+.34f*tear.value+.10f*skin.value+.26f*(1.f-hot)+.10f*crisp*(fleck.value+.7f*splint.value),away=.17f*(1.f-hand.filter)+.33f*(1.f-small.filter),flake=smooth(0.f,1.f,sat(.5f+(plate-.22f)/(.24f-.17f*crisp+1.4f*away)));      // plates a pixel no longer holds blur the border instead of moving it
                
                const F ts=1010.f+470.f*mix(F(.68f),seam,big.filter)*(.72f+.28f*rock.heat)+90.f*tear.value-230.f*flake+70.f*fleck.value,to=1240.f+170.f*rock.heat+150.f*tear.value+130.f*fray.value-300.f*flake*(1.f-crack(hand,F(.05f)))+60.f*fleck.value;
                c=mix(c,c*.6f,hot)+igneous::incandescent(ts)*(1.35f*sat(1.6f*seam)*(1.f-open))+igneous::incandescent(860.f+190.f*hot+130.f*tear.value+70.f*fray.value+60.f*skin.value+160.f*seam)*(smooth(.18f,.55f,hot)*(1.f-open)*(1.f-sat(1.6f*seam)))+igneous::incandescent(to)*((1.05f+.35f*crack(small,F(.05f)))*open);
            }
        }
        return c;
    }
    if(id==3){      // the ice of Glacia counts the light of its slopes itself
        const V wall(.20f,.119f,.071f);
        // Unseen slopes exchange diffuse light with the visible wall. The
        // area is the complement of the measured sky aperture. The first
        // hit term is zero when no lit neighbour is visible.
        const F blocked=1.f-sat(radiance.open);
        const V returnRatio=wall*wall*blocked;
        const V gain=V(1.f)+returnRatio*(V(1.f)+returnRatio);
        const F flux=hi(0.f,radiance.hit);
        c=c*(.48f+.52f*radiance.open)+wall*V(sqrtF(gain.x*flux),sqrtF(gain.y*flux),sqrtF(gain.z*flux))*shadeworld::displayGain();
    }
    // Glacia already receives its path radiance and extinction in
    // Weather::apply. Mixing a second near-ground haze into the
    // material made its albedo depend on the position of the observer.
    if(id==4||(id==3&&volcanism::valid()))return c;
    if(id>=2)c=c+V(.099f,.307f,.562f)*((id==4?.44f:.155f)*fres)+V(.98f,.54f,.23f)*(warm*1.3f);
    F close=smooth(1800000.f,230000.f,frame.altitude);
    V air=id==0?V(.193f,.498f,.938f):id==1?V(1.16f,.632f,.321f):
          id==2?V(.266f,.254f,.273f):id==3?V(.682f,.137f,.052f):V(.337f,.785f,.976f);
    F haze=(id==2?.09f:.12f)*close*(1-1/(1+t*(id==2?.319f:1.55f)));
    c=mix(c,air*(.29f+.71f*terminator),haze);
    F mist=smooth(240000,31000,frame.altitude)*(1-1/(1+t*(id==2?38.f:id==3?1220.f:490.f)));
    if(id==0)air=V(.452f,.816f,.834f);
    if(id==3)air=V(.618f,.229f,.172f);
    return mix(c,air*(.32f+.68f*terminator),mist*(id==2?.09f:.31f));
}
#else
;
#endif
}
// put-alone.py
// put-wallface.py
// put-near.py
// put-cracks.py
// put-layers.py
// put-fast8.py
