#pragma once
// The canyon wall's own unevenness, read at the same place of the planet: number for number the rule of render/landcover9.hpp (hump(Bed), broken with cut=1, beds, field; a64aea), so the clouds and thin beds of the natural wall run on over the edge of the town.
// File named by PERI_CIV_CARVEDBEDDING, written by draw.py: rows `e`, `f`, `c` (axis of the canyon country: its value at the place's zero, then its share along x, y, z of the rock), `z` (height in the beds at zero, dip along x and z), `rock` (soundness, block size in metres).
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
namespace carved {
struct Bedding {
    double at[3]{},axis[3][3]{},zero=0,dip[2]{},sound=.7,block=1.4;bool any=false;
    static constexpr double QUICK=1.9;
    static double sat(double x){return x<0?0:x>1?1:x;}
    static double ease(double x){return x*x*(3-2*x);}
    static double smooth(double a,double b,double t){return ease(sat((t-a)/(b-a)));}
    static uint32_t stir(uint32_t h){h=(h+(h>>15))*0x5bd1e995u;return (h+(h>>13))*0x2545f491u;}
    static double unit(uint32_t h){return double(h>>12)*(1./1048575.);}
    explicit Bedding(const char* name){if(!name||!*name)return;std::ifstream f(name);std::string l;int seen=0;while(std::getline(f,l)){std::istringstream s(l);std::string w;s>>w;for(int k=0;k<3;++k)if(w==(k==0?"e":k==1?"f":"c")){double m=k==2?QUICK:1;s>>at[k]>>axis[k][0]>>axis[k][1]>>axis[k][2];at[k]*=m;seen+=!s.fail();}if(w=="z"){s>>zero>>dip[0]>>dip[1];seen+=!s.fail();}if(w=="rock")s>>sound>>block;}
        any=seen==4;if(!any)std::fprintf(stderr,"PERI_CIV: bedding %s not readable, plain stains instead\n",name);}
    struct Grain {double value,g[3];};
    // two neighbouring layers are two different level patterns, each with its own shift
    static Grain hump(const double* q,double metres,int salt){
        const double z=q[2]/metres,floor=std::floor(z),t=z-floor,w=ease(t),dw=6*t*(1-t);const uint32_t iz=uint32_t(int64_t(floor)&0xfffffff);double r[2][3];
        for(int up=0;up<2;++up){const uint32_t own=(iz+uint32_t(up))*0x2c8f1d49u+uint32_t(salt)*0x3d4d51cbu;const double a=q[0]/metres+7*unit(stir(own+0x51ab3u)),b=q[1]/metres+7*unit(stir(own+0x7c1d5u)),fa=std::floor(a),fb=std::floor(b),s=a-fa,v_=b-fb,u=ease(s),v=ease(v_);
            const uint32_t ix=uint32_t(int64_t(fa)),iy=uint32_t(int64_t(fb));const auto corner=[&](uint32_t i,uint32_t j){return unit(stir((ix+i)*0x1f123bb5u+(iy+j)*0x5a3b9c71u+own))*2-1;};
            const double c0=corner(0,0),c1=corner(1,0),c2=corner(0,1),c3=corner(1,1),low=c0+(c1-c0)*u,high=c2+(c3-c2)*u;r[up][0]=low+(high-low)*v;r[up][1]=((c1-c0)+((c3-c2)-(c1-c0))*v)*6*s*(1-s);r[up][2]=(high-low)*6*v_*(1-v_);}
        return {r[0][0]+(r[1][0]-r[0][0])*w,{r[0][1]+(r[1][1]-r[0][1])*w,r[0][2]+(r[1][2]-r[0][2])*w,(r[1][0]-r[0][0])*dw}};}
    static double beds(double z,double metres,int salt,double extent){const double seen=smooth(metres*.7,metres*.15,extent);if(seen<=0)return 0;const double q=z/metres,i=std::floor(q),t=q-i;const uint32_t n=uint32_t(int64_t(i));const auto one=[&](uint32_t k){uint32_t h=(n+k)*0x1f123bb5u+uint32_t(salt)*0x3d4d51cbu;h=(h+(h>>15))*0x5bd1e995u;h+=h>>13;return unit(h*0x2545f491u)*2-1;};const double e=ease(sat((t-.5)*4+.5)),a=one(0);return (a+(one(1)-a)*e)*seen;}
    struct Look {double light=1,tone=0,tilt[3]{};};
    // face: the wall's direction without the bump; width: what a pixel covers, metres
    Look look(double x,double y,double z,const double* face,double width)const{
        Look o;double q[3];for(int k=0;k<3;++k)q[k]=at[k]+(axis[k][0]*x+axis[k][1]*y+axis[k][2]*z)*(k==2?QUICK:1);
        static constexpr double size[]={58,21,7.6,2.7,.95,.34,.12};
        for(int k=0;k<7;++k){const double m=size[k],seen=smooth(m*.45,m*.12,width);if(seen<=0)break;Grain r=hump(q,m,40+k);const double side=r.value>0?1.7:-1.7;r.value=1.7*std::abs(r.value)-.55;
            const double own=(.30+.70*sound)*(m<1.2?.55+.45*sound:1.)*(.70+.75*smooth(.30,.95,std::min(m/block,block/m))),tall=.34*own;double t[3],len=0,in=0;
            for(int j=0;j<3;++j){t[j]=tall*side*(axis[0][j]*r.g[0]+axis[1][j]*r.g[1]+axis[2][j]*r.g[2]*QUICK);len+=t[j]*t[j];}len=1/std::sqrt(1+.22*len);for(int j=0;j<3;++j)in+=face[j]*(t[j]*=len);for(int j=0;j<3;++j)o.tilt[j]+=(t[j]-face[j]*in)*seen;
            o.light*=1+seen*.10*r.value;}
        const double h=zero+y+dip[0]*x+dip[1]*z,e=std::max(2.,width*2);o.tone=.17*beds(h,31,66,e)+.15*beds(h,9,67,e)+.11*beds(h,2.6,68,e);return o;}
};
}
