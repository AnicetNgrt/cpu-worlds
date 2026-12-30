#pragma once
#include "habitat-crosswalk.hpp"
#include "city-shore.hpp"
namespace peri::metropolis::kerbside {
// Each of the three upper hull sections has a known centre in the
// island survey. Store the section centre, actual avenue offsets and
// unit-normal coefficients of the two unequal classes of corner cut.
struct MarketGrid {
    static constexpr unsigned record=13,capacity=32768/3;
    std::vector<float> rows;
    explicit MarketGrid(const CityFabric& town){
        size_t count=std::min<size_t>(capacity,town.islands.size());
        rows.resize(count*3*record);
        for(unsigned n=0;n<count;++n){
            const auto& m=town.islands[n];
            const auto& d=town.decks[n];
            const auto& w=town.wards[m.ward];
            double pivot=(town.streets[d.firstStreet+8].a-m.p).dot(m.e);
            double axis=(town.streets[d.firstStreet+9].a-m.p).dot(m.e.right());
            const double limits[]={-m.z+.23,-m.z+m.turn()-.26,m.z-m.turn()+.26,m.z-.23};
            auto side=[&](double k){return .5*(m.walkway(k,1)-m.walkway(k,-1));};
            for(unsigned j=0;j<3;++j){
                auto* out=rows.data()+record*(3*n+j);
                double l=limits[j],r=limits[j+1];
                double x=.5*(side(l)+side(r)),z=.5*(l+r);
                out[0]=float(x);
                out[1]=float(x-pivot);
                out[2]=float(z-axis);
                out[3]=float(std::clamp(w.wealth,.1,1.9));
                out[4]=float(m.ward);
                out[5]=float(z);
                out[6]=float(m.x+m.ledge);
                out[7]=float(m.z);
                out[8]=float(m.turn()-.26);
                for(int side:{-1,1}){
                    double slope=m.bow(side)/m.turn();
                    auto* cut=out+(side<0?9:11);
                    cut[0]=float(slope);
                    cut[1]=float(1./std::sqrt(1.+slope*slope));
                }
            }
        }
    }
    static const MarketGrid& table(bool coast){
        if(coast){static const MarketGrid port(fabric(0));return port;}
        static const MarketGrid caldera(fabric(2));return caldera;
    }
};
// A dry berth follows the actual deck above the foreshore. Chord
// ends share a survey station. Interpolate the inward direction
// between stations as well as the edge so a bevel cannot pop at a turn.
struct Landing {
    F midX,midZ,start,thickness,fore,aft,left0,left1,right0,right1;
    F riseL,riseR,runL,runR,region,wealth;
    template<class Margin> static auto margin(const Margin& q,unsigned k,int)
        -> decltype(double(q.terrace[k])){return q.terrace[k];}
    template<class Margin> static double margin(const Margin& q,unsigned k,long){
        return (k?q.right:q.left)-1.;
    }
    template<class Margin> static double side(const Margin& q,unsigned k){return margin(q,k,0);}
    template<class Setter> static void fill(unsigned i,unsigned j,Setter set){
        const auto& banks=land::foreshore(0).banks;
        const auto& city=fabric(0);
        const auto& bank=banks[i];
        const auto& q=bank.edge;
        auto tangent=[&](unsigned m,unsigned k){
            const auto& l=q[m>0?m-1:0];
            const auto& r=q[std::min(m+1,unsigned(bank.count-1))];
            double d=(side(r,k)-side(l,k))/(r.z-l.z);
            return 1./std::sqrt(1.+d*d);
        };
        const auto& a=q[j];const auto& b=q[j+1];
        double l0=side(a,0),r0=side(a,1),l1=side(b,0),r1=side(b,1);
        set(&Landing::midX,.25*(r0+r1-l0-l1));
        set(&Landing::midZ,.5*(a.z+b.z));
        // Quantize both stations once. A very short chord between
        // broad banks amplifies any difference in endpoint rounding.
        set(&Landing::start,float(a.z));
        set(&Landing::thickness,1./double(float(b.z)-float(a.z)));
        set(&Landing::fore,q[0].z);set(&Landing::aft,q[bank.count-1].z);
        set(&Landing::left0,l0);set(&Landing::left1,l1);
        set(&Landing::right0,r0);set(&Landing::right1,r1);
        set(&Landing::riseL,tangent(j,0));set(&Landing::runL,tangent(j+1,0));
        set(&Landing::riseR,tangent(j,1));set(&Landing::runR,tangent(j+1,1));
        int k=city.islands[i].ward;
        set(&Landing::region,k);
        set(&Landing::wealth,std::clamp(city.wards[k].wealth,.1,1.9));
    }
    Landing(F island,F interval,decltype(F(0)<F(1)) valid){
        const auto& banks=land::foreshore(0).banks;
        unsigned capacity=unsigned(banks.size());
        auto site=[&](float i){return std::min(capacity-1,unsigned(i));};
        auto knot=[&](unsigned i,float j){return std::min(unsigned(banks[i].count-2),unsigned(j));};
        unsigned lead=0;
        F live=mask(1.f,valid);
        while(live.v[lead]<.5f)lead++;
        unsigned a=site(island.v[lead]),b=knot(a,interval.v[lead]);
        if(all((live<.5f)|((absF(island-float(a))<.5f)&(absF(interval-float(b))<.5f)))){
            fill(a,b,[&](F Landing::*p,double x){this->*p=F(float(x));});
        }else for(unsigned lane=0;lane<sizeof(F)/4;lane++){
            unsigned i=live.v[lane]>.5f?site(island.v[lane]):a;
            unsigned j=live.v[lane]>.5f?knot(i,interval.v[lane]):b;
            fill(i,j,[&](F Landing::*p,double v){(this->*p).v[lane]=float(v);});
        }
    }
    F distance(F x,F z)const{
        F t=sat((z-start)*thickness);
        F left=(x+mix(left0,left1,t))*mix(riseL,runL,t);
        F right=(mix(right0,right1,t)-x)*mix(riseR,runR,t);
        return lo(lo(left,right),lo(z-fore,aft-z));
    }
};

// A yard is laid out with the street, before its buildings are
// erected. Project the registered lots into their own horizontal
// survey. This also handles a rotated parcel off the main quay.
struct Courts {
    struct Boundary {float x,z,c,s,w,d;};
    std::vector<unsigned> first;
    std::vector<Boundary> faces;
    explicit Courts(bool coast,bool low){
        const auto& town=fabric(coast?0:2);
        const auto* belt=low?&land::foreshore(0):nullptr;
        const auto& lots=low?belt->lots:town.lots;
        faces.reserve(lots.size());
        first.resize(town.islands.size()+1);
        for(unsigned n=0;n<town.islands.size();n++){
            const auto& m=town.islands[n];
            unsigned a=low?belt->first[n]+1:unsigned(town.decks[n].first);
            unsigned b=low?belt->first[n+1]:unsigned(town.decks[n].last);
            plan::Point pivot=m.p;
            if(low&&a<b)pivot={lots[a-1].p.x,lots[a-1].p.z};
            for(unsigned k=a;k<b;k++){
                const auto& q=lots[k];
                auto p=plan::Point{q.p.x,q.p.z}-pivot;
                auto u=plan::direction(-q.yaw),v=m.e.right();
                faces.push_back({float(p.dot(m.e)),float(p.dot(v)),
                                 float(u.dot(m.e)),float(u.dot(v)),
                                 float(.5*q.width),float(.5*q.depth)});
            }
            first[n+1]=unsigned(faces.size());
        }
    }
    static const Courts& table(bool coast,bool low){
        if(low){static const Courts berm(true,true);return berm;}
        if(coast){static const Courts towpath(true,false);return towpath;}
        static const Courts apron(false,false);return apron;
    }
    // Nearest Euclidean offset rounds each corner. Where two
    // entrances run together, they share one continuous footway.
    F distance(unsigned i,F x,F z)const{
        F r=10000.f;
        for(unsigned k=first[i];k<first[i+1];k++){
            const auto& p=faces[k];
            F dx=x-p.x,dz=z-p.z;
            F u=hi(0.f,absF(dx*p.c+dz*p.s)-p.w);
            F v=hi(0.f,absF(dz*p.c-dx*p.s)-p.d);
            r=lo(r,sq(u)+sq(v));
        }
        return sqrtF(r);
    }
    __attribute__((noinline)) static F setback(bool coast,F group,F x,F z){
        float label=group.v[0];
        if(label>=0.f&&all(absF(group-label)<.5f)){
            unsigned site=unsigned(label)&32767u;
            const auto& lots=table(coast,label>=32768.f);
            if(site+1<lots.first.size())return lots.distance(site,x,z);
        }
        F nearest=1000.f;
        auto left=group>-.5f;
        while(any(left)){
            F active=mask(1.f,left);
            unsigned lead=0;
            while(active.v[lead]<.5f)lead++;
            float mark=group.v[lead];
            bool low=mark>=32768.f;
            const auto& parcels=table(coast,low);
            unsigned id=unsigned(mark)&32767u;
            auto same=absF(group-mark)<.5f;
            if(id+1<parcels.first.size())
                nearest=sel(same,parcels.distance(id,x,z),nearest);
            left=left&(absF(group-mark)>.5f);
        }
        return nearest;
    }
};

struct MarketWay {
    static constexpr unsigned record=MarketGrid::record;
    F precinct=-1.f;
    F u,v,x,z,shore=1000.f,enabled=0.f,demand=1.f,ward;
    MarketWay(bool coast,F address,F style,F bank,F a,F b,F phase,F across):
            u(a),v(b),x(a+phase),z(b+across),ward(bank){
        // Half steps name the chart of an actual island section.
        // Detached terraces only carry their local bedding datum.
        if(!(streets()&2))return;
        if(coast){
            auto banked=(address-floorF(address)>.25f)&(bank>.5f);
            if(any(banked)){
                F island=mask(floorF(address)-style*32768.f,banked);
                precinct=sel(banked,island+32768.f,precinct);
                Landing dry(island,mask(across*512.f,banked),banked);
                x=sel(banked,a+dry.midX,x);z=sel(banked,b+dry.midZ,z);
                shore=sel(banked,dry.distance(x,z),shore);
                ward=sel(banked,dry.region,ward);
                demand=sel(banked,dry.wealth,demand);
            }
        }
        auto indexed=(address-floorF(address)>.25f)&(bank<.5f);
        if(!any(indexed))return;
        const auto& grid=MarketGrid::table(coast).rows;
        F slot=lo(float(grid.size()/record-1),mask(floorF(address)-style*32768.f,indexed));
        precinct=sel(indexed,floorF(slot*(1.f/3.f)),precinct);
        float first=slot.v[0];
        auto survey=[&](auto value){
            x=sel(indexed,a+value(0),x);
            z=sel(indexed,b+value(5),z);
            u=a+value(1);v=b+value(2);
            demand=sel(indexed,value(3),demand);
            ward=sel(indexed,value(4),ward);
            enabled=mask(1.f,indexed);
            // The half planes below describe both straight sides,
            // both ends and the four unequal chamfers in the yard plan.
            // Distance measured normal to each cut has a uniform pitch
            // through a turn. Inactive lands do not acquire a coastline.
            F dx=value(6)-absF(x),dz=value(7)-absF(z);
            F r=value(8)-dz;
            F left=(value(6)+x-r*value(9))*value(10);
            F right=(value(6)-x-r*value(11))*value(12);
            shore=sel(indexed,lo(lo(dx,dz),lo(left,right)),shore);
        };
        if(all(absF(slot-first)<.25f)){
            const auto* row=grid.data()+record*unsigned(first);
            survey([&](unsigned j){return F(row[j]);});
        }else{
            I at=muli(toI(slot),record);
            survey([&](unsigned j){return Crossings::fetch(grid.data()+j,at);});
        }
    }

    void thresholds(F dx,F dz,F width,V oxide,V cream,V& stone)const{
        if(!any(enabled>.5f))return;
        // The shop fronts stand behind 19 m and 17 m surveyed roads.
        // A common walkway starts between each full pavement and the
        // first display. An offset circle rounds the sheltered corner.
        F r=2.04f+.57f*demand;
        F x=hi(0.f,r+10.163f-absF(u)),z=hi(0.f,r+9.163f-absF(v));
        F a=sqrtF(sq(x)+sq(z));
        F d=absF(a-r);
        if(!any(d<1.17f+width))return;
        F span=hi(.00037f,(x*dx+z*dz)/hi(.013f,a));
        F place=1.f-Inlay::positive(d-.493f,span);
        F at=Inlay::stripe(d-.449f,.119f,span);
        F edge=Inlay::stripe(d-.619f,.041f,span);
        F pulse=Inlay::repeat(a,.129f,.012f,span);
        V path=mix(cream,oxide,.291f+.213f*pulse);
        stone=mix(stone,path,.518f*place*enabled);
        stone=mix(stone,oxide*.713f,hi(.819f*at,.913f*edge)*enabled);
    }
};
}
