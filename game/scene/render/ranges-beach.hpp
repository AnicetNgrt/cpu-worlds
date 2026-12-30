#pragma once
// Included by terrain.hpp in namespace peri::geo before turf.hpp. Shores of land cut by ice (PERI_RANGES, kind 2). The planet's beaches are warm
// quartz up to eight metres above the sea, piled up by ocean swell. Between islands and in fjords waves stay low, so the strand is narrow, and its
// sand is the grey granite the ice ground down. 0 everywhere on older land.
namespace newland {
// 1 on the banks of a brook, 0 from some forty metres on.
inline F alongside(F cover,F margin){return smooth(.0f,.06f,cover)*smooth(42.f,14.f,margin);}
// From warm quartz to granite sand, on square roots of reflectance.
inline V granitic(V sand,F in){return sand*mix(V(1.f),V(.93f,1.10f,1.42f),in);}
// The far canopy of a cold land: the same number of trees, every one a conifer, as stands.hpp plants them (ranges-trees.hpp). Used by the canopy near
// the single trees (terrain.hpp, seed-dispersal.hpp) and, through ranges-rock.hpp, by the colour and cover of a wood seen from orbit.
inline void conifers(crownPopulation::Mixture& m,V n){if(!conifersOnly()||shelter.lands.empty())return;const F c=iced(n);if(any(c>0.f))crownPopulation::evergreen(m,c);}
// Where the wood stands: in groups with clearings between them; on a slope only in the tracks water has cut and on ledges. The same number for the
// single tree (stands.hpp, frame of the tree, p=0) and for the wood seen from afar (ranges-rock.hpp). Read on the map: on a wall a track runs down.
// It thins out with height; level: metres over the sea.
inline F wooded(F v,F slope,F level,F water){
    const F up=smooth(180.f,820.f,level+160.f*v);
    // Closed woods with a clear edge, open ground between them. A brook draws its own wood along with it; steep ground only keeps what has a hold.
    return (.03f+.97f*smooth(-.05f,.12f,v+.34f*water-.20f*smooth(.30f,.75f,slope)-.20f*up))*(1.f-.93f*up);
}
inline F grove(const Frame& f,V p,F slope,F footprint,F level,F water){
    auto band=[&](int k,uint32_t salt){return brook::cell(f,k,p,salt)*smooth(.9f,.25f,footprint/float(wavelength[k]));};
    const F v=.55f*band(7,0x6a3f15b9u)+.55f*band(8,0x2c7d91e3u)+.26f*band(9,0x5be0a617u);
    return wooded(v,slope,level,water);
}
// Steep ground is not bare everywhere: here and there soil has stayed in a niche, on a ledge or in a gully, and a group of trees holds on in it. They
// show how high a wall is. The same number for the single tree, for the earth under it and for the wood on a wall seen from afar.
inline F niched(F broad,F fine,F footprint){return .60f*broad+.62f*fine*smooth(27.f,7.f,footprint)-.10f;}
// A283 soil-depth.hpp covered(), pocket() and plants(). A tread stores a
// triangular wedge at repose. Its projection along the mean wall gives
// (1 + S*rest)/(1 + S*S), leaving the riser bare. Slopes are tangents.
inline F tread(F slope,float rest){
    return lo(1.f,(1.f+slope*rest)/(1.f+sq(slope)));
}
inline F rootingSpace(F slope){
    // Dry establishment between storms, with the solver's fallback
    // step height and root requirement where there is no bed log.
    constexpr float step=.30f,need=.07f,rest=.7002f;
    const F depth=(.5f*step*rest)/(hi(rest,slope)*sqrtF(1.f+sq(slope)));
    return tread(slope,rest)*sat(depth*(1.f/need));
}
inline F clinging(F niche,F slope,F level){
    return .95f*smooth(.10f,.22f,niche)*smooth(.58f,.80f,slope)*rootingSpace(slope)*(1.f-.85f*smooth(300.f,950.f,level));
}
constexpr uint32_t NICHE=0x41e7c2a9u;
// The same lattice as brook::cell, from the position alone. The frame of a tree (Frame::init<true>, nursery::Roots::restore) carries only heights and
// slopes of its layers, no phase and no salt: read from there, the number was whatever lay in memory, and every player had other trees.
inline float lattice(int k,const double* dir,uint32_t salt){
    const auto& b=basis[k];const double l=std::sqrt(dir[0]*dir[0]+dir[1]*dir[1]+dir[2]*dir[2]),r=planets[0][0]*1.e6/(l*wavelength[k]);
    Stratum s{};uint32_t hash=uint32_t(int(planets[0][3])+k*231)*0x29184e6du+salt;
    auto phase=[&](int a,uint32_t pitch){const double q=(dir[0]*b[a]+dir[1]*b[a+1]+dir[2]*b[a+2])*r,i=std::floor(q);hash+=uint32_t(int64_t(i))*pitch;return float(q-i);};
    s.phaseX=phase(0,uint32_t(pitchX));s.phaseY=phase(3,uint32_t(pitchY));s.phaseZ=phase(6,uint32_t(pitchZ));s.salt=int32_t(hash);
    return sample<false,true>(s,V(0.f),F(0.f)).h.v[0];
}
inline float grove(const Frame& site,const double* dir){
    const float in=within(dir);if(in<=0.f)return 1.f;
    const float slope=canyonstrata::ground(dir).slope;
    return 1.f-in+in*wooded(F(.55f*lattice(7,dir,0x6a3f15b9u)+.55f*lattice(8,dir,0x2c7d91e3u)+.26f*lattice(9,dir,0x5be0a617u)),F(slope),F(float(site.scalarHeight*1.e6-7790.)),
                            alongside(F(float(site.riverCover)),F(float(site.riverMargin)))).v[0];
}
// Where a tree may root: the rule for solved land (canyon-strata.hpp), and the niches of a wall cut by ice.
inline float stand(const Frame& site,const double* dir){
    const float hold=canyonstrata::trees(site,dir),in=within(dir);
    if(in<=0.f)return hold;
    return std::max(hold*grove(site,dir),in*clinging(niched(F(lattice(8,dir,NICHE+1u)),F(lattice(9,dir,NICHE)),F(0.f)),F(canyonstrata::ground(dir).slope),F(float(site.scalarHeight*1.e6-7790.))).v[0]);
}
// The most stand() can give there, from the position alone.
inline float mostly(const double* dir){
    const float slope=canyonstrata::ground(dir).slope,hold=canyonstrata::ramp((.86f-slope)/.30f),in=within(dir);
    if(in<=0.f||hold>=1.f||slope<=.58f)return hold;
    return std::max(hold,in*clinging(niched(F(lattice(8,dir,NICHE+1u)),F(lattice(9,dir,NICHE)),F(0.f)),F(slope),F(-1.e5f)).v[0]);
}
// Water beside new land lies in the shade of its walls. The fine map of shadows (umbra.hpp) is read only where the bed is near or over the sea, because
// the old ocean has nothing beside it that could shade it; there the coarse horizon of the eye draws the edge in steps. Inside a new land the
// water reads the fine map too, at its own height and not at the height of the bed under it.
inline F shaded(V n,F raised,Intersection& receiver){
    F in(0.f);
    for(const auto& l:shelter.lands){
        const auto& q=*l.q;
        F up=n.x*float(q.c[0])+n.y*float(q.c[1])+n.z*float(q.c[2]);
        F u=(n.x*float(q.e[0])+n.y*float(q.e[1])+n.z*float(q.e[2]))*float(1e7/q.half),v=(n.x*float(q.f[0])+n.y*float(q.f[1])+n.z*float(q.f[2]))*float(1e7/q.half);
        in=hi(in,mask(smooth(1.f,.9f,hi(absF(u),absF(v))),up>0.f));
    }
    if(any(in>0.f))receiver.field.bed=receiver.field.bed+mask(hi(0.f,raised),in>0.f);
    return in;
}
}
