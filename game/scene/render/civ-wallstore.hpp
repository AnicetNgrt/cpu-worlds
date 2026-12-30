// Grown climbers and hanging shoots, kept by true recent use and limited by BYTES, for all cameras of a worker together.
// Owner: speed agent a4a82a43f56ca54be. Standard library only.
//  - What nobody has asked for in the last two seconds goes first, oldest first. Among walls in use the FARTHEST from any viewer goes first, never the nearest;
//    a wall that is itself the farthest is handed out without being kept. `tight` counts how often walls in use had to go. Whoever draws keeps his wall through its shared_ptr, even after it has been pushed out.
//  - Two threads that want the same wall grow it once: the second waits for that wall alone. Nobody grows under the store's lock.
//  - The picture never depends on what is stored: a missing wall is grown from the same seed and is the same wall.
//  - One picture that needs more than the limit still gets all its walls, but grows some again each time; `again` counts that.
#pragma once
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <list>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <utility>
namespace peri::civ {
template<class Item> class WallStore {
    using Clock=std::chrono::steady_clock;using Time=Clock::time_point;
    static constexpr std::chrono::seconds fresh{2};
    struct Entry {const void* key;std::shared_ptr<const Item> item;size_t bytes=0;bool ready=false,failed=false;float far=0;Time last{};};
    using Row=std::list<std::shared_ptr<Entry>>;                    // front = used last
    std::mutex door;std::condition_variable done;Row row;std::unordered_map<const void*,typename Row::iterator> at;size_t total=0;const size_t limit;
    std::unordered_set<const void*> seen;                           // only while counting
public:
    struct Count {size_t asked=0,grown=0,again=0,out=0,tight=0,most=0,largest=0;} count;const bool counting;
    explicit WallStore(size_t bytes,bool c=false):limit(bytes),counting(c){}
    template<class Grow,class Size> std::shared_ptr<const Item> get(const void* key,Grow grow,Size size,float far=0){       // far: metres from this viewer
        const Time now=Clock::now();
        std::unique_lock<std::mutex> hold(door);
        for(;;){
            if(counting)++count.asked;
            const auto f=at.find(key);if(f==at.end())break;
            row.splice(row.begin(),row,f->second);const std::shared_ptr<Entry> e=*f->second;e->far=now-e->last>fresh?far:std::min(e->far,far);e->last=now;if(e->ready)return e->item;
            done.wait(hold,[&]{return e->ready||e->failed;});if(e->ready)return e->item;      // failed: its thread took it out, this one tries itself
        }
        const auto mine=std::make_shared<Entry>();mine->key=key;mine->far=far;mine->last=now;row.push_front(mine);
        try{at.emplace(key,row.begin());}catch(...){row.pop_front();throw;}
        hold.unlock();
        std::shared_ptr<Item> made;size_t bytes=0;
        try{made=std::make_shared<Item>();grow(*made);bytes=size(*made);}
        catch(...){hold.lock();const auto f=at.find(key);row.erase(f->second);at.erase(f);mine->failed=true;done.notify_all();throw;}
        hold.lock();mine->item=std::move(made);mine->bytes=bytes;mine->ready=true;total+=bytes;
        if(counting){++count.grown;count.again+=!seen.insert(key).second;count.largest=std::max(count.largest,bytes);}
        Row gone;                                                   // freed after the lock
        while(total>limit){
            auto go=row.end();bool used=false;
            for(auto i=row.end();i!=row.begin();){--i;if(!(*i)->ready)continue;if(now-(*i)->last>fresh){go=i;used=false;break;}if(go==row.end()||(*i)->far>(*go)->far){go=i;used=true;}}      // from the back: oldest first
            if(go==row.end())break;
            total-=(*go)->bytes;at.erase((*go)->key);gone.splice(gone.begin(),row,go);++count.out;count.tight+=used;
        }
        count.most=std::max(count.most,total);
        const std::shared_ptr<const Item> answer=mine->item;hold.unlock();done.notify_all();return answer;
    }
    size_t held(){std::lock_guard<std::mutex> hold(door);return total;}
};
// PERI_CIV_WALLS_MB: megabytes for all grown walls and edges together, usual 250.
inline size_t wallBytes(){static const size_t n=[]{const char* q=std::getenv("PERI_CIV_WALLS_MB");const double m=q?std::atof(q):250.;return size_t((m>1?m:1)*1048576.);}();return n;}
}
