#include "../scene/render/world-integral.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <random>

using namespace peri::footprint;
using Light=Layer<double,double>;
using Return=Integral<Light,double>;
using Tree=WorldIntegral<Return,24>;

int main(){
    Tree world;
    assert(!world.at(0,0,24)&&!world.erase(-1,-1));
    assert(!world.put(-world.half-1,0,{{0,0},0}));
    assert(!world.put(world.half,0,{{0,0},0}));
    assert(!world.at(0,0,-1)&&!world.at(0,0,25));
    const auto empty=integrate(Light{0,1},2.);
    assert(world.put(-world.half,-world.half,empty));
    assert(world.put(world.half-1,world.half-1,empty));
    assert(world.at(0,0,24)->sum.area==4.);
    assert(world.at(-1,-1,23)->sum.area==2.);
    assert(!world.at(-1,0,23));
    assert(world.erase(-world.half,-world.half));
    assert(world.erase(world.half-1,world.half-1));
    assert(!world.at(0,0,24));

    using Grid=Parents<16>;
    std::array<Return,16*16> source;
    std::array<Return,Grid::count> dense;
    std::array<int,16*16> indices;
    for(int k=0;k<256;k++){
        // Two layers may be anticorrelated. Occlude before taking the mean.
        const Light front{(k%7)*.003,(k%3)*.5};
        const Light rear{(k%11)*.1,.125};
        source[k]=integrate(front.over(rear),.4+(k%17)*.021);
        indices[k]=k;
    }
    std::mt19937 gen(123456);
    int checks=0;
    for(int cycle=0;cycle<16;cycle++){
        std::shuffle(indices.begin(),indices.end(),gen);
        for(int k:indices){
            assert(world.put(-16+k%16,k/16,source[k]));
            const auto group=world.at(-1,0,4);
            assert(group&&group->complete==(k==indices.back()));
        }
        Grid::collect(dense.data(),[&](int i,int j){return source[16*j+i];});
        for(int level=1;level<=4;level++)for(int k:indices){
            const auto* node=world.at(-16+k%16,k/16,level);
            assert(node&&node->complete);
            const auto e=dense[Grid::offset(level)+(k/16>>level)*(16>>level)+(k%16>>level)];
            assert(node->sum.total.power==e.total.power);
            assert(node->sum.total.clear==e.total.clear);
            assert(node->sum.area==e.area);
            ++checks;
        }
        const auto initial=world.at(-1,0,24)->sum;
        const auto untouched=world.at(-15,13,2)->revision;
        for(int j=0;j<800;j++){
            assert(world.put(-1,1,integrate(Light{1.e30,0},1.)));
            for(int level=0;level<=24;level++){
                const auto* a=world.at(-1,1,level);
                assert(a->revision==world.revision()&&a->sum.total.power>=1.e30);
                assert(a->complete==(level<=4));
            }
            assert(world.put(-1,1,source[31]));
            assert(world.at(-1,0,24)->sum.total.power==initial.total.power);
        }
        assert(world.at(-15,13,2)->revision==untouched);
        assert(world.erase(-1,1));
        assert(!world.at(-1,1,4)->complete);
        assert(!world.erase(-1,1));
        assert(world.put(-1,1,empty)&&world.at(-1,1,4)->complete);
        assert(world.at(-1,1,4)->sum.total.clear>initial.total.clear);
        world.clear();
        assert(!world.at(-1,1,4));
    }
    std::printf("%d exact comparisons, 12800 edit/restore cycles across 25 levels\n",checks);
}
