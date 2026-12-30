#pragma once
// Traffic between all places of all worlds (A229), as a pure function of the places, the kinds of craft and the world clock.
// Nothing is stored and nothing is sent: every machine and every player works out the same ships. A new place gets its routes by itself.
// Metres, common axes of the worlds (core.h: world[]). A craft lives a closed round: berth A, trip, berth B, trip back; so none appears or vanishes.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
namespace peri::traffic {
struct V3 {double x=0,y=0,z=0;V3 operator+(V3 b)const{return {x+b.x,y+b.y,z+b.z};}V3 operator-(V3 b)const{return {x-b.x,y-b.y,z-b.z};}V3 operator*(double k)const{return {x*k,y*k,z*k};}
    double dot(V3 b)const{return x*b.x+y*b.y+z*b.z;}V3 cross(V3 b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}double size()const{return std::sqrt(dot(*this));}V3 unit()const{const double l=size();return l>0?*this*(1/l):V3{0,1,0};}};
// Something tall and straight that no way may cross, such as the rope of an elevator: from its foot along `dir`, `low` to `high` metres, `radius` with all that sticks out.
struct Post {V3 foot,dir;double low=0,high=0,radius=0;};
// Something compact in the air that no craft may touch: the deck of a floating town with its masts (upright cylinder) or a gas cell (round: an ellipsoid). `w` half its width, `h` half its height.
struct Bulk {V3 at,up;double w=0,h=0;bool round=false;
    bool hit(V3 x,double keep)const{const V3 d=x-at;const double y=d.dot(up),a=w+keep,b=h+keep,r2=std::max(0.,d.dot(d)-y*y);return round?r2/(a*a)+y*y/(b*b)<1:std::abs(y)<b&&r2<a*a;}};
// The free rim of a floating deck: small and middle craft hang beside it, their floor level with the deck. at: middle of the deck, out: towards the free rim.
struct Quay {V3 at,up,out;double r=0;};
// A place at a quay for one boat (BERTHS.md of the harbour towns): edge: from the middle of the world through the edge of the pier; the quay lies to port. ids: the boats that belong there. Not free: a boat of the town lies in it for good.
// A berth beside a jetty high in the air: the edge a hull may touch, the way out along the jetty, the side away from it; longest and widest boat.
struct Stand {V3 at,up,out,aside;double length=24,width=8;};
struct Berth {V3 edge,bow,quay;double length=0,depth=0,clear=0;bool free=true;std::vector<int> ids;};
struct World {V3 at;double radius;bool air;double ceiling=6e4;};
struct Place {int body;V3 mid;double half;V3 ex{1,0,0},ez{0,0,1};double step=0;int n=0;std::vector<float> h,wet,built;V3 eye{};bool shown=false;std::vector<Quay> quay;std::vector<Berth> berth;std::vector<Stand> stand;std::vector<V3> stake;std::vector<std::array<double,6>> paint;std::vector<std::array<double,5>> fine;      // eye: where the menu brings a player (shown: known); paint: hull and mark colours of its houses, if it has its own
               // fine: landing fields measured metre by metre (fields.mjs): x, z, height, radius, turn of the ramp
          // the land round it, a square of n x n points, `step` metres apart: height over mid, depth of water, highest building
    bool in(int i,int j)const{return i>=0&&j>=0&&i<n&&j<n;}size_t id(int i,int j)const{return size_t(j*n+i);}
    V3 dir(double i,double j)const{return (mid+ex*((i-.5*(n-1))*step)+ez*((j-.5*(n-1))*step)).unit();}
    double far(double i,double j)const{return std::hypot(i-.5*(n-1),j-.5*(n-1))*step;}
    bool grounded()const{return n>8&&std::abs(h[id(n/2,n/2)])<1500;}};             // not a place that floats high over its land
struct Pad {V3 at,up,ahead;double r;int body,place;static double outer(double r){return r<16?27:r<36?57:100;}};                              // a landing field for one craft: the middle of its level surface, common axes                                  // mid: metres from the middle of its world
enum Medium {Sea,River,Air,Land,Space};
struct Kind {int id=0;int medium=Air,size=1;double speed=50,push=3,stay=60,height=300,low=0,high=1e9,share=1,reach=5,under=2,beam=3,foot=5;};      // low, high: metres of trip it is built for; reach: radius of its outline; foot: the same seen from above; under: how far it goes below its zero point
// Lines somebody asks for by hand, beside those the rule finds. place: number in the list; a loop goes round a world and never lands.
struct Run {int kind=0,a=-1,b=-1,count=1;int body=-1;double radius=0,tilt=0,speed=0;};
struct Pose {V3 at,right,up,ahead;int body;bool moving;};
// A large airship that lies at a floating town for days, its bow at the rim of a deck; the wind swings it a little about the bow.
struct Moored {int kind=0,home=0,body=0;std::uint64_t seed=0;V3 bow,up,in;double half=0;
    Pose at(double t)const{const double a=.035*std::sin(2*M_PI*t/71+double(seed%628)*.01)+.02*std::sin(2*M_PI*t/173+double(seed%311)*.02);const V3 side=in.cross(up),f=in*std::cos(a)+side*std::sin(a);return {bow-f*half,f.cross(up),up,f,body,false};}};
inline std::uint64_t mix(std::uint64_t h){h^=h>>30;h*=0xbf58476d1ce4e5b9ull;h^=h>>27;h*=0x94d049bb133111ebull;return h^(h>>31);}
struct Luck {std::uint64_t s;double next(){s+=0x9e3779b97f4a7c15ull;return double(mix(s)>>11)*0x1p-53;}};
// How quickly a craft may turn its bow, radians a second: its ends move sideways at a walking pace, the larger the slower.
inline double nimble(double reach){return std::min(.2,1.2/std::max(1.,reach));}
inline double soft(double x){x=std::clamp(x,0.,1.);return x*x*x*(10+x*(6*x-15));}
// Way made good after w seconds of a trip of D metres: speed grows and falls without a jerk.
struct Pace {double D=1,v=1,ramp=1,T=1;
    Pace()=default;Pace(double way,double top,double push):D(way){v=std::min(top,std::sqrt(way*push/1.5));ramp=1.5*v/push;T=D/v+ramp;}
    static double sum(double x){return x*x*x-.5*x*x*x*x;}                     // of 3x2-2x3
    double at(double w)const{w=std::clamp(w,0.,T);if(w<ramp)return v*ramp*sum(w/ramp);if(w>T-ramp)return D-v*ramp*sum((T-w)/ramp);return v*(w-.5*ramp);}
};
struct Route {int home=0;      // the place whose houses own the ships
    
