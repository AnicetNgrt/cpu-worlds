#pragma once
// The state of the world a picture is drawn from. Every picture carries a stamp of it, the same for all its pieces (server/world-stamp.mjs).
// All words are little endian: the two weather fields {now, before, start, duration}, then wind, rain and cable, each as {now, before},
// then asteroids and ice, each as the moments of the two states around the picture's time. Both 0: this picture does not see them.
#include <array>
#include <cstdint>
#include <cstring>
#include <cmath>

namespace picture_state {
constexpr unsigned words=46;
using Stamp=std::array<std::uint32_t,words>;
using Sample=std::array<std::uint32_t,5>; // generation, sequence, checksum, world time
constexpr unsigned offset(unsigned c){return 8+(c-3)*10;}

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
// Asteroids and ice come as whole states, each valid from a moment on. A picture shows what lies between two of them.
struct Knots {
    std::array<double,16> from{}; // the newest first
    unsigned used=0;
    void add(double t){
        if(used&&t<=from[0])return;
        if(used<from.size())++used;
        for(unsigned i=used-1;i>0;--i)from[i]=from[i-1];
        from[0]=t;
    }
    std::array<double,2> around(double t)const{ // the last one up to t, the first one after it. 0: there is none
        unsigned i=0;
        while(i<used&&from[i]>t)++i;
        return {i<used?from[i]:0,i?from[i-1]:0};
    }
};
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
    Knots near[2]; // asteroids, ice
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

    // Is this the world of the stamp, for a camera at time t?
    bool fits(const Stamp& ticket,double t)const{
        for(unsigned i=0;i<2;++i){
            const auto& f=weather[i];const auto* p=ticket.data()+4*i;
            if(!f.now||p[0]!=f.now||p[1]!=f.before||p[2]!=f.start||p[3]!=f.duration)return false;
        }
        for(unsigned c=3;c<=5;++c){
            const auto pair=c==5?at(t):air[c-3];
            const auto* p=ticket.data()+offset(c);
            if(!pair.now[1]||!pair.now[0]||std::memcmp(p,pair.now.data(),20)||std::memcmp(p+5,pair.before.data(),20))return false;
        }
        for(unsigned c=0;c<2;++c){
            std::array<double,2> want;
            std::memcpy(want.data(),ticket.data()+38+4*c,16);
            if((want[0]||want[1])&&near[c].around(t)!=want)return false;
        }
        return true;
    }
};
static_assert(sizeof(Stamp)==184 && sizeof(double)==8 && sizeof(float)==4);
}
