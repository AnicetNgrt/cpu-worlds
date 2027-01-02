// Build with Clang, -march=x86-64-v3 -ffp-contract=off -fno-math-errno,
// and the lamp and structure headers resolved for one model.
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <functional>
#include <numeric>
#include <random>
#include <string>
#include <vector>
#include "civ-lampray.hpp"
#ifdef NDEBUG
#error Assertions required
#endif
using namespace civcity::lampray;
namespace {
template<class O>
void check(const Solid& s,const O& a,const Rays8& d,const V8& far,unsigned active){
    unsigned expected=0;
    for(int i=0;i<8;++i)if(active&(1u<<i)){
        double t;
        P normal;
        if(civ::meet(s,two::lane(a,i),two::lane(d,i),FROM,far[i],t,normal))expected|=1u<<i;
    }
    const auto x=two::hits8(s,a,d,far,active);
    assert(expected==x);
    if(__builtin_cpu_supports("avx512f")&&__builtin_cpu_supports("avx512dq")&&
       __builtin_cpu_supports("avx512vl")){
        const auto y=five::hits8(s,a,d,far,active);
        assert(expected==y);
    }
}
// Compare the packet and the index against the original hierarchy.
// Reuse the same note across masks, directions and shortened intervals.
template<class F> void packets(){
    if constexpr(two::Indexed<F>::value){
        F f;
        Part wall;
        Solid block{{0,0,0},{1,0,0},{0,1,0},{0,0,1},{.12,1.,.15}};
        for(int i=-9;i<=9;++i){
            block.c={i*.4,.5,.5*(i&1)};
            wall.solid.push_back(block);
        }
        const int row=f.add(std::move(wall));
        Part hall;
        for(int i=-1;i<=1;++i){
            Copy copy{row,{.25*i,0.,double(i)},{1,0,0},{0,1,0},{0,0,1}};
            copy.sx=1.2;copy.sy=.8;copy.sz=1.1;
            hall.copy.push_back(copy);
        }
        const int root=f.add(std::move(hall));
        f.compile(root);
        Body note2,note5;
        int stops=0,passes=0;
        std::mt19937 gen(37);
        auto pick=[&](){return double(gen())/gen.max()*2.-1.;};
        for(int i=0;i<10000;++i){
            Rays8 a{},d{};
            V8 far{};
            unsigned want=i%4==0?1u<<(i%8):i%4==1?3u:i%4==2?255u:i&255;
            unsigned expected=0;
            const P centre{4.*pick(),1.1*pick(),-3};
            for(int j=0;j<8;++j){
                const P p=centre+P{.3*pick(),.2*pick(),.3*pick()};
                const P v=P{i%3?.3*pick():.1,.2*pick(),1}.unit();
                a.x[j]=p.x;a.y[j]=p.y;a.z[j]=p.z;
                d.x[j]=v.x;d.y[j]=v.y;d.z[j]=v.z;
                civ::Found hit;
                hit.t=9.;
                const bool blocked=f.traceBase(root,p,v,FROM,hit);
                far[j]=j==2?.4:j==1?hit.t:j==3?std::nextafter(hit.t,10.):9.;
                if(want&(1u<<j)){
                    if(blocked&&hit.t<far[j]){++stops;expected|=1u<<j;}
                    else ++passes;
                }
            }
            bool deeper=false;
            assert(two::Doors::many(f,root,a,d,far,want,note2,deeper)==expected&&!deeper);
            if(__builtin_cpu_supports("avx512f")&&__builtin_cpu_supports("avx512dq")&&
               __builtin_cpu_supports("avx512vl"))
                assert(five::Doors::many(f,root,a,d,far,want,note5,deeper)==expected&&!deeper);
        }
        assert(stops>5000&&passes>5000);
    }
}
}
int main(){
    packets<Forest>();
    std::mt19937 gen(7117);
    auto pick=[&](){return double(gen())/gen.max()*2.-1.;};
    int hits=0;
    for(int i=0;i<60000;++i){
        const int shape=i%10;
        Solid s{{0,0,0},{1,0,0},{0,1,0},{0,0,1},{1,1,1}};
        if(i%3==0){
            const auto theta=pick()*3.14;
            const auto c=std::cos(theta),t=std::sin(theta);
            s.u={c,t,0};s.v={-t,c,0};s.h={.3+std::abs(pick()),.12+std::abs(pick()),.07+std::abs(pick())};
            s.c={pick()*.3,pick()*.3,pick()*.3};
        }
        auto* k=s.s;
        if(shape<=3){
            s.kind=civ::Arch;
            k[0]=pick()*.1;k[1]=pick()*.1;k[2]=.48;k[3]=.72;
            if(shape==1)k[4]=.2;
            if(shape==2)k[5]=.5;
            if(shape==3){k[4]=k[0];k[5]=k[1];k[6]=.9;k[7]=1.;}
        }else if(shape<=5){
            s.kind=civ::Shell;
            k[0]=pick()*.1;k[1]=.9;k[2]=.8;k[3]=.7;
            if(shape==5){k[4]=-.01;k[5]=1.;k[6]=.95;k[7]=.92;}
        }else if(shape==6){
            s.kind=civ::Groin;
            k[0]=-.1;k[1]=.1;k[2]=.6;k[3]=.55;
            k[4]=.2;k[5]=-.1;k[6]=.55;k[7]=.7;
        }else s.kind=shape==7?civ::Box:shape==8?civ::Cylinder:civ::Oval;
        Rays8 a{},d{};
        V8 far{};
        for(int j=0;j<8;++j){
            P p{2.*pick(),2.*pick(),2.*pick()},v=P{pick(),pick(),pick()}.unit();
            if(j==0){p={.5*pick(),0,3};v={0,0,-1};}
            if(j==1){p={1,1,1};v={0,-1,0};}
            if(j==2)v={1e-16,0,1};
            if(j==3)v={0,1,-1e-15};
            if(j==4)p={0,0,0};
            a.x[j]=p.x;a.y[j]=p.y;a.z[j]=p.z;
            d.x[j]=v.x;d.y[j]=v.y;d.z[j]=v.z;
            double t;P normal;
            double limit=j==7?.05:5.;
            if(civ::meet(s,p,v,FROM,limit,t,normal)){
                ++hits;
                if(i%4==0)limit=t;
                if(i%4==1)limit=std::nextafter(t,6.);
            }
            far[j]=limit;
        }
        const unsigned mask=i%3?255u:i&255;
        check(s,a,d,far,mask);
        check(s,two::lane(a,i%8),d,far,mask);
    }
    assert(hits>50000);
    std::printf("Matched 120000 shadow packets with individual intersections (%d initial contacts)\n",hits);
}
