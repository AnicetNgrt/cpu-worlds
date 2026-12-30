#pragma once
// Sea-borne quarters: islands of 376 m in a net of canals, 400 m from middle to middle, joined by bridges in the middle of every side.
// Everything on them comes from the shared programs: houses (house_at.hpp), tall bodies (works, massif, cultures), quays and boats (kit-shore-1). No light of its own.
// An island has four plots with a cross street between them; each plot gets a program. Kinds of mass: low houses round yards, taller houses, terraces, stacks, monoliths, high bodies; open: park, basin, market.
#include "house_at.hpp"
#include "sea-skin.hpp"
#include "towers.hpp"                                             // the five families of tall houses
#include "shore/quay.hpp"
#include "shore/shore_use.hpp"
#include "../fresh/blocks.hpp"                                    // ship-hull houses, frozen copy of civ/styles/fresh of 22 December, 18:52 (af68ac646ef02ed92)
#include "../styles/eight.hpp"                                    // building cultures, frozen copy of kit-styles-1 (af68ac646ef02ed92)
namespace civ::sea {
struct Quarters {
    enum Plot {Low,Mid,Park,Basin,Market,Terrace,Stack,Mono,High,Shore,Plots,Summit};      // Summit: the whole quarter is the foot of one giant (SeaTowers::giant)
    int giant_=0;
    static constexpr double tile=400,half=188,deck=5,rim=183,mid=3.5,land=1.3,seg=47;    // rim: end of the plots where a quay path runs before the houses; mid: half the cross lane
    HouseKit& kit;Dice& d;Build b;QuayKit quay;ShoreUse use;Houses works;Gardener gard;Stacker stack;Monolith mono;Massif great;SeaTowers sea;int wall[4],stairs[2],store[3],landing[3],post,bridge,raft,shed,slip,rack,shops[4],hall,frame,plinth,next_=0;std::vector<int> hulls;
    double openArea=0,allArea=0,ground_=deck;int count=0;   // ground_: height the next houses stand on
    // The library's stand-in trees lose their leaves in the engine and would stand there as bare poles: left out until plants from the beds arrive.
    static Library& noTrees(HouseKit& k){Part p;const int none=k.lib.f.add(std::move(p));for(int& t:k.lib.tree)t=none;return k.lib;}
    Quarters(HouseKit& k,Dice& d_,uint64_t seed):kit(k),d(d_),quay(k),use(k),works(noTrees(k),seed),gard(k.lib,b,d),stack(k.lib,b,d),mono{k.lib,b,d},great(k.lib,works,b,d,1000),sea(k.lib,great,b,d,seed){
        using Q=QuayKit;const auto piece=[&](double wide,double low,double top,double front,int flags){quay.piece(b,0,0,0,seg/2,wide,low,top,front,flags,unsigned(d.next()));if((flags&Q::Water)&&!(flags&Q::Stairs))crust(seg);return k.lib.f.add(b.take());};
        seaThings();hullBlocks(seed);
        for(int& w:wall)w=piece(8.2,-7,deck,0,Q::Water|(d.odds(.5)?Q::Ladder:0));for(int& w:stairs)w=piece(8.2,-7,deck,0,Q::Water|Q::Stairs);
        for(int i=0;i<3;++i)store[i]=piece(8.2,-7,deck,land,Q::Doors|(i?Q::Stairs:0));for(int& w:landing)w=piece(4.6,-7,land,0,Q::Water|Q::Ladder|Q::EndLeft|Q::EndRight);
        {const P top{0,3.7,0},tip{0,3.7,.6};b.rod({0,-.3,0},top,.045,Dark);b.rod({0,-.1,0},{0,.35,0},.08,Dark);b.rod(top-P{0,.02,0},tip,.025,Dark);b.rod(top-P{0,.45,0},top+P{0,0,.35},.015,Dark);b.rod(tip,tip-P{0,.12,0},.015,Dark);Houses2::hood(b,tip-P{0,.38,0},.14);post=k.lib.f.add(b.take());}      // the engine's own street lamp
        b.arch(0,0,.4,deck-.12,14,4.5,11.5,3.6,Kit::Round,Ashlar);for(int s:{-1,1}){b.box(s>0?11.5:-14,s>0?14:-11.5,-7,.42,-4.5,4.5,Ashlar);b.box(-14,14,deck-.2,deck+1.02,s*4.32-.2,s*4.32+.2,Ashlar);b.box(-14,14,deck+1,deck+1.14,s*4.32-.28,s*4.32+.28,Granite);b.place(post,{s*8.,deck,-3.9},0);}b.box(-14,14,deck-.14,deck+.004,-4.2,4.2,Pave);bridge=k.lib.f.add(b.take());
    }
    // Weed below, salt above: an uneven crust on a wall in the water. Front plane at z = 0, the water at -z.
    void crust(double w){for(double x=-w/2;x<w/2;){const double e=std::min(w/2,x+d.of(.5,2.6)),h=d.of(.15,.62),o=d.of(.012,.03);b.box(x,e,-2.4,h,-o,.2,SeaWeed);b.box(x,e,h,h+d.of(.08,.34),-o*.4,.2,SeaSalt);x=e;}}
    void seaThings(){
        Forest& f=kit.lib.f;
        // Floating market: a raft of planks on barrels, two stalls, a skiff alongside
        for(int i=0;i<9;++i)b.box(-4.5+i,-4.5+i+.94,.34,.44,-3,3,Timber);
        for(double z:{-2.6,0.,2.6})b.box(-4.5,4.5,.12,.34,z-.1,z+.1,Timber);
        for(double x:{-3.8,-1.3,1.3,3.8})for(double z:{-2.3,2.3})b.box(x-.5,x+.5,-.35,.12,z-.3,z+.3,Rust);
        b.place(use.thing[ShoreUse::Stall],{-2.2,.44,.6});b.place(use.thing[ShoreUse::Stall],{2.2,.44,.6});b.place(use.thing[ShoreUse::Baskets],{0,.44,-1.8});b.place(use.boat[ShoreUse::Skiff],{0,0,-4.4});raft=f.add(b.take());
        // Boat shed over the water: posts, a round roof in ribs, a workboat inside, a winch beam out at the front (-z)
        for(double s:{-4.6,4.6}){for(int i=0;i<5;++i)b.box(s-.16,s+.16,-6,5.2,-9.16+4.5*i,-8.84+4.5*i,Timber);b.box(s-.1,s+.1,5,5.3,-9.4,9.4,Timber);b.box(s-.05,s+.05,1.2,5.1,-9,9,Timber);}
        for(int i=0;i<10;++i)b.arch(0,-8.47+1.88*i,5.2,8.3,4.9,.925,4.72,2.9,Kit::Round,i%4==1?SheetRed:SheetBare);
        b.rod({0,7.9,-12},{0,7.9,6},.14,Timber);b.rod({0,7.8,-11.4},{0,3.4,-11.4},.03,Dark);b.place(use.boat[ShoreUse::Workboat],{0,0,0},M_PI/2);shed=f.add(b.take());
        // Slipway: from the deck down into the water (-z), sleepers across, cheeks of cut stone
        {const double L=22,down=8.2,s=down/std::hypot(L,down),c=L/std::hypot(L,down);Solid& q=b.put(Box,{0,deck-down/2-.5,-L/2},{5,.5,std::hypot(L,down)/2},Granite);q.v={0,c,-s};q.w={0,s,c};
            for(int i=0;i<16;++i){const double z=-.7-1.35*i,y=deck+down*z/L;b.box(-3.4,3.4,y-.1,y+.12,z-.13,z+.13,Timber);}
            for(double e:{-5.25,5.25})b.box(e-.25,e+.25,-7,deck+.02,-L,0,Ashlar);b.place(use.thing[ShoreUse::Nets],{-3.6,deck,1.6});slip=f.add(b.take());}
        // Nets hung up to dry between poles
        for(int i=0;i<4;++i)b.rod({-6.+4*i,0,0},{-6.+4*i,3.4,0},.06,Timber);b.rod({-6,3.3,0},{6,3.3,0},.04,Timber);
        for(int i=0;i<36;++i){const double x=-5.85+.334*i;b.rod({x,3.28,0},{x+.05,.7+.4*std::sin(i*1.7),.12},.009,i%5?Bark:Olive);}
        for(int j=0;j<8;++j)b.rod({-5.9,3-.3*j,.05},{5.9,3-.3*j,.05},.007,Bark);rack=f.add(b.take());
        // Shop rows, 12 m: arcade of three arches, shop windows and doors behind it, one or two storeys of homes above, a used roof
        for(int v=0;v<4;++v){static const int walls[4]={Plaster,White,Ochre,Brick};const int m=walls[v],up=v%2?2:1;for(int i=0;i<3;++i){const double x=-4+4.*i;b.arch(x,1.5,2.5,4.3,2,.3,1.62,1.35,Kit::Round,Ashlar);for(double e:{x-2.,x+1.62})b.box(e,e+.38,0,2.5,1.2,1.8,Ashlar);
                if(i==v%3){b.box(x-.55,x+.55,.12,2.45,3.7,3.82,Timber);b.box(x-.9,x-.55,0,4.1,3.55,4,m);b.box(x+.55,x+.9,0,4.1,3.55,4,m);b.box(x-.55,x+.55,2.45,4.1,3.55,4,m);b.box(x-2,x-.9,0,4.1,3.6,4,m);b.box(x+.9,x+2,0,4.1,3.6,4,m);}
                else{b.box(x-1.6,x+1.6,.7,2.9,3.72,3.84,Shopfront);for(double q:{-1.6,-.53,.53,1.6})b.box(x+q-.04,x+q+.04,.7,2.9,3.62,3.74,Timber);b.box(x-2,x+2,0,.7,3.55,4,m);b.box(x-2,x+2,2.9,4.1,3.55,4,m);for(double e:{-2.,1.6})b.box(x+e,x+e+.4,.7,2.9,3.55,4,m);}}
            b.box(-6,6,-.3,.1,1.1,7.5,Granite);b.box(-6,6,4.1,4.4,1.1,7.5,Granite);b.box(-6,6,.1,4.1,4,7.5,m);for(double e:{-6.,5.7})b.box(e,e+.3,0,4.1,1.8,4,m);
            for(int j=0;j<up;++j){const double y=4.4+3.4*j;for(int i=0;i<4;++i){const double a=-6+3.*i,c=a+1.5+d.of(-.2,.2),w=d.of(.45,.7);SeaTowers::window(b,c-w,c+w,y+(d.odds(.3)?.15:.9),y+2.6,1.4,m,a,a+3,y,y+3.4);if(d.odds(.7)){b.box(c-w-.62,c-w-.04,y+.9,y+2.6,1.33,1.4,Timber);b.box(c+w+.04,c+w+.62,y+.9,y+2.6,1.33,1.4,Timber);}SeaTowers::streak(b,d,c,y+.7,1.4);}b.box(-6,6,y,y+3.4,1.95,7.5,m);b.box(-6,6,y+3.2,y+3.45,1.15,7.6,Ashlar);}
            for(int s:{-1,1})for(int j=0;j<=up;++j)for(double z:{3.1,5.7}){if(j==0&&z<4)continue;const double y=j?4.4+3.4*(j-1):.35,lo=y+.95,hi=y+2.55,x=s*6.;const auto X=[&](double a,double e,double y0,double y1,double z0,double z1,int q){b.box(std::min(x+s*a,x+s*e),std::max(x+s*a,x+s*e),y0,y1,z0,z1,q);};      // the ends of a row have windows too
                X(-.05,.03,lo,hi,z-.5,z+.5,Pane);X(0,.12,lo-.14,lo,z-.66,z+.66,Ashlar);X(0,.12,hi,hi+.18,z-.66,z+.66,Ashlar);for(double e:{-.58,.5})X(0,.09,lo,hi,z+e,z+e+.08,Ashlar);X(0,.06,lo,hi,z-.03,z+.03,Dark);if(d.odds(.6))X(.02,.09,lo,hi,z+.6,z+1.12,Timber);}
            for(double x:{-6.,6.})b.box(x-.16,x+.16,0,4.4+3.4*up,7.1,7.6,Ashlar);
            for(int i=0;i<4;++i)for(int j=0;j<=up;++j){const double x=-4.5+3.*i,y=j?4.4+3.4*(j-1):0;const bool door=!j&&i==(v+1)%4;const double w=door?.52:.46,lo=door?.06:y+1.,hi=door?2.2:y+2.5;if(!door&&!d.odds(.84))continue;      // the back looks onto a lane: doors, windows, shutters, a lean-to
                b.box(x-w,x+w,lo,hi,7.47,7.53,door?Timber:Pane);for(double e:{-w-.13,w})b.box(x+e,x+e+.13,lo,hi+.14,7.5,7.62,Ashlar);b.box(x-w,x+w,hi,hi+.14,7.5,7.62,Ashlar);b.box(x-w-.2,x+w+.2,lo-.12,lo,7.5,7.72,Ashlar);if(!door){b.box(x-.03,x+.03,lo,hi,7.52,7.56,Dark);if(d.odds(.6)){b.box(x-w-.62,x-w-.14,lo,hi,7.5,7.57,Timber);b.box(x+w+.14,x+w+.62,lo,hi,7.5,7.57,Timber);}}
                else{Solid& c=b.put(Box,{x,2.75,8.0},{.95,.03,.55},Timber);(void)c;for(double e:{-.85,.85})b.rod({x+e,2.2,7.5},{x+e,2.72,8.4},.03,Dark);}}
            {const double x=v%2?-2.2:2.4;b.box(x-1.1,x+1.1,-.1,.42,7.5,8.05,Granite);b.bed(x-1,x+1,.44,7.55,7.98,.5,4,.6,.7,false,true);}
            const double y=4.4+3.4*up;b.box(-6,6,y,y+.9,1.4,1.7,m);b.box(-3.6,-.4,y,y+2.5,4.6,7.2,m);b.box(-2.6,-1.7,y,y+2.05,4.52,4.62,Timber);b.box(.8,5.2,y,y+.5,3,4.6,Bark);b.bed(1,5,y+.5,3.2,4.4,.45,3,.6,.8);for(double x:{.6,5.4})b.rod({x,y,5.2},{x,y+2.3,5.2},.05,Timber);{Solid& c=b.put(Box,{3,y+2.3,5.9},{2.5,.02,.9},Cloth);(void)c;}shops[v]=f.add(b.take());}
        // Market hall, 30 x 15 m: groined bays on slim columns, open on all sides, a raised copper roof that lets the warm air out
        for(int i=0;i<5;++i)for(int j=0;j<2;++j)b.groin(-12+6.*i,-3.75+7.5*j,3.4,6.4,3,3.75,2.62,2.4,3.35,2.6,Ashlar);for(int i=0;i<=5;++i)for(int j=0;j<=2;++j){const double x=-15+6.*i,z=-7.5+7.5*j;b.loft(-.3,.5,{x,z,.5,.5,.05},{x,z,.42,.42,.05},Granite);b.loft(.5,3.45,{x,z,.32,.32,.25},{x,z,.28,.28,.25},Ashlar);}
        b.box(-15.5,15.5,6.4,6.75,-8,8,Granite);for(int i=0;i<=10;++i)for(double z:{-3.6,3.6})b.box(-13.1+2.62*i-.1,-13.1+2.62*i+.1,6.75,8.1,z-.1,z+.1,Timber);b.loft(8.1,10.2,{0,0,14.4,4.8,.02},{0,0,12.6,.35,.02},Copper);for(int s:{-1,1})b.loft(6.75,7.6,{0,s*6.1,15.2,1.8,.02},{0,s*4.6,14.6,.3,.02},Copper);
        for(int i=0;i<4;++i)for(int j:{-1,1})b.place(use.thing[(i+j)%3?int(ShoreUse::Stall):int(ShoreUse::Baskets)],{-9+6.*i,0,j*3.7},j>0?M_PI:0);hall=f.add(b.take());
        // A ship on the stocks: keel, stem and ribs, half planked. Length along x
        {const double L=13;b.box(-L,L,.9,1.35,-.18,.18,Timber);for(int i=0;i<27;++i){const double x=-L+.6+.95*i,e=std::max(0.,1-std::pow(std::abs(x)/L,2.4)),w=3.3*std::pow(e,.6)+.12,top=4.6+.012*x*x;P last{x,1.3,0};for(int s:{-1,1}){last={x,1.3,0};for(int k=1;k<=6;++k){const double q=k/6.;const P n{x,1.3+(top-1.3)*std::pow(q,1.7),s*w*std::sin(std::min(1.,q*1.12)*M_PI/2)};b.rod(last,n,.085,Timber);if(i<26&&s>0&&k<5){const double x1=x+.95,e1=std::max(0.,1-std::pow(std::abs(x1)/L,2.4)),w1=3.3*std::pow(e1,.6)+.12;b.rod(n,{x1,1.3+(4.6+.012*x1*x1-1.3)*std::pow(q,1.7),w1*std::sin(std::min(1.,q*1.12)*M_PI/2)},.11,Bark);}last=n;}}}
            for(double x:{-9.,-3.,3.,9.}){b.box(x-.25,x+.25,-1.5,.9,-.5,.5,Timber);for(int s:{-1,1})b.rod({x,-.6,s*4.6},{x,2.9,s*2.6},.1,Timber);}for(int s:{-1,1}){for(int i=0;i<5;++i)b.rod({-10+5.*i,-1.2,s*4.7},{-10+5.*i,5.6,s*4.7},.08,Timber);b.box(-10.4,10.4,3.1,3.2,s*4.7-.5,s*4.7+.5,Timber);}frame=f.add(b.take());}
        // Plinth, 32 x 38 m: a stone ground floor of stores and workshops that lifts a hull block over the lanes; arches on all sides, a stair at the front
        {const double X=16,Z=19,H=4.4;const auto side=[&](double x,double z,double spin,double w){const int n=int(std::lround(w/4.6));const double s=w/n;Build p;for(int i=0;i<n;++i){const double c=s*(i+.5);p.arch(c,.5,2.1,H-.4,s/2,.5,s*.36,1.5,Kit::Round,Ashlar);for(double e:{c-s/2,c+s*.36})p.box(e,e+s*.14,-.3,2.1,0,1,Ashlar);if(d.odds(.55)){p.box(c-s*.36,c+s*.36,0,H-.5,1.2,1.3,Timber);p.box(c-.04,c+.04,0,H-.6,1.13,1.22,Dark);}else{p.box(c-s*.36,c+s*.36,.9,H-.6,1.5,1.62,Shopfront);p.box(c-s*.36,c+s*.36,0,.9,1.35,1.7,Ashlar);p.box(c-.05,c+.05,.9,H-.6,1.4,1.52,Dark);}}b.place(f.add(p.take()),{x,0,z},spin);};
            side(-X,-Z,0,2*X);side(-X,Z,M_PI/2,2*Z);side(X,-Z,-M_PI/2,2*Z);side(X,Z,M_PI,2*X);b.box(-X+1.7,X-1.7,-.3,H-.4,-Z+1.7,Z-1.7,Ashlar);b.box(-X-.4,X+.4,H-.4,H,-Z-.4,Z+.4,Granite);for(int i=0;i<22;++i)b.box(X-9.2+.3*i,X-8.9+.3*i,-.3,H-.2*(i+1)+.2,-Z-1.9,-Z-.2,Granite);
            for(double z:{-Z-.35,Z+.25})b.box(-X,z<0?X-9.4:X,H,H+1.05,z,z+.1,Dark);for(double x:{-X-.35,X+.25})b.box(x,x+.1,H,H+1.05,-Z,Z,Dark);plinth=f.add(b.take());}
    }
    // ---- blocks of ship-hull houses, stored once each: two of every layout the program has, front to -z, second street at +x
    void hullBlocks(uint64_t seed){
        int have[5]={0,0,0,0,0};static const int most[5]={3,2,2,2,2};      // seven yards of hull houses, two of houses round a garden court, two of hooped houses in two rows
        for(unsigned s=unsigned(seed*101+1),end=s+220;s<end&&hulls.size()<11;++s){const int other=have[0]+have[1]+have[2]<7&&s<end-60?0:have[3]<most[3]?3:4;
            fresh::Blocks h(s);h.plot={32,38,0,0,other==4?5:3};if(other==3)h.gardenBlock();else if(other==4)h.ringBlock();else h.shipBlock();const int sort=other?other:h.plan;if(sort<0||sort>4||have[sort]>=most[sort]||h.block[1]-h.block[0]>33.5||h.block[3]-h.block[2]>39.5)continue;++have[sort];const P mid{(h.block[0]+h.block[1])/2,0,(h.block[2]+h.block[3])/2};
            Part p;for(Solid q:h.b.all){q.c=q.c-mid;p.solid.push_back(q);}for(const fresh::Bed& e:h.beds){Bed q;q.at=e.at-mid;q.u={std::cos(e.yaw),0,-std::sin(e.yaw)};q.w={std::sin(e.yaw),0,std::cos(e.yaw)};q.hx=e.hx;q.hz=e.hz;q.soil=e.soil;q.headroom=12;q.water=.6f;q.care=.7f;q.hangs=e.hangs;p.bed.push_back(q);}
            std::fprintf(stderr,"sea: house block %s, %.1f x %.1f m, %d houses, %zu bodies, %zu beds\n",h.layout,h.block[1]-h.block[0],h.block[3]-h.block[2],h.houses,p.solid.size(),p.bed.size());hulls.push_back(kit.lib.f.add(std::move(p)));}
        if(hulls.empty()){std::fprintf(stderr,"sea: no hull block could be made\n");std::exit(9);}
    }
    // The built shore: a flat 2.6 m over the water with hull houses, one square open to the canal, and a paved hard that runs down into the water. u: from the cross lane outwards, v: towards the canal.
    static constexpr double flat=2.6,upper=10,brink=138,dip=-4.2;
    void shore(double sx,double sz){
        const double e=half-8,L=half-brink,fall=(flat-dip)/L,S=fall/std::hypot(1,fall),C=1/std::hypot(1,fall);const P down{0,-S,sz*C},n{0,C,sz*S};
        const auto box=[&](double u0,double u1,double y0,double y1,double v0,double v1,int m){b.box(std::min(sx*u0,sx*u1),std::max(sx*u0,sx*u1),y0,y1,std::min(sz*v0,sz*v1),std::max(sz*v0,sz*v1),m);};
        const auto high=[&](double v){return flat-fall*(v-brink);};
        const auto sheet=[&](double u0,double u1,double v0,double v1,double top,double thick,int m){const double v=(v0+v1)/2;const P c=P{sx*(u0+u1)/2,high(v),sz*v}+n*(top-thick/2);Solid& q=b.put(Box,c,{std::abs(u1-u0)/2,thick/2,(v1-v0)/2/C},m);q.v=n;q.w=q.u.cross(n);};
        const auto greenAt=[&](double u0,double u1,double v0,double v1,double soil){box(u0,u1,flat-.3,flat+.45,v0,v0+.35,Granite);box(u0,u1,flat-.3,flat+.45,v1-.35,v1,Granite);box(u0,u0+.35,flat-.3,flat+.45,v0+.35,v1-.35,Granite);box(u1-.35,u1,flat-.3,flat+.45,v0+.35,v1-.35,Granite);box(u0+.35,u1-.35,flat-.3,flat+.37,v0+.35,v1-.35,SeaGarden);const double x0=std::min(sx*u0,sx*u1),x1=std::max(sx*u0,sx*u1),z0=std::min(sz*v0,sz*v1),z1=std::max(sz*v0,sz*v1);b.bed(x0+.4,x1-.4,flat+.38,z0+.4,z1-.4,soil,40,.8,.7);openArea+=(u1-u0)*(v1-v0);};
        // Ground: the cross lanes stay at deck height, the shore lies below them, a promenade on a sea wall shuts it off from the side canal
        box(0,upper,-7,deck-.012,0,half,Pave);box(upper,half,-7,deck-.012,0,upper,Pave);box(e,half-.02,-7,deck-.012,upper,half,Pave);box(upper,e,-7,flat,upper,brink-.74,Pave);box(upper,e,-7,flat-.3,brink-.74,brink+.02,Pave);
        sheet(upper,e,brink,half,0,1.6,SeaHard);box(upper,e,flat-.3,flat+.015,brink-.52,brink+.03,Granite);box(upper,e,flat-.3,flat-.09,brink-.74,brink-.52,Dark);for(double u=upper;u<e-.2;u+=3.2){const double u1=std::min(e,u+2.3),u2=std::min(e,u+3.2);for(double q=u;q<u1-.1;q+=.76)box(q+.008,std::min(u1,q+.752),flat-.09,flat+.006,brink-.735,brink-.525,Granite);for(double q=u1+.03;q<u2-.02;q+=.075)box(q,q+.032,flat-.05,flat+.004,brink-.735,brink-.525,Dark);for(double z:{-.735,-.555})box(u1,u2,flat-.06,flat+.006,brink+z,brink+z+.03,Dark);}box(upper,e,flat-.3,flat+.015,brink-1.02,brink-.74,Granite);box(upper,e,-7,dip-1.5,brink,half,Granite);
        for(double v=brink+1.2;v<half-14;v+=1.5)sheet(60,64.4,v,v+.28,.16,.3,Timber);                                                          // sleepers where boats are hauled up
        // Parapets of the upper level, open at the stairs; stairs of 15 treads
        const double row0=15,deep=38,gapV=4.6,col0=16,wide=32,gapU=4.8,avenue=14;const auto U=[&](int i){return col0+i*(wide+gapU)+(i>1?avenue-gapU:0);};const auto V_=[&](int j){return row0+j*(deep+gapV);};
        const double mu=(U(1)+wide+U(2))/2;const double lanes[2]={(V_(0)+deep+V_(1))/2,(V_(1)+deep+V_(2))/2};
        for(double at:{upper,e})for(int k=0;k<3;++k){const double v0=k?lanes[k-1]+1.6:upper,v1=k<2?lanes[k]-1.6:half;box(at-.2,at+.2,flat-.2,deck+1.02,v0,v1,Ashlar);box(at-.28,at+.28,deck+1.,deck+1.12,v0,v1,Granite);}
        for(int k:{0,1}){const double u0=k?mu+2.4:upper,u1=k?e:mu-2.4;box(u0,u1,flat-.2,deck+1.02,upper-.2,upper+.2,Ashlar);box(u0,u1,deck+1.,deck+1.12,upper-.28,upper+.28,Granite);}
        const int steps=15;const double rise=(deck-flat)/steps;for(int i=0;i<steps;++i){const double y=deck-rise*(i+1)+.001;for(double v:lanes){box(upper+.3*i,upper+.3*(i+1)+.02,flat-.3,y,v-1.6,v+1.6,Granite);box(e-.3*(i+1)-.02,e-.3*i,flat-.3,y,v-1.6,v+1.6,Granite);}box(mu-2.4,mu+2.4,flat-.3,y,upper+.3*i,upper+.3*(i+1)+.02,Granite);}
        // Houses: twelve places, two of them make the square, one is a garden
        bool raised[4][3]={};const int garden=d.odds(.5)?0:3;for(int i=0;i<4;++i)for(int j=0;j<3;++j){if(j==2&&(i==1||i==2))continue;const double u=U(i)+wide/2,v=V_(j)+deep/2;
            if(i==garden&&j==1){for(int p:{-1,1})for(int q:{-1,1})greenAt(u+p*8-6.6,u+p*8+6.6,v+q*9.4-8,v+q*9.4+8,1.4);b.place(use.thing[ShoreUse::Baskets],{sx*u,flat,sz*v});continue;}
            const bool lifted=d.odds(.45);const double spin=d.odds(.5)?M_PI:0;
            if(j==2){                                                    // the front to the water: no hull sheds in a row there. One end is a high garden house over the hard, the other narrow merchants' houses of uneven height round a yard
                d.next();d.next();const Dice keep=d;d=Dice(count*977+i*31+5);const double x0=std::min(sx*U(i),sx*(U(i)+wide)),z0=std::min(sz*V_(j),sz*(V_(j)+deep));ground_=flat;
                if((i==0)==(count%2==0)){gard.mat=d.odds(.5)?White:Lime;gard.house(x0+1,x0+wide-1,z0+1,z0+deep-1,flat,d.of(17,27));}else blocks(x0,x0+wide,z0,z0+deep,1.5,5.4,70);
                ground_=deck;d=keep;continue;}
            raised[i][j]=lifted;if(lifted)b.place(plinth,{sx*u,flat,sz*v},spin);b.place(hulls[size_t(d.next()%hulls.size())],{sx*u,flat+(lifted?4.4:0),sz*v},spin,1,1,1,unsigned(d.next()));}
        for(int i=0;i<4;++i)for(int j=0;j<3;++j)if(raised[i][j])for(int way:{0,1}){const int p=i+(way?1:0),q=j+(way?0:1);if(p>3||q>2||!raised[p][q]||(way&&i==1))continue;const double u=U(i)+wide*(way?1:d.of(.2,.8)),v=V_(j)+deep*(way?d.of(.2,.8):1),l=way?gapU:gapV,y=flat+4.4;      // decks over the lanes from one raised house to the next
            if(way){box(u-.3,u+l+.3,y-.18,y,v-1.4,v+1.4,Timber);for(double e:{-1.4,1.32})box(u,u+l,y,y+1.05,v+e,v+e+.08,Dark);}else{box(u-1.4,u+1.4,y-.18,y,v-.3,v+l+.3,Timber);for(double e:{-1.4,1.32})box(u+e,u+e+.08,y,y+1.05,v,v+l,Dark);}}
        // Shade over the lanes: cloth in pieces, gaps between them for the wind, each on four poles
        const auto cloth=[&](double u0,double u1,double v0,double v1){const bool along=u1-u0>v1-v0;const double l=along?u1-u0:v1-v0;for(double p=1;p<l-4;){const double w=std::min(l-p-.5,d.of(4.5,7.5));if(d.odds(.68)){const double y=flat+d.of(4.6,5.6),a0=along?u0+p:u0,a1=along?u0+p+w:u1,c0=along?v0:v0+p,c1=along?v1:v0+p+w;for(int k=0;k<4;++k){const double t0=k/4.,t1=(k+1)/4.,s0=.9*t0*(1-t0),s1=.9*t1*(1-t1);const double q0=along?a0+(a1-a0)*t0:c0+(c1-c0)*t0,q1=along?a0+(a1-a0)*t1:c0+(c1-c0)*t1;const P A=along?P{sx*q0,y-s0,sz*(c0+c1)/2}:P{sx*(a0+a1)/2,y-s0,sz*q0},B=along?P{sx*q1,y-s1,sz*(c0+c1)/2}:P{sx*(a0+a1)/2,y-s1,sz*q1};const P x=(B-A).unit(),z=along?P{0,0,1}:P{1,0,0};Solid& q=b.put(Box,(A+B)*.5,{(B-A).size()/2+.01,.012,(along?c1-c0:a1-a0)/2},Cloth);q.u=x;q.w=z;q.v=z.cross(x);}
                for(double au:{a0+.08,a1-.08})for(double cv:{c0+.08,c1-.08})b.rod({sx*au,flat-.1,sz*cv},{sx*au,y+.03,sz*cv},.045,Timber);}p+=w+d.of(.6,2.2);}};
        for(int i=0;i<4;++i)for(double v:lanes)if(!(v>lanes[0]+1&&(i==1||i==2)))cloth(U(i),U(i)+wide,v-1.9,v+1.9);for(int i:{0,2})for(int j=0;j<3;++j)if(!(i==2&&j==2))cloth(U(i)+wide+.5,U(i+1)-.5,V_(j),V_(j)+deep);
        // The avenue to the square and the square itself, open to the water: palms in beds, stalls in the shade, a well
        for(int j=0;j<2;++j)for(int k=0;k<3;++k)greenAt(mu-1.7,mu+1.7,V_(j)+4+k*11.6,V_(j)+11+k*11.6,1.5);
        {const double u0=U(1),u1=U(2)+wide,v0=V_(2)+.6,v1=brink-1.6;openArea+=(u1-u0-16)*(v1-v0-8)*.6;const double back=sz>0?M_PI:0;int k=int(d.of(0,3.999));
            const auto shop=[&](double u,double v,double spin){b.place(shops[k++%4],{sx*u,flat,sz*v},spin,1,1,1,unsigned(d.next()));};      // rows of shops with arcades shut the square off on three sides; the avenue and two lanes lead in
            for(double u=mu-10;u-6>u0+7;u-=12)shop(u,v0+7.6,back);for(double u=mu+10;u+6<u1-7;u+=12)shop(u,v0+7.6,back);for(int i=0;i<2;++i){shop(u0+7.6,v0+16+12.*i,-M_PI/2*sx);shop(u1-7.6,v0+16+12.*i,M_PI/2*sx);}
            const double c0=v0+9,cm=(c0+v1)/2;b.place(hall,{sx*(mu-15),flat,sz*(cm+2.4)});                                    // left: the market hall. Right: a small square round a fountain, under sails
            const double fu=mu+19;b.ring(sx*fu,sz*(cm+1),flat-.3,flat+.62,3.1,3.1,.4,Granite);b.drum(sx*fu,sz*(cm+1),flat-.3,flat+.18,2.8,2.8,Dark);b.drum(sx*fu,sz*(cm+1),flat,flat+1.5,.34,.34,Ashlar);b.flare(sx*fu,sz*(cm+1),flat+1.4,flat+1.8,.4,1.2,1.2,false,Ashlar);
            for(int i:{-1,1})for(int j:{-1,1})greenAt(fu+i*9.5-2,fu+i*9.5+2,cm+1+j*6.4-1.7,cm+1+j*6.4+1.7,1.5);cloth(mu+5,u1-10,c0+.6,c0+4.4);cloth(mu+5,u1-10,v1-4.2,v1-.8);
            for(int i=0;i<6;++i)if(d.odds(.85))b.place(use.thing[d.odds(.7)?int(ShoreUse::Stall):int(ShoreUse::Baskets)],{sx*(mu+8+4.8*i),flat,sz*(c0+2.4)},back+d.of(-.06,.06));}
        // On the hard: boats hauled up, nets, sheds over the water, boats afloat; mangroves in silt behind a low sill where the water stands at every tide
        for(int i=0;i<9;++i){const double u=22+i*13.+d.of(-2,2),v=brink+d.of(6.5,11);if(u>e-46||std::abs(u-mu)<6||std::abs(u-mu-34)<16||!d.odds(.85))continue;b.place(use.boat[ShoreUse::Skiff],P{sx*u,high(v),sz*v}+n*.42);Copy& c=b.copies.back();c.u=d.odds(.5)?down:down*-1.;c.v=n;c.w=c.u.cross(n);for(double p:{-1.3,1.3})b.put(Box,P{sx*u,high(v),sz*v}+down*p+n*.12,{.75,.16,.12},Timber);}
        b.place(frame,{sx*(mu+34),flat-fall*9,sz*(brink+13)});for(int i=0;i<4;++i)b.place(rack,{sx*(24+13.5*i+(i>1?62:0)),flat,sz*(brink-1.1)},d.of(-.04,.04));for(int i=0;i<2;++i)b.place(shed,{sx*(26+13.*i),0,sz*(half-13)},sz>0?M_PI:0);
        for(int i=0;i<3;++i)boat(sx*(62+17.*i),sz*(half-5),d.of(-.3,.3),i==1?2:0);
        // Landing stages: planks on piles from the hard out over the water, deck 1.2 m up like every small stage of the game; nets on a line along one side, a lamp at the head, boats on both. No two of one length.
        for(int j=0;j<2;++j){const double u=j?108:51,v0=brink+(flat-1.2)/fall-1.6,v1=half-(j?3.5:8)-d.of(0,4),wide_=j?1.9:1.4,skew=d.of(-.05,.05);
            for(double v=v0;v<v1;v+=.24){const double w=d.of(-.07,.07);if(d.odds(.03))continue;box(u-wide_+w,u+wide_+w,1.13,1.2+d.of(-.012,.012),v,v+.215,Timber);}
            for(int s:{-1,1}){box(u+s*(wide_-.3)-.09,u+s*(wide_-.3)+.09,.86,1.13,v0,v1,Timber);for(double v=v0+2.4;v<v1+.2;v+=3.6){const double up=d.odds(.4)?2.1:1.35,x=sx*(u+s*wide_),z=sz*v;b.rod({x,std::min(-.4,high(v))-1.2,z},{x+skew,up,z},.15,Timber);b.rod({x,-.5,z},{x,.55,z},.165,SeaWeed);}}
            for(double v=v0+2.4;v<v1+.2;v+=3.6)box(u-wide_-.1,u+wide_+.1,.62,.86,v-.1,v+.1,Timber);
            b.place(rack,{sx*(u-wide_+.25),1.2,sz*((v0+v1)/2+3)},M_PI/2+d.of(-.02,.02));b.place(use.thing[ShoreUse::Nets],{sx*(u+.5),1.2,sz*(v0+5)},d.of(0,6));b.place(use.thing[ShoreUse::Baskets],{sx*(u+.4),1.2,sz*(v1-6)},d.of(0,6));
            b.place(post,{sx*(u+wide_-.35),1.2,sz*(v1-.8)},sz>0?M_PI:0);
            boat(sx*(u+wide_+1.5),sz*(v1-6),M_PI/2+d.of(-.06,.06),0);if(j)boat(sx*(u-wide_-1.7),sz*(v1-9),M_PI/2+d.of(-.06,.06),0);}
        {const double u0=e-42,u1=e-4,v0=brink+(flat+.1)/fall,v1=v0+9;for(double u=u0;u<u1-.5;u+=2.4)box(u,u+2.36,-3,.42+d.of(-.08,.06),v1,v1+.8,Quarry);for(double u:{u0-.8,u1})box(u,u+.8,-3,.45,v0-2,v1+.8,Quarry);box(u0,u1,-3,.16,v0-1.2,v1,SeaGarden);const double x0=std::min(sx*u0,sx*u1),x1=std::max(sx*u0,sx*u1),z0=std::min(sz*v0,sz*v1),z1=std::max(sz*v0,sz*v1);b.bed(x0+.3,x1-.3,.17,z0+.3,z1-.3,1.1,30,1,.1);openArea+=(u1-u0)*9;}
        // The edge to the water: broken kerb, loose stones, a shallow stair, mooring posts, nets, lamps where people work at night. Fixed by place, no dice.
        {const auto r=[&](int i,int s){return skin::rnd(i,count*13+s,77);};const double tide=brink+(flat-.55)/fall,line=brink+flat/fall;const auto lay=[&](double u,double v,double hx,double hy,double hz,double up,double turn,double tip,int m){Solid& q=b.put(Box,P{sx*u,high(v),sz*v}+n*up,{hx,hy,hz},m);const P a{std::cos(turn),0,std::sin(turn)};q.v=(n+a*tip).unit();q.w=a.cross(q.v).unit();q.u=q.v.cross(q.w);};
            for(double u=upper+1;u<e-1;){const int i=int(u*7);const double l=.8+.9*r(i,1);if(r(i,2)>.22&&std::abs(u-62)>3.2)lay(u+l/2,tide+.5*(r(i,3)-.5),l/2-.02,.17,.19,.02+.07*r(i,4),.09*(r(i,5)-.5),.12*(r(i,6)-.5),Granite);u+=l+.03;}
            for(int i=0;i<150;++i){const double u=upper+1+(e-upper-2)*r(i,11),v=line-2.6+5.4*(r(i,12)+r(i,13))*.5,s=.35+.65*r(i,14);lay(u,v,.42*s,.13*s,.25*s,.05*s,3.1*r(i,15),.7*(r(i,16)-.5),i%5?Granite:Quarry);}
            for(int i=0;i<13;++i){const double u=upper+5+(e-upper-10)*(i+.7*r(i,31))/13,v=tide-1.5+4*r(i,32),up=.85+.5*r(i,33);const P at{sx*u,high(v),sz*v};b.rod(at-P{0,.6,0},at+P{.10*(r(i,34)-.5),up,.10*(r(i,35)-.5)},.13+.04*r(i,36),Timber);b.rod(at+P{0,up-.26,0},at+P{0,up-.20,0},.19,Dark);}
            for(int i=0;i<4;++i)b.place(use.thing[ShoreUse::Nets],P{sx*(27+24.*i+6*r(i,41)),0,sz*(brink+3.2+2*r(i,42))}+P{0,high(brink+3.2+2*r(i,42)),0},6*r(i,43));
            for(double u:{35.,mu-9,mu+30,e-52}){const double v=brink+5.2;b.place(post,{sx*u,high(v)-.05,sz*v},sz>0?M_PI:0);}for(int j=0;j<2;++j){const double u=j?108:51,w=j?1.9:1.4,v0=brink+(flat-1.2)/fall-1.6;for(double o:{4.,17.})b.place(post,{sx*(u-w+.35),1.2,sz*(v0+o)},sx>0?M_PI/2:-M_PI/2);}}
        openArea+=(e-upper)*(half-brink)*.8;
        // Lamps: along the lanes, the edge of the hard and the promenade
        const auto light=[&](double u,double y,double v,double spin){b.place(post,{sx*u,y,sz*v},spin);};for(double v:lanes)for(int i=0;i<4;++i)light(U(i)+wide*.5,flat,v+1.7,sz>0?M_PI:0);for(int i=0;i<8;++i)light(col0+4+21*i,flat,brink-.5,sz>0?M_PI:0);for(int i=0;i<7;++i)light(e+1.,deck,upper+12+25*i,sx>0?M_PI/2:-M_PI/2);
    }
    // ---- one house of the kit on a lot; its front looks along -z before the turn
    void house(double x,double z,double spin,double wide,double deep,double high){
        Lot l;l.plan=true;l.at={4016+std::round(x+400*count),0,-2472+std::round(z)};l.low=-.3;l.wide=wide;l.deep=deep;l.high=high;l.epoch=int(d.of(0,4.999));l.seed=unsigned(d.next()>>33);l.use=d.odds(.55)?1:0;const auto c=kit.at(l,{x,ground_,z},spin);b.copies.insert(b.copies.end(),c.begin(),c.end());
    }
    void row(double a,double e,double at,int side,double deep,double lo,double hi,double trim=0){      // trim: so much shorter at both ends of the row, for an alley wide enough to walk through
             // side 0: front to -z, 1: +z, 2: -x, 3: +x
        for(double p=a;p<e-5.5;){double w=d.of(6,15.5);if(e-p-w<6.5)w=std::min(21.,e-p);if(d.odds(.94)){const double ta=p==a?trim:0,te=p+w>=e-5.5?trim:0,c=p+(w+ta-te)/2,h=.8+3.3*std::round(d.of(lo,hi)),in=d.of(0,.9),q=deep/2+in;const double g=(d.odds(.12)?.6:0)+ta+te;if(w-g<4.4){d.of(0,1);d.next();d.of(0,1);}else if(side<2)house(c,side?at-q:at+q,side?M_PI:0,w-g,deep-1,h);else house(side==3?at-q:at+q,c,side==3?-M_PI/2:M_PI/2,w-g,deep-1,h);}p+=w;}
    }
    void green(double x0,double x1,double z0,double z1){if(x1-x0<3||z1-z0<3)return;openArea+=(x1-x0)*(z1-z0);b.box(x0,x1,deck-.3,deck+.45,z0,z0+.35,Granite);b.box(x0,x1,deck-.3,deck+.45,z1-.35,z1,Granite);b.box(x0,x0+.35,deck-.3,deck+.45,z0+.35,z1-.35,Granite);b.box(x1-.35,x1,deck-.3,deck+.45,z0+.35,z1-.35,Granite);b.box(x0+.35,x1-.35,deck-.3,deck+.37,z0+.35,z1-.35,SeaGarden);b.bed(x0+.4,x1-.4,deck+.38,z0+.4,z1-.4,1.4,40,.6,.7);}
    // One field of a park: 0 grove, 1 meadow crossed by a path, 2 water garden with reeds, 3 orchard in rows
    int what_=0;
    void garden_(int kind,double x0,double x1,double z0,double z1){
        const double w=x1-x0,l=z1-z0;if(kind==0||w<24||l<24){green(x0,x1,z0,z1);return;}openArea+=w*l;
        const auto soil=[&](double a,double e,double p,double q,double deep,double wet,double care){b.box(a,e,deck-.3,deck+.13,p,q,SeaGarden);b.bed(a+.1,e-.1,deck+.14,p+.1,q-.1,deep,40,wet,care);};const auto kerb=[&](double a,double e,double p,double q){b.box(a,e,deck-.3,deck+.16,p,q,Granite);};
        if(kind==1){const int n=9;const double s=l/n,bend=d.of(-.25,.25),shift=d.of(.3,.7);for(int i=0;i<n;++i){const double t=(i+.5)/n,c=x0+w*(shift+bend*std::sin(t*M_PI*1.6)),a=std::clamp(c-1.5,x0+3,x1-6.);soil(x0,a,z0+s*i,z0+s*(i+1),i%4==1?1.1:.28,.55,.25);soil(a+3,x1,z0+s*i,z0+s*(i+1),i%4==3?1.1:.28,.55,.25);kerb(a-.12,a,z0+s*i,z0+s*(i+1));kerb(a+3,a+3.12,z0+s*i,z0+s*(i+1));}
            for(int i=0;i<2;++i)b.box(x0+w*.2+w*.5*i,x0+w*.2+w*.5*i+1.9,deck,deck+.45,z0-.75,z0-.3,Timber);return;}
        if(kind==2){const int n=std::max(3,int(l/7.5));const double s=l/n,way=x0+w*d.of(.35,.65);for(int i=0;i<n;++i){const double p=z0+s*i,q=p+s-1.5;soil(x0,way-1.1,p,q,i%3==1?.9:.5,1,.12);soil(way+1.1,x1,p,q,i%3==2?.9:.5,1,.12);b.box(x0,x1,deck-.3,deck+.02,q,q+1.5,Dark);for(double e:{q-.16,q+1.5})b.box(x0,x1,deck-.3,deck+.16,e,e+.16,Granite);b.box(way-1.1,way+1.1,deck+.12,deck+.24,p-.1,q+1.6,Timber);}return;}      // reed beds between narrow rills, a boardwalk across
        const int n=std::max(2,int(l/7));const double s=l/n;for(int i=0;i<n;++i)soil(x0,x1,z0+s*i+.9,z0+s*(i+1)-.9,1.2,.6,.9);
    }
    void lamps(double x0,double x1,double z,double spin,double step=24){const int n=std::max(1,int((x1-x0)/step));for(int i=0;i<n;++i)b.place(post,{x0+(x1-x0)*(i+.5)/n,deck,z},spin);}
    // Houses round a yard
    void yard(double x0,double x1,double z0,double z1,double lo,double hi){
        const double D=10.5,w=x1-x0,l=z1-z0;row(x0,x1,z0,0,D,lo,hi);if(l>2*D+3)row(x0,x1,z1,1,D,lo,hi);if(l<2*D+14||w<2*D+10)return;row(z0+D+1.5,z1-D-1.5,x0,2,D,lo,hi,1.6);row(z0+D+1.5,z1-D-1.5,x1,3,D,lo,hi,1.6);green(x0+D+3.5,x1-D-3.5,z0+D+3.5,z1-D-3.5);
    }
    void blocks(double x0,double x1,double z0,double z1,double lo,double hi,double most){
        const double w=x1-x0,l=z1-z0;if(std::max(w,l)<most){yard(x0,x1,z0,z1,lo,hi);return;}const double s=d.of(4,8)/2,t=d.of(.4,.6);
        if(w>l){const double c=x0+w*t;blocks(x0,c-s,z0,z1,lo,hi,most*d.of(.85,1.15));blocks(c+s,x1,z0,z1,lo,hi,most*d.of(.85,1.15));}else{const double c=z0+l*t;blocks(x0,x1,z0,c-s,lo,hi,most*d.of(.85,1.15));blocks(x0,x1,c+s,z1,lo,hi,most*d.of(.85,1.15));}
    }
    // Tall body of the monolith builders, faced on all four sides, with setbacks; above 260 m from whole panels.
    // A stage only gets narrower while it stays stout for the height still above it, so no body ends in a chimney. Ledges carry gardens and houses.
    void tall(double x,double z,double w,double l,double y,double h){
        const int n=h<60?1:2+int(d.of(0,2.6));double a=w,c=l,q=y,ox=x,oz=z;static const int mats[8]={Sand,Lime,Brick,Concrete,White,Ashlar,Ochre,Plaster};mono.mat=mats[int(d.of(0,7.999))];
        for(int i=0;i<n;++i){const double k=d.of(.6,.84),m=d.of(.6,.84),cut=q+(y+h-q)*d.of(.34,.62),na=a*k,nc=c*m;const bool last=i+1==n||std::min(na,nc)<std::max(18.,.17*(y+h-cut));const double e=last?y+h:cut,x0=ox-a/2,x1=ox+a/2,z0=oz-c/2,z1=oz+c/2;
            if(h>260){great.mass(x0,x1,q,e,z0,z1,mono.mat,2.6);great.face(x1,z1,M_PI,x1-x0,q,e,2.6);}
            else{const double t=std::clamp(.12*std::min(a,c),5.6,12.);b.box(x0+t,x1-t,q-1,e-.5,z0+t,z1-t,mono.mat);const auto shut=[](double,double){return false;};mono.wallAt(x0,z0,0,a,q,e,t,shut);mono.wallAt(x0,z1,M_PI/2,c,q,e,t,shut);mono.wallAt(x1,z0,-M_PI/2,c,q,e,t,shut);mono.wallAt(x1,z1,M_PI,a,q,e,t,shut);if(last)mono.roof(x0,x1,e,z0,z1);}
            const double nx=last?ox:ox+a*(1-k)*d.of(-.5,.5),nz=last?oz:oz+c*(1-m)*d.of(-.5,.5),lx0=nx-na/2,lx1=nx+na/2,lz0=nz-nc/2,lz1=nz+nc/2;
            if(last){if(h>260)crown(x0+3,x1-3,e,z0+3,z1-3);break;}
            ledge(x0,x1,e,z0,lz0,0);ledge(x0,x1,e,lz1,z1,1);side(x0,lx0,e,lz0,lz1);side(lx1,x1,e,lz0,lz1);great.rail(x0,x1,e,z0);great.rail(x0,x1,e,z1-.6);
            ox=nx;oz=nz;a=na;c=nc;q=e;}
    }
    static double mix_(double a,double e,double t){return a+(e-a)*t;}
    // One block, all four sides faced: single walls while it is small, whole panels when it is large
    void block(double x0,double x1,double y0,double y1,double z0,double z1){
        const double a=x1-x0,c=z1-z0,h=y1-y0;if(a<9||c<9||h<4)return;
        if(a>=40&&c>=40&&h>=90){great.mass(x0,x1,y0,y1,z0,z1,mono.mat,2.6);great.face(x1,z1,M_PI,a,y0,y1,2.6);return;}
        const double t=std::clamp(.12*std::min(a,c),3.4,12.);b.box(x0+t,x1-t,y0-1,y1-.5,z0+t,z1-t,mono.mat);const auto shut=[](double,double){return false;};
        mono.wallAt(x0,z0,0,a,y0,y1,t,shut);mono.wallAt(x0,z1,M_PI/2,c,y0,y1,t,shut);mono.wallAt(x1,z0,-M_PI/2,c,y0,y1,t,shut);mono.wallAt(x1,z1,M_PI,a,y0,y1,t,shut);mono.roof(x0,x1,y1,z0,z1);
    }
    // Tall masses: always one of the sea's five families (towers.hpp)
    enum Mass {Masses=SeaTowers::Families};
    void mass(int kind,double x,double z,double w,double l,double y,double h){sea.raise(kind%sea.most,x,z,w,l,y,h);}
    void side(double x0,double x1,double y,double z0,double z1){if(x1-x0>9&&z1-z0>9)great.garden(x0,x1,y,z0,z1);}
    // A ledge in front of (face 0: towards -z) or behind a body: houses against the wall where there is room, gardens before them.
    void ledge(double x0,double x1,double y,double z0,double z1,int face){
        const double deep=z1-z0;if(deep<6)return;const bool homes=deep>17&&x1-x0>30;const double D=10.5;if(homes){ground_=y;if(face)row(x0+4,x1-4,z0+D,1,D,1,3.4);else row(x0+4,x1-4,z1-D,0,D,1,3.4);ground_=deck;}
        const double p=face?(homes?z0+D+3:z0+1):z0+2,q=face?z1-2:(homes?z1-D-3:z1-1);if(q-p>4)great.garden(x0+2,x1-2,y,p,q);
    }
    // The top of a high body is lived on: houses round a garden.
    void crown(double x0,double x1,double y,double z0,double z1){great.rail(x0-3,x1+3,y,z0-3);if(x1-x0<34||z1-z0<30){great.garden(x0,x1,y,z0,z1);return;}ground_=y;row(x0,x1,z0+4,0,10.5,1,3);row(x0,x1,z1-1,1,10.5,1,3);ground_=deck;if(z1-z0>38)great.garden(x0,x1,y,z0+18,z1-15);}
    static double high_(double u){const double t=(u-380)/480;return t<.5?170+320*t:330+1060*(t-.5);}      // half of the high ones stay under 330 m: only a few rise far above their neighbours
    void plot(int what,double x0,double x1,double z0,double z1){
        const double w=x1-x0,l=z1-z0,x=(x0+x1)/2,z=(z0+z1)/2;
        if(what==Low)blocks(x0,x1,z0,z1,1.6,4.4,74);
        else if(what==Mid)blocks(x0,x1,z0,z1,3.6,9.4,92);
        else if(what==Park){openArea+=w*l*.1;for(int i=0;i<3;++i)for(int j=0;j<3;++j){const double a=x0+w*i/3+2.5,e=x0+w*(i+1)/3-2.5,p=z0+l*j/3+2.5,q=z0+l*(j+1)/3-2.5;if(i==1&&j==1){row(a+8,e-8,p+10,0,10,1,2.4);green(a,e,p+24,q);green(a,a+6,p,p+20);green(e-6,e,p,p+20);continue;}garden_((i*2+j+what_)%4,a,e,p,q);if(d.odds(.6))b.place(use.thing[ShoreUse::Baskets],{a-1,deck,p-1});}++what_;}
        else if(what==Market){openArea+=w*l*.42;                      // nine domed bays, stalls in narrow lanes round them, trees in between, houses on all four sides with a way in at every middle
            const double y=deck,D=11,s=15;for(int i=-1;i<=1;++i)for(int j=-1;j<=1;++j){const double cx=x+s*i,cz=z+s*j;b.groin(cx,cz,y+4,y+10,s/2,s/2,6.3,4.6,6.3,4.6,Ashlar);const bool eye=!i&&!j;b.dome(cx,cz,y+9.8,y+(eye?16.:13.4),eye?7.:6.2,eye?6.4:3.8,.45,eye?Copper:Lime);}
            for(int i=0;i<4;++i)for(int j=0;j<4;++j){const double cx=x+s*(i-1.5),cz=z+s*(j-1.5);b.box(cx-1.15,cx+1.15,y-.2,y+4.02,cz-1.15,cz+1.15,Ashlar);}const double R=1.5*s;for(int k:{-1,1}){b.box(x-R-.5,x+R+.5,y+9.9,y+10.9,z+k*R-.4,z+k*R+.4,Granite);b.box(x+k*R-.4,x+k*R+.4,y+9.9,y+10.9,z-R-.5,z+R+.5,Granite);}
            for(int i=-1;i<=1;++i)for(int j=-1;j<=1;++j)for(int k:{-1,1})if(d.odds(.8))b.place(use.thing[int(ShoreUse::Stall)],{x+s*i+k*3.4,y,z+s*j},k>0?-M_PI/2:M_PI/2);
            const double in=D+7;for(double pz=z0+in+3;pz<z1-in-3;pz+=7.4)for(double px=x0+in+2;px<x1-in-2;px+=4.6){const bool hall=std::abs(px-x)<R+5&&std::abs(pz-z)<R+5,way=std::abs(px-x)<3.4||std::abs(pz-z)<4;if(hall||way||!d.odds(.8))continue;const double r=d.of(0,1);b.place(use.thing[r<.72?int(ShoreUse::Stall):r<.82?int(ShoreUse::Baskets):r<.91?int(ShoreUse::Sacks):int(ShoreUse::Crates)],{px+d.of(-.5,.5),y,pz+d.of(-.4,.4)},(int((pz-z0)/7.4)%2?M_PI:0)+d.of(-.06,.06));}
            for(int i:{-1,1})for(int j:{-1,1})green(x+i*(R+13)-5,x+i*(R+13)+5,z+j*(R+13)-5,z+j*(R+13)+5);
            for(int k:{0,1}){const double a=k?x+4:x0,e=k?x1:x-4;row(a,e,z0,0,D,2,5.4);row(a,e,z1,1,D,3,6.4);}for(int k:{0,1}){const double a=k?z+4:z0+D+2,e=k?z1-D-2:z-4;row(a,e,x0,2,D,2,5,1.1);row(a,e,x1,3,D,2,5,1.1);}
            lamps(x0+20,x1-20,z0+D+4.5,0,22);lamps(x0+20,x1-20,z1-D-4.5,M_PI,22);lamps(x-R,x+R,z-R-2.5,0,15);lamps(x-R,x+R,z+R+2.5,M_PI,15);}
        else if(what==Terrace){const double a=w*d.of(.5,.62);gard.mat=d.odds(.5)?White:Lime;gard.house(x0+1,x0+a,z0+1,z0+l*.62,deck,d.of(38,96));blocks(x0+a+5,x1,z0,z1,2,5,58);blocks(x0,x0+a,z0+l*.62+5,z1,2,5,58);}
        else if(what==Stack){const double a=w*d.of(.42,.6);{const double b0=l*.52-4,c0=l*.5-3;mass(next_++,x0+1+a/2,z0+4+b0/2,a-6,b0-6,deck,d.of(80,170));mass(next_++,(x0+a+7+x1-3)/2,z1-3-c0/2,w-a-14,c0-6,deck,d.of(45,100));}blocks(x0+a+7,x1,z0,z0+l*.5-6,2,6,58);blocks(x0,x0+a,z0+l*.52+6,z1,2,6,58);}
        else{                                                         // one tall body somewhere inside the block, streets of houses along the block's edges, houses or gardens in what is left
            const bool high=what==High;const double D=10.5,g=D+6,h=high?high_(d.of(380,860)):d.of(110,250),a=high?d.of(96,w-2*g):d.of(66,118),c=high?d.of(88,l-2*g):d.of(60,108),cx=mix_(x0+g+a/2,x1-g-a/2,d.of(0,1)),cz=mix_(z0+g+c/2,z1-g-c/2,d.of(0,1));
            mass(next_++,cx,cz,a,c,deck,h);row(x0,x1,z0,0,D,2.4,6);row(x0,x1,z1,1,D,2.4,7);row(z0+D+1.5,z1-D-1.5,x0,2,D,2,5);row(z0+D+1.5,z1-D-1.5,x1,3,D,2,5);
            const auto fill=[&](double p0,double p1,double q0,double q1){if(p1-p0>30&&q1-q0>30)blocks(p0+4,p1-4,q0+4,q1-4,1.6,5,58);else green(p0+3,p1-3,q0+3,q1-3);};const double X0=x0+D,X1=x1-D,Z0=z0+D,Z1=z1-D;
            fill(X0,X1,Z0,cz-c/2);fill(X0,X1,cz+c/2,Z1);fill(X0,cx-a/2,cz-c/2,cz+c/2);fill(cx+a/2,X1,cz-c/2,cz+c/2);}
    }
    void boat(double x,double z,double yaw,int kind=-1){b.place(use.boat[kind<0?int(d.of(0,3.999)):kind],{x,0,z},yaw);}
    void goods(double x,double z,double yaw,double y){const double r=d.of(0,1);const int t=r<.3?ShoreUse::Crates:r<.45?ShoreUse::Barrels:r<.6?ShoreUse::Coil:r<.72?ShoreUse::Nets:r<.8?ShoreUse::Rack:r<.86?ShoreUse::Crane:r<.94?ShoreUse::Sacks:ShoreUse::Baskets;b.place(use.thing[t],{x,y,z},t==ShoreUse::Crane?yaw:yaw+d.of(-.3,.3));}
    int make(const int (&what)[4]){
        ++count;allArea+=tile*tile;openArea+=tile*tile-4*half*half;const int foot[4]={-1,-1,1,1},side[4]={-1,1,-1,1};
        bool wet[4];for(bool& s:wet)s=d.odds(.5);for(int k=0;k<4;++k)if(what[k]==Shore)wet[foot[k]<0?2:3]=false;const auto end=[&](int s){return wet[s]?half-.3:rim;};      // wet: on this side the houses rise straight out of the canal
        for(int k=0;k<4;++k){const double sx=foot[k],sz=side[k];const auto X=[&](double a,double e){return std::pair<double,double>{std::min(sx*a,sx*e),std::max(sx*a,sx*e)};};const auto Z=[&](double a,double e){return std::pair<double,double>{std::min(sz*a,sz*e),std::max(sz*a,sz*e)};};
            const auto ground=[&](double a,double e,double p,double q){const auto x=X(a,e),z=Z(p,q);b.box(x.first,x.second,-7,deck-.012,z.first,z.second,Pave);};
            if(what[k]==Shore){shore(sx,sz);continue;}
            if(what[k]==Summit){ground(0,half-6,0,half-6);const auto x=X(mid,end(sx<0?2:3)),z=Z(mid,end(sz<0?0:1));row(x.first,x.second,sz<0?z.first:z.second,sz<0?0:1,10.5,1.4,4.6);const auto g=X(150,end(sx<0?2:3)-2),e=Z(60,end(sz<0?0:1)-14);green(g.first,g.second,e.first,e.second);continue;}
            if(what[k]!=Basin){ground(0,half-6,0,half-6);const auto x=X(mid,end(sx<0?2:3)),z=Z(mid,end(sz<0?0:1));plot(what[k],x.first,x.second,z.first,z.second);continue;}
            // Basin of 94 x 141 m, open to the canal along z: 3 landings, sheds, cranes, moored boats
            const double a=seg,e=3*seg,p=seg,Q=half;openArea+=(e-a)*(Q-p);ground(0,a-6,0,half-6);ground(e+6,half-6,0,half-6);ground(a-6,e+6,0,p-6);
            for(int i=0;i<3;++i){const double c=p+seg*(i+.5);for(int s:{0,1}){const double x=sx*(s?e:a);const double yaw=(s?1:-1)*sx>0?M_PI/2:-M_PI/2;b.place(store[i%3],{x,0,sz*c},yaw);const double in=s?-1:1;b.place(landing[i],{x+sx*in*4.4,0,sz*c},yaw);if(d.odds(.85))boat(x+sx*in*7.2,sz*c+d.of(-9,9),M_PI/2+(d.odds(.5)?M_PI:0));if(d.odds(.5))goods(x+sx*in*1.8,sz*c+d.of(-14,14),yaw,land);goods(x-sx*in*4.2,sz*c+d.of(-15,15),yaw,deck);b.place(post,{x-sx*in*1.3,deck,sz*c-8},yaw);b.place(post,{x-sx*in*1.3,deck,sz*c+14},yaw);}}
            for(int i=0;i<2;++i)b.place(stairs[i],{sx*(a+seg*(i+.5)),0,sz*p},sz>0?M_PI:0);for(int i=0;i<3;++i)boat(sx*(a+20+26*i),sz*(p+104+d.of(0,24)),d.of(-.4,.4)+(i%2?M_PI/2:0),i==1?3:-1);
            const double ex=end(sx<0?2:3),ez=end(sz<0?0:1);{const auto x=X(mid,a-5.5),z=Z(mid,ez);blocks(x.first,x.second,z.first,z.second,1.6,4.4,60);}{const auto x=X(e+5.5,ex),z=Z(mid,ez);blocks(x.first,x.second,z.first,z.second,1.6,4,60);}{const auto x=X(a-1.5,e+1.5),z=Z(mid,p-5.5);blocks(x.first,x.second,z.first,z.second,1.6,4.4,60);}
            // What the sea asks for: boat sheds, a slipway, a floating market in the middle, nets drying on the quay
            for(int i=0;i<2;++i)b.place(shed,{sx*(a+22+12.*i),0,sz*(p+12)},sz>0?M_PI:0);b.place(slip,{sx*(e-14),0,sz*(p+.2)},sz>0?M_PI:0);
            for(int i=0;i<4;++i)for(int j=0;j<3;++j)if(d.odds(.8))b.place(raft,{sx*(a+30+11.5*i+d.of(-1,1)),0,sz*(p+62+13.*j+d.of(-1,1))},d.of(-.15,.15)+(d.odds(.5)?M_PI:0));
            for(int i=0;i<4;++i)b.place(rack,{sx*(i%2?a-2.4:e+2.4),deck,sz*(p+25+30*i)},M_PI/2+d.of(-.05,.05));
        }
        if(what[0]==Summit)sea.giant(giant_++,deck);
        // Quays round the island. yaw: turns the piece's inward z to the side's inward direction
        for(int s=0;s<4;++s){const double yaw=s==0?0:s==1?M_PI:s==2?M_PI/2:-M_PI/2;const auto at=[&](double along,double out)->P{return s==0?P{along,0,-out}:s==1?P{along,0,out}:s==2?P{-out,0,along}:P{out,0,along};};
            const bool low=d.odds(.7);for(int i=0;i<8;++i){const double c=-half+seg*(i+.5);
                if(s<2){const int k=(c>0?2:0)+(s?1:0);const double a=std::abs(c);if(what[k]==Shore||(what[k]==Basin&&a>seg&&a<3*seg))continue;}
                const bool step=low&&!wet[s]&&(i==1||i==2||i==5||i==6);if(step){b.place(store[int(d.of(0,2.999))],at(c,half),yaw);b.place(landing[int(d.of(0,2.999))],at(c,half+4.4),yaw);if(d.odds(.7)){const P q=at(c+d.of(-8,8),half+7);boat(q.x,q.z,yaw,d.odds(.75)?int(d.of(0,1.999)):2);}if(d.odds(.4)){P q=at(c+d.of(-15,15),half+2.4);goods(q.x,q.z,yaw,land);}}
                else b.place(!wet[s]&&d.odds(.25)?stairs[int(d.of(0,1.999))]:wall[int(d.of(0,3.999))],at(c,half),yaw);
                if(wet[s]){if(d.odds(.6)){const P q=at(c+d.of(-14,14),half+2.);boat(q.x,q.z,yaw,0);}continue;}
                if(!step&&d.odds(.3)){const P q=at(c+d.of(-2,6),half-2.7);b.place(rack,{q.x,deck,q.z},yaw);}
                for(double o:{-14.,9.}){const P q=at(c+o+d.of(-1,1),half-1.3);b.place(post,{q.x,deck,q.z},yaw);}for(int g=0;g<2;++g)if(d.odds(.6)){const P q=at(c+d.of(-21,21),half-d.of(2.4,3.2));goods(q.x,q.z,yaw,deck);}}}
        for(int s:{-1,1}){lamps(-rim,rim,s*(mid-1.2),s>0?M_PI:0,26);for(int i=0;i<13;++i)b.place(post,{s*(mid-1.2),deck,-rim+27.*i+10},s>0?-M_PI/2:M_PI/2);}
        b.place(bridge,{tile/2,0,0},0);b.place(bridge,{0,0,tile/2},M_PI/2);return kit.lib.f.add(b.take());
    }
    // A tower for the skyline, its foot at y = 0: as wide as its height asks for, never a chimney
    struct Tall {int part;double high,wide;int family;};
    Tall spire(double h,int family){static const double fat[SeaTowers::All]={.17,.20,.19,.25,.18,.20,.23,.26,.27,.26,.33};const double w=std::clamp(h*fat[family]*d.of(.88,1.2),64.,430.),l=w*(family==SeaTowers::Frame?d.of(.46,.62):d.of(.8,1.));sea.raise(family,0,0,w,l,0,h);b.box(-w*.4,w*.4,-60,.5,-l*.4,l*.4,Ashlar);return {kit.lib.f.add(b.take()),h,w,family};}
    Tall summit(int giant){static const double wide[SeaTowers::Giants]={270,310,380,205,230,215},high[SeaTowers::Giants]={1320,1480,1420,1900,1450,1050};sea.giant(giant,0);return {kit.lib.f.add(b.take()),high[giant],wide[giant],20+giant};}
    // A single body for the roots, the petals and the forks: its foot at y = 0
    int body(double h,int kind){
        const double w=std::clamp(12+.10*h+d.of(0,14)+.04*h*d.of(0,1),12.,230.),l=w*d.of(.66,1.);
        if(h<34){Lot q;q.plan=true;q.at={4016+std::round(d.of(-3000,3000)),0,-2472+std::round(d.of(-3000,3000))};q.low=-12;q.wide=d.of(7,20);q.deep=d.of(10,15);q.high=h;q.epoch=int(d.of(0,4.999));q.seed=unsigned(d.next()>>33);const auto c=kit.at(q,{0,0,0},0);b.copies.insert(b.copies.end(),c.begin(),c.end());}
        else if(h<200&&kind%3==0&&w>19){gard.mat=kind%2?White:Lime;gard.house(-w*.8,w*.8,-l*.8,l*.8,0,h);b.box(-w*.4,w*.4,-60,.5,-l*.4,l*.4,Lime);}
        else{const double most=h>150?64.:24.,W=std::max({w,most,.17*h});mass(kind,0,0,W,std::max(l,most*.94),0,h);b.box(-w*.4,w*.4,-60,.5,-l*.4,l*.4,Ashlar);}
        return kit.lib.f.add(b.take());
    }
};
}
