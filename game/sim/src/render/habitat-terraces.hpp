#pragma once
#include "habitat-demand.hpp"

// A survey in parcel metres, shared by the occupied building and its
// visitors. The front garden takes a real slice of the building site.
// The rear wings end at the back of that slice. The shallowest room is
// dimensioned from a pedestrian and a double file of walking space.
namespace peri::yard::planting {
using metropolis::Parcel;
using metropolis::tenancy::Demand;

struct Landing {
    double x,y,w,end,top,under;
    double path,walk,bed,lip,rise;
    double gap,open;
    unsigned key;
    unsigned activity;
    // The front bed grows out of one side of the terrace. Walkers have
    // a continuous clear way behind it. The cut in front of the bench
    // is a lookout, where the guard returns and joins the planting rim.
    double riseSeat()const{return activity==0?.447:0.;}
    double aisle()const{return y+.008;}
    double front()const{return path+.5*walk;}
    double bank()const{return front()+.15;}
    double gardenX(double hand)const{return x+hand*.5*open;}
    double gardenRadius()const{return w-.5*open-.178;}
    double reach()const{return .5*(lip-bank());}
};

struct Survey {
    double setback,back,grade,side,channel,water,air;
    unsigned count;
    Landing floor[3];

    static bool enabled(){
        static const bool active=[](){
            const char* e=std::getenv("PERI_SECTIONS");
            const char* g=std::getenv("PERI_GARDEN_SECTION");
            return (!e||std::atoi(e))&&(!g||std::atoi(g)>0);
        }();
        return active;
    }
    static bool possible(const Parcel& q){
        return q.family>=0&&q.family<8&&q.height>10.9&&q.width>=12.4&&q.depth>=13.3&&enabled();
    }
    static Survey lay(const Parcel& q,const Demand& use){
        Survey s{};
        auto u=[&](unsigned index){return use.unit(40151u+index);};
        // Residential catchment and local maintenance support determine
        // the size of the community garden. Mines favour smaller sealed
        // galleries, research and public rooms retain more daylight.
        double provision=.213+.288*use.residents+.176*use.service+.192*use.exchange+
                         .224*use.accent(331)+.082*use.capital+.057*(q.world>0);
        if(u(0)>provision)return s;
        s.grade=std::min(.48*q.height,4.4+1.6*use.exchange);
        double h=q.height-s.grade;
        if(h<6.56)return s;
        s.water=std::clamp(.19+.293*use.residents+.237*use.service+.31*use.accent(336)+
                           .16*u(1)+.094*use.capital-.125*use.exposed,.08,.98);
        s.air=use.exposed;
        s.side=u(2)<.5?-1.:1.;
        s.setback=std::min(q.depth*(.253+.131*u(3)),5.66+.221*q.depth*(.492+.48*s.water));
        s.setback=std::clamp(s.setback,4.91,13.85);
        s.back=.5*q.depth-s.setback;
        double X=.5*q.width;
        double room=std::min(X-std::min(2.72,.16*X)-.12,24.5);
        // Keep one service shaft under all transfer rooms. Its mouth
        // opens through a short weather lobby at the inner edge.
        double centre=(2*u(4)-1.)*(X-room-.59);
        double drift=.116+.151*u(5);
        double pace=std::min(79.,20.2+20.4*use.accent(339)+11.6*u(7));
        s.count=std::clamp(int(1.+(h-10.)/pace+.67*u(8)),1,3);
        double peak=h*(.647+.224*u(9));
        // Even a long shaft often serves its neighbourhood a few
        // storeys above the market, before the next sky lobby.
        double low=use.exchange>.37||u(12)<.69?8.21+15.37*u(13):41.68+18.47*u(14);
        double first=std::min({h-3.57,2.88+h*(.131+.271*u(10)),s.count>1?peak*.39:18.43,low});
        while(s.count>1&&peak-first<(s.count-1)*10.18)--s.count;
        s.channel=centre+s.side*.247*room;
        double prev=0;
        for(unsigned j=0;j<s.count;++j){
            auto& p=s.floor[j];
            unsigned k=120+31*j;
            double f=s.count>1?double(j)/(s.count-1):0.;
            if(j==1&&s.count==3)f+=.105*(u(k+4)-.5);
            double off=(j%2?1.:-1.)*drift*(.49+.51*u(k));
            p.x=centre+off*room*s.side;
            p.w=std::min(room*(1.-std::abs(off)),std::max(3.83,room*(.723+.23*u(k+1)-f*.139)));
            p.y=s.grade+(1.-f)*first+f*peak;
            p.top=std::min(q.height-.107,p.y+3.46+.47*s.setback+4.7*s.water+1.38*u(k+2));
            p.under=j?p.y-std::min(17.16,(.271+.213*u(k+10))*(p.y-prev)):s.grade-.091;
            if(j)s.floor[j-1].top=std::min(s.floor[j-1].top,p.under-.431);
            prev=p.y;
            p.end=s.back+std::max(4.44,s.setback*(.814+.059*u(k+3)-.067*f));
            p.walk=std::clamp(.837+.179*s.setback+.287*u(k+5),1.69,2.51);
            p.path=s.back+.833+.5*p.walk;
            p.lip=p.end-(q.world>0?.26:.129);
            p.bed=std::min(.36+.175*(p.lip-p.bank()),.964);
            p.rise=std::min(.63*(p.y-p.under),.748+.384*s.setback*(.417+.567*u(k+6)));
            p.gap=std::min(1.64,.177*p.w);
            p.open=std::clamp(p.w*(.426+.348*u(k+7)),1.64,6.7);
            p.key=metropolis::architecture::choice(q.seed,45156+j);
            p.activity=p.w>4.5&&u(k+8)<.437?2:u(k+9)<.61?1:0;
            if(p.lip-p.front()<1.47&&p.activity==0)p.activity=1;
        }
        return s;
    }
    // A worker sees a parcel repeatedly during the sun pass, camera
    // pass and every frame of pedestrian motion. Cache only the survey.
    // Neither a camera nor a transient population enters the key.
    static const Survey& get(const Parcel& q,const Demand* known=nullptr){
        struct Slot {
            uint64_t seed;
            double w,d,h,fill;
            int family,style,world,join;
            Survey plan;
        };
        static thread_local Slot bank[128]{};
        auto& v=bank[metropolis::architecture::choice(q.seed,40150)&127];
        if(v.seed!=q.seed||v.w!=q.width||v.d!=q.depth||v.h!=q.height||v.fill!=q.occupancy||
           v.family!=q.family||v.style!=q.style||v.world!=q.world||v.join!=q.join){
            v={q.seed,q.width,q.depth,q.height,q.occupancy,q.family,q.style,q.world,q.join,
               lay(q,known?*known:Demand::parcel(q))};
        }
        return v.plan;
    }
};

template<class Visit>
inline void terraceLife(const Parcel& q,Visit visit){
    if(!Survey::possible(q))return;
    const auto& s=Survey::get(q);
    if(!s.count)return;
    const auto a=Axes{q.p}.yaw(q.yaw);
    for(unsigned j=0;j<s.count;++j){
        const auto& p=s.floor[j];
        unsigned kind=p.activity;
        double x=p.x,z=p.path,width=2.*(p.w-.433),depth=p.walk;
        if(kind==0){
            x-=s.side*(p.w-.5*p.open);
            z=p.front()+.376;
            width=std::min(2.7,p.open-.32);
            depth=1.13;
        }
        visit(a.at({x,p.aisle(),z}),q.yaw,p.key,width,depth,kind,p.riseSeat());
    }
}
}
