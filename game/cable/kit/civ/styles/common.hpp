#pragma once
// EIGHT BUILDING CULTURES. A culture is a function: Quarter q=make(kit,record). Same record, same quarter, on every machine.
// Chart of a site: x east, y metres above the sea, z NORTH of the site's middle. A building's own frame: front looks to -z, x to the right, y=0 its door sill.
// Every culture answers for itself how weight reaches the ground; only sizes tied to people (step, rail, door, storey) are common.
#include "house_at.hpp"
#include "sure.hpp"
#include <fstream>
#include <map>
#include <sstream>
#include <string>
namespace civ::styles {
enum Culture {Monolith_,Neon,Ring,Terrace,Vault,Mast,Rock_,Ship_,Cultures};
inline constexpr const char* names[Cultures]={"monolith","neon","ring","terrace","vault","mast","rock","ship"};
struct Ground {
    double x0=0,z0=0,step=4,deep=0;int nx=0,nz=0;std::vector<float> h;
    double at(double x,double z)const{const double u=std::clamp((x-x0)/step,0.,nx-1.001),v=std::clamp((z-z0)/(deep>0?deep:step),0.,nz-1.001);const int i=int(u),j=int(v);const double a=u-i,b=v-j;const auto q=[&](int k,int l){return double(h[size_t(l)*nx+k]);};return (q(i,j)*(1-a)+q(i+1,j)*a)*(1-b)+(q(i,j+1)*(1-a)+q(i+1,j+1)*a)*b;}
};
struct Record {int culture=0;double age=.5,wealth=.5,reach=150;uint64_t seed=1;Ground g;};          // reach: half width of the quarter, metres
struct Pad {double x,z,ax,az,hx,hz,y;};                             // land above y is taken away here, nothing wild grows: middle, axis along x, half sizes
struct Road {P a,b;double wide;};
struct Shine {std::string form;P at;double spin;unsigned seed;};     // a sign or hologram: a `form` line of the place file
struct Note {std::string what;P at;double hx,hz,tall,spin;};         // what stands where: for cameras, for towns, for checks
struct Quarter {std::vector<Copy> copies;std::vector<Pad> pads;std::vector<Road> roads;std::vector<Shine> shine;std::vector<Note> notes;};
// Reads a .site file (ground.py): origin, axes, ground.
inline Ground ground(const std::string& file){
    std::ifstream f(file);if(!f){std::fprintf(stderr,"styles: cannot open %s\n",file.c_str());std::exit(9);}std::string w;Ground g;double v;
    while(f>>w){if(w=="origin")for(int i=0;i<4;++i)f>>v;else if(w=="axes")for(int i=0;i<9;++i)f>>v;else if(w=="ground"){f>>g.x0>>g.z0>>g.step>>g.nx>>g.nz;g.h.resize(size_t(g.nx)*g.nz);for(float& q:g.h)f>>q;}}
    if(g.h.empty()){std::fprintf(stderr,"styles: no ground in %s\n",file.c_str());std::exit(9);}return g;
}
struct Site {                                                    // one quarter being built
    double level=NAN;                                             // a plot of a town: its floor is given; else it follows from the ground
    HouseKit& kit;const Record& r;Quarter& q;Dice d;unsigned number;
    Site(HouseKit& k,const Record& r_,Quarter& q_):kit(k),r(r_),q(q_),d(r_.seed*7919+unsigned(r_.culture)*104729),number(unsigned((r_.seed*4096+unsigned(r_.culture)*512)&0x07ffffffu)){}
    P base(double x,double z,double spin,double Z)const{P at{x,0,z};at.y=std::isnan(level)?std::max(front(at,spin,Z),under(at,spin,1,1)[0]-1.5)+.25:level;return at;}
    static P turn(P p,double a){const double c=sure::cos(a),s=sure::sin(a);return {p.x*c+p.z*s,p.y,p.z*c-p.x*s};}
    // Lowest, highest ground under a turned rectangle.
    std::array<double,2> under(P at,double spin,double hx,double hz)const{double lo=1e9,hi=-1e9;for(int i=0;i<=6;++i)for(int j=0;j<=6;++j){const P p=turn({hx*(i/3.-1),0,hz*(j/3.-1)},spin);const double y=r.g.at(at.x+p.x,at.z+p.z);lo=std::min(lo,y);hi=std::max(hi,y);}return {lo,hi};}
    double front(P at,double spin,double hz)const{const P p=turn({0,0,-hz-1},spin);return r.g.at(at.x+p.x,at.z+p.z);}
    // Takes a finished building into the quarter as one part with its own house number.
    void stand(Build& b,const char* what,P at,double spin,double hx,double hz,double tall,bool cut=true){
        const int part=kit.lib.f.add(b.take());Copy c;c.part=part;c.at=at;c.u=turn({1,0,0},spin);c.v={0,1,0};c.w=turn({0,0,1},spin);c.house=0x20000000u|(++number)*2u|1u;c.seed=number*2654435761u;q.copies.push_back(c);
        if(cut)q.pads.push_back({at.x,at.z,c.u.x,c.u.z,hx,hz,at.y-.05});q.notes.push_back({what,at,hx,hz,tall,spin});
    }
    // A way over the land from point to point; its level follows the ground, smoothed over about 30 m.
    void road(const std::vector<P>& p,double wide){
        std::vector<P> s;for(size_t i=1;i<p.size();++i){const P e=p[i]-p[i-1];const int n=std::max(1,int(std::lround(sure::hypot(e.x,e.z)/9)));for(int k=0;k<n+(i+1==p.size());++k)s.push_back(p[i-1]+e*(double(k)/n));}
        std::vector<double> y;for(size_t i=0;i<s.size();++i){double sum=0,all=0;for(int k=-2;k<=2;++k){const size_t j=size_t(std::clamp(int(i)+k,0,int(s.size())-1));sum+=r.g.at(s[j].x,s[j].z);++all;}y.push_back(sum/all+.12);}
        for(size_t i=0;i<s.size();++i)s[i].y=y[i];for(size_t i=1;i<s.size();++i)q.roads.push_back({s[i-1],s[i],wide});
    }
    double onRoad(double x,double z)const{double best=1e9;for(const Road& o:q.roads){const double dx=o.b.x-o.a.x,dz=o.b.z-o.a.z,l=std::max(1e-9,dx*dx+dz*dz),t=std::clamp(((x-o.a.x)*dx+(z-o.a.z)*dz)/l,0.,1.);best=std::min(best,sure::hypot(x-o.a.x-dx*t,z-o.a.z-dz*t)-o.wide/2);}return best;}
    // Free of other buildings (their round reach) and of roads?
    bool freeAt(double x,double z,double hx,double hz,double spin,double gap)const{
        const auto corner=[&](double cx,double cz,double a,double ux,double uz,double sx,double sz,const P& c){const P p=turn(c,a);const double px=cx+p.x-ux,pz=cz+p.z-uz;(void)sx;(void)sz;return P{px,0,pz};};(void)corner;
        for(const Note& n:q.notes){                                  // two turned rectangles: separated along one of four axes?
            const P u[4]={turn({1,0,0},spin),turn({0,0,1},spin),turn({1,0,0},n.spin),turn({0,0,1},n.spin)};bool apart=false;const P e{n.at.x-x,0,n.at.z-z};
            for(const P& a:u){const double me=hx*std::abs(a.dot(u[0]))+hz*std::abs(a.dot(u[1])),it=n.hx*std::abs(a.dot(u[2]))+n.hz*std::abs(a.dot(u[3]));if(std::abs(e.dot(a))>me+it+gap){apart=true;break;}}
            if(!apart)return false;}
        for(int i=-2;i<=2;++i)for(int j=-2;j<=2;++j){const P p=turn({hx*i/2.,0,hz*j/2.},spin);if(onRoad(x+p.x,z+p.z)<.6)return false;}
        return true;
    }
};
// A pane with its address: the room behind it starts at x0, floor at y0 (rooms.hpp).
inline void glass(Build& b,double ax,double ex,double ay,double ey,double z,int id,int use,double x0,double wide,double floor,int bays=1,double tall=2.9){
    b.box(ax,ex,ay,ey,z,z+.03,Pane);Rooms::glaze(b.all.back(),id,(ax+ex)/2-x0,(ay+ey)/2-floor,wide,use,bays,tall);
}
inline int homeUse(Dice& d){const double u=d.of(0,1);return u<.38?Rooms::Living:u<.62?Rooms::Sleep:u<.82?Rooms::Kitchen:Rooms::Study;}
inline void lampAt(Build& b,P wall,double out,double r=.085){       // bracket from the wall (z = wall.z, outwards -z), hood and body
    b.pipe({{wall.x,wall.y-.05,wall.z},{wall.x,wall.y+.26,wall.z-out*.3},{wall.x,wall.y+.26,wall.z-out},{wall.x,wall.y+.14,wall.z-out}},.018,Dark,.08);Houses2::hood(b,{wall.x,wall.y,wall.z-out},r);}
}
