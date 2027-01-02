#include "aperture-section.hpp"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>

using peri::footprint::Section;

int main(){
    constexpr unsigned N=32;
    Section<N> integral;
    float leaves[N][N]{};
    auto rebuild=[&]{
        integral.build([&](unsigned i,unsigned j){return leaves[j][i];});
    };
    auto span=[](double a,double b,unsigned i){
        return std::max(0.,std::min(b,i+1.)-std::max(a,double(i)));
    };
    std::uint32_t key=9;
    auto uniform=[&](){
        key=1664525u*key+1013904223u;
        return key/4294967296.;
    };
    for(auto& row:leaves)for(float& v:row)v=float(uniform());
    rebuild();
    for(unsigned k=0;k<16384;k++){
        double x=uniform()*64-16,y=uniform()*64-16;
        double w=uniform()*49,h=uniform()*49;
        double a=x-w*.5,b=y-h*.5,c=x+w*.5,d=y+h*.5;
        double expected=0.;
        for(unsigned j=0;j<N;j++)for(unsigned i=0;i<N;i++)
            expected+=span(a,c,i)*span(b,d,j)*leaves[j][i];
        assert(std::abs(integral.area(a,b,c,d)-expected)<1e-10);
        assert(std::abs(integral.mean(x,y,w,h)*w*h-expected)<1e-10);
    }
    assert(integral.area(17.,8.,12.,16.)==0.);
    assert(integral.mean(20.,6.,0.,1.)==0.);
    assert(integral.mean(16.,16.,64.,64.)*4096.==integral.sum());
    for(auto& row:leaves)for(float& v:row)v=0.f;
    rebuild();
    assert(integral.sum()==0.);
    for(unsigned j=0;j<N;j++)for(unsigned i=0;i<N;i++){
        leaves[j][i]=.75f;
        rebuild();
        for(unsigned w=1;w<=N;w*=2){
            double x=(i/w)*w+.5*w,y=(j/w)*w+.5*w;
            assert(integral.mean(x,y,w,w)*w*w==.75);
        }
        leaves[j][i]=0.f;
        rebuild();
        assert(integral.area(0.,0.,N,N)==0.);
    }
    std::puts("16384 fractional apertures and 1024 source edits over six levels");
}
