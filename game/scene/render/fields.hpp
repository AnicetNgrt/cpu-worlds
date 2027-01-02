#pragma once
#include "field-moments.hpp"
#include "downstream.hpp"
#include "area-sheet.hpp"
#include "ribbon-area.hpp"
#include "surface-index.hpp"
#include "parts.hpp"
#include "camera-space.hpp"
#include "maps.hpp"
#include "life-store.hpp"
#include "terrace.hpp"
#include "plate-store.hpp"
#include "paleo-store.hpp"
#include "flow-map.hpp"
#include "catchment.hpp"
#include "karst-cover.hpp"
#include "dunes.hpp"
#include "windrows.hpp"
#include <type_traits>
namespace peri::dunes::bedpacket {
// The wide renderer evaluates one 16-ray packet. Keep the scalar D17
// operation order, double world coordinates, and the same Bed samples.
using D8=__m512d;
struct D {
    D8 lo,hi;
    static inline D fixed(double x){return {_mm512_set1_pd(x),_mm512_set1_pd(x)};}
    inline D operator*(D b)const{return {lo*b.lo,hi*b.hi};}
    inline D operator-(D b)const{return {lo-b.lo,hi-b.hi};}
    inline D operator/(D b)const{return {lo/b.lo,hi/b.hi};}
    inline D absolute()const{return {_mm512_abs_pd(lo),_mm512_abs_pd(hi)};}
    inline D root()const{return {_mm512_sqrt_pd(lo),_mm512_sqrt_pd(hi)};}
    inline bool below(D b)const{
        return (_mm512_cmp_pd_mask(lo,b.lo,_CMP_LT_OQ)&_mm512_cmp_pd_mask(hi,b.hi,_CMP_LT_OQ))==255;
    }
    inline bool atMost(D b)const{
        return (_mm512_cmp_pd_mask(lo,b.lo,_CMP_LE_OQ)&_mm512_cmp_pd_mask(hi,b.hi,_CMP_LE_OQ))==255;
    }
    inline double leader()const{return _mm_cvtsd_f64(_mm512_castpd512_pd128(lo));}
    static inline D from(F x){
        return {_mm512_cvtps_pd(_mm512_castps512_ps256(x.v)),_mm512_cvtps_pd(_mm512_extractf32x8_ps(x.v,1))};
    }
    inline F single()const{
        auto a=_mm512_cvtpd_ps(lo),b=_mm512_cvtpd_ps(hi);
        return _mm512_insertf32x8(_mm512_castps256_ps512(a),b,1);
    }
    inline D operator*(double x)const{return {lo*_mm512_set1_pd(x),hi*_mm512_set1_pd(x)};}
    inline D operator+(D b)const{return {lo+b.lo,hi+b.hi};}
};
inline int first(I x){return _mm_cvtsi128_si32(_mm512_castsi512_si128(x));}
inline float first(F x){return _mm_cvtss_f32(_mm512_castps512_ps128(x.v));}

struct Position {
    D x,y,z;
    inline D inner(Axis a)const{return x*a.x+y*a.y+z*a.z;}
    inline Position normalized()const{
        D inv=D::fixed(1.)/(x*x+y*y+z*z).root();
        return {x*inv,y*inv,z*inv};
    }
};
inline bool finite(F x){return all(absF(x)<1.e30f);}
inline F cap(double level,F base,F lake,F margin,F flood){
    F z=(D::fixed(level)+D::from(base)).single();
    F head=(D::fixed(level)+D::from(lake)).single();
    F h=z-hi(head,0.f);
    F wet=sat(flood);
    F high=.43f*hi(h-.75f,0.f);
    F toe=lo(.34f*hi(margin-1.f,0.f),high);
    return (high+(toe-high)*ease(wet))*(1.f-wet)*ease(sat((3800.f-z)/1600.f));
}

inline F split(D x,I& index){
    D a{_mm512_floor_pd(x.lo),_mm512_floor_pd(x.hi)};
    index=_mm512_inserti32x8(_mm512_castsi256_si512(_mm512_cvttpd_epi32(a.lo)),
                             _mm512_cvttpd_epi32(a.hi),1);
    return (x-a).single();
}
inline bool shared(I i){return all(_mm512_cmpeq_epi32_mask(i,ivec(first(i))));}
inline F gather(const float* p,I idx){return _mm512_i32gather_ps(idx,p,4);}
struct C {
    F w[4],g[4];
    template<bool shade> inline void set(F t,int level,F resolve=1.f){
        F s=1.f-t,a=s*s,b=t*t;
        w[0]=(s*a)*(1.f/6.f);w[1]=((4.f-6.f*b)+3.f*b*t)*(1.f/6.f);
        w[2]=((4.f-6.f*a)+3.f*a*s)*(1.f/6.f);w[3]=(t*b)*(1.f/6.f);
        if constexpr(shade){
            g[0]=-.5f*a;g[1]=t*(1.5f*t-2.f);g[2]=s*(2.f-1.5f*s);g[3]=.5f*b;
            // Same bounded slope weights as Bed::Cubic. Keep the
            // height, mass and coverage kernels unchanged.
            if(level>0&&level<Bed::coarse){
                F r=hi(0.f,.25f-absF(s-t));
                F k=(.5f*resolve)*(lo(a,b)-r*r);
                g[0]=g[0]+k;g[1]=g[1]-3.f*k;g[2]=g[2]+3.f*k;g[3]=g[3]-k;
            }
        }
    }
    static inline F sum(F a,F b,F c,F d,const F* w){
        return (a*w[0]+c*w[2])+(b*w[1]+d*w[3]);
    }
};
// Height-only probes return one vector in a register.
struct Height{F z=0;};
struct Value{F z=0,dx=0,dy=0,cover=0;};
template<bool shade> using Sample=std::conditional_t<shade,Value,Height>;
inline Height blend(Height a,Height b,F t){return {mix(a.z,b.z,t)};}
inline Value blend(Value a,Value b,F t){
    return {mix(a.z,b.z,t),mix(a.dx,b.dx,t),mix(a.dy,b.dy,t),mix(a.cover,b.cover,t)};
}
struct Stencil{
    C u,v;
    I index;
    int pitch,base;
    bool identical;
    float inv;
    template<bool shade> inline void init(D x,D y,int level,F pixel){
        int n=W>>level;
        pitch=n+3;inv=1.f/(1<<level);
        I i,j;
        F resolve=shade&&level==1?smooth(1.25f,1.75f,pixel):F(1.f);
        u.set<shade>(split(x*inv-D::fixed(.5),i),level,resolve);
        v.set<shade>(split(y*inv-D::fixed(.5),j),level,resolve);
        index=addi(_mm512_and_si512(i,ivec(n-1)),muli(_mm512_and_si512(j,ivec(n-1)),pitch));
        // Height, coverage and adjacent mass bins use the same positions.
        if(n==4){identical=false;base=-1;return;}
        identical=shared(index);
        if(identical){base=first(index);return;}
        base=_mm512_reduce_min_epi32(index);
        I delta=_mm512_sub_epi32(index,ivec(base));
        Mask second=_mm512_cmpge_epi32_mask(delta,ivec(pitch));
        I local=_mm512_mask_sub_epi32(delta,second,delta,ivec(pitch));
        if(all(_mm512_cmplt_epi32_mask(local,ivec(13)))&&base+4*pitch+16<=pitch*pitch)
            index=_mm512_mask_add_epi32(local,second,local,ivec(16));
        else base=-1;
    }
    template<bool same,bool shade,bool compact=false> inline Sample<shade> read(const float* p,I idx,int offset=0)const{
        F z[4],g[4];
        p+=offset;
        __m512 row[5],end[4];
        if constexpr(compact){
            // The final mip is 4 by 4, padded to 7 by 7. A 32-float
            // window holds every lane's horizontal row. Slide the last
            // window back four to keep its final load inside the guard.
            for(int r=0;r<4;++r){
                int start=r*7-(r==3?4:0);
                row[r]=_mm512_loadu_ps(p+start);end[r]=_mm512_loadu_ps(p+start+16);
            }
        }else if constexpr(!same)for(int r=0;r<5;r++)row[r]=_mm512_loadu_ps(p+r*pitch);
        auto load=[&](int i,int j)->F{
            if constexpr(same)return p[i+j*pitch];
            else if constexpr(compact)return _mm512_permutex2var_ps(row[j],addi(idx,ivec(i+(j==3?4:0))),end[j]);
            else return _mm512_permutex2var_ps(row[j],addi(idx,ivec(i)),row[j+1]);
        };
        for(int i=0;i<4;i++){
            F a=load(i,0),b=load(i,1),c=load(i,2),d=load(i,3);
            z[i]=C::sum(a,b,c,d,v.w);
            if constexpr(shade)g[i]=C::sum(a,b,c,d,v.g);
        }
        Sample<shade> out{C::sum(z[0],z[1],z[2],z[3],u.w)};
        if constexpr(shade){
            out.dx=C::sum(z[0],z[1],z[2],z[3],u.g)*inv;
            out.dy=C::sum(g[0],g[1],g[2],g[3],u.w)*inv;
        }
        return out;
    }
    // In a wide footprint each ray may point at a different patch.
    // Read each contiguous four-texel row once. The vertical cubic still
    // uses (0+2)+(1+3); transpose its results for the horizontal cubic.
    template<int i> static inline F rows(const float* p,const int* ix){
        auto a=_mm512_castps128_ps512(_mm_loadu_ps(p+ix[i]));
        a=_mm512_insertf32x4(a,_mm_loadu_ps(p+ix[i+4]),1);
        a=_mm512_insertf32x4(a,_mm_loadu_ps(p+ix[i+8]),2);
        return _mm512_insertf32x4(a,_mm_loadu_ps(p+ix[i+12]),3);
    }
    template<int i,bool shade> inline void lines(const float* p,const int* idx,F* z,F* g)const{
        F a=rows<i>(p,idx),b=rows<i>(p+pitch,idx),c=rows<i>(p+2*pitch,idx),d=rows<i>(p+3*pitch,idx);
        auto line=[&](const F* weights){
            F w[4];for(int k=0;k<4;k++)w[k]=_mm512_permute_ps(weights[k].v,i*0x55);
            return C::sum(a,b,c,d,w);
        };
        z[i]=line(v.w);
        if constexpr(shade)g[i]=line(v.g);
    }
    static inline void transpose(F* x){
        auto a=_mm512_unpacklo_ps(x[0].v,x[1].v),b=_mm512_unpackhi_ps(x[0].v,x[1].v);
        auto c=_mm512_unpacklo_ps(x[2].v,x[3].v),d=_mm512_unpackhi_ps(x[2].v,x[3].v);
        x[0]=_mm512_shuffle_ps(a,c,0x44);x[1]=_mm512_shuffle_ps(a,c,0xee);
        x[2]=_mm512_shuffle_ps(b,d,0x44);x[3]=_mm512_shuffle_ps(b,d,0xee);
    }
    template<bool shade> inline __attribute__((noinline)) Sample<shade> wide(const float* p)const{
        alignas(64) int ix[16];_mm512_store_si512(ix,index);
        F z[4],g[4];
        lines<0,shade>(p,ix,z,g);lines<1,shade>(p,ix,z,g);
        lines<2,shade>(p,ix,z,g);lines<3,shade>(p,ix,z,g);
        transpose(z);
        Sample<shade> out{C::sum(z[0],z[1],z[2],z[3],u.w)};
        if constexpr(shade){
            out.dx=C::sum(z[0],z[1],z[2],z[3],u.g)*inv;
            transpose(g);out.dy=C::sum(g[0],g[1],g[2],g[3],u.w)*inv;
        }
        return out;
    }
    template<bool shade> inline Sample<shade> tap(const float* p)const{
        if(identical)return read<true,shade>(p,index,base);
        if(base>=0)return read<false,shade>(p,index,base);
        if(pitch==7)return read<false,shade,true>(p,index);
        return wide<shade>(p);
    }
};
struct Dose{
    F stock,pixel,cutoff,t,extra,buried;
    int level=0,low=0;
    int otherLevel=0,otherLow=0;
    Mask other=0;
    inline void cut(const Bed& b){
        if(!any(stock<b.mean)){cutoff=b.mean-stock;return;}
        F u=sqrtF(sat(stock/b.mean))*127.f;
        I i=_mm512_min_epi32(ivec(126),toI(u));
        F a,h;
        if(shared(i)){a=b.fill[first(i)];h=b.fill[first(i)+1];}
        else {a=gather(b.fill.data(),i);h=gather(b.fill.data()+1,i);}
        cutoff=sel(stock<b.mean,mix(a,h,u-toF(i)),b.mean-stock);
    }
    // At a footprint or sand-volume boundary there are usually two
    // distinct stencils. Classify them once for the whole triangle.
    inline __attribute__((noinline)) void pair(const Bed& b){
        static_assert(Bed::bands<=16);
        I levels=addi(shr(_mm512_castps_si512(pixel.v),23),ivec(-127));
        levels=_mm512_min_epi32(ivec(Bed::last+1),_mm512_max_epi32(ivec(0),levels));
        F u=sat(stock/b.mean)*float(Bed::bands*Bed::bands);
        I bin=_mm512_min_epi32(ivec(Bed::bands-1),toI(sqrtF(u)));
        I code=addi(muli(levels,16),_mm512_maskz_mov_epi32(_mm512_cmpge_epi32_mask(levels,ivec(Bed::coarse-1)),bin));
        int a=first(code);
        Mask rest=_mm512_cmpneq_epi32_mask(code,ivec(a));
        int c=first(_mm512_maskz_compress_epi32(rest,code));
        if(any(rest&_mm512_cmpneq_epi32_mask(code,ivec(c)))){level=-1;return;}
        level=a>>4;low=a&15;otherLevel=c>>4;otherLow=c&15;other=rest;
        if(std::min(level,otherLevel)<Bed::coarse)cut(b);
        F k=toF(bin);
        t=sat((u-k*k)/(2.f*k+1.f));
        extra=hi(0.f,stock-b.mean);buried=sat(extra*4.f);
    }
    inline void set(const Bed& b,F s,F w){
        stock=s;pixel=w;
        level=std::clamp(int(__builtin_bit_cast(uint32_t,first(w))>>23)-127,0,Bed::last+1);
        if((level&&any(w<float(1<<level)))||(level<=Bed::last&&!all(w<float(2<<level)))){
            pair(b);return;
        }
        if(level>=Bed::coarse-1){
            F u=sat(s/b.mean)*float(Bed::bands*Bed::bands);
            I bin=_mm512_min_epi32(ivec(Bed::bands-1),toI(sqrtF(u)));
            if(!shared(bin)){pair(b);return;}
            low=first(bin);
            t=sat((u-float(low*low))/float(2*low+1));
            extra=hi(0.f,s-b.mean);buried=sat(extra*4.f);
        }
        if(level<Bed::coarse)cut(b);
    }
    template<bool shade>
    inline __attribute__((noinline)) Sample<shade> exposure(const Bed& b,const D& x,const D& y,int l,int bin)const{
        Stencil q;
        if(l<=Bed::last)q.init<shade>(x,y,l,pixel);
        if(l<Bed::coarse){
            auto h=q.tap<shade>(b.mip[l].data());
            h.z=h.z-cutoff;
            Mask positive=h.z>0.f;
            h.z=mask(h.z,positive);
            if constexpr(shade){
                h.dx=mask(h.dx,positive);h.dy=mask(h.dy,positive);h.cover=sat(h.z*4.f);
            }
            return h;
        }
        auto layer=[&](int i){
            if(l>Bed::last){
                Sample<shade> h{stock};
                if constexpr(shade)h.cover=b.slices[i].back().fraction;
                return h;
            }
            // The zero-mass bed is clipped at the maximum terrain sample.
            if(!i)return Sample<shade>{extra};
            const auto& s=b.slices[i][l-Bed::coarse];
            auto h=q.tap<shade>(s.z.data());
            if constexpr(shade)h.cover=q.tap<false>(s.area.data()).z;
            h.z=h.z+extra;
            return h;
        };
        auto h=blend(layer(bin),layer(bin+1),t);
        if constexpr(shade)h.cover=h.cover+(1.f-h.cover)*buried;
        return h;
    }
    // A wider spread of mass and mip choices retains the original reader.
    template<bool shade>
    inline __attribute__((noinline)) Sample<shade> mixed(const Bed& b,const D& x,const D& y)const{
        alignas(64) double u[16],v[16];
        _mm512_store_pd(u,x.lo);_mm512_store_pd(u+8,x.hi);
        _mm512_store_pd(v,y.lo);_mm512_store_pd(v+8,y.hi);
        Sample<shade> out;
        for(int i=0;i<16;++i){
            auto q=b.sample<shade>(u[i],v[i],b.regime(stock.v[i],pixel.v[i]));
            out.z.v[i]=q.h;
            if constexpr(shade){out.dx.v[i]=q.dx;out.dy.v[i]=q.dy;out.cover.v[i]=q.cover;}
        }
        return out;
    }
    template<bool shade> inline Sample<shade> sample(const Bed& b,const D& x,const D& y)const{
        if(level<0)return mixed<shade>(b,x,y);
        auto read=[&](int l,int bin){
            auto p=exposure<shade>(b,x,y,l,bin);
            if(l>Bed::last||!any(pixel>1.f))return p;
            auto q=exposure<shade>(b,x,y,l+1,bin);
            F weight=ease(sat(pixel/float(1<<l)-1.f));
            if constexpr(shade){
                // Match Bed::sample at the two filtered, resolved levels.
                F w=l>0&&l<Bed::coarse?weight*(1.f-2.f*weight*(1.f-weight)):weight;
                return Value{mix(p.z,q.z,weight),mix(p.dx,q.dx,w),mix(p.dy,q.dy,w),mix(p.cover,q.cover,weight)};
            }
            return blend(p,q,weight);
        };
        auto p=read(level,low);
        if(other){
            auto q=read(otherLevel,otherLow);
            p.z=sel(other,q.z,p.z);
            if constexpr(shade){
                p.dx=sel(other,q.dx,p.dx);p.dy=sel(other,q.dy,p.dy);
                p.cover=sel(other,q.cover,p.cover);
            }
        }
        return p;
    }
};
struct Path16{
    D x,y;
    F xx=1.f,xy=0.f,yx=0.f,yy=1.f;
    struct Knots{
        I centre;
        uint32_t key;
        F row;
        Knots(int i,uint32_t k):centre(ivec(i)),key(k){
            I span=addi(centre,_mm512_setr_epi32(-7,-6,-5,-4,-3,-2,-1,0,1,2,3,4,5,6,7,8));
            row=peri::rand(xori(span,ivec(key)))-.5f;
        }
    };
    template<bool shade> inline __attribute__((always_inline)) void push(float a,float b,float length,float change,const Knots& knots){
        I cell;
        F t=split((x*a+y*b)/D::fixed(length),cell),s=1.f-t;
        F e,f,g,h;
        I at=addi(_mm512_sub_epi32(cell,knots.centre),ivec(6));
        if(all(_mm512_cmplt_epu32_mask(at,ivec(13)))){
            auto sample=[&](int k){return _mm512_permutexvar_ps(addi(at,ivec(k)),knots.row.v);};
            e=sample(0);f=sample(1);g=sample(2);h=sample(3);
        }else{
            auto sample=[&](int k){return peri::rand(xori(addi(cell,ivec(k)),ivec(knots.key)))-.5f;};
            e=sample(-1);f=sample(0);g=sample(1);h=sample(2);
        }
        F p=s*s*s*e+(4.f+t*t*(3.f*t-6.f))*f+(4.f+s*s*(3.f*s-6.f))*g+t*t*t*h;
        D slide=D::from(p*(length*change*(1.f/6.f)));
        x=x+slide*b;y=y-slide*a;
        if constexpr(shade){
            F rate=(s*s*(f-e)+t*t*(h-g)+(1.f+2.f*t*s)*(g-f))*(.5f*change);
            F dx=rate*(a*xx+b*yx),dy=rate*(a*xy+b*yy);
            xx=xx+b*dx;xy=xy+b*dy;yx=yx-a*dx;yy=yy-a*dy;
        }
    }
    template<bool shade> inline void travel(const Station& s){
        const float turn=.8f;
        // Generate the four local knot tables in parallel. The unsheared
        // leader only chooses a window. Each push still uses the exact
        // sheared coordinate and hashes directly if any tap falls outside.
        constexpr float a0=.24253563f,a1=.9510565f,a2=.66143783f,a3=-.4472136f;
        constexpr float b0=.9701425f,b1=-.309017f,b2=.75f,b3=.8944272f;
        constexpr float w0=1579.f,w1=1073.f,w2=437.f,w3=179.f;
        __m256d a=_mm256_setr_pd(a0,a1,a2,a3),b=_mm256_setr_pd(b0,b1,b2,b3);
        __m256d origin=a*_mm256_set1_pd(x.leader())+b*_mm256_set1_pd(y.leader());
        __m128i i=_mm256_cvttpd_epi32(origin/_mm256_setr_pd(w0,w1,w2,w3));
        Knots k0(_mm_extract_epi32(i,0),s.drift),k1(_mm_extract_epi32(i,1),s.drift+45545u);
        Knots k2(_mm_extract_epi32(i,2),s.drift+98329u),k3(_mm_extract_epi32(i,3),s.drift+15517u);
        push<shade>(a0,b0,w0,.43f*turn,k0);
        push<shade>(a1,b1,w1,.36f*turn,k1);
        push<shade>(a2,b2,w2,.20f*turn,k2);
        push<shade>(a3,b3,w3,.14f*turn,k3);
    }
    template<bool shade> inline Sample<shade> join(const Bed& bed,const Station& s,const Dose& dose)const{
        constexpr float inv=.001548F,a=.57735026919f;
        I i,j;
        F u=split((x-y*a)*inv,i),v=split((y*(2.*a))*inv,j);
        Mask flip=u+v>1.f;
        F sign=sel(flip,-1.f,1.f);
        i=_mm512_mask_add_epi32(i,flip,i,ivec(1));j=_mm512_mask_add_epi32(j,flip,j,ivec(1));
        u=sel(flip,1.f-u,u);v=sel(flip,1.f-v,v);
        F px=u+.5f*v,py=.866025403784f*v;
        Sample<shade> z;
        F norm=0.f,gx=0.f,gy=0.f,hx[3],hy[3],f[3],all=0.f,ax=0.f,ay=0.f;
        for(int k=0;k<3;k++){
            hx[k]=px-(k==1?1.f:k==2?.5f:0.f);hy[k]=py-(k==2?.866025403784f:0.f);
            f[k]=hi(0.f,.75f-hx[k]*hx[k]-hy[k]*hy[k]);all=all+f[k];
            if constexpr(shade){const Mask in=f[k]>0.f;ax=sel(in,ax+hx[k],ax);ay=sel(in,ay+hy[k],ay);}
        }
        const F whole=1.f/all;
        for(int k=0;k<3;k++){
            const F part=f[k]*whole,over=part-.3f;
            Mask live=over>0.f;
            if(!any(live))continue;
            F area=over*over*over;
            I a0=k==1?addi(i,toI(sign)):i,b0=k==2?addi(j,toI(sign)):j;
            I key=hash(xori(xori(ivec(s.drift),muli(a0,0x85ebca77u)),muli(b0,0xc2b2ae3du)));
            D du=D::from(toF(_mm512_and_si512(key,ivec(65535))))*(W/65536.);
            D dv=D::from(toF(shr(key,16)))*(W/65536.);
            auto h=dose.sample<shade>(bed,x+du,y+dv);
            z.z=sel(live,z.z+h.z*area,z.z);norm=sel(live,norm+area,norm);
            if constexpr(shade){
                const F d=-6.f*inv*sign*over*over*whole,ex=d*(hx[k]-part*ax),ey=d*(hy[k]-part*ay);
                z.dx=sel(live,z.dx+(h.dx*area+ex*h.z),z.dx);
                z.dy=sel(live,z.dy+(h.dy*area+ey*h.z),z.dy);
                gx=sel(live,gx+ex,gx);gy=sel(live,gy+ey,gy);
                z.cover=sel(live,z.cover+h.cover*area,z.cover);
            }
        }
        F alpha=1.f/norm;
        z.z=z.z*alpha;
        if constexpr(shade){
            z.dx=(z.dx-z.z*gx)*alpha;z.dy=(z.dy-z.z*gy)*alpha;z.cover=z.cover*alpha;
        }
        return z;
    }
};
template<bool shade>
inline __attribute__((noinline)) Sample<shade> process(const Station& s,const Position& n,F stock,F pixel){
    if constexpr(!shade)if(!any(pixel<512.f))return {stock};
    const auto& bed=active.layer[s.form];
    Dose dose;
    dose.set(bed,stock,pixel);
    if(!any(pixel<512.f))return dose.sample<shade>(bed,D::fixed(0),D::fixed(0));
    const double frequency=radius*s.inv;
    Path16 p{n.inner(s.u)*frequency+D::fixed(s.shiftU),n.inner(s.v)*frequency+D::fixed(s.shiftV)};
    p.travel<shade>(s);
    auto g=p.join<shade>(bed,s,dose);
    if constexpr(shade){
        F gx=p.xx*g.dx+p.yx*g.dy,gy=p.xy*g.dx+p.yy*g.dy;
        g.dx=gx;g.dy=gy;
    }
    if(!all(pixel<512.f)){
        g.z=sel(pixel<512.f,g.z,stock);
        if constexpr(shade){
            auto far=dose.sample<shade>(bed,D::fixed(0),D::fixed(0));
            g.dx=mask(g.dx,pixel<512.f);g.dy=mask(g.dy,pixel<512.f);
            g.cover=sel(pixel<512.f,g.cover,far.cover);
        }
    }
    return g;
}
// Respect locate()'s major-axis tie rule and the inclusive last cell.
// A packet straddling a face or a cell still uses the scalar reader.
inline bool cell(const Position& p,int& id,F* w){
    Region r=locate({p.x.leader(),p.y.leader(),p.z.leader()});
    if(!r.valid)return false;
    id=r.a;
    int side=id/(Stride*Stride),k=side/2;
    D q=(k==0?p.x:k==1?p.y:p.z)*((side&1)?-1.:1.);
    D left=k==0?p.y:p.x,up=k==2?p.y:p.z;
    if(!D::fixed(1.e-100).below(q)||!q.below(D::fixed(1.e100)))return false;
    if(k==0?!left.absolute().atMost(q):!left.absolute().below(q))return false;
    if(k==2?!up.absolute().below(q):!up.absolute().atMost(q))return false;
    D m=D::fixed(.5*K),stretch=m/q;
    D u=m+stretch*left,v=m+stretch*up;
    int i=id%Stride,j=(id/Stride)%Stride;
    D a=D::fixed(i),b=D::fixed(j);
    if((i&&!a.atMost(u))||(j&&!b.atMost(v))||(i<K-1&&!u.below(D::fixed(i+1)))||(j<K-1&&!v.below(D::fixed(j+1))))return false;
    F x=sat((u-a).single()),y=sat((v-b).single());
    w[0]=(1.f-x)*(1.f-y);w[1]=x*(1.f-y);w[2]=(1.f-x)*y;w[3]=x*y;
    return true;
}
// rain::sand() for 16 points, with the same steps.
inline rain::Sand<F> supply(const Position& p){
    constexpr int N=rain::Map::N;
    const D one=D::fixed(1.),ay=p.y.absolute(),r=one/(p.x.absolute()+ay+p.z.absolute()),f=(ay-p.y)*.5;
    const auto fold=[&](D a){
        const auto side=[](D8 a,D8 f){return _mm512_mask_sub_pd(_mm512_add_pd(a,f),_mm512_cmp_pd_mask(a,_mm512_setzero_pd(),_CMP_LT_OQ),a,f);};
        return (one+D{side(a.lo,f.lo),side(a.hi,f.hi)}*r)*(.5*N)+D::fixed(.5);
    };
    const auto cell=[](D u){
        const auto at=[](D8 u){return _mm512_min_pd(_mm512_set1_pd(N),_mm512_max_pd(_mm512_set1_pd(1.),_mm512_floor_pd(_mm512_add_pd(u,_mm512_set1_pd(.5)))));};
        return D{at(u.lo),at(u.hi)};
    };
    const D u=fold(p.x),v=fold(p.z),i=cell(u),j=cell(v);
    const I first=addi(toI(i.single()-1.f),muli(toI(j.single()-1.f),rain::Map::W));
    return rain::sand<F>((u-i).single(),(v-j).single(),[&](int k){
        const I c=_mm512_i32gather_epi32(addi(first,ivec(k)),rain::map().bed,4);
        return rain::Sand<F>{toF(c&ivec(65535)),toF(shr(c,16)&ivec(255)),toF(shr(c,24))};});
}
template<bool shade>
inline __attribute__((noinline)) bool grouped(const Origin& o,const V& p,F width,F& layer,V& tilt,F& sand,
                     F lake,F margin,F flood,const V& original,F& pan,F& along,F slope,F higher,F* exposed){
    if(!(finite(width)&&finite(layer)&&finite(lake)&&finite(margin)&&finite(flood)&&
         finite(p.x)&&finite(p.y)&&finite(p.z)))return false;
    F base=layer-o.rise;
    F space=cap(o.raw+o.rise,base,lake,margin,flood);
    Mask land=space>0.f;
    if(!any(land)){layer=base;return true;}
    Position q{D::from(p.x)+D::fixed(o.eye.x),D::from(p.y)+D::fixed(o.eye.y),D::from(p.z)+D::fixed(o.eye.z)};
    F w[4];int id;
    if(!cell(q,id,w))return false;
    auto site=[&](int i)->const Station&{return active.sites[id+(i&1)+(i>>1)*Stride];};
    if(!active.sandy[id]){layer=base;return true;}
    const auto [lies,fine,dose]=supply(q);const F mass=kept(lies,slope,higher,[](F t){return sat(t);});
    F total=0;
    for(int k=0;k<4;k++){
        const auto& s=site(k);
        w[k]=s.dx>0.f?share(w[k],sat((width*s.inv-32.f)*(1.f/96.f))):F(0.f);
        total=total+w[k];
    }
    land&=mass>1.e-4f;
    if(!any(land)){layer=base;return true;}
    F cut=.0035f*total,eased=0.f;
    for(auto& h:w){
        h=hi(0.f,h-cut);
        if(any(h<cut))h=sel(h<cut,h*ease(sat(h/sel(h<cut,cut,F(1.f)))),h);
        eased=eased+h;
    }
    Position n=q.normalized();
    F depth=0,cover=0,windward=0;
    D tx=D::fixed(0),ty=tx,tz=tx;
    width=hi(width,0.f);
    for(int k=0;k<4;k++){
        if(!any(land&(w[k]>0.f)))continue;
        const auto& s=site(k);
        const float metres=s.dx;
        F amount=w[k]/sel(eased>0.f,eased,F(1.f));
        auto g=process<shade>(s,n,mass/metres,width*s.inv);
        depth=depth+amount*metres*g.z;
        if constexpr(shade){
            cover=cover+amount*g.cover;
            D a=D::from(g.dx),b=D::from(g.dy),weight=D::from(amount);
            Position grade{a*s.u.x+b*s.v.x,a*s.u.y+b*s.v.y,a*s.u.z+b*s.v.z};
            tx=tx+grade.x*weight;ty=ty+grade.y*weight;tz=tz+grade.z*weight;
            windward=windward+amount*grade.inner(s.along).single();
        }
    }
    F x=depth/sel(land,space,F(1.f));
    F top=mask(depth/sqrtF(1.f+x*x),land&(depth>0.f));
    layer=sel(land,base+top,base);
    if constexpr(shade){
        F f=ease(sat((top-.02f)/.72f));
        sand=sel(land,f,sand);pan=sel(land,fine,pan);
        along=sel(land,sat(dose*ease(sat((windward+.33f)*1.6f))),along);
        if(exposed)*exposed=sel(land,cover,*exposed);
        Mask slope=land&(f>0.f);
        if(any(slope)){
            D dn=tx*n.x+ty*n.y+tz*n.z;
            F gain=cube(top/hi(depth,1.e-6f))/hi(f,.05f);
            tilt.x=sel(slope,original.x+gain*(tx-n.x*dn).single(),tilt.x);
            tilt.y=sel(slope,original.y+gain*(ty-n.y*dn).single(),tilt.y);
            tilt.z=sel(slope,original.z+gain*(tz-n.z*dn).single(),tilt.z);
        }
    }
    return true;
}
// Across a boundary the packet often contains exactly two cells. Keep
// the same coordinates on each side and mask the other lanes as wet.
template<bool shade>
inline __attribute__((noinline)) bool boundary(const Origin& o,V p,F width,F& layer,V& tilt,F& sand,
                  F lake,F margin,F flood,V original,F& pan,F& along,F slope,F higher,F* exposed){
    if(!(finite(width)&&finite(layer)&&finite(lake)&&finite(margin)&&finite(flood)&&
         finite(p.x)&&finite(p.y)&&finite(p.z)))return false;
    int a=-1,b=-1,j=-1;
    Mask left=0;
    for(int i=0;i<16;++i){
        Region r=locate(o.site(p,i));
        if(!r.valid)return false;
        if(!i)a=r.a;
        if(r.a==a)left|=1u<<i;
        else if(j<0){b=r.a;j=i;}
        else if(b!=r.a)return false;
    }
    if(j<0)return false;
    F result=layer,localSand=sand,localPan=pan,localAlong=along;
    F localCover=shade&&exposed?*exposed:F(0.f);
    V localTilt=tilt;
    for(int k:{0,j}){
        Mask take=k?Mask(~left):left;
        V q=sel(take,p,V(p.x.v[k],p.y.v[k],p.z.v[k]));
        F part=layer;
        if(!grouped<shade>(o,q,sel(take,width,F(width.v[k])),part,localTilt,localSand,lake,margin,
                           sel(take,flood,F(1.f)),original,localPan,localAlong,slope,higher,&localCover))return false;
        result=sel(take,part,result);
    }
    layer=result;
    if constexpr(shade){
        tilt=localTilt;sand=localSand;pan=localPan;along=localAlong;
        if(exposed)*exposed=localCover;
    }
    return true;
}
template<bool shade>
inline void apply(const Origin& o,V p,F width,F& layer,V& tilt,F& sand,F lake,F margin,F flood,
                  V original,F& pan,F& dried,F& along,F slope,F higher,F* exposed){
    if(!o.q||grouped<shade>(o,p,width,layer,tilt,sand,lake,margin,flood,original,pan,along,slope,higher,exposed))return;
    if(boundary<shade>(o,p,width,layer,tilt,sand,lake,margin,flood,original,pan,along,slope,higher,exposed))return;
    o.add<shade>(p,width,layer,tilt,sand,lake,margin,flood,original,pan,dried,along,slope,higher,exposed);
}
} // namespace peri::dunes::bedpacket
namespace peri::dunes::ripplepacket {
// Ripples of the older dunes by the same rule as on the land sheet (land-sand.hpp), on the wind and the grains of the station each belongs to.
using bedpacket::D;
using bedpacket::Position;
inline V axis(Axis a){return V(float(a.x),float(a.y),float(a.z));}
struct Lattice {I x,y;F s,t;};
inline Lattice lattice(D x,D y,double step){
    const auto split=[&](D v,F& rest){v=v*(1./step);const D low{_mm512_floor_pd(v.lo),_mm512_floor_pd(v.hi)};rest=(v-low).single();return _mm512_inserti64x4(_mm512_castsi256_si512(_mm512_cvttpd_epi32(low.lo)),_mm512_cvttpd_epi32(low.hi),1);};      // whole numbers over 16 million do not fit in a float
    Lattice q;q.x=split(x,q.s);q.y=split(y,q.t);return q;
}
// All points of `live` have the four stations of one cell round them. pixel: metres that a ray covers.
inline void grouped(const Origin& o,V p,V normal,V sight,F height,F pixel,Mask live,F sand,V& tilt){
    const Position relative{D::from(p.x)+D::fixed(o.eye.x),D::from(p.y)+D::fixed(o.eye.y),D::from(p.z)+D::fixed(o.eye.z)};const Position n=relative.normalized();
    const V radial(n.x.single(),n.y.single(),n.z.single());const F up=dot(normal,radial),facing=-dot(normal,sight);live&=(up>.6f)&(facing>0.f)&(pixel>0.f);
    F strength[4];int id;if(!any(live)||!bedpacket::cell(n,id,strength))return;
    const auto site=[&](int i)->const Station&{return active.sites[id+(i&1)+(i>>1)*Stride];};F all(0.f);
    for(int k=0;k<4;k++){strength[k]=site(k).dx>0.f?sq(sq(strength[k])):F(0.f);all=all+sq(strength[k]);}
    live&=all>0.f;if(!any(live))return;
    const F even=1.f/sqrtF(sel(live,all,F(1.f))),inv=1.f/hi(.012f,facing);const V slope=radial-normal*(1.f/sel(live,up,F(1.f)));const F steep=sqrtF(dot(slope,slope)),lies=smooth(.52f,.42f,steep);
    for(int k=0;k<4;k++){
        const Station& a=site(k);const F share=even*strength[k]*lies;if(!any(live&(share>.001f)))continue;
        const float grain=.00016f*a.fines+.000285f*(1.f-a.fines),length=450.f*grain;      // metres from crest to crest: half a decimetre for fine sand, more than one for coarse
        const V ax=axis(a.along),ay=axis(a.across),wind=ax-radial*dot(ax,radial),beside=ay-radial*dot(ay,radial);const F climbs=dot(slope,wind),lee=smooth(.05f,.35f,0.f-climbs);
        const V flow=wind-slope*.31f,du=flow+normal*(dot(flow,sight)*inv),dv=beside+normal*(dot(beside,sight)*inv);const F wide=pixel*sqrtF(dot(du,du)+.1f*dot(dv,dv));      // the slope turns them downhill; a pixel covers more ground along the view
        if(!any(live&(wide<1.43f*length)))continue;
        const D x=n.inner(a.along)*radius-D::from(height)*.31,y=n.inner(a.across)*radius;const auto at=[&](double step){return lattice(x,y,step);};
        const Lattice b=at(13.),c=at(6.),q=at(8.5*length);const F patch=windrows::patches(b.x,b.y,b.s,b.t,300),gusts=smooth(-.7f,.2f,windrows::patches(c.x,c.y,c.s,c.t,301));
        const F wave=length*(1.f+2.f*hi(climbs,0.f))*(1.f-.4f*lee)*(1.f+.4f*patch),span=sat(2.f*wide/wave);if(!any(live&(span<1.f)))continue;
        const auto crests=windrows::crests(q.x,q.y,q.s,q.t,F(1.f),F(0.f),F(8.5f*length)/wave,302);
        const F much=share*(1.f/15.f)*(1.f-.85f*lee)*(.35f+.65f*gusts)*windrows::rise(crests,F(.8f),span)*up*sand*(1.f/.689f);      // .689: the scale of loose soil in earth::facet
        tilt=sel(live,tilt+flow*much,tilt);
    }
}
inline void illuminate(const Origin& o,V p,V normal,V d,F h,F pitch,F sand,V& tilt){
    // A crest is at most .12825 m scaled by (1 + 2*.52) * 1.4.
    // On the steepest exposed slope flow can contract by .31*.52.
    Mask live=(sand>0.f)&(pitch<.23f);
    while(live){      // a packet across the border of two cells takes them one after the other
        const int first=__builtin_ctz(unsigned(live));const Region own=locate(o.site(p,first));Mask take=0;for(int i=first;i<16;i++)if((live>>i&1)&&locate(o.site(p,i)).a==own.a)take|=Mask(1u<<i);
        if(own.valid)grouped(o,sel(take,p,V(p.x.v[first],p.y.v[first],p.z.v[first])),normal,d,h,pitch,take,sand,tilt);
        live&=~take;
    }
}
} // namespace peri::dunes::ripplepacket
#include "earth.hpp"
#include "ranges.hpp"
#include "valleys.hpp"
#include "land-sheet.hpp"
#include "biome-suitability.hpp"
#include "volcano.hpp"
#include "erosion.hpp"
#include "land-detail.hpp"
#include "ground-relief.hpp"
#include "shoreline.hpp"
#include "rock-steps.hpp"
#include "rock-walls.hpp"
#include "craters.hpp"
#include "screen-size.hpp"
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>
#include "spectrum.hpp"
#include <algorithm>
#include <stdexcept>
#include <type_traits>
#include "crater.hpp"
#include "fragments.hpp"
#include "boulder-sites.hpp"
#include "sea-phase.hpp"
#include "wind-fronts.hpp"
#include "polar-lens.hpp"
namespace peri::geo {
constexpr int pitchX=501125321,pitchY=1136930381;
constexpr float oneBit=1.f/2147483648.f;
inline uint32_t mixBits(uint32_t x){
    x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu;return x^(x>>16);
}
inline double corner(uint32_t p){
    const auto h=int32_t((p^(p>>15))*0x27d4eb2du);
    return double(h)*oneBit;
}
inline F corner(I p){
    return toF(muli(xori(p,shr(p,15)),0x27d4eb2d))*oneBit;
}
constexpr int pitchZ=1720413743;
#include "isles.hpp"
#include "shelves.hpp"
#include "fracture.hpp"
#include "scarps.hpp"
#include "breakplane.hpp"
struct SampleD {double h,u,v,w;};
IN_FRAME SampleD scalar(int kind,uint32_t seed,double x,double y,double z,double* raw=nullptr,
                      scarp::talus::Record<double>* record=nullptr,bool block=false)
#ifdef PART_FRAME
{
    double a=corner(seed),b=corner(seed+pitchX),c=corner(seed+pitchY),d=corner(seed+pitchX+pitchY);
    if(kind==3||kind==4){
        double s=kind==4?3.78+.62*d:5.29+1.91*d;
        double dx=(x-.5-.17*a)*s,dy=(y-.5-.17*b)*s,dz=(z-.5-.17*c)*s;
        if(block){
            const auto own=boulder::value<true,double>(seed,a,b,c,x,y,z);
            return {own.h,own.x,own.y,own.z};
        }
        double p0=.63*dx+.79*dy-.32*dz,p1=.71*dz-.47*dx+.21*dy;
        double facet=kind==4?0.:.29*std::abs(p0)+.18*std::abs(p1);
        double q=std::max(0.,1-dx*dx-dy*dy-dz*dz-facet);
        double h=kind==4?q*(3.46-q*4.31):q*(1.54-.54*q)*(.71-.29*d);
        double slope=(q>0?-2*s:0.)*(kind==4?3.46-8.62*q:(1.54-1.08*q)*(.71-.29*d));
        if(kind==3){
            double a=std::copysign(.145,p0),b=std::copysign(.09,p1);
            dx+=.63*a-.47*b;dy+=.79*a+.21*b;dz+=-.32*a+.71*b;
        }
        return {h,slope*dx,slope*dy,slope*dz};
    }
    seed+=pitchZ;
    double e=corner(seed),f=corner(seed+pitchX),g=corner(seed+pitchY),h=corner(seed+pitchX+pitchY);
    double u=x*x*(3-2*x),v=y*y*(3-2*y),w=z*z*(3-2*z);
    double p0=a+(b-a)*u,q0=c+(d-c)*u,p1=e+(f-e)*u,q1=g+(h-g)*u;
    double h0=p0+(q0-p0)*v,h1=p1+(q1-p1)*v;
    double value=h0+(h1-h0)*w;
    if(raw)*raw=value;
    double a0=(b-a)+(d-c-(b-a))*v,a1=(f-e)+(h-g-(f-e))*v;
    double du=6*x*(1-x)*(a0+(a1-a0)*w);
    double dv=6*y*(1-y)*((q0-p0)+(q1-p1-(q0-p0))*w);
    double dw=6*z*(1-z)*(h1-h0);
    if(kind<=-3){
        auto shape=kind<=-6?scarp::fault<true>(kind,a,b,c,d,e,f,g,h,x,y,z,value,du,dv,dw,record):
                            shelves::breakage<true>(kind,a,b,c,d,e,f,g,h,x,y,z,value,du,dv,dw);
        return {shape.height,shape.x,shape.y,shape.z};
    }
    if(kind==-2){
        double nx=.71*a+.24,ny=.76*b-.14,nz=.83*c+.09;
        double dx=x-.5,dy=y-.5,dz=z-.5;
        double radius=4.11*(dx*dx+dy*dy+dz*dz);
        double cutoff=std::clamp(1-radius,0.,1.);
        double end=cutoff*cutoff*(3-2*cutoff);
        double edge=-49.32*cutoff*(1-cutoff);
        double p=dx*nx+dy*ny+dz*nz+.132*d+.27*dx*dz;
        double dist=std::sqrt(p*p+.000064),r=(dist-.047)/.041,t=dist/.038;
        double ridge=std::max(0.,1-r*r),trough=std::max(0.,1-t*t);
        double slab=.198*ridge*ridge-.218*trough*trough;
        double power=(-.792*r*ridge/.041+.872*t*trough/.038)*p/dist*end;
        double normal=slab*edge;
        return {.271*value+slab*end,
                .271*du+normal*dx+power*(nx+.27*dz),
                .271*dv+normal*dy+power*ny,
                .271*dw+normal*dz+power*(nz+.27*dx)};
    }
    if(kind==-1){
        double dist=std::sqrt(value*value+.0004),x=(dist-.083)/.093,y=dist/.063;
        double ridge=std::max(0.,1-x*x),trough=std::max(0.,1-y*y);
        double h=.17*value+.314*ridge*ridge*ridge-.176*trough*trough-.037;
        double s=.17+(-1.884*x*ridge*ridge/.093+.704*y*trough/.063)*value/dist;
        return {h,s*du,s*dv,s*dw};
    }
    if(kind==1){
        double r=std::sqrt(value*value+.0025),s=-1.42*value/r;
        return {.53-1.42*r,s*du,s*dv,s*dw};
    }
    if(kind==2){
        double phase=x+.39*value,t=phase-std::floor(phase+.5);
        double ee=t*(8-16*std::abs(t)),r=ee*(.775+.225*std::abs(ee));
        double s=.183*(8-32*std::abs(t))*(.775+.45*std::abs(ee)),m=.817+.39*s;
        return {.183*r+.817*value,s+m*du,m*dv,m*dw};
    }
    if(kind==5){
        double r=std::sqrt(value*value+.0016),t=std::clamp(1-1.17*r,0.,1.);
        double s=-3.51*t*t*value/r;
        return {t*t*t-.314,s*du,s*dv,s*dw};
    }
    if(kind==6){
        double t=std::clamp((value+.11)*4.8,0.,1.);
        double s=.309+.691*4.8*6*t*(1-t);
        return {.309*value+.691*(t*t*(3-2*t)-.5),s*du,s*dv,s*dw};
    }
    if(kind==7){
        double phase=value*3.1,f=phase-std::floor(phase),t=std::clamp((f-.281)*2.21,0.,1.);
        double s=1+.221*3.1*(2.21*6*t*(1-t)-1);
        return {value+.221*(t*t*(3-2*t)-f),s*du,s*dv,s*dw};
    }
    if(kind==8){
        double r=std::sqrt(value*value+.0009);
        double s=.68-.54*value/r;
        return {.68*value-.54*r+.14,s*du,s*dv,s*dw};
    }
    return {value,du,dv,dw};
}
#else
;
#endif
// The same low-frequency continental plate coordinates feed the
// collision surface and every level of rendered relief. Positive shelves
// preserve the original land. Negative cells deepen into ocean basins.
inline constexpr double basinWeight[4]={1.,.59,.16,.03};
inline constexpr double basinRange=.54,basinEdge=-.32,basinDepth=3200.;
#include "terrane.hpp"
#include "lithosphere.hpp"
#include "paleo.hpp"
#include "cinder.hpp"
#include "glacia.hpp"
#include "arete.hpp"
#include "fan.hpp"
// Convert the constant lattice frame once. Retain the original
// double division and round each component to float only afterward.
struct Projection {
    Vec u,v,w;
    float scale;
};
constexpr Projection frameAt(int id,int k){
    const auto& b=basis[k];
    double w=wavelength[k]<0?-wavelength[k]*planets[id][0]*1.e6:wavelength[k];
    return {{float(b[0]/w),float(b[1]/w),float(b[2]/w)},
            {float(b[3]/w),float(b[4]/w),float(b[5]/w)},
            {float(b[6]/w),float(b[7]/w),float(b[8]/w)},float(1./w)};
}
inline constexpr auto projectionTable=[](){
    std::array<std::array<Projection,octaves>,5> table{};
    for(int id=0;id<5;id++)for(int k=0;k<octaves;k++)table[id][k]=frameAt(id,k);
    return table;
}();
// A unit-variance corner field has less variance at cell centres.
// Match the conditional RMS to its spatial integral. For cubic ease,
// integral ((1-s)^2+s^2) du = 26/35. Three axes are independent.
inline float pigmentation(float x,float y,float z){
    auto energy=[](float v){float q=v*v*(3.f-2.f*v);return 1.f-2.f*q*(1.f-q);};
    return 0.64026234f/std::sqrt(energy(x)*energy(y)*energy(z));
}
inline F powerAxis(F q){return 1-2*q*(1-q);}
// The survey around Ravel predates surface fragmentation. Preserve
// its relief through the graded shoulder and feather the imprint
// into the surrounding fracture field with zero edge slope.
namespace survey {
constexpr double inner=3200.,outer=8000.,frequency=0.722,strength=0.894;
struct Preserve {
    double old;
    Vec gradient;
    static Preserve at(double x,double y,double z){
        const auto& q=terrace::sites[0];
        x-=q.up[0]*q.radius;y-=q.up[1]*q.radius;z-=q.up[2]*q.radius;
        double square=x*x+y*y+z*z;
        if(square>=outer*outer)return {0.,{}};
        if(square<=inner*inner)return {1.,{}};
        double length=std::sqrt(square);
        double t=(outer-length)/(outer-inner);
        double slope=-6.*t*(1.-t)/((outer-inner)*length);
        return {t*t*(3.-2.*t),{float(slope*x),float(slope*y),float(slope*z)}};
    }
};
struct Band {
    F old=0;
    V gradient=V(0);
    inline void at(V p){
        F square=dot(p,p);
        if(!any(square<float(outer*outer)))return;
        F length=sqrtF(square);
        F t=sat((float(outer)-length)*(1.f/float(outer-inner)));
        old=t*t*(3.f-2.f*t);
        gradient=p*((-6.f/float(outer-inner))*t*(1.f-t)/hi(.1f,length));
    }
};
}
#include "joint-bed.hpp"
struct Stratum {
    Vec axisU,axisV,axisW,gradient,vertical{};
    float curvature=0;
    float phaseX,phaseY,phaseZ,origin,originTint,scale,amp,wavelengthMeters,originOffset;
    // The local integer cube is a common case across a horizon packet.
    float table[8]{};
    // Crater phase for kind >= 15, integer block address for Pelagos band 10.
    Vec fracturePhase{};
    int32_t prepared=0;
    bool valid=false;
    bool excavated=false;
    int32_t salt;
    int kind;
    float margin=0;
    void prepareCorners(){
        // Fracture phases occupy table for the secondary impact bands.
        if(kind>=15)return;
        prepared=salt;
        valid=true;
        for(int j=0;j<8;j++){
            uint32_t t=uint32_t(salt)+(j&1?pitchX:0)+(j&2?pitchY:0)+(j&4?pitchZ:0);
            table[j]=float(corner(t));
        }
    }
    template<bool rooting=false> double source(int id,int k,double x,double y,double z,double previous,const Vec& prior,const lithosphere::Location* crust=nullptr){
        const auto& b=basis[k];
        double w=wavelength[k]<0?-wavelength[k]*planets[id][0]*1.e6:wavelength[k];
        kind=types[id][k];
        if(kind>=9)previous*=.075;
        double u=(x*b[0]+y*b[1]+z*b[2])/w+.391*previous;
        double v=(x*b[3]+y*b[4]+z*b[5])/w-.277*previous;
        double l=(x*b[6]+y*b[7]+z*b[8])/w+.197*previous;
        double i=std::floor(u),j=std::floor(v),m=std::floor(l);
        uint32_t hash=uint32_t(int64_t(i))*pitchX+uint32_t(int64_t(j))*pitchY+uint32_t(int64_t(m))*pitchZ+
            uint32_t(int(planets[id][3])+k*231)*0x29184e6du;
        SampleD s;
        Vec terrainGrade{};
        float transported=0,primary=0;
        double pigment=0.;
        if(kind>=9){
            double radius=planets[id][0]*1.e6;
            double nx=(x*b[0]+y*b[1]+z*b[2])/radius,ny=(x*b[3]+y*b[4]+z*b[5])/radius,nz=(x*b[6]+y*b[7]+z*b[8])/radius;
            vertical={float(nx),float(ny),float(nz)};curvature=float(w/radius);
            auto impact=(kind>=15?train<true,double>:crater<true,double>)(kind,corner(hash),corner(hash+pitchX),corner(hash+pitchY),corner(hash+pitchX+pitchY),u-i,v-j,l-m,nx,ny,nz);
            s={impact.h,impact.du,impact.dv,impact.dw};
            if(kind>=15){
                // An independent body-centred cubic field carries the
                // fractured substrate. It keeps the same geodesic address
                // below each crater without a finite set of Fourier modes.
                constexpr double rate=survey::frequency;
                double pu=rate*u,pv=rate*v,pw=rate*l;
                double ii=std::floor(pu),jj=std::floor(pv),kk=std::floor(pw);
                pu-=ii;pv-=jj;pw-=kk;
                fracturePhase={float(pu),float(pv),float(pw)};
                uint32_t base=uint32_t(int64_t(ii))*pitchX+uint32_t(int64_t(jj))*pitchY+uint32_t(int64_t(kk))*pitchZ+
                              uint32_t(int(planets[id][3])+k*231)*0x29184e6du+0x3a0c57b9u;
                prepared=int32_t(base);
                valid=false;
                auto raw=arete::crest(base,pu,pv,pw,true);
                constexpr double gain=rate*survey::strength/.434;
                basement::Shape<double> rock{raw.tint*survey::strength,raw.x*gain,raw.y*gain,raw.z*gain};
                auto saved=survey::Preserve::at(x,y,z);
                auto old=basement::terrain<true>(table,nullptr,u,v,l);
                double extra=(old.value-rock.value)*amplitude(id,k);
                if(saved.old==1.)rock=old;
                else if(saved.old>0.){
                    auto blend=[&](double v,double reference){return v+saved.old*(reference-v);};
                    rock={blend(rock.value,old.value),blend(rock.x,old.x),blend(rock.y,old.y),blend(rock.z,old.z)};
                }
                const auto surface=carrier(kind,rock.value);
                float rateChange=float(extra*surface.g);
                terrainGrade={rateChange*saved.gradient.x,rateChange*saved.gradient.y,rateChange*saved.gradient.z};
                s.h+=surface.h;s.u+=surface.g*rock.x;s.v+=surface.g*rock.y;s.w+=surface.g*rock.z;
                impact.deposit+=raw.tint*survey::strength;
            }
            if(kind==14){
                const auto old=scalar(0,hash,u-i,v-j,l-m);
                s.h+=.948*old.h;s.u+=.948*old.u;s.v+=.948*old.v;s.w+=.948*old.w;
            }
            originTint=float(impact.deposit);
        }else if(kind==-8){
            vertical={float(x),float(y),float(z)};
            scarp::talus::Record<double> record{x,y,z};
            s=scalar(kind,hash,u-i,v-j,l-m,&pigment,&record);
            double gain=amplitude(id,k);
            terrainGrade={float(record.dx*gain),float(record.dy*gain),float(record.dz*gain)};
        }else s=scalar(kind,hash,u-i,v-j,l-m,&pigment,nullptr,id==0&&k==10);
        if(id==0&&k==10&&clearing::plan.mask){
            fracturePhase={float(i),float(j),float(m)};
            excavated=clearing::plan.has(int(i),int(j),int(m));
            if(excavated)s={0.,0.,0.,0.};
        }
        if(crust&&(kind==5||k==2)&&crust->evolved>0){
            auto a=arete::crest(hash,u-i,v-j,l-m,k==2);
            auto steer=[&](double old,double value){return crust->evolved==1?value:old+crust->evolved*(value-old);};
            transported=float((a.h-s.h)*amplitude(id,k));
            primary=float(steer(pigment,a.tint));
            s={steer(s.h,a.h),steer(s.u,a.x),steer(s.v,a.y),steer(s.w,a.z)};
        }
        // Tree eligibility integrates positions on all 17 strata. The
        // finest slope used by a trunk is the 30 m carrier (index 9).
        if constexpr(rooting){
            origin=float(s.h);
            if(k==8||k==11||k==12)originTint=float(pigment);      // the bands whose steps are taken out again
            wavelengthMeters=float(w);
            if(k>=10){gradient={};return s.h;}
        }
        phaseX=float(u-i);phaseY=float(v-j);phaseZ=float(l-m);salt=int32_t(hash);
        if(kind<=-3){
            float m=std::min({phaseX,phaseY,phaseZ,1-phaseX,1-phaseY,1-phaseZ});
            float n=std::min({std::abs(phaseX-phaseY),std::abs(phaseX-phaseZ),std::abs(phaseZ-phaseY)});
            margin=.62f*std::min(m,.707f*n);
        }
        origin=float(s.h);
        if(kind<9)originTint=float(pigment);
        if(kind<=-6)originTint*=pigmentation(phaseX,phaseY,phaseZ);
        if(crust&&(kind==5||k==2)&&crust->evolved>0)originTint=primary;
        amp=float(amplitude(id,k));
        const auto& chart=projectionTable[id][k];
        scale=chart.scale;wavelengthMeters=float(w);
        auto slope=[&](int a){return float((b[a]*s.u+b[a+3]*s.v+b[a+6]*s.w)*amplitude(id,k)/w);};
        float coupling=float((s.u*.391-s.v*.277+s.w*.197)*amplitude(id,k));
        if(kind>=9)coupling*=.075f;
        gradient={slope(0)+coupling*prior.x,slope(1)+coupling*prior.y,slope(2)+coupling*prior.z};
        if(kind>=15||kind==-8){
            gradient.x+=terrainGrade.x;gradient.y+=terrainGrade.y;gradient.z+=terrainGrade.z;
        }
        if(transported){
            gradient.x+=crust->dm.x*transported;
            gradient.y+=crust->dm.y*transported;
            gradient.z+=crust->dm.z*transported;
        }
        axisU=chart.u;axisV=chart.v;axisW=chart.w;
        return s.h;
    }
    template<bool rooting=false> double setup(int id,int k,double x,double y,double z,double previous,const Vec& prior,const lithosphere::Location* crust=nullptr){
        const double value=source<rooting>(id,k,x,y,z,previous,prior,crust);
        if constexpr(rooting)if(k>=10)return value;
        float average=spectra[id][k].mean;
        if(crust&&plates::pelagos().bed&&k>=2&&k<=8)
            average+=float(crust->evolved)*(layersByArea.continent[k].mean-average);
        originOffset=(origin-average)*amp;
        return value;
    }
};
#include "mineral-area.hpp"
// Differential denudation across a hard bed between weaker layers.
// The signed separation is in metres. It measures the tilted carrier
// against the revealed apron and the youngest, finer weathering front.
// The polynomial moves material from the foot to the crest. It joins
// the unchanged parent with continuous value, slope and curvature.
namespace hardbed {
template<class T> struct Contact {
    T depth,gate,u2;
    explicit Contact(T separation):depth(separation-19.03006){
        T u=depth*(1./14.);
        u2=u*u;
        if constexpr(std::is_same_v<T,double>)gate=std::max(0.,1.-u2);
        else gate=hi(0.f,1.f-u2);
    }
    T relief()const{return (1.24*depth)*(gate*gate*gate);}
    T slope()const{return 1.24*(gate*gate)*(1.f-7.f*u2);}
};
inline double height(double fold,double apron,double weather,double gain){
    return gain*Contact<double>(.13*fold+.53*apron+.42*weather).relief();
}
}
#include "watershed.hpp"
#include "ranges-life.hpp"
#include "regional.hpp"
#include "nursery.hpp"
struct RiverAtlas;
struct ShoreForest;
namespace skylight {struct Dome;}
namespace igneous {struct AshShadow;}
namespace beacons {struct Bin;}
// A world-anchored boundary sample shared by displacement and shading.
// The vector first moment distinguishes incoming waves travelling with or
// against the open channel. Distance is in physical metres.
struct Anchorage {
    F action=1.f,range=64.f,coupling=0.f;
    V first=V(0),out=V(0);
    F wake=0.f,force=0.f,turbulence=0.f;
    F jet=0.f,jetAge=0.f,crossJet=0.f;
    V wakeGradient=V(0);
    F ours=0.f,beside=0.f,seep=0.f,surf=1.f;V current=V(0);                                    // civ-wash.hpp: air driven in at what people built, and the current that carries it
};
namespace littoral {struct ShorePatch;struct WaterWindow;}
struct WaterBoundary {
    void* data=nullptr;
    Anchorage (*sample)(const void*,V,F)=nullptr;
    explicit operator bool()const{return sample!=nullptr;}
};
// A resistant sheet caps a more erodible unit. The local excavation
// phase cuts the sheet against the dip of two older, broader parents.
// Both sides feather back to the original relief. The break in slope
// belongs to this formation, so it need not follow a planetary contour.
namespace cuesta {
inline double coefficient(int id,int k){
    if(k==6)return 1.;
    if(k==5)return id==2?.152:.28;
    return id==2?-.124:-.135;
}
template<class T> inline T limit(T x){
    if constexpr(std::is_same_v<T,double>)return std::clamp(x,0.,1.);
    else return sat(x);
}
template<class T> struct Ramp {
    T t;
    double inverse;
    Ramp(T x,double a,double b):t(limit((x-a)*(1./(b-a)))),inverse(1./(b-a)){}
    T value()const{return t*t*(3.-2.*t);}
    T slope()const{return t*(1.-t)*(6.*inverse);}
};
// The exposed parent is a compound of kilometre-scale folds and the
// superposed crater rim or buried vent. Sheet strength and dip respond
// together. Younger jointing displaces the break along its strike.
template<class T> struct Exposure {
    T height,dDepth,dOlder,dYoung;
    Exposure(int id,T phase,T older,T younger){
        const bool moon=id==2;
        Ramp<T> resistant(older,moon?-.26:-.43,moon?.22:.25);
        const double slip=moon?.062:.051,maximum=moon?103.:108.;
        T plunge=phase+younger*slip;
        // A thicker displaced cap feeds a longer granular apron. The
        // physical runout is measured in the same inclined parent phase
        // as the buried ledge and tapers with the original contact.
        T span=moon?.20+.19*resistant.value():T(.123);
        T width=moon?1./span:T(1.);
        Ramp<T> cap(moon?(plunge-.0265)*width:plunge,moon?-.5:.064,moon?.5:.187);
        // The displaced apron balances the signed volume of the
        // weathered crest in a global, area-weighted survey.
        Ramp<T> base(plunge,moon?-.43464:-.22577,moon?.43536:.50423);
        T mass=(cap.value()-base.value())*maximum;
        T response=.09+1.27*resistant.value();
        height=mass*response;
        T rise=cap.slope()*width;
        dDepth=(rise-base.slope())*(maximum*response);
        dOlder=mass*(1.27*resistant.slope());
        // Differentiating the apron width is essential on hard contacts.
        if(moon)dOlder=dOlder-(rise*maximum*response)*((plunge-.0265)*width)*(.19*resistant.slope());
        dYoung=dDepth*slip;
    }
};

inline double anchor(int id,double x,double y,double z,double phase,double older,double younger){
    const auto& g=terrace::sites[id-2];
    auto distance=[](double u,double v,double w){return std::sqrt(u*u+v*v+w*w);};
    double r=distance(x-g.up[0]*g.radius,y-g.up[1]*g.radius,z-g.up[2]*g.radius);
    double gain=Ramp<double>(r,paleo::Front::inner,paleo::Front::outer).value();
    if(id==2){
        // The independent lunar reference is protected under the
        // same datum as Unroofing. Keep its continuous shoulder.
        const double t=g.radius/std::sqrt(457.);
        double d=distance(x+12.*t,y+13.*t,z-12.*t);
        gain*=Ramp<double>(d,36000.,68000.).value();
    }
    return gain*Exposure<double>(id,phase,older,younger).height;
}
template<bool shading> inline void project(int id,const paleo::Front& map,V p,F footprint,
                                           F& phase,V& gradient,F older,V prior,F younger,V cracks){
    F retain=smooth(75.f,12.f,footprint);
    const auto bench=Exposure<F>(id,phase,older,younger*retain);
    V da=V(map.reserve)+p;
    F r=sqrtF(dot(da,da));
    Ramp<F> a(r,paleo::Front::inner,paleo::Front::outer);
    F gain=a.value();
    V taper(0);
    if constexpr(shading)taper=da*(a.slope()/hi(r,1.f));
    if(id==2){
        const float q=float(terrace::sites[0].radius/std::sqrt(457.));
        V db=(V(map.origin)+V(12*q,13*q,-12*q))+p;
        F d=sqrtF(dot(db,db));
        Ramp<F> b(d,36000.,68000.);
        if constexpr(shading)taper=taper*b.value()+db*(gain*b.slope()/hi(d,1.f));
        gain=gain*b.value();
    }
    F rise=bench.height;
    // The projected support is constant over a single sample. Filter
    // the bench and its derivative with the same response.
    F height=smooth(194.f,39.f,footprint);
    if constexpr(shading){
        V wrack=gradient*bench.dDepth+prior*bench.dOlder+cracks*(retain*bench.dYoung);
        gradient=(wrack*gain+taper*rise)*height;
    }
    phase=rise*gain*height;
}
}

struct CurveSupport {float inner,outer;};
// Both gate and adapt are inverse square roots of one plus a
// nonnegative residual. These bilinear transfer functions therefore
// attain their envelope at corners of the unit square.
constexpr CurveSupport curveSupport(int id,float scale,float gate,float adapt){
        if(id==2){
            return {.022f*scale+(.000079f-.022f*scale)*adapt,
                    .113f*scale+(.000335f-.113f*scale)*adapt};
        }else if(id==0){
            return {.000031f+.000284f*gate,
                    .000078f+.00051f*gate};
        }else if(id==3){
            return {.000019f+.000291f*gate*adapt,
                    .000078f+.001022f*gate*adapt};
        }else{
            return {.000009f+(.000030f+.000088f*adapt)*gate,
                    .000045f+(.000125f+.000390f*adapt)*gate};
        }
}

// Project the four exposed bands onto channel width in metres. The
// two finer bands transmit the same fraction of loose soil relief as
// of its slope. A bank no longer turns the 43 cm ledges into metre
// scale corrugations while the lighting assumes a smooth shoulder.
inline constexpr float fringeScale[4]={2.24f,1.29f,.655f*.201f,.23f*.201f};
#include "vault.hpp"
#include "lakes.hpp"
struct Frame {
    // A wild root uses the same physical interval as the ground solver.
    // Planted terraces may extend it after their registry is published.
    static constexpr double surfaceCeiling=17800.;
    static constexpr double surfaceFloor(int body){return std::max(100.,planets[body][2]);}
    lakes::Field melt;
    vault::Rock carved{};
    PolarLens detector{};
    WaterBoundary boundary{};
    const littoral::ShorePatch* waterSheet=nullptr;
    const littoral::WaterWindow* waterWindow=nullptr;
    const skylight::Dome* dome=nullptr;
    const beacons::Bin* emitters=nullptr;
    const igneous::AshShadow* ashShadow=nullptr;
    float now=0;
    Vec shutter{};
    double exposure=0;
    const RiverAtlas* riverImage=nullptr;
    const ShoreForest* lakeTrees=nullptr;
    const WindFronts* wind=nullptr;
    hydro::Chart chart;
    bool radialProfile=false;
    float riverWet=0,riverCover=0,riverMargin=1.e6f,bedOffset=0;
    double riverTime=0;
    float plunge=0,riverJet=0;
    float lakeStage=0,riverDepth=0,riverEdge=1.e6f,riverRise=0;
    float riverCarved=0;             // how far a river has cut this ground below the land beside it, metres, zero or less
    Vec riverSlope{},riverCourse{};
    // Transfer of the uncut bed slope through the resolved bank profile.
    // The horizontal derivative is stored separately in riverSlope.
    float riverBedScale=1.f;
    // The local contact stores the uncovered part of a tributary.
    // Also carry the regional column premultiplied by its wet area.
    float trunkImmersion=0.f;
    int id;
    float r,eye,altitude,raw,level,clearance,low,high;
    float deep=0.f;      // Raw height of the old sea floor, before any island.
    float islandShare=0.f;
    float inheritedBlock()const{return layers[10].origin*(1.f-islandShare);}
    Vec up;
    float projection=0.f;
    // Source wavelengths are calibrated in metres per conical sample.
    // 1080/1.386 maps the legacy nominal aperture to unity.
    float catchmentScale()const{return projection>0.f?pixelScale()*.469f:1.f;}
    // put-ground.py: PERI_BY_PIXEL "ground"
    static bool byPixel(){static const bool on=screen::by("ground");return on;}
    float seen()const{return byPixel()&&projection>0.f?altitude-clearance+clearance*std::min(1.f,pixelScale()):altitude;}
    float pixelScale()const{return projection>0.f?projection*(1080.f/1.386f):1.f;}
    double scalarHeight;
    double iceSpot[4]{};      // foot of the eye in metres from the middle, and its height: icewall.hpp hangs its patterns on it
    float shelf=0, headroom=0;
    // Keep the low part of the survey datum for sub-millimetre
    // hydraulic work at high absolute elevations.
    float lowResidual=0;
    jointbed::Origin joints[4]{};
    struct PressureOrigin {float raw,low,lowResidual,headroom,shift;};
    PressureOrigin parentBed{};
    terrane::Rise rise{};
    lithosphere::Location crust{};
    fan::Coordinates eroded{};
    dunes::Origin desert{};
    float desertRise=0.f;
    ranges::Origin solved{};valleys::Origin valley{};landsheet::Eye landSheet{};float sheetShift=0.f;
    erosion::Origin gullies{};rocksteps::Origin steps{};relief::Origin reliefOrigin{};Vec reliefTilt{};float strand=shoreline::FAR,sanded=0.f,coast=0.f;      // metres from the end of the beach up the land, and the share of beach sand here: shoreline.hpp
    float pits=0.f;
    double erosionDry=0.;
    // slope of the rock steps alone, at this place
    Vec stepsSlope()const{Vec q=valley.tilt;for(int k=2;k<=7;k++){const float w=k>2?float(crust.amplitude):1.f;const auto& g=layers[k].gradient;q.x+=g.x*w;q.y+=g.y*w;q.z+=g.z*w;}return {q.x*steps.steep+steps.extra.x,q.y*steps.steep+steps.extra.y,q.z*steps.steep+steps.extra.z};}
    float solvedRise=0.f,wornGround=0.f,fineOwn=0.f,fineOwn8=0.f,fineOwn9=0.f,fineMean9=0.f;
    Stratum layers[octaves];
    // Soil and crystal grain occupy a volume through the contact, not
    // a projection onto the reference sphere. Keep the integer address
    // and sub-cell phase separate even for the 1.1 mm inclusions.
    struct GrainOrigin {float x,y,z;int32_t salt;};
    GrainOrigin grainOrigin[6];
    void startGrain(double x,double y,double z){
        for(int k=11;k<=16;k++){
            const auto& b=basis[k];
            uint32_t salt=uint32_t(int(planets[0][3])+k*231)*0x29184e6du+0x084d7bf1u;
            auto phase=[&](int dim,int pitch){
                double q=(x*b[dim]+y*b[dim+1]+z*b[dim+2])/wavelength[k];
                double i=std::floor(q);
                salt+=uint32_t(int64_t(i))*pitch;
                return float(q-i);
            };
            float u=phase(0,pitchX),v=phase(3,pitchY),w=phase(6,pitchZ);
            grainOrigin[k-11]={u,v,w,int32_t(salt)};
        }
    }
    // Near the eye, evaluating a mountainous layer as the difference
    // of two kilometre-scale single precision samples loses millimetres.
    // Carry a quadratic differential of the original warped height.
    // Compute the second derivative once per viewpoint from symmetric
    // gradients, using the same scalar evaluation as ground contact.
    static constexpr int curveCount=6;
    struct Curve {Vec dx,dy,dz,slope;float inner,outer;};
    // On a steep cooled ledge the ramp grade is continuous, but its
    // curvature jumps. Differentiate the smooth carrier instead.
    static Vec carrierGrade(const Stratum& l){
        float t=std::clamp((l.originTint+.11f)*4.8f,0.f,1.f);
        float inv=1.f/(.309f+.691f*4.8f*6.f*t*(1-t));
        return {l.gradient.x*inv,l.gradient.y*inv,l.gradient.z*inv};
    }
    Curve profile[curveCount]{};
    bool quadratics=false;
    void calibrate(double x,double y,double z){
        // Above this conservative shell, even the nearest summit
        // lies beyond the interpolation support of the longest band.
        quadratics=(id>=2||(id==0&&crust.evolved==1.))&&altitude<22200.f;
        if(!quadratics)return;
        if(id==0)crust.prepare();
        struct Reuse {int body=-1;double x=0,y=0,z=0;Curve profiles[curveCount];};
        static thread_local Reuse known;
        if(known.body==id&&known.x==x&&known.y==y&&known.z==z){
            std::copy_n(known.profiles,curveCount,profile);
            return;
        }
        const double r=planets[id][0]*1.e6;
        const double gain=r/std::sqrt(x*x+y*y+z*z);
        const double origin[3]={x*gain,y*gain,z*gain};
        const double h=id==2?.080:.125;
        for(int dim=0;dim<3;dim++){
            Vec less[curveCount];
            double base[curveCount];
            for(int side:{-1,1}){
                double v[3]={origin[0],origin[1],origin[2]};
                v[dim]+=side*h;
                double previous=0;
                Vec prior{};
                for(int k=0;k<curveCount;k++){
                    Stratum l{};
                    previous=l.setup(id,k,v[0],v[1],v[2],previous,prior,id==0?&crust:nullptr);
                    auto g=l.gradient;
                    const float amp=l.amp;
                    prior={g.x/amp,g.y/amp,g.z/amp};
                    if(k<2&&id!=2)continue;
                    if(l.kind==6)g=carrierGrade(l);
                    if(side<0){less[k]=g;base[k]=previous;continue;}
                    Vec a=less[k];float w=float(.5/h);
                    Vec b={(g.x-a.x)*w,(g.y-a.y)*w,(g.z-a.z)*w};
                    auto& q=profile[k];
                    // On crater rims the phase warp has steep angular terms.
                    // A derivative of the complete height captures those too.
                    if(l.kind==6)q.slope=carrierGrade(layers[k]);
                    if(id==2||l.kind==13)(dim==0?q.slope.x:dim==1?q.slope.y:q.slope.z)=float((previous-base[k])*(.5/h)*amplitude(id,k));
                    (dim==0?q.dx:dim==1?q.dy:q.dz)=b;
                }
            }
        }
        // Compare the predicted slope with independent samples at a
        // physical radius. Where a fault or sill crosses the stencil,
        // shorten the support of the local differential continuously.
        float residual[curveCount]{};
        auto sq=[](Vec v){return v.x*v.x+v.y*v.y+v.z*v.z;};
        constexpr float radius=2.75f;
        if(id!=2)for(int dim=0;dim<3;dim++)for(float a:{-radius,radius}){
            double v[3]={origin[0],origin[1],origin[2]};
            v[dim]+=a;
            double previous=0;
            Vec prior{};
            for(int k=0;k<curveCount;k++){
                Stratum l{};
                previous=l.setup(id,k,v[0],v[1],v[2],previous,prior,id==0?&crust:nullptr);
                const auto g=l.gradient;
                prior={g.x/l.amp,g.y/l.amp,g.z/l.amp};
                if(id==2||((id==3||id==4)&&k<2))continue;
                const auto& q=profile[k];
                Vec b=dim==0?q.dx:dim==1?q.dy:q.dz,c=layers[k].gradient;
                Vec e={g.x-c.x-a*b.x,g.y-c.y-a*b.y,g.z-c.z-a*b.z};
                residual[k]=std::max(residual[k],sq(e));
            }
        }
        for(int k=id==2?0:2;k<curveCount;k++){
            const auto& l=layers[k];
            auto& q=profile[k];
            float norm=sq(q.dx)+sq(q.dy)+sq(q.dz);
            float slope=sq(l.gradient)+.000064f;
            float radius=l.wavelengthMeters*(id==2?.000335f:.00056f);
            float curvature=norm*(radius*radius);
            float limit=id==2?0.017f:0.023f;
            float moving=curvature/(limit*limit);
            if(id==4||id==3)moving+=540.832883f*curvature/slope;
            float gate=1.f/std::sqrt(1.f+residual[k]*62500.0000f);
            float adapt=1.f/std::sqrt(1.f+moving);
            const auto endpoints=curveSupport(id,l.scale,gate,adapt);
            q.inner=endpoints.inner;
            q.outer=endpoints.outer;
        }
        known.body=id;known.x=x;known.y=y;known.z=z;
        std::copy_n(profile,curveCount,known.profiles);
    }
    SeaPhase sea;
    terrace::Grade grade;
    paleo::Front evolution;
    cinder::Land land;
    glacia::Land ice;
    float capHeight=0;
    double glacierLag=0.;
    // Width of the proven deep-water interval for the two or three
    // provisional orbital probes. The final optical and geometric
    // contact still samples every geological and hydraulic field.
    struct Sounding {
        #include "deep-floor.hpp"
    };
    float offshore2=0.f;
    float offshoreFocus2=0.f;
    Vec offshoreAim{};
    // Nearby probes retain a proof that the entire volume lies
    // below the local sea and no mapped river crosses it.
    struct LocalSea {float radius2=0.f,range=0.f;} localSea;
    void certifySea();
    void offshoreFocus(const Camera& c){
        // A narrow ray can remain deep in the sea while looking
        // hundreds of kilometres away from the point under the eye.
        // Project its axis onto the same spherical pressure datum.
        if(altitude<=240000.f||clearance*projection>160.f||!plates::pelagos().bed||
           crust.evolved!=1.||headroom>0.f||eroded.origin!=0.f||eroded.legacy.offset!=0.f)return;
        double rho=eye,surface=r+7790.;
        auto dir=c.forward;
        auto& root=crust.xyz;
        double dp=(dir.x*root[0]+dir.y*root[1]+dir.z*root[2])/r;
        double b=-rho*dp;
        double det=b*b-(rho-surface)*(rho+surface);
        if(b<=0||det<=0)return;
        double x=(rho-surface)*(rho+surface)/(b+std::sqrt(det));
        if(x*projection>180.)return;
        auto offset=[&](int i,double d){return float(root[i]*(rho/surface-1.)+x*d*(r/surface));};
        Vec aim{offset(0,dir.x),offset(1,dir.y),offset(2,dir.z)};
        auto sq=[](double t){return t*t;};
        double lateral=sq(aim.x)+sq(aim.y)+sq(aim.z);
        if(lateral<sq(310000.)||lateral>sq(7200000.))return;
        for(double size:{98304.,65536.,32768.,16384.}){
            double ceiling;
            if(!Sounding::DeepFloor::absent(*this,&ceiling,size,true,&aim)||ceiling>=7700.)continue;
            // Keep a kilometre of geometric slack inside the chart
            // rectangle, and 30 m below the lowest bank entrance.
            offshoreAim=aim;offshoreFocus2=float(sq(size-1024.));
            break;
        }
    }

