#pragma once
// SULPHUR WORKS (Vesper). Frame: y above the ground at the middle, x and z level. Hot gas comes out of the ground here and eats everything that
// touches it, so nothing stands on the ground but legs in clay boots. Hoods sit over the vents, clay flues climb from them to the cooling
// halls; there the gas turns to yellow sulphur, which is broken out, melted, cast in blocks and stacked. People live upwind, higher and apart.
#include "ground.hpp"
namespace civ::rock {
struct Sulphur {
    HouseKit& kit;Record g;unsigned seed;Dice d;Build b;int houses=0,vents=0,halls=0;double wind;
    struct Deck {P c;double hx,hz,yaw;};std::vector<Deck> deck;
    Sulphur(HouseKit& k,Record r,unsigned s):kit(k),g(std::move(r)),seed(s),d(s*1811ull+7){
        wind=d.of(0,2*M_PI);const int n=3+int(d.of(0,2.99));
        for(int i=0;i<n;++i){                                                                          // cooling halls in a loose arc over the gas field
            const double a=wind+M_PI+(i-(n-1)*.5)*d.of(.62,.9),r_=d.of(70,150);hall({std::cos(a)*r_,0,std::sin(a)*r_},a+M_PI/2+d.of(-.25,.25),d.of(24,44),d.of(10,14),d.of(17,34));}
        for(size_t i=0;i<deck.size();++i){const int m=3+int(d.of(0,3.5));for(int k_=0;k_<m;++k_){const double a=d.of(0,2*M_PI),q=d.of(34,82);vent({deck[i].c.x+q*std::cos(a),0,deck[i].c.z+q*std::sin(a)},deck[i]);}}
        for(size_t i=0;i+1<deck.size();++i)way(deck[i],deck[i+1]);
        quarter();yard();
    }
    std::vector<Copy> copies(){std::vector<Copy> r=packed(kit,b);std::fprintf(stderr,"rock: sulphur works %u, %d halls, %d vents, %d houses, %zu pieces\n",seed,halls,vents,houses,r.size());return r;}
    // A leg: slag stone in a boot of glazed clay, a collar where the boot ends; thick, because weight is high here.
    void leg(double x,double z,double top,double r){
        const double low=g.at(x,z);b.loft(low-4,low+3.2,{x,z,r*1.9,r*1.9,r*1.8},{x,z,r*1.35,r*1.35,r*1.3},Ceramic);b.ring(x,z,low+3,low+3.6,r*1.42,r*1.42,.35,Dark);b.loft(low+3.2,top,{x,z,r*1.15,r*1.15,r},{x,z,r*.85,r*.85,r*.8},Ashlar);
        b.loft(top-r*2.4,top,{x,z,r*.9,r*.9,r*.6},{x,z,r*2.1,r*2.1,r*.6},Granite);
    }
    // A cooling hall: a long vault on legs; cooling towers and cranes at its ends, chutes with frozen yellow drips along its side.
    void hall(P c,double yaw,double hx,double hz,double lift){
        ++halls;double top=-1e9;for(double u:{-1.,0.,1.})for(double v:{-1.,1.}){const double x=c.x+std::cos(yaw)*u*hx+std::sin(yaw)*v*hz,z=c.z-std::sin(yaw)*u*hx+std::cos(yaw)*v*hz;top=std::max(top,g.at(x,z));}const double y=top+lift;c.y=y;deck.push_back({c,hx,hz,yaw});
        const auto to=[&](double x,double z){return P{c.x+std::cos(yaw)*x+std::sin(yaw)*z,0,c.z-std::sin(yaw)*x+std::cos(yaw)*z};};
        const int n=std::max(2,int(hx/9));for(int i=0;i<=n;++i)for(int e:{-1,1}){const P q=to(-hx+3+2*(hx-3)*i/n,e*(hz-1.5));leg(q.x,q.z,y-2.6,1.5);}
        b.at=c;b.yaw=yaw;b.box(-hx-5,hx+5,-2.7,-1.1,-hz-4,hz+4,Granite);b.box(-hx-5.6,hx+5.6,-1.1,0,-hz-4.6,hz+4.6,Slab);
        const int m=std::max(3,int(2*hx/7.5));const double w=2*hx/m;for(int i=0;i<m;++i){const double x=-hx+w*(i+.5);                        // ribs with vaults between them, the shell of glazed tiles
            b.arch(x,0,0,hz+7.5,w/2-.35,hz,w/2-.9,1,Kit::Round,Brick);b.arch(x,0,0,hz+8.2,hz+.9,.8,hz-.4,hz,Kit::Round,Granite,M_PI/2);}
        const double crown=hz+7.5;for(int i=0;i<m;++i){const double x=-hx+w*(i+.5);b.box(x-w/2+.9,x+w/2-.9,crown-.4,crown+3.2,-1.7,1.7,i%2?Brick:Ashlar);for(int e:{-1,1})for(int k=0;k<3;++k)b.box(x-w/2+1.3,x+w/2-1.3,crown+.5+k*.8,crown+.62+k*.8,e*1.95-.35,e*1.95+.35,SheetBare);
            b.loft(crown+3.1,crown+4.9,{x,0,w/2-.7,2.5,.3},{x,0,w/2-.8,.5,.3},SheetSlate);for(int e:{-1,1}){b.loft(-1,crown*.62,{x-w/2,e*(hz+2.6),.8,2.4,.2},{x-w/2,e*(hz+.4),.65,.7,.2},Ashlar);b.box(x-w/2-1,x-w/2+1,crown*.62-.2,crown*.62+.5,e*(hz+.4)-1.1,e*(hz+.4)+1.1,Granite);
                if(d.odds(.6))b.loft(3.8,5.4+d.of(0,3),{x+d.of(-1,1),e*(hz+.05),1.6,.25,.2},{x+d.of(-1,1),e*(hz+.02),.4,.15,.1},Saffron);}}      // sulphur that has come through the wall
        for(int e:{-1,1}){b.box(-hx,hx,0,5.6,e>0?hz-.8:-hz,e>0?hz:-hz+.8,Brick);b.box(e>0?hx-1:-hx,e>0?hx:-hx+1,0,hz*.9+4,-hz+.5,hz-.5,Ashlar);for(int k=0;k<5;++k){const double z=(k-2)*hz*.36,h=2.4+1.6*(2-std::abs(k-2));b.box(e*hx-.08,e*hx+.08,2.2,2.2+h,z-.5,z+.5,Workpane);Rooms::glaze(b.all.back(),int(d.next()%100000),.5,h/2,1.2,Rooms::Craft,1,h);}
            for(int i=0;i<m;++i)if(d.odds(.7)){const double x=-hx+w*(i+.5);b.loft(1.2,3.6,{x,e*(hz+1.1),1,1.2,.2},{x,e*(hz+.3),1.3,.7,.2},Rust);
                if(d.odds(.7))for(int k=0;k<5;++k){const double X=x+d.of(-1,1),l=d.of(.8,3.6);b.loft(1.3-l,1.4,{X,e*(hz+1.5),.05,.05,.05},{X,e*(hz+1.5),.22,.2,.18},Saffron);}
                b.put(Oval,{x,.1,e*(hz+2.4)},{d.of(1,2.4),d.of(.3,1),d.of(.7,1.5)},Saffron);}}
        for(int e:{-1,1}){const double x=e*(hx+2.2),h=d.of(24,40);b.loft(0,h,{x,0,2.9,2.9,2.8},{x,0,1.7,1.7,1.65},Brick);for(double q=5;q<h;q+=6.5)b.ring(x,0,q,q+.6,2.95-1.2*q/h,2.95-1.2*q/h,.3,Rust);b.ring(x,0,h-.6,h+.8,2.0,2.0,.5,Granite);}
        for(double x=-hx;x<hx-1;x+=6)for(int e:{-1,1})b.place(kit.lib.rail,{x,0,e*(hz+4.4)},0,std::min(1.,(hx-x)/6),1,1);
        for(double x=-hx+4;x<hx;x+=13)for(int e:{-1,1}){b.rod({x,0,e*(hz+4)},{x,4.6,e*(hz+4)},.07,Dark);b.rod({x,4.55,e*(hz+4)},{x,4.8,e*(hz+3)},.04,Dark);Houses2::hood(b,{x,4.4,e*(hz+3)},.19);}
        b.at={};b.yaw=0;
    }
    // A vent: yellow crust in rings that grew one over the other, a clay hood on short legs above it, a flue on trestles up to its hall.
    void vent(P p,const Deck& to){
        for(const Deck& q:deck){const P o{p.x-q.c.x,0,p.z-q.c.z};const double u=std::abs(o.x*std::cos(q.yaw)-o.z*std::sin(q.yaw)),v=std::abs(o.x*std::sin(q.yaw)+o.z*std::cos(q.yaw));if(u<q.hx+10&&v<q.hz+10)return;}
        ++vents;const double y=g.at(p.x,p.z),R=d.of(3.4,6.5);for(int i=0;i<54;++i){const double a=d.of(0,2*M_PI),q_=std::sqrt(d.of(0,1)),r=R*(.5+2.6*q_),s=d.of(.9,3.1)*(1.25-.6*q_);const double X=p.x+r*std::cos(a),Z=p.z+r*std::sin(a);b.put(Oval,{X,g.at(X,Z),Z},{s,s*d.of(.2,.45),s*d.of(.6,1)},i%4?Saffron:Sinter,d.of(0,3));}
        for(int i=0;i<6;++i){const double a=i*M_PI/3;b.rod({p.x+R*1.05*std::cos(a),y-1,p.z+R*1.05*std::sin(a)},{p.x+R*.9*std::cos(a),y+3.2,p.z+R*.9*std::sin(a)},.34,Ceramic);}
        b.loft(y+2.6,y+3.4,{p.x,p.z,R*1.12,R*1.12,R*1.1},{p.x,p.z,R*1.1,R*1.1,R*1.08},Granite);b.loft(y+3.2,y+8.2,{p.x,p.z,R*1.05,R*1.05,R},{p.x,p.z,1.5,1.5,1.45},Ceramic);b.drum(p.x,p.z,y+8,y+9.6,1.35,1.35,Ceramic);
        const P o{p.x-to.c.x,0,p.z-to.c.z};const double u=o.x*std::cos(to.yaw)-o.z*std::sin(to.yaw),v=o.x*std::sin(to.yaw)+o.z*std::cos(to.yaw),U=std::clamp(u,-to.hx+3,to.hx-3),V=v>0?to.hz-.5:-to.hz+.5;
        const P end{to.c.x+std::cos(to.yaw)*U+std::sin(to.yaw)*V,to.c.y+7.2,to.c.z-std::sin(to.yaw)*U+std::cos(to.yaw)*V},from{p.x,y+9.4,p.z};
        b.pipe({from,from+P{0,1.6,0},end},1.05,Ceramic,1.6);const P run=end-from;const double l=std::hypot(run.x,run.z);const int n=std::max(1,int(l/11));
        for(int i=1;i<=n;++i){const double t=double(i)/(n+1);const P q=from+run*t+P{0,1.6*(1-t),0};b.drum(q.x,q.z,q.y-.55,q.y+.5,1.35,1.35,Dark);const double low=g.at(q.x,q.z);
            if(q.y-low>3)for(int e:{-1,1}){const P s=P{-run.z,0,run.x}.unit()*(e*(1.2+.10*(q.y-low)));b.rod({q.x+s.x,low-1,q.z+s.z},{q.x+s.x*.3,q.y-1,q.z+s.z*.3},.26,Rust);}}
    }
    // A covered way between two decks, on legs, closed on the side of the fumes.
    void way(const Deck& p,const Deck& q){
        const P a=p.c,e=q.c;const P t=P{e.x-a.x,0,e.z-a.z};const double l=t.size();const P f=t.unit();const double skip=std::min(p.hz,p.hx)+6,skip2=std::min(q.hz,q.hx)+6;if(l<skip+skip2+12)return;
        const int n=std::max(2,int((l-skip-skip2)/9));for(int i=0;i<n;++i){const double s0=skip+(l-skip-skip2)*i/n,s1=skip+(l-skip-skip2)*(i+1)/n,m=(s0+s1)/2,y=a.y+(e.y-a.y)*m/l;const P c=a+f*m;b.at={c.x,y,c.z};b.yaw=std::atan2(-f.z,f.x);const double w=(s1-s0)/2;
            b.box(-w-.05,w+.05,-.9,0,-2,2,Slab);b.box(-w,w,0,2.6,1.7,2,Brick);b.box(-w-.1,w+.1,2.9,3.15,-2.3,2.4,SheetSlate);for(int o:{-1,1})b.rod({o*w*.96,0,-1.8},{o*w*.96,3,-1.8},.09,Rust);if(i%2==0){b.rod({0,2.9,0},{0,2.6,0},.02,Dark);Houses2::hood(b,{0,2.45,0},.13);}
            b.at={};b.yaw=0;if(i%2==0)leg(c.x,c.z,y-.9,.9);}
    }
    // The town: upwind of the gas, on one broad vaulted deck, houses close together round a covered square.
    void quarter(){
        const double r=d.of(200,260),cx=std::cos(wind)*r,cz=std::sin(wind)*r,R=d.of(38,52);double top=-1e9;for(int i=0;i<12;++i)top=std::max(top,g.at(cx+R*std::cos(i*M_PI/6),cz+R*std::sin(i*M_PI/6)));const double y=top+d.of(9,16);
        b.drum(cx,cz,y-1.6,y,R,R,Slab);b.drum(cx,cz,y-3,y-1.5,R*.97,R*.97,Granite);const int n=int(2*M_PI*R/13);
        for(int k=0;k<2;++k){const double q=R*(k?.52:.90);const int m=k?n/2:n;for(int i=0;i<m;++i){const double a=2*M_PI*i/m;leg(cx+q*std::cos(a),cz+q*std::sin(a),y-2.9,1.5);}}
        for(int ring=0;ring<2;++ring){const double q=R-7-ring*15,arc=2*M_PI*q;for(double s=0;s<arc-6;){const double w=std::min(d.of(6,11),arc-s);if(w<5)break;const double a=(s+w/2)/q;s+=w+.4;if(!d.odds(ring?.72:.88))continue;const P out{std::cos(a),0,std::sin(a)};
            house(kit,b,{cx+q*out.x,y,cz+q*out.z},std::atan2(out.x,out.z)+(ring?M_PI:0),w-.3,8.6,3.4*(1+int(d.of(.2,3.3))),ring?2:4,seed);++houses;}}
        for(int i=0;i<n;++i){const double a=2*M_PI*i/n,q=2*M_PI*(i+1)/n;for(double h:{.55,1.1})b.rod({cx+(R-.3)*std::cos(a),y+h,cz+(R-.3)*std::sin(a)},{cx+(R-.3)*std::cos(q),y+h,cz+(R-.3)*std::sin(q)},.04,Dark);b.rod({cx+(R-14)*std::cos(a),y,cz+(R-14)*std::sin(a)},{cx+(R-14)*std::cos(a),y+4.2,cz+(R-14)*std::sin(a)},.07,Dark);Houses2::hood(b,{cx+(R-14)*std::cos(a),y+4.2,cz+(R-14)*std::sin(a)},.2);}
        std::fprintf(stderr,"rock: street 0 at %.0f %.0f %.0f, the town looks to %.2f %.2f\n",cx,y,cz,-std::cos(wind),-std::sin(wind));Deck town{{cx,y,cz},R,R,0};if(!deck.empty()){size_t near_=0;for(size_t i=1;i<deck.size();++i)if((deck[i].c-town.c).size()<(deck[near_].c-town.c).size())near_=i;way(town,deck[near_]);}
    }
    // The yard: cast blocks of sulphur, stacked with gaps, on a floor of slag beside the last hall.
    void yard(){
        if(deck.empty())return;const Deck& q=deck.back();const double a=std::atan2(q.c.z,q.c.x),x=q.c.x+std::cos(a)*(q.hx+48),z=q.c.z+std::sin(a)*(q.hx+48);double y=-1e9;for(double u:{-20.,20.})for(double v:{-14.,14.})y=std::max(y,g.at(x+u,z+v));y+=.6;
        b.box(x-25,x+25,y-6,y,z-17,z+17,Granite);for(int i=0;i<7;++i)for(int k=0;k<4;++k){const int h=int(d.of(0,4.6));for(int s=0;s<h;++s){const double X=x-20+i*6.6+d.of(-.2,.2),Z=z-12+k*8+d.of(-.2,.2),t=.12*s;b.loft(y+s*2.05,y+s*2.05+1.95,{X,Z,2.6-t,3.2-t,.25},{X,Z,2.5-t,3.1-t,.3},Saffron);}}
        for(int e:{-1,1}){b.rod({x+e*23,y,z-15},{x+e*23,y+12,z-15},.35,Rust);b.rod({x+e*23,y,z+15},{x+e*23,y+12,z+15},.35,Rust);b.box(x+e*23-.6,x+e*23+.6,y+11.8,y+13,z-16,z+16,Rust);}
        b.box(x-23,x+23,y+13,y+14.6,z-1.6,z+1.6,Rust);b.rod({x+6,y+13,z},{x+6,y+8,z},.06,Dark);
    }
};
}
