#pragma once
#include "cragform.hpp"
// Included from my-forms.hpp, where Form is known.
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
namespace civcity::my {
// The cable ways of a rock town. A rope of 9 cm is a third of a pixel at 300 m: as a solid bar it broke into dots. Here every rope hides exactly the share of the pixel it covers, spread
// over a pixel's own weight (a tent two pixels wide), as the elevator's line does (civ/cable/line-v1, render/civ-line.hpp): it glides and never steps, and near by it is as wide as it is.
struct RopeForm final:Form {
    std::shared_ptr<civ::rock::Crag> rock;
    explicit RopeForm(unsigned seed):rock(civ::rock::cragOf(seed)){const auto g=civ::rock::Record::open();const double m=(g.nx-1)*.5*g.step;const auto& r=rock->level.back()[0];lo={-m,-60,-m};hi={m,r.hi+30,m};}
    bool trace(P,P,double,double,double,FormHit&)const override{return false;}
    bool blocks(P,P,double,double,double)const override{return false;}      // 9 cm shut out a hundredth of the sun's disc on the ground 100 m below
    static double tent(double s){s=std::clamp(s,-1.,1.);return s<0?.5*(1+s)*(1+s):1-.5*(1-s)*(1-s);}
    // Does a rope come as near to the ray as `wide`? It is seen along the ray, z away from the eye, and hangs in the triangle of its three points. Most rays pass beside the whole triangle;
    // for the others each half of the rope has a triangle of its own, a quarter as high.
    static bool near(P a,P b,P c,double wide,int halves){
        const double x=c.x-a.x,y=c.y-a.y,far=wide*std::sqrt(x*x+y*y);const auto beside=[&](double p,double q,double r){return std::min({p,q,r})>far||std::max({p,q,r})<-far;};
        if(beside(a.x*y-a.y*x,b.x*y-b.y*x,c.x*y-c.y*x)||beside(a.x*x+a.y*y,b.x*x+b.y*y,c.x*x+c.y*y))return false;
        if(!halves)return true;
        const P l=(a+b)*.5,r=(b+c)*.5,m=(l+r)*.5;return near(a,l,m,wide,halves-1)||near(m,r,c,wide,halves-1);
    }
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const override{
        const P u=(std::abs(d.y)>.7?P{0,-d.z,d.y}:P{d.z,0,-d.x}).unit(),v{d.y*u.z-d.z*u.y,d.z*u.x-d.x*u.z,d.x*u.y-d.y*u.x};      // two directions across the ray
        int n=0;for(const auto& q:rock->ropes){
            const auto seen=[&](P p){p=p-o;return P{p.dot(u),p.dot(v),p.dot(d)};};const P A=seen(q.a),B=seen(q.b),C=seen(q.c);if(std::max({A.z,B.z,C.z})<=from||std::min({A.z,B.z,C.z})>=far)continue;
            if(!near(A,B,C,q.r+pixel*std::max({A.z,B.z,C.z,0.})+1e-4,4))continue;
            const auto at=[&](double s){const double m=1-s;return q.a*(m*m)+q.b*(2*m*s)+q.c*(s*s);};const auto away=[&](double s){const P w=at(s)-o;const double t=w.dot(d);const P e=w-d*t;return e.dot(e)/std::max(1.,t*t);};      // as an angle: near and far pieces count alike
            double s=0,best=1e300;constexpr int parts=16;for(int k=0;k<=parts;++k){const double e=away(double(k)/parts);if(e<best){best=e;s=double(k)/parts;}}
            double l=std::max(0.,s-1./parts),h=std::min(1.,s+1./parts);for(int k=0;k<26;++k){const double x=l+(h-l)*.381966,y=h-(h-l)*.381966;if(away(x)<away(y))h=y;else l=x;}s=.5*(l+h);
            const P w=at(s)-o;const double t=w.dot(d);if(t<=from||t>=far)continue;const double foot=std::max(1e-6,pixel*t),off=(w-d*t).size()/foot,half=q.r/foot,share=tent(half-off)-tent(-half-off);if(share<.004)continue;
            const P along=((q.b-q.a)*(1-s)+(q.c-q.b)*s).unit();P face=d*-1.+along*d.dot(along);if(face.dot(face)<1e-9)face=P{0,1,0};
            FormVeil z;z.t=t;z.share=std::min(1.,share);z.flat=face.unit();z.colour={.055,.053,.050};z.rough=.55;if(n<most)out[n++]=z;}
        std::sort(out,out+n,[](const FormVeil& x,const FormVeil& y){return x.t<y.t;});return n;
    }
    double open(P,P,double,double)const override{return 1;}
    static std::shared_ptr<const Form> make(unsigned seed,double){static std::mutex one;static std::map<std::string,std::shared_ptr<const Form>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[civ::rock::siteKey(seed)];if(!q)q=std::make_shared<RopeForm>(seed);return q;}
};
}
