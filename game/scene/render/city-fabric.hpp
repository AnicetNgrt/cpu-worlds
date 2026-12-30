#pragma once
#include "parts.hpp"
#include "city-plan.hpp"
#include "city-corridors.hpp"
#include "city-exchange.hpp"
#include "city-grades.hpp"
#include "habitat-parcel.hpp"
#include "spindle-state.hpp"
#include <stdexcept>

namespace peri::metropolis {
struct Deck {
    double y,low,high,edge;
    int first,last;
    uint32_t firstStreet,lastStreet;
};
struct Street {
    plan::Point a,b;
    double width;
    int deck;
    bool main;
};
struct CityFabric:plan::Plan {
    plan::Routes network;
    std::vector<Parcel> lots;
    std::vector<Deck> decks;
    std::vector<Street> streets;
    double built=0.,land=0.,floors=0.;
    IN_TOWN explicit CityFabric(int body)
#ifdef PART_TOWN
    :Plan(body){
        if(body!=0&&body!=2)throw std::invalid_argument("No tether on this world");
        if(id&&islands.size()!=std::size(plan::foundations))throw std::runtime_error("Run the Cinder foundation survey");
        lots.reserve(128000);decks.reserve(islands.size());streets.reserve(islands.size()*7);
        for(int i=0;i<int(islands.size());i++)make(i);
        network=plan::Routes(*this);
        conurbation::exchange(*this,network);
    }
#else
    ;
#endif
    void make(int i){
        const auto& d=islands[i];
        const auto& w=wards[d.ward];
        plan::Draw r{d.seed};
        double hi,lo;
        if(!id){
            // A hull is level across its own deck. The world tangent plane
            // would miss sea level by 45 m at 30 km. Bound both corners.
            hi=-1.e6;lo=1.e6;
            for(int j:{-1,1})for(int k:{-1,1}){
                const auto p=d.world(j*d.x,k*d.z);
                double h=std::sqrt(spindle::sea*spindle::sea-p.dot(p))-spindle::sea;
                hi=std::max(hi,h);lo=std::min(lo,h);
            }
        }else{
            auto& g=plan::foundations[i];
            if(std::abs(d.p.x-g.east)>.51||std::abs(d.p.z-g.south)>.51)
                throw std::runtime_error("Cinder plan differs from civil survey");
            hi=.1*g.high;lo=.1*g.low;
        }
        // Cut the bench only once, before the occupied frontage is grown.
        // On the water the raised freeboard follows the exposed outer dikes.
        // Lunar foundations are high where the actual excavation is deeper.
        double exposure=id?std::min(1.,(hi-lo)/73.):std::clamp((std::abs(d.p.dot(plan::direction(.52).right()))-7200.)/3610.,0.,1.);
        const bool crest=(w.use==7||w.use==3);
        double y=hi+(id?6.8:11.2)+exposure*(id?6.:13.)+(crest?4.:0.)+r.pick(0.,2.8);
        double edge=r.pick(11.5,17.2);
        Deck deck{y,lo,hi,edge,int(lots.size()),0,uint32_t(streets.size()),0};
        const double x=d.x-edge,z=d.z-edge;
        auto lane=[&](plan::Point a,plan::Point b,double width,bool main=false){
            streets.push_back({d.world(a.x,a.z),d.world(b.x,b.z),width,i,main});
        };
        // Offset all edges inwards by the same normal distance. On the
        // clipped return, subtract the tangent of half the corner angle.
        auto shoulder=[&](int side){
            double s=d.bow(side)/d.turn();
            return d.z-d.turn()-edge*s/(std::sqrt(1.+s*s)+1.);
        };
        double west=d.limit(z,-1,edge),east=d.limit(z,1,edge);
        double a=shoulder(-1),b=shoulder(1);
        plan::Point ring[8]={{-west,-z},{east,-z},{x,-b},{x,b},{east,z},{-west,z},{-x,a},{-x,-a}};
        for(int j=0;j<8;j++)lane(ring[j],ring[(j+1)&7],9.2);
        // The arrival corridors slot through the uncut portion of the prow.
        // The cross street winds with the tide or the contour tangent.
        double pivot=std::min({x*.41,east-13.,west-13.})*r.pick(-.88,.88);
        double axis=std::min({z*.29,a-12.,b-12.})*r.pick(-.91,.91);
        lane({pivot,-z},{pivot,z},19.,true);
        lane({-x,axis},{x,axis},17.,true);
        auto theta=std::atan2(-d.e.z,d.e.x);
        double focal=(d.p-w.p).length()/(1150.*w.influence);
        double intensity=(.56+.61*std::exp(-focal*focal))*w.wealth;
        double crown=std::clamp(.17+.85*intensity,.21,1.97);
        bool acropolis=crest&&(focal<.82||r.index(12)==0);
        const double cap=std::min(1.,d.p.length()/2270.);
        double contour=(1.-cap)*.5+exposure*.09;
        auto frontage=[&](double l,double h,double outside,double inner,int side,int role,int style,bool monument){
            double span=h-l,available=std::abs(outside-inner);
            if(span<9.||available<9.)return;
            double local=r.pick(.86,1.22);
            bool joined=(!monument&&span>=39.&&r.u()<(role==1?.88:role==5?.61:.51));
            double cadence=(role==1?r.pick(12.,31.):role==0||role==3?r.pick(29.,53.):r.pick(41.,93.));
            if(joined)cadence=std::min(cadence,72.);
            int n=monument?1:std::max(1,int(.5+span/cadence));
            n=std::clamp(n,int(std::ceil(span/196.)),24);
            std::array<double,24> units{};
            double sum=0.;
            for(int j=0;j<n;j++)sum+=units[j]=r.pick(.81,1.20);
            int start=int(lots.size());
            double position=l;
            double seq=r.pick(.31,.72);
            double section=std::min(220.,available*r.pick(.81,.985));
            double roof[]={30.,16.,37.,31.,16.,32.,23.,97.};
            double wave=r.pick(0.,plan::tau);
            for(int j=0;j<n;j++){
                double pitch=units[j]*span/sum;
                double u=position+.5*pitch;position+=pitch;
                double t=(u-l)/span;
                int type=(!monument&&r.index(8)==0)?r.index(7):role;
                double gap=joined?0.:std::min(pitch*.23,r.pick(.94,5.75));
                double width=pitch-gap;
                double depth=monument?std::min(220.,available*.987):joined?section:std::min(220.,available*r.pick(.64,.99));
                double v=outside-side*(.5*depth+(joined?0.:r.u()*(available-depth)));
                if(depth<7.||width<7.)continue;
                double storey=type==1?3.26:type==7?4.08:3.88;
                // Low contiguous street walls rise toward a single civic
                // crest. Heights depend on the entire ridge and adjoining
                // terraces rather than a new independent tower on every lot.
                double scale=std::sqrt(width*depth);
                double envelope=.26+.74*std::exp(-11.*(t-seq)*(t-seq));
                double mass=local*(.35+crown)*roof[type]*envelope*(.91+.14*std::sin(wave+9.*t));
                mass+=14.*contour;
                int face=style;
                if(monument){
                    mass=scale*(id?2.54:2.86)*r.pick(.78,1.36);
                    if(w.use==7&&focal<.17)mass*=1.34;
                }else if(!joined){
                    if(type==7&&r.index(5)==0)mass*=1.82;
                    if(!r.index(4))face=(style+r.index(7)+1)%128;
                    mass*=r.pick(.82,1.32);
                }
                double maxHeight=std::min(1210.,scale*(monument?4.79:type==7?2.87:1.75));
                double height=storey*std::max(2.,std::floor(std::min(mass,maxHeight)/storey+.001));
                auto p=d.world(u,v);
                double resident=std::clamp(r.pick(.59,.96)+.064*(intensity-1.),.29,.98);
                double yaw=theta+(side<0?.5*plan::tau:0.);
                lots.push_back({r.next(),{p.x,y,p.z},width,depth,height,yaw,type,face,resident,4u,0,side*u});
                built+=width*depth;floors+=width*depth*height/storey;
            }
            if(joined)for(int j=start+1;j<int(lots.size());j++){
                auto& left=lots[j-(side>0?1:0)];auto& right=lots[j-(side>0?0:1)];
                if(std::abs(right.datum-left.datum-.5*(right.width+left.width))>.00001)continue;
                left.join|=2;right.join|=1;
                left.east=right.west=float(.72*std::min(left.height,right.height));
            }
        };
        for(int side:{-1,1}){
            double inner=axis+side*11.,outer=side*(z-7.);
            double span=std::abs(inner-outer);
            bool grand=acropolis&&(side>0)==((d.seed&1)==0);
            int count=grand?1:std::clamp(int(span/r.pick(49.,98.)+.55),1,4);
            for(int j=0;j<count;j++){
                double lo=inner+side*(span*j/count+(j==0?0.:4.75));
                double hi=inner+side*(span*(j+1)/count-(j+1==count?0.:4.75));
                if(j>0){
                    double s=lo-side*4.75;
                    lane({-d.limit(s,-1,edge),s},{d.limit(s,1,edge),s},6.6);
                }
                double u=std::max(std::abs(lo),std::abs(hi));
                double left=d.limit(u,-1,edge+7.);
                double right=d.limit(u,1,edge+7.);
                for(int face:{-1,1}){
                    double l=face<0?-left:pivot+12.5;
                    double h=face<0?pivot-12.5:right;
                    int type=w.use;
                    if(!r.index(4))type=r.index(8);
                    int style=(w.style+(r.index(3)?0:r.index(13)))%128;
                    bool landmark=grand&&face==(pivot>0?-1:1);
                    if(landmark){
                        double centre=std::clamp(.5*(l+h),l,h);
                        double size=std::min(98.,(h-l)*.5);
                        frontage(centre-size,centre+size,hi,lo,side,7,style,true);
                        if(centre-size-l>20.)frontage(l,centre-size-3.,hi,lo,side,2,style,false);
                        if(h-centre-size>20.)frontage(centre+size+3.,h,hi,lo,side,2,style,false);
                    }else if(std::abs(hi-lo)>79.&&r.index(6)){
                        double mid=lo+(hi-lo)*r.pick(.39,.61);
                        frontage(l,h,lo,mid-side*1.6,-side,type,style,false);
                        frontage(l,h,hi,mid+side*1.6,side,w.use,style,false);
                    }else{
                        bool out=(j+1==count||r.index(2)==1);
                        frontage(l,h,out?hi:lo,out?lo:hi,out?side:-side,type,style,false);
                    }
                }
            }
        }
        land+=4*d.x*d.z-d.turn()*(d.bow(-1)+d.bow(1));
        deck.last=int(lots.size());deck.lastStreet=uint32_t(streets.size());
        decks.push_back(deck);
    }
};
inline const CityFabric& fabric(int id){
    if(id==0){static const CityFabric port(0);return port;}
    if(id!=2)throw std::invalid_argument("Invalid spindle destination");
    static const CityFabric caldera(2);return caldera;
}
}
