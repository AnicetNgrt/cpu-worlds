// Travelling ships: every craft is its exact solid body (craft.hpp), lit by the suns of the world it is near, with its own shadow and the planets' shadows.
// Hulls and moving lights share the camera aperture through every scale.
#include <vector>
#include "civ-lampvalue.hpp"
#include "traffic.hpp"
#include "world-traffic.hpp"
#include "traffic-coverage.hpp"
#include "ephemeris.hpp"
#include "craft.hpp"
#include <array>
#include <unordered_map>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <sstream>
namespace peri::traffic {
using ::civ::P;
bool on(){static const bool yes=[]{const char* q=std::getenv("PERI_TRAFFIC");return q&&*q&&*q!='0';}();return yes;}
namespace {
V3 v3(Vec a){return {a.x,a.y,a.z};}
P p_(V3 a){return {a.x,a.y,a.z};}
V3 of(P a){return {a.x,a.y,a.z};}
struct Lamp {V3 at,dir;P tint;double candela;bool landing;};
struct Paint {P colour;double f;bool mark,decal;};                 // a colour of the craft file that belongs to the owner: hull or mark colour times f; decal: also on a painted sign
struct Body {craft::Craft c;P mid;double reach;std::vector<Lamp> lamp;int trade=0;std::vector<Paint> paint;std::vector<short> coat;};
struct PadBody {int id;double r;Body body;};
// What comes up to a hull from below: soil = light of the ground in full daylight, glow = its own (lava). As linear light of a white thing in full sun = 1.
struct Ground {P soil{.120,.126,.126},glow{0,0,0};};struct About {V3 at;double half;Ground of;};
struct Fleet {std::vector<Place> place;std::vector<PadBody> pad;std::vector<Kind> kind;std::vector<Body> body;std::vector<World> world;std::unique_ptr<Plan> plan;std::array<Ground,5> ground;std::vector<About> about;};
// Which form of landing field stands here.
const PadBody* padOf(const Fleet& all,const Pad& q){std::vector<const PadBody*> fit;for(const PadBody& b:all.pad)if(b.r==q.r)fit.push_back(&b);if(fit.empty())return nullptr;      // every town builds in one or two ways, and its neighbour in others
    const std::uint64_t h=mix(std::uint64_t(q.place)*7919+77),at=mix(std::uint64_t(std::llround(q.at.x))*31+std::uint64_t(std::llround(q.at.z)));return fit[size_t((h+(at%3==0?1+h/97%std::max<std::size_t>(1,fit.size()-1):0))%fit.size())];}
int padId(const Fleet& all,const Pad& q){const PadBody* b=padOf(all,q);return b?b->id:0;}
// The table of places (places.py makes it from a package): place NAME BODY middle(3) east(3) up(3) north(3) origin(3) half ground, then rows cell I J TOP: highest thing in a square of 100 m, metres over the origin.
struct Site {Place place;V3 origin,x,y,z;double ground=0;std::vector<std::array<int,2>> cell;std::vector<float> top;};
double topOf(const Site& s,V3 dir,double reach){
    const V3 rel=dir*s.place.mid.size()-s.origin;const double X=rel.dot(s.x),Z=rel.dot(s.z);double best=-1e30,near=1e30,next=s.ground;for(size_t i=0;i<s.cell.size();++i){const double dx=(s.cell[i][0]+.5)*100-X,dz=(s.cell[i][1]+.5)*100-Z,d=dx*dx+dz*dz,r=reach+90;if(d<r*r)best=std::max(best,double(s.top[i]));if(d<near)near=d,next=s.top[i];}
    if(const Place& p=s.place;p.grounded()){const V3 d=dir*p.mid.size()-p.mid;const double I=d.dot(p.ex)/p.step+.5*(p.n-1),J=d.dot(p.ez)/p.step+.5*(p.n-1),m=std::max(1.,reach/p.step);double land=-1e30;for(int j=int(std::floor(J-m));j<=int(std::ceil(J+m));++j)for(int i=int(std::floor(I-m));i<=int(std::ceil(I+m));++i)if(p.in(i,j))land=std::max(land,double(p.h[p.id(i,j)]));if(land>-1e29)best=std::max(best,land+(p.mid-s.origin).dot(s.y));}
    if(best<-1e29)best=next+std::min(250.,.12*std::sqrt(near<1e29?near:0));return (s.origin+s.x*X+s.y*best+s.z*Z).size();}
const Fleet& fleet(){
    static const Fleet all=[]{Fleet f;const char* file=std::getenv("PERI_TRAFFIC_KINDS");const std::string name=file&&*file?file:"traffic/kinds.txt";const std::string base=name.substr(0,name.rfind('/')+1);std::ifstream in(name);std::string line;
        std::vector<std::pair<int,Lamp>> lamps;std::vector<std::pair<int,int>> trades;std::vector<std::pair<int,Paint>> paints;while(std::getline(in,line)){std::istringstream s(line);std::string word,where,medium;Kind k;if(!(s>>word))continue;if(word=="lamp"){Lamp l;int id;if(s>>id>>l.at.x>>l.at.y>>l.at.z>>l.dir.x>>l.dir.y>>l.dir.z>>l.tint.x>>l.tint.y>>l.tint.z>>l.candela>>l.landing)lamps.push_back({id,l});continue;}if(word=="hull"||word=="mark"){int id;P c;double q;if(s>>id>>c.x>>c.y>>c.z>>q)paints.push_back({id,{c,q,word=="mark",false}});continue;}if(word=="trade"){int id;if(s>>id>>where)trades.push_back({id,where=="people"?1:where=="freight"?2:where=="post"?3:where=="fish"?4:5});continue;}if(word=="pad"){int id;double r;if(s>>id>>where>>r)try{Body b{craft::Craft::load(where[0]=='/'?where:base+where),{},0};const P lo=b.c.low(),hi=b.c.high();b.mid=(lo+hi)*.5;b.reach=((hi-lo)*.5).size();f.pad.push_back({id,r,std::move(b)});}catch(const std::exception& e){std::fprintf(stderr,"PERI_TRAFFIC: %s\n",e.what());}continue;}if(word!="kind")continue;double low,high;if(!(s>>k.id>>where>>medium>>k.size>>k.speed>>k.push>>k.stay>>k.height>>low>>high>>k.share)){std::fprintf(stderr,"PERI_TRAFFIC: bad line %s\n",line.c_str());continue;}
            k.low=low*1e3;k.high=high*1e3;k.medium=medium=="sea"?Sea:medium=="river"?River:medium=="land"?Land:medium=="space"?Space:Air;
            try{Body b{craft::Craft::load(where[0]=='/'?where:base+where),{},0};const P lo=b.c.low(),hi=b.c.high();b.mid=(lo+hi)*.5;b.reach=((hi-lo)*.5).size();k.reach=b.reach;k.under=-lo.y;k.beam=hi.x-lo.x;k.foot=.5*std::hypot(hi.x-lo.x,hi.z-lo.z);f.body.push_back(std::move(b));f.kind.push_back(k);}
            catch(const std::exception& e){std::fprintf(stderr,"PERI_TRAFFIC: %s\n",e.what());}}
        // Preserve the stationary centre used by the simulation. The
        // projected reach also includes guards and blades outside the hull.
        const auto rotating=[](Body& body){
            for(const auto& g:body.c.discs){
                const double guard=g.mesh.diameter>0?std::hypot(g.R,g.H):0.;
                body.reach=std::max(body.reach,(body.mid-g.f.b).size()+std::max(guard,g.at[3][0]));
            }
        };
        for(auto& body:f.body)rotating(body);
        for(auto& pad:f.pad)rotating(pad.body);
        for(size_t i=0;i<f.kind.size();++i)for(const auto& [id,t]:trades)if(id==f.kind[i].id)f.body[i].trade=t;
        for(size_t i=0;i<f.body.size();++i){Body& b=f.body[i];for(const auto& [id,q]:paints)if(id==f.kind[i].id)b.paint.push_back(q);const auto same=[](P a,P c){return std::abs(a.x-c.x)<5e-4&&std::abs(a.y-c.y)<5e-4&&std::abs(a.z-c.z)<5e-4;};
            b.coat.assign(b.c.piece.size(),-1);for(size_t n=0;n<b.coat.size();++n)for(size_t k=0;k<b.paint.size();++k)if(same(b.c.piece[n].tint,b.paint[k].colour)){b.coat[n]=short(k);break;}
            for(auto& q:b.paint)for(const auto& m:b.c.marks)q.decal=q.decal||same(m.c,q.colour);}
        for(PadBody& q:f.pad)for(const auto& [id,l]:lamps)if(id==q.id)q.body.lamp.push_back(l);
        for(size_t i=0;i<f.body.size();++i){Body& b=f.body[i];for(const auto& [id,l]:lamps)if(id==f.kind[i].id)b.lamp.push_back(l);
            if(b.lamp.empty()){const P lo=b.c.low(),hi=b.c.high(),m=b.mid;b.lamp={{{hi.x,m.y,m.z},{1,0,0},{1,.07,.04},200,false},{{lo.x,m.y,m.z},{-1,0,0},{.08,1,.35},200,false},{{m.x,m.y,lo.z},{0,0,-1},{1,.93,.80},200,false},{{m.x,lo.y,hi.z},{0,-.34,.94},{1,.93,.80},20000,true}};}}      // a body without a list of lamps: red to port, green to starboard, white astern, one for landing
        for(int i=0;i<5;++i)f.world.push_back({v3(world[i].pos)*1e6,world[i].radius*1e6,i!=2,i==1?3e5:6e4});      // Aurelia is a deep sea of cloud: towns float 120 km over the level its radius is counted from
        std::vector<Site> site;std::vector<std::string> called_;std::vector<Post> posts;std::vector<Bulk> bulks;{const char* t=std::getenv("PERI_TRAFFIC_PLACES");std::stringstream list;{std::istringstream names(t&&*t?std::string(t):base+"places.txt");std::string one;while(std::getline(names,one,':')){std::ifstream in_(one);if(!in_)std::fprintf(stderr,"PERI_TRAFFIC: no list %s\n",one.c_str());else list<<in_.rdbuf()<<'\n';list.clear();}}      // one file for the towns that are always there, then one for each town that has come since, separated by `:`
            while(std::getline(list,line)){std::istringstream q(line);std::string word,called;q>>word;if(word=="place"){Site k;Place& p=k.place;q>>called>>p.body>>p.mid.x>>p.mid.y>>p.mid.z;for(V3* v:{&k.x,&k.y,&k.z,&k.origin})q>>v->x>>v->y>>v->z;if(q>>p.half>>k.ground){site.push_back(std::move(k));called_.push_back(called);}else std::fprintf(stderr,"PERI_TRAFFIC: bad place %s\n",called.c_str());}
                else if(word=="post"){Post p;int b;if(q>>b>>p.foot.x>>p.foot.y>>p.foot.z>>p.dir.x>>p.dir.y>>p.dir.z>>p.low>>p.high>>p.radius&&b>=0&&b<5){p.foot=p.foot+f.world[size_t(b)].at;p.dir=p.dir.unit();posts.push_back(p);}}
                else if(word=="bulk"){Bulk p;int b,round;if(q>>b>>p.at.x>>p.at.y>>p.at.z>>p.up.x>>p.up.y>>p.up.z>>p.w>>p.h>>round&&b>=0&&b<5){p.at=p.at+f.world[size_t(b)].at;p.up=p.up.unit();p.round=round;bulks.push_back(p);}}
                else if(word=="quay"){Quay k;if(q>>called>>k.at.x>>k.at.y>>k.at.z>>k.up.x>>k.up.y>>k.up.z>>k.out.x>>k.out.y>>k.out.z>>k.r)for(size_t i=0;i<called_.size();++i)if(called_[i]==called){Quay o=k;o.at=o.at+f.world[size_t(site[i].place.body)].at;site[i].place.quay.push_back(o);}}
                else if(word=="ground"){Ground k;if(q>>called>>k.soil.x>>k.soil.y>>k.soil.z>>k.glow.x>>k.glow.y>>k.glow.z)for(size_t i=0;i<called_.size();++i)if(called_[i]==called)f.about.push_back({f.world[size_t(site[i].place.body)].at+site[i].place.mid,site[i].place.half,k});}
                 else if(word=="paint"){std::array<double,6> c;if(q>>called>>c[0]>>c[1]>>c[2]>>c[3]>>c[4]>>c[5])for(size_t i=0;i<called_.size();++i)if(called_[i]==called)site[i].place.paint.push_back(c);}
                else if(word=="berth"){Berth k;int free;if(q>>called>>k.edge.x>>k.edge.y>>k.edge.z>>k.bow.x>>k.bow.y>>k.bow.z>>k.quay.x>>k.quay.y>>k.quay.z>>k.length>>k.depth>>k.clear>>free){k.free=free;int id;while(q>>id)k.ids.push_back(id);for(size_t i=0;i<called_.size();++i)if(called_[i]==called)site[i].place.berth.push_back(k);}}
                else if(word=="stand"){Stand k;if(q>>called>>k.at.x>>k.at.y>>k.at.z>>k.up.x>>k.up.y>>k.up.z>>k.out.x>>k.out.y>>k.out.z>>k.aside.x>>k.aside.y>>k.aside.z>>k.length>>k.width)for(size_t i=0;i<called_.size();++i)if(called_[i]==called){Stand o=k;o.at=o.at+f.world[size_t(site[i].place.body)].at;site[i].place.stand.push_back(o);}}
                else if(word=="stake"){V3 x;if(q>>called>>x.x>>x.y>>x.z)for(size_t i=0;i<called_.size();++i)if(called_[i]==called)site[i].place.stake.push_back(x);}
                else if(word=="eye"){int b;V3 x;if(q>>called>>b>>x.x>>x.y>>x.z)for(size_t i=0;i<called_.size();++i)if(called_[i]==called&&site[i].place.body==b)site[i].place.eye=x,site[i].place.shown=true;}
                else if(word=="cell"&&!site.empty()){int i,j;float y;if(q>>i>>j>>y){site.back().cell.push_back({i,j});site.back().top.push_back(y);}}}}
        std::vector<Run> runs;{std::ifstream list(base+"runs.txt");const auto kindOf=[&](int id){for(size_t i=0;i<f.kind.size();++i)if(f.kind[i].id==id)return int(i);return -1;};const auto placeOf=[&](const std::string& n){for(size_t i=0;i<called_.size();++i)if(called_[i]==n)return int(i);return -1;};
            while(std::getline(list,line)){std::istringstream q(line);std::string word,a,b;int id=0;Run r;q>>word;if(word=="run"&&q>>id>>a>>b>>r.count){r.kind=kindOf(id);r.a=placeOf(a);r.b=placeOf(b);if(r.kind>=0&&r.a>=0&&r.b>=0)runs.push_back(r);else std::fprintf(stderr,"PERI_TRAFFIC: run left out: %s\n",line.c_str());}
                else if(word=="loop"&&q>>id>>r.body>>r.radius>>r.tilt>>r.speed>>r.count){r.kind=kindOf(id);r.radius*=1e3;r.tilt*=M_PI/180;if(r.kind>=0)runs.push_back(r);else std::fprintf(stderr,"PERI_TRAFFIC: loop left out: %s\n",line.c_str());}}}
        std::vector<Place> place;for(Site& q:site){q.place.ex=q.x;q.place.ez=q.z;}
        {std::ifstream list(base+"land.txt");std::string word,called;double step;int n;while(list>>word>>called>>step>>n){Place* at=nullptr;for(size_t i=0;i<called_.size();++i)if(called_[i]==called)at=&site[i].place;Place none;Place& p=at?*at:none;p.step=step;p.n=n;p.h.resize(size_t(n*n));p.wet.assign(size_t(n*n),0);
            for(int i=0;i<n*n;++i){list>>word;const size_t w=word.find('w');p.h[size_t(i)]=std::stof(word);if(w!=std::string::npos)p.wet[size_t(i)]=std::stof(word.substr(w+1));}}}
        const char* rough=std::getenv("PERI_TRAFFIC_ROUGH");
        {std::ifstream list(base+"ground.txt");std::string word;while(std::getline(list,word)){std::istringstream q(word);int b;Ground k;if(q>>word&&word=="world"&&q>>b>>k.soil.x>>k.soil.y>>k.soil.z>>k.glow.x>>k.glow.y>>k.glow.z&&b>=0&&b<5)f.ground[size_t(b)]=k;}}      // what the ground of each world sends up: its colour in full daylight, and its own glow
        if(!rough||!*rough){std::ifstream list(base+"fields.txt");std::string word,called;std::array<double,5> e;while(list>>word>>called>>e[0]>>e[1]>>e[2]>>e[3]>>e[4])for(size_t i=0;i<called_.size();++i)if(called_[i]==called&&site[i].place.grounded())site[i].place.fine.push_back(e);}
        for(Site& q:site){Place& p=q.place;p.built.assign(size_t(p.n*p.n),-1e9f);const V3 off=p.mid-q.origin;const double X0=off.dot(q.x),Z0=off.dot(q.z),Y0=off.dot(q.y);for(size_t c=0;c<q.cell.size();++c){const double x=(q.cell[c][0]+.5)*100-X0,z=(q.cell[c][1]+.5)*100-Z0;const int i=int(std::lround(x/std::max(1.,p.step)+.5*(p.n-1))),j=int(std::lround(z/std::max(1.,p.step)+.5*(p.n-1)));if(i>=0&&j>=0&&i<p.n&&j<p.n){float& t=p.built[size_t(j*p.n+i)];t=std::max(t,float(q.top[c]-Y0));}}}
        for(const Site& q:site)place.push_back(q.place);
        f.place=place;
        f.plan=std::make_unique<Plan>(f.world,place,f.kind,[&](int which,V3 dir,double reach){return topOf(site[size_t(which)],dir,reach);},runs,posts,bulks);
        std::fprintf(stderr,"PERI_TRAFFIC: %zu places, %zu kinds, %zu routes, %d ships, %zu landing fields, %d routes found no free air, %d tries crossed something tall\n",place.size(),f.kind.size(),f.plan->route.size(),f.plan->ships(),f.plan->pad.size(),f.plan->left,f.plan->crossed);
        if(rough&&*rough)if(std::FILE* out=std::fopen(rough,"w")){for(const auto& e:f.plan->rough)std::fprintf(out,"rough %s %.1f %.1f %.0f\n",called_[size_t(e[0])].c_str(),e[1],e[2],e[3]);std::fclose(out);}
        if(const char* q=std::getenv("PERI_TRAFFIC_TELL"))if(std::FILE* out=std::fopen(q,"w")){for(size_t i=0;i<place.size();++i)std::fprintf(out,"place %zu %d %.3f %.3f %.3f %.1f\n",i,place[i].body,place[i].mid.x,place[i].mid.y,place[i].mid.z,place[i].half);
            for(const Moored& m:f.plan->moored){const V3 x=m.bow-m.in*m.half;std::fprintf(out,"moored %d %s %d %.3f %.3f %.3f in %.6f %.6f %.6f half %.1f\n",f.kind[size_t(m.kind)].id,called_[size_t(m.home)].c_str(),m.body,x.x,x.y,x.z,m.in.x,m.in.y,m.in.z,m.half);}
            for(const Pad& q:f.plan->pad)std::fprintf(out,"pad %d %.3f %.3f %.3f %.0f %.6f %.6f %.6f %d %d %.6f %.6f %.6f\n",q.body,q.at.x,q.at.y,q.at.z,q.r,q.up.x,q.up.y,q.up.z,padId(f,q),q.place,q.ahead.x,q.ahead.y,q.ahead.z);
            for(size_t i=0;i<f.plan->route.size();++i){const Route& r=f.plan->route[i];std::fprintf(out,"route %zu kind %d worlds %d %d km %.1f trip %.0f s ships %d from %.3f %.3f %.3f to %.3f %.3f %.3f\n",i,f.kind[size_t(r.kind)].id,r.bodyA,r.bodyB,r.D/1e3,r.trip(),r.count,r.a.x,r.a.y,r.a.z,r.b.x,r.b.y,r.b.z);
                for(int k=0;k<r.count;++k){const Pose s=r.at(20297,k);std::fprintf(out,"ship %zu %d %.3f %.3f %.3f ahead %.5f %.5f %.5f %d\n",i,k,s.at.x,s.at.y,s.at.z,s.ahead.x,s.ahead.y,s.ahead.z,int(s.moving));}
                for(int k=0;k<r.count;++k){const Pose s=r.at(20580,k);std::fprintf(out,"night %zu %d %.3f %.3f %.3f ahead %.5f %.5f %.5f %d\n",i,k,s.at.x,s.at.y,s.at.z,s.ahead.x,s.ahead.y,s.ahead.z,int(s.moving));}
                if(!r.loop){int who=0;const double t0=r.leaves(20297,who);for(int j=-1;j<14;++j){const double when=t0+j*4;const Pose s=r.at(when,who);std::fprintf(out,"track %zu %.3f %.3f %.3f %.3f ahead %.5f %.5f %.5f\n",i,when,s.at.x,s.at.y,s.at.z,s.ahead.x,s.ahead.y,s.ahead.z);}}}std::fclose(out);}
        return f;}();
    return all;}
struct Light {V3 key,amber;double keyFlux,amberFlux,angle;};

// The colours of an owner: hull and mark (linear), and what use has done to them. Owners are the houses of a ship's home place, so a town's fleet belongs together; the shapes and their light and shade stay the craft's own.
struct Livery {P hull,mark;double age=0;bool on=false;};
Livery liveryOf(const Body& b,int home,uint64_t seed,int which,const std::vector<std::array<double,6>>& own){
    if(!b.trade||b.paint.empty())return {};static constexpr double c[12][6]={{.76,.74,.68,.60,.05,.03},{.72,.62,.42,.02,.24,.27},{.18,.38,.60,.80,.79,.74},{.80,.48,.05,.03,.05,.13},{.54,.08,.045,.78,.70,.52},{.09,.35,.25,.86,.60,.07},{.05,.12,.38,.86,.32,.03},{.78,.27,.17,.80,.78,.72},{.52,.72,.58,.03,.18,.09},{.26,.12,.38,.82,.56,.10},{.70,.73,.76,.03,.13,.42},{.30,.33,.24,.82,.36,.04}};
    const auto mix_=[](uint64_t x){x^=x>>31;x*=0x9E3779B97F4A7C15ull;x^=x>>29;x*=0xBF58476D1CE4E5B9ull;return x^(x>>32);};
    // a few houses a place: post has one for the whole town, fishers paint as they like, the others share five
    const uint64_t h=b.trade==3?mix_(uint64_t(home)*97+3):b.trade==4?mix_(seed*31+uint64_t(which)*7+uint64_t(home)):mix_(uint64_t(home)*97+11+seed%5*5+uint64_t(b.trade==2));double q[6];for(int i=0;i<6;++i)q[i]=own.empty()?c[h%12][i]:own[h%own.size()][size_t(i)];
    if(own.empty())for(int i=0;i<6;i+=3){const double m=.2126*q[i]+.7152*q[i+1]+.0722*q[i+2];for(int j=0;j<3;++j)q[i+j]+=.35*(m-q[i+j]);}      // paint out in the sun and the salt is never as strong as in the tin
    const double wear=double(mix_(seed+uint64_t(which)*101)%1000)/1000;return {{q[0],q[1],q[2]},{q[3],q[4],q[5]},(b.trade==2||b.trade==4?.35:.1)+.45*wear,true};}
// The colour that came back from a piece is its own paint, lighter or darker, and what lies on it (dust, rust, grime). Only the paint is changed for the owner's.
P painted(const Livery& v,const Body& b,int piece,P c,double upward){
    const double y=.2126*c.x+.7152*c.y+.0722*c.z;if(piece<0||size_t(piece)>=b.coat.size()||y<=0)return c;double least=1e30,share=0;P rest{0,0,0};const Paint* own=nullptr;
    const auto ask=[&](const Paint& q,double most){const P t=q.colour;double k=1.6;if(t.x>.004)k=std::min(k,c.x/t.x);if(t.y>.004)k=std::min(k,c.y/t.y);if(t.z>.004)k=std::min(k,c.z/t.z);const P o=c+t*-k;const double left=std::abs(o.x)+std::abs(o.y)+std::abs(o.z);if(left<least&&left<most*(c.x+c.y+c.z))least=left,share=k,rest=o,own=&q;};
    if(b.coat[size_t(piece)]>=0)ask(b.paint[size_t(b.coat[size_t(piece)])],9);for(const Paint& q:b.paint)if(q.decal)ask(q,.08);if(!own)return c;
    P out=(own->mark?v.mark:v.hull)*(own->f*share);const double m=.2126*out.x+.7152*out.y+.0722*out.z,sunny=v.age*.35*soft((upward-.1)/.7);out=out*(1-sunny)+P{m*1.12+.05,m*1.10+.05,m*1.04+.05}*sunny;return out+rest;}      // bleached above
struct Seen {Livery livery;const Body* body;Pose pose;V3 mid;double away,frequency;Box box;coverage::Support support;Light light;V3 up;double air,day,lamps;P soil,glow;std::vector<std::pair<const Body*,Pose>> over;};      // over: ships that stand on it or hang above it and throw their shadow; lamps: how far they are switched on, 1 at night
          // mid: from the eye, metres
}
const Plan& planned(){return *fleet().plan;}
const std::vector<World>& worlds(){return fleet().world;}
std::vector<Clearing> clearings(int body){std::vector<Clearing> out;if(!on())return out;for(const Pad& q:planned().pad)if(q.body==body){const V3 at=q.at-worlds()[size_t(body)].at;out.push_back({{at.x,at.y,at.z},{q.up.x,q.up.y,q.up.z},{q.ahead.x,q.ahead.y,q.ahead.z},.99*(q.r<16?20.:q.r<36?42.:74.),(q.r<16?20.:q.r<36?42.:74.)+15,padOf(fleet(),q)&&padOf(fleet(),q)->id%10>3});}return out;}
struct Picture {
    std::array<double,22> key;Camera cam;V3 f,r,u,eye;double pixel;std::vector<Seen> ship;
    // A planetary limb can carry tens of thousands of unresolved lights
    // behind it. Project the possible support immediately. Only a detector
    // whose real foreground lies beyond the ray origin can see its source.
    // Publish the exact ray result once for all such detectors of this frame.
    struct Spark {
        double x,y;
        mutable double away;
        mutable P energy;
        mutable V3 direction;
        double front=0;
        int actor=-1,piece=-1;
        mutable bool hidden=false;
    };
    std::vector<Spark> spark;
    std::unique_ptr<std::once_flag[]> resolved;
    static constexpr int side=32;
    struct Group {
        static constexpr int span=4,across=side/span;
        unsigned stop[across*across+1]{};
        std::vector<unsigned> ids;
        static int address(int x,int y){return (y%side/span)*across+x%side/span;}
    };
    struct Bin {
        std::vector<unsigned> hulls,lamps;
        std::unique_ptr<Group> bright;
    };
    std::vector<Bin> bins;
    DetectorCover visible;
    int across=0;
    const Bin& bin(int x,int y)const{return bins[size_t(y/side)*across+x/side];}
    template<class Add> void cover(Box b,const Add& add){
        visible.add(b);
        const int right=std::min(cam.w,b.x1),bottom=std::min(cam.h,b.y1);
        for(int y=std::max(0,b.y0)/side;y*side<bottom;++y)
            for(int x=std::max(0,b.x0)/side;x*side<right;++x)
                add(bins[size_t(y)*across+x]);
    }
    static Box lampBox(const Spark& q){
        constexpr double r=coverage::radius;
        return {int(std::floor(q.x-r)),int(std::ceil(q.x+r))+1,
                int(std::floor(q.y-r)),int(std::ceil(q.y+r))+1};
    }
    // The light's own ray determines hull occlusion. A hull at a
    // neighbouring detector centre cannot stand in for that ray.
    bool shadowed(const Spark& q)const{
        const int x=std::clamp(int(q.x+.5),0,cam.w-1),y=std::clamp(int(q.y+.5),0,cam.h-1);
        for(unsigned j:bin(x,y).hulls){
            const auto& s=ship[j];
            if(q.away<=s.away-s.body->reach)break;
            const double along=s.mid.dot(q.direction);
            if(along<-s.body->reach||(s.mid-q.direction*along).size()>s.body->reach)continue;
            const auto local=[&](V3 p){return P{p.dot(s.pose.right),p.dot(s.pose.up),p.dot(s.pose.ahead)};};
            const double skip=std::max(0.,along-s.body->reach-.01);
            const P start=local(eye-s.pose.at+q.direction*skip);
            if(q.away>skip+.001&&s.body->c.blocked(start,local(q.direction),1e-5,q.away-skip-.001))return true;
        }
        return false;
    }
    // Area seen along one direction in the craft's local frame. The
    // rounded box is the Minkowski sum of a smaller box and a sphere.
    // These are projected physical areas in m², independent of the lens.
    static double luminousArea(const craft::Piece& q,P direction){
        if(q.shape==craft::RoundBox){
            const auto v=q.f.turn(direction);
            const double r=q.r,x=q.h.x-r,y=q.h.y-r,z=q.h.z-r;
            const auto sin_=[](double t){return std::sqrt(std::max(0.,1.-t*t));};
            return 4.*(y*z*std::abs(v.x)+x*z*std::abs(v.y)+x*y*std::abs(v.z))+
                   4.*r*(x*sin_(v.x)+y*sin_(v.y)+z*sin_(v.z))+M_PI*r*r;
        }
        if(q.shape!=craft::Exact)return 0.;
        const auto& s=q.s;
        const double a=s.u.dot(direction),b=s.v.dot(direction),c=s.w.dot(direction);
        const auto h=s.h;
        if(s.kind==::civ::Oval){
            const double x=h.y*h.z*a,y=h.x*h.z*b,z=h.x*h.y*c;
            return M_PI*std::sqrt(x*x+y*y+z*z);
        }
        if(s.kind==::civ::Cylinder)return M_PI*h.x*h.z*std::abs(b)+4.*h.y*std::hypot(h.x*c,h.z*a);
        return 0.;
    }
    V3 centre(const Seen& s,const craft::Piece& part)const{
        const P delta=part.mid-s.body->mid;
        return s.mid+s.pose.right*delta.x+s.pose.up*delta.y+s.pose.ahead*delta.z;
    }
    double resolvedElsewhere(const Seen& s,const craft::Piece& part,V3 offset)const{
        if(!(part.glow>0.)||craft::Craft::filament(part))return 0.;
        const double z=offset.dot(f);
        if(!(z>0.))return 0.;
        // The hull is adaptively sampled. Refine emission only if the
        // physical body of a lamp is smaller than that quadrature.
        const double frequency=std::max(1.,s.frequency);
        const double visible=part.reach.size()*frequency/(z*pixel);
        if(visible>=1.5)return 0.;
        return 1.-craft::step(.25,1.5,visible);
    }
    void lightsOf(unsigned actor){
        const auto& s=ship[actor];
        const auto& craft_=s.body->c;
        const double skip=std::max(0.,s.away-1.05*s.body->reach);
        for(int i:craft_.glowing){
            const auto& part=craft_.piece[i];
            const V3 at=centre(s,part);
            if(!(resolvedElsewhere(s,part,at)>0.))continue;
            const double focal=.5/(pixel*at.dot(f));
            const double x=.5*(cam.w-1)+focal*at.dot(r),y=.5*(cam.h-1)-focal*at.dot(u);
            constexpr double edge=coverage::radius;
            if(x< -edge||y< -edge||x>cam.w-1+edge||y>cam.h-1+edge)continue;
            spark.push_back({x,y,skip,{},{},skip,int(actor),i});
        }
    }
    void resolve(const Spark& q)const{
        if(q.actor>=0){
            q.hidden=true;
            const auto& s=ship[unsigned(q.actor)];
            const auto& craft_=s.body->c;
            const auto& part=craft_.piece[unsigned(q.piece)];
            const auto local=[&](V3 v){return P{v.dot(s.pose.right),v.dot(s.pose.up),v.dot(s.pose.ahead)};};
            const P origin=s.body->mid-local(s.mid);
            const V3 at=centre(s,part);
            const double fraction=resolvedElsewhere(s,part,at);
            const double d=at.size();const V3 direction=at*(1./d);
            const P way=local(direction);
            const double area=luminousArea(part,way);
            if(!(area>0.))return;
            const P begin=origin+way*q.front;
            craft::Seen hit;
            hit.t=d-q.front+part.reach.size();
            if(!craft_.trace(begin,way,0.,hit)||hit.piece!=q.piece)return;
            const auto k=craft_.look(hit,begin+way*hit.t,std::sqrt(area));
            q.energy=craft::mul(k.tint,k.colour)*(4.*k.glow*hit.through*fraction*area/(d*d));
            q.away=q.front+hit.t;
            q.direction=direction;
        }
        q.hidden=shadowed(q);
    }

