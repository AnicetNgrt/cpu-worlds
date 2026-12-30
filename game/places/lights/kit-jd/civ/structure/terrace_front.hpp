#pragma once
// Fronts of the high terraces: one exposed side of a terrace block at a time. The block itself stays as a core, 2.4 m further in.
// Own axes: x along the front, y height above the sea, z from the outer face (0) into the terrace. Doors, drains and rings are the quay kit's stored parts.
#include "quay.hpp"
#if __has_include("k7/quay_homes.hpp")
#include "k7/quay_homes.hpp"
#endif
namespace civ {
struct TerraceKit {
    enum Flag {Rail=1,Doors=2,EndLeft=4,EndRight=8,Paved=16,Steps=32};                // Ends: free outer corners. Paved: a quay piece lies on top and brings the coping. Steps: a public stair climbs this front, 1.9 m out from it (terraces.py has checked that nothing stands there)
    const QuayKit& shore;int bench;
    // With PERI_CIV_DOORS=FILE every door at street level is written down: east, height of the sill, north, direction out (x, z), kind
    static void note(const Build& b,double x,double y,double z,const char* kind){static FILE* f=std::getenv("PERI_CIV_DOORS")?std::fopen(std::getenv("PERI_CIV_DOORS"),"w"):nullptr;if(!f)return;const P p=b.at+b.turn({x,y,z}),o=b.turn({0,0,-1});std::fprintf(f,"%s %.3f %.3f %.3f %.4f %.4f\n",kind,p.x,p.y,p.z,o.x,o.z);std::fflush(f);}
    TerraceKit(HouseKit& kit,const QuayKit& q):shore(q){
        Build b;                                                                                       // stone bench, 2.2 m, on two feet, hollowed a little by use
        b.box(-1.1,1.1,.36,.46,-.22,.22,Granite);for(int s:{-1,1})b.box(s*.78-.14,s*.78+.14,-.02,.37,-.17,.17,Granite);bench=kit.lib.f.add(b.take());
    }
    // One breadth of a front, from x = a to e, standing on `foot`, up to `top`; low: underside
    mutable double openTo=2.55;                                                                      // depth to which the body behind this front is open
    mutable double lampAt=1e9;                                                                       // x of the street lamp before this front, .55 m out from the face; every front has one 3 m from its left end
    template<class Land>void section(Build& b,Dice& d,double a,double e,double low,double foot,double top,int use,int flags,const Land& land)const{
        const double L=e-a,h=top-foot;const int floors=std::max(1,int(std::lround(h/(use==1?d.of(3.1,3.7):d.of(4.3,5.6)))));const double tall=h/floors;const double wide=2.6;
#if __has_include("k7/quay_homes.hpp")
        // The houses agent's fronts (a2c83e464e2b0024c), only with PERI_CIV_QUAY_HOMES=1. They have dice of their own.
        // On a quay they build every breadth, whatever its use, since the body behind is opened for them there; elsewhere the homes only. Last two: use, and how much is free behind the upper edge (0: stay below it).
        if(QuayKit::theirHomes()&&(use==1||flags&Paved)){quay_homes::homes(b,a,e,low,foot,top,land,[&](double x,double y,double z){note(b,x,y,z,"home");},lampAt,use,0.,openTo);return;}
#endif
        if(use==2){                                                                                     // planted wall: dry stone, ledges with soil at uneven heights, a trough and its spout at the foot
            shore.rubble(b,d,a,e,low,top,0);b.box(a,e,low,top,.09,wide,Quarry);
            for(double y=foot+d.of(1.6,2.6);y<top-1.2;y+=d.of(1.7,2.9))for(double x=a+d.of(.4,2);x<e-1.2;){const double l=std::min(d.of(1.2,3.6),e-.3-x);if(l>.8){b.box(x,x+l,y-.16,y,-.48,.1,Granite);b.box(x,x+l,y,y+.20,-.48,-.41,Granite);for(int s:{0,1})b.box(x+s*(l-.07),x+s*(l-.07)+.07,y,y+.20,-.41,.05,Granite);b.box(x+.07,x+l-.07,y,y+.13,-.41,.02,Bark);b.bed(x+.08,x+l-.08,y+.13,-.41,.0,.35,1.6,.6,.45,true,true);}x+=l+d.of(.8,3.5);}
            const double x=(a+e)/2+d.of(-.2,.2)*L,g=land(x);b.box(x-1.3,x+1.3,g-.8,g+.62,-.95,-.80,Granite);for(int s:{-1,1})b.box(x+s*1.23-.08,x+s*1.23+.08,g-.8,g+.62,-.8,.05,Granite);b.box(x-1.15,x+1.15,g-.8,g+.50,-.8,.05,Pane);b.place(shore.drain,{x,g+1.25,-.02});return;
        }
        if(use==3){                                                                                     // rock left standing when the terrace was built: beds of uneven thickness, broken across, some standing out as ledges with a little soil
            b.box(a,e,low,top,.55,wide,Quarry);const double dip=d.of(-.10,.10);double y=low;while(y<top-.05){double t=d.of(.35,1.25);if(top-y-t<.3)t=top-y;const double bed=d.of(-.10,.34);
                for(double x=a;x<e-.05;){double l=t*d.of(1.1,3.4);if(e-x-l<.6)l=e-x;const double z=std::max(-.15,bed+d.of(-.12,.16)),lean=d.of(.0,.10),s=dip*(x+l/2-(a+e)/2)*.25;const double y0=std::max(low,y+s-.25),y1=std::min(top,y+t+s);if(y1-y0>.05){b.loft(y0,y1,{x+l/2,(z+1.)/2,l/2+.03,(1.-z)/2,.06},{x+l/2+d.of(-.04,.04),(z+lean+1.)/2,l/2-d.of(-.02,.05),(1.-z-lean)/2,.10},Rock);
                    if(y1<top-1.&&d.odds(.10))b.bed(x+.1,x+l-.1,y1-.02,z-.02,z+.30,.3,1.5,.6,.6,true,true);}x+=l;}
                y+=t;}
            return;
        }
        if(use==1){                                                                                     // homes: thick walls in one colour of plaster or stone, every opening a reveal of 30 cm
            const Mat coats[6]={Sand,Ochre,Pale,White,Rose,Ashlar};const int coat=coats[int(d.of(0,5.999))];const Mat paints[6]={Coat,Timber,Sage,Timber,Hull,Indigo};const int paint=paints[int(d.of(0,5.999))];const int n=std::max(2,int(std::lround(L/d.of(3.0,3.8))));const double v=L/n;b.box(a,e,low,top,.42,wide,Quarry);b.box(a,e,low,foot+.02,0,.42,Granite);
            for(int k=0;k<floors;++k){const double y0=foot+tall*k,y1=y0+tall;if(k)b.box(a,e,y0-.09,y0+.04,-.05,.42,d.odds(.5)?Granite:coat);
                for(int i=0;i<n;++i){const double x=a+v*(i+.5),g=std::max(land(x-v/2),land(x+v/2)),q0=x-v/2,q1=x+v/2;if(g>y0+1.4){b.box(q0,q1,y0,y1,0,.42,Granite);continue;}
                    const bool floor=g>y0-.9;const double base=floor?std::max(y0,g)+.12:y0+.04;const double p=d.of(0,1);const bool door=(floor&&i%2==int(d.of(0,1.99)))||(!floor&&p<.42);if(!floor&&p>.90){b.box(q0,q1,y0,y1,0,.42,coat);continue;}
                    const double r=door?.52:d.of(.42,.62),c=x+d.of(-.25,.25),o0=door?base:base+.85,o1=std::min(y1-.42,base+(door?2.18:2.12));if(o1-o0<.7){b.box(q0,q1,y0,y1,0,.42,coat);continue;}
                    b.box(q0,c-r,y0,y1,0,.42,coat);b.box(c+r,q1,y0,y1,0,.42,coat);b.box(c-r,c+r,y0,o0,0,.42,coat);b.box(c-r,c+r,o1,y1,0,.42,coat);b.box(c-r-.12,c+r+.12,o1,o1+.20,-.035,.2,Granite);b.box(c-r-.08,c+r+.08,o0-.09,o0,door?-.25:-.08,.42,Granite);
                    const auto pane=[&](double x0,double x1,double p0,double p1){b.box(x0,x1,p0,p1,.27,.30,Workpane);[&]{const auto o1_=int(d.of(1,90000));const auto o5_=int(d.of(0,5.999));Rooms::glaze(b.all.back(),o1_,v/2+((x0+x1)/2-x),(p0+p1)/2-base,v,o5_,1,std::max(2.4,tall-.3));}();};
                    if(door&&(floor||d.odds(.35))){for(int j=0;j<5;++j)b.box(c-r+2*r*j/5+.004,c-r+2*r*(j+1)/5-.004,o0,o1,.24-.004*(j%2),.30,floor?Timber:paint);b.put(Oval,{c+r*.7,o0+1.02,.21},{.03,.03,.03},Bronze);if(floor)note(b,c,o0,0,"home");}else pane(c-r+.05,c+r-.05,o0+.05,o1-.05);
                    for(int s:{-1,1})b.box(s<0?c-r:c+r-.05,s<0?c-r+.05:c+r,o0,o1,.22,.32,Timber);b.box(c-r,c+r,o1-.05,o1,.22,.32,Timber);b.box(c-r,c+r,o0,o0+.05,.22,.32,Timber);if(!door)b.box(c-.02,c+.02,o0,o1,.24,.30,Timber);
                    if(!door&&d.odds(.55))for(int s:{-1,1}){const double m=c+s*(r+r/2+.02);b.box(m-r/2,m+r/2,o0,o1,-.045,-.005,paint);for(double y=o0+.12;y<o1-.1;y+=.14)b.box(m-r/2+.05,m+r/2-.05,y,y+.05,-.055,-.04,paint);}
                    if(door&&!floor){const double z=-d.of(.85,1.15),u=std::min(v/2-.12,d.of(.95,1.5));b.box(x-u,x+u,y0-.10,y0+.04,z,.1,Granite);for(int s:{-1,1})b.loft(y0-.62,y0-.10,{x+s*(u-.25),-.02,.07,.06},{x+s*(u-.25),z*.42,.07,-z*.40},Granite);
                        for(double q=x-u+.03;q<x+u;q+=.13)b.rod({q,y0+.04,z+.05},{q,y0+1.02,z+.05},.008,Dark);for(int s:{-1,1})for(double w=z+.05;w<-.05;w+=.13)b.rod({x+s*(u-.03),y0+.04,w},{x+s*(u-.03),y0+1.02,w},.008,Dark);b.rod({x-u,y0+1.03,z+.05},{x+u,y0+1.03,z+.05},.02,Timber);for(int s:{-1,1})b.rod({x+s*(u-.03),y0+1.03,z+.05},{x+s*(u-.03),y0+1.03,0},.02,Timber);
                        if(d.odds(.5)){b.box(x-u+.08,x-u+.60,y0+.04,y0+.30,z+.12,z+.38,Clay);b.bed(x-u+.09,x-u+.59,y0+.29,z+.10,z+.52,.3,1.4,.6,.8,true);}}
                    else if(!floor&&!door&&d.odds(.25)){b.box(c-r,c+r,o0-.30,o0-.05,-.30,-.02,Timber);b.bed(c-r+.02,c+r-.02,o0-.06,-.42,.0,.25,1.2,.6,.8,true);}
                }}
            return;
        }
        // Vaults: at most five alike, then the breadth ends; upper rows are narrower or closed
        int n=std::clamp(int(std::lround(L/d.of(4.3,5.8))),1,5);for(int k=0;k<floors;){const int two=k==0&&floors>=4&&d.odds(.6)?2:1;const double y0=foot+tall*k,y1=y0+tall*two;if(k&&d.odds(.4)){shore.rubble(b,d,a,e,y0-.02,y1,.03);b.box(a,e,y0-.02,y1,.12,wide,Quarry);}else row(b,d,a,e,low,y0,y1,k&&d.odds(.35)?std::min(5,n+1):n,k==0,flags,land);k+=two;if(k<floors)b.box(a,e,y1-.13,y1+.05,-.09,1.2,Granite);}
    }
    template<class Land>void row(Build& b,Dice& d,double a,double e,double low,double y0,double y1,int bays,bool ground,int flags,const Land& land)const{
        const double v=(e-a)/bays,pier=std::min(.55,v*.13),r=v/2-pier,wide=2.6;b.box(a,e,std::max(low,y0-(ground?1.:0.)),y1,1.15,wide,Ashlar);
        for(int i=0;i<bays;++i){
            const double c=a+v*(i+.5),g=std::max(land(c-v/2),land(c+v/2)),crown=y1-.6,sill=std::max(y0,g);if(crown-sill<1.3){b.box(c-v/2,c+v/2,std::max(low,y0-1),y1,0,1.2,Ashlar);continue;}      // the slope covers this bay
            const double rise=std::min(r,std::max(.6,(crown-sill)*.45)),spring=crown-rise,ring=std::min(.3,pier*.6);b.arch(c,.5,spring,y1,v/2,.5,r,rise,Kit::Round,Ashlar);
            {Solid& q=b.put(Arch,{c,spring+(rise+ring)/2,-.012},{r+ring,(rise+ring)/2,.05},Granite);const double hy=(rise+ring)/2;const double u[8]={0,-1,r/(r+ring),rise/hy,0,-1,1,2};std::copy(u,u+8,q.s);}
            const double p0=std::max(low,y0-(ground?1.2:0.));for(int s:{-1,1}){const double x=c+s*v/2;b.box(std::min(x,x-s*pier),std::max(x,x-s*pier),p0,spring,0,1,Ashlar);b.box(std::min(x,x-s*(pier+.05)),std::max(x,x-s*(pier+.05)),spring-.15,spring+.02,-.05,1.02,Granite);}
            if(g>y0-1.2){if(flags&Doors&&r>1.45&&crown-g>2.9&&d.odds(.8)){b.place(shore.door,{c,g+.12,1.14});note(b,c,g+.12,0,"store");}}                 // land in front of the arch: a store or workshop
            else{b.box(c-r,c+r,y0-.02,y0+.85,.12,.42,Quarry);b.box(c-r,c+r,y0+.85,y0+.95,.06,.48,Granite);}               // higher up: a breast wall in the opening
        }
    }
    // middle of the front edge (x, z north), spin, half length, underside, top, land in front at the left and right end, flags, seed
    void front(Build& b,double x,double z,double spin,double half,double low,double top,double left,double right,int flags,unsigned seed)const{
        const P at=b.at;const double yaw=b.yaw;b.at={x,0,z};b.yaw=spin;Dice d(seed*2654435761ull+29);
        lampAt=-half+3.;{const auto k=shore.opened.find(QuayKit::spot(x,z));openTo=flags&Paved&&k!=shore.opened.end()?k->second:2.55;}const double x0=-half,x1=half,foot=std::min(left,right),h=top-foot,lay=.24,wide=2.6;const auto land=[&](double c){return left+(right-left)*std::clamp((c-x0)/(x1-x0),0.,1.);};
        double open[2]={1e9,1e9};                                                                      // where the stair arrives: no rail there
        // Coping, then a strip of paving behind it
        if(!(flags&Paved))for(double a=x0;a<x1-.05;){double l=d.of(.95,1.9);if(x1-a-l<.7)l=x1-a;{const double gap=.0015+[&]{const double g=.007*d.of(0,1);return g*d.of(0,1);}();[&]{const auto o3_=top+d.of(-.006,.006);const auto o4_=-.07+d.of(-.012,.012);b.box(a+gap,a+l-gap,top-lay-.02,o3_,o4_,.62,Quarry);}();};a+=l;}
        b.box(x0,x1,top-lay-.6,top-lay-.02,.0,wide,Ashlar);if(!(flags&Paved))b.box(x0,x1,top-lay-.02,top-.02,.6,wide,Pave);
        if(h<=3.2){
            const double low1=std::max(low,foot-1);shore.rubble(b,d,x0,x1,low1,top-lay-.02,0);b.box(x0,x1,low1,top-lay-.5,.09,wide,Quarry);
        }else{
            // The front is cut into houses' breadths of 8 to 20 m. Each has its own use, its own foot on the slope and its own storeys, so that nothing runs on for long:
            // vaults with workshops (never more than five alike in a row), homes with doors, balconies and windows into real rooms, planted walls with a trough at the foot
            const double xa=x0+(flags&EndLeft?1.6:0),xb=x1-(flags&EndRight?1.6:0);for(int s:{-1,1})if(flags&(s<0?EndLeft:EndRight))b.box(s<0?x0:xb,s<0?xa:x1,std::max(low,(s<0?left:right)-1.2),top-lay-.02,s<0?-.05:-.03,wide,Ashlar);
            if(flags&Steps){const double y0=std::max(low,foot-1.2);shore.rubble(b,d,xa,xb,y0,top-lay-.02,0);b.box(xa,xb,y0,top-lay-.02,.09,wide,Quarry);stair(b,d,xa,xb,low,top,land,open);}
            int last=-1;for(double a=flags&Steps?xb:xa;a<xb-.05;){double l=d.of(8,20);if(xb-a-l<6)l=xb-a;const double e=a+l;const double p=d.of(0,1);int use=p<.30?0:p<.80?1:2;if(use==2&&d.odds(.4))use=3;if(use==last)use=(use+1+int(d.of(0,1.99)))%3;last=use;section(b,d,a,e,std::max(low,std::min(land(a),land(e))-1.2),std::min(land(a),land(e)),top-lay-.02,use,flags,land);
                if(e<xb-.05)b.loft(std::max(low,land(e)-1.2),top-lay-d.of(.1,1.6),{e,.1,.46,.50},{e,.12,.36,.26},Granite);a=e;}
        }
        if(h>1.6)for(double a=x0+d.of(2,4);a<x1-1;a+=d.of(8,11))b.place(shore.drain,{a,top-.75,-.02});
        for(int s:{-1,1})if(flags&(s<0?EndLeft:EndRight)){const double e=s*half;b.box(std::min(e,e-s*.7),std::max(e,e-s*.7),std::max(low,(s<0?left:right)-1.2),top-lay-.02,-.08,.75,Granite);}
        if(flags&Rail){                                                                                // stone posts with two iron rails; benches behind, looking out
            const auto rail=[&](double x0,double x1){if(x1-x0<.5)return;const int n=std::max(1,int(std::lround((x1-x0)/2.4)));const double w=(x1-x0)/n,q=.20;for(int i=0;i<=n;++i){const double c=std::clamp(x0+w*i,x0+.11,x1-.11);b.box(c-.11,c+.11,top-.03,top+1.06,q-.11,q+.11,Granite);}
            for(double y:{.52,.98})b.rod({x0+.05,top+y,q},{x1-.05,top+y,q},.024,Rust);};if(open[0]<1e8){rail(x0,open[0]);rail(open[1],x1);}else rail(x0,x1);const double q=.20;
            for(double a=x0+d.of(3,5);a<x1-2;a+=d.of(8,13))if(a<open[0]-1.5||a>open[1]+1.5||open[0]>1e8)b.place(bench,{a,top,q+1.05});
        }
        b.at=at;b.yaw=yaw;
    }
    // A public stair up the face of a wall, 1.7 m wide, in flights one above the other with landings at both ends. Lowest flight solid, the upper ones slabs of stone let into the wall, on corbels
    template<class Land>void stair(Build& b,Dice& d,double xa,double xb,double low,double top,const Land& land,double* open)const{
        const double L=xb-xa,rest=1.5,run=L-2*rest;bool right=land(xa)<=land(xb);const double start=(right?land(xa):land(xb))+.02,H=top-start;const int F=std::max(1,int(std::ceil(H/(run*.58))));const int n=std::max(3,int(std::ceil(H/F/.172)));const double up=H/F/n,go=run/n,z0=-1.85,z1=.12;double y=start;
        for(int f=0;f<F;++f){const double s=right?1:-1,from=right?xa+rest:xb-rest;const auto x=[&](double t){return from+s*t;};
            for(int i=0;i<n;++i){y+=up;const double p=x(go*i),q=x(go*(i+1));const bool solid=f==0;b.box(std::min(p,q)-.012,std::max(p,q)+.012,solid?std::max(low,std::min(land(p),land(q))-.6):y-.30,y,z0,z1,Quarry);if(!solid&&i%3==1)b.loft(y-.75,y-.29,{(p+q)/2,-.02,.10,.08},{(p+q)/2,-.55,.10,.62},Granite);}
            const double e0=right?xb-rest:xa,e1=e0+rest;b.box(e0,e1,f==0?std::max(low,std::min(land(e0),land(e1))-.6):y-.32,y,z0,z1,Granite);if(f)for(double c:{e0+.3,e1-.3})b.loft(y-1.0,y-.31,{c,-.02,.13,.08},{c,-.75,.13,.85},Granite);
            // iron railing on the open side and round the landing
            const double w=z0+.07,ya=y-up*n,yb=y;for(int i=0;i<=n;i+=4){const double c=x(go*std::min(i,n)-.02);const double yy=ya+up*std::min(i,n);b.rod({c,yy-.05,w},{c,yy+1.0,w},.018,Dark);}for(double g:{.55,1.0})b.rod({x(0),ya+up+g,w},{x(run),yb+g,w},g>.9?.024:.014,Dark);for(double g:{.55,1.0})b.rod({e0+.03,yb+g,w},{e1-.03,yb+g,w},g>.9?.024:.014,Dark);const double o=right?e1-.05:e0+.05;for(double g:{.55,1.0})b.rod({o,yb+g,w},{o,yb+g,-.1},g>.9?.024:.014,Dark);b.rod({o,yb-.05,w},{o,yb+1.0,w},.02,Dark);
            if(f==F-1){open[0]=e0+.05;open[1]=e1-.05;}
            right=!right;}
        note(b,(land(xa)<=land(xb)?xa+rest/2:xb-rest/2),start,z0,"stair");
    }
    // Stairs with an inclined lift beside them. Middle (x, z north), spin (x runs along it), half length, width, height of the paving at the left and right end, seed.
    // Steps take 3.2 m on the side of z < 0, the lift's track the rest. The body underneath is a block of the place, .9 m lower.
    void climb(Build& b,double x,double z,double spin,double half,double wide,double left,double right,unsigned seed)const{
        const P at=b.at;const double yaw=b.yaw;b.at={x,0,z};b.yaw=spin;Dice d(seed*2654435761ull+53);const double L=2*half,rise=right-left,h=wide/2,line=rise/L;const auto level=[&](double a){return left+(a+half)*line;};
        const bool steep=std::abs(line)>.55;const int n=std::max(1,int(std::lround(std::abs(rise)/(std::abs(line)>.66?.20:.165)))),rest=steep?0:n/14;      // too steep for a public stair: service steps beside the lift, without landings
        const double up=rise/n,flat=1.3,go=(L-rest*flat)/n;const double s0=-h+.35,s1=-h+3.55;double a=-half,y=left;
        const int lead=rise>0?1:0;                                                                    // a tread belongs to the step's upper edge
        for(int i=0;i<n;++i){const double e=a+go,t=y+up*lead;const double m=(s0+s1)/2+d.of(-.35,.35);b.box(a-.02,e+.02,t-1.25,t,s0,m-.003,Granite);b.box(a-.02,e+.02,t-1.25,t,m+.003,s1,Granite);y+=up;a=e;
            if(i%14==13&&int(i/14)<rest){b.box(a,a+flat,y-1.25,y,s0,s1,Pave);a+=flat;}}
        for(double z0:{-h,s1,h-.35}){for(double q=-half;q<half-.05;){const double e=std::min(half,q+1.5),hi=std::max(level(q),level(e))+.32;b.box(q+.004,e-.004,std::min(level(q),level(e))-1.3,hi,z0,z0+.35,Granite);q=e;}}                       // cheeks, stepping with the slope
        const double r0=(s1+.35+h-.35)/2,gauge=.72;for(double q=-half+.4;q<half;q+=.8)b.box(q-.11,q+.11,level(q)-1.2,level(q)-.02,r0-1.05,r0+1.05,Slab);
        for(double q=-half;q<half-.05;q+=1.)b.box(q,std::min(half,q+1),level(q)-1.4,std::min(level(q),level(std::min(half,q+1)))-.14,s1+.35,h-.35,Earth);
        for(int s:{-1,1}){const double c=r0+s*gauge;b.rod({-half+.2,level(-half+.2)+.05,c},{half-.2,level(half-.2)+.05,c},.045,Rust);}b.rod({-half+.2,level(-half+.2)+.02,r0},{half-.2,level(half-.2)+.02,r0},.018,Dark);      // rails and the rope
        // Handrails on both sides of the steps
        for(double c:{s0+.09,s1-.09}){for(double q=-half+.3;q<half-.2;q+=2.4)b.rod({q,level(q)-.1,c},{q,level(q)+1.0,c},.021,Rust);b.rod({-half+.3,level(-half+.3)+1.0,c},{half-.2,level(half-.2)+1.0,c},.026,Rust);}
        // The cabin, level on a frame, somewhere on its way: open at the uphill end, glass on the other sides, two benches
        const double q=half*d.of(-.75,.75),f=std::max(level(q-1.5),level(q+1.5))+.42;for(int s:{-1,1})for(int e:{-1,1}){b.rod({q+e*1.2,level(q+e*1.2)+.05,r0+s*gauge},{q+e*1.2,f,r0+s*gauge},.06,Rust);b.box(q+e*1.42-.045,q+e*1.42+.045,f,f+2.35,r0+s*.95-.045,r0+s*.95+.045,Rust);}
        b.box(q-1.55,q+1.55,f-.12,f,r0-1.05,r0+1.05,Timber);b.box(q-1.65,q+1.65,f+2.35,f+2.47,r0-1.12,r0+1.12,Copper);for(int s:{-1,1}){b.box(q-1.38,q+1.38,f,f+.85,r0+s*.95-.03,r0+s*.95+.03,Timber);b.box(q-1.38,q+1.38,f+.87,f+2.33,r0+s*.95-.006,r0+s*.95+.006,Pane);b.box(q-1.2,q+1.2,f+.42,f+.47,r0+s*.72-.2,r0+s*.72+.2,Timber);}
        b.at=at;b.yaw=yaw;
    }
};
}
