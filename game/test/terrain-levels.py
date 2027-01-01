"""Run python3 game/test/terrain-levels.py on an AVX-512 build machine.

Exercise the real level selector. Compare the sequence of visited levels and
every returned weight, including masked lanes at powers of two and cliffs.
"""
import os
from pathlib import Path
import subprocess
import tempfile


root = Path(__file__).resolve().parents[2]
header = (root / "game/scene/render/land-sheet.hpp").read_text()
start = header.index("template<class Use> inline void levels(")
end = header.index("\n}", start) + 2
test = r"""
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <random>
#include <cstdint>
#include <limits>
struct Vec{float x,y,z;};
#include "game/scene/render/simd.hpp"
using namespace peri;
struct Row {unsigned n,levels;};
struct Square {double half;};
template<class Use> inline void reference(F footprint,const Square& q,const Row& r,Use&& use){
    const float top=float(r.levels-1);F l=0.f,part=0.f;const F wide=footprint*float(1.25*r.n/(2*q.half));
    if(any(wide>1.f)){F w=hi(1.f,wide),e=0.f;for(int z=0;z<int(top);z++){const auto big=w>1.9999999f;w=sel(big,w*.5f,w);e=sel(big,e+1.f,e);}l=e;part=sel(e>top-.5f,F(0.f),lo(1.f,w-1.f));}
    for(int k=0;k<int(r.levels);k++){const F w=mask(1.f-part,absF(l-float(k))<.5f)+mask(part,absF(l-float(k-1))<.5f);if(any(w>0.f))use(k,w);}
}
constexpr int LEVELS=14;
""" + header[start:end] + r"""
struct Log { int count=0,id[14]={};F weight[14]{};void operator()(int i,F w){if(count>=14||i<0||i>13)std::abort();id[count]=i;weight[count++]=w;}};
int main(){
    std::mt19937 rng(1735);
    int packets=0;
    for(unsigned layers=1;layers<=14;layers++)for(int trial=0;trial<180000;trial++){
        Row r{unsigned(1<<(2+rng()%12)),layers};
        Square q{trial%4==0?.625*r.n:std::ldexp(double(1+(rng()%1024)/1024.),int(rng()%28)-3)};
        alignas(64) float x[16];
        for(int i=0;i<16;++i){
            float w=std::ldexp(1.f,int(rng()%20)-2);
            if(trial%4==0){if(i%3==1)w=std::nextafter(w,0.f);if(i%3==2)w=std::nextafter(w,INFINITY);}
            else if(trial%4==1){w=std::ldexp(float(1.+rng()/4294967296.),int(rng()%253)-126);}
            else if(trial%4==2){w=i%2?0.f:-w;}
            else w=i%5?std::ldexp(float(1.+rng()/4294967296.),int(rng()%22)-7):INFINITY;

            if(trial>=80000){
                const uint32_t cases[]={0,0x80000000u,1,0x80000001u,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc00000,0xffc00000,0x7faedc45,0xffb00000,0x3f800000,0x40000000,0x40400000,0x3f7fffff};
                uint32_t bits=trial%3==0?rng():cases[rng()%16];
                if(trial%7==0)bits=cases[trial%16];
                std::memcpy(&w,&bits,4);
            }
            x[i]=w;
        }
        Log a,b;F footprint=F(_mm512_load_ps(x));reference(footprint,q,r,a);levels(footprint,q,r,b);
        if(a.count!=b.count||std::memcmp(a.id,b.id,a.count*sizeof(int))||std::memcmp(a.weight,b.weight,a.count*sizeof(F))){
           std::fprintf(stderr,"mismatch at %u,%d count=%d or %d\n",layers,trial,a.count,b.count);
           for(float lane:x){uint32_t bits;std::memcpy(&bits,&lane,4);std::fprintf(stderr,"%08x ",bits);}
           std::fprintf(stderr,"\n");return 1;
        }
        ++packets;
    }
    printf("%d packets, %d ordered lane comparisons exact\n",packets,16*packets);
}
"""
with tempfile.TemporaryDirectory() as work:
    exe = Path(work) / "levels"
    subprocess.run([os.environ.get("CXX", "g++"), "-std=c++20", "-O3",
                    "-march=x86-64-v4", "-ffp-contract=off", "-I", root,
                    "-x", "c++", "-", "-o", exe], input=test, text=True, check=True)
    subprocess.run([exe], check=True)
