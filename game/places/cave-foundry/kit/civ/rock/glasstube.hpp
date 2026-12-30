#pragma once
// GLASS FOUNDRY (Vesper). A lava tube that ran empty: its mouth stands open at the foot of the wall, a hall without a builder. Sand is melted here with the heat of the rock.
// One street runs in along the middle; furnaces and blowing halls on its left, the homes in two rows on its right, over them the lagged pipes and the crane way.
// Outside on the slag: sand heaps, crates, the rows of cooling glass. Holes are `hollow` lines like those of the lee cliff city, the rock round the mouth is `form cliffrock`.
#include "civ/works/plume.hpp"
#include "lip.hpp"
namespace civ::rock {
struct GlassTube {
    HouseKit& kit;Cliff c;unsigned seed;Dice d;Build b;int houses=0,ovens=0,holes=0;double in,W,H,D,y=0,x0=0,first=0;
    GlassTube(HouseKit& k,Record r,unsigned s):kit(k),c(std::move(r)),seed(s),d(s*3943ull+37),in(c.in){
        W=d.of(74,96);H=d.of(50,62);D=d.of(150,190);double best=1e18;for(double x=-260;x<=260;x+=10){const double f=lev(x),a=c.face(x,f+7),e=c.face(x,f+H+8);if(a>1e8||e>1e8)continue;const double v=(e-a)+.9*std::abs(g(x,a-60)-f)+.05*std::abs(x)+d.of(0,6);if(v<best){best=v;x0=x;}}      // where the wall is steepest over the height of the mouth
        double low=-1e9;for(double u:{-.4,0.,.4})low=std::max(low,g(x0+u*W,c.face(x0,lev(x0)+7)-4));y=low+1.2;first=1e9;for(double u:{-.45,0.,.45})first=std::min(first,c.face(x0+u*W,y+1));
        tube();street();yard();std::fprintf(stderr,"rock: street 0 at %.0f %.0f %.0f, the town looks to %.2f %.2f\n",x0,y,in*(first+3),0.,-in);
    }
    double g(double x,double q)const{return c.g.at(x,in*q);}
    // The foot of the wall: gentle ground for the yard before it, steep rock for the tube behind it. The best place, never a fixed height.
    double lev(double x)const{double best=1e18,y=0;for(double q=-c.most()*.55;q<c.most()*.45;q+=6){const double before=std::max(std::abs(g(x,q)-g(x,q-45)),std::abs(g(x,q)-g(x,q-95))*.6)/45,behind=(g(x,q+46)-g(x,q))/46;const double v=before*1.6-std::min(behind,1.1)+std::abs(q)*.0004;if(v<best){best=v;y=g(x,q);}}return y;}
    std::vector<Copy> copies(){std::vector<Copy> r=packed(kit,b);std::fprintf(stderr,"rock: glass foundry %u, tube %.0f m wide, %.0f m high, %.0f m deep in %d vaults, %d ovens, %d houses, %zu pieces\n",seed,W,H,D,holes,ovens,houses,r.size());return r;}
    void hole(double x,double yy,double q,double w,double h,double deep,double front){++holes;std::fprintf(stderr,"hollow %.2f %.2f %.2f %.5f 0 %.2f %.2f %.2f 1 %.2f 58 %u\n",x,yy,in*q,in>0?0.:M_PI,w,std::max(h,w/2+1),deep,front,seed*71+unsigned(holes));}
    void tube(){
        const double up=c.face(x0,y+H);hole(x0,y,first,W,H,(up<1e8?up-first:0)+D,10);
        for(int i=0;i<4;++i){const double e=i%2?1:-1,w=W*d.of(.34,.55),q=first+D*d.of(.05,.55);hole(x0+e*(W/2-w*.22),y+d.of(0,3),i<2?first:q,w,w*d.of(.55,.8)+3,D*d.of(.2,.45),i<2?8:0);}                          // side bays, where the flow once widened
        hole(x0+d.of(-6,6),y+H*.42,first,W*.62,H*.72,D*.5,9);                                                                                                                                                // the higher level it ran at first
        b.box(x0-W/2-1,x0+W/2+1,y-1.4,y+.04,std::min(in*(first+1.4),in*(first+D+40)),std::max(in*(first+1.4),in*(first+D+40)),Slab);foundation();
    }
    // Where the paving reaches out over land that lies lower, masonry carries it: every square of the floor down to the ground under it. By rule, wherever the wall of the mountain runs askew.
    void foundation(){
        const double x0_=x0-W/2-1,wide=W+2;const int nx=std::max(1,int(std::lround(wide/3)));const double w=wide/nx;for(int i=0;i<nx;++i)for(double q=1.4;q<D+40;q+=3){const double x=x0_+w*(i+.5);double low=1e9;for(double a:{-.5,0.,.5})for(double e:{0.,1.5,3.})low=std::min(low,g(x+a*w,first+q+e));if(low>y-1.3)continue;b.box(x-w/2,x+w/2,low-1.2,y-1.3,std::min(in*(first+q+.15),in*(first+q+3)),std::max(in*(first+q+.15),in*(first+q+3)),Ashlar);}
    }
    // The lowest and highest ground under a footprint, half sizes w and l, turned as the piece stands.
    void under(double w,double l,double& low,double& high)const{low=1e9;high=-1e9;for(int i=-2;i<=2;++i)for(int j=-2;j<=2;++j){const P p=b.at+b.turn({w*i/2,0,l*j/2});const double e=g(p.x,in*p.z);low=std::min(low,e);high=std::max(high,e);}}
    void at(double x,double q,int face_){b.at={x0+x,y,in*(first+q)};b.yaw=face_*M_PI/2;}                                                          // q: metres into the tube
    void lamp(double x,double q,double tall,double to){const P p{x0+x,y,in*(first+q)};b.rod(p,p+P{0,tall,0},.08,Dark);b.rod(p+P{0,tall-.05,0},p+P{to,tall+.2,0},.045,Dark);Houses2::hood(b,p+P{to,tall-.15,0},.2);}
    void street(){
        for(double q=8;q<D;q+=9)lamp(int(q/9)%2?-4.6:4.6,q,4.8,int(q/9)%2?1.4:-1.4);
        // homes: two rows on the right, the second on a terrace of slag stone over workshops
        const double hx=W*.18;for(double q=14;q<D-12;){const double w=d.of(6.5,11);const P p{x0+hx,y+.05,in*(first+q+w/2)};q+=w+(d.odds(.14)?3.2:.1);if(d.odds(.9)){house(kit,b,p,-M_PI/2+M_PI,w-.1,8.6,3.4*(1+int(d.of(.3,3.2))),q<D*.4?2:0,seed);++houses;}}
        const double hb=W*.36,yb=7.2;at(hb,0,0);b.at={x0+hb,y,0};b.yaw=0;for(double q=18;q<D-16;q+=8){const double z=in*(first+q+4);b.box(-5.4,9,-.5,yb,z-4.05,z+4.05,Quarry);b.arch(-5.6,z,0,yb-.5,3.95,.6,2.7,4.6,Kit::Round,Ashlar,M_PI/2);b.box(-6,9,yb-.5,yb,z-4.05,z+4.05,Granite);Houses2::hood(b,{-5.9,4.9,z},.2);b.rod({-5.6,yb,z},{-5.6,yb+2.9,z},.05,Dark);Houses2::hood(b,{-5.2,yb+2.9,z},.18);}
        b.at={};for(double q=20;q<D-20;){const double w=d.of(6.5,10);const P p{x0+hb+.6,y+yb,in*(first+q+w/2)};q+=w+(d.odds(.2)?3:.1);if(d.odds(.85)){house(kit,b,p,M_PI/2,w-.1,8,3.4*(1+int(d.of(.1,2.4))),2,seed);++houses;}}
        // furnaces: domes of burnt brick with a ring of working holes in which the melt glows (a real lamp body, so it lights the hall), a hood over each, flues that join into the main along the roof
        const double fx=-W*.24,roof=H*.62;for(double q=24;q<D-14;q+=d.of(25,31)){++ovens;const P p{x0+fx,y,in*(first+q)};b.at=p;b.yaw=0;const double R=d.of(5.6,7.2);b.drum(0,0,0,1.1,R+3.6,R+3.6,Granite);b.drum(0,0,1.1,4.2,R,R,Brick);for(double h:{1.7,3.9})b.ring(0,0,h,h+.35,R+.22,R+.22,.3,Rust);b.dome(0,0,4.2,4.2+R*.62,R,R*.62,.6,Brick);
            const int n=9;for(int i=0;i<n;++i){const double a=2*M_PI*(i+.5)/n;b.at=p;b.yaw=a;b.arch(0,-R-.05,1.1,3.7,1.15,.5,.72,1.7,Kit::Round,Granite);b.box(-.55,.55,1.6,2.75,-R-.12,-R-.06,i%4==3?Dark:Lamp);if(i%4!=3)b.all.back().s[5]=2;b.box(-1.4,1.4,3.75,3.9,-R-1.9,-R,SheetBare);b.rod({1.9,1.1,-R-1.6},{1.9,2.1,-R-1.6},.05,Dark);b.box(1.2,2.6,2.05,2.15,-R-2.1,-R-1.1,Rust);}
            b.at=p;b.yaw=0;b.loft(4.2+R*.5,10.8+R*.3,{0,0,1.9,1.9,1.85},{0,0,1.15,1.15,1.1},Brick);b.pipe({{0,10.6+R*.3,0},{0,roof-2,0},{-W*.10,roof,0}},1.05,Copper,3);for(int e:{-1,1})Houses2::hood(b,{e*(R+2.6),5.2,0},.28),b.rod({e*(R+2.6),1.1,0},{e*(R+2.6),5.4,0},.08,Dark);
            for(int i=0;i<4;++i){b.box(R+4.4,R+7.2,0,.95,-8+i*4.3,-5.2+i*4.3,Rust);for(int j=0;j<6;++j)b.drum(R+4.9+.36*j,-7.4+i*4.3+.5*(j%3),.95,1.2+.12*(j%4),.11+.02*(j%3),.11+.02*(j%3),j%2?Copper:Ceramic);}}      // the benches of the blowers and what stands on them
        b.at={};b.yaw=0;b.rod({x0+fx-W*.10,y+roof,in*(first+6)},{x0+fx-W*.10,y+roof,in*(first+D)},1.35,Copper);for(double q=10;q<D;q+=11){const P p{x0+fx-W*.10,y+roof,in*(first+q)};b.rod(p+P{0,1.2,0},p+P{0,H*.16,0},.10,Dark);b.drum(p.x,p.z,p.y-1.55,p.y-1.4,.5,.5,Rust);}
        // crane way over the street
        for(double q=16;q<D-10;q+=16)for(int e:{-1,1}){const P p{x0+e*7.2-1,y,in*(first+q)};b.loft(y,y+13.4,{p.x,p.z,.9,.9,.2},{p.x,p.z,.55,.7,.2},Rust);}for(int e:{-1,1})b.box(x0+e*7.2-1.4,x0+e*7.2-.6,y+13.3,y+14.4,std::min(in*(first+12),in*(first+D-8)),std::max(in*(first+12),in*(first+D-8)),Rust);
        for(double f:{.3,.68}){const double z=in*(first+D*f);b.box(x0-8.9,x0+6.9,y+14.4,y+16,z-1.1,z+1.1,SheetSlate);b.rod({x0+1,y+14.4,z},{x0+1,y+8,z},.06,Dark);b.box(x0-.8,x0+2.8,y+5.4,y+8,z-.14,z+.14,SheetBare);for(double h:{5.3,8.})b.box(x0-1,x0+3,y+h-.1,y+h+.1,z-.3,z+.3,Rust);Houses2::hood(b,{x0-3,y+14.1,z},.3);}
    }
    // Before the mouth: the slag road, heaps of sand in bays, racks of cast plates cooling on edge in their frames (never Pane: that draws a room behind it), the tall flue that takes the smoke out of the tube.
    void yard(){
        // One ramp, not a row of blocks: a height every 6 m, never under the ground anywhere on its breadth, never steeper than .42; it runs on until it touches the ground and its last pieces dive into it, so whoever comes over the ground walks up. Tilted paving on masonry, kerbs on both sides.
        {const int most=60;std::vector<double> h(most+1),low(most+1);const auto at_=[&](int i){return first+2-6*i;};for(int i=0;i<=most;++i){low[i]=-1e9;for(double x=-5;x<=5;x+=2.5)for(double e:{-3.,-1.5,0.,1.5,3.})low[i]=std::max(low[i],g(x0+x,at_(i)+e)+.22);h[i]=low[i];}h[0]=h[1]=y+.02;for(int i=2;i<=most;++i)h[i]=std::max(h[i],h[i-1]-2.5);for(int i=most;i-->2;)h[i]=std::max(h[i],h[i+1]-2.5);
            int n=2;while(n<most&&h[n]>low[n]+.02)++n;while(n<most){double floor_=1e9;for(double x:{-4.6,0.,4.6})floor_=std::min(floor_,g(x0+x,at_(n)));if(h[n]<floor_-.05)break;h[n+1]=h[n]-2.9;++n;}
            for(int i=0;i<n;++i){const P a{x0,h[i],in*at_(i)},c{x0,h[i+1],in*at_(i+1)},m=(a+c)*.5,t=(c-a).unit(),v=P{0,1,0}.cross(t).unit();const P up=t.cross(v).unit();const double l=(c-a).size()/2+.12;const auto plank=[&](double x,double w,double top,double thick,int mat){Solid& s=b.put(Box,m+v*x+up*(top-thick/2),{w,thick/2,l},mat);s.u=v;s.v=up;s.w=t;};
                const double drop=std::abs(h[i]-h[i+1]);plank(0,4.4,0,.7+drop,Slab);for(int e:{-1,1})plank(e*4.55,.2,.28,1.1+drop,Granite);double under=1e9;for(double x:{-4.6,0.,4.6})for(double e:{0.,3.,6.})under=std::min(under,g(x0+x,at_(i)-e));const double top=std::min(h[i],h[i+1])-.55;if(top>under-1)b.box(x0-4.6,x0+4.6,under-1.2,top,std::min(a.z,c.z),std::max(a.z,c.z),Quarry);
                if(i%3==1&&i+2<n)for(int e:{-1,1}){const P p{x0+e*4.55,std::min(h[i],h[i+1])-.2,in*(at_(i)-3)};b.rod(p,p+P{0,5.4,0},.08,Dark);Houses2::hood(b,p+P{0,5.4,0},.2);}}
            std::fprintf(stderr,"  rock: ramp of the foundry %d pieces, %.0f m, from %.1f down to %.1f, the ground there %.1f.\n",n,6.*n,h[0],h[n],g(x0,at_(n)));}
        for(int i=0;i<5;++i){const double x=x0-W*.62-12.*(i%3),q=first-26-18*(i/3)-i,h=g(x,q);b.at={x,h,in*q};b.yaw=0;{double low,high;under(5.6,6,low,high);b.at.y=(low+high)/2;b.box(-5.6,5.6,low-b.at.y-.9,.02,-6,6,Quarry);}b.box(-5.6,-5,-1.5,2.6,-6,6,Quarry);b.box(5,5.6,-1.5,2.6,-6,6,Quarry);b.loft(-1,d.of(2.4,4.4),{0,0,5,6,.2},{0,.5,.5,1.2,.1},i%2?Sand:Lime);}
        // Cooling yard: panes of dark volcanic glass lean on trestles from both sides, no two racks alike; gaps, a lying stack, a crate, trodden slag between them. Dice of its own.
        {Dice e(seed*977+5);for(int i=0;i<3;++i){double q=first-21-e.of(0,5);for(int j=0;j<6;++j){const double x=x0+W*.40+i*13.+e.of(-1.4,1.4);q-=e.of(3.6,6.4);const double h=g(x,q);b.at={x,h,in*q};b.yaw=e.of(-.22,.22);const double L_=e.of(2.4,4.6);{double low,high;under(L_+.5,1.65,low,high);b.at.y=high+.05;b.box(-L_-.5,L_+.5,low-high-.9,0,-1.65,1.65,Quarry);}
            if(e.odds(.18)){for(int k=0;k<3+int(e.of(0,4));++k)b.loft(.22+k*.085,.29+k*.085,{e.of(-.15,.15),e.of(-.1,.1),L_*.7,1.25,.02},{0,0,L_*.7,1.25,.02},k%3?Dark:Ceramic,e.of(-.05,.05));for(double c:{-.6,0.,.6})b.box(c*L_-.1,c*L_+.1,-.5,.22,-1.3,1.3,Timber);continue;}
            if(e.odds(.15)){for(int k=0;k<2;++k){const double u=e.of(.6,.95),c=(k-.5)*2.4;b.box(c-u,c+u,-.4,u*1.5,-.7,.7,Timber);for(double v:{-.8,.8})b.box(c+v*u-.05,c+v*u+.05,-.4,u*1.5+.03,-.74,.74,Rust);}continue;}
            for(double c=-L_;c<=L_+.01;c+=L_){for(int o:{-1,1})b.rod({c,-.5,o*1.25},{c,2.7,0},.075,Rust);b.rod({c,.35,-1.0},{c,.35,1.0},.05,Rust);}b.rod({-L_-.2,2.7,0},{L_+.2,2.7,0},.07,Rust);for(int o:{-1,1})b.box(-L_-.2,L_+.2,.22,.36,o*1.16-.09,o*1.16+.09,Timber);
            for(int o:{-1,1})for(double c=-L_+.1;c<L_-1.;){const double w=e.of(.7,1.25),t=e.of(1.35,2.2),a=.40+e.of(-.03,.03);const int many=e.odds(.2)?0:1+int(e.of(0,3));for(int k=0;k<many;++k){const double hh=t*.5*(1-.06*k),out=.10+.075*k;Solid& p=b.put(Box,{c+w+e.of(-.06,.06),.36+hh*std::cos(a),o*(1.16-hh*std::sin(a)+out)},{w*(1-.05*k),hh,.028},(k+int(c*3+9))%4?Dark:Ceramic);p.u=b.turn({1,0,0});p.v=b.turn({0,std::cos(a),-o*std::sin(a)});p.w=p.u.cross(p.v);}c+=2*w+e.of(.12,.5);}}}b.yaw=0;}
        const double fx=x0-W*.34,q=first-7,h=g(fx,q);b.at={fx,h,in*q};b.yaw=0;b.loft(-5,H*.7,{0,0,5.4,5.4,5.3},{0,0,3.6,3.6,3.55},Brick);b.loft(H*.7,H*1.5,{0,0,3.6,3.6,3.55},{0,0,2.4,2.4,2.35},Brick);for(double t=6;t<H*1.5;t+=7.5)b.ring(0,0,t,t+.6,t<H*.7?5.6-1.8*t/(H*.7):3.8-1.2*(t/H-.7)/.8,t<H*.7?5.6-1.8*t/(H*.7):3.8-1.2*(t/H-.7)/.8,.4,Rust);b.ring(0,0,H*1.5-.4,H*1.5+1.6,2.9,2.9,.7,Granite);b.drum(0,0,H*1.5-.1,H*1.5+.06,2.35,2.35,Dark);works::plume(b,"soot","glasshouse",{0,H*1.5+1.62,0},4.4,60,.5);
        for(Solid& o:b.all)if((o.mat==Lamp||o.mat==Workpane)&&in*o.c.z>first+4)o.s[7]=1;                    // inside the tube it is never day
        b.at={};b.yaw=0;b.pipe({{x0-W*.34,y+H*.62,in*(first+8)},{x0-W*.34,y+H*.62,in*(first-2)},{fx,y+H*.62,in*(first-7)}},1.35,Copper,1);
    }
};
}
