#pragma once
// PERI_CIV_THIN=1 (off when unset): round bars of the ocean city (cables, ribs, hoops) that are thinner than a pixel and a half. A single ray hits such a bar here and
// misses it there, and a line falls into dashes. From that width on the body steps back and the bar covers each pixel with its true share: width of bar / width of pixel.
// Thin layers get no haze outside. What stands behind already carries it, so the bar's share is multiplied by how clear the air is on the way: the same result.
#include "civ-form.hpp"
#include <algorithm>
#include <cmath>
namespace civcity {
struct ThinBars final:Form {
    static constexpr double Least=1.5;                          // pixels: below this width the share is drawn, above it the body
    struct Bar {P a,b;double r;int mat;};struct Node {P lo,hi;double r;int a,b;};      // b<0: bars a..a-b, else the two nodes
    std::vector<Bar> bar;std::vector<Node> node;
    static double thick(const civ::Solid& s){return (s.s[6]+s.s[7])*.5;}
    static P colourOf(int mat){static const P c[8]={{.44,.36,.26},{.35,.335,.31},{.56,.51,.43},{.28,.225,.18},{.17,.18,.185},{.40,.22,.14},{.22,.30,.27},{.50,.43,.33}};return mat>=200&&mat<208?c[mat-200]:P{.20,.205,.21};}
    explicit ThinBars(const std::vector<civ::Solid>& all){
        for(const civ::Solid& s:all)if(s.kind==civ::Limb){const double* k=s.s;const auto at=[&](double t){const double w=1-t;return s.c+s.u*(w*w*k[0]+2*w*t*k[2]+t*t*k[4])+s.v*(w*w*k[1]+2*w*t*k[3]+t*t*k[5]);};
            const double off=std::hypot(k[2]-(k[0]+k[4])*.5,k[3]-(k[1]+k[5])*.5)*.5;const int n=std::clamp(int(std::ceil(std::sqrt(off/std::max(.1,.25*thick(s))))),1,12);for(int i=0;i<n;++i)bar.push_back({at(double(i)/n),at(double(i+1)/n),thick(s),s.mat});}
        if(bar.empty()){lo=hi={0,0,0};return;}split(0,int(bar.size()));lo=node[0].lo;hi=node[0].hi;}
    int split(int a,int e){
        const int me=int(node.size());node.push_back({});P l{1e30,1e30,1e30},h{-1e30,-1e30,-1e30};double r=0;
        for(int i=a;i<e;++i){const Bar& q=bar[size_t(i)];r=std::max(r,q.r);for(P p:{q.a,q.b}){l={std::min(l.x,p.x-q.r),std::min(l.y,p.y-q.r),std::min(l.z,p.z-q.r)};h={std::max(h.x,p.x+q.r),std::max(h.y,p.y+q.r),std::max(h.z,p.z+q.r)};}}
        Node n{l,h,r,a,-(e-a)};if(e-a>4){const P d=h-l;const int k=d.x>=d.y&&d.x>=d.z?0:d.y>=d.z?1:2;const auto mid=[k](const Bar& q){const P m=q.a+q.b;return k==0?m.x:k==1?m.y:m.z;};const int m=(a+e)/2;
            std::nth_element(bar.begin()+a,bar.begin()+m,bar.begin()+e,[&](const Bar& x,const Bar& y){return mid(x)<mid(y);});n.a=split(a,m);n.b=split(m,e);}
        node[size_t(me)]=n;return me;}
    bool trace(P,P,double,double,double,FormHit&)const override{return false;}      // the bodies themselves stay in the kit's tree, shadows too
    bool blocks(P,P,double,double,double)const override{return false;}
    static double clear(P o,P d,double t){double sum=0;for(int i=0;i<6;++i){const P p=o+d*(t*(i+.5)/6);sum+=std::exp(-std::max(0.,p.y+(p.x*p.x+p.z*p.z)/2.0016e7)/7500);}return std::exp(-2.2e-5*t*sum/6);}
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const override{
        if(node.empty()||most<1)return 0;int used=0;int stack[64],top=0;stack[top++]=0;const double O[3]={o.x,o.y,o.z},D[3]={d.x,d.y,d.z};
        while(top){const Node& n=node[size_t(stack[--top])];
            const P c=(n.lo+n.hi)*.5,h=(n.hi-n.lo)*.5;const double away=(c-o).size(),reach=h.size();
            const double grow=pixel*(away+reach);const double L[3]={n.lo.x-grow,n.lo.y-grow,n.lo.z-grow},H[3]={n.hi.x+grow,n.hi.y+grow,n.hi.z+grow};double a=from,b=far+n.r*2;bool in=true;
            for(int i=0;i<3&&in;++i){if(std::abs(D[i])<1e-12){in=O[i]>=L[i]&&O[i]<=H[i];continue;}const double p=(L[i]-O[i])/D[i],q=(H[i]-O[i])/D[i];a=std::max(a,std::min(p,q));b=std::min(b,std::max(p,q));in=a<=b;}
            if(!in)continue;if(n.b>=0){if(top<62){stack[top++]=n.a;stack[top++]=n.b;}continue;}
            for(int i=n.a;i<n.a-n.b;++i){const Bar& q=bar[size_t(i)];const P e=q.b-q.a,w=o-q.a;const double ee=e.dot(e),ed=e.dot(d),wd=w.dot(d),we=w.dot(e),den=ee-ed*ed;if(den<1e-9*ee)continue;
                const double s=(we-wd*ed)/den,t=(we*ed-wd*ee)/den;if(s<0||s>=1||t<=from)continue;const double wide=t*pixel;if(2*q.r>=Least*wide)continue;const double at=t-1.05*q.r;if(at>=far||at<=from)continue;
                const P gap=o+d*t-(q.a+e*s);const double g=gap.size(),share=std::clamp((std::min(g+q.r,.5*wide)-std::max(g-q.r,-.5*wide))/wide,0.,1.)*clear(o,d,t);if(share<.002)continue;
                const P x=e*(1/std::sqrt(ee));FormVeil f;f.t=at;f.share=share;f.flat=(x*d.dot(x)-d).unit();f.colour=colourOf(q.mat);f.rough=q.mat==210?.45:.85;f.metal=q.mat==210?.55:0;
                if(used==most){FormVeil& z=out[most-1];FormVeil& y=f.t<z.t?f:z;const double both=1-(1-z.share)*(1-f.share);FormVeil k=y;k.share=both;z=k;int j=most-1;while(j>0&&out[j-1].t>out[j].t){std::swap(out[j-1],out[j]);--j;}continue;}
                int j=used++;while(j>0&&out[j-1].t>f.t){out[j]=out[j-1];--j;}out[j]=f;}
        }
        return used;}
};
}
