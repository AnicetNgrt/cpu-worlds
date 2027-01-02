// g++ -std=c++17 -O2 -Igame/scene/render game/test/area-sheet.cpp
#include "area-sheet.hpp"
#include <cassert>
#include <cmath>
#include <random>

int main(){
    using Sheet=peri::footprint::AreaSheet<3>;
    constexpr int n=33,m=19;
    auto leaf=[](int x,int y){return Sheet::Value{1.,double(3*x-y),double((x*313+y*7)%17)/13.};};
    auto make=[&](double weight){
        return Sheet(n,m,[&](int y,Sheet::Value* row){
            for(int x=0;x<n;x++)row[x]=leaf(x,y);
            if(y==5)row[7][2]+=weight;
        });
    };
    const auto full=make(0),grown=make(1),cut=make(-.25);
    std::mt19937 dice(23);
    auto pick=[&](int max){return double(dice()%((max+8)*64))/64.-4.;};
    auto agree=[](double a,double b){assert(std::abs(a-b)<2.e-10*(1.+std::abs(a)));};
    for(int k=0;k<20000;k++){
        double x0=pick(n),x1=pick(n),y0=pick(m),y1=pick(m);
        if(k%2){if(x1<x0)std::swap(x0,x1);if(y1<y0)std::swap(y0,y1);}
        const auto bar=[](double a,double b,int i){return std::max(0.,std::min(b,i+1.)-std::max(a,double(i)));};
        const auto old=full.sum(x0,y0,x1,y1),born=grown.sum(x0,y0,x1,y1),less=cut.sum(x0,y0,x1,y1);
        Sheet::Value brute{};
        for(int y=0;y<m;y++)for(int x=0;x<n;x++){
            const double area=bar(x0,x1,x)*bar(y0,y1,y);
            const auto v=leaf(x,y);
            for(unsigned c=0;c<brute.size();c++)brute[c]+=v[c]*area;
        }
        const double change=bar(x0,x1,7)*bar(y0,y1,5);
        for(unsigned c=0;c<brute.size();c++){
            agree(old[c],brute[c]);agree(born[c],old[c]+(c==2?change:0.));
            agree(less[c],old[c]-(c==2?.25*change:0.));
        }
    }
    for(int span=1;span<=64;span*=2){
        const int x=(7/span)*span,y=(5/span)*span;
        agree(grown.sum(x,y,x+span,y+span)[2]-full.sum(x,y,x+span,y+span)[2],1.);
    }
}
