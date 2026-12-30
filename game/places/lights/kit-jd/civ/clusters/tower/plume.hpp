#pragma once
// WHERE STEAM AND SMOKE COME OUT. A maker calls this on the spot where it builds the mouth; nothing is drawn here. The line goes to stderr like a `form` line:
//   plume KIND TRADE  mouth x y z  axis x y z  diameter  rise  depth
// Metres in the place's own axes. works/plumes.py turns the lines into records (works/PLUMES.md) and works/plumecheck.cpp tests them against the bodies that stand there.
#include "../../structure/bodies.hpp"
#include <cstdio>
#include <string>
#include <vector>
namespace civ::works {
struct Mouth {std::string kind,trade;P at,axis;double across,rise,depth;};
inline std::vector<Mouth>& said(){static std::vector<Mouth> all;return all;}      // everything told in this run, for the checker
// mouth, axis: in the builder's present frame (b.at, b.yaw). across: clear width of the mouth. rise: how high it climbs before it bends away. depth: optical depth straight across the mouth at full work.
inline void plume(const Kit& b,const char* kind,const char* trade,P mouth,double across,double rise,double depth,P axis={0,1,0}){
    const P p=b.at+b.turn(mouth),a=b.turn(axis).unit();std::fprintf(stderr,"plume %s %s %.3f %.3f %.3f %.5f %.5f %.5f %.3f %.1f %.3f\n",kind,trade,p.x,p.y,p.z,a.x,a.y,a.z,across,rise,depth);said().push_back({kind,trade,p,a,across,rise,depth});
}
}
