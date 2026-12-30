#pragma once
// Reference for left and right: a board with an arrow to the READER'S RIGHT, a dot over the arrow's tail (his upper left) and the cord word "ka-lon". Only for reference-hand/draw.sh, never in the game.
// The arrow is plain geometry and uses none of script.hpp's turning, so it also catches a mistake there. seed 0: on a wall, faces +z. 1: hanging, both sides. 2: lying, faces up, its foot towards +z.
#include "civ-form.hpp"
#include "civ/worlds/n2/script.hpp"
#include <algorithm>
#include <cmath>
namespace civcity {
struct HandBoard final:Form {
    static constexpr double A=.75,B=.55;unsigned kind;civ::n2::Text word;std::vector<civ::n2::Mark> back;double S;
    explicit HandBoard(unsigned k):kind(k){word=civ::n2::writeCord(civ::n2::spell("ka-lon"));for(const auto& m:word.marks)back.push_back(civ::n2::facingBack(m));S=std::min(.55,1.25/word.w);lo={-1.1,-.9,-.3};hi={1.1,1.2,.06};if(kind==1)lo={-.8,-.6,-.06};if(kind==2){lo={-1.1,-.3,-.9};hi={1.1,.06,.9};}}
    static double seg(double x,double y,double ax,double ay,double bx,double by){const double dx=bx-ax,dy=by-ay,t=std::clamp(((x-ax)*dx+(y-ay)*dy)/(dx*dx+dy*dy),0.,1.);return std::hypot(x-ax-dx*t,y-ay-dy*t);}
    // x in the board's own axes. On the +z face the reader's right is +x, on the -z face it is -x.
    bool ink(double x,double y,bool rear)const{const double r=rear?-x:x;double e=std::min({seg(r,y,-.55,.22,.55,.22),seg(r,y,.55,.22,.36,.36),seg(r,y,.55,.22,.36,.08)});if(e<.028||std::hypot(r+.50,y-.42)<.05)return true;
        e=1e9;for(const auto& m:rear?back:word.marks)e=std::min(e,S*double(civ::n2::away(m,float(x/S+(rear?-1:1)*word.w/2),float((y+.48)/S))));return e<.016;}
    static bool slab(P o,P d,P l,P u,double from,double far,double& t,int& side){const double p[3]={o.x,o.y,o.z},q[3]={d.x,d.y,d.z},a_[3]={l.x,l.y,l.z},b_[3]={u.x,u.y,u.z};double a=-1e30,b=1e30;int k0=0;for(int k=0;k<3;++k){if(std::abs(q[k])<1e-12){if(p[k]<a_[k]||p[k]>b_[k])return false;continue;}double s=(a_[k]-p[k])/q[k],e=(b_[k]-p[k])/q[k];if(s>e)std::swap(s,e);if(s>a)a=s,k0=k;b=std::min(b,e);}if(a>=b||a<=from||a>=far)return false;t=a;side=k0;return true;}
    bool trace(P o,P d,double from,double far,double,FormHit& h)const override{
        const auto lay=[&](P q){return kind==2?P{q.x,-q.z,q.y}:q;};const auto stand=[&](P q){return kind==2?P{q.x,q.z,-q.y}:q;};o=lay(o);d=lay(d);      // a rigid quarter turn about x
        double t=0;int s=0;bool any=false;const auto hit=[&](P n){h=FormHit{};h.t=t;h.flat=h.normal=stand(n);h.rough=.9;any=true;far=t;};const auto n=[&]{return P{s==0?(d.x>0?-1.:1.):0,s==1?(d.y>0?-1.:1.):0,s==2?(d.z>0?-1.:1.):0};};
        if(kind!=1&&slab(o,d,{-1.1,-.9,-.3},{1.1,.9,0},from,far,t,s)){hit(n());h.colour={.33,.30,.26};}
        if(kind==1)for(double x:{-.6,.6})if(slab(o,d,{x-.015,B,-.015},{x+.015,1.2,.015},from,far,t,s)){hit(n());h.colour={.1,.1,.1};}
        if(slab(o,d,{-A,-B,kind==1?-.02:0},{A,B,.02},from,far,t,s)){hit(n());const P at=o+d*t;h.colour=s==2&&ink(at.x,at.y,d.z>0)?P{.03,.03,.035}:P{.72,.70,.64};}
        return any;}
};
}
