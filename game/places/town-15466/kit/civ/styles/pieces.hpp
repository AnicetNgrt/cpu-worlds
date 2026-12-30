#pragma once
// The door to the cultures: called for every line `piece NAME x y z spin size seed` the kit itself does not know. An empty list: no such name.
//   dwelling   one building from its causes; seed = row (from 0) of the file in PERI_CIV_STYLES (climate.hpp, struct Life)
//   plot       one building of a culture; seed = row of the file in PERI_CIV_PLOTS: culture kind W D H g0 g1 g2 g3 seed (g: ground at the corners minus the floor)
//   yard       a group of households round one yard on the ground PERI_CIV_SITE, middle at x, z; causes: row `seed` of PERI_CIV_STYLES
//   street     a dense street of one culture (monolith 0, neon 1, mast 5) through the middle of PERI_CIV_SITE; seed = culture*1000 + seed
//   quarter    five buildings of one culture on the ground PERI_CIV_SITE (a .site file); seed = culture*1000 + seed; heights are the site's own
//   moonhouse  a house under the moon's vault; seed = row (from 0) of the list in PERI_CIV_MOON (moonhouse.hpp); y = the street
//   fresh      a whole block of enterable houses; seed = row of the file in PERI_CIV_FRESHFILE (fresh/door.hpp)
// A row is built and stored ONCE and may stand in a thousand places. What differs from house to house (rooms, lamps, wear) follows from the place.
#include "climate.hpp"
#include "eight.hpp"
#include "yard.hpp"
#include "street.hpp"
#include "moonhouse.hpp"
#include "fresh/door.hpp"
#include <memory>
namespace civ::styles {
inline const char* need(const char* k){const char* v=std::getenv(k);if(!v){std::fprintf(stderr,"styles: %s is not set\n",k);std::exit(9);}return v;}
[[noreturn]] inline void halt(const char* what,unsigned row){std::fprintf(stderr,"styles: %s %u\n",what,row);std::exit(9);}
inline std::vector<Copy> plot(HouseKit& kit,unsigned row){
    static const std::vector<std::string> rows=[]{std::ifstream i(need("PERI_CIV_PLOTS"));std::vector<std::string> v;std::string l;while(std::getline(i,l))if(!l.empty()&&l[0]!='#')v.push_back(l);return v;}();if(row>=rows.size())halt("no plot",row);
    std::istringstream i(rows[row]);std::string w;Plot p;double g[4];if(!(i>>w>>p.kind>>p.W>>p.D>>p.H>>g[0]>>g[1]>>g[2]>>g[3]>>p.seed))halt("short plot",row);p.culture=-1;for(int c=0;c<Cultures;++c)if(w==names[c])p.culture=c;if(p.culture<0)halt("unknown culture in plot",row);
    Record r;r.culture=p.culture;r.seed=p.seed;r.g.nx=r.g.nz=2;r.g.x0=-p.W/2;r.g.z0=-p.D/2;r.g.step=p.W;r.g.deep=p.D;r.g.h={float(g[0]),float(g[1]),float(g[2]),float(g[3])};Quarter q;Site s(kit,r,q);s.level=0;raise(s,p);return q.copies;
}
inline std::vector<Copy> dwelling(HouseKit& kit,unsigned row){
    static const std::vector<Life> all=lives(need("PERI_CIV_STYLES"));if(row>=all.size())halt("no dwelling",row);Hearth h(kit,all[row].seed);Copy c;c.part=kit.lib.f.add(h.make(all[row]));c.u={1,0,0};c.v={0,1,0};c.w={0,0,1};return {c};
}
inline std::vector<Copy> moonhouse(HouseKit& kit,unsigned row){
    static const std::vector<Moonlot> all=moonlots(need("PERI_CIV_MOON"));if(row>=all.size())halt("no moon lot",row);Copy c;c.part=kit.lib.f.add(Moonhouse(kit,all[row]).make());c.u={1,0,0};c.v={0,1,0};c.w={0,0,1};return {c};
}
inline std::vector<Copy> freshBlock(HouseKit& kit,unsigned row){
    static const auto all=fresh::orders(need("PERI_CIV_FRESHFILE"));if(row>=all.size())halt("no fresh block",row);static auto ready=fresh::everybody(all);civ::Part p;p.solid=ready[row].empty()?fresh::bodies(all[row]):std::move(ready[row]);ready[row].clear();civ::Part g_=glass::take<std::vector<Solid>,civ::Part>(p.solid);Copy c;c.part=kit.lib.f.add(std::move(p));if(!g_.solid.empty()){glass::layer()[c.part]=kit.lib.f.add(std::move(g_));++kit.lib.later;}home_rooms::bulbsFrom(c.part,all[row].kind+std::to_string(int(all[row].plot.streets))+"-"+std::to_string(all[row].seed)+"-"+std::to_string(all[row].plot.sx)+"-"+std::to_string(all[row].plot.sz)+"-"+std::to_string(all[row].plot.low));c.u={1,0,0};c.v={0,1,0};c.w={0,0,1};return {c};
}
inline std::vector<Copy> pieces(HouseKit& kit,const std::string& name,P at,double spin,double size,unsigned seed){
    if(name=="quarter"){Record r;r.culture=int(seed/1000);r.seed=seed%1000;if(r.culture>=Cultures)return {};r.g=ground(need("PERI_CIV_SITE"));Quarter q;Site s(kit,r,q);group(s);std::fprintf(stderr,"styles: quarter %s, %zu buildings\n",names[r.culture],q.copies.size());return q.copies;}
    if(name=="street"){Record r;r.culture=int(seed/1000);r.seed=seed%1000;r.g=ground(need("PERI_CIV_SITE"));Quarter q;Site s(kit,r,q);Street(s).make();std::fprintf(stderr,"styles: street %s, %zu parts\n",names[r.culture%Cultures],q.copies.size());return q.copies;}      // monolith, neon, mast; middle of the site
    if(name=="yard"){const auto all=lives(need("PERI_CIV_STYLES"));if(seed>=all.size())halt("no yard",seed);Record r;r.seed=all[seed].seed;r.culture=Cultures;r.g=ground(need("PERI_CIV_SITE"));Quarter q;Site s(kit,r,q);Yard(s,all[seed],at.x,at.z).make();std::fprintf(stderr,"styles: yard, %zu parts\n",q.copies.size());return q.copies;}
    if(name!="plot"&&name!="dwelling"&&name!="moonhouse"&&name!="fresh")return {};
    static std::map<std::pair<HouseKit*,long>,std::vector<Copy>> made;const long key=long(seed)*4+(name=="plot"?1:name=="moonhouse"?2:name=="fresh"?3:0);auto f=made.find({&kit,key});if(f==made.end())f=made.emplace(std::pair{&kit,key},name=="plot"?plot(kit,seed):name=="moonhouse"?moonhouse(kit,seed):name=="fresh"?freshBlock(kit,seed):dwelling(kit,seed)).first;
    std::vector<Copy> r=f->second;const double k=sure::cos(spin),e=sure::sin(spin);const auto t=[&](P v){return P{k*v.x+e*v.z,v.y,k*v.z-e*v.x};};const unsigned id=(unsigned(std::llround(at.x*4))*0x9e3779b1u^unsigned(std::llround(at.z*4))*0x85ebca6bu)>>4;unsigned n=0;
    for(Copy& c:r){c.at=at+t(c.at)*size;c.u=t(c.u);c.v=t(c.v);c.w=t(c.w);c.sx*=size;c.sy*=size;c.sz*=size;c.seed=(id+n++)*2654435761u;c.house=0x20000000u|(id*2u&0x1ffffffeu)|1u;}return r;
}
}
