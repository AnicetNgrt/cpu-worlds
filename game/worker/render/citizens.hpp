#pragma once
#include "civic.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>

// World channel 2. Link positions are in engineering metres, independent of
// the observing ship. Samples are sorted by persistent resident / hull ID.
// No far-field planet precision is spent on footsteps or trolley wheels.
namespace peri::civic {
namespace traffic {
constexpr unsigned magic=0x31564f4d, version=1, maxCount=196608;
struct Census {
    uint32_t tag=magic,format=version,sequence=0,city=1;
    uint32_t inhabitants=0,visible=0,workers=0,walkers=0;
    uint32_t boardings=0,onboard=0,journeys=0,stopped=0;
    uint32_t road=0,rail=0,air=0,signals=0;
    double simulation=0,localTime=0;
    uint32_t seed=0,network=0,checks=0,nearby=0;
};
struct Stamp {
    uint32_t tag;                    // top 4 bits Kind, low 28 stable id
    int32_t x,y,z;                   // 1/8192 metre
    int16_t yaw,pitch;               // signed turns, 65536 steps per turn
    uint16_t speed,gait;             // 256 per m/s, 1024 per left step
    uint16_t lane;
    uint8_t action,phase;
};
static_assert(sizeof(Stamp)==28&&sizeof(Census)==96);
constexpr float angle=3.14159265358979323846f/32768.f, factor=1.f/8192;
inline Key variant(Key k){
    k^=k>>16;k*=0x7feb352du;k^=k>>15;k*=0x846ca68bu;return k^(k>>16);
}
inline float clamp(float x,float low,float high){return std::max(low,std::min(high,x));}
inline Stamp encode(Key id,Kind kind,Action action,Point p,Point forward,float speed,float gait,float phase,Key lane){
    const auto coord=[](float v){return int32_t(std::lround(8192.*v));};
    float yaw=std::atan2(forward.x,forward.z);
    float pitch=std::atan2(forward.y,std::sqrt(forward.x*forward.x+forward.z*forward.z));
    return {id|(Key(kind)<<28),coord(p.x),coord(p.y),coord(p.z),
        int16_t(std::lround(yaw/angle)),int16_t(std::lround(pitch/angle)),
        uint16_t(std::lround(clamp(speed*256,0,65535))),uint16_t(std::lround(gait*1024)),
        uint16_t(lane),uint8_t(action),uint8_t(std::lround(clamp(phase*255,0,255)))};
}
inline Point position(const Stamp& a){return {a.x*factor,a.y*factor,a.z*factor};}
inline Point direction(float y,float p){
    const float h=std::cos(p);
    return {std::sin(y)*h,std::sin(p),std::cos(y)*h};
}
inline Point heading(const Stamp& a){return direction(a.yaw*angle,a.pitch*angle);}
struct Frame {
    Census stats{};
    std::vector<Stamp> people;
    double when=0;
};
struct Pair {
    Frame before,now;
    // A replacement strip can arrive after newer commits even though its
    // camera carries the original timestamp. Keep four older half-second
    // intervals and choose the pair by that timestamp on every read.
    struct Window {const Frame& before;const Frame& now;};
    static constexpr unsigned retained=4;
    std::array<Frame,retained> past;
    unsigned next=0,used=0;
    void clear(){
        before.stats.sequence=now.stats.sequence=0;
        next=used=0;
    }
    Window window(double t)const{
        const Frame* a=&before;
        const Frame* b=&now;
        for(unsigned i=0;i<used&&t<a->when;i++){
            b=a;
            a=&past[(next+retained-1-i)%retained];
        }
        return {*a,*b};
    }
    // The dispatch thread runs commit only after the previous OpenMP team
    // has drained. Reject bad metadata before touching either endpoint.
    bool commit(double when,const void* bytes,size_t length){
        Census h;
        if(!bytes||!std::isfinite(when)||length<sizeof h)return false;
        std::memcpy(&h,bytes,sizeof h);
        if(h.tag!=magic||h.format!=version||!h.sequence||(h.city<1||h.city>5)||h.visible>maxCount||
           length!=sizeof h+sizeof(Stamp)*h.visible||!std::isfinite(h.simulation)||!std::isfinite(h.localTime))return false;
        auto raw=static_cast<const unsigned char*>(bytes)+sizeof h;
        unsigned prevTag=0;
        for(Key i=0;i<h.visible;++i){
            Stamp s;
            std::memcpy(&s,raw+sizeof(Stamp)*i,sizeof s);
            if(!s.tag||s.tag<=prevTag||(s.tag>>28)>Key(Kind::Shuttle)||s.action>Key(Action::Repair))return false;
            prevTag=s.tag;
        }
        if(now.stats.sequence&&when<now.when)return false;
        if(now.stats.sequence&&when>now.when&&h.sequence>now.stats.sequence&&
            h.network==now.stats.network&&h.seed==now.stats.seed&&when-now.when<3.1){
            if(before.stats.sequence){
                std::swap(past[next],before);
                next=(next+1)%retained;
                used=std::min(retained,used+1);
            }
            std::swap(before,now);
        }else if(now.stats.sequence!=h.sequence)clear();
        now.stats=h;now.when=when;
        now.people.resize(h.visible);
        if(h.visible)std::memcpy(now.people.data(),raw,h.visible*sizeof(Stamp));
        return true;
    }
};
inline Pair active,waterfront,remote[3];
inline Pair& timeline(Key city){return city>=3&&city<=5?remote[city-3]:city==2?waterfront:active;}
inline bool commit(double t,const void* data,size_t n){
    Census info;
    if(!data||n<sizeof info)return false;
    std::memcpy(&info,data,sizeof info);
    return timeline(info.city).commit(t,data,n);
}
inline void clear(Key city=0){
    for(uint32_t id=1;id<=5;++id)if(!city||city==id){
        auto& p=timeline(id);
        p.clear();
    }
}
inline int turnDelta(int a,int b){return int16_t(uint16_t(b-a));}
inline Actor mix(const Stamp& a,const Stamp& b,float t,float dt){
    const auto kind=Kind(a.tag>>28);
    float yaw=(a.yaw+turnDelta(a.yaw,b.yaw)*t)*angle;
    float pitch=(a.pitch+(b.pitch-a.pitch)*t)*angle;
    Point f=direction(yaw,pitch);
    Point g{-std::sin(pitch)*std::sin(yaw),std::cos(pitch),-std::sin(pitch)*std::cos(yaw)};
    auto x=position(a),y=position(b);
    const auto u=heading(a),v=heading(b);
    const float speed=(a.speed+(int(b.speed)-a.speed)*t)/256;
    // The sea shuttle is double ended. Its deck keeps the route's
    // orientation on the return trip, but the Hermite tangents must
    // follow the signed displacement. Preserve the published bow axis.
    // Double-ended trams also retain their vehicle frame while the
    // wheel velocity changes sign. A forward-only tangent produces
    // two false stops per second on every return run.
    const bool reverse=(kind==Kind::Tram||
        (kind==Kind::Ferry&&std::abs(x.y)<1.9f&&std::abs(y.y)<1.9f))&&
        ((y.x-x.x)*(u.x+v.x)+(y.z-x.z)*(u.z+v.z)<0);
    // Hermite interpolation for vehicles through a turn. A guarded
    // monotone cubic stops a parked walker overshooting an exact footprint.
    auto hermite=[&](float start,float end,float da,float db){
        const float span=end-start;
        if(std::abs(span)<.00015f)return start+t*span;
        const float scale=(reverse?-dt:dt)/(256*span);
        const float m0=clamp(da*a.speed*scale,0,2.1f),m1=clamp(db*b.speed*scale,0,2.1f);
        return start+span*t*(t*(3-2*t)+(1-t)*((1-t)*m0-t*m1));
    };
    Point p{hermite(x.x,y.x,u.x,v.x),hermite(x.y,y.y,u.y,v.y),hermite(x.z,y.z,u.z,v.z)};
    const float k=(a.gait+t*turnDelta(a.gait,b.gait))/1024;
    const auto& chosen=t<.5f?a:b;
    const bool dwelling=kind==Kind::Tram&&Action(a.action)==Action::Board;
    const float phase=(a.action==b.action&&(b.phase>=a.phase||dwelling)?a.phase+t*(b.phase-a.phase):chosen.phase)/255.f;
    return {p,f,g,a.tag&0x0fffffffu,kind,Action(chosen.action),variant(a.tag),speed,k-std::floor(k),phase};
}
}
inline void sample(unsigned city,double t,Point eye,void* context,void(*emit)(void*,const Actor&)){
    using namespace traffic;
    const auto endpoints=timeline(city).window(t);
    const auto& b=endpoints.now;
    if(!b.stats.sequence||b.stats.city!=city||!emit)return;
    const auto& a=endpoints.before.stats.sequence?endpoints.before:b;
    const float dt=float(b.when-a.when);
    const float w=dt>0?clamp(float(t-a.when)/dt,0,1):1;
    size_t i=0,j=0;
    auto visible=[&](const Stamp& s){
        const float d=(s.tag>>28)==0?400.f:(s.tag>>28)<=4?3000.f:30000.f;
        const float x=s.x*factor-eye.x,z=s.z*factor-eye.z,y=s.y*factor-eye.y;
        return x*x+y*y+z*z<d*d;
    };
    while(i<a.people.size()||j<b.people.size()){
        unsigned u=i<a.people.size()?a.people[i].tag:~0u;
        unsigned v=j<b.people.size()?b.people[j].tag:~0u;
        if(u==v){
            const auto& m=a.people[i++];const auto& n=b.people[j++];
            if(visible(m)||visible(n))emit(context,mix(m,n,w,dt));
        }else if(u<v){
            const auto& m=a.people[i++];
            if(w<.5f&&visible(m))emit(context,mix(m,m,0,0));
        }else{
            const auto& n=b.people[j++];
            if(w>=.5f&&visible(n))emit(context,mix(n,n,0,0));
        }
    }
}
} // namespace peri::civic
