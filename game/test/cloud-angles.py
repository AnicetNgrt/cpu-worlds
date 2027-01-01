"""Run python3 game/test/cloud-angles.py on the build VM.

Exercise the real angular lens and the shared packet layout. The global
grid must stay fixed when the window moves. A zoom must not cut off the
chart at the boundary between the full plate and a moving window.
"""
import os
from pathlib import Path
import subprocess
import tempfile


root = Path(__file__).resolve().parents[2]
header = (root / "game/scene/render/convection.hpp").read_text()


def section(first, last):
    begin = header.index(first)
    return header[begin:header.index(last, begin)]


program = r"""
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <vector>
struct Vec { float x,y,z; };
struct Camera {
    int w=1920,h=1080;
    float tanHalf=1;
    double nearEye[3]={0,0,0};
    Vec forward;
};
constexpr float R=71.49f;
bool gyres=true;
namespace atmosphere {
    struct Field { bool hasGyres() const { return gyres; } };
    Field fields[2];
}
static bool refinePressure(){return true;}
constexpr int nx=4,ny=4,lanes=LANES;
struct Transfer { float data[5*lanes]; };
""" + section("static constexpr int chartN=", "static inline float shoulderOfChart") + section(
    "static constexpr int beamX=4", "static constexpr int shiftX="
) + section("struct SharedBeams {", "    static constexpr unsigned busy=") + r"""
};
// Exercise the same reconstruction used by gather and register shuffles.
using F=float;
F hi(F x,F y){return std::max(x,y);}
F sat(F x){return std::clamp(x,0.f,1.f);}
F sel(bool c,F x,F y){return c?x:y;}
F mix(F x,F y,F t){return x+t*(y-x);}
F ease(F x){return x*x*(3-2*x);}
void flash(){
    struct Entry { F weight; };
    Entry samples[16]={};
    F rowX[2]={.25f,.75f},b=.5f;
    // A filament is on a negative outer lobe of a bright background.
    samples[1].weight=-.0625f;
    samples[5].weight=.5625f;
    samples[10].weight=.5f;
    F taps[16];
    auto sample=[&](int j){return taps[j];};
""" + section("        auto reconstruct=[&](int ch,auto sample){", "        auto sum=[&](int ch){") + r"""
    for(F sky:{.02f,.25f,1.f,40.f}){
        for(F& x:taps)x=sky;
        assert(std::abs(reconstruct(0,sample)-sky)<1e-5f);
        taps[1]=sky*2;
        assert(std::abs(reconstruct(0,sample)-.9375f*sky)<1e-5f);
        taps[1]=sky*100;
        assert(std::abs(reconstruct(1,sample)-sky)<1e-5f);
        assert(reconstruct(3,sample)<0); // Transmission has its own clamp.
    }
}
int main(){
    flash();
    using B=SharedBeams;
    static_assert(B::maxViews==2);
    std::vector<bool> used(B::count);
    for(int i=0;i<B::apertures;++i){
        int j=B::nearAddress(i);
        assert(j>=0&&j<B::count);
        assert(j<B::filters||j>=B::earlyOffset);
        assert(j<B::wideOffset||j>=B::end);
        assert(!used[j]);
        used[j]=true;
    }
    Camera c;
    for(bool wide:{false,true}){
        const float width=wide?physicalWidth():chartN;
        for(float altitude:{.001f,.12f,.4f,.5f,5.f}){
            c.nearEye[2]=R+altitude;
            for(int i=0;i<6;++i){
                // Diagonal, off-axis lens centres exercise all charts.
                c.forward={-.57735027f,.57735027f,.57735027f};
                float prev=0,x=0;
                for(int k=0;k<=20000;++k){
                    c.tanHalf=std::exp(-.00035f*k);
                    float n=density(c,wide);
                    auto a=lens(c,i,wide);
                    assert(!(int(a.x)%16)&&!(int(a.y)%16));
                    assert(std::abs(a.cx-a.x)<=8.002f&&std::abs(a.cy-a.y)<=8.002f);
                    if(n<=width)assert(!a.x&&!a.y&&!a.cx&&!a.cy);
                    if(k&&n>width&&prev<=width)assert(std::abs(a.cx)<1);
                    if(k){
                        assert(n>=prev-.001f&&n<1.002f*prev);
                        assert(std::abs(x-a.cx)<.01f*n);
                    }
                    x=a.cx;
                    prev=n;
                }
            }
        }
        // The extra margin must cover the padded chart at first use.
        assert(.625f*width*1.09f/(1+.25f*1.09f*1.09f)<.5f*extent(wide)-72);
    }
    gyres=false;
    assert(extent(false)==chartSize&&density(c,false)==chartN);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / "lens"
    for lanes in (8, 16):
        subprocess.run(
            [os.environ.get("CXX", "c++"), "-std=c++17", "-O2",
             f"-DLANES={lanes}", "-x", "c++", "-", "-o", binary],
            input=program, text=True, check=True,
        )
        subprocess.run([binary], check=True)
