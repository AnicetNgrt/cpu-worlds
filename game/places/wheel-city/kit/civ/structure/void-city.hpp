#pragma once
#include <cstdlib>
// The three places without weight or with made weight, from PLANS.md: B spinning city, C shipyard, D boulder village.
// Same maker, kit, house rows and beds as sky-city.hpp. Metres. The wheel and the yard have their long axis along y.
#include "sky-city.hpp"
#include "fresh1/door.hpp"      // furnished blocks of af68ac646ef02ed92, frozen copy of 22 December, 19:15
#include "shore1/shore_use.hpp"
#include <map>
#include <cstring>
#include <cstdio>
#include <mutex>
#include "rock.hpp"
namespace civ::sky {
struct Drift:Maker {
    using Maker::Maker;
    int store(){return add();}
    void whole(){small();bays(true);bays(false);things();}
    // A copy with free axes: y of the part along `up`, z along `out`.
    void stand(int part,P at,P up,P out,unsigned seed,int dress=0){const P v=up.unit(),w=(out-v*out.dot(v)).unit();Maker::set(part,at,v.cross(w),v,w,seed);b.copies.back().dress=dress;}
    static P around_(double a,double R,double y){return {R*std::sin(a),y,R*std::cos(a)};}
    void slab(P c,P h,P u,P v,int m){Solid& q=b.put(Box,c,h,m);q.u=u.unit();q.v=(v-q.u*v.dot(q.u)).unit();q.w=q.u.cross(q.v);}

