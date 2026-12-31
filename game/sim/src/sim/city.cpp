// Standalone Solenne mobility model. stdout carries only binary snapshots.
// The solver advances eight fixed ticks per second independently of pilots.
#include "crowd.hpp"
#include "street.hpp"
#include "ferry.hpp"
#include "restart.hpp"
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <thread>
#include <iostream>

namespace sol {
// Separate inbound and outbound lanes above the harbour. Each pad owns
// an approach stack. Trunk traffic travels a closed orbit outside town.
struct Sky {
    const Network& net;
    struct Arc {
        std::vector<Key> path;
        std::vector<float> times;
        float cycle=0,offset=0;
        Kind type;
        bool orbit=false;
    };
    std::vector<Arc> paths;
    Sky(const Network& n):net(n){
        for(Key pad:n.pads){
            Arc a;
            a.type=(paths.size()%2)?Kind::Launch:Kind::Shuttle;
            Key k=n.out[pad].front();
            for(unsigned leg=0;leg<4;++leg){
                const auto& w=n.road[k];
                a.path.push_back(k);
                if(leg<3)for(Key j:n.out[w.b])if(n.road[j].p.y+n.road[j].tangent.y*n.road[j].length>w.p.y+w.tangent.y*w.length+.1f){k=j;break;}
            }
            for(int j=3;j>=0;--j)a.path.push_back(a.path[j]^1);
            a.offset=paths.size()*81;
            times(a);
            paths.push_back(a);
        }
        // The airborne cargo circuit is independent of the four port stacks.
        Arc a;a.orbit=true;
        for(Key k=0;k<n.road.size();k+=2){
            auto& w=n.road[k];
            if(w.m==Air&&w.p.y>300&&n.plan.stops[w.b].p.y>300)a.path.push_back(k);
        }
        if(a.path.empty())return;
        times(a);
        for(int i=0;i<13;++i){
            a.offset=i*a.cycle/13;
            a.type=i%4==0?Kind::Ferry:i%4==1?Kind::Hauler:i%4==2?Kind::Tug:Kind::Shuttle;
            paths.push_back(a);
        }
    }
    void times(Arc& a){
        a.cycle=a.orbit?0:38;
        for(Key k:a.path){
            auto& w=net.road.at(k);
            a.times.push_back(a.cycle);
            a.cycle+=w.length/(w.limit*.81f);
        }
        a.times.push_back(a.cycle);
    }
    void append(std::vector<Stamp>& out,double time)const{
        Key id=0;
        for(auto& a:paths){
            auto t=float(std::fmod(time+a.offset,a.cycle));
            unsigned j=std::max(0,int(std::upper_bound(a.times.begin(),a.times.end(),t)-a.times.begin())-1);
            j=std::min(j,unsigned(a.path.size()-1));
            auto k=a.path[j];const auto& w=net.road[k];
            float u=bound((t-a.times[j])/(a.times[j+1]-a.times[j]));
            bool live=t>=a.times[0];
            float speed=w.limit*.81f;
            if(!a.orbit){
                if(j==0||j==4){speed*=u*(4-3*u);u=u*u*(2-u);}
                if(j==3||j==7){float r=1-u;speed*=r*(4-3*r);u=1-r*r*(2-r);}
            }
            unsigned prev=(j+a.path.size()-1)%a.path.size(),next=(j+1)%a.path.size();
            float offset=a.orbit?0.f:11.f*std::min(smooth((w.p.y-90)/100),smooth((net.plan.stops[w.b].p.y-90)/100));
            auto pose=net.place(k,u*w.length,offset,a.path[prev],a.path[next]);
            if(!a.orbit){
                if(j==0||j==7)pose.f=normal(Point{.13f,0,1});
                // Drop the vertical component of the thrust vector. A VTOL
                // vehicle is level when it lifts and banks into the air lane.
                pose.f=normal({pose.f.x,pose.f.y*.16f,pose.f.z});
            }
            out.push_back(traffic::encode(++id,a.type,live?Action::Travel:Action::Board,
                        pose.p,pose.f,live?speed:0,0,t/38,k));
        }
    }
};
struct Packet {uint32_t bytes,sequence;double seconds;};
static_assert(sizeof(Packet)==16);
struct Town {
    Network net;
    Traffic cars;
    Sky sky;
    Life life;
    Sound sea;
    std::vector<Stamp> people;
    Town(Key seed,Key place,int begin):net(place),cars(net,seed+0xa8715),sky(net),life(net,seed,begin),sea(net){
        life.stats.city=place;
        for(auto& line:net.rail)std::cerr<<"route "<<line.distance.back()<<" m "<<line.platforms<<" stations\n";
        std::cerr<<"network "<<net.out.size()<<" "<<net.road.size()<<" "<<net.hash<<" homes "<<life.stats.inhabitants<<" jobs "<<life.stats.workers<<"\n";
    }
    template<class Book> void keep(Book& b){b(cars,life);}
    void step(){
        cars.advance(life.clock,life.stats);
        life.advance();
    }
    void publish(Key seq,double t,bool log){
        people.clear();
        life.append(people);cars.append(people);sky.append(people,life.clock*double(tick));
        sea.append(people,life.clock*double(tick));
        std::sort(people.begin(),people.end(),[](auto& a,auto& b){return a.tag<b.tag;});
        Census& stats=life.stats;
        stats.air=sky.paths.size()+(sea.route.empty()?0:2);stats.visible=people.size();
        stats.sequence=seq;
        stats.simulation=life.clock*double(tick);
        stats.localTime=std::fmod(22200.+stats.simulation*3.,86400.);
        if(stats.visible!=stats.walkers+stats.rail+stats.air+stats.road||stats.visible>traffic::maxCount||
           life.indoor.size()+life.travelling.size()!=life.residents.size())throw std::runtime_error("Mobility accounting error");
        if(log){
            const auto& q=life.concourse;
            std::cerr<<"platforms "<<q.bays.size()<<" steps "<<q.moves<<" maxStep "<<q.maxMotion
                     <<" passengers "<<q.arrivals<<" queue "<<q.longest<<" boarded "<<q.boarded
                     <<" alighted "<<q.alighted<<" doorOffset "<<q.worstDoor<<" safety "<<q.shortestDwell<<"s\n";
            if(q.boarded-q.alighted!=stats.onboard)throw std::runtime_error("Passenger conservation");
            unsigned close=0,near=0,waiting=0;
            for(auto& p:people)if(!(p.tag>>28)){
                auto q=traffic::position(p)-Point{0,1.77f,270};
                if(dot(q,q)<120*120)++close;
                if(dot(q,q)<400*400)++near;
                if(p.speed<20)++waiting;
            }
            std::cerr<<"sample "<<seq<<" walking "<<stats.walkers<<" station "<<stats.onboard<<" boarded "<<stats.boardings<<" journeys "<<stats.journeys
                     <<" waiting "<<waiting<<" <120m "<<close<<" <400m "<<near<<" cars "<<stats.road<<" red "<<stats.stopped<<" turns "<<cars.turns
                     <<" interactions "<<stats.checks<<" closePairs "<<stats.nearby<<"\n";
        }
        Packet header{uint32_t(sizeof(Census)+sizeof(Stamp)*people.size()),seq,t};
        if(std::fwrite(&header,sizeof header,1,stdout)!=1||std::fwrite(&stats,sizeof stats,1,stdout)!=1||
           std::fwrite(people.data(),sizeof(Stamp),people.size(),stdout)!=people.size()||std::fflush(stdout)!=0)
            throw std::runtime_error("Short downstream write");
    }
};
}
int main(int argc,char** argv){
    using namespace sol;
    using Clock=std::chrono::steady_clock;
    auto init=Clock::now();
    auto arg=[&](int i,unsigned fallback){return i<argc?unsigned(std::stoul(argv[i])):fallback;};
    unsigned count=arg(1,0),millis=arg(2,500),first=arg(3,1),seed=arg(4,190741),warm=arg(5,1340);
    // The number at which the town begins its life. Trains, ferries and aircraft go by the clock, so they are where they would be in a town that began at 1
    const unsigned born=arg(8,1);
    first=std::max(first,born);
    if(!born||warm>100000||millis>90000||first>50000000)return 2;
    const std::string file=argc>7?argv[7]:"";
    Town city(seed,arg(6,1),4*int(born-1));
    peri::restart::Title title{0x31544943,1,arg(6,1),seed,warm,city.net.hash};
    auto built=Clock::now();
    std::cerr<<"built "<<std::chrono::duration<double>(built-init).count()<<"\n";
    const unsigned kept=peri::restart::load(file,title,city);
    if(kept)first=std::max(first,kept+1);
    else for(unsigned j=0;j<warm*8u;++j)city.step();
    for(unsigned j=4*std::max(born,kept);j<4*first;++j)city.step();
    auto origin=Clock::now();
    std::cerr<<"warm "<<std::chrono::duration<double>(origin-built).count()<<"\n";
    for(unsigned i=0;!count||i<count;++i){
        unsigned seq=i+first;
        if(millis)std::this_thread::sleep_until(origin+std::chrono::milliseconds(uint64_t(i)*millis));
        city.publish(seq,(seq-1)*.5,i<2||i%120==0||i+1==count);
        title.sequence=seq;
        if(seq%64==0||i+1==count)peri::restart::save(file,title,city);
        if(count&&i+1==count)break;
        for(int j=0;j<4;++j)city.step();
    }
    std::cerr<<"running "<<std::chrono::duration<double>(Clock::now()-origin).count()<<"\n";
}
