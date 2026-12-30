#pragma once
// Whole fresh blocks for the engine and for the towns: `piece fresh x y z spin 1 ROW`; ROW = line (from 0) of the file in PERI_CIV_FRESHFILE (PERI_CIV_FRESH is a number of the renderer's):
//   ring|gardeners|ship  width depth slope-along-the-street slope-away-from-it streets seed [low [bed]]        (terms of Plot in blocks.hpp)
//   family 0 0 0 0 TYPE seed [1]     one house of family.hpp, TYPE 0..23; 1: its earth comes as `yard` lines in the EXTRA file (yards() below; needs ground/patch-1 in civ-city.cpp), not as a plain body
//     then, if known: STEPS LEFT RIGHT BACK FRONT [N N ..]   how many front steps until they meet the land; how many metres the land lies below the yard along each side; N: the steps of each front door by itself, below 0 when they climb to land that lies higher (the caller cuts the land there); then `walls` and x0 x1 z0 z1 top of every wall that holds higher land. Do not write these by hand: fit() below makes them and the cuts from the land. Gives walls in tiers of at most 2.4 m and parapets where one could fall
//     anywhere after the seed: `age A`   building age by the town's plan: 0 oldest, field stone; 1 red quarry; 2 grey upper quarry or cast. Without it the seed decides
// x y z = middle of the block's front kerb, y = height of the land there; spin 0: front looks to -z, the land may climb to +z.
// The part brings its own ground: level pieces under pads and courts, 10 m deep, and with `bed` the street's bed along the front, so that no gap shows where the land lies lower. Land that lies HIGHER must be cut away by the caller, one `cut` line per piece of levels().
#include "blocks.hpp"
#include "floors.hpp"
#include "seams.hpp"
#include "home-put.hpp"                                       // rooms: furnished homes
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <set>
#include "family.hpp"
#include "neon.hpp"
#include "mono.hpp"
#include "work.hpp"
#include "span.hpp"
#include "carve.hpp"
#include "cable.hpp"
#include "goods.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <atomic>
#include <array>
#include <functional>
namespace civ::fresh {
inline constexpr double tierHigh=2.4,tierBack=1.6;                  // a retaining wall in steps: height of one, depth of the ledge
struct Order {std::string kind;Plot plot;unsigned seed=1;double bed=0;int steps=14;double drop[4]={-1,-1,-1,-1};std::vector<int> each;std::vector<std::array<double,5>> walls;int age=-1;double volume=0,fall=0,side=0;int parts=0;int state=0;double across=0;std::vector<double> land;};      // bed: metres of ground brought in front of the kerb, for streets that bring none of their own; 0 none
inline std::vector<Order> orders(const std::string& file){
    std::ifstream f(file);if(!f){std::fprintf(stderr,"fresh: cannot open %s\n",file.c_str());std::exit(9);}
    std::vector<Order> all;for(std::string l;std::getline(f,l);){if(l.empty()||l[0]=='#')continue;int old=-1;if(const size_t k=l.find(" age ");k!=std::string::npos){old=std::atoi(l.c_str()+k+5);const size_t e=l.find(' ',k+5);l=l.substr(0,k)+(e==std::string::npos?"":l.substr(e));if(old<0||old>2){std::fprintf(stderr,"fresh: age must be 0, 1 or 2\n");std::exit(9);}}std::istringstream i(l);Order o;o.age=old;if(!(i>>o.kind>>o.plot.w>>o.plot.d>>o.plot.sx>>o.plot.sz>>o.plot.streets>>o.seed)||(o.kind!="ring"&&o.kind!="gardeners"&&o.kind!="ship"&&o.kind!="hull"&&o.kind!="family"&&o.kind!="neon"&&o.kind!="mono"&&o.kind!="work"&&o.kind!="span"&&o.kind!="carve"&&o.kind!="cable"&&o.kind!="goods")){std::fprintf(stderr,"fresh: bad line: %s\n",l.c_str());std::exit(9);}if(o.kind=="span"){int many=0;if(!(i>>o.state>>o.volume>>o.across>>many)||many<2||many>4000){std::fprintf(stderr,"fresh: bad span: %.80s\n",l.c_str());std::exit(9);}o.land.resize(size_t(many)*2);for(double& q:o.land)if(!(i>>q)){std::fprintf(stderr,"fresh: span too short\n");std::exit(9);}all.push_back(o);continue;}if(o.kind=="work"){if(!(i>>o.volume>>o.parts>>o.fall)||o.volume<=0){std::fprintf(stderr,"fresh: bad work: %s\n",l.c_str());std::exit(9);}if(!(i>>o.side))o.side=0;all.push_back(o);continue;}if(!(i>>o.plot.low))o.plot.low=0;if(o.kind=="family"){Order q=o;if(i>>q.steps>>q.drop[0]>>q.drop[1]>>q.drop[2]>>q.drop[3]){for(std::string k;i>>k&&k!="walls";)q.each.push_back(std::atoi(k.c_str()));for(std::array<double,5> v;i>>v[0]>>v[1]>>v[2]>>v[3]>>v[4];)q.walls.push_back(v);o=q;}}else if(!(i>>o.bed))o.bed=0;all.push_back(o);}
    return all;
}
struct Level {double x0,x1,z0,z1,y;};                               // a level rectangle of finished ground
inline std::vector<Level> levels(const Blocks& h){                   // the brought ground on a grid of half metres and of all edges between levels, equal neighbours joined
    const double* o=h.brought;std::vector<double> gx{o[0],o[1]},gz{o[2],o[3]};for(double x=o[0]+.5;x<o[1];x+=.5)gx.push_back(x);for(double z=o[2]+.5;z<o[3];z+=.5)gz.push_back(z);for(const Pad& p:h.pads){for(double x:{p.x0,p.x1})if(x>o[0]&&x<o[1])gx.push_back(x);for(double z:{p.z0,p.z1})if(z>o[2]&&z<o[3])gz.push_back(z);}
    for(auto* g:{&gx,&gz}){std::sort(g->begin(),g->end());g->erase(std::unique(g->begin(),g->end(),[](double a,double c){return c-a<1e-6;}),g->end());}
    const int X=int(gx.size())-1,Z=int(gz.size())-1;std::vector<int> y(size_t(X)*size_t(Z));std::vector<char> used(y.size(),0);const auto id=[&](int i,int k){return size_t(k)*size_t(X)+size_t(i);};
    for(int k=0;k<Z;++k)for(int i=0;i<X;++i)y[id(i,k)]=int(std::lround(h.height((gx[size_t(i)]+gx[size_t(i)+1])/2,(gz[size_t(k)]+gz[size_t(k)+1])/2)/.02));
    std::vector<Level> all;for(int k=0;k<Z;++k)for(int i=0;i<X;++i){if(used[id(i,k)])continue;const int v=y[id(i,k)];int e=i;while(e<X&&!used[id(e,k)]&&y[id(e,k)]==v)++e;int f=k+1;for(;f<Z;++f){bool same=true;for(int q=i;same&&q<e;++q)same=!used[id(q,f)]&&y[id(q,f)]==v;if(!same)break;}for(int b=k;b<f;++b)for(int q=i;q<e;++q)used[id(q,b)]=1;all.push_back({gx[size_t(i)],gx[size_t(e)],gz[size_t(k)],gz[size_t(f)],v*.02});}
    return all;
}
// rooms: furnished homes. PERI_CIV_ROOMS=1 switches them on, PERI_HOMES=0 leaves only them out. Only the first PERI_HOMES_MAX blocks of the list (60) get furniture: a fixed limit of
// memory, by the order of the list, so that every server furnishes the same ones.
struct Furnished {
    static bool on(){static const bool q=[]{const char* a=std::getenv("PERI_CIV_ROOMS");const char* b=std::getenv("PERI_HOMES");return a&&*a=='1'&&!(b&&*b=='0');}();return q;}
    static float hour(){static const float q=[]{const char* p=std::getenv("PERI_HOME_HOUR");return p?float(std::atof(p)):22.f;}();return q;}
    static std::set<const Order*>& late(){static std::set<const Order*> q;return q;}      // blocks beyond the limit; filled before the threads start, only read afterwards
    static bool wanted(const Order& o){return on()&&!late().count(&o);}
    static void limit(const std::vector<Order>& all){static const int most=[]{const char* p=std::getenv("PERI_HOMES_MAX");return p?std::atoi(p):60;}();for(size_t i=size_t(std::max(0,most));i<all.size();++i)late().insert(&all[i]);}
};
inline std::unique_ptr<Blocks> raisedBare(const Order& o,bool lamps){      // lamps false: about a third faster, for tests of the bodies alone; not for pictures
    if(o.kind=="family"){auto f=std::make_unique<Family>(o.seed);if(!lamps)f->lit=0;else if(Furnished::wanted(o))f->lit=1e-9;f->old=o.age;f->dwelling(o.plot.streets);std::copy(f->block,f->block+4,f->brought);return f;}
    if(o.kind=="neon"){auto f=std::make_unique<Neon>(o.seed);if(!lamps)f->lit=0;else if(Furnished::wanted(o))f->lit=1e-9;f->ends=int(o.plot.low);f->house(o.plot.streets);return f;}      // 7th number of a neon row: 1 the left side stands free, 2 the right one, 3 both
    if(o.kind=="goods"){auto f=std::make_unique<Goods>(o.seed);f->make(o.plot.streets,o.plot.low);return f;}      // 7th number: the width of the street, wall to wall
    if(o.kind=="mono"){auto f=std::make_unique<Mono>(o.seed);if(!lamps)f->lit=0;else if(Furnished::wanted(o))f->lit=1e-9;f->house(o.plot.streets);return f;}
    if(o.kind=="span"){auto f=std::make_unique<SpanWork>(o.seed);if(!lamps)f->lit=0;f->span(o.plot.streets,o.seed,o.state,o.volume,o.across,o.land);return f;}
    if(o.kind=="work"){auto f=std::make_unique<GreatWork>(o.seed);if(!lamps)f->lit=0;f->work(o.plot.streets,o.seed,o.volume,o.parts,o.fall,o.side);return f;}
    if(o.kind=="carve"){auto f=std::make_unique<Carve>(o.seed);if(!lamps)f->lit=0;else if(Furnished::wanted(o))f->lit=1e-9;f->inHill=o.plot.low>0;f->house(o.plot.streets);return f;}
    if(o.kind=="cable"){auto f=std::make_unique<Cable>(o.seed);if(!lamps)f->lit=0;else if(Furnished::wanted(o))f->lit=1e-9;f->ends=int(o.plot.low);f->house(o.plot.streets);return f;}
    auto h=std::make_unique<Blocks>(o.kind=="hull"?o.seed%1000:o.seed);if(o.kind=="hull")h->dress=int(o.seed/1000);h->plot=o.plot;if(!lamps)h->lit=0;else if(Furnished::wanted(o))h->lit=1e-9;if(o.kind=="ring")h->ringBlock();else if(o.kind=="gardeners")h->gardenBlock();else if(o.kind=="hull"){if(o.plot.streets>15)h->hullThing();else h->hullHouse();}else h->shipBlock();return h;
}
// Things put into a house whose face lies level with another one: that face comes 5 mm forward, or the picture flickers there. Painted layers lie 1.5 mm apart on purpose, cloth keeps its bend.
inline int standProud(std::vector<Solid>& all,size_t own){
    int moved=0;for(int round=0;round<3;++round){int now=0;std::set<std::pair<int,int>> done;for(const auto& s:seams(all,[](double,double){return -1e9;})){const bool A=size_t(s.a)>=own,B=size_t(s.b)>=own;if((!A&&!B)||all[size_t(s.a)].mat==all[size_t(s.b)].mat||std::abs((s.fa.c-s.fb.c).dot(s.fa.n))>.0011)continue;
            const bool first=A&&(!B||all[size_t(s.a)].h.z<all[size_t(s.b)].h.z);for(int e:{0,1}){const bool a=first==(e==0);const int i=a?s.a:s.b,side=a?s.fa.side:s.fb.side;Solid& q=all[size_t(i)];if(size_t(i)<own||q.kind!=Box||q.s[7]!=0||done.count({i,side}))continue;done.insert({i,side});if(setBack(q,side,-.005)){++now;break;}}}
        moved+=now;if(!now)break;}return moved;}
inline std::unique_ptr<Blocks> raise(const Order& o,bool lamps=true){
    auto h=raisedBare(o,lamps);if(!lamps||!Furnished::wanted(o)||o.kind=="goods"||o.kind=="work"||o.kind=="span")return h;
    const size_t own=h->b.all.size();const auto m=home_rooms::moveIn(*h,floors(*h),o.kind=="ring"?home_rooms::Job::Casting:o.kind=="hull"||o.kind=="neon"?home_rooms::Job::Shipbreaking:o.kind=="mono"?home_rooms::Job::Casting:o.kind=="carve"?home_rooms::Job::Herding:o.kind=="ship"?home_rooms::Job::Shipbreaking:o.kind=="family"?home_rooms::Job::Herding:home_rooms::Job::Gardening,100+o.seed,Furnished::hour(),home_rooms::live());home_rooms::keep(o.kind+std::to_string(int(o.plot.streets))+"-"+std::to_string(o.seed)+"-"+std::to_string(o.plot.sx)+"-"+std::to_string(o.plot.sz)+"-"+std::to_string(o.plot.low),m);
    if(o.kind=="neon"||o.kind=="mono"||o.kind=="carve"||o.kind=="cable")standProud(h->b.all,own);
    if(const char* e=std::getenv("PERI_TEST_LAMPS")){      // only for test pictures: "out" = only the lamps outside burn, "in" = only those in rooms, "one" = a single room lamp in the whole street (house type PERI_TEST_TYPE)
        const std::string how=e;const char* ty=std::getenv("PERI_TEST_TYPE");bool given=!(how=="one"&&ty&&std::atoi(ty)==int(o.plot.streets));int rooms_=0,outs=0;for(Solid& q:h->b.all){if(q.mat!=Lamp)continue;bool outside=false;for(const P& v:h->lampAt)outside|=(v-q.c).size()<.03;(outside?outs:rooms_)++;bool on=how=="out"?outside:how=="in"?!outside:false;if(how=="one"&&!outside&&!given){on=true;given=true;}if(!on)q.mat=Ceramic;}std::fprintf(stderr,"PERI_CIV: TEST LAMPS %s: %d outside, %d in rooms\n",e,outs,rooms_);}
    int n=0,p=0;for(const auto& q:m.all)if(!q.floors.empty()){++n;p+=q.life.people();}std::fprintf(stderr,"PERI_CIV: %s block %u: %d homes, %d people, %zu things, %zu of %zu lamps burn at %.1f h\n",o.kind.c_str(),o.seed,n,p,m.bodies,m.lit,m.lamps,Furnished::hour());return h;
}
// Earth of a family house for the word `yard`: rectangle, height, and the lines people walk: door to steps, door to door, round the house to the wood and the washing.
struct Yard {double x,z,hx,hz,y;std::vector<std::array<double,4>> walked;};
inline std::vector<Yard> yards(const Blocks& h){
    const double* w=h.brought;std::vector<std::array<double,4>> v;const auto& e=static_cast<const Family&>(h).entries;double x0=1e9,x1=-1e9,z=w[2]+1;
    for(const P& p:e){if(p.y>.6)continue;if(v.size()<4)v.push_back({p.x,p.z,p.x,w[2]});x0=std::min(x0,p.x);x1=std::max(x1,p.x);z=std::max(z,p.z-.9);}
    if(!v.empty()){z=std::min(z,w[2]+2.2);const bool left=x0-w[0]<w[1]-x1;const double s=left?w[0]+1.3:w[1]-1.3;if(x1-x0>1)v.push_back({x0,z,x1,z});v.push_back({left?x0:x1,z,s,z+.8});v.push_back({s,z+.8,s,w[3]-1.4});v.push_back({s,w[3]-1.4,(w[0]+w[1])/2,w[3]-1.1});}
    const auto in=[](double a,double edge,double q){return std::abs(a-edge)<1e-6?a+q*.34:a;};std::vector<Yard> all;for(const Level& l:levels(h)){const double a=in(l.x0,w[0],1),b=in(l.x1,w[1],-1),c=in(l.z0,w[2],1),d=in(l.z1,w[3],-1);if(b-a>.1&&d-c>.1)all.push_back({(a+b)/2,(c+d)/2,(b-a)/2,(d-c)/2,l.y-.012,v});}return all;
}
// How a family house meets the land. land(x,z): height of the land at a point of the house's own axes, above sea; lift: how high the caller wants the yard, raised if the front would lie too deep.
struct Fit {double y=0;std::string row;std::vector<Level> cuts;};      // y for the `piece` line; row: append to `family 0 0 0 0 TYPE seed 1 `; cuts: land to take away, heights above y
inline Fit fit(const Family& h,double lift,const std::function<double(double,double)>& land){
    const double* b=h.brought;Fit f;f.y=lift;char t[120];const auto door=[&](const P& e,int j){double v=-1e9;for(double q:{-.8,0.,.8})v=std::max(v,land(e.x+q,b[2]-.32*j));return v;};
    for(const P& e:h.entries)if(e.y<=.6)f.y=std::max(f.y,door(e,3)-h.height(e.x,b[2]+.1)-1.2);
    double drop[4]={0,0,0,0};for(double q=0;q<=1.0001;q+=.05){const double u=b[0]+q*(b[1]-b[0]),v=b[2]+q*(b[3]-b[2]);drop[0]=std::max(drop[0],f.y-land(b[0]-.5,v));drop[1]=std::max(drop[1],f.y-land(b[1]+.5,v));drop[2]=std::max(drop[2],f.y-land(u,b[3]+.5));drop[3]=std::max(drop[3],f.y-land(u,b[2]-.5));}
    for(const Level& l:levels(h))if(l.x1-l.x0>.3&&l.z1-l.z0>.3)f.cuts.push_back({l.x0-.36,l.x1+.36,l.z0-.36,l.z1+.36,l.y-.05});
    std::string each,walls;int most=1;const auto wall=[&](double x0,double x1,double z0,double z1,double top){std::snprintf(t,120," %.2f %.2f %.2f %.2f %.2f",x0,x1,z0,z1,top);walls+=t;};
    for(const P& e:h.entries){const double y0=f.y+h.height(e.x,b[2]+.1);int k=1;if(e.y<=.6&&door(e,2)>y0+.2){while(k<30&&door(e,k)>y0+.17*k+.03)++k;
            for(int j=0;j<k;j+=3){const int m=std::min(k,j+3);f.cuts.push_back({e.x-1.2,e.x+1.2,b[2]-.32*m-.02,b[2]-.32*j+.02,y0-f.y+.17*(j+1)-.12});for(int s:{-1,1}){double top=.17*m+.3;for(double q=j;q<=m;q+=.5)top=std::max(top,land(e.x+s*1.3,b[2]-.32*q)-y0+.12);wall(e.x+s*.95-.16,e.x+s*.95+.16,b[2]-.32*m,b[2]-.32*j-(j?0:.4),y0-f.y+top);}}k=-k;}
        else{while(k<40&&land(e.x,b[2]-.32*k)<y0-.17*k)++k;++k;}most=std::max(most,k);each+=" "+std::to_string(k);}
    /* front and back walls close the corners; no cut is wider than the walls, or one would look under the land */ for(int side=0;side<4;++side){const bool along=side<2;const double from=along?b[2]:b[0]-.4,to=along?b[3]:b[1]+.4;const int n=std::max(1,int(std::ceil((to-from)/1.9)));for(int i=0;i<n;++i){const double p=from+(to-from)*i/n,q=from+(to-from)*(i+1)/n;double top=-1e9;for(double r=p;r<=q+.01;r+=.25)top=std::max(top,(side==0?land(b[0]-.6,r):side==1?land(b[1]+.6,r):side==2?land(r,b[3]+.6):land(r,b[2]-.6))-f.y);
            double floor=0;for(double r=p+.05;r<q;r+=.2)floor=std::min(floor,side==0?h.height(b[0]+.1,r):side==1?h.height(b[1]-.1,r):side==2?h.height(r,b[3]-.1):h.height(r,b[2]+.1));if(top-floor<.1)continue;      // measured from the floor that really lies there: a yard may have a lower part
            std::vector<std::pair<double,double>> free{{p,q}};if(side==3)for(const P& e:h.entries){if(e.y>.6)continue;std::vector<std::pair<double,double>> left;for(auto [u,v]:free){if(e.x-1.1>u)left.push_back({u,std::min(v,e.x-1.1)});if(e.x+1.1<v)left.push_back({std::max(u,e.x+1.1),v});}free=left;}
            for(auto [u,v]:free){if(v-u<.1)continue;const double g=top+.12;side==0?wall(b[0]-.40,b[0]-.02,u,v,g):side==1?wall(b[1]+.02,b[1]+.40,u,v,g):side==2?wall(u,v,b[3]+.02,b[3]+.40,g):wall(u,v,b[2]-.40,b[2]-.02,g);}}}
    std::snprintf(t,120,"%d %.2f %.2f %.2f %.2f",most,drop[0],drop[1],drop[2],drop[3]);f.row=t+each+(walls.empty()?"":" walls"+walls);return f;
}
// Soil where plants may stand, for the plants' owner: level polygons in the house's own axes, heights above the yard's y. Strips between terrace walls, the foot of the yard walls inside, the earth roof of the low ring. No stone lies on them.
struct Soil {std::vector<P> corner;double deep=.3,above=0;const char* use="strip";};      // above: metres from the soil down to the ground under it
inline std::vector<Soil> soils(const Blocks& h,const Order& o){
    const double* w=h.brought;std::vector<Soil> all;double low=1e9;for(const Level& l:levels(h))low=std::min(low,l.y);const auto flat=[&](double x0,double x1,double z0,double z1,double y,double deep,const char* use){if(x1-x0>.08&&z1-z0>.08)all.push_back({{{x0,y,z0},{x1,y,z0},{x1,y,z1},{x0,y,z1}},deep,0,use});};
    const double most=std::max({o.drop[0],o.drop[1],o.drop[2],o.drop[3]});const int tiers=std::max(1,int(std::ceil((most-.3)/tierHigh)));
    for(int i=1;i<tiers;++i){const double y=low-.01-tierHigh*i,a=1.6*(i-1)+.33,c=1.6*i-.32;if(o.drop[0]>-y+.1)flat(w[0]-c,w[0]-a,w[2]-a,w[3]+a,y,.3,"terrace");if(o.drop[1]>-y+.1)flat(w[1]+a,w[1]+c,w[2]-a,w[3]+a,y,.3,"terrace");if(o.drop[2]>-y+.1)flat(w[0]-a,w[1]+a,w[3]+a,w[3]+c,y,.3,"terrace");}
    for(const Level& l:levels(h)){if(l.y>.05)continue;if(l.x0<w[0]+.01)flat(w[0]+.36,w[0]+.6,std::max(l.z0,w[2]+.4),std::min(l.z1,w[3]-.4),l.y,.25,"foot");if(l.x1>w[1]-.01)flat(w[1]-.6,w[1]-.36,std::max(l.z0,w[2]+.4),std::min(l.z1,w[3]-.4),l.y,.25,"foot");if(l.z1>w[3]-.01)flat(std::max(l.x0,w[0]+.65),std::min(l.x1,w[1]-.65),w[3]-.6,w[3]-.36,l.y,.25,"foot");}
    if(o.plot.streets==11)for(int i=0;i<10;++i){const double a=-M_PI/2-M_PI/10+i*M_PI/5+.012,c=a+M_PI/5-.024,k=sure::cos(M_PI/10);Soil s;s.deep=.16;s.above=3.28;s.use="roof";for(auto [r,q]:{std::pair{4.88/k,a},{8.68/k,a},{8.68/k,c},{4.88/k,c}})s.corner.push_back({r*sure::cos(q),3.28,9.4+r*sure::sin(q)});all.push_back(s);}
    return all;
}
// What a mason gives a high retaining wall: a band at the yard's level, capstones on the ledges, pilasters, drain stones that carry the water out, and on the back stones sticking out as steps to the ledge. Only where the land really lies that low.
inline void dress(Kit& b,const double* w,const Order& o,double low,int tiers){
    for(int side=0;side<3;++side){const double drop=o.drop[side];if(drop<.9)continue;const double a=side<2?w[2]:w[0],c=side<2?w[3]:w[1];const int s=side==0?-1:1;const double edge=side==0?w[0]:side==1?w[1]:w[3];
        const auto put=[&](double u0,double u1,double y0,double y1,double q0,double q1,int m){const double p=edge+s*q0,q=edge+s*q1;if(side<2)b.box(std::min(p,q),std::max(p,q),y0,y1,u0,u1,m);else b.box(u0,u1,y0,y1,std::min(p,q),std::max(p,q),m);};      // u along the wall, q outwards from the yard's edge
        put(a-.05,c+.05,low-.17,low-.03,-.12,.075,Quarry);
        for(int i=0;i<tiers;++i){const double T=low-.06-tierHigh*i,q=tierBack*i,foot=std::max(-drop-.5,i+1<tiers?T-tierHigh-.1:-1e9),D=T-foot,e=q;if(D<.7)break;if(i)put(a-e-.045,c+e+.045,T-.13,T+.065,q-.29,q+.07,Quarry);
            const double u0=a-e+.32,u1=c+e-.32;const int n=std::max(1,int(std::lround((u1-u0)/3.3)));for(int k=0;k<=n;++k){const double u=u0+(u1-u0)*k/n,top=T-(i?.12:.14);
                const auto sec=[&](double out,double half){const double in=q-.25,m=edge+s*(in+out)/2,h=(out-in)/2;return side<2?Sec{m,u,h,half}:Sec{u,m,half,h};};b.loft(foot,top,sec(q+.1*D+.27,.27),sec(q+.1*(T-top)+.13,.22),Quarry);
                if(k<n&&D>1.5){const double v=u+(u1-u0)/n*.5,y=T-1.35,f=q+.135;put(v-.12,v+.12,y-.09,y,f-.2,f+.2,Quarry);for(int g:{-1,1})put(g<0?v-.12:v+.065,g<0?v-.065:v+.12,y-.01,y+.09,f-.2,f+.17,Quarry);put(v-.17,v+.17,y+.085,y+.2,f-.2,f+.05,Quarry);}}
            if(side==2&&i>0&&n>1&&D>1.4){const double span=(u1-u0)/n,start=u0+span*(n/2)+.45;int k=0;for(double y=T-.24;y>foot+.3&&.31*(k+1)<span-.8;y-=.24,++k)put(start+.31*k,start+.31*k+.33,y-.09,y,q+.1*(T-y)-.3,q+.1*(T-y)+.44,Ashlar);}}}
}
inline std::vector<Solid> bodies(const Order& o){
    const auto h=raise(o);if(o.kind=="goods"||o.kind=="work"||o.kind=="span")return std::move(h->b.all);      // stands on ground others bring
    if(o.kind=="family"){      // a terrace of the same stone, its walls leaning in, a kerb round it and trodden earth on top
        const size_t own=h->b.all.size();const double* w=h->brought;const auto all=levels(*h);double low=1e9;for(const Level& l:all)low=std::min(low,l.y);const double cx=(w[0]+w[1])/2,cz=(w[2]+w[3])/2,hx=(w[1]-w[0])/2,hz=(w[3]-w[2])/2;const double deep=std::max({o.drop[0],o.drop[1],o.drop[2],o.drop[3]});const int tiers=std::max(1,int(std::ceil((deep-.3)/tierHigh)));for(int i=0;i<tiers;++i){const double T=low-.06-tierHigh*i,q=tierBack*i,D=i+1<tiers?tierHigh+.4:tiers>1?4.:8.,s=D*.1;h->b.loft(T-D,T,{cx,cz,hx+q+s,hz+q+s},{cx,cz,hx+q,hz+q},Ashlar);if(i)h->b.box(w[0]-q+.3,w[1]+q-.3,T-.3,T+.05,w[2]-q+.3,w[3]+q-.3,Earth);}dress(h->b,w,o,low,tiers);
        const auto* f=static_cast<const Family*>(h.get());const bool fence=tiers>1||o.seed*2654435761u>>31;const auto para=[&](double x0,double x1,double z0,double z1){
            if(fence){const bool along=z1-z0>x1-x0;const double l=along?z1-z0:x1-x0,cx_=(x0+x1)/2,cz_=(z0+z1)/2;const int n=std::max(1,int(std::ceil(l/1.9)));for(int i=0;i<=n;++i){const double t=-l/2+.07+(l-.14)*i/n;h->b.box((along?cx_:cx_+t)-.06,(along?cx_:cx_+t)+.06,low-.3,low+1.12,(along?cz_+t:cz_)-.06,(along?cz_+t:cz_)+.06,Timber);}for(double y:{.42,.72,1.})h->b.box(along?cx_+.055:x0,along?cx_+.1:x1,low+y-.05,low+y+.05,along?z0:cz_+.055,along?z1:cz_+.1,Timber);return;}      // half of the yards have a fence of wood, the others a wall
            h->b.box(x0,x1,low-.12,low+.98,z0,z1,Ashlar);h->b.box(x0-.05,x1+.05,low+.975,low+1.07,z0-.05,z1+.05,Quarry);};
        for(int e:{0,1})if(o.drop[e]>.75){const double x=e?w[1]-.17:w[0]+.17;para(x-.16,x+.16,w[2]+.02,w[3]-.02);}if(o.drop[2]>.75)para(w[0]+.31,w[1]-.31,w[3]-.33,w[3]-.03);
        if(o.drop[3]>.75){std::vector<double> g;for(const P& e:f->entries)if(e.y<=.6)g.push_back(e.x);std::sort(g.begin(),g.end());double x=w[0]+.31;for(double c:g){if(c-.79-x>.3)para(x,c-.79,w[2]+.03,w[2]+.33);x=std::max(x,c+.79);}if(w[1]-.31-x>.3)para(x,w[1]-.31,w[2]+.03,w[2]+.33);}
        for(const Level& l:all){if(l.y>low+.01)h->b.box(l.x0+.012,l.x1-.012,low-.1,l.y-.06,l.z0+.012,l.z1-.012,Ashlar);const auto in=[](double v,double edge,double s){return std::abs(v-edge)<1e-6?v+s*.34:v;};if(o.plot.low<=0)h->b.box(in(l.x0,w[0],1),in(l.x1,w[1],-1),l.y-.09,l.y-.012,in(l.z0,w[2],1),in(l.z1,w[3],-1),Earth);}
        const double y=h->height(cx,w[2]+.1);for(int e:{0,1}){const double x=e?w[1]-.17:w[0]+.17,z=e?w[3]-.17:w[2]+.17;h->b.box(x-.17,x+.17,low-.1,low+.06,w[2],w[3],Ashlar);h->b.box(w[0]+.34,w[1]-.34,low-.1,(e?low:y)+.05,z-.17,z+.17,Ashlar);}
        for(const auto& v:o.walls){h->b.box(v[0],v[1],std::min(v[4]-3.4,-.6),v[4],v[2],v[3],Ashlar);h->b.box(v[0]-.04,v[1]+.04,v[4]-.004,v[4]+.09,v[2]-.04,v[3]+.04,Quarry);}
        Dice s(o.seed*7u+unsigned(o.plot.streets));int ways=0;size_t door_=0;      // a path of slabs from each front door to the kerb, steps down to land that lies lower, stones along the edges
        for(const P& e:f->entries){const int n=door_<o.each.size()?o.each[door_]:o.steps;++door_;if(e.y>.6)continue;++ways;for(double z=e.z;z>w[2]+.5;z-=.62){const double x=e.x+s.of(-.08,.08),q=s.of(.42,.56);h->b.box(x-q,x+q,-.2,.018,z-.27,z+.27,Quarry);}if(n<0)for(int j=0;j<-n;++j)h->b.box(e.x-.8,e.x+.8,y-.8,y+.17*(j+1),w[2]-.32*(j+1),w[2]-.32*j+(j?.02:-.004),Ashlar);
            for(int j=0;j<n;++j)h->b.box(e.x-.8,e.x+.8,y-.17*(j+1)-1.4,y-.17*(j+1),w[2]-.32*(j+1),w[2]-.32*j+.02,Ashlar);if(o.drop[3]>.75&&n>4)for(int q:{-1,1}){const auto at=[&](double k,double up){return P{e.x+q*.74,y-.17*k+up,w[2]-.32*k+.16};};for(double up:{.5,1.})h->b.rod(at(.6,up),at(n,up),up>.9?.021:.012,Bronze);const int m=std::max(1,int(std::lround(n/4.)));for(int k=0;k<=m;++k){const double t=1+std::floor((n-1.)*k/m);h->b.rod(at(t,-.1),at(t,1.),.016,Bronze);}}}
        for(int i=0;i<26;++i){const bool side=s.odds(.6);const double in=s.of(.45,1.1),r=s.of(.05,.15),x=side?(s.odds(.5)?w[0]+in:w[1]-in):s.of(w[0]+.5,w[1]-.5),z=side?s.of(w[2]+.5,w[3]-.5):(s.odds(.5)?w[2]+in:w[3]-in);bool clear=true;for(const P& e:f->entries)clear&=std::abs(x-e.x)>.9||z>e.z;if(clear){const P q0_{r*s.of(.9,1.5),r*.7,r};h->b.put(Oval,{x,h->height(x,z)+r*.2,z},q0_,Quarry,s.of(0,3));}}
        std::vector<Solid> yard_(h->b.all.begin()+long(own),h->b.all.end());settle(yard_,[](double,double){return -1e9;});std::copy(yard_.begin(),yard_.end(),h->b.all.begin()+long(own));      // no two faces of the yard's own bodies in one plane; the house has settled its own
        return std::move(h->b.all);}
    const int m=o.kind=="ring"||o.kind=="family"?Sand:o.kind=="gardeners"?Earth:o.kind=="neon"||o.kind=="mono"?Concrete:o.kind=="cable"?Earth:o.kind=="carve"?Quarry:Quarry;static const bool skirt_=[]{const char* v=std::getenv("PERI_CIV_SKIRT");return v&&*v=='1';}();const double in_=skirt_&&(o.kind=="mono"||o.kind=="cable")?.6:0;const double* w_=h->brought;      // in_: the foot on the land is laid by the street, stone by stone (outskirts.hpp, skirt)
    for(const Level& l:levels(*h))h->b.box(l.x0+(l.x0<w_[0]+.01?in_:0),l.x1-(l.x1>w_[1]-.01?in_:0),l.y-10,l.y-.012,l.z0,l.z1-(l.z1>w_[3]-.01?in_:0),m);if(o.plot.sx==0&&o.bed>0)h->b.box(h->brought[0]-1.5,h->brought[1]+1.5,-10,-.2,h->brought[2]-o.bed,h->brought[2],m);return std::move(h->b.all);      // 12 mm under the finished level: never in one plane with a floor
}
// All rows at once, on up to 8 threads: every block depends on its own row only, so the bodies are the same as one after another.
inline std::vector<std::vector<Solid>> everybody(const std::vector<Order>& all){Furnished::limit(all);
    std::vector<std::vector<Solid>> made(all.size());std::atomic<size_t> next{0};const auto work=[&]{for(size_t i;(i=next++)<all.size();)made[i]=bodies(all[i]);};
    const size_t n=std::min({all.size(),size_t(8),size_t(std::max(1u,std::thread::hardware_concurrency()))});std::vector<std::thread> crew;for(size_t i=1;i<n;++i)crew.emplace_back(work);work();for(auto& t:crew)t.join();return made;
}
}
