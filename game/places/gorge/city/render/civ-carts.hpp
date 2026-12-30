#pragma once
// VEHICLES on the ways of a town. Switch: PERI_CIV_CARTS=FILE (in a place's settings.txt: PERI_CIV_CARTS=@/carts.txt). Not set: no form is made, no pixel changes.
// Vehicles glow at their lamps, but throw light on the road only with PERI_CIV_CARTLAMPS=1.
// The file (made by route.py and fleet.py from place.txt):   line N, then N rows x y z c   a closed line on the paving, evenly spaced; c: rise to the right, metres per metre
//                                                           top LINE SPEED                 metres a second on straight level road
//                                                           cart LINE KIND SEED PART       PART 0..1: share of a round it is ahead of the first
// Everything follows from the clock alone. All vehicles of a line keep the same speed at the same place, so the time between two of them never changes and they cannot meet.
// The front axle follows the line; the rear axle is drawn after it (its middle only moves the way its wheels point), so no wheel slides sideways, and each wheel turns by the way it has gone.
// Own axes of a vehicle: origin on the road under the middle of the FRONT axle, x right, y up, z ahead.
#include "civ-form.hpp"
#include "people-form.hpp"
#include "civ/worlds/engine/stall.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>
namespace civcity::carts {
namespace g=civ::glow;namespace part=civ::wall::part;namespace sure=civ::sure;using civ::Solid;using civ::skin::rnd;using Skin=g::Body::Skin;
// ---- the way and the clock
struct Line {
    std::vector<P> at;std::vector<double> cross,head,speed,when,wait;double step=.5,lap=0,turned=0,top=2.2;      // wait: seconds a vehicle stands at a point (empty: nowhere); head: direction of the front axle, 0 north, growing to the right, not wrapped; when: seconds from the start of a round
    size_t n()const{return at.size();}double length()const{return step*double(n());}
    static double wrap(double a){while(a>M_PI)a-=2*M_PI;while(a<-M_PI)a+=2*M_PI;return a;}
    void close(){
        const size_t m=n();double sum=0;for(size_t i=0;i<m;++i){const P& a=at[i];const P& b=at[(i+1)%m];sum+=std::sqrt((b.x-a.x)*(b.x-a.x)+(b.z-a.z)*(b.z-a.z));}step=sum/double(m);
        head.assign(m,0);const auto dir=[&](size_t i){const P d=at[(i+1)%m]-at[(i+m-1)%m];return sure::atan2(d.x,d.z);};head[0]=dir(0);for(size_t i=1;i<m;++i)head[i]=head[i-1]+wrap(dir(i)-head[i-1]);turned=head[m-1]+wrap(dir(0)-head[m-1])-head[0];
        // Speed: slower in bends (.45 m/s2 sideways), up steep pieces; then never changing faster than .30 up and .40 down.
        speed.assign(m,top);for(size_t i=0;i<m;++i){double k=0;for(int e=-1;e<=1;++e){const size_t j=(i+m+size_t(e+1)-1)%m;k=std::max(k,std::abs(wrap(dir((j+1)%m)-dir((j+m-1)%m)))/(2*step));}
            const double rise=(at[(i+2)%m].y-at[(i+m-2)%m].y)/(4*step);speed[i]=std::max(.35,std::min(top*(1-1.8*std::min(.3,std::abs(rise))),std::sqrt(.45/std::max(k,1e-6))));}
        if(!wait.empty())for(size_t i=0;i<m;++i)if(wait[i]>0)speed[i]=0;
        for(int round=0;round<2;++round){for(size_t i=0;i<m;++i){double& v=speed[(i+1)%m];v=std::min(v,std::sqrt(speed[i]*speed[i]+2*.30*step));}for(size_t q=m;q-->0;){double& v=speed[q];const double u=speed[(q+1)%m];v=std::min(v,std::sqrt(u*u+2*.40*step));}}
        when.assign(m+1,0);for(size_t i=0;i<m;++i)when[i+1]=when[i]+(wait.empty()?0.:wait[i])+2*step/(speed[i]+speed[(i+1)%m]);lap=when[m];
    }
    // Metres gone in this round, at `since` seconds of it: constant push between two points, so speed has no jumps.
    double gone(double since,double* v=nullptr)const{const size_t i=std::min(n()-1,size_t(std::upper_bound(when.begin(),when.end(),since)-when.begin()-1));const double still=wait.empty()?0.:wait[i],t=std::max(0.,since-when[i]-still),T=when[i+1]-when[i]-still,a=speed[i],b=speed[(i+1)%n()];if(v)*v=a+(b-a)*t/T;return step*double(i)+a*t+.5*(b-a)*t*t/T;}
    struct Spot {P at;double cross,head;};
    // Between the points: cubic, so direction has no jumps either.
    Spot spot(double s)const{const double L=length();s-=L*std::floor(s/L);const double u=s/step;const size_t m=n(),i=std::min(m-1,size_t(u));const double t=u-double(i),t2=t*t,t3=t2*t;const P &a=at[(i+m-1)%m],&b=at[i],&c=at[(i+1)%m],&e=at[(i+2)%m];
        const double w[4]={-.5*t+t2-.5*t3,1-2.5*t2+1.5*t3,.5*t+2*t2-1.5*t3,-.5*t2+.5*t3},d[4]={-.5+2*t-1.5*t2,-5*t+4.5*t2,.5+4*t-4.5*t2,-t+1.5*t2};Spot q;q.at=a*w[0]+b*w[1]+c*w[2]+e*w[3];const P f=a*d[0]+b*d[1]+c*d[2]+e*d[3];q.cross=cross[i]+(cross[(i+1)%m]-cross[i])*t;
        const double near_=head[i];q.head=near_+wrap(sure::atan2(f.x,f.z)-near_);return q;}
};
// The rear axle, `base` metres behind: direction of the body and metres the rear axle has gone, at every point of the line. Two rounds are driven, the second is kept: it closes.
struct Tail {
    double base=1.65,round=0;std::vector<double> body,gone;
    Tail(const Line& l,double base_):base(base_){const size_t m=l.n();body.assign(m+1,0);gone.assign(m+1,0);double b=l.head[0],s=0;constexpr int cut=8;for(int turn=0;turn<2;++turn){if(turn){b-=l.turned;s=0;}for(size_t i=0;i<m;++i){body[i]=b;gone[i]=s;for(int k=0;k<cut;++k){const double h=l.step/cut,f=l.spot(l.step*(double(i)+(k+.5)/cut)).head,mid=b+.5*h*sure::sin(f-b)/base;b+=h*sure::sin(f-mid)/base;s+=h*sure::cos(f-mid);}}body[m]=b;gone[m]=s;}round=s;}
};
struct Cart {int line,kind;unsigned seed;double part;};
struct Pose {P at,right,up,ahead;double steer=0,view=0,bob=0,front=0,rear=0,frontTurn=0,rearTurn=0,speed=0;};      // front, rear: metres gone; ...Turn: how far the axle has turned round the upright
enum Kind {Motor,Hand,Van,Sledge,Shuttle,Water};                                      // small motor cart with a driver; two-wheeled handcart; the motor cart with a closed box for deliveries; sledge on two runners, for snow; the motor cart with seats for four; the motor cart with a water barrel for the gardens
inline double baseOf(int kind){return kind==Hand||kind==Sledge?.05:kind==Shuttle?1.9:1.65;}      // handcart: one axle, the body points where its wheels go
inline double noseOf(int kind){return kind==Hand?1.10:.70;}                      // metres the vehicle reaches ahead of and behind the point it is steered by (parcel basket; tail light, roof)
inline double tailOf(int kind){return kind==Shuttle?2.48:kind==Hand||kind==Sledge?1.75:2.34;}
struct Fleet {
    std::vector<Line> line;std::vector<Cart> cart;std::map<std::pair<int,int>,Tail> tail;
    explicit Fleet(const char* name){std::FILE* f=std::fopen(name,"r");if(!f)throw std::runtime_error(std::string("cannot open ")+name);char what[32];const auto bad=[&]{std::fclose(f);throw std::runtime_error(std::string("bad line in ")+name);};
        while(std::fscanf(f,"%31s",what)==1){const std::string k=what;
            if(k=="line"){int m=0;if(std::fscanf(f,"%d",&m)!=1||m<16||m>4000000)bad();Line l;l.at.resize(size_t(m));l.cross.resize(size_t(m));for(int i=0;i<m;++i){P& p=l.at[size_t(i)];if(std::fscanf(f,"%lf %lf %lf %lf",&p.x,&p.y,&p.z,&l.cross[size_t(i)])!=4)bad();}line.push_back(std::move(l));}
            else if(k=="top"){int i;double v;if(std::fscanf(f,"%d %lf",&i,&v)!=2||i<0||i>=int(line.size())||!(v>.1&&v<12))bad();line[size_t(i)].top=v;}
            else if(k=="stop"){int i;double at_,s;if(std::fscanf(f,"%d %lf %lf",&i,&at_,&s)!=3||i<0||i>=int(line.size())||!(s>0&&s<3600)||!(at_>=0&&at_<=1))bad();Line& l=line[size_t(i)];if(l.wait.empty())l.wait.assign(l.n(),0);size_t j=std::min(l.n()-1,size_t(at_*double(l.n())));if((j&&l.wait[j-1]>0)||l.wait[(j+1)%l.n()]>0)bad();l.wait[j]=s;}      // stop LINE SHARE SECONDS: stands there; never two points side by side
            else if(k=="cart"){Cart c;if(std::fscanf(f,"%d %d %u %lf",&c.line,&c.kind,&c.seed,&c.part)!=4||c.line<0||c.line>=int(line.size()))bad();cart.push_back(c);}
            else bad();}
        std::fclose(f);for(Line& l:line)l.close();for(const Cart& c:cart){const std::pair<int,int> k{c.line,c.kind};if(!tail.count(k))tail.emplace(k,Tail(line[size_t(c.line)],baseOf(c.kind)));}}
    Pose pose(size_t i,double time)const{
        const Cart& c=cart[i];const Line& l=line[size_t(c.line)];const Tail& b=tail.at({c.line,c.kind});const double turns=time/l.lap+c.part,whole=std::floor(turns),since=(turns-whole)*l.lap;Pose q;const double s=l.gone(since,&q.speed);const Line::Spot f=l.spot(s);
        const double u=std::min(s/l.step,double(l.n())-1e-9);const size_t k=size_t(u);const double t=u-double(k),h=b.body[k]+(b.body[k+1]-b.body[k])*t;const double x=sure::sin(h),z=sure::cos(h);
        const double lie=std::max(b.base,.9);const Line::Spot r=l.spot(s-lie);const P ahead=P{x*lie,f.at.y-r.at.y,z*lie}.unit(),side=P{z,.5*(f.cross+r.cross),-x}.unit();q.at=f.at;q.ahead=ahead;q.up=ahead.cross(side).unit();q.right=q.up.cross(ahead);
        q.steer=Line::wrap(f.head-h);q.view=std::clamp(Line::wrap(l.spot(s+5.5).head-h),-.75,.75);      // where the street goes, five metres on
        if(c.kind!=Sledge){const double gone=whole*l.length()+s;const auto rough=[&](double way,double long_,unsigned salt){const double u=way/long_,i=std::floor(u),w=civ::wall::part::soft(u-i);return 2*(rnd(int(i),int(c.seed%9973u),salt)*(1-w)+rnd(int(i)+1,int(c.seed%9973u),salt)*w)-1;};      // joints of the paving, taken up by the springs: a thing of the way alone, still when it stands
            q.bob=.0026*rough(gone,.55,1751)+.0014*rough(gone,.21,1753);const double roll=.0042*rough(gone,.62,1757),nod=.0026*rough(gone,.47,1759);q.up=(q.up+q.right*roll-q.ahead*nod).unit();q.right=q.up.cross(q.ahead).unit();q.ahead=q.right.cross(q.up);q.at=q.at+q.up*q.bob;}
        q.front=whole*l.length()+s;q.rear=whole*b.round+b.gone[k]+(b.gone[k+1]-b.gone[k])*t;q.frontTurn=whole*l.turned+f.head;q.rearTurn=whole*l.turned+h;return q;}
};
// ---- giving way to the person who looks: PERI_CIV_GIVEWAY=1. A thing of the clock and of where that person stands, nothing remembered: the same for all machines that draw a part of one picture.
// The way bends aside round the person, always towards the middle of the street, and the vehicle takes it more slowly. Other players see the vehicle on its own way.
struct Give {
    static constexpr double WIDE=1.42,FLAT=2.,LONG=7.5,SLOW=1.5,OVER=-.7;   // metres: middle of the vehicle to the middle of the person; along the way fully aside, and from there back to the way; how far it falls back; persons further left than OVER stand between the lanes or in the lane of the others: passed on the right, so vehicles of both lanes move apart
    static double hump(double u){u=std::abs(u);if(u>=1)return 0;const double q=1-u*u;return q*q*q;}      // smooth to the second derivative
    // How far aside, to the right (left is negative: the middle of the street lies left, 1.7 m to the next lane), for a person `b` metres to the right of the way. The side is chosen once, by the person's place across the lane.
    static double aside(double b,bool middle){const double g=middle?std::max(0.,std::min(WIDE-b,WIDE-OVER+.2)):std::max(0.,std::min(WIDE+b,WIDE+OVER+.2)),e=std::min(1.,g/.2);return (middle?-g:g)*(e*e*(3-2*e));}
    // How much of the way round is by the middle, for a place of the way `a` metres before or behind the person: undecided far off, a clear yes or no beside the person. So who crosses while the vehicle is still some metres away sees it bend over, not jump.
    static inline double SOFT=.25,FAR=3.;      // half width of the undecided strip beside the person, and how much wider far off
    static double share(double b,double a){const double t=std::clamp((std::abs(a)-FLAT)/LONG,0.,1.),w=SOFT+FAR*t*t;return w<1e-6?(b>OVER?1.:0.):.5+.5*std::tanh((b-OVER)/w);}
    static double along(double a){return hump(std::max(0.,std::abs(a)-FLAT)/LONG);}
};
inline bool gives(){static const bool on=[]{const char* v=std::getenv("PERI_CIV_GIVEWAY");return v&&*v=='1';}();return on;}
// Changes the pose of a vehicle at `time` for a person whose feet or eyes are at `who`. False: nothing to do.
inline bool giveWay(const Fleet& f,size_t i,double time,P who,Pose& q){
    const Cart& c=f.cart[i];const double base=std::max(baseOf(c.kind),.9);const P m=who-q.at;if(m.x*m.x+m.z*m.z>18*18)return false;const Line& l=f.line[size_t(c.line)];
    const double turns=time/l.lap+c.part,since=(turns-std::floor(turns))*l.lap,s=l.gone(since);
    // Every point of the way knows its own detour: how far ahead (a) and to the right (b) the person stands, seen from there. No search for the nearest place, so nothing can hop.
    const double mid=(noseOf(c.kind)-tailOf(c.kind))/2;                 // the vehicle is beside the person when its middle is
    const auto level=[&](const Line::Spot& e){const double y=who.y-e.at.y,t=std::clamp(y>1?(5.2-y)/1.4:(y+2.4)/1.4,0.,1.);return t*t*(3-2*t);};      // somebody on a bridge or in a craft above is no obstacle; wide enough for steep streets
    const auto seen=[&](const Line::Spot& e,double& a,double& b){const double x=who.x-e.at.x,z=who.z-e.at.z,sn=sure::sin(e.head),cs=sure::cos(e.head);a=x*sn+z*cs;b=x*cs-z*sn;};
    double a0,b0;const Line::Spot here=l.spot(s);seen(here,a0,b0);double w0=s,aw=0,bw=0;for(int k=0;k<6;++k){seen(l.spot(w0),aw,bw);w0+=std::clamp(aw,-6.,6.);}      // bw: from the place of the way beside the person: the same for every place of the vehicle
    const double back=level(here)*Give::SLOW*Give::hump(b0/(2*Give::WIDE))*Give::hump((a0-3.)/8.),s1=s-back;if(back==0&&(std::abs(a0-mid)>Give::FLAT+Give::LONG+base+1||std::abs(b0)>5))return false;      // falls back before the person, makes it good behind them
    
    const auto moved=[&](double w){const Line::Spot e=l.spot(w);double a,b;seen(e,a,b);const double m=Give::share(bw,a-mid),g=level(e)*(m*Give::aside(b,true)+(1-m)*Give::aside(b,false))*Give::along(a-mid);Line::Spot o=e;o.at=e.at+P{sure::cos(e.head)*g,e.cross*g,-sure::sin(e.head)*g};return o;};
    const Line::Spot a=moved(s1),r=moved(s1-base),a2=moved(s1+.05);const double x=a.at.x-r.at.x,z=a.at.z-r.at.z,h=sure::atan2(x,z),go=sure::atan2(a2.at.x-a.at.x,a2.at.z-a.at.z);
    const P ahead=(a.at-r.at).unit(),across=P{sure::cos(h),.5*(a.cross+r.cross),-sure::sin(h)}.unit();const P up=ahead.cross(across).unit();q.at=a.at+up*q.bob;q.ahead=ahead;q.up=up;q.right=up.cross(ahead);q.steer=std::clamp(Line::wrap(go-h),-.7,.7);q.front-=back;q.rear-=back;return true;}
inline const Fleet* fleet(){static const std::unique_ptr<const Fleet> f=[]{const char* n=std::getenv("PERI_CIV_CARTS");return n&&*n?std::make_unique<const Fleet>(n):std::unique_ptr<const Fleet>();}();return f.get();}
// For the walkers: who is near a place at a time. Pure; `time` may lie ahead.
struct Near {P at,ahead;double halfLong,halfWide,speed;};      // at: middle of the vehicle on the road
inline void near(P at,double within,double time,std::vector<Near>& out){out.clear();if(const Fleet* f=fleet())for(size_t i=0;i<f->cart.size();++i){const Pose q=f->pose(i,time);const int kind=f->cart[i].kind;const double nose=noseOf(kind),end=tailOf(kind);const P m=q.at+q.ahead*((nose-end)/2);const double x=m.x-at.x,z=m.z-at.z;if(x*x+z*z<within*within&&std::abs(m.y-at.y)<4)out.push_back({m,q.ahead,(nose+end)/2,.62,q.speed});}}
// ---- what it is made of
struct Model {
    g::Body body,wheel;std::vector<int> thing;std::vector<g::Spot> lamp;double r=.29,track=.47,base=1.65,floor=.40;P driver;struct Seat {P at;bool back;};std::vector<Seat> seat;unsigned id;int kind;      // driver: on the floor under the hips
    double q(int k)const{return rnd(int(id%99991u),k,1741);}
    void good(civ::goods::What w,int shape,P c,P h,P v={0,1,0},P u={1,0,0}){body.add(shape,c,h,{civ::Timber},v,u);thing.resize(body.solid.size(),-1);thing.back()=int(w);}
    static void ring(g::Body& b,P c,double R,double in,double half,Skin s){Solid& o=b.add(civ::Arch,c,{R,R,half},s,{0,1,0},{0,0,1});const double k[8]={0,0,in/R,in/R,0,0,1,1};std::copy(k,k+8,o.s);}
    void lantern(P at,P aim,double lumens,Skin paint){            // enamel shade with a frosted ball in it, on a bent iron
        const Skin iron{civ::Dark};body.rod(at+P{0,.055,0},at+P{0,.13,0},.012,iron);Solid& h=body.add(civ::Curve,at+P{0,.030,0},{.080,.036,.080},paint,{0,1,0});const double k[8]={1,1,-.42,.06,0,0,.50,0};std::copy(k,k+8,h.s);
        const P warm=g::even({1.,.60,.28});constexpr double b=.026;const double L=lumens/(4*M_PI*M_PI*b*b);body.add(civ::Oval,at,{b,b*1.1,b},{civ::Hull,{.8,.78,.7},warm*(L*g::unit_),.3});
        g::Spot s;s.at=at;s.aim=aim.unit();s.size=.05;s.edge=.02;s.full=.45;s.reach=14;s.power=warm*(L*M_PI*b*b*1.8/250);lamp.push_back(s);}
    void tail(P at){                                             // red glass in a small iron box behind
        body.box(at+P{-.040,-.034,0},at+P{.040,.034,.050},{civ::Dark});const P red=g::even({1.,.045,.02});constexpr double b=.022,L=11;      // cd/m2 of the glass: at 38 the picture shows it pink, at 600 white
        body.add(civ::Oval,at,{.026,.022,.012},{civ::Hull,{.30,.02,.012},red*(L*g::unit_),.2});
        g::Spot s;s.at=at-P{0,0,.02};s.aim=P{0,-.25,-1}.unit();s.size=.03;s.edge=.02;s.full=.45;s.reach=6;s.power=red*(L*M_PI*b*b*1.8/250);lamp.push_back(s);}
    void crate(P at,double x,double y,double z){                   // slats with gaps
        const Skin w{civ::Timber};for(int e:{-1,1}){for(int j=0;j<3;++j){const double a=at.y+y*(j+.12)/3,c=at.y+y*(j+.85)/3;body.box({at.x-x,a,at.z+e*z-.006},{at.x+x,c,at.z+e*z+.006},w);body.box({at.x+e*x-.006,a,at.z-z},{at.x+e*x+.006,c,at.z+z},w);}for(int f:{-1,1})body.box({at.x+e*(x-.022)-.014,at.y,at.z+f*(z-.022)-.014},{at.x+e*(x-.022)+.014,at.y+y,at.z+f*(z-.022)+.014},w);}
        body.box({at.x-x,at.y+.01,at.z-z},{at.x+x,at.y+.025,at.z+z},w);}
    void fruit(P at,double x,double y,double z,civ::goods::What w,int salt){crate(at,x,y,z);const double R=w==civ::goods::Plum?.024:w==civ::goods::Apple?.036:.040;const int nx=std::max(2,int((2*x-.03)/(2.06*R))),nz=std::max(2,int((2*z-.03)/(2.06*R)));
        for(int l=0;l<2;++l)for(int j=0;j<nz-l;++j)for(int i=0;i<nx-l;++i){if(l&&q(salt*97+i*13+j*5)<.35)continue;const double s=.93+.10*q(salt*31+i*7+j*11+l*3);good(w,civ::Oval,{at.x+(i+.5*(l+1)-nx/2.)*2.06*R,at.y+y-.035+l*1.44*R,at.z+(j+.5*(l+1)-nz/2.)*2.06*R},{R*s,R*s*(w==civ::goods::Apple?.9:1.),R*s},P{q(salt+i*3+j*17)-.5,1.1,q(salt+i*19+j*7)-.5}.unit());}}
    void barrel(P at,double R,double h){const Skin w{civ::Timber},iron{civ::Dark};const double k[8]={1,1,-.16,.16,0,0,.84,0};Solid& b=body.add(civ::Curve,at+P{0,h/2,0},{R*1.09,h/2,R*1.09},w);std::copy(k,k+8,b.s);for(double y:{.08,.30,.70,.92}){const double t=2*y-1;ring2(at+P{0,h*y,0},R*1.09*std::sqrt(std::max(.1,.84+t*(.0)-.16*t*t))+.004,.014,iron);}}
    void ring2(P c,double R,double half,Skin s){Solid& o=body.add(civ::Arch,c,{R,R,half},s,{0,0,1},{1,0,0});const double k[8]={0,0,1-.006/R,1-.006/R,0,0,1,1};std::copy(k,k+8,o.s);}      // hoop lying flat
    void can(P at,double R,double h,bool tin){const Skin c=tin?Skin{civ::Hull,{.36,.365,.35},{},.42}:Skin{civ::Copper};body.add(civ::Cylinder,at+P{0,h*.36,0},{R,h*.36,R},c);Solid& n=body.add(civ::Curve,at+P{0,h*.80,0},{R,h*.08,R},c);const double k[8]={1,1,-.30,0,0,0,.66,0};std::copy(k,k+8,n.s);body.add(civ::Cylinder,at+P{0,h*.91,0},{R*.56,h*.05,R*.56},c);body.add(civ::Cylinder,at+P{0,h*.97,0},{R*.66,h*.02,R*.66},c);for(int e:{-1,1})body.rod(at+P{e*(R+.012),h*.62,-.03},at+P{e*(R+.012),h*.62,.03},.007,{civ::Dark});}
    // A small motor cart: ash frame on leaf springs, bed with stakes and slats, a bench for the driver behind a painted dash, two spoked wheels steer in front.
    Model(int kind_,unsigned seed):id(seed*7u+unsigned(kind_)*131u+3u),kind(kind_){
        body.id=id;wheel.id=id+17;if(kind==Hand)hand();else if(kind==Sledge)sledge();else{if(kind==Shuttle)base=1.9;motor();}body.close();thing.resize(body.solid.size(),-1);if(!wheel.solid.empty())wheel.close();}
    void spoked(int spokes,double rim,Skin tyre,Skin frame,bool rubber){      // turning round x
        const Skin iron{civ::Dark};ring(wheel,{0,0,0},r,r-(rubber?.026:.008),rubber?.024:.020,tyre);if(rubber)ring(wheel,{0,0,0},r-.025,r-.034,.021,iron);const double o=rubber?r-.033:r-.007;ring(wheel,{0,0,0},o,o-rim,.019,frame);
        for(int i=0;i<spokes;++i){const double a=2*M_PI*i/spokes,y=sure::cos(a),z=sure::sin(a),lean=i%2?.012:-.012;wheel.rod({lean,.045*y,.045*z},{0,(o-rim+.006)*y,(o-rim+.006)*z},r>.35?.0125:.0105,frame);}
        wheel.add(civ::Cylinder,{0,0,0},{.052,.055,.052},{civ::Timber},{1,0,0},{0,1,0});for(int e:{-1,1}){wheel.add(civ::Cylinder,{e*.056,0,0},{.036,.012,.036},iron,{1,0,0},{0,1,0});wheel.add(civ::Oval,{e*.068,0,0},{.018,.020,.020},{civ::Bronze});}}
    // A handcart: two shafts from the front of the bed to the grips behind it, big wheels in iron tyres, two legs to stand on, boards all round. Whoever pushes walks behind: bar .98 m high, 1.05 m behind the axle.
    void hand(){
        const Skin wood{civ::Timber},iron{civ::Dark};r=.40;track=.50;base=0;const double W=.40,deck=.60;spoked(12,.045,iron,wood,false);
        body.rod({-track+.05,r,0},{track-.05,r,0},.022,iron);for(int e:{-1,1}){body.box({e*.30-.03,r-.01,-.05},{e*.30+.03,deck-.09,.05},wood);body.box({e*.30-.033,r-.03,-.055},{e*.30+.033,r+.03,.055},iron);
            body.rod({e*.30,deck-.065,.72},{e*.30,deck-.065,-.62},.026,wood);body.rod({e*.30,deck-.065,-.62},{e*.27,.98,-1.05},.021,wood);body.rod({e*.33,0.02,-.52},{e*.30,deck-.06,-.44},.017,wood);body.rod({e*.33,.13,-.505},{e*.30,deck-.10,-.10},.009,iron);}
        body.rod({-.335,.98,-1.05},{.335,.98,-1.05},.017,wood);body.rod({-.33,.16,-.500},{.33,.16,-.500},.011,iron);      // bar, stay between the legs
        body.box({-W,deck-.040,-.60},{W,deck-.015,.72},wood);const double high=.20+.14*q(2);for(int e:{-1,1}){const int n=high>.27?3:2;for(int j=0;j<n;++j){const double y=deck+high*(j+.5)/n;body.box({e*W-.010,y-high/n*.42,-.60},{e*W+.010,y+high/n*.42,.72},wood);}for(double z:{-.56,.05,.68})body.box({e*(W+.022)-.014,deck-.06,z-.020},{e*(W+.022)+.014,deck+high+.01,z+.020},wood);}
        for(double z:{.71,-.60})body.box({-W+.01,deck,z-.010},{W-.01,deck+high*(z>0?1.:.8),z+.010},wood);for(int e:{-1,1})for(double z:{.70,-.585})body.rod({e*(W-.03),deck+.03,z+(z>0?.018:-.018)},{e*(W-.03),deck+high*.75,z+(z>0?.018:-.018)},.006,iron);
        const P lamp_{W+.045,deck+high+.36,.60};body.rod({W+.022,deck,.68},{W+.022,deck+high+.52,.68},.009,iron);body.rod({W+.022,deck+high+.51,.68},lamp_+P{0,.13,0},.006,iron);if(q(5)<.7)lantern(lamp_,{0,-.96,.28},70,{civ::Copper});
        load(W-.03,deck-.012,-.57,.68);}
    // Two bent ash runners with steel soles, three trestles, a slatted bed, a bow to hold on to behind, a loop for the rope in front. Origin under the middle of the runners.
    void sledge(){
        const Skin wood{civ::Timber},iron{civ::Dark};r=.30;track=.31;base=0;const double W=.42,y=.34,z0=-1.0,z1=.95;
        for(int e:{-1,1}){const double x=e*track;body.box({x-.022,.008,z0},{x+.022,.050,z1-.02},wood);body.box({x-.024,0,z0-.01},{x+.024,.009,z1-.02},{civ::Hull,{.30,.30,.30},{},.30});
            for(int s=0;s<2;++s){const double R=s?.012:.022,low=s?.010:.029;Solid& q_=body.add(civ::Tube,{x,low+.17,z1+.10},{.17,.21,R*1.05},s?iron:wood,{0,1,0},{0,0,1});const double k[8]={-.13,-.17,.13,-.17,.10+.01*s,.17,R,0};std::copy(k,k+8,q_.s);}
            for(double z:{-.75,0.,.70}){body.rod({x,.045,z},{e*.26,y-.02,z},.019,wood);body.rod({x,.10,z+.03},{x,.10,z-.03},.024,{civ::Bark});}
            body.box({e*.28-.020,y-.02,z0},{e*.28+.020,y+.02,z1},wood);body.rod({e*.30,y,z0+.03},{e*.27,.95,z0-.20},.016,wood);body.rod({e*track,.36,z1+.20},{e*.28,y,z1},.012,wood);}
        for(double z:{-.75,0.,.70})body.box({-W+.03,y-.055,z-.022},{W-.03,y-.018,z+.022},wood);body.rod({-.27,.95,z0-.20},{.27,.95,z0-.20},.017,wood);body.rod({-track,.355,z1+.205},{track,.355,z1+.205},.015,wood);
        for(int i=0;i<7;++i){const double x=-W+.055+(2*W-.11)*i/6.;body.box({x-.043,y+.020,z0+.01*q(20+i)},{x+.043,y+.038,z1-.02*q(30+i)},wood);}
        for(int e:{-1,1})for(double z:{-.90,-.25,.40,.88})body.rod({e*(W-.02),y,z},{e*(W+.02),y+.36,z},.013,wood);for(int e:{-1,1})body.rod({e*(W+.018),y+.33,-.94},{e*(W+.018),y+.33,.92},.012,wood);
        load(W-.03,y+.038,z0+.06,z1-.06);}
    // A lying barrel of staves with iron hoops on three saddles, copper filler on top, brass tap and hose behind, cans on hooks along the sides.
    void tank(double W,double deck,double back,double mid){
        const Skin wood{civ::Timber},iron{civ::Dark},brass{civ::Bronze},copper{civ::Copper};const double R=.36+.03*q(400),z0=back+.13,z1=mid-.05,L=z1-z0,y=deck+R+.055,zm=(z0+z1)/2;
        body.box({-W,deck-.035,back},{W,deck,mid},wood);for(int e:{-1,1})body.box({e*W-.012,deck-.060,back-.01},{e*W+.012,deck+.004,mid},iron);
        const int staves=18;for(int i=0;i<staves;++i){const double a=2*M_PI*(i+.5)/staves;const P n{sure::sin(a),sure::cos(a),0};const double half=(R+.012)*sure::tan(M_PI/staves)-.0012;body.add(civ::Box,P{0,y,zm}+n*(R-.004*q(410+i)),{half,.012,L/2-.004*q(430+i)},wood,n,{n.y,-n.x,0});}
        for(double z:{z0+.045,z1-.045})body.add(civ::Cylinder,{0,y,z},{R-.010,.012,R-.010},wood,{0,0,1},{1,0,0});for(double u:{.03,.24,.76,.97})body.add(civ::Cylinder,{0,y,z0+L*u},{R+.017,.017,R+.017},iron,{0,0,1},{1,0,0});
        for(double u:{.13,.5,.87}){const double z=z0+L*u;body.box({-W+.06,deck,z-.030},{W-.06,deck+.075,z+.030},wood);for(int e:{-1,1})body.add(civ::Box,{e*(R*.80),deck+.135,z},{.030,.085,.028},wood,P{e*.55,1,0}.unit(),P{1,-e*.55,0}.unit());}
        body.add(civ::Cylinder,{0,y+R+.045,zm+.12},{.095,.050,.095},copper);body.add(civ::Cylinder,{0,y+R+.103,zm+.12},{.108,.010,.108},copper);body.add(civ::Oval,{0,y+R+.128,zm+.12},{.020,.018,.020},brass);
        body.rod({0,y-R*.70,z0+.04},{0,y-R*.70,z0-.085},.019,brass);body.rod({0,y-R*.70,z0-.070},{0,y-R*.70-.075,z0-.080},.016,brass);body.rod({-.045,y-R*.70+.040,z0-.045},{.045,y-R*.70+.040,z0-.045},.007,brass);body.rod({0,y-R*.70,z0-.045},{0,y-R*.70+.040,z0-.045},.008,brass);      // tap
        for(int i=0;i<3;++i)for(int j=0;j<3;++j){const double Q=.150-.0215*j;Solid& h=body.add(civ::Arch,{R*.30+.004*((i+j)%2),y+.06,z0-.012-.0215*i},{Q,Q,.0105},{civ::Hull,{.055,.075,.045},{},.6},{0,1,0},{1,0,0});const double k[8]={0,0,1-.021/Q,1-.021/Q,0,0,1,1};std::copy(k,k+8,h.s);}
        body.rod({R*.30,y+.165,z0},{R*.30,y+.165,z0-.085},.009,iron);      // hose, rolled up on a hook
        for(int e:{-1,1})for(int j=0;j<2;++j)if(q(450+j*2+(e>0))<.7){const double z=z0+L*(.30+.40*j),x=e*(W+.015),b=deck-.20;body.add(civ::Cylinder,{x+e*.085,b+.02,z},{.080,.085,.080},j?copper:Skin{civ::Hull,{.30,.32,.33},{},.35});body.rod({x+e*.085,b-.03,z+.075},{x+e*.085,b+.12,z+.215},.012,copper);body.add(civ::Cylinder,{x+e*.085,b+.125,z+.225},{.032,.008,.032},copper,P{0,.7,.75}.unit(),{1,0,0});
            for(double u:{-.06,.06})body.rod({x+e*.085,b+.10,z+u},{x+e*.085,b+.185,z+u*.4},.005,iron);body.rod({x+e*.085,b+.185,z-.024},{x+e*.085,b+.185,z+.024},.007,wood);body.rod({x,deck-.03,z},{x+e*.090,b+.188,z},.006,iron);}
    }
    // The board in front of the feet, three makes: painted panel in a wooden frame with a badge; upright slats; panel below and bars above with a flat basket for parcels.
    void dash(Skin paint,double make){const Skin wood{civ::Timber},iron{civ::Dark},brass{civ::Bronze};const double y0=floor-.03,y1=floor+.52,z=.412;
        for(int e:{-1,1})body.box({e*.482-.020,y0,z-.018},{e*.482+.020,y1,z+.018},wood);for(double y:{y0+.02,y1-.02})body.box({-.462,y-.020,z-.016},{.462,y+.020,z+.016},wood);
        if(make<.45){body.box({-.462,y0+.04,z-.006},{.462,y1-.04,z+.004},paint);body.box({-.018,y0+.04,z-.008},{.018,y1-.04,z+.013},wood);for(int e:{-1,1})for(double y:{y0+.040,y1-.040})for(int j=0;j<3;++j)body.add(civ::Oval,{e*(.12+.12*j),y+(y<floor+.2?.022:-.022),z+.006},{.006,.006,.004},iron);      // rivets
            body.add(civ::Cylinder,{0,floor+.30,z+.014},{.050,.006,.050},brass,{0,0,1},{0,1,0});body.add(civ::Cylinder,{0,floor+.30,z+.019},{.034,.005,.034},paint,{0,0,1},{0,1,0});}
        else if(make<.72){for(int i=0;i<9;++i)body.box({-.455+.1022*i,y0+.04,z-.007},{-.455+.1022*i+.090,y1-.04,z+.007+.002*(i%2)},q(300+i)<.86?paint:wood);}
        else{const double m=floor+.24;body.box({-.462,y0+.04,z-.006},{.462,m,z+.004},paint);body.box({-.462,m-.012,z-.014},{.462,m+.014,z+.014},wood);for(int i=0;i<8;++i)body.rod({-.41+.117*i,m,z},{-.41+.117*i,y1-.03,z},.006,iron);
            const double a=z+.02,c=z+.24,h=floor+.12;for(int i=0;i<6;++i)body.box({-.36+.132*i-.022,h-.010,a},{-.36+.132*i+.022,h,c},wood);for(double y:{h,h+.13})for(int e:{-1,1})body.rod({e*.40,y,a},{e*.40,y,c},.007,iron);for(double y:{h+.065,h+.13})body.rod({-.40,y,c},{.40,y,c},.007,iron);for(int i=0;i<5;++i)body.rod({-.40+.2*i,h,c},{-.40+.2*i,h+.13,c},.005,iron);
            if(q(320)<.7)crate({-.17,h,z+.13},.15,.16,.085);if(q(321)<.6)good(civ::goods::Basket,civ::Cylinder,{.20,h+.09,z+.13},{.10,.09,.10});}
    }
    // Seats for four, two and two facing each other, open on the right side with a step, a rail on the left; one long roof of sun plates on six posts.
    void benches(Skin paint,double back,double mid){
        const Skin wood{civ::Timber},iron{civ::Dark},brass{civ::Bronze},leather{civ::Hull,q(10)<.5?P{.115,.055,.028}:P{.05,.075,.065},{},.55};const double W=.55,s=floor+.45,mast=1.98+.08*q(4);
        body.box({-W+.02,floor-.03,-1.58},{W-.02,floor,mid},wood);body.box({-.42,floor-.03,back+.02},{.42,floor,-1.58},wood);
        const double hips[2]={-.88,-2.06};for(int k=0;k<2;++k){const double h=hips[k],f=k?1:-1;body.box({-W+.02,s-.040,h-.20},{W-.02,s-.014,h+.20},wood);body.box({-W+.04,s-.014,h-.18},{W-.04,s,h+.18},leather);
            const double knee=h+f*.185;body.box({-W+.03,floor,std::min(knee,knee-f*.02)},{W-.03,s-.04,std::max(knee,knee-f*.02)},paint);for(int j=0;j<3;++j)body.add(civ::Box,{0,s+.13+.13*j,h-f*(.215+.012*j)},{W-.04,.048,.010},wood,P{0,1,-f*.10});for(int e:{-1,1})body.rod({e*(W-.05),s-.02,h-f*.20},{e*(W-.05),s+.46,h-f*.255},.014,iron);
            for(int e:{-1,1})if(q(200+k*2+(e>0))<.72)seat.push_back({{e*.255,floor,h},k==0});}
        for(int e:{-1,1}){body.box({e*W-.010,floor-.02,back+.02},{e*W+.010,s+.02,-1.60},paint);body.rod({e*W,s+.03,back+.02},{e*W,s+.03,-1.60},.012,wood);}      // over the rear wheels
        body.box({-W-.010,floor-.02,-1.60},{-W+.010,s+.02,mid},paint);body.rod({-W,s+.03,-1.60},{-W,s+.03,mid},.012,wood);body.rod({-W,s+.24,-1.60},{-W,s+.24,mid},.010,brass);
        // the back: five painted boards with gaps, set behind an ash frame with a middle post, iron straps and a brass handle
        {const double y0=floor-.02,y1=s+.42,b=(y1-y0-.02)/5;for(int j=0;j<5;++j)body.box({-W+.02,y0+.01+b*j+.004,back+.018},{W-.02,y0+.01+b*(j+1)-.004,back+.034},paint);for(double x:{-W+.035,0.,W-.035})body.box({x-.024,y0,back},{x+.024,y1,back+.017},wood);for(double y:{y0+.022,y1-.022})for(int e:{-1,1})body.box({e*(W-.035)*.5-(W-.083)*.5,y-.020,back+.002},{e*(W-.035)*.5+(W-.083)*.5,y+.020,back+.017},wood);
        for(double y:{y0+.30,y1-.20})for(int e:{-1,1})body.box({e*(W-.13)-.075,y-.013,back+.011},{e*(W-.13)+.075,y+.013,back+.0175},iron);body.rod({-.13,y1-.10,back-.022},{.13,y1-.10,back-.022},.009,brass);for(int e:{-1,1})body.rod({e*.12,y1-.10,back-.022},{e*.12,y1-.10,back+.018},.006,brass);}
        body.rod({-W+.01,s+.43,back+.02},{W-.01,s+.43,back+.02},.013,wood);
        body.box({W-.06,.235,-1.52},{W+.02,.260,-1.12},wood);for(double z:{-1.48,-1.16})body.rod({W-.03,.25,z},{W-.05,floor-.02,z},.009,iron);                              // step
        const double z1=.46,z0=back-.04;for(int e:{-1,1}){for(double z:{.40,-.62,-1.62,back+.03})body.rod({e*(W-.03),z>0?floor+.30:floor,z},{e*(W-.03),mast-.01,z},.0135,iron);body.box({e*(W+.02)-.020,mast-.02,z0},{e*(W+.02)+.020,mast+.02,z1},wood);}
        for(int i=0;i<6;++i){const double z=z0+(z1-z0)*i/5;body.box({-W,mast-.012,z-.018},{W,mast+.016,z+.018},wood);}for(int j=0;j<8;++j)for(int i=0;i<4;++i)body.box({-W+2*W*i/4.+.005,mast+.024,z0+(z1-z0)*j/8+.005},{-W+2*W*(i+1)/4.-.005,mast+.031,z0+(z1-z0)*(j+1)/8-.005},{civ::Hull,{.018,.026,.045},{},.16});
        for(double z:{-1.62,-.62})for(int e:{-1,1})body.rod({e*(W-.03),mast-.16,z},{e*(W-.20),mast-.02,z},.007,iron);body.rod({W-.08,mast-.10,-1.60},{W-.08,mast-.10,-.64},.009,brass);for(double z:{-1.58,-1.12,-.66})body.rod({W-.08,mast-.10,z},{W-.08,mast-.02,z},.005,brass);      // rail to hold on to
        {Solid& shade=body.add(civ::Curve,{0,mast-.085,-1.45},{.095,.040,.095},paint,{0,1,0});const double k[8]={1,1,-.42,.06,0,0,.50,0};std::copy(k,k+8,shade.s);body.add(civ::Oval,{0,mast-.108,-1.45},{.024,.026,.024},{civ::Hull,{.7,.62,.45},g::even({1.,.60,.28})*(70*g::unit_),.4});body.rod({0,mast-.06,-1.45},{0,mast-.01,-1.45},.010,brass);}      // a small ball under an enamel shade; it lights the seats once moving lamps have their list
    }
    // A closed box: ash posts and rails, painted boards set back between them, two doors behind with long hinges, a hatch on the right side, a low roof of sun plates.
    void chest(double W,double y,double high,double z0,double z1,Skin paint){
        const Skin wood{civ::Timber},iron{civ::Dark},brass{civ::Bronze},under{civ::Hull,paint.paint*.8+P{.05,.045,.035}};const double L=z1-z0,top=y+high;const int n=3;
        for(int e:{-1,1}){for(int i=0;i<=n;++i){const double z=z0+.022+(L-.044)*i/n;body.box({e*W-.022,y,z-.022},{e*W+.022,top,z+.022},wood);}for(double h:{y+.022,y+high*.42,top-.022})body.box({e*W-.019,h-.022,z0},{e*W+.019,h+.022,z1},wood);
            for(int i=0;i<n;++i){const double a=z0+.044+(L-.044)*i/n,b=z0+(L-.044)*(i+1)/n;const int m=4;for(int j=0;j<m;++j){const double c=a+(b-a)*j/m,d=a+(b-a)*(j+1)/m-.004;body.box({e*(W-.004)-.007,y+.044,c},{e*(W-.004)+.007,y+high*.42-.022,d},paint);body.box({e*(W-.004)-.007,y+high*.42+.022,c},{e*(W-.004)+.007,top-.044,d},under);}}}
        body.box({-W,y,z1-.02},{W,top,z1},paint);for(int e:{-1,1}){body.box({e*.012+(e<0?-W+.03:0),y+.03,z0-.012},{e*.012+(e>0?W-.03:0),top-.03,z0+.012},paint);for(double h:{.20,.80}){body.box({e*(W*.52)-W*.44,y+high*h-.013,z0-.019},{e*(W*.52)+W*.44,y+high*h+.013,z0-.011},iron);}body.rod({e*(W-.006),y+high*.12,z0-.012},{e*(W-.006),y+high*.88,z0-.012},.008,iron);}
        body.rod({.045,y+high*.44,z0-.040},{.045,y+high*.60,z0-.040},.008,brass);for(double h:{.44,.60})body.rod({.045,y+high*h,z0-.040},{.045,y+high*h,z0-.008},.006,brass);body.box({-.03,y+high*.50-.012,z0-.026},{.03,y+high*.50+.012,z0-.014},brass);
        body.box({W+.004,y+high*.52,z0+L*.36},{W+.016,y+high*.86,z0+L*.64},paint);body.rod({W+.022,y+high*.56,z0+L*.5-.04},{W+.022,y+high*.56,z0+L*.5+.04},.006,brass);for(double z:{z0+L*.40,z0+L*.60})body.box({W+.012,y+high*.80,z-.012},{W+.021,y+high*.90,z+.012},iron);
        body.box({-W-.05,top,z0-.06},{W+.05,top+.024,z1+.02},wood);for(int i=0;i<4;++i)for(int j=0;j<4;++j)body.box({-W-.03+(2*W+.06)*i/4+.006,top+.030,z0-.04+(L+.04)*j/4+.006},{-W-.03+(2*W+.06)*(i+1)/4-.006,top+.037,z0-.04+(L+.04)*(j+1)/4-.006},{civ::Hull,{.018,.026,.045},{},.16});
        for(int e:{-1,1})body.rod({e*(W+.055),top+.012,z0-.06},{e*(W+.055),top+.012,z1+.02},.010,brass);
    }
    void motor(){
        r=.29;track=.47;const Skin wood{civ::Timber},iron{civ::Dark},brass{civ::Bronze};static const P paints[7]={{.055,.14,.13},{.23,.055,.035},{.30,.215,.07},{.075,.115,.20},{.13,.17,.075},{.36,.33,.26},{.20,.085,.045}};const P tint=paints[int(6.99*q(1))];const Skin paint{civ::Hull,tint};
        const double W=.56,deck=.56,back=kind==Shuttle?-2.40:-base-.62,mid=-.66;
        for(int e:{-1,1}){body.box({e*.33-.024,.43,back+.03},{e*.33+.024,.50,.36},wood);                                   // frame
            for(double z:{0.,-base}){for(int j=0;j<3;++j)body.box({e*.33-.022,.375+.010*j,z-.30+.075*j},{e*.33+.022,.383+.010*j,z+.30-.075*j},iron);body.box({e*.33-.030,.30,z-.035},{e*.33+.030,.376,z+.035},iron);for(int f:{-1,1})body.rod({e*.33,.375,z+f*.29},{e*.33,.44,z+f*.29},.010,iron);}}
        for(double z:{.32,-.55,-1.2,back+.06})body.box({-.40,.44,z-.03},{.40,.50,z+.03},wood);
        body.rod({-track+.03,r,-base},{track-.03,r,-base},.020,iron);body.box({-.38,r-.02,-.025},{.38,r+.02,.025},iron);       // axles
        body.box({-.20,.24,-1.10},{.20,.43,-.62},{civ::Hull,{.05,.052,.05}});for(int i=0;i<5;++i)body.box({-.205,.27+.028*i,-1.04},{.205,.278+.028*i,-.68},iron);body.rod({.06,r,-base+.02},{.06,.33,-1.10},.022,iron);body.add(civ::Cylinder,{.06,r,-base},{.075,.055,.075},iron,{1,0,0},{0,1,0});      // battery, shaft, gear
        if(kind==Shuttle)benches(paint,back,mid);else if(kind==Water)tank(W,deck,back,mid);else{body.box({-W,deck-.035,back},{W,deck,mid},wood);for(int e:{-1,1})body.box({e*W-.012,deck-.060,back-.01},{e*W+.012,deck+.004,mid},iron);                                                  // bed
        const double high=kind==Van?1.02+.10*q(2):.30+.16*q(2);if(kind==Van)chest(W,deck,high,back,mid-.02,paint);else{for(int e:{-1,1}){for(int i=0;i<4;++i){const double z=back+.05+(mid-back-.10)*i/3.;body.box({e*(W-.028)-.016,deck-.05,z-.022},{e*(W-.028)+.016,deck+high,z+.022},wood);}const int n=high>.38?3:2;for(int j=0;j<n;++j){const double y=deck+high*(j+.62)/n;body.box({e*(W-.052)-.009,y-.042,back+.02},{e*(W-.052)+.009,y+.042,mid-.02},wood);}}
        for(int j=0;j<2;++j){const double y=deck+high*(j+.6)/2;body.box({-W+.05,y-.05,back+.005},{W-.05,y+.05,back+.026},wood);}for(int e:{-1,1})body.rod({e*(W-.10),deck+.02,back-.012},{e*(W-.10),deck+high*.95,back-.012},.007,iron);}}
        body.box({-.50,floor-.03,-.64},{.50,floor,.40},wood);                                                              // where the feet are
        dash(paint,q(12));body.rod({-.51,floor+.53,.412},{.51,floor+.53,.412},.015,brass);for(int e:{-1,1})body.box({e*.50-.010,floor-.02,.10},{e*.50+.010,floor+.30,.41},paint);
        const double seat=floor+.435,hip=-.34;driver={q(3)<.5?0.:-.16,floor,hip};body.box({-.47,seat-.040,hip-.20},{.47,seat-.012,hip+.21},wood);body.box({-.45,seat-.014,hip-.17},{.45,seat,hip+.18},{civ::Hull,{.115,.055,.028},{},.55});      // bench with a leather cushion
        for(int e:{-1,1}){body.box({e*.44-.018,floor,hip-.18},{e*.44+.018,seat-.03,hip+.17},wood);body.rod({e*.42,seat,hip-.20},{e*.42,seat+.42,hip-.27},.015,iron);}for(int j=0;j<2;++j)body.add(civ::Box,{0,seat+.20+.15*j,hip-.236-.024*j},{.46,.050,.010},wood,{0,1,-.16});
        const P foot{driver.x,floor,.30},grip{driver.x,floor+.70,hip+.40};body.rod(foot,grip+P{0,-.03,.02},.016,iron);body.add(civ::Cylinder,foot+P{0,.02,0},{.04,.02,.04},brass);                         // steering post; its bar turns, see Vehicle
        const double mast=1.98+.08*q(4);const bool roof=kind==Van||(kind!=Shuttle&&q(5)<.62);
        if(roof){for(int e:{-1,1}){body.rod({e*.47,floor+.30,.40},{e*.47,mast-.05,.34},.014,iron);body.rod({e*.47,seat,hip-.24},{e*.47,mast,hip-.30},.014,iron);}
            const P a{0,mast-.05,.50},b{0,mast+.02,hip-.46};const P up=P{0,a.z-b.z,-(a.y-b.y)}.unit();const P c=(a+b)*.5+up*.012;const double half=(a-b).size()/2;for(int e:{-1,1})body.add(civ::Box,c+P{e*.54,0,0},{.020,.022,half},wood,up);for(int i=0;i<4;++i){const P z=a+(b-a)*(i/3.);body.add(civ::Box,z+up*.006,{.54,.014,.018},wood,up);}
            for(int j=0;j<3;++j)for(int i=0;i<4;++i)body.add(civ::Box,c+P{-.405+.27*i,0,0}+(b-a).unit()*((j-1)*half*.655)+up*.030,{.131,.004,half*.318},{civ::Hull,{.018,.026,.045},{},.16},up);}      // dark sun plates in a wooden frame
        else if(kind!=Shuttle)body.rod({.47,floor+.30,.40},{.47,1.42,.40},.012,iron);
        // Light: a shaded lamp ahead that shows the road, a small one for the load. By day they are out (my::day).
        const P front=roof||kind==Shuttle?P{0,mast-.21,.44}:P{.47,1.33,.47};lantern(front,{0,-.86,.51},150,paint);if(roof||kind==Shuttle)body.rod(front+P{0,.13,0},{0,mast-.05,.44},.006,iron);else body.rod({.47,1.46,.40},front+P{0,.13,0},.008,iron);
        tail({W-.10,deck-.095,back-.014});
        body.add(civ::Oval,{-.30,floor+.60,.41},{.040,.032,.040},brass);body.rod({-.30,floor+.53,.412},{-.30,floor+.58,.41},.007,iron);      // bell
        if(kind!=Van&&kind!=Shuttle&&kind!=Water)load(W-.09,deck,back+.05,mid-.05);spoked(10+2*int(2.99*q(7)),.039,{civ::Hull,{.030,.029,.027},{},.92},q(6)<.5?wood:paint,true);
    }
    void load(double W,double y,double z0,double z1){using namespace civ::goods;const double L=z1-z0;const int what=int(4.99*q(8));
        if(what==0){const What w[3]={Citrus,Apple,Plum};int s=1;for(int j=0;j<3;++j)for(int e:{-1,1}){const double z=z0+L*(j+.5)/3;if(q(40+s)<.86)fruit({e*W*.5,y+.002,z},W*.46,.22,L/6-.02,w[int(2.99*q(50+s))],s);if(q(60+s)<.35)fruit({e*W*.5+.01,y+.232,z},W*.44,.21,L/6-.03,w[int(2.99*q(70+s))],s+20);++s;}}
        if(what==1){for(int j=0;j<2;++j)for(int e:{-1,1})if(j||e>0||q(41)<.7)barrel({e*W*.51,y,z0+W*.50+.02+(W+.02)*j},W*.425,.56);crate({-W*.45,y,z1-.20},.20,.24,.17);good(Basket,civ::Cylinder,{W*.48,y+.13,z1-.20},{.17,.13,.17});}
        if(what==2){for(int j=0;j<4;++j)for(int e:{-1,0,1})if(q(80+j*3+e)<.88)can({e*(W-.15)*1.,y,z0+.15+(L-.30)*j/3.},.105+.008*q(90+j+e),.50,q(9)<.6?q(150+j*3+e)<.9:q(150+j*3+e)<.15);}
        if(what==3){for(int j=0;j<3;++j)for(int e:{-1,1}){const double R=.18+.02*q(100+j*2+e),h=.12+.07*q(110+j*2+e);const P c{e*W*.50,y+h,z0+.20+(L-.40)*j/2.};good(Basket,civ::Cylinder,c,{R,h,R});for(int i=0;i<7;++i){const double a=i*2.4+j,s=.030*std::sqrt(double(i))*2.0;good(j%2?Bread:Apple,civ::Oval,{c.x+s*sure::cos(a),y+2*h+.012,c.z+s*sure::sin(a)},j%2?P{.075,.040,.050}:P{.036,.033,.036});}}}
        if(what==4){for(int i=0;i<13;++i){const double x=-W+.07+(2*W-.14)*(i%5)/4.+.02*(q(120+i)-.5),h=y+.03+.055*(i/5);body.box({x-.055,h-.024,z0+.01-.30*q(130+i)},{x+.055,h+.024,z1-.06*q(140+i)},{civ::Timber});}for(double z:{z0+L*.3,z0+L*.75})body.box({-W-.01,y+.165,z-.018},{W+.01,y+.172,z+.018},{civ::Dark});}
    }
};
inline std::shared_ptr<const Model> model(int kind,unsigned seed){static std::mutex one;static std::map<std::pair<int,unsigned>,std::shared_ptr<const Model>> made;std::lock_guard<std::mutex> hold(one);auto& m=made[{kind,seed}];if(!m)m=std::make_shared<const Model>(kind,seed);return m;}
// ---- one vehicle at one time
struct Vehicle:Form,g::Own {
    int number=-1;                                                     // which vehicle of the fleet
    std::shared_ptr<const Model> m;Pose q;std::shared_ptr<const Form> who;struct Rider {std::shared_ptr<const Form> f;P at;double turn;P in(P d)const{return {d.x*turn,d.y,d.z*turn};}};std::vector<Rider> rider;double steerBar=0;g::Body bar;struct Wheel {P c,x,y,z;};std::vector<Wheel> wheel;P low,high;      // low, high: box in its own axes, turned with it; lo, hi stand square to the town and are up to twice as large
   
