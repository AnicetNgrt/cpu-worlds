// Verify exact chart sharing and every humidity sample on all six faces.
// Build with the same headers and flags as cloud_prefix.cpp.
#include <cmath>
#include <cstring>
#include <algorithm>
#include <cstdio>
#include "core.h"
#include "simd.hpp"
#include "daylight.hpp"
#include <atomic>
#include <memory>
#include <mutex>
#include <sched.h>
#include <stdexcept>
#include <string>
#include <vector>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
namespace peri {
#include "airbank.hpp"
#include "near-sky.hpp"
namespace pelagic {
#include "radial.hpp"
}
// Keep the meteorological input fixed while the sample path moves.
namespace nearsky { inline void condensed(I,double,F& low,F& high){low=high=F(1.f);} }
#include "near-sky-read.hpp"
}

using namespace peri;
using namespace peri::nearsky;
int main(){
    if(!nearsky::there()){std::fprintf(stderr,"Set PERI_NEAR_SKY to the worker volume.\n");return 2;}
    const Sky& s=sky();
    long long checked=0,bad=0,reused=0,wet=0;
    const int row=s.line();
    #pragma omp parallel for reduction(+:checked,bad,reused,wet) schedule(static)
    for(int id=0;id<s.count();id+=16){
      for(int deck=0;deck<2;deck++){
        const int n=std::min(16,s.count()-id);
        const Mask live=Mask((1u<<n)-1);
        const I at=addi(ivec(id),_mm512_setr_epi32(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15));
        Round probe(s,s.head.time);
        probe.enter(at,live);
        const auto& q=probe.at(deck,0,live);
        alignas(64) int kinds[16],turns[16];
        _mm512_store_si512(kinds,q.kind);_mm512_store_si512(turns,q.turn);
        for(int j=0;j<n;j++){
            const int h=id+j;
            Piece expected;
            s.make(deck,h,expected);
            const auto code=s.owner[deck][h];
            const Piece& v=s.charts[code&Sky::keyMask];
            bad+=((expected.tag^v.tag)&~0x3f00u)!=0;
            bad+=((expected.tag^(code>>16))&0x3f00u)!=0;
            bad+=std::memcmp(&v,&expected,offsetof(Piece,tag))!=0;
            for(int k=0;k<15;k++){
                const auto* raw=reinterpret_cast<const char*>(&expected);
                alignas(64) float lanes[16];
                _mm512_store_ps(lanes,q.q[k].v);
                if(k==6||k==7){
                    float value;
                    std::memcpy(&value,raw+4*k,4);
                    bad+=lanes[j]!=value;
                }else bad+=std::memcmp(&lanes[j],raw+4*k,4)!=0;
            }
            bad+=kinds[j]!=int(expected.tag&15)||turns[j]!=int((expected.tag>>4)&15);
            const int x=h%row,y=(h/row)%row;
            if(expected.rise>0.f)for(int e=0;e<9;e++){
                const int dx=e%3-1,dy=e/3-1;
                if((x+dx>=0&&x+dx<row)&&(y+dy>=0&&y+dy<row)){
                    const auto cover=(s.cover[h+dx+dy*row]>>(8*deck))&255;
                    const int w=s.head.weather;
                    const int i=x+dx,j=y+dy,f=h/(row*row);
                    const double a=(2*i-1)/double(w)-1,b=(2*j-1)/double(w)-1;
                    const auto o=(i<1||j<1||i>w||j>w)
                        ?cube::locate(cube::direction(f,a,b)):cube::Spot{f,a,b};
                    const auto& p=s.place(o.face,int((o.a+1)*.5*w),int((o.b+1)*.5*w));
                    bad+=cover!=(deck?p.highCover:p.cover);
                    ++wet;
                }
            }
            ++checked;
            if(j&&((s.owner[deck][h-1]^code)&Sky::keyMask)==0)++reused;
        }
      }
    }
    const size_t bytes=sizeof(Piece)*s.charts.size()+sizeof(unsigned)*2*s.owner[0].size()+sizeof(uint16_t)*s.cover.size();
    std::printf("Checked %lld cell transforms, %zu unique, %lld adjacent owners shared, %lld cover samples, %lld mismatches, %.2f MiB with indices.\n",checked,s.charts.size(),reused,wet,bad,bytes/1048576.);
    return checked!=2ll*s.count()||bad;
}
