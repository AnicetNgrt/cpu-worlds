#pragma once
#include "spindle-state.hpp"

namespace spindle {
inline bool legal(const Snapshot& f,uint32_t serial){
    if(f.tag!=magic||f.format!=1||f.stations!=count+1||!serial||f.seq!=serial||
       f.seconds!=double(serial-1)*si||!(f.stress>0&&f.stress<=32.)||
       !(f.deflection>=0&&f.deflection<2.e5)||!(std::abs(f.wind)<250)||
       !(f.forceA>0&&f.forceA<1.e13&&f.forceB>0&&f.forceB<1.e13))return false;
    double prior=-1;
    for(int i=0;i<=count;i++){
        const auto& q=f.p[i];
        double y=position(i)+q.y;
        if(!(y>prior&&y<=span+.001&&q.load>0&&q.load<32&&q.area>0&&q.area<10000&&
             std::abs(q.x)<2.e5&&std::abs(q.z)<2.e5&&std::abs(q.y)<2.e5&&
             std::abs(q.dx)<2500&&std::abs(q.dy)<2500&&std::abs(q.dz)<2500))return false;
        prior=y;
    }
    for(int i:{0,count}){
        const auto& q=f.p[i];
        if(q.x||q.y||q.z||q.dx||q.dy||q.dz)return false;
    }
    return true;
}
struct Record{double when;Snapshot f;};
struct Segment {
    const Record *a,*b;
    double u;
    explicit operator bool()const{return b!=nullptr;}
    double time()const{return a->f.seconds+(b->f.seconds-a->f.seconds)*u;}
    Vec at(int i)const{
        auto p=a->f.p[i],q=b->f.p[i];
        // Cubic Hermite in physical seconds. Both endpoints and velocities
        // are shared between the adjoining temporal intervals.
        const double h=b->f.seconds-a->f.seconds;
        const double z=u*u*(3-2*u),l=h*u*(1-u)*(1-u),r=h*u*u*(u-1);
        auto value=[&](double x,double y,double dx,double dy){
            return x+z*(y-x)+l*dx+r*dy;
        };
        return Vec{value(p.x,q.x,p.dx,q.dx),position(i)+value(p.y,q.y,p.dy,q.dy),value(p.z,q.z,p.dz,q.dz)};
    }
};
struct Archive {
    static constexpr int depth=6;
    Record records[depth]{};
    unsigned samples=0;
    bool add(double when,uint32_t serial,const void* bytes,size_t size,bool reset=false){
        if(!bytes||size!=sizeof(Snapshot)||!std::isfinite(when))return false;
        Snapshot s;
        std::memcpy(&s,bytes,size);
        if(!legal(s,serial))return false;
        if(samples&&!reset){
            const auto& prev=records[(samples-1)%depth];
            if(when<prev.when||serial<prev.f.seq)return false;
            if(when==prev.when||serial==prev.f.seq)return when==prev.when&&serial==prev.f.seq;
        }
        if(reset)samples=0;
        records[(samples++)%depth]={when,s};
        return true;
    }
    Segment find(double when)const{
        if(!samples||!std::isfinite(when))return {};
        const Record* b=nullptr;
        for(unsigned j=0;j<std::min(samples,unsigned(depth));j++){
            auto a=&records[(samples-1-j)%depth];
            if(a->when<=when){
                if(!b)return {a,a,0};
                return {a,b,(when-a->when)/(b->when-a->when)};
            }
            b=a;
        }
        return {b,b,0};
    }
};
// Only the worker command thread commits records, between completed renders.
inline Archive history;
inline Segment sample(double when){return history.find(when);}
}
