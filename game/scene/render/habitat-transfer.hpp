#pragma once
#include "habitat-rays.hpp"
#include <memory>
#include <mutex>

namespace peri::metropolis::paging {
// Cache *geometry*, never a previous exposure. A transport packet is a
// static first contact plus every lot that may put a moving or finer
// surface in front of it. Exact validation precedes reuse; fresh stellar
// visibility, coatings, local light and atmosphere follow on every call.
struct Transfer {
    using Surface=colonies::Surface;
    static uint64_t identity(){
        static std::atomic<uint64_t> next{1};
        return next.fetch_add(1,std::memory_order_relaxed);
    }
    struct Lot {unsigned id,level,end;};
    struct Record {
        uint64_t city;
        V start,direction;
        F depth;
        Surface hit;
        F owner=-1.f;
        std::vector<Lot> lots;
        std::vector<unsigned> shoots;
        Record(uint64_t city,V p,V d,F depth):city(city),start(p),direction(d),depth(depth),hit(depth){}
    };
    struct Slot {
        std::mutex guard;
        std::array<std::shared_ptr<const Record>,4> values;
        unsigned next=0;
    };
    template<class Atlas>
    static F cast(const Atlas& atlas,Surface& hit,V p,V d){
        // Fixed-size, process-wide budget. Even reusing a library address
        // after a world change cannot resurrect its old transport.
        static Slot slots[4096];
#ifdef PERI_TRANSFER_STATS
        struct Metrics {
            std::atomic<unsigned> shots{0},hits{0},invalid{0};
            ~Metrics(){std::printf("Records %u hits %u invalid %u\n",shots.load(),hits.load(),invalid.load());}
        };
        static Metrics metrics;
        metrics.shots.fetch_add(1,std::memory_order_relaxed);
#endif
        auto bits=[](F v){unsigned u;std::memcpy(&u,&v,sizeof u);return u;};
        unsigned h=bits(p.x)*0x9e3779b9u+bits(p.y)*0x85ebca6bu+bits(p.z)*0xc2b2ae35u+
                   bits(d.x)*0xd6e8feb9u+bits(d.y)*0xe6546b64u+bits(d.z);
        h=(h^(h>>16))*0x7feb352du;
        auto& slot=slots[h>>20];
        std::shared_ptr<const Record> known;
        {
            std::lock_guard<std::mutex> hold(slot.guard);
            for(const auto& item:slot.values)if(item&&item->city==atlas.library.identity&&
                    !std::memcmp(&item->depth,&hit.t,sizeof(F))&&
                    !std::memcmp(&item->start,&p,sizeof(V))&&!std::memcmp(&item->direction,&d,sizeof(V))){
                known=item;break;
            }
        }
        auto city=atlas.library.identity;
        V reciprocal=Atlas::reciprocal(d);
        F coarse(0);
        auto evaluate=[&](const Record& r,bool validate){
            hit=r.hit;F owner=r.owner;
            F weight(0);
            unsigned cursor=0;
            for(auto lot:r.lots){
                float alpha=0;
                const auto& page=atlas.get(lot.id,false,&alpha);
                if(validate&&page.level!=lot.level)return false;
                if(page.structure||cursor<lot.end){
                    F before=hit.t;
                    V local=p-V(atlas.city.feet[lot.id].base);
                    const auto& leaves=page.first()->mesh.leaves;
                    while(cursor<lot.end)hit.sample<true,true,true>(leaves[r.shoots[cursor++]],d,local);
                    if(page.structure)Atlas::template layer<true,true>(page,hit,local,d,reciprocal);
                    owner=sel(hit.t<before,F(float(lot.id)),owner);
                }
                if(alpha>0.f)weight=sel(absF(owner-float(lot.id))<.5f,F(alpha),weight);
            }
            auto faded=hit.origin<0;
            coarse=mask(weight,faded);
            hit.origin=sel(faded,-1.f-hit.origin,hit.origin);
            return true;
        };
        F depth=hit.t;
        bool reuse=known&&evaluate(*known,true);
        if(reuse){
#ifdef PERI_TRANSFER_STATS
            metrics.hits.fetch_add(1,std::memory_order_relaxed);
            static const bool verify=std::getenv("PERI_TRANSFER_VERIFY")!=nullptr;
            if(!verify)return coarse;
#else
            return coarse;
#endif
        }
        auto record=std::make_shared<Record>(city,p,d,depth);
        auto& ray=record->hit;
        const auto& index=atlas.city;
        if(index.tree.empty())return F(0);
        unsigned stack[48],n=0,j=0;
        for(;;){
            const auto& node=index.tree[j];
            if(Atlas::meets(node.box,p,reciprocal,ray.t)){
                if(node.count>=8){
                    unsigned right=(node.count-8)>>1;
                    float split=0;std::memcpy(&split,&node.end,sizeof split);
                    bool high=(node.count&1?p.x.v[0]:p.z.v[0])>=split;
                    stack[n++]=high?j+1:right;
                    j=high?right:j+1;
                    continue;
                }
                for(unsigned k=0;k<node.count;k++){
                    unsigned id=index.address[node.end+k];
                    const auto& footprint=index.feet[id];
                    if(!Atlas::meets(footprint.box,p,reciprocal,ray.t))continue;
                    const auto& page=atlas.get(id);
                    F before=ray.t;
                    Atlas::template layer<true,true,true>(*page.first(),ray,p-V(footprint.base),d,reciprocal,&record->shoots);
                    record->owner=sel(ray.t<before,F(float(id)),record->owner);
                    record->lots.push_back({id,page.level,unsigned(record->shoots.size())});
                }
            }
            if(!n)break;
            j=stack[--n];
        }
#ifdef PERI_TRANSFER_STATS
        if(reuse&&(known->lots.size()!=record->lots.size()||known->shoots!=record->shoots||
                std::memcmp(&known->hit,&record->hit,offsetof(Surface,grove))||
                std::memcmp(&known->owner,&record->owner,sizeof(F))))
            metrics.invalid.fetch_add(1,std::memory_order_relaxed);
#endif
        evaluate(*record,false);
        if(record->lots.capacity()<=128&&record->shoots.capacity()<=256){
            std::lock_guard<std::mutex> hold(slot.guard);
            for(auto& value:slot.values)if(known&&value==known){value=std::move(record);return coarse;}
            slot.values[slot.next++&3]=std::move(record);
        }
        return coarse;
    }
};
}
