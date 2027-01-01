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


def section(first, after):
    start = source.index(first)
    return source[start:source.index(after, start)]


test = r"""
#include <algorithm>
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
    struct Footprint {};
    struct Tile {
        int axis,side,i,j;
        static inline int made=0,live=0;
        Tile(){ ++live; }
        ~Tile(){ --live; }
        void generate(int a,int s,int x,int y,Vec){ ++made; axis=a;side=s;i=x;j=y; }
        bool matches(int a,int s,int x,int y)const{return axis==a&&side==s&&i==x&&j==y;}
    };
""" + section('    struct Keep {', '    // Wild trees and') + section(
    '    template<class Active=Keep> static std::shared_ptr<const Tile> local(', '    struct Crown{'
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
""" + section('            auto held=local(axis,sign,i,j,garden.sun,false);', '            auto* record=visit.record;') + r"""
            const int k=int(shown.size());
            assert(held&&held->matches(axis,sign,(k-128)*32,0));
            assert(boundary==(k%3==0));
            shown.push_back(held);
        }
        assert(int(shown.size())==n);
        return shown;
    }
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
}
"""
with tempfile.TemporaryDirectory() as work:
    exe = Path(work) / 'stand-roots'
    subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', '-pthread',
                    '-x', 'c++', '-', '-o', exe], input=test, text=True, check=True)
    subprocess.run([exe], check=True)
