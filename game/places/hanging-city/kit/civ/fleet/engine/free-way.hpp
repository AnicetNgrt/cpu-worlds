#pragma once
// FREE WAY. Somebody who walks ("walker") goes up and down a strip of 14 m ahead of his mark. Whoever places him asks here first whether there is room (rule of aa4e's hanging city):
// a level floor under every metre, at most 15 cm up or down, and nothing in the way at .45 m and 1.25 m, over the whole width he needs. If not, 14 other directions, small turns first,
// then back, then to the sides. Nowhere room: he stands there instead ("stander").
// reach(from,along,far): how far a ray gets in the place, at most far; from and along are P (x, y, z doubles) in the place's metres, along of length 1. It must be safe to call from several threads.
#include <cmath>
namespace civ::life {
struct FreeWay {bool free=false;double turn=0;};      // turn: added to the direction he was given, about up
template<class P,class Reach> bool wayFree(const Reach& reach,P at,P up,P ahead,double way=14){
    const P side{up.y*ahead.z-up.z*ahead.y,up.z*ahead.x-up.x*ahead.z,up.x*ahead.y-up.y*ahead.x};const auto go=[](P a,P d,double s){return P{a.x+d.x*s,a.y+d.y*s,a.z+d.z*s};};const P down{-up.x,-up.y,-up.z};
    for(double x:{0.,-.65,.65})for(double y:{.45,1.25})if(reach(go(go(at,side,x),up,y),ahead,way+.5)<way+.45)return false;
    for(double x:{0.,-.5,.5})for(int i=int(way);i>=0;--i){const double g=reach(go(go(go(at,side,x),ahead,i),up,.6),down,1.5);if(g<.45||g>.75)return false;}
    return true;}
template<class P,class Reach> FreeWay freeWay(const Reach& reach,P at,P up,P ahead,double way=14){
    static constexpr double to[15]={0,.1,-.1,.22,-.22,.4,-.4,3.1416,3.04,-3.04,2.9,-2.9,1.57,-1.57,2.4};const P side{up.y*ahead.z-up.z*ahead.y,up.z*ahead.x-up.x*ahead.z,up.x*ahead.y-up.y*ahead.x};
    for(double a:to){const double c=std::cos(a),s=std::sin(a);if(wayFree(reach,at,up,P{ahead.x*c+side.x*s,ahead.y*c+side.y*s,ahead.z*c+side.z*s},way))return {true,a};}
    return {};}
}
