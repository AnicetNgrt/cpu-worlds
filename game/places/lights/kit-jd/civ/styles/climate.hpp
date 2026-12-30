#pragma once
// HOUSES FROM THEIR CAUSES: climate, material within reach, work, people, age. No style name anywhere: cold, snow and wind give thick walls, steep turf or
// flag roofs, small deep windows, a porch out of the wind and a chimney; the same code on a warm dry coast gives thin walls, a flat roof to sleep on and wide openings.
// A house's own frame: front looks to -z, x to the right, y=0 its floor. The ridge runs along x. Every roof face is made of bodies with x along the eaves, y up the slope, z outwards.
#include "common.hpp"
#include <functional>
namespace civ::styles {
struct Life {                                                    // one row of the houses file, in this order
    double mean=10,snow=0,wind=5,windFrom=1,rain=600;             // yearly mean in degrees C; snow load kN/m2; m/s; +1: the wind comes from the house's +x end, -1: from -x; mm a year
    double timber=.5,stone=.5,turf=.5,clay=0;                     // within reach, 0..1
    double boats=0,age=50,people=5;                               // boats of this household; years; heads
    double L=9,D=6;int storeys=1;                                 // along the front, front to back
    double ground[4]={0,0,0,0};                                   // against the floor: front left, front right, back left, back right
    double kind=0;unsigned seed=1;                                // 0 a home, 1 a boat shed, 2 drying racks, 3 boats laid up
};
enum RoofKind {Turf,Flags,Boards,FlatRoof,Loam};enum WallKind {Rubble,Planks,Render,Mud};      // Loam: a low roof of earth on poles, for cold without rain; Mud: earth walls in lifts, always on a foot of stone
struct Built {                                                   // what the causes decide; printed by the tool, so it can be checked
    double thick,pitch,over,glass;RoofKind roof;WallKind wall,upper;bool porch,chimney,berm,wing,roped,store;double room;
};
inline Built decide(const Life& l){
    Dice d(uint64_t(l.seed)*2654435761u+5);Built b{};const double cold=std::clamp((14-l.mean)/18,0.,1.);
    b.thick=.38+.55*cold;b.room=2.75-.45*cold;                    // warmth is kept by thickness and by low rooms
    b.glass=1.35-.85*cold;                                       // width of a window
    const bool rough=l.wind>9;b.over=rough?.18:.45;               // wind lifts wide eaves
    const bool dry=l.snow<.4&&l.rain<(l.mean>14?450:300);                         // nothing to shed: a low roof is warmer, cheaper in wood and safer in the wind
    if(dry)b.roof=l.mean>14?FlatRoof:Loam,b.pitch=l.mean>14?0:.20;
    else if(l.turf>.35&&l.mean<8&&(l.age>90||l.stone<.45||l.timber<.2))b.roof=Turf,b.pitch=.66+.04*std::min(l.snow,2.);      // steeper and the sods slide
    else if(l.stone>.4)b.roof=Flags,b.pitch=.42+.29*std::min(l.snow,2.);                                                  // split stone for the younger houses; snow must slide
    else b.roof=Boards,b.pitch=.55+.30*std::min(l.snow,2.);
    const double lies=d.of(0,l.stone+l.clay+1e-9);                // what lies nearest to this plot
    b.wall=l.mean>14&&(dry||l.clay>.3)?Render:l.timber>.55&&l.timber>l.stone?Planks:lies<l.stone?Rubble:Mud;b.upper=l.storeys>1&&l.age<60&&l.timber>.3?Planks:b.wall;      // young upper storeys of boards, where there are any
    b.porch=l.mean<8;b.chimney=l.mean<15;b.berm=b.roof==Turf&&l.wind>7&&l.age>130;b.wing=l.people>6.5;b.roped=rough&&(b.roof==Turf||b.roof==Boards);b.store=l.boats>.9;return b;
}
struct Hearth {
    HouseKit& kit;Build b;Dice d;int fish=-1,net=-1,tone=Pale;       // tone: the lime wash of this house
    struct Hole {double x,y,w,h;int kind;};                       // middle, sill, size in the face; 0 window, 1 door, 2 open
    Hearth(HouseKit& k,unsigned seed):kit(k),d(uint64_t(seed)*2654435761u+11){static const int t[5]={Pale,White,Ochre,Pale,Rose};tone=t[seed*2654435761u>>29&7?(seed*2654435761u>>26)%5:0];}
    // A box with any three axes.
    Solid& set(P c,P u,P v,P w,P h,int m){Solid& q=b.put(Box,c,h,m);q.u=b.turn(u);q.v=b.turn(v);q.w=b.turn(w);return q;}
    template<class F> void side(int k,double L,double D,F f){       // 0 front, 1 the -x end, 2 back, 3 the +x end; in f: x along the face, z into the wall
        const double yaw=b.yaw;const P at=b.at;const P mid[4]={{0,0,-D/2},{-L/2,0,0},{0,0,D/2},{L/2,0,0}};b.at=at+b.turn(mid[k]);b.yaw=yaw+k*M_PI/2;f(k%2?D:L);b.yaw=yaw;b.at=at;}
    // ---- one wall face
    void wall(WallKind kind,double W,double y0,double y1,double rise,double t,const std::vector<Hole>& hole,double foot){
        const double half=W/2,p=rise>0?rise/half:0;const auto reach=[&](double y){return y<=y1||p<=0?half:half-(y-y1)/p;};const double top=y1+rise;
        // core, column by column round the openings
        {std::vector<double> x{-half+.04,half-.04};for(const Hole& h:hole){x.push_back(h.x-h.w/2);x.push_back(h.x+h.w/2);}std::sort(x.begin(),x.end());const int m=kind==Planks?Timber:kind==Rubble?Earth:kind==Mud?Ochre:Clay;const double z0=kind==Render?.02:kind==Mud?.02:.07;
            for(size_t i=1;i<x.size();++i){const double a=x[i-1],e=x[i],c=(a+e)/2;if(e-a<.01)continue;std::vector<std::array<double,2>> gap;for(const Hole& h:hole)if(std::abs(c-h.x)<h.w/2)gap.push_back({h.y,h.y+h.h});std::sort(gap.begin(),gap.end());double y=y0;for(const auto& g:gap){b.box(a,e,y,g[0],z0,t,m);y=g[1];}b.box(a,e,y,y1,z0,t,m);}}
        const auto row=[&](double y,double h,auto put){                // free stretches of a row
            double r=reach(y+h*.6);if(r<.12)return;std::vector<std::array<double,2>> s{{-r,r}};for(const Hole& o:hole)if(y+h>o.y+.02&&y<o.y+o.h-.02){std::vector<std::array<double,2>> n;for(const auto& q:s){const double a=o.x-o.w/2,e=o.x+o.w/2;if(e<=q[0]||a>=q[1]){n.push_back(q);continue;}if(a>q[0])n.push_back({q[0],a});if(e<q[1])n.push_back({e,q[1]});}s=n;}for(const auto& q:s)if(q[1]-q[0]>.03)put(q[0],q[1]);};
        if(kind==Rubble){
            double y=std::max(y0,foot);while(y<top-.05){                // field stones, laid dry in rough courses; the largest at the foot
                const double low=std::clamp((y-foot)/1.6,0.,1.),h=std::min(top-y,d.of(.24,.40)*(1-low)+d.of(.13,.25)*low);
                row(y,h,[&](double a,double e){double x=a;while(x<e-.01){double w=(d.odds(.25)?d.of(.55,.95):d.of(.17,.5))*(1.25-.35*low);if(x==a||e-x-w<.15)w*=1.25;if(e-x-w<.16)w=e-x;const double in=d.of(-.035,.03)-(1-low)*.05,hh=h*d.of(.86,1.06),tilt=d.of(-.09,.09),face=d.of(-.09,.09);
                    if(d.odds(.28)&&w<.5){const double k=d.of(.35,.65);for(int e_:{0,1})b.put(Box,{x+w/2,y+(e_?h*(1+k)/2:h*k/2),in+.17},{w/2-.008,h*(e_?1-k:k)/2-.004,.17+d.of(-.02,.02)},Quarry,d.of(-.08,.08));x+=w;continue;}      // two thin ones for a thick one
                    Solid& q=b.put(Box,{x+w/2,y+hh/2,in+.17},{w/2-.008,hh/2-.004,.17},Quarry,face);const P u=q.u,v=q.v;q.u=(u+v*tilt).unit();q.v=(v-u*tilt).unit();x+=w;}});
                y+=h;}
            for(const Hole& o:hole){b.box(o.x-o.w/2-d.of(.18,.3),o.x+o.w/2+d.of(.18,.3),o.y+o.h,o.y+o.h+.20,-.045,t,Quarry);if(o.kind==0)b.box(o.x-o.w/2-.12,o.x+o.w/2+.12,o.y-.09,o.y,-.09,t*.6,Quarry);}
        }else if(kind==Planks){                                      // upright boards, a narrow one over each joint; none quite as wide or as long as the next
            double x=-half;while(x<half-.02){const double w=std::min(half-x,d.of(.15,.24)),c=x+w/2;double e=p>0?std::min(top,y1+(half-std::abs(c))*p):y1;double y=y0-d.of(0,.05);std::vector<Hole> g;for(const Hole& o:hole)if(std::abs(c-o.x)<o.w/2+w*.4)g.push_back(o);std::sort(g.begin(),g.end(),[](const Hole& a,const Hole& q){return a.y<q.y;});const double z=d.of(-.004,.012);
                const auto plank=[&](double a,double q){if(q>a+.03){b.box(x+.004,x+w-.004,a,q,z,.08,Timber);b.box(x+w-.025,x+w+.025,a,q,z-.022,z+.01,Timber);}};for(const Hole& o:g){plank(y,o.y);y=o.y+o.h;}plank(y,e);x+=w;}
            for(const Hole& o:hole)if(o.kind<2)for(int s:{-1,1})b.box(o.x+s*(o.w/2+.05)-.06,o.x+s*(o.w/2+.05)+.06,o.y-.05,o.y+o.h+.1,-.045,.1,Timber);for(const Hole& o:hole)if(o.kind<2)b.box(o.x-o.w/2-.16,o.x+o.w/2+.16,o.y+o.h,o.y+o.h+.12,-.07,.1,Timber);
        }else if(kind==Mud){                                          // the core IS the wall; here only what years do to it: bulges, a washed-out foot, patches by hand, cracks from the corners of openings
            const auto clear=[&](double x,double y,double r){if(std::abs(x)>half-r||y<y0+r*.6||y>(p>0?y1+(half-std::abs(x))*p:y1)-r)return false;for(const Hole& o:hole)if(std::abs(x-o.x)<o.w/2+r&&y>o.y-r&&y<o.y+o.h+r)return false;return true;};
            for(int e_:{-1,1})b.drum(e_*(half-.17),.20,y0,y1-.02,.20,.20,Ochre);
            for(const Hole& o:hole)for(int e_:{-1,1})if(d.odds(.7)){double x=o.x+e_*o.w/2,y=o.y+o.h+.12;for(int k=0;k<5;++k){const double nx=x+e_*d.of(.02,.13),ny=y+d.of(.08,.22);if(!clear(nx,ny,.05))break;b.rod({x,y,.024},{nx,ny,.024},.005,Dark);x=nx;y=ny;}}
            for(const Hole& o:hole)if(o.kind<2){for(int i=0;i<3;++i)b.rod({o.x-o.w/2-.22+d.of(-.06,.06),o.y+o.h+.05,.04+.12*i},{o.x+o.w/2+.22+d.of(-.06,.06),o.y+o.h+.05,.04+.12*i},.05,Bark);if(o.kind==0)b.box(o.x-o.w/2-.1,o.x+o.w/2+.1,o.y-.06,o.y,-.06,t*.6,Quarry);}
        }else{double y=y0;std::vector<double> cut{y0,y1};for(const Hole& o:hole){cut.push_back(o.y);cut.push_back(o.y+o.h);}std::sort(cut.begin(),cut.end());for(size_t i=1;i<cut.size();++i){const double h=cut[i]-cut[i-1];if(h>.005)row(y,h,[&](double a,double e){b.box(a,e,y,y+h,0,.06,tone);});y=cut[i];}}
        int id=int(d.next()&0xffff);for(const Hole& o:hole){++id;if(o.kind==0)window(o,t,kind);else if(o.kind==1)door(o,t);}
    }
    void window(const Hole& o,double t,WallKind kind){
        const double z=std::min(.42,t*.5),a=o.x-o.w/2,e=o.x+o.w/2;for(double x:{a,e-.06})b.box(x,x+.06,o.y,o.y+o.h,z-.05,z+.06,Timber);for(double y:{o.y,o.y+o.h-.06})b.box(a,e,y,y+.06,z-.05,z+.06,Timber);
        if(o.w>.55)b.box(o.x-.02,o.x+.02,o.y,o.y+o.h,z-.03,z+.03,Timber);b.box(a,e,o.y+o.h*.55-.018,o.y+o.h*.55+.018,z-.03,z+.03,Timber);
        glass(b,a+.05,e-.05,o.y+.05,o.y+o.h-.05,z+.01,1+int(o.x*3+40)+97*int(o.y/2),homeUse(d),o.x-1.7,3.4,o.y-.95);
        if(kind!=Render&&d.odds(.6)){const int s=d.odds(.5)?1:-1;const double x=o.x+s*(o.w/2+.03),a_=d.of(.12,.5);      // one shutter of three boards, hung on the wall, never quite flat
            const P u{s*sure::cos(a_),0,-sure::sin(a_)},w{sure::sin(a_)*s,0,sure::cos(a_)};for(int i=0;i<3;++i){const double k=(i+.5)*o.w/3;set(P{x,o.y+o.h/2,-.05}+u*k,u,{0,1,0},u.cross({0,1,0}),{o.w/6-.004,o.h/2-d.of(0,.015),.014},Timber);}(void)w;for(double y:{.2,.8})set(P{x,o.y+o.h*y,-.05}+u*(o.w/2)+u.cross({0,1,0})*(u.cross({0,1,0}).z<0?.022:-.022),u,{0,1,0},u.cross({0,1,0}),{o.w/2-.02,.035,.01},Timber);}
    }
    void door(const Hole& o,double t){
        const double z=std::min(.22,t*.5),a=o.x-o.w/2,e=o.x+o.w/2;for(double x:{a,e-.08})b.box(x,x+.08,o.y,o.y+o.h,z-.06,z+.08,Timber);b.box(a,e,o.y+o.h-.08,o.y+o.h,z-.06,z+.08,Timber);
        double x=a+.08;while(x<e-.09){const double w=std::min(e-.08-x,d.of(.13,.2));b.box(x+.003,x+w-.003,o.y+.03,o.y+o.h-.08,z,z+.045,Timber);x+=w;}
        for(double y:{.35,o.h*.52,o.h-.42})b.box(a+.1,e-.1,o.y+y,o.y+y+.05,z-.012,z,Dark);b.box(e-.22,e-.19,o.y+.95,o.y+1.16,z-.05,z-.02,Dark);b.box(e-.23,e-.18,o.y+.93,o.y+.97,z-.05,z,Dark);b.box(e-.23,e-.18,o.y+1.14,o.y+1.18,z-.05,z,Dark);b.box(a-.15,e+.15,o.y-.14,o.y+.03,-.32,t,Quarry);
    }
    // ---- one roof face: from the eaves line (middle E) inwards over `run`, up by `rise`. Its left and right ends at the eaves and at the top.
    void face(RoofKind kind,P E,P in,double run,double rise,double a0,double a1,double b0,double b1,bool roped){
        const double s=sure::hypot(run,rise),c=run/s,k=rise/s;const P up{0,1,0},v=in*c+up*k,w=up*c-in*k,u=v.cross(w);const auto at=[&](double x,double t,double h){return E+u*x+v*t+w*h;};const auto lo=[&](double t){return a0+(b0-a0)*t/s;};const auto hi=[&](double t){return a1+(b1-a1)*t/s;};
        if(kind==Boards){double x=std::min(a0,b0);const double end=std::max(a1,b1);while(x<end-.02){const double q=std::min(end-x,d.of(.15,.23)),m=x+q/2;double t0=0,t1=s;if(m<b0&&b0>a0)t1=std::min(t1,s*(m-a0)/(b0-a0));if(m>b1&&b1<a1)t1=std::min(t1,s*(a1-m)/(a1-b1));if(t1>.05){const double l=t1-t0+d.of(0,.05);set(at(m,t0+l/2-.04,.02),u,v,w,{q/2-.003,l/2,.014},Timber);set(at(x+q,t0+l/2-.03,.045),u,v,w,{.045,l/2,.012},Timber);}x+=q;}return;}
        if(kind==Loam){                                            // poles, brush, a hand of clay, smoothed anew every few years; stones along the edge hold it in the wind
            for(double x=a0+.2;x<a1-.1;x+=d.of(.5,.62))b.rod(at(x,-d.of(.10,.24),-.09),at(x,s,-.09),d.of(.05,.07),Bark);set(at((a0+a1)/2,s/2-.03,-.015),u,v,w,{(a1-a0)/2+.03,s/2+.05,.028},Bark);double x=a0;while(x<a1-.01){double l=d.of(1.5,3.2);if(a1-x-l<.8)l=a1-x;set(at(x+l/2,s/2,.105+d.of(-.008,.008)),u,v,w,{l/2+.01,s/2,.095},Clay);x+=l;}
            for(double q=a0+.15;q<a1-.1;){const double r=d.of(.09,.19);Solid& o=b.put(Box,at(q+r,.12+d.of(-.03,.05),.19+r*.4),{r*.95,r*.45,r*.7},Quarry,d.of(-.3,.3));(void)o;q+=2*r+d.of(.02,.5);}return;}
        if(kind==Flags){                                           // split stone, the largest at the eaves, each course lapping the one below
            double t=0;while(t<s-.02){const double g=.50-.22*t/s,q=std::min(g+.17,s-t+.10),a=lo(t+g/2),e=hi(t+g/2);double x=a-d.of(0,.05);while(x<e-.02){double l=d.of(.32,.74)*(1.15-.4*t/s);if(e-x-l<.2)l=e-x+d.of(0,.04);const double lap=.105+d.of(-.012,.012);const P v2=(v-w*lap).unit(),w2=(w+v*lap).unit();set(at(x+l/2,t+q/2-.05+d.of(-.02,.02),.075),u,v2,w2,{l/2-.004,q/2,d.of(.014,.027)},Quarry);x+=l;}t+=g;}return;}
        const auto sag=[&](double x,double t){return -.09*std::sin(M_PI*std::clamp(t/s,0.,1.))*(1+.6*std::sin(x*1.1+a0*3))+.03*std::sin(x*2.7+t*3.1);};      // rafters give way over the years. The blades themselves come from the plant system
        {double t=0;while(t<s-.02){                                 // sods over earth; dry grass of several years
            const double g=std::min(s-t,d.of(.38,.55)),a=lo(t+g*.5),e=hi(t+g*.5);set(at((a+e)/2,t+g/2,.05),u,v,w,{(e-a)/2,g/2+.01,.075},Earth);double x=a;while(x<e-.02){double l=d.of(.5,1.25);if(e-x-l<.3)l=e-x;const double h=.10+d.of(-.012,.012),tilt=d.of(-.02,.02);const P w2=(w+u*tilt).unit(),u2=(u-w*tilt).unit();set(at(x+l/2,t+g/2,.12+h+sag(x+l/2,t+g/2)),u2,v,w2,{l/2+.05,g/2+.07,h},Olive);
                    x+=l;}t+=g;}
            for(double x=a0+.05;x<a1;x+=d.of(.03,.07)){const double l=d.of(.08,.24);const P q=at(x,.0,d.of(.18,.30));b.rod(q,q+in*(-.4*l)+P{d.of(-.03,.03),-.7*l,0},.0045,d.odds(.5)?Wool:Olive);}
            b.rod(at(a0-.08,-.07,.13),at(a1+.08,-.07,.13),.075,Bark);for(double x=a0+.5;x<a1-.2;x+=1.6)b.rod(at(x,-.16,-.08),at(x,-.16,.33),.03,Timber);}
        if(roped)for(double x=std::max(a0,b0)+.45;x<std::min(a1,b1)-.2;x+=d.of(.95,1.25)){const P q=at(x,-.18,.36);b.rod(at(x,s,.40),q,.016,Wool);const double l=d.of(.35,.6);b.rod(q,q-P{0,l,0},.016,Wool);const double r=d.of(.10,.15);b.put(Oval,q-P{0,l+r*.7,0},{r,r*.85,r*.9},Quarry,d.of(0,3));}
    }
    // ---- a whole roof over L x D, eaves at y; hip: 0 none, else the end (+1 or -1) that slopes down to the wind
    void roof(RoofKind kind,double L,double D,double y,double pitch,double over,int hip,bool roped,int fill){
        const double rise=D/2*pitch,verge=.14;if(kind==FlatRoof){b.box(-L/2+.1,L/2-.1,y-.3,y,-D/2+.1,D/2-.1,Clay);for(int s:{-1,1}){b.box(-L/2,L/2,y-.3,y+.62,s*(D/2-.13)-.13,s*(D/2-.13)+.13,tone);b.box(s*(L/2-.13)-.13,s*(L/2-.13)+.13,y-.3,y+.62,-D/2,D/2,tone);}return;}
        const double l0=hip<0?D/2:0,r0=hip>0?D/2:0;const double run=D/2+over,ye=y-over*pitch,top=y+rise;
        b.loft(y-.05,top-.03,{0,0,L/2-.10,D/2-.08},{(l0-r0)/2,0,(L-l0-r0)/2-.10,.03},fill);
        for(int s:{-1,1}){const double e0=hip<0?-L/2-over:-L/2-verge,e1=hip>0?L/2+over:L/2+verge,t0=hip<0?-L/2+D/2:e0,t1=hip>0?L/2-D/2:e1;const P in{0,0,double(-s)};const P u=in.cross({0,1,0});const bool same=u.x>0;face(kind,{0,ye,s*run},in,run,top-ye,same?e0:-e1,same?e1:-e0,same?t0:-t1,same?t1:-t0,roped);}
        if(hip)face(kind,{hip*(L/2+over),ye,0},{double(-hip),0,0},run,top-ye,-run,run,-.01,.01,false);
        const double x0=hip<0?-L/2+D/2-.1:-L/2-verge,x1=hip>0?L/2-D/2+.1:L/2+verge,c=1/std::sqrt(1+pitch*pitch);
        if(kind==Loam)b.box(x0,x1,top+.02,top+.20,-.22,.22,Clay);
        else if(kind==Turf){double x=x0;while(x<x1-.02){double l=d.of(.6,1.2);if(x1-x-l<.3)l=x1-x;b.box(x-.02,x+l+.02,top+.10,top+.33+d.of(-.03,.03),-.30,.30,Olive);x+=l;}}
        else for(int s:{-1,1}){const P v{0,c*pitch,-s*c},w{0,c,s*c*pitch};double x=x0;while(x<x1-.02){double l=kind==Flags?d.of(.55,.95):2.6;if(x1-x-l<.35)l=x1-x;const P u=v.cross(w);set(P{x+l/2,top,0}-v*.15+w*(kind==Flags?.17:.085),u,v,w,{l/2-.004,.19,kind==Flags?.03:.014},kind==Flags?Quarry:Timber);x+=l;}}
        if(hip&&kind!=Turf)for(int s:{-1,1}){const P a{hip*(L/2+over),ye,s*run},e{hip*(L/2-D/2),top,0};const int n=int((e-a).size()/.55);for(int i=0;i<n;++i){const P m=a+(e-a)*((i+.5)/n),v=(e-a).unit(),w=(P{0,1,0}-v*v.y).unit();set(m+w*.15,v.cross(w),v,w,{.17,.32,.03},kind==Flags?Quarry:Timber);}}
        if(hip&&kind==Turf)for(int s:{-1,1})b.rod(P{hip*(L/2+over),ye+.18,s*run},P{hip*(L/2-D/2),top+.2,0},.17,Olive);
    }
    void chimney(double x,double y0,double y1){
        double y=y0;int n=0;while(y<y1){const double h=d.of(.13,.21),X=.46+d.of(-.02,.02),Z=.38+d.of(-.02,.02),m=d.of(-.15,.15);if(n++%2)for(int s:{-1,1})b.put(Box,{x+(s*X+m)/2,y+h/2,0},{(X-s*m)/2-.005,h/2-.004,Z},Quarry,d.of(-.02,.02));else for(int s:{-1,1})b.put(Box,{x,y+h/2,(s*Z+m)/2},{X,h/2-.004,(Z-s*m)/2-.005},Quarry,d.of(-.02,.02));y+=h;}
        b.box(x-.28,x+.28,y-.01,y+.012,-.2,.2,Dark);for(int s:{-1,1})for(int k:{-1,1})b.box(x+s*.33-.09,x+s*.33+.09,y,y+.2,k*.25-.08,k*.25+.08,Quarry);b.put(Box,{x+.02,y+.23,0},{.53,.032,.44},Quarry,.04);
    }
    // ---- a body with four walls and a roof. type of each side, its openings
    void body(double L,double D,double H,double foot,double t,WallKind low,WallKind up,double split,RoofKind r,double pitch,double over,int hip,bool roped,const std::array<std::vector<Hole>,4>& hole,int skip=-1){
        for(int k=0;k<4;++k)if(k!=skip)side(k,L,D,[&](double W){const double rise=k%2&&r!=FlatRoof&&!(hip==(k==3?1:-1))?D/2*pitch:0;
            if(low==up)wall(low,W,foot,H,rise,t,hole[size_t(k)],foot);else{std::vector<Hole> a,c;for(const Hole& o:hole[size_t(k)]){if(o.y<split)a.push_back(o);else c.push_back(o);if(o.y<split&&o.y+o.h>split){Hole q=o;q.kind=2;c.push_back(q);}}wall(low,W,foot,split,0,t,a,foot);const P at=b.at;const double in=up==Mud?.05:.1;b.at=at+b.turn({0,0,in});wall(up,W-2*in,split,H,rise,up==Mud?t-.05:.22,c,foot);b.at=at;if(up==Planks)b.box(-W/2-.03,W/2+.03,split-.1,split+.08,-.03,.3,Timber);}});
        roof(r,L,D,H,pitch,over,hip,roped,up==Planks?Timber:up==Rubble?Earth:Clay);
    }
    // A lobby before an opening that is already there; the main wall is not touched. x: middle of the opening, z: front plane of the wall, w x h: its clear size, deep: how far it stands out,
    // side: +1 or -1, where its own door looks (away from the wind), foot: where its walls begin, land: ground before that door, both against the floor.
    void porch(double x,double z,double w,double h,double deep,double pitch,WallKind walls,RoofKind cover,int side,double foot,double land){
        const double yaw=b.yaw,pd=w+1.05,ph=h+.12;const P at=b.at;b.at=at+b.turn({x,0,z-deep/2+.15});b.yaw=yaw+M_PI/2;std::array<std::vector<Hole>,4> g;      // this frame: x points away from the house front to back
        g[size_t(side<0?0:2)].push_back({0,.03,.86,std::min(1.88,h-.1),1});if(d.odds(.7))g[1].push_back({0,1.15,.34,.42,0});
        if(walls==Planks)body(deep,pd,ph,0,.12,walls,walls,9,cover,pitch,.12,0,false,g);else body(deep,pd,ph,foot,.42,walls==Mud?Rubble:walls,walls,walls==Mud?.55:9,cover,pitch,.12,0,false,g);
        if(walls==Planks)b.box(-deep/2-.08,deep/2,foot,0,-pd/2-.08,pd/2+.08,Quarry);b.yaw=yaw;
        b.at=at+b.turn({x+side*(pd/2),0,z-deep/2+.15});const int n=std::max(1,int(std::ceil(-land/.19)));for(int i=0;i<n;++i)b.box(std::min(side*(.34*i),side*(.34*(i+1)+.1)),std::max(side*(.34*i),side*(.34*(i+1)+.1)),land-.4,-.02-.18*i,-.65-.03*i,.62+.04*i,Quarry);
        b.pipe({{0,2.0,-.62},{side*.05,2.18,-.62},{side*.34,2.18,-.62},{side*.34,2.08,-.62}},.014,Dark,.06);Houses2::hood(b,{side*.34,1.98,-.62},.075);b.at=at;
    }
    // ---- the household
    void home(const Life& l){
        const Built q=decide(l);const int ws=l.windFrom>0?1:-1;const double foot=std::min({l.ground[0],l.ground[1],l.ground[2],l.ground[3]})-.45,L=l.L,D=l.D,t=q.thick,loft_=l.storeys>1?q.room*(l.age>100?.55:1.):0,H=q.room+.15+loft_;
        std::array<std::vector<Hole>,4> h;const double gw=q.glass,gh=q.glass*1.15,sill=q.room*.40;const double doorX=-ws*L*d.of(.10,.24);
        h[0].push_back({doorX,.03,.95,2.0,1});
        {const double from=doorX+ws*2.1,to=ws*(L/2-1.2);const double wide=std::abs(to-from);const int n=q.roof==FlatRoof?2:wide>4?2:1;for(int i=0;i<n;++i)if((to-from)*ws>.2)h[0].push_back({from+(to-from)*(i+.5)/n+d.of(-.2,.2),sill+d.of(-.08,.08),gw*d.of(.9,1.1),gh,0});if(L/2-std::abs(doorX)>2.6)h[0].push_back({-ws*(L/2-1.15),sill,gw*.85,gh*.9,0});}      // rooms towards the light
        h[2].push_back({d.of(-.25,.25)*L,sill+.1,gw*.75,gh*.75,0});
        const int lee=ws>0?1:3;h[size_t(lee)].push_back({d.of(-.6,.6),sill,gw*.9,gh,0});if(q.pitch*D/2>1.7)h[size_t(lee)].push_back({0,H+.45,gw*.8,gh*.75,0});      // the wind's side has no opening at all when it is cold
        if(l.mean>8)h[size_t(4-lee)].push_back({0,sill,gw,gh,0});
        if(loft_>1.6)for(int i=0;i<2;++i)h[0].push_back({(i-.5)*L*.46,q.room+.15+loft_*.35,gw*.9,gh*.85,0});
        const int hip=q.roof!=FlatRoof&&l.wind>7&&l.storeys<2?ws:0;const double joint=q.wall==Mud?.55:q.room+.15;const WallKind low=q.wall==Mud?Rubble:q.wall;body(L,D,H,foot,t,low,q.upper,joint,q.roof,q.pitch,q.over,hip,q.roped,h);const double ridge=H+D/2*q.pitch;
        if(q.chimney){chimney(-ws*L*.04+d.of(-.3,.3),H,ridge+1.05);if(L>10)chimney(-ws*(L/2-.75),H,ridge+.85);}
        const double yaw=b.yaw;const P at=b.at;
        if(q.porch){const WallKind pk=l.timber<.3||(l.age>110&&l.stone>.5)?q.wall:Planks;porch(doorX,-D/2,.95,2.0,1.7+d.of(0,.4),q.pitch*1.05,pk,q.roof,-ws,foot,std::min(l.ground[0],l.ground[1]));
        }else{lampAt(b,{doorX+.8,2.1,-D/2},.35);const double g0=std::min(l.ground[0],l.ground[1]);for(int i=0;i<std::max(1,int(std::ceil(-g0/.19)));++i)b.box(doorX-.8,doorX+.8,g0-.4,-.02-.18*i,-D/2-.4*(i+1),-D/2+.1,Quarry);
            if(q.roof==FlatRoof)shade(l,H,foot,doorX);}
        if(q.wing){                                                // more people: a wing on the wind's side, so the yard before the door lies still
            const double wl=l.D*.62,wd=D*.80;b.at=at+b.turn({ws*(L/2-wd/2),0,-D/2-wl/2+.3});b.yaw=yaw+M_PI/2;std::array<std::vector<Hole>,4> g;g[1].push_back({0,sill,gw,gh,0});body(wl,wd,q.room,foot,t,low,q.wall,q.wall==Mud?.55:99,q.roof,q.pitch,q.over,0,q.roped,g);b.yaw=yaw;b.at=at;}
        if(q.store){                                               // gear and nets under a lower roof at the sheltered end
            const double sl=3.2+d.of(0,.8),sd=D*.86;b.at=at+b.turn({-ws*(L/2+sl/2-.12),0,(D-sd)/2*.6});std::array<std::vector<Hole>,4> g;g[0].push_back({0,.02,1.5,1.85,1});const double f0=std::min(foot,foot);const WallKind sk=l.timber<.3?q.wall:Planks;body(sl,sd,2.0,f0,sk==Planks?.14:.4,sk==Mud?Rubble:sk,sk,sk==Mud?.55:99,l.timber>.4?Boards:q.roof,q.pitch*.94,q.over,0,q.roped,g);b.box(-sl/2-.06,sl/2+.06,f0,.02,-sd/2-.07,sd/2+.07,Quarry);b.at=at;}
        if(q.berm){const double y=std::min(H*.62,1.5);b.loft(foot,y,{ws*(L/2+.55),0,.95,D/2+1.2,.3},{ws*(L/2+.1),0,.32,D/2+.35,.2},Olive);b.loft(foot,y,{0,D/2+.55,L/2+.4,.95,.3},{0,D/2+.1,L/2+.1,.32,.2},Olive);for(int i=0;i<60;++i){const double r=d.of(.1,.24);const bool e=d.odds(.4);const double k=d.of(0,1);b.put(Oval,e?P{ws*(L/2+.30+.95*(1-k)),foot+(y-foot)*k,d.of(-.5,.5)*D}:P{d.of(-.5,.5)*L,foot+(y-foot)*k,D/2+.30+.95*(1-k)},{r,r*.45,r},d.odds(.7)?Olive:Wool,d.of(0,3));}}
        if(l.mean<8){const double x=ws*(L/2-1.9),n=5;const double g0=std::min(l.ground[0],l.ground[1]);if(!q.wing)for(int j=0;j<int(n);++j)for(int i=0;i<9-j;++i){const double r=d.of(.055,.085);b.rod({x-.75+.17*(i+j*.5),g0+.09+.15*j,-D/2-.62+d.of(-.08,.05)},{x-.75+.17*(i+j*.5)+d.of(-.04,.04),g0+.09+.15*j,-D/2-.06},r,Bark);}}      // driftwood, dry under the eaves
    }
    // ---- life in the heat: a deep loggia of arches before the rooms, its roof is the first terrace; screens before the windows; a stair, poles and cloth on the roof
    void shade(const Life& l,double H,double foot,double doorX){
        const double L=l.L,D=l.D,z0=-D/2-2.5,line=1.75,top=2.95;const int n=std::max(2,int(std::lround(L/2.5)));const double w=L/n;for(int i=0;i<n;++i)b.arch(-L/2+w*(i+.5),z0+.17,line,top,w/2,.17,w/2-.17,w*.36,Kit::Round,tone);for(int i=0;i<=n;++i){const double x=std::clamp(-L/2+w*i,-L/2+.17,L/2-.17);b.box(x-.17,x+.17,foot,line,z0,z0+.34,tone);b.box(x-.21,x+.21,line-.10,line,z0-.03,z0+.38,Ashlar);}
        for(int e:{-1,1}){b.box(e*(L/2-.13)-.13,e*(L/2-.13)+.13,foot,.9,z0+.3,-D/2,tone);b.box(e*(L/2-.13)-.13,e*(L/2-.13)+.13,2.3,top,z0+.3,-D/2,tone);for(double y=.95;y<2.3;y+=.13)b.rod({e*(L/2-.13),y,z0+.3},{e*(L/2-.13),y,-D/2},.018,Timber);for(double z=z0+.4;z<-D/2;z+=.13)b.rod({e*(L/2-.13),.9,z},{e*(L/2-.13),2.3,z},.018,Timber);}      // the ends are screens: air, no sun
        b.box(-L/2,L/2,foot,.0,z0,-D/2,Slab);b.box(-L/2,L/2,top-.12,top+.03,z0,-D/2+.1,tone);for(double x=-L/2+.4;x<L/2;x+=.55)b.rod({x,top-.19,z0-.32},{x,top-.19,-D/2},.05,Bark);b.box(-L/2,L/2,top,top+.55,z0,z0+.2,tone);
        const double sx=doorX>0?-1:1;const int m=int((top+.0)/.19);for(int i=0;i<m;++i)b.box(std::min(sx*(L/2+.05),sx*(L/2+.95)),std::max(sx*(L/2+.05),sx*(L/2+.95)),i?.19*i-.25:foot,.19*(i+1),-D/2+.2+(m-i)*.27-2.4,-D/2+.2+(m-i+1)*.27-2.4,tone);      // up to the terrace along the end wall
        const double y=H;for(int a:{-1,1})for(int k:{-1,1})b.rod({a*L*.30,y,k*D*.27},{a*L*.30,y+2.25+.2*k,k*D*.27},.045,Timber);{Solid& g=b.put(Box,{0,y+2.27,0},{L*.32,.008,D*.31},d.odds(.5)?Wool:Saffron);const P v=P{0,1,-.4/(D*.54)}.unit();g.v=b.turn(v);g.w=b.turn(P{0,.4/(D*.54),1}.unit());}b.box(-L*.2,L*.12,y,y+.36,D*.05,D*.05+.8,Timber);b.box(-L*.2,L*.12,y+.36,y+.46,D*.05,D*.05+.8,Indigo);
        for(int i=0;i<4;++i){const double r=d.of(.12,.2),x=-L/2+.6+i*.45;b.put(Oval,{x,y+r,-D/2+.55},{r,r*1.1,r},Clay);}for(int i=0;i<2;++i)b.drum(L*.33,D*.30-i*.7,y,y+.8,.3,.3,Clay);b.box(-L/2+.4,-L/2+2.0,.0,.42,-D/2-.5,-D/2,tone);
    }
    // ---- where the wall meets the ground: a heaped foot, the line the eaves drip into, a worn threshold
    void footing(const Life& l){
        const double L=l.L,D=l.D;const auto g=[&](double x,double z){const double u=std::clamp(x/L+.5,0.,1.),v=std::clamp(z/D+.5,0.,1.);return (l.ground[0]*(1-u)+l.ground[1]*u)*(1-v)+(l.ground[2]*(1-u)+l.ground[3]*u)*v;};
        for(int k=0;k<4;++k){const double W=k%2?D:L,F=(k%2?L:D)/2;for(double t=-W/2;t<W/2;t+=d.of(.35,.8)){const P p=Site::turn({t,0,-F-.05},k*M_PI/2);const double r=d.of(.35,.85);b.put(Oval,{p.x,g(p.x,p.z)-.05,p.z},{k%2?.30+r*.25:r,d.of(.09,.24),k%2?r:.30+r*.25},Earth,d.of(-.1,.1));}
            if(k%2==0&&l.rain>150)for(double t=-W/2;t<W/2;t+=d.of(.07,.16)){const P p=Site::turn({t,0,-F-.42+d.of(-.09,.09)},k*M_PI/2);const double r=d.of(.03,.07);b.put(Oval,{p.x,g(p.x,p.z)+.015,p.z},{r,r*.6,r*.8},Quarry,d.of(0,3));}}
    }
    // ---- a bathhouse: one hot room, half in the ground, a wide chimney, a tub and a bench outside
    void bath(const Life& l){
        const Built q=decide(l);const double foot=std::min({l.ground[0],l.ground[1],l.ground[2],l.ground[3]})-.45,H=1.95;std::array<std::vector<Hole>,4> h;h[0].push_back({-.7,.02,.8,1.7,1});h[1].push_back({0,1.15,.32,.32,0});const WallKind lo=q.wall==Mud?Rubble:q.wall;body(l.L,l.D,H,foot,.6,lo,q.wall,q.wall==Mud?.5:99,q.roof,q.pitch,.35,0,false,h);chimney(l.L*.22,H,H+l.D/2*q.pitch+.95);
        b.ring(1.35,-l.D/2-1.1,foot,.62,.62,.62,.06,Timber);b.drum(1.35,-l.D/2-1.1,foot,.50,.55,.55,Dark);for(double y:{.12,.48})b.ring(1.35,-l.D/2-1.1,y,y+.05,.64,.64,.03,Dark);b.box(-2.1,-1.3,.30,.37,-l.D/2-.5,-l.D/2-.1,Timber);for(double x:{-2.,-1.4})b.box(x-.06,x+.06,foot,.3,-l.D/2-.45,-l.D/2-.15,Quarry);
    }
    // ---- work of the shore
    void boat(P at,double len,double spin,bool over){                // clinker hull; over: laid up keel upwards on two logs
        const P a0=b.at;const double y0=b.yaw;b.at=a0+b.turn(at);b.yaw=y0+spin;const double X=len/2,Z=len*.17,h=len*.125;const int n=6;
        for(int i=0;i<n;++i){const double t=double(i)/n,u=double(i+1)/n,f=std::sqrt(1-t*t*.86),g=std::sqrt(1-u*u*.86);const double lap=.018;const Sec p{0,0,X*(1-.13*t),Z*f+lap,Z*f*.93},q{0,0,X*(1-.13*u),Z*g+lap*.4,Z*g*.93};if(over)b.loft(.42+h*2*t,.42+h*2*u,p,q,i==1?Indigo:Timber);else b.loft(h*2*(1-u),h*2*(1-t),q,p,i==1?Indigo:Timber);}
        if(over){b.box(-X*.86,X*.86,.42+2*h-.02,.42+2*h+.09,-.035,.035,Timber);for(int s:{-1,1})b.rod({s*X*.5,.30,-Z*1.25},{s*X*.5,.30,Z*1.25},.11,Bark);for(int s:{-1,1})for(int k:{-1,1})b.box(s*X*.5-.22,s*X*.5+.22,-.5,.2,k*Z*1.05-.2,k*Z*1.05+.2,Quarry);}
        else{b.box(-X*.70,X*.70,2*h-.004,2*h+.002,-Z*.72,Z*.72,Dark);for(double x:{-.4,0.,.4})b.box(x*X-.12,x*X+.12,2*h-.01,2*h+.03,-Z*.9,Z*.9,Timber);b.box(-X*.8,X*.8,-.09,.05,-.035,.035,Timber);}b.at=a0;b.yaw=y0;
    }
    void shed(const Life& l){                                        // boats under a roof: L from the water inwards, the gable to the sea (-x) stands open
        const Built q=decide(l);const double foot=std::min({l.ground[0],l.ground[1],l.ground[2],l.ground[3]})-.45,H=2.7;std::array<std::vector<Hole>,4> g;const RoofKind r=q.roof==FlatRoof||q.roof==Loam?Boards:q.roof;
        body(l.L,l.D,H,.25,.1,Planks,Planks,99,r,.70,q.over,0,q.roped,g,1);
        for(int s:{-1,1})for(int i=0;i<=4;++i){const double x=-l.L/2+.14+i*(l.L-.28)/4;b.box(x-.28,x+.28,foot,.20,s*(l.D/2-.12)-.26,s*(l.D/2-.12)+.26,Quarry);b.rod({x,.18,s*(l.D/2-.16)},{x,H,s*(l.D/2-.16)},.11,Bark);if(i<4&&s>0)b.rod({x,H-.08,-l.D/2},{x,H-.08,l.D/2},.09,Bark);}
        b.rod({-l.L/2-.05,H-.05,-l.D/2-.1},{-l.L/2-.05,H-.05,l.D/2+.1},.12,Bark);{const double n=std::floor(l.D/.21);for(int i=0;i<int(n);++i){const double z=-l.D/2+(i+.5)*l.D/n,h=(l.D/2-std::abs(z))*.70;if(h>.15)b.box(-l.L/2-.02,-l.L/2+.02,H,H+h,z-l.D/n/2+.003,z+l.D/n/2-.003,Timber);}}
        for(int i=0;i<5;++i)b.rod({-l.L/2+.6+i*.05,1.9+.09*i,l.D/2-.3},{l.L/2-3,1.95+.09*i,l.D/2-.3},.03,Timber);
    }
    void racks(const Life& l){                                       // L along the racks. Cold: split fish hang two by two in the wind until spring. Warm: only nets
        if(fish<0){Build p;for(int i=0;i<9;++i)for(int s:{-1,1}){const double x=.055+.11*i,h=d.of(.24,.36);p.put(Oval,{x,-.05-h,s*.055},{.030,h,.062},d.odds(.6)?Bone:Wool,d.of(-.4,.4));p.rod({x,-.09,s*.05},{x,.05,0},.006,Wool);}fish=kit.lib.f.add(p.take());
            for(int i=0;i<=16;++i)p.tube({i*.125,0,0},{i*.125+.02,-.9,.05},{i*.125,-1.8,0},.0035,Olive);for(int j=0;j<=14;++j)p.tube({0,-.128*j,0},{1,-.128*j-.05,.04},{2,-.128*j,0},.0035,Olive);for(int i=0;i<9;++i)p.put(Oval,{.1+.22*i,0,.02},{.05,.03,.03},Bark);net=kit.lib.f.add(p.take());}
        const int rows=std::max(1,int(l.D/2.4));const double H=3.;for(int r=0;r<rows;++r){const double z=-l.D/2+(r+.5)*l.D/rows;const int n=std::max(1,int(l.L/3));const double s=l.L/n;for(int i=0;i<=n;++i){const double x=-l.L/2+i*s;for(int e:{-1,1})b.rod({x+d.of(-.06,.06),l.ground[0]-.5,z+e*.95},{x,H+.25,z-e*.12},.055,Bark);b.rod({x,1.55,z-.55},{x,1.55,z+.55},.045,Bark);}
            for(double y:{H,1.62})for(int e:{-1,1}){const double o=y>2?.02:.50;if(y>2&&e>0)continue;b.rod({-l.L/2-.3,y,z+e*o},{l.L/2+.3,y+d.of(-.05,.05),z+e*o},.04,Bark);for(double x=-l.L/2+.2;x<l.L/2-1;x+=1)if(l.mean<4&&d.odds(.80))b.place(fish,{x,y-.03,z+e*o},0,1,1,1,unsigned(d.next()));else if(y>2&&x<l.L/2-2.1&&d.odds(.5)){b.place(net,{x,y,z+e*o});x+=1;}}}
    }
    Part make(const Life& l){if(l.kind<.5)home(l);else if(l.kind<1.5)shed(l);else if(l.kind<2.5)racks(l);else{boat({0,l.ground[0],0},l.L,0,true);}return b.take();}
};
inline std::vector<Life> lives(const char* file){
    std::ifstream f(file);if(!f){std::fprintf(stderr,"styles: cannot open %s\n",file);std::exit(9);}std::vector<Life> r;std::string line;
    while(std::getline(f,line)){if(line.empty()||line[0]=='#')continue;std::istringstream s(line);Life l;double st=1,sd=1;for(double* p:{&l.mean,&l.snow,&l.wind,&l.windFrom,&l.rain,&l.timber,&l.stone,&l.turf,&l.clay,&l.boats,&l.age,&l.people,&l.L,&l.D,&st,l.ground,l.ground+1,l.ground+2,l.ground+3,&l.kind,&sd})if(!(s>>*p)){std::fprintf(stderr,"styles: short line in %s: %s\n",file,line.c_str());std::exit(9);}l.storeys=int(st);l.seed=unsigned(sd);r.push_back(l);}
    return r;
}
}
