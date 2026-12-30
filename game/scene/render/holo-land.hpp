#pragma once
// Few large holograms for squares, landing places and halls (A058), at most one to a square, with dark city between them. Projector, sheets and points are those of holo-work.hpp;
// here everything stands still that is not the figure's own slow movement: no stammer, no torn strips, no points dealt anew.
// THE RULE: the culture chooses the figure, the place chooses size, height and colour. Name: holo-CULTURE-PLACE.
//   culture  gorge: the tide creature   guild: the bell that calls a fair, with rings of writing in our own script   any other: none, until it has a figure of its own
//   place    square: 44 m, high over the roofs, water blue-green (guild: trade)   landing: 26 m, traffic amber   hall: 7 m, water
// Placed by lines `form NAME x y z spin seed` in the file PERI_CIV_HOLO; without it none exists. Origin: the ground under the projector.
#include "civ/worlds/engine/glow-form.hpp"
#include "civ/worlds/engine/holo-giant.hpp"
#include "holo-bell.hpp"
#include <cstdio>
#include <cstring>
namespace civcity::land {
namespace g=civ::glow;
// A moment of the hologram's clock in which none of its strips is torn; the figure itself has already been posed for the true time.
template<class M> double calm(const g::Hologram<M>& h){
    const int a=int(std::floor(h.motif.lo.y/(h.cell*4)))-1,b=int(std::floor(h.motif.hi.y/(h.cell*4)))+1;
    for(int tick=0;tick<4000;++tick){bool torn=false;for(int j=a;j<=b&&!torn;++j)torn=g::rnd(j,tick,int(h.id%997)+871)<.010;if(!torn)return (tick+.5)/18;}
    return .5/18;
}
// The creature as light and not as a shell: its flanks are thin, so that the city shows through; where one looks along the skin it is bright (sheets() divides by the slant);
// two slow swells run from head to tail, one in five seconds.
// Light from above to below: the back shines, the belly is nearly dark. The lines are a little uneven, and about every eight seconds a piece of the body fades out for a second and comes back.
struct Drifter:g::Leviathan {
    double when,gone=0,at=0;
    Drifter(unsigned id_,double now,double S,g::Tone t):g::Leviathan(id_,now*1.6,S,t),when(now){       // 1.6: one bend of the body runs through it in nine seconds
        const double u=now/8+g::rnd(int(id_%997),0,881);const int n=int(std::floor(u));const double start=.1+.7*g::rnd(n,int(id_%997),882),x=(u-n-start)*8;at=.15+.65*g::rnd(n,int(id_%997),883);if(x>0&&x<1.4){const double k=std::sin(M_PI*x/1.4);gone=.75*k*k;}}
    double alive(P q,double s)const{const double e=(s-at)/.10;return (.70+.30*std::sin(g::tau_*(1.6*s-when*.2)))*(1-gone*std::exp(-e*e))*(.72+.56*g::noise(q.x*13+when*.05,q.y*17+q.z*11,884));}
    P paint(int i,P q,double px,double& dense)const{
        const double s=(1-q.x)/1.8,top=(q.y-lift(s))/std::max(.01,at_(ry_,s));const P v=g::Leviathan::paint(i,q,px,dense);
        return v*(alive(q,s)*(i==0?.14+.62*g::soft((top+.9)/1.8):i==1?.75:i==2?1.35:i==3?.60:.85));}
    P coarse(P e,P d,double px)const{return g::Leviathan::coarse(e,d,px)*.45;}
};
// Daylight drowns it: a faint shimmer of three hundredths while a sun stands above 12 degrees, whole when both are 6 below the horizon, no step in between: the same span in which the street lamps come up (civ-dusk.hpp). Asked in burning() of civ-city.cpp.
inline double evening(double a,double b){const double t=std::clamp((std::max(a,b)+.105)/.313,0.,1.);return 1-.97*t*t*(3-2*t);}
struct Fades {virtual ~Fades()=default;virtual std::shared_ptr<const Form> faded(double gain)const=0;};
struct Size {double S,raise,ring,lamp;g::Use use;};               // half length of the figure; metres it is lifted; size of the projector on the ground; power of its light
// The figure over a small ring of lenses. The beams are a faint veil. Its light on walls and ground is ONE lamp of the ordinary list, because a cell keeps only its 24 strongest;
// it hangs under the figure and shines down on the square in a soft cone: strongest round the projector, fading outwards, and nearly nothing on the house fronts above the ground floor.
template<class M> struct Tall final:Form,glow::Bright,Fades {
    double gain=1;std::shared_ptr<const Form> faded(double k)const override{auto q=std::make_shared<Tall>(*this);q->gain=k;return q;}
    g::Hologram<M> h,rays;std::shared_ptr<const g::RingProjector> box;P lift,high;Size z;      // rays: only for the beams, which aim a little into the figure and fade there
    double when;Tall(Size z_,unsigned seed,double now):when(now),h(z_.S,seed,now,false,z_.use),rays(h),box(g::keptBy<g::RingProjector>(uint64_t(seed)<<16|uint64_t(z_.ring*100),[&]{return std::make_shared<g::RingProjector>(z_.ring,seed,g::even({.10,.80,1.}));})),lift{0,box->foot(),0},high{0,box->foot()+z_.raise,0},z(z_){
        h.cell=std::min(.017,.16/z.S);h.r0=g::RingProjector::ring(z.ring)/z.S;h.aim({0,-M::up-z.raise/z.S,0});h.time=calm(h);rays=h;rays.motif.lo.y=.25;lo=box->lo+lift;hi=box->hi+lift;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& r)const override{g::Shine s;if(!box->trace(o-lift,d,from,far,pixel,s))return false;glow::give(s,r);r.glow=r.glow*(g::lensSeen(-d.y)*(1-civ::wall::part::soft((r.t*pixel-.012)/.03)));return true;}
    bool blocks(P o,P d,double from,double far,double)const override{civ::Hit q;q.t=far;return box->body.tree->trace(o-lift,d,from,q,true);}
    std::vector<g::Spot> spots()const override{const auto a=h.spots();P hue{0,0,0};for(const auto& q:a)hue=hue+q.power;hue=g::even(hue);g::Spot o;o.at={.13*z.S*std::sin(when*.31),high.y+.45*std::max(0.,(M::up+h.motif.lo.y)*z.S),.09*z.S*std::sin(when*.23+1)};o.aim={0,-1,0};o.edge=.18;o.full=.96;o.size=.04*z.S+.2;o.reach=std::clamp(3.2*o.at.y,12.,48.);o.power=hue*(z.lamp*gain*(1+.18*std::sin(when*.9)));return {o};}
    bool volume(P& a,P& b)const override{a=h.lo+high;b=h.hi+high;return true;}
    P air(P o,P d,double from,double far,double pixel)const override{
        o=o-high;double a=from,b=far;{const double p[3]={o.x,o.y,o.z},q[3]={d.x,d.y,d.z},x[3]={h.lo.x,h.lo.y,h.lo.z},y[3]={h.hi.x,h.hi.y,h.hi.z};for(int i=0;i<3;++i){if(std::abs(q[i])<1e-12){if(p[i]<x[i]||p[i]>y[i])return {0,0,0};continue;}const double s=(x[i]-p[i])/q[i],t=(y[i]-p[i])/q[i];a=std::max(a,std::min(s,t));b=std::min(b,std::max(s,t));}if(a>=b)return {0,0,0};}
        const double k=1/z.S;const P e{o.x*k,o.y*k-M::up,o.z*k};a*=k;b*=k;const double px=std::max(1e-5,(a+b)*.5*pixel);P r{0,0,0};
        if constexpr(g::Coarse<M>::has){const double t=g::soft((px-.022)/.014);if(t<1)r=h.sheets(e,d,a,b,px)*(1-t);if(t>0)r=r+h.motif.coarse(e,d,px)*t;}
        else{const int n=px<.030?1:2;if(n==1)r=h.sheets(e,d,a,b,px);else{const P s=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit(),v=d.cross(s);for(int i=0;i<4;++i)r=r+h.sheets(e,(d+s*(pixel*((i%2+.5)/2-.5))+v*(pixel*((i/2+.5)/2-.5))).unit(),a,b,px/2)*.25;}}
        return (r+rays.beams(e,d,a,b,px)*.10)*(h.shell*gain*g::unit_);}
};
enum Place {Square,Landing,Hall};
inline Size sizeOf(int place,bool guild){static const Size creature[3]={{22,14,9,12,g::Water},{13,7,6,3,g::Traffic},{3.5,.4,2.2,.6,g::Water}},bell[3]={{7,7,6,4,g::Trade},{5,5,5,3,g::Traffic},{2.2,.4,2.,.6,g::Trade}};return (guild?bell:creature)[place];}
template<int P_> std::shared_ptr<const Form> creature(unsigned seed,double t){return std::make_shared<Tall<Drifter>>(sizeOf(P_,false),seed,t);}
template<int P_> std::shared_ptr<const Form> bell(unsigned seed,double t){return std::make_shared<Tall<g::Bell>>(sizeOf(P_,true),seed,t);}
inline Make maker(const std::string& name){
    static const char* const place[3]={"square","landing","hall"};static const Make made[2][3]={{&creature<0>,&creature<1>,&creature<2>},{&bell<0>,&bell<1>,&bell<2>}};
    for(int c=0;c<2;++c)for(int p=0;p<3;++p)if(name==std::string(c?"holo-guild-":"holo-gorge-")+place[p])return made[c][p];
    return nullptr;
}
}
