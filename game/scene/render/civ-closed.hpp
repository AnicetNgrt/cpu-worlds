#pragma once
// Sun shadow of houses as closed blocks, for points far away. (shadowkeep, ac1fd94e49f5e7997.)  Only what a shadow ray meets changes; what is seen always stays the real house.
//   PERI_CIV_CLOSED=1  outline: every body one box over its cores, from the roof to the ground under the lot. Shuts arcades and passages too: the worst case
//   PERI_CIV_CLOSED=2  cores: the kit's own closed blocks; foundations and open bases stay real; balconies, awnings, pipes are gone
//   PERI_CIV_CLOSED=3  mix: outline for ordinary houses; courts, passages, arcades, posts and terraces stay real as a whole
//   PERI_CIV_CLOSED_FROM=METRES  only for points at least this far from the eye (0: everywhere)
// A point's own house: a block that contains the point never counts; every house whose bounds contain it is asked as it really is. So courts, loggias and balconies shade their own house as before.
// Unset or 0: nothing is made and nothing is asked. Made once with the town, never changed afterwards.
#include "house_at.hpp"
#include <cstdlib>
#include <unordered_map>
namespace civcity {
namespace closed {
using civ::P;using civ::Solid;using civ::Copy;using civ::Part;using civ::Box3;
enum Sort {Passage,Court,OnArcade,OnPosts,OnTerraces,Ordinary,Sorts};
inline double setting(const char* name){const char* p=std::getenv(name);return p?std::atof(p):0;}
struct Town {
    struct House {std::vector<Copy> copy;Box3 box;double low=0;int sort=Ordinary,part=-1;};
    int way=int(setting("PERI_CIV_CLOSED"));double from=setting("PERI_CIV_CLOSED_FROM");int root=-1;size_t plain=0;std::vector<House> house;std::unordered_map<long long,std::vector<int>> at;
    static long long cell(double x,double z){return (long long)std::floor(x/16)*1000003+(long long)std::floor(z/16);}
    void add(const civ::HouseKit& kit,const std::vector<Copy>& built,double low,int base){
        if(!way)return;House h;h.copy=built;h.low=low;h.box=kit.bounds(built);h.sort=base==civ::Bases::Arcade?OnArcade:base==civ::Bases::Pilotis?OnPosts:base==civ::Bases::Terraces?OnTerraces:Ordinary;
        for(const Copy& c:built)if(const auto t=kit.kit.which.find(c.part);t!=kit.kit.which.end()){if(t->second>=kit.kit.gates)h.sort=Passage;else if(t->second>=kit.kit.yards&&h.sort!=Passage)h.sort=Court;}
        house.push_back(std::move(h));
    }
    void make(civ::HouseKit& kit,int town_){
        if(!way)return;const Part town=kit.lib.f.part[size_t(town_)];Part n;n.solid=town.solid;plain=town.solid.size();
        std::vector<int> of(town.copy.size(),-1);size_t h=0,k=0;                  // the town's copies stand in the order in which the houses came, other things between them
        for(size_t i=0;i<town.copy.size()&&h<house.size();++i){const Copy& a=town.copy[i];const Copy& b=house[h].copy[k];if(a.part!=b.part||a.seed!=b.seed||a.at.x!=b.at.x||a.at.y!=b.at.y||a.at.z!=b.at.z)continue;of[i]=int(h);if(++k==house[h].copy.size())++h,k=0;}
        if(h!=house.size()){std::fprintf(stderr,"PERI_CIV_CLOSED: only %zu of %zu houses found again\n",h,house.size());std::exit(3);}
        for(size_t i=0;i<town.copy.size();++i){
            const Copy& c=town.copy[i];if(of[i]<0){n.copy.push_back(c);continue;}
            const House& o=house[size_t(of[i])];const auto t=kit.kit.which.find(c.part);const bool body=t!=kit.kit.which.end();
            if((way==3&&o.sort!=Ordinary)||(way==2&&!body)){n.copy.push_back(c);continue;}if(!body)continue;                 // outline: the box reaches down through the base
            const auto put=[&](P lo,P hi,bool down){Solid s;s.kind=civ::Box;s.mat=civ::Granite;s.u=c.u;s.v=c.v;s.w=c.w;const P m=(lo+hi)*.5,e=(hi-lo)*.5;s.c=c.at+c.u*(m.x*c.sx)+c.v*(m.y*c.sy)+c.w*(m.z*c.sz);s.h={e.x*c.sx,e.y*c.sy,e.z*c.sz};
                if(down){const double top=s.c.y+s.h.y,low=std::min(o.low,s.c.y-s.h.y);s.c.y=(top+low)/2;s.h.y=(top-low)/2;}n.solid.push_back(s);};
            const civ::House& type=kit.kit.type[size_t(t->second)];
            if(type.core.empty()){if(way==2)n.copy.push_back(c);else{const Box3 b=kit.lib.f.part[size_t(c.part)].box;put(b.lo,b.hi,true);}continue;}
            if(way==2){for(const auto& q:type.core)put(q.c-q.h,q.c+q.h,false);continue;}
            Box3 all;for(const auto& q:type.core)all.add(q.c-q.h,q.c+q.h);all.hi.y=std::max(all.hi.y,type.top);put(all.lo,all.hi,true);
        }
        const size_t boxes=n.solid.size()-plain,left=n.copy.size();root=kit.lib.f.add(std::move(n));size_t count[Sorts]={};
        for(size_t i=0;i<house.size();++i){House& o=house[i];++count[o.sort];Part own;own.copy=std::move(o.copy);o.copy.clear();o.part=kit.lib.f.add(std::move(own));for(double x=std::floor(o.box.lo.x/16)*16;x<=o.box.hi.x+.05;x+=16)for(double z=std::floor(o.box.lo.z/16)*16;z<=o.box.hi.z+.05;z+=16)at[cell(x+8,z+8)].push_back(int(i));}
        std::fprintf(stderr,"PERI_CIV_CLOSED=%d: %zu houses (passage %zu, court %zu, arcade %zu, posts %zu, terraces %zu, ordinary %zu), %zu boxes, %zu copies stay, from %.0f m\n",way,house.size(),count[0],count[1],count[2],count[3],count[4],count[5],boxes,left,from);
    }
    const Solid* boxes(const civ::Forest& f)const{return f.part[size_t(root)].solid.data()+plain;}
    const Solid* end(const civ::Forest& f)const{return f.part[size_t(root)].solid.data()+f.part[size_t(root)].solid.size();}
    // Of the rays still open, those that the real houses around the point let through as well.
    unsigned own(const civ::Forest& f,P p,const P* way_,unsigned open,double far)const{
        const auto near=at.find(cell(p.x,p.z));if(near==at.end())return open;
        for(int i:near->second){const House& h=house[size_t(i)];const Box3& b=h.box;if(!(p.x>b.lo.x-.05&&p.y>b.lo.y-.05&&p.z>b.lo.z-.05&&p.x<b.hi.x+.05&&p.y<b.hi.y+.05&&p.z<b.hi.z+.05))continue;
            for(unsigned g=open;g;g&=g-1){const int j=__builtin_ctz(g);civ::Found w;w.t=far;if(f.trace(h.part,p,way_[j],1e-3,w,true))open&=~(1u<<j);}}
        return open;
    }
};
}
}
