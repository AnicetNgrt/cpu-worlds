#pragma once
// What makes a quay a place of work: boats built plank by plank, goods, nets, a hand crane, stalls. All are parts stored once and placed as copies.
// Boats: x forward, y = 0 the water line, z to port. Goods: y = 0 the paving, z = 0 the middle.
#include "house_at.hpp"
namespace civ {
struct ShoreUse {
    enum Boat {Skiff,Workboat,Barge,Ferry,Boats};static constexpr double longs[Boats]={5.6,9.2,14.5,11.5},beams[Boats]={1.75,2.7,3.7,3.3};
    enum Thing {Crates,Barrels,Coil,Nets,Rack,Crane,Stall,Baskets,Sacks,Post,Things};
    int boat[Boats],thing[Things];
    // A plank between two edges: a-b its lower, c-d its upper edge
    static void plank(Build& b,P a,P e,P c,P d,double thick,int m){const P u=((e+d)*.5-(a+c)*.5),v0=((c+d)*.5-(a+e)*.5),mid=(a+e+c+d)*.25;const P x=u.unit(),w=x.cross(v0).unit(),v=w.cross(x);Solid& q=b.put(Box,mid,{u.size()/2+.012,v0.size()/2+.006,thick},m);q.u=b.turn(x);q.v=b.turn(v);q.w=b.turn(w);}
    static void hull(Build& b,double L,double B,double deep,double free,double bow,double stern,double floor,int m,int rail,Dice& d){
        const int n=14,rows=6;const auto half=[&](double s){return s>0?B/2*(1-(1-bow)*std::pow(s,2.4)):B/2*(1-(1-stern)*std::pow(-s,2.8));};
        const auto at=[&](int i,int j,int side){const double s=-1+2.*i/n,t=double(j)/rows,low=-deep*(1-.55*std::pow(std::abs(s),3.)),top=free*(1+(s>0?.75:.35)*s*s);const double rake=s>.99?.10*L*t*.35:0;return P{s*L/2+rake,low+(top-low)*t,side*half(s)*(.34+.66*std::pow(t,.62))};};
        for(int side:{-1,1})for(int i=0;i<n;++i)for(int j=0;j<rows;++j)plank(b,at(i,j,side),at(i+1,j,side),at(i,j+1,side),at(i+1,j+1,side),.022,j==rows-1?rail:m);
        for(int i=0;i<n;++i){const P p=at(i,0,1),q=at(i+1,0,1);plank(b,P{p.x,p.y,-p.z},P{q.x,q.y,-q.z},p,q,.03,m);const double w=std::min(at(i,3,1).z,at(i+1,3,1).z);b.box(p.x,q.x,floor-.05,floor+d.of(-.004,.004),-w,w,Timber);}      // bottom, and a closed floor just over the water line, so that the river never shows inside
        for(int j=0;j<rows;++j){plank(b,at(0,j,-1),at(0,j,1),at(0,j+1,-1),at(0,j+1,1),.03,m);if(bow>.05)plank(b,at(n,j,-1),at(n,j,1),at(n,j+1,-1),at(n,j+1,1),.03,m);}
        for(int e:{0,1})if(!e||bow>.05)for(int side:{-1,1})for(int j=0;j<rows;++j)b.rod(at(e*n,j,side),at(e*n,j+1,side),.036,rail);                              // corner posts cover the plank ends
        for(int side:{-1,1})for(int i=0;i<n;++i)b.rod(at(i,rows,side)+P{0,.01,0},at(i+1,rows,side)+P{0,.01,0},.034,Timber);                              // gunwale
        b.rod(at(n,0,1)*1.,at(n,rows,1)+P{.02,.16,0},.05,Timber);                                                                                        // stem
        for(int i=2;i<n-1;i+=2)for(int side:{-1,1})b.rod(P{at(i,3,side).x,floor,at(i,3,side).z*.94},at(i,rows,side)-P{0,0,side*.04},.022,Timber);        // ribs
    }
    static void net(Build& b,P a,P e,double drop,double sag,int nx,int ny,int m){for(int i=0;i<=nx;++i){const double t=double(i)/nx;const P p=a+(e-a)*t-P{0,sag*4*t*(1-t),0};b.rod(p,p-P{0,drop*(1-.12*std::sin(9*t)),0},.004,m);}for(int j=0;j<=ny;++j){P last=a;for(int i=0;i<=nx;++i){const double t=double(i)/nx;const P p=a+(e-a)*t-P{0,sag*4*t*(1-t)+drop*(1-.12*std::sin(9*t))*j/ny,0};if(i)b.rod(last,p,j?.004:.012,m);last=p;}}}
    explicit ShoreUse(HouseKit& kit){
        Build b;Dice d(7919);const auto store=[&]{return kit.lib.f.add(b.take());};
        const auto crate=[&](double x,double y,double z,double w,double h,double l,double turn){const double c=std::cos(turn),s=std::sin(turn);const auto in=[&](double u,double v,double r,double hu,double hv,double hr,int m){b.put(Box,{x+u*c+r*s,y+v,z-u*s+r*c},{hu,hv,hr},m,turn);};for(int k=0;k<4;++k)for(int e:{-1,1}){const double yy=h*(k+.5)/4;in(0,yy,e*(l/2-.012),w/2,h/8-.008,.012,Timber);in(e*(w/2-.012),yy,0,.012,h/8-.008,l/2-.026,Timber);}for(int e:{-1,1})for(int g:{-1,1})in(e*(w/2-.05),h/2,g*(l/2-.05),.025,h/2,.025,Timber);in(0,.02,0,w/2-.02,.015,l/2-.02,Timber);};
        const auto barrel=[&](double x,double y,double z){const double r[8]={.268,.288,.303,.313,.313,.303,.288,.268};for(int k=0;k<8;++k)b.drum(x,z,y+.11*k,y+.11*(k+1)+.001,r[k],r[k],Timber);for(int k:{1,2,6,7})b.drum(x,z,y+.11*k-.018,y+.11*k+.018,(k==1||k==7)?.292:.307,(k==1||k==7)?.292:.307,Rust);b.drum(x,z,y+.86,y+.885,.24,.24,Dark);};
        // --- boats ---
        hull(b,longs[Skiff],beams[Skiff],.22,.42,0,.62,.05,Timber,Coat,d);for(double x:{-1.7,-.2,1.3})b.box(x-.14,x+.14,.30,.335,-.72,.72,Timber);for(int s:{-1,1}){b.rod({-1.9,.38,s*.42},{1.4,.40,s*.30},.02,Timber);b.box(1.35,1.95,.385,.415,s*.30-.07,s*.30+.07,Timber);}b.ring(-2.1,.1,.06,.12,.2,.2,.05,Wool);boat[Skiff]=store();
        hull(b,longs[Workboat],beams[Workboat],.42,.72,0,.66,.08,Hull,Timber,d);b.box(-3.6,-1.5,.08,1.95,-.85,-.80,Timber);b.box(-3.6,-1.5,.08,1.95,.80,.85,Timber);b.box(-3.65,-3.6,.08,1.95,-.85,.85,Timber);for(int s:{-1,1})b.box(-1.52,-1.47,.08,1.95,s>0?.32:-.85,s>0?.85:-.32,Timber);for(int s:{-1,1})b.box(-3.1,-2.1,1.12,1.68,s*.85-.012,s*.85+.012,Pane);b.box(-3.85,-1.25,1.95,2.02,-1.05,1.05,Copper);b.rod({-.9,.05,0},{-.9,3.5,0},.045,Timber);b.rod({-.9,1.0,0},{1.9,2.7,0},.035,Timber);b.rod({-.9,3.4,0},{1.9,2.7,0},.008,Dark);crate(.9,.09,.3,.7,.4,.5,.1);crate(1.0,.09,-.45,.6,.36,.5,-.2);b.put(Oval,{2.3,.16,.1},{.62,.20,.45},Olive);boat[Workboat]=store();
        hull(b,longs[Barge],beams[Barge],.60,.70,.45,.86,.10,Hull,Rust,d);b.box(-6.3,-3.9,.10,2.15,-1.25,1.25,Timber);b.box(-6.5,-3.6,2.15,2.23,-1.42,1.42,Copper);for(int s:{-1,1})b.box(-5.7,-4.6,1.15,1.80,s*1.25-.02,s*1.25+.02,Pane);b.box(-3.91,-3.87,.15,1.95,-.40,.40,Coat);b.rod({-6.0,2.2,.8},{-6.0,3.1,.8},.06,Rust);
        for(int i=0;i<9;++i)crate(-2.7+1.05*(i%5)+d.of(-.05,.05),.11+(i>4?.62:0),(i%2?-.62:.62)+d.of(-.06,.06),.95,.6,.95,d.of(-.08,.08));for(int i=0;i<4;++i)barrel(3.3+.68*(i%2),.1,-.4+.7*(i/2));boat[Barge]=store();
        hull(b,longs[Ferry],beams[Ferry],.45,.74,0,.8,.08,White,Coat,d);for(int i=0;i<5;++i){const double x=-3.6+1.35*i;b.box(x-.18,x+.18,.46,.50,-1.2,1.2,Timber);for(int s:{-1,1})b.box(x-.14,x+.14,.08,.46,s*1.05-.03,s*1.05+.03,Timber);}for(int i=0;i<4;++i)for(int s:{-1,1})b.rod({-4.1+2.1*i,.5,s*1.38},{-4.1+2.1*i,2.25,s*1.25},.03,Rust);for(int i=0;i<7;++i)b.box(-4.5+1.0*i,-3.505+1.0*i,2.25,2.27+.01*(i%2),-1.55,1.55,i%2?Cloth:SheetOchre);boat[Ferry]=store();
        // --- things on the paving ---
        crate(-.62,0,.05,.95,.55,.7,.06);crate(.45,0,-.05,.9,.5,.72,-.12);crate(-.5,.555,.02,.8,.45,.6,.22);crate(1.25,0,.35,.55,.36,.45,.5);thing[Crates]=store();
        barrel(-.45,0,0);barrel(.22,0,.18);barrel(.05,0,-.52);thing[Barrels]=store();
        for(int k=0;k<4;++k)b.ring(.015*(k%2),-.01*k,.055*k,.055*(k+1)-.004,.34-.02*(k%3),.34-.02*(k%3),.055,Wool);b.tube({.30,.03,.05},{.75,.02,.25},{1.15,.022,-.12},.024,Wool);thing[Coil]=store();
        for(int i=0;i<9;++i)b.put(Oval,{d.of(-.75,.75),.09+d.of(0,.12),d.of(-.4,.4)},{d.of(.3,.55),d.of(.09,.2),d.of(.25,.42)},i%3?Olive:Indigo,d.of(0,3));for(int i=0;i<12;++i)b.put(Oval,{d.of(-.9,.9),.26+d.of(-.05,.08),d.of(-.45,.45)},{.05,.035,.05},Saffron);thing[Nets]=store();
        for(double x:{-2.4,0.,2.4}){b.rod({x,0,0},{x,2.15,0},.05,Timber);b.rod({x,.02,.55},{x,1.3,0},.03,Timber);}b.rod({-2.6,2.1,0},{2.6,2.1,0},.035,Timber);net(b,{-2.3,2.08,.045},{-.1,2.08,.045},1.55,.05,16,11,Olive);net(b,{.15,2.08,.045},{2.3,2.08,.045},1.25,.07,15,9,Indigo);thing[Rack]=store();
        // Hand crane: a turning post with a jib, a winch and a hook. The jib points to -z, over the water.
        b.drum(0,0,0,.22,.55,.55,Granite);b.drum(0,0,.2,.34,.34,.34,Cast);b.rod({0,.3,0},{0,3.6,0},.13,Timber);b.rod({0,1.1,-.08},{0,3.75,-3.1},.085,Timber);b.rod({0,3.55,0},{0,3.75,-3.1},.06,Timber);b.rod({0,3.5,0},{0,3.9,.4},.05,Rust);b.rod({-.30,.95,.18},{.30,.95,.18},.10,Rust);for(int s:{-1,1}){b.rod({s*.34,.95,.18},{s*.34,1.22,.18},.018,Rust);b.rod({s*.34,1.22,.18},{s*.50,1.22,.18},.02,Timber);}b.rod({0,1.02,.20},{0,3.66,.03},.012,Dark);b.rod({0,3.66,-3.05},{0,1.55,-3.05},.012,Dark);b.put(Oval,{0,1.5,-3.05},{.07,.11,.05},Rust);b.tube({0,1.42,-3.05},{.14,1.25,-3.05},{-.05,1.24,-3.05},.018,Rust);b.put(Cylinder,{0,3.68,-3.05},{.11,.03,.11},Rust);thing[Crane]=store();
        // Stall: table on trestles, awning on four poles, boxes of goods
        for(int s:{-1,1})for(int e:{-1,1})b.rod({s*1.15,0,e*.65},{s*1.15,e>0?2.35:2.0,e*.65},.028,Timber);for(int i=0;i<8;++i){const double x=-1.4+.35*i;plank(b,{x,1.92,-1.0},{x+.345,1.92,-1.0},{x,2.42,.85},{x+.345,2.42,.85},.006,i%2?SheetOchre:Cloth);}
        b.box(-1.2,1.2,.78,.82,-.5,.35,Timber);for(int s:{-1,1})for(int e:{-1,1})b.rod({s*1.0,0,-.08+e*.35},{s*.9,.78,-.08+e*.28},.024,Timber);for(int i=0;i<4;++i){const double x=-.9+.6*i;b.box(x-.24,x+.24,.82,.92,-.42,.22,Timber);const int m=i==0?Sage:i==1?Rose:i==2?Ochre:Pale;for(int k=0;k<14;++k)b.put(Oval,{x+d.of(-.18,.18),.94+d.of(0,.03),d.of(-.36,.16)},{.055,.045,.055},m);}thing[Stall]=store();
        for(int i=0;i<4;++i){const double x=-.55+.4*i+d.of(-.05,.05),z=d.of(-.18,.18);b.loft(0,.34,{x,z,.14,.14,.07},{x,z,.19,.19,.09},Timber);b.loft(.30,.36,{x,z,.17,.17,.08},{x,z,.165,.165,.08},i%2?Pale:Sage);b.tube({x-.17,.33,z},{x,.78,z},{x+.17,.33,z},.012,Timber);}thing[Baskets]=store();
        for(int i=0;i<6;++i)b.put(Oval,{-.5+.5*(i%3)+(i>2?.22:0),.15+(i>2?.25:0),d.of(-.06,.06)},{.31,.16,.21},Cloth,d.of(-.2,.2));thing[Sacks]=store();
        b.drum(0,0,-.6,.78,.15,.15,Timber);b.drum(0,0,.70,.80,.165,.165,Rust);for(int k=0;k<4;++k)b.ring(0,0,.36+.042*k,.40+.042*k,.185,.185,.035,Wool);thing[Post]=store();
    }
};
}
