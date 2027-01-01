// c++ -std=c++17 -O3 -march=x86-64-v4 planets/check/table-cell.cpp -o /tmp/table-cell
// Packets at the horizon contain a mixture of missed rays and terrain.
#include "../../game/scene/core.h"
#include "../../game/scene/render/simd.hpp"
#include "../../game/scene/render/table-cell.hpp"
#include <cassert>
#include <limits>

int main(){
    using namespace peri;
    constexpr int n=1024;
    constexpr float inf=std::numeric_limits<float>::infinity();
    alignas(64) float samples[16]={NAN,-inf,inf,0.f,.75f,1.f,1.25f,22.75f,
        -.125f,31.25f,n-.25f,float(n),n+.5f,-0.f,-1.e30f,1.e30f};
    alignas(64) float table[n+1];
    for(int k=0;k<=n;k++)table[k]=float(k);
    for(int pos=0;pos<16;pos++){
        for(int i=0;i<16;i++){
            float t=samples[i];samples[i]=samples[pos];samples[pos]=t;
            const auto c=TableCell::at<n>(_mm512_load_ps(samples));
            const I k=toI(c.start);
            alignas(64) int indices[16];
            _mm512_store_si512(indices,k);
            for(int j:indices)assert(j>=0 && j<n);
            F a=_mm512_i32gather_ps(k,table,4),b=_mm512_i32gather_ps(k,table+1,4);
            alignas(64) float out[16];
            _mm512_store_ps(out,(a+(b-a)*c.fraction).v);
            for(int j=0;j<16;j++){
                const float f=samples[j];
                assert(out[j]==(!(f>0.f)?0.f:f>=n?float(n):f));
            }
            samples[pos]=samples[i];samples[i]=t;
        }
    }
}
