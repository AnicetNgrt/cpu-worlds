#pragma once
// ASH QUARRY (Vesper). An old cone of ash, cut open from its low side in benches. Ash that has set is sawn into blocks: every wall of the world's cities needs them.
// The upper benches are worked out: there the people live, backs to the wall, out of the wind. Below it is still being cut; on the floor stand saw sheds and kilns.
// Hill and benches are one height field (`form ashhill`), and the maker of the houses asks the same function where the ground is.
#include "crust.hpp"
namespace civ::rock {
struct AshPlan {
    Record g;Dice d;unsigned seed;double R,H,cx,cz,W,back,rise,deep;int most;                      // cx,cz: the way out of the pit; W: half width of its floor; back: how far the floor reaches behind the middle
    AshPlan(Record r,unsigned s):g(std::move(r)),d(s*4357ull+19),seed(s*61+7){
        R=d.of(270,340);H=d.of(95,130);double low=1e9;for(int i=0;i<32;++i){const double a=i*M_PI/16,y=g.at(R*std::cos(a),R*std::sin(a));if(y<low){low=y;cx=std::cos(a);cz=std::sin(a);}}
        W=d.of(48,66);back=d.of(-30,10);rise=d.of(7.4,9.2);deep=d.of(13.5,16);most=int(H/rise)+1;
    }
    P out(double u,double v)const{return {cx*u-cz*v,0,cz*u+cx*v};}                                  // u towards the way out, v across
    double foot()const{return g.at(cx*R*.5,cz*R*.5)+1.5;}
    double cone(double x,double z)const{
        const double r=std::hypot(x,z)/R,a=std::atan2(z,x),bend=.16*(noise3(1.3*std::cos(a)+4,1.3*std::sin(a)+4,.5,seed)-.5),t=r*(1+bend+.30*r*r*(noise3(5*std::cos(a)+7,5*std::sin(a)+7,r*2.5,seed+5)-.5)),rim=.20;
        const double side=H*1.24*(.72*std::pow(std::max(0.,1-t),1.15)+.28*std::pow(std::max(0.,1-t),3.)),cup=H*.86-.30*H*std::pow(std::max(0.,1-t/rim),2);const double k=std::clamp((t-rim*.6)/(rim*.8),0.,1.);double y=std::min(side,cup*(1-k)+side*k);
        const double rill=std::abs(2*noise3(9*std::cos(a)+3,9*std::sin(a)+3,r*1.3,seed+1)-1)+.5*std::abs(2*noise3(23*std::cos(a)+3,23*std::sin(a)+3,r*2.,seed+2)-1);y-=(2.6*(1.5-rill)*std::clamp(t*2.2,0.,1.)+1.2*(noise3(x/17,z/17,2.5,seed)-.5))*std::clamp((1-t)*6,0.,1.);if(t>.8&&t<1)y-=3.4*(t-.8)/.2*noise3(x/23,z/23,6.5,seed+6);      // runs out in tongues and patches, no rim
        return g.at(x,z)+(t<1?y:-9*(t-1)*10);
    }
    double beyond(double x,double z)const{const double u=cx*x+cz*z,v=-cz*x+cx*z;const double w=W+.10*std::max(0.,u);return std::max(std::abs(v)-w,-back-u);}      // metres outside the floor of the pit
    double bench(int k)const{return foot()+k*rise;}
    double ground(double x,double z,bool* cut=nullptr)const{
        const double hill=cone(x,z);double s=beyond(x,z);const double ux=std::floor(x/6.5),uz=std::floor(z/6.5);if(s>0)s+=1.1*(noise3(ux*.73,uz*.73,1.5,seed+4)-.5)*2;                    // the faces go back in the width of a saw cut, not in one line
        double y=foot()+.25*(noise3(x/5,z/5,3.5,seed)-.5);if(s>0){const double k=std::floor(s/deep),f=s-k*deep;y=bench(int(k))+rise*std::clamp(f/.7,0.,1.)+.18*(noise3(x/3,z/3,4.5,seed)-.5);}
        if(cut)*cut=y<hill;return std::min(y,hill);
    }
};
inline std::shared_ptr<Crust> ashHill(const Record& g,unsigned seed){
    const auto p=std::make_shared<AshPlan>(g,seed);return std::make_shared<Crust>(2048,p->R*1.12,0.,0.,p->seed,[p](double x,double z,double& age){bool cut=false;const double y=p->ground(x,z,&cut);age=cut?1:0;return y;});
}
struct AshQuarry {
    HouseKit& kit;AshPlan p;unsigned seed;Dice d;Build b;int houses=0,lived=0;
    AshQuarry(HouseKit& k,Record r,unsigned s):kit(k),p(std::move(r),s),seed(s),d(s*911ull+5){benches();floor_();}
    std::vector<Copy> copies(){std::vector<Copy> r=packed(kit,b);std::fprintf(stderr,"rock: ash quarry %u, cone %.0f m high, %.0f m across, %d benches, %d of them lived on, %d houses, %zu pieces\n",seed,p.H,2*p.R,p.most,lived,houses,r.size());return r;}
    void lamp(P q,double tall=3.6){b.rod(q,q+P{0,tall,0},.07,Dark);Houses2::hood(b,q+P{0,tall,0},.18);}
    // One side of a bench: side 0 and 1 are the flanks, 2 the back wall. s: metres from the pit's floor outwards, l: along the bench.
    P on(int side,double l,double s)const{return side==2?p.out(-p.back-s,l):p.out(l,(side?1:-1)*(p.W+.10*std::max(0.,l)+s));}
    double facing(int side)const{const P in=on(side,60,0)-on(side,60,10);return std::atan2(in.x,in.z);}      // the front looks into the pit
    void benches(){
        for(int k=1;k<p.most;++k){
            const double s=(k-1)*p.deep+.7,y=p.bench(k);int here=0;const bool old=k>=std::max(3,int(p.most*.36));
            for(int side=0;side<3;++side){
                const double span=side==2?p.W+s:p.R*1.05,from=side==2?-span:-p.back-s;
                for(double l=from+3;l<span-3;){
                    const double w=d.of(6.5,12),m=l+w/2;l+=w+(d.odds(.16)?d.of(3,6):.12);const P wall=on(side,m,s+p.deep+2.5),spot=on(side,m,s+p.deep-4.8),edge=on(side,m,s+1.2);
                    const bool solid=p.cone(wall.x,wall.z)>y+5.2&&p.cone(edge.x,edge.z)>y+.4&&p.cone(spot.x,spot.z)>y+1;if(!solid)continue;
                    if(old&&d.odds(.86)){house(kit,b,{spot.x,y+.15,spot.z},facing(side)+M_PI,w-.12,8.2,3.4*(1+int(d.of(0,2.2))),k>p.most*.6?0:2,seed);++houses;++here;}
                    else if(!old)works(side,m,s,y,w);
                    if(int(m/13)!=int((m-w)/13))lamp({edge.x,y,edge.z});
                    if(old){const P a=on(side,m-w/2,s+.6),e=on(side,m+w/2,s+.6);const P t=e-a;const P at=b.at;b.at={(a.x+e.x)/2,y,(a.z+e.z)/2};b.yaw=std::atan2(-t.z,t.x);b.box(-w/2-.1,w/2+.1,-.6,.95,-.22,.22,Brick);b.box(-w/2-.1,w/2+.1,.95,1.1,-.3,.3,Granite);b.at=at;b.yaw=0;}
                }
                if(k+1<p.most&&side<2){const double l=d.of(20,p.R*.55);stair(side,l,s,y);}
            }
            lived+=here>3;
        }
    }
    // Where it is still being cut: blocks sawn free and not yet lifted, stacks, a gantry saw on rails.
    void works(int side,double m,double s,double y,double w){
        const double yaw=facing(side);const auto block=[&](double l,double q,double h,double hx,double hz){const P c=on(side,l,q);b.at={c.x,y,c.z};b.yaw=yaw;b.box(-hx,hx,-.1+h,h+1.55,-hz,hz,d.odds(.2)?Brick:Quarry);b.at={};b.yaw=0;};
        if(d.odds(.45)){const int n=2+int(d.of(0,3));for(int i=0;i<n;++i)for(int h=0;h<1+int(d.of(0,2.6));++h)block(m-w/2+1.2+i*2.5,s+p.deep-2.2,h*1.6,1.1,1.5);}
        else if(d.odds(.4)){const P c=on(side,m,s+p.deep-3.6);b.at={c.x,y,c.z};b.yaw=yaw;for(int e:{-1,1})for(int o:{-1,1})b.rod({e*2.8,0,o*2.2},{e*2.4,5.6,o*.5},.16,Rust);b.box(-3,3,5.4,5.9,-.7,.7,Rust);b.rod({0,5.5,0},{0,2.2,0},.05,Dark);b.box(-1.3,1.3,.9,2.3,-.09,.09,Dark);for(int o:{-1,1})b.box(-w/2,w/2,-.05,.14,o*2.2-.08,o*2.2+.08,Rust);Houses2::hood(b,{1.6,5.3,.5},.2);b.at={};b.yaw=0;}
    }
    void stair(int side,double l,double s,double y){
        const P foot=on(side,l,s+p.deep-7.2),head=on(side,l+9,s+p.deep+.9);if(p.cone(head.x,head.z)<y+p.rise+.3||p.cone(foot.x,foot.z)<y+.3)return;const P t{head.x-foot.x,0,head.z-foot.z};const double L=t.size();const int n=int(p.rise/.18);b.at={foot.x,y,foot.z};b.yaw=std::atan2(-t.z,t.x);
        for(int i=0;i<n;++i)b.box(L*i/n-.02,L*(i+1)/n+.02,-.4,p.rise*(i+1)/n,-1.3,1.3,Brick);for(int e:{-1,1})for(int i=0;i<6;++i)b.box(L*i/6,L*(i+1)/6,p.rise*i/6,p.rise*(i+1)/6+.95,e*1.45-.18,e*1.45+.18,Ashlar);b.at={};b.yaw=0;
    }
    // The floor of the pit: long saw sheds with sawtooth roofs, two kilns that burn ash with lime, block stacks in rows and the road out.
    void floor_(){
        const double y=p.foot(),yaw=std::atan2(-p.cz,p.cx);const auto put=[&](double u,double v){const P c=p.out(u,v);b.at={c.x,y,c.z};b.yaw=yaw;};
        const int n=2+int(d.of(0,1.99));for(int i=0;i<n;++i){
            put(-p.back+30+i*4.,-p.W+14+i*26.);const double L=d.of(20,28),D=8.5;for(double x=-L;x<L-1;x+=5){for(int e:{-1,1})b.box(x-.45,x+.45,0,5.6,e*D-.45,e*D+.45,Ashlar);b.box(x-.3,x+.3,5.3,5.9,-D-.6,D+.6,Rust);b.loft(5.8,8.3,{x+2.5,0,2.6,D+.8,.02},{x+4.7,0,.4,D+.8,.02},SheetSlate);b.box(x+4.75,x+4.85,6,8.1,-D,D,Workpane);Rooms::glaze(b.all.back(),int(d.next()%100000),D,1.,3.,Rooms::Craft,1,2.);}
            b.box(-L,L,0,2.2,-D-.2,-D+.2,Brick);for(double x=-L+4;x<L;x+=8.5)Houses2::hood(b,{x,5.2,0},.24);for(double x=-L+3;x<L-3;x+=7)b.box(x-1.6,x+1.6,0,1.5,-2.2,2.2,Quarry);}
        for(int e:{0,1}){put(p.R*.30+e*17,p.W*.55);const double h=d.of(20,27);b.loft(0,h*.55,{0,0,6.2,6.2,6.1},{0,0,4.4,4.4,4.3},Brick);b.loft(h*.55,h,{0,0,4.4,4.4,4.3},{0,0,2.1,2.1,2.05},Brick);for(double q=2;q<h;q+=3.4)b.ring(0,0,q,q+.45,6.4-4.0*q/h,6.4-4.0*q/h,.35,Rust);b.ring(0,0,h-.3,h+.9,2.4,2.4,.6,Granite);
            b.arch(0,-5.4,0,4.6,2.4,1.6,1.5,2.6,Kit::Round,Granite);b.box(-1.4,1.4,.1,2.7,-4.9,-4.7,Workpane);Rooms::glaze(b.all.back(),int(d.next()%100000),1.4,1.3,2.,Rooms::Craft,1,2.6);}
        put(p.R*.45,-p.W*.35);for(int i=0;i<6;++i)for(int j=0;j<4;++j){const int h=int(d.of(0,4.7));for(int k=0;k<h;++k)b.box(i*4.6-14+.08*k,i*4.6-10.6-.06*k,k*1.56,k*1.56+1.5,j*5.2-9+d.of(-.1,.1),j*5.2-5.4,d.odds(.25)?Brick:Quarry);}
        for(double u=-p.back+8;u<p.R*1.0;u+=5){const P c=p.out(u,0),e=p.out(u+5,0);const double a=std::max(y,p.g.at(c.x,c.z)),q=std::max(y,p.g.at(e.x,e.z));b.at={(c.x+e.x)/2,(a+q)/2,(c.z+e.z)/2};b.yaw=yaw;b.box(-2.6,2.6,-1.6,.16,-3.2,3.2,Slab);if(int(u/5)%4==0)b.at.y+=.1,b.rod({0,0,3.6},{0,4.2,3.6},.07,Dark),Houses2::hood(b,{0,4.2,3.2},.2);}
        b.at={};b.yaw=0;
    }
};
}
