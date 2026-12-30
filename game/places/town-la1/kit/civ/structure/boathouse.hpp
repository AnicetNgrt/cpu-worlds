#pragma once
// A boathouse: stone side walls that stand on the ground, planks above them, gable and open side to the water (-z), a boat on rollers inside, slates or boards on the roof. Every slate course overlaps the one below.
#include "shore_use.hpp"
namespace civ {
// at: middle of the floor; spin: z runs from the water into the land; half: half width; L: length; base: underside of the walls below the floor (> 0); cold: snow lands here, steeper roof
inline void boathouse(Build& all,const ShoreUse& use,P at,double spin,double half,double L,double base,int cold,unsigned seed){
    Build b;Dice d(seed*2654435761ull+17);const double a=-L/2,c=L/2,low=.9,eave=2.35,rise=half*(cold?1.05:.75),t=.17;const int wood=d.odds(.5)?int(Timber):d.odds(.5)?int(Rust):int(Sage),stone=d.odds(.5)?int(Quarry):int(Granite),cover=d.odds(.7)?int(RoofSlate):int(Timber);
    const auto wall=[&](double x0,double x1,double z0,double z1){const bool along=z1-z0>x1-x0;const double len=along?z1-z0:x1-x0;double y=-base;for(int k=0;y<low-.02;++k){const double h=std::min(low-y,d.of(.26,.38));for(double s=k%2?-.3:0;s<len;){const double e=std::min(len,s+d.of(.45,.95)),f=std::max(0.,s),o=d.of(-.012,.012);if(e-f>.05){if(along)b.box(x0+o,x1+o,y,y+h-.008,z0+f,z0+e-.008,stone);else b.box(x0+f,x0+e-.008,y,y+h-.008,z0+o,z1+o,stone);}s=e;}y+=h;}};
    for(int s:{-1,1})wall(s*half-t,s*half+t,a,c);wall(-half+t,half-t,c-2*t,c);      // courses of single stones
    for(int s:{-1,1}){for(double z=a+.02;z<c-.05;){const double w=d.of(.16,.27),e=std::min(c-.02,z+w);b.box(s*half-.028,s*half+.028,low,eave+d.of(-.01,0),z,e-.008,wood);z=e;}for(double z=a+.09;z<=c;z+=(L-.18)/4)b.box(s*(half-.10)-.07,s*(half-.10)+.07,low,eave,z-.07,z+.07,Timber);b.box(s*(half-.02)-.09,s*(half-.02)+.09,eave-.02,eave+.14,a-.35,c+.25,Timber);}
    const auto top=[&](double x){return eave+.14+rise*(1-std::abs(x)/half);};
    for(double x=-half+.03;x<half-.03;){const double e=std::min(half-.03,x+d.of(.17,.27)),h=top(std::max(std::abs(x),std::abs(e)))-.02;b.box(x,e-.008,low,h,c-.07,c-.015,wood);b.box(x,e-.008,eave-.05,h,a+.015,a+.07,wood);x=e;}      // the land side is closed, over the opening only the gable
    b.box(-half,half,eave-.20,eave-.02,a-.02,a+.16,Timber);
    for(int s:{-1,1}){const double at_=s*(half-.18);const P hinge{at_,0,a-.02};const double open=d.of(1.7,2.3),w=half*.82;for(int k=0;k<6;++k){const double u=(k+.5)/6*w;const P p=hinge+P{-s*std::cos(open)*u,0,-std::sin(open)*u};b.put(Box,{p.x,(eave-.25+.12)/2,p.z},{w/12-.005,(eave-.25-.12)/2,.022},wood,s*open);}for(double y:{.5,eave-.7}){const P e=hinge+P{-s*std::cos(open)*w,y,-std::sin(open)*w};b.rod(hinge+P{0,y,0},e,.035,Dark);}}      // two leaves stand open
    const double slant=std::hypot(half+.3,rise*(half+.3)/half);const int rows=int(std::ceil(slant/.34));const P n_{rise/half,1,0};
    for(int s:{-1,1})for(int k=0;k<rows;++k){const double u0=double(k)/rows,u1=std::min(1.02,(k+1.35)/rows);const auto on=[&](double u,double z,double up){const double x=(half+.3)*(1-u);const P m=P{s*n_.x,1,0}.unit();return P{s*x,eave+.16+rise*(1-x/half),z}+m*up;};for(double z=a-.38+(k%2?-.2:0);z<c+.28;){const double e=std::min(c+.28,z+d.of(.30,.62)),f=std::max(z,a-.38),lift=d.of(-.003,.005);if(e-f>.04)ShoreUse::plank(b,on(u0,f,.045+lift),on(u0,e-.006,.045+lift),on(u1,f,.012),on(u1,e-.006,.012),.012,(int(std::floor(f*7.3+50))*31+k*17+(s>0?5:0)+int(seed%97))%7?int(Bark):int(Timber));z=e;}}
    b.rod({0,eave+.14+rise+.05,a-.4},{0,eave+.14+rise+.05,c+.3},.075,cover==int(Timber)?int(Bark):int(SheetSlate));
    for(double z=a+.5;z<c-.3;z+=.8)b.rod({-half+t+.02,.03,z},{half-t-.02,.03,z},.08,Timber);
    b.box(-half+t,half-t,-.25,-.05,a,c-2*t,Earth);
    const int kind=half>1.9&&L>9.8&&d.odds(.4)?int(ShoreUse::Workboat):int(ShoreUse::Skiff);const int boat=use.vessel(kind,seed+901);if(d.odds(.8))b.place(boat,{d.of(-.1,.1),kind==int(ShoreUse::Workboat)?.58:.36,-.3},M_PI/2);
    b.place(use.thing[ShoreUse::Nets],{-half+.7,0,c-.9},d.of(-.3,.3));b.place(use.thing[ShoreUse::Buoys],{half-.7,0,c-.8},d.of(-.4,.4));
    for(int s:{-1,1})if(d.odds(.7)){const double z0=d.of(a+.6,c-2.2);for(int k=0;k<9;++k)for(int j=0;j<4;++j)b.rod({s*(half+t+.02),-.05+.13*j+.07,z0+.17*k},{s*(half+t+.42),-.05+.13*j+.07,z0+.17*k},.062,(k+j)%3?Bark:Timber);break;}      // fire wood under the eaves
    const double yaw=all.yaw;const P was=all.at;all.yaw=0;all.at={0,0,0};const double cc=std::cos(spin),ss=std::sin(spin);const auto turn=[&](P p){return P{p.x*cc+p.z*ss,p.y,p.z*cc-p.x*ss};};
    for(Solid q:b.all){q.c=at+turn(q.c);q.u=turn(q.u);q.v=turn(q.v);q.w=turn(q.w);all.all.push_back(q);}
    for(Copy q:b.copies){q.at=at+turn(q.at);q.u=turn(q.u);q.v=turn(q.v);q.w=turn(q.w);all.copies.push_back(q);}all.yaw=yaw;all.at=was;
}
}
