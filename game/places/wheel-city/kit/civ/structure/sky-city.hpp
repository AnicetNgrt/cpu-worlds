#pragma once
// Cities without ground, from a record and a seed. Copies of kit parts, so materials, rooms behind panes and lamps are the kit's own.
// Frame: y up, the middle of the ring at 0, street level y = 0. Metres.
#include "house_at.hpp"
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
namespace civ::sky {
constexpr double pi=3.14159265358979;
struct Record {                                               // everything that makes one city differ from another
    double radius=4000;int bags=12,bays=240;                    // middle of the street; envelopes; pieces of ring
    double bag=1010,tall=720,above=2050;                        // envelope: half width, half height, its middle over the street
    int wall=White,trim=Hull,skin=Hull,frame=Dark;
    int low=6,high=11;                                           // storeys of the houses along the street
    int gores=16,arches=4,docks=3,stem=10,sections=16;            // envelope: ellipsoids (half its gores); keel arches per piece; dock decks; storeys of the hanging tower; mast: pieces of 250 m
    bool spokes=true,ribs=true;                                   // cables to the middle; flying arches at the pylons
    double reach=1;                                              // length of the mast's arms
    bool glassRibs=false;                                        // the ribs of the street's vault come with its glass (my-forms.hpp, Vault), not as bodies
    int wear=0;                                                   // 1 old: parts lost, mended, abandoned; 2 rebuilt: a newer, higher quarter grown onto the first plan
};
// What the place's shadow in the clouds is made of: a few smooth bodies, written by the maker itself. Ball: half sizes h. Ring: h = inner radius, half height, outer radius. Beam: box, h half sizes, long side along x turned by spin.
struct Shade {enum Kind {Ball,Ring,Beam};int kind;const char* name;P c,h;double spin=0;};
struct Maker {
    std::vector<Shade> shades;
    HouseKit& k;Record r;Dice d;Build b;std::map<int,int> rounds;
    Maker(HouseKit& kit,const Record& q,unsigned seed):k(kit),r(q),d(seed*7919ull+3){}
    int add(){return k.lib.f.add(b.take());}
    // A part made while a larger one is half built: the larger one waits.
    struct Aside {Maker& m;Build was;explicit Aside(Maker& q):m(q),was(std::move(q.b)){m.b=Build();}~Aside(){m.b=std::move(was);}};
    // Districts: 0 lime, 1 ochre, 2 brick, 3 sage, 4 rose, 5 bare stone. Each builds mostly with one wall set, some houses with a neighbour of it; beams and arches follow. -1: no districts, as before.
    int district_=-1;bool dressed_=false;
    int dressOf(int raw)const{static constexpr int family[6][5]={{0,11,0,10,7},{1,1,19,6,1},{5,2,5,13,2},{8,8,3,8,0},{4,9,4,4,11},{3,12,3,16,3}};return 100+(district_<0?raw:family[district_][raw%5]);}
    struct In {Maker& m;const int was,wall,trim;In(Maker& q,int n):m(q),was(q.district_),wall(q.r.wall),trim(q.r.trim){if(!q.dressed_)return;static constexpr int w[6]={Pale,Ochre,Brick,Sage,Rose,Ashlar},e[6]={Pale,Bronze,Ashlar,Pale,White,Ashlar};q.district_=n%6;q.r.wall=w[n%6];q.r.trim=e[n%6];}~In(){m.district_=was;m.r.wall=wall;m.r.trim=trim;}In(const In&)=delete;};
    static P polar(double a,double R,double y){return {R*std::sin(a),y,R*std::cos(a)};}      // a piece placed there with spin a has x along the ring, z outwards
    // Half round hoop across the way: t thick, deep along x. The way runs along x here.
    void hoop(double x,double y,double rad,double t,double deep,int m){
        Solid& q=b.put(Arch,{x,y+rad/2,0},{rad,rad/2,deep/2},m,pi/2);const double v[8]={0,-1,(rad-t)/rad,2*(rad-t)/rad,0,-1,1,2};std::copy(v,v+8,q.s);
    }
    int bay[3],rail;std::vector<int> homes,homesAll_;                                    // one window bay 6.5 m wide and 4 m high, front at z=0 looking to -z
    static constexpr double wide=6.545,GlassHalf=4.4,GlassAway=11.5;                 // terrace glasshouses: half width, distance of their middle from the edge
    void small(){const int wall_=dressed_?int(Ashlar):r.wall;
        for(int v=0;v<3;++v){
            const double w=wide,p=v==1?1.35:.55;
            b.box(0,w,0,.32,-.25,1.5,r.trim);                             // floor edge
            b.box(0,p,.32,4,0,1.4,wall_);b.box(w-p,w,.32,4,0,1.4,wall_);
            if(v==0){b.box(p,w-p,.32,3.6,1.05,1.25,Pane);for(int i=1;i<4;++i)b.box(p+(w-2*p)*i/4-.05,p+(w-2*p)*i/4+.05,.32,3.6,.9,1.1,r.frame);b.box(p,w-p,3.6,4,.1,1.4,wall_);}
            if(v==1){b.arch(w/2,.7,2.2,4,w/2-p,.7,w/2-p,1.5,Kit::Round,wall_);b.box(p,w-p,.32,4,1.1,1.3,Pane);b.box(w/2-.05,w/2+.05,.32,3.7,.95,1.12,r.frame);b.box(p,w-p,2.15,2.25,.95,1.12,r.frame);}
            if(v==2){b.box(p,w-p,.32,4,3.2,3.4,Pane);b.box(p,w-p,1.34,1.42,.05,.13,r.frame);for(int i=0;i<9;++i)b.box(p+.1+i*.64,p+.14+i*.64,.32,1.36,.07,.11,r.frame);b.box(0,w,3.75,4,1.4,3.4,wall_);}      // open loggia
            bay[v]=add();
        }
        for(int i=0;i<16;++i){b.box(i*wide,i*wide+.06,0,1.1,0,.06,r.frame);}b.box(0,16*wide,1.04,1.12,-.01,.07,r.frame);b.box(0,16*wide,.52,.56,.01,.05,r.frame);rail=add();
    }
    // ---- houses by owner. Walls are Ashlar, attics WallUp: the copy's dress paints them, so one stored house gives many. x along the front, 0 = front, z into the house.
    std::vector<int> upper,indoors,outdoors,shop;                                      // window bays; ground floors; houses 2, 3, 4 and 5 bays wide
    // Where somebody stands: feet at `at`, looking along `face` (0 = z). 0 walking, 1 standing, 2 and 3 talking to each other, 4 selling, 5 sweeping, 6 at work, 7 old. A mark only; the form NAME-folk puts the bodies there.
    void person(P at,double face,int kind){Bed q{};q.at=at;q.u={std::cos(face),0,-std::sin(face)};q.w={std::sin(face),0,std::cos(face)};q.hx=q.hz=.25;q.soil=-(10+kind);q.headroom=2;q.bare=true;b.beds.push_back(q);}
    void cloth(double x0,double x1,double y,double z,double fall,int m){Solid& q=b.put(Box,{(x0+x1)/2,y-fall/2,z},{(x1-x0)/2,.012,fall/2},m);q.v={0,0,1};q.w={0,-1,0};q.u=q.v.cross(q.w);q.s[0]=1;q.s[1]=1;q.s[2]=.02;q.s[3]=.3;q.s[4]=double(d.next()%997);}
    // What a shop puts out before its window, x 0.5 to 6, z -1.45 to -.5. Five trades; every piece a body of its own, sizes from own draws.
    void goods(int t){
        Dice g(unsigned(t)*977u+5u);const auto pile=[&](double x0,double x1,double y,double z0,double z1,double r,double flat,int m){      // round things in rows, a second layer on top
            const int nx=std::max(1,int((x1-x0)/(2.02*r))),nz=std::max(1,int((z1-z0)/(2.02*r)));for(int l=0;l<2;++l)for(int i=0;i<nx-l;++i)for(int j=0;j<nz-l;++j){if(l&&g.odds(.35))continue;const double q=r*g.of(.86,1.04);const double dx=g.of(-.1,.1)*r;const double dz=g.of(-.1,.1)*r;b.put(Oval,{x0+(x1-x0)*(i+.5+.5*l)/nx+dx,y+q*flat*.9+l*1.5*r*flat,z0+(z1-z0)*(j+.5+.5*l)/nz+dz},{q,q*flat,q},m);}};
        const auto crate=[&](double x0,double x1,double y,double z0,double z1,double h){b.box(x0,x1,y,y+.03,z0,z1,Timber);for(int k=0;k<2;++k){const double a=y+.02+k*h*.52,e=a+h*.42;b.box(x0,x1,a,e,z0,z0+.015,Timber);b.box(x0,x1,a,e,z1-.015,z1,Timber);b.box(x0,x0+.015,a,e,z0,z1,Timber);b.box(x1-.015,x1,a,e,z0,z1,Timber);}};
        if(t==0){                                                             // fruit and greens on a stepped stand
            for(int k=0;k<2;++k){const double y=k?.74:.40,z=k?-.95:-1.42;b.box(.55,4.45,y-.03,y,z,z+.44,Timber);for(double x:{.6,1.85,3.1,4.36})b.box(x,x+.05,0,y-.03,z+.03,z+.09,Timber);for(double x:{.6,1.85,3.1,4.36})b.box(x,x+.05,0,y-.03,z+.35,z+.41,Timber);
                double x=.6;for(int i=0;x<4.1;++i){const double w=g.of(.42,.72);const double x1=std::min(4.42,x+w);crate(x,x1,y,z+.02,z+.42,.15);const int what=(i*3+k*2)%7;const double r[7]={.036,.045,.095,.028,.040,.075,.050},f[7]={1,.95,.9,1.1,.8,.85,1.15};const int m[7]={Rose,Saffron,Leaf,Indigo,Olive,Saffron,Clay};pile(x+.03,x1-.03,y+.03,z+.05,z+.39,r[what],f[what],m[what]);x=x1+.03;}}
            for(int i=0;i<4;++i){const double a=i*.24;b.put(Oval,{4.85+a,.15,-1.1+.12*(i%2)},{.13,.12,.13},Olive);}}
        else if(t==1){                                                        // barrels, sacks, jars
            for(int i=0;i<3;++i){const double x=.95+i*.78,z=-1.0-.12*(i%2),h=i==1?.95:.78;b.loft(0,h*.5,{x,z,.24,.24,.24},{x,z,.29,.29,.29},Timber);b.loft(h*.5,h,{x,z,.29,.29,.29},{x,z,.24,.24,.24},Timber);for(double y:{.14,.36,.64,.86})b.drum(x,z,y*h-.018,y*h+.018,.275,.275,Dark);}
            for(int i=0;i<4;++i){const double x=3.25+i*.46;const double h=g.of(.46,.6);const double z=g.of(-1.15,-.95);b.put(Oval,{x,h*.48,z},{.21,h*.52,.20},Wool);b.drum(x,z,h*.86,h*.98,.13,.13,Wool);b.put(Oval,{x,h*.97,z},{.115,.05,.115},i%3==0?Saffron:i%3==1?Clay:Olive);}
            b.box(.6,2.9,1.18,1.21,-.72,-.42,Timber);for(double x:{.7,2.8})b.box(x-.03,x+.03,0,1.18,-.6,-.54,Timber);for(int i=0;i<9;++i){const double x=.75+i*.25;const double h=g.of(.13,.22);b.drum(x,-.57,1.21,1.21+h,.055,.055,i%2?Clay:Ceramic);b.drum(x,-.57,1.21+h,1.235+h,.04,.04,Timber);}}
        else if(t==2){                                                        // the baker: a table with baskets, a rack with loaves
            b.box(.6,2.9,.76,.8,-1.4,-.7,Timber);for(double x:{.68,2.76})for(double z:{-1.34,-.82})b.box(x,x+.06,0,.76,z,z+.06,Timber);b.box(.58,2.92,.45,.805,-1.415,-1.4,Wool);
            for(int i=0;i<4;++i){const double x=.92+i*.55;b.loft(.8,.92,{x,-1.05,.19,.26,.12},{x,-1.05,.23,.30,.14},Saffron);for(int j=0;j<5;++j){const double z=-1.25+.1*j;const double y=.93+.03*(j%2);if(i%2)b.put(Oval,{x,y,z},{.17,.05,.055},Clay);else for(int e:{-1,1})b.put(Oval,{x+e*.085,y,z},{.075,.055,.052},Clay);}}
            for(double x:{3.3,5.05})for(double z:{-1.05,-.6})b.box(x-.02,x+.02,0,1.8,z-.02,z+.02,Timber);for(int k=0;k<4;++k){const double y=.4+.42*k;b.box(3.28,5.07,y,y+.025,-1.07,-.58,Timber);for(int i=0;i<(k%2?6:10);++i){const double x=k%2?3.48+i*.28:3.40+i*.17;const double q=g.of(.92,1.06);if(k%2)b.put(Oval,{x,y+.085,-.83},{.125*q,.08*q,.13*q},Clay);else b.put(Oval,{x,y+.065,-.83},{.06*q,.05*q,.21*q},Clay);}}}
        else if(t==3){                                                        // cloth: folded piles on a table, bolts standing in a chest, two lengths hung out
            const int c[6]={Indigo,Rose,Wool,Saffron,Olive,Cloth};b.box(.6,3.3,.72,.76,-1.42,-.68,Timber);for(double x:{.68,3.16})for(double z:{-1.36,-.8})b.box(x,x+.06,0,.72,z,z+.06,Timber);
            for(int i=0;i<6;++i)for(int e=0;e<2;++e){double y=.76;const int n=2+int(g.of(0,4.99));for(int j=0;j<n;++j){const double h=g.of(.03,.055);const double q=g.of(-.012,.012);const int m=c[int(g.of(0,5.99))];b.box(.68+i*.43+q,1.03+i*.43+q,y,y+h-.004,-1.38+e*.35,-1.08+e*.35,m);y+=h;}}
            crate(3.7,4.9,0,-1.25,-.7,.5);for(int i=0;i<7;++i){const double x=3.82+i*.16;const double h=g.of(1.15,1.45);const double z=g.of(-1.12,-.9);b.rod({x,.03,z},{x+.03,h,z+.12},.062,c[i%6]);}
            b.rod({5.05,2.2,-.62},{6.05,2.2,-.62},.018,r.frame);cloth(5.08,5.52,2.2,-.62,1.5,Indigo);cloth(5.58,6.02,2.2,-.62,1.2,Rose);}
        else{                                                                 // the potter: three steps of bowls, jugs and large jars
            for(int k=0;k<3;++k){const double y=.22+.28*k,z=-1.42+.3*k;b.box(.6,4.4,y-.03,y,z,z+.29,Timber);for(double x:{.65,2.45,4.28})b.box(x,x+.06,0,y-.03,z+.1,z+.16,Timber);for(int i=0;i<11;++i){const double x=.8+i*.34;const double q=g.of(.8,1.1);const int m=int(g.of(0,3.99));const int kind=(i+k)%3;const int c=m==0?Ceramic:m==1?Bone:m==2?Clay:Rust;
                    if(kind==0)b.loft(y,y+.09*q,{x,z+.15,.05,.05,.05},{x,z+.15,.12*q,.12*q,.12*q},c);else if(kind==1){b.put(Oval,{x,y+.10*q,z+.15},{.085*q,.10*q,.085*q},c);b.drum(x,z+.15,y+.17*q,y+.25*q,.035,.035,c);}else{b.drum(x,z+.15,y,y+.11*q,.05,.05,c);}}}
            for(int i=0;i<3;++i){const double x=4.85+i*.52;const double h=g.of(.6,.85);b.put(Oval,{x,h*.5,-1.0},{.23,h*.5,.23},Clay);b.drum(x,-1.,h*.9,h*1.02,.13,.13,Clay);}}
    }
    void bays(bool in){                                                       // in: under the street's vault, where things grow; outside is hydrogen
        upper.clear();
        const double w=wide;const int W=Ashlar,F=r.frame;
        const auto glass=[&](double x0,double x1,double y0,double y1,int nx,int ny,int pane,double in=.55){b.box(x0,x1,y0,y1,in+.12,in+.26,pane);for(int i=0;i<=nx;++i)b.box(x0+(x1-x0)*i/nx-.035,x0+(x1-x0)*i/nx+.035,y0,y1,in,in+.13,F);for(int i=0;i<=ny;++i)b.box(x0,x1,y0+(y1-y0)*i/ny-.035,y0+(y1-y0)*i/ny+.035,in,in+.13,F);};
        const auto hole=[&](double x0,double x1,double y0,double y1){b.box(0,x0,0,4,0,1.1,W);b.box(x1,w,0,4,0,1.1,W);b.box(x0,x1,0,y0,0,1.1,W);b.box(x0,x1,y1,4,0,1.1,W);b.box(x0,x1,y0,y1,1.1,3.4,W);};
        hole(1.1,w-1.1,.9,3.3);glass(1.1,w-1.1,.9,3.3,4,1,Pane);b.box(.9,w-.9,.76,.9,-.16,.5,r.trim);upper.push_back(add());                                   // a broad window
        b.arch(w/2,.55,.5,4,w/2,.55,1.7,2.9,Kit::Round,W);b.box(0,w,0,.5,0,1.1,W);b.box(w/2-1.7,w/2+1.7,.5,3.5,1.,1.2,Pane);b.box(w/2-.04,w/2+.04,.5,3.4,.85,1.,F);b.box(w/2-1.7,w/2+1.7,2.1,2.18,.85,1.,F);b.box(0,w,0,4,1.2,3.4,W);upper.push_back(add());
        b.box(0,.4,0,4,0,3.2,W);b.box(w-.4,w,0,4,0,3.2,W);b.box(0,w,3.6,4,0,3.2,W);b.box(0,w,0,.2,0,3.2,W);glass(.4,w-.4,.2,3.6,5,1,Pane,2.6);b.box(0,w,0,4,3.,3.4,W);b.box(.4,w-.4,1.2,1.28,.1,.18,F);for(int i=0;i<24;++i)b.box(.5+i*.24,.52+i*.24,.2,1.2,.12,.15,F);if(in)b.box(.6,2.1,.2,.75,.35,.8,Timber);if(in)b.bed(.66,2.04,.72,.4,.75,.4,2.4,.6,.8,true);upper.push_back(add());      // loggia with a planted box
        for(double x:{.9,3.75}){b.box(x-.02,x+1.9,.15,3.1,.55,.7,Pane);for(double q:{0.,.94,1.88})b.box(x+q-.03,x+q+.03,.15,3.1,.45,.57,F);}b.box(0,.9,0,4,0,1.1,W);b.box(2.8,3.75,0,4,0,1.1,W);b.box(5.65,w,0,4,0,1.1,W);b.box(0,w,3.1,4,0,1.1,W);b.box(0,w,0,.15,0,1.1,W);b.box(0,w,0,4,.7,3.4,W);
        b.box(.5,w-.5,-.12,.12,-1.5,.1,r.trim);for(double x:{.8,w-.8})b.loft(-.9,-.12,{x,-.1,.1,.1,0},{x,-.65,.1,.8,0},r.trim);b.box(.5,w-.5,1.1,1.17,-1.5,-1.43,F);for(int i=0;i<23;++i)b.box(.55+i*.235,.57+i*.235,.12,1.1,-1.48,-1.45,F);if(in)b.box(3.4,5.8,.75,1.08,-1.86,-1.5,Timber);if(in)b.bed(3.45,5.75,1.05,-1.83,-1.53,.3,2.6,.6,.8,true);upper.push_back(add());      // balcony, a box of flowers hung outside its railing
        b.box(0,.25,0,4,0,1.1,W);b.box(w-.25,w,0,4,0,1.1,W);b.box(0,w,0,.35,0,1.1,W);glass(.25,w-.25,.35,4,6,4,Workpane,.3);b.box(0,w,0,4,1.1,3.4,W);upper.push_back(add());                       // workshop, glass all over
        for(double x:{1.1,4.1}){glass(x,x+1.3,1.1,2.9,2,2,Pane);for(double q:{x-.72,x+1.38})b.box(q,q+.66,1.05,2.95,-.06,0,Timber);b.box(x-.1,x+1.4,.98,1.1,-.14,.5,r.trim);}b.box(0,1.1,0,4,0,1.1,W);b.box(2.4,4.1,0,4,0,1.1,W);b.box(5.4,w,0,4,0,1.1,W);for(double x:{1.1,4.1}){b.box(x,x+1.3,0,1.1,0,1.1,W);b.box(x,x+1.3,2.9,4,0,1.1,W);}b.box(0,w,0,4,1.1,3.4,W);upper.push_back(add());      // two small windows with shutters
        (in?indoors:outdoors)=upper;if(!in)return;
        // Ground floors.
        const auto lamp=[&](double x){b.rod({x,3.35,0},{x,3.35,-.55},.03,F);b.drum(x,-.55,3.3,3.36,.2,.2,F);b.put(Oval,{x,3.2,-.55},{.11,.11,.11},Lamp);};
        for(int v=0;v<5;++v){b.box(0,.3,0,4,0,1.1,W);b.box(w-.3,w,0,4,0,1.1,W);b.box(0,w,3.2,4,0,1.1,W);b.box(.3,w-.3,0,.45,.1,.5,r.trim);glass(.3,4.6,.45,3.2,3,1,Shopfront,.3);glass(4.7,w-.3,0,3.2,1,1,Shopfront,.75);b.box(0,w,0,4,1.1,3.4,W);const int c=v==0?Olive:v==1?Indigo:v==2?Saffron:v==3?Rose:Wool;
            Solid& q=b.put(Box,{w/2,2.95,-1.05},{w/2-.25,.02,1.15},c);q.v=P{0,.93,-.36}.unit();q.w=P{0,-.36,-.93}.unit();q.u=q.v.cross(q.w);for(double x:{.3,w-.3})b.rod({x,3.3,0},{x,2.56,-2.1},.025,F);b.box(.25,w-.25,2.3,2.56,-2.13,-2.1,c);
            goods(v);lamp(w-1.);shop.push_back(add());}      // shops: awning, five trades
        b.arch(w/2,.55,0,4,w/2,.55,2.3,3.2,Kit::Round,W);b.box(0,w,0,4,3.2,3.4,W);for(int i=0;i<4;++i)b.box(1.1+i*1.1,1.9+i*1.1,0,.9+.5*(i%2),2.2,3.1,i%2?Timber:Rust);b.box(1.2,5.2,1.9,1.96,2.6,3.2,Timber);lamp(w/2);shop.push_back(add());                          // open workshop
        hole(3.6,5.6,1.,3.);glass(3.6,5.6,1.,3.,2,1,Pane);b.box(1.,2.5,0,2.7,-.03,.0,Timber);b.box(.85,2.65,2.7,2.95,-.5,.1,r.trim);for(int i=0;i<2;++i)b.box(.7,2.8,0,.17*(2-i),-.5-.35*i,0,r.trim);b.box(3.4,5.8,0,.55,-1.3,-.05,Timber);b.bed(3.5,5.7,.5,-1.2,-.12,.5,3,.6,.8,true,true);lamp(3.);shop.push_back(add());      // a dwelling: door, steps, a bed under the window
        b.box(0,w,3.4,4,0,3.4,W);b.box(0,.45,0,3.4,0,.6,W);b.box(w-.45,w,0,3.4,0,.6,W);glass(.45,w-.45,0,3.4,5,1,Shopfront,2.2);b.box(0,w,0,4,3.2,3.4,W);for(double x:{1.4,3.3,5.1}){b.drum(x,-1.2,.72,.76,.42,.42,Timber);b.drum(x,-1.2,0,.72,.03,.03,F);for(int e:{-1,1}){b.box(x+e*.75-.2,x+e*.75+.2,.42,.46,-1.4,-1.,Timber);b.box(x+e*.93-.02,x+e*.93+.02,.46,.9,-1.4,-1.,Timber);b.drum(x+e*.75,-1.2,0,.42,.03,.03,F);}}lamp(1.);lamp(w-1.);shop.push_back(add());      // eating house with tables outside
    }
    // ---- OPEN WALLS. PERI_CIV_OPENWALLS=1: no wall of the house maker that can be seen stays blank. Unset or 0: nothing is made, no number moves.
    // A window here is a body: a real pane in a frame, set back in a stone surround on the face of the wall; rooms.hpp shows the furnished room behind it, as for every other pane. No painted light.
    // Own dice throughout, so houses, people and lamps stay as they are.
    static bool openWalls(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_OPENWALLS");return q&&*q=='1'&&!q[1];}();return on;}
    std::map<int,int> opening_;
    int opening(int v){                                                          // 0 casement, 1 tall and narrow, 2 small, for stairs and stores, 3 French window with a railing. x=0 its middle, y=0 its sill, z=0 the wall's face
        const int name=v+4*(r.trim+1024*r.frame);int& at=opening_[name];if(at)return at;const Aside aside(*this);
        static constexpr double wide_[4]={1.25,.80,.70,1.30},high_[4]={1.75,2.05,.85,2.35};static constexpr int across[4]={2,1,1,2},up[4]={2,3,1,3};const double X=wide_[v]/2,H=high_[v],e=v==2?.13:.20;const int T=r.trim,F=r.frame;
        b.box(-X,X,0,H,-.045,-.015,Pane);
        for(int i=0;i<=across[v];++i){const double x=-X+2*X*i/across[v];b.box(std::max(-X,x-.035),std::min(X,x+.035),0,H,-.085,-.04,F);}
        for(int i=0;i<=up[v];++i){const double y=H*i/up[v];b.box(-X,X,std::max(0.,y-.03),std::min(H,y+.03),-.08,-.04,F);}
        b.box(-X-e,-X,0,H,-.20,.25,T);b.box(X,X+e,0,H,-.20,.25,T);b.box(-X-e-.04,X+e+.04,H,H+e+.04,-.24,.25,T);b.box(-X-e-.08,X+e+.08,-.15,0,-.31,.25,T);
        if(v==3){for(int i=0;i<=10;++i){const double x=-X+2*X*i/10;b.box(x-.011,x+.011,.10,1.02,-.262,-.24,F);}b.box(-X-e,X+e,1.02,1.07,-.275,-.225,F);b.box(-X-e,X+e,.07,.11,-.265,-.235,F);}
        return at=add();
    }
    // One wall. a: the middle of its foot; side: 0 looks to -z, 1 to +z, 2 to -x, 3 to +x; len its length, high its height; storey and bay: how far the windows stand apart.
    // lean: metres the face moves outwards for each metre up; widen: metres its length grows for each metre up.
    void openWall(P a,int side,double len,double high,double storey,double bay,unsigned seed,double lean=0,double widen=0){
        if(!openWalls()||len<1.8||high<storey*.8)return;
        static constexpr double spin[4]={0,pi,pi/2,-pi/2};const P u=side==0?P{1,0,0}:side==1?P{-1,0,0}:side==2?P{0,0,-1}:P{0,0,1},n=side==0?P{0,0,-1}:side==1?P{0,0,1}:side==2?P{-1,0,0}:P{1,0,0};
        Dice g(91000ull+seed);const int rows=std::max(1,int(high/storey+.05)),cols=std::max(1,int((len-.8)/bay));
        const int usual=g.odds(.6)?0:1;int stair=cols>2?int(g.of(0,cols-.01)):-1;int blind=cols>4?int(g.of(0,cols-.01)):-1;if(blind==stair)blind=-1;      // one column of small windows half a storey off: the stairs; one without any: the flues
        const int group=5+int(g.of(0,2.99)),hall=int(g.of(0,group-.01));
        for(int j=0;j<rows;++j){const bool tall=rows>4&&j%group==hall;
            for(int i=0;i<cols;++i){
                const double chance=g.of(0,1);const double shift=g.of(-.22,.22);const double lift=g.of(0,.12);const unsigned own=unsigned(g.next());
                if(i==blind||(i!=stair&&chance<.13))continue;
                const int v=i==stair?2:tall?3:chance>.88?2:usual;const double y=storey*j+(v==3?.35:v==2?1.35:1.)+(i==stair?storey*.45:lift);if(y+2.6>high&&v!=2)continue;if(y+1.2>high)continue;
                const double mid=y+(v==3?1.17:v==2?.42:.9),L=len+widen*mid-.8,t=L*((i+.5)/cols-.5)+(tall?0:shift*std::min(1.,bay/3)),out=lean*mid;
                b.place(opening(v),{a.x+u.x*t+n.x*out,a.y+y,a.z+u.z*t+n.z*out},spin[side],1,1,1,own);
            }}
    }
    // The four faces of a block that stands free.
    void openBlock(double x0,double x1,double y0,double y1,double z0,double z1,double storey,double bay,unsigned seed){
        openWall({(x0+x1)/2,y0,z0},0,x1-x0,y1-y0,storey,bay,seed);openWall({(x0+x1)/2,y0,z1},1,x1-x0,y1-y0,storey,bay,seed+1);openWall({x0,y0,(z0+z1)/2},2,z1-z0,y1-y0,storey,bay,seed+2);openWall({x1,y0,(z0+z1)/2},3,z1-z0,y1-y0,storey,bay,seed+3);
    }
    // One owner's house: k bays wide, m storeys. open: its top is free, so it carries an attic, a planted roof or washing.
    // The last body becomes clear glass; addGlass_() stores a piece together with its glass.
    void clear_(){b.all.back().s[7]=glass::MARK;}
    int addGlass_(){Part whole_=b.take();Part panes_=glass::take<std::vector<Solid>,Part>(whole_.solid);const int id=k.lib.f.add(std::move(whole_));if(!panes_.solid.empty()){const int g=k.lib.f.add(std::move(panes_));glass::layer()[id]=g;}return id;}
    // The shop front asked for, or the next one without an open bed.
    int bareShop_(int g){if(!dressed_)return shop[size_t(g)];for(size_t n=0;n<shop.size();++n){const int s=shop[(size_t(g)+n)%shop.size()];bool green=false;for(const Bed& q:k.lib.f.part[size_t(s)].bed)if(q.soil>0)green=true;if(!green)return s;}return shop[size_t(g)];}
    // A glass case over every bed of the piece that is being built.
    void cases_(){const std::vector<Bed> own=b.beds;for(size_t n=0;n<own.size();++n){const Bed& q=own[n];if(q.soil<=0)continue;const double h=std::min(q.headroom+.1,2.7),X=q.hx+.1,Z=q.hz+.1;b.beds[n].headroom=h-.1;const P lo=q.at-P{0,.06,0},mid=lo+P{0,h/2,0};
            for(int e:{-1,1}){Solid& s=b.put(Box,mid+q.w*(e*Z),{X,h/2,.012},Pane);s.u=q.u;s.v={0,1,0};s.w=q.w;clear_();Solid& c=b.put(Box,mid+q.u*(e*X),{.012,h/2,Z},Pane);c.u=q.u;c.v={0,1,0};c.w=q.w;clear_();
                const int m=std::max(1,int(2*X/1.6));for(int i=0;i<=m;++i){const P f=lo+q.w*(e*Z)+q.u*(X*(2.*i/m-1));b.rod(f,f+P{0,h,0},.03,r.frame);if(e>0)b.rod(f+P{0,h,0},f+P{0,h,0}-q.w*(2*Z),.03,r.frame);}
                b.rod(lo+q.w*(e*Z)-q.u*X+P{0,h,0},lo+q.w*(e*Z)+q.u*X+P{0,h,0},.04,r.frame);}
            Solid& top=b.put(Box,lo+P{0,h,0},{X,.012,Z},Pane);top.u=q.u;top.v={0,1,0};top.w=q.w;clear_();}}
    int house(int k,int m,bool ground,bool open){
        const Aside aside(*this);const std::vector<int>& upper=ground&&!dressed_?indoors:outdoors;const double W=k*wide,H=4.*m;const int a=int(d.of(0,5.99)),c=int(d.of(0,5.99)),odd=int(d.of(0,k-.01)),g=int(d.of(0,double(shop.size())-.01)),change=d.odds(.4)?int(d.of(1,m)):99;
        for(int j=0;j<m;++j)for(int i=0;i<k;++i){const int u=j==0&&ground?-1:i==odd?c:j>=change?(a+2)%6:a;b.place(u<0?bareShop_(i==odd?(g+2)%int(shop.size()):g):upper[size_t(u)],{i*wide,4.*j,0},0,1,1,1,unsigned(d.next()));}
        b.box(0,W,0,H,3.4,13,Ashlar);const double p=d.of(.25,.7);for(double x:{0.,W})b.box(x-(x>0?p:0),x+(x>0?0:p),ground?0:-.3,H,-d.of(.12,.5),.1,Ashlar);for(int j=1;j<m;++j)if((j+a)%(1+c%3)==0)b.box(0,W,4.*j-.14,4.*j+.1,-.2,.1,r.trim);
        if(d.odds(.35)){const double x=(odd+.2)*wide,x1=x+.6*wide;const int j0=1+int(d.of(0,m-1.01)),j1=std::min(m,j0+1+int(d.of(0,2.5)));if(j1>j0){b.box(x,x1,4.*j0,4.*j1,-1.5,.2,Ashlar);for(int j=j0;j<j1;++j){b.box(x+.3,x1-.3,4.*j+.9,4.*j+3.2,-1.52,-1.4,Pane);for(int i=1;i<3;++i)b.box(x+(x1-x)*i/3-.04,x+(x1-x)*i/3+.04,4.*j+.9,4.*j+3.2,-1.58,-1.5,r.frame);}b.loft(4.*j0-1.4,4.*j0,{(x+x1)/2,.1,(x1-x)/2,.1,0},{(x+x1)/2,-.65,(x1-x)/2,.85,0},r.trim);}}      // an oriel
        if(open&&openWalls()){const unsigned own=unsigned(k*131+m*17+a*7+c*3+odd+change);const double y0=ground?4:0;for(int e:{0,1})openWall({e?W:0.,y0,8.2},e?3:2,9.,H-y0,4,2.9,own*4+unsigned(e));openWall({W/2,y0,13},1,W-.4,H-y0,4,3.2,own*4+2);}
        if(open){
            b.box(-.1,W+.1,H,H+.35,-.35,13,r.trim);const double q=d.of(0,1);
            if(q<.4){b.box(0,W,H+.35,H+1.2,-.2,.05,Ashlar);b.box(.6,W-.6,H+.35,H+.75,.4,3.2,Timber);b.bed(.7,W-.7,H+.72,.5,3.1,.6,5,.5,.7,true);b.box(W*.3,W*.75,H+.35,H+3.4,5,11,WallUp);b.bed(.7,W*.28,H+.4,5,11,.8,7,.5,.6);}
            else if(q<.65){                                                     // roofs by the parts the house grew in: each its own height, cover (tiles 53, slates 54, copper, sheet), ridge, gutter, dormer, vent
                for(int i=0;i<k;){const int n=std::min(k-i,1+int(d.of(0,1.99)));const double x0=i*wide,x1=(i+n)*wide,rise=d.of(3.,5.2),x=(x0+x1)/2;const int cover=d.odds(.45)?53:d.odds(.5)?54:d.odds(.6)?int(Copper):int(Plate);b.loft(H+.35,H+.35+rise,{x,6.4,(x1-x0)/2+.12,6.75,0},{x,6.4,(x1-x0)/2+.12,.15,0},cover);b.box(x0,x1,H+.2+rise,H+.5+rise,6.2,6.6,r.trim);b.rod({x0,H+.45,-.42},{x1,H+.45,-.42},.09,Copper);
                    for(int j=0;j<n;++j){const double c=x0+(j+.5)*wide;if(d.odds(.65)){b.box(c-1.1,c+1.1,H+.6,H+2.7,.8,3.4,WallUp);b.box(c-.8,c+.8,H+1.,H+2.4,.72,.82,Pane);b.loft(H+2.7,H+3.3,{c,2.,1.35,1.5,0},{c,2.,.1,1.5,0},cover);}else b.box(c-.5,c+.5,H+1.6,H+1.7,2.,3.4,Pane);}
                    if(d.odds(.6)){const double c=x0+d.of(.8,1.4);b.box(c-.4,c+.4,H+1,H+rise+1.5,7.2,8.,Brick);b.drum(c,7.6,H+rise+1.5,H+rise+2.1,.17,.17,Copper);}i+=n;}}
            else if(q<.85){b.box(1.5,W-1.5,H+.35,H+4.2,3,12,WallUp);b.box(2.2,W-2.2,H+1.2,H+3.4,2.9,3.05,Pane);b.box(1,W-1,H+4.2,H+4.5,2,12.6,r.trim);b.bed(.5,W-.5,H+.45,.3,1.6,.4,4,.5,.7,true);b.box(.3,W-.3,H+.35,H+.5,.1,1.8,Timber);}
            else{for(double x:{1.,W-1.})b.rod({x,H,4},{x,H+2.4,4},.05,r.frame);b.rod({1,H+2.3,4},{W-1,H+2.3,4},.012,Dark);const int cl[5]={Cloth,Wool,Indigo,Saffron,Wool};for(double x=1.4;x<W-2.4;){const double n=d.of(.6,1.9);const auto draw1_=d.of(.8,1.7);const auto draw0_=cl[int(d.of(0,4.99))];cloth(x,x+n,H+2.28,4,draw1_,draw0_);x+=n+d.of(.1,.7);}b.drum(W*.7,8,H,H+3.2,1.6,1.6,Plate);}
        }
        if(dressed_){cases_();return addGlass_();}
        return add();
    }
    // A row of 16 bays by many owners. ground: shops below. open: free tops at differing heights, about n storeys; else exactly 4n high, storeys of differing height.
    int front(int n,bool ground=false,bool open=false){
        const Aside aside(*this);int left=16,was=-1,tall=-1;
        for(double x=0;left>0;){int k=int(d.of(2,5.99));if(left-k<2)k=left<=5?left:left-2;k=std::min(k,5);int m=0;do m=std::max(1,n+int(std::floor(d.of(open?-2:-1,open?2.99:1.99))));while(m==tall&&n>1);int set=0;do set=int(d.of(0,19.99));while(set==was);was=set;tall=m;
            const P draw3_{x,0,open?d.of(-.5,.35):d.of(-.25,.15)};const auto draw2_=unsigned(d.next());b.place(house(k,m,ground,open),draw3_,0,1,open?1:double(n)/m,1,draw2_);b.copies.back().dress=100+set;x+=k*wide;left-=k;}
        return add();
    }
    int stall[3],car,cart;
    struct Seat {int piece;double x,z,turn;const char* kind;};std::vector<Seat> seats;int current=-1;bool counted=false;       // where people sit or shop: printed on request (PERI_RING_SEATS), so that they stand and sit exactly there
    void seat(double x,double z,double turn,const char* kind){if(current>=0)seats.push_back({current,x,z,turn,kind});}
    void bench(double x0,double z,int side){                                      // 2 m, looks to side
        b.box(x0,x0+2.,.40,.46,z-.22,z+.22,Timber);for(double u:{.2,1.8})b.box(x0+u-.04,x0+u+.04,0,.4,z-.18,z+.18,r.frame);for(double u:{.5,1.45})seat(x0+u,z+side*.02,side>0?pi:0,"bencher");
    }
    void coping(double x0,double x1,double z0,double z1,int stone){              // the rim of a bed: stones that stand out a little
        b.box(x0-.03,x1+.03,.5,.56,z0-.03,z0+.17,stone);b.box(x0-.03,x1+.03,.5,.56,z1-.17,z1+.03,stone);b.box(x0-.03,x0+.17,.5,.56,z0+.17,z1-.17,stone);b.box(x1-.17,x1+.03,.5,.56,z0+.17,z1-.17,stone);
    }
    // The second row, on the inner side: trees with benches, stalls, benches back to back, a handcart. Its own draws, so that the houses stay as they are.
    void row(int v,double L){
        Dice g(unsigned(v)*131u+7u);const int n=9;const double z=-8.4;int last=-1;
        for(int i=0;i<n;++i){const double x=L*(i+.5)/n-L/2+g.of(-.8,.8);int kind=0;do{const double q=g.of(0,1);kind=q<.46?0:q<.70?1:q<.88?2:3;}while(kind==last&&kind!=0);last=kind;
            if(kind==0){const double X=g.of(1.6,2.3),Z=1.2;const int stone=g.odds(.6)?int(Granite):r.trim;b.box(x-X,x+X,0,.5,z-Z,z+Z,stone);b.box(x-X+.15,x+X-.15,.46,.53,z-Z+.15,z+Z-.15,Earth);coping(x-X,x+X,z-Z,z+Z,Slab);b.bed(x-X+.17,x+X-.17,.53,z-Z+.17,z+Z-.17,.7,8.5,.6,.8);for(int e:{-1,1})if(g.odds(.8))bench(x-1.,z+e*(Z+.32),e);}
            else if(kind==1){const int which=int(g.of(0,2.99));const bool back=g.odds(.5);const unsigned seed=unsigned(g.next());b.place(stall[which],{x,0,z},back?pi:0,1,1,1,seed);const double s=back?-1:1;const double at=g.of(-.9,.9);seat(x+at,z-1.42*s,back?0:pi,"buyer");if(g.odds(.5))seat(x+at+(at>0?-.95:.95),z-1.5*s,back?0:pi,"buyer");}
            else if(kind==2){for(int e:{-1,1})bench(x-1.,z+e*.27,e);b.box(x-1.,x+1.,.62,.86,z-.02,z+.02,Timber);for(double u:{-.8,.8})b.box(x+u-.03,x+u+.03,.4,.86,z-.035,z+.035,r.frame);b.drum(x+1.6,z,0,.78,.21,.21,r.frame);b.drum(x+1.6,z,.78,.80,.23,.23,Dark);}
            else {const double turn=g.of(-.5,.5);const unsigned seed=unsigned(g.next());b.place(cart,{x,0,z},turn,1,1,1,seed);seat(x-1.9*std::cos(turn),z+1.9*std::sin(turn),turn-pi/2,"carter");}}
    }
    void things(){
        for(int v=0;v<3;++v){const int c=v==0?Rose:v==1?Saffron:Indigo;const double w=1.6+.5*v;                                      // a stall: table, crates, cloth on four posts
            for(double x:{-w,w})for(double z:{-1.,1.})b.rod({x,0,z},{x,2.35+(z<0?.0:.35),z},.03,r.frame);Solid& q=b.put(Box,{0,2.56,0},{w+.25,.015,1.35},c);q.v=P{0,.985,-.17}.unit();q.w=P{0,.17,.985}.unit();q.u=q.v.cross(q.w);
            b.box(-w+.1,w-.1,.82,.9,-.9,.1,Timber);for(double x:{-w+.2,w-.2})b.box(x-.05,x+.05,0,.82,-.8,0,Timber);for(int i=0;i<4+v;++i){const double x=-w+.45+i*.62;b.box(x-.27,x+.27,.9,1.05,-.85,-.2,Timber);for(int j=0;j<9;++j)b.put(Oval,{x-.17+.17*(j%3),1.09,-.75+.2*(j/3)},{.075,.07,.075},(i+v)%3==0?Saffron:(i+v)%3==1?Rose:Olive);}
            for(int i=0;i<3;++i)b.box(-w+.2+i*.9,-w+.9+i*.9,0,.42,.3,.9,i%2?Wool:Timber);b.rod({0,2.5,0},{0,2.25,0},.01,r.frame);b.put(Oval,{0,2.18,0},{.07,.08,.07},Lamp);stall[v]=add();}
        // the tram: three cars, 28 m, low floor, along x
        for(int i=0;i<3;++i){const double x=-9.4*1+9.4*i;b.box(x-4.5,x+4.5,.32,1.05,-1.25,1.25,Copper);b.box(x-4.5,x+4.5,2.75,3.1,-1.25,1.25,Pale);b.box(x-4.46,x+4.46,1.05,2.75,-1.18,1.18,Workpane);for(int j=0;j<=6;++j)for(int e:{-1,1})b.box(x-4.5+1.5*j-.05,x-4.5+1.5*j+.05,1.05,2.75,e>0?1.16:-1.25,e>0?1.25:-1.16,Pale);b.box(x-3,x+3,3.1,3.35,-.8,.8,Plate);for(double q:{-2.9,2.9})b.box(x+q-.9,x+q+.9,.08,.4,-1.1,1.1,Dark);}
        for(double x:{-4.7,4.7})b.box(x-.22,x+.22,.4,3.,-1.12,1.12,Dark);for(int e:{-1,1}){b.loft(.32,3.1,{e*14.1,0,.5,1.2,.2},{e*13.9,0,.15,1.1,.1},Copper);for(double z:{-.75,.75})b.put(Oval,{e*14.55,.95,z},{.05,.1,.1},Lamp);}b.rod({0,3.3,0},{.9,5.6,0},.03,Dark);b.rod({.9,5.6,-.7},{.9,5.6,.7},.03,Dark);car=add();
        // a handcart: two wheels of ash, a flat bed with sideboards, sacks and a crate; its shafts rest on a prop
        for(int e:{-1,1}){const double z=e*.52;for(int i=0;i<16;++i){const double p=2*pi*i/16,q=2*pi*(i+1)/16;b.rod({.42*std::cos(p),.44+.42*std::sin(p),z},{.42*std::cos(q),.44+.42*std::sin(q),z},.022,Timber);if(i%2==0)b.rod({0,.44,z},{.41*std::cos(p),.44+.41*std::sin(p),z},.013,Timber);}b.rod({0,.44,z-.05},{0,.44,z+.05},.05,Dark);b.rod({-1.75,.72,e*.34},{.9,.62,e*.40},.028,Timber);b.box(-.85,.95,.70,.94,e*.44-.012,e*.44+.012,Timber);}
        b.rod({0,.44,-.52},{0,.44,.52},.02,Dark);b.box(-.85,.95,.655,.695,-.45,.45,Timber);b.box(.94,.965,.70,.94,-.45,.45,Timber);b.rod({-.95,.68,0},{-1.05,0,0},.022,Timber);b.box(.28,.86,.70,.98,-.36,.10,Timber);for(int i=0;i<3;++i)b.put(Oval,{-.55+.36*i,.84,i%2?.17:-.14},{.20,.15,.27},Wool);cart=add();
    }
    // What stands in the street, 44 m wide: tram on the outer side, beds with trees, stalls, now and then a bridge.
    void street(int v,double L,double h){
        for(double z:{6.6,8.05})b.box(-h,h,0,.03,z-.05,z+.05,Dark);b.rod({-h,5.65,7.3},{h,5.65,7.3},.012,Dark);for(int i=0;i<3;++i){const double x=L*(i+.5)/3-L/2;b.rod({x,24+21,7.3},{x,5.65,7.3},.012,Dark);}
        double x=-L/2+d.of(1,4);while(x<L/2-9){const double w=d.of(7,17);if(x+w>L/2-1)break;const double z=d.of(-2.2,.4),deep_=d.of(1.4,2.6);
            if(d.odds(.62)){b.box(x,x+w,0,.5,z-deep_,z+deep_,d.odds(.5)?r.trim:int(Ashlar));b.box(x+.15,x+w-.15,.46,.53,z-deep_+.15,z+deep_-.15,Earth);coping(x,x+w,z-deep_,z+deep_,Slab);b.bed(x+.15,x+w-.15,.53,z-deep_+.15,z+deep_-.15,.9,d.of(6,12),.6,.8);for(int e:{-1,1})if(d.odds(.6)){const double q=x+d.of(.5,w-2.6);for(double u:{.5,1.45})seat(q+u,z+e*(deep_+.37),e>0?pi:0,"bencher");b.box(q,q+2.,.40,.46,z+e*(deep_+.35)-.22,z+e*(deep_+.35)+.22,Timber);for(double u:{.2,1.8})b.box(q+u-.04,q+u+.04,0,.4,z+e*(deep_+.35)-.18,z+e*(deep_+.35)+.18,r.frame);}}
            else for(double q=x+2.4;q<x+w-2;q+=d.of(4.6,6.2)){const auto draw7_=stall[int(d.of(0,2.99))];const P draw6_{q,0,d.of(-1.5,1.)};const auto draw5_=d.odds(.5)?0:pi+d.of(-.1,.1);const auto draw4_=unsigned(d.next());b.place(draw7_,draw6_,draw5_,1,1,1,draw4_);{const double e=draw5_>1?-1:1;seat(q+(int(x*10)%2?.5:-.5),draw6_.z-1.42*e,e>0?pi:0,"buyer");}}
            x+=w+d.of(2,7);}
        if(v%3==1){const double q=d.of(-L/2+12,L/2-12),y=v%2?12.:8.,w=2.6+v%3*.5;b.box(q-w,q+w,y-.5,y,-22.5,22.5,Pave);b.arch(q,0,y-4.5,y-.5,22.4,w-.3,21,3.6,Kit::Rise,r.wall,pi/2);
            for(int e:{-1,1}){b.box(q+e*w-.06,q+e*w+.06,y+1.02,y+1.1,-22,22,r.frame);for(int i=0;i<88;++i)b.box(q+e*w-.012,q+e*w+.012,y,y+1.02,-22+.5*i,-21.97+.5*i,r.frame);b.box(q+e*(w-.35)-.3,q+e*(w-.35)+.3,y,y+.5,-19,19,Timber);Bed g;b.bed(q+e*(w-.35)-.28,q+e*(w-.35)+.28,y+.47,-18.9,18.9,.4,2.5,.6,.8,true);b.beds.back().side=e>0?3:2;}
            for(int i=0;i<4;++i){b.rod({q,y,-15.+10*i},{q,y+3.2,-15.+10*i},.04,r.frame);b.put(Oval,{q,y+3.3,-15.+10*i},{.16,.16,.16},Lamp);}}
        for(int i=0;i<5;++i)if(d.odds(.7)){const double q=L*(i+.5)/5-L/2+d.of(-5,5),z=d.of(-13,13),y=24+std::sqrt(21.*21-z*z);const double low=y-d.of(5,14);for(int e:{-1,1})b.rod({q+e*1.4,y,z},{q+e*1.4,low,z},.015,Dark);b.box(q-1.8,q+1.8,low-.5,low,z-.45,z+.45,Copper);b.bed(q-1.75,q+1.75,low-.03,z-.42,z+.42,.4,2.5,.6,.8,true);b.beds.back().side=4;}      // baskets hung from the vault
    }
    // One piece of ring, 1.5 degrees. x along the street, z outwards, y=0 the street.
    int piece(int v){
        const double L=2*pi*r.radius/r.bays,h=L/2+1.2;const int a=int(d.of(r.low,r.high+.99)),c=int(d.of(r.low,r.high+.99)),lowerA=3+v%2,lowerC=3+(v/2)%2;
        const double s=L/(16*wide);
        for(int e:{-1,1}){                                               // e=1 outer side
            const int n=e>0?a:c,m=e>0?lowerA:lowerC;const double turn=e>0?pi:0;
            const int f=front(n),g=front(m),in=front(std::min(n,6),true,true);const auto fit=[&](double z){return 1+z/r.radius;};
            b.place(f,{(e>0?L/2:-L/2)*fit(e*52.),0,e*52.},turn,s*fit(e*52.));                        // looks at the clouds
            b.place(g,{(e>0?L/2:-L/2)*fit(e*66.),-4.*m,e*66.},turn,s*fit(e*66.));                    // lower storeys stand further out
            b.place(rail,{-L/2*fit(e*65.6),0,e*65.6},0,s*fit(e*65.6));
            b.place(in,{(e>0?-L/2:L/2)*fit(e*22.),0,e*22.},e>0?0:pi,s*fit(e*22.));                     // looks at the street
            b.box(-h,h,0,4*n,e>0?27:-47,e>0?47:-27,r.wall);b.box(-h,h,-4*m,0,e>0?20:-61,e>0?61:-20,r.wall);
            b.box(-h,h,-.5,0,e>0?50:-66,e>0?66:-50,Pave);
            b.box(-h,h,4*n-.4,4*n,e>0?22:-52,e>0?52:-22,r.wall);
            if(n>7){const double x=d.of(-24,14),w=d.of(12,30);const double top_=4*n+d.of(5,16);b.box(x,x+w,4*n,top_,e>0?30:-46,e>0?46:-30,r.trim);openBlock(x,x+w,4*n,top_,e>0?30:-46,e>0?46:-30,4,3.6,24000u+unsigned(v*8+e+1)*4);b.drum(x+w/2,e*38,4*n,4*n+d.of(16,34),1.1,1.1,r.frame);}
        }
        b.box(-h,h,-14,0,-22,22,Pave);
        if(!r.glassRibs)for(int i=0;i<16;++i){const double x=L*(i+.5)/16-L/2;hoop(x,24,22,i%4?.5:1.1,i%4?.35:.9,r.trim);}      // ribs of the glazed vault over the street
        if(!r.glassRibs)for(int i=1;i<8;++i){const double q=pi*i/8;b.rod({-h,24+21.7*std::sin(q),21.7*std::cos(q)},{h,24+21.7*std::sin(q),21.7*std::cos(q)},.09,r.frame);}
        for(int i=0;i<2;++i){const double x=L*(i+.5)/2-L/2;b.drum(x,0,45.6,48.4,1.5,1.5,r.trim);b.drum(x,0,48.4,48.8,2.3,2.3,r.frame);}      // vents at the crown: hydrogen that leaks in rises there and leaves
        for(int i=0;i<4;++i){const double x=L*(i+.5)/4-L/2;for(int e:{-1,1}){b.drum(x,e*12.,0,.12,.2,.2,r.frame);b.drum(x,e*12.,.12,.55,.13,.13,r.frame);b.rod({x,.4,e*12.},{x,4.62,e*12.},.065,r.frame);b.rod({x,4.6,e*12.},{x,4.8,e*12.},.04,r.frame);for(int q=0;q<3;++q){const double u=2*pi*q/3+.5,cx=std::cos(u),cz=std::sin(u);b.rod({x+.03*cx,4.7,e*12.+.03*cz},{x+.40*cx,5.09,e*12.+.40*cz},.013,r.frame);}Houses2::hood(b,{x,5.12,e*12.},.2,r.frame);}}
        current=counted?-1:v;street(v,L,h);row(v,L);current=-1;
        for(int k=0;k<3;++k)for(int e:{-1,1}){                                // terraces step down and out, each with its own fronts, lamps and railing
            const double z=e*(100.+34*k),y=-12.-20*k-(e<0?6:0);const int n=4+(v+k+(e>0))%3;const int f=front(n);const double c1=1+z/r.radius,H=(L/2+.05)*(1+(e>0?z+.5:z+40)/r.radius);b.place(f,{(e>0?L/2:-L/2)*c1,y-4.*n,z},e>0?pi:0,s*c1);const double m0=z-e*GlassAway;for(int i=0;i<3;++i){const double x0=-H+.6+2*H*i/3,x1=-H-.6+2*H*(i+1)/3;b.box(x0,x1,y,y+.55,m0-2.6,m0+2.6,i%2?r.trim:int(Timber));b.bed(x0+.1,x1-.1,y+.5,m0-2.5,m0+2.5,(v+k+i)%3?.65:.45,4.6,.5,.8);}b.box(-H,H,y,y+.7,m0-GlassHalf-.1,m0-GlassHalf+.1,r.trim);b.box(-H,H,y,y+.7,m0+GlassHalf-.1,m0+GlassHalf+.1,r.trim);
            for(int i=0;i<16;++i){Solid& q=b.put(Arch,{H*(2*(i+.5)/16-1),y+.5+GlassHalf/2,m0},{GlassHalf+.08,GlassHalf/2+.04,.06},i%4?r.frame:r.trim,pi/2);const double a=(GlassHalf-.08)/(GlassHalf+.08),w[8]={0,-1,a,2*a,0,-1,1,2};std::copy(w,w+8,q.s);}      // hoops of the glasshouse; its glass is a form of its own
            b.box(-H,H,y-4.*n,y,e>0?z-40:z+4.5,e>0?z-4.5:z+40,r.wall);b.box(-H,H,y-.5,y,e>0?z-38:z,e>0?z:z+38,Pave);b.place(rail,{-L/2*c1,y,z-e*.5},0,s*c1);b.box(-H,H,y-4.*n-9,y-4.*n,e>0?z-60:z+3,e>0?z-3:z+60,r.wall);
            for(int i=0;i<4;++i){const double x=L*(i+.5)/4-L/2;b.rod({x,y,z-e*3.},{x,y+4.6,z-e*3.},.08,r.frame);b.put(Oval,{x,y+4.8,z-e*3.},{.4,.4,.4},Lamp);}
            // Life on the terrace: a line of small lanterns along the rail, washing between posts, tables; it is never the same on two terraces.
            const double rim_=z-e*1.1;P before{};for(int i=0;i<=11;++i){const double x=-H+2*H*i/11;const P now{x,y+3.1,rim_};b.rod({x,y,rim_},now,.035,r.frame);if(i){const P m=(before+now)*.5-P{0,.55,0};b.tube(before,m,now,.012,Dark);b.put(Oval,m-P{0,.02,0},{.16,.20,.16},Lamp);}before=now;}
            for(int i=0;i<2;++i)if(d.odds(.55)){const double x0=d.of(-H+3,H-16),w=d.of(7,13),zz=z-e*d.of(4.6,8);for(double q:{x0,x0+w})b.rod({q,y,zz},{q,y+2.5,zz},.045,Timber);b.rod({x0,y+2.35,zz},{x0+w,y+2.35,zz},.01,Dark);const int cl[7]={White,Cloth,Indigo,Rose,Wool,Saffron,White};for(double x=x0+.3;x<x0+w-.8;){const double c=d.of(.35,1.5),l=d.of(.5,1.6);Solid& s_=b.put(Box,{x+c/2,y+2.33-l/2,zz},{c/2,l/2,.012},cl[int(d.of(0,6.99))]);const double a=d.of(-.05,.28);s_.v=P{0,std::cos(a),std::sin(a)};s_.u={1,0,0};s_.w=s_.u.cross(s_.v);x+=c+d.of(.05,.5);}}
            if(d.odds(.6))for(int i=0;i<3;++i){const double x=d.of(-H+3,H-3),zz=z-e*d.of(2.2,3.6);b.drum(x,zz,y+.72,y+.76,.42,.42,Timber);b.drum(x,zz,y,y+.72,.05,.05,r.frame);for(int g:{-1,1})b.box(x+g*.75-.2,x+g*.75+.2,y+.42,y+.46,zz-.2,zz+.2,Timber);}
        }
        if(v%2==0)for(int e:{-1,1}){const int f=front(7+v);b.place(f,{e>0?L*.275:-L*.275,4.*std::min(e>0?a:c,9),e*46.},e>0?pi:0,s*.55,1,1);b.box(-L*.275,L*.275,0,4*std::min(e>0?a:c,9)+4.*(7+v),e>0?28:-42.5,e>0?42.5:-28,r.wall);const double x_=L*.275,y_=4.*(e>0?a:c),top_=4*std::min(e>0?a:c,9)+4.*(7+v);const unsigned own=5000u+unsigned(v*8+e);openWall({0,y_,e*28.},e>0?0:1,2*x_-.6,top_-y_,4,3.4,own*4);for(int q:{-1,1})openWall({q*x_,y_,e*35.2},q<0?2:3,14,top_-y_,4,3.2,own*4+2+unsigned(q>0));}      // towers on the ridge
        // Keel: two rows of arches carry the street, closed above, open to the clouds below.
        const int arches=r.arches;const double w=L/arches;for(int e:{-1,1})for(int i=0;i<arches;++i)b.arch(-L/2+w*(i+.5),e*52,-150,-60,w/2+.05,16,w/2-3.6,62,Kit::Pointed,r.wall);
        for(int i=0;i<arches;++i)b.loft(-200,-150,{-L/2+w*i,0,2.4,16,0},{-L/2+w*i,0,3.6,68,0},r.wall);
        return add();
    }
    // A stretch of street nobody has lived in since its balloon was lost: party walls, open floors, bare arches, no lamps.
    int ruin(){
        const Aside aside(*this);const double L=2*pi*r.radius/r.bays,h=L/2+1.2;b.box(-h,h,-14,0,-22,22,Pave);for(int e:{-1,1})b.box(-h,h,-14,-.5,e>0?20:-61,e>0?61:-20,r.wall);
        for(int i=0;i<16;++i)if(d.odds(.7)){const double x=L*(i+.5)/16-L/2;hoop(x,24,22,i%4?.5:1.1,i%4?.35:.9,Rust);}
        for(int e:{-1,1}){double x=-L/2;while(x<L/2-3){const double w=d.of(8,15),x1=std::min(L/2,x+w);const int n=int(d.of(1,r.low+1.99));for(int j=0;j<n;++j){const double cut=j<n-2?0:d.of(0,.6);b.box(x,x+.7,4*j,4*j+(j==n-1?d.of(1,3.6):4),e>0?24+cut*9:-50,e>0?50:-24-cut*9,Ashlar);if(d.odds(.72)){const auto draw9_=x1-(j==n-1?d.of(0,w*.6):0);const auto draw8_=e>0?50-d.of(0,8):-24-cut*12;b.box(x,draw9_,4*j-.25,4*j,e>0?24+cut*12:-50,draw8_,r.wall);}}
                if(d.odds(.5))for(int q=0;q<7;++q){const double s=d.of(.4,1.6);const P draw11_{x+d.of(1,w-1),s*.5,e*d.of(21,28)};const auto draw10_=d.of(0,3);Solid& g=b.put(Box,draw11_,{s,s*.6,s*.7},Ashlar,draw10_);(void)g;}x=x1;}}
        const int arches=r.arches;const double w=L/arches;for(int e:{-1,1})for(int i=0;i<arches;++i)b.arch(-L/2+w*(i+.5),e*52,-150,-60,w/2+.05,16,w/2-3.6,62,Kit::Pointed,r.wall);for(int e:{-1,1})b.box(-h,h,-60,-14,e>0?40:-61,e>0?61:-40,r.wall);
        for(int i=0;i<9;++i){const double x=d.of(-L/2,L/2),e=d.odds(.5)?1:-1;const P draw13_{x+d.of(-4,4),-14-d.of(8,30),e*62.};const P draw12_{x+d.of(-6,6),-14-d.of(30,60),e*61.5};b.tube({x,-14,e*61.},draw13_,draw12_,.18,Dark);}return add();
    }
    // Round fronts for towers: R, one storey, stored once per radius.
    bool wideRing_(int j,int v,int use)const{return j==0||use==1||((unsigned(j)*2654435761u>>13)+unsigned(v)*5u+unsigned(district_+1)*3u)%2u;}
    int round(double R){
        int& at=rounds[int(R)];if(at)return at;const Aside aside(*this);const int n=std::max(8,int(std::lround(2*pi*R/wide)));const double s=2*pi*R/n/wide;
        const int kind=int(d.of(0,1.99));for(int i=0;i<n;++i){const double q=2*pi*i/n;const auto draw15_=bay[d.odds(.1)?2:kind];const auto draw14_=unsigned(d.next());b.place(draw15_,polar(q+pi/n,R*std::cos(pi/n),0)+P{std::cos(q+pi/n),0,-std::sin(q+pi/n)}*(s*wide/2),q+pi/n+pi,s,1,1,draw14_);}
        b.drum(0,0,0,4,R-3.6,R-3.6,r.wall);return at=add();
    }
    // Where an envelope holds the ring: a pylon above, a hanging goblet with docks below.
    int anchor(int v=0){                                                       // v 0..3: walls, covers and patina of the quarter it stands in
        const Record keep=r;struct Back{Record& r;const Record& k;~Back(){r=k;}} back{r,keep};if(v==1){r.wall=Pale;r.trim=Copper;}if(v==2){r.wall=Brick;r.trim=Sage;}if(v==3){r.wall=Ochre;r.trim=Bronze;}
        const auto stack=[&](double y,double R,int n){for(int j=0;j<n;++j)b.place(round(R),{0,y+4*j,0},.13*j,1,1,1,unsigned(d.next()));b.ring(0,0,y+4*n,y+4*n+1.3,R+.8,R+.8,R*.98,r.trim);};
        for(int e:{-1,1}){b.box(-44,44,-60,58,e>0?22.5:-84,e>0?84:-22.5,r.wall);b.loft(58,150,{0,e*56.,44,28,6},{0,e*46.,34,24,6},r.wall);}      // two legs, the street runs between them
        if(openWalls()){const unsigned own=26000u+unsigned(v)*64;const double foot=4.*r.high+6;for(int e:{-1,1}){const unsigned s=own+unsigned(e+1)*8;
            openWall({0,-58,e*84.},e>0?1:0,76,114,4.3,4.6,s);openWall({0,5,e*22.5},e>0?0:1,76,51,4.3,4.6,s+1);
            openWall({0,60,e*84.},e>0?1:0,74,86,4.3,4.6,s+2,-14/92.,-20/92.);
            for(int q:{-1,1}){openWall({q*44.,foot,e*53.},q<0?2:3,50,56-foot,4.3,4.6,s+3+unsigned(q>0));openWall({q*44.,60,e*56.},q<0?2:3,44,86,4.3,4.6,s+5+unsigned(q>0),-10/92.,-8/92.);}}
            for(int q:{-1,1}){openWall({0,192,q*58.},q>0?1:0,48,66,4.3,4.6,own+40+unsigned(q>0),-18/72.,4/72.);openWall({q*34.,192,0},q<0?2:3,96,66,4.3,4.6,own+42+unsigned(q>0),6/72.,-44/72.);}
            openBlock(-60,60,-194,-64,-88,88,4.6,5.2,own+48);}
        b.arch(0,0,30,104,64,43,22.4,38,Kit::Pointed,r.wall,pi/2);b.arch(0,0,104,190,60,32,30,56,Kit::Pointed,r.wall,pi/2);
        b.loft(190,262,{0,0,34,58,10},{0,0,40,40,14},r.wall);stack(262,46,22);b.flare(0,0,351,382,30,52,52,false,r.wall);b.ring(0,0,382,386,54,54,22,r.trim);b.dome(0,0,382,412,36,30,3,v%2?int(Copper):int(Sage));
        if(r.ribs)for(int e:{-1,1})for(int k:{-1,1})b.arch(k*72,e*50,-10,150,30,8,20,66,Kit::Pointed,r.wall);
        b.loft(-300,-200,{0,0,74,74,74},{0,0,150,150,150},r.wall);plated(-299,-201,74.6,149.6,r.wall);b.box(-60,60,-200,-58,-88,88,r.wall);stack(-300-4*2*r.stem,74,2*r.stem);
        double y=-300-8*r.stem;b.ring(0,0,y-10,y,104,104,52,r.trim);b.loft(y-70,y-10,{0,0,46,46,46},{0,0,92,92,92},r.wall);plated(y-69,y-11,46.5,91.5,v%2?int(Copper):r.wall);y-=70;stack(y-8*r.stem,46,2*r.stem);y-=8*r.stem;
        for(int i=0;i<r.docks;++i){                                             // dock decks: open rings on brackets, ships hang below; the largest takes a freighter of 200 m
            const double R=300-70.*i,z=y-60-95.*i;b.ring(0,0,z,z+7,R,R,26,r.trim);b.ring(0,0,z-9,z,R-6,R-6,12,r.wall);b.ring(0,0,z+7,z+8.1,R-.2,R-.2,.2,r.frame);b.drum(0,0,z-20,z+30,34,34,r.wall);
            for(int j=0;j<12;++j){const double q=2*pi*(j+.5*i)/12;const P u{std::sin(q),0,std::cos(q)};b.tube(u*20+P{0,z-62,0},u*(R*.55)+P{0,z-34,0},u*(R-14)+P{0,z-4,0},3.2,r.wall);b.rod(u*20+P{0,z+3,0},u*(R-20)+P{0,z+3,0},2.6,r.trim);b.put(Oval,u*(R-3)+P{0,z+11,0},{1,1,1},Lamp);b.put(Oval,u*(R-20)+P{0,z-10.5,0},{1.4,1.4,1.4},Lamp);}
            for(int j=0;j<72;++j){const double q=2*pi*(j+.5)/72;const P u{std::sin(q),0,std::cos(q)};b.rod(u*(R-.4)+P{0,z+7,0},u*(R-.4)+P{0,z+9.4,0},.06,r.frame);b.put(Oval,u*(R-.4)+P{0,z+9.65,0},{.30,.36,.30},Lamp);if(j%3==0)b.put(Oval,u*(R+.3)+P{0,z-1.5,0},{.45,.45,.45},Lamp);}      // lanterns round the deck, and under its edge for the ships
        }
        const double end=y-60-95.*r.docks;b.loft(end,y,{0,0,9,9,3},{0,0,34,34,11},r.wall);b.drum(0,0,end-160,end,2.4,2.4,r.frame);b.put(Oval,{0,end-163,0},{4,4,4},Lamp);
        return add();
    }
    // An envelope as a built thing. Gores are flat ellipsoids through the axis; the skin's lengths, seams and patches are material 61 (a2716aafb23dbe1df), which runs round the part's own axis.
    // kind 0 round, 1 pear (bulb over a long neck), 2 three tiers. slack: half empty, deep folds, gores being changed from hung stages.
    static constexpr int Skin61=61;
    double girth(int kind,double y,bool slack)const{                          // radius of the crests at height y
        const auto e=[&](double R,double T,double c){const double q=(y-c)/T;return q*q<1?R*std::sqrt(1-q*q):0.;};const double k=slack?.86:1,B=r.bag*k,T=r.tall;
        if(kind==1)return std::max(e(B*.93,T*.68,T*.32),e(B*.60,T*.95,-T*.05));if(kind==2)return std::max({e(B*.80,T*.46,T*.54),e(B,T*.50,0),e(B*.82,T*.46,-T*.54)});return e(B,T,0);
    }
    void onCrest(int kind,bool slack,int n,int k,double y,P half,int m){                 // a flat cushion on crest k (0..2n-1) of an envelope, following its curve
        const double q=pi*k/n,R=girth(kind,y,slack),lean=(girth(kind,y+4,slack)-girth(kind,y-4,slack))/8;if(R<90||std::abs(lean)>3)return;const P u{std::cos(q),0,-std::sin(q)},v=(P{0,1,0}+u*lean).unit(),w=P{u.z,0,-u.x},o=v.cross(w)*(v.cross(w).dot(u)>0?1.:-1.);
        Solid& s=b.put(Oval,u*R+P{0,y,0}-o*(half.x*.35),half,m);s.u=o;s.v=v;s.w=o.cross(v);
    }
    // The sign of a quarter, one crest wide and five high per stroke, so that ships know a balloon from 20 km: peaks, weave, wave, bars.
    std::map<int,int> signs_;
    int sign(int kind,int quarter){
        int& at=signs_[kind*4+quarter];if(at)return at;const Aside aside(*this);const int n=kind==1?r.gores-4:kind==2?r.gores+4:r.gores;const double T=r.tall,c=kind==1?T*.32:0,h=T*.055;const int ink[4]={Indigo,Dark,Olive,Copper};
        for(int k=0;k<2*n;++k)for(int row=0;row<5;++row){const int w=int(std::lround(2+2*std::sin(k*pi/4)));const bool on=quarter==0?row==std::abs(k%8-4):quarter==1?(k+row)%2==0&&k%12<8:quarter==2?row==w:(row%2==0&&k%7<5);if(on)onCrest(kind,false,n,k,c+(row-2)*2.1*h,{2.4,h,r.bag*2.1/n*.13+3},quarter==0&&row==4?int(Saffron):ink[quarter]);}
        return at=add();
    }
    int glider(int v){                                                          // 9 m of cloth on a spar, a pilot in a sling
        const Aside aside(*this);const int c=v==0?Saffron:v==1?White:Indigo;for(int e:{-1,1}){Solid& w=b.put(Box,{e*2.3,.25,.4},{2.35,.02,.75},e>0||v?c:int(White));w.u=P{1.*e,.12,-.28}.unit();w.w=P{0,0,1};w.v=w.w.cross(w.u).unit();w.w=w.u.cross(w.v);b.rod({0,0,-.4},{e*4.6,.55,.7},.03,r.frame);}b.rod({0,0,-.9},{0,0,1.6},.03,r.frame);b.put(Oval,{0,-.7,.3},{.2,.2,.85},Coat);b.rod({0,0,0},{0,-.7,0},.015,Dark);return add();
    }
    int envelope(int kind,bool slack){
        const double B=r.bag*(slack?.86:1),T=r.tall;struct Body{double R,T,c;};std::vector<Body> body;if(kind==1)body={{B*.93,T*.68,T*.32},{B*.60,T*.95,-T*.05}};else if(kind==2)body={{B*.80,T*.46,T*.54},{B,T*.50,0},{B*.82,T*.46,-T*.54}};else body={{B,T,0}};
        const int n=kind==1?r.gores-4:kind==2?r.gores+4:r.gores;std::vector<int> mat;while(int(mat.size())<n){const double q=d.of(0,1);const int m=q<.50?Skin61:q<.62?int(Pale):q<.72?int(Ochre):q<.81?int(Sage):q<.90?int(Wool):q<.96?int(Cloth):int(Rose);for(int j=1+int(d.of(0,3.2));j>0&&int(mat.size())<n;--j)mat.push_back(m);}      // cloth is renewed gore by gore, one to four at a time, in what the looms had that year
        for(const Body& q:body)for(int i=0;i<n;++i)b.put(Oval,{0,q.c,0},{q.R*(slack?d.of(.90,1):1),q.T,q.R*(slack?1.15:2.27)/n},slack&&i%5==2?int(White):mat[size_t(i)],pi*i/n);
        // Mends: cushions of newer or older cloth, laced over tears on the crests, most of them low down where the wind chafes.
        for(int i=0;i<130;++i){const int k=int(d.of(0,2*n-.01));const double y=T*(-.78+1.45*std::pow(d.of(0,1),1.5));const int cl[7]={Cloth,Wool,Ochre,Pale,Olive,Sage,White};const P draw17_{1.9,d.of(7,26),d.of(4,8.6)};const auto draw16_=d.odds(.04)?int(Rose):cl[int(d.of(0,6.99))];onCrest(kind,slack,n,k,y,draw17_,draw16_);}
        if(slack)b.put(Oval,{0,T*.25,0},{B*.80,T*.72,B*.80},Skin61);                                         // what gas is left stands in the crown
        for(const Body& q:body)for(int i=0;i<n;++i){const double R=within(q.R,q.R*2.27/n,n);b.put(Oval,{0,q.c,0},{R*1.012,q.T*1.004,1.1},r.frame,pi*(i+.5)/n);}      // load tapes standing in the valleys
        for(int i=-7;i<8;++i){const double y=T*i/8.2,R=girth(kind,y,slack);if(R<120)continue;const bool walk=i==0||i==4||i==-4;b.ring(0,0,y-(walk?7:.9),y+(walk?1:.9),R+(walk?11:2),R+(walk?11:2),walk?26:3,walk?r.trim:r.frame);
            if(!walk)continue;b.ring(0,0,y+1,y+2.1,R+10.7,R+10.7,.15,r.frame);const int lamps=i?12:24;for(int k=0;k<lamps;++k){const double q=2*pi*(k+.5)/lamps;const P u{std::sin(q),0,std::cos(q)};b.rod(u*(R+10)+P{0,y,0},u*(R+10)+P{0,y+5,0},.12,r.frame);b.put(Oval,u*(R+10)+P{0,y+5.3,0},{.6,.6,.6},Lamp);}
            for(int k=0;k<n;++k){const double q=pi*(2*k+1)/n+pi/2;const P u{std::cos(q),0,-std::sin(q)};b.rod(u*(R*.80)+P{0,y-3,0},u*(R+8)+P{0,y-3,0},.9,r.trim);}}      // hoops of the net; walks on brackets out of the valleys
        for(int k=0;k<n;k+=std::max(1,n/5)){const double q=pi*k/n;for(int e:{-1,1}){if(e<0&&k%2)continue;const P u{std::cos(q)*e,0,-std::sin(q)*e};P last;for(int i=0;i<=22;++i){const double y=T*(-.86+1.8*i/22);const P now=u*(girth(kind,y,slack)+3.)+P{0,y,0};if(i)b.rod(last,now,1.1,r.trim);last=now;}      // ladders in cages up the crests
            for(double h:{-.5,.18,.62}){const double y=T*(h+d.of(-.05,.05)),R=girth(kind,y,slack);b.rod(u*(R-6)+P{0,y,0},u*(R+4)+P{0,y,0},11,r.trim);b.rod(u*(R+3)+P{0,y,0},u*(R+4.6)+P{0,y,0},8.6,Copper);}}}      // hatches
        const double E=girth(kind,0,slack);if(!slack)for(int k=0;k<4;++k){const double q=pi/2*k+pi/4;const P u{std::sin(q),0,std::cos(q)},side{u.z,0,-u.x};const P a=u*(E+10)+P{0,-150,0},c=u*(E+10)+P{0,190,0},o=u*(E+270)+P{0,-60,0};
            b.rod(u*(E+10)+P{0,-165,0},u*(E+10)+P{0,215,0},3,r.trim);b.rod(u*(E+10)+P{0,-60,0},o,2.4,r.trim);for(int i=0;i<7;++i){const double x0=14+i*36,top=200-22.*i,low=-60-13.*(6-i);const double turn=.10*i;for(int s=0;s<2;++s){Solid& w=b.put(Box,u*(E+x0+17)+side*(turn*9)+P{0,s?(top+60)/2-60+(top+60)*.0:(low-60)/2,0},{17.4,s?(top+60)/2-1:std::max(2.,(-60-low)/2-1),.35},(i+k)%5==1?int(Saffron):(i*3+k)%7==2?int(Cloth):int(Wool));w.u=(u*std::cos(turn)+side*std::sin(turn)).unit();w.v={0,1,0};w.w=w.u.cross(w.v);w.s[1]=1;w.s[2]=.03;w.s[3]=.1;}b.rod(u*(E+x0+35)+side*(turn*9)+P{0,low,0},u*(E+x0+35)+side*(turn*9)+P{0,top-10,0},.7,r.frame);}
            b.rod(c+P{0,20,0},o,.6,r.frame);b.rod(a,o,.6,r.frame);}      // steering sails: strips between battens
        else for(int k=0;k<5;++k){const double q=pi*(5.*k+2)/n+pi/2,y=T*(.1-.17*k);const P u{std::cos(q),0,-std::sin(q)};const double R=girth(kind,y,true)+16;Solid& w=b.put(Box,u*R+P{0,y,0},{46,1,9},Timber,std::atan2(u.x,u.z));(void)w;for(int e:{-1,1}){const P s{u.z*e,0,-u.x*e};b.rod(u*R+s*42+P{0,y,0},u*(girth(kind,T*.62,true)+12)+s*42+P{0,T*.62,0},.5,r.frame);b.rod(u*(R+8)+s*42+P{0,y+1,0},u*(R+8)+s*42+P{0,y+8,0},.3,r.frame);b.put(Oval,u*(R+8)+s*42+P{0,y+8.6,0},{.8,.8,.8},Lamp);}}      // riggers' stages before the new white gores
        b.ring(0,0,-T-60,-T-46,150,150,16,r.trim);b.ring(0,0,-T-190,-T-176,120,120,30,r.trim);
        for(int i=0;i<16;++i){const double q=2*pi*(i+.5)/16;const P u{std::sin(q),0,std::cos(q)};b.rod(u*146+P{0,-T-50,0},u*112+P{0,-T-180,0},2,r.frame);const double y=-T*.45;b.tube(u*(girth(kind,y,slack)*.93)+P{0,y,0},u*(girth(kind,-T*.8,slack)*.95+30)+P{0,-T*1.0,0},u*148+P{0,-T-50,0},2.2,r.frame);}
        b.ring(0,0,T-14,T+16,210,210,34,r.trim);b.dome(0,0,T-10,T+38,182,48,3,r.wall);
        for(int i=0;i<8;++i){const double q=2*pi*i/8;const P u{std::sin(q),0,std::cos(q)};b.drum(u.x*70,u.z*70,-T-176,-T-128,11,11,r.frame);b.put(Oval,u*70+P{0,-T-122,0},{8,14,8},Lamp);}
        return add();
    }
    int city(){
        small();bays(true);bays(false);things();std::vector<int> pieces;for(int v=0;v<12;++v)pieces.push_back(piece(v));counted=true;std::vector<int> fresh_;if(r.wear==2){const Record keep=r;r.low=13;r.high=19;r.wall=Sage;r.trim=Bronze;r.arches=std::max(2,r.arches/2);for(int v=0;v<6;++v)fresh_.push_back(piece(v));r=keep;}int bare[2]={0,0};if(r.wear==1)for(int& q:bare)q=ruin();const int post[4]={anchor(0),anchor(1),anchor(2),anchor(3)},bag[4]={envelope(0,false),envelope(1,false),envelope(2,false),envelope(0,true)};const int slack=int(d.of(0,r.bags-.01));
        const double L=r.radius;int last=-1;const int dead=(slack+r.bags/2)%r.bags,small_=(slack+r.bags/4)%r.bags;      // old: this balloon was lost and never replaced; that one by three small ones
        for(int i=0;i<r.bays;++i){int v;do v=int(d.of(0,11.99));while(v==last);last=v;const double q=2*pi*(i+.5)/r.bays;const double at=(i+.5)/r.bays*r.bags-dead;const double off=std::abs(at-r.bags*std::floor(at/r.bags+.5));const int part=r.wear==1&&off<.42?bare[i%2]:r.wear==2&&off<1.6?fresh_[size_t(i)%fresh_.size()]:pieces[size_t(v)];b.place(part,polar(q,L,0),q,1,1,1,unsigned(d.next()));
            static const char* const ask=std::getenv("PERI_RING_SEATS");double ex=0,ez=0;if(ask&&part==pieces[size_t(v)]&&std::sscanf(ask,"%lf,%lf",&ex,&ez)==2)for(const Seat& s:seats)if(s.piece==v){const P p=polar(q,L,0)+P{std::cos(q),0,-std::sin(q)}*s.x+P{std::sin(q),0,std::cos(q)}*s.z;if(std::hypot(p.x-ex,p.z-ez)<130)std::fprintf(stderr,"SEAT %s %.3f 0.000 %.3f %.4f\n",s.kind,p.x,p.z,q+s.turn);}}
        b.ring(0,0,-64,-58,L+96,L+96,192,r.trim);b.ring(0,0,-154,-150,L+70,L+70,36,r.trim);b.ring(0,0,-154,-150,L-34,L-34,36,r.trim);b.ring(0,0,-208,-198,L+18,L+18,36,r.trim);      // true circles tie the pieces
        for(int i=0;i<r.bags;++i){
            const double q=2*pi*i/r.bags;b.place(post[(i*4/r.bags+(i%3==2))%4],polar(q,L,0),q,1,1,1,unsigned(i));if(r.wear==1&&i==dead){for(int j=0;j<7;++j){const double s=2*pi*(j+.3)/7,l=d.of(60,240);const P u{std::sin(s),0,std::cos(s)},a=polar(q,L,388)+u*34;const auto draw19_=a+u*d.of(30,70)+P{0,d.of(-30,20),0};const auto draw18_=a+u*d.of(70,110)+P{0,-l,0};b.tube(a,draw19_,draw18_,1.2,r.frame);}continue;}
            if(r.wear==1&&i==small_){for(int j=0;j<3;++j){const double s=2*pi*j/3+.4;const P u{std::sin(s),0,std::cos(s)},c=polar(q,L,r.above*(.80+.09*j))+u*(r.bag*.52);b.place(bag[(j+1)%3],c,s,.46,.50,.46,unsigned(j+90));for(int g=0;g<6;++g){const double w=2*pi*g/6;const P o{std::sin(w),0,std::cos(w)};b.rod(c+P{0,-(r.tall+184)*.50,0}+o*50,polar(q,L,388)+o*34,1.3,r.frame);}}continue;}
            {const int kind=i==slack?3:(i*5+slack)%3;const double s=kind==3?1:d.of(.90,1.05);const double turn=q+d.of(0,.4);b.place(bag[kind],polar(q,L,r.above),turn,s,1,s,unsigned(i+50));if(kind<3&&i%3!=1){const int mark=sign(kind,i*4/r.bags);b.place(mark,polar(q,L,r.above),turn,s,1,s,1);}}if(i%2==0){const double w=q+pi/r.bags*d.of(.6,1.4);b.place(car,polar(w,L+7.3,0),w,1,1,1,unsigned(i));}
            for(int j=0;j<16;++j){const double s=2*pi*(j+.5)/16;const P u{std::sin(s),0,std::cos(s)};b.rod(polar(q,L,r.above-r.tall-184)+u*108,polar(q,L,388)+u*34,1.7,r.frame);}
            for(int e:{-1,1}){const double s=q+e*2*pi/r.bags*.25;b.rod(polar(q,L,r.above-r.tall-184)+polar(q+e*pi/2,108,0),polar(s,L,45.9),1.7,r.frame);}
            if(!r.spokes)continue;b.rod(polar(q,L-40,-62),polar(q,L-40,196),2.4,r.trim);b.rod(polar(q,L-40,-20),polar(q,420,-60),1.4,r.frame);b.rod(polar(q,L-40,100),polar(q,420,20),1.4,r.frame);      // spokes keep it round
        }
        if(r.spokes)b.ring(0,0,-70,30,430,430,60,r.trim);
        // Traffic: ferries from post to post and up to the walks, gliders in the lift over the sunny terraces.
        for(int i=0;i<r.bags*2;++i){const double q=2*pi*(i*.5+d.of(.1,.9))/r.bags,R=L+d.of(-1,1)*d.of(180,900),y=d.odds(.5)?d.of(-260,60):d.of(300,r.above+100);b.shuttle(polar(q,R,y),q+pi/2+d.of(-.3,.3)+(d.odds(.5)?pi:0));}
        int kite[3];for(int v=0;v<3;++v)kite[v]=glider(v);for(int i=0;i<190;++i){const double c=2*pi*int(d.of(0,11.99))/12+.3,q=c+d.of(-.07,.07);const auto draw23_=L+d.of(110,420);const auto draw22_=d.of(-40,240);const auto draw21_=polar(q,draw23_,draw22_);const auto draw20_=d.of(0,2*pi);b.place(kite[i%3],draw21_,draw20_,1,1,1,unsigned(i));}
        shadeCity();return add();
    }
    static double within(double a,double b,int n){const double q=pi/(2*n);return 1/std::sqrt(std::cos(q)*std::cos(q)/(a*a)+std::sin(q)*std::sin(q)/(b*b));}      // n flat ellipsoids through one axis: the round one that lies wholly inside them
    void shadeCity(){
        const double L=r.radius,low=4.*r.low,high=4.*r.high;const auto ring=[&](const char* n,double in,double out,double y0,double y1){shades.push_back({Shade::Ring,n,{0,(y0+y1)/2,0},{in,(y1-y0)/2,out}});};
        ring("street",L-61,L+61,-12,0);ring("houses outside",L+22,L+52,0,low);ring("houses inside",L-52,L-22,0,low);ring("upper storeys outside",L+22,L+52,low,high+8);ring("upper storeys inside",L-52,L-22,low,high+8);
        for(int k=0;k<3;++k){const double y=-12.-20*k,z=100.+34*k;ring("terrace outside",L+z-40,L+z,y-25,y);ring("terrace inside",L-z,L-z+40,y-31,y-6);}
        ring("tie plate",L-96,L+96,-64,-58);ring("keel arches",L-68,L+68,-150,-64);
        for(int i=0;i<r.bags;++i){
            const double q=2*pi*i/r.bags;const auto post=[&](const char* n,double R,double y0,double y1,double in=0){shades.push_back({Shade::Ring,n,polar(q,L,(y0+y1)/2),{in,(y1-y0)/2,R}});};const double R=within(r.bag,r.bag*2.27/r.gores,r.gores);
            shades.push_back({Shade::Ball,"envelope",polar(q,L,r.above),{R,r.tall,R}});shades.push_back({Shade::Ball,"envelope rim",polar(q,L,r.above),{r.bag*.985,r.tall*.985,r.bag*.985}});
            shades.push_back({Shade::Beam,"gate",polar(q,L,45),{44,105,84},q});post("tower",46,190,382);post("goblet",74,-300-8*r.stem,-200);post("goblet neck",68,-370-8*r.stem,-300-8*r.stem);const double y=-370-8.*r.stem,end=y-8*r.stem;post("lower goblet",46,end,y);
            for(int k=0;k<r.docks;++k){const double z=end-60-95.*k;post("dock deck",300-70.*k,z-9,z+7,20);}
        }
    }

    // ---- the deep mast: hangs from its own lens of hot gas, 4.4 km wide; arms on cables; lifts of 4 km; gas ships at the foot. y=0: underside of the lens.
    // An open floor below a hung house: posts, boards, rails, washing, pots, a lamp and somebody at home.
    static unsigned seed_of_(){return 5u;}
    void loggia_(double x0,double x1,double top,double D,int wall,Dice& g){
        const double y=top-3.3,w=x1-x0;if(w<5)return;b.box(x0,x1,y-.35,y,-D+.4,D-.4,Timber);b.box(x0-.1,x1+.1,y-.6,y-.35,-D+.2,D-.2,wall);
        for(int e:{-1,1}){const double z=e*(D-.6);for(double x:{x0+.25,(x0+x1)/2,x1-.25})b.rod({x,y-.3,z},{x,top+.1,z},.16,Timber);b.rod({x0,y+1.05,z},{x1,y+1.05,z},.045,r.frame);const int n=std::max(4,int(w/.35));for(int i=1;i<n;++i)b.rod({x0+w*i/n,y,z},{x0+w*i/n,y+1.05,z},.018,r.frame);
            if(g.odds(.6)){const Dice keep=d;washing_(x0+.6,x1-.6,y+2.7,e*(D-1.2));d=keep;}
            for(double x=x0+.6;x<x1-.5;x+=g.of(.8,2.6)){b.drum(x,e*(D-1.),y,y+.36,.2,.24,Clay);}}
        for(double x:{x0+.1,x1-.1}){b.rod({x,y+1.05,-D+.6},{x,y+1.05,D-.6},.045,r.frame);for(double z=-D+1.;z<D-.6;z+=.4)b.rod({x,y,z},{x,y+1.05,z},.018,r.frame);}
        b.rod({(x0+x1)/2,top,0},{(x0+x1)/2,top-.7,0},.03,Dark);b.put(Oval,{(x0+x1)/2,top-.95,0},{.24,.28,.24},Lamp);
        b.box(x0+1,x0+2.6,y+.72,y+.8,-1.,1.,Timber);for(double a:{x0+1.15,x0+2.45})for(double c:{-.85,.85})b.rod({a,y,c},{a,y+.72,c},.04,Timber);
        if(g.odds(.7))person({x0+3.4,y,g.of(-1.5,1.5)},g.of(0,6.28),int(g.of(1,6.99)));if(g.odds(.5))person({x1-1.6,y,D-1.5},0,1);
    }
    int hungHouse(int n,int bays){                                         // houses hung from an arm, grown side by side: every one its own width, depth and number of storeys, so the underside goes down in steps; top at 0
        const double L=bays*wide,x0=-L/2;const int kind=int(d.of(0,1.99));int was=-1,tall=-1;double px=x0;double lastLow=0;
        for(int i=0;i<bays;){
            int k=std::min(bays-i,int(d.of(2,4.99)));if(bays-i-k==1)++k;int m=0;do m=std::max(2,n+int(std::floor(d.of(-2.5,2.99))));while(m==tall);const double D=9+int(d.of(0,3.99))*1.5,xa=x0+i*wide,xb=xa+k*wide,xm=(xa+xb)/2;int set=0;do set=int(d.of(0,19.99));while(set==was);was=set;tall=m;
            Dice own_(unsigned(i*77+n*13+bays*5+(district_+1)*1009+seed_of_()));const double drawn_=own_.of(0,3.99);(void)drawn_;const int wall_=dressed_&&district_>=0?dressed(dressOf(set),int(Lime)):r.wall;
            for(int e:{-1,1}){int plain=d.odds(.5)?kind:1-kind,odd=int(d.of(0,k-.01));const int later=d.odds(.45)?1+int(d.of(0,m-.01)):m,own=dressOf(set),added=dressOf(int(d.of(0,19.99)));for(int j=0;j<m;++j){if(j==later||d.odds(.22))plain=1-plain;if(d.odds(.3))odd=int(d.of(0,k-.01));const int shut=d.odds(.28)?int(d.of(0,k-.01)):-1;if(j==later)b.box(xa,xb,-4.*j-.25,-4.*j+.2,e>0?D-.4:-D-.6,e>0?D+.6:-D+.4,r.trim);for(int q=0;q<k;++q){
                    if(q==shut){const double u=xa+q*wide,y=-4.*(j+1),z0=e>0?D-3.5:-D;b.box(u,u+wide,y,y+4,z0,z0+3.5,wall_);if(d.odds(.5))b.box(u+wide*.3,u+wide*.7,y+1.2,y+2.5,e>0?D-.02:-D-.12,e>0?D+.12:-D+.02,Dark);continue;}      // a wall without a window: stairs, baths, stores
                    b.place(bay[q==odd?2:plain],{e>0?xb-q*wide:xa+q*wide,-4.*(j+1),e*D},e>0?pi:0,1,1,1,unsigned(d.next()));b.copies.back().dress=j>=later?added:own;}}
                for(int j=1;j<m;++j)if(d.odds(.38)){                                 // balconies on brackets, some closed in, washing and pots on others
                    const int q=int(d.of(0,k-.01)),w=1+int(d.odds(.4)&&q+1<k);const double u=xa+q*wide+.3,v=xa+(q+w)*wide-.3,y=-4.*(j+1),z0=e*D,z1=e*(D+1.7),lo=std::min(z0,z1),hi=std::max(z0,z1);b.box(u,v,y-.18,y,lo,hi,r.trim);for(double c:{u+.3,v-.3})b.rod({c,y-1.4,e*D},{c,y-.1,e*(D+1.5)},.08,r.frame);
                    b.box(u,v,y+1.02,y+1.1,e>0?hi-.07:lo,e>0?hi:lo+.07,r.frame);for(double c=u;c<=v+.01;c+=(v-u)/12)b.rod({c,y,z1-e*.035},{c,y+1.05,z1-e*.035},.018,r.frame);
                    if(d.odds(.3)){b.box(u,v,y+1.1,y+2.9,e>0?hi-.12:lo+.02,e>0?hi-.02:lo+.12,Pane);for(double c=u;c<=v+.01;c+=(v-u)/4)b.box(c-.04,c+.04,y,y+3,e>0?hi-.16:lo-.01,e>0?hi+.01:lo+.16,r.frame);b.box(u,v,y+2.9,y+3.05,lo,hi,Copper);}
                    else if(d.odds(.5)){const int cl[4]={Cloth,Indigo,Saffron,Wool};b.rod({u,y+2.6,z1-e*.3},{v,y+2.6,z1-e*.3},.012,Dark);for(double c=u+.3;c<v-1;c+=d.of(.8,1.4)){const auto draw26_=c+d.of(.5,.9);const auto draw25_=d.of(.8,1.5);const auto draw24_=cl[int(d.of(0,3.99))];cloth(c,draw26_,y+2.6,z1-e*.3,draw25_,draw24_);}}
                    else for(double c=u+.4;c<v-.4;c+=d.of(.7,1.3)){b.drum(c,z1-e*.35,y,y+.35,.2,.2,Clay);b.put(Oval,{c,y+.55,z1-e*.35},{.26,.28,.26},Olive);}}}
            b.box(xa+.02,xb-.02,-4.*m,0,-D+3.5,D-3.5,wall_);const double p=d.of(.5,1.1);for(double c:{xa,xb})b.box(c-p/2,c+p/2,-4.*m-d.of(.6,2.2),2.4,-D-.5,D+.5,dressed_?wall_:int(Ashlar));      // party walls carry; they reach below the floor
            const double low=-4.*m;if(d.odds(.5))b.loft(low-d.of(3.5,6),low,{xm,0,(xb-xa)*.30,2.2,.8},{xm,0,(xb-xa)/2,D,.8},wall_);else{b.box(xa,xb,low-.7,low,-D-.3,D+.3,r.trim);for(int q=0;q<k;++q)b.box(xa+(q+.5)*wide-.4,xa+(q+.5)*wide+.4,low-1.6,low-.7,-D+1,D-1,Timber);}
            if(i){                                                                  // open stairs against the bare end wall of the lower house, a landing with a door per storey
                const double top=std::max(low,lastLow),bot=std::min(low,lastLow);const double out=low<lastLow?-1:1,x=xa+out*(p/2+.75);int s=0;for(double y=top;y>bot+3.9;y-=4,++s){const P a{x,y,s%2?3.6:-3.6},c{x,y-4,s%2?-3.6:3.6};for(int g=0;g<22;++g){const P h=a+(c-a)*((g+.5)/22);b.box(x-.6,x+.6,h.y-.05,h.y,h.z-.17,h.z+.17,r.frame);}for(double w:{-.62,.62}){b.rod(a+P{w,-.15,0},c+P{w,-.15,0},.07,r.frame);b.rod(a+P{w,1.,0},c+P{w,1.,0},.035,r.frame);}b.box(xa,x+out*.7,c.y-.12,c.y,c.z-1.1,c.z+1.1,r.trim);b.rod({x+out*.6,c.y-.1,c.z},{xa+out*p/2,c.y-1.5,c.z},.08,r.frame);b.box(xa+out*(p/2-.05),xa+out*(p/2+.06),c.y,c.y+2.2,c.z-.5,c.z+.5,Dark);}}
            for(int e:{-1,1})if(d.odds(.8)){const double c=xa+d.of(.6,1.6),s=d.of(.14,.34);const std::vector<P> draw28_{{c,1,e*(D+.5)},{c,low-1.2,e*(D+.5)},{c+(d.odds(.5)?3.:-3.),low-2.4,e*(D-2)},{c,low-2.4,0}};const auto draw27_=d.odds(.5)?int(Copper):int(Plate);b.pipe(draw28_,s,draw27_,int(3+m*.5));}
            if(dressed_&&own_.odds(.5))loggia_(xa+p/2+.2,xb-p/2-.2,low-.7,D,wall_,own_);
            lastLow=low;i+=k;px=xb;}
        b.box(-L/2-1.2,L/2+1.2,0,1.2,-15,15,r.trim);
        {const double e=d.odds(.5)?1:-1,z=e*14.2;for(int i=0;i<4;++i){const double y=9.6-2.4*i;const double c=-L/2-1.+(i%2?2.4:0);(void)c;for(int g=0;g<13;++g)b.box(-L/2-3+(i%2?12-g:g)*.29,-L/2-3+(i%2?12-g:g)*.29+.33,y-.185*(g+1),y-.185*g,z-.7,z+.7,r.frame);b.box(i%2?-L/2-4.2:-L/2+.7,i%2?-L/2-2.7:-L/2+2.2,y-2.55,y-2.4,z-.8,z+.8,r.trim);}b.rod({-L/2-3.4,-.2,z},{-L/2-3.4,16,z},.12,r.frame);b.rod({-L/2+1.4,-.2,z},{-L/2+1.4,16,z},.12,r.frame);}      // the way down from the arm's deck
        return add();
    }
    // Houses under a bridge stand in its shade all day: people paint them: the district's own tone most often, lime, ochre and rose between.
    int limed_(int raw)const{static constexpr int light[6][5]={{0,1,4,10,8},{1,19,0,4,11},{5,4,1,10,13},{8,0,1,11,8},{4,0,1,4,10},{11,1,3,0,5}};return 100+(district_<0?raw:light[district_][raw%5]);}
    // A terrace on the part that stands out: rail, jars, a bench, washing.
    void terrace_(double x0,double x1,double y,int e,double z0,double z1){if(z1-z0<1.2)return;const double z=e*z1;for(double u:{.55,1.05})b.rod({x0,y+u,z},{x1,y+u,z},.03,r.frame);const int n=std::max(2,int((x1-x0)/1.3));for(int i=0;i<=n;++i)b.rod({x0+(x1-x0)*i/n,y,z},{x0+(x1-x0)*i/n,y+1.05,z},.03,r.frame);
        const double m=e*(z0+(z1-z0)*.45);b.box(x0+.6,x0+2.4,y+.4,y+.47,m-.2,m+.2,Timber);for(double c:{x0+.8,x0+2.2})b.box(c-.04,c+.04,y,y+.4,m-.17,m+.17,Timber);for(double c=x0+3.1;c<x1-.4;c+=d.of(.7,2.1))b.drum(c,e*(z1-.4),y,y+.45,.17,.24,Clay);if(d.odds(.5)&&x1-x0>5)washing_(x0+3,x1-.3,y+2.2,e*(z1-.25));}
    // A net on booms under a house: what falls is not lost.
    void net_(double x0,double x1,double y,double D){for(int e:{-1,1}){const auto at=[&](double x,double f){return P{x,y+1.5*f*f-.9*std::sin(pi*f),e*(D+4.2*f)};};const int n=std::max(2,int((x1-x0)/4.));for(int i=0;i<=n;++i){const double x=x0+(x1-x0)*i/n;b.rod({x,y,e*D},at(x,1),.055,r.frame);}
        for(int q=0;q<=6;++q)b.rod(at(x0,q/6.),at(x1,q/6.),q==6?.03:.014,q==6?int(Dark):int(Wool));const int c=std::max(3,int((x1-x0)/.7));for(int i=0;i<=c;++i){const double x=x0+(x1-x0)*i/c;for(int q=0;q<6;q+=2)b.rod(at(x,q/6.),at(x,(q+2)/6.),.014,Wool);}}}
    // A winter garden as the lowest floor: beds behind glass, a path between them. Outside is no air to grow in.
    void winter_(double x0,double x1,double top,double D,int wall,Dice& g){
        const double y=top-3.7,w=x1-x0;if(w<4)return;b.box(x0,x1,y-.45,y,-D+.2,D-.2,wall);b.box(x0+.2,x1-.2,y-.75,y-.45,-D+1.4,D-1.4,Timber);
        for(int e:{-1,1}){const double z=e*(D-.35);const int n=std::max(3,int(w/1.3));for(int i=0;i<=n;++i)b.rod({x0+w*i/n,y,z},{x0+w*i/n,top,z},i%3?.035:.08,r.frame);for(double u:{.03,1.3,2.5,3.67})b.rod({x0,y+u,z},{x1,y+u,z},.045,r.frame);b.box(x0,x1,y,top,z-.012,z+.012,Pane);
            const double za=std::min(e*(D-3.),e*(D-.8)),zb=std::max(e*(D-3.),e*(D-.8));b.box(x0+.5,x1-.5,y,y+.55,za,zb,Ashlar);b.bed(x0+.65,x1-.65,y+.53,za+.12,zb-.12,.5,2.7,.75,.9);}
        for(double x:{x0+.06,x1-.06}){const int n=std::max(3,int(2*D/1.4));for(int i=1;i<n;++i)b.rod({x,y,-D+.35+(2*D-.7)*i/n},{x,top,-D+.35+(2*D-.7)*i/n},.035,r.frame);b.box(x-.012,x+.012,y,top,-D+.35,D-.35,Pane);}
        b.rod({(x0+x1)/2,top,0},{(x0+x1)/2,top-.6,0},.03,Dark);b.put(Oval,{(x0+x1)/2,top-.85,0},{.24,.28,.24},Lamp);if(g.odds(.8))person({(x0+x1)/2+1.2,y,.3},g.of(0,6.28),5);
    }
    int hungNew_(int n,int bays){const Dice start_=d;const int old_=hungHouse(n,bays);if(!dressed_)return old_;const Dice after_=d;d=start_;const int made_=hungRich_(n,bays);d=after_;return made_;}
    // The end of a hung row: x of the wall, out = -1 or 1. Bays of the same kit with rooms and lamps behind their panes between two corner walls.
    void freeEnd_(double x,int out,double p,int m,double D,double foot,int wall,int dress,Dice& g){
        const double half=D-3.5,face=x+out*(p/2-.06);const int n=std::max(1,int(std::lround(2*half/wide)));const double s=2*half/(n*wide),turn=out>0?-pi/2:pi/2;
        for(int e:{-1,1})b.box(x-p/2,x+p/2,foot,2.4,e>0?half:-D-.5,e>0?D+.5:-half,wall);b.box(x-p/2,x+p/2,0,2.4,-half,half,wall);b.box(x-p/2,x+p/2,foot,-4.*m,-half,half,wall);
        int plain=g.odds(.5)?1:0;const int balcony=m>2?1+int(g.of(0,m-1.01)):-1;
        for(int j=0;j<m;++j){const double y=-4.*(j+1);if(g.odds(.25))plain=1-plain;const int odd=int(g.of(0,n-.01)),shut=n>1&&g.odds(.2)?int(g.of(0,n-.01)):-1;
            for(int q=0;q<n;++q){const double z=out*(-half+q*s*wide);const auto seed=unsigned(g.next());
                if(q==shut){const double za=std::min(z,z+out*s*wide),zb=std::max(z,z+out*s*wide);b.box(std::min(face,face-out*.5),std::max(face,face-out*.5),y,y+4,za,zb,wall);const double c=(za+zb)/2;for(int k=0;k<7;++k)b.box(std::min(face,face+out*.05),std::max(face,face+out*.05),y+1.5+.14*k,y+1.58+.14*k,c-.7,c+.7,Dark);b.box(std::min(face,face+out*.09),std::max(face,face+out*.09),y+1.35,y+1.45,c-.85,c+.85,r.trim);b.box(std::min(face,face+out*.012),std::max(face,face+out*.012),y-.4,y+1.35,c-.55,c-.2,Rust);b.box(std::min(face,face+out*.010),std::max(face,face+out*.010),y+.2,y+1.35,c+.1,c+.6,Dark);continue;}
                b.place(bay[q==odd?2:plain],{face,y,z},turn,s,1,1,seed);b.copies.back().dress=dress;}
            b.box(std::min(face,face+out*.14),std::max(face,face+out*.14),y-.09,y+.09,-half,half,r.trim);
            if(j==balcony){const double z0=-half+.2,z1=half-.2,a=face,c=face+out*1.6;b.box(std::min(a,c),std::max(a,c),y-.2,y-.02,z0,z1,r.trim);for(double h:{.55,1.05})b.rod({c,y+h,z0},{c,y+h,z1},.03,r.frame);const int k=std::max(3,int((z1-z0)/.9));for(int q=0;q<=k;++q)b.rod({c,y,z0+(z1-z0)*q/k},{c,y+1.05,z0+(z1-z0)*q/k},.022,r.frame);
                for(double z:{z0,z1}){for(double h:{.55,1.05})b.rod({a,y+h,z},{c,y+h,z},.03,r.frame);b.rod({a,y-1.5,z},{c-out*.1,y-.15,z},.07,r.frame);}for(double z=z0+.5;z<z1-.3;z+=g.of(.8,2.1))b.drum(c-out*.35,z,y,y+.36,.19,.23,Clay);}}
        for(int e:{-1,1}){const double c=e*(D-1.2),w=face+out*.22;const int metal=g.odds(.5)?int(Copper):int(Plate);b.rod({w,foot-.6,c},{w,1.6,c},.13,metal);for(double y=-1.5;y>foot;y-=4)b.box(std::min(face,w),std::max(face,w),y-.06,y+.06,c-.24,c+.24,r.frame);if(g.odds(.6))b.rod({w,foot+1,c-e*.45},{w,-.5,c-e*.45},.07,r.frame);
            for(int j=0;j<m;++j)if(g.odds(.45)){const double y=-4.*(j+1)+2.6,z=e*(D-2.6);for(int k=0;k<5;++k)b.box(std::min(face,face+out*.05),std::max(face,face+out*.05),y+.11*k,y+.06+.11*k,z-.32,z+.32,Dark);const double run=g.of(.8,2.6);b.box(std::min(face,face+out*.011),std::max(face,face+out*.011),y-run,y,z-.24,z-.02,g.odds(.5)?int(Rust):int(Dark));b.box(std::min(face,face+out*.009),std::max(face,face+out*.009),y-run*.6,y,z+.05,z+.26,Dark);}}
    }
    // The closed keel under a house, as it is built: ribs down its four sides, two courses round it, a hatch with a ladder's end, a drain.
    void keel_(double xm,double W,double D,double low,double deep,Dice& g){
        const auto at=[&](double u,double v,double f){return P{xm+u*W*(1-.4*f),low-deep*f,v*(D+(2.2-D)*f)};};const int nx=std::max(2,int(2*W/3.2)),nz=std::max(2,int(2*D/3.2));
        for(int e:{-1,1}){for(int i=0;i<=nx;++i){const double u=-1+2.*i/nx;b.rod(at(u,e,0),at(u,e,1),.10,r.trim);}for(int i=1;i<nz;++i){const double v=-1+2.*i/nz;b.rod(at(e,v,0),at(e,v,1),.10,r.trim);}
            for(double f:{.03,.36,.70}){b.rod(at(-1,e,f),at(1,e,f),.075,r.frame);b.rod(at(e,-1,f),at(e,1,f),.075,r.frame);}}
        const P c{xm+g.of(-.2,.2)*W,low-deep,0};b.drum(c.x,c.z,c.y-.16,c.y+.05,.95,.95,r.frame);b.drum(c.x,c.z,c.y-.24,c.y-.12,.72,.72,Copper);b.rod(c+P{2.,.2,0},c+P{2.,-1.6,0},.16,Copper);b.ring(c.x+2.,0,c.y-1.65,c.y-1.5,.21,.21,.06,r.frame);
        const P d0=at(g.of(-.6,.6),1,.15);b.rod(d0,d0+P{0,-deep*.5,-(D-2.2)*.5},.05,Rust);
    }
    int hungRich_(int n,int bays){                                         // houses hung from an arm, grown side by side: every one its own width, depth and number of storeys, so the underside goes down in steps; top at 0
        const double L=bays*wide,x0=-L/2;const int kind=int(d.of(0,1.99));int was=-1,tall=-1,deepWas_=-1,formWas_=-1;double px=x0;double lastLow=0;
        for(int i=0;i<bays;){
            int k=std::min(bays-i,int(d.of(1.35,4.99)));int m=0;do m=std::max(2,n+int(std::floor(d.of(-3.5,3.49))));while(m==tall);int deep_=0;do deep_=int(d.of(0,3.99));while(deep_==deepWas_);deepWas_=deep_;const int later_=m>2&&d.odds(.6)?1+int(d.of(0,m-1.01)):m;const double step_=later_<m?1.5+int(d.of(0,1.99))*1.5:0.;int form_=0;do form_=int(d.of(0,3.99));while(form_==formWas_);formWas_=form_;const double D=6+2.5*deep_,D_=D,Dm=D+step_,xa=x0+i*wide,xb=xa+k*wide,xm=(xa+xb)/2;int set=0;do set=int(d.of(0,19.99));while(set==was);was=set;tall=m;
            Dice own_(unsigned(i*77+n*13+bays*5+(district_+1)*1009+seed_of_()));const double drawn_=own_.of(0,3.99);(void)drawn_;const int wall_=dressed_&&district_>=0?dressed(limed_(set),int(Lime)):r.wall;
            for(int e:{-1,1}){int plain=d.odds(.5)?kind:1-kind,odd=int(d.of(0,k-.01));const int later=later_,own=limed_(set),added=limed_(int(d.of(0,19.99)));for(int j=0;j<m;++j){const double D=D_+(j>=later?step_:0.);if(j==later||d.odds(.22))plain=1-plain;if(d.odds(.3))odd=int(d.of(0,k-.01));const int shut=d.odds(.28)?int(d.of(0,k-.01)):-1;if(j==later)b.box(xa,xb,-4.*j-.25,-4.*j+.2,e>0?D_-.4:-D-.6,e>0?D+.6:-D_+.4,r.trim),terrace_(xa+.4,xb-.4,-4.*j+.2,e,D_,D+.4);for(int q=0;q<k;++q){
                    if(q==shut){const double u=xa+q*wide,y=-4.*(j+1),z0=e>0?D-3.5:-D;b.box(u,u+wide,y,y+4,z0,z0+3.5,wall_);if(d.odds(.5))b.box(u+wide*.3,u+wide*.7,y+1.2,y+2.5,e>0?D-.02:-D-.12,e>0?D+.12:-D+.02,Dark);continue;}      // a wall without a window: stairs, baths, stores
                    b.place(bay[q==odd?2:plain],{e>0?xb-q*wide:xa+q*wide,-4.*(j+1),e*D},e>0?pi:0,1,1,1,unsigned(d.next()));b.copies.back().dress=j>=later?added:own;}}
                for(int j=1;j<m;++j)if(d.odds(.42)){const double D=D_+(j>=later_?step_:0.);if(j==later_)continue;                                 // balconies on brackets, some closed in, washing and pots on others
                    const int q=int(d.of(0,k-.01)),w=1+int(d.odds(.4)&&q+1<k);const double u=xa+q*wide+.3,v=xa+(q+w)*wide-.3,y=-4.*(j+1),z0=e*D,z1=e*(D+1.7),lo=std::min(z0,z1),hi=std::max(z0,z1);b.box(u,v,y-.18,y,lo,hi,r.trim);for(double c:{u+.3,v-.3})b.rod({c,y-1.4,e*D},{c,y-.1,e*(D+1.5)},.08,r.frame);
                    b.box(u,v,y+1.02,y+1.1,e>0?hi-.07:lo,e>0?hi:lo+.07,r.frame);for(double c=u;c<=v+.01;c+=(v-u)/12)b.rod({c,y,z1-e*.035},{c,y+1.05,z1-e*.035},.018,r.frame);
                    if(d.odds(.3)){b.box(u,v,y+1.1,y+2.9,e>0?hi-.12:lo+.02,e>0?hi-.02:lo+.12,Pane);for(double c=u;c<=v+.01;c+=(v-u)/4)b.box(c-.04,c+.04,y,y+3,e>0?hi-.16:lo-.01,e>0?hi+.01:lo+.16,r.frame);b.box(u,v,y+2.9,y+3.05,lo,hi,Copper);}
                    else if(d.odds(.5)){const int cl[4]={Cloth,Indigo,Saffron,Wool};b.rod({u,y+2.6,z1-e*.3},{v,y+2.6,z1-e*.3},.012,Dark);for(double c=u+.3;c<v-1;c+=d.of(.8,1.4)){const auto draw26_=c+d.of(.5,.9);const auto draw25_=d.of(.8,1.5);const auto draw24_=cl[int(d.of(0,3.99))];cloth(c,draw26_,y+2.6,z1-e*.3,draw25_,draw24_);}}
                    else for(double c=u+.4;c<v-.4;c+=d.of(.7,1.3)){b.drum(c,z1-e*.35,y,y+.35,.2,.2,Clay);}}}
            const bool endA_=i==0,endB_=i+k>=bays;b.box(endA_?xa+3.6:xa+.02,endB_?xb-3.6:xb-.02,-4.*m,0,-D+3.5,D-3.5,wall_);const double p=d.of(.5,1.1);for(double c:{xa,xb}){const double foot_=-4.*m-d.of(.6,2.2);if(c==xa?endA_:endB_)freeEnd_(c,c==xa?-1:1,p,m,D,foot_,wall_,limed_(set),own_);else b.box(c-p/2,c+p/2,foot_,2.4,-D-.5,D+.5,wall_);}      // party walls carry; they reach below the floor
            if(step_>0)for(double c:{xa,xb})for(int e:{-1,1})b.box(c-p/2,c+p/2,-4.*m-.35,-4.*later_+.2,e>0?D:-Dm-.5,e>0?Dm+.5:-D,wall_);
            const double low=-4.*m;if(form_==0){const double deep=k>1?d.of(3.5,6):2.6;b.loft(low-deep,low,{xm,0,(xb-xa)*.30,2.2,.8},{xm,0,(xb-xa)/2,Dm,.8},wall_);keel_(xm,(xb-xa)/2,Dm,low,deep,own_);}else b.box(xa,xb,low-.7,low,-Dm-.3,Dm+.3,r.trim);
            if(form_==1){for(int q=0;q<k;++q)b.box(xa+(q+.5)*wide-.4,xa+(q+.5)*wide+.4,low-1.6,low-.7,-Dm+1,Dm-1,Timber);net_(xa+.5,xb-.5,low-1.1,Dm);}
            if(form_==2){loggia_(xa+p/2+.2,xb-p/2-.2,low-.7,Dm,wall_,own_);const double q=xb-p/2-1.1;for(double w:{-.24,.24})b.rod({q+w,low-4.6,Dm+.12},{q+w,low+1.1,Dm+.42},.025,Dark);for(int g=0;g<18;++g)b.rod({q-.24,low-4.5+.31*g,Dm+.125+.0163*g},{q+.24,low-4.5+.31*g,Dm+.125+.0163*g},.018,Timber);}
            if(form_==3)winter_(xa+p/2+.1,xb-p/2-.1,low-.7,Dm,wall_,own_);
            if(i){                                                                  // open stairs against the bare end wall of the lower house, a landing with a door per storey
                const double top=std::max(low,lastLow),bot=std::min(low,lastLow);const double out=low<lastLow?-1:1,x=xa+out*(p/2+.75);int s=0;for(double y=top;y>bot+3.9;y-=4,++s){const P a{x,y,s%2?3.6:-3.6},c{x,y-4,s%2?-3.6:3.6};for(int g=0;g<22;++g){const P h=a+(c-a)*((g+.5)/22);b.box(x-.6,x+.6,h.y-.05,h.y,h.z-.17,h.z+.17,r.frame);}for(double w:{-.62,.62}){b.rod(a+P{w,-.15,0},c+P{w,-.15,0},.07,r.frame);b.rod(a+P{w,1.,0},c+P{w,1.,0},.035,r.frame);}b.box(xa,x+out*.7,c.y-.12,c.y,c.z-1.1,c.z+1.1,r.trim);b.rod({x+out*.6,c.y-.1,c.z},{xa+out*p/2,c.y-1.5,c.z},.08,r.frame);b.box(xa+out*(p/2-.05),xa+out*(p/2+.06),c.y,c.y+2.2,c.z-.5,c.z+.5,Dark);}}
            for(int e:{-1,1})if(d.odds(.8)){const double c=xa+d.of(.6,1.6),s=d.of(.14,.34);const std::vector<P> draw28_{{c,1,e*(D+.5)},{c,low-1.2,e*(D+.5)},{c+(d.odds(.5)?3.:-3.),low-2.4,e*(D-2)},{c,low-2.4,0}};const auto draw27_=d.odds(.5)?int(Copper):int(Plate);b.pipe(draw28_,s,draw27_,int(3+m*.5));}
            lastLow=low;i+=k;px=xb;}
        b.box(-L/2-1.2,L/2+1.2,0,1.2,-15,15,r.trim);
        {const double e=d.odds(.5)?1:-1,z=e*14.2;for(int i=0;i<4;++i){const double y=9.6-2.4*i;const double c=-L/2-1.+(i%2?2.4:0);(void)c;for(int g=0;g<13;++g)b.box(-L/2-3+(i%2?12-g:g)*.29,-L/2-3+(i%2?12-g:g)*.29+.33,y-.185*(g+1),y-.185*g,z-.7,z+.7,r.frame);b.box(i%2?-L/2-4.2:-L/2+.7,i%2?-L/2-2.7:-L/2+2.2,y-2.55,y-2.4,z-.8,z+.8,r.trim);}b.rod({-L/2-3.4,-.2,z},{-L/2-3.4,16,z},.12,r.frame);b.rod({-L/2+1.4,-.2,z},{-L/2+1.4,16,z},.12,r.frame);}      // the way down from the arm's deck
        return add();
    }
    // A cone or goblet as it is built: plates in courses with raised seams, hatches, two ladders in cages, wet dark runs, copper where hands and water go.
    void plated(double y0,double y1,double R0,double R1,int m){
        const double H=y1-y0,l=std::hypot(H,R1-R0);const double course=dressed_?1.5:5,wide_=dressed_?2.7:5.5,gap_=dressed_?.018:.05;const int rows=std::max(3,int(l/course));const auto R=[&](double y){const double q=(y-y0)/H;return R0+(R1-R0)*q;};
        for(int j=0;j<rows;++j){const double ya=y0+H*j/rows,yb=y0+H*(j+1)/rows,ym=(ya+yb)/2,Q=R(ym);const int n=std::clamp(int(2*pi*Q/wide_),10,96);const double w=2*pi*Q/n,lean=(R1-R0)/H,shift=.5*(j%2);
            for(int i=0;i<n;++i){const double q=2*pi*(i+shift)/n;const P out{std::sin(q),0,std::cos(q)},side{out.z,0,-out.x},up=(P{0,1,0}+out*lean).unit();const double o=dressed_?d.of(.08,.10):d.of(.05,.16);Solid& s=b.put(Box,out*(Q*std::cos(pi/n)+o)+P{0,ym,0},{w/2-gap_,l/rows/2-gap_,.12},d.odds(dressed_?.965:.80)?m:dressed_?r.trim:d.odds(.4)?int(Copper):d.odds(.5)?int(Rust):int(Sage));s.u=side;s.v=up;s.w=side.cross(up);if(d.odds(dressed_?.012:.05)){Solid& h=b.put(Box,out*(Q*std::cos(pi/n)+o+.2)+P{0,ym,0},{.8,.9,.1},Pane);h.u=side;h.v=up;h.w=side.cross(up);}}
            if(!dressed_||j%5==0)b.ring(0,0,ya-.12,ya+.12,Q-(yb-ym)*lean+.45,Q-(yb-ym)*lean+.45,1.2,r.frame);}
        for(int k=0;k<2;++k){const double q=pi*k+.6;const P u{std::sin(q),0,std::cos(q)},s{u.z,0,-u.x};const P a=u*(R0+.9)+P{0,y0,0},c=u*(R1+.9)+P{0,y1,0};for(double w:{-.3,.3})b.rod(a+s*w,c+s*w,.05,r.frame);for(double y=y0;y<y1;y+=.6){const P h=u*(R(y)+.9)+P{0,y,0};b.rod(h-s*.3,h+s*.3,.03,r.frame);}for(double y=y0+2.4;y<y1;y+=1.8){const P h=u*(R(y)+1.3)+P{0,y,0};b.ring(h.x,h.z,h.y-.03,h.y+.03,.5,.5,.06,r.frame);}}
        for(int k=0;k<7;++k){const double q=d.of(0,2*pi),len=d.of(.3,.9),y=y0+H*(1-len/2),Q=R(y);const P out{std::sin(q),0,std::cos(q)},side{out.z,0,-out.x},up=(P{0,1,0}+out*((R1-R0)/H)).unit();const P draw30_{d.of(.25,.9),l*len/2,.10};const auto draw29_=d.odds(.6)?int(Dark):int(Sage);Solid& s=b.put(Box,out*(Q+.20)+P{0,y,0},draw30_,draw29_);s.u=side;s.v=up;s.w=side.cross(up);}
    }
    int ruinHouse(){                                                           // what is left of a hung house: party walls, a few floors, torn pipes
        const Aside aside(*this);for(int i=0;i<=6;++i){const double x=-24+8.*i,l=d.of(6,26);b.box(x-.4,x+.4,-l,1,-10,10,Ashlar);if(i<6)for(double y=-4;y>-l;y-=4)if(d.odds(.4)){const auto draw33_=x+d.of(3,8);const auto draw32_=-d.of(3,10);const auto draw31_=d.of(3,10);b.box(x,draw33_,y-.25,y,draw32_,draw31_,r.wall);}if(d.odds(.6))b.tube({x+2,0,8},{x+2.5,-l-4,9},{x+d.of(-2,5),-l-d.of(8,16),8.5},.2,Copper);}b.box(-25,25,0,1.2,-12,12,Rust);return add();
    }
    // A gas boat as long as `L`: envelope in gores, a hull under it, fins, screws, its own lamps. Bow along x, keel stage at 0.
    int boat_[3]={0,0,0};
    int boat(int v){
        if(boat_[v])return boat_[v];const Aside aside(*this);const double L=v==0?46:v==1?30:62,R=L*(v==2?.115:.15);const int own=v==0?int(Saffron):v==1?int(Indigo):int(Wool),two=v==0?int(Wool):v==1?int(Cloth):int(Olive);const double y=R+5.2;
        for(int i=0;i<6;++i){Solid& s=b.put(Oval,{0,y,0},{L/2-.02*i,R,R*.52},i%2?two:own);const double a=pi*i/6;s.u={1,0,0};s.v={0,std::cos(a),std::sin(a)};s.w=s.u.cross(s.v);}
        for(int k=0;k<4;++k){const double a=pi/2*k;const P o{0,std::cos(a),std::sin(a)};Solid& s=b.put(Oval,P{-L*.40,y,0}+o*(R*.62),{L*.085,R*.80,.14},two);s.v=o;s.u={1,0,0};s.w=s.u.cross(s.v);      // rounded fins on two spars, a rudder behind each
            Solid& t=b.put(Oval,P{-L*.468,y,0}+o*(R*.66),{L*.038,R*.56,.10},own);t.v=o;t.u={1,0,0};t.w=t.u.cross(t.v);for(double x:{-.43,-.375})b.rod(P{L*x,y,0}+o*(R*.3),P{L*x,y,0}+o*(R*1.36),.09,Dark);}
        const double h=L*.23;b.loft(0,1.5,{0,0,h*.8,1.1,.6},{0,0,h,2.1,1.},Timber);b.box(-h*.75,h*.55,1.5,3.9,-1.8,1.8,r.wall);for(int e:{-1,1})for(int i=0;i<5;++i)b.box(-h*.7+h*.25*i,-h*.7+h*.25*i+h*.17,2.2,3.3,e>0?1.8:-1.9,e>0?1.9:-1.8,Pane);b.box(h*.55,h*.62,2.,3.5,-1.4,1.4,Pane);b.box(-h*.8,h*.62,3.9,4.1,-2,2,two);
        for(double x:{-h*.8,h*.8})for(int e:{-1,1})b.rod({x,1.5,e*1.8},{x*1.15,y-R*.72,e*R*.45},.07,Dark);for(int e:{-1,1}){b.rod({-h*.6,1.9,e*1.8},{-h*.6,2.3,e*4.4},.12,r.frame);b.rod({-h*.6-.9,2.3,e*4.4},{-h*.6+1.3,2.3,e*4.4},.42,Copper);b.rod({-h*.6-1.2,.9,e*4.4},{-h*.6-1.2,3.7,e*4.4},.09,Timber);b.put(Oval,{h*.9,1.9,e*1.3},{.16,.16,.16},Lamp);}
        b.put(Oval,{h*.75,.6,0},{.26,.26,.26},Lamp);b.put(Oval,{-L*.47,y+.3,0},{.22,.22,.22},Lamp);return boat_[v]=add();
    }
    // A case of goods, one metre: boards or cloth in a frame of battens, feet, two straps. Scaled where it stands.
    std::map<int,int> crate_;
    int crate(int m){
        int& at=crate_[m];if(at)return at;const Aside aside(*this);b.box(-.46,.46,.08,.96,-.46,.46,m);
        for(int e:{-1,1})for(int f:{-1,1}){b.box(e*.46-.04,e*.46+.04,.04,1.,f*.46-.04,f*.46+.04,Timber);}
        for(int e:{-1,1})for(double y:{.06,.5,.94}){b.box(-.5,.5,y-.035,y+.035,e*.46-.045,e*.46+.045,Timber);b.box(e*.46-.045,e*.46+.045,y-.035,y+.035,-.5,.5,Timber);}
        for(double x:{-.24,.24}){b.box(x-.02,x+.02,.05,.975,-.475,.475,Dark);b.box(x-.07,x+.07,0,.05,-.5,.5,Timber);}
        for(int i=1;i<5;++i)b.box(-.5+.2*i-.004,-.5+.2*i+.004,.09,.955,-.4645,.4645,Dark);return at=add();
    }
    // A cart for goods (2.4 m), a hand winch with its cable, a wind screen of cloth between posts with a bench in its lee. Built once, placed many times.
    int thing_(int k){
        int& at=crate_[1000+k];if(at)return at;const Aside aside(*this);const auto wheel=[&](P p,double R,double t,int m){b.rod(p-P{0,0,t},p+P{0,0,t},R,m);b.rod(p-P{0,0,t+.03},p+P{0,0,t+.03},R*.3,Dark);};
        if(k==0){b.box(-1.2,1.2,.52,.62,-.62,.62,Timber);for(double x:{-.8,.8}){b.rod({x,.3,-.7},{x,.3,.7},.05,Dark);for(int e:{-1,1})wheel({x,.3,e*.62},.3,.05,r.frame);}for(int e:{-1,1})for(double x:{-1.12,0.,1.12})b.rod({x,.6,e*.56},{x,1.25,e*.56},.03,r.frame);for(int e:{-1,1})b.box(-1.15,1.15,1.0,1.12,e*.56-.02,e*.56+.02,Timber);b.rod({1.2,.55,-.3},{2.1,.95,-.3},.03,Dark);b.rod({1.2,.55,.3},{2.1,.95,.3},.03,Dark);b.rod({2.1,.95,-.34},{2.1,.95,.34},.035,Timber);
            b.box(-1.,-.1,.62,1.15,-.45,.45,Wool);b.box(.05,.95,.62,.98,-.42,.42,Timber);b.put(Oval,{-.55,1.2,0},{.42,.14,.4},Cloth);}
        if(k==1){for(int e:{-1,1}){b.box(-.75,.75,0,.12,e*.62-.08,e*.62+.08,r.frame);b.rod({-.55,.1,e*.62},{0,.95,e*.62},.07,r.frame);b.rod({.55,.1,e*.62},{0,.95,e*.62},.07,r.frame);b.rod({0,.8,e*.5},{0,.8,e*.56},.52,Dark);}b.rod({0,.8,-.5},{0,.8,.5},.3,Wool);for(int i=0;i<9;++i)b.rod({0,.8,-.45+.11*i},{0,.8,-.42+.11*i},.36,i%3?Wool:Bone);b.rod({0,.8,.62},{0,.8,.8},.04,Dark);b.rod({0,.8,.8},{.42,1.15,.8},.03,Dark);b.rod({.42,1.15,.8},{.42,1.15,1.05},.03,Timber);}
        if(k==7){b.drum(0,0,.70,.76,.58,.58,Timber);b.rod({0,0,0},{0,2.5,0},.035,r.frame);b.drum(0,0,0,.06,.3,.3,Dark);b.drum(0,0,2.15,2.55,1.55,.1,Cloth);for(int i=0;i<4;++i){const double a=.4+pi*i/2;const P q{1.02*std::cos(a),0,1.02*std::sin(a)};b.drum(q.x,q.z,.42,.47,.19,.19,Timber);for(int f=0;f<3;++f){const double c=2.094*f;b.rod({q.x+.17*std::cos(c),0,q.z+.17*std::sin(c)},{q.x+.1*std::cos(c),.42,q.z+.1*std::sin(c)},.018,Timber);}}b.drum(.2,.1,.76,.9,.05,.06,Clay);b.drum(-.25,-.1,.76,.84,.13,.15,Clay);}
        if(k>=2&&k<6){const int cl[4]={Wool,Indigo,Saffron,Cloth};for(int i=0;i<=3;++i)b.rod({-3.+2*i,0,.5},{-3.+2*i,2.35,.5},.055,r.frame);for(double y:{.18,2.3})b.rod({-3,y,.5},{3,y,.5},.04,r.frame);for(int i=0;i<3;++i){b.box(-2.93+2*i,-1.07+2*i,.24,2.24,.49,.505,cl[(k+i)%4]);for(int q=1;q<6;++q)b.rod({-2.93+2*i+.31*q,.24,.485},{-2.93+2*i+.31*q,2.24,.485},.012,cl[(k+i)%4]);}
            b.box(-2.4,2.4,.42,.48,-.35,.12,Timber);for(double x:{-2.1,0.,2.1}){b.box(x-.05,x+.05,0,.42,-.3,.08,r.frame);b.rod({x,.48,.12},{x,.95,.22},.03,r.frame);}for(double y:{.66,.86})b.box(-2.4,2.4,y,y+.12,.13+.1*(y-.48),.17+.1*(y-.48),Timber);}
        return at=add();
    }
    // What makes a deck a street: a way of boards with rails and gutters, screens with benches, carts and winches beside the ways. Own dice: moves nothing else.
    void furnish(double A,int kind,double W){
        Dice g(unsigned(A)*31u+unsigned(kind)*7u+3u);const double x1=A-26;
        if(kind==1){b.box(18,x1,0,.05,-2.7,2.7,Pave);for(int e:{-1,1}){b.box(18,x1,.05,.09,e*.72-.035,e*.72+.035,Dark);b.box(18,x1,0,.015,e*2.95-.14,e*2.95+.14,Dark);b.box(18,x1,0,.03,e*(W-1.05)-.35,e*(W-1.05)+.35,Ashlar);}
            int j=0;for(double x=64;x+34<A;x+=52,++j)for(int e:{-1,1}){b.box(x-3,x+3,0,.04,std::min(e*3.1,e*(W-.6)),std::max(e*3.1,e*(W-.6)),Pave);const double o=j%2?1:-1;b.place(thing_(1),{x+o*4.6,0,e*(W-2.3)},e>0?0:pi,1,1,1,unsigned(g.next()));if(g.odds(.7))b.place(thing_(0),{x-o*4.5,0,e*(4.6+g.of(0,2.4))},g.of(-.25,.25)+(g.odds(.5)?pi/2:0),1,1,1,unsigned(g.next()));
                    const double q=x+26;if(q+8<A-30&&g.odds(.75))b.place(thing_(2+int(g.of(0,3.99))),{q+g.of(-2,2),0,e*(W-1.6)},e>0?0:pi,1,1,1,unsigned(g.next()));}}
        if(kind==0){b.box(14,x1,0,.03,-2.4,2.4,Ashlar);for(int e:{-1,1}){b.box(14,x1,0,.035,e*8.2-1.5,e*8.2+1.5,Timber);b.box(14,x1,0,.012,e*2.6-.1,e*2.6+.1,Dark);}
            int j=0;for(double x=26;x+34<A;x+=12,++j){const int e=j%2?1:-1;if(g.odds(.82))b.place(thing_(2+int(g.of(0,3.99))),{x+g.of(-1,1),0,e*(W-1.7)},e>0?0:pi,1,1,1,unsigned(g.next()));}
            for(double x=22;x+34<A;x+=2.){const int n=3+int(g.of(0,2.99));for(int i=0;i<n&&x+34<A;++i,x+=4.3)for(int e:{-1,1}){const auto a=g.of(0,1);const auto w=g.of(-.25,.25);const auto s=unsigned(g.next());const double z=e*4.9;
                    if(a<.70){b.place(stall[s%3],{x+w,0,z},e>0?0:pi,1,1,1,s);person({x+w+.3,0,e*6.25},e>0?pi:0,4);if(s%5<2)person({x+w-.4,0,e*3.3},e>0?0:pi,1);if(s%7<3){b.place(crate(Timber),{x+w+1.9,0,e*6.1},w*2,.7,.6,.7,s);b.place(crate(Cloth),{x+w+1.85,.58,e*6.1},w*3,.6,.4,.6,s);}}
                    else if(a<.86)b.place(thing_(0),{x+w,0,z+e*.2},w,1,1,1,s);else for(int c=0;c<4;++c){const double u=.75+.15*((s>>c)%3);b.place(crate(c%3?int(Timber):int(Cloth)),{x-1.3+.95*c,0,z+e*.4*(c%2)},w+.2*c,u,u*.8,u,s+unsigned(c));}}
                if(x+44<A){for(int e:{-1,1})for(int i=0;i<2;++i){const auto s=unsigned(g.next());const auto w=g.of(-.4,.4);const double u=x+2.+4.*i;b.place(thing_(7),{u+w,0,e*(4.8+w)},w,1,1,1,s);if(s%3==0){person({u+w-1.7,0,e*4.6},pi/2,2);}if(s%4==1)person({u+w+1.7,0,e*5.2},-pi/2,3);}x+=8.;}}}
    }
    void washing_(double x0,double x1,double y,double z){const int cl[5]={Cloth,Wool,Indigo,Saffron,Rose};b.rod({x0,y,z},{x1,y,z},.015,Dark);for(double x=x0+.4;x<x1-1.4;){const auto n=d.of(.6,1.7);const auto h=d.of(.8,1.7);const auto c=cl[int(d.of(0,4.99))];cloth(x,x+n,y-.02,z,h,c);x+=n+d.of(.1,.5);}}
    void strollers(double x0,double x1,double z0,double z1,double every){for(double x=x0;x<x1;x+=d.of(.4,1.6)*every){const auto z=d.of(z0,z1);const auto f=d.of(0,2*pi);const auto a=d.of(0,1);if(a<.55)person({x,0,z},(a<.28?pi/2:-pi/2)+.2*(f/pi-1),0);else if(a<.75)person({x,0,z},f,1);else{person({x,0,z},f,2);person({x+.95*std::sin(f),0,z+.95*std::cos(f)},f+pi,3);}}}
    // Arms of three kinds. 0: houses hung below, washing and benches on the deck. 1: a dock: fingers out to both sides, boats at them, cranes, goods, sheds. 2: a garden: three planted steps under hoops of a glass house, water tanks below.
    int arm(double A,int v,int kind=0){                                    // along x from the trunk, deck at y=0, cables up to the trunk
        (void)v;const Aside aside(*this);const double W=kind==2?19:11;
        if(kind==0){const int n=std::max(2,int(A/52));const double w=A/n;for(int i=0;i<n;++i)for(int e:{-1,1})b.arch(w*(i+.5),e*8.,-15,-1.2,w/2+.02,1.6,w/2-2.4,11,Kit::Round,r.wall);}
        else{const double D=kind==1?9:13;const int n=std::max(3,int(A/16));const double w=(A-10)/n;for(int e:{-1,1}){const double z=e*(W-3.);b.rod({0,-1.8,z},{A-8,-1.8,z},.55,r.frame);b.rod({0,-D,z*.55},{A*.86,-D*.55,z*.55},.75,r.trim);for(int i=0;i<n;++i){const double x=w*i,x1=w*(i+1),f=std::min(1.,x1/(A*.86)),y=-D+D*.45*f;if(x1>A*.86)break;b.rod({x,-1.8,z},{x1,y,z*.55},.26,r.frame);b.rod({x1,y,z*.55},{x1,-1.8,z},.26,r.frame);if(i%2)b.rod({x1,y,-z*.55},{x1,y,z*.55},.22,r.frame);}}}
        b.box(0,A,-1.2,0,-W,W,kind==1?int(Timber):int(Pave));
        for(int e:{-1,1}){if(kind!=1)for(int i=0;i*16*wide<A-60;++i)b.place(rail,{16*wide*i,0,e*(W-.2)},0,std::min(1.,(A-16*wide*i)/(16*wide)));b.box(0,A-24,0,.4,e*(W-.4)-.2,e*(W-.4)+.2,r.trim);}
        const int lamps=std::max(3,int(A/(kind<2?13:26)));for(int i=0;i<lamps;++i){double x=A*(i+.5)/lamps;const double e=i%2?1:-1;if(x>A-24)break;if(kind==1){const double f=x-64-52*std::round((x-64)/52);if(std::abs(f)<6.6)x+=(f<0?-6.6:6.6)-f;}if(kind<2){b.rod({x,0,e*(W-(kind==1?1.75:3.2))},{x,2.72,e*(W-(kind==1?1.75:3.2))},.06,r.frame);b.drum(x,e*(W-(kind==1?1.75:3.2)),0,.3,.16,.16,r.frame);b.put(Oval,{x,3.2,e*(W-(kind==1?1.75:3.2))},{.52,.5,.52},Lamp);b.drum(x,e*(W-(kind==1?1.75:3.2)),3.66,3.74,.34,.34,r.frame);}else{b.rod({x,0,e*(W-1.4)},{x,4.5,e*(W-1.4)},.07,r.frame);b.put(Oval,{x,4.7,e*(W-1.4)},{.3,.3,.3},Lamp);}}
        if(kind<2)furnish(A,kind,W);
        if(kind==0){int hung_=0;for(double x=70;x+50<A;x+=d.of(64,96)){int h=homes[size_t(d.of(0,double(homes.size())-.01))];if(dressed_&&!homesAll_.empty())h=homesAll_[(size_t(A)*5+size_t(hung_++))%homesAll_.size()];const auto s=unsigned(d.next());b.place(h,{x+20,-16.2,0},0,1,1,1,s);
                if(homes.size()>1)for(int g=0;g<2;++g){const double q=x+22*g,e=g?1:-1;for(double p:{q,q+13.})b.rod({p,0,e*7.},{p,2.9,e*7.},.06,r.frame);washing_(q,q+13,2.8,e*7.);const auto s2=unsigned(d.next());(void)s2;}}
            if(homes.size()>1)strollers(18,A-24,-2.2,2.2,9);}
        if(kind==1){int j=0;for(double x=64;x+34<A;x+=52,++j)for(int e:{-1,1}){const auto a=d.of(0,1);const double reach=46;for(double f:{-2.2,2.2})b.rod({x+f,-1.4,e*W},{x+f,-1.4,e*(W+reach)},.32,r.trim);b.box(x-2.8,x+2.8,-1.1,-.9,std::min(e*W,e*(W+reach)),std::max(e*W,e*(W+reach)),Timber);b.rod({x,-9,e*3.},{x,-1.6,e*(W+reach*.62)},.42,r.frame);
                    for(int k=0;k<=8;++k)for(double f:{-2.7,2.7})b.rod({x+f,-.9,e*(W+reach*k/8.)},{x+f,.15,e*(W+reach*k/8.)},.045,r.frame);for(double f:{-2.7,2.7})b.rod({x+f,.15,e*W},{x+f,.15,e*(W+reach)},.04,r.frame);for(int k=1;k<=3;++k)b.put(Oval,{x+(k%2?2.7:-2.7),.75,e*(W+reach*k/3.2)},{.22,.22,.22},Lamp);
                    if(a<.74){const int v_=a<.3?0:a<.55?1:2;const auto s=unsigned(d.next());const double half=v_==0?10:v_==1?7:14;b.place(boat(v_),{x+(j%2?-6.4:6.4),-3.4,e*(W+reach*.5+half*.2)},e>0?-pi/2:pi/2,1,1,1,s);{const double o=j%2?-1:1,zb=e*(W+reach*.5+half*.2);const P p0{x+o*2.6,-.88,zb},p1{x+o*4.9,-1.78,zb};Solid& w=b.put(Box,(p0+p1)*.5,{(p1-p0).size()/2,.045,.6},Timber);w.u=(p1-p0).unit();w.w={0,0,1};w.v=w.w.cross(w.u);for(int f:{-1,1}){b.rod(p0+P{0,1.,f*.56},p1+P{0,1.,f*.56},.025,Dark);for(double t:{0.,.5,1.}){const P k_=p0+(p1-p0)*t+P{0,0,f*.56};b.rod(k_,k_+P{0,1.,0},.025,r.frame);}}}for(int g:{-1,1})b.rod({x+(j%2?-2.7:2.7),-.2,e*(W+reach*.5+g*9.)},{x+(j%2?-5.:5.),-1.6,e*(W+reach*.5+g*half*.7)},.05,Dark);}}
                    // goods between the fingers, a shed, a crane: the middle six metres and the way to every finger stay free to walk
            for(double x=51;x+30<A;x+=26){const auto a=d.of(0,1);if(a<.62)for(int g=0;g<9;++g){const auto s=d.of(.55,1.25);const auto dx=d.of(-6,6);const auto z_=d.of(-4,4);const double z=(z_<0?-1:1)*(4.3+.95*std::abs(z_));const auto c=d.of(0,4.99);static const int m[5]={Timber,Cloth,Timber,Timber,Timber};const auto w_=d.of(-.12,.12);b.place(crate(m[int(c)]),{x+dx,0,z},w_,2*s*.8,1.3*s,1.5*s*.8,unsigned(g));if(s>.95)b.place(crate(m[int(c+2)%5]),{x+dx-.1*s,1.3*s,z},w_*2.3,1.1*s,.9*s,1.*s,unsigned(g+9));}
                else if(a<.82){b.box(x-8,x+8,0,4.6,3,9,r.wall);b.box(x-8.4,x+8.4,4.6,4.9,2.4,9.4,Copper);b.box(x-6,x+1,.2,3.6,2.9,3.02,Workpane);b.box(x+3,x+6,0,3,2.85,3.02,Timber);b.put(Oval,{x,4.2,1.9},{.26,.26,.26},Lamp);}
                else{b.box(x-1.3,x+1.3,0,2.6,-7.5,-4.9,Ochre);b.rod({x,2.6,-6.2},{x,17,-6.2},.34,Ochre);b.rod({x,16,-6.2},{x+9,19,-25},.26,Ochre);b.rod({x,17,-6.2},{x+9,19,-25},.05,Dark);b.rod({x+9,19,-25},{x+9,5,-25},.04,Dark);b.box(x+7.8,x+10.2,3.4,5,-26,-24,Timber);b.box(x-1,x+1,2.6,4.6,-7.2,-5.2,Pane);}
                person({x+d.of(-10,10),0,d.of(-1.,1.)},d.of(0,6),6);person({x+d.of(-10,10),0,d.of(-1.2,1.2)},pi/2,0);}strollers(24,A-32,-2.2,2.2,13);}
        if(kind==2){                                                              // the hoops carry clear glass: outside is no air to grow in
            const int bays_=std::max(2,int((A-60)/34));const double w=(A-60)/bays_;for(int i=0;i<bays_;++i){const double x0=26+w*i+3,x1=26+w*(i+1)-3;const auto a=d.of(0,1);
                for(int g=0;g<3;++g){const double z0=5+3.6*g,h=.6+.9*g;for(int e:{-1,1}){const double za=e>0?z0:-z0-3.4,zb=e>0?z0+3.4:-z0;b.box(x0,x1,0,h,za,zb,g%2?r.trim:int(Ashlar));b.bed(x0+.2,x1-.2,h-.03,za+.2,zb-.2,.9,g==2?4.5:6,.7,.85);}}
                const int hoops=std::max(2,int((x1-x0)/5.));for(int k=0;k<=hoops;++k){const double x=x0+(x1-x0)*k/hoops;P last;for(int q=0;q<=14;++q){const double f=pi*q/14;const P p{x,.2+10.5*std::sin(f),16.4*std::cos(f)};if(q)b.rod(last,p,k%hoops?.11:.24,r.trim);last=p;}}for(int q=1;q<14;++q){const double f=pi*q/14;b.rod({x0,.2+10.5*std::sin(f),16.4*std::cos(f)},{x1,.2+10.5*std::sin(f),16.4*std::cos(f)},.05,r.frame);}
                for(double x:{x0+w*.25,x0+w*.6})b.put(Oval,{x,6.6,0},{.42,.50,.42},Lamp),b.rod({x,7.,0},{x,10.4,0},.03,Dark);b.box(x0+6,x0+9,.42,.5,-1.9,-1.4,Timber);person({x0+7,0,2.6},a*6,a<.5?1:5);person({x0+15,0,-2.4},a*5,7);if(a<.6)person({x0+20,0,1},a*6,2),person({x0+20+.95*std::sin(a*6),0,1+.95*std::cos(a*6)},a*6+pi,3);
                b.rod({x0+2,-6.5,0},{x1-2,-6.5,0},3.4,i%2?int(Copper):int(Plate));for(double x:{x0+5,x1-5})b.ring(x,0,-6.6,-6.4,3.8,3.8,.4,r.trim);b.tube({(x0+x1)/2,-9.8,0},{(x0+x1)/2+4,-15,3},{(x0+x1)/2+w*.6,-10,0},.35,Copper);}
            strollers(20,A-30,-3.6,3.6,14);}
        for(int e:{-1,1})for(int i=1;i<=3;++i)b.rod({A*i/3-2,0,e*(W-1.)},{12,A*.30*i/2+30,e*9.},.55,r.frame);
        b.ring(A,0,-1.2,.8,26,26,9,r.trim);b.flare(A,0,-15,-1.2,6,18,18,false,r.wall);for(int i=0;i<10;++i){const double q=2*pi*i/10;b.rod({A+24*std::sin(q),.8,24*std::cos(q)},{A+24*std::sin(q),4.2,24*std::cos(q)},.06,r.frame);b.put(Oval,{A+24*std::sin(q),4.4,24*std::cos(q)},{.26,.26,.26},Lamp);}
        const auto s=unsigned(d.next());b.place(boat(int(s%3)),{A+20,2.,35},.4,1,1,1,s);return add();
    }
    // The landing at the root of the arms: a round floor from the trunk (12.6 m) to the decks (26 m), carried by a cone, lamps on the trunk's wall over it.
    void hub(double y,int n){const In in(*this,n);b.ring(0,0,y-1.2,y,30,30,17.6,Pave);b.flare(0,0,y-10,y-1.2,13,27,27,false,r.wall);b.ring(0,0,y-1.5,y-.1,30.3,30.3,.5,r.trim);for(int j=0;j<8;++j){const double q=2*pi*(j+.5)/8;const P u{std::sin(q),0,std::cos(q)};b.rod(u*12.4+P{0,y+3.5,0},u*13.6+P{0,y+3.7,0},.05,r.frame);b.put(Oval,u*13.6+P{0,y+3.4,0},{.26,.26,.26},Lamp);}}
    void trunkUse(int use,double y0,double y1,double R,double Q,int k,Dice& g,int dress){
        const double h=y1-y0;const auto at=[](double q,double s,double y){return P{s*std::sin(q),y,s*std::cos(q)};};
        const auto shell=[&](double foot){for(int i=0;foot+4*(i+1)<=y1+.01;++i){const Dice was=d;const int part=round(Q-6);d=was;b.place(part,{0,foot+4*i,0},g.of(0,6),1,1,1,unsigned(i*7+3));b.copies.back().dress=dress;}};
        if(use==1){                                                          // hall: an arcade over its whole height, fronts behind it, lamps under the vault, cloth between some columns
            const int n=std::max(18,int(2*pi*Q/9));const double spring=std::max(3.,h-4.2);shell(y0);
            for(int i=0;i<n;++i){const double q=2*pi*i/n;b.rod(at(q,Q+1,y0),at(q,Q+1,y0+spring),.55,r.wall);b.put(Oval,at(q,Q+1,y0+spring),{.95,.35,.95},r.trim);
                const double s=2*pi*(i+1)/n;P last=at(q,Q+1,y0+spring);for(int c=1;c<=6;++c){const double a=pi*c/6,w=q+(s-q)*(1-std::cos(a))/2;const P next=at(w,Q+1,y0+spring+2.6*std::sin(a));b.rod(last,next,.42,r.wall);last=next;}
                if(i%3==0){b.rod(at((q+s)/2,Q-1.5,y0+spring+2.9),at((q+s)/2,Q-1.5,y0+spring+.9),.03,r.frame);b.put(Oval,at((q+s)/2,Q-1.5,y0+spring+.6),{.24,.3,.24},Lamp);}
                if(g.odds(.3)){Solid& o=b.put(Box,at((q+s)/2,Q+2.4,y0+3.3),{(s-q)*Q/2-.7,.03,1.4},Cloth);const double m=(q+s)/2;o.u={std::cos(m),0,-std::sin(m)};o.w={std::sin(m)*.94,-.34,std::cos(m)*.94};o.v=o.w.cross(o.u);}}
            b.ring(0,0,y0+spring+2.7,y1,Q+1.6,Q+1.6,2.2,r.wall);b.ring(0,0,y1-.4,y1,Q+2.2,Q+2.2,3,r.trim);b.ring(0,0,y0,y0+.35,R+13,R+13,23,r.trim);}
        else if(use==2){                                                     // open deck: the core is seen, slim columns, a rail, lamps; every storey a floor
            b.drum(0,0,y0,y1,Q-7,Q-7,r.wall);for(int s=0;s<k;++s){const double y=y0+4*s;b.ring(0,0,y,y+.3,R+9,R+9,20,s%2?int(Timber):r.trim);b.ring(0,0,y+1.32,y+1.4,R+8.8,R+8.8,.08,r.frame);
                for(int i=0;i<20;++i){const double q=2*pi*(i+.5*s)/20;b.rod(at(q,R+7.4,y),at(q,R+7.4,y+4),.24,r.wall);b.rod(at(q,R+8.76,y+.3),at(q,R+8.76,y+1.35),.035,r.frame);if(i%5==0)b.put(Oval,at(q,R+4,y+3.3),{.22,.26,.22},Lamp);}
                for(int i=0;i<5;++i)if(g.odds(.6)){const double q=g.of(0,6.28);const double w=g.of(1.6,3.2);Solid& o=b.put(Box,at(q,Q-4.6,y+1.7),{w,1.4,2.2},g.odds(.5)?int(Timber):r.wall);o.u={std::cos(q),0,-std::sin(q)};o.w={std::sin(q),0,std::cos(q)};}}}
        else {                                                               // stores: sheet walls with ribs and hoops, a stair round them, few openings
            b.drum(0,0,y0,y1,Q,Q,Plate);const int n=36;for(int i=0;i<n;++i){const double q=2*pi*i/n;b.rod(at(q,Q+.2,y0),at(q,Q+.2,y1),.28,r.frame);}for(double y=y0+2;y<y1;y+=4)b.ring(0,0,y-.2,y+.2,Q+.45,Q+.45,.5,r.trim);
            P last=at(0,Q+1.3,y0);const int m=std::max(8,int(h*2.2));for(int i=1;i<=m;++i){const P next=at(3.6*i/m,Q+1.3,y0+h*i/m);b.rod(last,next,.16,r.frame);b.rod(last+P{0,1.1,0},next+P{0,1.1,0},.05,r.frame);last=next;}}
    }
    int trunk(int v){                                                       // 250 m of mast: v 0,1 lived in, 2 open cage round the lifts
        const double R=v==0?34:v==1?27:14,y=-250;
        if(v<2){const int n=v?36:44;                                     // storeys in groups of 2 to 7, each group its own use, girth, face and wall; galleries, balconies, pipes between
            int last_use=0;
            for(int j=0;j<n;){int k=std::min(n-j,2+int(d.of(0,5.99)));if(n-j-k==1)++k;const double Q0=R+int(d.of(0,3.99))*3.;const int dress=dressOf(int(d.of(0,19.99)));const double top=-30-4.*j;
                Dice g_(unsigned(j)*131u+unsigned(v)*977u+unsigned(district_+2)*6151u+5u);const double pick_=g_.of(0,1),wide_=int(g_.of(0,5.99));int use_=pick_<.5?0:pick_<.72?1:pick_<.88?2:3;if(use_==last_use&&use_)use_=0;last_use=use_;const double Q=use_==2?R-9:use_==1?R+3:use_==3?R-3:R-6+3*wide_;if(std::getenv("PERI_MAST_ARMS"))std::printf("%s %d %d %.3f %.3f %.3f\n",wideRing_(j,v,use_)?"GALLERY":"LEDGE",v,district_,top+.35,R,Q);const double out_=wideRing_(j,v,use_)?R+13:std::max(Q+2.6,R+4.);{const bool wood_=d.odds(.3);b.ring(0,0,top-.5,top+.35,out_,out_,out_-R+10,wood_?int(Timber):(j+v)%2?r.wall:r.trim);}
                if(d.odds(.7)){const double o_=out_-.25;b.ring(0,0,top+1.35,top+1.43,o_+.05,o_+.05,.08,r.frame);for(int i=0;i<40;++i){const double q=2*pi*i/40;b.rod({o_*std::sin(q),top+.35,o_*std::cos(q)},{o_*std::sin(q),top+1.4,o_*std::cos(q)},.035,r.frame);}}
                const std::size_t was_s=b.all.size(),was_c=b.copies.size();for(int g=0;g<k;++g){const double y=top-4.*(g+1);if(d.odds(.13)){b.drum(0,0,y,y+4,Q-.6,Q-.6,d.odds(.5)?int(Copper):int(Plate));for(int i=0;i<24;++i){const double q=2*pi*i/24;b.box(Q*std::sin(q)-.3,Q*std::sin(q)+.3,y+.4,y+3.4,Q*std::cos(q)-.3,Q*std::cos(q)+.3,Dark);}}else{const auto draw35_=d.of(0,6);const auto draw34_=unsigned(d.next());{round(Q0);const Dice was=d;const int part=round(Q);d=was;b.place(part,{0,y,0},draw35_,1,1,1,draw34_);b.copies.back().dress=dress;}}
                    for(int i=0;i<5;++i)if(d.odds(.5)){const double q=d.of(0,2*pi),a=d.of(.10,.22);for(int c=-1;c<=1;++c){const double s=q+c*a/2;Solid& o=b.put(Box,{(Q+.9)*std::sin(s),y+.0,(Q+.9)*std::cos(s)},{Q*a/4+.1,.1,.9},r.trim);o.u={std::cos(s),0,-std::sin(s)};o.v={0,1,0};o.w=o.u.cross(o.v);const P ou_=o.u,ov_=o.v,ow_=o.w;Solid& h=b.put(Box,{(Q+1.75)*std::sin(s),y+.6,(Q+1.75)*std::cos(s)},{Q*a/4+.1,.5,.05},d.odds(.5)?r.frame:int(Cloth));h.u=ou_;h.v=ov_;h.w=ow_;}}}
                if(use_){b.all.erase(b.all.begin()+long(was_s),b.all.end());b.copies.erase(b.copies.begin()+long(was_c),b.copies.end());trunkUse(use_,top-4.*k,top-.5,R,Q,k,g_,dress);}
                j+=k;}
            for(int i=0;i<6;++i){const double q=d.of(0,2*pi),s=d.of(.3,.8);b.rod({(R+11)*std::sin(q),y+40,(R+11)*std::cos(q)},{(R+11)*std::sin(q),-4,(R+11)*std::cos(q)},s,d.odds(.5)?int(Copper):int(Plate));}
            b.flare(0,0,-30,0,12,R,R,false,r.wall,0);plated(-29,-1,R+.4,12.6,r.wall);b.loft(y,-30-4.*n,{0,0,12,12,12},{0,0,R-3,R-3,R-3},r.wall);plated(y+1,-31-4.*n,12.6,R-2.4,r.wall);}
        else for(int i=0;i<8;++i){const double q=2*pi*i/8,s=2*pi*(i+1)/8;const P u{std::sin(q),0,std::cos(q)},w{std::sin(s),0,std::cos(s)};b.rod(u*R+P{0,y,0},u*R,1.1,r.wall);for(int j=0;j<10;++j){b.rod(u*R+P{0,y+25*j,0},w*R+P{0,y+25*(j+1),0},.45,r.frame);}}
        if(v==2)for(int j=0;j<=10;++j)b.ring(0,0,y+25*j-.8,y+25*j,R+2,R+2,4,r.trim);
        for(int i=0;i<4;++i){const double q=pi/2*i+.3;b.drum((v==2?6:R+12)*std::sin(q),(v==2?6:R+12)*std::cos(q),y,0,2.6,2.6,Pane);}      // lifts in glass tubes
        return add();
    }
    int lens(){
        for(int i=0;i<18;++i)b.put(Oval,{0,650,0},{2200,650,330},r.skin,pi*i/18);
        for(int k=0;k<3;++k){const double R=520-150*k;b.ring(0,0,1292-6*k,1302+9*k,R,R,26,r.trim);for(int i=0;i<48;++i){const double q=2*pi*i/48;const P u{std::sin(q),0,std::cos(q)};b.tube(u*R+P{0,1302.+9*k,0},u*(R*.96)+P{0,1375.+30*k,0},u*(R-150)+P{0,1311.+30*k,0},1.1,r.trim);}}      // glazed garden decks on top
        for(int i=0;i<24;++i){const double q=2*pi*i/24;const P u{std::sin(q),0,std::cos(q)};b.tube(u*1700+P{0,235,0},u*900+P{0,-60,0},u*70+P{0,-160,0},2.4,r.frame);}
        b.ring(0,0,-168,-150,84,84,34,r.trim);return add();
    }
    int mast(){
        dressed_=true;small();static constexpr int zone[3][2]={{0,4},{1,3},{2,5}};      // by height: top, middle, foot; two kinds of builder in each
        const auto zoneAt=[&](int i){return std::min(2,i*3/std::max(1,r.sections));};std::vector<int> set_[3];for(int i=0;i<12;++i){const In in(*this,zone[i/4][i%2]);const auto draw37_=int(d.of(4,8.99));const auto draw36_=int(d.of(8,13.99));set_[i/4].push_back(hungNew_(draw37_,draw36_));}homes=set_[1];homesAll_.clear();for(int i=0;i<12;++i)homesAll_.push_back(set_[(i+1)%3][size_t(i/3)]);int t[3][3];for(int z=0;z<3;++z)for(int v=0;v<3;++v){if(v==2&&z){t[2][z]=t[2][0];continue;}const In in(*this,v==2?5:zone[z][v]);t[v][z]=trunk(v);}const int top=lens();const double size[4]={260*r.reach,420*r.reach,560*r.reach,760*r.reach};things();int a[4],kinds_[4][3];int lived_[4][3];for(int v=0;v<4;++v)for(int z=0;z<3;++z){homes=set_[z];const In in(*this,zone[z][v%2]);lived_[v][z]=arm(size[v],v,0);}homes=set_[1];for(int v=0;v<4;++v)for(int k_=0;k_<3;++k_){if(!k_){kinds_[v][0]=lived_[v][1];continue;}const In in(*this,k_==1?5:0);kinds_[v][k_]=arm(size[v],v,k_);}for(int v=0;v<4;++v)a[v]=kinds_[v][0];int last_=-1;
        // What carries it: one great lens; with the old one a smaller lens and five of six helpers round it, one of them lost; with the pale one two lenses above each other.
        if(r.wear==1){b.place(top,{0,0,0},0,.72,.72,.72,1);b.drum(0,0,-166,-109,48,48,r.trim);for(int j=0;j<6;++j){if(j==2)continue;const double s=2*pi*j/6+.3,k_=j%2?.34:.42,y=j%2?430:130;const P u{std::cos(s),0,-std::sin(s)},c=u*1900.+P{0,y,0};b.place(top,c,s,k_,k_*1.35,k_,unsigned(j+2));const P foot=c-u*(67*k_)+P{0,-159*k_*1.35,0};
                for(int e:{-1,1})b.rod(foot,{54*std::cos(s+e*.5),-114,-54*std::sin(s+e*.5)},.9,Dark);b.rod(foot,u*54.+P{0,-115,0},1.4,r.frame);}}
        else if(r.wear==2){b.place(top,{0,0,0},0,.80,.80,.80,1);b.drum(0,0,-166,-121,52,52,r.trim);b.place(top,{0,1150,0},.1,.62,.62,.62,2);b.drum(0,0,1015,1052,45,45,r.trim);}
        else b.place(top,{0,0,0});
        if(dressed_)d=Dice(unsigned(r.sections)*4099u+77u);      // own dice for the arms: a change to a house or the trunk moves no arm
        const int profile=int(d.of(0,2.99));                                    // where the long arms are: 0 under the lens, 1 in the middle, 2 at the foot
        for(int i=0;i<r.sections;++i){const int v=i%4==3?2:int(d.of(0,1.99));const double R=v==0?40:v==1?33:14;shades.push_back({Shade::Ring,v==2?"trunk, open cage":v==0?"trunk, thick":"trunk, thin",{0,-285-250.*i,0},{0,125,R}});const auto draw39_=d.of(0,6);const auto draw38_=unsigned(d.next());if(i)hub(-160-250.*i,zone[zoneAt(i)][0]);if(std::getenv("PERI_MAST_ARMS"))std::printf("SECTION %d %d %d\n",i,v,zoneAt(i));b.place(t[v][zoneAt(i)],{0,-160-250.*i,0},draw39_,1,1,1,draw38_);}
        shades.push_back({Shade::Ball,"lens",{0,650,0},{within(2200,330,18),650,within(2200,330,18)}});shades.push_back({Shade::Ball,"lens rim",{0,650,0},{2030,646,2030}});
        if(r.wear==1){                                                           // an arm left when its cables went: a stub with a torn deck, one whole arm without houses hanging lower
            const auto apart=[&](double A,int v){const Aside aside(*this);return arm(A,v);};const int stub=apart(150*r.reach,0);b.place(stub,P{26,-160-250.*(r.sections/2)+110,0},.9,1,1,1,3);for(int j=0;j<14;++j){const double x=26+150*r.reach+d.of(-8,26);const auto draw43_=P{x*std::cos(.9),-160-250.*(r.sections/2)+110+d.of(-14,3),-x*std::sin(.9)};const P draw42_{d.of(1,6),.5,d.of(1,4)};const auto draw41_=d.odds(.5)?int(Rust):r.wall;const auto draw40_=.9+d.of(-.5,.5);Solid& s=b.put(Box,draw43_,draw42_,draw41_,draw40_);s.v=P{d.of(-.5,.5),1,d.of(-.5,.5)}.unit();s.u=(s.u-s.v*s.u.dot(s.v)).unit();s.w=s.u.cross(s.v);}
            const auto keep=homes;homes={ruinHouse()};const int left=apart(420*r.reach,1);homes=keep;b.place(left,P{26*std::cos(3.6),-160-250.*(r.sections*2/3)+120,-26*std::sin(3.6)},3.6,1,1,1,4);}
        if(r.wear==2){                                                           // the new town: a star of six long arms near the foot, joined by a ring road
            const double y=-160-250.*(r.sections-2)+120;for(int j=0;j<6;++j){const double s=2*pi*j/6+.2;b.place(a[2],P{26*std::cos(s),y,-26*std::sin(s)},s,1,1,1,unsigned(60+j));}b.ring(0,0,y-1.4,y+.1,size[2]*.72,size[2]*.72,13,Pave);b.ring(0,0,y+.1,y+1.1,size[2]*.72,size[2]*.72,.15,r.frame);b.ring(0,0,y-9,y-1.4,size[2]*.72-3,size[2]*.72-3,7,r.wall);}
        double q=d.of(0,6);for(int i=1;i<r.sections;++i){const int n=i%5==0?3:d.odds(.35)?2:1;q+=2.4+d.of(-.3,.3);const double f=double(i)/r.sections,size_=profile==0?1.15-f:profile==1?1.1-2.0*std::abs(f-.5):.15+f;const int v=std::clamp(int(std::floor(4*size_-.4+d.of(-.7,.7))),0,3);for(int j=0;j<n;++j){const double s=q+2*pi*j/n;const double off=d.of(-6,6)*0;int k_=int(d.of(0,2.99));if(k_==last_)k_=(k_+1)%3;last_=k_;if(std::getenv("PERI_MAST_ARMS"))std::printf("ARM %d %d %d %.6f %.4f %.4f\n",i,v,k_,s,-160-250.*i,size[v]);b.place(k_?kinds_[v][k_]:lived_[v][zoneAt(i)],P{26*std::cos(s),-160-250.*i+off,-26*std::sin(s)},s,1,1,1,unsigned(d.next()));const double A=size[v]/2+26;shades.push_back({Shade::Beam,"arm deck",{A*std::cos(s),-168-250.*i,-A*std::sin(s)},{size[v]/2,8,11},s});shades.push_back({Shade::Beam,"arm houses",{A*std::cos(s),-196-250.*i,-A*std::sin(s)},{size[v]/2,20,14},s});}}
        const double y=-160-250.*r.sections;for(int k=0;k<3;++k){const double R=190-45*k,z=y-20-55*k;b.ring(0,0,z,z+5,R,R,14,r.trim);for(int j=0;j<8;++j){const double s=2*pi*(j+.5*k)/8;const P u{std::sin(s),0,std::cos(s)};b.rod(u*3+P{0,z+2,0},u*(R-7)+P{0,z+2,0},1.2,r.trim);b.rod(u*3+P{0,z+60,0},u*(R-7)+P{0,z+5,0},.7,r.frame);b.put(Oval,u*(R-2)+P{0,z+6.6,0},{.5,.5,.5},Lamp);}}
        b.drum(0,0,y-3,y+44,3.6,3.6,r.trim);b.loft(y-260,y,{0,0,3,3,1},{0,0,14,14,4},r.wall);return add();
    }
    // ---- the spinning city: a wheel about the y axis, floor 1750 m from the middle, one turn in 94 s. A piece has x along the rim, y towards the axis, z along the axis.
    void set(int part,P at,P u,P v,P w,unsigned seed){Copy c;c.part=part;c.at=at;c.u=u;c.v=v;c.w=w;c.seed=seed;b.copies.push_back(c);}
    static constexpr double floor_=1750,half=230;static constexpr int around=116;
    int rimPiece(int v){
        const double L=2*pi*floor_/around,h=L/2+1,s=L/(16*wide);
        b.box(-h,h,-16,-3.2,-half,half,r.wall);                                // the hoop in tension, under the soil
        for(int e:{-1,1}){
            double z=e*(half-4.);const double turn=e>0?0:pi;                      // houses step down from the side walls to the valley
            int n=int(d.of(12,17.99));for(int k=0;k<4;++k){const double deep_=d.of(20,30);const int f=front(n);z-=e*deep_;b.place(f,{e>0?-L/2:L/2,0,z},turn,s);b.box(-h,h,-3.2,4.*n,e>0?z+3.4:z-deep_,e>0?z+deep_:z-3.4,r.wall);b.place(rail,{-L/2,4.*n+1.2,z+e*.2},0,s);n=std::max(2,n-int(d.of(2,5.99)));}
            b.box(-h,h,-16,120,e>0?half-4:-half-6,e>0?half+6:-half+4,r.wall);
            b.box(-h,h,-3.2,0,e>0?24:-half+4,e>0?half-4:-24,Pave);                    // ground; gardens go here as beds of the plants' side
        }
        b.box(-h,h,-3.2,-2.4,-24,24,Pave);                                     // bed of the river, still dry
        if(v%4==0)b.arch(0,0,-2.4,9,38,3,30,8.6,Kit::Round,r.wall,pi/2);              // a bridge over it
        for(int i=0;i<4;++i){Solid& q=b.put(Arch,{-L/2+L*(i+.5)/4,120+half/4,0},{half+4,half/4,i?.5:1.6},r.trim);const double t=i?2.2:5,f[8]={0,-1,(half+4-t)/(half+4),2*(1-t/(half/2)),0,-1,1,2};std::copy(f,f+8,q.s);}      // ribs of the glass roof
        for(int i=0;i<6;++i)for(int e:{-1,1}){b.rod({-L/2+L*(i+.5)/6,0,e*30.},{-L/2+L*(i+.5)/6,5,e*30.},.08,r.frame);b.put(Oval,{-L/2+L*(i+.5)/6,5.2,e*30.},{.35,.35,.35},Lamp);}
        return add();
    }
    int wheel(){
        small();std::vector<int> p;for(int v=0;v<8;++v)p.push_back(rimPiece(v));
        for(int j=0;j<352;++j)b.place(round(22),{0,-150-4.*j,0},0,1,1,1,unsigned(d.next()));b.loft(-1610,-1560,{0,0,40,40,12},{0,0,22,22,7},r.wall);const int spoke=add();      // hangs towards the hub, inhabited all along
        for(int i=0;i<around;++i){const double q=2*pi*(i+.5)/around;const P out{std::sin(q),0,std::cos(q)},v=out*-1.,w{0,1,0};const auto draw45_=p[size_t(d.of(0,7.99))];const auto draw44_=unsigned(d.next());set(draw45_,out*floor_,v.cross(w),v,w,draw44_);}
        for(int i=0;i<6;++i){const double q=2*pi*i/6;const P out{std::sin(q),0,std::cos(q)},v=out*-1.,w{0,1,0};set(spoke,{0,0,0},v.cross(w),v,w,unsigned(i));for(int e:{-1,1})for(int k=1;k<4;++k)b.rod(out*(floor_-20)+P{0,e*half*k/3.2,0},out*300.+P{0,e*70.*k,0},1.2,r.frame);}
        b.ring(0,0,-half-6,half+6,floor_+17,floor_+17,1.5,r.trim);
        b.drum(0,0,-300,300,120,120,r.wall);for(int k=-7;k<=7;++k)b.place(round(150),{0,40.*k-2,0},.2*k,1,1,1,unsigned(d.next()));for(int e:{-1,1}){b.ring(0,0,e>0?300:-330,e>0?330:-300,210,210,70,r.trim);for(int j=0;j<12;++j){const double q=2*pi*j/12;b.rod({100*std::sin(q),e*310.,100*std::cos(q)},{205*std::sin(q),e*420.,205*std::cos(q)},4,r.wall);}b.ring(0,0,e>0?415:-430,e>0?430:-415,215,215,18,r.trim);}      // harbour at both ends
        for(int i=0;i<900;++i){const double q=d.of(0,2*pi),s=d.of(8,34);const P draw48_{(1850+d.of(-22,34))*std::sin(q),d.of(-half-50,half+50),(1850+d.of(-22,34))*std::cos(q)};const P draw47_{s,s*d.of(.6,.9),s*d.of(.7,1.1)};const auto draw46_=d.of(0,3);Solid& o=b.put(Oval,draw48_,draw47_,Quarry,draw46_);(void)o;}      // towed boulders as a shield, they do not turn with the wheel
        for(int k=0;k<5;++k)b.ring(0,0,-250+125*k-1.5,-250+125*k+1.5,1822,1822,3,r.frame);return add();
    }
};
inline Record record(const std::string& n){
    Record q;
    if(n=="ring")q.glassRibs=true;
    if(n=="ring-small"){q.radius=1500;q.bags=6;q.bays=90;q.bag=680;q.tall=520;q.above=1500;q.low=3;q.high=6;q.wall=Pale;q.arches=6;q.docks=1;q.stem=5;q.spokes=false;}
    if(n=="ring-old"){q.bags=16;q.bag=770;q.tall=640;q.above=1800;q.wall=Plate;q.trim=Rust;q.gores=12;q.low=4;q.high=11;q.arches=3;q.ribs=false;q.wear=1;}      // mended with old hull plate, more and smaller envelopes
    if(n=="ring-high"){q.radius=3000;q.bags=8;q.bays=180;q.bag=1130;q.tall=860;q.above=2500;q.low=11;q.high=19;q.stem=18;q.gores=24;q.arches=2;}             // few large envelopes, tall houses
    if(n=="ring-wide"){q.radius=6000;q.bags=18;q.bays=360;q.low=3;q.high=5;q.wall=Pale;q.trim=Copper;q.arches=8;q.docks=2;}                                      // low and long
    if(n=="mast-short"){q.sections=9;q.reach=1.5;q.wall=Pale;}
    if(n=="mast-old"){q.wall=Plate;q.trim=Rust;q.reach=.7;q.wear=1;}
    if(n=="mast-pale"){q.wall=Pale;q.trim=Bronze;q.sections=13;q.wear=2;}
    if(n=="ring-pale"){q.wall=Pale;q.trim=Copper;q.wear=2;}
    return q;
}
}
namespace civ {
inline std::vector<Copy> skyPieces(HouseKit& kit,const std::string& name,P at,double spin,double size,unsigned seed){
    const bool ring=!name.compare(0,4,"ring"),mast=!name.compare(0,4,"mast"),wheel=!name.compare(0,5,"wheel");if(!ring&&!mast&&!wheel)return {};
    sky::Maker m(kit,sky::record(name),seed);const int whole=ring?m.city():mast?m.mast():m.wheel();Build b;b.place(whole,at,spin,size,size,size,seed);return std::move(b.copies);
}
}
