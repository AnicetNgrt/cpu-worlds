#pragma once
// Lamps that come on one after another at dusk, each slowly, within half a minute: with one second a few near lamps raised a picture by 15 % in half a second, with six by 7 % (measured; risefit.py). PERI_CIV_LAMPDUSK=1; without it every lamp is as before.
// The list of lamps never changes for it: each lamp carries a rank, and how far it has come up follows in every picture from the height of the suns. So nothing is sorted anew and nothing jumps.
// The rank travels in the length of the lamp's aim (1: leave it alone; 2..3: rank 0..1; 4: burns all day in the open; 5..6: in a room, rank 0..1, never dimmed by daylight), so the interface between city and renderer stays the same.
// By day a lamp in the open whose light would be lost in daylight counts nothing and gets no shadow ray.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
namespace civcity::dusk {
inline bool wanted(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_LAMPDUSK");return q&&*q=='1';}();return on;}
inline double degrees(double height){return std::asin(std::clamp(height,-1.,1.))*57.29577951308232;}
constexpr double from=12,to=-6,slow=32/4.;                          // the suns sink about half a degree a second: the first lamp starts at 12 degrees, the last is whole at -6, 36 s; one lamp takes 32 s, so the last starts 4 s after the first. slow: the one over the other
// How low the suns are, in degrees of the higher one; the second counts 1.7 degrees higher than it stands, as in the old rule (.05 and .02)
inline double low(double main,double second){return std::max(degrees(main),degrees(second)+1.72);}
inline bool dark(double main,double second){return wanted()?low(main,second)<from:main<.05&&second<.02;}
// Lux on open level ground under a clear sky, usual tables: 0.01 at -12 degrees, 3.4 at -6, 600 at the horizon, 5000 at 5, 45000 at 30, 100000 overhead. The second sun taken as half as strong (ASSUMED).
inline double lux(double height){
    static const double at[8]={-12,-6,-3,0,5,10,30,90},value[8]={.01,3.4,50,600,5000,11000,45000,100000};const double a=degrees(height);if(a<=at[0])return value[0];
    int i=0;while(i<6&&a>at[i+1])++i;const double k=std::min(1.,(a-at[i])/(at[i+1]-at[i]));return std::exp(std::log(value[i])*(1-k)+std::log(value[i+1])*k);}
inline double smooth(double t){t=std::clamp(t,0.,1.);return t*t*(3-2*t);}
struct Now {double turn=2,day=0,hour=21;};                                   // turn: 0 before the first lamp, 1 when the last one is whole; day: lux
inline Now now(double main,double second){return {(from-low(main,second))/(from-to),lux(main)+.5*lux(second)};}
inline double rise(double rank,const Now& n){const double a=smooth((n.turn*(1+slow)-rank)/slow);return a<=0?0:a>=1?1:(std::exp(a)-1)/1.718281828459045;}      // gently at first: the picture is dark then and every bit counts more
// a: length of the aim; power: 1 = 250 lux at 1 m. Lost: under .02 of a shaded place's daylight (a tenth of the open sky's) at 1 m; whole from .08 on.
// The lamps that go out in the night: 8 x step + the length as above, step 1..512 between 19:00 and 6:30; inside a step the rank decides, so no two streets go out together. A local hour is about half a minute of play: FADE is a second and a half.
constexpr double FIRST=19,STEP=11.5/512,FADE=.05;
inline double plain(double a){return a<8?a:a-8*std::floor(a/8);}
inline double late(double hour){return hour<12?hour+24:hour;}
inline double left(double a,const Now& n){if(a<8)return 1;const double h=late(n.hour),r=plain(a),off=FIRST+(std::floor(a/8)-1+(r-std::floor(r)))*STEP;return std::min(smooth((h-12)/FADE),1-smooth((h-off)/FADE));}
inline double until(double a){const double r=plain(a);return a<8?1e9:FIRST+(std::floor(a/8)-1+(r-std::floor(r)))*STEP;}
inline Now at(Now n,double hour){n.hour=hour;return n;}
inline double coded(double a,double off){return a+8*std::clamp(1+std::floor((off-FIRST)/STEP),1.,512.);}
inline double gain(double a,double power,const Now& n){if(a>=8)return left(a,n)*gain(plain(a),power,n);if(a<1.5)return 1;if(a>4.5)return rise(a-5,n);const double w=smooth((power*250/std::max(1e-9,.1*n.day)-.02)/.06);return a>3.5?w:w*rise(a-2,n);}
// The time of the picture, set by whoever makes it ready. All cameras of one command share it.
struct Shared {std::atomic<double> turn{2},day{0},hour{21};void set(const Now& n){turn=n.turn;day=n.day;if(hour.load(std::memory_order_relaxed)!=n.hour)hour=n.hour;}Now get()const{return {turn.load(std::memory_order_relaxed),day.load(std::memory_order_relaxed),hour.load(std::memory_order_relaxed)};}};
inline Shared& shared(){static Shared s;return s;}
template<class L> double length(const L& l){return std::sqrt(double(l.aim[0])*l.aim[0]+double(l.aim[1])*l.aim[1]+double(l.aim[2])*l.aim[2]);}
template<class L> void mark(L& l,double a){const double n=length(l);if(!(n>1e-6))return;const double k=a/n;for(float& q:l.aim)q=float(q*k);}
template<class L> L lit(L l){const double a=length(l);if(a<1.5)return l;const float g=float(gain(a,std::max({l.power[0],l.power[1],l.power[2]}),shared().get()));for(float& q:l.power)q*=g;for(float& q:l.aim)q=float(q/a);return l;}
// The scene's side: directions to the suns, kept until the view has its upright
// PERI_CIV_CLOUDLAMPS=1: the light that really arrives. a, b: how much of the main and of the second sun is left at the place (other bodies in front, clouds); the renderer says it, peri_civ_open. All 1: exactly the numbers above.
struct Share {double a=1,b=1;bool whole()const{return a>=1&&b>=1;}};
inline double luxAt(double degree){return lux(std::sin(std::clamp(degree,-90.,90.)/57.29577951308232));}
inline double heightOf(double l){double x=-12,y=90;if(l<=luxAt(x))return x;for(int i=0;i<44;++i){const double m=.5*(x+y);(luxAt(m)<l?x:y)=m;}return .5*(x+y);}      // the height of a sun in a clear sky that gives as much light
inline double lowest(double main,double second,const Share& q){const double l=low(main,second);if(q.whole())return l;const double m=lux(main),s=.5*lux(second);return heightOf(luxAt(l)*(q.a*m+q.b*s)/(m+s));}
inline Now now(double main,double second,const Share& q){if(q.whole())return now(main,second);return {(from-lowest(main,second,q))/(from-to),q.a*lux(main)+.5*q.b*lux(second)};}
inline bool dark(double main,double second,const Share& q){if(q.whole())return dark(main,second);if(wanted())return lowest(main,second,q)<from;static const double usual=lux(.05)+.5*lux(.02);return dark(main,second)||q.a*lux(main)+.5*q.b*lux(second)<usual;}
struct Suns {float v[6]={0,1,0,0,1,0};Share share;};
inline Suns& suns(){static thread_local Suns s;return s;}
inline void suns(const float* a,const float* b){Suns& s=suns();for(int i=0;i<3;++i)s.v[i]=a[i],s.v[3+i]=b[i];}
inline Now shared_(const Suns& s,double a,double b){return now(a,b,s.share);}
inline Now above(const float* up){const Suns& s=suns();return shared_(s,double(s.v[0])*up[0]+double(s.v[1])*up[1]+double(s.v[2])*up[2],double(s.v[3])*up[0]+double(s.v[4])*up[1]+double(s.v[5])*up[2]);}
}
