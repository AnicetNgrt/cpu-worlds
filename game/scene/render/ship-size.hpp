#pragma once
#include "screen-size.hpp"
// PERI_BY_PIXEL, part "ships": another player's ship by its size in the picture, never by a distance. Larger than about a pixel: the hull itself.
// Smaller: a point with the light the whole hull sends to us, spread over the pixels it touches, so it neither ends nor flickers.
namespace peri::ships {
inline bool byPixel(){static const bool on=screen::by("ships");return on;}
constexpr double hull=shipSize*1.e6;                               // metres, the ship's own radius
// Pixels of radius: up to `from` the ship's own small picture (ship-points.hpp), from `full` the hull ray by ray, between them the one goes over into the other.
constexpr double from=36.,full=48.;
// Is its place known well enough? The gateway sends an offset from the eye (bit 30), or a rounded place; that one counts only as long as the rounding stays under half a pixel.
inline bool placed(const Camera& c,const Ship& s,double away){
    if(s.id&0x40000000u)return true;
    const double size=std::max({std::abs(c.pos.x),std::abs(c.pos.y),std::abs(c.pos.z),std::abs(s.pos.x),std::abs(s.pos.y),std::abs(s.pos.z)});
    return size*1.e6*1.2e-7<.5*screen::metres(c,away);
}
inline bool onFoot(const Ship& s){return (s.id&0x10000000u)!=0;}
inline thread_local bool portrait=false;                    // while a ship's own small picture is drawn, its hull is always there
// The hull, or a person on foot (a metre round, from half a pixel).
inline bool drawn(const Camera& c,const Ship& s,double away){
    return onFoot(s)?screen::radius(c,1.,away)>.25:portrait||(screen::radius(c,hull,away)>from&&placed(c,s,away));
}
}