    // Split only crowded bins. Appending in source order keeps even the
    // rounding of the light sum independent of this acceleration.
    void partition(unsigned id){
        auto& b=bins[id];
        if(b.lamps.size()<32)return;
        auto& g=*(b.bright=std::make_unique<Group>());
        const int ox=int(id%unsigned(across))*side,oy=int(id/unsigned(across))*side;
        const auto visit=[&](const auto& put){
            for(unsigned i:b.lamps){
                const auto box=lampBox(spark[i]);
                const int left=std::max(0,box.x0-ox),right=std::min(side,box.x1-ox);
                const int top=std::max(0,box.y0-oy),bottom=std::min(side,box.y1-oy);
                for(int y=top/Group::span;y*Group::span<bottom;++y)
                    for(int x=left/Group::span;x*Group::span<right;++x)put(y*Group::across+x,i);
            }
        };
        visit([&](int at,unsigned){++g.stop[at+1];});
        unsigned next[Group::across*Group::across];
        for(int j=0;j<Group::across*Group::across;++j){
            next[j]=g.stop[j];g.stop[j+1]+=g.stop[j];
        }
        g.ids.resize(g.stop[Group::across*Group::across]);
        visit([&](int at,unsigned i){g.ids[next[at]++]=i;});
        std::vector<unsigned>().swap(b.lamps);
    }
    void index(){
        visible.reset(cam.w,cam.h);
        across=(cam.w+side-1)/side;
        bins.resize(size_t(across)*((cam.h+side-1)/side));
        for(unsigned i=0;i<ship.size();++i)
            cover(ship[i].box,[&](Bin& q){q.hulls.push_back(i);});
        for(auto& q:spark)q.front=q.away;
        for(unsigned i=0;i<ship.size();++i)lightsOf(i);
        resolved=std::make_unique<std::once_flag[]>(spark.size());
        for(unsigned i=0;i<spark.size();++i)
            cover(lampBox(spark[i]),[&](Bin& q){q.lamps.push_back(i);});
        for(unsigned i=0;i<bins.size();++i)partition(i);
    }

