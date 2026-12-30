#pragma once
#include "habitat-planting.hpp"

// Included after Booth in habitat-stalls.hpp. The same address grammar
// serves doors in ordinary parcels, public markets and bridge landings.
namespace peri::metropolis::tenancy {

// Reserve space *before* generating the building above. The rear plane
// is a property of the lot. The street never moves as the page refines.
inline double frontageDepth(const Parcel& lot,const Demand& need){
    if(!(places()&1)||lot.width<6.4||lot.height<5.8||lot.depth<5.6)return 0.;
    return std::min(.27*lot.depth,3.29+1.51*(.61*need.exchange+.39*need.unit(412)));
}
struct Plinth {
    double l,r,back,street,base;
};
inline Plinth plinthBounds(const Parcel& q,const Demand& need){
    double x=.5*q.width,z=.5*q.depth;
    double clear=std::min(2.72,.16*x);
    auto depth=[&](unsigned side){
        return (q.join&side)?0.:clear*(.71+.29*need.unit(27803+side));
    };
    return {-x+depth(1),x-depth(2),-.94*z,z-frontageDepth(q,need),
            std::min(.48*q.height,4.4+1.6*need.exchange)};
}

struct ShopLot {
    double x,w,d,h,setback;
    unsigned key,use;
    bool court;
};
template<class Emit> inline void shopLots(const Parcel& q,const Demand& need,Emit emit){
    double depth=frontageDepth(q,need);
    if(depth<=0.)return;
    const double active=need.activity();
    // Public doors have a roughly metre-wide clear path even on a
    // service lane. Material handling requires broader parcel divisions.
    double pitch=6.1+2.42*(1.-active)+2.87*need.shift+2.29*need.accent(178);
    double width=q.width-.096;
    int count=std::clamp(int(width/pitch+need.unit(402)),1,std::clamp(int(width/5.07),1,19));
    double sum=0.;
    auto weight=[&](int i){return .67+.62*need.unit(7419+i);};
    for(int i=0;i<count;++i)sum+=weight(i);
    // Keep an entry to the stair or pressure core. Let the commercial
    // uses on either side cluster around one such door per block.
    int hall=int(need.unit(117)*count);
    unsigned entrance=q.family==1?domestic:q.family==4||q.family==6?dispatch:
                      q.family==5?survey:q.family==2?medicine:station;
    unsigned last=~0u;
    double start=-.5*width;
    double high=std::min(q.height*.48,4.4+1.6*need.exchange);
    for(int i=0;i<count;++i){
        // Only the width in excess of the minimum entry can vary.
        double w=3.35+weight(i)*(width-3.35*count)/sum;
        unsigned key=707+27*i;
        double x=start+.5*w;
        start+=w;
        bool court=count>=3&&i!=hall&&last!=8&&w>4.6&&
            need.unit(key+1)<.083+.207*(1.-active)+.12*need.residents;
        unsigned use=need.trade(key);
        if(i==hall&&count>1)use=entrance;
        if(!court&&i!=hall){
            auto repeated=[&](){return use==last||(i+1==hall&&use==entrance);};
            if(repeated())use=need.trade(key+893);
            if(repeated())use=(use+1u+unsigned(need.unit(key+892)*7.))%8u;
            while(repeated())use=(use+1u)%8u;
        }
        last=court?8:use;
        double h=std::min(high-.04,3.26+.73*need.capital+.51*need.unit(key+2));
        double set=std::min(.34*depth,.14+1.24*need.unit(key+3)*need.unit(key+4));
        emit(ShopLot{x,w-.018,depth-set,h,set,key,use,court});
    }
}

// Separate public furniture from the crowd. Kiosks and their clientele
// share exactly the same street slots, including the handedness of +Z.
struct Kiosk {
    enum Type { open,repairBay,seat };
    Axes frame;
    double x,w,d,h;
    unsigned key,use;
    Type mode;
    bool plants;
};
template<class Emit>
inline void avenueLots(const Axes& base,const Parcel& q,double x,double length,
                       double available,double grade,int sign,double curb,const Demand& need,
                       Emit emit){
    if(!(places()&2)||length<5.4)return;
    const double d=std::min(1.81,available-(available>4.36?3.29:2.99));
    if(d<.78)return;
    const unsigned id=unsigned(std::max(0.,(x+.5*q.width)*5.))+(sign>0?81191:971);
    auto pick=[&](unsigned i){return architecture::choice(q.seed^need.address,id+i);};
    int n=std::clamp(int(length*(.69+need.activity())/22.+.77),1,8);
    double pitch=length/n;
    for(int j=0;j<n;j++){
        double u=x+pitch*((j+.35+.3*((pick(871+j)>>8)/16777216.))-.5*n);
        auto face=base.shift({u,grade,sign*(curb+available-d-.012)}).yaw(sign>0?pi:0.);
        unsigned use=need.trade(id+450+j);
        unsigned key=id+j;
        double w=std::min(.55*pitch,4.2+3.2*need.unit(key+17));
        double h=3.12+.92*need.unit(key+23);
        bool show=w>=3.29&&d>1.3&&need.unit(key+24)<.329+.693*need.activity();
        if(show&&pitch>8.16){
            // A whole concession includes its public counter and both
            // returns. The open gaps remain free at both ends.
            u=x+pitch*((j+.425+.15*((pick(871+j)>>8)/16777216.))-.5*n);
            w=std::min(.763*pitch,10.17+6.84*need.unit(key+17));
            face=base.shift({u,grade,sign*(curb+available-d-.012)}).yaw(sign>0?pi:0.);
        }
        bool service=!show&&(use==repair||use==medicine||use==dispatch);
        bool plants=!show&&!service&&need.terrain==0&&need.unit(key+10)<.39;
        if(service)h=1.91+1.31*need.unit(key+31);
        if(!show&&!service)w=std::min(w,4.34);
        emit(Kiosk{face,u,w,d,h,key,use,show?Kiosk::open:service?Kiosk::repairBay:Kiosk::seat,plants});
    }
}
template<class Visitor>
inline void customers(const Parcel& q,double x,double length,double available,double grade,
                      int sign,double curb,bool avenue,const Demand& need,Visitor visitor){
    if(!avenue||q.detail<2)return;
    auto base=Axes{q.p}.yaw(q.yaw);
    avenueLots(base,q,x,length,available,grade,sign,curb,need,[&](const Kiosk& site){
        if(site.plants||need.unit(site.key+940)>.231+.696*need.activity())return;
        if(site.mode==Kiosk::seat&&site.w<2.1)return;
        if(site.mode!=Kiosk::seat&&available<4.36)return;
        const double yaw=q.yaw+(sign>0?pi:0.);
        bool seated=site.mode==Kiosk::seat;
        double slot=need.unit(site.key+941);
        double offset=seated?Booth::benchAxis(site.w,int(slot*Booth::benchCount(site.w))):
                               site.w*(slot-.5)*.381;
        // Front face of the retail strip is at least 3.278 m from the
        // kerb. Preserve the 0.45 m stance on all four sides.
        Pt at=site.frame.at({offset,0.,seated?-.419*site.d:.46});
        unsigned seed=architecture::choice(q.seed^need.address,site.key+1921);
        visitor(at,seated?yaw:yaw+pi,seed,site.use,seated?Booth::benchTop:0.);
    });
}
}
#include "habitat-shoprooms.hpp"
