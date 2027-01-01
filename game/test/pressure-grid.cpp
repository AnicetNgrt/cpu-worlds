// g++ -std=c++17 -O3 -march=x86-64-v4 -ffp-contract=off game/test/pressure-grid.cpp
#include <algorithm>
#include <cassert>
#include <cstdio>
struct Vec {float x,y,z;};
#include "../scene/render/simd.hpp"
namespace peri {
#include "../scene/render/pressure-planes.hpp"
}
using namespace peri;
int main(){
    size_t cells=0;
    for(int chart=-1;chart<=1;chart+=2){
        F origin=0,direction=0;
        for(int j=0;j<16;++j){
            origin.v[j]=float(chart)*(14.8f+.043f*j);
            direction.v[j]=float(chart)*(.42f+.038f*j);
        }
        const PressureGrid grid(origin,direction);
        const F start=.004f,stop=1.5f;
        const F base=grid.first(start);
        for(int r=0;r<40;r++){
            // Keep the same physical shell when a hull bisects it.
            F split=F(r)*(.001f)+grid.at(base+5.f);
            for(int i=0;i<32;++i){
                const F knot=base+float(i);
                auto whole=grid.section(knot,start,stop,start,stop,0xffff);
                auto left=grid.section(knot,start,stop,start,split,0xffff);
                auto right=grid.section(knot,start,stop,split,stop,0xffff);
                for(int j=0;j<16;j++){
                    assert(left.centre.v[j]==whole.centre.v[j]&&right.centre.v[j]==whole.centre.v[j]);
                    float sum=left.length.v[j]+right.length.v[j];
                    assert(std::abs(sum-whole.length.v[j])<1.e-7f);
                    float m=left.moment().v[j]+right.moment().v[j];
                    assert(std::abs(m-whole.moment().v[j])<2.e-9f);
                    if(right.length.v[j]>0.f){
                        float at=grid.first(split).v[j];
                        assert(at<=knot.v[j]);
                        assert(std::fmod(at-base.v[j],float(PressureGrid::hop))==0);
                    }
                    cells++;
                }
            }
        }
    }
    std::printf("Checked %zu clipped pressure intervals.\n",cells);
}
