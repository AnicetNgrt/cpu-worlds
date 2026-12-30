#pragma once
// Large bodies on supports, from rules and a seed. Local frame: x right, y up, z away from the viewer. Metres.
// Every body names where it meets the ground; nothing hangs without a load path.
#include "sure.hpp"
#include "solid.hpp"
#include <cstdint>
namespace civ {
enum Mat {Lime,Sand,Dark,Rust,White,Leaf,Coat,Hull,Pane,Rock,Bark,Pave,Skin,Copper,Ashlar,Ceramic,Timber,Cloth,Bronze,Plaster,Lamp,Shopfront,Workpane,Granite,Ochre,Rose,Pale,Sage,Brick,Concrete,
    Earth,Clay,Bone,Tuff,Plate,Slab,SkinB,SkinC,Wool,Indigo,Saffron,Olive,Hair,Cast,Sinter,
    Sheet,SheetOchre,SheetSlate,SheetRed,SheetBare,
    Quarry,WallLow,WallUp,
    RoofTile=53,RoofSlate,LavaStone,AshBrick,Slag,YoungLava,CastBasalt,PaleSinter,Envelope,BlueLime};      // WallLow, WallUp: ground floor and later storeys of a house, never seen as such: the dress of the house (steps.hpp, wallSets) turns them into a real material. Quarry: single blocks of the rock nearby, every block a solid of its own
    //      // cladding: every sheet a part of its own; the house's dress (20..24) says which family of colour      // kit 2: cast or printed earth in four tones, patched hull plate, street slabs; people
struct Dice {
    uint64_t s;
    explicit Dice(uint64_t k):s(k*0x9e3779b97f4a7c15ull+77){for(int i=0;i<4;++i)next();}
    uint64_t next(){s^=s<<13;s^=s>>7;s^=s<<17;return s*0x2545f4914f6cdd1dull;}
    double of(double a,double b){return a+(b-a)*double(next()>>11)/9007199254740992.;}
    bool odds(double p){return of(0,1)<p;}
};
struct Sec {double x,z,hx,hz,cut=0;};
struct Kit {
    std::vector<Solid> all;P at;double yaw=0;
    P turn(P p)const{const double c=sure::cos(yaw),s=sure::sin(yaw);return {p.x*c+p.z*s,p.y,p.z*c-p.x*s};}
    Solid& put(int kind,P c,P h,int mat,double spin=0){
        Solid q;q.kind=kind;q.mat=mat;q.c=at+turn(c);const double a=spin;
        q.u=turn({sure::cos(a),0,-sure::sin(a)});q.v={0,1,0};q.w=turn({sure::sin(a),0,sure::cos(a)});q.h=h;all.push_back(q);return all.back();
    }
    void span(int kind,double x0,double x1,double y0,double y1,double z0,double z1,int m){put(kind,{(x0+x1)/2,(y0+y1)/2,(z0+z1)/2},{(x1-x0)/2,(y1-y0)/2,(z1-z0)/2},m);}
    void box(double x0,double x1,double y0,double y1,double z0,double z1,int m){if(x1>x0&&y1>y0&&z1>z0)span(Box,x0,x1,y0,y1,z0,z1,m);}
    void drum(double x,double z,double y0,double y1,double rx,double rz,int m){put(Cylinder,{x,(y0+y1)/2,z},{rx,(y1-y0)/2,rz},m);}
    void loft(double y0,double y1,Sec a,Sec b,int m,double spin=0){                            // horizontal sections, may lean
        const double cx=(a.x+b.x)/2,cz=(a.z+b.z)/2,sx=(b.x-a.x)/2,sz=(b.z-a.z)/2;
        // With a spin the lean has to be given in the turned frame.
        const double c=sure::cos(spin),s=sure::sin(spin),lx=sx*c-sz*s,lz=sx*s+sz*c,M=std::max(std::max(a.hx,b.hx)+std::abs(lx),std::max(a.hz,b.hz)+std::abs(lz));
        Solid& q=put(Loft,{cx,(y0+y1)/2,cz},{M,(y1-y0)/2,M},m,spin);
        const double v[8]={(a.hx+b.hx)/2/M,(a.hz+b.hz)/2/M,(b.hx-a.hx)/2/M,(b.hz-a.hz)/2/M,lx/M,lz/M,(a.cut+b.cut)/2/M,(b.cut-a.cut)/2/M};std::copy(v,v+8,q.s);
    }
    void rod(P a,P b,double r,int m){                                                           // round bar between two points
        const P d=b-a;Solid& q=put(Cylinder,(a+b)*.5,{r,d.size()/2,r},m);q.v=turn(d.unit());q.u=q.v.cross(std::abs(q.v.y)<.9?P{0,1,0}:P{1,0,0}).unit();q.w=q.u.cross(q.v);
    }
    // Bent bar: from a to c, drawn towards b (a cable hanging s metres deep has b at 2 s below the middle).
    void tube(P a,P b,P c,double r,int m){
        const P e=c-a;const P x=e.unit();P y=(b-a)-x*(b-a).dot(x);if(y.size()<1e-6*e.size()||e.size()<1e-9){rod(a,c,r,m);return;}y=y.unit();const P mid=(a+c)*.5;const auto X=[&](P p){return (p-mid).dot(x);};const auto Y=[&](P p){return (p-mid).dot(y);};
        const double xs[3]={X(a),X(b),X(c)},ys[3]={Y(a),Y(b),Y(c)};double lo[2]={1e30,1e30},hi[2]={-1e30,-1e30};for(int i=0;i<=32;++i){const double t=i/32.,w=1-t,u=w*w*xs[0]+2*w*t*xs[1]+t*t*xs[2],v=w*w*ys[0]+2*w*t*ys[1]+t*t*ys[2];lo[0]=std::min(lo[0],u);hi[0]=std::max(hi[0],u);lo[1]=std::min(lo[1],v);hi[1]=std::max(hi[1],v);}
        const double more=r*1.02+.001*(hi[0]-lo[0]+hi[1]-lo[1]);const double cx=(lo[0]+hi[0])/2,cy=(lo[1]+hi[1])/2;Solid& q=put(Tube,mid+x*cx+y*cy,{(hi[0]-lo[0])/2+more,(hi[1]-lo[1])/2+more,r*1.02},m);q.u=turn(x);q.v=turn(y);q.w=q.u.cross(q.v);const double k[8]={xs[0]-cx,ys[0]-cy,xs[1]-cx,ys[1]-cy,xs[2]-cx,ys[2]-cy,r,0};std::copy(k,k+8,q.s);
    }
    // A pipe through several points, with bends of radius `bend` instead of corners.
    void pipe(const std::vector<P>& p,double r,int m,double bend){
        P from=p[0];for(size_t i=1;i<p.size();++i){if(i+1==p.size()){rod(from,p[i],r,m);break;}const P in=(p[i]-p[i-1]),out=(p[i+1]-p[i]);const double k=std::min({bend,in.size()*.45,out.size()*.45});const P a=p[i]-in.unit()*k,c=p[i]+out.unit()*k;rod(from,a,r,m);tube(a,p[i],c,r,m);from=c;}
    }
    enum Form {Round,Pointed,Rise};
    // A block from springing line y0 to y1 with an opening of half width r and height `rise`, through z.
    void arch(double x,double z,double y0,double y1,double half,double deep,double r,double rise,Form f,int m,double spin=0,double steep=.6){
        Solid& q=put(Arch,{x,(y0+y1)/2,z},{half,(y1-y0)/2,deep},m,spin);const double hy=(y1-y0)/2;q.s[1]=-1;
        if(f==Round){q.s[2]=r/half;q.s[3]=rise/hy;}
        else if(f==Rise){q.s[2]=r/half;q.s[3]=rise/hy;q.s[5]=1;}
        else{const double s=r*steep,R=r+s;q.s[2]=R/half;q.s[4]=s/half;q.s[3]=rise/std::sqrt(1-s*s/(R*R))/hy;}
    }
    void groin(double x,double z,double y0,double y1,double hx,double hz,double rx,double riseX,double rz,double riseZ,int m,double spin=0){
        Solid& q=put(Groin,{x,(y0+y1)/2,z},{hx,(y1-y0)/2,hz},m,spin);const double hy=(y1-y0)/2;
        const double v[8]={0,-1,rx/hx,riseX/hy,0,-1,rz/hz,riseZ/hy};std::copy(v,v+8,q.s);
    }
    // Thin below, opening out to a square (fills its bay) or a circle. Leaning is allowed.
    void flare(double x,double z,double y0,double y1,double foot,double hx,double hz,bool square,int m,double spin=0){
        Solid& q=put(Flare,{x,(y0+y1)/2,z},{hx,(y1-y0)/2,hz},m,spin);
        const double r=foot/std::max(hx,hz),g=((square?2.:1.)-r*r)/4;const double v[8]={1,1,2*g,-g,0,0,r*r+g,0};std::copy(v,v+8,q.s);
    }
    // Upright ring: plan radius R outside, r inside, from y0 to y1.
    void ring(double x,double z,double y0,double y1,double rx,double rz,double wide,int m,double ox=0,double oz=0){
        Solid& q=put(Arch,{x,(y0+y1)/2,z},{rx,rz,(y1-y0)/2},m);const P u=q.u,w=q.w;q.u=u;q.v=w;q.w=P{0,1,0};
        const double v[8]={ox/rx,oz/rz,(rx-wide)/rx,(rz-wide)/rz,0,0,1,1};std::copy(v,v+8,q.s);
    }
    void dome(double x,double z,double y0,double y1,double r,double rise,double thick,int m){   // y1 below the crown leaves a round eye
        Solid& q=put(Shell,{x,(y0+y1)/2,z},{r,(y1-y0)/2,r},m);const double hy=(y1-y0)/2;
        const double v[8]={-1,(r-thick)/r,(rise-thick)/hy,(r-thick)/r,-1,1,rise/hy,1};std::copy(v,v+8,q.s);
    }
    void tree(double x,double y,double z,double tall,Dice& d){
        rod({x,y-1,z},{x+d.of(-.06,.06)*tall,y+.6*tall,z+d.of(-.06,.06)*tall},.03*tall,Bark);
        for(int i=0;i<5;++i){const double r=tall*d.of(.16,.27);{const P q0_{x+d.of(-.24,.24)*tall,y+d.of(.55,.92)*tall,z+d.of(-.24,.24)*tall};const P q1_{r,r*d.of(.6,.85),r*d.of(.8,1.1)};put(Oval,q0_,q1_,Leaf,d.of(0,3));}}
    }
    void grove(double x0,double x1,double y,double z0,double z1,int n,Dice& d,double tall=14){   // groups with gaps
        double cx=d.of(x0,x1),cz=d.of(z0,z1);
        for(int i=0;i<n;++i){
            if(d.odds(.22)){cx=d.of(x0,x1);cz=d.of(z0,z1);}
            const double x=cx+d.of(-1.4,1.4)*tall,z=cz+d.of(-1.4,1.4)*tall;if(x>x0&&x<x1&&z>z0&&z<z1)tree(x,y,z,tall*d.of(.5,1.25),d);
        }
    }
    // One person, 1.55 to 1.9 m; build, pose and clothes from its place. After civ/elevator/people.hpp.
    static inline bool people=true;      // stand-in figures, for sketches only
    void person(double x,double y,double z,int coat=Coat){if(!people)return;
        unsigned h=unsigned(int(x*977))*0x9e3779b1u^unsigned(int(z*991))*0x85ebca6bu^unsigned(coat*7919+int(all.size())*131);const auto r=[&](double a,double b){h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;return a+(b-a)*h/4294967296.;};
        const P was=at;const double yaw0=yaw;at=at+turn({x,y,z});yaw+=r(-1.6,1.6);const int kind=int(r(0,5.99)),cloth=coat==Hull?Wool:coat==Dark?Indigo:coat==Coat?(r(0,1)<.5?Saffron:Clay):r(0,1)<.5?Olive:Wool,legs=r(0,1)<.6?Dark:Indigo,skin=r(0,1)<.34?Skin:r(0,1)<.5?SkinB:SkinC,hair=r(0,1)<.2?Wool:Hair;const double t=r(.93,1.05),go=r(.02,.26),sw=r(-.2,.28);
        for(int e:{-1,1}){const P hip{.095*e,.92*t,0},knee{.10*e,.50*t,-.5*go*e-.04},foot{.10*e,.07,go*e*.9};rod(hip,knee,.078,legs);rod(knee,foot,.056,legs);put(Oval,foot+P{0,-.02,-.05},{.05,.05,.13},Dark);
            const P sh{.20*e,1.42*t,0},el{.27*e,1.14*t,sw*e*.6+.03},hand{.24*e,.93*t,sw*e-.10};rod(sh,el,.052,cloth);rod(el,hand,.040,kind%2?cloth:skin);put(Oval,hand,{.04,.055,.045},skin);put(Oval,sh,{.075,.07,.075},cloth);}
        loft(.90*t,1.14*t,{0,0,.165,.115,.04},{0,0,.15,.10,.04},kind%2?cloth:legs);loft(1.14*t,1.47*t,{0,0,.15,.10,.04},{0,.01,.20,.10,.05},cloth);if(kind==1||kind==4)loft(.3*t,1.0*t,{0,0,.25,.19,.06},{0,0,.165,.12,.05},cloth);if(kind==2)box(-.15,.15,1.06*t,1.45*t,.10,.27,Dark);
        rod({0,1.45*t,0},{0,1.56*t,0},.05,skin);put(Oval,{0,1.655*t,-.005},{.075,.115,.095},skin);put(Oval,{0,1.69*t,.025},{.083,.10,.095},hair);if(kind==4)put(Oval,{0,1.63*t,.04},{.10,.16,.11},cloth);if(kind==5)drum(0,0,1.73*t,1.76*t,.24,.24,Timber);
        at=was;yaw=yaw0;
    }
    void shuttle(P c,double spin){                                                              // 20 m, the ships' own shape
        const P old=at;const double was=yaw;const P from=at+turn(c);at=from;yaw=was+spin;
        auto part=[&](double z0,double z1,Sec a,Sec b,int m){
            const double M=std::max({a.hx,b.hx,a.hz,b.hz})+std::max(std::abs(a.x-b.x),std::abs(a.z-b.z))/2;
            Solid& q=put(Loft,{(z0+z1)/2,(a.z+b.z)/2,(a.x+b.x)/2},{M,(z1-z0)/2,M},m);q.v=turn({1,0,0});q.u=turn({0,0,1});q.w={0,1,0};
            const double v[8]={(a.hx+b.hx)/2/M,(a.hz+b.hz)/2/M,(b.hx-a.hx)/2/M,(b.hz-a.hz)/2/M,(b.x-a.x)/2/M,(b.z-a.z)/2/M,(a.cut+b.cut)/2/M,(b.cut-a.cut)/2/M};std::copy(v,v+8,q.s);
        };
        part(-9.6,2.6,{0,0,1.7,1.25,.35},{0,.1,2.05,1.45,.35},Hull);part(2.6,10,{0,.1,2.05,1.45,.35},{0,-.5,.85,.6,.45},Hull);
        part(3.6,7.4,{0,1.1,1.3,.55,.3},{0,.5,.9,.4,.3},Pane);part(-7,1,{0,-.6,3.4,.35,.1},{0,-.6,2.4,.3,.1},Coat);
        for(int s:{-1,1})rod({-10.4,0,2.6*s},{-6,0,2.6*s},1.1,Dark);
        for(int s:{-1,1})for(int e:{-6,4})rod({double(e),-2.6,1.6*s},{double(e),-.8,1.2*s},.16,Dark);
        at=old;yaw=was;
    }
    // One closed mass: a core and a skin of blocks from an uneven split. Some blocks are deep niches open on
    // all sides. quiet: share of cuts that stop early, so large still areas remain.
    void mass(P lo,P hi,double relief,double least,double quiet,double niche,int m,Dice& d){
        box(lo.x+relief,hi.x-relief,lo.y,hi.y-.3*relief,lo.z+relief,hi.z-relief,m);skin(lo,hi,relief,least,quiet,niche,m,d,0);
    }
    // Slender stem that opens in two steps, so its outline curves; square fills the bay.
    void stem(double x,double z,double y0,double y1,double foot,double hx,double hz,bool square,int m){
        const double k=y0+(y1-y0)*.62,w=.36*std::min(hx,hz);drum(x,z,deep_,y0+.5,foot,foot,m);flare(x,z,y0,k,foot,w,w,false,m);flare(x,z,k-1,y1,w*.97,hx,hz,square,m);
    }
    // A house of unequal volumes: open vaults at its foot, setbacks to one side at a time, green on what stays free.
    void house(double x0,double x1,double z0,double z1,double y,double tall,int m,Dice& d){
        const double cell=d.of(24,42),foot=std::min(tall*.35,d.of(26,48));const int nx=std::max(1,int((x1-x0)/cell)),nz=std::max(1,int((z1-z0)/cell));
        const double hx=(x1-x0)/nx/2,hz=(z1-z0)/nz/2,px=hx*.2,pz=hz*.2,line=y+foot*.45;
        for(int i=0;i<nx;++i)for(int j=0;j<nz;++j){
            const double cx=x0+hx*(2*i+1),cz=z0+hz*(2*j+1);groin(cx,cz,line,y+foot,hx,hz,hx-px,foot*.46,hz-pz,foot*.46,m);
            for(int a:{-1,1})for(int b:{-1,1})box(cx+a*(hx-px/2)-px/2,cx+a*(hx-px/2)+px/2,y,line,cz+b*(hz-pz/2)-pz/2,cz+b*(hz-pz/2)+pz/2,m);
        }
        y+=foot;tall-=foot;const int parts=tall<60?1:tall<150?2:d.odds(.5)?3:4;double X0=x0,X1=x1,Z0=z0,Z1=z1;
        for(int i=0;i<parts;++i){
            const double h=tall*(parts==1?1:d.of(.7,1.3)/parts);
            if(i==parts-1&&d.odds(.45)){                                                        // open barrel hall on top
                const double r=(X1-X0)/2;Solid& q=put(Arch,{(X0+X1)/2,y+r*.5,(Z0+Z1)/2},{r,r*.5,(Z1-Z0)/2},m);const double v[8]={0,-1,(r-6)/r,(r-6)/(r*.5),0,-1,1,2};std::copy(v,v+8,q.s);
                box(X0+7,X1-7,y,y+r*.45,Z0+(Z1-Z0)*.3,Z1-4,m);return;
            }
            mass({X0,y,Z0},{X1,y+h,Z1},6,d.of(20,34),.45,.3,m,d);y+=h;
            const double sx=(X1-X0)*d.of(.12,.42),sz=(Z1-Z0)*d.of(.1,.4),a=X0,b=X1,c=Z0;
            if(d.odds(.5))X0+=sx;else X1-=sx;if(d.odds(.65))Z0+=sz;else Z1-=sz;
            if(i+1<parts){if(X0>a)grove(a+4,X0-3,y-2,c+4,Z1-3,4,d,10);else grove(X1+3,b-4,y-2,c+4,Z1-3,4,d,10);if(Z0>c)grove(a+4,b-4,y-2,c+4,Z0-3,5,d,10);}
        }
    }
    // Low arched bridges and trees by the water below a body.
    void banks(double river,double wide,double z0,double z1,Dice& d){
        const double left=river-wide-34;
        for(double z=z0+d.of(20,90);z<z1;z+=d.of(120,260)){
            const int n=wide>100?5:3;const double w=(wide+34)/n,h=9+w*.35;for(int i=0;i<n;++i)arch(left+w*(2*i+1),z,-1,h,w,6,w-3,h-3.5,Round,Pave);
            for(int i=0;i<n+1;++i)box(left+2*w*i-3,left+2*w*i+3,deep_,0,z-6.5,z+6.5,Pave);
        }
        grove(river-wide-190,river-wide-45,5,z0,z1,45,d,17);grove(river+wide+45,river+wide+190,5,z0,z1,45,d,17);
    }
private:
    static constexpr double deep_=-70;
    void skin(P lo,P hi,double relief,double least,double quiet,double niche,int m,Dice& d,int level){
        const double s[3]={hi.x-lo.x,hi.y-lo.y,hi.z-lo.z};int k=0;double top=0;
        for(int i=0;i<3;++i){const double v=s[i]*(i==1?1.25:1)*d.of(.7,1.3);if(v>top){top=v;k=i;}}
        if(s[k]<2*least||(level>2&&d.odds(quiet))){
            const double in=relief*(d.odds(.35)?0:d.of(.1,.75));const double x0=lo.x+in*d.of(.2,1),x1=hi.x-in*d.of(.2,1),z0=lo.z+in*d.of(.2,1),z1=hi.z-in*d.of(.2,1);
            if(x1<=x0||z1<=z0)return;
            const double hx=(x1-x0)/2,hz=(z1-z0)/2,tall=hi.y-lo.y;
            if(d.odds(niche)&&tall>24){
                // A plinth, piers and the arch above them: the void starts at its springing line.
                const double foot=lo.y+tall*.08,line=lo.y+tall*d.of(.3,.55),px=hx*d.of(.12,.3),pz=hz*d.of(.12,.3);
                box(x0,x1,lo.y,foot,z0,z1,m);for(int a:{0,1})for(int b:{0,1})box(a?x1-px:x0,a?x1:x0+px,foot,line,b?z1-pz:z0,b?z1:z0+pz,m);
                const double rise=(hi.y-line)*d.of(.55,.88);groin((x0+x1)/2,(z0+z1)/2,line,hi.y,hx,hz,hx-px,rise,hz-pz,rise,m);
            }else box(x0,x1,lo.y,hi.y-(d.odds(.3)?relief*d.of(0,.6):0),z0,z1,m);
            return;
        }
        const double f=d.of(.3,.7);P a=hi,b=lo;(k==0?a.x:k==1?a.y:a.z)=(k==0?b.x:k==1?b.y:b.z)=(k==0?lo.x:k==1?lo.y:lo.z)+f*s[k];
        skin(lo,a,relief,least,quiet,niche,m,d,level+1);skin(b,hi,relief,least,quiet,niche,m,d,level+1);
    }
};
constexpr double deep=-70;                                  // foundations go this far down, the ground hides the rest
struct Setting {const char* name;int land;double river,wide;P eye,aim;double fov;};  // land 0 plain, 1 gorge along z, 2 gorge across x; river: middle at z=0
constexpr int bodyCount=12;
inline Setting body(Kit& k,int n,uint64_t seed){
    Dice d(seed*131+n);
    switch(n){
    case 0:{ // Monolith builders: a wall of four unequal great arches, the river through the widest
        const double r[4]={95,190,60,125},line[4]={90,70,60,110},rise[4]={210,330,130,240};double x=-640;const double top[4]={470,620,360,520},D=170;
        for(int i=0;i<4;++i){
            const double pier=60+20*(i%2),half=r[i]+pier,c=x+half;
            for(int s:{-1,1})k.loft(deep,line[i],{c+s*(r[i]+pier/2+3),0,pier/2+9,D+26,6},{c+s*(r[i]+pier/2),0,pier/2,D,6},Sand);
            k.arch(c,0,line[i],line[i]+rise[i]+45,half,D,r[i],rise[i],Kit::Rise,Sand);
            const double y=line[i]+rise[i]+45;k.mass({c-half,y,-D},{c+half,top[i],D},26,70,.5,.16,Sand,d);
            const double s=half*d.of(.35,.6),o=(half-s)*d.of(-1,1);k.mass({c+o-s,top[i]-8,-D*.7},{c+o+s,top[i]+d.of(70,190),D*.5},20,55,.5,.2,Sand,d);
            x+=2*half;
        }
        for(int i=0;i<5;++i)k.loft(deep,260+30*i%80,{-590+300.*i,-D-95,14,26,4},{-590+300.*i,-D+8,12,10,4},Sand);
        k.banks(-60,105,-420,300,d);return {"four arches",0,-60,105,{300,22,-1180},{-10,300,0},66};}
    case 1:{ // City on pilotis: uneven bays of flared pillars, streets and water below, blocks above
        double x[8],z[6];x[0]=-560;z[0]=-330;for(int i=1;i<8;++i)x[i]=x[i-1]+d.of(100,220);for(int i=1;i<6;++i)z[i]=z[i-1]+d.of(95,185);
        for(int i=0;i<7;++i)for(int j=0;j<5;++j){
            const double hx=(x[i+1]-x[i])/2,hz=(z[j+1]-z[j])/2;k.stem(x[i]+hx,z[j]+hz,-5,185,7+.07*hx,hx,hz,true,Lime);
        }
        k.box(x[0]-6,x[7]+6,185,197,z[0]-6,z[5]+6,Lime);
        for(int i=0;i<7;++i)for(int j=0;j<5;++j){
            if(d.odds(.24)){k.grove(x[i]+12,x[i+1]-12,197,z[j]+12,z[j+1]-12,16,d,16);continue;}
            const double g=d.of(9,22),tall=60+[&]{const auto q0_=d.of(0,1);return q0_*d.of(0,1);}()*430*(1-.12*std::abs(i-3.4));k.house(x[i]+g,x[i+1]-g,z[j]+g,z[j+1]-g,197,tall,d.odds(.25)?White:d.odds(.15)?Copper:Lime,d);
        }
        k.banks(-60,70,-380,330,d);return {"city on pilotis",0,-60,70,{-430,34,-930},{-20,250,0},68};}
    case 2:{ // From wall to wall: one rib of 1.5 km over the gorge, everything stands on it
        const double L=760,H=560;
        for(double z:{-95.,0.,95.})for(int i=0;i<40;++i){                                    // the rib in 40 lofts, thicker at the feet
            auto pt=[&](int j){const double u=-1+j/20.;return P{L*u,H*(1-u*u),z};};const P a=pt(i),b=pt(i+1),dir=(b-a).unit();const double t=24+26*sure::pow(std::abs(-1+(i+.5)/20.),2.);
            Solid& q=k.put(Box,(a+b)*.5,{(b-a).size()/2+3,t,z==0?26.:20.},Dark);q.u=k.turn(dir);q.v=k.turn(P{0,0,1}.cross(dir));q.w=k.turn({0,0,1});
        }
        for(int s:{-1,1})k.loft(-120,60,{s*(L+30),0,110,170,20},{s*(L-5),0,70,135,20},Dark);
        double x=-L-120;
        while(x<L+110){
            const double w=d.of(55,130),c=x+w/2,u=c/L,foot=std::max(-40.,H*(1-u*u)),deck=600;
            if(deck-foot>50)for(int s:{-1,1})k.loft(foot-20,deck,{c,s*85.,10,14,3},{c,s*92.,w*.36,32,6},Dark);   // spreading struts
            const double tall=[&]{const auto q0_=40+d.of(0,1)*230*(1-.55*std::abs(u));return q0_+(d.odds(.2)?150:0);}(),g=d.odds(.3)?14:0;
            {const P q0_{x,deck+22,-125+d.of(0,45)};const P q1_{x+w-g,deck+22+tall,125-d.of(0,45)};k.mass(q0_,q1_,12,36,.35,.2,d.odds(.3)?Rust:Dark,d);}x+=w;
        }
        k.box(-L-190,L+190,598,622,-140,140,Dark);
        return {"rib from wall to wall",1,0,120,{-160,230,-1230},{0,430,0},76};}
    case 3:{ // Dam: an arch in plan, buttresses below, gate towers and a street on the crest
        for(int i=0;i<9;++i){
            const double y0=-60+40*i,R=620+4*(8-i),T=74-6.5*i;                                       // thinner towards the crest
            Solid& q=k.put(Arch,{0,y0+20,250},{R,20,R},Lime);q.v=k.turn({0,0,1});q.w={0,1,0};q.h={R,R*.5,20};q.c=k.at+k.turn({0,y0+20,250-R*.55});
            const double v[8]={0,1.1,(R-T)/R,(R-T)/(R*.5),0,1.1,1,2};std::copy(v,v+8,q.s);
        }
        for(int i=-5;i<=5;++i){
            const double a=i*.155,x=620*sure::sin(a),z=250-620*sure::cos(a);const double tall=300-9*i*i+d.of(-20,30);
            k.loft(deep,tall,{x*1.0+0,z-135,13,60,4},{x,z-8,11,14,4},Lime,-a);
            if(i<5){const double b=a+.0775;k.arch(620*sure::sin(b),250-628*sure::cos(b),300,352,47,13,37,34,Kit::Round,Lime,-b);}
            const double h=d.odds(.4)?d.of(110,190):d.of(20,60);k.loft(300,352+h,{x,z,18,24,3},{x,z,13,18,3},i%3?Lime:Copper,-a);
        }
        return {"arch dam",1,0,60,{-260,120,-1130},{0,215,-280},66};}
    case 4:{ // Cable and mast people: two leaning masts, houses hung in the bow of the cables
        const double X=520,T=860;
        for(int s:{-1,1}){
            for(int e:{-1,1})k.loft(deep,T,{s*(X-120.),e*150.,34,30,8},{s*(X+60.),e*16.,12,15,4},White);
            for(double y:{250.,470.,690.}){const double f=(y+70)/(T+70);k.box(s*(X-120+180*f)-14,s*(X-120+180*f)+14,y,y+24,-150+134*f,150-134*f,White);}
            for(int e:{-1,1})for(int j=0;j<3;++j)k.rod({s*(X+60.),T-10-40.*j,e*12.},{s*(X+760.),-40,e*(60.+70*j)},4,Dark);
            k.loft(deep,46,{s*(X+760.),0,70,240,10},{s*(X+745.),0,40,215,10},White);
        }
        auto cable=[&](double x){const double u=x/(X+60);return 330+(T-340)*u*u;};
        for(int e:{-1,1})for(int i=0;i<40;++i){const double a=-1+i/20.,b=a+.05;k.rod({a*(X+60),cable(a*(X+60)),e*(16+80*(1-a*a))},{b*(X+60),cable(b*(X+60)),e*(16+80*(1-b*b))},5,Dark);}
        for(double x=-440;x<430;){
            const double w=d.of(38,95),c=x+w/2,u=c/(X+60),y=cable(c),hang=(40+d.of(20,170))*(1-.35*u*u),z=80*(1-u*u)+14,top=y-d.of(16,60),low=std::max(105.,top-hang);
            for(int e:{-1,1})for(double q:{x+6,x+w-10})k.rod({q,cable(q),e*z},{q,top-2,e*z*.8},1.3,Dark);
            k.mass({x,low,-z},{x+w-4,top,z},7,24,.35,.12,d.odds(.35)?Rust:White,d);
            const double drop=std::max(12.,std::min(low-75,d.of(22,120)));                           // hanging keels of unequal length
            k.loft(low-drop*.4,low+2,{c,0,w*.27,z*.5,3},{c,0,w*.47,z*.93,5},White);k.loft(low-drop,low-drop*.4,{c,0,w*.05,z*.08,1},{c,0,w*.27,z*.5,3},White);x+=w+d.of(0,14);
        }
        return {"hung between masts",0,0,260,{-330,40,-1130},{20,400,0},70};}
    case 5:{ // Ring and disc builders: three rings out of centre on a crown of flared pillars, a lake inside
        const double R=470;for(int i=0;i<26;++i){const double a=i*.24166,w=i%5==2?1.35:1;k.flare(R*.9*sure::cos(a),R*.9*sure::sin(a),-30,118,9*w,62,62,false,White);k.drum(R*.9*sure::cos(a),R*.9*sure::sin(a),deep,-29,10*w,10*w,White);}
        // Each storey ring is an arcade; the next one sits out of centre.
        auto arcade=[&](double ox,double oz,double r,double y0,double y1,int n,double depth,int m,Kit::Form f){
            for(int i=0;i<n;++i){
                const double a=2*M_PI*(i+.5)/n,half=(r+1)*sure::tan(M_PI/n)+.4,h=y1-y0,x=ox+(r-depth)*sure::sin(a),z=oz+(r-depth)*sure::cos(a);
                if(i%11==4){k.put(Box,{x,(y0+y1)/2,z},{half,h/2,depth},m,a);continue;}
                const double pier=half*.2,line=y0+h*.42;k.arch(x,z,line,y1,half,depth,half-pier,h*.48,f,m,a);
                for(int e:{-1,1}){const double u=e*(half-pier/2);k.put(Box,{x+u*sure::cos(a),(y0+line)/2,z-u*sure::sin(a)},{pier/2,(line-y0)/2+.1,depth},m,a);}
            }
        };
        k.ring(0,0,118,150,R+22,R+22,128,White);arcade(0,0,R,150,232,52,34,White,Kit::Round);k.ring(0,0,232,244,R+8,R+8,128,White);
        arcade(26,18,R-60,244,322,34,26,White,Kit::Pointed);k.ring(26,18,322,336,R-48,R-48,96,Copper);
        arcade(58,44,R-118,336,460,20,24,White,Kit::Rise);k.ring(58,44,460,476,R-104,R-104,84,White);k.ring(80,60,476,540,R-150,R-150,30,White);k.ring(80,60,540,548,R-142,R-142,50,Copper);
        for(int i=0;i<90;++i){const double a=d.of(0,6.283),r=R-6-d.of(0,26);if(sure::sin(a*3+1)>-.2)k.tree(r*sure::cos(a),244,r*sure::sin(a),d.of(9,19),d);}
        for(int i=0;i<4;++i){const double a=.9+i*1.7;k.loft(deep,560+60*i,{(R-70)*sure::cos(a),(R-70)*sure::sin(a),26,26,8},{(R-90)*sure::cos(a),(R-90)*sure::sin(a),11,11,3},White,a);}
        return {"rings out of centre",0,60,330,{-330,330,-1050},{20,235,0},64};}
    case 6:{ // Arch and vault builders: a dome with an open eye on eight pointed arches
        const double R=330;
        for(int i=0;i<8;++i){
            const double a=(i+.5)*M_PI/4,x=R*sure::sin(a),z=R*sure::cos(a),g=a+M_PI/8,X=(R+34)*sure::sin(g)*1.05,Z=(R+34)*sure::cos(g)*1.05;
            k.arch(x,z,70,300,140,34,104,190,Kit::Pointed,Sand,a,1.1);
            k.loft(deep,70,{X,Z,52,62,16},{X,Z,40,52,14},Sand,g);
            k.loft(20,430+30*(i%3),{X*1.28,Z*1.28,17,40,5},{X*1.04,Z*1.04,13,22,5},Sand,g);                  // buttress turret
            for(int j=0;j<2;++j){const double u=(j?1.:-1.)*.42;k.dome(x*1.3+u*150*sure::cos(a),z*1.3-u*150*sure::sin(a),118,170,56,52,7,Copper);k.drum(x*1.3+u*150*sure::cos(a),z*1.3-u*150*sure::sin(a),96,118,57,57,Sand);
                for(int c=0;c<6;++c)k.drum(x*1.3+u*150*sure::cos(a)+48*sure::cos(c*1.047),z*1.3-u*150*sure::sin(a)+48*sure::sin(c*1.047),deep,97,6,6,Sand);}
        }
        k.ring(0,0,300,352,R+44,R+44,64,Sand);for(int i=0;i<24;++i){const double a=i*M_PI/12;k.loft(352,410,{(R+22)*sure::sin(a),(R+22)*sure::cos(a),9,16,2},{(R-4)*sure::sin(a),(R-4)*sure::cos(a),9,12,2},Sand,a);}
        k.dome(0,0,352,640,R+10,318,20,Copper);k.ring(0,0,636,668,150,150,26,Sand);
        return {"dome with an open eye",0,250,80,{-190,30,-1130},{0,330,0},66};}
    case 7:{ // A nave: pointed frames that grow and shrink, held by flying buttresses
        for(int i=0;i<15;++i){
            const double z=-440+66*i,s=.62+.42*sure::sin(.35+i*.17)+(i%4==1?.07:0),r=105*s,top=560*s,line=150*s;
            for(int e:{-1,1}){
                k.loft(deep,line,{e*(r+21*s),z,24*s,17,4},{e*(r+15*s),z,15*s,14,4},Lime);
                k.loft(deep,360*s,{e*(r+165*s),z,30*s,12,4},{e*(r+145*s),z,11*s,9,3},Lime);                  // outer pier
                for(int j=0;j<2;++j){const P a{e*(r+146*s),(250+95*j)*s,z},b{e*(r+14*s),(345+110*j)*s,z};const P u=(b-a).unit();Solid& q=k.put(Box,(a+b)*.5,{(b-a).size()/2+4,7*s,7},Lime);q.u=k.turn(u);q.v=k.turn(P{0,0,1}.cross(u));q.w=k.turn({0,0,1});}
            }
            k.arch(0,z,line,top,r+30*s,14,r,330*s,Kit::Pointed,Lime,0,1.6);
            k.loft(top-2,top+90*s,{0,z,(r+30*s)*.62,14,3},{0,z,5,10,2},Lime);
            if(i<14)for(int e:{-1,1})k.mass({e>0?r+4*s:-r-30*s,300*s,z+14},{e>0?r+30*s:-r-4*s,505*s,z+52},5,28,.4,.2,i%3?Lime:Copper,d);
        }
        k.banks(0,58,-560,500,d);return {"nave with flying buttresses",0,0,58,{-420,40,-1010},{0,290,-100},66};}
    case 8:{ // Rock carvers: rooms in the cliff, behind arches of very different size
        double x=-620;const double Z=-20;
        while(x<620){
            const double w=d.odds(.25)?d.of(190,260):d.of(70,130);double y=-40;const double in=d.of(-26,26),cap=430+90*sure::sin(x*.006)+d.of(-30,30);
            while(y<cap){
                double h=std::min(d.odds(.3)?d.of(150,220):d.of(55,110),cap-y+40);const double c=x+w/2;
                if(d.odds(.34)||h<45){k.loft(y,y+h,{c,Z+in+90,w/2,90+d.of(0,14),0},{c,Z+in+92,w/2,90,0},Rock);}
                else{
                    const double pier=w*d.of(.13,.24),foot=y+h*.1,line=y+h*d.of(.35,.55),r=w/2-pier,D=90;k.box(x,x+w,y,foot,Z+in,Z+in+180,Rock);
                    for(int e:{0,1})k.box(e?x+w-pier:x,e?x+w:x+pier,foot,line,Z+in,Z+in+180,Rock);
                    {const auto q0_=(y+h-line)*d.of(.6,.86);k.arch(c,Z+in+D,line,y+h,w/2,D,r,q0_,d.odds(.5)?Kit::Pointed:Kit::Round,Rock);}
                    k.box(x,x+w,y,y+h,Z+in+120,Z+in+190,Rock);
                    if(w>150)for(int j=0;j<3;++j)k.drum(x+w*(.3+.2*j),Z+in+34,foot,line+(y+h-line)*.45,5,5,Sand);
                    if(d.odds(.5))k.grove(x+pier,x+w-pier,foot,Z+in+4,Z+in+26,5,d,11);
                }
                y+=h;
            }
            {const auto q0_=y+d.of(20,70);k.loft(y-4,q0_,{x+w/2,Z+in+110,w/2,100,8},{x+w/2+d.of(-15,15),Z+in+150,w*.36,60,8},Rock);}x+=w;
        }
        for(int i=0;i<13;++i)k.box(-560+88*i,-560+88*i+92,-40,17+9*i,-64,20,Sand);                             // the great stair to the upper rooms
        return {"rooms in the cliff",2,-330,90,{-300,60,-800},{0,235,0},70};}
    case 9:{ // Terrace gardeners: giant stems, round gardens at different heights, one leaning on the next
        const double p[9][4]={{-60,40,560,190},{190,-40,410,170},{-290,-20,330,165},{60,-190,215,130},{370,100,270,150},{-190,220,450,150},{-440,130,190,125},{250,230,530,140},{-130,-210,120,95}};
        for(const auto& q:p){
            const double x=q[0],z=q[1],h=q[2],R=q[3];k.drum(x,z,deep,-19,.09*R+4,.09*R+4,White);k.flare(x,z,-20,h*.62,.09*R+4,.27*R,.27*R,false,White);k.flare(x,z,h*.62-4,h*.86,.26*R,.6*R,.6*R,false,White);k.flare(x,z,h*.86-3,h,.58*R,R,R,false,White);
            k.drum(x,z,h,h+9,R+5,R+5,White);double y=h+9,r=R;
            for(int i=0;i<4&&r>45;++i){
                const double s=r*d.of(.58,.76),ox=(r-s)*d.of(-.6,.6),oz=(r-s)*d.of(-.2,.7),t=d.of(16,34);
                for(int j=0;j<int(r*.3);++j){const double a=d.of(0,6.283),b=r-d.of(3,14);if(sure::sin(2*a+i+x)>-.35)k.tree(x+b*sure::cos(a),y,z+b*sure::sin(a),d.of(6,15),d);}
                for(int j=0;j<int(r*.16);++j){const double a=d.of(0,6.283);{const P q0_{x+(r+3)*sure::cos(a),y-d.of(6,14),z+(r+3)*sure::sin(a)};k.put(Oval,q0_,{d.of(3,7),d.of(8,20),d.of(3,7)},Leaf,a);}}  // hanging plants
                k.drum(x+ox,z+oz,y,y+t,s,s*d.of(.85,1),White);k.drum(x+ox,z+oz,y+t,y+t+3,s+4,s+4,White);r=s;y+=t+3;
            }
        }
        for(int i=0;i<8;++i){const auto& a=p[i];const auto& b=p[(i*3+1)%9];const double y=std::min(a[2],b[2])-12;if(sure::hypot(a[0]-b[0],a[1]-b[1])<420)k.rod({a[0],y,a[1]},{b[0],y,b[1]},7,White);}
        k.banks(-60,75,-420,360,d);return {"garden stems",0,-60,75,{-250,300,-1000},{-10,300,0},66};}
    case 10:{ // Neon stack: plates pushed over one another on four unlike legs, an open shaft in the middle
        k.loft(deep,300,{-210,-120,42,60,8},{-170,-110,62,78,8},Dark);k.loft(deep,300,{230,-90,70,34,8},{180,-110,52,60,8},Dark);
        k.flare(200,150,-20,300,34,95,95,false,Dark);k.drum(200,150,deep,-19,36,36,Dark);
        for(int i=0;i<3;++i)k.loft(deep,300,{-290.+100*i,190,13,15,3},{-215.+40*i,140,15,18,3},Rust);
        double y=130;
        for(int i=0;i<13;++i){
            const double t=d.of(34,82),sx=(i<3?170+60*i:d.of(190,330)-9*i),sz=d.of(150,240)-5*i,ox=d.of(-75,75),oz=d.of(-50,50),hole=78-2*i;if(y<300){y+=t;if(i<2)continue;y=300;}
            for(int s=0;s<4;++s){                                                                  // four wings around the shaft
                if(i>3&&d.odds(.16))continue;
                P lo{s==0?ox-sx:s==1?hole:-hole,y,s==2?oz-sz:s==3?hole:oz-sz*.9},hi{s==0?-hole:s==1?ox+sx:hole,y+t-d.of(2,9),s==2?-hole:s==3?oz+sz:oz+sz*.9};
                k.mass(lo,hi,8,17,.22,.1,d.odds(.25)?Rust:d.odds(.2)?White:Dark,d);
            }
            if(d.odds(.7)){const double x=d.of(-1,1)*sx,w=d.of(25,60);{const P q0_{x-w,y+6,oz-sz-d.of(35,85)};k.mass(q0_,{x+w,y+t*.8,oz-sz+12},5,14,.2,.05,d.odds(.5)?Rust:White,d);}}
            y+=t;
        }
        for(int i=0;i<4;++i)for(int j=0;j<4;++j)k.box(i<2?-92+0.:78,i<2?-76:92,300,y,(j<2?-90:76),(j<2?-76:90),Dark);
        for(int i=0;i<7;++i){const double x=d.of(-170,170),z=d.of(-110,110);{const P q0_{x,y+d.of(50,170),z};k.rod({x,y-60,z},q0_,d.of(1.5,5),Rust);}}
        k.banks(-20,75,-420,320,d);return {"neon stack",0,-20,75,{-330,60,-1080},{0,500,0},72};}
    default:{ // Shipwrights: ribs like an unfinished hull over the river, houses along the keel above
        const int N=23;
        for(int i=0;i<N;++i){
            const double u=-1+2.*i/(N-1),z=560*u,w=290*std::sqrt(1-.86*u*u)*(1+.04*sure::sin(i*2.1)),h=w*1.18+60;const double t=20+9*(1-u*u);
            Solid& q=k.put(Arch,{30*sure::sin(2.4*u),h/2-20,z},{w,h/2+20,11},i%6==3?Rust:Copper);
            const double hy=h/2+20;const double v[8]={0,-1+20/hy,(w-t)/w,(h-t*1.7)/hy,0,-1+20/hy,1,h/hy};std::copy(v,v+8,q.s);
            for(int e:{-1,1})k.loft(deep,2,{30*sure::sin(2.4*u)+e*(w-t/2),z,t*.9,20,4},{30*sure::sin(2.4*u)+e*(w-t/2),z,t*.55,13,3},Dark);
            if(i<N-1){
                const double um=u+1./(N-1),wm=290*std::sqrt(std::max(.05,1-.86*um*um)),hm=wm*1.18+60,x=30*sure::sin(2.4*um);
                k.mass({x-34,hm-62,z+4},{x+34,hm+d.of(6,30)+70*std::max(0.,1-9*(um-.35)*(um-.35)),z+48},6,17,.3,.15,White,d);
                if(i%3){const double a=d.of(.35,.95),X=x+(i%2?1:-1)*(wm-14)*sure::cos(a),Y=(hm-22)*sure::sin(a);k.mass({X-24,Y-26,z+2},{X+24,Y+22,z+49},5,16,.3,.1,i%4?White:Rust,d);}
            }
        }
        return {"ribs over the river",0,0,150,{-400,120,-1080},{0,190,-100},58};}
    }
}
}
