#pragma once
// Reader for .gnd ground patches, version 1. Header only, C++17. See README.md.
//   gnd::Patch p("gorge.gnd");  float h=p.top[p.at(i,j)];  auto q=p.world(p.x(i),p.y(j),h);
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
namespace gnd {
enum Wet : uint8_t {dry=0,river=1,lake=2,sea=3};
struct Patch {
    int body=0,nx=0,ny=0;double step=0,radius=0,zero=0,lat=0,lon=0,turn=0;std::array<double,3> up{},right{},ahead{};
    std::vector<float> top,floor,flowx,flowy;std::vector<uint8_t> wet;
    explicit Patch(const std::string& path){
        FILE* f=std::fopen(path.c_str(),"rb");if(!f)throw std::runtime_error("cannot open "+path);
        unsigned char h[256];uint32_t i[8];double d[19];bool ok=std::fread(h,1,256,f)==256;std::memcpy(i,h,sizeof i);std::memcpy(d,h,sizeof d);
        ok=ok&&i[0]==0x31444e47u&&i[1]==1&&i[5]==5&&i[6]==256&&i[3]>0&&i[4]>0&&i[3]<=65536&&i[4]<=65536;
        if(ok){body=int(i[2]);nx=int(i[3]);ny=int(i[4]);step=d[4];radius=d[5];zero=d[6];for(int a=0;a<3;a++){up[a]=d[7+a];right[a]=d[10+a];ahead[a]=d[13+a];}lat=d[16];lon=d[17];turn=d[18];
            const size_t n=size_t(nx)*ny;for(auto* v:{&top,&floor,&flowx,&flowy}){v->resize(n);ok=ok&&std::fread(v->data(),4,n,f)==n;}wet.resize(n);ok=ok&&std::fread(wet.data(),1,n,f)==n;}
        std::fclose(f);if(!ok)throw std::runtime_error("not a complete version 1 .gnd file: "+path);
    }
    size_t at(int column,int row)const{return size_t(row)*nx+column;}
    double x(double column)const{return (column-(nx-1)*.5)*step;}   // metres right of the centre
    double y(double row)const{return (row-(ny-1)*.5)*step;}         // metres ahead of the centre
    // Metres from the planet's centre; height above the planet's zero.
    std::array<double,3> world(double x,double y,double height)const{
        std::array<double,3> p;for(int a=0;a<3;a++)p[a]=up[a]*radius+right[a]*x+ahead[a]*y;
        const double q=(radius+zero+height)/std::sqrt(p[0]*p[0]+p[1]*p[1]+p[2]*p[2]);for(double& v:p)v*=q;return p;
    }
};
}
