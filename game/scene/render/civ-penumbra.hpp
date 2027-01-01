#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <type_traits>

namespace civ::penumbra {
// A receiver packet can cross a silhouette, or even contain rays aimed
// at different points on the same lamp. Check both ends of each ray.
// Keep a full test at both ends of a short, nearly straight run.
template<class Probe>
inline bool continuous(const Probe& p,int i,double limit){
    double span=0,bend=0,aim=0;
    for(int k=0;k<3;++k){
        const auto& o=p.o[k];
        const auto& d=p.d[k];
        const double a=o[i]-o[i-1],b=o[i+1]-o[i];
        span+=a*a+b*b;
        bend+=(a-b)*(a-b);
        const double mid=double(d[i])*p.far[i];
        const double l=a+mid-double(d[i-1])*p.far[i-1];
        const double r=b+double(d[i+1])*p.far[i+1]-mid;
        aim+=l*l+r*r;
    }
    // RMS spacing in metres, change of step and drift at the source.
    return span<=2*limit*limit&&bend<=.0025*span+1e-8&&aim<=1e-6;
}

template<int Lanes,class Probe,class Evaluate>
inline void resolve(const Probe& p,float radius,int count,const float* live,
                    int lamp,float* hidden,Evaluate evaluate){
    static_assert(Lanes>=3&&Lanes<=30&&std::is_trivially_copyable_v<Probe>);
    if(count<3||count>Lanes||lamp<0||!(radius>0))return evaluate(p,live,hidden);
    unsigned active=0;
    for(int i=0;i<count;++i){
        // Negative values carry separate queries, including moving shadows.
        if(!(live[i]>=0))return evaluate(p,live,hidden);
        if(live[i]>.75f&&p.far[i]>.002f)active|=1u<<i;
    }
    unsigned eligible=0;
    for(unsigned a=(active>>1)&active&(active<<1);a;a&=a-1){
        const int i=__builtin_ctz(a);
        if(live[i-1]==live[i]&&live[i+1]==live[i]&&continuous(p,i,radius*.25))
            eligible|=1u<<i;
    }
    if(!eligible)return evaluate(p,live,hidden);

    // Every fourth point is an anchor. Neither gaps nor transitions
    // between different sampling rates can be inside an interval.
    struct Run {int left,right;};
    Run runs[Lanes/2];
    int n=0;
    unsigned defer=0;
    while(eligible){
        const int first=__builtin_ctz(eligible);
        const int size=std::min(3,__builtin_ctz(~(eligible>>first)));
        const int end=first+size;
        runs[n++]={first-1,end};
        defer|=((1u<<size)-1)<<first;
        eligible&=~((1u<<(end+1))-1);
    }
    Probe q;
    std::memcpy(&q,&p,sizeof q);
    alignas(64) float use[Lanes]{},extra[Lanes]{};
    for(int i=0;i<count;++i){
        if((defer>>i)&1u)q.far[i]=0;
        else use[i]=live[i];
    }
    evaluate(q,use,hidden);
    // Interpolate at most an eighth of the disc. Revisit uncertain
    // intervals with the original rays and their original lane numbers.
    unsigned retry=0;
    for(int j=0;j<n;++j){
        const auto [a,b]=runs[j];
        const float u=hidden[a],v=hidden[b];
        if(u>=0&&u<=1&&v>=0&&v<=1&&std::abs(u-v)<=.125f){
            for(int i=a+1;i<b;++i)hidden[i]=u+(v-u)*float(i-a)/(b-a);
        }else retry|=(1u<<b)-(2u<<a);
    }
    if(!retry)return;
    for(int i=0;i<count;++i){
        const bool ask=(retry>>i)&1u;
        q.far[i]=ask?p.far[i]:0;
        use[i]=ask?live[i]:0;
    }
    evaluate(q,use,extra);
    for(unsigned a=retry;a;a&=a-1){
        const int i=__builtin_ctz(a);
        hidden[i]=extra[i];
    }
}
}