    static P turned(P d,const P& x,const P& y,const P& z){return {d.dot(x),d.dot(y),d.dot(z)};}
    P in(P d)const{return turned(d,q.right,q.up,q.ahead);}P out(P d)const{return q.right*d.x+q.up*d.y+q.ahead*d.z;}
    Vehicle(std::shared_ptr<const Model> m_,const Pose& p,unsigned seed,double time):m(std::move(m_)),q(p){
        const Model& k=*m;wheel.resize(k.kind==Hand?2:k.kind==Sledge?0:4);for(int i=0;i<int(wheel.size());++i){const bool front=i<2;const double e=i%2?1:-1,x=e*k.track;double turn=0,way=q.rear-x*q.rearTurn;if(front&&k.kind==Hand)way=q.front-x*q.frontTurn;else if(front){turn=sure::atan2(k.base*sure::sin(q.steer),k.base*sure::cos(q.steer)-x*sure::sin(q.steer));way=q.front-x*q.frontTurn;}
            const double a=std::fmod(way/k.r,2*M_PI),c=sure::cos(a),s=sure::sin(a),ct=sure::cos(turn),st=sure::sin(turn);const P side{ct,0,-st},ahead{st,0,ct};wheel[size_t(i)]={{x,k.r-q.bob,front?0:-k.base},side,P{0,c,0}+ahead*s,ahead*c-P{0,s,0}};}      // rolling ahead: the top goes ahead
        if(k.kind!=Hand&&k.kind!=Sledge){
        // The driver holds the bar with both hands; it turns with the wheels, half as far.
        steerBar=std::clamp(q.steer*.5,-.45,.45);const double c=sure::cos(steerBar),s=sure::sin(steerBar);const P hub=k.driver+P{0,.70,.40};bar.id=k.id+5;bar.rod(hub-P{c,0,-s}*.24,hub+P{c,0,-s}*.24,.0125,{civ::Dark});for(int e:{-1,1})bar.rod(hub+P{c,0,-s}*(e*.13),hub+P{c,0,-s}*(e*.25),.0165,{civ::Timber});bar.add(civ::Oval,hub,{.026,.022,.026},{civ::Bronze});bar.close();
        civ::life::Cabin b;b.back=.10f;b.feet=.56f;b.look={float(-6*sure::tan(q.view)),1.05f,-6};for(int i=0;i<2;++i){const double e=i?-1:1;auto& h=i?b.left:b.right;h.on=true;h.side=float(.19*c);h.up=.70f;h.ahead=float(.40-e*.19*s);h.r=.0165f;h.axis={float(c),0,float(e*0+s)};}
              // twelve drivers: a face takes half a second to make
        who=civ::life::passing(civ::life::pilot((seed%12u)*7919u+11u,civ::life::street(),time,b));}
        for(size_t i=0;i<k.seat.size();++i)rider.push_back({civ::life::passing(civ::life::bencher(((seed+unsigned(i)*5u)%12u)*6101u+29u,civ::life::street(),time+17.*double(i),.45f)),k.seat[i].at,k.seat[i].back?-1.:1.});
        P a=k.body.lo,z=k.body.hi;const auto grow=[&](P l,P h){a={std::min(a.x,l.x),std::min(a.y,l.y),std::min(a.z,l.z)};z={std::max(z.x,h.x),std::max(z.y,h.y),std::max(z.z,h.z)};};if(who){grow(k.driver+who->lo,k.driver+who->hi);grow(bar.lo,bar.hi);}for(const Rider& w:rider){const P l=w.in(w.f->lo),h=w.in(w.f->hi);grow(w.at+P{std::min(l.x,h.x),l.y,std::min(l.z,h.z)},w.at+P{std::max(l.x,h.x),h.y,std::max(l.z,h.z)});}grow({-k.track-.12,-.02,-k.base-k.r},{k.track+.12,2*k.r,k.r+.02});
        low=a;high=z;lo={1e9,1e9,1e9};hi=lo*-1.;for(int i=0;i<8;++i){const P c_=q.at+out({i&1?z.x:a.x,i&2?z.y:a.y,i&4?z.z:a.z});lo={std::min(lo.x,c_.x),std::min(lo.y,c_.y),std::min(lo.z,c_.z)};hi={std::max(hi.x,c_.x),std::max(hi.y,c_.y),std::max(hi.z,c_.z)};}}
    static bool ball(P o,P d,double R,double from,double far){const double b=-o.dot(d);const P e=o+d*b;return e.dot(e)<R*R&&b+R>from&&b-R<far;}
    static bool boxed(P o,P d,P l,P h,double from,double far){const double a[3]={o.x,o.y,o.z},b[3]={d.x,d.y,d.z},u[3]={l.x,l.y,l.z},v[3]={h.x,h.y,h.z};for(int i=0;i<3;++i){if(std::abs(b[i])<1e-12){if(a[i]<u[i]||a[i]>v[i])return false;continue;}const double p=(u[i]-a[i])/b[i],r=(v[i]-a[i])/b[i];from=std::max(from,std::min(p,r));far=std::min(far,std::max(p,r));}return from<=far;}
    bool trace(P O,P D,double from,double far,double pixel,FormHit& h)const override{
        const P o=in(O-q.at),d=in(D);if(!boxed(o,d,low,high,from,far))return false;double end=far;bool any=false;g::Shine s;int i=-1;const auto give=[&](const g::Shine& e){h=FormHit{};h.t=e.t;h.flat=e.flat;h.normal=e.normal;h.colour=e.colour;h.glow=e.glow;h.rough=e.rough;h.metal=e.metal;end=e.t;any=true;};
        static const civ::Weather air{.45,.42,.5,.35,{.43,.335,.235}};
        if(m->body.trace(o,d,from,end,pixel,s,i)){give(s);if(m->thing[size_t(i)]>=0){const auto f=civ::goods::surface(civ::goods::What(m->thing[size_t(i)]),m->body.solid[size_t(i)],o+d*s.t,s.flat,s.t*pixel/std::max(.15,std::abs(s.flat.dot(d))),m->id*31u+unsigned(i),air);h.normal=f.normal;h.colour=f.colour;h.rough=f.rough;h.metal=0;}}
        if(who&&boxed(o,d,bar.lo,bar.hi,from,end)&&bar.trace(o,d,from,end,pixel,s,i))give(s);
        for(const Wheel& w:wheel){const P c=o-w.c;if(!ball(c,d,m->r+.02,from,end))continue;if(m->wheel.trace(turned(c,w.x,w.y,w.z),turned(d,w.x,w.y,w.z),from,end,pixel,s,i)){give(s);h.flat=w.x*s.flat.x+w.y*s.flat.y+w.z*s.flat.z;h.normal=w.x*s.normal.x+w.y*s.normal.y+w.z*s.normal.z;}}
        if(who){const P c=o-m->driver;FormHit e;if(boxed(c,d,who->lo,who->hi,from,end)&&who->trace(c,d,from,end,pixel,e)){h=e;end=e.t;any=true;}}
        for(const Rider& w:rider){const P c=w.in(o-w.at),v=w.in(d);FormHit e;if(boxed(c,v,w.f->lo,w.f->hi,from,end)&&w.f->trace(c,v,from,end,pixel,e)){e.flat=w.in(e.flat);e.normal=w.in(e.normal);h=e;end=e.t;any=true;}}
        if(any){h.flat=out(h.flat);h.normal=out(h.normal);}return any;}
    bool blocks(P O,P D,double from,double far,double pixel)const override{
        const P o=in(O-q.at),d=in(D);if(!boxed(o,d,low,high,from,far))return false;civ::Hit h;h.t=far;if(m->body.tree->trace(o,d,from,h,true))return true;for(const Wheel& w:wheel){const P c=o-w.c;civ::Hit e;e.t=far;if(ball(c,d,m->r+.02,from,far)&&m->wheel.tree->trace(turned(c,w.x,w.y,w.z),turned(d,w.x,w.y,w.z),from,e,true))return true;}
        for(const Rider& w:rider){const P c=w.in(o-w.at),v=w.in(d);if(boxed(c,v,w.f->lo,w.f->hi,from,far)&&w.f->blocks(c,v,from,far,pixel))return true;}
        if(!who)return false;const P c=o-m->driver;return boxed(c,d,who->lo,who->hi,from,far)&&who->blocks(c,d,from,far,pixel);}
};
// With light of its own on the road: PERI_CIV_CARTLAMPS=1. Off until moving lamps have a list of their own (interface v12): today one lamp that moves makes the renderer sort ALL lamps again in every picture.
struct Lit final:Vehicle,glow::Bright {using Vehicle::Vehicle;std::vector<g::Spot> spots()const override{std::vector<g::Spot> s=m->lamp;for(g::Spot& l:s){l.at=q.at+out(l.at);l.aim=out(l.aim);}return s;}};
inline bool lamps(){static const bool on=[]{const char* v=std::getenv("PERI_CIV_CARTLAMPS");return v&&*v=='1';}();return on;}
// The vehicle for one person's eye, or nothing if it need not give way.
inline std::shared_ptr<const Form> makeFor(unsigned i,double time,P who){const Fleet* f=fleet();if(!f||i>=f->cart.size())return {};Pose q=f->pose(i,time);if(!giveWay(*f,i,time,who,q))return {};const Cart& c=f->cart[i];const auto m=model(c.kind,c.seed);std::shared_ptr<Vehicle> v;if(lamps())v=std::make_shared<Lit>(m,q,c.seed,time);else v=std::make_shared<Vehicle>(m,q,c.seed,time);v->number=int(i);return v;}
inline std::shared_ptr<const Form> make(unsigned i,double time){const Fleet* f=fleet();if(!f||i>=f->cart.size())return std::make_shared<my::Nothing>();const Cart& c=f->cart[i];const auto m=model(c.kind,c.seed);std::shared_ptr<Vehicle> v;if(lamps())v=std::make_shared<Lit>(m,f->pose(i,time),c.seed,time);else v=std::make_shared<Vehicle>(m,f->pose(i,time),c.seed,time);v->number=int(i);return v;}
}
