#pragma once
// FALLEN ROCK: blocks bounded by the planes they broke along, frozen into the ice at the foot of a wall. Until 22 Dec 2026, 23:15 they were bumps in the mountain's own map, one height every .84 m:
// large ones looked like cut boxes, small ones like cones. A block here is exact at any distance.
#include "crust.hpp"
namespace civ::rock {
struct Stones {
    struct Stone {P c;double r=1;int n=0;P face[12];double off[12];unsigned key=0;bool ice=false;double cap=0;};      // cap: snow on a plate, metres, over its first face; it hangs over the edge
    struct Hit {double t=0;P at,flat,normal;const Stone* on=nullptr;};
    std::vector<Stone> all;struct Node {P lo,hi;int a=0,b=0,left=-1,right=-1;};std::vector<Node> node;std::once_flag once;
    static double pick(unsigned a,unsigned b){uint32_t q=a*0x9e3779b1u^(b*31u+7u)*0xc2b2ae35u;q^=q>>15;q*=0x2c1b3c6du;q^=q>>12;q*=0x297a2d39u;q^=q>>15;return q/4294967296.;}
    // r: half its size; ice: height of the ice there. A third to a half of it lies below.
    void add(double x,double z,double ice,double r,unsigned key){
        Stone s;s.r=r;s.key=key;const auto of=[&](unsigned k,double a,double b){return a+(b-a)*pick(key,k);};const double turn=of(1,0,6.2832),flat=of(2,.55,.95),longer=of(3,.75,1.),lean=of(4,-.35,.35),lean2=of(5,-.35,.35);s.c={x,ice+r*of(6,-.10,.28),z};
        const auto face=[&](P n,double d){n=n.unit();s.face[s.n]=n;s.off[s.n++]=d*r;};const int sides=5+int(of(7,0,1.99));
        for(int i=0;i<sides;++i){const double a=turn+(i+of(10+unsigned(i),-.28,.28))*6.2832/sides,c=std::cos(a-turn),w=1-(1-longer)*c*c;face({std::cos(a),of(20+unsigned(i),-.20,.62),std::sin(a)},w*of(30+unsigned(i),.62,1.));}
        face({lean,1,lean2},flat*of(40,.70,.95));for(int i=0;i<3;++i){const double a=turn+1.+i*2.1+of(41+unsigned(i),-.5,.5);face({std::cos(a),of(45+unsigned(i),.7,1.6),std::sin(a)},flat*of(50+unsigned(i),.72,1.05));}face({0,-1,0},1.);all.push_back(s);
    }
    // A plate of broken ice: thick as the sea or the glacier's skin froze, six or so sides, tilted by lean towards way. half: half its length.
    void plate(double x,double z,double ice,double half,double thick,double way,double lean,unsigned key){
        Stone s;s.r=half;s.key=key;s.ice=true;const auto of=[&](unsigned k,double a,double b){return a+(b-a)*pick(key,k);};const P n=P{-std::sin(lean)*std::cos(way),std::cos(lean),-std::sin(lean)*std::sin(way)}.unit(),u=P{std::cos(way),std::tan(lean),std::sin(way)}.unit(),v=u.cross(n);
        s.c={x,ice+half*std::sin(lean)*of(1,.30,.75)+thick*of(2,-.1,.4),z};s.face[0]=n;s.cap=(.03+.10*of(8,0,1)*std::min(1.,half))*std::clamp((std::cos(lean)-.72)*5,.15,1.);s.off[0]=thick*.5+s.cap;s.face[1]=n*-1.;s.off[1]=thick*.5;s.n=2;const int sides=6+int(of(3,0,3.99));const double turn=of(4,0,6.2832),slim=of(5,.55,1.);
        for(int i=0;i<sides;++i){const double a=turn+(i+of(10+unsigned(i),-.45,.45))*6.2832/sides,c=std::cos(a),q=std::sin(a);const P e=(u*c+v*q+n*of(20+unsigned(i),-.28,.28)).unit();s.face[s.n]=e;s.off[s.n++]=half*of(30+unsigned(i),.55,1.)*(1-(1-slim)*q*q);}
        all.push_back(s);
    }
    static bool cut(const Stone& s,P o,P d,double from,double far,double pixel,Hit* h){
        const P q=o-s.c;double in=-1e30,out=far;int first=-1;for(int i=0;i<s.n;++i){const double v=s.face[i].dot(d),e=s.off[i]-s.face[i].dot(q);if(std::abs(v)<1e-12){if(e<0)return false;continue;}const double t=e/v;if(v<0){if(t>in){in=t;first=i;}}else out=std::min(out,t);if(in>out)return false;}
        if(in<=from||in>=far||first<0)return false;if(!h)return true;h->t=in;h->at=o+d*in;h->flat=s.face[first];h->on=&s;
        // Broken, not sawn: the sides of a plate, and every face of a rock, stand back by up to a hand's breadth, unevenly. The flat faces bound it; within them the way is walked.
        const double back=(s.ice?.05:.035)+(s.ice?.075:.05)*std::min(1.2,s.r),fine=std::clamp(2-3*pixel*in/back,0.,1.);
        if(fine>0){const auto dent=[&](P w){const double k=double(s.key%997);return back*fine*(.62*noise3(w.x/.42+k,w.y/.42,w.z/.42,71)+.38*noise3(w.x/.13,w.y/.13+k,w.z/.13,72));};
            const auto deep=[&](P w){double m=-1e30;const double a=dent(w);if(!s.ice){for(int i=0;i<s.n;++i)m=std::max(m,s.face[i].dot(w)-s.off[i]+a);return m;}
                // a plate: its layers stand out and back by turns; the snow on it is uneven, thin at the rim here, hanging over it there
                const double lay=s.face[0].dot(w),k=double(s.key%997),above=lay-(s.off[0]-s.cap),drape=noise3(w.x/.55+k,3.5,w.z/.55,73),bed=.022*std::sin(lay/.045+3*noise3(w.x/.8,lay/.09,w.z/.8+k,74))*fine;
                double rim=-1e30;for(int i=2;i<s.n;++i)rim=std::max(rim,s.face[i].dot(w)-s.off[i]);const double hang=above>-.10*(drape-.35)?.55:1.;      // snow reaches farther out than the broken ice under it, in tongues
                m=std::max(rim+hang*a+(above<0?bed+.022*fine:0.),lay-s.off[0]+s.cap*fine*(.9*(1-drape)*(1-drape)+std::pow(std::clamp(1+rim/.16,0.,1.),3.)*.75));return std::max(m,s.face[1].dot(w)-s.off[1]+.1*a);};
            double t=in,was=in,f=0;bool met=false;const double tight=std::max(.003,.5*pixel*in);for(int n=0;n<40&&t<out;++n){f=deep(q+d*t);if(f<tight){met=true;break;}was=t;t+=std::max(.65*f,tight);}if(!met)return false;(void)was;
            if(t>=far)return false;h->t=t;h->at=o+d*t;const P w=h->at-s.c;double best=-1e30;for(int i=0;i<s.n;++i){const double v=s.face[i].dot(w)-s.off[i]+(s.ice&&i<2?0:.5*back*fine);if(v>best){best=v;first=i;}}h->flat=s.face[first];const double e=std::max(.012,pixel*t);const P g{deep(w+P{e,0,0})-deep(w-P{e,0,0}),deep(w+P{0,e,0})-deep(w-P{0,e,0}),deep(w+P{0,0,e})-deep(w-P{0,0,e})};h->normal=g.size()>1e-9?g.unit():h->flat;return true;}
        // broken edges are not sharp: over a few centimetres the light turns from one face to the next
        const P p=h->at-s.c;P n=s.face[first];const double wide=std::max(.05*std::min(1.,s.r),1.2*pixel*in);for(int i=0;i<s.n;++i)if(i!=first){const double e=s.off[i]-s.face[i].dot(p);if(e<wide)n=n+s.face[i]*(.9*(1-e/wide));}h->normal=n.unit();return true;
    }
    int build(int a,int b){const int me=int(node.size());node.push_back({});Node n;n.lo={1e9,1e9,1e9};n.hi=n.lo*-1.;n.a=a;n.b=b;for(int i=a;i<b;++i){const Stone& s=all[size_t(i)];const double r=1.75*s.r;n.lo={std::min(n.lo.x,s.c.x-r),std::min(n.lo.y,s.c.y-r),std::min(n.lo.z,s.c.z-r)};n.hi={std::max(n.hi.x,s.c.x+r),std::max(n.hi.y,s.c.y+r),std::max(n.hi.z,s.c.z+r)};}
        if(b-a>3){const bool x=n.hi.x-n.lo.x>n.hi.z-n.lo.z;const int m=(a+b)/2;std::nth_element(all.begin()+a,all.begin()+m,all.begin()+b,[&](const Stone& p,const Stone& q){const double e=x?p.c.x:p.c.z,f=x?q.c.x:q.c.z;return e<f||(e==f&&p.key<q.key);});n.left=build(a,m);n.right=build(m,b);}node[size_t(me)]=n;return me;}
    bool trace(P o,P d,double from,double far,double pixel,Hit* h){
        std::call_once(once,[&]{if(!all.empty())build(0,int(all.size()));});if(node.empty())return false;const auto turn=[](double v){return 1/(std::abs(v)<1e-12?std::copysign(1e-12,v):v);};const P i{turn(d.x),turn(d.y),turn(d.z)};int st[48],n=0;st[n++]=0;bool any=false;
        while(n){const Node& q=node[size_t(st[--n])];const double ax=(q.lo.x-o.x)*i.x,bx=(q.hi.x-o.x)*i.x,ay=(q.lo.y-o.y)*i.y,by=(q.hi.y-o.y)*i.y,az=(q.lo.z-o.z)*i.z,bz=(q.hi.z-o.z)*i.z;if(std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from})>std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far}))continue;
            if(q.left<0){for(int k=q.a;k<q.b;++k){Hit r;if(!cut(all[size_t(k)],o,d,from,far,pixel,h?&r:nullptr))continue;if(!h)return true;far=r.t;*h=r;any=true;}continue;}st[n++]=q.left;st[n++]=q.right;}
        return any;
    }
};
}
