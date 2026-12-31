#pragma once
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "simd.hpp"

// How much it rains on Pelagos in a year, how much the sun could dry, and how bare that leaves the ground.
// The air, the sea and the rain were simulated on this planet's own land, spin and sun, then written into one file:
// planets/live/climate.cpp and maps.cpp. Everything that asks for rain or dryness reads yearly().
//
//   peri::rain::Year<F> r = peri::rain::yearly(n);          16 points, n of any length
//   peri::rain::Year<double> r = peri::rain::yearly(x,y,z);  one point, the same numbers
//
// Sand has its own layer: peri::rain::sand(...) says how deep it lies and how fine it is, from the same file.
// A lake can stand where rain > evaporation. Desert is where dryness is near 1.
namespace peri::rain {
template<class T> struct Year {
    T rain;         // mm in a year
    T evaporation;  // mm a year that open water would lose
    T dryness;      // of the ground, its sand included: 0 plants can cover it, 1 bare desert
    T warmth;       // degrees C at the height of the sea, mean of the year
    T mud;          // 0-1, what rivers carry and the sea spreads
    T cloud;        // 0-1, share of the sky
};
struct Map {
    static constexpr int N=2560,W=N+2;  // an octahedron folded flat, one cell more all round: 15 km a cell
    const uint32_t* water=nullptr;      // rain | evaporation<<16, mm
    const uint32_t* bed=nullptr;        // sand: 4096 sqrt(m) | share of fine grains<<16 | how much the wind moves<<24
    const uint32_t* air=nullptr;        // (warmth+64 C)*2 | mud<<8 | cloud<<16 | sandy ground<<24
    Map(){
        const char* path=std::getenv("PERI_RAIN");
        const size_t bytes=(32+3*size_t(W)*W)*4;
        const int fd=open(path?path:"maps/pelagos.rain",O_RDONLY|O_CLOEXEC);
        struct stat s{};
        void* p=fd>=0&&!fstat(fd,&s)&&size_t(s.st_size)==bytes?mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,fd,0):MAP_FAILED;
        if(fd>=0)close(fd);
        if(p==MAP_FAILED||std::memcmp(p,"RAIN",4)||static_cast<const uint32_t*>(p)[1]!=2||static_cast<const uint32_t*>(p)[2]!=N)
            throw std::runtime_error("PERI_RAIN missing or not a map of yearly rain");
        water=static_cast<const uint32_t*>(p)+32;air=water+size_t(W)*W;bed=air+size_t(W)*W;
    }
};
inline const Map& map(){static const Map m;return m;}
// Rain against thirst: under a twentieth is hyper-arid (UNEP 1997). That plants close the ground from two fifths is chosen.
// Rain runs through deep sand: it keeps 70 mm of water for roots where loam keeps 170 (FAO), so plants live there as if less had fallen.
inline double dryness(double rain,double evaporation,double sandy){const double t=std::min(1.,std::max(0.,(.40-rain*(1.-.6*sandy)/std::max(1.,evaporation))/.35));return t*t*(3.-2.*t);}
// What the land lets run off, mm in a year: the rain that neither ground nor plants give back to the air (Budyko 1974).
inline double runoff(double rain,double evaporation){const double d=std::max(1.,evaporation)/std::max(1.,rain);return rain*(1.-std::sqrt(d*std::tanh(1./d)*(1.-std::exp(-d))));}

