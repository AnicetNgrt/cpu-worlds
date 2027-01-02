#pragma once
// FTLC implementation of the work-sharing operations used in production.
// A calling thread retains its team between work-sharing regions.
// A dynamic queue belongs to one loop only.
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <mutex>
#include <thread>
#include <memory>
#include <pthread.h>
#include <stdexcept>
#include <vector>

namespace ftlc_work {
inline unsigned default_count(){
    const char* text=std::getenv("OMP_NUM_THREADS");
    const int value=text?std::atoi(text):0;
    return value>0?unsigned(value):std::max(1u,std::thread::hardware_concurrency());
}
inline std::atomic<unsigned>& requested_count(){
    static std::atomic<unsigned> n{default_count()};
    return n;
}
inline unsigned configured_count(){return requested_count().load();}
inline void configure(unsigned n){requested_count().store(std::max(1u,n));}
struct Range {int64_t first,last;};
struct Team {
    const unsigned size;
    std::mutex guard;
    std::condition_variable cv;
    unsigned arrived=0,phase=0;
    explicit Team(unsigned n):size(n){}
    void wait(){
        if(size==1)return;
        std::unique_lock<std::mutex> lock(guard);
        const auto seen=phase;
        if(++arrived==size){
            arrived=0;
            ++phase;
            lock.unlock();
            cv.notify_all();
        }else cv.wait(lock,[&]{return seen!=phase;});
    }
};
struct Member {
    Team& team;
    unsigned rank;
    Range range(int64_t first,int64_t last,int64_t step)const{
        if(first>=last)return {first,first};
        const int64_t n=1+(last-first-1)/step;
        const int64_t basic=n/team.size, extra=n%team.size;
        const int64_t skip=rank*basic+std::min<int64_t>(rank,extra);
        const int64_t count=basic+(rank<extra);
        return {std::min(last,first+skip*step),std::min(last,first+(skip+count)*step)};
    }
    void barrier(){team.wait();}
};
inline thread_local Member* active=nullptr;
inline size_t stack_bytes(){
    const char* text=std::getenv("OMP_STACKSIZE");
    if(!text||!*text)return 0;
    char* suffix=nullptr;
    unsigned long long bytes=std::strtoull(text,&suffix,10);
    if(!bytes||!suffix||(*suffix&&suffix[1]))throw std::runtime_error("Invalid OpenMP stack size");
    switch(*suffix){
        case 'b':case 'B':break;
        case 0:case 'k':case 'K':bytes*=1024;break;
        case 'm':case 'M':bytes*=1024*1024;break;
        case 'g':case 'G':bytes*=1024*1024*1024;break;
        default:throw std::runtime_error("Unknown OpenMP stack unit");
    }
    return size_t(bytes);
}

class Pool {
    struct Helper {
        Pool* owner=nullptr;
        pthread_t id{};
        unsigned rank=0;
    };
    using Invoke=void(*)(const void*,Member&);
    Team team;
    std::mutex gate;
    std::condition_variable ready,complete;
    std::vector<Helper> tasks;
    unsigned created=0,waiting=0;
    uint64_t generation=0;
    bool stopping=false;
    const void* closure=nullptr;
    Invoke invoke=nullptr;
    int town=ftl_place::none;  // the note of the one who gives the work, see place.hpp
    static void* start(void* opaque){
        Helper* h=static_cast<Helper*>(opaque);
        h->owner->loop(h->rank);
        return nullptr;
    }
    void loop(unsigned rank){
        Member lane{team,rank};
        uint64_t seen=0;
        std::unique_lock<std::mutex> hold(gate);
        for(;;){
            ready.wait(hold,[&]{return stopping||generation!=seen;});
            if(stopping)return;
            seen=generation;
            const void* data=closure;
            const Invoke f=invoke;
            const int giver=town;
            hold.unlock();
            active=&lane;
            {const ftl_place::At here(giver);f(data,lane);}
            active=nullptr;
            hold.lock();
            if(--waiting==0)complete.notify_one();
        }
    }
    void finish(){
        {
            std::lock_guard<std::mutex> hold(gate);
            stopping=true;
        }
        ready.notify_all();
        for(unsigned i=0;i<created;++i)pthread_join(tasks[i].id,nullptr);
        created=0;
    }
    template<class Body> static void call(const void* body,Member& lane){
        (*static_cast<const Body*>(body))(lane);
    }
public:
    explicit Pool(unsigned count):team(count),tasks(count-1){
        const size_t bytes=stack_bytes();
        pthread_attr_t attr;
        if(pthread_attr_init(&attr))throw std::runtime_error("Cannot initialize thread attributes");
        if(bytes&&pthread_attr_setstacksize(&attr,bytes)){
            pthread_attr_destroy(&attr);
            throw std::runtime_error("Cannot apply OpenMP stack size");
        }
        for(unsigned i=0;i<tasks.size();++i){
            auto& h=tasks[i];
            h.owner=this;
            h.rank=i+1;
            if(pthread_create(&h.id,&attr,&Pool::start,&h)){
                pthread_attr_destroy(&attr);
                finish();
                throw std::runtime_error("Cannot create requested thread team");
            }
            ++created;
        }
        pthread_attr_destroy(&attr);
    }
    ~Pool(){finish();}
    Pool(const Pool&)=delete;
    Pool& operator=(const Pool&)=delete;
    unsigned count()const{return team.size;}
    template<class Body> void dispatch(const Body& body){
        {
            std::lock_guard<std::mutex> hold(gate);
            closure=&body;
            invoke=&call<Body>;
            town=ftl_place::town;
            waiting=created;
            ++generation;
        }
        ready.notify_all();
        Member lane{team,0};
        active=&lane;
        body(lane);
        active=nullptr;
        std::unique_lock<std::mutex> hold(gate);
        complete.wait(hold,[&]{return !waiting;});
        closure=nullptr;
        invoke=nullptr;
    }
};
inline Pool& current_pool(){
    static thread_local std::unique_ptr<Pool> pool;
    const unsigned count=configured_count();
    if(!pool||pool->count()!=count)pool.reset(new Pool(count));
    return *pool;
}
template<class Body> void parallel(const Body& body){
    if(!active){
        current_pool().dispatch(body);
        return;
    }
    Team one(1);
    Member nested{one,0};
    Member* before=active;
    active=&nested;
    body(nested);
    active=before;
}
}
