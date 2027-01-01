// c++ -std=c++17 -O2 -pthread game/test/ground-rows.cpp -o /tmp/rows && /tmp/rows
#ifdef NDEBUG
#error Assertions required
#endif
#include "../scene/render/ground-rows.hpp"
#include <atomic>
#include <cassert>
#include <thread>
#include <vector>

using namespace peri::geo;
struct Strip {
    GroundRowKey owner{};
    uint32_t surveyed=0;
    bool complete=false;
};
using Rows=GroundRows<Strip,1>; // force collisions and eviction
constexpr GroundRowKey home{0x13000000,3,1,4};

int main(){
    int built=0,probes=0;
    auto survey=[&](GroundRowKey key,uint32_t mask){
        Rows::visit(key,[&](Strip& s){
            ++built;s.owner=key;
        },[&](Strip& s){
            assert(s.owner==key);
            probes+=__builtin_popcount(mask&~s.surveyed);
            s.surveyed|=mask;
        });
    };
    survey(home,0x80000081u);survey(home,0x101u);survey(home,0x80000001u);
    assert(built==1&&probes==4);
    survey({home.name,4,1,4},1);
    survey({home.name,3,2,4},1);
    survey({home.name,3,1,2},1);
    assert(built==4&&probes==7);
    for(int k=0;k<8;++k)survey({k,3,1,4},1);
    survey(home,1);
    assert(built==13&&probes==16);

    // Partial surveys interrupted by an exception must be discarded.
    try{
        Rows::visit(home,[](Strip&){assert(false);},[](Strip& s){s.surveyed=~0u;throw 1;});
    }catch(int){}
    survey(home,1);
    assert(built==14&&probes==17);

    // Two cameras need the very same row while one is updating it.
    // The second must never wait for the first visitor or read its work in progress.
    std::atomic<int> entered{0};
    std::vector<std::thread> cameras;
    for(int k=0;k<8;k++)cameras.emplace_back([&]{
        Rows::visit(home,[](Strip& s){s.owner=home;},[&](Strip& s){
            assert(s.owner==home&&!s.complete);
            s.complete=true;
            ++entered;
            while(entered!=8)std::this_thread::yield();
        });
        for(int i=0;i<2000;++i){
            const GroundRowKey key{i%7,i%5,i%4,4};
            Rows::visit(key,[&](Strip& s){s.owner=key;},[&](Strip& s){
                assert(s.owner==key);s.surveyed|=1u<<(i%32);
            });
        }
    });
    for(auto& c:cameras)c.join();
}
