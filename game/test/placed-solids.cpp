// Compare the spatial traversal against the original instance tree on exactly
// the same rays. Build with the structure headers in the place's files.json.
#include <cstdint>
#include <cassert>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <numeric>
#include <functional>
#include <string>
#include <chrono>
#include <random>
#include "steps.hpp"
using namespace civ;
static bool same(P a,P b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
static bool same(const Found& a,const Found& b){
    return a.t==b.t&&a.what==b.what&&a.owner==b.owner&&a.crew==b.crew&&a.house==b.house&&
           a.key==b.key&&a.mat==b.mat&&a.size==b.size&&same(a.local,b.local)&&same(a.n,b.n)&&
           same(a.ld,b.ld)&&same(a.ln,b.ln)&&same(a.ax[0],b.ax[0])&&same(a.ax[1],b.ax[1])&&same(a.ax[2],b.ax[2]);
}
static Copy place(int index,P at,double spin,unsigned house){
    double c=std::cos(spin),s=std::sin(spin);
    Copy t{index,at,{c,0,s},{0,1,0},{-s,0,c}};
    t.house=house;t.seed=house*711;t.dress=5;t.sx=.81;t.sy=1.19;t.sz=1.125;
    return t;
}
static Forest make(){
    Forest f;
    Part room;
    Solid frame{{0,24,0},{1,0,0},{0,1,0},{0,0,1},{48,24,1}};
    frame.kind=Arch;frame.s[2]=.78;frame.s[3]=.82;frame.s[6]=frame.s[7]=1;
    frame.mat=Ashlar;room.solid.push_back(frame);
    frame.kind=Box;frame.h={58,1,35};frame.c={0,0,0};frame.mat=Sheet;
    room.solid.push_back(frame);
    frame.mat=Brick;room.solid.push_back(frame); // equal distances
    frame.kind=Cylinder;frame.h={.85,38,.85};frame.c={0,38,-8};
    room.solid.push_back(frame);
    const int first=f.add(std::move(room));
    Part many;
    for(int i=-4;i<=4;++i)many.copy.push_back(place(first,{i*92.,0.,12.*i},.27*i,unsigned(5+i)));
    const int row=f.add(std::move(many));
    Part top;
    top.copy.push_back(place(row,{0,0,0},.53,0));
    const int root=f.add(std::move(top));
    f.compile(root);
    return f;
}
int main(){
    Forest f=make();
    if(!f.indexBytes()){std::puts("Wide spatial kernel unavailable");return 77;}
    const int id=int(f.part.size())-1;
    std::mt19937 rng(1731);
    auto pick=[&](){return double(rng())/rng.max()-.5;};
    int hits=0,stops=0;
    for(int k=0;k<200000;k++){
        P o={pick()*840.,pick()*200.+30.,pick()*670.};
        P d=(P{pick()*570.,pick()*64.+30.,pick()*310.}-o).unit();
        if(k%8==0)d={0,-1,0};
        if(k%11==0)d={1,0,0};
        if(k%13==0)d={0,0,1};
        if(k%17==0)d={-1.e-16,1,1.e-15};
        Found a,b;
        a.t=b.t=(k%3)?1.e30:130.;
        bool x=f.traceBase(id,o,d,.001,a),y=f.trace(id,o,d,.001,b);
        assert(x==y&&(!x||same(a,b)));
        hits+=x;
        Found c,e;
        c.t=e.t=k%2?a.t:245.;
        x=f.traceBase(id,o,d,.001,c,true);
        y=f.trace(id,o,d,.001,e,true);
        assert(x==y);
        stops+=x;
    }
    assert(hits>1000&&stops>1000);
    std::printf("Matched 200000 contacts and 200000 shadow rays (%d hits, %d occluded)\n",hits,stops);
}
