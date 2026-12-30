#pragma once
// Houses one can enter, in the three ways of building of fresh.hpp. Every room is listed, so that walk.cpp can try to reach it on foot from the street.
// Where each form stands, and why there (proposals; climate from the quick table in RESUME.md, which the history agent may still change):
//   ring       on the cold, very dry plateau (town 14166, -1.0 C): with little timber or rain, people cast segments from the ground's own sand and stone, and steel ropes hardly rust there; their work is casting, stressing and maintaining the ropes.
//   ship       on the flat shore beside the ocean capital (30 C, open sea): worn-out hulls are beached and broken up there, the plates cost only the cutting, and a raised, shaded hull lets the sea wind through; their work is breaking and building ships.
//   gardeners  on the mild, rather dry slopes (town 14737, 14.4 C): water has to be led and kept there, thick wet earth walls stay cool by day and warm at night, and clay for the bricks lies underfoot; their work is beds, channels and seed.
// Frame of a house: street at -z, y = 0 the ground. Metres. No lamps, no furniture. Does not use Tension::ring or Tension::place (their positions are on hold).
#include "fresh.hpp"
#include "sure.hpp"
#include <functional>
#include <memory>
namespace civ::fresh {
struct Room {P at;const char* use;double yaw;bool outside;};
struct Way {P at,n;double w;};                                      // a doorway, or a pane: at on the floor for doorways, in its middle for panes
struct Hole {double x0,x1,y0,y1;int kind;int swing=1;};              // 0 open, 1 window, 2 door, 3 the reveal of an opening that another leaf of the wall records; swing: the side the leaf stands on when open (+z or -z)
struct Homes:Tension {
    using Tension::Tension;
    using Fn=std::function<double(double)>;
    std::vector<Room> rooms;std::vector<Way> doors,panes;std::vector<P> steps;int houses=0;double block[4]={0,0,0,0};      // steps: standing places at the foot and head of every flight; block: x0 x1 z0 z1, kerb to kerb
    std::vector<std::pair<size_t,int>> marks;int owner=0;      // which house a body belongs to; 0 = shared
    struct Own {Homes& h;int was;explicit Own(Homes& q):h(q),was(q.owner){h.owner=++h.houses;h.marks.push_back({h.b.all.size(),h.owner});}~Own(){h.owner=was;h.marks.push_back({h.b.all.size(),was});}Own(const Own&)=delete;};
    size_t bare=0;               // bodies before the lamps were hung (0: all): floors() looks at these only
    bool shut=false;             // shut: all doors closed, for the counter-test
    struct In {Kit& b;P at;double yaw;In(Kit& k,P p,double y):b(k),at(k.at),yaw(k.yaw){b.at=at+b.turn(p);b.yaw=yaw+y;}~In(){b.at=at;b.yaw=yaw;}In(const In&)=delete;};
    P out(P p)const{return b.at+b.turn(p);}
    void room(P p,const char* use,bool outside=false){rooms.push_back({out(p),use,b.yaw,outside});}
    void bed(P p,double hx,double hz,double soil,bool hangs){beds.push_back({out(p),hx,hz,soil,b.yaw,hangs});}

    static bool deepWindows(){static const bool q=[]{const char* v=std::getenv("PERI_CIV_WINDOWS");return v&&*v&&*v!='0';}();return q;}
    // A window with depth: the street lies on the side of -th. Every bar has a thickness of its own, so no two faces lie in one plane.
    void window_(const Hole& h,double z,double th){
        const double s=th<0?-1:1,zc=z+th*.22,w=h.x1-h.x0,H=h.y1-h.y0,f=w<.9?.06:.08,face=z-th/2;const auto put=[&](double x0,double x1,double y0,double y1,double a,double c,int m){b.box(x0,x1,y0,y1,std::min(a,c),std::max(a,c),m);};
        put(h.x0,h.x1,h.y0,h.y1,zc-.012,zc+.012,Pane);if(seeThrough&&!glassBody()&&realShops()&&later()&&shopPane(w,H))b.all.back().s[7]=-77;      /* glass::MARK */
        for(int e:{0,1}){const double x=e?h.x1-f:h.x0;put(x,x+f,h.y0,h.y1,zc-.036,zc+.036,Timber);}
        put(h.x0+f*.5,h.x1-f*.5,h.y0,h.y0+f+.015,zc-.040,zc+.040,Timber);put(h.x0+f*.5,h.x1-f*.5,h.y1-f,h.y1,zc-.033,zc+.033,Timber);
        const int n=w>1.9?3:w>.75?2:1;for(int i=1;i<n;++i){const double x=h.x0+w*i/n;put(x-.027,x+.027,h.y0+f*.5,h.y1-f*.5,zc-.030,zc+.030,Timber);}
        if(H>.75){const double y=h.y0+H*.66;put(h.x0+f*.5,h.x1-f*.5,y-.02,y+.02,zc-.026,zc+.026,Timber);}
        put(h.x0-.07,h.x1+.07,h.y0-.075,h.y0+.012,face-s*.085,zc-s*.02,Concrete);put(h.x0-.03,h.x1+.03,h.y0-.035,h.y0+.010,zc-s*.01,z+th/2+s*.05,Timber);
        put(h.x0-.05,h.x1+.05,h.y1-.004,h.y1+.10,face-s*.018,face+s*.10,Timber);
        open.push_back({out({(h.x0+h.x1)/2,(h.y0+h.y1)/2,zc}),b.turn({0,0,-1}),w,H});
    }
    void dress(const Hole& h,double z,double th){
        const double w=h.x1-h.x0;{const P n=b.turn({0,0,-1});if(h.kind==1)panes.push_back({out({(h.x0+h.x1)/2,(h.y0+h.y1)/2,z}),n,w});else if(h.kind!=3)doors.push_back({out({(h.x0+h.x1)/2,h.y0,z}),n,w});}
        if(h.kind==1&&deepWindows())window_(h,z,th);
        else if(h.kind==1){b.box(h.x0,h.x1,h.y0,h.y1,z-.02,z+.02,Pane);b.box(h.x0-.05,h.x1+.05,h.y0-.08,h.y0,z-th/2-.08,z+th/2,Bronze);if(w>1.5)b.box((h.x0+h.x1)/2-.04,(h.x0+h.x1)/2+.04,h.y0,h.y1,z-.06,z+.06,Bronze);open.push_back({out({(h.x0+h.x1)/2,(h.y0+h.y1)/2,z}),b.turn({0,0,-1}),w,h.y1-h.y0});}
        if(h.kind==2){b.box(h.x0-.12,h.x1+.12,h.y1,h.y1+.14,z-th/2-.06,z+th/2+.03,Bronze);
            if(shut)b.box(h.x0,h.x1,h.y0,h.y1,z-.04,z+.04,Timber);else{const double a=z+h.swing*th/2,c=a+h.swing*(w-.04);b.box(h.x0,h.x0+.05,h.y0+.02,h.y1-.03,std::min(a,c),std::max(a,c),Timber);}
            open.push_back({out({(h.x0+h.x1)/2,(h.y0+h.y1)/2,z}),b.turn({0,0,-1}),w,h.y1-h.y0});}
    }
    // A wall across x whose edge follows a curve: `in` must be covered, `out` not passed. Laid in level strips, cut at the holes.
    double fine=.25;                                                // a strip of a curved wall is not split below this height; hullHouse() sets it lower, so that no daylight shows beside the gable
    void face(double cx,double z,double th,double y0,double y1,const Fn& in,const Fn& outer,std::vector<Hole> H,int m){
        std::sort(H.begin(),H.end(),[](const Hole& a,const Hole& c){return a.x0<c.x0;});
        for(double y=y0;y<y1-.01;){double e=y1;for(const Hole& h:H)for(double q:{h.y0,h.y1})if(q>y+.01)e=std::min(e,q);double most,least;
            for(;;){most=0;least=1e9;for(int i=0;i<=6;++i){const double q=y+(e-y)*i/6;most=std::max(most,in(q));least=std::min(least,outer(q));}if(most<=least||e-y<fine)break;e=y+(e-y)*.75;}
            const double hw=std::min(most,least);if(hw>.08){double x=cx-hw;for(const Hole& h:H)if(h.y0<y+.005&&h.y1>e-.005){b.box(x,std::min(h.x0,cx+hw),y,e,z-th/2,z+th/2,m);x=std::max(x,h.x1);}b.box(x,cx+hw,y,e,z-th/2,z+th/2,m);}
            y=e;}
        for(const Hole& h:H)dress(h,z,th);
    }
    void wall(double x0,double x1,double z,double th,double y0,double y1,std::vector<Hole> H,int m){const double hw=(x1-x0)/2;const Fn f=[hw](double){return hw;};face((x0+x1)/2,z,th,y0,y1,f,f,std::move(H),m);}
    // A flight that rises towards +z of its own frame; the last step is level with the upper floor. Returns its length.
    static double run(double rise){return .26*std::ceil(rise/.185-1e-9);}
    void flight(P p,double yaw,double rise,double w,int m){
        In f(b,p,yaw);const int n=int(std::ceil(rise/.185-1e-9));for(int i=0;i<n;++i){const double y=rise*(i+1)/n;b.box(-w/2,w/2,y-.2,y,.26*i,.26*(i+1)+.02,m);}
        const double l=.26*n,y0=rise/n;for(int e:{-1,1}){const double x=e*(w/2-.04);for(double q:{.5,1.})b.rod({x,y0+q,.05},{x,rise+q,l-.05},.03,Bronze);b.rod({x,y0-.05,.05},{x,y0+1,.05},.03,Bronze);b.rod({x,rise-.05,l-.05},{x,rise+1,l-.05},.03,Bronze);}
        steps.push_back(out({0,0,-.4}));steps.push_back(out({0,rise,l+.4}));
    }
    void rail(P a,P c){for(double q:{.5,1.})b.rod(a+P{0,q,0},c+P{0,q,0},.03,Bronze);for(P p:{a,c})b.rod(p+P{0,-.05,0},p+P{0,1,0},.03,Bronze);}
    void well(double x0,double x1,double z0,double z1,double y,int at){const double g=.05;if(at&1)rail({x0-g,y,z0-g},{x0-g,y,z1+g});if(at&2)rail({x1+g,y,z0-g},{x1+g,y,z1+g});if(at&4)rail({x0-g,y,z0-g},{x1+g,y,z0-g});if(at&8)rail({x0-g,y,z1+g},{x1+g,y,z1+g});}      // round a stairwell: 1 -x, 2 +x, 4 -z, 8 +z
    void slab(double x0,double x1,double z0,double z1,double top,double th,int m,double a0=0,double a1=0,double c0=0,double c1=0){      // with a hole a0..a1, c0..c1
        a0=std::clamp(a0,x0,x1);a1=std::clamp(a1,x0,x1);c0=std::clamp(c0,z0,z1);c1=std::clamp(c1,z0,z1);if(a1-a0<.02||c1-c0<.02){b.box(x0,x1,top-th,top,z0,z1,m);return;}
        b.box(x0,x1,top-th,top,z0,c0,m);b.box(x0,x1,top-th,top,c1,z1,m);b.box(x0,a0,top-th,top,c0,c1,m);b.box(a1,x1,top-th,top,c0,c1,m);
    }

