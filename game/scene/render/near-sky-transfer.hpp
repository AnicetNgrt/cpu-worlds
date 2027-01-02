#pragma once
namespace nearsky {
// A sensor prefix carries four light powers, transmitted energy and
// the distance weighted by extinction. A pressure interval contributes
// its own light plus the gas visible in front of the energy it removed.
// Energy travelling all the way through is composed at the receiver.
template<class Illuminate,class Read>
inline void intervals(const F* at,const F* seen,F* rows,int to,const Illuminate& illuminate,const Read& read){
    V sent(0);
    for(int i=0;i<=to;i++){
        // The sensor returns cumulative readings independent of
        // the next stop. Difference neighbouring prefixes only.
        const F* end=seen+i*fields;
        const F* start=i?end-fields:nullptr;
        const F amount=hi(F(0),(start?start[4]:F(1))-end[4]);
        const Mask wet=amount>0.f;
        if(any(wet)){
            const F lo_=i?at[i-1]:F(0);
            const F absolute=end[5]-(start?start[5]:F(0));
            const F center=mask(hi(lo_,lo(at[i],absolute/hi(1.e-18f,amount))),wet);
            F part[4];
            for(int j=0;j<4;j++)part[j]=end[j]-(start?start[j]:F(0));
            V through(1),glow(0);
            read(center,through,glow);
            sent=sent+mask(through*illuminate(center,part)+glow*amount,wet);
        }
        F* q=rows+i*5;
        q[0]=sent.x;q[1]=sent.y;q[2]=sent.z;
        q[3]=end[4];q[4]=end[5];
    }
}
}
