#pragma once
// from sign_word.py
#include "civ/worlds/engine/stall.hpp"
#include "civ/worlds/engine/flood-mark.hpp"
#include "civ/worlds/engine/square-things.hpp"
#include <cstdlib>
#include "carved-form.hpp"
#include "carved-things.hpp"
#include "carved-rooms.hpp"
namespace civcity::my {
struct Nothing final:Form {Nothing(){lo={0,0,0};hi={0,0,0};}bool trace(P,P,double,double,double,FormHit&)const override{return false;}};
// By day my lamps are out: the same thing without its light. Embers keep glowing.
struct Out final:Form {std::shared_ptr<const Form> of;explicit Out(std::shared_ptr<const Form> f):of(std::move(f)){lo=of->lo;hi=of->hi;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{if(!of->trace(o,d,from,far,pixel,h))return false;h.glow={0,0,0};return true;}
    bool blocks(P o,P d,double from,double far,double pixel)const override{return of->blocks(o,d,from,far,pixel);}
    const civ::Tree* solids()const override{return of->solids();}bool others(P o,P d,double from,double far)const override{return of->others(o,d,from,far);}unsigned long long othersNear(P o,P d,double far,double r)const override{return of->othersNear(o,d,far,r);}bool othersOf(unsigned long long parts,P o,P d,double from,double far)const override{return of->othersOf(parts,o,d,from,far);}
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const override{return of->veils(o,d,from,far,pixel,out,most);}
    double open(P o,P d,double from,double far)const override{return of->open(o,d,from,far);}};
inline std::shared_ptr<const Form> day(std::shared_ptr<const Form> f,bool light){
    if(!light||!f||!dynamic_cast<const civ::glow::Own*>(f.get()))return f;const auto* s=dynamic_cast<const market::Stall*>(f.get());if(s&&s->ember>=0)return f;return std::make_shared<Out>(std::move(f));}
inline bool off(const char* n){const char* v=std::getenv(n);return v&&*v=='0';}
inline Make maker(const std::string& name){                         if(name=="carved")return &carving::Rock::make;if(name=="croom")return &carving::Furniture::make;if(const Make t=carving::things(name))return t;      // stalls, cables, small bulbs, lane lamps, flood marks
    const Make none=[](unsigned,double)->std::shared_ptr<const Form>{return std::make_shared<Nothing>();};
    if(name=="floodmark"){if(off("PERI_CIV_SIGNS"))return none;return [](unsigned s,double)->std::shared_ptr<const Form>{return std::make_shared<FloodMark>(s);};}
    if(const Make t=market::things(name))return off("PERI_CIV_PROPS")?none:t;
    const Make m=market::maker(name);return m&&off("PERI_CIV_STRINGS")?none:m;}
}
