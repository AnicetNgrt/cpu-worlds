#pragma once
#include "maps.hpp"
#include "plate-store.hpp"
#include <algorithm>
#include <vector>

// The fine bed may expose islands, but water in each connected pool
// has one gravitational equipotential. All four neighbouring wet gauges
// agree on a single elevation (quantized to thirds of a metre). Interpolate
// occupancy only. A narrow, dry rim repairs subgrid leaks at the catchment
// boundary where the high resolution bed falls below the spill point.
namespace peri::geo::basin {
constexpr float sill=1.625f;
constexpr uint32_t mark=1u<<18;
struct Levels{
    std::vector<uint32_t> wet;
    int n=0,width=0;
    Levels(){
        const auto& chart=plates::pelagos();
        if(!chart.channels)return;
        n=chart.header->n;width=n+2;
        wet.resize(chart.header->cells);
        const auto* data=chart.channels;
        for(int j=0;j<=n;j++)for(int i=0;i<=n;i++){
            int k=j*width+i;
            auto a=data[k],b=data[k+1],c=data[k+width],d=data[k+width+1];
            if(!((a|b|c|d)&mark))continue;
            uint32_t stage=(a&mark?a:b&mark?b:c&mark?c:d)&32767;
            wet[k]=stage|((a&mark)>>3)|((b&mark)>>2)|((c&mark)>>1)|(d&mark);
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
    double stage=0,coverage=0,rim=0,head=0;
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
    return {stage,coverage,rim,coverage>=.15?stage:0.};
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
    F head=0,rim=0,stage=0;
    V rise=V(0);
};
template<bool shading>
inline void gather(Section &out,I index,F x,F y,F weight,V du,V dv,V dm){
    const auto& table=levels();
    if(!table.n)return;
#ifdef __AVX512F__
    I q=_mm512_i32gather_epi32(index,table.wet.data(),4);
#else
    I q=_mm256_i32gather_epi32(reinterpret_cast<const int*>(table.wet.data()),index,4);
#endif
    if(!any(toF(q)>0.f))return;
    F a=toF(shr(muli(q,65536),31)),b=toF(shr(muli(q,32768),31));
    F c=toF(shr(muli(q,16384),31)),d=toF(shr(muli(q,8192),31));
    F sx=ease(x),sy=ease(y);
    F low=mix(a,b,sx),high=mix(c,d,sx);
    F base=mix(low,high,sy),density=base*weight;
    F t=sat(density*(1.f/.15f)),u=sat((density-.15f)*(1.f/.48f));
    out.stage=toF(shr(muli(q,1<<17),17))*(1.f/3);
    out.head=sel(density<.15f,0.f,out.stage);
    out.rim=ease(t)*(1-ease(u));
    if constexpr(shading){
        F rx=6*x*(1-x)*mix(b-a,d-c,sy);
        F ry=6*y*(1-y)*(high-low);
        V derivative=(du*rx+dv*ry)*weight+dm*base;
        F gain=6*t*(1-t)*((1-ease(u))*(1.f/.15f))-6*u*(1-u)*(ease(t)*(1.f/.48f));
        out.rise=derivative*gain;
    }
}
}
namespace peri::geo {
inline double lakeHead(Vec n){return basin::get(n.x,n.y,n.z).head;}
}
