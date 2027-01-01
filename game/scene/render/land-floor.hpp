#pragma once
#include "parts.hpp"
// PERI_LAND_FLOOR=1: the colour of the light from below, see put-landfloor.py. Points of a cube grid on the planet, 16384 to a side (about 1 km), blended between the four around a place.
// Included inside namespace peri::geo, as terrestrial.hpp before it.
namespace landFloor {
constexpr int side=16384,lanes=int(sizeof(F)/sizeof(float));
template<class B>inline V sel3(B b,V p,V q){return V(sel(b,p.x,q.x),sel(b,p.y,q.y),sel(b,p.z,q.z));}
inline V at(V n,V fixed,F& air){       // for the points themselves: the land's colour at the fixed brightness
    const auto c=terrestrial::sample(n);const V leaf=c.foliage*c.foliage;V q=foliage::positive(mix(terrestrial::floorPower(c),leaf,sat(c.crowns)));
    // Only the snow sitting on a living canopy can change this
    // tint during the year. No new sample is needed anywhere else.
    air=sel((c.white>0.f)&(c.crowns>0.f)&(c.elevation>0.f),air,F(-2.f));
    q=sel3(c.elevation>0.f,q,V(.076f,.096f,.106f));
    const auto weight=[](V v){return v.x*.2126f+v.y*.7152f+v.z*.0722f;};const F y=weight(q);const auto good=y>1.e-5f;const V to=q*(weight(fixed)/hi(1.e-5f,y)),out(sel(good,to.x,fixed.x),sel(good,to.y,fixed.y),sel(good,to.z,fixed.z));
    return out;
}
struct Kept {
    int64_t name=-1;
    float c[3],air=-2.f;      // in the original alignment padding
    bool has(int64_t id,float now)const{return name==id&&(air==now||air== -2.f);}
};
IN_FRAME V colour(V n,V fixed)
#ifdef PART_FRAME
{
    const float now=landplants::yearly(landplants::date.load(std::memory_order_relaxed));
    static thread_local std::vector<Kept> kept(1<<14);int64_t name[4][lanes];float part[4][lanes],c[4][lanes][3];int ask[4*lanes],asks=0;
#ifdef __AVX512F__
    // Retain the scalar face convention (first axis wins ties) and
    // both double divisions. The lower corner fits in 14+14+3 bits.
    alignas(64) int address[lanes];
    F u,v;
    for(int first=0;first<lanes;first+=8){
        using D=__m512d;
        auto half=[&](F value){
            __m256 q;
            std::memcpy(&q,reinterpret_cast<const char*>(&value.v)+first*sizeof(float),sizeof(q));
            return _mm512_cvtps_pd(q);
        };
        D x=half(n.x),y=half(n.y),z=half(n.z);
        D ax=_mm512_abs_pd(x),ay=_mm512_abs_pd(y),az=_mm512_abs_pd(z);
        auto b=_mm512_cmp_pd_mask(ay,ax,_CMP_GT_OQ);
        D size=_mm512_mask_blend_pd(b,ax,ay);
        auto c=_mm512_cmp_pd_mask(az,size,_CMP_GT_OQ);
        size=_mm512_mask_blend_pd(c,size,az);
        auto pick=[&](D x,D y,D z){return _mm512_mask_blend_pd(c,_mm512_mask_blend_pd(b,x,y),z);};
        auto valid=_mm512_cmp_pd_mask(size,_mm512_set1_pd(.5),_CMP_GT_OQ);
        size=_mm512_mask_blend_pd(valid,_mm512_set1_pd(1.),size);
        auto coordinate=[&](D a,F& fraction){
            D p=(a/size+1.)*(.5*side);
            auto i=_mm512_cvttpd_epi32(p);
            i=_mm256_min_epi32(_mm256_set1_epi32(side-1),_mm256_max_epi32(_mm256_setzero_si256(),i));
            __m256 f=_mm512_cvtpd_ps(p-_mm512_cvtepi32_pd(i));
            std::memcpy(reinterpret_cast<char*>(&fraction.v)+first*sizeof(float),&f,sizeof(f));
            return i;
        };
        auto i=coordinate(pick(y,z,x),u),j=coordinate(pick(z,x,y),v);
        D face=pick(_mm512_setzero_pd(),_mm512_set1_pd(2.),_mm512_set1_pd(4.));
        face=_mm512_mask_add_pd(face,_mm512_cmp_pd_mask(pick(x,y,z),_mm512_setzero_pd(),_CMP_LT_OQ),face,_mm512_set1_pd(1.));
        static_assert(side==16384);
        auto a=_mm256_add_epi32(_mm256_slli_epi32(_mm512_cvttpd_epi32(face),28),
                                _mm256_add_epi32(i,_mm256_slli_epi32(j,14)));
        auto key=_mm512_castsi512_si256(_mm512_mask_blend_epi32(valid,ivec(-1),_mm512_castsi256_si512(a)));
        std::memcpy(address+first,&key,sizeof(key));
    }
    auto expand=[](int cell){
        return (int64_t(cell>>28)<<40)|(int64_t((cell>>14)&16383)<<20)|int64_t(cell&16383);
    };
    const I keys=_mm512_load_si512(address);
    const F weights[]={(1-u)*(1-v),u*(1-v),(1-u)*v,u*v};
    static constexpr int64_t cornerOffsets[]={0,1,1<<20,(1<<20)+1};
    // A coherent packet normally requests one set of four cached
    // colours. A miss still takes the ordered installation path.
    if(!_mm512_cmpneq_epi32_mask(keys,ivec(address[0]))){
        if(address[0]<0)return fixed;
        const int64_t root=expand(address[0]);
        V out(0);
        int k=0;
        for(;k<4;++k){
            const int64_t name=root+cornerOffsets[k];
            const Kept& point=kept[size_t(uint64_t(name)*0x9e3779b97f4a7c15ull>>50)];
            if(!point.has(name,now))break;
            out=out+V(point.c[0],point.c[1],point.c[2])*weights[k];
        }
        if(k==4)return out;
    }
    for(int i=0;i<lanes;++i){
        if(address[i]<0){name[0][i]=-1;continue;}
        const int64_t root=expand(address[i]);
        for(int k=0;k<4;++k){
            const int64_t w=root+cornerOffsets[k];
            name[k][i]=w;
            part[k][i]=weights[k].v[i];
            const Kept& q=kept[size_t(uint64_t(w)*0x9e3779b97f4a7c15ull>>50)];
            if(q.has(w,now)){for(int j=0;j<3;++j)c[k][i][j]=q.c[j];}
            else ask[asks++]=k*lanes+i;
        }
    }
#else
    for(int i=0;i<lanes;++i){
        const double d[3]={n.x.v[i],n.y.v[i],n.z.v[i]};int a=0;for(int k=1;k<3;++k)if(std::fabs(d[k])>std::fabs(d[a]))a=k;
        const double big=std::fabs(d[a]);if(!(big>.5)){for(int k=0;k<4;++k){name[k][i]=-1;part[k][i]=0;}continue;}
        const double u=(d[(a+1)%3]/big+1)*.5*side,v=(d[(a+2)%3]/big+1)*.5*side;const int x=std::min(side-1,std::max(0,int(u))),y=std::min(side-1,std::max(0,int(v)));const float s=float(u-x),t=float(v-y);const int64_t face=a*2+(d[a]<0);
        for(int k=0;k<4;++k){
            const int64_t w=(face<<40)|(int64_t(y+(k>>1))<<20)|int64_t(x+(k&1));name[k][i]=w;part[k][i]=(k&1?s:1-s)*(k>>1?t:1-t);
            const Kept& q=kept[size_t(uint64_t(w)*0x9e3779b97f4a7c15ull>>50)];if(q.has(w,now)){for(int j=0;j<3;++j)c[k][i][j]=q.c[j];}else ask[asks++]=k*lanes+i;}}
#endif
    for(int from=0;from<asks;){      // every point once, a vector at a time
        int64_t todo[lanes];int many=0,to=from;
        for(;to<asks;++to){const int64_t w=name[ask[to]/lanes][ask[to]%lanes];int k=0;while(k<many&&todo[k]!=w)++k;if(k==many){if(many==lanes)break;todo[many++]=w;}}
        V p(0.f,1.f,0.f);for(int k=0;k<lanes;++k){const int64_t w=todo[k<many?k:0];const int a=int(w>>41),s=int(w>>40&1);double d[3];d[a]=s?-1:1;d[(a+1)%3]=double(w&0xfffff)*2/side-1;d[(a+2)%3]=double(w>>20&0xfffff)*2/side-1;
            const double l=1/std::sqrt(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);p.x.v[k]=float(d[0]*l);p.y.v[k]=float(d[1]*l);p.z.v[k]=float(d[2]*l);}
        F air=now;const V r=at(p,fixed,air);const bool keep=ecology::ready();
        for(int q=from;q<to;++q){const int k=ask[q]/lanes,i=ask[q]%lanes;int m=0;while(todo[m]!=name[k][i])++m;c[k][i][0]=r.x.v[m];c[k][i][1]=r.y.v[m];c[k][i][2]=r.z.v[m];}
        if(keep)for(int m=0;m<many;++m){Kept& q=kept[size_t(uint64_t(todo[m])*0x9e3779b97f4a7c15ull>>50)];q.name=todo[m];q.air=air.v[m];q.c[0]=r.x.v[m];q.c[1]=r.y.v[m];q.c[2]=r.z.v[m];}
        from=to;}
    V out=fixed;for(int i=0;i<lanes;++i){if(name[0][i]<0)continue;float s[3]={0,0,0};for(int k=0;k<4;++k)for(int j=0;j<3;++j)s[j]+=part[k][i]*c[k][i][j];out.x.v[i]=s[0];out.y.v[i]=s[1];out.z.v[i]=s[2];}
    return out;
}
#else
;
#endif
inline const bool on=[]{const char* q="1";const bool y=q&&*q=='1';if(y)foliage::Field::landFloor=&colour;return y;}();
}
