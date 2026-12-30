#pragma once
#include "habitat-street-mark.hpp"
#include "city-fabric.hpp"

namespace peri::metropolis::kerbside {
// A signed street distance and the actual arm of the intersecting
// road define every threshold. All positions are in metres measured
// from the centre of the authored solid. Nothing depends on the ray,
// page grade, virtual camera, tide or local simulation clock.
struct Crossings {
    static constexpr unsigned record=9,arm=4;
    std::vector<float> heads,branches;
    explicit Crossings(const CityFabric& town){
        const auto n=std::min<size_t>(terminal,town.streets.size());
        heads.resize(n*record);
        branches.reserve(n*arm);
        for(unsigned i=0;i<n;++i){
            const auto& road=town.streets[i];
            const auto& deck=town.decks[road.deck];
            const auto& island=town.islands[road.deck];
            const auto& district=town.wards[island.ward];
            auto delta=road.b-road.a;
            double length=delta.length();
            auto e=delta*(1./length),middle=(road.a+road.b)*.5;
            const unsigned lane=i-deck.firstStreet;
            const bool ring=lane<8;
            float* row=heads.data()+record*i;
            row[0]=ring?3.11f:road.main?4.7f:1.75f;
            row[1]=float((district.style+3u*district.use)&7u);
            row[2]=float(branches.size()/arm);
            row[3]=0;
            // Each feeder bends to the right in plan. Use exactly the
            // common tangent radius of metro::Fleet, including unequal
            // returns between a straight quay and a clipped prow.
            if(ring)for(unsigned end=0;end<2;++end){
                const auto& adj=town.streets[deck.firstStreet+((lane+(end?1u:7u))&7u)];
                auto next=adj.b-adj.a;
                next=next*(1./next.length());
                row[4+end]=float(6.*std::abs(next.dot(e.right()))/(1.+next.dot(e)));
            }
            row[6]=float(std::clamp(district.wealth,.1,1.9));
            row[7]=float(island.ward);
            row[8]=float(.5*length);
            for(unsigned k=deck.firstStreet+8;k<deck.lastStreet;++k){
                if(i==k)continue;
                const auto& branch=town.streets[k];
                auto axis=branch.b-branch.a;
                double extent=axis.length();
                axis=axis*(1./extent);
                double sine=axis.right().dot(e);
                if(std::abs(sine)<1.e-7)continue;
                double station=(branch.a-middle).dot(axis.right())/sine;
                double along=(middle+e*station-branch.a).dot(axis);
                if(along< -road.width||along>extent+road.width)continue;
                // The opening already reserved through the kerb takes
                // the maximum projection across the whole street width.
                double half=(.5*branch.width+.5*road.width*std::abs(axis.dot(e)))/std::abs(sine)+.25;
                if(std::abs(station)>.5*length+half)continue;
                branches.push_back(float(station));
                branches.push_back(float(.5*branch.width));
                branches.push_back(float(half));
                branches.push_back(float(axis.dot(e)/sine));
                row[3]+=1.f;
            }
        }
        // A disabled lane in a packet may still issue a gather.
        branches.resize(branches.size()+arm);
    }
    static const Crossings& atlas(bool sea){
        if(sea){static const Crossings port(fabric(0));return port;}
        static const Crossings caldera(fabric(2));return caldera;
    }
    static F fetch(const float* table,I index){
#ifdef __AVX512F__
        return _mm512_i32gather_ps(index,table,4);
#else
        return _mm512_i32gather_ps(table,index,4);
#endif
    }
};
struct Approach {
    F gauge=4.56f,tone,ward,demand=1.f;
    F hand,U,Y;
    F t,half,reach,slope=0.f;
    F bend=0.f;
    Approach()=default;
    Approach(F section,F data,F x,F z,F B,bool sea,F disk=0.f){
        F code=floorF(data);
        hand=sel(data-code>.25f,F(-1),F(1));
        U=hand*x;
        // Every regional terrace has two surveyed crosswalks, with
        // physical ceramic bars at x = +/- 7.53 and a 10.88 m arm.
        t=U;half=5.44f;reach=9.f;
        ward=hi(0.f,code-float(reserve));
        tone=frac(ward*.125f)*8.f;
        auto native=(code<float(terminal))&(((section>1.5f)&(section<3.5f))|
                                      ((section>4.5f)&(section<5.5f)));
        // The procedural plan itself is not capped by the address
        // space. Preserve gauge and crossings for an unsurveyed road.
        auto overflow=(code>float(terminal-1))&(code<float(reserve));
        if(any(overflow)){
            F size=frac(code*.25f)*4.f;
            gauge=sel(overflow,sel(size>1.5f,F(4.7f),sel(size>.5f,F(3.11f),F(1.75f))),gauge);
            t=sel(overflow,2048.f,t);half=sel(overflow,0.f,half);reach=sel(overflow,0.f,reach);
        }
        if(any(native)){
            const auto& table=Crossings::atlas(sea);
            // The common case is a whole packet on a single street.
            // Broadcast the row in that case. Mixed intersections and
            // silhouette packets use the same signed distances below.
            float first=code.v[0];
            float last=float(table.heads.size()/Crossings::record-1);
            if(all(native&(absF(code-first)<.25f))){
                const auto* row=table.heads.data()+Crossings::record*unsigned(std::min(last,first));
                if(any(disk>.5f))U=U+disk*row[8];
                gauge=row[0];tone=row[1];demand=row[6];ward=row[7];
                bend=sel(U<0.f,F(row[4]),F(row[5]));
                t=2048.f;half=reach=0.f;
                const auto* branch=table.branches.data()+Crossings::arm*unsigned(row[2]);
                for(unsigned j=0;j<unsigned(row[3]);++j,branch+=Crossings::arm){
                    F delta=U-branch[0];
                    auto choose=absF(delta)-branch[2]<absF(t)-reach;
                    t=sel(choose,delta,t);
                    half=sel(choose,F(branch[1]),half);
                    reach=sel(choose,F(branch[2]),reach);
                    slope=sel(choose,F(branch[3]),slope);
                }
            }else{
                auto i=muli(toI(lo(last,mask(code,native))),Crossings::record);
                auto head=[&](unsigned k){return Crossings::fetch(table.heads.data()+k,i);};
                if(any(disk>.5f))U=U+disk*head(8);
                gauge=sel(native,head(0),gauge);
                tone=sel(native,head(1),tone);
                F start=head(2),n=mask(head(3),native);
                if(any(native&(gauge>3.f)&(gauge<3.2f)))
                    bend=mask(sel(U<0.f,head(4),head(5)),native);
                demand=sel(native,head(6),demand);
                ward=sel(native,head(7),ward);
                t=sel(native,2048.f,t);half=sel(native,0.f,half);reach=sel(native,0.f,reach);
                for(int j=0;any(n>float(j));++j){
                    auto use=n>float(j);
                    I p=muli(toI(mask(start+float(j),use)),Crossings::arm);
                    auto at=[&](unsigned k){return Crossings::fetch(table.branches.data()+k,p);};
                    F delta=U-at(0),r=at(2);
                    auto choose=use&(absF(delta)-r<absF(t)-reach);
                    t=sel(choose,delta,t);
                    reach=sel(choose,r,reach);
                    half=sel(choose,at(1),half);
                    slope=sel(choose,at(3),slope);
                }
            }
        }
        F into=sel(section<4.5f,gauge+(z+B),gauge+(z-B));
        Y=sel((section<2.5f)|(section>6.5f),z,hand*into);
    }
};
}
