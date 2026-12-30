#pragma once
// Light that a body takes away, worked out from its simple bodies eight at a time: no rays, no stored tables, the same on every worker.
//   shelter()  how much of the sky over a normal the body leaves free at a place (on itself, or on the ground beside it)
//   shade()    how much of a narrow cone (a sun's disc) it covers: soft edge, one look instead of several rays
#include "quick.hpp"
namespace civ::life {
struct Shade {
    // Each part of the body counts as a ball round its nearest point: share of the hemisphere by cosine, only what stands above the horizon.
    // What several parts cover together is multiplied; `over` allows for parts lying in front of each other (set against 256 real rays, lightcheck.cpp).
    static float shelter(const Quick& q,V p,V n,float over=.50f){
        const W P(p),N(n);const F8 zero(0.f),one(1.f);F8 sum(0.f);const float all=std::max(.12f,.5f+.5f*n.y);
        const auto add=[&](F8 l,F8 r,F8 nl,F8 up){                        // way to the ball's middle, its radius, cosine to the normal, height of its middle over the horizon as a sine
            const F8 h=min_(r/l,one),lit=max_(zero,nl+h*F8(.5f))/(one+h*F8(.5f)),sky=sat((up+h)/(h*F8(2.f)+F8(1e-4f)));return h*h*lit*sky;};
        for(int k=0;k<q.rod[8];++k){const Quick::Rods& Q=q.rods[k];const W ba=Quick::at3(Q.ba),v=P-Quick::at3(Q.a);const F8 u=sat(dot(v,ba)/Quick::at(Q.m0)),r=mix(Quick::at(Q.ra),Quick::at(Q.rb),u);const W c=ba*u-v;const F8 l=max_(len(c),max_(r,F8(1e-3f))),lo=one/l,L=min_(sqrt_(Quick::at(Q.m0))*F8(.5f),l),wide=one+L/(r+l)*F8(.9f);      // a long bone covers more than the ball at its nearest point
            sum+=min_(add(l,r,dot(c,N)*lo,c.y*lo)*wide,one);}
        for(int k=0;k<q.egg_[8];++k){const Quick::Eggs& Q=q.eggs[k];const W c=Quick::at3(Q.o)-P,X=Quick::at3(Q.x),Y=Quick::at3(Q.y),Z=Quick::at3(Q.z);const F8 l=max_(len(c),F8(1e-3f)),lo=one/l;const W d=c*lo;const W e{dot(d,X),dot(d,Y),dot(d,Z)};
            const F8 r=one/max_(len(e),F8(1e-3f));const F8 mean=sqrt_(one/max_(sqrt_(dot(X,X)*dot(Y,Y)),F8(1e-6f)));sum+=min_(add(l,min_((r+mean)*F8(.5f),l),dot(d,N),d.y),one);}
        alignas(32) float a[8];_mm256_store_ps(a,sum.v);float s=0;for(float x:a)s+=x;return same::exp(-over*s/all);}
    // Light from six sides, as the store of the street's air gives it: free[2i] and free[2i+1] belong to +side[i] and -side[i] (the city's axes, seen in the
    // form's). Each: which share of the light round that side, as far as it lies above the surface, the body lets through; 1 where nothing is in the way.
    // Only the three sides the normal points to are worked out, the others have no weight (weights n*n) and stay 1. Nothing is written but `free`.
    static void sides(const Quick& q,V p,V n,const V (&side)[3],float (&free)[6],float over=.55f){
        const W P(p),N(n);const F8 zero(0.f),one(1.f),half(.5f);V to[3];float all[3];F8 sum[3]={zero,zero,zero};for(int i=0;i<3;++i){const float c=dot(side[i],n);to[i]=c<0?side[i]*-1.f:side[i];all[i]=.5f+.5f*std::abs(c);}      // share of a side's light above the surface
        const auto add=[&](W d,F8 h,F8 wide){const F8 big=h*h*sat((dot(d,N)+h)/(h*F8(2.f)+F8(1e-4f)))*wide;for(int i=0;i<3;++i)sum[i]+=min_(big*max_(zero,dot(d,W(to[i]))+h*half)/(one+h*half),one);};
        for(int k=0;k<q.rod[8];++k){const Quick::Rods& Q=q.rods[k];const W ba=Quick::at3(Q.ba),v=P-Quick::at3(Q.a);const F8 u=sat(dot(v,ba)/Quick::at(Q.m0)),r=mix(Quick::at(Q.ra),Quick::at(Q.rb),u);const W c=ba*u-v;const F8 l=max_(len(c),max_(r,F8(1e-3f))),L=min_(sqrt_(Quick::at(Q.m0))*half,l);
            add(c*(one/l),r/l,one+L/(r+l)*F8(.9f));}
        for(int k=0;k<q.egg_[8];++k){const Quick::Eggs& Q=q.eggs[k];const W c=Quick::at3(Q.o)-P,X=Quick::at3(Q.x),Y=Quick::at3(Q.y),Z=Quick::at3(Q.z);const F8 l=max_(len(c),F8(1e-3f));const W d=c*(one/l);const W e{dot(d,X),dot(d,Y),dot(d,Z)};
            const F8 r=one/max_(len(e),F8(1e-3f)),mean=sqrt_(one/max_(sqrt_(dot(X,X)*dot(Y,Y)),F8(1e-6f)));add(d,min_((r+mean)*half/l,one),one);}
        for(float& f:free)f=1;for(int i=0;i<3;++i){alignas(32) float a[8];_mm256_store_ps(a,sum[i].v);float s=0;for(float x:a)s+=x;free[2*i+(dot(side[i],n)<0?1:0)]=same::exp(-over*s/all[i]);}}
    // Smallest distance, in metres, at which a ray passes the simple bodies (negative: through them), and only where it is clear of the place it starts from.
    static float pass(const Quick& q,V o,V d,float from,float far){
        const W O(o),D(d);const F8 L(from),F(far);F8 best(1e9f);for(int k=0;k<q.rod[8];++k){const Quick::Rods& Q=q.rods[k];const W ba=Quick::at3(Q.ba),v=O-Quick::at3(Q.a);const F8 bb=Quick::at(Q.m0),bd=dot(ba,D),vd=dot(v,D),vb=dot(v,ba),den=max_(bb-bd*bd,F8(1e-9f));
            F8 u=sat((vb-vd*bd)/den),t=min_(max_(u*bd-vd,L),F);u=sat((vb+t*bd)/bb);t=min_(max_(u*bd-vd,L),F);best=min_(best,len(v+D*t-ba*u)-mix(Quick::at(Q.ra),Quick::at(Q.rb),u));}
        for(int k=0;k<q.egg_[8];++k){const Quick::Eggs& Q=q.eggs[k];const W v=O-Quick::at3(Q.o),X=Quick::at3(Q.x),Y=Quick::at3(Q.y),Z=Quick::at3(Q.z),a{dot(v,X),dot(v,Y),dot(v,Z)},e{dot(D,X),dot(D,Y),dot(D,Z)};const F8 t=min_(max_(-dot(a,e)/dot(e,e),L),F);const W c=a+e*t;const F8 k0=len(c);best=min_(best,k0*(k0-F8(1.f))/max_(len(X*c.x+Y*c.y+Z*c.z),F8(1e-6f)));}
        alignas(32) float a[8];_mm256_store_ps(a,best.v);float r=1e9f;for(float x:a)r=std::min(r,x);return r;}
    // How far the middle of the cone passes from each part, measured in the cone's own width there. wide: tangent of the half angle.
    static float shade(const Quick& q,V o,V d,float from,float far,float wide,int& m){
        const W O(o),D(d);const F8 zero(0.f),one(1.f),L(from),F(far),w(wide);F8 best(1e9f);m=0;float most=1e9f;
        int parts;{const W g=Quick::at3(q.c)-O;const F8 a=dot(g,D),R=sqrt_(Quick::at(q.R2)),t=min_(max_(a,L),F);const F8 off=sqrt_(max_(dot(g,g)-a*a,zero));parts=bits(off<R+t*w)&bits(a+R>L)&bits(a-R<F);}
        if(!parts)return 0;
        const auto keep=[&](F8 gap,const int* who,const float*){alignas(32) float a[8];_mm256_store_ps(a,gap.v);for(int j=0;j<8;++j)if(a[j]<most&&who[j]>=0){most=a[j];m=q.f->q[who[j]].m;}};
        for(int g=0;g<8;++g){if(!(parts>>g&1))continue;
            for(int k=q.rod[g];k<q.rod[g+1];++k){const Quick::Rods& Q=q.rods[k];const W ba=Quick::at3(Q.ba),v=O-Quick::at3(Q.a);const F8 bb=Quick::at(Q.m0),bd=dot(ba,D),vd=dot(v,D),vb=dot(v,ba),den=max_(bb-bd*bd,F8(1e-9f));
                F8 u=sat((vb-vd*bd)/den),t=min_(max_(u*bd-vd,L),F);u=sat((vb+t*bd)/bb);t=min_(max_(u*bd-vd,L),F);const W r=v+D*t-ba*u;
                keep((len(r)-mix(Quick::at(Q.ra),Quick::at(Q.rb),u))/max_(t*w,F8(1e-5f)),Q.who,nullptr);}
            for(int k=q.egg_[g];k<q.egg_[g+1];++k){const Quick::Eggs& Q=q.eggs[k];const W v=O-Quick::at3(Q.o),X=Quick::at3(Q.x),Y=Quick::at3(Q.y),Z=Quick::at3(Q.z),a{dot(v,X),dot(v,Y),dot(v,Z)},e{dot(D,X),dot(D,Y),dot(D,Z)};
                const F8 t=min_(max_(-dot(a,e)/dot(e,e),L),F);const W c=a+e*t;const F8 k0=len(c);const W grad=X*c.x+Y*c.y+Z*c.z;const F8 k1=max_(len(grad),F8(1e-6f));keep((k0*(k0-one)/k1)/max_(t*w,F8(1e-5f)),Q.who,nullptr);}}
        (void)best;return most>=1?0.f:most<=-1?1.f:.5f-.75f*most+.25f*most*most*most;}      // share of a disc cut by a straight edge, nearly
};
}
