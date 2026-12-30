#pragma once
// WHAT STANDS IN VIEW OF AN OPEN DOOR (Vesper). Who walks along a street looks through a door at a slant and sees a side wall, never the back of the room: so the things of the house hang and stand there.
// Extra kinds for Rooms (uses Rooms::Uses, +1, ...); the rooms every place already has stay as they are. The door is at x 0 to 1.6; that part of the floor stays free to walk in. Either side wall may be the one that is seen (rooms are mirrored).
#include "civ/structure/rooms.hpp"
namespace civ::rock {
struct DoorRooms {
    using T=Rooms::Tools;static constexpr int kinds=8,Cooling=int(Rooms::Uses)+5,Furnace=Cooling+1,Resting=Cooling+2;
    static double X(int s,double w,double o){return s?w-o:o;}                                          // o metres out of side wall s
    static void side(T& t,int s,double w,double o0,double o1,double y0,double y1,double z0,double z1,int m,double k=.01){const double a=X(s,w,o0),b=X(s,w,o1);t.put(std::min(a,b),std::max(a,b),y0,y1,z0,z1,m,k);}
    static void coat(T& t,int s,double w,double z,double top,double len,int m){const double x=X(s,w,.11);t.b.rod({X(s,w,0),top+.03,z},{X(s,w,.10),top+.05,z},.010,Bronze);t.b.loft(top-len,top-.10,{x,z,.075,.20,.05},{x,z,.060,.155,.045},m);t.b.loft(top-.10,top,{x,z,.060,.155,.045},{x,z,.030,.050,.02},m);for(int e:{-1,1})t.b.rod({x,top-.14,z+e*.15},{X(s,w,.13),top-.14-len*.50,z+e*.205},.045,m);}
    static void rail(T& t,int s,double w,double z0,double z1,double y){side(t,s,w,0,.03,y-.05,y+.05,z0,z1,Timber);}
    static void boots(T& t,int s,double w,double z,int m){for(int e:{-1,1}){t.b.loft(0,.30,{X(s,w,.16),z+e*.07,.055,.05,.03},{X(s,w,.15),z+e*.07,.05,.048,.03},m);t.b.put(Oval,{X(s,w,.24),.05,z+e*.07},{.11,.05,.05},m);}}
    static void shelf(T& t,Dice& d,int s,double w,double z0,double z1,double y,double deep,int what){side(t,s,w,0,deep,y,y+.035,z0,z1,Timber,.005);for(double z:{z0+.12,z1-.12})t.b.rod({X(s,w,.01),y-.16,z},{X(s,w,deep-.04),y,z},.010,Dark);
        for(double z=z0+.10;z<z1-.08;){const double r=d.of(.05,.10),h=d.of(.10,.27);const int m=what==0?(d.odds(.4)?Copper:d.odds(.5)?Clay:Bone):what==1?(d.odds(.5)?Clay:d.odds(.5)?Ochre:Ceramic):(d.odds(.5)?Rust:Dark);if(d.odds(.86)){t.b.loft(y+.035,y+.035+h*.7,{X(s,w,deep*.5),z,r*.8,r*.8,r*.78},{X(s,w,deep*.5),z,r,r,r*.98},m);t.b.loft(y+.035+h*.7,y+.035+h,{X(s,w,deep*.5),z,r,r,r*.98},{X(s,w,deep*.5),z,r*.55,r*.55,r*.54},m);}z+=2*r+.05;}}
    static P warm(){return {1.,.66,.36};}
    // A hall: coats on pegs, boots below, a bench, a small mirror on the other side.
    static void hall(T& t,Dice& d,int,double w,double D){
        static const int cloth[6]={Indigo,Clay,Olive,Saffron,Wool,Coat};for(int s:{0,1}){const double z0=.55+.5*s;rail(t,s,w,z0,z0+1.7,1.72);for(int i=0;i<5;++i)if(i!=1+s*2)coat(t,s,w,z0+.18+.33*i,1.70,d.of(.72,1.08),cloth[(i*2+s+int(d.of(0,1.99)))%6]);boots(t,s,w,z0+.25,Dark);boots(t,s,w,z0+.62,Rust);side(t,s,w,.02,.36,.40,.45,z0+.95,z0+1.95,Timber);for(double z:{z0+1.05,z0+1.85})side(t,s,w,.05,.32,0,.40,z-.03,z+.03,Dark);}
        t.put(w*.45,w*.45+1.0,.0,.80,D-.55,D-.05,Timber);t.b.drum(w*.45+.3,D-.3,.80,1.05,.10,.10,Clay);t.picture(w*.45+.5,1.55,.34,.26,Indigo);t.b.box(.5,2.5,.0,.012,.9,2.6,Clay);t.pendant(1.5,1.6,2.05,950,warm(),Copper);}
    // A workshop seen from the side: bench along the wall with vice and lamp, tools over it, barrel with rods.
    static void craft(T& t,Dice& d,int,double w,double D){
        for(int s:{0,1}){side(t,s,w,0,.62,.84,.91,1.25,3.3,Timber);for(double z:{1.35,3.2})side(t,s,w,.06,.56,0,.84,z-.05,z+.05,Dark);side(t,s,w,0,.03,1.18,2.12,1.25,3.3,Timber);for(int i=0;i<8;++i){const double z=1.42+.24*i,l=d.of(.22,.55);t.b.rod({X(s,w,.06),2.02,z},{X(s,w,.06),2.02-l,z},.013,i%3?Dark:Bronze);side(t,s,w,.035,.095,2.02-l-.10,2.02-l,z-.05,z+.05,i%2?Rust:Dark);}
            side(t,s,w,.40,.66,.91,1.10,1.5,1.72,Rust);t.b.rod({X(s,w,.70),1.0,1.61},{X(s,w,.70),1.0,1.95},.014,Dark);t.b.drum(X(s,w,.30),2.4,.91,1.12,.11,.11,Copper);side(t,s,w,.10,.50,.91,.99,2.7,3.05,Clay);t.b.drum(X(s,w,.34),.75,0,.72,.24,.24,Rust);for(int i=0;i<5;++i)t.b.rod({X(s,w,.28+.05*i),.3,.66+.04*i},{X(s,w,.18+.07*i),1.35+.08*(i%3),.62+.06*i},.012,i%2?Dark:Copper);}
        t.put(w*.4,w*.4+1.1,0,.9,D-.6,D-.05,Plate);t.pendant(1.6,2.1,2.05,1100,warm(),Rust);}
    // A store: jars and pots on three shelves, sacks and crates before them.
    static void store(T& t,Dice& d,int,double w,double D){
        for(int s:{0,1}){for(int k=0;k<3;++k)shelf(t,d,s,w,.65+.1*s,3.1,.95+.42*k,.30,k==1?0:1);for(int i=0;i<4;++i){const double z=.85+.55*i,h=d.of(.42,.66);if((i+s)%3)t.b.loft(0,h,{X(s,w,.30),z,.21,.23,.18},{X(s,w,.29),z,.13,.15,.12},(i&1)?Wool:Clay);else side(t,s,w,.06,.52,0,h,z-.22,z+.22,Timber);}}
        t.put(.9,2.5,.92,.97,D-1.25,D-.75,Timber);t.put(1.0,2.4,0,.92,D-1.2,D-.8,Rust);t.b.drum(1.3,D-1.,.97,1.0,.12,.12,Bronze);t.b.rod({1.3,1.,D-1.},{1.3,1.30,D-1.},.012,Bronze);t.pendant(1.7,2.,2.05,900,warm(),Clay);}
    // A kitchen: table corner with stools, pans on hooks, a shelf of cups, a stove pipe.
    static void kitchen(T& t,Dice& d,int,double w,double D){
        for(int s:{0,1}){rail(t,s,w,1.2,2.9,1.92);for(int i=0;i<5;++i){const double z=1.38+.32*i,r=d.of(.09,.15);t.b.rod({X(s,w,.05),1.90,z},{X(s,w,.05),1.90-.22,z},.008,Dark);Solid& q=t.b.put(Cylinder,{X(s,w,.075),1.68-r,z},{r,.028,r},i%3==1?Dark:Copper);q.u={0,0,1};q.v={1,0,0};q.w={0,1,0};}
            side(t,s,w,.05,.80,.72,.76,1.35,2.65,Timber);for(double z:{1.45,2.55})t.b.rod({X(s,w,.70),0,z},{X(s,w,.70),.72,z},.028,Timber);t.b.drum(X(s,w,.45),1.75,.76,.84,.14,.14,Bone);for(int k=0;k<4;++k)t.b.put(Oval,{X(s,w,.45)+.06*std::cos(k*1.6),.87,1.75+.06*std::sin(k*1.6)},{.036,.036,.036},k%2?Saffron:Clay);t.cup(X(s,w,.35),.76,2.25,Clay);t.cup(X(s,w,.6),.76,2.35,Bone);for(double z:{1.6,2.35})t.b.drum(X(s,w,1.02),z,0,.44,.17,.17,z<2?Olive:Clay);}
        t.put(w*.4,w*.4+1.0,0,.86,D-.62,D-.04,Dark);t.b.rod({w*.4+.8,.86,D-.25},{w*.4+.8,t.high,D-.25},.07,Rust);t.b.drum(w*.4+.35,D-.33,.86,1.06,.13,.13,Copper);t.pendant(1.7,2.0,1.95,950,warm(),Copper);}
    // Those who work on the lake: bright heat coats and hoods, long rakes, water flasks.
    static void lake(T& t,Dice& d,int,double w,double D){
        for(int s:{0,1}){rail(t,s,w,.7,2.7,1.80);for(int i=0;i<4;++i){const double z=.95+.47*i;coat(t,s,w,z,1.78,1.18,i==2?SheetOchre:SheetBare);t.b.put(Oval,{X(s,w,.17),2.08,z},{.13,.16,.13},i==2?SheetOchre:SheetBare);side(t,s,w,.27,.31,2.04,2.14,z-.08,z+.08,Dark);boots(t,s,w,z,Dark);}side(t,s,w,0,.32,1.88,1.915,.7,2.7,Timber);
            for(int i=0;i<3;++i){const double z=3.0+.14*i;t.b.rod({X(s,w,.35),0,z},{X(s,w,.06),2.35,z+.05},.018,Timber);side(t,s,w,.02,.10,2.30,2.42,z-.10,z+.18,Rust);}}
        t.b.drum(w*.5,D-.5,0,.75,.27,.27,Copper);for(int i=0;i<3;++i)t.b.loft(0,d.of(.5,.62),{w*.5+.62+.32*i,D-.4,.12,.12,.11},{w*.5+.62+.32*i,D-.4,.09,.09,.08},Copper);t.pendant(1.6,1.9,2.10,1000,warm(),Rust);}
    // Inside a sulphur hall, seen through its high windows: a melting row with copper lids, yellow blocks piled against the back wall, a crane rail and a walk at half height, big lamps. Somebody is at work here at every hour.
    static void cooling(T& t,Dice& d,int,double w,double D){
        roof(t,w,D);const double H=t.high;for(double x:{.35,w-.35}){t.put(x-.28,x+.28,0,H,D-.9,D-.1,Ashlar);t.put(x-.22,x+.22,0,H-1.2,D*.42,D*.42+.45,Rust);}t.put(0,w,H-1.5,H-1.1,D*.42-.05,D*.42+.5,Rust);t.put(0,w,4.0,4.14,D-3.2,D-.1,Plate);t.b.rod({0,5.1,D-3.15},{w,5.1,D-3.15},.03,Dark);for(double x=.3;x<w;x+=.8)t.b.rod({x,4.1,D-3.15},{x,5.1,D-3.15},.02,Dark);
        for(double x=.9;x<w-.5;x+=1.7){t.b.drum(x,D*.62,0,1.15,.72,.72,Ceramic);t.b.drum(x,D*.62,1.15,1.22,.62,.62,Saffron);t.b.dome(x,D*.62,2.5,2.95,.74,.42,.03,Copper);t.b.rod({x,2.9,D*.62},{x,H-1.4,D*.62},.05,Dark);}
        for(double x=.7;x<w-.6;x+=1.25){const int n=1+int(d.of(0,3.4));for(int i=0;i<n;++i)t.put(x-.55,x+.55,i*.78,i*.78+.74,D-2.7,D-1.4,Saffron,.06);}for(double x=.7;x<w-.6;x+=1.25)if(d.odds(.6))t.put(x-.5,x+.5,4.14,4.14+d.of(.5,1.6),D-1.5,D-.4,d.odds(.5)?Saffron:Timber,.05);
        const int k=std::max(1,int(w/3.2));for(int i=0;i<k;++i)for(double z:{D*.30,D*.72}){const double x=w*(i+.5)/k,y=H-2.4;t.b.rod({x,H,z},{x,y+.3,z},.015,Dark);t.b.dome(x,z,y-.02,y+.34,.42,.36,.012,Rust);t.lamp({x,y,z},.18,14000,warm(),0);}
        t.pendant(w*.5,D-1.8,3.2,1800,warm(),Copper);}
    static void roof(T& t,double w,double D){const double H=t.high;for(double z=.7;z<D-.3;z+=1.75){t.put(0,w,H-.62,H-.52,z-.13,z+.13,Rust);t.put(0,w,H-.14,H-.04,z-.13,z+.13,Rust);t.put(0,w,H-.52,H-.14,z-.03,z+.03,Rust);for(double x=.2;x<w;x+=1.1)t.b.rod({x,H-.55,z+.1},{x+.5,H-.10,z+.1},.03,Dark);}for(double x=.5;x<w;x+=1.15)t.put(x-.07,x+.07,H-.86,H-.62,.05,D-.05,Timber);t.b.rod({w*.35,H-1.35,0},{w*.35,H-1.35,D},.30,Copper);t.b.rod({w*.72,H-1.12,0},{w*.72,H-1.12,D},.14,Rust);}
    static void worker(T& t,double x,double z,double y,double turn,int m,bool rake){      // in a hood and a long coat, seen through sooty glass
        const double c=std::cos(turn),s=std::sin(turn);for(int e:{-1,1})t.b.rod({x+e*.10*c,y,z+e*.10*s},{x+e*.08*c,y+.85,z+e*.08*s},.075,Dark);t.b.loft(y+.55,y+1.42,{x,z,.23,.17,.12},{x,z,.21,.14,.10},m);t.b.put(Oval,{x,y+1.62,z},{.12,.15,.13},m);
        for(int e:{-1,1})t.b.rod({x+e*.20*c,y+1.36,z+e*.20*s},{x+e*.16*c-.34*s,y+1.05,z+e*.16*s+.34*c},.05,m);if(rake)t.b.rod({x-.25*s,y+1.12,z+.25*c},{x-1.75*s,y+.55,z+1.75*c},.022,Dark);}
    // A furnace house: brick mouths that stand open, the fire in them the only strong light; men rake before it.
    static void furnace(T& t,Dice& d,int,double w,double D){
        roof(t,w,D);const double H=t.high;t.put(0,w,0,5.2,D-2.6,D-.1,Brick);t.put(0,w,5.2,5.6,D-2.8,D-.1,Granite);const int n=std::max(1,int(w/2.9));for(int i=0;i<n;++i){const double x=w*(i+.5)/n;const bool on=i==0||d.odds(.7);t.put(x-.95,x+.95,.5,2.5,D-2.75,D-2.55,Rust);t.put(x-.70,x+.70,.75,2.15,D-2.80,D-2.70,on?Saffron:Dark);t.b.rod({x,5.6,D-1.3},{x,H,D-1.3},.55,i%2?Rust:Ceramic);if(on){t.lamp({x-.3,1.35,D-3.0},.30,8000,{1.,.40,.10},0);t.lamp({x+.35,1.15,D-3.0},.24,5000,{1.,.36,.08},0);}worker(t,x+d.of(-.7,.7),D-4.6,0,d.of(-.5,.5),i%2?SheetOchre:SheetBare,true);}
        t.put(0,w,4.0,4.12,D*.30,D*.30+1.3,Plate);for(double h:{.55,1.05})t.b.rod({0,4.12+h,D*.30},{w,4.12+h,D*.30},.03,Dark);worker(t,w*d.of(.2,.8),D*.30+.65,4.12,d.of(0,3),Clay,false);t.put(.2,.6,0,H,D*.5,D*.5+.4,Rust);t.put(w-.6,w-.2,0,H,D*.5,D*.5+.4,Rust);t.put(0,w,H-1.4,H-1.,D*.5,D*.5+.4,Rust);t.b.rod({w*.55,H-1.4,D*.5+.2},{w*.55,H-4.2,D*.5+.2},.03,Dark);t.b.loft(H-5.4,H-4.2,{w*.55,D*.5+.2,.45,.45,.44},{w*.55,D*.5+.2,.72,.72,.70},Dark);}
    // The part of a hall where nothing is made tonight: kettles cold, tools hung up, one watchman's lamp low on a bench.
    static void resting(T& t,Dice& d,int,double w,double D){
        roof(t,w,D);const double H=t.high;for(double x=.9;x<w-.5;x+=1.9){t.b.drum(x,D*.62,0,1.15,.75,.75,Rust);t.b.dome(x,D*.62,1.15,1.6,.78,.42,.03,Dark);}for(double x=.7;x<w-.6;x+=1.3){const int n=int(d.of(0,3.9));for(int i=0;i<n;++i)t.put(x-.5,x+.5,i*.7,i*.7+.66,D-1.7,D-.6,i%2?Timber:Saffron,.05);}for(double x:{.35,w-.35})t.put(x-.25,x+.25,0,H,D-.8,D-.1,Ashlar);t.put(0,w,H-1.5,H-1.1,D*.45,D*.45+.45,Rust);
        const double x=w*d.of(.25,.75);t.put(x-.8,x+.8,.78,.84,D*.36,D*.36+.7,Timber);for(int e:{-1,1})t.put(x+e*.65-.05,x+e*.65+.05,0,.78,D*.36+.1,D*.36+.6,Timber);t.lamp({x,1.15,D*.36+.35},.05,420,warm(),1);t.b.drum(x,D*.36+.35,.84,1.06,.07,.07,Bronze);worker(t,x+.9,D*.36+1.2,0,1.9,Wool,false);}
    static std::vector<Rooms::Kind> all(){return {{4.2,2.85,hall,Rooms::Home,Ochre},{4.2,2.85,craft,Rooms::Work,Clay},{4.2,2.85,store,Rooms::Work,Rose},{4.2,2.85,kitchen,Rooms::Home,Ochre},{4.2,2.85,lake,Rooms::Work,Clay},{11,9.5,cooling,Rooms::Always,Tuff},{11,9.5,furnace,Rooms::Always,Brick},{11,9.5,resting,Rooms::Always,Tuff}};}
};
}
