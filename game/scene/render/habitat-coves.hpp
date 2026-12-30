#pragma once
#include "habitat-street-mark.hpp"
#include "habitat-planting.hpp"
#include "habitat-basin.hpp"
#include <mutex>

namespace peri::metropolis::kerbside {
// Bioretention in the outer residual spaces of the occupied sea decks.
// Each basin acquires its own dry service margin. All existing reserves,
// including the full width and approach of future transfers, take
// priority. The deck remains continuous underneath.
struct Cove {
    plan::Point relative,along;
    double x,z;
    uint64_t seed;
    double water=0.;
    double unit(unsigned n)const{return tenancy::Demand::draw(seed,n);}
    void build(yard::Kit& kit,colonies::Pt base,unsigned level)const{
        using yard::Axes;
        using colonies::Pt;
        Axes a{base+Pt{relative.x,0.,relative.z},Pt{along.x,0.,along.z},
               colonies::alongY,Pt{-along.z,0.,along.x}};
        if(water>0.){
            yard::gardens::Basin{kit,a,x,z,4.326,seed,level,water}.build();
            return;
        }
        // A deep, battered collector. Offset the root and forebay
        // inside one continuous shoulder and carry a seat round its rim.
        const bool right=seed&1;
        double sign=right?1.:-1.;
        int facing=unit(4)<.37?brick:unit(5)<.51?limestone:basalt;
        int metal=unit(6)<.54?patina:bronze;
        double h=.39+.082*unit(7);
        double root=.297*x*sign;
        kit.profile(a,facing,{0.,-.021,0.},{0.,h,0.},.951*x,.926*z,.834,1.,.049);
        kit.profile(a,basalt,{root,h-.12,-.134*z},{root,h+.068,-.134*z},
                    .531*x,.579*z,.991,.926,.032);
        double w=.578*x,d=.623*z;
        auto at=a.shift({root,h+.068,-.134*z});
        if(level){
            kit.profile(a,metal,{0.,h-.168,0.},{0.,h-.061,0.},.939*x,.918*z,.976,1.,.021);
            kit.profile(a,metal,{root,h-.043,-.134*z},{root,h+.059,-.134*z},
                        .563*x,.61*z,.934,.961,.012);
            double high=1.63+1.97*unit(11);
            double side=.771*d;
            double trunk=std::min({.081,.031*high,.107*w,.124*side});
            auto key=architecture::choice(seed,23);
            yard::arboretum::Tree{kit,at,key,int(level)-1,w,side,high,trunk,false}.grow();
        }
        // Runoff settles in the lower dark chamber before reaching
        // the roots through the web separating the two basins.
        auto well=a.shift({-.488*sign*x,h-.019,-.117*z});
        kit.profile(well,metal,{0.,0.,0.},{0.,.069,0.},.288*x,.369*z,1.,.94,.014);
        kit.profile(well,obsidian,{0.,.047,0.},{0.,.074,0.},.241*x,.303*z,.967,1.,.014);
        if(level>=2){
            for(int j=-2;j<=2;j++){
                double v=.103*j;
                double length=.47*x*std::sqrt(1.-v*v/.094);
                kit.box(well,metal,{0,.079,v*z},{length,.019,.027});
            }
            // Tangents to the elliptical coping leave a clear central
            // intake and no cantilever beyond the reserved footprint.
            int n=std::clamp(int(4.*x),5,12);
            for(int j=0;j<n;j++){
                double u=(2.*j+1.-n)*.536/n;
                double c=std::sqrt(1.-u*u);
                double t=std::atan2(u*z,c*x);
                auto lip=a.shift({u*.782*x,h+.039,c*.782*z}).yaw(t);
                kit.box(lip,heartwood,{0,0,0},{.806*x/(n*c),.089,.227*z});
            }
            kit.box(a,bronze,{0,.233,.886*z},{.511*x,.111,.038*z});
            kit.box(a,warm,{0,.225,.907*z},{.449*x,.037,.016*z});
            yard::arboretum::plant(kit,at,{1.27*w,.41+.42*unit(12),1.142*d},
                       architecture::choice(seed,13),int(level)-2,.831,.724);
        }
    }
};
struct Residual {
    std::once_flag once;
    std::vector<Cove> beds;
    static Residual& deck(unsigned i){
        static const auto slots=std::make_unique<Residual[]>(fabric(0).decks.size());
        return slots[i];
    }
    template<class Survey>
    void place(const Survey& planner,unsigned n){
        const auto& town=planner.town;
        const auto& deck=town.decks[n];
        const auto& m=town.islands[n];
        auto pull=tenancy::Demand::publicRealm(town,n,0,449,2.*m.x,.64);
        unsigned target=1+unsigned(1.43*pull.residents+2.14*pull.exchange+1.31*pull.capital);
        using Apron=decltype(planner.reserved.front().area);
        // Concentrate at the ends of the shopping walks, outside the
        // through paths of both the crossing arm and the perimeter.
        for(unsigned j=deck.firstStreet+8;j<deck.lastStreet&&beds.size()<target;j++){
            const auto& line=town.streets[j];
            auto axis=Apron::of(line);
            for(int end:{-1,1})for(int sign:{-1,1}){
                if(beds.size()>=target)break;
                plan::Point e=axis.e*double(-sign),out=axis.e.right()*double(sign);
                uint64_t address=m.seed^(uint64_t(j-deck.firstStreet)*0xa0761d6478bd642full)^
                    uint64_t(2137*end+17627*sign);
                plan::Draw sampler{address};
                for(int trial=0;trial<5;trial++){
                    // Smaller lips fill narrow remnants. Never squeeze
                    // the walkway to get a planted bed into a pocket.
                    double x=trial<2?sampler.pick(1.61,2.77):sampler.pick(1.12,1.81);
                    double z=trial<2?sampler.pick(.96,1.53):sampler.pick(.69,.97);
                    double u=axis.x-6.14-x-trial*3.13-sampler.pick(.04,.77);
                    if(u<5.)break;
                    double v=axis.z+1.39+z+sampler.pick(.01,.17);
                    auto p=axis.p+axis.e*(u*end)+out*v;
                    Apron test{p,e,x,z};
                    if(!test.inside(m,2.63,2.68))continue;
                    bool allowed=true;
                    for(const auto& item:planner.reserved){
                        if(test.near(item.area,item.gap+.078)){allowed=false;break;}
                    }
                    if(!allowed)continue;
                    for(const auto& other:beds){
                        Apron taken{m.p+other.relative,other.along,other.x,other.z};
                        if(test.near(taken,3.38)){allowed=false;break;}
                    }
                    if(!allowed)continue;
                    beds.push_back({p-m.p,e,x,z,address});break;
                }
            }
        }
        // Interior clearings are broad enough to collect runoff from
        // several addresses. Test the actual clipped island and each
        // occupied or reserved gap before assigning any catchment.
        double pressure=.34*pull.residents+.27*pull.service+.23*pull.exchange+.16*pull.capital;
        unsigned wanted=std::clamp(unsigned(1.+m.x*m.z*(.79+pressure)/6210.),1u,9u);
        unsigned limit=unsigned(beds.size())+wanted;
        plan::Draw sampler{m.seed^0x2592c12881f6ea29ull};
        // Survey the space left between leases. One projection of the
        // surveyed aisles onto the island chart serves every transverse
        // sweep, including the smaller dry gaps between station stairs.
        struct Room{double west,east,south,north;};
        auto X=m.e,Z=m.e.right();
        std::vector<Room> rooms;
        rooms.reserve(planner.reserved.size()+beds.size()+wanted);
        auto reserve=[&](const Apron& a,double gap){
            auto d=a.p-m.p;
            double x=d.dot(X),z=d.dot(Z),w=a.radius(X)+gap+.013,r=a.radius(Z)+gap+.013;
            rooms.push_back({x-w,x+w,z-r,z+r});
        };
        for(auto& keep:planner.reserved)reserve(keep.area,std::max(3.43,keep.gap+.67));
        for(auto& c:beds)reserve({m.p+c.relative,c.along,c.x,c.z},3.83);
        std::sort(rooms.begin(),rooms.end(),[](auto p,auto q){return p.west<q.west;});
        double pass=sampler.u();
        for(unsigned j=0;j<57&&beds.size()<limit;++j){
            pass+=.618033988749894848;if(pass>1.)pass-=1.;
            double r=j<13?sampler.pick(8.7,16.3):j<31?sampler.pick(4.6,9.3):sampler.pick(2.84,4.96);
            double z=(2.*pass-1.)*(m.z-6.57-r);
            double edge=std::abs(z)+r;
            double cursor=-m.limit(edge,-1,6.51),last=m.limit(edge,1,6.51);
            if(last-cursor<8.7)continue;
            double lo=0.,hi=0.,weight=0.;
            auto tryGap=[&](double l,double h){
                if(h-l<8.7)return;
                double score=std::min(69.,h-l)*sampler.pick(.71,1.08);
                if(score>weight){weight=score;lo=l;hi=h;}
            };
            for(auto& q:rooms){
                if(q.west>=last)break;
                if(z+r<=q.south||z-r>=q.north||cursor>=q.east)continue;
                tryGap(cursor,q.west);
                cursor=q.east;
            }
            tryGap(cursor,last);
            if(weight==0.)continue;
            double span=std::min(.483*(hi-lo),r*sampler.pick(2.37,5.91));
            double x=sampler.pick(lo+span+.017,hi-span-.017);
            auto p=m.world(x,z);
            Apron test{p,X,span,r};
            if(!test.inside(m,6.45,6.49))continue;
            if(span<r){std::swap(test.x,test.z);test.e=Z;}
            if(sampler.u()<.5)test.e=test.e*(-1.);
            double wet=std::clamp(.321+.583*pressure+.183*pull.accent(371)+sampler.pick(-.147,.169),
                                  .16,.94);
            beds.push_back({p-m.p,test.e,test.x,test.z,sampler.next(),wet});
            reserve(test,3.83);
            auto order=std::lower_bound(rooms.begin(),rooms.end()-1,rooms.back().west,
                          [](auto& q,double x){return q.west<x;});
            std::rotate(order,rooms.end()-1,rooms.end());
        }
    }
    template<class Survey> static void retain(const Survey& planner,unsigned n){
        if(planner.town.id||!(streets()&8))return;
        auto& shelf=deck(n);
        std::call_once(shelf.once,[&]{shelf.place(planner,n);});
    }
};
}
