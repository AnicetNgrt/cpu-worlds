#pragma once
#include <array>
#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
// Tables that depend on the moment, made once per process and read by all threads. Whoever needs one that is being made helps to make it. put-planetlight2.py
namespace momentshared {
struct Team {
    std::mutex gate;std::condition_variable turn;const std::function<void()>* work=nullptr;unsigned inside=0,round=0;bool begun=false,made=false;
    static Team*& mine(){static thread_local Team* q=nullptr;return q;}      // the team whose table this thread is making just now
    // The maker: f is run by it and by everybody who waits; f takes its pieces from a counter of its own, so any number of threads does all of it.
    void share(const std::function<void()>& f){
        {std::lock_guard<std::mutex> hold(gate);work=&f;++round;}
        turn.notify_all();f();
        std::unique_lock<std::mutex> hold(gate);work=nullptr;turn.wait(hold,[&]{return !inside;});
    }
    template<class Make> void make(Make&& f){
        std::unique_lock<std::mutex> hold(gate);
        if(made)return;
        if(!begun){
            begun=true;hold.unlock();Team* const before=mine();mine()=this;f();mine()=before;
            hold.lock();made=true;hold.unlock();turn.notify_all();return;
        }
        for(unsigned seen=0;;){
            turn.wait(hold,[&]{return made||(work&&round!=seen);});
            if(made)return;
            seen=round;const auto* q=work;++inside;hold.unlock();
            Team* const before=mine();mine()=nullptr;(*q)();mine()=before;
            hold.lock();if(!--inside)turn.notify_all();
        }
    }
};
template<class Key,class T,int N> struct Once {
    struct Cell {Key key;T value{};Team team;explicit Cell(const Key& k):key(k){}};
    std::mutex gate;std::shared_ptr<Cell> slot[N];unsigned next=0;
    template<class Make> std::shared_ptr<const T> get(const Key& key,Make&& make){
        std::shared_ptr<Cell> hit;
        {std::lock_guard<std::mutex> hold(gate);for(auto& q:slot)if(q&&q->key==key){hit=q;break;}
         if(!hit){hit=std::make_shared<Cell>(key);slot[next++%N]=hit;}}
        hit->team.make([&]{make(hit->value);});
        return std::shared_ptr<const T>(hit,&hit->value);
    }
};
}
