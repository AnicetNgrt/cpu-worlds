// Run via city-packed.py with an actual native city header map.
#include "steps.hpp"
#include "civ-fixture.hpp"
#include <cassert>
#include <array>
#include <cstdio>

int main(){
    using namespace civ;
    namespace fixture=peri::civ::fixture;
    Forest f;
    Part room;
    const P x{1,0,0},y{0,1,0},z{0,0,1};
    for(int i=0;i<5;++i){
        Solid s{};
        s.u=x;s.v=y;s.w=z;
        s.h={.01*(1+i),.08,.04};s.c={1.+i*.25,0.,0.};
        s.mat=(i&&i<4)?Lamp:Lime;
        s.kind=i==3?Cylinder:i==2?Oval:Box;
        room.solid.push_back(s);
    }
    const int leaf=f.add(std::move(room));
    int root=leaf;
    for(int k=0;k<16;++k){
        Part level;
        Copy e{};
        e.u=y;e.v=z;e.w=x;e.part=root;e.sx=1.5;e.sy=.75;e.sz=1.;
        e.at={double(k),0.,0.};level.copy.push_back(e);
        root=f.add(std::move(level));
    }
    fixture::Tree tree;
    tree.compile(f,root,Lamp);
    using Hull=std::array<double,15>;
    using List=std::vector<Hull>;
    const auto capture=[&](bool day){
        List out;
        const auto append=[](void* context,const double* value){
            auto& hulls=*static_cast<List*>(context);
            auto& row=hulls.emplace_back();
            std::copy_n(value,row.size(),row.begin());
        };
        const int covered=fixture::publish<P>(tree,f,Oval,Cylinder,3,&out,append,
            [day](const Solid& s){return !day||s.kind==Cylinder;});
        assert(covered==3);
        return out;
    };
    const auto night=capture(false),day=capture(true);
    assert(night.size()==3&&day.size()==1&&night.back()==day.front());
    pack(f,{root});
    assert(f.part[leaf].solid.empty()&&f.part[leaf].bodies()==5);
    assert(night==capture(false)&&day==capture(true));
    tree.compile(f,root,Lamp);
    assert(night==capture(false)&&day==capture(true));
    std::puts("Packed, unpacked and re-indexed emitters match through 16 copies");
}