    V3 ray(double x,double y)const{return f+r*((2*x+1-cam.w)*pixel)+u*((cam.h-1-2*y)*pixel);}
    // Both the detector and sunlight see the same blades and screen
    // geometry over the same shutter. The origin of a primary ray may
    // have been advanced through empty space. Retain its full footprint.
    template<class Hit> void blades(const Body& body,P o,P d,double near,double far,
                                    double angle,double advance,const Hit& hit)const{
        for(const auto& g:body.c.discs){
            craft::rotorImage(g,g.f.in(o),g.f.turn(d),near,far,angle,[&](double share,P p,P& paint){
                const double r=std::hypot(p.x,p.z);
                paint=craft::mix(paint,P{.62,.58,.46},craft::step(g.at[3][0]*.905,g.at[3][0]*.925,r));
                return g.during(share,std::atan2(p.x,p.z),key[13]);
            },.88,hit,advance);
        }
    }
    double open(const Body& body,P o,P d,double far)const{
        double left=1.;
        blades(body,o,d,1e-3,far,.0093,0,[&](double share,double,P,P,double,double){left*=1.-share;});
        return left;
    }
    struct Partial {
        double t,share;P light;int member=-1;
        double deferred=0,width=0;
        int actor=-1;
        bool pane=false,cap=false;
        P position{},normal{};
    };
    using Fragments=std::vector<Partial>;

