#pragma once
// The plan's lots and what later people built over them, in the new character (houses.hpp). Library parts, placed as copies.
#include "sure.hpp"
#include "base.hpp"
#include "roofs.hpp"
#include <map>
#include <memory>
namespace civ {
struct NewTown {
    static constexpr int W=5,F=6,V=4;static constexpr double wide[W]={5,7,10,14,21},floors[F]={1,2,3,4,6,9};
    Library& lib;Houses2 old,late,oldClad,lateClad;std::vector<House> type;Bases bases;std::map<int,int> which;int shaft,cabin,weight,rope,winch,cable,band,tram,slab[2],prop[11],hang[3],pad,strip,engine;int yards=0,gates=0;std::shared_ptr<Roofs> roofs;static constexpr double yardWide[3]={10,14,21},gateWide[2]={6,9},gateHigh[2]={3.8,6.2};static inline int shot=0;static inline bool count=false;      // shot: which of the found street cameras
    // Lamps along an edge, about every 3 m, never two alike in distance.
    void edge(Build& b,double x0,double x1,double y,double z,double spin)const{const int n=std::max(1,int(std::lround((x1-x0)/3.1)));for(int i=0;i<n;++i)b.place(band,{x0+(x1-x0)*(i+.5+.22*(skin::rnd(i,int(x1*7+y*3),9)-.5))/n,y,z},spin);}
    static double deep(int w){return w<2?9.5:w<4?12:16;}
    static Style lateStyle(){Style s;s.wall=Lime;s.trim=Dark;s.batter=.1;s.thick=.7;s.opening=.8;s.round=.35;s.dome=.2;s.hull=.45;s.catcher=.4;s.sign=.8;s.later=0;return s;}
    static Style clad(Style s){s.clad=true;s.trim=Dark;return s;}
    static Style oldStyle(){Style s;s.later=0;s.sign=.55;return s;}
    // One side of a great body. Frame of b: x along it, z into it, the massive core begins at z = 0; blades stand up to 10 m before it.
    void side(Build& b,Dice& d,double w,double y0,double y1,int mat)const{
        const double H=y1-y0,k=std::clamp(H/230,1.,2.4);double x=0;
        while(x<w-7){
            const double bw=std::min(w-x,d.of(13,30)*std::sqrt(k)),p=d.of(4.5,9.8),lo=y0+(d.odds(.3)?H*d.of(.04,.22):0),hi=y0+H*(d.odds(.45)?d.of(.52,.88):d.of(.93,1.));double y=lo;
            // A blade: closed cast lengths, and openings as large as a house with a terrace, trees and lit storeys behind.
            while(y<hi-6){double h=std::min(hi-y,d.of(22,62)*k);if(hi-y-h<18*k)h=hi-y;const double in=d.of(0,1.2);b.box(x,x+bw,y,y+h-.12,-p+in,.5,mat);
                const double r=d.of(0,1),m=x+bw/2;
                if(h>30&&bw>21&&r<.42){const int v=int(d.of(0,2.999));{const P q0_{m+d.of(-.1,.1)*bw,y+h*d.of(.15,.45),-p-2.4};b.place(hang[v],q0_,0,std::min(1.15,bw/21),1,1,unsigned(d.next()));}}
                else if(bw>15&&r<.62){{const P q0_{m,y+h*d.of(.35,.8),-p+in};b.place(pad,q0_,0,std::min(1.6,bw/19),1,1.3,unsigned(d.next()));}}
                else if(r<.86){const int n=1+int(d.of(0,2.6));for(int i=0;i<n;++i){const double q=x+bw*(i+.7)/(n+.4),tall=std::min(h-4,d.of(16,46));b.box(q-.55,q+.55,y+2,y+2+tall,-p+in-.03,-p+in+.02,Dark);for(double e=y+3;e<y+tall;e+=4){b.box(q-.5,q+.5,e,e+2.1,-p+in-.035,-p+in,Pane);{const int id=int(b.all.size());static const int use[4]={Rooms::Living,Rooms::Kitchen,Rooms::Sleep,Rooms::Study};Rooms::glaze(b.all.back(),id,1.7,1.35,3.4,use[int(skin::rnd(id,7,41)*3.999)],1,2.9);}b.box(q-.75,q+.75,e+2.1,e+2.42,-p+in-.7,-p+in,mat);b.box(q-.5,q+.5,e-.02,e+.05,-p+in-.09,-p+in,Dark);b.box(q-.025,q+.025,e,e+2.1,-p+in-.08,-p+in-.03,Dark);}for(int s_:{-1,1})b.box(q+.75*s_-.2,q+.75*s_+.2,y+1.5,y+tall+3,-p+in-1.1,-p+in,mat);}}
                y+=h;if(y>=hi-6||bw<15)continue;
                const double o=std::min(hi-y,d.of(15,34)*std::sqrt(k)),e=d.of(2.4,4.2),f=o-d.of(2,4);if(hi-y-o<8)continue;b.box(x,x+e,y,y+o,-p,.5,mat);b.box(x+bw-e,x+bw,y,y+o,-p,.5,mat);b.box(x+e,x+bw-e,y+f,y+o,-p+.6,.5,mat);b.box(x+e,x+bw-e,y,y+1.1,-p-1.2,.5,mat);
                const double a=x+e,q=bw-2*e;for(double u=y+1.2;u+3.6<y+f;u+=4)b.place(lib.row,{a,u,-1.6},0,q/48,1,1,unsigned(d.next()));b.box(a+1,a+q-1,y+1.1,y+1.9,-p-.6,-p+1.6,mat);b.bed(a+1.2,a+q-1.2,y+1.9,-p-.4,-p+1.4,1.2,14,.6,.8,true);
                for(double t=a+2.5;t<a+q-2;t+=d.of(4,8)){const double g=d.of(.32,.62);{const auto q0_=lib.tree[int(d.of(0,3.99))];const auto q1_=d.of(0,6);b.place(q0_,{t,y+1.6,-p+.5},q1_,g,g,g,unsigned(d.next()));}}y+=o;}
            if(hi<y1-8){b.box(x,x+bw,hi-.2,hi+1.1,-p,-p+.7,mat);b.bed(x+1,x+bw-1,hi+.8,-p+1,-1,1.5,30,.6,.8);b.box(x+.8,x+bw-.8,hi,hi+.75,-p+.8,-.6,Clay);for(double t=x+3;t<x+bw-2;t+=d.of(3.5,7)){const double g=d.of(.4,.85);{const auto q0_=lib.tree[int(d.of(0,3.99))];const P q1_{t,hi+.6,d.of(-p+2,-2)};const auto q2_=d.of(0,6);b.place(q0_,q1_,q2_,g,g,g,unsigned(d.next()));}}}
            // The slit beside it goes down to the core: lit storeys behind fins, pipes from top to bottom.
            const double s_=d.of(2.6,5.5);x+=bw;if(x+s_<w)for(double u=y0+2;u+20<y1;u+=48){const double t=std::min(48.,y1-u-2);b.place(strip,{x+s_/2,u,-.4},0,s_/3,t/48,1,unsigned(d.next()));}
            if(x+s_<w&&d.odds(.6))for(int i=0;i<2;++i)b.rod({x+.7+.9*i,y0+2,-1.8-.6*i},{x+.7+.9*i,y0+H*d.of(.5,.95),-1.8-.6*i},.32+.2*i,i?Rust:Dark);x+=s_;
        }
    }
    void colossus(Build& b,Dice& d,double X,double Z,double y0,double y1,int kind)const{
        const int mat=kind%3==1?Sinter:Cast;const P at=b.at;const double yaw=b.yaw,x=X-10,z=Z-10,H=y1-y0;b.box(-x,x,y0,y1,-z,z,mat);
        const auto turned=[&](double px,double pz,double spin,double w,bool foot){b.at=at+b.turn({px,0,pz});b.yaw=yaw+spin;side(b,d,w,y0+(foot?9:0),y1,mat);
            // At the foot lies what brought them here: a stretch of hull with its ribs, engine bells.
            if(foot){const double r=std::min(9.,w*.18);Solid& q=b.put(Cylinder,{w/2,y0+r*.7,-4},{r,w*.46,r},Plate);q.v=b.turn({1,0,0});q.u=b.turn({0,0,1});q.w={0,1,0};const int n=std::max(3,int(w/11));for(int i=0;i<=n;++i){Solid& e=b.put(Cylinder,{w*.04+w*.92*i/n,y0+r*.7,-4},{r+.7,.5,r+.7},i%3?Dark:Rust);e.v=b.turn({1,0,0});e.u=b.turn({0,0,1});e.w={0,1,0};}for(int i=0;i<3;++i)if(w>50)b.place(engine,{w*(.25+.25*i),y0+r*.8,-4-r},0,r/9,r/9,1);}
            b.at=at;b.yaw=yaw;};
        turned(-x,-z,0,2*x,true);turned(-x,z,M_PI/2,2*z,false);turned(x,-z,-M_PI/2,2*z,false);turned(x,z,M_PI,2*x,true);
        // Top: two set-back cores with trees between them, a dish, masts.
        const double u=d.of(-.3,.3)*x,t=y1+std::min(70.,H*.14);b.box(u-x*.42,u+x*.42,y1,t,-z*.45,z*.45,mat);b.box(u-x*.2,u+x*.1,t,t+H*.05,-z*.3,z*.2,Plate);for(int i=0;i<4;++i){const P q0_{u+d.of(-.3,.3)*x,t,d.of(-.3,.3)*z};b.place(old.mast,q0_,d.of(0,6),4,4,4);}
        for(int i=0;i<int(X/4);++i){const double px=d.of(-x+4,x-4),pz=[&]{const auto q0_=(d.odds(.5)?1:-1);return q0_*d.of(z*.55,z-4);}(),g=d.of(.6,1.1);{const auto q0_=lib.tree[int(d.of(0,3.99))];const auto q1_=d.of(0,6);b.place(q0_,{px,y1,pz},q1_,g,g,g,unsigned(d.next()));}}b.bed(-x+3,x-3,y1+.02,-z+3,-z*.5,1.8,60,.6,.7);
    }
    // People, stalls, tubs, trees and lamps on one street, in their own size. a, e: start and way; wide: whole width.
    void life(Build& b,Dice& d,P a,P e,double wide,bool car,bool busy)const{
        const double l=sure::hypot(e.x,e.z);if(l<2)return;const P u{e.x/l,0,e.z/l},n{-u.z,0,u.x};const double h=wide/2,yaw=sure::atan2(-u.z,u.x);
        const auto put=[&](int v,double t,double o,double spin){b.place(prop[v],a+e*(t/l)+n*o+P{0,car&&std::abs(o)>h*.64?.14:.01,0},yaw+spin,1,1,1,unsigned(d.next()));};
        for(double t=d.of(.5,busy?3:7);t<l-.5;t+=d.of(busy?1.6:4,busy?4.2:12)){
            if(wide<3){{const auto q0_=d.of(-.3,.3)*wide;put(3,t,q0_,d.of(0,6));}continue;}
            if(wide<7.5){const double o=d.of(-.5,.5)*std::max(.4,wide-4.2);{const auto q0_=d.odds(.42)?3:d.odds(.6)?2:d.odds(.5)?1:4;put(q0_,t,o,d.of(0,6));}continue;}
            const int s=d.odds(.5)?1:-1;const double r=d.of(0,1),o=s*(car?std::max(h*.68,h-2.7):h-2.8);if(r<.34){const auto q0_=int(d.of(0,3.999));const auto q1_=car&&d.odds(.75)?o:d.of(-.6,.6)*h;put(q0_,t,q1_,d.of(0,6));}else if(r<.46){const auto q0_=d.of(-.4,.4)*h;put(4,t,q0_,d.odds(.5)?0:M_PI);}else put(r<.60?5:r<.72?6:r<.78?7:r<.86?8:r<.94?9:10,t,o,s>0?0:M_PI);
        }
    }
    // Roofs: 0 used roof; 1 the roof is the next street: flat and bare. Signs: 0 usual, 1 above cars, 2 none.
    int at(int s,int w,int f,int v,int mode)const{return (((s*W+w)*F+f)*V+v)*4+mode;}
    NewTown(Library& l,uint64_t seed):lib(l),old(l,oldStyle(),seed),late(l,lateStyle(),seed+1),oldClad(l,clad(oldStyle()),seed+2),lateClad(l,clad(lateStyle()),seed+3),bases(l){
        Dice d(seed*41+7);Build b;
        for(int s=0;s<2;++s)for(int w=0;w<W;++w)for(int f=0;f<F;++f)for(int v=0;v<V;++v)for(int m=0;m<4;++m){const int kind=m==0?0:m==1?4:m==2?5:3;Houses2& from=v<2?(s?late:old):(s?lateClad:oldClad);from.homely=v%2;type.push_back(from.make(b,d,wide[w],deep(w),int(floors[f]),kind));{const size_t was_=lib.f.part.size();lib.f.freeBeds(type.back().part);lib.later+=int(lib.f.part.size()-was_);}which[type.back().part]=int(type.size())-1;}
        for(int i=0;i<5;++i){const double z=.22*(i-2);b.tube({-.5,0,z*.1},{0,-2*(.10+.05*(i%3)),z*.1},{.5,0,z*.1},.0011+.0008*(i%2),i==2?Copper:Dark);}cable=lib.f.add(b.take());      // 1 m wide, stretched over a street
        b.box(-.16,.16,-.07,.07,-.05,.02,Dark);b.box(-.05,.05,-.02,.04,-.16,-.04,Dark);Houses2::hood(b,{0,-.12,-.17},.06,Rust);for(int e:{-1,1})b.rod({.11*e,0,-.05},{.11*e,0,-.065},.012,Bronze);band=lib.f.add(b.take());      // one fitting: plate, arm, hood
        // Tram of 18 m along x, 2.5 m wide, both ends alike. Windows stand open here: what is inside is real, and thin clear glass before it is the engine's.
        {const auto across=[&](P c,double r,double half,int m){Solid& q=b.put(Cylinder,c,{r,half,r},m);q.v={0,0,1};q.u={1,0,0};q.w={0,-1,0};};const auto ahead=[&](P c,double r,double half,int m){Solid& q=b.put(Cylinder,c,{r,half,r},m);q.v={1,0,0};q.u={0,0,1};q.w={0,1,0};};
        const auto X=[&](int e,double x0,double x1,double y0,double y1,double z0,double z1,int m){b.box(e>0?x0:-x1,e>0?x1:-x0,y0,y1,z0,z1,m);};
        b.box(-8.3,8.3,.42,.55,-1.18,1.18,Dark);b.box(-7.,7.,.55,1.35,-1.25,1.25,Hull);b.box(-7.,7.,1.02,1.16,-1.262,1.262,Coat);b.box(-6.95,6.95,1.35,1.37,-1.19,1.19,Dark);for(int e:{-1,1})b.box(-6.95,6.95,.6,1.35,e>0?1.12:-1.19,e>0?1.19:-1.12,Timber);
        for(int e:{-1,1})for(int i=0;i<12;++i){const double x=-6.42+14.*i/12;if(std::abs(std::abs(x)-3.5)<.9)continue;b.loft(1.02,1.12,{x,e*.86,.22,.24,.05},{x,e*.86,.22,.24,.05},i%3?Indigo:Saffron);{Solid& q=b.put(Box,{x+(x>0?.24:-.24),1.42,e*.86},{.028,.33,.23},i%3?Indigo:Saffron);const double a=x>0?.14:-.14;q.u={sure::cos(a),-sure::sin(a),0};q.v={sure::sin(a),sure::cos(a),0};}b.box(x-.03,x+.03,.6,1.02,e*.86-.12,e*.86+.12,Dark);}
        for(int i=0;i<6;++i){const double x=-6.+2.4*i;b.rod({x,.6,(i%2?.42:-.42)},{x,2.66,(i%2?.42:-.42)},.017,Bronze);}for(int e:{-1,1}){b.rod({-6.8,2.35,e*.5},{6.8,2.35,e*.5},.014,Bronze);for(int i=0;i<14;++i)b.box(-6.5+i-.012,-6.5+i+.012,2.12,2.35,e*.5-.004,e*.5+.004,Dark);}for(int i=0;i<7;++i){b.drum(-6.+2.*i,0,2.58,2.64,.13,.13,Hull);b.put(Oval,{-6.+2.*i,2.575,0},{.1,.03,.1},Lamp);}b.box(-7.,7.,2.62,2.8,-1.25,1.25,Hull);b.loft(2.78,3.3,{0,0,8.55,1.27,.3},{0,0,8.0,.95,.4},Hull);
        for(int e:{-1,1})for(int i=0;i<=12;++i){const double x=-7.+14.*i/12;b.box(x-.05,x+.05,1.35,2.62,e>0?1.19:-1.25,e>0?1.25:-1.19,Hull);b.box(x-.075,x-.05,1.35,2.62,e>0?1.19:-1.235,e>0?1.235:-1.19,Dark);if(i<12)b.box(x+.05,x+1.12,2.2,2.23,e>0?1.19:-1.225,e>0?1.225:-1.19,Dark);}      // window posts with rubber, vent rails
        // Doors: two leaves with rubber edges, handle, step, lamp.
        for(int e:{-1,1})for(double x:{-3.5,3.5}){const auto S=[&](double x0,double x1,double y0,double y1,double z0,double z1,int m){b.box(x+x0,x+x1,y0,y1,e>0?z0:-z1,e>0?z1:-z0,m);};S(-.82,.82,.5,2.66,1.2,1.27,Dark);for(int k:{-1,1}){S(k>0?.03:-.76,k>0?.76:-.03,.56,2.6,1.22,1.295,Coat);S(k>0?.14:-.65,k>0?.65:-.14,1.2,2.45,1.25,1.305,Pane);Rooms::glaze(b.all.back(),41,1.7,1.2,3.4,Behind::Fixture,1,2.9);S(k>0?.0:-.03,k>0?.03:0.,.56,2.6,1.22,1.315,Dark);S(k*.1-.012,k*.1+.012,.95,1.5,1.3,1.35,Bronze);}S(-.7,.7,.3,.35,1.12,1.42,Rust);S(-.68,.68,.35,.36,1.14,1.4,Dark);S(-.12,.12,2.68,2.74,1.24,1.31,Lamp);}
        // Bogies: wheels with rims on the rails, frame, springs.
        for(double x:{-5.4,5.4}){b.box(x-1.35,x+1.35,.34,.46,-.98,.98,Dark);for(double w:{-.85,.85})for(int e:{-1,1}){across({x+w,.36,.72*e},.36,.05,Rust);across({x+w,.36,.78*e},.30,.03,Dark);across({x+w,.36,.86*e},.09,.06,Bronze);}for(int e:{-1,1}){b.box(x-1.2,x+1.2,.3,.42,e*.93-.04,e*.93+.04,Dark);for(int k=0;k<5;++k)b.drum(x,e*.95,.2+.05*k,.225+.05*k,.1,.1,k%2?Rust:Dark);}}
        for(int e:{-1,1}){
            X(e,7.,7.08,.55,2.78,-1.2,1.2,Dark);X(e,7.,8.3,.55,1.35,-1.25,1.25,Hull);X(e,7.,8.3,1.02,1.16,-1.262,1.262,Coat);                          // cab, its back wall
            {Solid& q=b.put(Box,{e*8.6,.95,0},{.36,.42,1.17},Hull);const double k=.12;q.u=P{sure::cos(k),-e*sure::sin(k),0};q.v=P{e*sure::sin(k),sure::cos(k),0};}X(e,8.55,8.98,1.0,1.14,-1.05,1.05,Coat);X(e,8.72,9.06,.52,.66,-1.12,1.12,Dark);
            for(int s:{-1,1}){b.rod({e*8.86,1.34,s*1.13},{e*8.42,2.8,s*1.1},.055,Hull);b.rod({e*8.83,1.36,s*1.06},{e*8.41,2.74,s*1.03},.025,Dark);b.rod({e*7.85,1.35,s*1.2},{e*7.85,2.8,s*1.2},.035,Hull);
                ahead({e*8.97,.86,s*.82},.17,.05,Dark);ahead({e*9.02,.86,s*.82},.145,.03,Bronze);b.put(Oval,{e*9.03,.86,s*.82},{.05,.12,.12},Lamp);X(e,8.9,9.,.70,.76,s>0?.42:-.66,s>0?.66:-.42,Coat);
                b.rod({e*8.86,1.42,s*.28},{e*8.6,2.28,s*.72},.012,Dark);b.rod({e*8.73,1.72,s*.62},{e*8.52,2.42,s*.62},.016,Dark);b.rod({e*8.5,2.3,s*1.2},{e*8.75,2.3,s*1.45},.015,Dark);b.box(e*8.75-.02,e*8.75+.02,1.95,2.35,s*1.45-.09,s*1.45+.09,Dark);}
            b.rod({e*8.87,1.37,-1.08},{e*8.87,1.37,1.08},.04,Dark);X(e,8.3,8.62,2.72,3.1,-.95,.95,Dark);X(e,8.6,8.64,2.78,3.06,-.85,.85,Dark);{double p=-.75;while(p<.7){const double w=d.of(.05,.13);X(e,8.63,8.655,2.84,2.84+d.of(.12,.17),p,p+w,Lamp);p+=w+(d.odds(.2)?.12:.035);}}       // destination board, letters of light
            X(e,8.05,8.5,.55,1.3,-1.,1.,Dark);{Solid& q=b.put(Box,{e*8.25,1.34,0},{.24,.02,.95},Plate);q.u=P{.97,-e*.24,0};q.v=P{e*.24,.97,0};}for(int i=0;i<7;++i)b.put(Oval,{e*8.16,1.40,-.6+.13*i},{.022,.02,.022},i%3?Lamp:Coat);b.rod({e*8.1,1.35,.45},{e*8.0,1.58,.45},.014,Bronze);b.put(Oval,{e*8.0,1.6,.45},{.035,.035,.035},Dark);b.person(e*7.62,.58,.1,Coat);
            X(e,8.7,9.32,.40,.50,-.07,.07,Rust);ahead({e*9.34,.45,0},.11,.05,Dark);X(e,9.3,9.44,.36,.54,-.035,.035,Rust);for(int s:{-1,1})b.tube({e*9.0,.50,s*.18},{e*9.32,.10,s*.26},{e*9.0,.50,s*.34},.018,s>0?Dark:Clay);
            for(int i=0;i<9;++i)X(e,8.62,8.8,.1,.36,-1.+.25*i-.02,-1.+.25*i+.02,Rust);X(e,8.6,8.82,.1,.15,-1.05,1.05,Rust);X(e,8.96,8.985,1.18,1.32,-.24,.24,Bone);X(e,8.985,8.99,1.21,1.29,-.15,-.03,Dark);X(e,8.985,8.99,1.21,1.29,.03,.13,Dark);
        }
        // Dirt thrown up by the wheels: dense at the sill, thinning upward. Shapes until the material can take a direction and a height.
        for(int i=0;i<90;++i){const int e=i%2?1:-1;const double u=d.of(0,1),y=.56+.42*u*u,x=(d.odds(.7)?[&]{const auto q0_=(d.odds(.5)?5.4:-5.4);return q0_+d.of(-1.8,1.8);}():d.of(-6.9,6.9));b.put(Oval,{x,y,e*1.252},{d.of(.05,.22)*(1.2-u),d.of(.03,.14)*(1.2-u),.004},i%3?Tuff:Rust);}
        b.box(-6.9,6.9,.55,.6,-1.256,1.256,Tuff);
        // Roof: machines, cable duct, folded arm of the current collector.
        b.box(-4.2,-1.8,3.28,3.62,-.7,.7,Plate);for(int i=0;i<9;++i)b.box(-4.1+.27*i,-4.05+.27*i,3.62,3.68,-.65,.65,Dark);b.box(-1.8,6.,3.28,3.36,-.12,.12,Dark);for(int s:{-1,1}){b.rod({1.,3.35,.45*s},{3.,3.9,.3*s},.03,Rust);b.rod({3.,3.9,.3*s},{1.4,4.5,.2*s},.025,Rust);b.drum(1.,.45*s,3.28,3.42,.07,.07,Bone);}b.rod({1.4,4.5,-.7},{1.4,4.5,.7},.025,Copper);}
        tram=lib.f.add(b.take());
        for(int e:{-1,1})for(int k:{-1,1}){b.box(.8*e-.05,.8*e+.05,0,3.2,.9*k-.012,.9*k+.012,Rust);b.box(.8*e-.012,.8*e+.012,0,3.2,.9*k-.05,.9*k+.05,Rust);}                                  // one storey of shaft: corner sections
        for(int k:{-1,1}){b.box(-.85,.85,3.06,3.2,.9*k-.04,.9*k+.04,Rust);b.rod({-.78,.06,.9*k},{.78,3.06,.9*k},.018,Dark);b.rod({.78,.06,.9*k+.02*k},{-.78,3.06,.9*k+.02*k},.018,Dark);b.drum(0,.9*k,1.5,1.62,.07,.05,Dark);for(double y:{.55,1.1})b.rod({-.78,y,.9*k},{.78,y,.9*k},.014,Dark);
            b.box(-.045,.045,0,3.2,.80*k-.006,.80*k+.006,Bronze);b.box(-.008,.008,0,3.2,.77*k-.03,.77*k+.03,Hull);b.box(-.07,.07,3.0,3.06,k>0?.8:-.9,k>0?.9:-.8,Dark);b.box(.66,.70,0,3.2,.37*k-.012,.37*k+.012,Bronze);}
        for(int e:{-1,1})b.box(.8*e-.04,.8*e+.04,3.06,3.2,-.9,.9,Rust);b.rod({.8,.1,-.85},{.8,3.05,.85},.018,Dark);for(double y:{.55,1.1})b.rod({.8,y,-.88},{.8,y,.88},.014,Dark);
        for(double y:{.12,.7,1.28})b.box(-.83,-.80,y,y+.05,-.62,.62,Bronze);for(int i=0;i<9;++i)b.rod({-.815,.14,-.6+.15*i},{-.815,1.3,-.6+.15*i},.008,Dark);b.box(-.87,-.80,1.05,1.3,.7,.82,Plate);b.drum(-.88,.76,1.18,1.2,.018,.018,Coat);b.rod({.74,0,-.8},{.74,3.2,-.8},.02,Dark);shaft=lib.f.add(b.take());
        b.box(-.68,.60,0,.09,-.70,.70,Dark);b.box(-.68,.60,2.22,2.30,-.70,.70,Dark);for(int k:{-1,1}){b.box(-.68,.60,.09,1.02,.68*k-.015,.68*k+.015,Plate);b.box(-.68,.60,1.02,1.07,.68*k-.03,.68*k+.03,Bronze);for(double x:{-.65,-.05,.57})b.box(x-.025,x+.025,1.07,2.22,.68*k-.02,.68*k+.02,Dark);b.box(-.06,.06,.1,.3,.70*k-.05,.70*k+.05,Dark);b.box(-.06,.06,2.0,2.2,.70*k-.05,.70*k+.05,Dark);}
        b.box(.57,.60,.09,2.22,-.68,.68,Timber);b.rod({.52,.98,-.6},{.52,.98,.6},.018,Bronze);b.box(.52,.57,1.1,1.55,.3,.5,Hull);for(int i=0;i<4;++i)for(int k:{0,1})b.put(Oval,{.515,1.17+.09*i,.36+.08*k},{.008,.022,.022},Bronze);b.box(-.66,.58,.09,.10,-.66,.66,Rust);Houses2::hood(b,{0,2.10,0},.06);
        for(int k:{-1,1})b.rod({-.3,2.3,.3*k},{0,2.72,0},.025,Rust),b.rod({.3,2.3,.3*k},{0,2.72,0},.025,Rust);b.box(-.09,.09,2.66,2.80,-.09,.09,Dark);cabin=lib.f.add(b.take());
        for(int e:{-1,1})b.box(.63,.73,0,1.75,.31*e-.025,.31*e+.025,Dark);for(double y:{0.,1.7})b.box(.63,.73,y,y+.06,-.33,.33,Dark);for(int i=0;i<11;++i)b.box(.615,.745,.07+.125*i,.18+.125*i,-.28,.28,i%4?Rust:Dark);b.box(.65,.71,1.75,1.86,-.06,.06,Bronze);weight=lib.f.add(b.take());
        for(int i=0;i<4;++i)b.rod({-.03+.06*(i%2),0,-.03+.06*(i/2)},{-.03+.06*(i%2),1,-.03+.06*(i/2)},.006,Dark);rope=lib.f.add(b.take());
        {const auto wheel=[&](double x,double y,double r){Solid& q=b.put(Cylinder,{x,y,0},{r,.05,r},Rust);q.v={0,0,1};q.u={1,0,0};q.w={0,-1,0};for(int k:{-1,1}){Solid& p=b.put(Cylinder,{x,y,.06*k},{r+.025,.012,r+.025},Dark);p.v={0,0,1};p.u={1,0,0};p.w={0,-1,0};}};wheel(.34,.62,.34);b.rod({.34,.62,-.5},{.34,.62,.5},.035,Bronze);}
        for(int k:{-1,1}){b.box(-.9,.9,0,.14,.45*k-.06,.45*k+.06,Rust);b.box(.24,.44,.14,.7,.45*k-.05,.45*k+.05,Dark);}b.put(Cylinder,{.34,.62,.72},{.2,.2,.2},Copper).v={0,0,1};{Solid& q=b.all.back();q.u={1,0,0};q.w={0,-1,0};}b.box(-.8,-.35,.14,.9,-.5,.1,Plate);b.box(-.95,.95,1.35,1.41,-1.05,1.05,Plate);for(int e:{-1,1})for(int k:{-1,1})b.box(.86*e-.03,.86*e+.03,0,1.35,.95*k-.03,.95*k+.03,Rust);winch=lib.f.add(b.take());
        for(int v=0;v<3;++v){Dice q(700+v);frame(b,q,9.5-v,3.2,0,v==1?36:v==2?17:26);for(int e:{-1,1})for(double y:{3.,14.})b.rod({e*(8.5-v),y,3.},{e*(8.5-v),y+6,9.},.28,Rust);hang[v]=lib.f.add(b.take());}
        // A landing deck 18 m wide, 16 m out, on two raking struts; a ship on it, a lit edge.
        b.box(-9,9,-1.1,0,-16,.5,Rust);b.box(-8.8,8.8,0,.1,-15.8,0,Dark);for(int e:{-1,1}){b.rod({e*7.,-1,-13},{e*7.,-13,.3},.55,Rust);b.box(e*8.8-.1,e*8.8+.1,0,1.1,-15.8,0,Bronze);}edge(b,-9,9,-.3,-16.02,0);b.place(lib.shuttle,{0,2.9,-8.5},.25,.62,.62,.62);b.box(-2.4,2.4,0,3.6,-.2,.3,Plate);b.box(-1.8,1.8,.1,3.,-.3,-.18,Rust);for(int i=0;i<7;++i)b.box(-1.8,1.8,.12+.41*i,.17+.41*i,-.35,-.3,Dark);for(int e:{-1,1}){b.box(e*.8-.32,e*.8+.32,1.4,1.95,-.33,-.28,Pane);Rooms::glaze(b.all.back(),70,1.7+e*.8,1.57,3.4,Behind::Hall,1,2.9);for(int k:{-1,1}){b.box(e*.8-.38,e*.8+.38,1.675+.3*k-.03,1.675+.3*k+.03,-.38,-.28,Bronze);b.box(e*.8+.35*k-.03,e*.8+.35*k+.03,1.4,1.95,-.38,-.28,Bronze);}}b.box(-.03,.03,.1,3.,-.37,-.3,Dark);pad=lib.f.add(b.take());
        for(int j=0;j<12;++j){b.box(-1.5,1.5,4*j,4*j+.35,-1.4,.6,Dark);b.box(-1.5,1.5,4*j+.35,4*j+3.4,0,.1,j%4==2?Workpane:Pane);Rooms::glaze(b.all.back(),100+j,1.5,1.525,3.,j%4==2?Rooms::Craft:j%4==0?Rooms::Living:j%4==1?Rooms::Kitchen:Rooms::Study,1,3.05);b.box(-1.5,1.5,4*j+3.4,4*j+4,-.5,.6,Bronze);for(double x:{-1.46,-.5,.5,1.46})b.box(x-.03,x+.03,4*j+.35,4*j+3.4,-.09,.02,Dark);b.box(-1.5,1.5,4*j+1.3,4*j+1.35,-.07,.02,Dark);}strip=lib.f.add(b.take());
        for(int i=0;i<5;++i){const double r=2.6+.62*i;Solid& q=b.put(Arch,{0,0,-.7*i},{r+.35,r+.35,.42},i%2?Rust:Dark);const double v[8]={0,0,r/(r+.35),r/(r+.35),0,0,1,1};std::copy(v,v+8,q.s);}{Solid& q=b.put(Cylinder,{0,0,.2},{2.7,.2,2.7},Dark);q.v={0,0,1};q.u={1,0,0};q.w={0,-1,0};}engine=lib.f.add(b.take());
        // Streets, only the ground: 16 x 4 m for feet, 24 x 10 m with rails. What lives on them stands apart (life), so nobody is stretched with the width.
        for(int c=0;c<2;++c){const double l=Town::piece[c]/2,h=Town::lane[c]/2;b.box(-l,l,-.4,0,-h,h,Slab);if(c){for(int e:{-1,1}){b.box(-l,l,0,.14,e>0?h-1.8:-h,e>0?h:-h+1.8,Slab);b.box(-l,l,0,.16,e*(h-1.8)-.09,e*(h-1.8)+.09,Granite);b.box(-l,l,0,.012,e*(h-2.05)-.12,e*(h-2.05)+.12,Dark);for(int k:{-1,1})b.box(-l,l,0,.02,e*1.6+.72*k-.035,e*1.6+.72*k+.035,Rust);b.box(-l,l,0,.008,e*1.6-1.05,e*1.6+1.05,Granite);}for(int i=0;i<3;++i)b.drum(-8+8*i,.0,0,.015,.38,.38,Rust);}
            else{b.box(-l,l,0,.01,-.13,.13,Dark);for(int e:{-1,1})b.box(-l,l,0,.03,e*.2-.06,e*.2+.06,Granite);for(int i=0;i<4;++i)b.box(-l+2+4*i,-l+2.7+4*i,0,.035,-.16,.16,Rust);for(int e:{-1,1})for(int i=0;i<16;++i)if(d.odds(.6)){const P q0_{d.of(-l,l),.02,e*(h-d.of(0,.12))};b.put(Oval,q0_,{d.of(.08,.3),d.of(.05,.2),d.of(.06,.14)},Leaf);}}slab[c]=lib.f.add(b.take());}
        for(int v=0;v<11;++v){const auto who=[&](int i){return i%4==0?Coat:i%4==1?Hull:i%4==2?Dark:Cloth;};
            if(v<2)for(int i=0;i<4-v;++i)b.person(.62*sure::cos(i*6.28/(4-v)+v)+d.of(-.12,.12),0,.62*sure::sin(i*6.28/(4-v)+v),who(i+v));
            if(v==2){b.person(-.35,0,.1,Hull);b.person(.4,0,-.1,Coat);}if(v==3)b.person(0,0,0,Dark);
            if(v==4){b.person(-1.3,0,0,Cloth);b.box(-.8,.8,.55,.65,-.45,.45,Timber);for(int e:{-1,1}){Solid& q=b.put(Cylinder,{.1,.42,.5*e},{.42,.04,.42},Dark);q.v={0,0,1};q.u={1,0,0};q.w={0,-1,0};b.rod({-.8,.6,.3*e},{-1.35,.95,.25*e},.025,Timber);}b.box(-.6,0,.65,1.1,-.35,.3,Plate);b.box(.05,.65,.65,.95,-.35,.35,Saffron);for(int i=0;i<4;++i)b.put(Oval,{-.5+.13*i,1.2,0},{.1,.1,.12},Coat);}
            if(v==5){b.box(-1.7,1.7,0,.48,-.6,.6,Bone);b.bed(-1.55,1.55,.49,-.45,.45,.6,9,.6,.8);b.place(lib.tree[1],{.3,.4,0},d.of(0,6),.42,.46,.42);for(int i=0;i<9;++i){const P q0_{d.of(-1.4,1.4),.6,d.of(-.4,.4)};b.put(Oval,q0_,{d.of(.15,.35),d.of(.1,.3),.2},Leaf);}b.box(-1.6,1.6,.4,.47,-1.05,-.62,Timber);b.person(-.9,-.42,-.85,Hull);b.person(-.2,-.42,-.85,Cloth);}
            if(v==6){for(int q:{-1,1})for(int j:{-1,1})b.rod({1.2*q,0,.85*j},{1.2*q,2.5-.14*j,.85*j},.035,Dark);b.loft(2.4,2.62,{0,0,1.6,1.25},{0,.1,1.5,.9},Cloth);b.box(-1.15,1.15,0,.9,-.45,.35,Plate);b.box(-1.25,1.25,.9,.95,-.6,.4,Timber);for(int i=0;i<9;++i)b.put(Oval,{-1.05+.26*i,1.02,-.25},{.12,.1,.18},i/3==0?Coat:i/3==1?Leaf:Saffron);b.drum(.7,.15,.95,1.3,.2,.2,Copper);b.person(0,0,.75,Coat);b.person(-.7,0,-1.1,Hull);b.person(.5,0,-1.15,Dark);Houses2::hood(b,{0,2.13,-.6},.075,Copper);b.rod({0,2.5,-.6},{0,2.25,-.6},.01,Dark);}
            if(v==7){for(int i=0;i<4;++i)b.box(-1.+.62*(i%3),-.45+.62*(i%3),(i/3)*.5,.46+(i/3)*.5,-.3,.28,i%3==0?Plate:i%3==1?Timber:Clay);b.drum(1.1,.1,0,.9,.28,.28,Copper);b.person(.4,0,-.8,Cloth);}
            if(v==8){for(int k=0;k<2;++k){const double x=-1.+2*k;b.drum(x,0,.68,.74,.5,.5,Timber);b.drum(x,0,0,.68,.05,.05,Dark);for(int q=0;q<3;++q)b.person(x+.78*sure::cos(q*2.1+k),-.35,.78*sure::sin(q*2.1+k),who(q+k));}b.rod({0,0,0},{0,2.7,0},.04,Bronze);b.loft(2.45,2.85,{0,0,1.9,1.5,.8},{0,0,.15,.15},Cloth);}
            if(v==9){b.box(-1.2,1.2,0,.6,-.5,.5,Clay);b.bed(-1.1,1.1,.6,-.4,.4,.6,5,.6,.8);for(int i=0;i<16;++i){const P q0_{d.of(-1.1,1.1),.6+d.of(.1,1.1),d.of(-.4,.4)};const P q1_{d.of(.15,.4),d.of(.2,.45),d.of(.15,.35)};b.put(Oval,q0_,q1_,Leaf,d.of(0,3));}}
            if(v==10){b.drum(0,0,0,5.2,.09,.09,Dark);b.box(-.7,.7,4.6,4.7,-.05,.05,Bronze);for(int e:{-1,1})Houses2::hood(b,{.65*e,4.4,0},.1);b.box(-.05,.05,2.6,4.2,-.75,-.1,Plate);b.box(-.05,.05,3.1,3.9,.1,.6,Indigo);b.box(-.3,.3,0,.35,-.3,.3,Granite);}
            prop[v]=lib.f.add(b.take());}
        // Houses round a court and houses over a way. Last of all, so that everything before stays what it was.
        Dice x(seed*97+3);const auto keep_=[&](House&& h){type.push_back(std::move(h));{const size_t was_=lib.f.part.size();lib.f.freeBeds(type.back().part);lib.later+=int(lib.f.part.size()-was_);}which[type.back().part]=int(type.size())-1;};
        yards=int(type.size());for(int s=0;s<2;++s)for(int c=0;c<2;++c)for(int w=0;w<3;++w)for(int f=0;f<4;++f){Houses2& from=c?(s?lateClad:oldClad):(s?late:old);from.homely=(w+f)%2;keep_(from.make(b,x,yardWide[w],14,f+1,0,false,1));}
        gates=int(type.size());for(int s=0;s<2;++s)for(int c=0;c<2;++c)for(int w=0;w<2;++w)for(int g=0;g<2;++g)for(int f=0;f<3;++f){Houses2& from=c?(s?lateClad:oldClad):(s?late:old);from.homely=true;keep_(from.make(b,x,gateWide[w],10,f+2,1,false,2,gateHigh[g]));}
        // Uses for empty roofs: their parts come last of all, the free areas are looked for once per type. Roofs that are a street stay bare.
        roofs=std::make_shared<Roofs>(l);for(size_t i=0;i<type.size();++i){const Step& q=type[i].step.front();roofs->add(l.f,type[i].part,q.x0,q.x1,q.z0,q.z1,int(i)<yards&&i%4==3);}
    }
    int put(Build& b,Dice& d,P p,double spin,double w,double dep,double low,double h,int epoch,int frame,int street,const Town& feet,const double* corner=nullptr,int want=-1,int use=-1,double free=0,int form=-1,double pass=0,const P* town=nullptr,double turn=0)const{const P q_=town?*town:p;const int id_=int(Dice(d).next()&0x3fffffff);      // town: the house's place in the city, for what changes from quarter to quarter
        const double n=std::max(1.,(h-.8)/Houses2::storey);int k=0,f=0;for(int i=1;i<W;++i)if(std::abs(sure::log(w/wide[i]))<std::abs(sure::log(w/wide[k])))k=i;for(int i=1;i<F;++i)if(std::abs(sure::log(n/floors[i]))<std::abs(sure::log(n/floors[f])))f=i;
        const int s=epoch<3?d.odds(.12):d.odds(epoch<4?.5:.85),mode=street==4?3:street==3?2:street==2?1:0;
        const double m=std::clamp((skin::noise(q_.x/64+31,q_.z/64+57,unsigned(s))-.5)*2.1+.5+d.of(-.09,.09),0.,1.);int dress=s?(m<.52?13:m<.80?15:10):m<.17?13:m<.32?10:m<.46?14:m<.60?12:m<.72?11:m<.86?15:14;
        const bool sheets=dress==13;if(sheets)dress=20+std::clamp(int((skin::noise(q_.x/90+7,q_.z/90+19,71)-.5)*7+2.5+d.of(-.8,.8)),0,4)+5*int(4.999*skin::rnd(id_,id_>>8,79));else dress=100+wallSet(q_.x,q_.z,s,id_);const auto below=[](int k_){return k_>=100?k_+60:k_;};                      // neighbours tend to the same family of colour
        const int by_dice=int(d.of(0,1.999));Dice o(Dice(d).next());const double lot_=o.of(0,1);int shape=form>=0?form:mode==0&&w>=9&&dep>=12&&h<15&&lot_<.36?2:mode!=3&&w>=12&&h>=6.5&&h<24&&lot_>.6?1:0;if(shape==2&&(w<8.5||dep<11.5||mode==3))shape=0;if(shape==1&&(w<10.5||mode==3))shape=0;
        const auto near_=[](double v,const double* a,int m_){int r=0;for(int i=1;i<m_;++i)if(std::abs(sure::log(v/a[i]))<std::abs(sure::log(v/a[r])))r=i;return r;};const double C_=sure::cos(spin),E_=sure::sin(spin);const P front_=p-P{E_,0,C_}*(dep/2),along{C_,0,-E_};
        if(shape==3){       // over a way: two sides on the ground, nothing under the vault
            const int gw=near_(w,gateWide,2),gh=pass<=3.4?0:1;int best=0;double miss=1e9;for(int i=0;i<3;++i){const double r=std::abs(sure::log(h/type[size_t(gates+(((s*2+sheets)*2+gw)*2+gh)*3+i)].top));if(r<miss)miss=r,best=i;}
            const House& g=type[size_t(gates+(((s*2+sheets)*2+gw)*2+gh)*3+best)];b.place(g.part,front_,spin,w/gateWide[gw],std::max(std::clamp(h/(g.top+.3),.8,1.4),pass/(gateHigh[gh]-1.)),dep/10,unsigned(d.next()));b.copies.back().dress=dress;
            const double k_=w/gateWide[gw],pier=(gateWide[gw]/2-std::min(2.2,gateWide[gw]*.3))*k_,drop_=p.y-low;if(drop_>.1)for(int e_:{-1,1}){b.place(feet.foot[0],P{front_.x,low,front_.z}+along*(e_*(w-pier)/2),spin,pier,drop_+.02,dep,unsigned(d.next()));b.copies.back().dress=below(dress);}return -1;}
        struct Placed{size_t type;P at;double x,y,z;};Placed side_house{type.size(),{0,0,0},1,1,1};double w0=w,h0=h,dep0=dep;P f0=front_;if(shape==1){const double narrow=std::clamp(w*o.of(.28,.4),4.4,6.6);w0=w-narrow;const int side_=o.odds(.5)?1:-1;f0=front_+along*(-side_*narrow/2);h0=std::max(4.1,h*o.of(.5,.72));
            const double h1=std::min(h+3.4,h*o.of(1.05,1.3)),n1=std::max(1.,(h1-.8)/Houses2::storey);const int k1=near_(narrow,wide,W),f1=near_(n1,floors,F);const bool plain_=o.odds(.75);const int was_=plain_?(o.odds(.4)?14:o.odds(.5)?10:o.odds(.5)?15:12):20+int(o.of(0,4.999)),other=plain_?100+wallSet(q_.x,q_.z,s,id_,1):was_;
            size_t side_type=0;const House& t=type[side_type=size_t(at(s,k1,f1,(plain_?0:2)+int(o.of(0,1.999)),mode))];side_house={side_type,front_+along*(side_*w0/2),narrow/wide[k1],std::clamp(h1/(t.top+.3),.8,1.35),dep/deep(k1)};b.place(t.part,front_+along*(side_*w0/2),spin,narrow/wide[k1],std::clamp(h1/(t.top+.3),.8,1.35),dep/deep(k1),unsigned(o.next()));b.copies.back().dress=other;}
        const size_t main_=b.copies.size();if(shape==1){const double n0=std::max(1.,(h0-.8)/Houses2::storey);k=near_(w0,wide,W);f=near_(n0,floors,F);}
        const int yard=shape==2?yards+((s*2+sheets)*3+near_(w,yardWide,3))*4+std::clamp(int(std::lround(n)),1,4)-1:-1;
        const House& q=type[size_t(yard>=0?yard:at(s,k,f,(sheets?2:0)+(use<0?by_dice:use==0),mode))];const double typeWide=yard>=0?yardWide[near_(w,yardWide,3)]:wide[k],typeDeep=yard>=0?14:deep(k);
        const double c=sure::cos(spin),e=sure::sin(spin);const P in{e,0,c},front=p-in*(dep/2);b.place(q.part,f0,spin,w0/typeWide,std::clamp(h0/(q.top+.3),.8,1.35),dep0/typeDeep,unsigned(d.next()));
        b.copies.back().dress=dress;if(shape==1)std::swap(b.copies[main_],b.copies[main_-1]);      // the house with the lot's door comes first
        roofs->put(b,size_t(&q-type.data()),f0,spin,w0/typeWide,std::clamp(h0/(q.top+.3),.8,1.35),dep0/typeDeep,unsigned(id_),turn);roofs->put(b,side_house.type,side_house.at,spin,side_house.x,side_house.y,side_house.z,unsigned(id_)^0x5a5au,turn);
        const double drop=p.y-low;if(drop<=.4)return -1;if(drop<=(want==Bases::Pilotis||(want<0&&frame>3&&d.odds(.4))?1.4:3.)){b.place(feet.foot[0],{front.x,low,front.z},spin,w,drop+.02,dep,unsigned(d.next()));b.copies.back().dress=below(dress);return -1;}
        // More than 3 m above the ground: an open base (base.hpp). Built from the lot alone, in the house's own frame.
        const size_t first=b.copies.size();const P at_=b.at;const double yaw_=b.yaw;b.at=at_+b.turn(front);b.yaw=yaw_+spin;
        const auto body=[&](P q_,double turn_,double W_,double D_,double H_){int k_=0,f_=0;for(int i=1;i<W;++i)if(std::abs(sure::log(W_/wide[i]))<std::abs(sure::log(W_/wide[k_])))k_=i;double best=1e9;for(int i=0;i<F;++i){const double r=std::abs(sure::log(H_/(type[size_t(at(s,k_,i,0,3))].top+.3)));if(r<best)best=r,f_=i;}if(best>.33)return false;
            const House& t=type[size_t(at(s,k_,f_,(sheets?2:0)+int(d.of(0,1.999)),3))];b.place(t.part,q_,turn_,W_/wide[k_],H_/(t.top+.3),D_/deep(k_),unsigned(d.next()));return true;};
        if(want<0)want=frame==1||frame==3?(d.odds(.7)?Bases::Arcade:Bases::Terraces):frame>3?(drop<=3.?int(Bases::Pilotis):[&]{const double r=d.of(0,1);return frame==4?(r<.52?int(Bases::Steps):r<.76?int(Bases::Arcade):r<.90?int(Bases::Terraces):int(Bases::Pilotis)):r<.65?int(Bases::Arcade):r<.82?int(Bases::Massive):int(Bases::Pilotis);}()/* 4: steep slope, no flood; 5: the ground below it floods, so nobody lives down there; 6: the same with water right before it */):-1;const int made=bases.put(b,d,w,dep,drop,corner,s==0,want,body,h,free);b.at=at_;b.yaw=yaw_;for(size_t i=first;i<b.copies.size();++i)b.copies[i].dress=which.count(b.copies[i].part)?dress:below(dress);return made;
    }
    void posts(Build& b,const std::vector<std::vector<double>>& all,double ox,double oy,double oz)const{for(const auto& r:all){b.rod({r[0]-ox,r[3]-oy-1,r[1]-oz},{r[0]-ox,r[4]-oy,r[1]-oz},r[2],Rust);b.drum(r[0]-ox,r[1]-oz,r[3]-oy-1,r[3]-oy+.8,r[2]*1.7,r[2]*1.7,Granite);b.drum(r[0]-ox,r[1]-oz,r[4]-oy-.8,r[4]-oy,r[2]*1.5,r[2]*1.5,Rust);}}
    // Body on posts over old houses: a steel frame, capsules pushed in, gaps used as gardens and yards. b.at, b.yaw: middle and axis.
    void frame(Build& b,Dice& d,double X,double Z,double y0,double y1)const{
        for(int e:{-1,1}){b.box(-X,X,y0-.5,y0+.1,e*(Z-.15)-.15,e*(Z-.15)+.15,Rust);b.box(e*(X-.15)-.15,e*(X-.15)+.15,y0-.5,y0+.1,-Z,Z,Rust);}b.box(-X+.1,X-.1,y0-.12,y0,-Z+.1,Z-.1,Dark);
        for(int i=0;i<int(X/1.2);++i){const double x=-X+1+2.4*i;b.box(x-.08,x+.08,y0-.45,y0-.12,-Z+.2,Z-.2,Rust);}for(int i=0;i<4;++i){const double z=-Z*.5+.34*i;b.rod({-X+.2,y0-.62,z},{X-.2,y0-.62,z},.08+.03*(i%2),i%2?Copper:Dark);}
        for(int e:{-1,1})edge(b,-X,X,y0-.3,e*(Z+.02),e>0?M_PI:0);                         // light along both lower edges
        const int nx=std::max(1,int(std::lround(2*X/6.3))),nz=std::max(1,int(std::lround(2*Z/3.4))),ny=std::max(1,int((y1-y0)/3.2));const double sx=2*X/nx,sz=2*Z/nz,sy=(y1-y0)/ny;
        for(int j=0;j<=ny;++j)for(int i=0;i<=nx;++i)for(int e:{-1,1})if(j<ny){const double x=std::clamp(-X+sx*i,-X+.12,X-.12);b.box(x-.1,x+.1,y0+sy*j,y0+sy*(j+1),e*(Z-.1)-.1,e*(Z-.1)+.1,Rust);}
        for(int j=1;j<=ny;++j)for(int e:{-1,1})b.box(-X,X,y0+sy*j-.2,y0+sy*j,e*(Z-.1)-.12,e*(Z-.1)+.12,Rust);
        for(int j=0;j<ny;++j)for(int i=0;i<nx;++i)for(int k=0;k<nz;++k){const double x=-X+sx*(i+.5),z=-Z+sz*(k+.5);
            if(d.odds(j?.66:.8)){const auto q0_=old.pod[Houses2::pick(d)];const P q1_{x+d.of(-.12,.12),y0+sy*j+.26,z+(k*2<nz?-1.5:1.5)*sz/3.4+(k==0?-1:k==nz-1?1:0)*d.of(-.5,.55)};b.place(q0_,q1_,k*2<nz?0:M_PI,sx/6.3,sy/3.45,sz/3.4,unsigned(d.next()));}
            else{b.box(x-sx/2,x+sx/2,y0+sy*j,y0+sy*j+.12,z-sz/2,z+sz/2,Dark);b.bed(x-sx/2+.4,x+sx/2-.4,y0+sy*j+.6,z-sz/2+.3,z,.45,2.6,.6,.8,true);b.box(x-sx/2+.3,x+sx/2-.3,y0+sy*j+.12,y0+sy*j+.58,z-sz/2+.2,z+.1,Copper);b.place(old.folk,{x,y0+sy*j+.12,z+.9},d.of(0,6));}}
        for(int i=0;i<2+int(X/6);++i){const double x=d.of(-X+1,X-1),z=d.of(-Z+1,Z-1);b.place(i%3==0?old.tank:i%3==1?old.mast:old.intake,{x,y1+(i%3==2?.6:0),z},d.of(0,6),1,1,1);}
        for(int e:{-1,1})if(d.odds(.6))b.place(old.sign[int(d.of(0,4.999))],{e*(X-1),y0+.3,-Z},0,1.4,std::clamp((y1-y0)/5,1.,2.4),1.5);
        lift(b,d,X+.9,y0,y0+sy*ny,sy);
    }
    // Outside lift beside a frame: floors at y0, y0+step, ...; the weight hangs as high as the cabin stands low.
    void lift(Build& b,Dice& d,double x,double y0,double y1,double step)const{
        const int n=std::max(1,int(std::lround((y1-y0)/step)))+1;for(int i=0;i<n;++i)b.place(shaft,{x,y0+step*i,0},0,1,step/3.2,1);const double top=y0+step*n,at=y0+step*int(d.of(0,n-.01)),low=std::max(y0+.1,top-1.9-(at-y0));
        b.place(cabin,{x,at,0});b.place(weight,{x,low,0});b.place(winch,{x,top,0});b.place(rope,{x,at+2.78,0},0,1,std::max(.1,top+.6-at-2.78),1);b.place(rope,{x+.68,low+1.84,0},0,1,std::max(.1,top+.6-low-1.84),1);b.box(x-.9,x+.9,y0-.16,y0,-1.,1.,Dark);
    }
    // Bridge over a lane, X along its way: hull ribs, a membrane, a rail; lamps under it.
    void bridge(Build& b,Dice& d,double X,double Z,double y0,double y1)const{
        b.box(-X,X,y0,y0+.3,-Z,Z,Rust);b.box(-X,X,y0+.3,y0+.36,-Z+.1,Z-.1,Timber);const double h=std::clamp(y1-y0,2.6,6.);const int n=std::max(2,int(X/1.1));
        for(int i=0;i<=n;++i){const double x=-X+2*X*i/n;for(int e:{-1,1})b.rod({x,y0+.3,e*(Z-.06)},{x,y0+h*.8,e*(Z-.06)},.05,Dark);b.rod({x,y0+h*.8,-Z+.06},{x,y0+h,0},.05,Dark);b.rod({x,y0+h*.8,Z-.06},{x,y0+h,0},.05,Dark);}
        for(int e:{-1,1}){b.box(-X,X,y0+1.3,y0+1.38,e*(Z-.05)-.04,e*(Z-.05)+.04,Bronze);b.box(-X,X,y0+.36,y0+1.25,e*(Z-.05)-.02,e*(Z-.05)+.02,d.odds(.5)?Hull:Copper);Solid& c=b.put(Box,{0,y0+h*.9+.05,e*Z*.5},{X+.3,.02,Z*.56},Cloth);const double a=h*.2/sure::hypot(h*.2,Z);c.v=b.turn({0,std::sqrt(1-a*a),e*a});c.w=b.turn({0,-e*a,std::sqrt(1-a*a)});c.u=b.turn({1,0,0});}
        edge(b,-X,X,y0-.02,-Z,0);for(int i=0;i<2;++i)b.rod({-X,y0-.2,-.3+.5*i},{X,y0-.2,-.3+.5*i},.09,i?Copper:Dark);
    }
    // Capsules stacked on an old roof, each a little out of line, a ladder shaft beside them.
    void stack(Build& b,Dice& d,double X,double Z,double y0,double y1)const{
        const int ny=std::max(1,int(std::lround((y1-y0)/3.3)));const double sy=(y1-y0)/ny;for(int j=0;j<ny;++j){const int nz=std::max(1,int(std::lround(2*Z/3.3)));for(int k=0;k<nz;++k){const auto q0_=old.pod[Houses2::pick(d)];const P q1_{d.of(-.35,.35)*std::min(1.,X/3),y0+sy*j+.2,-Z+2*Z*(k+.5)/nz-1.5*2*Z/nz/3.1};b.place(q0_,q1_,0,2*X/5.9,sy/3.4,2*Z/nz/3.1,unsigned(d.next()));}}
        for(int e:{-1,1})for(int k:{-1,1})b.box(e*X-.09,e*X+.09,y0-.3,y1+.2,k*Z-.09,k*Z+.09,Rust);{const auto q0_=d.odds(.5)?old.mast:old.tank;b.place(q0_,{X*.4,y1+.1,0},d.of(0,6),.8,.8,.8);}b.rod({-X-.15,y0-3,Z*.5},{-X-.15,y1+1,Z*.5},.09,Copper);
    }
};
}
