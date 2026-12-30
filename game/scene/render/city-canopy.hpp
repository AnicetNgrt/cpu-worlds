#pragma once
#include "city-energy.hpp"
#include "spindle-state.hpp"
#include "civ-old.hpp"

namespace peri::metropolis::conurbation {
inline const Directory& coastalDirectory(){
    auto k=spindle::up;
    static const Directory catalog(0,civic::haven::up,{k.x,k.y,k.z});
    return catalog;
}
// Tile anchors are a maximum of 121 m from their roots. One sparse
// planetary lookup suffices for all 256 candidate columns in a tile.
inline const Town* forestDistrict(const double* anchor){
    static const bool enabled=[](){
        auto p="1";
        return p&&p[0]=='1'&&!p[1]&&(policy()&2);
    }();
    if(!enabled)return nullptr;
    auto& d=coastalDirectory();
    auto& grid=d.shell;
    auto& layer=grid.layer[0];
    Pt n=colonies::basis(anchor).unit();
    unsigned link=unsigned(grid.lookup[layer.first+Shell::index(n,layer.n)]);
    for(;link;link=grid.item[link].next){
        auto& town=d.towns[grid.item[link].site];
        if(civold_ground::cleared(0,town.up,town.power.extent))continue;      // civ: the old town is not made here (PERI_CIV_CLEARS), so its clearing grows over
        double reach=(town.power.extent+196.)/d.radius;
        Pt v=town.up-n;
        if(v.dp(v)<=reach*reach)return &town;
    }
    return nullptr;
}
inline bool reclaimed(const Town& t,const double* radial,double elevation){
    auto p=colonies::basis(radial)*(t.radius+elevation);
    return t.power.occupied({p.dp(t.east),p.dp(t.south)});
}
}
