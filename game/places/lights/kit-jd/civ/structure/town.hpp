#pragma once
// Ordinary houses of the gorge, as library parts: a plan's lot becomes one or two copies. Front z = 0 on the street, x centred,
// floor at y = 0. Three ways of building in the same local stone: 0 vault builders (cut stone, arched windows, barrel roofs),
// 1 terrace gardeners (plaster, timber, planted ledges, roof gardens), 2 the late town (cast stone, tiles, wide glass, workshops).
#include "sure.hpp"
#include "massif.hpp"
namespace civ {
struct Town {
    static constexpr int W=5,F=7;static constexpr double wide[W]={6,9,13,20,32},floors[F]={1,2,3,4,6,9,15};static constexpr double storey=3.2;
    Library& lib;int bay[3][4],shop[3],calm[3],door[3],side[3],house[3][W][F][5],foot[3],boat,quay[4],gate[3],ivy,pier,steps,folk[4],way[2][3],plain[2],over[2],bow,ledge[4];static constexpr double piece[2]={16,24},lane[2]={4,10};
    static double deep(int w){return w<2?10:w<4?14:18;}
    explicit Town(Library& l,uint64_t seed):lib(l){
        Dice d(seed*31+9);const int wall[3]={Ashlar,Plaster,Lime},trim[3]={Lime,Timber,Bronze};Build b;
        // One bay: 3.6 m wide, one storey high, wall 0.5 m thick.
        auto hole=[&](int s,double half,double y0,double y1,int pane){b.box(-1.8,-half,0,storey,0,.5,wall[s]);b.box(half,1.8,0,storey,0,.5,wall[s]);if(y0>0)b.box(-half,half,0,y0,0,.5,wall[s]);
            if(s==0){b.arch(0,.25,y0+(y1-y0)*.45,storey,half,.25,half-.02,(y1-y0)*.55,Kit::Round,wall[s]);}else b.box(-half,half,y1,storey,0,.5,wall[s]);
            b.box(-half,half,y0,y1,.36,.42,pane);b.box(-.035,.035,y0,y1,.29,.36,trim[s]);b.box(-half,half,y0+(y1-y0)*.62,y0+(y1-y0)*.62+.05,.3,.36,trim[s]);b.box(-half-.12,half+.12,y0-.12,y0,-.12,.36,Lime);};
        for(int s=0;s<3;++s){
            for(int v=0;v<4;++v){
                const double half=s==2?1.35:.62;
                if(v==0)hole(s,half,.85,2.65,Pane);
                else if(v==1){hole(s,s==2?1.35:.72,.1,2.6,Pane);b.box(-1.5,1.5,-.16,.04,-1.05,0,s==1?Timber:Lime);for(double x:{-1.2,1.2})b.loft(-.6,-.16,{x,-.1,.09,.1},{x,-.45,.1,.45},trim[s]);b.box(-1.5,1.5,.95,1.03,-1.05,-.98,trim[s]);for(int i=0;i<9;++i)b.box(-1.48+.37*i-.02,-1.48+.37*i+.02,.04,.95,-1.03,-1.,trim[s]);for(int e:{-1,1})b.box(e*1.48-.03,e*1.48+.03,.04,1.03,-1.05,0,trim[s]);if(s==1){b.box(-1.4,1.4,.04,.42,-.98,-.62,Timber);b.bed(-1.35,1.35,.43,-.95,-.65,.35,2.6,.6,.9,true);}}
                else if(v==2){hole(s,half,.85,2.65,Pane);for(int e:{-1,1})b.box(e>0?half+.03:-half-.58,e>0?half+.58:-half-.03,.8,2.7,-.06,0,s==1?Timber:Copper);b.box(-half-.1,half+.1,.5,.8,-.36,-.02,trim[s]);b.bed(-half,half,.81,-.33,-.05,.25,1.8,.6,.9,true);}
                else{b.box(-1.8,-1.45,0,storey,0,.5,wall[s]);b.box(1.45,1.8,0,storey,0,.5,wall[s]);b.box(-1.45,1.45,0,.4,-.7,.5,wall[s]);b.box(-1.45,1.45,2.8,storey,-.75,.5,s==1?Timber:Copper);b.box(-1.4,1.4,.4,2.8,-.62,-.58,Pane);for(int e:{-1,1})b.box(e*1.41-.03,e*1.41+.03,.4,2.8,-.62,.1,Pane);for(int i=0;i<4;++i)b.box(-1.45+.95*i,-1.4+.95*i+.05,.4,2.8,-.68,-.56,trim[s]);b.box(-1.45,1.45,.4,2.8,.45,.5,Plaster);}
                bay[s][v]=lib.f.add(b.take());
            }
            // Ground floor: an open shop with awning and goods, and a door with steps and lamp.
            b.arch(0,.25,1.7,3.6,1.8,.25,1.5,1.25,Kit::Round,wall[s]);for(int e:{-1,1})b.box(e>0?1.5:-1.8,e>0?1.8:-1.5,0,1.7,0,.5,wall[s]);b.box(-1.5,1.5,.6,3.1,.9,.94,Shopfront);b.box(-1.5,1.5,0,.6,.85,1.,trim[s]);b.box(-1.8,1.8,3.35,3.6,-.1,.2,Lime);{Solid& c=b.put(Box,{0,2.75,-.75},{1.7,.02,.95},Cloth);c.v=P{0,.95,-.31};c.w=P{0,.31,.95};}for(int i=0;i<3;++i)b.box(-1.4+i,-.6+i,0,.7,-.75,-.15,Timber);for(int i=0;i<8;++i)b.put(Oval,{-1.25+.34*i,.78,-.45},{.13,.12,.2},i%3==0?Coat:i%3==1?Leaf:Rust);b.put(Oval,{1.55,2.35,-.25},{.12,.16,.12},Lamp);shop[s]=lib.f.add(b.take());
            b.arch(0,.25,1.7,3.6,1.8,.25,1.5,1.25,Kit::Round,wall[s]);for(int e:{-1,1})b.box(e>0?1.5:-1.8,e>0?1.8:-1.5,0,1.7,0,.5,wall[s]);b.box(-1.5,1.5,.6,3.1,.4,.44,Shopfront);b.box(-1.5,1.5,0,.6,.35,.5,trim[s]);for(int i=0;i<3;++i)b.box(-.8+.8*i-.04,-.8+.8*i+.04,.6,3.1,.32,.4,trim[s]);calm[s]=lib.f.add(b.take());
            b.box(-1.8,-.65,0,3.6,0,.5,wall[s]);b.box(.65,1.8,0,3.6,0,.5,wall[s]);b.box(-.65,.65,2.5,3.6,0,.5,wall[s]);b.box(-.65,.65,.15,2.5,.36,.44,Timber);b.box(-.45,.45,1.5,2.25,.32,.36,Timber);b.box(-.95,.95,0,.15,-.4,.4,Ashlar);b.box(-.9,.9,2.62,2.72,-.55,0,trim[s]);b.put(Oval,{1.05,2.2,-.2},{.11,.15,.11},Lamp);b.put(Oval,{.45,1.2,.33},{.035,.035,.05},Bronze);b.box(-1.8,1.8,3.35,3.6,-.1,.2,Lime);door[s]=lib.f.add(b.take());
            // A side wall's bay: quieter, a small window or none, pipes.
            hole(s,.5,1.,2.4,Pane);if(s!=1)b.rod({1.5,0,-.09},{1.5,storey,-.09},.06,s?Copper:Bronze);side[s]=lib.f.add(b.take());
        }
        for(int s=0;s<3;++s)for(int w=0;w<W;++w)for(int f=0;f<F;++f)for(int v=0;v<5;++v)house[s][w][f][v]=make(b,d,s,wide[w],deep(w),int(floors[f]),wall[s],trim[s],v);
        // What carries a house over the slope, 1 m wide, deep and high, stretched to size: solid foot, arches, stilts.
        b.box(-.5,.5,0,1,0,1,Granite);foot[0]=lib.f.add(b.take());
        for(int i:{-1,1})b.arch(.25*i,.5,.0,1,.25,.5,.19,.82,Kit::Round,Granite);b.box(-.44,.44,0,.98,.86,.98,Granite);foot[1]=lib.f.add(b.take());
        for(double x:{-.44,0.,.44})for(double z:{.07,.5,.93})b.loft(0,1,{x,z,.035,.04},{x,z,.045,.05},Lime);b.box(-.5,.5,.93,1,0,1,Lime);foot[2]=lib.f.add(b.take());
        // A river boat of 11 m, along x.
        b.loft(-.5,.95,{0,0,4.6,.75,.6},{0,0,5.5,1.5,1.3},Timber);b.box(-4.6,4.6,.9,1.,-1.2,1.2,Timber);b.box(-3.4,.4,1.,2.5,-.95,.95,Coat);b.box(-3.2,.2,1.5,2.2,-.97,.97,Pane);b.box(-3.7,.8,2.5,2.62,-1.15,1.15,Hull);b.rod({1.6,1,0},{1.6,5.2,0},.05,Timber);b.put(Oval,{1.6,5.3,0},{.13,.17,.13},Lamp);for(int i=0;i<3;++i)b.box(2.2+.8*i,2.8+.8*i,1,1.5,-.5,.4,i%2?Timber:Cloth);b.person(3.9,1,.3,Hull);boat=lib.f.add(b.take());
        // Sixteen steps in a box of 1 m, rising along x from the middle's -0.5; and single people.
        for(int i=0;i<16;++i)b.box(-.5+i/16.,-.5+(i+1)/16.,i/16.-.25,(i+1)/16.,-.5,.5,Lime);steps=lib.f.add(b.take());
        for(int i=0;i<4;++i){b.person(0,0,0,i==0?Coat:i==1?Hull:i==2?Dark:Cloth);folk[i]=lib.f.add(b.take());}
        // Street pieces along x: 0 for feet, 16 x 4 m; 1 with cars, 24 x 10 m. Plain ones for short ends; bridge decks with parapets.
        for(int c=0;c<2;++c){const double l=piece[c]/2,h=lane[c]/2;const auto slab=[&]{b.box(-l,l,-.4,0,-h,h,c?Ashlar:Pave);if(c)for(int e:{-1,1})b.box(-l,l,0,.14,e>0?h-1.8:-h,e>0?h:-h+1.8,Pave);};
            for(int v=0;v<3;++v){slab();const int e=v%2?1:-1;b.place(lib.lamp,{d.of(-l*.5,l*.5),c?.14:0,e*(h-.35)},e>0?M_PI:0,c?1:.7,c?.8:.55,c?1:.7);for(int i=0;i<2+v%2;++i){const auto q0_=folk[int(d.of(0,3.999))];const P q1_{d.of(-l,l),c?.14:0,c?(d.odds(.5)?1:-1)*(h-.9):d.of(-h*.7,h*.7)};b.place(q0_,q1_,d.of(0,6));}if(c&&v)b.place(lib.car[v],{d.of(-6,6),0,e*2.},e*M_PI/2);
                // Life: groups that talk, somebody crossing, a handcart, a stall on the wide side, tubs with shrubs.
                for(int k=0;k<(c?3:1);++k){const double x=d.of(-l+2,l-2),z=c?(d.odds(.6)?(d.odds(.5)?1:-1)*(h-1.2):d.of(-1.5,1.5)):d.of(-h*.4,h*.4);const int m=2+int(d.of(0,2.99));for(int i=0;i<m;++i){const auto q0_=folk[int(d.of(0,3.999))];b.place(q0_,{x+.55*sure::cos(i*6.28/m),c&&std::abs(z)>h-1.8?.14:0,z+.55*sure::sin(i*6.28/m)},d.of(0,6));}}
                if(c){const double x=d.of(-8,2),z=-e*(h-1.1);for(int q:{-1,1})for(int j:{-1,1})b.rod({x+1.2*q,.14,z+.8*j},{x+1.2*q,2.35-.12*j*e,z+.8*j},.03,Timber);b.box(x-1.5,x+1.5,2.36,2.4,z-1.05,z+1.05,Cloth);b.box(x-1.1,x+1.1,.14,1.,z-.55,z+.15,Timber);for(int i=0;i<8;++i)b.put(Oval,{x-.95+.27*i,1.07,z-.2},{.13,.1,.22},i/3==0?Coat:i/3==1?Leaf:Rust);
                    b.box(x+4.,x+6.,.14,.65,z-.45,z+.45,Granite);b.bed(x+4.1,x+5.9,.66,z-.36,z+.36,.5,9,.6,.8);}
                if(c&&v!=1){const double x=d.of(2,9),z=d.of(-1.6,1.6);b.box(x-.9,x+.9,.55,.95,z-.45,z+.45,Timber);for(int q:{-1,1})b.put(Oval,{x-.2,.45,z+.52*q},{.45,.45,.05},Timber);b.rod({x+.9,.8,z},{x+1.9,1.,z},.03,Timber);b.box(x-.7,x+.6,.95,1.4,z-.35,z+.35,Cloth);b.place(folk[1],{x+2.1,0,z},M_PI/2);}
                way[c][v]=lib.f.add(b.take());}
            slab();plain[c]=lib.f.add(b.take());for(int e:{-1,1})b.box(-l,l,0,1.05,e>0?h-.3:-h,e>0?h:-h+.3,Ashlar);b.box(-l,l,-1.1,-.4,-h,h,Granite);over[c]=lib.f.add(b.take());}
        b.arch(0,0,0,1,.5,.5,.46,.86,Kit::Round,Granite);bow=lib.f.add(b.take());        // 1 m arch: opening below, stretched to its span
        for(int v=0;v<4;++v){b.box(-8,8,-.3,0,-1.9,1.9,Pave);b.box(-8,8,-.5,.08,1.75,2.15,Lime);if(v%2)for(int i=0;i<3;++i)b.place(lib.rail,{-8+5.33*i,0,1.8},0,.889);else b.box(-8,8,0,1.05,1.7,2.,Ashlar);b.place(lib.lamp,{-3.+2*v,0,1.5},M_PI,.7,.5,.7);
            for(int i=0;i<1+v%3;++i){const P q0_{d.of(-7,7),0,d.of(-1.2,1.)};b.place(folk[(i+v)%4],q0_,d.of(0,6));}const double x=d.of(-6,3);b.box(x,x+2.6,0,.5,.8,1.65,Ashlar);b.bed(x+.1,x+2.5,.51,.85,1.6,.45,4,.6,.9,true);ledge[v]=lib.f.add(b.take());}
        // 24 m of quay along x, water at z < 0: groups, stalls, goods, benches, moorings; steps down to the water; a hand crane.
        for(int v=0;v<4;++v){b.box(-12,12,-.5,0,0,1.1,Lime);b.box(-12,12,-.12,.01,1.1,3.8,Pave);for(int i=0;i<4;++i)b.drum(-9+6*i,.7,0,.6,.17,.17,Bronze);for(int e:{-1,1})b.place(lib.lamp,{6.*e,0,1.4},0,1,.62,1);
            for(int k=0;k<2+v%2;++k){const double x=d.of(-10.5,10.5),z=d.of(1.8,3.2);const int m=2+int(d.of(0,3.99));for(int i=0;i<m;++i){const auto q0_=folk[int(d.of(0,3.999))];const P q1_{x+.62*sure::cos(i*6.28/m)+d.of(-.15,.15),0,z+.62*sure::sin(i*6.28/m)};b.place(q0_,q1_,d.of(0,6));}}
            if(v!=2)for(int k=0;k<2;++k){const double x=-8.5+12.5*k+d.of(-1,1);for(int e:{-1,1})for(int h:{0,1})b.rod({x+1.3*e,0,2.3+1.4*h},{x+1.3*e,2.2+.3*h,2.3+1.4*h},.035,Timber);Solid& c=b.put(Box,{x,2.42,2.9},{1.6,.02,1.05},Cloth);c.v=P{0,.98,-.2};c.w=P{0,.2,.98};b.box(x-1.2,x+1.2,0,.85,2.4,3.1,Timber);for(int i=0;i<9;++i)b.put(Oval,{x-1.05+.26*i,.92,2.7},{.13,.1,.2},i/3==0?Coat:i/3==1?Leaf:Rust);}
            if(v==1||v==3){const double x=v==1?3:-4;b.place(steps,{x,-4,-1.1},0,7,4,1.8);b.box(x-6,x-3.5,-4.4,-4,-2.2,-.1,Lime);}else for(int k:{-1,1})b.box(5*k-.6,5*k+.6,-2.2,-.5,-.25,0,Timber);
            if(v==2){b.drum(0,2,0,.5,.7,.7,Granite);b.rod({0,.4,2},{0,5.6,2},.16,Timber);b.rod({0,5.2,2},{0,7.4,-3.2},.11,Timber);b.rod({0,2.2,2},{0,6.3,-.6},.08,Timber);b.rod({0,7.3,-3.1},{0,1.6,-3.1},.02,Dark);b.box(-.6,.6,.6,1.6,-3.7,-2.5,Timber);for(int i=0;i<7;++i)b.box(-7+1.3*(i%4),-6+1.3*(i%4),(i/4)*.9,.85+(i/4)*.9,2.5,3.5,i%3?Timber:Cloth);}
            quay[v]=lib.f.add(b.take());}
        // Set into a tall retaining wall, 7 m wide: a workshop's gate, a store with a hoist, a passage with a lamp.
        for(int v=0;v<3;++v){const double r=v==2?1.5:2.3;b.arch(0,-.2,2.2,5.6,3.2,.25,r,r*.95,Kit::Round,Lime);for(int e:{-1,1})b.box(e>0?r:-3.2,e>0?3.2:-r,0,2.2,-.45,.05,Lime);b.box(-r,r,0,2.2+r*.95,-.12,-.04,v==0?Workpane:v==1?Timber:Dark);
            if(v==0){for(int i=0;i<5;++i)b.box(-r+.5*r*i-.04,-r+.5*r*i+.04,0,2.2+r*.8,-.2,-.1,Timber);b.box(-r,r,2.1,2.25,-.2,-.1,Timber);b.box(-3.,-1.7,0,.9,-1.7,-.6,Timber);b.place(folk[2],{.6,0,-1.3});}
            if(v==1){for(int i=0;i<6;++i)b.box(-r+.767*i-.02,-r+.767*i+.02,0,4.,-.16,-.1,Dark);b.box(-.12,.12,5.9,6.15,-2.,0,Timber);b.rod({0,5.9,-1.8},{0,2.6,-1.8},.02,Dark);b.box(-.5,.5,1.7,2.6,-2.3,-1.3,Cloth);b.box(1.2,2.4,0,1.,-1.9,-.7,Timber);}
            b.put(Oval,{2.75,2.9,-.7},{.13,.18,.13},Lamp);gate[v]=lib.f.add(b.take());}
        // Sketch of climbers on a wall: 6 x 5 m, hanging from the top edge at y = 0. Preview only.
        for(int i=0;i<46;++i){const double x=d.of(-3,3),y=-5*sure::pow(d.of(0,1),1.5)*(1-.25*std::abs(x)/3);{const P q0_{d.of(.25,.6),d.of(.3,.75),d.of(.1,.22)};b.put(Oval,{x,y,-.1},q0_,Leaf,d.of(0,3));}}ivy=lib.f.add(b.take());
        // A bridge pier, 1 m sizes, battered.
        b.loft(0,1,{0,0,.5,.5,.12},{0,0,.36,.44,.08},Granite);b.box(-.5,.5,.94,1,-.5,.5,Lime);pier=lib.f.add(b.take());
    }
    int make(Build& b,Dice& d,int s,double w,double deep_,int n,int wall,int trim,int street){   // street 2: cars, nothing hangs below 4.6 m; 3: a narrow lane, nothing hangs at all; 4: rooms in a terrace wall, their roof is the next street
        const int nx=std::max(1,int(std::lround(w/3.6))),nz=std::max(1,int(std::lround(deep_/3.6)));const double q=w/nx,r=deep_/nz,top=3.6+storey*(n-1);double y=0,x0=-w/2,x1=w/2;const int one=int(d.of(0,3.99)),two=(one+1+int(d.of(0,2.99)))%4,at=int(d.of(0,nx-.01));
        b.box(x0+.5,x1-.5,0,top,.5,deep_-.5,wall);
        for(int j=0;j<n;++j){const double h=j?storey:3.6,k=j?1:3.6/storey;
            for(int i=0;i<nx;++i){const double x=x0+q*(i+.5);{const auto q0_=j?bay[s][street>=3||(street==2&&j==1)||d.odds(.1)?0:(i+(s==1?j:0))%2?two:one]:i==at||nx==1?door[s]:street>1?calm[s]:shop[s];b.place(q0_,{x,y,0},0,q/3.6,1,1,unsigned(d.next()));}if(d.odds(.8)){const auto q0_=bay[s][d.odds(.25)?1:0];b.place(q0_,{x,y,deep_},M_PI,q/3.6,k,1,unsigned(d.next()));}else b.box(x-q/2,x+q/2,y,y+h,deep_-.5,deep_,wall);}
            for(int i=0;i<nz;++i)for(int e:{-1,1}){const double z=r*(i+.5);if(d.odds(.5))b.place(side[s],{e*w/2,y,z},e>0?-M_PI/2:M_PI/2,r/3.6,k,1,unsigned(d.next()));else b.box(e>0?x1-.5:x0,e>0?x1:x0+.5,y,y+h,z-r/2,z+r/2,wall);}
            y+=h;if(j==0||(j%3==2&&s!=1))b.box(x0-.1,x1+.1,y-.12,y+.1,-.12,deep_+.1,s==1?Timber:Lime);}
        // Roof by culture: used, planted or curved; never a bare lid.
        const double kind=d.of(0,1);
        if(street==4)b.box(x0,x1,y,y+.12,0,deep_,Pave);
        else if(s==0&&kind<.6&&n<9){const double R=deep_*.62,c=y-std::sqrt(R*R-deep_*deep_/4);const auto shell=[&](double at_,double half,double r_,int m_){const double hx=std::sqrt(r_*r_-(y-c)*(y-c)),hy=(c+r_-y)/2;Solid& a=b.put(Arch,{at_,y+hy,deep_/2},{hx,hy,half},m_);a.u=b.turn({0,0,1});a.v={0,1,0};a.w=b.turn({-1,0,0});const double k[8]={0,-9,.01,.01,0,(c-y-hy)/hy,r_/hx,r_/hy};std::copy(k,k+8,a.s);};
            shell(0,w/2+.15,R,w>10?Copper:Ceramic);for(double x=x0+1.8;x<x1;x+=3.6)shell(x,.12,R+.12,Lime);b.box(x1-1.6,x1-.8,y,y+deep_*.13+2.4,deep_*.6,deep_*.6+.8,Ashlar);}
        else if(s==1&&kind<.35&&n<6){b.loft(y,y+deep_*.24,{0,deep_/2,w/2+.5,deep_/2+.6},{0,deep_/2,w/2+.3,.12},Ceramic);b.box(x0+.8,x0+1.7,y,y+deep_*.24+1.2,deep_*.6,deep_*.6+.9,Ashlar);}
        else{b.box(x0,x1,y,y+.12,0,deep_,Pave);for(int e:{-1,1})b.box(e>0?x1-.35:x0,e>0?x1:x0+.35,y,y+1.05,0,deep_,wall);b.box(x0,x1,y,y+1.05,0,.35,wall);b.box(x0,x1,y,y+1.05,deep_-.35,deep_,wall);b.bare(x0,x1,y+.12,0,deep_);
            b.bed(x0+.6,x1-.6,y+.75,.5,1.7,.6,40,.6,.8,true);const double a=d.of(x0+.5,x1-4),z=deep_*.45;if(kind<.75||w<8){for(double x:{a,a+3.2})for(double e:{z,z+3.})b.rod({x,y,e},{x,y+2.5,e},.06,Timber);for(int i=0;i<7;++i)b.box(a-.2+.55*i,a-.1+.55*i,y+2.5,y+2.6,z-.3,z+3.3,Timber);b.box(a+.6,a+2.6,y+.12,y+.85,z+1,z+2,Timber);b.person(a+1.6,y+.12,z+.5,Coat);}
            else{b.box(a,a+3.6,y,y+2.9,z,z+3.4,wall);b.box(a+.4,a+1.3,y+.12,y+2.2,z-.05,z,Timber);b.box(a+1.8,a+3.2,y+1,y+2.1,z-.03,z,Pane);b.box(a-.2,a+3.8,y+2.9,y+3.1,z-.3,z+3.6,trim);}
            if(d.odds(.4)){b.drum(x1-1.6,deep_-2,y+1.2,y+3.1,.8,.8,Timber);for(int e:{-1,1})b.box(x1-1.6+.5*e-.08,x1-1.6+.5*e+.08,y,y+1.2,deep_-2.1,deep_-1.9,Bronze);}}
        return lib.f.add(b.take());
    }
    // One lot. p: middle of the lot at floor height; spin: turns z (into the house) away from the street; low: ground below.
    void put(Build& b,Dice& d,P p,double spin,double w,double dep,double low,double h,int epoch,int frame,int street)const{
        const double n=std::max(1.,(h-.4)/storey);int k=0,f=0;for(int i=1;i<W;++i)if(std::abs(sure::log(w/wide[i]))<std::abs(sure::log(w/wide[k])))k=i;for(int i=1;i<F;++i)if(std::abs(sure::log(n/floors[i]))<std::abs(sure::log(n/floors[f])))f=i;
        const int s=epoch<2?d.odds(.8)?0:1:epoch<4?d.odds(.55)?1:0:d.odds(.6)?2:d.odds(.5)?1:0;const double built=3.6+storey*(floors[f]-1),sy=std::clamp(h/built,.8,1.45),c=sure::cos(spin),q=sure::sin(spin);const P in{q,0,c},front=p-in*(dep/2);
        {const auto q0_=house[s][k][f][street>1?street:d.odds(.5)];b.place(q0_,front,spin,w/wide[k],sy,dep/deep(k),unsigned(d.next()));}
        // Material by age and quarter: neighbours of one age look alike, about one in eight differs.
        double m=std::clamp((skin::noise(p.x/150+31,p.z/150+57,unsigned(epoch))-.5)*1.9+.5,0.,1.);if(d.odds(.12))m=d.of(0,1);
        b.copies.back().dress=s==2?(epoch>4?(m<.75?8:9):m<.45?7:m<.75?9:8):epoch<1?(m<.85?1:0):epoch<2?(m<.42?1:m<.66?0:m<.86?2:4):epoch<3?(m<.28?3:m<.52?2:m<.74?4:m<.88?6:1):m<.34?4:m<.62?5:m<.84?6:3;
        if(p.y-low>.4){const int g=frame==1||frame==3?1:frame>3?2:0;b.place(foot[p.y-low>2.5?g:0],{front.x,low,front.z},spin,w,p.y-low+.02,dep,unsigned(d.next()));}
    }
};
}
