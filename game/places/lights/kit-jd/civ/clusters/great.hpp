#pragma once
// The city's great works as copies in the house kit's own forest: everything an engine needs from this folder.
//   HouseKit kit(1);                                 the engine's own kit, NOT const: the works add their parts to kit.lib.f, once, at start
//   Great great(kit,"works.txt","bridges.txt");                    builds all works of the plan
//   for(auto& w:great.work) ...                      w.name, w.at (origin in the plan's chart: x east, y height, z = minus the plan's z), w.yaw, w.piece
//   great.at(i,where,spin)                           the copies of work i, its origin put at `where`; spin: turn of the city's chart against the plan's (0 if both look north)
// Put the copies into the same tree as the houses. They then have light, shadow, materials and house numbers like every house.
// The same shape is used at every distance: no other far form, so nothing can pop. Parts smaller than a pixel may be left out by box size.
#include "clusters.hpp"
#include "l1-clusters.hpp"
#include "l3-clusters.hpp"
#include <array>
#include <map>
namespace civ {
struct Great {
    struct Piece {Copy copy;Box3 box;};                       // box: around everything the copy can show, in the work's own frame
    struct Work {std::string name;P at;double yaw=0;std::vector<Piece> piece;Box3 box;int houses=0;};
    HouseKit& kit;std::vector<Work> work;
    // The skeleton's own solids are cut into parts by place, so that every part has a tight box.
    Great(HouseKit& k,const char* file,const char* bridges=nullptr,double cell=48):kit(k){
        Clusters c(kit);const auto cut=[&](int part,Work w){const Part all=kit.lib.f.part[size_t(part)];
            std::map<std::array<int,3>,std::vector<Solid>> in;for(const Solid& s:all.solid){const auto q=[&](double v){return int(std::floor(v/cell));};in[{q(s.c.x),q(s.c.y),q(s.c.z)}].push_back(s);}
            const auto put=[&](const Copy& q){const Box3 b=kit.lib.f.bounds(q);w.piece.push_back({q,b});w.box.add(b.lo,b.hi);};
            for(auto& e:in){Build b;b.all=std::move(e.second);const int id=kit.lib.f.add(b.take());Copy q;q.part=id;q.u={1,0,0};q.v={0,1,0};q.w={0,0,1};put(q);}
            if(!all.bed.empty()){Build b;b.beds=all.bed;b.box(0,.001,0,.001,0,.001,Dark);const int id=kit.lib.f.add(b.take());Copy q;q.part=id;q.u={1,0,0};q.v={0,1,0};q.w={0,0,1};w.piece.push_back({q,kit.lib.f.bounds(q)});}      // the planting places, for nature's side
            for(const Copy& q:all.copy)put(q);work.push_back(std::move(w));};
        const char* pick=std::getenv("PERI_CLUSTERS_LADDER");
        const bool fresh=pick&&*pick=='3',third=pick&&*pick=='4';    // CLUSTERS_LADDER=3: LADDER number 1, CLUSTERS_LADDER=4: LADDER number 3 (frozen-ladder-3). Without it everything is as it was
        size_t number=0;
        for(const Plan& p:plans(file)){
            const int before=c.houses;
            int part,houses;
            if(fresh&&std::string(c.name(p))=="LADDER"){
                ladder1::Clusters l(kit);
                part=l.make(ladder1::plans(file).at(number));
                houses=l.houses;
            }else if(third&&std::string(c.name(p))=="LADDER"){
                ladder3::Clusters l(kit);
                part=l.make(ladder3::plans(file).at(number));
                houses=l.houses;
            }else{
                part=c.make(p);
                houses=c.houses-before;
            }
            ++number;
            Work w;
            w.name=c.name(p);
            w.at={p.cx,p.under,-p.cz};
            w.yaw=p.yaw;
            w.houses=houses;
            cut(part,std::move(w));
        }
        if(bridges){int n=0;for(const Clusters::Span& s:Clusters::spans(bridges)){const int before=c.houses,part=c.make(s);Work w;w.name="BRIDGE"+std::to_string(++n);w.at=s.at;w.yaw=s.yaw;w.houses=c.houses-before;cut(part,std::move(w));}}
    }
    std::vector<Copy> at(int i,P where,double spin=0)const{const Work& w=work[size_t(i)];const double c=std::cos(w.yaw+spin),s=std::sin(w.yaw+spin);const auto turn=[&](P q){return P{c*q.x+s*q.z,q.y,c*q.z-s*q.x};};std::vector<Copy> r;r.reserve(w.piece.size());for(const Piece& e:w.piece){Copy q=e.copy;q.at=where+turn(q.at);q.u=turn(q.u);q.v=turn(q.v);q.w=turn(q.w);r.push_back(q);}return r;}
};
}
