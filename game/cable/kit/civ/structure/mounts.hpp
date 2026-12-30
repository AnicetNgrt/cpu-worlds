#pragma once
// Named places on a house where closer detail, water and plants attach. Written by the same lines that build the wall
// (houses.hpp), so they follow every width, height and setback. They change no form and use no random number.
// Frame: `at` lies ON the surface, `n` points out of it, `u` runs along it; all in the axes of the part that holds the list.
#include "steps.hpp"
namespace civ {
enum Place {
    BayAt,      // one bay: at = middle of its lower edge on the outer face, wide x high, what = Houses2::Hole
    Band,       // edge of a floor slab, 26 cm high, 5 cm before the wall: the horizontal joint of every storey
    Ledge,      // its upper side, 5 cm deep: water, dust and moss stay here
    Seam,       // upright joint between two bays; high = its length
    Foot,       // where wall meets ground: splash zone
    Sill,       // bottom of an opening, deep = depth of the reveal
    Head,       // top of an opening, seen from below: drip edge
    Drip,       // rain streak from a sill's end down to the next ledge: at -> to
    Crown,      // top of the parapet, for a coping
    Eave,       // edge of the roof slab, all four sides
    GutterAt,   // where the roof's gutter hangs; it falls toward the Pipe
    Pipe,       // downpipe, piece by piece from the roof to the ground: at -> to, `deep` = free distance to keep from the wall
    DoorAt,     // clear opening of a door: at = middle of its threshold, wide x high; what = kind of door
    StepAt,     // step before a door, upper side
    Awning,     // front edge of an awning; what 0 cloth, 1 plate
    Pocket,     // planting place: at = middle of the soil's surface, wide x deep, high = depth of soil
    RailAt,     // rail or low wall round a balcony or terrace: at = middle of its upper edge on the outer side, n outwards, high = height above the floor
    PotAt,      // spot on a floor where nothing else of the kit stands: middle, wide x deep, high = free height above it
    CourtAt,    // open ground of a court: middle, wide x deep, high = height of the wall towards the neighbour or the lane. Furniture may stand on part of it (free)
    HookAt,     // closed wall between two bays, above the windows of an upper storey: for a hook with a wire across the lane. wide x high is free wall
    Places};
inline const char* placeName(int k){static const char* n[Places]={"bay","band","ledge","seam","foot","sill","head","drip","crown","eave","gutter","pipe","door","step","awning","pocket","rail","pot","court","hook"};return n[k];}
struct Mount {int kind=0;P at,u{1,0,0},n{0,0,-1},to;double wide=0,high=0,deep=0;int mat=0,what=0,storey=0;double free=1;};   // mat: before the copy's dress; free: share of it nothing stands before (0..1)
inline bool hasSurface(int k){return k!=BayAt&&k!=DoorAt&&k!=Awning;}
inline bool isPath(int k){return k==Drip||k==Pipe;}
inline Mount through(const Copy& c,Mount m){                       // from a part's axes into those of the body it stands in
    const auto p=[&](P q){return c.at+c.u*(q.x*c.sx)+c.v*(q.y*c.sy)+c.w*(q.z*c.sz);};const P u=c.u*(m.u.x*c.sx)+c.v*(m.u.y*c.sy)+c.w*(m.u.z*c.sz),n=(c.u*(m.n.x/c.sx)+c.v*(m.n.y/c.sy)+c.w*(m.n.z/c.sz)).unit();
    const bool flat=std::abs(m.n.y)>.7;m.wide*=u.size();m.high*=c.sy;m.deep*=flat?c.sz:1;m.at=p(m.at);m.to=p(m.to);m.u=u.unit();m.n=n;if(c.dress)m.mat=dressed(c.dress,m.mat);return m;
}
// How a place meets the finished body: share of samples free, share covered, share in the air (a fault).
struct Seat {double free=0,covered=0,air=0;};
inline Seat seat(const Forest& f,int part,const Mount& m){
    Seat s;const int n=7;for(int i=0;i<n;++i){const double t=(i+.5)/n;P p=isPath(m.kind)?m.at+(m.to-m.at)*t:m.kind==Seam?m.at+P{0,1,0}*(m.high*(t-.5)*.96):m.at+m.u*(m.wide*(t-.5)*.96);if(m.kind==Seam||m.kind==Pipe)p.x+=.02;      // beside the crack between two touching pieces, not along it
        Found h;h.t=1.;const bool hit=f.trace(part,p+m.n*.3,m.n*-1.,1e-6,h);(hit&&std::abs(h.t-.3)<.025?s.free:hit&&h.t<.3?s.covered:s.air)+=1./n;}return s;
}
}
