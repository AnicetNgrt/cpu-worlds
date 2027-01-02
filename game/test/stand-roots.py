"""Run python3 game/test/stand-roots.py. Only a C++17 compiler is required.

Exercise the game's root cache and chart visit loop without a world map.
All the positions collide in one set. Eight hits near the end of the walk
must survive the fills at its start, even with completions out of order.
"""
import os
from pathlib import Path
import subprocess
import tempfile

header = Path(__file__).resolve().parents[1] / 'scene/render/stands.hpp'
source = header.read_text()
optic = header.with_name('stand-optics.hpp').read_text()


def section(first, after):
    start = source.index(first)
    return source[start:source.index(after, start)]


hot = optic[optic.index('    static const Page& page('):optic.index('    // Convolve the projected ellipsoid')]


test = r"""
#include <algorithm>
#include <atomic>
#include "stand-vacancy.hpp"
namespace civ {
    struct Growth {};
    std::atomic<const Growth*>& growthSlot(){static std::atomic<const Growth*> g{nullptr};return g;}
}
using peri::geo::RootVacancies;
unsigned mixBits(unsigned x){return x*0x756b4371u;}
#include <cassert>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

struct Crew {
    template<class Make> void run(size_t n, Make make) { while(n) make(--n); }
};
struct Range {
    using Vec = int;
""" + section('    using Planting=', '    struct Tile {') + r""";
    struct Tile {
        int axis,side,i,j;
        Planting owner=nullptr;
        Vec center=0;
        float bound=2;
        std::vector<int> trees;
        static inline int made=0,live=0;
        Tile(){ ++live; }
        ~Tile(){ --live; }
        void generate(int a,int s,int x,int y,Vec,Planting plan){ ++made; axis=a;side=s;i=x;j=y;owner=plan;if(owner)trees.push_back(1); }
        bool matches(int a,int s,int x,int y,Planting plan)const{return owner==plan&&axis==a&&side==s&&i==x&&j==y;}
    };
""" + section('    struct Keep {', '    // Wild trees and') + section(
    '    struct Footprint {', '    struct Crown{'
) + r"""
    static auto frame(int axis,int n,bool telephoto,Crew* crew){
        struct {Crew* crew;Vec sun;} garden{crew,1};
        constexpr int sign=1;
        std::vector<std::shared_ptr<const Tile>> shown;
""" + section('        struct Visit {', '        for(int j=jl;j<=jr;j++)for(auto span:') + r"""
        for(int k=0;k<n;k++){
            const int i=(k-128)*32,j=0;
            const bool boundary=k%3==0;
            Footprint* record=nullptr;
""" + section('            auto held=local(axis,sign,i,j,garden.sun,false,Keep{},plan);', '            auto* record=visit.record;') + r"""
            const int k=int(shown.size());
            assert(held&&held->matches(axis,sign,(k-128)*32,0,plan));
            assert(boundary==(k%3==0));
            shown.push_back(held);
        }
        assert(int(shown.size())==n);
        return shown;
    }
};
struct Optics {
    using TreeRange=Range;
    using Vec=int;
    struct Context {int axis=0,sign=1;Range::Planting plan=Range::planting();};
    struct Page {
        int i,j,axis,sign;
        bool filled=false;
        Range::Planting owner=nullptr;
""" + optic[optic.index('        bool same(int x,int y,const Context&'):optic.index('        IN_LEAVES void generate(int x,int y,const Context&')] + r"""
        void generate(int x,int y,const Context& c,Vec){
            i=x;j=y;axis=c.axis;sign=c.sign;filled=true;owner=c.plan;
        }
    };
""" + hot + r"""
};

int main(){
    Crew reverse;
    for(int a:{0,1}) {
        int before=Range::Tile::made;
        for(int k=248;k<256;k++)Range::local(a,1,(k-128)*32,0,1);
        auto first=Range::frame(a,256,false,a?nullptr:&reverse);
        assert(Range::Tile::made-before==256);
        // Only the freshly built prefix is published to the weak table.
        first.resize(248);
        auto second=Range::frame(a,248,true,a?&reverse:nullptr);
        assert(first==second&&Range::Tile::made-before==256);
    }
    assert(Range::Tile::live==8);
    // Keep references from before publication through a visit after it.
    Range::Footprint bounds;
    Range::Footprint::Item sample;
    auto first=Range::local(0,1,6,8,1);
    Range::Aside::put(first);
    bounds.remember(*first);
    assert(bounds.get(6,8,1,sample,nullptr)&&sample.bound<0);
    Optics::Context initial;
    assert(Optics::page(6,8,initial,1).filled);
    for(int y=7;y<=9;y++)for(int x=9;x<=11;x++)RootVacancies(false).note(0,1,x,y);
    assert(!Optics::page(10,8,initial,1).filled);
    static const civ::Growth town;
    civ::growthSlot().store(&town);
    Optics::Context current;
    assert(!Range::Aside::get(0,1,6,8,&town));
    assert(!bounds.get(6,8,1,sample,&town));
    auto now=Range::local(0,1,6,8,1);
    assert(first!=now&&now->owner==&town);
    bounds.remember(*now);
    assert(bounds.get(6,8,1,sample,&town)&&sample.bound==2);
    assert(bounds.get(6,8,1,sample,nullptr)&&sample.bound<0);
    for(int repeat=0;repeat<3;repeat++){
        assert(Optics::page(6,8,current,1).owner==&town);
        assert(Optics::page(10,8,current,1).owner==&town);
        assert(Optics::page(6,8,initial,1).owner==nullptr);
        assert(!Optics::page(10,8,initial,1).filled);
    }
}
"""
with tempfile.TemporaryDirectory() as work:
    exe = Path(work) / 'stand-roots'
    subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', '-pthread',
                    '-I', str(header.parent), '-x', 'c++', '-', '-o', exe], input=test, text=True, check=True)
    subprocess.run([exe], check=True)
