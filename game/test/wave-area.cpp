// g++ -std=c++17 -O3 -march=x86-64-v4 -ffp-contract=off game/test/wave-area.cpp
#include <algorithm>
#include <cassert>
#include <cstdio>
struct Vec {float x,y,z;};
#include "../scene/render/simd.hpp"
namespace peri::met { F angle(F,F); }
#include "../scene/render/sea-sheet.hpp"
using namespace peri;
using namespace peri::geo::seasheet;
namespace {
double original(const Square& q,int x,int y,int side){
    double total=0;
    for(int j=y;j<y+side;j++)for(int i=x;i<x+side;i++){
        const auto w=q.slope[i+N*j];
        const double a=int16_t(w),b=int16_t(w>>16);
        total+=a*a+b*b;
    }
    return total/(side*side);
}
void compare(double a,double b){
    if(std::abs(a-b)>1.e-6*std::max(1.,std::abs(b))){
        std::fprintf(stderr,"got %.9g, expected %.9g\n",a,b);
        std::abort();
    }
}
void prove(Square& q){
    for(int l=1;l<LEVELS;l++){
        const int n=N>>l;
        for(int y=0;y<n;y++)for(int x=0;x<n;x++){
            F u((x+.5f)/n),v((y+.5f)/n);
            auto t=View::read<true>(q,l,u,v);
            compare(t.energy.v[0],original(q,x<<l,y<<l,1<<l));
        }
    }
}
}
int main(){
    auto t=moment(1.75);
    bool every[BANDS]={true,true,true,true};
    t->need(every);
    for(auto& q:t->square)prove(q);
    Square q;
    q.slope.assign(CELLS,0);
    q.other.assign(CELLS,0);
    for(int sign: {1,2,0}){
        int a=2048*sign;
        q.slope[2*N+16]=uint16_t(-a);
        q.slope[2*N+17]=uint16_t(a);
        q.finish();
        prove(q);
        const auto t=View::read<true>(q,1,F(17.f/N),F(3.f/N));
        assert(t.sx.v[0]==0.f);
        compare(t.energy.v[0],.5*a*a);
        for(int k=1;k<16;k++){
            F u(17.f/N),v(3.f/N);
            auto t=View::read<true>(q,F(k/16.f),u,v);
            compare(t.energy.v[0],.5*a*a*(k/16.));
        }
    }
    std::puts("Wave area agrees with every fine slope, including cancelled pairs.");
}
