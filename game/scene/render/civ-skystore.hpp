// How much of the sky a built place leaves free for the plants in it: worked out once per place, read afterwards without rays. Owner: plants agent. Table: civ-airtable.hpp.
//   PERI_CIV_SKYSTORE=FOLDER          one file per place (ring, ark, halls, towns): sky-BODY-NUMBER.bin, NUMBER from the place's middle. Not set: everything as before.
//   PERI_CIV_SKYSTORE_MAKE=THREADS    make the file of a place when its first planted pixel is drawn. Minutes; never on the live server.
//   PERI_CIV_SKYSTORE_STEP=METRES     when making: distance of the points across, half of it upwards (2)
// A missing file, or one made for other beds, is named once in the log; that place then goes on as before.
#pragma once
#include "civ-ground.hpp"
#include "civ-ring.hpp"
#include "civ-airtable.hpp"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
namespace peri::civ {
class SkyStore {
public:
    static constexpr int rays=64;
    struct Site {int body=0;D3 middle,east,up,north;double half=0;};      // the place: metres of its body, its own axes
    static const char* folder(){static const char* const f=[]{const char* q=std::getenv("PERI_CIV_SKYSTORE");return q&&*q?q:nullptr;}();return f;}
    // blocked(from, ways, fars, count): bit i set = something stands in way i. from and ways in the place's own axes, count <= 16.
    template<class Blocked> static const AirTable* of(int number,const Site& site,const Blocked& blocked){
        if(!folder()||number<0||number>=most)return nullptr;
        static std::atomic<int> state[most];static AirTable* table[most];static std::mutex one[most];      // 0 not looked, 1 there, 2 none; a lock for each place
        const int s=state[number].load(std::memory_order_acquire);if(s)return s==1?table[number]:nullptr;
        std::lock_guard<std::mutex> hold(one[number]);if(const int again=state[number].load(std::memory_order_relaxed))return again==1?table[number]:nullptr;
        auto* t=new AirTable;const bool good=open(*t,site,blocked);if(good)table[number]=t;else delete t;
        state[number].store(good?1:2,std::memory_order_release);return good?table[number]:nullptr;
    }
private:
    static constexpr int most=64;
    struct Bed2 {D3 at,n,u,v;double a,b,bound;};                              // a bed in the place's axes
    static D3 turn(const Site& s,D3 d){return {dot(d,s.east),dot(d,s.up),dot(d,s.north)};}
    static std::vector<Bed2> bedsOf(const Site& s){
        std::vector<Bed2> all;const auto* shift=ring::shift();
        for(const auto& b:growth().beds){
            D3 p=b.middle;if(s.body!=0){if(!shift)break;p=p-D3{shift->v[0],shift->v[1],shift->v[2]};}      // beds of other worlds are kept shifted
            const D3 q=turn(s,p-s.middle);if(dot(q,q)>4*s.half*s.half)continue;
            Bed2 k{q,turn(s,b.w.normal),turn(s,b.w.u),turn(s,b.w.v),0,0,b.bound};
            for(int e=0;e<b.w.count;++e){k.a=std::max(k.a,std::abs(double(b.w.outline[e][0])));k.b=std::max(k.b,std::abs(double(b.w.outline[e][1])));}
            all.push_back(k);
        }
        return all;
    }
    static uint64_t mark(const Site& s,const std::vector<Bed2>& beds){
        uint64_t h=mix64(uint64_t(s.body)^0x736b7932ull);const auto add=[&](double v){h=mix64(h^uint64_t(int64_t(std::llround(v*100))));};
        add(s.middle.x);add(s.middle.y);add(s.middle.z);for(const auto& b:beds){add(b.at.x);add(b.at.y);add(b.at.z);add(b.a);add(b.b);}return h;
    }
    template<class Blocked> static bool open(AirTable& t,const Site& s,const Blocked& blocked){
        const auto beds=bedsOf(s);if(beds.empty())return false;
        uint64_t n=mix64(uint64_t(s.body));for(double v:{s.middle.x,s.middle.y,s.middle.z})n=mix64(n^uint64_t(int64_t(std::llround(v))));
        char name[64];std::snprintf(name,sizeof name,"/sky-%d-%016llx.bin",s.body,(unsigned long long)n);const std::string file=std::string(folder())+name;const uint64_t id=mark(s,beds);
        bool good=t.map(file.c_str(),id);
        if(const char* make=std::getenv("PERI_CIV_SKYSTORE_MAKE");make&&!good){
            const auto begin=std::chrono::steady_clock::now();const char* q=std::getenv("PERI_CIV_SKYSTORE_STEP");const double step=q?std::max(.25,std::atof(q)):2;
            AirTable w(1,8,step,step/2);std::unordered_map<uint64_t,std::vector<uint32_t>> near;constexpr double lot=16;
            const auto key=[](int x,int z){return uint64_t(uint32_t(x))<<32|uint32_t(z);};
            for(size_t i=0;i<beds.size();++i){
                const auto& b=beds[i];const D3 p=b.at+b.n;const double at[3]={p.x,p.y,p.z};w.want(at,b.bound+1.5,2);      // from 1 m under the soil to 3 m above it, and what hangs over the kerb
                for(int z=int(std::floor((b.at.z-b.bound)/lot));z<=int(std::floor((b.at.z+b.bound)/lot));++z)for(int x=int(std::floor((b.at.x-b.bound)/lot));x<=int(std::floor((b.at.x+b.bound)/lot));++x)near[key(x,z)].push_back(uint32_t(i));
            }
            const auto deep=[&](const double q[3]){                                // in the soil of a bed: such a point never counts
                const auto l=near.find(key(int(std::floor(q[0]/lot)),int(std::floor(q[2]/lot))));if(l==near.end())return false;
                for(uint32_t i:l->second){const auto& b=beds[i];const D3 d=D3{q[0],q[1],q[2]}-b.at;const double h=dot(d,b.n);if(h<-.01&&h>-1.2&&std::abs(dot(d,b.u))<=b.a&&std::abs(dot(d,b.v))<=b.b)return true;}return false;
            };
            static const auto ways=[]{std::vector<D3> a;for(int k=0;k<rays;++k){const float v=(k+.5f)/rays,turn=2.3999632f*k,flat=std::sqrt(v);a.push_back({flat*std::cos(turn),std::sqrt(1.f-v),flat*std::sin(turn)});}return a;}();      // the same 64 as by rays
            w.fill(std::max(1,std::atoi(make)),[&](const double p[3],const double d[3],double far)->AirTable::Reach{
                if(deep(p))return {0,true};
                D3 way[16];float fars[16];for(auto& a:way)a={d[0],d[1],d[2]};double low=.004,high=far;      // three times a finer sixteenth: to a quarter of a percent
                for(int turn=0;turn<3;++turn){
                    const double part=std::pow(high/low,1./16);for(int k=0;k<16;++k)fars[k]=float(low*std::pow(part,k+1));
                    const unsigned hit=blocked(p,way,fars,16);int first=0;while(first<16&&!(hit>>first&1))++first;
                    if(first==16){if(!turn)return {far+1,false};first=15;}
                    const double from=low*std::pow(part,first);high=low*std::pow(part,first+1);low=from;
                }
                return {low,false};
            },[&](const double p[3],float* out){
                int free=0;for(int k=0;k<rays;k+=16){float fars[16];std::fill_n(fars,16,80.f);const unsigned hit=blocked(p,&ways[size_t(k)],fars,16);free+=16-__builtin_popcount(hit&0xffffu);}
                out[0]=float(free)/rays;
            });
            const bool kept=w.save(file.c_str(),id);
            std::fprintf(stderr,"PERI_CIV sky store: %zu beds, %zu blocks, %.1f MB, step %.2f m, made in %.0f s, %s\n",beds.size(),w.blocks(),w.bytes()/1e6,step,std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count(),kept?"written":"NOT WRITTEN");
            good=kept&&t.map(file.c_str(),id);
        }
        std::fprintf(stderr,"PERI_CIV sky store: %s %s, %zu beds\n",file.c_str(),good?"mapped":"missing or made for other beds, this place goes on as before",beds.size());return good;
    }
};
}
