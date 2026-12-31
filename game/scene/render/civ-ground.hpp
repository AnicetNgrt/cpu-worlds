// What people laid on the ground of Pelagos: beds with soil, and floors where no wild root may stand.
// Plain data, planet metres, no picture code. Include before render/garden.hpp. civ-beds.hpp grows the plants from it.
//   auto* g=new civ::Growth;  g->bed(patch,surface);  g->floor(place,foot);  g->close();  civ::publish(g);
// Publish ONCE, before the first picture: the engine keeps accepted roots and tree tiles for good and never asks again.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>
#include <memory>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <thread>
#include <unordered_map>
#include <vector>
#include "civ.hpp"
#include "civ-bedground.hpp"
#include "civic-plot.hpp"
namespace peri::civ {
// The surface of a bed at (a,b) on its axes u, v: rise in metres along the normal and share of soil, 0 = stone, 1 = soil.
// Must be the same function the ground is drawn with, or plants float. self has to live as long as the game.
struct Surface {void (*at)(const void* self,double a,double b,float& rise,float& soil)=nullptr;const void* self=nullptr;};
// Share of the sky that houses leave free at the plants being lit, one per lane; set by City::ground(), read by Garden.
inline float* plantSky(){static thread_local float s[16]={1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1};return s;}
struct Bed {
    WorldPatch w;Surface surface;D3 middle;double bound=0;
    bool old=false;                                          // carries one tree, as old and large as the place allows
    bool lawn=false;                                         // plain earth level with the open land: the lawn goes on over it, see Growth::close()
    void rise(double a,double b,float& h,float& soil)const{
        if(surface.at){h=0;soil=1;surface.at(surface.self,a,b,h,soil);return;}
        double x,y;bedSurface(w,a,b,0,x,y);h=float(x);soil=float(y);                  // the usual ground, civ-bedground.hpp
    }
    D3 at(double a,double b)const{float h,s;rise(a,b,h,s);return w.origin+w.u*a+w.v*b+w.normal*double(h);}
    // Distance to the nearest real border, negative outside. room = the same plus what may reach out there.
    double inside(double a,double b,double& room)const{
        double least=1e9;room=1e9;
        for(int e=0;e<w.count;e++){
            const double *p=w.outline[e],*q=w.outline[(e+1)%w.count],x=q[0]-p[0],y=q[1]-p[1],l=std::sqrt(x*x+y*y);
            if(l<1e-6)continue;
            const double d=(x*(b-p[1])-y*(a-p[0]))/l;
            if(d<0)return d;
            if(!(w.seams>>e&1)){least=std::min(least,d);room=std::min(room,d+w.sides[e]);}
        }
        return least;
    }
};
// How a bed is planted (none given: as it comes). mode 1: rows, one kind a row | 2: dug over, nothing grows | 3: tall shrubs in the middle row, low rows beside it.
// The kinds are the layers of the land the soil comes from; only where they stand is decided here. Metres.
struct Plan {int mode=0;float gap=.45f,step=.3f,tall=1.f;};
inline std::unordered_map<uint64_t,Plan>& plans(){static std::unordered_map<uint64_t,Plan> m;return m;}
inline const Plan* planOf(uint64_t bed){const auto& m=plans();if(m.empty())return nullptr;const auto i=m.find(bed);return i==m.end()?nullptr:&i->second;}
// What a tended bed of a town is used for when its list does not say: rows, a mixed bed, a row of shrubs, or just dug over. By its own number, so it
// never changes. Beds that nobody tends (little care), tree pits and odd shapes stay as nature plants them.
inline const Plan* useOf(uint64_t bed,uint64_t part,double hu,double hv,float care,bool plain){
    if(const Plan* p=planOf(bed))return p;
    static const bool on=[]{const char* q="1";return q&&*q=='1';}();
    if(!on||!plain||care<.5f||std::min(hu,hv)<.05)return nullptr;
    static const Plan kinds[4]={{1,.26f,.15f,.6f},{2,.42f,.28f,.8f},{3,.26f,.15f,.6f},{4,.42f,.28f,.8f}};
    uint64_t k=(part^0x5bd1e995u)*0x9e3779b97f4a7c15ull;k=(k^k>>31)*0xbf58476d1ce4e5b9ull;const int n=int((k^k>>29)>>20&1023);
    const bool narrow=std::min(hu,hv)<.3;return &kinds[narrow?3:n<130?0:3];      // no bed of a town lies bare; a row of shrubs only where a list asks for it
}
// Round and many-sided beds: always mixed, rows would not fit them.
inline const Plan* useRound(uint64_t bed,float care,bool plain){
    if(const Plan* p=planOf(bed))return p;
    static const bool on=[]{const char* q="1";return q&&*q=='1';}();static const Plan mixed{4,.42f,.28f,.8f};
    return on&&plain&&care>=.5f?&mixed:nullptr;
}
// What this bed is planted for. 5: a trough, closed over its whole length | 6: a kitchen bed in rows (kind 64) | 7: the joint at a wall's foot (kind 128).
inline const Plan* useFor(const WorldPatch& w){
    if(const Plan* p=planOf(w.bed))return p;
    static const Plan trough{5,.12f,.12f,.45f},kitchen{6,.30f,.2f,.7f},foot{7,.08f,.08f,.22f};
    const bool plain=w.underpass<=0;const double hu=std::abs(w.outline[0][0]),hv=std::abs(w.outline[0][1]);
    if(w.count==4&&plain&&(w.kind&192)==128)return &foot;
    if(w.count==4&&plain&&(w.kind&64))return &kitchen;
    const Plan* p=w.count==4?useOf(w.bed,w.part,hu,hv,float(w.care),plain):useRound(w.bed,float(w.care),w.count==8&&plain);
    return p&&p->mode==4&&w.count==4&&std::min(hu,hv)<.3?&trough:p;
}
// Rows of a kitchen bed of this half width, and how light its soil lies: a low crest along each row, the damp furrow between two rows darker. Mean .8: dug and dark.
inline int kitchenRows(double side){return std::max(1,int(std::lround((2*side-.10)/.27)));}
inline float dug(const WorldPatch& w,const Plan* use,double a,double b){
    if(!use||use->mode!=6)return 1.f;
    const double hu=std::abs(w.outline[0][0]),hv=std::abs(w.outline[0][1]),side=std::min(hu,hv),at=(hv>hu?a:b)+side-.05;
    // Beds with ridges of real earth (kind 64 + 128) throw their own shadow; there only damp against dry is left.
    return .80f-((w.kind&192)==192?.05f:.17f)*float(std::cos(6.283185307*at*kitchenRows(side)/(2*side-.10)));
}
// A registered surface chart supplies land use in the bed's original
// local axes. Install once before publishing the engine's immutable beds.
using PlotMap=Plot (*)(const Bed&,D3 at);
inline PlotMap& plotMap(){static PlotMap f=nullptr;return f;}
inline void registerPlot(PlotMap f){plotMap()=f;}
// Soil available to this root, independent of the visible surface
// and the maximum substrate depth declared for its parent planting.
using RootDepth=double (*)(const Bed&,double,double);
inline RootDepth& rootProbe(){static RootDepth f=nullptr;return f;}
inline void registerRootDepth(RootDepth f){rootProbe()=f;}
inline double rootDepth(const Bed& b,double a,double v){
    const auto f=rootProbe();return f?f(b,a,v):b.w.depth;
}

// Registered soil can opt into its own solid clearance. The callback
// is installed once, independently of bed or seed record layouts.
using RootRoom=float (*)(const Bed&,double,double,float,double);
inline RootRoom& roomProbe(){static RootRoom f=nullptr;return f;}
inline void registerRootRoom(RootRoom f){roomProbe()=f;}
inline Plot plot(const Bed& b,D3 at){
    const auto f=plotMap();
    return f?f(b,at):Plot{};
}
// A wall that climbers of a bed may use. o = its lower left corner at the soil, seen from outside; u to the right, up, n outwards.
// holes = windows, doors, signs, lamps: a0, b0, a1, b1 in metres on u and up. No leaf reaches into them.
// Usually left empty: Scan finds the openings by itself.
struct Face {
    D3 o,u,up,n;double wide=0,high=0;
    struct Hole {double a0,b0,a1,b1;};
    std::vector<Hole> holes;
    bool open(double a,double b,double gap)const{             // free for a shoot that keeps this far from every opening
        if(a<gap*.5||a>wide-gap*.5||b>high)return false;
        for(const Hole& h:holes)if(a>h.a0-gap&&a<h.a1+gap&&b>h.b0-gap&&b<h.b1+gap)return false;
        return true;
    }
};
// What the hook asks the city and the planet. Both may be called from many threads.
struct World {
    // Nearest surface of ours from a point along a unit direction, planet metres. false = nothing within far.
    // wall = something a climber may hold on to: stone, brick, plaster, concrete, wood cladding. Not glass, doors, cloth, metal, signs.
    bool (*hit)(D3 from,D3 way,double far,double& t,D3& normal,bool& wall)=nullptr;
    double (*land)(D3 up)=nullptr;                             // planet's own ground there, metres from its centre
};
// A wall as it really stands, found by rays from 1.2 m in front of it: relief, windows, doors, lamps, whatever the kit built.
struct Scan {
    static constexpr double pace=.1,start=1.2;
    int across=0,up=0;std::vector<float> depth,foot;std::vector<uint8_t> free;
    bool plain=true;                                           // no World given: a flat wall with the listed holes only
    float at(int i,int j)const{return depth[size_t(j)*across+i];}
    // Rounded to 1/4096 m, so that a scan read from a file is the same to the last bit as one made now.
    static float even(double v){return float(std::floor(v*4096+.5)/4096);}
    void take(const Face& f,const World* world,int gap){
        across=std::max(1,int(f.wide/pace));up=std::max(1,int(f.high/pace));foot.assign(across,0.f);
        plain=!world||!world->hit;if(plain)return;
        depth.assign(size_t(across)*up,1e9f);free.assign(depth.size(),0);
        for(int i=0;i<across;i++){
            const D3 q=f.o+f.u*((i+.5)*pace)+f.n*.15;
            if(world->land)foot[i]=even(world->land(unit(q))-std::sqrt(dot(q,q)));      // height of the soil at the wall
            for(int j=std::max(0,int(foot[i]/pace));j<up;j++){
                double t;D3 n;bool wall=false;
                if(world->hit(f.o+f.u*((i+.5)*pace)+f.up*((j+.5)*pace)+f.n*start,f.n*-1,start+.8,t,n,wall)&&wall&&t>.35&&dot(n,f.n)>.7)depth[size_t(j)*across+i]=even(start-t);
            }
        }
        finish(gap);
    }
    void finish(int gap){
        free.assign(depth.size(),0);
        // Free = the same surface goes on for gap cells to every side, without a step of more than 12 cm.
        for(int j=0;j<up;j++)for(int i=gap;i<across-gap;i++){
            const float d=at(i,j);bool ok=d<1e8f;
            for(int y=std::max(0,j-gap);ok&&y<=std::min(up-1,j+gap);y++)for(int x=i-gap;ok&&x<=i+gap;x++){
                if((y+.5)*pace<foot[x]+pace)continue;            // the soil itself is no opening
                ok=std::abs(at(x,y)-d)<.12f;
            }
            free[size_t(j)*across+i]=ok;
        }
    }
    // A bare wall: nothing can root or climb here.
    void none(const Face& f){across=std::max(1,int(f.wide/pace));up=std::max(1,int(f.high/pace));plain=false;foot.assign(across,0.f);depth.assign(size_t(across)*up,1e9f);free.assign(depth.size(),0);}
    // Packed without loss: feet, then row by row pieces of (length*3+kind): 0 as in the row below, 1 as the cell before, 2 new values. A value = its step from the cell before in 1/4096 m, or "nothing hit".
    static constexpr int64_t gone=int64_t(1)<<40;
    static int64_t whole(float v){return v>1e8f?gone:int64_t(std::llround(double(v)*4096));}
    static void write(std::vector<uint8_t>& to,uint64_t v){while(v>127){to.push_back(uint8_t(v)|128);v>>=7;}to.push_back(uint8_t(v));}
    static bool read(const uint8_t*& c,const uint8_t* end,uint64_t& v){v=0;for(int s=0;s<64;s+=7){if(c>=end)return false;const uint8_t b=*c++;v|=uint64_t(b&127)<<s;if(!(b&128))return true;}return false;}
    static uint64_t fold(int64_t v){return uint64_t(v)<<1^uint64_t(v>>63);}
    static int64_t open(uint64_t v){return int64_t(v>>1)^-int64_t(v&1);}
    void pack(std::vector<uint8_t>& to)const{
        write(to,across);write(to,up);int64_t last=0;for(float v:foot){const int64_t q=whole(v);write(to,fold(q-last));last=q;}
        std::vector<int64_t> under(across,gone),row(across);last=0;
        for(int j=0;j<up;j++){
            for(int i=0;i<across;i++)row[i]=whole(at(i,j));
            const auto run=[&](int i,int kind){int n=0;while(i+n<across&&(kind?i+n>0&&row[i+n]==row[i+n-1]:row[i+n]==under[i+n]))n++;return n;};
            for(int i=0;i<across;){
                int a=run(i,0),b=run(i,1);if(a||b){const int kind=b>a,n=std::max(a,b);write(to,uint64_t(n)*3+kind);i+=n;continue;}
                int n=1;while(i+n<across&&!run(i+n,0)&&!run(i+n,1))n++;write(to,uint64_t(n)*3+2);
                for(int k=0;k<n;k++){const int64_t q=row[i+k];if(q==gone)write(to,0);else{write(to,fold(q-last)+1);last=q;}}i+=n;
            }
            under=row;
        }
    }
    bool unpack(const uint8_t* c,const uint8_t* end,const Face& f,int gap){
        uint64_t a,b,v;if(!read(c,end,a)||!read(c,end,b)||a!=uint64_t(std::max(1,int(f.wide/pace)))||b!=uint64_t(std::max(1,int(f.high/pace)))||a*b>(1u<<26))return false;
        across=int(a);up=int(b);plain=false;foot.assign(across,0.f);depth.assign(size_t(across)*up,1e9f);int64_t last=0;for(float& q:foot){if(!read(c,end,v))return false;last+=open(v);q=float(double(last)/4096);}
        std::vector<int64_t> under(across,gone),row(across);last=0;
        for(int j=0;j<up;j++){
            for(int i=0;i<across;){
                if(!read(c,end,v))return false;const uint64_t n=v/3;const int kind=int(v%3);if(!n||n>uint64_t(across-i)||(kind==1&&!i))return false;
                for(uint64_t k=0;k<n;k++,i++){
                    if(kind==0)row[i]=under[i];else if(kind==1)row[i]=row[i-1];
                    else{uint64_t w;if(!read(c,end,w))return false;if(!w)row[i]=gone;else row[i]=last+=open(w-1);}
                    if(row[i]!=gone)depth[size_t(j)*across+i]=float(double(row[i])/4096);
                }
            }
            under=row;
        }
        if(c!=end)return false;finish(gap);return true;
    }
    int column(double a)const{return std::min(across-1,std::max(0,int(a/pace)));}
    bool open(const Face& f,double a,double b,double gap)const{
        if(!f.open(a,b,gap))return false;
        if(plain)return b>=0;
        const int j=int(std::floor(b/pace));
        return j<up&&b>=foot[column(a)]&&free[size_t(std::max(0,j))*across+column(a)];
    }
    double out(double a,double b)const{
        if(plain)return 0;
        const float d=at(column(a),std::min(up-1,std::max(0,int(b/pace))));return d<1e8f?d:0;
    }
};
// Climbers on a face, or shoots that hang over edge 0 of the bed. For those the face is the free air in front of the edge:
// from, to: the stretch of u where climbers may root.
// o at its left end as seen from outside, up along the wall below, b negative downwards; lip = height and width of the kerb.
struct Vine {Bed root;const World* world=nullptr;bool hangs=false;Face face;double drop=0,lip[2]{},from=0,to=1e9;bool pavedCheck=false;
    bool wire=false;D3 foot,ends[2];double sag=0;              // or across a lane: up the wall from foot to ends[0], along a wire to ends[1]. Face = the upright plane through it
    D3 middle;double bound=0;uint64_t seed=0;};
// One stretch of a kerb or low wall between paving and open ground, from the plan's list of edges. No bed: the planet's own soil, a bit
// denser. a, b = its ends on the line at paving height; na, nb = level unit vectors to the open side, shared with the next stretch.
struct Curb {
    uint64_t id=0;D3 a,b,na,nb;double ground[2]{},top[2]{};   // ground behind and top of the stone, metres above a and b
    double thick=.3,gutter=0,from=0,length=0;bool coped=false; // from = metres from the start of the whole line
    std::vector<std::array<double,2>> gaps;const World* world=nullptr;D3 middle;double bound=0;
    bool gap(double s)const{for(const auto& g:gaps)if(s>g[0]-.12&&s<g[1]+.12)return true;return false;}
};
// A closed area: a convex outline around a centre, or a circle. low and high along n from the centre.
struct Floor {D3 o,u,v,n;double side[8][2]{};int count=0;bool rootOnly=false,paved=false,lawn=false;double radius=0,low=0,high=0;};
class Growth {
    static constexpr double cell=32;
    std::vector<Floor> floors;
    struct Stake {D3 a,b;float half;};
    std::vector<Stake> stakes;
    std::unordered_map<uint64_t,std::vector<uint32_t>> grid,walls,stakeAt;
    struct Ball {D3 way;double radius;};                 // of a town, for the quick no
    std::vector<Ball> towns;
    bool closed=false;
    static uint64_t key(int x,int y,int z){return mix64(uint64_t(uint32_t(x))|uint64_t(uint32_t(y))<<32)^mix64(uint64_t(uint32_t(z))+77);}
    static int lot(double v){return int(std::floor(v/cell));}
    void reach(D3 p,double r){
        const D3 n=unit(p);
        for(auto& t:towns){
            const D3 d=(n-t.way)*RADIUS[0];const double l=std::sqrt(dot(d,d))+r;
            if(l<t.radius)return;
            if(l<4000){t.radius=l;return;}
        }
        towns.push_back({n,r});
    }
public:
    const World* world=nullptr;                                // what stands around the beds; no herb grows into it
    std::vector<Bed> beds;
    void floor(const Floor& f){
        const uint32_t id=uint32_t(floors.size());floors.push_back(f);
        double r=f.radius;for(int i=0;i<f.count;i++)r=std::max(r,std::sqrt(f.side[i][0]*f.side[i][0]+f.side[i][1]*f.side[i][1]));
        reach(f.o,r+8);
        // All cells the box touches, with 4 m to spare: the largest margin of occupied(). Heights: 40 m either way.
        const double wide=r+4,tall=std::max(std::abs(f.low),std::abs(f.high))+40;
        const D3 e{wide+std::abs(f.n.x)*tall,wide+std::abs(f.n.y)*tall,wide+std::abs(f.n.z)*tall};
        for(int z=lot(f.o.z-e.z);z<=lot(f.o.z+e.z);z++)for(int y=lot(f.o.y-e.y);y<=lot(f.o.y+e.y);y++)for(int x=lot(f.o.x-e.x);x<=lot(f.o.x+e.x);x++)
            grid[key(x,y,z)].push_back(id);
    }
    // A footprint of the archive. Spans that are open below let plants grow; everything else on land does not.
    void floor(const Place& p,const Foot& f){
        if(p.body||(f.kind&4))return;
        const double x=f.pos[0],z=f.pos[1],mid=.5*(double(f.low)+f.high);
        const Frame g=placeFrame({p.up[0],p.up[1],p.up[2]},0,{x,mid,z});
        Floor q;q.o=g.o;q.n=g.m[1];q.u=g.m[0]*double(f.axis[0])+g.m[2]*double(f.axis[1]);q.v=cross(q.n,q.u);
        q.low=f.low-mid;q.high=f.high-mid;
        if(f.shape)q.radius=f.half[0];
        else{const double a=f.half[0],b=f.half[1],c[4][2]={{-a,-b},{a,-b},{a,b},{-a,b}};q.count=4;for(int i=0;i<4;i++)for(int k=0;k<2;k++)q.side[i][k]=c[i][k];}
        floor(q);
    }
    // Any convex piece of paving, corners in planet metres, counter-clockwise seen from above.
    void floor(const D3* corner,int count,double thick=.5){
        if(count<3||count>8)return;
        Floor q;D3 m;for(int i=0;i<count;i++)m=m+corner[i];
        q.o=m*(1./count);D3 n;for(int i=0;i<count;i++)n=n+cross(corner[i]-q.o,corner[(i+1)%count]-q.o);
        q.n=unit(n);q.u=unit(corner[1]-corner[0]);q.u=unit(q.u-q.n*dot(q.u,q.n));q.v=cross(q.n,q.u);
        q.low=-thick;q.high=.1;q.count=count;
        for(int i=0;i<count;i++){q.side[i][0]=dot(corner[i]-q.o,q.u);q.side[i][1]=dot(corner[i]-q.o,q.v);}
        floor(q);
    }
    // The planet's own plants stay out of a bed as well: it has its own. Bare patches close the ground and grow nothing.
    int bed(const WorldPatch& w,const Surface& s={},bool keepPanel=false){
        if(w.count<3)return -1;
        Bed b;b.w=w;b.surface=s;double m[2]{};
        for(int i=0;i<w.count;i++)for(int k=0;k<2;k++)m[k]+=w.outline[i][k]/w.count;
        b.middle=w.origin+w.u*m[0]+w.v*m[1];
        Floor f;f.o=b.middle;f.u=w.u;f.v=w.v;f.n=w.normal;f.count=w.count;f.low=-std::max(.3,w.depth);f.high=.6;f.rootOnly=true;
        // The place dug for a tree is not a bare square in the lawn. close() takes those back that stand in paving.
        b.lawn=f.lawn=!s.at&&w.count==4&&w.kind==0&&w.depth>=.5&&w.headroom>=1&&w.underpass<=0&&!planOf(w.bed)&&dot(w.normal,unit(w.origin))>.998;
        for(int i=0;i<w.count;i++){
            for(int k=0;k<2;k++)f.side[i][k]=w.outline[i][k]-m[k];
            b.bound=std::max(b.bound,std::sqrt(f.side[i][0]*f.side[i][0]+f.side[i][1]*f.side[i][1]));
        }
        reach(b.middle,b.bound+8);
        if(dot(f.n,unit(f.o))>.3)floor(f);                 // a wall bed closes no ground
        // An obstructed panel still owns its soil and joins. All plant
        // layers require positive Earth depth before they create a root.
        if((w.kind&1)||(w.depth<=0&&!(keepPanel&&w.depth==0)))return -1;
        beds.push_back(b);return int(beds.size())-1;
    }
    // Things that feet and scythes go round: a post (a = b) or the side of a flight
    // of steps, in planet metres at the soil. They close no ground: trees, stones and
    // walkers do not ask this list. The sward reads it once for each root.
    void stake(D3 a,D3 b,double half){
        const uint32_t id=uint32_t(stakes.size());stakes.push_back({a,b,float(half)});
        const double r=half+1.;
        for(int z=lot(std::min(a.z,b.z)-r);z<=lot(std::max(a.z,b.z)+r);z++)
            for(int y=lot(std::min(a.y,b.y)-r);y<=lot(std::max(a.y,b.y)+r);y++)
                for(int x=lot(std::min(a.x,b.x)-r);x<=lot(std::max(a.x,b.x)+r);x++)stakeAt[key(x,y,z)].push_back(id);
    }
    // Metres from a root to the nearest of them, 1 at most.
    float stakeGap(const double* dir,double radius)const{
        if(stakes.empty())return 1.f;
        const D3 up{dir[0],dir[1],dir[2]},p=up*radius;
        const auto c=stakeAt.find(key(lot(p.x),lot(p.y),lot(p.z)));
        if(c==stakeAt.end())return 1.f;
        double least=1.;
        for(uint32_t id:c->second){
            const Stake& s=stakes[id];
            const D3 way=s.b-s.a,from=p-s.a;
            const double t=std::clamp(dot(from,way)/std::max(1.e-9,dot(way,way)),0.,1.);
            const D3 q=from-way*t;
            const double h=dot(q,up);
            if(std::abs(h)>.8)continue;                    // the high end of open steps has no soil beside it
            const D3 flat=q-up*h;
            least=std::min(least,std::sqrt(dot(flat,flat))-s.half);
        }
        return float(std::max(0.,least));
    }
    std::vector<Vine> vines;
    // Climbers from this bed on this wall, with 0 <= b at the soil. world = nullptr: a flat wall with the holes given.
    int climb(const Bed& root,const Face& f,const World* world=nullptr){
        static const bool none_=[]{const char* q="1";return q&&std::atoi(q)==0;}();if(none_)return -1;      // PERI_CIV_CLIMB=0: no climbers anywhere. Unset: as before
        if(root.w.depth<=0||f.wide<.6||f.high<.6)return -1;
        Vine v;v.root=root;v.world=world;v.face=f;v.middle=f.o+f.u*(.5*f.wide)+f.up*(.5*f.high);v.bound=.5*std::hypot(f.wide,f.high)+.4;
        v.seed=mix64(root.w.bed^mix64(uint64_t(int64_t(std::llround(dot(f.n,{3,5,7})*4096)))+0xc11bull));
        reach(v.middle,v.bound+8);vines.push_back(v);return int(vines.size())-1;
    }
    // Climbers from a pocket along the foot of a wall: edge 0 of the bed is the wall. Shoots may spread past the pocket.
    int pocket(const Bed& root,const World* world,double high=14,double past=1.2){
        const WorldPatch& w=root.w;if(!world||w.count<3)return -1;
        const double *p=w.outline[0],*q=w.outline[1];
        const D3 a=w.origin+w.u*p[0]+w.v*p[1],b=w.origin+w.u*q[0]+w.v*q[1];
        Face f;f.up=unit(a);f.n=cross(w.normal,unit(b-a));f.n=unit(f.n-f.up*dot(f.n,f.up));f.u=cross(f.up,f.n);
        const double l=std::sqrt(dot(b-a,b-a));f.o=b-f.u*past;f.wide=l+2*past;f.high=high;
        const int k=climb(root,f,world);if(k>=0){vines[size_t(k)].from=past;vines[size_t(k)].to=past+l;}return k;
    }
    // Climbers that root in the planet's own soil beside a wall, where no paving lies. Only rain waters them.
    int wild(const Face& f,const World* world,uint64_t seed,double depth=1.2){
        Bed b;b.w.bed=b.w.part=mix64(seed);b.w.origin=b.middle=f.o;b.w.normal=unit(f.o);b.w.depth=depth;b.w.headroom=1000;b.w.rain=1;
        const int k=climb(b,f,world);if(k>=0)vines[size_t(k)].pavedCheck=true;return k;
    }
    // Shoots over edge 0 of the bed, at most drop metres down. What passes below decides drop: doors, heads, windows.
    int hang(const Bed& root,double drop,double lipHigh=.05,double lipWide=.12){
        if(root.w.depth<=0||root.w.count<3||drop<.1)return -1;
        const WorldPatch& w=root.w;const double *p=w.outline[0],*q=w.outline[1];
        const D3 a=w.origin+w.u*p[0]+w.v*p[1],b=w.origin+w.u*q[0]+w.v*q[1],along=unit(b-a);
        Vine v;v.root=root;v.hangs=true;v.drop=drop;v.lip[0]=lipHigh;v.lip[1]=lipWide;
        v.face.o=a;v.face.u=along;v.face.up=w.normal;v.face.n=cross(along,w.normal);
        v.face.wide=std::sqrt(dot(b-a,b-a));v.face.high=lipHigh+.1;
        v.middle=(a+b)*.5-w.normal*(.5*drop);v.bound=.5*std::hypot(v.face.wide,drop)+.7;
        v.seed=mix64(w.bed^mix64(0x4a96ull));
        reach(v.middle,v.bound+8);vines.push_back(v);return int(vines.size())-1;
    }
    // A climber from this bed up the wall to a and along a wire to b. foot = under a, at the soil. Who calls it has checked that both walls are closed there.
    int wire(const Bed& root,D3 foot,D3 a,D3 b,double sag,const World* world=nullptr){
        const D3 up=unit(a),flat=(b-a)-up*dot(b-a,up);const double l=std::sqrt(dot(flat,flat));if(root.w.depth<=0||l<1||dot(a-foot,up)<1)return -1;
        Vine v;v.root=root;v.world=world;v.wire=true;v.foot=foot;v.ends[0]=a;v.ends[1]=b;v.sag=sag;
        Face& f=v.face;f.up=up;f.u=flat*(1/l);f.n=cross(f.u,up);f.o=foot-f.u*.4;f.wide=l+.8;f.high=dot(a-foot,up)+.5;
        v.middle=f.o+f.u*(.5*f.wide)+f.up*(.5*f.high);v.bound=.5*std::hypot(f.wide,f.high)+.8;v.seed=mix64(root.w.bed^0x51f3e9ull);
        reach(v.middle,v.bound+8);vines.push_back(v);return int(vines.size())-1;
    }
    std::vector<Curb> edges;
    // The stone itself closes the ground for wild plants; what grows along it, civ-beds.hpp sows.
    int edge(Curb q){
        const D3 along=q.b-q.a;q.length=std::sqrt(dot(along,along));if(q.length<.05||!q.world||!q.world->land)return -1;
        const D3 up=unit(q.a+q.b);
        Floor f;f.o=(q.a+q.b)*.5;f.n=up;f.u=unit(along-up*dot(along,up));f.v=cross(f.n,f.u);f.count=4;
        const double h=.5*q.length,w=.5*q.thick,fall=std::abs(dot(along,up))*.5;
        const double c[4][2]={{-h,-w},{h,-w},{h,w},{-h,w}};for(int i=0;i<4;i++)for(int k=0;k<2;k++)f.side[i][k]=c[i][k];
        f.low=std::min({0.,q.ground[0],q.ground[1]})-fall-.3;f.high=std::max(q.top[0],q.top[1])+fall;floor(f);
        q.middle=f.o+up*(.5*(q.ground[0]+q.ground[1]));q.bound=h+1.2;
        reach(q.middle,q.bound+8);edges.push_back(q);return int(edges.size())-1;
    }
    // Which wall with climbers does this point of a building belong to? -1 = none. guess = the last answer: neighbours agree.
    int wallAt(D3 p,uint32_t guess)const{
        const auto on=[&](const Vine& v){
            const D3 q=p-v.face.o;
            if(std::abs(dot(q,v.face.n))>.45)return false;
            const double a=dot(q,v.face.u),b=dot(q,v.face.up);
            return a>-.1&&a<v.face.wide+.1&&b<v.face.high+.1&&b>(v.hangs?-v.drop-.2:-.1);
        };
        if(guess<vines.size()&&on(vines[guess]))return int(guess);
        // Neighbouring points lie in the same lot, with or without walls: look it up once.
        thread_local const Growth* whose=nullptr;thread_local uint64_t where=0;thread_local const std::vector<uint32_t>* list=nullptr;
        const uint64_t k=key(lot(p.x),lot(p.y),lot(p.z));
        if(whose!=this||where!=k){const auto c=walls.find(k);whose=closed?this:nullptr;where=k;list=c==walls.end()?nullptr:&c->second;}
        if(list)for(uint32_t i:*list)if(on(vines[i]))return int(i);
        return -1;
    }
    // Beds and walls in groups of up to 64 m, so that nobody has to go through a whole town for the few near him.
    struct Group {D3 middle;double bound=0;std::vector<uint32_t> list;};
    std::vector<Group> bedGroups,vineGroups,edgeGroups;
    template<class T> static std::vector<Group> gather(const std::vector<T>& all){
        std::unordered_map<uint64_t,uint32_t> at;std::vector<Group> out;
        for(uint32_t i=0;i<all.size();i++){const D3 m=all[i].middle;const auto k=at.emplace(key(lot(m.x/2),lot(m.y/2),lot(m.z/2)),uint32_t(out.size()));if(k.second)out.emplace_back();out[k.first->second].list.push_back(i);}
        for(auto& g:out){for(uint32_t i:g.list)g.middle=g.middle+all[i].middle*(1./g.list.size());for(uint32_t i:g.list){const D3 d=all[i].middle-g.middle;g.bound=std::max(g.bound,std::sqrt(dot(d,d))+all[i].bound+.01);}}
        return out;
    }
    // Numbers of everything in the groups that keep(middle, bound) lets through, in rising order: the same order as without groups.
    template<class Keep> static std::vector<uint32_t> pick(const std::vector<Group>& groups,Keep keep){
        std::vector<uint32_t> n;for(const auto& g:groups)if(keep(g.middle,g.bound))n.insert(n.end(),g.list.begin(),g.list.end());
        std::sort(n.begin(),n.end());return n;
    }
    void close(){
        // A tree pit in paving or a bed at the foot of a wall stays a bed: only one with a free hand of land round it carries the lawn.
        {const auto spot=[](const D3& p){return key(int(std::floor(p.x*8)),int(std::floor(p.y*8)),int(std::floor(p.z*8)));};
        std::vector<uint32_t> hemmed;std::unordered_map<uint64_t,bool> open;
        for(uint32_t i=0;i<floors.size();i++)if(floors[i].lawn){
            const Floor& f=floors[i];const D3 up=unit(f.o);const double half=std::max(std::abs(f.side[0][0]),std::abs(f.side[0][1]));
            if(occupied(&up.x,std::sqrt(dot(f.o,f.o)),half+.2,.5,true))hemmed.push_back(i);else open[spot(f.o)]=true;}
        for(uint32_t i:hemmed)floors[i].lawn=false;
        for(Bed& b:beds)b.lawn=b.lawn&&open.count(spot(b.middle));}
        bedGroups=gather(beds);vineGroups=gather(vines);edgeGroups=gather(edges);
        for(uint32_t i=0;i<vines.size();i++){
            if(vines[i].wire)continue;                              // hangs in the air: no surface behind it
            const D3 m=vines[i].middle;const double r=vines[i].bound+.5;
            for(int z=lot(m.z-r);z<=lot(m.z+r);z++)for(int y=lot(m.y-r);y<=lot(m.y+r);y++)for(int x=lot(m.x-r);x<=lot(m.x+r);x++)walls[key(x,y,z)].push_back(i);
        }
        closed=true;
    }
    bool ready()const{return closed;}
    // For who keeps the closed areas in a form of his own (land/closed-ground.hpp): everything but the outline that near() asks is let go.
    void onlyOutline(){Growth g;g.towns=std::move(towns);*this=std::move(g);}
    const std::unordered_map<uint64_t,std::vector<uint32_t>>& everyCell()const{return grid;}
    static uint64_t cellOf(const D3& p){return key(lot(p.x),lot(p.y),lot(p.z));}
    bool empty()const{return towns.empty();}
    const std::vector<Floor>& everyFloor()const{return floors;}
    size_t bytes()const{size_t n=floors.size()*sizeof(Floor)+beds.size()*sizeof(Bed);for(auto& c:grid)n+=64+c.second.capacity()*4;return n;}
    // Is a town within so many metres along the ground? p is any point in that direction.
    bool near(const double* p,double metres)const{
        if(towns.empty())return false;
        const D3 n=unit({p[0],p[1],p[2]});
        for(auto& t:towns){const D3 d=(n-t.way)*RADIUS[0];const double r=t.radius+metres;if(dot(d,d)<r*r)return true;}
        return false;
    }
    template<class Visit> void eachTown(Visit visit)const{for(auto& t:towns)visit(t.way,t.radius);}
    // 1 inside a town, softly down to 0 at 48 m beyond its last thing. dir is a unit vector. A function of the place alone:
    // the seeds, the colour of the ground and the beach sand all ask it, so that they agree.
    double settled(const double* dir)const{
        double most=0;const D3 n{dir[0],dir[1],dir[2]};
        for(auto& t:towns){
            const D3 d=(n-t.way)*RADIUS[0];const double x=std::clamp(1.-(std::sqrt(dot(d,d))-t.radius)/48.,0.,1.);
            most=std::max(most,x*x*(3.-2.*x));
        }
        return most;
    }
    // The root may stand just outside a footprint and its leaves still
    // press against the face. Report separating planes of nearby hard
    // volumes in the root chart. Cuts reserve air and beds reserve soil,
    // neither is a wall. Matching the occupancy grid keeps this local.
    template<class Visit>
    void beside(const double* dir,double radius,double reach,Visit visit)const{
        if(!near(dir,reach))return;
        const D3 p=D3{dir[0],dir[1],dir[2]}*radius;
        const auto c=grid.find(key(lot(p.x),lot(p.y),lot(p.z)));
        if(c==grid.end())return;
        for(uint32_t id:c->second){
            const auto& f=floors[id];
            if(f.rootOnly)continue;
            const D3 d=p-f.o;
            const double h=dot(d,f.n);
            if(h<f.low-reach||h>f.high+(f.paved?std::max(.5,reach):.12*reach))continue;
            const double a=dot(d,f.u),b=dot(d,f.v);
            D3 normal;
            double room;
            if(f.radius>0){
                const double r=std::sqrt(a*a+b*b);
                room=r-f.radius;
                if(room<reach&&r>1.e-6)normal=(f.u*a+f.v*b)*(1./r);
            }else{
                room=-1.e6;
                for(int e=0;e<f.count&&room<reach;++e){
                    const double *s=f.side[e],*q=f.side[(e+1)%f.count],x=q[0]-s[0],y=q[1]-s[1],l=std::sqrt(x*x+y*y);
                    if(l<1.e-6)continue;
                    const double gap=(y*(a-s[0])-x*(b-s[1]))/l;
                    if(gap>room){
                        room=gap;
                        normal=(f.u*y-f.v*x)*(1./l);
                    }
                }
            }
            // The edge above paving is reserved up to the shoot's
            // full standing height, including the swept ends in wind.
            if(room<reach)visit(normal,float(room),f.paved?0.f:float(f.high-h),float(f.low-h));
        }
    }
    // May a wild plant of this reach and height stand here? dir is a unit vector, radius the distance of its root from the
    // planet's centre. A slab far above the ground (more than the plant is tall) or deep under it closes nothing.
    bool occupied(const double* dir,double radius,double wide,double tall,bool grass=false)const{      // grass: asked for the sward, which goes on over the places of trees on open land
        if(!near(dir,wide))return false;
        const D3 p=D3{dir[0],dir[1],dir[2]}*radius;
        const auto c=grid.find(cellOf(p));
        if(c==grid.end())return false;
        wide=std::min(wide,4.);
        for(uint32_t i:c->second)if(!(grass&&floors[i].lawn)&&covers(floors[i],p,wide,tall))return true;
        return false;
    }
    static bool covers(const Floor& f,const D3& p,double wide,double tall){
        const D3 d=p-f.o;const double h=dot(d,f.n);
        if(h<f.low-tall||h>f.high+.5)return false;
        const double a=dot(d,f.u),b=dot(d,f.v);
        if(f.radius>0)return a*a+b*b<(f.radius+wide)*(f.radius+wide);
        bool in=true;
        for(int e=0;e<f.count&&in;e++){
            const double *s=f.side[e],*q=f.side[(e+1)%f.count],x=q[0]-s[0],y=q[1]-s[1],l=std::sqrt(x*x+y*y);
            in=l<1e-6||(x*(b-s[1])-y*(a-s[0]))/l>-wide;
        }
        return in;
    }
    // Metres from this point of the land up to the level earth of such a place, 0 where the land itself lies on top.
    double lifted(const double* dir,double radius)const{
        if(!near(dir,0.))return 0;
        const D3 p=D3{dir[0],dir[1],dir[2]}*radius;const auto c=grid.find(key(lot(p.x),lot(p.y),lot(p.z)));if(c==grid.end())return 0;
        double most=0;
        for(uint32_t i:c->second){
            const Floor& f=floors[i];if(!f.lawn)continue;
            const D3 d=p-f.o;const double up=-dot(d,f.n);if(up<=most||up>.6)continue;
            const double a=dot(d,f.u),b=dot(d,f.v);bool in=true;
            for(int e=0;e<f.count&&in;e++){const double *s=f.side[e],*q=f.side[(e+1)%f.count];in=(q[0]-s[0])*(b-s[1])-(q[1]-s[1])*(a-s[0])>=0;}
            if(in)most=up;
        }
        return most;
    }
    // How wide a plant may be before occupied() says yes: metres to the nearest closed area, below 0 inside, at most `most` (up to 4).
    double distance(const double* dir,double radius,double most,double tall)const{
        if(!near(dir,most))return most;
        const D3 p=D3{dir[0],dir[1],dir[2]}*radius;const auto c=grid.find(key(lot(p.x),lot(p.y),lot(p.z)));if(c==grid.end())return most;
        for(uint32_t i:c->second)if(!floors[i].lawn)nearer(floors[i],p,tall,most);
        return most;
    }
    // One closed area of distance(): lowers `most` where it is nearer.
    static void nearer(const Floor& f,const D3& p,double tall,double& most){
        {
            const D3 d=p-f.o;const double h=dot(d,f.n);if(h<f.low-tall||h>f.high+.5)return;
            const double a=dot(d,f.u),b=dot(d,f.v);if(f.radius>0){most=std::min(most,std::sqrt(a*a+b*b)-f.radius);return;}
            double out=-1.e9;
            for(int e=0;e<f.count&&out<most;e++){const double *s=f.side[e],*q=f.side[(e+1)%f.count],x=q[0]-s[0],y=q[1]-s[1],l=std::sqrt(x*x+y*y);if(l>=1e-6)out=std::max(out,(y*(a-s[0])-x*(b-s[1]))/l);}
            if(out>.06&&out<most){       // outside the outline widened by 6 cm: the true distance to it
                double best=1.e18,x0[8],y0[8],nx[8],ny[8],c0[8];int n=0;
                for(int e=0;e<f.count;e++){const double *s=f.side[e],*q=f.side[(e+1)%f.count],x=q[0]-s[0],y=q[1]-s[1],l=std::sqrt(x*x+y*y);if(l<1e-6)continue;nx[n]=y/l;ny[n]=-x/l;c0[n]=(y*s[0]-x*s[1])/l+.06;++n;}
                for(int e=0;e<n;e++){const int g=(e+n-1)%n;const double w=nx[g]*ny[e]-ny[g]*nx[e];if(std::abs(w)<1e-9){x0[e]=nx[e]*c0[e];y0[e]=ny[e]*c0[e];continue;}x0[e]=(c0[g]*ny[e]-c0[e]*ny[g])/w;y0[e]=(nx[g]*c0[e]-nx[e]*c0[g])/w;}
                for(int e=0;e<n;e++){const int g=(e+1)%n;const double x=x0[g]-x0[e],y=y0[g]-y0[e],t=std::clamp(((a-x0[e])*x+(b-y0[e])*y)/std::max(1e-12,x*x+y*y),0.,1.),u=a-x0[e]-t*x,v=b-y0[e]-t*y;best=std::min(best,u*u+v*v);}
                if(n>2)out=std::max(out,.06+std::sqrt(best));
            }
            most=std::min(most,out);
        }
    }
    // distance() for the soil rays of a picture, up to 1.2 m. A cell of one metre keeps the areas that can lie so near to any of
    // its points; the others of its lot never lower the answer. Deeper inside than .97 m the answer may be any number below -.97.
    struct EdgeGrid {
        static constexpr double most=1.2,tall=2.,deep=.97;
        static constexpr int count=1024,room=28;
        struct alignas(64) Tile {
            int32_t x=0,y=0,z=0;
            bool used=false,sunk=false;
            uint16_t entries=0;
            uint32_t list[room];
        };
        static_assert(sizeof(Tile)==128);
        std::array<Tile,count> cache{};
        double distance(const Growth& host,const double* dir,double radius){
            if(!host.ready()||!(radius>0.&&radius<4.e7))return host.distance(dir,radius,most,tall);
            if(!host.near(dir,most))return most;
            const D3 p=D3{dir[0],dir[1],dir[2]}*radius;
            const int x=int(std::floor(p.x)),y=int(std::floor(p.y)),z=int(std::floor(p.z));
            const uint32_t hash=uint32_t(x)*0xac564b05u+uint32_t(y)*0x6ba74be5u+uint32_t(z)*0xb2449d4bu;
            auto& e=cache[(hash^(hash>>16))&(count-1)];
            if(!e.used||e.x!=x||e.y!=y||e.z!=z){
                e.used=true;e.sunk=false;e.x=x;e.y=y;e.z=z;e.entries=0;
                const auto group=host.grid.find(key(lot(p.x),lot(p.y),lot(p.z)));
                if(group!=host.grid.end()){
                    const D3 centre{x+.5,y+.5,z+.5};
                    // The support of the cell, a little more than exact, as in TurfGrid.
                    const auto extent=[](D3 n){return .500001*(std::abs(n.x)+std::abs(n.y)+std::abs(n.z))+.0000001;};
                    for(uint32_t id:group->second){
                        const Floor& f=host.floors[id];if(f.lawn)continue;
                        const D3 d=centre-f.o;
                        const double h=dot(d,f.n),rise=extent(f.n);
                        if(h+rise<f.low-tall||h-rise>f.high+.5)continue;
                        bool sunk=h-rise>=f.low-tall&&h+rise<=f.high+.5,beyond=false;
                        const double a=dot(d,f.u),b=dot(d,f.v);
                        if(f.radius>0){
                            const double project=std::sqrt(extent(f.u)*extent(f.u)+extent(f.v)*extent(f.v)),far=std::sqrt(a*a+b*b)-f.radius;
                            beyond=far-project>most;
                            if(far+project>-deep)sunk=false;
                        }else for(int i=0;i<f.count;++i){
                            const auto* u=f.side[i];const auto* v=f.side[(i+1)%f.count];
                            const double sx=v[0]-u[0],sy=v[1]-u[1],l=std::sqrt(sx*sx+sy*sy);
                            if(l<1.e-6)continue;
                            const double gap=(sy*(a-u[0])-sx*(b-u[1]))/l,out=extent(f.u*sy-f.v*sx)/l;
                            if(gap-out>most+1.e-6){beyond=true;break;}
                            if(gap+out>-deep)sunk=false;
                        }
                        if(beyond)continue;
                        if(sunk){e.sunk=true;break;}
                        if(e.entries<room)e.list[e.entries]=id;
                        if(e.entries<=room)++e.entries;
                    }
                }
            }
            if(e.sunk)return -1.;
            if(e.entries>room)return host.distance(dir,radius,most,tall);
            double near=most;
            for(int i=0;i<e.entries&&near>-deep;i++)nearer(host.floors[e.list[i]],p,tall,near);
            return near;
        }
    };
    // Retain full scalar contact near a plot boundary. Each soil ray
    // uses the same fixed growth test, with a 6 cm horizontal reserve.
    // These cells divide the 32 m lot exactly, including at negative
    // coordinates. Only redetermine the candidate floors on crossing a
    // cell boundary. The published planting registry stays immutable.
    struct TurfGrid {
        struct alignas(64) Tile {
            int32_t x=0,y=0,z=0;
            uint8_t scale=0;
            bool inside=false;
            uint16_t entries=0;
            uint32_t list[12];
        };
        static_assert(cell==32.&&sizeof(Tile)==64);
        static constexpr int count=1024;
        std::array<Tile,count> cache{};
        // Both resolutions tile a 32 m lot by integer intervals.
        // Cell scale is part of the key, even within mixed depth packets.
        template<int scale,int reserve=6>
        bool test(const Growth& host,const double* dir,double radius) {
            static_assert(scale==1||scale==2);
            constexpr double pitch=double(scale),wide=reserve/100.,tall=2.;
            if(!host.ready()||!(radius>0.&&radius<4.e7))return host.occupied(dir,radius,wide,tall,true);
            if(!host.near(dir,wide))return false;
            const D3 p=D3{dir[0],dir[1],dir[2]}*radius;
            const int x=int(std::floor(p.x/pitch)),y=int(std::floor(p.y/pitch)),z=int(std::floor(p.z/pitch));
            uint32_t hash=uint32_t(x)*0xac564b05u+uint32_t(y)*0x6ba74be5u+uint32_t(z)*0xb2449d4bu;
            auto& e=cache[(hash^(hash>>16))&(count-1)];
            if(e.scale!=scale||e.x!=x||e.y!=y||e.z!=z){
                e.scale=scale;e.inside=false;e.x=x;e.y=y;e.z=z;e.entries=0;
                const auto group=host.grid.find(key(lot(p.x),lot(p.y),lot(p.z)));
                if(group==host.grid.end())return false;
                const D3 centre{(x+.5)*pitch,(y+.5)*pitch,(z+.5)*pitch};
                // Enclose even coordinates exactly on a bin face. For any
                // linear test n, this is the support of the world-space box.
                const double half=.5*pitch+.000001;
                auto extent=[&](D3 n){return half*(std::abs(n.x)+std::abs(n.y)+std::abs(n.z))+.0000001;};
                for(uint32_t id:group->second){
                    const auto& f=host.floors[id];if(f.lawn)continue;
                    const D3 d=centre-f.o;
                    const double h=dot(d,f.n),rise=extent(f.n);
                    if(h+rise<f.low-tall||h-rise>f.high+.5)continue;
                    bool inside=h-rise>=f.low-tall&&h+rise<=f.high+.5;
                    const double a=dot(d,f.u),b=dot(d,f.v);
                    if(f.radius>0){
                        const double project=std::sqrt(extent(f.u)*extent(f.u)+extent(f.v)*extent(f.v));
                        const double r=f.radius+wide,normal=std::sqrt(a*a+b*b);
                        if(normal>r+project)continue;
                        if(normal+project>=r)inside=false;
                    }else{
                        bool beyond=false;
                        for(int i=0;i<f.count;++i){
                            const auto* u=f.side[i];const auto* v=f.side[(i+1)%f.count];
                            const double x=v[0]-u[0],y=v[1]-u[1],l=std::sqrt(x*x+y*y);
                            if(l<1.e-6)continue;
                            const double gap=y*(a-u[0])-x*(b-u[1]),out=extent(f.u*y-f.v*x),edge=l*wide;
                            if(gap-out>edge){beyond=true;break;}
                            if(gap+out>=edge)inside=false;
                        }
                        if(beyond)continue;
                    }
                    if(inside){e.inside=true;break;}
                    if(e.entries<12)e.list[e.entries]=id;
                    if(e.entries<=12)++e.entries;
                }
            }
            if(e.inside)return true;
            // A worker keeps this table bounded even if every service
            // in a dense district shares one narrow edge.
            if(e.entries>12)return host.occupied(dir,radius,wide,tall,true);
            for(int j=0;j<e.entries;j++){
                const uint32_t i=e.list[j];
                const Floor& f=host.floors[i];const D3 d=p-f.o;const double h=dot(d,f.n);
                if(h<f.low-tall||h>f.high+.5)continue;
                const double a=dot(d,f.u),b=dot(d,f.v);
                if(f.radius>0){if(a*a+b*b<(f.radius+wide)*(f.radius+wide))return true;continue;}
                bool in=true;
                for(int e=0;e<f.count&&in;e++){
                    const double *s=f.side[e],*q=f.side[(e+1)%f.count],x=q[0]-s[0],y=q[1]-s[1],l=std::sqrt(x*x+y*y);
                    in=l<1e-6||(x*(b-s[1])-y*(a-s[0]))/l>-wide;
                }
                if(in)return true;
            }
            return false;
        }
    };
};
inline std::atomic<const Growth*>& growthSlot(){static std::atomic<const Growth*> slot{nullptr};return slot;}
inline const Growth& growth(){static const Growth none;const Growth* g=growthSlot().load(std::memory_order_acquire);return g?*g:none;}
// Work that has to be finished before the first picture, shared among threads: f(0) .. f(n-1), in any order.
template<class Do> void everyone(size_t n,Do f){
    std::atomic<size_t> next{0};const auto work=[&]{for(size_t i;(i=next.fetch_add(16))<n;)for(size_t k=i;k<std::min(n,i+16);k++)f(k);};
    std::vector<std::thread> all;for(size_t i=1;i<std::min<size_t>({size_t(std::max(1u,std::thread::hardware_concurrency())),16,n/16+1});i++)all.emplace_back(work);
    work();for(auto& t:all)t.join();
}
// What the garden prepares once the town is planted (it registers itself, civ-vines.hpp). Nothing shared is made during a picture.
// The place file the town was planted from. A place among several has its own settings, so getenv does not know it.
inline std::string& plantedFrom(){static std::string s;return s;}
struct World;inline const World*& plantWorld(){static const World* w=nullptr;return w;}      // the town's, set by fill()
inline size_t& ownFloors(){static size_t n=0;return n;}                                   // of its floors, the first so many are the planted town's; the others only keep wild plants out
inline void (*&afterPlanting())(){static void (*f)()=nullptr;return f;}
// Optional soil provenance, installed once before any growth is
// published. A true result supplies a source point in planet metres.
// The receiver, normal, lighting and collision stay on this bed.
using ClimateMap=bool (*)(const Bed&,D3& metres);
inline ClimateMap& climateMap(){static ClimateMap map=nullptr;return map;}
inline void registerClimate(ClimateMap map){climateMap()=map;}
// Lives until the program ends. A second call changes nothing and returns false.
inline bool publish(const Growth* g){const Growth* none=nullptr;return g&&g->ready()&&growthSlot().compare_exchange_strong(none,g,std::memory_order_acq_rel);}
}
