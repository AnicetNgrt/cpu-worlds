#pragma once
#include "../core.h"
#include "../render/maps.hpp"
#include "../render/metro.hpp"
#include "../render/city-shore.hpp"
#include "../render/ephemeris.hpp"
#include "../render/citizens.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <deque>
#include <queue>
#include <stdexcept>
#include <map>
#include <vector>

// The terminal census, passengers and shuttles exist independently of
// the number of views. Addresses are indices in the actual parcel plan.
namespace peri::metropolis::metro {
using Stamp=civic::traffic::Stamp;
using Census=civic::traffic::Census;
using Kind=civic::Kind;
using Action=civic::Action;
using Key=uint32_t;
using DeckID=uint16_t;
using Edge=uint16_t;

struct Population {
    int homes=0,jobs=0;
    int64_t present=0;
    double change=0.;
    std::vector<float> work;
};
struct Roadmap {
    int body,n;
    const CityFabric& town;
    const plan::Routes& corridors;
    std::vector<Population> districts;
    std::vector<Link> links;
    std::vector<std::vector<Edge>> outbound;
    std::vector<Edge> routes;
    int homes=0,jobs=0,express=0;
    explicit Roadmap(int world):
        body(world),n(int(fabric(world).decks.size())+1),town(fabric(world)),corridors(plan::routes(world)),
        districts(n),outbound(n),routes(size_t(n)*n,65535){
        if(corridors.separate||n>=65535||corridors.spans.size()>=32767)
            throw std::runtime_error("Terminal connectivity");
        // Usable floor space after circulation, structural cores and
        // mechanical floors. Mixing employment and housing keeps school,
        // hospital, research and industrial wards from emptying entirely.
        constexpr double residential[8]={.26,.84,.12,.17,.07,.45,.32,.11};
        constexpr double jobArea[8]={30.,46.,26.,29.,62.,41.,54.,31.};
        auto& shelf=land::foreshore(world);
        for(int i=0;i<n;++i){
            auto& d=districts[i];
            if(i==n-1){d.homes=380;d.jobs=6200;d.change=36.;}
            else{
                auto& m=town.islands[i];auto& r=town.decks[i];
                d.change=18.+.075*(m.x+m.z);
                auto occupy=[&](const Parcel& q){
                    if(q.family>=8)return;
                    int kind=q.family;
                    double use=.68*q.width*q.depth*q.occupancy*
                        std::round(q.height/(kind==1?3.26:kind==7?4.08:3.88));
                    d.homes+=int(std::lround(use*residential[kind]/(body?46.:38.)));
                    d.jobs+=int(std::lround(use*(1.-residential[kind])/jobArea[kind]));
                };
                for(int k=r.first;k<r.last;++k)occupy(town.lots[k]);
                for(unsigned k=shelf.first[i];k<shelf.first[i+1];k++)occupy(shelf.lots[k]);
            }
            d.present=d.homes;
            homes+=d.homes;jobs+=d.jobs;
        }
        for(const auto& q:corridors.spans){
            const int j=int(links.size());
            links.emplace_back(q,body,j);
            outbound[q.a.deck].push_back(Edge(2*j));
            outbound[q.b.deck].push_back(Edge(2*j+1));
            if(links.back().rail)express++;
        }
        // Inbound shortest-path trees in generalized seconds. The
        // destination's price includes expected transfer time at each
        // intermediate terminal. Quantize to 10 ms for deterministic ties.
        #pragma omp parallel for schedule(dynamic,8)
        for(int key=0;key<n;key++)solve(key);
        for(int i=0;i<n;i++)
            if(!(districts[i].work.back()>0.))throw std::runtime_error("Missing journey market");
    }
    void solve(int root){
        using Entry=std::pair<int,int>;
        std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> todo;
        std::vector<int> dist(n,INT32_MAX);
        todo.emplace(0,root);dist[root]=0;
        while(!todo.empty()){
            auto step=todo.top();todo.pop();
            int here=step.second;
            if(dist[here]!=step.first)continue;
            for(Edge e:outbound[here]){
                const auto& g=links[e/2];
                int next=g.end(e&1);
                int cost=std::lround(100*(g.cost()+.5*(districts[here].change+districts[next].change)));
                int score=step.first+cost;
                if(score>=dist[next])continue;
                dist[next]=score;
                routes[root*n+next]=e^1;
                todo.emplace(score,next);
            }
        }
        // A doubly connected neighborhood has accessible work nearby
        // without using the hub for every trip. The tail covers longer
        // journeys across the terminal. Shift trips within the same
        // platform are accounted for separately from inter-platform OD.
        auto& m=districts[root].work;
        m.reserve(n);
        double total=0.;
        for(int i=0;i<n;++i){
            if(i!=root&&dist[i]!=INT32_MAX){
                const double t=dist[i]*.01;
                const double weight=.92*std::exp(-t/174.)+.08*std::exp(-t/504.);
                total+=districts[i].jobs*weight;
            }
            m.push_back(float(total));
        }
    }
    Edge next(int from,int to)const{return routes[to*n+from];}
    int worksite(int from,double u)const{
        auto& m=districts[from].work;
        auto at=std::upper_bound(m.begin(),m.end(),u*double(m.back()));
        if(at==m.end())throw std::runtime_error("No job destination");
        return int(at-m.begin());
    }
};

struct Rider {
    DeckID home,office;
    bool returning;
    uint8_t transfers;
    double joined;
    Key identity;
    int target()const{return returning?home:office;}
};
struct Step {
    double when;
    Rider rider;
    DeckID where;
    enum Stage : uint8_t {Platform,Arrive,ShiftEnd} stage;
    bool operator<(const Step& b)const{
        return when>b.when||(when==b.when&&(where>b.where||
            (where==b.where&&(rider.home>b.rider.home||
            (rider.home==b.rider.home&&rider.office>b.rider.office)))));
    }
};

struct Passage {
    Key id;
    Edge path;
    int lane;
    double start,end;
};
struct Service {
    // Each direction has three walking lines. A faster traveler can
    // choose a clear one but cannot pass through an occupied neighbor.
    double release[2][3]{};
    double clear[2][3]{};
    struct Cabin { std::vector<Rider> riders; };
    std::array<Cabin,2> vehicles;
    std::array<std::deque<Rider>,2> waiting;
    double phase;
    int64_t last=-2;
    bool gates=false;
    template<class Book> void keep(Book& b){
        b(release,clear,vehicles[0].riders,vehicles[1].riders,waiting[0],waiting[1],phase,last,gates);
    }
};
struct Fareboard {
    double doors=0,time=0;
    int face=0;
    int64_t half=0;
    double elapsed=0;
};
inline Fareboard clockAt(const Link& g,const Service& m,double t){
    const int64_t h=int64_t(std::floor((t+m.phase)/g.trip()));
    double dt=t+m.phase-double(h)*g.trip();
    return {fadeDoor(dt,g.stopSeconds),std::max(0.,dt-g.stopSeconds),int(h&1),h,dt};
}

// The civil day is a work schedule independent of the calendar rate.
// Twilight modulates trip generation using the same rotating local
// frame and stellar directions used by the renderer.
inline double solar(int body,double t){
    auto l=ephemeris::sample(body,t);
    auto dot=[&](auto v){
        auto n=spindle::up;return std::max(0.,(body?-1.:1.)*(n.x*v.x+n.y*v.y+n.z*v.z));
    };
    return std::clamp(l.mainFlux*dot(l.key)+.112*l.amberFlux*dot(l.amber),0.,1.4);
}

struct Transit {
    Roadmap graph;
    std::priority_queue<Step> events;
    std::vector<Service> links;
    std::map<Key,Passage> walking;
    plan::Draw random;
    std::vector<int> cumulative;
    uint64_t trips=0,completed=0,boards=0,off=0,journeys=0;
    int64_t onShift=0,onFoot=0,riding=0,queued=0,atWork=0;
    uint64_t transfer=0,missed=0;
    unsigned high=0;
    double epoch,clock=0,departure=0,wait=0,peakWait=0,day=0;
    int code;
    explicit Transit(int body,uint64_t seed,double phase):
      graph(body),links(graph.links.size()),random{seed},epoch(phase),code(city(body)){
        for(auto& d:graph.districts){
            cumulative.push_back(d.homes+(cumulative.empty()?0:cumulative.back()));
        }
        for(const auto& g:graph.links)links[g.id].phase=random.u()*g.trip();
        if(cumulative.back()!=graph.homes)throw std::runtime_error("Population mass");
    }
    template<class Book> void keep(Book& b){
        for(auto& d:graph.districts)b(d.present);
        b(events,links,walking,random,trips,completed,boards,off,journeys,onShift,onFoot,riding,queued,atWork,
          transfer,missed,high,clock,departure,wait,peakWait,day);
    }
    void queue(double due,Rider r,int pos,Step::Stage stage){
        events.push({due,r,DeckID(pos),stage});
    }
    void start(double t,int from,Rider r){
        r.transfers=0;
        ++onFoot;
        queue(t+graph.districts[from].change*(.4+random.u()*1.25),r,from,Step::Platform);
    }
    void demand(double t){
        int from=int(std::upper_bound(cumulative.begin(),cumulative.end(),random.index(graph.homes))-cumulative.begin());
        auto& pop=graph.districts[from];
        if(!pop.present)return;
        // Hold one real home slot until the return is complete.
        int to=graph.worksite(from,random.u());
        --pop.present;
        ++trips;++onShift;
        start(t,from,{DeckID(from),DeckID(to),false,0,0,Key(trips%0x0ffffff0)+1});
    }
    void arrive(double t,Rider r,int pos){
        if(pos!=r.target()){
            ++transfer;
            ++onFoot;
            if(r.transfers>=200)throw std::runtime_error("Route cycle");
            r.transfers++;
            queue(t+graph.districts[pos].change*(.75+.5*random.u()),r,pos,Step::Platform);
            return;
        }
        ++journeys;
        if(!r.returning){
            ++atWork;
            r.returning=true;
            const double shift=random.u()<.23?random.pick(440.,2260.):random.pick(18300.,32800.);
            queue(t+shift,r,pos,Step::ShiftEnd);
        }else{
            ++completed;--onShift;
            auto& d=graph.districts[pos];
            ++d.present;
            if(d.present>d.homes)throw std::runtime_error("Home overflow");
        }
    }
    void enter(Step q){
        const int from=q.where;
        auto& p=q.rider;
        if(q.stage==Step::ShiftEnd){
            --atWork;
            start(q.when,from,p);
            return;
        }
        --onFoot;
        if(q.stage==Step::Arrive){
            if(!walking.erase(p.identity))throw std::runtime_error("No crossing");
            arrive(q.when,p,from);
            return;
        }
        const int code=graph.next(from,p.target());
        if(code==65535)throw std::runtime_error("Passenger at isolated port");
        auto& g=graph.links[code>>1];
        if(g.rail){
            auto& line=links[code>>1].waiting[code&1];
            p.joined=q.when;
            line.push_back(p);++queued;
            high=std::max(high,unsigned(line.size()));
        }else{
            ++onFoot;
            auto& m=links[g.id];
            const unsigned dir=code&1;
            const double seconds=g.walkSeconds()*random.pick(.89,1.18);
            double best=1.e30;
            int lane=0;
            // Keep at least 0.96 s of headway at *both* portals. Motion
            // between portals is linear, so that bound holds inside too.
            for(int j=0;j<3;j++){
                int k=(j+p.identity)%3;
                double begin=std::max({q.when,m.release[dir][k],m.clear[dir][k]-seconds});
                if(begin<best){best=begin;lane=k;}
            }
            constexpr double margin=.96;
            m.release[dir][lane]=best+margin;
            m.clear[dir][lane]=best+seconds+margin;
            if(!walking.emplace(p.identity,Passage{p.identity,Edge(code),lane,best,best+seconds}).second)
                throw std::runtime_error("Duplicate passage");
            queue(best+seconds,p,g.end(dir),Step::Arrive);
        }
    }
    void move(const Link& g){
        Service& m=links[g.id];
        auto phase=clockAt(g,m,clock);
        if(phase.half!=m.last){
            if(m.last!=-2&&phase.half!=m.last+1)throw std::runtime_error("Lost service");
            m.last=phase.half;m.gates=false;
            for(int car=0;car<2;++car){
                int dir=phase.face^car;
                auto& riders=m.vehicles[car].riders;
                for(auto& r:riders){
                    ++off;--riding;
                    arrive(clock,r,g.end(dir^1));
                }
                riders.clear();
            }
        }
        if(!m.gates&&phase.elapsed>=g.stopSeconds-1.6){
            m.gates=true;
            for(int car=0;car<2;++car){
                int dir=phase.face^car;
                auto& on=m.vehicles[car].riders;
                auto& line=m.waiting[dir];
                while(!line.empty()&&int(on.size())<g.places){
                    auto r=line.front();line.pop_front();
                    on.push_back(r);++boards;++riding;--queued;
                    double w=clock-r.joined;
                    if(w<0)throw std::runtime_error("Backwards waiting time");
                    wait+=w;peakWait=std::max(peakWait,w);
                }
                missed+=line.size();
            }
        }
    }
    void step(){
        clock+=.5;
        // Independent random release events. A commute actualizes on
        // the next available departure. Service runs even off-peak.
        day=solar(graph.body,epoch+clock);
        double circadian=std::cos(ephemeris::tau*(clock-4410.)/86400.);
        const double flow=graph.homes*(.48+.27*circadian+.25*day)/53200.;
        while(departure<clock){
            demand(departure);
            departure+=-std::log(std::max(1.e-12,1.-random.u()))/flow;
        }
        while(!events.empty()&&events.top().when<=clock){
            auto q=events.top();events.pop();
            enter(q);
        }
        for(auto& g:graph.links)if(g.rail)move(g);
        verify(false);
    }
    void verify(bool deep)const{
        if(riding<0||queued<0||onFoot<0||atWork<0||int64_t(boards-off)!=riding||
           int64_t(trips-completed)!=onShift||onShift!=onFoot+riding+queued+atWork||
           int64_t(events.size())!=onFoot+atWork)
            throw std::runtime_error("Transport imbalance");
        if(deep){
            int64_t riders=0,line=0,home=0;
            for(auto& d:graph.districts)home+=d.present;
            for(auto& g:graph.links)if(g.rail){
                auto& m=links[g.id];
                for(int car=0;car<2;++car){
                    int n=int(m.vehicles[car].riders.size());
                    if(n>g.places)throw std::runtime_error("Shuttle overloaded");
                    riders+=n;
                    line+=m.waiting[car].size();
                }
            }
            if(int64_t(walking.size())>onFoot||riders!=riding||line!=queued||home+onShift!=graph.homes)
                throw std::runtime_error("Lost passengers");
        }
    }
};

}