    // Each sub-ray settles opaque depth and the transmission of every
    // foreground layer first. For a member smaller than one detector use
    // these exact visible weights to choose its shading point. Opaque and
    // glazed exposures remain separate, as do different craft and parts.
    struct Response {
        struct Item {
            int actor,piece;
            bool pane,cap;
            double weight=0,width=0;
            P position{},normal{};
        };
        std::unordered_map<std::uint64_t,unsigned> lookup;
        std::vector<Item> items;
        void add(const Partial& h,double measure){
            const double area=h.deferred*measure;
            if(!(area>0.))return;
            const auto key=(std::uint64_t(h.actor)<<34)|(std::uint64_t(h.member)<<2)|(unsigned(h.cap)<<1)|unsigned(h.pane);
            const auto where=lookup.emplace(key,unsigned(items.size()));
            if(where.second)items.push_back({h.actor,h.member,h.pane,h.cap});
            auto& item=items[where.first->second];
            item.weight+=area;
            item.width+=area*h.width;
            item.position=item.position+h.position*area;
            item.normal=item.normal+h.normal*area;
        }
    };
    P expose(const Response& response)const{
        P power{};
        for(const auto& item:response.items){
            const auto& s=ship[unsigned(item.actor)];
            const auto& part=s.body->c.piece[unsigned(item.piece)];
            const auto& shape=part.s;
            P x=item.position*(1./item.weight);
            P n=(item.normal*(1./item.weight)).unit();
            // The first moment of the visible side can lie under the
            // skin. Return the sample to the true cone at its measured
            // axial coordinate before tracing any shadow or lamp ray.
            if(!item.cap){
                const auto rel=x-shape.c;
                const double y=std::clamp(shape.v.dot(rel),-shape.h.y,shape.h.y);
                const P radial=(n-shape.v*n.dot(shape.v)).unit();
                const bool cone=shape.kind==::civ::Flare;
                const double scale=cone?std::sqrt(std::max(0.,shape.s[6])):1.;
                const double taper=cone&&scale>0.?std::clamp(shape.s[2]/(2.*shape.s[6]),-1.,1.):0.;
                const double slope=shape.h.x*scale*taper/shape.h.y;
                x=shape.c+shape.v*y+radial*(shape.h.x*scale+slope*y);
                n=(radial-shape.v*slope).unit();
            }
            craft::Seen hit;
            hit.pane=item.pane;hit.piece=item.piece;
            hit.n=n;hit.ln={shape.u.dot(n),shape.v.dot(n),shape.w.dot(n)};
            const auto offset=x-shape.c;
            hit.local={shape.u.dot(offset),shape.v.dot(offset),shape.w.dot(offset)};
            auto coat=s.body->c.look(hit,x,item.width/item.weight);
            if(s.livery.on)coat.colour=painted(s.livery,*s.body,hit.piece,coat.colour,coat.normal.y);
            const V3 base=s.mid-(s.pose.right*s.body->mid.x+s.pose.up*s.body->mid.y+s.pose.ahead*s.body->mid.z);
            power=power+illuminate(s,base,x,hit,coat)*item.weight;
        }
        return power;
    }

