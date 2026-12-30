#pragma once
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include "places-keep.hpp"
// Included in fields.hpp. PERI_EROSION=1. The land between the gullies was
// lifted, the gully floors stayed: water kept cutting them down to the level
// they have today. So the rule only ADDS height. No point gets lower, and no
// bank can fall below its river. It fades to zero towards the level of the
// nearest lake or the sea, on flat land and round every place. Direction and
// strength follow the slope of the bands from 94 km to 1.7 km: no map, one rule
// for every hill, a function of the point alone. A gully narrower than a pixel
// leaves its mean height. Inside a solved range (ranges.hpp) it stays out:
// there the real solution stands already.
namespace peri::erosion {
inline bool on(){static const bool v=[]{const char* q="1";return q&&*q=='1';}();return v;}
constexpr int GULLIES=5;
constexpr float WIDTH[GULLIES]={1150.f,480.f,195.f,81.f,34.f},DEPTH[GULLIES]={.105f,.095f,.085f,.070f,.055f};
constexpr int PLACES=int(sizeof(PLACE)/sizeof(PLACE[0]));
constexpr float KEEP=3000.f;          // metres beyond the last house
// Distances to built places use their projections on the datum.
struct Projection {
    double radius[PLACES],scale[PLACES];
    Projection(){
        for(int i=0;i<PLACES;i++){
            const auto& q=PLACE[i];
            radius[i]=std::sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]);
            scale[i]=1.e7/radius[i];
        }
    }
};
inline const Projection& projection(){static const Projection p;return p;}
struct Origin {
    double xyz[3]{};Vec to[PLACES]{};float reach[PLACES]{};int count=0;float own=0.f;
    void init(double x,double y,double z){
        xyz[0]=x;xyz[1]=y;xyz[2]=z;count=0;own=0.f;
        const auto& scale=projection().scale;
        for(int i=0;i<PLACES;i++){
            const auto& q=PLACE[i];
            const double k=scale[i],a=q[0]*k-x,b=q[1]*k-y,c=q[2]*k-z; // the list holds real heights, distances are taken on the datum sphere
            if(a*a+b*b+c*c<3.e5*3.e5){reach[count]=float(q[3])+KEEP;to[count++]={float(a),float(b),float(c)};}
        }
    }
    F free(V p)const{
        F w(1.f);
        for(int k=0;k<count;k++){V d=V(to[k])-p;w=w*smooth(reach[k],reach[k]+6000.f,sqrtF(dot(d,d)));}
        return w;
    }
};
struct Cut {F value;V grad;};
// One size of gullies: in every cell a set of parallel furrows across side,
// blended with those of the neighbouring cells.
template<bool gradient=true> inline Cut furrows(const double* xyz,V p,V side,float metres,int salt){
    F part[3],cell[3];int base[3];const F at[3]={p.x,p.y,p.z};const float inv=1.f/metres;
    for(int k=0;k<3;k++){
        const double o=xyz[k]/metres,whole=std::floor(o);base[k]=int(int64_t(whole)&0xfffffff);
        F x=at[k]*inv+F(float(o-whole));cell[k]=floorF(x);part[k]=x-cell[k];
    }
    I i0=addi(toI(cell[0]),ivec(base[0])),i1=addi(toI(cell[1]),ivec(base[1])),i2=addi(toI(cell[2]),ivec(base[2]));
    F w1[3],d1[3];for(int k=0;k<3;k++){w1[k]=ease(part[k]);d1[k]=6.f*part[k]*(1.f-part[k]);}
    // A unit translation adds the same displacement to the seed in
    // every lane. Do that in the unsigned 32-bit lattice, before either
    // mixing round. Keep both interpolation and accumulation order fixed.
    constexpr uint32_t sx=0x1f123bb5u, sy=0x5a3b9c71u, sz=0x2c8f1d49u;
    const I seed=addi(addi(muli(i0,int(sx)),muli(i1,int(sy))),
                      addi(muli(i2,int(sz)),ivec(int32_t(uint32_t(salt)*0x3d4d51cbu))));
    F sum(0.f);V grad(0.f);
    #pragma GCC unroll 8
    for(int c=0;c<8;c++){
        const unsigned a=c&1,b=(c>>1)&1,e=c>>2;
        I h=addi(seed,ivec(int32_t(a*sx+b*sy+e*sz)));
        h=muli(addi(h,shr(h,15)),0x5bd1e995);h=muli(addi(h,shr(h,13)),0x2545f491);
        F phase=toF(shr(h,12))*(1.f/1048575.f);
        V d(part[0]-float(a),part[1]-float(b),part[2]-float(e));
        F x=dot(d,side)*1.15f+phase;x=x-floorF(x);
        F t=absF(x-.5f)*2.f,wave=2.f*ease(t)-1.f;
        F u=a?w1[0]:1.f-w1[0],v=b?w1[1]:1.f-w1[1],w=e?w1[2]:1.f-w1[2];
        F all=u*v*w;
        sum=sum+all*wave;
        if constexpr(gradient){
            F du=a?d1[0]:0.f-d1[0],dv=b?d1[1]:0.f-d1[1],dw=e?d1[2]:0.f-d1[2];
            // Fold the final signed factor of two into the derivative.
            F rate=sel(x>.5f,F(24.f),F(-24.f))*t*(1.f-t);
            grad=grad+side*(all*rate*1.15f)+V(du*v*w,u*dv*w,u*v*dw)*wave;
        }
    }
    return {sum,grad*inv};
}
template<bool shading=true> inline F cut(const Origin& o,V p,V guide,V n,F footprint,F dry,F solved,V land,V& slope){   // dry: metres above the nearest standing water
    V g=guide-n*dot(n,guide);
    F foot=sat((dry-3.f)*(1.f/87.f)),shore=ease(foot);
    F S=sqrtF(dot(g,g)+1.e-8f),steep=lo(S*1.6f,F(1.15f))*smooth(.06f,.34f,S)*o.free(p)*shore*(1.f-solved);
    F h(0.f);slope=V(0.f);
    if(!any(steep>0.f))return h;
    V run=g;
    for(int k=0;k<GULLIES;k++){
        F a=steep*(WIDTH[k]*DEPTH[k]),seen=smooth(WIDTH[k]*.55f,WIDTH[k]*.17f,footprint);
        if(any(seen>0.f)){
            V side(n.y*run.z-n.z*run.y,n.z*run.x-n.x*run.z,n.x*run.y-n.y*run.x);
            side=side*(1.f/sqrtF(dot(side,side)+.0004f));
            // Once all finer channels are below resolution, no later
            // furrow reads this derivative. Keep the mean lifts in order.
            if constexpr(!shading)if(k==GULLIES-1||!any(footprint<WIDTH[k+1]*.55f)){
                Cut q=furrows<false>(o.xyz,p,side,WIDTH[k],70+k);
                h=h+a*(q.value*seen+1.f);
                continue;
            }
            Cut q=furrows(o.xyz,p,side,WIDTH[k],70+k);
            V d=q.grad*(a*seen);d=d-n*dot(n,d);
            h=h+a*(q.value*seen+1.f);slope=slope+d;run=run+d*1.4f;
        }else h=h+a;
    }
    // the fade towards the water has a slope of its own
    if constexpr(shading)slope=slope+land*(h*(6.f/87.f)*foot*(1.f-foot)/hi(shore,1.e-3f));
    return h;
}
// The contact at one point, x y z on the datum sphere (1e7 m), for the server: guide = slope of the bands 2 to 6,
// dry = metres of the land there, before this rule and before any solved range, above its nearest standing water.
inline double height(double x,double y,double z,const double* guide,double dry){
    const double r=1/std::sqrt(x*x+y*y+z*z);
    Origin o;o.init(x,y,z);
    V tilt(0.f),up(F(float(x*r)),F(float(y*r)),F(float(z*r)));
    F h=cut(o,V(0.f),V(F(float(guide[0])),F(float(guide[1])),F(float(guide[2]))),up,F(0.f),F(float(dry)),F(float(ranges::inside(0,x,y,z))),V(0.f),tilt);
    alignas(64) float s[sizeof(F)/4];__builtin_memcpy(s,&h.v,sizeof(F));return s[0];
}
}
