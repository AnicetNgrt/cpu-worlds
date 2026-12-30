#pragma once
#include "terminal.hpp"
#include <cstdio>

// Surface feeders and transfer bridges meet the same coordinates as the
// architecture. Vehicle positions are absolute chart metres. Renderers
// receive this sorted stream independently of any one player's view.
namespace peri::metropolis::metro {
using civic::traffic::encode;
inline civic::Point xyz(Point v,double y){return {float(v.x),float(y),float(v.z)};}
struct Fleet {
    // Follow every surveyed edge of the district, including its unequal
    // returns. At a junction the arc touches both lines at r*tan(theta/2).
    // C1 position and velocity survive changes of lane and packet boundary.
    static constexpr double radius=6.,slow=3.12;
    static constexpr int sides=8;
    struct Side {
        Point origin,axis;
        double run,seconds,bend,curve;
        int road;
    };
    Side edges[sides];
    double y,period=0,phase=0,distance=0;
    int fleet;
    explicit Fleet(const CityFabric& town,int i){
        auto& m=town.islands[i];auto& r=town.decks[i];
        if(r.lastStreet-r.firstStreet<sides)throw std::runtime_error("Missing perimeter");
        double turns[sides],cuts[sides],span[sides];
        for(int k=0;k<sides;k++){
            int h=r.firstStreet+k;
            const auto& lane=town.streets[h];
            span[k]=(lane.b-lane.a).length();
            if(span[k]<1.)throw std::runtime_error("Degenerate lane");
            edges[k].axis=(lane.b-lane.a)*(1./span[k]);
            edges[k].road=h;
            if((lane.b-town.streets[r.firstStreet+(k+1)%sides].a).length()>.0001)
                throw std::runtime_error("Disconnected return");
        }
        for(int k=0;k<sides;k++){
            auto a=edges[k].axis,b=edges[(k+1)%sides].axis;
            turns[k]=std::atan2(b.dot(a.right()),a.dot(b));
            if(turns[k]<=0.||turns[k]>plan::tau*.25+.00001)throw std::runtime_error("Concave return");
            cuts[k]=radius*std::tan(.5*turns[k]);
        }
        plan::Draw roll{m.seed^0x9fe529bbe8e4176dull};
        const double cruise=roll.pick(5.2,6.45);
        for(int k=0;k<sides;k++){
            auto& e=edges[k];
            double cut=cuts[(k+sides-1)%sides];
            e.run=span[k]-cut-cuts[k];
            if(e.run<1.)throw std::runtime_error("No straight approach");
            e.origin=town.streets[e.road].a+e.axis*cut;
            e.seconds=e.run/std::min(cruise,.5*(slow+std::sqrt(slow*slow+1.55*e.run)));
            e.bend=turns[k];e.curve=e.bend*radius/slow;
            period+=e.seconds+e.curve;
            distance+=e.run+e.curve*slow;
        }
        fleet=std::clamp(int(period/roll.pick(24.,53.)),2,7);
        phase=period*roll.u();
        y=r.y;
    }
    Stamp at(int deck,int car,double clock)const{
        auto slot=Key(1+8*deck+car);
        const double age=clock+phase+period*car/fleet;
        double t=std::fmod(age,period);
        double travelled=std::floor(age/period)*distance;
        for(int k=0;k<sides;k++){
            auto& a=edges[k];
            if(k<sides-1&&t>=a.seconds+a.curve){
                t-=a.seconds+a.curve;
                travelled+=a.run+a.curve*slow;
                continue;
            }
            Point p,dir=a.axis;double v=slow;
            int street=a.road;
            if(t<a.seconds){
                double u=t/a.seconds;
                double arg=u*plan::tau;
                double s=t*slow+(a.run-slow*a.seconds)*(u-std::sin(arg)/plan::tau);
                p=a.origin+dir*s;
                travelled+=s;
                v+=(a.run/a.seconds-slow)*(1.-std::cos(arg));
            }else{
                double turn=(t-a.seconds)*slow/radius;
                travelled+=a.run+turn*radius;
                dir=a.axis*std::cos(turn)+a.axis.right()*std::sin(turn);
                p=a.origin+a.axis*a.run+(a.axis.right()-dir.right())*radius;
                if(turn>.5*a.bend)street=edges[(k+1)%sides].road;
            }
            const auto code=civic::traffic::variant(slot);
            auto kind=car==0?Kind::Bus:code%6==1?Kind::Freight:Kind::Van;
            const double turns=std::fmod(travelled/(.322*plan::tau),64.);
            return encode(slot,kind,Action::Travel,xyz(p,y+.044),xyz(dir,0.),float(v),float(turns),0,Key(street));
        }
        throw std::runtime_error("No vehicle lane");
    }
};

inline Stamp shuttle(const Link& g,const Service& m,double clock,int car){
    const auto phase=clockAt(g,m,clock);
    int dir=phase.face^car;
    State sample=g.motion.at(phase.time);
    double s=g.stopAt+sample.s;
    if(dir)s=g.run-s;
    double x=g.project(s);
    Point pos=g.start+g.axis*x+g.axis.right()*((car?1.:-1.)*lateral);
    auto slot=Key(1+2*g.id+car);
    const double sign=dir?-1.:1.;
    auto forward=xyz(g.axis*sign,sign*g.grade);
    double occupancy=double(m.vehicles[car].riders.size())/g.places;
    // Direction is travel direction. The optical frame of the car is
    // fixed on its guideway, even when it reverses during the dwell.
    return encode(slot,Kind::Tram,phase.elapsed<g.stopSeconds?Action::Board:Action::Travel,
                  xyz(pos,g.base(x)+.2795),forward,float(sample.v),float(phase.doors),float(occupancy),g.id);
}
inline Stamp pedestrian(const Link& g,const Passage& r,double clock){
    const bool dir=r.path&1;
    const double sign=dir?-1.:1.;
    double t=std::clamp((clock-r.start)/(r.end-r.start),0.,1.);
    double x=g.span*(dir?1.-t:t);
    Point pos=g.start+g.axis*x+g.axis.right()*(sign*(.57+.976*r.lane));
    const double speed=g.run/(r.end-r.start);
    const double stride=std::clamp(.57+.57*speed,.85,1.48);
    double gait=std::fmod(t*g.run/stride+(civic::traffic::variant(r.id)&255)/256.,64.);
    return encode(r.id,Kind::Person,r.id%11==0?Action::Carry:Action::Travel,
        xyz(pos,g.base(x)+.066),xyz(g.axis*sign,sign*g.grade),float(g.run/(r.end-r.start)),float(gait),0,g.id);
}

struct Broadcast {
    std::vector<Fleet> roads;
    std::vector<Stamp> people;
    Census stats;
    explicit Broadcast(const Transit& t,Key seed){
        auto& g=t.graph;
        stats.city=t.code;
        stats.seed=seed;
        stats.inhabitants=g.homes;
        stats.workers=g.jobs;
        stats.network=civic::traffic::variant(unsigned(g.links.size()*65537+g.homes));
        roads.reserve(g.town.decks.size());
        for(unsigned i=0;i<g.town.decks.size();i++){
            roads.emplace_back(g.town,i);
            stats.road+=roads.back().fleet;
        }
        stats.rail=2*g.express;
        people.reserve(50000);
    }
    void sample(const Transit& t,Key sequence){
        auto& g=t.graph;
        stats.sequence=sequence;
        stats.simulation=t.clock;
        stats.localTime=std::fmod(t.epoch+t.clock+8640000.,86400.);
        stats.boardings=Key(t.boards);
        stats.onboard=Key(t.riding);
        stats.journeys=Key(t.journeys);
        stats.stopped=Key(t.queued);
        stats.checks=Key(t.completed);
        people.clear();
        for(auto& [key,v]:t.walking){
            if(t.clock>=v.start)people.push_back(pedestrian(g.links[v.path>>1],v,t.clock));
        }
        stats.walkers=Key(people.size());
        stats.nearby=Key(t.onFoot);
        auto first=people.size();
        for(unsigned i=0;i<roads.size();i++){
            auto& a=roads[i];
            for(int j=0;j<a.fleet;j++)people.push_back(a.at(i,j,t.clock));
        }
        std::sort(people.begin()+first,people.end(),[](auto& a,auto& b){return a.tag<b.tag;});
        for(auto& link:g.links)if(link.rail){
            auto& m=t.links[link.id];
            for(int j=0;j<2;j++)people.push_back(shuttle(link,m,t.clock,j));
        }
        stats.visible=Key(people.size());
        if(stats.visible!=stats.road+stats.rail+stats.walkers||stats.visible>civic::traffic::maxCount)
            throw std::runtime_error("Invalid traffic count");
    }
    void write(std::FILE* out)const{
        struct Header {uint32_t size,sequence;double seconds;};
        static_assert(sizeof(Header)==16);
        Header header{uint32_t(sizeof(Census)+sizeof(Stamp)*people.size()),stats.sequence,(stats.sequence-1)*.5};
        if(std::fwrite(&header,sizeof header,1,out)!=1||std::fwrite(&stats,sizeof stats,1,out)!=1||
           std::fwrite(people.data(),sizeof(Stamp),people.size(),out)!=people.size()||std::fflush(out)!=0)
            throw std::runtime_error("Output closed");
    }
};
}
