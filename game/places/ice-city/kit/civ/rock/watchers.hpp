#pragma once
// THE LIGHT WATCHERS' MONASTERY (Glacia). A needle of rock stands out of the ice under the polar light. A few dozen people live on its shoulder and watch the sky:
// cells one over the other against the rock, a hall, a round court on the top with the watching stones, stairs cut round the needle, a hoist for everything heavy.
// The needle is a crag of its own (`form needle`), tall and narrow; the maker asks it where the rock is.
#include "ground.hpp"
#include "cragform.hpp"
namespace civ::rock {
inline std::shared_ptr<Crag> needleOf(unsigned seed){
    static std::mutex one;static std::map<std::string,std::shared_ptr<Crag>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[siteKey(seed)];
    if(!q){const double a=(seed*2654435761u>>8&1023)/1023.,b=(seed*2246822519u>>9&1023)/1023.;q=std::make_shared<Crag>(seed*7+3,130+40*a,230+90*b);}return q;
}
struct Watchers {
    HouseKit& kit;Record g;unsigned seed;Dice d;Build b;std::shared_ptr<Crag> rock;int cells=0,flights=0;double top=0,tx=0,tz=0,court=0;
    double at(double x,double z)const{return std::max(g.at(x,z),rock->at(x,z));}
    double radius(double a,double y)const{const double c=std::cos(a),s=std::sin(a);double in=-1;for(double r=0;r<rock->half;r+=1.5){if(rock->at(tx+c*r,tz+s*r)<y)break;in=r;}return in;}
    P on(double a,double y,double out=0)const{const double r=std::max(0.,radius(a,y))+out;return {tx+std::cos(a)*r,y,tz+std::sin(a)*r};}
    void lamp(P q,double tall=2.8){b.rod(q,q+P{0,tall,0},.06,Dark);Houses2::hood(b,q+P{0,tall,0},.16);}
    Watchers(HouseKit& k,Record r,unsigned s):kit(k),g(std::move(r)),seed(s),d(s*5323ull+29),rock(needleOf(s)){
        for(double x=-60;x<=60;x+=3)for(double z=-60;z<=60;z+=3){const double y=rock->at(x,z);if(y>top){top=y;tx=x;tz=z;}}
        court=top-d.of(9,14);head();const double sun=d.of(0,2*M_PI);const int n=4+int(d.of(0,2.99));for(int i=0;i<n;++i)ledge(sun+d.of(-.3,.3),court-13.-i*d.of(9,12.5),i);stairs(sun);hoist(sun+2.4);gate(sun);
        std::fprintf(stderr,"rock: street 0 at %.0f %.0f %.0f, the town looks to %.2f %.2f\n",tx+std::cos(sun)*20,court-13,tz+std::sin(sun)*20,std::cos(sun),std::sin(sun));
    }
    std::vector<Copy> copies(){std::vector<Copy> r=packed(kit,b);std::fprintf(stderr,"rock: watchers' monastery %u, needle %.0f m, court at %.0f m, %d houses of cells, %d flights of stairs, %zu pieces\n",seed,top,court,cells,flights,r.size());return r;}
    // The court on the levelled top: a retaining ring, twelve watching stones, the bell house, and the hall under a steep roof on its lee side.
    void head(){
        double R=16;for(int i=0;i<24;++i)R=std::max(R,std::min(24.,radius(i*M_PI/12,court-1)+2.));const int n=28;for(int i=0;i<n;++i){const double a=2*M_PI*(i+.5)/n;const double x=tx+std::cos(a)*(R-1.4),z=tz+std::sin(a)*(R-1.4),low=std::min(rock->at(x,z),court-3)-5;b.at={x,0,z};b.yaw=std::atan2(std::cos(a),std::sin(a));
            const double w=M_PI*R/n+.15;b.loft(std::max(low,court-34),court,{0,0,w,2.6,.3},{0,0,w*.97,1.5,.2},Quarry);b.box(-w,w,court,court+1.05,.5,1.1,Ashlar);b.box(-w,w,court+1.05,court+1.25,.35,1.25,Granite);b.at={};b.yaw=0;}
        b.drum(tx,tz,court-1.4,court+.05,R-.6,R-.6,Slab);
        for(int i=0;i<12;++i){const double a=i*M_PI/6;b.at={tx+std::cos(a)*R*.70,court,tz+std::sin(a)*R*.70};b.yaw=std::atan2(std::cos(a),std::sin(a));const double h=i%3?d.of(1.7,2.4):d.of(3.3,4.2);b.loft(-.3,h,{0,0,.75,.42,.12},{0,.1,.5,.3,.12},Quarry);b.at={};b.yaw=0;}
        b.loft(court,court+15,{tx,tz,3.1,3.1,.5},{tx,tz,2.5,2.5,.4},Ashlar);b.box(tx-3,tx+3,court+15,court+15.6,tz-3,tz+3,Granite);for(int e:{-1,1})for(int o:{-1,1})b.rod({tx+e*2.2,court+15.5,tz+o*2.2},{tx+e*2.2,court+19,tz+o*2.2},.28,Timber);b.loft(court+18.9,court+24,{tx,tz,3.5,3.5,.1},{tx,tz,.12,.12,.05},SheetSlate);
        b.loft(court+16.4,court+18.1,{tx,tz,1.0,1.0,.99},{tx,tz,.45,.45,.44},Bronze);for(int e:{-1,1})Houses2::hood(b,{tx+e*1.8,court+18.4,tz},.2);b.box(tx-.7,tx+.7,court,court+2.3,tz+2.95,tz+3.2,Dark);
        for(int i=0;i<4;++i){const double a=i*M_PI/2+.5;lamp({tx+std::cos(a)*R*.86,court,tz+std::sin(a)*R*.86},1.5);}                // low lamps: nobody wants light in his eyes up here
    }
    // Cells against the rock: a shelf on corbels round the needle, houses of one to three storeys with their backs in the stone.
    void ledge(double mid,double y,int i){
        const double reach=1.5-.13*i;std::vector<P> p;P last{1e9,0,0};for(double a=mid-reach;a<mid+reach;a+=.01){if(radius(a,y)<3)continue;const P q=on(a,y);if((q-last).size()>7.5){p.push_back(q);last=q;}}
        for(size_t k=0;k+1<p.size();++k){
            const P t=p[k+1]-p[k],m=(p[k]+p[k+1])*.5;const double w=t.size();if(w>16)continue;P out=P{t.z,0,-t.x}.unit();if(out.dot({m.x-tx,0,m.z-tz})<0)out=out*-1.;const double spin=std::atan2(-out.x,-out.z);b.at=m;b.yaw=spin;
            b.box(-w/2-.4,w/2+.4,-.55,0,-6.4,3,Slab);b.box(-w/2-.4,w/2+.4,0,.95,-6.3,-5.85,Ashlar);b.box(-w/2-.4,w/2+.4,.95,1.1,-6.4,-5.75,Granite);
            for(int e:{-1,1})b.loft(-7.4,-.5,{e*w*.27,1.6,.55,.6,.1},{e*w*.27,-2.6,.65,3.7,.1},Quarry);if(k%2==0)Houses2::hood(b,{0,2.5,-5.7},.15),b.rod({0,.9,-6.05},{0,2.6,-6.05},.05,Dark),b.rod({0,2.58,-6.05},{0,2.6,-5.7},.04,Dark);
            const bool built=d.odds(.86);if(built){rock->holes.push_back({m+out*-2.6+P{0,5.5,0},b.turn({1,0,0}),{0,1,0},b.turn({0,0,1}),{w/2+.1,5.6,4.6}});b.at={};b.yaw=0;const P c=m-out*1.6;house(kit,b,{c.x,y,c.z},spin,w-.1,d.of(6.8,8.),3.4*(1+int(d.of(.2,2.8))),i<2?0:2,seed);++cells;}
            else {b.arch(0,1.4,0,4.4,w/2,1,w/2-1.,3.4,Kit::Round,Quarry);}
            b.at={};b.yaw=0;
        }
    }
    // The way up: flights round the needle from the ice to the court, cut into the stone where it leans and laid on corbels where it falls away.
    void stairs(double from){
        double a=from,y=std::max(3.,g.at(tx+std::cos(a)*rock->half*.7,tz+std::sin(a)*rock->half*.7)+2);const double way=d.odds(.5)?1:-1;int k=0;P p=on(a,y,.4);
        while(y<court-1&&k<900){const double r=std::max(6.,radius(a,y));a+=way*1.65/r;const bool rest=k%9==8;y+=rest?0:1.02;const P q=on(a,std::min(y,court),.4);const P t{q.x-p.x,0,q.z-p.z};const double l=t.size();if(l<9&&l>.2){
                const double h0=p.y,h1=q.y;b.at={p.x,0,p.z};b.yaw=std::atan2(-t.z,t.x);const double s=b.turn({0,0,1}).dot({p.x-tx,0,p.z-tz})>0?1:-1;const int m=std::max(1,int(std::lround((h1-h0)/.17)));
                for(int i=0;i<m;++i)b.box(l*i/m-.03,l*(i+1)/m+.03,h0+(h1-h0)*(i+1)/m-.6,h0+(h1-h0)*(i+1)/m,std::min(-s*2.4,s*1.3),std::max(-s*2.4,s*1.3),Slab);
                b.box(-.05,l+.05,h0-.2,std::max(h0,h1)+.95,std::min(s*1.25,s*1.55),std::max(s*1.25,s*1.55),k%5?Quarry:Ashlar);if(k%2==0)b.loft(h0-3.1,h0-.3,{l/2,-s*1.4,.3,.4,.05},{l/2,-s*.2,.36,1.5,.05},Quarry);
                rock->holes.push_back({{(p.x+q.x)/2,h0+1.6,(p.z+q.z)/2},b.turn({1,0,0}),{0,1,0},b.turn({0,0,1}),{l/2+.1,1.5,1.5}});b.at={};b.yaw=0;if(k%9==8)lamp({q.x,q.y,q.z},2.3),++flights;}
            p=q;++k;}
    }
    // The hoist: a beam house that leans out from the court, ropes down to the ice, a landing with sheds and sledges.
    void hoist(double a){
        const P o{std::cos(a),0,std::sin(a)};const double r=std::max(12.,radius(a,court-2)),far=std::max(r+7,radius(a,15.)+9);b.at={tx,court,tz};b.yaw=std::atan2(-o.z,o.x);
        for(int e:{-1,1}){b.box(r-9,far+1.5,2.6,3.5,e*1.8-.35,e*1.8+.35,Timber);b.rod({r-1,-7,e*1.8},{far-1,2.7,e*1.8},.4,Timber);}b.loft(3.4,7.2,{r-1,0,6,3,.05},{r-1,0,5.2,.3,.05},SheetSlate);b.box(r-6,r+3.4,0,3.4,-2.6,2.6,Timber);b.box(r+3.35,r+3.45,1.1,2.3,-1.2,1.2,Pane);Houses2::hood(b,{far,2.2,0},.22);
        const double low=g.at(tx+o.x*far,tz+o.z*far)-court;for(int e:{-1,1})b.rod({far,low+3,e*.5},{far,3,e*.5},.07,Dark);const double y=low*d.of(.3,.7);b.box(far-1.7,far+1.7,y,y+.25,-1.4,1.4,Timber);for(int e:{-1,1})b.rod({far+e*1.5,y+.2,0},{far,y+3,0},.05,Dark);b.box(far-.9,far+.9,y+.25,y+1.5,-.8,.8,SheetOchre);
        b.drum(far,0,low-1,low+.7,7,7,Quarry);b.drum(far,0,low+.7,low+.9,7.3,7.3,Granite);b.at={};b.yaw=0;for(int e:{-1,1}){const P c{tx+o.x*(far+15)-o.z*e*9,0,tz+o.z*(far+15)+o.x*e*9};const double h=g.at(c.x,c.z);house(kit,b,{c.x,h+.8,c.z},std::atan2(o.x,o.z),d.of(7,10),7.5,3.4,2,seed);++cells;b.drum(c.x,c.z,h-2,h+.8,7.2,7.2,Quarry);}
        lamp({tx+o.x*(far+5),low+court+.8,tz+o.z*(far+5)},3.4);
    }
    // Where the way begins: two pillars and a line of lamp posts across the ice, for those who come on foot in the dark half of the year.
    void gate(double a){const P o{std::cos(a),0,std::sin(a)};const double r=std::max(20.,radius(a,3.)+6);for(int e:{-1,1}){const P c{tx+o.x*r-o.z*e*3,0,tz+o.z*r+o.x*e*3};const double h=at(c.x,c.z);b.loft(h-3,h+6.5,{c.x,c.z,1.2,1.2,.2},{c.x,c.z,.8,.8,.15},Quarry);b.loft(h+6.4,h+7.4,{c.x,c.z,1.2,1.2,.1},{c.x,c.z,.3,.3,.1},Granite);}
        for(int i=1;i<16;++i){const double q=r+i*17;const P c{tx+o.x*q+2.5*std::sin(i*1.3),0,tz+o.z*q+2.5*std::cos(i*1.7)};if(std::max(std::abs(c.x),std::abs(c.z))>(g.nx-1)*.5*g.step-20)break;lamp({c.x,at(c.x,c.z)-.4,c.z},3.);}}
};
}
