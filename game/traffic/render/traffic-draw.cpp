// Travelling ships: every craft is its exact solid body (craft.hpp), lit by the suns of the world it is near, with its own shadow and the planets' shadows.
// Small ships are drawn once from rays fixed to the ship and spread over the pixels they cover, so they neither flicker nor vanish; large ones are asked pixel by pixel.
#include <vector>
#include "civ-lampvalue.hpp"
#include "traffic.hpp"
#include "world-traffic.hpp"
#include "screen-size.hpp"
#include "ephemeris.hpp"
#include "craft.hpp"
#include <array>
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
struct Tile {std::once_flag once;std::vector<std::array<float,4>> at;};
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
struct Seen {Livery livery;const Body* body;Pose pose;V3 mid;double away,px,reachPx;Box box;bool small;Light light;V3 up;double air,day,lamps;P soil,glow;std::shared_ptr<Tile> tile;std::vector<std::pair<const Body*,Pose>> over;};      // over: ships that stand on it or hang above it and throw their shadow; lamps: how far they are switched on, 1 at night
          // mid: from the eye, metres
}
const Plan& planned(){return *fleet().plan;}
const std::vector<World>& worlds(){return fleet().world;}
std::vector<Clearing> clearings(int body){std::vector<Clearing> out;if(!on())return out;for(const Pad& q:planned().pad)if(q.body==body){const V3 at=q.at-worlds()[size_t(body)].at;out.push_back({{at.x,at.y,at.z},{q.up.x,q.up.y,q.up.z},{q.ahead.x,q.ahead.y,q.ahead.z},.99*(q.r<16?20.:q.r<36?42.:74.),(q.r<16?20.:q.r<36?42.:74.)+15,padOf(fleet(),q)&&padOf(fleet(),q)->id%10>3});}return out;}
struct Picture {
    std::array<double,14> key;Camera cam;V3 f,r,u,eye;double pixel;std::vector<Seen> ship;struct Spark {double x,y;float away;P light;};std::vector<Spark> spark;
    V3 ray(double x,double y)const{return f+r*((2*x+1-cam.w)*pixel)+u*((cam.h-1-2*y)*pixel);}
    // Light that comes back from one ray of ship s: false when it passes.
    bool shade(const Seen& s,V3 d,double width,P& light,double& t)const{
        const auto in=[&](V3 a){return P{a.dot(s.pose.right),a.dot(s.pose.up),a.dot(s.pose.ahead)};};
        const V3 base=s.mid-(s.pose.right*s.body->mid.x+s.pose.up*s.body->mid.y+s.pose.ahead*s.body->mid.z);const P way=in(d);const double go=std::max(0.,s.away-1.05*s.body->reach);const P o=in(V3{}-base)+way*go;
        craft::Seen hit;hit.t=2.2*s.body->reach+(go>0?0:s.away);if(!s.body->c.trace(o,way,0,hit))return false;
        const P x=o+way*hit.t;craft::Look k=s.body->c.look(hit,x,width/std::max(.15,std::abs(hit.n.dot(way))));t=go+hit.t;
        if(s.livery.on)k.colour=painted(s.livery,*s.body,hit.piece,k.colour,k.normal.y);
        P sum{0,0,0};const P n=k.normal;const V3 spot=base+s.pose.right*x.x+s.pose.up*x.y+s.pose.ahead*x.z,foot=(s.pose.right*hit.n.x+s.pose.up*hit.n.y+s.pose.ahead*hit.n.z);
        const auto shadowed=[&](V3 dir){for(const auto& [b,q]:s.over){const V3 rel=spot+foot*.03-(q.at-eye),mid=q.right*b->mid.x+q.up*b->mid.y+q.ahead*b->mid.z-rel;const double along=mid.dot(dir);if(along<-b->reach||(mid-dir*along).size()>b->reach)continue;
            if(b->c.blocked({rel.dot(q.right),rel.dot(q.up),rel.dot(q.ahead)},{dir.dot(q.right),dir.dot(q.up),dir.dot(q.ahead)},1e-3,along+b->reach))return true;}return false;};const auto sun=[&](V3 dir,double flux,P tint){if(flux<=0)return;const P l=in(dir);const double c=n.dot(l);if(c<=0||hit.n.dot(l)<=0)return;if(s.body->c.blocked(x+hit.n*(.004+1e-4*s.body->reach),l,1e-3,2.5*s.body->reach)||shadowed(dir))return;sum=sum+tint*(c*flux);};
        sun(s.light.key,s.light.keyFlux,{1,.955,.89});sun(s.light.amber,s.light.amberFlux,{1,.62,.36});
        const double high=n.dot(in(s.up));double sky=1;if(!s.over.empty()&&high>.5){int shut=0;for(int i=0;i<8;++i){const double a=(i+.5)*M_PI/4,e=i&1?.45:.85;shut+=shadowed((s.pose.right*(std::cos(a)*e)+s.pose.ahead*(std::sin(a)*e)+s.up*std::sqrt(1-e*e)).unit());}sky=1-shut/8.;}      // the part of the sky a ship above leaves open
        sum=sum+P{.34,.47,.70}*(sky*s.air*s.day*.42*(.5+.5*high))+(s.soil*s.day+s.glow)*(.5-.5*high)+P{.0010,.0012,.0017};
        if(s.lamps>.02)for(const Lamp& q:s.body->lamp){const V3 to=q.at-of(x);const double d2=std::max(1.,to.dot(to)),d=std::sqrt(d2),c=to.dot(of(n))/d;if(c<=0)continue;const double face=-to.dot(q.dir)/d;      // what the body's own lamps throw on it: the towns' rule, 250 lux on white = 1 (civ-lampvalue.hpp)
            const double part=q.landing?std::pow(std::max(0.,face),12.):soft((face+.35)/.5);if(part>0)sum=sum+q.tint*(peri::civ::lampvalue::power(float(q.candela))*part*c/d2*s.lamps);}
        if(hit.pane&&s.lamps>.02)sum=sum+P{1,.84,.62}*(peri::civ::lampvalue::lit(150)*s.lamps);      // behind a window: a room with its lights on, 150 lux
        light=(craft::mul(k.colour,sum)*(1-.45*k.metal)+craft::mul(k.tint,k.colour)*(k.glow*4))*hit.through;return true;}
    void paint(const Seen& s)const{                                             // rays fixed to the ship, spread over the pixels they cover
        const int w=s.box.x1-s.box.x0,h=s.box.y1-s.box.y0;s.tile->at.assign(size_t(w*h),{0,0,0,0});const int m=s.reachPx<1.5?20:s.reachPx<4?28:44;const V3 f_=s.mid.unit(),r_=(r-f_*r.dot(f_)).unit(),u_=r_.cross(f_).dot(u)>0?r_.cross(f_):f_.cross(r_);
        const double R=s.body->reach,cell=2*R/m,one=s.away*2*pixel,width=std::max(cell,one*.5),part=cell/one;
        for(int j=0;j<m;++j)for(int i=0;i<m;++i){const double a=(i+.5)*cell-R,b=(j+.5)*cell-R;if(a*a+b*b>R*R)continue;const V3 to=s.mid+r_*a+u_*b;P light;double t;if(!shade(s,to.unit(),width,light,t))continue;
            const double z=to.dot(f);if(z<=0)continue;const double x=.5*(to.dot(r)/z/pixel+cam.w-1),y=.5*(cam.h-1-to.dot(u)/z/pixel),x0=x-.5*part+.5-s.box.x0,y0=y-.5*part+.5-s.box.y0;
            for(int v=std::max(0,int(std::floor(y0)));v<h&&v<y0+part;++v)for(int q=std::max(0,int(std::floor(x0)));q<w&&q<x0+part;++q){const double share=(std::min(q+1.,x0+part)-std::max(double(q),x0))*(std::min(v+1.,y0+part)-std::max(double(v),y0));if(share<=0)continue;auto& o=s.tile->at[size_t(v*w+q)];o[0]+=float(std::min(1.5,light.x)*share);o[1]+=float(std::min(1.5,light.y)*share);o[2]+=float(std::min(1.5,light.z)*share);o[3]+=float(share);}}
    }
};
std::shared_ptr<const Picture> prepare(const Camera& c,double seconds,int left,int right,int y0,int y1,std::vector<Box>& seen){
    seen.clear();if(!on()||c.nearBody==-2)return nullptr;const Fleet& all=fleet();if(all.plan->route.empty())return nullptr;
    const std::array<double,14> key{c.pos.x,c.pos.y,c.pos.z,c.forward.x,c.forward.y,c.forward.z,c.up.x,c.up.y,c.tanHalf,seconds,c.nearEye[0],c.nearEye[1],c.nearEye[2],double(c.w)*8192+c.h};
    static std::mutex gate;static std::array<std::shared_ptr<Picture>,24> kept;static unsigned next=0;std::shared_ptr<Picture> p;
    {std::lock_guard<std::mutex> hold(gate);for(const auto& q:kept)if(q&&q->key==key){p=q;break;}
    if(!p){p=std::make_shared<Picture>();p->key=key;p->cam=c;p->f=v3(c.forward);p->r=v3(c.right);p->u=v3(c.up);p->pixel=double(c.tanHalf)/c.h;
        p->eye=c.nearBody>=0&&c.nearBody<5?v3(world[c.nearBody].pos)*1e6+V3{c.nearEye[0],c.nearEye[1],c.nearEye[2]}*1e6:v3(c.pos)*1e6;
        const double wide=std::sqrt(1+std::pow(double(c.tanHalf),2)*(1+double(c.w)*c.w/(double(c.h)*c.h)));Light sun[5];for(int i=0;i<5;++i){const auto l=::ephemeris::at(i,seconds);sun[i]={{l.key.x,l.key.y,l.key.z},{l.amber.x,l.amber.y,l.amber.z},l.mainFlux,l.amberFlux,l.mainAngle};}
        const auto put=[&](const Body& b,const Pose& pose,bool berth,Livery livery,std::vector<std::pair<const Body*,Pose>> over={}){
            Seen s;s.livery=livery;s.over=std::move(over);s.body=&b;s.pose=pose;s.mid=s.pose.at+s.pose.right*b.mid.x+s.pose.up*b.mid.y+s.pose.ahead*b.mid.z-p->eye;s.away=s.mid.size();const double z=s.mid.dot(p->f);if(z<-b.reach||(s.away>3*b.reach&&z*wide*1.02<s.away-b.reach*2&&z<s.away/wide*.98-b.reach))return;
            s.reachPx=screen::radius(c,b.reach,s.away);if(s.reachPx<.03)return;                                          // less than a thousandth of white even in full light
            if(z<b.reach*1.05)s.box={0,c.w,0,c.h};else{const double x=.5*(s.mid.dot(p->r)/z/p->pixel+c.w-1),y=.5*(c.h-1-s.mid.dot(p->u)/z/p->pixel),q=b.reach/std::sqrt(std::max(1.,s.away*s.away-b.reach*b.reach))*(s.away/z)*wide*.5/p->pixel+1.5;s.box={int(std::floor(x-q)),int(std::ceil(x+q))+1,int(std::floor(y-q)),int(std::ceil(y+q))+1};}
            if(s.box.x1<=0||s.box.y1<=0||s.box.x0>=c.w||s.box.y0>=c.h)return;s.small=s.reachPx<9&&s.away>4*b.reach;if(s.small)s.tile=std::make_shared<Tile>();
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
            // Lamps: true candelas against the 32,000 cd/m2 of a white thing in full sun, so by day they drown by themselves.
            for(const Lamp& l:b.lamp){if(l.landing&&!berth)continue;const V3 at=s.pose.at+s.pose.right*l.at.x+s.pose.up*l.at.y+s.pose.ahead*l.at.z-p->eye,dir=(s.pose.right*l.dir.x+s.pose.up*l.dir.y+s.pose.ahead*l.dir.z).unit();const double d=at.size(),z_=at.dot(p->f);if(z_<=.05*d||d<2)continue;const double face=-at.dot(dir)/d,part=l.landing?std::pow(std::max(0.,face),12.):soft((face+.35)/.5);if(part<=0)continue;
                const double one=2*p->pixel*z_,power=l.candela*part*(1+425*double(peri::civ::lampvalue::gain())*s.lamps)/(32000*one*one*(d/z_));if(power<1e-6)continue;p->spark.push_back({.5*(at.dot(p->r)/z_/p->pixel+c.w-1),.5*(c.h-1-at.dot(p->u)/z_/p->pixel),float((d-std::min(1.,.01*d))*1e-6),l.tint*power});}
            p->ship.push_back(std::move(s));};
        std::vector<std::vector<std::pair<const Body*,Pose>>> above(all.plan->pad.size());
        for(const Route& r:all.plan->route)for(int k=0;k<r.count;++k){const Body& b=all.body[size_t(r.kind)];const Pose at=r.at(seconds,k);put(b,at,r.near(seconds,k),liveryOf(b,r.home,uint64_t(r.seed),k,all.place[size_t(r.home)].paint));
            for(size_t i=0;i<all.plan->pad.size();++i){const Pad& q=all.plan->pad[i];if((at.at-q.at).size()<2*q.r+3*b.reach)above[i].push_back({&b,at});}}
        for(size_t i=0;i<all.plan->pad.size();++i){const Pad& q=all.plan->pad[i];const PadBody* b=padOf(all,q);if(!b)continue;put(b->body,Pose{q.at,q.ahead.cross(q.up),q.up,q.ahead,q.body,false},true,Livery{},std::move(above[i]));}
        for(const Moored& m:all.plan->moored){const Body& b=all.body[size_t(m.kind)];put(b,m.at(seconds),false,liveryOf(b,m.home,m.seed,0,all.place[size_t(m.home)].paint));}      // the ones that lie at the decks of the floating towns
        std::sort(p->ship.begin(),p->ship.end(),[](const Seen& a,const Seen& b){return a.away>b.away;});auto old=std::move(kept[next%kept.size()]);kept[next++%kept.size()]=p;}}
    for(const Seen& s:p->ship)if(s.box.x0<right&&s.box.x1>left&&s.box.y0<y1&&s.box.y1>y0){if(s.small)std::call_once(s.tile->once,[&]{p->paint(s);});seen.push_back(s.box);}
    return seen.empty()?nullptr:p;}
