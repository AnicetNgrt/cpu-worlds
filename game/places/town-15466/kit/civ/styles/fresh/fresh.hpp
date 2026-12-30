#pragma once
// Three ways of building, each with its own load path. Stands alone: only the kit's basic bodies. No lamps, no rooms behind the panes yet; beds and openings are LISTED for their owners.
// Frame of a plot: front -z, x right, y = 0 the ground. Metres.
#include "bodies.hpp"
#include <array>
#include <vector>
namespace civ::fresh {
struct Bed {P at;double hx,hz,soil,yaw;bool hangs;};               // earth open to the sky: for the plants
struct Opening {P at,out;double w,h;};                             // glazed or open: for the rooms and lamps later
struct Work {
    Kit b;Dice d;std::vector<Bed> beds;std::vector<Opening> open;
    explicit Work(unsigned seed):d(uint64_t(seed)*2654435761u+41){}
    Solid& bar(P c,P u,P v,P h,int m){Solid& q=b.put(Box,c,h,m);u=u.unit();v=(v-u*u.dot(v)).unit();q.u=b.turn(u);q.v=b.turn(v);q.w=b.turn(u.cross(v));return q;}
};

// ---- RING: segments under tension -------------------------------------------------------------------------------------------------
// A ring is a chain of cast wedges. Nothing glues them: ropes of steel round the outside press them together, as hoops do a barrel. So a ring may stand on its edge, sunk into the ground,
// lean on another one that passes through it, or be broken open: then the ropes run on through the air to an anchor, and one sees what holds it.
//   2 m     a dry joint as wide as a finger, a rope as thick as an arm in its saddle, a turnbuckle, worn numbers of the segments' moulds
//   30 m    wedges, each with its own mouth, some empty; ropes crossing the gap; a garden on the ground inside the ring
//   1 km    upright hoops of unequal size passing through one another, one of them open like a C
struct Tension:Work {
    using Work::Work;
    // One wedge of the ring: c middle, X and Y the ring's plane, N its axis; angles a0..a1, radii r0..r1, half depth z.
    void wedge(P c,P X,P Y,double a0,double a1,double r0,double r1,double z,double off,int m){
        const double a=(a0+a1)/2,t=sure::tan((a1-a0)/2);const P r=X*sure::cos(a)+Y*sure::sin(a),u=Y*sure::cos(a)-X*sure::sin(a),n=X.cross(Y);const double in=r0*t-.012,out=r1*t-.012,M=std::max(out,z);
        Solid& q=b.put(Loft,c+r*((r0+r1)/2)+n*off,{M,(r1-r0)/2,M},m);q.u=b.turn(u);q.v=b.turn(r);q.w=b.turn(u.cross(r));const double v[8]={(in+out)/2/M,z/M,(out-in)/2/M,0,0,0,0,0};std::copy(v,v+8,q.s);
    }
    void rope(P c,P X,P Y,double a0,double a1,double r,double off,double thick){      // follows the ring in short arcs
        const P n=X.cross(Y);const int k=std::max(1,int(std::ceil((a1-a0)/.35)));const auto at=[&](double a,double q){return c+(X*sure::cos(a)+Y*sure::sin(a))*q+n*off;};for(int i=0;i<k;++i){const double s=a0+(a1-a0)*i/k,e=a0+(a1-a0)*(i+1)/k;b.tube(at(s,r),at((s+e)/2,r/sure::cos((e-s)/2)),at(e,r),thick,Dark);}
    }
    // yaw turns the ring's plane about the vertical; gap0..gap1 (angles, 0 = right, pi/2 = top) is where it stands open. Ground at y = 0.
    void ring(P c,double yaw,double R,double thick,double z,double gap0,double gap1,double lean){
        const P X{sure::cos(yaw),0,-sure::sin(yaw)},side=X.cross({0,1,0}),Y=(P{0,1,0}+side*lean).unit(),n=X.cross(Y);const int N=std::max(14,int(std::lround(2*M_PI*R/3.4)));const double da=2*M_PI/N,r0=R-thick;const bool broken=gap1>gap0;
        const auto inGap=[&](double a){a=std::fmod(a+4*M_PI,2*M_PI);return broken&&a>gap0&&a<gap1;};
        for(int i=0;i<N;++i){const double a=(i+.5)*da,s=sure::sin(a);if(inGap(a))continue;const double y=(c+Y*(R*s)).y;if(y<-6)continue;const double A=i*da,E=A+da,jog=d.of(-.05,.05);
            const bool live=y>2.2&&d.odds(.82);if(!live){wedge(c,X,Y,A,E,r0,R,z,jog,d.odds(.8)?Concrete:Cast);continue;}
            wedge(c,X,Y,A,E,R-.55,R,z,jog,Concrete);wedge(c,X,Y,A,E,r0,r0+.45,z,jog,Concrete);const double w=.32/((r0+R)/2);wedge(c,X,Y,A,A+w,r0+.4,R-.5,z,jog,Concrete);wedge(c,X,Y,E-w,E,r0+.4,R-.5,z,jog,Concrete);      // a hollow wedge: outer and inner slab, two cheeks
            for(int e:{-1,1}){const P rr=X*sure::cos(a)+Y*sure::sin(a),u=Y*sure::cos(a)-X*sure::sin(a),o=n*(e*(z-1.1)+jog),m=c+rr*((r0+R)/2)+o;const double hw=(r0+R)/2*da/2-.34,hh=(thick-1.)/2;bar(m,u,rr,{hw,hh,.02},Pane);bar(m,u,rr,{hw,.05,.06},Bronze);bar(m,u,rr,{.05,hh,.06},Bronze);open.push_back({m,n*double(e),2*hw,2*hh});}
            {const double level=y,half=thick*.5;(void)half;const P m=c+(X*sure::cos(a)+Y*sure::sin(a))*((r0+R)/2);b.put(Box,{m.x,level-.1,m.z},{std::max(.6,(r0+R)/2*da/2*std::abs(s)-.3+.5*thick*std::abs(sure::cos(a))*.5),.08,z-1.2},Timber,yaw);}      // a floor that is level, whatever the wedge does
        }
        // two or three ropes round the outside; saddles; at a gap they leave the ring and cross it, taut
        const int ropes=z>3?3:2;for(int k=0;k<ropes;++k){const double off=(k-(ropes-1)/2.)*z*.62;const double from=broken?gap1:0,to=broken?gap0+2*M_PI:2*M_PI;rope(c,X,Y,from,to,R+.14,off,.085);for(int i=0;i<N;i+=2){const double a=i*da;if(inGap(a)||inGap(a+.02))continue;const P r=X*sure::cos(a)+Y*sure::sin(a),u=Y*sure::cos(a)-X*sure::sin(a);bar(c+r*(R+.06)+n*off,u,r,{.28,.09,.24},Rust);}
            if(broken){const P p=c+(X*sure::cos(gap0)+Y*sure::sin(gap0))*(R+.14)+n*off,q=c+(X*sure::cos(gap1)+Y*sure::sin(gap1))*(R+.14)+n*off;b.rod(p,q,.085,Dark);const P m=(p+q)*.5,u=(q-p).unit();b.rod(m-u*.7,m+u*.7,.17,Bronze);for(double t:{-.45,.45})b.rod(m+u*t-n*.3,m+u*t+n*.3,.03,Dark);}}
        for(int e:{-1,1}){const P f=c+X*(e*std::sqrt(std::max(0.,R*R-c.y*c.y))*.97);b.put(Box,{f.x,.2,f.z},{thick*.75,1.4,z+.8},Rock,yaw);}      // where it goes into the ground it is bedded in rock
    }
    void garden(P c,double r){                                      // the ground inside: beds in broken rings, a basin
        for(int k=0;k<3;++k){const double q=r*(.34+.24*k);for(double a=d.of(0,1);a<6.0;){const double l=d.of(.5,1.3);const double hx=q*l/2*.92;const P m{c.x+q*sure::cos(a+l/2),0,c.z+q*sure::sin(a+l/2)};const double yaw=-(a+l/2)-M_PI/2;b.put(Box,m+P{0,.2,0},{hx,.28,.8},Concrete,yaw);b.put(Box,m+P{0,.46,0},{hx-.12,.04,.68},Earth,yaw);beds.push_back({m+P{0,.5,0},hx-.15,.65,.5,yaw,false});a+=l+d.of(.12,.4);}}
        b.ring(c.x,c.z,-.4,.5,r*.17,r*.17,.3,Concrete);b.drum(c.x,c.z,-.4,.36,r*.15,r*.15,Pane);
    }
    void place(double W,double D){                                   // the usual place: a large ring, a middle one passing through it, a small open one
        const double R=std::min(W*.36,D*.62);ring({-W*.12,R*.42,0},0,R,5.2,3.4,0,0,.05);ring({-W*.12+R*.98,R*.22,.0},M_PI/2+.12,R*.66,4.6,2.8,.35,1.15,-.06);ring({-W*.12-R*.95,R*.12,-D*.12},1.05,R*.42,4.,2.4,1.9,2.75,.0);garden({-W*.12,0,0},R*.55);
    }
};

// ---- SHIP: hulls taken apart and used again -------------------------------------------------------------------------------------------
// Everything comes from a hull: plates overlap like shingles and are riveted to frames, frames stand on a keel. Turned over, the keel is the ridge, the frames are the hall, hatches are doors.
//   2 m     lapped plates with rows of rivets, old paint in bands, a hatch with a coaming to step over, the frame's foot in a stone shoe
//   30 m    an upturned hull as a roof; where plates are missing the frames show, glazed between; a second, sliced hull leans on it
//   1 km    long backs with a sharp ridge, bow and stern drawn up, lying side by side like boats on a beach
struct Hulls:Work {
    using Work::Work;
    struct Hull {P at;double yaw,L,B,H,lift;};                      // half length, half width, height of the keel over the gunwale; the gunwale stands `lift` over the ground
    static double plan(double t){return sure::pow(std::max(0.,1-sure::pow(std::abs(t),2.6)),.8);}      // t -1..1 along the ship
    static P skin(const Hull& h,double t,double s){                 // s 0 at the gunwale, 1 at the keel
        const double f=plan(t),rise=h.H*(1+.16*sure::pow(std::abs(t),3)),x=t*h.L*(1-.05*s);return {x,h.lift+rise*sure::pow(sure::sin(s*M_PI/2),.86)*(.35+.65*sure::pow(f,.35)),h.B*f*sure::pow(sure::cos(s*M_PI/2),.62)};
    }
    void hull(const Hull& h,double bare0,double bare1,int door){      // bare0..bare1: the stretch where plates are gone and glass stands between the frames
        const P was=b.at;const double yaw=b.yaw;b.at=was+b.turn(h.at);b.yaw=yaw+h.yaw;const int N=std::max(10,int(h.L*2/1.9)),S=std::max(5,int((h.H+h.B)/1.15));const int band=int(d.of(1,S-2));const int coat[4]={Sheet,SheetOchre,SheetSlate,SheetRed};const int own=coat[size_t(d.of(0,3.99))];
        for(int e:{-1,1}){const auto at=[&](double t,double s){P p=skin(h,t,s);p.z*=e;return p;};
            for(int j=0;j<S;++j)for(int i=0;i<N;++i){const double shift=j%2?.5:0,t0=std::max(-.985,-1+2*(i+shift)/N),t1=std::min(.985,-1+2*(i+1+shift)/N),s0=double(j)/S,s1=double(j+1)/S,tm=(t0+t1)/2;if(t1-t0<.01)continue;
                const P a=at(t0,s0),c=at(t1,s0),g=at(t0,s1),k=at(t1,s1),m=(a+c+g+k)*.25,u=(c+k)-(a+g),v=(g+k)-(a+c);P n=u.cross(v).unit();if(n.z*e<0||(std::abs(n.z)<.05&&n.y<0))n=n*-1.;const double hu=u.size()/4,hv=v.size()/4;if(hu<.05||hv<.03)continue;
                if(e<0&&door>=0&&j<2&&i==door)continue;
                if(tm>bare0&&tm<bare1&&j>0&&j<S-1){bar(m-n*.10,u,v,{hu*.96,hv,.012},Pane);bar(m-n*.08,u,v,{hu,.035,.05},Bronze);open.push_back({m,n,2*hu,2*hv});continue;}
                const int mat=j==band?SheetRed:d.odds(.09)?Rust:d.odds(.08)?SheetBare:own;bar(m+n*(.02+.018*(j%2)),u,v,{hu+.05,hv+.07,.012},mat);      // laps over the plate below it
                if((i+j)%2==0)for(int r=0;r<5;++r)b.put(Oval,m+n*(.045+.018*(j%2))-v.unit()*(hv-.02)+u.unit()*(hu*(-.8+.4*r)),{.022,.022,.022},Dark);}
            for(int i=0;i<=N/2;++i){const double t=std::clamp(-1+4.*i/N,-.94,.94);const int k=5;for(int j=0;j<k;++j){const P a=at(t,double(j)/k)*1.,c=at(t,double(j+1)/k),in{0,-.16,-.16*e};b.rod(a+in,c+in,.10,Rust);}
                const P f=at(t,0);b.box(f.x-.14,f.x+.14,.0,h.lift+.1,f.z-.16*e-.14,f.z-.16*e+.14,Rust);b.box(f.x-.38,f.x+.38,-.8,.35,f.z-.16*e-.38,f.z-.16*e+.38,Quarry);}      // each frame stands in a stone shoe
            for(int i=0;i<N;++i){const P a=at(std::max(-.96,-1+2.*i/N),0),c=at(std::min(.96,-1+2.*(i+1)/N),0);if((c-a).size()>.1)bar((a+c)*.5,c-a,{0,1,0},{(c-a).size()/2+.02,.16,.10},Timber);}}
        for(int i=0;i<N;++i){const P a=skin(h,-1+2.*i/N*.995+.0025,1),c=skin(h,-1+2.*(i+1)/N*.995+.0025,1);bar((a+c)*.5+P{0,.10,0},P{c.x-a.x,c.y-a.y,0},{0,1,0},{(c-a).size()/2+.05,.30,.13},Timber);}      // the keel is the ridge beam
        if(door>=0){const double t=-1+2*(door+.5)/N;const P f=skin(h,t,0);const double z=-f.z-.05,y=.0;b.box(f.x-1.0,f.x-.62,y,2.5,z-.12,z+.5,Rust);b.box(f.x+.62,f.x+1.0,y,2.5,z-.12,z+.5,Rust);b.box(f.x-1.0,f.x+1.0,2.3,2.62,z-.16,z+.5,Rust);b.box(f.x-.62,f.x+.62,y,.24,z-.14,z+.4,Rust);{Solid& q=b.put(Box,{f.x-.62-.42,1.28,z-.55},{.045,1.0,.58},SheetOchre,.35);(void)q;}open.push_back({{f.x,1.27,z},{0,0,-1},1.24,2.06});for(int i=0;i<2;++i)b.box(f.x-.9,f.x+.9,-.4,.16-.14*i,z-.55-.4*i,z-.1,Quarry);}      // a hatch: a coaming to step over, the leaf swung open
        b.box(-h.L*.86,h.L*.86,-.5,.04,-h.B*.55,h.B*.55,Timber);b.at=was;b.yaw=yaw;
    }
    // A slice of a hull stood on its cut: a gable house of frames and decks. n frames, open to the front.
    void slice(P at,double yaw,double B,double H,double len){
        const P was=b.at;const double y0=b.yaw;b.at=was+b.turn(at);b.yaw=y0+yaw;const int n=std::max(2,int(len/1.6)),k=9;const auto half=[&](double y){return B*sure::pow(std::max(0.,1-sure::pow(y/H,2.4)),.6);};
        for(int i=0;i<=n;++i){const double z=-len/2+len*i/n;for(int e:{-1,1}){for(int j=0;j<k;++j){const double a=H*j/k,c=H*(j+1)/k;b.rod({e*half(a),a,z},{e*half(c),c,z},.12,Rust);}b.box(e*B-.36,e*B+.36,-.7,.3,z-.36,z+.36,Quarry);}}
        for(int e:{-1,1})for(int j=0;j<k;++j){const P a{e*half(H*j/k),H*j/k,0},c{e*half(H*(j+1)/k),H*(j+1)/k,0};const P m=(a+c)*.5+P{e*.12,.05,0};for(int i=0;i<n;++i){if(d.odds(.10)){open.push_back({m+P{0,0,-len/2+len*(i+.5)/n},{double(e),0,0},len/n,(c-a).size()});bar(m+P{0,0,-len/2+len*(i+.5)/n},{0,0,1},c-a,{len/n/2-.05,(c-a).size()/2,.012},Pane);continue;}bar(m+P{0,0,-len/2+len*(i+.5)/n},{0,0,1},c-a,{len/n/2+.04,(c-a).size()/2+.07,.012},j==3?SheetRed:d.odds(.12)?Rust:SheetSlate);}}
        for(double y=.05;y<H-2.2;y+=2.7){const double w=half(y+.4)-.2;b.box(-w,w,y-.18,y,-len/2+.1,len/2-.1,Timber);for(int e:{-1,1})for(double x=-w+.3;x<w;x+=1.5){b.box(x-.04,x+.04,y,y+2.4,e*(len/2-.5)-.05,e*(len/2-.5)+.05,Bronze);}const double g=half(y+2.4)-.2;for(int e:{-1,1}){b.box(-g,g,y+.75,y+2.4,e*(len/2-.5)-.012,e*(len/2-.5)+.012,Pane);b.box(-w,w,y,y+.75,e*(len/2-.5)-.04,e*(len/2-.5)+.04,Timber);open.push_back({{0,y+1.6,e*(len/2-.5)},{0,0,double(e)},2*g,1.65});}}
        b.rod({0,H,-len/2-1.2},{0,H,len/2+1.2},.24,Timber);b.at=was;b.yaw=y0;
    }
    void place(double W,double D){                                   // hulls lie side by side, gables of slices between them; the working yard is open to the water, in front
        const double L=D*.62;hull({{-W*.27,0,D*.06},M_PI/2+.05,L*.82,W*.115,W*.125,2.1},-.25,.3,3);hull({{W*.08,0,D*.02},M_PI/2-.04,L,W*.14,W*.16,2.5},.1,.62,4);slice({W*.34,0,-D*.02},.08,W*.095,W*.21,D*.42);
        for(int i=0;i<7;++i){const double z=-D*.30+i*1.7;for(int e:{-1,1})b.tube({W*.22,.3,z},{W*.22+e*3.4,.4,z},{W*.22+e*3.6,3.4,z},.10,Rust);}b.box(W*.22-.2,W*.22+.2,.0,.4,-D*.30-2,-D*.30+12.5,Timber);      // a new hull begins: keel laid, frames up, no plate yet
    }
};

// ---- GARDENERS: walls that carry earth and water ------------------------------------------------------------------------------------------
// The wall is the building: two leaves of brick tied through a filling of earth, thick below, thin above. Water runs in a channel along its top and falls from wall to wall. Rooms are only what is
// roofed between two such walls. The weight of wet earth holds the walls down, the ties hold their leaves together.
//   2 m     rough courses, the head of every tie, moss line where the channel leaks, a spout, a trellis tied with cord, tools on a hook
//   30 m    long walls in steps with earth open on every step, water falling at their ends, rooms glowing green between them (by day: the light comes through leaves)
//   1 km    a comb of parallel steps along the slope, each with a dark line of earth and a bright line of water
struct Earthwater:Work {
    using Work::Work;
    // Steps of one wall along x: length l, `steps` ledges of height h and depth t; front to -z. Returns the height of its top.
    double wall(P at,double yaw,double l,int steps,double h,double t){
        const P was=b.at;const double y0=b.yaw;b.at=was+b.turn(at);b.yaw=y0+yaw;const double top=steps*h;
        for(int s=0;s<steps;++s){const double z=s*t,y=s*h;                                               // each step: front leaf, earth behind it, ties through to the back leaf
            for(double q=y-(s?0:.9);q<y+h-.02;q+=.23)for(double x=-l/2;x<l/2-.02;){double w=d.of(.42,.78);if(l/2-x-w<.25)w=l/2-x;{const auto q0_=z+d.of(-.018,.018)+.02*(q-y);b.box(x+.006,x+w-.006,q+.005,std::min(q+.225,y+h),q0_,z+.30,d.odds(.86)?Brick:Clay);}x+=w;}
            const double back=(s+1<steps)?z+t:z+1.15;b.box(-l/2+.05,l/2-.05,y-(s?.1:.9),y+h-.14,z+.28,(steps-1)*t+1.15,Earth);
            for(double x=-l/2+.9;x<l/2;x+=1.9){const double q=y+h*.55;b.rod({x,q,z-.05},{x,q,(steps-1)*t+1.5},.022,Dark);b.put(Box,{x,q,z-.045},{.12,.12,.018},Rust,0);}      // the ties and their plates
            if(s+1<steps){for(double x=-l/2+.2;x<l/2-.6;){const double w=std::min(l/2-.2-x,d.of(1.8,3.6));beds.push_back({{x+w/2,y+h-.10,z+.30+(back-z-.3)/2},w/2-.05,(back-z-.3)/2-.03,std::min(1.,h),0,d.odds(.6)});x+=w+d.of(.0,.3);}
                b.box(-l/2,l/2,y+h-.05,y+h+.05,z-.05,z+.32,Ashlar);}}
        for(int s=0;s<1;++s){const double z=(steps-1)*t+1.15;for(double q=-.9;q<top-.02;q+=.23)for(double x=-l/2;x<l/2-.02;){double w=d.of(.42,.78);if(l/2-x-w<.25)w=l/2-x;b.box(x+.006,x+w-.006,q+.005,q+.225,z,z+.30+d.of(-.015,.015),Brick);x+=w;}}      // the back leaf, towards the room behind
        const double z=(steps-1)*t+.30;b.box(-l/2,l/2,top-.16,top,z-.02,z+.87,Lime);for(int e:{0,1})b.box(-l/2,l/2,top,top+.26,z+(e?.69:-.02),z+(e?.87:.16),Lime);b.box(-l/2,l/2,top,top+.15,z+.16,z+.69,Pane);      // the channel
        for(int e:{-1,1}){const double x=e*(l/2+.35);b.box(std::min(x-.4*e,x),std::max(x-.4*e,x),top-.02,top+.05,z+.2,z+.65,Copper);b.box(x-.03,x+.03,.5,top+.02,z+.27,z+.58,Pane);b.ring(x+.1*e,z+.42,-.4,.55,1.,1.,.16,Lime);b.drum(x+.1*e,z+.42,-.4,.42,.86,.86,Pane);}      // it falls at both ends into a basin
        for(double x=-l/2+d.of(1,3);x<l/2-2;x+=d.of(4,7)){const double w=d.of(1.4,2.4),r=std::min(top-.2,h*2);for(double u=0;u<=w+.01;u+=.35)b.rod({x+u,.0,-.28},{x+u,r,-.10},.018,Bark);for(double q=.4;q<r;q+=.42)b.rod({x-.1,q,-.30+.18*q/r},{x+w+.1,q,-.30+.18*q/r},.014,Bark);beds.push_back({{x+w/2,.02,-.45},w/2,.22,.4,0,false});}      // trellis, with a strip of earth at its foot
        b.at=was;b.yaw=y0;return top;
    }
    // What is roofed between two walls: beams from channel wall to channel wall, earth on them, glass to the ends.
    void room(P at,double yaw,double l,double deep,double y){
        const P was=b.at;const double y0=b.yaw;b.at=was+b.turn(at);b.yaw=y0+yaw;b.box(-l/2,l/2,-.5,.03,0,deep,Lime);for(double x=-l/2+.3;x<l/2;x+=1.1)b.box(x-.09,x+.09,y-.34,y,-.2,deep+.2,Timber);b.box(-l/2,l/2,y,y+.12,-.1,deep+.1,Timber);b.box(-l/2+.1,l/2-.1,y+.12,y+.5,0,deep,Earth);beds.push_back({{0,y+.52,deep/2},l/2-.2,deep/2-.2,.4,0,true});
        for(int e:{-1,1}){const double x=e*(l/2-.5);b.box(x-.012,x+.012,.3,y-.36,.1,deep-.1,Pane);for(double z=.1;z<deep;z+=1.15)b.box(x-.05,x+.05,.0,y-.34,z-.04,z+.04,Timber);b.box(x-.12,x+.12,.0,.3,0,deep,Lime);open.push_back({{x,y/2,deep/2},{double(e),0,0},deep-.2,y-.66});}
        for(int i=0;i<3;++i){const double x=-l*.3+i*l*.3;b.box(x-.55,x+.55,y+.05,y+.62,deep/2-.55,deep/2+.55,Lime);b.box(x-.45,x+.45,y+.62,y+.65,deep/2-.45,deep/2+.45,Pane);}b.at=was;b.yaw=y0;      // roof lights
    }
    void place(double W,double D,double slope){                       // walls one behind the other up the slope, unequal in length, rooms and gardens by turns between them
        double z=-D/2;int i=0;while(z<D/2-5){const double l=W*d.of(.55,.95),x=(W-l)/2*d.of(-1,1),y=(z+D/2)*slope;const int steps=2+int(d.of(0,1.99));const double h=d.of(1.35,1.75),t=1.5,bend=d.of(-.06,.06);const double top=wall({x,y,z},bend,l,steps,h,t),back=(steps-1)*t+1.45,deep=d.of(4.2,5.6);
            if(i%3!=2){const double r=l*d.of(.35,.6);room({x+(l-r)/2*d.of(-.8,.8),y,z+back},bend,r,deep,top);}else for(int k=0;k<5;++k){const P m{x-l*.4+k*l*.2,y,z+back+deep/2};b.put(Box,m+P{0,.2,0},{l*.085,.3,deep*.33},Brick,bend);beds.push_back({m+P{0,.52,0},l*.08,deep*.31,.5,bend,false});}
            {const double u=x+l/2+1.6;const int n=std::max(1,int(std::ceil(((back+deep)*slope+.01)/.17)));for(int k=0;k<n;++k)b.box(u-.8,u+.8,y+.17*k-.5,y+.17*(k+1),z+(back+deep)*k/n,z+(back+deep)*(k+1)/n+.03,Lime);}      // the way up runs along the ends, past the falling water
            z+=back+deep+.4;++i;}
    }
};
}
