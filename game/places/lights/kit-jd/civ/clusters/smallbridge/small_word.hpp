#pragma once
// small_word.hpp: the place word for one small bridge.   bridge ax ay az bx by bz width form year below above seed footA footB
// a, b: middle of the street at both ends, x, height, z north, in the place's metres (same as `block`). form -1: the maker chooses; 0 stone, 1 timber, 2 iron, 3 rope, 4 shops; 20, 30..: stone with two, three.. arches (lines.py chooses). below, above: free height at the middle.
// In civ-city.cpp, in the loop over the extra file before the line that says "unknown word":
//   if(k=="bridge"){double w[14];for(double& q:w)if(std::fscanf(g,"%lf",&q)!=1)stop("bad line bridge");civ::placeBridge(kit,all,w,middle);continue;}      // a buffer of its own: the engine's v holds 12 numbers only
// middle: plan place of the place's origin in the kit's axes, {3500,0,-2300} for city-7; it only chooses stone and age of the houses.
#include "small.hpp"
#include "../tower/cooling.hpp"
#include <cstdio>
namespace civ {
inline void placeBridge(HouseKit& kit,Build& all,const double* v,P middle={3500,0,-2300}){
    SmallBridge q;
    q.a={v[0],v[1],v[2]};
    q.b={v[3],v[4],v[5]};
    q.zero=middle;
    q.width=v[6];
    q.slopedCap=v[7]>=0&&int(v[7])/800&1;                           // 800 more: one sloping cap on the parapet
    const int code=int(v[7])%100,more=v[7]<0?0:int(v[7])/100;        // 100 more: the stair stands at the high bank; 200 more: on open piers, a lane runs below
    q.stairHigh=more&1;
    q.stairOpen=more&2;
    q.cart=more&4;                                                  // 400 more: for carts, no step, wheel guards
    q.form=v[7]<0?-1:code%10;                                       // 30: three stone arches; 11: timber with a roof
    q.roof=code==11;
    q.arches=code<20?1:code/10;
    q.year=int(v[8]);
    q.below=v[9];
    q.above=v[10];
    q.seed=unsigned(v[11]);
    q.footA=v[12];
    q.footB=v[13];
    const std::vector<Copy> made=smallBridge(kit,q);
    if(made.empty()){std::fprintf(stderr,"PERI_CIV: no small bridge at %.0f %.0f: %s\n",v[0],v[2],q.fault.c_str());return;}
    static const char* name[5]={"stone","timber","iron","rope","shops"};
    std::fprintf(stderr,"PERI_CIV: small bridge %u at %.0f %.0f: %s, %.0f m\n",q.seed,v[0],v[2],name[q.form],worksure::hypot(v[3]-v[0],v[5]-v[2]));
    all.copies.insert(all.copies.end(),made.begin(),made.end());
}
// tower x y z angle seed: the cooling tower, ground at x y z (its plinth stands cooling::Base above it) (z north); angle: where its pump house looks, 0 = east, pi/2 = north
inline void placeTower(HouseKit& kit,Build& all,const double* v){
    for(Copy c:coolingTower(kit,unsigned(v[4]))){
        c.at={v[0],v[1]+cooling::Base,v[2]};
        c.u={worksure::cos(v[3]),0,worksure::sin(v[3])};
        c.w=c.u.cross(c.v);
        all.copies.push_back(c);
    }
}
}
