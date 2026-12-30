#pragma once
#include "habitat-sight.hpp"
#include "habitat-parcel.hpp"
#include "habitat-rays.hpp"
#include <numeric>
namespace peri::metropolis {
namespace metro {struct Berths;}
// Static lot bounds are shared across cameras and both stars. The city
// surface has one owner for every address. A screen query must not evict
// parcels that may still receive a secondary or a shadow ray.
struct LotIndex {
    using Pt=colonies::Pt;
    using Box=colonies::sight::Box;
    using Bounds=yard::paths::Range;
    using Bundle=colonies::sight::Bundle;
    using Aperture=colonies::Aperture;
    struct Node {Bounds box;unsigned end,count;};
    std::vector<Parcel> lots;
    struct Footprint {Bounds box;Vec base;};
    std::vector<Footprint> feet;
    std::vector<unsigned> address;
    std::vector<Node> tree;
    colonies::sight::Index screen;
    double radius=0;
    // Each permanent parcel has a stable address. A caller can pass a
    // reduced-detail copy of a parcel, so index its full survey by the
    // exact seed and family. Repeated addresses keep the original lookup.
    static constexpr unsigned duplicate=1u<<31;
    std::vector<unsigned> residences;
    mutable std::shared_ptr<const metro::Berths> berths;
    mutable size_t berthBytes=0;
    static unsigned residenceMode(){
        static const unsigned bits=[]{
            const char* p=std::getenv("PERI_RESIDENCES");
            return p?unsigned(std::atoi(p)&3):0u;
        }();
        return bits;
    }
    unsigned addressSlot(const Parcel& q)const{
        auto key=q.seed+uint64_t(unsigned(q.family))*0x9e3779b97f4a7c15ull;
        key=(key^(key>>29))*0xd6e8feb86659fd93ull;
        auto mask=unsigned(residences.size()-1);
        unsigned k=unsigned(key^(key>>32))&mask;
        for(;;k=(k+1)&mask){
            auto code=residences[k];
            if(!code)return k;
            const auto& original=lots[(code&~duplicate)-1];
            if(original.seed==q.seed&&original.family==q.family)return k;
        }
    }
    void indexResidences(){
        residences.clear();berths.reset();berthBytes=0;
        if(!residenceMode()||lots.empty()||lots.size()>=duplicate/2)return;
        size_t n=16;
        while(n<lots.size()+lots.size()/2)n*=2;
        residences.assign(n,0u);
        for(unsigned id=0;id<lots.size();++id){
            const auto& lot=lots[id];
            if(lot.family>=8&&lot.family!=9&&lot.family!=13&&(lot.family!=12||lot.style))continue;
            auto& prev=residences[addressSlot(lot)];
            prev=prev?prev|duplicate:id+1;
        }
    }
    unsigned residence(const Parcel& q)const{
        if(residences.empty())return ~0u;
        unsigned code=residences[addressSlot(q)];
        return code&&!(code&duplicate)?code-1:~0u;
    }


