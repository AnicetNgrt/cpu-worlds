#pragma once
// THE EIGHT CULTURES, rough first form. What differs is what carries, how you enter, where life happens and how one storey sits on the next.
//   monolith  mass: leaning slabs of casts, gaps between them are the openings; you enter through one great portal (monolith.hpp)
//   neon      a few huge unlike legs carry plates, on the plates stand loose cells; the street runs on underneath, you climb to the first plate from outside
//   ring      closed rings on circles of round pillars, each storey a wider ring out of centre, no roof over the middle; you enter under the ring into the open middle
//   terrace   flared stems carry planted decks that step back up the slope; you walk up over the roofs of the others
//   vault     bays of thin masonry vaults, each storey smaller than the last, a lantern on top; the ground floor is one open hall
//   mast      leaning masts on stays, all bodies hang from them; the ground stays free, you come in over a gangway
//   rock      the rock carries, rooms are cut into it behind mouths of unequal size; outside stairs lead from mouth to mouth
//   ship      hulls of ribs and plates, keel down, keel up or standing on the stern; you enter where the plating is open
// One door for test groups and for towns: raise(site, plot). The plot's frame: front -z, x right, y = 0 its floor; nothing but stays and eaves leaves W x D.
#include "monolith.hpp"
namespace civ::styles {
struct Plot {int culture=0,kind=0;double W=16,D=14,H=12,x=0,z=0,spin=0;unsigned seed=1;};      // kind 0 house, 1 tower, 2 hall, 3 public building, 4 giant
struct Raise {
    Site& s;Plot q;Build b;Dice d;P at;double foot,X,Z,H;
    Raise(Site& s_,const Plot& p):s(s_),q(p),d(uint64_t(p.seed)*2654435761u+unsigned(p.culture)*977+3),X(p.W/2),Z(p.D/2),H(p.H){at=s.base(p.x,p.z,p.spin,Z);foot=s.under(at,p.spin,X,Z)[0]-at.y-1;}
    void done(const char* what){s.stand(b,what,at,q.spin,X,Z,H);}
    // ---- shared wall bays, 3 x 3 m, front z = 0. 0 a window, 1 a wide one, 2 a deep loggia with a door, 3 blank
    int bay(int mat,int v){
        static std::map<std::array<long,3>,int> made;int& m=made[{long(reinterpret_cast<std::intptr_t>(&s.kit)),mat,v}];if(m)return m-1;Build w;const int f=mat==Timber||mat==Brick?Timber:mat==Plate||mat==Concrete?Dark:Bronze;
        if(v<2){const double a=v?1.18:.55,lo=v?.55:.85,hi=v?2.6:2.35;w.box(-1.5,-a,0,3,0,.6,mat);w.box(a,1.5,0,3,0,.6,mat);w.box(-a,a,0,lo,0,.6,mat);w.box(-a,a,hi,3,0,.6,mat);w.box(-a-.06,a+.06,lo-.07,lo,-.07,.4,mat);for(double x:{-a,a-.06})w.box(x,x+.06,lo,hi,.28,.38,f);for(double y:{lo,hi-.06})w.box(-a,a,y,y+.06,.28,.38,f);if(v)w.box(-.03,.03,lo,hi,.28,.38,f);
            if(v){glass(w,-a+.06,-.03,lo+.06,hi-.06,.33,1,Rooms::Living,-1.7,3.4,0);glass(w,.03,a-.06,lo+.06,hi-.06,.33,1,Rooms::Living,-1.7,3.4,0);}else glass(w,-a+.06,a-.06,lo+.06,hi-.06,.33,1,Rooms::Sleep,-1.7,3.4,0);}
        else if(v==2){w.box(-1.5,1.5,-.2,0,0,2,mat);w.box(-1.5,1.5,0,3,1.9,2.2,mat);w.box(-1.5,1.5,2.72,3,0,2,mat);w.box(-1.5,-1.38,0,2.72,0,2,mat);w.box(1.38,1.5,0,2.72,0,2,mat);w.box(-1.38,1.38,0,.12,.02,.1,mat);w.box(-1.38,1.38,1.0,1.06,.03,.09,f);for(int i=0;i<13;++i)w.box(-1.3+.21*i,-1.28+.21*i,.12,1.,.05,.07,f);w.box(-1.1,-.25,.02,2.15,1.84,1.9,Timber);w.box(.1,1.2,.7,2.2,1.82,1.9,f);glass(w,.15,1.15,.75,2.15,1.80,1,Rooms::Kitchen,-1.7,3.4,0);}
        else{w.box(-1.5,1.5,0,3,0,.6,mat);w.box(.5,1.1,2.1,2.5,-.03,.02,Dark);}
        m=s.kit.lib.f.add(w.take())+1;return m-1;
    }
    // A row of bays from a to e on a plane; k quarter turns of the frame round (cx, cz); far: how far the plane lies in front of that middle
    void row(double cx,double cz,int k,double half,double far,double y,double h,int mat,std::array<double,4> odds){
        const int n=std::max(1,int(std::lround(2*half/3)));const double w=2*half/n;for(int i=0;i<n;++i){double t=d.of(0,1);int v=3;for(int j=0;j<4;++j){t-=odds[size_t(j)];if(t<=0){v=j;break;}}const P p=Site::turn({-half+w*(i+.5),0,-far},k*M_PI/2);b.place(bay(mat,v),{cx+p.x,y,cz+p.z},k*M_PI/2,w/3,h/3,1,unsigned(d.next()));}
    }
    void block(double cx,double cz,double hx,double hz,double y,int n,double h,int mat,std::array<double,4> odds,int sides=15){
        const double t=odds[2]>0?2.1:.55;if(hx>t&&hz>t)b.box(cx-hx+t,cx+hx-t,y,y+n*h,cz-hz+t,cz+hz-t,mat);for(int j=0;j<n;++j)for(int k=0;k<4;++k)if(sides>>k&1)row(cx,cz,k,k%2?hz:hx,k%2?hx:hz,y+j*h,h,mat,odds);else b.box(cx+(k==1?-hx:k==3?hx-t:-hx),cx+(k==1?-hx+t:hx),y+j*h,y+(j+1)*h,cz+(k==0?-hz:k==2?hz-t:-hz),cz+(k==0?-hz+t:hz),mat);
        b.box(cx-hx+.05,cx+hx-.05,y+n*h-.02,y+n*h+.18,cz-hz+.05,cz+hz-.05,mat);
    }
    // Steps from a to c, w wide, with a solid string under them and a rail.
    void flight(P a,P c,double w,int mat){
        const P e=c-a;const double run=sure::hypot(e.x,e.z);const int n=std::max(1,int(std::ceil(std::abs(e.y)/.175)));const double spin=std::atan2(-e.z,e.x);for(int i=0;i<n;++i){const P m=a+e*((i+.5)/n);b.put(Box,{m.x,a.y+e.y*(i+1.)/n-.09,m.z},{run/n/2+.02,.09,w/2},mat,spin);}
        const P u{e.x/run,0,e.z/run},o{-u.z,0,u.x};for(int s_:{-1,1}){const P r=o*(s_*(w/2-.04));b.rod(a+r+P{0,1,0},c+r+P{0,1,0},.03,Dark);for(int i=0;i<=int(run/1.6);++i){const P m=a+e*(i*1.6/run);b.rod(m+r,m+r+P{0,1,0},.02,Dark);}Solid& g=b.put(Box,(a+c)*.5+r-P{0,.28,0},{e.size()/2,.16,.08},mat);const P v=e.unit();g.u=b.turn(v);g.w=b.turn(o);g.v=g.w.cross(g.u);}
    }
    // A loft whose sections stand upright, along x: a, e = {z, y, half width, half height, cut corners}
    void along(double x0,double x1,Sec a,Sec e,int m){const double M=std::max({a.hx,e.hx,a.hz,e.hz})+std::max(std::abs(a.x-e.x),std::abs(a.z-e.z))/2;Solid& g=b.put(Loft,{(x0+x1)/2,(a.z+e.z)/2,(a.x+e.x)/2},{M,(x1-x0)/2,M},m);g.v=b.turn({1,0,0});g.u=b.turn({0,0,1});g.w={0,1,0};const double v[8]={(a.hx+e.hx)/2/M,(a.hz+e.hz)/2/M,(e.hx-a.hx)/2/M,(e.hz-a.hz)/2/M,(e.x-a.x)/2/M,(e.z-a.z)/2/M,(a.cut+e.cut)/2/M,(e.cut-a.cut)/2/M};std::copy(v,v+8,g.s);}

