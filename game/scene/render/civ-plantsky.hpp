// How much of the sky houses leave free for plants, made once and read without rays. Owner: plants agent. Table: civ-airtable.hpp.
//   PERI_CIV_PLANTSKY=FILE           read it (mapped: only what is looked at takes memory). Missing or of another town: plants get the whole sky, as before, and one line says so.
//   PERI_CIV_PLANTSKY_MAKE=THREADS   make FILE first. Minutes; never on the live server.
// Only what we built is asked; mountains are in the engine's own share of sky already. A step of 4 m across and 2 m up.
#pragma once
#include "civ-ground.hpp"
#include "civ-airtable.hpp"
#include <chrono>
#include <cstdlib>
namespace peri::civ {
class PlantSky {
    AirTable table;D3 o,e,u,n;bool on=false;double mid[2]{},half[2]{};      // the town's box, level
    static PlantSky& self(){static PlantSky s;return s;}
    void local(D3 p,double q[3])const{const D3 d=p-o;q[0]=dot(d,e);q[1]=dot(d,u);q[2]=dot(d,n);}
    D3 planet(const double q[3])const{return o+e*q[0]+u*q[1]+n*q[2];}
    template<class Land> void wanted(const Land& land){
        double q[3];const auto post=[&](D3 at,double around,double from,double to){const D3 up=unit(at);for(double h=from;;h+=4){local(at+up*std::min(h,to),q);table.want(q,around,0);if(h>=to)break;}};
        const auto& g=growth();
        // All land within 80 m of a house, as far as a ray goes: 2 m below to 12 m above the soil. Farther out nothing of ours is in the way.
        constexpr double pace=8;std::unordered_set<uint64_t> done;
        for(size_t k=0;k<ownFloors()&&k<g.everyFloor().size();k++){const auto& f=g.everyFloor()[k];
            double r=f.radius;for(int i=0;i<f.count;i++)r=std::max(r,std::hypot(f.side[i][0],f.side[i][1]));r+=80;double m[3];local(f.o,m);const int n=int(std::ceil(r/pace)),X=int(std::floor(m[0]/pace)),Z=int(std::floor(m[2]/pace));
            for(int z=-n;z<=n;z++)for(int x=-n;x<=n;x++){if(double(x)*x+double(z)*z>double(n)*n||!done.insert(uint64_t(uint32_t(X+x))<<32|uint32_t(Z+z)).second)continue;
                const double at[3]={(X+x)*pace,m[1],(Z+z)*pace};const D3 way=unit(planet(at));post(way*land(way),pace*.75,-6,12);}
        }
        for(const auto& b:g.beds)post(b.middle,b.bound+1,-1,8);
        for(const auto& v:g.vines){const double low=v.hangs?-v.drop-1:-1,high=v.face.high+1;for(double a=-.5;;a+=4){const double at=std::min(a,v.face.wide+.5);for(double b=low;;b+=4){local(v.face.o+v.face.u*at+v.face.up*std::min(b,high)+v.face.n*.3,q);table.want(q,1);if(b>=high)break;}if(a>=v.face.wide+.5)break;}}
    }
public:
    // After the town is planted. id: the fingerprint that also guards the climbers' file.
    static void prepare(const World* world,uint64_t id){
        const char* file=std::getenv("PERI_CIV_PLANTSKY");if(!file||!*file)return;auto& s=self();const auto& g=growth();
        if(g.beds.empty()&&g.vines.empty())return;
        s.o=g.vines.empty()?g.beds[0].middle:g.vines[0].face.o;s.u=unit(s.o);s.e=unit(cross(std::abs(s.u.y)<.96?D3{0,1,0}:D3{1,0,0},s.u));s.n=cross(s.u,s.e);id=mix64(id^0x736b79ull);
        double low[2]={1e300,1e300},high[2]={-1e300,-1e300};for(size_t k=0;k<ownFloors()&&k<g.everyFloor().size();k++){const auto& f=g.everyFloor()[k];double q[3],r=f.radius;for(int i=0;i<f.count;i++)r=std::max(r,std::hypot(f.side[i][0],f.side[i][1]));s.local(f.o,q);for(int e=0;e<2;e++){low[e]=std::min(low[e],q[2*e]-r-80);high[e]=std::max(high[e],q[2*e]+r+80);}}
        for(int e=0;e<2;e++)s.mid[e]=(low[e]+high[e])/2,s.half[e]=(high[e]-low[e])/2;
        if(const char* make=std::getenv("PERI_CIV_PLANTSKY_MAKE")){
            if(!world||!world->hit||!world->land)return;const auto begin=std::chrono::steady_clock::now();s.table=AirTable(1,8,4,2);s.wanted([&](D3 d){return world->land(d);});
            static D3 way[rays];for(int k=0;k<rays;k++){const double q=(k+.5)/rays,t=2.3999632*k,flat=std::sqrt(q);way[k]={flat*std::cos(t),std::sqrt(1-q),flat*std::sin(t)};}      // spread by the cosine about the vertical
            const auto deep=[&](const double q[3]){thread_local double last[3]={1e300,0,0};thread_local bool under=false;if(q[0]!=last[0]||q[1]!=last[1]||q[2]!=last[2]){for(int i=0;i<3;i++)last[i]=q[i];const D3 p=s.planet(q);under=std::sqrt(dot(p,p))<world->land(unit(p))-.05;}return under;};
            s.table.fill(std::max(1,std::atoi(make)),[&](const double q[3],const double d[3],double far)->AirTable::Reach{
                if(deep(q))return {0,true};                          // under the soil: the point never counts
                double t;D3 m;bool wall;if(!world->hit(s.planet(q),s.e*d[0]+s.u*d[1]+s.n*d[2],far,t,m,wall))return {far+1,false};return {t,false};
            },[&](const double q[3],float* out){
                const D3 p=s.planet(q);int free=0;double t;D3 m;bool wall;for(const D3& w:way)free+=!world->hit(p,s.e*w.x+s.u*w.y+s.n*w.z,80,t,m,wall);out[0]=float(free)/rays;
            });
            const bool good=s.table.save(file,id);std::fprintf(stderr,"PERI_CIV plant sky: %zu blocks, %.1f MB, made in %.0f s, %s\n",s.table.blocks(),s.table.bytes()/1e6,std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count(),good?"written":"NOT WRITTEN");
        }
        const auto begin=std::chrono::steady_clock::now();s.table=AirTable();s.on=s.table.map(file,id);
        std::fprintf(stderr,"PERI_CIV plant sky: %s, %.2f s\n",s.on?"file mapped":"file missing or of another town, plants get the whole sky",std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count());
    }
    static bool active(){return self().on;}
    // Planet metres. Below 0 where nothing is stored: the caller then asks by rays. Farther than 80 m from every house: 1, the whole sky.
    static float at(D3 p){const auto& s=self();double q[3];s.local(p,q);if(std::abs(q[0]-s.mid[0])>s.half[0]||std::abs(q[2]-s.mid[1])>s.half[1])return 1.f;float v;return s.table.read(q,0,1,&v)?v:-1.f;}
    static constexpr int rays=64;
};
}
