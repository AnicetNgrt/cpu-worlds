// Optional AIR1 extension. Include after snapshot.inc and planet-air.hpp.
// Use peri_bind_fronts in place of peri_bind_weather for a matched build.
#ifndef PERI_RT_AIR1_81
#define PERI_RT_AIR1_81
namespace peri_weather81 {
struct Record {
    const uint32_t *raw,*beam,*fallout,*folded,*displacement,*filtered;
    uint32_t words,sequence;
    double second;
};
struct AirFrame {
    uint32_t tag,bytes;
    Fields compact;
    Record wind,oldWind,rain,oldRain;
};
static_assert(sizeof(Record)==64 && sizeof(AirFrame)==392);
static_assert(synoptic::cells==641u*320u);
inline bool record(const synoptic::Field& source,unsigned id,Record& dst) {
    if(!source.header.sequence)return true;
    const auto n=synoptic::cells;
    const auto count=n*synoptic::planes(id);
    if(source.header.channel!=id || source.raw.size()!=count || source.header.words!=count)return false;
    dst.raw=source.raw.data();
    dst.sequence=source.header.sequence;
    dst.words=count;
    dst.second=source.second;
    if(id==4){
        if(source.beam.size()!=count||source.fallout.size()!=count)return false;
        dst.beam=source.beam.data();
        dst.fallout=source.fallout.data();
    }else{
        if(source.filtered.size()==n)dst.filtered=source.filtered.data();
        if(source.folded.size()==n && source.displacement.size()==n){
            dst.folded=source.folded.data();
            dst.displacement=source.displacement.data();
        }
    }
    return true;
}
}
inline bool peri_bind_fronts(void* worker) {
    using namespace peri_weather81;
    const auto& wind=synoptic::circulation;
    const auto& rain=synoptic::hydrometeors;
    if(!wind&&!rain)return peri_bind_weather(worker);
    AirFrame packet{};
    packet.tag=0x31524941u;
    packet.bytes=sizeof packet;
    packet.compact={published(0),published(1)};
    if(!record(wind.current,3,packet.wind) || !record(wind.past,3,packet.oldWind) ||
       !record(rain.current,4,packet.rain) || !record(rain.past,4,packet.oldRain)){
        peri_rt_weather(worker,nullptr);
        return false;
    }
    return peri_rt_weather(worker,&packet)==1;
}
#endif
