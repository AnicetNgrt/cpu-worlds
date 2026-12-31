#pragma once
#include "ephemeris.hpp"
#include "yearly-rain.hpp"
#include <algorithm>
#include <cstdio>
#include <vector>
// How cold the land of Pelagos is for snow in the season of today, from the months of its climate: planets/live/snow_map.cpp. Everything that asks where snow lies outside the new land reads it.
namespace peri::snowmap {
constexpr float LAPSE=.00553f;       // degrees for a metre of height
struct Map {
    const uint16_t* cells=nullptr;      // (degrees+64)*512, on the grid of yearly-rain.hpp
    Map(){
        const char* path=std::getenv("PERI_SNOW");constexpr size_t bytes=(64+size_t(rain::Map::W)*rain::Map::W)*2;
        const int fd=open(path?path:"maps/pelagos.snow",O_RDONLY|O_CLOEXEC);struct stat s{};
        void* p=fd>=0&&!fstat(fd,&s)&&size_t(s.st_size)==bytes?mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,fd,0):MAP_FAILED;if(fd>=0)close(fd);
        if(p!=MAP_FAILED&&!std::memcmp(p,"SNOW",4)&&static_cast<const uint32_t*>(p)[1]==1&&static_cast<const uint32_t*>(p)[2]==rain::Map::N){cells=static_cast<const uint16_t*>(p)+64;return;}
        std::fputs("PERI_SNOW missing or not a map of snow: snow lies by the warmth of the year alone\n",stderr);
        spare();cells=own.data();
    }
private:
    std::vector<uint16_t> own;
    // Without the file: 1 C less the month's air at the height of the sea, as snow_map.cpp has it where no snow fell.
    void spare(){
        constexpr int N=rain::Map::N,W=rain::Map::W;own.resize(size_t(W)*W);
        for(int j=0;j<W;j++)for(int i=0;i<W;i++){
            double u=(i-.5)/(N/2.)-1.,v=(j-.5)/(N/2.)-1.;const auto fold=[](double& a,double& b){if(std::abs(a)>1.){a=(a>0.?2.:-2.)-a;b=-b;}};fold(u,v);fold(v,u);
            double x=u,y=1.-std::abs(u)-std::abs(v),z=v;if(y<0.){x=(1.-std::abs(v))*(u<0.?-1.:1.);z=(1.-std::abs(u))*(v<0.?-1.:1.);}
            const double north=(x*ephemeris::polar.x+y*ephemeris::polar.y+z*ephemeris::polar.z)/std::sqrt(x*x+y*y+z*z),air=.5*(rain::map().air[size_t(j)*W+i]&255u)-64.-15.*north;
            own[size_t(j)*W+i]=uint16_t(std::lround(512.*(std::clamp(1.-air,-60.,60.)+64.)));
        }
    }
};
inline const Map& map(){static const Map m;return m;}
// Degrees that level ground `metres` over the sea is colder than what just keeps snow. Nine cells weighed by a quadratic spline, as in yearly-rain.hpp.
inline F degrees(V n,F metres){
    constexpr int N=rain::Map::N,W=rain::Map::W;const uint16_t* m=map().cells;
    const F r=1.f/(absF(n.x)+absF(n.y)+absF(n.z)),f=hi(0.f,-n.y);
    const F u=(1.f+(n.x+sel(n.x<0.f,-f,f))*r)*(.5f*N)+.5f,v=(1.f+(n.z+sel(n.z<0.f,-f,f))*r)*(.5f*N)+.5f;
    const F i=lo(hi(floorF(u+.5f),1.f),float(N)),j=lo(hi(floorF(v+.5f),1.f),float(N)),a=u-i,b=v-j;
    const F p[3]={.5f*sq(.5f-a),.75f-a*a,.5f*sq(.5f+a)},q[3]={.5f*sq(.5f-b),.75f-b*b,.5f*sq(.5f+b)};
    const I o=addi(toI(i-1.f),muli(toI(j-1.f),W));F sum(0.f);
    for(int k=0;k<3;k++){      // two neighbours come with one look
        const I at=addi(o,ivec(k*W)),two=_mm512_i32gather_epi32(at,m,2),third=_mm512_i32gather_epi32(at,m+1,2);
        sum=sum+q[k]*(p[0]*toF(two&ivec(65535))+p[1]*toF(shr(two,16))+p[2]*toF(shr(third,16)));
    }
    return sum*(1.f/512.f)-64.f+LAPSE*metres;
}
// The share of rolling land that is white there: the map's own number, brought to this height.
inline F white(F degrees){return .97f*ease(sat(.5f+.13f*degrees));}
}
