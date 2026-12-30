#pragma once
// The one festival clock. Depends only on scene time, the city's place and its seed; festival.mjs is the same for the servers, festival-check compares them.
// height(t): sine of the main sun's height over the city at scene second t. In the renderer: festival-suns.hpp.
// Every `every` local days (noon to noon) comes a festival; which one follows from the seed. The giant swims once, from the moment the main sun is 4 degrees under the
// horizon. It always swims at the same speed: if the sun is back at 6 degrees under before it is through, it swims a shorter part of its way; under `least` seconds not at all.
#include <algorithm>
#include <cmath>
namespace civ::glow::festival {
constexpr double swim=212,least=60,soon=65,closed=20;constexpr int every=8;               // seconds; the lane is announced closed `soon` before the pass and closed `closed` before it: 45 s between them, the longest way out of the closed stretch (854 m at 25 m/s and a margin)
constexpr double sinSet=-.0697564737441253,sinRise=-.104528463267653;                     // 4 and 6 degrees
enum Lane {Open,Soon,Closed};
struct State {bool festival=false,back=false;Lane lane=Open;int pass=-1;double stalls=0,along=0,part=1,next=1e30;long long number=0;};
//   festival: something of it is to be seen; stalls: 0..1, how much of them stands: they go up over the whole day before and come down within a quarter of a day after;
//   pass: 0 while the giant swims, else -1; along: 0..1 of its swim; part: share of the way it swims, from the middle; back: it swims the way in reverse; next: seconds to the next change of the lane
struct Night {bool on=false;double noon=0,start=0,end=0,swims=0;};
// Mean local day from noon to noon. spin, orbit: radians per scene second; orbit positive if it turns the same way as the planet.
inline double day(double spin,double orbit){return 6.283185307179586/std::abs(spin-orbit);}
inline int offset(unsigned seed){unsigned h=seed*374761393u+668265263u;h=(h^h>>13)*1274126177u;h^=h>>16;return int(h%unsigned(every));}
template<class H> double zero(H height,double a,double b,double level){const bool up=height(b)>level;for(int i=0;i<44;++i){const double m=(a+b)/2;if((height(m)>level)==up)b=m;else a=m;}return std::floor((a+b)/2*8+.5)/8;}      // to an eighth of a second, so that both languages agree
template<class H> double firstNoon(H height,double D){double best=-2,at=0;for(int i=0;i<96;++i){const double t=D*i/96,h=height(t);if(h>best)best=h,at=t;}double s=D/96;for(int i=0;i<30;++i,s/=2){if(height(at-s)>height(at))at-=s;else if(height(at+s)>height(at))at+=s;}return std::floor(at*8+.5)/8;}
// Without a dark enough night the stalls still have their evening, but no giant.
template<class H> Night night(H height,double D,double noon0,long long n){Night q;q.noon=noon0+double(n)*D;q.start=q.noon+.3*D;q.end=q.noon+.7*D;const double low=q.noon+D/2;if(height(q.noon)<=sinSet||height(low)>=sinRise)return q;q.start=zero(height,q.noon,low,sinSet);q.end=zero(height,low,q.noon+D,sinRise);q.swims=std::min(swim,q.end-q.start);q.on=q.swims>=least;if(!q.on)q.swims=0;return q;}
inline double ramp(double v){v=std::clamp(v,0.,1.);return v*v*(3-2*v);}
inline State show(const Night& q,double D,double t,long long number){
    State s;s.number=number;const double u=t-q.start;s.stalls=t<q.end?ramp((u+D)/(.92*D)):1-ramp((t-q.end)/(.25*D));s.festival=s.stalls>0;if(!q.on||u>=q.swims)return s;
    s.part=q.swims/swim;s.back=number&1;if(u<-soon){s.next=-soon-u;return s;}if(u<-closed){s.lane=Soon;s.next=-closed-u;return s;}s.lane=Closed;s.next=q.swims-u;if(u>=0)s.pass=0,s.along=u/q.swims;return s;}
// forced: every night is a festival, for test pictures only.
template<class H> State at(H height,double D,double noon0,unsigned seed,double t,bool forced=false){
    const long long today=(long long)std::floor((t-noon0)/D);const int o=offset(seed),step=forced?1:every;
    for(long long n=today-1;n<=today+1;++n){const long long m=n+o,left=((m%step)+step)%step;if(left||(forced&&n!=today))continue;const Night q=night(height,D,noon0,n);if(t<q.start-D||t>=q.end+.25*D)continue;return show(q,D,t,(m-left)/step);}
    return {};}
// How strongly holograms shine: nothing by day, all of it at dusk. main, second: sines of the suns' heights.
inline double glowing(double main,double second){return ramp((.10-main)/.13)*ramp((.08-second)/.13);}
}
