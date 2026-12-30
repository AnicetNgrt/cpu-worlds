#pragma once
#include "maps.hpp"
#include "plate-store.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include "shore-keep.hpp"
#include <vector>

// The fine bed may expose islands, but water in each connected pool
// has one gravitational equipotential. All four neighbouring wet gauges
// agree on a single elevation (quantized to thirds of a metre). Interpolate
// occupancy only. A narrow, dry rim repairs subgrid leaks at the catchment
// boundary where the high resolution bed falls below the spill point.
namespace peri::geo::basin {
constexpr float sill=1.625f;
constexpr uint32_t mark=1u<<18;
// The shore follows the ground. Inside the old lake the ground that stands
// above the level is first worn down to a low shore plain, so that brooks
// meet the water without a trench. Then support is lost where the undug ground
// stood high, and on the ledges of the 1.7 km band. Ground below the level
// keeps its water. Nothing outside the old lake becomes wet.
inline const bool lakeShore=[](){auto p="1";return p&&p[0]=='1'&&!p[1];}();
constexpr double shoreRise=1.,shoreFall=700.,shoreLedge=.7,shoreGrain=.9,shoreGate=45.,plainTop=10.,plainReach=70.,plainSide=.20,plainStart=.05;
// Where something is built (shore-keep.hpp) the old shore stays: the corners of
// the map round such a place are marked in bits 19 to 22 of the packed word and
// the rule fades out over one cell, by the same weights as the coverage.
// 1 = the corner i,j of a map of n cells lies too near for the rule.
inline bool kept(int i,int j,int n){
    double u=(i-.5)*2./n-1.,v=(j-.5)*2./n-1.,b=1.-std::abs(u)-std::abs(v),a=u,c=v;
    if(b<0.){a=(u<0?-1.:1.)*(1.-std::abs(v));c=(v<0?-1.:1.)*(1.-std::abs(u));}
    const double r=1e7/std::sqrt(a*a+b*b+c*c);
    for(const auto& q:shorePlaces){
        const double k=1e7/std::sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]);
        const double x=a*r-q[0]*k,y=b*r-q[1]*k,z=c*r-q[2]*k,reach=q[3]+3000.+8.5e7/n;
        if(x*x+y*y+z*z<reach*reach)return true;
    }
    return false;
}
// Eight cells share an offset and an occupancy byte. A dry packet
// needs only the directory load, including when a reservoir occupies
// another lane in the same span. A live span stores all eight original
// words with one shared zero block for missing spans.
struct Stages {
    static constexpr int shift=3,span=1<<shift;
    std::vector<uint32_t> starts,words;
    void resize(size_t n){
        // The largest accepted plate has (8192 + 2)^2 cells.
        static_assert(((8194u*8194u+span-1)>>shift)<0xffffffu);
        starts.resize((n+span-1)>>shift);
        // One word per directory entry keeps the current sparse
        // map in a single allocation. Denser plates can grow as needed.
        words.reserve(starts.size()+span);
        words.resize(span);
    }
    void assign(size_t i,uint32_t value){
        auto& tag=starts[i>>shift];
        if(!tag){
            tag=uint32_t(words.size()/span)<<8;
            words.resize(words.size()+span);
        }
        tag|=1u<<(i&(span-1));
        words[(tag>>8)*span+(i&(span-1))]=value;
    }
    uint32_t operator[](size_t i)const{
        return words[(starts[i>>shift]>>8)*span+(i&(span-1))];
    }
    bool addresses(I& index)const{
        I coarse=shr(index,shift);
#ifdef __AVX512F__
        I k=_mm512_and_si512(index,ivec(span-1));
        // Each group of eight terrain cells shares one directory
        // word. Its occupancy bits remain specific to each lane.
        int first;
        std::memcpy(&first,&coarse,sizeof(first));
        I base=!_mm512_cmpneq_epi32_mask(coarse,ivec(first))?ivec(starts[first]):
               _mm512_i32gather_epi32(coarse,starts.data(),4);
        if(!_mm512_test_epi32_mask(base,_mm512_sllv_epi32(ivec(1),k)))return false;
#else
        I k=_mm512_and_si512(index,ivec(span-1));
        I base=_mm512_i32gather_epi32(reinterpret_cast<const int*>(starts.data()),coarse,4);
        if(_mm512_testz_si512(base,_mm512_sllv_epi32(ivec(1),k)))return false;
#endif
        index=addi(muli(shr(base,8),span),k);
        return true;
    }
};
// PERI_LAKES (made by planets/live/lakes.cpp): how far the water of a lake stands below the brim of its hollow, because the
// land gives it less water than the air takes. One line per wet corner of the map: the corner, then the step, 511 is a dry
// hollow. Steps are 1 m down to 255 m, then 8 m.
// The ground of the hollow does not change. Its shape hangs on the brim (`stage`), everything wet on the water (`level`, `head`).
constexpr int empty=511,even=255;
inline double fall(int step){return step<=even?step:even+8.*(step-even);}
inline std::vector<uint16_t> drops(const plates::Map& chart){
    std::vector<uint16_t> drop(chart.header->cells);
    const char* path=std::getenv("PERI_LAKES");
    if(!path||!*path)return drop;
    std::ifstream f(path,std::ios::binary);
    uint32_t head[8]{};f.read(reinterpret_cast<char*>(head),sizeof head);
    std::vector<uint32_t> list;
    if(f&&head[0]==0x314b414cu&&head[1]==1&&head[2]==chart.header->check&&head[3]<=chart.header->cells){list.resize(size_t(head[3])*2);f.read(reinterpret_cast<char*>(list.data()),std::streamsize(list.size()*4));}
    if(!f||list.empty()||plates::check(list.data(),list.size())!=head[4])throw std::runtime_error("PERI_LAKES does not fit PERI_CRUST");
    for(size_t i=0;i<list.size();i+=2)if(list[i]<drop.size())drop[list[i]]=uint16_t(std::min(list[i+1],uint32_t(empty)));
    return drop;
}
struct Levels{
    Stages wet;
    int n=0,width=0;
    Levels(){
        const auto& chart=plates::pelagos();
        if(!chart.channels)return;
        n=chart.header->n;width=n+2;
        wet.resize(chart.header->cells);
        const auto* data=chart.channels;
        const auto drop=drops(chart);
        for(int j=0;j<=n;j++)for(int i=0;i<=n;i++){
            int k=j*width+i;
            auto a=data[k],b=data[k+1],c=data[k+width],d=data[k+width+1];
            if(!((a|b|c|d)&mark))continue;
            const int corner=a&mark?k:b&mark?k+1:c&mark?k+width:k+width+1;
            uint32_t stage=data[corner]&32767;
            uint32_t near=0;
            if(lakeShore)near=uint32_t(kept(i,j,n))<<19|uint32_t(kept(i+1,j,n))<<20|uint32_t(kept(i,j+1,n))<<21|uint32_t(kept(i+1,j+1,n))<<22;
            wet.assign(k,stage|((a&mark)>>3)|((b&mark)>>2)|((c&mark)>>1)|(d&mark)|near|uint32_t(drop[corner])<<23);
        }
    }
};
inline const Levels& levels(){static Levels atlas;return atlas;}
// A buried fold buttresses one side of a spill and exposes the other.
// The same material field drives channel displacement. Three bounded
// redistribution steps retain both endpoints of the old dry sill. The
// change is limited by the material already present and the remaining
// fill below the crest. The pressure guard and wet gauges are unchanged.
constexpr double bankDepth=48.,bankScale=.97,bankDatum=.089;
constexpr double ridgeScale=.00049,ridgeDatum=180.;
struct Pool {
    double stage=0,coverage=0,rim=0,head=0,worn=0,flat=0,open=1,level=0,brim=0;   // head: the water here. brim: where it would stand in a full hollow
    double floor(double bed,double ledge,double summit)const{
        double h=std::max(0.,stage+sill-bed);
        double t=std::clamp(.5+(ledge-bankDatum)*bankScale+
                            (summit-ridgeDatum)*ridgeScale,0.,1.);
        double arm=1.92*t*t*(3.-2.*t)-.96,r=rim;
        for(int i=0;i<3;i++)r+=arm*r*(1.-r);
        double q=h*(r-rim);
        return bed+rim*h+q*(bankDepth/(bankDepth+std::abs(q)));
    }
};
inline double ramp(double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);}
inline Pool get(double a,double b,double c,double weight=1.){
    if(!(weight>0))return {};
    const auto& table=levels();
    if(!table.n)return {};
    double den=std::abs(a)+std::abs(b)+std::abs(c);
    if(!(den>0&&std::isfinite(den)))return {};
    double r=1./den,f=std::max(0.,-b);
    double u=(a+(a<0?-f:f))*r,v=(c+(c<0?-f:f))*r;
    double x=(1+u)*(.5*table.n)+.5,y=(1+v)*(.5*table.n)+.5;
    int i=int(x),j=int(y);
    auto code=table.wet[i+table.width*j];
    if(!code)return {};
    int mask=code>>15;
    double sx=ramp(x-i),sy=ramp(y-j);
    double low=(mask&1)*(1-sx)+((mask>>1)&1)*sx;
    double high=((mask>>2)&1)*(1-sx)+((mask>>3)&1)*sx;
    double coverage=((1-sy)*low+sy*high)*weight,stage=(code&32767)/3.;
    double rim=ramp(coverage/.15)*(1-ramp((coverage-.15)/.48));
    double open=1.;
    if(const int near=mask>>4&15)
        open=1.-((1-sy)*((near&1)*(1-sx)+((near>>1)&1)*sx)+sy*(((near>>2)&1)*(1-sx)+((near>>3)&1)*sx));
    const int drop=code>>23;const double level=drop==empty?0.:stage-fall(drop);
    return {stage,coverage,rim,coverage>=.15?level:0.,0.,0.,open,level,coverage>=.15?stage:0.};
}