    // ================= B. the spinning city: floor 1750 m from the axis, 460 m wide, one turn in 94 s
    // A piece: x along the rim, y towards the axis (up for those who live there), z along the axis; the river runs along x at z = 0.
    static constexpr int pieces_=120,spokes_=6;
    static constexpr double rim=1750,side_=230,wall_=120,bed_=-4.2;
    enum Folk {Water,Gardens,Harbour};
    static Folk folk(int i){return Folk(i*3/pieces_);}
    static bool foot(int i){return i%(pieces_/spokes_)==0||i%(pieces_/spokes_)==pieces_/spokes_-1;}       // the two pieces a spoke stands on
    static bool weir(int i){return i%(pieces_/spokes_)==pieces_/spokes_/2;}
    static double level(int i){const int n=pieces_/spokes_;return -.6-.5*((i+n-n/2)%pieces_/n);}      // water sinks by half a metre at every weir; at the last one the pumps lift it
    void stairs(double x0,double x1,double y0,double y1,double z,int e){const int n=std::max(1,int(std::lround((y1-y0)/.17)));for(int i=0;i<n;++i){const double a=z-e*.3*(n-i),c=z+.01*e;b.box(x0,x1,y0+(y1-y0)*i/n-.01,y0+(y1-y0)*(i+1)/n,std::min(a,c),std::max(a,c),Pave);}}
    // One furnished block, 42 by 40 m, front to -z, streets in front and behind: rooms, stairs, courts and lamps by af68ac646ef02ed92.
    // Water people live in the ring houses, gardeners in the earth terraces, harbour people in hulls. Made once per seed, on eight threads.
    static constexpr int sorts_=4;
    struct Made {std::vector<Solid> all;std::vector<civ::fresh::Bed> beds;};
    static const Made& homeBlock(int folk,int v){
        static Made made[3*sorts_];static std::once_flag once;
        std::call_once(once,[]{std::atomic<int> next{0};const auto work=[&]{for(int i;(i=next++)<3*sorts_;){civ::fresh::Order o;const int f=i/sorts_;o.kind=f==Water?"ring":f==Gardens?"gardeners":"ship";o.plot={42,40,0,0,5};o.seed=unsigned(11+i%sorts_*7+f);auto h=civ::fresh::raise(o);const int m=f==Water?Sand:f==Gardens?Earth:Quarry;for(const auto& l:civ::fresh::levels(*h))h->b.box(l.x0,l.x1,l.y-1.5,l.y-.012,l.z0,l.z1,m);made[i]={std::move(h->b.all),std::move(h->beds)};}};
            std::vector<std::thread> crew;for(int i=0;i<7;++i)crew.emplace_back(work);work();for(auto& q:crew)q.join();});
        return made[folk*sorts_+v%sorts_];
    }
    int blocks_[3*sorts_]={};
    int homes(int folk,int v){
        int& at=blocks_[folk*sorts_+v%sorts_];if(at)return at;const Aside aside(*this);const Made& m=homeBlock(folk,v);b.all=m.all;
        for(const auto& q:m.beds){const double s=std::abs(std::sin(q.yaw)),c=std::abs(std::cos(q.yaw));if(s>.1&&c>.1)continue;const double x=c>.5?q.hx:q.hz,z=c>.5?q.hz:q.hx;b.bed(q.at.x-x,q.at.x+x,q.at.y,q.at.z-z,q.at.z+z,q.soil,8,.6,.8,q.hangs);}      // round beds of the ring courts stay bare for now
        return at=add();
    }
    // Open land between the houses: a winding path of slabs, a pond behind a low rim, meadow and trees round it, benches, lamps. e: side of the river.
    void path(double x0,double z0,double x1,double z1,double g,double wave,double wide_){const int n=std::max(3,int(std::hypot(x1-x0,z1-z0)/1.35));const double dx=x1-x0,dz=z1-z0,l=std::hypot(dx,dz),ax=dz/l,az=-dx/l;for(int i=0;i<n;++i){const auto at=[&](double q){return P{x0+dx*q+ax*wave*std::sin(q*2*pi),g,z0+dz*q+az*wave*std::sin(q*2*pi)};};const P a=at(double(i)/n),c=at((i+1.)/n),u=(c-a).unit();const auto draw1_=(a+c)*.5+P{0,.05+d.of(-.012,.012),0};const P draw0_{(c-a).size()/2-.03,.09,wide_*d.of(.92,1.08)};slab(draw1_,draw0_,u,{0,1,0},Pave);}}
    void park(double x0,double x1,double g,double z0,double z1,int e,bool wet){
        const auto Z=[&](double z){return e*z;};b.box(x0,x1,g-1.5,g+.02,std::min(Z(z0),Z(z1)),std::max(Z(z0),Z(z1)),Leaf);
        const double R=wet?std::min((x1-x0)*.26,(z1-z0)*.27)*d.of(.8,1.05):0,cx=(x0+x1)/2+d.of(-.12,.12)*(x1-x0),cz=(z0+z1)/2+d.of(-.1,.1)*(z1-z0),wave=(x1-x0)*d.of(.20,.28)*(d.odds(.5)?1:-1),mid=(x0+x1)/2;
        const auto way=[&](double z){const double q=(z-z0)/(z1-z0);return mid+(wet?R+2.6+std::abs(wave)*.25*std::sin(q*pi)+(std::abs(q-.5)<.5?0:0):0)*std::sin(q*pi)+(wet?0:wave*std::sin(q*2*pi));};
        P last{way(z0),g,z0};for(int i=1;i<=30;++i){const double z=z0+(z1-z0)*i/30;const P now{way(z),g,z};const P a{last.x,g,Z(last.z)},c{now.x,g,Z(now.z)};slab((a+c)*.5+P{0,.05,0},{(c-a).size()/2+.05,.10,1.25},c-a,{0,1,0},Pave);last=now;}
        if(wet){
            for(int i=0;i<44;++i){const double q=2*pi*i/44,s=d.of(.35,.7);b.put(Oval,{cx+(R+.2)*std::cos(q),g+.12,Z(cz)+(R+.2)*std::sin(q)},{s*1.2,s*.75,s},d.odds(.3)?int(Granite):int(Ashlar),q);}
            b.bed(cx-R,cx+R,g+.30,Z(cz)-R,Z(cz)+R,-1,1,0,0);                       // soil -1: water, drawn by the form wheel-pools
            b.box(cx+R*.2,cx+R+2.4,g+.45,g+.58,Z(cz)-1.1,Z(cz)+1.1,Timber);for(double q:{.25,.62})for(double z:{-1.,1.})b.rod({cx+R*q,g,Z(cz)+z},{cx+R*q,g+1.4,Z(cz)+z},.07,Timber);      // a jetty
        }
        const int nx=std::max(2,int((x1-x0)/2.6)),nz=std::max(2,int((z1-z0)/2.6));const double sx=(x1-x0)/nx,sz=(z1-z0)/nz;      // meadow right up to the path and the shore; care 3: see land() in my-forms.hpp
        for(int j=0;j<nz;++j){const double z=z0+(j+.5)*sz;double from=0;bool open=false;for(int i=0;i<=nx;++i){const double x=x0+(i+.5)*sx;const bool off=i==nx||std::abs(x-way(z))<sx/2+1.2||(wet&&std::hypot(x-cx,z-cz)<R+sx*.5+.4);if(off){if(open)b.bed(from,x0+i*sx,g+.02,Z(z)-sz/2,Z(z)+sz/2,1.2,14,.6,3);open=false;}else if(!open){open=true;from=x0+i*sx;}}}
        for(int i=0;i<3;++i){const double z=z0+(z1-z0)*(i+.5)/3,x=way(z)+1.9;b.rod({x,g,Z(z)},{x,g+3.6,Z(z)},.06,r.frame);b.put(Oval,{x,g+3.8,Z(z)},{.2,.2,.2},Lamp);b.box(x-.9+3,x+.9+3,g+.4,g+.47,Z(z)-.25,Z(z)+.25,Timber);for(double q:{-.7,.7})b.box(x+3+q-.06,x+3+q+.06,g,g+.4,Z(z)-.2,Z(z)+.2,r.frame);}
    }
    // A square: paving in rings, a well with water, trees in a circle, stalls and tables under cloth.
    void place_(double x0,double x1,double g,double z0,double z1,int e){
        const double cx=(x0+x1)/2,cz=e*(z0+z1)/2,R=std::min(x1-x0,z1-z0)/2-1;b.box(x0,x1,g-1,g+.03,cz-(z1-z0)/2,cz+(z1-z0)/2,Pave);for(int k=0;k<4;++k)b.ring(cx,cz,g,g+.05+.004*k,R*(.35+.2*k),R*(.35+.2*k),.5,k%2?int(Granite):int(r.trim));
        for(int k=0;k<3;++k)b.ring(cx,cz,g,g+.16*(3-k),4.6+.4*k,4.6+.4*k,k?.45:.8,Granite);b.bed(cx-3.6,cx+3.6,g+.36,cz-3.6,cz+3.6,-1,1,0,0);b.drum(cx,cz,g,g+2.2,.35,.35,Granite);b.put(Oval,{cx,g+2.5,cz},{.7,.35,.7},Bronze);
        for(int i=0;i<9;++i){const double q=2*pi*(i+.5)/9,x=cx+R*.70*std::cos(q),z=cz+R*.70*std::sin(q);b.ring(x,z,g,g+.45,1.35,1.35,.2,Ashlar);b.bed(x-.95,x+.95,g+.4,z-.95,z+.95,1.2,12,.6,.8);const double u=cx+R*.88*std::cos(q+.33),v=cz+R*.88*std::sin(q+.33);if(d.odds(.7)){const auto draw3_=stall[int(d.of(0,2.99))];const auto draw2_=unsigned(d.next());b.place(draw3_,{u,g,v},-q,1,1,1,draw2_);}}
        for(int i=0;i<6;++i){const double q=2*pi*i/6+.2,x=cx+R*.47*std::cos(q),z=cz+R*.47*std::sin(q);b.rod({x,g,z},{x,g+4,z},.07,r.frame);b.put(Oval,{x,g+4.2,z},{.24,.24,.24},Lamp);}
    }
    bool overgrown=false;                                                       // a quarter given up two generations ago: its houses were taken down for the stone, woods grew in the plots
    double lift_=0;                                                             // roof bay 21, renewed after a stone broke it: 16 m higher
    int age_=1,nature_=0;                                                      // age: 0 ring stone and brick, 1 thin stone and wood, 2 cloth, tin and bamboo (history, wheel-2.json); nature: 1 wood, 2 fields, 3 meadow
    static int ageOf(int i){static const char* const q="001111222110001122211001122211001111222110001122211001111222110011122110";return q[i*72/pieces_]-'0';}      // plot by plot, 72 of 5 degrees
    static int natureOf(int i){const int k=i%(pieces_/3);return k>=3&&k<=9?(k<6?1:k<8?3:1):k>=23&&k<=29?(k<27?2:3):0;}      // 42 of 120 pieces
    // The side of the valley: no wall but a hill of houses, 60 m deep and 70 to 110 m high. Every stack of 2 to 4 windows has its own yards, terraces 5 to 14 m deep and height;
    // between them ravines with stairs and a lift, falls that drop from pool to pool, and in three places a public hall.
    void hillside(int e,double L,double z0,double g,bool hall){
        const auto B=[&](double x0,double x1,double y0,double y1,double za,double zb,int m){if(zb>za&&y1>y0)b.box(x0,x1,y0,y1,e>0?za:-zb,e>0?zb:-za,m);};
        const auto D=[&](double x0,double x1,double y,double za,double zb,double soil,double head,bool hang){if(zb>za+.3)b.bed(x0,x1,y,e>0?za:-zb,e>0?zb:-za,soil,head,.6,.7,hang);};
        const int cells=14;const double cw=L/cells,back=side_-4;const int rock[3]={Quarry,Ashlar,Tuff};B(-L/2-.6,L/2+.6,bed_-1,g,z0,back,Earth);int was=-1;bool gap=true;
        for(int c=0;c<cells;){
            const double xa=-L/2+c*cw;
            if(hall&&c==3){                                                      // the hall: a vault 44 m wide and 42 m high, open to the valley, steps before it, columns, galleries, trees on its roof
                const double xb=xa+8*cw,xm=(xa+xb)/2;b.arch(xm,e*(z0+30),g,g+50,(xb-xa)/2,24,21,42,Kit::Round,r.wall);B(xa,xb,g,g+50,z0+54,back,r.wall);B(xm-21,xm+21,g,g+.9,z0+6,z0+54,Pave);for(int s=0;s<5;++s)B(xm-24-s*.5,xm+24+s*.5,g,g+.9-.18*s,z0+6-.45*(s+1),z0+6-.45*s,Granite);
                for(int s:{-1,1})for(int i=0;i<7;++i){const double z=e*(z0+9+6.6*i),x=xm+s*15.5;b.drum(x,z,g+.9,g+2,1.05,1.05,Granite);b.drum(x,z,g+2,g+16,.72,.72,Ashlar);b.drum(x,z,g+16,g+17,1.1,1.1,Bronze);b.rod({x,g+13,z},{x-s*1.6,g+13,z},.06,Bronze);b.put(Oval,{x-s*1.8,g+12.7,z},{.42,.42,.42},Lamp);}
                for(int s:{-1,1})B(xm+s*18.2-2.8,xm+s*18.2+2.8,g+17,g+17.6,z0+7,z0+54,Timber);for(int i=0;i<6;++i){const auto draw7_=stall[int(d.of(0,2.99))];const P draw6_{xm+d.of(-9,9),g+.9,e*(z0+12+6.5*i)};const auto draw5_=d.of(0,6);const auto draw4_=unsigned(d.next());b.place(draw7_,draw6_,draw5_,1,1,1,draw4_);}
                for(int i=0;i<4;++i)B(xm-20,xm+20,g+8.+7*i,g+8.3+7*i,z0+53.2,z0+54.1,r.trim);B(xa,xb,g+50,g+51.1,z0+6,z0+6.3,Granite);D(xa+1,xb-1,g+50.02,z0+7,z0+28,1.3,14,false);D(xa+1,xb-1,g+50.02,z0+32,back-1,1.3,12,false);c+=8;gap=false;continue;}
            if(!gap&&c<cells-1&&!(hall&&c==2)&&d.odds(.30)){                              // one window wide: a ravine
                const double xb=xa+cw,xm=(xa+xb)/2;gap=true;++c;
                if(d.odds(.55)){                                                  // stairs, a landing every 4 m, crossings to the terraces, a lift at the end
                    double y=g,z=z0+1;for(;z<back-14;){stairs(xa+1.6,xb-1.6,y,y+4,e*(z+7.1),e);B(xa,xa+1.6,y,y+4.9,z,z+7.1,Quarry);B(xb-1.6,xb,y,y+4.9,z,z+7.1,Quarry);B(xa+1.6,xb-1.6,g-1,y,z,z+7.1,Quarry);D(xa+.1,xa+1.5,y+4.85,z+.2,z+6.9,.7,4,true);D(xb-1.5,xb-.1,y+4.85,z+.2,z+6.9,.7,4,true);y+=4;z+=7.1;B(xa,xb,g-1,y,z,z+3,Granite);b.rod({xm,y,e*(z+1.5)},{xm,y+3.4,e*(z+1.5)},.06,r.frame);b.put(Oval,{xm,y+3.6,e*(z+1.5)},{.22,.22,.22},Lamp);z+=3;}
                    B(xa,xb,g-1,y,z,back,Quarry);const double top=d.of(70,100);b.drum(xm,e*(back-3),y,top,1.7,1.7,Pane);for(double u=y;u<top;u+=8)b.ring(xm,e*(back-3),u-.2,u+.2,1.95,1.95,.3,r.frame);for(int s:{-1,1})b.rod({xm+s*1.8,y,e*(back-3)},{xm+s*1.8,top+1,e*(back-3)},.16,r.frame);b.drum(xm,e*(back-3),top,top+1.4,2.4,2.4,Copper);
                }else{                                                            // the falls: water let down from the pumps' tank to the river, pool by pool
                    double y=g+.4,z=z0+4;B(xa,xb,g-1,g+.4,z0,z,Quarry);const auto pool=[&](double za,double zb,double yy){b.bed(xm-(zb-za)/2*.9,xm+(zb-za)/2*.9,yy+.12,e>0?za:-zb,e>0?zb:-za,-1,1,0,0);};pool(z0+.4,z0+3.8,y);
                    while(z<back-6&&y<96){const double dy=d.of(11,22),s=d.of(6,13),zn=std::min(back,z+s);double x=xa;while(x<xb-.05){const double w=std::min(xb-x,d.of(1.2,3)),mid=std::abs((x+w/2-xm)/cw);const auto draw10_=y+dy+(mid>.3?d.of(.3,2.4):-.05);const auto draw9_=z+(mid>.3?-d.of(.2,1.6):d.of(0,.5));const auto draw8_=rock[int(d.of(0,2.99))];B(x,x+w,g-1,draw10_,draw9_,back,draw8_);x+=w;}
                        b.bed(xm-1.5,xm+1.5,y,e*(z-.45)-.05,e*(z-.45)+.05,-2,dy,0,0);y+=dy;pool(z+.6,std::min(zn-.3,z+4),y);D(xa+.2,xm-1.8,y+.3,z+.4,zn-.4,.8,7,true);D(xm+1.8,xb-.2,y+.3,z+.4,zn-.4,.8,7,true);z=zn;}
                }
                continue;}
            int n=std::min(cells-c,2+int(d.of(0,2.99)));if(hall&&c<3)n=std::min(n,3-c);if(cells-c-n==1&&!hall)++n;gap=false;const double xb=xa+n*cw,crown=d.of(66,108);int set=0;do set=int(d.of(0,19.99));while(set==was);was=set;
            double y=g,z=z0+d.of(.5,9);D(xa+.4,xb-.4,g+.02,z0+.3,z-1.4,1.1,9,false);const int kind=int(d.of(0,1.99)),wall=age_==0?int(Ashlar):age_==1?int(r.wall):int(Earth);
            while(y<crown){
                int m=2+int(d.of(0,3.4));if(z>back-13||crown-y<12)m=std::max(1,int((crown-y)/4));if(y+4*m>wall_-2)m=int((wall_-2-y)/4);if(m<1)break;const int odd=int(d.of(0,n-.01));const bool shut=d.odds(.12);const int dress=100+(d.odds(.7)?set:int(d.of(0,19.99)));
                for(int j=0;j<m;++j){const int deep=d.odds(.3)?int(d.of(0,n-.01)):-1;for(int q=0;q<n;++q){const double u=xa+q*cw,yy=y+4*j;const bool in=q==deep||(shut&&j==m-1);const double zz=in?z+3.2:z;
                        if(in){B(u,u+cw,yy,yy+.22,z-.1,zz+3.4,r.trim);B(u,u+.35,yy,yy+4,z,zz+.2,wall);B(u+cw-.35,u+cw,yy,yy+4,z,zz+.2,wall);B(u,u+cw,yy+3.62,yy+4,z,zz+3.4,wall);B(u+.35,u+cw-.35,yy+.22,yy+1.2,z,z+.12,d.odds(.5)?int(Granite):r.frame);}
                        b.place(bay[q==odd?2:(j+kind)%4?kind:1-kind],{e>0?u:u+cw,yy,e*zz},e>0?0:pi,cw/wide,1,1,unsigned(d.next()));b.copies.back().dress=dress;}}
                B(xa,xb,y,y+4*m,z+6.7,back,wall);for(double x:{xa,xb})B(x-.22,x+.22,y,y+4*m+1,z-.35,z+7,wall);B(xa+.2,xb-.2,y,y+4*m,z+3.4,z+6.7,wall);if(shut||true){}
                y+=4*m;const double s=std::min(d.of(5,14),back-3.5-z);if(s<2){B(xa,xb,y,y+.3,z-.3,back,r.trim);D(xa+.4,xb-.4,y+.28,z+.2,back-.3,.8,6,true);break;}
                B(xa,xb,y-.3,y+.04,z-.3,z+s+.1,Pave);B(xa,xb,y,y+.95,z-.3,z-.06,d.odds(.5)?wall:int(Granite));D(xa+.4,xb-.4,y+.35,z+.05,z+1.5,.6,5,true);if(s>7)D(xa+.6,xa+(xb-xa)*d.of(.35,.8),y+.1,z+2.8,z+s-2.4,1.2,11,false);
                if(d.odds(.4)){const double w=d.of(2.4,4),x=xb-1-w;const int cl[4]={Cloth,Saffron,Indigo,Rose};Solid& a=b.put(Box,{x+w/2,y+2.7,e*(z+s-1.4)},{w/2,.02,1.5},cl[int(d.of(0,3.99))]);a.v=P{0,.97,-.24*e}.unit();a.w=P{0,.24*e,.97}.unit();a.u=a.v.cross(a.w);for(double q:{x+.1,x+w-.1})b.rod({q,y,e*(z+s-2.8)},{q,y+2.4,e*(z+s-2.8)},.03,Timber);}
                z+=s;}
            c+=n;
        }
        B(-L/2-.6,L/2+.6,wall_-2.2,wall_,side_-7,side_,r.trim);
    }
    // The oldest side: rows of stone houses on arches, each row on the roof line of the last, gardens and stair lanes between. Thick walls, small windows, pitched roofs.
    void oldHill(int e,double L,double z0,double g){
        const auto B=[&](double x0,double x1,double y0,double y1,double za,double zb,int m){if(x1>x0&&zb>za&&y1>y0)b.box(x0,x1,y0,y1,e>0?za:-zb,e>0?zb:-za,m);};const double back=side_-4;
        const auto D=[&](double x0,double x1,double y,double za,double zb,double soil,double head){if(zb>za+.3)b.bed(x0,x1,y,e>0?za:-zb,e>0?zb:-za,soil,head,.6,.7,true);};
        const double lane=d.of(-L*.2,L*.2);double y=g,z=z0;const double deep=(back-z0)/3;
        for(int k=0;k<3;++k){const double up=k<2?d.of(15,19):0,za=z+d.of(1.6,3);for(int s:{-1,1}){const double xa=s<0?-L/2:lane+2.4,xb=s<0?lane-2.4:L/2;double x=xa;while(x<xb-6){double w=std::min(xb-x,d.of(16,30));if(xb-x-w<9)w=xb-x;const double in=d.of(0,1.6);stoneHouse(x+.05,x+w-.05,y,za+in,e);D(x+.5,x+w-.5,y+.03,z+.2,za+in-.4,.7,5);x+=w;}}
            B(-L/2-.6,L/2+.6,g-1,y,z,back,k?int(Quarry):int(Earth));
            B(lane-2.4,lane+2.4,y-.5,y+.04,z,z+deep,Pave);if(k<2){stairs(lane-2.2,lane+2.2,y,y+up,e*(z+deep),e);
                const double r0=z+deep;B(-L/2-.6,L/2+.6,y+up-.3,y+up+.02,r0,r0+2.4,Granite);for(double x=-L/2;x<L/2-3;x+=d.of(3,6))if(std::abs(x-lane)>5)D(x,x+2.6,y+up+.02,r0+.1,r0+.9,.6,4);}
            y+=up;z+=deep;}
        for(int j=0;j<6;++j){const double yy=y+26+j*9.;if(yy>wall_-4)break;for(double x=-L/2+d.of(0,3);x<L/2-6;){const double w=d.of(5,14);B(x,std::min(L/2,x+w),yy-.5,yy,back-1.5,back,Quarry);D(x+.1,std::min(L/2,x+w)-.1,yy,back-1.45,back-.1,.6,6);x+=w+d.of(1,9);}}      // ledges in the bare rock above, overgrown
    }
    // The newest side: earth steps with houses of bamboo, cloth and tin, ladders, water butts; nothing heavy, because the hoop there carries no more.
    void lightHill(int e,double L,double z0,double g){
        const auto B=[&](double x0,double x1,double y0,double y1,double za,double zb,int m){if(x1>x0&&zb>za&&y1>y0)b.box(x0,x1,y0,y1,e>0?za:-zb,e>0?zb:-za,m);};const double back=side_-4;const int parts=4;
        const auto D=[&](double x0,double x1,double y,double za,double zb,double soil,double head){if(zb>za+.3)b.bed(x0,x1,y,e>0?za:-zb,e>0?zb:-za,soil,head,.6,.7,true);};
        for(int q=0;q<parts;++q){const double xa=-L/2+q*L/parts,xb=xa+L/parts;double y=g,z=z0;B(xa-(q?0:.6),xb+(q==parts-1?.6:0),g-1,y,z,back,Earth);for(int k=0;z<back-12;++k){const double s=d.of(11.6,13.5),up=d.of(4.5,10.5);lightRow(xa+.3,xb-2.4,y,z,z+11,e);D(xb-2.,xb-.3,y+.03,z+.5,z+s-3.4,.7,5);
                z+=s;if(z>back-3)break;const double ny=y+up;B(xa,xb,y-.5,ny,z,back,k%2?int(Tuff):int(Quarry));B(xa,xb,ny-.02,ny+.03,z,back,Earth);D(xa+.3,xb-2.6,ny+.02,z+.05,z+.85,.6,4);
                for(int g_:{0,1})b.rod({xb-1.9+.5*g_,y,e*(z-1.5)},{xb-1.9+.5*g_,ny+1,e*(z+.05)},.035,Timber);for(double v=.3;v<up;v+=.32)b.rod({xb-1.9,y+v,e*(z-1.5+1.55*v/(up+1))},{xb-1.4,y+v,e*(z-1.5+1.55*v/(up+1))},.022,Timber);      // ladder
                if(d.odds(.6)){const auto draw12_=xa+d.of(2,5);const auto draw11_=d.odds(.5)?int(Timber):int(Plate);b.drum(draw12_,e*(z-1.2),y,y+1.3,.55,.55,draw11_);}y=ny;}
            for(double yy=y+9;yy<wall_-6;yy+=d.of(7,10))for(double x=xa+.2;x<xb-3;){const double w=std::min(xb-x-.1,d.of(4,11));b.box(x,x+w,yy-.12,yy,e>0?back-1.7:-back,e>0?back:-back+1.7,Timber);for(double u:{x+.1,x+w-.1})b.rod({u,yy-2.2,e*back},{u,yy-.1,e*(back-1.6)},.06,Timber);if(d.odds(.75)){b.box(x+.1,x+w-.1,yy,yy+.45,e>0?back-1.6:-back+.9,e>0?back-.9:-back+1.6,Timber);D(x+.15,x+w-.15,yy+.43,back-1.55,back-.95,.45,5);}x+=w+d.of(.5,6);}}      // hanging gardens on brackets
    }
    // Light houses of the newest quarters: bamboo frame, walls of cloth and mats, a tin or cloth roof; the wheel can carry no more weight here.
    void lightRow(double xa,double xb,double g,double z0,double z1,int e){
        for(double z=z0+1.5;z<z1-8;z+=d.of(12.5,15))for(double x=xa+d.of(0,1.5);x<xb-6;){const double w=std::min(xb-x,d.of(5.5,10)),dp=d.of(7,9.5),za=z+d.of(-.8,.8);const int m=d.odds(.35)?2:1;const double H=2.8*m+.4;const int skin_[6]={Cloth,Wool,Timber,Saffron,Sage,Olive},s=skin_[int(d.of(0,5.99))],t=d.odds(.6)?int(Timber):int(Wool);const auto Z=[&](double q){return e*q;};
            b.box(x,x+w,g,g+.4,std::min(Z(za),Z(za+dp)),std::max(Z(za),Z(za+dp)),Timber);for(double u=x+.1;u<x+w+.05;u+=(w-.2)/3)for(double v:{za+.1,za+dp-.1})b.rod({u,g,Z(v)},{u,g+H+(v<za+1?.9:.0),Z(v)},.055,Timber);
            const bool bare=x+w>xb-7;if(bare)for(int i=0;i<22;++i)b.rod({x+.4,g+.5+.11*(i/6),Z(za-1.9+.13*(i%6))},{x+w-.5+d.of(-.6,.3),g+.5+.11*(i/6),Z(za-1.9+.13*(i%6))},.05,Timber);      // the last one is not finished: frame, floor, a stack of bamboo
            const auto wall=[&](double x0,double x1,double y0,double y1,double v0,double v1,int q){if(bare&&y1-y0>1)return;b.box(x0,x1,y0,y1,std::min(Z(v0),Z(v1)),std::max(Z(v0),Z(v1)),q);};wall(x+.1,x+w*.38,g+.4,g+H,za+.14,za+.18,s);wall(x+w*.62,x+w-.1,g+.4,g+H,za+.14,za+.18,s);wall(x+w*.38,x+w*.62,g+2.6,g+H,za+.14,za+.18,t);wall(x+.1,x+w-.1,g+.4,g+H,za+dp-.18,za+dp-.14,t);for(double u:{x+.12,x+w-.16})wall(u,u+.04,g+.4,g+H,za+.15,za+dp-.15,u<x+1?s:t);if(m==2)wall(x-.1,x+w+.1,g+3,g+3.12,za-1.1,za+dp-.1,Timber);
            wall(x+w*.40,x+w*.60,g+.4,g+2.5,za+1.4,za+1.45,Dark);const int roof=d.odds(.5)?int(Plate):d.odds(.5)?int(Rust):int(Cloth);Solid& r_=b.put(Box,{x+w/2,g+H+.55,Z(za+dp/2-.3)},{w/2+.4,.04,dp/2+.9},roof);r_.v=P{0,1,.1*e}.unit();r_.w=P{0,-.1*e,1}.unit();r_.u=r_.v.cross(r_.w);
            b.rod({x+w*.5,g+2.4,Z(za+.3)},{x+w*.5,g+2.4,Z(za-.5)},.02,Timber);b.put(Oval,{x+w*.5,g+2.25,Z(za-.5)},{.14,.17,.14},Lamp);if(d.odds(.6))b.bed(x+.3,x+w-.3,g+.05,std::min(Z(za+dp+.4),Z(za+dp+2.6)),std::max(Z(za+dp+.4),Z(za+dp+2.6)),.6,4,.6,.7);x+=w+d.of(.6,2.6);}
    }
    // Land without houses.
    void wild(double x0,double x1,double g,double z0,double z1,int e){
        const auto Z0=std::min(e*z0,e*z1),Z1=std::max(e*z0,e*z1);if(nature_==3){park(x0,x1,g,z0,z1,e,d.odds(.6));return;}
        if(nature_==1){                                                          // a wood: high in the middle, lower and denser at its edges, ferns below, a path through it (land() leaves it free: same curve)
            b.box(x0,x1,g-1.5,g+.02,Z0,Z1,Bark);b.bed(x0,x1,g+.02,Z0,Z1,1.6,19,.6,4);
            double z=(Z0+Z1)/2;for(int i=1;i<=34;++i){const double a=x0+(x1-x0)*(i-1)/34,c=x0+(x1-x0)*i/34,z2=(Z0+Z1)/2+9*std::sin(i*.33);slab({(a+c)/2,g+.05,(z+z2)/2},{std::hypot(c-a,z2-z)/2+.05,.1,1.1},P{c-a,0,z2-z},{0,1,0},Pave);z=z2;}return;}
        b.box(x0,x1,g-1.5,g+.02,Z0,Z1,Leaf);                                     // fields: one crop each, in rows; hedges and a green track between them
        int was=-1;for(double x=x0+1;x<x1-9;){double w=std::min(x1-x-1,d.of(13,30));if(x1-x-1-w<10)w=x1-x-1;int crop;do crop=int(d.of(0,3.99));while(crop==was);was=crop;const double cut=d.odds(.5)?Z1:Z0+(Z1-Z0)*d.of(.35,.65);
            for(int half=0;half<2;++half){const double za=half?cut+1.6:Z0+.6,zb=half?Z1-.6:cut-(cut<Z1?1.6:.6);if(zb-za<4)continue;const int kind=half?(crop+2)%4:crop;if(kind!=3)b.box(x+.2,x+w-1.6,g,g+.07,za,zb,Earth);b.bed(x+.2,x+w-1.6,g+.07,za,zb,1.,kind==3?7:2.2,.8,5+kind);}
            if(d.odds(.7))b.bed(x+w-1.35,x+w-.35,g+.02,Z0+.5,Z1-.5,.7,3.4,.6,.7);else for(double z=Z0;z<Z1-1;z+=2.4)b.box(x+w-.95,x+w-.85,g,g+1.1,z,z+.1,Timber);x+=w;}
        if(d.odds(.7)){const double x=d.of(x0+3,x1-20);const P draw14_{e>0?x:x+2*wide,g+.1,e*(z0+d.of(6,20))};const auto draw13_=unsigned(d.next());b.place(house(2,2,true,true),draw14_,e>0?0:pi,1,1,1,draw13_);}
    }
    // Houses back to back between x0 and x1, shops below, gardens behind.
    void rowOf(double a0,double a1,double g,double z,double next,int low,int high,int e){
        const auto B=[&](double x0,double x1,double y0,double y1,double za,double zb,int m){b.box(x0,x1,y0,y1,e>0?za:-zb,e>0?zb:-za,m);};const auto D=[&](double x0,double x1,double y,double za,double zb,double soil,double head){b.bed(x0,x1,y,e>0?za:-zb,e>0?zb:-za,soil,head,.6,.7,true);};
        int last=-1;for(double x=a0;x<a1-2*wide;){const int n=std::min(int((a1-x)/wide),int(d.of(2,3.99)));if(n<2)break;const double W=n*wide;int dress;do dress=int(d.of(0,19.99));while(dress==last);last=dress;const int m=int(d.of(low,high+.99)),m2=std::max(2,m+int(d.of(-2,2.99)));const double za=z+d.of(2.5,4.5),zb=z+30+d.of(-1.5,1.);
                    b.place(house(n,m,true,true),{e>0?x:x+W,g,e*za},e>0?0:pi,1,1,1,unsigned(d.next()));b.copies.back().dress=100+dress;b.place(house(n,m2,true,true),{e>0?x+W:x,g,e*zb},e>0?pi:0,1,1,1,unsigned(d.next()));b.copies.back().dress=100+dress;
                    B(x+.3,x+W-.3,g+.02,g+.5,zb+3.4,z+43-(next-g)*.2,Timber);D(x+.5,x+W-.5,g+.46,zb+3.6,z+42.8-(next-g)*.2,.9,9);x+=W+(d.odds(.5)?d.of(2.2,4):.0);}
    }
    int valley(Folk f,int kind){                                              // kind 0..2 plain, 3 foot of a spoke, 4 weir, 5 pump house
        const Aside aside(*this);const double L=2*rim*std::tan(pi/pieces_),h=L/2+.6;const bool square=kind==3;
        const double rise=f==Gardens?6:f==Water?2:3;const int low=age_==0?4:age_==1?2:1,high=age_==0?7+(f==Harbour)*2:age_==1?4+(f==Harbour):2;
        b.box(-h,h,-16,bed_-1,-side_,side_,r.wall);for(double z=-side_+14;z<side_;z+=28)b.box(-h,h,-17.2,-16,z-9,z+9,r.frame);          // the hoop: bands in tension, joints between them
        for(double z=-side_+28;z<side_-1;z+=28)b.box(-1.4,1.4,-18,-15.9,z-4,z+4,r.trim);
        b.box(-h,h,bed_-1,bed_,-24,24,Sand);
        for(int e:{-1,1}){
            const auto B=[&](double x0,double x1,double y0,double y1,double z0,double z1,int m){b.box(x0,x1,y0,y1,e>0?z0:-z1,e>0?z1:-z0,m);};
            const auto D=[&](double x0,double x1,double y,double z0,double z1,double soil,double head){b.bed(x0,x1,y,e>0?z0:-z1,e>0?z1:-z0,soil,head,.6,.7,true);};
            // Bank: reeds in the shallows, quay, river path, benches, lamps.
            B(-h,h,bed_-1,0,24.9,34,Pave);
            {   // The edge: single stones, worn unevenly, broken by water steps; a gutter and a band of setts behind it.
                const double at=d.of(-L/2+8,L/2-14),steps=5.2;const auto stone=[&](double x0,double x1){const double lift=d.of(-.02,.02);const int m=d.odds(.72)?int(Granite):d.odds(.5)?int(Ashlar):int(Tuff);B(x0+.008,x1-.008,-.75,.16+lift,24,24.62+d.of(-.03,.03),m);for(int j=0;j<4;++j)B(x0+.012,x1-.012,-1.5-.8*j,-.76-.8*j,24.04+.05*j,24.9,d.odds(.8)?m:int(Quarry));};
                for(double x=-L/2;x<L/2-.01;){double w=std::min(L/2-x,d.of(.8,1.5));if(L/2-x-w<.5)w=L/2-x;if(x+w>at&&x<at+steps){if(x<at-.3)stone(x,at);x=at+steps;continue;}stone(x,x+w);x+=w;}
                B(-h,h,-4,-.01,24.6,24.95,Granite);B(-h,h,-.03,.012,25,25.28,Dark);for(double x=-L/2;x<L/2-.05;x+=.62)B(x+.01,std::min(x+.61,L/2),-.03,.022,25.3,25.9,d.odds(.6)?int(Granite):int(Tuff));
                for(int j=0;j<14;++j)B(at+.05,at+steps-.05,bed_,-.17*j-.02,24.92-.36*(j+1),24.92-.36*j+.01,j>5?int(Quarry):int(Granite));for(double x:{at+.05,at+steps-.05})b.rod({x,.95,e*24.9},{x,-1.6,e*20.4},.03,r.frame);for(double x:{at+.05,at+steps-.05})for(int j=0;j<3;++j)b.rod({x,-.17*4*j-.02,e*(24.9-.36*4*j)},{x,.95-.57*j,e*(24.9-1.0*j)},.025,r.frame);
                for(double x=-L/2+4;x<L/2-3;x+=d.of(9,13)){if(x>at-1&&x<at+steps+1)continue;b.drum(x,e*25.0,.0,.44,.125,.125,Dark);b.put(Oval,{x,.51,e*25.0},{.205,.115,.205},Dark);b.drum(x,e*25.0,0,.05,.24,.24,Dark);
                    if(d.odds(.4)){const double q=x+d.of(2,4);if(q<at-1||q>at+steps+1){for(double c:{q-.22,q+.22})b.rod({c,.5,e*23.9},{c,-3,e*23.9},.022,r.frame);for(double y=-2.9;y<.2;y+=.3)b.rod({q-.22,y,e*23.9},{q+.22,y,e*23.9},.016,r.frame);}}
                    if(d.odds(.35))b.rod({x+3,-4,e*23.6},{x+3,1.3,e*23.6},.13,Timber);}
            }
            for(double x=-L/2+1;x<L/2-6;){const double w=d.of(6,15);if(d.odds(f==Harbour?.25:.6)){B(x,x+w,bed_,-3.,20.5,24,Earth);D(x+.2,x+w-.2,-2.9,20.7,23.9,.8,4);}else if(f==Water&&d.odds(.6)){B(x,x+2.2,-.35,-.15,13,24,Timber);for(double z:{13.4,18.})B(x+.1,x+.3,bed_,-.35,z,z+.2,Timber);}x+=w+d.of(1,8);}
            for(int i=0;i<4;++i){const double x=L*(i+.5)/4-L/2;b.rod({x,0,e*25.6},{x,4.2,e*25.6},.07,r.frame);b.put(Oval,{x,4.4,e*25.6},{.24,.24,.24},Lamp);const double q=x+d.of(3,9);B(q,q+2,.4,.46,32.6,33.05,Timber);B(q+.1,q+.2,0,.4,32.6,33,r.frame);B(q+1.8,q+1.9,0,.4,32.6,33,r.frame);}
            for(double x=-L/2+5;x<L/2-3;x+=d.of(7,11)){B(x-.95,x+.95,0,.42,29.6,31.5,Granite);D(x-.8,x+.8,.40,29.75,31.35,1.4,11);}
            // Rows of houses back to back, each a step higher than the last; stairs in the gaps, gardens behind.
            double z=34,g=0;const int rows=3;
            for(int k=0;k<rows;++k){
                const double next=g+(k+1<rows?rise:0);B(-h,h,bed_-1,g,z,z+44,Pave);
                // One half of the row is a furnished block, the other a park, a square or tall houses; the halves change sides from step to step, and between them a way of stairs climbs from the river to the wall.
                const bool left=(k+kind+(e>0))%2;const double hb=24.2,cut=left?-L/2+2*hb:L/2-2*hb,a0=left?cut+3.6:-L/2+.4,a1=left?L/2-.4:cut-3.6;      // the open half: a0..a1
                if(nature_){wild(-L/2+.3,L/2-.3,g,z+.6,z+43.2,e);if(next>g){B(-h,h,g,next+.5,z+44,z+44.35,Ashlar);stairs(-1.5,1.5,g,next,e*(z+44),e);}z+=44;g=next;continue;}
                const auto dwell=[&](double x0,double x1){if(age_==2){lightRow(x0,x1,g,z+.6,z+43,e);return;}rowOf(x0,x1,g,z,next,low,high,e);};
                if(overgrown)park(left?-L/2+.4:cut,left?cut:L/2-.4,g,z+.6,z+43.2,e,false);else if(k==0||!d.odds(age_==0?.15:age_==1?.42:.08))dwell(left?-L/2+.4:cut+.2,left?cut-.2:L/2-.4);else{const auto draw16_=homes(int(f),int(d.of(0,sorts_-.01)));const auto draw15_=unsigned(d.next());b.place(draw16_,{left?-L/2+hb:L/2-hb,g,e*(z+.4)},e>0?0:pi,1,1,1,draw15_);b.copies.back().dress=100+int(d.of(0,19.99));}
                const double roll=overgrown?0:d.of(0,1);const int use=square&&k==0?1:roll<(f==Harbour?.22:f==Water?.44:.62)?0:roll<(f==Harbour?.40:.66)?1:2;
                if(use==0)park(a0,a1,g,z+.6,z+43.2,e,k%2==0||d.odds(.4));else if(use==1)place_(a0,a1,g,z+.6,z+43.2,e);
                else dwell(a0,a1);
                const double c0=left?cut+.5:cut-3.1;path(c0+1.3,e*(z+.4),c0+1.3,e*(z+43-(k+1<rows?(next-g)*1.8:0)),g,.45,1.25);if(k+1<rows)stairs(c0,c0+2.6,g,next,e*(z+44),e);
                if(next>g)B(-h,h,g,next+1.05,z+44,z+44.35,Ashlar);                   // wall of the next step, high enough to lean on
                z+=44;g=next;
            }
            if(kind==6||age_==1)hillside(e,L,z,g,kind==6);else if(age_==0)oldHill(e,L,z,g);else lightHill(e,L,z,g);
            B(-h,h,-16,wall_,side_-4.6,side_+6,r.wall);B(-h,h,wall_-1,wall_,side_-9,side_,r.trim);
        }
        if(square)for(int e:{-1,1})stoneHouse(-L/2+4,L/2-4,0,64,e);
        if(square){                                                             // half of the square: paving to the river, planted rings
            for(int e:{-1,1}){b.box(-L/2+3,L/2-3,0,.5,e>0?44:-62,e>0?62:-44,r.trim);b.bed(-L/2+3.3,L/2-3.3,.47,e>0?44.3:-61.7,e>0?61.7:-44.3,1.2,12,.6,.8,true);}
        }else if(kind==4||kind==5){                                             // a weir of dressed stone with a fish stair
            b.box(-3,3,bed_,-.2,-24,24,Ashlar);b.loft(bed_,-1.2,{5.5,0,3,24,0},{4,0,1.5,24,0},Ashlar);for(int i=0;i<6;++i)b.box(3+1.6*i,4.6+1.6*i,bed_,-.9-.35*i,18,24,Ashlar);
            b.box(-1.2,1.2,2.6,3,-34,34,Pave);b.arch(0,0,-.2,2.6,34,1.2,30,2.2,Kit::Rise,r.wall,pi/2);for(int e:{-1,1})b.box(e*1.2-.05,e*1.2+.05,3,4.1,-34,34,r.frame);
            if(kind==5){for(int e:{-1,1})b.arch(e*16,0,bed_,16,30,4,24.5,15,Kit::Round,r.wall,pi/2);b.box(-20,20,14,17,-30,30,r.wall);for(int e:{-1,1})b.place(house(5,4,false,true),{e>0?-16.4:16.4,17,e*-28.},e>0?0:pi,1,1,1,unsigned(d.next()));for(int i=-2;i<=2;++i)b.pipe({{-9,bed_+1,i*7.},{-9,12.5,i*7.},{9,12.5,i*7.},{9,-.4,i*7.}},1.3,Copper,4);
                for(int s:{-1,1})for(int q:{-1,1})b.rod({s*4.,29.4,q*4.},{s*2.6,40,q*2.6},.35,Timber);b.box(-3.4,3.4,40,40.5,-3.4,3.4,Timber);b.loft(40.5,43.5,{0,0,3.8,3.8,0},{0,0,.2,.2,0},Copper);b.loft(35.6,38.4,{0,0,1.5,1.5,1.4},{0,0,.7,.7,.7},Bronze);b.rod({0,38.3,0},{0,40.1,0},.16,Dark);b.box(-5,5,17,29.5,-5,5,r.wall);b.box(-5.4,5.4,29.3,29.7,-5.4,5.4,r.trim);
                for(int q:{-1,1}){const double x=-36.5;b.loft(bed_,11.4,{x,q*5.2,4.5,1.1,0},{x,q*5.2,1.2,.8,0},Timber);b.box(x-1.5,x+1.5,11.2,12.9,q*5.2-.9,q*5.2+.9,Bronze);}b.box(-40,-20,24.2,25.4,5.9,8.4,Timber);b.box(-39.8,-20,24.5,25.41,6.1,8.2,Dark);for(double x:{-38.,-30.,-22.})b.rod({x,bed_,7.1},{x,24.2,7.1},.3,Timber);}      // the pump house, over the river
        }else if(kind==1){b.arch(0,0,bed_,5,36,3.4,25,8.2,Kit::Rise,r.wall,pi/2);for(int e:{-1,1})b.box(e*3.2-.15,e*3.2+.15,5,6.1,-36,36,r.wall);for(int e:{-1,1})stairs(-2.6,2.6,0,5,e*36.,-e);}
        // Ribs of the roof; its glass is the form `wheel-roof`.
        const double H_=side_/4+1+lift_/2;const auto crown=[&](double z){return wall_+2*H_*std::sqrt(std::max(0.,1-z*z/((side_+4)*(side_+4))));};
        for(int i=0;i<4;++i){Solid& q=b.put(Arch,{-L/2+L*(i+.5)/4,wall_+H_,0},{side_+4,H_,lift_>0?1.6:i?.5:1.6},r.trim);const double t=lift_>0?5:i?2.2:5,s[8]={0,-1,(side_+4-t)/(side_+4),(2*H_-t)/H_,0,-1,1,2};std::copy(s,s+8,q.s);}
        for(int j=-5;j<=5;++j){const double z=j*side_/5.6,y=crown(z);b.rod({-h,y-1.2,z},{h,y-1.2,z},.45,r.frame);}
        if(lift_>0){const auto low=[&](double z){return wall_+2*(side_/4+1)*std::sqrt(std::max(0.,1-z*z/((side_+4)*(side_+4))));};       // crossed ribs, and an upright frame at either end down to the old roof
            for(int j=-11;j<11;++j)for(int i=0;i<4;++i){const double z0=j*side_/11.3,z1=(j+1)*side_/11.3,x0=-h+2*h*i/4,x1=-h+2*h*(i+1)/4;b.rod({x0,crown(z0)-.6,z0},{x1,crown(z1)-.6,z1},.42,Bronze);b.rod({x1,crown(z0)-.6,z0},{x0,crown(z1)-.6,z1},.42,Bronze);}
            for(int e:{-1,1})for(int j=-22;j<22;++j){const double z=j*side_/22.6,w=(j+1)*side_/22.6;b.rod({e*(h-.7),low(z)-1,z},{e*(h-.7),crown(z)-.4,z},.4,Bronze);b.rod({e*(h-.7),low(z)-.8,z},{e*(h-.7),low(w)-.8,w},.55,r.frame);b.rod({e*(h-.7),crown(z)-.4,z},{e*(h-.7),crown(w)-.4,w},.55,r.frame);}}
        return add();
    }
    int firstDrum(){                                                            // 94 years old, 44 m across, 70 m long: where it began, before there was weight. Long axis y, the hub on the side of -z
        const Aside aside(*this);const double R=22,H=35;b.ring(0,0,-H,H,R,R,.35,Plate);b.ring(0,0,-H-.4,-H,R,R,R-.01,Plate);b.ring(0,0,H-.5,H,R+.5,R+.5,2.4,Hull);
        for(int i=0;i<=14;++i){const double y=-H+5*i;b.ring(0,0,y-.12,y+.12,R+.18,R+.18,.2,Hull);}
        for(int j=0;j<14;++j)for(int i=0;i<36;++i){const double q=2*pi*(i+.5*(j%2))/36;const P u=around_(q,1,0),s{u.z,0,-u.x};if(u.z<-.9)continue;const bool sunny=j>8;slab(u*(R+.06)+P{0,-H+2.5+5*j,0},{pi*R/36-.03,2.38,.05},s,u,d.odds(sunny?.25:.7)?int(White):d.odds(.6)?int(Hull):int(Rust));}
        for(int j=0;j<6;++j)for(int i=0;i<9;++i){const double q=2*pi*(i+.5*(j%2))/9+.35;const P u=around_(q,1,0);if(u.z<-.8)continue;const P c=u*(R+.12)+P{0,-29.+11*j,0};b.rod(c-u*.1,c+u*.30,1.35,Bronze);b.rod(c+u*.20,c+u*.34,1.05,Dark);}
        for(int a=0;a<8;++a){const double q=pi/4*a;const P u=around_(q,R-1.6,0);b.rod(u+P{0,-H+2,0},u+P{0,H-2,0},.05,Bronze);for(int j=0;j<7;++j)b.rod(u+P{0,-30.+10*j,0},around_(q,R-.3,-30.+10*j),.04,Bronze);}for(int j=0;j<6;++j)b.ring(0,0,-28.+11*j-.05,-28.+11*j+.05,R-1.6,R-1.6,.1,Bronze);
        for(int e:{-1,1})for(int g:{-1,1})b.rod({e*8.,g*20.,-R+1.5},{e*6.,g*18.,-R-9},1.1,Hull);                                  // four struts to the hub
        const P l{0,8,R};b.rod(l,l+P{0,0,3.4},2.3,Hull);b.rod(l+P{0,0,3.3},l+P{0,0,3.7},1.7,Rust);for(int g:{-1,1})b.rod(l+P{-2.4,g*.8,3.8},l+P{2.4,g*-.8,3.8},.09,Wool);b.put(Oval,l+P{0,0,3.95},{.32,.28,.22},Wool);      // the lock door, tied shut
        return add();
    }
    // The oldest houses: four floors of ring stone on round arches, walls 1.2 m thick, small deep windows, buttresses; nothing hangs out of them.
    void stoneHouse(double x0,double x1,double g,double z,int e){
        const auto B=[&](double a,double c,double y0,double y1,double za,double zb,int m){if(c>a)b.box(a,c,y0,y1,e>0?za:-zb,e>0?zb:-za,m);};const int n=std::max(2,int((x1-x0)/6.2));const double w=(x1-x0)/n;double tall=0;
        for(int i=0;i<n;++i){const double a=x0+i*w,c=a+w,m=(a+c)/2;if(i%3==0)tall=d.of(19,24);const int mat=d.odds(.72)?int(Ashlar):int(Brick);b.arch(m,e*(z+.6),g,g+6,w/2,.6,w/2-1.,4.9,Kit::Round,mat);B(a,c,g,g+6,z+5,z+16,mat);B(a+1,c-1,g+.1,g+3.4,z+4.9,z+5.02,Timber);B(a,c,g,g+.14,z-.2,z+5,Granite);
            for(int f=0;f<4;++f){const double y=g+6+4.4*f;if(y+4.4>g+tall+.1){break;}const double q=m+d.of(-.7,.7),o=.42;B(a,q-o,y,y+4.4,z,z+1.2,mat);B(q+o,c,y,y+4.4,z,z+1.2,mat);B(q-o,q+o,y,y+1.3,z,z+1.2,mat);B(q-o,q+o,y+2.7,y+4.4,z,z+1.2,mat);B(q-o,q+o,y+1.3,y+2.7,z+1.05,z+1.15,Pane);B(q-o-.15,q+o+.15,y+1.12,y+1.3,z-.12,z+.3,Granite);if(d.odds(.12)){const auto draw18_=a+d.of(1,1.7);const auto draw17_=y+d.of(1.6,3.4);B(a+.4,draw18_,y+.6,draw17_,z-.03,z+.1,Brick);}B(a,c,y,y+4.4,z+1.2,z+16,mat);}
            const double top=g+6+4.4*std::floor((tall-6+.1)/4.4);B(a-.05,c+.05,top,top+.5,z-.25,z+16.2,Granite);b.loft(top+.5,top+3.4,{m,e*(z+8),w/2+.1,8.3,0},{m,e*(z+8),w/2+.1,.3,0},54);
            if(i%2==0){b.loft(g,g+d.of(9,14),{a,e*(z-.9),.75,1.7,0},{a,e*(z+.2),.6,.45,0},Ashlar);}if(d.odds(.3))b.bed(a+.3,c-.3,g+.2,e>0?z-.7:-z+.1,e>0?z-.1:-z+.7,.5,7,.6,.8);}
    }
    int spoke(){                                                                // y = 0 on the axis, the foot at y = -1750
        const Aside aside(*this);const double end=-150-4.*380;for(int j=0;j<380;++j)b.place(round(22),{0,-154-4.*j,0},.05*j,1,1,1,unsigned(d.next()));
        for(int j=0;j<=380;j+=20)b.ring(0,0,-150.8-4*j,-149.2-4*j,27,27,8,r.trim);
        b.loft(end-26,end,{0,0,34,44,8},{0,0,21,21,7},r.wall);b.arch(0,0,-rim+bed_-1,end-26,44,34,25,40,Kit::Pointed,r.wall,pi/2);return add();      // the river and the path run through the foot
    }
    int mirror(){                                                               // 640 by 420 m of panels on a frame; y = the side that shines
        const Aside aside(*this);for(int i=0;i<32;++i)for(int j=0;j<21;++j)if(!d.odds(.015))b.box(-320+20*i+.3,-300+20*i-.3,-.2,.2,-210+20*j+.3,-190+20*j-.3,d.odds(.06)?Hull:Plate);
        for(int i=0;i<=8;++i)b.box(-320+80*i-1,-320+80*i+1,-7,-.2,-211,211,r.frame);for(int j=0;j<=6;++j)b.box(-321,321,-5,-.2,-210+70*j-1,-210+70*j+1,r.frame);return add();
    }
    int wheel(){
        whole();int part[3][3][2],foot_[3],weir_[3],pump=0,hall_[3],land[3][4];for(int f=0;f<3;++f){for(age_=0;age_<3;++age_)for(int v=0;v<2;++v)part[f][age_][v]=valley(Folk(f),v);age_=0;foot_[f]=valley(Folk(f),3);hall_[f]=valley(Folk(f),6);age_=1;weir_[f]=valley(Folk(f),4);if(!f)pump=valley(Folk(f),5);for(nature_=1;nature_<4;++nature_)land[f][nature_]=valley(Folk(f),7);nature_=0;}age_=0;lift_=16;const int raised=valley(Water,0);lift_=0;age_=1;const int first=firstDrum();
        const int leg=spoke();
        // The shade: without it the sun, 37 degrees off the plane of the wheel, would shine through the glass roof onto the floor and sweep round the valley once in 94 s. A ring of cloth on spars, radius 1000 to 1512 m, on the sunny side (+y); it stops every ray from the sun to floor and hillside (floor needs 1122 m, 120 m up the far side about 1000). Day comes from the mirrors alone.
        if(const char* on_=std::getenv("PERI_CIV_WHEELSHADE");on_&&*on_=='1'){b.ring(0,0,235.8,236.,1512,1512,512,Wool);for(int i=0;i<144;++i){const double q=2*pi*i/144;const bool big=i%6==0;b.rod(around_(q,998,236.6),around_(q,1514,236.6),big?1.3:.35,big?r.trim:r.frame);if(big)b.rod(around_(q,1300,236.8),around_(q,1634,226),.8,r.frame);}for(double R:{1000.,1126.,1254.,1382.,1512.})b.ring(0,0,236.,237.2,R+.6,R+.6,1.2,r.frame);}      // off for now: with it only the mirrors light the valley, a fifth of full sun
        const ShoreUse shore(k);int boat[4][3];for(int s=0;s<4;++s)for(int v=0;v<3;++v)boat[s][v]=shore.vessel(s,unsigned(s*3+v+7));
        int wood[3]={0,0,0};if(r.wear==1){overgrown=true;for(int f=0;f<3;++f)wood[f]=valley(Folk(f),f);overgrown=false;}
        for(int i=0;i<pieces_;++i){const double q=2*pi*(i+.5)/pieces_;const P out=around_(q,1,0);const int k=foot(i)?3:weir(i)?(i<pieces_/spokes_?5:4):0,f=folk(i),wild_=k?0:natureOf(i);const bool gone=r.wear==1&&i>=5&&i<18&&k<3;const auto draw20_=gone?wood[i%3]:i==21?raised:k==3?foot_[f]:k==5?pump:k==4?weir_[f]:wild_?land[f][wild_]:i%40==14?hall_[f]:part[f][ageOf(i)][int(d.of(0,1.99))];const auto draw19_=unsigned(d.next());stand(draw20_,out*rim,out*-1.,{0,1,0},draw19_);
            if(gone||k>=3||wild_)continue;const P along{out.z,0,-out.x};const int n=folk(i)==Harbour?5:folk(i)==Water?3:2;for(int j=0;j<n;++j){      // boats at their own water level, made fast fore and aft
                const int sort=int(d.of(0,folk(i)==Harbour?3.6:2.3)),e=d.odds(.5)?1:-1;const double x=-38+76*(j+d.of(.2,.8))/n,z=e*(23.2-ShoreUse::beams[sort]/2-d.of(.3,.6)),s=ShoreUse::longs[sort]/2*(d.odds(.5)?1:-1);const P at=out*(rim-level(i))+along*x+P{0,z,0};
                const auto draw22_=boat[sort][int(d.of(0,2.99))];const auto draw21_=unsigned(d.next());stand(draw22_,at,out*-1.,{0,s>0?-1.:1.,0},draw21_);for(int g:{-1,1})b.tube(at-out*.7+along*(g*s*.86),at-out*.9+along*(g*s*1.1)+P{0,e*.7,0},out*(rim-.42)+along*(x+g*s*1.35)+P{0,e*25.0,0},.014,Saffron);}}
        for(int i=0;i<spokes_;++i){const double q=2*pi*i/spokes_;const P out=around_(q,1,0);stand(leg,{0,0,0},out*-1.,{0,1,0},unsigned(i));for(int e:{-1,1})for(int k=1;k<4;++k){const P s{out.z,0,-out.x};b.rod(out*(rim-wall_+2)+s*(12.*(k-2))+P{0,e*(side_+1.),0},out*118.+P{0,e*70.*k,0},1.2,r.frame);}}      // from the crown of the side walls, clear of the glass, to the hub
        stand(first,{88,375,0},{0,1,0},{1,0,0},1);                                // 90 degrees, on the still end of the hub; between the spokes it would be struck by them
        // Hub: stands still; harbours at both ends behind a turning joint one can see.
        b.drum(0,0,-300,300,120,120,r.wall);for(int k=-7;k<=7;++k)b.place(round(150),{0,38.*k-2,0},.2*k,1,1,1,unsigned(d.next()));
        for(int e:{-1,1}){const auto R=[&](double y0,double y1,double out,double w,int m){b.ring(0,0,e>0?y0:-y1,e>0?y1:-y0,out,out,w,m);};R(292,300,152,40,Bronze);R(303,312,152,40,Bronze);R(312,336,210,94,r.trim);b.drum(0,0,e>0?300:-440,e>0?440:-300,60,60,r.wall);
            for(int j=0;j<12;++j){const double q=2*pi*j/12;b.rod(around_(q,56,e*425.),around_(q,200,e*425.),4,r.wall);b.rod(around_(q,200,e*330.),around_(q,205,e*420.),3,r.wall);b.put(Oval,around_(q,212,e*437.),{1.2,1.2,1.2},Lamp);}R(415,434,215,18,r.trim);}
        if(r.wear==2)for(int e:{-1,1}){const double z=e*150.;for(int i=0;i<pieces_;++i){const double q=2*pi*(i+.5)/pieces_;const P out=around_(q,1,0),s{out.z,0,-out.x},c=out*(rim-64)+P{0,z,0};slab(c,{46.2,.5,5},s,out,Pave);slab(c+P{0,5.,0}+out*-.55,{46.2,.55,.08},s,out,r.frame);slab(c+P{0,-5.,0}+out*-.55,{46.2,.55,.08},s,out,r.frame);for(int j:{-1,1})b.rod(c+s*(j*23.),out*(rim-2*(folk(i)==Gardens?6:folk(i)==Water?2:3)+1)+s*(j*23.)+P{0,z,0},.8,r.trim);for(int j=0;j<3;++j){const P l=c+s*(j*30.-30);b.rod(l,l-out*4.2,.07,r.frame);b.put(Oval,l-out*4.4,{.3,.3,.3},Lamp);}}}      // rebuilt: high promenades all the way round
        if(r.wear==1)for(int i=0;i<70;++i){const double q=d.of(0,2*pi);const int e=d.odds(.5)?1:-1;const P out=around_(q,1,0);const auto draw25_=out*(rim-d.of(-8,104))+P{0,e*(side_+6.3),0};const P draw24_{d.of(6,26),d.of(5,15),.35};const auto draw23_=d.odds(.6)?int(Rust):int(Hull);slab(draw25_,draw24_,{out.z,0,-out.x},out,draw23_);}
        // The mirrors that light the valley follow the sun, so they are a form: mirrors.hpp, `wheel-mirrors`.
        // The coat: towed boulders in nets on four hoops, a clear gap from the wheel, tied to the still hub.
        for(int k=0;k<4;++k){const double y=-225+150*k;b.ring(0,0,y-2,y+2,1862,1862,4,r.frame);}
        for(int j=0;j<24;++j){const double q=2*pi*j/24;b.rod(around_(q,1860,-226.5),around_(q,1860,226.5),1.6,r.frame);for(int e:{-1,1}){b.rod(around_(q,1860,e*225.),around_(q,1700,e*330.),1.6,r.frame);if(j%2==0)b.rod(around_(q,1700,e*330.),around_(q,200,e*424.),2.2,r.frame);}}
        for(int e:{-1,1})b.ring(0,0,e*330.-2,e*330.+2,1702,1702,4,r.frame);
        std::vector<int> stone;for(int v=0;v<7;++v)stone.push_back(boulder(1,.0));
        for(int i=0;i<1500;++i){const double q=d.of(0,2*pi),s=d.of(9,24);const auto draw27_=1862+s+d.of(2,14);const auto draw26_=d.of(-side_-20,side_+20);const P c=around_(q,draw27_,draw26_);const auto draw30_=stone[size_t(d.of(0,6.99))];const auto draw29_=P{d.of(-1,1),d.of(-1,1),d.of(-1,1)+1.2};const auto draw28_=P{d.of(-1,1),1.3,d.of(-1,1)};stand(draw30_,c,draw29_,draw28_,unsigned(i));Copy& o=b.copies.back();o.sx=s*d.of(.8,1.2);o.sy=s*d.of(.6,1.);o.sz=s;}
        for(int k=0;k<2;++k)for(int j=0;j<96;++j){const double q=2*pi*j/96,p=2*pi*(j+1)/96;b.rod(around_(q,1862,-225.+k*450),around_(p,1918,0),.35,r.frame);b.rod(around_(q,1862,-225.+k*450),around_(2*pi*(j-1)/96,1918,0),.35,r.frame);}
        return add();
    }

