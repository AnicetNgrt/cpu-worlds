#pragma once
#include "city-route.hpp"
#include "city-clearance.hpp"
#include <algorithm>
#include <cmath>

namespace peri::metropolis::civil {
struct Bridge {
    double y0,y1,low;
    int count;
};
inline Bridge elevation(const plan::Span& q,int id,int index){
    double ramp=.055*q.distance;
    double a=q.a.y+6.6,b=q.b.y+6.6;
    a=std::max(a,b-ramp);b=std::max(b,a-ramp);
    double low=std::min(q.a.y,q.b.y)-23.;
    if(id){
        const auto& g=plan::crossings[index];
        if(g.from!=q.a.deck||g.to!=q.b.deck)throw std::runtime_error("Run the bridge survey");
        a+=g.lift*.1;b+=g.lift*.1;low=.1*g.floor-3.5;
    }
    return {a,b,low,std::max(1,int(std::ceil(q.distance/(id?82.:111.))))};
}

}
// Link geometry, timing and vehicle envelopes shared by the operating
// model and scene. All measurements in SI. Avoid integer-frame phase.
namespace peri::metropolis::metro {
using plan::Point;
constexpr int city(int body){return body==2?5:4;}
constexpr double speed=19.5;
constexpr double acceleration=1.18, jerk=.92;
constexpr double walk=1.48;
constexpr double portal=8.2, lateral=1.52;
constexpr double width=2.28, height=2.79;
// Along a footbridge the lane coordinate in a traffic stamp is the
// developed distance from the quay. Route it through two offset sets
// of opaque lift returns. No line through an outside opening reaches an
// arriving or departing cabin. Even the shortest surveyed span has
// room for both landings.
struct Passageway {
    static constexpr double pitch=.918,swing=.562;
    static constexpr double start=.65,run=3.67,lip=start+2*run,free=10.;
    struct Sample {double z,slope;};
    static Sample at(double s,double line){
        if(s>=free)return {std::copysign(.57+.976*(std::abs(line)-.5),line),0.};
        if(s<=start)return {pitch*line-swing,0.};
        double from=pitch*line-swing,delta=2.*swing,span=run;
        if(s>=lip){
            delta=std::copysign(.57+.976*(std::abs(line)-.5),line)-from;
            s-=lip;span=free-lip;
        }else if(s>start+run){
            from+=delta;delta=-delta;s-=start+run;
        }else s-=start;
        double u=s/span;
        return {from+delta*u*u*(3.-2.*u),delta*(6.*u*(1.-u))/span};
    }
};
struct State {double s,v,a;};

// Symmetric jerk-limited acceleration ramps with optional cruise. Each
// stop has exactly zero speed and acceleration. The acceleration ramps
// also meet the length constraint on a very short crossing.
struct Motion {
    double length,h,b,v,a,cruise,total;
    explicit Motion(double distance):length(std::max(distance,1.e-6)){
        h=std::min(acceleration/jerk,std::cbrt(length/(2*jerk)));
        a=h*jerk;
        v=std::min(speed,.5*a*(std::sqrt(h*h+4*length/a)-h));
        b=std::max(0.,v/a-h);
        v=a*(b+h);
        cruise=std::max(0.,length/v-(b+2*h));
        total=2*(b+2*h)+cruise;
    }
    State at(double time)const{
        if(time<=0)return {0.,0.,0.};
        if(time>=total)return {length,0.,0.};
        const bool brake=time>.5*total;
        double t=brake?total-time:time;
        State q;
        if(t<h){
            q={jerk*t*t*t/6,.5*jerk*t*t,jerk*t};
        }else if(t<h+b){
            const double x=t-h;
            q={a*(h*h/6+.5*h*x+.5*x*x),a*(.5*h+x),a};
        }else if(t<2*h+b){
            const double s=2*h+b-t;
            q={v*(.5*(2*h+b)-s)+jerk*s*s*s/6,v-.5*jerk*s*s,jerk*s};
        }else q={v*(t-h-.5*b),v,0.};
        return brake?State{length-q.s,q.v,-q.a}:q;
    }
};

struct Link {
    Point start,axis;
    double span,run,grade,bottom,vehicle,stopAt,stopSeconds;
    int a,b,id,places;
    bool rail;
    Motion motion;
    Link(const plan::Span& route,int body,int key):
      start(route.a.p),axis((route.b.p-route.a.p)*(1./route.distance)),
      span(route.distance),run(0),grade(0),bottom(0),
      vehicle(span>=370?21.6:span>=170?15.6:10.8),
      stopAt(portal+.5*vehicle),stopSeconds(span>=370?13:10),
      a(route.a.deck),b(route.b.deck),id(key),places(span>=370?96:span>=170?66:42),
      rail(route.lane&&span>=73.),motion(1.){
        auto h=civil::elevation(route,body,key);
        grade=(h.y1-h.y0)/span;
        bottom=h.y0;
        run=std::hypot(span,h.y1-h.y0);
        motion=Motion(run-2.*stopAt);
    }
    double length()const{return motion.length;}
    double walkSeconds()const{return run/walk;}
    double trip()const{return motion.total+stopSeconds;}
    double cost()const{return rail?motion.total+.5*trip()+6.:walkSeconds();}
    int end(int direction)const{return direction? a:b;}
    double project(double distance)const{return distance*(span/run);}
    double base(double s)const{return bottom+grade*s;}
};

// Two vehicles running on physically separate guideways. Each is
// bidirectional. The offset is half a round trip, so a car arrives at
// each end once per one-way run plus dwell.
inline double fadeDoor(double elapsed,double dwell){
    double t=std::clamp(std::min(elapsed,dwell-elapsed)/1.2,0.,1.);
    return t*t*(3.-2.*t);
}
}
