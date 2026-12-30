#pragma once
// For the exposure of closed places: is the camera inside the ring's hall, and how much of what lies outside reaches it from a direction.
// Frame as everywhere in civ-cable.hpp: metres, x side, y height over the foot, z pole. Nobody calls these yet; no pixel depends on them.
namespace cable {
inline namespace v1 {
// UNDER A DECK. A large plate overhead closes a place as walls do: at noon its streets see neither sun nor open sky, and the eye settles on the lamps. The free part of the sky out here is black, so it does not keep a place open: 0 where nine tenths of the upper sky are free, 1 from four tenths down; whether the sun reaches it is asked below.
static double underDeck(const double eye[3]){
    if(!Wheel::decks_()||eye[1]<1e3)return 0;const double r=std::hypot(eye[0],eye[2]);if(r>6e4)return 0;tree();if(deckPlans().empty())return 0;static const Record rec;if(r<radius(rec,eye[1]))return 0;      // in the trunk itself: the caller looks 1 km further in and must not end up there
    const double t=std::clamp((.9-Overhead::get().sky(eye[1],r))/.5,0.,1.);return t*t*(3-2*t);
}
// Which share of the light outside comes in from a direction. Above: what the plates leave free, and what falls in there is as bright as the sun that reaches the place; the sky out here is black. Below: the plate one stands on hides the planet.
double trunkSun(const double eye[3],const double sun[3]);
static double deckReach(const double eye[3],const double dir[3],const double sun[3]){
    const P3 d=P3{dir[0],dir[1],dir[2]}.unit(),s=P3{sun[0],sun[1],sun[2]}.unit();const auto& o=Overhead::get();
    if(d.y>=0){      // the trunk shades too: asked once for a place and a sun, the caller comes with a thousand directions
        struct Asked {double q[6]={0,0,0,0,0,0};double open=-1;};static thread_local Asked last;const double q[6]={eye[0],eye[1],eye[2],s.x,s.y,s.z};
        if(last.open<0||!std::equal(q,q+6,last.q)){std::copy(q,q+6,last.q);last.open=std::min(o.sun(eye[0],eye[1],eye[2],s.x,s.y,s.z),trunkSun(eye,sun));}
        return last.open>0?last.open*o.sun(eye[0],eye[1],eye[2],d.x,d.y,d.z):0;}
    double free_=1;for(const auto& q:o.plate){const double down=eye[1]+5-q[0];if(down<0)break;const double t=down/std::max(1e-3,-d.y),x=std::hypot(eye[0]+d.x*t,eye[2]+d.z*t);free_=std::min(free_,std::clamp((x-q[1])/60+.5,0.,1.));}return free_;
}
// Is it day outside a place under a deck, 0..1? Then its shade is still far too bright for stars, however far the eye opens. 0 where no plate is overhead.
double deckDay(const double eye[3],const double sun[3]){const double k=underDeck(eye);if(k<=0)return 0;const P3 s=P3{sun[0],sun[1],sun[2]}.unit();const double t=std::clamp((s.y+Overhead::dip(eye[1])+.03)/.09,0.,1.);return k*t*t*(3-2*t);}
// 1 in the closed hall, 0 outside, smooth over the glass roof (120 m), the side walls (40 m) and the bulkheads at the open segments (60 m).
static double hallInside(const double eye[3]){
    const Wheel* w=wheelBuilt();if(!w||!Wheel::bulk())return 0;const double R=w->rec.R,r0=R-w->rec.wall-420,Z=w->rec.wide/2,y=eye[1]-wheelOf().mid,r=std::hypot(eye[0],eye[2]);
    if(r<r0-60||r>R+5||std::abs(y)>Z+40)return 0;const int a=w->segmentAt(eye[0],eye[2]);if(!Wheel::hasLand(w->kindOf[size_t(a)]))return 0;
    const auto up=[](double x,double lo,double hi){const double t=std::clamp((x-lo)/(hi-lo),0.,1.);return t*t*(3-2*t);};
    double in=up(r,r0-60,r0+60)*up(Z+40-std::abs(y),0,40);const double at=std::atan2(eye[2],eye[0]);
    for(int e:{0,1}){const int next=(a+(e?1:-1)+w->segments)%w->segments;if(!Wheel::hasLand(w->kindOf[size_t(next)]))in*=up(std::abs(std::remainder(at-2*M_PI*(a+e)/w->segments,2*M_PI))*R,0,60);}return in;
}
double ringInside(const double eye[3]){const double in=hallInside(eye);return in>0?in:underDeck(eye);}
double trunkSun(const double eye[3],const double sun[3]);
// Share 0..1 of the light from outside that arrives at the camera from this direction. sun: the first sun's direction in the same frame; it sets how far the blinds are closed. One shadow ray against the ring's real body.
// Through the roof or a bulkhead's window: .84 of open glass (ribs and pane), .05 of that with the blinds shut. Outside the ring: what the trunk and its decks leave free.
double ringReach(const double eye[3],const double dir[3],const double sun[3]){
    const double in=hallInside(eye);if(in<=0)return underDeck(eye)>0?deckReach(eye,dir,sun):trunkSun(eye,dir);const Wheel& w=*wheelBuilt();const P o{eye[0],eye[1]-wheelOf().mid,eye[2]};const P d=P{dir[0],dir[1],dir[2]}.unit();
    civ::Forest::foot()=0;const bool stopped=w.shut(3,false,o,d,.03,2600)||w.shut(5,true,o,d,2000,9.2e4);const double glass=.84*(.05+.95*ringDay(P3{sun[0],sun[1],sun[2]}.unit()));return 1+in*((stopped?0.:glass)-1);
}
// Share 0..1 of a sun that the elevator leaves for a camera here: 0 in the shadow of the trunk or of a deck, soft over some 300 m, so that a walk out of the shadow opens the picture slowly. Same frame as above.
double trunkSun(const double eye[3],const double sun[3]){if(eye[1]<1e3||std::hypot(eye[0],eye[2])>6e4)return 1;const P3 o{eye[0],eye[1],eye[2]},d=P3{sun[0],sun[1],sun[2]}.unit();return std::clamp(tree().open(o,d,300),0.,1.);}
}
}