    int kind=0,bodyA=0,bodyB=0;V3 a,b;                                       // berths, common axes
    V3 ua,ub,side,c1,c2;double lift=60,D=1,high=300,climb=1000,lane=30,rise=20,stay=60,period=1,start=0,uneven=0;int count=1;bool open=false,loop=false,turned=false;      // turned: a ring flown the other way round
    V3 spin,from;Pace pace;std::uint64_t seed=0;
    bool slip=false;V3 out,aside;double swing=30;                               // slip: at a it lies beside a jetty, and a itself is the free spot beyond the jetty; swing: seconds of a half turn
    static constexpr double slide=50,run=45,wide=25;
    V3 lying(double g)const{const double d=run*(1-g);return out*(d-run)+aside*(wide*(soft((d-12)/(run-12))-1));}      // from that spot to the berth, bow always outwards: 0 there, 1 beside the jetty
    V3 centre;double ra=0,rb=0,arc=0;V3 veer{};      // veer: how far the way swings out to one side, round what stands between
    std::vector<V3> line;      // a trip out and home again to the same berth: points on the water at equal distances, the first and the last at the quay
    V3 on(double d)const{const double x=std::clamp(d/D,0.,1.)*double(line.size()-1);const size_t i=std::min(size_t(x),line.size()-2);return line[i]+(line[i+1]-line[i])*(x-double(i));}
    V3 way(double p)const{if(!line.empty())return on(p*D);                                                      // 0..1 of the trip, without its lane
        if(open){const double q=1-p;return a*(q*q*q)+c1*(3*q*q*p)+c2*(3*q*p*p)+b*(p*p*p);}
        const double s=std::sin(arc);const V3 u=arc>1e-9?(ua*std::sin((1-p)*arc)+ub*std::sin(p*arc))*(1/s):ua;
        return centre+u.unit()*(ra+(rb-ra)*soft(p)+high*soft(std::min(p,1-p)*D/climb))+veer*(4*p*(1-p));}
    // They set off at uneven times, as far as their places at the berths leave room for it: no string of beads.
    double phase(int k)const{return period*k/count+uneven*Luck{seed+std::uint64_t(k)*0x9e37u}.next();}
    // Is craft k at a berth, or within a minute of one?
    bool near(double t,int k)const{if(loop)return false;if(!line.empty()){double u=std::fmod(t+start,period);if(u<0)u+=period;return u<stay+60||u>period-60;}double u=std::fmod(t+start-phase(k),period);if(u<0)u+=period;u=std::fmod(u,period*.5);return u<stay+60||u>period*.5-60;}
    double trip()const{return pace.T+2*rise;}      // of a tour: out and home
    // The next moment after t at which one of them sets off from a, and which one.
    double leaves(double t,int& who)const{double best=1e30;for(int k=0;k<count;++k){double u=std::fmod(t+start-phase(k),period);if(u<0)u+=period;const double w=u<=stay?stay-u:period+stay-u;if(w<best)best=w,who=k;}return t+best;}
    // Where the middle of a craft is after d metres of the way, `up` metres of its lift already done.
    V3 spot(double d,bool back,double up)const{const double p0=d/D,p=back?1-p0:p0,free=soft(std::min(d,D-d)/std::max(200.,30*lane));const V3 u=(ua*(1-p)+ub*p).unit();return way(p)+u*up+side*((back?-1.:1.)*lane*free);}
    // Seconds after setting off until the lane carries it clear of the one that comes in.
    double clear()const{const double far=std::min(.45*D,.72*std::max(200.,30*lane));double a=0,b=pace.T;for(int i=0;i<40;++i){const double m=(a+b)*.5;(pace.at(m)<far?a:b)=m;}return b;}
    // The direction across the way that no part of it follows: the ship's own right hand, and the side its lane lies on.
    void across(){V3 best{};double most=-1;for(int i=0;i<64;++i){const double y=1-2*(i+.5)/64,q=std::sqrt(1-y*y),w=i*2.399963;const V3 s{q*std::cos(w),y,q*std::sin(w)};double worst=1;for(int k=0;k<48&&worst>most;++k){const double p=k/48.;const V3 f=(way(p+1/48.)-way(p)).unit();worst=std::min(worst,s.cross(f).size());}
            if(worst>most)most=worst,best=s;}
        const V3 right=(b-a).cross(ua);side=best*(best.dot(right)<0?1.:-1.);}
    // w seconds after leaving a berth; back: from b to a.
    Pose fly(double w,bool back)const{
        const double d=pace.at(w-rise),p0=d/D,p=back?1-p0:p0,up=lift*(soft(w/rise)-soft((w-rise-pace.T)/rise));
        const double e=std::min(.0005,20/D),lo=std::max(0.,p-e),hi=std::min(1.,p+e);V3 f=(way(hi)-way(lo)).unit()*(back?-1:1);const V3 u=(ua*(1-p)+ub*p+(ua.dot(ub)<-.9?side.cross(b-a).unit()*(1.2*p*(1-p)):V3{})).unit();
        const double near=std::min(d,D-d),free=soft(near/std::max(200.,30*lane));
        const V3 home=near==d?(back?ub:ua):(back?ua:ub);V3 level=(b-a)*(back?-1.:1.);level=(level-home*level.dot(home)).unit();f=(level*(1-free)+f*free).unit();
        if(veer.dot(veer)>0){const V3 g=(way(hi)-way(lo)).unit()*(back?-1.:1.),flat=g-u*g.dot(u);f=(flat+u*(g.dot(u)*free)).unit();const V3 across=f.cross(u).unit();return {way(p)+u*up+side*((back?-1.:1.)*lane*free),across,across.cross(f),f,bodyA,w>0&&w<trip()};}      // a hop that swings out: the bow follows the swing from the first metre, wings level
        const V3 s=side*(back?-1.:1.);V3 r=(s-f*s.dot(f)).unit();
        if(open){const V3 e=level.cross(home).unit(),o=s-home*s.dot(home);const double w=soft((near-std::max(200.,30*lane))/(.2*D)),off=w*std::atan2(e.cross(o).dot(home),e.dot(o));const V3 m=(e*std::cos(off)+home.cross(e)*std::sin(off))*(1-w+w*o.size())+home*(s.dot(home)*w);r=(m-f*m.dot(f)).unit();}      // between the worlds: level at both ends, rolling over slowly in between
        return {way(p)+u*up+s*(lane*free),r,r.cross(f),f,open?(p<.5?bodyA:bodyB):bodyA,w>0&&w<trip()};}
    Pose at(double t,int k)const{
        double u=std::fmod(t+start-phase(k),period);if(u<0)u+=period;
        if(!line.empty()){const double d=u<stay?0:pace.at(u-stay);const V3 x=on(d),up=(x-centre).unit();V3 f{};for(int i=-4;i<=4;++i)f=f+(on(d+i*3+1.5)-on(d+i*3-1.5));f=(f-up*f.dot(up)).unit();const double nigh=soft(std::min(d,D-d)/14);f=(ub*(1-nigh)+f*nigh);f=(f-up*f.dot(up)).unit();return {x,f.cross(up),up,f,bodyA,u>stay};}
        if(loop){const double w=2*M_PI*u/period;const V3 o=from*std::cos(w)+spin.cross(from)*std::sin(w),f=spin.cross(o).unit(),up=spin*(turned?-1.:1.),r=f.cross(up);return {centre+o,r,up,f,bodyA,true};}const double half=period*.5;const bool back=u>=half;const double w=(back?u-half:u);
        if(w>=stay)return fly(w-stay,back);
        if(slip&&!back){Pose q=fly(0,false);const V3 r=q.right,f=q.ahead;const double to=std::atan2(out.dot(r),out.dot(f)),from=to>0?M_PI:-M_PI,v=stay-w,a=w<swing?from+(to-from)*soft(w/swing):v<swing?to*soft(v/swing):to,c=std::cos(a),s=std::sin(a);
            q.ahead=f*c+r*s;q.right=r*c-f*s;q.up=q.right.cross(q.ahead);q.at=q.at+lying(std::min(soft((w-swing)/slide),soft((v-swing)/slide)));q.moving=w<swing+slide||v<swing+slide;return q;}
        Pose q=fly(0,back);const double turn=M_PI*(1-soft((w/stay-.25)*2)),c=std::cos(turn),s=std::sin(turn);const V3 r=q.right,f=q.ahead;q.right=r*c+f*s;q.ahead=f*c-r*s;q.up=q.right.cross(q.ahead);return q;}      // lying at the berth it turns for the way back
};
// top(body, direction, radius): metres from the middle of the world to the highest thing under a disc of that radius.
// Air that is already given away: spheres along the ways, so no two routes share a piece of it. Two meshes, for small and for large craft.
struct Air_ {
    struct Ball {V3 at;double r;};std::unordered_map<std::uint64_t,std::vector<Ball>> cell[2];static constexpr double size[2]={700,5000},most[2]={330,2400};
    static std::uint64_t key(long long a,long long b,long long c){return mix(std::uint64_t(a)*0x9e3779b1u^mix(std::uint64_t(b)*0x85ebca77u^mix(std::uint64_t(c))));}
    template<class Do> static void along(const Route& r,double reach,Do&& f){          // the two ends of the way, where the routes come together; between them every long route has its own height
        const double step=std::max(20.,1.1*reach),far=std::min(r.D*.5,std::max(90000.,1.02*r.climb));
        for(int back=0;back<2;++back)for(int end=0;end<2;++end){for(double u=0;u<r.lift;u+=step)if(!f(r.spot(end?r.D:0,back,u)))return;for(double d=0;d<=far;d+=step)if(!f(r.spot(end?r.D-d:d,back,r.lift)))return;}}
    bool clear(V3 x,double reach)const{const double gap=8+.15*reach;for(int m=0;m<2;++m){if(cell[m].empty())continue;const double L=size[m],w=reach+most[m]+gap;const long long a0=std::floor((x.x-w)/L),a1=std::floor((x.x+w)/L),b0=std::floor((x.y-w)/L),b1=std::floor((x.y+w)/L),c0=std::floor((x.z-w)/L),c1=std::floor((x.z+w)/L);
            for(long long a=a0;a<=a1;++a)for(long long b=b0;b<=b1;++b)for(long long c=c0;c<=c1;++c){const auto q=cell[m].find(key(a,b,c));if(q==cell[m].end())continue;for(const Ball& o:q->second){const V3 d=x-o.at;const double n=reach+o.r+gap;if(d.dot(d)<n*n)return false;}}}return true;}
    bool free(const Route& r,double reach)const{bool ok=true;along(r,reach,[&](V3 x){return ok=clear(x,reach);});return ok;}
    // A ring that is flown for ever: is its air free (take false), or take it.
    bool ring(const Route& r,double reach,double R,bool take){const int m=reach>most[0]?1:0;const double L=size[m];const int many=int(2*M_PI*R/(1.1*reach))+1;for(int i=0;i<many;++i){const double w=2*M_PI*i/many;const V3 x=r.centre+r.from*std::cos(w)+r.spin.cross(r.from)*std::sin(w);
            if(take)cell[m][key(std::floor(x.x/L),std::floor(x.y/L),std::floor(x.z/L))].push_back({x,reach});else if(!clear(x,reach))return false;}return true;}
    void put(V3 x,double reach){const int m=reach>most[0]?1:0;const double L=size[m];cell[m][key(std::floor(x.x/L),std::floor(x.y/L),std::floor(x.z/L))].push_back({x,reach});}
    void take(const Route& r,double reach){const int m=reach>most[0]?1:0;const double L=size[m];along(r,reach,[&](V3 x){cell[m][key(std::floor(x.x/L),std::floor(x.y/L),std::floor(x.z/L))].push_back({x,reach});return true;});}
};
struct Plan {
    int crossed=0;                                                               // tries thrown away because they would have crossed something tall
    int left=0;                                                                  // routes that found no free air
    std::vector<Route> route;std::vector<Kind> kind;std::vector<Pad> pad;std::vector<Moored> moored;std::vector<std::array<double,4>> rough;      // rough: fields for fields.mjs to measure: place, x, z, radius
    
