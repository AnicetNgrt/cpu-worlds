// Compare every exit probe, its reported face and its exact first
// free position with the reference walk on changing cubic shapes.
#include "traffic-draw.cpp"
#include <cassert>
#include <cstdio>
#include <random>
int main(){
    std::mt19937_64 random(1593471);
    auto pick=[&](){return double(random()>>11)*0x1p-53;};
    using craft::P;
    unsigned long long probes=0,checks=0,exits=0,verified=0;
    for(int model=0;model<96;++model){
        craft::Bent shape{};
        shape.z0=-.87;
        shape.z1=shape.z0+std::exp(-2.+pick()*7.);
        const auto scale=std::exp(-3.+4.*pick());
        shape.grow=.03*scale*pick();
        if(model%8==6)shape.wall=.35*scale;
        if(model%8==7)shape.half=model%16>8?1:-1;
        for(int i=0;i<=shape.N;++i){
            auto& m=shape.s[i];
            m.x=.1*scale*std::sin(.55*i);
            m.y=.33*scale*std::cos(.27*i);
            m.w=scale*(1.1+.8*std::cos(.12*i));
            m.t=scale*(.8+.46*std::sin(.24*i));
            m.b=scale*(1.06+.84*std::cos(.23*i));
            m.n=model%3?1.6+pick()*2.2:2.;
            if(model%9==8&&i==32){m.w=.002;m.x+=2.*scale;}
        }
        shape.settle();
        for(int shot=0;shot<2400;++shot){
            const auto frac=shot%9?pick():double(shot%65)/64.;
            const double z=shape.z0+frac*(shape.z1-shape.z0);
            const auto m=shape.at(z);
            const auto az=6.28318530718*pick();
            const auto span=shot%5?pick():1.+(pick()-.5)*.0001;
            const double X=std::cos(az),Y=std::sin(az);
            const P at{m.x+m.w*std::copysign(std::pow(std::abs(X),2./m.n),X)*span,
                       m.y+(Y<0?m.b:m.t)*std::copysign(std::pow(std::abs(Y),2./m.n),Y)*span,z};
            const P beam=P{pick()-.5,pick()-.5,shot%6?pick()-.5:0.}.unit();
            const bool sure=shot%4==0;
            const double start=shot%11?.001:1.e4;
            const P origin=at-beam*start;
            const double limit=start+(shot%3?.8:pick());
            int a=5;
            if(shape.free(origin+beam*start,beam,a,sure)!=0.)continue;
            int b=a;double x=start,y=start;
            double near=0.,fast=0.;
            for(int j=0;j<400&&near==0.&&x<limit;++j){
                x+=.002;
                near=shape.free(origin+beam*x,beam,a,sure);
                ++probes;
            }
            shape.leaveSolid(origin,beam,y,limit,fast,b,sure);
            if(!(near==fast&&a==b&&x==y)){
                std::fprintf(stderr,"model %d shot %d distance %.17g %.17g gap %.17g %.17g face %d %d\n",
                             model,shot,x,y,near,fast,a,b);
                return 1;
            }
            ++checks;
            if(near>0.)++exits;
            verified+=shape.solidRun(at,at+beam*.064,1.e-9);
        }
    }
    assert(checks>100000&&exits>10000&&verified>1000);
    std::printf("%llu native probes across %llu directions, %llu exits and %llu certified starting blocks exact\n",
                probes,checks,exits,verified);
}