    // ==== RING ====================================================================================================================
    static constexpr double HoopR=6,HoopStep=12.8;
    void hoop(){                                                     // one hoop on its edge, a third in the ground, three floors in it
        Own own(*this);const double R=HoopR,r=5.3,cy=3.4;const P c{0,cy,0},X{1,0,0},Y{0,1,0};const int N=14;for(int i=0;i<N;++i)wedge(c,X,Y,i*2*M_PI/N,(i+1)*2*M_PI/N,r,R,4,0,d.odds(.8)?Concrete:Cast);
        for(double off:{-2.4,2.4}){rope(c,X,Y,-.62,M_PI+.62,R/sure::cos(M_PI/N)+.09,off,.07);for(int i=0;i<=7;++i){const double a=i*2*M_PI/N;const P q=X*sure::cos(a)+Y*sure::sin(a),u=Y*sure::cos(a)-X*sure::sin(a);bar(c+q*(R/sure::cos(M_PI/N)+.0)+P{0,0,off},u,q,{.24,.07,.2},Rust);}const double a=d.of(.9,2.2);const P q=X*sure::cos(a)+Y*sure::sin(a),u=Y*sure::cos(a)-X*sure::sin(a);b.rod(c+q*(R/sure::cos(M_PI/N)+.1)+P{0,0,off}-u*.5,c+q*(R/sure::cos(M_PI/N)+.1)+P{0,0,off}+u*.5,.14,Bronze);}
        const Fn in=[=](double y){return std::sqrt(std::max(0.,r*r-(y-cy)*(y-cy)));},ou=[=](double y){return std::sqrt(std::max(0.,R*R-(y-cy)*(y-cy)))-.04;};
        const double L[3]={.15,2.95,5.75},len=run(2.8);for(int k=0;k<3;++k){const double hw=in(L[k]-.1)+.1;if(k)slab(-hw,hw,-3.4,3.4,L[k],.18,Timber,-len/2,len/2,.25,1.15);else slab(-hw,hw,-3.4,3.4,L[k],.3,Lime);}
        for(int k=0;k<2;++k)flight({-len/2,L[k],.7},M_PI/2,2.8,.86,Timber);well(-len/2,len/2,.25,1.15,L[1],8);well(-len/2,len/2,.25,1.15,L[2],1|4|8);
        const double q=d.of(-.3,.3);face(0,-3.3,.3,0,cy+r,in,ou,{{-3.2,-2.2,.15,2.35,2},{-.9+q,2.6+q,1.,2.4,1},{-3.6,-.4+q,3.8,5.2,1},{.2+q,3.6,3.8,5.2,1},{-1.8,1.8,6.6,7.7,1}},Plaster);
        face(0,3.3,.3,0,cy+r,in,ou,{{2.4,3.3,.15,2.25,2},{-2.6,.8+q,1.1,2.3,1},{-3.2,3.2,3.9,5.1,1},{-1.2,1.2,6.7,7.6,1}},Plaster);
        for(int k=0;k<2;++k)face(0,0,.12,L[k],L[k]+2.62,in,ou,{{3.1,3.95,L[k],L[k]+2.05,2}},Lime);
        room({1,L[0],-1.6},"kitchen");room({0,L[0],2.2},"hall");room({0,L[1],-1.6},"living");room({0,L[1],2.2},"sleeping");room({0,L[2],-1.6},"under the crown");
    }
    void hoopRow(int n){                                             // side by side: each hoop pushes against the pier it shares with its neighbour
        for(int i=0;i<n;++i){In f(b,{(i-(n-1)/2.)*HoopStep,0,0},0);hoop();}
        for(int i=0;i<=n;++i)b.box((i-n/2.)*HoopStep-.4,(i-n/2.)*HoopStep+.4,-1,5.2,-3.7,3.7,Concrete);
    }
    // A ring lying flat, or an arc of one: ropes round the outside like the hoops of a barrel. bays of angle da from a0; every `per` bays one house; gate: this bay is an open passage.
    void arcs(P c,double r0,double r1,double a0,double da,int bays,int per,int storeys,int gate,bool street,bool dug=false){
        In whole(b,c,0);Own own(*this);--houses;const P X{1,0,0},Y{0,0,1};const double H=3,tn=sure::tan(da/2);const bool closed=bays*da>6.2;
        int in=0;std::vector<int> first(size_t(bays)+1,0);for(int i=0;i<bays;++i){if(i==gate){in=0;first[size_t(i)]=1;continue;}first[size_t(i)]=in==0;houses+=in==0;in=(in+1)%per;}first[size_t(bays)]=1;
        for(int s=0;s<=storeys;++s)for(int i=0;i<bays;++i)if(s==storeys||s>0||i!=gate)wedge({0,0,0},X,Y,a0+i*da-.012/r0,a0+(i+1)*da+.012/r0,r0,r1,s?.12:.2,s?-(.03+H*s):.05,s?Concrete:Lime);
        for(int s=0;s<storeys;++s){const double y=.15+H*s,top=y+H-.24;for(int i=0;i<bays;++i){In f(b,{0,0,0},M_PI/2-(a0+(i+.5)*da));if(i==gate&&s==0){const double z=r1-.2,hc=z*tn-.01;wall(-hc,hc,z,.3,-.2,2.92,{{-1.1,1.1,.03,2.3,2,-1}},Timber);continue;}const bool door=first[size_t(i)]&&s==0;
                for(int e:{0,1}){const double z=e?r1-.2:r0+.2,hc=z*tn-.01;const bool mine=(e==1)==street;std::vector<Hole> h;if(dug){if(mine)h=door?std::vector<Hole>{{-1.45,-.55,y,y+2.1,2,1},{-.2,1.3,y+.85,y+2.15,1}}:std::vector<Hole>{{-hc*.7,hc*.7,y+.85,y+2.15,1}};}else if(door&&mine)h={{-.5,.45,y,y+2.1,2,e?-1:1}};else if(mine||door||d.odds(.6))h={{-hc*.6,hc*.6,y+.85,y+2.15,1}};wall(-hc,hc,z,.35,y,top,h,e?Concrete:Plaster);}
                room({0,y,(r0+r1)/2},"room");if(dug){const double hc=(r1-.15)*tn;rail({-hc,y+H,r1-.15},{hc,y+H,r1-.15});}}
            for(int i=closed?1:0;i<=bays;++i){const double a=a0+i*da;In f(b,{0,0,0},-a);const bool end=!closed&&(i==0||i==bays),party=first[size_t(i)]&&!end;std::vector<Hole> h;if(!end&&!party)h={{r0+.9,r0+1.8,y,y+2.05,2}};if(end&&i==bays&&s>0)h={{r0+2.8,r0+3.7,y,y+2.05,2,-1}};
                wall(r0+.3,(r1-.3)/sure::cos(da/2),0,party||end?.3:.14,y,top,h,party||end?Cast:Lime);
                if(end&&i==bays&&s>0){const double len=run(y);flight({r0+2.6-len,0,.62},M_PI/2,y,.9,Ashlar);b.box(r0+2.6,r0+3.9,y-.2,y,-.02,1.25,Ashlar);b.box(r0+3.7,r0+3.9,-.5,y-.2,.95,1.15,Rust);rail({r0+2.6,y,1.2},{r0+3.85,y,1.2});rail({r0+3.85,y,.2},{r0+3.85,y,1.2});}}      // the way up runs along the open end of the arc
        }
        for(int k=0;k<=storeys;++k){const double y=k?H*k-.45:-.1;rope({0,0,0},X,Y,a0,a0+bays*da,r1/sure::cos(da/2)+.08,-y,.07);if(k)for(int i=0;i<=bays-closed;++i){const double a=a0+i*da;const P q=X*sure::cos(a)+Y*sure::sin(a);bar(q*(r1/sure::cos(da/2)-.08)+P{0,y,0},q,{0,1,0},{.13,.12,.2},Rust);}if(!closed)for(int i:{0,bays}){const double a=a0+i*da;const P q=X*sure::cos(a)+Y*sure::sin(a);b.put(Box,q*(r1+.1)+P{0,y,0},{.3,.3,.3},Rust,-a);}}
    }
    void ringPlace(){                                                // a block: two hoops and the corner arc on the front street, two hoops on the side street, a court ring in the middle
        const double z0=-19.9;block[0]=-19.5;block[1]=19.9;block[2]=z0;block[3]=z0+40.7;
        {In f(b,{-6.3,0,z0+4},0);hoopRow(2);}arcs({7.4,0,z0+12.4},7,12,-M_PI/2,M_PI/6,3,3,2,-1,true);{In f(b,{15.9,0,z0+27.45},-M_PI/2);hoopRow(2);}
        const P c{-6,0,z0+22.6};arcs(c,7.5,12.5,-M_PI/2-M_PI/12,M_PI/6,12,3,1,0,false);for(int i=0;i<5;++i){const double a=i*2*M_PI/5;In f(b,c+P{sure::cos(a)*4.4,0,sure::sin(a)*4.4},M_PI/2-a);b.box(-1.5,1.5,-.2,.45,-.7,.7,Concrete);b.box(-1.4,1.4,.4,.5,-.6,.6,Earth);bed({0,.5,0},1.4,.6,.5,false);}b.ring(c.x,c.z,-.4,.5,1.5,1.5,.25,Concrete);b.drum(c.x,c.z,-.4,.36,1.27,1.27,Pane);
        room(c+P{2.6,0,0},"court",true);
    }