    // Air thick enough to carry an airship or a wing there?
    static bool carries(const World& w,const Place& p){return w.air&&p.mid.size()<w.radius+w.ceiling;}
    static double weight(const Place& p){return std::clamp(std::sqrt(p.half/1500),.5,6.);}
    static std::uint64_t seedOf(const Place& p){return mix(std::uint64_t(std::int64_t(std::llround(p.mid.x)))*31+std::uint64_t(std::int64_t(std::llround(p.mid.y)))*131+std::uint64_t(std::int64_t(std::llround(p.mid.z)))*1031+std::uint64_t(p.body));}
    Plan(const std::vector<World>& world,const std::vector<Place>& allPlaces,const std::vector<Kind>& kinds,const std::function<double(int,V3,double)>& top/* place, direction, radius */,const std::vector<Run>& runs={},const std::vector<Post>& posts={},const std::vector<Bulk>& bulks={}):kind(kinds){
        // A harbour-only table at the very end supplies two berth runs, not another airfield.
        const bool trailing=!allPlaces.empty()&&[&]{
            const Place& p=allPlaces.back();
            if(p.body!=0||p.berth.size()!=6||p.n!=241||p.stake.size()!=16990)return false;
            const auto &a=p.berth[4],&b=p.berth[5];
            return a.free&&b.free&&a.ids.size()==1&&a.ids[0]==8255&&b.ids.size()==1&&b.ids[0]==8223;
        }();
        std::vector<Place> before;
        if(trailing)before.assign(allPlaces.begin(),allPlaces.end()-1);
        const auto &place=trailing?before:allPlaces;
        // Does a craft on this way, there and back, keep `gap` metres from every deck and cell? Long steps far from it, short ones beside it.
        struct Town {V3 at;double r=0;std::vector<Bulk> all;};std::vector<Town> town;std::vector<Bulk> solid=bulks;for(const Place& p:place)if(p.shown){const double keep=(p.mid-p.eye).size()>8000?200:40;solid.push_back({world[size_t(p.body)].at+p.eye,p.eye.unit(),keep,keep,true});}      // nothing flies through the spot where the menu sets a player down
        for(size_t i=0;i<place.size();++i){const Place& p=place[i];if(p.quay.size()<2||!carries(world[size_t(p.body)],p))continue;Luck luck{seedOf(p)*13+5};const int want=std::clamp(int(p.quay.size())/3,1,4);int have=0;const size_t first=size_t(luck.next()*double(p.quay.size()));
            for(size_t n=0;n<p.quay.size()&&have<want;++n){const Quay& q=p.quay[(first+n*5)%p.quay.size()];std::vector<int> fit;for(size_t k=0;k<kinds.size();++k)if(kinds[k].medium==Air&&kinds[k].size>=3&&kinds[k].speed<40&&kinds[k].share>0&&kinds[k].reach<.45*q.r&&kinds[k].reach>1.7*kinds[k].beam)fit.push_back(int(k));if(fit.empty())continue;
                const int kind=fit[size_t(luck.next()*double(fit.size()))%fit.size()];const double R=kinds[size_t(kind)].reach;bool lies=false;for(int w=0;w<9&&!lies;++w)for(double off=3;off<30&&!lies;off+=3){const double a=(w+1)/2*(w%2?.15:-.15);const V3 out=q.out*std::cos(a)+q.up.cross(q.out)*std::sin(a),c=q.at+out*(q.r+off+R)+q.up*6;
                    if(std::any_of(solid.begin(),solid.end(),[&](const Bulk& o){return o.hit(c,R+1);}))continue;lies=true;moored.push_back({kind,int(i),p.body,mix(luck.s),c-out*R,q.up,out*-1.,R});solid.push_back({c,q.up,R*1.08,std::max(22.,.45*R),false});}
                have+=lies;}}
        for(const Bulk& q:solid){Town* t=nullptr;for(Town& o:town)if((o.at-q.at).size()<2e4)t=&o;if(!t)town.push_back({q.at,0,{}}),t=&town.back();t->all.push_back(q);t->r=std::max(t->r,(q.at-t->at).size()+std::hypot(q.w,q.h));}
        const auto past=[&](const Route& r,double reach){const double gap=6;for(const Town& t:town){      // first the town as a whole: most ways never come near it
            if(r.loop){if((r.centre-t.at).size()>r.from.size()+t.r+reach+gap)continue;}else{const int n=100;double least=1e30,step=0;V3 was=r.way(0)-t.at;for(int i=1;i<=n;++i){const V3 x=r.way(double(i)/n)-t.at,d=x-was;const double l=d.dot(d),s=l>0?std::clamp(-was.dot(d)/l,0.,1.):0;least=std::min(least,(was+d*s).size());step=std::max(step,l);was=x;}
                step=std::sqrt(step);const double sag=r.open?.02*step:step*step/(8*r.ra);if(least>t.r+reach+gap+r.lane+r.lift+300+sag)continue;}
            for(const Bulk& q:t.all){const double B=std::hypot(q.w,q.h)+reach+gap;
                if(r.loop){for(int i=0;i<720;++i){const double w=2*M_PI*i/720;if(q.hit(r.centre+r.from*std::cos(w)+r.spin.cross(r.from)*std::sin(w),reach+gap))return false;}continue;}
                double least=1e30;V3 was=r.way(0)-q.at;const int n=r.D<2e4?48:400;for(int i=1;i<=n;++i){const double e=double(i)/n,z=std::min(e,1-e)*2,c=r.D<2e4?e:e<.5?.5*z*z*z:1-.5*z*z*z;/* short steps at both ends: on a way round half the world even steps are longer than the whole climb */const V3 x=r.way(c)-q.at,d=x-was;const double l=d.dot(d),s=l>0?std::clamp(-was.dot(d)/l,0.,1.):0;least=std::min(least,(was+d*s).size());was=x;}
                if(least>B+r.lane+r.lift+300)continue;
                for(int back=0;back<2;++back){for(int end=0;end<2;++end)for(double u=0;u<=r.lift;u+=4)if(q.hit(r.spot(end?r.D:0,back,u),reach+gap))return false;
                    for(double d=0;d<=r.D;){const V3 x=r.spot(d,back,r.lift);if(q.hit(x,reach+gap))return false;d+=std::max(5.,.5*((x-q.at).size()-B));}}}}return true;};
        // Does the way keep clear of everything tall? Straight pieces between 400 points of it.
        const auto apart=[&](const Route& r,double reach){for(const Post& q:posts){V3 was=r.way(0)-q.foot;for(int i=1;i<=400;++i){const V3 x=r.way(i/400.)-q.foot,d=x-was;const double h0=was.dot(q.dir),h1=x.dot(q.dir);const V3 a=was-q.dir*h0,e=d-q.dir*(h1-h0);const double l=e.dot(e),s=l>0?std::clamp(-a.dot(e)/l,0.,1.):0,h=h0+(h1-h0)*s;
                    if(h>q.low&&h<q.high&&(a+e*s).size()<q.radius+reach+r.lane)return false;was=x;}}return true;};
        std::vector<int> used(place.size()*5,0);Air_ air;int level=0,steep=0;double sea=1e30;for(const Place& p:place)if(p.body==0)sea=std::min(sea,10007790.);
        // Landing fields: level dry ground beside the town, away from its houses, one field next to the other. Every craft too large for a roof gets one.
        struct Field {bool tried=false;double ci=0,cj=0;std::vector<std::array<double,3>> taken;std::vector<std::array<float,3>> cell;};std::vector<Field> field(place.size());
        std::vector<char> shown(place.size()*4,0);std::vector<int> picked;int tried=0;      // the berths beside an arriving player's line of sight: given away; by this try; number of the try
        int skip=0;bool homeless=false;                      // skip: free fields passed over at the next try; homeless: a craft that needs a field found none
        const auto land=[&](int i,const Kind& k,V3& at)->bool{const Place& p=place[size_t(i)];Field& f=field[size_t(i)];if(!p.grounded()||k.foot>70)return false;const double R=k.reach<=15?15:k.reach<=36?35:65,outer=Pad::outer(R);
            if(!p.fine.empty()){int which=-1,over=skip;for(size_t c=0;c<p.fine.size()&&which<0;++c){const auto& e=p.fine[c];if(e[3]<R||e[3]>2.4*R)continue;bool ok=true;for(const auto& t:f.taken)ok=ok&&std::hypot(t[0]-e[0],t[1]-e[1])>=1;if(ok&&over--<=0)which=int(c);}
                if(which<0){homeless=true;return false;}const auto e=p.fine[size_t(which)];f.taken.push_back({e[0],e[1],outer});const double m=.5*(p.n-1);const V3 u=p.dir(e[0]/p.step+m,e[1]/p.step+m),floor=world[size_t(p.body)].at+u*(p.mid.size()+e[2]),way=p.ez*std::cos(e[4])+p.ex*std::sin(e[4]),ahead=(way-u*way.dot(u)).unit();pad.push_back({floor,u,ahead,e[3],p.body,i});at=floor+u*k.under;return true;}
            if(!f.tried){f.tried=true;const bool known=std::any_of(p.built.begin(),p.built.end(),[](float t){return t>-1e8f;});      // no list of its houses: keep right out of the town
                for(int j=2;j+2<p.n;++j)for(int q=2;q+2<p.n;++q){double lo=1e30,hi=-1e30;bool ok=true;for(int a=-1;a<2;++a)for(int b=-1;b<2;++b){const size_t c=p.id(q+a,j+b);lo=std::min(lo,double(p.h[c]));hi=std::max(hi,double(p.h[c]));ok=ok&&p.wet[c]<=0&&p.built[c]<-1e8;}const double d=p.far(q,j),slope=(hi-lo)/(2*p.step);if(!ok||slope>.15||d<(known?.35*p.half:1.15*p.half+200)||d>1.4*p.half+2500)continue;f.cell.push_back({float(q),float(j),float(slope)});}
                double best=1e30;for(size_t c=0;c<f.cell.size();c+=1+f.cell.size()/400){double sum=0;for(size_t e=0;e<f.cell.size();e+=1+f.cell.size()/1500){const double d=std::hypot(f.cell[e][0]-f.cell[c][0],f.cell[e][1]-f.cell[c][1])*p.step;if(d<900)sum+=1-6*f.cell[e][2];}const double cost=-sum+20*p.far(f.cell[c][0],f.cell[c][1])/(p.half+1500);if(cost<best)best=cost,f.ci=f.cell[c][0],f.cj=f.cell[c][1];}}
            double best=1e30;int which=-1;for(size_t c=0;c<f.cell.size();++c){const auto& e=f.cell[c];const double cost=e[2]*20+std::hypot(e[0]-f.ci,e[1]-f.cj)*p.step/400;if(cost>=best)continue;bool ok=true;for(const auto& t:f.taken)if(std::hypot(t[0]-e[0],t[1]-e[1])*p.step<t[2]+outer+10){ok=false;break;}if(ok)best=cost,which=int(c);}
            if(which<0)return false;const auto e=f.cell[size_t(which)];f.taken.push_back({e[0],e[1],outer});double y=-1e30;const int q=int(e[0]),j=int(e[1]);const double m=std::min(1.,R/p.step),mid=p.h[p.id(q,j)];for(int a=-1;a<2;++a)for(int b=-1;b<2;++b)y=std::max(y,mid+(p.h[p.id(q+a,j+b)]-mid)*m);
            const V3 u=p.dir(e[0],e[1]),floor=world[size_t(p.body)].at+u*(p.mid.size()+y+1),ahead=(p.ez-u*p.ez.dot(u)).unit();pad.push_back({floor,u,ahead,R,p.body,i});at=floor+u*k.under;return true;};
        if(std::getenv("PERI_TRAFFIC_ROUGH")){for(int i=0;i<int(place.size());++i){Kind k{};for(const auto [reach,many]:{std::pair{60.,14},{30.,14},{14.,10}}){k.reach=reach;for(int q=0;q<many;++q){V3 at;const size_t was=field[size_t(i)].taken.size();if(!land(i,k,at)||field[size_t(i)].taken.size()==was)break;const auto& t=field[size_t(i)].taken.back();const Place& p=place[size_t(i)];rough.push_back({double(i),(t[0]-.5*(p.n-1))*p.step,(t[1]-.5*(p.n-1))*p.step,reach>50?65.:reach>20?35.:15.});}}}pad.clear();field.assign(place.size(),Field{});}
        const auto moor=[&](const Quay& q,const Kind& k,std::uint64_t s)->V3{const double w=(Luck{s}.next()-.5)*2*.61;const V3 e=q.up.cross(q.out).unit();return q.at+(q.out*std::cos(w)+e*std::sin(w))*(q.r+k.reach+12)+q.up*k.under;};      // somewhere on 35 degrees to each side; the air already given away decides whether it is free
        const auto berth=[&](int i,const Kind& k)->V3{                       // the next free one of the place, wider rings for larger craft, away from the middle
            V3 at;if(k.reach>12&&k.medium==Air&&land(i,k,at))return at;const Place& p=place[size_t(i)];
            if(k.medium==Air&&k.size<=2&&!p.quay.empty())return moor(p.quay[size_t(p.mid.x*7+tried*3+level*5)%p.quay.size()],k,mix(std::uint64_t(level)*131+std::uint64_t(tried)*7+std::uint64_t(i)));const V3 u=p.mid.unit(),e=(std::abs(u.y)<.9?V3{0,1,0}:V3{1,0,0}).cross(u).unit(),n=u.cross(e);
            if((k.medium==Space||(k.medium==Air&&k.size>=3&&k.speed<100))&&p.shown){                                     // the first few lie where an arriving player looks: beside his line of sight, one behind the other, with air under them
                const V3 to=p.mid-p.eye,see=to.unit(),up=p.eye.unit(),side=see.cross(up).unit(),high=side.cross(see);int over=tried%5;
                if(tried<20)for(int q=0;q<4;++q){if(shown[size_t(i*4+q)]||over-->0)continue;const V3 x=p.eye+see*(650+800*q+4*k.reach)+side*((q%2?1.:-1.)*(230+300*q+1.4*k.reach))+high*(q%3*(90.+90*q)-60);const V3 c=x+world[size_t(p.body)].at;if(to.size()<8000)break;if(x.size()<top(int(&p-place.data()),x.unit(),k.medium==Air?400:3000)+(k.medium==Air?150:1200))continue;shown[size_t(i*4+q)]=1;picked.push_back(i*4+q);return c;}}
            if(k.medium==Space&&p.mid.size()<world[size_t(p.body)].radius+1.5e5){const int m=used[size_t(i*5)]++;const double w=m*2.399963,r=1500+2200*std::sqrt(m+.5);return world[size_t(p.body)].at+(p.mid+e*(r*std::cos(w))+n*(r*std::sin(w))).unit()*(p.mid.size()+(world[size_t(p.body)].air?2.5e5:4e4)+900*(m%5));}      // space ships never land: they lie in a roads high over the town
            const bool large=k.size>=3;const int m=used[size_t(i*5+(large?3:std::min(4,k.size)))]++;const double room=large?std::max(k.reach,420.):k.reach;
            const double grow=k.size>=3?1.15:k.size==2?.5:.12,w=m*2.399963+k.size*1.1,r=p.half*grow+2.6*room*std::sqrt(m+.5);
            const V3 v=(p.mid+e*(r*std::cos(w))+n*(r*std::sin(w))).unit();return world[size_t(p.body)].at+v*(top(int(&p-place.data()),v,k.reach)+k.under+std::max(3.,(k.size>=4?1.:.35)*k.reach));};
        // The air already given away covers only the two ends of a way. Between the worlds a giant is wide enough to be met half way as well: every other way keeps out of its whole way, and the other way round.
        struct Whole {std::vector<V3> at;std::vector<std::pair<V3,double>> ball;double reach=0,lane=0,near=0,D=0;};std::vector<Whole> whole,wide;static constexpr int bits=1024,block=32;
        const auto sweep=[&](const Route& r,double reach){Whole w;w.reach=reach;w.lane=r.lane;w.D=r.D;w.near=std::min(r.D*.5,90000.);for(int q=0;q<=bits;++q)w.at.push_back(r.way(double(q)/bits));for(int b=0;b<bits;b+=block){const V3 m=(w.at[size_t(b)]+w.at[size_t(b+block)])*.5;double far=0;for(int q=b;q<=b+block;++q)far=std::max(far,(w.at[size_t(q)]-m).size());w.ball.push_back({m,far});}return w;};
        const auto meets=[&](const Whole& a,const Whole& b){const double side=a.lane+b.lane,gap=a.reach+b.reach+(a.reach>330||b.reach>330?60:15)+side;const auto end=[&](const Whole& w,int q){const double d=w.D*(q+.5)/bits;return std::min(d,w.D-d)<w.near;};
            for(size_t i=0;i<a.ball.size();++i)for(size_t j=0;j<b.ball.size();++j){if((a.ball[i].first-b.ball[j].first).size()>a.ball[i].second+b.ball[j].second+gap)continue;
                for(int q=int(i)*block;q<int(i+1)*block;++q)for(int p=int(j)*block;p<int(j+1)*block;++p){if(end(a,q)&&end(b,p))continue;const V3 o=a.at[size_t(q)],u=a.at[size_t(q+1)]-o,c=b.at[size_t(p)],v=b.at[size_t(p+1)]-c,w=o-c;const double uu=u.dot(u),uv=u.dot(v),vv=v.dot(v),uw=u.dot(w),vw=v.dot(w),det=uu*vv-uv*uv;
                    double s=det>1e-9*uu*vv?std::clamp((uv*vw-vv*uw)/det,0.,1.):0,t=vv>0?std::clamp((uv*s+vw)/vv,0.,1.):0;s=uu>0?std::clamp((uv*t-uw)/uu,0.,1.):0;const double off=(w+u*s-v*t).size();if(off<gap&&(off<gap-side||uv*uv>.8*uu*vv))return true;}}      // ways that cross need only the hulls apart, ways side by side their lanes as well
            return false;};
        const auto add=[&](int i,int j,int which,double headway,Luck& luck,const std::function<bool(V3&,V3&)>& ends={},const Stand* at_=nullptr){
            const Kind& k=kinds[size_t(which)];const bool afloat=i==j&&!place[size_t(i)].quay.empty();int no[5]={};const int most_=k.reach>1000?6:afloat?120:28;for(int turn_=0;turn_<most_;++turn_){Route r;V3 A{},B{};skip=turn_/5;tried=turn_;picked.clear();homeless=false;const size_t pads=pad.size(),held[2]={field[size_t(i)].taken.size(),field[size_t(j)].taken.size()};const auto undo=[&]{pad.resize(pads);field[size_t(i)].taken.resize(held[0]);field[size_t(j)].taken.resize(held[1]);};if(ends&&!ends(A,B)){undo();continue;}if(ends)homeless=false;r.kind=which;r.home=i;r.bodyA=place[size_t(i)].body;r.bodyB=place[size_t(j)].body;r.a=ends?A:at_?V3{}:berth(i,k);if(at_){r.slip=true;r.out=at_->out;r.aside=at_->aside;r.swing=std::max(8.,1.875*M_PI/nimble(k.reach));r.a=at_->at+at_->aside*(.5*k.beam)+at_->up*(.35*k.under)-r.lying(1);}r.b=ends?B:berth(j,k);const auto back=[&]{undo();for(int q:picked)shown[size_t(q)]=0;};if(homeless){++no[0];back();continue;}const V3 ca=world[size_t(r.bodyA)].at,cb=world[size_t(r.bodyB)].at;
            r.ua=(r.a-ca).unit();r.ub=(r.b-cb).unit();r.centre=ca;r.open=r.bodyA!=r.bodyB||k.medium==Space;r.lane=1.6*k.reach+10;r.lift=k.medium==Sea?0:std::max(12.,.8*k.reach);r.rise=std::max(8.,1.9*std::sqrt(r.lift/std::min(1.5,k.push))*1.6);r.a=r.a+V3{};
            if(r.open){const double far=(r.b-r.a).size();bool clear=false;
                const bool same=r.bodyA==r.bodyB;const V3 go=(r.b-r.a)*(1/far);      // round one world: first straight towards each other, only then up and over
                const V3 flat=(r.ua-go*r.ua.dot(go)),beside=(flat.size()>.05?flat.unit():go.cross(std::abs(go.y)<.9?V3{0,1,0}:V3{1,0,0}).unit()),other=go.cross(beside);      // the other place lies behind the planet: out to one side and round it
                for(int n=same?0:5;n<26;++n){const double g=n>=10?std::array{.45,.65,.9,1.3}[size_t((n-10)/4)]:std::array{.25,.45,.7,1.,1.5}[size_t(n%5)];V3 da=n<5?(r.ua*.6+go).unit():r.ua,db=n<5?(r.ub*.6-go).unit():r.ub;if(n>=10){const int s=(n-10+level)%4;const V3 to=(s<2?beside:other)*(s%2?-1.:1.);da=r.ua*.35+to;db=r.ub*.35+to;}r.c1=r.a+da*(far*g*(n<5?.6:1));r.c2=r.b+db*(far*g*(n<5?.6:1));clear=true;
                    for(int q=1;q<200&&clear;++q){const V3 x=r.way(q/200.);for(const World& o:world){const double h=(x-o.at).size()-o.radius;if(h<-2.e4||(q>8&&q<192&&h<1.2e5))clear=false;}}if(clear)break;}
                if(!clear){++no[3];back();continue;}r.D=0;V3 was=r.a;for(int q=1;q<=256;++q){const V3 x=r.way(q/256.);r.D+=(x-was).size();was=x;}
                r.across();
            }else{r.ra=(r.a-ca).size();r.rb=(r.b-ca).size();r.arc=std::acos(std::clamp(r.ua.dot(r.ub),-1.,1.));if(r.arc<1e-4)r.arc=(r.ua-r.ub).size();r.D=std::max(50.,std::hypot(r.arc*r.ra,r.rb-r.ra));
                r.high=k.medium==Sea?0:std::min(k.speed>1000?k.height+700.*((level+turn_)%45):k.height*((level%3==0?.55:level%3==1?1.:1.6)+.035*((level/3+turn_)%9)+.4*(turn_/6)),r.D*(.10+.01*(turn_%14)));r.climb=std::max(1.,std::min(r.D*.5,r.high*(k.speed>1000?3:7)));      // fast craft climb steeply: below 8 km they stay slow
                if(std::abs(r.rb-r.ra)>.15*r.D)r.lane*=1+2.2*(steep%6);      // a way to a place high over the ground: there another height is not another way, so each gets a lane of its own
                const V3 s=r.ua.cross(r.ub);r.side=(s.size()>1e-12?s:r.ua.cross(V3{.3,.8,.5})).unit()*-1.;
                if(afloat){r.high=r.D*(.08+.07*(turn_/7%6));r.veer=r.side*(r.D*std::array{0.,.3,-.3,.55,-.55,.8,-.8}[size_t(turn_%7)]);double D=0;V3 was=r.way(0);for(int q=1;q<=256;++q){const V3 x=r.way(q/256.);D+=(x-was).size();was=x;}r.D=D;r.climb=std::max(1.,std::min(r.D*.5,r.high*7));}
                if(at_&&turn_%5){const V3 off=at_->aside-r.ua*at_->aside.dot(r.ua);r.veer=off.unit()*(r.D*std::array{0.,.12,.25,.4,.6}[size_t(turn_%5)]);double D=0;V3 was=r.way(0);for(int q=1;q<=256;++q){const V3 x=r.way(q/256.);D+=(x-was).size();was=x;}r.D=D;r.climb=std::max(1.,std::min(r.D*.5,r.high*(k.speed>1000?3:7)));}      // from a jetty first away from the hull, then round to where it is bound
                }
            {const double bend=8*r.veer.size()/std::pow((r.b-r.a).size()+1,2);r.pace=Pace(r.D,bend>1e-9?std::clamp(nimble(k.reach)/bend,3.,k.speed):k.speed,k.push);}r.stay=std::max(k.stay*(.8+.6*luck.next()),std::min(1800.,2*M_PI*1.875/nimble(k.reach)));if(r.slip)r.stay=std::max(r.stay,2*r.swing+2*Route::slide+70);r.seed=mix(luck.s);r.period=2*(r.trip()+r.stay);
            const int most=std::max(1,int(r.period/(r.stay+2*r.rise+2*r.clear()+20)));r.count=std::clamp(int(std::ceil(r.period/headway)),1,std::min(48,most));r.uneven=.9*std::max(0.,r.period/r.count-(r.stay+2*r.rise+2*r.clear()+20));r.start=luck.next()*r.period;if(!air.free(r,k.reach)){++no[1];back();continue;}if(!apart(r,k.reach)||!past(r,k.reach)){++no[2];++crossed;back();continue;}if(r.open){const bool giant=k.reach>330;if(giant||!whole.empty()){Whole w=sweep(r,k.reach);if(std::any_of(whole.begin(),whole.end(),[&](const Whole& o){return meets(w,o);})){++no[4];++crossed;back();continue;}if(giant)whole.push_back(std::move(w));}}
            else if(k.medium==Air&&k.size>=3&&r.D>180000){Whole w=sweep(r,k.reach);if(std::any_of(wide.begin(),wide.end(),[&](const Whole& o){return meets(w,o);})){++no[4];++crossed;back();continue;}wide.push_back(std::move(w));}
            air.take(r,k.reach);if(r.slip)for(int q=1;q<=4;++q)air.put(r.a+r.lying(q/4.),k.reach);++level;if(!r.open&&std::abs(r.rb-r.ra)>.15*r.D)++steep;route.push_back(r);return true;}++left;if(std::getenv("PERI_TRAFFIC_TELL"))std::fprintf(stderr,"PERI_TRAFFIC: failed %d %d kind %d size %d medium %d: no field %d, air taken %d, wall %d, world %d, giant %d\n",i,j,k.id,k.size,k.medium,no[0],no[1],no[2],no[3],no[4]);return false;};
        const auto pick=[&](double D,int medium,int large,Luck& luck){double sum=0;int best=-1;for(size_t q=0;q<kinds.size();++q){const Kind& k=kinds[q];if(k.share<=0||k.medium!=medium||D<k.low||D>k.high||k.size>large)continue;sum+=k.share;if(luck.next()*sum<k.share)best=int(q);}return best;};
        for(const Place& p:place){Luck luck{seedOf(p)*11+3};const double w=weight(p);const V3 u=p.mid.unit(),e=(std::abs(u.y)<.9?V3{0,1,0}:V3{1,0,0}).cross(u).unit(),f=u.cross(e);      // first of all, so that every other way keeps out of these rings
            // Large slow craft cruise round the town in a wide ring, over its lake or its lowest roofs, one height above the other: from the middle there is always one near enough to see its shape.
            if((p.n>8||p.half>2500||!p.quay.empty())&&p.half<20000&&carries(world[size_t(p.body)],p)){std::vector<int> slow;for(size_t q=0;q<kinds.size();++q)if(kinds[q].medium==Air&&kinds[q].size>=3&&kinds[q].speed<40)slow.push_back(int(q));const int rings=slow.empty()?0:p.half>2500?3:w>.6?2:1;for(int q=0;q<rings;++q){
                const int which=slow[size_t(luck.next()*double(slow.size()))%slow.size()];const Kind& c=kinds[size_t(which)];const double R=std::clamp(p.half*(.2+.04*q),350.,1500.);double best=1e30,need=0,cx=0,cz=0;
                for(int a=0;a<81;++a){const double x=(a%9-4)*.08*p.half,z=(a/9-4)*.08*p.half;const V3 v=(p.mid+e*x+f*z).unit();const double t=top(int(&p-place.data()),v,R+c.reach+40)-p.mid.size(),cost=t+.25*std::hypot(x,z);if(cost<best)best=cost,need=t,cx=x,cz=z;}
                const V3 v=(p.mid+e*cx+f*cz).unit();Route r;r.loop=true;r.kind=which;r.home=int(&p-place.data());r.bodyA=r.bodyB=p.body;r.centre=world[size_t(p.body)].at+v*(p.mid.size()+need+c.reach+60+(2.2*c.reach+30)*q);r.spin=v*(q%2?-1.:1.);r.turned=q%2;r.from=v.cross(e).unit()*R;r.count=q?2:1+(p.half>2500);r.period=2*M_PI*R/std::min(.6*c.speed,R*nimble(c.reach));r.start=luck.next()*r.period;r.D=2*M_PI*R;r.pace.T=r.period;r.seed=mix(luck.s);
                int up=0;while(up<8&&(!air.ring(r,c.reach,R,false)||!past(r,c.reach)))r.centre=r.centre+v*(2.2*c.reach+30),++up;if(up==8)continue;air.ring(r,c.reach,R,true);route.push_back(r);}}
            // Between the decks of a floating town: slow craft that go round one deck after the other at the height of its houses or just under them, wherever a free ring lies between cells, ropes and bridges.
            if(p.quay.size()>1&&carries(world[size_t(p.body)],p)){std::vector<int> slow;for(size_t q=0;q<kinds.size();++q)if(kinds[q].medium==Air&&kinds[q].share>0&&kinds[q].size>=2&&kinds[q].speed<40&&kinds[q].reach<75)slow.push_back(int(q));int have=0;for(size_t d=0;d<p.quay.size()&&have<4&&!slow.empty();++d){const Quay& o=p.quay[(d*3+1)%p.quay.size()];bool good=false;for(int a=0;a<400&&!good;++a){
                const Kind& c=kinds[size_t(slow[size_t(a/8+int(d))%slow.size()])];const double R=o.r+c.reach+70+450*luck.next(),y=(luck.next()-.45)*420;Route r;r.loop=true;r.kind=int(&c-kinds.data());r.home=int(&p-place.data());r.bodyA=r.bodyB=p.body;r.centre=o.at+o.up*y;r.turned=have%2;r.spin=o.up*(r.turned?-1.:1.);r.from=o.up.cross(o.out).unit()*R;r.count=R>420?3:2;r.period=2*M_PI*R/std::min(.45*c.speed,R*nimble(c.reach));r.start=luck.next()*r.period;r.D=2*M_PI*R;r.pace.T=r.period;r.seed=mix(luck.s);
                if(!air.ring(r,c.reach,R,false)||!past(r,c.reach))continue;good=true;++have;air.ring(r,c.reach,R,true);route.push_back(r);if(std::getenv("PERI_TRAFFIC_TELL"))std::fprintf(stderr,"PERI_TRAFFIC: between the decks: kind %d round deck %zu, ring of %.0f m, %.0f m over it\n",c.id,(d*3+1)%p.quay.size(),R,y);}}}
        }
        // Boats of the harbours: out from a quay, along the coast or to the fishing ground, and home to the same quay, bow the same way. Only over water deep enough, clear of every other berth.
        const auto berthRoutes=[&](size_t i,const Place& p){if(p.berth.empty()||p.n<9)return;const V3 o=world[size_t(p.body)].at;const double R=10007790;Luck luck{seedOf(p)*17+9};std::vector<char> done(kinds.size(),0);
            const auto wet=[&](V3 x,int wide,double need){const V3 r=x-o,d=r*(p.mid.size()/r.dot(p.mid.unit()))-p.mid;const int a=int(std::lround(d.dot(p.ex)/p.step+.5*(p.n-1))),b=int(std::lround(d.dot(p.ez)/p.step+.5*(p.n-1)));for(int g=-wide;g<=wide;++g)for(int h=-wide;h<=wide;++h)if(!p.in(a+g,b+h)||p.wet[p.id(a+g,b+h)]<need)return false;return true;};
            std::unordered_map<std::uint64_t,std::vector<V3>> stakes;const auto cell_=[](V3 x,int a,int b,int c){return Air_::key(std::llround(x.x/4)+a,std::llround(x.y/4)+b,std::llround(x.z/4)+c);};for(const V3& q:p.stake)stakes[cell_(q,0,0,0)].push_back(q);      // piles and pier edges: no part of a hull within `keep` of one
            const auto open_=[&](V3 x,double keep){for(int a=-1;a<2;++a)for(int b=-1;b<2;++b)for(int c=-1;c<2;++c){const auto q=stakes.find(cell_(x,a,b,c));if(q!=stakes.end())for(const V3& e:q->second){const V3 d=e-x,u=x.unit();if((d-u*d.dot(u)).size()<keep)return false;}}return true;};
            std::vector<const Berth*> line;std::unordered_map<const Berth*,double> lies;for(const Berth& e:p.berth){if(e.free)line.push_back(&e);else lies[&e]=.5*e.length;}std::stable_sort(line.begin(),line.end(),[](const Berth* a,const Berth* b){return a->length<b->length;});      // lies: berths with a boat in them, and half its length
            for(const Berth* q_:line){const Berth& q=*q_;int k=-1;double sum=0;for(size_t c=0;c<kinds.size();++c){const Kind& s=kinds[c];if(std::find(q.ids.begin(),q.ids.end(),s.id)==q.ids.end()||2*s.reach>q.length*1.12||s.under+.5>q.depth||(q.clear<100&&s.reach>6))continue;const double w=done[c]?.05:s.reach;sum+=w;if(luck.next()*sum<w)k=int(c);}if(k<0){if(std::getenv("PERI_TRAFFIC_TELL"))std::fprintf(stderr,"PERI_TRAFFIC: berth of %.0f m: no boat fits\n",q.length);continue;}
                const Kind& s=kinds[size_t(k)];const V3 a=o+q.edge*R-q.quay*(.5*s.beam+.6),out=q.quay*-1.;bool good=false;Route r;int why[4]={};      // shallow, a neighbour, behind the pier, another way
                for(int turn_=0;turn_<900&&!good;++turn_){const double far=(q.clear<100?350:900)+luck.next()*(s.speed>3?2600:900)*(turn_<600?1:.4),w0=(luck.next()-.5)*2.2,w1=w0+(luck.next()<.5?-1:1)*(.35+.5*luck.next()),aside=14+30*luck.next();const bool push=turn_%3==2;      // a tight berth: it is pushed off sideways before it takes way
                    const auto to=[&](double w,double d){return a+(out*std::cos(w)+q.bow*std::sin(w))*d;};
                    const V3 K[6]={a,push?a+q.bow*(aside*.5)+out*(aside+s.reach):a+q.bow*(16+aside*.5)+out*aside,to(w0,far),to(w1,far*(.7+.5*luck.next())),push?a-q.bow*(aside*.8)+out*(aside+s.reach+4):a-q.bow*(26+aside*.7)+out*(aside+4),a};V3 T[6];for(int j=1;j<5;++j)T[j]=(K[j+1]-K[j-1])*.5;T[0]=q.bow*(aside*(push?.2:.9))+out*(push?aside:0.);T[5]=q.bow*(aside*(push?.2:.9))-out*(push?aside:0.);const double near=(K[1]-a).size()*1.3;T[1]=(K[2]-K[1]).unit()*near;T[4]=(a-q.bow*12-K[4]).unit()*near;
                    std::vector<V3> fine;std::vector<double> len{0};for(int j=0;j<5;++j)for(int m=0;m<(j==4?201:200);++m){const double t=m/200.,t2=t*t,t3=t2*t;const V3 A=j==1?T[1].unit()*(K[2]-K[1]).size()*.8:T[j],B=j==3?T[4].unit()*(K[4]-K[3]).size()*.8:T[j+1];const V3 x=K[j]*(2*t3-3*t2+1)+A*(t3-2*t2+t)+K[j+1]*(3*t2-2*t3)+B*(t3-t2);fine.push_back(o+(x-o).unit()*R);if(fine.size()>1)len.push_back(len.back()+(fine.back()-fine[fine.size()-2]).size());}
                    good=true;for(size_t j=0;j<fine.size()&&good;j+=2){const double d=(fine[j]-a).size();if(d>std::max(45.,std::min(120.,.6*q.clear)))if(!(good=wet(fine[j],d>250?1:0,s.under+.5)))++why[0];for(const auto& [e_,half]:lies){const Berth& e=*e_;const V3 y=fine[j]-(o+e.edge*R),z=a-(o+e.edge*R);const double off=5+.5*s.beam+2,along=half+.7*s.reach;if(std::abs(y.dot(e.bow))<along&&-y.dot(e.quay)<off&&-y.dot(e.quay)>-20&&!(std::abs(z.dot(e.bow))<along&&-z.dot(e.quay)<off&&(fine[j]-a).size()<.6*s.reach))good=false,++why[1];}if(d>2&&(fine[j]-a).dot(out)<-.5&&d<200)good=false,++why[2];if(good&&!p.stake.empty()&&j+1<fine.size()){V3 f=fine[j+1]-fine[j];if(f.size()<1e-6)f=q.bow;f=f.unit();if(d<14)f=q.bow;for(const double e:{-.62,0.,.62})if(good&&!open_(fine[j]-o+f*(e*s.reach),std::min(3.5,.5*s.beam)+.3))good=false,++why[1];}}
                    if(!good)continue;r=Route{};r.kind=k;r.home=int(i);r.bodyA=r.bodyB=p.body;r.centre=o;r.D=len.back();const int n=std::max(40,int(r.D/3));size_t c=0;for(int j=0;j<=n;++j){const double d=r.D*j/n;while(c+2<len.size()&&len[c+1]<d)++c;r.line.push_back(fine[c]+(fine[c+1]-fine[c])*std::clamp((d-len[c])/std::max(1e-9,len[c+1]-len[c]),0.,1.));}
                    for(size_t j=0;j<r.line.size()&&good;j+=3)if(!(good=air.clear(r.line[j],s.reach)))++why[3];}
                if(!good){++left;if(std::getenv("PERI_TRAFFIC_TELL"))std::fprintf(stderr,"PERI_TRAFFIC: berth of %.0f m, boat %d: no way out found: shallow %d, neighbour %d, behind the pier %d, another way %d\n",q.length,s.id,why[0],why[1],why[2],why[3]);continue;}
                for(size_t j=0;j<r.line.size();j+=2)air.put(r.line[j],s.reach);r.a=a;r.b=r.line[r.line.size()/2];r.ua=q.edge;r.ub=q.bow;r.lift=0;r.rise=0;r.ra=r.rb=R;r.pace=Pace(r.D,s.speed,std::min(s.push,.12));r.stay=std::min(s.stay,1500.)*(.5+.6*luck.next());r.period=r.stay+r.pace.T;r.start=luck.next()*r.period;r.count=1;r.seed=mix(luck.s);done[size_t(k)]=1;lies[&q]=s.reach;route.push_back(r);}};
        for(size_t i=0;i<place.size();++i)berthRoutes(i,place[i]);
        for(const Run& q:runs){const Kind& k=kinds[size_t(q.kind)];Luck luck{mix(std::uint64_t(k.id)*977+route.size())};
            if(q.body<0){if(add(q.a,q.b,q.kind,1e9,luck)){Route& r=route.back();const double slot=r.stay+2*r.rise+2*r.clear()+20;r.count=std::max(1,std::min(q.count,int(r.period/slot)));r.uneven=.9*std::max(0.,r.period/r.count-slot);}continue;}
            Route r;r.loop=true;r.kind=q.kind;r.bodyA=r.bodyB=q.body;r.centre=world[size_t(q.body)].at;const V3 pole=V3{-.28,.94,.20}.unit(),e=pole.cross(V3{1,0,0}).unit(),n=pole.cross(e);const double c=std::cos(q.tilt),z=std::sin(q.tilt);      // the plane of the rings (core.h: ringNormal)
            r.spin=(pole*c+n*z).unit();r.from=e*q.radius;r.count=q.count;r.period=2*M_PI*q.radius/q.speed;r.start=luck.next()*r.period;r.D=2*M_PI*q.radius;r.pace.T=r.period;route.push_back(r);}
        for(int i=0;i<int(place.size());++i){const Place& p=place[size_t(i)];Luck luck{seedOf(p)*23+5};
            // Boats on every water beside it: straight ways that stay over water deep enough from end to end.
            if(p.grounded()){std::vector<int> wet;for(int j=2;j+2<p.n;++j)for(int q=2;q+2<p.n;++q){bool ok=true;for(int a=-1;a<2&&ok;++a)for(int b=-1;b<2;++b)ok=ok&&p.wet[p.id(q+a,j+b)]>1.5;if(ok)wet.push_back(j*p.n+q);}
                const int many=int(std::clamp(double(wet.size())/9*p.step*p.step/1e4,wet.size()>15?6.:0.,110.));for(int q=0;q<many;++q){const double l=600*std::pow(12.,luck.next());const int k=pick(std::max(l,1100.),Sea,4,luck);if(k<0)continue;const double keel=kinds[size_t(k)].size>=3?4:2;
                    add(i,i,k,900,luck,[&](V3& A,V3& B){for(int t=0;t<60;++t){const int c0=wet[size_t(luck.next()*double(wet.size()))%wet.size()],c1=wet[size_t(luck.next()*double(wet.size()))%wet.size()];const double x0=c0%p.n,z0=c0/p.n,x1=c1%p.n,z1=c1/p.n,d=std::hypot(x1-x0,z1-z0)*p.step;
                            if(d<300||d<.4*l||d>2.5*l||luck.next()>std::exp(-.5*(p.far(x0,z0)+p.far(x1,z1))/(p.half+1200)))continue;bool ok=true;const int m=int(d/(.4*p.step))+2;double lo=1e30,hi=-1e30;for(int s=0;s<=m&&ok;++s){const int a=int(std::lround(x0+(x1-x0)*s/m)),b=int(std::lround(z0+(z1-z0)*s/m));for(int g=-1;g<2&&ok;++g)for(int h=-1;h<2;++h){const size_t at=p.id(a+g,b+h);ok=ok&&p.wet[at]>keel;const V3 v=p.dir(a+g,b+h);(void)v;lo=std::min(lo,double(p.h[at]));hi=std::max(hi,double(p.h[at]));}}
                            if(!ok||hi-lo>12)continue;const V3 o=world[size_t(p.body)].at;A=o+p.dir(x0,z0)*(p.mid.size()+p.h[size_t(c0)]);B=o+p.dir(x1,z1)*(p.mid.size()+p.h[size_t(c1)]);return true;}return false;});}}
        }
        // A ship or tower with jetties: a boat line from every jetty to the towns that pull most, and slow large craft round the whole of it.
        for(size_t i=0;i<place.size();++i){const Place& p=place[i];if(p.stand.empty()||!carries(world[size_t(p.body)],p))continue;Luck luck{seedOf(p)*19+7};std::vector<std::pair<double,int>> to;
            for(size_t j=0;j<place.size();++j){const Place& q=place[j];if(j==i||q.body!=p.body||!carries(world[size_t(q.body)],q)||!q.stand.empty())continue;const double D=(q.mid-p.mid).size();to.push_back({-weight(q)/std::pow(D/1e6+.02,.8),int(j)});}
            std::sort(to.begin(),to.end());const size_t many=std::min<size_t>(to.size(),10);
            for(size_t n=0;n<p.stand.size()&&many;++n){bool good=false;for(size_t o=0;o<many&&!good;++o){const int j=to[(n+o)%many].second;const double D=(place[size_t(j)].mid-p.mid).size();std::vector<int> fit;for(size_t q=0;q<kinds.size();++q){const Kind& k=kinds[q];if(k.medium==Air&&k.share>0&&2*k.reach<=p.stand[n].length&&k.beam<=p.stand[n].width&&D<k.high*4)fit.push_back(int(q));}
                    if(fit.empty())continue;good=add(int(i),j,fit[size_t(luck.next()*double(fit.size()))%fit.size()],420,luck,{},&p.stand[n]);}}
            std::vector<int> slow;for(size_t q=0;q<kinds.size();++q)if(kinds[q].medium==Air&&kinds[q].size>=3&&kinds[q].speed<40&&kinds[q].share>0)slow.push_back(int(q));
            for(int q=0;q<2&&!slow.empty();++q){const Kind& c=kinds[size_t(slow[size_t(luck.next()*double(slow.size()))%slow.size()])];const V3 u=p.mid.unit(),e=(std::abs(u.y)<.9?V3{0,1,0}:V3{1,0,0}).cross(u).unit();const double R=p.half+c.reach+220+260*q;
                Route r;r.loop=true;r.kind=int(&c-kinds.data());r.home=int(i);r.bodyA=r.bodyB=p.body;r.turned=q%2;r.spin=u*(q%2?-1.:1.);r.from=u.cross(e).unit()*R;r.count=2;r.period=2*M_PI*R/std::min(.6*c.speed,R*nimble(c.reach));r.start=luck.next()*r.period;r.D=2*M_PI*R;r.pace.T=r.period;r.seed=mix(luck.s);
                for(int up=0;up<12;++up){r.centre=world[size_t(p.body)].at+p.mid+u*((q?-.3:.35)*p.half+(up%2?-1.:1.)*(up+1)/2*(1.1*c.reach+40));if(!air.ring(r,c.reach,R,false)||!past(r,c.reach))continue;air.ring(r,c.reach,R,true);route.push_back(r);break;}}}
        const int n=int(place.size());struct Pair {double pull;int i,j;double D;};std::vector<Pair> all;
        for(int i=0;i<n;++i)for(int j=i+1;j<n;++j){const Place &p=place[size_t(i)],&q=place[size_t(j)];const bool same=p.body==q.body;if(!p.stand.empty()||!q.stand.empty())continue;
            const double D=same?std::hypot(std::acos(std::clamp(p.mid.unit().dot(q.mid.unit()),-1.,1.))*p.mid.size(),p.mid.size()-q.mid.size()):((world[size_t(p.body)].at+p.mid)-(world[size_t(q.body)].at+q.mid)).size();if(D<1500)continue;all.push_back({weight(p)*weight(q)/std::pow(D/1e6+.02,same?.35:.15),i,j,D});}
        std::sort(all.begin(),all.end(),[](const Pair& a,const Pair& b){return a.pull>b.pull;});std::vector<int> near(place.size(),0),far(place.size(),0);
        for(const Pair& q:all){const Place &a=place[size_t(q.i)],&b=place[size_t(q.j)];const bool same=a.body==b.body;auto& have=same?near:far;const int most=same?6:4;if(have[size_t(q.i)]>=most&&have[size_t(q.j)]>=most)continue;
            Luck luck{seedOf(a)^(seedOf(b)*3)};const int big=weight(a)*weight(b)>.6?4:3;const bool air=same&&carries(world[size_t(a.body)],a)&&carries(world[size_t(a.body)],b);
            for(int turn=0;turn<2;++turn){const int k=pick(air?q.D:std::max(q.D,5.1e6),air?Air:Space,std::max(big,air?0:3),luck);if(k<0)continue;add(q.i,q.j,k,std::clamp((same?420:600)/std::max(.3,q.pull)*(turn?2.5:1),150.,3600.),luck);}
            ++have[size_t(q.i)];++have[size_t(q.j)];}
        // Short hops within and around every place: the busier the larger it is.
        for(int i=0;i<n;++i){const Place& p=place[size_t(i)];if(!p.stand.empty())continue;Luck luck{seedOf(p)*7+5};
            if(!p.quay.empty()){const size_t many=p.quay.size();for(size_t q=0;q<many*4&&many>1;++q){const int k=pick(3000,Air,2,luck);if(k<0)break;const Kind& own=kinds[size_t(k)];      // from one deck to another
                    add(i,i,k,240+400*luck.next(),luck,[&](V3& a,V3& b){const size_t s=q%many,o=(s+1+size_t(luck.next()*double(many-1)))%many;if(o==s)return false;a=moor(p.quay[s],own,mix(luck.s));luck.next();b=moor(p.quay[o],own,mix(luck.s));return true;});}continue;}const double w=weight(p);const int m=int(std::clamp(6*w*w,5.,60.));const V3 u=p.mid.unit(),e=(std::abs(u.y)<.9?V3{0,1,0}:V3{1,0,0}).cross(u).unit(),f=u.cross(e);
            for(int q=0;q<m;++q){const int k=pick(3000,Air,2,luck);if(k<0)break;const Kind& own=kinds[size_t(k)];add(i,i,k,300+500*luck.next(),luck,[&](V3& a,V3& b){for(V3* x:{&a,&b}){if(own.reach>9&&field[size_t(i)].taken.size()<14&&land(i,own,*x))continue;const double c=luck.next()*2*M_PI,r=p.half*(.08+.9*std::sqrt(luck.next()));const V3 v=(p.mid+e*(r*std::cos(c))+f*(r*std::sin(c))).unit();*x=world[size_t(p.body)].at+v*(top(int(&p-place.data()),v,own.reach)+own.under+2);}return (a-b).size()>300;});}
            if(p.body==0&&!p.grounded()&&std::abs(p.mid.size()-sea)<150)for(int q=0;q<3*m;++q){                       // it lies on the sea: boats, from one mooring to another
                const double l=1500*std::pow(20.,luck.next());const int k=pick(l,Sea,4,luck);if(k<0)continue;
                add(i,i,k,600,luck,[&](V3& A,V3& B){const double c=luck.next()*2*M_PI,h=p.half*(.02+.5*luck.next()*luck.next()),g=c+(luck.next()-.5)*2.2;const V3 c0=world[size_t(p.body)].at,x=(p.mid+e*(h*std::cos(c))+f*(h*std::sin(c))),y=x+e*(l*std::cos(g))+f*(l*std::sin(g));A=c0+x.unit()*sea;B=c0+y.unit()*sea;return true;});}}
        // The berth paths test the same occupied air grid as all the existing traffic.
        if(trailing)berthRoutes(place.size(),allPlaces.back());
    }
    int ships()const{int n=0;for(const Route& r:route)n+=r.count;return n;}
};
}
