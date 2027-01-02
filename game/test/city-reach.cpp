// From game/test on the native build host:
// c++ -std=c++17 -pthread -O3 -march=native -ffp-contract=off -I../scene -I../scene/render city-reach.cpp -o city-reach
#include "civ-lamplight.hpp"
#include <cassert>
#include <random>
#include <string>

namespace {
using Town=peri::civ::LampTown;
using Lamp=Town::Lamp;
using Set=std::vector<int>;
std::vector<Lamp> simulated(){
    std::mt19937 dice(7345);
    std::vector<Lamp> v;
    for(unsigned n=0;n<4096;++n){
        Lamp l{};
        const auto place=[&]{return n<99?0.f:(float(int(dice()%30)-15)*16.f+(n%3?.0f:.01f));};
        l.at={place(),place(),place()};
        l.power={1.f,float(1+dice()%17),float(n<99?99:1)};
        l.reach=n<99?18.f:float(1+dice()%98);
        l.rank=n%3?float(8*(1+n%512)+2)+.51f:1.f;
        v.push_back(l);
    }
    return v;
}
int coord(int64_t key,unsigned shift){return int((uint64_t(key)>>shift)&((1u<<21)-1))-(1<<20);}
Set members(const Town& t,int x,int y,int z){
    const auto id=Town::keyOf(x,y,z);
    const auto& base=t.with(id);
    if(base.regions)return base.regions->at(base,x,y,z);
    assert(!base.table.empty()&&!base.demand);
    const auto bucket=base.slot(id);
    Set out;
    if(base.key[bucket]==-1)return out;
    const auto q=base.listAt(base.table[bucket]);
    for(int k=0;k<q.count;++k)out.push_back(base.idOf(q,k));
    return out;
}
void compareOver(const std::shared_ptr<Town>& a,const std::shared_ptr<Town>& b){
    Town x,y;
    for(unsigned n=0;n<47;++n){
        auto l=a->lamp[n];
        l.at.x+=n*.09f;l.at.y-=24.f;l.reach=30.f+n;l.power.z+=10;
        x.lamp.push_back(l);y.lamp.push_back(l);
    }
    x.over(a);y.over(b);
    for(const auto k:x.key)if(k!=-1){
        const int i=coord(k,42),j=coord(k,21),z=coord(k,0);
        const auto direct=members(x,i,j,z),derived=members(y,i,j,z);
        assert(direct==derived);
    }
}
void verify(const std::vector<Lamp>& v){
    auto a=std::make_shared<Town>(),b=std::make_shared<Town>();
    a->lamp=v;b->lamp=v;
    a->listsWide(4);
    {bool stop=false;assert(!b->localLists([&]{bool was=stop;stop=true;return was;}));assert(!b->regions);}
    assert(b->localLists([]{return false;}));
    std::vector<int64_t> keys;
    for(const auto key:a->key)if(key!=-1)keys.push_back(key);
    std::mt19937 dice(5555);
    std::shuffle(keys.begin(),keys.end(),dice);
    std::atomic<size_t> count{0};
    auto inspect=[&](size_t at){
        const int64_t k=keys[at];
        const int x=coord(k,42), y=coord(k,21), z=coord(k,0);
        const auto& got=b->regions->at(*b,x,y,z);
        {
            const auto prior=a->listAt(a->table[a->slot(k)]);
            Town::List q;q.count=int(got.size());q.of=b.get();q.ordered=got.data();
            assert(q.count==prior.count);
            for(int i=0;i<q.count;++i)assert(q.of->idOf(q,i)==a->idOf(prior,i));
        }
    };
    for(int pass=0;pass<2;++pass){
        count.store(0);
        std::vector<std::thread> team;
        for(int t=0;t<8;++t)team.emplace_back([&]{
            for(size_t i=0;i<std::min<size_t>(128,keys.size());++i)inspect(i);
            for(size_t i;(i=count.fetch_add(32))<keys.size();)
                for(size_t k=i;k<std::min(keys.size(),i+32);++k)inspect(k);
        });
        for(auto& q:team)q.join();
    }
    for(int n=0;n<50000;++n){
        const int x=int(dice()%16384)-8192,y=int(dice()%16384)-8192,z=int(dice()%16384)-8192;
        assert(members(*a,x,y,z)==members(*b,x,y,z));
    }
    compareOver(a,b);
}
static void mutation(){
    const auto source=[](bool add,float intensity,float coordinate){
        auto t=std::make_shared<Town>();
        // Coincident lamps at a negative cell boundary. More than 'most'
        // of them switch at distinct times. Only the added lamp moves.
        for(int i=0;i<1300;++i){
            Lamp l{};
            l.at={-128.f,0.f,0.f};l.reach=60.f;l.power={1.f,1.f,1.f};
            l.rank=i<51?float(8*(i+1)+2):16.f;
            t->lamp.push_back(l);
        }
        if(add){
            Lamp l{};
            l.at={coordinate,0.f,0.f};l.reach=16.f;l.power={intensity,0.f,0.f};l.rank=16.f;
            t->lamp.push_back(l);
        }
        t->lists();
        assert(t->regions);
        return t;
    };
    const auto old=source(false,0.f,0.f),added=source(true,2.f,-128.f);
    const auto dim=source(true,.1f,-128.f),moved=source(true,2.f,128.f),restored=source(false,0.f,0.f);
    const auto original=members(*old,-8,0,0);
    assert(original.size()>size_t(Town::most));
    const auto all=members(*added,-8,0,0);
    assert(all.front()==1300&&original!=all);
    assert(members(*dim,-8,0,0)==original);
    assert(members(*moved,-8,0,0)==original);
    assert(members(*moved,8,0,0)==Set{1300});
    assert(members(*restored,-8,0,0)==original&&members(*restored,8,0,0).empty());
    assert(members(*added,-8,0,0)==all&&members(*old,-8,0,0)==original);
}
}
int main(){
    mutation();
    auto v=simulated();
    verify(v);
    for(auto& lamp:v)lamp.rank=1.f;
    verify(v);
    std::puts("Lamp order matches at cold and warm receivers, moving sources and switch-off boundaries");
}
