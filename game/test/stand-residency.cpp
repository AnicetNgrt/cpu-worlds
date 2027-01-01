// c++ -std=c++17 -O2 -pthread game/test/stand-residency.cpp -o /tmp/stand-residency && /tmp/stand-residency
#ifdef NDEBUG
#error Enable assertions for this test
#endif
#include "../scene/render/stand-residency.hpp"
#include <cassert>
#include <thread>
#include <vector>

struct Fixture {
    int axis=2,side=-1,i,j;
    double anchor[3];
    std::vector<uint64_t> trees;
    std::vector<float> climates;
    explicit Fixture(unsigned n):i(int(n%29)),j(-int(n/29)),anchor{n+.75,-1.,-(n+1.)},
        trees(1+(n&31u),uint64_t(n)*143u+117u),climates(1,float(n)+.5f){}
};

using State=peri::geo::StandResidency<Fixture,2,2,4096>;
static_assert(State::capacity==32768);
static State state;
static auto find(unsigned n,bool published=false){
    return state.find(uint64_t(n)|(uint64_t(published)<<63),2,-1,int(n%29),-int(n/29));
}
static void check(const State::Roots& q,unsigned n){
    assert(q&&q.anchor[0]==n+.75&&q.anchor[2]==-(n+1.));
    assert(q.trees.size()==1+(n&31u)&&!q.trees.empty());
    for(auto tree:q.trees)assert(tree==uint64_t(n)*143u+117u);
    assert(*q.climates==float(n)+.5f);
}
static void exercise(unsigned seed){
    unsigned x=seed+1;
    for(int k=0;k<20000;k++){
        x=x*1664525u+1013904223u;
        const unsigned n=x>>22;
        if(x&1)state.admit(n,Fixture(n));
        if(auto q=find(n))check(q,n);
        assert(!find(n,true));
        if(!seed&&k%511==0){state.advance(false);state.advance(true);}
    }
}
int main(){
    state.admit(37,Fixture(37));assert(!find(37));
    state.advance(true);
    state.admit(37,Fixture(37));auto held=find(37);check(held,37);
    assert(!state.find(37,0,-1,8,-1)&&!state.find(37,2,1,8,-1));
    assert(!state.find(37,2,-1,7,-1)&&!state.find(37,2,-1,8,1));
    assert(!find(37,true));
    auto empty=Fixture(100);empty.trees.clear();
    state.admit(100,empty);assert(!find(100));
    auto large=Fixture(200);large.trees.resize(5000);
    state.admit(200,large);assert(!find(200));
    std::weak_ptr<const void> memory=held.owner;
    for(unsigned n=0;n<2000;n++)state.admit(n,Fixture(n));
    check(held,37);
    state.advance(false);assert(!find(37));
    state.admit(37,Fixture(37));assert(!find(37));
    check(held,37);held={};assert(memory.expired());
    state.advance(true);state.admit(41,Fixture(41));check(find(41),41);
    for(int k=0;k<12;k++)state.advance(true);
    assert(!find(41));
    std::vector<std::thread> writers;
    for(unsigned k=0;k<8;k++)writers.emplace_back(exercise,k);
    for(auto& t:writers)t.join();
}
