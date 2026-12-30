#pragma once
#include "civ-ground.hpp"
#include "civ-bedsoil.hpp"
#include "civ-deck-seams.hpp"
#include "civ-deck-soil.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_set>

// The ship is rigid. Rotating a fresh ground frame under every plot would
// bend the soil away from its supporting panels at the ends of the deck.
namespace peri::civ::deck {
struct Map {
    D3 o{},x{},y{},z{},source{};
    D3 vector(D3 v)const{return x*v.x+y*v.y+z*v.z;}
    D3 local(D3 p)const{p=p-o;return {dot(x,p),dot(y,p),dot(z,p)};}
};
struct Site {const Map* chart;int seed;Surface shape{};};
inline void panel(const void* ptr,double a,double b,float& y,float& earth){
    const auto& s=*static_cast<const Site*>(ptr);
    if(s.shape.at)s.shape.at(s.shape.self,a,b,y,earth);
    else {y=0;earth=1;}
}
inline const Site* site(const Bed& b){
    return b.surface.at==panel?static_cast<const Site*>(b.surface.self):nullptr;
}
inline Plot use(const Bed& b,D3 p){
    const Site* s=site(b);if(!s)return {};
    const D3 a=s->chart->local(p);
    return Plot::at(s->seed,a.x,a.y,a.z);
}
inline float ceiling(const Bed& b,double a,double v,float rise,double height){
    const Site* s=site(b);
    return s?DeckSoil::ceiling(s->shape,a,v,rise,height):1.e9f;
}
inline double depth(const Bed& b,double a,double v){
    const Site* s=site(b);
    return s?std::min(b.w.depth,DeckSoil::depth(s->shape,a,v)):b.w.depth;
}
inline bool donor(const Bed& b,D3& p){
    const Site* s=site(b);if(!s)return false;
    p=s->chart->source;return true;
}
inline uint64_t id(const char* s) {
    uint64_t h=14695981039346656037ull;
    for(;*s;s++)h=(h^uint64_t(uint8_t(*s)))*1099511628211ull;
    return h;
}
inline bool unitLength(D3 v){return std::abs(dot(v,v)-1)<.0001;}
inline bool bounded(D3 v,double r){return dot(v,v)<r*r;}

// Data is bound to the craft and crown ledger by the preparation manifest.
// This reader rechecks the orientation, origin, counts and unique bed names.
// Only invoked during the single-threaded publication of immutable Growth.
inline bool load(Growth& g,const char* file,std::string& why){
    if(!file||!*file)return true;
    static Map map;
    static DeckSoil earth;
    static std::deque<Site> shapes;
    const char* craft=std::getenv("PERI_CIV_DECK_EARTH");
    const bool measured=craft&&*craft;
    const char* flats="0";
    const bool measureFlat=measured&&flats&&*flats=='1';
    static const Site row{&map,7},bank{&map,9};
    constexpr D3 launch{-9763093.285320,-464732.355750,2161929.992337};
    constexpr D3 axis{.21620172121448369,0,.97634871626068853};
    const Surface top{panel,&row},slope{panel,&bank};
    std::FILE* in=std::fopen(file,"r");
    if(!in){why="cannot read rigid deck bed list";return false;}
    size_t number=0,flat=0,open=0;
    auto fail=[&](const char* message){
        std::fclose(in);why="rigid deck row "+std::to_string(number)+" "+message;return false;
    };
    DeckSeams seams;
    std::unordered_set<uint64_t> names;
    names.reserve(125000);bool placed=false;
    char line[1024];Map frame{};
    while(std::fgets(line,sizeof(line),in)){
        ++number;
        if(!std::strchr(line,'\n')&&!std::feof(in))return fail("overlong");
        if(!std::strncmp(line,"# origin ",9)){
            auto &o=frame.o,&x=frame.x,&y=frame.y,&z=frame.z;
            double zero=0;char extra;
            if(placed||std::sscanf(line,"# origin %lf%lf%lf%lf | axes %lf%lf%lf%lf%lf%lf%lf%lf%lf %c",
                &o.x,&o.y,&o.z,&zero,&x.x,&x.y,&x.z,&y.x,&y.y,&y.z,&z.x,&z.y,&z.z,&extra)!=13
                ||zero!=7790||!bounded(o-launch,.001)||!bounded(x-axis,1.e-9)
                ||!bounded(y-unit(launch),1.e-8)||!bounded(z-cross(y,x),1.e-9))
                return fail("wrong deck frame");
            frame.source={-9767260.969,-464621.752,2132101.549};
            map=frame;placed=true;
            if(measured&&(!earth.load(craft,map.o,map.x,map.y,map.z)||!earth.deck4()))
                return fail("expected deck4-earth3 Earth20 panels");
            continue;
        }
        if(line[0]=='#'||line[0]=='\n')continue;
        char kind[9],name[96],extra;D3 p,n,u;double a,b;
        WorldPatch w{};
        if(!placed||std::sscanf(line,"spot %8s %lf%lf%lf%lf%lf%lf%lf%lf%lf%lf%lf%lf%lf%lf%lf %95s %c",
            kind,&p.x,&p.y,&p.z,&n.x,&n.y,&n.z,&u.x,&u.y,&u.z,&a,&b,&w.depth,&w.headroom,&w.water,&w.rain,name,&extra)!=17)
            return fail("invalid plot record");
        bool bare=std::strcmp(kind,"open")==0;
        if((!bare&&std::strcmp(kind,"bed")!=0)||!bounded(p,10000)||!unitLength(n)||!unitLength(u)||
           !(std::abs(dot(n,u))<.0001&&a>0&&a<100&&b>0&&b<100&&w.water>=0&&w.water<=1&&
             w.rain>=0&&w.rain<=1&&w.depth>=0&&w.depth<50&&w.headroom>=0&&w.headroom<500))
            return fail("invalid plot dimensions");
        w.part=w.bed=id(name);
        if(!w.bed||!names.insert(w.bed).second)return fail("duplicate plot");
        w.origin=map.o+map.vector(p);w.normal=unit(map.vector(n));w.u=unit(map.vector(u));w.v=cross(w.normal,w.u);
        w.side=1.2;w.count=4;w.kind=bare&&!measured?1:0;
        w.hasGravity=true;w.gravity=map.y*-9.81;
        if(bare&&measured){w.v=unit(w.v);w.u=unit(cross(w.v,w.normal));}
        for(int e=0;e<4;++e){
            w.sides[e]=w.side;w.outline[e][0]=(e==1||e==2)?a:-a;w.outline[e][1]=e<2?-b:b;
        }
        // A bank carries roots only when it has a matching actual slab.
        Surface surface=bare?slope:top;
        if((bare&&measured)||(!bare&&measureFlat)){
            shapes.push_back({&map,bare?9:7,earth.surface(w,bare?9:7)});
            surface.self=&shapes.back();
        }
        int i=g.bed(w,surface,true);if(i<0)soil::registerBed(w,surface);
        if(bare){if(measured&&i<0)return fail("unpublished bank");++open;continue;}
        if(i<0)return fail("unpublished plot");
        seams.add(name,size_t(i));++flat;
    }
    if(std::ferror(in)||flat!=121178||open!=2311)return fail("incomplete deck4-earth3");
    std::fclose(in);
    size_t pairs=seams.apply(g.beds);
    if(pairs!=72680){why="unexpected deck4-earth3 panel joins";return false;}
    if(measured&&DeckAir::enabled()){
        if(!earth.measureSky(craft)){why="invalid deck clearance geometry";return false;}
        registerRootRoom(ceiling);
    }
    registerPlot(use);registerClimate(donor);registerRootDepth(depth);
    std::fprintf(stderr,"PERI_CIV deck plots=%zu soilOnly=%zu seamPairs=%zu measured=%zu\n",
                 flat+(measured?open:0),measured?0:open,pairs,shapes.size());
    return true;
}
} // namespace peri::civ::deck
