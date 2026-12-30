#pragma once
// Fingerprint of a house: every number of every part it is made of, through all levels. Include after house_at.hpp.
//   const Marks marks(kit.lib.f);                 once, about as long as reading the library through
//   marks(kit.own(lot))                           bits of the house in its own frame: must be equal in every picture and on every worker
// Copies that were already put into a picture carry rounding of their place, so always take own(), never at().
namespace civ {
struct Print {uint64_t h=1469598103934665603ull;void add(uint64_t v){h=(h^v)*1099511628211ull;h^=h>>29;}void add(double v){if(v==0)v=0;uint64_t u=0;static_assert(sizeof u==sizeof v,"");const unsigned char* a=reinterpret_cast<const unsigned char*>(&v);for(int i=0;i<8;++i)u|=uint64_t(a[i])<<(8*i);add(u);}void add(int v){add(uint64_t(uint32_t(v)));}void add(P p){add(p.x);add(p.y);add(p.z);}};
struct Marks {
    std::vector<uint64_t> part;
    void copy(Print& p,const Copy& c)const{p.add(part[size_t(c.part)]);p.add(c.at);p.add(c.u);p.add(c.v);p.add(c.w);p.add(c.sx);p.add(c.sy);p.add(c.sz);p.add(int(c.seed));p.add(c.dress);p.add(int(c.house));}
    explicit Marks(const Forest& f){for(const Part& q:f.part){Print p;for(const Solid& s:q.solid){p.add(int(s.kind));p.add(s.mat);p.add(s.c);p.add(s.h);p.add(s.u);p.add(s.v);p.add(s.w);for(double v:s.s)p.add(v);}for(const Copy& c:q.copy)copy(p,c);for(const Bed& b:q.bed){p.add(b.at);p.add(b.hx);p.add(b.hz);p.add(b.soil);}part.push_back(p.h);}}      // a part only holds copies of parts before it
    uint64_t operator()(const std::vector<Copy>& own)const{Print p;for(const Copy& c:own)copy(p,c);return p.h;}
};
}