// over: undug ground over the lake level. ledge: the 1.7 km band in its own units.
// Returns the metres by which the ground is worn down before the lake is dug.
inline double settle(Pool& p,double over,double ledge){
    if(!lakeShore||!(p.coverage>0.)||!(over>0.)||!(p.open>1e-9))return 0.;
    p.flat=p.open*ramp((p.coverage-plainStart)/plainSide);
    const double worn=p.worn=p.flat*(over-plainTop*over/(over+plainReach));
    p.coverage=std::max(0.,p.coverage-p.open*(1.-p.coverage)*(shoreRise*ramp(over/shoreFall)+shoreLedge*ramp(over/shoreGate)*ramp(.5+shoreGrain*ledge)));
    p.rim=ramp(p.coverage/.15)*(1-ramp((p.coverage-.15)/.48));
    p.head=p.coverage>=.15?p.level:0.;p.brim=p.coverage>=.15?p.stage:0.;
    return worn;
}
// The brooks were solved on the ground before it was worn down. Their water and banks go down with it by the same law, so
// that none stands on a dam or in a trench. over: that old ground over the lake, change: what the brook does to it.
template<class T> inline T lowered(T flat,T over,T change){
    auto plain=[&](T o){
        T q;
        if constexpr(std::is_same_v<T,double>)q=std::max(0.,o);
        else q=hi(T(0.f),o);
        return o-flat*(q-T(plainTop)*q/(q+T(plainReach)));
    };
    return plain(over+change)-plain(over);
}

