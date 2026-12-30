#pragma once
// HOW PEOPLE BUILD BESIDE LAVA (Vesper). Walls as thick as a man is tall, battered, few small openings set deep under stone hoods; the side towards the glow has none:
// there a second skin of bright sheet stands off the wall and the air between carries the heat away. Wind catchers bring the cool air of the height down into the rooms,
// small cooling towers give the water's heat to the sky, lagged steam lines run from roof to roof. The roof is a vault or a dome, never a flat sheet.
//   lavaHouse(kit,b,d,at,yaw,w,deep,floors,hot)   at: middle of its foot, front towards local -z; hot: is the back turned to the lake
#include "ground.hpp"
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
            b.loft(c+.15,c+.24,{x,z-out,.15,.15,.05},{x,z-out,.03,.03,.01},Dark);b.loft(c+.20,c+.30,{x,z-out,.36,.36,.36},{x,z-out,.07,.07,.07},Rust);b.box(x-.085,x+.085,c-.20,c-.16,z-out-.085,z-out+.085,Dark);for(int p:{-1,1})for(int q:{-1,1})b.rod({x+p*.10,c+.16,z-out+q*.10},{x+p*.075,c-.17,z-out+q*.075},.008,Dark);b.put(Oval,{x,c,z-out},{r,r*1.25,r},Lamp).s[6]=22;}
    void lantern(P at,double w,int n,int floors,double storey,double H,double hz,double lean){Dice e(unsigned(std::lround(at.x*37)*7919+std::lround(at.z*41)*104729)+977u);const int all=e.odds(.42)?0:w>10&&e.odds(.30)?2:1;int last=-1;
        for(int k=0;k<all;++k){const int i=std::min(n,int(e.of(0,n+.999)));if(i==last)continue;last=i;const double hx=w/2,x=std::clamp(-hx+1.2+(w-2.4)*i/n,-hx+.55,hx-.55),y=floors>1?storey+e.of(.75,1.05):std::min(H-.25,storey+.25),z=-(hz-lean*(y+.4)/(H+.4)),out=e.of(.62,.80),r=.085;
            hang(x,y,z,out,r);}}
    HouseKit& kit;Build& b;Dice& d;int count=0,towers=0;bool light=false;      // light: the way of the newest houses: pale thin walls, wide windows, no second skin
    // A real room behind each pane, as everywhere in the kit; a stone frame a hand proud, a hood over it.
    void window(double x,double y,double z,double hw,double hh,double room,int use=-1,Dice* own=nullptr){Dice& d=own?*own:this->d;
        b.box(x-hw-.22,x-hw,y-hh-.05,y+hh+.05,z-.34,z+.25,Granite);b.box(x+hw,x+hw+.22,y-hh-.05,y+hh+.05,z-.34,z+.25,Granite);b.box(x-hw-.32,x+hw+.32,y-hh-.24,y-hh,z-.40,z+.25,Granite);b.box(x-hw-.34,x+hw+.34,y+hh,y+hh+.26,z-.62,z+.25,Granite);
        b.box(x-hw,x+hw,y-hh,y+hh,z-.24,z-.20,Workpane);Rooms::glaze(b.all.back(),int(d.next()%100000),hw,hh,room,use>=0?use:d.odds(.5)?Rooms::Living:d.odds(.5)?Rooms::Kitchen:Rooms::Study,1,2*hh+.8);      // the glass sits near the front of the stone frame: seen along the street a window must not vanish in its reveal
        if(hw>.40){const int k=std::max(1,int(std::lround(2*hw/.55))-1);for(int i=1;i<=k;++i){const double q=x-hw+2*hw*i/(k+1.);b.box(q-.022,q+.022,y-hh,y+hh,z-.275,z-.235,Dark);}b.box(x-hw,x+hw,y+hh*.36,y+hh*.36+.04,z-.272,z-.238,Dark);}      // iron bars: a pane is never one large sheet
        if(d.odds(.35))b.box(x-hw-.02,x+hw*d.of(-.3,.4),y-hh,y+hh,z-.31,z-.27,Rust);                      // a shutter, half drawn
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
    // What use puts on a street front. Dice of its own, from the place, so that the town keeps its plan. n columns of openings; the doors are at `door` and, with two, at door+2.
    void dress(P at,double w,int floors,int n,int door,int doors,double storey,double H,double hx,double hz,double lean,int m){
        Dice e(unsigned(std::lround(at.x*37)*7919+std::lround(at.z*41)*104729+std::lround(at.y*13))+17u);const auto front=[&](double y){return -(hz-lean*(y+.4)/(H+.4));};const auto col=[&](int i){return -hx+1.2+(w-2.4)*(i+.5)/n;};const auto isDoor=[&](int i){return i==door||(doors==2&&i==(door+2)%n);};
        if(m!=Plaster&&m!=SheetBare&&e.odds(.42)){const double y0=1.12,y1=e.odds(.6)?storey-.1:std::min(H-.4,2*storey-.1);b.loft(y0,y1,{0,front(y0)+.20,hx-.05,.25,.02},{0,front(y1)+.20,hx-.05-.03*(y1-y0),.25,.02},e.odds(.6)?Plaster:Tuff);}      // limewashed below, as high as a ladder reaches
        for(int i=0;i<n;++i)if(isDoor(i)){const double x=col(i),wall=front(1.75),z=std::min(wall,-hz-.03);      // the door stands before the stone foot of the wall, which is 16 cm proud: behind it only its upper half was seen
            if(openDoor(at,i)){      // two leaves, folded out against the stone frame; behind them the room itself, without glass
                for(int s:{-1,1}){for(int k=0;k<2;++k)b.box(std::min(s*.66,s*.705)+x,std::max(s*.66,s*.705)+x,.05,2.1,z-.12-.34*(k+1)+.012,z-.12-.34*k-.012,Timber);b.box(std::min(s*.645,s*.66)+x,std::max(s*.645,s*.66)+x,1.02,1.11,z-.76,z-.16,Rust);}b.ring(x+.625,z-.70,1.02,1.05,.05,.05,.016,Bronze);      // as many bodies as the shut door: colours further on count them
                b.box(x-.66,x+.66,.05,2.1,z-.150,z-.11,Workpane);Rooms::glaze(b.all.back(),int(std::llabs(std::llround(at.x*10)*31+std::llround(at.z*10)*17+i)%100000),.66,1.075,2.9,roomBehind(at,i),1,2.8);b.all.back().s[7]=2;
            }else{for(int k=0;k<5;++k)b.box(x-.70+k*.28+.012,x-.70+(k+1)*.28-.012,.05,2.1,z-.150,z-.11,Timber);for(double y:{.35,1.75})b.box(x-.68,x+.5,y,y+.09,z-.168,z-.145,Rust);b.ring(x+.5,z-.19,1.02,1.05,.06,.06,.018,Bronze);}b.box(x-.72,x+.72,2.1,2.18,z-.17,z-.05,Granite);b.box(x-.66,x+.66,2.2,2.48,z-.135,z-.115,Workpane);Rooms::glaze(b.all.back(),int(e.next()%100000),.66,.14,2.6,Rooms::Living,1,2.8);for(double q:{-.22,.22})b.box(x+q-.02,x+q+.02,2.18,2.5,z-.16,z-.10,Dark);
            if(e.odds(.5)){const double q=x+(e.odds(.5)?1:-1)*1.0;b.box(q-.13,q+.13,1.55,1.85,wall-.60,wall-.55,Copper);}      // name plate
            if(floors>1&&e.odds(.55)){const double y=storey-.02,q=front(y),r=1.15,out=e.of(.95,1.35);b.box(x-r,x+r,y,y+.18,q-out,q+.2,Granite);for(int s:{-1,1})b.loft(y-.75,y,{x+s*(r-.25),q+.05,.13,.12,.02},{x+s*(r-.25),q-out*.42,.13,out*.42,.02},Granite);
                for(int s=0;s<=8;++s)b.rod({x-r+.06+s*(2*r-.12)/8,y+.18,q-out+.06},{x-r+.06+s*(2*r-.12)/8,y+1.12,q-out+.06},.016,Dark);b.rod({x-r+.06,y+1.12,q-out+.06},{x+r-.06,y+1.12,q-out+.06},.03,Dark);for(int s:{-1,1}){b.rod({x+s*(r-.06),y+1.12,q-out+.06},{x+s*(r-.06),y+1.12,q},.03,Dark);for(double a=.35;a<out;a+=.3)b.rod({x+s*(r-.06),y+.18,q-out+.06+a},{x+s*(r-.06),y+1.12,q-out+.06+a},.016,Dark);}
                if(e.odds(.5))b.box(x-r*.8,x-r*.8+e.of(.6,1.2),y+.35,y+1.14,q-out+.0,q-out+.03,e.odds(.5)?Cloth:Saffron);}}
        else if(e.odds(.5)){const double x=col(i),y=2.95,z=front(y),half=std::min(1.5,(w-2.4)/n*.5-.1),out=e.of(.9,1.4);      // a heat awning of sheet over the shop window
            Solid& s=b.put(Box,{x,y-.18,z-out*.5},{half,.018,out*.54},e.odds(.45)?SheetOchre:e.odds(.5)?SheetSlate:SheetRed);const double c=.94,q=.34;s.v=b.turn({0,c,-q});s.w=b.turn({0,q,c});s.u=s.v.cross(s.w);for(int k:{-1,1})b.rod({x+k*(half-.08),y-.75,z},{x+k*(half-.08),y-.34,z-out+.12},.022,Dark);
            if(e.odds(.7)){const double q=x+half+.12;b.rod({q,y-.05,z},{q,y-.05,z-.85},.022,Dark);b.box(q-.02,q+.02,y-.72,y-.12,z-.80,z-.24,e.odds(.5)?Copper:Timber);b.box(q-.026,q+.026,y-.62,y-.22,z-.70,z-.34,e.odds(.5)?Ochre:White);}}      // sign across the street
        {const double x=(e.odds(.5)?1:-1)*(hx-.35-.03*H);b.rod({x,.2,front(.2)-.10},{x*.985,H-.3,front(H-.3)-.10},.055,e.odds(.5)?Copper:Rust);for(double y=1.2;y<H-.5;y+=2.1)b.box(x-.1,x+.1,y,y+.07,front(y)-.17,front(y)+.05,Dark);}      // rain water and steam go down here
        for(int f=1;f<floors;++f)for(int i=0;i<=n;++i)if(e.odds(.22)){const double x=std::clamp(-hx+1.2+(w-2.4)*i/n,-hx+1.1,hx-1.1),y=f*storey+.35,z=front(y)-.05;b.box(x-.035,x+.035,y-.32,y+.32,z-.03,z+.1,Rust);b.box(x-.2,x+.2,y-.035,y+.035,z-.03,z+.1,Rust);}      // tie anchors hold the fronts
    }
    void shop(){for(size_t k=1;k<12&&k<=b.all.size();++k)if(Solid& s=b.all[b.all.size()-k];s.mat==Workpane){s.s[7]=3;return;}}      // the window just made has display lamps behind it
    void house(P at,double yaw,double w,double deep,int floors,bool hot){
        const P was=b.at;const double turn=b.yaw;b.at=at;b.yaw=yaw;++count;const double storey=3.5,H=storey*floors+d.of(.1,.8),hx=w/2,hz=deep/2,lean=.045*H,kind=d.of(0,1);const int m=light?(kind<.55?Plaster:SheetBare):kind<.45?Quarry:kind<.75?Ashlar:Brick;if(light)hot=false;
        b.loft(-.4,H,{0,0,hx,hz,.35},{0,lean*.2,hx-.03*H-.02,hz-lean*.8,.45},m);b.loft(-.4,1.1,{0,0,hx+.04,hz+.16,.35},{0,0,hx+.02,hz+.07,.35},Granite);
        const auto front=[&](double y){return -(hz-lean*(y+.4)/(H+.4))-.0;};
        const int doors=w>9?2:1;const int n=std::max(1,int((w-2)/3.1));const int door=int(d.of(0,n));
        for(int f=0;f<floors;++f)for(int i=0;i<n;++i){const double x=-hx+1.2+(w-2.4)*(i+.5)/n,y=f*storey+1.75;const double z=front(y);
            if(f==0&&(i==door||(doors==2&&i==(door+2)%n))){b.box(x-1.15,x-.72,-.1,2.55,z-.55,z+.6,Granite);b.box(x+.72,x+1.15,-.1,2.55,z-.55,z+.6,Granite);b.box(x-1.35,x+1.35,2.5,3.0,z-.85,z+.6,Granite);b.box(x-.72,x+.72,0,2.5,z-.12,z-.04,Timber);b.box(x-1.2,x+1.2,-.1,.16,z-1.0,z,Slab);Houses2::hood(b,{x,2.32,z-.62},.10);continue;}
            if(light)window(x,y+.15,z,std::min(1.15,(w-2.4)/n*.5-.4),d.of(.85,1.05),w/n);else if(f==0&&!hot&&d.odds(.6))window(x,y-.05,z,std::min(1.15,(w-2.4)/n*.5-.42),.95,w/n,d.odds(.45)?Rooms::Tea:Rooms::Craft),shop();      // on the street side the ground floor works and sells
            else if(d.odds(.74)){window(x,y+d.of(-.1,.25),z,d.of(.34,.52),f?d.of(.42,.62):.42,w/n);if(f==0&&!hot&&(unsigned(std::lround(at.x*37)*31+std::lround(at.z*41)*17+i*7)*2654435761u>>16)%100<70)for(size_t k=1;k<12&&k<=b.all.size();++k)if(Solid& s=b.all[b.all.size()-k];s.mat==Workpane){s.s[4]=Rooms::Craft+1;s.s[7]=3;break;}}      // small workshops too are at work by day; chosen by the place, the dice of the town stay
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