    // ==== SHIP ====================================================================================================================
    // Axis along z, t0 the end towards the street. keelUp: upturned on a low wall; otherwise it stands on its keel in cradles.
    struct Ship {double L,B,H,lift,t0,t1;bool keelUp;};
    static double along(const Ship& h,double t,double s=0){return t*h.L*(1-.05*s);}
    static P hullAt(const Ship& h,double t,double s,int e){const P p=Hulls::skin({{0,0,0},0,h.L,h.B,h.H,h.lift},t,s);return {p.z*e,h.keelUp?p.y:2*h.lift+h.H-p.y,p.x};}
    static double half(const Ship& h,double t,double y){              // half width at height y
        const double g=h.keelUp?h.lift:h.lift+h.H;if(h.keelUp?y<=g:y>=g)return hullAt(h,t,0,1).x;const double k=hullAt(h,t,1,1).y;if(h.keelUp?y>=k:y<=k)return 0;double a=0,c=1;for(int i=0;i<30;++i){const double m=(a+c)/2,q=hullAt(h,t,m,1).y;((h.keelUp?q<y:q>y)?a:c)=m;}return hullAt(h,t,a,1).x;}
    int cols(const Ship& h)const{return std::max(3,int(std::lround((h.t1-h.t0)*h.L/2.1))|1);}
    int blank=0;                                                     // sides of the next hull that face another hull (1: -x, 2: +x): plates there instead of windows, with no draw of their own, so that all else stays as it was
    // Stove pipe with a cap, a ship's cowl and an aerial on the ridge: PERI_CIV_HULLGEAR=1. Own dice, so that nothing else changes.
    static bool gear_(){static const bool q=[]{const char* v=std::getenv("PERI_CIV_HULLGEAR");return v&&*v&&*v!='0';}();return q;}
    void gear(const Ship& h){
        const P o=out({0,0,0});Dice r(uint64_t(std::llround(std::abs(o.x)*8)*7919+std::llround(std::abs(o.z)*8)*104729+std::llround(h.L*100)+11));const double from=h.t0+.18*(h.t1-h.t0),to=h.t1-.18*(h.t1-h.t0),mid=(from+to)/2;
        const auto skinAt=[&](double t,double s,int e){return hullAt(h,t,s,e);};
        {const double t=r.of(from,mid);const int e=r.odds(.5)?1:-1;const P q=skinAt(t,.86,e);const double top=skinAt(t,1,1).y+r.of(.75,1.25);b.rod({q.x,q.y-.25,q.z},{q.x,top,q.z},.085,Rust);b.rod({q.x,q.y-.02,q.z},{q.x,q.y+.10,q.z},.15,Dark);b.rod({q.x,top-.32,q.z},{q.x,top-.27,q.z},.10,Dark);
         for(int i=0;i<3;++i){const double a=i*2.0944;b.rod({q.x+.075*sure::cos(a),top-.03,q.z+.075*sure::sin(a)},{q.x+.075*sure::cos(a),top+.13,q.z+.075*sure::sin(a)},.009,Dark);}b.loft(top+.12,top+.22,{q.x,q.z,.17,.17},{q.x,q.z,.02,.02},Rust);}
        if(r.odds(.7)){const double t=r.of(mid,to);const int e=r.odds(.5)?1:-1;const P q=skinAt(t,.80,e);const double y=q.y+r.of(.5,.75);b.rod({q.x,q.y-.15,q.z},{q.x,y,q.z},.13,Coat);b.tube({q.x,y-.02,q.z},{q.x,y+.24,q.z},{q.x+e*.26,y+.24,q.z},.135,Coat);b.rod({q.x+e*.24,y+.24,q.z},{q.x+e*.30,y+.24,q.z},.19,Coat);b.rod({q.x+e*.29,y+.24,q.z},{q.x+e*.305,y+.24,q.z},.165,Dark);b.rod({q.x,q.y-.02,q.z},{q.x,q.y+.08,q.z},.18,Dark);}
        if(r.odds(.6)){const double t=r.of(mid,to);const P k=skinAt(t,1,1);const double y=k.y+.36,H=r.of(1.8,3.1);b.rod({0,y-.1,k.z},{0,y+H,k.z},.024,Dark);const int bars=r.odds(.5)?5:0;const double yaw=r.of(0,3.1),cx=sure::cos(yaw),cz=sure::sin(yaw);
            if(bars){const double y1=y+H-.15;b.rod({-cx*.62,y1,k.z-cz*.62},{cx*.62,y1,k.z+cz*.62},.012,Dark);for(int i=0;i<bars;++i){const double s=-.55+i*.27,l=.36-.045*i;b.rod({cx*s-cz*l,y1,k.z+cz*s+cx*l},{cx*s+cz*l,y1,k.z+cz*s-cx*l},.007,Dark);}}
            else for(int i=0;i<2;++i)b.rod({-.32+.08*i,y+H*(.72+.18*i),k.z},{.32-.08*i,y+H*(.72+.18*i),k.z},.010,Dark);
            for(int e:{-1,1}){const P f=skinAt(t,.70,e);b.rod({0,y+H*.62,k.z},{f.x,f.y+.01,k.z},.006,Dark);}}      // two stays to the plates
    }
    void shell(const Ship& h,double glass){
        const int N=cols(h),S=5;const int coat[4]={Sheet,SheetOchre,SheetSlate,SheetRed},own=coat[size_t(d.of(0,3.99))],band=int(d.of(1,3.99)),pane0=int(d.of(1,std::max(1.1,N-2.))),paneN=std::max(1,int(N*glass));const auto T=[&](double i){return std::clamp(h.t0+(h.t1-h.t0)*i/N,-.985,.985);};
        for(int e:{-1,1}){for(int j=0;j<S;++j)for(int i=0;i<N;++i){const P a=hullAt(h,T(i),double(j)/S,e),c=hullAt(h,T(i+1),double(j)/S,e),g=hullAt(h,T(i),double(j+1)/S,e),k=hullAt(h,T(i+1),double(j+1)/S,e),m=(a+c+g+k)*.25,u=(c+k)-(a+g),v=(g+k)-(a+c);P n=u.cross(v).unit();if(n.x*e<0)n=n*-1.;const double hu=u.size()/4,hv=v.size()/4;if(hu<.05||hv<.03)continue;
                const bool glassy=j>=1&&j<=2&&((i>=pane0&&i<pane0+paneN)||(!h.keelUp&&i==N-2)),shut=glassy&&(blank&(e<0?1:2));if(glassy&&!shut){bar(m,u,v,{hu+.05,hv+.03,.02},Pane);for(P q:{(a+g)*.5,(c+k)*.5}){const P w=q.z<m.z?g-a:k-c;bar(q,w,n,{w.size()/2+.06,.05,.06},Bronze);}open.push_back({out(m),b.turn(n),2*hu,2*hv});panes.push_back({out(m),b.turn(P{n.x,0,n.z}.unit()),2*hu});continue;}
                bar(m+n*(.015+.015*(j%2)+.030*(i%2)+.007*(e>0)),u,v,{hu+.08,hv+.09,.014},j==band?SheetRed:shut?own:d.odds(.1)?Rust:own);if(j==0)for(int q:{-1,1})b.put(Oval,m+n*.05-v.unit()*(hv-.05)+u.unit()*(hu*.6*q),{.025,.025,.025},Dark);}
            for(int i=0;i<=N;i+=2)for(int j=0;j<3;++j){const P in{-.12*e,h.keelUp?-.10:.10,0};b.rod(hullAt(h,T(i),j/3.,e)+in,hullAt(h,T(i),(j+1)/3.,e)+in,.09,Rust);}}
        if(h.t0<-.95)stem(h,-.985);if(h.t1>.95)stem(h,.985);
        for(int i=0;i<N;i+=2){const P a=hullAt(h,T(i),1,1),c=hullAt(h,T(std::min(N,i+2)),1,1);bar((a+c)*.5+P{-(a.x+c.x)/2,h.keelUp?.1:-.1,0},P{0,c.y-a.y,c.z-a.z},{0,1,0},{(c-a).size()/2+.05,.28,.13},Timber);}
        if(gear_()&&h.keelUp)gear(h);
    }
    struct Cut {int side,col,kind;};                                 // openings in the low wall under the gunwale
    void sides(const Ship& h,const std::vector<Cut>& cuts){
        const int N=cols(h);for(int e:{-1,1})for(int i=0;i<N;++i){const auto T=[&](int q){return std::clamp(h.t0+(h.t1-h.t0)*q/N,-.985,.985);};const P a=hullAt(h,T(i),0,e),c=hullAt(h,T(i+1),0,e),m{(a.x+c.x)/2,0,(a.z+c.z)/2},u=c-a;const double l=sure::hypot(u.x,u.z);In f(b,m,sure::atan2(-u.z,u.x));const int in=b.turn({0,0,1}).dot(b.turn({0,0,1}))>0&&(sure::sin(sure::atan2(-u.z,u.x))*-e>0)?1:-1;
            std::vector<Hole> H;for(const Cut& q:cuts)if(q.side==e&&q.col==i)H=q.kind==1?std::vector<Hole>{{-l*.32,l*.32,1.,2.1,1}}:std::vector<Hole>{{-.48,.48,.1,2.25,q.kind,in}};wall(-l/2-.05,l/2+.05,0,.26,-.4,h.lift+.06,H,i%2?Quarry:Lime);b.box(-l/2-.09,-l/2+.09,-.5,h.lift+.12,-.17,.17,Rust);}
    }
    void plank(double a0,double a1,double c0,double c1,double z0,double z1,double top,double th,int m){      // floor whose sides are not parallel: a0..a1 at z0, c0..c1 at z1
        const double ha=(a1-a0)/2,hc=(c1-c0)/2,shift=(c0+c1-a0-a1)/4,M=std::max(ha,hc)+std::abs(shift)+th;if(z1-z0<.02||std::min(ha,hc)<.01)return;Solid& q=b.put(Loft,{(a0+a1+c0+c1)/4,top-th/2,(z0+z1)/2},{M,(z1-z0)/2,M},m);q.u=b.turn({1,0,0});q.v=b.turn({0,0,1});q.w=q.u.cross(q.v);const double v[8]={(ha+hc)/2/M,th/2/M,(hc-ha)/2/M,0,shift/M,0,0,0};std::copy(v,v+8,q.s);
    }
    void deck(const Ship& h,double y,double th,double a0=0,double a1=0,double c0=0,double c1=0){      // boards to the skin on both sides, with a hole for the stair
        const int N=cols(h);for(int i=0;i<N;++i){const double t=std::clamp(h.t0+(h.t1-h.t0)*i/N,-.98,.98),q=std::clamp(h.t0+(h.t1-h.t0)*(i+1)/N,-.98,.98),za=along(h,t),zc=along(h,q),wa=half(h,t,y)-.02,wc=half(h,q,y)-.02;std::vector<double> z{za};for(double c:{c0,c1})if(a1>a0&&c>za+.03&&c<zc-.03)z.push_back(c);z.push_back(zc);
            for(size_t k=0;k+1<z.size();++k){const auto w=[&](double v){return std::max(.02,wa+(wc-wa)*(v-za)/(zc-za));};const double p=z[k],r=z[k+1],wp=w(p),wr=w(r),m=(p+r)/2;if(a1>a0&&m>c0&&m<c1){plank(-wp,a0,-wr,a0,p,r,y,th,Timber);plank(a1,wp,a1,wr,p,r,y,th,Timber);}else plank(-wp,wp,-wr,wr,p,r,y,th,Timber);}}
    }
    void stem(const Ship& h,double t){                                // closes a pointed end: the timber the plates are nailed to
        for(int j=0;j<4;++j){const P a=hullAt(h,t,j/4.,1),c=hullAt(h,t,(j+1)/4.,1);const P p{0,a.y,a.z},q{0,c.y,c.z};const double w=std::max(a.x,.12)+.06;bar((p+q)*.5,{1,0,0},q-p,{w,(q-p).size()/2+.08,.10},Timber);}
        if(h.keelUp){const P a=hullAt(h,t,0,1);b.box(-a.x-.16,a.x+.16,-.4,h.lift+.1,a.z-.12,a.z+.12,Timber);}
    }
    void across(const Ship& h,double t,double inset,double y0,double y1,std::vector<Hole> H,int m,double th=.2){const Fn in=[&](double y){return std::max(0.,half(h,t,y)-.10);},ou=[&](double y){return half(h,t,y)+.03;};face(0,along(h,t)+inset,th,y0,y1,in,ou,std::move(H),m);}
    double crown(const Ship& h,double t)const{return hullAt(h,t,1,1).y;}
    // Upturned, on a low wall. t0,t1 say how much of the ship it is; cut ends get a wall of frames and glass with a door to the street if `front`.
    struct Look {int hand=1,front=Timber,wins=0,upper=-1;};Look look;      // hand -1: mirrored; front: material of the cut end; wins: arrangement of its windows. The default is the old house, body for body
    std::vector<Hole> hand(std::vector<Hole> H)const{if(look.hand<0)for(Hole& q:H){const double a=q.x0;q.x0=-q.x1;q.x1=-a;}return H;}
    void upturned(double L,double B,double H,double t0,double t1,int front,std::vector<Cut> cuts){
        const Ship h{L,B,H,2.75,t0,t1,true};shell(h,d.of(.2,.45));const double rise=2.8,len=run(rise),mid=(along(h,std::max(t0,-.75))+along(h,std::min(t1,.75)))/2,z0=mid-len/2,x=B*.42*look.hand;
        sides(h,cuts);deck(h,.1,.3);deck(h,2.9,.16,x-.5,x+.5,z0,z0+len);flight({x,.1,z0},0,rise,.9,Timber);well(x-.5,x+.5,z0,z0+len,2.9,1|2|4);
        if(t0>-.95){std::vector<Hole> w{{-B*.55,-B*.55+1,.1,2.3,front},{-B*.2,B*.75,.9,2.3,1},{-B*.6,B*.6,3.6,4.9,1}};
            if(look.wins==1)w={{-B*.55,-B*.55+1,.1,2.3,front},{-B*.05,B*.22,1.1,2.2,1},{B*.4,B*.67,1.1,2.2,1},{-B*.42,-B*.14,3.7,4.7,1},{B*.14,B*.42,3.7,4.7,1}};      // small windows, two and two
            if(look.wins==2)w={{-B*.55,-B*.55+1,.1,2.3,front},{-B*.12,B*.78,.55,2.45,1},{-B*.2,B*.2,3.75,4.6,1}};      // a shop's window, one small one above
            if(look.wins==3)w={{-B*.55,-B*.55+1,.1,2.3,front},{B*.1,B*.5,1.35,2.2,1},{-B*.62,B*.62,3.35,4.9,1}};      // a store below, light above
            if(look.upper<0)across(h,t0,.25,0,crown(h,t0)-.1,hand(w),look.front);
            else {std::vector<Hole> below,above;for(const Hole& q:hand(w))(q.y0<3?below:above).push_back(q);across(h,t0,.25,0,3.,below,look.front);across(h,t0,.25,3.,crown(h,t0)-.1,above,look.upper);}}      // two halves: painted only so far, or boards above
        if(t1<.95)across(h,t1,-.25,0,crown(h,t1)-.1,hand({{-B*.6,-.1,1.,2.2,1},{B*.15,B*.15+.95,.1,2.2,2,-1},{-B*.5,B*.5,3.6,4.8,1}}),look.front);
        const double w=half(h,(t0+t1)/2,1)-.1;if(look.hand>0)wall(-w,x-.6,mid,.12,.1,2.7,{{-w*.55,-w*.55+.9,.1,2.15,2}},Lime);else wall(x+.6,w,mid,.12,.1,2.7,{{w*.55-.9,w*.55,.1,2.15,2}},Lime);
        room({-B*.3*look.hand,.1,mid-1.8},"hall");room({-B*.3*look.hand,.1,mid+1.8},"kitchen");room({-B*.25*look.hand,2.9,mid},"under the keel");
    }
    void onKeel(double L,double B,bool stacked){          // stands on its keel, cut at the stern; steps up to the door in the cut; deck on top, or a second hull
        const double H=stacked?3.4:3.6,t0=-.6;const Ship lo{L,B,H,.5,t0,1,false};shell(lo,d.of(.15,.35));const double f=1.35,g=lo.lift+H+.05,rise=g-f,len=run(rise),mid=along(lo,.02),x=B*.30;
        deck(lo,f,.16);deck(lo,g,.16,x-.5,x+.5,mid-len/2,mid+len/2);flight({x,f,mid-len/2},0,rise,.9,Timber);well(x-.5,x+.5,mid-len/2,mid+len/2,g,1|2|4);
        for(double t:{-.45,.0,.45})for(int e:{-1,1}){const double z=along(lo,t);b.box(e*B*.62-.18,e*B*.62+.18,-.5,1.75,z-.2,z+.2,Timber);b.rod({e*(B*.62+1.3),.05,z},{e*B*.72,2.2,z},.1,Timber);}
        for(double t:{-.5,-.1,.3,.65}){const double z=along(lo,t);b.box(-.5,.5,-.5,.62,z-.3,z+.3,Quarry);}
        const double z=along(lo,t0),sl=run(f);b.box(-.65,.65,f-.2,f,z-1.1,z+.2,Timber);for(int e:{-1,1}){b.box(e*.5-.09,e*.5+.09,-.4,f-.2,z-1.,z-.8,Rust);rail({e*.61,f,z-1.05},{e*.61,f,z+.1});}flight({0,0,z-1.1-sl},0,f,1.1,Timber);
        if(stacked){const Ship up{L,B,3.7,lo.lift+H,t0,1,true};shell(up,d.of(.2,.4));const double y1=crown(up,t0)-.1;const Fn in=[&](double y){return std::max(0.,(y<g?half(lo,t0,y):half(up,t0,y))-.10);},ou=[&](double y){return (y<g?half(lo,t0,y):half(up,t0,y))+.03;};
            face(0,z+.25,.2,.75,y1,in,ou,{{-.5,.5,f,f+2.1,2},{-B*.65,-.9,f+.8,f+2,1},{.9,B*.65,f+.8,f+2,1},{-B*.6,B*.6,g+.7,g+2.1,1}},Timber);room({-B*.3,g,mid},"upper hull");}
        else {across(lo,t0,.25,.75,g-.1,{{-.5,.5,f,f+2.1,2},{-B*.65,-.9,f+.8,f+2,1},{.9,B*.65,f+.8,f+2,1}},Timber);room({-B*.3,g,mid},"deck",true);const int N=cols(lo);const auto G=[&](int i,int e){P p=hullAt(lo,std::clamp(t0+(1-t0)*i/N,-.97,.955),0,e);p.x-=e*.12;p.y=g;if(i==0)p.z+=.12;return p;};for(int e:{-1,1})for(int i=0;i<N;++i)rail(G(i,e),G(i+1,e));rail(G(0,-1),G(0,1));rail(G(N,-1),G(N,1));}
        across(lo,.34,0,f,g-.1,{{-B*.36-.45,-B*.36+.45,f,f+2.05,2}},Timber,.12);      /* a bulkhead parts the two rooms: the hull leans outwards, only here a stove has an upright wall behind it; the door stands to one side, so that the wall beside it can be used */
        room({-B*.35,f,mid},"below deck");room({0,f,along(lo,.62)},"bow room");
    }
    // The seed's five layouts. Axis along z, front to the street; returns nothing, takes about 9 x 18 m (joined: 15 x 12).
    enum Layout {Upturned,OnKeel,HalfHull,Stacked,Joined};
    double tip0=0,tip1=0;                                            // where the last ship begins and ends along its axis (at the front: its cut, not the steps)
    void ship(int kind){
        const double B=d.of(3.5,4.1),L=d.of(7.6,8.8);tip0=-.6*L;tip1=.96*L;if(kind==Joined){joined(2,L*1.1,B);tip0=-.55*L;tip1=.55*L;return;}Own own(*this);switch(kind){
        case Upturned:{const Ship h{L,B,4.3,2.75,-1,1,true};const int m=cols(h)/2;upturned(L,B,4.3,-1,1,1,{{-1,m,2},{1,m,2},{-1,m-1,1},{1,m-1,1},{-1,m+1,1},{1,m+1,1}});tip0=-.96*L;break;}
        case OnKeel:onKeel(L,B,false);break;
        case HalfHull:upturned(L*1.35,B,4.6,-.06,1,2,{{-1,1,1},{1,1,1}});tip0=-.081*L;tip1=.96*1.35*L;break;
        default:onKeel(L,B,true);}
    }
    void joined(int n,double L,double B){                            // slices from the middle of ships, gunwale to gunwale: one shared line of posts, a gutter in the valley
        const Ship h{L,B,4.3,2.75,-.5,.5,true};const int m=cols(h)/2;const bool one=n==2;std::unique_ptr<Own> all;if(one)all=std::make_unique<Own>(*this);for(int i=0;i<n;++i){std::unique_ptr<Own> each;if(!one)each=std::make_unique<Own>(*this);In f(b,{(i-(n-1)/2.)*(one?2*B-.06:2*B+.36),0,0},0);std::vector<Cut> c;if(one)c.push_back({i?-1:1,m-1,0});if(i==0)c.push_back({-1,m,1});if(i==n-1)c.push_back({1,m,1});blank=(i>0?1:0)|(i+1<n?2:0);upturned(L,B,4.3,-.5,.5,one&&i?1:2,c);blank=0;if(i+1<n){const double c=one?B-.03:B+.18;b.box(c-.13,c+.13,2.89,2.97,-L*.52,L*.52,Copper);}}
    }
    void shipCorner(){                                               // two halves, their cuts opening on a square room of frames at the corner
        Own own(*this);const double B=3.6,S=3.6;wall(-S,S,-S,.25,0,3.1,{{-2.6,-1.6,.1,2.3,2},{-.8,2.8,.9,2.3,1}},Timber);{In f(b,{0,0,0},M_PI/2);wall(-S,S,-S,.25,0,3.1,{{-2.8,2.8,.9,2.3,1}},Timber);}slab(-S,S,-S,S,.1,.3,Lime);slab(-S,S,-S,S,3.25,.2,Timber);for(int i=0;i<4;++i)b.box(-S-.4,S+.4,2.85,3.05,-S+.6+i*2-.1,-S+.6+i*2+.1,Rust);room({0,.1,0},"corner room");
        for(double yaw:{0.,M_PI/2}){In f(b,{0,0,0},yaw);In g(b,{0,0,S+.06*8.5+.0},0);upturned(8.5,B,4.4,-.06,1,0,{{-1,1,1},{1,1,1}});}
    }
    int plan=-1;
    void fence(P a,P c,bool gate){                                   // old plates between posts, closes the yard between two buildings
        const P u=c-a;const double l=sure::hypot(u.x,u.z);if(l<.05)return;In f(b,{(a.x+c.x)/2,0,(a.z+c.z)/2},sure::atan2(-u.z,u.x));std::vector<Hole> h;if(gate)h={{-1.05,1.05,.0,2.2,2}};wall(-l/2,l/2,0,.12,-.3,2.5,h,SheetSlate);const int n=std::max(1,int(l/2.4));for(int i=0;i<=n;++i){const double x=-l/2+l*i/n;if(!gate||std::abs(x)>1.15)b.box(x-.08,x+.08,-.5,2.6,-.16,-.04,Rust);}
    }
    // A whole ship between two rows of slices, z0..z1, axis at x, the street on side `s`. Short fences from its ends to the rows keep the yard shut.
    void berth(int kind,double x,double z0,double z1,int s){
        const double z=(z0+z1)/2-(kind==HalfHull?5.3:0);{In f(b,{x,0,z},0);ship(kind);}if(kind==Upturned)fence({x,0,z0-.3},{x,0,z+tip0+.15},false);else fence({x+s*2.3,0,z0-.3},{x+s*2.3,0,z+tip0+.5},false);fence({x,0,z+tip1-.15},{x,0,z1+.3},false);
    }
    void shipPlace(){                                                // three blocks, each round a shut yard; the seed picks the block, the ships in it and the side of the gate
        plan=int(d.of(0,2.999));const auto any=[&]{const int k[4]={Upturned,OnKeel,HalfHull,Stacked};return k[size_t(d.of(0,3.999))];};const int g=d.odds(.5)?1:-1;const double B=3.75,Lr=9.5,one=2*B+.36;
        const auto row=[&](int n,double x,double z,double yaw){In f(b,{x,0,z},yaw);joined(n,Lr,B);};
        const auto ribs=[&](double x,double z,int n){for(int i=0;i<n;++i)for(int e:{-1,1})b.tube({x,.3,z+i*1.8},{x+e*2.4,.3,z+i*1.8},{x+e*2.6,2.6,z+i*1.8},.1,Rust);b.box(x-.2,x+.2,-.1,.4,z-1,z+(n-1)*1.8+1,Timber);};
        if(plan==0){                                                 // corner house of two halves; one whole ship on the side street
            const double W=31.9,D=37.6,x0=-W/2,z0=-D/2;block[0]=x0;block[1]=-x0;block[2]=z0;block[3]=-z0;{In f(b,{x0+3.8,0,z0+3.8},0);shipCorner();}row(2,-x0-.2-7.65,z0+Lr/2,0);row(4,.6,-z0-Lr/2,M_PI);
            const double tip=3.8+12.1;fence({x0+tip,0,z0+3.8},{-x0-15.3,0,z0+3.8},false);fence({x0+3.8,0,z0+tip},{x0+3.8,0,-z0-Lr+.3},true);berth(any(),-x0-4.35,z0+Lr,-z0-Lr,1);ribs(-2.5,-3,4);room({3.2,0,3},"yard",true);
        }else if(plan==1){                                           // the working yard: two whole ships at its sides
            const double W=4*one+.3,D=37.6,x0=-W/2,z0=-D/2;block[0]=x0;block[1]=-x0;block[2]=z0;block[3]=-z0;row(4,0,z0+Lr/2,0);row(3,-g*one/2,-z0-Lr/2,M_PI);const double z1=-z0-Lr;
            for(int e:{-1,1})berth(any(),e*(-x0-4.35),z0+Lr,z1,e);fence({g*(-x0-4.35),0,z1+.3},{g*(one-.62),0,z1+.3},true);ribs(0,-4,5);room({4.6,0,-1},"yard",true);
        }else{                                                       // two rows, one whole ship lying across the yard between them
            const double W=4*one+.3,D=2*Lr+12.6,x0=-W/2,z0=-D/2;block[0]=x0;block[1]=-x0;block[2]=z0;block[3]=-z0;row(4,0,z0+Lr/2,0);row(3,one/2,-z0-Lr/2,M_PI);const double z1=-z0-Lr;const int k=any();{In f(b,{-x0-9.4-(k==HalfHull?5.3:0),0,0},M_PI/2);ship(k);}
            const double e=1.5*one+3.15;fence({e,0,-z1-.3},{e,0,z1+.3},false);fence({-e,0,-z1-.3},{-e,0,z1+.3},false);fence({-e,0,z1+.3},{-one+.62,0,z1+.3},true);room({x0+3.6,0,0},"yard",true);
        }
    }

