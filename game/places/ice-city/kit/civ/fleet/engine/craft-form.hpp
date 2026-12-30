#pragma once
// A freight craft as a civcity::Form (civ/engine/render/civ-form.hpp). Origin: pad level under the middle, z to the bow.
// Wants a `form craft-<people> x y z spin seed` line in place.txt; forms/civ-forms.hpp shows how it is made known.
//   PERI_CIV_CRAFTS   folder with <people>-<seed>.craft, usual fleet/craft
// The pane in front of a hit is handed over where FormHit has the fields for it; colour and glow behind it are dimmed here.
#include "civ-form.hpp"
#include "craft.hpp"
#include <cstdlib>
#include <map>
#include <mutex>
namespace craft {
template<class H> auto glass(H& h,const Seen& s,int)->decltype(h.pane,void()){h.pane=s.pane;h.paneT=s.paneT;h.paneN=s.paneN;}
template<class H> void glass(H&,const Seen&,long){}
// STAND-IN until the shared lamp light is there: the strip lamps in the hold and cabin light the craft itself, nothing outside.
// Direct light only, shadow rays through the real parts, so the channel, its caps and the load cut it off.
// Soft edges: along each line of light the ends of its visible stretches are searched for, so the light fades as the stretch shrinks.
struct Tube {P a,b,tint;double r;int piece;P open,side;double wide=0;};      // open: way out of the channel, side: across it, wide: its width; 0 without a channel
constexpr double Back=.5;                                         // share of the light thrown into the channel that comes out again
constexpr double Lumen=1450,Unit=80;                             // light of a strip per metre of tube; candela per square metre of brightness 1 (night light agent)
struct Standing final:civcity::Form {
    Craft c;std::vector<Tube> tubes;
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
    P lit(P x,P n)const{                                          // light on a surface, as brightness of a white one
        P sum{0,0,0};const P o=x+n*.004;
        for(const Tube& q:tubes){
            const P mid=(q.a+q.b)*.5-x;const double L=(q.b-q.a).size(),far=mid.size();if(far>4)continue;
            if(std::max({(q.a-o).dot(n),(q.b-o).dot(n)})<-q.wide)continue;const double near=std::max(.1,far-L/2);if(2*candela(q)/(near*near)<.5)continue;
            int seen=0;double lux=line(o,n,q.a,q.b,candela(q)/L,q.r+.002,false,{},seen);
            if(q.wide>0){const double per=Lumen*.5*Back/M_PI/2;const P lip=q.open*.0135;for(double w:{-.36,.36}){const P off=lip+q.side*(q.wide*w);int k=0;lux+=line(o,n,q.a+off,q.b+off,per,.002,true,q.open,k);}}
            sum=sum+q.tint*(lux/M_PI/Unit);
        }
        return sum;
    }
    explicit Standing(const std::string& file):c(Craft::load(file)){lo=c.low();hi=c.high();
        for(size_t i=0;i<c.piece.size();++i){const Piece& p=c.piece[i];if(p.kind!=Lamp||p.shape!=Exact||p.s.kind!=civ::Cylinder||p.s.h.y<.12||p.s.h.x>.02)continue;
            const double bright=.2126*p.tint.x+.7152*p.tint.y+.0722*p.tint.z;tubes.push_back({p.s.c-p.s.v*p.s.h.y,p.s.c+p.s.v*p.s.h.y,p.tint*(1/bright),p.s.h.x,int(i)});}
        // Which way the channel is open: the free directions round the middle of the tube.
        for(Tube& q:tubes){const P axis=(q.b-q.a).unit(),u=(std::abs(axis.y)<.9?P{0,1,0}:P{1,0,0}).cross(axis).unit(),v=axis.cross(u),m=(q.a+q.b)*.5;P sum{0,0,0};int free=0;
            for(int i=0;i<32;++i){const double w=(i+.5)*M_PI/16;const P d=u*std::cos(w)+v*std::sin(w);if(!c.blocked(m,d,q.r+.001,.05))sum=sum+d,++free;}
            if(free&&free<28&&sum.size()>.5){q.open=sum.unit();q.side=axis.cross(q.open).unit();q.wide=q.r/.26;}}}
    static constexpr bool Layered=
#ifdef CIV_VEILS
        true;
    int veils(P o,P d,double from,double far,double pixel,civcity::FormVeil* out,int most)const override{return show(o,d,from,far,pixel,out,most,0);}
    int show(P o,P d,double from,double far,double pixel,civcity::FormVeil* out,int most,double time)const{
        Layer l[8];const int n=c.layers(o,d,from,far,pixel,l,std::min(most,8),time);for(int i=0;i<n;++i)out[i]={l[i].t,l[i].share,l[i].flat,l[i].colour,{0,0,0},l[i].rough,l[i].metal};return n;}
    double open(P o,P d,double from,double far)const override{return c.open(o,d,from,far);}
#else
        false;
#endif
    bool trace(P o,P d,double from,double far,double pixel,civcity::FormHit& out)const override{
        Seen s;s.t=far;if(!c.trace(o,d,from,s,false,Layered?pixel:-1))return false;
        const Look k=c.look(s,o+d*s.t,s.t*pixel/std::max(.15,std::abs(s.n.dot(d))));
        out.t=s.t;out.flat=s.n;out.normal=k.normal;out.colour=k.colour*s.through;out.glow=mul(k.tint,k.colour)*(k.glow*4*s.through);out.rough=k.rough;out.metal=k.metal;glass(out,s,0);
        for(const Tube& q:tubes)if(q.piece==s.piece)out.glow=q.tint*(candela(q)/(2*q.r*(q.b-q.a).size())/Unit*s.through);      // the tube looks as bright as it shines
        const double close=1-step(.012,.030,s.t*pixel);if(pixel<.015&&close>0&&c.piece[s.piece].kind!=Lamp)out.glow=out.glow+mul(k.colour,lit(o+d*s.t,s.n))*((1-.7*k.metal)*s.through*close);   // coarser rays only ask for bounced light
        return true;   // 4: a guess until the light agent sets it
    }
    bool blocks(P o,P d,double from,double far,double)const override{return c.blocked(o,d,from,far,Layered?0:-1);}       // clear glass lets light pass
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
