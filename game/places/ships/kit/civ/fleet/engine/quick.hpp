#pragma once
// The simple bodies of a Figure (crowd.hpp), eight at a time. Which body comes first is found eight at a time; the winner is then worked out by the
// same formulas as Figure::trace, so both give the same hit. Built once per person and pose; read only afterwards.
#include "crowd.hpp"
#include "lanes.hpp"
namespace civ::life {
struct Quick {
    struct alignas(32) Rods {float a[3][8],ba[3][8],ra[8],rb[8],rr[8],m0[8],d2[8],cut[8],cloth[8];int who[8];};
    struct alignas(32) Eggs {float o[3][8],x[3][8],y[3][8],z[3][8],cloth[8];int who[8];};
    const Figure* f=nullptr;Rods rods[24];Eggs eggs[24];int rod[9]={0},egg_[9]={0};alignas(32) float c[3][8],R2[8];
    static F8 at(const float* p){return _mm256_load_ps(p);}
    static W at3(const float (&p)[3][8]){return {at(p[0]),at(p[1]),at(p[2])};}
    static void put(float (&to)[3][8],int j,V v){to[0][j]=v.x;to[1][j]=v.y;to[2][j]=v.z;}
    static void blank(Rods& q){for(int j=0;j<8;++j){put(q.a,j,{0,-1e4f,0});put(q.ba,j,{0,1e-3f,0});q.ra[j]=q.rb[j]=1e-3f;q.rr[j]=0;q.m0[j]=q.d2[j]=1e-6f;q.cut[j]=q.cloth[j]=0;q.who[j]=-1;}}
    static void blank(Eggs& q){for(int j=0;j<8;++j){put(q.o,j,{0,-1e4f,0});put(q.x,j,{1,0,0});put(q.y,j,{0,1,0});put(q.z,j,{0,0,1});q.cloth[j]=0;q.who[j]=-1;}}
    explicit Quick(const Figure& g):f(&g){
        int nr=0,ne=0;for(int k=0;k<8;++k){rod[k]=nr;egg_[k]=ne;int r=0,e=0;const bool some=g.from[k]<g.from[k+1];const V m=some?g.ball[k].c:V{0,-1e4f,0};put(c,k,m);const float R=some?g.ball[k].r+.03f:.01f;R2[k]=R*R;
            for(int i=g.from[k];i<g.from[k+1];++i){const Prim& p=g.q[i];const float cloth=p.m==Skin||p.m==Scarf?0.f:1.f;
                if(p.egg_){if(!(e&7))blank(eggs[ne++]);Eggs& E=eggs[ne-1];const int j=e++&7;put(E.o,j,p.f.o);put(E.x,j,p.f.x*(1/p.r.x));put(E.y,j,p.f.y*(1/p.r.y));put(E.z,j,p.f.z*(1/p.r.z));E.cloth[j]=cloth;E.who[j]=i;}
                else{if(!(r&7))blank(rods[nr++]);Rods& Q=rods[nr-1];const int j=r++&7;put(Q.a,j,p.a);put(Q.ba,j,p.b-p.a);Q.ra[j]=p.ra;Q.rb[j]=p.rb;Q.rr[j]=p.rr;Q.m0[j]=p.m0;Q.d2[j]=p.d2;Q.cut[j]=p.cut?1.f:0.f;Q.cloth[j]=cloth;Q.who[j]=i;}}}
        rod[8]=nr;egg_[8]=ne;}
    // One body, as in Figure::trace without swell.
    bool one(int i,V o,V d,float least,float& s,V& nrm)const{const Prim& p=f->q[i];
        if(p.egg_){const V r=p.r,O=p.f.in(o),D{dot(d,p.f.x),dot(d,p.f.y),dot(d,p.f.z)},a_{O.x/r.x,O.y/r.y,O.z/r.z},e{D.x/r.x,D.y/r.y,D.z/r.z};const float A=dot(e,e),B=dot(a_,e),C=dot(a_,a_)-1,q_=B*B-A*C;if(q_<0)return false;s=(-B-std::sqrt(q_))/A;if(s<least)return false;const V l=a_+e*s;nrm=p.f.turn({l.x/r.x,l.y/r.y,l.z/r.z});}
        else{const float ra=p.ra,rb=p.rb;const V ba=p.b-p.a,oa=o-p.a,ob=o-p.b;const float m1=dot(ba,oa),m2=dot(ba,d),m3=dot(d,oa),m5=dot(oa,oa),k2=p.d2-m2*m2,k1=p.d2*m3-m1*m2+m2*p.rr*ra,k0=p.d2*m5-m1*m1+m1*p.rr*ra*2-p.m0*ra*ra,q_=k1*k1-k0*k2;if(q_<0)return false;bool side=false;
            if(p.cut){const float y=k2>1e-9f?m1-ra*p.rr+(-std::sqrt(q_)-k1)/k2*m2:-1;if(!(y>0&&y<p.d2)){if(std::abs(m2)<1e-9f)return false;s=((m2>0?0:p.m0)-m1)/m2;const V e=oa+d*s-(m2>0?V{}:ba);if(dot(e,e)>ra*ra)return false;side=true;nrm=ba*(m2>0?-1.f:1.f);}}
            if(!side&&k2>1e-9f){s=(-std::sqrt(q_)-k1)/k2;const float y=m1-ra*p.rr+s*m2;if(y>0&&y<p.d2){side=true;nrm=(oa+d*s)*p.d2-ba*y;}}
            if(!side){const float h1=m3*m3-m5+ra*ra,m6=dot(ob,d),h2=m6*m6-dot(ob,ob)+rb*rb;s=1e20f;if(h1>0){s=-m3-std::sqrt(h1);nrm=oa+d*s;}if(h2>0){const float u=-m6-std::sqrt(h2);if(u<s){s=u;nrm=ob+d*s;}}if(s>1e19f)return false;}
            if(s<least)return false;}
        if(const float hem=p.hung?f->ct.low:f->hem;(p.m==Trouser||p.hung)&&o.y+d.y*s<hem){if(d.y<=0)return false;s=(hem-o.y)/d.y;if(Figure::away(p,o+d*s)>0)return false;nrm={0,-1,0};}
        if(p.dome&&!f->hatted(o+d*s))return false;return !(p.m==Locks&&i==f->from[0]+6&&!f->hair(o+d*s));}
    static void take(M8 on,F8 v,const int* q,float* s,int* who,int& n){const int b=bits(on);if(!b)return;alignas(32) float a[8];_mm256_store_ps(a,v.v);for(int j=0;j<8;++j)if(b>>j&1){s[n]=a[j];who[n++]=q[j];}}
    // parts: groups asked, bit by bit. nn null: only whether and where. first: any body will do (shadows).
    bool trace(V o,V d,float most,float& t,int& m,V* nn=nullptr,int parts=255,float skip=0,bool first=false)const{
        const V start=o;const float off=dot(f->mid-o,d);o=o+d*off;const float least=-off;float best=most-off;const W O(o),D(d);const F8 zero(0.f),L(least),far(best+.0005f);      // the eight-wide distance is rough where a ray grazes: half a millimetre more is let through, one() decides
        {const W g=at3(c)-O;const F8 a=dot(g,D),h=at(R2)-(dot(g,g)-a*a),e=sqrt_(max_(h,zero));parts&=bits(h>zero)&bits(a+e>L)&bits(a-e<far);}
        if(!parts)return false;
        float s[96];int who[96],n=0;
        for(int g=0;g<8;++g){if(!(parts>>g&1))continue;
            for(int k=rod[g];k<rod[g+1];++k){const Rods& q=rods[k];const W ba=at3(q.ba),oa=O-at3(q.a);const F8 ra=at(q.ra),rb=at(q.rb),rr=at(q.rr),m0=at(q.m0),d2=at(q.d2),m1=dot(ba,oa),m2=dot(ba,D),m3=dot(oa,D),m5=dot(oa,oa),k2=d2-m2*m2,k1=d2*m3-m1*m2+m2*rr*ra,k0=d2*m5-m1*m1+m1*rr*ra*F8(2.f)-m0*ra*ra,q_=k1*k1-k0*k2;const M8 on=q_>zero;if(!any(on))continue;
                const F8 w=(-sqrt_(max_(q_,zero))-k1)/max_(k2,F8(1e-9f)),y=m1-ra*rr+w*m2;const M8 side=(k2>F8(1e-9f))&(y>zero)&(y<d2);
                const W ob=oa-ba;const F8 h1=m3*m3-m5+ra*ra,m6=m3-m2,h2=m6*m6-dot(ob,ob)+rb*rb,s1=sel(h1>zero,-m3-sqrt_(max_(h1,zero)),F8(1e9f)),s2=sel(h2>zero,-m6-sqrt_(max_(h2,zero)),F8(1e9f));F8 v=sel(side,w,min_(s1,s2));
                v=sel(at(q.cut)>F8(.5f),sel(v<F8(1e8f),max_(v,L),L),v);                       // sawn off: a guess never too late, one() decides
                take(on&(v>L-F8(1e-6f))&(v<far),v,q.who,s,who,n);}
            for(int k=egg_[g];k<egg_[g+1];++k){const Eggs& q=eggs[k];const W p=O-at3(q.o),X=at3(q.x),Y=at3(q.y),Z=at3(q.z),a{dot(p,X),dot(p,Y),dot(p,Z)},e{dot(D,X),dot(D,Y),dot(D,Z)};const F8 A=dot(e,e),B=dot(a,e),q_=B*B-A*(dot(a,a)-F8(1.f));const M8 on=q_>zero;if(!any(on))continue;
                const F8 v=(-B-sqrt_(max_(q_,zero)))/A;take(on&(v>L-F8(1e-6f))&(v<far),v,q.who,s,who,n);}}
        int which=-1;V bn;
        while(n){int k=0;for(int i=1;i<n;++i)if(s[i]<s[k])k=i;if(s[k]>best+.0005f)break;const int i=who[k];s[k]=s[--n];who[k]=who[n];float v;V e;if(skip>0&&Figure::away(f->q[i],start)<skip)continue;if(!one(i,o,d,least,v,e)||v>=best)continue;best=v;which=i;bn=e;if(first)break;}
        if(which<0)return false;t=best+off;m=f->q[which].m;if(!nn)return true;*nn=unit(bn);
        if((m==Shirt||m==Vest||m==Trouser||m==Coat)&&nn->y>-.99f){const V sum=around(o+d*best,m==Trouser?4:3);if(dot(sum,*nn)>0&&dot(sum,d)<0)*nn=unit(sum);}
        return true;}
    // Mean direction of the cloth close by, as in Figure::trace.
    V around(V p,int g)const{const W P(p);W sum;const float soft=f->soft;const F8 lim(4*soft),inv(-1/soft),zero(0.f);
        for(int k=rod[g];k<rod[g+1];++k){const Rods& q=rods[k];const W ba=at3(q.ba),v=P-at3(q.a);const F8 u=sat(dot(v,ba)/at(q.m0));const W r=v-ba*u;const F8 l=max_(len(r),F8(1e-6f)),a=l-mix(at(q.ra),at(q.rb),u),w=sel(a<lim,exp_(max_(zero,a)*inv),zero)*at(q.cloth)/l;sum=sum+r*w;}
        for(int k=egg_[g];k<egg_[g+1];++k){const Eggs& q=eggs[k];const W v=P-at3(q.o),X=at3(q.x),Y=at3(q.y),Z=at3(q.z),a{dot(v,X),dot(v,Y),dot(v,Z)};const W e=X*a.x+Y*a.y+Z*a.z;const F8 k0=len(a),k1=max_(len(e),F8(1e-6f)),l=k0*(k0-F8(1.f))/k1,w=sel(l<lim,exp_(max_(zero,l)*inv),zero)*at(q.cloth)/k1;sum=sum+e*w;}
        alignas(32) float x[8],y[8],z[8];_mm256_store_ps(x,sum.x.v);_mm256_store_ps(y,sum.y.v);_mm256_store_ps(z,sum.z.v);V r;for(int j=0;j<8;++j)r=r+V{x[j],y[j],z[j]};return r;}
};
}
