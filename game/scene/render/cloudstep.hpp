#pragma once
#include <memory>
#include "marine.hpp"
namespace peri::met {
// A smooth attenuation estimates the part of center-sampled value
// noise correlated with the segment average. Account for the remaining
// second moment before the nonlinear condensation and light responses.
// Rays carry half a pixel. A cloud is averaged over the whole one: what is smaller counts as a share of cover,
// through the variance that every filter hands on.
inline constexpr float wholePixel=2.f;
// Strength of light and shade on a cell of cloud. From far its sunlit and its shaded side share a few pixels and
// cover each other; from near they are seen apart. footprint: half a pixel at the cloud, in 1000 km.
inline F sides(F footprint,float far,float near){return mix(F(far),F(near),smooth(.0004f,.00005f,footprint));}
struct Segment {
    F width;
    F variance=0;
    // Width of the step from clear air to full cloud, as a share of .61. A field whose cells are weaker needs a
    // narrower one, or its clouds become a veil without a body.
    float edge=1;
    inline F spread()const{return sqrtF(1+6.190f/(edge*edge)*variance);}
    inline F weight(float rate,float scale,F level=1){
        F x=sq(width*rate);
        F w=1/(1+x);
        variance=variance+(1-sq(w))*(scale*scale)*sq(level);
        return w;
    }
    inline F resolve(F coord,F& missing)const{
        // Smoothstep is a scaled Beta(2,2) CDF with variance w^2/20.
        // Trilinear value noise with independent centered uniform corners
        // has variance (26/35)^3/3 after cubic interpolation.
        F gain=1/spread();
        missing=1-sq(gain);
        return .213f+(coord-.213f)*(gain*(1/edge));
    }
};
// Near a volcanic or icy cloud, a packet normally shares all eight
// physical nodes. Interpolate time once at each node, validate both
// epochs by contents and evaluate the spatial lerps in the same order
// as the general gather path. Values remain in quantized units until
// the last interpolation. Sea humidity has a distinct packed channel.
struct Condensate {
    static Marine::Point<float> unpack(uint32_t v){
        return {float(v&255),float((v>>8)&255),float((v>>22)&31),float(v>>27)};
    }
    static Marine::Point<F> unpack(I v){
        return {toF(v&ivec(255)),toF(shr(v,8)&ivec(255)),toF(shr(v,22)&ivec(31)),toF(shr(v,27))};
    }
    // Exposure changes the direct and indirect sources, but not the
    // condensed mass. Save the original lookup address and solar angle
    // and integrate these two channels only after proving visible opacity.
    struct Lighting {
        int id;
        float tau;
        F x,y,h,mu;
        inline void resolve(F& direct,F& bounce)const{
            if(!accelerated())return;
            const auto s=id==3?atmosphere::basalt:atmosphere::polar;
            reproject(atmosphere::fields[0],s,tau,x,y,h,mu,direct,bounce);
        }
    };
    static inline Marine read(int id,float tau,Column::UV uv,F h,F mu,Lighting* pending=nullptr){
        const auto s=id==3?atmosphere::basalt:atmosphere::polar;
        F x=uv.u*s.w,y=uv.v*(s.h-1);
        const auto& f=atmosphere::fields[0];
        F z=sat((h*1000-s.z0)*(1.f/(s.z1-s.z0)))*(s.d-1);
        F i=lo(floorF(x),s.w-1),j=lo(floorF(y),s.h-2),k=lo(floorF(z),s.d-2);
        I base=addi(addi(toI(i),muli(toI(j),s.stride())),addi(ivec(s.offset),muli(toI(k),s.plane())));
        int row=0;
        std::memcpy(&row,&base,sizeof(int));
        F u=x-i,v=y-j,w=z-k;
        Marine out;
        if(all(absF(toF(base)-float(row))<.5f)){
            static thread_local auto cache=std::make_unique<Marine::Slab[]>(512);
            auto& box=cache[row&511];
            uint32_t words[16];
            auto copy=[&](const uint32_t *source,uint32_t* dst){
                auto pair=[&](int k,int at){std::memcpy(dst+k,source+row+at,2*sizeof(uint32_t));};
                pair(0,0);pair(2,s.stride());pair(4,s.plane());pair(6,s.plane()+s.stride());
            };
            copy(f.current.data(),words);
            if(tau<1.f)copy(f.past.data(),words+8);
            int size=tau<1.f?64:32;
            if(box.age!=tau||std::memcmp(words,box.words,size)){
                std::memcpy(box.words,words,size);box.age=tau;
                for(int l=0;l<8;l++){
                    auto a=unpack(words[l]);
                    if(tau<1.f)a=unpack(words[l+8]).lerp(a,tau);
                    box.corners[l]=a;
                }
            }
            out=box.lookup(u,v,w);
        }else{
#if defined(__AVX512F__)
            // A single compact vertical column covers any three
            // adjacent pressure cells. Decode its sixteen corners
            // once, then permute exact values into the eight lerps.
            const I horizontal=addi(toI(i),muli(toI(j),s.stride()));
            const int col=_mm_cvtsi128_si32(_mm512_castsi512_si128(horizontal));
            const I height=toI(k);
            const int loZ=std::min(s.d-4,_mm512_reduce_min_epi32(height));
            const I layer=_mm512_sub_epi32(height,ivec(loZ));
            if(s.d>=4&&!_mm512_cmpneq_epi32_mask(horizontal,ivec(col))&&
               !_mm512_cmpgt_epi32_mask(layer,ivec(2))){
                const int start=s.offset+col+loZ*s.plane();
                auto read=[&](const uint32_t* src){
                    auto edge=[&](int z,int y){
                        long long bits;
                        std::memcpy(&bits,src+start+z*s.plane()+y*s.stride(),8);
                        return bits;
                    };
                    return unpack(_mm512_set_epi64(edge(3,1),edge(3,0),edge(2,1),edge(2,0),
                            edge(1,1),edge(1,0),edge(0,1),edge(0,0)));
                };
                auto p=read(f.current.data());
                if(tau<1.f)p=read(f.past.data()).lerp(p,tau);
                const I slot=_mm512_slli_epi32(layer,2);
                auto point=[&](int i){
                    const I idx=addi(slot,ivec(i));
                    auto pick=[&](F a){return F(_mm512_permutexvar_ps(idx,a.v));};
                    return Marine{pick(p.q),pick(p.l),pick(p.t),pick(p.b)};
                };
                auto line=[&](int a){return point(a).lerp(point(a+1),u);};
                auto face=[&](int a){return line(a).lerp(line(a+2),v);};
                out=face(0).lerp(face(4),w);
            }else
#endif
            {
                auto node=[&](int offset){
                    I index=addi(base,ivec(offset));
                    auto q=unpack(word(f.current.data(),index));
                    if(tau<1.f)q=unpack(word(f.past.data(),index)).lerp(q,tau);
                    return Marine{q.q,q.l,q.t,q.b};
                };
                auto line=[&](int i){return node(i).lerp(node(i+1),u);};
                auto face=[&](int i){return line(i).lerp(line(i+s.stride()),v);};
                out=face(0).lerp(face(s.plane()),w);
            }
        }
        constexpr float inv=1.f/255.f;
        Marine result{sq(out.liquid*inv),out.light*inv,.16f+out.heat*(.72f/31.f),sq(out.indirect*(1.f/31.f))};
        if(pending)*pending={id,tau,x,y,h,mu};
        else if(accelerated())reproject(f,s,tau,x,y,h,mu,result.light,result.indirect);
        return result;
    }
};
} // namespace peri::met
