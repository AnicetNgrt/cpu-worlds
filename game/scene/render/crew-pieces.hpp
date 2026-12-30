#pragma once
// A build that every strip of a picture needs and that the first one used to
// do alone while the others slept. The strips arrive on threads of their own,
// a loop of OpenMP inside them has one thread. So each arriving thread takes
// pieces by number, and the last piece's thread puts them together in their
// fixed order. The result never depends on who took which piece.
#include <atomic>
#include <condition_variable>
#include <exception>
#include <mutex>
namespace peri::pieces {
class Crew {
    std::atomic<int> next{0},ended{0};
    std::atomic<bool> made{false},broken{false};
    std::mutex door;
    std::condition_variable bell;
    std::exception_ptr fault;
    bool over=false;
    void keep(){
        {std::lock_guard<std::mutex> hold(door);if(!fault)fault=std::current_exception();}
        broken.store(true,std::memory_order_release);
    }
public:
    bool done()const{return made.load(std::memory_order_acquire);}
    // A store must not hand out a broken build again.
    bool failed()const{return broken.load(std::memory_order_acquire);}
    // count: the same for every caller, at least 1. finish: runs once, after all pieces.
    // A piece that throws does not stop the count, so nobody waits for it for ever.
    template<class Piece,class Finish> void run(int count,Piece&& piece,Finish&& finish){
        if(done())return;
        for(int i;(i=next.fetch_add(1,std::memory_order_relaxed))<count;){
            if(!failed())try{piece(i);}catch(...){keep();}
            if(ended.fetch_add(1,std::memory_order_acq_rel)+1<count)continue;
            if(!failed())try{finish();}catch(...){keep();}
            {std::lock_guard<std::mutex> hold(door);over=true;if(!fault)made.store(true,std::memory_order_release);}
            bell.notify_all();
        }
        std::unique_lock<std::mutex> hold(door);
        bell.wait(hold,[&]{return over;});
        if(fault)std::rethrow_exception(fault);
    }
};
}
