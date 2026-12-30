#pragma once
#include "habitat-rays.hpp"
#include <atomic>
#include <memory>

namespace peri::metropolis {
// A small, frame-owned directory of exact casting primitives. A key
// addresses a light face and a one-metre cube in the receiver grid.
// Cache candidates, never a visibility or a radiance sample. Walking,
// rotating or changing the worker layout cannot drag a shadow with it.
struct LightBeams {
    using Tree=yard::paths::Tree;
    using Primitive=colonies::Primitive;
    using Scene=yard::paths::Scene;
    using Pt=colonies::Pt;
    static constexpr unsigned order=15,buckets=1u<<order,capacity=262144,limit=112;
    struct Slot {
        std::atomic<uint64_t> tag{0};
        unsigned first;
        uint16_t count;
        std::atomic<uint16_t> hits{0};
        const Tree *fixed,*actors;
    };
    Slot slots[buckets];
    struct Caster {
        const Primitive* body;
        Vec normal;
        float plane;
    };
    Caster leaves[capacity];
    std::atomic<unsigned> next{0};

    // Clip a linearly changing interval to [-radius,radius] over the
    // segment 0..1. At t=0 it encloses the receiver cell. At t=1 it
    // encloses the actual planar aperture. All blockers intersecting
    // any ray between them survive this test.
    struct Span {
        float near=0,far=1;
        bool plane(float a,float b){
            if(a>0){
                if(b>0)return false;
                near=std::max(near,a/(a-b));
            }else if(b>0)far=std::min(far,a/(a-b));
            return near<=far;
        }
        bool slab(float a,float b,float lo,float hi,float r,float s){
            return plane((a-hi)-r,(b-hi)-s)&&plane((lo-a)-r,(lo-b)-s);
        }
    };
    struct Corridor {
        Vec from,to,u,v,e;
        float half,pad;
        bool meets(const yard::paths::Range& box)const{
            Span line;
            return line.slab(from.x,to.x,box.low.x,box.high.x,half,e.x)&&
                   line.slab(from.y,to.y,box.low.y,box.high.y,half,e.y)&&
                   line.slab(from.z,to.z,box.low.z,box.high.z,half,e.z);
        }
        bool solid(const Primitive& b,Caster& caster)const{
            Span line;
            caster={&b,{0,0,0},1.f};
            float best=-half;
            struct Face { Vec n;float a,h,r; };
            Face rect[6];unsigned count=0;
            auto along=[&](Vec n){
                auto dot=[&](Vec p){return p.x*n.x+p.y*n.y+p.z*n.z;};
                auto local=[&](Vec p){return (p.x-b.p.x)*n.x+(p.y-b.p.y)*n.y+(p.z-b.p.z)*n.z;};
                float r=std::abs(n.x)+std::abs(n.y)+std::abs(n.z);
                float a=local(from),z=local(to),span=std::abs(dot(u))+std::abs(dot(v))+pad*r;
                if(!line.slab(a,z,-1.f,1.f,half*r,span))return false;
                {
                    rect[count++]={n,a-1.f,z-1.f-span,r};
                    rect[count++]={{-n.x,-n.y,-n.z},-a-1.f,-z-1.f-span,r};
                }
                // A receiver voxel often contains its own pavement
                // or wall. Preselect a plane beyond which the entire
                // lens is visible past this particular solid. One dot
                // then suffices for the many rays leaving that face.
                float sign=std::copysign(1.f,z);
                if(std::abs(z)>1.f+span&&a*sign-1.f>best*r){
                    best=(a*sign-1.f)/r;
                    caster.normal={n.x*sign,n.y*sign,n.z*sign};
                    caster.plane=dot(b.p)*sign+1.f+pad*r;
                }
                return true;
            };
            if(!along(b.u)||!along(b.v)||!along(b.w))return false;
            {
                // If a ray meets the body, each local supporting plane
                // obeys a + s h <= 0 with s=t/(1-t), h measured at the
                // lens. A positive h supplies an upper bound and a
                // negative h a lower bound. Pairing the bounds yields
                // linear separating planes in the receiver coordinates.
                for(unsigned i=0;i<6;i++)if(rect[i].h>0){
                    for(unsigned j=0;j<6;j++)if(rect[j].h<0&&i/2!=j/2){
                        auto& a=rect[i];auto& bnd=rect[j];
                        float x=-bnd.h,y=a.h;
                        Vec n{a.n.x*x+bnd.n.x*y,a.n.y*x+bnd.n.y*y,a.n.z*x+bnd.n.z*y};
                        float r=std::abs(n.x)+std::abs(n.y)+std::abs(n.z);
                        float allowance=pad*(a.r*x+bnd.r*y);
                        float d=a.a*x+bnd.a*y-allowance;
                        if(d<=best*r)continue;
                        if(d>half*r)return false;
                        best=d/r;caster.normal=n;
                        caster.plane=n.x*b.p.x+n.y*b.p.y+n.z*b.p.z+x+y+allowance;
                    }
                }
            }
            return true;
        }
        unsigned collect(const Scene& scene,Caster* out)const{
            unsigned n=0;
            for(auto tree:{scene.architecture,scene.actors})for(;tree;tree=tree->upper){
                for(unsigned i=0;i<tree->nodes.size();){
                    const auto& node=tree->nodes[i];
                    if(!meets(node.range)){
                        i=node.count?i+1:node.offset;
                        continue;
                    }
                    for(unsigned j=0;j<node.count;j++){
                        const auto& b=tree->leaves[node.offset+j];
                        Caster caster;
                        if(!solid(b,caster))continue;
                        if(n==limit)return limit+1;
                        out[n++]=caster;
                    }
                    ++i;
                }
            }
            return n;
        }
    };
    struct Run {const Caster* list=nullptr;unsigned count=0;bool warm=false;};
    // A broad diffuser emits several rays from one surface point.
    // The local receiver address and illuminated face stay fixed for
    // all angular samples, while the actual blocker paths still vary.
    template<class Lamp>
    static unsigned receiver(const Lamp& l,V p,F side,F live,Vec corner){
        auto lanes=live>.5f;
        const unsigned lane=unsigned(__builtin_ctz(yard::umbra::Table::bits(lanes)));
        V start=p-V(corner);
        F address=floorF(start.x)+256.f*floorF(start.y)+65536.f*floorF(start.z);
        float key=address.v[lane];
        unsigned tier=any(lanes&(absF(address-key)>.5f))?1u:0u;
        if(tier){
            // When a packet straddles a metre boundary it still lies
            // in a small box. Use a second overlapping lattice, indexed
            // by the first receiver. The caster proof grows with it.
            V c(std::floor(start.x.v[lane])+.5f,std::floor(start.y.v[lane])+.5f,
                std::floor(start.z.v[lane])+.5f);
            if(any(lanes&(maxComp(absV(start-c))>1.15f))){
                // Grazing road packets may cover most of a source
                // grid cell. Share that coarser cone where it fits.
                tier=2;
                auto tile=[](float x){return 4.f*std::floor(x*.25f);};
                Vec a{tile(start.x.v[lane]),tile(start.y.v[lane]),tile(start.z.v[lane])};
                if(any(lanes&(maxComp(absV(start-V(a)-V(2.f)))>2.f)))return ~0u;
                key=a.x+256.f*a.y+65536.f*a.z;
            }
        }
        const bool front=side.v[lane]>0;
        if(!l.focus&&any(lanes&(front?(side<0):(side>0))))return ~0u;
        return (tier<<25)|(unsigned(front)<<24)|uint32_t(key);
    }
    template<class Lamp>
    inline Run chart(const Scene& scene,const Lamp& l,unsigned id,unsigned where,
                     V p,F side,V u,F live,Vec corner,V axis,float center,V across,float y){
        if(where==~0u)return {};
        uint64_t tag=(uint64_t(id)+1u)<<27|where;
        auto h=unsigned((tag*0x9e3779b97f4a7c15ull)>>(64-order));
        for(unsigned j=0;j<3;j++){
            auto& bin=slots[(h+j)&(buckets-1)];
            auto saved=bin.tag.load(std::memory_order_acquire);
            if(saved==tag){
                if(scene.architecture!=bin.fixed||scene.actors!=bin.actors||bin.count>limit)return {};
                return {leaves+bin.first,bin.count};
            }
            if(!saved){
                Lamp local=l;
                V mid=V(l.at)+axis*center+across*y;
                local.at={mid.x.v[0],mid.y.v[0],mid.z.v[0]};
                return get(scene,local,id,p,side,u,V(0),live,corner);
            }
        }
        return {};
    }
    // A cold miss and a saturated table both fall back to the same full
    // hierarchy. Simultaneous readers never wait for the owner of a bin.
    template<class Lamp>
    __attribute__((noinline)) Run get(const Scene& scene,const Lamp& l,unsigned id,
                                      V p,F side,V u,V v,F live,Vec corner,bool refine=false){
        auto lanes=live>.5f;
        const unsigned lane=unsigned(__builtin_ctz(yard::umbra::Table::bits(lanes)));
        V start=p-V(corner);
        unsigned where=receiver(l,p,side,live,corner);
        if(where==~0u)return {};
        const unsigned tier=where>>25;
        const bool front=(where&(1u<<24))!=0;
        uint64_t tag=(uint64_t(id)+1u)<<27|where;
        float radius=tier==2?2.f:tier?1.15f:.5f;
        Vec half{};
        // A frequently requested, crowded cone can justify a finer
        // directory entry. The active receivers must all fit in that
        // same half-metre cube. Otherwise use the original proof.
        if(refine){
            auto d=[](float x){return x-std::floor(x)<.5f?-.25f:.25f;};
            V base=V(floorF(start.x),floorF(start.y),floorF(start.z))+V(.5f);
            Vec candidate{d(start.x.v[lane]),d(start.y.v[lane]),d(start.z.v[lane])};
            if(!any(lanes&(maxComp(absV(start-base-V(candidate)))>.25f))){
                radius=.25f;half=candidate;
                tag|=(1ull<<62)|(uint64_t(half.x>0)<<61)|(uint64_t(half.y>0)<<60)|(uint64_t(half.z>0)<<59);
            }else return {};
        }
        auto h=unsigned((tag*0x9e3779b97f4a7c15ull)>>(64-order));
        for(unsigned j=0;j<3;j++){
            auto& bin=slots[(h+j)&(buckets-1)];
            auto saved=bin.tag.load(std::memory_order_acquire);
            if(saved==tag){
                if(scene.architecture!=bin.fixed||scene.actors!=bin.actors)return {};
                bool warm=false;
                // Delay subcell and source splits until enough packets
                // share this view of the same physical aperture.
                // The count can affect work only, never visibility.
                if(!refine&&bin.count>=8&&id<0x80000000u){
                    auto uses=bin.hits.load(std::memory_order_relaxed);
                    warm=uses>=32;
                    if(!warm)bin.hits.fetch_add(1,std::memory_order_relaxed);
                    else if(!tier&&bin.count>=48){
                        auto small=get(scene,l,id,p,side,u,v,live,corner,true);
                        if(small.list)return {small.list,small.count,true};
                    }
                }
                if(bin.count>limit)return {nullptr,0,warm};
                return {leaves+bin.first,bin.count,warm};
            }
            if(saved||!bin.tag.compare_exchange_strong(saved,~uint64_t(0),std::memory_order_relaxed))continue;
            auto point=[&](V a){return Vec{a.x.v[lane],a.y.v[lane],a.z.v[lane]};};
            auto at=[&](float c,float x){return c+(tier==2?4.f*std::floor(x*.25f)+2.f:std::floor(x)+.5f);};
            Vec s=point(start),a=point(u),b=point(v);
            float d=front?l.depth:-l.depth;
            Vec end{l.at.x+d*l.normal.x,l.at.y+d*l.normal.y,l.at.z+d*l.normal.z};
            float pad=.00032f+2.4e-6f*std::max({std::abs(end.x),std::abs(end.y),std::abs(end.z)});
            Corridor cone{{at(corner.x,s.x)+half.x,at(corner.y,s.y)+half.y,at(corner.z,s.z)+half.z},end,a,b,
                {std::abs(a.x)+std::abs(b.x)+pad,std::abs(a.y)+std::abs(b.y)+pad,
                 std::abs(a.z)+std::abs(b.z)+pad},radius+pad,pad};
            Caster temp[limit];
            unsigned n=cone.collect(scene,temp);
            unsigned k=n&&n<=limit?next.fetch_add(n,std::memory_order_relaxed):0;
            if(n<=limit&&k+n<=capacity){
                std::copy_n(temp,n,leaves+k);bin.first=k;
            }else n=limit+1;
            bin.count=n;bin.fixed=scene.architecture;bin.actors=scene.actors;
            bin.tag.store(tag,std::memory_order_release);
            return n<=limit?Run{leaves+k,n}:Run{};
        }
        return {};
    }
};
}
