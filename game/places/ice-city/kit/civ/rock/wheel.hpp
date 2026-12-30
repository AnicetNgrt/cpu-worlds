#pragma once
// A cart wheel as wheelwrights build it: felloes under an iron tyre, a hub, ten spokes. Its axle runs along the local z of b. c: middle, r: radius to the tread.
#include "ground.hpp"
namespace civ::rock {
inline void wheel(Build& b,P c,double r,double turn=0){
    const int n=16;const auto on=[&](double a,double q,double z){return c+P{q*std::cos(a),q*std::sin(a),z};};const double wide=.035;
    for(int i=0;i<n;++i){const double a=turn+(i+.5)*2*M_PI/n,half=r*std::tan(M_PI/n);const P u=b.turn({-std::sin(a),std::cos(a),0}),v=b.turn({std::cos(a),std::sin(a),0}),w=b.turn({0,0,1});
        for(int k:{0,1}){Solid& s=b.put(Box,on(a,k?r-.006:r-.05,0),{half*(k?1.:.93),k?.006:.038,k?wide+.004:wide},k?Rust:Timber);s.u=u;s.v=v;s.w=w;}}
    b.rod(on(0,0,-.10),on(0,0,.10),.075,Timber);b.rod(on(0,0,-.13),on(0,0,.13),.035,Dark);
    for(int i=0;i<10;++i){const double a=turn+i*M_PI/5;b.rod(on(a,.06,0),on(a,r-.07,0),.021,Timber);}
}
}
