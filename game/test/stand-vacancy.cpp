// c++ -std=c++17 -O2 -pthread game/test/stand-vacancy.cpp -o /tmp/vacancy && /tmp/vacancy
#ifdef NDEBUG
#error Enable assertions for this test
#endif
#include "../scene/render/stand-vacancy.hpp"
#include <cassert>
#include <climits>
#include <thread>
#include <vector>

using peri::geo::RootVacancies;

// Use a deterministic world so the test can check arbitrary reads in
// the presence of collisions without making any assumption about hits.
static bool sterile(int axis,int sign,int x,int y,bool published){
    return ((uint32_t(x)*11939u+uint32_t(y)*80369u+axis*199u+sign*175u+published*13u)&31u)>4;
}
static void exercise(int index){
    uint64_t state=index+1;
    auto random=[&](){state^=state<<13;state^=state>>7;return state^=state<<17;};
    for(int k=0;k<200000;k++){
        int x=int(random()%4096)-2048,y=int(random()%1024)-512;
        int axis=random()%3,sign=random()%2?1:-1;
        bool published=random()%2;
        const RootVacancies map(published);
        if(sterile(axis,sign,x,y,published))map.note(axis,sign,x,y);
        if(map.barren(axis,sign,x,y))assert(sterile(axis,sign,x,y,published));
        if(map.neighborhood(axis,sign,x,y))
            for(int u=x-1;u<=x+1;u++)for(int v=y-1;v<=y+1;v++)assert(sterile(axis,sign,u,v,published));
        assert(!map.barren(axis,sign,x+2097152,y));
        assert(!map.barren(axis,sign,x,y-2097152));
    }
}
int main(){
    const RootVacancies early(false),loaded(true);
    for(int edge:{INT_MIN,-1048577,1048576,INT_MAX}){
        early.note(0,1,edge,0);early.note(0,-1,0,edge);
        assert(!early.barren(0,1,edge,0));
        assert(!early.barren(0,-1,0,edge));
        assert(!early.neighborhood(2,1,3,edge));
    }
    for(int axis=0;axis<3;++axis)for(int sign:{-1,1}){
        const int x=42780+32*axis,y=-54700*sign;
        for(int i=x-1;i<=x+1;i++)for(int j=y-1;j<=y+1;j++){
            assert(!early.neighborhood(axis,sign,x,y));
            early.note(axis,sign,i,j);
        }
        assert(early.neighborhood(axis,sign,x,y));
        assert(!early.neighborhood(axis,sign,x+1,y));
        assert(!early.neighborhood(axis,-sign,x,y));
        assert(!loaded.neighborhood(axis,sign,x,y));
        assert(!loaded.barren(axis,sign,x,y));
    }
    // Concurrent writes to different bits in one row must all survive.
    std::vector<std::thread> writers;
    for(int k=0;k<16;k++)writers.emplace_back([&,k]{loaded.note(2,1,k-16,75421);});
    for(auto& t:writers)t.join();
    for(int k=0;k<16;k++)assert(loaded.barren(2,1,k-16,75421));
    std::vector<std::thread> readers;
    for(int i=0;i<8;i++)readers.emplace_back(exercise,i);
    for(auto& t:readers)t.join();
}
