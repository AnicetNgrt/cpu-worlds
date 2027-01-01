#!/usr/bin/env python3
"""Check static lamp output and animated suit geometry in Rim City's real header set."""
import json
import os
from pathlib import Path
import subprocess
import tempfile

game = Path(__file__).resolve().parents[1]
files = json.loads((game / 'places/rim-city/files.json').read_text())
source = r'''
#include <cassert>
#include <cstring>
#include <thread>
#include "steps.hpp"
#include "civ-form.hpp"
#include "suit.hpp"

namespace {
using namespace civ::life;
template<class N>
bool exact(N a,N b){return std::memcmp(&a,&b,sizeof(N))==0;}
template<class A,class B>
bool samePoint(A a,B b){return exact(a.x,b.x)&&exact(a.y,b.y)&&exact(a.z,b.z);}

void check(uint32_t seed,int pose,double time){
    SuitForm actor(seed,time,pose);
    auto lights=actor.spots();
    // Geometry belongs to the current instant, down to grip contacts.
    const Suit moving(seed,time,pose);
    assert(samePoint(actor.q.lampAt(),moving.lampAt()));
    for(int h=0;h<2;++h)for(int f=0;f<5;++f)for(int j=0;j<4;++j)
        assert(samePoint(actor.q.p.fj[h][f][j],moving.p.fj[h][f][j]));
    // Reconstruct the old lamp independently for each request.
    const Suit rest(seed,0,pose);
    if(rest.dark){assert(lights.empty());return;}
    assert(lights.size()==1);
    auto& lamp=lights[0];
    const V d=unit(rest.p.hd.out(V{0,-.62f,-1})-rest.p.hd.out(V{0,0,0}));
    assert(samePoint(lamp.at,SuitForm::out(rest.lampAt()+d*.035f)));
    assert(samePoint(lamp.aim,SuitForm::out(d)));
    assert(lamp.power.x==1.4&&lamp.power.y==1.4*.90&&lamp.power.z==1.4*.74);
    assert(lamp.size==.018&&lamp.edge==.643&&lamp.full==1.&&lamp.reach==16.);
    lamp.power.x=0; // Mutating a returned vector must not affect another actor.
    assert(actor.spots().at(0).power.x==1.4);
}
void exercise(unsigned owner){
    for(int p=SuitStands;p<=SuitSits;++p)
        for(uint32_t seed:{0u,42u,0x80000000u,0xffffffffu})
            check(seed,p,owner*.35);
    // Shared identities first, then more unique suits than the cache can hold.
    for(unsigned i=0;i<768;++i){
        uint32_t seed=i<64?i:1000+8*i+owner;
        check(seed,int(i%6),i*.31+owner);
    }
}
}
int main(){
    std::thread threads[8];
    for(unsigned i=0;i<8;++i)threads[i]=std::thread(exercise,i);
    for(auto& thread:threads)thread.join();
    for(int p=SuitStands;p<=SuitSits;++p){
        check(42u,p,947.25);
        check(0xdeadbeefu,p,910.1);
        check(0xdeadbeefu,p,7.3);
    }
}
'''
with tempfile.TemporaryDirectory() as temporary:
    root = Path(temporary)
    for name, location in files.items():
        dest = root / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.symlink_to(game / location)
    includes = ['kit/civ/structure', 'tree/render', 'kit',
                'kit/civ/history/shared6', 'kit/civ/worlds/engine', 'kit/civ/fleet/engine']
    (root / 'lights.cpp').write_text(source)
    subprocess.run([os.environ.get('CXX', 'clang++'), '-std=c++17', '-O2', '-pthread',
                    '-march=x86-64-v3', '-ffp-contract=off', '-fno-fast-math',
                    '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
                    *['-I' + folder for folder in includes], 'lights.cpp', '-o', 'lights'],
                   check=True, cwd=root)
    subprocess.run([root / 'lights'], check=True, cwd=root)
print('Suit lights, poses, grip contacts and concurrent lookup verified.')
