// A worker accepts one flight command at a time. renderBeamBegin is the
// serial boundary. Its camera list and simulation epoch stay immutable until
// the last region stripe has completed. Never share strips between epochs.
#pragma once
#include <atomic>
#include <mutex>
#include <optional>
#include <cstring>

namespace peri::staging {
struct Sky {
    Weather weather[5];
    Aurelia giant;
    explicit Sky(const Camera& c):weather{{c,0},{c,1},{c,2},{c,3},{c,4}},giant(c){}
    template<class Optics> explicit Sky(const Optics& chart):
        weather{{chart.camera(0),0},{chart.camera(1),1},{chart.camera(2),2},
                {chart.camera(3),3},{chart.camera(4),4}},giant(chart.camera(1)){}
};
template<class T,bool retain=false> struct alignas(64) Entry {
    std::atomic<bool> ready{false};
    std::mutex guard;
    std::optional<T> data;
    void reset(){ready.store(false,std::memory_order_relaxed);}
    template<class... Args> const T& get(Args&&... args){
        if(!ready.load(std::memory_order_acquire)){
            std::lock_guard<std::mutex> lock(guard);
            if(!ready.load(std::memory_order_relaxed)){
                if constexpr(std::is_same_v<T,Sky>)data.emplace(std::forward<Args>(args)...);
                else if constexpr(retain){
                    // Retain storage, never the projected result. Visit
                    // every physical endpoint again for the new command.
                    if(!data)data.emplace();
                    data->camera(std::forward<Args>(args)...);
                }else data.emplace().camera(std::forward<Args>(args)...);
                ready.store(true,std::memory_order_release);
            }
        }
        return *data;
    }
};
// Keep the orbital charts inside the existing command boundary. The
// solver interval, precise time and exact camera remain immutable until
// all stripes have returned. Rebuild on every new command, even when
// its nominal shutter and camera happen to match the previous command.
inline int orbital(){
    static const int bits=[]{
        const char* p=std::getenv("PERI_SHARE_BELT");
        return p?std::atoi(p)&15:0;
    }();
    return bits;
}
struct Annulus {
    std::optional<ringsim::Ring> ring;
    void camera(const Camera& c){ring.emplace(c);}
};
struct Projection {
    std::unique_ptr<Belt> view;
    void camera(const Camera& c,const ringsim::Ring& model,float density){
        if(!view)view.reset(new Belt);
        view->reset(c,model,density);
        view->indexRows();
    }
};
struct Binary {
    std::unique_ptr<swarm::Field> system;
    void camera(const Camera& c){
        if(!kestrel::timeline.used){system.reset();return;}
        swarm::XYZ eye=swarm::observer(c);
        double distance=eye.length();
        if(swarm::byPixel()?!swarm::Field::visible(c,eye,distance):distance>=5.6e6){system.reset();return;}
        if(!system)system=std::make_unique<swarm::Field>();
        system->reset(c,eye,distance,kestrel::timeline.segment(c.preciseTime()),orbital()&8);
        if(system->extent.y0>=system->extent.y1)system.reset();
    }
};


struct alignas(64) Flight {
    // First arrivals can prepare disjoint parts of the same view. All
    // published records keep the ownership and ordering of their caches.
    std::atomic<unsigned> arrivals{0};
    unsigned arrive(){
        return arrivals.load(std::memory_order_relaxed)>=8?8:
            arrivals.fetch_add(1,std::memory_order_relaxed);
    }
    const Camera* source=nullptr;
    unsigned char key[sizeof(Camera)];
    Entry<Sky> air;
    Entry<geo::Frame> ground[5];
    Entry<Annulus> annulus;
    Entry<Projection,true> ice;
    Entry<Binary,true> binary;
    void begin(const Camera* c){
        arrivals.store(0,std::memory_order_relaxed);
        source=c;
        if(!c)return;
        std::memcpy(key,c,sizeof(Camera));
        air.reset();
        annulus.reset();ice.reset();binary.reset();
        for(auto& g:ground)g.reset();
    }
};
inline int mode(){
    static const int m=[](){
        auto* arg=std::getenv("PERI_FOLD");
        return arg ? (std::atoi(arg)&3) : 3;
    }();
    return m;
}
inline Flight slots[4];
inline void begin(const Camera* c,int count){
    for(int i=0;i<4;i++)slots[i].begin(c&&i<count&&mode()?c+i:nullptr);
}
inline Flight* lookup(const Camera& c){
    for(auto& slot:slots)
        if(slot.source==&c&&std::memcmp(slot.key,&c,sizeof c)==0)return &slot;
    return nullptr;
}
}
