#pragma once
// The elevator's bundle: ONE width and ONE set of strands from the sea to the moon, for the terminal (sea), the elevator (cable) and the hanging capital (moon), so that no seam shows.
// First written by the agent "sea" (a3e6b03d989e68968), completed by "cable" (aa8e7ecf0909ee1cf), who keeps it. Take it over unchanged; wishes to "cable".
// No dice in here: everybody gets the same strands from the same numbers. Metres; h: height over the sea; angle from east (x) to north (z); the anchor's axis is the middle.
// Strands run straight up without any twist: the same angle at every height.
#include <algorithm>
#include <cmath>
namespace civ::trunk {
struct Shape {                                                     // one planet's elevator; these are Pelagos and Cinder
    double cruise=900,mantle=1500,mantleOver=900e3,foot=500,footOver=40e3;
    double top=9942102.08;                                         // ground at the anchor on Cinder: 7,666.25 m above radius 1,420,000 m
    double knot=260e3,part=1060,partOver=60e3;                     // so far above that ground the strands part for the islands; there the ring is 1,940 m
    double ring=8846e3,open=9500,openOver=34e3;                    // the weightless point: strands open round the ring city's still core
};
// How thick the bundle is as a rope. Strands take their thickness from this.
inline double rope(double h,const Shape& s={}){return s.cruise+s.mantle*std::exp(-h/s.mantleOver)+s.foot*std::exp(-h/s.footOver);}
// How far out it reaches. Below 100 km exactly the same as rope().
inline double width(double h,const Shape& s={}){const double d=(h-s.ring)/s.openOver,e=std::max(0.,s.top-s.knot-h);return rope(h,s)+s.part*std::exp(-e/s.partOver)+s.open*std::exp(-d*d);}
struct Ring {int n;double ring,thick,turn;};                       // strands in the ring; radius of the ring and of one strand in widths; first strand's angle in steps
inline constexpr Ring rings[4]={{1,0,.42,0},{7,.62,.125,.21},{13,.84,.085,.32},{9,.99,.05,0}};      // least gap between two strands .011 widths
struct Strand {double x,z,r;};
// No two strands are equally thick: 62 to 100 % of the ring's measure. The gaps only grow by it.
inline double stout(int ring,int k){const double q=k*.6180339887+ring*.37;return ring?.62+.38*(q-std::floor(q)):1;}
inline Strand strand(int ring,int k,double h,const Shape& s={}){const Ring& q=rings[ring];const double w=width(h,s),a=2*M_PI*(k+q.turn)/q.n;return {w*q.ring*std::cos(a),w*q.ring*std::sin(a),rope(h,s)*q.thick*stout(ring,k)};}
// Six lanes for cars, each in the middle of a gap between two strands of the outer ring and just outside it: two cars side by side, up and down.
// Keep a tube of radius laneClear free round every point of car(): nothing of the terminal, blossom or islands may stand in it.
inline constexpr int lanes=6;inline constexpr double laneOut=80,laneHalf=70,laneClear=60;
inline double laneAngle(int lane){constexpr int gap[lanes]={0,1,3,4,6,7};return 2*M_PI*(gap[lane]+.5+rings[3].turn)/rings[3].n;}
// Distance of a lane from the axis. Under the knot it moves inwards within `inward` metres, then follows the core down to the arrival hall, 15.5 km over Cinder's ground.
inline constexpr double inward=60e3,hall=15.5e3;
inline double laneOff(double h,const Shape& s={}){const double q=std::clamp((h-(s.top-s.knot))/inward,0.,1.),u=q*q*(3-2*q);return laneOut+width(h,s)*(1-u)+rings[0].thick*rope(h,s)*u;}
inline Strand car(int lane,bool down,double h,const Shape& s={}){const double a=laneAngle(lane),r=laneOff(h,s),e=down?-laneHalf:laneHalf;return {r*std::cos(a)-e*std::sin(a),r*std::sin(a)+e*std::cos(a),laneClear};}
}