    // ==== GARDENERS ===============================================================================================================
    // Courses belong to the surface of the leaf; real bricks only where a wall ends or is cut: at its corners and beside openings.
    void teeth(double x,double z,double y0,double y1,int side){int i=0;for(double y=y0+.12;y+.22<y1;y+=.46,++i){const double w=i%2?.30:.18;b.box(side>0?x-.03:x-w,side>0?x+w:x+.03,y,y+.22,z-.045,z+.05,i%5==3?Clay:Brick);}}
    // Two leaves with earth between them, from x0 to x1; outside at z, thickness T. The channel runs on top.
    void earthWall(double x0,double x1,double z,double T,double y1,const std::vector<Hole>& H,bool water){
        std::vector<Hole> a=H,c=H;for(Hole& h:a)h.kind=3;wall(x0,x1,z+.15,.3,-.5,y1,a,Brick);wall(x0+.02,x1-.02,z+T/2,T-.6,-.4,y1-.1,a,Earth);wall(x0,x1,z+T-.15,.3,-.5,y1,c,Brick);
        for(const Hole& h:H){teeth(h.x0,z,h.y0,h.y1,-1);teeth(h.x1,z,h.y0,h.y1,1);b.box(h.x0-.25,h.x1+.25,h.y1,h.y1+.2,z-.05,z+T-.02,Ashlar);b.box(h.x0-.02,h.x0,h.y0,h.y1,z+.28,z+T-.28,Lime);b.box(h.x1,h.x1+.02,h.y0,h.y1,z+.28,z+T-.28,Lime);}
        teeth(x0,z,0,y1,1);teeth(x1,z,0,y1,-1);
        for(double x=x0+1.1;x<x1-.3;x+=2.3){bool free=true;for(const Hole& h:H)free&=x<h.x0-.3||x>h.x1+.3;if(free)b.put(Box,{x,y1*.62,z-.02},{.13,.13,.03},Rust);}      // heads of the ties
        if(water){b.box(x0,x1,y1,y1+.3,z,z+.22,Lime);b.box(x0,x1,y1,y1+.3,z+T-.22,z+T,Lime);b.box(x0,x1,y1-.06,y1+.17,z+.22,z+T-.22,Pane);}
    }
    void lowBed(double x0,double x1,double z0,double z1,double y0,double h){if(x1-x0<.6)return;b.box(x0,x1,y0-.2,y0+h,z0,z0+.24,Brick);b.box(x0,x0+.24,y0-.2,y0+h,z0+.24,z1,Brick);b.box(x1-.24,x1,y0-.2,y0+h,z0+.24,z1,Brick);b.box(x0+.24,x1-.24,y0-.1,y0+h-.08,z0+.24,z1,Earth);bed({(x0+x1)/2,y0+h-.08,(z0+.24+z1)/2},(x1-x0)/2-.26,(z1-z0-.24)/2-.03,h,y0>1);}
    static constexpr double Deep=8.1;
    // from the towns: what the houses of the town centre (town/heart.hpp) are made with
    static bool later(){static const bool v=[]{const char* e=std::getenv("PERI_CIV_NEWHOUSES");return e&&*e=='1';}();return v;}
    static bool realShops(){static const bool v=[]{const char* e=std::getenv("PERI_CIV_REALSHOPS");return e&&*e=='1';}();return v;}
    static bool bonded(){static const bool v=[]{const char* e=std::getenv("PERI_CIV_BONDED");return e&&*e=='1';}();return v;}
    static bool doorSill(){static const bool v=[]{const char* e=std::getenv("PERI_CIV_DOORSILL");return e&&*e=='1';}();return v;}
    static bool glassBody(){static const bool v=[]{const char* e=std::getenv("PERI_CIV_GLASSBODY");return e&&*e=='1';}();return v;}
    static bool shopPane(double w,double h){return w>2.1&&h>1.95;}
    int lintel()const{return realShops()&&later()?int(Timber):int(Bronze);}
    void sash(double x0,double x1,double y0,double y1,double z){
        const double w=x1-x0,h=y1-y0;if(w<.3||h<.3)return;const bool shop=w>2.1&&h>1.6;const int kind=int(std::lround(w*100)+std::lround(h*100)*3)%5,m=shop?(realShops()?std::array<int,5>{Timber,Bark,Dark,Timber,Olive}[size_t(kind)]:int(Bronze)):kind<3?int(Timber):int(White);const double f=std::min(shop?.06:.07,w*.12),d=.045,s=shop?.022:.026;
        b.box(x0,x0+f,y0,y1,z-d,z+d,m);b.box(x1-f,x1,y0,y1,z-d,z+d,m);b.box(x0+f,x1-f,y0,y0+f,z-d,z+d,m);b.box(x0+f,x1-f,y1-f,y1,z-d,z+d,m);
        const int n=std::max(1,int(std::ceil((w-2*f)/(shop?1.25:.8))));for(int i=1;i<n;++i){const double x=x0+w*i/n;b.box(x-s*1.4,x+s*1.4,y0+f,y1-f,z-d*.9,z+d*.9,m);}
        if(h>.95&&(shop||w<=1.5)){const double y=y1-(shop?.42:h*.32);b.box(x0+f,x1-f,y-s,y+s,z-d*.8,z+d*.8,m);}
    }
    void leaves(const Hole& h,double z,double th){
        const double w=h.x1-h.x0,H=h.y1-h.y0,f=.055;const P o=out({(h.x0+h.x1)/2,h.y0,z});Dice r(uint64_t(std::llround((o.x+900)*83))*6151+uint64_t(std::llround((o.z+900)*79))*37+uint64_t(std::llround((o.y+90)*10)));const int paint[7]={Timber,Timber,Bark,Timber,SheetOchre,Olive,Indigo},m=paint[size_t(r.of(0,6.999))],frame_=m==Bark?int(Bark):int(Timber);
        b.box(h.x0-.12,h.x1+.12,h.y1,h.y1+.14,z-th/2-.06,z+th/2+.03,lintel());b.box(h.x0,h.x0+f,h.y0,h.y1,z-.07,z+.07,frame_);b.box(h.x1-f,h.x1,h.y0,h.y1,z-.07,z+.07,frame_);
        if(h.swing==2){const int n=w>.8?2:1;for(int i=0;i<n;++i){const double a=h.x0+f+(w-2*f)*i/n+.004,c=h.x0+f+(w-2*f)*(i+1)/n-.004,k=h.y0+.62;b.box(a,c,h.y0+.02,k,z-.02,z+.02,m);b.box(a,a+.055,k,h.y1,z-.022,z+.022,m);b.box(c-.055,c,k,h.y1,z-.022,z+.022,m);b.box(a,c,h.y1-.09,h.y1,z-.024,z+.024,m);b.box(a+.055,c-.055,k,h.y1-.09,z-.007,z+.007,Pane);}return;}
        const int n=w>1.3?2:1,first=r.odds(.5)?1:-1;for(int i=0;i<n;++i){const int e=i?-first:first;const double L=(w-2*f)/n-.01,t=r.of(1.05,1.3);const P u{e*std::cos(t),0,h.swing*std::sin(t)},q{e>0?h.x0+f:h.x1-f,h.y0+.02+(H-.04)/2,z},c=q+u*(L/2);bar(c,u,{0,1,0},{L/2,(H-.04)/2,.021},m);
            for(double y:{-.30,.24})bar(c+P{0,y*H,0},u,{0,1,0},{L/2-.07,.055,.034},m);bar(q+u*(L-.09)+P{0,-.04*H,0},u,{0,1,0},{.05,.014,.06},Dark);}
    }
    void variedBed(double x0,double x1,double z0,double z1,double y0,double h,bool garden=false){
        const P w_=out({x0,y0,z0});Dice r(uint64_t(std::llround((w_.x+500)*97))*7919+uint64_t(std::llround((w_.z+500)*89))*31+uint64_t(std::llround((x1-x0)*1000)));const double q=r.of(0,1);int kind=garden?(q<.5?3:4):q<.2?0:q<.45?1:q<.68?2:q<.85?3:4;
        if(!garden){const double l=x1-x0,e=z1-z0;if(l>2.4){const double cut=l*r.of(0,.26);if(r.odds(.5))x0+=cut;else x1-=cut;}if(e>.95)z0+=(e-.8)*r.of(0,.45);}h=garden||kind==4?r.of(.12,.18):kind==3?std::min(h,r.of(.24,.42)):h*r.of(.62,1.1);const double t=kind==0?.24:kind==1?.20:kind==2?.26:kind==3?.055:.15;const double soil=y0+h-(kind>2?.045:.08);
        const auto side=[&](double a0,double a1,double b0,double b1){const bool X=a1-a0>b1-b0;const double L=X?a1-a0:b1-b0;if(kind==0||kind==1){b.box(a0,a1,y0-.2,y0+h,b0,b1,kind?Ashlar:Brick);return;}
            if(kind==3){b.box(a0,a1,y0-.12,y0+h,b0,b1,Timber);const int n=std::max(1,int(L/1.3));for(int i=0;i<=n;++i){const double s=.05+(L-.1)*i/n;const double px_=X?a0+s:(a0+a1)/2,pz=X?(b0+b1)/2:b0+s;b.box(px_-.045,px_+.045,y0-.3,y0+h+.03,pz-.045,pz+.045,Bark);}return;}
            // found stones laid flat in two courses, the joints of one over the bodies of the other; each lies in or out a little and no two are equally high. A stone here and there is as high as both
            const double T=X?b1-b0:a1-a0,mid=y0+h*r.of(.40,.52);const auto stone=[&](double s,double e,double foot,double top,double deep){const double l=e-s,hu=l/2+.004,hv=T/2*deep,k=std::min(hu,hv),m=s+l/2,off=r.of(-.035,.035)+(1-deep)*T/2*r.of(-1,1),fu=r.of(.86,.98),fv=r.of(.80,.96),ou=r.of(-.05,.05)*hu,ov=r.of(-.06,.06)*hv,mu=(X?a0:b0)+m,mv=(X?(b0+b1)/2:(a0+a1)/2)+off;
                const double c0=k*r.of(.10,.45),c1=k*r.of(.18,.6);const Sec lo_=X?Sec{mu,mv,hu,hv,c0}:Sec{mv,mu,hv,hu,c0},hi_=X?Sec{mu+ou,mv+ov,hu*fu,hv*fv,c1}:Sec{mv+ov,mu+ou,hv*fv,hu*fu,c1};b.loft(foot,top,lo_,hi_,r.odds(.62)?int(Quarry):int(Granite));};
            std::vector<std::pair<double,double>> high;for(double s=0;s<L-.02;){double e=s+r.of(.24,.66);if(L-e<.2)e=L;const bool tall=e-s<.42&&r.odds(.16);stone(s,e,y0-.2,tall?y0+h+r.of(-.05,.03):mid+r.of(.0,.03),r.of(.92,1.08));if(tall)high.push_back({s,e});s=e;}
            for(double s=0;s<L-.02;){double e=s+(r.odds(.25)?r.of(.12,.22):r.of(.22,.58));if(L-e<.16)e=L;bool taken=false;for(auto [p_,q_]:high){if(s<q_-.02&&e>p_+.02){if(p_-s>.1)e=p_;else{s=q_;taken=true;break;}}}if(taken)continue;stone(s,e,mid-.05,y0+h+r.of(-.085,.035),r.of(.80,1.02));s=e;}};
        side(x0,x1,z0,z0+t);side(x0,x0+t,z0+t,z1);side(x1-t,x1,z0+t,z1);b.box(x0+t,x1-t,y0-.1,soil,z0+t,z1,Earth);bed({(x0+x1)/2,soil,(z0+t+z1)/2},(x1-x0)/2-t-.02,(z1-z0-t)/2-.03,h,y0>1);
        // soil that rain and rakes carried over the edge: low ridges at its foot, one end sinks into the ground
        if(y0<1&&h<.45&&z1-z0>x1-x0)for(int e:{0,1})for(double z=z0+r.of(.1,.9);z<z1-.5;z+=r.of(.9,2.4)){const double l=r.of(.3,.75),q_=.22,x=e?x1+.03:x0-.03,o_=(e?1:-1)*(.02+r.of(0,.08));b.rod({x,y0-q_+.055,z},{x+o_,y0-q_+.005,std::min(z1,z+l)},q_,Earth);}
        else if(y0<1&&h<.45)for(double x=x0+r.of(.1,.9);x<x1-.5;x+=r.of(.9,2.4)){const double l=r.of(.3,.75),q_=.22;b.rod({x,y0-q_+.055,z0-.03},{std::min(x1,x+l),y0-q_+.005,z0-.05-r.of(0,.08)},q_,Earth);}
    }
    bool seeThrough=false;      // rooms: the panes of this house are clear
    void side(double x,bool corner,double T,double up=0){                        // the wall between two houses, or, at a corner, the second front
        In f(b,{x-T/2,0,0},-M_PI/2);                                  // now +x runs into the depth, +z towards -x of the house
        In g(b,{0,0,-T},0);std::vector<Hole> h;if(corner)h={{1.9,2.85,.15,2.25,2},{4.9,6.0,1.,2.2,1}};if(corner)earthWall(1.2,Deep,0,T,3.3,h,false);else b.box(0,Deep,-.5,3.3+up,0,T,Brick);
        b.box(0,3.9,3.3+up,4.3+up,0,T,Brick);b.box(3.9,Deep,3.3+up,6.45+up,0,T,Brick);b.box(3.9,Deep,6.45+up,6.55+up,-.02,T+.02,Ashlar);if(corner)lowBed(3.2,Deep,-1.,0,0,.8);
    }
    void gardenHouse(double l,double T,double up=0){                              // between two side walls at x = 0 and x = l
        Own own(*this);const double a=T/2,z=l-T/2,door=a+d.of(.7,1.3),len=run(3.15-up),s0=a+1.05,wx=door+1.9;
        static const bool many=[]{const char* e=std::getenv("PERI_CIV_GARDENBODIES");return e&&std::atoi(e)>0;}();int kind=0,front=Lime;
        if(many){unsigned long long q=(unsigned long long)(std::llround(l*1000))*0x9E3779B97F4A7C15ull+(unsigned long long)(houses)*0xD1B54A32D192ED03ull;q^=q>>29;q*=0xBF58476D1CE4E5B9ull;q^=q>>32;const int k=int(q%100);kind=k<32?0:k<58?1:k<80?2:3;static const int mats[6]={Lime,Ochre,Rose,White,Clay,Lime};front=mats[(q>>20)%6];}
        earthWall(a,z,0,1.2,3.3,{{door,door+1,.15,2.3,2},{wx,std::min(z-.6,wx+d.of(2,2.8)),1.05,2.35,1}},true);lowBed(a+.05,door-.15,-1,0,0,.75);lowBed(door+1.15,z-.05,-1,0,0,.75);
        for(int i=0;i<4;++i)b.rod({z-1.25+i*.35,.7,-.35},{z-1.25+i*.35,3.2,-.08},.02,Bark);for(int i=0;i<3;++i)b.rod({z-1.35,1.2+i*.7,-.3+i*.08},{z-.1,1.2+i*.7,-.3+i*.08},.016,Bark);
        b.box(z-.62,z-.38,3.38,3.44,-.35,.25,Copper);b.box(z-.58,z-.42,.7,3.4,-.33,-.27,Pane);                  // spout and falling water, into the bed's end
        if(up>0){slab(a,z,1.2,4.25,.15,.4,Lime);slab(a,z,4.25,Deep-.6,.15+up,.4+up,Lime);flight({door+.475,.15,4.1-run(up)},0,up,.93,Timber);}else slab(a,z,1.2,Deep-.6,.15,.4,Lime);
        wall(a,z,4.2,.2,.15,3.12,{{door,door+.95,.15+up,up>0?2.15+up:2.2,2},{z-3.4,z-.6,1.+up/2,2.4,1}},Lime);      // up: the back half lies four steps higher, as the slope does
        if(kind==3)wall(a,z,Deep-.3,.6,-.5,4.35,{{z-1.3,z-.35,.15+up,2.25+up,2}},Brick);else wall(a,z,Deep-.3,.6,-.5,6.2,{{z-1.3,z-.35,.15+up,2.25+up,2},{a+1,z-1.2,4.4,5.5,1}},Brick);
        slab(a,z,.9,Deep-.6,3.3,.18,Timber,s0,s0+len,Deep-1.6,Deep-.65);for(int i=0;i<5;++i){const double x=a+.7+i*(l-1.6)/4;b.box(x-.09,x+.09,2.86,3.12,1.1,Deep-1.65,Timber);}
        flight({s0+len,.15+up,Deep-1.13},-M_PI/2,3.15-up,.88,Timber);well(s0,s0+len,Deep-1.6,Deep-.65,3.3,2|4);      // its head lies near the terrace door, the rest of the upper room stays free
        
        if(kind==3){      // an open court on the roof: a light roof on posts keeps the rain out of the stairwell
            const double c0=Deep-1.75,c1=Deep-.32;b.box(s0-.2,s0+len+.2,5.55,5.65,c0,c1,Timber);for(double x:{s0-.12,s0+len+.12})b.rod({x,3.3,c0+.08},{x,5.55,c0+.08},.05,Timber);b.box(a,z,4.35,4.43,Deep-.34,Deep+.02,Ashlar);
        }else{
        wall(a,z,3.95,.24,3.3,6.2,{{door,door+.95,3.3,5.4,2,-1},{door+1.5,z-.5,3.9,5.4,1}},front);b.box(a,z,6.2,6.35,3.7,Deep,Timber);b.box(a+.1,z-.1,6.35,6.7,3.95,Deep-.1,Earth);b.box(a,z,6.2,6.8,3.7,3.94,Brick);
        if(kind==2){      // wind catcher over the stairwell: four piers under a cap, open on all sides
            const double x0=z-1.75,x1=z-.25,c0=Deep-1.6,c1=Deep-.2;bed({(a+x0)/2,6.7,6},(x0-a)/2-.35,1.9,.35,true);b.box(x0,x1,6.35,8.1,c0,c1,front);for(double x:{x0,x1-.24})for(double y:{c0,c1-.24})b.box(x,x+.24,8.1,9.1,y,y+.24,front);b.box((x0+x1)/2-.1,(x0+x1)/2+.1,8.1,9.1,c0,c1,front);b.box(x0-.12,x1+.12,9.1,9.24,c0-.12,c1+.12,Ashlar);
        }else bed({l/2,6.7,6},l/2-.6,1.9,.35,true);
        if(kind==1){      // a roof over the front terrace, on timber posts
            b.box(a,z,6.05,6.2,1.3,3.7,Timber);b.box(a,z,6.2,6.34,1.22,1.42,Timber);const int n=3;for(int i=0;i<n;++i){const double x=a+.12+i*(z-a-.24)/(n-1);b.box(x-.08,x+.08,3.3,5.88,1.32,1.48,Timber);}b.box(a,z,5.88,6.05,1.31,1.49,Timber);
        }}
        lowBed(door+1.6,z-.05,1.35,2.2,3.3,.55);lowBed(a+.05,door-.5,1.35,2.6,3.3,.55);
        room({l/2,.15,2.7},"front room");room({l/2,.15+up,5.3},"back room");room({l/2,3.3,5.2},kind==3?"terrace":"upper room",kind==3);room({l/2,3.3,3.1},"terrace",true);
    }
    double gardenRow(int n,bool corner,std::vector<double> ls={}){double x=0;while(int(ls.size())<n)ls.push_back(d.of(8.4,9.6));const double T=.6;side(0,false,T);for(int i=0;i<n;++i){const double l=ls[size_t(i)];{In f(b,{x,0,0},0);gardenHouse(l,T);}x+=l;side(x,corner&&i==n-1,corner&&i==n-1?1.2:T);}return x;}
    void gardenPlace(){                                              // a street row with its corner house, a second row across a common court; water walls with gates close the court at the sides
        std::vector<double> l{d.of(8.4,9.6),d.of(8.4,9.6),d.of(8.4,9.6)};const double x0=-26,z0=-14,court=12;double X;{In f(b,{x0,0,z0},0);X=gardenRow(3,true,l);}{In f(b,{x0,0,z0+Deep+court},0);gardenRow(3,false,{l[1],l[2],l[0]});}
        block[0]=x0-.3;block[1]=x0+X+1.6;block[2]=z0-1;block[3]=z0+2*Deep+court;const double m=z0+Deep,k=m+4.9;for(double x:{x0+.9,x0+X+.6}){In f(b,{x,0,0},-M_PI/2);earthWall(m,m+court,0,1.2,2.6,{{k-.7,k+.7,.0,2.15,2}},true);}
        const double c=x0+X*.46;for(double z:{m+1.8,m+6.6}){lowBed(x0+2.6,c-1,z,z+2.2,0,.6);lowBed(c+1,x0+X-2.4,z,z+2.2,0,.6);}b.box(c-.65,c-.4,-.2,.25,m+1.6,m+4,Lime);b.box(c+.4,c+.65,-.2,.25,m+1.6,m+4,Lime);b.box(c-.4,c+.4,-.2,.12,m+1.6,m+4,Pane);room({c+3,0,k},"court",true);
    }
};
}
