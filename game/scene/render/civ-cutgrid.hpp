#pragma once
// Which cuts into the land can matter at a point: a grid of 2 m made once when the place is read, instead of going through all cuts of 16 m.
// The answer is the same to the last bit: Place::cut takes a minimum and a maximum over the cuts that cover the point, with the same formula; left out
// are only cuts that do not reach the cell, and cuts that another one, covering the whole cell, always beats in both. PERI_CIV_CUTGRID=1.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
namespace civcity {
struct CutGrid {
    static constexpr double wide=2;
    struct Slot {std::int64_t key=INT64_MIN;int from=0,count=0;};
    std::vector<Slot> slot;std::vector<int> id;size_t mask=0,cells=0;
    static std::int64_t key(double x,double z){return std::int64_t((std::uint64_t(std::uint32_t(std::int32_t(std::floor(x/wide))))<<32)|std::uint32_t(std::int32_t(std::floor(z/wide))));}
    static size_t mix(std::int64_t k){std::uint64_t h=std::uint64_t(k)*0x9E3779B97F4A7C15ull;return size_t(h^h>>29);}
    const Slot* find(double x,double z)const{if(slot.empty())return nullptr;const std::int64_t k=key(x,z);for(size_t i=mix(k)&mask;;i=(i+1)&mask){const Slot& s=slot[i];if(s.key==k)return &s;if(s.key==INT64_MIN)return nullptr;}}
    template<class Cut> void set(const std::vector<Cut>& cuts){
        struct Pair {std::int64_t key;int id;};std::vector<Pair> all;constexpr double r=wide/2,edge=.01,hair=1e-6;
        const auto middle=[](std::int64_t k,double& x,double& z){x=(double(std::int32_t(std::uint32_t(std::uint64_t(k)>>32)))+.5)*wide;z=(double(std::int32_t(std::uint32_t(k)))+.5)*wide;};
        for(size_t i=0;i<cuts.size();++i){
            const Cut& c=cuts[i];const double u=std::abs(c.ax),v=std::abs(c.az),ex=u*c.hx+v*c.hz+edge,ez=v*c.hx+u*c.hz+edge,far=r*(u+v)+edge;
            for(double x=std::floor((c.x-ex)/wide)*wide;x<=c.x+ex;x+=wide)for(double z=std::floor((c.z-ez)/wide)*wide;z<=c.z+ez;z+=wide){
                const double p=x+r-c.x,q=z+r-c.z;if(std::abs(p*c.ax+q*c.az)<=c.hx+far&&std::abs(q*c.ax-p*c.az)<=c.hz+far)all.push_back({key(x+r,z+r),int(i)});}
        }
        std::sort(all.begin(),all.end(),[](const Pair& a,const Pair& b){return a.key!=b.key?a.key<b.key:a.id<b.id;});
        cells=0;for(size_t i=0;i<all.size();++i)cells+=!i||all[i].key!=all[i-1].key;size_t size=16;while(size<cells*2)size*=2;slot.assign(cells?size:0,{});mask=size-1;id.clear();
        struct Range {double low,high,under,above;};std::vector<Range> range;std::vector<int> kept;
        for(size_t a=0,b;a<all.size();a=b){
            b=a;while(b<all.size()&&all[b].key==all[a].key)++b;double x,z;middle(all[a].key,x,z);double floor_=1e300,roof=-1e300;range.clear();
            for(size_t i=a;i<b;++i){
                const Cut& c=cuts[size_t(all[i].id)];const double p=x-c.x,q=z-c.z,s=p*c.ax+q*c.az,w=q*c.ax-p*c.az,far=r*(std::abs(c.ax)+std::abs(c.az))+hair;
                const double s0=std::max(-c.hx,s-far),s1=std::min(c.hx,s+far),t0=c.tilt*s0,t1=c.tilt*s1;const Range g{c.y+std::min(t0,t1)-hair,c.y+std::max(t0,t1)+hair,c.y+std::min(t0,t1)+c.over-hair,c.y+std::max(t0,t1)+c.over+hair};
                range.push_back(g);if(std::abs(s)+far<=c.hx&&std::abs(w)+far<=c.hz){floor_=std::min(floor_,g.high);roof=std::max(roof,g.under);}      // covers all of the cell
            }
            kept.clear();for(size_t i=a;i<b;++i){
                const Range& g=range[i-a];if(g.low>floor_&&g.above<roof)continue;const Cut& c=cuts[size_t(all[i].id)];
                bool twin=false;for(int k:kept){const Cut& e=cuts[size_t(k)];if(e.x==c.x&&e.z==c.z&&e.ax==c.ax&&e.az==c.az&&e.hx==c.hx&&e.hz==c.hz&&e.y==c.y&&e.tilt==c.tilt&&e.over==c.over){twin=true;break;}}
                if(!twin)kept.push_back(all[i].id);}
            size_t k=mix(all[a].key)&mask;while(slot[k].key!=INT64_MIN)k=(k+1)&mask;slot[k]={all[a].key,int(id.size()),int(kept.size())};id.insert(id.end(),kept.begin(),kept.end());
        }
        id.shrink_to_fit();
    }
    size_t bytes()const{return slot.size()*sizeof(Slot)+id.size()*sizeof(int);}
};
}
