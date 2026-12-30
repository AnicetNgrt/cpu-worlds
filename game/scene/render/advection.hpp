#pragma once
#include "voxel.hpp"
#include <utility>
// Evaluate the two backtracked 3D material coordinates in the rotating
// atmosphere. The latest Eulerian velocity is insufficient around a turn.
// Each history already includes transport by up to eight previous flows.
namespace peri::met {
struct Drift {
    V a,b;
    inline Drift lerp(Drift q,F t)const{return {mix(a,q.a,t),mix(b,q.b,t)};}
};
struct Transport {
    const uint32_t *from=nullptr,*to=nullptr;
    float phase=0,one=0,two=0;
    bool gyres=false;
    bool resetA=false,resetB=false;
    static constexpr int period=8;
    Transport(){}
    Transport(const atmosphere::Field& f,double time){
        if(!f.hasFlow())return;
        gyres=f.hasGyres();
        const int tick=int(f.current[atmosphere::radiant]);
        const float frac=f.preciseFraction(time);
        to=f.current.data()+atmosphere::flow.offset;
        if(!f.past.empty()&&f.past.size()==f.current.size()&&
           f.past[atmosphere::radiant]+1==uint32_t(tick)&&frac<1){
            from=f.past.data()+atmosphere::flow.offset;
            phase=frac;
        }else phase=1.f;
        const int step=(tick-1)&(period-1);
        resetA=step==0;resetB=step==period/2;
        // A map reaches zero weight before a reset, and starts the next
        // interval at identity. Preserve noise variance through the overlap.
        float a=1.f-std::abs((float(step)+phase)*(2.f/period)-1.f);
        a=a*a*(3.f-2.f*a);
        const float b=1.f-a,norm=1/std::sqrt(a*a+b*b);
        one=a*norm;two=b*norm;
    }
    inline Drift query(V n,V east,V axis)const{
        return query(material(n,east,axis));
    }
    inline Drift query(Material at,Drift* circulation=nullptr)const{
        using namespace atmosphere;
        F x=at.longitude*flow.w;
        F y=lo(flow.h-1,hi(0,at.latitude*flow.h-.5f));
        F ix=lo(floorF(x),flow.w-1),iy=lo(floorF(y),flow.h-2);
        F tx=x-ix,ty=y-iy;
        I base=addi(toI(ix),muli(toI(iy),flow.stride()));
#if defined(__AVX512F__)
        // Fit all 16 addresses plus their eastern neighbours in a single
        // 64-byte load per plane and row. Built from the first address so
        // there is no horizontal reduction. Check both row loads against
        // the source plane, including the final longitude guard.
        const int first=_mm_cvtsi128_si32(_mm512_castsi512_si128(base));
        const bool mono=!_mm512_cmpneq_epi32_mask(base,ivec(first));
        const int start=first-7;
        const I offset=_mm512_sub_epi32(base,ivec(start));
        const bool stripe=!_mm512_cmpgt_epu32_mask(offset,ivec(14))&&
            unsigned(start)<unsigned(flow.plane()-15-flow.stride());
#endif
        auto fetch=[&](const uint32_t* src){
            auto pair=[&](int row){
                auto low=[](I value){return toF(value&ivec(65535))-32768.f;};
                auto high=[](I value){return toF(shr(value,16))-32768.f;};
#if defined(__AVX512F__)
                auto blend=[&](int coord){
                    const uint32_t* p=src+row+coord;
                    I l,r;
                    if(mono){
                        l=ivec(int(p[first]));
                        r=ivec(int(p[first+1]));
                    }else if(stripe){
                        I block=_mm512_loadu_si512(p+start);
                        l=_mm512_permutexvar_epi32(offset,block);
                        r=_mm512_permutexvar_epi32(addi(offset,ivec(1)),block);
                    }else{
                        I lowSlots=_mm512_i32gather_epi64(_mm512_extracti64x4_epi64(base,0),p,4);
                        I highSlots=_mm512_i32gather_epi64(_mm512_extracti64x4_epi64(base,1),p,4);
                        const I even=_mm512_setr_epi32(0,2,4,6,8,10,12,14,16,18,20,22,24,26,28,30);
                        l=_mm512_permutex2var_epi32(lowSlots,even,highSlots);
                        r=_mm512_permutex2var_epi32(lowSlots,addi(even,ivec(1)),highSlots);
                    }
                    return std::pair<F,F>(mix(low(l),low(r),tx),mix(high(l),high(r),tx));
                };
                const auto x=blend(0),y=blend(flow.plane()),z=blend(flow.plane()*2);
                return Drift{{x.first,y.first,z.first},{x.second,y.second,z.second}};
#else
                auto at=[&](int slot){
                    const auto* p=src+row+slot;
                    I x=word(p,base),y=word(p+flow.plane(),base),z=word(p+2*flow.plane(),base);
                    return Drift{{low(x),low(y),low(z)},{high(x),high(y),high(z)}};
                };
                return at(0).lerp(at(1),tx);
#endif
            };
            return pair(0).lerp(pair(flow.stride()),ty);
        };
        Drift o=fetch(to);
        if(from){
            Drift prev=fetch(from);
            if(resetA)prev.a=V(0);
            if(resetB)prev.b=V(0);
            o=prev.lerp(o,phase);
        }
        if(gyres&&circulation){
            static_assert(gyre.w==flow.w&&gyre.h==flow.h&&gyre.d==flow.d);
            constexpr int step=gyre.offset-flow.offset;
            auto longFlow=fetch(to+step);
            if(from)longFlow=fetch(from+step).lerp(longFlow,phase);
            circulation->a=longFlow.a*.000256f;
            circulation->b=longFlow.b*(1.f/64.f);
        }
        // One quantization unit is 25 m. Return in megametres.
        return {o.a*.000025f,o.b*.000025f};
    }
};
}
