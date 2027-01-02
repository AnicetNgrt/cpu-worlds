#pragma once
#include "earth.hpp"
#include <cstdlib>
#include <cmath>
#include <algorithm>
// PERI_WARM_BEACH=1: every warm coast has bright shell and coral sand and palms at its edge, not the islands alone. Unset: the old shores.
namespace peri::warmcoast {
inline bool on(){static const bool v=[]{const char* s="1";return s&&*s&&*s!='0';}();return v;}
// lat2: square of the sine of the latitude. Coral and shell sand end where the sea falls below about 23 degrees in the year's mean.
inline float share(double lat2){const float t=float(std::min(1.,std::max(0.,(.27-lat2)*10.)));return t*t*(3.f-2.f*t);}
}
#include "plate-store.hpp"
#include "ephemeris.hpp"
namespace peri::biosphere {
// Set by isles.hpp when a list of islands is loaded: green share, island share, height over the sea at a point of the planet.
inline bool (*islandLife)(double,double,double,float*)=nullptr;
inline thread_local float islandRib=0.f;      // the same point: 1 on a crest, 0 on the floor of a valley
inline thread_local bool islandCool=false;      // set by islandLife for the point just asked: an island of the cool sea, no palms, no coral
// Groups of palms on the sand, some 25 m wide with open beach between them, from just above the wash up to the wood. The server has the same lines (trees.mjs).
struct Grove {double low,share;};      // low: 1 on the beach, 0 in the wood; share: 1 inside a group
inline Grove islandGrove(double x,double y,double z,double h){
    const auto ease=[](double t){t=std::min(1.,std::max(0.,t));return t*t*(3.-2.*t);};
    const double low=ease((8.-h)/3.),open=low*ease((h-.55)/.5);
    if(!(open>0.))return {low,0.};
    const double k=1.e7/std::sqrt(x*x+y*y+z*z);x*=k;y*=k;z*=k;
    const double m=(std::sin(x/13.1+y/17.3+2.1*std::sin(z/41.))+std::sin(y/11.7-z/15.9+1.9*std::sin(x/53.))+std::sin(z/12.3-x/19.1+2.3*std::sin(y/47.)))/3.;
    return {low,open*ease((m-.12)/.35)};
}
using Header=plates::Header;
struct Map {
    const Header* header=nullptr;
    const uint32_t* trees=nullptr;
    const uint32_t* herbs=nullptr;
    const uint32_t* regime=nullptr;
    // The local atlas resolves the growing season. Its latitudinal
    // envelope also bounds the tree generator, shading and collision.
    // Older maps retain their original root acceptance and culling.
    float treeBegin=.647f,treeEnd=.865f,treeSpan=.218f;
    size_t bytes=0;
    explicit Map(const char* path){
        // An explicit empty setting requests the pre-atlas planet.
        // An unset environment follows the activation link in cwd.
        const auto& terrain=plates::pelagos();
        if(!path){
            if(!terrain.header)return;
            path="maps/life.pve";
            struct stat status{};
            if(stat(path,&status)!=0){
                if(errno==ENOENT||errno==ENOTDIR)return;
                throw std::runtime_error("cannot inspect maps/life.pve");
            }
            if(!S_ISREG(status.st_mode))return;
        }else if(!*path)return;
        int fd=open(path,O_RDONLY|O_CLOEXEC|O_NONBLOCK);
        if(fd<0)throw std::runtime_error("PERI_BIOSPHERE not readable");
        struct stat statbuf{};
        if(fstat(fd,&statbuf)!=0||!S_ISREG(statbuf.st_mode)||statbuf.st_size<off_t(sizeof(Header))){
            close(fd);throw std::runtime_error("invalid biosphere file");
        }
        bytes=size_t(statbuf.st_size);
        void* p=mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,fd,0);
        close(fd);
        if(p==MAP_FAILED)throw std::runtime_error("biosphere mapping failed");
        auto& h=*static_cast<const Header*>(p);
        auto* z=reinterpret_cast<const uint32_t*>(&h+1);
        bool valid=h.model==7701;
        const bool legacy=(h.model==7702||h.model==7703)&&h.spare[1]==0x3159454cU;
        const bool balance=h.model==7704&&h.spare[1]==0x3259454cU;
        if((legacy||balance)&&plates::check(h.spare+1,18)==h.spare[19]){
            valid=true;
            for(int i=2;i<=18;i++)if(h.spare[i]>128000u)valid=false;
        }
        if(h.magic!=0x31455650u||h.revision!=1||h.body!=0||h.radius!=10000000||
           h.sea!=7790||h.layers!=(h.model>=7703?3u:2u)||h.n<256||h.n>4096||h.n%2||
           h.cells!=(h.n+2)*(h.n+2)||!valid||
           !terrain.header||h.spare[0]!=terrain.header->check||
           bytes!=sizeof(Header)+sizeof(uint32_t)*h.layers*h.cells||
           plates::check(z,size_t(h.layers)*h.cells)!=h.check){
            munmap(p,bytes);
            throw std::runtime_error("PERI_BIOSPHERE terrain, schema or data mismatch");
        }
        header=&h;trees=z;herbs=z+h.cells;
        if(h.model>=7703)regime=herbs+h.cells;
        if(balance){
            // Find the baseline growth envelope in the same annual
            // temperature curve that supplies local snow and roots.
            // PVE survival, root wetness, elevation and disturbance
            // then determine the actual edges within this envelope.
            auto limit=[&](double millidegrees){
                const double q=64000.+millidegrees;
                for(int i=0;i<16;++i){
                    double lo=h.spare[2+i],hi=h.spare[3+i];
                    if(lo>=q&&q>hi)return float(std::sqrt((i+(lo-q)/(lo-hi))/16.));
                }
                return h.spare[2]<q?0.f:1.f;
            };
            treeEnd=limit(-5400.);
            treeBegin=std::min(limit(7800.),std::max(0.f,treeEnd-.033f));
            treeSpan=std::max(.0001f,treeEnd-treeBegin);
        }
    }
    Map(const Map&)=delete;
    Map& operator=(const Map&)=delete;
    ~Map(){if(header)munmap(const_cast<Header*>(header),bytes);}
};
// A file descriptor bound before workers start keeps a map change
// on disk from changing part of the imagery in the middle of a frame.
#ifdef PERI_EROSION_BAKE
inline const Map active("");
#else
inline const Map active(std::getenv("PERI_BIOSPHERE"));
#endif
inline bool ready(){return active.header!=nullptr;}
inline bool seasonal(){return ready()&&active.header->model>=7702;}
// Only living communities and their thermal exposure use this projection.
// Crust coordinates, river networks and octahedral table addresses stay fixed.
template<class T> inline T latitude(T x,T y,T z){
    if(!seasonal())return y;
    constexpr auto axis=::ephemeris::polar;
    return x*T(axis.x)+y*T(axis.y)+z*T(axis.z);
}
template<class V> inline auto latitude(const V& n){return latitude(n.x,n.y,n.z);}
}
