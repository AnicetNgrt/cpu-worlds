#pragma once
// THE MARKET OF A TOWN BESIDE LAVA: a square in the lee, on both sides a row of vaulted workshops open to it, stalls of stone between them, a cistern under a dome.
// What is made there lies in the open: castings, black glass, sulphur, fired clay, iron. Vaults because of the weight, steep backs because ash must slide off.
// Everything comes from a Dice of the place; no two bays of one row do the same work next to each other.
//   square(x,y,hx,hz)   middle of the square, level of the paving, half sizes (x is downstream); bays stand along z = +-hz and look to the middle
#include "wheel.hpp"
#include "streetlamps.hpp"
#include <map>
#include <string>
#include "ground.hpp"
#include "civ/works/plume.hpp"
namespace civ::rock {
// Every figure of its own costs 2.4 MB and a tenth of a second when a town is loaded; the houses of a whole town take less than forty of them. So a town has a cast of twelve for each kind
// of person, handed out in turn: the same one comes back only after eleven others.
inline unsigned cast(const char* who,unsigned seed){static thread_local std::map<std::string,unsigned> turn;return 1+(seed%12+5*turn[who]++)%12;}
struct Bazaar {
    HouseKit& kit;Build& b;Dice d;P blow;std::vector<P> doors;
    enum Work {Casting,Glass,Sulphur,Clay,Iron,Stores,Works};
    Bazaar(HouseKit& k,Build& q,unsigned seed,P wind):kit(k),b(q),d(seed*7331ull+5),blow(wind){}
    template<class F> void in(P at,double yaw,F f){const P was=b.at;const double turn=b.yaw;b.at=was+b.turn(at);b.yaw=turn+yaw;f();b.at=was;b.yaw=turn;}
    void form(const char* who,P q,double spin){const P w=b.at+b.turn(q);std::fprintf(stderr,"form %s %.2f %.2f %.2f %.3f %u\n",who,w.x,w.y+.02,w.z,b.yaw+spin,(d.next(),cast(who,7)));}
    // A stone or lump nobody shaped: a leaning block with broken corners.
    void lump(double x,double y,double z,double r,int m){const double a=d.of(0,3.14),l=d.of(-.3,.3)*r;b.loft(y-.1*r,y+r*d.of(.8,1.5),{x,z,r*d.of(.75,1.),r*d.of(.6,1.),r*.3},{x+l,z-l*.6,r*d.of(.25,.6),r*d.of(.2,.5),r*.15},m,a);}
    void heap(double x,double y,double z,double r,double h,int m){b.loft(y-.05,y+h*.55,{x,z,r,r*.92,r*.42},{x+.05*r,z,r*.52,r*.5,r*.24},m,d.of(0,3));b.loft(y+h*.5,y+h,{x+.05*r,z,r*.56,r*.54,r*.25},{x+.1*r,z,r*.08,r*.08,r*.03},m,d.of(0,3));for(int i=0;i<5;++i){const double a=d.of(0,6.28);lump(x+r*1.05*std::cos(a),y,z+r*.98*std::sin(a),d.of(.05,.13),m);}
        if(m==Saffron){      // as it is broken out at the vents: clods of every size with grey rock in them, held by a low ring of stones. Dice of its own, so that nothing else moves
            Dice e(unsigned(std::lround((b.at.x+x)*37)*7919+std::lround((b.at.z+z)*41)*104729)+911u);b.ring(x,z,y-.06,y+.17,r*1.13,r*1.08,.11,Quarry);
            for(int i=0;i<46;++i){const double t=std::pow(e.of(0,1),1.5),a=e.of(0,6.2832),q=r*(1-.88*t)*e.of(.86,1.),X=x+.1*r*t+q*std::cos(a),Z=z+q*.94*std::sin(a),Y=y+h*t*.92,c=e.of(.045,.15)*(1.15-.5*t);
                b.loft(Y-c*.7,Y+c*e.of(.6,1.1),{X,Z,c*e.of(.8,1.2),c*e.of(.7,1.1),c*.3},{X+c*e.of(-.3,.3),Z,c*e.of(.3,.7),c*e.of(.3,.6),c*.18},e.odds(.12)?AshLies:e.odds(.08)?Quarry:Saffron,e.of(0,3.1));}}}
    // Ash that lies behind something the wind has to go round: high and narrow at the thing, running out downwind.
    void drift(double x,double y,double z,double wide,double,double len){const P q=b.at+b.turn({x,y,z}),w=b.turn({blow.x,0,blow.z});ashFans().add({q.x,q.y,q.z,w.x,w.z,wide*1.35,len*1.25});}
    // A court nobody built on: a low wall, ash raked in lines round a few black stones, a bench.
    void garden(double y,double hx,double hz){
        for(int s:{-1,1}){b.box(-hx,hx,y-.2,y+.55,s*hz-.16,s*hz+.16,s<0&&false?Tuff:Quarry);b.box(s*hx-.16,s*hx+.16,y-.2,y+.55,-hz,s<0?hz:hz-2.2,Quarry);}b.box(-hx+.16,hx-.16,y-.1,y+.05,-hz+.16,hz-.16,AshLies);
        const double cx=d.of(-.4,.4)*hx,cz=d.of(-.3,.3)*hz;for(int i=0;i<3;++i)lump(cx+d.of(-1,1),y,cz+d.of(-1,1),d.of(.3,.8),i?Obsidian:Quarry);for(int i=0;i<4;++i)b.ring(cx,cz,y+.04,y+.075,1.5+.42*i,1.5+.42*i,.10,AshLies);
        b.box(hx-1.9,hx-.5,y,y+.45,-hz+.3,-hz+.8,Ashlar);if(d.odds(.3))form("bencher",{hx-1.2,y+.0,-hz+.55},M_PI);}
    // One vault, open in front (-z), `deep` metres long, half width hw. Returns the height of its springing above the floor.
    void bay(double x,double y,double hw,double deep,int m,int work){
        const double oh=hw-d.of(.62,.80),up=d.of(2.45,2.85),rise=oh*d.of(.62,.84),top=y+up+rise+d.of(.55,.8);
        for(int s:{-1,1}){b.loft(y-1.2,y+up,{x+s*(hw-.36),deep/2,.46,deep/2+.02,.05},{x+s*(oh+(hw-oh)/2),deep/2,(hw-oh)/2,deep/2,.05},m);b.box(x+s*(hw-.36)-.52,x+s*(hw-.36)+.52,y-.2,y+d.of(.45,.75),-.14,deep*.4,Quarry);b.box(std::min(x+s*oh,x+s*(oh-.16)),std::max(x+s*oh,x+s*(oh-.16)),y+up-.22,y+up,-.1,deep-.5,Granite);}
        b.arch(x,deep/2,y+up,top,hw,deep/2,oh,rise,Kit::Round,m);b.arch(x,-.06,y+up,y+up+rise+.46,oh+.42,.16,oh-.02,rise-.02,Kit::Round,Quarry);
        b.box(x-oh-.1,x+oh+.1,y-.5,y+up+rise*d.of(.15,.45),deep-.55,deep-.02,d.odds(.5)?Tuff:m);b.arch(x,deep/2-.1,y+up,y+up+rise+.08,oh+.08,deep/2-.35,oh-.05,rise-.05,Kit::Round,Plaster);for(int s:{-1,1})b.box(std::min(x+s*oh,x+s*(oh-.05)),std::max(x+s*oh,x+s*(oh-.05)),y+.9,y+up-.22,.3,deep-.6,Plaster);      // washed with pale ash inside; the back wall stops short of the vault, so air and daylight come in from behind
        b.box(x-hw,x+hw,y-1,y-.02,-1.5,deep,Slab);b.loft(y-.02,y+.005,{x,(deep-1.5)/2,hw,(deep+1.5)/2+.5,.02},{x,(deep-1.5)/2,hw,(deep+1.5)/2,.02},Slab);      // the sill is worn down to the paving: a walker of the live server stopped dead even at a lip of 1 cm
        b.loft(top,top+d.of(1.3,2.1),{x,deep/2,hw+.28,deep/2+.30,.05},{x,deep/2,.30,deep/2-.1,.02},d.odds(.6)?Slab:Tuff);b.box(x-.36,x+.36,top+1.2,top+1.2+d.of(.3,.9),.2,deep-.2,Granite);
        if(work==Casting||work==Glass||work==Clay){const double c=x+d.of(-.35,.35)*hw,z=deep-1.3,t=top+d.of(3.6,7.5);b.loft(top-.4,t,{c,z,.95,.95,.25},{c,z,.52,.52,.14},Brick);b.ring(c,z,t-.35,t,.66,.66,.22,Granite);b.drum(c,z,t-.3,t-.24,.5,.5,Dark);b.ring(c,z,top+1.9,top+2.15,.84,.84,.2,Rust);works::plume(b,"soot","foundry",{c,t+.02,z},.7,17,.35);}
        if(lampDice(b,{x,y,deep/2})<.7)hangLamp(b,{x,y+up+rise-.04,1.1},StreetLamp::Hung,std::max(.04,up+rise-.04-lampDrop(.14)-Free),.14,20);      // two workshops in three work on after dark
        goods(x,y+.005,oh-.25,deep-.7,work);
        if(d.odds(.6))form("worker",{x+(d.odds(.5)?1:-1)*d.of(1.7,std::max(1.8,oh*.8)),y,-.9},d.of(0,6.28));if(work==Sulphur){heap(x-std::max(2.75,oh*.95),y,-2.1,1.15,1.25,Saffron);heap(x-std::max(2.3,oh*.80),y,-3.5,.6,.55,Saffron);}if(work==Glass)for(int i=0;i<22;++i)lump(x+std::max(2.7,oh*.95)+d.of(-1.0,1.1),y,-2.0+d.of(-.8,.8),d.of(.12,.42),Obsidian);
    }
    // An aisle of 1.9 m down the middle stays free in every workshop: all goods stand to its left and right.
    void goods(double x,double y,double hx,double deep,int work){
        const double free=.95;
        const auto shelf=[&](double z,int m){for(int s:{-1,1})b.box(x+s*hx*.92-.05,x+s*hx*.92+.05,y,y+2.1,z-.45,z,Timber);for(double q:{.55,1.15,1.75}){b.box(x-hx*.95,x+hx*.95,y+q,y+q+.05,z-.45,z,Timber);if(m)for(double c=x-hx*.85;c<x+hx*.8;c+=d.of(.22,.5)){const double r=d.of(.06,.15);if(d.odds(.8))b.drum(c,z-.22,y+q+.05,y+q+.05+d.of(.12,.42),r,r,d.odds(.2)?Copper:m);}}};
        switch(work){
        case Casting:{      // beds of sand with the iron rims of the moulds, what came out of them stacked at the side, a ladle on its fork
            for(int i=0;i<3;++i){const double z=1.4+i*(deep-3)/3.,w=std::min(d.of(.8,1.15),(hx*.97-free-.24)/2),q=x-hx*.97+w+.12;b.box(q-w-.12,q+w+.12,y,y+.34,z-.75,z+.75,Rust);b.box(q-w,q+w,y,y+.30,z-.63,z+.63,i==1?Dark:Tuff);if(i!=1)for(int k=0;k<3;++k)b.box(q-w*.8+k*w*.62,q-w*.8+k*w*.62+w*.38,y+.2,y+.345,z-.45,z+.45,Dark);}
            for(int i=0;i<5;++i)b.box(x+std::max(free,hx*.38)+d.of(0,.08),x+hx*.95,y+.27*i,y+.27*i+.24,deep*.45+d.of(-.1,.1),deep*.45+1.7+d.of(-.1,.1),Quarry);
            b.loft(y+.1,y+.85,{x+hx*.55,1.5,.32,.32,.1},{x+hx*.55,1.5,.44,.44,.13},Rust);b.rod({x+hx*.55-.5,y+.72,1.5},{x+hx*.55+1.1,y+.72,1.5},.035,Dark);form("worker",{x-std::max(1.45,hx*.4),y,.2},M_PI*.1);break;}
        case Glass:{       // a beehive furnace, sheets of black glass on edge in a rack, broken glass to be melted again
            const double r=std::clamp((hx*.99-free-.06)/2,.70,1.35),c=x-free-.06-r,z=deep-.55-r;b.drum(c,z,y,y+.9,r,r,Brick);b.dome(c,z,y+.9,y+2.0,r,1.1,.3,Brick);b.box(c-.34,c+.34,y+.75,y+1.35,z-r-.06,z-r+.35,Dark);b.box(c-.55,c+.55,y+.6,y+.72,z-r-.4,z-r+.1,Granite);hangLamp(b,{c,y+1.06,z-r-.062},StreetLamp::Mouth,0,0,14);
            b.box(x+free,x+hx*.98,y,y+.12,.9,2.7,Timber);for(double q=x+free+.05;q<x+hx*.95;q+=.13)if(d.odds(.86)){const double h=d.of(.7,1.45);b.box(q,q+.022,y+.12,y+.12+h,1.0+d.of(0,.2),2.6,Obsidian);}
            for(int i=0;i<16;++i)lump(x+hx*.6+d.of(-.7,.7),y,deep*.62+d.of(-.6,.6),d.of(.08,.26),Obsidian);form("worker",{c,y,z-r-1.1},M_PI);break;}
        case Sulphur:{     // yellow heaps as they come from the vents, blocks as they leave
            heap(x-hx*.45,y,deep*.60,1.15,d.of(1.1,1.5),Saffron);heap(x+hx*.5,y,deep*.72,.8,.9,Saffron);
            for(int j=0;j<4;++j)for(int i=0;i<5-j;++i)for(int k=0;k<2;++k)if(d.odds(.95))b.box(x+free+(i+j*.5)*.36+d.of(-.02,.02),x+free+(i+j*.5)*.36+.33,y+.27*j,y+.27*j+.26,1.0+.62*k,1.0+.62*k+.57+d.of(-.03,.03),Saffron);
            for(int i=0;i<3;++i){const double q=x-hx*.86+(i%2)*.62,z=.7+i*.45+d.of(0,.2);b.loft(y,y+.42,{q,z,.20,.20,.06},{q,z,.28,.28,.08},Timber);b.loft(y+.36,y+.56,{q,z,.24,.24,.08},{q,z,.05,.05,.02},Saffron);}form("seller",{x-1.45,y,.1},0);break;}
        case Clay:{        // jars by size, tiles in stacks, a shelf of cups
            shelf(deep-.1,Brick);for(int i=0;i<11;++i){const double r=d.of(.16,.36),q=x-d.of(free+.38,std::max(free+.5,hx*.92)),z=d.of(.8,deep*.62),h=r*d.of(1.7,2.6);const int m=d.odds(.7)?Brick:Tuff;b.loft(y,y+h*.55,{q,z,r*.55,r*.55,r*.25},{q,z,r,r,r*.45},m);b.loft(y+h*.55,y+h*.9,{q,z,r,r,r*.45},{q,z,r*.45,r*.45,r*.2},m);b.ring(q,z,y+h*.9,y+h,r*.5,r*.5,r*.14,m);}
            for(int k=0;k<4;++k){const int n=6+int(d.of(0,12));const double q=x+hx*.55+(k%2)*.44,z=1.1+(k/2)*.75;for(int i=0;i<n;++i)b.box(q-.19+d.of(-.01,.01),q+.19,y+.035*i,y+.035*i+.028,z-.16,z+.16,Brick);}form("seller",{x+1.45,y,.2},.2);break;}
        case Iron:{        // bars on trestles, hoops on the wall, an anvil, wheels waiting for tyres
            for(int s:{0,1})b.box(x-hx*.9,x-free,y+.45,y+.55,1.0+s*2.2,1.12+s*2.2,Timber),b.box(x-hx*.9,x-hx*.8,y,y+.45,1.0+s*2.2,1.12+s*2.2,Timber),b.box(x-free-.12,x-free,y,y+.45,1.0+s*2.2,1.12+s*2.2,Timber);for(int i=0;i<13;++i)b.rod({x-hx*.88+i*(hx*.88-free-.1)/12,y+.58+.03*(i%3),.5+d.of(0,.5)},{x-hx*.88+i*(hx*.88-free-.1)/12+d.of(-.05,.0),y+.58+.03*(i%3),3.6+d.of(0,.7)},.022,d.odds(.5)?Rust:Dark);
            b.loft(y,y+.55,{x+free+.5,1.6,.26,.26,.05},{x+free+.5,1.6,.2,.2,.04},Granite);b.loft(y+.55,y+.80,{x+free+.5,1.6,.30,.11,.02},{x+free+.5,1.6,.42,.13,.02},Dark);for(int i=0;i<3;++i)wheel(b,{x+hx*(.55+.16*i),y+.62,deep*.72},.60,.18);shelf(deep-.1,Rust);form("worker",{x+hx*.45,y,.7},M_PI);break;}
        default:{          // sacks, crates, bales
            for(int i=0;i<9;++i){const double q=x+(d.odds(.5)?1:-1)*d.of(free+.35,std::max(free+.4,hx*.88)),z=d.of(1.,deep-.8);b.put(Oval,{q,y+.26,z},{.36,.28,.27},i%3?Wool:Tuff,d.of(0,3));}for(int i=0;i<6;++i){const double r=d.of(.25,.42),q=x+(d.odds(.5)?1:-1)*d.of(free+.45,std::max(free+.5,hx*.85)),z=deep-1-d.of(0,1);b.loft(y,y+r*1.7,{q,z,r,r*.8,.02},{q,z,r,r*.8,.02},Timber,d.of(-.15,.15));}shelf(deep-.1,d.odds(.5)?Tuff:Brick);form("stander",{x+1.45,y,.3},0);}}
    }
    // Ways to sell: a tent roof of heavy cloth on iron poles with stones on their feet, a frame of iron under a bent sheet, a booth of boards, goods on a cloth on the ground; now and then a small stone vault.
    // What lies a finger high on a floor: worn at its rim, so the rim slants into the paving and takes the light of the floor.
    void flat(double x0,double x1,double y,double high,double z0,double z1,int m){const double x=(x0+x1)/2,z=(z0+z1)/2,hx=(x1-x0)/2,hz=(z1-z0)/2,rim=std::min({.045,.4*hx,.4*hz});b.loft(y-.003,y+high,{x,z,hx+rim*.5,hz+rim*.5,.0},{x,z,hx-rim*.5,hz-rim*.5,.0},m);}
    void stall(int work){
        const double way=d.of(0,1);if(way>=.14){stand_(work,way<.42?0:way<.64?1:way<.84?3:2);return;}
        const double hw=d.of(1.05,1.3),deep=d.of(1.2,1.5),up=1.75,rise=hw*.62;for(int s:{-1,1})b.loft(-.3,up,{s*(hw-.1),deep/2,.24,deep/2,.03},{s*(hw-.12),deep/2,.17,deep/2-.02,.03},d.odds(.5)?Ashlar:Quarry);
        const int m=d.odds(.45)?Ashlar:d.odds(.5)?Ochre:Tuff;b.arch(0,deep/2,up,up+rise+.34,hw,deep/2,hw-.28,rise,Kit::Round,m);b.loft(up+rise+.34,up+rise+.85,{0,deep/2,hw+.15,deep/2+.15,.03},{0,deep/2,.16,deep/2,.02},d.odds(.4)?Copper:Slab);b.box(-hw+.2,hw-.2,-.2,up*.62,deep-.22,deep,m);
        b.box(-hw+.2,hw-.2,.78,.88,-.35,.75,d.odds(.5)?Timber:Quarry);for(int s:{-1,1})b.box(s*(hw-.55)-.12,s*(hw-.55)+.12,0,.78,-.2,.6,Granite);
        for(double q=-hw+.45;q<hw-.4;q+=d.of(.28,.44)){const double r=d.of(.10,.17),z=d.of(-.12,.4);switch(work){case Glass:lump(q,.88,z,r*.8,Obsidian);break;case Sulphur:brimstone(q,.88,z,r);break;case Clay:b.loft(.88,.88+r*2,{q,z,r*.6,r*.6,r*.25},{q,z,r*.9,r*.9,r*.4},Brick);break;case Iron:b.box(q-r,q+r,.88,.88+r*.7,z-r*.5,z+r*.5,d.odds(.5)?Copper:Rust);break;default:b.put(Oval,{q,.88+r*.7,z},{r,r*.8,r},d.odds(.5)?Tuff:Wool);}}
        hangLamp(b,{0,up+rise-.01,.2},StreetLamp::Hung,.12);form("seller",{d.of(-.4,.4),0,1.0},0);if(d.odds(.75))form(d.odds(.5)?"stander":"listener",{d.of(-.8,.8),0,-1.15},M_PI+d.of(-.4,.4));
    }
    // Raw sulphur for sale: a box of boards, what was broken out heaped in it, lumps standing over the rim.
    void brimstone(double q,double y,double z,double r){
        Dice e(unsigned(std::lround((b.at.x+q)*97)*7919+std::lround((b.at.z+z)*89)*104729)+433u);b.loft(y,y+r*.72,{q,z,r*.90,r*.78,.012},{q,z,r,r*.88,.012},Timber);b.loft(y+r*.60,y+r*1.02,{q,z,r*.92,r*.80,r*.2},{q,z,r*.45,r*.40,r*.2},Saffron);
        for(int i=0;i<9;++i){const double a=i*2.4+e.of(-.4,.4),o=r*.68*std::sqrt((i+.3)/9),X=q+o*std::cos(a),Z=z+.86*o*std::sin(a),c=r*e.of(.16,.34),Y=y+r*(1.0-.36*o/(r*.68));b.loft(Y-c*.7,Y+c*e.of(.5,1.),{X,Z,c,c*e.of(.7,1.),c*.3},{X+c*e.of(-.3,.3),Z,c*e.of(.35,.7),c*e.of(.3,.6),c*.18},e.odds(.1)?Quarry:Saffron,e.of(0,3.1));}
    }
    void ware(double q,double y,double z,double r,int work){switch(work){case Glass:lump(q,y,z,r*.8,Obsidian);break;case Sulphur:brimstone(q,y,z,r);break;case Clay:b.loft(y,y+r*2,{q,z,r*.6,r*.6,r*.25},{q,z,r*.9,r*.9,r*.4},d.odds(.7)?Brick:Tuff);break;case Casting:case Iron:b.box(q-r,q+r,y,y+r*.7,z-r*.5,z+r*.5,d.odds(.5)?Copper:Rust);break;default:b.put(Oval,{q,y+r*.7,z},{r,r*.8,r},d.odds(.5)?Tuff:Wool);}}
    void stand_(int work,int kind){
        const double hw=d.of(.8,1.3),deep=d.of(1.0,1.35);
        if(kind==0){const double up=d.of(2.15,2.5),rise=d.of(.35,.75),lean=d.of(-.2,.2);for(int s:{-1,1})for(double z:{-.35,deep}){b.rod({s*hw,0,z},{s*hw+lean*.2,up,z},.035,Dark);lump(s*hw,0,z,.17,Quarry);}
            const int m=d.odds(.55)?Wool:d.odds(.5)?Ochre:Plaster;const double c=(deep-.35)/2;b.loft(up-.22,up,{0,c,hw+.17,c+.52,.03},{0,c,hw+.15,c+.50,.03},m);b.loft(up,up+rise,{0,c,hw+.15,c+.50,.03},{lean,c,.10,(c+.5)*.55,.03},m);hangLamp(b,{hw*.45,up-.21,.15},StreetLamp::Hung,.05);for(int s:{-1,1})b.rod({lean*.4,up+rise*.8,c+s*.3},{s*(hw+.9),.05,c+s*(c+.9)},.012,Dark);}
        if(kind==1){const double up=d.of(2.0,2.3);for(int s:{-1,1})for(double z:{-.3,deep})b.rod({s*hw,0,z},{s*hw,up+(z<0?.0:.35),z},.03,Rust);for(int k=0;k<6;++k){const double z0=-.55+(deep+.75)*k/6,z1=-.55+(deep+.75)*(k+1)/6,h=up+.08+.40*std::sin((k+.5)/6*2.2);b.box(-hw-.15,hw+.15,h-.03,h,z0-.02,z1+.02,k%4==2?Copper:Rust);}hangLamp(b,{-hw*.45,up+.30,.1},StreetLamp::Hung,.24);for(int s:{-1,1})b.rod({s*hw,.9,-.3},{s*hw,.9,deep},.018,Dark);for(int k=0;k<5;++k){const double q=-hw+.25+k*(2*hw-.5)/4;b.rod({q,up,-.25},{q,up-d.of(.2,.5),-.25},.012,Dark);}}
        if(kind==3){const double up=d.of(1.95,2.25);for(int k=0;k<7;++k){const double q=-hw+2*hw*k/7;b.box(q+.01,q+2*hw/7-.01,0,up+d.of(.15,.24),deep-.05,deep,Timber);if(k)b.box(q-.035,q+.035,0,up+.14,deep-.068,deep-.049,Timber);}for(int s:{-1,1}){for(int k=1;k<5;++k)b.box(s*(hw-.034)-.010,s*(hw-.034)+.010,.05+k*.21-.045,.05+k*.21+.025,.36,deep-.05,Timber);for(int k=0;k<5;++k)b.box(s*hw-.025,s*hw+.025,.05+k*.21,.24+k*.21,.35,deep,Timber);b.box(s*hw-.05,s*hw+.05,0,up,-.3,-.2,Timber);}for(int k=0;k<6;++k){const double z=-.55+(deep+.7)*k/6;b.box(-hw-.18,hw+.18,up+.04*k,up+.04*k+.035,z,z+(deep+.7)/6+.05,Timber);}hangLamp(b,{hw*.4,up+.05,.1},StreetLamp::Hung,.05);for(int k=0;k<3;++k)lump(d.of(-.8,.8)*hw,up+.2,d.of(0,deep),.12,Quarry);}
        if(kind!=2){b.box(-hw+.15,hw-.15,.74,.82,-.2,.55,d.odds(.6)?Timber:Quarry);for(int s:{-1,1})b.box(s*(hw-.45)-.13,s*(hw-.45)+.13,0,.74,-.1,.45,d.odds(.5)?Granite:Tuff);for(double q=-hw+.35;q<hw-.3;q+=d.of(.24,.46))ware(q,.82,d.of(-.05,.4),d.of(.08,.16),work);
            for(int i=0;i<3;++i)b.box(-hw+.2+i*.62,-hw+.2+i*.62+d.of(.35,.55),0,d.of(.25,.5),deep-.4,deep-.4+d.of(.3,.42),Timber);form("seller",{d.of(-.4,.4),0,kind==3?std::min(.72,deep-.45):1.0},0);}
        else{b.box(-hw,hw,-.02,.03,-.3,deep,Wool);hangLamp(b,{hw-.2,.03,-.12},StreetLamp::Stood,0,.09,12);for(int i=0;i<13;++i)ware(d.of(-hw+.2,hw-.2),.03,d.of(-.15,deep*.6),d.of(.09,.22),work);form("seller",{d.of(-.4,.4),0,deep+.3},0);}
        if(d.odds(.8))form(d.odds(.5)?"stander":"listener",{d.of(-.8,.8),0,-1.15},M_PI+d.of(-.4,.4));if(d.odds(.35))form("talker",{d.of(-1.4,1.4),0,-1.9},d.of(0,6.28));
    }
    // A hand cart of the works: two high wheels, a bed of boards with stakes, shafts resting on a prop or on the ground; loaded with what its trade moves.
    void cart(int work){
        const double hw=d.of(.55,.72),l=d.of(.95,1.3),r=d.of(.52,.66),bed=r+.16;for(int s:{-1,1})wheel(b,P{0,r,s*(hw+.12)},r,d.of(0,1));b.rod({0,r,-hw-.2},{0,r,hw+.2},.045,Rust);
        for(int k=0;k<5;++k)b.box(-l,l,bed-.05,bed,-hw+2*hw*k/5+.01,-hw+2*hw*(k+1)/5-.01,Timber);for(int s:{-1,1}){b.box(-l,l,bed-.16,bed-.05,s*(hw-.12)-.04,s*(hw-.12)+.04,Timber);b.rod({l,bed-.08,s*(hw-.12)},{l+1.35,.52,s*.30},.035,Timber);b.box(-l,l,bed+.05,bed+.30,s*hw-.02,s*hw+.02,Timber);for(double q:{-l+.1,0.,l-.1})b.rod({q,bed-.1,s*(hw+.03)},{q,bed+.42,s*(hw+.03)},.025,Timber);}
        b.rod({l+1.3,.52,-.34},{l+1.3,.52,.34},.03,Timber);b.rod({l+.5,.36+bed*.35,0},{l+.62,0,0},.03,Timber);b.box(-l-.02,-l+.02,bed,bed+.32,-hw,hw,Timber);
        if(work==Sulphur)heap(0,bed,0,hw*.95,.55,Saffron);else if(work==Clay)for(int k=0;k<10;++k){const double q=-l+.2+(k%5)*(2*l-.4)/4,z=(k/5?1:-1)*hw*.45;b.loft(bed,bed+.42,{q,z,.10,.10,.05},{q,z,.15,.15,.08},Brick);}else for(int k=0;k<14;++k)ware(d.of(-l+.15,l-.15),bed+(k>8?.2:0),d.of(-hw+.15,hw-.15),d.of(.12,.24),work);
    }
    // What waits before a workshop for the next load, in the trade's own way: ingots crosswise, bricks, jars, sacks, slabs of glass, barrels bound with iron.
    void store(int work){
        const double w=d.of(.8,1.5);b.box(-w,w,0,.10,-.5,.5,Timber);switch(work){
        case Iron:case Casting:for(int k=0;k<5;++k)for(int i=0;i<5;++i){const double q=-.42+.21*i;if(k==4&&d.odds(.5))continue;if(k%2)b.box(-w*.9+w*.36*i,-w*.9+w*.36*i+.16,.10+k*.12,.21+k*.12,-.45,.45,d.odds(.3)?Copper:Rust);else b.box(-w*.92,w*.92,.10+k*.12,.21+k*.12,q-.07,q+.07,Rust);}break;
        case Clay:for(int i=0;i<9;++i){const double q=-w+.18+(i%5)*(2*w-.36)/4,z=(i/5?.24:-.22)+d.of(-.04,.04),k=d.of(.8,1.2);b.loft(.10,.10+.34*k,{q,z,.10*k,.10*k,.07},{q,z,.19*k,.19*k,.14},Brick);b.loft(.10+.34*k,.10+.62*k,{q,z,.19*k,.19*k,.14},{q,z,.08*k,.08*k,.06},Brick);}break;
        case Glass:for(int i=0;i<7;++i){const double q=-w+.2+i*(2*w-.4)/6;b.loft(.10,.10+d.of(.5,1.1),{q,-.1,.05,.42,.02},{q+.12,.05,.04,.36,.02},i%3==1?Obsidian:Glasswork());}break;
        case Sulphur:for(int i=0;i<8;++i){const double q=-w+.25+(i%4)*(2*w-.5)/3,z=i/4?.18:-.2,y=.10+(i>5?.30:0);b.loft(y,y+.30,{q,z,.24,.17,.08},{q+.03,z,.19,.13,.07},Wool);if(i%3==0)b.loft(y+.28,y+.40,{q,z,.12,.09,.04},{q,z,.03,.03,.01},Saffron);}break;
        default:for(int i=0;i<4;++i){const double q=-w+.32+i*(2*w-.64)/3;b.drum(q,0,.10,.86,.29,.29,Timber);for(double y:{.22,.48,.74})b.drum(q,0,y,y+.05,.305,.305,Rust);}}
    }
    static constexpr int Glasswork(){return Obsidian;}
    // Cloth let out from the front of a workshop on two poles: against ash in the wind, not against rain. Set beside the way in, 2.75 m over the ground and more.
    void awning(double hw){const double out=d.of(2.0,2.8),hi=3.55,lo_=2.80;const int stripe=d.odds(.5)?Cloth:Wool,other=d.odds(.5)?Ochre:SheetRed;const int n=5;for(int k=0;k<n;++k){const double z0=-out*k/n,z1=-out*(k+1)/n,sag=.10*std::sin(M_PI*(k+.5)/n),y=hi+(lo_-hi)*(k+.5)/n-sag;Solid& o=b.put(Box,{0,y,(z0+z1)/2},{hw,.012,std::hypot(out/n,(hi-lo_)/n)/2+.03},k==n-1?other:stripe);const double a=std::atan2(hi-lo_,out);const P v=b.turn({0,std::cos(a),-std::sin(a)}),w=b.turn({0,std::sin(a),std::cos(a)});o.v=v;o.w=w;o.u=v.cross(w);}
        for(int s:{-1,1}){b.rod({s*(hw-.05),0,-out+.05},{s*(hw-.05),lo_+.05,-out+.05},.035,Rust);b.box(s*(hw-.05)-.14,s*(hw-.05)+.14,0,.22,-out-.09,-out+.19,Granite);}}
    // Water comes by cart and is kept cold under a dome of tuff.
    void cistern(double r){
        for(int i=0;i<4;++i)in({0,2.72,0},i*M_PI/2+.35,[&]{hangLamp(b,{0,0,-r-.02},StreetLamp::Arm,.85,.12,18);});      // who fetches water after dark must see the steps
        b.drum(0,0,-.4,.18,r+1.5,r+1.5,Slab);b.drum(0,0,0,.36,r+1.05,r+1.05,Slab);b.drum(0,0,.3,2.6,r,r,Ashlar);b.ring(0,0,2.5,2.95,r+.18,r+.18,.5,Quarry);b.dome(0,0,2.9,2.9+r*.62,r*.98,r*.66,.35,Tuff);b.drum(0,0,2.9+r*.58,2.9+r*.58+1.3,.62,.62,Ashlar);b.dome(0,0,2.9+r*.58+1.3,2.9+r*.58+1.95,.8,.65,.2,Copper);
        for(int i=0;i<6;++i){const double a=i*M_PI/3+.3,c=std::cos(a),s=std::sin(a);b.loft(-.1,2.5,{c*(r+.28),s*(r+.28),.42,.34,.05},{c*(r+.02),s*(r+.02),.3,.26,.05},Quarry,-a);if(i%2){const double q=a+M_PI/6;b.rod({(r-.1)*std::cos(q),1.25,(r-.1)*std::sin(q)},{(r+.32)*std::cos(q),1.2,(r+.32)*std::sin(q)},.035,Copper);b.loft(.36,.78,{(r+.55)*std::cos(q),(r+.55)*std::sin(q),.34,.5,.08},{(r+.55)*std::cos(q),(r+.55)*std::sin(q),.40,.56,.09},Granite,-q);}}
    }
    void square(double x,double y,double hx,double hz){
        int last=-1;const auto next_=[&]{int w;do w=int(d.of(0,Works-.001));while(w==last);return last=w;};
        for(int e:{-1,1}){double a=-hx;while(a<hx-5){const double hw=std::min(d.of(3.3,4.6),(hx-a)/2),deep=d.of(6.4,8.8);if(hw<2.8)break;const int m=d.odds(.5)?Ashlar:d.odds(.5)?Tuff:Ochre;in({x+a+hw,0,e*(hz+d.of(0,.8))},e>0?0:M_PI,[&]{bay(0,y,hw,deep,m,next_());});{const double c=x+a+hw;const int trade=last;for(int s:{-1,1}){if(hw>3.4&&d.odds(.75))in({c+s*(hw-.65),y,e*(hz-1.0)},(e>0?0:M_PI)+d.of(-.1,.1)+(d.odds(.5)?M_PI/2:0),[&]{store(trade);});}if(d.odds(.6))in({c,y,e*(hz-.1)},e>0?0:M_PI,[&]{awning(hw*d.of(.72,.92));});}
            in({x+a+.02,y+Free+.12+lampDrop(.13),e*(hz+.35)},e>0?0:M_PI,[&]{hangLamp(b,{0,0,0},StreetLamp::Arm,1.15,.13,20);});      // on every pier between two workshops, over the way along them
            doors.push_back({x+a+hw,y,e*(hz+.4)});a+=2*hw+(d.odds(.25)?1.9:.02);}}
        // The way through the town crosses here from the foot of one stair to the head of the next, (x-hx,0) to (x+hx,-6.5): the cistern stands beside it and nobody sets up a stall on it.
        const double well=d.of(3.2,5.4);const auto astray=[&](double qx,double qz){return std::abs(qz+6.5*std::clamp((qx-x+hx)/(2*hx),0.,1.));};
        in({x-hx*.18,y,well},0,[&]{cistern(3.4);});drift(x-hx*.18+3.6,y,well,2.4,.42,6.5);
        // The floor of the square was laid, drained, broken and mended by many: rings round the cistern, gutters before the workshops with iron grates, a cart way across, patches of other stone, soot where hot things were set down.
        for(double r:{6.4,6.9,11.2})b.ring(x-hx*.18,well,y-.2,y+.003,r,r,r>11?.5:.22,r>6.5&&r<7?Quarry:Slab);for(int e:{-1,1}){const double g=e*(hz-2.4);flat(x-hx,x+hx,y,.006,g-.24,g+.24,Slab);flat(x-hx,x+hx,y,.010,g-.09,g+.09,Quarry);for(double q=-hx+d.of(2,5);q<hx-1;q+=d.of(6,11))flat(x+q-.35,x+q+.35,y,.014,g-.22,g+.22,Rust);}
        for(int s:{-1,1})flat(x-hx,x+hx,y,.012,-8.6+s*.62-.13,-8.6+s*.62+.13,Slab);for(int i=0;i<16;++i){const double q=x+d.of(-hx+2,hx-2),o=d.of(-hz+4,hz-4),u=d.of(.4,1.7),v=d.of(.3,1.3);in({q,y,o},d.of(.2,1.3),[&]{flat(-u,u,0,.004,-v,v,Pave);if(d.odds(.4))flat(-u*.4,u*1.3,0,.005,v*.6,v*1.6,i%4?Pave:Granite);});}
        for(int i=0;i<7;++i)burn(b.at+b.turn({x+d.of(-hx+3,hx-3),y,(d.odds(.5)?1:-1)*(hz-d.of(1.5,6))}),d.of(.8,2.4));for(int i=0;i<14;++i)drift(x+d.of(-hx,hx),y,(i%2?1:-1)*(hz-d.of(.0,1.2)),d.of(.7,1.8),.2,d.of(2,5));
        // Where goods go every day the floor is black from soles and wheels: from the stair across, and from the way to every door; sulphur and slag dust lie where they are shovelled.
        const auto trod=[&](P p,P q,double r){const P u=b.at+b.turn(p),v=b.at+b.turn(q),e=v-u;const double l=std::max(.1,std::hypot(e.x,e.z));treads().add({u.x,u.y,u.z,e.x/l,e.z/l,r,l});};
        trod({x-hx,y,0},{x+hx,y,-6.5},1.3);for(const P& k:doors){const double at_=std::clamp(k.x-(k.z>0?2.:-2.),x-hx,x+hx);trod({k.x,y,k.z-(k.z>0?1.5:-1.5)},{at_,y,-6.5*(at_-x+hx)/(2*hx)},.75);}
        std::vector<P> taken{{x-hx*.18,0,well}};
        for(int i=0;i<240&&taken.size()<24;++i){const P q{x+d.of(-hx+2,hx-2),0,d.of(-hz+5.6,hz-5.6)};if((std::abs(q.z)<5.2&&(q.x<x-hx*.5||q.x>x+hx*.45))||(std::abs(q.z)<10&&q.x>x+hx*.62)||astray(q.x,q.z)<3.9)continue;bool free=true;for(const P& k:taken)free&=(k-q).size()>(&k==&taken[0]?7.6:4.5);if(!free)continue;taken.push_back(q);
            const double look=(q.z>0?0:M_PI)+d.of(-.5,.5);if(taken.size()%4==0)in({q.x,y,q.z},look+d.of(-.8,.8),[&]{cart(next_());});else in({q.x,y,q.z},look,[&]{stall(next_());});drift(q.x+blow.x*1.6,y,q.z+blow.z*1.6,1.1,d.of(.18,.34),d.of(2.4,4.2));}
        for(int i=0,n=0;i<200&&n<18;++i){const P q{x+d.of(-hx+1,hx-1),y,d.of(-hz+4,hz-4)};bool free=true;for(const P& k:taken)free&=std::hypot(k.x-q.x,k.z-q.z)>(&k==&taken[0]?5.6:1.9);if(!free)continue;form(n%3==0?"talker":n%3==1?"stander":"listener",q,d.of(0,6.28));++n;}
        {   // The open ends of the square are used too: fires with people round them, and carts that wait. Dice of their own, handed back afterwards.
            const Dice keep=d;d=Dice(unsigned(std::lround(hx*101))*7919u+77u);int fires=0,carts=0;
            for(int i=0;i<900&&fires+carts<9;++i){const P q{x+(d.odds(.6)?1:-1)*d.of(hx*.30,hx-2.2),0,d.of(-hz+5.2,hz-5.2)};if(astray(q.x,q.z)<3.3)continue;bool free=true;for(const P& k:taken)free&=(k-q).size()>(&k==&taken[0]?7.4:4.1);if(!free)continue;taken.push_back(q);
                if(fires<=carts&&fires<5){++fires;hangLamp(b,{q.x,y,q.z},StreetLamp::Fire,0,.15,18);std::fprintf(stderr,"rock: fire m %.2f %.2f\n",q.x-x,q.z);const double a0=d.of(0,6.28);const int n=2+int(d.of(0,2.99));for(int k=0;k<n;++k){const double a=a0+k*(1.1+d.of(.0,.5)),far=d.of(.95,1.25);form(k%3==0?"talker":k%3==1?"listener":"stander",{q.x+far*std::sin(a),y,q.z+far*std::cos(a)},a+M_PI);}
                    burn(b.at+b.turn({q.x,y,q.z}),1.0);}
                else{++carts;in({q.x,y,q.z},d.of(0,6.28),[&]{cart(next_());});drift(q.x+blow.x*1.2,y,q.z+blow.z*1.2,1.0,.2,3.);}}
            std::fprintf(stderr,"rock: %d fires and %d carts at the open ends of the market\n",fires,carts);d=keep;}
        const P q=b.at+b.turn({x,y,0});std::fprintf(stderr,"rock: market t %.2f %.2f %.2f %.2f\n",x,y,hx,hz);std::fprintf(stderr,"rock: market at %.1f %.1f %.1f, half %.0f by %.0f m\n",q.x,q.y,q.z,hx,hz);
    }
};
}
