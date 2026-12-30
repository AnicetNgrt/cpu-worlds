#pragma once
#include "season.hpp"
#include "simd.hpp"
#include <cstring>
#include <limits>

namespace peri::season {
namespace detail {
inline F readFloat(const float* p,I idx){
#ifdef __AVX512F__
    return _mm512_i32gather_ps(idx,p,4);
#else
    return _mm512_i32gather_ps(p,idx,4);
#endif
}
inline I readWord(const uint32_t* p,I idx){
#ifdef __AVX512F__
    return _mm512_i32gather_epi32(idx,p,4);
#else
    return _mm512_i32gather_epi32(reinterpret_cast<const int*>(p),idx,4);
#endif
}
struct Surface {
    I i;F x,y;int w;
    Surface(V n,int size){
        F inv=1.f/hi(.001f,absF(n.x)+absF(n.y)+absF(n.z)),f=hi(0.f,-n.y);
        F u=(1.f+(n.x+sel(n.x<0.f,-f,f))*inv)*(.5f*size)+.5f;
        F v=(1.f+(n.z+sel(n.z<0.f,-f,f))*inv)*(.5f*size)+.5f;
        F a=lo(float(size),hi(0.f,floorF(u))),b=lo(float(size),hi(0.f,floorF(v)));
        w=size+2;i=addi(toI(a),muli(toI(b),w));x=sat(u-a);y=sat(v-b);
    }
    template<class Decode> F get(const uint32_t* p,Decode decode)const{
        auto value=[&](int k){return decode(readWord(p+k,i));};
        return mix(mix(value(0),value(1),x),mix(value(w),value(w+1),x),y);
    }
};
struct Planet {
    F rain,wet;
    explicit Planet(V n){
        const auto& rock=plates::pelagos();
        const auto& life=biosphere::active;
        rain=rock.channels?Surface(n,rock.header->n).get(rock.channels,[](I q){return toF(shr(q,27));})*(1.f/31.f):F(.5f);
        wet=rain;
        if(!life.trees)return;
        Surface p(n,life.header->n);
        auto channel=[](I q,int shift){return toF(shr(q,shift)&ivec(255));};
        F canopy=sat(p.get(life.trees,[&](I q){
            return channel(q,0)+channel(q,8)+channel(q,16)+channel(q,24);
        })*(1.f/255.f));
        F supply=rain;
        if(life.regime)supply=p.get(life.regime,[&](I q){
            return .48f*channel(q,0)+.29f*(255.f-channel(q,8))+.23f*(255.f-channel(q,16));
        })*(1.f/255.f);
        wet=sat(.52f*rain+.36f*supply+.12f*canopy);
    }
};
// Each worker sees the same basis. Only the time interpolation is local,
// to avoid assembling global latitude tables for a narrow view.
struct Coordinates {
    F lat,base,h;
    I k;
    explicit Coordinates(V n){
        constexpr auto axis=ephemeris::polar;
        lat=hi(-1.f,lo(1.f,n.x*float(axis.x)+n.y*float(axis.y)+n.z*float(axis.z)));
        F cap=38.f-7.f*sqrtF(32.f*(1.f-absF(lat)));
        F row=sel(absF(lat)>31.f/32.f,sel(lat<0.f,-cap,cap),32.f*lat)+float(latN);
        base=hi(0.f,lo(2.f*latN-1.f,floorF(row)));h=row-base;k=toI(base);
    }
    template<class Row> F linear(const Row& p)const{
        return mix(readFloat(p.data(),k),readFloat(p.data()+1,k),h);
    }
};
template<bool ground> struct Sheet {
    static constexpr int rows=2*latN+1,stride=columns;
    std::array<float,rows> fast,slow,fresh,sea,light,trend;
    std::array<float,ground?rows*stride:1> previous,recent,soil,runoff;
    std::array<bool,ground?rows*supplies:rows> ready{};
    double date=std::numeric_limits<double>::quiet_NaN();
    int last=-1;
    void put(int cell,const Query& q){
        if(ready[cell])return;
        ready[cell]=true;
        int k=ground?cell/supplies:cell;
        auto& a=q.a->band(k-latN);
        auto& b=q.b->band(k-latN);
        auto blend=[&](double x,double y){return float(lerp(x,y,q.fraction));};
        fresh[k]=blend(a.fresh,b.fresh);sea[k]=blend(a.sea,b.sea);
        light[k]=blend(a.daylight,b.daylight);
        if constexpr(!ground)return;
        fast[k]=blend(a.fast[N-1],b.fast[N-1]);slow[k]=blend(a.slow[N-1],b.slow[N-1]);
        auto derivative=[](const Band& p){return clip((p.fast[N-1]/42.-p.slow[N-1]/38.)*12.,-1.,1.);};
        trend[k]=blend(derivative(a),derivative(b));
        const auto& p=a.water(cell%supplies);
        const auto& r=b.water(cell%supplies);
        for(int j=0;j<temps;j++){
            previous[cell*temps+j]=blend(p[j].previous,r[j].previous);
            recent[cell*temps+j]=blend(p[j].recent,r[j].recent);
            soil[cell*temps+j]=blend(p[j].moisture,r[j].moisture);
            runoff[cell*temps+j]=blend(p[j].runoff,r[j].runoff);
        }
    }
    static const Sheet& lookup(F row,double t){
        static thread_local std::unique_ptr<Sheet> p;
        if(!p)p.reset(new Sheet);
        p->ensure(row,t);
        return *p;
    }
    void ensure(F row,double t){
        if(t!=date){date=t;ready.fill(false);last=-1;}
        if(all((row>float(last)-.5f)&(row<float(last)+.5f)))return;
        I index=toI(row);
        int words[sizeof(I)/sizeof(int)];
        std::memcpy(words,&index,sizeof(index));
        auto& q=query(t);
        for(int k:words){
            if(k==last)continue;
            put(k,q);put(k+1,q);
            if constexpr(ground){put(k+supplies,q);put(k+supplies+1,q);}
            last=k;
        }
    }
};
inline F annual(F lat){
    F lat2=sq(lat);
    if(!biosphere::seasonal())return 28.7f-14.9f*lat2-35.3f*sq(lat2);
    F u=16.f*sat(lat2),x=lo(15.f,floorF(u));
    auto* curve=biosphere::active.header->spare+2;
    I index=toI(x);
    return mix(toF(readWord(curve,index)),toF(readWord(curve+1,index)),u-x)*.001f-64.f;
}
inline F cover(F mm){
    // [2/2] rational exponential with four squarings.
    F x=mm*(1.f/(14.f*16.f)),a=1.f+sq(x)*(1.f/12.f),b=.5f*x;
    return sat(1.f-sq(sq(sq(sq((a-b)/(a+b))))));
}
} // namespace detail
inline Water<F> waterField(V n,F metres,double solarSeconds){
    detail::Coordinates c(n);
    const auto& s=detail::Sheet<false>::lookup(c.base,solarSeconds);
    F mean=detail::annual(c.lat);
    F fresh=mean-.00553f*hi(0.f,metres)+c.linear(s.fresh),sea=mean+c.linear(s.sea);
    return {fresh,sea,smooth(.55f,-3.6f,fresh),smooth(-1.45f,-4.65f,sea)};
}
// Exact primary photoperiod, shared with the full land and water paths.
inline F daylightField(V n,double solarSeconds){
    detail::Coordinates c(n);
    const auto& s=detail::Sheet<false>::lookup(c.base,solarSeconds);
    return c.linear(s.light);
}
struct Foliage {F annualC,airC,growth,senescence,moisture,daylight,trend;};
namespace detail {
template<bool leaves> inline auto climate(V n,F metres,double solarSeconds){
    Coordinates c(n);
    Planet place(n);
    F mean=annual(c.lat),waterMean=mean-.00553f*hi(0.f,metres),annualC=waterMean+2.7f*(place.rain-.5f);
    auto zone=[&](float t){return lo(t,hi(-t,annualC));};
    F x=40.f+.5f*zone(40.f)+.5f*zone(20.f)+zone(10.f),y=float(supplies-1)*place.wet;
    F i=lo(79.f,floorF(x)),m=lo(float(supplies-2),floorF(y));
    const auto& s=Sheet<true>::lookup(c.base*float(supplies)+m,solarSeconds);
    auto linear=[&](const auto& p){return c.linear(p);};
    F airC=annualC+mix(linear(s.fast),linear(s.slow),place.wet);
    F daylight=linear(s.light),trend=linear(s.trend);
    I index=addi(muli(c.k,columns),addi(toI(i),muli(toI(m),temps)));
    auto interpolate=[&](const auto& p){
        auto at=[&](int offset){return readFloat(p.data()+offset,index);};
        auto low=[&](int offset){return mix(at(offset),at(offset+1),x-i);};
        auto plane=[&](int offset){return mix(low(offset),low(offset+temps),y-m);};
        return mix(plane(0),plane(columns),c.h);
    };
    F moisture=interpolate(s.soil);
    F growth=smooth(-2,11,airC)*smooth(.13f,.49f,daylight)*(.22f+.78f*smooth(.015f,.39f,moisture));
    F autumn=smooth(0,-.52f,trend)*smooth(19,1,airC)+.45f*smooth(.21f,.02f,moisture);
    if constexpr(leaves){
        return Foliage{annualC,airC,growth,sat(autumn),moisture,daylight,trend};
    }else{
        F freshC=waterMean+linear(s.fresh),seaC=mean+linear(s.sea);
        F mm=hi(sq(interpolate(s.recent)),interpolate(s.previous));
        return Result<F>{annualC,airC,freshC,seaC,mm,cover(mm),smooth(.55f,-3.6f,freshC),
                         smooth(-1.45f,-4.65f,seaC),growth,sat(autumn),moisture,interpolate(s.runoff),daylight,trend};
    }
}
} // namespace detail
inline Result<F> field(V n,F metres,double solarSeconds){
    return detail::climate<false>(n,metres,solarSeconds);
}
inline Foliage foliageField(V n,F metres,double solarSeconds){
    return detail::climate<true>(n,metres,solarSeconds);
}
} // namespace peri::season