    // A site evaluation requests the exact rooting variables, including
    // river stage and bank displacement. It never feeds a camera or ray.
    // A ground plant or a stone still needs all layer gradients, even
    // when it only consumes the height and slope at the origin.
    void atSite(int which,double x,double y,double z){
        init<false,void,true>(which,x,y,z);
    }
    // Pits with melt: the one at this point, and for a picture all round it.
    double open(double x,double y,double z,double before){
        melt.count=0;melt.own=before;
        // A narrow lens can still fill the frame with a single caldera
        // from orbit. Keep its relief and melt in the same world field
        // as the ground underfoot. The ray footprint filters its surface.
        if(lakes::digging())return before;
        for(int band:lakes::BANDS){
            const auto& b=basis[band];const double w=wavelength[band],bend=.075*layers[band-1].origin;
            const int i=int(std::floor((x*b[0]+y*b[1]+z*b[2])/w+.391*bend)),j=int(std::floor((x*b[3]+y*b[4]+z*b[5])/w-.277*bend)),k=int(std::floor((x*b[6]+y*b[7]+z*b[8])/w+.197*bend)),n=projection>0.f?(band==2?4:6):0;
            for(int c=-n;c<=n;c++)for(int d=-n;d<=n;d++)for(int e=-n;e<=n;e++)melt.add(lakes::pit(band,i+c,j+d,k+e),x,y,z);
        }
        melt.close();return melt.init(x,y,z,before);
    }
    // A place that is no number would become the address of a table and end the program. It gets the ground of the pole instead, and the first of them is reported.
    [[gnu::cold,gnu::noinline]] static void nowhere(int which,double x,double y,double z){
        static std::atomic<bool> told{false};if(!told.exchange(true))std::fprintf(stderr,"GROUND: asked for on world %d at %g %g %g, which is no place\n",which,x,y,z);
    }
    template<bool rooting=false,class Source=void,bool pointOnly=rooting> void init(int which,double x,double y,double z,
                                           const nursery::Roots* samples=nullptr,int lane=0)
#if defined(PART_FRAME)||defined(PART_LOFT)
    {
        id=rooting?0:which;
        offshore2=0.f;offshoreFocus2=0.f;islandShare=0.f;localSea={};
        quadratics=false;
        const double radius=planets[id][0]*1.e6;
        double len=std::sqrt(x*x+y*y+z*z);
        if(__builtin_expect(!(len>0.&&len<1.e12),0)){nowhere(which,x,y,z);x=z=0.;y=len=1.;}
        const double scale=radius/len;
        const double h=len*1.e6-radius;
        r=float(radius);eye=float(len*1.e6);altitude=float(h);
        up={float(x/len),float(y/len),float(z/len)};
        double ground=planets[id][1],previous=0,plate=0,ridge=0,summit=0,apron=0;
        double uplift=id==0?crust.init(x*scale,y*scale,z*scale,0.):0.;
        // A body without a terrestrial crust still has a precise
        // geodetic origin. Keep the same metre basis for shadow rays.
        if(id>=2){crust.xyz[0]=x*scale;crust.xyz[1]=y*scale;crust.xyz[2]=z*scale;}
        double weathering=0.;
        if(id==0&&relief::on())reliefOrigin.init(x*scale,y*scale,z*scale);
        double rubble=0.,foldDepth=0.,olderUnit=0.,youngUnit=0.;
        Vec prior{};
        if(rooting&&samples&&crust.evolved==1.&&crust.dm.x==0.f&&crust.dm.y==0.f&&crust.dm.z==0.f){
            samples->restore(lane,layers);
            ground=samples->bed[lane];
            plate=samples->plate[lane];
            ridge=samples->ridge[lane];
            summit=samples->summit[lane];
            apron=samples->apron[lane];
            weathering=samples->weathering[lane];
        }else for(int k=0;k<octaves;k++){
            previous=layers[k].setup<rooting>(id,k,x*scale,y*scale,z*scale,previous,prior,id==0?&crust:nullptr);
            ground+=previous*amplitude(id,k);
            if((id==2||id==3)&&k>=4&&k<=7){
                if(k<7)foldDepth+=previous*cuesta::coefficient(id,k);
                else youngUnit=previous;
                if(k==4)olderUnit=previous;
                if(k==5)olderUnit+=previous*(id==2?.61:-1.4);
            }
            if(id>=2&&k>=11)rubble+=previous*amplitude(id,k);
            if(id==0&&k<4)plate+=previous*basinWeight[k];
            if(id==0&&k>=3&&k<=6)ridge+=previous*height[k];
            if(id==0&&k==5)summit=ridge;
            if(id==0&&k>=7&&k<=8&&plates::pelagos().bed)apron+=previous*height[k];
            if(id==0&&k==9)weathering=previous*height[k];
            if(rooting&&k>=9)continue;
            const auto& g=layers[k].gradient;
            prior={g.x/layers[k].amp,g.y/layers[k].amp,g.z/layers[k].amp};
        }
        if(id==0){
            double region=(plate-basinEdge)/basinRange;
            shelf=float(region);
            double b=std::clamp(region,0.,1.);
            ground+=basinDepth*(b*b*(3-2*b)-1.);
            ground+=rise.init(x*scale,y*scale,z*scale,plate);
            crust.ridge=float(ridge+apron);
            ground+=uplift+(crust.amplitude-1.)*(ridge+apron);
            ground+=eroded.init<rooting>(x*scale,y*scale,z*scale,ground,summit,ridge,crust.evolved);wornGround=float(ground-8047.);
        }
        double sea=surfaceFloor(id);
        solvedRise=0.f;fineOwn=fineOwn8=fineOwn9=0.f;if(id==0){fineOwn8=float(layers[8].origin*height[8]);fineMean9=0.f;for(int k=9;k<octaves;k++){fineOwn9+=float(layers[k].origin*height[k]);fineMean9+=float(double(spectra[0][k].mean)*height[k]);}fineOwn=float(fineOwn8*crust.amplitude)+fineOwn9;}
        const double range=ranges::enabled()?solved.init(id,x*scale,y*scale,z*scale,!rooting):0.;
        if(id==0){valley.init(x*scale,y*scale,z*scale);landSheet.init(x*scale,y*scale,z*scale);landsheet::settle(landSheet,up);}
        capHeight=0;
        if((id==2||id==3)&&paleo::archive(id)){
            double bench=cuesta::anchor(id,x*scale,y*scale,z*scale,foldDepth,olderUnit,youngUnit);
            ground+=bench;
            capHeight=float(bench);
        }
        if(id>=2)ground=evolution.init(id,x*scale,y*scale,z*scale,ground);
        if(id==2||id==3)ground+=carved.init(id,x*scale,y*scale,z*scale,layers,projection>0.f?h-ground:0.);
        if(ranges::enabled()&&id>=2){ground+=range;solvedRise=float(range);}
        if(craters::on()&&id==2){
            const double here[3]={x*scale,y*scale,z*scale};
            const auto hit=craters::field(here,V(0.f),V(up),F(0.f));
            alignas(64) float own[sizeof(F)/4];__builtin_memcpy(own,&hit.height.v,sizeof(F));
            pits=own[0];ground+=pits;solvedRise+=pits;
        }
        double stands=1.;Vec valleySlope{};float valleyKeep=1.f,valleyDelta=0.f,valleyOver=0.f;walls::Lean lean;      // lean: what makes the walls of rock-walls.hpp, as in planetSurface
        if(id==0&&jointbed::enabled){
            Vec t=valley.tilt;for(int k=2;k<=6;k++){const float a=k>2?float(crust.amplitude):1.f;const auto& q=layers[k].gradient;t.x+=q.x*a;t.y+=q.y*a;t.z+=q.z*a;}
            const double d=double(t.x)*up.x+double(t.y)*up.y+double(t.z)*up.z,s=std::sqrt(std::max(0.,double(t.x)*t.x+double(t.y)*t.y+double(t.z)*t.z-d*d));
            const double wall=ranges::enabled()?ranges::inside(0,x*scale,y*scale,z*scale,ranges::ICED):0.;
            gullies.init(x*scale,y*scale,z*scale);const double natural=jointbed::bare(s)*(1.-double(gullies.free(V(0.f),walls::NEAR_HOUSES,walls::FADE).v[0]));      // elsewhere rock-walls.hpp breaks the rock
            stands=std::max(natural,wall);
        }
        double fracture=jointbed::enabled&&id!=1?
            jointbed::anchors<pointOnly>(joints,id,x*scale,y*scale,z*scale,id==0?layers[13].origin:0.,stands):0.;
        if(id==0&&jointbed::landForms&&jointbed::enabled){
            const auto part=jointbed::province(0,x*scale,y*scale,z*scale);
            double old=-.75*height[11]*(layers[11].origin-.817*layers[11].originTint)
                       -height[12]*(layers[12].origin-layers[12].originTint);
            fracture-=part.seal*old;
            if(part.seal>0.)fracture+=part.seal*jointbed::bankAt(x*scale,y*scale,z*scale,layers[9].origin,height[10]*layers[10].origin);
            for(int k=11;k<octaves;++k)if(k!=13)
                fracture-=part.seal*height[k]*(layers[k].origin-double(spectra[0][k].mean));
        }
        double older=ground+fracture;
        if(id==2)older=land.init(x*scale,y*scale,z*scale,older);
        if(id==3)older=open(x*scale,y*scale,z*scale,older);
        if(id==4)older=ice.init(x*scale,y*scale,z*scale,older);
        double built=id>=2?grade.init(id,x/len,y/len,z/len,older,rubble):ground;
        // Build the dry sill first. Reapplying it to the solved
        // river would lift the free surface at each crossing.
        auto pool=id==0 ? basin::get(x,y,z,crust.evolved) : basin::Pool{};
        if(id==0&&basin::lakeShore)built-=basin::settle(pool,built-7790.-pool.stage,(ridge-summit)/height[6]);
        if(id==0&&fan::incision::drainage)built-=fan::incision::scour(built,pool);
        // New valleys are cut into the drained land; every rule below follows them. The solved range stands on that.
        if(id==0){built+=valley.rise;ground+=valley.rise;}
        if(ranges::enabled()&&id==0){built+=range;ground+=range;solvedRise=float(range);}
        // Expose the resistant bed on the incised parent. Keep the
        // pressure of the older drainage survey independent of this
        // younger relief and let the present basin seat on the result.
        double ledges=0.;      // of that bed: waves bury them, see shoreline.hpp
        if(id==0&&plates::pelagos().bed)
            built+=ledges=hardbed::height(ridge-summit,apron,weathering,crust.evolved);
        if(erosion::on()&&id==0){
            V guide(valley.tilt);for(int k=2;k<=6;k++)guide=guide+V(layers[k].gradient)*(k>2?float(crust.amplitude):1.f);
            V tilt(0.f),plain(0.f);V hills=guide+V(layers[7].gradient)*float(crust.amplitude),worn(0.f);{Missing none_;const V mid=V(layers[3].gradient)+V(layers[4].gradient)+V(layers[5].gradient);const F asks=walls::steeper(walls::tangent(hills,V(up)));(void)eroded.change<true>(F(wornGround),V(0.f),F(walls::EVEN),F(0.f),F(0.f),mid,mid+V(layers[6].gradient),hills-V(valley.tilt),worn,none_,F(float(crust.modern)));hills=hills+worn*asks;}F cut=erosion::cut(gullies,V(0.f),guide,V(up),F(0.f),erosion::View{},F(float(built-range-7790.-pool.head)),F(float(ranges::inside(0,x*scale,y*scale,z*scale))),V(0.f),tilt,&plain);lean.land(hills,plain,V(up));
            alignas(64) float own[sizeof(F)/4];__builtin_memcpy(own,&cut.v,sizeof(F));
            erosionDry=built-range-7790.-pool.head;gullies.own=own[0];built+=own[0];ground+=own[0];solvedRise+=own[0];
        }
        if(id==0&&plates::pelagos().bed){
            steps.init<pointOnly>(x*scale,y*scale,z*scale);V none(0.f),guide(valley.tilt);rocksteps::Cliff cliff;for(int k=2;k<=6;k++)guide=guide+V(layers[k].gradient)*(k>2?float(crust.amplitude):1.f);
            F dry_,sea_;const bool may=rocksteps::possible(V(up),dry_,sea_);const F up_=!may?F(0.f):rocksteps::rise(steps,V(0.f),guide,V(up),dry_,sea_,F(0.f),F(float(built-range-7790.)),F(float(pool.head)),F(float(ranges::inside(0,x*scale,y*scale,z*scale))),V(0.f),F(fineOwn),V(0.f),none,nullptr,&cliff);lean.steps(cliff);
            alignas(64) float own[sizeof(F)/4];__builtin_memcpy(own,&up_.v,sizeof(F));steps.own=own[0];built+=own[0];ground+=own[0];solvedRise+=own[0];
            if(rooting||own[0]!=0.f){      // the slope at this place with the steps: asked with no land slope and with one, the rule is linear in it
                V bare(0.f),leaning(0.f);F loose(0.f);const auto ask=[&](V land_,V& out){(void)rocksteps::rise(steps,V(0.f),guide,V(up),dry_,sea_,F(0.f),F(float(built-own[0]-range-7790.)),F(float(pool.head)),F(float(ranges::inside(0,x*scale,y*scale,z*scale))),land_,F(fineOwn),V(0.f),out,&loose);};
                if(may){ask(V(0.f),bare);ask(V(1.f,0.f,0.f),leaning);const auto one=[](F v){alignas(64) float t[sizeof(F)/4];__builtin_memcpy(t,&v.v,sizeof(F));return t[0];};steps.extra={one(bare.x),one(bare.y),one(bare.z)};steps.steep=one(leaning.x-bare.x);steps.rubble=one(loose);}
            }
        }
        if(pool.rim>0.)built=7790.+pool.floor(built-7790.,(ridge-summit)/height[6],summit);
        // The beach comes first and the river cuts through it, as for a ray.
        const auto first=[](F v){alignas(64) float q[sizeof(F)/4];__builtin_memcpy(q,&v.v,sizeof(F));return q[0];};
        strand=shoreline::FAR;sanded=coast=0.f;reliefTilt={};double rolled=0.;      // how far waves have rolled the sand flat
        if(id==0&&pool.head<=0.){shoreline::Made made;
            const float rough=float(crust.amplitude);const auto over=[&](int k){return height[k]*(layers[k].origin-double(spectra[0][k].mean));};
            V wide(valley.tilt),land(0.f);for(int k=2;k<=5;k++)wide=wide+V(layers[k].gradient)*(k>2?rough:1.f);for(int k=6;k<=8;k++)land=land+V(layers[k].gradient)*rough;
            if(range!=0.&&std::abs(built-7790.)<40.){F height_(0.f);V tilt_(0.f);solved.add<true>(V(0.f),F(0.f),height_,tilt_,nullptr);wide=wide+tilt_;}
            const V fine=V(layers[10].gradient)+V(layers[11].gradient)+V(layers[12].gradient);V tilt=wide+V(layers[0].gradient)+V(layers[1].gradient)+land+V(layers[9].gradient)+fine;
            const float gone=first(shoreline::worn<true>(reliefOrigin,V(0.f),V(up),F(float(built-7790.)),F(rough*float(over(6)+over(7)+over(8))+float(ledges)),F(float(over(9))),F(float(over(10)+over(11)+over(12))),F(rough),F(1.f),shoreline::hardness(F(float(over(6))),F(float(over(5)))),V(layers[6].gradient)*shoreline::NEAR+V(layers[5].gradient)*shoreline::WIDE,wide,land,V(layers[9].gradient),fine,tilt,made));steps.rubble=std::max(steps.rubble,decltype(steps.rubble)(first(made.stones)));strand=first(made.inland);sanded=first(made.sand);coast=first(made.share);
            if(gone!=0.f){built-=gone;reliefTilt={first(tilt.x),first(tilt.y),first(tilt.z)};}
            rolled=first(made.rolled);
        }
        double surface=std::clamp(built,sea,surfaceCeiling),inlet=surfaceCeiling;
        float valleyShare=0.f;      // of a river in this ground, see river-law.hpp
        riverDepth=0.f;riverEdge=1.e6f;riverRise=0.f;riverCarved=0.f;riverBedScale=1.f;
        trunkImmersion=0.f;
        bedOffset=float(built-surface);
        const bool nearby=h<28800.||(h-surfaceCeiling)*catchmentScale()<10760.;
        // The lake plane and empty radius belong to this site.
        // A previous camera's dry clearance cannot reject a new
        // channel, and a previous pool cannot submerge a dry site.
        lakeStage=float(pool.head);
        chart.empty=0.f;
        const bool mapped=id==0&&(nearby||(hydro::trunks::atlas.data));
        const bool flowing=mapped&&(built>7730.||hydro::trunks::atlas.data);
        if(!flowing){
            riverWet=riverCover=plunge=riverJet=0.f;
            riverMargin=1.e6f;
            riverSlope=riverCourse={};
        }
        if(!mapped)chart.active=false;
        else{
            chart.init(x*scale,y*scale,z*scale);
            chart.active=nearby;
            if(flowing){
                const float bed=float(built-7790.+pool.worn);
                float a=chart.taper()*hydro::ramp((bed+60.f)*(1.f/45));
                const float banks=fringeScale[0]*layers[9].origin+fringeScale[1]*layers[10].origin+
                                  fringeScale[2]*layers[11].origin+fringeScale[3]*layers[12].origin;
                // An area-based vapour source can ask for the resolved
                // regional profile only. Every camera, root and physical
                // contact keeps the full local hydraulic solution.
                auto flow=[&]{
                    if constexpr(std::is_void_v<Source>)
                        return hydro::trunks::atlas.data&&h>23600.?
                            hydro::regional::elevated(chart,bed,a,banks,h,steps.own):
                            hydro::scalarPoint<true>(chart,chart.x,chart.y,bed,a,banks,{},-1.f,steps.own);
                    else return Source::point(chart,bed);
                }();
                // Match the ray. The wall is carved by the whole
                // hydraulic section, before settle narrows its cover
                // to the strip of wet stones and channel material.
                const float deep=walls::sunk(F(float(flow.delta)),walls::allowed(
                    walls::free(gullies,V(0.f),F(float(ranges::enabled()?ranges::inside(0,x*scale,y*scale,z*scale,ranges::ICED):0.))),
                    F(flow.cover),F(flow.margin),F(9.f))).v[0];
                valleySlope={flow.dx*deep,flow.dy*deep,flow.dz*deep};
                valleyKeep=1.f-(flow.cover-flow.bedD)*deep;
                valleyDelta=float(flow.delta);
                valleyOver=float(flow.delta-flow.datum);
                valleyShare=flow.cover;
                if(id==0&&flow.cover>0.f&&pool.head<=0.){
                    V guide(valley.tilt),edge;for(int k=2;k<=6;k++)guide=guide+V(layers[k].gradient)*(k>2?float(crust.amplitude):1.f);
                    const F lift=dot(guide,V(up)),lean=sqrtF(hi(0.f,dot(guide,guide)-lift*lift));
                    valleyShare=hydro::law::settle<true>(flow,bed,flow.soil*first(reliefOrigin.free(V(0.f),edge)*smooth(.42f,.24f,lean)));
                }
                // Resolve crossings of the pool plane within one packed
                // height step. A fill must keep the actual submerged bed.
                // A cut touching from above must keep its exposed banks.
                const double room=7790.+pool.head-built;
                double change=flow.delta;
                if(pool.flat>0.)change=basin::lowered<double>(pool.flat,double(bed)-pool.stage,change);
                // The exposed side of a crossing follows the actual rock.
                // Measure the fill against the same bed that generated
                // the pressure increment before applying the tie.
                const double reference=pool.head-(pool.worn>0.?built-7790.:double(bed));
                if(pool.head>0.&&((room>0.&&change>room&&change<reference+1./1024.)||
                                 (room<=0.&&change<room&&change>room-1./1024.)))change=room;
                const double profile=built+change;
                surface=std::clamp(profile,sea,surfaceCeiling);
                // The hydraulic stage constrains the contact. Retain the
                // submerged substrate under the terminal mixing reach
                // instead of filling the receiving basin to that height.
                double bottom=profile;
                if(pool.head>0.&&change>0.){
                    double free=change-room;
                    // An emerging bank retains a submerged column only
                    // over the fraction occupied by the flowing channel.
                    double open=1.-(1.-flow.wet)*basin::ramp(free*2048.);
                    double submerged=change*basin::ramp(room/.84)*basin::ramp((.15-free)/.132)*open;
                    // The dry fraction supports a bank through the waterline.
                    // Keep the contact quantum and progressively recover the
                    // unfilled floor with increasing depth under the lake.
                    if(submerged>1./1024.){
                        double q=std::clamp(-free/std::max(1./1024.,room),0.,1.);
                        // Remove the hydrostatic head before assigning
                        // support to the solid part of a flooded bank.
                        double hydrostatic=flow.cover*room;
                        double shoulder=basin::ramp((change-hydrostatic)/std::max(1./1024.,hydrostatic));
                        double retain=shoulder*(1.-flow.wet)*(1.-q*q);
                        submerged=std::min(submerged,change-(change-1./1024.)*retain);
                    }
                    bottom-=submerged;
                }
                riverDepth=flow.column;riverEdge=flow.margin;
                trunkImmersion=flow.immersed;
                if(flow.cover>0.f)riverRise=flow.delta-flow.datum;
                // A tributary cut from above can close on the exact
                // lake datum. Preserve its submerged floor as well as
                // the deeper underlying pool. Never raise either bed.
                if(pool.head>0.&&flow.column>0.f){
                    double free=change-room;
                    double area=basin::ramp((double(flow.wet)-.9)*10.);
                    double depth=area*flow.column;
                    // Keep the entire section below the waterline.
                    // Taper its contribution only above the dry lip,
                    // over a bank length that grows with the incision.
                    double gate=basin::ramp(1.-(free-depth-.018)/(.132+1.5*depth));
                    inlet=profile-depth*gate;
                }
                riverWet=flow.wet;riverCover=flow.cover;riverCarved=std::min(0.f,flow.delta);
                riverMargin=flow.margin;plunge=flow.plunge;riverJet=flow.jet;
                bedOffset=float(bottom-surface);
                riverSlope={flow.dx,flow.dy,flow.dz};
                riverBedScale=1.f-(flow.cover-flow.bedD);
                if(flow.ride>0.f&&steps.own!=0.f){Vec s0=stepsSlope();const float m=flow.ride*(flow.cover-flow.bedD);riverSlope.x+=s0.x*m;riverSlope.y+=s0.y*m;riverSlope.z+=s0.z*m;}
                if(!rooting&&flow.db!=0.f)for(int k=9;k<=12;k++){
                    float m=flow.db*fringeScale[k-9]/layers[k].amp;
                    const auto& g=layers[k].gradient;
                    riverSlope.x+=g.x*m;riverSlope.y+=g.y*m;riverSlope.z+=g.z*m;
                }
                // Project the lake transition onto the gravity wave
                // speed at the exposed head. The final two metres mix
                // over the same depth as the receiving channel relief.
                float moving=1.f;
                if(pool.head>0.){
                    double head=std::max(0.,surface-7790.-pool.head-1./256.);
                    double speed2=double(flow.fx)*flow.fx+double(flow.fy)*flow.fy+double(flow.fz)*flow.fz;
                    double ratio=head/(head+2.)*std::sqrt(9.81*head/(speed2+1.e-13));
                    double band=std::max(0.,1.25-ratio);
                    moving=float(ratio<.75?ratio:1.-band*band);
                    if(room<0.&&flow.column>0.f){
                        double depth=flow.column;
                        double carry=basin::ramp(-room/(.84+.85*depth))*basin::ramp(depth/.36)*
                            basin::ramp((flow.wet-.15)/.75)*basin::ramp((2.25-(change-room))/1.5);
                        double wave=std::sqrt(9.81*(head+depth)/(speed2+1.e-13));
                        double band=std::max(0.,1.25-wave);
                        double supplied=wave<.75?wave:1.-band*band;
                        moving+=float(carry*(supplied-moving));
                    }
                }
                riverCourse={flow.fx*moving,flow.fy*moving,flow.fz*moving};
            }
        }
        // A thin mobile mantle can relax the texture of the parent rock.
        // Keep the hydraulic origin registered on the older rock.
        // A thin layer above that rock must not move any wet contact.
        float islandBed=1.f;
        if(id==0&&isles::on()){const double foot[3]={x*scale,y*scale,z*scale};F head=F(float(built-7790.)),sand=0;
            isles::Reach point;
            const F got=isles::raise<false>(foot,V(0.f),F(0.f),head,nullptr,sand,nullptr,nullptr,nullptr,&point);
            if(any(got>0.f)){
                islandShare=got.v[0];islandBed=isles::retainedClasts(sand).v[0];
                const float keep=1.f-islandShare;
                riverWet=riverWet*keep+point.wet.v[0];
                riverCover=riverCover*keep+point.cover.v[0];
                riverCarved=riverCarved*keep+std::min(0.f,point.cut.v[0]);
                riverRise=riverRise*keep+point.cut.v[0];
                riverDepth=riverDepth*keep+point.depth.v[0];
                if(islandShare>.5f){
                    riverMargin=riverEdge=point.cover.v[0]>0?point.margin.v[0]:1.e6f;
                    riverCourse={point.velocity.x.v[0],point.velocity.y.v[0],point.velocity.z.v[0]};
                    riverSlope={};riverBedScale=1.f-point.cover.v[0];plunge=riverJet=0.f;
                }
                float one[sizeof(F)/4];std::memcpy(one,&head.v,sizeof one);built=7790.+double(one[0]);
                surface=std::clamp(built,sea,surfaceCeiling);bedOffset=float(built-surface);
            }
        }
        if(id==0&&relief::on()&&plates::pelagos().bed&&!islandShare){
            const double free=basin::ramp(1.-2.*valleyShare);
            if(free>0.){
                V guide(valley.tilt),none(0.f),whole(valley.tilt),beds(0.f);for(int k=2;k<=7;k++)guide=guide+V(layers[k].gradient)*(k>2?float(crust.amplitude):1.f);
                for(int k=0;k<=9;k++)whole=whole+V(layers[k].gradient)*(k>=3&&k<=8?float(crust.amplitude):1.f);for(int k=6;k<=8;k++)beds=beds+V(layers[k].gradient)*(k==6?.13f:.53f);
                const F own=relief::shape(reliefOrigin,V(0.f),V(up),guide,F(0.f),F(float(surface-7790.)),F(float(pool.head)),F(float(.13*(ridge-summit)+.53*apron+.42*spectra[0][9].mean*height[9])),beds,F(float(weathering-double(spectra[0][9].mean)*height[9])),V(layers[9].gradient),relief::terrace(F(layers[8].originTint),V(layers[8].gradient)*float(crust.amplitude),F(float(height[8]*crust.amplitude)*.221f),F(0.f)),whole,F(float(crust.evolved)),F(float(1.+eroded.fraction*eroded.sheet.mantle.inherited)),gullies.free(V(0.f)),none);
                const float part=float(free);reliefTilt={reliefTilt.x+part*first(none.x),reliefTilt.y+part*first(none.y),reliefTilt.z+part*first(none.z)};      // stones and tufts sit on this slope
                alignas(64) float one[sizeof(F)/4];__builtin_memcpy(one,&own.v,sizeof(F));
                const double add=free*double(one[0]);surface=std::clamp(surface+add,sea,surfaceCeiling);built+=add;
            }
        }
        const double beforeClasts=surface;
        double beforeFracture=surface,beforeWall=surface;
        // The channel survey and the rock controlling pressure keep their
        // original phases. There is no mantle on a submerged contact.
        if(id==0){
            double rests=1.;      // loose stones lie where the ground is not a wall, as in planetSurface
            const bool walls_=!islandShare&&plates::pelagos().bed;F wallFree(0.f);
            if(walls_){
                if(ranges::enabled())lean.range(ranges::lie(0,x*scale,y*scale,z*scale));
                lean.river(F(valleyKeep),V(valleySlope),F(valleyDelta),F(valleyOver));
                wallFree=walls::free(gullies,V(0.f),F(float(ranges::enabled()?ranges::inside(0,x*scale,y*scale,z*scale,ranges::ICED):0.)));
                rests=double(walls::rests(lean,V(up),wallFree).v[0]);
            }
            double dry=rests*(1.-rolled)*basin::ramp(1.-2.*valleyShare)*basin::ramp(surface-7790.-pool.head-.25);
            double loose=-.75*height[11]*(layers[11].origin-.817*layers[11].originTint)
                          -height[12]*(layers[12].origin-layers[12].originTint);
            // The archive controls drainage and the old parent. Young
            // fragments settle on exposed land after both hydraulic solves.
            double load=0.;
            if(fan::incision::drainage&&eroded.fraction>0.){
                double recent=0.;
                for(int k=10;k<=12;k++)recent+=height[k]*(layers[k].origin-double(spectra[0][k].mean));
                double support=basin::ramp((surface-7790.-pool.head-.25)/3.2);
                load=rests*(1.-rolled)*basin::ramp(1.-2.*valleyShare)*support*recent*
                     (eroded.fraction*eroded.sheet.mantle.settlement);
            }
            // Only the relief of the loose bed and its fractures is
            // lost in the sand. The inherited load remains unchanged.
            if(islandShare)dry*=islandBed;
            beforeFracture=std::min(surfaceCeiling,surface+dry*loose-load);
            surface=beforeWall=std::min(surfaceCeiling,surface+dry*(loose+fracture)-load);
            if(walls_){
                const F over(float(surface-7790.));
                const auto wall=walls::natural<false>(gullies.xyz,V(0.f),V(up),over,lean,V(0.f),F(fineOwn9-fineMean9),V(0.f),F(0.f),
                    walls::allowed(wallFree,F(riverCover),F(riverMargin),over-F(float(pool.head))));
                alignas(64) float one[sizeof(F)/4];__builtin_memcpy(one,&wall.height.v,sizeof(F));surface=std::min(surfaceCeiling,surface+double(one[0]));
            }
        }
        if(id==0&&plates::pelagos().channels){
            if(pool.coverage>0){
                // Compare absolute levels. Removing the datum from an
                // exact tie at one third of a metre can change its sign.
                double bottom=surface+bedOffset,stage=7790.+pool.head;
                surface=std::min(surfaceCeiling,std::max(surface,stage));
                beforeFracture=std::min(surfaceCeiling,std::max(beforeFracture,stage));
                bedOffset=float(bottom-surface);
                if(pool.head>0&&bottom<stage&&surface<=stage){
                    riverWet=riverCover=1;riverMargin=float(bottom-stage);
                    riverSlope=riverCourse={};plunge=riverJet=0;riverBedScale=1.f;
                }
            }
        }
        // A submerged inlet does not turn a moving contact into a
        // still lake. Preserve its true bed even when the exposed
        // head and the lake stage differ by less than a packed unit.
        if(inlet<surface)bedOffset=std::min(bedOffset,float(inlet-surface));
        if constexpr(!rooting)if(id==0){
            double outer=(radius+surface)/len;
            startGrain(x*outer,y*outer,z*outer);
        }
        const double beforeDesert=surface;
        desertRise=0.f;desert.q=nullptr;
        if(dunes::enabled(id)&&(id>=3||(id==0&&jointbed::enabled))){
            desert.init(id,x*scale,y*scale,z*scale);
            if constexpr(!rooting)desert.look();
            // Sand of the old dune map does not lie on land that rivers have worked out anew: its hills and valleys are not where the map thinks.
            const double worked=id==0&&ranges::enabled()?std::max(double(riverCover),ranges::inside(0,x*scale,y*scale,z*scale,ranges::REFINED)):riverCover;
            if(id==0){
                const float rough=float(crust.amplitude);Vec lay=valley.tilt;for(int k=2;k<=7;k++){const float a=k>2?rough:1.f;const auto& q=layers[k].gradient;lay.x+=q.x*a;lay.y+=q.y*a;lay.z+=q.z*a;}
                double higher=ledges;for(int k=6;k<=8;k++)higher+=rough*height[k]*(layers[k].origin-double(spectra[0][k].mean));
                const double fall=double(lay.x)*up.x+double(lay.y)*up.y+double(lay.z)*up.z,slope=std::sqrt(std::max(0.,double(lay.x)*lay.x+double(lay.y)*lay.y+double(lay.z)*lay.z-fall*fall));
                desertRise=float(desert.stand(surface-7790.,lakeStage,riverMargin,worked,float(slope),float(higher)));
            }else desertRise=float(desert.stand(surface-7790.));
            // Average over a crest and its complementary hollow. Both
            // receive the same column budget in aggregate. The rigid crest
            // can emerge from a thin drift. A deep drift shares one surface.
            if(id==0&&desertRise>0.f){
                // The same three filtered bands supply the local relief in the
                // camera integrator. Only inherited topography moves, never water.
                double relief=0.;
                for(int k=10;k<=12;k++)relief+=height[k]*(layers[k].origin-double(spectra[0][k].mean));
                const double inherited=fan::incision::drainage?eroded.fraction*eroded.sheet.mantle.inherited:0.;
                // Match the rock under a ray. Loose clasts and their
                // fractures can be buried. Resolved walls support sand.
                const float stone=float((beforeWall-beforeClasts)+relief*(1.-rolled+inherited));
                const float room=dunes::room(float(beforeDesert-7790.),lakeStage,riverMargin,float(worked));
                const float spare=std::min(desertRise,std::max(0.f,room-desertRise));
                const float mobile=dunes::curve(1.f-2.f*float(worked));
                desertRise-=mobile*std::clamp(stone,-spare,spare);
                if(desert.openSquare<=0.f)
            desertRise=dunes::setback::constrain<false>(id,desert.eye,desertRise).depth;
        desert.rise=desertRise;
                desert.over=dunes::curve(desertRise/1.5f);
                desert.close=desertRise>.02f;
            }
            surface=std::min(surfaceCeiling,surface+double(desertRise));
        }
        // Where the land is known (land-sheet.hpp) its ground takes the place of everything above. The older rules keep their own datum: sheetShift leads from it to the new one.
        const double former=surface;sheetShift=0.f;
        if(id==0&&landSheet.inside>0.){
            const double w=landSheet.inside,keep=1.-w,now=7790.+landSheet.ground();
            const double floor=(surface+bedOffset)*keep+now*w,stage=w>.5?(landSheet.water>0.f?now+landSheet.water:sea):7790.+double(lakeStage)*keep;
            surface=std::clamp(std::max(floor,stage),sea,surfaceCeiling);bedOffset=float(std::min(0.,floor-surface));sheetShift=float(former-surface);
            riverWet*=float(keep);riverCover*=float(keep);riverDepth*=float(keep);riverRise*=float(keep);plunge*=float(keep);riverJet*=float(keep);desertRise*=float(keep);
            lakeStage=landSheet.water>0.f&&w>.5?float(surface-7790.):lakeStage*float(keep);
            desert.over*=float(keep);      // desert.rise stays whole up to the edge: rays measure the older ground from it
            if(keep<=0.){desert.rise=0.f;desert.close=false;riverMargin=riverEdge=1.e6f;riverSlope=riverCourse={};trunkImmersion=0.f;}
            if(landSheet.water>0.f&&w>.5){riverWet=riverCover=1.f;riverDepth=landSheet.water;riverMargin=riverEdge=landSheet.river<0.f?std::min(landSheet.river,bedOffset):bedOffset;if(landSheet.river<0.f)lakeStage=0.f;}
        }
        scalarHeight=surface*1.e-6;
        if(id==4){const double q=(radius+surface)/len;iceSpot[0]=x*q;iceSpot[1]=y*q;iceSpot[2]=z*q;iceSpot[3]=surface;}
        level=float(surface);
        headroom=float(surface-8047.);
        deep=float(ground-former);raw=float((islandShare?built:ground)*(1.-landSheet.inside)+(7790.+landSheet.ground())*landSheet.inside-surface);      // everything that asks for the depth under the camera means the island
        low=float(sea-surface);high=float(surfaceCeiling-surface);
        lowResidual=id?0.f:float((sea-surface)-double(low));
        if(id==0&&jointbed::enabled){
            float start=float(sea-beforeFracture);
            parentBed={float(ground-beforeFracture),start,
                float((sea-beforeFracture)-double(start)),
                float(beforeFracture-8047.),float(beforeDesert-beforeFracture)};
        }
        clearance=float(h-surface);
    }
#else
    ;
#endif
    void drift(double t){
        // Move each wavelet layer with its own phase velocity. Split
        // translation in double precision before entering the ray loop.
        for(int octave=0;octave<4;++octave){
            const auto& layer=layers[11+octave];
            const auto& m=seaModes[7+octave*3];
            uint32_t salt=uint32_t(layer.salt)+0xa881f32bu;
            auto shift=[&](const Vec& v,double phase,uint32_t step){
                double velocity=m.rate/m.frequency;
                double travel=(double(v.x)*m.axis.x+double(v.y)*m.axis.y+double(v.z)*m.axis.z)*(-velocity*t)+phase;
                double cell=std::floor(travel);
                salt+=uint32_t(int64_t(cell))*step;
                return float(travel-cell);
            };
            float u=shift(layer.axisU,layer.phaseX,pitchX);
            float v=shift(layer.axisV,layer.phaseY,pitchY);
            float w=shift(layer.axisW,layer.phaseZ,pitchZ);
            sea.flow[octave]={{u,v,w},salt};
        }
    }
    double glacierTime()const{return double(now)+glacierLag;}
    IN_FRAME void camera(int i,const Camera& c)
#ifdef PART_FRAME
    {
        if(i==4)glacierLag=c.preciseTime()-double(c.time);
        dome=nullptr;emitters=nullptr;ashShadow=nullptr;wind=nullptr;now=c.time;shutter=c.motion();
        exposure=c.preciseTime();
        projection=2.52f*c.tanHalf/c.h;
        const auto at=camera_space::relative(c,i);
        init(i,at.x,at.y,at.z);
        if(i==0)sea.prepare(at.x,at.y,at.z,c.preciseTime());
        if(id>=2||id==0)calibrate(at.x,at.y,at.z);
        else quadratics=false;
        if(i==0){riverTime=c.preciseTime();drift(riverTime);
            if(shortWater()&1)sea.capillary.aim(c);
            if(altitude>182000.f&&low==0.f&&lakeStage==0.f&&raw< -60.f&&
               clearance*projection<4100.f){
                offshoreFocus(c);
                for(double size:{98304.,65536.,32768.,16384.})
                    if(Sounding::DeepFloor::absent(*this,nullptr,size,true)){
                        offshore2=float((size-3.)*(size-3.));
                        break;
                    }
            }
            // A narrow cone may still resolve the channel from high above.
            if(chart.active&&clearance*catchmentScale()<10750.f&&level+raw>7730.f)chart.prepare();
        }
        for(auto& layer:layers)layer.prepareCorners();
        if(i==0&&clearance<5800.f)certifySea();
    }
#else
    ;
#endif
};
struct Wave {F h,du,dv,dw,tint;};
// The Pelagos path omits inactive families including impact trains,
// scarps and fault basins. Fail at build time if a later terrain map
// introduces one of those bands.
static_assert([](){
    for(int kind:types[0])if(kind<0||kind>8||kind==6)return false;
    return true;
}());
// Only the primary terrain evaluator reads the original, body-defined
// octave sequence. Material and other copied strata keep the general path.
template<int body,int first,int last=first>
inline constexpr bool usesRelief=[](){
    if constexpr(body<0)return true;
    else for(int kind:types[body])if(kind>=first&&kind<=last)return true;
    return false;
}();
// Store material coefficients on the integer lattice. Never reuse a
// contact, view, lighting value, partial derivative, or shaded pixel.
namespace stone {
struct alignas(64) Cell {
    uint32_t salt,valid;
    float i,j,k;
    float a,c,e,g,bx,dx,fx,hx;
};
inline thread_local Cell cells[128];
template<bool grad,bool stationary> __attribute__((always_inline))
inline Wave material(F u,F v,F w,uint32_t salt){
    Cell& slot=cells[(salt*0x9e3779b9u)>>25];
    F x=u-slot.i,y=v-slot.j,z=w-slot.k;
    F a,c,e,g,bx,dx,fx,hx;
    if(slot.valid && slot.salt==salt &&
       all((x>0.f)&(y>0.f)&(z>0.f)&(x<1.f)&(y<1.f)&(z<1.f))){
        a=slot.a;c=slot.c;e=slot.e;g=slot.g;
        bx=slot.bx;dx=slot.dx;fx=slot.fx;hx=slot.hx;
    }else{
        F i=floorF(u),j=floorF(v),k=floorF(w);
        x=u-i;y=v-j;z=w-k;
        I t=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(k),pitchZ),ivec(int32_t(salt))));
        a=corner(t);bx=corner(addi(t,ivec(pitchX)))-a;
        c=corner(addi(t,ivec(pitchY)));dx=corner(addi(t,ivec(pitchX+pitchY)))-c;
        t=addi(t,ivec(pitchZ));
        e=corner(t);fx=corner(addi(t,ivec(pitchX)))-e;
        g=corner(addi(t,ivec(pitchY)));hx=corner(addi(t,ivec(pitchX+pitchY)))-g;
        const auto first=[](F q){return q.v[0];};
        slot.salt=salt;slot.valid=1;
        slot.i=first(i);slot.j=first(j);slot.k=first(k);
        slot.a=first(a);slot.c=first(c);slot.e=first(e);slot.g=first(g);
        slot.bx=first(bx);slot.dx=first(dx);slot.fx=first(fx);slot.hx=first(hx);
    }
    F s0=ease(x),s1=ease(y),s2=ease(z);
    F p0=a+bx*s0,q0=c+dx*s0,p1=e+fx*s0,q1=g+hx*s0;
    F h0=mix(p0,q0,s1),h1=mix(p1,q1,s1),value=mix(h0,h1,s2);
    F du=0,dv=0,dw=0;
    if constexpr(grad){
        du=6*x*(1-x)*mix(mix(bx,dx,s1),mix(fx,hx,s1),s2);
        dv=6*y*(1-y)*mix(q0-p0,q1-p1,s2);
        dw=6*z*(1-z)*(h1-h0);
    }
    if constexpr(stationary){
        F x2=powerAxis(s0),y2=powerAxis(s1),z2=powerAxis(s2);
        F gain=0.64026234f/sqrtF(x2*y2*z2);
        if constexpr(grad){
            du=gain*(du+value*(1-2*s0)*(6*x*(1-x))/x2);
            dv=gain*(dv+value*(1-2*s1)*(6*y*(1-y))/y2);
            dw=gain*(dw+value*(1-2*s2)*(6*z*(1-z))/z2);
        }
        value=value*gain;
    }
    return {value,du,dv,dw,value};
}
}
template<bool grad,bool simple=false,bool pelagos=false,bool stationary=false,int terrainBody=-1> __attribute__((always_inline)) inline Wave sample(const Stratum& s,V p,F warp,F footprint=0.f,
        const survey::Band* saved=nullptr,V* correction=nullptr){
    if(!simple&&!pelagos&&usesRelief<terrainBody,9,INT32_MAX>&&s.kind>=9)warp=warp*.075f;
    F u=dot(V(s.axisU),p)+s.phaseX+.391f*warp;
    F v=dot(V(s.axisV),p)+s.phaseY-.277f*warp;
    F w=dot(V(s.axisW),p)+s.phaseZ+.197f*warp;
    if constexpr(simple)return stone::material<grad,stationary>(u,v,w,uint32_t(s.salt));
    // A changed material seed and every packet crossing a lattice
    // boundary use the original integer corner calculation.
    bool local=!simple&&s.valid&&s.prepared==s.salt&&
        all((lo(lo(u,v),w)>0.f)&(hi(hi(u,v),w)<1.f));
    F a,b,c,d,x,y,z;
    I t{};
    if(local){
        x=u;y=v;z=w;
        a=s.table[0];b=s.table[1];c=s.table[2];d=s.table[3];
    }else{
        F i=floorF(u),j=floorF(v),k=floorF(w);
        x=u-i;y=v-j;z=w-k;
        t=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(k),pitchZ),ivec(s.salt)));
        a=corner(t);b=corner(addi(t,ivec(pitchX)));c=corner(addi(t,ivec(pitchY)));d=corner(addi(t,ivec(pitchX+pitchY)));
    }
    if(!simple&&!pelagos&&usesRelief<terrainBody,9,13>&&s.kind>=9&&s.kind<14){
        V relative(dot(V(s.axisU),p),dot(V(s.axisV),p),dot(V(s.axisW),p));
        V n=V(s.vertical)+relative*s.curvature;
        auto impact=crater<grad>(s.kind,a,b,c,d,x,y,z,n.x,n.y,n.z);
        return {impact.h,impact.du,impact.dv,impact.dw,impact.deposit};
    }
    if(!simple&&usesRelief<terrainBody,3,4>&&(s.kind==3||s.kind==4)){
        F scale=usesRelief<terrainBody,4>&&s.kind==4?3.78f+.62f*d:5.29f+1.91f*d;
        F dx=(x-.5f-.17f*a)*scale,dy=(y-.5f-.17f*b)*scale,dz=(z-.5f-.17f*c)*scale;
        const bool block=s.kind==3&&s.wavelengthMeters==float(wavelength[10]);
        if(block){
            if(local&&s.excavated)return {0,0,0,0,0};
            const auto own=boulder::value<grad,F>(local?ivec(s.salt):t,a,b,c,x,y,z);
            F h=own.h;
            if(!any(h>0.f))return {0,0,0,0,0};
            if constexpr(grad){dx=own.x;dy=own.y;dz=own.z;}
            if(clearing::plan.mask&&!local){
                auto cut=clearing::removed(s.fracturePhase,u,v,w,h)>0.f;
                h=sel(cut,F(0),h);
                if constexpr(grad){
                    dx=sel(cut,F(0),dx);dy=sel(cut,F(0),dy);dz=sel(cut,F(0),dz);
                }
            }
            if constexpr(!grad)return {h,0,0,0,0};
            return {h,dx,dy,dz,0};
        }
        // Every remaining facet subtracts a nonnegative amount
        // from the unit sphere profile. Allow for float subtraction.
        if(!any((sq(dx)+sq(dy)+sq(dz))<1.00001f))return {0,0,0,0,0};
        F p0=.63f*dx+.79f*dy-.32f*dz,p1=.71f*dz-.47f*dx+.21f*dy;
        F facet=usesRelief<terrainBody,4>&&s.kind==4?F(0):.29f*absF(p0)+.18f*absF(p1);
        F q=sat(1-dx*dx-dy*dy-dz*dz-facet);
        F h=usesRelief<terrainBody,4>&&s.kind==4?q*(3.46f-q*4.31f):q*(1.54f-.54f*q)*(.71f-.29f*d);
        if constexpr(!grad)return {h,0,0,0,0};
        F slope=mask(-2.f*scale*(usesRelief<terrainBody,4>&&s.kind==4?3.46f-8.62f*q:(1.54f-1.08f*q)*(.71f-.29f*d)),q>0);
        slope=slope*smooth(0,usesRelief<terrainBody,4>&&s.kind==4?.31f:.51f,q);
        if(s.kind==3){
            F a=signCopy(.145f,p0),b=signCopy(.09f,p1);
            dx=dx+.63f*a-.47f*b;dy=dy+.79f*a+.21f*b;dz=dz-.32f*a+.71f*b;
        }
        return {h,slope*dx,slope*dy,slope*dz,0};
    }
    if(!simple&&!pelagos&&usesRelief<terrainBody,15,INT32_MAX>&&s.kind>=15){
        V relative(dot(V(s.axisU),p),dot(V(s.axisV),p),dot(V(s.axisW),p));
        V n=V(s.vertical)+relative*s.curvature;
        auto scar=train<grad>(s.kind,a,b,c,d,x,y,z,n.x,n.y,n.z);
        F pu=relative.x+.391f*warp,pv=relative.y-.277f*warp,pw=relative.z+.197f*warp;
        V rawPoint=V(pu,pv,pw)*float(survey::frequency)+V(s.fracturePhase);
        F ii=floorF(rawPoint.x),jj=floorF(rawPoint.y),kk=floorF(rawPoint.z);
        I base=addi(addi(muli(toI(ii),pitchX),muli(toI(jj),pitchY)),addi(muli(toI(kk),pitchZ),ivec(s.prepared)));
        auto raw=arete::crest<grad>(base,rawPoint.x-ii,rawPoint.y-jj,rawPoint.z-kk,true);
        constexpr float gain=float(survey::strength*survey::frequency/.434);
        basement::Shape<F> rock{raw.tint*float(survey::strength),raw.x*gain,raw.y*gain,raw.z*gain};
        F extra=0;
        if(saved&&any(saved->old>0)){
            auto old=basement::terrain<grad>(nullptr,s.table,pu,pv,pw);
            extra=old.value-rock.value;
            auto shift=[&](F a,F b){return sel(saved->old>.9999999f,b,mix(a,b,saved->old));};
            rock.value=shift(rock.value,old.value);
            if constexpr(grad){rock.x=shift(rock.x,old.x);rock.y=shift(rock.y,old.y);rock.z=shift(rock.z,old.z);}
        }
        auto surface=carrier(s.kind,rock.value);
        if constexpr(grad)if(correction&&saved)*correction=saved->gradient*(extra*surface.g);
        return {scar.h+surface.h,scar.du+rock.x*surface.g,scar.dv+rock.y*surface.g,
                scar.dw+rock.z*surface.g,scar.deposit+raw.tint*float(survey::strength)};
    }
    F e,f,g,h;
    if(local){
        e=s.table[4];f=s.table[5];g=s.table[6];h=s.table[7];
    }else{
        t=addi(t,ivec(pitchZ));
        e=corner(t);f=corner(addi(t,ivec(pitchX)));g=corner(addi(t,ivec(pitchY)));h=corner(addi(t,ivec(pitchX+pitchY)));
    }
    F s0=ease(x),s1=ease(y),s2=ease(z);
    F p0=mix(a,b,s0),q0=mix(c,d,s0),p1=mix(e,f,s0),q1=mix(g,h,s0);
    F h0=mix(p0,q0,s1),h1=mix(p1,q1,s1),value=mix(h0,h1,s2);
    F du=0,dv=0,dw=0;
    if constexpr(grad){
        du=6*x*(1-x)*mix(mix(b-a,d-c,s1),mix(f-e,h-g,s1),s2);
        dv=6*y*(1-y)*mix(q0-p0,q1-p1,s2);
        dw=6*z*(1-z)*(h1-h0);
    }
    if constexpr(stationary){
        F x2=powerAxis(s0),y2=powerAxis(s1),z2=powerAxis(s2);
        F gain=0.64026234f/sqrtF(x2*y2*z2);
        if constexpr(grad){
            du=gain*(du+value*(1-2*s0)*(6*x*(1-x))/x2);
            dv=gain*(dv+value*(1-2*s1)*(6*y*(1-y))/y2);
            dw=gain*(dw+value*(1-2*s2)*(6*z*(1-z))/z2);
        }
        value=value*gain;
    }
    if constexpr(simple)return {value,du,dv,dw,value};
    if(!pelagos&&usesRelief<terrainBody,14>&&s.kind==14){
        V relative(dot(V(s.axisU),p),dot(V(s.axisV),p),dot(V(s.axisW),p));
        V n=V(s.vertical)+relative*s.curvature;
        auto impact=crater<grad>(14,a,b,c,d,x,y,z,n.x,n.y,n.z);
        return {impact.h+.948f*value,impact.du+.948f*du,impact.dv+.948f*dv,
                impact.dw+.948f*dw,impact.deposit};
    }
    if(!pelagos&&usesRelief<terrainBody,INT32_MIN,-3>&&s.kind<=-3){
        scarp::talus::Record<F> record{F(0),F(0),F(0)};
        if(s.kind==-8){
            V at=V(s.vertical)+p;
            record.x=at.x;record.y=at.y;record.z=at.z;
        }
        auto shape=(!usesRelief<terrainBody,-5,-3>||(usesRelief<terrainBody,INT32_MIN,-6>&&s.kind<=-6))?scarp::fault<grad>(s.kind,a,b,c,d,e,f,g,h,x,y,z,value,du,dv,dw,&record):
                              shelves::breakage<grad>(s.kind,a,b,c,d,e,f,g,h,x,y,z,value,du,dv,dw);
        if constexpr(grad)if(s.kind==-8&&correction)*correction=V(record.dx,record.dy,record.dz);
        if constexpr(grad)if(usesRelief<terrainBody,INT32_MIN,-6>&&s.kind<=-6)value=value*(0.64026234f/sqrtF(powerAxis(s0)*powerAxis(s1)*powerAxis(s2)));
        return {shape.height,shape.x,shape.y,shape.z,value};
    }
    if(!pelagos&&usesRelief<terrainBody,-2>&&s.kind==-2){
        F nx=.71f*a+.24f,ny=.76f*b-.14f,nz=.83f*c+.09f;
        F dx=x-.5f,dy=y-.5f,dz=z-.5f;
        F cutoff=sat(1.f-4.11f*(dx*dx+dy*dy+dz*dz));
        F end=ease(cutoff),edge=-49.32f*cutoff*(1-cutoff);
        F p=dx*nx+dy*ny+dz*nz+.132f*d+.27f*dx*dz;
        F dist=sqrtF(p*p+.000064f),r=(dist-.047f)*(1/.041f),t=dist*(1/.038f);
        F ridge=sat(1-r*r),trough=sat(1-t*t);
        F slab=.198f*ridge*ridge-.218f*trough*trough;
        F h=.271f*value+slab*end;
        if constexpr(!grad)return {h,0,0,0,0};
        F power=((- .792f/.041f)*r*ridge+(.872f/.038f)*t*trough)*(p/dist)*end;
        F normal=slab*edge;
        return {h,.271f*du+normal*dx+power*(nx+.27f*dz),
                .271f*dv+normal*dy+power*ny,
                .271f*dw+normal*dz+power*(nz+.27f*dx),value};
    }
    if(!pelagos&&usesRelief<terrainBody,-1>&&s.kind==-1){
        F dist=sqrtF(value*value+.0004f),x=(dist-.083f)*(1.f/.093f),y=dist*(1.f/.063f);
        F ridge=sat(1-x*x),trough=sat(1-y*y);
        F h=.17f*value+.314f*cube(ridge)-.176f*sq(trough)-.037f;
        F g=.17f+((-1.884f/.093f)*x*sq(ridge)+(.704f/.063f)*y*trough)*value/dist;
        return {h,g*du,g*dv,g*dw,value};
    }
    if(usesRelief<terrainBody,1>&&s.kind==1){
        F r=sqrtF(value*value+.0025f),g=-1.42f*value/r;
        return {.53f-1.42f*r,g*du,g*dv,g*dw,value};
    }
    if(usesRelief<terrainBody,2>&&s.kind==2){
        F q=x+.39f*value,t=q-floorF(q+.5f);
        F ee=t*(8-16*absF(t)),r=ee*(.775f+.225f*absF(ee));
        // Separate the cross-slope term from the local lattice tilt.
        // Its phase continues to locate the finer rock underneath it.
        F ripple=smooth(.275f,.103f,footprint*s.scale);
        F g=(.183f*ripple)*(8-32*absF(t))*(.775f+.45f*absF(ee)),m=.817f+.39f*g;
        if constexpr(grad)if(correction)*correction=V(g*(1.f+.39f*du),g*(.39f*dv),g*(.39f*dw));
        return {.183f*r+.817f*value,g+m*du,m*dv,m*dw,value};
    }
    if(usesRelief<terrainBody,5>&&s.kind==5){
        F r=sqrtF(value*value+.0016f),t=sat(1-1.17f*r);
        F g=-3.51f*t*t*value/r;
        return {cube(t)-.314f,g*du,g*dv,g*dw,value};
    }
    if(!pelagos&&usesRelief<terrainBody,6>&&s.kind==6){
        F t=sat((value+.11f)*4.8f);
        F g=.309f+.691f*4.8f*6*t*(1-t);
        return {.309f*value+.691f*(ease(t)-.5f),g*du,g*dv,g*dw,value};
    }
    if(usesRelief<terrainBody,7>&&s.kind==7){
        F f=frac(value*3.1f),t=sat((f-.281f)*2.21f);
        F rate=.062f*3.1f;
        if constexpr(grad&&pelagos&&terrainBody==0)if(s.wavelengthMeters==float(wavelength[8])){
            // The broad terrace carries the full .221 displacement in
            // ground contact. Recover its derivative on resolved faces.
            // Return to the old mean before a pixel spans its full
            // ramp of 1/(2.21*3.1) cell widths at unit gradient.
            rate=mix(rate,F(.221f*3.1f),smooth(.125f,.018f,footprint*s.scale));
        }
        F g=1+rate*(2.21f*6*t*(1-t)-1);
        if constexpr(grad)if(correction&&pelagos)*correction=V((g-1)*du,(g-1)*dv,(g-1)*dw);
        return {value+.221f*(ease(t)-f),g*du,g*dv,g*dw,value};
    }
    if(usesRelief<terrainBody,8>&&s.kind==8){
        F r=sqrtF(value*value+.0009f);
        F g=.68f-.54f*value/r;
        return {.68f*value-.54f*r+.14f,g*du,g*dv,g*dw,value};
    }
    return {value,du,dv,dw,value};
}
// How much colder a hollow of one unit is in the bands of 1734, 516 and 134 m, degrees (snow.hpp).
inline constexpr float snowBand[3]={.16f,.45f,.43f};
struct Surface {
    V normal;
    F raw,bed,rock,grain,crust,ridges,dune,vein,sediment,fine;
    F heightVariance,slopeVariance,pigmentVariance,veinMean,veinVariance;
    V bedGradient;
    V rangeGradient,divideGradient;
    V ice()const{return divideGradient;}      // Glacia: cliffs of broken blocks, crushed ice between them, ridges along cracks
    V stream;
    F riverWet,riverCover,margin,sedimentLoad;
    V residual;
    F plunge,jet;
    F lake=0;
    V issued=V(0.f);
    F aeration=0;
    F suspension=0,trunk=0,immersed=0,impulse=0,inundation=0,sorted=0; // gauge fines in mg/L and moving section share, premultiplied by water coverage
    F riverDepth=0;
    F filmDischarge=0,filmTransit=0,riverRise=0;
    F bedStep=0; // signed displacement of the resistant bed, metres
    F section=0;
    V sectionSlope=V(0.f);
    F jointed=0;
    V jointSlope=V(0.f);
    F jointGain=0;
    F meltGrade=-1.f;
    F jointChip=0;
    F bankSpan=0;
    F desertSand=0,desertPan=0,desertRock=0;
    F foldRise=0;   // height of the folds finer than 10 m over their mean, metres (prairie.hpp)
    V foldTilt=V(0);   // their share in bedGradient, which erosion carries into it (prairie.hpp)
    F coral=0;                                                       // share of white reef sand on this ground
    F washed=0,seaWet=0;                                             // 1 where that sand is quartz and shell of a beach of the land sheet, not reef; how wet the waves keep it
    F strand=shoreline::FAR,coast=0.f;                                                  // metres from the end of the beach up the land, below 0 on the beach and at sea (shoreline.hpp)
    F beachSand() const {return coral*(washed+(1.f-washed)*coast);}      // share of ground where the waves decide what lies there: quartz, or by a warm sea shell and coral
    F surveyed=0;                                                    // share of a land sheet in this ground
    landsheet::Bank bank;                                            // what a river of the land sheet makes of the ground beside it
    V foldWide=V(0);  // slope of the half-buried blocks, the largest of the folds under 10 m (prairie.hpp)
    walls::Face wall;      // bare steep rock: beds, cracks, rubble (rock-walls.hpp)
    F stepped=0,scree=0;      // lift of the rock steps in metres; share of fallen rock under their walls
    F islet=0;                                                       // share of an island of the deep sea
    isles::Far far{};                   // what a wide footprint holds of it, its rain and its lava
    F filmInset=0;
    F carved=0;                                                      // how far a river has cut this ground below the land beside it, metres, zero or less. Sea salt and beach sand reach the land by its own height; its fresh banks lie lower and stay green
    F hollow=0;                                                      // hollows of 100 m to 2 km, in degrees that they are colder (snow.hpp)
    F standing=0;                                                    // height of a standing block, in parts of 1.18 m, level faces too
    V foldWorn=V(0);                                                 // foldWide of the same blocks with worn folds and split faces, for the light only
    F snow=0;                                                        // share of the ray that meets snow, where the sheet knows the land (land-snow.hpp)
    F crack=0;                                                       // share of the sky that the blocks of a jointed wall hide here (ranges.hpp)
};
// Root solvers need only three vectors. Returning a full material
// writes more than two kilobytes for every 16-lane shadow packet.
// Keep the original aggregate conversion for callers requesting it.
struct Bed {
    F raw,bed,lake;
    operator Surface()const{
        Surface out{};
        out.raw=raw;out.bed=bed;out.lake=lake;
        return out;
    }
};
// After every lane enters the fully analytic field the shorter
// octaves stay there. Verify the metre cutoffs on impact profiles and
// the normalized ratio limit, including float scale rounding, against
// the same projection table that initializes each stratum.
inline constexpr float analyticRatio=.00121f;
static_assert([](){
    for(int id=0;id<5;id++){
        float previous=0;
        for(int k=0;k<octaves;k++){
            const double w=wavelength[k]<0?-wavelength[k]*planets[id][0]*1.e6:wavelength[k];
            const float distance=analyticRatio*float(w);
            if(k&&distance>previous)return false;
            if(k<=6&&distance<=.113f)return false;
            if(distance*projectionTable[id][k].scale<=.0012f+.0000004f)return false;
            if(k<Frame::curveCount){
                for(float gate:{0.f,1.f})for(float adapt:{0.f,1.f}){
                    const auto q=curveSupport(id,projectionTable[id][k].scale,gate,adapt);
                    if(q.inner>.00119f||q.outer>.00119f)return false;
                }
            }
            previous=distance;
        }
    }
    return true;
}(),"analytic support must cover every shorter terrain band");
inline constexpr auto octaveGain=[](){
    std::array<std::array<float,octaves>,5> t{};
    for(int id=0;id<5;id++)for(int k=0;k<octaves;k++)
        t[id][k]=1.f/float(amplitude(id,k));
    return t;
}();
// A fault band loses height support at .128 wavelengths. Its finer
// neighbor can still consume the phase, so wait until that neighbor
// also retires. The material solver still needs the full pigment band.
template<int body> inline constexpr auto faultCutoff=[](){
    std::array<float,octaves> stop{};
    for(int k=0;k<octaves;++k){
        int j=k+(types[body][k]<=-3&&k+1<octaves);
        double w=wavelength[j]<0?-wavelength[j]*planets[body][0]*1.e6:wavelength[j];
        stop[k]=float(w)*1.12f;
    }
    return stop;
}();
template<int body> inline constexpr bool retireFaults=[](){
    for(int k=0;k<octaves;++k){
        if(types[body][k]>-3)continue;
        // The cap reaches the bed through 7, and rubble starts at 11.
        if((body==2&&k==7)||k>=11||k+1==octaves)return false;
        if(faultCutoff<body>[k]*projectionTable[body][k].scale<=.128f)return false;
    }
    return true;
}();
// Bodies 2 and 4 share steep fault filtering. Body 4 has no cap projection.
// Keep any phase that feeds a finer contributing band, including mixed packets.
static_assert(retireFaults<2>&&retireFaults<4>,"fault retirement must preserve later contacts");
inline bool wallRock(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
// p is the chord between the two radial directions, on a sphere of
// radius r. Its transverse component gives the sine of the incidence
// angle at the receiver. This is available to the pressure solver,
// paired profiles and material pass alike, before any normal is known.
inline F incidence(const Frame& frame,V p,F range){
    const float inv=1.f/frame.r,ratio=frame.eye*inv;
    const F chord2=dot(p,p);
    const F transverse2=chord2*(1.f-chord2*(.25f*inv*inv));
    return sqrtF(1.f-sat(transverse2*(ratio*ratio)/hi(1.e-12f,sq(range))));
}
inline F projectedPitch(const Frame& frame,V p,F range,F footprint){
    // Fixed world surveys already give their ground pitch. Their range
    // is a tile coordinate, with no view direction at its origin.
    if(!(frame.projection>0.f))return footprint;
    return footprint*(1.f+.83f*smooth(.65f,.129f,incidence(frame,p,range)));
}
// For a wave, mean squared slope divided by height variance is its
// squared angular frequency. Difference the measured suffix moments to
// estimate that frequency for each band. For narrow features centre the
// response at two samples per cycle, never extending lattice support.
inline const auto bandScale=[](){
    auto scale=std::array<std::array<float,octaves>,5>{};
    for(int id=0;id<5;++id)for(int k=0;k<octaves;++k){
        const auto& a=spectra[id][k];
        const auto b=k+1<octaves?spectra[id][k+1]:Spectrum{};
        const double h=a.heightVariance-b.heightVariance;
        const double s=a.slopeVariance-b.slopeVariance;
        const double frequency=h>0.&&s>0.?std::sqrt(s/h)/6.283185307179586:0.;
        scale[id][k]=std::max(projectionTable[id][k].scale,float((1.12+.29)*frequency));
    }
    return scale;
}();
// The signed height tends to its measured mean. Missing::add receives
// this same weight for the lost height, slope and pigment moments.
inline F bandResponse(int id,int k,const Stratum& s,F pitch){
    if(s.kind<=-3)return smooth(.128f,.02304f,pitch*s.scale);
    return smooth(1.12f,.29f,pitch*bandScale[id][k]);
}
// A filtered band still supplies the warp of every younger band. Bound
// the whole suffix, including non-monotone supports, before omitting a
// pressure sample. Allow for rounding in the division and pitch product.
inline const auto pressureLimit=[](){
    auto stop=std::array<std::array<float,octaves>,5>{};
    for(int id=0;id<5;++id){
        float bound=0.f;
        for(int k=octaves-1;k>=0;--k){
            const float edge=types[id][k]<=-3?.128f/projectionTable[id][k].scale:1.12f/bandScale[id][k];
            stop[id][k]=bound=std::max(bound,edge*1.00001f);
        }
    }
    return stop;
}();
template<int id> inline bool pressureEnd(int k,const Stratum& s,F footprint,F pitch){
    // Keep Pelagos through the hard bed and the incline correction at
    // 9. On the cratered and volcanic bodies cap projection reads 4..7
    // directly. On the ice sheet all relief is filtered from the start.
    if constexpr(id==0||id==2||id==3||id==4){
        constexpr int first=id==0?10:id==4?0:8;
        if(k>=first&&all(pitch>pressureLimit[id][k])&&s.originOffset!=0.f)return true;
    }
    // Retain the original signed-zero addition at an exact origin.
    if constexpr(id==2||id==4)
        if(s.originOffset!=0.f)return all(footprint>faultCutoff<id>[k]);
    return all(footprint>s.wavelengthMeters*1.12f);
}
// Consume two adjacent remote supports without mixing their lane masks.
// A query never outlives this call, and no screen- or frame-space data is reused.
struct PressureRay {V p;F range,foot;};
struct PressurePrefix {F layer,rubble,cap[4];bool complete=false;};
template<int id> void pressurePrefix(const Frame& f,const PressureRay& a,const PressureRay& b,
                                            PressurePrefix& l,PressurePrefix& r)
#ifdef PART_BED
{
    static_assert(id==2||id==3||id==4);
    F x=F(f.deep)+F(0),y=x,wx=0,wy=0,rx=0,ry=0;
    survey::Band la,lb;
    if constexpr(id==2){
        la.at(V(f.grade.offset)+a.p);
        lb.at(V(f.grade.offset)+b.p);
    }
    bool doneA=false,doneB=false;
    const F wa=projectedPitch(f,a.p,a.range,a.foot),wb=projectedPitch(f,b.p,b.range,b.foot);
    for(int k=0;k<octaves;++k){
        const auto& s=f.layers[k];
        doneA=doneA||pressureEnd<id>(k,s,a.foot,wa);
        doneB=doneB||pressureEnd<id>(k,s,b.foot,wb);
        if(doneA&&doneB){
            for(int j=k;j<octaves;++j){x=x-f.layers[j].originOffset;y=y-f.layers[j].originOffset;}
            break;
        }
        F bx=bandResponse(id,k,s,wa),by=bandResponse(id,k,s,wb);
        F hx=doneA?F(0):sample<false,false,false,false,id>(s,a.p,wx,a.foot,&la).h;
        F hy=doneB?F(0):sample<false,false,false,false,id>(s,b.p,wy,b.foot,&lb).h;
        F dx=(hx-s.origin)*s.amp,dy=(hy-s.origin)*s.amp;
        wx=dx*octaveGain[id][k];wy=dy*octaveGain[id][k];
        x=doneA?x-s.originOffset:x+dx*bx-s.originOffset*(1-bx);
        y=doneB?y-s.originOffset:y+dy*by-s.originOffset*(1-by);
        if constexpr(id==2||id==3)if(k>=4&&k<=7){
            l.cap[k-4]=hx;r.cap[k-4]=hy;
            if(k==7){l.complete=!doneA;r.complete=!doneB;}
        }
        if(k>=11){
            if(!doneA)rx=rx+hx*(bx*s.amp);
            if(!doneB)ry=ry+hy*(by*s.amp);
        }
    }
    l.layer=x;l.rubble=rx;r.layer=y;r.rubble=ry;
}
#else
;
#endif
template<bool shading,int fixedId,bool remote=false,bool pressureSupplied=false>
std::conditional_t<shading,Surface,Bed> planetSurface(const Frame& frame,V p,F distance,F footprint,F oblique=1,
                                                     const PressurePrefix* prefix=nullptr)
#if defined(PART_SURFACE)||defined(PART_BED)      // shading in surface.cpp, the rest in bed.cpp
{
    // A ray starts far enough away to resolve every contributing
    // octave analytically. Specialize that common high-altitude case
    // before entering the monolithic material integrator.
    if constexpr(!remote&&fixedId>=0){
        if(all(distance>frame.layers[0].wavelengthMeters*analyticRatio))
            return planetSurface<shading,fixedId,true>(frame,p,distance,footprint,oblique);
    }
    const int id=fixedId>=0?fixedId:frame.id;
    if constexpr(fixedId==2&&!shading)if(frame.land.only(p)){       // a ray on new land needs none of the older bands
        V none;F fresh;const F z=frame.land.height<false>(p,norm(V(frame.up)+p*(1.f/frame.r)),footprint,none,fresh);
        return Bed{z,lo(hi(z,frame.low),frame.high),F(0.f)};
    }
    if constexpr(fixedId==3&&!shading)if(F z;frame.melt.level(p,z))return Bed{z,lo(hi(z,frame.low),frame.high),F(0.f)};       // a ray on level melt needs none of the ground it covers
    if constexpr(fixedId==4&&!shading)if(frame.ice.only(p)){
        glacia::Shape none;const F z=frame.ice.height<false>(p,norm(V(frame.up)+p*(1.f/frame.r)),footprint,none);
        return Bed{z,lo(hi(z,frame.low),frame.high),F(0.f)};
    }
    const bool renewed=fixedId==4&&frame.ice.only(p);      // none of the older bands shows here
    landsheet::Here known;landsheet::Reach river;F knownGround(0.f),knownLake(0.f),knownRough(0.f),knownSnow(0.f),knownSand(0.f),knownWet(0.f),knownDune(0.f);V knownSlope(0.f);walls::Face knownWall;
    if constexpr(fixedId==0)if(landsheet::on()){
        known=frame.landSheet.at(p,footprint);
        if(any(known.inside>0.f)){
            knownGround=known.template height<true>(knownSlope);knownLake=known.lakes();
            const auto fine=landsheet::detail<shading>(known,frame.landSheet,p,norm(V(frame.up)+p*(1.f/frame.r)),footprint,distance,knownSlope,knownGround+float(frame.landSheet.own)-knownLake);
            knownGround=knownGround+fine.height;knownSlope=knownSlope+fine.slope;knownRough=fine.rough;knownSnow=fine.snow;knownSand=fine.sand;knownWet=fine.wet;knownDune=fine.dune;knownWall=fine.wall;river=landsheet::rivers<shading>(known,knownGround,knownSlope);
            knownGround=knownGround-frame.landSheet.fine+frame.landSheet.low(frame.level);
            if(all(known.inside>.9999f)){       // none of the older bands
                const Mask flows=river.flows(knownLake);const F water=sel(flows,river.level,knownLake);
                const Bed at{knownGround,lo(hi(knownGround,frame.low+hi(water,0.f)),frame.high),sel(flows,F(0.f),knownLake)};
                if constexpr(!shading)return at;
                else{
                    Surface out=at;out.wall=knownWall;out.normal=out.bedGradient=out.rangeGradient=out.divideGradient=knownSlope;out.margin=1.e6f;out.slopeVariance=knownRough;out.snow=knownSnow;out.coral=knownSand;out.washed=mask(F(1.f),knownSand>0.f);out.seaWet=knownWet;out.surveyed=1.f;out.desertSand=knownDune;out.bank=river.bank;
                    if(any(flows)){      // moving water, as brook.hpp draws it: white where it is fast for its depth
                        out.margin=sel(flows,river.away,out.margin);out.riverWet=out.riverCover=mask(sat(.5f-river.away/hi(.02f,footprint)),flows);const Mask wet=flows&(at.bed>at.raw);
                        out.riverDepth=mask(at.bed-at.raw,wet);out.stream=mask(river.along*river.speed(),wet);out.normal=sel(wet,river.along*(0.f-river.fall),out.normal);out.snow=sel(wet,F(0.f),out.snow);
                    }
                    return out;
                }
            }
        }
    }
    F pitch=projectedPitch(frame,p,distance,footprint);
    const Frame::PressureOrigin datum=(id==0&&jointbed::enabled)?frame.parentBed:
        Frame::PressureOrigin{frame.deep,frame.low-frame.sheetShift,frame.lowResidual,frame.headroom,0.f};
    F layer=datum.raw,banks=0,unresolvedRidge=0;
    F mellow=0,loose=0,dry=1.f,ripple=0,hollow=0;
    F chipRelief=0,oldClast=0,buriedGrain=0;
    V chipSlope(0),grainSlope(0);
    V mantle(0);
    F h10=0,n10=0,h11=0,h12=0,n11=0,n12=0;
    fan::incision::Settlement deposit;
    F recent=0;
    V recentSlope(0);
    F rubble=0;V rubbleSlope(0); V bankGradient(0);
    F separation=0,hardBed=0;
    V separationSlope(0),hardSlope(0);
    F drift=0,mid=0,rim=0,small=0,wide=0;V smallSlope(0),wideSlope(0);      // small: bands of 134 m and less, wide: the first of them alone
    F shoreLand=0,shoreNear=0,shoreFar=0,shoreSoil=0,shoreGrain=0;V shoreSlope(0),shoreHard(0),shoreTilt(0),shoreBand(0),shoreRange(0);      // relief that waves take away near the sea, see shoreline.hpp
    F foldDepth=0,capGrowth=0;
    V capSlope(0),parentSlope(0);F olderUnit=0;
    V middleSlope(0),rimSlope(0);
    V plateSlope(0),residual(0);
    lithosphere::Detail ground;
    const int lastFold=id==0&&plates::pelagos().bed?8:6;
    if(id==0)ground=frame.crust.sample<shading>(V(frame.up),p,distance);
    layer=layer+ground.height;
    const bool boundary=lastFold==8&&(frame.crust.modern<1.f||any(ground.modern<1.f));
    auto shift=[&](int k){
        return (layersByArea.continent[k].mean-spectra[0][k].mean)*frame.layers[k].amp;
    };
    auto relative=[&](int k){
        F old=frame.layers[k].originOffset;
        if(boundary&&k>=2&&k<=8)old=old-(ground.modern-frame.crust.modern)*shift(k);
        return old;
    };
    Missing missing;
    // The eroded chart damps complete height bands in valleys. Carry
    // the same attenuation into the integral for the unresolved field.
    const bool igneous=id==3||id==4;
    auto unresolved=[&](int k,F a,F b,F c){
        if constexpr(shading){
            if(lastFold==8&&k<=8){
                const auto& folded=layersByArea.continent;
                const auto H=[&](int i){return folded[i].heightVariance;};
                const auto S=[&](int i){return folded[i].slopeVariance;};
                F h=sq(a),d=sq(b);
                const int start=k<3?3:k;
                F stress=sq(ground.rough);
                F altitude=H(k)-H(start)+H(9)+(H(start)-H(9))*stress;
                F tilt=S(k)-S(start)+S(9)+(S(start)-S(9))*stress;
                missing.height=missing.height+(missing.prevHeight-h)*altitude;
                missing.slope=missing.slope+(missing.prevSlope-d)*tilt;
                missing.prevHeight=h;missing.prevSlope=d;
            }
            missing.add(spectra[id][k],a,b,c,igneous);
        }
    };
    bool resolved=true;
    const bool volcanic=id==3||id==4;
    V g(0),priorGradient(0),bedGradient(0),rangeGradient(0),divideGradient(0);
    F crack(0.f);
    F warp=0,blockParent=0.f;
    V parentNormal(0.f),slabSlope(0.f);
    F slabHeight=0.f,slabWeight=0.f;
    F stepsDry(0.f),stepsSea(0.f),stepsRise(0.f),stepsScree(0.f);V stepsTilt(0.f);
    const auto solvedCover=id==0&&frame.solved.count?frame.solved.inside(p):ranges::Origin::Cover{};const F iced=solvedCover.iced;const bool walled=id==0&&plates::pelagos().bed&&(shading||any(footprint<walls::WIDEST))&&any(iced<1.f);walls::Lean lean;walls::Face wall;
    const bool stepsAsked=id==0&&plates::pelagos().bed&&!all(dot(p,p)<frame.steps.quiet);
    // Steps, gullies and soil use the same radial direction for this packet.
    const V surfaceAxis=id==0?norm(V(frame.up)+p*(1.f/frame.r)):V(0.f);
    const bool stepsHere=stepsAsked&&::peri::rocksteps::possible(surfaceAxis,stepsDry,stepsSea);
    const bool carve=id==0&&(::peri::erosion::on()||stepsHere);
    const bool tilted=carve||(id==0&&jointbed::enabled&&any(footprint<.375f*float(wavelength[11])));
    V carveGuide(0.f),carvePrior(0.f),carveGrad(0.f);
    const bool shaped=id==0&&lastFold==8&&relief::on()&&any(footprint<48.f),sandy=id==0&&frame.desert.possible(p),guided=tilted||shaped||sandy||walled;const int guides=shaped||sandy||walled?7:6;V wallBand(0.f),wallMid(0.f),wallRim(0.f);      // wallBand: hills of 800 m, and what the old erosion makes of all hills; wallMid, wallRim: its two parents
    V shapeGuide(0.f),shapeTilt(0.f),shapeDip(0.f);F shapeParent(0.f),shapeHump(0.f),shapeBench(0.f);::peri::relief::Terrace shapeSteps{F(0.f),V(0.f)};
    survey::Band saved;
    if constexpr(fixedId==2)saved.at(V(frame.grade.offset)+p);
    F rock=0,grain=0,crust=0,ridges=0,dune=0,vein=0,sediment=0,fine=0;
    minerals::Bedding<F> bedding;
    F foldRise=0,recentWide=0;V foldTilt(0),foldSlope(0),foldWide(0),foldWorn(0);F standing=0;
    F stainAt[octaves],stainBand[octaves];int stains=0;
    bool outerField=remote;
    if constexpr(pressureSupplied){
        static_assert(!shading&&remote&&(fixedId==2||fixedId==3||fixedId==4));
        layer=prefix->layer;
        rubble=prefix->rubble;
        if constexpr(fixedId==2||fixedId==3)if(prefix->complete&&frame.evolution.table){
            for(int k=4;k<=7;k++){
                const Stratum& s=frame.layers[k];
                F value=prefix->cap[k-4];
                V grad(0);
                if((id==2||id==3)&&k>=4&&k<=7&&frame.evolution.table){
                    float scale=k==7?0.f:float(cuesta::coefficient(id,k));
                    foldDepth=foldDepth+value*scale;
                    if constexpr(shading)capSlope=capSlope+grad*(scale/s.amp);
                    if(k==4){
                        olderUnit=value;
                        if constexpr(shading)parentSlope=grad*(1.f/s.amp);
                    }
                    if(k==5){
                        float bias=id==2?.61f:-1.4f;
                        olderUnit=olderUnit+value*bias;
                        if constexpr(shading)parentSlope=parentSlope+grad*(bias/s.amp);
                    }
                    if(k==7){
                        cuesta::project<shading>(id,frame.evolution,p,pitch,foldDepth,capSlope,
                                                 olderUnit,parentSlope,value,shading?grad*(1.f/s.amp):V(0));
                        capGrowth=foldDepth;
                        if constexpr(shading)g=g+capSlope;
                    }
                }
            }
        }
    }else if(!renewed)for(int k=0;k<octaves;k++){
        const Stratum& s=frame.layers[k];
        bool stop;
        if constexpr(!shading)stop=pressureEnd<fixedId>(k,s,footprint,pitch);
        else stop=all(footprint>s.wavelengthMeters*1.12f);
        if(stop){
            if constexpr(shading)unresolved(k,0,0,0);
            if(id==0)for(int j=k;j<4;j++){
                const auto& m=frame.layers[j];
                drift=drift-relative(j)*float(basinWeight[j]/(basinRange*m.amp));
            }
            // Preserve the sum order of partially active packets.
            for(int j=k;j<octaves;j++){
                F old=relative(j);
                if(id==0&&j>=3&&j<=lastFold){
                    // Retiring a band replaces its height with the same
                    // ensemble mean as in a mixed packet. Its phase still
                    // locates the edges of the eroded channels.
                    if(j<=6){
                        rim=rim-old;
                        if(j==5){
                            mid=rim;
                            if constexpr(shading)middleSlope=rimSlope;
                        }
                    }
                    if constexpr(shading){
                        g=g-ground.stress*old;
                        if(j==5)rangeGradient=g;
                        if(j==7)divideGradient=g;
                    }
                    old=old*ground.rough;
                }
                if(id==0&&j>=8)small=small-old;if(id==0&&j==8)wide=wide-old;
                layer=layer-old;
            }
            if constexpr(shading){
                if(k<=9){
                    bedGradient=g;
                    // If the entire packet skipped the youngest
                    // contact, return the same zero aperture as a
                    // released lane in a partially resolved packet.
                    separation=0.f;
                    separationSlope=V(0);
                }
                if(id==0&&lastFold<7&&k<=7)divideGradient=g;
            }
            break;
        }
        const F blend=bandResponse(id,k,s,pitch);
        if constexpr(!remote)outerField=outerField||all(distance>s.wavelengthMeters*analyticRatio);
        // An optical survey without a camera has no privileged centre.
        // On a calibrated chart, continue from the last quadratic
        // through the original waves, including the final guide slope.
        if constexpr(!shading&&fixedId==0)
            if(k==Frame::curveCount&&frame.quadratics&&!(frame.projection>0.f))outerField=true;
        const bool profile=frame.quadratics&&(id==2||k>=2)&&k<Frame::curveCount;
        // The narrow Pelagos ridges have sufficient curvature to move
        // close silhouettes when extrapolated linearly for 2â€“20 m.
        // Switch to the exact field before the error exceeds a pixel.
        // The falloff across a collapsed shield rim also limits
        // extrapolation on secondary contacts lacking a camera profile.
        const bool sharp=id==0||id==3||id==4||s.kind<=-6||s.kind>=15;
        const bool curved=profile;
        // The compound impact overprints can cross two scarps within
        // a few metres. Long wavelength alone is a poor measure of
        // curvature here. Put their transition in physical metres.
        const bool crater=fixedId!=0&&((id==2&&k<=6)||(s.kind==13&&k<=5))&&!curved;
        float inner=curved?frame.profile[k].inner:0.f;
        float outer=curved?frame.profile[k].outer:0.f;
        // Height and pigment carry different error. Keep the original
        // material sampling interval even where height uses a differential.
        const bool glacial=shading&&curved&&id==4;
        const bool impact=shading&&curved&&id==2;
        F gap=(fixedId!=0&&s.kind<=-3)?distance*s.scale+.524f*absF(warp):F(0);
        // A fully selected band takes height and slope from the
        // analytic field. Only a partial blend needs its local Taylor
        // estimate. Keep the original material difference at weight one.
        const bool active=outerField||any(distance>((crater||impact)?.022f:s.wavelengthMeters*(curved?(glacial?std::min(inner,.000039f):inner):sharp?.000039f:.00031f)))||((fixedId!=0&&s.kind<=-3)&&any(gap>s.margin));
        const F ratio=distance*s.scale;
        const bool full=outerField||(active&&((crater?all(distance>0.113f):all(ratio>(curved?outer+.0000004f:sharp?.00018f:.0012f)))||((fixedId!=0&&s.kind<=-3)&&all(gap>s.margin))));
        V grad;
        F delta,value,tint=s.originTint;
        V erosion(0);
        F stepsAt(s.originTint);
        V guideNear(s.gradient);
        if(!full){
            grad=guideNear;
            delta=dot(grad,p);
            const bool localProfile=profile&&any(distance<s.wavelengthMeters*.00111f);
            // The incline and contact have the same quadratic differential.
            // A partly selected band may still need it for the incline alone.
            if(localProfile||(profile&&shaped&&k<=guides&&active)){
                const auto& q=frame.profile[k];
                const V curl=V(q.dx)*p.x+V(q.dy)*p.y+V(q.dz)*p.z;
                if(shaped&&k<=guides)guideNear=guideNear+curl;
                if(localProfile){
                    if(fixedId!=0&&(id==2||s.kind==6||s.kind==13))delta=dot(V(q.slope),p);
                    delta=delta+.5f*dot(p,curl);
                    if(fixedId!=0&&s.kind==6){
                        // Compose the ramp with the local Taylor carrier. Evaluate
                        // the cubic difference in factored form to keep sub-mm
                        // motion instead of subtracting rounded terrain heights.
                        float a=(s.originTint+.11f)*4.8f,t=std::clamp(a,0.f,1.f);
                        F da=delta*(4.8f/s.amp),b=sat(a+da);
                        F dt=a<0?b:a>1?b-1:lo(hi(da,-t),1.f-t);
                        F rise=dt*(3.f*(t+b)-2.f*(t*t+t*b+b*b));
                        delta=.309f*delta+(.691f*s.amp)*rise;
                        if constexpr(shading)grad=(V(q.slope)+curl)*(.309f+.691f*4.8f*6.f*b*(1.f-b));
                    }else if constexpr(shading)grad=grad+curl;
                }
            }
            value=s.origin+delta*(fixedId<0?1.f/s.amp:octaveGain[id][k]);
        }
        if(shaped&&k<=guides&&!active)carveGrad=guideNear;
        if(active){
            Wave a;
            V additional(0);
            if(id==0&&(s.kind==5||k==2)&&any(ground.modern>0)){
                F u=dot(V(s.axisU),p)+s.phaseX+.391f*warp;
                F v=dot(V(s.axisV),p)+s.phaseY-.277f*warp;
                F w=dot(V(s.axisW),p)+s.phaseZ+.197f*warp;
                arete::Point<F> rock;
                bool prepared=false;
                if constexpr(fixedId==0&&!remote)if(!outerField){
                    auto& sites=arete::crestSites[k==2?0:k==4?1:2];
                    prepared=sites.contains(uint32_t(s.salt),u,v,w);
                    if(prepared)rock=guided&&k<=guides?sites.eval<true>(u,v,w,k==2):sites.eval<shading>(u,v,w,k==2);
                    else if(sites.salt!=uint32_t(s.salt)||sites.u!=s.phaseX||sites.v!=s.phaseY||sites.w!=s.phaseZ)
                        sites.init(uint32_t(s.salt),s.phaseX,s.phaseY,s.phaseZ);
                }
                if(!prepared){
                    F i=floorF(u),j=floorF(v),m=floorF(w);
                    I seed=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(m),pitchZ),ivec(s.salt)));
                    rock=guided&&k<=guides?arete::crest<true>(seed,u-i,v-j,w-m,k==2):arete::crest<shading>(seed,u-i,v-j,w-m,k==2);
                }
                a={rock.h,rock.x,rock.y,rock.z,rock.tint};
                if(any(ground.modern<1)){
                    Wave b=sample<shading,false,fixedId==0,false,fixedId>(s,p,warp,footprint);
                    auto steer=[&](F old,F now){
                        return sel(ground.modern<1,mix(old,now,ground.modern),now);
                    };
                    if constexpr(shading)additional=ground.dm*(a.h-b.h);
                    a={steer(b.h,a.h),steer(b.du,a.du),steer(b.dv,a.dv),steer(b.dw,a.dw),steer(b.tint,a.tint)};
                }
            }else if constexpr(fixedId==2)a=sample<shading,false,false,false,fixedId>(s,p,warp,footprint,&saved,&additional);
            else a=guided&&k<=guides?sample<true,false,fixedId==0,false,fixedId>(s,p,warp,footprint,nullptr,&erosion):sample<shading,false,fixedId==0,false,fixedId>(s,p,warp,footprint,nullptr,&erosion);
            if constexpr(shading)if(id==0&&(k==11||k==12)){
                F link=.391f*erosion.x-.277f*erosion.y+.197f*erosion.z;
                erosion=(V(s.axisU)*erosion.x+V(s.axisV)*erosion.y+V(s.axisW)*erosion.z+
                         priorGradient*link)*s.amp;
            }
            if(shaped&&k==8)stepsAt=a.tint;
            F actual=(a.h-s.origin)*s.amp;
            if(guided&&k<=guides){F link=.391f*a.du-.277f*a.dv+.197f*a.dw;carveGrad=(V(s.axisU)*a.du+V(s.axisV)*a.dv+V(s.axisW)*a.dw+carvePrior*link)*s.amp;if(shaped&&s.kind==7){const F f7=frac(a.tint*3.1f),t7=sat((f7-.281f)*2.21f),q7=2.21f*6.f*t7*(1.f-t7)-1.f;carveGrad=carveGrad*((1.f+.6851f*q7)/(1.f+.1922f*q7));}}
            V dg(0);
            if constexpr(shading){
                F coupling=.391f*a.du-.277f*a.dv+.197f*a.dw;
                if(fixedId!=0&&s.kind>=9)coupling=coupling*.075f;
                dg=(V(s.axisU)*a.du+V(s.axisV)*a.dv+V(s.axisW)*a.dw+priorGradient*coupling+additional)*s.amp;
            }
            // Beyond the smoothstep endpoint every lane selects the
            // exact field. Retain the pigment mix for identical rounding.
            if(full){
                delta=actual;
                value=a.h;
                if constexpr(!shading)if(id==0&&(k==11||k==12))tint=mix(tint,a.tint,1.f);
                if constexpr(shading){
                    tint=mix(tint,a.tint,1.f);
                    grad=dg;
                }
            }else{
                if(shaped&&k<=guides)carveGrad=mix(guideNear,carveGrad,smooth(curved?inner:sharp?.000039f:.00031f,curved?outer:sharp?.00017f:.0011f,ratio));
                F exact=crater?smooth(0.022f,0.113f,distance):smooth(curved?inner:sharp?.000039f:.00031f,curved?outer:sharp?.00017f:.0011f,ratio);
                if(fixedId!=0&&s.kind<=-3)exact=sel(gap>s.margin,F(1),exact);
                delta=sel(exact>.9999999f,actual,mix(delta,actual,exact));
                value=sel(exact>.9999999f,a.h,mix(value,a.h,exact));
                if constexpr(!shading)if(id==0&&(k==11||k==12))tint=mix(tint,a.tint,exact);
                if constexpr(shading){
                    F material=impact?hi(exact,smooth(.022f,.113f,distance)):
                               glacial?hi(exact,smooth(.000039f,.00017f,ratio)):exact;
                    tint=mix(tint,a.tint,material);
                    grad=sel(material>.9999999f,dg,mix(grad,dg,material));
                }
            }
        }
        if(id==0&&lastFold==8&&k>=6&&k<=9){
            float coefficient=k==6?.13f:k==9?.42f:.53f;
            if(shaped&&k==9){
                // The short waves ride on the same geographic incline as
                // the bed. The radial picture alone calls even a steep
                // facing wall grazing. Resolve the ray on the guide plane.
                if(any((pitch>footprint)&(footprint<1.12f/bandScale[0][10]))){
                    const float inv=1.f/frame.r,ratio=frame.eye*inv;
                    const F chord=dot(p,p),sag=chord*(.5f*inv);
                    const F run=dot(shapeGuide,p);
                    const F axial=dot(shapeGuide,V(frame.up))+run*inv;
                    const F normal2=hi(1.f,1.f+dot(shapeGuide,shapeGuide)-sq(axial));
                    const F climb=absF(run-axial*sag)*ratio;
                    // The radial component can have either sign in a
                    // pressure profile. Keep the smaller guaranteed
                    // incidence and the original detector support.
                    const F radial=sqrtF(sq(distance)-(chord-sq(sag))*(ratio*ratio));
                    const F lower=hi(0.f,climb-radial);
                    const F cosine=sqrtF(sq(lower)/hi(1.e-12f,sq(distance)*normal2));
                    pitch=lo(pitch,footprint*(1.f+.83f*smooth(.65f,.129f,cosine)));
                }
                shapeBench=ground.modern*blend;shapeParent=separation+.42f*float(spectra[0][9].mean)*s.amp;if constexpr(shading)shapeTilt=separationSlope;shapeHump=(s.origin*s.amp+delta-float(spectra[0][9].mean)*s.amp)*blend;if constexpr(shading)shapeDip=grad*blend;}
            separation=separation+(s.origin*s.amp+delta)*coefficient;
            if constexpr(shading)separationSlope=separationSlope+grad*coefficient;
            if(k==9){
                hardbed::Contact<F> lens(separation);
                F shape=lens.relief();
                hardBed=ground.modern*shape*blend;
                if constexpr(shading){
                    V slope=separationSlope*(lens.slope()*ground.modern)+ground.dm*shape;
                    hardSlope=slope*blend;
                    // Optics can retire the relief, but the signed
                    // contact entering the physical solve is exact.
                    separation=separation*blend;
                    separationSlope=separationSlope*blend;
                }
            }
        }
        if(shaped&&k==8)shapeSteps=::peri::relief::terrace(stepsAt,shading?grad*(blend*ground.rough):V(0.f),(.221f*s.amp)*blend*ground.rough,footprint);
        if(guided&&k<=guides){
            if(!active&&!shaped)carveGrad=V(s.gradient);
            if(k>=2){
                // The soil adds only band 7 to the erosion guide.
                const V contribution=carveGrad*(k>2?ground.rough:F(1.f));
                if(k<=6)carveGuide=carveGuide+contribution;if(k==6)shoreBand=contribution;if(k==5||k==6)shoreHard=shoreHard+carveGrad*(k==6?shoreline::NEAR:shoreline::WIDE);if(k==7)wallBand=wallBand+contribution;if(walled&&k>=3&&k<=6){wallRim=wallRim+carveGrad;if(k==5)wallMid=wallRim;}
                if(guides==7)shapeGuide=k<=6?carveGuide:carveGuide+contribution;
            }
            carvePrior=carveGrad*(fixedId<0?1.f/s.amp:octaveGain[id][k]);
        }
        F retired=relative(k)*(1-blend);
        if((id==2||id==3)&&k>=4&&k<=7&&frame.evolution.table){
            float scale=k==7?0.f:float(cuesta::coefficient(id,k));
            foldDepth=foldDepth+value*scale;
            if constexpr(shading)capSlope=capSlope+grad*(scale/s.amp);
            if(k==4){
                olderUnit=value;
                if constexpr(shading)parentSlope=grad*(1.f/s.amp);
            }
            if(k==5){
                float bias=id==2?.61f:-1.4f;
                olderUnit=olderUnit+value*bias;
                if constexpr(shading)parentSlope=parentSlope+grad*(bias/s.amp);
            }
            if(k==7){
                cuesta::project<shading>(id,frame.evolution,p,pitch,foldDepth,capSlope,
                                         olderUnit,parentSlope,value,shading?grad*(1.f/s.amp):V(0));
                capGrowth=foldDepth;
                if constexpr(shading)g=g+capSlope;
            }
        }
        if(id==0&&k<4){
            float q=float(basinWeight[k]/(basinRange*s.amp));
            drift=drift+(delta*blend-retired)*q;
            if constexpr(shading)plateSlope=plateSlope+grad*(blend*q);
        }
        if(id==0&&k>=9&&k<=12){
            banks=banks+value*(blend*fringeScale[k-9]);
            if(k>=10)recent=recent+(value-spectra[0][k].mean)*(blend*s.amp);
        }
        // Smooth the fine ledge and most of the ripple. Do not feed
        // that displacement back into the coordinates of older rock.
        if(id==0&&k==11){
            ripple=value-minerals::carrier(k)*tint;
            loose=(-minerals::loss(k)*s.amp)*ripple*blend;
        }
        if(id==0&&k==12)loose=loose-s.amp*(value-tint)*blend;
        if(id==0&&k==13&&jointbed::enabled)
            chipRelief=(value-spectra[0][13].mean)*(blend*s.amp);
        if(id==0&&(k==11||k==12||k>13)&&jointbed::landForms&&jointbed::enabled)
            buriedGrain=buriedGrain+(value-spectra[0][k].mean)*(blend*s.amp);
        if(id>=2&&k>=11)rubble=rubble+value*(blend*s.amp);
        if(id==0&&k==10&&jointbed::landForms&&jointbed::enabled){
            blockParent=warp;slabHeight=value*s.amp;slabWeight=blend;
            if constexpr(shading){
                parentNormal=priorGradient;
                standing=value*blend;foldWorn=grad*blend;      // the block itself has real faces and worn edges now
            }
        }
        warp=delta*(fixedId<0?1.f/s.amp:octaveGain[id][k]);
        bool folds=id==0&&k>=3&&k<=lastFold;
        if(folds&&k<=6){
            rim=rim+delta*blend-retired;
            if(k==5)mid=rim;
            if constexpr(shading){
                rimSlope=rimSlope+grad*blend;
                if(k==5)middleSlope=rimSlope;
            }
        }
        if(folds)layer=layer+delta*blend*ground.rough-retired*ground.rough;
        else layer=layer+delta*blend-retired;
        if(id==0&&k==5)shoreFar=(value-spectra[0][k].mean)*(blend*s.amp);
        if(id==0&&k>=6&&k<=12){
            const F over=(value-spectra[0][k].mean)*(blend*s.amp);if(k==6)shoreNear=over;
            if(k<9){shoreLand=shoreLand+over*ground.rough;if constexpr(shading)shoreSlope=shoreSlope+grad*(blend*ground.rough);}else if(k==9){shoreSoil=over;if constexpr(shading)shoreTilt=grad*blend;}else shoreGrain=shoreGrain+over;
        }
        const V gBefore=g;if(id==0&&k>=8){const F more=folds?(delta*blend-retired)*ground.rough:delta*blend-retired;small=small+more;if(k==8)wide=wide+more;}
        if constexpr(shading){if(id==0&&k>=11)foldRise=foldRise+(delta*blend-retired+s.originOffset);if(id==0&&k==10){foldWide=grad*blend;recentWide=recent;}}
        // Old snow lies parallel to the ground as its wavelengths from 134 m up shape it. What is finer cuts into it: how far this point lies above (+) or below that old surface, metres, the same for every eye.
        if constexpr(shading)if(id==4&&k>=9)separation=separation+(delta*blend-retired+s.originOffset);
        if constexpr(shading){
            priorGradient=grad*(fixedId<0?1.f/s.amp:octaveGain[id][k]);
            if(id==0&&k>=2&&k<=7){
                F q=(value-spectra[0][k].mean)*blend;
                if(k==2)residual.x=q;
                if(k==3)residual.x=residual.x+.691f*q;
                if(k==4)residual.y=q;
                if(k==5)residual.y=residual.y+.61f*q;
                if(k==6)residual.z=q;
                if(k==7)residual.z=residual.z+.348f*q;
            }
            if(id==0&&k>=6&&k<=8)hollow=hollow-(value-spectra[0][k].mean)*(blend*snowBand[k-6]);
            if(id==2){
                // Excavated roof depth, thrust-sheet relief, and
                // deformation against the eroded parent in metres.
                if(k==2)residual.x=(.986f*tint-value)*(blend*s.amp);
                if(k==4)residual.y=(value-.749f*tint+.539f*sqrtF(.0016f+sq(tint))-.129f)*(blend*s.amp);
                if(k==6)residual.z=(.558f-1.527f*sqrtF(.0016f+sq(tint))-value)*(blend*s.amp);
            }
            if(id==4){
                // Preserve deformation relative to the undeformed sheet
                // at each contact. The material can now separate a brine
                // trough from its two clean ridges at their actual depths.
                if(k==4)residual.x=(value-.404f*tint)*blend;
                if(k==6)residual.y=(value-.371f*tint)*blend;
                if(k==8)residual.z=(value-.466f*tint)*blend;
            }
            // The ripples under 60 m of the older Cinder look like fish scales: they stay in its height, under the places, and out of the light.
            const F normalWeight=minerals::exposed(id,k)?blend:F(0.f);
            const F band=footprint*(s.scale*oblique);
            const bool soil=id==0&&k==11;
            // Skip a suffix-moment update only when every weight
            // through this band is exactly one in every lane.
            resolved=resolved&&all(blend>0x1.fffffep-1f);
            if(soil){
                mantle=erosion*(minerals::loss(k)*normalWeight);
                h11=sq(blend);n11=sq(normalWeight);
            }
            if(id==0&&k==12){
                mantle=mantle+erosion*normalWeight;
                h12=sq(blend);n12=sq(normalWeight);
            }
            if(id==0&&(k==11||k==12||k>13)&&jointbed::landForms&&jointbed::enabled)
                grainSlope=grainSlope+grad*normalWeight;
            if(id>=2&&k>=11)rubbleSlope=rubbleSlope+grad*normalWeight;
            // d(R H) = R dH + H dR. R is the crustal amplitude. Its
            // deformation already contains the camera's full-height H.
            // Remove that reference using the *height* filter, including
            // the band's mean even when its normal has disappeared.
            if(folds)g=g+(grad*(ground.rough*normalWeight)+
                          ground.stress*(delta*blend-retired));
            else if(id==0&&k==10){
                // The loose skirt at the buried edge follows the soil
                // normal. Resolved rock facets gain projected area as
                // they emerge. Keep the true bank and warp derivatives
                // in the topographic recurrence above and below.
                F exposed=minerals::curve(0.f,.68f,value);
                g=g+grad*(normalWeight*exposed);
                h10=sq(blend);n10=sq(normalWeight);
                recentSlope=grad*(normalWeight*exposed);
                if(jointbed::landForms&&jointbed::enabled)slabSlope=recentSlope;
            }else g=g+grad*normalWeight;
            if(id==0&&k>=9&&k<=12){
                if(k>=11)recentSlope=recentSlope+grad*normalWeight;
                bankGradient=bankGradient+grad*(normalWeight*(fringeScale[k-9]/s.amp));
                if(k==11){
                    // Integral of squared slope across the ripple cycle,
                    // projected on a uniformly oriented tangent plane.
                const float variance=layersByArea.ripple;
                    F response=smooth(.275f,.103f,footprint*s.scale);
                    unresolvedRidge=variance*sq(normalWeight)*(1.f-sq(response));
                }
            }
            if(id==4&&k>=9)separationSlope=separationSlope+grad*normalWeight;
            if(id==0&&k>=8)smallSlope=smallSlope+(g-gBefore);if(id==0&&k==8)wideSlope=g-gBefore;
            if(k==9)bedGradient=g;
            // Direct erosion along the fall of the actual terrain. Use
            // carrier slopes coarser than every incision they control.
            if(id==0){
                if(k==5)rangeGradient=g;
                if(k==7)divideGradient=g;
            }
            if(!resolved)unresolved(k,blend,normalWeight,blend);
            if(minerals::carries(s.kind))fine=fine+minerals::worn(tint)*(minerals::age(k)*blend);
            if((fixedId!=0&&s.kind>=9)&&s.kind<15){
                if(s.kind==13)dune=hi(dune,tint*smooth(.104f,.018f,band));
                else vein=hi(vein,tint*blend);
                crust=crust+value*blend;
                tint=0;
            }
            if(s.kind==3){
                if(id==0&&k==13&&jointbed::enabled)chipSlope=grad*normalWeight;
                rock=hi(rock,value*blend);
                if(id==0&&k==10&&jointbed::enabled)oldClast=rock;
            }
            if(s.kind==2){
                dune=dune+value*blend;
                mellow=(-.75f*ripple)*blend;
            }
            if(s.kind==4)crust=crust+value*blend;
            if(fixedId!=0&&s.kind<0)crust=crust+value*blend*(k<=4?1.f:.64f);
            if(k<4)ridges=ridges+value*blend*(k==0?.93f:.49f);
            F relative=footprint*s.scale;
            if(k>=4&&minerals::carries(s.kind))sediment=sediment+tint*blend*minerals::sedimentWeight(k);
            bedding.add(id,k,s.kind,tint,[&](F crack){vein=hi(vein,crack*blend);});
            if(k>=4)grain=grain+tint*blend*minerals::grainWeight(k);
            if(wallRock()){
                for(;stains<k;stains++){stainAt[stains]=F(0);stainBand[stains]=F(0);}
                stainAt[k]=tint;stainBand[k]=blend;stains=k+1;
            }
        }
    }
    if constexpr(shading){
        grain=grain+missing.grain;
        sediment=sediment+missing.sediment;
        fine=fine+missing.weather;
    }
    if(id==0){
        // Evaluate smoothstep(x+dx)-smoothstep(x) in factored form so
        // translating by millimetres cannot lose the height increment.
        F start=frame.shelf,end=start+drift;
        F a=sat(start),b=sat(end);
        auto clamped=(start<0)|(start>1)|(end<0)|(end>1);
        F span=sel(clamped,b-a,drift);
        F factor=3*(a+b)-2*(a*a+a*b+b*b);
        layer=layer+span*(float(basinDepth)*factor);
        V offset(0);
        if(any(distance>frame.rise.cut))
            layer=layer+frame.rise.change<shading>(V(frame.up),p,drift,plateSlope,offset);
        if constexpr(shading){
            offset=offset+plateSlope*(float(6*basinDepth)*b*(1-b));
            offset=offset+ground.rise;
            g=g+offset;
            bedGradient=bedGradient+offset;
            rangeGradient=rangeGradient+offset;
            divideGradient=divideGradient+offset;
            // A band below the carrier contributes its mean, never the
            // camera's local summit or apron, to the deformation term.
            F omit=relative(6);
            if(lastFold==8){
                omit=omit+(relative(7)+relative(8));
                divideGradient=divideGradient-ground.stress*relative(8);
            }
            rangeGradient=rangeGradient-ground.stress*omit;
        }
        V runoff(0);
        if constexpr(shading)foldSlope=g-bedGradient;
        if(walled)if(const F asks=walls::steeper(walls::tangent(carveGuide+wallBand,surfaceAxis));any(asks>0.f)){Missing none_;V worn(0.f);(void)frame.eroded.change<true>(layer+(datum.headroom-frame.solvedRise-float(frame.valley.rise)),p,hi(footprint,F(walls::EVEN)),mid,rim,wallMid,wallRim,carveGuide+wallBand,worn,none_,ground.modern,V(0.f),layer-datum.raw);wallBand=wallBand+worn*asks;}
        layer=layer+frame.eroded.change<shading>(layer+(datum.headroom-frame.solvedRise-float(frame.valley.rise)),p,footprint,mid,rim,middleSlope,rimSlope,g,runoff,missing,ground.modern,ground.dm,layer-datum.raw,&deposit);
        if constexpr(shading){
            g=g+runoff;
            bedGradient=bedGradient+runoff;
            foldTilt=foldSlope*deposit.inherited;foldRise=foldRise*(1.f+deposit.inherited);foldWide=foldWide*(1.f+deposit.inherited);foldWorn=foldWorn*(1.f+deposit.inherited);
            rangeGradient=rangeGradient+runoff;
            divideGradient=divideGradient+runoff;
        }
    }
    if(id==0&&basin::lakeShore&&any(ground.pool.cover>0.f)){
        F kept(1.f);V tilt(0.f);
        layer=layer-basin::settle<shading>(ground.pool,(layer+(datum.headroom-frame.solvedRise-float(frame.valley.rise)))+(257.f-ground.pool.stage),      // without what only stands under the eye, as below
            frame.layers[6].origin+(rim-mid)*(1.f/float(height[6])),g,(rimSlope-middleSlope)*(1.f/float(height[6])),kept,tilt);
        if constexpr(shading){
            g=g*kept+tilt;
            bedGradient=bedGradient*kept+tilt;
            rangeGradient=rangeGradient*kept+tilt;
            divideGradient=divideGradient*kept+tilt;
        }
    }
    if(id==0&&fan::incision::drainage&&any(ground.pool.brim>257.f)){
        F reserve=hi(0.f,ground.pool.brim-257.f);
        F q=mask(sat((layer+(datum.headroom-frame.solvedRise-float(frame.valley.rise)))/hi(reserve,1.e-6f)),reserve>0);
        F scale=reserve*float(fan::incision::subsidence)*ease(q);
        layer=layer-scale*(1-ground.pool.rim);
        if constexpr(shading){
            F response=1-(1-ground.pool.rim)*(6.f*float(fan::incision::subsidence)*q*(1-q));
            V rim=ground.pool.rise*scale;
            g=g*response+rim;
            bedGradient=bedGradient*response+rim;
            rangeGradient=rangeGradient*response+rim;
            divideGradient=divideGradient*response+rim;
        }
    }
    if(id==0&&lastFold==8){
        // The older incision and subsidence have already been applied.
        layer=layer+hardBed;shoreLand=shoreLand+hardBed;
        if constexpr(shading){
            g=g+hardSlope;shoreSlope=shoreSlope+hardSlope;
            bedGradient=bedGradient+hardSlope;
        }
    }
    if(id==0&&valleys::on()){
        V tilt(0.f);
        if(shading||guided){frame.valley.add<true>(p,footprint,layer,tilt);carveGuide=carveGuide+tilt;shapeGuide=shapeGuide+tilt;}
        else frame.valley.add<false>(p,footprint,layer,tilt);
        if constexpr(shading){g=g+tilt;bedGradient=bedGradient+tilt;rangeGradient=rangeGradient+tilt;divideGradient=divideGradient+tilt;}
    }
    // Range coverage is a function of position alone. Erosion, rock
    // steps and exposed joints all read it before or after changing layer.
    const F rangeCover=tilted?solvedCover.any:F(0.f);
    if(carve&&::peri::erosion::on()){
        ::peri::erosion::View view;if(frame.projection>0.f)view={distance,distance*incidence(frame,p,distance)};
        V tilt(0.f),plain(0.f);F over=((layer-datum.low)-frame.solvedRise)-ground.pool.head; // the land here without the eye's own rise
        layer=layer+(::peri::erosion::cut<shading>(frame.gullies,p,carveGuide,surfaceAxis,footprint,view,over,rangeCover,g,tilt,walled?&plain:nullptr)-frame.gullies.own);
        if(walled)lean.land(carveGuide+wallBand,plain,surfaceAxis);
        if constexpr(shading){g=g+tilt;bedGradient=bedGradient+tilt;}
    }
    if(stepsHere||(id==0&&frame.steps.own!=0.f)){
        V tilt(0.f);::peri::rocksteps::Cliff cliff;const F height=((layer-datum.low)-frame.solvedRise)+frame.gullies.own;      // as at the eye: with the gullies, without steps and ranges
        if(stepsHere)stepsRise=::peri::rocksteps::rise(frame.steps,p,carveGuide,surfaceAxis,stepsDry,stepsSea,footprint,height,ground.pool.head,rangeCover,g,F(frame.fineOwn8)*ground.rough+F(frame.fineOwn9)+small,smallSlope,tilt,shading?&stepsScree:nullptr,walled?&cliff:nullptr);if(walled)lean.steps(cliff);layer=layer+(stepsRise-frame.steps.own);stepsTilt=tilt;
        if constexpr(shading){g=g+tilt;bedGradient=bedGradient+tilt;}
    }
    if(id==0&&ranges::enabled()&&frame.solved.count){
        V tilt(0);
        ranges::Lie<F,V> plain{V(0.f),F(0.f)};const F under=layer;frame.solved.add<shading>(p,footprint,layer,tilt,shading&&id==0?&crack:nullptr,walled?&plain:nullptr);lean.range(plain);
        if constexpr(shading)shoreRange=tilt;
        else if(any((absF(layer-datum.low)<40.f)&(absF(layer-under)>0.f))){F again=under;frame.solved.add<true>(p,footprint,again,shoreRange,nullptr);}      // the shore is laid by the slope of the land, see shoreline.hpp
        if constexpr(shading){
            g=g+tilt;
            bedGradient=bedGradient+tilt;
            rangeGradient=rangeGradient+tilt;
            divideGradient=divideGradient+tilt;
        }
    }
    if(id==0&&any(ground.pool.rim>0)){
        // The absolute altitude can exceed 8192 m. Keep the surface
        // distance to the terrestrial datum in its original relative
        // units so both sides of a shallow lake sill move together.
        F rise=hi(0,(ground.pool.stage+datum.low)+(basin::sill-layer));
        // Use the very same filtered ledge and pressure field as the
        // surrounding land. The two endpoints retain their previous
        // values. Holding the ledge fixed gives a nonnegative bed gain.
        F ledge=frame.layers[6].origin+(rim-mid)*(1.f/float(height[6]));
        F summit=mid+(frame.layers[3].origin*float(height[3])+frame.layers[4].origin*float(height[4])+
                       frame.layers[5].origin*float(height[5]));
        F t=sat(.5f+(ledge-float(basin::bankDatum))*float(basin::bankScale)+
                    (summit-float(basin::ridgeDatum))*float(basin::ridgeScale));
        F arm=1.92f*ease(t)-.96f;
        F rim0=ground.pool.rim,r=rim0,dr=1,da=0;
        for(int i=0;i<3;i++){
            F area=r*(1.f-r);
            if constexpr(shading){
                F d=1.f+arm*(1.f-2.f*r);
                dr=dr*d;da=da*d+area;
            }
            r=r+arm*area;
        }
        F q=rise*(r-rim0),s=float(basin::bankDepth)/(float(basin::bankDepth)+absF(q));
        layer=layer+rise*rim0+q*s;
        if constexpr(shading){
            F fade=1-mask(mix(rim0,r,sq(s)),rise>0);
            F strike=rise*sq(s)*da*(float(1.92*6.)*t*(1.f-t));
            V warp=(rimSlope-middleSlope)*float(basin::bankScale/height[6])+
                   middleSlope*float(basin::ridgeScale);
            // A rounded zero shoulder takes the same derivative as
            // the entirely inactive packet. Its reservoir scour term
            // above is independent of this dry-sill contribution.
            V grade=ground.pool.rise*mask(rise*mix(F(1),dr,sq(s)),rim0>0.f)+warp*strike;
            g=g*fade+grade;
            bedGradient=bedGradient*fade+grade;
            // The spill shoulder attenuates the unresolved substrate
            // as well as the resolved bed. At the dry crest the bed
            // gain is zero. Extrapolating the old variance there would
            // mix open water into the forest at the pressure boundary.
            missing.height=missing.height*sq(fade);
            missing.slope=missing.slope*sq(fade);
            unresolvedRidge=unresolvedRidge*sq(fade);
        }
    }
    // The beach comes first and the river cuts through it: the ground where a river crosses the shore belongs to the river, see river-law.hpp.
    shoreline::Made made;
    if constexpr(fixedId==0){
        const F open=mask(F(1.f),ground.pool.head<.0001f);
        if(any(open>0.f)){V tilt=g;const F gone=shoreline::worn<shading>(frame.reliefOrigin,p,surfaceAxis,layer-datum.low,shoreLand,shoreSoil,shoreGrain,ground.rough,open,shoreline::hardness(shoreNear,shoreFar),shoreHard,carveGuide-shoreBand+shoreRange,shoreSlope,shoreTilt,recentSlope,tilt,made);
            layer=layer-gone;if constexpr(shading){const auto here=absF(gone)>0.f;tilt=mask(tilt,here);g=g+tilt;
                // Stones and small humps that the waves have planed off are gone from every measure of them. bedGradient never held their slope (it ends at the band of 30 m), so it gives none back: else each stone leaves its negative, a pit with straight edges.
                bedGradient=bedGradient+tilt+(recentSlope-surfaceAxis*dot(recentSlope,surfaceAxis))*made.rolled;
                const F stay=1.f-made.rolled;standing=standing*stay;foldWide=foldWide*stay;foldWorn=foldWorn*stay;foldRise=foldRise*stay;rock=rock*stay;oldClast=oldClast*stay;}}
    }
    F submerged=0,riverDepth=0,riverRise=0,riverCut=0;
    V stream(0);
    F valleyCover=0;      // as the river tells it, the same for ray and light
    F riverWet=0,riverCover=0,margin=0,bankSpan=0,filmInset=0,sedimentLoad=0,plunge=0,jet=0,suspension=0,trunk=0,immersed=0,impulse=0,inundation=0,sorted=0;
    V issued(0.f);F filmDischarge=0.f,filmTransit=0.f;
    // A narrow optical cone at high altitude can still resolve the
    // river bed directly below. Omnidirectional horizon construction,
    // however, traverses lateral points up to hundreds of kilometres
    // from that bed. Keep its original local chart support and optical
    // taper for the distant neighbouring watersheds.
    F wallFree=walled?walls::free(frame.gullies,p,iced):F(0.f);
    F riverRange=distance;
    if(id==0&&(frame.chart.active||(hydro::trunks::atlas.data))){
        riverRange=distance*frame.catchmentScale();
        if(!frame.chart.active)riverRange=hi(10300.f,riverRange);
        if(frame.radialProfile)riverRange=hi(riverRange,len(p));
        else if(!Frame::byPixel())riverRange=hi(riverRange,distance*(1.f/19.f));
    }
    const bool regional=id==0&&hydro::trunks::atlas.data&&any((riverRange>5800.f)&(footprint<16000.f))&&
                        hydro::regional::possible(frame.chart,p,footprint);
    if(regional||(id==0&&frame.chart.active&&any((riverRange<10300.f)&(dot(p,p)>frame.chart.empty*frame.chart.empty-.0001f)))){
        // The small offset from the hydraulic datum is available
        // before rounding the absolute height to a float.
        const F receiverBed=(layer-datum.lowResidual)-datum.low;
        const bool settled=id==0&&basin::lakeShore&&any(ground.pool.flat>0.f);
        const F oldBed=settled?receiverBed+ground.pool.worn:receiverBed;
        const F blur=sq(1.5f*hi(0.f,pitch-.3f));
        auto flow=regional?hydro::regional::solve<shading>(frame.chart,p,riverRange,oldBed,banks,footprint,stepsRise,blur):
                           hydro::query<shading>(frame.chart,p,riverRange,oldBed,banks,stepsRise,blur);
        if(walled){      // the walls that the river cut are walls too: a ray asks for their slope where it can meet one
            const F deep=walls::sunk(flow.delta,walls::allowed(wallFree,flow.cover,flow.margin,F(9.f)));const auto cut=[&](const auto& q){lean.river(1.f-(q.cover-q.bedD)*deep,V(q.dx,q.dy,q.dz)*deep,q.delta,q.delta-q.datum);};
            if constexpr(shading)cut(flow);
            else if(any((flow.cover>0.f)&(deep>0.f)))cut(regional?hydro::regional::solve<true>(frame.chart,p,riverRange,oldBed,banks,footprint,stepsRise,blur):
                                                                        hydro::query<true>(frame.chart,p,riverRange,oldBed,banks,stepsRise,blur));
        }
        if(settled){
            const auto there=(ground.pool.flat>0.f)&(absF(flow.delta)>1.f/1024.f);
            F lower=basin::lowered<F>(ground.pool.flat,oldBed-ground.pool.stage,flow.delta);
            F part=sel(there,lower/sel(there,flow.delta,F(1.f)),F(1.f));
            flow.delta=sel(there,lower,flow.delta);
            if constexpr(shading){
                flow.datum=flow.datum*part;flow.db=flow.db*part;flow.bedD=flow.bedD*part;
                flow.dx=flow.dx*part;flow.dy=flow.dy*part;flow.dz=flow.dz*part;
            }
        }
        F valley=flow.cover;      // of the river in this ground, see river-law.hpp
        if(id==0&&any((flow.cover>0.f)&(ground.pool.head<.0001f))){
            V edge;const F up=dot(carveGuide,surfaceAxis),lean=sqrtF(hi(0.f,dot(carveGuide,carveGuide)-up*up));
            valley=hydro::law::settle<shading>(flow,oldBed,mask(flow.soil*frame.reliefOrigin.free(p,edge)*smooth(.42f,.24f,lean),ground.pool.head<.0001f));
        }
        // Solve hydraulic head independently from bathymetry. A local
        // dip in the lake bed must never pull a tributary uphill again.
        if(any(ground.pool.head>0)){
            F depth=(datum.low+ground.pool.head)-layer;
            // Reconstruct the head with the same substrate passed to
            // the channel solver, avoiding a second rounding of its bed.
            // Lake levels are encoded in thirds of a metre. Recover
            // the residual of the rounded packed plane before deciding
            // which side of the common 1/1024 m datum a shelf occupies.
            // Subtract the large coordinates first. Twice the packed
            // stage minus the integer level is exact by cancellation.
            F code=floorF(3.f*ground.pool.head+.5f);
            F residual=((2.f*ground.pool.head-code)+ground.pool.head)*(1.f/3.f);
            F excess=(flow.delta-(ground.pool.head-receiverBed))+residual;
            F crossing=sel(depth>0.f,hi(flow.delta-depth,excess),depth-flow.delta);
            auto joins=(ground.pool.head>0)&(crossing>0.f)&(crossing<1.f/1024.f);
            flow.delta=sel(joins,depth,flow.delta);
        }
        if constexpr(shading)riverRise=mask(flow.delta-flow.datum,flow.cover>0.f);
        layer=layer+flow.delta;riverCut=lo(flow.delta,0.f);
        dry=smooth(.5f,0.f,valley);valleyCover=flow.cover;
        // The pressure-only ray receives the same bank width and flood
        // coverage as the material ray before the mobile sand arrives.
        if constexpr(!shading){riverCover=flow.cover;margin=flow.margin;}
        if constexpr(shading){
            F fill=1;
            const auto deposits=(ground.pool.head>0)&(flow.delta>0);
            if(any(deposits)){
                F free=(layer-datum.low)-ground.pool.head;
                F fraction=mask(smooth(0.f,.84f,flow.delta-free)*smooth(.15f,.018f,free),deposits);
                F emerged=smooth(0.f,1.f/2048.f,free);
                fraction=fraction*(1.f-(1.f-flow.wet)*emerged);
                fill=1-fraction;
                submerged=flow.delta*fraction;
                // This is the solid floor only. The pressure and exposed
                // water shares still use the original moving aperture.
                if(any(submerged>1.f/1024.f)){
                    F q=sat((-free)/hi(1.f/1024.f,flow.delta-free));
                    F hydrostatic=flow.cover*(flow.delta-free);
                    F shoulder=ease(sat((flow.delta-hydrostatic)/hi(1.f/1024.f,hydrostatic)));
                    F retain=shoulder*(1.f-flow.wet)*(1.f-q*q);
                    submerged=sel(submerged>1.f/1024.f,
                        lo(submerged,flow.delta-(flow.delta-1.f/1024.f)*retain),submerged);
                }
            }
            riverDepth=flow.column;bankSpan=flow.bankSpan;filmInset=flow.filmInset;
            if(any((ground.pool.head>0.f)&(riverDepth>0.f))){
                F free=(layer-datum.low)-ground.pool.head;
                F depth=smooth(.9f,1.f,flow.wet)*riverDepth;
                F gate=ease(sat(1.f-(free-depth-.018f)/(.132f+1.5f*depth)));
                submerged=hi(submerged,mask(gate*depth,ground.pool.head>0.f));
            }
            V gradient=(V(flow.dx,flow.dy,flow.dz)+bankGradient*flow.db)*fill;
            if(stepsHere)gradient=gradient+stepsTilt*(flow.ride*(flow.cover-flow.bedD)*fill);
            // Flow coverage is a physical support. Its pressure can
            // still move over a tilted shelf when the rock does.
            F scale=1-(flow.cover-flow.bedD)*fill;
            g=g*scale+gradient;
            bedGradient=bedGradient*scale+gradient;
            // Bathymetry can differ by a few packed increments on a
            // shallow sill. The exposed head controls momentum there.
            F moving=fill;
            if(any(ground.pool.head>0)){
                F free=(layer-datum.low)-ground.pool.head;
                F head=hi(0.f,free-1.f/256.f);
                F speed2=sq(flow.fx)+sq(flow.fy)+sq(flow.fz);
                F ratio=head/(head+2.f)*sqrtF(9.81f*head/(speed2+1.e-13f));
                F transfer=sel(ratio<.75f,ratio,1.f-sq(hi(0.f,1.25f-ratio)));
                // An incoming section still carries kinetic head at
                // the waterline. The surveyed lake bed takes over
                // over the same depth as its eroded shoulder.
                if(any((riverDepth>0.f)&(ground.pool.head>0.f))){
                    F carry=sat((free-flow.delta)/(.84f+.85f*riverDepth));
                    carry=carry*carry*(3.f-2.f*carry)*smooth(0.f,.36f,riverDepth)*
                          smooth(.15f,.90f,flow.wet)*smooth(2.25f,.75f,free);
                    F wave=sqrtF(9.81f*(head+riverDepth)/(speed2+1.e-13f));
                    F supplied=sel(wave<.75f,wave,1.f-sq(hi(0.f,1.25f-wave)));
                    transfer=transfer+carry*(supplied-transfer);
                }
                moving=sel(ground.pool.head>0,transfer,fill);
            }
            stream=V(flow.fx,flow.fy,flow.fz)*moving;sedimentLoad=flow.deposit;
            suspension=flow.suspension*fill;
            trunk=flow.trunk*fill;
            immersed=flow.immersed*fill;
            impulse=flow.impulse*fill;
            inundation=flow.inundation*fill;
            sorted=flow.sorted*fill;
            // The eroded bank and soil share the same displacement.
            // Combine the signed gains before integrating the variance.
            unresolvedRidge=unresolvedRidge*sq(scale+(flow.db*fill)*(fringeScale[2]/.221f));
            riverWet=flow.wet*fill;riverCover=flow.cover*fill;margin=flow.margin;
            plunge=flow.plunge;jet=flow.jet;issued=V(flow.ox,flow.oy,flow.oz);filmDischarge=flow.filmDischarge;filmTransit=flow.filmTransit;
        }
    }
    F coral=0,islet=0,quartz=0,soaked=0;isles::Far far{};
    if(id==0&&isles::on()){
        F head=layer-datum.low;V slopes[4]={g,bedGradient,rangeGradient,divideGradient};
        isles::Reach channel;
        F rib=0;const F got=isles::raise<shading>(frame.crust.xyz,p,footprint,head,slopes,coral,&rib,nullptr,shading?&far:nullptr,&channel);islet=got*(1.f+rib);      // the part over 1: crests of the mountain
        if(any(got>0.f)){layer=sel(got>0.f,head+datum.low,layer);
            if constexpr(shading){g=slopes[0];bedGradient=slopes[1];rangeGradient=slopes[2];divideGradient=slopes[3];
                const F left=sq(1.f-got);missing.height=missing.height*left;missing.slope=missing.slope*left;}}
        if(any(got>0.f)){       // no river, lake bed or drowned channel of the old sea floor runs on through the island
            const F keep=1.f-got;dry=1.f-(1.f-dry)*keep;submerged=submerged*keep;
            riverCover=riverCover*keep+channel.cover;
            riverCut=riverCut*keep+lo(channel.cut,0.f);
            margin=sel(channel.cover>0.f,channel.margin,margin);
            if constexpr(shading){
                // All observations of the old block share the support
                // of its bed. A buried face cannot clear roots, catch
                // snow or restore its normal above the new surface.
                standing=standing*keep;foldWide=foldWide*keep;foldWorn=foldWorn*keep;
                rock=rock*keep;oldClast=oldClast*keep;trunk=trunk*keep;immersed=immersed*keep;
                riverDepth=riverDepth*keep+channel.depth;
                riverWet=riverWet*keep+channel.wet;riverRise=riverRise*keep+channel.cut;
                bankSpan=bankSpan*keep+channel.half;
                stream=stream*keep+channel.velocity;
                plunge=plunge*keep;jet=jet*keep;issued=issued*keep;filmDischarge=filmDischarge*keep+channel.volume*channel.wet;filmTransit=filmTransit*keep;
            }
        }
    }
    if constexpr(shading)if(id==0){       // the sand of open shores; none where a river lays down its mud. Shell and coral by a warm sea, quartz and bits of shell by a cool one
        const F over=layer-datum.low-riverCut-.8f*made.piled;      // by the height of the land: no wave lays sand on the bank that a river cut into it. The wind's ridges are the same sand
        if(any(((over<9.f)|(made.sand>0.f))&(over>-14.f)&(islet<.0001f))){
            const V at=V(float(frame.crust.xyz[0]),float(frame.crust.xyz[1]),float(frame.crust.xyz[2]))+p;const F lat2=sq(biosphere::latitude(at))/dot(at,at),warm=smooth(.27f,.17f,lat2);
            const F open=mask((1.f-sat(1.6f*riverCover))*smooth(-14.f,-4.f,over),(islet<.0001f)&(ground.pool.head<.0001f)),
                shell=open*warm*(made.sand+.86f*(1.f-made.share)*smooth(5.6f,3.f,over)),cool=open*(made.sand*(1.f-warm)*(.3f+.7f*smooth(-5.f,-.8f,over)));
            // Shell and quartz occupy disjoint parts of the same deposit.
            // A warm dry beach has the same extent as the ground under a root.
            coral=hi(coral,sat(shell+cool));quartz=cool/hi(shell+cool,1.e-4f);soaked=smooth(1.1f,.2f,over);
        }
    }
    if(shaped&&any((islet<.0001f)&(dry>0.f))){
        V tilt(0.f);const F free=mask(dry,islet<.0001f);
        layer=layer+free*relief::shape(frame.reliefOrigin,p,surfaceAxis,shapeGuide,footprint,layer-datum.low,ground.pool.head,shapeParent,shapeTilt,shapeHump,shapeDip,shapeSteps,g,shapeBench,1.f+deposit.inherited,frame.gullies.free(p),tilt);
        if constexpr(shading){tilt=tilt*free;g=g+tilt;bedGradient=bedGradient+tilt;}
    }
    if(walled)wallFree=mask(wallFree,islet<.0001f);
    jointbed::Relief joints;
    F stoneRelief=0.f;
    V stoneGrade(0.f);
    if(jointbed::enabled){
        F stands(1.f);
        if(tilted){
            const V up(frame.up);const F d=dot(carveGuide,up);
            F natural=jointbed::bare(sqrtF(hi(0.f,dot(carveGuide,carveGuide)-d*d)));if(any(natural>0.f))natural=natural*(1.f-frame.gullies.free(p,walls::NEAR_HOUSES,walls::FADE));      // elsewhere rock-walls.hpp breaks the rock
            stands=hi(natural,iced);
        }
        joints=jointbed::evaluate<shading>(frame.joints,id,p,V(frame.up),footprint,saved,stands);
    }
    if(id==0){
        F clearance=sat((layer-datum.low)-ground.pool.head-.25f);
        const F still=dry*(1.f-made.rolled)*(walled?walls::rests(lean,surfaceAxis,wallFree):F(1.f));F active=still*ease(clearance);      // sand that waves rolled flat has lost its small humps already
        if(jointbed::enabled){
            // Use the exposed dry fraction for each part of the transfer.
            // Hydraulic grade and all younger phases retain the old clast.
            joints.h=joints.h-chipRelief;
            if(jointbed::landForms){
                joints.h=joints.h-joints.frozen*(buriedGrain+loose);
                if(any((joints.frozen>0.f)&(slabWeight>0.f))){
                    F cover=smooth(1.475f,.21875f,footprint);
                    F retained=0.f;
                    V normal(0);
                    if(any((joints.frozen>0.f)&(cover>0.f))){
                        const Stratum& s=frame.layers[10];
                        F u=dot(V(s.axisU),p)+s.phaseX+.391f*blockParent;
                        F v=dot(V(s.axisV),p)+s.phaseY-.277f*blockParent;
                        F w=dot(V(s.axisW),p)+s.phaseZ+.197f*blockParent;
                        V n=V(frame.up)+p*1.e-7f;
                        F buried=0.f;
                        auto bank=jointbed::leeBank<shading>(u,v,w,n.x,n.y,n.z,slabHeight,buried,[&](F a,F b,F c){
                            F i=floorF(a),j=floorF(b),k=floorF(c);
                            I t=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(k),pitchZ),ivec(s.salt)));
                            F open(1.f);
                            if(clearing::plan.mask)open=1.f-clearing::removed(s.fracturePhase,a,b,c,open);
                            return jointbed::Source<F>{a-i,b-j,c-k,corner(t),corner(addi(t,ivec(pitchX))),
                                corner(addi(t,ivec(pitchY))),corner(addi(t,ivec(pitchX+pitchY))),open,t};
                        });
                        retained=cover*(bank.h+slabHeight);
                        if constexpr(shading)normal=(V(s.axisU)*bank.x+V(s.axisV)*bank.y+V(s.axisW)*bank.z+
                            parentNormal*(.391f*bank.x-.277f*bank.y+.197f*bank.z)+slabSlope*(1.f-buried))*cover;
                    }
                    joints.h=joints.h+(retained-slabHeight*slabWeight)*joints.frozen;
                    if constexpr(shading)joints.gradient=joints.gradient+(normal-slabSlope)*joints.frozen;
                }
                if constexpr(shading)joints.gradient=joints.gradient-(grainSlope-mantle)*joints.frozen;
            }
            if constexpr(shading){
                joints.gradient=joints.gradient-chipSlope;
                // Keep the pressure surface and its gradients intact.
                // The wet band returns the original flake. Inland fill
                // and mobile sand respond to different mineral depths.
                F altitude=layer-datum.low-submerged;
                F dryBank=smooth(.64f,.12f,riverCover+riverWet);
                F inland=smooth(11.33f,15.f,altitude);
                F crown=float(height[13])*joints.pebble;
                F litter=smooth(0.f,.0033f,joints.humus-crown);
                // Only sorted sand on low-gradient shores covers the foot.
                // Exposed shear faces lift the flake through the same film.
                F shore=smooth(8.13f,1.428f,altitude)*smooth(.104f,.019f,footprint);
                V dip=bedGradient-V(frame.up)*dot(bedGradient,V(frame.up));
                F apron=smooth(.49f,.081f,dot(dip,dip));
                F drift=.0065f+.0035f*sat(.5f+.45f*grain-.37f*sediment);
                F sand=smooth(0.f,.0045f,drift-(crown+.375f*joints.chip));
                F buried=dryBank*(inland*litter+shore*(apron*sand));
                rock=hi(oldClast,rock*(1.f-active)+joints.pebble*active*(1.f-buried));
            }
            loose=loose+joints.h;
            if constexpr(shading){
                mantle=mantle-joints.gradient;
                joints.gradient=joints.gradient*active+g*(still*joints.h*(6.f*clearance*(1.f-clearance)));
                joints.h=joints.h*active;
                joints.amount=joints.amount*active;
                joints.chip=joints.chip*active;
            }
        }
        // Loose material keeps its local normal about the older rock.
        // The 3.2 m sill transfer bounds its gain even for a complete
        // 1.18 m clast with both fine layers on top. Never modify pressure.
        F edge=sat(((layer-datum.low)-ground.pool.head-.25f)*(1.f/3.2f));
        F exposed=still*ease(edge),unload=exposed*deposit.release;
        if(id==0&&isles::on()&&any(islet>0.f)){      // no crust of clasts on coral sand
            const F keep=isles::retainedClasts(mask(coral,islet>0.f));loose=loose*keep;mantle=mantle*keep;joints.h=joints.h*keep;joints.gradient=joints.gradient*keep;
        }
        // Restore the bed at the mean of the three fine bands (7.53,
        // 1.85, .432 m) with the same transfer as the exposed bank.
        stoneRelief=recent*(1.f-made.rolled+deposit.inherited-unload)+active*loose;
        if constexpr(shading)stoneGrade=recentSlope*(1.f-made.rolled)+foldTilt-g;
        layer=layer+active*loose-unload*recent;
        if constexpr(shading){foldRise=foldRise+active*loose-unload*(recent-recentWide);foldWide=foldWide*(1.f-unload);foldWorn=foldWorn*(1.f-unload);standing=standing*(1.f-unload);}
        if constexpr(shading){
            // The mantle is part of the exposed bank. Coverage fades it
            // continuously into the channel and the free-surface datum.
            F gain=still*loose*(6.f*clearance*(1.f-clearance));
            F taper=recent*deposit.release*still*((6.f/3.2f)*edge*(1.f-edge));
            g=g*(1.f+gain-taper)-mantle*active-recentSlope*unload-
                deposit.gradient*(recent*exposed);
            stoneGrade=stoneGrade+g;
            dune=dune+mellow*active;
            // For residual X-aY the variance removed is a times the
            // full change plus a(1-a) times the squared correction.
            F rest=1.f-active;
            const auto& a=layersByArea.loss[11];
            const auto& b=layersByArea.loss[12];
            F h=(1.f-h11)*(a.height+rest*a.removedHeight)+(h11-h12)*(b.height+rest*b.removedHeight);
            F s=(1.f-n11)*(a.slope+rest*a.removedSlope)+(n11-n12)*(b.slope+rest*b.removedSlope);
            missing.height=hi(0.f,missing.height-active*h);
            missing.slope=hi(0.f,missing.slope-active*s)+
                          unresolvedRidge*sq(1.f-minerals::loss(11)*active);
            // Subtract only the lost transfer from the three affected
            // bands. The remaining unresolved mountain and gully power
            // stays in the integrated footprint at all distances.
            const auto& s0=spectra[0];
            F lost=unload*(1.f+deposit.inherited-.5f*unload);
            F dh=(1.f-h10)*(s0[10].heightVariance-s0[11].heightVariance)+
                 (1.f-h11)*(s0[11].heightVariance-s0[12].heightVariance)+
                 (1.f-h12)*(s0[12].heightVariance-s0[13].heightVariance);
            F ds=(1.f-n10)*(s0[10].slopeVariance-s0[11].slopeVariance)+
                 (1.f-n11)*(s0[11].slopeVariance-s0[12].slopeVariance)+
                 (1.f-n12)*(s0[12].slopeVariance-s0[13].slopeVariance);
            missing.height=hi(0.f,missing.height-lost*dh);
            missing.slope=hi(0.f,missing.slope-lost*ds);
        }
    }
    if(id==0&&jointbed::enabled){
        if(walled&&any(islet<.0001f)){
            const F over=layer-datum.low;
            wall=walls::natural<shading>(frame.gullies.xyz,p,surfaceAxis,over,lean,g,F(frame.fineOwn9-frame.fineMean9)+(small-wide),smallSlope-wideSlope,footprint,
                walls::allowed(wallFree,valleyCover,margin,over-ground.pool.head));
            layer=layer+wall.height;
            if constexpr(shading){g=g+wall.slope;bedGradient=bedGradient+wall.slope;missing.slope=missing.slope*(1.f-wall.wall)+wall.rough;}
        }
        layer=layer-datum.shift;
    }
    F desertSand=0,desertPan=0,desertRock=0;
    if(dunes::enabled(0)&&id==0&&frame.desert.possible(p)){
        V tilt(0);F sand=0,dried=0;
        const F bare=layer-frame.desert.rise;
        V under=g;if constexpr(shading)under=bedGradient-foldTilt;      // sand lies on the shape of the ground: stones and cracks under a metre wide are buried in it
        F resolved=0;const F worked=hi(riverCover,solvedCover.refined);
        dunes::bedpacket::apply<shading>(frame.desert,p,footprint,layer,tilt,sand,sel(ground.pool.head>0.f,frame.low-frame.sheetShift+ground.pool.head,F(-1.e6f)),margin,worked,under,desertPan,dried,desertRock,len(shapeGuide-surfaceAxis*dot(shapeGuide,surfaceAxis)),shoreLand,&resolved);
        // A pair at elevations +/-a shares 2H of mobile sand. Each
        // contact gets H - clamp(a,-H,H). Deep sand conceals the local
        // clast relief and its gradient, leaving broader land intact.
        const F pile=hi(0.f,layer-bare);
        if(any(pile>0.f)){
            // The same space limit applies on the receiving side. A
            // channel or exposed shoreline cannot take the surplus.
            const F z=bare+float(frame.desert.raw+frame.desert.rise);
            const F high=.43f*hi(0.f,(z-ground.pool.head)-.75f);
            const F toe=lo(high,.34f*hi(0.f,margin-1.f));
            const F flood=sat(worked);
            const F space=(high+(toe-high)*ease(flood))*(1.f-flood)*ease(sat((3800.f-z)*(1.f/1600.f)));
            const F spare=lo(pile,hi(0.f,space-pile));
            const F mobile=ease(sat(1.f-2.f*flood));
            const F hidden=lo(spare,hi(-spare,stoneRelief))*mobile;
            layer=hi(bare,layer-hidden);
            if constexpr(shading){
                const F thick=hi(0.f,layer-bare);
                const auto changed=(spare>0.f)&(mobile>0.f)&((absF(stoneRelief)>0.f)|(dot(stoneGrade,stoneGrade)>0.f));
                if(any(changed)){
                    const F fraction=ease(sat((thick-.02f)/.72f));
                    // Recover the existing derivative before coverage mixing.
                    const V gradient=mask((tilt-under)*hi(sand,.05f),sand>0.f);
                    const F sign=sel(stoneRelief<0.f,F(-1.f),F(1.f));
                    const F carried=sel(spare<pile,-sign,sign)*mobile;
                    const auto buried=absF(stoneRelief)<spare;      // a stone that stands out keeps its own faces
                    tilt=sel(changed,mix(g,under,mask(mobile,buried))+gradient*(sel(buried,F(1.f),1.f-carried)*(1.f/hi(fraction,.05f))),tilt);
                    sand=sel(changed,fraction,sand);
                }
            }
        }
        if(any(pile>0.f)&&(frame.desert.openSquare<=0.f||any(dot(p,p)>frame.desert.openSquare))){
            for(int i=0;i<int(sizeof(F)/4);++i){
                const float h=layer.v[i]-bare.v[i];
                if(!(h>0.f))continue;
                const auto clip=dunes::setback::constrain<shading>(id,frame.desert.site(p,i),h);
                if(clip.depth==h)continue;
                layer.v[i]=bare.v[i]+clip.depth;
                if constexpr(shading){
                    const float old=sand.v[i],fraction=dunes::curve((clip.depth-.02f)/.72f);
                    const float inherited=old>0.f?std::max(old,.05f)*clip.inherit:0.f;
                    const float scale=1.f/std::max(fraction,.05f);
                    auto adjust=[&](float a,float b,double slope){
                        return b+((a-b)*inherited+float(slope))*scale;
                    };
                    tilt.x.v[i]=adjust(tilt.x.v[i],under.x.v[i],clip.tilt.x);
                    tilt.y.v[i]=adjust(tilt.y.v[i],under.y.v[i],clip.tilt.y);
                    tilt.z.v[i]=adjust(tilt.z.v[i],under.z.v[i],clip.tilt.z);
                    sand.v[i]=fraction;
                    const float keep=dunes::curve(clip.depth/.2f);
                    desertPan.v[i]*=keep;
                    desertRock.v[i]*=keep;
                    resolved.v[i]*=keep;
                }
            }
        }
        if constexpr(shading){
            // A footprint can contain both an exposed interdune and
            // metres of sand. Keep contact depth and areal cover apart.
            const F footprintCover=sat(resolved)*sat((layer-bare)*5.f);
            desertSand=mix(sat(layer-bare),footprintCover,ease(sat((footprint-4.f)/32.f)));
            // Dry sand slides off ground steeper than 34 degrees, its angle of rest: walls and ledges stay rock, however deep the wind piles sand on level ground beside them.
            const F fall=len(bedGradient-surfaceAxis*dot(bedGradient,surfaceAxis)),holds=smooth(.84f,.58f,fall);
            desertSand=desertSand*holds;sand=sand*holds;
        }
        // creeks of a desert are beds of gravel: what little flows into them seeps away
        if constexpr(shading)if(any(dried>0.f)){const F keep=1.f-dried;riverWet=riverWet*keep;riverCover=riverCover*keep;riverDepth=riverDepth*keep;submerged=submerged*keep;stream=stream*keep;plunge=plunge*keep;jet=jet*keep;}
        if constexpr(shading)if(any(sand>0.f)){
            F rest=1.f-sand;
            g=mix(g,tilt,sand);bedGradient=mix(bedGradient,tilt,sand);rangeGradient=mix(rangeGradient,tilt,sand);divideGradient=mix(divideGradient,tilt,sand);
            missing.height=missing.height*rest;missing.slope=missing.slope*rest+.004f*sand;
            grain=grain*rest;fine=fine*rest;sediment=sediment*rest;crust=crust*rest;ridges=ridges*rest;vein=vein*rest;dune=dune*rest;missing.pigment=missing.pigment*rest;
            rock=rock*rest;missing.rock=missing.rock*rest;hardBed=hardBed*rest;
            riverWet=riverWet*rest;riverCover=riverCover*rest;riverDepth=riverDepth*rest;submerged=submerged*rest;stream=stream*rest;plunge=plunge*rest;jet=jet*rest;
            joints.h=joints.h*rest;joints.amount=joints.amount*rest;joints.chip=joints.chip*rest;joints.gradient=joints.gradient*rest;
        }
    }
    if(id==2||id==3)layer=layer+(capGrowth-frame.capHeight);
    const bool past=id!=2||!frame.land.only(p);       // some of these rays are on the older land
    if(id>=2&&past)frame.evolution.apply<shading>(p,frame.raw,layer,g,bedGradient,missing.height,missing.slope);
    // Metre-scale melt runs along the rock supporting the loose
    // clinker. Save its tangent slope before carving vesicles and
    // short cracks. Their normals remain in the visible surface.
    F meltGrade=-1.f;
    if constexpr(fixedId==3&&shading){
        if(frame.carved.live&&any(footprint<.313f)){
            V axis=norm(V(frame.up)+p*(1.f/frame.r));
            V tangent=g-axis*dot(g,axis);
            F slope=sqrtF(sq(len(tangent))+.71f*missing.slope);
            meltGrade=sel(footprint<.313f,slope,F(-1.f));
        }
    }
    if(id>=2&&jointbed::enabled){
        layer=layer+joints.h;
        if constexpr(shading){
            g=g+joints.gradient;
            F exposed=1.f-frame.grade.weight(p);
            joints.gradient=joints.gradient*exposed;
            joints.h=joints.h*exposed;
            joints.amount=joints.amount*exposed;
            joints.chip=joints.chip*exposed;
        }
    }
    if constexpr(fixedId==2||fixedId==3)if(past)
        frame.carved.apply<fixedId,shading>(frame.layers,p,footprint,layer,g,saved);
    if(id==2&&::peri::craters::on()&&past){
        const auto hit=::peri::craters::field(frame.crust.xyz,p,norm(V(frame.up)+p*(1.f/frame.r)),footprint);
        layer=layer+(hit.height-frame.pits);
        if constexpr(shading){g=g+hit.grad;bedGradient=bedGradient+hit.grad;vein=hit.fresh;}
    }
    if(id>=2&&ranges::enabled()&&frame.solved.count){
        V tilt(0);
        frame.solved.add<shading>(p,footprint,layer,tilt);
        if constexpr(shading){
            g=g+tilt;
            bedGradient=bedGradient+tilt;
            rangeGradient=rangeGradient+tilt;
            divideGradient=divideGradient+tilt;
        }
    }
    if constexpr(fixedId==2){
        F kept,fresh;frame.land.join<shading>(p,norm(V(frame.up)+p*(1.f/frame.r)),footprint,layer,g,bedGradient,missing.height,missing.slope,kept,fresh);
        if constexpr(shading){          // what the older bands say of their own craters and faults ends with them
            vein=vein*kept+fresh;crust=crust*kept;ridges=ridges*kept;rock=rock*kept;residual=residual*kept;missing.vein=missing.vein*kept;missing.rock=missing.rock*kept;
            joints.h=joints.h*kept;joints.amount=joints.amount*kept;joints.chip=joints.chip*kept;joints.gradient=joints.gradient*kept;
        }
    }
    if constexpr(fixedId==3)frame.melt.join<shading>(p,footprint,layer,g,bedGradient,[&](F kept){      // level melt has none of the forms of the ground it covers
        if constexpr(shading){
            vein=vein*kept;crust=crust*kept;ridges=ridges*kept;residual=residual*kept;dune=dune*kept;fine=fine*kept;grain=grain*kept;
            missing.height=missing.height*sq(kept);missing.slope=missing.slope*sq(kept);missing.vein=missing.vein*kept;missing.rock=missing.rock*kept;
            joints.h=joints.h*kept;joints.amount=joints.amount*kept;joints.chip=joints.chip*kept;joints.gradient=joints.gradient*kept;
        }
    });
    if constexpr(fixedId==4){
        F kept;V what;frame.ice.join<shading>(p,norm(V(frame.up)+p*(1.f/frame.r)),footprint,layer,g,bedGradient,missing.height,missing.slope,kept,what);
        if constexpr(shading){
            divideGradient=what;rangeGradient=rangeGradient*kept;crust=crust*kept;ridges=ridges*kept;rock=rock*kept;sediment=sediment*kept;vein=vein*kept;dune=dune*kept;residual=residual*kept;
            missing.vein=missing.vein*kept;missing.rock=missing.rock*kept;missing.pigment=missing.pigment*kept;separation=separation*kept;separationSlope=separationSlope*kept;
            joints.h=joints.h*kept;joints.amount=joints.amount*kept;joints.chip=joints.chip*kept;joints.gradient=joints.gradient*kept;
        }
    }
    if(id>=2)frame.grade.apply<shading>(p,frame.level,layer,rubble,rubbleSlope,g,bedGradient,missing.height,missing.slope);
    if constexpr(fixedId==3||fixedId==4)if(dunes::enabled(fixedId)&&frame.desert.possible(p)){
        V tilt(0);F sand=0,dried=0;const F bare=layer-frame.desert.rise;
        frame.desert.add<shading>(p,footprint,layer,tilt,sand,F(-1.e6f),F(1.e6f),F(0.f),g,desertPan,dried,desertRock,F(0.f),F(0.f));
        if constexpr(shading)desertSand=layer-bare;
        if constexpr(shading)if(any(sand>0.f)){
            const F rest=1.f-sand;g=mix(g,tilt,sand);bedGradient=mix(bedGradient,tilt,sand);
            missing.height=missing.height*rest;missing.slope=missing.slope*rest+.004f*sand;missing.vein=missing.vein*rest;missing.pigment=missing.pigment*rest;
            grain=grain*rest;fine=fine*rest;sediment=sediment*rest;crust=crust*rest;ridges=ridges*rest;vein=vein*rest;dune=dune*rest;rock=rock*rest;missing.rock=missing.rock*rest;
            joints.h=joints.h*rest;joints.amount=joints.amount*rest;joints.chip=joints.chip*rest;joints.gradient=joints.gradient*rest;
        }
    }
    if constexpr(fixedId==0){
        layer=layer+frame.sheetShift;
        if(any(known.inside>0.f)){
            const F w=known.inside,rest=1.f-w;layer=layer*rest+knownGround*w;ground.pool.head=sel(w>.5f,sel(river.flows(knownLake),river.level,knownLake),ground.pool.head*rest);
            submerged=submerged*rest;
            if constexpr(shading){
                g=mix(g,knownSlope,w);bedGradient=mix(bedGradient,knownSlope,w);rangeGradient=mix(rangeGradient,knownSlope,w);divideGradient=mix(divideGradient,knownSlope,w);
                missing.height=missing.height*rest;missing.slope=missing.slope*rest+knownRough*w;wall.wall=wall.wall*rest+knownWall.wall*w;wall.talus=wall.talus*rest+knownWall.talus*w;wall.bed=mix(wall.bed,knownWall.bed,w);wall.pit=mix(wall.pit,knownWall.pit,w);wall.rubble=mix(wall.rubble,knownWall.rubble,w);missing.vein=missing.vein*rest;missing.pigment=missing.pigment*rest;missing.rock=missing.rock*rest;
                rock=rock*rest;grain=grain*rest;crust=crust*rest;ridges=ridges*rest;dune=dune*rest;vein=vein*rest;sediment=sediment*rest;fine=fine*rest;residual=residual*rest;
                stream=stream*rest;riverWet=riverWet*rest;riverCover=riverCover*rest;riverDepth=riverDepth*rest;plunge=plunge*rest;jet=jet*rest;
                hardBed=hardBed*rest;separation=separation*rest;separationSlope=separationSlope*rest;stepsRise=stepsRise*rest;stepsScree=stepsScree*rest;crack=crack*rest;
                joints.h=joints.h*rest;joints.gradient=joints.gradient*rest;joints.amount=joints.amount*rest;joints.chip=joints.chip*rest;
                desertSand=desertSand*rest+knownDune*w;desertPan=desertPan*rest;desertRock=desertRock*rest;foldRise=foldRise*rest;foldTilt=foldTilt*rest;foldWide=foldWide*rest;foldWorn=foldWorn*rest;standing=standing*rest;hollow=hollow*rest;coral=coral*rest+knownSand*w;
            }
        }
    }
    F h=lo(hi(layer,frame.low+ground.pool.head),frame.high);
    if constexpr(shading)if(wallRock()){
        // Stain belongs to a volume of rock. The height carries only its
        // trace on the map, which repeats down a wall. Read the same bands
        // at the exposed point of the solid, by the inclination of the face.
        V axis=id==0?surfaceAxis:norm(V(frame.up)+p*(1.f/frame.r));
        V fall=g-axis*dot(g,axis);
        F wall=smooth(.8f,1.6f,len(fall));
        if(any(wall>0.f)){
            V solid=p+axis*(layer-frame.low);
            for(int k=4;k<stains;k++){
                const Stratum& s=frame.layers[k];
                if(s.kind==3||s.kind==4||(fixedId!=0&&s.kind>=9&&s.kind<15)||s.wavelengthMeters<1.f||!any(stainBand[k]>0.f))continue;
                F origin=-frame.layers[k-1].origin,now;
                if(id==0&&s.kind==5&&any(ground.modern>0)){
                    F u=dot(V(s.axisU),solid)+s.phaseX+.391f*origin;
                    F v=dot(V(s.axisV),solid)+s.phaseY-.277f*origin;
                    F w=dot(V(s.axisW),solid)+s.phaseZ+.197f*origin;
                    F i=floorF(u),j=floorF(v),m=floorF(w);
                    I seed=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(m),pitchZ),ivec(s.salt)));
                    now=arete::crest<false>(seed,u-i,v-j,w-m,false).tint;
                }else now=sample<false,false,fixedId==0,false,fixedId>(s,solid,origin,footprint).tint;
                F old=stainAt[k],part=wall*stainBand[k],change=(now-old)*part;
                fine=fine+((now*now-old*old)*2.71f+(now-old)*.51f)*(part*minerals::age(k));
                sediment=sediment+change*minerals::sedimentWeight(k);
                grain=grain+change*minerals::grainWeight(k);
            }
        }
    }
    rock=rock+(1-rock)*missing.rock;
    if constexpr(!shading)return Bed{layer,h,ground.pool.head};
    else {Surface out{g,layer-submerged,h,rock,grain,crust,ridges,dune,vein,sediment,fine,
            missing.height,missing.slope,missing.pigment,missing.vein,missing.spread,bedGradient,rangeGradient,divideGradient,stream,riverWet,riverCover,margin,sedimentLoad,residual,plunge,jet,ground.pool.head,issued,0.f,suspension,trunk,immersed,impulse,inundation,sorted,riverDepth,filmDischarge,filmTransit,riverRise,hardBed,separation,separationSlope,joints.h,joints.gradient,joints.amount,meltGrade,joints.chip,bankSpan,desertSand,desertPan,desertRock,foldRise,foldTilt};out.filmInset=filmInset;out.carved=riverCut;out.wall=wall;out.coral=coral;out.washed=sel(knownSand>0.f,F(1.f),quartz);out.seaWet=sel(knownSand>0.f,knownWet,soaked);out.surveyed=known.inside;out.strand=made.inland;out.coast=made.share;out.bank=river.bank;out.foldWide=foldWide;out.foldWorn=foldWorn;out.standing=standing;out.hollow=hollow;out.islet=islet;out.far=far;out.stepped=stepsRise;out.scree=stepsScree;out.crack=crack;out.snow=knownSnow;if(isles::on()){out.rock=out.rock*(1.f-.96f*coral);const F calm_=1.f-.7f*sat(islet);out.vein=out.vein*calm_;out.crust=out.crust*calm_;out.dune=out.dune*calm_;}return out;}
}
#else
;
#endif
template<int id> void pressurePair(
        const Frame& frame,const PressureRay& a,const PressureRay& b,F& x,F& y)
