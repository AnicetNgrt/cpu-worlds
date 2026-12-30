#pragma once
#include "habitat-yard.hpp"

namespace peri::colonies {
// A stationary plume is a poor match to continuously vented separators.
// Convect a compact polynomial density through the flight clock and
// integrate it to the frontmost opaque surface in a single pass.
// density = (1 - dot(q,q))² for normalized radius < 1.
// Along a straight line the exact antiderivative is fifth order.
struct Puff {
    Vec delta;
    float invRadius,strength;
    F integrate(V d,F metres)const{
        V p(delta);
        F nearest=dot(p,d);
        V h=(p-d*nearest)*invRadius;
        F area=1.f-dot(h,h);
        auto hit=(area>0)&(nearest>-1.f/invRadius)&(nearest<metres+1.f/invRadius);
        if(!any(hit))return F(0);
        area=hi(area,0);
        F limit=sqrtF(area);
        F a=hi(-limit,lo(limit,-nearest*invRadius));
        F b=hi(-limit,lo(limit,(metres-nearest)*invRadius));
        auto integral=[&](F s){return s*(sq(area)+sq(s)*(-.666666667f*area+.2f*sq(s)));};
        return mask((integral(b)-integral(a))*strength,hit);
    }
};
struct Plumes {
    std::vector<Puff> puffs;
    std::vector<std::vector<unsigned>> mist;
    template<class Project>
    void vents(double t,Pt eye,size_t bins,Project add){
        mist.resize(bins);
        auto flow=[&](Pt emitter,double period,int n,double rate,double drift,double firstRadius,int seed,int cycleId){
            for(int i=0;i<n;++i){
                double age=std::fmod(t+period*(i+.359*seed)/n,period);
                double born=t-age,life=age/period;
                double amount=1.;
                if(cycleId>=0){
                    Transfer at(born,cycleId);
                    double a=std::clamp(std::min(at.u-28.,50.-at.u)*.63,0.,1.);
                    amount=.01+.99*(a*a*(3.-2.*a));
                }
                double weight=amount*(1.-life)*(1.-life)*std::min(age*3.,1.);
                if(weight<.003)continue;
                double angle=1.317*born+seed;
                double movement=1.-std::exp(-.51*age),wind=age*movement;
                double radius=firstRadius+age*(1.09+.19*std::sin(.74*angle));
                Pt q=emitter+Pt{wind*drift+.21*wind*std::cos(angle),
                              rate*age+.28*wind*std::sin(.71*angle),
                              .17*wind+.52*wind*std::cos(.47*angle)};
                // Retire the individual particles only below their
                // projected angular support, with a continuous fade.
                double reach=radius*1000./std::max(1.,(q-eye).size());
                double a=std::clamp((reach-.16)/.44,0.,1.);
                weight*=a*a*(3.-2.*a);
                if(weight<=0.)continue;
                Form bounds{q,alongX,alongY,alongZ,{radius,radius,radius},2,0};
                add(bounds,[&](int left,int right,int low,int high,int stride){
                    unsigned id=unsigned(puffs.size());
                    puffs.push_back({(q-eye).f(),float(1./radius),float(.42*weight/(1.+.112*age))});
                    for(int j=low;j<=high;j++)for(int k=left;k<=right;k++)mist[j*stride+k].push_back(id);
                });
            }
        };
        flow({548,171.1,4},27,27,5.4,4.4,4.6,17,-1);
        flow({628,181.1,4},24,27,5.28,4.2,4.4,31,-1);
        for(int i=0;i<4;i++)flow({lanes[i]-6,4.21,120},7.,16,2.4,2.16,1.08,i,i);
    }
    void apply(size_t at,V d,F dist,V& color)const{
        if(mist.empty()||mist[at].empty())return;
        F amount=0;
        for(auto id:mist[at])amount=amount+puffs[id].integrate(d,dist);
        if(!any(amount>0.f))return;
        V sun=local(key());
        F silver=pow5(sat(dot(d,sun)));
        F a=1.-1./sq(sq(1.+.25f*amount));
        V light=mix(V(.672f,.728f,.863f),V(1.02f,.893f,.742f),sat(.51f-.43f*d.y));
        light=light*(1.+silver*.62f-.18f*a);
        if(::ephemeris::enabled()){
            const auto& star=::ephemeris::sun();
            F day=smooth(-.151f,.15f,sun.y)*float(star.mainFlux);
            F dusk=smooth(-.151f,.15f,local(sunlight()).y)*float(.112*star.amberFlux);
            light=light*(.026f+sqrtF(day+dusk));
        }
        color=mix(color,light,a);
    }
};
}
