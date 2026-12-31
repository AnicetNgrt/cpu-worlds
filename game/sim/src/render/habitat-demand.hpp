#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>

namespace peri::metropolis {
namespace architecture { inline uint32_t choice(uint64_t,uint32_t); }
namespace tenancy {
enum Use:unsigned { cafe,marketHall,medicine,dispatch,repair,survey,domestic,station };

// The same land-use inputs choose a building section and its ground
// floor. All addresses are intrinsic. No dependence on absolute lot
// indices, camera range, world tick, broad-phase crop or previous frames.
struct Demand {
    double residents=0,shift=0,exchange=0,service=0,fill=0;
    double height=0,frontage=0,constrained=0,capital=0,exposed=0;
    int terrain=-1;
    unsigned district=0;
    uint64_t address=0;
    static double sat(double v){return std::clamp(v,0.,1.);}
    static double draw(uint64_t seed,unsigned code){
        return double(architecture::choice(seed,code)>>8u)*(1./16777216.);
    }
    double accent(unsigned k)const{return draw((district+1u)*0x1711744dull,k);}
    double unit(unsigned k)const{return draw(address,k);}
    double activity()const{
        return sat((.27+.79*fill)*(.231+.327*residents+.218*shift+.61*exchange+.268*service));
    }
    static Demand parcel(const Parcel& q){
        Demand r;
        r.address=q.seed;r.district=unsigned(q.style)&127u;r.terrain=q.world;
        r.fill=sat(q.occupancy);
        double diameter=std::sqrt(std::max(.0001,q.width*q.depth));
        r.frontage=sat((q.width-4.)/(q.width+7.6));
        r.height=sat(q.height/(diameter*2.7));
        r.constrained=sat(.49*bool(q.join&3)+.49*(1.-r.frontage)+.31*r.height);
        r.capital=sat(.46*r.fill+.24*r.height+.31*r.accent(83));
        r.exposed=sat((1.-r.constrained)*(.53+.47*r.height)+.11*r.accent(89));
        unsigned kind=q.family&7;
        r.residents=sat((kind==1?.88:kind==0?.51:kind==7?.28:.064)*r.fill+.13*r.frontage);
        r.shift=sat((kind==6||kind==4?.86:kind==5?.65:kind==3?.54:.18)*(.339+.78*r.fill));
        r.service=sat((kind==5||kind==2?.681:kind==6?.479:.162)+.267*r.capital);
        r.exchange=sat((kind==3?.838:kind==0||kind==7?.551:kind==2?.392:.114)+.14*r.fill+.146*bool(q.join&3));
        return r;
    }
    template<class City>
    static Demand publicRealm(const City& c,unsigned deck,int world,unsigned role,double length,double traffic){
        // The elevator terminal is a transfer endpoint outside the
        // district arrays. Its route inherits the inhabited catchment
        // at the far end. Defensive fallback for an unpaired endpoint.
        if(deck>=c.islands.size()||deck>=c.decks.size())return {};
        const auto& d=c.islands[deck];
        if(unsigned(d.ward)>=c.wards.size())return {};
        const auto& w=c.wards[d.ward];
        const auto& bank=c.decks[deck];
        const double pull=1./(1.+(d.p-w.p).length()/(1150.*std::max(.03,w.influence)));
        // Sample the local frontage, not the whole town. Six
        // stratified catchments bound the price of long avenues.
        int lots=bank.first>=0&&bank.last>=bank.first&&unsigned(bank.last)<=c.lots.size()?bank.last-bank.first:0;
        int n=std::min(6,lots);
        Demand r;
        double scale=0.;
        for(int i=0;i<n;++i){
            const auto& p=c.lots[bank.first+((2*i+1)*lots)/(2*n)];
            auto a=parcel(p);
            double f=std::sqrt(p.width*p.depth)*(.271+.729*p.occupancy);
            r.fill+=a.fill*f;r.residents+=a.residents*f;r.shift+=a.shift*f;
            r.exchange+=a.exchange*f;r.service+=a.service*f;r.height+=a.height*f;
            scale+=f;
        }
        if(scale>0.){
            r.fill/=scale;r.residents/=scale;r.shift/=scale;
            r.exchange/=scale;r.service/=scale;r.height/=scale;
        }
        r.district=unsigned(w.style)&127u;
        r.terrain=world;
        r.address=d.seed^(uint64_t(role+1)*0x340a13d7277e833bull);
        r.capital=sat(.416*w.wealth+.28*pull+.171*r.fill);
        r.exchange=sat(.42*r.exchange+.38*traffic+.21*pull+.127*(w.use==3));
        r.shift=sat(.72*r.shift+.14*traffic+.24*(w.use==4||w.use==6));
        r.service=sat(.74*r.service+.17*traffic+.11*(w.use==5));
        r.fill=sat(.647*r.fill+.13*r.capital+.22*traffic);
        r.frontage=length/(length+8.);
        r.exposed=sat(.61+.38*(1.-pull)-.18*r.height);
        r.constrained=1.-r.frontage;
        return r;
    }
    // Weighted zoning with stable, keyed ties. The dominant local
    // activity influences the mix without excluding less common tenants.
    unsigned sample(const double (&weights)[8],unsigned key)const{
        double sum=0.;
        for(double q:weights)sum+=q;
        double t=unit(key)*sum;
        for(unsigned i=0;i<7;i++){
            t-=weights[i];
            if(t<0.)return i;
        }
        return 7;
    }
    unsigned trade(unsigned k)const{
        const double want=activity();
        const double w[8]={
            .078+(residents+.629*exchange)*want,
            .071+.736*residents+.35*want*exchange,
            .054+service*(.597*residents+.36*want),
            .069+shift*(.587+.462*exchange),
            .044+shift*(.914-.413*capital)+.111*exposed,
            .034+service*capital*.779,
            .022+residents*(1.243-.74*exchange),
            .037+exchange*(.338+.442*frontage)
        };
        return sample(w,417+k*1297);
    }
    unsigned envelope(double width,double depth)const{
        const double flank=sat((width-depth)/(width+depth)+.5);
        const double front=frontage,spine=constrained,tall=height;
        const double split=accent(141),bow=accent(147);
        const double weights[8]={
            .021+front*(.36+exchange)*(1.-spine*.71)*(.43+split),
            .034+(.329+service)*(.718+.466*flank)*(.563+.842*capital),
            .036+(.23+service+capital)*tall*(.322+.733*bow),
            .068+(residents+.224)*(.48+spine)*(.282+bow),
            .045+(.123+service+shift)*(.34+.761*tall)*(1.19-.782*flank),
            .06+(.345+shift)*(1.-.49*tall)*(1.33-bow),
            .024+(.126+exchange)*(.34+front)*(1.34-split),
            .024+(.28+service+shift)*(.42+tall)*(1.29-.739*bow)
        };
        return sample(weights,428);
    }
};
}
}