// Nine cells weighed by a quadratic spline: no lines or squares of the grid can be seen.
inline Year<double> yearly(double x,double y,double z){
    constexpr int N=Map::N,W=Map::W;const Map& m=map();
    const double r=1./(std::abs(x)+std::abs(y)+std::abs(z)),f=std::max(0.,-y);
    const double u=(1.+(x+(x<0.?-f:f))*r)*(.5*N)+.5,v=(1.+(z+(z<0.?-f:f))*r)*(.5*N)+.5;
    const int i=std::min(N,std::max(1,int(u+.5))),j=std::min(N,std::max(1,int(v+.5)));
    const double a=u-i,b=v-j,p[3]={.5*(.5-a)*(.5-a),.75-a*a,.5*(.5+a)*(.5+a)},q[3]={.5*(.5-b)*(.5-b),.75-b*b,.5*(.5+b)*(.5+b)};
    double s[6]={};
    for(int k=0;k<9;k++){
        const size_t o=size_t(j+k/3-1)*W+size_t(i+k%3-1);const uint32_t c=m.water[o],d=m.air[o];const double w=p[k%3]*q[k/3];
        s[0]+=w*(c&65535u);s[1]+=w*(c>>16);s[2]+=w*(d&255u);s[3]+=w*((d>>8)&255u);s[4]+=w*((d>>16)&255u);s[5]+=w*(d>>24);
    }
    return {s[0],s[1],dryness(s[0],s[1],s[5]/255.),.5*s[2]-64.,s[3]/255.,s[4]/255.};
}
inline Year<F> yearly(V n){
    constexpr int N=Map::N,W=Map::W;const Map& m=map();
    const F r=1.f/(absF(n.x)+absF(n.y)+absF(n.z)),f=hi(0.f,-n.y);
    const F u=(1.f+(n.x+sel(n.x<0.f,-f,f))*r)*(.5f*N)+.5f,v=(1.f+(n.z+sel(n.z<0.f,-f,f))*r)*(.5f*N)+.5f;
    const F i=lo(hi(floorF(u+.5f),1.f),float(N)),j=lo(hi(floorF(v+.5f),1.f),float(N)),a=u-i,b=v-j;
    const F p[3]={.5f*sq(.5f-a),.75f-a*a,.5f*sq(.5f+a)},q[3]={.5f*sq(.5f-b),.75f-b*b,.5f*sq(.5f+b)};
    const I o=addi(toI(i-1.f),muli(toI(j-1.f),W));
    F s[6]={0.f,0.f,0.f,0.f,0.f,0.f};
    for(int k=0;k<9;k++){
        const I at=addi(o,ivec(k%3+k/3*W));const I c=_mm512_i32gather_epi32(at,m.water,4),d=_mm512_i32gather_epi32(at,m.air,4);const F w=p[k%3]*q[k/3];
        s[0]=s[0]+w*toF(c&ivec(65535));s[1]=s[1]+w*toF(shr(c,16));s[2]=s[2]+w*toF(d&ivec(255));s[3]=s[3]+w*toF(shr(d,8)&ivec(255));s[4]=s[4]+w*toF(shr(d,16)&ivec(255));s[5]=s[5]+w*toF(shr(d,24));
    }
    const F t=sat((.40f-s[0]*(1.f-(.6f/255.f)*s[5])/hi(1.f,s[1]))*(1.f/.35f));
    return {s[0],s[1],t*t*(3.f-2.f*t),.5f*s[2]-64.f,s[3]*(1.f/255.f),s[4]*(1.f/255.f)};
}

// Where sand lies. One smooth field: no cell of the map can be seen, and every reader gets the same depth.
template<class T> struct Sand{T metres,fines,flow;};
template<class T,class Read> inline Sand<T> sand(T a,T b,Read read){
    const T p[3]={.5f*(.5f-a)*(.5f-a),.75f-a*a,.5f*(.5f+a)*(.5f+a)},q[3]={.5f*(.5f-b)*(.5f-b),.75f-b*b,.5f*(.5f+b)*(.5f+b)};
    Sand<T> s{T(0.f),T(0.f),T(0.f)};
    for(int k=0;k<9;k++){const Sand<T> c=read(k%3+k/3*Map::W);const T w=p[k%3]*q[k/3];
        s.metres=s.metres+w*(c.metres*c.metres);s.fines=s.fines+w*c.fines;s.flow=s.flow+w*c.flow;}
    return {s.metres*(1.f/16777216.f),s.fines*(1.f/255.f),s.flow*(1.f/255.f)};
}
inline Sand<float> sand(double x,double y,double z){
    constexpr int N=Map::N;const double r=1./(std::abs(x)+std::abs(y)+std::abs(z)),f=.5*(std::abs(y)-y);
    const double u=(1.+(x<0.?x-f:x+f)*r)*(.5*N)+.5,v=(1.+(z<0.?z-f:z+f)*r)*(.5*N)+.5;
    const double i=std::min(double(N),std::max(1.,std::floor(u+.5))),j=std::min(double(N),std::max(1.,std::floor(v+.5)));
    const uint32_t* first=map().bed+(size_t(j)-1)*Map::W+size_t(i)-1;
    return sand<float>(float(u-i),float(v-j),[&](int k){const uint32_t c=first[k];return Sand<float>{float(c&65535u),float((c>>16)&255u),float(c>>24)};});
}
inline Sand<F> sand(V n){
    constexpr int N=Map::N;const F r=1.f/(absF(n.x)+absF(n.y)+absF(n.z)),f=hi(0.f,-n.y);
    const F u=(1.f+(n.x+sel(n.x<0.f,-f,f))*r)*(.5f*N)+.5f,v=(1.f+(n.z+sel(n.z<0.f,-f,f))*r)*(.5f*N)+.5f;
    const F i=lo(hi(floorF(u+.5f),1.f),float(N)),j=lo(hi(floorF(v+.5f),1.f),float(N));const I o=addi(toI(i-1.f),muli(toI(j-1.f),Map::W));
    return sand<F>(u-i,v-j,[&](int k){const I c=_mm512_i32gather_epi32(addi(o,ivec(k)),map().bed,4);return Sand<F>{toF(c&ivec(65535)),toF(shr(c,16)&ivec(255)),toF(shr(c,24))};});
}
// The middle of a cell as a direction, not of length one.
inline void middle(double i,double j,double* d){
    const double u=(i-.5)*(2./Map::N)-1.,v=(j-.5)*(2./Map::N)-1.,y=1.-std::abs(u)-std::abs(v);
    d[0]=y<0.?(1.-std::abs(v))*(u<0.?-1.:1.):u;d[1]=y;d[2]=y<0.?(1.-std::abs(u))*(v<0.?-1.:1.):v;
}
}
