#pragma once
#include "world-state.hpp"
#include "simd.hpp"
#include "ephemeris.hpp"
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
// Four bytes that start at any byte.
inline I bytes(const void* src,I slot){
#if defined(__AVX512F__)
    return _mm512_i32gather_epi32(slot,src,1);
#else
    return _mm512_i32gather_epi32(reinterpret_cast<const int*>(src),slot,1);
#endif
}
inline I word(const uint32_t* src,I slot){
#if defined(__AVX512F__)
    return _mm512_i32gather_epi32(slot,src,4);
#else
    return _mm512_i32gather_epi32(reinterpret_cast<const int*>(src),slot,4);
#endif
}
template<bool shadow=false> inline Gas decode(I v){
    if constexpr(shadow)return {toF(v&ivec(255)),toF(shr(v,8)&ivec(255)),0,0,0};
    return {toF(v&ivec(255)),toF(shr(v,8)&ivec(255)),toF(shr(v,16)&ivec(63)),toF(shr(v,22)&ivec(31)),toF(shr(v,27))};
}
// Glacia's polar solver publishes root-coded water and secondary
// light. Recover their first moments before spatial or time averaging,
// just as the optical-depth sweep integrates squared pack values.
// Use the same non-negative partition for the eye and the shadow ray.
// Adjacent cells have one slope at their shared edge. The two basis
// functions each integrate to half a cell, so no mass is gained.
inline F polarMix(F f){
    F d=lo(f,1.f-f);
    F t=2.f*d;
    F w=d*t*(2.f-t);
    return sel(f<.5f,w,1.f-w);
}
template<bool shadow=false> inline Gas polarGas(const Field& f,float tau,F x,F y,F altitude){
    static constexpr auto s=atmosphere::polar;
    F z=sat((altitude*1000-s.z0)*(1.f/(s.z1-s.z0)))*(s.d-1);
    F i=lo(floorF(x),s.w-1),j=lo(floorF(y),s.h-2),k=lo(floorF(z),s.d-2);
    I base=addi(addi(toI(i),muli(toI(j),s.stride())),addi(ivec(s.offset),muli(toI(k),s.plane())));
    F u=polarMix(x-i),v=polarMix(y-j);
    int first;
    std::memcpy(&first,&base,sizeof(first));
    const bool mono=all(absF(toF(base)-F(first))<.5f);
    auto epoch=[&](const uint32_t* src){
        auto point=[&](int a){
            Gas p=decode<shadow>(mono?ivec(int(src[first+a])):word(src,addi(base,ivec(a))));
            p.liquid=sq(p.liquid);
            p.indirect=sq(p.indirect);
            return p;
        };
        auto line=[&](int a){return point(a).lerp(point(a+1),u);};
        auto face=[&](int a){return line(a).lerp(line(a+s.stride()),v);};
        return face(0).lerp(face(s.plane()),z-k);
    };
    Gas q=epoch(f.current.data());
    if(tau<1.f)q=epoch(f.past.data()).lerp(q,tau);
    return {q.liquid*(1.f/65025.f),q.light*(1.f/255.f),q.tint*(1.f/63.f),
            .16f+q.heat*(.72f/31.f),q.indirect*(1.f/961.f)};
}
template<bool shadow=false,class Bank=Field> __attribute__((always_inline)) inline Gas grid(const Bank& f,const Shape& s,float tau,F x,F y,F altitude){
    if constexpr(std::is_same_v<Bank,Field>){
        if(s.offset==atmosphere::polar.offset)return polarGas<shadow>(f,tau,x,y,altitude);
    }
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
    const auto loIndex=_mm512_extracti64x4_epi64(base,0);
    const auto hiIndex=_mm512_extracti64x4_epi64(base,1);
    if constexpr(!std::is_same_v<Bank,Field>){
        // The C1 optical lookup spans pressure planes. Fetch all eight
        // corners before decoding them. Exactly dry, transparent corners
        // with no scattering still contribute temperature and tint.
        auto volume=[&](const uint32_t* src){
            struct Row { I l,r; };
            auto fetch=[&](int a){
                const auto* at=src+s.offset+a;
                if(mono)return Row{ivec(int(at[first])),ivec(int(at[first+1]))};
                I low=_mm512_i32gather_epi64(loIndex,at,4);
                I high=_mm512_i32gather_epi64(hiIndex,at,4);
                const I even=_mm512_setr_epi32(0,2,4,6,8,10,12,14,16,18,20,22,24,26,28,30);
                return Row{_mm512_permutex2var_epi32(low,even,high),
                          _mm512_permutex2var_epi32(low,addi(even,ivec(1)),high)};
            };
            const Row a=fetch(0),b=fetch(s.stride()),c=fetch(s.plane()),d=fetch(s.plane()+s.stride());
            const I both=(a.l|a.r)|(b.l|b.r)|(c.l|c.r)|(d.l|d.r);
            auto integrate=[&](auto horizontal){
                return horizontal(a).lerp(horizontal(b),ty).lerp(horizontal(c).lerp(horizontal(d),ty),tz);
            };
            if(!_mm512_test_epi32_mask(both,ivec(shadow?0x0000ffff:0xf800ffff))){
                if constexpr(shadow)return Gas{0,0,0,0,0};
                auto dry=[](I u){return Gas{0,0,toF(shr(u,16)&ivec(63)),toF(shr(u,22)&ivec(31)),0};};
                return integrate([&](Row v){return dry(v.l).lerp(dry(v.r),tx);});
            }
            return integrate([&](Row v){return decode<shadow>(v.l).lerp(decode<shadow>(v.r),tx);});
        };
        Gas r=volume(f.current.data());
        if(tau<1.f)r=volume(f.past.data()).lerp(r,tau);
        F norm=1.f/255.f;
        return {sq(r.liquid*norm),r.light*norm,r.tint*(1.f/63),.16f+r.heat*(.72f/31),sq(r.indirect*(1.f/31))};
    }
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
            }else if(line){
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
// C0's transmitted primary and two scattering orders belong to the
// physical sky at publication. They can be nearly black on what is now
// the sunward face. Reproject the measured extinction of this same air
// at the camera's stellar time. Density and thermodynamics stay raw.
inline bool accelerated(){
    return ephemeris::solarOffset()!=0.&&ephemeris::enabled();
}
inline F primaryCosine(int id,V n){
    auto key=ephemeris::body()==id?ephemeris::sun().key:
             ephemeris::atSolar(id,ephemeris::solarTime()).key;
    return n.x*float(key.x)+n.y*float(key.y)+n.z*float(key.z);
}
// Preserve the two independent optical integrals. The sentinel and
// all 8 words participate in validation across field/session switches.
// Field::columnDepth writes the same 15-bit total at every z for this
// (x,y). Each layer's words retain their own overburden and halo flag.
namespace columnTransfer {
struct Sum {
    F above,total,halo;
    Sum at(Sum b,F t)const{return {mix(above,b.above,t),mix(total,b.total,t),mix(halo,b.halo,t)};}
};
inline Sum unpack(I v){
    return {toF(v&ivec(65535)),toF(shr(v,16)&ivec(32767)),toF(shr(v,31))};
}
template<int mode,bool directOnly>
inline Sum sample(const Field& f,const Shape& s,float tau,I base,F x,F y,F z){
    auto apply=[&](auto read){
        Sum q=read(f.column.data());
        if(tau<1.f)q=read(f.pastColumn.data()).at(q,tau);
        return q;
    };
#if defined(__AVX512F__)
    if constexpr(mode&3){
        int a=_mm_cvtsi128_si32(_mm512_castsi512_si128(base));
        __mmask16 other=_mm512_cmpneq_epi32_mask(base,ivec(a));
        auto pair=[](const uint32_t* p){
            long long x;
            std::memcpy(&x,p,8);
            return x;
        };
        const int u=s.stride(),v=s.plane();
        if constexpr(mode&1){
            if(!other)return apply([&](const uint32_t* data){
                constexpr int channels=directOnly?1:3;
                struct Row {uint32_t raw[8];float edge[channels][8];};
                static thread_local Row row[128]{};
                const uint32_t* p=data+a;
                auto& r=row[(((unsigned(a)*2654435761u)>>25)^unsigned(uintptr_t(data)>>12))&127];
                const long long current[]={pair(p),pair(p+u),pair(p+v),pair(p+u+v)};
                if(std::memcmp(r.raw,current,32)){
                    std::memcpy(r.raw,current,32);
                    constexpr int shift[]={0,16,31},mask[]={65535,32767,1};
                    for(int i=0;i<channels;i++)for(int j=0;j<8;j+=2){
                        int first=(r.raw[j]>>shift[i])&mask[i];
                        int last=(r.raw[j+1]>>shift[i])&mask[i];
                        r.edge[i][j]=float(first);
                        r.edge[i][j+1]=float(last-first);
                    }
                }
                auto read=[&](int i){
                    auto line=[&](int j){return F(r.edge[i][j])+x*r.edge[i][j+1];};
                    const F low=mix(line(0),line(2),y);
                    if(i==1)return low;
                    return mix(low,mix(line(4),line(6),y),z);
                };
                if constexpr(directOnly)return Sum{read(0),0,0};
                else return Sum{read(0),read(1),read(2)};
            });
        }
        if constexpr(mode&2){
            int b=other?_mm_cvtsi128_si32(_mm512_castsi512_si128(_mm512_maskz_compress_epi32(other,base))):a;
            if(!_mm512_mask_cmpneq_epi32_mask(other,base,ivec(b))){
                const I selected=_mm512_maskz_set1_epi32(other,8);
                return apply([&](const uint32_t* data){
                    const uint32_t *l=data+a,*r=data+b;
                    auto code=unpack(_mm512_setr_epi64(
                        pair(l),pair(l+u),pair(l+v),pair(l+u+v),
                        pair(r),pair(r+u),pair(r+v),pair(r+u+v)));
                    auto read=[&](F lane,bool fixed=false){
                        F d=_mm512_mask_sub_ps(lane.v,0xaaaa,lane.v,_mm512_permute_ps(lane.v,0xa0));
                        auto value=[&](int i){return F(_mm512_permutexvar_ps(addi(selected,ivec(i)),d.v));};
                        auto line=[&](int i){return value(i)+value(i+1)*x;};
                        F low=mix(line(0),line(2),y);
                        if(fixed)return low;
                        return mix(low,mix(line(4),line(6),y),z);
                    };
                    if constexpr(directOnly)return Sum{read(code.above),0,0};
                    else return Sum{read(code.above),read(code.total,true),read(code.halo)};
                });
            }
        }
    }
#endif
    return apply([&](const uint32_t* data){
        auto point=[&](int a){
            I bits=word(data,addi(base,ivec(a)));
            if constexpr(directOnly)return Sum{toF(bits&ivec(65535)),0,0};
            else return unpack(bits);
        };
        auto line=[&](int a){return point(a).at(point(a+1),x);};
        auto face=[&](int a){return line(a).at(line(a+s.stride()),y);};
        return face(0).at(face(s.plane()),z);
    });
}
template<int mode,bool directOnly>
inline void irradiate(const Field& f,const Shape& s,float tau,I base,F x,F y,F z,
                      F mu,F& direct,F& diffuse){
    auto q=sample<mode,directOnly>(f,s,tau,base,x,y,z);
    F top=q.above*(1.f/2048.f);
    // The source is shared across 160x80, with a much smaller vertical
    // extent. This plane-parallel estimate drops the horizontal drift of
    // the old ray. Keep the upstream lower bound on grazing incidence.
    auto beer=[](F tau){
        F h=.25f*tau;
        F a=1.f/(1.f+h*(1.f+h*(.5f+h*(1.f/6.f+h*(1.f/24.f+h*(1.f/120.f))))));
        return sq(sq(a));
    };
    F cosine=hi(.17f,mu);
    F beam=beer(top/cosine);
    F fill=0;
    if(!directOnly&&(!(mode&4)||any(absF(q.halo)>0))){
        F bottom=hi(0,(q.total-q.above)*(1.f/2048.f));
        // Two hemispheres with incidence cosine 1/2. Limit multiple scatter
        // by the fraction escaping from either boundary and by absorption.
        const float albedo=s.offset==atmosphere::basalt.offset?.65f:.938f;
        F zenith=hi(0,mu);
        F source=smooth(-.065f,.114856f,mu)*(.46f+.54f*zenith);
        F sky=.055f+.32f*zenith;
        F down=beer(2.f*top),up=beer(2.f*bottom);
        F intercepted=.5f*albedo*(2.f-down-up);
        F reflected=0;
        if(!(mode&4)||any(source>0)){
            F lower=beam*(2.f*cosine/(2.f*cosine+1.f))*(1.f-up*beer(bottom/cosine));
            F upper=(top/3.f)*(beam+down+4.f*sqrtF(beam*down));
            reflected=source*(upper+lower);
        }
        F incoming=.5f*albedo*(sky*down+reflected);
        fill=sat(incoming*(1.f+intercepted))*sq(q.halo);
    }
    // The archived model is exact when a continuous shift starts.
    // Use a smooth handover during the first few degrees of rotation.
    const int id=s.offset==0?0:s.offset==atmosphere::basalt.offset?3:4;
    const double arc=std::abs(ephemeris::solarOffset())*ephemeris::fast*ephemeris::table[id].spin;
    const F blend=smooth(0.f,.47f,float(arc));
    direct=mix(direct,beam,blend);
    if constexpr(!directOnly)diffuse=mix(diffuse,fill,blend);
}
}
template<bool directOnly=false> inline void reproject(const Field& f,const Shape& s,float tau,F x,F y,F altitude,
                      F mu,F& direct,F& diffuse){
    if(f.column.empty()||(tau<1.f&&f.pastColumn.empty()))return;
    F z=sat((altitude*1000-s.z0)*(1.f/(s.z1-s.z0)))*(s.d-1);
    F i=lo(floorF(x),s.w-1),j=lo(floorF(y),s.h-2),k=lo(floorF(z),s.d-2);
    const I base=addi(addi(toI(i),muli(toI(j),s.stride())),addi(ivec(s.offset),muli(toI(k),s.plane())));
#if defined(__AVX512F__)
    static const bool packed=[](){
        const char* text="1";
        return text&&std::atoi(text)==1;
    }();
    if(packed)return columnTransfer::irradiate<7,directOnly>(f,s,tau,base,x-i,y-j,z-k,mu,direct,diffuse);
#endif
    columnTransfer::irradiate<0,directOnly>(f,s,tau,base,x-i,y-j,z-k,mu,direct,diffuse);
}
template<bool shadow=false,bool physical=false,class Bank=Field,bool directOnly=false> inline Gas sphere(const Bank& f,const Shape& s,float tau,V n,F h){
    F x=frac(.5f+angle(n.x,n.z)*.15915494309f)*s.w;
    F y=sat(.5f+angle(n.y,sqrtF(sq(n.x)+sq(n.z)))*.31830988618f)*(s.h-1);
    auto gas=grid<shadow>(f,s,tau,x,y,h);
    if constexpr(!physical&&std::is_same_v<Bank,Field>){
        if(s.w==atmosphere::sea.w&&accelerated()){
            const int id=s.offset==0?0:s.offset==atmosphere::basalt.offset?3:4;
            reproject<directOnly>(f,s,tau,x,y,h,primaryCosine(id,n),gas.light,gas.indirect);
        }
    }
    return gas;
}
// Ground shading reads only the transmitted beam. Keep the archived
// interpolation and stellar handover, skipping both scattering orders.
inline F transmission(const Field& f,const Shape& s,float tau,V n,F h){
    return sphere<true,false,Field,true>(f,s,tau,n,h).light;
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
template<bool shadow=false,class Bank=Field> inline Gas giant(const Bank& f,float tau,V n,F h,V u,V v,V center){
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
