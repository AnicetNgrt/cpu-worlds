// Build with -std=c++17 -ffp-contract=off, with and without -march=x86-64-v3.
#include "../scene/render/civ-scatter.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>

using namespace civ::scatter;

static void same(Angle a,Angle b){
    assert(a.z==b.z&&a.x==b.x&&a.y==b.y);
    assert(std::abs(a.z*a.z+a.x*a.x+a.y*a.y-1)<1e-14);
}

static void check(double u,double v){
    for(int count=1;count<=8;++count)for(int q=0;q<count;++q){
        const double r=(q+u)/count,t=2.399963*q+.4+6.2831853*v;
        same(start(u,v,q,count),{std::sqrt(1-r),std::sqrt(r)*std::cos(t),std::sqrt(r)*std::sin(t)});
        for(int turn=0;turn<=3;++turn){
            const double s=std::fmod(.5+.7548776662*(q+1)+.31*turn+u,1.);
            const double a=6.2831853*std::fmod(.5+.5698402910*(q+1)+.47*turn+v,1.);
            same(next(u,v,q,turn),{std::sqrt(1-s),std::sqrt(s)*std::cos(a),std::sqrt(s)*std::sin(a)});
        }
    }
}

// Compare equal-weight eight-ray rules to the complete 4x4 rule for
// incident radiance max(0, dot(H, direction)) with H around the sphere.
static void isolatedSurfaces(){
    double projection[7*32][16],target[7*32]{};
    for(int p=0;p<16;++p){
        double u,v;
        offsets(p,true,false,u,v);
        const auto d=start(u,v,0,1);
        for(int k=0;k<7*32;++k){
            const double z=(k/32-3)/3.,phi=(k%32)*std::acos(-1.)/16;
            const double a=z*d.z+std::sqrt(1-z*z)*(std::cos(phi)*d.x+std::sin(phi)*d.y);
            projection[k][p]=std::max(0.,a);
            target[k]+=projection[k][p]/16;
        }
    }
    const auto loss=[&](unsigned mask){
        double error=0;
        for(int k=0;k<7*32;++k){
            double s=0;
            for(unsigned m=mask;m;m&=m-1)s+=projection[k][__builtin_ctz(m)];
            const double diff=s/isolatedCount-target[k];
            error+=diff*diff;
        }
        return error;
    };
    unsigned chosen=0;
    for(int p:isolated){
        assert(p>=0&&p<16);
        chosen|=1u<<p;
    }
    assert(__builtin_popcount(chosen)==isolatedCount);
    const double bound=loss(chosen);
    for(unsigned m=1;m<(1u<<16);++m)
        if(__builtin_popcount(m)==isolatedCount)assert(loss(m)>=bound-1e-12);
}

int main(){
    for(int count:{16,64}){
        bool seen[64]{};
        for(int i=0;i<count;++i){
            double u,v;
            offsets(i,false,count==64,u,v);
            assert(u==.5&&v==0);
            check(u,v);
            offsets(i|(count==64?64:0),true,count==64,u,v);
            const int index=int(u*count);
            assert(index>=0&&index<count&&!seen[index]);
            seen[index]=true;
            assert(u==(index+.5)/count);
            assert(v==double(index*(count==16?7:19)%count)/count);
            check(u,v);
            check(u,std::fmod(v+.19,1.));
            check(std::fmod(u+.07,1.),v);
        }
    }
    isolatedSurfaces();
    std::puts("sky phases, bounces and isolated surfaces passed");
}
