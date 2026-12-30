#pragma once
// The heart of a town: what stands round its market and its gate. New on 22 December 2026, built from the parts of civ/styles/fresh (real openings, floors, stairs, listed rooms), nothing from the older landmarks.
//   row     town houses wall to wall, 3 to 5 storeys, shop on the street, the stair behind it, one home a storey; backs to the yard
//   gate    a road passes through; guard rooms and toll window beside it, the toll hall above it, a watch and bell tower on one pier
//   inn     a front of town houses with a wagon gate, behind it a yard: stables below, rooms along a gallery above
//   store   the winter store: thick walls, small vents, a loading door on every floor under one hoist, the year over the door
//   hall    the covered market: a vaulted nave over two rows of columns, open aisles
//   yard    the land between and behind the houses: paved, walled, with a shed, beds, fuel, washing; steps to the house it belongs to
//   tower   the lantern tower on the highest place that both ends of the pass can see
//   stack   homes stacked up a slope: storeys = rows, low = depth of one row with its terrace (7.9 to 14.5 m; each row stands 3 m higher)
//   oldgate the first gate house, given up when it got too small
//   cairn   a heap of stones every traveller adds to, in a ring wall with open bays, an old tree beside it
// In a row `year` is a sum: 1, 2 a neighbour at its left, right end; 4 a gate to the yard behind; 8 its back stands in the slope; 16 a lantern on the front; 32 x (roof form + 1), 0: its own choice; 256 x wealth 1..3, 0: its own choice; 1024 a passage to the yard through the ground floor.
// In a yard `storeys` is its use, `low` the level of the house in front of it over its own, `year` a sum: 1 it belongs to the house in front; 2 a gate on the street; 4 a gate to the next yard behind.
// Frame: front -z, plot x -w/2..w/2, z 0..d, y = 0 the street. The gate's road runs along z through its middle. One line a building in PERI_CIV_HEARTFILE: KIND width depth storeys low year seed
// Masonry, vaults and little timber: hardly a tree grows on the pass (history: timber is traded from the valleys).
#if __has_include("civ/styles/fresh/door.hpp")
#include "civ/styles/fresh/door.hpp"
#else
#include "door.hpp"
#endif
#include <numeric>
namespace civ::town {
using namespace civ::fresh;
struct HeartOrder {std::string kind;double w=0,d=0;int storeys=3;double low=0;int year=0;unsigned seed=1;bool unlit=false;};
inline std::vector<HeartOrder> heartOrders(const std::string& file){
    std::ifstream f(file);if(!f){std::fprintf(stderr,"heart: cannot open %s\n",file.c_str());std::exit(9);}std::vector<HeartOrder> all;
    for(std::string l;std::getline(f,l);){if(l.empty()||l[0]=='#')continue;std::istringstream i(l);HeartOrder o;if(!(i>>o.kind>>o.w>>o.d>>o.storeys>>o.low>>o.year>>o.seed)){std::fprintf(stderr,"heart: bad line: %s\n",l.c_str());std::exit(9);}o.unlit=l.find(" unlit")!=std::string::npos;all.push_back(o);}return all;
}
struct Heart:Blocks {
    using Blocks::Blocks;
    using Holes=std::vector<Hole>;using Face=std::function<Holes(int side,int k)>;      // side 0 front, 1 right, 2 back, 3 left; along x for 0 and 2, along z for 1 and 3
    static constexpr double Up=3,Low=3.6,Back=1.05;
    // Storeys over one another with one stair, each flight over the last: their feet lie in one line, so every hole is roofed by the next flight.
    struct Tower {double x0,x1,z0,z1,th;std::vector<double> L;double top;bool left=false;double split=0;};      // L: floors; left: the stair runs along the left wall; split: where the cross wall stands (set by stack)
    double rise(const Tower& t,size_t k)const{return t.L[k+1]-t.L[k];}
    int cel=0;bool toGarden=false;                                  // a row on falling land: one more floor below the street, open to the valley; toGarden: its door lies level with the land there
    void stack(Tower& t,const Face& f,const std::function<int(int,int)>& m,int sides=15,bool cross=true){
        double len=0;for(size_t k=0;k+1<t.L.size();++k)len=std::max(len,run(rise(t,k)));const double zs=t.z1-t.th-Back-len,a=t.x0+t.th,c=t.x1-t.th,xs=t.left?a+.5:c-.5;t.split=zs-1.05;
        for(size_t k=0;k<t.L.size();++k){const double y=t.L[k],e=k+1<t.L.size()?t.L[k+1]:t.top;const int i=int(k);const double y0=k?y-.25:y<0?y-.72:-.6;
            if(sides&1)wall(t.x0,t.x1,t.z0+t.th/2,t.th,y0,e-.25,f(0,i),m(0,i));if(sides&4)wall(t.x0,t.x1,t.z1-t.th/2,t.th,y0,e-.25,f(2,i),m(2,i));
            for(int s:{1,3})if(sides&(1<<s)){In g(b,{s==1?t.x1-t.th/2:t.x0+t.th/2,0,0},-M_PI/2);wall(t.z0+t.th,t.z1-t.th,0,t.th,y0,e-.25,f(s,i),m(s,i));}
            if(k){const double l=run(rise(t,k-1));slab(a,c,t.z0+t.th,t.z1-t.th,y,.25,Lime,xs-.5,xs+.5,zs,zs+l);const bool last=k+1==t.L.size();well(xs-.5,xs+.5,zs,zs+l,y,(t.left?2:1)|(last?4:0));}
            else slab(a,c,t.z0+t.th,t.z1-t.th,y,.5,Pave);
            if(k+1<t.L.size())flight({xs,y,zs},0,rise(t,k),.9,Ashlar);
            if(cross&&c-a>2.4&&t.split-t.z0>2.6){const double way_=int(k)==cel?wide/100.:0,d0=t.left?c-1.2:a+way_+.3;Holes h_{{d0,d0+.9,y,y+2.1,2}};if(way_>0)h_.push_back({a,a+way_,y,e-.25,3});wall(a,c,t.split,.14,y,e-.25,h_,Lime);}}
    }
    // Roofs are laid, not poured: courses of stone slabs, tiles, boards or old sheet, each lapping over the one below, mended here and there with whatever was at hand
    int cover(){const double q=d.of(0,1);if(party&65536){const bool o_=party&131072;if(party&4096)return q<.9?(o_?int(Slab):int(Clay)):int(SheetSlate);if(party&8192)return q<.85?(o_?int(Timber):int(SheetSlate)):int(SheetBare);if(party&2048)return q<.88?(o_?int(SheetSlate):int(Clay)):int(Slab);return q<.88?(o_?int(SheetSlate):int(Slab)):int(Clay);}      // 65536: a group of houses roofs with one thing, 131072: with its second one
        return q<.36?Slab:q<.58?Clay:q<.74?SheetSlate:q<.88?SheetBare:Timber;}
    int mended(int m){return d.odds(.965)?m:m==Slab?int(Granite):m==SheetSlate?int(SheetBare):m==SheetBare?int(Rust):m==Timber?int(Bark):m;}
    void lap(P c,P u,P v,double half,double high,int m){       // one course: c its middle, u along it, v up the slope
        const P n=v.cross(u).unit(),out_=n.y>=0?n:n*-1.,w=(v-out_*.09).unit();for(double s=-half;s<half-.01;){double e=std::min(half,s+(m==Slab||m==Clay?d.of(1.2,2.4):d.of(2.6,4.4)));if(half-e<.6)e=half;bar(c+u*((s+e)/2)+out_*.045,u,w,{(e-s)/2-.008,high/2+.07,.032},mended(m));s=e;}}
    void barrel(double cx,double cz,double half,double deep,double y,double up,int m){      // over a vault whose axis runs along z
        double arc=0;const auto at=[&](double a){return P{cx+half*std::cos(a),y+up*std::sin(a),cz};};for(int i=0;i<20;++i)arc+=(at((i+1)*M_PI/40)-at(i*M_PI/40)).size();const int n=std::max(4,int(std::lround(arc/.56)));
        for(int e:{-1,1})for(int i=0;i<n;++i){P a=at(.04+(M_PI/2-.04)*i/n),c=at(.04+(M_PI/2-.04)*(i+1)/n);a.x=cx+e*(a.x-cx);c.x=cx+e*(c.x-cx);lap((a+c)*.5,{0,0,1},(c-a).unit(),deep,(c-a).size(),m);}
        b.box(cx-.2,cx+.2,y+up-.02,y+up+.14,cz-deep,cz+deep,m==Timber?int(Copper):int(Ashlar));for(int e:{-1,1}){const P g=at(.42);const double x=cx+e*(g.x-cx+.16);guard({x,g.y+.12,cz-deep+.3},{x,g.y+.12,cz+deep-.3});}
    }
    void guard(P a,P c){const int n=std::max(2,int((c-a).size()/1.6));b.rod(a+P{0,.12,0},c+P{0,.12,0},.022,Dark);b.rod(a+P{0,.27,0},c+P{0,.27,0},.022,Dark);for(int i=0;i<=n;++i){const P q=a+(c-a)*(double(i)/n);b.box(q.x-.02,q.x+.02,q.y-.18,q.y+.32,q.z-.02,q.z+.02,Dark);}}      // holds the snow back over the street
    // What closes a house: 0 a barrel along z with a window in each end, 1 a terrace people use, 2 a stone tent, 3 a gable to the street, 4 eaves to the street with a dormer
    void roof(double x0,double x1,double z0,double z1,double y,int kind,int m){
        const double cx=(x0+x1)/2,cz=(z0+z1)/2,half=(x1-x0)/2,deep=(z1-z0)/2;const int top=cover();b.box(x0-.12,x1+.12,y-.25,y+.12,z0-.22,z1+.12,Ashlar);for(double x=x0+.35;x<x1-.2;x+=.75)b.box(x-.09,x+.09,y-.5,y-.25,z0-.2,z0+.02,Ashlar);y+=.12;
        if(kind==0){const double up=std::min(half*.72,3.),th=.28;Solid& q=b.put(Arch,{cx,y+up/2,cz},{half,up/2,deep},Lime);const double k[8]={0,-1,(half-th)/half,2*(up-th)/up,0,-1,1,2};std::copy(k,k+8,q.s);
            const Fn in=[=](double v){const double u=(v-y)/(up-th);return u<1?(half-th)*std::sqrt(1-u*u):0.;},ou=[=](double v){const double u=(v-y)/up;return u<1?half*std::sqrt(1-u*u)-.03:0.;};const double w=half*.42;for(double z:{z0+.35,z1-.35})face(cx,z,.3,y,y+up-.05,in,ou,{{cx-w,cx+w,y+.35,y+up*.62,1}},m);barrel(cx,cz,half,deep+.08,y,up,top);}
        else if(kind==1){for(double z:{z0+.15,z1-.15})b.box(x0,x1,y,y+.95,z-.15,z+.15,m);for(double x:{x0+.15,x1-.15})b.box(x-.15,x+.15,y,y+.95,z0+.3,z1-.3,m);b.box(x0-.05,x1+.05,y+.95,y+1.05,z0-.05,z0+.36,Ashlar);b.box(x0+.3,x1-.3,y-.01,y+.05,z0+.3,z1-.3,d.odds(.5)?Clay:d.odds(.5)?Lime:Earth);y+=.05;
            b.drum(x1-1.3,z1-1.6,y,y+1.3,.7,.7,Clay);b.drum(x1-1.3,z1-1.6,y+1.3,y+1.38,.76,.76,Timber);      // the cistern under its lid
            {const double sx=x1-1.5,sz=z0+1.7;b.box(sx-.75,sx+.75,y,y+.34,sz-.95,sz+.95,Ashlar);const Sec a{sx,sz,.68,.88,.02},c{sx,sz,.05,.5,.01};b.loft(y+.34,y+.85,a,c,Pane);for(double q:{-.45,0.,.45})for(int e:{-1,1})b.rod({sx+e*.69,y+.36,sz+q*1.9},{sx+e*.05,y+.87,sz+q},.02,Dark);}      // a skylight over the stair
            const double r0=z0+1.2,r1=std::min(z1-2.6,z0+7.5);for(double x:{x0+.8,x0+1.9})for(double z:{r0,r1})b.rod({x,y,z},{x,y+1.75,z},.045,Bark);for(double x:{x0+.8,x0+1.9})b.rod({x,y+1.7,r0-.1},{x,y+1.7,r1+.1},.035,Bark);const int hang[5]={Hair,Wool,Rose,Saffron,Bark};      // a rack: pelts, felt and strings of fruit in the dry wind
            for(double z=r0+.35;z<r1-.25;z+=.55){const int k=int(d.of(0,4.999));if(k==2||k==3)for(int j=0;j<4;++j)b.rod({x0+.95+.27*j,y+1.68,z},{x0+.95+.27*j,y+d.of(.75,1.05),z},.035,hang[k]);else b.box(x0+.9,x0+1.8,y+d.of(.5,.9),y+1.7,z-.012,z+.012,hang[k]);b.rod({x0+.75,y+1.7,z},{x0+1.95,y+1.7,z},.015,Bark);}}
        else if(kind==2){const double H=half*1.05,X=half-.05,Z=deep+.15,sx=half*.95-.08,sz=half*.95;const int n=std::max(5,int(std::lround(H/.42)));for(int i=0;i<n;++i){const double s=double(i)/n,e=double(i+1)/n;const Sec a{cx,cz,X-sx*s+.07,Z-sz*s+.07,.05},c{cx,cz,X-sx*e,Z-sz*e,.03};b.loft(y+H*s-.02,y+H*e,a,c,i==n/2?mended(top):i%3==2&&top==Slab?int(Granite):top);}
            b.box(cx-.14,cx+.14,y+H-.04,y+H+.1,cz-deep+half,cz+deep-half,Copper);for(int e:{-1,1}){const double x=cx+e*(X-sx*.2+.1);guard({x,y+H*.2+.12,z0+1.5},{x,y+H*.2+.12,z1-1.5});}}
        else if(kind==4){const double H=deep*.52,L=std::hypot(deep+.14,H+.14*.52);for(int e:{-1,1}){In g(b,{cx+e*(half-.2),0,cz},-M_PI/2);const Fn in=[=](double v){return std::max(0.,(deep-.35)*(1-(v-y)/H));},ou=[=](double v){return std::max(0.,(deep-.02)*(1-(v-y)/H));};face(0,0,.38,y,y+H-.12,in,ou,{},m);}
            for(int e:{-1,1}){const P v=P{0,.52,-e*1.}.unit(),eave{cx,y-.07,cz+e*(deep+.14)};bar(eave+v*(L/2),{1,0,0},v,{half-.01,L/2,.05},Timber);const int n_=std::max(6,int(std::lround(L/.58)));for(int i=0;i<n_;++i)lap(eave+v*(L*(i+.5)/n_)+P{0,.06,e*.03},{1,0,0},v,half-.01,L/n_,top);const P g=eave+v*(L*.12);guard({x0+.4,g.y+.2,g.z+e*.06},{x1-.4,g.y+.2,g.z+e*.06});}
            b.box(x0,x1,y+H-.02,y+H+.15,cz-.16,cz+.16,Ashlar);{const double w=std::min(1.05,half*.36),zf=z0+1.15,yb=y+.55,yt=yb+1.35;for(int e:{-1,1})b.box(cx+e*w-.07,cx+e*w+.07,y+.2,yt,zf,zf+2.3,m);b.box(cx-w,cx+w,y+.1,yb,zf,zf+.14,m);b.box(cx-w+.07,cx+w-.07,yb,yt-.12,zf+.05,zf+.09,Pane);b.box(cx-.04,cx+.04,yb,yt-.12,zf,zf+.12,Timber);b.box(cx-w-.1,cx+w+.1,yt-.12,yt,zf-.12,zf+2.4,Timber);const Sec a{cx,zf+1.15,w+.16,1.32,.02},c{cx,zf+1.3,.05,1.1,.01};b.loft(yt,yt+w*.62,a,c,top);}}
        else{const double H=half*.8,L=std::hypot(half+.02,H+.02*.8);const Fn in=[=](double v){return std::max(0.,(half-.35)*(1-(v-y)/H));},ou=[=](double v){return std::max(0.,(half-.02)*(1-(v-y)/H));};for(double z:{z0+.25,z1-.25})face(cx,z,.4,y,y+H-.12,in,ou,{{cx-half*.24,cx+half*.24,y+.5,y+H*.62,1}},m);
            for(int e:{-1,1}){const P v=P{-e*1.,.8,0}.unit(),eave{cx+e*(half+.02),y-.016,cz};bar(eave+v*(L/2),{0,0,1},v,{deep+.05,L/2,.05},Timber);const int n=std::max(5,int(std::lround(L/.62)));for(int i=0;i<n;++i)lap(eave+v*(L*(i+.5)/n)+P{e*.03,.06,0},{0,0,1},v,deep+.12,L/n,top);
                const P w=eave+v*(L*.55);const P o{e*.62,.78,0};bar({w.x+o.x*.13,w.y+o.y*.13,cz-deep*.35},{0,0,1},v,{.5,.62,.07},Dark);bar({w.x+o.x*.17,w.y+o.y*.17,cz-deep*.35},{0,0,1},v,{.42,.54,.05},Pane);const P g=eave+v*(L*.16);guard({g.x+e*.08,g.y+.2,z0+.5},{g.x+e*.08,g.y+.2,z1-.5});}
            b.box(cx-.16,cx+.16,y+H-.02,y+H+.16,z0-.1,z1+.1,Ashlar);}
    }
    void chimney(double x,double z,double y0,double y){b.box(x-.34,x+.34,y0,y,z-.55,z+.55,int(x*7+100)%3==0?Quarry:int(x*7+100)%3==1?Plaster:Brick);b.box(x-.42,x+.42,y,y+.12,z-.63,z+.63,Ashlar);for(double q:{-.28,.28}){b.ring(x,z+q,y+.12,y+.62,.15,.15,.04,Clay);}}
    int leaf=SheetOchre;void shutters(const Hole& h,double z){for(int e:{-1,1}){const double w=(h.x1-h.x0)/2,c=e<0?h.x0-w/2-.03:h.x1+w/2+.03;b.box(c-w/2+.02,c+w/2-.02,h.y0,h.y1,z-.06,z-.015,leaf);for(double q:{.25,.75}){const double y=h.y0+(h.y1-h.y0)*q;b.box(c-w/2,c+w/2,y-.05,y+.05,z-.085,z-.055,Bark);}}}
    // What stands behind the clear pane (PERI_CIV_REALSHOPS): a counter with a scale, shelves of goods on the wall behind it, a lamp over the counter. a..c along the front, z0 the front, back the wall behind. Own dice
    void shopRoom(double a,double c,double z0,double back,int kind,uint64_t own){
        Dice g(own);const double zc=std::min(z0+2.75,back-1.5);if(c-a<1.8||zc<z0+1.9)return;
        b.box(a+.55,c-.1,.12,1.0,zc-.26,zc+.24,Bark);b.box(a+.5,c-.05,1.0,1.05,zc-.33,zc+.28,Timber);for(double x=a+1.1;x<c-.2;x+=.6)b.box(x-.02,x+.02,.2,.95,zc-.275,zc-.25,Timber);
        const double s=g.of(a+.9,c-.6);b.drum(s,zc,1.05,1.09,.13,.13,Dark);b.rod({s,1.05,zc},{s,1.45,zc},.012,Dark);b.rod({s-.22,1.43,zc},{s+.22,1.43,zc},.009,Dark);for(int e:{-1,1})b.drum(s+.22*e,zc,1.24,1.255,.085,.085,Rust);
        const int cloth[6]={Wool,Bone,Olive,Indigo,Saffron,Rose};const double zs=back-.07-.17;const int bays=std::max(1,int((c-a)/1.3));for(int i=0;i<=bays;++i){const double x=a+(c-a)*i/bays;b.box(x-.022,x+.022,.12,2.3,zs-.17,zs+.16,Timber);}
        for(int k=0;k<4;++k){const double y=.5+.52*k;b.box(a,c,y,y+.03,zs-.17,zs+.16,Timber);for(double x=a+.2;x<c-.15;){if(g.odds(.16)){x+=g.of(.2,.45);continue;}const double w_=g.of(.09,.15),h=g.of(.14,.34),Y=y+.03;
                if(kind==0){const int m=cloth[size_t(g.of(0,5.999))];const int n=2+int(g.of(0,2.999));for(int j=0;j<n;++j)b.box(x-w_,x+w_,Y+.085*j,Y+.085*j+.078,zs-.14,zs+.1,j%2?m:cloth[size_t(g.of(0,5.999))]);}      // folded cloth
                else if(kind==1){b.drum(x,zs,Y,Y+h,w_*.8,w_*.8,g.odds(.6)?Clay:Bone);b.drum(x,zs,Y+h,Y+h+.03,w_*.5,w_*.5,Bark);}      // jars with lids
                else if(kind==2){if(g.odds(.5)){b.box(x-w_,x+w_,Y,Y+.13,zs-.14,zs+.12,Timber);for(int j=0;j<3;++j)b.put(Oval,{x-w_*.6+w_*.6*j,Y+.15,zs-.05+.05*(j%2)},{.05,.045,.05},g.odds(.5)?Rose:Olive);}else b.loft(Y,Y+h*.8,{x,zs,w_,.1,.04},{x,zs,w_*.7,.07,.03},Wool);}      // boxes of fruit, little sacks
                else if(g.odds(.5))b.box(x-w_,x+w_,Y,Y+h*.7,zs-.13,zs+.1,g.odds(.5)?int(Rust):int(Timber));else{b.rod({x,Y+w_,zs-.1},{x,Y+w_,zs+.08},w_,Rust);}      // tins, boxes, wheels
                x+=2*w_+g.of(.03,.12);}}
        // no lamp of its own: the tube over the counter burns by day and in the evening
    }
    void goods(double x0,double x1,double z,int kind){               // a table behind the shop window and what is sold there
        b.box(x0,x1,.72,.8,z-.35,z+.35,Timber);for(double x:{x0+.08,x1-.08})for(double q:{-.28,.28})b.box(x-.04,x+.04,.05,.72,z+q-.04,z+q+.04,Bark);const int n=std::max(2,int((x1-x0)/.42));
        for(int i=0;i<n;++i){const double x=x0+(x1-x0)*(i+.5)/n;if(kind==0){for(int k=0;k<3;++k)b.rod({x-.13+.13*k,.9+.0*k,z-.3},{x-.13+.13*k,.9,z+.3},.085,k==i%3?Indigo:k==1?Wool:Saffron);}      // felt in rolls
            else if(kind==1){b.ring(x,z,.8,1.12,.13,.13,.02,Clay);b.drum(x,z,.8,1.02,.11,.11,Clay);}      // jars
            else if(kind==2){b.box(x-.17,x+.17,.8,.98,z-.24,z+.24,Timber);for(int k=0;k<6;++k)b.put(Oval,{x-.09+.09*(k%3),1.,z-.1+.2*(k/3)},{.05,.045,.055},k%2?Rose:Olive);}      // fruit from the valleys
            else{b.rod({x,.98,z-.05},{x,.98,z+.05},.17,Rust);b.rod({x,.98,z-.09},{x,.98,z+.09},.05,Dark);}}      // wheels and springs
    }
    static constexpr double Line=.75;                               // the house fronts stand this far behind the plot's edge: room for steps, benches, bays and awnings
    // One town house between x0 and x1; both side walls are shared (drawn by row).
    int last_[2]={-1,-1};int nextRoof(int n){int k=((party>>5)&7)-1;if(k<0)for(int i=0;i<9;++i){k=int(d.of(0,4.999));if(n<3&&k==0)continue;if(!(k==last_[0]&&k==last_[1]))break;}last_[0]=last_[1];last_[1]=k;return k;}      // never a third equal roof in a row
    struct Coat {int low,up,top,back;};
    static bool coats(){static const bool v=[]{const char* e=std::getenv("PERI_CIV_COATS");return e&&*e=='1';}();return v;}      // PERI_CIV_COATS=1: neighbours differ in plaster, paint and wood; side walls mostly wear the coat of their house; kitchens look out at the side
    Coat dressing(){
        Dice peek=d;const Coat was=plainly();if(!coats()||(party&2048))return was;      // brick quarters stay brick
        Dice e(uint64_t(peek.of(0,1)*4e15)+uint64_t(std::llround(plot.w*100))*131u);const std::array<int,8> tones{Lime,White,Ochre,Pale,Plaster,Sage,Rose,Sand};const int tone=tones[size_t(e.of(0,7.999))],foot=e.odds(.5)?int(Granite):int(Ashlar);const double q=e.of(0,1);
        if(party&4096)return q<.72?Coat{e.odds(.45)?int(Granite):tone,tone,tone,tone}:was;
        if(party&8192){if(q<.38)return {foot,tone,e.odds(.6)?int(Timber):tone,tone};if(q<.56)return {foot,tone,tone,tone};if(q<.66)return {foot,Brick,Timber,Brick};return was;}
        if(was.up==Ashlar||was.up==Granite)if(q<.5)return {foot,tone,tone,q<.35?tone:foot};
        return was;
    }
    Coat plainly(){                                                 // a third bare stone, a third plastered, the rest mixed; the poor build of what lies about, the rich show colour and cut stone
        const int rich=((party>>8)&3)?((party>>8)&3):1+int(d.of(0,2.999));const double q=d.of(0,1);const int wash[6]={Lime,White,Ochre,Pale,Plaster,Sage},tone=wash[size_t(d.of(0,5.999))];leaf=rich==1?Timber:std::array<int,5>{SheetOchre,Olive,Indigo,SheetRed,Timber}[size_t(d.of(0,4.999))];
        if(party&4096){const int earth[6]={Lime,Ochre,Pale,Plaster,White,Sand},e_=earth[size_t(d.of(0,5.999))];return {q<.4?int(Granite):e_,e_,q<.12?tone:e_,e_};}      // 4096: thick earth walls under plaster
        if(party&8192)return {q<.55?int(Granite):int(Ashlar),q<.8?int(Timber):tone,Timber,q<.6?int(Timber):int(Granite)};      // 8192: timber on a stone foot
        if(party&2048)return {q<.3?int(Ashlar):int(Brick),q<.8?int(Brick):int(Lime),q>.62&&q<.8?int(Lime):q<.8?int(Brick):int(Lime),Brick};
        if(q<.34)return {rich>1?int(Ashlar):int(Granite),rich>1?int(Ashlar):int(Granite),rich==3?int(Ashlar):int(Granite),rich>1?int(Ashlar):int(Granite)};if(q<.67)return {rich>1?int(Ashlar):tone,tone,tone,rich==3?tone:int(Plaster)};
        if(q<.78)return {Ashlar,Brick,Brick,Brick};if(q<.90)return {Ashlar,tone,Timber,Ashlar};return {Ashlar,Ashlar,tone,Ashlar};
    }
    int wide=0;                                                     // hundredths of a metre: passage through the ground floor of the house in hand
    double townhouse(double x0,double x1,double deep,int n,int role){      // role 0 shop, 1 plain (an inn's own rooms)
        Own own(*this);houses+=n-2;const double z0=Line,z1=Line+deep,w=x1-x0,cx=(x0+x1)/2;Tower t{x0,x1,z0,z1,.5,{.12},0};if(cel)t.L.insert(t.L.begin(),-2.88);for(int k=1;k<n;++k)t.L.push_back(.12+Low+Up*(k-1));t.top=t.L.back()+Up;
        const Coat coat=dressing();const int own_=coat.up,style=int(d.of(0,3.999)),trade=int(d.of(0,3.999)),bays=w>8.7?4:w>6.6?3:2;const int oriel=style==2&&n>2?1+int(d.of(0,1.6)):-1,bal=1+int(d.of(0,std::max(1.,n-1.001)));const bool leafs=d.odds(.55);const double in0=x0+.5,in1=x1-.5;
        // The back tells which room lies behind it: kitchen on the left, a bath with a small high light, the stair on the right. Own dice, so the front stays as it was.
        Dice peek_=d;Dice r(uint64_t(peek_.of(0,1)*4e15)+uint64_t(std::llround((x0+80)*100)));std::vector<Holes> rear;std::vector<int> porch;const int habit=int(r.of(0,3.999));const bool deck_=!(party&8)&&plot.d-z1>1.7,bath=r.odds(.75),climb=r.odds(.8);
        for(int k=0;k<n;++k){const double y=t.L[size_t(k+cel)],a=x0+.9,roomy=w-2.7;Holes h;const bool out=deck_&&k>0&&r.odds(habit==0?.75:.18);porch.push_back(out);const double sill=r.of(.85,1.05);double end;
            if(out){h.push_back({a,a+.9,y,y+2.1,2,-1});end=a+.9;if(roomy>2.9){h.push_back({a+1.15,a+1.75,y+.95,y+2.1,1});end=a+1.75;}}
            else if(habit==1){const double q=std::min(1.7,roomy-1.3);h.push_back({a,a+std::max(.9,q),y+sill,y+2.15,1});end=a+std::max(.9,q);}
            else if(habit==2){h.push_back({a+.1,a+.8,y+sill,y+2.2,1});end=a+.8;if(roomy>2.6&&r.odds(.7)){h.push_back({a+1.1,a+1.8,y+sill,y+2.2,1});end=a+1.8;}}
            else{const double q=r.of(.95,1.3);h.push_back({a,a+q,y+sill,y+2.2,1});end=a+q;}
            if(bath&&end+.75<x1-1.75)h.push_back({end+.35,end+.8,y+1.6,y+2.15,1});
            if(climb)h.push_back({x1-1.25,x1-.75,y+(k%2?1.15:1.35),y+2.4,1});rear.push_back(h);}
        std::vector<Hole> show;const bool pass=(party&1024)&&!role&&w>6.8&&n>1&&!(party&8);const double dw=pass?2.1:1,door=pass?in0+.1:in0+.35;wide=pass?230:0;const Face f=[&](int side,int k)->Holes{if(k<0)return side==2?toGarden?Holes{{in0+.3,in0+1.2,-2.88,-.78,2,-1},{in0+1.9,in0+3.1,-1.98,-.78,1}}:Holes{{in0+.4,in0+1.4,-1.98,-.78,1},{in0+2.2,in0+3.2,-1.98,-.78,1}}:Holes{};const double y=t.L[size_t(k+cel)];
            if(side==0&&k==0){if(role)return {{door,door+1,y,y+2.2,2},{door+1.7,door+2.7,y+.9,y+2.3,1}};return {{door,door+dw,y,y+(pass?2.75:2.25),pass?3:2},{door+dw+.35,in1-.25,y+.55,y+2.65,1}};}
            if(side==0){Holes h;if(k==oriel||(oriel>0&&k==oriel+1&&k<n-1))return {{cx-1.05,cx+1.05,y,y+2.3,0}};if(style==3&&k==n-1){const double c=w*.3;return {{cx-c,cx+c,y+.75,y+2.45,1}};}
                const double ww=style==1?1.15:.85,hh=k==1?1.75:k==n-1?1.25:1.55;for(int i=0;i<bays;++i){const double c=in0+(in1-in0)*(i+.5)/bays;if(style==0&&i==bays/2&&(k==bal||(k==bal+2&&leafs))){h.push_back({c-.48,c+.48,y,y+2.2,2,later()?2:1});continue;}h.push_back({c-ww/2,c+ww/2,y+.8,y+.8+hh,1});}return h;}
            if(side==2){if(k==0&&pass)return {{door,door+dw,y,y+2.6,3},{door+dw+.5,door+dw+1.4,y+1.,y+2.1,1}};if(k==0&&!cel)return party&8?Holes{}:Holes{{in0+.2,in0+1.1,y,y+2.1,2,-1},{in0+1.7,in0+2.6,y+1.,y+2.1,1}};if(!later())return {{in0+.4,in0+1.4,y+.85,y+2.2,1},{in0+2.2,in0+3.,y+.85,y+2.2,1}};return rear[size_t(k)];}return {};};
        stack(t,[&](int s,int k){return f(s,k-cel);},[&](int s,int k){k-=cel;return s==2?(k<0&&later()?int(Granite):coat.back):k<=0?coat.low:k==n-1&&n>1?coat.top:own_;},1|4);if(pass){In g(b,{in0+2.38,0,0},-M_PI/2);const double y=t.L[size_t(cel)];wall(z0+.5,z1-.5,0,.16,y,(n>1?t.L[size_t(1+cel)]:t.top)-.25,{{z0+1.2,z0+2.15,y,y+2.1,2,-1}},Lime);lantern({z0+deep*.45,2.85,1.2},.075);}
        // balconies, waste pipe and flue of the back
        if(trimmed()){Holes all;for(int k=cel?-1:0;k<n;++k)for(const Hole& q:f(2,k))all.push_back(q);trim(all,x0+.05,x1-.05,cel?-3.5:-.6,t.top,z1,1,coat.back,.12+Low,Up,false);}
        if(later())for(int k=1;k<n;++k)if(porch[size_t(k)]){const double y=t.L[size_t(k+cel)],a=x0+.55,c=std::min(x0+3.1,x1-1.5),z=z1+1.05;b.box(a,c,y-.2,y-.03,z1-.02,z,Ashlar);for(double x:{a+.2,c-.2})b.rod({x,y-.2,z-.15},{x,y-.95,z1},.035,Dark);rail({a+.04,y-.03,z-.05},{c-.04,y-.03,z-.05});for(double x:{a+.04,c-.04})rail({x,y-.03,z-.05},{x,y-.03,z1});for(double x=a+.16;x<c-.1;x+=.14)b.rod({x,y-.03,z-.05},{x,y+.97,z-.05},.011,Dark);}
        if(later()&&!(party&8)&&n>1){const double low=cel?-2.8:.1;if(r.odds(.8)){const double x=x1-1.5,z=z1+.075;b.rod({x,low,z},{x,t.top-.3,z},.05,Dark);for(double y=low+.8;y<t.top-.5;y+=1.9)b.box(x-.08,x+.08,y,y+.05,z1-.02,z+.06,Dark);}
            if(r.odds(.35)){const double x=x0+.32;b.box(x-.2,x+.2,low-.6,t.top+.9,z1-.02,z1+.3,Brick);b.box(x-.26,x+.26,t.top+.9,t.top+1.0,z1-.06,z1+.36,Ashlar);b.ring(x,z1+.14,t.top+1.0,t.top+1.35,.12,.12,.03,Clay);}}
        if(later()){      // before the door: a threshold worn hollow, a scraper for boots, and what this house puts out: it stands against the wall, never in the way. Own dice
            Dice g(uint64_t(std::llround((x0+90)*131))*7919+uint64_t(party)*13+uint64_t(n)*3+uint64_t(plot.w*1000));b.box(door-.04,door+dw+.04,.1,.128,z0-.20,z0+.10,Ashlar);const double cz=z0-.09;
            if(g.odds(.6)){const double x=door-.24;for(double q:{-.11,.11})b.box(x+q-.012,x+q+.012,-.02,.17,cz-.17,cz-.13,Dark);b.box(x-.12,x+.12,.10,.118,cz-.165,cz-.135,Dark);}
            const double from=door+dw+.35,to=x1-.35;double x=from;const int most=role?3:2;for(int i=0,last=-1;i<most&&x<to-.9;++i){int k=int(g.of(0,4.999));if(k==last)k=(k+1)%5;last=k;x+=g.of(.05,.7);if(x>to-.9)break;const double y=.02;
                if(k==0){for(int j=0;j<2;++j){const double s=g.of(.13,.19),X=x+.2+.42*j;b.ring(X,cz-.24,y,y+s*1.7,s,s*1.05,.02,Clay);b.drum(X,cz-.24,y,y+s*1.4,s-.02,s-.02,Earth);}x+=.9;}      // pots
                else if(k==1){for(int j=0;j<2;++j){const double h=.27*j,w_=.27-.03*j;b.box(x+.3-w_,x+.3+w_,y+h,y+h+.25,cz-.40,cz-.04,j?Bark:Timber);for(int e:{-1,1})b.box(x+.3+e*(w_-.03)-.02,x+.3+e*(w_-.03)+.02,y+h,y+h+.262,cz-.412,cz-.03,Timber);}x+=.75;}      // boxes, one on the other
                else if(k==2){b.box(x,x+1.2,y+.41,y+.46,cz-.40,cz-.05,Timber);for(double q:{.16,1.04})b.box(x+q-.045,x+q+.045,-.3,y+.41,cz-.36,cz-.09,Bark);x+=1.35;}      // a bench
                else if(k==3){b.drum(x+.27,cz-.29,y,y+.74,.25,.25,Timber);for(double q:{.12,.56})b.ring(x+.27,cz-.29,y+q,y+q+.04,.265,.265,.018,Rust);b.rod({x+.62,y,cz-.22},{x+.66,y+1.35,cz-.02},.014,Timber);b.box(x+.56,x+.68,y,y+.16,cz-.27,cz-.18,Bark);x+=.85;}      // a barrel and a broom
                else{for(int j=0;j<3;++j){const double s=g.of(.14,.2);const Sec a_{x+.2+.3*j,cz-.24,s,s*.8,s*.5},m_{x+.21+.3*j,cz-.24,s*1.12,s*.9,s*.55},e_{x+.2+.3*j,cz-.22,s*.45,s*.4,s*.2};b.loft(y,y+.24,a_,m_,Wool);b.loft(y+.24,y+.46+.05*j,m_,e_,Wool);}x+=1.05;}}      // sacks
        }
        if(later()&&!role){      // the shop seen from the street by day: cloth beside the window, a work lamp over one end of the counter (a tube: the only lamps that burn by day), a screen against the draught behind the door with coats on it. Own dice
            Dice g(uint64_t(std::llround((x0+70)*137))*104729+uint64_t(party)*17+uint64_t(plot.w*1000));const double a=door+dw+.24,c=in1-.12,zc=z0+.56;const int cloth[5]={Wool,Bone,Olive,Indigo,Saffron},m=cloth[size_t(g.of(0,4.999))];
            if(c-a>1.2&&g.odds(.75)){b.rod({a,2.44,zc},{c,2.44,zc},.012,Dark);const int sides=g.odds(.6)?3:1+int(g.odds(.5));for(int e:{0,1})if(sides>>e&1){const double w_=g.of(.32,.62);const int k=std::max(3,int(w_/.1));for(int i=0;i<k;++i){const double x=e?c-w_*(i+.5)/k:a+w_*(i+.5)/k;const Sec lo{x,zc+.03*(i%2?1:-1),w_/k*.62,.03,.012},hi{x,zc,w_/k*.55,.018,.008};b.loft(.86,2.44,lo,hi,m);}}}
            if(const bool tube=c-a>1.2&&g.odds(.5);tube||(realShops()&&c-a>1.2)){const double x=g.odds(.5)?a+(c-a)*.24:a+(c-a)*.76,z=z0+1.3,y=2.42;b.rod({x-.3,y,z},{x+.3,y,z},.019,Lamp);b.box(x-.34,x+.34,y+.03,y+.05,z-.07,z+.07,Bronze);for(double q:{-.26,.26})b.rod({x+q,y+.05,z},{x+q,2.98,z},.006,Dark);}
            if(!pass){const double x=door+dw/2,z=z0+2.1;for(int i=0;i<7;++i)b.box(x-.77+.22*i,x-.555+.22*i,.12,2.02+.02*(i%3==1),z-.018,z+.018,Timber);for(double y:{.3,1.72})b.box(x-.77,x+.77,y,y+.09,z-.05,z-.018,Bark);for(int e:{-1,1})b.box(x+e*.74-.03,x+e*.74+.03,.12,.17,z-.3,z+.3,Bark);
                for(int i=0;i<3;++i)if(g.odds(.75)){const double X=x-.45+.45*i;b.rod({X,1.78,z-.05},{X,1.8,z-.14},.012,Dark);const Sec lo{X,z-.13,.19,.07,.03},up{X,z-.11,.13,.05,.02};b.loft(g.of(.75,1.),1.76,lo,up,cloth[size_t(g.of(0,3.999))]);}}
        }
        // the front's relief: plinth, a course over the shop, sills, shutters, balcony, bay window, awning, sign
        b.box(x0+.02,door-.12,-.5,.55,z0-.09,z0+.02,Ashlar);b.box(door+dw+.12,x1-.02,-.5,.55,z0-.09,z0+.02,Ashlar);if(n>1)b.box(x0,x1,t.L[size_t(1+cel)]-.42,t.L[size_t(1+cel)]-.2,z0-.14,z0+.02,Ashlar);b.box(door-.15,door+dw+.15,-.5,.1,z0-.42,z0+.05,Granite);
        for(int k=1;k<n;++k)for(const Hole& h:f(0,k)){if(h.kind==1){b.box(h.x0-.14,h.x1+.14,h.y0-.14,h.y0-.02,z0-.12,z0+.05,Ashlar);b.box(h.x0-.14,h.x1+.14,h.y1,h.y1+.2,z0-.07,z0+.05,Ashlar);if(leafs&&h.x1-h.x0<1&&bays*(1.9)<w-.6)shutters(h,z0);}
            if(h.kind==2){const double y=h.y0;b.box(h.x0-.7,h.x1+.7,y-.2,y-.03,.02,z0+.02,Ashlar);for(double x:{h.x0-.5,h.x1+.5}){const Sec a{x,z0-.03,.1,.05,.01},c{x,z0-.3,.1,.32,.01};b.loft(y-.75,y-.2,a,c,Ashlar);}rail({h.x0-.65,y-.03,.08},{h.x1+.65,y-.03,.08});for(double x:{h.x0-.65,h.x1+.65})rail({x,y-.03,.08},{x,y-.03,z0});for(double x=h.x0-.5;x<h.x1+.6;x+=.14)b.rod({x,y-.03,.08},{x,y+.97,.08},.011,Dark);}
            if(h.kind==0){const double y=h.y0,g=.12;b.box(cx-1.2,cx+1.2,y-.22,y,g-.04,z0+.02,Ashlar);b.box(cx-1.2,cx+1.2,y+2.3,y+2.48,g-.08,z0+.02,SheetSlate);wall(cx-1.15,cx+1.15,g+.06,.12,y,y+2.3,{{cx-1.03,cx-.06,y+.62,y+2.18,1},{cx+.06,cx+1.03,y+.62,y+2.18,1}},Timber);for(int e:{-1,1}){In s(b,{cx+e*1.09,0,0},-M_PI/2);wall(g+.12,z0,0,.12,y,y+2.3,{{g+.17,z0-.05,y+.62,y+2.18,1}},Timber);}if(k==oriel)for(double x:{cx-.95,cx+.95}){const Sec a{x,z0-.03,.1,.05,.01},c{x,z0-.28,.1,.3,.01};b.loft(y-.95,y-.22,a,c,Timber);}}}
        if(!role){const double a=door+dw+.2,c=in1-.1;const int cloth[4]={Wool,Saffron,Indigo,Olive};const int stripes=std::max(3,int((c-a)/.45));for(int i=0;i<stripes;++i){const double x=a+(c-a)*(i+.5)/stripes;bar({x,2.93,z0-.36},{1,0,0},P{0,.42,.7},{(c-a)/stripes/2,.42,.012},i%2?cloth[trade]:Wool);}b.rod({a,2.74,.05},{c,2.74,.05},.022,Dark);for(double x:{a+.03,c-.03})b.rod({x,2.74,.05},{x,2.5,z0},.018,Dark);
            goods(door+dw+.5,in1-.4,z0+1.05,trade);if(realShops()&&later())shopRoom(std::max(door+dw+.5,in0+(pass?3.7:1.6)),in1-.05,z0,t.split,trade,uint64_t(std::llround((x0+85)*149))*15485863u+uint64_t(party)*19+uint64_t(plot.w*1000));b.rod({door-.2,3.15,z0},{door-.2,3.15,z0-.72},.022,Dark);const P s{door-.2,2.78,z0-.42};if(trade==3){b.rod(s-P{.04,0,0},s+P{.04,0,0},.27,Rust);b.rod(s-P{.06,0,0},s+P{.06,0,0},.07,Dark);}else if(trade==1){b.put(Oval,s,{.12,.25,.2},Clay);}else b.box(s.x-.03,s.x+.03,s.y-.24,s.y+.26,s.z-.24,s.z+.24,trade==0?Indigo:Olive);for(double z:{-.16,.16})b.rod({s.x,s.y+.2,s.z+z},{s.x,3.15,s.z+z},.008,Dark);room({pass?in0+3.1:cx,.12,z0+2.3},"shop");}
        else room({cx,.12,z0+2.},"tap room");
        room({pass?in0+3.05:in0+.8,.12,t.split+1.2},"workshop");wide=0;for(int k=1;k<n;++k){room({cx,t.L[size_t(k+cel)],z0+1.9},k%2?"living":"sleeping");room({in0+.8,t.L[size_t(k+cel)],t.split+1.4},"kitchen");}if(cel)room({in0+.8,-2.88,t.split+1.4},"workshop");
        const double r0=(party&1)&&x0<-plot.w/2+.05?.13:0,r1=(party&2)&&x1>plot.w/2-.05?.13:0;roof(x0+r0,x1-r1,z0,z1,t.top,nextRoof(n),coat.top==Timber?int(Timber):own_);sideCoat=party&2048?int(Brick):coat.back==Ashlar||coat.back==Granite?coat.back:d.odds(.4)?int(Ashlar):own_;if(coats()&&!(party&2048)){Dice e(uint64_t(std::llround((x0+80)*211))*7919u+uint64_t(t.top*100));const double q=e.of(0,1);sideCoat=q<.70?own_:q<.82?int(Timber):q<.92?int(Granite):int(Ashlar);}return t.top;
    }
    // PERI_CIV_TRIM=1: side and back walls are built like the front: stone round every opening, a course at every floor, a foot, long stones at free corners.
    // The wall's face lies at z = o and looks towards s; x runs along it. Openings stay free. No dice: the rest of the house stays as it was.
    static bool later(){static const bool v=[]{const char* e=std::getenv("PERI_CIV_NEWHOUSES");return e&&*e=='1';}();return v;}      // PERI_CIV_NEWHOUSES=1: backs with rooms of their own, balconies, pipes, more windows in free side walls
    static bool trimmed(){static const bool v=[]{const char* e=std::getenv("PERI_CIV_TRIM");return e&&*e=='1';}();return v;}
    void trim(const Holes& h,double A,double B,double foot,double top,double o,double s,int wall_,double first,double step,bool corners){
        if(!trimmed()||B-A<1)return;const int m=wall_==Ashlar?Granite:Ashlar;const auto skin=[&](double x0,double x1,double y0,double y1,double t){if(x1-x0>.04&&y1-y0>.04)b.box(x0,x1,y0,y1,std::min(o-s*.03,o+s*t),std::max(o-s*.03,o+s*t),m);};
        const auto band=[&](double y0,double y1,double t){std::vector<std::pair<double,double>> gap;for(const Hole& q:h)if(q.y0<y1+.02&&q.y1+.2>y0)gap.push_back({q.x0-.17,q.x1+.17});std::sort(gap.begin(),gap.end());double x=A;for(auto [a,c]:gap){if(a>x)skin(x,std::min(a,B),y0,y1,t);x=std::max(x,c);}if(x<B)skin(x,B,y0,y1,t);};
        for(const Hole& q:h){const double a=std::max(A,q.x0-.14),c=std::min(B,q.x1+.14);skin(a,c,q.y1,q.y1+.19,.05);skin(a,q.x0,q.y0,q.y1,.032);skin(q.x1,c,q.y0,q.y1,.032);if(q.y0-foot>.5)skin(std::max(A,q.x0-.18),std::min(B,q.x1+.18),q.y0-.11,q.y0,.10);}
        band(later()&&foot<-1?-.55:foot,.52,.07);      // the storey below the street is stone itself: only the course at the street's height goes round it
        for(double y=first;y<top-1.2;y+=step)band(y-.2,y-.05,.04);
        // PERI_CIV_BONDED=1: corner stones are blocks lying in both walls, long and short in turn, 1.2 cm proud on either face with a 1 cm joint. A and B lie 2 cm behind the faces of the walls that cross here.
        static const bool bonded=[]{const char* e=std::getenv("PERI_CIV_BONDED");return e&&*e=='1';}();
        if(corners&&bonded){int i=0;for(double y=.56;y+.38<top-.1;y+=.39,++i)for(int e:{0,1}){const bool along=(i+e)%2==0;const double l=along?.62:.34,deep=along?.34:.48,x0=e?B-l:A-.032,x1=e?B+.032:A+l;bool open=false;for(const Hole& q:h)open|=q.x0-.15<x1&&q.x1+.15>x0&&q.y0-.12<y+.38&&q.y1+.2>y;if(!open)b.box(x0,x1,y,y+.38,std::min(o-s*deep,o+s*.012),std::max(o-s*deep,o+s*.012),m);}}
        else if(corners)for(double y=.56;y<top-.5;y+=.78)for(int e:{0,1}){const double l=.62,x0=e?B-l:A,x1=e?B:A+l;bool open=false;for(const Hole& q:h)open|=q.x0-.15<x1&&q.x1+.15>x0&&q.y0-.12<y+.38&&q.y1+.2>y;if(!open)skin(x0,x1,y,y+.38,.028);}
    }
    int party=0,sideCoat=Ashlar;                                                    // of a row: 1 = a house of another line stands at its left end, 2 = at its right end
    void shared(double x,double deep,double a,double c,bool end){   // the wall between two houses, or the end wall of a row with windows of its own
        const double z0=Line,z1=Line+deep,hi=std::max(a,c);if(!end){b.box(x-.5,x+.5,cel?-3.6:-.6,std::min(a,c)-.05,z0+.02,z1-.02,Ashlar);if(std::abs(a-c)>.3){const double s=a>c?-.25:.25;b.box(x+s-.25,x+s+.25,std::min(a,c)-.05,hi-.05,z0+.02,z1-.02,Ashlar);}chimney(x+(a>c?-.36:.36),z0+deep*.62,std::min(a,c)-.3,hi+2.4);return;}
const bool right=a>c;{In g(b,{x+(right?-.25:.25),0,0},-M_PI/2);Holes h;const bool blind=party&(right?2:1);double y=.12+Low;const double split=z1-.5-Back-run(Low)-1.05;const bool front=d.odds(.6),rear=d.odds(.5);const int one=int(d.of(1,3.999));Dice peek=d;Dice e(uint64_t(peek.of(0,1)*4e15)+uint64_t(std::llround((x+60)*100)));      // its own dice: the rest of the house stays as it was
            const bool rear_=rear||(later()&&e.odds(.75)),front_=front||(later()&&(!rear_||e.odds(.7)));
            if(!blind)for(int k=1;y<hi-1;++k,y+=Up){if(right)h.push_back({split+1.7,split+2.25,y+1.5,y+2.45,1});else if(rear_)h.push_back({split+1.6,split+2.4,y+1.,y+2.2,1});if(front_&&(k==one||k==one+2||(later()&&e.odds(.5))))h.push_back({z0+1.5,z0+3.1,y+.75,y+2.35,1});else if(later()&&k==1&&hi<.12+Low+2*Up)h.push_back({z0+1.7,z0+2.8,y+.8,y+2.2,1});
                if(later()&&z0+5.5<split-.3&&(e.odds(.7)||hi>.12+Low+Up))h.push_back({z0+4.3,z0+5.3,y+.8,y+2.2,1});}
            if(later()&&!blind)for(double q=.12+Low;q<hi-1;q+=Up){bool any=false;for(const Hole& o:h)any|=o.y0>q&&o.y0<q+Up;if(!any)h.push_back({z0+1.7,z0+2.8,q+.8,q+2.2,1});}
            if(later()&&!blind&&Low>2.9){const bool soil=party&(right?32768:16384);if(e.odds(.75)&&!soil)h.push_back({z0+3.2,z0+4.1,1.75,2.5,1});if(z0+6.1<split-.3&&e.odds(.6)&&!soil)h.push_back({z0+5.2,z0+6.,1.75,2.5,1});}      // high lights of the shop
            const bool galley=coats()&&!blind&&e.odds(.75);if(galley)for(double q=.12+Low;q<hi-1;q+=Up)h.push_back({z1-1.4,z1-.62,q+.95,q+2.1,1});      // the kitchen at the back looks out at the side, one over the other
            // the stair's small lights over one another; one or two good windows where somebody sits
            const bool under=cel&&later();if(under)wall(z0+.02,z1-.02,0,.5,-3.6,-.05,{},Granite);wall(z0+.02,z1-.02,0,.5,under?-.05:cel?-3.6:-.6,hi-.05,h,sideCoat);trim(h,z0+.02,z1-.02,-.6,hi-.05,right?-.25:.25,right?-1:1,sideCoat,.12+Low,Up,true);
            // the bare part behind the stair: the outline of a house that once leaned here, a painted sign, irons that hold the floors
            if(!blind&&hi>4.5){const double s=right?-1:1,o=s*.25,A=z0+7.1,B=z1-.35;const auto skin=[&](double x0,double x1,double y0,double y1,double t,int m){b.box(x0,x1,y0,y1,std::min(o-s*.03,o+s*t),std::max(o-s*.03,o+s*t),m);};const double q=d.of(0,1);
                if(q<.42&&!galley){const double y0=d.of(2.6,3.3),y1=std::min(hi-1.2,y0+d.of(1.5,2.4));const int m=sideCoat==Ashlar?int(Plaster):int(Ashlar),k=12;if(y1>y0+.6){for(int i=0;i<k;++i){const double a=A+(B-A)*i/k,e=A+(B-A)*(i+1)/k;skin(a,e,-.4,y1+(y0-y1)*(i+.5)/k,.012,m);}bar({(A+B)/2,(y0+y1)/2+.05,o+s*.02},P{B-A,y0-y1,0}.unit(),P{y1-y0,B-A,0}.unit(),{std::hypot(B-A,y1-y0)/2,.07,.035},Slab);for(double x=A+.4;x<B-.2;x+=.72)skin(x-.08,x+.08,y1+(y0-y1)*(x-A)/(B-A)-.42,y1+(y0-y1)*(x-A)/(B-A)-.24,.018,Dark);}}
                else if(q<.56&&hi>8&&!galley){const double y0=hi-3.6,c=(A+B)/2;const int m=d.odds(.5)?int(Ochre):int(Rose);skin(A+.3,B-.2,y0,y0+2.3,.008,Lime);skin(A+.42,B-.32,y0+.12,y0+2.18,.012,m);const P w{c,y0+1.15,o+s*.012};b.rod(w,w+P{0,0,s*.006},.74,Lime);b.rod(w,w+P{0,0,s*.010},.60,m);for(int i=0;i<4;++i){const double a=i*M_PI/4;const P r{std::cos(a)*.62,std::sin(a)*.62,s*.014};b.rod(w-P{r.x,r.y,-r.z},w+r,.045,Lime);}b.rod(w,w+P{0,0,s*.018},.15,Lime);}      // the wheel of a wagon yard
                if(later()&&q>=.56&&e.odds(.55)&&hi>.12+Low+2*Up){const double c=(A+B)/2+e.of(-.5,.5),y0=.12+Low+Up*(1+int(e.odds(.4)&&hi>.12+Low+3*Up))+.85,w2=e.of(.42,.6),h_=e.of(1.15,1.5);if(c-w2>A&&c+w2<B&&y0+h_<hi-.6){skin(c-w2,c+w2,y0,y0+h_,.006,sideCoat==Brick?int(Ashlar):int(Brick));skin(c-w2-.14,c+w2+.14,y0+h_,y0+h_+.2,.022,Slab);skin(c-w2-.08,c+w2+.08,y0-.1,y0,.05,Slab);}}      // an opening walled up long ago
                if(later()&&e.odds(.7)){const double zp=e.odds(.5)?z0+.24:z1-.24,r_=o+s*.085;b.rod({zp,hi-.12,r_},{zp,.32,r_},.045,Dark);b.rod({zp,.32,r_},{zp,.16,r_+s*.16},.045,Dark);for(double y=.9;y<hi-.4;y+=1.9)skin(zp-.075,zp+.075,y,y+.05,.14,Dark);}      // rain pipe with its clamps
                if(later()&&(q>=.56||galley)&&B-A>2.2){Dice w(uint64_t(std::llround((x+80)*173))*6007+uint64_t(hi*100));const double u=w.of(0,1),c=(A+B)/2;      // a place mended with boards; a ladder on two hooks; a shelf roof over stacked wood
                    if(u<.34){const int k=6+int(w.of(0,3.999));const double y0=w.of(.7,1.1),h_=w.of(1.5,2.1);for(int i=0;i<k;++i){const double X=c-k*.09+.18*i,s_=.05*((i*5)%3);skin(X,X+.172,y0-s_,y0+h_+s_*.7,.026+.004*(i%2),i%4==2?Bark:Timber);}for(double y:{y0+.25,y0+h_-.3})skin(c-k*.09-.03,c+k*.09+.03,y,y+.09,.055,Bark);}
                    else if(u<.62){const double y=w.of(1.5,2.),l=std::min(1.7,(B-A)/2-.1),r_=o+s*.12;for(double dy:{0.,.38})b.rod({c-l,y+dy,r_},{c+l,y+dy,r_},.024,Timber);for(double X=c-l+.18;X<c+l-.1;X+=.31)b.rod({X,y,r_},{X,y+.38,r_},.015,Timber);for(int e_:{-1,1}){b.rod({c+e_*l*.6,y+.41,o},{c+e_*l*.6,y+.41,o+s*.17},.013,Dark);b.rod({c+e_*l*.6,y+.41,o+s*.17},{c+e_*l*.6,y+.49,o+s*.17},.013,Dark);}}}
                const bool tied=d.odds(.3);const int form_=int(d.of(0,3.999));const int at_=int(d.of(1,2.999));int k_=0;if(tied)for(double y=.12+Low;y<hi-1;y+=Up,++k_)for(double x:{z0+.55,A-.35})if(k_==at_||(k_==at_+1&&d.odds(.35))){const double Y=y-.13;const P c{x,Y,o+s*.018};      // the head of an anchor at the end of a floor beam; one form for a whole house
                    if(form_==0){skin(x-.03,x+.03,Y-.29,Y+.29,.028,Dark);skin(x-.14,x+.14,Y-.035,Y+.035,.032,Dark);}
                    else if(form_==1){skin(x-.03,x+.03,Y-.34,Y+.34,.028,Dark);skin(x-.05,x+.05,Y-.06,Y+.06,.034,Dark);}
                    else if(form_==2){b.rod(c,c+P{0,0,s*.012},.15,Rust);b.rod(c,c+P{0,0,s*.018},.045,Dark);}
                    else{b.rod(c+P{-.13,-.24,0},c+P{.13,.24,0},.02,Dark);b.rod(c+P{.13,.24,0},c+P{.02,.30,0},.02,Dark);b.rod(c+P{-.13,-.24,0},c+P{-.02,-.30,0},.02,Dark);}}}}
        if(right||(party&3)==3)chimney(x+(right?-.62:.62),z0+deep*.62,hi-.4,hi+d.of(2.2,3.2));
    }
    void rowOf(std::vector<double> w,std::vector<int> n,double deep,int role=0){
        const double all=std::accumulate(w.begin(),w.end(),0.);double x=-all/2;std::vector<double> top;for(size_t i=0;i<w.size();++i){top.push_back(townhouse(x,x+w[i],deep,n[i],role));x+=w[i];}x=-all/2;for(size_t i=0;i<=w.size();++i){shared(x,deep,i?top[i-1]:0,i<w.size()?top[i]:0,i==0||i==w.size());if(i<w.size())x+=w[i];}
    }
    std::vector<double> cutUp(double w){const int n=std::max(1,int(std::lround(w/7.3)));std::vector<double> q;double s=0;for(int i=0;i<n;++i){q.push_back(d.of(5.9,8.9));s+=q.back();}for(double& v:q)v*=w/s;return q;}
    // PERI_CIV_NEWHOUSES: what a family added behind its house: one storey with a sloping roof against the back wall, a workshop, wash-house or stable. Stands clear of the back door and its window; own dice
    void wing_(double z){
        if(!later()||cel||(party&(8|1024))||plot.w>9.6||plot.w<6.1)return;Dice peek=d;Dice e(uint64_t(peek.of(0,1)*4e15)+uint64_t(std::llround(plot.w*100))*31u);if(!e.odds(.7))return;
        const double x0=-plot.w/2+3.35,x1=plot.w/2-.6,most=plot.d-z-2.6,D=std::min(most,e.of(2.8,5.2)),th=.3;if(x1-x0<2.1||D<2.2)return;const double c=z+D,hi=3.15,lo=2.35;const int m=e.odds(.4)?int(Brick):e.odds(.5)?int(Granite):sideCoat,cover_=e.odds(.5)?Slab:e.odds(.5)?Clay:SheetSlate;
        const double dx=e.odds(.5)?x0+.45:x1-1.35;const bool win=x1-x0>2.7;Holes h{{dx,dx+.9,.12,2.02,2,-1}};if(win){const double q=dx<(x0+x1)/2?x1-1.05:x0+.4;h.push_back({q,q+.65,1.0,1.85,1});}
        b.box(x0,x1,-.6,.12,z,c,Pave);wall(x0,x1,c-th/2,th,.0,lo,h,m);for(int s:{0,1}){const double x=s?x1-th/2:x0+th/2;const int k=std::max(3,int(std::lround((D-th)/.5)));for(int i=0;i<k;++i){const double a=z+(D-th)*i/k,q=z+(D-th)*(i+1)/k;b.box(x-th/2,x+th/2,0,hi-(hi-lo)*(i+1)/k-.02,a,q,m);}}      // side walls step up under the slope
        const P v=P{0,hi-lo,-(D+.3)}.unit();const double L=std::hypot(hi-lo,D+.3);const P eave{(x0+x1)/2,lo+.02,c+.3};bar(eave+v*(L/2),{1,0,0},v,{(x1-x0)/2+.12,L/2,.05},Timber);const int k=std::max(4,int(std::lround(L/.55)));for(int i=0;i<k;++i)lap(eave+v*(L*(i+.5)/k)+P{0,.07,0},{1,0,0},v,(x1-x0)/2+.15,L/k,cover_);
        b.box(x0-.1,x1+.1,hi,hi+.1,z-.02,z+.12,Slab);room({(x0+x1)/2,.12,z+D/2},"workshop");
    }
    void rowBlock(int storeys){
        layout="town houses";const auto w=cutUp(plot.w);std::vector<int> n;int was=0;for(size_t i=0;i<w.size();++i){int k=w.size()==1?storeys:std::clamp(storeys+int(std::floor(d.of(-2,1.999))),2,6);if(k==was&&w.size()>1)k=k>2&&d.odds(.6)?k-1:std::min(6,k+1);n.push_back(k);was=k;}const double deep=12;rowOf(w,n,deep);
        // backs to the yard: a wall of its own, a bed against it, a gate at the side
        const double W=plot.w,z=Line+deep;if(plot.d-z>3){bound({-W/2+.28,0,z},{-W/2+.28,0,plot.d-.28},2.1,1.2,2.4);bound({W/2-.28,0,z},{W/2-.28,0,plot.d-.28},2.1);const bool gate=party&4;bound({-W/2+.1,0,plot.d-.28},{W/2-.1,0,plot.d-.28},2.1,gate?W/2-.62:0,gate?W/2+.58:0);if(gate)for(int e:{-1,1})lowBed(e<0?-W/2+.6:.9,e<0?-.9:W/2-.6,plot.d-1.7,plot.d-.4,0,.5);else lowBed(-W/2+1,W/2-1,plot.d-1.7,plot.d-.4,0,.5);room({0,0,z+1.4},"yard",true);wing_(z);}else plot.d=z+.2;
        if(party&16){b.rod({0,4.16,Line},{0,4.16,Line-.95},.024,Dark);b.rod({0,3.75,Line},{0,4.16,Line-.6},.018,Dark);b.box(-.09,.09,3.65,4.28,Line-.05,Line+.02,Dark);lantern({0,3.9,Line-.85},.11);}      // one of the few lamps of the square: on a wall
    }
    // Storeys over a passage between x = -a and a: a vault, rooms on it, doors into the houses on both sides are cut there
    void bridge(double a,double z0,double z1,double spring,double y,int n,double th,int m,const char* use,int roofKind){
        const double top=y+Up*n;b.arch(0,(z0+z1)/2,spring,y-.12,a+.3,(z1-z0)/2,a,y-.5-spring,Kit::Round,m);for(double z:{z0-.08,z1+.08})b.arch(0,z,spring,y-.25,a+.42,.1,a-.02,y-.62-spring,Kit::Round,Ashlar);
        for(int k=0;k<n;++k){const double Y=y+Up*k;slab(-a-.02,a+.02,z0+th,z1-th,Y,.25,Lime);Holes h;const int c=std::max(1,int(2*a/2.6));for(int i=0;i<c;++i){const double x=-a+2*a*(i+.5)/c;h.push_back({x-.55,x+.55,Y+.8,Y+2.5,1});}for(int e:{0,1})wall(-a-.02,a+.02,e?z1-th/2:z0+th/2,th,Y-.25,Y+Up-.25,h,m);room({0,Y,(z0+z1)/2},use);}
        roof(-a,a,z0,z1,top,roofKind,m);
    }
    void lantern(P p,double r){b.rod(p+P{0,.05,0},p+P{0,r*1.6,0},.014,Dark);hood(p,r);}
    void gateBlock(int storeys){
        layout="toll gate";const double a=std::max(3.6,plot.w/2-5.6),D=std::max(11.8,std::min(plot.d,13.)),W=5.6,th=.7;plot.w=2*(a+W);plot.d=D;const double y2=.12+2*Up;const int bell=std::max(6,storeys+3);
        for(int e:{-1,1}){Own own(*this);const bool tall=e>0;Tower t{e<0?-a-W:a,e<0?-a:a+W,0,D,th,{},0,e<0};const int n=tall?bell:4;for(int k=0;k<n;++k)t.L.push_back(.12+Up*k);t.top=t.L.back()+Up+(tall?.6:0);const int inner=e<0?1:3,outer=e<0?3:1;double cut=0;{double len=run(Up);cut=D-th-Back-len-1.05;}
            const Face f=[&](int s,int k)->Holes{const double y=t.L[size_t(k)],c=(t.x0+t.x1)/2;if(s==inner){if(k==0)return {{1.2,2.15,y,y+2.15,2,e<0?1:-1},{2.8,cut-.4,y+.95,y+2.15,1}};if(k==1)return {};if(k<4)return {{1.3,2.25,y,y+2.15,2,e<0?1:-1}};}
                if(tall&&k==n-1)return s==0||s==2?Holes{{c-1.1,c+1.1,y+1,y+2.9,3}}:Holes{{D/2-3.6,D/2-1.2,y+1,y+2.9,3},{D/2+1.2,D/2+3.6,y+1,y+2.9,3}};
                if(s==outer)return k>0?Holes{{1.6,2.4,y+.9,y+2.2,1}}:Holes{};if(k==0)return {{c-.35,c+.35,y+1.3,y+2.2,1}};return k<4?Holes{{c-1.3,c-.4,y+.85,y+2.3,1},{c+.4,c+1.3,y+.85,y+2.3,1}}:Holes{{c-.3,c+.3,y+.8,y+2.3,1}};};
            stack(t,f,[](int,int k){return k==0?Granite:k<4?Ashlar:Ashlar;});
            {const Sec s{(t.x0+t.x1)/2,D/2,W/2+.5,D/2+.5,.2},q{(t.x0+t.x1)/2,D/2,W/2+.04,D/2+.04,.02};for(double z:{-.24,D+.24}){b.box(t.x0-.1,t.x1+.1,-.6,.7,std::min(z,z<0?.0:D),std::max(z,z<0?.0:D),Granite);}(void)s;(void)q;}
            for(int k=2;k<n;k+=2){const double y=t.L[size_t(k)]-.25;for(double z:{-.1,D})b.box(t.x0-.1,t.x1+.1,y-.12,y+.12,z,z+.1,Ashlar);b.box(e<0?t.x0-.1:t.x1,e<0?t.x0:t.x1+.1,y-.12,y+.12,0,D,Ashlar);}
            const char* use[4]={"guard room","watch room","records","clerks"};for(int k=0;k<n;++k){room({(t.x0+t.x1)/2,t.L[size_t(k)],1.9},k<4?use[k]:k==n-1?"bell room":"watch room");if(k<4&&k)room({t.left?t.x1-1.6:t.x0+1.6,t.L[size_t(k)],t.split+1.4},"back room");}
            if(tall){const double cx=(t.x0+t.x1)/2,y=t.top;b.rod({t.x0+th,y-.5,D/2},{t.x1-th,y-.5,D/2},.12,Timber);b.put(Shell,{cx,y-1.15,D/2},{.55,.5,.55},Bronze).s[0]=-1;{Solid& q=b.all.back();const double k[8]={-1,.88,.9,.88,-1,1,1,1};std::copy(k,k+8,q.s);}b.rod({cx,y-1.45,D/2},{cx,y-.75,D/2},.03,Dark);b.put(Oval,{cx,y-1.5,D/2},{.09,.11,.09},Dark);
                roof(t.x0,t.x1,0,D,y,2,Ashlar);b.rod({cx,y+2.6,D/2},{cx,y+5.6,D/2},.05,Dark);b.box(cx+.05,cx+1.5,y+4.7,y+5.5,D/2-.012,D/2+.012,Saffron);}
            else{roof(t.x0,t.x1,0,D,t.top,1,Ashlar);chimney(t.x0+1.4,D*.7,t.top-.3,t.top+2.6);}}
        {Own own(*this);bridge(a,.35,D-.35,3.1,y2,2,.55,Ashlar,"toll hall",0);}houses-=3;
        // under the vault: lanterns, stones that keep the wheels off the walls, the bar (half raised), the scale plate in the road
        for(double z:{D*.28,D*.72})lantern({0,4.75,z},.17);for(int e:{-1,1})for(double z:{.5,D/2,D-.5}){const Sec s{e*(a-.16),z,.17,.22,.08},q{e*(a-.05),z,.06,.12,.03};b.loft(-.3,.75,s,q,Granite);}
        b.box(-a+.1,-a+.38,-.4,1.15,-1.3,-1.0,Granite);{const P p{-a+.24,1.05,-1.42},q{-a+.24+2*a*.62,1.05+2*a*.7,-1.42};for(int i=0;i<8;++i)b.rod(p+(q-p)*(i/8.),p+(q-p)*((i+1)/8.),.055,i%2?SheetRed:White);b.box(p.x-.55,p.x-.15,.8,1.3,-1.52,-1.32,Dark);}
        b.box(-1.6,1.6,-.3,.012,D*.3,D*.7,Rust);
        // stones that carry: long and short ones at every corner, an arch of separate stones with a proud keystone
        const double H4=.12+4*Up;for(int e:{-1,1})for(double x:{e*a,e*(a+W)})for(int back:{0,1})for(int i=0;i*.5<(e>0?.12+Up*bell:H4)-.6;++i){const bool inner=std::abs(x)<a+.1;if(inner&&i*.5>2.6&&i*.5<y2+6.2)continue;const double l=(i+back)%2?.78:.46,in=(std::abs(x)<a+.1?1:-1)*(x<0?-1:1);const double z=back?D:0;b.box(std::min(x-in*.05,x+in*l),std::max(x-in*.05,x+in*l),.1+i*.5,.57+i*.5,std::min(z-(back?-.05:.05),z+(back?-.3:.3)),std::max(z-(back?-.05:.05),z+(back?-.3:.3)),Ashlar);}
        for(double z:{.2,D-.2})for(int i=0;i<19;++i){const double q=M_PI*(i+.5)/19,rx=a+.26,ry=y2-.62-3.1+.26;const P c{std::cos(q)*rx,3.1+std::sin(q)*ry,z},t=P{-std::sin(q)*rx,std::cos(q)*ry,0};const bool key=i==9;bar(c,t.unit(),P{t.y,-t.x,0}.unit(),{t.size()*M_PI/19/2-.012,key?.42:i%2?.30:.25,key?.24:.17},key?Granite:Ashlar);}
        // windows: a stone frame; iron bars below, shutters above
        const auto frame=[&](double x0,double x1,double y0,double y1,double z,double s,bool bars){for(double y:{y0-.16,y1})b.box(x0-.16,x1+.16,y,y+.16,std::min(z,z+s*.09),std::max(z,z+s*.09),Ashlar);for(double x:{x0-.14,x1})b.box(x,x+.14,y0,y1,std::min(z,z+s*.06),std::max(z,z+s*.06),Ashlar);
            if(bars){for(double x=x0+.12;x<x1-.05;x+=.15)b.rod({x,y0,z+s*.03},{x,y1,z+s*.03},.014,Dark);for(double q:{.33,.67})b.rod({x0,y0+(y1-y0)*q,z+s*.03},{x1,y0+(y1-y0)*q,z+s*.03},.012,Dark);}
            else for(int e:{-1,1}){const double w=std::min(.42,(x1-x0)/2),c=e<0?x0-.16-w/2:x1+.16+w/2;b.box(c-w/2,c+w/2,y0,y1,std::min(z+s*.02,z+s*.07),std::max(z+s*.02,z+s*.07),SheetOchre);for(double q:{.2,.8})b.box(c-w/2,c+w/2,y0+(y1-y0)*q-.04,y0+(y1-y0)*q+.04,std::min(z+s*.07,z+s*.10),std::max(z+s*.07,z+s*.10),Bark);}};
        for(int back:{0,1}){const double z=back?D:0,s=back?1:-1;for(int e:{-1,1}){const double c=e*(a+W/2);for(int k=0;k<4;++k){const double y=.12+Up*k;if(k==0)frame(c-.35,c+.35,y+1.3,y+2.2,z,s,true);else for(double q:{-1.3,.4})frame(c+q,c+q+.9,y+.85,y+2.3,z,s,k==1);}}const int c_=std::max(1,int(2*a/2.6));for(int k=0;k<2;++k)for(int i=0;i<c_;++i){const double x=-a+2*a*(i+.5)/c_;frame(x-.55,x+.55,y2+Up*k+.8,y2+Up*k+2.5,back?D-.35:.35,s,false);}}
        // the toll window under the vault: a counter with a worn plate, coins, the book, a board with the rates and the watchman's lamp
        {const double z0=2.8,z1=D-th-Back-run(Up)-1.45,x=-a;b.box(x-.05,x+.5,1.0,1.09,z0-.1,z1+.1,Timber);b.box(x+.06,x+.44,1.09,1.1,z0+.2,z0+.95,Bronze);for(double z:{z0+.1,(z0+z1)/2,z1-.1}){const Sec q{x+.04,z,.05,.07,.01},r{x+.22,z,.24,.07,.01};b.loft(.55,1.0,q,r,Timber);}for(int i=0;i<9;++i)b.drum(x+.13+.09*(i%3),z0+.35+.13*(i/3),1.1,1.11+.012*(i%4+1),.024,.024,i%4?Bronze:Copper);
         b.box(x+.12,x+.42,1.09,1.13,z1-.75,z1-.33,Bark);b.box(x+.14,x+.40,1.13,1.145,z1-.73,z1-.35,Bone);b.box(x+.02,x+.06,2.3,3.0,z0+.1,z1-.1,Bark);b.box(x+.06,x+.075,2.36,2.94,z0+.16,z1-.16,Bone);for(int i=0;i<5;++i){b.box(x+.075,x+.082,2.84-.11*i,2.865-.11*i,z0+.75,z1-.3,Dark);b.drum(x+.078,z0+.35,2.84-.11*i,2.88-.11*i,.02,.05,Dark);}b.rod({x,3.35,z0-.35},{x+.62,3.35,z0-.35},.022,Dark);lantern({x+.55,3.1,z0-.35},.12);}
        // a beam scale beside the way in, stones that keep the wheels off the piers, the chain that closes the road at night
        {const P s{a+2.2,0,-1.0};b.box(s.x-.4,s.x+.4,-.5,.16,s.z-.35,s.z+.35,Granite);b.rod({s.x,.1,s.z},{s.x,2.35,s.z},.07,Timber);b.rod({s.x-.95,2.2,s.z},{s.x+.95,2.28,s.z},.035,Dark);for(int e:{-1,1}){const P q{s.x+e*.93,2.24+e*.04,s.z};b.rod(q,q-P{0,.35,0},.012,Dark);for(int i=0;i<4;++i){const double t=(i+.5)*M_PI/2;b.rod(q-P{0,.35,0},P{q.x+std::cos(t)*.32,q.y-1.35,q.z+std::sin(t)*.32},.008,Dark);}b.drum(q.x,q.z,q.y-1.38,q.y-1.34,.36,.36,Bronze);}for(int i=0;i<3;++i)b.box(s.x-.36+.26*i,s.x-.16+.26*i,.16,.3+.07*i,s.z+.05,s.z+.27,Dark);}
        for(int e:{-1,1})for(double z:{-.35,D+.35}){const Sec q{e*(a-.12),z,.30,.34,.14},r{e*(a+.10),z,.12,.16,.06};b.loft(-.4,1.05,q,r,Granite);}
        for(int i=0;i<14;++i)b.rod({a-.06,1.25-.075*i-.03,-.62},{a-.06,1.25-.075*i+.03,-.62},.022,Dark);b.rod({a-.06,1.25,-.62},{a-.06,1.25,0},.02,Dark);
    }
    void innBlock(int storeys){
        layout="caravan inn";const double W=std::clamp(plot.w,24.,38.),D=std::clamp(plot.d,28.,40.),a=2.6,deep=12;plot.w=W;plot.d=D;const double side=(W-2*a)/2;const int n=std::clamp(storeys,3,4);
        for(int e:{-1,1}){In g(b,{e*(a+side/2),0,0},0);if(side<11)rowOf({side},{e<0?n:3},deep,1);else rowOf({side/2,side/2},{e<0?n:n-(n>3),n},deep,1);}
        {Own own(*this);--houses;const double y=.12+Low;In g(b,{0,0,0},0);bridge(a,Line+.1,Line+deep-.1,2.5,y+.0,1,.5,Ashlar,"loft",0);}rooms.pop_back();      // a loft over the wagon gate; it has no door yet and is not listed as a room
        lantern({0,2.95,Line+deep/2},.13);for(int e:{-1,1})for(double z:{Line+.3,Line+deep-.3}){const Sec s{e*(a-.16),z,.17,.22,.08},q{e*(a-.05),z,.06,.12,.03};b.loft(-.3,.75,s,q,Granite);}
        // the yard's three wings. Local frame of a wing: court front z = 0, back wall z = 5.2, x along it
        const double z0=Line+deep,wd=5.2,gal=1.7,F=3.4;const auto wing=[&](double len,double g0,double g1,bool stairs){
            const int m=std::max(2,int(std::lround(len/4.4)));const double w=len/m,top=F+2.9;for(int i=0;i<m;++i){const double x=-len/2+w*(i+.5);b.arch(x,.25,2.,F-.2,w/2,.25,w/2-.35,1.05,Kit::Round,Ashlar);for(double q:{-w/2,w/2})b.box(x+std::min(q,q*(1-.7/w)),x+std::max(q,q*(1-.7/w)),-.6,2.,0,.5,Ashlar);
                b.box(x-w/2+.6,x+w/2-.6,.55,.65,wd-1.15,wd-.55,Timber);b.box(x-w/2+.6,x+w/2-.6,.0,.95,wd-1.22,wd-1.15,Timber);if(i)b.box(x-w/2-.05,x-w/2+.05,0,1.5,2.2,wd-.5,Bark);
                wall(x-w/2,x+w/2,.2,.4,F-.2,top,{{x-w/2+.45,x-w/2+1.35,F,F+2.05,2},{x-.1,x+1.1,F+.9,F+2.05,1}},Plaster);if(i)b.box(x-w/2-.1,x-w/2+.1,F-.05,top,.4,wd-.5,Lime);room({x+.4,F,2.6},"guest room");}
            Holes h;for(int i=0;i<m;++i){const double x=-len/2+w*(i+.5);h.push_back({x-.4,x+.4,1.9,2.5,1});h.push_back({x-.4,x+.4,F+1.,F+2.,1});}wall(-len/2,len/2,wd-.25,.5,-.6,top,h,Ashlar);slab(-len/2,len/2,.02,wd-.5,F,.28,Lime);slab(-len/2,len/2,.02,wd-.5,.06,.5,Pave);for(double x:{-len/2+.2,len/2-.2})b.box(x-.2,x+.2,-.6,top,.4,wd-.5,Ashlar);
            slab(-len/2,len/2,-gal,.02,F,.2,Timber);const int posts=std::max(2,int((g1-g0)/2.9));for(int i=0;i<=posts;++i){const double x=g0+(g1-g0)*i/posts;b.box(x-.09,x+.09,.3,top-.25,-gal+.02,-gal+.2,Timber);b.box(x-.18,x+.18,-.5,.3,-gal-.07,-gal+.29,Granite);if(i){const double p=g0+(g1-g0)*(i-1)/posts;if(!(stairs&&i==1)){rail({p,F,-gal+.1},{x,F,-gal+.1});for(double q=p+.2;q<x-.05;q+=.2)b.rod({q,F,-gal+.1},{q,F+1,-gal+.1},.012,Bronze);}}}
            {Solid& q=b.put(Box,{0,top+.28,(wd-gal)/2},{len/2+.1,.09,(wd+gal)/2+.35},SheetSlate);const P v=P{0,-.42,-(wd+gal)}.unit();q.w=b.turn(v*-1.);q.u=b.turn({1,0,0});q.v=q.w.cross(q.u);}b.box(-len/2,len/2,top-.02,top+.12,.0,.4,Timber);
            if(stairs){const double l=run(F),x=g0+(g1-g0)*.5/posts;flight({x,0,-gal-l},0,F,1.2,Ashlar);}};
        const double lside=D-z0-wd;for(int e:{-1,1}){In g(b,{e*(W/2-wd),0,z0+lside/2},e*M_PI/2);const double c=e<0?1:-1;(void)c;wing(lside,e>0?-lside/2+gal:-lside/2+.1,e>0?lside/2-.1:lside/2-gal,false);}
        {In g(b,{0,0,D-wd},0);const double in=W/2-wd;wing(2*in,-in+gal,in-gal,true);}
        for(int e:{-1,1})b.box(e>0?W/2-wd:-W/2,e>0?W/2:-W/2+wd,-.6,F+2.9,D-wd,D,Ashlar);      // the corners of the yard hold hay and fuel; no room is claimed there
        b.box(-3.2,1.2,-.3,.72,z0+5.,z0+6.1,Granite);b.box(-3.05,1.05,.5,.74,z0+5.15,z0+5.95,Dark);b.box(-3.04,1.04,.55,.755,z0+5.16,z0+5.94,Pane);b.box(-1.15,-.85,.7,1.6,z0+6.1,z0+6.35,Granite);b.rod({-1,1.4,z0+6.1},{-1,1.35,z0+5.6},.03,Bronze);      // the trough and its spout
        room({3,0,z0+4},"yard",true);
    }
    void digit(int n,double x,double y,double z,double s,int m){      // strokes of stone, .6 s wide and s high
        const auto l=[&](double a,double c,double e,double f){b.rod({x+a*s,y+c*s,z},{x+e*s,y+f*s,z},.055*s,m);};switch(n){case 1:l(.1,.75,.3,1);l(.3,1,.3,0);break;case 2:l(.05,.85,.3,1);l(.3,1,.55,.78);l(.55,.78,.05,0);l(.05,0,.58,0);break;case 3:l(.05,1,.55,1);l(.55,1,.28,.58);l(.28,.58,.55,.3);l(.55,.3,.3,0);l(.3,0,.05,.1);break;case 4:l(.42,1,.02,.3);l(.02,.3,.6,.3);l(.42,1,.42,0);break;case 5:l(.55,1,.12,1);l(.12,1,.08,.58);l(.08,.58,.5,.5);l(.5,.5,.5,.12);l(.5,.12,.05,0);break;
            case 6:l(.45,1,.08,.35);l(.08,.35,.2,0);l(.2,0,.5,.05);l(.5,.05,.52,.4);l(.52,.4,.1,.45);break;case 7:l(.03,1,.57,1);l(.57,1,.2,0);break;case 8:l(.3,1,.08,.76);l(.08,.76,.52,.26);l(.52,.26,.3,0);l(.3,0,.08,.26);l(.08,.26,.52,.76);l(.52,.76,.3,1);break;case 9:l(.5,.6,.1,.62);l(.1,.62,.12,.95);l(.12,.95,.5,1);l(.5,1,.5,.6);l(.5,.6,.35,0);break;default:l(.1,.2,.1,.8);l(.1,.8,.3,1);l(.3,1,.5,.8);l(.5,.8,.5,.2);l(.5,.2,.3,0);l(.3,0,.1,.2);}}
    void storeBlock(int storeys,int year){
        layout="winter store";const double W=std::clamp(plot.w,11.,14.),D=std::clamp(plot.d,17.,24.),th=.95,z0=.8;plot.w=W;plot.d=D;Own own(*this);--houses;const int n=std::clamp(storeys,3,5);Tower t{-W/2+.7,W/2-.7,z0,D-.7,th,{},0};for(int k=0;k<n;++k)t.L.push_back(.12+3.3*k);t.top=t.L.back()+3.3;
        const Face f=[&](int s,int k)->Holes{const double y=t.L[size_t(k)];Holes h;if(s==0)return {{-1.2,1.2,y,y+2.4,k?3:0},{-3.4,-3.,y+1.7,y+2.2,3},{3.,3.4,y+1.7,y+2.2,3}};if(s==2)return {{-3,-2.6,y+1.7,y+2.2,3},{2.6,3.,y+1.7,y+2.2,3}};for(double z=z0+2.6;z<D-3;z+=3.2)h.push_back({z,z+.4,y+1.7,y+2.2,3});return h;};
        const int old=year>0?(n+1)/2:n;stack(t,f,[&](int,int k){return year<=0?int(Ashlar):k<old?int(Granite):int(Ashlar);},15,false);      // with a year over the door: old walls below, the taller part of that year in paler stone
        if(old<n){const double y=t.L[size_t(old)]-.25;const auto teeth=[&](double from,double to,const std::function<void(double,double,double,double)>& one){for(double q=from;q<to-.05;){double e=std::min(to,q+d.of(.45,1.1));if(to-e<.3)e=to;const double lo=y-d.of(.05,.75);one(q,e-.015,lo,y+.02);q=e;}};      // new stone keyed into the broken top of the old wall
            for(double z:{t.z0,t.z1})teeth(t.x0,t.x1,[&](double p,double q,double lo,double hi){if(p<1.45&&q>-1.45)return;b.box(p,q,lo,hi,z-.035,z+.035,Ashlar);});for(double x:{t.x0,t.x1})teeth(t.z0+.05,t.z1-.05,[&](double p,double q,double lo,double hi){b.box(x-.035,x+.035,lo,hi,p,q,Ashlar);});}
        for(int k=0;k<n;++k){const double y=t.L[size_t(k)];if(k){for(double x:{-.61,.61})b.box(x-.58,x+.58,y+.02,y+2.38,z0+.5,z0+.58,Timber);for(double q:{.4,1.9})b.box(-1.18,1.18,y+q-.06,y+q+.06,z0+.46,z0+.5,Rust);b.box(-1.4,1.4,y-.16,y-.02,z0-.35,z0+.4,Ashlar);}      // loading doors, shut
            b.arch(0,z0-.02,y+2.4,y+3.02,1.5,.08,1.2,.42,Kit::Round,Granite);for(double z=z0+4;z<D-3.6;z+=4)for(double x:{-1.7,1.7}){b.drum(x,z,y,y+3.05,.24,.24,Ashlar);b.box(x-.36,x+.36,y+2.82,y+3.05,z-.36,z+.36,Ashlar);}
            for(int i=0;i<14;++i){const double z=z0+3+(i/2)*((D-9-z0-3)/7)+(i%2)*.1,x=-W/2+2.2+(i/2%2)*.75;b.put(Oval,{x,y+.23+(i%2)*.43,z},{.34,.25,.5},i%4?Wool:Cloth,d.of(-.3,.3));}room({.2,y,z0+2.1},k?"grain floor":"weighing floor");}
        for(double z=z0+1.4;z<D-.8;z+=3.2)for(int e:{-1,1}){const Sec s{e*(W/2-.4),z,.4,.42,.02},q{e*(W/2-.68),z,.12,.36,.02};b.loft(-.6,t.top*.8,s,q,Ashlar);}
        roof(t.x0,t.x1,z0,D-.7,t.top,0,Ashlar);const double y=t.top+1.35;b.box(-.13,.13,y,y+.3,z0-1.5,z0+1.2,Timber);b.rod({0,y,z0-1.25},{0,y-.55,z0-1.25},.16,Dark);b.rod({0,y-.6,z0-1.25},{0,2.6,z0-1.25},.018,Dark);b.put(Oval,{0,2.5,z0-1.25},{.08,.14,.08},Rust);
        b.box(-.95,.95,3.0,3.32,z0-.2,z0+.02,Granite);if(year>0){const std::string s=std::to_string(year);for(size_t i=0;i<s.size();++i)digit(s[i]-'0',(double(i)-s.size()/2.)*.24+.02,3.04,z0-.22,.24,Bronze);}b.box(-1.6,1.6,-.5,.1,z0-.5,z0+.1,Granite);
    }
    void hallBlock(){
        layout="covered market";const double D=std::clamp(plot.d,18.,24.);const int m=std::max(3,int(plot.w/5.6));const double w=std::min(6.2,plot.w/m),W=m*w,A=4.6,R=(D-2*A)/2;plot.w=W;plot.d=D;Own own(*this);--houses;const double c=D/2,y1=4.2,y2=7.1,y3=8.9,up=R*.72;
        b.box(-W/2,W/2,-.6,.1,.1,D-.1,Pave);b.box(-W/2-.25,W/2+.25,-.6,.02,-.25,D+.25,Granite);
        for(int i=0;i<=m;++i){const double x=-W/2+i*w;for(int e:{-1,1}){const double z=c+e*R;b.box(x-.55,x+.55,0,.55,z-.55,z+.55,Granite);b.drum(x,z,.55,y1-.45,.38,.38,Ashlar);const Sec s{x,z,.4,.4,.3},q{x,z,.62,.5,.05};b.loft(y1-.45,y1,s,q,Granite);const double o=c+e*(D/2-.45);b.box(x-.42,x+.42,-.5,3.1,o-.4,o+.4,Ashlar);b.box(x-.5,x+.5,2.95,3.1,o-.46,o+.46,Ashlar);b.rod({x,3.3,o},{x,4.5,z},.09,Timber);}}
        for(int i=0;i<m;++i){const double x=-W/2+(i+.5)*w;for(int e:{-1,1}){const double z=c+e*R,o=c+e*(D/2-.45);b.arch(x,z,y1,y2,w/2,.36,w/2-.4,2.1,Kit::Round,Ashlar);b.arch(x,o,3.1,4.95,w/2,.34,w/2-.5,1.35,Kit::Round,Ashlar);wall(x-w/2,x+w/2,z,.6,y2,y3,{{x-.9,x+.9,y2+.35,y2+1.4,1}},Ashlar);
                {Solid& q=b.put(Box,{x,5.95,c+e*(R+A/2-.1)},{w/2+.02,.08,A/2+.42},SheetSlate);const P v=P{0,-1.75,e*(A+.1)}.unit();q.w=b.turn(v);q.u=b.turn({1,0,0});q.v=q.w.cross(q.u);}}}
        for(int e:{-1,1})b.box(-W/2-.1,W/2+.1,y3,y3+.25,c+e*R-.42,c+e*R+.42,Ashlar);const double r=R+.35;{Solid& q=b.put(Arch,{0,y3+.25+up/2,c},{r,up/2,W/2},Lime,M_PI/2);const double k[8]={0,-1,(r-.35)/r,2*(up-.35)/up,0,-1,1,2};std::copy(k,k+8,q.s);}{In g(b,{0,0,c},M_PI/2);barrel(0,0,r,W/2+.1,y3+.25,up,Slab);}
        for(int i=0;i<=m;++i){const double x=-W/2+std::clamp(i*w,.2,W-.2);b.tube({x,y3+.3,c-R},{x,y3+.3+2*(up-.5),c},{x,y3+.3,c+R},.13,Timber);b.rod({x,y3+.2,c-R},{x,y3+.2,c+R},.035,Rust);}
        for(int e:{-1,1}){In g(b,{e*(W/2-.25),0,c},-M_PI/2);const double yb=y3+.25;const Fn in=[=](double v){const double u=(v-yb)/(up-.35);return v<yb?R:u<1?(r-.35)*std::sqrt(1-u*u):0.;},ou=[=](double v){const double u=(v-yb)/up;return v<yb?R+.05:u<1?r*std::sqrt(1-u*u)-.03:0.;};face(0,0,.5,-.5,yb+up-.05,in,ou,{{-1.9,1.9,.1,4.3,0},{-R*.55,-R*.1,5.2,8.2,1},{R*.1,R*.55,5.2,8.2,1},{-R*.4,R*.4,yb+.4,yb+up*.6,1}},Ashlar);b.arch(0,-e*-.0,4.3,5.0,2.5,.34,1.9,.0+.45,Kit::Round,Granite);}
        const int cloth[5]={Wool,Indigo,Saffron,Bark,Cloth};for(int i=0;i<m;++i)for(int e:{-1,1}){if(i==m/2)continue;const double x=-W/2+(i+.5)*w,z=c+e*(R-1.5);b.box(x-1.7,x+1.7,.76,.86,z-.5,z+.5,Timber);for(double q:{-1.55,1.55})b.box(x+q-.06,x+q+.06,.1,.76,z-.42,z+.42,Bark);for(int k=0;k<7;++k){const double u=x-1.35+k*.45;if((i+e)%2)for(int l=0;l<3-(k%2);++l)b.box(u-.19,u+.19,.86+.09*l,.945+.09*l,z-.36,z+.36,cloth[size_t(k+l+i)%5]);else b.rod({u,.98,z-.4},{u,.98,z+.4},.115,cloth[size_t(k+i)%5]);}
            b.rod({x-1.8,2.6,z+e*.9},{x+1.8,2.6,z+e*.9},.03,Bark);for(double q:{-1.8,1.8})b.rod({x+q,.1,z+e*.9},{x+q,2.6,z+e*.9},.04,Bark);for(int k=0;k<5;++k){const double u=x-1.4+k*.7;const Sec s{u,z+e*.9,.17,.03,.01},q{u,z+e*.9,.27,.045,.01};b.loft(1.35+.1*(k%2),2.6,s,q,k%2?Hair:Bark);}}      // felt by the roll and by the sheet; pelts on a pole
        for(int i=0;i<m;i+=2)lantern({-W/2+(i+.5)*w,3.6,c},.17);room({0,.1,c},"market floor");rooms.back().outside=true;room({W/2-w/2,.1,c+R+A/2},"aisle");rooms.back().outside=true;
    }
    void cairnBlock(){
        layout="cairn temple";const double R=std::clamp(std::min(plot.w,plot.d)/2-.4,7.,11.);plot.w=plot.d=2*R+.8;const P c{0,0,R+.4};Own own(*this);--houses;const int n=12;b.drum(0,c.z,-.6,.06,R+.1,R+.1,Pave);
        for(int i=0;i<n;++i){const double a=2*M_PI*i/n;In f(b,c,a);const double z=-R+.35,hw=(R-.35)*std::tan(M_PI/n)+.09,top=3.1+(i==0?1.3:0);const double o=i==0?1.15:hw-.75;wall(-hw,hw,z,.7,-.6,2.2,{{-o,o,i%3==0?.06:.95,2.2,0}},Ashlar);b.arch(0,z,2.2,top,hw,.35,o,i==0?1.1:.62,Kit::Round,Ashlar);b.box(-hw-.06,hw+.06,top,top+.16,z-.45,z+.45,Ashlar);if(i%3)b.box(-hw+.5,hw-.5,.0,.45,z+.5,z+.95,Ashlar);}
        const double H=R*.72,r=R*.40;const P k{-R*.18,0,c.z+R*.16};b.loft(-.4,H*.8,{k.x,k.z,r*.86,r*.86,r*.42},{k.x,k.z,r*.2,r*.2,r*.1},Rock);
        const int S=int(26*R);for(int i=0;i<S;++i){const double t=std::pow((i+.5)/S,1.25),y=H*t,q=r*(1-t)*(.93+.14*d.of(0,1))+.12,a=i*2.399963;const double s=(.36-.2*t)*d.of(.75,1.3);Solid& o=b.put(i%3?Box:Oval,{k.x+std::cos(a)*q,y+s*.3,k.z+std::sin(a)*q},{s*d.of(.9,1.35),s*d.of(.45,.75),s*d.of(.7,1.05)},i%7==0?Granite:i%4==0?Rock:Ashlar,-a+d.of(-.5,.5));(void)o;}
        const P tip{k.x,H+.3,k.z};b.rod(tip-P{0,1.2,0},tip+P{0,1.7,0},.06,Bark);const int cloth[4]={Saffron,Indigo,Wool,Rose};for(int i=0;i<5;++i){const double a=2*M_PI*(i*2.4+.5)/n;const P e=c+P{std::cos(a)*(R-.35),3.2,std::sin(a)*(R-.35)},s=tip+P{0,1.6,0},m=(s+e)*.5-P{0,.9,0};b.tube(s,m,e,.012,Dark);for(int j=1;j<9;++j){const double t=j/9.,u=1-t;const P p=s*(u*u)+m*(2*u*t)+e*(t*t);const P l=(e-s).unit();bar(p-P{0,.17,0},l,{0,1,0},{.13,.16,.006},cloth[(i+j)%4]);}}
        const P t{R*.42,0,c.z-R*.25};b.ring(t.x,t.z,-.4,.5,1.75,1.75,.32,Ashlar);b.drum(t.x,t.z,-.4,.38,1.45,1.45,Earth);bed({t.x,.38,t.z},1.,1.,.8,false);room({R*.2,.06,c.z-R*.62},"court",true);
    }
    void shed(double x0,double x1,double z0,double z1,int use){       // a lean-to against the back wall, open to the yard
        const double w=x1-x0,D=z1-z0;if(w<1.6)return;const int n=std::max(1,int(std::lround(w/2.4)));for(int i=0;i<=n;++i){const double x=x0+.1+(w-.2)*i/n;b.rod({x,-.3,z0+.15},{x,2.05,z0+.15},.07,Bark);b.box(x-.14,x+.14,-.4,.22,z0+.01,z0+.29,Quarry);}b.rod({x0,2.08,z0+.15},{x1,2.08,z0+.15},.08,Bark);
        const P v=P{0,.62,D+.3}.unit();const double L=std::hypot(.62,D+.3);bar({(x0+x1)/2,2.17+.31,(z0+z1)/2-.1},{1,0,0},v,{w/2+.12,L/2,.03},Timber);const int m=d.odds(.5)?Slab:d.odds(.5)?Rust:Clay,k=std::max(3,int(L/.65));for(int i=0;i<k;++i)lap(P{(x0+x1)/2,2.17,z0-.25}+v*(L*(i+.5)/k)+P{0,.05,0},{1,0,0},v,w/2+.16,L/k,m);
        if(use==0){b.box(x0+.2,x1-.2,.5,.6,z1-.75,z1-.2,Timber);b.box(x0+.2,x1-.2,.0,.92,z1-.82,z1-.75,Timber);b.box(x0+.15,x1-.15,-.02,.06,z0+.4,z1-.85,Saffron);for(int i=1;i<n;++i){const double x=x0+w*i/n;b.box(x-.04,x+.04,0,1.3,z0+.4,z1-.2,Bark);}}      // stalls: manger, straw, partitions
        else if(use==1)for(double x=x0+.35;x<x1-.3;x+=.32)for(int j=0;j<5;++j)b.rod({x+d.of(-.03,.03),.14+.25*j,z1-1.25},{x+d.of(-.03,.03),.14+.25*j,z1-.25},.125,j%2?Bark:Timber);
        else if(use==2){b.box(x0+.3,x1-.3,.8,.88,z1-.8,z1-.2,Timber);for(double x:{x0+.4,x1-.4})b.box(x-.06,x+.06,0,.8,z1-.75,z1-.25,Bark);for(double x=x0+.55;x<x1-.4;x+=.42)b.ring(x,z1-.5,.88,.88+d.of(.22,.42),.13,.13,.02,Clay);for(int i=0;i<3;++i)b.drum(x0+.5+i*.62,z1-1.25,0,.62,.26,.26,i%2?Clay:Timber);}
        else for(double x=x0+.5;x<x1-.4;x+=.62)for(int j=0;j<2;++j){const Sec a{x,z1-.62,.27,.4,.12},c{x,z1-.62,.2,.32,.12};b.loft(.02+.42*j,.42+.42*j,a,c,j%2?Wool:Cloth);}
    }
    // Land between the houses. Level; steps lead to the house it belongs to, up to 2.7 m above or below it
    // Border of a yard: 0 a high stone wall, 1 a low one, 2 boards on posts; where the ground breaks off it is always stone
    int yardStone=Ashlar;      // the stone of a yard: that of the houses round it
    int yardFoot=Quarry,yardSteps=Ashlar;      // put-yardfoot.py: the footing under a fence and the steps of a yard
    void border(P a,P c,int kind,double g0=0,double g1=0){
        if(kind<2){bound(a,c,kind?1.05:1.9,g0,g1,kind?(later()?int(Granite):int(Rock)):yardStone);return;}bound(a,c,0,g0,g1,yardFoot);const P u=(c-a).unit(),n{u.z,0,-u.x};const double l=(c-a).size();const auto gap=[&](double s){return g1>g0&&s>g0-.05&&s<g1+.05;};const int N=std::max(1,int(std::ceil(l/2.2)));
        for(int i=0;i<N;++i){const double s=l*i/N,e=l*(i+1)/N;double hi=-1e9,lo=1e9;for(double q:{s+.05,(s+e)/2,e-.05})for(int k:{-1,1}){const P p=out(a+u*q+n*(.3*k));const double y=height(p.x,p.z);hi=std::max(hi,y);lo=std::min(lo,y);}if(hi-lo>.5)continue;const auto post=[&](double q){if(gap(q))return;const P p=a+u*q;b.box(p.x-.06,p.x+.06,lo-.4,hi+1.5,p.z-.06,p.z+.06,Bark);};post(std::max(.06,s));if(i+1==N)post(l-.06);
            for(double q=s+.1;q<e-.08;){const double w=std::min(d.of(.24,.46),e-.06-q);if(w<.08)break;if(!gap(q)&&!gap(q+w)){const P p=a+u*(q+w/2);const bool X=std::abs(u.x)>.5;const double hw=w/2-.012;b.box(p.x-(X?hw:.018),p.x+(X?hw:.018),lo+.03,hi+d.of(1.28,1.5),p.z-(X?.018:hw),p.z+(X?.018:hw),d.odds(.12)?Bark:Timber);}q+=w;}}
    }
    // Where the tree of a yard stands (year & 32): on the side without beds, at least 2 m from every wall
    static bool treeAt(double W,double D,double low,int way,double& x,double& z){const double l=std::abs(low)>.2?run(std::abs(low)):0,from=way&1?(l>0?l+(low<0?.7:1.):.5):1.,q=D-2.92;if(!(way&32)||W<6.8||q-from<3.2)return false;x=-W/2+2.6;z=(from+q)/2;return true;}
    void yardBlock(int use,double low,int way){
        layout="yard";yardStone=way&64?int(Granite):int(Ashlar);const bool same_=(way&64)&&(way&1024);yardFoot=same_?yardStone:int(Quarry);yardSteps=same_?yardStone:int(Ashlar);const double W=plot.w,D=plot.d,l=std::abs(low)>.2?run(std::abs(low)):0;double from=.5;
        if(way&1){if(low<-.2){pad({-.62,0,0},{.62,0,l},low);flight({0,low,0},0,-low,1.14,yardSteps);for(double x:{-.72,.72})rail({x,0,.45},{x,0,l});from=l+.7;}else if(low>.2){b.box(-.75,.75,-.3,low,0,.4,yardSteps);flight({0,0,.38+l},M_PI,low,1.2,yardSteps);from=l+1.;}}
        else{const double g=std::min(1.6,W*.36),x=-W/2+.6+std::max(0.,(W-1.2-g)*.3);wall(-W/2,W/2,.26,.42,-.6,2.2,{{x,x+g,0,2.2,3}},yardStone);b.box(-W/2,x-.02,2.2,2.32,.0,.52,yardStone);b.box(x+g+.02,W/2,2.2,2.32,.0,.52,yardStone);b.box(x,x+.06,.05,1.95,.5,.5+g*.9,Timber);for(double y:{.4,1.5})b.box(x+.06,x+.1,y-.06,y+.06,.52,.5+g*.88,Rust);from=1.;}
        const double how=d.of(0,1);const int kind=how<.36?0:how<.62?1:2;for(int e:{-1,1})border({e*(W/2-.25),0,way&1?.27:.45},{e*(W/2-.25),0,D-.25},kind);const bool next=way&4;border({-W/2+.25,0,D-.25},{W/2-.25,0,D-.25},d.odds(.3)?0:kind,next?W/2-.8:0,next?W/2+.4:0);
        const double a=-W/2+.45,c=W/2-.45,back=D-.42;if(later()){      // people and animals tread the yard: earth of the place with its gravel, thin enough for the engine's look of a court; stones only where everybody steps: from the gate to the shed and along its front. Own dice
            b.box(a,c,-.068,.02,.02+(way&1?from:.5),back,Earth);Dice r(uint64_t(W*1000)*31+uint64_t(D*1000)*7+uint64_t(use*3+way));const double g_=std::min(1.6,W*.36),x0=way&1?0.:-W/2+.6+std::max(0.,(W-1.2-g_)*.3)+g_/2,shed_=way&4?(c>2.4?.95+(c-.95)/2:0.):a+.1+(W>7?c*.35-a-.1:c-a-.2)/2,z0=(way&1?from:.5)+.2,z1=back-from>4.4?back-2.75:back-1.7;
            const auto way_=[&](double z){const double q=std::clamp((z-z0)/std::max(.5,z1-z0),0.,1.);return x0+(shed_-x0)*q*q*(3-2*q);};      // the line everybody walks: bare earth, trodden smooth and a little paler, 70 to 100 cm wide
            for(double z=z0-.15;z<z1+.1;z+=.55){const double e=std::min(z+.60,z1+.35),x=way_(z),X=way_(e),l=std::hypot(X-x,e-z);const P u{(X-x)/l,0,(e-z)/l};bar({(x+X)/2,.0062,(z+e)/2},u,{0,1,0},{l/2+.03,.015,.62},Earth);}      // all at one height, a millimetre over the yard: its look fades out towards both sides (Cause::trod)
            if(r.odds(.6))for(double z=z0;z<z1-.3;){const double l_=r.of(.28,.66),w_=std::min(r.of(.17,.38),(c-a)/2-.1),x=std::clamp(way_(z)+r.of(-.13,.13),a+.05+w_,c-.05-w_),t_=r.of(-.5,.5),y_=r.of(.024,.044);if(r.odds(.9)){const P n{r.of(-.02,.02),1,r.of(-.02,.02)},m{x,y_-.06,z+l_/2};{      // a broken slab with cut corners, sunk to its back, and the earth trodden hard around it
                const double sx=w_*r.of(.85,1.1),sz=l_*r.of(.44,.56),top=r.of(.0235,.029),k=std::min(sx,sz);In g(b,{x,0,z+l_/2},t_);const Sec lo_{0,0,sx,sz,k*r.of(.35,.62)},hi_{r.of(-.02,.02),r.of(-.02,.02),sx*r.of(.84,.95),sz*r.of(.84,.95),k*r.of(.40,.66)};b.loft(-.12,top,lo_,hi_,Quarry);bar({0,.0068,0},{1,0,0},{0,1,0},{sx+.16,.015,sz+.24},Earth);}}z+=l_+r.of(.05,.32);}      // found stones: worn round, only their backs look out of the earth; one in ten is missing
            // something in the middle, clear of the way, the bed and what stands along the wall: a table with two benches, in one yard of four a line for washing
            {const double f_=way&1?from:.5,zt=(f_+back-2.5)/2,wide_=(std::lround(W*100)+std::lround(D*100)*3+use)%5<2?std::min(2.3,W*.3):1.5,L_=a+(use==0?1.:use==1||use==3?1.45:.8),R_=c-wide_-.1,px=way_(zt);double tx=1e9;if(!(way&32)&&back-2.5-f_>3.){const double l1=L_+.85,l2=R_-.85;const bool far_=std::abs(l1-px)>std::abs(l2-px);for(double q:{far_?l1:l2,far_?l2:l1})if(q-.82>L_&&q+.82<R_&&std::abs(q-px)>1.25){tx=q;break;}}
            if(tx<1e8&&r.odds(.25)&&use!=1&&use!=3)washing({tx,0,zt},M_PI/2,std::min(4.,back-3.1-f_));
            else if(tx<1e8){const double l=r.of(.75,1.05),t_=r.of(-.12,.12);const P u{std::sin(t_),0,std::cos(t_)},v{0,1,0},n{std::cos(t_),0,-std::sin(t_)},m{tx,0,zt};{const P f_a{px,0,zt-1.1},f_b{tx,0,zt};const double l_=(f_b-f_a).size();const P w_=(f_b-f_a).unit();bar({(px+tx)/2,.0058,zt-.55},w_,{0,1,0},{l_/2+.2,.015,.55},Earth);bar({tx,.0054,zt},{0,0,1},{0,1,0},{l+.75,.015,1.25},Earth);}      // the ground round table and benches is bare
                bar(m+P{0,.745,0},u,v,{l,.025,.38},Timber);for(int e:{-1,1}){bar(m+u*(e*(l-.28))+P{0,.36,0},u,v,{.035,.36,.30},Bark);bar(m+n*(e*.66)+P{0,.45,0},u,v,{l-.05,.022,.14},Timber);for(int g:{-1,1})bar(m+n*(e*.66)+u*(g*(l-.3))+P{0,.215,0},u,v,{.03,.215,.11},Bark);}}}
        }else b.box(a,c,-.1,.02,.02+(way&1?from:.5),back,use==1?Earth:Pave);const double free_=back-from;
        if(free_>4.4){const double q=back-2.5;if(next){if(c>2.4)shed(.95,c,q,back,use);if(use!=0&&-a>2.4)lowBed(a+.1,-.95,back-1.3,back,.02,.45);}else shed(a+.1,W>7?c*.35:c-.1,q,back,use);
            if(!next&&W>7)lowBed(c*.35+.5,c-.1,back-1.5,back,.02,.5);if(q-from>2.2&&W>4.6){if(later()&&(std::lround(W*100)+std::lround(D*100)*3+use)%5<2)variedBed(c-std::min(2.3,W*.3),c-.05,from+.3,q-.5,.02,.15,true);else lowBed(c-1.5,c-.05,from+.2,q-.5,.02,.42);if(later()&&use!=0&&!(way&32))tools(a+.08,from+.5,q-.45,uint64_t(W*1000)*17+uint64_t(D*1000)+uint64_t(way));if(way&32){}else if(use==1||use==3)washing({a+.9,0,(from+q)/2},M_PI/2,std::min(4.,q-from-.6));else if(use==0){b.box(a+.1,a+.85,-.2,.55,from+.4,std::min(q-.4,from+2.6),Granite);b.box(a+.22,a+.73,.5,.565,from+.52,std::min(q-.52,from+2.48),Pane);}}}
        else if(free_>1.6){lowBed(W>3?.9:a+1.2,c-.05,back-std::min(1.5,free_*.6),back,.02,.5);if(W>5)for(double x=a+.3;x<-.9;x+=.32)for(int j=0;j<4;++j)b.rod({x,.16+.25*j,back-.95},{x,.16+.25*j,back-.05},.12,j%2?Timber:Bark);}
        if(double x,z;treeAt(W,D,low,way,x,z)){b.box(x-.95,x+.95,-.3,.03,z-.95,z+.95,Earth);for(int e:{-1,1}){b.box(x+e*1.02-.08,x+e*1.02+.08,-.3,.12,z-1.1,z+1.1,Quarry);b.box(x-.94,x+.94,-.3,.12,z+e*1.02-.08,z+e*1.02+.08,Quarry);}}
        room({0,0,std::min(from+.35,back-.5)},"yard",true);
    }
    // What stands along the wall of a yard that is used: barrel, chopping block with split wood, bench, tools that lean on the wall, pots. x: the wall's face
    void tools(double x,double z0,double z1,uint64_t seed){
        Dice r(seed);int last=-1;for(double z=z0;z<z1-.5;){int k=int(r.of(0,4.999));if(k==last)k=(k+1)%5;last=k;const double y=.02;
            if(k==0){b.drum(x+.32,z+.3,y,y+.78,.27,.27,Timber);for(double q:{.12,.62})b.ring(x+.32,z+.3,y+q,y+q+.045,.285,.285,.02,Rust);b.drum(x+.32,z+.3,y+.78,y+.80,.24,.24,Bark);z+=.75;}
            else if(k==1){b.drum(x+.36,z+.3,y,y+.44,.23,.23,Bark);b.rod({x+.36,y+.45,z+.3},{x+.62,y+.82,z+.42},.018,Timber);b.box(x+.31,x+.41,y+.40,y+.52,z+.275,z+.31,Rust);for(int i=0;i<5;++i)b.rod({x+.1+.13*(i%3),y+.07+.12*(i/3),z+.72},{x+.1+.13*(i%3)+r.of(-.05,.05),y+.07+.12*(i/3),z+1.08},.058,i%2?Timber:Bark);z+=1.3;}
            else if(k==2){b.box(x+.06,x+.42,y+.41,y+.47,z,z+1.25,Timber);for(double q:{.18,1.07})b.box(x+.1,x+.38,y-.05,y+.41,z+q-.045,z+q+.045,Bark);z+=1.5;}
            else if(k==3){for(int i=0;i<3;++i){const double q=z+.12+.24*i,h=r.of(1.25,1.6);b.rod({x+.36,y,q},{x+.03,y+h,q+r.of(-.06,.06)},.017,Timber);if(i==0)b.box(x+.28,x+.40,y,y+.2,q-.09,q+.09,Rust);else b.box(x+.33,x+.38,y,y+.07,q-.16,q+.16,i==1?Rust:Bark);}z+=.9;}
            else{for(int i=0;i<3;++i){const double s=r.of(.11,.18);b.ring(x+.2+.06*(i%2),z+.18+.33*i,y,y+s*1.8,s,s,.018,Clay);}z+=1.15;}
            z+=r.of(.25,1.1);}
    }
    void washing(P p,double yaw,double l){if(l<1.4)return;In f(b,p,yaw);for(int e:{-1,1})b.rod({e*l/2,-.4,0},{e*l/2,2.1,0},.05,Timber);b.tube({-l/2,2.03,0},{0,1.93,0},{l/2,2.03,0},.012,Dark);const int c[4]={Wool,Indigo,Saffron,Olive};for(double x=-l/2+.3;x<l/2-.6;){const double w=std::min(d.of(.45,.95),l/2-.15-x),y=1.97;b.box(x,x+w,y-d.of(.6,1.25),y,-.012,.012,c[size_t(d.of(0,3.99))]);x+=w+d.of(.12,.5);}}
    void towerBlock(int storeys){                                      // bands of two stones, open bells, a fire behind glass
        layout="lantern tower";plot.w=11;plot.d=12;Own own(*this);--houses;const int n=std::clamp(storeys,5,8);const double h=3.7,z0=1.5,z1=10.7,th=.8,c=(z0+z1)/2;Tower t{-h,h,z0,z1,th,{},0};for(int k=0;k<n;++k)t.L.push_back(.12+3.1*k);t.top=t.L.back()+3.5;b.box(-5.4,5.4,-.6,.02,.1,11.9,Pave);
        const Face f=[&](int s,int k)->Holes{const double y=t.L[size_t(k)];if(k==n-1)return s==0||s==2?Holes{{-2.3,-.3,y+.95,y+2.9,3},{.3,2.3,y+.95,y+2.9,3}}:Holes{{c-3.3,c-1.9,y+.95,y+2.9,3},{c-.7,c+.7,y+.95,y+2.9,3},{c+1.9,c+3.3,y+.95,y+2.9,3}};if(s==0&&k==0)return {{-.7,.7,y,y+2.4,2}};if(s==0)return {{-.4,.4,y+.8,y+2.5,1}};if(s==3&&k)return {{c-.35,c+.35,y+1.,y+2.4,1}};return {};};
        stack(t,f,[](int,int k){return k%2?Rose:Ashlar;});for(int k=1;k<n;++k){const double y=t.L[size_t(k)]-.25;for(double z:{z0-.1,z1})b.box(-h-.1,h+.1,y-.13,y+.13,z,z+.1,Ashlar);for(double x:{-h-.1,h})b.box(x,x+.1,y-.13,y+.13,z0,z1,Ashlar);}
        for(int e:{-1,1})for(double z:{z0+.35,z1-.35}){const Sec a{e*(h-.05),z,.95,.95,.1},q{e*(h-.3),z,.42,.42,.05};b.loft(-.6,t.L[size_t(n-2)],a,q,Ashlar);}b.arch(0,z0-.1,2.52,3.3,1.05,.12,.72,.55,Kit::Round,Granite);b.box(-1.3,1.3,-.5,.1,z0-.75,z0+.02,Granite);
        for(int k=0;k<n;++k)room({0,t.L[size_t(k)],z0+1.7},k==0?"shrine":k==n-1?"bells":"keeper");for(double x:{-1.3,1.3}){const double y=t.top-1.2;b.rod({x,y+.4,c},{x,y+1.,c},.04,Dark);b.put(Shell,{x,y,c-1.2},{.5,.46,.5},Bronze);Solid& q=b.all.back();const double k[8]={-1,.88,.9,.88,-1,1,1,1};std::copy(k,k+8,q.s);b.rod({x,y+.4,c-1.2},{x,y+1.,c-1.2},.04,Dark);}
        double y=t.top;b.box(-h-.35,h+.35,y-.25,y+.15,z0-.35,z1+.35,Ashlar);y+=.15;for(int i=0;i<9;++i){const double s=i/9.,e=(i+1)/9.;const auto X=[&](double q){return h+.3-(h-1.1)*q;};const auto Z=[&](double q){return h+1.2-(h-.2)*q;};const Sec a{0,c,X(s)+.08,Z(s)+.08,.3},q{0,c,X(e),Z(e),.3};b.loft(y+3.6*s-.02,y+3.6*e,a,q,i%3==2?Granite:Slab);}y+=3.6;
        b.box(-1.3,1.3,y-.05,y+.12,c-1.3,c+1.3,Ashlar);for(int i=0;i<8;++i){const double a=(i+.5)*M_PI/4;b.rod({std::cos(a)*1.05,y+.1,c+std::sin(a)*1.05},{std::cos(a)*1.05,y+2.1,c+std::sin(a)*1.05},.06,Bronze);}b.drum(0,c,y+2.1,y+2.25,1.3,1.3,Copper);b.dome(0,c,y+2.25,y+3.3,1.25,1.1,.12,Copper);b.drum(0,c,y+.1,y+.75,.35,.35,Granite);b.put(Oval,{0,y+1.12,c},{.34,.4,.34},Lamp);b.rod({0,y+3.2,c},{0,y+6.2,c},.06,Dark);b.put(Oval,{0,y+4.4,c},{.26,.26,.26},Bronze);
        const int cloth[4]={Saffron,Indigo,Wool,Rose};for(int e:{-1,1})for(int g:{-1,1}){const P s{e*.9,y+2.1,c+g*.9},q{e*5.2,2.2,c+g*5.4},m=(s+q)*.5-P{0,1.6,0};b.tube(s,m,q,.014,Dark);b.rod({q.x,-.3,q.z},{q.x,2.3,q.z},.07,Bark);for(int j=2;j<24;++j){const double v=j/24.,u=1-v;const P p=s*(u*u)+m*(2*u*v)+q*(v*v);if(p.y>t.top-.3||std::abs(p.x)>h+.6||std::abs(p.z-c)>5.1)bar(p-P{0,.17,0},P{q.x-s.x,0,q.z-s.z}.unit(),{0,1,0},{.13,.16,.006},cloth[(j+(e>0)+(g>0)*2)%4]);}}
        for(int e:{-1,1})b.box(e*3.4-1.1,e*3.4+1.1,-.1,.46,.35,.8,Ashlar);
    }
    // Homes stacked up a slope. Each row stands a storey higher than the one below; its lower home is entered from the terrace in front, its upper home from the terrace behind, so the houses themselves hold the slope. A stair climbs beside them, partly under a vault.
    void stackBlock(int rows,double S){
        layout="stacked homes";const double W=plot.w,B=std::clamp(S-2.6,5.6,7.6),R=3.,lane=2.1,th=.4;plot.d=Line+rows*S;const int n=std::max(1,int((W-lane)/6.4));const double hw=(W-lane)/n,sx=W/2-lane/2-.1;
        pad({-W/2,0,0},{W/2,0,Line},0);for(int k=0;k<rows;++k){const double z=Line+k*S;pad({-W/2,0,z},{W/2,0,z+B},R*k);pad({-W/2,0,z+B},{W/2,0,z+S},R*(k+1));}
        int before_=-1;for(int k=0;k<rows;++k){In g(b,{0,R*k,Line+k*S},0);bool cover_=false;
            for(int i=0;i<n;++i){const double x0=-W/2+hw*i,x1=x0+hw,part=B*.56;const Coat c=dressing();const bool tall=d.odds(.78);if(i==n-1)cover_=tall&&d.odds(.75);
                {Own own(*this);const double dx=d.odds(.5)?x0+.6:x1-1.6;Holes f{{dx,dx+1,.12,2.3,2}};if(dx<(x0+x1)/2){f.push_back({x0+2.3,x0+3.6,1.,2.3,1});if(hw>5.9)f.push_back({x1-1.7,x1-.7,1.,2.3,1});}else{f.push_back({x1-3.6,x1-2.3,1.,2.3,1});if(hw>5.9)f.push_back({x0+.7,x0+1.7,1.,2.3,1});}
                 wall(x0,x1,th/2,th,-.6,2.87,f,c.low);wall(x0,x1,B-th/2,th,-.6,2.87,{},Ashlar);for(double x:{x0+.15,x1-.15}){In s(b,{x,0,0},-M_PI/2);wall(th,B-th,0,.3,-.6,2.87,{},Ashlar);}
                 slab(x0+.3,x1-.3,th,B-th,.12,.5,Pave);wall(x0+.3,x1-.3,part,.14,.12,2.87,{{x0+.8,x0+1.7,.12,2.2,2}},Lime);room({(x0+x1)/2,.12,1.7},"living");room({(x0+x1)/2,.12,part+1.1},"store room");b.box(dx-.15,dx+1.15,-.5,.1,-.38,.02,Granite);
                 for(const Hole& h:f)if(h.kind==1){b.box(h.x0-.14,h.x1+.14,h.y0-.14,h.y0-.02,-.1,.05,Ashlar);b.box(h.x0-.14,h.x1+.14,h.y1,h.y1+.2,-.06,.05,Ashlar);}}
                if(tall){Own own(*this);const int m=std::max(2,int(hw/2.4));Holes f;const int style=int(d.of(0,2.999));if(style==0)f.push_back({(x0+x1)/2-1.3,(x0+x1)/2+1.3,3.8,5.4,1});else for(int j=0;j<m;++j){const double x=x0+hw*(j+.5)/m;f.push_back({x-.45,x+.45,3.95,style==1?5.3:5.5,1});}
                 const double dx=x1-1.7;wall(x0,x1,th/2,th,2.87,5.85,f,c.up);wall(x0,x1,B-th/2,th,2.87,5.85,{{dx,dx+1,3.12,5.3,2},{x0+.8,x0+2.,4.,5.3,1}},c.back);
                 for(int e:{0,1}){In s(b,{e?x1-.15:x0+.15,0,0},-M_PI/2);wall(th,B-th,0,.3,2.87,5.85,i==0&&!e?Holes{{part-1.6,part-.6,4.,5.3,1}}:Holes{},Ashlar);}
                 slab(x0+.3,x1-.3,th,B-th,3.12,.25,Lime);wall(x0+.3,x1-.3,part,.14,3.12,5.85,{{x0+.8,x0+1.7,3.12,5.2,2}},Lime);room({(x0+x1)/2,3.12,1.7},"living");room({(x0+x1)/2,3.12,part+1.1},"kitchen");b.box(dx-.15,dx+1.15,2.6,3.1,B-.02,B+.38,Granite);
                 for(const Hole& h:f){b.box(h.x0-.14,h.x1+.14,h.y0-.14,h.y0-.02,-.1,.05,Ashlar);if(leaf!=Timber&&h.x1-h.x0<1&&hw/m>2.2)shutters(h,0);}
                 int kind=0;for(int t=0;t<9;++t){kind=std::array<int,5>{0,1,1,3,4}[size_t(d.of(0,4.999))];if(kind!=before_)break;}before_=kind;roof(x0+.13,x1-.13,0,B,6.1,kind,c.top==Timber?int(Timber):c.up);chimney(x0+.75,B*.62,5.9,kind==1?8.2:9.2);}
                else roof(x0+.13,x1-.13,0,B,3.1,1,c.low);}
            // the stair, its outer wall and the vault over it
            const double run_=run(R),zf=B-run_;b.box(W/2-lane,W/2-.3,-.3,.02,-.02,zf+.02,Pave);flight({sx,0,zf},0,R,1.6,Ashlar);{In s(b,{W/2-.15,0,0},-M_PI/2);wall(0,B,0,.3,-.6,cover_?4.65:4.2,cover_?Holes{{B*.42,B*.42+1.1,2.9,4.1,3}}:Holes{},Ashlar);}
            if(cover_){b.arch(sx,B/2,4.6,5.7,lane/2-.02,B/2-.05,.8,.72,Kit::Round,Ashlar);b.box(W/2-lane+.02,W/2+.02,5.68,5.8,.0,B,Slab);lantern({sx,5.12,B*.3},.1);}
            // the terrace behind: open to the stair, walls at its ends, a bed where there is room
            b.box(-W/2+.3,W/2-.3,R-.12,R+.02,B,S,Pave);for(int e:{-1,1})b.box(e<0?-W/2:W/2-.3,e<0?-W/2+.3:W/2,R-.6,R+1.05,B,S,Ashlar);const double T=S-B;const bool last=k+1==rows;
            if(last)b.box(-W/2+.3,W/2-.3,R-.6,R+1.05,S-.3,S,Ashlar);if(T>(last?3.1:4.3)){const double z1=last?S-.35:S-1.75;lowBed(-W/2+.6,W/2-lane-.9,z1-std::min(2.2,T-(last?2.1:3.3)),z1,R+.02,.45);}
            if(T>3.6&&d.odds(.6))washing({-W/2+hw*.6,R,B+1.5},0,std::min(4.,hw*.7));room({-W/2+hw/2,R+.02,B+.9},"terrace",true);}
    }
    // The first gate house, given up: the big gate at half size, its arch walled up, the vault fallen in at the back, so that its outline is broken; grass on the walls, nothing in use
    void oldGateBlock(){
        layout="first gate";plot.w=9;plot.d=6.6;const double z0=.5,z1=6.1,cz=(z0+z1)/2,deep=(z1-z0)/2,o=2.2,sp=2.5,up=2.1;
        for(int e:{-1,1}){const double a=e<0?-4.3:o+.1,c=e<0?-o-.1:4.3;b.box(a,c,-.6,4.75,z0,z1,Granite);for(int i=0;i<5;++i)for(double z:{z0,z1})b.box(a-(e<0?.05:0),c+(e>0?.05:0),.05+.95*i,.88+.95*i,z-.05,z+.05,i%2?Ashlar:Granite);}
        b.arch(0,cz,sp,4.75,o+.12,deep,o,up,Kit::Round,Granite);
        for(double z:{z0+.75,z1-.75})for(double y=-.3;y<sp+up-.12;){const double h=d.of(.3,.46),q=std::max(0.,y+h-sp),hw=q<up?o*std::sqrt(1-q*q/(up*up)):0;if(hw<.25)break;for(double x=-hw;x<hw-.05;){double e=std::min(hw,x+d.of(.4,.95));if(hw-e<.25)e=hw;const double in=d.of(0,.09);b.box(x,e-.012,y,y+h+.02,z-.2+in,z+.2-in,d.odds(.35)?Granite:d.odds(.5)?Rock:Quarry);x=e;}y+=h;}      // the filling: whatever lay about
        // over the arch: whole in front, going down in steps to the back
        const double y0=4.7;const auto left=[&](double z){return z<z0+2.4?6.15:6.15-(z-z0-2.4)*.42-d.of(0,.35);};for(int e:{-1,1})for(double z=z0;z<z1-.05;z+=.56)b.box(e<0?-4.3:3.75,e<0?-3.75:4.3,y0,left(z),z,std::min(z1,z+.57),d.odds(.5)?Ashlar:Granite);
        for(double x=-3.75;x<3.74;x+=.625){b.box(x,x+.625,y0,6.15,z0,z0+.55,d.odds(.5)?Ashlar:Granite);b.box(x,x+.625,y0,5.+d.of(0,.75)+(x>1?-.2:.15),z1-.5,z1,d.odds(.5)?Ashlar:Granite);}b.box(-3.75,3.75,y0,4.95,z0+.5,z1-.45,Rock);
        const double hold=4.35,rise=1.95,th=.34,m=z0+1.25;{Solid& q=b.put(Arch,{0,6.1+rise/2,m},{hold,rise/2,1.25},Ashlar);const double k[8]={0,-1,(hold-th)/hold,2*(rise-th)/rise,0,-1,1,2};std::copy(k,k+8,q.s);}
        for(int i=0;i<9;++i){const double a=M_PI*(i+.5)/9,l=d.of(.2,1.1);if(l<.45)continue;const P c{std::cos(a)*(hold-.2),6.1+std::sin(a)*(rise-.18),z0+2.5+l/2-.05};bar(c,{0,0,1},P{-std::sin(a)*hold,std::cos(a)*rise,0}.unit(),{l/2,.42,.14},Ashlar);}      // the broken edge of the vault
        for(double x=-hold+.8;x<hold-.6;x+=.7){const double q=(6.1+(rise-th)*std::sqrt(std::max(0.,1-x*x/((hold-th)*(hold-th)))));if(std::abs(x+.35)>.8)b.box(x,x+.7,6.1,q,z0+.05,z0+.5,d.odds(.5)?Granite:Ashlar);}      // the front's top with an empty window in its middle
        for(int i=0;i<46;++i){const double s=d.of(.12,.34),x=d.of(-3.4,3.4),z=d.of(z0+2.9,z1-.7);b.put(i%3?Box:Oval,{x,4.95+s*.55+d.of(0,.35)*(1-std::abs(x)/4),z},{s*1.2,s*.7,s},i%3==0?Rock:Ashlar,d.of(0,3));}      // what fell lies where it fell
        for(int i=0;i<16;++i){const double s=d.of(.1,.24),x=d.of(-4.1,4.1);b.put(i%2?Box:Oval,{x,s*.5,z1+d.of(.12,.24)},{s,s*.7,s*.8},Ashlar,d.of(-.2,.2));}
        for(int i=0;i<150;++i){const bool side=d.odds(.6);const double x=side?(d.odds(.5)?-1:1)*d.of(3.8,4.25):d.of(-3.7,3.7),z=side?d.of(z0+2.7,z1-.1):z1-d.of(.05,.45),y=side?4.75:4.9,l=d.of(.16,.42);double top=y;for(const Solid& q:b.all)if(q.kind==Box&&std::abs(x-q.c.x)<q.h.x&&std::abs(z-q.c.z)<q.h.z&&q.mat!=Olive)top=std::max(top,q.c.y+q.h.y);if(top>6.4)continue;b.rod({x,top-.04,z},{x+d.of(-.09,.09),top+l,z+d.of(-.09,.09)},.011,Olive);}
    }
    void raiseIt(const HeartOrder& o){
        plot={o.w,o.d,0,0,1,0};party=o.kind=="row"?o.year:0;cel=o.kind=="row"&&o.low<-2.2&&!(o.year&8)?1:0;toGarden=cel&&std::abs(o.low+2.88)<.6;if(o.kind=="row")rowBlock(o.storeys);else if(o.kind=="gate")gateBlock(o.storeys);else if(o.kind=="inn")innBlock(o.storeys);else if(o.kind=="store")storeBlock(o.storeys,o.year);else if(o.kind=="hall")hallBlock();else if(o.kind=="cairn")cairnBlock();else if(o.kind=="yard")yardBlock(o.storeys,o.low,o.year);else if(o.kind=="tower")towerBlock(o.storeys);else if(o.kind=="oldgate")oldGateBlock();else if(o.kind=="stack")stackBlock(o.storeys,o.low);else{std::fprintf(stderr,"heart: unknown kind %s\n",o.kind.c_str());std::exit(9);}done();
    }
};
inline std::vector<Solid> heartBodies(const HeartOrder& o){
    Heart h(o.seed);h.seeThrough=true;if(o.unlit)h.lit=1e-12;h.raiseIt(o);const bool road=o.kind=="gate";if(h.cel){h.b.box(-h.plot.w/2,h.plot.w/2,-12,-2.9,Heart::Line,h.plot.d,Ashlar);h.b.box(-h.plot.w/2,h.plot.w/2,-10,-.012,0,Heart::Line,Ashlar);}else for(const Level& l:levels(h))if(!road)h.b.box(l.x0,l.x1,l.y-10,l.y-.012,l.z0,l.z1,Ashlar);if(road)for(int e:{-1,1}){const double a=h.plot.w/2-5.6;h.b.box(e<0?-h.plot.w/2:a,e<0?-a:h.plot.w/2,-10,-.012,0,h.plot.d,Ashlar);}return std::move(h.b.all);      // the gate leaves the road's own ground alone
}
inline std::vector<std::vector<Solid>> heartEverybody(const std::vector<HeartOrder>& all){      // every building depends on its own line only
    std::vector<std::vector<Solid>> made(all.size());std::atomic<size_t> next{0};const auto work=[&]{for(size_t i;(i=next++)<all.size();)made[i]=heartBodies(all[i]);};std::vector<std::thread> crew;for(size_t i=1;i<std::min({all.size(),size_t(8),size_t(std::max(1u,std::thread::hardware_concurrency()))});++i)crew.emplace_back(work);work();for(auto& t:crew)t.join();return made;
}
}
