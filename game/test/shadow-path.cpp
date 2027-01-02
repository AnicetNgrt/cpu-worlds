// Build with -std=c++17 -march=x86-64-v3 -ffp-contract=off, using
// either structure kit that includes swift.hpp.
#include <cassert>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <numeric>
#include <functional>
#include <string>
#include <chrono>
#include <utility>
#include "steps.hpp"
using namespace civ;
int main(){
    Forest f;
    Part room;
    Solid tile{{0,0,0},{.86,0,0},{0,1,0},{0,0,1},{1,.1,1}};
    tile.kind=Box;tile.mat=Brick;
    room.solid.push_back(tile);
    const int leaf=f.add(std::move(room));
    Part top;
    top.copy.push_back({leaf,{0,0,0},{1,0,0},{0,1,0},{0,0,1}});
    const int root=f.add(std::move(top));
    for(int id:{root,leaf}){
        const auto blocked=[&](double x,double far,bool fresh){
            Found h;h.t=far;
            return f.trace(id,{x,3,0},{0,-1,0},.001,h,true,1,nullptr,fresh);
        };
        // Same start cell and direction. The second ray passes the
        // projected solid test but falls outside its original leaf.
        assert(!blocked(.97,5,true));
        for(int i=0;i<20;++i){
            assert(blocked(.6,5,false));
            assert(!blocked(.97,5,false));
            assert(!blocked(.6,2,false));
        }
    }
}
