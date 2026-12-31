// One town as it is drawn, asked with rays: what stands on the ground, what floats, what is buried. Compiled together with the town's own unit, so nothing here knows how it is built.
//   town build                        builds the town once, for what it tells about itself
//   town ground <POINTS               the height of the live ground at every `x y z` of the town, one a line
//   town terraces                     dry walls and strips of soil on the steep free ground beside the houses, terraces.hpp: middle of the wall x z, its direction, half length, depth, foot, level of the soil, 1 beside a house. Before them the stone that landing pads, houses and doors lack: middle x z, direction, half sizes, foot, level. Then the ground it asked for
//   town boxes TREE <BOXES            level bodies, one a line, as a tree for the walls
//   town feet <FLOORS                 how the floors for feet, one a line as in a paving, stand on the live ground: m2 in all, m2 under the ground, m2 with nothing drawn there, m2 steeper than 35 degrees, metres of edge over a drop of 1 to 8 m without a wall
//   town measure OUT STEP [WALKS]     columns every STEP metres; OUT.txt gets the numbers, OUT.list the worst places in metres of the town
// WALKS has one floor for feet a line: kind x0 y0 z0 x1 y1 z1 wide    kind: street, stair, deck
#include <cmath>
#include <cstdio>
#include <mutex>
#include <set>
#include <utility>
namespace seat {      // the squares of 64 m in which a town asks for its ground
inline std::mutex askLock;inline std::set<std::pair<int,int>> askSquares;
inline void asked(double x,double z){thread_local std::pair<int,int> last{1<<30,0};const std::pair<int,int> q{int(std::floor(x/64)),int(std::floor(z/64))};if(q==last)return;last=q;const std::lock_guard<std::mutex> hold(askLock);askSquares.insert(q);}
}
#define SEAT_ASKED(x,z) asked(x,z)
#include UNIT
#include "seat.hpp"
#include "terraces.hpp"
#include <thread>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <array>
#include <map>
namespace civcity {
double landHeight(int body,double x,double y,double z);
namespace seat {
static const double Radius[5]={10e6,16e6,1.42e6,14e6,11e6};
struct Frame {
    double o[3],e[3],u[3],n[3];int body;
    explicit Frame(const char* file,int b):body(b){std::ifstream f(file);std::string line;while(std::getline(f,line)){std::istringstream s(line);std::string k;s>>k;if(k=="origin")s>>o[0]>>o[1]>>o[2];if(k=="axes"){for(double& v:e)s>>v;for(double& v:u)s>>v;for(double& v:n)s>>v;break;}}}
    // Height of the live ground in the town's flat frame. guess: a height near by.
    double ground(double x,double z,double y=0)const{for(int k=0;k<3;++k){double p[3],l=0,up=0;for(int i=0;i<3;++i){p[i]=o[i]+e[i]*x+u[i]*y+n[i]*z;l+=p[i]*p[i];}l=std::sqrt(l);for(int i=0;i<3;++i)up+=p[i]/l*u[i];const double d=Radius[body]+landHeight(body,p[0],p[1],p[2])-l;y+=d/up;if(std::abs(d)<.002)break;}return y;}
};
struct Town {
    const Place& p;std::vector<Posed> big;std::vector<P> people;Box3 box;
    Town():p(place()){
        box=p.box;for(const auto& w:p.wishes){auto f=w.make(w.seed,0);if(!f)continue;const P s=f->hi-f->lo;if(std::max({s.x,s.y,s.z})<6){people.push_back(w.at);continue;}Posed q{std::move(f),w.at,std::cos(w.spin),std::sin(w.spin)};const Box3 b=Crowd::around(q);if(std::max(s.x,s.z)<9000&&s.y<3000){box.add(b.lo,b.hi);big.push_back(std::move(q));}}
    }
    double ray(P o,P d,double far)const{Found h;h.t=far;double t=far;if(p.trace(o,d,1e-4,h)&&h.t<far)t=h.t;
        for(const Posed& q:big){const P a=q.into(o-q.at),b=q.into(d);if(!q.near(a,b,1e-4,t))continue;FormHit f;if(q.form->trace(a,b,1e-4,t,0,f)&&f.t<t)t=f.t;}return t;}
};
struct Span {float lo,hi;int id;};
template<class Use> static void rows(int n,Use use){std::atomic<int> next{0};std::vector<std::thread> all;for(unsigned k=0;k<std::max(1u,std::thread::hardware_concurrency());++k)all.emplace_back([&]{for(int j;(j=next++)<n;)use(j);});for(auto& t:all)t.join();}
struct Walk {std::string kind;P a,b;double wide;};
static int measure(const char* out,double step,const char* walks){
    const Town t;const Frame f(std::getenv("PERI_CIV_PLACE"),number("PERI_CIV_BODY",0));const double G=std::max(2.,step*2);
    const double x0=std::floor(t.box.lo.x)-10,z0=std::floor(t.box.lo.z)-10;const int gx=int((t.box.hi.x-x0+20)/G)+2,gz=int((t.box.hi.z-z0+20)/G)+2,nx=int((gx-1)*G/step),nz=int((gz-1)*G/step);
    std::fprintf(stderr,"seat: box %.0f %.0f %.0f to %.0f %.0f %.0f, %d by %d columns, %zu forms, %zu people\n",t.box.lo.x,t.box.lo.y,t.box.lo.z,t.box.hi.x,t.box.hi.y,t.box.hi.z,nx,nz,t.big.size(),t.people.size());
    std::vector<float> g(size_t(gx)*gz);
    rows(gz,[&](int j){double y=0;for(int i=0;i<gx;++i)g[size_t(j)*gx+i]=float(y=f.ground(x0+i*G,z0+j*G,y));});
    const auto land=[&](double x,double z){const double a=std::clamp((x-x0)/G,0.,gx-1.001),b=std::clamp((z-z0)/G,0.,gz-1.001);const int i=int(a),j=int(b);const float* q=&g[size_t(j)*gx+i];const double u=a-i,v=b-j;return (q[0]*(1-u)+q[1]*u)*(1-v)+(q[gx]*(1-u)+q[gx+1]*u)*v;};
    // Columns: solid from an underside to the next top. A ray only sees what it enters, so undersides come from below and tops from above.
    std::vector<std::vector<Span>> c(size_t(nx)*nz);const double low=t.box.lo.y-1,high=t.box.hi.y+1;
    rows(nz,[&](int j){for(int i=0;i<nx;++i){
        const double x=x0+(i+.5)*step+.013,z=z0+(j+.5)*step+.017;std::vector<double> e,h;double y=low;for(int k=0;k<200;++k){const double d=t.ray({x,y,z},{0,1,0},high-y);if(d>=high-y)break;y+=d;e.push_back(y);y+=.01;}if(e.empty())continue;
        y=high;for(int k=0;k<200;++k){const double d=t.ray({x,y,z},{0,-1,0},y-low);if(d>=y-low)break;y-=d;h.push_back(y);y-=.01;}std::sort(h.begin(),h.end());
        auto& s=c[size_t(j)*nx+i];size_t b=0;for(size_t a=0;a<e.size();++a){while(b<h.size()&&h[b]<e[a]+.0005)++b;const double top=b<h.size()?h[b]:e[a]+.05;if(!s.empty()&&e[a]<=s.back().hi+.06)s.back().hi=std::max(s.back().hi,float(top));else s.push_back({float(e[a]),float(top),-1});}
    }});
    // What touches in neighbouring columns is one body; what touches the ground carries it.
    std::vector<int> up;const auto root=[&](int a){while(up[size_t(a)]!=a)a=up[size_t(a)]=up[size_t(up[size_t(a)])];return a;};for(auto& s:c)for(Span& q:s){q.id=int(up.size());up.push_back(q.id);}
    const auto join=[&](const std::vector<Span>& a,const std::vector<Span>& b){for(const Span& p:a)for(const Span& q:b)if(p.lo<q.hi+.3&&q.lo<p.hi+.3){const int r=root(p.id),s=root(q.id);if(r!=s)up[size_t(std::max(r,s))]=std::min(r,s);}};
    for(int j=0;j<nz;++j)for(int i=0;i<nx;++i){const auto& a=c[size_t(j)*nx+i];if(a.empty())continue;if(i+1<nx)join(a,c[size_t(j)*nx+i+1]);if(j+1<nz){join(a,c[size_t(j+1)*nx+i]);if(i+1<nx)join(a,c[size_t(j+1)*nx+i+1]);if(i)join(a,c[size_t(j+1)*nx+i-1]);}}
    struct Body {double gap=1e9,area=0,x=0,z=0,lo=1e9,hi=-1e9;};std::map<int,Body> body;
    struct Worst {double v,x,y,z;};std::vector<Worst> floating;double solid=0,air=0;
    for(int j=0;j<nz;++j)for(int i=0;i<nx;++i)for(const Span& q:c[size_t(j)*nx+i]){const double x=x0+(i+.5)*step,z=z0+(j+.5)*step,d=q.lo-land(x,z);Body& b=body[root(q.id)];b.area+=step*step;if(d<b.gap)b.gap=d,b.x=x,b.z=z;b.lo=std::min(b.lo,double(q.lo));b.hi=std::max(b.hi,double(q.hi));}
    for(const auto& [k,b]:body){if(b.gap>.15&&b.area>=4&&b.hi-b.lo>.3){floating.push_back({b.gap,b.x,b.lo,b.z});air+=b.area;}else solid+=b.area;}
    std::sort(floating.begin(),floating.end(),[](const Worst& a,const Worst& b){return a.v>b.v;});
    // Feet of people: the floor under them, or the ground, against where they stand.
    std::vector<Worst> feet;for(const P& q:t.people){const double y=q.y+.6,d=t.ray({q.x,y,q.z},{0,-1,0},50),g_=f.ground(q.x,q.z,q.y),floor=std::max(y-d,g_);feet.push_back({q.y-floor,q.x,q.y,q.z});}
    std::sort(feet.begin(),feet.end(),[](const Worst& a,const Worst& b){return std::abs(a.v)>std::abs(b.v);});
    // Floors for feet: how steep, how deep under the ground, how far over it without anything below.
    std::vector<Walk> w;if(walks){std::ifstream s(walks);Walk q;while(s>>q.kind>>q.a.x>>q.a.y>>q.a.z>>q.b.x>>q.b.y>>q.b.z>>q.wide)w.push_back(q);}
    std::vector<Worst> steep,buried;double metres=0,under=0;for(const Walk& q:w){const P d=q.b-q.a;const double l=std::hypot(d.x,d.z);if(l<.5)continue;if(q.kind=="street")steep.push_back({std::abs(d.y)/l,q.a.x,q.a.y,q.a.z});const P s{-d.z/l,0,d.x/l};const int n=std::max(1,int(l/2));for(int i=0;i<=n;++i){metres+=l/(n+1);double most=-1e9;P at;for(double o:{-.4,0.,.4}){const P p=q.a+d*(double(i)/n)+s*(o*q.wide);const double b=f.ground(p.x,p.z,p.y)-p.y;if(b>most)most=b,at=p;}if(most>.1){buried.push_back({most,at.x,at.y,at.z});under+=l/(n+1);}}}
    const auto down=[](const Worst& a,const Worst& b){return a.v>b.v;};std::sort(steep.begin(),steep.end(),down);std::sort(buried.begin(),buried.end(),down);
    feet.erase(std::remove_if(feet.begin(),feet.end(),[](const Worst& q){return std::abs(q.v+.48)<.03;}),feet.end());      // a bench is .48 high, who sits on it is no fault
    size_t off=0;for(const Worst& q:feet)off+=std::abs(q.v)>.12;
    std::FILE* o=std::fopen((std::string(out)+".txt").c_str(),"w");std::fprintf(o,"floating_bodies %zu\nfloating_area_m2 %.0f\nstanding_area_m2 %.0f\nlargest_gap_m %.2f\nfloors_m %.0f\nburied_floors_m %.0f\ndeepest_buried_floor_m %.2f\nsteepest_street %.3f\npeople %zu\npeople_off_floor %zu\nperson_farthest_off_m %.2f\n",floating.size(),air,solid,floating.empty()?0:floating[0].v,metres,under,buried.empty()?0:buried[0].v,steep.empty()?0:steep[0].v,feet.size(),off,feet.empty()?0:feet[0].v);std::fclose(o);
    o=std::fopen((std::string(out)+".list").c_str(),"w");const auto tell=[&](const char* k,const std::vector<Worst>& l){for(size_t i=0;i<std::min<size_t>(l.size(),200);++i)std::fprintf(o,"%s %.2f at %.1f %.1f %.1f\n",k,l[i].v,l[i].x,l[i].y,l[i].z);};tell("floating",floating);tell("buried",buried);tell("steep",steep);tell("person",feet);std::fclose(o);return 0;
}
template<class Q> static auto nodes(const Q& q,int)->decltype((q.two)){return q.two;}      // the kits of the towns call it by two names
template<class Q> static auto nodes(const Q& q,long)->decltype((q.node)){return q.node;}
// The finished bodies of the town as one tree, for the walls that `seat` writes. Towns of one single form write theirs themselves.
template<class Trees> static void tree(const Trees& all,int whole,const char* file){
    std::FILE* o=nullptr;const auto put=[&](const auto& v){const size_t n=v.size(),one=sizeof v[0];std::fwrite(&n,8,1,o);std::fwrite(&one,8,1,o);if(n)std::fwrite(v.data(),one,n,o);};
    // Only what the town uses, every part after the parts it is made of.
    std::vector<int> as(all.size(),-1),in;const auto take=[&](auto& self,int i)->void{if(as[size_t(i)]>=0)return;for(const auto& c:all[size_t(i)].copy)self(self,c.part);as[size_t(i)]=int(in.size());in.push_back(i);};take(take,whole);o=std::fopen(file,"wb");if(!o)return;
    const size_t n=in.size(),root=n-1;std::fwrite("RIMTREE1",8,1,o);std::fwrite(&n,8,1,o);std::fwrite(&root,8,1,o);
    for(int i:in){const auto& q=all[size_t(i)];auto copy=q.copy;for(auto& c:copy)c.part=as[size_t(c.part)];put(q.solid);put(copy);put(nodes(q,0));put(q.order);std::fwrite(&q.box,sizeof q.box,1,o);}std::fclose(o);}
// The same for level bodies that somebody lists: middle x z, direction of the long side, half sizes, foot, top. Every 48 m a part of its own, so that each has a tight box.
static void boxes(const char* file){
    std::map<std::pair<int,int>,std::vector<Solid>> in;double x,z,ax,az,hx,hz,low,top;while(std::scanf("%lf %lf %lf %lf %lf %lf %lf %lf",&x,&z,&ax,&az,&hx,&hz,&low,&top)==8){Solid s;s.kind=Box;s.mat=0;s.c={x,(low+top)/2,z};s.u={ax,0,az};s.v={0,1,0};s.w=s.u.cross(s.v);s.h={hx,(top-low)/2,hz};in[{int(std::floor(x/48)),int(std::floor(z/48))}].push_back(s);}
    auto f=place().kit.lib.f;f.part.clear();typename decltype(f.part)::value_type whole;for(auto& [k,v]:in){typename decltype(f.part)::value_type q;q.solid=std::move(v);typename decltype(q.copy)::value_type c;c.part=f.add(std::move(q));c.u={1,0,0};c.v={0,1,0};c.w={0,0,1};whole.copy.push_back(c);}
    const int root=f.add(std::move(whole));tree(f.part,root,file);}
// Snow lies over the measured ground: a floor for every metre where it is deep enough to stand on, turned to its slope.
static void drifts(const Town& t){
    const auto make=maker("snow");if(!make)return;const Frame f(std::getenv("PERI_CIV_PLACE"),number("PERI_CIV_BODY",0));
    for(const auto& w:t.p.wishes)if(w.make==make){const auto form=w.make(w.seed,0);const int x0=int(std::floor(form->lo.x)),z0=int(std::floor(form->lo.z)),nx=int(form->hi.x)-x0,nz=int(form->hi.z)-z0;std::vector<std::string> told(static_cast<size_t>(nz));
        rows(nz,[&](int j){double y=0;for(int i=0;i<nx;++i){const double x=x0+i+.5,z=z0+j+.5;y=f.ground(x,z,y);const auto top=[&](double a,double b){FormHit h;return form->trace(P{a,y+3,b}-w.at,{0,-1,0},1e-4,5,0,h)?y+3-h.t:y;};
            const double m=top(x,z);if(m-y<.12)continue;double gx=(top(x+.4,z)-top(x-.4,z))/.8,gz=(top(x,z+.4)-top(x,z-.4))/.8,s=std::hypot(gx,gz);if(s>1)continue;if(s<1e-3)gx=1,gz=0,s=0;const double l=std::hypot(gx,gz);char line[160];std::snprintf(line,sizeof line,"STAND %.2f %.3f %.2f %.4f %.4f .6 .6 %.4f\n",x,m,z,gx/l,gz/l,s);told[size_t(j)]+=line;}});
        for(const auto& q:told)std::fputs(q.c_str(),stderr);}
}
// Level blocks of stone that the town lacks where it meets the ground. low, top: foot and level
struct Block {double x,z,ax,az,hx,hz,low,top;};
struct Stones {
    const Town& t;const ::seat::File& f;double high,low;std::vector<Block> made;std::map<std::pair<int,int>,std::vector<int>> in;std::mutex lock;
    explicit Stones(const Town& t_):t(t_),f(::seat::file()),high(t_.p.box.hi.y+1),low(t_.p.box.lo.y-1){}
    double under(double x,double y,double z)const{return y-t.ray({x,y,z},{0,-1,0},y-low);}      // what the town has under a point; `low` and less: nothing
    void put(const std::vector<Block>& all){const std::lock_guard<std::mutex> hold(lock);for(const Block& q:all){const double r=std::hypot(q.hx,q.hz);for(int j=int(std::floor((q.z-r)/8));j<=int(std::floor((q.z+r)/8));++j)for(int i=int(std::floor((q.x-r)/8));i<=int(std::floor((q.x+r)/8));++i)in[{i,j}].push_back(int(made.size()));made.push_back(q);}}
    bool built(double x,double z)const{if(const auto c=in.find({int(std::floor(x/8)),int(std::floor(z/8))});c!=in.end())for(int k:c->second){const Block& q=made[size_t(k)];const double u=(x-q.x)*q.ax+(z-q.z)*q.az,v=-(x-q.x)*q.az+(z-q.z)*q.ax;if(std::abs(u)<q.hx+.4&&std::abs(v)<q.hz+.4)return true;}return under(x,high,z)>low;}
    // Where craft land there is a level floor, as wide as the houses and streets round it leave room, up to 18 m, with walls down to the ground. air/flights.tab says where, with z to the south, and `chart` in lanes.tab how that lies in the town.
    void pads(){std::string line;double mx=0,mz=0,round=0;{std::ifstream s("air/lanes.tab");while(std::getline(s,line))if(std::sscanf(line.c_str(),"chart %lf %lf %lf",&mx,&mz,&round)==3)break;}std::ifstream s("air/flights.tab");int all=0,with=0;while(std::getline(s,line)){double x,y,z,turn;if(std::sscanf(line.c_str(),"pad %lf %lf %lf %lf",&x,&y,&z,&turn)!=4)continue;++all;x-=mx;z=mz-z;y-=(x*x+z*z)*round;if(std::abs(under(x,y+1,z)-y)<.3){++with;continue;}const double ax=std::sin(turn),az=-std::cos(turn);double half=0,lo=1e9,hi=-1e9;
        for(double r=0;r<=9;r+=.5){bool free=true;double a=lo,b=hi;for(double u=-r;free&&u<=r;u+=.5)for(double v=-r;free&&v<=r;v+=.5){if(std::max(std::abs(u),std::abs(v))<r-.1)continue;const double px=x+ax*u-az*v,pz=z+az*u+ax*v,g=f.at(px,pz);free=g<y+.3&&under(px,y+8,pz)<=std::max(low,g);a=std::min(a,g);b=std::max(b,g);}if(!free)break;half=r;lo=a;hi=b;}
        if(half>=3)put({{x,z,ax,az,half,half,lo-.5,y}}),++with;else std::fprintf(stderr,"seat: no room for a pad at %.1f %.1f %.1f, the ground %.1f under it\n",x,y,z,y-f.at(x,z));}
        if(all)std::fprintf(stderr,"seat: %d of %d pads have a floor\n",with,all);}
    // A house has its foot on the ground all round: what hangs over a slope gets a foundation. A door has a step, or stairs along the wall when it lies higher.
    void houses(){struct House {double x,y,z,spin,w,d,foot;};std::vector<House> all;{std::ifstream s(std::getenv("PERI_CIV_PLACE"));std::string line;House h;while(std::getline(s,line))if(std::sscanf(line.c_str(),"house %lf %lf %lf %lf %lf %lf %lf",&h.x,&h.y,&h.z,&h.spin,&h.w,&h.d,&h.foot)==7)all.push_back(h);}
        std::vector<std::vector<Block>> own(all.size());std::atomic<int> feet{0},steps{0},closed{0};rows(int(all.size()),[&](int k){const House& h=all[size_t(k)];const double ax=std::cos(h.spin),az=-std::sin(h.spin);auto& out=own[size_t(k)];const auto at=[&](double u,double v){return std::pair{h.x+ax*u-az*v,h.z+az*u+ax*v};};
            double most=0,lo=1e9;bool street=false;for(int i=-2;i<=2;++i)for(int j=-2;j<=2;++j){const auto [x,z]=at(i*.24*h.w,j*.24*h.d);const double g=f.at(x,z),b=under(x,h.foot-.05,z),s=std::max(g,b);street|=b>g+.3&&b<h.foot-1.8;most=std::max(most,h.foot-s);lo=std::min(lo,g);}
            if(most>.15&&!street)out.push_back({h.x,h.z,ax,az,h.w/2-.02,h.d/2-.02,lo-.5,h.foot+.05}),++feet;
            const auto floor=[&](double x,double z,double y){return std::max(f.at(x,z),under(x,y,z));};const double front=-h.d/2-.65;const auto [dx,dz]=at(0,front-.3);const double drop=h.y-floor(dx,dz,h.y+.5);if(drop<.25)return;if(drop>5){++closed;return;}
            const auto empty=[&](double u,double y){for(double v:{-.45,.45}){const auto [x,z]=at(u,front+v);if(under(x,y+2.1,z)>y+.05||f.at(x,z)>y+.05)return false;}return true;};
            for(int side:{1,-1}){std::vector<Block> now;const auto [px,pz]=at(0,front);now.push_back({px,pz,ax,az,.8,.65,floor(px,pz,h.y-.05)-.3,h.y});bool good=empty(0,h.y),down=false;
                for(int n=1;good&&n<34;++n){const double y=h.y-.17*n,u=side*(.8+.3*n-.15);const auto [x,z]=at(u,front);const double g=floor(x,z,y+.1);if(g>=y-.03){down=true;break;}good=empty(u,y);now.push_back({x,z,ax,az,.15,.6,g-.3,y});}
                if(good&&down){out.insert(out.end(),now.begin(),now.end());++steps;return;}}
            ++closed;});
        for(const auto& o:own)put(o);if(!all.empty())std::fprintf(stderr,"seat: %zu houses, %d get a foundation, %d a way to the door, %d doors have no room for one\n",all.size(),feet.load(),steps.load(),closed.load());}
};
static void terraces(){
    const Town t;const Box3 b=t.p.box;Stones s(t);s.pads();s.houses();for(const Block& q:s.made)std::printf("BLOCK %.3f %.3f %.5f %.5f %.3f %.3f %.3f %.3f\n",q.x,q.z,q.ax,q.az,q.hx,q.hz,q.low,q.top);
    for(const auto& q: ::seat::terraces([&](double x,double z){return s.f.at(x,z);},[&](double x,double z){return s.built(x,z);},[](int n,auto use){rows(n,use);},b.lo.x,b.lo.z,b.hi.x,b.hi.z))std::printf("TERRACE %.2f %.2f %.5f %.5f %.2f %.2f %.2f %.2f %d\n",q.x,q.z,q.ax,q.az,q.half,q.deep,q.low,q.top,int(q.home));
    for(const auto& [x,z]: ::seat::askSquares)std::printf("ASKED %d %d\n",x,z);}
static int feet(){
    const Town t;const Frame f(std::getenv("PERI_CIV_PLACE"),number("PERI_CIV_BODY",0));struct Floor {double x,z,ax,az,h,w,y,slope;};std::vector<Floor> all;Floor q;while(std::scanf("%lf %lf %lf %lf %lf %lf %lf %lf",&q.x,&q.z,&q.ax,&q.az,&q.h,&q.w,&q.y,&q.slope)==8)all.push_back(q);
    std::vector<std::array<double,5>> own(all.size());rows(int(all.size()),[&](int k){const Floor& q=all[size_t(k)];auto& r=own[size_t(k)];const double area=4*q.h*q.w;r={area,0,0,q.slope*q.slope>.49?area:0,0};
        const auto at=[&](double u,double v){return P{q.x+q.ax*u-q.az*v,q.y+q.slope*u,q.z+q.az*u+q.ax*v};};
        for(int i=-1;i<=1;++i)for(int j=-1;j<=1;++j){const P p=at(i*.8*q.h,j*.8*q.w);const double g=f.ground(p.x,p.z,p.y);if(g>p.y+.1)r[1]+=area/9;else if(g<p.y-.3&&t.ray({p.x,p.y+.3,p.z},{0,-1,0},.8)>=.8)r[2]+=area/9;}
        for(int side=0;side<4;++side){const bool lengthwise=side<2;const double e=side%2?1:-1,half=lengthwise?q.h:q.w;const int n=std::max(1,int(half));for(int i=0;i<n;++i){const double m=half*((2*i+1.)/n-1);const auto on=[&](double out){return lengthwise?at(m,e*(q.w+out)):at(e*(q.h+out),m);};
            const P p=on(.35),in=on(-.35);const double g=f.ground(p.x,p.z,p.y),drop=p.y+.3-std::min(t.ray({p.x,p.y+.3,p.z},{0,-1,0},p.y+.3-g),p.y+.3-g);if(p.y-drop<1||p.y-g>8||g>p.y)continue;const double y=(p.y+drop)/2;const P d=(in-p)*(1/std::hypot(in.x-p.x,in.z-p.z));
            if(f.ground(in.x,in.z,p.y)<y&&t.ray({p.x,y,p.z},P{d.x,0,d.z},1.2)>=1.2)r[4]+=2*half/n;}}});
    std::array<double,5> sum{};for(const auto& r:own)for(size_t i=0;i<5;++i)sum[i]+=r[i];std::printf("%.0f %.0f %.0f %.0f %.0f\n",sum[0],sum[1],sum[2],sum[3],sum[4]);return 0;}
}}
int main(int n,char** a){
    if(n==2&&std::string(a[1])=="feet")return civcity::seat::feet();
    if(n==2&&std::string(a[1])=="terraces"){civcity::seat::terraces();return 0;}
    if(n==3&&std::string(a[1])=="boxes"){civcity::seat::boxes(a[2]);return 0;}
    if(n==2&&std::string(a[1])=="build"){civcity::seat::Town t;civcity::seat::drifts(t);if(const char* file=std::getenv("SEAT_TREE");file&&!std::ifstream(file))if(const auto& f=t.p.kit.lib.f;f.shown(t.p.root)>=100)civcity::seat::tree(f.part,t.p.root,file);for(const auto& [x,z]: ::seat::askSquares)std::fprintf(stderr,"ASKED %d %d\n",x,z);return 0;}      // builds it once; what the town says about itself goes to the error output
    if(n==2&&std::string(a[1])=="ground"){const civcity::seat::Frame f(std::getenv("PERI_CIV_PLACE"),civcity::number("PERI_CIV_BODY",0));double x,y,z;while(std::scanf("%lf %lf %lf",&x,&y,&z)==3)std::printf("%.3f\n",f.ground(x,z,y));return 0;}
    if(n>3&&std::string(a[1])=="measure")return civcity::seat::measure(a[2],std::atof(a[3]),n>4?a[4]:nullptr);std::fprintf(stderr,"town measure OUT STEP [WALKS]\n");return 2;}
