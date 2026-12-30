#pragma once
// HOW PEOPLE BUILD BESIDE LAVA (Vesper). Walls as thick as a man is tall, battered, few small openings set deep under stone hoods; the side towards the glow has none:
// there a second skin of bright sheet stands off the wall and the air between carries the heat away. Wind catchers bring the cool air of the height down into the rooms,
// small cooling towers give the water's heat to the sky, lagged steam lines run from roof to roof. The roof is a vault or a dome, never a flat sheet.
//   lavaHouse(kit,b,d,at,yaw,w,deep,floors,hot)   at: middle of its foot, front towards local -z; hot: is the back turned to the lake
#include "ground.hpp"
#include "streetlamps.hpp"
#include "civ/structure/lots.hpp"
#include "doorrooms.hpp"
namespace civ::rock {
struct LavaHouses {
    // Which doors stand open: a tea room or a workshop behind them, lit as its people keep it. Dice of its own, from the place: the town keeps its plan.
    static bool openDoor(P at,int i){unsigned n=unsigned(std::lround(at.x*37)*7919+std::lround(at.z*41)*104729+std::lround(at.y*13))+unsigned(i)*2654435761u;n^=n>>15;n*=2246822519u;n^=n>>13;return n%100<45;}
    // What the room behind an open door is: every sixth a tea room, every tenth a large workshop, the others one of five with their things on the side walls.
    static int roomBehind(P at,int i){unsigned n=unsigned(std::llround(at.x*10)*7919+std::llround(at.z*10)*104729)+unsigned(i)*40503u;n^=n>>13;n*=3266489917u;n^=n>>16;const unsigned k=n%100;return k<16?int(Rooms::Tea):k<26?int(Rooms::Uses)+1:int(Rooms::Uses)+int(k-26)*DoorRooms::kinds/74;}
    // A lantern on an iron arm at a house front, between two columns of openings, over the pipes and beside the balconies. Its glass shines to all sides: on the wall behind it, on the people below. One house in four has none, wide ones may have two, so the distances are never even.
    // An iron arm on the wall with a lantern in a cage; the wall looks towards -z.
    void hang(double x,double y,double z,double out,double r){
        b.box(x-.07,x+.07,y-.30,y+.12,z-.05,z+.08,Dark);b.rod({x,y,z},{x,y,z-out-.05},.022,Dark);b.rod({x,y-.26,z-.02},{x,y-.02,z-out*.6},.014,Dark);b.rod({x,y,z-out},{x,y-.12,z-out},.012,Dark);const double c=y-.32;
            b.loft(c+.15,c+.24,{x,z-out,.15,.15,.05},{x,z-out,.03,.03,.01},Dark);b.loft(c+.20,c+.30,{x,z-out,.36,.36,.36},{x,z-out,.07,.07,.07},Rust);b.box(x-.085,x+.085,c-.20,c-.16,z-out-.085,z-out+.085,Dark);for(int p:{-1,1})for(int q:{-1,1})b.rod({x+p*.10,c+.16,z-out+q*.10},{x+p*.075,c-.17,z-out+q*.075},.008,Dark);b.put(Oval,{x,c,z-out},{r,r*1.25,r},Lamp).s[6]=22;if(evening)b.all.back().s[5]=1;}
    void lantern(P at,double w,int n,int floors,double storey,double H,double hz,double lean){Dice e(unsigned(std::lround(at.x*37)*7919+std::lround(at.z*41)*104729)+977u);const int all=e.odds(.42)?0:w>10&&e.odds(.30)?2:1;int last=-1;
        if(!all&&evening&&e.odds(.75)){const int i=std::min(n,int(e.of(0,n+.999)));const double x=std::clamp(-w/2+1.2+(w-2.4)*i/n,-w/2+.55,w/2-.55),y=floors>1?storey+e.of(.75,1.05):std::min(H-.25,storey+.25);hangLamp(b,{x,y,-(hz-lean*(y+.4)/(H+.4))},StreetLamp::Arm,e.of(.62,.80),.12,20);return;}      // the lanes stayed black where two houses without a lantern stood side by side
        for(int k=0;k<all;++k){const int i=std::min(n,int(e.of(0,n+.999)));if(i==last)continue;last=i;const double hx=w/2,x=std::clamp(-hx+1.2+(w-2.4)*i/n,-hx+.55,hx-.55),y=floors>1?storey+e.of(.75,1.05):std::min(H-.25,storey+.25),z=-(hz-lean*(y+.4)/(H+.4)),out=e.of(.62,.80),r=.085;
            hang(x,y,z,out,r);}}
    // HOW MUCH ROOM IS LEFT BEFORE A WALL: from its face outwards to the first thing between knee and head, over the width 2 * half. Measured on the bodies that are built, whoever built them.
    // x, z: the middle of the face in the present frame, which looks towards -z. Nothing found: `most`.
    static constexpr double Passage=1.6;      // stays free for people everywhere in front of goods, wood and buttresses
    double room(double x,double z,double half,double most=5)const{const P a=b.at+b.turn({x,0,z}),o=b.turn({0,0,-1}),r=b.turn({1,0,0});double best=most;
        for(const Solid& s:b.all){const double dx=s.c.x-a.x,dz=s.c.z-a.z;const P e=s.reach();if(s.c.y-e.y>a.y+1.9||s.c.y+e.y<a.y+.3||std::abs(dx)-e.x>most+half||std::abs(dz)-e.z>most+half)continue;
            P u{1,0,0},w{0,0,1};double hu=e.x,hw=e.z,cx=dx,cz=dz;if(std::abs(s.v.y)>.95){u=s.u;w=s.w;hu=s.h.x;hw=s.h.z;if(s.kind==Loft){const double t=std::clamp((a.y+1.1-s.c.y)/std::max(.01,s.h.y),-1.,1.),M=s.h.x;hu=(s.s[0]+s.s[2]*t)*M;hw=(s.s[1]+s.s[3]*t)*M;cx+=(u.x*s.s[4]+w.x*s.s[5])*t*M;cz+=(u.z*s.s[4]+w.z*s.s[5])*t*M;}}
            const int n=std::max(1,int(std::ceil(half/.15)));for(int i=-n;i<=n;++i){const double q=half*i/n,px=r.x*q+o.x*.36-cx,pz=r.z*q+o.z*.36-cz;double t0=-1e9,t1=1e9;
                for(int k=0;k<2;++k){const P m=k?w:u;const double h=k?hw:hu,p=px*m.x+pz*m.z,v=o.x*m.x+o.z*m.z;if(std::abs(v)<1e-9){if(std::abs(p)>h)t1=-1e9;continue;}const double A=(-h-p)/v,B=(h-p)/v;t0=std::max(t0,std::min(A,B));t1=std::min(t1,std::max(A,B));}
                if(t1>t0&&t0>0)best=std::min(best,t0+.36);}}      // a body that begins at the wall itself belongs to the wall
        return best;}
    // Goods are put out when every house stands: only then is it known how wide the lane is.
    struct Goods {P at;double yaw;P key;int i;double x,half,wall,under;bool all;};
    void sell(){const P was=b.at;const double turn=b.yaw;for(const Goods& q:goods){b.at=q.at;b.yaw=q.yaw;if(q.all)put(q);else wares(q.key,q.i,q.x,q.half,q.wall,q.under,room(q.x,q.wall,q.half));}b.at=was;b.yaw=turn;
        std::fprintf(stderr,"rock: goods before %d walls: %d with crates in front, %d with a counter only, %d lanes too narrow for any\n",int(goods.size()),wide,slim,bare);}
    // WHAT CLOSES AN OPENING. Five ways, by the place: planks, an open room, iron leaves, a curtain, a half door. x: middle, z: the plane of the pane; everything else stands before it. hw, top: half width and height of the opening.
    static int way(P w){unsigned n=unsigned(std::lround(w.x*23)*7919+std::lround(w.z*29)*104729)+811u;n^=n>>15;n*=2246822519u;n^=n>>13;n*=3266489917u;n^=n>>16;const unsigned k=n%100;return k<22?0:k<52?1:k<70?2:k<85?3:4;}
    void filled(int kind,double x,double z,double hw,double top){const P w=b.at+b.turn({x,0,z});Dice g(unsigned(std::lround(w.x*37)*7919+std::lround(w.z*41)*104729)+1511u);const int side=g.odds(.5)?1:-1;
        const auto pane=[&](double y0){b.box(x-hw,x+hw,y0,top,z-.03,z+.01,Workpane);Rooms::glaze(b.all.back(),int(std::llabs(std::llround(w.x*10)*31+std::llround(w.z*10)*17)%100000),hw,(top-.05)/2,2.9,roomBehind(w,0),1,2.8);b.all.back().s[7]=2;};
        const auto planks=[&](double a,double c,double y0,double y1,double q,int m){const int n=std::max(2,int(std::lround((c-a)/.24)));for(int k=0;k<n;++k)b.box(a+(c-a)*k/n+.008,a+(c-a)*(k+1)/n-.008,y0,y1,q-.05,q,m);};
        const auto aside=[&](double y0,double y1,int m){for(int s:{-1,1})for(int k=0;k<2;++k)b.box(std::min(s*hw,s*(hw+.045))+x,std::max(s*hw,s*(hw+.045))+x,y0,y1,z-.04-.31*(k+1)+.012,z-.04-.31*k-.012,m);};      // leaves folded out against the frame
        if(kind==1){pane(.05);aside(.05,top,g.odds(.6)?Timber:Rust);b.ring(x+side*(hw-.01),z-.60,1.02,1.05,.05,.05,.016,Bronze);}
        else if(kind==2){const int m=g.odds(.5)?Rust:g.odds(.5)?Copper:Dark;for(int s:{-1,1}){const double a=std::min(s*.008,s*hw)+x,c=std::max(s*.008,s*hw)+x;b.box(a,c,.05,top,z-.05,z,m);for(double y:{.22,.98,1.62}){const double e=y<.5?.62:y<1.2?.48:.30;if(y>1.5&&s==side){b.box(a+.14,c-.14,y,y+e,z-.062,z-.05,Workpane);Rooms::glaze(b.all.back(),int(g.next()%100000),hw/2,.15,2.6,Rooms::Living,1,2.8);if(evening)b.all.back().s[7]=4;for(double q=a+.19;q<c-.15;q+=.09)b.rod({q,y-.02,z-.075},{q,y+e+.02,z-.075},.010,Dark);}
                    else b.box(a+.07,c-.07,y,y+e,z-.075,z-.05,m);}for(double y:{.13,.90,1.54})for(double q=a+.06;q<c;q+=.13)b.put(Oval,{q,y,z-.05},{.020,.020,.016},Dark);}b.box(x-hw+.05,x+hw-.05,1.18,1.25,z-.13,z-.09,Dark);for(int s:{-1,1})b.ring(x+s*.12,z-.09,1.02,1.05,.055,.055,.015,Bronze);}
        else if(kind==3){pane(.05);const int m=g.odds(.35)?Saffron:g.odds(.5)?Indigo:g.odds(.5)?Cloth:Olive;b.rod({x-hw-.06,top-.06,z-.12},{x+hw+.06,top-.06,z-.12},.018,Bronze);const double part=g.of(.45,.72);const int n=7;for(int k=0;k<n;++k){const double a=side>0?x-hw+2*hw*part*k/n:x+hw-2*hw*part*(k+1)/n,l=g.of(.10,.28);b.loft(l,top-.06,{a+hw*part/n,z-.12-.03*(k%2),hw*part/n*1.05,.012,.004},{a+hw*part/n,z-.12,hw*part/n*.92,.012,.004},m);}}      // drawn to one side: light and room beside it
        else if(kind==4){pane(1.12);planks(x-hw,x+hw,.05,1.12,z-.02,Timber);b.box(x-hw-.03,x+hw+.03,1.10,1.16,z-.22,z,Timber);for(double y:{.25,.86})b.box(x-hw+.03,x+hw-.12,y,y+.07,z-.085,z-.068,Rust);aside(1.18,top,Timber);if(g.odds(.7))for(int k=0;k<3;++k){const double u=x-hw*.6+hw*.55*k,r=g.of(.05,.08),h=g.of(.12,.24);b.loft(1.16,1.16+h,{u,z-.12,r,r,r*.4},{u,z-.12,r*.6,r*.6,r*.3},g.odds(.6)?Clay:Copper);}}
        else{planks(x-hw,x+hw,.05,top,z,Timber);const bool cross=g.odds(.4);for(double y:{.35,top-.38})b.box(x-hw+.02,x+hw-.16,y,y+.09,z-.072,z-.048,Rust);if(cross)b.rod({x-hw+.12,.44,z-.06},{x+hw-.18,top-.36,z-.06},.032,Timber);b.ring(x+side*(hw-.18),z-.10,1.02,1.05,.06,.06,.018,Bronze);}
    }
    HouseKit& kit;Build& b;Dice& d;int count=0,towers=0;bool shut=false;bool light=false,evening=false;std::vector<double> low;std::vector<Goods> goods;int wide=0,slim=0,bare=0;      // light: the way of the newest houses: pale thin walls, wide windows, no second skin
    // A real room behind each pane, as everywhere in the kit; a stone frame a hand proud, a hood over it.
    void window(double x,double y,double z,double hw,double hh,double room,int use=-1,Dice* own=nullptr){Dice& d=own?*own:this->d;if(y-hh<2.3)low.push_back(x);if(y-hh<1.16&&y+hh>1.8){const double top=y+hh;y=(top+1.16)/2;hh=(top-1.16)/2;}z+=hh<.66?.14:.12;      // almost flush: a window is not a box hung on the front. The plinth stands proud up to 1.1 m, so the sill of a low one rests on it
        // Slender: a frame of a hand's breadth, a sill, a thin hood that keeps the ash off. Half of them of the pale stone, or every window is a black box.
        const int rim=lampDice(b,{x+7,y,z})<.78?Tuff:Granite;b.box(x-hw-.10,x-hw,y-hh-.05,y+hh+.05,z-.205,z+.25,rim);b.box(x+hw,x+hw+.10,y-hh-.05,y+hh+.05,z-.205,z+.25,rim);b.box(x-hw-.17,x+hw+.17,y-hh-.11,y-hh,z-.26,z+.25,rim);b.box(x-hw-.17,x+hw+.17,y+hh,y+hh+.11,z-.28,z+.25,rim);
        b.box(x-hw,x+hw,y-hh,y+hh,z-.17,z-.13,Workpane);Rooms::glaze(b.all.back(),int(d.next()%100000),hw,hh,room,use>=0?use:d.odds(.5)?Rooms::Living:d.odds(.5)?Rooms::Kitchen:Rooms::Study,1,2*hh+.8);if(evening&&lampDice(b,{x,y,z})<(y<3.1?.86:.76))b.all.back().s[7]=4;      // behind most windows on the street, and one in four above, somebody is up at night
        // the glass sits near the front of the stone frame: seen along the street a window must not vanish in its reveal
        if(hw>.40){const int k=std::max(1,int(std::lround(2*hw/.55))-1);for(int i=1;i<=k;++i){const double q=x-hw+2*hw*i/(k+1.);b.box(q-.022,q+.022,y-hh,y+hh,z-.200,z-.165,Dark);}b.box(x-hw,x+hw,y+hh*.36,y+hh*.36+.04,z-.197,z-.168,Dark);}      // iron bars: a pane is never one large sheet
        if(shut){for(int s:{-1,1})b.box(x+(s>0?.012:-hw-.02),x+(s>0?hw+.02:-.012),y-hh,y+hh,z-.25,z-.20,Rust);for(double q:{-.55,.55})b.box(x-hw,x+hw,y+q*hh-.03,y+q*hh+.03,z-.27,z-.25,Dark);}      // on the hot side iron leaves, closed
        else if(d.odds(.35))b.box(x-hw-.02,x+hw*d.of(-.3,.4),y-hh,y+hh,z-.24,z-.205,Rust);                      // a shutter, half drawn
    }
    // Square shaft, open on all four sides at the top between fins.
    void catcher(double x,double z,double y,double tall,double r,int m){
        ++towers;b.loft(y-.3,y+tall*.62,{x,z,r*1.12,r*1.12,.12},{x,z,r,r,.12},m);const double a=y+tall*.62,e=y+tall*.93;b.box(x-r*.52,x+r*.52,a,e,z-r*.52,z+r*.52,Dark);
        const int n=3;for(int i=0;i<=n;++i){const double q=-r+.12+(2*r-.24)*i/n;for(int s:{-1,1}){b.box(x+q-.12,x+q+.12,a,e,z+s*(r-.35)-.33,z+s*(r-.35)+.33,m);if(i&&i<n)b.box(x+s*(r-.35)-.33,x+s*(r-.35)+.33,a,e,z+q-.12,z+q+.12,m);}}
        b.box(x-r-.15,x+r+.15,e,y+tall,z-r-.15,z+r+.15,Granite);
    }
    void cooler(double x,double z,double y,double R,double tall){                                       // the little brother of the towers at the piers
        const auto wide=[&](double f){return R*std::sqrt(.34+.66*std::pow((f-.70)/.70,2));};for(int i=0;i<7;++i){const double f=i/7.,g=(i+1)/7.;b.loft(y+tall*f,y+tall*g,{x,z,wide(f),wide(f),wide(f)*.99},{x,z,wide(g),wide(g),wide(g)*.99},Ashlar);if(i%2)b.ring(x,z,y+tall*g-.2,y+tall*g+.15,wide(g)+.12,wide(g)+.12,.25,Rust);}
        b.ring(x,z,y+tall,y+tall+.5,wide(1)+.08,wide(1)+.08,.35,Granite);b.drum(x,z,y+tall,y+tall+.06,wide(1)-.3,wide(1)-.3,Dark);
    }
    // What is for sale under an awning: a counter on trestles against the foot of the wall, clear of the doors, and on it what this house makes or trades. Dice of its own.
    // wall: where the counter's back stands; under: the height from which things hang below the sheet.
    void wares(P at,int i,double x,double half,double wall,double under,double free=9){Dice g(unsigned(std::lround(at.x*37)*7919+std::lround(at.z*41)*104729+std::lround(at.y*13))+unsigned(i)*7907u+3301u);if(half<.45||!g.odds(.72))return;if(free<Passage+.52){++bare;return;}const bool front=free>Passage+1.16;++(front?wide:slim);
        const double deep=std::min(g.of(.46,.62),free-Passage-.04),top=g.of(.74,.84),a=x-half,c=x+half,mid=wall-deep/2;const int kind=int(g.of(0,4.999));
        for(int k=0;k<3;++k)b.box(a,c,top-.035,top,wall-deep*(k+1)/3+.006,wall-deep*k/3-.006,Timber);for(double q:{a+.14,c-.14}){b.box(q-.03,q+.03,0,top-.035,wall-deep+.04,wall-deep+.10,Timber);b.box(q-.03,q+.03,0,top-.035,wall-.10,wall-.04,Timber);b.box(q-.02,q+.02,.22,.28,wall-deep+.10,wall-.10,Timber);}
        if(g.odds(.55))b.box(a+.02,c-.02,top-g.of(.26,.44),top+.004,wall-deep-.018,wall-deep-.004,g.odds(.5)?Cloth:g.odds(.5)?Saffron:Indigo);      // a cloth hangs over the edge
        const auto jar=[&](double u,double z,double y,double r,double h,int m){b.loft(y,y+h*.6,{u,z,r*.6,r*.6,r*.25},{u,z,r,r,r*.45},m);b.loft(y+h*.6,y+h,{u,z,r,r,r*.45},{u,z,r*.5,r*.5,r*.2},m);};
        if(kind==0){for(double u=a+.16;u<c-.12;u+=g.of(.24,.34)){const double r=g.of(.07,.12);jar(u,mid+g.of(-.09,.09),top,r,r*g.of(1.8,3.),g.odds(.5)?Clay:g.odds(.5)?Brick:Ceramic);}if(front)for(int k=0;k<2;++k)jar(a+.30+k*.52,wall-deep-.24,0,g.of(.15,.21),g.of(.40,.62),Clay);}      // a potter
        else if(kind==1){int n=0;for(double u=a+.10;u<c-.08;u+=.135,++n)for(int k=0;k<2+(g.odds(.5)?1:0);++k)b.rod({u+.03*(k%2),top+.055+k*.10,wall-deep+.06},{u+.03*(k%2),top+.055+k*.10,wall-.05},.052,g.odds(.3)?Indigo:g.odds(.35)?Saffron:g.odds(.4)?Olive:g.odds(.5)?Wool:Rose);}      // rolls of cloth, their ends to the street
        else if(kind==2){for(double u=a+.22;u<c-.18;u+=.42){const double r=.175,z=mid;b.ring(u,z,top,top+.13,r,r,.022,Timber);const int m=g.odds(.4)?Ochre:g.odds(.4)?Sage:g.odds(.5)?Rose:Bone;for(int k=0;k<7;++k){const double w=k*1.0472,q=k==6?0:.095;b.put(Oval,{u+q*std::cos(w),top+(k==6?.15:.10),z+q*std::sin(w)},{.056,.048,.056},m);}}
            if(front)b.box(a+.1,a+.62,0,.34,wall-deep-.48,wall-deep-.08,Timber);if(front)for(int k=0;k<6;++k)b.put(Oval,{a+.19+.17*(k%3),.36,wall-deep-.38+.19*(k/3)},{.082,.066,.082},Clay);}      // food in baskets, a crate in front
        else if(kind==3){for(double u=a+.18;u<c-.14;u+=g.of(.30,.40)){const double r=g.of(.09,.14);b.loft(top,top+r*.75,{u,mid,r*.5,r*.5,r*.5},{u,mid,r,r,r},g.odds(.8)?Bronze:Copper);}for(double u=a+.2;u<c-.1;u+=.36){const double l=g.of(.20,.30),r=g.of(.075,.115),z=wall-deep-.12;const int m=g.odds(.6)?Bronze:Dark;b.rod({u,under,z},{u,under-.05,z},.006,Dark);b.box(u-.011,u+.011,under-l,under-.04,z-.004,z+.004,m);const P q{u,under-l-r+.01,z};Solid& s=b.put(Cylinder,q,{r,.022,r},m);s.u=b.turn({1,0,0});s.v=b.turn({0,0,-1});s.w=s.u.cross(s.v);}b.rod({a,under,wall-deep-.12},{c,under,wall-deep-.12},.014,Dark);}      // a coppersmith: bowls below, pans above
        else {for(double u=a+.15;u<c-.12;u+=.27){const double h=g.of(.10,.24);b.box(u-.10,u+.10,top,top+h,mid-.13,mid+.13,g.odds(.5)?Timber:Tuff);if(g.odds(.5))b.box(u-.075,u+.075,top+h,top+h+.09,mid-.09,mid+.10,g.odds(.5)?Ochre:Dark);}if(front)b.rod({c-.2,.02,wall-deep-.2},{c-.06,1.35,wall-.03},.018,Timber);if(front)b.rod({c-.34,.02,wall-deep-.2},{c-.24,1.45,wall-.03},.018,Timber);}      // tools and boxes
    }
    // A shop window of any house: a heat awning of sheet on two arms, goods below it. x, z: the window in the house's frame. Two of three have one.
    void stall(double x,double z){goods.push_back({b.at,b.yaw,{},1,x,.9,z,0,true});}
    void put(const Goods& o){const double x=o.x,z=o.wall;const P w=b.at+b.turn({x,0,z});Dice g(unsigned(std::lround(w.x*37)*7919+std::lround(w.z*41)*104729)+6101u);if(!g.odds(.66))return;const double half=g.of(.80,1.0),out=g.of(.85,1.2),y=2.95,wall=z+.12,c=.94,q=.34;
        Solid& s=b.put(Box,{x,y-.18,wall-out*.5},{half,.018,out*.54},g.odds(.4)?SheetOchre:g.odds(.5)?SheetSlate:SheetRed);s.v=b.turn({0,c,-q});s.w=b.turn({0,q,c});s.u=s.v.cross(s.w);for(int k:{-1,1})b.rod({x+k*(half-.08),y-.75,wall},{x+k*(half-.08),y-.34,wall-out+.12},.022,Dark);
        const double free=room(x,wall-.18,half);wares(w,1,x,half-.08,wall-.18,y-.46,free);
        const auto form=[&](const char* who,double u,double v,double spin){const P q=b.at+b.turn({u,0,v});std::fprintf(stderr,"form %s %.2f %.2f %.2f %.3f %d\n",who,q.x,q.y+.02,q.z,b.yaw+spin,1+int(g.of(0,4.999)));};      // a form looks along its own +z; the street lies towards -z
        if(evening&&free>Passage+1.16&&g.odds(.5)){form("seller",x+(g.odds(.5)?1:-1)*(half+.30),wall-.50,M_PI);if(g.odds(.7))form(g.odds(.35)?"hamper":g.odds(.5)?"stander":"listener",x+g.of(-.35,.35),wall-1.35,g.of(-.3,.3));}}
    // What use puts on a street front. Dice of its own, from the place, so that the town keeps its plan. n columns of openings; the doors are at `door` and, with two, at door+2.
    void dress(P at,double w,int floors,int n,int door,int doors,double storey,double H,double hx,double hz,double lean,int m){
        Dice e(unsigned(std::lround(at.x*37)*7919+std::lround(at.z*41)*104729+std::lround(at.y*13))+17u);const auto front=[&](double y){return -(hz-lean*(y+.4)/(H+.4));};const auto col=[&](int i){return -hx+1.2+(w-2.4)*(i+.5)/n;};const auto isDoor=[&](int i){return i==door||(doors==2&&i==(door+2)%n);};
        if(m!=Plaster&&m!=SheetBare&&e.odds(.42)){const double y0=1.12,y1=e.odds(.6)?storey-.1:std::min(H-.4,2*storey-.1);b.loft(y0,y1,{0,front(y0)+.20,hx-.05,.25,.02},{0,front(y1)+.20,hx-.05-.03*(y1-y0),.25,.02},e.odds(.6)?Plaster:Tuff);}      // limewashed below, as high as a ladder reaches
        for(int i=0;i<n;++i)if(isDoor(i)){const double x=col(i),wall=front(1.75),z=std::min(wall,-hz-.03);      // the door stands before the stone foot of the wall, which is 16 cm proud: behind it only its upper half was seen
            if(evening)filled(way(b.at+b.turn({x,0,z})),x,z-.11,.66,2.1);else if(openDoor(at,i)){      // two leaves, folded out against the stone frame; behind them the room itself, without glass
                for(int s:{-1,1}){for(int k=0;k<2;++k)b.box(std::min(s*.66,s*.705)+x,std::max(s*.66,s*.705)+x,.05,2.1,z-.12-.34*(k+1)+.012,z-.12-.34*k-.012,Timber);b.box(std::min(s*.645,s*.66)+x,std::max(s*.645,s*.66)+x,1.02,1.11,z-.76,z-.16,Rust);}b.ring(x+.625,z-.70,1.02,1.05,.05,.05,.016,Bronze);      // as many bodies as the shut door: colours further on count them
                b.box(x-.66,x+.66,.05,2.1,z-.150,z-.11,Workpane);Rooms::glaze(b.all.back(),int(std::llabs(std::llround(at.x*10)*31+std::llround(at.z*10)*17+i)%100000),.66,1.075,2.9,roomBehind(at,i),1,2.8);b.all.back().s[7]=2;
            }else{for(int k=0;k<5;++k)b.box(x-.70+k*.28+.012,x-.70+(k+1)*.28-.012,.05,2.1,z-.150,z-.11,Timber);for(double y:{.35,1.75})b.box(x-.68,x+.5,y,y+.09,z-.168,z-.145,Rust);b.ring(x+.5,z-.19,1.02,1.05,.06,.06,.018,Bronze);}b.box(x-.72,x+.72,2.1,2.18,z-.17,z-.05,Granite);b.box(x-.66,x+.66,2.2,2.48,z-.135,z-.115,Workpane);Rooms::glaze(b.all.back(),int(e.next()%100000),.66,.14,2.6,Rooms::Living,1,2.8);for(double q:{-.22,.22})b.box(x+q-.02,x+q+.02,2.18,2.5,z-.16,z-.10,Dark);
            if(e.odds(.5)){const double q=x+(e.odds(.5)?1:-1)*1.0;b.box(q-.13,q+.13,1.55,1.85,wall-.60,wall-.55,Copper);}      // name plate
            if(floors>1&&e.odds(.55)){const double y=storey-.02,q=front(y),r=1.15,out=e.of(.95,1.35);b.box(x-r,x+r,y,y+.18,q-out,q+.2,Granite);for(int s:{-1,1})b.loft(y-.75,y,{x+s*(r-.25),q+.05,.13,.12,.02},{x+s*(r-.25),q-out*.42,.13,out*.42,.02},Granite);
                for(int s=0;s<=8;++s)b.rod({x-r+.06+s*(2*r-.12)/8,y+.18,q-out+.06},{x-r+.06+s*(2*r-.12)/8,y+1.12,q-out+.06},.016,Dark);b.rod({x-r+.06,y+1.12,q-out+.06},{x+r-.06,y+1.12,q-out+.06},.03,Dark);for(int s:{-1,1}){b.rod({x+s*(r-.06),y+1.12,q-out+.06},{x+s*(r-.06),y+1.12,q},.03,Dark);for(double a=.35;a<out;a+=.3)b.rod({x+s*(r-.06),y+.18,q-out+.06+a},{x+s*(r-.06),y+1.12,q-out+.06+a},.016,Dark);}
                if(e.odds(.5))b.box(x-r*.8,x-r*.8+e.of(.6,1.2),y+.35,y+1.14,q-out+.0,q-out+.03,e.odds(.5)?Cloth:Saffron);}}
        else if(e.odds(.5)){const double x=col(i),y=2.95,z=front(y),half=std::min(1.5,(w-2.4)/n*.5-.1),out=e.of(.9,1.4);      // a heat awning of sheet over the shop window
            Solid& s=b.put(Box,{x,y-.18,z-out*.5},{half,.018,out*.54},e.odds(.45)?SheetOchre:e.odds(.5)?SheetSlate:SheetRed);const double c=.94,q=.34;s.v=b.turn({0,c,-q});s.w=b.turn({0,q,c});s.u=s.v.cross(s.w);for(int k:{-1,1})b.rod({x+k*(half-.08),y-.75,z},{x+k*(half-.08),y-.34,z-out+.12},.022,Dark);
            if(evening)goods.push_back({b.at,b.yaw,at,i,x,half-.12,-hz-.20,y-.42,false});else wares(at,i,x,half-.12,-hz-.20,y-.42);
            if(e.odds(.7)){const double q=x+half+.12;b.rod({q,y-.05,z},{q,y-.05,z-.85},.022,Dark);b.box(q-.02,q+.02,y-.72,y-.12,z-.80,z-.24,e.odds(.5)?Copper:Timber);b.box(q-.026,q+.026,y-.62,y-.22,z-.70,z-.34,e.odds(.5)?Ochre:White);}}      // sign across the street
        {const double x=(e.odds(.5)?1:-1)*(hx-.35-.03*H);b.rod({x,.2,front(.2)-.10},{x*.985,H-.3,front(H-.3)-.10},.055,e.odds(.5)?Copper:Rust);for(double y=1.2;y<H-.5;y+=2.1)b.box(x-.1,x+.1,y,y+.07,front(y)-.17,front(y)+.05,Dark);}      // rain water and steam go down here
        for(int f=1;f<floors;++f)for(int i=0;i<=n;++i)if(e.odds(.22)){const double x=std::clamp(-hx+1.2+(w-2.4)*i/n,-hx+1.1,hx-1.1),y=f*storey+.35,z=front(y)-.05;b.box(x-.035,x+.035,y-.32,y+.32,z-.03,z+.1,Rust);b.box(x-.2,x+.2,y-.035,y+.035,z-.03,z+.1,Rust);}      // tie anchors hold the fronts
    }
    void shop(){for(size_t k=1;k<12&&k<=b.all.size();++k)if(Solid& s=b.all[b.all.size()-k];s.mat==Workpane){if(s.s[7]!=4)s.s[7]=3;return;}}      // the window just made has display lamps behind it
    // Chimneys by their use: a kitchen has a few clay pots on one stack, a bath a short wide flue under a copper cowl, a forge a tall round one with iron bands, a cellar only a vent. Old ones lean. Dice of the place.
    void flue(double x,double z,double y,double fall,Dice& e){
        const double lx=e.odds(.5)?e.of(-.55,.55):0,lz=e.odds(.4)?e.of(-.35,.35):0;const int use=int(e.of(0,3.999));
        if(use==0){const int n=2+int(e.of(0,3.5));const double t=e.of(1.0,2.4),h=.22*n+.12;b.loft(y-.3,y+t,{x,z,h,.34,.03},{x+lx*.5,z+lz*.5,h,.31,.03},e.odds(.5)?Brick:Ashlar);b.box(x+lx*.5-h-.08,x+lx*.5+h+.08,y+t,y+t+.12,z+lz*.5-.42,z+lz*.5+.42,Granite);for(int i=0;i<n;++i){const double q=x+lx*.5-h+.33+i*.44-.10,p=e.of(.35,.95);b.drum(q,z+lz*.5,y+t+.12,y+t+.12+p,.13,.13,Brick);b.drum(q,z+lz*.5,y+t+.12+p,y+t+.15+p,.11,.11,Dark);}}
        else if(use==1){const double t=e.of(.8,1.5),r=e.of(.45,.7);b.drum(x,z,y-.3,y+t,r,r,Ashlar);b.ring(x,z,y+t-.2,y+t,r+.08,r+.08,.2,Granite);for(int s:{-1,1})b.box(x+s*r*.6-.05,x+s*r*.6+.05,y+t,y+t+.4,z-.05,z+.05,Dark);b.dome(x,z,y+t+.38,y+t+.38+r*.8,r*1.25,r*.8,.05,Copper);}
        else if(use==2){const double t=std::min(fall+e.of(3.2,6.8),9.),r=e.of(.42,.62);b.loft(y-.3,y+t*.72,{x,z,r*1.25,r*1.25,r*.6},{x+lx*.72,z+lz*.72,r*.92,r*.92,r*.45},Brick);b.loft(y+t*.72,y+t,{x+lx*.72,z+lz*.72,r*.93,r*.93,r*.46},{x+lx,z+lz,r*.8,r*.8,r*.4},Quarry);b.ring(x+lx*.72,z+lz*.72,y+t*.70,y+t*.74,r*1.05,r*1.05,.12,Rust);b.ring(x+lx,z+lz,y+t-.12,y+t+.14,r,r,.24,Granite);b.drum(x+lx,z+lz,y+t,y+t+.05,r*.7,r*.7,Dark);}
        else{const double t=e.of(.5,1.1);b.box(x-.3,x+.3,y-.3,y+t,z-.3,z+.3,Tuff);b.box(x-.31,x+.31,y+t*.55,y+t*.85,z-.2,z+.2,Dark);b.loft(y+t,y+t+.3,{x,z,.42,.42,.02},{x,z,.05,.42,.02},Quarry);}
    }
    void house(P at,double yaw,double w,double deep,int floors,bool hot){
        const P was=b.at;const double turn=b.yaw;b.at=at;b.yaw=yaw;++count;low.clear();const double storey=3.5,H=storey*floors+d.of(.1,.8),hx=w/2,hz=deep/2,lean=.045*H,kind=d.of(0,1);const int m=light?(kind<.55?Plaster:SheetBare):kind<.17?White:kind<.55?Ashlar:kind<.70?Tuff:kind<.88?Plaster:Ochre;if(light)hot=false;
        b.loft(-.4,H,{0,0,hx,hz,.35},{0,lean*.2,hx-.03*H-.02,hz-lean*.8,.45},m);b.loft(-.4,1.1,{0,0,hx+.04,hz+.16,.35},{0,0,hx+.02,hz+.07,.35},Granite);
        const auto front=[&](double y){return -(hz-lean*(y+.4)/(H+.4))-.0;};
        const int doors=w>9?2:1;const int n=std::max(1,int((w-2)/3.1));const int door=int(d.of(0,n));
        for(int f=0;f<floors;++f)for(int i=0;i<n;++i){const double x=-hx+1.2+(w-2.4)*(i+.5)/n,y=f*storey+1.75;const double z=front(y);
            if(f==0&&(i==door||(doors==2&&i==(door+2)%n))){low.push_back(x);b.box(x-1.15,x-.72,-.1,2.55,z-.55,z+.6,Granite);b.box(x+.72,x+1.15,-.1,2.55,z-.55,z+.6,Granite);b.box(x-1.35,x+1.35,2.5,3.0,z-.85,z+.6,Granite);b.box(x-.72,x+.72,0,2.5,z-.12,z-.04,Timber);b.box(x-1.2,x+1.2,-.1,.16,z-.78,z,Slab);b.loft(-.3,.075,{x,z-.52,1.36,.58,.05},{x,z-.52,1.33,.55,.05},Granite);Houses2::hood(b,{x,2.32,z-.62},.10);continue;}
            if(light)window(x,y+.15,z,std::min(1.15,(w-2.4)/n*.5-.4),d.of(.85,1.05),w/n);else if(f==0&&!hot&&d.odds(.6))window(x,y-.05,z,std::min(1.15,(w-2.4)/n*.5-.42),.95,w/n,d.odds(.45)?Rooms::Tea:Rooms::Craft),shop();      // on the street side the ground floor works and sells
            else if(d.odds(.74)){window(x,y+d.of(-.1,.25),z,d.of(.34,.52),f?d.of(.42,.62):.42,w/n);if(f==0&&!hot&&(unsigned(std::lround(at.x*37)*31+std::lround(at.z*41)*17+i*7)*2654435761u>>16)%100<70)for(size_t k=1;k<12&&k<=b.all.size();++k)if(Solid& s=b.all[b.all.size()-k];s.mat==Workpane){if(s.s[7]!=4){s.s[4]=Rooms::Craft+1;s.s[7]=3;}break;}}      // small workshops too are at work by day; chosen by the place, the dice of the town stay
            if(evening&&f==0&&(unsigned(std::lround(at.x*37)*131+std::lround(at.z*41)*7+i*13)*2654435761u>>16)%100<55)for(size_t k=1;k<14&&k<=b.all.size();++k)if(Solid& s=b.all[b.all.size()-k];s.mat==Workpane){if(s.s[7]==0)s.s[7]=4;break;}      // behind every second window on the street somebody is up
        }
        lots().put(at.x,at.y,at.z,yaw,hx,H,hz,unsigned(std::llround(at.x*10)*7919+std::llround(at.z*10)*104729)|1u);dress(at,w,floors,n,door,doors,storey,H,hx,hz,lean,m);if(!hot&&!light)lantern(at,w,n,floors,storey,H,hz,lean);
        for(int f=1;f<floors;++f)if(d.odds(.5))b.box(-hx+.1,hx-.1,f*storey-.05,f*storey+.13,front(f*storey)-.12,front(f*storey)+.3,Granite);
        if(!hot&&!light&&floors>1){b.yaw=yaw+M_PI;for(int f=1;f<floors;++f)for(int i=0;i<n;++i)if(d.odds(.55)){const double y=f*storey+1.8;window(-hx+1.2+(w-2.4)*(i+.5)/n,y,-(hz-lean*(y+.4)/(H+.4)*.6),d.of(.26,.38)*(f>1?1.35:1),d.of(.36,.5)*(f>1?1.3:1),w/n);}b.yaw=yaw;}      // above the low row the backs have small windows too
        if(hot){                                                                                       // the second skin: bright sheets on a frame, one or two have been replaced
            const double z=hz+.95;const int k=std::max(2,int(w/1.6));for(int i=0;i<k;++i)for(int f=0;f<floors;++f){if(d.odds(.05))continue;const double a=-hx+w*i/k,q=f*storey+.5;b.box(a+.05,a+w/k-.05,q,q+storey-.25,z,z+.05,d.odds(.14)?Rust:d.odds(.2)?SheetSlate:SheetBare);}
            for(int i=0;i<=k;i+=2){const double a=-hx+w*i/k;b.rod({a,0,z-.12},{a,H-.2,z-.12},.055,Dark);b.rod({a,H-.5,z-.12},{a,H-.7,hz-lean},.04,Dark);}
        }
        // Roof: parapet and vault, dome, or terrace; on it what the house needs to stay cool.
        const double rx=hx-.03*H-.02,rz=hz-lean*.8,zc=lean*.2,r=d.of(0,1);for(int e:{-1,1}){b.box(-rx,rx,H-.02,H+.85,zc+e*(rz-.2)-.2,zc+e*(rz-.2)+.2,m);b.box(e*(rx-.2)-.2,e*(rx-.2)+.2,H-.02,H+.85,zc-rz+.4,zc+rz-.4,m);}
        const double free=rx-1.2;double used=0;
        // What is seen from above: people live under the roof too. Dice of its own, from the place, so the town around keeps its plan.
        Dice up(uint64_t(std::llround(at.x*10)+(1ll<<30))*2654435761ull^uint64_t(std::llround(at.z*10)+(1ll<<29)));
        const auto gableEnds=[&](double x,double q){if(q<2.4)return;for(int e:{0,1})if(up.odds(.8)){b.yaw=yaw+e*M_PI;window(e?-x:x,H+1.56,(e?-1:1)*zc-(rz-.6),up.of(.42,.62),.42,2*q,up.odds(.6)?Rooms::Sleep:Rooms::Living,&up);}b.yaw=yaw;};
        if(r<.42){const double R=std::min(rz-.7,2.9);const int v=std::max(1,int(free*2/(2*R*.9)));const double q=std::min(R,free/v);for(int i=0;i<v;++i){Solid& s=b.put(Cylinder,{-free+q+2*q*i,H,zc},{q*.94,rz-.6,q*.9},Plaster);const P u=b.turn({1,0,0}),t=b.turn({0,0,1});s.u=u;s.v=t;s.w=u.cross(t);gableEnds(-free+q+2*q*i,q);}used=q*.9;}
        else if(r<.62){const double R=std::min(free,rz-.6);b.drum(0,zc,H-.1,H+.7,R,R,m);b.dome(0,zc,H+.7,H+.7+R*.72,R*.97,R*.75,.25,d.odds(.5)?Plaster:Copper);b.drum(0,zc,H+.6+R*.72,H+1.3+R*.75,.4,.4,Granite);used=R*.75+.7;}
        else{const double x=d.of(-.4,.4)*free;b.box(x-1.5,x+1.5,H-.1,H+2.4,zc-.2,zc+rz-.5,m);b.box(x-1.7,x+1.7,H+2.4,H+2.6,zc-.4,zc+rz-.4,Granite);{b.box(x-1.2,x-.4,H,H+2.0,zc-.27,zc-.19,Timber);Houses2::hood(b,{x-.8,H+2.12,zc-.5},.09);window(x+.62,H+1.35,zc-.2,.42,.45,2.6,Rooms::Study,&up);b.yaw=yaw+M_PI;window(-x,H+1.56,-(zc+rz-.5),.5,.42,2.6,Rooms::Living,&up);b.yaw=yaw;b.box(x-1.3,x+1.3,H+.42,H+.5,zc-rz+1.0,zc-rz+1.5,Timber);}if(rx>3.4)cooler(x>0?-rx+1.9:rx-1.9,zc,H,1.2,3.4);used=.2;const double c=x>0?-rx+.9:rx-.9;b.rod({c,H,zc-rz+.8},{c,H+2.3,zc-rz+.8},.04,Dark);Houses2::hood(b,{c,H+2.3,zc-rz+.8},.12);}
        if(floors>1&&d.odds(.42)){const double q=d.of(.8,1.15);catcher(d.odds(.5)?rx-q-.35:-rx+q+.35,zc+rz-q-.35,H,used+d.of(3.6,6.5),q,m);}
        {Dice e(uint64_t(std::llround(at.x*10)+(1ll<<30))*7919ull^uint64_t(std::llround(at.z*10)+(1ll<<29)));if(e.odds(.72)){flue((e.odds(.5)?1:-1)*(rx-1.0),zc-rz+1.1,H,used,e);if(e.odds(.18))flue(e.of(-.4,.4)*rx,zc+rz-.9,H,used,e);}}
        b.rod({-hx-.1,H+1.05,zc+rz-1.2},{hx+.1,H+1.05,zc+rz-1.2},.17,d.odds(.5)?Copper:Rust);               // the steam line goes on to the neighbour
        for(double x=-hx+1;x<hx;x+=3.2)b.rod({x,H-.1,zc+rz-1.2},{x,H+1.0,zc+rz-1.2},.05,Dark);
        b.at=was;b.yaw=turn;
    }
    // A landmark: a wind tower with four shafts round a stair, a ring of lamps for those who come over the lake.
    void tower(P at,double yaw,double tall,double r){
        const P was=b.at;const double turn=b.yaw;b.at=at;b.yaw=yaw;++towers;const double a=tall*.74,e=tall*.90;b.loft(-.5,a,{0,0,r*1.28,r*1.28,r*.35},{0,0,r,r,r*.28},Ashlar);b.loft(-.5,3.4,{0,0,r*1.42,r*1.42,r*.38},{0,0,r*1.32,r*1.32,r*.36},Granite);
        for(double y=9;y<a-3;y+=8.2){const double q=r*1.28-r*.28*y/a;b.loft(y,y+.55,{0,0,q+.28,q+.28,r*.36},{0,0,q+.24,q+.24,r*.36},Granite);for(int s=0;s<4;++s){b.yaw=yaw+s*M_PI/2;if((int(y)+s)%3)window(d.of(-.3,.3)*r,y+3.6,-q+.12,.36,.95,2.6);}b.yaw=yaw;}
        b.box(-r*.5,r*.5,a-.2,e,-r*.5,r*.5,Dark);for(int s=0;s<4;++s){b.yaw=yaw+s*M_PI/2;const int n=6;for(int i=0;i<n;++i){const double x=-r+.3+(2*r-.6)*i/(n-1.);b.loft(a-.3,e+.1,{x,-r+.75,.24,.75,.05},{x,-r+.75,.24,.75,.05},Ashlar);}b.box(-r-.5,r+.5,a-.5,a+.35,-r-.7,-r+.4,Granite);Houses2::hood(b,{0,a-1.1,-r-.55},.24);}b.yaw=yaw;
        b.loft(e,e+1.1,{0,0,r+.5,r+.5,.4},{0,0,r+.7,r+.7,.4},Granite);b.dome(0,0,e+1.1,tall,r*.86,tall-e-.9,.35,Copper);b.rod({0,tall-.4,0},{0,tall+4.5,0},.12,Dark);Houses2::hood(b,{0,tall+4.4,0},.2);
        b.box(-1.0,1.0,0,3.0,-r*1.42-.05,-r*1.2,Timber);Houses2::hood(b,{0,3.8,-r*1.42-.35},.16);
        const auto wall=[&](double y){return -(r*1.28-r*.28*(y+.5)/(a+.5));};      // lanterns: two beside the door, one on each side that looks along the street
        hang(-r*.86,5.1,wall(5.1),.78,.10);hang(r*.80,4.7,wall(4.7),.78,.10);for(int s:{1,3}){b.yaw=yaw+s*M_PI/2;hang(s==1?-r*.35:r*.42,s==1?5.3:4.6,wall(s==1?5.3:4.6),.82,.10);}b.yaw=yaw;b.at=was;b.yaw=turn;
    }
};
}
