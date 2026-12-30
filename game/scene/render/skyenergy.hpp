#pragma once
#include "irradiance-data.hpp"
#include "sunfield.hpp"
// Diffuse light in curved atmospheres. Mean = pi times the angular
// average of radiance divided by direct normal irradiance. Sky and
// terrain are irradiances incident on opposite horizontal faces.
namespace peri::radiometry {
struct Coefficients {
    const unsigned *a,*b;
    static inline Vec decode(unsigned x){
        return {float(x&1023),float((x>>10)&1023),float(x>>20)};
    }
    // Cache exact decoded endpoints at the original 49 x 25 knots.
    // All four moments share a grid. This replaces repeated gathers
    // when an entire packet reads one cell without sharing any weights.
    struct Grid {
        static constexpr int plane=data::nx*data::ny;
        GasPath::Segment rows[4*plane];
        // Surface and ground return use squared words interpolated
        // *before* scaling. Keep these small rows in their own units
        // to retain the operation order of mixed packets exactly.
        GasPath::Segment surface[data::nx-1],returning[3*(data::ny-1)];
        static void quadratic(const unsigned* p,GasPath::Segment* row,int n){
            auto point=[](unsigned w){
                auto c=decode(w);
                return Vec{c.x*c.x,c.y*c.y,c.z*c.z};
            };
            for(int i=0;i<n-1;i++){
                auto a=point(p[i]),b=point(p[i+1]);
                row[i]={a,{b.x-a.x,b.y-a.y,b.z-a.z}};
            }
        }
        explicit Grid(const unsigned* p){
            quadratic(p+plane,surface,data::nx);
            auto* response=p==data::p0::light?data::p0::reflection:
                           p==data::p3::light?data::p3::reflection:data::p4::reflection;
            for(int k=0;k<3;k++)quadratic(response+data::ny*k,returning+(data::ny-1)*k,data::ny);
            for(int chan=0;chan<4;chan++){
                auto channel=[&](float q){
                    return chan==3?(q-512.f)*(1.f/8192.f):q*q*(.5f/(1023.f*1023.f));
                };
                auto point=[&](int i){
                    Vec q=decode(p[i]);
                    return Vec{channel(q.x),channel(q.y),channel(q.z)};
                };
                for(int j=0;j<data::ny;j++)for(int i=0;i<data::nx-1;i++){
                    int k=chan*plane+j*data::nx+i;
                    Vec a=point(k),b=point(k+1);
                    rows[k]={a,{b.x-a.x,b.y-a.y,b.z-a.z}};
                }
            }
        }
    };
    template<const unsigned* p> static const Grid& prepared(){
        static const Grid lookup(p);
        return lookup;
    }
    const Grid* grid;
    float cap;
    explicit Coefficients(int id){
        if(id==0){a=data::p0::light;b=data::p0::reflection;cap=.13521f;grid=&prepared<data::p0::light>();}
        else if(id==3){a=data::p3::light;b=data::p3::reflection;cap=.13528f;grid=&prepared<data::p3::light>();}
        else {a=data::p4::light;b=data::p4::reflection;cap=.13559f;grid=&prepared<data::p4::light>();}
    }
    static inline V unpack(const unsigned* p,I idx){
        I x=met::word(p,idx);
        return V(toF(x&ivec(1023)),toF(shr(x,10)&ivec(1023)),toF(shr(x,20)));
    }
    static inline F angle(F sun){
        // For a signed half-space the other square-root residual
        // vanishes identically in binary32. Keep mixed packets intact.
        if(all(sun>0)){
            F b=sqrtF(.0121f+3.56f*sun)-.11f;
            return sat(.375f+(.625f/1.78f)*b)*(data::nx-1);
        }
        if(all(sun<0)){
            F a=sqrtF(.0361f+12.96f*(-sun))-.19f;
            return sat(.375f-(.375f/1.62f)*a)*(data::nx-1);
        }
        F x=hi(0,sun);
        F y=hi(0,-sun);
        F a=sqrtF(.0361f+12.96f*y)-.19f;
        F b=sqrtF(.0121f+3.56f*x)-.11f;
        return sat(.375f+(.625f/1.78f)*b-(.375f/1.62f)*a)*(data::nx-1);
    }
    struct Position {
        static constexpr int stride=data::nx,plane=stride*data::ny;
        F u,v;
        I row,index,column;
        const unsigned* source;
        const GasPath::Segment* shared;
        const GasPath::Segment* beam=nullptr;
        const GasPath::Segment* bounce=nullptr;
        const unsigned* response=nullptr;
        Position(const Coefficients& a,F h,F sun):source(a.a){
            F x=angle(sun),y=sqrtF(sat(h/a.cap))*(data::ny-1);
            F i=lo(data::nx-2,floorF(x)),j=lo(data::ny-2,floorF(y));
            u=x-i;v=y-j;
            row=toI(j);column=toI(i);index=addi(column,muli(row,stride));
            F slot=i+j*stride;
            shared=all(absF(slot-slot.v[0])<.5f)?a.grid->rows+int(slot.v[0]):nullptr;
            if(shared){
                beam=a.grid->surface+int(i.v[0]);
                bounce=a.grid->returning+int(j.v[0]);
                response=a.b;
            }
        }
        template<int channel> inline V read(const unsigned* p)const{
            if(shared&&p==source){
                auto line=[&](int dy){
                    const auto& c=shared[channel*plane+dy];
                    return V(c.start)+V(c.delta)*u;
                };
                return mix(line(0),line(stride),v);
            }
            auto at=[&](int k){
                V a=unpack(p+channel*plane+k,index);
                if constexpr(channel==3)return (a-V(512.f))*(1.f/8192.f);
                else return a*a*(.5f/(1023.f*1023.f));
            };
            return mix(mix(at(0),at(1),u),mix(at(stride),at(stride+1),u),v);
        }
        template<int channel> inline V reflected(const unsigned* p)const{
            if constexpr(channel<3)if(shared&&p==response){
                const auto& c=bounce[channel*(data::ny-1)];
                return (V(c.start)+V(c.delta)*v)*(1.f/(1023.f*1023.f));
            }
            const auto* at=p+data::ny*channel;
#ifdef __AVX512F__
            // The complete height profile fits in two registers. The
            // masked load ends at the last knot of this moment.
            static_assert(data::ny>16&&data::ny<=32);
            const auto one=_mm512_loadu_si512(at);
            const auto two=_mm512_maskz_loadu_epi32((1u<<(data::ny-16))-1,at+16);
            auto decode=[&](I x){
                I z=_mm512_permutex2var_epi32(one,x,two);
                return V(toF(z&ivec(1023)),toF(shr(z,10)&ivec(1023)),toF(shr(z,20)));
            };
            V a=decode(row),b=decode(addi(row,ivec(1)));
#else
            V a=unpack(at,row),b=unpack(at+1,row);
#endif
            return mix(a*a,b*b,v)*(1.f/(1023.f*1023.f));
        }
        inline V surface(const unsigned* p)const{
            if(shared&&p==source)return (V(beam->start)+V(beam->delta)*u)*(.5f/(1023.f*1023.f));
            V a=unpack(p+plane,column),b=unpack(p+plane+1,column);
            return mix(a*a,b*b,u)*(.5f/(1023.f*1023.f));
        }
    };
    struct Field {
        V mean,sky,ground,tangent;
    };
    // Two transport solutions per atmosphere. A dark floor isolates
    // scattering of the incoming beam. A uniform unit surface gives
    // the return probability and propagation of a Lambertian emitter.
    // The local geometric series includes repeated ground reflections.
    inline V lampSource(const Position& uv,F mu,V albedo,V direct)const{
        V lamp=V(decode(b[data::ny]));
        V fraction=lamp*lamp*(1.f/(1023.f*1023.f));
        V intensity=albedo*(uv.surface(a)+direct*hi(0,mu));
        V r=V(1)-fraction*albedo;
        return V(intensity.x/r.x,intensity.y/r.y,intensity.z/r.z);
    }
    inline V lampSource(F mu,V albedo,V direct)const{
        return lampSource(Position(*this,0,mu),mu,albedo,direct);
    }
    inline Field read(F h,F mu,V albedo,V direct)const{
        Position uv(*this,h,mu);
        V source=lampSource(uv,mu,albedo,direct);
        return {uv.read<0>(a)+uv.reflected<0>(b)*source,
                uv.read<1>(a)+uv.reflected<1>(b)*source,
                uv.read<2>(a)+uv.reflected<2>(b)*source,
                uv.read<3>(a)};
    }
    inline V average(F h,F mu,V source)const{
        Position uv(*this,h,mu);
        return uv.read<0>(a)+uv.reflected<0>(b)*source;
    }
};
}
