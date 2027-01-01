#pragma once
// The same cubed sphere and Cartesian vectors as the two atmospheric
// workers. This is a read-only offline import of a channel 4 checkpoint.
// The local circulation, cloud and ice belong to the same simulated instant.
#include "frame.hpp"
#include "../../game/sim/src/sim/sphere-grid.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <immintrin.h>
#include <memory>
#include <stdexcept>
#include <vector>

namespace cw::live {
struct Forecast {
    // Layer winds are m/s. Relative humidity is a fraction. The column
    // masses below and above 5140 m are kg/m², including supercooled water.
    V3 low,jet;
    float rh,aloft,w,divergence,thermal,cloud,ice,rain,cold,push;
    Forecast mix(const Forecast& q,float a)const{
        auto f=[a](auto x,auto y){return x+(y-x)*a;};
        return {f(low,q.low),f(jet,q.jet),f(rh,q.rh),f(aloft,q.aloft),f(w,q.w),f(divergence,q.divergence),
                f(thermal,q.thermal),f(cloud,q.cloud),f(ice,q.ice),f(rain,q.rain),f(cold,q.cold),f(push,q.push)};
    }
};
class Analysis {
    // Layout of Air::write followed by Hydro::write. Check the version,
    // grid, exact stream length and the publisher's CRC before using it.
    struct Header {uint32_t magic,version,channel,sequence,seed,mesh,terrain,check;};
    struct Wind {storm::P wind;float m,t,q,c,w;};
    struct Pair {Wind low,high;};
    struct Layer {float cloud,ice,rain,snow;};
    struct Column {Layer drop[16];};
    struct Pool {float cold,thrust,intercept,age,rain,snow;};
    static_assert(sizeof(Header)==32&&sizeof(Pair)==64&&sizeof(Column)==256&&sizeof(Pool)==24);
    std::vector<Forecast> chart;
    static float humidity(const Wind& v,float k){
        float f=1.f+std::clamp(v.t*(.071f-.000248f*v.t),-5.7f,3.8f)/64.f;
        for(int i=0;i<6;i++)f*=f;
        return std::clamp(v.q/(k*f),.01f,1.25f);
    }
public:
    explicit Analysis(const char* path):chart(storm::count){
        auto f=std::unique_ptr<FILE,decltype(&std::fclose)>(std::fopen(path,"rb"),&std::fclose);
        Header h{};
        if(!f||std::fread(&h,sizeof(h),1,f.get())!=1||h.magic!=0x31504d41u||h.version!=2||
           h.channel!=4||h.mesh!=storm::count||!h.sequence)
            throw std::runtime_error("invalid channel 4 checkpoint");
        uint32_t crc=0xffffffff;
        for(size_t i=0;i<offsetof(Header,check);i++)crc=_mm_crc32_u8(crc,reinterpret_cast<uint8_t*>(&h)[i]);
        auto read=[&](auto& cols){
            if(std::fread(cols.data(),sizeof(cols[0]),cols.size(),f.get())!=cols.size())
                throw std::runtime_error("incomplete atmospheric columns");
            auto* p=reinterpret_cast<unsigned char*>(cols.data());
            for(size_t k=0;k<cols.size()*sizeof(cols[0]);k+=8){
                uint64_t word;
                std::memcpy(&word,p+k,8);
                crc=uint32_t(_mm_crc32_u64(crc,word));
            }
        };
        std::vector<Pair> wind(storm::count);
        std::vector<Column> water(storm::count);
        std::vector<Pool> pools(storm::count);
        read(wind);read(water);read(pools);
        if(~crc!=h.check||std::fgetc(f.get())!=EOF||std::ferror(f.get()))
            throw std::runtime_error("atmospheric checksum failed");
        std::printf("weather %u, %u columns, %u layers\n",h.sequence,h.mesh,16u);
        for(int i=0;i<storm::count;i++){
            const auto& l=wind[i].low; const auto& t=wind[i].high;const auto& r=pools[i];
            float low=0,upper=0,rain=0;
            for(int j=0;j<16;j++){
                const auto& p=water[i].drop[j];
                if(j<9)low+=p.cloud+p.ice;
                else upper+=p.cloud+p.ice;
                if(j<6)rain+=p.rain+p.snow;
            }
            auto flow=[](storm::P v){return from_game({v.x,v.y,v.z});};
            chart[i]={flow(l.wind),flow(t.wind),humidity(l,3.88f),humidity(t,6.61f),l.w,t.w,
                      std::clamp(l.t-t.t-27.8f,-8.f,8.f),low*.001f,upper*.001f,rain*.001f,r.cold,r.thrust};
        }
    }
    Forecast at(V3 unit)const{
        auto n=to_game(unit);
        auto m=storm::Mesh::mapAt({n.x,n.y,n.z},{0,0,0});
        return chart[m.i[0]].mix(chart[m.i[1]],m.a).mix(chart[m.i[2]].mix(chart[m.i[3]],m.a),m.b);
    }
};
}
