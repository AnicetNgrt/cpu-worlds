#pragma once
#include "parts.hpp"
// Inside peri::geo after province.hpp. A vertical land column is an
// intrinsic property of a geodetic direction. The only external state
// is the common geological and ecological epoch. Neither the camera,
// distance, ray footprint nor the view normal participates in deciding
// which organisms, soils and snow occupy it.
namespace terrestrial {
struct Column {
    climate::Air air;
    ecology::Field guilds;
    F elevation,temperature,moisture,dry;
    F frost,trees,grass,rock,soilCover,cover,crowns,sward;
    F bare,white,held;      // broad crowns without leaves this day, snow on the ground between trunks, snow that the crowns still hold
    V soil,bedrock,herb,foliage,snow,albedo;
};
inline V rootPower(V q){return V(sqrtF(q.x),sqrtF(q.y),sqrtF(q.z));}
inline F climateDrought(const climate::Air& air){
    return smooth(.419f,.07f,air.rain)*smooth(.334f,.625f,air.temperature);
}
inline F shelter(V n,F h){
    return smooth(7791.f,7810.f,h)*landplants::under(n,h)*smooth(biosphere::active.treeEnd,biosphere::active.treeBegin,absF(biosphere::latitude(n)));
}
inline F acceptedSection(const ecology::Field& g,F support,F opening){
    F amount=ecology::canopy(g,opening);
    F accepted=lo(.858f,cover::recruitment(support,opening));
    return accepted*sq(.769f+.431f*amount);
}
inline F unionArea(F depth){
    F x=depth*.25f;
    F trans=1.f/(1.f+x*(1.f+x*(.5f+x*(1.f/6.f))));
    return 1.f-sq(sq(trans));
}
// Expectation of the projected area of independently accepted roots.
// The continuous distribution has atoms at 0 and 1 from woodlandAt's
// clipped smoothstep. Integrate both explicitly. Within the woody area
// use the size-biased mean patch density, E[m^2]/E[m], since a tree is
// more likely to have landed in a dense patch than in empty ground.
inline F projected(const ecology::Field& g,F area,F habitat,F section){
    F support=area+(1.f-area)*.31f;
    auto disc=[&](float opening){return acceptedSection(g,support,F(opening));};
    F count=.277f*disc(0.f)+.154f*disc(.045f)+.145f*disc(.243f)+.175f*disc(.556f)
           +.154f*disc(.899f)+.095f*disc(1.f);
    F depth=1.15f*section*count*habitat;
    // A broad crown extends over adjacent rock and grasses. Its
    // projection can cover more land than is occupied by the roots.
    return sat(area*(unionArea(depth)/support));
}
inline F conditioned(const ecology::Field& g,F area,F cover,F opening,F section,F latitude){
    // At a sparse margin, branches can arrive from outside the root
    // footprint. Vary only the still-open fraction around the mean
    // opening of the same six nodes as projected(). On woody ground
    // integrate the local overlapping root sections directly.
    F variation=cover+cover*(1.f-cover)*(opening-.372911f);
    // The local integral replaces a parent which already includes the
    // polar treeline. Apply the same collar as TreeRange::Tile::generate
    // to the accepted roots. Overhanging branches keep the parent term.
    F collar=smooth(biosphere::active.treeEnd,biosphere::active.treeBegin,absF(latitude));
    F local=unionArea(section*acceptedSection(g,area,opening)*collar);
    return mix(variation,local,area);
}
inline crownPopulation::Stand stand(const Column& c,V n,F h,bool regional=cover::active.regional(),bool grouped=cover::active.grouped()){
    F drought=biosphere::seasonal()?ecology::drought(c.guilds):climateDrought(c.air);
    auto o=crownPopulation::estimate(c.guilds,biosphere::latitude(n),h,drought,regional,grouped);
    if(any(c.bare>0.f)){const F twigs=c.bare*(c.guilds.deciduous+c.guilds.savanna)/hi(.001f,c.guilds.tree());o.pigment=mix(o.pigment,V(.360f,.330f,.295f),twigs);o.section=o.section*(1.f-.45f*twigs);}
    if(any(c.held>0.f))o.pigment=mix(o.pigment,c.snow,crownPopulation::LADEN*c.held);
    return o;
}
inline V floorPower(const Column& c){
    V loam=c.soil*c.soil,herb=c.herb*c.herb;
    return loam*c.soilCover+c.bedrock*c.bedrock*c.rock+herb*c.grass+c.snow*c.snow*c.frost
           +mix(mix(loam,herb,cover::undergrowth),c.snow*c.snow,c.white)*c.trees;
}
// Trodden or dug earth, as a root of reflectance like every colour here. The place's own soil sets the hue; its reflectance stays that
// of real earth: 5 to 13 % when wet, up to 30 % when dry, and no more colourful than earth is, unless the wild land here is as red.
inline V workedSoil(const Column& c){
    const V q=c.soil*c.soil,wild=floorPower(c);
    const F wet=1.f-sat(c.dry),y=hi(.0001f,.2126f*q.x+.7152f*q.y+.0722f*q.z);
    const F level=hi(.05f,lo(y*(1.f-.55f*wet),.30f-.17f*wet));
    const F red=smooth(1.3f,2.f,wild.x/hi(.0001f,wild.y));
    const F most=hi(q.x,hi(q.y,q.z)),least=lo(q.x,lo(q.y,q.z));
    const F cap=mix(F(.45f),hi(.45f,sat(1.f-wild.z/hi(.0001f,wild.x))),red);
    const F keep=lo(1.f,cap*y/hi(.000001f,(1.f-cap)*most-least+cap*y));
    const V grey(y,y,y);
    return rootPower((grey+(q-grey)*keep)*(level/y));
}
inline V reflectance(const Column& c){
    return rootPower(mix(floorPower(c),c.foliage*c.foliage,c.crowns));
}
struct BedWater { F dry,rain,water; };
template<bool defer=false,bool soilOnly=false>
Column sample(V n,const climate::Air& air,const ecology::Field& g,const province::Groundwater& b,
                     bool rebuild=false,const BedWater* bed=nullptr)
#ifdef PART_FRAME
{
    Column c{};
    c.air=air;c.guilds=g;c.elevation=b.elevation;
    // The latitude curve and lapse rate are the long-term terms of the
    // PVE forcing. Preserve chemical weathering and rain shadows even
    // where the live atmosphere happens to be clear.
    F latitude=biosphere::latitude(n);
    c.temperature=ecology::temperature(latitude,b.elevation)+2.7f*(b.rain-.5f);
    F young=smooth(.058f,.442f,b.relief);
    F flood=smooth(35.f,123.f,b.flux)*(1.f-.62f*young);
    F timber=sat(g.tree()),meadow=sat(g.shrubs());
    F reserve=ecology::reserve(g);
    F rain=biosphere::seasonal()?reserve:air.rain;
    c.moisture=sat(.241f*rain+.334f*b.rain+.573f*reserve+.165f*flood);
    c.dry=sat(.681f*ecology::drought(g)+.319f*smooth(.641f,.119f,c.moisture));
    F snowPack=smooth(3.83f,-4.25f,c.temperature);
    F deposit=hi(smooth(.74f,.91f,absF(latitude)),.26f+.74f*smooth(.122f,.473f,c.moisture));
    c.frost=snowPack*deposit;
    // The full model archives the actual seasonal root and melt budgets.
    // Preserve local channel flooding and rock exposure below its support.
    if(const auto* table=biosphere::active.regime){
        F stored,thirst,stress,ice;
        ecology::Stencil(n).channels(table,stored,thirst,stress,ice);
        c.moisture=sat(.31f*stored+.29f*(1.f-thirst)+.23f*b.rain+.23f*reserve+.17f*flood);
        c.dry=sat(.36f*c.dry+.32f*stress+.32f*thirst);
        // A brief annual cover contributes less than perennial snow. The
        // local lapse-rate gate still resolves high isolated ridgelines.
        F alpine=biosphere::active.header->model==7704?
            smooth(-7.f,-17.f,c.temperature):smooth(-3.5f,-11.f,c.temperature);
        c.frost=hi(alpine*deposit,ice*smooth(8.f,-2.f,c.temperature));
    }
    if(bed){
        // Rain is access to the local supply. Irrigation replaces only
        // the unmet part. The same chemistry below serves both soils.
        F local=c.moisture*sat(bed->rain);
        c.moisture=local+(1.f-local)*sat(bed->water);
        c.dry=bed->dry;
        c.frost=c.frost*sat(bed->rain);
    }
    const auto today=landplants::day(n);const F known=today.inside;      // here the pools are measured shares of ground
    if(any(known>0.f)){c.dry=mix(c.dry,hi(ecology::drought(g),1.f-today.green),known);today.dress(c);c.moisture=mix(c.moisture,reserve,known);}
    F open=1.f-c.frost;const F wood=landplants::rooted(timber);
    c.frost=mix(c.frost,today.white*(1.f-wood),known);      // trees stand in the snow, grass lies under it
    // The land available to woody roots is independent of the projected
    // area. Overhanging branches can shade an adjacent meadow.
    F habitat=smooth(1.f,20.f,b.elevation)*smooth(2600.f,1677.f,b.elevation)
             *smooth(biosphere::active.treeEnd,biosphere::active.treeBegin,absF(latitude));
    F seed=ecology::canopy(g,F(.437f));
    F occupied=habitat*(.013f+.845f*seed);
    F exposed=sat(.506f*young+.376f*smooth(1100.f,3040.f,b.elevation)-.283f*timber);
    c.trees=mix(open*sat(occupied*(1.f-.59f*exposed)),wood,known);
    F floor=hi(0.f,1.f-c.frost-c.trees);
    // Structural rock is the inherited exposed core of a young
    // fold. Slope transport removes soil on the remaining ground.
    // Estimate that additional area from 8.654 km geodesic patches
    // sampled on the same planet. The fitted response estimates
    // E[loss / (loss + regolith)] at 3.8 m footprint. No screen
    // direction, distance or local renderer state participates.
    F shoulder=smooth(170.f,680.f,b.elevation);
    F highland=smooth(940.f,3970.f,b.elevation);
    F divide=smooth(.1f,.77f,b.relief);
    F exposure=.0575f+.1049f*shoulder+.0033f*highland+.1316f*sat(2.f*b.relief)
              +.0077f*young+.1367f*divide-.0114f*c.moisture+.0276f*b.rain;
    F stripped=exposed+(1.f-exposed)*sat(exposure);
    c.rock=floor*stripped;
    F herb=mix(sat(meadow+.34f*timber+.206f*reserve),meadow,known);
    c.rock=lo(c.rock,floor*(1.f-meadow*known));c.grass=(floor-c.rock)*mix(herb,meadow*floor/hi(.001f,floor-c.rock),known);
    c.soilCover=hi(0.f,floor-c.rock-c.grass);
    c.cover=c.grass+c.trees;
    // Soil by its water, warmth and age. Linear reflectance, from the greyer half of real soils: the step to the screen adds a third to
    // every colour. Iron reddens old, warm land that is sometimes wet; young slopes stay grey; humus darkens what stays damp and cool; under rain forest the red clay shows through.
    F warmth=smooth(8.f,23.f,c.temperature),old=1.f-young;
    F iron=warmth*(.30f+.70f*old)*(.35f+.65f*smooth(.05f,.35f,c.moisture));
    V dust=mix(V(.300f,.262f,.208f),V(.290f,.226f,.164f),iron),brown=mix(V(.168f,.142f,.108f),V(.176f,.134f,.095f),iron);
    V humus=mix(V(.064f,.055f,.042f),V(.112f,.084f,.060f),iron);
    F parched=smooth(.45f,.90f,c.dry),damp=smooth(.30f,.70f,c.moisture)*(1.f-parched);
    c.soil=rootPower(mix(mix(brown,dust,parched),humus,damp));
    // Bare rock has the warm skin of its weathered minerals, wet or dry. Only a fresh break is grey, and young slopes break most.
    c.bedrock=rootPower(mix(V(.255f,.231f,.196f),mix(V(.304f,.235f,.164f),V(.289f,.212f,.139f),iron),.62f+.38f*hi(parched,old)));
    V herbs=V(.420f,.430f,.265f)*g.grass+V(.345f,.345f,.245f)*g.tundra+
            V(.405f,.380f,.275f)*g.scrub+V(.245f,.345f,.195f)*g.sedges;
    V litter=mix(V(.500f,.430f,.300f),V(.235f,.290f,.165f),c.moisture);
    c.herb=(herbs+litter*.072f)*(1.f/(.072f+meadow));
    // Productive woodland returns dark litter to the mineral floor.
    // The understorey retains chlorophyll where a humid rooting column
    // shelters it from the summer drought of an open grassland.
    F woodland=smooth(.049f,.428f,c.trees)*smooth(.755f,.107f,c.dry)*smooth(.196f,.505f,c.moisture);
    c.soil=c.soil*mix(V(1),V(.63f,.741f,.814f),woodland);
    c.herb=c.herb*mix(V(1),V(.640f,.780f,.760f),woodland);
    // Shaded woodland keeps its sheltered litter. Open living blades
    // and their projected material inherit one community response.
    if(rebuild||cover::active.heath())c.herb=heath::colony(g,latitude).apply(c.herb);
    if(any(known>0.f))c.herb=mix(c.herb,V(.500f,.455f,.365f),known*(1.f-today.green)*(g.grass+g.sedges+.6f*g.tundra)/hi(.001f,meadow));      // straw stands where grass sleeps
    // Snow is white. Only old coarse snow swallows a little red (Warren 1982).
    c.snow=mix(V(.752f,.761f,.775f),V(.956f,.959f,.963f),sat(.30f+.627f*deposit));
    if constexpr(!soilOnly)if(!defer||!cover::active.roots){
        F h=7790.f+c.elevation;
        auto forest=stand(c,n,h,rebuild||cover::active.regional(),rebuild||cover::active.grouped());
        c.foliage=forest.pigment;
        c.crowns=projected(g,c.trees,shelter(n,h),forest.section);
        c.albedo=reflectance(c);
    }
    return c;
}
#else
;
#endif
template<bool defer=false>
inline Column sample(V n,const climate::Air& air,const ecology::Field& guilds){
    return sample<defer>(n,air,guilds,province::district7302(n));
}
inline Column sample(V n){
    return sample(n,climate::sample(n),ecology::region(n));
}
inline Column substrate(V n){
    // Placement is shared with the collision server. It precedes the
    // reduction of the plants that were admitted on that substrate.
    return sample<false,true>(n,climate::sample(n),ecology::region(n),province::district7302(n),true);
}
inline V mirrored(V n,F altitude){
    auto supply=province::district7302(n);supply.elevation=altitude;
    F islet(0),coral(0),chill(0);
    if(isles::on()){const double zero[3]={0,0,0};F head(-4000.f);islet=isles::raise<false>(zero,n*1.e7f,F(8.f),head,nullptr,coral,nullptr,&chill);}
    if(any(islet>0.f)){      // as the ground itself is coloured in terrain.hpp
        const auto on=islet>0.f;supply.elevation=sel(on,hi(0.f,altitude)+17.f*isles::soil(altitude),supply.elevation);supply.rain=sel(on,F(.82f),supply.rain);supply.flux=sel(on,F(8.f),supply.flux);supply.relief=sel(on,F(.12f),supply.relief);
        const BedWater damp{F(.08f),F(1.f),F(.74f)};Column c=sample<false>(n,climate::sample(n),ecology::region(n),supply,true,&damp);
        const F lack=islet*smooth(3.f,12.f,altitude)*hi(0.f,.88f-c.trees-c.grass);c.grass=c.grass+lack;c.cover=c.trees+c.grass;c.rock=mix(c.rock,1.f-c.cover,islet);c.soilCover=hi(0.f,1.f-c.cover-c.frost-c.rock);
        c.herb=mix(c.herb,V(.400f,.405f,.245f),.88f*chill);c.foliage=mix(c.foliage,V(.270f,.310f,.180f),.88f*chill);      // the raw plant map paints cold land in autumn red; the ground gets the tussock tone below
        c.soil=mix(c.soil,V(.120f,.108f,.095f),.85f*chill);c.bedrock=mix(mix(c.bedrock,V(.190f,.178f,.162f),.92f*islet),V(.128f,.122f,.116f),.8f*chill);
        const V beach=mix(mix(c.soil,V(.60f,.50f,.36f),.85f*islet*(1.f-chill)),V(.905f,.862f,.775f),coral),green_=reflectance(c);
        return mix(mix(green_,c.bedrock,.72f*chill*smooth(70.f,12.f,altitude)),beach,smooth(2.6f,.9f,altitude));      // the foot of a cool island is mostly wall
    }
    const Column c=sample<false>(n,climate::sample(n),ecology::region(n),supply);
    // The foot of the shore is bare: pale on warm coasts, the soil of the place elsewhere.
    const V sand=warmcoast::on()?mix(c.soil,landsheet::coastSand(c.bedrock,F(0.f),F(0.f),F(0.f)),smooth(.27f,.17f,sq(biosphere::latitude(n)))):c.soil;
    return mix(c.albedo,sand,smooth(2.6f,.9f,altitude));
}
inline V illuminate(const Column& c,F diffuse,F direct,F visibility,F terminator){
    F irradiance=.039f+.143f*terminator+.837f*diffuse+.077f*direct*visibility;
    return c.albedo*irradiance;
}
} // namespace terrestrial
