// The one step for work ahead of the picture. Everything shared is made here, never while a picture is being drawn.
// Owner: engine agent a07f699a73cf02d89. Standard library only, C++17. Now: still pictures. In flight, later: the same parts, a few pieces at a time on spare threads.
//
// A part (plants, people, craft, stored sky, holograms) registers once, before the first picture:
//   peri::civ::ahead::add({"plants",0,missing,make,finish,ready});
//   missing(w)  how many pieces are still to be made for this place, range and time. 0: nothing to do. Called by one thread.
//   make(w,i)   makes piece i, 0 <= i < missing(w). Any thread, any order, several at once; waits for nobody and starts no threads that outlive it.
//               No thread_local of the engine is set here (scene time, body): bind what you need yourself.
//   finish(w)   optional: one thread, after all pieces of this part. Publish the finished thing here, whole, never half of it.
//   ready(w)    is everything this part needs for w there? Only looks, makes nothing, cheap.
//   order       lower ones are finished before higher ones start. Parts with the same order do not know each other.
// Rules
//   1. A piece depends only on place, scene time and the release's data: never on what else is loaded, who made it, or in what order. Two workers get the same bits.
//   2. While drawing, only look things up. Something missing is not made then and nobody waits for it: the region is not drawn before ready() is true for all parts.
//   3. Everybody uses the same pieces for a place and a distance, so that a late worker never shows a coarser one.
#pragma once
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <sched.h>
#include <string>
#include <thread>
#include <vector>
namespace peri::civ::ahead {
struct Where {
    double eye[3]{};                // metres from the planet's centre, planet's axes
    double range=0;                 // metres around the eye that must be complete
    double time=0;                  // scene time, as Camera::preciseTime()
    double pixel=0;                 // width of a pixel at 1 m, zoom included; 0: not known yet
    const void* view=nullptr;       // stills only, for parts of the engine agent; everybody else ignores it
};
struct Part {
    std::string name;int order=0;
    std::function<size_t(const Where&)> missing;
    std::function<void(const Where&,size_t)> make;
    std::function<void(const Where&)> finish;
    std::function<bool(const Where&)> ready;
};
inline std::vector<Part>& parts(){static std::vector<Part> all;return all;}
inline void add(Part p){auto& all=parts();all.insert(std::upper_bound(all.begin(),all.end(),p,[](const Part& a,const Part& b){return a.order<b.order;}),std::move(p));}      // same order: in the order they came
// The first part that is not complete, or an empty text.
inline std::string lacking(const Where& w){for(const Part& p:parts())if(!p.ready(w))return p.name;return {};}
// Threads that stay alive between pictures. Whoever asks for a picture waits for these pieces anyway, so they may have every core the program is allowed.
inline size_t cores(){static const size_t n=[]{cpu_set_t s;CPU_ZERO(&s);const int k=sched_getaffinity(0,sizeof s,&s)?int(std::thread::hardware_concurrency()):CPU_COUNT(&s);return size_t(std::max(1,k));}();return n;}
class Crew {
    std::mutex gate,one;std::condition_variable begin,end;const std::function<void()>* job=nullptr;size_t want=0,busy=0,have=0;
    void live(){std::unique_lock<std::mutex> hold(gate);for(;;){begin.wait(hold,[&]{return want>0;});--want;const auto* q=job;hold.unlock();(*q)();hold.lock();if(!--busy)end.notify_all();}}
public:
    static Crew& get(){static Crew* q=new Crew;return *q;}                  // never destroyed: its threads sleep until the program ends
    static size_t& mine(){static thread_local size_t n=1;return n;}         // how many threads the caller may use: set by complete(), else 1
    void run(size_t helpers,const std::function<void()>& work){             // returns when all are done; if the crew is taken, the caller works alone
        std::unique_lock<std::mutex> alone(one,std::try_to_lock);if(!helpers||!alone.owns_lock()){work();return;}
        {std::lock_guard<std::mutex> hold(gate);for(;have<helpers;++have)std::thread([this]{live();}).detach();job=&work;want=busy=helpers;}
        begin.notify_all();work();std::unique_lock<std::mutex> hold(gate);end.wait(hold,[&]{return !busy;});job=nullptr;
    }
};
// f(0..n-1), shared out in runs of `step`. Which thread does what must not matter.
template<class F> void share(size_t n,size_t step,const F& f){
    if(!n)return;std::atomic<size_t> next{0};const std::function<void()> work=[&]{for(size_t i;(i=next.fetch_add(step))<n;)for(size_t k=i;k<std::min(n,i+step);++k)f(k);};
    Crew::get().run(std::min((n+step-1)/step,Crew::mine())-1,work);
}
// For stills: makes everything, then checks. One caller at a time. False: `why` names the part that is still not ready, and the picture must not be drawn.
inline bool complete(const Where& w,int threads,std::string& why){
    struct Mine {size_t was=Crew::mine();explicit Mine(int n){Crew::mine()=size_t(std::max(1,n));}~Mine(){Crew::mine()=was;}} mine(threads);
    for(const Part& p:parts()){
        const size_t n=p.missing(w);if(!n)continue;
        share(n,std::max<size_t>(1,std::min<size_t>(16,n/(Crew::mine()*16))),[&](size_t i){p.make(w,i);});if(p.finish)p.finish(w);
    }
    why=lacking(w);return why.empty();
}
}