    // ================= rock: a mass of flat faces, about `size` across half its length; no potatoes
    int boulder(double size,double fine){
        const Aside aside(*this);const auto dir=[&]{P v;do v={d.of(-1,1),d.of(-1,1),d.of(-1,1)};while(v.size()>1||v.size()<.2);return v.unit();};
        const P len=dir();for(int i=0;i<11;++i){const P u=(len+dir()*.55).unit(),v=dir();const double s=size*(i<5?d.of(.44,.62):d.of(.26,.42)),off=size*(i<5?d.of(0,.22):d.of(.35,.62));P o=dir();o=(o+len*(o.dot(len)*1.1)).unit();slab(o*off,{s*d.of(1.,1.3),s*d.of(.6,.95),s*d.of(.6,.95)},u,v,Quarry);}
        return add();
    }
    // A rock one lands on: the mass above, broken down in three sizes. Every piece sits in the surface, two thirds sunk, so no large flat face stays whole.
    int cliff(double size){
        const int core=boulder(size,0);const Aside aside(*this);b.place(core,{0,0,0},0,1,1,1,1);const auto dir=[&]{P v;do v={d.of(-1,1),d.of(-1,1),d.of(-1,1)};while(v.size()>1||v.size()<.2);return v.unit();};
        const int many[4]={46,260,1100,1500};const double lo_[4]={.13,.055,.020,.008},hi_[4]={.24,.11,.045,.018};
        for(int g=0;g<4;++g)for(int i=0;i<many[g];++i){const P n=dir();const double t=strike(core,n*(size*3),n*-1.,size*3);if(t<0)continue;const double s=size*d.of(lo_[g],hi_[g]);const P at=n*(size*3-t-s*d.of(.25,.6)*(g<2?1:.3));slab(at,{s*d.of(.8,1.4),s*d.of(.5,1.),s*d.of(.6,1.)},(dir()+n*.2).unit(),(n+dir()*.6).unit(),Quarry);}
        return add();
    }
    // Way from outside to the surface of a part along a ray; -1 if it misses.
    double strike(int part,P from,P dir,double far){Found h;h.t=far;return k.lib.f.trace(part,from,dir,0,h,false)?h.t:-1;}