// Reserve a common spill height on every reach that can touch a
// reservoir. The pressure guard bounds the wet interpolation over the
// whole bent reach. The lake itself keeps its original, exact contour.
inline double boundary(double a,double b,double c,double authority){
    const auto& chart=plates::pelagos();
    if(!chart.channels||authority<=0.)return 0.;
    const int n=chart.header->n,width=n+2;
    const double d=std::abs(a)+std::abs(b)+std::abs(c),r=1./d,f=std::max(0.,-b);
    const double u=(a+(a<0?-f:f))*r,v=(c+(c<0?-f:f))*r;
    const double X=(1+u)*(.5*n)+.5,Y=(1+v)*(.5*n)+.5;
    // The projected 128 m grid jitters by <= .276 of a cell per axis.
    // Undoing the cube projection bounds an incident centreline by
    // 459.1 m. Include the 66 m eroded shoulder. Bound each axis of
    // the octahedral map by its analytic directional derivative.
    const double reach=535.;
    const double factor=(.5*n)*reach/(d-1.733*reach);
    auto delta=[&](double axis){
        double x=std::abs(axis),y=1.-x;
        return factor*(std::abs(b)<reach?1.415:std::sqrt(x*x+y*y+(b<0?y*y:x*x)));
    };
    const double dx=delta(u),dy=delta(v);
    const int x0=int(X-dx),x1=int(X+dx),y0=int(Y-dy),y1=int(Y+dy);
    const double upper=std::min(1.,authority+reach*1.5/26800.);
    double stage=0;
    for(int j=y0;j<=y1;++j)for(int i=x0;i<=x1;++i){
        auto index=i+j*width;
        const auto* data=chart.channels;
        uint32_t A=data[index],B=data[index+1],C=data[index+width],D=data[index+1+width];
        if(!((A|B|C|D)&mark))continue;
        double l=ramp(X-dx-i),h=ramp(X+dx-i);
        // Positive bilinear weights. Maxima occur on box corners.
        auto row=[&](uint32_t a,uint32_t b){
            return (a&mark)?((b&mark)?1.:1.-l):((b&mark)?h:0.);
        };
        double low=row(A,B),high=row(C,D);
        double y=ramp(Y+(high>low?dy:-dy)-j);
        double support=((1-y)*low+y*high)*upper;
        uint32_t word=(A&mark)?A:(B&mark)?B:(C&mark)?C:D;
        stage=std::max(stage,double(word&32767)*ramp((support-0.109)/(.15-0.109)));
    }
    return std::ceil(stage*256.)/768.;
}
struct Section{
    F head=0,rim=0,stage=0,cover=0,worn=0,flat=0,open=1.f,level=0,brim=0;
    V rise=V(0),lean=V(0),opening=V(0);
};
template<bool shading>
inline void gather(Section &out,I index,F x,F y,F weight,V du,V dv,V dm){
    const auto& table=levels();
    if(!table.n||!table.wet.addresses(index))return;
#ifdef __AVX512F__
    int first;
    std::memcpy(&first,&index,sizeof(first));
    I q=!_mm512_cmpneq_epi32_mask(index,ivec(first))?ivec(table.wet.words[first]):
        _mm512_i32gather_epi32(index,table.wet.words.data(),4);
#else
    I q=_mm512_i32gather_epi32(reinterpret_cast<const int*>(table.wet.words.data()),index,4);
#endif
    // The occupancy byte already proved at least one nonzero lane.
    F a=toF(shr(muli(q,65536),31)),b=toF(shr(muli(q,32768),31));
    F c=toF(shr(muli(q,16384),31)),d=toF(shr(muli(q,8192),31));
    F sx=ease(x),sy=ease(y);
    F low=mix(a,b,sx),high=mix(c,d,sx);
    F base=mix(low,high,sy),density=base*weight;
    F t=sat(density*(1.f/.15f)),u=sat((density-.15f)*(1.f/.48f));
    // Match get() and the quiet survey interior on mixed packets.
    // At zero support this lane has no assigned reservoir.
    out.stage=mask(toF(shr(muli(q,1<<17),17))*(1.f/3),weight>0.f);
    const F drop=toF(shr(q,23));
    out.level=mask(out.stage-(drop+7.f*hi(0.f,drop-float(even))),(weight>0.f)&(drop<float(empty)));
    out.head=sel(density<.15f,0.f,out.level);
    out.brim=sel(density<.15f,0.f,out.stage);
    out.rim=ease(t)*(1-ease(u));
    if(lakeShore){
        out.cover=density;
        const I near=shr(muli(q,512),28);
        if(any(toF(near)>0.f)){
            F ka=toF(shr(muli(q,4096),31)),kb=toF(shr(muli(q,2048),31)),kc=toF(shr(muli(q,1024),31)),kd=toF(shr(muli(q,512),31));
            F down=mix(ka,kb,sx),over=mix(kc,kd,sx);
            out.open=1.f-mix(down,over,sy);
            if constexpr(shading)out.opening=(du*(6*x*(1-x)*mix(kb-ka,kd-kc,sy))+dv*(6*y*(1-y)*(over-down)))*-1.f;
        }
    }
    if constexpr(shading){
        F rx=6*x*(1-x)*mix(b-a,d-c,sy);
        F ry=6*y*(1-y)*(high-low);
        V derivative=(du*rx+dv*ry)*weight+dm*base;
        F gain=6*t*(1-t)*((1-ease(u))*(1.f/.15f))-6*u*(1-u)*(ease(t)*(1.f/.48f));
        out.rise=derivative*gain;
        if(lakeShore)out.lean=derivative;
    }
}
// kept: share of the ground's slope that is left; tilt: slope added by the edge of the plain.
template<bool shading>
inline F settle(Section& s,F over,F ledge,V slope,V ledgeSlope,F& kept,V& tilt){
    const F o=hi(over,0.f),room=1.f/(o+float(plainReach)),low=float(plainTop)*o*room;
    const auto high=(over>0.f)&(s.cover>0.f)&(s.open>1.e-6f);
    F w=sat((s.cover-float(plainStart))*float(1./plainSide)),part=ease(w),a=part*s.open;
    F worn=mask(a*(o-low),high);
    s.worn=worn;s.flat=mask(a,s.cover>0.f);
    F u=sat(o*float(1./shoreFall)),v=sat(.5f+float(shoreGrain)*ledge),k=sat(o*float(1./shoreGate));
    F gate=ease(k),step=ease(v),full=float(shoreRise)*ease(u)+float(shoreLedge)*gate*step,lost=full*s.open,dry=1.f-s.cover;
    F c=s.cover-dry*lost;auto held=c>0.f;
    F density=mask(c,held);
    F t=sat(density*(1.f/.15f)),q=sat((density-.15f)*(1.f/.48f));
    if constexpr(shading){
        kept=1.f-mask(a*(1.f-float(plainTop*plainReach)*room*room),high);
        tilt=(s.lean*mask((o-low)*(w*(1.f-w)*float(6./plainSide))*s.open,high)+s.opening*mask((o-low)*part,high))*-1.f;
        V d=s.lean*(1.f+lost)-(slope*(u*(1.f-u)*float(6.*shoreRise/shoreFall)+k*(1.f-k)*float(6.*shoreLedge/shoreGate)*step)+ledgeSlope*(gate*v*(1.f-v)*float(6.*shoreLedge*shoreGrain)))*(dry*s.open)-s.opening*(full*dry);
        V turned=d*mask(6*t*(1-t)*((1-ease(q))*(1.f/.15f))-6*q*(1-q)*(ease(t)*(1.f/.48f)),held);
        s.rise=V(sel(high,turned.x,s.rise.x),sel(high,turned.y,s.rise.y),sel(high,turned.z,s.rise.z));
    }
    s.head=sel(high,sel(density<.15f,F(0.f),s.level),s.head);
    s.brim=sel(high,sel(density<.15f,F(0.f),s.stage),s.brim);
    s.rim=sel(high,ease(t)*(1-ease(q)),s.rim);
    return worn;
}
}
namespace peri::geo {
inline double lakeHead(Vec n){return basin::get(n.x,n.y,n.z).head;}
}