    // ======== 2 NEON STACK
    int cell(int v){                                               // one dwelling, 3.1 x 2.8 x 6 m, front z = 0; it was lifted in whole and can be taken out again
        static std::map<std::array<long,2>,int> made;int& m=made[{long(reinterpret_cast<std::intptr_t>(&s.kit)),v}];if(m)return m-1;Build w;const int c=v==0?Concrete:v==1?Plate:v==2?White:Rust;w.box(-1.55,1.55,0,.16,0,6,c);w.box(-1.55,1.55,2.64,2.8,0,6,c);w.box(-1.55,-1.41,.16,2.64,0,6,c);w.box(1.41,1.55,.16,2.64,0,6,c);w.box(-1.41,1.41,.16,2.64,1.0,6,c);
        w.box(-1.41,1.41,.16,.75,.35,.45,Dark);for(double x:{-1.41,-.03,1.35})w.box(x,x+.06,.75,2.64,.35,.45,Dark);if(v!=3){glass(w,-1.35,-.03,.75,2.6,.40,1,Rooms::Living,-1.7,3.4,.16);glass(w,.03,1.35,.75,2.6,.40,1,Rooms::Living,-1.7,3.4,.16);}else{w.box(-1.4,.2,.75,2.6,.38,.42,Rust);glass(w,.26,1.35,.75,2.6,.40,1,Rooms::Kitchen,-1.7,3.4,.16);}
        w.box(.5,1.3,.1,.7,-.42,.0,v==1?White:Plate);w.drum(.9,-.44,.18,.62,.02,.02,Dark);w.pipe({{1.2,.4,-.2},{1.62,.4,-.2},{1.62,2.9,-.2}},.05,Dark,.12);m=s.kit.lib.f.add(w.take())+1;return m-1;
    }
    void neon(){
        const bool small=q.kind==0;const double clear=small?3.6:q.kind==1?11:8;struct Leg{double x,z,hx,hz,top;};std::vector<Leg> leg;const int nl=small?2:q.kind==1?3:4;
        for(int i=0;i<nl;++i){const double hx=(small?.7:1.6)*d.of(.8,1.7),hz=(small?1.0:2.2)*d.of(.8,1.8);const double x=-X+hx+(2*X-2*hx)*(i+d.of(.1,.55))/nl,z=(i%2?1:-1)*Z*d.of(.25,.7);leg.push_back({x,z,hx,hz,H*d.of(.72,1.12)});}
        for(const Leg& l:leg){b.box(l.x-l.hx-.8,l.x+l.hx+.8,foot,.35,l.z-l.hz-.8,l.z+l.hz+.8,Concrete);double y=0;while(y<l.top-.1){const double t=std::min(l.top,y+d.of(5,9)),o=d.of(-.06,.06);b.box(l.x-l.hx+o,l.x+l.hx+o,y,t-.05,l.z-l.hz,l.z+l.hz,Concrete);b.box(l.x-l.hx+.15,l.x+l.hx-.15,t-.08,t,l.z-l.hz+.15,l.z+l.hz-.15,Dark);y=t;}for(int i=0;i<(small?2:5);++i){const double x=l.x+l.hx*d.of(-.8,.8);b.rod({x,.1,l.z-l.hz-.18},{x,l.top*d.of(.5,1),l.z-l.hz-.18},d.of(.05,.16),i%2?Rust:Dark);}}
        double y=clear;int i=0;while(y<H-4){                          // plates at uneven heights, none over the outline of the one below
            const int n=small?1:1+int(d.of(0,3.2));const double hx=X*d.of(.55,.98),hz=Z*d.of(.55,.95),cx=(X-hx)*d.of(-1,1),cz=(Z-hz)*d.of(-1,1),t=small?.35:d.of(.6,1.1);b.box(cx-hx,cx+hx,y-t,y,cz-hz,cz+hz,Concrete);b.box(cx-hx+.3,cx+hx-.3,y-t-.35,y-t,cz-hz*.6,cz-hz*.6+.5,Dark);
            for(const Leg& l:leg)for(int e:{-1,1}){const double ex=std::clamp(l.x+e*(l.hx+d.of(2.5,5)),cx-hx+.3,cx+hx-.3);if(l.top>y&&std::abs(ex-l.x)>l.hx+1)b.rod({l.x+e*l.hx*.9,y-t-std::abs(ex-l.x)*.9,l.z},{ex,y-t,l.z},small?.10:.26,Rust);}
            for(int k:{0,2,1,3}){const double half=k%2?hz:hx,far=k%2?hx:hz;const int m=int(2*half/3.3);for(int j=0;j<n;++j){const int gap=int(d.of(0,m));for(int c=0;c<m;++c){if(c==gap||d.odds(.10)||(k%2&&(c==0||c==m-1)))continue;const double out=d.odds(.2)?d.of(.6,1.9):d.of(-1.1,-.1);const P p=Site::turn({-half+3.3*(c+.5)+(2*half-3.3*m)/2,0,-far-out},k*M_PI/2);const double u=d.of(0,1);b.place(cell(u<.45?0:u<.75?1:u<.9?2:3),{cx+p.x,y+2.95*j+.02,cz+p.z},k*M_PI/2,1,1,std::min(1.,(far+out)/6.2),unsigned(d.next()));}}
                const P r=Site::turn({0,0,-far+.05},k*M_PI/2);(void)r;}
            const double in=std::max(1.,std::min(hx,hz)-5);b.box(cx-std::max(1.,hx-5),cx+std::max(1.,hx-5),y,y+2.95*n+.2,cz-in,cz+in,Dark);y+=2.95*n+(small?.6:d.of(1.6,4.2));++i;
        }
        {double a=leg[0].x,z=leg[0].z;const double t=H*.98;for(int k=0;k<(small?3:8);++k){const double px=d.of(-.7,.7)*X,pz=d.of(-.6,.6)*Z,h=d.of(3,9)*(small?.4:1);b.rod({px,y-4,pz},{px,y+h,pz},.12,Rust);b.rod({px,y+h*.8,pz},{a,y+h*.8,z},.08,Rust);a=px;z=pz;}b.drum(X*.3,-Z*.2,y-1,y+2.2,1.5,1.5,Plate);b.drum(X*.3+3.2,-Z*.2,y-1,y+1.4,1.2,1.2,Rust);if(!small){const double cx=leg[0].x;b.rod({cx,t,z},{cx,t+13,z},.3,Rust);b.rod({cx-7,t+12,z},{cx+17,t+12,z},.22,Rust);b.rod({cx+13,t+12,z},{cx+13,t+2,z},.03,Dark);Houses2::beacon(b,{cx,t+13.5,z},.22);}}      // never finished
        const double fx=-X*.55;flight({fx,0,-Z-1.6},{fx+clear*1.45,clear,-Z-1.6},small?1.1:2.4,Plate);b.box(fx+clear*1.45-.1,fx+clear*1.45+2.6,clear-.2,clear,-Z-2.9,-Z+Z*.6,Plate);b.rod({fx+clear*1.45+2.2,foot,-Z-1.6},{fx+clear*1.45+2.2,clear-.2,-Z-1.6},.18,Rust);
        for(int k=0;k<(small?2:6);++k)lampAt(b,{leg[size_t(k)%leg.size()].x+(k/int(leg.size())?.8:-.8),3.2,leg[size_t(k)%leg.size()].z-leg[size_t(k)%leg.size()].hz},.5,.13);done("stack");
    }
    // ======== 3 RING
    int arcade(){static std::map<HouseKit*,int> made;int& m=made[&s.kit];if(m)return m-1;Build w;w.arch(0,.3,1.7,3.4,1.6,.3,1.18,1.18,Kit::Round,White);for(int e:{-1,1}){w.drum(e*1.6,.3,.12,1.7,.27,.27,White);w.box(e*1.6-.36,e*1.6+.36,1.55,1.72,-.06,.66,White);w.box(e*1.6-.36,e*1.6+.36,0,.14,-.06,.66,White);}w.box(-1.3,1.3,.92,.98,.27,.33,Bronze);for(int i=0;i<9;++i)w.box(-1.2+.3*i,-1.18+.3*i,.0,.94,.29,.31,Bronze);m=s.kit.lib.f.add(w.take())+1;return m-1;}
    void round(double cx,double cz,double R,double y,double wide,bool rooms){      // one storey: a floor ring, an arcade all round, rooms behind it, open middle
        b.ring(cx,cz,y-.45,y,R+.35,R+.35,wide+.7,White);const int n=std::max(8,int(std::lround(2*M_PI*R/3.25)));const double w=2*M_PI*R/n;for(int i=0;i<n;++i){const double a=2*M_PI*i/n,sn=sure::sin(a),cs=sure::cos(a);b.place(arcade(),{cx-sn*R,y,cz-cs*R},a,w/3.2,1,1,unsigned(d.next()));if(rooms){const double r=R-1.9;b.place(bay(Pale,i%3==1?1:0),{cx-sn*r,y,cz-cs*r},a,w*r/R/3*1.03,3.4/3,.8,unsigned(d.next()));}}
        b.ring(cx,cz,y,y+3.4,R-2.25,R-2.25,std::max(.4,wide-2.4),Pale);
    }
    // The tower of the ring people is no stack: one street of rooms climbs as an open spiral round an empty middle; every turn stands on the pillars of the one below. It ends broken off, ready to go on.
    void spiral(){
        const double R=std::min(X,Z)-.7,wide=std::min(R*.52,5.2),rise=12.5,foot0=5;const int n=std::max(12,int(std::lround(2*M_PI*R/3.3)));const double step=rise/n,w=2*M_PI*R/n;const int all=std::max(n,int((H-foot0-3.6)/step));
        for(int i=0;i<all;++i){const double a=2*M_PI*i/n,sn=sure::sin(a),cs=sure::cos(a),y=foot0+step*i;const auto at_=[&](double r){return P{-sn*r,0,-cs*r};};const double in=R-wide,half=w/2+.06;
            P c=at_(R-wide/2);b.put(Box,{c.x,y-.25,c.z},{half,.25,wide/2+.3},White,a);b.place(arcade(),{-sn*R,y,-cs*R},a,w/3.2,1,1,unsigned(d.next()));
            const double r=R-1.9;b.place(bay(Pale,i%3==1?1:0),{-sn*r,y,-cs*r},a,w*r/R/3*1.03,3.3/3,.8,unsigned(d.next()));c=at_(in+.25);b.put(Box,{c.x,y+1.65,c.z},{in/R*w/2+.08,1.65,.15},Pale,a);
            c=at_(R-wide/2);b.put(Box,{c.x,y+3.5,c.z},{half,.16,wide/2+.35},White,a);                    // roof: the way up runs on it
            const P rail=at_(R+.1);b.put(Box,{rail.x,y+4.05,rail.z},{half,.42,.06},White,a);
            if(i%2==0){const double below=i<n?0:y-rise+3.6;for(double q:{R-.45,in+.5}){const P o=at_(q);b.drum(o.x,o.z,i<n?foot:below,y-.45,i<n?.62:.34,i<n?.62:.34,White);if(i<n)b.drum(o.x,o.z,foot,.3,1.0,1.0,White);}}}
        {const int k=int(foot0/.18);const double a0=-2*M_PI/n*2;for(int i=0;i<k;++i){const double a=a0-(k-i)*.062;b.put(Box,{-sure::sin(a)*(R-1.4),.18*(i+1)-.07,-sure::cos(a)*(R-1.4)},{.2,.07,1.2},Pale,a);}}
        for(int k=0;k<4;++k){const double a=M_PI*k/2+.4;lampAt(b,{(R-1)*sure::sin(a),2.2,(R-1)*sure::cos(a)},.4);}done("open spiral");
    }
    void circle(){
        if(q.kind==1){spiral();return;}
        const double R0=std::min(X,Z)-.6;const bool tower=q.kind==1;const double wide=std::min(R0*(tower?.55:.34),6.),clear=q.kind==0?2.9:tower?9:q.kind==3?12:8;double R=q.kind==0?R0:R0*.60,y=clear,cx=0,cz=0;const int legs=q.kind==0?8:tower?6:std::max(10,int(R0*.8));const double pr=q.kind==0?.32:tower?1.3:.85;
        if(tower)R=R0*.45;for(int i=0;i<legs;++i){const double a=2*M_PI*(i+.5)/legs,r=R-(tower?std::min(wide,R*.55):wide)*.5;const double px=cx+r*sure::sin(a),pz=cz+r*sure::cos(a);b.drum(px,pz,foot,.25,pr*1.5,pr*1.5,White);b.drum(px,pz,.25,y-1.6*pr-.4,pr,pr,White);b.flare(px,pz,y-1.6*pr-.5,y-.4,pr,pr*2,pr*2,false,White);}
        int i=0;while(y<H-3.2||!i){round(cx,cz,R,y,std::min(wide,R*.55),true);y+=3.4;++i;if(y>=H-3.2)break;                    // the next ring, out of centre; between some lies an open storey on pillars
            const double r=tower?R0*std::min(1.,(.42+.58*std::pow(y/H,1.6))*d.of(.97,1.03)):std::min(R0,R*d.of(1.22,1.38));      // it widens upwards: every ring reaches further out than the one that carries it
           const double o=tower?std::max(0.,R0-r)*.9:std::max(0.,R0-r)*.95,a=d.of(0,2*M_PI);const double nx=tower?o*sure::sin(a)*.4:o*sure::sin(a),nz=tower?o*sure::cos(a)*.4:o*sure::cos(a);if(tower?i==3:i%3==0){const double gap=tower?d.of(7,9):2.6;b.ring(cx,cz,y-.45,y,R+.35,R+.35,wide+.7,White);const double rr=std::min(R,r)-(tower?std::min(wide,R*.55):wide)*.45;for(int k=0;k<legs;++k){const double t=2*M_PI*k/legs;b.drum((cx+nx)/2+rr*sure::sin(t),(cz+nz)/2+rr*sure::cos(t),y,y+gap,pr*.55,pr*.55,White);}y+=gap;}cx=nx;cz=nz;R=r;}
        b.ring(cx,cz,y-.02,y+.30,R+.5,R+.5,std::min(wide,R*.55)+.9,White);const double rs=std::min(wide,R*.55);
        {const double r=std::max(1.6,std::min(3.2,R0-wide-1.2));const int n=int(clear/.18);for(int k=0;k<n;++k){const double a=k*.24;b.put(Box,{r*.55*sure::sin(a),.18*(k+1)-.07,r*.55*sure::cos(a)},{.24+r*.03,.07,r*.45},Pale,a);}b.drum(0,0,foot,clear+1,.28,.28,White);}      // up in the open middle
        for(int k=0;k<4;++k){const double a=M_PI*k/2+.4,r=R0-wide*.5;lampAt(b,{r*sure::sin(a),2.2,r*sure::cos(a)},.4);}done("ring");
    }
    // ======== 4 TERRACE GARDENERS
    void stem(double x,double z,double y0,double y1,double r,double pad,int m=Lime){const double k=std::max(y0+.3,y1-pad*1.1);b.drum(x,z,y0,k+.05,r,r,m);b.flare(x,z,k,y1,r,pad,pad,false,m);}
    void garden(double x0,double x1,double y,double z0,double z1){b.box(x0,x1,y,y+.55,z0,z0+.14,Lime);b.box(x0,x1,y,y+.55,z1-.14,z1,Lime);b.box(x0,x0+.14,y,y+.55,z0,z1,Lime);b.box(x1-.14,x1,y,y+.55,z0,z1,Lime);b.box(x0+.1,x1-.1,y,y+.44,z0+.1,z1-.1,Earth);b.bed(x0+.2,x1-.2,y+.45,z0+.2,z1-.2,.8,4,.7,.8,true,true);}
    void decks(){
        if(q.kind==1){                                              // a tree of plates: three stems, round decks at all heights, a small round house on each
            const P st[3]={{-X*.22,0,-Z*.1},{X*.25,0,-Z*.22},{X*.02,0,Z*.3}};for(int i=0;i<3;++i)b.drum(st[i].x,st[i].z,foot,H*(.72+.14*i),1.15,1.15,Lime);double y=6;int i=0;while(y<H){const P c=st[i%3];const double r=std::min(X,Z)*d.of(.42,.62)*(1-.25*y/H);const double a=std::atan2(c.x,c.z)+d.of(-.5,.5),px=c.x+r*.35*sure::sin(a),pz=c.z+r*.35*sure::cos(a);if(y<H*(.72+.14*(i%3))+1){b.flare(c.x,c.z,y-2.6,y-.3,1.15,r*.7,r*.7,false,Lime);b.drum(px,pz,y-.35,y,r,r,Lime);b.ring(px,pz,y,y+.55,r,r,.16,Lime);b.ring(px,pz,y,y+.42,r-.14,r-.14,1.1,Earth);for(int k=0;k<6;++k){const double t=k*M_PI/3;b.bed(px+(r-.7)*sure::sin(t)-1,px+(r-.7)*sure::sin(t)+1,y+.44,pz+(r-.7)*sure::cos(t)-.45,pz+(r-.7)*sure::cos(t)+.45,.6,3,.7,.8,true,true);}
                    const double h=r*.50;const int n=8;for(int k=0;k<n;++k){const double t=2*M_PI*k/n;b.place(bay(Timber,k%3?1:0),{px-h*sure::sin(t),y,pz-h*sure::cos(t)},t,2*h*std::tan(M_PI/n)/3,.95,.5,unsigned(d.next()));}b.drum(px,pz,y,y+2.8,h-.3,h-.3,Timber);b.drum(px,pz,y+2.85,y+3.1,h+.9,h+.9,Timber);b.drum(px,pz,y+3.1,y+3.25,h+.5,h+.5,Earth);}y+=d.of(2.3,3.8);++i;}
            for(int k=0;k<int(H*.9/.19);++k){const double a=k*.2;b.put(Box,{st[0].x+1.75*sure::sin(a),.19*k,st[0].z+1.75*sure::cos(a)},{.2,.05,.62},Timber,a);}done("tree of decks");return;}
        const int n=std::max(1,int(H/3.9));const double step=std::min(4.6,(2*Z-7)/std::max(1,n-1));for(int j=0;j<=n;++j){              // deck j is the roof of floor j-1; every floor lies further back
            const double y=j*3.9,z0=-Z+j*step,z1=Z,hx=X*(1-.05*j)-(j%2?1.2:0),cx=(j%2?1:-1)*X*.04*j;if(z1-z0<3)break;if(j){b.box(cx-hx,cx+hx,y-.38,y,z0-1.6,z1,Lime);const int m=std::max(2,int(2*hx/6)),r=std::max(1,int((z1-z0)/7));for(int i=0;i<m;++i)for(int k=0;k<r;++k)stem(cx-hx+2*hx*(i+.5)/m,z0+.4+(z1-z0-1)*(k+.1)/r,j==1?foot:y-3.9,y-.36,.26,2.3);}
            if(j<n){const double in=2.6;const double w=hx-1.4;b.box(cx-w+.5,cx+w-.5,y,y+3.5,z0+in+.6,z1,Pale);row(cx,z0+in,0,w,0,y,3.5,Timber,{.15,.6,.25,0});row(cx,(z0+in+z1)/2,1,(z1-z0-in)/2,w,y,3.5,Pale,{.4,.2,0,.4});row(cx,(z0+in+z1)/2,3,(z1-z0-in)/2,w,y,3.5,Pale,{.4,.2,0,.4});}
            if(j){double x=cx-hx;while(x<cx+hx-1){const double w=std::min(cx+hx-x,d.of(2.5,6));if(d.odds(.82))garden(x,x+w-.3,y,z0-1.6,z0-1.6+d.of(1.,1.7));else for(double u=x;u<x+w-.3;u+=.18)b.box(u,u+.03,y,y+1.,z0-1.55,z0-1.52,Timber);x+=w;}const double sx=(j%2?1:-1)*(X-1.0);flight({sx,y-3.9,z0-1.2-step},{sx,y,z0-1.2+(step<3.5?3.5-step:0)},1.5,Lime);}
        }
        {const double y=n*3.9,z=Z-3.4;for(int i=0;i<4;++i)for(int k:{-1,1})b.rod({-X*.6+i*X*.4,y,z+k*2.4},{-X*.6+i*X*.4,y+3.1+k*.35,z+k*2.4},.09,Timber);for(int i=0;i<6;++i){Solid& g=b.put(Box,{-X*.6+.5+i*X*.225,y+3.2,z},{X*.105,.03,3},Indigo);const P v=P{0,.14,1}.unit();g.w=b.turn(v);g.v=b.turn(P{0,1,-.14}.unit());}}      // a light roof that catches sun and rain
        done("terraces");
    }
    // ======== 5 VAULT
    void vaults(){
        const double g=q.kind==0?4.2:5.6,rise=g*.40,line=q.kind==0?2.3:q.kind==3?6.5:3.4,st=line+rise+.75;int nx=std::max(1,int(2*X/g)),nz=std::max(1,int(2*Z/g));double y=0,cx=0,cz=0;int j=0;const int m0=Brick;
        while(nx>0&&nz>0&&(y<H-st*.6||!j)){const double hx=nx*g/2,hz=nz*g/2,p=j?.38:.52;for(int i=0;i<=nx;++i)for(int k=0;k<=nz;++k){const double x=cx-hx+i*g,z=cz-hz+k*g;b.box(x-p,x+p,j?y:foot,y+line,z-p,z+p,m0);b.box(x-p-.12,x+p+.12,y+line-.28,y+line,z-p-.12,z+p+.12,Ashlar);}
            for(int i=0;i<nx;++i)for(int k=0;k<nz;++k){const double x=cx-hx+(i+.5)*g,z=cz-hz+(k+.5)*g;const bool last=i==nx-1&&j==0&&nx>2;if(last){for(int e:{-1,1}){b.arch(x,z+e*g/2,y+line,y+st-.35,g/2,.3,g/2-p,rise,Kit::Round,m0);b.arch(x+e*g/2,z,y+line,y+st-.35,g/2,.3,g/2-p,rise,Kit::Round,m0,M_PI/2);}continue;}      // the last bay stands open: here they will go on building
                b.groin(x,z,y+line,y+st,g/2,g/2,g/2-p,rise,g/2-p,rise,m0);const bool inner=j>0||k>0;if(inner){const double r=g/2-p;const bool edge=k==0||j>0;if(edge&&(k==0||k==nz-1||i==0||i==nx-1)){b.box(x-r+.4,x+r-.4,y,y+line+rise*.6,z-r+.7,z+r-.7,White);for(int f=0;f<4;++f)if((f==0&&k==0)||(f==2&&k==nz-1)||(f==1&&i==0)||(f==3&&i==nx-1))row(x,z,f,r,r-.15,y,line,White,{.45,.25,.0,.3});}}}
            y+=st;b.box(cx-hx-p-.15,cx+hx+p+.15,y-.12,y+.02,cz-hz-p-.15,cz+hz+p+.15,Ashlar);const int ox=nx,oz=nz;const double wasx=cx,wasz=cz;nx-=q.kind==1?0:nx>4?2:1;nz-=q.kind==1?0:1;if(q.kind==1&&y>H*.72)break;cz+=(oz-nz)*g/2;cx+=(ox-nx)*g/2*(d.odds(.5)?1:-1)*(ox-nx>1?0:1);++j;if(nx<1||nz<1){nx=ox;nz=oz;break;}
            if(oz>nz)for(int k=0;k<ox;++k){Solid& v=b.put(Cylinder,{wasx-hx+(k+.5)*g,y-.05,wasz-hz+g*.5},{g*.43,g*.46,.72},White);v.v=b.turn({0,0,1});v.u=b.turn({1,0,0});v.w={0,1,0};}}      // where the next storey stands back, the vaults below show their shallow white backs
        nx=std::max(1,nx);nz=std::max(1,nz);const double R=std::min({nx*g/2,nz*g/2,q.kind==3?9.:4.5});b.ring(cx,cz,y,y+R*.55,R,R,.5,m0);for(int k=0;k<12;++k){const double a=2*M_PI*k/12;b.put(Box,{cx+R*sure::sin(a),y+R*.27,cz+R*sure::cos(a)},{.32,R*.27,.5},Ashlar,a);}b.dome(cx,cz,y+R*.5,y+R*.5+R*.90,R+.2,R*.95,.3,White);{const double t=y+R*1.38,r=R*.24;for(int k=0;k<8;++k){const double a=2*M_PI*k/8;b.drum(cx+r*sure::sin(a),cz+r*sure::cos(a),t,t+r*1.6,.10,.10,Ashlar);}b.dome(cx,cz,t+r*1.5,t+r*2.6,r*1.25,r*1.15,.12,Copper);}      // lantern: light falls through the crown
        for(int k:{-1,1})lampAt(b,{k*g*.5,2.3,-std::max(1,int(2*Z/g))*g/2-.5},.3);done("vaults");
    }
    // ======== 6 MAST
    void hung(P c,double len,double w,double h,double a,P hook,int storeys){      // a body with a keel, on six cables from the hook
        const double yaw=b.yaw;const P was=b.at;const P k=b.turn(hook-c);b.at=was+b.turn(c);b.yaw=yaw+a;const double l=len/2,kd=h*.38;along(-l*.62,l*.62,{0,-kd/2,w/2*.55,kd/2,kd*.42},{0,-kd/2,w/2*.55,kd/2,kd*.42},Plate);for(int e:{-1,1})along(e<0?-l:l*.62,e<0?-l*.62:l,e<0?Sec{0,-.1,w*.12,.12,.05}:Sec{0,-kd/2,w/2*.55,kd/2,kd*.42},e<0?Sec{0,-kd/2,w/2*.55,kd/2,kd*.42}:Sec{0,-.1,w*.12,.12,.05},Plate);
        for(int j=0;j<storeys;++j){const double L=l*(.84-.13*j),y=j*2.9;b.box(-L-.5,L+.5,y-.12,y+.06,-w/2-.45,w/2+.45,Timber);block(0,0,L,w/2,y+.06,1,2.75,White,{.3,.6,0,.1});for(int e:{-1,1}){b.rod({-L-.4,y+1.1,e*(w/2+.4)},{L+.4,y+1.1,e*(w/2+.4)},.025,Dark);for(int i=0;i<=int(L);++i)b.rod({-L+i*2.,y,e*(w/2+.4)},{-L+i*2.,y+1.1,e*(w/2+.4)},.018,Dark);}}
        const double top=storeys*2.9;Solid& r=b.put(Oval,{0,top,0},{l*.86,h*.16,w*.56},Cloth);(void)r;const double c_=sure::cos(-b.yaw),s_=sure::sin(-b.yaw);const P loc{k.x*c_+k.z*s_,k.y,k.z*c_-k.x*s_};for(double x:{-.72,0.,.72})for(int e:{-1,1}){const P f{x*l*.95,.0,e*(w/2+.42)};b.rod(f,loc,.045,Dark);b.put(Oval,f,{.14,.14,.14},Bronze);}b.at=was;b.yaw=yaw;
    }
    void masts(){
        const int n=q.kind==0?1:q.kind==1?1:q.kind==2?2:3;std::vector<P> tops,feet;for(int i=0;i<n;++i){const double x=n==1?-X*.25:-X*.6+1.2*X*i/(n-1);const P f{x,0,(i%2?-1:1)*Z*.25},t{x*(n==1?-.4:.72)+d.of(-1,1),H*(1-.14*(i%2)),(i%2?1:-1)*Z*.12};const double r=q.kind==0?.22:.55+.008*H;b.drum(f.x,f.z,foot,.6,r*3.2,r*3.2,Granite);b.put(Oval,{f.x,.7,f.z},{r*1.3,r*1.1,r*1.3},Bronze);const P m=f+(t-f)*.55;b.rod(f+P{0,.7,0},m,r,Rust);b.rod(m,t,r*.72,Rust);for(int k=1;k<6;++k){const P p=f+(t-f)*(k/6.);b.put(Cylinder,p,{r*1.35,.12,r*1.35},Dark);}Houses2::beacon(b,t+P{0,.6,0},.16);
            for(int e:{-1,1})for(int k:{-1,1}){const P a{e*X*.98,.35,k*Z*.95};if(n>1&&((i==0&&e>0)||(i==n-1&&e<0)))continue;b.rod(t,a,.06+.0006*H,Dark);b.rod(f+(t-f)*.62,a,.045,Dark);b.loft(foot,.5,{a.x-e*.5,a.z-k*.4,1.2,1.0},{a.x-e*.3,a.z-k*.2,.7,.6},Concrete);}tops.push_back(t);feet.push_back(f);}
        for(int i=1;i<n;++i)b.tube(tops[size_t(i-1)],(tops[size_t(i-1)]+tops[size_t(i)])*.5-P{0,H*.12,0},tops[size_t(i)],.10,Dark);
        const int bodies=q.kind==0?1:q.kind==1?4:q.kind==2?3:5;std::vector<P> in;for(int i=0;i<bodies;++i){const size_t k=size_t(i%n);const P t=tops[k],f=feet[k];double y=q.kind==0?H*.34:q.kind==1?H*(.15+.19*i):H*(.16+.13*((i*2)%bodies));const double u=y/H,side=(i%2?1:-1);const double len=q.kind==0?std::min(2*X*.62,11.):std::min(2*X*.5,d.of(13,20)),w=q.kind==0?4.4:d.of(5,6.6);P c=f+(t-f)*u;c.y=y;const double a=n==1&&q.kind==1?i*1.35:d.of(-.25,.25);c=c+P{0,0,side*(w*.5+1.4)};if(q.kind==2)c.x=X*(-.45+.45*i),c.z=(i%2?.2:-.25)*Z;const P hook=f+(t-f)*std::min(.99,u+(q.kind==1?.22:.45));hung(c,len,w,5,a,q.kind==2&&i==1?(tops[0]+tops[1])*.5-P{0,H*.06,0}:hook,q.kind==0?1:1+(i%2));in.push_back(c);}
        for(size_t i=1;i<in.size();++i){const P a=in[i-1],c=in[i];if((c-a).size()<30&&std::abs(c.y-a.y)>.5)flight(a+P{0,.1,0},c+P{0,.1,0},1.0,Timber);}
        {const P c=in[0];const double run=std::min(X*.9,c.y*1.5);const P a{c.x-run-2,0,-Z+1.2};flight(a,{c.x-1,c.y,c.z-2.6},1.3,Timber);}      // the only way in: a gangway that can be hauled up
        for(int i=0;i<(q.kind==0?1:3);++i){const double x=-X*.55+i*X*.55;Solid& g=b.put(Box,{x,3.1,-Z*.55},{2.6,.012,1.9},i%2?Saffron:Wool);const P u=P{1,.22*(i%2?1:-1),0}.unit();g.u=b.turn(u);g.v=b.turn(P{0,0,1}.cross(u));g.w=b.turn({0,0,1});for(int e:{-1,1})for(int k:{-1,1})b.rod({x+e*2.55,foot,-Z*.55+k*1.8},{x+e*2.55,3.1+e*.56*(i%2?1:-1),-Z*.55+k*1.8},.05,Timber);}      // what the free ground is for
        done("masts");
    }
    // ======== 7 ROCK. STAND-IN: on open ground the rock is ours; in a town the cliff of the land has to take its place
    // On a real slope nothing is put in front of the hill: every storey is cut where the hillside reaches its floor, and the land is opened only there.
    bool into(){
        const auto land=[&](double x,double z){const P p=Site::turn({x,0,z},q.spin);return s.r.g.at(at.x+p.x,at.z+p.z)-at.y;};if(!std::isnan(s.level)||(land(0,Z)-land(0,-Z))/(2*Z)<.25)return false;
        std::vector<std::array<double,3>> sill;double x=-X;while(x<X-2.5){double w=std::min(X-x,d.of(4.2,8.5)*(q.kind==0?.8:1));if(X-x-w<3)w=X-x;const double cx=x+w/2,top=H*(.55+.5*sure::sin(M_PI*(cx+X)/(2*X)))*d.of(.7,1.1);double y=d.of(-.6,1.4);
            while(y<top){const double h=d.of(4.2,7.2);double z=-Z-10;while(z<Z+70&&land(cx,z)<y+.4)z+=.5;if(z>=Z+70)break;if(d.odds(.16)){y+=h;continue;}      // here the rock was bad: left as it is
                const double r=std::min(w*.38,h*.36)*d.of(.6,1),rise=r*d.of(.8,1.3),deep=4,o=(w/2-r-.4)*d.of(-.6,.6),line=y+std::max(.5,(h-1-rise)*d.of(.35,.6)),t=std::min(y+h,line+rise+.9),face=z-d.of(.2,1.1),back=z+deep+std::max(3.,h/std::max(.3,(land(cx,z+12)-land(cx,z))/12))*.8;
                b.arch(cx+o,face+deep/2,line,t,r+.4,deep/2,r,rise,Kit::Rise,Rock);const double lo=std::min(y,land(cx,face-1)-1.5);b.box(x,x+w,lo,y,face,back,Rock);b.box(x,cx+o-r,y,line+.01,face,face+deep,Rock);b.box(cx+o+r,x+w,y,line+.01,face,face+deep,Rock);b.box(x,cx+o-r-.39,line,t,face,face+deep,Rock);b.box(cx+o+r+.39,x+w,line,t,face,face+deep,Rock);
                b.box(x,x+w,y,t,face+deep-.01,back,Rock);b.loft(t-.02,t+d.of(.5,1.8),{cx,(face+back)/2,w/2,(back-face)/2,.4},{cx+d.of(-.4,.4),(face+back)/2+.8,w/2-d.of(.2,.9),(back-face)/2-d.of(.4,1.2),.9},Rock);      // the ledge over the mouth, worn
                b.box(cx+o-r,cx+o+r,y,y+.12,face+.1,face+deep,Slab);if(r>1.2){const int m=std::max(1,int(2*r/3));for(int k=0;k<m;++k)b.place(bay(Pale,k%2?1:0),{cx+o-r+2*r*(k+.5)/m,y+.1,face+deep-.62},0,2*r/m/3,std::min(1.1,(line-y+rise*.35)/3),1,unsigned(d.next()));}else b.box(cx+o-.6,cx+o+.6,y+.1,y+2.1,face+deep-.1,face+deep,Timber);
                if(y>2)b.box(cx+o-r,cx+o+r,y+.1,y+1.05,face+.15,face+.45,Rock);if(d.odds(.5))Houses2::hood(b,{cx+o,line+rise*.35,face+1.4},.12);sill.push_back({cx+o,y,face});
                const P mid=Site::turn({cx,0,face+deep/2-.6},q.spin),ax=Site::turn({1,0,0},q.spin);s.q.pads.push_back({at.x+mid.x,at.z+mid.z,ax.x,ax.z,w/2-.05,deep/2+.6,at.y+y-.1});y+=h;}
            x+=w;}
        std::sort(sill.begin(),sill.end(),[](const auto& a,const auto& c){return a[1]<c[1];});P from{-X*.5,land(-X*.5,-Z-6),-Z-6};for(const auto& e:sill){const P to{e[0],e[1],e[2]-.9};const double run=sure::hypot(to.x-from.x,to.z-from.z),up=to.y-from.y;if(up<1.5||run<1.3*up||run>5*up)continue;flight(from,to,1.2,Rock);b.box(to.x-1.2,to.x+1.2,to.y-.3,to.y,to.z-.7,to.z+1.2,Rock);from=to;}
        s.stand(b,"cut into the slope",at,q.spin,X,Z,H,false);return true;
    }
    void carved(){
        if(into())return;
        double x=-X;int col=0;std::vector<std::array<double,3>> sill;while(x<X-2.5){double w=std::min(X-x,d.of(4.5,10)*(q.kind==0?.75:1));if(X-x-w<3)w=X-x;const double cx=x+w/2;double y=0,z=-Z+d.of(0,1.2);const double top=H*(.62+.5*sure::sin(M_PI*(cx+X)/(2*X)))*d.of(.85,1.1);int j=0;
            b.box(x,x+w,foot,.02,z-.3,Z,Rock);while(y<top-3){const double h=std::min(top-y,d.of(4,8.5)*(j?1:1.15)),r=std::min(w*.40,h*.36)*d.of(.55,1),rise=r*d.of(.8,1.3),line=y+std::max(.4,(h-rise)*d.of(.25,.5)),deep=4;const double o=(w/2-r)*d.of(-.6,.6);
                // a block with a mouth: two sides, the arch over it, the room's back wall
                b.arch(cx+o,z+deep/2,line,std::min(y+h,line+rise+.9),r+.4,deep/2,r,rise,Kit::Rise,Rock);b.box(x,cx+o-r,y,line+.01,z,z+deep,Rock);b.box(cx+o+r,x+w,y,line+.01,z,z+deep,Rock);const double t=std::min(y+h,line+rise+.9);b.box(x,cx+o-r-.39,line,t,z,z+deep,Rock);b.box(cx+o+r+.39,x+w,line,t,z,z+deep,Rock);b.box(x,x+w,t-.01,y+h,z,z+deep,Rock);b.box(x,x+w,y,y+h,z+deep-.01,Z,Rock);
                b.box(cx+o-r,cx+o+r,y-.05,y+.12,z+.1,z+deep,Slab);if(r>1.3){const int m=std::max(1,int(2*r/3));for(int k=0;k<m;++k)b.place(bay(Pale,k%2?1:0),{cx+o-r+2*r*(k+.5)/m,y+.1,z+deep-.62},0,2*r/m/3,std::min(1.1,(line-y+rise*.35)/3),1,unsigned(d.next()));}else b.box(cx+o-.6,cx+o+.6,y+.1,y+2.1,z+deep-.1,z+deep,Timber);
                if(y>0){b.box(cx+o-r,cx+o+r,y+.1,y+1.05,z+.15,z+.45,Rock);}if(d.odds(.5))Houses2::hood(b,{cx+o,line+rise*.35,z+1.4},.12);sill.push_back({cx+o,y,z});
                {Solid& g=b.put(Box,{cx,y+h-.4,z-.12},{w*.42,d.of(.5,1.4),d.of(.2,.6)},Rock,d.of(-.12,.12));(void)g;}y+=h;z+=d.of(.4,1.9);++j;}
            // above the last room the rock ends as weather made it
            {const double k=d.odds(.3)?d.of(.14,.26)*H:d.of(.03,.10)*H,lean=d.of(-.5,.5)*k;b.loft(y-.1,y+k*.55,{cx,(z+Z)/2,w/2+.4,(Z-z)/2,.9},{cx+lean*.5,(z+Z)/2+1,w*.34,(Z-z)*.30,w*.14},Rock);b.loft(y+k*.55-.1,y+k,{cx+lean*.5,(z+Z)/2+1,w*.34,(Z-z)*.30,w*.14},{cx+lean,(z+Z)/2+1.5,w*.07,(Z-z)*.06,.1},Rock);} x+=w;++col;}
        for(int e:{-1,1})b.loft(foot,H*.42,{e*(X+1.0),Z*.1,2.8,Z*.9,1.2},{e*(X-1.2),Z*.3,1.2,Z*.6,.6},Rock);b.loft(foot,H*.8,{0,Z+1,X,2.6,1},{0,Z-1.2,X*.6,1.2,.8},Rock);
        std::sort(sill.begin(),sill.end(),[](const auto& a,const auto& c){return a[1]<c[1];});P at_{-X*.8,0,-Z-1.4};for(size_t i=0;i<sill.size();++i)if(sill[i][1]>1&&sill[i][1]<H*.75){const P to{sill[i][0],sill[i][1],sill[i][2]-.9};const double run=sure::hypot(to.x-at_.x,to.z-at_.z);if(run<1.3*(to.y-at_.y)||run>4*(to.y-at_.y)+3)continue;flight(at_,to,1.2,Rock);b.box(to.x-1.2,to.x+1.2,to.y-.3,to.y,to.z-.7,to.z+1.2,Rock);at_=to;}done("carved rock");
    }
    // ======== 8 SHIP
    void ship(){
        const double L=X,w=Z*.86;
        if(q.kind==0){                                              // an old boat keel up on a low wall: a roof with ribs
            const double wall=2.4,h=H-wall;block(0,0,L*.66,w*.62,0,1,wall,Plate,{.4,.2,.0,.4});b.box(-L*.70,L*.70,foot,0,-w*.68,w*.68,Quarry);const int n=6;for(int i=0;i<n;++i){const double a=double(i)/n,c=double(i+1)/n,f=std::sqrt(1-a*a*.92),g=std::sqrt(1-c*c*.92),lap=.05;along(-L*.60*(1-.1*a),L*.45,{0,wall+h*(a+c)/2,w*(f+g)/2*.95+lap,h/n/2+.02,.02},{0,wall+h*(a+c)/2,w*(f+g)/2+lap,h/n/2+.02,.02},i%3==1?Rust:Plate);along(L*.45,L*(1-.10*a),{0,wall+h*(a+c)/2,w*(f+g)/2+lap,h/n/2+.02,.02},{0,wall+h*(a+c)/2+.2,w*.06,h/n/2+.02,.02},i%3==1?Rust:Plate);}
            b.box(-L*.62,L*.92,H-.1,H+.22,-.12,.12,Rust);for(double x=-L*.55;x<L*.45;x+=1.8)for(int e:{-1,1})b.tube({x,wall,e*(w+.12)},{x,H*.98,e*(w*.95+.12)},{x,H+.1,0},.07,Rust);b.box(-.75,.75,.02,2.1,-w*.62-.08,-w*.62,Rust);b.drum(-L*.3,w*.2,H-.8,H+1.4,.25,.25,Dark);done("hull, keel up");return;}
        if(q.kind==1){                                              // a hull stood on its stern: the bow is the top, decks have become walls
            const int n=9;const double r=std::min(X,Z);for(int i=0;i<n;++i){const double a=double(i)/n,c=double(i+1)/n;const auto k=[](double t){return t<.35?.82+.18*t/.35:std::sqrt(std::max(.004,1-sure::hypot((t-.35)/.655,0)*(t-.35)/.655));};const double f=r*.78*k(a),g=r*.78*k(c);b.loft(a*H,c*H-.04,{0,0,f,f*.62,f*.36},{0,0,g,g*.62,g*.36},i%4==2?Rust:Plate);b.loft(c*H-.16,c*H,{0,0,g+.18,g*.62+.18,g*.36},{0,0,g+.18,g*.62+.18,g*.36},Rust);const double y=a*H+.5;if(i<n-2)for(int j=0;j<int(H/n/3.1);++j)for(int e:{0,2}){const double hz=(f*.62+(g-f)*.62*(j+.5)*3.1/(H/n))-.02,hw=g*.60;row(0,0,e,hw,hz+.10,y+3.1*j,2.9,Plate,{.4,.35,.0,.25});}}
            for(int e:{-1,1}){b.loft(foot,H*.62,{e*r*.9,r*.2,.35,r*.7},{e*r*.70,r*.1,.2,.4},Rust);b.rod({e*r*.95,0,-r*.8},{e*r*.6,H*.4,-r*.3},.28,Rust);}b.rod({0,H*.98,0},{0,H+7,0},.12,Dark);Houses2::beacon(b,{0,H+7.3,0},.2);b.box(-r*.95,r*.95,foot,.6,-r*.8,r*.8,Concrete);b.box(-1.6,1.6,.6,4.4,-r*.55,-r*.40,Dark);flight({-1,0,-r*.8-1.4},{-1,.6,-r*.8+.2},3,Plate);done("hull on its stern");return;}
        // keel down in a cradle: the plating is off amidships and shows the decks; the bow points one way
        const double keel=q.kind==3?3.4:2.4,h=H*.46;const int decks_=std::max(2,int((h-1)/3));const auto skin_=[&](double z,double L_,double dir,bool open){const double yaw=b.yaw;const P was=b.at;b.at=was+b.turn({0,0,z});if(dir<0)b.yaw=yaw+M_PI;const double W_=q.kind==3?w*.42:w*.80;const int n=5;
            for(int i=0;i<n;++i){const double a=double(i)/n,c=double(i+1)/n,y=keel+h*(a+c)/2,hy=h/n/2+.03,f=W_*std::pow(a+.12,.42),g=W_*std::pow(c+.02,.42),m=(f+g)/2+.05*(i%2);const int mt=i%3==2?Rust:Plate;const bool gap=open&&i>0;along(-L_*.98,-L_*.55,{0,y,m*.72,hy,.02},{0,y,m,hy,.02},mt);if(!gap)along(-L_*.55,L_*.42,{0,y,m,hy,.02},{0,y,m,hy,.02},mt);else along(L_*.18,L_*.42,{0,y,m,hy,.02},{0,y,m,hy,.02},mt);const double e=.74+.25*c;along(L_*.42,L_*e,{0,y,m,hy,.02},{0,y,W_*.05,hy,.02},mt);}
            for(double x=-L_*.9;x<L_*.42;x+=3)for(int e:{-1,1})b.tube({x,keel,0},{x,keel+h*.12,e*W_*1.12},{x,keel+h+(x>-L_*.55&&x<L_*.18&&open?1.6:.1),e*(W_*1.02+.12)},.15,Rust);b.box(-L_*.96,L_*.74,keel-.4,keel+.3,-.3,.3,Rust);
            if(open)for(int j=0;j<decks_;++j){const double y=keel+1.+j*(h-1)/decks_;b.box(-L_*.56,L_*.19,y-.2,y,-W_*.95,W_*.95,Plate);block(-L_*.185,0,L_*.35,W_*.95-(j?1.4:2.6),y,1,(h-1)/decks_-.2,White,{.25,.35,.0,.4});}
            for(double x=-L_*.8;x<L_*.7;x+=L_*.3){b.box(x-.9,x+.9,foot,keel-.35,-1.1,1.1,Concrete);for(int e:{-1,1})b.rod({x,foot,e*W_*1.25},{x,keel+h*.34,e*W_*.78},.22,Timber);}
            const double y=keel+h;double x0=-L_*.80,x1=-L_*.05;int j=0;for(double t=y;t<H-2.8;t+=3.1){block((x0+x1)/2,0,(x1-x0)/2,W_*(.72-.09*j),t+.02,1,3.05,White,{.3,.5,.0,.2});b.box(x0-.7,x1+.9,t+3.05,t+3.2,-W_*(.72-.09*j)-.5,W_*(.72-.09*j)+.5,Plate);x0+=1.2;x1-=(x1-x0)*.16;++j;}b.rod({L_*.2,y,0},{L_*.16,H*1.12,0},.2,Rust);b.rod({L_*.16,H*1.1,0},{L_*.9,y+.3,0},.04,Dark);b.rod({L_*.16,H*1.1,0},{-L_*.3,H*.9,0},.04,Dark);b.yaw=yaw;b.at=was;};
        if(q.kind==3){skin_(-w*.52,L,1,true);skin_(w*.52,L*.86,1,false);b.box(-L*.6,L*.1,keel+h-.25,keel+h,-w*.35,w*.35,Plate);}else skin_(0,L,q.seed%2?1:-1,true);
        const double W_=q.kind==3?w*.94:w*.80;flight({-L*.2-7,0,-W_-2.2},{-L*.2,keel+1,-W_-2.2},1.8,Plate);b.box(-L*.2-.2,-L*.2+2.2,keel+.8,keel+1,-W_-3.1,-W_*.6,Plate);for(int k:{-1,0,1})lampAt(b,{L*.3*k,keel+1.8,-W_-.15},.6,.12);done("hull in a cradle");
    }
};
inline void raise(Site& s,const Plot& p){
    if(p.culture==Monolith_){Mono m(s);const double X=p.W/2,Z=p.D/2;switch(p.kind){case 0:m.court(p.x,p.z,p.spin,X,Z,p.H);break;case 1:m.buttressed(p.x,p.z,p.spin,X,Z,p.H);break;case 2:m.bar(p.x,p.z,p.spin,X,Z,p.H,.17);break;case 3:m.gate(p.x,p.z,p.spin,X,Z,p.H);break;default:m.giant(p.x,p.z,p.spin,X,Z,p.H);}return;}
    Raise r(s,p);switch(p.culture){case Neon:r.neon();break;case Ring:r.circle();break;case Terrace:r.decks();break;case Vault:r.vaults();break;case Mast:r.masts();break;case Rock_:r.carved();break;default:r.ship();}
}
// ---- five buildings and one piece of street of each culture, for one picture from the same place in the same light
inline void group(Site& s){
    static const std::vector<Plot> set[Cultures]={
        {{0,4,96,28,64,-6,52,.02},{0,3,34,18,34,50,8,-.05},{0,2,58,20,22,-50,14,.03},{0,0,24,22,8,32,-34,0},{0,0,22,20,7,-34,-32,.04}},
        {{1,1,24,20,72,-8,30,0},{1,2,40,24,38,-52,18,.06},{1,1,20,20,54,34,14,-.08},{1,0,12,11,15,-26,-24,.1},{1,0,11,12,18,22,-28,-.1}},
        {{2,3,56,56,24,6,42,0},{2,1,24,24,58,-52,22,0},{2,2,38,38,17,56,8,0},{2,0,17,17,9,-30,-30,.3},{2,0,15,15,6,26,-34,.7}},
        {{3,3,64,36,31,0,44,0},{3,1,30,30,46,54,10,0},{3,2,40,26,16,-56,14,.10},{3,0,17,15,8,-26,-30,.05},{3,0,15,14,8,24,-32,-.08}},
        {{4,3,46,40,40,0,42,0},{4,1,14,14,46,-46,20,0},{4,2,46,18,14,50,12,-.05},{4,0,13,13,10,-24,-30,.04},{4,0,17,9,9,24,-32,-.05}},
        {{5,3,74,34,62,2,42,0},{5,1,34,30,54,-58,12,0},{5,2,50,26,38,54,8,0},{5,0,18,14,14,-20,-32,.1},{5,0,18,14,16,28,-34,-.2}},
        {{6,3,70,26,42,0,48,0},{6,2,40,20,26,-52,16,.12},{6,2,36,20,30,52,14,-.12},{6,0,17,13,11,-28,-30,.05},{6,0,15,12,9,28,-32,-.08}},
        {{7,3,86,34,34,0,48,.03},{7,1,24,22,58,56,14,0},{7,2,54,18,26,-46,12,-.10},{7,0,18,9,7,-20,-30,.25},{7,0,16,8,6.5,26,-34,-.2}}};
    const int c=s.r.culture;
    switch(c){                                                    // the way through the quarter is laid out as differently as the houses
    case Monolith_:s.road({{4,0,-240},{0,0,-50},{0,0,30}},12);break;
    case Neon:s.road({{-90,0,-10},{-30,0,-8},{8,0,-6},{40,0,-10},{90,0,2}},9);s.road({{14,0,-240},{2,0,-50},{8,0,-6}},5);break;
    case Ring:s.road({{10,0,-240},{2,0,-22},{6,0,14}},7);s.road({{-90,0,2},{-40,0,-6},{2,0,-16},{40,0,-16},{90,0,-10}},5);break;
    case Terrace:s.road({{-70,0,-60},{-10,0,-48},{44,0,-20},{8,0,-12},{-40,0,-8},{-86,0,20}},4);break;
    case Vault:s.road({{6,0,-240},{0,0,-60},{0,0,20}},8);s.road({{-90,0,-10},{90,0,-10}},6);break;
    case Mast:s.road({{-60,0,-70},{0,0,-20},{10,0,20}},3);break;
    case Rock_:s.road({{-90,0,-14},{-30,0,-16},{0,0,8},{40,0,-14},{90,0,-10}},5);break;
    default:s.road({{-90,0,-16},{90,0,-12}},14);}
    if(c==Neon){Raise r(s,{Neon,0,4,4,4,13,-2,0,77});for(int i=0;i<3;++i){const double x=-34+i*22;r.b.box(x-.8,x+.8,r.foot-2,11,-3,-1.4,Concrete);}r.b.box(-40,24,11,11.7,-5,1,Concrete);for(int e:{0,1}){r.b.rod({-40,12.8,-5.+6*e},{24,12.8,-5.+6*e},.05,Dark);for(int i=0;i<32;++i)r.b.rod({-40+i*2.,11.7,-5.+6*e},{-40+i*2.,12.8,-5.+6*e},.03,Dark);}s.stand(r.b,"walk over the street",r.at,0,.5,.5,13,false);}      // second street, on the level of the first plates
    if(c==Mast){Raise r(s,{Mast,0,4,4,4,6,-8,0,78});r.b.rod({-12,r.foot-1,-22},{-11,9,-22},.3,Rust);r.b.rod({14,r.foot-1,14},{13,9,14},.3,Rust);for(int e:{-1,1}){r.b.tube({-11+e*.7,8,-22},{1+e*.7,1.5,-4},{13+e*.7,8,14},.05,Dark);r.b.tube({-11+e*.7,6.9,-22},{1+e*.7,.4,-4},{13+e*.7,6.9,14},.06,Dark);}for(int i=0;i<90;++i){const double t=(i+.5)/90,u=1-t;const P p{u*u*-11+2*u*t*1+t*t*13,u*u*6.9+2*u*t*.4+t*t*6.9,u*u*-22+2*u*t*-4+t*t*14};r.b.put(Box,p,{.8,.03,.17},Timber,-.59);}s.stand(r.b,"footbridge",r.at,0,.5,.5,9,false);}
    unsigned k=1;for(Plot p:set[c]){p.seed=unsigned(s.r.seed)*131+k++;raise(s,p);}
}
}