    // ================= C. the shipyard: axis y, the bow of the ship at the top
    int inward(double R){                                                       // one storey of windows looking to the axis
        const Aside aside(*this);const int n=std::max(8,int(std::lround(2*pi*R/wide)));const double s=2*pi*R/n/wide;for(int i=0;i<n;++i){const double q=2*pi*i/n;const auto draw32_=bay[d.odds(.3)?1:0];const auto draw31_=unsigned(d.next());b.place(draw32_,around_(q+pi/n,R*std::cos(pi/n),0)-P{std::cos(q+pi/n),0,-std::sin(q+pi/n)}*(s*wide/2),q+pi/n,s,1,1,draw31_);}
        return add();
    }
    // One storey of houses round a hoop, open in the middle; round() has a filled core and is for towers.
    int shell(double R){
        const Aside aside(*this);const int n=std::max(8,int(std::lround(2*pi*R/wide)));const double s=2*pi*R/n/wide;const int kind=int(d.of(0,1.99));
        for(int i=0;i<n;++i){const double q=2*pi*i/n;const auto draw34_=bay[d.odds(.1)?2:kind];const auto draw33_=unsigned(d.next());b.place(draw34_,around_(q+pi/n,R*std::cos(pi/n),0)+P{std::cos(q+pi/n),0,-std::sin(q+pi/n)}*(s*wide/2),q+pi/n+pi,s,1,1,draw33_);}
        return add();
    }
    static constexpr double ribR=172,ribGap=120;static constexpr int ribs_=22;
    int suited(){                                                                // somebody in a suit, 1.9 m, feet at y = 0, looking along z: the measure of the yard
        const Aside aside(*this);b.put(Oval,{0,1.72,.02},{.17,.19,.18},White);b.put(Oval,{0,1.73,.09},{.13,.12,.12},Pane);b.put(Oval,{0,1.22,0},{.25,.36,.19},White);b.box(-.21,.21,.95,1.55,-.38,-.13,Ochre);for(int e:{-1,1}){b.rod({e*.24,1.44,0},{e*.40,1.16,.16},.075,White);b.rod({e*.40,1.16,.16},{e*.24,1.12,.45},.065,White);b.put(Oval,{e*.23,1.12,.48},{.06,.06,.08},Dark);b.rod({e*.12,.95,0},{e*.15,.5,.06},.1,White);b.rod({e*.15,.5,.06},{e*.15,.12,-.02},.085,White);b.box(e*.15-.07,e*.15+.07,0,.12,-.12,.2,Dark);}b.box(-.26,.26,.90,.98,-.2,.2,Saffron);return add();
    }
    int hoopHouse(int age){                                                     // 0 the first ribs, mended; 1 in use; 2 the last one, a bare frame
        const Aside aside(*this);const int m=age==0?int(Plate):r.wall;
        if(age==2){for(double R:{ribR-13,ribR})for(double y:{-7.,7.})b.ring(0,0,y-.5,y+.5,R,R,1,r.frame);for(int i=0;i<72;++i){const double q=2*pi*i/72;for(double y:{-7.,7.})b.rod(around_(q,ribR-13.4,y),around_(q,ribR-.4,y),.35,r.frame);for(double R:{ribR-13.4,ribR-.5})b.rod(around_(q,R,-7),around_(q,R,7),.35,r.frame);if(i<29)slab(around_(q+pi/72,ribR-.3,0),{7.6,6.6,.15},{std::cos(q),0,-std::sin(q)},{0,1,0},d.odds(.4)?Hull:Plate);}return add();}
        b.ring(0,0,-7,7,ribR-3.4,ribR-3.4,6.4,m);const int o=shell(ribR),in=inward(ribR-13);
        for(int s=0;s<3;++s){b.place(o,{0,-6.+4*s,0},.03*s,1,1,1,unsigned(d.next()));b.place(in,{0,-6.+4*s,0},.02*s,1,1,1,unsigned(d.next()));}
        for(int e:{-1,1})b.ring(0,0,e>0?6:-7.2,e>0?7.2:-6,ribR+1.0,ribR+1.0,15.,r.frame);
        // Skin of the rib: plates of 5 m in three rows on both flanks, joints 6 cm wide, some still in primer, some doubled over a crack; flanges with bolts where the twelve segments meet.
        const auto skinAt=[&](){return d.odds(age==0?.80:.90)?int(r.trim):d.odds(.75)?int(Plate):d.odds(.5)?int(Hull):int(Rust);};
        for(int e:{-1,1})for(int i=0;i<216;++i)for(int j=0;j<3;++j){if(age==1&&d.odds(.02))continue;const double q=2*pi*(i+.5*(j%2))/216,R=ribR-11.4+5.1*j;slab(around_(q,R,e*(7.24+d.of(0,.05))),{pi*R/216-.03,2.5,.05},{std::cos(q),0,-std::sin(q)},{std::sin(q),0,std::cos(q)},skinAt());if(d.odds(.05)){const auto draw36_=around_(q,R+d.of(-1,1),e*7.36);const P draw35_{d.of(.5,1.4),d.of(.4,1.2),.04};slab(draw36_,draw35_,{std::cos(q),0,-std::sin(q)},{std::sin(q),0,std::cos(q)},Hull);}}
        for(int i=0;i<12;++i){const double q=2*pi*i/12;const P u=around_(q,1,0),s{u.z,0,-u.x};for(int g:{-1,1}){slab(u*(ribR-6)+s*(g*.34),{8.1,8.,.22},u,{0,1,0},Hull);for(int e:{-1,1})for(int j=0;j<15;++j)b.rod(u*(ribR-13.2+j*1.02)+s*(g*.5)+P{0,e*7.65,0},u*(ribR-13.2+j*1.02)+s*(g*.72)+P{0,e*7.65,0},.11,Bronze);}
            for(int e:{-1,1}){const P f=u*(ribR-13.8)+s*3.+P{0,e*7.6,0};b.box(f.x-.5,f.x+.5,f.y-.4,f.y+.4,f.z-.5,f.z+.5,Dark);b.put(Oval,f-u*.7,{.42,.42,.42},Lamp);}}      // floodlights towards the ship
        for(int i=0;i<36;++i){const double q=2*pi*(i+d.of(.1,.9))/36;if(d.odds(age==0?.8:.25)){const auto draw40_=around_(q,ribR+.25,d.of(-3,3));const P draw39_{d.of(2,6),d.of(1.5,4),.12};const P draw38_{d.of(-.1,.1),1,0};const auto draw37_=d.odds(.5)?Hull:Rust;slab(draw40_,draw39_,{std::cos(q),0,-std::sin(q)},draw38_,draw37_);}}
        for(int i=0;i<12;++i){const double q=2*pi*(i+.5)/12;const P u=around_(q,1,0);b.rod(u*(ribR-13)+P{0,8,0},u*(ribR-20)+P{0,8,0},.2,r.frame);b.put(Oval,u*(ribR-20.4)+P{0,8,0},{.7,.7,.7},Lamp);b.rod(u*(ribR+1)+P{0,-3,0},u*(ribR+7)+P{0,-3,0},1.6,r.trim);b.rod(u*(ribR+6.6)+P{0,-3,0},u*(ribR+7.4)+P{0,-3,0},1.9,Copper);}      // lamps inside, lock doors outside
        for(int e:{-1,1}){const double y=e*7.6;for(double R:{ribR-9,ribR-3})b.ring(0,0,y+e*1.-.05,y+e*1.+.05,R,R,.1,Bronze);for(int i=0;i<48;++i){const double q=2*pi*i/48;for(double R:{ribR-9.05,ribR-3.05})b.rod(around_(q,R,e*7.),around_(q,R,y+e*1.),.05,r.frame);}}      // glove rails
        return add();
    }
    // Rib 5: a third of it burnt 38 years ago. The new third is slimmer, bare plate with round openings; it begins and ends at a step, with soot fanned over the old skin.
    int burntRib(){
        const Aside aside(*this);const double a0=pi*1.25-pi/3,a1=pi*1.25+pi/3;const auto fresh_=[&](double q){return q>a0&&q<a1;};const auto at=[&](double q,double R,double y){return around_(q,R,y);};
        const auto wallOf=[&](double R,int inwards){const int n=int(std::lround(2*pi*R/wide));const double s=2*pi*R/n/wide;for(int i=0;i<n;++i){const double q=2*pi*(i+.5)/n;if(fresh_(q))continue;const P e{std::cos(q),0,-std::sin(q)};for(int k_=0;k_<3;++k_){const auto draw42_=bay[d.odds(.2)?1:0];const auto draw41_=unsigned(d.next());b.place(draw42_,at(q,R*std::cos(pi/n),-6.+4*k_)+e*((inwards?-1:1)*s*wide/2),inwards?q:q+pi,s,1,1,draw41_);}}};
        wallOf(ribR,0);wallOf(ribR-13,1);const int n=144;
        for(int i=0;i<n;++i){const double q=2*pi*(i+.5)/n;const P u=around_(q,1,0),s{u.z,0,-u.x};
            if(!fresh_(q)){slab(u*(ribR-6.5),{pi*ribR/n+.05,3.1,7},s,u,r.wall);for(int e:{-1,1}){slab(u*(ribR-6.5)+P{0,e*6.6,0},{pi*ribR/n+.05,7.6,.6},s,u,r.frame);for(int j=0;j<3;++j){const double near=std::min(std::abs(q-a0),std::abs(q-a1));const bool soot=near<.05+.10*std::abs(std::sin(j*2.1+1));slab(u*(ribR-11.4+5.1*j)+P{0,e*7.24,0},{pi*ribR/n-.04,2.5,.05},s,u,soot?int(Dark):d.odds(.6)?r.trim:int(Hull));}}}
            else{slab(u*(ribR-6.5),{pi*ribR/n+.05,.25,4.2},s,u,Plate);for(double R:{ribR-10.5,ribR-2.5})for(int e:{-1,1})b.rod(at(q-pi/n,R,e*4.4),at(q+pi/n,R,e*4.4),.45,Plate);for(int e:{-1,1}){slab(u*(ribR-9.6)+P{0,e*4.4,0},{pi*ribR/n,.9,.12},s,u,Plate);slab(u*(ribR-3.4)+P{0,e*4.4,0},{pi*ribR/n,.9,.12},s,u,Plate);if(i%2==0){const P c=u*(ribR-6.5)+P{0,e*4.4,0};for(int j=0;j<14;++j){const double g=2*pi*j/14,h=2*pi*(j+1)/14;b.rod(c+s*(2.5*std::cos(g))+u*(2.5*std::sin(g)),c+s*(2.5*std::cos(h))+u*(2.5*std::sin(h)),.22,Plate);}}else slab(u*(ribR-6.5)+P{0,e*4.4,0},{1.1,2.4,.12},s,u,Plate);}if(i%6==0)b.put(Oval,u*(ribR-11.2),{.4,.4,.4},Lamp);}}
        {const P u=around_(pi*1.25,1,0);slab(u*(ribR-10),{10.5,4.2,2.6},{u.z,0,-u.x},u,Hull);}      // the seat of the clamp that holds the ship
        for(double q:{a0,a1}){const P u=around_(q,1,0),s{u.z,0,-u.x};slab(u*(ribR-6.5),{.5,8.2,8.2},s,u,Hull);for(int e:{-1,1})for(int j=0;j<12;++j)b.rod(u*(ribR-13.4+1.25*j)+P{0,e*7.6,0}-s*.8,u*(ribR-13.4+1.25*j)+P{0,e*7.6,0}+s*.8,.12,Bronze);}
        return add();
    }
    // Ribs 0 to 3: mended for 112 years. Doubled frames, stumps of what was cut off, and on each one great patch from a broken ship.
    void oldRib(double y,int i){
        const int skin[4]={Copper,Sage,Ochre,White};const double q0=pi*1.25+(i-1.5)*.16;for(int j=0;j<17;++j){const double q=j?d.of(0,2*pi):q0,half=j?d.of(2.5,6):d.of(8,10.5);const P u=around_(q,1,0),s{u.z,0,-u.x},tilt=(P{0,1,0}+s*d.of(-.12,.12)).unit();const double e=j%2?1:-1,out=d.of(.5,1.3);const int m=j?d.odds(.5)?int(Hull):d.odds(.5)?int(Rust):int(Plate):skin[i];
            const auto draw44_=u*(ribR+1.+out)+P{0,y+e*d.of(0,2),0};const P draw43_{half,j?d.of(3,6):7.4,out};slab(draw44_,draw43_,s,tilt,m);for(int g=-2;g<=2;++g)slab(u*(ribR+1.4+2*out)+s*(g*half*.45)+P{0,y,0},{.28,7.8,.7},s,u,j%3?int(Hull):int(Rust));
            if(!j)for(int k_=0;k_<26;++k_)for(double w:{-7.,7.})b.rod(u*(ribR+.9+2*out)+s*((k_-12.5)*half*.075)+P{0,y+w,0},u*(ribR+1.25+2*out)+s*((k_-12.5)*half*.075)+P{0,y+w,0},.14,Hull);
            const auto draw46_=u*(ribR-6.5+d.of(-2,2))+P{0,y+e*8.2,0};const P draw45_{half*.7,d.of(2.5,5),.9};slab(draw46_,draw45_,s,u,j?m:skin[i]);if(j%2){const P f=u*(ribR+1)+s*(half+1.5)+P{0,y+d.of(-4,4),0};const auto draw48_=f+u*d.of(2.5,7);const auto draw47_=d.of(.5,1.1);b.rod(f,draw48_,draw47_,Rust);}}
    }
    static double hullAt(double t){return t<.08?34+18*std::sin(t/.08*pi/2):t<.62?52+10*std::sin((t-.08)/.54*pi):52*std::sqrt(std::max(0.,1-(t-.62)*(t-.62)/(.385*.385)));}      // radius of the ship, t 0 stern to 1 bow
    double shipL=2140,done=.46;
    int ship(){                                                                 // order of the work: keel, ribs, decks, skin; ragged where they are now
        const Aside aside(*this);const double L=shipL;b.box(-3,3,0,L*.985,-3,3,Hull);
        for(double y=6;y<L*.93;y+=12){const double R=hullAt(y/L);if(R<6)break;b.ring(0,0,y-.7,y+.7,R-.8,R-.8,2.2,Hull);for(int j=0;j<4;++j){const double q=pi/2*j+.4;b.rod(around_(q,2,y),around_(q,R-2,y),.6,Hull);}}
        for(double y=18,k=0;y<L*.70;y+=12,++k){const double R=hullAt(y/L)-3.2;if(y<L*(done-.03)){if(int(k)%2==0)b.drum(0,0,y-.5,y+.5,R,R,Slab);}else b.ring(0,0,y-.4,y+.4,R,R,R*d.of(.35,.8),Slab);if(d.odds(.5)){const double q=d.of(0,2*pi);b.put(Oval,around_(q,R*.6,y+2.2),{.5,.5,.5},Lamp);b.rod(around_(q,R*.6,y),around_(q,R*.6,y+2),.06,r.frame);}}
        // Skin: one metal. New plates carry one primer for the last 200 m, welds a narrow band of heat colour, and the skin has sunk a little between the frames (every 12 m), so the frames show through.
        struct Area {int i,ni,k,nk,use;};std::vector<Area> areas;{Dice g(9133ull);const int rows=int(L*done/12);for(int tries=0;tries<900&&areas.size()<34;++tries){Area q;q.ni=3+int(g.of(0,5.99));q.nk=2+int(g.of(0,7.99));q.i=int(g.of(0,35.99));q.k=3+int(g.of(0,std::max(4.,rows-5.-q.nk)));q.use=1+int(g.of(0,3.99));bool ok=true;for(const Area& o:areas){const int di=((q.i-o.i)%36+36)%36,ei=((o.i-q.i)%36+36)%36;if((di<o.ni+1||ei<q.ni+1)&&q.k<o.k+o.nk+1&&o.k<q.k+q.nk+1)ok=false;}if(ok)areas.push_back(q);}}
        const auto areaAt=[&](int i,int k_)->const Area*{for(const Area& q:areas)if(((i-q.i)%36+36)%36<q.ni&&k_>=q.k&&k_<q.k+q.nk)return &q;return nullptr;};
        const int n=36;for(double y=0;y<L*.985;y+=12)for(int i=0;i<n;++i){if(areaAt(i,int(y/12+.5)))continue;
            const double t=(y+6)/L,edge=done+.05*std::sin(5.*i*2*pi/n)+.04*std::sin(2.*i*2*pi/n+1);const bool cap=t>.925;double chance=(edge+.09-t)/.09;if(!cap&&(t>edge+.09||(chance<1&&!d.odds(chance))))continue;      // cap: the bow, built apart and set in place first
            const double q=2*pi*(i+.5*(int(y/12)%2))/n,R0=hullAt(y/L),R1=hullAt(std::min(1.,(y+12)/L)),R=(R0+R1)/2;if(R<3)continue;const P out=around_(q,1,0),along{out.z,0,-out.x},up=(out*(R1-R0)+P{0,12,0}).unit(),nn=along.cross(up)*(along.cross(up).dot(out)<0?-1.:1.);
            const double w=pi*R/n*1.012,half=std::hypot(6.,(R1-R0)/2)+.02,sink=.06+d.of(0,.10);const double fresh=cap?0:(t-(edge-.05))/.05;const int m=fresh>0?(d.odds(.96)?int(Sage):int(Rust)):d.odds(.97)?r.skin:int(Plate);
            for(int e:{-1,1})slab(out*(R+.2)+P{0,y+6,0}+up*(e*half*.5)-nn*(sink*.5),{w,half*.502,.33},along,(up*(half*.5)+nn*(e*sink*.5)).unit(),m);      // two halves, the middle lies deeper
            const P top=out*(R1+.2)+P{0,y+12,0};slab(top+nn*.34,{w,.10,.05},along,up,Hull);                       // bead of the round seam, over the frame
            const P side=out*(R+.2)+P{0,y+6,0}+along*w+nn*.31;slab(side,{.07,half,.05},along,up,Hull);
            if(m!=r.skin||d.odds(.12)){slab(top+nn*.335-up*.30,{w,.20,.02},along,up,Bronze);slab(top+nn*.332-up*.62,{w,.12,.02},along,up,Dark);slab(side-nn*.02-along*.26,{.17,half,.02},along,up,Bronze);}      // heat colours: straw next to the bead, dark outside it
            if(d.odds(.035)){const P c=out*(R+.2)+P{0,y+6,0}+along*(d.of(-.4,.4)*w)+up*d.of(-3,3)+nn*.33;const P draw50_{d.of(.8,1.8),d.of(.6,1.3),.05};const auto draw49_=(along+up*d.of(-.05,.05)).unit();slab(c,draw50_,draw49_,up,Hull);}      // a patch over a dent or a crack
            if(d.odds(.05))slab(out*(R+.32)+P{0,y+6,0},{1.1,1.1,.32},along,up,Pane);
            if(d.odds(.02)&&!cap){const P c=out*(R+.5)+P{0,y+6,0};b.rod(c,c+nn*2.2,.16,Bronze);b.rod(c+nn*2.2-along*1.2,c+nn*2.2+along*1.2,.12,Bronze);}      // lifting eyes, still on
        }
        {   // what lies in the open areas
            Dice g(4177ull);const int man=suited();const auto at=[&](double i,double y,double in){return around_(2*pi*i/36,hullAt(y/L)-in,y);};
            for(const Area& q:areas){const double y0=12.*q.k,y1=12.*(q.k+q.nk),i0=q.i-.5,i1=q.i+q.ni-.5;
                for(int e:{0,1}){const double i=e?i1:i0;b.rod(at(i,y0,-.3),at(i,y1,-.3),.28,Hull);const double y=e?y1:y0;for(int j=0;j<q.ni*2;++j)b.rod(at(i0+(i1-i0)*j/(q.ni*2),y,-.3),at(i0+(i1-i0)*(j+1)/(q.ni*2),y,-.3),.28,Hull);}      // a frame round the opening
                for(int k_=0;k_<=q.nk*2;++k_)for(int j=0;j<q.ni*2;++j){const double y=y0+(y1-y0)*k_/(q.nk*2);b.rod(at(i0+(i1-i0)*j/(q.ni*2),y,1.),at(i0+(i1-i0)*(j+1)/(q.ni*2),y,1.),k_%2?.22:.45,Hull);}
                if(q.use==1)for(int j=0;j<=q.ni*2;++j){const double i=i0+(i1-i0)*j/(q.ni*2);b.rod(at(i,y0,.5),at(i,y1,.5),.20,j%3?int(Hull):int(Rust));}
                if(q.use==2){const int n=5+int(g.of(0,5.99));for(int j=0;j<n;++j){const double i=i0+(i1-i0)*(j+.5)/n;const auto s=g.of(.35,1.1);const int m=g.odds(.45)?int(Copper):g.odds(.5)?int(Ochre):g.odds(.5)?int(White):int(Plate);const double cut=y1-(g.odds(.3)?g.of(4,16):0);b.rod(at(i,y0,2.4),at(i,cut,2.4),s,m);for(double y=y0+4;y<cut;y+=8)b.rod(at(i,y-.3,2.4),at(i,y+.3,2.4),s+.22,Bronze);if(j&&g.odds(.5)){const double y=g.of(y0+3,y1-3);b.rod(at(i,y,2.),at(i-(i1-i0)/n,y+2,2.),s*.6,m);}}}
                if(q.use==3){const int n=std::max(1,q.ni/2),m=std::max(1,q.nk/3);for(int j=0;j<n;++j)for(int k_=0;k_<m;++k_){const double i=i0+(i1-i0)*(j+.5)/n,a=y0+(y1-y0)*(k_+.14)/m,c=y0+(y1-y0)*(k_+.86)/m,s=std::min(6.4,2*pi*hullAt((a+c)/2/L)/36*(i1-i0)/n*.42);const int mat=(j+k_)%3==0?int(White):(j+k_)%3==1?int(Copper):int(Sage);b.rod(at(i,a+s*.5,s*.6),at(i,c-s*.5,s*.6),s,mat);for(double y:{a+s*.5,c-s*.5})b.put(Oval,at(i,y,s*.6),{s,s*.6,s},mat);for(double y:{a+s,(a+c)/2,c-s})b.rod(at(i,y-.25,s*.6),at(i,y+.25,s*.6),s+.25,Hull);}}
                if(q.use==4)for(int k_=0;k_<q.nk*2;++k_){const double y=y0+6.*k_+1;const double deep=g.of(7,15);for(int j=0;j<q.ni;++j){if(g.odds(.18))continue;const double i=i0+j+.5;const P u=around_(2*pi*i/36,1,0);const double R=hullAt(y/L);slab(u*(R-1.5-deep/2)+P{0,y,0},{pi*R/36*.96,.22,deep/2},{u.z,0,-u.x},{0,1,0},g.odds(.7)?int(Slab):int(Plate));if(g.odds(.35)){stand(man,u*(R-3.)+P{0,y+.22,0},{0,1,0},u*(g.odds(.5)?1.:-1.),unsigned(k_*7+j));}if(g.odds(.4))b.box(u.x*(R-7)-1,u.x*(R-7)+1,y+.22,y+1.8,u.z*(R-7)-1,u.z*(R-7)+1,Ochre);}}
                // work light in the opening: bare tubes under its upper edge, so it burns by day too
                const int n=std::max(1,q.ni/2);for(int j=0;j<n;++j)for(int k_=0;k_<=q.nk/3;++k_){const double i=i0+(i1-i0)*(j+.5)/n,y=y0+(y1-y0)*(k_+.5)/(q.nk/3+1);const P u=around_(2*pi*i/36,1,0);const P c=u*(hullAt(y/L)-.4)+P{0,y,0};b.put(Cylinder,c,{.08,2.6,.08},Lamp);slab(c+u*.5,{.5,2.8,.06},{u.z,0,-u.x},{0,1,0},Dark);}}
            // belts of double plates and raised strakes: the skin is not one sheet
            for(int j=0;j<26;++j){const double y=12*int(g.of(2,L*done/12-6));const int i=int(g.of(0,35.99)),ni=2+int(g.of(0,9.99));const auto h=g.of(1.1,3.4);const int m=g.odds(.5)?int(Hull):g.odds(.5)?int(Plate):int(Rust);for(int k_=0;k_<ni*2;++k_){if(areaAt((i+k_/2)%36,int(y/12))||areaAt((i+k_/2)%36,int((y+6)/12)))continue;const double a=2*pi*(i+k_*.5)/36;const P u=around_(a,1,0);const double R=hullAt((y+6)/L);slab(u*(R+.72)+P{0,y+6,0},{pi*R/72*.98,h,.12},{u.z,0,-u.x},(u*(hullAt((y+12)/L)-hullAt(y/L))+P{0,12,0}).unit(),m);}}
        }
        // Frame numbers in strokes 5 m high, white, every 120 m on four sides; the ship's own number 34 m high on two. Read from outside, y up: the reader's right is -along.
        const auto write=[&](int value,double q,double y,double size){char s[8];std::snprintf(s,sizeof s,"%d",value);const int len=int(std::strlen(s));static const int seg[10]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
            for(int k=0;k<len;++k)for(int g=0;g<7;++g){if(!(seg[s[k]-'0']>>g&1))continue;static const double at[7][3]={{0,1,0},{.5,.5,1},{.5,-.5,1},{0,-1,0},{-.5,-.5,1},{-.5,.5,1},{0,0,0}};const double h=size/2,x=(k-(len-1)*.5)*size*.78+at[g][0]*h,yy=y+at[g][1]*h;const int cuts=at[g][2]>0?std::max(1,int(size/12)):std::max(1,int(size/10));
                for(int c=0;c<cuts;++c){const double f=((c+.5)/cuts-.5)*h*.86,xx=x+(at[g][2]>0?0:f),yc=yy+(at[g][2]>0?f:0),R=hullAt(yc/L);const double qq=q-xx/R;const P o=around_(qq,1,0),al{o.z,0,-o.x};slab(o*(R+.66)+P{0,yc,0},at[g][2]>0?P{h*.10,h*.43/cuts,.03}:P{h*.43/cuts,h*.10,.03},al,(o*(hullAt((yc+1)/L)-hullAt((yc-1)/L))+P{0,2,0}).unit(),White);}}};
        for(double y=66;y<L*(done-.12);y+=120)for(int j=0;j<4;++j)write(int(y/12),pi/2*j+.35,y,5);
        {const int own=3+int(d.of(0,57));for(int j=0;j<2;++j)write(own,pi*j+pi/2,L*std::min(.25,done*.5),34);}
        // Stern: a thrust block with ribs, so that it reads as the end that pushes.
        b.ring(0,0,-9,3,36,36,5,Hull);for(int j=0;j<20;++j){const P u=around_(2*pi*j/20,1,0);slab(u*39.+P{0,-3,0},{.8,15,3.6},{u.z,0,-u.x},{0,1,0},Hull);}for(int j=0;j<4;++j){const P u=around_(pi/2*j+pi/4,1,0);slab(u*62.+P{0,30,0},{.6,46,22},{u.z,0,-u.x},{0,1,0},r.skin);}      // four cooling fins
        for(int j=0;j<5;++j){const double q=2*pi*j/5;const P c=j?around_(q,20,0):P{};b.flare(c.x,c.z,-46,0,8.5,8.5,8.5,false,Dark);b.ring(c.x,c.z,-48,-44,12,12,3.6,Bronze);b.rod(c+P{0,-46,0},c+P{0,6,0},6,Hull);}
        return add();
    }
    int drumRoom(){                                                             // a twenty-fourth of the garden drum, 60 m to the floor: x along the rim, y towards the axis
        const Aside aside(*this);const double L=2*60*std::tan(pi/24),h=L/2+.05;b.box(-h,h,-1.6,0,-22,22,r.wall);b.box(-h,h,0,.05,-22,22,Pave);
        for(int e:{-1,1}){b.box(-h+.8,h-.8,0,.5,e>0?3:-13,e>0?13:-3,Timber);b.bed(-h+1,h-1,.47,e>0?3.2:-12.8,e>0?12.8:-3.2,.8,7,.7,.9,true);for(int s=0;s<2;++s){const auto draw52_=bay[d.odds(.4)?1:0];const auto draw51_=unsigned(d.next());b.place(draw52_,{e>0?-wide/2:wide/2,4.*s,e*18.},e>0?0:pi,1,1,1,draw51_);}b.box(-h,h,0,9,e>0?19.4:-22,e>0?22:-19.4,r.wall);for(int w:{-1,1})b.box(w>0?wide/2:-h,w>0?h:-wide/2,0,9,e>0?18:-22,e>0?22:-18,r.wall);b.box(-h,h,9,60*.999,e>0?21.6:-22,e>0?22:-21.6,r.wall);}
        b.rod({0,0,0},{0,4,0},.07,r.frame);b.put(Oval,{0,4.2,0},{.25,.25,.25},Lamp);return add();
    }
    // Rib 8, inner side: three galleys, the middle one closed for good. Rib 9: the row of models behind bowed glass (form `yard-glass`).
    void galleries(double y0){
        const double q0=pi*1.25;const auto spot=[&](double a,double in,double y){return around_(q0+a/159.,159-in,y);};
        const auto part=[&](double a,double in,double y,double ha,double hi_,double hy,int m){const P u=around_(q0+a/159.,1,0);slab(spot(a,in,y),{ha,hi_,hy},{u.z,0,-u.x},u,m);};
        for(int g=-1;g<=1;++g){const double y=y0+ribGap*8,c=g*47.;for(int i=0;i<8;++i){const double a=c-17.5+5*i;part(a,5.8,y-6.8,2.52,2.8,.25,r.trim);part(a,5.8,y+6.8,2.52,2.8,.25,r.trim);
                if(g==0){for(int j=0;j<9;++j)part(a,8.55+.05*(j%2),y-5.9+1.45*j,2.3,.06,.70,d.odds(.8)?r.trim:int(Hull));part(a,8.75,y-6.1,2.,.12,.5,Timber);part(a,8.6,y+6.3,2.2,.2,.18,Wool);b.rod(spot(a-1.9,8.8,y+5.6),spot(a+1.9,8.8,y+5.6),.05,Bronze);}      // shutters down, tables folded up, awning rolled
                else{part(a,8.2,y-3.4,2.4,.05,.12,Bronze);part(a,8.3,y+1.6,2.2,.04,3.6,Pane);part(a,10.,y-4.2,1.7,.95,.06,Timber);b.rod(spot(a,9.2,y-6.6),spot(a,9.8,y-4.3),.07,r.frame);for(int s:{-1,1})b.put(Oval,spot(a+s*.9,10.1,y-3.95),{.16,.12,.16},s>0?Saffron:Copper);const P u=around_(q0+a/159.,1,0);slab(spot(a,10.6,y+5.4),{2.3,2.3,.04},{u.z,0,-u.x},u*1.+P{0,.32,0},(i+g)%2?Saffron:Wool);b.rod(spot(a,8.4,y+4.4),spot(a,12.7,y+6.),.05,r.frame);b.put(Oval,spot(a,9.6,y+4.2),{.26,.26,.26},Lamp);}
                for(int s:{-1,1})b.rod(spot(a+s*2.45,8.5,y-6.6),spot(a+s*2.45,8.5,y+6.6),.10,Bronze);}
            for(int s:{-1,1})part(c+s*20.1,5.8,y,.2,2.8,7,r.trim);
            if(g==0){b.rod(spot(21,9,y-6.4),spot(31,21,y-9),.5,Hull);for(int i=0;i<6;++i)b.rod(spot(21+1.6*i,9+2.*i,y-6.1-.4*i),spot(21+1.6*i,9+2.*i,y-5.1-.4*i),.04,Bronze);}else b.rod(spot(c-g*20,8,y-6.4),spot(c-g*20+g*-1.,8,y-6.4),.5,Hull);}
        const double y=y0+ribGap*9;for(int i=0;i<12;++i){const double a=-27.5+5*i;part(a,3.,y-6.2,2.52,3.,.2,r.trim);part(a,3.,y+6.2,2.52,3.,.2,r.trim);part(a,.6,y,2.52,.15,6,Timber);
            for(int j=0;j<=8;++j){const double w=-1+j*.25,in=6+3.2*(1-w*w),w1=-1+(j+1)*.25,in1=6+3.2*(1-w1*w1);if(j<8)b.rod(spot(a-2.5,in,y+6*w),spot(a-2.5,in1,y+6*w1),.09,Bronze);if(j%2==0)b.rod(spot(a-2.5,in,y+6*w),spot(a+2.5,in,y+6*w),.05,Bronze);}}
        for(int i=0;i<26;++i){const double a=-28.7+2.3*i,k_=.35+.016*i;const P u=around_(q0+a/159.,1,0),s{u.z,0,-u.x},c=spot(a,3.4,y-.6+.9*(i%2));b.rod(c-P{0,4.6+.9*(i%2),0},c,.05,Bronze);slab(c-P{0,4.7+.9*(i%2),0},{.6,.6,.3},s,u,Timber);Solid& hull=b.put(Oval,c+P{0,.3,0},{k_*(i%3?.8:1.4),.16+.01*(i%5),.2},i%4==0?int(Copper):i%4==1?int(White):i%4==2?int(Hull):int(Ochre));hull.u=s;hull.v={0,1,0};hull.w=s.cross(P{0,1,0});if(i%2)b.rod(c+P{0,.3,0}-s*(k_*.9),c+P{0,.3,0}-s*(k_*1.25),.13,Bronze);b.rod(spot(a,3.4,y+5.9),spot(a,3.4,y+3.),.02,Dark);b.put(Oval,spot(a,3.4,y+2.9),{.13,.10,.13},Lamp);}
    }
    int yard(){
        whole();done=r.wear==1?.27:r.wear==2?.74:.46;const double L=ribGap*(ribs_-1);const int hoops[3]={hoopHouse(0),hoopHouse(1),hoopHouse(2)},hull=ship(),burnt=burntRib();const double y0=-L/2;const double from=y0+140;
        b.place(hull,{0,from,0},0,1,1,1,1);
        for(int i=0;i<ribs_;++i){const double y=y0+ribGap*i;const int age=r.wear==1?(i%3==1?2:0):r.wear==2?1:i<4?0:i==ribs_-1?2:1;if(r.wear==1&&(i==14||i==15||i==19))continue;if(r.wear==2&&i>=13&&i<19)for(int j=0;j<48;++j){const double q=2*pi*j/48;if(j%12>8)continue;slab(around_(q,ribR+9,y+ribGap/2),{11.2,ribGap/2,.4},{std::cos(q),0,-std::sin(q)},{0,1,0},j%5?int(Hull):int(Pane));}      // old: ribs taken out for their steel; new: a closed hood over the bow
            b.place(r.wear==0&&i==5?burnt:hoops[age],{0,y,0},2*pi*i/ribs_*.0,1,1,1,unsigned(d.next()));b.copies.back().dress=100+int(d.of(0,19.99));
            if(r.wear==0&&i<4)oldRib(y,i);
            const double t=(y-from)/shipL;if(t<=.01||t>=.93)continue;const double R=hullAt(t);                                 // clamps with pads: the only touch between yard and ship
            for(int j=0;j<4;++j){const double q=pi/2*j+pi/4;const P u=around_(q,1,0),s{u.z,0,-u.x};if(age==2)slab(u*(ribR-13.4)+P{0,y,0},{.5,11,7.6},u,{0,1,0},r.trim);slab(u*((ribR-12+R+3)/2)+P{0,y,0},{(ribR-12-R-3)/2+.4,1.6,1.6},u,{0,1,0},r.trim);for(int e:{-1,1})b.rod(u*(ribR-13)+s*(e*9.)+P{0,y,0},u*(R+8)+P{0,y,0},.5,r.frame);slab(u*(R+1.6)+P{0,y,0},{1.9,5,5},u,{0,1,0},Copper);slab(u*(R+.35)+P{0,y,0},{.7,4.4,4.4},u,{0,1,0},Dark);}
        }
        for(int e:{-1,1}){                                                       // two long beams: closed, windows, hatches, a goods track
            const double x=e*(ribR+7);b.box(x-6,x+6,y0-20,-y0+20,-7,7,r.wall);for(double y=y0;y<-y0;y+=30){b.box(x+(e>0?5.9:-6.2),x+(e>0?6.2:-5.9),y+4,y+16,-2,2,Pane);b.box(x-3,x+3,y+4,y+18,6.9,7.3,d.odds(.3)?Rust:Hull);b.box(x-3,x+3,y+20,y+24,-7.3,-6.9,Pane);}for(int q:{-1,1})b.rod({x+q*2.,y0-18,-7.8},{x+q*2.,-y0+18,-7.8},.3,Bronze);for(double y=y0+15;y<-y0;y+=60)b.box(x-3,x+3,y-.3,y+.3,-8,-6.9,r.frame);}
        const auto absent=[&](int i){return r.wear==1&&(i==14||i==15||i==19);};for(int i=0;i+1<ribs_;++i)for(int j=0;j<8;++j){if(absent(i)||absent(i+1))continue;const double q=pi/4*j+pi/8,p=q+pi/4,y=y0+ribGap*i;const P a=around_(q,ribR-2,y+6.5),c=around_(p,ribR-2,y+ribGap-6.5);if((i+j)%2)b.rod(a,c,.35,r.frame);else b.tube(a,(a+c)*.5+around_(q+pi/8,d.of(14,34),0),c,.3,Dark);}      // every second one taut
        {   // Where the skin grows: staging round the hull, planks on brackets, cranes on the ribs with plates in their hooks, people in suits on lines.
            const int man=suited();const double front=from+done*shipL;for(int row=-5;row<=5;++row){const double y=front+row*7.,t=(y-from)/shipL;if(t<.03||t>.9)continue;const double R=hullAt(t)+2.4;
                for(int i=0;i<40;++i){const double q=2*pi*i/40,p=2*pi*(i+1)/40;const P u=around_(q,1,0),w=around_(p,1,0);if(d.odds(.12))continue;b.rod(u*(R+1.6)+P{0,y,0},w*(R+1.6)+P{0,y,0},.05,r.frame);b.rod(u*(R+1.6)+P{0,y,0},u*(R+1.6)+P{0,y+7,0},.05,Bronze);b.rod(u*(R-1.6)+P{0,y,0},u*(R+1.6)+P{0,y,0},.05,r.frame);
                    const P m=(u+w).unit();if(d.odds(.7))slab(m*(R+.7)+P{0,y-.08,0},{R*pi/40-.05,.75,.04},{m.z,0,-m.x},m,Timber);if(d.odds(.14)){const int side=d.odds(.5)?1:-1;stand(man,m*(R+.3)+P{0,y,0},{0,1.*side,0},m*-1.,unsigned(d.next()));b.tube(m*(R+.6)+P{0,y+side*1.2,0},m*(R+3)+P{0,y+side*3.,0},w*(R+1.6)+P{0,y,0},.012,Saffron);}
                    if(d.odds(.05))b.put(Oval,m*(R+1.9)+P{0,y+2,0},{.22,.22,.22},Lamp);}}
            for(int i=0;i<ribs_;++i){const double y=y0+ribGap*i;if(std::abs(y-front)>200||(r.wear==1&&(i==14||i==15||i==19)))continue;for(int j=0;j<3;++j){const double q=d.of(0,2*pi),t=std::clamp((y-from)/shipL,.02,.95),R=hullAt(t)+14+d.of(0,12);const P u=around_(q,1,0),s{u.z,0,-u.x},foot=u*(ribR-14)+P{0,y+8.4,0},tip=u*R+P{0,y+d.of(16,46),0};
                    slab(foot,{3,1.4,2.2},s,{0,1,0},Ochre);for(int g:{-1,1})for(int f:{-1,1})b.rod(foot+s*(g*1.3)+P{0,f*1.2,0},tip+s*(g*.4)+P{0,f*.4,0},.12,Ochre);for(int k=1;k<12;++k){const double a=k/12.,c=(k-1)/12.;for(int g:{-1,1})b.rod(foot+(tip-foot)*a+s*(g*(1.3-.9*a))+P{0,1.2-.8*a,0},foot+(tip-foot)*c-s*(g*(1.3-.9*c))-P{0,1.2-.8*c,0},.05,Ochre);}
                    const P draw54_{d.of(2.5,4.5),5.9,.3};const auto draw53_=d.odds(.85)?int(Sage):int(Rust);slab(tip-u*6.,draw54_,s,{0,1,0},draw53_);for(int g:{-1,1})b.rod(tip,tip-u*5.8+s*(g*2.)+P{0,g*4.,0},.04,Dark);const P c=foot-u*1.2+s*3.4;b.box(c.x-1,c.x+1,c.y-1,c.y+1,c.z-1,c.z+1,Pane);b.put(Oval,tip+P{0,1.,0},{.25,.25,.25},Lamp);if(d.odds(.7))stand(man,foot+P{0,1.5,0}-s*2.,{0,1,0},u*-1.,unsigned(d.next()));}}
            // Light where the work is, by day too: twelve rails along the hull, held at the ribs, each with banks of three bare tubes 9 m long before a dark reflector. Tubes are the kit's work lamps: they burn at every hour.
            Dice g(7311ull);for(int i=0;i+1<ribs_;++i){const double y=y0+ribGap*i;if(std::abs(y+ribGap/2-front)>330||(r.wear==1&&i>=13&&i<=19))continue;for(int j=0;j<12;++j){const double q=2*pi*(j+.5)/12;const P u=around_(q,1,0),s{u.z,0,-u.x};const double Ra=hullAt(std::clamp((y-from)/shipL,.03,.95))+11,Rb=hullAt(std::clamp((y+ribGap-from)/shipL,.03,.95))+11;
                b.rod(u*Ra+P{0,y,0},u*Rb+P{0,y+ribGap,0},.28,r.frame);b.rod(u*(ribR-13)+P{0,y,0},u*Ra+P{0,y,0},.22,r.frame);
                for(int k=0;k<5;++k){const double f=(k+.5)/5;const P c=u*(Ra+(Rb-Ra)*f-1.2)+P{0,y+ribGap*f,0};slab(c+u*.5,{1.5,5.,.10},s,{0,1,0},Dark);for(int e:{-1,1})slab(c+s*(e*1.6)+u*.1,{.06,5.,.5},s,{0,1,0},Dark);b.rod(c+u*.5,c+u*1.2,.2,r.frame);for(int e:{-1,0,1})b.put(Cylinder,c+s*(e*.9),{.07,4.5,.07},Lamp);}}}
            // The next shift: people in suits on the glove rails of the ribs, on lines.
            for(int i=0;i<ribs_;++i){const double y=y0+ribGap*i;if(r.wear==1&&(i==14||i==15||i==19))continue;const int many=std::abs(y-front)<330?18:6;for(int j=0;j<many;++j){const double q=g.of(0,2*pi),e=g.odds(.5)?1:-1,R=g.odds(.5)?ribR-9:ribR-3;const P u=around_(q,1,0),s{u.z,0,-u.x};stand(man,u*R+P{0,y+e*8.75,0},{0,e,0},s*(g.odds(.5)?1.:-1.),unsigned(j*31+i));b.tube(u*R+P{0,y+e*9.7,0},u*(R+.7)+P{0,y+e*9.4,0}+s*1.5,u*R+P{0,y+e*8.6,0}+s*3.,.012,Saffron);}}
            // Lamps of the ribs themselves, both faces: banks of two tubes every 30 degrees, thrown inwards on the ship and along the rib.
            for(int i=0;i<ribs_;++i){const double y=y0+ribGap*i;if(r.wear==1&&(i==14||i==15||i==19))continue;const bool busy=std::abs(y-front)<460;for(int j=0;j<(busy?12:6);++j){const double q=2*pi*(j+.25)/(busy?12:6);const P u=around_(q,1,0),s{u.z,0,-u.x};for(int e:{-1,1}){const P c=u*(ribR-4)+P{0,y+e*11.2,0};b.rod(u*(ribR-4)+P{0,y+e*8.,0},c,.18,r.frame);slab(c+P{0,e*.35,0},{3.2,.08,.5},s,{0,1,0},Dark);Solid& t=b.put(Cylinder,c,{.08,2.8,.08},Lamp);t.v=s;t.u={0,1,0};t.w=t.u.cross(t.v);}}}
            // Welding at the edge of the skin: points of hard light with a hood over the hand.
            {Dice g2(511ull);for(int j=0;j<16;++j){const double q=g2.of(0,2*pi),y=front+g2.of(-70,46),R=hullAt(std::clamp((y-from)/shipL,.03,.95));const P u=around_(q,1,0),s{u.z,0,-u.x};const P c=u*(R+1.1)+P{0,y,0};b.put(Cylinder,c,{.05,.14,.05},Lamp);stand(man,u*(R+.4)+s*1.1+P{0,y-.9,0},{0,1,0},s*-1.,unsigned(j));}}
        }
        // Stores: plates in nets, tied to a rib.
        for(int i=0;i<9;++i){const double y=y0+ribGap*(1+int(d.of(0,ribs_-3.)))+60,q=d.of(.5,pi-.5)+(i%2?pi:0);const P u=around_(q,1,0),s{u.z,0,-u.x},c=u*(ribR+62)+P{0,y,0};for(int j=0;j<14;++j){const P draw57_{d.of(8,15),d.of(5,9),.3};const auto draw56_=s*1.+P{0,d.of(-.2,.2),0};const auto draw55_=d.odds(.6)?Hull:d.odds(.5)?Plate:Rust;slab(c+u*(j*1.1-7),draw57_,draw56_,{0,1,0},draw55_);}for(int e:{-1,1})for(int f:{-1,1}){b.rod(c+s*(e*15.)+P{0,f*9.,0}+u*-9.,around_(q,ribR,y+f*54.),.25,Dark);b.rod(c+s*(e*15.)+P{0,f*9.,0}+u*-9.,c+s*(e*15.)+P{0,f*9.,0}+u*9.,.2,Dark);}for(int g=-3;g<=3;++g)for(int z:{-9,9})b.rod(c+s*(g*5.)+P{0,-9,0}+u*double(z),c+s*(g*5.)+P{0,9,0}+u*double(z),.08,Dark);for(int g=-2;g<=2;++g)for(int z:{-9,9})b.rod(c+s*-15.+P{0,g*4.5,0}+u*double(z),c+s*15.+P{0,g*4.5,0}+u*double(z),.08,Dark);}
        // The slip: past the last rib the ship leaves between eight rails that open like a funnel, with lamps at every tie and two tugs waiting on slack lines.
        {const double ye=y0+ribGap*(ribs_-1)+8,len_=520;for(int j=0;j<8;++j){const double q=pi/4*j+pi/8;const auto at=[&](double f){return around_(q,ribR-10+70*f*f,ye+len_*f);};for(int k=0;k<10;++k){const P u0=at(k/10.),u1=at((k+1)/10.);b.rod(u0,u1,1.1,r.frame);const P w0=around_(q+pi/4,ribR-10+70*k*k/100.,ye+len_*k/10.);if(k%3==0&&k)b.rod(u0,w0,.7,r.frame);if(k%3==0){b.rod(u0,u0-around_(q,4,0),.3,Bronze);b.put(Oval,u0-around_(q,4.6,0),{.7,.7,.7},Lamp);}}
            const P e=at(1);b.put(Oval,e+P{0,1.6,0},{1.3,1.3,1.3},Lamp);}
            for(int e:{-1,1}){const P c{e*70.,ye+len_+60,e*24.};b.rod(c-P{0,14,0},c+P{0,14,0},7,r.wall);b.put(Oval,c+P{0,15,0},{7,6,7},Pane);b.ring(c.x,c.z,c.y-18,c.y-13,5,5,1.6,Bronze);b.tube(c-P{0,14,0},c*.6+P{0,(ye+len_)*.4-40,0},{e*4.,from+shipL*.985,0},.35,Dark);}}
        // The garden drum at the stern end, on the still axle between the beams; one turn in 22 s.
        const double yd=y0-120;const int room=drumRoom();for(int i=0;i<24;++i){const double q=2*pi*(i+.5)/24;const P out=around_(q,1,0);stand(room,out*60.+P{0,yd,0},out*-1.,{0,1,0},unsigned(i));}
        for(int e:{-1,1}){b.ring(0,0,yd+e*25-1.5,yd+e*25+1.5,9,9,4,Bronze);b.drum(0,0,yd+(e>0?20:-34),yd+(e>0?34:-20),6,6,r.wall);b.rod({-(ribR+7),y0-14,e*4.},{-3,yd+e*30,0},2,r.wall);b.rod({ribR+7,y0-14,e*4.},{3,yd+e*30,0},2,r.wall);}
        if(r.wear==0)galleries(y0);
        for(int i=0;i<7;++i){const double q=d.of(0,2*pi);const auto draw61_=ribR+d.of(40,150);const auto draw60_=d.of(y0,-y0);const auto draw59_=around_(q,draw61_,draw60_);const auto draw58_=d.of(0,6);b.shuttle(draw59_,draw58_);}
        return add();
    }

