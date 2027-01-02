#pragma once
#include "parts.hpp"
#include <atomic>
#include <array>
#include <unordered_map>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include "core.h"
#include "civ-dusk.hpp"
#include "simd.hpp"
#include "habitat-lamp.hpp"
#include "civ-lampcells.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <chrono>
#include <exception>
#include <new>
#include <sys/mman.h>
#include <thread>
#include <vector>
// Light of the new cities' lamps on any surface: walls, ground, rock, leaves (both sides), water. It plugs into the engine's own
// metropolis::LampScope, so everything that calls lampLight() receives it. No chance anywhere, so no grain.
// Units as lampLight: diffuse white = 1, power = light on white facing the lamp at 1 m. No pi, no 1.59.
namespace peri::civ {
// The lamps of a city that burn at one time, and which of them count where. Fill "lamp", call lists() once, then share it as shared_ptr<const LampTown> between all pictures and threads: nothing in it changes afterwards.
struct LampTown {
    struct Lamp {Vec at,aim{0,-1,0},power;float size=.15f,edge=-1.f,full=-.99f,reach=60.f;int start=-1,side=0;float rank=1;}; // aim: axis of the beam; edge, full: cosines where it begins and is whole. edge -1: all round
    // Geometry comes from the caller. blocked: 1 where something stands within "far" metres along the unit ray, for lanes with live > 0. nearest: distance to the first surface, at most far.
    using Ray=F(*)(const void* scene,V from,V direction,F far,F live);
    static constexpr float cell=16;static constexpr int most=24;
    struct List {uint32_t at=0;int count=0;const Lamp* own=nullptr;int mark=0;int from=-1;const LampTown* of=nullptr;const int* some=nullptr;const int* ordered=nullptr;};                                  // its lamps: id[at] to id[at+count-1], strongest first
    std::shared_ptr<LampCells<Lamp>> store;                                    // PERI_CIV_LAMPCELLS: then no lists() at all
    std::vector<Lamp> lamp;std::vector<List> list;std::vector<int> id;std::vector<int> table;std::vector<int64_t> key;std::vector<uint32_t> middle,span; // middle: 1/512 m, bit 15 "the depth jumps here"; span: nearest | farthest << 16
    // PERI_CIV_LAMPSLIM=1: the same lists in half the room. A cell: where its numbers begin in `near`, how many (low 5 bits), bit 5: 4 bytes each instead of 2 beyond the cell's smallest number, which stands first.
    static bool slim(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
    struct Short {uint32_t at,kind;};std::vector<Short> brief;std::vector<uint16_t> near;
    static uint32_t word(const uint16_t* p){return uint32_t(p[0])|uint32_t(p[1])<<16;}
    int idOf(const List& q,int e)const{return q.ordered?q.ordered[e]:q.from<-1?int(word(&near[q.at+2*size_t(e)])):q.from>=0?q.from+near[q.at+size_t(e)]:id[q.at+size_t(e)];}      // from: -1 as before, -2 numbers of 4 bytes, else the smallest number
    List listAt(int n)const{if(brief.empty())return list[n];const Short& b=brief[n];List q;q.count=int(b.kind&65535);const bool wide=b.kind&65536;q.from=wide?-2:int(word(&near[b.at]));q.at=wide?b.at:b.at+2;return q;}
    void shorten(){
        size_t units=0;std::vector<char> wide(list.size());for(size_t n=0;n<list.size();++n){const List& q=list[n];if(!q.count){wide[n]=1;continue;}const auto r=std::minmax_element(id.begin()+q.at,id.begin()+q.at+q.count);wide[n]=*r.second-*r.first>65535||q.count<=2;units+=wide[n]?2*size_t(q.count):2+size_t(q.count);}
        brief.reserve(list.size());near.reserve(units);
        for(size_t n=0;n<list.size();++n){const List& q=list[n];brief.push_back({uint32_t(near.size()),uint32_t(q.count)|(wide[n]?65536u:0u)});const auto put=[&](uint32_t v){near.push_back(uint16_t(v));near.push_back(uint16_t(v>>16));};
            if(wide[n]){for(int e=0;e<q.count;++e)put(uint32_t(id[q.at+e]));}else{const int least=*std::min_element(id.begin()+q.at,id.begin()+q.at+q.count);put(uint32_t(least));for(int e=0;e<q.count;++e)near.push_back(uint16_t(id[q.at+e]-least));}}
        std::vector<List>().swap(list);std::vector<int>().swap(id);
        size_t m=1024;while(m*3<brief.size()*4+16)m*=2;if(m<table.size()){std::vector<int> t(m,-1);std::vector<int64_t> q(m,-1);t.swap(table);q.swap(key);for(size_t i=0;i<q.size();i++)if(q[i]!=-1){const size_t s=slot(q[i]);key[s]=q[i];table[s]=t[i];}}
    }
    // The address is three 21-bit coordinates. The upper coordinate
    // starts at bit 42 and must contribute even to small hash tables.
    // Keep slot assignment separate from lamp priority and packed IDs.
    static size_t bucket(int64_t k,size_t m){
        uint64_t word=uint64_t(k)*0x9e3779b97f4a7c15ull;
        return size_t(word^(word>>32))&m;
    }
    static int64_t keyOf(int i,int j,int k){return (int64_t(i+(1<<20))<<42)|(int64_t(j+(1<<20))<<21)|int64_t(k+(1<<20));}
    size_t slot(int64_t k)const{const size_t m=table.size()-1;size_t i=LampTown::bucket(k,m);while(key[i]!=-1&&key[i]!=k)i=(i+1)&m;return i;}
    static Vec direction(int i,int j,int R){float a=(i+.5f)/R*2-1,b=(j+.5f)/R*2-1,h=1-std::fabs(a)-std::fabs(b);if(h<0){const float q=(1-std::fabs(b))*(a<0?-1.f:1.f);b=(1-std::fabs(a))*(b<0?-1.f:1.f);a=q;}const float k=1/std::sqrt(a*a+b*b+h*h);return {a*k,-h*k,b*k};}   // seam above the lamp
    // The strongest lamps of every cell any lamp reaches. Weakest dropped ones belong into the averaged light.
    struct Best {int count=0,id[most];float w[most];std::vector<std::pair<float,int>> more;      // strongest first; more: those behind the first 24, only where lamps go out in the night
        float weight(int e)const{return e<most?w[e]:more[size_t(e-most)].first;}int lampOf(int e)const{return e<most?id[e]:more[size_t(e-most)].second;}
        void set(int e,float v,int n){if(e<most){w[e]=v;id[e]=n;}else more[size_t(e-most)]={v,n};}
        void push(float v,int n){if(count>=most)more.push_back({v,n});++count;set(count-1,v,n);}
        void pop(){if(count>most)more.pop_back();--count;}
        template<class Ids>void give(Ids& out)const{out.insert(out.end(),id,id+std::min(count,most));for(const auto& e:more)out.push_back(e.second);}
        // A lamp gives way only to 24 stronger ones that burn at least as long. Lamps that all burn until morning: the 24 strongest, as ever.
        template<class Until>void take(float v,int n,const Until& until){
            int at=count;while(at>0&&weight(at-1)<v)--at;
            if(at>=most){const double mine=until(n);int longer=0;for(int e=0;e<at;++e)longer+=until(lampOf(e))>=mine;if(longer>=most)return;}
            push(v,n);for(int e=count-1;e>at;--e)set(e,weight(e-1),lampOf(e-1));set(at,v,n);
            for(int e=std::max(at+1,int(most));e<count;){const double his=until(lampOf(e));int ahead=0;for(int b=0;b<e;++b)ahead+=until(lampOf(b))>=his;if(ahead<most){++e;continue;}for(int b=e;b+1<count;++b)set(b,weight(b+1),lampOf(b+1));pop();}
        }};
    struct Sorting {std::vector<Best> best;std::vector<int> table;std::vector<int64_t> key;size_t pairs=0;int upto=0;};      // the lists while they are being made: lamps 0 to upto-1 are in
    // PERI_CIV_LAMPMOVE=1: `base` holds the lamps that stay, sorted once; here are only the lamps behind them and the cells they reach. Numbers go through both: first those of base, then these.
    static bool moves(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
    std::shared_ptr<const LampTown> base;
    size_t count()const{return (base?base->lamp.size():0)+lamp.size();}
    const Lamp& lampAt(int n)const{if(!base)return lamp[size_t(n)];const size_t f=base->lamp.size();return size_t(n)<f?base->lamp[size_t(n)]:lamp[size_t(n)-f];}
    const LampTown& with(int64_t name)const{return base&&key[slot(name)]==-1?*base:*this;}      // the one of the two that has this cell's list

    // A few long throws on a moving hull can fill millions of empty cells.
    // Each lamp set owns its cache. A miss always gives the full, ordered cell.
    // A compact posting list per neighbourhood, ordered by the physical
    // lamp index. Build exact 16 m cell lists only where a surface asks.
    // The source is immutable. Overlays and in-flight views retain their
    // own shared base, and two readers never wait for each other.
    struct Neighbourhoods {
        static constexpr int side=8, volume=side*side*side;
        static int block(int i){return (i-int(unsigned(i)&unsigned(side-1)))/side;}
        using Members=std::vector<int>;
        template<class T> static const T* publish(std::atomic<const T*>& slot,std::unique_ptr<T> value){
            const T* seen=nullptr;
            if(slot.compare_exchange_strong(seen,value.get(),std::memory_order_acq_rel,std::memory_order_acquire))
                return value.release();
            return seen;
        }
        struct Page {
            mutable std::atomic<const Members*> list[volume];
            Page(){for(auto& x:list)x.store(nullptr,std::memory_order_relaxed);}
            ~Page(){for(auto& x:list)delete x.load(std::memory_order_relaxed);}
        };
        struct Block {
            Members lamps;
            mutable std::atomic<const Page*> page{nullptr};
            ~Block(){delete page.load(std::memory_order_relaxed);}
        };
        std::unordered_map<int64_t,Block> by;
        std::vector<double> till;
        template<class Stop>
        bool index(const LampTown& town,const Stop& stop){
            till.reserve(town.lamp.size());
            for(int n=0;n<int(town.lamp.size());++n){
                if(!(n&1023)&&stop())return false;
                const auto& l=town.lamp[size_t(n)];
                till.push_back(civcity::dusk::until(l.rank));
                const int r=int(std::ceil(l.reach/cell));
                const int x=int(std::floor(l.at.x/cell)), y=int(std::floor(l.at.y/cell)), z=int(std::floor(l.at.z/cell));
                for(int k=block(z-r);k<=block(z+r);++k)
                    for(int j=block(y-r);j<=block(y+r);++j)
                        for(int i=block(x-r);i<=block(x+r);++i)
                            by[keyOf(i,j,k)].lamps.push_back(n);
            }
            return true;
        }
        const Members& at(const LampTown& town,int i,int j,int k)const{
            static const Members empty;
            const int a=block(i),b=block(j),c=block(k);
            const auto it=by.find(keyOf(a,b,c));
            if(it==by.end())return empty;
            const Block& q=it->second;
            auto p=q.page.load(std::memory_order_acquire);
            if(!p)p=publish(q.page,std::make_unique<Page>());
            auto& here=p->list[(i-a*side)+side*((j-b*side)+side*(k-c*side))];
            if(const auto ready=here.load(std::memory_order_acquire))return *ready;
            Best best;
            const auto off=[](int e,float v){const float a=e*cell;return std::max(0.f,std::max(a-v,v-a-cell));};
            for(int n:q.lamps){
                const Lamp& l=town.lamp[size_t(n)];
                const float dx=off(i,l.at.x),dy=off(j,l.at.y),dz=off(k,l.at.z);
                const float rr=dx*dx+dy*dy+dz*dz;
                if(!(rr<l.reach*l.reach))continue;
                const float w=std::max({l.power.x,l.power.y,l.power.z})/(rr+16);
                best.take(w,n,[&](int e){return till[size_t(e)];});
            }
            auto values=std::make_unique<Members>();
            values->reserve(size_t(best.count));
            best.give(*values);
            return *publish(here,std::move(values));
        }
    };
    std::shared_ptr<const Neighbourhoods> regions;
    template<class Stop>
    bool localLists(const Stop& stop){
        if(base||lamp.size()<=256)return false;
        // Eager lists are cheaper for small sets that cover few cells.
        double work=0;
        for(const auto& l:lamp){
            const double n=2.*std::ceil(l.reach/cell)+1.;
            work+=n*n*n;
            if(work>=500000.)break;
        }
        if(work<500000.)return false;
        auto map=std::make_shared<Neighbourhoods>();
        if(!map->index(*this,stop))return false;
        regions=std::move(map);
        return true;
    }

    struct CellLights {
        std::atomic<int64_t> tag{-1};
        std::atomic<bool> ready{false};
        uint8_t count, ids[most];
    };
    struct Demand {
        static constexpr int bits=14;
        int lo[3],hi[3];
        CellLights slot[1<<bits];
        Demand() {}  // initialize the atomic state, leave the lists untouched
    };
    std::shared_ptr<Demand> demand;
    bool visibleCells(){
        if(base||lamp.empty())return false;
        if(lamp.size()>256)return localLists([]{return false;});
        // Different switch-off times can require more than 'most' entries.
        const double end=civcity::dusk::until(lamp.front().rank);
        int lo[3],hi[3];
        double cost=0;
        for(size_t n=0;n<lamp.size();++n){
            const Lamp& l=lamp[n];
            if(l.start>=0 || civcity::dusk::until(l.rank)!=end)return false;
            const int r=int(std::ceil(l.reach/cell));
            const double width=2.*r+1;
            cost+=width*width*width;
            const float p[3]={l.at.x,l.at.y,l.at.z};
            for(int a=0;a<3;++a){
                const int c=int(std::floor(p[a]/cell));
                lo[a]=n?std::min(lo[a],c-r):c-r;
                hi[a]=n?std::max(hi[a],c+r):c+r;
            }
        }
        if(cost<500000.)return false;
        auto d=std::make_shared<Demand>();
        for(int a=0;a<3;++a){d->lo[a]=lo[a];d->hi[a]=hi[a];}
        demand=std::move(d);
        return true;
    }
    // Same distances, weights and tie order as add(). All lamps last equally
    // long, so an entry below the first 'most' can never enter the result.
    int chooseCell(int i,int j,int k,uint8_t* ids)const{
        float weight[most];
        int count=0;
        const auto off=[](int e,float p){
            const float a=e*cell;
            return std::max(0.f,std::max(a-p,p-a-cell));
        };
        for(size_t n=0;n<lamp.size();++n){
            const Lamp& l=lamp[n];
            const float dx=off(i,l.at.x),dy=off(j,l.at.y),dz=off(k,l.at.z);
            const float rr=dx*dx+dy*dy+dz*dz;
            if(!(rr<l.reach*l.reach))continue;
            const float w=std::max({l.power.x,l.power.y,l.power.z})/(rr+16);
            int at=count;
            while(at>0 && weight[at-1]<w)--at;
            if(at==most)continue;
            if(count<most)++count;
            for(int e=count-1;e>at;--e){ids[e]=ids[e-1];weight[e]=weight[e-1];}
            weight[at]=w;
            ids[at]=uint8_t(n);
        }
        return count;
    }
    const uint8_t* few(int i,int j,int k,uint8_t* spare,int& n)const{
        const Demand& d=*demand;
        if(i<d.lo[0]||i>d.hi[0]||j<d.lo[1]||j>d.hi[1]||k<d.lo[2]||k>d.hi[2]){
            n=0;return spare;
        }
        const int64_t name=keyOf(i,j,k);
        constexpr unsigned mask=(1u<<Demand::bits)-1;
        unsigned s=unsigned((uint64_t(name)*0x9e3779b97f4a7c15ull)>>(64-Demand::bits));
        for(int t=0;t<8 && name!=-1;++t,s=(s+1)&mask){
            CellLights& q=demand->slot[s];
            int64_t seen=q.tag.load(std::memory_order_relaxed);
            if(seen==-1 && q.tag.compare_exchange_strong(seen,name,std::memory_order_relaxed)){
                n=chooseCell(i,j,k,q.ids);
                q.count=uint8_t(n);
                q.ready.store(true,std::memory_order_release);
                return q.ids;
            }
            if(seen==name){
                if(q.ready.load(std::memory_order_acquire)){n=q.count;return q.ids;}
                break;
            }
        }
        // No waiting for a simultaneous first visit, no eviction under readers.
        n=chooseCell(i,j,k,spare);
        return spare;
    }
    void over(std::shared_ptr<const LampTown> fixed){
        const auto t0=std::chrono::steady_clock::now();base=std::move(fixed);const LampTown& f=*base;const int first=int(f.lamp.size());table.assign(1024,-1);key.assign(1024,-1);std::vector<Best> best;
        const auto grow=[&]{std::vector<int> t(table.size()*2,-1);std::vector<int64_t> q(key.size()*2,-1);t.swap(table);q.swap(key);for(size_t i=0;i<q.size();i++)if(q[i]!=-1){const size_t s=slot(q[i]);key[s]=q[i];table[s]=t[i];}};
        // Weight and order as in add().
        const auto weigh=[](const Lamp& l,int i,int j,int k,float& rr){const float p=std::max({l.power.x,l.power.y,l.power.z});const auto off=[&](int e,float v){const float a=(e)*cell;return std::max(0.f,std::max(a-v,v-a-cell));};const float dx=off(i,l.at.x),dy=off(j,l.at.y),dz=off(k,l.at.z);rr=dx*dx+dy*dy+dz*dz;return p/(rr+16);};
        for(int n=0;n<int(lamp.size());n++){const Lamp& l=lamp[size_t(n)];const int r=int(std::ceil(l.reach/cell));const int c[3]={int(std::floor(l.at.x/cell)),int(std::floor(l.at.y/cell)),int(std::floor(l.at.z/cell))};
            for(int k=c[2]-r;k<=c[2]+r;k++)for(int j=c[1]-r;j<=c[1]+r;j++)for(int i=c[0]-r;i<=c[0]+r;i++){float rr;const float w=weigh(l,i,j,k,rr);if(!(rr<l.reach*l.reach))continue;
                const int64_t name=keyOf(i,j,k);size_t s=slot(name);
                if(key[s]==-1){if(best.size()*2+4>table.size()){grow();s=slot(name);}key[s]=name;table[s]=int(best.size());Best q;
                    if(f.regions){
                        for(int n_:f.regions->at(f,i,j,k)){
                            float rr_;q.push(weigh(f.lamp[size_t(n_)],i,j,k,rr_),n_);
                        }
                    }else if(f.demand){
                        uint8_t spare[most];int size=0;
                        const auto ids=f.few(i,j,k,spare,size);
                        for(int e=0;e<size;++e){float rr_;q.push(weigh(f.lamp[ids[e]],i,j,k,rr_),ids[e]);}
                    }else if(const size_t o=f.slot(name);f.key[o]!=-1){const List l_=f.listAt(f.table[o]);for(int e=0;e<l_.count;++e){float no;const int n_=f.idOf(l_,e);q.push(weigh(f.lamp[size_t(n_)],i,j,k,no),n_);}}best.push_back(q);}
                best[size_t(table[s])].take(w,first+n,[&](int e_){return civcity::dusk::until(lampAt(e_).rank);});}}
        list.clear();list.reserve(best.size());id.clear();for(const Best& b:best){list.push_back({uint32_t(id.size()),b.count});b.give(id);}
        if(slim())shorten();
        if(std::getenv("PERI_CIV_LAMPLIST"))std::fprintf(stderr,"LAMPS: %zu moving over %d fixed, %zu cells of their own, %.1f MB, in %.4f s\n",lamp.size(),first,best.size(),(lamp.capacity()*sizeof(Lamp)+table.size()*12+brief.size()*sizeof(Short)+near.size()*2)/1e6,std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count());
    }
    void lists(){const auto t0=std::chrono::steady_clock::now();listsDo();if(const char* e=std::getenv("PERI_CIV_LAMPTELL");!e||*e!='1')return;
        const double s=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();uint64_t sum=1469598103934665603ull;const auto eat=[&](const auto& v){const auto* b=reinterpret_cast<const unsigned char*>(v.data());const size_t n=v.size()*sizeof(v[0]);for(size_t i=0;i<n;++i)sum=(sum^b[i])*1099511628211ull;sum=(sum^v.size())*1099511628211ull;};
        for(const auto& l:list){const std::vector<uint32_t> two{l.at,uint32_t(l.count)};eat(two);}eat(id);eat(table);eat(key);if(slim()){eat(brief);eat(near);}std::fprintf(stderr,"LAMPLISTS %zu lamps %zu cells %zu ids by %d in %.3f s, checksum %016llx\n",lamp.size(),slim()?brief.size():list.size(),slim()?near.size():id.size(),crew(),s,static_cast<unsigned long long>(sum));}
    // When each of the first `end` lamps goes out, worked out once: take() asks for it up to 24 times for every lamp in every cell.
    std::vector<double> ends(int end)const{std::vector<double> t;t.reserve(size_t(end));for(int n=0;n<end;++n)t.push_back(civcity::dusk::until(lamp[size_t(n)].rank));return t;}
    void listsDo(){if(visibleCells())return;if(crew()>1&&lamp.size()>=256){listsWide(crew());return;}Sorting s;add(s,int(lamp.size()));finish(s);}
    // Lamps come in rising order, so a copy of a sorting of the first lamps goes on exactly where it stopped: the same lists as from the beginning.
    void add(Sorting& on,int end){
        // Only the best "most" of a cell are kept while going through the lamps. They come in rising order, so among equals the earlier lamp stays in front.
        table.swap(on.table);key.swap(on.key);std::vector<Best>& best=on.best;size_t& pairs=on.pairs;if(table.empty()){table.assign(1024,-1);key.assign(1024,-1);}
        const auto grow=[&]{std::vector<int> t(table.size()*2,-1);std::vector<int64_t> q(key.size()*2,-1);t.swap(table);q.swap(key);for(size_t i=0;i<q.size();i++)if(q[i]!=-1){const size_t s=slot(q[i]);key[s]=q[i];table[s]=t[i];}};
        const std::vector<double> till=ends(end);for(int n=on.upto;n<end;n++){const Lamp& l=lamp[n];const int r=int(std::ceil(l.reach/cell));const int c[3]={int(std::floor(l.at.x/cell)),int(std::floor(l.at.y/cell)),int(std::floor(l.at.z/cell))};const float p=std::max({l.power.x,l.power.y,l.power.z});
            for(int k=-r;k<=r;k++)for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++){const auto off=[&](int e,float v){const float a=(e)*cell;return std::max(0.f,std::max(a-v,v-a-cell));};const float dx=off(c[0]+i,l.at.x),dy=off(c[1]+j,l.at.y),dz=off(c[2]+k,l.at.z),rr=dx*dx+dy*dy+dz*dz;if(!(rr<l.reach*l.reach))continue;
                const int64_t name=keyOf(c[0]+i,c[1]+j,c[2]+k);const float w=p/(rr+16);size_t s=slot(name);pairs++;
                if(key[s]==-1){if(best.size()*2+4>table.size()){grow();s=slot(name);}key[s]=name;table[s]=int(best.size());best.push_back({});}
                best[size_t(table[s])].take(w,n,[&](int e_){return till[size_t(e_)];});}}
        on.upto=std::max(on.upto,end);table.swap(on.table);key.swap(on.key);
    }
    void finish(Sorting& on){
        table=std::move(on.table);key=std::move(on.key);const std::vector<Best>& best=on.best;const size_t pairs=on.pairs;
        size_t used=0;for(const Best& b:best)used+=b.count;list.clear();list.reserve(best.size());id.clear();id.reserve(used);
        for(const Best& b:best){list.push_back({uint32_t(id.size()),b.count});b.give(id);}
        if(slim())shorten();
        if(std::getenv("PERI_CIV_LAMPLIST")){size_t far=0;for(const Lamp& l:lamp)far+=l.reach>=60;std::fprintf(stderr,"LAMPS: %zu, %zu of them reach 60 m or more; %zu pairs of lamp and cell; %zu cells, %zu places used of %zu; kept %.1f MB, while building %.1f MB more\n",lamp.size(),far,pairs,best.size(),used,best.size()*most,(lamp.capacity()*sizeof(Lamp)+list.size()*sizeof(List)+id.size()*4+table.size()*12+brief.size()*sizeof(Short)+near.size()*2)/1e6,best.capacity()*sizeof(Best)/1e6);}
    }
    // PERI_CIV_LAMPCREW=N: lists() by N threads. Each has its own layers of cells and goes through all lamps in rising order, so a cell gets what it got from one thread. `first` says when a
    // cell was met first, counted as one thread would; cells are put together in that order, and the table is filled in that order: every byte as before, whatever thread ends first.
    // Large blocks of the crew come from the system and go back to it at once; freed blocks of a helper thread would stay with that thread's store until the next malloc_trim.
    template<class T>struct Paged {using value_type=T;Paged()=default;template<class U>Paged(const Paged<U>&){}static constexpr size_t big=1<<18;
        T* allocate(size_t n){const size_t b=n*sizeof(T);if(b<big)return static_cast<T*>(::operator new(b));void* p=mmap(nullptr,b,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);if(p==MAP_FAILED)throw std::bad_alloc();return static_cast<T*>(p);}
        void deallocate(T* p,size_t n){const size_t b=n*sizeof(T);if(b<big)::operator delete(p);else munmap(p,b);}
        template<class U>bool operator==(const Paged<U>&)const{return true;}template<class U>bool operator!=(const Paged<U>&)const{return false;}};
    template<class T>using Pages=std::vector<T,Paged<T>>;
    static int crew(){static const int n=[]{const char* q=std::getenv("PERI_CIV_LAMPCREW");const int v=q?std::atoi(q):1;return v<1?1:v>16?16:v;}();return n;}
    void listsWide(const int many){
        struct Part {Pages<Best> best;Pages<uint64_t> first;Pages<int64_t> name,key;Pages<int> table,ids;Pages<uint16_t> count;size_t pairs=0,spare=0;std::exception_ptr bad;
            size_t slot(int64_t k)const{const size_t m=table.size()-1;size_t i=LampTown::bucket(k,m);while(key[i]!=-1&&key[i]!=k)i=(i+1)&m;return i;}
            void grow(){Pages<int> t(table.size()*2,-1);Pages<int64_t> q(key.size()*2,-1);t.swap(table);q.swap(key);for(size_t i=0;i<q.size();i++)if(q[i]!=-1){const size_t s=slot(q[i]);key[s]=q[i];table[s]=t[i];}}};
        std::vector<Part> part(static_cast<size_t>(many));const int room=most;const std::vector<double> till=ends(int(lamp.size()));
        const auto work=[&](int me){Part& m=part[size_t(me)];try{m.table.assign(1024,-1);m.key.assign(1024,-1);
            for(int n=0;n<int(lamp.size());n++){const Lamp& l=lamp[n];const int r=int(std::ceil(l.reach/cell));const int c[3]={int(std::floor(l.at.x/cell)),int(std::floor(l.at.y/cell)),int(std::floor(l.at.z/cell))};const float p=std::max({l.power.x,l.power.y,l.power.z});const uint64_t side=uint64_t(2*int64_t(r)+1);
                for(int k=-r;k<=r;k++){if(((c[2]+k)%many+many)%many!=me)continue;for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++){const auto off=[&](int e,float v){const float a=(e)*cell;return std::max(0.f,std::max(a-v,v-a-cell));};const float dx=off(c[0]+i,l.at.x),dy=off(c[1]+j,l.at.y),dz=off(c[2]+k,l.at.z),rr=dx*dx+dy*dy+dz*dz;if(!(rr<l.reach*l.reach))continue;
                    const int64_t name=keyOf(c[0]+i,c[1]+j,c[2]+k);const float w=p/(rr+16);size_t s=m.slot(name);m.pairs++;
                    if(m.key[s]==-1){if(m.best.size()*2+4>m.table.size()){m.grow();s=m.slot(name);}m.key[s]=name;m.table[s]=int(m.best.size());m.best.push_back({});m.name.push_back(name);m.first.push_back((uint64_t(n)<<36)|((uint64_t(k+r)*side+uint64_t(j+r))*side+uint64_t(i+r)));}
                    m.best[size_t(m.table[s])].take(w,n,[&](int e_){return till[size_t(e_)];});}}}
            Pages<int>().swap(m.table);Pages<int64_t>().swap(m.key);size_t all=0;for(const Best& b:m.best)all+=size_t(b.count);m.ids.reserve(all);m.count.reserve(m.best.size());for(const Best& b:m.best){b.give(m.ids);m.count.push_back(uint16_t(b.count));}m.spare=m.best.capacity()*sizeof(Best);Pages<Best>().swap(m.best);}catch(...){m.bad=std::current_exception();}};
        {std::vector<std::thread> team;struct Join {std::vector<std::thread>& t;~Join(){for(auto& q:t)if(q.joinable())q.join();}} join{team};team.reserve(size_t(many));for(int k=1;k<many;++k)team.emplace_back(work,k);work(0);}
        for(const Part& m:part)if(m.bad)std::rethrow_exception(m.bad);
        size_t cells_=0,used=0,pairs=0,spare=0;for(const Part& m:part){cells_+=m.count.size();pairs+=m.pairs;spare+=m.spare;used+=m.ids.size();}
        table.assign(1024,-1);key.assign(1024,-1);list.clear();list.reserve(cells_);id.clear();id.reserve(used);
        const auto grow=[&]{std::vector<int> t(table.size()*2,-1);std::vector<int64_t> q(key.size()*2,-1);t.swap(table);q.swap(key);for(size_t i=0;i<q.size();i++)if(q[i]!=-1){const size_t s=slot(q[i]);key[s]=q[i];table[s]=t[i];}};
        std::vector<size_t> next(part.size(),0),from_(part.size(),0);
        for(size_t done=0;done<cells_;++done){int from=-1;for(int k=0;k<many;++k)if(next[size_t(k)]<part[size_t(k)].first.size()&&(from<0||part[size_t(k)].first[next[size_t(k)]]<part[size_t(from)].first[next[size_t(from)]]))from=k;
            const Part& m=part[size_t(from)];const size_t at=next[size_t(from)]++;const int64_t name=m.name[at];if(done*2+4>table.size())grow();const size_t s=slot(name);key[s]=name;table[s]=int(done);
            const int have=m.count[at];const int* b=m.ids.data()+from_[size_t(from)];from_[size_t(from)]+=size_t(have);list.push_back({uint32_t(id.size()),have});id.insert(id.end(),b,b+have);}
        std::vector<Part>().swap(part);
        if(slim())shorten();
        if(std::getenv("PERI_CIV_LAMPLIST"))std::fprintf(stderr,"LAMPS: %zu by %d threads; %zu pairs of lamp and cell; %zu cells, %zu places used; while building %.1f MB more\n",lamp.size(),many,pairs,cells_,used,spare/1e6);
    }
    // Depth picture of one lamp, R x R directions. Call ahead of the flight; about 6 bytes per direction.
    void picture(int n,int R,const void* scene,Ray nearest){
        Lamp& l=lamp[n];l.start=int(middle.size());l.side=R;middle.resize(l.start+R*R);span.resize(l.start+R*R);constexpr int lanes=int(sizeof(F)/4);std::vector<int> depth(R*R);
        for(int j=0;j<R*R;j+=lanes){V d(0);for(int i=0;i<lanes;i++){const int at=std::min(j+i,R*R-1);const Vec q=direction(at%R,at/R,R);d.x.v[i]=q.x;d.y.v[i]=q.y;d.z.v[i]=q.z;}const F t=nearest(scene,V(l.at),d,F(63.9f),F(1));for(int i=0;i<lanes&&j+i<R*R;i++)depth[j+i]=std::clamp(int(t.v[i]*512),1,32767);}
        const auto in=[&](int i,int j){return 1.f/depth[j*R+i];};
        for(int j=0;j<R;j++)for(int i=0;i<R;i++){const float c=in(i,j);bool edge=i==0||j==0||i+1==R||j+1==R;int low=edge?0:32767,high=edge?32767:0;
            if(!edge){edge=std::fabs(in(i-1,j)+in(i+1,j)-2*c)>.22f*c||std::fabs(in(i,j-1)+in(i,j+1)-2*c)>.22f*c;for(int b=-1;b<2;b++)for(int a=-1;a<2;a++){const int v=depth[(j+b)*R+i+a];low=std::min(low,v);high=std::max(high,v);}}
            middle[l.start+j*R+i]=uint32_t(depth[j*R+i])|(edge?32768u:0u);span[l.start+j*R+i]=uint32_t(low)|uint32_t(high)<<16;}
    }
};
// One picture's view of them.
inline float lampStart(){static const float m=[]{const char* q=std::getenv("PERI_CIV_LAMPSTART");const double v=q?std::atof(q):0;return v>0?float(v):1.e9f;}();return m;}
}
#include "civ-lamptable.hpp"
namespace peri::civ {
struct LampLight {
    // PERI_CIV_FRONT_ALL=1: whoever drops the light of the far side says so around the common call. Above 0: these rays use the front only; 0: ray not used.
    struct Front {static inline thread_local const F* now=nullptr;const F* before;explicit Front(const F& which):before(now){static const bool on=[]{const char* q="1";return q&&*q=='1';}();if(on)now=&which;}~Front(){now=before;}Front(const Front&)=delete;Front& operator=(const Front&)=delete;};
    using Lamp=LampTown::Lamp;using List=LampTown::List;using Ray=LampTown::Ray;static constexpr float cell=LampTown::cell;static constexpr int most=LampTown::most;
    std::shared_ptr<const LampTown> town;std::shared_ptr<LampCells<Lamp>::Picture> cells;
    const Lamp& lampOf(const List& q,int e)const{if(q.some)e=q.some[e];return q.own?q.own[e]:town->lampAt(q.of->idOf(q,e));}
    int markOf(const List& q,int e)const{if(q.some)e=q.some[e];return q.own?q.mark+e:q.of->idOf(q,e);}
    using Rest=V(*)(const void* owner,V point,V normal);                        // averaged light of everything beyond "reach"
    const void* scene=nullptr;Ray blocked=nullptr;const void* rest=nullptr;Rest average=nullptr;
    Vec eye{0,0,0},x{1,0,0},y{0,1,0},z{0,0,1};                                 // the camera in the lamps' metres; the lamps' axes in the engine's
    civcity::dusk::Now now;float zoom=1;                                                              // tan(half height of view)/.55, as civworks::effective
    int weakOwn=-1;float leakOwn=-1,fullOwn=-1;                                // PERI_CIV_LAMPWEAK, LAMPLEAK, LAMPFULL (thousandths) of this place; below 0: not told
    float fade=[]{const char* q=std::getenv("PERI_CIV_LAMPFADE");return q?float(std::atof(q)):.75f;}();      // PERI_CIV_LAMPFADE, of this place if it has its own. A lamp's shadow comes in from "share" (8 %) to 1+fade times as much (14 %): no line where the rays begin
    float softOwn=-1;int edgeOwn=-1;                                           // PERI_CIV_LAMPSOFT and PERI_CIV_LAMPEDGE of this place; below 0: not told
    static inline thread_local int asked=-1;                                    // number of the lamp the next rays go to; only a hint for what to ask first
    float share=[]{const char* q=std::getenv("PERI_CIV_LAMPSHARE");return q?float(std::atof(q)):.08f;}();                                                          // a lamp worth less of the point's light than this gets no ray of its own
    static F like(F size,F sign){return sel(sign<0.f,-absF(size),absF(size));}static F peak(V a){return hi(a.x,hi(a.y,a.z));}
    struct Bits {F low,high;};                                                 // the two halves of a word, read for every lane
    static Bits read(const std::vector<uint32_t>& a,F at){alignas(64) int id[sizeof(F)/4];Bits b;for(size_t i=0;i<sizeof(F)/4;i++){id[i]=int(at.v[i]);const uint32_t w=a[id[i]];b.low.v[i]=float(w&65535u);b.high.v[i]=float(w>>16);}return b;}
    // p from the camera in metres, n true or fine normal, engine axes. front: light on the side n points to; back: on the other side (leaves, cloth).
    // A negative lane requests both hemispheres. A positive lane consumes only front light.
    // Zero denotes an unused layer. A lamp behind a front-only lane gives nothing and does not count in total either: otherwise a lamp
    // inside a house pushes the lamps outside below their share, and they shine through whatever stands before the wall.
    float ownShare=-1;                                                         // PERI_CIV_LIGHTPIXELS: the same share for the whole town, see civcity::shareOf; below 0: by metres
    bool stored=false;                                                         // the town is far: its stored light takes over from 25 to 55 km
    metropolis::LampFlux incident(V p,V n,V view,F rough,F receiver=F(-1),const V* wall=nullptr)const{
        if(Front::now)receiver=sel(receiver<0.f,*Front::now,receiver);else if(metropolis::SolidAsk::now)receiver=sel(receiver<0.f,F(1),receiver);
        if(!stored)return incidentAll(p,n,view,rough,receiver,wall);
        const F away_=len(p);F own(1);if(ownShare==0)return {};if(stored){const F x=sat((55000.f-away_*std::min(1.f,zoom))*(1.f/30000.f));own=x*x*(3.f-2.f*x);if(!any(own>0.f))return {};if(ownShare>0)own=own*std::min(1.f,ownShare);}
        metropolis::LampMirror* const glass=metropolis::LampMirror::now;const V was=glass?glass->sum:V(0);auto sum=incidentAll(p,n,view,rough,receiver,wall);sum.front=sum.front*own;sum.back=sum.back*own;if(glass)glass->sum=was+(glass->sum-was)*own;return sum;
    }
    IN_CITYLIGHT metropolis::LampFlux incidentAll(V p,V n,V,F,F receiver=F(-1),const V* wall_=nullptr)const
#ifdef PART_CITYLIGHT
    {
        const auto turn=[&](V v){return V(dot(v,V(x)),dot(v,V(y)),dot(v,V(z)));};const F away=len(p);const V at=turn(p)+V(eye),m=turn(n),side_=wall_?turn(*wall_):m,*wall=wall_?&side_:nullptr;metropolis::LampFlux sum;constexpr int lanes=int(sizeof(F)/4);
        // Compute the cell of each receiver once. Visit distinct cells
        // in increasing order of their first requested lane, as the
        // accumulator and the lamp hint both depend on that traversal.
        const auto* wanted=metropolis::LampWanted::now;
        const F valid=wanted&&(wanted->always||metropolis::LampWanted::on())?wanted->live:F(1.f);
        const auto live=valid>0.f;
        const auto bits=[](decltype(valid>0.f) m){
#ifdef __AVX512F__
            return unsigned(m);
#else
            return unsigned(_mm512_movemask_ps(m.v));
#endif
        };
        const V id(floorF(at.x*(1.f/cell)),floorF(at.y*(1.f/cell)),floorF(at.z*(1.f/cell)));
        unsigned pending=(cells||(town&&(town->regions||town->demand||!town->table.empty())))?bits(live):0;
        while(pending){
            const int a=__builtin_ctz(pending);
            const int c[3]={int(id.x.v[a]),int(id.y.v[a]),int(id.z.v[a])};
            const auto group=live&(absF(id.x-id.x.v[a])<.5f)&(absF(id.y-id.y.v[a])<.5f)&(absF(id.z-id.z.v[a])<.5f);
            const F mine=mask(F(1.f),group);
            pending&=~(bits(group)|(1u<<a));
            if(cells){
                const auto& own=cells->near(c[0],c[1],c[2]);if(!own.lamp.empty())gather(List{0,int(own.lamp.size()),own.lamp.data(),int(uint64_t(LampTown::keyOf(c[0],c[1],c[2]))*0x9e3779b97f4a7c15ull>>35)&~255},at,m,away,mine,sum,receiver,wall);
                for(const Lamp& l:own.rest){const V to=V(l.at)-at;const F rr=dot(to,to),side=dot(m,to)*(1.f/sqrtF(hi(1.e-6f,rr)));F give=mine/(rr+l.size*l.size);if(l.rank>1.5f)give=give*float(civcity::dusk::gain(l.rank,std::max({l.power.x,l.power.y,l.power.z}),now));const V light=V(l.power)*give;sum.front=sum.front+light*hi(0.f,side);sum.back=sum.back+light*hi(0.f,-side);}
                continue;}
            const int64_t name=LampTown::keyOf(c[0],c[1],c[2]);const LampTown& in_=town->with(name);
            if(in_.regions){
                const auto& order=in_.regions->at(in_,c[0],c[1],c[2]);
                if(!order.empty()){
                    List selected;
                    selected.count=int(order.size());selected.of=&in_;selected.ordered=order.data();
                    gather(selected,at,m,away,mine,sum,receiver,wall);
                }
                continue;
            }
            if(in_.demand){
                uint8_t spare[most];int count=0;
                const auto ids=in_.few(c[0],c[1],c[2],spare,count);
                if(count){
                    // Same numbering for a whole list or the shared base.
                    // Reuse the local list representation so stored lists never grow.
                    int selected[most];
                    for(int e=0;e<count;++e)selected[e]=ids[e];
                    List q_;q_.count=count;q_.own=in_.lamp.data();q_.some=selected;
                    gather(q_,at,m,away,mine,sum,receiver,wall);
                }
                continue;
            }
            const size_t s=in_.slot(name);if(in_.key[s]!=-1){List q_=in_.listAt(in_.table[s]);q_.of=&in_;gather(q_,at,m,away,mine,sum,receiver,wall);}}
        if(average){const V more=average(rest,at,m),less=average(rest,at,-m);sum.front=sum.front+more;sum.back=sum.back+less;}
        return sum;
    }
#else
    ;
#endif
    // Shadow ray to a lamp. It starts a little off the surface; aimed from there it ends in the lamp, with the surface's direction it would end beside it.
    F freeWay(V p,V n,F side,F start,V ray,F far,F body,V lamp,F live)const{
        static const bool aim=[]{const char* q="1";return !q||std::atoi(q)!=0;}();const V from=p+n*(like(F(1),side)*start);if(!aim)return blocked(scene,from,ray,far-body,live);
        const V to=lamp-from;const F l=sqrtF(hi(1.e-6f,dot(to,to)));return blocked(scene,from,to*(1.f/l),l-body,live);
    }
    // As freeWay; lanes with a single ray (live .5) get a soft edge: see PERI_CIV_LAMPEDGE. near_: lanes close enough for it.
    F softWay(F away,V p,V n,F side,F start,V ray,F far,F body,V lamp,F live)const{
        static const int all_=[]{const char* q=std::getenv("PERI_CIV_LAMPEDGE");return q?std::atoi(q):0;}();const int on=edgeOwn>=0?edgeOwn:all_;constexpr int lanes=int(sizeof(F)/4);
        const auto one=(live>0.f)&(live<.75f)&(away*zoom<60.f);if(!on||metropolis::PlantsAsk::now||!any(one))return freeWay(p,n,side,start,ray,far,body,lamp,live);
        struct Spread {F x,y;explicit Spread(bool rim){for(int a=0;a<lanes;++a){float r=.025f*std::sqrt((a+.5f)/lanes),t=2.399963f*a;if(rim){static const float turn[4]={0,180,90,270},more[4]={0,45,22.5f,67.5f};r=.025f*(a%16==5||a%16==10?.3f:.95f);t=.01745329f*(turn[a%4]+more[a/4%4]);}x.v[a]=r*std::cos(t);y.v[a]=r*std::sin(t);}}};static const Spread mixed(false),rim(true);const Spread& spread=on==2?rim:mixed;      // .025: the lamp's ball, as in lampShade()
        const F l=sqrtF(hi(1.e-6f,ray.x*ray.x+ray.z*ray.z)),flat=mask(F(1),l>.05f);const V a(sel(flat>0.f,ray.z*(1.f/l),F(1)),F(0),sel(flat>0.f,-ray.x*(1.f/l),F(0))),b(ray.y*a.z-ray.z*a.y,ray.z*a.x-ray.x*a.z,ray.x*a.y-ray.y*a.x);
        const F use=mask(F(1),one);const F shut=freeWay(p,n,side,start,ray,far,body,lamp+a*(spread.x*use)+b*(spread.y*use),live);int asked_=0,hit=0;for(int i=0;i<lanes;++i)if(use.v[i]>0){++asked_;hit+=shut.v[i]>.5f;}
        if(asked_*2>=lanes&&(hit==0||hit==asked_)){
            if(on!=2)return shut;
            const float all=hit?1.f:0.f;int first=-1,last=-1;bool same=true;for(int i=0;i<lanes;++i)if(use.v[i]>0){same=same&&shut.v[i]==all;if(first<0)first=i;last=i;}      // some towns answer with the share of a whole disc: no agreement
            if(same){F ends(0);ends.v[first]=1;ends.v[last]=1;const F disc=freeWay(p,n,side,start,ray,far,body,lamp,ends);if(disc.v[first]==all&&disc.v[last]==all)return shut;}}      // a soft edge that ends inside the packet
        return sel(one,freeWay(p,n,side,start,ray,far,body,lamp,use),shut);
    }
    std::shared_ptr<const LampTable> table;                          // PERI_CIV_LAMPTABLE of this place, see civ-lamptable.hpp
    static inline thread_local bool movers=false;                    // true: the next rays ask people, vehicles and other forms alone
    // 0 shut, 1 free, -1 not known: for the lanes with ask_ > 0. The point's own plane is carried to each table direction, so a wall never shades itself.
    bool edged_()const{static const int all_=[]{const char* q=std::getenv("PERI_CIV_LAMPEDGE");return q?std::atoi(q):0;}();return (edgeOwn>=0?edgeOwn:all_)&&!metropolis::PlantsAsk::now;}
    F tabled(V p,V n,const Lamp& l,F ask_,F hard)const{
        constexpr int lanes=int(sizeof(F)/4);const int N=table->N;F out(-1.f);const uint16_t* const all=table->of(l.at);if(!all)return out;const size_t part=size_t(6)*size_t(N)*size_t(N);const float* const metres=LampTable::metres();const V w=p-V(l.at);int many=0,sure=0;
        for(int i=0;i<lanes;++i){if(!(ask_.v[i]>0))continue;++many;const float d[3]={w.x.v[i],w.y.v[i],w.z.v[i]},m[3]={n.x.v[i],n.y.v[i],n.z.v[i]};int a=0;for(int j=1;j<3;++j)if(std::fabs(d[j])>std::fabs(d[a]))a=j;const float big=std::fabs(d[a]);if(!(big>1e-4f))continue;
            const int b=(a+1)%3,g=(a+2)%3,face=a*2+(d[a]<0);const float k=1/big,u=std::floor((d[b]*k+1)*.5f*N-.5f),v=std::floor((d[g]*k+1)*.5f*N-.5f),top=m[0]*d[0]+m[1]*d[1]+m[2]*d[2],full=std::sqrt(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);bool open=true,shut=true;const uint16_t *tf=hard.v[i]>0?all+2*part:all,*ts=tf+part;
            for(int z=0;z<4&&(open||shut);++z){const int x=std::clamp(int(u)+(z&1),0,N-1),y=std::clamp(int(v)+(z>>1),0,N-1);const float e=(x+.5f)*2/N-1,h=(y+.5f)*2/N-1,len=std::sqrt(1+e*e+h*h),low=(m[a]*(d[a]<0?-1.f:1.f)+m[b]*e+m[g]*h)/len,t=top/low;
                // Shut counts only 3 cm inside the surface: under grazing light its own small relief would shade it whole, there the ray decides.
                if(!(std::fabs(low)>1e-4f)||!(t>full*.5f&&t<full*1.5f)){open=shut=false;break;}
                const size_t at=size_t((face*N+y)*N+x);const float reach=t-std::max(.05f,.01f*t);open=open&&reach<=metres[tf[at]];shut=shut&&reach-.03f/std::fabs(low)>=metres[ts[at]];}
            if(open||shut){out.v[i]=open?1.f:0.f;++sure;}}
        if(auto& say=LampTable::say();say.on){say.asked+=many;say.known+=sure;}return out;
    }
    void gather(const List& all_,V p,V n,F away,F mine,metropolis::LampFlux& sum,F receiver=F(-1),const V* wall=nullptr)const{
        List q=all_;int burning_[most];if(q.count>most){int n_=0;for(int e=0;e<all_.count&&n_<most;++e)if(civcity::dusk::left(lampOf(all_,e).rank,now)>0)burning_[n_++]=e;q.count=n_;q.some=burning_;}
        struct One {V ray;F far,give,side,shine;};metropolis::LampMirror* const glass=metropolis::LampMirror::now;One one[most];F total(0),peak_(0),had_(0),got_(0),pool_(0),dim_[most],rest_[most];metropolis::LampFlux faint;static const int weakAll_=[]{const char* q=std::getenv("PERI_CIV_LAMPWEAK");return q?std::atoi(q):0;}();const int weak_=weakOwn>=0?weakOwn:weakAll_;static const float least6_=[]{const char* q=std::getenv("PERI_CIV_LAMPLEAST");return q?float(std::atof(q)):.02f;}(),leakAll_=[]{const char* q=std::getenv("PERI_CIV_LAMPLEAK");return q?float(std::atof(q)):.005f;}(),softAll_=[]{const char* q=std::getenv("PERI_CIV_LAMPSOFT");return q?float(std::atof(q)):0.f;}(),peak7_=[]{const char* q=std::getenv("PERI_CIV_LAMPPEAK");return q?float(std::atof(q)):.5f;}();const float leak7_=leakOwn>=0?leakOwn:leakAll_;
        for(int e=0;e<q.count;e++){const Lamp& l=lampOf(q,e);const V to=V(l.at)-p;const F rr=dot(to,to),far=sqrtF(hi(1.e-6f,rr));One& o=one[e];o.far=far;o.ray=to*(1.f/far);o.side=dot(n,o.ray);
            // A lamp above a wall shines almost along it: bumps that lean a little away from it are not black, their neighbours throw light on them. wall: the true normal under the bumps.
            if(wall){const F flat=dot(*wall,o.ray);o.side=sel(flat>0.f,hi(o.side,flat*.4f),o.side);}
            const F beam=l.edge<=-1.f?F(1):smooth(l.edge,l.full,-dot(o.ray,V(l.aim))),end=smooth(l.reach,l.reach*(2.f/3.f),far);
            o.give=mine*beam*end/(rr+l.size*l.size);if(l.rank>1.5f)o.give=o.give*float(civcity::dusk::gain(l.rank,std::max({l.power.x,l.power.y,l.power.z}),now));o.give=sel((receiver<0.f)|((receiver>0.f)&(o.side>0.f)),o.give,F(0));o.shine=glass&&any(o.give*peak(V(l.power))>1.e-6f)?glass->back(glass->owner,V(x)*o.ray.x+V(y)*o.ray.y+V(z)*o.ray.z,l.size/far):F(0);const F w_=o.give*(glass?absF(o.side)+o.shine:absF(o.side))*peak(V(l.power));total=total+w_;peak_=hi(peak_,w_);dim_[e]=F(0);rest_[e]=F(0);}
        if(glass&&glass->bare){for(int e=0;e<q.count;e++){const One& o=one[e];const V light=V(lampOf(q,e).power)*o.give;sum.front=sum.front+light*hi(0.f,o.side);glass->sum=glass->sum+light*o.shine;}return;}
        // Rays start 4 mm off the surface plus 2 cm per km; from about 50x on only one pixel, never less than 32-bit places need.
        for(int e=0;e<q.count;e++){const Lamp& l=lampOf(q,e);const One& o=one[e];const F worth=o.give*(glass?absF(o.side)+o.shine:absF(o.side))*peak(V(l.power));F open(1),ask=mask(F(1),worth>0.f);const F start=.004f+hi(2.e-7f*away,lo(F(lampStart()),lo(2.e-5f*away,hi(2.e-7f*away,.00102f*zoom*away)))),body=lo(.45f*o.far,hi(.03f,l.size));
            if(!any(worth>0.f))continue;
            const F close=smooth(20.f,15.f,away*zoom);                         // near the viewer every lamp that matters gets its real ray
            if(l.start>=0){
                const F k=1.f/hi(1.e-9f,absF(o.ray.x)+absF(o.ray.y)+absF(o.ray.z)),a=-o.ray.x*k,b=-o.ray.z*k;const auto over=o.ray.y<0.f;const float R=float(l.side);
                const F u=sel(over,like(1.f-absF(b),a),a),v=sel(over,like(1.f-absF(a),b),b),i=lo(R-1,hi(0.f,floorF((u*.5f+.5f)*R))),j=lo(R-1,hi(0.f,floorF((v*.5f+.5f)*R))),word=j*R+i+float(l.start);
                const Bits mid=read(town->middle,word),two=read(town->span,word);const F jumps=mask(F(1),mid.low>32767.5f),depth=(mid.low-32768.f*jumps)*(1.f/512.f),low=two.low*(1.f/512.f),high=two.high*(1.f/512.f);
                // The point's own plane, carried to the middle of the stored direction: a flat wall never shades itself.
                F ca=(i+.5f)*(2.f/R)-1.f,cb=(j+.5f)*(2.f/R)-1.f;const F cy=1.f-absF(ca)-absF(cb);const auto under=cy<0.f;const F ta=sel(under,like(1.f-absF(cb),ca),ca),tb=sel(under,like(1.f-absF(ca),cb),cb);const V way(ta,-cy,tb);
                const F slope=-dot(n,way)*like(F(1),o.side),plane=absF(o.side)*o.far*len(way)/hi(1.e-4f,slope),t=hi(.6f*o.far,lo(1.6f*o.far,plane));
                open=sat((depth-t)/(.04f*o.far+.25f)+1.5f);
                const auto front=(jumps>.5f)&(o.far<low*1.02f+.10f),behind=(jumps>.5f)&(o.far>high*1.02f+.20f);open=sel(front,F(1),sel(behind,F(0),open));
                const F unsure=sel(front,F(0),sel(behind,F(0),jumps));ask=hi(unsure,close);
            }
            const auto consume=(receiver<0.f)|((receiver>0.f)&(o.side>0.f));
            const F grown_=fade>0.f&&weak_==0&&share>0.f?smooth(1.f,1.f+fade,worth/hi(1.e-12f,total*share)):F(1);      // how much the shadow of this lamp counts
            const auto strong_=worth>total*share;const F limit_=hi(1.e-12f,lo(total*(weak_==6?least6_:share),peak_*peak7_)),firm_=weak_>=4?smooth(.7f,1.3f,worth/limit_):F(1);const metropolis::VeilAsk* const veil_=weak_>=4?nullptr:metropolis::VeilAsk::now;const auto cast_=(weak_>=4?firm_>0.f:weak_>=2?worth>0.f:strong_)&(ask>0.f)&(mine>0.f)&consume&(veil_?o.side>0.f:mine>0.f);const auto slight=cast_&(worth<(veil_?veil_->limit:F(0)));const auto cast0=cast_&(worth>(veil_?veil_->limit:F(0)));F known(-1.f);static const int few9_=[]{const char* q=std::getenv("PERI_CIV_LAMPFEW");return q?std::atoi(q):0;}();if(table&&weak_==0&&l.start<0&&blocked&&!(few9_==3&&metropolis::PlantsAsk::now==2)&&any(cast0)){const float s_=softOwn>=0?softOwn:softAll_;known=tabled(p,n,l,mask(F(1),cast0),edged_()?mask(F(1),away*zoom>60.f):sel(worth<total*s_,F(1),mask(F(1),away*zoom>60.f)));}const auto cast=cast0&(known<0.f);open=sel(slight,mix(open,F(.5f),grown_),open);if(weak_==1&&l.start<0)open=sel(strong_,open,F(0));
            static const int few=[]{const char* q=std::getenv("PERI_CIV_LAMPFEW");return q?std::atoi(q):0;}();
            const auto shade_=[&](const auto& which)->F{const F ways_=weak_==2||weak_==6?sel(strong_,few>=2&&metropolis::PlantsAsk::now?F(.5f):few?sel(away*zoom>60.f,F(.5f),F(.85f)):F(1),F(.5f)):few>=2&&metropolis::PlantsAsk::now?F(.5f):few?sel(away*zoom>60.f,F(.5f),F(.85f)):F(1);const float soft_=softOwn>=0?softOwn:softAll_;const F live=mask(soft_>0.f?sel(worth<total*soft_,F(.5f),ways_):ways_,which);return 1.f-(l.edge<-1.5f?freeWay(p,n,o.side,start,o.ray,o.far,body,V(l.at),live):softWay(away,p,n,o.side,start,o.ray,o.far,body,V(l.at),live));};
            const bool rays_=blocked&&!(few==3&&metropolis::PlantsAsk::now==2);if(rays_&&any(cast)){asked=markOf(q,e);const F free=shade_(cast);const F part=(l.start>=0?ask:F(1))*grown_;open=sel(cast,mix(open,free,part),open);}
            if(table){const auto clear=cast0&(known>.5f);if(rays_&&any(clear)&&LampTable::say().on!=2){asked=markOf(q,e);movers=true;const F free=shade_(clear);movers=false;if(auto& say=LampTable::say();say.on)for(int i=0;i<int(sizeof(F)/4);++i)say.moved+=mask(F(1),clear).v[i]>0&&free.v[i]<.5f;known=sel(clear,free,known);}open=sel(cast0&(known>-.5f),mix(open,known,grown_),open);}
            if(weak_>=4){const F w=sel(consume,worth*firm_,F(0)),rest=1.f-firm_;had_=had_+w;got_=got_+w*open;dim_[e]=worth*rest;rest_[e]=rest;pool_=pool_+dim_[e];const V dim=V(l.power)*(o.give*rest);faint.front=faint.front+dim*hi(0.f,o.side);faint.back=faint.back+dim*hi(0.f,-o.side);open=open*firm_;}
            const V light=V(l.power)*(o.give*open);sum.front=sum.front+light*hi(0.f,o.side);sum.back=sum.back+light*hi(0.f,-o.side);if(glass)glass->sum=glass->sum+light*o.shine;}
        if(weak_>=4){F mean=got_/hi(1.e-12f,had_);const auto need=(pool_>0.f)&(mine>0.f);
            if(weak_==5&&blocked&&any(need)){                       // one ray to one weak lamp: the more light it would give, the more often it is the one. Chosen by place alone (planes 8 cm apart), so it stays where it is when the camera moves
                const F turn_=dot(p,V(7.13f,5.31f,8.92f)),u=(turn_-floorF(turn_))*pool_;F sum_(0),pick(0),far(1),size(.03f),side(1);V ray(0,1,0),at(0);
                for(int e=0;e<q.count;e++){const Lamp& l=lampOf(q,e);const auto me=(dim_[e]>0.f)&(sum_<u+1.e-20f);pick=sel(me,F(float(e)),pick);far=sel(me,one[e].far,far);side=sel(me,one[e].side,side);size=sel(me,F(l.size),size);ray=V(sel(me,one[e].ray.x,ray.x),sel(me,one[e].ray.y,ray.y),sel(me,one[e].ray.z,ray.z));at=V(sel(me,F(l.at.x),at.x),sel(me,F(l.at.y),at.y),sel(me,F(l.at.z),at.z));sum_=sum_+dim_[e];}
                asked=-1;const F start=.004f+hi(2.e-7f*away,lo(F(lampStart()),lo(2.e-5f*away,hi(2.e-7f*away,.00102f*zoom*away))));mean=1.f-freeWay(p,n,side,start,ray,far,lo(.45f*far,hi(.03f,size)),at,mask(F(.5f),need));}
            if(weak_==7&&blocked){                                  // where the strong lamps shine, as before; where they are hidden (a dark room, deep shade) every weak lamp that still counts gets one ray. Never less light than with all rays, but for lamps under .5 %
                const F start=.004f+hi(2.e-7f*away,lo(F(lampStart()),lo(2.e-5f*away,hi(2.e-7f*away,.00102f*zoom*away)))),dark=sat(1.f-mean);
                for(int e=0;e<q.count;e++){if(!any(dim_[e]>0.f))continue;const Lamp& l=lampOf(q,e);const One& o=one[e];const auto ask_=(dim_[e]*dark>total*leak7_)&(mine>0.f)&((receiver<0.f)|((receiver>0.f)&(o.side>0.f)));F see=mean;
                    if(any(ask_)){asked=markOf(q,e);const F free=1.f-(l.edge<-1.5f?freeWay(p,n,o.side,start,o.ray,o.far,lo(.45f*o.far,hi(.03f,l.size)),V(l.at),mask(F(.5f),ask_)):softWay(away,p,n,o.side,start,o.ray,o.far,lo(.45f*o.far,hi(.03f,l.size)),V(l.at),mask(F(.5f),ask_)));see=sel(ask_,mean+dark*free,mean);}
                    const V light=V(l.power)*(o.give*rest_[e]*see);sum.front=sum.front+light*hi(0.f,o.side);sum.back=sum.back+light*hi(0.f,-o.side);}
            }else{sum.front=sum.front+faint.front*mean;sum.back=sum.back+faint.back*mean;}}
    }
    metropolis::LampScope connect()const{return metropolis::LampScope(this,[](const void* o,V p,V n,V view,F rough){return static_cast<const LampLight*>(o)->incident(p,n,view,rough);});}
};
}
