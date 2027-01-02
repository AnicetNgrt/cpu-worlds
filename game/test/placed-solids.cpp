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
template<class Hit> static auto crew(const Hit& h,int)->decltype(h.crew){return h.crew;}
template<class Hit> static unsigned crew(const Hit&,long){return 0;}
static bool same(P a,P b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
static bool same(const Found& a,const Found& b){
    return a.t==b.t&&a.hit==b.hit&&a.id==b.id&&a.what==b.what&&a.owner==b.owner&&crew(a,0)==crew(b,0)&&a.house==b.house&&
           a.key==b.key&&a.mat==b.mat&&a.size==b.size&&same(a.local,b.local)&&same(a.n,b.n)&&
           same(a.ld,b.ld)&&same(a.ln,b.ln)&&same(a.ax[0],b.ax[0])&&same(a.ax[1],b.ax[1])&&same(a.ax[2],b.ax[2]);
}
static Copy place(int index,P at,double spin,unsigned house){
    double c=std::cos(spin),s=std::sin(spin);
    Copy t{index,at,{c,0,s},{0,1,0},{-s,0,c}};
    t.house=house;t.seed=house*711;t.dress=5;t.sx=.81;t.sy=1.19;t.sz=1.125;
    return t;
}
static Forest make(int layout,P offset){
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
    Part plain;
    plain.solid=room.solid;
    const int first=f.add(std::move(room));
    Part many;
    for(int i=-4;i<=4;++i)many.copy.push_back(place(first,{i*92.,0.,12.*i},.27*i,unsigned(5+i)));
    const int row=f.add(std::move(many));
    Part top;
    if(layout==0){
        top.copy.push_back(place(row,offset,.53,0));
    }else{
        top.solid=plain.solid;
        if(layout==1){
            top.copy.push_back(place(row,{45.,0,0},-.27,2));
            top.copy.push_back(place(row,{-45.,0,0},.27,3));
        }
    }
    const int root=f.add(std::move(top));
    f.compile(root);
    return f;
}
static void compare(int layout,P offset){
    Forest f=make(layout,offset);
    assert(f.indexBytes()>0);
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
        o=o+offset;
        Found a,b;
        a.id=b.id=k+1;
        a.t=b.t=(k%3)?1.e30:130.;
        bool x=f.traceBase(id,o,d,.001,a),y=f.trace(id,o,d,.001,b);
        assert(x==y&&(!x||same(a,b)));
        hits+=x;
        Found c,e;
        c.t=e.t=k%2?a.t:245.;
        x=f.traceBase(id,o,d,.001,c,true);
#ifdef __AVX2__
        y=f.accelerate(id,o,d,.001,e,true,1);
#else
        y=f.trace(id,o,d,.001,e,true);
#endif
        assert(x==y);
        assert(x==f.blocks(id,o,d,.001,k%2?a.t:245.));
        stops+=x;
    }
    assert(hits>1000&&stops>1000);
    std::printf("Matched 200000 contacts and 200000 shadow rays (%d hits, %d occluded)\n",hits,stops);
    f.compile(-1);
    assert(!f.indexBytes());
}
// More than 16^4 bounds requires both the float and compressed levels.
// Aim at tile joins as well as almost parallel to the floor.
static void broad(){
    Forest f;
    Part room;
    Solid tile{{0,0,0},{1,0,0},{0,1,0},{0,0,1},{1200,1,1200}};
    tile.kind=Box;tile.mat=Brick;
    for(int z=-2;z<=2;++z)for(int x=-2;x<=2;++x){
        tile.c={2400.*x,double((x+z)&1),2400.*z};
        room.solid.push_back(tile);
    }
    const int root=f.add(std::move(room));
    f.compile(root);
    assert(f.indexBytes()>0);
    std::mt19937 rng(401);
    auto choose=[&](){return double(rng())/rng.max()-.5;};
    int hits=0;
    for(int i=0;i<20000;++i){
        P o{choose()*14000.,5.+std::abs(choose())*500.,choose()*14000.};
        P d=P{choose(),-1.,choose()}.unit();
        if(i%3==0){o.x=1200.*(1+2*(i%5-2));d={0,-1,0};}
        if(i%5==0)d=P{choose(),-.001,choose()}.unit();
        Found a,b;
        const bool got=f.traceBase(root,o,d,.001,a);
        assert(got==f.trace(root,o,d,.001,b)&&(!got||same(a,b)));
        hits+=got;
        Found c;
        c.t=i%2==0?a.t:1000.;
        const bool hidden=f.traceBase(root,o,d,.001,c,true);
        assert(hidden==f.blocks(root,o,d,.001,i%2==0?a.t:1000.));
    }
    assert(hits>1000);
}
// A rounded tilt can shorten the stored axes. The dot product used
// by meet accepts a wider slab than the forward image of the box.
// A neighbouring object makes it visible in the original leaf.
static void rounded(){
    Forest f;
    Solid tile{{0,0,0},{.9973,0,0},{0,.82,.57},{0,-.57,.82},{.95,.025,.6}};
    tile.kind=Box;tile.mat=Brick;
    Part room;
    room.solid.push_back(tile);
    tile.c={2,0,2};
    room.solid.push_back(tile);
    const int leaf=f.add(std::move(room));
    Part top;
    for(int i=0;i<2;++i)top.copy.push_back({leaf,{8.*i,0,0},{1,0,0},{0,1,0},{0,0,1}});
    const int root=f.add(std::move(top));
    const P o{.952,-1,0},d{0,1,0};
    for(int id:{root,leaf}){
        f.compile(id);
        assert(bool(f.indexBytes())==(id==root));
        Found a,b;
        assert(f.traceBase(id,o,d,.001,a));
        assert(f.trace(id,o,d,.001,b)&&same(a,b));
        assert(f.blocks(id,o,d,.001,1));
        assert(!f.blocks(id,o,d,.001,a.t));
    }
}
// Shearing changes the directions of the edges as well as their length.
// Exercise both handednesses and the local tree's original clipping
// against nearby rigid solids, including finite shadow segments.
static void skewed(){
    Forest f;
    Part room;
    Solid tile{{0,0,0},{.86,.11,0},{0,.93,.12},{0,.03,1.05},{3,.16,2}};
    tile.kind=Box;tile.mat=Brick;
    room.solid.push_back(tile);
    tile.c={0,3,0};tile.u=tile.u*(-1.);
    room.solid.push_back(tile);
    tile.u={1,0,0};tile.v={0,1,0};tile.w={0,0,1};tile.h={.1,2,.1};tile.mat=Sheet;
    for(int i=-5;i<=5;++i){
        tile.c={i*.75,1.5,2.4};
        room.solid.push_back(tile);
    }
    const int leaf=f.add(std::move(room));
    Part top;
    for(int i=-1;i<=1;++i)top.copy.push_back(place(leaf,{10.*i,0,0},.47*i,unsigned(i+2)));
    const int root=f.add(std::move(top));
    f.compile(root);
    assert(f.indexBytes());
    std::mt19937 rng(3097);
    auto pick=[&](){return double(rng())/rng.max()-.5;};
    int hits=0;
    for(int i=0;i<50000;++i){
        const P o{31.*pick(),6.+pick(),7.*pick()};
        const P d=i%3?P{pick(),-1,pick()}.unit():P{0,-1,0};
        Found a,b;
        const double far=i%5?20.:3.;
        a.t=b.t=far;
        const bool got=f.traceBase(root,o,d,.001,a);
        assert(got==f.trace(root,o,d,.001,b)&&(!got||same(a,b)));
        Found c;c.t=i%2?a.t:far;
        assert(f.traceBase(root,o,d,.001,c,true)==f.blocks(root,o,d,.001,i%2?a.t:far));
        hits+=got;
    }
    assert(hits>1000);
}
// Crossing a construction limit must abandon the whole index. Otherwise a
// ray might miss a body visited after the builder stopped.
static void fallback(){
    Forest f;
    Part room;
    Solid tile{{0,0,0},{1,0,0},{0,1,0},{0,0,1},{1200,1,1200}};
    tile.kind=Box;tile.mat=Brick;
    room.solid.assign(257,tile); // 257 x 64 x 64 bounds are over the limit
    tile.c={0,6,0};tile.h={1,1,1};tile.mat=Sheet;
    room.solid.push_back(tile);
    const int root=f.add(std::move(room));
    f.compile(root);
    assert(!f.indexBytes());
    Found hit;
    assert(f.trace(root,{0,10,0},{0,-1,0},.001,hit));
    assert(hit.t==3&&hit.mat==Sheet);

    Part leaf;
    leaf.solid.push_back(tile);
    int id=f.add(std::move(leaf));
    for(int i=0;i<34;i++){
        Part parent;
        parent.copy.push_back({id,{0,0,0},{1,0,0},{0,1,0},{0,0,1}});
        id=f.add(std::move(parent));
    }
    f.compile(id);
    assert(!f.indexBytes());
    Found deep;
    assert(f.trace(id,{0,10,0},{0,-1,0},.001,deep));
    assert(deep.t==3&&deep.mat==Sheet);
}
int main(){
    fallback();
#if defined(__AVX2__)
    if(__builtin_cpu_supports("avx512f")&&__builtin_cpu_supports("avx512bw")&&
       __builtin_cpu_supports("avx512vl")&&__builtin_cpu_supports("avx512dq")){
        compare(0,{0,0,0});
        compare(0,{1.e7,-3.e6,8.e6});
        compare(1,{0,0,0});
        compare(2,{0,0,0});
        rounded();
        skewed();
        broad();
        return 0;
    }
#endif
    std::puts("Wide spatial kernel unavailable");
    return 77;
}
