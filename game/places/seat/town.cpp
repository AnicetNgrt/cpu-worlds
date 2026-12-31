// One town as it is drawn, asked with rays: what stands on the ground, what floats, what is buried. Compiled together with the town's own unit, so nothing here knows how it is built.
//   town build                        builds the town once, for what it tells about itself
//   town ground <POINTS               the height of the live ground at every `x y z` of the town, one a line
//   town measure OUT STEP [WALKS]     columns every STEP metres; OUT.txt gets the numbers, OUT.list the worst places in metres of the town
// WALKS has one floor for feet a line: kind x0 y0 z0 x1 y1 z1 wide    kind: street, stair, deck
#include UNIT
#include <thread>
#include <fstream>
#include <sstream>
#include <algorithm>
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
}}
int main(int n,char** a){
    if(n==2&&std::string(a[1])=="build"){civcity::seat::Town t;return 0;}      // builds it once; what the town says about itself goes to the error output
    if(n==2&&std::string(a[1])=="ground"){const civcity::seat::Frame f(std::getenv("PERI_CIV_PLACE"),civcity::number("PERI_CIV_BODY",0));double x,y,z;while(std::scanf("%lf %lf %lf",&x,&y,&z)==3)std::printf("%.3f\n",f.ground(x,z,y));return 0;}
    if(n>3&&std::string(a[1])=="measure")return civcity::seat::measure(a[2],std::atof(a[3]),n>4?a[4]:nullptr);std::fprintf(stderr,"town measure OUT STEP [WALKS]\n");return 2;}
