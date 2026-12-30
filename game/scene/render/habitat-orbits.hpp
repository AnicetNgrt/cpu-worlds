#pragma once
#include "retirement.hpp"
#include "ephemeris.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

// Metres in the body-centred, rotating source chart. This header has no
// geometry, camera or SIMD dependencies. See server/habitat-fleet.mjs.
// Evaluating a pose directly from the shared epoch makes it independent
// of dispatch order, connection age, history and the number of cameras.
namespace peri::fleet {
using ephemeris::Vector;
using ephemeris::Frame;
constexpr int worlds=5,ships=5;
constexpr double tau=ephemeris::tau;
constexpr double radius[]={1.e7,1.6e7,1420000.,1.4e7,1.1e7};
constexpr double gm[]={ephemeris::tideA,1.145e15,ephemeris::tideB,11.35*1.4e7*1.4e7,8.18*1.1e7*1.1e7};
constexpr double low[]={434000.,354000.,127000.,367000.,418000.};
constexpr double interval[]={158000.,49000.,65000.,151000.,178000.};
constexpr double lengths[]={2112.,1584.,1248.,1800.,1440.};
constexpr double flagship[]={1010000.,1520000.,185000.,1330000.,1100000.};
inline bool enabled(){
    return retirement::active().armada;
}
struct Track {
    double radius,rate,node,half,rotation;
    Vector spin,first,across,pole;
    int style,key,ordinal;
    struct Capital {
        double half,scale,beam,phase,c,s,y,z,orbit;
        static Capital build(double r,int style,int key,double major){
            constexpr double lengths[]={72000.,52500.,64000.,58000.,76500.};
            const double h=major?major:lengths[style]+(key%7-3)*1650.,u=.001*h;
            const double reach=h+13500.;
            const double a=major?std::asin(reach/r):reach/r,c=std::cos(a),s=std::sin(a);
            return {h,u,u*(.89+.033*(key%8)),a,c,s,major?-reach*s:r*(c-1.),major?-reach*c:-r*s,major?r*c:r};
        }
    } city;
};
// The lifting line stands on the common equator of Pelagos and Cinder, so
// every inclined orbit crosses its meridian. Hold each convoy on the nearest
// repeating ground track and phase it so the line stays midway between two
// equator crossings forever. Mirrors berth() in server/habitat-fleet.mjs.
struct Berth {double rate,node;};
inline Berth berth(int world,Vector spin,Vector first,double rate,double node){
    if(world!=0&&world!=2)return {rate,node};
    const double rotation=ephemeris::table[world].spin;
    // Within 5% of the free rate, take the track with the fewest crossings.
    int a=0,b=0,gates=1000;
    for(int n=1;n<25;n++){
        const int m=int(std::round(n*rotation/rate)),g=(n-m)%2?2*n:n;
        if(m>0&&g<gates&&std::abs(m*rate/(n*rotation)-1.)<=.05){a=m;b=n;gates=g;}
    }
    const Vector axis=ephemeris::lunar*(world?-1.:1.);
    const double gap=tau/gates;
    const double lead=std::atan2(spin.dot(first.cross(axis)),first.dot(axis));
    const double turn=(lead-node*a/b)/gap-.5;
    return {rotation*b/a,node+(turn-std::floor(turn))*gap*b/a};
}
inline const Track& track(int i,int j){
    static const auto list=[](){
        std::array<Track,worlds*ships> data{};
        for(int w=0;w<worlds;w++)for(int k=0;k<ships;k++){
            const double major=k==4?flagship[w]:0.;
            const double r=radius[w]+low[w]+interval[w]*k+.42*major;
            const auto spin=ephemeris::table[w].axis.unit();
            const auto a=ephemeris::rotate(spin,.37+1.702*k+.414*w).forward(spin.cross({0,0,1}).unit());
            // Retrograde local orbits on the tidally locked moon.
            // Aurelia's highest arc remains inside the inner ring edge.
            const double tilt=w==2?3.04-.074*k:.106+.217*k+.016*w;
            const auto polar=ephemeris::rotate(a,tilt).forward(spin);
            const int type=(w+2*k)%ships,key=(7*w+13*k+23)%29;
            const auto city=Track::Capital::build(r,type,key,major);
            const double orbit=city.orbit;
            const auto path=berth(w,spin,a,std::sqrt(gm[w]/(orbit*orbit*orbit)),.543*w+1.223*k+.313);
            data[w*ships+k]={r,path.rate,path.node,
                lengths[type]+35.*((key%5)-2),ephemeris::table[w].spin,spin,a,polar.cross(a),polar,type,key,w*ships+k,
                city};
        }
        return data;
    }();
    return list[i*ships+j];
}
struct Pose {
    Vector center;
    Frame local;
    double angle;
};
inline Pose at(const Track& track,double t){
    const double seconds=t*ephemeris::fast;
    const auto turn=ephemeris::rotate(track.spin,-std::fmod(track.rotation*seconds,tau));
    const double a=track.node+std::fmod(track.rate*seconds,tau);
    const auto n=turn.forward(track.first*std::cos(a)+track.across*std::sin(a));
    const auto pole=turn.forward(track.pole);
    return {n*track.radius,{pole,n,pole.cross(n)},a};
}
// Small, bounded relative ellipses about the larger hull in a rotating
// orbital frame. The first three vessels are 118 m tenders. Piloted
// launches transit short protected lanes on either side of the lock.
inline Vector escort(const Track& q,const Pose& p,int k){
    const double a=p.angle+q.key*.217+k*2.33;
    if(k==2)return {809.*std::cos(a),412.*std::sin(a),q.half+4040.+824.*std::cos(a)};
    const double side=k?1.:-1.;
    return {side*656.*std::sin(a),352.*std::cos(a),side*(q.half+1830.)-704.*std::sin(a)};
}
struct Rotation {double u,rise,home,bow;};
inline Rotation rotation(const Track& q,double t,int k){
    const double phase=(t+q.key*13.9+k*87.)/297.;
    const double d=phase-std::round(phase),clock=std::abs(d);
    auto latch=[](double a){
        const double f=std::clamp(a,0.,1.);
        return f*f*(3.-2.*f);
    };
    const double travel=std::clamp((clock-.069)/.37,0.,1.);
    const double u=.5-.5*std::cos(.5*tau*travel);
    return {u,std::copysign(30.8*u*(1.-u),d),latch((.064-clock)/.022),latch((clock-.447)/.018)};
}
inline Vector launch(const Track& q,double t,int k){
    const auto trip=rotation(q,t,k);
    return {(k?-1.:1.)*(203.+171.*trip.u),14.6+trip.rise,q.half*.44+trip.u*q.half*.238};
}
// Body chart direction of a single-axis collector. Tilt is determined
// by one ephemeris for all observers, including during eclipses.
inline Vector collector(const Track& q,const Pose& pose,double t){
    const auto source=ephemeris::sample(q.ordinal/ships,t).key;
    const auto sun=pose.local.inverse(source);
    const double m=std::hypot(sun.x,sun.z);
    return m>1.e-10?Vector{sun.x/m,0.,sun.z/m}:Vector{1.,0.,0.};
}
struct Passage {double position,latch,feed;};
inline Passage passage(const Track& q,double t,int i){
    const double cycle=382.+((q.key+3*i)%9)*17.;
    const double phase=(t+q.key*16.1+i*51.7)/cycle;
    const double elapsed=std::abs(phase-std::round(phase));
    const double travel=std::clamp((elapsed-.039)/.421,0.,1.);
    const double grip=std::clamp((.034-elapsed)/.012,0.,1.);
    const double fill=std::clamp((elapsed-.464)/.014,0.,1.);
    return {.5-.5*std::cos(.5*tau*travel),grip*grip*(3.-2.*grip),fill*fill*(3.-2.*fill)};
}
// In the axial frame of the lead vessel. See habitat-keels.mjs.
// The radial correction is several kilometres over a lunar baseline.
inline Vector shuttle(const Track& q,double t,int i){
    const auto& b=q.city;
    const double sign=i%2?1.:-1.,row=(i>>1)-1.5;
    const double u=passage(q,t,i).position;
    const double z=b.half+187.,y=row*188.+1.8;
    const double y1=b.y+b.c*y+b.s*z,z1=b.z-b.s*y+b.c*z;
    return {sign*(491.+1720.*u),y1+(row*317.-1480.-y1)*u,z1+(-q.half-1720.-z1)*u};
}
}
