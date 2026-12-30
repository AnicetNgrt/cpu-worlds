#pragma once
// The ground of every planted bed as a civcity::Form: soil, moss, and the stone around it. One form per bed.
//   place.txt:  form bed X Y Z 0 SEED      written by beds.py (bedforms.txt). SEED = number of the bed + 1000*style + 10000*rim in cm.
//   maker:      if(name=="bed")return &civcity::beds::make;       needs PERI_CIV_PLACE and PERI_CIV_BEDS, the files civ::plant() reads.
// The soil is civ::bedSurface(), the same function the plants stand on. Surface properties only, no light.
// Inside a bed the body is a height over its plane; the stone rim is part of the same height, its outer faces are upright.
#include "civ-form.hpp"
#include "wall.hpp"
#include "civ-load.hpp"
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <string>
namespace civcity::beds {
enum Style {Slope,Square,Pit,Pocket,OnWall,Parapet,Barrel,Pipe,Box,Pot};      // Barrel: half a sawn barrel, Pipe: a piece of concrete pipe, both round and standing; Box: four boards, with rim 0 only soil (in a vessel of the house, or in a joint); Pot: terracotta
struct Trim {double wide,top;};                                    // width of the stone rim, its top over the plane of the bed
inline Trim trim(int style){switch(style){case Slope:return {.16,.05};case Square:return {.32,.08};case Pit:return {.14,.02};case Barrel:return {.028,.05};case Pipe:return {.045,.055};case Box:return {.022,.02};case Pot:return {.018,.03};default:return {.12,.05};}}   // .12 and .05: what hang() in civ-ground.hpp counts on
struct Chart {P east,up,north;bool ok=false;};
class Bed:public Form {
    peri::civ::WorldPatch w;P U,V,N;int style,n;double deep,high;
    struct Edge {double x,y,ax,ay,l,wide;int stones;};              // start, direction, length; wide 0 = no stone here
    Edge edge[8];double corner[8][2];P mean;double area=0;
    static constexpr double fine=.008,r=.012;                      // the shape is always this fine, near and far, so light and shadow meet the same body
    static double step(double x){return peri::civ::earthStep(x);}
    struct Spot {bool soil=false;int e=-1;double in=1e9,next=1e9,s=0,q=0;};   // in: to the nearest border, negative on the stone
    bool round=false;double R=0,taper=0;                            // round: the soil is a disc of radius R, the outside a cone
    static constexpr double hoop=.0035,broad=.019;double band[2]{};   // two iron hoops of the barrel: how far they stand out, half width, middle along N
    double outer(double z)const{return R+edge[0].wide+taper*z;}
    // Part of the ray inside a piece of the cone between two heights; side 0: entered through the mantle, -1 from above, -2 from below.
    bool cone(P o,P d,double low,double top_,double more,double& a,double& b,int& side)const{
        const auto cut=[&](double at,double way,int e){if(std::abs(way)<1e-12)return at<=0;const double t=-at/way;if(way<0){if(t>a){a=t;side=e;}}else b=std::min(b,t);return a<=b;};
        if(!cut(o.z-top_,d.z,-1)||!cut(low-o.z,-d.z,-2))return false;
        const double c0=outer(o.z)+more,c1=taper*d.z,A=d.x*d.x+d.y*d.y-c1*c1,B=o.x*d.x+o.y*d.y-c0*c1,C=o.x*o.x+o.y*o.y-c0*c0;
        if(A<1e-9){const P p=o+d*a;return std::hypot(p.x,p.y)<=outer(p.z)+more;}
        const double h=B*B-A*C;if(h<0)return false;const double s=std::sqrt(h),x=(-B-s)/A,y=(-B+s)/A;if(x>a){a=x;side=0;}b=std::min(b,y);return a<=b;
    }
    double leave(P o,P d)const{const double A=d.x*d.x+d.y*d.y,B=o.x*d.x+o.y*d.y,C=o.x*o.x+o.y*o.y-R*R,h=B*B-A*C;return A<1e-12||h<0?1e300:(-B+std::sqrt(h))/A;}   // out of the disc of soil
    Spot spot(double u,double v)const{
        if(round){Spot k;k.in=R-std::hypot(u,v);k.e=0;k.soil=k.in>=0;k.s=(std::atan2(v,u)+3.14159265)*R;k.q=-k.in;return k;}
        Spot k;for(int e=0;e<n;++e){const Edge& g=edge[e];const double d=g.ax*(v-g.y)-g.ay*(u-g.x);if(d<k.in){k.next=k.in;k.in=d;k.e=e;}else k.next=std::min(k.next,d);}
        k.soil=k.in>=0;const Edge& g=edge[k.e];k.s=(u-g.x)*g.ax+(v-g.y)*g.ay;k.q=-k.in;return k;
    }
    // Stones of uneven length along an edge: which one, and how far the nearest joint is.
    void stone(const Spot& k,int& i,double& joint)const{
        const Edge& g=edge[k.e];const auto line=[&](int j){return (j+.36*(civ::skin::rnd(j,k.e,unsigned(w.bed))-.5))*g.l/g.stones;};
        i=std::clamp(int(std::floor(k.s/g.l*g.stones)),0,g.stones-1);if(i>0&&k.s<line(i))--i;else if(i<g.stones-1&&k.s>=line(i+1))++i;
        joint=1e9;if(i>0)joint=std::min(joint,std::abs(k.s-line(i)));if(i<g.stones-1)joint=std::min(joint,std::abs(k.s-line(i+1)));
        if(round&&g.stones>1)joint=std::min({joint,k.s,g.l-k.s});
        joint=std::min(joint,(k.next-k.in)*.7071);                 // the mitre at a corner
    }
    double height(double u,double v,double pixel,const Spot& k)const{
        if(k.soil){double h,s;peri::civ::bedSurface(w,u,v,pixel,h,s);return h;}
        int i;double joint;stone(k,i,joint);const double d=std::clamp(std::min(k.q,edge[k.e].wide-k.q),0.,r);
        double h=high+.006*(civ::skin::rnd(i,k.e,unsigned(w.bed)+7)-.5)-(r-std::sqrt(std::max(0.,r*r-(r-d)*(r-d))));
        h-=.009*(1-step((joint-.003)/.007));
        return h+.004*civ::skin::grain(k.s,k.q,.16,5,pixel,unsigned(w.bed)+31);
    }
    double height(double u,double v,double pixel)const{return height(u,v,pixel,spot(u,v));}
    // Part of the ray inside the upright prism; edge -1: entered from above, -2: from below, else that side.
    bool prism(P o,P d,double& a,double& b,int& side)const{
        side=-1;if(round)return cone(o,d,-deep,top(),0,a,b,side);
        const auto cut=[&](double at,double way,int e){     // at + t*way <= 0
            if(std::abs(way)<1e-12)return at<=0;const double t=-at/way;if(way<0){if(t>a){a=t;side=e;}}else b=std::min(b,t);return a<=b;};
        if(!cut(o.z-top(),d.z,-1)||!cut(-deep-o.z,-d.z,-2))return false;
        for(int e=0;e<n;++e){const Edge& g=edge[e];if(!cut(-(g.ax*(o.y-g.y)-g.ay*(o.x-g.x))-g.wide,-(g.ax*d.y-g.ay*d.x),e))return false;}
        return a<=b;
    }
    double top()const{return std::max(high+.008,.105);}               // above the highest possible soil
    // Nothing of the body is higher than this here: found without any noise. .063 = all the heights in bedSurface() together.
    double cap(const Spot& k)const{return k.soil?-.035+.075*step(k.in/.7)+.063*(.25+.75*step(k.in/.25)):high+.006;}
    P radial(P q)const{const double x=q.dot(U),y=q.dot(V),l=std::max(1e-9,std::hypot(x,y));return U*(x/l)+V*(y/l);}
    P local(P q)const{return {q.dot(U),q.dot(V),q.dot(N)};}
    P world(P q)const{return U*q.x+V*q.y+N*q.z;}
    struct Meet {double t;int face;P p;};                           // face -1 top, -2 below, 0.. outer side, 100.. inner side of the rim
    bool march(P o,P d,double from,double far,double pixel,Meet& m)const{
        bool hooped=false;
        if(style==Barrel)for(int i=0;i<2;++i){                      // the hoops stand out by 3.5 mm
            double a=from,b=far;int side=-9;if(cone(o,d,band[i]-broad,band[i]+broad,hoop,a,b,side)&&side!=-9){const P p=o+d*a;if(side==0||std::hypot(p.x,p.y)>outer(p.z)){m={a,200+(side<0?-side:0),p};far=a;hooped=true;}}
        }
        double a=from,b=far;int side;if(!prism(o,d,a,b,side))return hooped;
        if(a>from&&side!=-1){
            const P p=o+d*a;if(side==-2||p.z<height(p.x,p.y,fine)){m={a,side,p};return true;}
        }
        double was=a;bool above=false;const double least=std::clamp(.5*pixel*a,.003,.12),flat=std::hypot(d.x,d.y),rate=1.3*flat-d.z;     // soil is nowhere steeper than 1.3
        for(int i=0;i<900;++i){
            const P p=o+d*a;const Spot k=spot(p.x,p.y);double gap=p.z-cap(k);if(gap<=0)gap=p.z-height(p.x,p.y,fine,k);
            if(gap<0&&above){
                double lo=was,hi=a;for(int k=0;k<14&&hi-lo>1e-5;++k){const double t=.5*(lo+hi);const P q=o+d*t;(q.z<height(q.x,q.y,fine)?hi:lo)=t;}
                const P p0=o+d*lo,p1=o+d*hi;const Spot x=spot(p0.x,p0.y),y=spot(p1.x,p1.y);
                m={lo,x.soil&&!y.soil?100+y.e:-1,p0};return true;
            }
            above|=gap>=0;if(a>=b)return hooped;was=a;double go=rate>.05?.8*gap/rate:1e9;
            if(k.soil){if(p.z<high+.01&&flat>1e-9)go=std::min(go,k.in/flat+.5*least);}else go=std::min(go,.45*gap);      // never past the stone in one step
            a=std::min(b,a+std::max(least,go));
        }
        return hooped;
    }
    // Light needs less than the eye. Sky rays, and every light ray from outside: border, stone rim and the plane of the soil, no noise.
    bool rough(P o,P d,double from,double far,Meet& m)const{
        double a=from,b=far;int side;if(!prism(o,d,a,b,side))return false;
        if(a>from&&side!=-1){const P p=o+d*a;const double z=side>=0&&edge[side].wide>0?high:0;if(side==-2||p.z<z){m={a,side,p};return true;}}
        const P p=o+d*a;const Spot k=spot(p.x,p.y);
        if(!k.soil&&p.z<=high){m={a,-1,p};return true;}
        double t=1e300;                                            // first the stone's top, then the inner face of the rim, then the soil
        if(d.z<0){const double s=(high-o.z)/d.z;if(s>=a&&s<=b){const P q=o+d*s;if(!spot(q.x,q.y).soil)t=s;}}
        if(t>=1e300&&(k.soil||d.z<0)){
            double leave=1e300;int e=-1;if(round){leave=this->leave(o,d);e=0;}else for(int i=0;i<n;++i){const Edge& g=edge[i];const double at=g.ax*(o.y-g.y)-g.ay*(o.x-g.x),way=g.ax*d.y-g.ay*d.x;if(way<0&&-at/way<leave){leave=-at/way;e=i;}}
            const double s=d.z<0?-o.z/d.z:1e300;
            if(s>=a&&s<=b&&s<=leave){const P q=o+d*s;if(spot(q.x,q.y).soil)t=s;}
            if(t>=1e300&&e>=0&&edge[e].wide>0&&leave>=a&&leave<=b&&o.z+d.z*leave<high){m={leave,100+e,o+d*leave};return true;}
        }
        if(t>=1e300)return false;m={t,-1,o+d*t};return true;
    }
    // Steepest line from o to the body in the direction of d, as height over way: one walk for all rays of a sun's disc. Lines under `low` do not count.
    double horizon(P o,double ex,double ey,double low)const{
        double m=low,s=.001,end=1e9;if(round){const double r=outer(high),B=o.x*ex+o.y*ey,h=B*B-(o.x*o.x+o.y*o.y-r*r);end=h>0?-B+std::sqrt(h):0;}else for(int e=0;e<n;++e){const Edge& g=edge[e];const double way=g.ax*ey-g.ay*ex;if(way<0)end=std::min(end,(g.ax*(o.y-g.y)-g.ay*(o.x-g.x)+g.wide)/-way);}
        for(int i=0;i<600;++i){
            if(s>=end||(o.z+m*s>top()&&m>=0))break;const double x=o.x+ex*s,y=o.y+ey*s;const Spot k=spot(x,y);
            double gap=o.z+m*s-cap(k);if(gap<=0){const double h=height(x,y,fine,k);gap=o.z+m*s-h;if(gap<0){m=(h-o.z)/s;gap=0;}}
            double go=m<1.25?.8*gap/(1.3-m):1e9;if(k.soil)go=std::min(go,k.in+.0015);else go=std::min(go,.45*gap);
            s+=std::max(.003,go);
        }
        return m;
    }
    bool shaded(P o,P d,double from,double far)const{
        Meet m;bool on=o.z<=top()&&o.z>=-deep;if(round)on=on&&std::hypot(o.x,o.y)<=outer(o.z);else for(int e=0;e<n&&on;++e){const Edge& g=edge[e];on=g.ax*(o.y-g.y)-g.ay*(o.x-g.x)>=-g.wide;}      // every side: beside a side without stone the nearest border is not the whole answer
        if(!on||far<20)return rough(o,d,from,far,m);
        {double a=from,b=far;int side;if(!prism(o,d,a,b,side))return false;}      // left the bed before the smallest distance: nothing met
        const double flat=std::hypot(d.x,d.y);if(flat<.03)return d.z<0;
        struct Last {const Bed* bed=nullptr;P o,d;double low=0,m=0;};static thread_local Last last[2];static thread_local int turn=0;const double rise=d.z/flat;
        for(const Last& q:last)if(q.bed==this&&q.o.x==o.x&&q.o.y==o.y&&q.o.z==o.z&&(q.d-d).size()<.02&&rise>=q.low)return rise<=q.m&&q.m>q.low;
        const double low=(d.z-.03*flat)/std::max(.001,flat+.03*d.z);Last& q=last[turn^=1];q={this,o,d,low,horizon(o,d.x/flat,d.y/flat,low)};return rise<=q.m&&q.m>q.low;
    }
    // Weathered oak in staves, its cut top paler and grey; b = height on the outside, or across on the top.
    P oak(double a,double b,const Spot& k,double px,double& rough,bool top_)const{
        using namespace civ::skin;int i;double joint;stone(k,i,joint);const unsigned id=unsigned(w.bed);const double tone=rnd(i,7,id+11)-.5,grey=std::clamp(.55+.5*tone+.8*(noise(a/.06,b/.16,id+17)-.5)*keep(.12,px),0.,1.);
        P c=mix(P{.155,.092,.048},P{.215,.198,.170},top_?.5+.5*grey:grey)*(1+.35*tone);
        c=c*(1+.45*(noise(a/.0035,b/(top_?.0035:.09),id+18)-.5)*keep(.007,px)+.35*(noise(a/.013,b/(top_?.013:.22),id+19)-.5)*keep(.026,px));
        c=mix(c,{.030,.022,.016},.85*civ::wall::part::cover(joint,.0022,px));rough=.86;
        if(!top_){const double wet=std::clamp((-b-deep+.42)/.12+.8*(noise(a/.05,b/.05,id+20)-.5),0.,1.);c=mix(c,{.050,.060,.026},.45*wet);}
        return c;
    }
    // Spun concrete: grey, pores, a rust run here and there, algae at the foot.
    P concrete(double a,double b,double px,double& rough)const{
        using namespace civ::skin;const unsigned id=unsigned(w.bed);P c=P{.315,.305,.285}*(1+.35*grain(a,b,.30,6,px,id+13)+.22*(noise(a/.004,b/.004,id+14)-.5)*keep(.008,px));
        const double pore=std::clamp((noise(a/.011,b/.011,id+21)-.80)*9,0.,1.)*keep(.022,px);c=c*(1-.6*pore);
        const double run=std::clamp((noise(a/.045,b/.6,id+22)-.70)*4,0.,1.)*keep(.09,px);c=mix(c,{.17,.085,.040},.5*run);
        const double green=std::clamp((-b-deep+.45)/.16+1.2*(noise(a/.07,b/.05,id+23)-.5),0.,1.);rough=.92;return mix(c,{.085,.105,.050},.55*green);
    }
    // Fired clay: warm red, turned rings, a bloom of lime where water dries, algae low down.
    P clay(double a,double b,double px,double& rough)const{
        using namespace civ::skin;const unsigned id=unsigned(w.bed);const double tone=rnd(3,5,id+11)-.5;P c=mix(P{.335,.128,.062},P{.400,.205,.118},std::clamp(.5+tone,0.,1.))*(1+.16*grain(a,b,.11,5,px,id+13)+.10*(noise(a/.4,b/.006,id+14)-.5)*keep(.012,px));
        const double lime=std::clamp((noise(a/.07,b/.05,id+21)-.52)*2.6+.35*(b+.5*deep)/std::max(.05,deep),0.,1.);c=mix(c,{.47,.42,.36},.45*lime);
        const double green=std::clamp((-b-.55*deep)/.12+1.1*(noise(a/.05,b/.04,id+23)-.5),0.,1.);rough=.90;return mix(c,{.080,.095,.042},.45*green);
    }
    P skin(double a,double b,const Spot& k,double px,double& rough,bool top_=false)const{return style==Barrel?oak(a,b,k,px,rough,top_):style==Box?oak(b,a,k,px,rough,true):style==Pot?clay(a,b,px,rough):style==Pipe?concrete(a,b,px,rough):granite(a,b,k,px,rough);}
    P granite(double a,double b,const Spot& k,double px,double& rough)const{
        using namespace civ::skin;int i;double joint;stone(k,i,joint);const unsigned id=unsigned(w.bed);
        const double tone=rnd(i,k.e,id+11)-.5,warm=rnd(k.e,i,id+12)-.5;P c=P{.225,.225,.215}*(1+.30*tone);c={c.x*(1+.10*warm),c.y,c.z*(1-.12*warm)};     // the gorge's grey stone, as wall.hpp has it
        c=c*(1+.5*grain(a,b,.22,6,px,id+13)+.6*(noise(a/.005,b/.005,id+14)-.5)*keep(.01,px)+.35*(noise(a/.05,b/.05,id+15)-.5)*keep(.1,px));
        const double g=civ::wall::part::cover(joint,.012,px),damp=noise(a/.09,b/.07,id+16)*keep(.18,px)+.5*(1-keep(.18,px));
        c=mix(c,{.075,.062,.043},.8*g);rough=.88;                  // earth in the joints
        const double green=std::clamp((1.1*std::exp(-joint/.03)+(k.q<.05?.55:0.)+damp-1.05)*1.5,0.,1.)*(.35+.65*w.water);return mix(c,{.070,.095,.034},.75*green);
    }
    P earth(double u,double v,const Spot& k,double px,double& rough)const{
        using namespace civ::skin;using peri::civ::earthNoise;const peri::civ::D3 at=w.origin+w.u*u+w.v*v;const uint64_t id=w.bed;
        const auto f=[&](double size,int s){const double q=keep(size,px);return q>0?q*earthNoise(at,size,id+uint64_t(s)):0.;};
        // The engine's own soil: humus, and the paler dry crust, in its roots of linear light (terrestrial.hpp, "Oxide, humus, pale").
        const double wet=.35+.65*(w.rain+w.water*(1-w.rain)),clump=f(.5,201)*.5+f(.12,202)*.35+f(.045,203)*.3,crumb=f(.014,204)*.35+f(.006,205)*.3;
        P c=mix(P{.164,.126,.071},P{.387,.273,.151},std::clamp(.42+.5*clump+.35*crumb,0.,1.));
        const double dry=std::clamp(.75-.65*wet+.55*f(.34,206)+.35*f(.08,207),0.,.8);c=mix(c,{.60,.45,.29},.6*dry);
        c={c.x*c.x,c.y*c.y,c.z*c.z};rough=.96-.10*wet*(1-dry);
        double h,soil;peri::civ::bedSurface(w,u,v,px,h,soil);c=mix(c,P{.24,.225,.20}*(1+.5*f(.05,208)),1-soil);         // stones washed free
        // No fallen leaves here: the engine lays real ones on the bed (layer 3 of civ-beds.hpp).
        const double shade=std::exp(-std::max(0.,k.in)/.11)*.95+.30*f(.21,209)+.22*f(.05,210),moss=step((shade-.42)*2.4)*(.30+.70*wet);
        c=mix(c,P{.070,.098,.030}*(1+.45*f(.012,211)+.3*f(.09,212)),.85*moss);return c;
    }
    void paint(const Meet& m,double px,FormHit& out)const{
        const Spot k=spot(m.p.x,m.p.y);double rough=.9;P flat,fine_;
        const auto away=[&](int e){const Edge& g=edge[e];return U*g.ay-V*g.ax;};
        if(round&&m.face>=0){
            const double l=std::max(1e-9,std::hypot(m.p.x,m.p.y)),x=m.p.x/l,y=m.p.y/l;const P out_=U*x+V*y,along=V*x-U*y;Spot q=k;q.q=edge[0].wide;q.in=-q.q;
            flat=m.face==201?N:m.face==202?N*-1.:m.face/100==1?out_*-1.:(out_-N*taper).unit();const double step_=std::max(.0015,.5*px);
            const double rib=style==Barrel&&m.face<200?.0015:.004;const auto bump=[&](double s,double c){return rib*civ::skin::grain(s,c,style==Barrel?.03:.10,4,px,unsigned(w.bed)+61);};
            fine_=(flat-along*((bump(q.s+step_,m.p.z)-bump(q.s-step_,m.p.z))/(2*step_))-N*((bump(q.s,m.p.z+step_)-bump(q.s,m.p.z-step_))/(2*step_))).unit();
            if(m.face>=200){const double rust=std::clamp(.7+.9*civ::skin::grain(q.s,m.p.z,.06,4,px,unsigned(w.bed)+71),0.,1.);out.colour=civ::skin::mix(P{.16,.155,.15},P{.150,.066,.030},rust);rough=.62+.3*rust;}
            else out.colour=skin(q.s,m.p.z,q,px,rough);
        }else if(m.face>=0){
            const int e=m.face%100;const Edge& g=edge[e];Spot q;q.e=e;q.s=(m.p.x-g.x)*g.ax+(m.p.y-g.y)*g.ay;q.q=m.face>=100?0.:g.wide;q.in=-q.q;
            for(int j=0;j<n;++j)if(j!=e){const Edge& t=edge[j];q.next=std::min(q.next,t.ax*(m.p.y-t.y)-t.ay*(m.p.x-t.x));}
            flat=away(e)*(m.face>=100?-1.:1.);const double z=m.p.z,x=std::max(.0015,.5*px);
            const auto bump=[&](double s,double c){return .006*civ::skin::grain(s,c,.12,4,px,unsigned(w.bed)+61);};
            const P along=U*g.ax+V*g.ay;fine_=(flat-along*((bump(q.s+x,z)-bump(q.s-x,z))/(2*x))-N*((bump(q.s,z+x)-bump(q.s,z-x))/(2*x))).unit();
            out.colour=g.wide>0?(style==Box?skin(q.s,z,q,px,rough):granite(q.s,z,q,px,rough)):P{.07,.045,.02};
        }else if(m.face==-2){flat=fine_=N*-1.;out.colour={.12,.10,.08};}
        else{
            flat=N;const double x=std::max(.0012,.5*px);const auto h=[&](double u,double v){const Spot s=spot(u,v);return s.soil==k.soil?height(u,v,px,s):height(m.p.x,m.p.y,px,k);};
            double a=(h(m.p.x+x,m.p.y)-h(m.p.x-x,m.p.y))/(2*x),b=(h(m.p.x,m.p.y+x)-h(m.p.x,m.p.y-x))/(2*x);const double lean=std::hypot(a,b);if(lean>1.4){a*=1.4/lean;b*=1.4/lean;}
            fine_=(N-U*a-V*b).unit();out.colour=k.soil?earth(m.p.x,m.p.y,k,px,rough):skin(k.s,k.q,k,px,rough,true);
        }
        for(double* c:{&out.colour.x,&out.colour.y,&out.colour.z})*c=std::clamp(*c,.004,.9);
        out.t=m.t;out.flat=flat;out.normal=fine_;out.glow={0,0,0};out.rough=rough;out.metal=0;out.soft=0;
    }
public:
    Bed(const peri::civ::WorldPatch& patch,int style_,double rim,const Chart& c,const P* known=nullptr):w(patch),style(style_),n(patch.count){
        const auto into=[&](peri::civ::D3 q){const P p{q.x,q.y,q.z};return P{p.dot(c.east),p.dot(c.up),p.dot(c.north)};};
        U=into(w.u);V=into(w.v);N=into(w.normal);const Trim t=trim(style);high=t.top;deep=style==Box?(rim>0?rim:.08):style==Pot?rim:std::max(.35,rim+.30);
        for(int e=0;e<n;++e){
            const double *p=w.outline[e],*q=w.outline[(e+1)%n],l=std::max(1e-6,std::hypot(q[0]-p[0],q[1]-p[1]));Edge& g=edge[e];
            g={p[0],p[1],(q[0]-p[0])/l,(q[1]-p[1])/l,l,style==Box&&rim<=0?0:t.wide,style==Box?1:std::max(1,int(std::lround(l/.55)))};
            if((w.seams>>e&1)||(style==Pocket&&e==0))g.wide=0;       // earth goes on, or the house wall stands here
            else if(style>=Pocket&&w.sides[e]>0)g.wide=std::min(g.wide,w.sides[e]);
        }
        if((round=style==Barrel||style==Pipe||style==Pot)){                                   // the outline is an eight sided figure inside the disc of soil
            for(int e=0;e<n;++e)R=std::max(R,std::hypot(w.outline[e][0],w.outline[e][1]));edge[0].l=6.2831853*R;edge[0].wide=t.wide;edge[0].stones=style==Barrel?std::max(8,int(std::lround(edge[0].l/.085))):1;
            taper=style==Barrel?.16:style==Pot?.22:0;band[0]=-.045;band[1]=-.75*rim;
        }
        lo={1e9,1e9,1e9};hi={-1e9,-1e9,-1e9};
        for(int e=0;e<n;++e){                                       // corners of the outer border
            const Edge &a=edge[(e+n-1)%n],&b=edge[e];const double ka=a.ay*a.x-a.ax*a.y+a.wide,kb=b.ay*b.x-b.ax*b.y+b.wide,q=a.ay*-b.ax+a.ax*b.ay;
            const double x=std::abs(q)<1e-9?b.x+b.ay*b.wide:(ka*-b.ax+a.ax*kb)/q,y=std::abs(q)<1e-9?b.y-b.ax*b.wide:(a.ay*kb-b.ay*ka)/q;corner[e][0]=x;corner[e][1]=y;
            for(double z:{-deep,top()}){const P p=world({x,y,z});lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};}
        }
        if(round){lo={1e9,1e9,1e9};hi=lo*-1.;const double r=outer(top())+hoop;for(double x:{-r,r})for(double y:{-r,r})for(double z:{-deep,top()}){const P p=world({x,y,z});lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};}}
        lo=lo-P{1e-4,1e-4,1e-4};hi=hi+P{1e-4,1e-4,1e-4};
        for(int e=0;e<n;++e){const double *p=corner[e],*q=corner[(e+1)%n];area+=.5*(p[0]*q[1]-p[1]*q[0]);}
        if(known)mean=*known;else blend();
    }
    const P& tone()const{return mean;}
    void blend(){                                                  // the mean colour: made with the bed, never during a picture
        double x0=1e9,x1=-1e9,y0=1e9,y1=-1e9;for(int e=0;e<n;++e){const double* p=corner[e];x0=std::min(x0,p[0]);x1=std::max(x1,p[0]);y0=std::min(y0,p[1]);y1=std::max(y1,p[1]);}
        int many=0;for(int j=0;j<10;++j)for(int i=0;i<10;++i){const double u=x0+(x1-x0)*(i+.5)/10,v=y0+(y1-y0)*(j+.5)/10;const Spot k=spot(u,v);if(!k.soil&&k.q>edge[k.e].wide)continue;double q;mean=mean+(k.soil?earth(u,v,k,.05,q):skin(k.s,k.q,k,.05,q,true));++many;}
        mean=mean*(1./std::max(1,many));
    }
    static constexpr double dull=.1;                               // pixels wider than this per metre: a ray for the sky's light, not for the eye
    bool trace(P o,P d,double from,double far,double pixel,FormHit& out)const override{
        Meet m;if(pixel>dull){
            if(!rough(local(o),local(d),from,far,m))return false;
            const Edge& g=edge[std::max(0,m.face)%100];out.t=m.t;out.flat=out.normal=round&&m.face>=0?radial(o+d*m.t)*(m.face>=100?-1.:1.):m.face>=100?world({-g.ay,g.ax,0}):m.face>=0?world({g.ay,-g.ax,0}):m.face==-2?N*-1.:N;
            out.colour=mean;out.glow={0,0,0};out.rough=.92;out.metal=0;out.soft=0;return true;
        }
        if(!march(local(o),local(d),from,far,pixel,m))return false;
        const P f=round&&m.face>=0?radial(o+d*m.t):m.face>=0?world({edge[m.face%100].ay,-edge[m.face%100].ax,0}):N;paint(m,std::max(.0004,m.t*pixel/std::max(.15,std::abs(f.dot(d)))),out);return true;
    }
    bool blocks(P o,P d,double from,double far,double)const override{return shaded(local(o),local(d),from,far);}
    bool exact(P o,P d,double from,double far)const{Meet m;return march(local(o),local(d),from,far,0,m);}      // for tests: the full walk
    bool average(P d,FormHit& out,double& share)const override{
        const P q=local(d);double seen=std::abs(q.z)*area;
        for(int e=0;e<n;++e){const double *a=corner[e],*b=corner[(e+1)%n];const double x=b[0]-a[0],y=b[1]-a[1];seen+=std::max(0.,-(q.x*y-q.y*x))*(deep+high);}
        const P s=hi-lo;const double box=std::abs(d.x)*s.y*s.z+std::abs(d.y)*s.x*s.z+std::abs(d.z)*s.x*s.y;
        out.colour=mean;out.flat=out.normal=N;out.glow={0,0,0};out.rough=.92;out.metal=0;share=std::min(1.,seen/std::max(1e-9,box));return true;
    }
    // For tests: the height of the drawn body at a place on the bed, and the axes.
    double rise(double u,double v)const{return height(u,v,fine);}
    void axes(P& u,P& v,P& nn)const{u=U;v=V;nn=N;}
    const peri::civ::WorldPatch& patch()const{return w;}
};
[[noreturn]] inline void stop(const std::string& why){std::fprintf(stderr,"PERI_CIV beds: %s\n",why.c_str());std::exit(9);}
struct Plan {
    peri::civ::Growth all;Chart chart;
    Plan(){
        const char *place=std::getenv("PERI_CIV_PLACE"),*list=std::getenv("PERI_CIV_BEDS");if(!place||!list)stop("PERI_CIV_PLACE or PERI_CIV_BEDS is not set");
        std::string why;if(!peri::civ::fill(&all,place,list,nullptr,why))stop(why);
        std::FILE* f=std::fopen(place,"r");char line[1024];double v[9];
        while(f&&!chart.ok&&std::fgets(line,sizeof line,f))if(std::sscanf(line,"axes %lf %lf %lf %lf %lf %lf %lf %lf %lf",v,v+1,v+2,v+3,v+4,v+5,v+6,v+7,v+8)==9)chart={{v[0],v[1],v[2]},{v[3],v[4],v[5]},{v[6],v[7],v[8]},true};
        if(f)std::fclose(f);if(!chart.ok)stop(std::string("no axes in ")+place);
    }
};
inline std::shared_ptr<const Form> make(unsigned seed,double){
    static const Plan plan;static std::mutex one;static std::map<unsigned,std::shared_ptr<const Form>> made;
    std::lock_guard<std::mutex> hold(one);auto& f=made[seed];const size_t i=seed%1000;const int style=int(seed/1000%10);
    if(!f){if(i>=plan.all.beds.size())stop("no bed or no style for seed "+std::to_string(seed));f=std::make_shared<Bed>(plan.all.beds[i].w,style,seed/10000*.01,plan.chart);}
    return f;
}
}