#ifdef PART_BED
{
    PressurePrefix l,r;
    if(!(id==2&&frame.land.only(a.p)&&frame.land.only(b.p))&&!(id==4&&frame.ice.only(a.p)&&frame.ice.only(b.p)))pressurePrefix<id>(frame,a,b,l,r);
    x=planetSurface<false,id,true,true>(frame,a.p,a.range,a.foot,1,&l).bed;
    y=planetSurface<false,id,true,true>(frame,b.p,b.range,b.foot,1,&r).bed;
}
#else
;
#endif
template<bool shading>
inline auto evaluate(const Frame& frame,V p,F distance,F footprint,F oblique=1){
    if(frame.id==0)return planetSurface<shading,0>(frame,p,distance,footprint,oblique);
    if(frame.id==2)return planetSurface<shading,2>(frame,p,distance,footprint,oblique);
    if(frame.id==3)return planetSurface<shading,3>(frame,p,distance,footprint,oblique);
    if(frame.id==4)return planetSurface<shading,4>(frame,p,distance,footprint,oblique);
    return planetSurface<shading,-1>(frame,p,distance,footprint,oblique);
}
#ifdef PART_FRAME
// A pit stands over a vent, in the middle of its shield: found by undoing the bend of the ground's own lattice.
const lakes::Pit* lakes::pit(int layer,int i,int j,int m){
    const double R=planets[3][0]*1.e6,w=wavelength[layer];const uint32_t hash=uint32_t(i)*pitchX+uint32_t(j)*pitchY+uint32_t(m)*pitchZ+uint32_t(int(planets[3][3])+layer*231)*0x29184e6du;
    if(types[3][layer]!=13||dice(hash+0x51u)>(layer==2?.17f:.15f))return nullptr;
    const double ex=i+.5+.132*corner(hash),ey=j+.5+.132*corner(hash+pitchX),ez=m+.5+.132*corner(hash+pitchY);
    if(std::abs(std::sqrt(ex*ex+ey*ey+ez*ez)-R/w)>.15)return nullptr;
    struct Slot {int i=0,j=0,m=0,layer=-1;bool open=false;Pit pit;};
    static thread_local auto near=std::make_unique<Slot[]>(1024);const auto known=[&](const Slot& s){return s.layer==layer&&s.i==i&&s.j==j&&s.m==m;};
    Slot& own=near[(hash*0x7feb352du)>>22];if(known(own))return own.open?&own.pit:nullptr;
    // One thread finds a pit for all.
    static auto all=std::make_unique<Slot[]>(8192);static std::array<std::mutex,64> gate;static thread_local auto site=std::make_unique<Frame>();
    const uint32_t at=(hash*0x7feb352du)>>19;const std::lock_guard<std::mutex> hold(gate[at&63]);Slot& s=all[at];
    if(known(s)){own=s;return own.open?&own.pit:nullptr;}
    s.i=i;s.j=j;s.m=m;s.layer=layer;s.open=false;digging()=true;
    const auto& b=basis[layer];double a=ex,h=ey,c=ez,n[3];
    const auto place=[&]{const double f=1./std::sqrt(a*a+h*h+c*c);for(int d=0;d<3;d++)n[d]=(a*b[d]+h*b[3+d]+c*b[6+d])*f;};place();
    for(int step=0;step<4;step++){
        site->init(3,n[0],n[1],n[2]);if(step==3)break;
        const double bend=.075*site->layers[layer-1].origin;a=ex-.391*bend;h=ey+.277*bend;c=ez-.197*bend;place();
    }
    Pit& p=s.pit;p.heat=site->layers[layer].originTint;p.key=hash;
    if(p.heat>.45f){
        const float r=dice(hash+0x52u),q=dice(hash+0x53u),turn=6.2831853f*dice(hash+0x54u);const bool great=layer==2;
        p.radius=great?330.f+750.f*r*r:28.f+62.f*r;const double deep=great?70.+.09*p.radius+60.*q:18.+30.*q,middle=site->scalarHeight*1.e6;
        for(int d=0;d<3;d++)p.at[d]=n[d]*R;
        // Never fuller than the lowest point round it lets it be.
        const double k=1./std::sqrt(n[0]*n[0]+n[2]*n[2]),e[3]={n[2]*k,0,-n[0]*k},o[3]={-n[1]*n[0]*k,1./k,-n[1]*n[2]*k};double least=1.e9,mean=0.;
        for(int d=0;d<12;d++){const double t=.5235987755983*d,x=1.7*p.radius*std::cos(t),y=1.7*p.radius*std::sin(t);site->init(3,n[0]*R+e[0]*x+o[0]*y,n[1]*R+e[1]*x+o[1]*y,n[2]*R+e[2]*x+o[2]*y);const double z=site->scalarHeight*1.e6;least=std::min(least,z);mean+=z*(1./12);}
        p.level=std::min(middle-deep,least-.4*deep);p.wall=std::clamp(float(.52*(mean-p.level)),.16f*p.radius,1.1f*p.radius);
        p.lobe[0][0]=p.lobe[0][1]=0.f;p.lobe[0][2]=.80f*p.radius;
        for(int d=1;d<3;d++){const float t=turn+(d==1?0.f:1.7f+1.9f*q),far=(.38f+.16f*dice(hash+0x60u+d))*p.radius;p.lobe[d][0]=far*std::cos(t);p.lobe[d][1]=far*std::sin(t);p.lobe[d][2]=(.50f+.14f*dice(hash+0x70u+d))*p.radius;}
        const float drift=6.2831853f*dice(hash+0x55u);p.way[0]=std::cos(drift);p.way[1]=std::sin(drift);s.open=true;
    }
    digging()=false;own=s;return own.open?&own.pit:nullptr;
}
const lakes::Pit* lakes::reaching(double x,double y,double z){
    for(int layer:BANDS){
        // The bend of the lattice is less than a twentieth of a cell and a pit stands far from the edges of its own.
        const auto& b=basis[layer];const double w=wavelength[layer];
        for(int turn=0;turn<27;turn++){
            const double e[3]={.05*(turn%3-1),.05*(turn/3%3-1),.05*(turn/9-1)};int at[3];bool first=true;
            for(int d=0;d<3;d++){const double q=(x*b[3*d]+y*b[3*d+1]+z*b[3*d+2])/w;at[d]=int(std::floor(q+e[d]));first=first&&(e[d]==0.||at[d]!=int(std::floor(q)));}
            if(!first)continue;
            if(const Pit* p=pit(layer,at[0],at[1],at[2])){const double a=p->at[0]-x,h=p->at[1]-y,c=p->at[2]-z,far=1.45*p->radius+p->wall;if(a*a+h*h+c*c<far*far)return p;}
        }
    }
    return nullptr;
}
bool lakes::inside(double x,double y,double z){
    const double k=planets[3][0]*1.e6/std::sqrt(x*x+y*y+z*z);x*=k;y*=k;z*=k;
    const Pit* p=reaching(x,y,z);if(!p)return false;
    static thread_local auto one=std::make_unique<Field>();one->count=0;one->add(p,x,y,z);one->close();
    return !any(one->ground(V(0.f))>.5f);
}
#endif
} // namespace peri::geo
