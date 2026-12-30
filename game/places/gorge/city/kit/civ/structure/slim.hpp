#pragma once
// Bodies thinner than a pixel (PERI_CIV_THIN=1). A ray of the eye does not meet them with yes or no: it passes, and the body gives the share of the pixel that it covers there.
// Thin is judged as the eye sees it: the width across the longest visible side. So bars, rails, cables and slats count. A plate seen on its edge does not if it reaches more than two pixels' width into the picture:
// its front would stand for all of it, and soil or rock hidden under a floor would show through (seen on the ark's shore and deck, 23 Dec 2026).
#include <algorithm>
#include <cmath>
#include <cstdlib>
namespace civ::slim {
inline bool on(){static const bool q=[]{const char* v=std::getenv("PERI_CIV_THIN");return v&&*v=='1';}();return q;}
inline double wide(){static const double q=[]{const char* v=std::getenv("PERI_CIV_THINWIDE");const double x=v&&*v?std::atof(v):1;return x>=.5&&x<=4?x:1;}();return q;}
inline thread_local double eye=0;                                   // width of the pixel per metre while a ray of the eye is asked; 0: every other ray, bodies are whole
struct Eye {double was=eye;explicit Eye(double pixel){eye=on()?pixel:0;}~Eye(){eye=was;}};
// Where the body stands: the place on its long axis nearest to the ray, its two short half axes, the direction across it as the eye sees it, its width in pixels. Goes out through all levels of copies.
struct Body {P mid,a,b,side;double wide=0;
    template<class C> void outward(const C& g){const auto turn=[&](P x){return g.u*(x.x*g.sx)+g.v*(x.y*g.sy)+g.w*(x.z*g.sz);};mid=g.at+turn(mid);a=turn(a);b=turn(b);side=turn(side).unit();}};
struct Cover {double t=0,share=0;P n;Body body;};
// o, e in the body's frame, e one long, L: how long the ray's own direction is there (t counts in it). true: thinner than the pixel for this ray. c: the share it covers, 0 if it passes the pixel by.
inline bool of(const Solid& s,P o,P e,double L,double pixel,Cover* c=nullptr){
    if(s.kind!=Box&&s.kind!=Cylinder&&s.kind!=Oval)return false;
    const double h[3]={s.h.x,s.h.y,s.h.z},least=2*std::min({h[0],h[1],h[2]});const P w=s.c-o;
    const double more=wide();if(least*least>2*more*more*pixel*pixel*(w.dot(w)+s.h.dot(s.h)))return false;                       // nearly all bodies end here: too thick at any place of theirs
    const P ax[3]={s.u,s.v,s.w};double k[3],most=-1;int l=0;for(int i=0;i<3;++i){k[i]=ax[i].dot(e);const double q=h[i]*h[i]*(1-k[i]*k[i]);if(q>most)most=q,l=i;}
    const P x=e.cross(ax[l]);const double l2=x.dot(x);if(l2<1e-6)return false;const double lx=std::sqrt(l2);const P side=x*(1/lx);
    const double we=w.dot(e),wa=w.dot(ax[l]),far=(we-k[l]*wa)/l2;if(!(far>0))return false;      // where the ray comes nearest to the long axis
    double half=0,round=0,deep=0;for(int i=0;i<3;++i)if(i!=l){const double q=h[i]*std::abs(ax[i].dot(side));if(s.kind==Box||(s.kind==Cylinder&&i==1))half+=q;else round+=q*q;deep+=h[i]*std::abs(k[i]);}half+=std::sqrt(round);
    const double foot=far*pixel;if(2*half>=foot*more||deep>std::min(.3*far,2*foot))return false;if(!c)return true;
    const auto part=[&](double off,double size){return std::clamp((std::min(off+size,foot*.5)-std::max(off-size,-foot*.5))/foot,0.,1.);};
    c->share=part(std::abs(w.dot(side)),half)*part(std::abs(far*k[l]-wa)*lx,h[l]*lx);if(!(c->share>0))return true;c->t=std::max(0.,far-deep)/L;
    {const double z=std::clamp(far*k[l]-wa,-h[l],h[l]);const int i=(l+1)%3,j=(l+2)%3;c->body={s.c+ax[l]*z,ax[i]*h[i],ax[j]*h[j],side,2*half/foot};}
    P n{0,0,0};if(s.kind==Box){for(int i=0;i<3;++i)if(i!=l){const int j=3-i-l;n=n+ax[i]*(-k[i]*h[j]);}}else n=ax[l]*k[l]-e;c->n=n.dot(n)>1e-18?n.unit():e*-1.;return true;
}
struct List;inline thread_local List* take=nullptr;                    // where the search puts the thin bodies it passes; null: it only passes them
inline bool faces(){static const bool q=[]{const char* v=std::getenv("PERI_CIV_THINFACE");return on()&&v&&*v=='1';}();return q;}
// Two sides of one box in a pixel. n: the other side; mine, other: how wide the side that was hit and the other one look, in pixels; rise: from the hit to the edge between them; deepMine, deepOther: how far each goes from that edge.
struct Two {P n;double mine=0,other=0,rise=0,deepMine=0,deepOther=0;};
inline double part(double mine,double other){return other<=0?0:mine<1?(other>=1?1-mine:other/(other+mine)):other<1?other*(1-other):0;}
// h: half sizes, x: the hit, m: its normal, e: direction (one long), all in the box's own axes; foot: width of the pixel there.
inline bool side(P h,P x,P m,P e,double foot,Two& w){
    const double H[3]={h.x,h.y,h.z},X[3]={x.x,x.y,x.z},M[3]={std::abs(m.x),std::abs(m.y),std::abs(m.z)},E[3]={e.x,e.y,e.z};const int f=M[0]>M[1]&&M[0]>M[2]?0:M[1]>M[2]?1:2;double most=.004;if(M[f]<.9)return false;
    for(int i=0;i<3;++i)if(i!=f&&std::abs(E[i])>1e-6){const double g=E[i]<0?1:-1,q=std::sqrt(std::max(1e-12,1-E[3-f-i]*E[3-f-i])),below=std::max(0.,H[i]-g*X[i]),mine=2*H[i]*std::abs(E[f])/(q*foot),other=2*H[f]*std::abs(E[i])/(q*foot);
        if(mine>=1&&(other>=1||below*std::abs(E[f])/(q*foot)>=1))continue;const double k=part(mine,other);
        if(k>most){most=k;w={{i==0?g:0,i==1?g:0,i==2?g:0},mine,other,below,2*H[i],2*H[f]};}}
    return most>.004;}
// How far down from its edge a side is open to the eye, as a part of deep: what stands before it hides it from the bottom up. A stone laid flush against the next one ends after one ray, a side quite free after two.
// at: a place on the edge, out: normal of the side, down: along it away from the edge; blocked(from, direction, length). The rays start a pixel above everything that could hide a side whose edge is seen.
template<class B> double bare(P at,P out,P down,P d,double deep,double foot,const B& blocked){
    const double s=-out.dot(d),c=std::max(.02,down.dot(d));if(s<=1e-6)return 0;const auto open=[&](double k){const double z=deep*k,l=(z+foot/std::max(s,.1)+.01)/c;return !blocked(at+out*.002+down*z-d*l,d,l-.0005);};
    if(!open(1/128.))return 0;if(open(31/32.))return 1;double a=1/128.,b=31/32.;for(int i=0;i<5;++i){const double m=b>4*a?std::sqrt(a*b):(a+b)*.5;(open(m)?a:b)=m;}return (a+b)*.5;}
// The other side's part of the pixel, by what can be seen of both. p: the hit, front: its normal, side: the other normal, all in the axes of blocked.
template<class B> double share(const Two& w,P p,P front,P side,P d,double foot,const B& blocked){
    if(front.dot(d)>0)front=front*-1.;const P edge=p+side*w.rise;const double other=w.other*bare(edge,side,front*-1.,d,w.deepOther,foot,blocked);if(other<=0)return 0;
    return part(w.mine<3?std::max(.004,w.mine*bare(edge,front,side*-1.,d,w.deepMine,foot,blocked)):w.mine,other);}
struct Seen {double t=0,share=0;P n,colour;int mat=0;Body body;};
struct List {static constexpr int Most=48;int n=0;Seen l[Most];void add(const Seen& q){if(n<Most&&q.share>.002)l[n++]=q;}};
// The ray (e one long) met a surface at t with normal n. A thin body near that surface is judged against the surface itself and not by its distance alone: what lies under it does not show, what is sunk into it loses the part that is seen below it,
// and what lies on it is met only by the rays that do not reach the surface before it: these carry the share of the others too, so that the mean over the pixels round it is right.
inline void settle(List& q,P o,P e,double t,P n,double pixel){
    if(n.dot(e)>0)n=n*-1.;const double sine=std::max(-n.dot(e),.005);const P p=o+e*t;
    for(int i=0;i<q.n;++i){Seen& s=q.l[i];const Body& b=s.body;if(!(b.wide>0))continue;const double far=(b.mid-o).dot(e),foot=far*pixel,deep=std::abs(b.a.dot(e))+std::abs(b.b.dot(e)),out=std::abs(b.a.dot(n))+std::abs(b.b.dot(n)),above=(b.mid-p).dot(n),slope=std::abs(b.side.dot(n))/sine;
        if(std::abs(far-t)>foot*slope+deep+out/sine)continue;if(above+out<=1e-3){s.share=0;continue;}if(above<out){const double across=2*(std::abs(b.a.dot(b.side))+std::abs(b.b.dot(b.side)));s.share*=std::clamp(1-(out-above)*std::abs(b.side.dot(n))/std::max(across,1e-9),0.,1.);}      // the sunk part is lost only as far as it is seen across: from the front a bar set into a pane covers its full width
        const double r=std::min(b.wide,1.),y=(1+r)*.5-(deep+std::max(0.,above)/sine)/(foot*slope+1e-12),lost=y<=0?0:y<r?y*y*.5:r*r*.5+r*(std::min(y,1.)-r);s.share=std::min(1.,s.share*std::min(r/std::max(r-lost,1e-9),2.5));}
}
// The surfaces that the eye's last rays met, in the axes they were asked in: the layers in front of them are asked for a little later, by the same thread.
struct Met {P o,d,n;double t=-1;bool done=false;};      // done: the thin bodies in front are already mixed into it
inline thread_local Met lately[128];inline thread_local unsigned latest=0;
inline void meets(P o,P d,double t,P n,bool done){if(eye>0)lately[latest++%128]={o,d,n,t,done};}
inline const Met* met(P o,P d,double t){for(unsigned j=1;j<=128;++j){const Met& m=lately[(latest-j)%128];if(m.d.x==d.x&&m.d.y==d.y&&m.d.z==d.z&&m.o.x==o.x&&m.o.y==o.y&&m.o.z==o.z&&std::abs(m.t-t)<=1e-5*t)return &m;}return nullptr;}
struct Take {List* was=take;explicit Take(List* q){take=q;}~Take(){take=was;}};
// Everything in the list between a and b as one sheet. Neighbours at one depth add up (a row of bars has a known share), what stands behind that gets the rest.
struct Sheet_ {double t=0,share=0;P n,colour;double top=0,at=0;P face;};
inline Sheet_ sheet(List& q,double a,double b,double pixel){
    Sheet_ r;r.n=r.colour=P{0,0,0};std::sort(q.l,q.l+q.n,[](const Seen& x,const Seen& y){return x.t!=y.t?x.t<y.t:x.share<y.share;});double left=1,W=0;
    for(int i=0;i<q.n;){if(q.l[i].t<a||q.l[i].t>=b){++i;continue;}const double end=q.l[i].t*(1.01+4*pixel);double sum=0;int j=i;for(;j<q.n&&q.l[j].t<=end&&q.l[j].t<b;++j)sum+=q.l[j].share;
        const double k=left*(sum>1?1/sum:1);if(k*sum>r.top){r.top=k*sum;r.at=0;r.face=P{0,0,0};for(int e=i;e<j;++e){r.at+=q.l[e].t*q.l[e].share/sum;r.face=r.face+q.l[e].n*q.l[e].share;}}for(;i<j;++i){const Seen& s=q.l[i];const double w=k*s.share;W+=w;r.t+=w*s.t;r.n=r.n+s.n*w;r.colour=r.colour+s.colour*w;}left*=1-std::min(1.,sum);}
    if(W>0){r.t/=W;r.colour=r.colour*(1/W);r.n=r.n.dot(r.n)>1e-12?r.n.unit():P{0,1,0};}r.share=1-left;return r;
}
// The pixel as a cone against boxes: near sides are met earlier, far sides left later, by half a pixel's width at every distance.
struct Cone {
    double o[3],near_[3],far_[3];bool back[3];
    Cone(P o_,P d,double wide){const double a[3]={o_.x,o_.y,o_.z},b[3]={d.x,d.y,d.z};for(int k=0;k<3;++k){const double s=b[k]<0?-1:1,m=std::abs(b[k]);o[k]=a[k];back[k]=b[k]<0;near_[k]=s/(m+wide);far_[k]=s/std::max(m-wide,1e-12);}}
    bool meets(const float* lo,const float* hi,double from,double to)const{for(int k=0;k<3;++k){const double n=back[k]?hi[k]:lo[k],f=back[k]?lo[k]:hi[k];from=std::max(from,(n-o[k])*near_[k]);to=std::min(to,(f-o[k])*far_[k]);}return from<=to*1.000001+1e-9;}
};
}
