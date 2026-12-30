#pragma once
#include "city-plan.hpp"
#include <cstdlib>

namespace peri::metropolis::conurbation {
// 1 transit land use, 2 planetary towns, 4 passengers, 8 directional lamps.
// A process builds each plan once. No user or crop can change a lease.
inline unsigned policy(){
    static const unsigned bits=[]{
        auto* p=std::getenv("PERI_SETTLEMENTS");
        return p?unsigned(std::atoi(p)&15):15u;
    }();
    return bits;
}
inline double fraction(double x){return std::clamp(x,0.,1.);}
inline double pitch(int use){return use==1?3.26:use==7?4.08:3.88;}

// The train routes, excavated benches, wharves and parcel addresses are
// immutable. Leaseholders bid for those frontages after the last crossing
// has been routed. Couple jobs, residents and the supply of services via
// a finite trip budget on that exact graph, including awkward interchanges
// and the cost of climbing to a much higher terrace.
template<class Town,class Network>
inline void exchange(Town& town,const Network& line){
    if(!(policy()&1))return;
    struct Catchment {
        double jobs=0,homes=0,shops=0,weight=0;
        double transfers=0,through=0,access=0;
        unsigned style=0;
    };
    struct Link {int a,b;double conductance;};
    const int n=int(town.decks.size());
    std::vector<Catchment> source(n+1),current,flow(n+1);
    std::vector<Link> edges;
    edges.reserve(line.spans.size());
    for(int i=0;i<n;++i){
        const auto& d=town.islands[i];
        const auto& w=town.wards[d.ward];
        auto& m=source[i];
        auto& deck=town.decks[i];
        for(int j=deck.first;j<deck.last;++j){
            auto& lot=town.lots[j];
            double area=lot.width*lot.depth*lot.occupancy;
            double floors=std::min(36.,lot.height/pitch(lot.family));
            static constexpr double domestic[]={.46,.86,.11,.21,.08,.28,.13,.19};
            double people=area*floors/220000.;
            m.homes+=people*domestic[lot.family];
            m.jobs+=people*(1.-domestic[lot.family]);
            m.shops+=area*(lot.family==0||lot.family==3?1.:.28)/47000.;
        }
        m.style=w.style;
        m.transfers=w.use==3?.76:w.use==7?.54:.06;
    }
    source[n]={4.,.16,2.,0.,2.8};
    for(auto& q:line.spans){
        double seconds=13.+q.distance/(q.lane?17.:5.)+.13*std::abs(q.a.y-q.b.y);
        double k=(q.lane?1.:.62)/(1.+seconds/74.);
        edges.push_back({q.a.deck,q.b.deck,k});
        source[q.a.deck].weight+=k;source[q.b.deck].weight+=k;
    }
    current=source;
    // Distributed departures are normalized at the sending stop. Retain
    // short errands, then redistribute the longer tail through neighbours.
    for(int step=0;step<7;++step){
        std::fill(flow.begin(),flow.end(),Catchment{});
        auto trip=[&](int a,int b,double value){
            const auto& out=current[a];
            auto& in=flow[b];
            double weight=value/std::max(.32,source[a].weight);
            in.jobs+=out.jobs*weight;
            in.homes+=out.homes*weight;
            in.shops+=out.shops*weight;
            in.transfers+=out.transfers*weight;
            double trips=(out.jobs*current[b].homes+out.homes*current[b].jobs)*weight;
            in.through+=trips/(.55+out.homes+out.jobs+current[b].jobs+current[b].homes);
        };
        for(auto& e:edges){trip(e.a,e.b,e.conductance);trip(e.b,e.a,e.conductance);}
        for(int i=0;i<=n;++i){
            auto& a=source[i];auto& b=flow[i];auto& c=current[i];
            c.jobs=.25*a.jobs+.75*b.jobs;
            c.homes=.25*a.homes+.75*b.homes;
            c.shops=.35*a.shops+.65*b.shops;
            c.transfers=.26*a.transfers+.74*b.transfers;
            c.through=.37*c.through+.63*b.through;
            c.access=.52*c.jobs+.32*c.homes+.36*c.shops+.84*c.transfers+1.72*c.through;
        }
    }
    // Local maxima acquire a coherent cluster of high-rise leases. Their
    // contractors carry the same palette to adjoining, cheaper side streets.
    std::vector<int> head(n+1);
    for(int i=0;i<=n;i++)head[i]=i;
    for(int pass=0;pass<2;pass++){
        auto prev=head;
        auto extend=[&](int a,int b){
            if(current[prev[b]].access>current[head[a]].access*1.14)head[a]=prev[b];
        };
        for(auto& e:edges){extend(e.a,e.b);extend(e.b,e.a);}
    }
    town.floors=0.;
    for(int i=0;i<n;i++){
        auto& deck=town.decks[i];
        const auto& d=town.islands[i];
        const auto& w=town.wards[d.ward];
        auto& m=current[i];
        auto& hub=current[head[i]];
        double traffic=m.access/(2.81+m.access);
        double focus=m.access/(.6+hub.access);
        double employment=m.jobs/(.1+m.jobs+m.homes);
        double demand=fraction(.62*traffic+.28*focus+.21*w.wealth-.135);
        double service=fraction((m.transfers+.71*m.through)/(1.31+m.shops));
        const auto& junction=town.streets[deck.firstStreet+8];
        const auto& trunk=town.streets[deck.firstStreet+9];
        plan::Point cross=d.p+d.e*((junction.a-d.p).dot(d.e))+
                            d.e.right()*((trunk.a-d.p).dot(d.e.right()));
        double radius=72.+160.*traffic;
        int localStyle=source[head[i]].style;
        for(int j=deck.first;j<deck.last;++j){
            auto& q=town.lots[j];
            auto next=plan::Draw{q.seed^0x15df53c2b3cd976bull};
            auto at=plan::Point{q.p.x,q.p.z};
            double near=radius/(radius+(at-cross).length());
            double rent=demand*(.77+.69*near)+.12*service;
            double base=q.height;
            if(!q.join&&q.family!=7){
                double trade=next.u();
                if(trade<service*.39&&near>.55)q.family=3;
                else if(trade<.12+.32*employment&&q.family!=5&&q.family!=6)
                    q.family=employment>.60?1:0;
                if(q.width>52.&&q.depth>53.&&near>.5&&rent>.71&&next.u()<.28*rent)
                    q.family=7;
            }
            if(!q.join&&next.u()<traffic*.42)q.style=localStyle;
            q.world=town.id;
            double h=pitch(q.family);
            double scale=std::sqrt(q.width*q.depth);
            // Do not turn every interchange into a skyscraper. Several
            // medium spires occupy the shoulders of a much larger crown.
            double mass=base*(.53+1.33*rent);
            if(q.family==7){
                double major=std::max(base,scale*(.64+2.55*rent));
                mass=major*(.48+rent+focus*focus*.63);
            }
            if(q.family==6||q.family==4)mass*=.83;
            double ratio=q.family==7?6.89:q.family==2||q.family==3?2.54:2.31;
            double cap=std::min(1210.,scale*ratio);
            q.height=h*std::max(2.,std::floor(std::min(mass,cap)/h+.001));
            q.occupancy=std::clamp(.24+.44*rent+.32*q.occupancy,.32,.985);
            town.floors+=q.width*q.depth*q.height/h;
        }
        for(int j=deck.first+1;j<deck.last;j++){
            auto& a=town.lots[j-1];auto& b=town.lots[j];
            if(!a.join||!b.join||a.yaw!=b.yaw)continue;
            auto& l=a.datum<b.datum?a:b;
            auto& r=a.datum<b.datum?b:a;
            if(!(l.join&2)||!(r.join&1)||std::abs(r.datum-l.datum-.5*(r.width+l.width))>.00001)continue;
            l.east=r.west=float(.72*std::min(l.height,r.height));
        }
    }
}
}