bool draw(const Picture& p,int x,int y,int n,float* r,float* g,float* b,float* depth){
    bool any=false;for(const Seen& s:p.ship){if(y<s.box.y0||y>=s.box.y1||x>=s.box.x1||x+n<=s.box.x0)continue;const float front=float((s.away-s.body->reach)*1e-6);
        for(int i=std::max(0,s.box.x0-x);i<std::min(n,s.box.x1-x);++i){if(!(front<depth[i]))continue;
            if(s.small){const auto& o=s.tile->at[size_t((y-s.box.y0)*(s.box.x1-s.box.x0)+x+i-s.box.x0)];if(o[3]<=0)continue;const float hold=1-std::min(1.f,o[3]);r[i]=r[i]*hold+o[0];g[i]=g[i]*hold+o[1];b[i]=b[i]*hold+o[2];if(o[3]>.5f)depth[i]=float(s.away*1e-6);any=true;continue;}
            const int m=s.reachPx<30?3:s.reachPx<220?2:1;double sum[3]{},far=0;int hits=0;for(int v=0;v<m;++v)for(int q=0;q<m;++q){const V3 d=p.ray(x+i+(q+.5)/m-.5,y+(v+.5)/m-.5).unit();const double along=s.mid.dot(d);if((s.mid-d*along).size()>s.body->reach)continue;P l;double t;if(!p.shade(s,d,2*p.pixel*s.away/m,l,t)||t*1e-6>=depth[i])continue;sum[0]+=std::min(1.5,l.x);sum[1]+=std::min(1.5,l.y);sum[2]+=std::min(1.5,l.z);far+=t;++hits;}
            if(!hits)continue;const float one=1.f/(m*m),hold=1-hits*one;r[i]=r[i]*hold+float(sum[0])*one;g[i]=g[i]*hold+float(sum[1])*one;b[i]=b[i]*hold+float(sum[2])*one;if(2*hits>m*m)depth[i]=float(far/hits*1e-6);any=true;}}
    // Each lamp is spread over the pixels round it, so it keeps its light wherever it stands between them.
    for(const auto& q:p.spark){const double v=1.5-std::abs(q.y-y);if(v<=0||q.x<x-1.5||q.x>x+n+.5)continue;const auto tent=[](double a){a=std::abs(a);return a<.5?.75-a*a:a<1.5?.5*(1.5-a)*(1.5-a):0.;};const double h=tent(q.y-y);
        for(int i=std::max(0,int(std::ceil(q.x-1.5))-x);i<n&&x+i<q.x+1.5;++i){if(!(q.away<depth[i]))continue;const double w=h*tent(q.x-x-i);r[i]+=float(std::min(1.5,q.light.x*w));g[i]+=float(std::min(1.5,q.light.y*w));b[i]+=float(std::min(1.5,q.light.z*w));any=true;}}
    return any;}
}
