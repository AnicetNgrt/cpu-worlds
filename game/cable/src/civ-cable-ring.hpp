#pragma once
#include <fcntl.h>
#include <memory>
#include "wheel-store.hpp"
#include "civ-sward.hpp"
#include "civ-prairie-blades.hpp"
// A WHEEL of the ring city from real parts: segments of 785 m with joints, their outside from tiles of 100 m (plates, pipes, radiators, docks with ships,
// windows with rooms behind them, hatches, repairs), inside a town of the shared house kit with streets, water and parks under a glazed roof.
// Every segment, tile and house comes from make(WheelRecord, seed). Far away the same tiles give their own mean colour (tileMean, landMean), so near and far agree.
// Chart of a segment: x along the rim, y up = towards the axis (that is where the head points when the wheel turns), z along the trunk.
#include "water-lamp.hpp"
#include "civ/structure/steps.hpp"
#include "house_at.hpp"
#include "rooms.hpp"
#include "civ/styles/eight.hpp"
#include "civ/worlds/engine/metal.hpp"
#include "civ/worlds/engine/wood.hpp"
#include "civ-cable-crust.hpp"
#include "civ-part-trees.hpp"
#include <cstdlib>
#include <malloc.h>
#include <array>
#include <map>
#include <algorithm>
#include <atomic>
#include <thread>
#include <mutex>
#include <chrono>
namespace cable {
inline namespace v1 {
struct WheelRecord {
    double R=45e3,mid=0,wide=9e3,deep=1140,wall=2900,skirt=1700,rim=400;        // radius of the ground, height of its middle, width of the land, thickness below the ground; the rims' height above the ground, reach below it, thickness
    int kinds=22;                                                             // different pieces of finished land
};
// A stored picture with coarser and coarser steps: what a surface looks like once its parts are finer than a pixel.
struct Map {
    int nx=0,nz=0;std::vector<std::vector<std::array<unsigned char,4>>> level;
    static unsigned char pack(double v){return (unsigned char)(std::sqrt(std::clamp(v,0.,1.))*255+.5);}
    static double open(unsigned char v){return v*v*(1/65025.);}
    void make(int x,int z,const std::vector<std::array<double,4>>& full){nx=x;nz=z;level.clear();auto q=full;
        for(;;){std::vector<std::array<unsigned char,4>> l(q.size());for(size_t i=0;i<q.size();++i)for(int k=0;k<4;++k)l[i][size_t(k)]=pack(q[i][size_t(k)]);level.push_back(std::move(l));if(x==1&&z==1)break;
            const int a=std::max(1,x/2),b=std::max(1,z/2);std::vector<std::array<double,4>> s(size_t(a*b));for(int j=0;j<b;++j)for(int i=0;i<a;++i)for(int k=0;k<4;++k){double e=0;for(int c=0;c<4;++c)e+=q[size_t(std::min(z-1,j*(z>1?2:1)+(c>>1))*x+std::min(x-1,i*(x>1?2:1)+(c&1)))][size_t(k)]*.25;s[size_t(j*a+i)][size_t(k)]=e;}
            q=std::move(s);x=a;z=b;}}
    // u, v: 0..1 across the picture; wide: how many of its finest cells a pixel covers
    std::array<double,4> look(double u,double v,double wide)const{const double l=std::clamp(std::log2(std::max(1.,wide)),0.,double(level.size()-1));const int a=int(l),b=std::min(a+1,int(level.size())-1);std::array<double,4> s{};
        for(int e=0;e<2;++e){const int g=e?b:a,x=std::max(1,nx>>g),z=std::max(1,nz>>g);const double w=e?l-a:1-l+a;if(w<=0)continue;const double x_=std::clamp(u*x-.5,0.,x-1.),z_=std::clamp(v*z-.5,0.,z-1.);const int i=int(x_),j=int(z_);
            for(int c=0;c<4;++c){const auto& m=level[size_t(g)][size_t(std::min(z-1,j+(c>>1))*x+std::min(x-1,i+(c&1)))];const double f=w*(c&1?x_-i:1-x_+i)*(c>>1?z_-j:1-z_+j);for(int k=0;k<4;++k)s[size_t(k)]+=f*open(m[size_t(k)]);}}
        return s;}
};
struct Wheel {
    // What a segment is: 0 to Plain-1 finished land; then the places one sees at once from far away. Front0, Front1: land that ends at the great front, on its +x or -x side.
    enum Sort {Plain=22,GapMiddle=Plain,GapFirst,GapLast,Keel,Ribs,Plated,Bare,KeelEnd,Garden0,Garden1,Thick0,Thick1,Thick2,Front0,Front1,Fore0,Fore1,sorts};
    static double deepOf(int k,double usual){return k==Thick0?1620:k==Thick1?2130:k==Thick2?2600:usual;}
    static bool hasLand(int k){return k<Plain||k==Plated||k==Bare||k>=Garden0;}
    static bool empty(int k){return k>=GapMiddle&&k<=GapLast;}
    static bool living(int m){return m==Grass||m==Mead||m==Crop||m==Straw||m==Leafy||m==Soil||m==Slope||m==civ::Leaf||m==Foliage;}      // what the climate colours: ground and plants, never walls or cloth
    static int sortAt(int i){                                                            // segment i stands at i degrees
        if(i==210||i==43)return Front0;if(i==199)return Front1;if(i==211||i==44)return Fore0;if(i==198)return Fore1;      // the front's lower steps and the station reach over the next segment
        if(i>=200&&i<210)return i==200?GapFirst:i==209?GapLast:GapMiddle;                // docking gap
        if(i>=253&&i<277){const int s=std::min(i-253,276-i);return s<4?Thick0:s<8?Thick1:Thick2;}         // grown thicker
        if(i>=7&&i<43)return i<16?Bare:i<25?Plated:i<34?Ribs:i<42?Keel:KeelEnd;          // under construction
        if(i>=70&&i<100)return i&1?Garden1:Garden0;return -1;}
    enum Own {Water=200,Grass,Street,Skin0,Skin1,Skin2,Skin3,Black,Solar,Trunk,Leafy,Crop,Straw,Soil,Daylight,Lattice,Foam,Slope,Weld,Mead,Trod,Lantern,Heap,Foliage};      // materials of our own; everything else is the kit's
    static constexpr int tiles=16,across=8;static constexpr double tile=100.8;
    using P=civ::P;WheelRecord rec;civ::HouseKit kit{7};int root=-1,segments=0;double half=0;std::vector<int> kindOf;civ::Weather air{.55,.05,.4,.25,{.42,.36,.28}},space{.7,0,.6,.05,{.4,.4,.4}};
    std::array<Map,tiles> tileMap,hullMap;struct TileLamp {P at;double lm;};std::array<std::vector<TileLamp>,tiles> tileLamp;std::vector<Map> landMap;int farRoot=-1;std::vector<int> shipPart;int landZ=0;std::array<int,tiles> tilePart{};unsigned seed=1;
    // Which tile stands where: zones, not a chequerboard. face 0: outside, 1 and 2: the rims' outer sides, 3 and 4: their inner sides.
    static bool calm(){static const bool q=[]{const char* e=std::getenv("PERI_CIV_CABLE_CALM");return e&&*e=='1';}();return q;}      // the outer wall in belts and bays
    static bool grown(int k){return k>=Thick0&&k<=Thick2;}
    static bool turned(int t,P at){return (t<2||(t>3&&t<11)||t==13)&&(int(std::floor(at.x/37.+at.y/53.+at.z/tile+1000))*7919>>3&1);}
    static int plates_(double r){return r<.80?0:r<.90?8:r<.97?13:7;}
    int tileAt(int kind,int face,int i,int j)const{
        // Belts that run round the whole wheel, each with its work; inside a belt the kind of tile changes only from block to block.
        const auto rnd=[&](int a,int b,unsigned k){return civ::skin::rnd(kind*131+a,b,k+unsigned(face)*7+seed);};const double r=rnd(i,j,1);
        if(face==5&&kind>=Front0&&kind<=Fore1&&frontPlan()!=3)return frontTile(i,j,seed);
        if(face==5){const double q=rnd(i/2,j/3,12);return q<.34?4:q<.46?9:q<.72?3:q<.84?5:plates_(r);}
        if(face>=3){if(kind>=Keel&&kind<=KeelEnd)return 13;                              // parts by different builders, each two to four columns wide and of its own height; planted ledges between them
            const int part=i/(2+int(rnd(0,0,20)*2.99)),reach_=7+int(rnd(part,1,21)*13),up_=j/reach_;const double q=rnd(part*7+up_,2,22),s=rnd(i,j,23);if(j%reach_==reach_-1)return 12;
            return q<.24?14:q<.42?3:q<.52?(j%2?0:14):q<.62?(s<.5?12:14):q<.72?(s<.7?3:13):q<.82?(j%5==2?15:0):q<.90?7:(s<.4?8:3);}
        const auto plates=[&]{return plates_(r);};
        // One calm order: every belt has one trade, and it changes only from bay to bay (half a segment), never tile by tile.
        if(calm()&&face<3){const int bay=i*2/across;const double u=rnd(bay,0,31);if(face==0){const int m=std::min(j,88-j);if(m<3)return 13;if(m<8)return 1;if(m<11)return 2;if(m==11||m==35)return 2;if(m==12||m==44)return 11;if(m<20)return 3;if(m<22)return 12;if(m<28)return u<.75?4:9;if(m<30)return 0;if(m<38)return 3;return m<42?(u<.5?6:10):0;}
            if(j<4)return 13;if(j<11)return u<.7?1:5;if(j==11||j==34)return 2;if(j<15)return 0;if(j<24)return 3;if(j==24)return 12;if(j==25)return 11;if(j<29)return u<.8?4:9;if(j<34)return 0;if(j<41)return u<.6?6:10;return j<43?0:13;}
        if(face==0){const int m=std::min(j,88-j);
            if(m<3)return 13;if(m<11)return rnd(i/4,m/8,3)<.72?1:10;if(m==11||m==35)return 2;if(m==12||m==44)return 11;if(m<18)return m==15?plates():rnd(i/2,m,4)<.74?4:9;
            if(m==18||m==27)return 12;if(m<27)return rnd(i/2,m/4,5)<.90?3:plates();if(m<35)return rnd(i/4,m/4,6)<.5?5:plates();if(m<42)return rnd(i/4,1,7)<.6?6:1;return plates();}
        if(j<4)return 13;if(j<11)return rnd(i/4,1,8)<.7?1:5;if(j==11||j==34)return 2;if(j<15)return plates();if(j<24)return rnd(i/2,j/3,9)<.9?3:plates();if(j==24)return 12;if(j==25)return 11;
        if(j<29)return rnd(i/2,j,10)<.7?4:9;if(j<34)return plates();if(j<41)return rnd(i/4,2,11)<.6?6:10;return j<43?plates():13;
    }
    // ---- outside: tiles. x, z -50..50, y outwards, 0 = the hull.
    void makeTiles(){
        using namespace civ;for(int t=0;t<tiles;++t){
            civ::Dice d(uint64_t(t)*977+seed);Build b;const double e=tile/2;b.box(-e,e,-14,-.4,-e,e,Dark);
            const std::function<void(double,double,double,double,int,double)> plates=[&](double x0,double x1,double z0,double z1,int deep,double least){     // plates of unlike size, thickness and age
                const double w=x1-x0,l=z1-z0;if(deep>0&&std::max(w,l)>least){const double c=d.of(.3,.7);if(w>l){plates(x0,x0+w*c,z0,z1,deep-1,least);plates(x0+w*c,x1,z0,z1,deep-1,least);}else{plates(x0,x1,z0,z0+l*c,deep-1,least);plates(x0,x1,z0+l*c,z1,deep-1,least);}return;}
                const double g=.12,h=d.of(0,1)<.7?d.of(-.1,.35):d.of(.4,1.9);const double k=d.of(0,1);const int m=k<.42?int(Skin0):k<.68?int(Skin1):k<.80?int(Skin2):k<.86?int(Skin3):k<.94?int(Plate):int(Concrete);
                b.box(x0+g,x1-g,-.8,h,z0+g,z1-g,m);if(w>7&&l>7&&d.odds(.55)){const double u=d.of(x0+2,x1-2),v=d.of(z0+2,z1-2);b.box(u-1.1,u+1.1,h,h+.28,v-.8,v+.8,Skin3);b.rod({u-.8,h+.5,v-1},{u+.8,h+.5,v-1},.04,Bronze);for(int q:{-1,1})b.rod({u+.8*q,h,v-1},{u+.8*q,h+.5,v-1},.04,Bronze);}
            };
            const auto pipe=[&](double z,double r,double y,int m){b.rod({-e,y,z},{e,y,z},r,m);for(double x=-e+6;x<e;x+=12.6){b.ring(x,z,0,0,0,0,0,m);b.all.pop_back();b.box(x-.35,x+.35,-.5,y+r+.12,z-r-.25,z+r+.25,Dark);}};
            const auto rail=[&](double z,double y){b.box(-e,e,y,y+.18,z-1.1,z+1.1,Plate);for(double x=-e+1.05;x<e;x+=2.1)b.rod({x,y,z+1.05},{x,y+1.1,z+1.05},.035,Bronze);for(double h:{.55,1.1})b.rod({-e,y+h,z+1.05},{e,y+h,z+1.05},.03,Bronze);};
            const auto lamp=[&](double x,double y,double z){b.rod({x,y-1.6,z},{x,y,z},.06,Dark);b.put(Oval,{x,y+.12,z},{.22,.16,.22},civ::Lamp);tileLamp[size_t(t)].push_back({{x,y+.12,z},8000});};
            // Floodlight of a yard: a mast with four heads.
            const auto flood=[&](double x,double y,double z,double lm){b.rod({x,y-9,z},{x,y,z},.22,Dark);b.box(x-1.7,x+1.7,y-.1,y+.1,z-.12,z+.12,Dark);for(double u:{-1.4,-.5,.5,1.4})b.put(Oval,{x+u,y-.35,z},{.4,.22,.4},civ::Lamp);tileLamp[size_t(t)].push_back({{x,y-.35,z},lm});};
            bool lit_=false;switch(t){
            case 0:plates(-e,e,-e,e,7,17);rail(d.of(-30,30),2.1);break;
            case 7:plates(-e,e,-e,e,8,11);for(int i=0;i<4;++i){const double x=d.of(-40,34),z=d.of(-40,34),w=d.of(5,14),l=d.of(4,11);b.box(x,x+w,.3,2.25,z,z+l,d.odds(.5)?int(Rust):int(SheetRed));}break;                   // repaired many times
            case 1:plates(-e,e,-e,e,3,60);for(double z=-e+3;z<e-2;z+=4.2){b.box(-e+3,e-3,4.5,15.5,z-.11,z+.11,Black);b.rod({-e+3,15.6,z},{e-3,15.6,z},.22,Plate);}for(double x:{-e+3,-16.,16.,e-3})b.rod({x,4,-e},{x,4,e},.75,Plate);for(double x=-40;x<=40;x+=16)for(double z=-40;z<=40;z+=20)b.rod({x,0,z},{x,4,z},.28,Dark);break;       // radiators
            case 2:plates(-e,e,-e,e,5,26);{double z=-44;while(z<42){const double r=d.of(.5,2.7);pipe(z+r,r,r+1.2,d.odds(.4)?int(Copper):d.odds(.5)?int(Plate):int(Skin1));z+=2*r+d.of(.6,3);}}rail(47,7.2);break;
            case 3:{                                                                        // homes: storeys side by side, every pane has its room
                Build one;const double w=3.6,h=4.2;one.box(0,w,-3,0,0,.55,Concrete);one.box(0,w,-3,0,3.35,h,Concrete);one.box(0,.42,-3,0,.55,3.35,Concrete);one.box(w-.42,w,-3,0,.55,3.35,Concrete);one.box(.42,w-.42,-.62,-.55,.55,3.35,Pane);one.box(.42,w-.42,-.7,-.45,1.9,1.98,Dark);one.box(w/2-.04,w/2+.04,-.7,-.45,.55,3.35,Dark);one.box(0,w,0,.7,0,.28,Skin1);one.rod({0,1.0,.24},{w,1.0,.24},.03,Bronze);const int home=kit.lib.f.add(one.take());
                b.all.clear();b.box(-e,e,-14,-3,-e,e,Dark);for(int j=0;j<24;++j)for(int i=0;i<28;++i){const double z=-e+j*h;if(d.odds(.90))b.place(home,{-e+i*w,0,z},0,1,1,1,unsigned(d.of(1,1e9)));else{const double t_=d.of(.1,1.5);const int m_=d.odds(.5)?int(Skin1):int(SheetOchre);b.box(-e+i*w,-e+i*w+w,-3,t_,z,z+h,m_);}}
                for(double x:{-e+.6,e-.6})b.box(x-.6,x+.6,0,2.2,-e,e,Skin1);for(double z:{-30.,0.,30.})lamp(d.of(-40,40),2,z);if(calm()&&nights())for(double z:{-37.6,-12.4,12.8,38.})for(double x=-44;x<50;x+=12.6)lamp(x,2.4,z);break;}
            case 4:case 9:{if(calm())lit_=true;                                                                    // docks: a bay with ships in it, or an empty one
                b.all.clear();b.box(-e,e,-60,-44,-e,e,Dark);for(int q:{-1,1}){b.box(q>0?36:-e,q>0?e:-36,-44,3.5,-e,e,Skin1);b.box(-36,36,-44,3.5,q>0?32:-e,q>0?e:-32,Skin0);b.box(q*36-1.6,q*36+1.6,3.5,6.2,-34,34,Saffron);b.box(-37,37,3.5,6.2,q*32-1.6,q*32+1.6,Saffron);}
                for(int k=0;k<5;++k){const double y=-40+8*k;for(int q:{-1,1})b.box(q>0?31:-36,q>0?36:-31,y,y+.4,-32,32,Plate);for(double x:{-33.,33.}){b.rod({x>0?31.2:-31.2,y+1.2,-32},{x>0?31.2:-31.2,y+1.2,32},.05,Bronze);for(double z:{-24.,-8.,8.,24.})lamp(x,y+3.6,z);}}
                for(double z:{-20.,20.}){b.box(-36,36,-7,-4.6,z-1.1,z+1.1,Saffron);const double a_=d.of(-20,5),c_=d.of(6,22);b.box(a_,c_,-9,-4.4,z-2,z+2,Skin2);}
                if(t==4){b.shuttle({-4,-24,-14},d.of(-.2,.2));b.shuttle({6,-34,16},d.of(2.9,3.3));b.shuttle({2,14,4},1.2);}for(int i=0;i<16;++i){const double x=d.of(-28,26),z=d.of(-28,26);const double t_=-44+2.6*(1+int(d.of(0,2.9)));const int m_=d.odds(.3)?int(Rust):d.odds(.5)?int(Indigo):int(SheetOchre);b.box(x,x+6,-44,t_,z,z+2.5,m_);}
                for(double x:{-42.,42.})for(double z:{-38.,38.}){lamp(x,7,z);if(calm()&&nights())flood(x,16,z*.62,t==4?260000:60000);}break;}
            case 5:plates(-e,e,-e,e,6,20);for(int i=0;i<3;++i){const double x=-32+32*i+d.of(-5,5),z=d.of(-28,28),r=d.of(6,11);b.put(i%2?int(Oval):int(Cylinder),{x,r*.7+1,z},{r,i%2?r:r*.8,r},i%2?int(Skin0):int(Skin2));b.ring(x,z,0,2.4,r*1.08,r*1.08,1.2,Dark);b.rod({x,r+1,z},{x+d.of(-15,15),1,z+16},.45,Copper);}for(int i=0;i<5;++i){const double x=d.of(-45,45),z=d.of(-45,45);b.rod({x,0,z},{x,d.of(12,38),z},.16,Plate);}if(calm()&&nights())for(double x:{-34.,30.})flood(x,18,x*.6,90000);break;          // tanks and masts
            case 6:plates(-e,e,-e,e,4,30);for(double x=-e+6;x<e-4;x+=15.6)for(double z=-e+6;z<e-4;z+=12.4){b.box(x,x+14,3.2,3.5,z,z+11,Solar);b.box(x-.2,x+14.2,3.0,3.25,z-.2,z+11.2,Plate);b.rod({x+7,0,z+5.5},{x+7,3.1,z+5.5},.3,Dark);}break;
            case 8:plates(-e,e,-e,e,8,13);{for(double x:{-28.,12.})for(double z=-46;z<46;z+=1.2)b.rod({x-.4,1.9,z},{x+.4,1.9,z},.03,Bronze);for(double x:{-28.4,-27.6,11.6,12.4})b.rod({x,1.9,-46},{x,1.9,46},.05,Bronze);}break;
            case 10:plates(-e,e,-e,e,5,24);for(int i=0;i<2;++i){const double z=-24+46*i;b.ring(0,z,0,9,20,20,3.5,Skin1);b.drum(0,z,0,3,17,17,Black);for(int k=0;k<8;++k){const double a=k*M_PI/4;b.rod({17*std::cos(a),8,z+17*std::sin(a)},{0,8.5,z},.4,Plate);}b.drum(0,z,3,10,3,3,Skin3);}break;            // great vents
            case 11:plates(-e,e,-e,e,4,30);b.box(-e,e,.2,7.5,-9,9,Skin1);b.box(-e,e,7.5,8.3,-11,11,Dark);for(double x=-e+4;x<e;x+=8.4){b.box(x-.5,x+.5,0,8.8,-11.5,11.5,Plate);b.box(x+1.2,x+5.8,3.4,5.8,9,9.12,Pane);b.box(x+1.2,x+5.8,3.4,5.8,-9.12,-9,Pane);}if(calm()&&nights())for(double x=-44;x<50;x+=12.6)for(int q:{-1,1})lamp(x,5.4,q*15);break;                               // a railway in its tube
            case 14:{b.all.clear();b.box(-e,e,-16,-11,-e,e,Dark);                               // homes with deep loggias, bays and storeys of unlike size
                for(double z=-e;z<e-3;){const double h=std::min(e-z,d.of(4,6.4));b.box(-e,e,-11,.4,z,z+.5,Concrete);for(double x=-e;x<e-3;){double w=std::min(e-x,d.of(5,15));if(e-x-w<4)w=e-x;const double in=d.odds(.3)?-1.2:d.of(-8,-3);b.box(x,x+.45,-11,.2,z,z+h,d.odds(.5)?int(Concrete):int(Skin0));
                    if(d.odds(.06)){const double t_=d.of(-.5,1);const int m_=d.odds(.5)?int(SheetOchre):int(Clay);b.box(x+.45,x+w,-11,t_,z+.5,z+h,m_);}else{b.box(x+.45,x+w,in-.3,in-.2,z+.5,z+h,Pane);for(double u=x+1.6;u<x+w-.6;u+=d.of(1.3,2.8))b.box(u,u+.08,in-.4,in-.1,z+.5,z+h,Dark);
                        if(in<-2){for(double g:{.35,.7,1.05})b.rod({x+.45,.1,z+.5+g},{x+w,.1,z+.5+g},.025,Bronze);if(d.odds(.5)){const double u=d.of(x+1,x+w-1);b.box(u-.6,u+.6,in+.3,in+.9,z+.5,z+1.25,Timber);}if(d.odds(.3))b.box(x+.45,x+w,-1.6,.3,z+h-.12,z+h,d.odds(.5)?int(Rust):int(Indigo));}}x+=w;}z+=h;}break;}
            case 15:{b.all.clear();b.box(-e,e,-44,-40,-e,e,Dark);                               // a station of the wheel's railway: three tall halls, platforms, glazed back wall, lifts
                for(int q=0;q<4;++q){const double x=-e+q*(2*e-6)/3;b.box(x,x+6,-40,2.5,-e,e,Skin0);for(double z=-e+3;z<e;z+=7)b.box(x-.3,x+6.3,2.5,3,z,z+.6,Skin1);}b.box(-e,e,-40,1.5,-e,-e+5,Concrete);b.box(-e,e,-40,1.5,e-7,e,Skin1);
                for(double y:{-34.,-20.,-6.}){b.box(-e,e,y-3,y+3,-e+5,-e+6.1,Concrete);b.box(-e,e,y+3.2,y+3.35,-e+5,-e+5.4,Bronze);b.box(-e,e,y+4.9,y+5.05,-e+5,-e+5.4,Bronze);}
                for(double z=-e+22;z<e-10;z+=19){b.box(-e,e,-40,-31,z,z+.9,Concrete);b.box(-e,e,-39.6,-39.5,z+.9,z+18,Pane);for(double x=-e;x<e;x+=2.4)b.box(x,x+.14,-39.5,-39.2,z+.9,z+18,Dark);b.rod({-e,-31.2,z+2},{e,-31.2,z+2},.05,Bronze);}
                for(int q=0;q<3;++q){const double x=-e+3+(q+.5)*(2*e-6)/3+9;for(int g:{-1,1})b.rod({x+2.4*g,-4,-e},{x+2.4*g,-4,e},.22,Plate);const double z=d.of(-35,30);b.box(x-2.1,x+2.1,-6,-2,z,z+6,Pane);b.box(x-2.3,x+2.3,-6.2,-1.8,z+6,z+6.5,Skin2);b.box(x-2.3,x+2.3,-6.2,-1.8,z-.5,z,Skin2);for(double u=-e+11;u<e-10;u+=12)lamp(x-9,-20,u);}break;}
            case 12:b.box(-e,e,-14,0,-e,e,Concrete);for(int j=0;j<6;++j){const double z=-e+j*16.8;b.box(-e,e,0,6.5,z,z+1.2,Concrete);b.box(-e,e,0,5,z+1.2,z+2.4,Grass);for(double x=-e+4;x<e;x+=d.of(6,13)){const double r=d.of(1.3,2.8);b.box(x,x+r*2,3.5,4.6,z+2.2,z+2.6,Granite);}}if(calm()&&nights())for(int j=0;j<6;++j)for(double x=-44;x<50;x+=12.6)lamp(x,9.6,-e+j*16.8+3.4);break;                       // hanging gardens
            default:plates(-e,e,-e,e,9,8);
            }
            for(int q:{-1,1})b.box(-e,e,-.6,q>0?1.1:.7,q*e-.55,q*e+.0,Dark);                       // every tile ends in a frame
            if(lit_)for(double y:{-14.,-30.})for(int q:{-1,1})b.box(-30,30,y,y+.35,q>0?31.4:-31.9,q>0?31.9:-31.4,civ::Lamp);      // strips of light along the bay
            tilePart[size_t(t)]=kit.lib.f.add(b.take());
        }
    }
    #include "civ-cable-hill.hpp"
#include "civ-cable-bulk.hpp"
    #include "civ-cable-land.hpp"
#include "civ-cable-deck.hpp"
#include "civ-cable-site.hpp"
#include "civ-cable-works.hpp"
    static constexpr bool blobs=false;                                     // trees of ovals look like toys: left out until the real plants (Garden, beds) reach the ring
    int lanternPart=-1;std::vector<int> treePart;std::vector<std::vector<std::array<double,4>>> landLamp;int postPart=-1,mastPart=-1;      // fourth number: its lumens, 0 = a low lantern
    static constexpr double postTall=7;static constexpr double hoodDown=.85;      // share of a hooded lantern's light that leaves downwards, as from a flat plate
    static double tallLm(double tall,double x,double z){return 157*(tall-.35)*(tall-.35)*(.98+.15*civ::skin::rnd(int(x*2),int(z*2),4711));}

    static bool plants(){static const bool q=[]{const char* e=std::getenv("PERI_CIV_CABLE_TREES");return e&&*e=='1';}();return q;}
    static double treeScale(){return plants()?.68:1.;}      // these trees are 14 to 22 m high, the stand-ins were 8 to 15
    std::vector<int> shrubPart,grove[3];      // grove: temperate, cool, warm; every land has one of them
    void makeTrees(){
        if(plants()){auto& f_=kit.lib.f;civtree::Look k;k.leaves=Foliage;f_.leaf=Foliage;k.bark=Trunk;k.warmth=.5;k.wet=.6;auto& f=kit.lib.f;for(int c=0;c<3;++c){k.seed=unsigned(c+1);k.warmth=c==0?.5:c==1?.2:.8;k.wet=c==2?.7:.6;k.far=false;const auto full=civtree::parts(f,k);k.far=true;const auto thin=civtree::parts(f,k);f.light.resize(f.part.size(),-1);
            for(size_t i=0;i<full.size();++i){f.light[size_t(full[i])]=thin[i];if(c==0)(i<8?treePart:shrubPart).push_back(full[i]);if(i<8)grove[c].push_back(full[i]);}}return;}
        using namespace civ;for(int k=0;k<6;++k){civ::Dice d(uint64_t(k)*53+3);Build b;const double tall=d.of(8,15);P top{d.of(-.6,.6),tall*.45,d.of(-.6,.6)};b.rod({0,-.5,0},top,tall*.022,Trunk);
            const std::function<void(P,P,double,int)> branch=[&](P at,P way,double l,int n){const P to=at+way*l;b.tube(at,at+way*(l*.5)+P{d.of(-.1,.1)*l,.08*l,d.of(-.1,.1)*l},to,l*.030+.008,Trunk);if(n==0){for(int i=0;i<5;++i){const double r=l*d.of(.22,.42);const P c_=to+P{d.of(-.6,.6)*l,d.of(-.2,.5)*l,d.of(-.6,.6)*l},h_{r,r*d.of(.45,.7),r*d.of(.8,1.1)};const double t_=d.of(0,3);b.put(Oval,c_,h_,Leafy,t_);}return;}
                for(int i=0;i<3;++i){const double a=2*M_PI*(i+d.of(-.25,.25))/3;const P w_=(way*.8+P{std::cos(a)*.8,d.of(.1,.5),std::sin(a)*.8}).unit();const double l_=l*d.of(.58,.75);branch(to,w_,l_,n-1);}};
            for(int i=0;i<4;++i){const double a=2*M_PI*(i+d.of(-.2,.2))/4;const P w_=P{std::cos(a),d.of(.5,1.1),std::sin(a)}.unit();const double l_=tall*d.of(.17,.25);branch(top*(.72+.09*i),w_,l_,2);}
            treePart.push_back(kit.lib.f.add(b.take()));}
    }
    void makeShips(){                                                                   // three freighters of 180, 320 and 560 m, upright: the bow looks to +y
        using namespace civ;for(int n=0;n<3;++n){civ::Dice d(uint64_t(n)*331+seed);Build b;const double L=n==0?90:n==1?160:280,r=n==0?11:n==1?17:26;
            for(int e:{-1,1})for(int g:{-1,1})b.rod({e*r*.35,-L*.8,g*r*.35},{e*r*.35,L*.75,g*r*.35},r*.05,Plate);for(double y=-L*.8;y<L*.75;y+=r*.7)for(int e:{-1,1}){b.rod({-r*.35,y,e*r*.35},{r*.35,y+r*.7,e*r*.35},r*.025,Plate);b.rod({e*r*.35,y,-r*.35},{e*r*.35,y+r*.7,r*.35},r*.025,Plate);}
            for(double y=-L*.55;y<L*.55;){const double l=d.of(r*.8,r*2);if(d.odds(.35)){b.put(Oval,{0,y+l/2,0},{r*.95,l*.52,r*.95},d.odds(.6)?int(Skin0):int(Skin2));}else for(int q=0;q<8;++q){const double a=q*M_PI/4;if(d.odds(.12))continue;const double c=std::cos(a)*r*.75,s=std::sin(a)*r*.75;b.box(c-r*.27,c+r*.27,y+.3,y+l-.3,s-r*.27,s+r*.27,d.odds(.35)?int(Rust):d.odds(.4)?int(Indigo):d.odds(.5)?int(SheetOchre):int(Skin1));}y+=l+d.of(.5,2);}
            b.drum(0,0,L*.75,L*.88,r*.8,r*.8,Skin0);b.drum(0,0,L*.88,L*.96,r*.6,r*.6,Skin1);b.put(Oval,{0,L*.96,0},{r*.55,r*.5,r*.55},Skin0);for(double y=L*.77;y<L*.87;y+=3.2)for(int q=0;q<14;++q){const double a=q*M_PI/7;b.put(Box,{std::cos(a)*r*.8,y,std::sin(a)*r*.8},{.9,.7,.9},Pane,-a);}
            b.drum(0,0,-L*.88,-L*.8,r*.7,r*.7,Skin3);for(int q=0;q<4;++q){const double a=q*M_PI/2+.78,c=std::cos(a)*r*.42,s=std::sin(a)*r*.42;b.ring(c,s,-L*1.0,-L*.88,r*.3,r*.3,r*.05,Dark);b.drum(c,s,-L*.95,-L*.88,r*.16,r*.16,Copper);}
            for(int e:{-1,1})b.box(e>0?r:-r*3.4,e>0?r*3.4:-r,-L*.7,-L*.3,-.4,.4,Black);for(int e:{-1,1})b.put(Oval,{e*r*1.05,L*.8,0},{.7,.7,.7},civ::Lamp);
            shipPart.push_back(kit.lib.f.add(b.take()));}
    }
    void make(const WheelRecord& q,unsigned s){
        using namespace civ;const auto t0=std::chrono::steady_clock::now();rec=q;seed=s;segments=int(std::lround(2*M_PI*q.R/785));half=q.R*std::tan(M_PI/segments);makeTiles();makeStock();if((twelve()||harbours()||plants())&&treePart.empty())makeTrees();const double Z=q.wide/2;std::vector<int> part;landZ=int(std::lround(q.wide/tile));
        const int along=landZ,up=int(std::floor((q.wall+q.skirt)/tile));const auto wideAt=[&](double y){return (q.R-y)*std::tan(M_PI/segments);};makeShips();if(bulk()){makeBulkParts();for(int v=0;v<sides_;++v)makeSide(v);}{Build w;w.loft(0,.5,{0,0,.13,.13,.05},{0,0,.09,.09,.04},Dark);w.rod({0,.5,0},{0,4.22,0},.05,Dark);w.drum(0,0,4.2,4.28,.17,.17,Dark);w.drum(0,0,4.28,4.62,.15,.19,Lantern);for(int k=0;k<4;++k){const double a=(k+.5)*M_PI/2;w.rod({.17*std::cos(a),4.26,.17*std::sin(a)},{.2*std::cos(a),4.64,.2*std::sin(a)},.014,Dark);}w.dome(0,0,4.62,4.86,.36,.26,.02,Copper);lanternPart=kit.lib.f.add(w.take());}
        // Street posts of seven metres, hooded lanterns that throw their light down: one lantern, or two on a crossbar.
        if(street_())for(int e=0;e<2;++e){const double T=postTall,g=1.15;Build w;w.loft(0,.7,{0,0,.17,.17,.05},{0,0,.11,.11,.04},Dark);w.rod({0,.7,0},{0,T-.3*g,0},.062,Dark);if(!e){w.rod({-.8,T-.5,0},{.8,T-.5,0},.04,Dark);for(int q:{-1,1})w.rod({0,T-1.1,0},{q*.62,T-.5,0},.025,Dark);}
            for(int q=-1;q<=1;q+=2){if(e&&q>0)break;const double X=e?0:q*.8;w.drum(X,0,T-.5,T-.22*g,.05,.17*g,Dark);w.drum(X,0,T-.22*g,T+.12*g,.15*g,.19*g,Lantern);for(int k=0;k<4;++k){const double a=(k+.5)*M_PI/2;w.rod({X+.17*g*std::cos(a),T-.24*g,.17*g*std::sin(a)},{X+.2*g*std::cos(a),T+.14*g,.2*g*std::sin(a)},.014*g,Dark);}w.dome(X,0,T+.12*g,T+.36*g,.36*g,.26*g,.02,Copper);}(e?mastPart:postPart)=kit.lib.f.add(w.take());}
        if(street_()){{Build w;w.box(-.07,.07,-.12,.14,-.05,0,Dark);w.rod({0,.05,-.04},{0,.12,-.24},.018,Dark);w.dome(0,-.24,.02,.13,.17,.14,.015,Copper);w.put(Oval,{0,.02,-.24},{.065,.055,.065},civ::Lamp);doorPart=kit.lib.f.add(w.take());}{Build w;w.rod({0,0,0},{0,2.7,0},.045,Dark);w.dome(0,0,2.72,2.86,.2,.16,.015,Bronze);w.put(Oval,{0,2.7,0},{.085,.07,.085},civ::Lamp);stepPart=kit.lib.f.add(w.take());}}std::vector<int> farPart;landLamp.assign(size_t(sorts),{});if(decks_())makeDeckTown();makeWorks();
        for(int k=0;k<sorts;++k){
            Build b,f;civ::Dice d(uint64_t(k)*6151+seed);const double deep=deepOf(k,q.deep),wo=wideAt(-deep);const bool gap=empty(k),land=hasLand(k),frame=k==Keel||k==KeelEnd||k==Ribs;
            // A copy's own y is the outside; its box is stretched a little to close the gaps between segments.
            const auto put=[&](int t,P at,P u,P v,double sx,unsigned id){const P key=std::abs(v.x)>.7?P{0,at.y,at.z}:at;Copy c;c.part=tilePart[size_t(t)];c.at=at;const bool half_=turned(t,key);if(half_)u=u*-1.;c.u=u;c.v=v;c.w=u.cross(v);c.sx=sx;c.sy=1;c.sz=1;c.seed=id;b.copies.push_back(c);};
            const auto both=[&](double x0,double x1,double y0,double y1,double z0,double z1,int m){b.box(x0,x1,y0,y1,z0,z1,m);f.box(x0,x1,y0,y1,z0,z1,m);};
            if(land){makeLand(b,k);f.box(-half,half,-30,0,-Z,Z,Grass);for(int s:{-1,1})for(int e=1;e<9;++e){const double q0=.55*Z+.45*Z*e/9;f.box(-half,half,-1,9.*e,s>0?q0:-Z,s>0?Z:-q0,Grass);}}
            if(!gap){
                if(!frame){b.box(-half,half,-deep+14,-30,-Z,Z,Dark);f.box(-wo,wo,-deep,-30,-Z,Z,Dark);}
                for(int i=0;i<across;++i)for(int j=0;j<along;++j){const double x=(i+.5)/across*2-1,z=-Z+(j+.5)*q.wide/along;if((k==Keel||k==KeelEnd)||(k==Ribs&&skin::noise(i*.21+3,j*.17,seed+50)>.42)||(k==Plated&&skin::noise(i*.3,j*.3,seed+51)>.72))continue;
                    put(tileAt(k,0,i,j),{x*wo,-deep,z},{1,0,0},{0,-1,0},2*wo/across/tile,unsigned(k*8191+i*91+j));if(frame)f.box(x*wo-wo/across,x*wo+wo/across,-deep,-deep+14,z-tile/2,z+tile/2,Dark);}
            }
            if(frame)f.box(-wo,wo,-deep+16,-32,-Z,Z,Lattice);
            if(frame&&bulk())makeSite(k,b,f,deep);
            if(frame){                                                                       // keel, girders and posts, all of them big enough to be seen from far away
                for(double z=-Z+60;z<Z;z+=222){both(-wo,wo,-deep+14,-deep+44,z-11,z+11,int(z/222)%4?int(Skin1):int(Rust));if(k==Ribs||int(z/222)%3==0)both(-half,half,-60,-30,z-9,z+9,Skin1);}
                for(double x=-half+49;x<half;x+=98){both(x-10,x+10,-deep+14,-deep+58,-Z,Z,Skin1);both(x-8,x+8,-64,-34,-Z,Z,Skin2);for(double z=-Z+60;z<Z;z+=444)both(x-7,x+7,-deep+44,-34,z-7,z+7,Skin1);}
                for(double x=-half+49;x<half;x+=98)for(double z=-Z+60;z<Z-444;z+=444)b.rod({x,-deep+58,z},{x,-34,z+444},3.2,Plate);
            }
            if(k==Ribs||k==Plated||k==Keel||k==KeelEnd||k==Bare)for(int i=0;i<7;++i){         // cranes with work lamps, scaffolds, stores
                const double x=d.of(-half+90,half-90),z=d.of(-Z+200,Z-200),y=land?0:-34,h=d.of(120,260),l=d.of(70,170),a=d.of(0,6.28),c=std::cos(a),s=std::sin(a);
                for(int e:{-1,1})for(int g:{-1,1})b.rod({x+3*e,y,z+3*g},{x+3*e,y+h,z+3*g},.45,Saffron);for(double v=0;v<h-6;v+=6)for(int e:{-1,1}){b.rod({x-3,y+v,z+3*e},{x+3,y+v+6,z+3*e},.16,Saffron);b.rod({x+3*e,y+v,z-3},{x+3*e,y+v+6,z+3},.16,Saffron);}
                for(double u:{-1.6,1.6})b.rod({x-c*l*.35-s*u,y+h,z-s*l*.35+c*u},{x+c*l-s*u,y+h,z+s*l+c*u},.4,Saffron);b.rod({x-c*l*.35,y+h+5,z-s*l*.35},{x+c*l,y+h+2,z+s*l},.35,Saffron);b.rod({x,y+h,z},{x,y+h+16,z},.7,Saffron);b.rod({x,y+h+16,z},{x+c*l*.8,y+h+3,z+s*l*.8},.12,Dark);b.box(x-c*l*.33-5,x-c*l*.33+5,y+h-7,y+h,z-s*l*.33-3,z-s*l*.33+3,Concrete);
                b.box(x-2.5,x+2.5,y+h-5,y+h-1,z-2.5,z+2.5,Skin2);b.rod({x+c*l*.7,y+h,z+s*l*.7},{x+c*l*.7,y+h*.4,z+s*l*.7},.08,Dark);b.box(x+c*l*.7-9,x+c*l*.7+9,y+h*.4-1.4,y+h*.4,z+s*l*.7-1.2,z+s*l*.7+1.2,Rust);for(double u:{.2,.5,.95})b.put(Oval,{x+c*l*u,y+h-.7,z+s*l*u},{.5,.35,.5},civ::Lamp);
                for(int e=0;e<9;++e){const double u=x+d.of(-60,60),v=z+d.of(-60,60);const double t_=y+2.6*(1+int(d.of(0,3.9)));const int m_=d.odds(.4)?int(Rust):d.odds(.5)?int(Skin2):int(Indigo);b.box(u,u+12,y,t_,v,v+2.5,m_);}}
            const bool older=!grown(k)&&land&&!frame;
            if(grown(k)||older){                                                                    // later blocks on the older hull; tiles stay in the same grid, so near and far agree
                std::vector<char> used(size_t(across*along),0);const bool order=older&&calm();const int blocks=order?16:older?12+int(d.of(0,16)):30+14*(k-Thick0);
                for(int n=0;n<blocks;++n){int a=1+int(d.of(0,2.99)),c=2+int(d.of(0,6.99)),i0=int(d.of(0,across-a+.99)),j0=int(d.of(0,along-c+.99));if(order){static const int from[4]={12,30,53,70},deepRow[4]={7,6,6,7};a=across/4;c=deepRow[n%4];i0=n/4*a;j0=from[n%4];}bool ok=true;for(int i=i0;i<i0+a;++i)for(int j=j0;j<j0+c;++j)ok=ok&&!used[size_t(i*along+j)];if(!ok)continue;for(int i=i0;i<i0+a;++i)for(int j=j0;j<j0+c;++j)used[size_t(i*along+j)]=1;
                    const double drop=order?(n%4==0||n%4==3?46.:84.)+(n/4==1+(k&1)?26:0):older?d.of(26,d.odds(.25)?260:120):d.of(50,310),y=-deep-drop,w=wideAt(y),x0=(i0/double(across)*2-1)*w,x1=((i0+a)/double(across)*2-1)*w,z0=-Z+j0*q.wide/along,z1=-Z+(j0+c)*q.wide/along;b.box(x0+1,x1-1,y+14,-deep+6,z0+1,z1-1,d.odds(.5)?Skin1:Skin0);f.box(x0,x1,y,-deep+6,z0,z1,Dark);
                    for(double v=y+18;v<-deep;v+=d.of(9,16)){b.box(x0-1.2,x1+1.2,v,v+1.1,z0-1.2,z1+1.2,d.odds(.8)?int(Skin3):int(Skin2));for(double u=x0+6;u<x1-6;u+=d.of(9,30))for(double z:{z0+1,z1-1}){const double l_=d.of(2,7);const int m_=d.odds(.5)?int(Pane):int(Plate);b.box(u,u+l_,v+2,v+6,z-.7,z+.7,m_);}}
                    for(int i=i0;i<i0+a;++i)for(int j=j0;j<j0+c;++j)put(tileAt(k,0,i,j),{((i+.5)/across*2-1)*w,y,-Z+(j+.5)*q.wide/along},{1,0,0},{0,-1,0},2*w/across/tile,unsigned(k*8191+i*91+j+5));
                    if(d.odds(.3)){const double u=(x0+x1)/2,v=(z0+z1)/2;b.rod({u,y,v},{u,y-d.of(120,420),v},2.2,Plate);b.put(Oval,{u,y-60,v},{16,10,16},Skin0);}}
                // Radiators stand in two closed belts round the whole wheel, edge on, one comb behind the other: from far away two dark lines, near by blades 130 m high.
                if(order)for(int belt:{8,along-11})for(int i0=0;i0<across;++i0){bool ok=true;for(int j=belt;j<belt+3;++j)ok=ok&&!used[size_t(i0*along+j)];if(!ok)continue;for(int j=belt;j<belt+3;++j)used[size_t(i0*along+j)]=1;
                    const double x0=(i0/double(across)*2-1)*wo,x1=((i0+1)/double(across)*2-1)*wo,z0=-Z+belt*q.wide/along,z1=z0+3*q.wide/along;for(double z=z0+24;z<z1-10;z+=44){both(x0+4,x1-4,-deep-130,-deep-12,z-1.1,z+1.1,Solar);for(double x=x0+6;x<x1;x+=14.5)b.rod({x,-deep-130,z-1.3},{x,-deep,z-1.3},.35,Copper);b.box(x0+2,x1-2,-deep-132,-deep-130,z-1.8,z+1.8,Skin0);b.box(x0+2,x1-2,-deep-13,-deep-9,z-2.4,z+2.4,Skin3);}}
                // What stands on the hull itself: tank farms, radiators edge on, docks with ships. Each keeps to free tiles.
                if(older)for(int n=0;n<9;++n){const int sort=order?(n<1?0:2):n<3?0:n<7?1:2,a=sort==1?1:2,c=sort==2?5:3;int i0=int(d.of(0,across-a+.99)),j0=int(d.of(0,along-c+.99));if(order){if(n>1||(n==1&&k%3))break;i0=n?across/2-1:1+(k%3)*2;j0=n?22:along/2-1;}bool ok=true;for(int i=i0;i<i0+a;++i)for(int j=j0;j<j0+c;++j)ok=ok&&!used[size_t(i*along+j)];if(!ok)continue;for(int i=i0;i<i0+a;++i)for(int j=j0;j<j0+c;++j)used[size_t(i*along+j)]=1;
                    const double x0=(i0/double(across)*2-1)*wo,x1=((i0+a)/double(across)*2-1)*wo,z0=-Z+j0*q.wide/along,z1=-Z+(j0+c)*q.wide/along,xm=(x0+x1)/2,zm=(z0+z1)/2;
                    if(sort==0){const double r=d.of(26,40);const int coat=d.odds(.6)?int(Skin0):int(Skin2);for(double x:{xm-48,xm+48})for(double z=z0+50;z<z1-20;z+=100){const P at{x,-deep-r-22,z};b.put(Oval,at,{r,r,r},coat);f.put(Oval,at,{r,r,r},coat);b.put(Oval,at,{r+.6,1.6,r+.6},Skin3);for(int e=0;e<8;++e){const double h=e*M_PI/4;b.rod({x+r*.86*std::cos(h),-deep+1,z+r*.86*std::sin(h)},{x+r*.92*std::cos(h),-deep-r-14,z+r*.92*std::sin(h)},.8,Plate);}b.rod({x,-deep-12,z},{x,-deep-12,z+100},1.6,Copper);}}
                    else if(sort==1){const double tall=d.of(130,300);for(double z=z0+24;z<z1-10;z+=44){both(x0+6,x1-6,-deep-tall,-deep-12,z-1.1,z+1.1,Solar);for(double x=x0+6;x<x1;x+=14.5)b.rod({x,-deep-tall,z-1.3},{x,-deep,z-1.3},.35,Copper);b.box(x0+4,x1-4,-deep-tall-2,-deep-tall,z-1.8,z+1.8,Skin0);b.box(x0+4,x1-4,-deep-13,-deep-9,z-2.4,z+2.4,Skin3);}}
                    else{const double l=d.of(180,300);both(xm-9,xm+9,-deep-l,-deep+2,zm-9,zm+9,Skin1);for(double y=-deep-8;y>-deep-l;y-=16){b.box(xm-11,xm+11,y-2,y,zm-11,zm+11,Skin3);b.box(xm-9.2,xm+9.2,y-12,y-4,zm-3,zm+3,Pane);b.put(Oval,{xm+7,y-8,zm+9.6},{.5,.35,.5},civ::Lamp);}
                        for(int e:{-1,1}){Copy s;s.part=shipPart[size_t((n+k+(e>0))%3)];s.at={xm,-deep-l*.62,zm+e*78.};s.v={0,-1,0};s.u={1,0,0};s.w=s.u.cross(s.v);s.sx=s.sy=s.sz=1;s.seed=unsigned(n*77+e);b.copies.push_back(s);f.copies.push_back(s);}}}
            }
            // End walls: gates at the gap and at the bare keel, and below the usual depth where a thicker segment begins.
            const auto wallAt=[&](int side,int j0,int j1){for(int j=j0;j<j1;++j){const double y=-q.skirt+(j+.5)*tile,x=side*(wideAt(y)-30);for(int i=0;i<along;++i){put(tileAt(k,5,i,j),{x,y,-Z+(i+.5)*q.wide/along},{0,0,1},{double(-side),0,0},q.wide/along/tile,unsigned(k*733+i*17+j*3));}}
                const double y0=-q.skirt+j0*tile,y1=-q.skirt+j1*tile,x=side*(wideAt(y1)-30);b.box(std::min(x,x+side*30.)+(side>0?14:0),std::max(x,x+side*30.)-(side>0?0:14),y0,y1,-Z,Z,Dark);f.box(std::min(x,x+side*30.),std::max(x,x+side*30.),y0,y1,-Z,Z,Dark);};
            const int floor_=int(std::ceil((q.skirt-q.deep)/tile));
            if(k==GapFirst||k==GapLast||k==KeelEnd){const int side=k==GapFirst?1:-1;wallAt(side,floor_,bulk()?17:up);if(bulk())makeBulk(k,side,b,f);
                if(gap)for(int i=0;i<9;++i){                                                      // piers with ships at them
                    const double z=-Z+700+950*i+d.of(-120,120),y=d.of(-700,2200),x0=side*(half-40),l=d.of(260,520);const double a=std::min(x0,x0-side*l),c=std::max(x0,x0-side*l);both(a,c,y-9,y+9,z-9,z+9,Skin1);for(double u=a+8;u<c;u+=16){b.box(u,u+2,y-11,y+11,z-11,z+11,Skin3);b.put(Oval,{u+8,y+9.6,z+7},{.5,.35,.5},civ::Lamp);b.box(u+4,u+12,y-3,y+3,z-9.2,z+9.2,Pane);}
                    Copy s;s.part=shipPart[size_t(i%3)];s.at={x0-side*(l*.5+40),y,z+side*(i%2?70.:-70.)};s.v={double(-side),0,0};s.u={0,0,1};s.w=s.u.cross(s.v);s.sx=s.sy=s.sz=1;s.seed=unsigned(i*77);b.copies.push_back(s);f.copies.push_back(s);}}
            if((k==GapFirst||k==GapLast||k==KeelEnd)&&!bulk())for(int side:{k==GapFirst?1:-1}){const double x=side*(wideAt(q.wall)-30);const auto slab=[&](double a,double y0,double y1,double z0,double z1,int m){both(std::min(x,x-side*a),std::max(x,x-side*a),y0,y1,z0,z1,m);};for(double z=-Z+225;z<Z;z+=450)slab(52,-q.deep,q.wall,z-13,z+13,Skin0);for(double y:{420.,1180.,1900.,2560.})slab(70,y-9,y+9,-Z,Z,Skin1);}
            if(grown(k))for(int side:{-1,1})wallAt(side,-int((deep-q.skirt)/tile),floor_);
            if(gap){for(double z:{-3900.,-2300.,-800.,800.,2300.,3900.}){b.rod({-wideAt(-700),-700,z},{wideAt(-700),-700,z},26,Skin1);f.rod({-wideAt(-700),-700,z},{wideAt(-700),-700,z},26,Skin1);for(double x=-half+20;x<half;x+=46)b.put(Box,{x,-700,z},{2.4,29,29},Skin3);}
                if(k==GapMiddle&&d.odds(.99)){Copy s;s.part=shipPart[2];s.at={60,900,-1500};s.v=P{.8,.1,.59}.unit();s.u=P{-.59,0,.8}.unit();s.w=s.u.cross(s.v);s.sx=s.sy=s.sz=1;s.seed=5;b.copies.push_back(s);f.copies.push_back(s);}}
            for(int e:{-1,1}){const double z=e*(Z+q.rim);b.box(-half*(1-q.wall/q.R),half*(1-q.wall/q.R),-q.skirt,q.wall+14,e>0?Z+14:-Z-q.rim+14,e>0?Z+q.rim-14:-Z-14,Dark);
                for(int g=0;g<4;++g){const double y0=-q.skirt+(q.wall+q.skirt)*g/4,y1=-q.skirt+(q.wall+q.skirt)*(g+1)/4,w=wideAt((y0+y1)/2);f.box(-w,w,y0,y1,e>0?Z:-Z-q.rim,e>0?Z+q.rim:-Z,Dark);}
                for(int j=0;j<up;++j){const double y=-q.skirt+(j+.5)*tile,w=wideAt(y);for(int i=0;i<across;++i){const double x=((i+.5)/across*2-1)*w;put(tileAt(k,e>0?1:2,i,j),{x,y,z},{e>0?1.:-1.,0,0},{0,0,double(e)},2*w/across/tile,unsigned(k*911+i*7+j*77+e));
                    if((y>90&&!bulk())||!land)put(tileAt(k,e>0?3:4,i,j),{x,y,e*Z},{e>0?-1.:1.,0,0},{0,0,double(-e)},2*w/across/tile,unsigned(k*917+i*5+j*71+e));}}
                const double w=wideAt(q.wall);both(-w,w,q.wall+14,q.wall+22,e>0?Z-6:-Z-q.rim-6,e>0?Z+q.rim+6:-Z+6,Skin1);}
            if(land&&bulk())for(int e:{-1,1})for(int t:{0,1}){Copy c;c.part=(t?sideFar:sidePart)[size_t(sideOf(k,e))];c.at={0,0,e*Z};c.u={double(e),0,0};c.v={0,1,0};c.w={0,0,double(e)};c.sx=c.sy=c.sz=1;c.seed=unsigned(k*41+e+3);(t?f:b).copies.push_back(c);}
            if(!gap&&!frame&&!bulk())for(int e:{-1,1}){                                                 // the inner walls' great relief: ribs, garden terraces, lift towers
                for(int c=0;c<4;++c){const double x=(c/4.*2-1)*wideAt(0)*.985+6;both(x-7,x+7,70,q.wall,e>0?Z-46:-Z-2,e>0?Z+2:-Z+46,Skin0);for(double y=90;y<q.wall-20;y+=25.2)b.box(x-7.8,x+7.8,y,y+2.2,e>0?Z-47:-Z,e>0?Z:-Z+47,Skin1);}
                for(int j=26;j<up;j+=9){const double y=-q.skirt+j*tile,deepT=d.of(24,58);if(y<80)continue;const double w=wideAt(y),z0=e>0?Z-deepT:-Z-2,z1=e>0?Z+2:-Z+deepT,edge=e>0?z0:z1;both(-w,w,y-5,y,z0,z1,Concrete);b.box(-w,w,y,y+.5,z0+1,z1-1,Grass);b.box(-w,w,y,y+.56,e>0?Z-9:-Z+4,e>0?Z-4:-Z+9,Street);b.box(-w,w,y,y+1.1,edge-.3,edge+.3,Granite);for(double x=-w+10;x<w;x+=24)b.put(Oval,{x,y+3.2,e>0?Z-10:-Z+10},{.18,.14,.18},civ::Lamp);for(double x=-w+10;x<w;x+=24)b.rod({x,y,e>0?Z-10:-Z+10},{x,y+3.1,e>0?Z-10:-Z+10},.05,Dark);}
                {std::vector<char> used(size_t(across*up),0);for(int n=0;n<26;++n){const int a=1+int(d.of(0,1.99)),c=1+int(d.of(0,3.99)),i0=int(d.of(0,across-a+.99)),j0=18+int(d.of(0,up-c-19+.99));if(j0+c>up-1)continue;bool ok=true;for(int i=i0;i<i0+a;++i)for(int j=j0;j<j0+c;++j)ok=ok&&!used[size_t(j*across+i)];if(!ok)continue;for(int i=i0;i<i0+a;++i)for(int j=j0;j<j0+c;++j)used[size_t(j*across+i)]=1;
                    const double out=d.of(34,130),y0=-q.skirt+j0*tile,y1=y0+c*tile,w=wideAt(y1),x0=(i0/double(across)*2-1)*w+1,x1=((i0+a)/double(across)*2-1)*w-1,z0=e>0?Z-out:-Z,z1=e>0?Z:-Z+out,edge=e>0?z0:z1;const int stone=d.odds(.35)?int(Clay):d.odds(.5)?int(Concrete):d.odds(.5)?int(Granite):int(Skin0);
                    b.box(x0,x1,y0,y1,e>0?z0+14:z0,e>0?z1:z1-14,stone);f.box(x0,x1,y0,y1,z0,z1,Dark);for(int i=i0;i<i0+a;++i)for(int j=j0;j<j0+c;++j)put(tileAt(k,e>0?3:4,i,j),{((i+.5)/across*2-1)*w,-q.skirt+(j+.5)*tile,edge},{e>0?-1.:1.,0,0},{0,0,double(-e)},2*w/across/tile*.994,unsigned(k*917+i*5+j*71+e+9));
                    for(double y=y0+16.8;y<y1;y+=16.8)for(double x:{x0,x1})b.box(x-.9,x+.9,y-.5,y+.5,z0+1,z1-1,Skin1);b.box(x0,x1,y1,y1+.5,z0,z1,Grass);b.box(x0,x1,y1,y1+1.4,edge-.3,edge+.3,Granite);b.box(x0,x1,y0-out*.22,y0,e>0?Z-out*.45:-Z,e>0?Z:-Z+out*.45,stone);
                    const auto& v=stock[size_t(d.of(0,cultures-.001))][0];if(out>44&&!v.empty())for(double x=x0+3;x<x1-20;){const Stock& h=v[size_t(d.of(0,double(v.size())-.001))];if(x+2*h.hx>x1-2)break;b.place(h.part,{x+h.hx,y1+.5,edge+e*(8+h.hz)},e>0?0.:M_PI,1,1,1,unsigned(d.of(1,1e9)));x+=2*h.hx+d.of(1,12);}}}
                for(int c=0;c<2;++c){const double x=(c?.42:-.55)*half+d.of(-40,40),z=e*(Z-52);for(int a:{-1,1})for(int g:{-1,1})b.rod({x+5*a,0,z+5*g},{x+5*a,q.wall,z+5*g},.7,Plate);for(double y=12;y<q.wall;y+=12)b.box(x-5.6,x+5.6,y,y+.7,z-5.6,z+5.6,Skin3);for(int n=0;n<7;++n){const double y=d.of(20,q.wall-20);b.box(x-4,x+4,y,y+5,z-4,z+4,Pane);b.box(x-4.2,x+4.2,y+5,y+5.5,z-4.2,z+4.2,Skin2);}}}
            if(frontPlan()==3){if(k==Fore0){const size_t had=landLamp[size_t(Front0)].size();makeHill(b,f);lampsBeyond(Front0,had);}}else{if(k==Front0||k==Front1)makeFront(b,f,k,along,put);if(k==Fore0||k==Fore1)makeGate(b,f,k,put);}
            // Roof: ribs and purlins; the glass itself is left out so far. Under the ribs hang the light tubes that make the day inside.
            const bool garden=k==Garden0||k==Garden1;const double rise=garden?900:620;const int N=garden?44:26;const auto arch=[&](int i,double lift){const double a=M_PI*i/N;return P{0,q.wall+20+lift+(rise+lift)*std::sin(a),-(Z+60)*std::cos(a)};};const double w=wideAt(q.wall+400);
            if(!gap&&k!=Keel&&k!=KeelEnd){std::vector<double> ribs{-w*.5,w*.5};if(garden)ribs={-w*.8,-w*.4,0,w*.4,w*.8};
                for(double x:ribs)for(int i=0;i<N;++i){if(k==Ribs&&skin::noise(i*.4+x,2,seed+9)>.62)continue;const P s_{x,0,0};b.rod(s_+arch(i,0),s_+arch(i+1,0),5.5,Skin1);b.rod(s_+arch(i,46),s_+arch(i+1,46),4,Skin1);b.rod(s_+arch(i,0),s_+arch(i+1,46),1.8,Plate);b.rod(s_+arch(i,46),s_+arch(i,0),2.2,Plate);}
                if(k!=Ribs)for(int i=1;i<N;++i)b.rod(arch(i,0)-P{w,0,0},arch(i,0)+P{w,0,0},garden?1.5:2.4,Plate);}
            if(bulk()&&!gap&&k!=Keel&&k!=KeelEnd){for(double x:{-w*.5,w*.5})for(int i=0;i<N;++i)f.rod(P{x,0,0}+arch(i,20),P{x,0,0}+arch(i+1,20),17,Skin1);if(k!=Ribs)for(int i=2;i<N;i+=3){f.rod(arch(i,8)-P{w,0,0},arch(i,8)+P{w,0,0},7,Skin1);b.rod(arch(i,8)-P{w,0,0},arch(i,8)+P{w,0,0},7,Skin1);}}
            // The joint to the next segment: a collar with expansion teeth.
            if(!gap&&!frame)for(int e:{-1,1})for(double z=-Z+30;z<Z;z+=60)b.box(e*wo-3.4,e*wo+3.4,-deep-5.5,-deep+2,z-24,z+24,int(z/60)%5?int(Skin3):int(Saffron));
            if(std::getenv("PERI_CIV_CABLE_TELL"))std::fprintf(stderr,"PERI_CIV_CABLE cost of segment %d: %zu bodies %.1f MB, %zu copies %.1f MB\n",k,b.all.size(),b.all.size()*sizeof(civ::Solid)/1e6,b.copies.size(),b.copies.size()*sizeof(civ::Copy)/1e6);
            keepLamps(k,b);part.push_back(kit.lib.f.add(b.take()));farPart.push_back(kit.lib.f.add(f.take()));
        }
        Build all,wide;civ::Dice d(seed*5+1);Run run(uint64_t(seed)*97+5);for(int i=0;i<segments;++i){int k=sortAt(i);if(k<0&&twelve())k=kindAt(i);else if(k<0&&lands())k=run.next();else if(k<0){k=int(d.of(0,q.kinds-.001));if(i&&k==kindOf.back())k=(k+1)%q.kinds;}kindOf.push_back(k);const Placed_ s_=chart(i);Copy c;c.part=part[size_t(k)];c.at=s_.at;c.u=s_.x;c.v=s_.y;c.w=s_.z;c.seed=unsigned(i*7717+3);all.copies.push_back(c);c.part=farPart[size_t(k)];wide.copies.push_back(c);}
        if(siteOn()&&bulk())makeYards(all,wide);
        root=kit.lib.f.add(all.take());farRoot=kit.lib.f.add(wide.take());if(!wheelstore::read(*this)){maps(part);if(bulk())for(int k:{int(GapFirst),int(GapLast),int(KeelEnd)})mapBulk(k);if(bulk())mapSides();prepareReturn();wheelstore::write(*this);}if(decks_())mapDeck();
        // Parts of the house library that nothing in the ring uses. PERI_CIV_UNUSED=1 gives their memory back; without it they are only counted.
        {auto& all_=kit.lib.f.part;std::vector<char> used(all_.size(),0);std::vector<int> todo{root,farRoot};for(const auto& q_:deckPiece)todo.push_back(q_.part);for(const auto& q_:workPiece)todo.push_back(q_.part);for(int k_:kit.lib.f.light)if(k_>=0)todo.push_back(k_);while(!todo.empty()){const int k=todo.back();todo.pop_back();if(used[size_t(k)])continue;used[size_t(k)]=1;for(const Copy& c:all_[size_t(k)].copy)if(!used[size_t(c.part)])todo.push_back(c.part);}
            const char* ask=std::getenv("PERI_CIV_UNUSED");const bool give=ask&&std::atoi(ask)>0;double idle=0,whole=0;size_t many=0;for(size_t k=0;k<all_.size();++k){Part& q=all_[k];const double b=double(q.solid.capacity()*sizeof(Solid)+q.copy.capacity()*sizeof(Copy)+q.node.capacity()*sizeof(Part::Node)+q.order.capacity()*sizeof(int)+q.bed.capacity()*sizeof(Bed));whole+=b;if(used[k]||b==0)continue;++many;idle+=b;
                if(give){std::vector<Solid>().swap(q.solid);std::vector<Copy>().swap(q.copy);std::vector<Part::Node>().swap(q.node);std::vector<int>().swap(q.order);std::vector<Bed>().swap(q.bed);}}
            if(give)malloc_trim(0);      // else the allocator keeps what was given back
            std::fprintf(stderr,"PERI_CIV_CABLE unused: %zu of %zu stored parts are used by nothing in the ring, %.1f of %.1f MB, %s\n",many,all_.size(),idle/1e6,whole/1e6,give?"given back":"kept");}
        std::fprintf(stderr,"PERI_CIV_CABLE wheel: %d segments of %d kinds, made in %.1f s\n",segments,int(sorts),std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count());
    }
    // ---- where a segment stands; heights here are counted from the wheel's own middle, y along the trunk
    struct Placed_ {P at,x,y,z;};
    Placed_ chart(int i)const{const double a=2*M_PI*(i+.5)/segments,c=std::cos(a),s=std::sin(a);return {{rec.R*c,0,rec.R*s},{s,0,-c},{-c,0,-s},{0,1,0}};}
    int segmentAt(double x,double z)const{double a=std::atan2(z,x)/(2*M_PI);a-=std::floor(a);return std::min(segments-1,int(a*segments));}
    // Worked fields, hedges, carts, the banks of ponds: PERI_CIV_CABLE_FIELD=1.
    static bool tilled(){static const bool q=[]{const char* e=std::getenv("PERI_CIV_CABLE_FIELD");return e&&*e=='1';}();return q;}
    // ---- surfaces
    static bool blades(){static const bool q=[]{const char* e=std::getenv("PERI_CIV_CABLE_BLADES");return e&&*e=='1';}();return q;}      // single blades near by, their mean far away
    static bool finest(){static const bool q=[]{const char* e=std::getenv("PERI_CIV_CABLE_GROUND");return e&&*e=='1';}();return q;}
    // The close scales of the ground: shared function, mean 1, so that the picture from afar stays as it is. px is the pixel stretched over the ground.
    civ::Surface skin(const civ::Found& h,double px)const{
        using namespace civ;Surface s=skinFar(h,px);if(!finest())return s;const bool blade_=blades()&&(h.mat==Grass||h.mat==Mead)&&h.ld.size()>.5&&px*std::max(.15,std::abs(h.ln.unit().dot(h.ld.unit())))<.24;if(px>=.06&&!blade_)return s;using peri_fine::Kind;Kind kind;
        const P n=h.ln.unit();
        switch(h.mat){case Grass:case Mead:kind=Kind::Grass;break;case Crop:case Straw:case Soil:case Heap:case Trod:if(s.rough<.5)return s;kind=Kind::Soil;break;
            case Slope:kind=h.size>.75?Kind::Stone:h.size>.1?Kind::Soil:n.y>.70?Kind::Grass:Kind::Stone;break;default:return s;}
        const int up=std::abs(n.y)>.7||h.mat==Slope&&std::abs(n.y)>.5?1:std::abs(n.x)>.7?0:2;if(kind==Kind::Grass&&up!=1)kind=Kind::Soil;const P A=up==0?P{0,0,1}:P{1,0,0},B=up==1?P{0,0,1}:P{0,1,0};
        const double a=h.local.dot(A),b=h.local.dot(B);const P m=s.normal.size()>.5?s.normal.unit():n;double da,db;
        // Two pieces of land run into the same colour at their common edge, in clumps, 10 to 30 cm wide.
        if(h.what&&up==1&&h.mat!=Trod&&h.mat!=Slope){const Solid& q=*h.what;if(std::min(q.h.x,q.h.z)>1){const P at=h.local-q.c;const bool turned=q.u.size()>.5&&q.w.size()>.5;const double x=turned?at.dot(q.u):at.x,z=turned?at.dot(q.w):at.z,in=std::min(q.h.x-std::abs(x),q.h.z-std::abs(z));
            if(in<1){const double w=(1-peri_fine::border(in,a,b,px,7))*peri_fine::keep(.08,px);s.colour=s.colour*(1-w)+P{.130,.145,.055}*w;}}}
        const P d=h.ld.size()>.5?h.ld.unit():n*-1.;const double sn=std::abs(n.dot(d));
        if(kind==Kind::Grass&&blade_){peri_fine::Meadow g;g.straw=.42*std::clamp((s.colour.x/std::max(1e-4,s.colour.y)-.68)/.38,0.,1.);g.height=h.mat==Mead?.32:.15;const peri_fine::Seen f=peri_fine::meadow(g,a,b,d.dot(A),d.dot(B),-sn,px*std::max(.15,sn),7);s.colour={s.colour.x*f.tone*f.tint[0],s.colour.y*f.tone*f.tint[1],s.colour.z*f.tone*f.tint[2]};da=f.da;db=f.db;}
        else if(kind==Kind::Grass){const peri_fine::Plant meadow=peri_fine::Plant::local(true,.70*std::clamp((s.colour.x/std::max(1e-4,s.colour.y)-.68)/.38,0.,1.),1);const peri_fine::Seen f=peri_fine::sward(meadow,a,b,d.dot(A),d.dot(B),-sn,px*std::max(.15,sn),7);s.colour={s.colour.x*f.tone*f.tint[0],s.colour.y*f.tone*f.tint[1],s.colour.z*f.tone*f.tint[2]};da=f.da;db=f.db;}
        else{const peri_fine::Fine f=peri_fine::ground(kind,a,b,px,7);s.colour=s.colour*f.tone;da=f.da;db=f.db;}
        s.normal=(m-(A-n*n.dot(A))*da-(B-n*n.dot(B))*db).unit();return s;}
    civ::Surface skinFar(const civ::Found& h,double px)const{
        using namespace civ;if(h.mat==Slope)return slopeSkin(h,px);const P n=h.ln.unit();const Solid& q=*h.what;Surface s;s.flat=s.normal=n;const auto g=[&](double size,int o){const P a=std::abs(n.y)>.7?P{h.local.x,h.local.z,0}:std::abs(n.x)>.7?P{h.local.z,h.local.y,0}:P{h.local.x,h.local.y,0};return civ::skin::grain(a.x,a.y,size,o,px,h.key%977);};
        const double tone=1+.22*(civ::skin::rnd(int(h.key%100003),h.id,3)-.5);
        switch(h.mat){
        case Water:s.colour={.018,.040,.042};s.rough=.06;return s;
        case Grass:{const double dry=std::clamp(.5+2.6*g(140,3),0.,1.),herb=std::clamp(.5+3*g(23,3),0.,1.),fine=1+.7*g(3,4)+.6*g(.35,3);s.colour=(P{.085,.125,.040}*(1-dry)+P{.175,.165,.070}*dry)*(.80+.40*herb)*fine;const double bloom=std::clamp(6*g(9,3)-1.2,0.,1.)*herb;s.colour=s.colour*(1-.35*bloom)+P{.30,.25,.12}*(.35*bloom);s.rough=.95;return s;}
        case Foam:{const double run=civ::skin::grain(h.local.z*1.,h.local.y*.035,1.1,4,px,7),wide=civ::skin::grain(h.local.z,h.local.y*.05,6,3,px,8);const double q=std::clamp(.62+1.5*run+1.1*wide,.12,1.);s.colour=P{.80,.81,.80}*q+P{.10,.12,.12}*(1-q);s.rough=.6;return s;}
        case Crop:case Straw:case Soil:case Mead:if(tilled()){                                // FIELDS: rows with height, wheel tracks, a headland where the plough turns; every field its own crop and age. All of it fades to its own mean before it is finer than a pixel.
            const P at=h.local-q.c;const bool top=std::abs(n.y)>.7;const bool turned=q.u.size()>.5&&q.w.size()>.5;double x=turned?at.dot(q.u):at.x,z=turned?at.dot(q.w):at.z;const double hx=q.h.x,hz=q.h.z;const int id=int(std::floor(q.c.x*3))*31+int(std::floor(q.c.z*3));
            const double a=civ::skin::rnd(id,1,51),b_=civ::skin::rnd(id,2,51),young=civ::skin::rnd(id,3,51);
            // The edge is no ruler line: grass creeps in by one to five metres, and it is worn at the corners.
            const double inwards=std::min(hx-std::abs(x),hz-std::abs(z)),creep=hz>8&&h.mat!=Mead?std::clamp((1.6+5*g(11,3)+2.2*g(2.4,3)-inwards)/std::max(.35,px)+.5,0.,1.):0.;
            const auto turf=[&]{const double dry=std::clamp(.5+2.6*g(140,3),0.,1.);return (P{.085,.125,.040}*(1-dry)+P{.175,.165,.070}*dry)*(1+.7*g(3,4)+.6*g(.35,3));};
            if(h.mat==Mead){const double swath=2.6+1.2*a,m=std::cos(2*M_PI*z/swath)*civ::skin::keep(swath*.5,px),mown=b_<.35?1.:0.,tuft=std::clamp(.5+3*g(4,3),0.,1.);P c=P{.095,.130,.042}*(1-a)+(b_<.6?P{.150,.165,.062}:P{.175,.155,.075})*a;c=c*((1+.12*m*mown)*(1+.40*g(38,3)+.30*g(7,3)+.55*g(.4,3)));if(young>.6)c=c*(1-.25*tuft)+P{.055,.085,.030}*(.25*tuft);s.colour=c;s.rough=.95;return s;}
            const bool head=hx-std::abs(x)<4.5&&hz>8;if(head)std::swap(x,z);
            const double pitch=h.mat==Crop?1.25+.7*a:h.mat==Straw?.34+.1*a:.85+.3*a,bend=.35*std::sin(x/31+a*6)+.12*std::sin(x/9.+b_*6),v=(z+bend)/pitch,near=civ::skin::keep(pitch*.5,px),wave=std::cos(2*M_PI*v),row=std::floor(v+.5);
            static const P leaf[5]={{.085,.155,.040},{.135,.180,.050},{.060,.115,.050},{.170,.190,.060},{.115,.105,.075}};const P earth=P{.150,.105,.070}*(.8+.45*b_);
            const double patch=1+.38*g(26,3)+.30*g(5,3),fine=1+.55*g(.45,3),gapAt=std::clamp(.5+2.2*civ::skin::rnd(int(std::floor(x/(.55+.4*b_))),int(row),53),0.,1.);
            double cover=0;P plant=earth;if(h.mat==Crop){plant=leaf[int(a*4.99)];const double mean=.42+.38*young,c=std::clamp(mean+(.62*wave)*(1-.55*young),0.,1.);cover=mean+(c*(.72+.28*gapAt)-mean)*near;}else if(h.mat==Straw){plant=(P{.285,.225,.110}*(1-young)+P{.235,.215,.095}*young)*(.80+.40*a);const double mean=.72;cover=mean+(std::clamp(mean+.30*wave,0.,1.)-mean)*near;}
            P c=(earth*(1-cover)+plant*cover)*(patch*fine);if(h.mat==Soil)c=c*(1+.20*wave*near);
            const double lane=std::abs(std::remainder(z+bend+a*9,18.)),track=std::clamp((.34-std::abs(lane-.95))/std::max(.10,px)+.5,0.,1.)*civ::skin::keep(.5,px);if(!head)c=c*(1-track)+earth*(.72*track);
            if(top&&near>0){const P across=turned?(head?q.u:q.w):(head?P{1,0,0}:P{0,0,1});const double tall=h.mat==Crop?.30:h.mat==Straw?.05:.16,slope=tall*2*M_PI/pitch*.5*std::sin(2*M_PI*v)*near*(1-track);s.normal=(n+across*std::clamp(slope,-.75,.75)).unit();}
            if(creep>0){c=c*(1-creep)+turf()*creep;if(s.normal.size()>.5&&top)s.normal=(s.normal*(1-creep)+n*creep).unit();}s.colour=c;s.rough=.95;return s;}
            if(h.mat==Mead){s.colour=P{.11,.14,.05};s.rough=.95;return s;}if(h.mat==Crop){s.colour=P{.13,.165,.05}*(1+.5*g(8,3)+.6*g(.5,3));}else if(h.mat==Straw)s.colour=P{.34,.27,.12}*(1+.4*g(8,3)+.5*g(.5,3));else s.colour=P{.15,.105,.07}*(1+.5*g(6,3)+.6*g(.6,3));s.rough=.95;return s;
        case Trod:{                                                                  // a building yard: packed earth and spread gravel, wheel ruts, places that stay damp. One drawing over the whole yard, no seams between its slabs.
            const double x=h.local.x,z=h.local.z;const auto k=[&](double size,int o,unsigned u){return civ::skin::grain(x,z,size,o,px,u);};const auto soft=[&](double d,double w){return std::clamp(d/std::max(w,px)+.5,0.,1.);};const double near=civ::skin::keep(.5,px),fray=2.2*k(3,3,49);
            const double gravel=std::clamp(.5+9*(k(24,3,41)+.4*k(3,3,40)),0.,1.);P c=(P{.150,.115,.082}*(1-gravel)+P{.250,.232,.200}*gravel)*(1+.40*k(5,3,44)+.55*k(.5,4,45)+.45*k(.12,2,46));double rough=.95;
            // Hard standing: poured in fields of 24 by 16 m, slabs of 4 m with joints; broken edges, oil where machines stood.
            {const double bx=std::floor(x/24),bz=std::floor(z/16);const int i=int(bx),j=int(bz);const auto poured=[&](int a,int b){return civ::skin::rnd(a,b,613)<.22+.30*(civ::skin::rnd(a>>2,b>>1,617)>.5);};if(poured(i,j)){const double u=x-bx*24,v=z-bz*16;double in=99;if(!poured(i-1,j))in=std::min(in,u);if(!poured(i+1,j))in=std::min(in,24-u);if(!poured(i,j-1))in=std::min(in,v);if(!poured(i,j+1))in=std::min(in,16-v);
                const double on=soft(in-.35+.5*fray,.05)*civ::skin::keep(8,px)+(1-civ::skin::keep(8,px));const int si=int(std::floor(x/4)),sj=int(std::floor(z/4));const double fu=std::abs(std::remainder(x,4.)),fv=std::abs(std::remainder(z,4.)),joint=std::clamp(1-std::min(fu,fv)/std::max(.035,px*.6),0.,1.)*civ::skin::keep(.18,px),slab=(civ::skin::rnd(si,sj,619)-.5)*civ::skin::keep(2,px),oil=std::clamp(7*(k(.9,3,54)-.20),0.,1.)*std::clamp(4*(k(19,2,55)-.10),0.,1.);
                P q=P{.275,.268,.250}*(1+.34*slab+.40*k(6,3,52)+.30*k(.3,3,53));q=q*(1-.55*joint)*(1-.38*oil);c=c*(1-on)+q*on;rough=rough*(1-on)+(.85-.35*oil)*on;}}
            double rut=0,berm=0;for(int e=0;e<4;++e){const double w=e==0?std::remainder(x*.94+z*.34+5*std::sin(z/47.),97.):e==1?std::remainder(z+7*std::sin(x/83.)+3*std::sin(x/29.),43.):e==2?std::remainder(x*.71-z*.70+9*std::sin((x+z)/61.),139.):std::remainder(z*.98+x*.2+4*std::sin(x/37.)+11,71.);const double off=std::abs(std::abs(w)-.95),used=std::clamp(.8+5*k(31,2,unsigned(47+e)),0.,1.);rut=std::max(rut,std::clamp((.30-off)/std::max(.08,px)+.5,0.,1.)*used);berm=std::max(berm,std::clamp((.16-std::abs(off-.46))/std::max(.08,px)+.5,0.,1.)*used);}
            rut*=near;berm*=near;c=c*(1-.42*rut)*(1+.22*berm);
            // Rain stands where it is lowest, deepest in the ruts: a dark wet edge, then open water.
            const double low=k(9,3,43)+.45*k(1.7,3,42)+.11*rut-.05*berm,wet=std::clamp((low-.17)/.10,0.,1.),pool=std::clamp((low-.36)/std::max(.012,.02*px)+.5,0.,1.)*civ::skin::keep(1.5,px);c=c*(1-.22*wet);c=c*(1-pool)+P{.075,.068,.058}*pool;rough=(rough-.35*wet)*(1-pool)+.05*pool;
            s.colour=c;s.rough=rough;return s;}
        case Heap:{const double damp=std::clamp(.5+2.4*g(41,3),0.,1.),clod=1+.45*g(4.5,4)+.55*g(.5,4)+.35*g(.11,2);const double way=std::abs(std::remainder(h.local.z+6*std::sin(h.local.x/53.)+2.4*std::sin(h.local.x/17.),9.6)),run=std::abs(n.y)>.97?std::clamp((.9-std::abs(way-1.6))/std::max(.3,px)+.5,0.,1.)*civ::skin::keep(1.4,px)*std::clamp(.5+3*g(60,2),0.,1.):0;s.colour=(P{.175,.122,.080}*(1-damp)+P{.105,.074,.052}*damp)*(clod*(1-.22*run));s.rough=.95;return s;}      // brought soil: tipped, spread and rolled, no rows yet
        case Foliage:{const double a_=civ::skin::rnd(int(h.owner%100003),5,771),b_=civ::skin::rnd(int(h.owner%100003),6,773);const P m_=a_<.5?P{.056,.098,.030}*(1-2*a_)+P{.082,.122,.034}*(2*a_):P{.082,.122,.034}*(2-2*a_)+P{.132,.148,.040}*(2*a_-1);s.colour=m_*((.85+.3*b_)*(tone+.9*g(.9,4)));s.rough=.62;return s;}
        case Leafy:s.colour=P{.085,.13,.035}*(tone+1.6*g(.9,4));s.rough=.8;return s;
        case Daylight:s.colour={.7,.7,.7};return s;
        case Trunk:s.colour=P{.15,.11,.075}*(1+.8*g(.3,3));return s;
        case Street:{                                                               // slabs in courses across the way, every one with its own tone; a gutter course near the edges; joints that fade before they are finer than a pixel
            const P at=h.local-q.c;const bool flat=std::abs(n.y)>.7;const double x=flat&&q.u.size()>.5?at.dot(q.u):at.x,z=flat&&q.w.size()>.5?at.dot(q.w):at.z,edge=flat?q.h.z-std::abs(z):9;const bool rim=edge<.55&&q.h.z<9;
            const double L=rim?.62:.94,B=rim?.55:.58,row=std::floor(z/B),off=.5*L*(std::abs(int(row))&1)+.23*L*civ::skin::rnd(int(row),3,7),col=std::floor((x+off)/L),fx=(x+off)/L-col,fz=z/B-row;const double near1=civ::skin::keep(.5,px),near2=civ::skin::keep(.03,px);
            const double tone=.80+.40*civ::skin::rnd(int(col),int(row),11),warm=civ::skin::rnd(int(col),int(row),12);P c=P{.27,.25,.22}*(1-near1+near1*tone);c=c*(1-.20*near1*(warm>.8))+P{.05,.035,.02}*(near1*(warm<.15));if(rim)c=c*(1-.25*near1);
            const double joint=std::min(std::min(fx,1-fx)*L,std::min(fz,1-fz)*B),dark=std::clamp(1-joint/std::max(.012,px*.6),0.,1.)*std::max(near2,.35*civ::skin::keep(.2,px));c=c*(1-.62*dark)+P{.02,.028,.010}*dark;
            s.colour=c*(1+.42*g(7,4)+.30*g(.3,3));s.rough=.85;return s;}
        case Black:s.colour={.028,.029,.032};s.rough=.75;return s;
        case Solar:{const double c=.35+.65*civ::skin::keep(1.3,px);s.colour=P{.020,.028,.065}*(1+c*g(1.3,1));s.rough=.18;return s;}
        case Skin0:case Skin1:case Skin2:case Skin3:{static const P paint[4]={{.50,.49,.46},{.33,.34,.35},{.45,.30,.13},{.16,.17,.18}};s.colour=paint[h.mat-Skin0]*(tone*(1+.45*g(9,4)+.35*g(.7,4)));s.rough=.52+.2*g(2,3);s.metal=.15;return s;}}
        if(q.mat==Bronze||q.mat==Dark||q.mat==Plate||q.mat==Copper||q.mat==Rust)s=metal::surface(q,h.local,n,px,h.key,space,{metal::Auto,{-1,0,0},.3,.2,0});else if(q.mat==Timber&&std::min({q.h.x,q.h.y,q.h.z})<.5)s=wood::surface(q,h.local,n,px,h.key,air,{.2,.5,0});
        else s=wall::surface(h.mat,h.local,n,px,h.key,air);
        if(!(s.normal.size()>.5))s.normal=n;s.colour={std::clamp(s.colour.x,.01,.9),std::clamp(s.colour.y,.01,.9),std::clamp(s.colour.z,.01,.9)};return s;
    }
    // NIGHT, near and far from the same lamps. A pane's own light in a stored picture is what the very same rooms give close up: most are dark. Every lamp of a segment that doesn't stand on the level land
    // (hill, gate, bridges, houses) is kept in a grid and lights what is round it. PERI_CIV_CABLE_NIGHT=0: as before.
    static bool nights(){static const bool q=[]{const char* e=std::getenv("PERI_CIV_CABLE_NIGHT");return !(e&&*e=='0');}();return q;}
    static constexpr double ownScale=8;                                    // a stored picture holds an eighth of the light, so that a lamp of 31 still fits
    // On the outer wall whole districts are awake while others sleep: 2 to 4 km long, one belt high. The mean stays about 1. Near and far ask the same.
    // Inside a district every house (18 to 50 m of front, a third of a tile high) has its own share of lit rooms, and one storey row in ten is an avenue that runs lit for kilometres. What is finer than a pixel is its mean, 1.
    double houses(double along,double row,double px)const{      // along: metres round the wheel; row: in tiles
        using civ::skin::rnd;const int part=int(std::floor(row*3));const double front=18+32*rnd(part,3,seed+981),x=along/front+97*rnd(part,5,seed+982);const int id=int(std::floor(x));const double u=rnd(id,part,seed+977),own=u<.35?.15:u<.80?.95:2.6,k=civ::skin::keep(front*.5,px);
        const double run=2600+5200*rnd(part,7,seed+983);const int stretch=int(std::floor(along/run+31*rnd(part,9,seed+984)));const double street=rnd(stretch,part,seed+985)<.10?2.8:.8,m=civ::skin::keep(tile/6,px);return (1+(own-1)*k)*(1+(street-1)*m);}
    double awake(P p,double px)const{if(!calm())return 1;const double r=std::hypot(p.x,p.z),Y=std::abs(p.y);if(r<rec.R+20&&Y<rec.wide/2+20)return 1;using civ::skin::rnd;using civ::skin::noise;const bool rim=Y>rec.wide/2;const double a=(std::atan2(p.z,p.x)+2*M_PI)*rec.R,row=rim?1000+(rec.R+rec.skirt-r)/tile:(p.y+rec.wide/2)/(rec.wide/std::max(1,landZ));
        // Districts of some 3 km, one dimmer, one brighter, without an edge. In them every belt one tile high has stretches of its own, 1 to 4 km long. Taken on the circle itself, so that it closes round the wheel.
        const double hill=rim?r:p.y,part=2*noise(p.x/3100.+hill/1700.,p.z/3100.-hill/1300.,seed+511)-1;const int belt=int(std::floor(row));const double run=1000+3000*rnd(belt,11,seed+987),own=2*noise(p.x/run+rnd(belt,13,seed+988)*97,p.z/run+rnd(belt,15,seed+989)*89,seed+513)-1,k=civ::skin::keep(tile*.5,px);
        return (1+.75*part)*(1+.95*own*k)*houses(a,row,px);}
    // LAMPLIGHT ON THE OUTER WALL: what the lamps standing on a tile throw on that tile, from its stored picture; one rule for near and far.
    double hullLight(P p,P n,double px)const{
        if(!nights()||!calm())return 0;const int i=segmentAt(p.x,p.z);const Placed_ c=chart(i);const P l{(p-c.at).dot(c.x),(p-c.at).dot(c.y),p.y},m{n.dot(c.x),n.dot(c.y),n.y};const int k=kindOf[size_t(i)];const double Z=rec.wide/2;if(empty(k))return 0;const bool rim=std::abs(l.z)>Z+60;if(!rim&&l.y>-rec.deep+70)return 0;
        const double w=(rec.R-l.y)*std::tan(M_PI/segments),X=(l.x/w+1)*.5*across,step=rec.wide/landZ;const int a=std::clamp(int(X),0,across-1);int face,j;double x,z,facing;P at;
        if(rim){const int row=int(std::floor((l.y+rec.skirt)/tile));j=std::clamp(row,0,int((rec.wall+rec.skirt)/tile)-1);face=l.z>0?1:2;x=(face==1?1:-1)*(X-a-.5);z=-((l.y+rec.skirt)/tile-row-.5);at={((a+.5)/across*2-1)*(rec.R-(-rec.skirt+(j+.5)*tile))*std::tan(M_PI/segments),-rec.skirt+(j+.5)*tile,(l.z>0?1:-1)*(Z+rec.rim)};facing=m.z*(l.z>0?1:-1);}
        else{const double J=(l.z+Z)/step;j=std::clamp(int(J),0,landZ-1);face=0;x=X-a-.5;z=-(J-j-.5);const double y=-deepOf(k,rec.deep);at={((a+.5)/across*2-1)*(rec.R-std::round(y))*std::tan(M_PI/segments),std::round(y),-Z+(j+.5)*step};facing=-m.y;}
        const int q=tileAt(k,face,a,j);const Map& map=hullMap[size_t(q)];if(map.level.empty())return 0;if(turned(q,at))x=-x,z=-z;return 4*map.look(x+.5,z+.5,px/(tile/64))[0]*awake(p,px)*(.45+.55*std::max(0.,facing));}
    static double lampFlux(){return street_()?2*157*6.65*6.65*1.055:nights()?24000:4000;}
    static const civ::Rooms& chambers(){static const civ::Rooms r;return r;}
    // Homes, workshops and shops: every one of them has a room behind its glass, not only the homes.
    static bool glassy(int m){return m==civ::Pane||m==civ::Workpane||m==civ::Shopfront;}
    static double paneLight(const civ::Found& h,double px){const auto r=chambers().look(h,px,19.5);if(!r.glass)return 0;return (.2126*r.glow.x+.7152*r.glow.y+.0722*r.glow.z)*(M_PI/250*.85)/(4*.774);}
    static constexpr double lampCell=16,lampReach=30;static constexpr int lampX=52,lampZ=600;
    struct Glow_ {float x,y,z;bool street;float lm=12000,reach=30,soft=1.2f;bool hood=false;};
    // PERI_CIV_CABLE_STREET=1: lamps as strong as their height asks for: a lantern on a path 157 lm per square metre of (height-.35), a hooded lamp at each house door 400, at steps 800. A lamp reaches as far as its strength carries.
    static bool street_(){static const bool q=[]{const char* e=std::getenv("PERI_CIV_CABLE_STREET");return e&&*e=='1';}();return q;}
    static double lanternLm(double x,double z){return 157*4.15*4.15*(.75+.4*civ::skin::rnd(int(x*2),int(z*2),4711));}
    // Any other lamp gives what its glowing body sends out: every lamp glows with 2,470 cd per square metre, so lumens are pi times that times its surface.
    static double bodyLm(const civ::Solid& s){const double a=std::abs(s.h.x),b=std::abs(s.h.y),c=std::abs(s.h.z);return std::clamp(3.14159265*2470*12.566*(a*b+b*c+c*a)/3,80.,12000.);}
    static float carries(double lm){return float(std::clamp(.42*std::sqrt(lm),8.,30.));}
    std::vector<std::vector<std::array<double,4>>> landDoor;int doorPart=-1,stepPart=-1;struct Lamps_ {std::vector<Glow_> at;std::vector<int> from,who;};std::vector<Lamps_> lampGrid;std::vector<std::vector<std::array<double,3>>> landHome;
    void sortLamps(Lamps_& g)const{
        g.from.clear();g.who.clear();
        std::vector<std::vector<int>> in(size_t(lampX*lampZ));for(int n=0;n<int(g.at.size());++n){const auto& a=g.at[size_t(n)];const double far_=a.reach;const int i0=std::clamp(int((a.x+half-far_)/lampCell),0,lampX-1),i1=std::clamp(int((a.x+half+far_)/lampCell),0,lampX-1),j0=std::clamp(int((a.z+rec.wide/2-far_)/lampCell),0,lampZ-1),j1=std::clamp(int((a.z+rec.wide/2+far_)/lampCell),0,lampZ-1);for(int j=j0;j<=j1;++j)for(int i=i0;i<=i1;++i)in[size_t(j*lampX+i)].push_back(n);}
        g.from.push_back(0);if(street_())for(auto& v:in)std::stable_sort(v.begin(),v.end(),[&](int a,int b){return g.at[size_t(a)].y<g.at[size_t(b)].y;});for(const auto& v:in){g.who.insert(g.who.end(),v.begin(),v.end());g.from.push_back(int(g.who.size()));}
    }
    // Where more than 24 lamps reach one cell, small house lamps close together become one soft source with their whole light: the same sum, and the same source for every cell.
    // Cells divide the ground only; walls and hills carry lamps storey over storey. A point asks the lamps up to 30 m above and below it, so what counts is how many stand within 60 m of height.
    static constexpr float lampTall=30;
    template<class F> size_t crowds(const Lamps_& g,size_t n,F&& mark)const{size_t most=0;int a=g.from[n];for(int w=g.from[n];w<g.from[n+1];++w){while(g.at[size_t(g.who[size_t(w)])].y-g.at[size_t(g.who[size_t(a)])].y>2*lampTall)++a;const size_t q=size_t(w-a+1);most=std::max(most,q);if(q>24)for(int e=a;e<=w;++e)mark(size_t(g.who[size_t(e)]));}return most;}
    void joinLamps(Lamps_& g)const{
        // First each of them keeps its own glow within nine metres, and one broad source for every 26 m carries their light further out.
        {std::vector<char> crowd(g.at.size(),0);for(size_t n=0;n+1<g.from.size();++n)crowds(g,n,[&](size_t e){if(!g.at[e].street&&g.at[e].reach>12)crowd[e]=1;});
        std::map<std::array<int,3>,std::array<double,5>> sum;for(size_t n=0;n<g.at.size();++n)if(crowd[n]){Glow_& a=g.at[n];auto& s=sum[{int(std::floor(a.x/26)),int(std::floor(a.y/26)),int(std::floor(a.z/26))}];s[0]+=a.lm;s[1]+=double(a.lm)*a.x;s[2]+=double(a.lm)*a.y;s[3]+=double(a.lm)*a.z;a.reach=9;}
        for(const auto& [key,s]:sum){Glow_ o{};o.x=float(s[1]/s[0]);o.y=float(s[2]/s[0]);o.z=float(s[3]/s[0]);o.street=false;o.lm=float(s[0]);o.reach=30;o.soft=45;g.at.push_back(o);}if(!sum.empty())sortLamps(g);}
        for(double d:{4.,6.,9.,13.,19.,27.,36.}){std::vector<char> crowd(g.at.size(),0);bool any=false;for(size_t n=0;n+1<g.from.size();++n)crowds(g,n,[&](size_t e){if(!g.at[e].street){crowd[e]=1;any=true;}});if(!any)return;
        std::map<std::array<int,4>,std::vector<Glow_>> near_;std::vector<Glow_> out;for(size_t n=0;n<g.at.size();++n){const Glow_& a=g.at[n];if(crowd[n])near_[{int(std::floor(a.x/d)),int(std::floor(a.y/d)),int(std::floor(a.z/d)),a.soft>=40?1:0}].push_back(a);else out.push_back(a);}
        for(const auto& [key,v]:near_){if(v.size()==1){out.push_back(v[0]);continue;}double lm=0,x=0,y=0,z=0,s=0;for(const auto& a:v){lm+=a.lm;x+=double(a.lm)*a.x;y+=double(a.lm)*a.y;z+=double(a.lm)*a.z;}x/=lm;y/=lm;z/=lm;for(const auto& a:v)s+=a.lm*(a.soft+(a.x-x)*(a.x-x)+(a.y-y)*(a.y-y)+(a.z-z)*(a.z-z));Glow_ o=v[0];o.x=float(x);o.y=float(y);o.z=float(z);o.lm=float(lm);for(const auto& a:v)o.reach=std::max(o.reach,a.reach);o.soft=float(s/lm);out.push_back(o);}
        g.at.swap(out);sortLamps(g);}}
    void lampsBeyond(int k,size_t from){if(!nights()||lampGrid.size()<=size_t(k)||landLamp.size()<=size_t(k))return;Lamps_& g=lampGrid[size_t(k)];for(size_t n=from;n<landLamp[size_t(k)].size();++n){const auto& p=landLamp[size_t(k)][n];if(std::abs(p[0])<=half+20)g.at.push_back({float(p[0]),float(p[1]),float(p[2]),true});if(street_()){g.at.back().lm=float(p[3]>0?p[3]:lanternLm(p[0],p[2]));g.at.back().hood=p[3]>0;g.at.back().reach=p[3]>0?24:carries(g.at.back().lm);}}sortLamps(g);}
    void keepLamps(int k,const civ::Build& b){
        if(!nights())return;if(lampGrid.size()<size_t(sorts))lampGrid.resize(size_t(sorts));if(shore.size()<size_t(sorts))shore.resize(size_t(sorts));shore[size_t(k)].clear();for(const auto& s:landLamp[size_t(k)])if(s[1]<30&&std::abs(s[2]-riverZ)<riverW+260)shore[size_t(k)].push_back({s[0],s[1],s[2]});Lamps_& g=lampGrid[size_t(k)];const auto known=[&](P p){for(const auto& s:landLamp[size_t(k)])if(std::abs(s[0]-p.x)<.05&&std::abs(s[2]-p.z)<.05&&std::abs(s[1]-p.y)<.3)return true;return false;};
        const auto add=[&](P p,bool street_=false,double lm_=0){if(p.y<-1||p.y>rec.wall||std::abs(p.x)>half+20||std::abs(p.z)>rec.wide/2)return;g.at.push_back({float(p.x),float(p.y),float(p.z),street_});if(Wheel::street_()&&(street_||lm_>0)){g.at.back().lm=float(lm_>0?lm_:lanternLm(p.x,p.z));g.at.back().reach=carries(g.at.back().lm);}};for(const auto& s:landLamp[size_t(k)]){const size_t had=g.at.size();add({s[0],s[1],s[2]},true,s[3]);if(street_()&&s[3]>0&&g.at.size()>had){g.at.back().hood=true;g.at.back().reach=24;}}
        for(const civ::Solid& s:b.all)if(s.mat==civ::Lamp&&s.c.y<1500&&!known(s.c))add(s.c);
        for(const civ::Copy& c:b.copies){const auto& q=kit.lib.f.part[size_t(c.part)];if(c.at.y<-1||q.solid.size()>60000)continue;int n=0;for(const civ::Solid& s:q.solid)if(s.mat==civ::Lamp&&n<6){add(c.at+c.u*(s.c.x*c.sx)+c.v*(s.c.y*c.sy)+c.w*(s.c.z*c.sz),false,c.part==doorPart?400*(.75+.5*civ::skin::rnd(int(c.at.x*5),int(c.at.z*5),4713)):c.part==stepPart?800:0);++n;}}
        sortLamps(g);if(street_())joinLamps(g);if(street_()){size_t most=0,over=0,full=0;for(size_t n=0;n+1<g.from.size();++n){const size_t q=crowds(g,n,[](size_t){});most=std::max(most,q);over+=q>24;full+=q>0;}std::fprintf(stderr,"PERI_CIV_CABLE street lamps of segment %d: most in one 16 m cell %zu, cells over 24: %zu of %zu lit\n",k,most,over,full);}
        std::fprintf(stderr,"PERI_CIV_CABLE lamps of segment %d: %zu besides the street lamps, %.1f MB\n",k,g.at.size(),(g.who.size()*4+g.from.size()*4+g.at.size()*12)/1e6);
    }
    // THE RIVER'S MIRROR. Lamps near the bank, each as the mean of all mirror rays (water-lamp.hpp), so without grain. Whether a house hides one is asked from fixed points in the water and kept, four round a pixel blended.
    std::vector<std::vector<std::array<double,3>>> shore;std::vector<double> riverBow;
    // The river's course along a segment, a from 0 to 2 pi: straight at both ends, so that any two segments meet without a step in the quay. Second: its slope.
    static double course(double a){return .5*std::sin(a)*(1-std::cos(a));}
    static double courseSlope(double a){return .5*(std::cos(a)-std::cos(2*a));}
    double riverShare(P p,double px)const{const int i=segmentAt(p.x,p.z);const size_t k=size_t(kindOf[size_t(i)]);if(!hasLand(int(k))||k>=riverBow.size())return 0;const Placed_ c=chart(i);const P q=p-c.at;if(std::abs(q.dot(c.y))>2)return 0;const double u=q.dot(c.x)/half;return std::clamp((riverW-std::abs(q.dot(c.z)-riverZ-riverBow[k]*course(M_PI*(u+1))))/std::max(1.,px)+.5,0.,1.);}
    double lampMirrors(P p,P d,double t,double pix)const{
        const int i=segmentAt(p.x,p.z);const Placed_ c=chart(i);const P q=p-c.at,l{q.dot(c.x),q.dot(c.y),q.dot(c.z)};const waterlamp::V3 e{d.dot(c.x),d.dot(c.y),d.dot(c.z)};if(!(e.y<-1e-4))return 0;double sum=0;const double candela=lampFlux()/(4*M_PI*80),far_=std::hypot(e.x,e.z);
        double cell=2;while(cell<6*pix*t&&cell<64)cell*=2;struct Kept {uint64_t key=~0ull;bool open=false;};static thread_local std::vector<Kept> kept(16384);
        for(int s=-1;s<2;++s){const int g=(i+s+segments)%segments,k=kindOf[size_t(g)];if(size_t(k)>=shore.size())continue;const Placed_ c2=chart(g);const auto& all=shore[size_t(k)];
            for(size_t n=0;n<all.size();++n){const P w=c2.at+c2.x*all[n][0]+c2.y*all[n][1]+c2.z*all[n][2],a=w-c.at,m{a.dot(c.x),a.dot(c.y),a.dot(c.z)};const waterlamp::V3 v{m.x-l.x,m.y-l.y,m.z-l.z};const double along=v.x*e.x+v.z*e.z;if(along<-20*far_||v.x*v.x+v.z*v.z>8.1e5)continue;
                const double r=waterlamp::lampMirror(e,t,{0,1,0},.0025,v,.17,pix)*candela;if(r<4e-4)continue;double seen=0;const double X=l.x/cell-.5,Y=l.z/cell-.5;const int x0=int(std::floor(X)),y0=int(std::floor(Y));
                for(int f=0;f<4;++f){const int xi=x0+(f&1),yi=y0+(f>>1);const double share=(f&1?X-x0:1-X+x0)*(f>>1?Y-y0:1-Y+y0);if(share<1e-3)continue;const uint64_t key=((uint64_t(g)*4096+n)*4096+uint64_t(xi+2048))*8192+uint64_t(yi+4096)+(uint64_t(i)<<57)*0+(uint64_t(cell)<<52)+(uint64_t(s+1)<<60);Kept& o=kept[size_t((key*0x9e3779b97f4a7c15ull)>>50)];
                    if(o.key!=key){const P at{(xi+.5)*cell,.25,(yi+.5)*cell},from=c.at+c.x*at.x+c.y*at.y+c.z*at.z,to=w-from;const double len=to.size();o.open=!shut(2,false,from,to*(1/len),.3,len-.9);o.key=key;}
                    if(o.open)seen+=share;}
                sum+=r*seen;}}
        return sum;}
    // Light of the lamps near by, 12,000 lm each, no shadows.
    double lampLight(P p,P n,double street=1)const{
        if(!nights()||lampGrid.empty())return 0;const double r=std::hypot(p.x,p.z);if(r>rec.R+5||r<rec.R-rec.wall||std::abs(p.y)>rec.wide/2)return 0;const int i=segmentAt(p.x,p.z);const Lamps_& g=lampGrid[size_t(kindOf[size_t(i)])];if(g.at.empty())return 0;const Placed_ c=chart(i);const P q=p-c.at,l{q.dot(c.x),q.dot(c.y),q.dot(c.z)},m{n.dot(c.x),n.dot(c.y),n.dot(c.z)};
        const int a=std::clamp(int((l.x+half)/lampCell),0,lampX-1),b=std::clamp(int((l.z+rec.wide/2)/lampCell),0,lampZ-1);double e=0;int w=g.from[size_t(b*lampX+a)];const int end=g.from[size_t(b*lampX+a)+1];if(Wheel::street_())w=int(std::lower_bound(g.who.begin()+w,g.who.begin()+end,float(l.y)-lampTall,[&](int q,float y){return g.at[size_t(q)].y<y;})-g.who.begin());for(;w<end;++w){const auto& s=g.at[size_t(g.who[size_t(w)])];if(Wheel::street_()&&s.y>l.y+lampTall)break;const P v{s.x-l.x,s.y-l.y,s.z-l.z};const double t=v.dot(v);const double R2_=double(s.reach)*s.reach;if(t>R2_)continue;const double u=std::sqrt(t)+1e-6,cs=(v.dot(m)/u+.15)/1.15;if(cs<=0)continue;const double f=1-t/R2_;e+=(Wheel::street_()?(s.street?street:1)*s.lm/12000*(s.hood?4*hoodDown*std::max(0.,v.y/u)+.15:1):(s.street?2*street:1))*cs*f*f/(t+s.soft);}
        return e*12000/(4*M_PI*250);}
    // Stored pictures: 128 x 128 cells of .79 m for a tile, 128 x 1024 cells of 6 by 9 m for a segment's land. Fourth number: a quarter of the light it gives itself.
    void maps(const std::vector<int>& part){
        const auto& f=kit.lib.f;struct Job {int kind,index;};std::vector<Job> job;for(int t=0;t<tiles;++t)job.push_back({0,t});landMap.resize(size_t(sorts));for(int k=0;k<sorts;++k)if(hasLand(k))job.push_back({1,k});
        const auto cell=[&](int id,P o,double far,double px,double deep)->std::array<double,4>{civ::Found h;h.t=far;if(!f.trace(id,o,{0,-1,0},1e-3,h))return {.03,.03,.03,0};if(h.mat==civ::Lamp||h.mat==Lantern)return {.3,.3,.3,deep>40?0.:h.mat==Lantern?3./(4*ownScale):nights()?31/(4*ownScale):1.};if(h.mat==Daylight)return {.7,.7,.7,1};
            double open=0;const P p=o+P{0,-h.t+.05,0};for(int e=0;e<5;++e){const double a=e*2.4,z=std::sqrt((e+.5)/5),l=std::sqrt(1-z*z);civ::Found g;g.t=deep;open+=f.trace(id,p,{l*std::cos(a),z,l*std::sin(a)},1e-3,g)?.18+.5*g.t/deep:1;}open/=5;
            if(nights()?glassy(h.mat):h.mat==civ::Pane)return {.045,.05,.055,deep>40?0.:nights()?paneLight(h,.4)/ownScale:.36*.25};const P c=skin(h,px).colour*open;return {c.x,c.y,c.z,0};};
        std::atomic<size_t> next{0};const auto work=[&]{for(size_t n;(n=next++)<job.size();){const Job q=job[n];const int nx=q.kind?192:128,nz=q.kind?1536:128;std::vector<std::array<double,4>> all(size_t(nx*nz));
            for(int j=0;j<nz;++j)for(int i=0;i<nx;++i){const double u=(i+.5)/nx-.5,v=(j+.5)/nz-.5;
                if(q.kind)all[size_t(j*nx+i)]=cell(part[size_t(q.index)],{u*2*half,1500,v*rec.wide},1700,4,60);
                else{std::array<double,4> s{};for(int e=0;e<4;++e){const auto c=cell(tilePart[size_t(q.index)],{(u+((e&1)-.5)*.5/nx)*tile,80,(v+((e>>1)-.5)*.5/nz)*tile},200,.5,30);for(int k=0;k<4;++k)s[size_t(k)]+=c[size_t(k)]*.25;}all[size_t(j*nx+i)]=s;}}
            // Fourth number of the land: the street lamps' light on level ground, 4,000 lm each, in the engine's unit (250 lux on white = 1).
            if(q.kind)for(const auto& s:landLamp[size_t(q.index)]){const double cx=2*half/nx,cz=rec.wide/nz;const int i0=int((s[0]+half)/cx),j0=int((s[2]+rec.wide/2)/cz);for(int j=std::max(0,j0-5);j<=std::min(nz-1,j0+5);++j)for(int i=std::max(0,i0-6);i<=std::min(nx-1,i0+6);++i){double e=0;for(int g=0;g<4;++g){const double dx=(i+.25+.5*(g&1))*cx-half-s[0],dz=(j+.25+.5*(g>>1))*cz-rec.wide/2-s[2];if(street_()&&s[3]>0){const double h2=postTall*postTall,q2=dx*dx+dz*dz+h2;e+=s[3]*hoodDown*h2/(M_PI*q2*q2*250)*.25;continue;}const double r2=dx*dx+dz*dz+20.25;e+=(street_()?lanternLm(s[0],s[2]):lampFlux())*4.5/(4*M_PI*r2*std::sqrt(r2)*250)*.25;}all[size_t(j*nx+i)][3]+=e;}}
            if(q.kind&&nights()&&size_t(q.index)<landHome.size())for(const auto& s:landHome[size_t(q.index)]){const double cx=2*half/nx,cz=rec.wide/nz;const int i0=int((s[0]+half)/cx),j0=int((s[2]+rec.wide/2)/cz);for(int j=std::max(0,j0-4);j<=std::min(nz-1,j0+4);++j)for(int i=std::max(0,i0-5);i<=std::min(nx-1,i0+5);++i){const double dx=(i+.5)*cx-half-s[0],dz=(j+.5)*cz-rec.wide/2-s[2],r2=dx*dx+dz*dz+80;all[size_t(j*nx+i)][3]+=8000*9/(4*M_PI*r2*std::sqrt(r2)*250);}
                if(q.kind&&street_()&&size_t(q.index)<landDoor.size())for(const auto& s:landDoor[size_t(q.index)]){const double cx=2*half/nx,cz=rec.wide/nz;const int i=int((s[0]+half)/cx),j=int((s[2]+rec.wide/2)/cz);if(i>=0&&i<nx&&j>=0&&j<nz)all[size_t(j*nx+i)][3]+=s[3]*.35/(cx*cz)/250;}}      // what a house's lit windows, some 8,000 lm, throw on the ground round it
            (q.kind?landMap[size_t(q.index)]:tileMap[size_t(q.index)]).make(nx,nz,all);}};
        std::vector<std::thread> team;for(unsigned i=0;i<std::max(1u,std::thread::hardware_concurrency());++i)team.emplace_back(work);for(auto& t:team)t.join();
        // Light on the tiles: 64 x 64 cells, at the height and slope the surface has there; a lamp behind the surface gives nothing.
        for(int t=0;t<tiles;++t){if(tileLamp[size_t(t)].empty())continue;const int N=64;std::vector<std::array<double,4>> all(size_t(N*N));for(int j=0;j<N;++j)for(int i=0;i<N;++i){const P o{((i+.5)/N-.5)*tile,80,((j+.5)/N-.5)*tile};civ::Found h;h.t=200;if(!f.trace(tilePart[size_t(t)],o,{0,-1,0},1e-3,h))continue;const P at=o+P{0,-h.t,0};double e=0;for(const TileLamp& s:tileLamp[size_t(t)]){const P v=s.at-at;const double r2=v.dot(v)+1.5,r=std::sqrt(r2);if(v.y<=0)continue;e+=s.lm/(4*M_PI*r2*250)*(.25+.75*v.y/r);}all[size_t(j*N+i)][0]=std::min(1.,e/4);}hullMap[size_t(t)].make(N,N,all);}
        homeMap.resize(size_t(sorts));for(size_t k=0;k<landHome.size();++k)if(hasLand(int(k))&&!landHome[k].empty()){const int nx=48,nz=576;std::vector<std::array<double,4>> all(size_t(nx*nz));const double area=2*half/nx*rec.wide/nz;
            for(const auto& s:landHome[k]){const int i=std::clamp(int((s[0]/half*.5+.5)*nx),0,nx-1),j=std::clamp(int((s[2]/rec.wide+.5)*nz),0,nz-1);all[size_t(j*nx+i)][0]+=3000/area/80;}homeMap[k].make(nx,nz,all);}
    }
    std::vector<Map> homeMap;      // what the houses' windows send out per square metre of ground: 48 x 576 cells of 16 m
    // Lit windows of the towns, seen from so far that no house is drawn any more: lm per m2 of ground.
    double homeLight(P p,double px)const{const int i=segmentAt(p.x,p.z);const size_t k=size_t(kindOf[size_t(i)]);if(k>=homeMap.size()||homeMap[k].level.empty())return 0;const Placed_ c=chart(i);return 80*homeMap[k].look((p-c.at).dot(c.x)/half*.5+.5,p.y/rec.wide+.5,px/16)[0];}
    // Far form at a place on the wheel, seen with pixels px metres wide: colour and own light of exactly the tile or the piece of land that stands there.
    std::array<double,4> far(P p,P n,double px)const{
        const int i=segmentAt(p.x,p.z);const Placed_ c=chart(i);const P l{(p-c.at).dot(c.x),(p-c.at).dot(c.y),p.y},m{n.dot(c.x),n.dot(c.y),n.y};const int k=kindOf[size_t(i)];const double w=(rec.R-l.y)*std::tan(M_PI/segments),X=(l.x/w+1)*.5*across,Z=rec.wide/2,cellsize=tile/128;const int a=std::clamp(int(X),0,across-1);const double step=rec.wide/landZ;
        const auto tile_=[&](int face,int i_,int j_,double x,double z,P at){const int q=tileAt(k,face,i_,j_);if(turned(q,at))x=-x,z=-z;auto e=tileMap[size_t(q)].look(x+.5,z+.5,px/cellsize);if(nights())e[3]*=ownScale*awake(p,px);return e;};
        const auto wall_=[&](int k_,double u,double v){auto e=bulkMap[size_t(k_)].look(u,v,fine_()?px/2.34*1.1:px/5.9*1.25);if(nights())e[3]*=ownScale;return e;};
        const int row=int(std::floor((l.y+rec.skirt)/tile));const double fy=(l.y+rec.skirt)/tile-row-.5;
        // Blocks on a bulkhead may reach over the joint into the next segment: they still wear the bulkhead's own picture.
        if(bulk()&&l.y>14&&std::abs(m.y)<.7&&(std::abs(m.z)<.7||std::abs(l.z)<Z-140))for(int e:{-1,1}){const int s=(i+e+segments)%segments,k2=kindOf[size_t(s)];if(!walled(k2)||(k2==GapFirst?1:-1)!=e)continue;const Placed_ c2=chart(s);const P l2{(p-c2.at).dot(c2.x),(p-c2.at).dot(c2.y),p.y};const double w2=(rec.R-l2.y)*std::tan(M_PI/segments);if(l2.x*e-w2<(l2.y>440?420:130))return wall_(k2,e*(l2.z+(std::abs(m.z)>.7?l2.x:0))/rec.wide+.5,l2.y/beams[5]);}
        if(bulk()&&hasLand(k)&&std::abs(l.z)>Z-140&&std::abs(l.z)<Z+13&&l.y>74&&l.y<2905&&std::abs(m.y)<.7&&(l.z*m.z<0||std::abs(m.x)>.7)){const int e=l.z>0?1:-1;auto s=sideMap[size_t(sideOf(k,e))].look(e*l.x/w*.5+.5,l.y/shelf[5],px/2.*1.3);s[3]*=ownScale;return s;}
        if(bulk()&&walled(k)&&l.y>14&&std::abs(m.z)>.7&&std::abs(l.z)<Z-140&&l.x*(k==GapFirst?1:-1)>half-(l.y>440?420:200))return wall_(k,(k==GapFirst?1:-1)*(l.z+l.x)/rec.wide+.5,l.y/beams[5]);      // flanks of what stands out from the wall
        if(bulk()&&std::abs(m.y)<.7&&(m.x>.7||std::abs(m.z)>.7)&&std::abs(l.z)<Z-140&&((k==Fore0&&l.x>340)||(k==Front0&&l.x<-half+130&&l.y>3)))return wall_(GapFirst,l.z/rec.wide+.5,(l.y+90)/beams[5]);      // the long building behind the hill wears the bulkhead's stored storeys
        if(m.y>.7&&l.y>92){const P e=climate(P{.105,.135,.05},p,px);return {e.x,e.y,e.z,0};}                                      // planted steps on the walls and on the front
        if(std::abs(m.z)>.7&&(k>=Front0&&std::abs(l.z)<Z-20&&std::abs(l.x)>-1e9&&l.y>5&&std::abs(l.z)<Z-140))return {.30,.27,.23,0};
        if(std::abs(m.z)>.7&&std::abs(l.z)>Z-140){const bool in=l.z*m.z<0;const int j=std::clamp(row,0,int((rec.wall+rec.skirt)/tile)-1),face=in?(l.z>0?3:4):(l.z>0?1:2);return tile_(face,a,j,(face==1||face==4?1:-1)*(X-a-.5),-fy,{((a+.5)/across*2-1)*(rec.R-(-rec.skirt+(j+.5)*tile))*std::tan(M_PI/segments),-rec.skirt+(j+.5)*tile,(l.z>0?1:-1)*(in?Z:Z+rec.rim)});}
        const double J=(l.z+Z)/step;const int j=std::clamp(int(J),0,landZ-1);
        if(bulk()&&walled(k)&&l.y>14&&m.x*(k==GapFirst?1:-1)>.7&&l.x*(k==GapFirst?1:-1)>half-(l.y>440?420:200))return wall_(k,(k==GapFirst?1:-1)*l.z/rec.wide+.5,l.y/beams[5]);
        if(std::abs(m.x)>.7)return tile_(5,j,row,J-j-.5,(m.x>0?1:-1)*fy,{0,-rec.skirt+(row+.5)*tile,-Z+(j+.5)*step});
        if(m.y>0&&hasLand(k)&&std::abs(l.z)<=Z){auto e=landMap[size_t(k)].look(l.x/half*.5+.5,l.z/rec.wide+.5,px/4.9);if(twelve()){const P q=climate(P{e[0],e[1],e[2]},p,px);e[0]=q.x;e[1]=q.y;e[2]=q.z;}return e;}
        if(m.y<0&&std::abs(l.z)<=Z)return tile_(0,a,j,X-a-.5,-(J-j-.5),{((a+.5)/across*2-1)*(rec.R-std::round(l.y))*std::tan(M_PI/segments),std::round(l.y),-Z+(j+.5)*step});
        return {.33,.34,.35,0};
    }
    // Light of the street lamps at a place on the land.
    double streetLight(P p)const{const double r=std::hypot(p.x,p.z);if(r>rec.R+5||r<rec.R-110||std::abs(p.y)>rec.wide/2)return 0;const int i=segmentAt(p.x,p.z),k=kindOf[size_t(i)];if(!hasLand(k))return 0;const Placed_ c=chart(i);return landMap[size_t(k)].look((p-c.at).dot(c.x)/half*.5+.5,p.y/rec.wide+.5,1)[3];}
    // SUNLIGHT THAT COMES BACK from the lit parts of the wheel. Forty sectors, each with five strips of land and two rows on either side wall; what every patch gets from every other patch
    // it can see is worked out once (form factors with rays against the plain bodies); then the suns' light is passed on three times. Kept per direction of the suns.
    struct Patch {P at,n;double area,back;};std::vector<Patch> patch;std::vector<std::vector<std::pair<int,float>>> view;
    void prepareReturn(){
        const int S=40;for(int s=0;s<S;++s){const Placed_ c=chart(int((s+.5)*segments/S));const int k=kindOf[size_t(segmentAt(c.at.x,c.at.z))];const double l=2*M_PI*rec.R/S;if(empty(k))continue;
            for(int e=0;e<5;++e)patch.push_back({c.at+P{0,(e-2)*rec.wide*.2,0}+c.y*90.,c.y,l*rec.wide*.2,hasLand(k)?.13:.05});
            for(int e:{-1,1})for(int g:{0,1})patch.push_back({c.at+P{0,e*(rec.wide/2-40),0}+c.y*(rec.wall*(.27+.5*g)),P{0,double(-e),0},l*rec.wall*.5,.30});}
        view.resize(patch.size());std::atomic<size_t> next{0};const auto work=[&]{for(size_t i;(i=next++)<patch.size();)for(size_t j=0;j<patch.size();++j)if(j!=i){const P v=patch[j].at-patch[i].at;const double r=v.size();const P d=v*(1/r);const double a=patch[i].n.dot(d),b=-patch[j].n.dot(d);if(a<=0||b<=0)continue;const double f=a*b*patch[j].area/(M_PI*r*r+patch[j].area);if(f<2e-5)continue;civ::Found h;h.t=r-60;if(!traceFar(patch[i].at,d,5,h,true))view[i].push_back({int(j),float(f)});}};
        std::vector<std::thread> team;for(unsigned i=0;i<std::max(1u,std::thread::hardware_concurrency());++i)team.emplace_back(work);for(auto& t:team)t.join();
    }
    // Towards the mirror, from a place in the ring. The disc, 16 km in radius, hangs 18 km up the trunk from the ring's plane; its outer facets send the beam, so it comes in from 16 km beside the axis
    // (tangent .35 at 45 km) and 18 km along it (.40): 62 degrees high, ACROSS the front of the town, whose walls and streets then have a bright and a shaded side.
    static P hubBeam(P at){const P up=P{-at.x,0,-at.z}.unit();return (up+P{up.z,0,-up.x}*.35+P{0,.40+1.35*evening(),0}).unit();}
    static double& evening(){static thread_local double e=0;return e;}      // 0 by day, 1 when the light goes
    // For every patch: light it gets back, as shares of the first and of the second sun's full light.
    // Third: the mirror at the hub while the first sun reaches it (.238 of that sun, a fifth of it scattered).
    std::vector<std::array<float,3>> comesBack(P a,P b)const{
        const P to[2]={a,b};std::vector<std::array<float,3>> sun(patch.size()),got(patch.size());for(size_t i=0;i<patch.size();++i){const P at=patch[i].at,up=P{-at.x,0,-at.z}.unit(),in=hubBeam(at);got[i]={0,0,0};sun[i][2]=float(tubes(at)*.238*(.8*std::max(0.,patch[i].n.dot(in))/in.dot(up)+.2*(.5+.5*patch[i].n.dot(up))));}
        for(size_t i=0;i<patch.size();++i)for(size_t s=0;s<2;++s){const double c=patch[i].n.dot(to[s]);double lit=0;if(c>0){const P side=P{-patch[i].at.z,0,patch[i].at.x}.unit();for(int e=-2;e<3;++e){civ::Found h;h.t=2e5;if(!traceFar(patch[i].at+side*(e*1300.),to[s],5,h,true))lit+=.2;}}sun[i][s]=float(std::max(0.,c)*lit);}
        for(int turn=0;turn<3;++turn){auto old=got;for(size_t i=0;i<patch.size();++i)for(size_t s=0;s<3;++s){float e=0;for(const auto& [j,f]:view[i])e+=f*float(patch[size_t(j)].back)*(sun[size_t(j)][s]+old[size_t(j)][s]);got[i][s]=e;}}return got;}
    std::array<double,3> back(P p,P n,const std::vector<std::array<float,3>>& got)const{
        std::array<double,3> e{};const double r=std::hypot(p.x,p.z);if(r>rec.R+60||r<rec.R-rec.wall-60||std::abs(p.y)>rec.wide/2+60)return e;double all=0;for(size_t i=0;i<patch.size();++i){const P v=patch[i].at-p;const double q=v.dot(v);if(q>7e7)continue;const double w=std::max(.05,.5+.5*n.dot(patch[i].n))*(1-q/7e7)*(1-q/7e7)/(q+4e6);e[0]+=w*got[i][0];e[1]+=w*got[i][1];e[2]+=w*got[i][2];all+=w;}
        if(all>0)for(double& q:e)q/=all;return e;}
    bool gapAt(double x,double z)const{return empty(kindOf[size_t(segmentAt(x,z))]);}
    // Light of the tubes under the roof, as the ground gets it: only between the rims of finished segments.
    double tubes(P p)const{const double r=std::hypot(p.x,p.z);if(r>rec.R+20||r<rec.R-rec.wall-700||std::abs(p.y)>rec.wide/2+1)return 0;const int i=segmentAt(p.x,p.z),k=kindOf[size_t(i)];if(hasLand(k))return k!=Plated?1:0;
        // The bulkhead stands on the last metres of a bare segment and looks at the land beside it: its face gets the same day. (Without this only bays that reach over the border were lit.)
        if(bulk()&&walled(k)){const int side=k==GapFirst?1:-1;const Placed_ c=chart(i);if((p-c.at).dot(c.x)*side>half-75-std::max(0.,(p-c.at).dot(c.y))*.0175)return 1;}return 0;}
    bool traceFar(P o,P d,double from,civ::Found& h,bool any=false)const{const bool hit=kit.lib.f.trace(farRoot,o,d,from,h,any);if(hit&&any)return true;return slopeHit(o,d,from,h,any)||hit;}
    // Shadow: one memory for each kind of ray (slot), near and far parts apart. If the hillside stopped the last one, it is asked first.
    bool shut(int slot,bool wide,P o,P d,double from,double far)const{
        struct Memory {civ::Forest::Blocker body[12];bool hill[12]{};};static thread_local Memory m;civ::Found g;g.t=far;const bool first=m.hill[slot];if(first&&slopeHit(o,d,from,g,true))return true;m.hill[slot]=false;
        if(kit.lib.f.blocked(m.body[slot],wide?farRoot:root,o,d,from,far))return true;if(first)return false;return m.hill[slot]=slopeHit(o,d,from,g,true);}
    // The share of the sun's disc (radius .0054) that the ring's far side leaves open: from 90 km away its shadow has an edge 900 m wide. Three rays to the disc's rim; only where they disagree six more.
    double openFar(int slot,P o,P d,double from,double far)const{
        const P a=P{-d.x*d.y,1-d.y*d.y,-d.z*d.y}.unit(),b=d.cross(a);const auto free_=[&](double r,double w){return shut(slot,true,o,(d+a*(r*std::cos(w))+b*(r*std::sin(w))).unit(),from,far)?0:1;};
        int n=0;for(int k=0;k<3;++k)n+=free_(.0050,M_PI*(.5+k*2/3.));if(n==0||n==3)return n/3.;for(int k=0;k<3;++k)n+=free_(.0050,M_PI*(1.5+k*2/3.));for(int k=0;k<3;++k)n+=free_(.0025,M_PI*(.17+k*2/3.));return n/9.;}
    // How far one sees from a place, for many short looks from there: h.t only.
    void around(P o,P n,double r,civ::Forest::Nearby& g)const{kit.lib.f.gather(root,o,n,r,g);}
    bool look(const civ::Forest::Nearby& g,P o,P d,double from,civ::Found& h)const{const bool hit=kit.lib.f.nearest(g,d,from,h);return slopeHit(o,d,from,h,false,true)||hit;}
    bool trace(P o,P d,double from,civ::Found& h,bool any=false)const{const bool hit=kit.lib.f.trace(root,o,d,from,h,any);if(hit&&any)return true;return slopeHit(o,d,from,h,any)||hit;}
};
}
}
