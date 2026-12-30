#pragma once
#include "../structure/nature-on.hpp"
// The gorge city's great works (the plan's "clusters"): eight ways of carrying a town in the air.
// Which way a work gets follows from its own record: form, height, what it serves. Never from its number or its neighbours in a list.
// Built only from the plan's numbers (works.txt), inside the plan's boxes and on the plan's piers.
// The skeletons are new; the houses in them are the frozen house kit's (ready-4b), as copies.
// STATE: OUTLINES. Decks, houses and main members are real parts; joints, fittings and undersides come later.
#include "../structure/house_at.hpp"
#include "roof-rest.hpp"
#include <array>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
namespace civ {
namespace ladder1 {                                          // frozen-ladder-1 word for word, only in a namespace of its own; LADDER alone is taken from it

struct Bay {double x,z,hx,hz,lo[2],hi[2];double x0()const{return x-hx;}double x1()const{return x+hx;}double z0()const{return z-hz;}double z1()const{return z+hz;}};
struct Pier {double x,z,half,foot;};
enum Way {Ladder,Fins,Hung,Vaults,Truss,Stems,Ribs,Stack};
struct Plan {double cx=0,under=0,cz=0,yaw=0,vx=1,vz=0,water=0;std::string form,serves;       // vx, vz: direction to the nearest boats, in the work's frame: the view and the trade
    double tall()const{double t=0;for(const auto& b:box)t=std::max(t,std::max(b.hi[0],b.hi[1]));return t;}
    // The cause of the construction. Masonry carries wide halls up to about 150 m; higher ones are steel where goods are hoisted, or gardens; slender ones are the rope and lift people's; boat builders sit at the crossing.
    Way way()const{const double h=tall();if(form=="gate")return Fins;if(form.find("slender")==0)return h>400?Ladder:Hung;if(form.find("broad")==0)return h<150?Vaults:h<185?Stems:Truss;if(form=="long_slab")return serves=="crossing"?Ribs:Truss;return serves=="crossing"?Ribs:Stack;}
    uint64_t dice()const{uint64_t k=1469598103934665603ull;const auto add=[&](uint64_t v){k=(k^v)*1099511628211ull;};add(uint64_t(std::llround(cx*10)));add(uint64_t(std::llround(cz*10)));for(char c:form)add(uint64_t(c));return k;}
    std::vector<Bay> box;std::vector<Pier> pier;
    double top()const{double t=0;for(const auto& b:box)t=std::max(t,std::max(b.hi[0],b.hi[1]));return t;}double low()const{double t=0;for(const auto& p:pier)t=std::min(t,p.foot);return t;}
    double reach()const{double r=0;for(const auto& b:box)r=std::max(r,std::abs(b.x)+b.hx);return r;}double across()const{double r=0;for(const auto& b:box)r=std::max(r,std::abs(b.z)+b.hz);return r;}
    double ground(double x,double z)const{double s=0,w=0;for(const auto& p:pier){const double k=1/(20+(x-p.x)*(x-p.x)+(z-p.z)*(z-p.z));s+=k*k*p.foot;w+=k*k;}return s/w;}};      // between the piers: weighted mean of their feet, for drawings only
inline std::vector<Plan> plans(const char* file){
    std::ifstream f(file);if(!f)throw std::runtime_error("no works.txt");std::vector<Plan> all;std::string line;
    while(std::getline(f,line)){std::istringstream s(line);std::string k;s>>k;if(k=="work"){Plan p;int a,b;s>>p.cx>>p.under>>p.cz>>p.yaw>>a>>b>>p.form>>p.serves>>p.vx>>p.vz>>p.water;all.push_back(p);}
        else if(k=="box"){Bay b;s>>b.x>>b.z>>b.hx>>b.hz>>b.lo[0]>>b.lo[1]>>b.hi[0]>>b.hi[1];all.back().box.push_back(b);}
        else if(k=="pier"){Pier p;s>>p.x>>p.z>>p.half>>p.foot;all.back().pier.push_back(p);}}
    return all;
}
struct Clusters {
    inline static std::array<std::vector<double>,8> homeY;          // floor of every home, per work: storeys.cpp counts them before every picture
    inline static std::array<std::vector<std::array<double,3>>,8> homeAt;      // where they stand, in the work's own frame: windcheck.cpp
    HouseKit& kit;int houses=0,decks=0,left=0;bool sure=false;const Plan* now=nullptr;int green[3];
    explicit Clusters(HouseKit& k):kit(k){                          // STAND-IN plants, for the outlines only: real ones come from nature's system through the beds
        Forest::bare=false;for(int v=0;v<3;++v){Build b;Dice d(900+v);if(v<2){b.rod({0,-.5,0},{0,3.4,0},.16,Bark);for(int i=0;i<14;++i)b.put(Oval,{d.of(-1.7,1.7),d.of(2.6,6),d.of(-1.7,1.7)},{d.of(.5,1.1),d.of(.35,.7),d.of(.5,1.1)},Leaf);}else for(int i=0;i<26;++i){const double x=-2.2+4.4*(i+d.of(0,1))/26,l=5.6*d.of(.25,1)*d.of(.5,1),z=d.of(-.22,.02);b.tube({x,.25,.1},{x+d.of(-.1,.1),.3,z-.25},{x,-l,z-.12},.012,Bark);for(double y=.1;y>-l;y-=.30){Solid& q=b.put(Oval,{x+d.of(-.13,.13),y,z-.16+d.of(-.1,.08)},{d.of(.09,.17),d.of(.10,.2),.035},Leaf,d.of(-1.1,1.1));(void)q;}}green[v]=kit.lib.f.add(b.take());}Forest::bare=true;if(civ::nature::on())kit.lib.f.none.insert(kit.lib.f.none.end(),green,green+3);}
    // Share of the houses that people still keep up here, 0 to 1. The store lost its trade when freight craft came: its half away from the water is left. The boat yard never got ships past the rapids: its far third is left.
    double kept(double x,double y,double z)const{const Plan& p=*now;const double R=p.reach(),side=x/R*(p.vx<0?-1:1);if(p.way()==Vaults)return side<-.12&&y<p.tall()*.8?.16:.9;if(p.way()==Ribs)return side<-.38?.12:.95;(void)z;return 1;}
    // Houses stand where they pay: more on the side to the water, fewer at its back.
    double pays(double nx,double nz)const{return .72+.28*(nx*now->vx+nz*now->vz);}
    struct Gap {double a,b;};
    // One house of the kit on a deck. Front looks to -z (spin 0), +z (pi), -x (pi/2), +x (-pi/2).
    void house(Build& b,Dice& d,double x,double y,double z,double spin,double wide,double deep,double high,int epoch){
        const unsigned dice_=unsigned(d.next()>>33);(void)dice_;if(!sure&&!d.odds(pays(-std::sin(spin),-std::cos(spin))))return;
        if(!d.odds(kept(x,y,z))){++left;for(int i=0;i<2;++i){const double g=d.of(.6,1.25);b.place(green[int(d.of(0,1.99))],{x+d.of(-.35,.35)*wide,y,z+d.of(-.3,.3)*deep},d.of(0,6),g,g,g,unsigned(d.next()));}if(d.odds(.7))b.place(green[2],{x-std::sin(spin)*(deep/2+2.4),y,z-std::cos(spin)*(deep/2+2.4)},spin,wide/5,d.of(.7,1.6),1,unsigned(d.next()));return;}
        // The house's true place in the plan chooses its stone; its seed comes from that place, not from an order.
        const Plan& p=*now;const double c=std::cos(p.yaw),s=std::sin(p.yaw);Lot l;l.plan=true;l.at={p.cx+c*x+s*z,p.under+y,-p.cz+c*z-s*x};l.spin=p.yaw+spin;l.wide=wide;l.deep=deep;l.low=l.at.y-.2;l.high=high;l.epoch=epoch;
        uint64_t k=p.dice();for(double q:{x,y,z})k=(k^uint64_t(std::llround(q*100)+(1<<20)))*0x9e3779b97f4a7c15ull,k^=k>>29;l.seed=unsigned(k>>32)|1u;for(double& g:l.ground)g=l.low;for(const Copy& q:kit.at(l,{x,y,z},spin))b.copies.push_back(q);++houses;homeY[p.way()].push_back(y);homeAt[p.way()].push_back({x,y,z});
    }
    // One public deck: slab, edge, railing, houses round it with their doors to the outside, a yard in the middle. Where a gap is, one sees the sky through it.
    void deck(Build& b,Dice& d,double x0,double x1,double y,double z0,double z1,double clear,int mat,const std::vector<Gap>& gaps,double full,int epoch,bool ends=true){
        if(x1-x0<8||z1-z0<8)return;++decks;b.box(x0,x1,y-.5,y,z0,z1,Pave);b.box(x0,x1,y-1.5,y-.5,z0+.3,z0+1.2,mat);b.box(x0,x1,y-1.5,y-.5,z1-1.2,z1-.3,mat);
        under(b,x0,x1,y,z0,z1);kit.kit.edge(b,x0+1,x1-1,y-.6,z0+.28,0);kit.kit.edge(b,x0+1,x1-1,y-.6,z1-.28,M_PI);
        for(double z:{z0+.12,z1-.12})for(double x=x0;x<x1-.5;x+=6){const double w=std::min(6.,x1-x);b.place(kit.lib.rail,{x,y,z},0,w/6,1,1);}
        for(double x:{x0+.12,x1-.12})for(double z=z0;z<z1-.5;z+=6){const double w=std::min(6.,z1-z);b.place(kit.lib.rail,{x,y,z+w},M_PI/2,w/6,1,1);}
        if(clear<3.4)return;const double walk=2.6,D=std::min(12.,(z1-z0-2*walk-(z1-z0>34?6:0))/(z1-z0>26?2:1));if(D<5)return;
        const auto row=[&](double a,double e,double fixed,int side){                 // side 0: z0, 1: z1, 2: x0, 3: x1
            for(double t=a;t<e-4.6;){double w=std::min(d.of(5,15),e-t);if(e-t-w<4.6)w=e-t;w=std::min(w,20.);const double m=t+w/2;t+=w;if(side<2){bool open=false;for(const Gap& g:gaps)open|=m>g.a&&m<g.b;if(open)continue;}if(!d.odds(full))continue;
                const double most=std::max(3.2,clear-.9),high=std::min(most,3.3*(1+int(d.of(0,3.6)))),deep=std::min(D,d.of(8,12.5));
                if(side<2)house(b,d,m,y,side?fixed-walk-deep/2:fixed+walk+deep/2,side?M_PI:0,w-.1,deep,high,epoch);else house(b,d,side==3?fixed-walk-deep/2:fixed+walk+deep/2,y,m,side==3?-M_PI/2:M_PI/2,w-.1,deep,high,epoch);}
        };
        const size_t before_=b.copies.size();const int had_=houses;const size_t many_=homeY[now->way()].size();
        row(x0+1,x1-1,z0,0);if(z1-z0>26)row(x0+1,x1-1,z1,1);if(ends&&z1-z0>2*(D+walk)+12){row(z0+walk+D+1,z1-walk-D-1,x0,2);row(z0+walk+D+1,z1-walk-D-1,x1,3);}
        if(slotLive&&slotHomes()){                                  // the dice above have been thrown as always, so the rest of FINS stays the same
            b.copies.erase(b.copies.begin()+long(before_),b.copies.end());
            houses=had_;
            homeY[now->way()].resize(many_);
            homeAt[now->way()].resize(many_);
            slotFill(b,x0,x1,y,z0,z1,clear);
        }
        for(const Gap& g:gaps)if(g.b-g.a>5){const double a=std::max(g.a+1,x0+1),e=std::min(g.b-1,x1-1);if(e-a>3){b.box(a,e,y,y+.7,z0+walk,z0+walk+3,Ashlar);b.bed(a+.2,e-.2,y+.71,z0+walk+.2,z0+walk+2.8,1.1,clear,.5,.7,true);}}
    }
    // Several decks above each other: one quarter. Its edge moves in and out from floor to floor, and one or two gaps go right through.
    void quarter(Build& b,Dice& d,double x0,double x1,double y0,double y1,double z0,double z1,int mat,double full,int epoch,double ragged=5){
        std::vector<Gap> gaps;const double w=x1-x0;if(w>30){const int n=1+int(w/70);for(int i=0;i<n;++i){const double c=x0+w*(i+d.of(.2,.8))/n,h=d.of(4,9);gaps.push_back({c-h,c+h});}}
        double y=y0;while(y1-y>4.5){double h=d.of(8.5,15.5);if(y1-y-h<5)h=y1-y;const double a=d.of(0,ragged),e=d.of(0,ragged),f=d.of(0,ragged*.7),g=d.of(0,ragged*.7);deck(b,d,x0+a,x1-e,y,z0+f,z1-g,h-1.6,mat,gaps,full,epoch);y+=h;}
    }
    // What stands on roofs: tanks on legs, a hut for the lift, masts.
    void roofs(Build& b,Dice& d,double x0,double x1,double y,double z0,double z1,int n){
        for(int i=0;i<n;++i){const double x=d.of(x0+3,x1-3),z=d.of(z0+3,z1-3),r=d.of(1.2,2.4),l=d.of(2,4);if(d.odds(.6)){for(int s:{-1,1})for(int e:{-1,1})b.rod({x+s*r*.6,y,z+e*r*.6},{x+s*r*.6,y+l,z+e*r*.6},.12,Dark);b.drum(x,z,y+l,y+l+r*2,r,r,Timber);}else b.rod({x,y,z},{x,y+d.of(8,18),z},.14,Dark);}
    }
    void bar(Build& b,P a,P e,double r,int m){b.rod(a,e,r,m);}
    void post(Build& b,double x,double z,double y0,double y1,double h0,double h1,int m){b.loft(y0,y1,{x,z,h0,h0,h0*.25},{x,z,h1,h1,h1*.25},m);}
    // From every pier of the plan to the nearest points where the skeleton stands: the load path. Points: x, z at height y.
    void spread(Build& b,const Plan& p,const std::vector<P>& node,int m,double thick,int most=2){
        std::vector<char> fed(node.size(),0);const auto join=[&](const Pier& q,const P& n){const double lean=std::hypot(n.x-q.x,n.z-q.z);const double R=q.half*.80,H=n.y+1;const auto at=[&](double t,double k){return Sec{q.x+(n.x-q.x)*t,q.z+(n.z-q.z)*t,(R+(thick-R)*std::pow(t,.6))*k,(R+(thick-R)*std::pow(t,.6))*k,thick*.3};};
            if(m==Timber||m==Rust)for(int i=0;i<4;++i)b.loft(-1+H*i/4.,-1+H*(i+1)/4.,at(i/4.,1),at((i+1)/4.,1),m);else{      // masonry: a core, and courses of 1.6 m with open joints, none quite like the next
                for(int i=0;i<4;++i)b.loft(-1+H*i/4.,-1+H*(i+1)/4.,at(i/4.,.965),at((i+1)/4.,.965),m);const int n=std::max(4,int(H/1.6));for(int i=0;i<n;++i){const double k=1+.018*((i*7)%5-2)/2.;b.loft(-1+H*(i+.02)/n,-1+H*(i+.98)/n,at((i+.02)/n,k),at((i+.98)/n,k),m);}}
            const int trim=m==Granite?Pale:m==Ashlar||m==Lime?Granite:m==Timber?Rust:Cast;for(double t:{.06,.36,.68}){const double g=.045;b.loft(-1+H*t,-1+H*(t+g),at(t,1.12),at(t+g,1.12),trim);}
            const double ux=lean>.1?(n.z-q.z)/lean:1,uz=lean>.1?-(n.x-q.x)/lean:0;for(int s:{-1,1})for(int i=0;i<3;++i){const auto side=[&](double t){Sec c=at(t,1);const double o=c.hx*.98*s;return Sec{c.x+ux*o,c.z+uz*o,.42,.42,.08};};b.loft(-1+H*i/3.,-1+H*(i+1)/3.,side(i/3.),side((i+1)/3.),trim);}};
        for(const auto& q:p.pier){std::vector<std::pair<double,size_t>> s;for(size_t i=0;i<node.size();++i)s.push_back({std::hypot(node[i].x-q.x,node[i].z-q.z),i});std::sort(s.begin(),s.end());for(int k=0;k<most&&k<int(s.size());++k)if(!k||s[size_t(k)].first<1.1*node[s[size_t(k)].second].y+8)join(q,node[s[size_t(k)].second]),fed[s[size_t(k)].second]=1;}
        for(size_t i=0;i<node.size();++i)if(!fed[i]){const Pier* best=&p.pier[0];for(const auto& q:p.pier)if(std::hypot(q.x-node[i].x,q.z-node[i].z)<std::hypot(best->x-node[i].x,best->z-node[i].z))best=&q;join(*best,node[i]);}
    }
    void piers(Build& b,const Plan& p,int m){for(const auto& q:p.pier){const char* old=std::getenv("PERI_CLUSTERS_VAULTS");if((p.way()==Vaults&&!(old&&*old=='1'))||p.way()==Fins||p.way()==Ribs||p.way()==Stems||p.way()==Ladder||p.way()==Truss)continue;if(p.way()!=Ladder&&p.way()!=Stack)b.loft(q.foot-3,0,{q.x,q.z,q.half,q.half,q.half*.25},{q.x,q.z,q.half*.8,q.half*.8,q.half*.2},m);b.box(q.x-q.half*1.15,q.x+q.half*1.15,q.foot-3,q.foot+1.4,q.z-q.half*1.15,q.z+q.half*1.15,Ashlar);}}

