#pragma once
#include "world-state.hpp"
#include "simd.hpp"
namespace peri::met {
using atmosphere::Shape;
using atmosphere::Field;

// Reduced-range arctangent. Range reduction at pi/8 keeps the error
// sub-voxel even at a pole and leaves the longitude interpolation periodic.
inline F angle(F y,F x){
    F a=absF(y),b=absF(x);
    // In a partially covered SIMD packet a ray with no sphere interval
    // may carry an undefined direction. A later selection discards its
    // contribution, but texture addresses are evaluated for all lanes.
    // Finite slopes are already in [0,1]. sat maps unordered slopes to 0.
    F z=sat(lo(a,b)/hi(hi(a,b),1.e-16f));
    auto high=z>.41421356237f;
    F t=sel(high,(z-1)/(z+1),z);
    F w=sq(t);
    F r=t*(1-w*(.33333284f-w*(.19993551f-w*(.14123249f-w*(.09769435f-.044309f*w)))));
    r=sel(high,r+.7853981634f,r);
    r=sel(a>b,1.570796327f-r,r);
    r=sel(x<0,3.141592654f-r,r);
    return sel(y<0,-r,r);
}

#if defined(__AVX512F__)
// G74. Decode adjacent cell pairs on demand for coherent beams.
// Integer differences in [-255,255] are representable exactly.
// The two 32-bit raw words identify the full cache contents.
struct CoefficientRow {
    uint64_t key;
    float low[5],delta[5];
    bool filled;
};
template<bool sheet> static __attribute__((noinline))
void fillRow(CoefficientRow& row,uint64_t key){
    uint32_t l=uint32_t(key),r=uint32_t(key>>32);
    constexpr int offset[]={0,8,16,sheet?24:22,27};
    constexpr unsigned mask[]={255,255,sheet?255u:63u,sheet?255u:31u,31};
    for(int i=0;i<(sheet?4:5);++i){
        int a=(l>>offset[i])&mask[i],b=(r>>offset[i])&mask[i];
        row.low[i]=float(a);
        row.delta[i]=float(b-a);
    }
    row.key=key;
    row.filled=true;
}
template<bool sheet> inline const CoefficientRow& rowFor(const uint32_t* src,int key){
    static thread_local CoefficientRow cache[1<<8]{};
    uint64_t words;
    std::memcpy(&words,src+key,8);
    const unsigned slot=(unsigned(key)*2654435761u)>>(32-8);
    // Mix in the allocation address to reduce collisions between the
    // two epochs. Matching raw words makes address reuse harmless.
    const unsigned bank=unsigned(reinterpret_cast<uintptr_t>(src)>>12);
    auto& row=cache[(slot^bank)&((1<<8)-1)];
    if(!row.filled||row.key!=words) fillRow<sheet>(row,words);
    return row;
}
#endif
struct Gas {
    F liquid,light,tint,heat,indirect;
    inline Gas lerp(Gas b,F t)const{
        return {mix(liquid,b.liquid,t),mix(light,b.light,t),mix(tint,b.tint,t),mix(heat,b.heat,t),mix(indirect,b.indirect,t)};
    }
};
inline I word(const uint32_t* src,I slot){
#if defined(__AVX512F__)
    return _mm512_i32gather_epi32(slot,src,4);
#else
    return _mm256_i32gather_epi32(reinterpret_cast<const int*>(src),slot,4);
#endif
}
template<bool shadow=false> inline Gas decode(I v){
    if constexpr(shadow)return {toF(v&ivec(255)),toF(shr(v,8)&ivec(255)),0,0,0};
    return {toF(v&ivec(255)),toF(shr(v,8)&ivec(255)),toF(shr(v,16)&ivec(63)),toF(shr(v,22)&ivec(31)),toF(shr(v,27))};
}
template<bool shadow=false> __attribute__((always_inline)) inline Gas grid(const Field& f,const Shape& s,float tau,F x,F y,F altitude){
    F z=sat((altitude*1000-s.z0)*(1.f/(s.z1-s.z0)))*(s.d-1);
    F i=floorF(x),j=lo(floorF(y),s.h-2),k=lo(floorF(z),s.d-2);
    F tx=x-i,ty=y-j,tz=z-k;
    I base=addi(addi(toI(i),muli(toI(j),s.stride())),muli(toI(k),s.plane()));
#if defined(__AVX512F__) && !defined(PERI_DYNAMIC_BENCH) && !defined(PERI_SCALAR_FETCH)
    // G43. Coherent rays reuse one voxel or a short contiguous run.
    // Divergent rays fetch adjacent x values together as eight-byte pairs.
// All produce precisely the same 8 integer corner values, including seams.
    const int first=_mm_cvtsi128_si32(_mm512_castsi512_si128(base));
    const bool mono=(_mm512_cmpneq_epi32_mask(base,_mm512_set1_epi32(first))==0);
    const int minimum=_mm512_reduce_min_epi32(base);
    const I offset=_mm512_sub_epi32(base,ivec(minimum));
    // Last trilinear vertex needs a further column. Bound the full load.
    const bool line=(!_mm512_cmpgt_epi32_mask(offset,ivec(14)))&&
         minimum+15+s.stride()+s.plane()<s.size();
    auto sample=[&](const uint32_t* p){
        auto row=[&](int a){
            int d=s.offset+a;
            I b=addi(base,ivec(d));
            I l,r;
            if(mono){
                if(s.w==160){
                    const auto& row=rowFor<false>(p,d+first);
                    auto at=[&](int i){return F(row.low[i])+F(row.delta[i])*tx;};
                    if constexpr(shadow)return Gas{at(0),at(1),0,0,0};
                    return Gas{at(0),at(1),at(2),at(3),at(4)};
                }
                l=ivec(int(p[d+first]));r=ivec(int(p[d+first+1]));
            }else
            if(line){
                I vec=_mm512_loadu_si512(p+d+minimum);
                l=_mm512_permutexvar_epi32(offset,vec);
                r=_mm512_permutexvar_epi32(addi(offset,ivec(1)),vec);
            }else
            {
                I low=_mm512_i32gather_epi64(_mm512_extracti64x4_epi64(b,0),p,4);
                I high=_mm512_i32gather_epi64(_mm512_extracti64x4_epi64(b,1),p,4);
                const I even=_mm512_setr_epi32(0,2,4,6,8,10,12,14,16,18,20,22,24,26,28,30);
                l=_mm512_permutex2var_epi32(low,even,high);
                r=_mm512_permutex2var_epi32(low,addi(even,ivec(1)),high);
            }
            return decode<shadow>(l).lerp(decode<shadow>(r),tx);
        };
#else
    auto sample=[&](const uint32_t* p){
        auto row=[&](int a){
            I b=addi(base,ivec(s.offset+a));
            return decode<shadow>(word(p,b)).lerp(decode<shadow>(word(p,addi(b,ivec(1)))),tx);
        };
#endif
        auto face=[&](int a){return row(a).lerp(row(a+s.stride()),ty);};
        return face(0).lerp(face(s.plane()),tz);
    };
    Gas r=sample(f.current.data());
    if(tau<1.f)r=sample(f.past.data()).lerp(r,tau);
    F norm=1.f/255.f;
    return {sq(r.liquid*norm),r.light*norm,r.tint*(1.f/63),.16f+r.heat*(.72f/31),sq(r.indirect*(1.f/31))};
}
template<bool shadow=false> inline Gas sphere(const Field& f,const Shape& s,float tau,V n,F h){
    F x=frac(.5f+angle(n.x,n.z)*.15915494309f)*s.w;
    F y=sat(.5f+angle(n.y,sqrtF(sq(n.x)+sq(n.z)))*.31830988618f)*(s.h-1);
    return grid<shadow>(f,s,tau,x,y,h);
}
struct Tracer {
    F wet,soot,spin,top;
    inline Tracer lerp(const Tracer& b,F t)const{
        return {mix(wet,b.wet,t),mix(soot,b.soot,t),mix(spin,b.spin,t),mix(top,b.top,t)};
    }
};
// Shallow tracers live on the rotating body grid. The first longitude
// is duplicated in the last column. Latitude samples are cell centered.
// Tracers and backtracking displacement use the same material frame.
// Compute the reduced arctangent once and apply the resolution only
// to the resulting coordinates, keeping the original float operations.
struct Material {
    F longitude,latitude,pole;
};
inline Material material(V n,V east,V axis){
    F u=dot(n,east),v=dot(n,cross(east,axis)),z=dot(n,axis);
    return {frac(.5f+angle(u,v)*.15915494309f),
            .5f+angle(z,sqrtF(sq(u)+sq(v)))*.31830988618f,z};
}
inline Tracer tracers(const Field& f,float tau,Material at){
    using namespace atmosphere;
    F x=at.longitude*plume.w;
    F y=lo(plume.h-1,hi(0,at.latitude*plume.h-.5f));
    F z=at.pole;
    F ix=lo(floorF(x),plume.w-1),iy=lo(floorF(y),plume.h-2);
    F tx=x-ix,ty=y-iy;
    I base=addi(addi(toI(ix),muli(toI(iy),plume.stride())),ivec(plume.offset));
#if defined(__AVX512F__)
    const int first=_mm_cvtsi128_si32(_mm512_castsi512_si128(base));
    const bool mono=!_mm512_cmpneq_epi32_mask(base,ivec(first));

    // Bound a pair of windows around the endpoint addresses. Each is
    // valid for both latitude rows. A lane can use either window only
    // when it also contains the eastern neighbour.
    static_assert(plume.w==2048);
    const int last=_mm_extract_epi32(_mm512_extracti32x4_epi32(base,3),3);
    const int left=std::clamp(first-7,plume.offset,plume.offset+plume.size()-plume.stride()-16);
    const int right=std::clamp(last-7,plume.offset,plume.offset+plume.size()-plume.stride()-16);
    const I colL=_mm512_sub_epi32(base,ivec(left));
    const I colR=_mm512_sub_epi32(base,ivec(right));
    const __mmask16 takeR=_mm512_cmpgt_epu32_mask(colL,ivec(14));
    const bool twin=!(takeR&_mm512_cmpgt_epu32_mask(colR,ivec(14)));
    const I gatherL=_mm512_mask_add_epi32(colL,takeR,colR,ivec(16));
    const I gatherR=addi(gatherL,ivec(1));
#endif
    auto fetch=[&](const uint32_t* src){
#if defined(__AVX512F__)
        auto color=[](I a){
            return Tracer{toF(a&ivec(255)),toF(shr(a,8)&ivec(255)),
                    toF(shr(a,16)&ivec(255)),toF(shr(a,24))};
        };
        auto row=[&](int d){
            auto p=src;
            I b=addi(base,ivec(d)),l,r;
            if(mono){
                const auto& cell=rowFor<true>(p,d+first);
                auto at=[&](int i){return F(_mm512_fmadd_ps(F(cell.delta[i]).v,tx.v,F(cell.low[i]).v));};
                return Tracer{at(0),at(1),at(2),at(3)};
            }else if(twin){
                I a=_mm512_loadu_si512(p+d+left);
                I next=_mm512_loadu_si512(p+d+right);
                l=_mm512_permutex2var_epi32(a,gatherL,next);
                r=_mm512_permutex2var_epi32(a,gatherR,next);
            }else{

                I low=_mm512_i32gather_epi64(_mm512_extracti64x4_epi64(b,0),p,4);
                I high=_mm512_i32gather_epi64(_mm512_extracti64x4_epi64(b,1),p,4);
                const I even=_mm512_setr_epi32(0,2,4,6,8,10,12,14,16,18,20,22,24,26,28,30);
                l=_mm512_permutex2var_epi32(low,even,high);
                r=_mm512_permutex2var_epi32(low,addi(even,ivec(1)),high);

            }

            // This sheet has a power-of-two width. The longitude before
            // wrapping is a single-precision sum of 0.5 and a bounded angle.
            // If its magnitude is below 0.25, the angle term has magnitude
            // at least 0.25. Otherwise the result itself has step >= 2^-25.
            // Thus tx is on a 2^-14 lattice after scaling by 2048. Each
            // delta*tx has at most 22 bits, so a fused multiply-add keeps
            // exactly the same IEEE value as two rounded operations.
            auto a=color(l),c=color(r);
            auto at=[&](F x,F y){return F(_mm512_fmadd_ps((y-x).v,tx.v,x.v));};
            return Tracer{at(a.wet,c.wet),at(a.soot,c.soot),at(a.spin,c.spin),at(a.top,c.top)};
        };
#else
        auto at=[&](int d){
            I a=word(src,addi(base,ivec(d)));
            return Tracer{toF(a&ivec(255)),toF(shr(a,8)&ivec(255)),
                    toF(shr(a,16)&ivec(255)),toF(shr(a,24))};
        };
        auto row=[&](int d){return at(d).lerp(at(d+1),tx);};
#endif
        return row(0).lerp(row(plume.stride()),ty);
    };
    auto r=fetch(f.current.data());
    if(tau<1)r=fetch(f.past.data()).lerp(r,tau);
    F g=smooth(.99998f,.992f,absF(z));
    F k=g*(1.f/255.f);
    return {.5f+k*(r.wet-127.5f),.5f+k*(r.soot-127.5f),
        (2*k)*(r.spin-127.5f),(2*k)*(r.top-127.5f)};
}
inline Tracer tracers(const Field& f,float tau,V n,V east,V axis){
    return tracers(f,tau,material(n,east,axis));
}
template<bool shadow=false> inline Gas giant(const Field& f,float tau,V n,F h,V u,V v,V center){
    using namespace atmosphere;
    // The local storm grid and globe overlap. Both always use the same
    // pair of solver snapshots, regardless of pilot altitude or VM.
    F a=dot(n,u)*(16000.f/3800.f),b=dot(n,v)*(16000.f/2700.f);
    F weight=smooth(.996f,.795f,hi(absF(a),absF(b)))*smooth(.81f,.93f,dot(n,center));
    if(!any(weight>0))return sphere<shadow>(f,globe,tau,n,h);
    Gas local=grid<shadow>(f,eye,tau,sat(.5f+.5f*a)*(eye.w-1),sat(.5f+.5f*b)*(eye.h-1),h);
    if(!any(weight<1))return local;
    auto mixed=sphere<shadow>(f,globe,tau,n,h).lerp(local,weight);
    // At weight=1 the neighbouring lanes may bypass the coarse grid.
    // a+(b-a)*1 is not necessarily b bit for bit.
    const auto mixedLane=weight<1;
    return {sel(mixedLane,mixed.liquid,local.liquid),sel(mixedLane,mixed.light,local.light),
            sel(mixedLane,mixed.tint,local.tint),sel(mixedLane,mixed.heat,local.heat),
            sel(mixedLane,mixed.indirect,local.indirect)};
}
inline Gas planet(int id,float tau,V n,F h){
    using namespace atmosphere;
    return sphere(fields[0],id==0?sea:id==3?basalt:polar,tau,n,h);
}
}
