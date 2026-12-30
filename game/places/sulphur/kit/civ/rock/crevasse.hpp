#pragma once
// CREVASSE CITY. Frame: x from ice wall to ice wall, y above the bottom of the cleft, z along it. The record is the measured cleft.
// Nothing stands on the ice and no deck touches it: heavy cables run from anchors deep in one wall to anchors deep in the other, and
// the town hangs from them, deck below deck. Ice moves, so every joint has slack and every wall is kept at a distance.
#include "ground.hpp"
#include "tell.hpp"
namespace civ::rock {
struct Crevasse {
    HouseKit& kit;Record g;unsigned seed;Dice d;Build b;int houses=0,bodies=0;double least=1e9;       // least: smallest distance of a deck from the ice
    static constexpr double clear=35;                                 // metres that stay free between a deck and the ice
    struct Body {double x,z,top,low,hx,hz;std::vector<double> deck;};
    std::vector<Body> all;
    double wall(int e,double y,double z)const{const double most=(g.nx-1)*.5*g.step;for(double x=0;x<most;x+=2)if(g.at(e*x,z)>=y)return e*x;return e*2*most;}
    double rim(double z)const{double q[2];for(int e:{-1,1}){double h=0;const double most=(g.nx-1)*.5*g.step;for(double x=0;x<most;x+=20)h=std::max(h,g.at(e*x,z));q[e>0]=h;}return std::min(q[0],q[1]);}
    // A deck as it was laid, for what connects them; gaps: where the rail is open, a point and half the width.
    struct Laid {double cx,cz,hx,hz,y;std::vector<std::array<double,3>> gap;bool used=false;};std::vector<Laid> laid;std::vector<std::vector<Laid>> built;      // built: the decks of every quarter, for the bridges and the rails that come last
    // What a deck is for. Until 24 Dec 2026 every deck was a ring of houses and the quarters looked like stacks of the same slab.
    enum Use {Homes,Hall,Garden,Market,Works};int lastUse=Homes,uses_[5]={};
    Use choose(bool small){const double u=d.of(0,1);int k=small?(u<.55?Homes:u<.75?Garden:u<.9?Hall:Works):(u<.36?Homes:u<.56?Hall:u<.73?Garden:u<.87?Market:Works);if(k==lastUse&&k!=Homes)k=Homes;lastUse=k;return Use(k);}
    double height(Use k){return k==Hall?d.of(16,23):k==Garden?d.of(13,18):k==Works?d.of(12,17):k==Market?d.of(10,14):d.of(8.5,16);}
    // A door in the edge of a deck: where a bridge or a pod is reached. Houses keep away from it.
    struct Door {P at,out;double wide;};
    static bool telling(){static const bool on=std::getenv("PERI_ROCK_LIST")!=nullptr;return on;}
    static void folk(P q,double yaw){if(telling())std::fprintf(stderr,"LIST folk %.3f %.3f %.3f %.4f\n",q.x,q.y,q.z,yaw);}
    void path(const char* kind,int k,std::initializer_list<P> all_)const{if(telling())for(const P& q:all_)std::fprintf(stderr,"LIST path %s-%d-%d %.3f %.3f %.3f\n",kind,int(all.size()),k,q.x,q.y,q.z);}
    static double turnTo(P out){return std::atan2(-out.x,-out.z);}
    Crevasse(HouseKit& k,Record r,unsigned s):kit(k),g(std::move(r)),seed(s),d(s*4099ull+5){
        const double length=std::min(900.,(g.nz-1)*g.step-200);double z=-length/2;bool deep=d.odds(.5);
        while(z<length/2-60){
            const double hz=d.of(36,62),mid=z+hz,R=rim(mid);const double top=R*(deep?d.of(.40,.52):d.of(.60,.76));if(d.odds(.55))deep=!deep;z+=2*hz+d.of(16,34);
            const double L=wall(-1,top*.8,mid),Q=wall(1,top*.8,mid);if(Q-L<2*clear+50||Q-L>1500)continue;
            const double x=(L+Q)/2+d.of(-.12,.12)*(Q-L),room=std::min(Q-x,x-L)-clear;const double hx=std::min({d.of(38,70),room,hz*1.5});if(hx<20)continue;
            double under=-1e9;for(int i=-2;i<=2;++i)for(int j=-2;j<=2;++j)under=std::max(under,g.at(x+i*hx/2,mid+j*hz/2));      // the ice below: the cleft climbs at its ends
            const double low=std::max(top-d.of(60,130),under+clear+30);if(top-low<22)continue;
            Body q{x,mid,top,low,hx,hz,{}};hang(q);least=std::min(least,q.deck.back()-under);all.push_back(q);
        }
        for(size_t i=0;i+1<all.size();++i)link(all[i],all[i+1]);for(size_t i=0;i+1<all.size();++i)cross(built[i],built[i+1]);for(size_t i=0;i+2<all.size();++i)cross(built[i],built[i+2]);for(const auto& v:built)for(const Laid& f:v)rail(f);
        bodies=int(all.size());
    }
    std::vector<Copy> copies(){
        std::vector<Copy> r=packed(kit,b);
        for(const Body& q:all)std::fprintf(stderr,"rock: quarter at %.0f %.0f %.0f, half %.0f by %.0f, lowest deck %.0f\n",q.x,q.top,q.z,q.hx,q.hz,q.deck.back());
        std::fprintf(stderr,"rock: crevasse city %u, rim %.0f m, %d hanging bodies, %d houses, nearest deck %.0f m from the ice, %zu pieces; decks: %d homes, %d halls, %d gardens, %d markets, %d works; %d bridges, %d pods\n",seed,rim(0),bodies,houses,least,r.size(),uses_[0],uses_[1],uses_[2],uses_[3],uses_[4],bridges,pods);return r;
    }
    // A cable from wall to wall. Ice creeps under a point load, so before each wall the cable opens into a bridle of four ropes; each ends 16 m
    // inside the ice, with a plate on the wall and a loop of cold brine that keeps the ice hard round it.
    void cable(P low,double y,double z,double r){
        for(int e:{-1,1}){
            const double x=wall(e,y,z);const P from{low.x+e*9.,low.y,z},to{x,y,z};const P knot=to+(from-to).unit()*std::min(34.,(from-to).size()*.3);b.rod(from,knot,r,Dark);
            Solid& k=b.put(Oval,knot,{1.5,1.5,1.5},Rust);(void)k;
            for(int u:{-1,1})for(int v:{-1,1}){const double Y=y+u*8.,Z=z+v*5.,X=wall(e,Y,Z);const P on{X,Y,Z},dir=(on-knot).unit();b.rod(knot,on+dir*16.,r*.55,Dark);
                Solid& s=b.put(Cylinder,on-dir*.2,{1.7,1.1,1.7},Rust);s.v=dir;s.u=(std::abs(dir.y)<.9?P{0,1,0}:P{1,0,0}).cross(dir).unit();s.w=s.u.cross(s.v);const P sv=s.v,su=s.u,sw=s.w;      // copies: the next put may move the list, and s with it (that crashed on 24 Dec 2026)
                Solid& o=b.put(Cylinder,on-dir*1.4,{.75,1.0,.75},Dark);o.v=sv;o.u=su;o.w=sw;}
            for(int v:{-1,1}){const double Z=z+v*5.,a=wall(e,y+8,Z),c=wall(e,y-8,Z);b.pipe({{c+e*5,y-9.6,Z},{c-e*2.2,y-9.6,Z},{a-e*2.2,y+9.6,Z},{a+e*5,y+9.6,Z}},.22,Copper,1.2);}
        }
        b.rod({low.x-9.3,low.y,z},{low.x+9.3,low.y,z},r*1.25,Dark);
    }
    // One hanging quarter. Five forms: 0 bell, wide below; 1 spindle; 2 stair, every deck a step further along the cleft; 3 cluster of three
    // slim stacks round one mast; 4 cone, narrow below, the oldest.
    int last=-1;
    void hang(Body& q){
        int kind=int(d.of(0,4.6));if(kind==last)kind=(kind+1+int(d.of(0,2.99)))%5;last=kind;
        laid.clear();const double head=q.top+d.of(26,38);const int lines=std::max(3,int(q.hz/14));
        const auto one=[&](double t){return kind==0?.52+.48*std::pow(t,.7):kind==1?.42+.58*std::sin(M_PI*(.12+.80*t)):kind==2?.66:1-.5*t;};
        const auto step=[&](double t){return kind==2?(t-.5)*.60*q.hz:0.;};
        for(int i=0;i<lines;++i){const double s=2.*i/(lines-1)-1,z=q.z+q.hz*.8*s;cable({q.x,head,0},head+d.of(45,75),z,.95);const double k=one(0);for(int e:{-1,1})b.rod({q.x+e*9.,head,z},{q.x+e*q.hx*k*.62,q.top+.5,q.z+step(0)+q.hz*k*.72*s},.34,Dark);}
        if(kind==3){
            for(int c=0;c<3;++c){const double a=c*2.0944+d.of(-.2,.2),R=.50,px=q.x+q.hx*R*std::cos(a),pz=q.z+q.hz*R*std::sin(a),f=d.of(.40,.47);const double end=q.low+(q.top-q.low)*d.of(0,.35);double y=q.top-d.of(0,7);int i=0;
                for(int j=0;j<6;++j){const double b_=j*M_PI/3;b.rod({px+q.hx*f*.8*std::cos(b_),end+2,pz+q.hz*f*.8*std::sin(b_)},{px+q.hx*f*.8*std::cos(b_),q.top+1,pz+q.hz*f*.8*std::sin(b_)},.22,Dark);}
                while(y>end){const Use what=choose(true);const double next=height(what)*.86,s=d.of(.72,1.12);floor(q,px+d.of(-.06,.06)*q.hx,pz+d.of(-.06,.06)*q.hz,q.hx*f*s,q.hz*f*s,y,next,i,what);const P to{q.x+(px-q.x)*.42,y-.3,q.z+(pz-q.z)*.42};b.rod({q.x,y-.3,q.z},to,.9,Plate);y-=next;++i;}
                b.rod({px,q.top+1,pz},{q.x,q.top+16,q.z},.34,Dark);}
            std::sort(q.deck.begin(),q.deck.end(),[](double a,double c){return a>c;});
        }else{
            double y=q.top;int i=0;while(y>q.low){
                const double t=(q.top-y)/(q.top-q.low),k=one(t)*d.of(.74,1.05),hx=q.hx*k*d.of(.88,1.1),hz=q.hz*k*d.of(.88,1.),cx=q.x+d.of(-.12,.12)*q.hx,cz=q.z+step(t)+d.of(-.06,.06)*q.hz;const Use what=choose(false);const double next=height(what);floor(q,cx,cz,hx,hz,y,next,i,what);
                if(y-next>q.low){const double u=(q.top-y+next)/(q.top-q.low),kk=std::min(k,one(u)*.72);for(int j=0;j<14;++j){const double a=2*M_PI*j/14+.2;b.rod({cx+q.hx*kk*.84*std::cos(a),y-1,cz+q.hz*kk*.84*std::sin(a)},{q.x+q.hx*kk*.84*std::cos(a),y-next,q.z+step(u)+q.hz*kk*.84*std::sin(a)},.2,Dark);}}
                y-=next;++i;}
        }
        join(kind!=3);
        const double low=q.deck.back()-8;b.drum(q.x,q.z,low,q.top+6,4.2,4.2,Plate);for(double h=low+3;h<q.top+5;h+=4)b.drum(q.x,q.z,h,h+.35,4.45,4.45,Rust);
        b.dome(q.x,q.z,q.top+6,q.top+9,4.6,3,.3,Copper);b.put(Oval,{q.x,low,q.z},{4.2,5,4.2},Plate);
        for(int j=0;j<3;++j){const double a=j*2.1;b.rod({q.x+2*std::cos(a),low,q.z+2*std::sin(a)},{q.x+2*std::cos(a),low-d.of(12,30),q.z+2*std::sin(a)},.16,Dark);}
        Houses2::hood(b,{q.x,low-6,q.z},.3);built.push_back(laid);
    }
    void floor(Body& q,double cx,double cz,double hx,double hz,double y,double next,int i,Use what){
        ++uses_[what];
        q.deck.push_back(y);for(int e:{-1,1})least=std::min(least,std::abs(wall(e,y,cz)-cx)-hx);
        slab(cx,cz,hx,hz,y,.9);slab(cx,cz,hx*.9,hz*.9,y-.85,1.1);laid.push_back({cx,cz,hx,hz,y,{}});{const double c=.42*std::min(hx,hz);b.at={cx,y,cz};stand(b,-hx+c,hx-c,-hz,hz,0,0);stand(b,-hx,-hx+c,-hz+c,hz-c,0,0);stand(b,hx-c,hx,-hz+c,hz-c,0,0);b.at={};}
        std::vector<Door> door{{{0,0,-hz},{0,0,-1},2.6},{{0,0,hz},{0,0,1},2.6}};if(std::min(hx,hz)>13)for(int e:{-1,1})for(int o:{-1,1})if(d.odds(what==Homes?.16:.24))pod(cx,cz,hx,hz,y,e,o,next,door);
        if(what!=Hall||std::min(hx,hz)<16)square(cx,cz,hx,hz,y,next,i);if(what==Hall)hall(cx,cz,hx,hz,y,next);if(what==Garden)garden(cx,cz,hx,hz,y);if(what==Works)works(cx,cz,hx,hz,y,next);if(what==Market)square(cx,cz,hx*1.02,hz*1.02,y,next,i+40);
        around(cx,cz,hx,hz,y,next-2.6,i,what,door);
    }
    void slab(double x,double z,double hx,double hz,double y,double thick){const double M=std::max(hx,hz);(void)M;b.loft(y-thick,y,{x,z,hx-.2,hz-.2,.42*std::min(hx,hz)},{x,z,hx,hz,.42*std::min(hx,hz)},y>0?Plate:Dark);}
    // The edge of a deck: a rectangle with cut corners; points and outward directions.
    template<class F> static void edge(double hx,double hz,F f){
        const double c=.42*std::min(hx,hz);const P p[8]={{hx-c,0,-hz},{hx,0,-hz+c},{hx,0,hz-c},{hx-c,0,hz},{-hx+c,0,hz},{-hx,0,hz-c},{-hx,0,-hz+c},{-hx+c,0,-hz}};
        for(int i=0;i<8;++i){const P a=p[i],e=p[(i+1)%8],t=e-a;P out=P{t.z,0,-t.x}.unit();const P m=(a+e)*.5;if(out.dot(m)<0)out=out*-1.;f(a,e,out);}
    }
    void rail(const Laid& f){
        const double x=f.cx,z=f.cz,y=f.y;edge(f.hx-.3,f.hz-.3,[&](P a,P e,P){const P o{x,y,z},t=(e-a).unit();const double l=(e-a).size();
            const auto open=[&](double s_){const P q=o+a+t*s_;for(const auto& g_:f.gap)if(std::hypot(q.x-g_[0],q.z-g_[1])<g_[2])return true;return false;};
            const int n=std::max(1,int(l/.8));for(int i=0;i<n;++i){const double s0=l*i/n,s1=l*(i+1)/n;if(open((s0+s1)/2))continue;for(double h:{.55,1.1})b.rod(o+a+t*s0+P{0,h,0},o+a+t*s1+P{0,h,0},.03,Dark);if(i%2==0)b.rod(o+a+t*s0,o+a+t*s0+P{0,1.1,0},.03,Dark);}
            for(double s_=4;s_<l;s_+=11)Houses2::hood(b,o+a+t*s_+P{0,-1.6,0},.13);});
    }
    // From deck to deck on foot: a flight hung outside the edge, once on the one side and once on the other, with a landing at both ends. Then the rails, open where the landings are.
    void join(bool stacked){
        if(stacked)for(size_t i=0;i+1<laid.size();++i){Laid &u=laid[i],&v=laid[i+1];const double e=i%2?1:-1,out=1.9,h=u.y-v.y,run=h*1.25,xu=u.cx+e*u.hx,xv=v.cx+e*v.hx,X=e*std::max(e*xu,e*xv)+e*out,mid=(u.cz+v.cz)/2;const double reach=std::min(u.hz,v.hz)*.56;if(run/2+1.4>reach)continue;
            const double z0=mid-run/2,z1=mid+run/2;const auto plate=[&](double x,double y,double z){b.box(std::min(x-e*1.2,X+e*1.),std::max(x-e*1.2,X+e*1.),y-.16,y,z-1.4,z+1.4,Plate);for(double h_:{.55,1.1})b.rod({X+e*.95,y+h_,z-1.4},{X+e*.95,y+h_,z+1.4},.03,Dark);Houses2::hood(b,{X+e*.8,y+2.5,z},.15);b.rod({X+e*.95,y,z},{X+e*.95,y+2.6,z},.04,Dark);};
            b.at={X,0,mid};b.yaw=-M_PI/2;stand(b,-run/2,run/2,-.95,.95,u.y,v.y);b.at={0,0,0};b.yaw=0;for(int q_:{0,1}){const double xx=q_?xv:xu;stand(b,std::min(xx,X+e*1.),std::max(xx,X+e*1.),(q_?z1:z0)-(q_?0:2.8),(q_?z1:z0)+(q_?2.8:0),q_?v.y:u.y,q_?v.y:u.y);}
            plate(xu,u.y,z0-1.4);plate(xv,v.y,z1+1.4);const int n=int(h/.18);for(int k=0;k<n;++k){const double t=(k+.5)/n;b.box(X-.95,X+.95,u.y-h*(k+1)/n-.05,u.y-h*(k+1)/n+.03,z0+run*t-run/n*.62,z0+run*t+run/n*.62,Plate);}
            for(int o:{-1,1}){b.rod({X+o*1.,u.y-.2,z0},{X+o*1.,v.y-.2,z1},.13,Rust);for(double h_:{.6,1.15})b.rod({X+o*1.,u.y+h_,z0},{X+o*1.,v.y+h_,z1},.03,Dark);for(int k=0;k<=6;++k){const double t=k/6.;b.rod({X+o*1.,u.y-h*t,z0+run*t},{X+o*1.,u.y-h*t+1.15,z0+run*t},.03,Dark);}}
            for(double t:{.33,.67})b.rod({X-e*1.,u.y-h*t-.2,z0+run*t},{xu-e*.4,u.y-.9,z0+run*t},.07,Dark);
            u.gap.push_back({xu,z0-1.4,1.5});v.gap.push_back({xv,z1+1.4,1.5});path("stair",int(i),{{xu-e*1.6,u.y,z0-1.4},{X,u.y,z0-1.4},{X,v.y,z1+1.4},{xv-e*1.6,v.y,z1+1.4}});
            folk({xu-e*2.,u.y,z0-4.5},d.of(0,6.28));}
    }
    // The middle of a deck: lamps hung from the deck above, awnings round the mast, crates, people.
    void square(double cx,double cz,double hx,double hz,double y,double next,int i){
        const double m=std::min(hx,hz);Dice q(seed*7901ull+unsigned(i)*131u+unsigned(std::abs(cx*7+cz*3)));const int n=m>30?8:5;if(i>0)for(int k=0;k<n;++k){const double a=2*M_PI*(k+.5)/n,X=cx+hx*.55*std::cos(a),Z=cz+hz*.55*std::sin(a);(void)next;b.rod({X,y-2,Z},{X,y-3.3,Z},.03,Dark);Houses2::hood(b,{X,y-3.4,Z},.24);}
        if(m<21)return;const int stalls=3+int(q.of(0,3.99));for(int k=0;k<stalls;++k){const double a=2*M_PI*(k+q.of(0,.5))/stalls,rr=q.of(8.2,10.5);b.at={cx+rr*std::cos(a),y,cz+rr*std::sin(a)};b.yaw=-a+M_PI/2;
            for(int e:{-1,1})for(int o:{-1,1})b.rod({e*1.5,0,o*1.1},{e*1.5,o>0?2.9:3.3,o*1.1},.045,Dark);b.loft(2.88,2.96,{0,0,1.8,1.45,.05},{0,0,1.75,1.4,.05},q.odds(.5)?Saffron:Cloth);b.box(-1.3,1.3,.75,.85,-.9,-.1,Timber);for(int e:{-1,1})b.box(e*1.1-.06,e*1.1+.06,0,.75,-.8,-.2,Timber);
            for(int j=0;j<4;++j)b.box(-1.1+.6*j,-.75+.6*j,.85,.85+q.of(.15,.4),-.7,-.35,q.odds(.5)?Clay:Ochre);for(int j=0;j<2;++j){const double w=q.of(.3,.5);b.box(-1.2+j*1.6-w,-1.2+j*1.6+w,0,2*w,1.6,1.6+2*w,Timber);}Houses2::hood(b,{0,2.6,0},.11);b.at={};b.yaw=0;
            folk({cx+(rr+2.4)*std::cos(a),y,cz+(rr+2.4)*std::sin(a)},a);if(q.odds(.6))folk({cx+(rr+3.1)*std::cos(a+.12),y,cz+(rr+3.1)*std::sin(a+.12)},a+2);}
    }
    // Houses along the edge, doors inwards to the warm side, backs to the wind; a second ring where the deck is wide.
    void around(double x,double z,double hx,double hz,double y,double room,int i,Use what,const std::vector<Door>& door){
        const double high=3.4*std::max(1,std::min(int(room/3.4),1+int(d.of(0,2.99))));if(room<3.4||what==Works)return;const int rings=what==Homes?2:1;const double full=what==Homes?.84:what==Market?.62:what==Hall?.42:.30;      // round a hall or a garden most of the edge stays open, for the view and the light
        for(int ring=0;ring<rings;++ring){
            const double deep=d.of(7,9),in=3.6+ring*(deep+4.5);if(std::min(hx,hz)-in-deep<7)break;
            edge(hx-in-deep/2,hz-in-deep/2,[&](P a,P e,P out){const P t=(e-a).unit();const double l=(e-a).size()-deep*.5;for(double s=deep*.25;s<l-4.5;){const double w=std::min(d.of(5.5,11),l-s);if(w<4.5)break;const P c=a+t*(s+w/2);s+=w+.1;if(!d.odds(ring?.55:full))continue;bool way=false;for(const Door& o:door)if(o.out.dot(out)>.9)way=way||std::abs((c-o.at).dot(t))<w/2+o.wide;if(way)continue;
                const double h=std::min(room,std::max(3.4,high+3.4*int(d.of(-1,1.99))));house(kit,b,{x+c.x,y,z+c.z},turnTo(out*(ring?1.:-1.)),w-.1,deep,h,i<2?0:i<5?2:4,seed);++houses;}});
        }
    }
    // Between two quarters: hanging foot bridges with slack in them, never straight, and a lift where they lie at different depths.
    void link(const Body& p,const Body& q){
        const Body& up=p.top>q.top?p:q;const Body& down=p.top>q.top?q:p;const double z=(p.z+p.hz+q.z-q.hz)/2,x=(up.x+down.x)/2,y0=down.low-10,y1=up.top+30;
        cable({x,y1,0},y1+50,z,.7);for(int e:{-1,1})for(int o:{-1,1})b.rod({x+e*2.6,y0,z+o*1.9},{x+e*2.6,y1,z+o*1.9},.24,Rust);      // the lift runs between four rails in a frame; single ropes of 16 cm broke up into dashes from far
        {int k=0;for(double y=y0+4;y<y1;y+=8,++k){for(int o:{-1,1}){b.box(x-2.75,x+2.75,y-.16,y+.16,z+o*1.9-.13,z+o*1.9+.13,Rust);b.rod({x-(k%2?1:-1)*2.6,y,z+o*1.9},{x+(k%2?1:-1)*2.6,std::min(y+8,y1),z+o*1.9},.11,Rust);}for(int e:{-1,1})b.box(x+e*2.6-.13,x+e*2.6+.13,y-.16,y+.16,z-1.9,z+1.9,Rust);if(k%3==0)Houses2::hood(b,{x+2.2,y-.7,z+1.5},.16);}}b.box(x-3,x+3,y0-2,y0,z-1.4,z+1.4,Rust);
        const double y=y0+(y1-y0)*d.of(.25,.7);b.loft(y,y+3.2,{x,z,1.9,1.7,.5},{x,z,1.7,1.5,.5},Plate);for(int e:{-1,1})b.box(x-1.5,x+1.5,y+1,y+2.4,z+e*1.62-.03,z+e*1.62+.03,Pane);Houses2::hood(b,{x,y+2.7,z},.1);
    }
    int bridges=0,pods=0;
    // Foot bridges between the decks of two quarters: from edge to edge, where both lie at about the same height; at most four, each deck once.
    void cross(std::vector<Laid>& p,std::vector<Laid>& q){
        for(int n=0;n<4;++n){double best=1e9;Laid *f=nullptr,*g_=nullptr;for(Laid& u:p)for(Laid& v:q){if(u.used||v.used)continue;const double l=v.cz-v.hz-u.cz-u.hz,dx=std::abs(v.cx-u.cx),dy=std::abs(v.y-u.y);if(l<6||l>170||dx>l*.9||dy>l*.16)continue;const double c=l+dy*4+dx;if(c<best){best=c;f=&u;g_=&v;}}
            if(!f)return;f->used=g_->used=true;const P a{f->cx,f->y,f->cz+f->hz-.1},e{g_->cx,g_->y,g_->cz-g_->hz+.1};bool free_=true;for(const auto& v:built)for(const Laid& u:v)for(double s=.1;s<.95;s+=.1){const P m=a+(e-a)*s;if(&u!=f&&&u!=g_&&std::abs(m.x-u.cx)<u.hx+2&&std::abs(m.z-u.cz)<u.hz+2&&m.y<u.y+12&&m.y>u.y-5)free_=false;}if(!free_)continue;
            f->gap.push_back({a.x,a.z,1.6});g_->gap.push_back({e.x,e.z,1.6});bridge(a,e);++bridges;const double l=(e-a).size(),sag=l*.06;tellPath(b,"bridge",bridges,a-P{0,0,3});for(int i=1;i<6;++i){const double s=i/6.;tellPath(b,"bridge",bridges,a+(e-a)*s-P{0,4*sag*s*(1-s),0});}tellPath(b,"bridge",bridges,e+P{0,0,3});}
    }
    // A small round platform hung out over the drop from a cut corner of the deck: a house or a look-out on it, a short bridge to it.
    void pod(double cx,double cz,double hx,double hz,double y,int e,int o,double next,std::vector<Door>& door){
        const double c=.42*std::min(hx,hz),R=d.of(5.5,8.5),far=R+d.of(3,9),q=std::sqrt(.5),high=std::min(next-4.5,6.5);if(high<3.4)return;const P out{e*q,0,o*q},edge_{e*(hx-c/2),0,o*(hz-c/2)},m=P{cx,y,cz}+edge_+out*far;for(int s:{-1,1})if(s*(wall(s,y,m.z)-m.x)<clear-8+R)return;
        for(const Laid& u:laid)if(std::abs(u.y-y)>.1&&std::abs(u.y-y)<9&&std::abs(m.x-u.cx)<u.hx+R&&std::abs(m.z-u.cz)<u.hz+R)return;++pods;door.push_back({edge_,out,3.4});Laid& f=laid.back();const P w=P{cx,0,cz}+edge_;f.gap.push_back({w.x,w.z,1.5});
        b.drum(m.x,m.z,y-.8,y,R,R,Plate);b.loft(y-3.4,y-.75,{m.x,m.z,1.2,1.2,1.1},{m.x,m.z,R*.86,R*.86,R*.8},Rust);const P t{-out.z,0,out.x};
        b.at=P{cx,y,cz}+edge_;b.yaw=std::atan2(-out.z,out.x);const double L=far-R+.4;b.box(-.6,L,-.28,0,-1.15,1.15,Plate);stand(b,-.6,L,-1.15,1.15,0,0);for(int s:{-1,1}){b.box(-.6,L,-.6,-.2,s*1.0-.12,s*1.0+.12,Rust);for(double h:{.55,1.1})b.rod({0,h,s*1.12},{L,h,s*1.12},.03,Dark);
            b.rod({-.8,0,s*2.4},{-.8,high,s*2.4},.17,Rust);b.rod({-.8,high,s*2.4},{far+R*.35,0,s*R*.8},.09,Dark);b.rod({-.8,high,s*2.4},{-7,0,s*2.4},.09,Dark);}b.box(-.95,-.65,high-.3,high,-2.4,2.4,Rust);Houses2::hood(b,{-.8,high-.6,0},.18);
        const double T=far;stand(b,T-R*.7,T+R*.7,-R*.7,R*.7,0,0);stand(b,T-R,T-R*.7,-R*.55,R*.55,0,0);const int n=std::max(10,int(2*M_PI*R/1.3));for(int i=0;i<n;++i){const double a0=2*M_PI*i/n,a1=2*M_PI*(i+1)/n,r=R-.18;const P u{T+r*std::cos(a0),0,r*std::sin(a0)},v{T+r*std::cos(a1),0,r*std::sin(a1)};const P k=(u+v)*.5;if(k.x<T&&std::abs(k.z)<1.7)continue;for(double h:{.55,1.1})b.rod(u+P{0,h,0},v+P{0,h,0},.03,Dark);b.rod(u,u+P{0,1.1,0},.03,Dark);}
        tellPath(b,"pod",pods,{-3,0,0});tellPath(b,"pod",pods,{L*.5,0,0});tellPath(b,"pod",pods,{T-R*.62,0,0});const bool home=R>6.6&&d.odds(.7);if(!home){for(int k=0;k<3;++k){b.box(T+R*.55-.25,T+R*.55+.25,0,.45,-1.6+1.2*k-.5,-1.6+1.2*k+.5,Timber);}b.rod({T,0,0},{T,2.9,0},.05,Dark);Houses2::hood(b,{T,2.9,0},.17);}
        folk((home?b.at+b.turn({T-R*.6,0,R*.45}):b.at+b.turn({T+R*.2,0,1.2})),d.of(0,6.28));b.at={};b.yaw=0;if(home){const P c_=m+out*(R*.22);house(kit,b,{c_.x,y,c_.z},turnTo(out*-1.),R*1.0,std::max(6.,R*.85),std::min(3.4*(1+int(d.of(0,1.99))),next-2.6),2,seed);++houses;}(void)t;
    }
    // A great hall under the next deck: ribs of plate, open on all sides, a roof one can walk on beneath the sky of the deck above; round the mast the long tables and stalls of the quarter.
    void hall(double cx,double cz,double hx,double hz,double y,double next){
        const double H=next-3.6,A=std::min(hx*.52,17.),L=hz*.60;if(H<7||A<8)return;b.at={cx,y,cz};const int n=std::max(3,int(2*L/6.5));const double r=A-1.5,rise=std::min(r,H-3.2);
        for(int i=0;i<=n;++i){const double z=-L+2*L*i/n;b.arch(0,z,0,H,A,.55,r,rise,Kit::Round,i==0||i==n?Rust:Plate);for(int e:{-1,1}){b.box(e*(A-.75)-1.0,e*(A-.75)+1.0,0,.7,z-.8,z+.8,Granite);if(i<n)for(double h:{.42,.74})b.box(e*(A-.4)-.18,e*(A-.4)+.18,H*h-.22,H*h+.22,z,z+2*L/n,Rust);}
            if(i<n){const double m=z+L/n;for(double x:{-r*.5,r*.5}){b.rod({x,H-.2,m},{x,H*.55,m},.03,Dark);Houses2::hood(b,{x,H*.55,m},.3);}}}
        b.loft(H,H+.5,{0,0,A+.8,L+.8,.3},{0,0,A+.6,L+.6,.3},SheetSlate);for(int k=0;k<6;++k){const double x=(k%2?1:-1)*r*.45,z=-L*.75+L*.3*k;if(std::hypot(x,z)<6.5)continue;b.box(x-.45,x+.45,.70,.78,z-2.2,z+2.2,Timber);for(int e:{-1,1}){b.box(x+e*.95-.17,x+e*.95+.17,.40,.46,z-2.2,z+2.2,Timber);for(int o:{-1,1}){b.box(x+e*.95-.12,x+e*.95+.12,0,.40,z+o*1.8-.08,z+o*1.8+.08,Timber);}}for(int o:{-1,1})b.box(x-.3,x+.3,0,.70,z+o*1.7-.07,z+o*1.7+.07,Timber);folk({cx+x+1.8,y,cz+z},1.57);if(d.odds(.6))folk({cx+x-1.8,y,cz+z+.8},4.7);}
        b.at={};
    }
    // A terrace that is left to the light: raised beds with rims of stone round a warm basin, benches, frames for climbers. What grows in the beds is the plant kit's: LIST bed says where they are.
    void garden(double cx,double cz,double hx,double hz,double y){
        const double m=std::min(hx,hz);if(m<13)return;const int n=m>28?10:6;for(int k=0;k<n;++k){const double a=2*M_PI*(k+.5)/n;if(std::abs(std::cos(a))*hx*.62<4.2)continue;const double w=m*.10+d.of(0,1.2),l=m*.17+d.of(0,1.5);b.at={cx+hx*.62*std::cos(a),y,cz+hz*.62*std::sin(a)};b.yaw=-a;
            for(int e:{-1,1}){b.box(e*w-.22,e*w+.22,0,.55,-l-.22,l+.22,Quarry);b.box(-w,w,0,.55,e*l-.22,e*l+.22,Quarry);}b.box(-w,w,0,.44,-l,l,Earth);if(telling())std::fprintf(stderr,"LIST bed %.3f %.3f %.3f %.4f %.3f %.3f\n",b.at.x,b.at.y+.44,b.at.z,b.yaw,w-.25,l-.25);
            if(d.odds(.5)){for(double z=-l;z<=l+.01;z+=l/2){for(int e:{-1,1})b.rod({e*w,.5,z},{e*w,3.1,z},.06,Timber);b.box(-w-.3,w+.3,3.05,3.18,z-.06,z+.06,Timber);}for(int e:{-1,1})b.box(e*w-.05,e*w+.05,2.95,3.05,-l-.3,l+.3,Timber);}
            else {b.box(w+.5,w+1.0,.40,.48,-1.4,1.4,Timber);for(int o:{-1,1})b.box(w+.55,w+.95,0,.40,o*1.1-.09,o*1.1+.09,Granite);}b.rod({-w-.8,0,0},{-w-.8,2.7,0},.05,Dark);Houses2::hood(b,{-w-.8,2.75,0},.17);const P f=b.at+b.turn({w+1.9,0,d.of(-1,1)});b.at={};b.yaw=0;folk(f,a);}
    }
    // The working decks: tanks in hoops, pipes that run to the mast, two sheds with high glazed bays.
    void works(double cx,double cz,double hx,double hz,double y,double next){
        const double H=std::min(next-3.4,10.);if(H<4)return;b.at={cx,y,cz};const double D=std::min(4.5,hx*.16),X=hx*.60,L=hz*.42;
        for(int e:{-1,1}){const bool shed=std::min(hx,hz)>14;if(shed){const int n=std::max(2,int(2*L/3.6));const double q=2*L/n,h=std::min(H,7.5),x=e*X;b.box(x-D,x+D,0,.8,-L,L,Granite);b.box(x-D-.3,x+D+.3,h,h+.35,-L-.3,L+.3,SheetSlate);b.loft(h+.3,h+1.5,{x,0,D*.5,L*.92,.1},{x,0,D*.2,L*.9,.1},SheetBare);for(int o:{-1,1})b.box(x-D,x+D,.8,h,o*L-.25,o*L+.25,Brick);
                for(int s:{-1,1})for(int i=0;i<n;++i){const double z=-L+q*(i+.5),xx=x+s*D;b.box(xx-.12,xx+.12,.8,h,z-q/2,z-q/2+.35,Rust);b.box(xx-.10,xx+.10,.8,1.5,z-q/2,z+q/2,Brick);b.box(xx-.04,xx+.04,1.5,h-.4,z-q/2+.35,z+q/2,Workpane);Rooms::glaze(b.all.back(),int(d.next()%100000),q/2-.17,(h-1.9)/2,q,Rooms::Craft,1,h-1.2);for(double u:{.33,.66})b.box(xx-.07,xx+.07,1.5+(h-1.9)*u-.04,1.5+(h-1.9)*u+.04,z-q/2,z+q/2,Dark);b.box(xx-.12,xx+.12,h-.4,h,z-q/2,z+q/2,Rust);}}
            for(int o:{-1,1}){const double r=d.of(1.8,3.2)*std::min(1.,hx/30),h=H*d.of(.55,.9),x=e*hx*.30,z=o*hz*.55;b.drum(x,z,.5,h,r,r,d.odds(.5)?Copper:Rust);b.drum(x,z,0,.6,r*1.12,r*1.12,Granite);b.dome(x,z,h,h+r*.45,r,r*.45,.1,SheetBare);for(double u=1.6;u<h-.5;u+=2.1)b.drum(x,z,u,u+.18,r+.07,r+.07,Dark);b.pipe({{x,h+r*.3,z},{x,h+1.3,z},{0,h+1.3,z*.2},{0,h+1.3,0}},.24,Copper,.8);b.rod({x+e*(r+.5),0,z},{x+e*(r+.5),3.2,z},.05,Dark);Houses2::hood(b,{x+e*(r+.5),3.2,z},.2);}}
        for(int k=0;k<5;++k)folk({cx+hx*.42*(k%2?1:-1)+d.of(-1,1),y,cz-hz*.4+hz*.2*k},d.of(0,6.28));b.at={};
    }
    void bridge(P a,P e){
        const double l=(e-a).size();if(l<4||l>220)return;const P t=P{e.x-a.x,0,e.z-a.z}.unit(),w{-t.z,0,t.x};const double sag=l*.06;const int n=int(l/1.1);const auto at=[&](double s){return a+(e-a)*s-P{0,4*sag*s*(1-s),0};};
        for(int i=0;i<n;++i){const P p=at((i+.5)/n);b.at=p;b.yaw=std::atan2(-t.z,t.x);b.box(-l/n/2+.03,l/n/2-.03,-.1,0,-1.3,1.3,Timber);if(i%4==0)stand(b,-l/n/2,l/n*3.5,-1.3,1.3,0,at(std::min(1.,(i+4.5)/n)).y-p.y);b.at={};b.yaw=0;}
        const P m=(a+e)*.5-P{0,2*sag,0};for(int k:{-1,1}){const P o=w*(1.35*k);b.tube(a+o+P{0,1.15,0},m+o+P{0,1.15,0},e+o+P{0,1.15,0},.05,Dark);b.tube(a+o,m+o,e+o,.07,Dark);for(int i=0;i<=n;i+=2){const P p=at(double(i)/n)+o;b.rod(p,p+P{0,1.15,0},.018,Dark);}}
    }
};
}
