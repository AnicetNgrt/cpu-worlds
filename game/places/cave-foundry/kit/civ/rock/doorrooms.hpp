#pragma once
// WHAT STANDS IN VIEW OF AN OPEN DOOR (Vesper). Who walks along a street looks through a door at a slant and sees a side wall, never the back of the room: so the things of the house hang and stand there.
// Extra kinds for Rooms (uses Rooms::Uses, +1, ...); the rooms every place already has stay as they are. The door is at x 0 to 1.6; that part of the floor stays free to walk in. Either side wall may be the one that is seen (rooms are mirrored).
#include "civ/structure/rooms.hpp"
namespace civ::rock {
struct DoorRooms {
    using T=Rooms::Tools;static constexpr int kinds=5;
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
    static std::vector<Rooms::Kind> all(){return {{4.2,2.85,hall,Rooms::Home,Ochre},{4.2,2.85,craft,Rooms::Work,Clay},{4.2,2.85,store,Rooms::Work,Rose},{4.2,2.85,kitchen,Rooms::Home,Ochre},{4.2,2.85,lake,Rooms::Work,Clay}};}
};
}
