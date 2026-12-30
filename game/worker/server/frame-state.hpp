#pragma once
// PFS1 is opt-in. The same record follows the region options of the
// owner, helper and reissued orders of one picture. All words are LE.
#include <array>
#include <cstdint>
#include <cstring>
#include <cmath>

namespace picture_state {
constexpr std::uint32_t flag=0x2000, version=0x31534650, refusal=0x40fffffc;
constexpr std::uint32_t required=0x3b; // local fields 0,1, coupled air 3,4, cable 5
constexpr unsigned words=46;
using Stamp=std::array<std::uint32_t,words>;
using Identity=std::array<std::uint32_t,4>;
using Sample=std::array<std::uint32_t,5>; // generation, sequence, checksum, world time
constexpr unsigned offset(unsigned c){return 16+(c-3)*10;}

inline double when(const Sample& item){
    double t;
    std::memcpy(&t,item.data()+3,8);
    return t;
}
inline Sample sample(std::uint32_t session,std::uint32_t serial,std::uint32_t sum,double time){
    Sample s{session,serial,sum};
    std::memcpy(s.data()+3,&time,8);
    return s;
}
inline std::uint32_t bits(float v){
    std::uint32_t b;
    std::memcpy(&b,&v,4);
    return b;
}
inline std::uint32_t cameraCRC(const void* ptr){
    static const auto table=[]{
        std::array<std::uint32_t,256> result{};
        for(unsigned i=0;i<256;i++){
            auto c=i;
            for(int j=0;j<8;j++)c=(c>>1)^((0u-(c&1u))&0xedb88320u);
            result[i]=c;
        }
        return result;
    }();
    const auto* data=static_cast<const unsigned char*>(ptr);
    std::uint32_t c=~0u;
    for(unsigned i=0;i<736;i++)c=table[(c^data[i])&255]^(c>>8);
    return ~c;
}

// Every successful commit runs on the serial order reader. Observations
// are connection-local. A reconnection starts empty even if the underlying
// render cache still contains a field from the previous connection.
struct State {
    struct Field {
        std::uint32_t now=0,before=0,start=0,duration=0;
    } weather[2]{};
    // The two air samples can be replaced in either order. The cable
    // stores a rolling six-element history in spindle::Archive.
    struct Pair {Sample now{},before{};} air[2]{};
    std::array<Sample,6> cable{};
    unsigned used=0;

    void field(unsigned c,std::uint32_t id,float start,float duration,bool hasPast){
        const auto previous=hasPast?weather[c].now:0;
        weather[c]={id,previous,bits(start),bits(duration)};
    }
    void model(unsigned c,const Sample& value,bool reset){
        if(c==5){
            if(reset)used=0;
            if(used&&cable[0][1]==value[1]&&when(cable[0])==when(value))return;
            if(used<cable.size())++used;
            for(unsigned i=used-1;i>0;--i)cable[i]=cable[i-1];
            cable[0]=value;
        }else if(c==3||c==4){
            auto& p=air[c-3];
            if(reset)p={};
            if(p.now[1]&&when(value)<when(p.now))p.before=value;
            else{
                if(p.now[1]&&when(value)>when(p.now))p.before=p.now;
                p.now=value;
            }
        }
    }

    // Return the two records actually selected at camera time. A late
    // helper may have advanced, if it still samples the identical pair.
    Pair at(double t)const{
        for(unsigned i=0;i<used;++i){
            if(when(cable[i])<=t)return {cable[i?i-1:0],cable[i]};
        }
        return used?Pair{cable[used-1],cable[used-1]}:Pair{};
    }

    // Validate before the first render call or publication. The reason is
    // numeric so that a refusal never sends a camera or position to a log.
    enum Error:unsigned {ok,badFormat,badImage,badCamera,firstField,secondField,wind,rain,tether};
    Error check(const Stamp& ticket,const Identity& mark,const void* camera,double t)const{
        if(ticket[0]!=version||ticket[1]!=sizeof(Stamp)||ticket[2]!=required)return badFormat;
        if(std::memcmp(ticket.data()+4,mark.data(),16))return badImage;
        if(!std::isfinite(t)||ticket[3]!=cameraCRC(camera))return badCamera;
        for(unsigned i=0;i<2;++i){
            const auto& f=weather[i];const auto* p=ticket.data()+8+4*i;
            if(!f.now||p[0]!=f.now||p[1]!=f.before||p[2]!=f.start||p[3]!=f.duration)
                return i?secondField:firstField;
        }
        for(unsigned c=3;c<=5;++c){
            const auto pair=c==5?at(t):air[c-3];
            const auto* p=ticket.data()+offset(c);
            if(!pair.now[1]||!pair.now[0]||std::memcmp(p,pair.now.data(),20)||
               std::memcmp(p+5,pair.before.data(),20))
                return c==3?wind:c==4?rain:tether;
        }
        return ok;
    }
};
static_assert(sizeof(Stamp)==184 && sizeof(double)==8 && sizeof(float)==4);
}