    P illuminate(const Seen& s,V3 base,P x,const craft::Seen& hit,const craft::Look& k)const{
        const auto in=[&](V3 a){return P{a.dot(s.pose.right),a.dot(s.pose.up),a.dot(s.pose.ahead)};};
        P sum{0,0,0};const P n=k.normal;const V3 spot=base+s.pose.right*x.x+s.pose.up*x.y+s.pose.ahead*x.z,foot=(s.pose.right*hit.n.x+s.pose.up*hit.n.y+s.pose.ahead*hit.n.z);
        const auto shadowed=[&](V3 dir){for(const auto& [b,q]:s.over){const V3 rel=spot+foot*.03-(q.at-eye),mid=q.right*b->mid.x+q.up*b->mid.y+q.ahead*b->mid.z-rel;const double along=mid.dot(dir);if(along<-b->reach||(mid-dir*along).size()>b->reach)continue;
            if(b->c.blocked({rel.dot(q.right),rel.dot(q.up),rel.dot(q.ahead)},{dir.dot(q.right),dir.dot(q.up),dir.dot(q.ahead)},1e-3,along+b->reach))return true;}return false;};const auto sun=[&](V3 dir,double flux,P tint){if(flux<=0)return;const P l=in(dir);const double c=n.dot(l);if(c<=0||hit.n.dot(l)<=0)return;if(s.body->c.blocked(x+hit.n*(.004+1e-4*s.body->reach),l,1e-3,2.5*s.body->reach)||shadowed(dir))return;sum=sum+tint*(c*flux*open(*s.body,x+hit.n*.004,l,2.5*s.body->reach));};
        sun(s.light.key,s.light.keyFlux,{1,.955,.89});sun(s.light.amber,s.light.amberFlux,{1,.62,.36});
        const double high=n.dot(in(s.up));double sky=1;if(!s.over.empty()&&high>.5){int shut=0;for(int i=0;i<8;++i){const double a=(i+.5)*M_PI/4,e=i&1?.45:.85;shut+=shadowed((s.pose.right*(std::cos(a)*e)+s.pose.ahead*(std::sin(a)*e)+s.up*std::sqrt(1-e*e)).unit());}sky=1-shut/8.;}      // the part of the sky a ship above leaves open
        sum=sum+P{.34,.47,.70}*(sky*s.air*s.day*.42*(.5+.5*high))+(s.soil*s.day+s.glow)*(.5-.5*high)+P{.0010,.0012,.0017};
        if(s.lamps>.02)for(const Lamp& q:s.body->lamp){const V3 to=q.at-of(x);const double d2=std::max(1.,to.dot(to)),d=std::sqrt(d2),c=to.dot(of(n))/d;if(c<=0)continue;const double face=-to.dot(q.dir)/d;      // what the body's own lamps throw on it: the towns' rule, 250 lux on white = 1 (civ-lampvalue.hpp)
            const double part=q.landing?std::pow(std::max(0.,face),12.):soft((face+.35)/.5);if(part>0)sum=sum+q.tint*(peri::civ::lampvalue::power(float(q.candela))*part*c/d2*s.lamps);}
        if(hit.pane&&s.lamps>.02)sum=sum+P{1,.84,.62}*(peri::civ::lampvalue::lit(150)*s.lamps);      // behind a window: a room with its lights on, 150 lux
        return (craft::mul(k.colour,sum)*(1-.45*k.metal)+craft::mul(k.tint,k.colour)*(k.glow*4))*hit.through;
    }
    // Light that comes back from one ray of ship s: false when it passes.
    bool shade(const Seen& s,V3 d,double width,P& light,double& t,double far,Fragments& film)const{
        const auto in=[&](V3 a){return P{a.dot(s.pose.right),a.dot(s.pose.up),a.dot(s.pose.ahead)};};
        const V3 base=s.mid-(s.pose.right*s.body->mid.x+s.pose.up*s.body->mid.y+s.pose.ahead*s.body->mid.z);const P way=in(d);const double go=std::max(0.,s.away-1.05*s.body->reach);const P o=in(V3{}-base)+way*go;
        craft::Seen hit;hit.t=2.2*s.body->reach+(go>0?0:s.away);const bool solid=s.body->c.trace(o,way,0,hit,false,width,false,go);
        const double end=std::min(hit.t,far-go);
        if(!s.body->c.hairs.empty()&&end>0.)
            s.body->c.filaments(o,way,width,go,end,s.away+s.body->reach,[&](craft::Seen clip,P x,double share){
                if(hit.pane&&hit.paneT<clip.t){clip.pane=true;clip.through=hit.through;}
                const double span=2.*std::max(s.support.rx,s.support.ry);
                const double shareLight=1.-craft::step(.5,1.5,span);
                const double pitch=width*(go+clip.t);
                Partial point{go+clip.t,share,{},clip.piece};
                if(shareLight<1.){
                    auto coat=s.body->c.look(clip,x,pitch);
                    if(s.livery.on)coat.colour=painted(s.livery,*s.body,clip.piece,coat.colour,coat.normal.y);
                    point.light=illuminate(s,base,x,clip,coat)*(1.-shareLight);
                }
                if(shareLight>0.){
                    point.deferred=clip.through*shareLight;
                    point.actor=int(&s-ship.data());point.pane=clip.pane;point.position=x;
                    point.normal=clip.n;point.width=pitch;point.cap=std::abs(clip.ln.y)>1.-1.e-10;
                }
                film.push_back(point);
            });
        if(!s.body->c.discs.empty()&&end>0.)
            blades(*s.body,o,way,0.,end,width,go,[&](double share,double distance,P normal,P colour_,double rough,double metal){
                craft::Look coat;
                coat.colour=colour_;coat.rough=rough;coat.metal=metal;
                coat.normal=normal.size()>0?normal.unit():way*-1.;
                craft::Seen blade;
                blade.t=distance;blade.n=coat.normal;
                const auto colour=illuminate(s,base,o+way*distance,blade,coat);
                film.push_back({go+distance,share,colour});
            });

        if(!solid)return false;
        const P x=o+way*hit.t;t=go+hit.t;craft::Look k=s.body->c.look(hit,x,width*t/std::max(.15,std::abs(hit.n.dot(way))));
        if(s.livery.on)k.colour=painted(s.livery,*s.body,hit.piece,k.colour,k.normal.y);
        if(k.glow>0.){
            const auto& part=s.body->c.piece[hit.piece];
            if(luminousArea(part,way)>0.)k.glow*=1.-resolvedElsewhere(s,part,centre(s,part));
        }
        light=illuminate(s,base,x,hit,k);
        return true;
    }
    struct Surface {
        footprint::Layer<P,double> light;
        double inverse;
        Surface operator+(const Surface& t)const{return {light+t.light,inverse+t.inverse};}
        Surface operator*(double k)const{return {light*k,inverse*k};}
    };
    bool receiver(int x,int y,float& red,float& green,float& blue,float& depth)const{
        const auto& candidates=bin(x,y);
        const Group* g=candidates.bright.get();
        const int group=Group::address(x,y);
        const auto& ids=g?g->ids:candidates.lamps;
        const unsigned begin=g?g->stop[group]:0,end=g?g->stop[group+1]:unsigned(ids.size());
        if(candidates.hulls.empty()&&begin==end)return false;
        const double world=depth*1.e6;
        P power{red,green,blue};
        bool changed=false;
        // Keep indices, never pointers, as the depth-first walk appends.
        // Child storage is recycled only after that child's integral.
        struct Slice {std::size_t first,last;double rate;};
        std::vector<unsigned> selected;
        const coverage::Cell whole{double(x),double(y),1.};
        double density=0.;
        for(unsigned j:candidates.hulls){
            const auto& s=ship[j];
            if(s.away-s.body->reach>=world)break;
            if(!s.support.touches(whole))continue;
            selected.push_back(j);density=std::max(density,s.frequency);
        }
        const Slice root{0,selected.size(),density};
        const auto refine=[&](coverage::Cell q,Slice parent){
            double rate=0.;
            selected.resize(parent.last);
            for(auto i=parent.first;i<parent.last;++i){
                const unsigned j=selected[i];const auto& s=ship[j];
                if(!s.support.touches(q))continue;
                selected.push_back(j);rate=std::max(rate,s.frequency);
            }
            return Slice{parent.last,selected.size(),rate*q.side};
        };
        Fragments film;
        Response response;
        const auto sample=[&](coverage::Cell q,Slice active,double measure){
            const auto aim=ray(q.x,q.y);
            const double k=1./aim.size();
            const auto d=aim*k;
            double far=world;
            P found{0,0,0};
            film.clear();
            for(auto i=active.first;i<active.last;++i){
                const auto& s=ship[selected[i]];
                if(s.away-s.body->reach>=far)break;
                const double along=s.mid.dot(d);
                const double beam=std::sqrt(.5)*(2.*pixel*q.side*k)*(s.away+s.body->reach);
                if(along<-s.body->reach||(s.mid-d*along).size()>s.body->reach+beam)continue;
                P body;double t;
                if(shade(s,d,2*pixel*q.side*k,body,t,far,film)&&t<far&&t>0){far=t;found=body;}
            }
            Surface value{{found,far<world?0.:1.},far<world?1./far:0.};
            if(!film.empty()){
                // Crossing or mirrored rods can have equal depth. Make their
                // order independent of the acceleration structure.
                std::sort(film.begin(),film.end(),[](const auto& a,const auto& b){
                    return a.t==b.t?a.member>b.member:a.t>b.t;
                });
                double area=measure*q.side*q.side*k*k*k;
                for(auto it=film.rbegin();it!=film.rend()&&it->t<far;++it){
                    if(it->deferred>0.)response.add(*it,area*it->share);
                    area*=1.-it->share;
                }
                for(const auto& hit:film)if(hit.t<far){
                    const footprint::Layer<P,double> front{hit.light*hit.share,1.-hit.share};
                    value={front.over(value.light),hit.share/hit.t+front.clear*value.inverse};
                }
            }
            return footprint::integrate(value,q.side*q.side*k*k*k);
        };
        if(root.rate>0.){
            auto integral=coverage::integrateSet(whole,root,refine,sample);
            if(!response.items.empty())integral.total.light.power=integral.total.light.power+expose(response);
            const auto hull=integral.value();
            if(hull.inverse>0){
                power=hull.light.apply(power);
                depth=float(1.e-6/(hull.inverse+hull.light.clear/world));
                changed=true;
            }
        }
        // The beam energy is spread by the sensor and converted into
        // radiance using the solid angle of each receiving detector.
        for(unsigned i=begin;i<end;++i){
            const unsigned j=ids[i];
            const auto& q=spark[j];
            if(!(q.front<world))continue;
            const double weight=coverage::response(q.x-x)*coverage::response(q.y-y);
            if(weight<=0)continue;
            std::call_once(resolved[j],[&]{resolve(q);});
            if(q.hidden||!(q.away<world))continue;
            const auto aim=ray(x,y);const double square=aim.dot(aim);
            power=power+q.energy*(weight*square*std::sqrt(square)/(4.*pixel*pixel));
            changed=true;
        }
        if(changed){red=float(power.x);green=float(power.y);blue=float(power.z);}
        return changed;
    }

};
std::shared_ptr<const Picture> prepare(const Camera& c,double seconds,int left,int right,int y0,int y1,const DetectorCover*& seen){
    seen=nullptr;if(!on()||c.nearBody==-2)return nullptr;const Fleet& all=fleet();if(all.plan->route.empty())return nullptr;
    const std::array<double,22> key{c.pos.x,c.pos.y,c.pos.z,c.forward.x,c.forward.y,c.forward.z,c.up.x,c.up.y,c.up.z,c.right.x,c.right.y,c.right.z,
        c.tanHalf,seconds,c.nearEye[0],c.nearEye[1],c.nearEye[2],double(c.nearBody),double(c.w),double(c.h),::ephemeris::solarTime(seconds),::ephemeris::solarSpeed()};
    static std::mutex gate;static std::array<std::shared_ptr<Picture>,24> kept;static unsigned next=0;std::shared_ptr<Picture> p;
    {std::lock_guard<std::mutex> hold(gate);for(const auto& q:kept)if(q&&q->key==key){p=q;break;}
    if(!p){p=std::make_shared<Picture>();p->key=key;p->cam=c;p->f=v3(c.forward);p->r=v3(c.right);p->u=v3(c.up);p->pixel=double(c.tanHalf)/c.h;
        p->eye=c.nearBody>=0&&c.nearBody<5?v3(world[c.nearBody].pos)*1e6+V3{c.nearEye[0],c.nearEye[1],c.nearEye[2]}*1e6:v3(c.pos)*1e6;
        const coverage::Frustum frustum(p->pixel,c.w,c.h);
        Light sun[5];for(int i=0;i<5;++i){const auto l=::ephemeris::at(i,seconds);sun[i]={{l.key.x,l.key.y,l.key.z},{l.amber.x,l.amber.y,l.amber.z},l.mainFlux,l.amberFlux,l.mainAngle};}
        const auto put=[&](const Body& b,const Pose& pose,bool berth,Livery livery,std::vector<std::pair<const Body*,Pose>> over={}){
            Seen s;s.livery=livery;s.over=std::move(over);s.body=&b;s.pose=pose;s.mid=s.pose.at+s.pose.right*b.mid.x+s.pose.up*b.mid.y+s.pose.ahead*b.mid.z-p->eye;s.away=s.mid.size();const double z=s.mid.dot(p->f);
            double extent=b.reach;
            for(const auto& l:b.lamp)
                extent=std::max(extent,(l.at-of(b.mid)).size());
            if(!frustum.touches(s.mid.dot(p->r),s.mid.dot(p->u),z,extent))return;
            const double R=b.reach;
            if(!(R>0))return;
            if(z>R*1.00001){
                s.support=coverage::Support::sphere(s.mid.dot(p->r),s.mid.dot(p->u),z,R,
                                                     .5/p->pixel,.5*(c.w-1),.5*(c.h-1));
            }else s.support={.5*(c.w-1),.5*(c.h-1),double(c.w),double(c.h)};
            const auto& q=s.support;
            const auto bound=[](double n,int size){return int(std::clamp(std::floor(n),0.,double(size)));};
            s.box={bound(q.x-q.rx+.5,c.w),bound(q.x+q.rx+1.5,c.w),
                   bound(q.y-q.ry+.5,c.h),bound(q.y+q.ry+1.5,c.h)};
            if((s.box.x0>=s.box.x1||s.box.y0>=s.box.y1)&&b.lamp.empty())return;
            s.frequency=s.support.density();

            int near=0;double best=1e30;for(int i=0;i<5;++i){const double h=(s.pose.at-all.world[size_t(i)].at).size()-all.world[size_t(i)].radius;if(h<best)best=h,near=i;}
            const World& w=all.world[size_t(near)];s.light=sun[near];const V3 out=s.pose.at-w.at;s.up=out.unit();const double shell=w.radius/out.size();s.air=w.air?std::exp(-std::max(0.,best)/9000):0;s.day=std::pow(soft((s.up.dot(s.light.key)+.10)/.6),1.4)*shell*shell;
            for(int i=0;i<5;++i)for(int two=0;two<2;++two){const V3 l=two?s.light.amber:s.light.key;const V3 to=all.world[size_t(i)].at-s.pose.at;const double along=to.dot(l);if(along<=0)continue;const double off=(to-l*along).size()-all.world[size_t(i)].radius,edge=std::max(500.,along*s.light.angle);(two?s.light.amberFlux:s.light.keyFlux)*=soft(.5+.5*off/edge);}
            // Hills and walls of rock between the ship and the sun: along the way to it over the measured land of the place.
            for(const Place& q:all.place)if(q.body==near&&q.grounded()){const V3 rel=s.pose.at-w.at-q.mid;const double side=.5*(q.n-1)*q.step;if(std::abs(rel.dot(q.ex))>side||std::abs(rel.dot(q.ez))>side||rel.size()>3*side)continue;
                for(int two=0;two<2;++two){const V3 l=two?s.light.amber:s.light.key;double open=1;for(double t=q.step;t<side;t*=1.18){const V3 x=s.pose.at+l*t-w.at,d=x-q.mid;const double i=d.dot(q.ex)/q.step+.5*(q.n-1),j=d.dot(q.ez)/q.step+.5*(q.n-1);const int a=int(std::floor(i)),b=int(std::floor(j));if(!q.in(a,b)||!q.in(a+1,b+1))break;const double u=i-a,v=j-b;
                        const double land=(q.h[q.id(a,b)]*(1-u)+q.h[q.id(a+1,b)]*u)*(1-v)+(q.h[q.id(a,b+1)]*(1-u)+q.h[q.id(a+1,b+1)]*u)*v,over=x.size()-q.mid.size()-land;open=std::min(open,soft(.5+over/(20+.02*t)));if(open<=0)break;}
                    (two?s.light.amberFlux:s.light.keyFlux)*=open;}
                break;}
            {Ground k=all.ground[size_t(near)];for(const auto& q:all.about){const double part=1-soft(((s.pose.at-q.at).size()-q.half)/(q.half+3000));if(part>0){k.soil=k.soil*(1-part)+q.of.soil*part;k.glow=k.glow*(1-part)+q.of.glow*part;}}s.soil=k.soil;s.glow=k.glow*(shell*shell);}
            s.lamps=1-soft((std::max(s.day,(1-s.air)*(s.light.keyFlux>.02))-.04)/.3);
            // Candela divided by squared distance gives incident energy.
            // The urban lighting units apply once. The receiver below
            // supplies the reciprocal solid angle of its own detector.
            for(const Lamp& l:b.lamp){
                if(l.landing&&!berth)continue;
                const V3 at=s.pose.at+s.pose.right*l.at.x+s.pose.up*l.at.y+s.pose.ahead*l.at.z-p->eye;
                const double d=at.size(),z=at.dot(p->f);
                if(!(z>0&&d>0))continue;
                const double x=.5*(at.dot(p->r)/z/p->pixel+c.w-1);
                const double y=.5*(c.h-1-at.dot(p->u)/z/p->pixel);
                constexpr double r=coverage::radius;
                if(x<=-r||x>=c.w-1+r||y<=-r||y>=c.h-1+r)continue;
                const V3 dir=(s.pose.right*l.dir.x+s.pose.up*l.dir.y+s.pose.ahead*l.dir.z).unit();
                const double cos=std::clamp(-at.dot(dir)/d,-1.,1.);
                const double part=l.landing?std::pow(std::max(0.,cos),12.):soft((cos+.35)/.5);
                if(part<=0)continue;
                const double intensity=(1-s.lamps)*l.candela/32000+
                    s.lamps*M_PI*civ::lampvalue::power(float(l.candela));
                p->spark.push_back({x,y,d,l.tint*(intensity*part/(d*d)),at*(1./d)});
            }
            p->ship.push_back(std::move(s));};
        std::vector<std::vector<std::pair<const Body*,Pose>>> above(all.plan->pad.size());
        for(const Route& r:all.plan->route)for(int k=0;k<r.count;++k){const Body& b=all.body[size_t(r.kind)];const Pose at=r.at(seconds,k);put(b,at,r.near(seconds,k),liveryOf(b,r.home,uint64_t(r.seed),k,all.place[size_t(r.home)].paint));
            for(size_t i=0;i<all.plan->pad.size();++i){const Pad& q=all.plan->pad[i];if((at.at-q.at).size()<2*q.r+3*b.reach)above[i].push_back({&b,at});}}
        for(size_t i=0;i<all.plan->pad.size();++i){const Pad& q=all.plan->pad[i];const PadBody* b=padOf(all,q);if(!b)continue;put(b->body,Pose{q.at,q.ahead.cross(q.up),q.up,q.ahead,q.body,false},true,Livery{},std::move(above[i]));}
        for(const Moored& m:all.plan->moored){const Body& b=all.body[size_t(m.kind)];put(b,m.at(seconds),false,liveryOf(b,m.home,m.seed,0,all.place[size_t(m.home)].paint));}      // the ones that lie at the decks of the floating towns
        // A sample resolves all overlapping surfaces before area reduction.
        std::sort(p->ship.begin(),p->ship.end(),[](const Seen& a,const Seen& b){
            return a.away-a.body->reach<b.away-b.body->reach;
        });
        p->index();
        auto old=std::move(kept[next%kept.size()]);kept[next++%kept.size()]=p;}}
    if(!p->visible.touches(left,right,y0,y1))return nullptr;
    seen=&p->visible;
    return p;
}
bool draw(const Picture& p,int x,int y,int n,float* r,float* g,float* b,float* depth){
    if(y<0||y>=p.cam.h)return false;
    bool any=false;
    for(int i=std::max(0,-x);i<n&&x+i<p.cam.w;++i)
        any|=p.receiver(x+i,y,r[i],g[i],b[i],depth[i]);
    return any;
}
}
