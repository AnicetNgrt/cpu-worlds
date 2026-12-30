#pragma once
// Quays of stone, one piece at a time, each with its own ends: natural bank may lie on either side. Read by civ-city.cpp after the house kit.
// Own axes of a piece: x along it, y height above the sea, z from the water into the land; the outer face is z = 0.
// All bodies are the kit's exact solids; small things that repeat (bollard, ring, drain, ladder) are parts stored once.
#include "house_at.hpp"
namespace civ {
struct QuayKit {
    enum Flag {EndLeft=1,EndRight=2,Water=4,Stairs=8,Ladder=16,Doors=32};
    int bollard,ring,drain,door,ladder,stones[4];
    explicit QuayKit(HouseKit& kit){
        Build b;const auto store=[&]{return kit.lib.f.add(b.take());};
        // Cast bollard, .62 m high: foot plate, waist, head wider than the waist so that a rope stays on it.
        b.drum(0,0,0,.05,.24,.24,Dark);b.drum(0,0,.05,.13,.185,.185,Dark);b.drum(0,0,.13,.44,.125,.125,Dark);b.put(Oval,{0,.51,0},{.205,.115,.205},Dark);for(int i=0;i<4;++i){const double a=M_PI/4+i*M_PI/2;b.put(Oval,{.205*std::cos(a),.055,.205*std::sin(a)},{.025,.018,.025},Rust);}bollard=store();
        // Mooring ring, 30 cm, hanging from an eye in a stone with a hollow worn by it.
        b.box(-.27,.27,-.36,.16,-.045,.2,Granite);b.put(Oval,{0,0,-.075},{.05,.05,.07},Rust);{Solid& q=b.put(Arch,{0,-.15,-.10},{.165,.165,.017},Rust);const double r=.80;const double v[8]={0,0,r,r,0,0,1,1};std::copy(v,v+8,q.s);}ring=store();
        // Drain: a stone spout that throws the water clear of the wall.
        b.box(-.19,.19,-.14,.20,-.05,.3,Granite);b.box(-.15,-.08,-.10,.05,-.30,0,Granite);b.box(.08,.15,-.10,.05,-.30,0,Granite);b.box(-.15,.15,-.14,-.08,-.32,0,Granite);b.box(-.08,.08,-.08,.10,-.055,-.045,Dark);drain=store();
        // Store or boat door, 2.4 m wide, 2.5 m high: two leaves of boards on straps, stone sill. Stands at the back of an arch.
        b.box(-1.4,1.4,-.12,0,-.35,.1,Granite);for(int i=0;i<12;++i){const double x=-1.2+.2*i;b.box(x+.004,x+.196,.02,2.5,-.07-.006*(i%3),0,Timber);}for(int s:{-1,1})for(double y:{.45,1.95}){b.box(s>0?.12:-1.15,s>0?1.15:-.12,y,y+.09,-.095,-.07,Rust);}for(int s:{-1,1})b.box(s>0?1.2:-1.32,s>0?1.32:-1.2,0,2.62,-.11,.05,Timber);b.box(-1.32,1.32,2.5,2.64,-.11,.05,Timber);door=store();
        // Dry stone, 2 m wide, 1 m high below y = 0, every stone a body of its own: courses of uneven height, joints never above each other
        for(int v=0;v<4;++v){Dice e(5003+v*17);std::vector<double> last,now;for(double y=0;y>-.999;){double r=e.of(.17,.31);if(1+y-r<.14)r=1+y;now.clear();for(double x=-1;x<.999;){double q=x+r*e.of(1.5,3.4);for(double l:last)if(std::abs(q-l)<.07)q=l+.12;if(1-q<r*.8)q=1;const double z=-e.of(.02,.07);b.loft(y-r+.006,y-.006,{(x+q)/2,(z+.12)/2,(q-x)/2-.006,(.12-z)/2,.025},{(x+q)/2+e.of(-.008,.008),(z+.13)/2,(q-x)/2-.012,(.11-z)/2,.025},Quarry);now.push_back(q);x=q;}last=now;y-=r;}
            b.box(-1,1,-1,0,0,.1,Dark);stones[v]=store();}
        // One metre of iron ladder, repeated downwards.
        for(int s:{-1,1})b.rod({.21*s,-1,-.14},{.21*s,0,-.14},.021,Rust);for(int i=0;i<3;++i)b.rod({-.21,-.17-i/3.,-.14},{.21,-.17-i/3.,-.14},.014,Rust);for(int s:{-1,1})b.rod({.21*s,-.5,-.14},{.21*s,-.5,.03},.014,Rust);ladder=store();
    }
    // A face of dry stone from x0 to x1, y0 to y1, its top edge at z
    void rubble(Build& b,Dice& d,double x0,double x1,double y0,double y1,double z)const{const int n=std::max(1,int(std::lround((x1-x0)/2.1))),m=std::max(1,int(std::lround((y1-y0)/1.05)));const double w=(x1-x0)/n,s=(y1-y0)/m;for(int j=0;j<m;++j)for(int i=0;i<n;++i)b.place(stones[int(d.of(0,3.999))],{x0+w*(i+.5),y1-s*j,z-.03*j},0,w/2,s,1,unsigned(d.of(1,1e6)));}
    // middle of the front edge (x, z north), spin, half length, width into the land, underside, top, water or paving in front, flags, seed
    void piece(Build& b,double x,double z,double spin,double half,double wide,double low,double top,double front,int flags,unsigned seed)const{
        const P at=b.at;const double yaw=b.yaw;b.at={x,0,z};b.yaw=spin;Dice d(seed*2654435761ull+11);const double h=top-front,lay=.24,L=2*half;const bool water=flags&Water;
        const double open=flags&Stairs?2.6:0,x0=-half,x1=half-open;                                 // the stairs take the right end
        const bool arcade=h>3.2;const double in=arcade?1.15:h>1.2?.10:.03;
        b.box(x0,half,low,top-lay,in,wide,Ashlar);
        b.box(x0,half,top-lay-.02,top-.020,.30,wide-.01,Slab);                                         // the bed the paving lies in: joints are swept full, 1 cm deep
        // Edge stones of uneven length with real joints, then paving in rows
        for(double a=x0;a<half-.05;){double l=d.of(.95,1.9);if(half-a-l<.7)l=half-a;const double lift=d.of(-.008,.008);b.box(a+.006,a+l-.006,top-lay-.02,top+lift,-.07+d.of(-.012,.012),d.of(.48,.80),Granite);a+=l;}
        // Courses run from the edge to the back, each split anew: no joint runs on along the quay
        if(wide>.8)for(double a=x0-d.of(0,.5);a<half-.02;){const double w=d.of(.46,.98),s=std::max(a,x0),e=std::min(a+w,half);if(e-s>.03)for(double z0=.42;z0<wide-.02;){double l=d.of(.55,1.55);if(wide-z0-l<.4)l=wide-z0;b.box(s+.003,e-.003,top-lay-.02,top-.010+d.of(-.004,.004),z0+.003,z0+l-.003,d.odds(.8)?Pave:Granite);z0+=l;}a+=w;}
        if(h<=.35){b.at=at;b.yaw=yaw;return;}
        if(arcade){
            const int n=std::max(1,int(std::lround((x1-x0)/4.6)));const double w=(x1-x0)/n,pier=.46,crown=top-lay-.55;const double r=w/2-pier,rise=std::min(r,std::max(.6,(crown-front)*.5)),spring=crown-rise;
            for(int i=0;i<n;++i){
                const double c=x0+w*(i+.5);b.arch(c,.5,spring,top-lay,w/2,.5,r,rise,Kit::Round,Ashlar);
                {Solid& q=b.put(Arch,{c,spring+(rise+.32)/2,-.012},{r+.32,(rise+.32)/2,.05},Granite);const double hy=(rise+.32)/2;const double v[8]={0,-1,r/(r+.32),rise/hy,0,-1,1,2};std::copy(v,v+8,q.s);}      // ring of cut stones round the arch
                const double sill=std::max(front+.45,low);if(flags&Doors&&!water&&crown-front>2.9&&d.odds(.6))b.place(door,{c,front+.12,1.14});
                else if(water&&d.odds(.5))b.box(c-r,c+r,low,sill,.55,1.2,Granite);                     // a bench or landing in the arch, just over the water
            }
            for(int i=0;i<=n;++i){const double c=x0+w*i,a=std::max(x0,c-pier),e=std::min(x1,c+pier);b.box(a,e,low,spring,0,1,Ashlar);b.loft(front-.25,front+.85,{(a+e)/2,.42,(e-a)/2+.10,.60},{(a+e)/2,.47,(e-a)/2+.02,.53},Granite);b.box(a-.05,e+.05,spring-.16,spring+.02,-.06,1.02,Granite);}
        }else{
            const double foot=std::max(low,front-1.2);rubble(b,d,x0,x1,foot,top-lay-.02,0);b.box(x0,x1,foot,top-lay-.02,.09,.5,Quarry);      // each metre stands 3 cm further out than the one above
            if(h>1.2){for(double a=x0+d.of(1.5,3);a<x1-1;a+=d.of(5.5,7.5))b.loft(foot,top-lay-.35,{a,.1,.52,.42},{a,.22,.36,.24},Granite);b.box(x0,x1,foot,front+.16,-.20,.3,Granite);}
        }
        // Free ends: a stouter corner of cut stone, turned round the corner
        for(int s:{-1,1})if(flags&(s<0?EndLeft:EndRight)){const double e=s*half;b.box(std::min(e,e-s*.75),std::max(e,e-s*.75)+0,low,top-lay-.021,-.09,.9,Granite);b.box(s>0?half-.02:-half-.06,s>0?half+.06:-half+.02,low,top-lay-.021,-.05,wide,Quarry);b.box(s>0?half-.3:-half-.07,s>0?half+.07:-half+.3,top-lay-.02,top+.004,.63,wide,Granite);}
        if(flags&Stairs){                                                                              // down along the wall into the water, usable at every level: the lowest step lies 1.2 m under it
            const double end=front-1.2,go=.31,up=.165;const int n=std::max(1,int(std::ceil((top-end)/up)));const double run=n*go,from=half-.4,out=1.75;
            for(int i=0;i<n;++i){const double y=top-(i+1)*up,a=from-go*(i+1);if(a<x0)break;b.box(a-.02,a+go,std::max(low,y-1.4),y,-out,0,Granite);}
            b.box(from,half,low,top-lay,-out,.1,Quarry);b.box(from,half,top-lay-.02,top,-out-.05,.6,Granite);
            const double q=std::min(run,from-x0);for(double a=0;a<q;a+=1.55){const double y=top-a/go*up;b.rod({from-a,y-.1,-out+.09},{from-a,y+.92,-out+.09},.022,Rust);}b.rod({from,top+.92,-out+.09},{from-q,top-q/go*up+.92,-out+.09},.026,Rust);
        }
        if(h>1.6)for(double a=x0+d.of(2,4);a<x1-1;a+=d.of(8,11))b.place(drain,{a,top-.72,arcade?0.:-.03});
        if(water&&h>.9){
            for(double a=x0+d.of(1.2,2.6);a<half-.5;a+=d.of(5.8,7.6))b.place(bollard,{a,top,.42},d.of(0,6));
            const double y=std::min(top-.75,front+1.15);for(double a=x0+d.of(2,3.5);a<x1-.6;a+=d.of(4.4,6.2))if(!arcade)b.place(ring,{a,y,-.10});
            if(flags&Ladder){const double a=x0+d.of(.35,.6)*(x1-x0)*.5;const int n=int(std::ceil(h+1.5));for(int i=0;i<n;++i)b.place(ladder,{a,top-i,-.06});for(int s:{-1,1})b.tube({a+.21*s,top,-.14},{a+.21*s,top+.9,-.05},{a+.21*s,top,.55},.021,Rust);}
        }
        b.at=at;b.yaw=yaw;
    }
};
}