    struct Bearing {double c,s;};
    static Bearing bearing(double yaw){return {std::cos(yaw),std::sin(yaw)};}
    static Box bound(const Parcel& lot){return oriented(lot,bearing(lot.yaw));}
    static Box oriented(const Parcel& lot,const Bearing& axis){
        double x=.5*lot.width,z=.5*lot.depth,y=.5*lot.height;
        // The leading and trailing corners of a six metre feeder may
        // straddle the perpendicular street as its center crosses a bend.
        if(lot.family==9){x+=3.48;z+=1.36;}
        double c=std::abs(axis.c),s=std::abs(axis.s);
        return {{lot.p.x,lot.p.y+y,lot.p.z},{c*x+s*z+.04,y+.04,c*z+s*x+.04},std::sqrt(x*x+y*y+z*z)+.08};
    }
    void build(std::vector<Parcel>&& input){
        lots=std::move(input);
        indexResidences();
        address.resize(lots.size());
        tree.clear();feet.clear();feet.reserve(lots.size());radius=0.;
        std::iota(address.begin(),address.end(),0u);
        std::vector<Box> hull;
        hull.reserve(lots.size());
        for(auto& q:lots){
            hull.push_back(bound(q));
            auto& shape=hull.back();
            feet.push_back({{(shape.mid-shape.half).f(),(shape.mid+shape.half).f()},q.p.f()});
            radius=std::max(radius,hull.back().mid.size()+hull.back().radius);
        }
        // Split the longer axis in the tangent plane. A terminal stores
        // four adjacent addresses. Branches store a split coordinate and
        // pack the right index plus the x/z selector into count.
        tree.reserve(lots.size());
        auto partition=[&](auto& rec,unsigned first,unsigned last)->void{
            auto k=unsigned(tree.size());
            tree.push_back({});
            if(last-first<=4){
                Node& node=tree[k];
                node.end=first;node.count=last-first;
                for(unsigned j=first;j<last;++j){
                    auto& q=hull[address[j]];
                    node.box.add({(q.mid-q.half).f(),(q.mid+q.half).f()});
                }
                return;
            }
            Pt lo{1.e60,0,1.e60},hi=lo*(-1.);
            for(unsigned j=first;j<last;++j){
                Pt p=hull[address[j]].mid;
                lo.x=std::min(lo.x,p.x);hi.x=std::max(hi.x,p.x);
                lo.z=std::min(lo.z,p.z);hi.z=std::max(hi.z,p.z);
            }
            bool x=(hi.x-lo.x)>(hi.z-lo.z);
            unsigned mid=(first+last)/2;
            std::nth_element(address.begin()+first,address.begin()+mid,address.begin()+last,[&](unsigned a,unsigned b){
                double u=x?hull[a].mid.x:hull[a].mid.z,v=x?hull[b].mid.x:hull[b].mid.z;
                return u==v?a<b:u<v;
            });
            auto& split=hull[address[mid]].mid;
            float pivot=float(x?split.x:split.z);
            rec(rec,first,mid);
            auto right=unsigned(tree.size());
            rec(rec,mid,last);
            tree[k].box=tree[k+1].box;tree[k].box.add(tree[right].box);
            tree[k].count=8+2*right+unsigned(x);
            std::memcpy(&tree[k].end,&pivot,sizeof pivot);
        };
        if(!lots.empty())partition(partition,0,unsigned(lots.size()));
        screen.build(unsigned(lots.size()),[&](unsigned i){return hull[address[i]];});
    }
    template<class Emit> void visible(Pt eye,Pt right,Pt up,Pt forward,int w,int h,double tanHalf,Aperture area,Emit emit)const{
        colonies::sight::Field field(eye,right,up,forward,w,h,.5*h/tanHalf,area.cover(w,h),screen.guard);
        // Emit in source order without sorting the visible subset.
        std::vector<uint64_t> seen((lots.size()+63)/64,0);
        screen.query(field,[&](unsigned j){
            unsigned id=address[j];
            seen[id>>6]|=uint64_t(1)<<(id&63);
        });
        for(unsigned j=0;j<seen.size();j++)for(uint64_t f=seen[j];f;f&=f-1)
            emit(64*j+unsigned(__builtin_ctzll(f)));
    }
    // Query a rectangle in the tangent plane of either star. Two
    // unbounded orthographic axes retain every possible shadow caster.
    struct Sweep {
        struct Axis {
            Vec u,v;
            float offset,range;
            Axis(Pt a,double x,double half):u(a.f()),v{std::abs(u.x),std::abs(u.y),std::abs(u.z)},offset(float(x)),range(float(half)){}
        };
        Axis a,b;
        Sweep(Pt u,Pt v,double x,double y,double w,double h):a(u,x,w),b(v,y,h){}
        unsigned mask(const Bundle& node)const{
            auto project=[&](const Axis& axis){
                V p(F(_mm512_load_ps(node.x)),F(_mm512_load_ps(node.y)),F(_mm512_load_ps(node.z)));
                V q(F(_mm512_load_ps(node.a)),F(_mm512_load_ps(node.b)),F(_mm512_load_ps(node.c)));
                return absF(dot(V(axis.u),p)-axis.offset)<dot(V(axis.v),q)+axis.range;
            };
            return yard::umbra::Table::bits(project(a)&project(b));
        }
    };
    template<class Emit> void swept(Pt u,Pt v,double x,double y,double w,double h,Emit emit)const{
        Sweep box(u,v,x,y,w+screen.guard,h+screen.guard);
        screen.query(box,[&](unsigned k){emit(address[k]);});
    }
    size_t bytes()const{
        size_t size=sizeof(*this)+lots.capacity()*sizeof(Parcel)+tree.capacity()*sizeof(Node)+address.capacity()*sizeof(unsigned);
        for(auto& l:screen.levels)size+=l.capacity()*sizeof(Bundle);
        return size+feet.capacity()*sizeof(Footprint)+residences.capacity()*sizeof(unsigned)+berthBytes;
    }
};
}
