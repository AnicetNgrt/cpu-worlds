#pragma once
// RAYS: eight neighbouring rays search the fine form of one person together, one place each (way C, 22 December). Nothing is stored, no facets.
// Judged by Shape::slow in gatecheck.cpp. rule: 1 stop as Shape::trace does, 2 step back out when begun inside; use 3. 4: no directions (pricecheck.cpp).
#include "shape.hpp"
namespace civ::life {
struct Eight {alignas(32) float t[8],m[8];V n[8];int on=0;long looks=0;};
inline F8 load(const float* f){return _mm256_load_ps(f);}
// Eight rays from o. in_: where each part begins to matter for each ray (Figure::enter).
inline void march(const Shape& S,V o,const V* d,const float (&in_)[8][7],int ask,float px,float slope,int rule,Eight& r){alignas(32) float lean[8];int backs[8]={};for(float& v:lean)v=slope;const Person& P=S.P;alignas(32) float x[8],y[8],z[8],T[8],E[8],a[7][8],b[7][8];r.on=0;for(int i=0;i<8;++i){x[i]=d[i].x;y[i]=d[i].y;z[i]=d[i].z;T[i]=1e9f;E[i]=-1;
        for(int j=0;j<7;++j){a[j][i]=1e9f;b[j][i]=-1e9f;if(!(ask>>i&1)||in_[i][j]>1e8f)continue;const V q=P.ball[j].c-o;const float m1=dot(q,d[i]),R=P.ball[j].r+.02f;const V s=q-d[i]*m1;const float h=R*R-dot(s,s);if(h<=0)continue;const float e=std::sqrt(h);a[j][i]=std::max(in_[i][j],m1-e);b[j][i]=m1+e;T[i]=std::min(T[i],a[j][i]);E[i]=std::max(E[i],b[j][i]);}}
    const W O(o),D(load(x),load(y),load(z));F8 t=load(T),far=load(E),before(0.f);int go=0;for(int i=0;i<8;++i)go|=(T[i]<E[i])<<i;alignas(32) float keep_[8];
    for(int n=0;n<800&&go;++n){for(int i=0;i<8;++i)keep_[i]=go>>i&1?1.f:0.f;const M8 live=load(keep_)>F8(.5f);int parts=0;F8 next(1e9f);M8 any_=t<F8(-1.f);for(int j=0;j<7;++j){const F8 A=load(a[j]),B=load(b[j]);const M8 inside=(t+F8(1e-5f)>A)&(t<B);if(bits(inside&live))parts|=1<<j;any_=any_|inside;next=sel(A>t,min_(next,A),next);}
        // Between two parts: on to the next one.
        const M8 gap=live;if(!parts){t=sel(gap,next,t);go&=bits(t<far);continue;}
        alignas(32) float now_[8];_mm256_store_ps(now_,t.v);float mean=0;int c=0;for(int i=0;i<8;++i)if(go>>i&1){mean+=now_[i];++c;}const float pix=px*mean/c;const auto f=S(O+D*t,pix,parts);++r.looks;const float close_=rule&1?.00025f+std::min(.22f*pix,.0012f+.025f*pix):.00012f+std::min(.10f*pix,.0006f);
        if(rule&2){int in=bits(f.d<F8(-.0005f))&bits(f.m>F8(0.f))&go,back=0;for(int i=0;i<8;++i)if(in>>i&1&&backs[i]<3&&now_[i]>0){++backs[i];back|=1<<i;lean[i]=.5f;now_[i]=std::max(0.f,now_[i]-.05f);for(int j=0;j<7;++j)a[j][i]-=.05f;}
            if(back){alignas(32) float D[8];_mm256_store_ps(D,f.d.v);for(int i=0;i<8;++i)if(go>>i&1&&!(back>>i&1)&&D[i]>close_)now_[i]+=std::min(D[i]*lean[i],.0002f);t=load(now_);continue;}}      // begun inside: out again
        const int hit=bits(f.d<F8(close_))&bits(f.m>F8(0.f))&go;if(hit){alignas(32) float A[8],M[8];_mm256_store_ps(A,(t+min_(f.d,F8(0.f))).v);_mm256_store_ps(M,f.m.v);for(int i=0;i<8;++i)if(hit>>i&1){r.t[i]=A[i];r.m[i]=M[i];}r.on|=hit;go&=~hit;}
        const F8 step=max_(f.d*load(lean)*sel(f.d<F8(close_*8),F8(.78f),F8(1.f)),F8(.00025f+.03f*pix));t=sel(live,min_(t+step,max_(next,t+F8(.0002f))+F8(1e-5f)),t);go&=bits(t<far);}
    if(!r.on||rule&4)return;float mean=0;int c=0;for(int i=0;i<8;++i){if(r.on>>i&1){mean+=r.t[i];++c;}else r.t[i]=0;}
    // Direction: the same eight corners as Shape::normal, eight rays at a time (with four of them 4.3 % of the pixels at 5 m were off, tonecheck.cpp).
    const float e=std::max(.0003f,.45f*px*mean/c);const W at=O+D*load(r.t);F8 X(0.f),Y(0.f),Z(0.f);for(const V& k:{V{1,-1,-1},V{-1,-1,1},V{-1,1,-1},V{1,1,1},V{-1,1,1},V{1,1,-1},V{1,-1,1},V{-1,-1,-1}}){const F8 v=S(at+W(k*(e*.8f)),e).d;++r.looks;X+=v*F8(k.x);Y+=v*F8(k.y);Z+=v*F8(k.z);}alignas(32) float A[8],B[8],C[8];_mm256_store_ps(A,X.v);_mm256_store_ps(B,Y.v);_mm256_store_ps(C,Z.v);for(int i=0;i<8;++i)if(r.on>>i&1)r.n[i]=unit(V{A[i],B[i],C[i]});}
// Shadows: eight rays from eight neighbouring points toward one sun. Says which are stopped; where does not matter. wide: metres of a picture point at the start;
// grow: how much coarser the form may be per metre away from the start (the sun's disc blurs an edge by .0093 per metre). Trial, judged in veilcheck.cpp.
inline int veil(const Shape& S,const V* o,V d,const float (&in_)[8][7],int ask,float wide,float grow,float most,float slope,long* looks=nullptr){const Person& P=S.P;alignas(32) float x[8],y[8],z[8],T[8],E[8],a[7][8],b[7][8];int go=0,on=0;
    for(int i=0;i<8;++i){x[i]=o[i].x;y[i]=o[i].y;z[i]=o[i].z;T[i]=1e9f;E[i]=-1;for(int j=0;j<7;++j){a[j][i]=1e9f;b[j][i]=-1e9f;if(!(ask>>i&1)||in_[i][j]>1e8f)continue;const V q=P.ball[j].c-o[i];const float m1=dot(q,d),R=P.ball[j].r+.02f,h=R*R-dot(q-d*m1,q-d*m1);if(h<=0)continue;const float e=std::sqrt(h);a[j][i]=std::max(0.f,std::max(in_[i][j],m1-e));b[j][i]=std::min(most,m1+e);if(a[j][i]<b[j][i]){T[i]=std::min(T[i],a[j][i]);E[i]=std::max(E[i],b[j][i]);}}go|=(T[i]<E[i])<<i;}
    const W O(load(x),load(y),load(z)),D(d);F8 t=load(T);const F8 far=load(E);alignas(32) float keep_[8],now_[8];
    for(int n=0;n<800&&go;++n){for(int i=0;i<8;++i)keep_[i]=go>>i&1?1.f:0.f;const M8 live=load(keep_)>F8(.5f);int parts=0;F8 next(1e9f);for(int j=0;j<7;++j){const F8 A=load(a[j]),B=load(b[j]);const M8 inside=(t+F8(1e-5f)>A)&(t<B);if(bits(inside&live))parts|=1<<j;next=sel(A>t,min_(next,A),next);}
        if(!parts){t=sel(live,next,t);go&=bits(t<far);continue;}
        _mm256_store_ps(now_,t.v);float least=1e9f;for(int i=0;i<8;++i)if(go>>i&1)least=std::min(least,now_[i]);const float pix=.5f*wide+grow*least;const auto f=S(O+D*t,pix,parts);if(looks)++*looks;
        const float close_=.00012f+std::min(.10f*pix,.0006f);const int hit=bits(f.d<F8(close_))&bits(f.m>F8(0.f))&go;on|=hit;go&=~hit;
        const F8 step=max_(f.d*F8(slope)*sel(f.d<F8(close_*8),F8(.78f),F8(1.f)),F8(.00025f+.03f*pix));t=sel(live,min_(t+step,max_(next,t+F8(.0002f))+F8(1e-5f)),t);go&=bits(t<far);}
    return on;}
}
