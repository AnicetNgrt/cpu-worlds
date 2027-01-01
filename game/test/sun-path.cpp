// On an AVX-512 build VM at the repository root:
// c++ -std=c++20 -O2 -march=x86-64-v4 -ffp-contract=off -Igame/scene game/test/sun-path.cpp -o /tmp/sun-path && /tmp/sun-path
#ifdef NDEBUG
#error Enable assertions for this test
#endif
#define PART_ALL
#include <memory>
#include <utility>
#include "../scene/core.h"
#include "../scene/render/sunfield.hpp"
#include <cassert>
#include <limits>

using namespace peri;
using radiometry::GasPath;

// One lit ray keeps a packet alive. A missed surface in another lane
// must neither index outside the gas table nor affect the other rays.
static void check(const GasPath& gas,F h,F mu){
    const auto base=gas.both(h,mu,mu);
    const float nan=std::numeric_limits<float>::quiet_NaN();
    for(int lane=0;lane<16;lane++){
        Mask missing=1u<<lane;
        for(int mode=0;mode<3;mode++){
            F z=mode==0?sel(missing,F(nan),h):h;
            F d=mode==0?mu:sel(missing,F(mode==1?nan:std::numeric_limits<float>::infinity()),mu);
            auto compare=[&](V x,V y){
                for(auto pair:{std::pair{x.x,y.x},std::pair{x.y,y.y},std::pair{x.z,y.z}}){
                    for(int i=0;i<16;i++){
                        float v=pair.first.v[i];
                        assert(std::isfinite(v)&&v>=0&&v<=1.00001f);
                        if(i!=lane)assert(v==pair.second.v[i]);
                    }
                }
            };
            compare(gas.light(z,d),base.key);
            compare(gas.light(z,d,true),base.rim);
            auto both=gas.both(z,d,d);
            compare(both.key,base.key);
            compare(both.rim,base.rim);
        }
    }
}
int main(){
    for(int body:{0,3,4}){
        auto gas=std::make_unique<GasPath>(body);
        check(*gas,.001f,.25f);
        F h,mu;
        for(int i=0;i<16;i++){
            h.v[i]=float(gas->p.cap)*i/16;
            mu.v[i]=(i-4)*.08f;
        }
        check(*gas,h,mu);
    }
}
