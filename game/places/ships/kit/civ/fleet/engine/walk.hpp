#pragma once
// WALK. A way from standing to standing: start, even walk, stop, a last closing step. Every step has ONE place on the ground, worked out from the whole
// way, so a planted foot cannot slide at any speed; the body follows the road and the feet follow the places. Nothing is remembered from picture to
// picture: any worker gets the same from (length, speed, time). Needs only people.hpp.
#include "people.hpp"
namespace civ::life {
// Length of a cycle for this body: short legs take short, quick steps. At 1.72 m the engine's own rule.
inline double stride(double speed,double size){return size*cycle(float(speed/size));}
inline double sizeOf(const Who& w){return std::clamp(double(w.tall*w.leg_())/1.72,.35,1.15);}
// Shorter steps up and down hill: a full step at 8 % stretches the rear leg to its limit and the hips jump when it lets go.
inline double sizeOf(const Who& w,double slope){return sizeOf(w)*std::max(.6,1-2.*std::abs(slope));}
struct Way {
    double length=0,top=0,ramp=.8,flat=0,first=.6,rate=1,g1=0,g2=0,last=0,size=1,tab[65]={0};      // first: gait at which one foot lifts; g1, g2: gait at the end of the start and of the even part; last: when the body stands
    // size: sizeOf(who). length in metres; speed: of the even part, m/s; ramp: seconds to get there and to stop again. A short way is walked more slowly.
    Way(double metres,double speed,double seconds=.8,double size_=1):length(std::max(0.,metres)),top(speed),ramp(seconds),size(size_){if(length<top*ramp)top=length/ramp;flat=top>0?length/top-ramp:0;if(length<=0){last=0;g1=g2=first;return;}
        for(int i=0;i<64;++i){double a=0;for(int j=0;j<4;++j){const double v=top*rise((i+(j+.5)/4)/64);a+=v/(stride(v,size)*(SHORT+(1-SHORT)*v/top));}tab[i+1]=tab[i]+a/4*ramp/64;}
        const double even=flat*top/stride(top,size),raw=2*tab[64]+even;rate=std::max(1.,std::round(2*raw))*.5/raw;g1=first+rate*tab[64];g2=g1+rate*even;last=2*ramp+flat;}      // whole half cycles: the way ends with one foot down, the other about to lift
#ifndef WALK_SHORT
#define WALK_SHORT .4
#endif
    static constexpr double SHORT=WALK_SHORT;                                            // first and last steps are shorter and quicker: share of the full step at a standstill
    static double rise(double x){x=x<0?0:x>1?1:x;return x*x*(3-2*x);}
    static double sum(double x){x=x<0?0:x>1?1:x;return x*x*x*(1-.5*x);}                    // of rise()
    double part(double x)const{x=(x<0?0:x>1?1:x)*64;const int i=std::min(63,int(x));return tab[i]+(tab[i+1]-tab[i])*(x-i);}
    double end()const{return last>0?last+.45:0;}                                                    // seconds until both feet stand
    double speed(double t)const{return top*(t<ramp?rise(t/ramp):t<ramp+flat?1:rise((last-t)/ramp));}
    double road(double t)const{return last<=0?0:t<ramp?top*ramp*sum(t/ramp):t<ramp+flat?top*(ramp*.5+t-ramp):length-top*ramp*sum((last-t)/ramp);}
    double gait(double t)const{if(last<=0)return first;if(t<ramp)return first+rate*part(t/ramp);if(t<ramp+flat)return g1+(g2-g1)*(t-ramp)/std::max(1e-9,flat);const double g3=g2+rate*tab[64];return t<last?g3-rate*part((last-t)/ramp):g3+.4*rise((t-last)/.45);}
    double stop()const{return last<=0?first:g2+rate*tab[64];}
    // Metres at a gait: where the body is then. Before the start 0, after the stop the whole length.
    double at(double g)const{if(g<=first||last<=0)return 0;if(g>=stop())return length;if(g>g1&&g<g2)return road(ramp+flat*(g-g1)/(g2-g1));double a=g<=g1?0:ramp+flat,b=g<=g1?ramp:last;for(int i=0;i<44;++i){const double m=.5*(a+b);(gait(m)<g?a:b)=m;}return road(.5*(a+b));}
    double place(int foot,double n)const{const double down=n-(foot?.5:0.);return down<=first?0:at(down+.268);}      // where step n of this foot stands; those already down at the start stand under the body
    // How far ahead of the body this foot touches down next, and with how much of its full heel strike.
    double lead(int i,double g,float* big)const{const double n=std::floor(g+(i?.5:0.));const double next=place(i,n+1);*big=ease(0,.45f*float(size),float(next-place(i,n)));return next-at(n+1-(i?.5:0.));}
    struct Foot {float ahead,up,heel;};
    Foot foot(int i,double g,float H)const{const double q=g+(i?.5:0.),n=std::floor(q);const float t=float(q-n),sw=sat((t-.6f)/.4f),k=H/1.81f,lift=same::sin(sw*3.14159265f);const double here=place(i,n),next=place(i,n+1),was=t<.3f?place(i,n-1):here;
        const float step=float(t<.3f?here-was:next-here),big=ease(0,.45f*float(size),step);Foot f;f.ahead=float(here+(next-here)*ease(.07f,.93f,sw)-at(g));f.up=.080f*lift*lift*k*big;
        f.heel=big*(t>.6f?.53f-.751f*ease(.14f,.946f,sw):-.221f*(1-ease(0,.087f,t))+.53f*ease(.413f,.600f,t));return f;}
};
// The hips rest on the feet that stand. The foot behind rolls up over its toes as far as it must; one in the air is lifted, it never pulls the body down.
// t: where each foot is in its cycle (from .6 on in the air). land, toe: where and how it will touch down: the hips sink towards that in good time.
inline void carry(const Who& w,Stance& s,const float (&t)[2],const V (&land)[2],const float (&toe)[2],float set=0){if(set>0)s.hips.y=set;const float H=w.tall,l=.481f*H*w.leg_()*.985f;const Frame p=Person::frame(s.hips,s.yaw,s.tilt,s.roll*.6f);V h[2];for(int i=0;i<2;++i)h[i]=p.turn({(i?-1.f:1.f)*.050f*H*mix(.95f,1.1f,(w.shape+1)/2),-.022f*H,0});
    const auto over=[&](int i){V a;Person::sole(s,i,H,a);return len(a-(s.hips+h[i]))-l;};
    for(int i=0;i<2;++i)if(t[i]>.3f&&t[i]<.8f&&s.foot[i].x*same::sin(s.yaw)+s.foot[i].z*same::cos(s.yaw)>0&&over(i)>0){const float flat=std::max(0.f,s.heel[i]);float a=flat,b=1.05f;for(int n=0;n<14;++n){s.heel[i]=.5f*(a+b);(over(i)>0?a:b)=s.heel[i];}s.heel[i]=b;}
    float low=s.hips.y;if(set<=0)for(int i=0;i<2;++i){V a;Person::sole(s,i,H,a);const float sw=sat((t[i]-.6f)/.4f),far=l+.7f*H*sw*sw,x=s.hips.x+h[i].x-a.x,z=s.hips.z+h[i].z-a.z;low=smin(low,a.y+std::sqrt(std::max(.01f,far*far-x*x-z*z))-h[i].y,.022f*H);if(t[i]>.6f){Stance e=s;e.foot[i]=land[i];e.heel[i]=toe[i];Person::sole(e,i,H,a);const float X=s.hips.x+h[i].x-a.x,Z=s.hips.z+h[i].z-a.z;low=smin(low,a.y+std::sqrt(std::max(.01f,l*l-X*X-Z*Z))-h[i].y+.07f*H*(1-sw)*(1-sw),.022f*H);}}s.hips.y=low;
    for(int i=0;i<2;++i)if(t[i]>.6f&&over(i)>0){const float y=s.foot[i].y;float a=0,b=.30f*H;for(int n=0;n<14;++n){const float m=.5f*(a+b);s.foot[i].y=y+m;(over(i)>0?a:b)=m;}s.foot[i].y=y+b;}}
// The person at this moment of its way, in its own frame: move it by way.road(time) along its own ahead.
// The body is heavy: its height is the mean over a tenth of a second round this moment (worked out from the way, not remembered), then the feet are fitted to it.
// slope: metres up per metre ahead; the frame then rises with way.road().
inline Stance stepping(const Who& w,const Way& way,double time,V look={0,1.45f,-4},bool rough=false,float slope=0){
    const double t=std::clamp(time,0.,way.end()),g=way.gait(t);const float H=w.tall,k=H/1.72f,v=float(way.speed(t)),go=ease(0,.41f,v),old=ease(62,84,w.age);Stance s=walking(w,{0,0,0},0,float(g-std::floor(g)),v,look);const Turn q({0,0,0},0);float late[2],turn[2],toe[2],raw[2];V land[2];
    for(int i=0;i<2;++i){const float e=i?-1.f:1.f;const Way::Foot f=way.foot(i,g,H);s.foot[i]=q(e*mix(.062f,.046f,go)*k,f.up+slope*f.ahead,f.ahead);s.heel[i]=raw[i]=f.heel;turn[i]=turnOf(float(g-std::floor(g))+(i?.5f:0.f));late[i]=way.foot(i,g-.035,H).ahead;float big;const double lead=way.lead(i,g,&big);land[i]=q(e*mix(.062f,.046f,go)*k,slope*float(lead),float(lead));toe[i]=-.221f*big;}
    s.hips.y=Person::hips(w)-.004f*H-.012f*go*k*(1+same::cos(2*6.2831853f*float(g-std::floor(g))-.63f))*.5f;s.twist=.24f*std::clamp((late[0]-late[1])/.6f,-1.f,1.f);
    for(int i=0;i<2;++i){const float e=i?-1.f:1.f,sw=(late[1-i]-late[i])*.36f*(1-.35f*old);s.hand[i]=rest(q(e*(.215f-.05f*std::max(0.f,sw))*k,s.hips.y-.050f*H+.42f*sw*sw+.10f*std::max(0.f,sw),.03f+sw),q.dir(-e*.10f,-1,.18f+1.1f*sw),q.dir(-e,0,-.2f),.42f);s.hand[i].pole=q.dir(e*.28f,-.1f,-1);}
    carry(w,s,turn,land,toe);if(rough)return s;const Stance a=s;float high=0;for(int j=-3;j<=3;++j){static constexpr float part[4]={20/64.f,15/64.f,6/64.f,1/64.f};high+=part[std::abs(j)]*(j?stepping(w,way,time+j*.022,look,true,slope).hips.y:a.hips.y);}s=living(a,w,time);const float still=(1-ease(0,.41f,v))*(1-ease(.15f,.38f,len(a.foot[0]-a.foot[1])));s.hips=a.hips+(s.hips-a.hips)*still;s.roll=mix(a.roll,s.roll,still);for(int i=0;i<2;++i)s.foot[i]=a.foot[i],s.heel[i]=raw[i];carry(w,s,turn,land,toe,high+s.hips.y-a.hips.y);return s;}
}
