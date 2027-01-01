#pragma once
#include <cmath>

namespace civ::scatter {
// Assign a different rotation to each pixel. In the 8x8 pattern every
// 4x4 block already spans all heights and all sides of the hemisphere.
inline constexpr int order[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
inline void offsets(int place,bool turn,bool wide,double& u,double& v){
    if(!turn){u=.5;v=0;return;}
    if(wide){
        int m=0;
        for(int k=0;k<3;++k){
            const int a=place>>k&1,b=place>>(3+k)&1;
            m|=((a^b)<<1|b)<<(4-2*k);
        }
        u=(m+.5)/64;v=(m*19%64)/64.;
    }else{
        const int m=order[place];
        u=(m+.5)/16;v=(m*7%16)/16.;
    }
}

// For a thin surface with too few compatible neighbours, sample on the
// surface itself. These are 4x4 pixel positions before the permutation.
// Of all eight-element subsets this one best matches the full sixteen
// directions on a grid of cosine lobes (see test/civ-scatter.cpp).
inline constexpr int isolated[]={0,1,3,5,6,8,11,14};
inline constexpr int isolatedCount=sizeof isolated/sizeof *isolated;

// Local cosine-weighted directions. A surface supplies the three basis
// vectors. Only the sample phase and bounce change these coefficients.
struct Angle {
    double z,x,y;
    template<class P> P from(const P& n,const P& a,const P& b)const{
        return n*z+a*x+b*y;
    }
};
inline Angle at(double squared,double angle){
    const double r=std::sqrt(squared);
    return {std::sqrt(1-squared),r*std::cos(angle),r*std::sin(angle)};
}
inline Angle sky(double u,double v,int sample,int count){
    return at((sample+u)/count,2.399963*sample+.4+6.2831853*v);
}
inline Angle bounce(double u,double v,int sample,int turn){
    return at(std::fmod(.5+.7548776662*(sample+1)+.31*turn+u,1.),
              6.2831853*std::fmod(.5+.5698402910*(sample+1)+.47*turn+v,1.));
}
struct Step {
    double u=-1,v=-1;
    Angle first{},next[2]{};
};
struct Wheel {
    // At 16 phases u*128 is 4 mod 8. At 64 it is odd. The unrotated
    // direction is at 64. Check both coordinates for other samplers.
    Step directions[128];
    Wheel(){
        const auto add=[&](double u,double v){
            directions[int(128*u)]={u,v,sky(u,v,0,1),{bounce(u,v,0,0),bounce(u,v,0,1)}};
        };
        for(int i=0;i<16;++i)add((i+.5)/16,(i*7%16)/16.);
        for(int i=0;i<64;++i)add((i+.5)/64,(i*19%64)/64.);
        add(.5,0);
    }
};
inline const Step* phase(double u,double v){
    if(!(u>=0&&u<1))return nullptr;
    static const Wheel wheel;
    const auto& s=wheel.directions[int(u*128)];
    return s.u==u&&s.v==v?&s:nullptr;
}
inline Angle start(double u,double v,int q,int n){
    if(n==1&&q==0)if(const Step* s=phase(u,v))return s->first;
    return sky(u,v,q,n);
}
inline Angle next(double u,double v,int q,int t){
    if(q==0&&unsigned(t)<2)if(const Step* s=phase(u,v))return s->next[t];
    return bounce(u,v,q,t);
}
}
