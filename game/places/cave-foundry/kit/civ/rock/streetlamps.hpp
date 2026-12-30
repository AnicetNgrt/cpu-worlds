#pragma once
#include "ground.hpp"
#include "civ/structure/lots.hpp"
#include <vector>
namespace civ::rock {
// Lamps of the streets. They are remembered while a town is built and set at its very end: colours count the bodies before them, so nothing else changes. Each stands or hangs where nobody walks.
//   Hung: from a hook at `at`, `tall` metres of rod.  Post: foot at `at`, light `tall` metres up.  Stood: a hand lantern on the ground.  Arm: on an iron arm from a wall that looks towards -z, `tall` metres out.
struct StreetLamp {enum How {Hung,Post,Stood,Arm,Mouth,Fire};P at;double yaw;How how;double tall,r,reach;};
inline std::vector<StreetLamp>& streetLamps(){static thread_local std::vector<StreetLamp> all;return all;}
inline void hangLamp(Build& b,P q,StreetLamp::How how,double tall,double r=.12,double reach=18){streetLamps().push_back({b.at+b.turn(q),b.yaw,how,tall,r,reach});}
// Lowest iron of a lamp under its hook, without the rod: a walker needs 2.6 m, so what hangs over a way keeps `Free` metres.
constexpr double Free=2.8;
inline double lampDrop(double r){return .50*r/.085;}
// A throw of dice from the place alone, 0 to 1.
inline double lampDice(Build& b,P q){const P w=b.at+b.turn(q);Dice e(unsigned(std::lround(w.x*37)*7919+std::lround(w.z*41)*104729)+4243u);return e.of(0,1);}
// Does a house stand between two lamp heads? Only then may two lamps on house walls be nearer than `Apart` metres.
constexpr double Apart=12;
inline bool houseBetween(P a,P c){const P d=c-a;const double l=d.size();const int n=std::max(2,int(l/.4));for(int i=1;i<n;++i){const P q=a+d*(double(i)/n);const auto f=lots().at.find(Lots::cell(q.x,q.z));if(f==lots().at.end())continue;
    for(int k:f->second){const auto& o=lots().all[size_t(k)];if(q.y<o.y-1||q.y>o.y+o.high)continue;const double x=q.x-o.x,z=q.z-o.z;if(std::abs(x*o.c-z*o.s)<o.hx-.15&&std::abs(x*o.s+z*o.c)<o.hz-.15)return true;}}return false;}
// Lamps on house walls (arms with a reach of 20 or more) and the posts of the night shift give way to any lamp they see nearer than that. Each one taken away therefore has another in sight within 12 m: no lane goes black.
inline int spaceLamps(Build& b){auto& all=streetLamps();const double turn=b.yaw;std::vector<P> head;std::vector<char> gives,stays;for(const StreetLamp& l:all){b.yaw=l.yaw;head.push_back(l.at+(l.how==StreetLamp::Arm?b.turn({0,0,-l.tall}):l.how==StreetLamp::Post?P{0,l.tall,0}:P{}));
        gives.push_back((l.how==StreetLamp::Arm&&l.r==.12&&l.reach>=20)||(l.how==StreetLamp::Post&&l.tall==3.1&&l.r==.15));stays.push_back(0);}b.yaw=turn;
    const auto lights=[&](size_t i){return all[i].how!=StreetLamp::Mouth&&all[i].how!=StreetLamp::Stood;};for(size_t i=0;i<all.size();++i)if(!gives[i])stays[i]=1;
    for(size_t i=0;i<all.size();++i)if(gives[i]){bool ok=true;for(size_t k=0;k<all.size()&&ok;++k)if(stays[k]&&lights(k)&&std::abs(head[k].y-head[i].y)<5&&(head[k]-head[i]).size()<Apart&&!houseBetween(head[k],head[i]))ok=false;stays[i]=ok;}
    std::vector<StreetLamp> kept;for(size_t i=0;i<all.size();++i)if(stays[i])kept.push_back(all[i]);const int gone=int(all.size()-kept.size());all.swap(kept);return gone;}
inline void setStreetLamps(Build& b){
    for(Solid& o:b.all)if(o.mat==Lamp&&o.s[5]==0)o.s[5]=1;      // the lamps over the doors burn oil like all the others: no cold white bulb in this town
    const int gone=spaceLamps(b);std::fprintf(stderr,"rock: %d wall lamps and posts gave way to another in sight within %.0f m\n",gone,Apart);const P was=b.at;const double turn=b.yaw;int n[6]{};
    for(const StreetLamp& l:streetLamps()){b.at=l.at;b.yaw=l.yaw;const double k=l.r/.085;double c=0;++n[l.how];      // c: middle of the light
        if(l.how==StreetLamp::Mouth){const double big=l.r>0?l.r:1;Solid& o=b.put(Box,{0,0,-.01},{.27*big,.21*big,.008},Lamp);o.s[5]=2;o.s[6]=l.reach;o.s[7]=1;continue;}      // the open mouth of a furnace, day and night
        if(l.how==StreetLamp::Fire){      // an iron basket on three legs, coals and a low flame: people stand round it
            for(int i=0;i<3;++i){const double a=i*2.0944+.4,x=std::cos(a),z=std::sin(a);b.rod({x*.33,0,z*.33},{x*.20,.52,z*.20},.016,Dark);}for(int i=0;i<9;++i){const double a=i*.698,x=std::cos(a),z=std::sin(a);b.rod({x*.17,.42,z*.17},{x*.27,.74,z*.27},.011,Rust);}
            b.ring(0,0,.71,.74,.28,.28,.022,Rust);b.ring(0,0,.55,.575,.225,.225,.022,Rust);b.loft(.40,.60,{0,0,.15,.15,.05},{0,0,.19,.19,.07},Dark);for(int i=0;i<11;++i){const double a=i*2.39996,q=.055*std::sqrt(double(i));b.put(Oval,{q*std::cos(a),.63+.012*(i%3),q*std::sin(a)},{.055,.042,.05},i%4==3?Rust:Dark);}      // coals
            for(int i=0;i<5;++i){const double a=i*1.2566+.5,q=.075+.02*(i%2),h=.055+.022*((i*2)%5);Solid& t=b.put(Oval,{q*std::cos(a),.645+h*.8,q*std::sin(a)},{.030,h,.028},Lamp);t.s[5]=1;t.s[6]=.25;}      // small tongues round the tall one; they light only the coals
            Solid& o=b.put(Oval,{.008,.755,0},{.046,.145,.042},Lamp);o.s[3]=.86;o.s[5]=1;o.s[6]=l.reach;continue;}
        if(l.how==StreetLamp::Hung){c=-l.tall-.30*k;b.rod({0,.03,0},{0,-l.tall,0},.012,Dark);}
        if(l.how==StreetLamp::Post){c=l.tall;b.rod({0,-.5,0},{0,c-.19*k,0},.055,Dark);b.drum(0,0,-.3,.22,.09,.09,Dark);}
        if(l.how==StreetLamp::Stood)c=.20*k;
        if(l.how==StreetLamp::Arm){b.box(-.08,.08,-.34,.12,-.05,.10,Dark);b.rod({0,0,0},{0,0,-l.tall-.05},.026,Dark);b.rod({0,-.30,-.02},{0,-.02,-l.tall*.6},.016,Dark);b.at=b.at+b.turn({0,0,-l.tall});c=-.12-.30*k;b.rod({0,0,0},{0,-.13,0},.012,Dark);}
        // Four lantern makers. The flame is the same in all, only the iron round it differs; always bars before it, never a bare disc.
        {b.at=l.at;const double who=lampDice(b,{3,0,5});if(l.how==StreetLamp::Arm)b.at=l.at+b.turn({0,0,-l.tall});const int kind=who<.34?0:who<.58?1:who<.80?2:3;const auto flame=[&]{b.put(Oval,{0,c,0},{l.r,l.r*1.25,l.r},Lamp);b.all.back().s[3]=.80;b.all.back().s[5]=1;b.all.back().s[6]=l.reach;};
        if(kind==1){for(int x:{-1,1})for(int z:{-1,1})b.rod({x*.125*k,c-.18*k,z*.125*k},{x*.125*k,c+.16*k,z*.125*k},.010*k,Dark);for(int s:{-1,1})for(double y:{-.07,.06}){b.box(-.125*k,.125*k,c+(y-.005)*k,c+(y+.005)*k,(s*.125-.006)*k,(s*.125+.006)*k,Dark);b.box((s*.125-.006)*k,(s*.125+.006)*k,c+(y-.005)*k,c+(y+.005)*k,-.125*k,.125*k,Dark);}      // square, a hipped lid with a chimney
            for(int s:{-1,1}){b.rod({0,c-.18*k,s*.125*k},{0,c+.16*k,s*.125*k},.006*k,Dark);b.rod({s*.125*k,c-.18*k,0},{s*.125*k,c+.16*k,0},.006*k,Dark);}b.box(-.15*k,.15*k,c-.21*k,c-.17*k,-.15*k,.15*k,Dark);b.loft(c+.15*k,c+.25*k,{0,0,.17*k,.17*k,.006},{0,0,.06*k,.06*k,.006},Copper);b.drum(0,0,c+.24*k,c+.31*k,.045*k,.045*k,Dark);flame();continue;}
        if(kind==2){b.loft(c+.14*k,c+.18*k,{0,0,.25*k,.25*k,.25*k},{0,0,.20*k,.20*k,.20*k},Bronze);b.loft(c+.18*k,c+.31*k,{0,0,.12*k,.12*k,.12*k},{0,0,.03*k,.03*k,.03*k},Bronze);for(int p=0;p<4;++p){const double a=p*M_PI/2+.4,x=std::cos(a),z=std::sin(a);b.rod({x*.155*k,c+.16*k,z*.155*k},{x*.09*k,c-.20*k,z*.09*k},.009*k,Dark);}      // a broad hat against the ash, four stays to a small bowl
            for(double y:{-.10,-.02,.06})b.ring(0,0,c+(y-.005)*k,c+(y+.005)*k,(.128+.18*y)*k,(.128+.18*y)*k,.010*k,Dark);b.loft(c-.24*k,c-.18*k,{0,0,.03*k,.03*k,.03*k},{0,0,.10*k,.10*k,.10*k},Bronze);flame();continue;}
        if(kind==3){b.drum(0,0,c-.22*k,c-.16*k,.15*k,.15*k,Rust);b.drum(0,0,c+.14*k,c+.20*k,.15*k,.15*k,Rust);b.dome(0,0,c+.20*k,c+.29*k,.13*k,.09*k,.02*k,Rust);for(int p=0;p<10;++p){const double a=p*M_PI/5,x=std::cos(a),z=std::sin(a);b.rod({x*.138*k,c-.17*k,z*.138*k},{x*.138*k,c+.15*k,z*.138*k},.006*k,Dark);}      // an iron drum with ten bars
            b.ring(0,0,c-.012*k,c+.012*k,.145*k,.145*k,.010*k,Dark);flame();continue;}}
        b.loft(c+.15*k,c+.30*k,{0,0,.17*k,.17*k,.05*k},{0,0,.03*k,.03*k,.01*k},Rust);b.box(-.09*k,.09*k,c-.20*k,c-.16*k,-.09*k,.09*k,Dark);
        // The cage: six ribs and two rings stand well in front of the flame, so that it is never a bare disc.
        for(int p=0;p<6;++p){const double a=p*M_PI/3+.3,x=std::cos(a),z=std::sin(a);b.rod({x*.150*k,c+.17*k,z*.150*k},{x*.118*k,c-.18*k,z*.118*k},.0085*k,Dark);}for(double y:{-.06,.07})b.ring(0,0,c+(y-.008)*k,c+(y+.008)*k,.142*k,.142*k,.014*k,Dark);
        b.put(Oval,{0,c,0},{l.r,l.r*1.25,l.r},Lamp);b.all.back().s[3]=.80;b.all.back().s[5]=1;b.all.back().s[6]=l.reach;}
    std::fprintf(stderr,"rock: street lamps: %d hung, %d on posts, %d on the ground, %d on walls, %d furnaces, %d fires\n",n[0],n[1],n[2],n[3],n[4],n[5]);streetLamps().clear();b.at=was;b.yaw=turn;}
}
