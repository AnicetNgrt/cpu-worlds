#pragma once
// Shared worker and solver ABI. This file is also included in the dispatch TU.
// Keep the storage outside the renamed SIMD namespace so wide and narrow
// kernels always see the same particle and column state.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <vector>
#include <memory>
#include <cstdlib>
#include <utility>
namespace synoptic {
constexpr unsigned width=640,height=320,pitch=width+1;
constexpr unsigned cells=pitch*height;
constexpr unsigned planes(unsigned channel){return channel==3?6u:channel==4?8u:0u;}
constexpr double period=6.4,step=256.;
constexpr std::uint32_t marker=0x31524941u; // AIR1
struct Header {
    std::uint32_t magic,sequence;
    std::uint16_t version;
    std::uint8_t channel,planes;
    std::uint16_t columns,rows;
    double seconds;
    std::uint32_t words,seed;
};
static_assert(sizeof(Header)==32 && offsetof(Header,seconds)==16,"unexpected model packing");
constexpr std::size_t bytes(unsigned channel){
    return planes(channel)?sizeof(Header)+planes(channel)*cells*sizeof(std::uint32_t):0;
}
static_assert(bytes(3)==4922912 && bytes(4)==6563872,"model size");
constexpr Header describe(unsigned channel,unsigned sequence,unsigned seed){
    return {marker,sequence,1,std::uint8_t(channel),std::uint8_t(planes(channel)),width,height,
            step*(double(sequence)-1.),cells*planes(channel),seed};
}
#include "airmass.hpp"
struct Field {
    Header header{};
    // Local to the worker. Follow the actual storage through swaps
    // and replay, even when two commits carry the same model step.
    unsigned provenance=0;
    double second=0.;
    std::vector<std::uint32_t> raw;
    // Derived once when the command thread installs a hydrometeor
    // field. Each word stores effective extinction and the optical
    // depth of a vertical ray above the cell's physical centre.
    std::vector<std::uint32_t> beam;
    // The local rain and the optical mass above it travel with the
    // same physical cells as the condensate, from orbit to the surface.
    // These pages derive entirely from the already-committed S4 payload.
    std::vector<std::uint32_t> fallout;
    // A conservative upper altitude for each bilinear stencil.
    // The high half is fallout (including its integrated optical
    // column), the low half is suspended extinction. Units are m.
    std::vector<std::uint32_t> ceiling;
    // The two Pelagos circulation fields are stationary during a
    // worker command. Store the endpoints of each horizontal interval
    // as the left value and its signed forward difference. Mass is
    // decoded first, preserving the original edge interpolation.
    struct FrontEdge {float a,b,c,d,da,db,dc,dd;};
    std::vector<FrontEdge> edges;
    // Derived independently at each S3 endpoint. They travel with the
    // immutable field through the ordinary commit and replay swaps.
    std::vector<uint32_t> folded,displacement;
    std::vector<uint32_t> filtered;
    struct WindEdge {float x,y,dx,dy;};
    std::vector<WindEdge> windEdges;
    void velocity(){
        // A wind code is an integer m/s. Reconstruct the pressure-scale
        // velocity before a long trace would turn a one-code change into
        // a jump of many kilometres. This unit-sum binomial filter uses
        // 16-bit sums for each component and the longitude seam is exact.
        filtered.resize(cells);
        windEdges.resize(cells);
        std::vector<uint32_t> rows(cells);
        auto u=plane(0);
        auto sum=[](uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t e){
            return a+4*b+6*c+4*d+e;
        };
        // Only four samples straddle the seam. Keeping the rest contiguous
        // lets the compiler vectorize without per-tap wrapping or gathers.
        auto horizontal=[&](uint32_t* row,const uint32_t* u){
            auto packed=[](uint32_t v){return (v&255u)+((v&65280u)<<8);};
            auto boundary=[&](unsigned i){
                auto at=[&](unsigned k){return packed(u[k%width]);};
                return sum(at(i-2),at(i-1),at(i),at(i+1),at(i+2));
            };
            row[0]=boundary(width);row[1]=boundary(width+1);
            for(unsigned i=2;i<width-2;i++)
                row[i]=sum(packed(u[i-2]),packed(u[i-1]),packed(u[i]),packed(u[i+1]),packed(u[i+2]));
            row[width-2]=boundary(width-2);row[width-1]=boundary(width-1);
            row[width]=row[0];
        };
        // Filter independent rows first. The barrier before the
        // latitude pass makes all five input rows available.
        #ifdef _OPENMP
        #pragma omp parallel
        #endif
        {
            #ifdef _OPENMP
            #pragma omp for schedule(static)
            #endif
            for(unsigned j=0;j<height;j++){
                horizontal(rows.data()+j*pitch,u+j*pitch);
            }
            #ifdef _OPENMP
            #pragma omp for schedule(static)
            #endif
            for(int j=0;j<int(height);j++){
                auto at=[&](int dy){return rows.data()+pitch*std::clamp(j+dy,0,int(height)-1);};
                auto a=at(-2),b=at(-1),c=at(0),d=at(1),e=at(2);
                for(unsigned i=0;i<pitch;i++)
                    filtered[j*pitch+i]=sum(a[i],b[i],c[i],d[i],e[i]);
                // Bilinear sampling can use exact differences of 16-bit integers.
                // The duplicated final longitude is only used as a right endpoint.
                auto row=filtered.data()+j*pitch;
                for(unsigned i=0;i<width;i++){
                    float x=float(row[i]&65535u),y=float(row[i]>>16);
                    windEdges[j*pitch+i]={x,y,float(row[i+1]&65535u)-x,float(row[i+1]>>16)-y};
                }
            }
        }
    }
    void circulation(){
        if(header.channel!=3)return;
        velocity();
        if(airmass::enabled()){
            airmass::solve(plane(0),plane(1),filtered.data(),folded);
            airmass::backward(filtered.data(),displacement,header.seconds);
        }
        float drops[256];
        for(int i=0;i<256;i++){
            float r=.63f*float(i)/(i==255?1.f:float(255-i));
            drops[i]=r*r;
        }
        edges.resize(cells*4);
        // Each component has its own output. All must be ready
        // before publication, and each can be prepared independently.
        #ifdef _OPENMP
        #pragma omp parallel
        #endif
        {
            for(unsigned j=0;j<4;j++){
                auto decode=[&](uint32_t v){
                    float c=float((v>>16)&255u),d=float(v>>24);
                    return FrontEdge{float(v&255u),float((v>>8)&255u),j?drops[int(c)]:c,j?drops[int(d)]:d,0,0,0,0};
                };
                // Keep both local wind channels and all three humidity planes.
                // The fourth and sixth raw planes belong to the other two worlds.
                auto src=plane(j<2?j:2*j-1);
                auto dst=edges.data()+cells*j;
                #ifdef _OPENMP
                #pragma omp for schedule(static) nowait
                #endif
                for(unsigned i=0;i<cells-1;i++){
                    auto a=decode(src[i]),b=decode(src[i+1]);
                    dst[i]={a.a,a.b,a.c,a.d,b.a-a.a,b.b-a.b,b.c-a.c,b.d-a.d};
                }
            }
        }
    }
    void optical(){
        if(header.channel==3){circulation();return;}
        if(header.channel!=4)return;
        beam.resize(raw.size());fallout.resize(raw.size());ceiling.resize(cells);
        struct CrossSections {
            uint32_t q[65536];
            float rain[8][256],snow[8][256];
            CrossSections(){
                float base[256];
                for(int i=0;i<256;i++){
                    float a=.63f*i/(i==255?1:255-i);
                    base[i]=a*a;
                    constexpr float pressure[]={320,1060,2055,3400,5190,7545,10640,14800};
                    for(int k=0;k<8;k++){
                        float correction=std::fmin(1.37f,std::exp(pressure[k]/27440.f));
                        float speed=(4.07f+3.46f*base[i]/(.178f+base[i]))*correction;
                        float water=std::fmin(161.f,base[i]*(k?speed:6.1f)*3.6f);
                        float solid=std::fmin(61.f,base[i]*(k?correction:1.f)*1.26f*3.6f);
                        rain[k][i]=.74f*182.33f*std::pow(water,.63f);
                        snow[k][i]=.74f*653.f*std::pow(solid,.84f);
                    }
                }
                for(unsigned i=0;i<65536;i++){
                    float sigma=(1.50e6f/13.8f)*base[i&255u]+(1.635e6f/37.f)*base[i>>8];
                    // Poisson cloud crossings with exponential widths.
                    // A saturated crossing adds one optical unit. Thin
                    // droplets retain their linear mass contribution.
                    float c=sigma/(3390.f+sigma);
                    q[i]=uint16_t(c*65535.f+.5f);
                }
            }
        };
        static const CrossSections cross{};
        // Half-layer depths in one part per 1800, scaled by 16 bits.
        // Each layer has a known width. The largest possible accumulated
        // full depth is below 50,000, so no saturation is necessary.
        constexpr unsigned factor[]={1811,2377,3254,4358,5773,7555,9960,13582};
        // March downwards through the paired control volumes in small
        // strips so the running optical integral stays in L1.
        constexpr int block=64;
        static_assert(cells%block==0);
        // A nonzero control volume contributes up to the centre of
        // the next level. Round each cutoff upwards including one
        // extra metre for evaluation and interpolation roundoff.
        constexpr unsigned at[]={8851,9846,11191,12981,15336,18431,22591,60000};
        // The worker has drained all camera jobs. Each strip owns
        // the complete integral of its columns. Descending once lets
        // the first nonzero cell set the ceiling for each quantity.
        #ifdef _OPENMP
        #pragma omp parallel for schedule(static)
        #endif
        for(unsigned j=0;j<cells;j+=block){
            alignas(64) unsigned sum[block]{},clouds[block]{},rain[block]{};
            alignas(64) float over[block]{},above[block]{};
            constexpr float halfDepth[]={.0003700f,.0004975f,.0006725f,.0008950f,.0011775f,.0015475f,.0020800f,.0012000f};
            for(int k=7;k>=0;k--){
                const auto* src=raw.data()+k*cells+j;
                auto* dst=beam.data()+k*cells+j;
                auto* water=fallout.data()+k*cells+j;
                #ifdef _OPENMP
                #pragma omp simd
                #else
                #pragma GCC ivdep
                #endif
                for(unsigned i=0;i<block;i++){
                    unsigned porous=cross.q[src[i]&65535u];
                    unsigned tau=(porous*factor[k]+32768u)>>16;
                    unsigned sky=sum[i]+(tau>>1);
                    sum[i]+=tau;
                    dst[i]=porous|(sky<<16);
                    float sigma=cross.rain[k][(src[i]>>16)&255u]+0.420000f*cross.snow[k][src[i]>>24];
                    over[i]+=(sigma+above[i])*halfDepth[k];
                    above[i]=sigma;
                    // The lookup tables above are finite and nonnegative.
                    // Min has the same saturation semantics on every lane.
                    unsigned optical=unsigned(std::min(65535.f,over[i]*512.f+.5f));
                    water[i]=unsigned(std::min(65535.f,sigma*3.25f+.5f))|(optical<<16);
                    if((porous!=0)&(clouds[i]==0))clouds[i]=at[k];
                    if((water[i]!=0)&(rain[i]==0))rain[i]=at[k];
                }
            }
            for(unsigned i=0;i<block;i++)ceiling[j+i]=clouds[i]|rain[i]<<16;
        }
        // Positive-neighbour dilation. Scan in ascending order to
        // ensure a read never includes a previously dilated stencil.
        auto join=[](uint32_t a,uint32_t b){
            return std::max(a&65535u,b&65535u)|std::max(a&0xffff0000u,b&0xffff0000u);
        };
        for(unsigned i=0;i+642<cells;i++){
            uint32_t a=join(ceiling[i],ceiling[i+1]);
            uint32_t b=join(ceiling[i+641],ceiling[i+642]);
            ceiling[i]=join(a,b);
        }
    }
    const std::uint32_t* plane(unsigned k)const{return raw.data()+k*cells;}
};
struct Interval {
    Field past,current;
    unsigned revision=0;
    explicit operator bool()const{return current.header.sequence!=0;}
    bool hasPrevious()const{return past.header.sequence!=0;}
    double weight(double second)const{
        if(!hasPrevious() || !(second<current.second))return 1.;
        if(second<=past.second)return 0.;
        return (second-past.second)/(current.second-past.second);
    }
};
inline Interval circulation,hydrometeors;
inline Interval& interval(unsigned channel){return channel==3?circulation:hydrometeors;}
inline unsigned revision(){return circulation.revision+hydrometeors.revision;}
// Called under the same worker write barrier as the compact C0/C1 fields.
// The bus owns envelope integrity. Check all inner layout values here before
// changing either endpoint. Dropped samples are legal. An older sample may
// only replace the prior endpoint with the same model seed.
inline bool commit(unsigned channel,double effectiveWorldSecond,const void* data,std::size_t size){
    if(!data||!planes(channel)||size!=bytes(channel)||!std::isfinite(effectiveWorldSecond))return false;
    Header h{};
    std::memcpy(&h,data,sizeof(h));
    const auto expected=describe(channel,h.sequence,h.seed);
    if(!h.sequence || std::memcmp(&h,&expected,sizeof(h)))return false;
    auto& q=interval(channel);
    bool previous=q&&effectiveWorldSecond<q.current.second;
    if(previous&&(h.seed!=q.current.header.seed||h.sequence>=q.current.header.sequence))return false;
    if(previous&&q.hasPrevious()&&effectiveWorldSecond<q.past.second)return false;
    if(q&&!previous&&effectiveWorldSecond>q.current.second){
        if(h.seed==q.current.header.seed&&h.sequence>q.current.header.sequence)std::swap(q.past,q.current);
        else q.past.header={};
    }
    Field& dst=previous?q.past:q.current;
    dst.raw.resize(h.words);
    std::memcpy(dst.raw.data(),static_cast<const std::uint8_t*>(data)+sizeof(h),size-sizeof(h));
    dst.header=h;
    dst.optical();
    dst.second=effectiveWorldSecond;
    if(!previous&&q.hasPrevious()&&(q.past.header.seed!=h.seed||q.past.header.sequence>=h.sequence))q.past.header={};
    dst.provenance=++q.revision;
    return true;
}
inline void clear(unsigned channel){
    if(!planes(channel))return;
    auto& q=interval(channel);
    q.past.header={};
    q.current.header={};
    ++q.revision;
}
} // namespace synoptic
namespace peri::air {
using synoptic::commit;
using synoptic::clear;
using synoptic::revision;
using synoptic::interval;
using synoptic::bytes;
}
