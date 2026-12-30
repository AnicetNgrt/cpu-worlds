#pragma once
// from sign_word.py
#include "civ/worlds/engine/stall.hpp"
#include "civ/worlds/engine/flood-mark.hpp"
#include "civ/worlds/engine/square-things.hpp"
#include <cstdlib>
#include "civ-dusk.hpp"
namespace civcity::my {
struct Nothing final:Form {Nothing(){lo={0,0,0};hi={0,0,0};}bool trace(P,P,double,double,double,FormHit&)const override{return false;}};
// By day my lamps are out: the same thing without its light. Embers keep glowing.
inline bool cool(){static const bool on=[]{const char* v=std::getenv("PERI_CIV_EMBER");return v&&*v=='1';}();return on;}      // fires are no lamps by day
struct Out final:Form {std::shared_ptr<const Form> of;const market::Stall* fire=nullptr;explicit Out(std::shared_ptr<const Form> f):of(std::move(f)){const auto* s=dynamic_cast<const market::Stall*>(of.get());if(s&&s->ember>=0)fire=s;lo=of->lo;hi=of->hi;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{if(fire)return fire->look(o,d,from,far,pixel,h,false);if(!of->trace(o,d,from,far,pixel,h))return false;h.glow={0,0,0};return true;}
    bool blocks(P o,P d,double from,double far,double pixel)const override{return of->blocks(o,d,from,far,pixel);}
    const civ::Tree* solids()const override{return of->solids();}bool others(P o,P d,double from,double far)const override{return of->others(o,d,from,far);}unsigned long long othersNear(P o,P d,double far,double r)const override{return of->othersNear(o,d,far,r);}bool othersOf(unsigned long long parts,P o,P d,double from,double far)const override{return of->othersOf(parts,o,d,from,far);}
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const override{return of->veils(o,d,from,far,pixel,out,most);}
    double open(P o,P d,double from,double far)const override{return of->open(o,d,from,far);}};
// At dusk (civ-dusk.hpp) they come up slowly, what is seen of them with their light. rising: how far a lamp of this rank is up in the picture being drawn; not set: whole. Nothing is dimmed under .4 (32 cd/m2), so embers stay as they are.
inline double (*rising)(double rank)=nullptr;
struct Rise final:Form,glow::Bright,civ::glow::Own {std::shared_ptr<const Form> of;const glow::Bright* b;double rank;Rise(std::shared_ptr<const Form> f,const glow::Bright* b_,double r):of(std::move(f)),b(b_),rank(r){lo=of->lo;hi=of->hi;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{if(!of->trace(o,d,from,far,pixel,h))return false;if(!dusk::own())dim(h,rising(rank));return true;}
    static void dim(FormHit& h,double up){const double m=std::max({h.glow.x,h.glow.y,h.glow.z});if(m>.4)h.glow=h.glow*std::max(up,.4/m);}      // dusk::own(): meet() does it with the picture's own dusk
    bool blocks(P o,P d,double from,double far,double pixel)const override{return of->blocks(o,d,from,far,pixel);}
    const civ::Tree* solids()const override{return of->solids();}bool others(P o,P d,double from,double far)const override{return of->others(o,d,from,far);}unsigned long long othersNear(P o,P d,double far,double r)const override{return of->othersNear(o,d,far,r);}bool othersOf(unsigned long long parts,P o,P d,double from,double far)const override{return of->othersOf(parts,o,d,from,far);}
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const override{return of->veils(o,d,from,far,pixel,out,most);}
    double open(P o,P d,double from,double far)const override{return of->open(o,d,from,far);}
    bool wanders()const override{return b->wanders();}std::vector<civ::glow::Spot> spots()const override{return b->spots();}
    bool volume(P& a,P& c)const override{return b->volume(a,c);}
    bool asks(P eye,double pixel)const override{return b->asks(eye,pixel);}
    P air(P o,P d,double from,double far,double pixel)const override{const P a=b->air(o,d,from,far,pixel);return dusk::own()?a:a*rising(rank);}};      // dusk::own(): Airier does it
// One of them in the air of one picture, with that picture's dusk
struct Risen final:glow::Bright {const glow::Bright* b;double up;Risen(const glow::Bright* b_,double u):b(b_),up(u){}
    bool wanders()const override{return b->wanders();}std::vector<civ::glow::Spot> spots()const override{return b->spots();}
    bool volume(P& a,P& c)const override{return b->volume(a,c);}
    bool asks(P eye,double pixel)const override{return b->asks(eye,pixel);}
    P air(P o,P d,double from,double far,double pixel)const override{return b->air(o,d,from,far,pixel)*up;}};
struct Airier final:glow::Airy {std::vector<std::unique_ptr<const Risen>> mine;
    void put(const Form* f,P at,double spin,const dusk::Now& now){const auto* r=dynamic_cast<const Rise*>(f);const size_t n=all.size();add(f,at,spin);if(r&&all.size()>n){mine.push_back(std::make_unique<const Risen>(r->b,dusk::rise(r->rank,now)));all.back().form=mine.back().get();}}};
inline std::shared_ptr<const Form> day(std::shared_ptr<const Form> f,bool light,double rank=0){
    if(!f||!dynamic_cast<const civ::glow::Own*>(f.get()))return f;if(!light){const auto* b=dynamic_cast<const glow::Bright*>(f.get());if((rising||dusk::own())&&b)return std::make_shared<Rise>(std::move(f),b,rank);return f;}const auto* s=dynamic_cast<const market::Stall*>(f.get());if(s&&s->ember>=0&&!cool())return f;return std::make_shared<Out>(std::move(f));}
inline bool off(const char* n){const char* v=std::getenv(n);return v&&*v=='0';}
inline Make maker(const std::string& name){                         // stalls, cables, small bulbs, lane lamps, flood marks
    const Make none=[](unsigned,double)->std::shared_ptr<const Form>{return std::make_shared<Nothing>();};
    if(name=="floodmark"){if(off("PERI_CIV_SIGNS"))return none;return [](unsigned s,double)->std::shared_ptr<const Form>{return std::make_shared<FloodMark>(s);};}
    if(const Make t=market::things(name))return off("PERI_CIV_PROPS")?none:t;
    const Make m=market::maker(name);return m&&off("PERI_CIV_STRINGS")?none:m;}
}
