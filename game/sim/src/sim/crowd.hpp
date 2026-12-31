#pragma once
#include "transit.hpp"
#include "train.hpp"
#include "platform.hpp"
#include <cstdint>
namespace sol {
struct Life {
    const Network& net;
    Random rng;
    Census stats;
    Concourse concourse;
    struct Resident {
        Key home,work;
        float speed,side;
        unsigned char duty;
    };
    // A personal itinerary survives entry into a building and every
    // change of transport mode. Events live on a priority queue while
    // people are indoors. Only residents in transit need motion updates.
    struct Event {
        int wake;
        Key id,from;
        bool operator>(const Event& b)const{return std::tie(wake,id)>std::tie(b.wake,b.id);}
    };
    struct Person {
        Key id,goal,lane;
        Key last=none,car=none,goalNode=none;
        float s=0,speed=0,target=0,offset=0,gait=0,hold=0,duration=0;
        Action action=Action::Travel;
        Point p{},f{};
        int next=-1;
        bool entered=false,foot=false;
        Concourse::Rider trip{};
    };
    struct Carriage {
        int line,index;
        Service::State state{};
        Key former=none;
        int sitting=0,reserved=0,alighting=0;
    };
    std::priority_queue<Event,std::vector<Event>,std::greater<Event>> indoor;
    std::vector<Resident> residents;
    std::vector<Person> travelling;
    std::vector<Service> lines;
    std::vector<Carriage> wagons;
    std::vector<int> boarding,heads,entrances;
    std::vector<Key> accessible;
    int clock=0;
    static constexpr int bins=65536;
    static constexpr float cell=2.3f;
    static int hash(int x,int y,int z){return int((Key(x)*73856093u ^ Key(y)*19349663u ^ Key(z)*83492791u)&(bins-1));}
    static int zone(float v){return int(std::floor(v/cell));}
    Life(const Network& n,unsigned seed,int begin):net(n),rng{seed},concourse(n),boarding(net.road.size(),-1),heads(bins,-1),entrances(net.out.size(),-100),clock(begin){
        stats.network=net.hash;stats.seed=seed;
        for(Key line=0;line<n.rail.size();++line){
            lines.emplace_back(n,n.rail[line]);
            for(int j=0;j<lines.back().fleet;++j)wagons.push_back({int(line),j});
        }
        stats.rail=wagons.size();
        stats.inhabitants=unsigned(n.homes.lut.back().first);
        const Key visitors=unsigned(n.terminals.size())*1094u;
        travelling.reserve(32000);
        concourse.rank.resize(stats.inhabitants+visitors);
        for(Key id=0;id<stats.inhabitants+visitors;++id){
            Key home=n.homes.select(rng),work=n.jobs.select(rng);
            bool visitor=id>=stats.inhabitants;
            if(visitor)home=n.terminals[rng.index(n.terminals.size())];
            unsigned char type=visitor?2:(rng.u()<.694f?1:0);
            if(type==1)++stats.workers;
            residents.push_back({home,work,bound(1.37f+rng.gauss()*.19f,.8f,1.94f),
                                 bound(.645f+.31f*rng.gauss(),.16f,1.13f),type});
            // Hourly occupancy belongs to a world clock. Morning arrivals
            // peak around shift starts. Day, late and overnight crews have
            // distinct departure windows. Visitors also use the ferry hall.
            float awake;
            if(type==2)awake=rng.u()*5200.f;
            else if(type==1&&rng.u()<.81f){
                float shift=rng.u();
                awake=(shift<.68f?2340.f:shift<.88f?12500.f:22900.f)+1010*rng.gauss();
            }else awake=22000*rng.u();
            indoor.push({begin+step(awake>=0?awake:awake+28500),id,home});
        }
    }
    template<class Book> void keep(Book& b){b(rng,stats,concourse,indoor,travelling,wagons,boarding,entrances,clock);}
    void depart(const Event& event){
        auto& r=residents[event.id];
        Key dest=r.home;
        if(event.from==r.home){
            if(r.duty==2)dest=net.quays[rng.index(net.quays.size())];
            else dest=r.duty==1?r.work:net.leisure.select(rng);
        }else if(event.from==r.work&&rng.u()<.66f)dest=net.leisure.select(rng);
        if(dest==event.from){indoor.push({clock+step(45),event.id,dest});return;}
        Key start=net.plan.areas[event.from].door,goal=net.plan.areas[dest].door;
        if(entrances[start]>clock){
            indoor.push({entrances[start]+int(rng.index(5)),event.id,event.from});
            return;
        }
        entrances[start]=clock+step(.86f+.36f*rng.u());
        auto& t=travelling.emplace_back(Person{event.id,dest,net.to[dest][start]});
        t.goalNode=goal;t.gait=rng.u();
        t.hold=rng.u()*.25f;t.duration=t.hold;
    }
    void arrive(const Person& t){
        ++stats.journeys;
        auto& r=residents[t.id];
        float rest=t.goal==r.home?13070.f+6200*rng.u():t.goal==r.work?6730.f+2270*rng.u():320.f+1200*rng.u();
        if(r.duty==2)rest=128+340*rng.u();
        indoor.push({clock+step(rest),t.id,t.goal});
    }
    void trains(){
        std::fill(boarding.begin(),boarding.end(),-1);
        for(Key i=0;i<wagons.size();++i){
            auto& car=wagons[i];
            car.former=car.state.station;
            auto current=lines[car.line].at(clock*double(tick),car.index,i+1);
            if(car.former!=current.station)car.alighting=0;
            car.state=current;
            if(current.station!=none&&current.dwell>1.3f)boarding[current.exit]=int(i);
        }
    }
    void locate(Person& t,int index){
        auto& w=net.road[t.lane];
        if(w.m==Rail)throw std::runtime_error("Missed station entrance");
        auto& r=residents[t.id];
        float desired=w.lift?0:std::min(w.width*.395f,r.side*(w.concourse?1.32f:1.f));
        float taper=w.lift?0:std::min(1.f,std::min(t.s,w.length-t.s)/1.6f);
        desired*=.25f+.75f*taper;
        if(!t.entered){t.entered=true;t.offset=0;}
        t.offset+=bound(desired-t.offset,-.047f,.047f);
        auto a=net.place(t.lane,t.s,t.offset,t.last,(t.foot?net.foot:net.to)[t.goal][w.b]);
        t.p=a.p;
        Point flat=normal({a.f.x,0,a.f.z});
        if(w.lift)flat={1,0,0};
        t.f=flat;
        if(t.hold>0||w.lift)return;
        int k=hash(zone(t.p.x),zone(t.p.y),zone(t.p.z));
        t.next=heads[k];heads[k]=index;
        accessible.push_back(index);
    }
    // Collision-free speed / headway model with oncoming side preference.
    // Neighbour evaluation uses one position snapshot for the whole tick.
    // No camera coordinate, player join or frame rate changes the solve.
    void desired(int i){
        Person& t=travelling[i];
        const Way& w=net.road[t.lane];
        auto& r=residents[t.id];
        float best=std::min(r.speed,w.limit*1.12f),avoid=0;
        const Point right=side(t.f);
        int px=zone(t.p.x),py=zone(t.p.y),pz=zone(t.p.z);
        int y1=zone(t.p.y-.91f),y2=zone(t.p.y+.91f);
        (void)py;
        for(int z=pz-1;z<=pz+1;++z)for(int x=px-1;x<=px+1;++x)for(int y=y1;y<=y2;++y){
            for(int j=heads[hash(x,y,z)];j!=-1;j=travelling[j].next){
                if(i==j)continue;
                const auto& other=travelling[j];
                Point delta=other.p-t.p;
                if(std::abs(delta.y)>.91f||dot(delta,delta)>5.f)continue;
                ++stats.checks;
                float ahead=dot(delta,t.f),across=dot(delta,right);
                if(ahead<.001f||std::abs(across)>.83f)continue;
                if(other.lane==t.lane&&(other.s<t.s||(other.s==t.s&&other.id<t.id)))continue;
                float same=dot(other.f,t.f);
                if(same<.15f||other.lane!=t.lane){
                    if(same<-.45f)avoid=std::max(avoid,.19f*bound(1.7f-ahead));
                    // Deterministic yielding prevents symmetric deadlock.
                    if(same>-.45f&&t.id<other.id)continue;
                    if(same<-.45f&&std::abs(across)>.31f)continue;
                }
                float depth=.49f*std::sqrt(bound(1-across*across/.31f));
                if(depth<=0)continue;
                float rush=same<-.45f?.38f:other.lane!=t.lane?.51f:0;
                if(ahead<.48f&&other.lane==t.lane&&other.s-t.s<.43f)
                    rush=std::max(rush,std::min(best,.28f+other.speed*.36f));
                best=std::min(best,std::max(rush,(ahead-depth)/.71f));
                if(ahead<.45f)++stats.nearby;
            }
        }
        t.target=best;
        if(avoid>0)t.offset=std::min(t.offset+.066f,w.width*.43f);
    }
    void advance(){
        trains();
        while(!indoor.empty()&&indoor.top().wake<=clock){
            auto e=indoor.top();indoor.pop();depart(e);
        }
        std::fill(heads.begin(),heads.end(),-1);accessible.clear();
        stats.checks=stats.nearby=0;
        for(Key i=0;i<travelling.size();++i){
            auto& t=travelling[i];
            if(t.car!=none)concourse.ride(t,wagons,clock,stats);
            if(t.trip.mode==Concourse::Street)locate(t,int(i));
        }
        for(int i:accessible)desired(i);
        size_t kept=0;
        for(Key i=0;i<travelling.size();++i){
            auto& t=travelling[i];
            auto& w=net.road[t.lane];
            if(t.car==none&&t.trip.mode!=Concourse::Street){
                concourse.transfer(t,wagons,boarding,clock,stats,residents[t.id].speed);
            }else if(t.car==none&&w.m==Walk){
                if(t.hold>0){
                    t.hold-=tick;t.speed=0;
                    if(t.action==Action::Travel)t.action=Action::Wait;
                }else{
                    if(w.lift)t.target=1.98f;
                    t.speed=std::max(0.f,t.speed+bound((t.target-t.speed)*.49f,-.41f,.195f));
                    t.action=t.speed<.085f?Action::Wait:w.lift?Action::Board:
                        (t.id%19==0&&net.plan.areas[t.goal].use!=Use::Garden?Action::Carry:Action::Travel);
                    float d=t.speed*tick;
                    t.s+=d;
                    if(!w.lift)t.gait+=d/bound(.57f+.57f*t.speed,.85f,1.48f);
                    if(t.s>=w.length){
                        if(w.b==t.goalNode){arrive(t);continue;}
                        t.s-=w.length;
                        t.last=t.lane;t.lane=(t.foot?net.foot:net.to)[t.goal][w.b];
                        auto& next=net.road[t.lane];
                        if(next.m==Rail){t.s=0;t.speed=0;}
                        if(w.lift||next.lift)t.hold=.3f+1.5f*rng.u();
                        else if(w.concourse&&net.plan.stops[w.b].role==Role::Platform&&rng.u()<.24f){
                            t.action=(rng.u()<.5f?Action::Inspect:Action::Talk);
                            t.hold=1.5f+6*rng.u();t.speed=0;
                        }
                        if(next.lift&&!t.foot)concourse.enter(t,clock);
                        t.duration=t.hold;
                    }
                }
            }
            if(kept!=i)travelling[kept]=t;
            ++kept;
        }
        travelling.resize(kept);
        stats.walkers=unsigned(travelling.size())-stats.onboard;
        ++clock;
    }
    void append(std::vector<Stamp>& out)const{
        for(auto& t:travelling){
            if(t.car!=none)continue;
            float phase=(t.duration>0&&t.hold>0)?1.f-t.hold/t.duration:0;
            out.push_back(traffic::encode(t.id+1,Kind::Person,t.action,t.p,t.f,t.speed,t.gait,phase,t.lane));
        }
        for(auto& car:wagons)out.push_back(car.state.stamp);
    }
};
}
