#pragma once
// Places of Vesper and Glacia as copies of the kit: the engine's `piece NAME x y z spin size seed` line calls civ::pieces().
// Every maker is make(record, seed): the record is a text file measured on the real ground by civ/rock/site.mjs, never drawn by hand.
#include "house_at.hpp"
#include "civ/rock/ground.hpp"
#include "civ/rock/lavabridge.hpp"
#include "civ/rock/rockisland.hpp"
#include "civ/rock/leecliff.hpp"
#include "civ/rock/bow.hpp"
#include "civ/rock/ashquarry.hpp"
#include "civ/rock/watchers.hpp"
#include "civ/rock/glasstube.hpp"
#include "civ/rock/sledgetown.hpp"
#include "civ/rock/sulphur.hpp"
#include "civ/rock/crevasse.hpp"
namespace civ {
inline std::vector<Copy> pieces(HouseKit& kit,const std::string& name,P at,double spin,double size,unsigned seed){
    std::vector<Copy> r;(void)size;
    if(name=="lavabridge")r=rock::LavaBridge(kit,rock::Record::open(),seed).copies();
    else if(name=="rockisland")r=rock::RockIsland(kit,rock::Record::open(),seed).copies();
    else if(name=="leecliff")r=rock::LeeCliff(kit,rock::Record::open(),seed).copies();
    else if(name=="ashquarry")r=rock::AshQuarry(kit,rock::Record::open(),seed).copies();
    else if(name=="watchers")r=rock::Watchers(kit,rock::Record::open(),seed).copies();
    else if(name=="glasstube")r=rock::GlassTube(kit,rock::Record::open(),seed).copies();
    else if(name=="sledgetown")r=rock::SledgeTown(kit,rock::Record::open(),seed).copies();
    else if(name=="bowcity")r=rock::BowCity(kit,rock::Record::open(),seed).copies();
    else if(name=="sulphur")r=rock::Sulphur(kit,rock::Record::open(),seed).copies();
    else if(name=="crevasse")r=rock::Crevasse(kit,rock::Record::open(),seed).copies();
    const double c=std::cos(spin),s=std::sin(spin);const auto turn=[&](P q){return P{c*q.x+s*q.z,q.y,c*q.z-s*q.x};};
    for(Copy& q:r){q.at=at+turn(q.at);q.u=turn(q.u);q.v=turn(q.v);q.w=turn(q.w);}return r;
}
}
