#!/usr/bin/env python3
"""Compare saved root climate against the 16-lane day() result on an AVX-512 worker.

The root can be visited in any season, including after a camera switch.
Exercise the snow threshold and the decision to omit a root that stays dry.
"""
from pathlib import Path
import os
import subprocess
import tempfile

scene = Path(__file__).resolve().parents[1] / 'scene'
render = scene / 'render'


def extract(name, begin, end):
    source = (render / name).read_text()
    start = source.index(begin)
    return source[start:source.index(end, start)]


climate = extract('land-plants.hpp', 'struct CrownClimate {', 'inline Day day(')
bough = extract('stands.hpp', 'struct Bough{', '    struct Tile {')
formula = extract('land-plants.hpp', 'o.held=o.white*smooth', ';return o;').replace('o.held=', '').replace('o.white', 'white')
code = r'''
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdio>
#include "core.h"
#include "simd.hpp"
using namespace peri;
namespace civ {struct Bed;}
'''+climate+bough+r'''
int main(){
    static_assert(sizeof(Bough)==120);
    static_assert(sizeof(CrownClimate)==16);
    unsigned seed=0x5ca12295;
    auto random=[&](){seed=seed*1664525u+1013904223u;return (seed>>8)*(1.f/16777216.f);};
    int covered=0,dead=0,absent=0,mismatch=0,seen=0;
    for(int batch=0;batch<(1<<19);batch++){
        F white,mean,swing,known,air;
        float drought[16];
        for(int i=0;i<16;i++){
            mean.v[i]=260.f+24.f*random();
            swing.v[i]=56.f*(random()-.5f);
            known.v[i]=i==0?0.f:i<8?1.f:random();
            white.v[i]=i==1?0.f:i<7?1.f:random();
            air.v[i]=2.05f*(random()-.5f);
            drought[i]=i==2?2.f:i==3?0.f:random();
            if(i==4||i==5){mean.v[i]=i==4?266.f:274.f;swing.v[i]=0.f;}
        }
        const F held=known*('''+formula+r''');
        for(int i=0;i<16;i++){
            const CrownClimate root{known.v[i],white.v[i],mean.v[i],swing.v[i]};
            const float q=drought[i];
            const bool stored=known.v[i]>0.f&&known.v[i]*white.v[i]>q;
            const float expected=held.v[i]>q?-held.v[i]:q;
            const float got=stored?root.stress(q,air.v[i]):q;
            mismatch+=std::bit_cast<uint32_t>(got)!=std::bit_cast<uint32_t>(expected);
            seen++;covered+=expected<0.f;dead+=q>1.f;absent+=!stored;
        }
    }
    std::printf("Bough %zu bytes, climate %zu. %d direct samples, %d carrying snow, %d dead, %d need no slot. Exact mismatches %d.\n",
                sizeof(Bough),sizeof(CrownClimate),seen,covered,dead,absent,mismatch);
    return mismatch!=0;
}
'''
with tempfile.TemporaryDirectory() as d:
    name = Path(d) / 'climate.cpp'
    name.write_text(code)
    exe = Path(d) / 'climate'
    subprocess.run([os.environ.get('CXX', 'g++'), '-O3', '-ffp-contract=off', '-march=x86-64-v4',
                    '-std=c++20', '-I' + str(scene), '-I' + str(render), name, '-o', exe], check=True)
    subprocess.run([exe], check=True)
