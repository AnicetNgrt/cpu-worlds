#pragma once
#if __has_include("air-turns.hpp")
#include "air-turns.hpp"
#endif
#ifndef AIR_IN
#define AIR_IN(k)                                                   // measuring only
#endif
#include <atomic>
// A freight craft as a civcity::Form (civ/engine/render/civ-form.hpp). Origin: pad level under the middle, z to the bow.
// Wants a `form craft-<people> x y z spin seed` line in place.txt; forms/civ-forms.hpp shows how it is made known.
//   PERI_CIV_CRAFTS   folder with <people>-<seed>.craft, usual fleet/craft
// The pane in front of a hit is handed over where FormHit has the fields for it; colour and glow behind it are dimmed here.
#include "civ-form.hpp"
#include "craft.hpp"
#include <cstdlib>
#include <chrono>
#include <vector>
#include <x86intrin.h>
#include <map>
#include <mutex>
namespace civcity { namespace ships { inline thread_local bool night=false; }}      // set by civ-city.cpp and by Crowd::walk: both suns low
namespace craft {
// Only for measuring: calls and processor cycles of every kind of question put to a ship, summed over all threads at the end.
struct Meter {enum {TraceHit,TraceMiss,BlockYes,BlockNo,Open,Veils,Looked,Lit};int kind;explicit Meter(int k):kind(k){}};
template<class H> auto glass(H& h,const Seen& s,int)->decltype(h.pane,void()){h.pane=s.pane;h.paneT=s.paneT;h.paneN=s.paneN;}
template<class H> void glass(H&,const Seen&,long){}
// STAND-IN until the shared lamp light is there: the strip lamps in the hold and cabin light the craft itself, nothing outside.
// Direct light only, shadow rays through the real parts, so the channel, its caps and the load cut it off.
// Soft edges: along each line of light the ends of its visible stretches are searched for, so the light fades as the stretch shrinks.
struct Tube {P a,b,tint;double r;int piece;P open,side;double wide=0;};      // open: way out of the channel, side: across it, wide: its width; 0 without a channel
constexpr double Back=.5;                                         // share of the light thrown into the channel that comes out again
constexpr double Lumen=1450,Unit=80;                             // light of a strip per metre of tube; candela per square metre of brightness 1 (night light agent)
// Height of the main sun (sine), set by civ-city.cpp for every picture. Nobody burns cabin lamps in a small glazed craft at noon: they come on as the sun sinks, smoothly.
// Ships over 20 m have rooms without windows: their lamps burn all day.
// One per drawing thread, set from the crowd of the picture it draws (Crowd::walk): players in different places or hours are drawn at the same time.
struct SunHigh {double v=0;double load(std::memory_order=std::memory_order_relaxed)const{return v;}SunHigh& operator=(double x){v=x;return *this;}};
inline thread_local SunHigh sunHigh{};
struct Standing final:civcity::Form {
    static double dusk(){const double u=std::min(1.,std::max(0.,(.26-sunHigh.load(std::memory_order_relaxed))/.18));return u*u*(3-2*u);}      // 0 by day, 1 in the dark
    bool dims=false;double power()const{return dims?dusk():1;}
    Craft c;std::vector<Tube> tubes;
    bool stage=false;double gain=1;      // stage: a landing stage; at night its strips are lamps of the city (Lit::spots in air-traffic.hpp) and light everything, so not once more in here. gain: strips of a glazed cabin give 2600 lumen a metre
    // Position lamps, red and green: a real one for two nautical miles gives at least 4.3 candela. Their glass is drawn dimmer than that, so that the colour is not lost in white.
    struct Side {P at,tint;double r,candela=5,reach=4;};std::vector<Side> sides;      // also hull floods on their arms (110 candela), the white stern light and the glow of the engines: everything outside that lights the hull
    static double candela(const Tube& q){return Lumen*(q.b-q.a).size()/(M_PI*M_PI);}      // square to an evenly bright tube
    // Light of one line from A to B on a surface at o; per: candela per metre square to it. lip: an evenly bright opening facing `open`.
    double line(P o,P n,P A,P B,double per,double stop,bool lip,P open,int& seen)const{
        const P along=B-A;const double L=along.size();const P axis=along*(1/L);
        const auto free=[&](double k){const P to=A+along*k-o;const double l=to.size();if(l<stop+.004)return true;const P d=to*(1/l);return d.dot(n)>0&&!(lip&&d.dot(open)>=0)&&!c.blocked(o,d,1e-4,l-stop);};
        const auto gives=[&](double k){const P to=A+along*k-o;const double l=to.size();if(l<.004)return 0.;const P d=to*(1/l);const double e=d.dot(axis);return std::max(0.,d.dot(n))*(lip?std::max(0.,-d.dot(open)):std::sqrt(std::max(0.,1-e*e)))/std::max(.01,l*l);};
        constexpr int N=5;const double at[N]={.01,.25,.5,.75,.99};bool ok[N];seen=0;for(int i=0;i<N;++i)seen+=ok[i]=free(at[i]);if(!seen)return 0;
        double sum=0;const auto add=[&](double a,double b){const double m=(a+b)/2,h=(b-a)*.288675;sum+=(b-a)*.5*(gives(m-h)+gives(m+h));};
        for(int i=0;i+1<N;++i){const double a=i?at[i]:0,b=i+2<N?at[i+1]:1;if(ok[i]&&ok[i+1]){add(a,b);continue;}if(!ok[i]&&!ok[i+1])continue;
            double lit=ok[i]?at[i]:at[i+1],dark=ok[i]?at[i+1]:at[i];for(int j=0;j<5;++j){const double m=(lit+dark)/2;(free(m)?lit:dark)=m;}const double edge=(lit+dark)/2;if(ok[i])add(a,edge);else add(edge,b);}
        return sum*per*L;
    }
    // What the lamps outside give, on any surface of the hull. rough: seen from so far that the edge of a shadow does not show.
    P outside(P o,P n,bool rough)const{P sum{0,0,0};
        for(const Side& q:sides){const P to=q.at-o;const double l=to.size();if(l>q.reach||l<q.r)continue;const P d=to*(1/l);const double z=d.dot(n);if(z<=0)continue;const double far=l/q.reach,fade=1-far*far*far*far,lux=q.candela*z/(l*l)*fade*fade;
            if(lux<.05||(!rough&&c.blocked(o,d,1e-4,l-q.r*1.6)))continue;sum=sum+q.tint*(lux/M_PI/Unit);}
        return sum;}
    // The cabin's lamps seen from some way off: each as one point in its middle, with one ray, so that no light gets through the roof.
    P cabin(P x,P n)const{P sum{0,0,0};const P o=x+n*.004;for(const Tube& q:tubes){const P to=(q.a+q.b)*.5-o;const double l=to.size();if(l>4.8||l<.03)continue;const double u=l/4.8,soft=(1-u*u*u*u)*(1-u*u*u*u);const P d=to*(1/l);const double z=d.dot(n),e=d.dot((q.b-q.a).unit());if(z<=0)continue;const double lux=candela(q)*(q.wide>0?.5+.25*Back:1)*z*std::sqrt(std::max(0.,1-e*e))/std::max(.02,l*l);if(lux<1||c.blocked(o,d,1e-4,l-.03))continue;sum=sum+q.tint*(lux*soft/M_PI/Unit);}return sum;}
    P lit(P x,P n)const{                                          // light on a surface, as brightness of a white one
        P sum{0,0,0};const P o=x+n*.004;
        for(const Tube& q:tubes){
            const P mid=(q.a+q.b)*.5-x;const double L=(q.b-q.a).size(),far=mid.size();if(far>4.8)continue;const double u=far/4.8,soft=(1-u*u*u*u)*(1-u*u*u*u);      // ends softly
            if(std::max({(q.a-o).dot(n),(q.b-o).dot(n)})<-q.wide)continue;const double near=std::max(.1,far-L/2);if(2*candela(q)/(near*near)<.5)continue;
            int seen=0;double lux=line(o,n,q.a,q.b,candela(q)/L,q.r+.002,false,{},seen);
            if(q.wide>0){const double per=Lumen*.5*Back/M_PI/2;const P lip=q.open*.0135;for(double w:{-.36,.36}){const P off=lip+q.side*(q.wide*w);int k=0;lux+=line(o,n,q.a+off,q.b+off,per,.002,true,q.open,k);}}
            sum=sum+q.tint*(lux*soft/M_PI/Unit);
        }
        return sum;
    }
    explicit Standing(const std::string& file):Standing(Craft::load(file)){}
    explicit Standing(Craft made):c(std::move(made)){lo=c.low();hi=c.high();dims=!Craft::cut(8192)&&std::max({hi.x-lo.x,hi.y-lo.y,hi.z-lo.z})<20;

        for(size_t i=0;i<c.piece.size();++i){const Piece& p=c.piece[i];if(p.kind!=Lamp||p.shape!=Exact||p.s.kind!=civ::Cylinder||p.s.h.y<.12||p.s.h.x>.02)continue;
            const double bright=.2126*p.tint.x+.7152*p.tint.y+.0722*p.tint.z;tubes.push_back({p.s.c-p.s.v*p.s.h.y,p.s.c+p.s.v*p.s.h.y,p.tint*(1/bright),p.s.h.x,int(i)});}
        if(c.rules>1)for(const Piece& p:c.piece)if(p.kind==Lamp&&p.shape==Exact&&p.s.kind==civ::Oval&&p.s.h.x>.018&&p.s.h.x<.05&&std::max(p.tint.x,p.tint.y)>4*std::min({p.tint.x,p.tint.y,p.tint.z})){
            const double bright=.2126*p.tint.x+.7152*p.tint.y+.0722*p.tint.z;sides.push_back({p.s.c,p.tint*(1/bright),p.s.h.x});}
        if(c.rules>1)for(const Piece& p:c.piece)if(p.kind==Lamp&&p.shape==Exact){const double bright=.2126*p.tint.x+.7152*p.tint.y+.0722*p.tint.z;const P white=p.tint*(1/bright);
            if(p.s.kind==civ::Oval&&std::abs(p.glow-3)<1e-6)sides.push_back({p.s.c,white,p.s.h.x,110,9});
            else if(p.s.kind==civ::Oval&&std::abs(p.glow-.9)<1e-6)sides.push_back({p.s.c,white,p.s.h.x,5,4});
            else if(p.s.kind!=civ::Oval&&p.s.h.y<.02&&p.s.h.x>.07&&p.tint.z>1.5*p.tint.x)sides.push_back({p.s.c,white,p.s.h.x,p.glow*4*Unit*bright*M_PI*p.s.h.x*p.s.h.x,4});}      // an engine's mouth: a glowing disc
        // Which way the channel is open: the free directions round the middle of the tube.
        for(Tube& q:tubes){const P axis=(q.b-q.a).unit(),u=(std::abs(axis.y)<.9?P{0,1,0}:P{1,0,0}).cross(axis).unit(),v=axis.cross(u),m=(q.a+q.b)*.5;P sum{0,0,0};int free=0;
            for(int i=0;i<32;++i){const double w=(i+.5)*M_PI/16;const P d=u*std::cos(w)+v*std::sin(w);if(!c.blocked(m,d,q.r+.001,.05))sum=sum+d,++free;}
            if(free&&free<28&&sum.size()>.5){q.open=sum.unit();q.side=axis.cross(q.open).unit();q.wide=q.r/.26;}}
        stage=c.discs.empty()&&c.crew.empty()&&!tubes.empty();if(dims&&!stage)gain=1.8;}
    static constexpr bool Layered=
#ifdef CIV_VEILS
        true;
    int veils(P o,P d,double from,double far,double pixel,civcity::FormVeil* out,int most)const override{Meter m(Meter::Veils);return Craft::cut(32)?0:show(o,d,from,far,pixel,out,most,0);}
    int show(P o,P d,double from,double far,double pixel,civcity::FormVeil* out,int most,double time)const{
        Layer l[8];const int n=c.layers(o,d,from,far,pixel,l,std::min(most,8),time);for(int i=0;i<n;++i)out[i]={l[i].t,l[i].share,l[i].flat,l[i].colour,{0,0,0},l[i].rough,l[i].metal};return n;}
    double open(P o,P d,double from,double far)const override{Meter m(Meter::Open);return c.open(o,d,from,far);}
#else
        false;
#endif
    bool trace(P o,P d,double from,double far,double pixel,civcity::FormHit& out)const override{
        Meter meter(Meter::TraceMiss);Seen s;s.t=far;if(!c.trace(o,d,from,s,false,Layered?pixel:-1))return false;meter.kind=Meter::TraceHit;finish(o,d,pixel,s,out);return true;}
    // Everything about a hit but the search for it.
    void finish(P o,P d,double pixel,const Seen& s,civcity::FormHit& out)const{
        const Look k=[&]{Meter m(Meter::Looked);AIR_IN(11);return c.look(s,o+d*s.t,s.t*pixel/std::max(.15,std::abs(s.n.dot(d))));}();
        out.t=s.t;out.flat=s.n;out.normal=k.normal;out.colour=k.colour*s.through;out.glow=mul(k.tint,k.colour)*(k.glow*4*s.through);out.rough=k.rough;out.metal=k.metal;glass(out,s,0);
        const double on=power();if(k.glow>0)out.glow=out.glow*(.12+.88*on);
        for(const Tube& q:tubes)if(q.piece==s.piece)out.glow=q.tint*((.12+.88*on)*gain*candela(q)/(2*q.r*(q.b-q.a).size())/Unit*s.through);      // the tube looks as bright as it shines
        const double wide=s.t*pixel,close=1-step(.012,.030,wide),afar=(stage?0:on*gain)*(1-step(.25,.50,wide)),dark=dusk();if(!Craft::cut(8)&&pixel<.015&&c.piece[s.piece].kind!=Lamp){const P x=o+d*s.t;P l{0,0,0};      // from .25 to .50 m a pixel the lit cabin turns into its point of light (air-traffic.hpp), with nothing lost
            if(afar>0){AIR_IN(9);if(close>0)l=l+lit(x,s.n)*(on*gain*close);if(close<1)l=l+cabin(x,s.n)*(afar*(1-close));}
            if(dark>0&&wide<3){AIR_IN(10);l=l+outside(x+s.n*.004,s.n,wide>.03)*dark;}
            out.glow=out.glow+mul(k.colour,l)*((1-.7*k.metal)*s.through);}   // coarser rays only ask for bounced light
    }
    bool blocks(P o,P d,double from,double far,double)const override{Meter m(Meter::BlockNo);const bool b=!Craft::cut(16)&&c.blocked(o,d,from,far,Layered?0:-1);if(b)m.kind=Meter::BlockYes;return b;}       // clear glass lets light pass
};
inline std::shared_ptr<const civcity::Form> stand(const char* people,unsigned seed){
    // Ask once for every craft of place.txt before the first picture (BUDGET.md): the first call reads the file, later ones only look it up.
    // The lock is held for the look-up only; a craft being read holds up nobody but those who want that same one.
    struct Slot {std::once_flag once;std::shared_ptr<const civcity::Form> form;};
    static std::mutex gate;static std::map<std::string,std::shared_ptr<Slot>> known;const std::string name=std::string(people)+"-"+std::to_string(seed);std::shared_ptr<Slot> q;
    {std::lock_guard<std::mutex> hold(gate);auto& s=known[name];if(!s)s=std::make_shared<Slot>();q=s;}
    std::call_once(q->once,[&]{try{const char* f=std::getenv("PERI_CIV_CRAFTS");q->form=std::make_shared<Standing>(std::string(f?f:"fleet/craft")+"/"+name+".craft");}catch(const std::exception& e){std::fprintf(stderr,"PERI_CIV: %s\n",e.what());std::exit(9);}});      // never silently without it
    return q->form;
}
// The same craft at one moment: its blades stand where the time puts them. Costs one small object a picture, the craft itself is shared.
struct Turning final:civcity::Form {
    std::shared_ptr<const civcity::Form> body;const Standing& s;double time;
    Turning(std::shared_ptr<const civcity::Form> b,double t):body(std::move(b)),s(static_cast<const Standing&>(*body)),time(t){lo=body->lo;hi=body->hi;}
    bool trace(P o,P d,double from,double far,double pixel,civcity::FormHit& h)const override{return s.trace(o,d,from,far,pixel,h);}
    bool blocks(P o,P d,double from,double far,double pixel)const override{return s.blocks(o,d,from,far,pixel);}
#ifdef CIV_VEILS
    int veils(P o,P d,double from,double far,double pixel,civcity::FormVeil* out,int most)const override{return s.show(o,d,from,far,pixel,out,most,time);}
    double open(P o,P d,double from,double far)const override{return s.open(o,d,from,far);}
#endif
};
inline std::shared_ptr<const civcity::Form> stand(const char* people,unsigned seed,double time){auto b=stand(people,seed);if(static_cast<const Standing&>(*b).c.discs.empty())return b;return std::make_shared<Turning>(std::move(b),time);}
inline std::shared_ptr<const civcity::Form> vault(unsigned seed,double time){return stand("vault",seed,time);}         // a civcity::Make; so far only seed 1 is stored
}
