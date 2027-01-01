// Build against a structure kit's steps.hpp with the includes from files.json.
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <numeric>
#include <random>
#include <string>
#include <vector>
#include "steps.hpp"

using namespace civ;

int main(){
    const P eye{0,0,0},right{1,0,0},up{0,1,0},ahead{0,0,1};
    Forest forest;
    Part room;
    Solid wall{{0,0,0},right,up,ahead,{2,2,.5}};
    wall.kind=Box;
    wall.mat=Brick;
    room.solid.push_back(wall);
    const int unit=forest.add(std::move(room));

    auto place=[&](double depth,unsigned lot){
        Part block;
        Copy copy{unit,{0,0,depth},right,up,ahead};
        copy.house=lot;
        block.copy.push_back(copy);
        return forest.add(std::move(block));
    };
    const int back=place(12,9),front=place(6,0),nearest=place(3,5);
    const auto visit=[&](Found& best,int part){
        return forest.trace(part,eye,ahead,.02,best);
    };
    // Visit the farther house before the free-standing wall. Its lot must
    // not affect the wall's appearance when the far plane moves.
    Found best;
    assert(visit(best,back)&&best.house==9);
    assert(visit(best,front)&&best.house==0);
    Found shortRay;
    shortRay.t=8;
    assert(!visit(shortRay,back)&&visit(shortRay,front));
    assert(best.t==shortRay.t&&best.what==shortRay.what&&best.owner==shortRay.owner);
    assert(best.house==shortRay.house);
    assert(visit(best,nearest)&&best.house==5);
    assert(!visit(best,back)&&best.house==5);
}
