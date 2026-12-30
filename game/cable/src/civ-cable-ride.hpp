#pragma once
// THE RIDE: where the car is, how it is turned, and where the passenger's eye may be. Numbers only, no drawing; used by the game, by pictures and by tests.
// Timetable after civ/elevator/ride.mjs. It starts on the terminal's platform and ends in Cinder's arrival hall.
#include "civ/sea/trunk.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
namespace cable {
inline namespace v1 {
struct Stop {double t,h,v;};                                              // player's seconds, height over the sea, speed there; v<0: chosen so that the ride stays smooth
struct Timetable {
    std::vector<Stop> k;std::vector<double> v;double turn0=0,turn1=0;       // turn: while the car rolls over at the weightless point
    explicit Timetable(std::vector<Stop> keys,double a,double b):k(std::move(keys)),turn0(a),turn1(b){             // monotone cubic of Fritsch and Carlson: through every key, never backwards
        const int n=int(k.size());v.resize(size_t(n));const auto step=[&](int i){return k[size_t(i+1)].t-k[size_t(i)].t;};const auto rise=[&](int i){return (k[size_t(i+1)].h-k[size_t(i)].h)/step(i);};
        for(int i=0;i<n;++i){double q=k[size_t(i)].v;if(q<0){const double a_=2*step(i)+step(i-1),b_=step(i)+2*step(i-1),l=rise(i-1),r=rise(i);q=l*r>0?(a_+b_)/(a_/l+b_/r):0;}
            if(i)q=std::min(q,3*rise(i-1));if(i+1<n)q=std::min(q,3*rise(i));v[size_t(i)]=q;}
    }
    double end()const{return k.back().t;}
    double height(double t)const{
        size_t i=0;while(i+2<k.size()&&t>=k[i+1].t)++i;const double s=k[i+1].t-k[i].t,u=std::clamp((t-k[i].t)/s,0.,1.);
        return k[i].h+(k[i+1].h-k[i].h)*u*u*(3-2*u)+s*(v[i]*u*(1-u)*(1-u)-v[i+1]*u*u*(1-u));
    }
    double roll(double t)const{const double q=std::clamp((t-turn0)/(turn1-turn0),0.,1.);return M_PI*q*q*q*(q*(6*q-15)+10);}
};
inline double lastStop(){return civ::trunk::Shape{}.top-civ::trunk::hall;}
inline const Timetable& fullRide(){static const Timetable t{{{0,12e3,0},{6,12.03e3,-1},{12,12.35e3,-1},{24,14.3e3,-1},{42,25e3,-1},{62,90e3,-1},{84,420e3,-1},{104,1000e3,5200},{136,3600e3,-1},{166,7900e3,-1},{180,8790e3,-1},{188,8842e3,-1},{192,8845.7e3,-1},{196,8846e3,0},{224,8846e3,0},{228,8846.3e3,-1},{232,8850e3,-1},{240,8902e3,-1},{256,9500e3,-1},{272,9860e3,-1},{284,lastStop()-6e3,-1},{291,lastStop()-250,-1},{296,lastStop(),0}},200,220};return t;}
// From one stop to the next so that the speed never jumps: the distance from each stop grows and shrinks by the same share per second, very slowly right beside it.
inline void glide(std::vector<Stop>& k,double h1,double rate=.65,double first=5){
    const double t0=k.back().t,h0=k.back().h,D=h1-h0;const auto off=[&](double t){return first*(std::exp(rate*t)-1-rate*t);};double T=std::log(D/2/first)/rate;for(int i=0;i<40;++i)T-=(off(T)-D/2)/(first*rate*(std::exp(rate*T)-1));
    const int n=int(std::ceil(T));for(int i=1;i<=n;++i)k.push_back({t0+T*i/n,h0+off(T*i/n),-1});for(int i=n-1;i>0;--i)k.push_back({t0+2*T-T*i/n,h1-off(T*i/n),-1});k.push_back({t0+2*T,h1,0});
}
inline const Timetable& shortRide(){static const Timetable t=[]{std::vector<Stop> k{{0,12e3,0}};glide(k,civ::trunk::Shape{}.ring);const double a=k.back().t;k.push_back({a+8,k.back().h,0});glide(k,lastStop());return Timetable(k,a+.5,a+7.5);}();return t;}
struct V3 {double x,y,z;V3 operator+(V3 b)const{return {x+b.x,y+b.y,z+b.z};}V3 operator*(double k)const{return {x*k,y*k,z*k};}double dot(V3 b)const{return x*b.x+y*b.y+z*b.z;}};
// The car in the elevator's axes (x east at the foot, y height over the sea, z north). It rolls over about the axis that points away from the trunk, so its arms stay on the rails.
struct Placed {V3 at,side,up,out;V3 world(V3 p)const{return at+side*p.x+up*p.y+out*p.z;}V3 turn(V3 d)const{return side*d.x+up*d.y+out*d.z;}};
inline Placed placed(int lane,double h,double roll){
    const auto s=civ::trunk::car(lane,false,h);const double a=civ::trunk::laneAngle(lane),c=std::cos(roll),q=std::sin(roll);const V3 side{std::sin(a),0,-std::cos(a)},up{0,1,0};                    // side x up = out: right-handed (it was mirrored until 22 December, 19:00)
    return {{s.x,h,s.z},side*c+up*q,up*c+side*-q,{std::cos(a),0,std::sin(a)}};
}
// The door: one pane of the window wall, half a pane beside the middle, away from the trunk. Eye points outside, on the sill and inside, in the car's axes.
inline std::array<V3,3> door(int panes=26){const double a=M_PI/panes,s=std::sin(a),c=std::cos(a);return {{{23.5*s,1.62,23.5*c},{20.6*s,1.62,20.6*c},{17.8*s,1.62,17.8*c}}};}
// The passenger. Whatever the keys do, the eye stays in the room: between the bar and the handrail, at a height one can stand or sit at.
struct Passenger {
    double x=0,z=17.2,eye=1.62;                                            // in the car's axes, metres
    double yaw=0,pitch=0;                                                  // radians; yaw 0 looks away from the trunk, positive towards x
    bool own=false;double handed=0;                                          // own: the player has taken over; handed: seconds since then
    static constexpr double inner=8.6,outer=19.1;
    void walk(double dx,double dz){own=true;x+=dx;z+=dz;keep();}
    void look(double dyaw,double dpitch){own=true;yaw+=dyaw;pitch=std::clamp(pitch+dpitch,-1.5,1.5);}
    void keep(){if(!std::isfinite(x+z+eye+yaw+pitch))*this=Passenger{};double r=std::hypot(x,z);if(r<1e-6)x=0,z=inner,r=inner;const double q=std::clamp(r,inner,outer)/r;x*=q;z*=q;eye=std::clamp(eye,1.05,1.85);}
    V3 at()const{return {x,eye,z};}
    V3 ahead()const{return {std::sin(yaw)*std::cos(pitch),std::sin(pitch),std::cos(yaw)*std::cos(pitch)};}
};
// The film's own camera: a slow walk through the room with the best view of each moment. The player may take over at any time; then it only stops, it never pulls back.
struct Cue {double t,angle,r,eye,yaw,pitch;};                              // t: share of the ride; angle: place in the room, from outwards towards x
inline Passenger film(const Timetable& q,double t){
    static constexpr std::array<Cue,9> c{{{0,2.5,15,1.62,2.75,.10},{.05,2.2,17.6,1.62,2.35,.25},{.12,1.1,18.6,1.62,.9,-.12},{.22,.5,18.9,1.62,.30,-.24},{.34,-.2,18.9,1.50,-.10,-.26},{.55,-.9,18.4,1.62,-1.3,.45},{.64,-.5,18.6,1.62,-.7,.08},{.78,-.2,18.9,1.62,-.2,-.18},{1,.4,18.9,1.62,.45,-.20}}};
    const double s=std::clamp(t/q.end(),0.,1.);size_t i=0;while(i+2<c.size()&&s>=c[i+1].t)++i;const double u=std::clamp((s-c[i].t)/(c[i+1].t-c[i].t),0.,1.),w=u*u*u*(u*(6*u-15)+10);const auto mix=[&](double a,double b){return a+(b-a)*w;};
    const double a=mix(c[i].angle,c[i+1].angle),r=mix(c[i].r,c[i+1].r);Passenger p;p.x=r*std::sin(a);p.z=r*std::cos(a);p.eye=mix(c[i].eye,c[i+1].eye);p.yaw=mix(c[i].yaw,c[i+1].yaw);p.pitch=mix(c[i].pitch,c[i+1].pitch);p.keep();return p;
}
}
}
