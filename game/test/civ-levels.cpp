// The same interval endpoints, ties, leaf order and shortened far plane as a
// binary tree of scalar box tests. Use -std=c++17 -march=x86-64-v3 -ffp-contract=off.
#include "../scene/render/civ-levels.hpp"
#include <cassert>
#include <random>
#include <utility>
#include <cstdio>

namespace {
struct Vec {
    double x,y,z;
    Vec operator-(Vec b)const{return {x-b.x,y-b.y,z-b.z};}
    double dot(Vec b)const{return x*b.x+y*b.y+z*b.z;}
};
struct Box { float lo[3],hi[3]; int a,b; };
using Tree=std::vector<Box>;
struct Visit {
    double limit;
    int stop;
    std::vector<std::pair<int,int>> sequence;
    bool shorten=true;
    bool operator()(const Box& c){
        sequence.emplace_back(c.a,c.b);
        if(shorten&&c.a%3==0)limit=std::min(limit,1.+(c.a%19)*.2);
        return (int)sequence.size()==stop;
    }
};
static double arrival(const Box& box,Vec p,Vec d,double from,double far){
    double a=from,b=far;
    const auto slab=[&](int axis,double origin,double rate){
        const double inv=1/(std::abs(rate)<1e-14?1e-14:rate);
        const double lo=(box.lo[axis]-origin)*inv,hi=(box.hi[axis]-origin)*inv;
        a=std::max(a,std::min(lo,hi));
        b=std::min(b,std::max(lo,hi));
    };
    slab(0,p.x,d.x);slab(1,p.y,d.y);slab(2,p.z,d.z);
    return a>b?1e300:a;
}
struct Copy {int part;Vec at,u,v,w;double sx,sy,sz;};
struct Part {
    Tree node;
    civ::branchpack::Index levels;
    std::vector<int> order;
    std::vector<Copy> copy;
    bool blocks(std::size_t k,Vec o,Vec d,double from,double far)const{
        return k==0&&o.x==-2&&o.y==0&&o.z==0&&d.x==.5&&d.y==0&&d.z==0&&from<2&&far>2;
    }
};
static void instances(){
    std::vector<Part> tree(3);
    for(auto& q:tree)q.node.push_back({{-10,-10,-10},{10,10,10},0,-1});
    tree[0].copy.push_back({1,{1,2,3},{0,0,1},{0,1,0},{-1,0,0},2,1,2});
    tree[1].copy.push_back({2,{1,0,0},{1,0,0},{0,1,0},{0,0,1},1,1,1});
    tree[0].order={-1};tree[1].order={-1};tree[2].order={0};
    const Vec o{1,2,1},d{0,0,1};
    assert(civ::branchpack::blocks(tree,0,o,d,0.,3.));
    assert(!civ::branchpack::blocks(tree,0,o,d,0.,2.));
    assert(!civ::branchpack::blocks(tree,0,o,d,2.,5.));
    tree[1].node.clear();
    assert(!civ::branchpack::blocks(tree,0,o,d,0.,3.));
}
static bool reference(const Tree& t,int i,Vec p,Vec d,double from,Visit& v){
    if(!(arrival(t[i],p,d,from,v.limit)<1e300))return false;
    auto [lo,hi,a,b]=t[i];
    if(b<0)return v(t[i]);
    if(arrival(t[a],p,d,from,v.limit)>arrival(t[b],p,d,from,v.limit))std::swap(a,b);
    return reference(t,a,p,d,from,v)||reference(t,b,p,d,from,v);
}
static int add(Tree& tree,Box root,int levels,int axis,float overlap,bool ragged=false){
    const int i=int(tree.size());
    tree.push_back(root);
    if(!levels||(ragged&&i%7==3)){tree[i].a=i;tree[i].b=-1-i%3;return i;}
    Box l=root,r=root;
    const float mid=(root.lo[axis]+root.hi[axis])*.5f;
    l.hi[axis]=mid+overlap;r.lo[axis]=mid-overlap;
    tree[i].a=add(tree,l,levels-1,(axis+1)%3,overlap,ragged);
    tree[i].b=add(tree,r,levels-1,(axis+1)%3,overlap,ragged);
    return i;
}
}
int main(){
    instances();
    std::mt19937 rng(77291);
    std::uniform_real_distribution<double> rnd(-1.,1.);
    civ::branchpack::Index index;
    index.build(Tree{});
    for(bool ragged:{false,true})for(int depth:{0,1,2,3,4,5,6,8,11}){
        Tree tree;
        add(tree,{{-7,-3,-5},{7,3,5},0,0},depth,0,depth%2?.1f:0.f,ragged);
        index.build(tree);
#if defined(__AVX2__)
        assert(!index.groups.empty()==(tree.size()>=8&&civ::branchpack::supported()));
#endif
        for(int i=0;i<20000;++i){
            Vec p{12*rnd(rng),7*rnd(rng),9*rnd(rng)},d{rnd(rng),rnd(rng),rnd(rng)};
            if(i%5==1)d.x=0;
            if(i%7==2)d.y=-1e-16;
            if(i%4==0)p={0,0,0};
            if(i%11==0)p.x=7;
            if(i%13==0)d.z=-0.;
            if(i%17==0){p={-7,0,0};d={1,0,0};}
            const double from=i%3?.02:0.;
            Visit expected{i%3?1e30:3.,i%4,{}},got=expected;
            const bool stop=reference(tree,0,p,d,from,expected);
            const bool done=civ::branchpack::walk(index,tree,p,d,from,got.limit,[&](const Box& b){return got(b);});
            assert(stop==done);
            assert(got.sequence==expected.sequence);
            assert(got.limit==expected.limit);
            const double far=i%3?1e30:3.;
            Visit all{far,0,{},false};
            reference(tree,0,p,d,from,all);
            const bool hit=civ::branchpack::walk<true>(index,tree,p,d,from,far,[](const Box& q){
                return q.a%7==0;
            });
            assert(hit==std::any_of(all.sequence.begin(),all.sequence.end(),[](auto v){return v.first%7==0;}));
        }
    }
    for(int split=0;split<2;++split)for(int mask=0;mask<256;++mask){
        Tree tree;
        add(tree,{{-7,-3,-5},{7,3,5},0,0},3,0,.1f);
        int k=0;
        for(auto& q:tree)if(q.b<0){
            float x=mask>>k&1?0.f:5.f,z=float(split?(k*5)%8:1);
            ++k;
            q.lo[0]=x;q.hi[0]=x+1;
            q.lo[1]=-1;q.hi[1]=1;
            q.lo[2]=z;q.hi[2]=z+1;
        }
        for(auto j=tree.rbegin();j!=tree.rend();++j)if(j->b>=0){
            for(int i=0;i<3;++i){
                j->lo[i]=std::min(tree[j->a].lo[i],tree[j->b].lo[i]);
                j->hi[i]=std::max(tree[j->a].hi[i],tree[j->b].hi[i]);
            }
        }
        index.build(tree);
        for(double dir:{-1.,1.})for(int stop:{0,1,3}){
            Visit expected{1.e30,stop,{},false},got=expected;
            const Vec p={.5,0,-12.*dir},d={0,0,dir};
            const bool a=reference(tree,0,p,d,0.,expected);
            const bool b=civ::branchpack::walk(index,tree,p,d,0.,got.limit,[&](const Box& q){return got(q);});
            assert(a==b&&got.sequence==expected.sequence&&got.limit==expected.limit);
            if(!stop){
                assert(int(got.sequence.size())==__builtin_popcount(unsigned(mask)));
                for(const auto& leaf:tree)if(leaf.b<0){
                    const bool hit=civ::branchpack::walk<true>(index,tree,p,d,0.,got.limit,[&](const Box& q){return q.a==leaf.a;});
                    const auto& order=got.sequence;
                    assert(hit==(std::find(order.begin(),order.end(),std::make_pair(leaf.a,leaf.b))!=order.end()));
                }
            }
        }
    }
    // Force the deepest possible packed walk, then several successive
    // expansions of the fallback stack. Every left child ties with its sibling.
    for(int depth:{65,66,67,257}){
        Tree tree(2*depth+1,Box{{-1,-1,-1},{1,1,1},0,-1});
        for(int i=0;i<depth;++i){
            tree[i].a=i+1;tree[i].b=depth+1+i;tree[depth+1+i].a=i+1;
        }
        index.build(tree);
#if defined(__AVX2__)
        assert(!index.groups.empty()==(depth<=66&&civ::branchpack::supported()));
#endif
        Visit expected{2.,0,{},false},got=expected;
        const Vec p={0,0,0},d={0,1,0};
        const bool a=reference(tree,0,p,d,0.,expected);
        const bool b=civ::branchpack::walk(index,tree,p,d,0.,got.limit,[&](const Box& q){return got(q);});
        assert(a==b&&got.sequence==expected.sequence&&int(got.sequence.size())==depth+1);
    }
    std::puts("360000 pairs of surface and shadow traversals, 256 masks, nested copies and deep trees passed");
}
