// Run via city-ownership.py using the production header map.
#include "steps.hpp"
#include "civ-fixture.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using namespace civ;
    using peri::civ::fixture::Tree;
    using peri::civ::fixture::Reach;
    const P x{1,0,0},y{0,1,0},z{0,0,1};
    constexpr unsigned maxDepth=farglow::Path::most;
    const auto test=[&](int levels,int change,bool collection,bool omit,double distance){
        Forest f;
        Part room;
        for(int i=0;i<9;++i){
            Solid s{};
            s.u=x;s.v=y;s.w=z;
            s.h={.01,.04,.03};s.c={.125*(i-4),0.,0.};
            s.mat=i==4&&change==2?Lime:Lamp;
            s.kind=i==3?Cylinder:i==2?Oval:Box;
            if(i==4&&change==1)s.h.y=1.5;
            room.solid.push_back(s);
        }
        const int leaf=f.add(std::move(room));
        int root=leaf;
        for(int k=1;k<levels;++k){
            Part layer;
            const int count=levels<10?2:1;
            for(int j=0;j<count;++j){
                Copy e{};
                e.u=x;e.v=y;e.w=z;e.part=root;e.sx=.75;e.sy=1.;e.sz=1.;
                e.at={double(j),0.,0.};
                layer.copy.push_back(e);
            }
            root=f.add(std::move(layer));
        }
        Tree tree;
        tree.compile(f,root,Lamp);
        const auto reduced=tree.ownership(f,[&](int id,int i){
            assert(id==leaf);
            const auto& s=f.part[size_t(id)].solid[size_t(i)];
            return collection&&(!omit||i!=4)&&std::max({s.h.x,s.h.y,s.h.z})<=1.;
        });
        assert(!reduced.whole(-1,1,maxDepth));
        assert(!reduced.contains(root,-1)&&!reduced.contains(leaf,99));
        int opened=0,visited=0;
        const auto visible=[&](P centre,P a,P b,P c,bool grouped){
            return Reach::possible(centre,a,b,c,z,x,y,100.,1920.,1080.,grouped);
        };
        bool ready=tree.visitThrough(f,root,P{0,0,distance},x,y,z,
            [&](const Solid&,P p,P a,P b,P c,unsigned depth,int id,int i){
                ++visited;
                if(visible(p,a,b,c,depth<=maxDepth&&reduced.contains(id,i)))++opened;
            },[](unsigned depth,const Copy&){return depth+1;},
            [&](const Part& q,P at,P u,P v,P w,int id,unsigned depth){
                const auto& box=q.box;const P m=(box.lo+box.hi)*.5,h=(box.hi-box.lo)*.5;
                return visible(at+u*m.x+v*m.y+w*m.z,u*h.x,v*h.y,w*h.z,
                               reduced.whole(id,depth,maxDepth));
            });
        assert(ready);
        const int copies=levels<10?1<<(levels-1):1;
        if(!collection||distance<=300.||unsigned(levels)>maxDepth){
            assert(opened==(change==2?8:9)*copies);
        }else if(change==1||(omit&&change!=2)){
            assert(opened==copies);
        }else{
            // The complete branch was owned before any per-lamp callback.
            assert(!visited&&!opened);
        }
    };
    for(int levels:{1,8,int(maxDepth),int(maxDepth)+1})
        for(int change:{0,1,2,0})for(bool integrated:{false,true})for(bool missing:{false,true})
            for(double z0:{69.,70.,100.,299.999,300.,301.,64000.})
                test(levels,change,integrated,missing,z0);
    // A very long filament crosses the right-hand edge of the halo while
    // its centre and most of its body are outside. Also test a missing lens.
    assert(Reach::possible(P{66.,0,100},x*35.,y*.1,z*.1,z,x,y,100.,64.,36.,false));
    assert(!Reach::possible(P{70.,0,100},x*35.,y*.1,z*.1,z,x,y,100.,64.,36.,false));
    assert(Reach::possible(P{70.,0,100},x*35.,y*.1,z*.1,z,x,y,0.,64.,36.,true));
    double previous=0.;
    for(int i=0;i<=40000;++i){
        const auto d=P{.57,.14,1.}.unit();
        const double trueDepth=i*.01;
        const double width=Reach::width(d,z,100.,trueDepth/d.dot(z));
        assert(std::abs(width-trueDepth/100.)<2.e-15);
        const double group=Reach::combined(width),visible=1.-group;
        assert(group>=previous&&group-previous<1.e-4);
        assert(std::abs(group*3.5+visible*3.5-3.5)<1.e-15);
        if(width<=.7)assert(visible==1.);
        if(width>=3.)assert(group==1.);
        previous=group;
    }
    std::puts("Grouped and direct lamp ownership, source changes, deep instances and edge crossing passed");
}
