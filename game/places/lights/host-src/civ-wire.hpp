#pragma once
// A wire across a lane for climbers: anchor plates, eye bolts, tensioner and the sagging wire itself, all of iron. Part of the form `beds`
// (civ-bedtree.hpp), made from the same line `wire` the plants read, so stem and wire always lie on one curve.
#include "civ-form.hpp"
#include <cstdlib>
#include "civ-ground.hpp"
namespace civcity::beds {
class Wire:public Form {
    struct Rod {P a,b;double r;int stuff;};                       // stuff 0 = bright strands, 1 = dull galvanised iron
    std::vector<Rod> rods;P U,V,W,plate[2];unsigned id;           // plate: middles of the two anchor plates
    static constexpr double half=.06,thick=.004;
    void grow(P p,double r){lo={std::min(lo.x,p.x-r),std::min(lo.y,p.y-r),std::min(lo.z,p.z-r)};hi={std::max(hi.x,p.x+r),std::max(hi.y,p.y+r),std::max(hi.z,p.z+r)};}
    static bool rod(const Rod& q,double r,P o,P d,double from,double far,double& t,P& n){       // t counts in lengths of d
        // Directions come rounded to float: their length is off by up to 1e-7, which at 1 km moved this wire by .3 m. So measure it, and start beside the wire.
        const double dd=d.dot(d),far0=(q.a-o).dot(d)/dd;o=o+d*far0;from-=far0;far-=far0;
        const P e=q.b-q.a,m=o-q.a;const double ee=e.dot(e),ed=e.dot(d),em=e.dot(m),A=ee*dd-ed*ed,B=ee*m.dot(d)-em*ed,C=ee*(m.dot(m)-r*r)-em*em;
        const auto ball=[&](P c){const P k=o-c;const double b=k.dot(d),h=b*b-dd*(k.dot(k)-r*r);if(h<0)return false;const double s=(-b-std::sqrt(h))/dd;if(!(s>from&&s<far))return false;t=s+far0;n=(o+d*s-c)*(1/r);return true;};
        if(A>1e-12*ee){const double h=B*B-A*C;if(h<0)return false;const double s=(-B-std::sqrt(h))/A,y=em+s*ed;
            if(y>0&&y<ee){if(!(s>from&&s<far))return false;t=s+far0;n=(o+d*s-q.a-e*(y/ee))*(1/r);return true;}return ball(y<=0?q.a:q.b);}
        return ball(ed>0?q.a:q.b);
    }
public:
    // From the origin to b, in the city's axes. Both ends lie 3 cm before their wall.
    Wire(P b,P up,double sag,unsigned seed):id(seed){
        lo={1e9,1e9,1e9};hi={-1e9,-1e9,-1e9};U=(b-up*b.dot(up)).unit();W=up;V=P{W.y*U.z-W.z*U.y,W.z*U.x-W.x*U.z,W.x*U.y-W.y*U.x};
        const double l=b.size();const auto on=[&](double t){return b*t-up*(4*sag*t*(1-t));};constexpr int n=32;
        for(int i=0;i<n;++i)rods.push_back({on(double(i)/n),on(double(i+1)/n),.003,0});
        for(int k=0;k<2;++k){
            const P end=k?b:P{0,0,0},in=U*(k?-1.:1.);plate[k]=end-in*.026;
            rods.push_back({end-in*.022,end+in*.012,.0065,1});               // the bolt with its eye
            for(int i=0;i<8;++i){const double x=.7853982*i,y=.7853982*(i+1);const P c=end+in*.028;rods.push_back({c+in*(.017*std::cos(x))+W*(.017*std::sin(x)),c+in*(.017*std::cos(y))+W*(.017*std::sin(y)),.004,1});}
            for(double x:{-.042,.042})for(double y:{-.042,.042})rods.push_back({end-in*.024+V*x+W*y,end-in*.017+V*x+W*y,.007,1});      // four bolt heads
        }
        const auto at=[&](double m){return on(m/l);};                         // the tensioner beside the first wall: two rods between two nuts, a screw at each end
        for(double x:{.13,.30})rods.push_back({at(x-.012),at(x+.012),.0125,1});
        for(double s:{-1.,1.})rods.push_back({at(.13)+W*(.0105*s),at(.30)+W*(.0105*s),.0042,1});
        rods.push_back({at(.05),at(.18),.0048,1});rods.push_back({at(.25),at(.36),.0048,1});rods.push_back({at(.355),at(.41),.0062,1});rods.push_back({at(l-.12),at(l-.05),.0062,1});
        for(const Rod& q:rods){grow(q.a,q.r+.004);grow(q.b,q.r+.004);}for(const P& q:plate)grow(q,half*1.5);
    }
    static bool hidden(){static const bool off=[]{const char* q=std::getenv("PERI_CIV_WIRE");return q&&std::atoi(q)==0;}();return off;}      // PERI_CIV_WIRE=0: the iron wires are not drawn
    bool trace(P o,P d,double from,double far,double pixel,FormHit& out)const override{
        if(hidden())return false;
        double best=far;P n;int stuff=-1;
        for(const Rod& q:rods){                                               // thinner than a pixel it would come and go: up to 3 mm more, no farther
            const P m=(q.a+q.b)*.5-o;const double t0=std::max(0.,m.dot(d)),r=std::max(q.r,std::min(q.r+.003,.5*pixel*t0));if(pixel*t0>2*(q.r+.003))continue;double t;      // finer than a pixel: veils() below
            P k;if(rod(q,r,o,d,from,best,t,k)){best=t;n=k;stuff=q.stuff;}}
        for(const P& c:plate){
            const P m=o-c;const P ax[3]={U,V,W};const double h[3]={thick,half,half};double a=from,b=best;P face;bool hit=true;
            for(int k=0;k<3&&hit;++k){const double p=m.dot(ax[k]),v=d.dot(ax[k]);if(std::abs(v)<1e-12){hit=std::abs(p)<=h[k];continue;}const double x=(-h[k]-p)/v,y=(h[k]-p)/v;if(std::min(x,y)>a){a=std::min(x,y);face=ax[k]*(v>0?-1.:1.);}b=std::min(b,std::max(x,y));hit=a<=b;}
            if(hit&&a>from&&a<best){best=a;n=face;stuff=2;}
        }
        if(stuff<0)return false;
        const P p=o+d*best;const double px=std::max(.0004,best*pixel),u=p.dot(U)+p.dot(V),v=p.dot(W),rust=std::clamp(.35+1.1*civ::skin::grain(u,v,.05,4,px,id+3),0.,1.);
        out.t=best;out.flat=out.normal=n.unit();out.glow={0,0,0};out.soft=0;
        const P iron{.30,.30,.29},brown{.135,.062,.030};const double r=stuff==0?.15*rust:stuff==1?.55*rust:.75*rust;
        out.colour=iron*(1-r)+brown*r;out.metal=stuff==0?.7*(1-r):.5*(1-r);out.rough=.45+.45*r;return true;
    }
    // Where a pixel is wider than the wire, single rays would hit or miss it and leave rows of dots. There it is a thin layer that hides its share of the
    // pixel: full where trace() ends, then falling evenly with distance. Needs an engine that draws Form::veils.
    int veils(P o,P d,double from,double far,double pixel,FormVeil& out)const{
        if(hidden())return 0;
        double best=0;const double dd=d.dot(d);
        for(const Rod& q:rods)if(q.stuff==0){
            const P e=q.b-q.a;const double far0=((q.a+q.b)*.5-o).dot(d)/dd;if(!(far0>from&&far0<far))continue;const double p=pixel*far0,wide=2*(q.r+.003);if(p<=wide)continue;
            const P m=o+d*far0-q.a;const double ee=e.dot(e),ed=e.dot(d),A=ee*dd-ed*ed,y=std::clamp(A>1e-12*ee?(e.dot(m)*dd-ed*m.dot(d))/A:.5,0.,1.);
            const P c=m-e*y,off=c-d*(c.dot(d)/dd);const double share=wide/p*std::max(0.,1-off.size()/p);if(share<=best)continue;
            best=share;out.t=far0;P n=d*-1.-e*(-ed/ee);out.flat=n.size()>1e-6?n.unit():W;
        }
        if(best<=.002)return 0;out.share=best;out.glow={0,0,0};out.colour=P{.30,.30,.29}*.925+P{.135,.062,.030}*.075;out.metal=.65;out.rough=.48;return 1;
    }
};
}
