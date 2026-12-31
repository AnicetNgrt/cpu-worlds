#pragma once
#include <cstddef>
#include <cstdint>

// A level describes the same field on twice the support in each axis.
// Inputs are additive quantities: areas, premultiplied linear power,
// extinction, or mass. Classify a surface before integrating, and divide
// by covered area only after retrieval. No level has a second source.
namespace peri::footprint {
template<class T> constexpr T sum(T a,T b,T c,T d){
    return (a+b)+(c+d);
}
template<class T> constexpr T mean(T a,T b,T c,T d){
    return sum(a,b,c,d)*.25f;
}
// Row-major coordinates of all complete 2 by 2 boxes. The caller owns
// the storage, including any pitch, boundary extension and packing.
template<class Read,class Write> inline void reduce(int width,int height,Read read,Write write){
    for(int y=0;y<height;y+=2)for(int x=0;x<width;x+=2)
        write(x/2,y/2,mean(read(x,y),read(x+1,y),read(x,y+1),read(x+1,y+1)));
}

// Exact areas of four byte fields on a 2:1 grid. Channel 0 has twice
// the resolution along each axis. A word at the first level still fits
// in a single gather: keep the low two bits separately. For deeper
// levels store integer sums only. No rounded value feeds a parent.
template<unsigned Width> struct Field {
    static_assert(Width>=4 && Width<=4096 && !(Width&(Width-1)));
    static constexpr int levels=__builtin_ctz(Width);
    static constexpr size_t count(int k){return size_t(Width>>k)*(Width>>k)/2;}
    static constexpr size_t words(int k){
        // Extra padding for a four-byte gather starting at the last byte.
        return k==0 ? count(0)+(count(0)+3)/4+1 : count(k)*(k<=3?2:4);
    }
    static constexpr size_t space=[]{
        size_t n=0;
        for(int k=0;k<levels;++k)n+=words(k);
        return n;
    }();
    // A total represents 4^(k+1) samples, at most 255 * 4096^2.
    static constexpr float weight(int k){return 1.f/float(4u<<(2*k));}
    struct Total {
        uint32_t a,b,c,d;
        constexpr Total operator+(Total q)const{return {a+q.a,b+q.b,c+q.c,d+q.d};}
    };
    static inline Total read(const uint32_t* p,int k,size_t i){
        const size_t n=count(k);
        const uint32_t q=p[i];
        if(!k)return {4*(q&255)+reinterpret_cast<const uint8_t*>(p+n)[i],
                      4*((q>>8)&255),4*((q>>16)&255),4*(q>>24)};
        if(k<=3)return {q&65535,q>>16,p[n+i]&65535,p[n+i]>>16};
        return {q,p[n+i],p[2*n+i],p[3*n+i]};
    }
    // p begins with one packed word per coarse input cell. The first
    // byte is reconstructed from all four fine samples, including ties.
    static void build(uint32_t* p,const uint8_t* fine,size_t pitch){
        auto* low=reinterpret_cast<uint8_t*>(p+count(0));
        for(unsigned y=0;y<Width/2;y++)for(unsigned x=0;x<Width;x++){
            const size_t i=y*Width+x;
            const auto* f=fine+2*y*pitch+2*x;
            const unsigned v=sum<unsigned>(f[0],f[1],f[pitch],f[pitch+1]);
            p[i]=(p[i]&~255u)|(v>>2);
            low[i]=uint8_t(v&3);
        }
        for(int k=1;k<levels;++k){
            const int w=Width>>k;
            const size_t n=count(k);
            uint32_t* next=p+words(k-1);
            for(int y=0;y<w/2;y++)for(int x=0;x<w;x++){
                const size_t from=4*w*y+2*x,i=w*y+x;
                const auto at=[&](size_t j){return read(p,k-1,from+j);};
                const Total t=sum(at(0),at(1),at(2*w),at(2*w+1));
                if(k<=3){
                    next[i]=t.a|(t.b<<16);
                    next[n+i]=t.c|(t.d<<16);
                }else{
                    next[i]=t.a;next[n+i]=t.b;next[n*2+i]=t.c;next[n*3+i]=t.d;
                }
            }
            p=next;
        }
    }
};
}
