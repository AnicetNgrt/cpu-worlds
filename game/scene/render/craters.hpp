#pragma once
#include "parts.hpp"
// Included after erosion.hpp. PERI_CRATERS=1: impacts of every size on a
// body without air. Few large ones, many small ones, old ones worn flat,
// young ones deep with a raised rim. Fixed to the planet; one smaller than
// a pixel fades to the mean ground. Cities keep their level: their ground is
// laid after this.
namespace peri::craters {
inline bool on(){static const bool v=[]{const char* q="1";return q&&*q=='1';}();return v;}
constexpr int SIZES=7;
constexpr float CELL[SIZES]={17000.f,6400.f,2400.f,900.f,340.f,128.f,48.f};
struct Hit {F height=F(0.f),fresh=F(0.f);V grad=V(0.f);};
// Local Cinder kernel for the .99 x86-64-v4 receiver. All terrain outputs keep their original order.
namespace impact99 {
// GCC-13 emits 0x7fffffff for the overflowing signed octave salt; pin the emitted value.
constexpr unsigned A=0x1f123bb5u,B=0x5a3b9c71u,D=0x2c8f1d49u,salt=0x7fffffffu;
#define PERI_IMPACT_INLINE inline __attribute__((always_inline))
PERI_IMPACT_INLINE float lane0(F v){return _mm_cvtss_f32(_mm512_castps512_ps128(v.v));}
PERI_IMPACT_INLINE unsigned word0(I x){return unsigned(_mm_cvtsi128_si32(_mm512_castsi512_si128(x)));}
PERI_IMPACT_INLINE F roll(I& h){
    h=muli(addi(h,shr(h,15)),0x5bd1e995);
    h=muli(addi(h,shr(h,13)),0x2545f491);
    return toF(shr(h,12))*(1.f/1048575.f);
}
PERI_IMPACT_INLINE void impact(Hit& o,F seen,const V& n,float metres,F dx,F dy,F dz,F r,F age){
    F off=dx*n.x+dy*n.y+dz*n.z;
    F tx=dx-n.x*off,ty=dy-n.y*off,tz=dz-n.z*off;
    F q2=tx*tx+ty*ty+tz*tz+1.e-9f;
    // A conservative squared support test. Repeat the two original comparisons on every survivor.
    if(!any((absF(off)<.50001f)&(q2<sq(r*1.7501f))))return;
    F q=sqrtF(q2),x=q/r,there=smooth(.5f,.40f,absF(off))*seen;
    if(!any((there>0.f)&(x<1.75f)))return;
    F deep=.05f+.23f*sq(age),rim=.012f+.055f*sq(age);
    F inside=x*x*(1.f+.25f*(1.f-x*x)),outer=sat((1.75f-x)*(1.f/.75f)),skirt=outer*outer*outer;
    F v=sel(x<1.f,(deep+rim)*inside-deep,rim*skirt);
    F dv=sel(x<1.f,(deep+rim)*(2.5f*x-x*x*x),rim*-4.f*outer*outer);
    F scale=r*metres*there;
    // Falling blocks and small impacts have rounded the rims of the old ones. Only the light sees it: the height stays.
    dv=dv*ease(sat(absF(x-1.f)/(.06f+.85f*(1.f-age))));
    v=mask(v,x<1.75f);dv=mask(dv,x<1.75f);
    o.height=o.height+v*scale;
    F weight=dv*there/q;
    o.grad.x=o.grad.x+tx*weight;o.grad.y=o.grad.y+ty*weight;o.grad.z=o.grad.z+tz*weight;
    // Clean dust lies on the few young ones only, most of it on the rim.
    o.fresh=hi(o.fresh,there*sq(smooth(.86f,1.f,age))*smooth(1.75f,1.f,x)*(.45f+.55f*smooth(.45f,0.f,absF(x-1.f))));
}
// Corner identities depend only on the integer seed. Cache the eight independent tuples at once.
struct Corners {
    __m256 ax,ay,az,r,age;
    unsigned key;
    bool valid;
    PERI_IMPACT_INLINE __m256 draw(__m256i& h){
        h=_mm256_mullo_epi32(_mm256_add_epi32(h,_mm256_srli_epi32(h,15)),_mm256_set1_epi32(0x5bd1e995));
        h=_mm256_mullo_epi32(_mm256_add_epi32(h,_mm256_srli_epi32(h,13)),_mm256_set1_epi32(0x2545f491));
        return _mm256_cvtepi32_ps(_mm256_srli_epi32(h,12))*_mm256_set1_ps(1.f/1048575.f);
    }
    void fill(unsigned k){
        __m256i h=_mm256_add_epi32(_mm256_set1_epi32(int(k)),_mm256_setr_epi32(0,A,B,A+B,D,A+D,B+D,A+B+D));
        __m256 half=_mm256_set1_ps(.5f),stride=_mm256_set1_ps(.36f);
        ax=(draw(h)-half)*stride;ay=(draw(h)-half)*stride;az=(draw(h)-half)*stride;
        __m256 v=draw(h);
        r=_mm256_set1_ps(.13f)+_mm256_set1_ps(.29f)*v*v;
        age=draw(h);key=k;valid=true;
    }
    PERI_IMPACT_INLINE unsigned candidates(float px,float py,float pz,const V& n,float slack)const{
        const __m256 x=(_mm256_set1_ps(px)-_mm256_setr_ps(0,1,0,1,0,1,0,1))-ax;
        const __m256 y=(_mm256_set1_ps(py)-_mm256_setr_ps(0,0,1,1,0,0,1,1))-ay;
        const __m256 z=(_mm256_set1_ps(pz)-_mm256_setr_ps(0,0,0,0,1,1,1,1))-az;
        const __m256 nx=_mm256_set1_ps(lane0(n.x)),ny=_mm256_set1_ps(lane0(n.y)),nz=_mm256_set1_ps(lane0(n.z));
        const __m256 h=x*nx+y*ny+z*nz;
        const __m256 tx=x-nx*h,ty=y-ny*h,tz=z-nz*h;
        const __m256 outer=r*_mm256_set1_ps(1.75f)+_mm256_set1_ps(slack);
        return _mm256_movemask_ps(_mm256_and_ps(
            _mm256_cmp_ps(tx*tx+ty*ty+tz*tz,outer*outer,_CMP_LE_OQ),
            _mm256_cmp_ps(_mm256_andnot_ps(_mm256_set1_ps(-0.f),h),_mm256_set1_ps(.5f+slack),_CMP_LE_OQ)));
    }
};
struct Band {float inv,x,y,z;unsigned base;Corners corners;};
// Eye and scalar phases are immutable for this call. No adjacent camera borrows sampled heights.
struct Grid {
    double eye[3];Band bands[SIZES];bool valid;
    __attribute__((noinline)) void setup(const double* xyz){
        for(int i=0;i<3;i++)eye[i]=xyz[i];
        for(int s=0;s<SIZES;s++){
            const float m=CELL[s];
            auto& g=bands[s];g.inv=1.f/m;
            unsigned a[3];float b[3];
            for(int j=0;j<3;j++){
                const double at=xyz[j]/m-.5,whole=std::floor(at);
                a[j]=unsigned(int64_t(whole)&0xfffffff);b[j]=float(at-whole);
            }
            g.x=b[0];g.y=b[1];g.z=b[2];g.base=a[0]*A+a[1]*B+a[2]*D+salt;
        }
        valid=true;
    }
};
// Place two full groups of eight corners into one AVX-512 register.
PERI_IMPACT_INLINE I twin(I first,I last){
    I delta=_mm512_setr_epi32(0,A,B,A+B,D,A+D,B+D,A+B+D,0,A,B,A+B,D,A+D,B+D,A+B+D);
    return addi(_mm512_mask_blend_epi32(0xff00,first,last),delta);
}
inline __attribute__((noinline)) void scatter(Hit& o,F seen,const V& n,float m,F x,F y,F z,I keys){
    for(int c=0;c<8;c++){
        int a=c&1,b=c>>1&1,e=c>>2;
        I h=addi(keys,ivec(int(a*A+b*B+e*D)));
        F s0=roll(h),s1=roll(h),s2=roll(h),s3=roll(h),age=roll(h);
        impact(o,seen,n,m,x-float(a)-(s0-.5f)*.36f,y-float(b)-(s1-.5f)*.36f,z-float(e)-(s2-.5f)*.36f,
               .13f+.29f*s3*s3,age);
    }
}
// This slower path gets a nonzero outside mask. Keep up to four groups, otherwise hash every lane.
inline __attribute__((noinline)) void spread(Hit& o,F seen,const V& n,float m,F x,F y,F z,I keys){
    I first=_mm512_permutexvar_epi32(ivec(0),keys),last=_mm512_permutexvar_epi32(ivec(15),keys);
    Mask hiKeys=_mm512_cmpneq_epi32_mask(keys,first);
    Mask outside=hiKeys&_mm512_cmpneq_epi32_mask(keys,last);
    I pick=_mm512_maskz_set1_epi32(hiKeys,8);
    I h=twin(first,last);
    I second=_mm512_permutexvar_epi32(ivec(__builtin_ctz(outside)),keys);
    I third=_mm512_permutexvar_epi32(ivec(31-__builtin_clz(outside)),keys);
    Mask latter=outside&_mm512_cmpneq_epi32_mask(keys,second);
    if(any(latter&_mm512_cmpneq_epi32_mask(keys,third))){
        scatter(o,seen,n,m,x,y,z,keys);return;
    }
    pick=_mm512_mask_set1_epi32(pick,outside,16);
    pick=_mm512_mask_set1_epi32(pick,latter,24);
    I j=twin(second,third);
    F a=roll(h),p=roll(j),b=roll(h),q=roll(j),e=roll(h),t=roll(j),r=roll(h),u=roll(j),age=roll(h),old=roll(j);
    F xa=(a-.5f)*.36f,ya=(b-.5f)*.36f,za=(e-.5f)*.36f,ra=.13f+.29f*r*r;
    F xb=(p-.5f)*.36f,yb=(q-.5f)*.36f,zb=(t-.5f)*.36f,rb=.13f+.29f*u*u;
    for(int c=0;c<8;++c){
        I k=addi(pick,ivec(c));
        F dx=x-float(c&1)-F(_mm512_permutex2var_ps(xa.v,k,xb.v));
        F dy=y-float(c>>1&1)-F(_mm512_permutex2var_ps(ya.v,k,yb.v));
        F dz=z-float(c>>2)-F(_mm512_permutex2var_ps(za.v,k,zb.v));
        impact(o,seen,n,m,dx,dy,dz,_mm512_permutex2var_ps(ra.v,k,rb.v),_mm512_permutex2var_ps(age.v,k,old.v));
    }
}
// The first and last seeds are a proposal. Explicitly classify every lane before using it.
PERI_IMPACT_INLINE void grouped(Hit& o,F seen,const V& n,float m,F x,F y,F z,I keys){
    I first=_mm512_permutexvar_epi32(ivec(0),keys),last=_mm512_permutexvar_epi32(ivec(15),keys);
    Mask hiKeys=_mm512_cmpneq_epi32_mask(keys,first);
    Mask outside=hiKeys&_mm512_cmpneq_epi32_mask(keys,last);
    I pick=_mm512_maskz_set1_epi32(hiKeys,8);
    I h=twin(first,last);
    if(!any(outside)){
        F a=roll(h),b=roll(h),e=roll(h),r=roll(h),age=roll(h);
        F xa=(a-.5f)*.36f,ya=(b-.5f)*.36f,za=(e-.5f)*.36f,ra=.13f+.29f*r*r;
        for(int c=0;c<8;++c){
            I k=addi(pick,ivec(c));
            F dx=x-float(c&1)-F(_mm512_permutexvar_ps(k,xa.v));
            F dy=y-float(c>>1&1)-F(_mm512_permutexvar_ps(k,ya.v));
            F dz=z-float(c>>2)-F(_mm512_permutexvar_ps(k,za.v));
            impact(o,seen,n,m,dx,dy,dz,_mm512_permutexvar_ps(k,ra.v),_mm512_permutexvar_ps(k,age.v));
        }
        return;
    }
    spread(o,seen,n,m,x,y,z,keys);
}
IN_FRAME Hit evaluate(const double* xyz,const V& p,const V& n,F footprint,int sizes)
#ifdef PART_FRAME
{
    static thread_local Grid grid{};
    if(!grid.valid||grid.eye[0]!=xyz[0]||grid.eye[1]!=xyz[1]||grid.eye[2]!=xyz[2])grid.setup(xyz);
    Hit o;
    F span=hi(absF(p.x-lane0(p.x)),hi(absF(p.y-lane0(p.y)),absF(p.z-lane0(p.z))));
    F tilt=hi(absF(n.x-lane0(n.x)),hi(absF(n.y-lane0(n.y)),absF(n.z-lane0(n.z))));
    const float reach=_mm512_reduce_max_ps(span.v)+1.25f;
    const float angle=8.f*_mm512_reduce_max_ps(tilt.v)+.0001f;
    F norm2=n.x*n.x+n.y*n.y+n.z*n.z;
    bool sure=all((norm2>.98f)&(norm2<1.02f)&(hi(absF(p.x),hi(absF(p.y),absF(p.z)))<4194304.f));
    for(int s=0;s<sizes;s++){
        const float m=CELL[s];F seen=smooth(m*.22f,m*.06f,footprint);
        if(!any(seen>0.f))continue;
        auto& g=grid.bands[s];
        F px=p.x*g.inv+g.x,py=p.y*g.inv+g.y,pz=p.z*g.inv+g.z;
        F i=floorF(px),j=floorF(py),k=floorF(pz);
        F x=px-i,y=py-j,z=pz-k;
        I keys=addi(addi(muli(toI(i),A),muli(toI(j),B)),addi(muli(toI(k),D),ivec(int(g.base))));
        // The position bound needs one lattice cell. Equal hashes would not certify this.
        if(sure&&all(_mm512_cmpeq_ps_mask(i.v,_mm512_set1_ps(lane0(i)))&
                     _mm512_cmpeq_ps_mask(j.v,_mm512_set1_ps(lane0(j)))&
                     _mm512_cmpeq_ps_mask(k.v,_mm512_set1_ps(lane0(k))))){
            auto& q=g.corners;
            unsigned seed=word0(keys);
            if(!q.valid||q.key!=seed)q.fill(seed);
            float slack=1.8f*reach*g.inv+angle;
            unsigned todo=q.candidates(lane0(x),lane0(y),lane0(z),n,slack);
            for(;todo;todo&=todo-1){
                const int c=__builtin_ctz(todo);
                F dx=x-float(c&1)-F(q.ax[c]),dy=y-float(c>>1&1)-F(q.ay[c]),dz=z-float(c>>2)-F(q.az[c]);
                impact(o,seen,n,m,dx,dy,dz,F(q.r[c]),F(q.age[c]));
            }
        }else grouped(o,seen,n,m,x,y,z,keys);
    }
    return o;
}
#else
;
#endif
#undef PERI_IMPACT_INLINE
} // namespace impact99
// sizes: only this many of them, the largest first.
inline Hit field(const double* xyz,V p,V n,F footprint,int sizes=SIZES){return impact99::evaluate(xyz,p,n,footprint,sizes);}
}
