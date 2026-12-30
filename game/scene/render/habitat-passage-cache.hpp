#pragma once
#include "habitat-pages.hpp"
#include <cstring>
#include <list>
#include <unordered_map>

namespace peri::metropolis::paging {
// Parcel pages keep transformed traversal records. Local lighting requires
// the authored double centres instead, before the final shift to this
// observer's eye. Keep only the actual nearby recipes in a bounded bank.
struct LampForms {
    struct Entry {
        Parcel parcel;
        int identity=0,after=0;
        double focal=0.,range=0.;
        std::vector<colonies::Form> parts;
        Entry(const Parcel& lot,const yard::Kit& before):identity(before.identity),focal(before.focal){
            std::memcpy(&parcel,&lot,sizeof(parcel));
            yard::Kit kit;
            kit.identity=identity;
            kit.focal=focal;
            developSite(kit,parcel);
            after=kit.identity;
            range=kit.focal;
            parts=std::move(kit.parts);
        }
        size_t bytes()const{return sizeof(*this)+parts.capacity()*sizeof(colonies::Form);}
        bool same(const Parcel& lot,const yard::Kit& before)const{
            // Different padding can produce a harmless cache miss. Equal
            // keys require equal bits of every dimension and all metadata.
            return identity==before.identity&&focal==before.focal&&
                   std::memcmp(&lot,&parcel,sizeof(lot))==0;
        }
    };
    using Ptr=std::shared_ptr<const Entry>;
    using Order=std::list<std::pair<uint64_t,Ptr>>;
    static constexpr size_t budget=32u<<20;
    std::mutex guard;
    Order recent;
    std::unordered_map<uint64_t,Order::iterator> known;
    size_t bytes=0;
    Ptr find(uint64_t key,const Parcel& lot,const yard::Kit& before){
        auto it=known.find(key);
        if(it==known.end()||!it->second->second->same(lot,before))return {};
        recent.splice(recent.end(),recent,it->second);
        return it->second->second;
    }
    Ptr read(const Parcel& lot,const yard::Kit& before){
        const auto key=lot.seed+lot.detail*0x9e3779b97f4a7c15ull;
        {
            std::lock_guard<std::mutex> hold(guard);
            if(auto old=find(key,lot,before))return old;
        }
        auto item=std::make_shared<const Entry>(lot,before);
        size_t size=item->bytes();
        if(size>budget)return item;
        std::lock_guard<std::mutex> hold(guard);
        if(auto old=find(key,lot,before))return old;
        if(auto it=known.find(key);it!=known.end()){
            bytes-=it->second->second->bytes();
            recent.erase(it->second);
            known.erase(it);
        }
        while(bytes+size>budget||known.size()>=1024){
            bytes-=recent.front().second->bytes();
            known.erase(recent.front().first);
            recent.pop_front();
        }
        known.emplace(key,recent.emplace(recent.end(),key,item));
        bytes+=size;
        return item;
    }
    static Ptr get(const Parcel& lot,const yard::Kit& before){
        static LampForms bank;
        return bank.read(lot,before);
    }
};
}