    // 1. LADDER: open pylons, arched ribs, streets in the belts, quarters round courts.
#include "l1-ladder.inc"
#include "l1-ladder2.inc"
#include "l1-ladder3.inc"
#include "l1-districts.inc"
#include "l1-bridge.inc"
    // 2. FINS: the gate.
#include "l1-fins.inc"
#if 0       // first outline of FINS, replaced by fins.inc
    void fins(Build& b,Dice& d,const Bay& f,int n,double rise0){
        const double H=f.hi[0],T=3.1,pitch=(2*f.hx-2*T)/(n-1);std::vector<double> top;for(int i=0;i<n;++i)top.push_back(H*(i==n/2?1:d.of(.80,.985)));
        for(int i=0;i<n;++i){const double x=f.x0()+T+pitch*i;double y=30;const double grow=d.of(0,14);
            for(int j=0;y<top[size_t(i)]-14;++j){double h=std::max(38.,(104-9*j+grow)*(j==0?1.05:1));if(top[size_t(i)]-y-h<30)h=top[size_t(i)]-y;const bool two=j<3;const int m=two?2:1;const double w=2*f.hz/m;for(int k=0;k<m;++k){const double z=f.z0()+w*(k+.5),leg=w*(.13+.012*j),r=w/2-leg,up=std::min(h*.52,r*1.75),line=y+h-up-7;
                    if(line<y+3){b.box(x-T,x+T,y,y+h,z-w/2,z+w/2,Concrete);continue;}for(int s:{-1,1})b.box(x-T,x+T,y,line,s<0?z-w/2:z+r,s<0?z-r:z+w/2,Concrete);b.arch(x,z,line,y+h,w/2,T,r,up,Kit::Rise,Concrete,M_PI/2);}
                b.box(x-T-.5,x+T+.5,y+h-1.4,y+h,f.z0(),f.z1(),Cast);y+=h;}
        }
        for(int i=0;i+1<n;++i){const double a=f.x0()+2*T+pitch*i+.2,e=f.x0()+pitch*(i+1)-.2,top_=std::min(top[size_t(i)],top[size_t(i)+1]);double y=30+d.of(0,20);while(y<top_-24){const double h=std::min(top_-y-6,d.of(34,92));quarter(b,d,a,e,y,y+h,f.z0()+d.of(1,9),f.z1()-d.of(1,9),Cast,.88,1+i%3,0);y+=h+d.of(13,44)*(y>H*.5?1.4:1);}
            roofs(b,d,a+1,e-1,std::min(y,top_-24),f.z0()+20,f.z1()-20,1);}
        (void)rise0;
    }
    void w_gate(Build& b,Dice& d,const Plan& p){
        const Bay &l=p.box[0],&r=p.box[1];std::vector<P> node;for(const Bay* f:{&l,&r}){const double pitch=(2*f->hx-6.2)/4;for(int i=0;i<5;++i)for(double z:{f->z0()+f->hz*.13,f->z,f->z1()-f->hz*.13})node.push_back({f->x0()+3.1+pitch*i,30,z});}spread(b,p,node,Concrete,3.4,3);
        fins(b,d,l,5,0);fins(b,d,r,5,0);
        // The bridge town between the legs: two deep arches carry it, light falls down between them.
        double x0=1e9,x1=-1e9,z0=0,z1=0,lo=1e9,mid=-1e9,hi=0;for(size_t i=2;i<p.box.size();++i){const Bay& q=p.box[i];x0=std::min(x0,q.x0());x1=std::max(x1,q.x1());z0=q.z0();z1=q.z1();lo=std::min({lo,q.lo[0],q.lo[1]});mid=std::max({mid,q.lo[0],q.lo[1]});hi=q.hi[0];}
        const double c=(x0+x1)/2,half=(x1-x0)/2,T=4.4;for(double z:{z0+T,(z0+z1)/2,z1-T}){b.arch(c,z,lo,mid+16,half,T,half-.4,mid+4-lo,Kit::Rise,Concrete);for(int i=0;i<3;++i){const double w=half*2/3,x=x0+w*(i+.5),y=mid+16,h=(hi-y)*.5;b.box(x-w/2,x-w/2+2.6,y,y+h*.6,z-T,z+T,Concrete);b.box(x+w/2-2.6,x+w/2,y,y+h*.6,z-T,z+T,Concrete);b.arch(x,z,y+h*.6,y+h,w/2,T,w/2-2.6,h*.33,Kit::Round,Concrete);}}
        const double y=mid+16,h=(hi-y)*.5;quarter(b,d,x0,x1,y,y+h-9,z0+2*T+1,(z0+z1)/2-T-1,Cast,.9,2,0);quarter(b,d,x0,x1,y,y+h-9,(z0+z1)/2+T+1,z1-2*T-1,Cast,.9,2,0);b.box(x0,x1,y+h-1.6,y+h,z0,z1,Cast);quarter(b,d,x0+1,x1-1,y+h,hi-8,z0+1,z1-1,Cast,.85,4,5);roofs(b,d,x0+4,x1-4,hi-8,z0+6,z1-6,6);
    }
#endif
    // 3. HUNG: two masts per blade, arms at their heads, everything else hangs on ropes and ends below in points.
    void w_hung(Build& b,Dice& d,const Plan& p){
        const Bay& f=p.box[0];std::vector<P> node;for(int k:{1,2}){const Bay& t=p.box[size_t(k)];for(int s:{-1,1})node.push_back({t.x+s*t.hx*.42,46,t.z});}spread(b,p,node,Concrete,3.6,2);
        for(int k:{1,2}){const Bay& t=p.box[size_t(k)];const double H=t.hi[0];for(int s:{-1,1}){const double x=t.x+s*t.hx*.42;post(b,x,t.z,44,H-9,3.6,2.1,Concrete);for(double u=60;u<H-14;u+=11)b.box(x-3.9,x+3.9,u,u+.5,t.z-3.9,t.z+3.9,Cast);}
            const std::vector<double> head={H-3,H-3-(H-60)*.46};for(double y:head){for(double z:{t.z0()+1.4,t.z1()-1.4})b.box(t.x0(),t.x1(),y-3,y,z-1,z+1,SheetSlate);for(int s:{-1,1}){const double x=t.x+s*t.hx*.42;b.box(x-1,x+1,y-3,y,t.z0(),t.z1(),SheetSlate);for(double z:{t.z0()+1.4,t.z1()-1.4}){bar(b,{x,y-20,t.z},{t.x+s*(t.hx-1.2),y-2,z},.75,SheetSlate);bar(b,{x,y-20,t.z},{t.x+s*2.,y-2,z},.75,SheetSlate);}}}
            for(size_t j=0;j<head.size();++j){const double from=head[j]-7,to=j?52.:head[1]+13;for(int s:{-1,0,1}){                    // three gondola towns per arm, unequal in length
                    const double w=t.hx*2/3,x=t.x+s*w,end=from-(from-to)*(s==0?d.of(.45,.7):d.of(.72,1.));quarter(b,d,x-w/2+1.2,x+w/2-1.2,end,from-9,t.z0()+.8,t.z1()-.8,Dark,.92,4,1.4);
                    for(int a:{-1,1})for(int e:{-1,1}){const double X=x+a*(w/2-1.4),Z=t.z+e*(t.hz-1.4);bar(b,{X,from+4,Z},{X,end-1,Z},.16,Dark);bar(b,{X,end-1,Z},{x,end-12,t.z},.16,Dark);}b.put(Oval,{x,end-12.5,t.z},{1.3,2.1,1.3},Bronze);}}}
        // The foot of the work: a ring of decks round the masts, hung from the lower arms, narrower below.
        for(int i=0;i<4;++i){const double q=1-.17*(3-i),y=f.hi[0]-52+13.*i;if(y>30)deck(b,d,f.x-f.hx*q,f.x+f.hx*q,y,f.z-f.hz*q,f.z+f.hz*q,11,Dark,{{f.x-7,f.x+7}},.7,2,false);}for(int s:{-1,1})for(int e:{-1,1})bar(b,{f.x+s*f.hx*.97,f.hi[0]-13,f.z+e*f.hz*.97},{f.x+s*f.hx*.42,f.hi[0]+30,f.z+e*12.},.3,Dark);
        const Bay& k=p.box[3];b.box(k.x0(),k.x1(),k.lo[0],k.lo[0]+1,p.box[1].z<p.box[2].z?p.box[1].z1():p.box[2].z1(),p.box[1].z<p.box[2].z?p.box[2].z0():p.box[1].z0(),Pave);
    }
    // 4. VAULTS: brick and stone, arch on arch; the hall in the middle is one arch, the roofs are a hill town.
    void vaults(Build& b,Dice& d,const Bay& f,double y0,double y1,double cell,double open,int m){
        const int nx=std::max(1,int(std::lround(2*f.hx/cell))),nz=std::max(1,int(std::lround(2*f.hz/cell)));const double w=2*f.hx/nx,q=2*f.hz/nz,h=y1-y0,rise=std::min({w*.42,q*.42,h*.62}),line=y1-rise-2.6;
        for(int i=0;i<nx;++i)for(int k=0;k<nz;++k){const double x=f.x0()+w*(i+.5),z=f.z0()+q*(k+.5),px=w*.13,pz=q*.13;b.groin(x,z,line,y1,w/2,q/2,w/2-px,rise,q/2-pz,rise,m);for(int s:{-1,1})for(int e:{-1,1})b.box(x+s*(w/2-px/2)-px/2,x+s*(w/2-px/2)+px/2,y0,line,z+e*(q/2-pz/2)-pz/2,z+e*(q/2-pz/2)+pz/2,m);
            const bool rim=i==0||k==0||i+1==nx||k+1==nz;if(rim&&line-y0>7&&!d.odds(open)){const double a=x-w/2+px+.4,e=x+w/2-px-.4;if(k==0||k+1==nz)house(b,d,(a+e)/2,y0,k==0?z-q/2+7.5:z+q/2-7.5,k==0?0:M_PI,std::min(20.,e-a),10,std::min(line-y0+rise*.4,d.of(7,17)),1);}}
        b.box(f.x0(),f.x1(),y1-.4,y1,f.z0(),f.z1(),Pave);for(double z:{f.z0()+.1,f.z1()-.1})for(double x=f.x0();x<f.x1()-3;x+=6)b.place(kit.lib.rail,{x,y1,z});
    }
    void hill(Build& b,Dice& d,const Bay& f,double y0,double y1,int m){                   // terraces of unequal height, stepped to one side, each on its own arcade
        double x0=f.x0(),x1=f.x1(),z0=f.z0(),z1=f.z1(),y=y0;int i=0;while(y1-y>7&&x1-x0>22&&z1-z0>22){const double h=std::min(y1-y,d.of(11,19));const Bay q{(x0+x1)/2,(z0+z1)/2,(x1-x0)/2,(z1-z0)/2,{0,0},{0,0}};vaults(b,d,q,y,y+h,d.of(13,18),.25,i%2?m:Ashlar);y+=h;double a=d.of(9,19),c=d.of(6,15);const double X0=x0,X1=x1,Z0=z0;(d.odds(.5)?x0:x1)+=0;if(i%2)x0+=a;else x1-=a;z0+=c;
            const double e0=i%2?X0:x1,e1=i%2?x0:X1;std::vector<Gap> none;if(e1-e0>9)for(double z=Z0+2;z<z1-9;){const double w=d.of(6,12);if(d.odds(.7))house(b,d,(e0+e1)/2,y,z+w/2,i%2?M_PI/2:-M_PI/2,w-.1,std::min(e1-e0-2.5,11.),3.3*(1+int(d.of(0,2.9))),1);z+=w;}
            if(c>9)for(double x=x0+1;x<x1-7;){const double w=d.of(6,12);if(d.odds(.62))house(b,d,x+w/2,y,Z0+c/2+.6,0,std::min(w-.1,x1-x),c-2.5,3.3*(1+int(d.of(0,2.6))),1);x+=w;}i++;}
        if(x1-x0>12)deck(b,d,x0,x1,y+.05,z0,z1,12,m,{},.7,1,false);
    }
    void w_vaults(Build& b,Dice& d,const Plan& p){
        const Bay &l=p.box[0],&r=p.box[1],&u=p.box[6];const double y1=l.hi[0],s=20;std::vector<P> node;for(const Bay* f:{&l,&r})for(int i=0;i<3;++i)for(int k=0;k<4;++k)node.push_back({f->x0()+f->hx*2*(i+.0)/2.+(i==0?4:i==2?-4:0),s,f->z0()+f->hz*2*k/3.+(k==0?4:k==3?-4:0)});spread(b,p,node,Ashlar,3.6,3);
        for(const Bay* f:{&l,&r}){vaults(b,d,*f,s,y1,2*f->hx/2,.35,Brick);b.box(f->x0(),f->x1(),s-1.4,s,f->z0(),f->z1(),Ashlar);}
        const double x0=std::min(p.box[2].x0(),p.box[5].x0()),x1=std::max(p.box[2].x1(),p.box[5].x1()),lo=p.box[2].lo[0]<p.box[2].lo[1]?p.box[2].lo[0]:p.box[2].lo[1],hi=p.box[3].lo[1]>p.box[3].lo[0]?p.box[3].lo[1]:p.box[3].lo[0],c=(x0+x1)/2,half=(x1-x0)/2;const double z0=p.box[2].z0(),z1=p.box[2].z1();
        for(int i=0;i<7;++i){const double z=z0+3+(z1-z0-6)*i/6.;b.arch(c,z,lo,y1,half,3,half-.5,hi-lo,Kit::Rise,i%3?Brick:Ashlar);}for(int i=0;i<6;++i){const double z=z0+3+(z1-z0-6)*(i+.5)/6.;if(i!=2)b.arch(c,z,lo+4,y1,half,(z1-z0-6)/12-3,half-.5,hi-lo+1.2,Kit::Rise,Clay);}   // ribs, thinner webs, one field left open to the sky
        vaults(b,d,u,u.lo[0],u.hi[0],21,.3,Brick);hill(b,d,p.box[7],p.box[7].lo[0],p.box[7].hi[0],Brick);hill(b,d,p.box[8],p.box[8].lo[0],p.box[8].hi[0],Ochre);
        for(double x=u.x0()+4;x<u.x1()-10;){const double w=d.of(6,13);bool under=false;for(size_t i:{7u,8u})under|=x+w>p.box[i].x0()&&x<p.box[i].x1()&&u.z0()+14>p.box[i].z0();if(!under&&d.odds(.7))house(b,d,x+w/2,u.hi[0],u.z0()+8,0,w-.1,10,3.3*(1+int(d.of(0,3))),1);x+=w;}
    }
    // 5. TRUSS BRIDGE: trestles, one steel bow over the hall, and a truss 50 m deep with streets inside.
    void truss(Build& b,double x0,double x1,double y0,double y1,double z,double field,double r,int m){const int n=std::max(2,int(std::lround((x1-x0)/field)));const double w=(x1-x0)/n;bar(b,{x0,y0+r,z},{x1,y0+r,z},r,m);bar(b,{x0,y1-r,z},{x1,y1-r,z},r,m);for(int i=0;i<n;++i){const bool up=i%2==0;bar(b,{x0+w*i,up?y0+r:y1-r,z},{x0+w*(i+1),up?y1-r:y0+r,z},r*.72,m);if(i)bar(b,{x0+w*i,y0,z},{x0+w*i,y1,z},r*.42,m);}for(double x:{x0+r*.6,x1-r*.6})bar(b,{x,y0,z},{x,y1,z},r*.8,m);}
    void w_truss(Build& b,Dice& d,const Plan& p){
        const Bay &l=p.box[0],&r=p.box[1],&u=p.box[6];const double y1=l.hi[0],s=26;std::vector<P> node;for(const Bay* f:{&l,&r})for(double x:{f->x0()+2.4,f->x1()-2.4})for(double z:{f->z0()+2.4,f->z-f->hz*.33,f->z+f->hz*.33,f->z1()-2.4})node.push_back({x,s,z});spread(b,p,node,Rust,2.1,2);
        for(const Bay* f:{&l,&r}){for(double x:{f->x0()+2.4,f->x1()-2.4}){const int n=4;for(int k=0;k<n;++k){const double z=f->z0()+2.4+(2*f->hz-4.8)*k/(n-1);post(b,x,z,s,y1,2.1,1.7,Rust);if(k+1<n){const double e=z+(2*f->hz-4.8)/(n-1);bar(b,{x,s,z},{x,y1,e},.8,Rust);bar(b,{x,s,e},{x,y1,z},.8,Rust);}}}for(double z:{f->z0()+2.4,f->z1()-2.4}){bar(b,{f->x0()+2.4,s,z},{f->x1()-2.4,y1,z},.8,Rust);bar(b,{f->x1()-2.4,s,z},{f->x0()+2.4,y1,z},.8,Rust);}
            quarter(b,d,f->x0()+5,f->x1()-5,s+1,y1-(f==&l?6:22),f->z0()+5,f->z1()-5,Dark,.8,3,3);}
        const double x0=p.box[2].x0()<p.box[5].x0()?p.box[2].x0():p.box[5].x0(),x1=std::max(p.box[2].x1(),p.box[5].x1()),lo=std::min(p.box[2].lo[0],p.box[2].lo[1]),hi=std::max(p.box[3].lo[0],p.box[3].lo[1]),c=(x0+x1)/2,q0=p.box[2].z0(),q1=p.box[2].z1();
        for(int i=0;i<4;++i){const double z=q0+2+(q1-q0-4)*i/3.,rise=hi-lo+4;for(double e:{0.,-7.}){b.tube({x0,lo+4+e,z},{c,lo+4+e+2*rise-8,z},{x1,lo+4+e,z},1.1,Rust);}const int n=11;for(int j=1;j<n;++j){const double t=double(j)/n,x=x0+(x1-x0)*t,y=lo+4+4*(rise-4)*t*(1-t);bar(b,{x,y,z},{x,y1,z},.34,Rust);bar(b,{x,y-7,z},{x+(x1-x0)/n*(j%2?.96:-.96),y,z},.3,Rust);}}
        for(double z:{u.z0()+2,u.z-u.hz*.34,u.z+u.hz*.34,u.z1()-2})truss(b,u.x0()+1,u.x1()-1,y1,u.hi[0],z,(u.hi[0]-y1)*.62,1.7,Rust);for(double x=u.x0()+8;x<u.x1()-4;x+=16)b.box(x-.7,x+.7,y1,y1+2.2,u.z0()+1,u.z1()-1,Rust);
        const double D=u.hz*.66-6;for(int k:{-1,0,1}){double x=u.x0()+5;while(x<u.x1()-24){const double w=std::min(d.of(34,72),u.x1()-5-x);if(d.odds(.8))quarter(b,d,x,x+w,y1+2.4,y1+(u.hi[0]-y1)*(d.odds(.4)?.55:.93),u.z+k*u.hz*.665-D/2,u.z+k*u.hz*.665+D/2,Dark,.85,3+k,1.5);x+=w+d.of(7,16);}}
        for(size_t i:{7u,8u}){const Bay& f=p.box[i];const double y0=f.lo[0],h=f.hi[0]-y0;for(double z:{f.z0()+1.2,f.z1()-1.2})truss(b,f.x0(),f.x1(),y0,y0+h*.34,z,h*.36,1.05,SheetSlate);quarter(b,d,f.x0()+3,f.x1()-3,y0+1.6,y0+h*.34,f.z0()+4,f.z1()-4,Dark,.8,4,2);const double m=i==7?.55:.4,a=f.x0()+2*f.hx*m;for(double z:{f.z0()+6,f.z1()-6})truss(b,f.x0()+4,a,y0+h*.34,f.hi[0]-4,z,h*.5,.95,SheetSlate);quarter(b,d,f.x0()+6,a-2,y0+h*.34+1,f.hi[0]-5,f.z0()+8,f.z1()-8,Dark,.85,5,3);
            deck(b,d,a+2,f.x1()-2,y0+h*.34+1.2,f.z0()+3,f.z1()-3,12,Dark,{},.55,4,false);roofs(b,d,f.x0()+8,a-3,f.hi[0]-5,f.z0()+10,f.z1()-10,5);bar(b,{a-2,f.hi[0]-1,f.z},{f.x1()-3,f.hi[0]-1,f.z},.7,SheetSlate);bar(b,{a+(f.x1()-a)*.8,f.hi[0]-1,f.z},{a+(f.x1()-a)*.8,y0+h*.6,f.z},.1,Dark);}      // crane arm with its rope
    }
    // 6. STEMS: a grove of masonry.
#include "l1-stems.inc"
    // 7. HULL: the old mills' great hall.
#include "l1-hull.inc"
#include "l1-hull2.inc"
#include "l1-hull3.inc"
#include "l1-truss2.inc"
    // 8. STACK: a stepped hill of homes on five unlike legs.
#include "l1-stack.inc"
#include "l1-finhomes.inc"
#include "l1-vaults2.inc"
    const char* name(const Plan& p)const{static const char* n[]={"LADDER","FINS","HUNG","VAULTS","TRUSS","STEMS","HULL","STACK"};return n[p.way()];}
    // Every work has been mended the same way, by the same people: one leg, low down, got a brick jacket with steel bands, and members near it were replaced in ochre.
    void repair(Build& b,const Plan& p){
        Dice d(p.dice()^77);const double R=p.reach(),Z=p.across(),H=p.tall(),sx=d.odds(.5)?1:-1,sz=d.odds(.5)?1:-1;size_t big=b.all.size();double best=1e9;const size_t n=b.all.size();
        for(size_t i=0;i<n;++i){Solid& q=b.all[i];const double away=std::hypot((q.c.x-sx*R*.8)/R,(q.c.z-sz*Z*.8)/Z);if((q.mat==Rust||q.mat==SheetSlate)&&away<.55&&q.c.y<H*.4&&d.odds(.35))q.mat=SheetOchre;else if((q.mat==Brick||q.mat==Ashlar||q.mat==Timber||q.mat==Bone)&&away<.4&&d.odds(.3))q.mat=Pale;if(q.kind==Loft&&q.c.y<0&&away<best)best=away,big=i;}
        if(big<n){const Solid q=b.all[big];const double h=std::min(q.h.y*.75,16.),w=q.h.x*1.0;b.loft(q.c.y-q.h.y*.8,q.c.y-q.h.y*.8+2*h,{q.c.x,q.c.z,w*1.16,w*1.16,w*.3},{q.c.x,q.c.z,w*1.1,w*1.1,w*.28},Brick);for(int i=0;i<4;++i){const double y=q.c.y-q.h.y*.8+2*h*(i+.6)/4.4;b.loft(y,y+.45,{q.c.x,q.c.z,w*1.2,w*1.2,w*.3},{q.c.x,q.c.z,w*1.2,w*1.2,w*.3},Rust);}}
    }
    // One work in its own frame, as one part of the shared forest.
    // Metres a point of the work's frame lies outside the plan's boxes. Below them the outline of the lowest boxes counts, and round a pier its plinth.
    static double outside(const Plan& p,P q){double low=1e9,best=1e9;for(const Bay& f:p.box)low=std::min({low,f.lo[0],f.lo[1]});for(const Bay& f:p.box){const double lo=std::min(f.lo[0],f.lo[1]),hi=std::max(f.hi[0],f.hi[1]);best=std::min(best,std::max({0.,std::abs(q.x-f.x)-f.hx,std::abs(q.z-f.z)-f.hz,q.y-hi,lo<low+1?0.:lo-q.y}));}
        for(const Pier& k:p.pier)if(q.y<0)best=std::min(best,std::max({0.,std::abs(q.x-k.x)-k.half*1.16,std::abs(q.z-k.z)-k.half*1.16}));return best;}
    int make(const Plan& p){small();Build b;now=&p;Dice d(p.dice());const Way way=p.way();piers(b,p,way==Vaults?Ashlar:way==Stems?Bone:Concrete);
        switch(way){case Ladder:w_ladder2(b,d,p);break;case Fins:w_gate(b,d,p);break;case Hung:w_hung(b,d,p);break;case Vaults:{const char* form=std::getenv("PERI_CLUSTERS_VAULTS");if(form&&*form=='1')w_vaults(b,d,p);else w_vaults2(b,d,p);break;}case Truss:w_truss2(b,d,p);break;case Stems:w_stems(b,d,p);break;case Ribs:w_hull2(b,d,p);break;default:w_stack(b,d,p);}
        repair(b,p);rest::settle(kit,b);
        return kit.lib.f.add(b.take());}
};
}
}
