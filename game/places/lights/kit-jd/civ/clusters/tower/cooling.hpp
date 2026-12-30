#pragma once
// cooling.hpp: the cooling tower of the town's heat and power works, set in brick and stone. std::vector<civ::Copy> c=civ::coolingTower(kit,seed); origin = middle of the paved base, y up, metres: put it cooling::Base = 4.2 m ABOVE the ground (the plinth goes 4 m into it). +x looks to the water.
// Mouth: centre (0,64,0), axis (0,1,0), clear width 30 m; open inside from the basin to the mouth. Tower 50 m across, plinth 62 m, twin stairs along its wall at +z and -z (to 33 m, x -10 to 10), pump house on a platform 14 m wide and pipes along +x out to 55 m.
#include <cmath>
#include "../works-sure.hpp"
#include <vector>
#include "../../structure/house_at.hpp"
#include "plume.hpp"
namespace civ {
namespace cooling {
constexpr double Base=4.2;                                          // plinth over the ground: 2213.09 + 4.2 = 2217.29, over the plan's flood rule of 5 m above the lake (2216.7; an assumption, no level is known)
constexpr double Top=64,Mouth=15,Lift=8.6;                          // Lift: height of the open arches where the air goes in
inline double inner(double y){const double q=(y-47)/38.;return 13.9*std::sqrt(1+.86*q*q)+(y>47?(y-47)/17.*(Mouth-13.9*std::sqrt(1+.86*(17./38)*(17./38))):0);}      // clear radius: narrowest at 47 m
inline double thick(double y){return 1.5-.95*std::min(1.,y/50);}
}
inline std::vector<Copy> coolingTower(HouseKit& kit,unsigned seed=1){
    using namespace cooling;
    Build b;
    Dice d(seed*2654435761ull+17);
    const auto spot=[](double r,double a,double y){return P{r*worksure::cos(a),y,r*worksure::sin(a)};};
    const auto turned=[&](P c,double a,P half,int mat,double lean=0){     // a box whose u runs round the tower and w points outwards; lean: the wall's slope outwards per metre of height
        Solid& s=b.put(Box,c,half,mat);
        s.u=P{-worksure::sin(a),0,worksure::cos(a)};
        s.v=P{worksure::cos(a)*lean,1,worksure::sin(a)*lean}.unit();
        s.w=s.u.cross(s.v);
    };
    // the shell, in courses of set stones; each course has open joints and is a little out of true
    const int rows=46;
    for(int j=0;j<rows;++j){
        const double y0=Lift+(Top-.9-Lift)*j/rows,y1=Lift+(Top-.9-Lift)*(j+1)/rows,y=(y0+y1)/2,r=inner(y),t=thick(y),lean=(inner(y1)-inner(y0))/(y1-y0);
        const bool band=j%9==4;
        const int n=48;
        for(int i=0;i<n;++i){
            const double a=2*M_PI*(i+(j%2)*.5)/n,h=(r+t)*worksure::tan(M_PI/n);
            const double out=band?.16:d.of(0,.05);
            const bool wet=worksure::sin(a*5+1.3)+.6*worksure::sin(a*13)>.95&&j>rows*.45+6*worksure::sin(a*9);      // the vapour has darkened the upper courses in long tongues
            turned(spot(r+(t+out)/2,a,y),a,{h-.012,(y1-y0)/2-.012,(t+out)/2},band?int(Granite):wet?int(Cast):d.odds(.05)?int(Clay):d.odds(.07)?int(Quarry):int(Brick),lean);
        }
    }
    for(int i=0;i<40;++i){                                           // the lip
        const double a=2*M_PI*(i+.5)/40,h=(Mouth+1.05)*worksure::tan(M_PI/40);
        turned(spot(Mouth+.55,a,Top-.45),a,{h-.01,.45,.5},i%5?Granite:Pale);
    }
    // sixteen piers with arches between them carry the shell; the air goes in below
    const int piers=16;
    const double foot=inner(Lift)+thick(Lift)/2;
    for(int i=0;i<piers;++i){
        const double a=2*M_PI*i/piers,m=a+M_PI/piers;
        for(int k=0;k<7;++k){
            const double y0=-4+(k?4+.9*(k-1):0),y1=k?.9*k:0,g=k==0?.35:.05*(6-k)/6.;
            turned(spot(foot+.3,a,(y0+y1)/2),a,{1.15+g,(y1-y0)/2-.008,1.35+g},k%3==1?Granite:Quarry);
        }
        turned(spot(foot+.3,a,5.55),a,{1.35,.15,1.55},Pale);
        const double span=foot*worksure::sin(M_PI/piers);
        const P c=spot(foot*worksure::cos(M_PI/piers)+.05,m,0);
        b.arch(c.x,c.z,5.7,Lift+.35,span,1.05,span-1.1,2.35,Kit::Rise,Quarry,M_PI/2-m);
        if(i%2==0){
            const P l=spot(foot+2.4,a,4.6);
            Houses2::hood(b,l,.16,Copper);
            b.rod(l+P{0,.16,0},spot(foot+1.5,a,5.1),.035,Dark);
        }
    }
    b.ring(0,0,Lift-.05,Lift+.5,foot+1.25,foot+1.25,2.3,Granite);
    // below: the basin, and slats the warm water runs over
    b.ring(0,0,-4,.9,24.9,24.9,.7,Quarry);
    b.ring(0,0,.9,1.05,25.05,25.05,1.,Granite);
    b.drum(0,0,-4,-.4,24.3,24.3,Cast);
    for(int j=0;j<4;++j)for(double x=-18;x<=18;x+=1.2){
        const double z=std::sqrt(std::max(0.,19.*19-x*x));
        b.box(x-.05,x+.05,5.6+.75*j,5.95+.75*j,-z,z,Timber);
    }
    for(double x:{-14.,-7.,0.,7.,14.})for(double z:{-12.,-4.,4.,12.})if(worksure::hypot(x,z)<18.5)b.box(x-.16,x+.16,-.4,8.3,z-.16,z+.16,Timber);
    // a stair round the outside up to a gallery under the lip; iron, on brackets
    double a=.4,y=0;
    const double gallery=56.6;
    int k=0;
    while(y<gallery-.01){
        const double r=std::max(inner(std::max(y,Lift))+thick(y),y<Lift+.6?foot+1.75:0.)+.95,da=.29/r;
        y=std::min(gallery,y+.17);
        a+=da;
        turned(spot(r,a,y-.03),a,{.17,.03,.6},Dark);
        if(k%5==0){
            b.rod(spot(r+.56,a,y),spot(r+.56,a,y+1.05),.02,Dark);
            const double later=inner(std::max(std::min(gallery,y+.85),Lift))+thick(y+.85)+.95,q=std::max(later,y+.85<Lift+.6?foot+2.7:0.);
            b.rod(spot(r+.56,a,y+1.05),spot(q+.56,a+da*5,std::min(gallery,y+.85)+1.05),.025,Bronze);
        }
        if(k%14==7)b.rod(spot(r+.4,a,y-.08),spot(r-.95,a,y-1.1),.06,Rust);
        if(k%60==30){
            const P l=spot(r-.55,a,y+2.5);
            Houses2::hood(b,l,.13,Copper);
            b.rod(l+P{0,.13,0},spot(r-1.05,a,y+2.8),.025,Dark);
        }
        ++k;
    }
    {
        const double r=inner(gallery)+thick(gallery);
        b.ring(0,0,gallery-.14,gallery,r+1.6,r+1.6,1.62,Dark);
        for(int i=0;i<48;++i){
            const double p=2*M_PI*i/48,q=2*M_PI*(i+1)/48;
            b.rod(spot(r+1.52,p,gallery),spot(r+1.52,p,gallery+1.05),.022,Dark);
            b.rod(spot(r+1.52,p,gallery+1.05),spot(r+1.52,q,gallery+1.05),.028,Bronze);
            if(i%3==0)b.rod(spot(r+1.4,p,gallery-.14),spot(r+.02,p,gallery-1.7),.06,Rust);
            if(i%12==5){
                const P l=spot(r+1.2,p,gallery+2.5);
                Houses2::hood(b,l,.15,Copper);
                b.rod(l+P{0,.15,0},spot(r,p,gallery+2.8),.03,Dark);
            }
        }
    }
    for(double p:{-.08,.08}){                                        // the two mains, warm water in and cooled water out, on the side of the water (+x)
        b.rod(spot(33.5,p,.9),spot(foot+1.9,p,.9),.55,Rust);
        b.rod(spot(foot+1.9,p,.9),spot(foot+1.9,p,7.2),.55,Rust);
        b.rod(spot(foot+1.9,p,7.2),spot(foot-3,p,7.2),.55,Rust);
        b.rod(spot(foot+1.9,p,3.4),spot(foot+1.9,p,3.7),.68,Dark);
    }
    // The lake shore may be flooded: everything stands on a round plinth Base m high, set in large stones that lean inwards, with buttresses, a parapet, and twin stairs along its wall on both sides.
    b.drum(0,0,-Base-4,-.02,30.2,30.2,Quarry);
    const int courses=int(std::ceil((Base+.3)/.55));
    for(int j=0;j<courses;++j)for(int i=0;i<84;++i){
        const double w=2*M_PI*(i+(j%2)*.5)/84,h=30.6*worksure::tan(M_PI/84);
        turned(spot(30.3+.05*j+d.of(0,.04),w,-.28-.55*j),w,{h-.012,.265,.3},j==0?int(Granite):j>courses-4?(d.odds(.15)?int(Quarry):int(Cast)):d.odds(.08)?int(Granite):int(Quarry));      // the lowest courses are dark from high water
    }
    for(int i=0;i<84;++i){
        const double w=2*M_PI*(i+.5)/84,h=28.6*worksure::tan(M_PI/84),x=30*worksure::cos(w),z=30*worksure::sin(w);
        turned(spot(28.6,w,-.01),w,{h-.01,.05,1.75},i%9?Pave:Granite);
        const bool pump=x>0&&std::abs(z)<7.6,stair=std::abs(x)<1.9;
        if(!pump&&!stair){                                           // parapet, with a cap
            turned(spot(30.12,w,.46),w,{30.1*worksure::tan(M_PI/84)-.006,.44,.2},d.odds(.08)?Cast:Quarry);
            turned(spot(30.12,w,.5),w,{30.1*worksure::tan(M_PI/84)+.012,.5,.16},Quarry);      // closed core: no sun through the joints
            turned(spot(30.12,w,.97),w,{30.1*worksure::tan(M_PI/84)-.004,.07,.27},Granite);
        }
        if(i%6==3&&!(x>0&&std::abs(z)<9)&&std::abs(x)>10.5){         // buttresses, and a spout beside each
            turned(spot(30.75,w,-Base/2-.7),w,{.62,Base/2+.35,.5},Quarry);
            turned(spot(30.62,w,-.3),w,{.7,.1,.5},Granite);
            b.rod(spot(30.2,w+.05,-.42),spot(31.1,w+.05,-.52),.08,Granite);
        }
        if(i%14==7&&!pump){                                          // lamps on the parapet
            const P l=spot(29.75,w,2.75);
            b.rod(spot(30.12,w,1.),spot(30.12,w,3.05),.045,Dark);
            b.rod(spot(30.12,w,3.),spot(29.75,w,3.),.022,Dark);
            Houses2::hood(b,l,.14,Copper);
        }
    }
    const int steps=int(std::ceil(Base/.17));
    const double high=Base/steps,go=.31,far=1.7+go*steps;
    for(int s:{1,-1}){                                               // s: side of the tower, e: flight to the left and right of the landing
        const auto wall=[&](double x0,double x1,double y0,double y1,double z0,double z1,int m){b.box(std::min(x0,x1),std::max(x0,x1),y0,y1,std::min(s*z0,s*z1),std::max(s*z0,s*z1),m);};
        wall(-1.7,1.7,-Base-3,-.02,28.4,32.7,Quarry);
        wall(-1.7,1.7,-.1,0,29.8,32.7,Granite);
        wall(-1.7,1.7,0,.95,32.4,32.75,Quarry);
        wall(-1.75,1.75,.95,1.08,32.34,32.81,Granite);
        for(int e:{1,-1}){
            for(int i=0;i<steps;++i){
                const double x=1.7+go*i,y=-high*(i+1);
                wall(e*x,e*(x+go),-Base-3,y,28.4,32.42,i%7==5?Granite:Pave);
            }
            const int k=6;
            wall(e*1.45,e*1.95,-.5,1.2,32.3,32.85,Granite);
            for(int i=0;i<k;++i){                                    // the outer wall steps down with the flight
                const double x0=1.7+(far-1.7)*i/k,x1=1.7+(far-1.7)*(i+1)/k,y0=-Base*i/k,y1=-Base*(i+1)/k;
                wall(e*(x0+.005),e*(x1-.005),-Base-3,y1+.05,32.4,32.75,d.odds(.2)?Cast:Quarry);
                wall(e*(x0-.01),e*(x1+.01),-Base-3,y1+.5,32.43,32.72,Quarry);      // closed core
                const P u=P{e*(x1-x0),y1-y0,0}.unit(),w{0,0,1},v=w.cross(u)*double(e);      // one sloping cap
                for(int c:{0,1}){
                    const double lo=c?.95:-.35,hi=c?1.08:.95;
                    Solid& q=b.put(Box,P{e*(x0+x1)/2,(y0+y1+lo+hi)/2,s*32.575},{worksure::hypot(x1-x0,y1-y0)/2-.004,(hi-lo)/2*std::abs(v.y),c?.235:.175},c?int(Granite):d.odds(.15)?int(Cast):int(Quarry));
                    q.u=u;q.v=v;q.w=u.cross(v);
                }
            }
            wall(e*far,e*(far+.6),-Base-3,-Base+1.3,32.2,32.85,Granite);
            const P l{e*(far+.3),-Base+3.1,s*32.1};
            b.rod({l.x,-Base+1.3,s*32.5},{l.x,-Base+3.4,s*32.5},.05,Dark);
            b.rod({l.x,-Base+3.35,s*32.5},{l.x,-Base+3.35,s*32.1},.022,Dark);
            Houses2::hood(b,l,.14,Copper);
        }
    }
    {                                                               // pump house on the water side: brick, two arched windows, a door, a copper roof
        const double x0=33.5,x1=42.,z=5.2;
        const double end=x1+2.6,side=z+1.9;                          // platform with a walk all round the house
        b.box(x0-5.5,end,-Base-4,-.1,-side,side,Quarry);
        b.box(x0-5.5,end+.08,-.1,0,-side-.08,side+.08,Pave);
        for(int k=1;k<5;++k)b.box(x0-3,end+.05*k,-1.05*k-.05,-1.05*k+.12,-side-.05*k,side+.05*k,Granite);
        for(int s:{-1,1}){
            b.box(x0-3.4,end,0,.95,std::min(s*(side-.35),s*side),std::max(s*(side-.35),s*side),Quarry);
            b.box(x0-3.4,end+.05,.95,1.08,std::min(s*(side-.4),s*(side+.05)),std::max(s*(side-.4),s*(side+.05)),Granite);
        }
        b.box(end-.35,end,0,.95,-side+.35,side-.35,Quarry);
        b.box(end-.4,end+.05,.95,1.08,-side+.4,side-.4,Granite);
        b.box(x0,x1,0,5.2,-z,z,Brick);
        b.box(x0-.12,x1+.12,0,.7,-z-.12,z+.12,Granite);
        b.box(x0-.18,x1+.18,5.2,5.55,-z-.18,z+.18,Pale);
        for(int s:{-1,1})for(double x:{x0+1.7,x0+4.25,x0+6.8}){
            b.box(x-.75,x+.75,1.5,3.5,std::min(s*(z-.1),s*(z+.02)),std::max(s*(z-.1),s*(z+.02)),Pane);
            b.arch(x,s*(z+.05),3.5,4.6,1.05,.12,.75,.75,Kit::Round,Pale);
            for(int e:{-1,1})b.box(x+e*.9-.15,x+e*.9+.15,1.4,3.5,std::min(s*(z-.05),s*(z+.17)),std::max(s*(z-.05),s*(z+.17)),Pale);
            b.box(x-1.1,x+1.1,1.25,1.42,std::min(s*(z-.05),s*(z+.25)),std::max(s*(z-.05),s*(z+.25)),Granite);
        }
        b.place(kit.kit.old.wayside[1],{x1+.05,0,0},-M_PI/2);
        b.loft(5.55,8.1,{(x0+x1)/2,0,(x1-x0)/2+.5,z+.5,.05},{(x0+x1)/2,0,(x1-x0)/2-2.2,.25,.05},Copper);
        const P l{x1+.75,3.7,1.8};
        Houses2::hood(b,l,.16,Copper);
        b.rod(l+P{0,.16,0},{x1,4.1,1.8},.03,Dark);
        for(double q:{-2.2,2.2}){                                    // down to the lake
            b.rod({x1+2,-1.6,q},{x1+5,-2.6,q},.5,Rust);
            b.rod({x1+5,-2.6,q},{x1+13,-Base-2.4,q},.5,Rust);
            b.box(x1+4.4,x1+5.6,-Base-3,-3,q-.8,q+.8,Granite);
        }
    }
    works::plume(b,"steam","cooling",{0,Top+.02,0},2*Mouth,120,4);   // for the list of steam sources (ad7378fe48484eefe); rise and depth are estimates
    Copy c;
    c.part=kit.lib.f.add(b.take());
    c.u={1,0,0};
    c.v={0,1,0};
    c.w={0,0,1};
    c.sx=c.sy=c.sz=1;
    c.seed=seed|1u;
    return {c};
}
}