    // ================= D. the boulder village
    int gate(int v){                                                            // a door in cut rock: y out of the rock, 0 at its surface; cut collar, round door, window, lamp, rail
        const Aside aside(*this);const int cloth_[5]={Saffron,Indigo,Rose,Olive,Copper};const int c=cloth_[v%5];
        b.box(-3.6,3.6,-6,.5,-2.4,2.4,Quarry);b.ring(-1.5,0,.3,.95,1.35,1.35,.35,Bronze);b.drum(-1.5,0,.3,.62,1.02,1.02,c);b.drum(-1.5,0,.6,.7,.35,.35,Pane);b.rod({-2.1,.85,0},{-.9,.85,0},.04,Bronze);
        b.box(.5,2.9,.3,.56,-1.,1.,Pane);for(double x:{.42,1.7,2.98})b.box(x-.06,x+.06,.4,.72,-1.1,1.1,r.frame);for(double z:{-1.06,1.06})b.box(.4,3.,.4,.72,z-.06,z+.06,r.frame);
        b.rod({-3.1,.4,1.5},{-3.1,1.5,1.5},.05,r.frame);if(!lampless_)b.put(Oval,{-3.1,1.65,1.5},{.16,.16,.16},Lamp);for(int i=0;i<4;++i)b.rod({-3.3+2.2*i,.4,-1.9},{-3.3+2.2*i,1.3,-1.9},.03,r.frame);b.rod({-3.3,1.3,-1.9},{3.3,1.3,-1.9},.035,c);
        if(v%2)for(int i=0;i<5;++i)b.put(Oval,{3.2+.2*(i%2),.9+.16*i,1.5},{.14,.12,.14},i%2?Saffron:Olive);return add();      // a net of vegetables from the drum
    }
    int smallWheel(){                                                           // 40 m, one turn in 23 s: beds, children, the sick
        const Aside aside(*this);const double R=42;const int in=shell(R+3.4);for(int s=0;s<2;++s)b.place(in,{0,-4.+4*s,0},.04*s,1,1,1,unsigned(d.next()));b.ring(0,0,-4.6,4.6,R,R,5,r.wall);for(int e:{-1,1})b.ring(0,0,e>0?4:-5,e>0?5:-4,R+3.8,R+3.8,9,r.trim);
        for(int i=0;i<4;++i){const double q=pi/2*i;b.rod(around_(q,3,0),around_(q,R-3,0),1.5,r.wall);}b.drum(0,0,-7,7,5,5,r.wall);return add();
    }
    // One of seven sorts, by record: 0 the usual one; 1 ice cutters, 2 round roofs in line with the planet, 3 rope makers, 4 cells, 5 the deserted street, 6 pilots (history: odd/boulders.json).
    int village(int count,int sort){
        const size_t before=k.lib.f.part.size();whole();rocks_.clear();homes_=links_=0;const auto dir=[&]{P v;do v={d.of(-1,1),d.of(-1,1),d.of(-1,1)};while(v.size()>1||v.size()<.2);return v.unit();};const auto any=[&]{return int(d.of(0,11.99));};
        if(sort==3)for(int i=0;i<9;++i){const double s=d.of(20,30);rockAt({-200.+50*i,d.of(-5,5),-s*1.05-9},s,any(),dir(),dir());}                       // beads along the rope walk
        else if(sort==5)for(int e:{-1,1})for(int i=0;i<5;++i){const double s=d.of(27,36);rockAt({-124.+62*i+d.of(-6,6),d.of(-9,9),e*(s*1.05+27)},s,any(),dir(),dir());}
        else if(sort==4)for(int i=0;i<5;++i){const double s=i?d.of(80,118):125;const P n=i?(dir()+P{0,.0,0}).unit():P{0,1,0};rockAt({0,0,0},s,any(),dir(),dir());if(i){const size_t o=size_t(d.of(0,i-.01)),me=rocks_.size()-1;rocks_[me].c=rocks_[o].c+n*(surface(o,n)+surface(me,n*-1.)-s*.04);bool ok=true;for(size_t j=0;j<me;++j)ok&=j==o||(rocks_[j].c-rocks_[me].c).size()>(rocks_[j].s+s)*.95;if(!ok){rocks_.pop_back();if(homes_++<4000)--i;}}}      // leaning on each other, no struts
        else for(int tries=0;int(rocks_.size())<count&&tries<20000;++tries){                  // close, never touching: a gap of 14 to 34 m to the nearest
            const double s=rocks_.empty()?d.of(80,100):d.of(22,rocks_.size()<5?95:60);P c;if(!rocks_.empty()){const RockAt& o=rocks_[size_t(d.of(0,double(rocks_.size())-.01))];c=o.c+dir()*((o.s+s)*1.06+d.of(12,30));}
            if(std::abs(c.y)>260)continue;bool ok=true;for(const RockAt& o:rocks_)ok&=(o.c-c).size()>(o.s+s)*1.06+11;if(!ok)continue;const bool cut=sort==1&&rocks_.size()%3==0;rockAt(c,s,any()+(cut?1000*(rocks_.empty()?99:int(d.of(18,42))):0),cut?(P{0,-.6,1}+dir()*.4):dir(),dir());}
        homes_=0;const std::vector<RockAt> all=rocks_;const size_t N=all.size();int gates[10];lampless_=sort==4;for(int v=0;v<10;++v)gates[v]=gate(v);
        // Doors look into the gaps, towards neighbours; those of the cells are half as large and few.
        struct Door {P at,n;int c;};std::vector<Door> doors;const double small_=sort==4?.55:1;
        for(size_t i=0;i<N;++i){const int family=int(d.of(0,4.99)),want=sort==4?7:int(all[i].s/(sort==3||sort==5?5:9));for(int j=0,t=0;j<want&&t<500;++t){P n=dir();double best=0;for(const RockAt& o:all)if((o.c-all[i].c).size()>1&&(o.c-all[i].c).size()<(o.s+all[i].s)*1.15+75)best=std::max(best,n.dot((o.c-all[i].c).unit()));
                if(sort==3)best=n.dot(P{0,0,1});if(sort==5)best=n.dot(P{0,.5,all[i].c.z>0?-.87:.87});if(best<.35||(sort==4&&best>.8))continue;const P at=all[i].c+n*(surface(i,n)-.25);bool free=true;for(const Door& o:doors)free&=(o.at-at).size()>9.5;if(!free)continue;
                const auto draw63_=gates[family+5*int(d.of(0,1.99))];const auto draw62_=unsigned(d.next());stand(draw63_,at,n,dir(),draw62_);Copy& g=b.copies.back();g.sx=g.sy=g.sz=small_;doors.push_back({at,n,family});seen_.push_back({at,n});++homes_;++j;}}
        const int cloth_[5]={Saffron,Indigo,Rose,Olive,Copper};
        const auto tie=[&](size_t i,size_t j){const P a=all[i].c,c=all[j].c,n=(c-a).unit(),s=dir();P x=(s-n*s.dot(n)).unit();const double ra=surface(i,n),rc=surface(j,n*-1.);b.rod(a+n*(ra-3),c-n*(rc-3),std::min(all[i].s,all[j].s)*.035+.7,r.trim);for(int g:{0,1}){const P f=g?c-n*(rc+.2):a+n*(ra+.2);b.rod(f-n*.8,f+n*.8,std::min(all[i].s,all[j].s)*.035+2.1,Hull);}
            for(int e:{-1,1}){const P o=x*(e*.38);const P na=(n+o).unit(),nc=(n*-1.+o).unit();b.rod(a+na*(surface(i,na)-.6),c+nc*(surface(j,nc)-.6),.22,Dark);}
            for(const Door& p:doors)if((p.at-a).size()<all[i].s*1.2&&p.n.dot(n)>.5)for(const Door& q:doors)if((q.at-c).size()<all[j].s*1.2&&q.n.dot(n)<-.5&&d.odds(.18)){const P f=p.at+p.n*.9,g=q.at+q.n*.9;b.rod(f,g,.035,cloth_[p.c]);const int m=int((g-f).size());for(int w=1;w<m;++w)b.put(Oval,f+(g-f)*(double(w)/m),{.075,.075,.075},cloth_[p.c]);}++links_;};      // family ropes with a knot at every metre
        if(sort==3)ropeWalk();else if(sort==5)street();
        if(sort==3||sort==5)for(size_t i=0;i<N;++i){const double e=all[i].c.z>0?1:-1;const P n{0,0,-e},f=all[i].c+n*(surface(i,n)-2);const double end=sort==3?-2.7:std::abs(all[i].c.x)>103?e*11.6:e*24.6;for(int g:{-1,1})b.rod(f+P{g*3.,-1,0},{all[i].c.x+g*3,sort==3?-1.4:-1.2,end},.55,r.trim);if(i+1<N&&all[i+1].c.z*all[i].c.z>0){const P m=(all[i+1].c-all[i].c).unit();const P a=all[i].c+m*(surface(i,m)-.6),c=all[i+1].c-m*(surface(i+1,m*-1.)-.6);if(sort==3&&i==4)for(int g=0;g<3;++g)b.rod(a+P{0,g*.9-.9,0},c+P{0,.9-g*.9,0},.09,Wool);else b.rod(a,c,.3,Dark);}}      // the fifth bead hangs on three thin ropes
        else if(sort!=4){
            // A strut pushes, two cables pull: a tree of links first, so that nothing drifts off alone.
            std::vector<int> in(N);in[0]=1;for(size_t n=1;n<N;++n){double best=1e30;size_t f=0,g=0;for(size_t i=0;i<N;++i)if(in[i])for(size_t j=0;j<N;++j)if(!in[j]){const double q=(all[i].c-all[j].c).size()-1.05*(all[i].s+all[j].s);if(q<best){best=q;f=i;g=j;}}in[g]=1;tie(f,g);
                if(n<=3){const P m=(all[f].c+all[g].c)*.5,e=(all[g].c-all[f].c).unit();P s=dir();s=(s-e*s.dot(e)).unit();common(all[f].c,all[g].c,m+s*(std::min(all[f].s,all[g].s)*.9),0,int(n));}}
            for(size_t i=0;i<N;++i)for(size_t j=i+1;j<N;++j){const double q=(all[i].c-all[j].c).size()-1.05*(all[i].s+all[j].s);if(q<30&&d.odds(.5))tie(i,j);}
            size_t big=0;for(size_t i=0;i<N;++i)if(all[i].s>all[big].s)big=i;const P up{0,-1,0};const double R=surface(big,up);double low=0;for(const RockAt& q:all)low=std::min(low,q.c.y-q.s*1.1);const P hub{all[big].c.x,low-34,all[big].c.z};b.rod(all[big].c+up*(R-4),hub+P{0,-7.4,0},2.6,r.trim);b.place(smallWheel(),hub,0,1,1,1,3);
            if(r.wear==2){const P h2=hub+P{0,-34,0};b.rod(hub,h2,2.2,r.trim);b.place(smallWheel(),h2,.3,1,1,1,4);const int room=drumRoom();const double yd=h2.y-52;b.rod(h2,{h2.x,yd-30,h2.z},2.2,r.trim);for(int i=0;i<24;++i){const double q=2*pi*(i+.5)/24;const P out=around_(q,1,0);stand(room,out*60.+P{h2.x,yd,h2.z},out*-1.,{0,1,0},unsigned(i));}for(int j=0;j<6;++j){const double q=2*pi*j/6;b.rod({h2.x,yd,h2.z},P{h2.x,yd,h2.z}+around_(q,60.6,0),1.2,r.wall);}b.drum(h2.x,h2.z,yd-32,yd-29,3.4,3.4,Bronze);}
        }
        if(r.wear==1){const size_t o=N/2;const P c=all[o].c+dir()*(all[o].s*2.3);for(int j=0;j<60;++j){const auto draw65_=c+dir()*d.of(0,all[o].s*1.1);const auto draw64_=all[o].s*d.of(.05,.26);rockAt(draw65_,draw64_,any(),dir(),dir());}for(int j=0;j<40;++j){const P e=dir(),f=(e+dir()*.8).unit();b.rod(c+e*(all[o].s*1.3),c+f*(all[o].s*1.3),.14,Dark);}b.rod(all[o].c,c,.5,r.frame);}      // old: a rock that broke, its pieces held in a net
        // Nets: rubble on the sunny side; blocks of ice with the ice cutters, sawn square; loose and torn in the deserted street.
        const int nets=sort==1?14:sort==4?1:sort==5?4:sort==3?3:8;for(int i=0;i<nets;++i){const size_t o=size_t(d.of(0,double(N)-.01));const P n=(dir()+(sort==4?P{0,0,1.6}:P{0,1.6,0})).unit();const double s=surface(o,n);const P c=all[o].c+n*(s+11);
            for(int j=0;j<26;++j){const P at=c+dir()*d.of(0,6.6);if(sort==1){const P draw67_{d.of(1.2,1.8),d.of(1.,1.4),d.of(1.,1.4)};const auto draw66_=d.odds(.8)?int(White):int(Pane);slab(at,draw67_,dir(),dir(),draw66_);}else if(sort!=5)rockAt(at,d.of(.6,sort==4?1.2:2.2),any(),dir(),dir());}
            for(int j=0;j<(sort==5?13:26);++j){const P e=dir(),f=(e+dir()*.7).unit();b.rod(c+e*9.,c+f*9.*(sort==5?d.of(.8,1.4):1.),.05,Dark);}for(int j=0;j<3;++j)b.rod(c+dir()*3.,all[o].c+n*(s-.6)+dir()*1.,.14,Dark);b.rod(c-n*9.2,all[o].c+n*(s-1),.4,r.frame);}
        if(sort==1){const RockAt& o=all[0];for(int i=0;i<18;++i){const double q=2*pi*i/18;const P u=(o.v+(o.u*std::cos(q)+o.w*std::sin(q))*.42).unit(),f=o.c+u*(surface(0,u)-.3);b.rod(f,f+u*2.4,.07,Bronze);if(i%3==0)b.put(Oval,f+u*2.6,{.3,.3,.3},Lamp);if(i%2){const P e=o.c+(o.v+(o.u*std::cos(q)+o.w*std::sin(q))*.12).unit()*(surface(0,o.v)+1.);b.rod(f+u*1.2,e+o.v*3.,.04,Saffron);}}b.rod(o.c+o.v*(surface(0,o.v)-.4),o.c+o.v*(surface(0,o.v)+.5),7,Timber);for(int i=0;i<5;++i){const double q=2*pi*i/5;b.rod(o.c+o.v*(surface(0,o.v)+.5)+(o.u*std::cos(q)+o.w*std::sin(q))*4.,o.c+o.v*(surface(0,o.v)+1.3)+(o.u*std::cos(q)+o.w*std::sin(q))*4.,1.1,Timber);}}      // the common room in the first rock: floor of boards, tables, lamps on its walls
        if(sort==2)domes(all);if(sort==4)cells(all);if(sort==6)pilots(all);
        const size_t end=k.lib.f.part.size();(void)end;(void)before;if(sort==5)lastSign();
        return add();
    }
    bool lampless_=false;
    // 400 m under a roof of cloth and boards: rope is laid between the winding house at one end and the drum hall at the other.
    void ropeWalk(){
        for(int e:{-1,1})b.box(-211,211,-1.7,-1.18,e*2.7-.2,e*2.7+.2,Timber);
        for(int i=0;i<=84;++i){const double x=-210+5.*i;for(int e:{-1,1}){b.rod({x,-1.2,e*2.8},{x,3.4,e*2.8},.09,Timber);b.rod({x,3.4,e*2.8},{x,4.6,0},.08,Timber);}b.rod({x,-1.2,-2.8},{x,-1.2,2.8},.10,Timber);if(i%2==0)b.box(x-.06,x+.06,.3,1.5,-1.7,1.7,Timber);if(i%4==0){b.rod({x,4.6,0},{x,4.0,0},.02,Dark);b.put(Oval,{x,3.9,0},{.15,.15,.15},Lamp);}
            if(i<84){for(int j=0;j<4;++j)if(!d.odds(.05))b.box(x+.03,x+4.97,-1.16+.004*j,-1.10+.004*j,-2.7+1.36*j,-2.7+1.36*j+1.3,Timber);const int c=d.odds(.25)?int(Saffron):d.odds(.4)?int(Wool):d.odds(.5)?int(Olive):int(Cloth);for(int e:{-1,1})if(!d.odds(.18)){Solid& q=b.put(Box,{x+2.5,4.03,e*1.45},{2.46,.02,1.62},c);q.v=P{0,.92,e*.39}.unit();q.u={1,0,0};q.w=q.u.cross(q.v);}for(int e:{-1,1})b.rod({x,.6,e*2.8},{x+5,.6,e*2.8},.05,Timber);}}
        for(int j=0;j<5;++j)b.rod({-206,1.56+.02*(j%2),-1.3+.65*j},{206,1.56+.02*(j%2),-1.3+.65*j},.05+.012*j,j%2?int(Wool):int(Ochre));
        {const int man=suited();for(int i=0;i<9;++i){const double x=-190+42.*i+d.of(-9,9),z=(i%2?1:-1)*d.of(1.9,2.3);const P draw69_{d.of(-.4,.4),0,z>0?-1.:1.};const auto draw68_=unsigned(d.next());stand(man,{x,-1.09,z},{0,1,0},draw69_,draw68_);b.tube({x,.1,z},{x+.8,1.2,z*1.12},{x+1.6,3.2,z>0?2.75:-2.75},.013,Saffron);}for(int e:{-1,1})b.rod({-208,3.25,e*2.62},{208,3.25,e*2.62},.03,Bronze);}      // no air here: suits, each on a line that runs along the eaves
        const auto house=[&](double x,double R,int wall,int roof,bool dark){b.rod({x,1,-R*.9},{x,1,R*.9},R,wall);for(int e:{-1,1}){b.rod({x,1,e*R*.9},{x,1,e*(R*.9+.5)},R+.5,r.trim);b.rod({x,1,e*(R*.9+.5)},{x,1,e*(R*.9+1.3)},R*.55,roof);}for(int i=0;i<10;++i){const double q=2*pi*i/10;for(double z:{-R*.45,R*.45}){const P n{std::cos(q),std::sin(q),0},c=P{x,1,z}+n*(R-.1);b.rod(c,c+n*.35,.75,Bronze);b.rod(c+n*.2,c+n*.4,.6,dark?int(Dark):int(Pane));}}};
        house(-222,12,Timber,Copper,false);house(222,15,r.wall,White,false);house(-160,8,Ashlar,Rust,true);b.rod({-160,-7,0},{-160,-1.2,0},.6,r.trim);
        for(int i=0;i<7;++i){const double x=232+3.4*i;b.rod({x,1,-6},{x,1,6},1.5+.2*(i%3),i%2?Wool:Ochre);for(int e:{-1,1})b.rod({x,1,e*6.},{x,1,e*6.4},2.3,Timber);}b.rod({236,1,0},{256,1,0},.5,r.trim);      // drums of finished rope
        for(int i=0;i<150;++i){const double q=i*.61,s=i*.021,R=3.6+1.2*std::sin(3*s);const auto at=[&](double u){const double a=2*pi*u*2,g=2*pi*u*3;return P{-206+(R+1.5*std::cos(g))*std::cos(a),14.+1.7*std::sin(g),(R+1.5*std::cos(g))*std::sin(a)}+P{.5*std::cos(q),.5*std::sin(q*1.3),.5*std::sin(q)};};b.rod(at(i/150.),at((i+1)/150.),.42,i%5==0?int(Saffron):i%5==2?int(Rust):int(Wool));}b.rod({-206,4.4,0},{-206,13,0},.2,Timber);      // the great knot
    }
    // Goods that wait to be carried off, on 2.3 by 1.5 m: 0 crates in three layers, 1 sacks on a pallet, 2 barrels with a coil of rope, 3 baskets of fruit, 4 bales under a cloth.
    int piles_[5]={0,0,0,0,0};
    int pileOf(unsigned s){
        const int k_=int((s>>3)%5u);int& at=piles_[k_];if(at)return at;const Aside aside(*this);const auto h=[&](int i){const double x=std::sin(i*12.9898+k_*37.719)*43758.5453;return x-std::floor(x);};
        const auto crate=[&](double x,double z,double y0,double a,double c,double t,double turn){const P u{std::cos(turn),0,-std::sin(turn)},w{std::sin(turn),0,std::cos(turn)},up{0,1,0},m{x,y0,z};slab(m+up*.02,{a,.02,c},u,up,Timber);for(int i=0;i<3;++i){const double q=t*(.16+.34*i);for(int e:{-1,1}){slab(m+up*q+w*(e*c),{a,t*.13,.012},u,up,Timber);slab(m+up*q+u*(e*a),{.012,t*.13,c},u,up,Timber);}}for(int e:{-1,1})for(int g:{-1,1})slab(m+up*(t*.5)+u*(e*(a-.03))+w*(g*(c-.03)),{.03,t*.5,.03},u,up,Bark);};
        if(k_==0){for(int j=0;j<3;++j)for(int i=0;i<4-j-(j>1);++i){const double x=-.82+.56*i+.27*j+.05*h(i+j*7),z=.22*(h(i+j*9)-.5);crate(x,z-.32,.40*j,.25,.30,.38,.10*(h(i*3+j)-.5));if(j<2)crate(x+.03,z+.34,.40*j,.25,.30,.38,.12*(h(i*5+j)-.5));if(i==0&&j==1)for(int g=0;g<16;++g){const double R=.05+.012*h(g);b.put(Oval,{x-.17+.11*(g%4),.76+.02*h(g+30),z-.52+.13*(g/4)},{R,R,R},g%5?int(Saffron):int(Rust));}}}
        else if(k_==1){for(int i=0;i<6;++i)b.box(-1.08+.38*i,-.80+.38*i,.10,.125,-.62,.62,Timber);for(double z:{-.5,0.,.5})b.box(-1.08,1.08,0,.10,z-.05,z+.05,Timber);for(int j=0;j<3;++j)for(int i=0;i<4-j;++i)for(int e:{-1,1}){if(j==2&&e>0)continue;const double x=-.80+.52*i+.26*j,z=j==2?0:e*.31;const P u=P{1,.10*(h(i+j*5+e)-.5),.16*(h(i*3+j+e)-.5)}.unit(),v=P{0,1,0};Solid& o=b.put(Oval,{x,.27+.25*j,z},{.33,.15,.29},(i+j)%4==3?int(Clay):int(Wool));o.u=u;o.w=u.cross(v).unit();o.v=o.w.cross(o.u);}}
        else if(k_==2){for(int i=0;i<5;++i){const double x=i<3?-.74+.66*i:-.42+.66*(i-3),z=i<3?-.34:.30,t=.86+.06*h(i);b.drum(x,z,0,t*.5,.24,.30,Timber);b.drum(x,z,t*.5,t,.30,.24,Timber);b.ring(x,z,t-.05,t+.02,.245,.245,.03,Bark);for(double q:{.16,.40,.60,.84}){const double R=.24+.06*(1-std::abs(q-.5)*2)+.008;b.ring(x,z,t*q-.022,t*q+.022,R,R,.012,Dark);}}for(int j=0;j<5;++j)b.ring(.94,.34,.055*j,.055*j+.05,.28-.02*(j%2),.28-.02*(j%2),.055,Wool);}
        else if(k_==3){for(int i=0;i<6;++i){const double x=-.78+.76*(i%3)+.08*h(i),z=i<3?-.36:.36,R=.27+.05*h(i+4),t=.34+.10*h(i+8);b.drum(x,z,0,t,R*.82,R,Bark);for(int g=0;g<4;++g)b.ring(x,z,t*(.14+.26*g)-.015,t*(.14+.26*g)+.015,R*(.86+.05*g)+.012,R*(.86+.05*g)+.012,.02,Timber);const int m=i%3==0?int(Olive):i%3==1?int(Rust):int(Saffron);for(int g=0;g<14;++g){const double a=2*pi*h(i*19+g),q=R*.8*std::sqrt(h(i*23+g+3));b.put(Oval,{x+q*std::sin(a),t+.02+.07*(1-q/R),z+q*std::cos(a)},{.062,.055,.062},m);}}}
        else{for(int j=0;j<2;++j)for(int i=0;i<3-j;++i){const double x=-.74+.74*i+.37*j,y0=.02+.50*j,z=.05*(h(i+j*3)-.5);b.box(x-.34,x+.34,y0,y0+.47,-.52+z,.52+z,(i+j)%2?int(Wool):int(Clay));for(double q:{-.18,.18}){b.box(x+q-.02,x+q+.02,y0-.005,y0+.478,-.53+z,.53+z,Bark);}}const P v=P{0,.99,.12}.unit();slab({.02,1.03,.05},{.80,.012,.62},{1,0,0},v,Indigo);for(int e:{-1,1})slab({.02,.83,e*.655+.05},{.80,.20,.012},{1,0,0},{0,1,0},Indigo);}
        return at=add();
    }
    // What makes the street a street after sunset: posts with a globe on both sides, a lamp over every shop door, stalls with a keeper and buyers, goods beside them. Numbers of its own.
    void streetGlobe(P p,double q){b.put(Oval,p,{q,q,q},Lamp);b.drum(p.x,p.z,p.y+q*.80,p.y+q*1.06,q*.70,q*.42,r.frame);b.drum(p.x,p.z,p.y-q*1.10,p.y-q*.82,q*.40,q*.62,r.frame);}
    void streetLife_(){
        Dice g(4409ull);
        for(int i=0;i<18;++i)for(int e:{-1,1}){const double x=-126+14.8*i+(e>0?7.4:0),z=e*6.6;if(x>134)continue;b.drum(x,z,.05,.45,.20,.13,r.trim);b.rod({x,.45,z},{x,3.55,z},.055,r.frame);b.rod({x-.34,3.05,z},{x+.34,3.05,z},.025,r.frame);streetGlobe({x,3.80,z},.22);}
        for(int i=0;i<32;++i)for(int e:{-1,1}){const double x=-103.+6.545*i;if(x>101||g.odds(.16))continue;b.rod({x,3.02,e*11.},{x,3.02,e*9.7},.022,r.frame);b.rod({x,3.02,e*9.7},{x,2.88,e*9.7},.012,Dark);b.drum(x,e*9.7,2.78,2.90,.17,.04,r.trim);b.put(Oval,{x,2.74,e*9.7},{.075,.085,.075},Lamp);}
        for(int i=0;i<15;++i)for(int e:{-1,1}){const double x=-104+14.8*i+(e>0?0.:7.4)+g.of(-.8,.8);const unsigned s=unsigned(g.next());if(std::abs(x)>108)continue;const double z=e*7.3;const int what=int(g.of(0,9.99));
            if(what<5){b.place(stall[s%3],{x,.05,z},e>0?0:pi,1,1,1,s);person({x+.3,.05,z+e*1.5},e>0?pi:0,4);person({x-.6,.05,z-e*1.6},e>0?0:pi,1);if(s%3)person({x+.8,.05,z-e*1.7},(e>0?0:pi)+.4,s%2?7:1);b.place(pileOf(s>>4),{x+3.0,.05,z+e*.3},(e>0?0:pi)+.3*g.of(-1,1),1,1,1,s);}
            else if(what<8){b.place(pileOf(s>>4),{x,.05,z+e*.4},(e>0?0:pi)+.4*g.of(-1,1),1,1,1,s);if(s%2)person({x+1.7,.05,z},g.of(0,2*pi),6);}
            else{b.place(cart,{x,.05,z},pi/2+g.of(-.3,.3),1,1,1,s);person({x-1.9,.05,z-e*.4},pi/2,1);}}
    }
    // A shop's sign on a wire across the street: a board in a frame, the mark of the trade raised on both faces, a lamp under a hood on either side.
    void tradeSign(double x,double y,int trade){
        const double w=1.25,h=.72,m=y-1.95;b.box(x-.05,x+.05,m-h,m+h,-w,w,trade%2?int(Timber):int(Indigo));for(int e:{-1,1}){b.box(x-.08,x+.08,m-h-.05,m+h+.05,e*w-.05,e*w+.05,r.trim);b.box(x-.08,x+.08,m+e*h-.05,m+e*h+.05,-w,w,r.trim);b.rod({x,m+h,e*w*.8},{x,y-1.2,e*w*.55},.012,Dark);}
        const int own=trade%2?int(Wool):int(Saffron);const auto bar=[&](double z0,double y0,double z1,double y1,double t){for(int e:{-1,1})b.rod({x+e*.07,m+y0,z0},{x+e*.07,m+y1,z1},t,own);};const auto disc=[&](double z,double yy,double rz,double ry){for(int e:{-1,1})b.put(Oval,{x+e*.055,m+yy,z},{.05,ry,rz},own);};
        switch(trade%6){case 0:disc(0,.02,.62,.30);for(int i=-1;i<=1;++i)for(int e:{-1,1})b.rod({x+e*.11,m-.10,.30*i-.10},{x+e*.11,m+.20,.30*i+.10},.03,Bark);break;      // a loaf
        case 1:disc(0,-.10,.36,.34);bar(0,.24,0,.46,.07);bar(-.16,.46,.16,.46,.05);break;      // a bottle gourd
        case 2:bar(-.55,.30,.55,-.34,.05);bar(-.55,-.34,.55,.30,.05);disc(-.66,.38,.16,.13);disc(-.66,-.42,.16,.13);break;      // shears
        case 3:bar(-.70,0,.35,0,.06);bar(.35,-.24,.35,.24,.05);bar(.62,-.24,.62,.24,.05);bar(.35,.24,.62,.24,.05);bar(.35,-.24,.62,-.24,.05);bar(-.60,0,-.60,-.26,.05);bar(-.38,0,-.38,-.20,.05);break;      // a key
        case 4:disc(.05,0,.58,.26);bar(-.50,0,-.86,.26,.06);bar(-.50,0,-.86,-.26,.06);break;      // a fish
        default:bar(-.55,-.40,-.55,.30,.05);bar(.55,-.40,.55,.30,.05);bar(-.62,.34,.62,.34,.07);bar(-.55,-.12,.55,-.12,.04);}      // a bench
        for(int e:{-1,1}){b.rod({x,m+h+.10,0},{x+e*.55,m+h+.26,0},.02,r.frame);b.drum(x+e*.55,0,m+h+.16,m+h+.28,.17,.05,r.trim);b.put(Oval,{x+e*.55,m+h+.12,0},{.07,.08,.07},Lamp);}
    }
    // A street under glass, a few dozen people: two rows of shops, signs, lamps and washing across it.
    void street(){
        b.box(-140,140,-1.6,0,-12,12,r.wall);b.box(-140,140,0,.05,-12,12,Pave);for(int e:{-1,1})for(int i=0;i<2;++i){const int f=front(3,true,true);b.place(f,{e>0?-106.+106*i:-106.+106*i+104,.05,e*11.},e>0?0:pi,1,1,1,unsigned(d.next()));b.box(-107.+106*i,-1.+106*i,-1.6,0,e>0?11:-25,e>0?25:-11,r.wall);}
        const int neon[5]={Rose,Saffron,Indigo,Copper,White};for(int i=0;i<46;++i){const int e=d.odds(.5)?1:-1;const double x=d.of(-104,102),y=d.of(4,14),w=d.of(.5,1.1),h_=d.of(1.4,4.2);b.box(x-.12,x+.12,y-h_,y+h_,e>0?10.6-2*w:-10.6,e>0?10.6:-10.6+2*w,Dark);for(int g:{-1,1})for(int j=0;j<4;++j)b.box(x+(g>0?.12:-.18),x+(g>0?.18:-.12),y-h_*.8+j*h_*.42,y-h_*.8+j*h_*.42+h_*.22,(e>0?10.6-1.7*w:-10.6+.3*w),(e>0?10.6-.3*w:-10.6+1.7*w),neon[(i+j/2)%5]);b.rod({x,y+h_*.5,e*10.4},{x,y+h_*.5,e*11.6},.06,r.frame);}
        for(int i=0;i<9;++i){const double x=-96+24.*i,y=d.of(9,15);b.rod({x,y,-11},{x,y-d.of(.6,2),0},.03,Dark);b.rod({x,y-1.2,0},{x,y,11},.03,Dark);const double w=d.of(2,4);(void)w;if(i%3!=1)tradeSign(x,y,i-i/3);}
        for(int i=0;i<16;++i){const double x=d.of(-100,100),z=d.of(-7,7),q=d.of(0,6);const auto draw71_=stall[int(d.of(0,2.99))];const auto draw70_=unsigned(d.next());b.place(draw71_,{x,.05,z},q,1,1,1,draw70_);}
        {Dice g(8821ull);for(int i=0;i<44;++i){const double x=g.of(-112,112),z=g.of(-8.6,8.6),f=g.of(0,2*pi),a=g.of(0,1);if(a<.42)person({x,.05,z},(a<.21?pi/2:-pi/2)+.2*(f/pi-1),0);else if(a<.62)person({x,.05,z},f,1);else if(a<.86){person({x,.05,z},f,2);person({x+.95*std::sin(f),.05,z+.95*std::cos(f)},f+pi,3);}else person({x,.05,z},f,a<.93?5:7);}
            for(int i=0;i<14;++i){const double x=-130+20.*i;b.rod({x,17.5,0},{x,9.2,0},.03,Dark);b.put(Oval,{x,8.9,0},{.42,.5,.42},Lamp);b.box(x-1.5,x+1.5,8.28,8.34,-.16,.16,Dark);Solid& t=b.put(Cylinder,{x,8.2,0},{.05,1.3,.05},Lamp);t.v={1,0,0};t.u={0,1,0};t.w=t.u.cross(t.v);}for(int i=0;i<7;++i){const double x=-120+40.*i;const int cl[4]={Cloth,Indigo,Saffron,Wool};b.rod({x,7.2,-10.8},{x+5,7.2,10.8},.02,Dark);for(int k=0;k<9;++k)if(g.odds(.75)){const double u=(k+.5)/9;b.box(x+5*u-.45,x+5*u+.45,5.8+g.of(0,.5),7.18,-10.8+21.6*u-.02,-10.8+21.6*u+.02,cl[int(g.of(0,3.99))]);}}      // washing across the street
            for(double x:{-75.,-22.,40.,88.}){b.box(x-5,x+5,.05,.6,-2,2,Timber);b.bed(x-4.8,x+4.8,.57,-1.8,1.8,.8,6,.7,.9);}}
        streetLife_();b.box(-3,-1,.75,.82,3,4.2,Timber);for(double x:{-2.9,-1.1})for(double z:{3.1,4.1})b.rod({x,.05,z},{x,.76,z},.04,Timber);for(int i=0;i<4;++i)b.drum(-2.7+.45*i,3.3+.6*(i%2),.82,.85,.12,.12,White);      // a table still laid
        streetShell();landing();b.box(-168,-140,-1.4,-.1,-9,9,Hull);b.box(-168,-167,-.1,-.02,-9,9,Saffron);for(double z:{-9.,8.2})b.box(-168,-140,-.1,-.02,z,z+.8,Saffron);for(int e:{-1,1})b.rod({-151.5,-.1,e*8.},{-151.5,1.4,e*8.},.12,r.frame);for(int i=0;i<20;++i){const double a=-8+.27*i,c=a+.27;b.rod({-151.5,std::max(.02,1.3-.42*(a+8)),a},{-151.5+.12*(i%2),std::max(.02,1.3-.42*(c+8)),c},.05,Rust);}
    }
    // What let people walk here without suits: a clear shell on hoops, closed by a wall and a lock at either end. Panes: form village-street-shell.
    void streetShell(){
        const double X=140,A=25.6,B_=22,Y0=-1.2;const auto at=[&](double x,double q){return P{x,Y0+B_*std::sin(q),A*std::cos(q)};};
        for(int i=0;i<=28;++i){const double x=-X+10*i;const bool big=i%7==0;for(int j=0;j<28;++j)b.rod(at(x,pi*j/28),at(x,pi*(j+1)/28),big?.38:.17,big?r.trim:r.frame);}
        for(int j=0;j<=14;++j)for(int i=0;i<28;++i)b.rod(at(-X+10*i,pi*j/14),at(-X+10*(i+1),pi*j/14),j%7==0?.26:.10,r.frame);for(int e:{-1,1})b.box(-X,X,-1.8,.1,e>0?A-.5:-A-.5,e>0?A+.5:-A+.5,Hull);
        for(int i=0;i<0;++i){const double q=pi*(int(d.of(0,13.99))+.5)/14,x=-X+10*int(d.of(0,27.99))+5;const P n=P{0,std::sin(q)/B_,std::cos(q)/A}.unit();if(d.odds(.6))slab(at(x,q)-n*.05,{4.9,2.6,.05},{1,0,0},n.cross(P{1,0,0}),d.odds(.7)?int(Plate):int(Rust));else for(int g=0;g<4;++g){const auto draw74_=at(x+d.of(-4,4),q)+n*d.of(-.5,.1);const P draw73_{d.of(.3,1.1),d.of(.2,.7),.03};const auto draw72_=(P{1,0,0}+n*d.of(-.5,.5)).unit();slab(draw74_,draw73_,draw72_,n.cross(P{1,0,0}),Pane);}}      // patched panes, and splinters left in the frames
        for(int e:{-1,1}){const double x=e*(X+.4);for(int j=0;j<26;++j){const double z=-A+(j+.5)*2*A/26,h_=B_*std::sqrt(std::max(0.,1-z*z/(A*A)));const double low=std::abs(z)<3.2?4.6:Y0;if(Y0+h_>low)b.box(x-.3,x+.3,low,Y0+h_,z-A/26+.02,z+A/26-.02,(j*7)%11==0?int(Hull):int(Plate));}for(double y:{4.6,10.,15.5}){const double w=A*std::sqrt(std::max(0.,1-(y-Y0)*(y-Y0)/(B_*B_)));b.box(x-.55,x+.55,y-.25,y+.25,-w,w,r.trim);}
            // the lock: a chamber 9 m long before the wall, its outer door open on the hinges, a wheel on it
            const double a=e>0?X+.7:-X-9.7,c=e>0?X+9.7:-X-.7;for(int g:{-1,1})b.box(a,c,-.1,4.6,g>0?2.9:-3.3,g>0?3.3:-2.9,Hull);b.box(a,c,4.6,5.,-3.3,3.3,Hull);b.box(a,c,-.5,.05,-3.3,3.3,Plate);const double m=e>0?c:a;for(int g:{-1,1})b.box(m-.25,m+.25,-.1,4.9,g>0?2.7:-3.6,g>0?3.6:-2.7,Saffron);b.box(m-.25,m+.25,4.5,5.2,-3.6,3.6,Saffron);
            slab({m+e*2.6,2.2,3.5},{2.6,2.2,.14},{1,0,0},{0,1,0},Hull);b.rod({m+e*2.6,2.2,3.3},{m+e*2.6,2.2,3.05},.10,Bronze);for(int g=0;g<8;++g){const double q=pi*g/4,p=q+pi/4;b.rod({m+e*2.6+.7*std::cos(q),2.2+.7*std::sin(q),3.05},{m+e*2.6+.7*std::cos(p),2.2+.7*std::sin(p),3.05},.05,Bronze);if(g%2)b.rod({m+e*2.6,2.2,3.05},{m+e*2.6+.7*std::cos(q),2.2+.7*std::sin(q),3.05},.035,Bronze);}}
    }
    // The landing outside the lock: a goods track into the street, what was never fetched, and today's visitors. A supply boat with two people in suits has just come in.
    void landing(){
        b.box(-196,-168,-1.4,-.1,-9,9,Hull);for(double z:{-1.0,1.0})b.box(-196,-101,-.1,.10,z-.07,z+.07,Bronze);for(double x=-195.5;x<-150;x+=1.1)b.box(x,x+.35,-.1,.02,-1.5,1.5,Timber);for(int e:{-1,1})b.rod({-196,.9,e*8.8},{-150,.9,e*8.8},.05,r.frame);for(double x=-196;x<-149;x+=5.75)for(int e:{-1,1})b.rod({x,-.1,e*8.8},{x,.9,e*8.8},.05,r.frame);
        // The deck: plates 3.8 x 2.9 m laid with open joints, a few replaced; rings to tie cargo to, a painted edge worn off where boats rub, tread bars beside the track.
        for(int i=0;i<12;++i)for(int j=0;j<6;++j){const double x=-196+3.833*i,z=-9+3.*j;const auto draw76_=-.082-(d.odds(.12)?.012:0);const auto draw75_=d.odds(.80)?int(Hull):d.odds(.6)?int(Plate):d.odds(.5)?int(Sage):int(Rust);b.box(x+.03,x+3.80,-.1,draw76_,z+.03,z+2.97,draw75_);if(d.odds(.45))b.rod({x+.5,-.09,z+.45},{x+.5,-.055,z+.45},.11,Dark);}
        for(int e:{-1,1})for(double x=-196;x<-150.5;x+=1.5)if(d.odds(e>0&&x<-178?.45:.85))b.box(x,x+.75,-.082,-.076,e*8.35-.16,e*8.35+.16,Ochre);
        for(double x=-195;x<-151;x+=.6)for(int e:{-1,1})b.box(x,x+.07,-.082,-.062,e*2.35-.38,e*2.35+.38,Bronze);
        b.box(-172.4,-168.6,.45,.62,-1.3,1.3,Timber);for(double x:{-171.6,-169.4})for(int e:{-1,1})b.rod({x,.40,e*.9},{x,.40,e*1.1},.32,Dark);b.box(-172.2,-170.7,.62,1.7,-1.1,.2,Ochre);b.box(-170.5,-169.,.62,1.35,-.9,1.1,Timber);b.rod({-170.6,.62,.75},{-170.6,1.75,.75},.38,Plate);for(double x:{-171.8,-169.6})b.box(x-.03,x+.03,.6,1.76,-1.28,1.28,Dark);      // a wagon, still strapped
        for(int i=0;i<13;++i){const double x=-160+d.of(0,14),z=(d.odds(.5)?1:-1)*d.of(4.4,7.6),s=d.of(.45,.95);b.box(x-s,x+s,-.1,-.1+1.5*s,z-s*.8,z+s*.8,d.odds(.5)?int(Timber):d.odds(.5)?int(Ochre):int(Hull));b.box(x-s*.9,x-s*.8,-.1,-.06+1.5*s,z-s*.82,z+s*.82,Dark);b.box(x+s*.8,x+s*.9,-.1,-.06+1.5*s,z-s*.82,z+s*.82,Dark);}
        b.rod({-166,-.1,7.6},{-166,6.4,7.6},.09,r.frame);b.rod({-166,6.4,7.6},{-166,6.4,6.2},.06,r.frame);b.put(Oval,{-166,6.2,6.2},{.26,.2,.26},White);      // the old lamp, dead
        b.shuttle({-188,4.2,15.5},pi/2);b.rod({-188,.3,9},{-188,3.2,12.6},.05,Saffron);b.rod({-183.5,3.4,11.8},{-183.5,3.4,10.9},.05,r.frame);
        const int man=suited();stand(man,{-176.2,-.1,2.9},{0,1,0},{-.3,0,-1},1);stand(man,{-155.8,-.1,-1.9},{0,1,0},{1,0,.35},2);for(const P& q:{P{-176.2,1.1,2.9},P{-155.8,1.1,-1.9}})b.tube(q,{(q.x-188)/2,2.4,(q.z+11)/2},{-187,3.6,12.4},.015,Saffron);      // both on a line to their boat
        visitor_.clear();for(const P& q:{P{-176.9,1.0,2.5},P{-155.2,1.0,-1.4},P{-183.5,3.4,10.7}})visitor_.push_back(q);
    }
    std::vector<P> visitor_;      // hand lamps and the boat's lamp: put in after the street's own lamps have been taken out
    void lastSign(){for(const P& q:visitor_)b.put(Oval,q,{.13,.13,.13},Lamp);b.box(60,60.3,8,12.6,-10.9,-8.6,Dark);for(int i=0;i<4;++i)b.box(60.3,60.36,8.4+1.05*i,9.1+1.05*i,-10.5,-9.,i==2?int(Saffron):int(Lamp));}
    // Cells: a stair that ends in rock, a crack closed with steps of metal, one lamp for everybody.
    void cells(const std::vector<RockAt>& all){
        for(int g=0;g<2;++g){const size_t o=size_t(g);P n=(all[1].c-all[0].c).unit();if(g)n=n*-1.;P s=n.cross(P{0,1,0}).unit();for(int i=0;i<(g?26:70);++i){const double a=.75+i*.0042;const P u=(n*std::cos(a)+s*std::sin(a)).unit(),w=(s*std::cos(a)-n*std::sin(a)).unit();const P c=all[o].c+u*(surface(o,u)+.05);slab(c,{.16,.9,.22},w,u.cross(w),g?int(Bronze):int(Granite));}}
        const P n=(all[1].c-all[0].c).unit(),s=n.cross(P{0,1,0}).unit(),u=(n*std::cos(.72)+s*std::sin(.72)).unit(),c=all[0].c+u*(surface(0,u)+1.9);b.rod(c-u*2.,c,.05,Bronze);b.put(Oval,c,{.14,.14,.14},Lamp);
    }
    void domes(const std::vector<RockAt>& all){                                   // round roofs, all turned one way: towards the planet (-y)
        for(size_t i=0;i<all.size();++i){const P n{0,-1,0};const double R=all[i].s*.30;const P c=all[i].c+n*(surface(i,n)-2);b.rod(c,c+n*5.,R,r.wall);b.rod(c+n*5.,c+n*5.8,R+.7,Bronze);Solid& q=b.put(Oval,c+n*5.6,{R,R*.86,R},i?int(White):int(Copper));q.v={0,1,0};for(int j=0;j<12;++j){const double a=2*pi*j/12;b.rod(c+n*5.8+around_(a,R,0),c+n*(5.6+R*.6)+around_(a,R*.73,0),.12,Bronze);}b.rod(c+n*(5.6+R*.6),c+n*(5.6+R*1.5),R*.13,Dark);if(i%4==1){const P e=c+P{R+30,-24,0};b.rod(c,e,.25,r.frame);b.rod(e-P{2,0,0},e+P{2,0,0},1.1,Hull);}}
        size_t o=0;for(size_t i=0;i<all.size();++i)if(all[i].c.y-all[i].s<all[o].c.y-all[o].s)o=i;const double R=all[o].s*.30;const P n{0,-1,0},c=all[o].c+n*(surface(o,n)+4);      // the gallery for the falling lights: a ring of glass and seats below the lowest dome, looking down at Aurelia
        const double G=R*1.9+7;b.ring(c.x,c.z,c.y-.4,c.y,G+2.6,G+2.6,5.2,Timber);b.ring(c.x,c.z,c.y+3.2,c.y+3.5,G+2.8,G+2.8,5.6,r.wall);for(int i=0;i<40;++i){const double a=2*pi*i/40;const P u=around_(a,1,0),s{u.z,0,-u.x};for(double g:{-2.5,2.5})b.rod(c+u*(G+g),c+u*(G+g)+P{0,3.3,0},.07,Bronze);b.rod(c+u*(G+2.5)+P{0,-.1,0},c+u*(G+4.6)+P{0,-2.,0},.07,Bronze);slab(c+u*(G+.3)+P{0,.55,0},{.75,.05,.35},s,{0,1,0},i%3?int(Indigo):int(Saffron));slab(c+u*(G-.1)+P{0,.95,0},{.75,.4,.05},s,P{0,1,0}-u*.3,Timber);if(i%8==0){b.put(Oval,c+u*(G-1.8)+P{0,2.9,0},{.09,.09,.09},Lamp);b.rod(c+u*(G-2),c+u*(R*.9)+P{0,3.4,0},.45,r.trim);}}
        b.ring(c.x,c.z,c.y-2.1,c.y-1.95,G+4.7,G+4.7,.18,Bronze);
    }
    void pilots(const std::vector<RockAt>& all){                                  // shields of many ships' plates towards +x, a mast with a bell lamp, boats on short lines
        double far=0;for(const RockAt& q:all)far=std::max(far,q.c.x+q.s*1.1);const int patch[5]={Rust,Hull,Plate,Ochre,White};
        for(int g=0;g<5;++g){const double y=-120+60.*g,z=(g%2?46:-46);for(int i=0;i<6;++i)for(int j=0;j<6;++j)if(!d.odds(.05)){const auto draw78_=far+22+.5*d.of(0,1);const auto draw77_=patch[int(d.of(0,4.99))];b.box(draw78_,far+24,y-27+9*i,y-18.2+9*i,z-27+9*j,z-18.2+9*j,draw77_);}size_t o=0;double best=1e30;for(size_t i=0;i<all.size();++i){const double q=(all[i].c-P{far,y,z}).size();if(q<best){best=q;o=i;}}const P n=(P{far+22,y,z}-all[o].c).unit();for(int e:{-1,1})for(int f:{-1,1})b.rod(all[o].c+n*(surface(o,n)-2),{far+22.4,y+e*18.,z+f*18.},.5,r.frame);}
        const P n{0,1,0};for(int m=0;m<2;++m){const size_t o=size_t(m);const P a=all[o].c+n*(surface(o,n)-2);const double h_=m?150:110;for(int e=0;e<3;++e){const P f=around_(2*pi*e/3,4,0);b.rod(a+f,a+n*h_+f*.2,.3,m?int(Plate):r.trim);for(int i=0;i<14;++i)b.rod(a+n*(h_*i/14.)+f*(1-.8*i/14.),a+n*(h_*(i+1)/14.)+around_(2*pi*(e+1)/3,4,0)*(1-.8*(i+1)/14.),.12,r.frame);}if(!m){b.rod(a+n*(h_-1),a+n*(h_+3),2.2,Bronze);b.put(Oval,a+n*(h_+4.4),{1.5,1.5,1.5},Lamp);}}
        for(int i=0;i<9;++i){const size_t o=size_t(d.of(0,double(all.size())-.01));const P u=(P{1,d.of(-.8,.8),d.of(-.8,.8)}).unit(),c=all[o].c+u*(surface(o,u)+16);b.shuttle(c,d.of(0,6));b.rod(all[o].c+u*(surface(o,u)-.5),c,.06,Saffron);}
        // The first boat, nose crushed, hung between the two rocks everybody passes; under it the board with the stones' names and the pilots who turned them.
        const P n1=(all[1].c-all[0].c).unit(),s1=n1.cross(P{0,1,0}).unit(),up=s1.cross(n1).unit(),a=all[0].c+n1*surface(0,n1),c=all[1].c-n1*surface(1,n1*-1.),m=(a+c)*.5+up*9.;b.rod(m-n1*4.6,m+n1*3.4,1.55,Ochre);b.rod(m-n1*5.6,m-n1*4.6,1.1,Dark);b.rod(m+n1*3.2,m+n1*4.,1.35,White);
        for(int g=0;g<9;++g){const double q=2*pi*g/9;const P u=s1*std::cos(q)+up*std::sin(q);slab(m+n1*(4.1+.5*(g%3))+u*(.55+.35*(g%2)),{.62,.07,.8},n1+u*(g%2?.9:-.7),u+n1*.4,g%3?int(Ochre):int(Hull));}for(int g:{-1,1}){b.rod(m-n1*2.+s1*(g*1.4),m-n1*3.+s1*(g*3.2),.16,Hull);b.rod(m+up*1.4+n1*(g*3.),(g>0?c:a)+up*12.-n1*(g*1.),.05,Dark);b.rod(m+up*1.4-n1*(g*3.),(g>0?a:c)+up*15.+n1*(g*1.),.05,Dark);b.put(Oval,m+n1*2.+s1*(g*1.35)+up*.5,{.3,.3,.3},Pane);}
        const P w=a+n1*2.2-up*4.;slab(w,{5.2,3.1,.12},s1,up,Timber);for(int g:{-1,1}){b.rod(w+s1*(g*4.6)-up*3.,w+s1*(g*4.6)-n1*5.,.14,Bronze);b.rod(w+s1*(g*4.6)+up*3.,w+s1*(g*4.6)-n1*5.,.14,Bronze);b.put(Oval,w+n1*1.1+s1*(g*3.)+up*3.6,{.16,.16,.16},Lamp);b.rod(w+s1*(g*3.)+up*3.,w+n1*1.1+s1*(g*3.)+up*3.6,.04,Bronze);}
        for(int x=0;x<4;++x)for(int y=0;y<17;++y){const P o=w+n1*.14+s1*(-3.8+2.5*x)+up*(2.7-.33*y);if(d.odds(.05))continue;slab(o-s1*.35,{.62,.11,.02},s1,up,y%5==4?int(Copper):int(Bronze));slab(o+s1*.75,{d.of(.25,.42),.08,.015},s1,up,White);}
    }
    std::vector<RockAt> rocks_;
    // Shapes are made once per number and cut, for all places and for the form that draws them.
    static const RockShape& rockShape(int key){static std::map<int,std::unique_ptr<RockShape>> made;static std::mutex one;std::lock_guard<std::mutex> hold(one);auto& q=made[key];if(!q)q=std::make_unique<RockShape>(unsigned(key%1000),key>=1000?(key/1000)*.01:0.,key/1000==99);return *q;}      // key: number + 1000 x height of the cut in hundredths
    double surface(size_t i,P n)const{const RockAt& q=rocks_[i];return q.s*rockShape(q.shape).radius({n.dot(q.u),n.dot(q.v),n.dot(q.w)},.004);}
    void rockAt(P c,double s,int shape,P up,P out){const P v=up.unit(),w=(out-v*out.dot(v)).unit();rocks_.push_back({c,s,shape,v.cross(w),v,w});}
    int homes_=0,links_=0;std::vector<std::pair<P,P>> seen_;      // doors: place and outward direction, for cameras and lamps
    // A common room between two rocks: a pressed drum with windows all round and a tube to either rock.
    void common(P a,P c,P m,double,int v){const P e=(c-a).unit();P up=(m-(a+c)*.5).unit();const int ring_=round(9+v);const auto put_=[&](int part,P at){stand(part,at,up,e,unsigned(d.next()));};for(int s=0;s<3;++s)put_(ring_,m+up*(4.*s-6));const auto cap=[&](double y0,double y1,double R){b.rod(m+up*y0,m+up*y1,R,r.trim);};cap(-7.6,-5.9,9.6+v);cap(5.9,7.6,9.6+v);for(const P& q:{a,c}){b.rod(m,q,2.1,r.wall);const P g=(q-m).unit();for(int i=4;i<7;++i)b.rod(m+g*(i*3.2),m+g*(i*3.2+.5),2.35,r.frame);}}
};
inline Record driftRecord(const std::string& n){
    Record q;q.wall=Ashlar;if(n=="wheel-old"||n=="yard-old"||n=="village-old"){q.wall=Plate;q.trim=Rust;q.wear=1;}if(n=="wheel-pale"||n=="yard-pale"||n=="village-pale"){q.wall=Pale;q.trim=Copper;q.frame=Bronze;q.wear=2;}return q;
}
}
namespace civ {
inline constexpr double WheelPhase=2*M_PI*.07;      // same number in void745.py
// `piece` lines: the cities of sky-city.hpp and these three. One entrance, so that pieces.hpp stays one line.
inline std::vector<Copy> hungPieces(HouseKit& kit,const std::string& name,P at,double spin,double size,unsigned seed,sky::Drift** keep=nullptr){
    const bool wheel=!name.compare(0,5,"wheel"),yard=!name.compare(0,4,"yard"),village=!name.compare(0,7,"village");if(!wheel&&!yard&&!village)return skyPieces(kit,name,at,spin,size,seed);
    static thread_local std::unique_ptr<sky::Drift> m;m=std::make_unique<sky::Drift>(kit,sky::driftRecord(name),seed);const int whole=wheel?m->wheel():yard?m->yard():m->village(name=="village-large"?26:name=="village-old"?13:name=="village-pale"?23:19,name=="village-ice"?1:name=="village-domes"?2:name=="village-ropes"?3:name=="village-cells"?4:name=="village-street"?5:name=="village-pilots"?6:0);if(keep)*keep=m.get();
    Build b;b.place(whole,at,spin,size,size,size,seed);
    // The wheel stands on edge: its axis lies level along the place's z (turned by spin), and the rim point WheelPhase is at the bottom, so that down is down there for a camera too.
    if(wheel){Copy& o=b.copies.back();const P x=o.u,y=o.v,z=o.w;const double c=std::cos(WheelPhase),s=std::sin(WheelPhase);o.u=x*c-y*s;o.v=z;o.w=x*-s-y*c;}
    return std::move(b.copies);
}
}
