#include "civ-piece.hpp"
#include "civ-scatter.hpp"
#include "civ-far-shared.hpp"
#include <malloc.h>
#define PERI_CIV_PRIME_ROOM 1
// sign_word.py was here
// The new city behind civ-city.hpp: houses of the kit (civ/structure/house_at.hpp), streets, rays. Compiled on its own.
//   PERI_CIV_PLACE   text written by eng.py from the plan's starter.json; must exist when PERI_CIV=1
//   PERI_CIV_OPEN=n  rays for the visible share of the sky, usual 6     PERI_CIV_SUN=n  rays across the main sun's disc, usual 4
//   PERI_CIV_PROBE=f appends where the engine's land was hit (metres from the planet's centre), to compare heights
#include "civ-city.hpp"
#include "civ-fair.hpp"
#include "civ-rays.hpp"
#include "civ/structure/solid.hpp"
#include "civ/structure/slim.hpp"
#include <fcntl.h>
#include <mutex>
#include <sys/mman.h>
#include <unistd.h>
#include "house_at.hpp"
#if __has_include("mark.hpp")                                      // from ready-4b on: the kit takes the plan's own chart and says what it built
#include "mark.hpp"
#define CIV_KIT_PLAN
#endif
#include "edge-plain.hpp"
#include "civ/structure/k7/wall-close.hpp"                       // a2c83e464e2b0024c: walls from close by, PERI_CIV_CLOSE=1
#include "way.hpp"
#include "track.hpp"
#include "sett.hpp"
#include "square.hpp"
#include "rooms.hpp"
#include "cloth.hpp"
#include "wood.hpp"
#include "civ/worlds/engine/metal.hpp"                              // full path: the renderer has a metal.hpp of its own
#include <typeinfo>
#include <map>
#include <string>
#include <unordered_map>
#include <atomic>
#include <thread>
#include "civ-widetree.hpp"
#include "civ-form.hpp"
#include "civ-lampray.hpp"
#include "civ-cutgrid.hpp"
#include "civ-sunlist.hpp"                                         // shadowkeep: PERI_CIV_SUNLIST=1
#include "civ-ahead.hpp"
#include "civ-means-file.hpp"
#include "civ-turn.hpp"
#include "civ-skybake.hpp"                                        // civ/light/sky-1, frozen: the open sky and the light off walls, stored once per picture
#if __has_include("civ-forms.hpp")
#if __has_include("civ/clusters/great.hpp")
#include "civ/clusters/great.hpp"
#include "civ/clusters/works_tonight.hpp"               // PERI_CIV_WORKSFILE: great works, small bridges, cooling tower                                 // a20b87f1235b2f508: the great works as copies of the kit
#define CIV_GREAT
#endif
#include "quay.hpp"
#include "terrace_front.hpp"
#include "shore_use.hpp"
#include "moored.hpp"
#include "garden_plots.hpp"
#include "boardwalk.hpp"
#include "civ-dusk.hpp"
#include "civ-forms.hpp"
#include <atomic>
#include <thread>
#include <chrono>                                          // static Make maker(const std::string&): the forms known by name
#else
#include <string>
namespace civcity{static Make maker(const std::string&){return nullptr;}}
#endif
#if __has_include("civ/structure/pieces.hpp")
#include "civ/structure/pieces.hpp"                               // a2c83e464e2b0024c: std::vector<civ::Copy> civ::pieces(HouseKit&,const std::string& name,P at,double spin,double size,unsigned seed)
#define CIV_PIECES
#endif
#include "civ-glass.hpp"                                          // rooms: clear glass before furnished rooms
#include "civ/worlds/engine/wares.hpp"                               // what shops put out on the street
#include "civ-hollow.hpp"
#include "civ-lampvalue.hpp"
#include "civ-points.hpp"
#include "civ-shops.hpp"                                          // rooms: hours, shutters and dust of the shops
#include "civ/structure/bath-house.hpp"
#include <atomic>
#include <functional>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <memory>
#include <thread>
#include <vector>
#include <string>
#include <immintrin.h>
#include <cstdint>
namespace {
namespace radialQueue88 {
static inline bool enabled(){
    static const bool ok=__builtin_cpu_supports("avx512f")&&__builtin_cpu_supports("avx512bw")&&
                         __builtin_cpu_supports("avx512dq")&&__builtin_cpu_supports("avx512vl");
    return ok;
}
static_assert(sizeof(civ::Part::Wide)==256);
    static bool admitted(const civ::Part& p){
        uint32_t ok;
        std::memcpy(&ok,reinterpret_cast<const unsigned char*>(&p.wide[0])+236,4);
        return ok==0x5a4c7831u||ok==0x58544332u;
    }
    static inline bool mobileRoot(){
        static const bool choose=[](){
            const char* a=std::getenv("PERI_CIV_AFLOAT");
            const char* w=std::getenv("PERI_CIV_WASH");
            return a&&*a&&*a!='0'&&!(w&&*w&&*w!='0');
        }();
        return choose;
    }
}
#pragma clang attribute push(__attribute__((target("avx512f,avx512bw,avx512dq,avx512vl"))), apply_to=function)
namespace radialQueue88::beam8 {
// These are the six transmitted static light segments at a receiver.
// Keep the original geometric normals and normal offset in the caller.
struct Contact{civ::P origin;double depth;uint8_t column,active;};
struct Group{
    civ::P disk[6];
    double reach;
    unsigned count=0;
    Contact* hit=nullptr;
};
struct Response{uint8_t blocked[1024];};
void shades(const civ::Forest&,int,const Group&,Response&);
}

namespace radialQueue88::beam8 {
using namespace civ;
using F=__m512d;
using Mask=unsigned;
inline F fill(double v){return _mm512_set1_pd(v);}
inline F lo(F a,F b){return _mm512_min_pd(a,b);}
inline F hi(F a,F b){return _mm512_max_pd(a,b);}
inline Mask lt(F a,F b){return _mm512_cmp_pd_mask(a,b,_CMP_LT_OQ);}
inline Mask le(F a,F b){return _mm512_cmp_pd_mask(a,b,_CMP_LE_OQ);}
inline F f_abs(F a){return hi(a,-a);}
inline F lanes(double a,double b,double c,double d,double e,double f,double g,double h){return F{a,b,c,d,e,f,g,h};}
inline Mask take(Mask& m){unsigned i=__builtin_ctz(m);m&=m-1;return i;}
struct Triplet{
    F x,y,z;
    P lane(int i)const{return {x[i],y[i],z[i]};}
    F dot(P p)const{return x*fill(p.x)+y*fill(p.y)+z*fill(p.z);}
    Triplet turn(const Copy& e)const{return {dot(e.u)/fill(e.sx),dot(e.v)/fill(e.sy),dot(e.w)/fill(e.sz)};}
    static Triplet read(const P* d){
        return {lanes(d[0].x,d[1].x,d[2].x,d[3].x,d[4].x,d[5].x,d[6].x,d[7].x),
                lanes(d[0].y,d[1].y,d[2].y,d[3].y,d[4].y,d[5].y,d[6].y,d[7].y),
                lanes(d[0].z,d[1].z,d[2].z,d[3].z,d[4].z,d[5].z,d[6].z,d[7].z)};
    }
};
struct SunRays {
    Triplet o;
    P d,inv;
    int x,y,z;
    static double reciprocal(double u){return 1./(std::abs(u)<1.e-14?1.e-14:u);}
    SunRays(Triplet origin,P shaft):o(origin),d(shaft),
        inv{reciprocal(d.x),reciprocal(d.y),reciprocal(d.z)},
        x(choose(inv.x)),y(choose(inv.y)),z(choose(inv.z)){}
    static constexpr int delta=3;
    static int choose(double u){return u<0?delta:0;}
    static Triplet relative(Triplet q,P p){return {q.x-fill(p.x),q.y-fill(p.y),q.z-fill(p.z)};}
    inline SunRays step(const Copy& e)const{
        return {relative(o,e.at).turn(e),{d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz}};
    }
    inline Mask inside(const Part::Wide& n,int i,F from,F far) const{
        F xa=(fill(n.side[x][i])-o.x)*fill(inv.x),xb=(fill(n.side[3-x][i])-o.x)*fill(inv.x);
        F ya=(fill(n.side[y+1][i])-o.y)*fill(inv.y),yb=(fill(n.side[4-y][i])-o.y)*fill(inv.y);
        F za=(fill(n.side[z+2][i])-o.z)*fill(inv.z),zb=(fill(n.side[5-z][i])-o.z)*fill(inv.z);
        return le(hi(hi(xa,ya),hi(za,from)),lo(lo(xb,yb),lo(zb,far)));
    }
    inline Mask box(Mask mask,const Solid& s,F from,F far)const{
        Triplet e=relative(o,s.c);
        F a=fill(-1.e30),b=fill(1.e30);
        auto cut=[&](P v,double h){
            double dir=d.dot(v)/h;
            F at=e.dot(v)/fill(h);
            if(std::abs(dir)<1.e-15){
                mask&=le(f_abs(at),fill(1));
            }else{
                double near=dir>0?-1.:1.;
                a=hi(a,(fill(near)-at)/fill(dir));
                b=lo(b,(fill(-near)-at)/fill(dir));
            }
        };
        cut(s.u,s.h.x);cut(s.v,s.h.y);cut(s.w,s.h.z);
        return mask& lt(a,b)& lt(from,a)& lt(a,far);
    }
    __attribute__((noinline)) Mask convex(Mask mask,const Solid& s,F from,F far)const{
        Triplet e=relative(o,s.c);
        Triplet p{e.dot(s.u)/fill(s.h.x),e.dot(s.v)/fill(s.h.y),e.dot(s.w)/fill(s.h.z)};
        P b{d.dot(s.u)/s.h.x,d.dot(s.v)/s.h.y,d.dot(s.w)/s.h.z};
        F enter=fill(-1.e30),leave=fill(1.e30);
        auto cut=[&](P v,double h){
            double dir=b.dot(v);
            F rest=fill(h)-p.dot(v);
            if(std::abs(dir)<1.e-15){
                mask&=le(fill(0),rest);
            }else if(dir<0.)enter=hi(enter,rest/fill(dir));
            else leave=lo(leave,rest/fill(dir));
        };
        if(s.kind!=Oval){
            cut({0,1,0},1);
            cut({0,-1,0},1);
        }
        if(s.kind==Loft){
            const auto* k=s.s;
            for(int i:{-1,1}){
                cut({double(i),-k[2]-k[4]*i,0},k[0]);
                cut({0,-k[3]-k[5]*i,double(i)},k[1]);
                if(k[6]>0||k[7]!=0)for(int j:{-1,1})
                    cut({double(i),-k[2]-k[3]+k[7]-k[4]*i-k[5]*j,double(j)},k[0]+k[1]-k[6]);
            }
        }else{
            double y=s.kind==Oval?1.:0.;
            double a=b.x*b.x+b.y*b.y*y+b.z*b.z;
            F m=fill(b.x)*p.x+fill(b.y)*p.y*fill(y)+fill(b.z)*p.z;
            if(a<1.e-28){
                mask&=lt(p.x*p.x+p.y*p.y*fill(y)+p.z*p.z,fill(1));
            }else{
                F mid=-m/fill(a);
                F x=p.x+fill(b.x)*mid,v=p.y+fill(b.y)*mid,z=p.z+fill(b.z)*mid;
                F avail=fill(1)-(x*x+v*v*fill(y)+z*z);
                mask&=lt(fill(0),avail);
                F h=_mm512_sqrt_pd(hi(fill(0),avail)/fill(a));
                enter=hi(enter,mid-h);
                leave=lo(leave,mid+h);
            }
        }
        return mask & lt(enter,leave) & lt(from,enter) & lt(enter,far);
    }
};
struct Twins {
    SunRays lo,hi;
    inline Twins step(const Copy& e) const {return {lo.step(e),hi.step(e)};}
    inline P origin(int i)const{return i<8?lo.o.lane(i):hi.o.lane(i-8);}
};

// Match plain8's outward displacement and its single-precision slab query.
// Each surviving leaf rechecks passes() in double precision before contact.
using R=__m512;
inline R r(float x){return _mm512_set1_ps(x);}
inline R both(F a,F b){
    return _mm512_insertf32x8(_mm512_castps256_ps512(_mm512_cvtpd_ps(a)),_mm512_cvtpd_ps(b),1);
}
struct Strip {
    struct Axis{
        R start,end,slope,last;
        int near;
        Axis(F a,F b,double inv,int n) {
            F ra=f_abs(a)*fill(3.e-7)+fill(1.e-30),rb=f_abs(b)*fill(3.e-7)+fill(1.e-30);
            if(inv<0){ra=-ra;rb=-rb;n+=3;}
            start=both(a+ra,b+rb);end=both(a-ra,b-rb);
            slope=last=r(float(inv));near=n;
        }
    };
    Axis x,y,z;
    R extent;
    Strip(const Twins& streams,double distance):
        x(streams.lo.o.x,streams.hi.o.x,streams.lo.inv.x,0),
        y(streams.lo.o.y,streams.hi.o.y,streams.lo.inv.y,1),
        z(streams.lo.o.z,streams.hi.o.z,streams.lo.inv.z,2),
        extent(r(float(distance)*1.0000002f)){}
    Strip(const Triplet& low,const Triplet& high,P i,P j,double distance):
        x(low.x,high.x,i.x,0),y(low.y,high.y,i.y,1),z(low.z,high.z,i.z,2),
        extent(r(float(distance)*1.0000002f)){
        x.last=r(float(j.x));y.last=r(float(j.y));z.last=r(float(j.z));
    }
    inline Mask overlap(const Part::Wide& w,int slot)const{
        auto enter=[&](const Axis& a){return (r(w.side[a.near][slot])-a.start)*a.slope;};
        auto leave=[&](const Axis& a){return (r(w.side[a.near>=3?a.near-3:a.near+3][slot])-a.end)*a.last;};
        R first=_mm512_max_ps(_mm512_max_ps(enter(x),enter(y)),enter(z));
        R last=_mm512_min_ps(_mm512_min_ps(leave(x),leave(y)),leave(z));
        first=_mm512_max_ps(first*r(.9999994f),r(.001f*.999999f));
        last=_mm512_min_ps(last*r(1.0000006f),extent);
        return _mm512_cmp_ps_mask(first,last,_CMP_LE_OQ);
    }
};
// Eight exact instances of the scalar Tube march, including the kit's
// cube root, no fused operations, same tolerances and first-entry policy.
struct Arc {
    const Solid& s;
    const double* k;
    P g;
    double len,ax,ay,bx,by,bb,a;
    Arc(const Solid& s,P d):s(s),k(s.s),g{d.dot(s.u),d.dot(s.v),d.dot(s.w)},
        len(g.size()),ax(k[2]-k[0]),ay(k[3]-k[1]),bx(k[4]-2*k[2]+k[0]),by(k[5]-2*k[3]+k[1]),
        bb(bx*bx+by*by),a(bb?(ax*bx+ay*by)/bb:0.){}
    static inline F root3(F x){
        F abs=_mm512_abs_pd(x);
        Mask use=lt(fill(0),abs)&le(abs,fill(1.7976931348623157e308));
        F p=_mm512_mask_blend_pd(use,fill(1),abs);
        Mask sub=lt(p,fill(2.3e-308));
        p=_mm512_mask_mul_pd(p,sub,p,fill(18014398509481984.));
        __m512i top=_mm512_srli_epi64(_mm512_castpd_si512(p),32);
        __m512i third=_mm512_srli_epi64(_mm512_mul_epu32(top,_mm512_set1_epi64(0xaaaaaaabull)),33);
        F t=_mm512_castsi512_pd(_mm512_slli_epi64(_mm512_add_epi64(third,_mm512_set1_epi64(715094163)),32));
        F r=(t*t)*(t/p);
        t=t*((fill(1.87595182427177009643)+r*(fill(-1.88497979543377169875)+r*fill(1.621429720105354466140)))+
             ((r*r)*r)*(fill(-.758397934778766047437)+r*fill(.145996192886612446982)));
        auto rounded=_mm512_and_si512(_mm512_add_epi64(_mm512_castpd_si512(t),_mm512_set1_epi64(0x80000000ull)),
                                      _mm512_set1_epi64(0xffffffffc0000000ull));
        t=_mm512_castsi512_pd(rounded);
        r=p/(t*t);
        t=t+t*((r-t)/(t+t+r));
        t=_mm512_mask_mul_pd(t,sub,t,fill(1./262144.));
        return _mm512_mask_blend_pd(use,x,_mm512_mask_blend_pd(lt(x,fill(0)),t,-t));
    }
    inline F nearest(F x,F y,Mask active)const{
        F dx=fill(k[0])-x,dy=fill(k[1])-y;
        F linear=dx*fill(ax)+dy*fill(ay);
        F at;
        if(bb<1e-14*(ax*ax+ay*ay))at=-linear/fill(2*(ax*ax+ay*ay));
        else{
            F b=(fill(2*(ax*ax+ay*ay))+dx*fill(bx)+dy*fill(by))/fill(3*bb);
            F p=b-fill(a*a);
            F q=fill(a)*(fill(2*a*a)-fill(3)*b)+linear/fill(bb);
            F D=q*q+fill(4)*p*p*p;
            Mask fallback=active&~le(fill(0),D);
            at=fill(0);
            if(fallback!=active){
                F h=_mm512_sqrt_pd(hi(fill(0),D));
                at=root3((h-q)*fill(.5))+root3((-h-q)*fill(.5))-fill(a);
            }
            while(fallback){
                int j=take(fallback);
                at[j]=civ::nearest(k,x[j],y[j]);
            }
        }
        return hi(fill(0),lo(fill(1),at));
    }
    __attribute__((noinline)) Mask march(const SunRays& group,F from,F far,Mask mask)const{
        Triplet e=SunRays::relative(group.o,s.c);
        Triplet f{e.dot(s.u),e.dot(s.v),e.dot(s.w)};
        F begin=fill(-1.e30),end=fill(1.e30);
        auto trim=[&](F offset,double speed,double h){
            double dir=speed/h;
            F p=offset/fill(h);
            if(std::abs(dir)<1.e-15)mask&=le(f_abs(p),fill(1));
            else{
                F side=(dir<0?-p:p);
                begin=hi(begin,(fill(1)+side)/fill(-std::abs(dir)));
                end=lo(end,(fill(1)-side)/fill(std::abs(dir)));
            }
        };
        trim(f.x,g.x,s.h.x);trim(f.y,g.y,s.h.y);trim(f.z,g.z,s.h.z);
        mask&=lt(begin,end)&lt(begin,far)&lt(from,end);
        F at=hi(begin,from);end=lo(end,far);
        Mask dark=0;
        for(int i=0;i<96&&mask;++i){
            F x=f.x+fill(g.x)*at,y=f.y+fill(g.y)*at,z=f.z+fill(g.z)*at;
            F v=nearest(x,y,mask),w=fill(1)-v;
            F X=x-(w*w*fill(k[0])+fill(2)*w*v*fill(k[2])+v*v*fill(k[4]));
            F Y=y-(w*w*fill(k[1])+fill(2)*w*v*fill(k[3])+v*v*fill(k[5]));
            F gap=_mm512_sqrt_pd(X*X+Y*Y+z*z)-fill(k[6]);
            Mask close=mask&lt(gap,fill(k[6]*2.e-4));
            if(close){
                Mask away=le(fill(0),X*fill(g.x)+Y*fill(g.y)+z*fill(g.z));
                dark|=close&~away&lt(from,at);
                mask&=~close|(away&~lt(gap,fill(-k[6]*.01)));
                gap=_mm512_mask_blend_pd(close,gap,fill(k[6]*1e-3));
            }
            at+=gap/fill(len);
            mask&=le(at,end);
        }
        // The slow exact polynomial path handles near-tangencies after 96 steps.
        while(mask){
            int i=take(mask);double t;P n;
            if(meet(s,group.o.lane(i),group.d,from[i],far[i],t,n))dark|=1u<<i;
        }
        return dark;
    }
};

struct Query {
    const Forest& f;
    double reach;
    F from,far;
    Query(const Forest& scene,double distance):f(scene),reach(distance),from(fill(.001)),far(fill(distance)){}
    inline Mask solid(const Twins& p,const Solid& s,Mask mask)const{
        if(s.kind==Box){
            unsigned a=mask&255 ? p.lo.box(mask&255,s,from,far):0;
            unsigned b=mask>>8 ? p.hi.box(mask>>8,s,from,far):0;
            return a|(b<<8);
        }
        if(s.kind>=Cylinder&&s.kind<=Loft&&__builtin_popcount(mask)>=3){
            unsigned a=mask&255 ? p.lo.convex(mask&255,s,from,far):0;
            unsigned b=mask>>8 ? p.hi.convex(mask>>8,s,from,far):0;
            return a|(b<<8);
        }
        if(s.kind==Tube&&__builtin_popcount(mask)>=4){
            Arc arc(s,p.lo.d);
            unsigned a=mask&255 ? arc.march(p.lo,from,far,mask&255):0;
            unsigned b=mask>>8 ? arc.march(p.hi,from,far,mask>>8):0;
            return a|(b<<8);
        }
        unsigned dark=0;
        while(mask){
            int i=take(mask);P q;double t;
            if(meet(s,p.origin(i),p.lo.d,.001,reach,t,q))dark|=1u<<i;
        }
        return dark;
    }
    // When just one or two of the sixteen origins survive, use the
    // existing eight-child traversal. Its widened float slabs and the
    // exact per-leaf gate are the scalar equivalents of Strip::overlap
    // and SunRays::inside. No descendant can gain another active origin.
    static bool boxContact(const Solid& s,P o,P d,double reach){
        if(!(s.h.x>1.e-12&&s.h.y>1.e-12&&s.h.z>1.e-12)){
            SunRays one{{fill(o.x),fill(o.y),fill(o.z)},d};
            return one.box(1,s,fill(.001),fill(reach))!=0;
        }
        P e=o-s.c;
        double a=-1.e30,b=1.e30;
        const auto cut=[&](P v,double h){
            double dir=d.dot(v)/h,at=e.dot(v)/h;
            if(std::abs(dir)<1.e-15)return std::abs(at)<=1.;
            const double n=dir>0?-1.:1.;
            a=std::max(a,(n-at)/dir);
            b=std::min(b,(-n-at)/dir);
            return true;
        };
        return cut(s.u,s.h.x)&&cut(s.v,s.h.y)&&cut(s.w,s.h.z)&&a<b&&.001<a&&a<reach;
    }
    __attribute__((noinline)) bool one(int root,int first,P o,P d)const{
        const Part& part=f.part[root];
        if(part.wide.empty()){
            Found h;h.t=reach;
            return f.trace(root,o,d,.001,h,true);
        }
        Eight ray(o,d);Forest::Slope slope(d);
        Down<> run(part,ray,.001,reach,first);
        int start,end;
        while(run.next(start,end)){
            if(!Forest::passes(*run.node,run.slot,o,slope,0,.001,reach))continue;
            for(int j=start;j<end;++j){
                int k=part.order[j];
                if(k>=0){
                    const auto& s=part.solid[k];
                    double t;P n;
                    if(s.kind==Box?boxContact(s,o,d,reach):meet(s,o,d,.001,reach,t,n))return true;
                }else if(oneCopy(part.copy[~k],o,d))return true;
            }
        }
        return false;
    }
    inline bool oneCopy(const Copy& e,P o,P d)const{
        auto map=[&](P p){return P{p.dot(e.u)/e.sx,p.dot(e.v)/e.sy,p.dot(e.w)/e.sz};};
        return one(e.part,0,map(o-e.at),map(d));
    }
    inline Mask narrow(int root,int first,const Twins& rays,Mask mask,const Copy* e=nullptr)const{
        Mask dark=0;
        while(mask){
            int k=take(mask);
            const P o=rays.origin(k),d=rays.lo.d;
            if(e?oneCopy(*e,o,d):one(root,first,o,d))dark|=1u<<k;
        }
        return dark;
    }
    __attribute__((noinline)) Mask blocked(int root,const Twins& rays,Mask mask)const{
        const Part& part=f.part[root];
        Mask dark=0;
        if(part.wide.empty()){
            while(mask){
                int i=take(mask);Found h;h.t=reach;
                if(f.trace(root,rays.origin(i),rays.lo.d,.001,h,true))dark|=1u<<i;
            }
            return dark;
        }
        if(__builtin_popcount(mask)<=2&&reach<1.e30)return narrow(root,0,rays,mask);
        Strip wide(rays,reach);
        struct Pending{int id;Mask mask;};
        Pending stack[264];int n=1;
        stack[0]={0,mask};
        while(n){
            auto next=stack[--n];
            Mask active=next.mask&~dark;
            if(!active)continue;
            if(__builtin_popcount(active)<=2&&reach<1.e30){
                dark|=narrow(root,next.id,rays,active);
                continue;
            }
            const auto& cell=part.wide[next.id];
            int total=cell.many();
            for(int j=total-1;j>=0;j--){
                Mask lanes=active&wide.overlap(cell,j);
                if(!lanes)continue;
                int id=cell.child[j];
                if(id>=0){stack[n++]={id,lanes};continue;}
                lanes&=rays.lo.inside(cell,j,from,far)|(rays.hi.inside(cell,j,from,far)<<8);
                int start=(~id)>>2,end=start+((~id)&3)+1;
                for(int pos=start;pos<end&&lanes;++pos){
                    int i=part.order[pos];
                    if(i>=0)dark|=solid(rays,part.solid[i],lanes);
                    else{
                        const auto& e=part.copy[-1-i];
                        if(__builtin_popcount(lanes)<=2&&reach<1.e30)dark|=narrow(root,0,rays,lanes,&e);
                        else dark|=blocked(e.part,rays.step(e),lanes);
                    }
                    lanes&=~dark;
                }
                active&=~dark;
                if(!active)break;
            }
        }
        return dark;
    }
};
// Coherent direct-light samples. All directions of a physical disc may share
// one conservative traversal. Leaf and primitive tests remain per direction.
// The stock admission check proves that each branch encloses every child.
template<int N> struct BeamQuery {
    const Query& query;
    using Light=P[N];
    using Bits=Mask[N];
    static double closer(double a,double b){return std::abs(a)<std::abs(b)?a:b;}
    static double farther(double a,double b){return std::abs(a)>std::abs(b)?a:b;}
    static P turn(P d,const Copy& e){return {d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz};}
    static void turn(const Light& angles,Light& out,const Copy& e){
        for(int i=0;i<N;i++)out[i]=turn(angles[i],e);
    }
    static Mask live(const Bits& lamps,const Bits& dark) {
        Mask m=0;for(int i=0;i<N;i++)m|=lamps[i]&~dark[i];return m;
    }
    void scalar(int root,const Triplet& low,const Triplet& high,const Light& suns,
                const Bits& lamps,Bits& dark)const{
        for(int i=0;i<N;i++)if(auto m=lamps[i]&~dark[i]){
            Twins stream{{low,suns[i]},{high,suns[i]}};
            dark[i]|=query.blocked(root,stream,m);
        }
    }
    __attribute__((noinline)) void visit(int root,const Triplet& low,const Triplet& high,
                                         const Light& suns,const Bits& lamps,Bits& dark)const{
        const Part& part=query.f.part[root];
        if(part.wide.empty()||!::radialQueue88::admitted(part)){
            scalar(root,low,high,suns,lamps,dark);
            return;
        }
        P inv[N];
        auto slope=SunRays::reciprocal;
        for(int i=0;i<N;i++)inv[i]={slope(suns[i].x),slope(suns[i].y),slope(suns[i].z)};
        P narrow=inv[0],wide=narrow;
        for(int i=1;i<N;i++){
            P v=inv[i];
            if((narrow.x<0)!=(v.x<0)||(narrow.y<0)!=(v.y<0)||(narrow.z<0)!=(v.z<0)){
                scalar(root,low,high,suns,lamps,dark);
                return;
            }
            narrow={closer(narrow.x,v.x),closer(narrow.y,v.y),closer(narrow.z,v.z)};
            wide={farther(wide.x,v.x),farther(wide.y,v.y),farther(wide.z,v.z)};
        }
        // Positive entry times are lower bounded by the smallest magnitude
        // reciprocal. Positive exits are upper bounded by the largest.
        Strip bounds(low,high,narrow,wide,query.reach);
        struct Pending {int index;Mask lanes;};
        Pending stack[264];int n=1;
        Mask enable=live(lamps,dark);
        stack[0]={0,enable};
        while(n&&enable){
            auto item=stack[--n];
            Mask active=item.lanes&enable;
            if(!active)continue;
            const auto& cell=part.wide[item.index];
            for(int j=cell.many()-1;j>=0;j--){
                Mask lanes=active&bounds.overlap(cell,j);
                if(!lanes)continue;
                int id=cell.child[j];
                if(id>=0){stack[n++]={id,lanes};continue;}
                Bits hits;
                for(int l=0;l<N;l++){
                    Mask m=lanes&lamps[l]&~dark[l];
                    if(m){
                        SunRays a(low,suns[l]),b(high,suns[l]);
                        m&=a.inside(cell,j,query.from,query.far)|(b.inside(cell,j,query.from,query.far)<<8);
                    }
                    hits[l]=m;
                }
                int start=(~id)>>2,end=start+((~id)&3)+1;
                for(int pos=start;pos<end&&live(hits,dark);++pos){
                    int k=part.order[pos];
                    if(k<0){
                        const auto& e=part.copy[-1-k];
                        Light rays;turn(suns,rays,e);
                        visit(e.part,SunRays::relative(low,e.at).turn(e),
                              SunRays::relative(high,e.at).turn(e),rays,hits,dark);
                    }else for(int l=0;l<N;l++)if(auto m=hits[l]&~dark[l]){
                        Twins q{{low,suns[l]},{high,suns[l]}};
                        dark[l]|=query.solid(q,part.solid[k],m);
                    }
                }
                enable=live(lamps,dark);
                active&=enable;
                if(!active)break;
            }
        }
    }
    void dispatch(int root,const Triplet& low,const Triplet& high,const Group& group,
                  int start,int count,const uint16_t* map,Response& out)const{
        Light rays;Bits enabled{},dark{};
        for(int i=0;i<N;i++){rays[i]=group.disk[start+i];for(int j=0;j<count;j++)
            enabled[i]|=((group.hit[map[j]].active>>(start+i))&1u)<<j;}
        if(live(enabled,dark))visit(root,low,high,rays,enabled,dark);
        for(int i=0;i<N;i++)while(dark[i])out.blocked[map[take(dark[i])]]|=1u<<(start+i);
    }
};


struct Order {
    uint16_t count[257];
    uint16_t ids[1024],sorted[1024];
    uint8_t keys[1024];
    unsigned pack(const Group& g,unsigned star){
        unsigned n=0;
        // For one natural sixteen-ray packet a sort cannot change grouping.
        if(g.count<=16){
            for(unsigned j=0;j<g.count;++j)if(g.hit[j].active&star)sorted[n++]=j;
            return n;
        }
        __builtin_memset(count,0,sizeof count);
        for(unsigned j=0;j<g.count;j++){
            const auto& e=g.hit[j];
            if(!(e.active&star))continue;
            unsigned bin=e.depth>=0.&&e.depth<0x1p32 ? unsigned(e.depth*.25)&15:0;
            unsigned key=((e.column&127)>>3)*16+bin;
            count[key+1]++;
            keys[n]=key;ids[n++]=j;
        }
        for(int i=1;i<=256;i++)count[i]+=count[i-1];
        for(unsigned j=0;j<n;++j)sorted[count[keys[j]]++]=ids[j];
        return n;
    }
};
void shades(const Forest& f,int root,const Group& g,Response& out){
    out={};
    Query ray(f,g.reach);
    Order pack;
    {
        unsigned total=pack.pack(g,63u);
        for(unsigned j=0;j<total;j+=16){
            unsigned n=std::min(total-j,16u);
            P origin[16]{};
            for(unsigned k=0;k<n;++k)origin[k]=g.hit[pack.sorted[j+k]].origin;
            auto a=Triplet::read(origin),b=Triplet::read(origin+8);
            // Only samples from one physical disc have a tight cone.
            BeamQuery<4>{ray}.dispatch(root,a,b,g,0,n,pack.sorted+j,out);
            BeamQuery<2>{ray}.dispatch(root,a,b,g,4,n,pack.sorted+j,out);
        }
    }
}
}

namespace radialQueue88::pulse {
using radialQueue88::beam8::Group;
using radialQueue88::beam8::Response;
inline void shades(const civ::Forest& f,int root,const Group& group,Response& out){
    using namespace radialQueue88::beam8;
    out={};
    Query ray(f,group.reach);
    BeamQuery<2> active{ray};
    Order pack;
    unsigned total=pack.pack(group,17u);
    BeamQuery<2>::Light rays{group.disk[0],group.disk[4]};
    for(unsigned j=0;j<total;j+=16){
        unsigned n=std::min(total-j,16u);
        P origin[16]{};
        BeamQuery<2>::Bits enable{},dark{};
        for(unsigned k=0;k<n;++k){
            const auto& item=group.hit[pack.sorted[j+k]];
            origin[k]=item.origin;
            enable[0]|=(item.active&1u)<<k;
            enable[1]|=((item.active>>4)&1u)<<k;
        }
        // The directions of two stars can be arbitrarily far apart.
        // A shared slab interval then admits nearly the whole city.
        active.scalar(root,Triplet::read(origin),Triplet::read(origin+8),rays,enable,dark);
        for(int i=0;i<2;++i)while(dark[i])out.blocked[pack.sorted[j+take(dark[i])]]|=i?16u:1u;
    }
}
}
namespace radialQueue88::walk88 {
using namespace civ;
// Diffuse paths need the winning point, its local frame normal, and the
// world normal. A complete material frame is only needed on the eye path.
struct Arrival {
    double t;
    const Solid* what;
    P n,ln,local;
    int mat;
    unsigned key,owner,house;
    Found full()const{
        Found h;h.t=t;h.what=what;h.hit=what!=nullptr;h.n=n;h.ln=ln;h.local=local;
        h.mat=mat;h.key=key;h.owner=owner;h.house=house;
        return h;
    }
    void record(const Found& h){
        t=h.t;what=h.what;n=h.n;ln=h.ln;local=h.local;
        mat=h.mat;key=h.key;owner=h.owner;house=h.house;
    }
    bool wins(const Forest& f,const Solid& s,const Forest::Way* me)const{
        Found h;h.what=what;return f.wins(s,h,me);
    }
};
struct Ray {P on,to,left;int source;Arrival hit;bool wall;};

// Narrow ray traversal for an AVX2 wide Forest. Inputs are ordinary
// off-camera diffuse rays, with slim::eye == 0 and slitshut::wide == 0.
// The first node of each instance is tested before pushing a recursive
// frame. Every near/far operation is the same as Forest::trace8, including
// the float widening and the final double-precision leaf condition.
inline __m256d vec(P p){return _mm256_setr_pd(p.x,p.y,p.z,0.);}
inline P point(__m256d x){return {x[0],x[1],x[2]};}
inline float high(double x){return float(x)*1.0000002f;}
struct Slopes {
    __m256d o,d,inv;
    __m128 ahead,behind,rcp;
    int nearX,nearY,nearZ;
    __attribute__((always_inline)) Slopes(__m256d p,__m256d q):o(p),d(q){
        const auto sign=_mm256_set1_pd(-0.),low=_mm256_set1_pd(1.e-14);
        const auto e=_mm256_blendv_pd(q,low,_mm256_cmp_pd(_mm256_andnot_pd(sign,q),low,_CMP_LT_OQ));
        inv=_mm256_div_pd(_mm256_set1_pd(1.),e);
        const auto room=_mm256_add_pd(_mm256_mul_pd(_mm256_andnot_pd(sign,p),_mm256_set1_pd(3.e-7)),_mm256_set1_pd(1.e-30));
        const auto shift=_mm256_xor_pd(room,_mm256_and_pd(e,sign));
        ahead=_mm256_cvtpd_ps(_mm256_add_pd(p,shift));behind=_mm256_cvtpd_ps(_mm256_sub_pd(p,shift));
        rcp=_mm256_cvtpd_ps(inv);
        int bits=_mm256_movemask_pd(e);
        nearX=bits&1?3:0;nearY=bits&2?4:1;nearZ=bits&4?5:2;
    }
    inline unsigned intersect(const Part::Wide& w,float far,__m256& t)const{
        auto into=[&](int i,int n){return (_mm256_load_ps(w.side[n])-_mm256_set1_ps(ahead[i]))*_mm256_set1_ps(rcp[i]);};
        auto leave=[&](int i,int n){return (_mm256_load_ps(w.side[2*i+3-n])-_mm256_set1_ps(behind[i]))*_mm256_set1_ps(rcp[i]);};
        t=_mm256_max_ps(_mm256_max_ps(into(0,nearX),into(1,nearY)),into(2,nearZ));
        t=_mm256_max_ps(t*_mm256_set1_ps(.9999994f),_mm256_set1_ps(.001f*.999999f));
        __m256 out=_mm256_min_ps(_mm256_min_ps(leave(0,nearX),leave(1,nearY)),leave(2,nearZ));
        out=_mm256_min_ps(out*_mm256_set1_ps(1.0000006f),_mm256_set1_ps(far));
        return unsigned(_mm256_movemask_ps(_mm256_cmp_ps(t,out,_CMP_LE_OQ)));
    }
};
// At many neighboring receivers the weather solver asks for the first
// floor and lintel on vertical segments. Clip the spatial BVH to a small
// swept column, replacing every single-child chain with its destination.
// Where more than one child remains, keep the same box, label and order.
// Entries only encode parts of the acceleration structure, never hits.
struct Column {
    struct Branch {
        int node;
        int target[8];unsigned mask;
    };
    static constexpr int limit=32;
    static constexpr double width=1.,height=8.;
    uint64_t stamp=0;
    int x,y,z;
    int uses=0,start;
    int size;
    Branch branch[limit];
    struct Vertical {
        __m256 x0,x1,y0,y1,z0,z1;
        Vertical(int x,int y,int z){
            // Origins inside 10 km. At <= 10 m, allow for the widened
            // float origin, the 1e-14 replacement directions, and rounding
            // at both ends. Retain the entire two-sided segment.
            auto wall=[](double v){return _mm256_set1_ps(float(v));};
            x0=wall(x*width-.02);x1=wall((x+1)*width+.02);
            y0=wall(y*height-10.02);y1=wall((y+1)*height+10.02);
            z0=wall(z*width-.02);z1=wall((z+1)*width+.02);
        }
        unsigned operator()(const Part::Wide& w)const{
            auto overlap=[&](int i,__m256 low,__m256 high){
                auto a=_mm256_cmp_ps_mask(_mm256_load_ps(w.side[i]),high,_CMP_LE_OQ);
                return _mm256_mask_cmp_ps_mask(a,_mm256_load_ps(w.side[3+i]),low,_CMP_GE_OQ);
            };
            return overlap(0,x0,x1)&overlap(1,y0,y1)&overlap(2,z0,z1);
        }
    };
    static constexpr int none=0x7fffffff;
    __attribute__((noinline)) int build(const Part& q,int pos,const Vertical& cell){
        // Use the ordinary walker below the cut in a dense column.
        while(size<limit){
            const auto& w=q.wide[pos];
            unsigned bits=cell(w);
            if(!bits)return none;
            if((bits&(bits-1))==0){
                int k=__builtin_ctz(bits),p=w.child[k];
                if(p<0)return ~(pos*8+k);
                pos=p;
                continue;
            }
            int target=none;unsigned count=0;
            int slot=size++;auto& b=branch[slot];b.node=pos;b.mask=0;
            for(int j=0;j<8;++j)b.target[j]=none;
            for(;bits;bits&=bits-1){
                int j=__builtin_ctz(bits),n=w.child[j];
                int ref=n<0?~(pos*8+j):build(q,n,cell);
                b.target[j]=ref;
                if(ref!=none){target=ref;count++;b.mask|=1u<<j;}
            }
            return count<=1?target:slot;
        }
        return pos+limit;
    }
    static const Column* at(const Part& q,P o,P d,double reach){
        if(!((d.y==1||d.y==-1)&&d.x==0&&d.z==0&&reach<=10&&o.dot(o)<1.e8&&
             q.wide.size()>=256&&q.wide.size()<(1u<<26)&&::radialQueue88::admitted(q)))return nullptr;
        uint64_t stamp;
        std::memcpy(&stamp,reinterpret_cast<const unsigned char*>(&q.wide[0])+240,8);
        if((stamp>>48)!=0x562b)return nullptr;
        int x=int(std::floor(o.x/width)),y=int(std::floor(o.y/height)),z=int(std::floor(o.z/width));
        unsigned key=unsigned(x)*0xd568aa47u+unsigned(y)*0x9e3779b9u+unsigned(z)*0x40b917c3u;
        static thread_local std::unique_ptr<Column[]> table;
        if(!table)table.reset(new Column[256]);
        auto& m=table[key>>24];
        if(m.stamp!=stamp||m.x!=x||m.y!=y||m.z!=z){
            m.x=x;m.y=y;m.z=z;m.stamp=stamp;m.uses=1;
            return nullptr;
        }
        if(m.uses<2){
            if(++m.uses<2)return nullptr;
            m.size=0;
            m.start=m.build(q,0,Vertical(x,y,z));
        }
        return &m;
    }
};
struct Next {int node;float low;};
template<bool distanceOnly> inline bool shape(const Solid& s,P o,P d,double to,double& x,P& n){
    if(s.kind!=Box||!meetFast())return meet(s,o,d,.001,to,x,n);
    Unit3 unit;
    if(!unit3(s,o-s.c,d,unit))return meet(s,o,d,.001,to,x,n);
    auto sign=_mm256_set1_pd(-0.),one=_mm256_set1_pd(1.);
    auto speed=_mm256_andnot_pd(sign,unit.d);
    auto at=_mm256_xor_pd(unit.p,_mm256_and_pd(sign,unit.d));
    auto flat=_mm256_cmp_pd_mask(speed,_mm256_set1_pd(1.e-15),_CMP_LT_OQ);
    auto pos=one+at,neg=one-at;
    if((flat&7)&&(_mm256_mask_cmp_pd_mask(flat&7,_mm256_min_pd(pos,neg),_mm256_setzero_pd(),_CMP_LT_OQ)))return false;
    auto lo=_mm256_mask_div_pd(_mm256_set1_pd(-1.e30),~flat,pos,-speed);
    auto hi=_mm256_mask_div_pd(_mm256_set1_pd(1.e30),~flat,neg,speed);
    double a=std::max(std::max(lo[0],lo[1]),lo[2]);
    double b=std::min(std::min(hi[0],hi[1]),hi[2]);
    if(!(a>.001&&a<b&&a<to))return false;
    x=a;
    if constexpr(!distanceOnly){
        auto first=_mm256_cmp_pd_mask(_mm256_set1_pd(a),lo,_CMP_EQ_OQ);
        int k=__builtin_ctz(first);
        double value=(_mm256_movemask_pd(unit.d)>>k&1)?1.:-1.;
        P m{k==0?value:0.,k==1?value:0.,k==2?value:0.};
        n=(s.u*(m.x/s.h.x)+s.v*(m.y/s.h.y)+s.w*(m.z/s.h.z)).unit();
    }
    return true;
}
#ifdef __AVX512F__
// Intersect the lateral faces together. The two end caps come first,
// followed by the sides and chamfers in Span::plane order. A tie keeps
// the previous normal even when the coincident slopes differ.
inline void loftSides(Span& s,const double* k,P p,P d){
    const double ax=-k[2]+k[4],bx=-k[2]-k[4],az=-k[3]+k[5],bz=-k[3]-k[5];
    const double corner=-k[2]-k[3]+k[7],l=corner+k[4],r=corner-k[4],gap=k[0]+k[1]-k[6];
    const __mmask8 live=(k[6]>0||k[7]!=0)?255:0x33;
    const auto X=_mm512_setr_pd(-1,0,-1,-1,1,0,1,1);
    const auto Z=_mm512_setr_pd(0,-1,-1,1,0,1,-1,1);
    const auto Y=_mm512_setr_pd(ax,az,l+k[5],l-k[5],bx,bz,r+k[5],r-k[5]);
    const auto room=_mm512_setr_pd(k[0],k[1],gap,gap,k[0],k[1],gap,gap);
    auto dot=[&](P v){return (X*_mm512_set1_pd(v.x)+Y*_mm512_set1_pd(v.y))+Z*_mm512_set1_pd(v.z);};
    const auto speed=dot(d),span=room-dot(p);
    const __mmask8 flat=_mm512_cmp_pd_mask(_mm512_abs_pd(speed),_mm512_set1_pd(1e-15),_CMP_LT_OQ);
    const auto zero=_mm512_setzero_pd();
    if(_mm512_mask_cmp_pd_mask(live&flat,span,zero,_CMP_LT_OQ)){s.b=-1.e30;s.a=1.e30;return;}
    const __mmask8 enter=_mm512_cmp_pd_mask(speed,zero,_CMP_LT_OQ);
    const auto t=_mm512_maskz_div_pd(live&~flat,span,speed);
    const auto from=_mm512_mask_mov_pd(_mm512_set1_pd(-1e30),live&~flat&enter,t);
    const auto to=_mm512_mask_mov_pd(_mm512_set1_pd(1e30),live&~flat&~enter,t);
    s.b=std::min(s.b,_mm512_reduce_min_pd(to));
    double a=_mm512_reduce_max_pd(from);
    if(a>s.a){
        int i=__builtin_ctz(_mm512_cmp_pd_mask(_mm512_set1_pd(a),from,_CMP_EQ_OQ));
        s.a=from[i];s.n={X[i],Y[i],Z[i]};
    }
}
#endif
template<bool distanceOnly> inline bool convex(const Solid& s,P o,P d,double to,double& x,P& n){
    if(s.kind==Box)return shape<distanceOnly>(s,o,d,to,x,n);
    if(!(s.kind==Loft||s.kind==Cylinder||s.kind==Oval)||!meetFast())return meet(s,o,d,.001,to,x,n);
    Unit3 unit;
    if(!unit3(s,o-s.c,d,unit))return meet(s,o,d,.001,to,x,n);
    P p=point(unit.p),v=point(unit.d);
    Span span;
    if(s.kind!=Oval){
        span.plane({0,1,0},1,p,v);span.plane({0,-1,0},1,p,v);
        if(!span.ok()||span.a>=to||span.b<=.001)return false;
    }
    if(s.kind==Loft)loftSides(span,s.s,p,v);
    else{
        const Quad r({0,0,0},{1,s.kind==Oval?1.:0.,1});
        double a,b;
        if(!r.span(p,v,a,b))return false;
        if(a>span.a){
            span.a=a;
            if constexpr(!distanceOnly)span.n=r.grad(p+v*a);
        }
        span.b=std::min(span.b,b);
    }
    if(!(span.a>.001&&span.a<span.b&&span.a<to))return false;
    x=span.a;
    if constexpr(!distanceOnly){
        auto m=span.n;
        n=(s.u*(m.x/s.h.x)+s.v*(m.y/s.h.y)+s.w*(m.z/s.h.z)).unit();
    }
    return true;
}
template<bool distanceOnly=false,bool any=false> struct Walker {
    const Forest& f;
    Arrival& h;
    using Way=Forest::Way;
    __attribute__((always_inline)) bool inner(const Copy& e,P o,P d,unsigned key,Way& me,const Part::Wide& w,int k,const Forest::Slope& slope,double old){
        const auto& q=f.part[e.part];
        const auto passes=[&](){return Forest::passes(w,k,o,slope,0,.001,old);};
        const P r=o-e.at;
        const __m256d colX=_mm256_setr_pd(e.u.x,e.v.x,e.w.x,0.),
                      colY=_mm256_setr_pd(e.u.y,e.v.y,e.w.y,0.),
                      colZ=_mm256_setr_pd(e.u.z,e.v.z,e.w.z,0.),
                      scale=_mm256_setr_pd(e.sx,e.sy,e.sz,1.);
        const auto project=[&](P x){
            const auto v=(colX*_mm256_set1_pd(x.x)+colY*_mm256_set1_pd(x.y))+colZ*_mm256_set1_pd(x.z);
            return v;
        };
        auto a=project(r),b=project(d);
        if(_mm256_cmp_pd_mask(scale,_mm256_set1_pd(1.),_CMP_NEQ_UQ)){
            a=_mm256_div_pd(a,scale);b=_mm256_div_pd(b,scale);
        }
        unsigned sub=(key^e.seed)*2654435761u+e.name;
        if(q.wide.empty()){
            if(!passes())return false;
            Found r=h.full();
            if(!f.trace(e.part,point(a),point(b),.001,r,any,sub,&me))return false;
            h.record(r);return true;
        }
        Slopes ray(a,b);
        __m256 t;
        unsigned active=ray.intersect(q.wide[0],high(h.t),t);
        if(!active||!passes())return false;
        return walk(q,ray,sub,&me,active,t);
    }
    template<bool column=false> __attribute__((noinline)) bool walk(const Part& q,const Slopes& ray,unsigned key,const Way* parent,unsigned active,__m256 t,const Column* map=nullptr,int initial=0){
        P o=point(ray.o),d=point(ray.d);
        Forest::Slope slope(d);
        slope.x=ray.inv[0];slope.y=ray.inv[1];slope.z=ray.inv[2];
        Way me{parent,&q,o,d,.001};
        Next pending[Forest::WAITS];int count=0,node=initial;bool hit=false;
        float far=high(h.t);
        const Column::Branch* branch=nullptr;
        if constexpr(column)pending[count++]={map->start,0};
        for(;;){
            if(active){
                auto& w=q.wide[node];
                const auto child=[&](int k){
                    if constexpr(column)if(branch)return branch->target[k];
                    int id=w.child[k];
                    return id>=0?id+(column?Column::limit:0):~(node*8+k);
                };
                int k=__builtin_ctz(active);active&=active-1;
                if(!active)node=child(k);
                else{
                    const int base=count;pending[count++]={child(k),t[k]};
                    for(;active;active&=active-1){
                        k=__builtin_ctz(active);float x=t[k];int j=count++;
                        while(j>base&&pending[j-1].low<x){pending[j]=pending[j-1];--j;}
                        pending[j]={child(k),x};
                    }
                    node=pending[--count].node;
                }
            }else{
                do{
                    if(!count)return hit;
                    --count;
                }while(pending[count].low>far);
                node=pending[count].node;
            }
            if(node>=0){
                if constexpr(column){
                    branch=node<Column::limit?map->branch+node:nullptr;
                    node=branch?branch->node:node-Column::limit;
                }
                active=ray.intersect(q.wide[node],far,t);
                if constexpr(column)if(branch)active&=branch->mask;
                continue;
            }
            const auto& w=q.wide[(~node)>>3];int k=(~node)&7;
            const double prior=h.t;
            const int code=~w.child[k],first=code>>2,end=first+(code&3)+1;
            for(int i=first;i<end;++i){
                me.now=i;int idx=q.order[i];
                if(idx>=0){
                    const Solid& s=q.solid[idx];double limit=h.t;
                    if constexpr(!any){uint64_t raw;std::memcpy(&raw,&limit,8);++raw;std::memcpy(&limit,&raw,8);}
                    P n;double x;
                    if(!convex<distanceOnly>(s,o,d,limit,x,n))continue;
                    if constexpr(!any){
                        if(x==h.t){
                            if constexpr(distanceOnly){if(s.kind!=Tube)continue;}
                            else if(!h.wins(f,s,&me))continue;
                        }else if(!(x<h.t))continue;
                    }
                    if(!Forest::passes(w,k,o,slope,0,.001,prior))continue;
                    h.t=x;
                    if constexpr(!distanceOnly){
                    h.n=n;h.mat=s.mat;
                    if(Forest::houseOn())h.house=0;
                    h.key=s.mat==Sheet||s.mat==Ashlar||s.mat==Lime?key:key*31u+s.name;
                    h.local=o+d*x;h.what=&s;h.owner=key;h.ln=n;
                    }
                }else{
                    const Copy& e=q.copy[-1-idx];const double was=h.t;
                    if(!inner(e,o,d,key,me,w,k,slope,prior)||!(h.t<=was))continue;
                    if constexpr(!distanceOnly){
                    h.n=(e.u*(h.n.x/e.sx)+e.v*(h.n.y/e.sy)+e.w*(h.n.z/e.sz)).unit();
                    if(e.dress)h.mat=dressed(e.dress,h.mat);
                    if(e.house)h.house=e.house;
                    }
                }
                me.was=i;hit=true;if constexpr(any)return true;
            }
            far=high(h.t);
        }
    }
};
template<bool any> inline bool segment(const Forest& f,int root,P o,P d,double& limit){
    const Part& part=f.part[root];
    Slopes ray(vec(o),vec(d));
    if constexpr(!any)if(const Column* cell=Column::at(part,o,d,limit)){
        if(cell->start==Column::none)return false;
        Arrival h{};h.t=limit;
        if(!Walker<true,false>{f,h}.walk<true>(part,ray,1,nullptr,0,_mm256_setzero_ps(),cell))return false;
        limit=h.t;
        return true;
    }
    __m256 t;unsigned active=ray.intersect(part.wide[0],high(limit),t);
    if(!active)return false;
    Arrival h{};h.t=limit;
    if(!Walker<true,any>{f,h}.walk(part,ray,1,nullptr,active,t))return false;
    limit=h.t;
    return true;
}
// Pair an independently generated ray with another one during the
// unbranched part of their traversal. Each half computes the same eight
// slab intervals as Slopes::intersect. A branch, a leaf or an empty mask
// returns both rays to their own depth-first walks at the current node.
struct Tandem {
    __m512 ahead[3],behind[3],inv[3];
    int first[3],second[3];
    static inline __m512 pair(__m256 a,__m256 b){
        return _mm512_insertf32x8(_mm512_castps256_ps512(a),b,1);
    }
    static inline __m512 pair(float a,float b){
        return _mm512_mask_blend_ps(0xff00,_mm512_set1_ps(a),_mm512_set1_ps(b));
    }
    Tandem(const Slopes& x,const Slopes& y):
        first{x.nearX,x.nearY,x.nearZ},second{y.nearX,y.nearY,y.nearZ}{
        for(int i=0;i<3;i++){
            ahead[i]=pair(x.ahead[i],y.ahead[i]);
            behind[i]=pair(x.behind[i],y.behind[i]);
            inv[i]=pair(x.rcp[i],y.rcp[i]);
        }
    }
    template<bool matching> inline unsigned test(const Part::Wide& w,float far,__m512& t)const{
        auto side=[&](int a,int b){
            if constexpr(matching)return _mm512_broadcast_f32x8(_mm256_load_ps(w.side[a]));
            return pair(_mm256_load_ps(w.side[a]),_mm256_load_ps(w.side[b]));
        };
        auto into=[&](int i){return (side(first[i],second[i])-ahead[i])*inv[i];};
        auto leave=[&](int i){return (side(2*i+3-first[i],2*i+3-second[i])-behind[i])*inv[i];};
        t=_mm512_max_ps(_mm512_max_ps(into(0),into(1)),into(2));
        t=_mm512_max_ps(t*_mm512_set1_ps(.9999994f),_mm512_set1_ps(.001f*.999999f));
        __m512 out=_mm512_min_ps(_mm512_min_ps(leave(0),leave(1)),leave(2));
        out=_mm512_min_ps(out*_mm512_set1_ps(1.0000006f),_mm512_set1_ps(far));
        return _mm512_cmp_ps_mask(t,out,_CMP_LE_OQ);
    }
    template<bool matching> static inline void begin(const Forest& f,const Part& q,Ray& a,Ray& b,double far){
        a.hit=Arrival{};a.hit.t=far;
        b.hit=Arrival{};b.hit.t=far;
        Slopes x(vec(a.on),vec(a.to)),y(vec(b.on),vec(b.to));
        Tandem check(x,y);
        int node=0;
        for(;;){
            __m512 t;
            const auto& w=q.wide[node];
            unsigned mask=check.test<matching>(w,high(far),t);
            unsigned l=mask&255,r=mask>>8;
            if(l&&l==r&&(l&(l-1))==0){
                int sub=w.child[__builtin_ctz(l)];
                if(sub>=0){node=sub;continue;}
            }
            a.wall=l&&Walker<>{f,a.hit}.walk(q,x,1,nullptr,l,_mm512_castps512_ps256(t),nullptr,node);
            b.wall=r&&Walker<>{f,b.hit}.walk(q,y,1,nullptr,r,_mm512_extractf32x8_ps(t,1),nullptr,node);
            return;
        }
    }
};
inline void trace(const Forest& f,int root,Ray* row,int count,double far){
    const Part& part=f.part[root];
    auto solo=[&](int i){
        auto& e=row[i];auto& h=e.hit;
        h=Arrival{};h.t=far;
        if(part.wide.empty()){Found q;q.t=far;e.wall=f.trace(root,e.on,e.to,.001,q);h.record(q);return;}
        Slopes ray(vec(e.on),vec(e.to));
        __m256 t;unsigned active=ray.intersect(part.wide[0],high(far),t);
        e.wall=active&&Walker<>{f,h}.walk(part,ray,1,nullptr,active,t);
    };
    if(part.wide.empty()||count<6){for(int i=0;i<count;++i)solo(i);return;}
    int pending[4]={};
    for(int i=0;i<count;i++){
        P d=row[i].to;
        int key=int(d.x<=-1.e-14)+2*int(d.z<=-1.e-14);
        if(int j=pending[key]){
            pending[key]=0;
            Tandem::begin<false>(f,part,row[i],row[j-1],far);
        }else pending[key]=i+1;
    }
    for(int j:pending)if(j)solo(j-1);
}

}
#pragma clang attribute pop
}
#ifdef __AVX2__
namespace {
// One 8 x 2 footprint scan. The path for every pixel must preserve the order
// of visits, as a surface may contribute to the ordered subpixel list without
// having won the centre sample. Separate conflicting masks at overlaps.
namespace eyeSpan90 {
using namespace civ;
using Bits=unsigned;
constexpr int N=16;
constexpr double from=.02;
struct Beam {
    P eye,unit;
    alignas(32) double sample[3][N],iv[3][N],len[N];
    P dir(int i)const{return {sample[0][i],sample[1][i],sample[2][i]};}
    Bits wide=0;__mmask16 negative[3];
    bool contained=false;
    int reachAxis=0;
    float dotBound=0;
    alignas(32) float nearSlope[3][N],farSlope[3][N];
    // Two rounded representations of the exact origins, in the same order as
    // the front and back reciprocal products in Forest::trace8.
    float plus[3],minus[3];alignas(32) float foot[N];
    struct Projected {
        alignas(32) float t[N];
        Bits active;
        int k;
    };
    void project(const Part::Wide& w,int k,Bits mask,const float* maxZ,Projected& child)const{
        // A fixed split among the axes avoids repeating six per-lane
        // signs at each node. A packet straddling zero uses exact masks.
        auto lower=[&](int j){
            auto v=_mm512_loadu_ps(nearSlope[j]);
            auto a=_mm512_set1_ps(w.side[j][k]-plus[j]);
            auto b=_mm512_set1_ps(w.side[j+3][k]-minus[j]);
            return _mm512_mask_blend_ps(negative[j],a,b)*v;
        };
        auto upper=[&](int j){
            auto v=_mm512_loadu_ps(farSlope[j]);
            auto a=_mm512_set1_ps(w.side[j+3][k]-minus[j]);
            auto b=_mm512_set1_ps(w.side[j][k]-plus[j]);
            return _mm512_mask_blend_ps(negative[j],a,b)*v;
        };
        auto v=_mm512_max_ps(_mm512_max_ps(lower(0),lower(1)),lower(2));
        auto u=_mm512_min_ps(_mm512_min_ps(upper(0),upper(1)),upper(2));
        auto lo=_mm512_max_ps(v*_mm512_set1_ps(.9999994f),_mm512_set1_ps(float(from)*.999999f));
        auto hi=_mm512_min_ps(u*_mm512_set1_ps(1.0000006f),_mm512_loadu_ps(maxZ));
        _mm512_storeu_ps(child.t,lo);
        child.active=_mm512_mask_cmp_ps_mask(mask,lo,hi,_CMP_LE_OQ);child.k=k;
    }
};
template<bool centre> struct Scan {
    const Forest& f;
    const double* px;
    Found* hits;
    slim::List* lists;
    Bits retry=0;
    alignas(32) float maxZ[N];
    alignas(64) double closest[N];
    static constexpr int limit=80;
    // The projected centre and every slit/thin decision refer to the current
    // copy's frame. No frame or depth cache survives beyond this call.
    Bits leaf(const Part& q,const Part::Wide& w,int k,const Beam& r,unsigned key,int depth,Bits live){
        const int c=~w.child[k],end=(c>>2)+(c&3)+1;
        Bits centres=0,changed=0;
        const double org[3]={r.eye.x,r.eye.y,r.eye.z};
        for(int i=0;i<N;i+=8){
            if(!((live>>i)&255u))continue;
            auto begin=_mm512_set1_pd(from);
            auto end=_mm512_loadu_pd(closest+i);
            for(int j=0;j<3;j++){
                auto d=_mm512_loadu_pd(r.iv[j]+i);
                auto x=d*_mm512_set1_pd(double(w.side[j][k])-org[j]);
                auto y=d*_mm512_set1_pd(double(w.side[j+3][k])-org[j]);
                begin=_mm512_max_pd(begin,_mm512_min_pd(x,y));
                end=_mm512_min_pd(end,_mm512_max_pd(x,y));
            }
            centres|=unsigned(_mm512_cmp_pd_mask(begin,end,_CMP_LE_OQ))<<i;
        }
        centres&=live;
        if constexpr(centre)if(!centres)return 0;

        for(int a=c>>2;a<end;a++){
            const int j=q.order[a];
            if(j<0){
                auto& e=q.copy[~j];
                Bits eligible=live&(r.wide|centres)&~retry;
                if(!eligible)continue;
                int counts[N];
                if constexpr(!centre)for(Bits work=eligible;work;work&=work-1){int i=__builtin_ctz(work);counts[i]=lists[i].n;}
                auto child=visit(e.part,&r,&e,r.eye,nullptr,(key^e.seed)*2654435761u+e.name,depth+1,eligible);
                for(Bits work=eligible&~retry;work;work&=work-1){
                    int i=__builtin_ctz(work);
                    if constexpr(!centre)for(int t=counts[i];t<lists[i].n;t++){
                        auto& y=lists[i].l[t];
                        y.n=(e.u*(y.n.x/e.sx)+e.v*(y.n.y/e.sy)+e.w*(y.n.z/e.sz)).unit();
                        if(e.dress)y.mat=dressed(e.dress,y.mat);
                        y.body.outward(e);
                    }
                    if(!(child&(1u<<i)))continue;
                    Found& h=hits[i];changed|=1u<<i;
                    if constexpr(!centre)for(P& b:h.ax)b=e.u*b.x+e.v*b.y+e.w*b.z;
                    h.n=(e.u*(h.n.x/e.sx)+e.v*(h.n.y/e.sy)+e.w*(h.n.z/e.sz)).unit();
                    if constexpr(!centre){
                        if(e.dress)h.mat=dressed(e.dress,h.mat);
                        if(e.house)h.house=e.house;
                    }
                }
                continue;
            }
            const auto& s=q.solid[j];
            const bool thin=slimMat(s.mat)&&!Forest::joined(q,j)&&(s.kind==Box||s.kind==Cylinder||s.kind==Oval);
            const double gap=size_t(j)<q.gap.size()?q.gap[j]:0.;
            const bool shut=gap>0||slitshut::marked(s);
            for(Bits work=(thin?live:centres)&~retry;work;work&=work-1){
                int i=__builtin_ctz(work);auto bit=1u<<i;
                auto& h=hits[i];
                auto o=r.eye,d=r.dir(i);
                if constexpr(centre){
                    if(!(centres&bit))continue;
                    if(thin){
                        double length=d.size();
                        if(slim::of(s,o,d*(1/length),length,px[i],nullptr))continue;
                    }
                }else if(thin){
                    auto& l=lists[i];
                    slim::Cover v;
                    if(slim::of(s,o,d*(1/r.len[i]),r.len[i],px[i],&v)){
                        if(v.share>.002&&v.t>from&&v.t<h.t){
                            l.add({v.t,v.share,v.n,{0,0,0},s.mat,v.body});
                            if(l.n>=slim::List::Most)retry|=bit;
                        }
                        continue;
                    }
                    if(!(centres&bit))continue;
                }
                double t;P m;float slit=0;
                double to=h.t;unsigned long long u;std::memcpy(&u,&to,8);++u;std::memcpy(&to,&u,8);
                bool hit;
                if(!centre&&shut){
                    slitshut::unit=r.unit;slitshut::wide=px[i];
                    hit=slitshut::meet(s,gap,o,d,from,to,t,m,slit);
                }else hit=meet(s,o,d,from,to,t,m);
                if(!hit)continue;
                if(!(t<h.t)){retry|=bit;continue;}
                changed|=bit;
                h.t=t;h.n=m;h.hit=true;
                if constexpr(!centre){
                h.slit=slit;h.mat=s.mat;
                if(Forest::houseOn())h.house=0;
                h.size=std::max({s.h.x,s.h.y,s.h.z});
                h.key=s.mat==Sheet||s.mat==Ashlar||s.mat==Lime?key:key*31u+s.name;
                h.local=o+d*t;h.what=&s;h.ld=d;h.owner=key;h.ln=m;
                h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};h.hit=true;
                }
                closest[i]=t;maxZ[i]=float(t)*1.0000002f;
            }
        }
        return changed;
    }
    __attribute__((noinline)) Bits node(const Part& q,int pos,const Beam& r,const Bundle& cone,float far,
                         unsigned key,int depth,Bits mask){
        Bits children;
        for(;;){
            if(depth>=limit){retry|=mask;return 0;}
            const auto& w=q.wide[pos];
            children=cone.ask(w,float(from)*.999999f,far);
            if(!children)return 0;
            // Under checked containment, a descendant passing the very
            // same rounded slabs necessarily passed its parent. A unique
            // continuation then needs no lane order or projection. A
            // possible aggregate or thin cutoff keeps the original walk.
            if(!r.contained||(children&(children-1)))break;
            int k=__builtin_ctz(children),child=w.child[k];
            if(child<0)break;
            if(r.wide&&(thinFar()||!q.few.empty())){
                int j=r.reachAxis;
                float span=std::max(std::abs(w.side[j][k]-r.plus[j]),std::abs(w.side[j+3][k]-r.minus[j]));
                float cutoff=span*r.dotBound*(q.few.empty()?.03f:1.f);
                if(!(w.side[j+3][k]-w.side[j][k]>cutoff+1.e-10f))break;
            }
            pos=child;++depth;
        }
        const auto& w=q.wide[pos];
        Beam::Projected next[8];int count=0;
        Bits todo=0;
        const bool groups=q.few.size()>q.wide.size();
        const bool sums=!groups&&!q.few.empty();
        const auto eligible=groups?q.few[q.wide.size()+(unsigned(pos)>>3)].cover[0][pos&7]:0;
        while(children){
            int k=__builtin_ctz(children);children&=children-1;
            auto& out=next[count];
            r.project(w,k,mask,maxZ,out);
            if(!out.active)continue;
            // Put a ray back through its original traversal if a projected
            // hierarchy cut might generate aggregate material coverage.
            if(r.wide&&(thinFar()||sums||groups)){
                float size=0;
                for(int j=0;j<3;j++){
                    float e=w.side[j+3][k]-w.side[j][k];size+=e*e;
                }
                bool canSum=sums||(eligible&(1u<<k));
                Bits inspect=out.active&r.wide;
                if(inspect){
                    float ratio=canSum?1.f:.03f;
                    for(int i=0;i<N;i+=8){
                        if(!(inspect&(255u<<i)))continue;
                        auto foot=_mm256_load_ps(out.t+i)*_mm256_set1_ps(ratio)*_mm256_load_ps(r.foot+i);
                        retry|=inspect&(unsigned(_mm256_movemask_ps(_mm256_cmp_ps(
                            _mm256_set1_ps(size),foot*foot*_mm256_set1_ps(1.00002f),_CMP_LE_OQ)))<<i);
                    }
                }
            }
            todo|=out.active;
            count++;
        }
        if(!count)return 0;
        if(count==1){
            auto& chosen=next[0];
            Bits now=chosen.active&~retry;
            if(!now)return 0;
            int k=chosen.k,p=w.child[k];
            return p<0?leaf(q,w,k,r,key,depth,now):node(q,p,r,cone,far,key,depth+1,now);
        }
        // Front to back at each lane. If two children cover disjoint
        // pixels, both can run immediately. Equal entrances pop the
        // higher child index first. Re-test depth after a closer hit.
        Bits touched=0;
        auto run=[&](Beam::Projected& a,Bits now){
            if(!now)return;
            int k=a.k,p=w.child[k];
            touched|=p<0?leaf(q,w,k,r,key,depth,now):node(q,p,r,cone,far,key,depth+1,now);
        };
        auto valid=[&](Beam::Projected& a,Bits m){
            return _mm512_mask_cmp_ps_mask(m&~retry,_mm512_loadu_ps(a.t),_mm512_loadu_ps(maxZ),_CMP_LE_OQ);
        };
        if(count==2){
            auto& a=next[0];auto& b=next[1];
            Bits behind=_mm512_mask_cmp_ps_mask(a.active&b.active,_mm512_loadu_ps(b.t),_mm512_loadu_ps(a.t),_CMP_LE_OQ);
            run(a,a.active&~behind&~retry);
            run(b,valid(b,b.active));
            if(behind)run(a,valid(a,behind));
            return touched;
        }
        // All minima at once, including sparse rays with different
        // leading children. Each surviving lane advances exactly once
        // per round, until all later candidates are beyond its hit.
        while((todo&=~retry)){
            __m512 best=_mm512_set1_ps(1.e38f);
            __m512i lead=_mm512_set1_epi32(-1);
            for(int j=0;j<count;j++){
                auto& a=next[j];
                auto t=_mm512_loadu_ps(a.t);
                auto use=_mm512_mask_cmp_ps_mask(a.active,t,best,_CMP_LE_OQ);
                best=_mm512_mask_mov_ps(best,use,t);
                lead=_mm512_mask_set1_epi32(lead,use,j);
            }
            todo=0;
            for(int j=0;j<count;j++){
                auto& a=next[j];
                Bits now=valid(a,a.active);
                Bits visit=_mm512_mask_cmpeq_epi32_mask(now,lead,_mm512_set1_epi32(j));
                a.active=now&~visit;
                todo|=a.active;
                run(a,visit);
            }
        }
        return touched;
    }
    __attribute__((noinline)) Bits visit(int p,const Beam* parent,const Copy* e,P eye,const P* directions,
                          unsigned key,int depth,Bits mask){
        const Part& q=f.part[p];if(!mask)return 0;
        if(q.wide.empty()||depth>=limit){retry|=mask;return 0;}
        Beam a;
        if(!e)for(int i=0;i<N;i++)closest[i]=hits[i].t;
        if(e){
            auto r=parent->eye-e->at;
            eye={r.dot(e->u)/e->sx,r.dot(e->v)/e->sy,r.dot(e->w)/e->sz};
            if constexpr(!centre){
            auto U=parent->unit;
            auto length=[&](P x){return std::sqrt(x.x*x.x*U.x*U.x+x.y*x.y*U.y*U.y+x.z*x.z*U.z*U.z);};
            a.unit={length(e->u)/std::abs(e->sx),length(e->v)/std::abs(e->sy),length(e->w)/std::abs(e->sz)};
            }
        }else if constexpr(!centre)a.unit={1,1,1};
        a.eye=eye;
        double org[3]={eye.x,eye.y,eye.z},lo[3]={1e300,1e300,1e300},hi[3]={-1e300,-1e300,-1e300};
        for(int j=0;j<3;j++){
            double room=std::abs(org[j])*3e-7+1e-30;
            a.plus[j]=float(org[j]+room);a.minus[j]=float(org[j]-room);
            if(mask!=0xffffu){
                if(!j)std::memset(a.foot,0,sizeof a.foot);
                for(int i=0;i<N;i++)a.nearSlope[j][i]=a.farSlope[j][i]=0;
            }
        }
        float far=0;const double wide=slim::wide();
        const bool sameScale=!e||(e->sx==1.&&e->sy==1.&&e->sz==1.);
        // Carry eight exact directions through a copy at a time.  The
        // scalar and vector projections use identical multiply/add/divide
        // sequences. Only rays in the subpacket contribute to the cone.
        auto fill=[](double t){return _mm512_set1_pd(t);};
        const auto sign=fill(-0.),low=fill(1.e-14),one=fill(1.);
        const auto first=fill(1.e300),last=fill(-1.e300);
        __m512d mins[3]={first,first,first},maxs[3]={last,last,last};
        for(int i=0;i<N;i+=8){
            __mmask8 bits=mask>>i;
            if(!bits)continue;
            __m512d axes[3];
            if(e){
                auto x=_mm512_loadu_pd(parent->sample[0]+i);
                auto y=_mm512_loadu_pd(parent->sample[1]+i);
                auto z=_mm512_loadu_pd(parent->sample[2]+i);
                auto turn=[&](P v){return (x*fill(v.x)+y*fill(v.y))+z*fill(v.z);};
                axes[0]=turn(e->u);axes[1]=turn(e->v);axes[2]=turn(e->w);
                if(!sameScale){
                    axes[0]=axes[0]/fill(e->sx);
                    axes[1]=axes[1]/fill(e->sy);
                    axes[2]=axes[2]/fill(e->sz);
                }
            }else{
                auto p=directions+i;
                axes[0]=_mm512_setr_pd(p[0].x,p[1].x,p[2].x,p[3].x,p[4].x,p[5].x,p[6].x,p[7].x);
                axes[1]=_mm512_setr_pd(p[0].y,p[1].y,p[2].y,p[3].y,p[4].y,p[5].y,p[6].y,p[7].y);
                axes[2]=_mm512_setr_pd(p[0].z,p[1].z,p[2].z,p[3].z,p[4].z,p[5].z,p[6].z,p[7].z);
            }
            auto L=centre?_mm512_setzero_pd():_mm512_sqrt_pd((axes[0]*axes[0]+axes[1]*axes[1])+axes[2]*axes[2]);
            _mm512_storeu_pd(a.len+i,L);
            auto thickness=_mm512_loadu_pd(px+i);
            auto width=thickness*L;
            _mm256_store_ps(a.foot+i,_mm512_cvtpd_ps(width));
            __mmask8 thin=0;
            if constexpr(!centre){
                auto radii=fill(wide)*thickness*_mm512_loadu_pd(closest+i)*L;
                thin=_mm512_mask_cmp_pd_mask(bits,fill(q.least),radii,_CMP_LT_OQ);
                a.wide|=unsigned(thin)<<i;
            }
            auto foot=_mm512_maskz_mul_pd(thin,width,fill(.5));
            for(int j=0;j<3;j++){
                auto v=axes[j];
                _mm512_storeu_pd(a.sample[j]+i,v);
                auto tiny=_mm512_cmp_pd_mask(_mm512_abs_pd(v),low,_CMP_LT_OQ);
                auto d=_mm512_mask_mov_pd(v,tiny,low);
                auto mid=one/d;
                auto front=mid,back=mid;
                if(thin){
                    auto len=_mm512_abs_pd(d);
                    auto dir=_mm512_or_pd(one,_mm512_and_pd(sign,d));
                    front=dir/(len+foot);
                    back=_mm512_mask_div_pd(mid,thin,dir,_mm512_max_pd(len-foot,fill(1.e-12)));
                }
                _mm256_store_ps(a.nearSlope[j]+i,_mm512_cvtpd_ps(front));
                _mm256_store_ps(a.farSlope[j]+i,_mm512_cvtpd_ps(back));
                _mm512_storeu_pd(a.iv[j]+i,mid);
                auto lo=_mm512_min_pd(front,back),hi=_mm512_max_pd(front,back);
                mins[j]=_mm512_mask_min_pd(mins[j],bits,mins[j],lo);
                maxs[j]=_mm512_mask_max_pd(maxs[j],bits,maxs[j],hi);
            }
        }
        for(int j=0;j<3;j++){
            hi[j]=_mm512_reduce_max_pd(maxs[j]);
            lo[j]=_mm512_reduce_min_pd(mins[j]);
        }
        a.wide&=mask;
        for(Bits work=mask;work;work&=work-1){
            int i=__builtin_ctz(work);
            far=std::max(far,maxZ[i]);
        }
        for(int j=0;j<3;j++)a.negative[j]=_mm512_movepi32_mask(_mm512_castps_si512(_mm512_loadu_ps(a.nearSlope[j])));

        a.contained=::radialQueue88::admitted(q);
        if(a.wide&&a.contained){
            // Every surviving t is at most the outer slab exit on a
            // common axis. Choose the most tightly bounded reciprocal.
            double m=1.e300;
            for(int j=0;j<3;j++){
                double v=std::max(std::abs(hi[j]),std::abs(lo[j]));
                if(v<m)m=v,a.reachAxis=j;
            }
            float w=_mm512_mask_reduce_max_ps(a.wide,_mm512_loadu_ps(a.foot));
            a.dotBound=float(m*w*1.01);
        }
        Bundle cone(org,org,lo,hi);
        return node(q,0,a,cone,far,key,depth,mask);
    }
};
}
}
#endif
namespace civcity {
inline namespace v11 {
using namespace civ;
static int number(const char* name,int usual){const char* p=std::getenv(name);return p?std::atoi(p):usual;}
static int pointing(){static const int on=number("PERI_CIV_POINTS",0);return on;}      // lamps smaller than a pixel. 1: on. 3, only for measuring: small and large bodies black, no points
static int number_(const char* name,int usual){static const int q=number("PERI_CIV_SIGNS",1)?number(name,usual):0;return q;}      // asked once: only for one name, PERI_CIV_NIGHT=0 or PERI_CIV_SIGNS=0 leaves the mirrors as they were
[[noreturn]] static void stop(const std::string& why){std::fprintf(stderr,"PERI_CIV: %s\n",why.c_str());std::exit(9);}       // never a silent empty town
struct Cut {double x,z,ax,az,hx,hz,y,tilt,over=6;};             // land to leave out: middle, axis, half sizes, level of the paving there, slope along the axis, how far above it
struct Floor {double x,z,ax,az,hx,hz,low,high;};                // rectangle on the ground: middle, long axis, half sizes, heights
struct Wish {Make make;P at;double spin;unsigned seed;};          // a `form` line of place.txt
struct Posed {                                                  // one form as it stands in this picture
    std::shared_ptr<const Form> form;P at;double c,s;
    P into(P q)const{return {q.x*c-q.z*s,q.y,q.x*s+q.z*c};}
    P back(P q)const{return {q.x*c+q.z*s,q.y,q.z*c-q.x*s};}
    bool near(P o,P d,double from,double far)const{                // o, d in the form's axes
        const double a[3]={o.x,o.y,o.z},b[3]={d.x,d.y,d.z},l[3]={form->lo.x,form->lo.y,form->lo.z},h[3]={form->hi.x,form->hi.y,form->hi.z};
        for(int i=0;i<3;++i){
            if(std::abs(b[i])<1e-12){if(a[i]<l[i]||a[i]>h[i])return false;continue;}
            const double p=(l[i]-a[i])/b[i],q=(h[i]-a[i])/b[i];from=std::max(from,std::min(p,q));far=std::min(far,std::max(p,q));
        }
        return from<=far;
    }
};
// All forms of a picture with a tree over their boxes, so that a hundred of them cost a ray little.
struct Dry {int cut;double y,tilt;};                              // where the dry floor of a moored boat lies in this picture; cut: its number in the town's list, rising
struct Crowd {
    double sunUp=0;bool nightNow=false;      // the main sun of this moment (sine of its height), and whether it is night: what craft are lit by
    struct Node {P lo,hi;int a,b;};                                    // b<0: forms a..a-b, else the two nodes a and b
    std::shared_ptr<const Crowd> lender;const std::vector<LampSpot>& burns()const{return lender?lender->light:light;}      // made for one eye: its lamps are those of the crowd it comes from
    std::vector<Posed> all;std::vector<Node> node;std::shared_ptr<const std::vector<Dry>> dry;std::vector<LampSpot> light;std::vector<int> airy;      // light: every lamp that is on in this picture; airy: forms that glow in the air
    void add(Posed q){all.push_back(std::move(q));}
    // Of lamps `from` to `to` of a list: the 6 that give most light in a cell of 6 m, for walls seen in wet ground and glass, and the 12 for the gloss of small bulbs in a cell of 12 m. Any thread may ask; the answer depends on nothing but the lamps.
    struct Nearby {
        using Best=std::vector<std::pair<float,int>>;std::vector<LampSpot> own;const LampSpot* l;int count,first;bool all;std::unordered_map<long long,std::vector<int>> grid;struct Shelf {std::mutex gate;std::unordered_map<long long,Best> lit,gloss,litOld,glossOld;};
        static size_t keep(){static const size_t n=[]{const char* q=std::getenv("PERI_CIV_NEARSLIM");const long v=q?std::atol(q):0;return size_t(v<=0?0:v==1?1024:v);}();return n;}      // PERI_CIV_NEARSLIM: near-keep.py
        mutable std::array<Shelf,64> shelf;
        static long long key(int x,int y,int z){return ((long long)x*1000003+(long long)z)*1009+(long long)y;}static int at(double x,double w){return int(std::floor(x/w));}
        // spots: lamps that stay where they are for good, or a copy of those that don't. first: number of the first one in the crowd's list. all_: big ones have a gloss too
        Nearby(const LampSpot* spots,int n,int first_,bool all_,bool copy):l(spots),count(n),first(first_),all(all_){if(copy){own.assign(spots,spots+n);l=own.data();}for(int i=0;i<n;++i)grid[key(at(l[i].at[0],12),at(l[i].at[1],12),at(l[i].at[2],12))].push_back(i);}
        static double most(const LampSpot& q){return std::max({q.power[0],q.power[1],q.power[2]});}
        Best find(int cx,int cy,int cz,bool lit)const{                 // in the cell's own numbers
            const double W=lit?6:12;const P c{(cx+.5)*W,(cy+.5)*W,(cz+.5)*W};Best all_;const int gx=at(c.x,12),gy=at(c.y,12),gz=at(c.z,12),k=lit?3:4,ky=lit?3:1;
            for(int x=-k;x<=k;++x)for(int y=-ky;y<=ky;++y)for(int z=-k;z<=k;++z){const auto g=grid.find(key(gx+x,gy+y,gz+z));if(g==grid.end())continue;for(int n:g->second){
                const LampSpot& q=l[n];const double m=most(q);const P e=c-P{q.at[0],q.at[1],q.at[2]};const double rr=e.dot(e);
                if(lit){const double r=std::min({24.,double(q.reach),std::sqrt(m/.002)});const int kk=int(std::ceil(r/6));if(rr>(r+5.2)*(r+5.2)||std::abs(cx-at(q.at[0],6))>kk||std::abs(cy-at(q.at[1],6))>kk||std::abs(cz-at(q.at[2],6))>kk)continue;all_.push_back({float(m/(rr+9)),n+first});}
                else{if(!all&&q.size>.1f)continue;const int kk=m>.02?4:2;if(std::abs(cx-at(q.at[0],12))>kk||std::abs(cy-at(q.at[1],12))>1||std::abs(cz-at(q.at[2],12))>kk)continue;all_.push_back({float(m/(rr+36)),n+first});}}}
            const size_t n=std::min<size_t>(lit?6:12,all_.size());std::partial_sort(all_.begin(),all_.begin()+std::ptrdiff_t(n),all_.end(),[](const auto& a,const auto& b){return a.first!=b.first?a.first>b.first:a.second<b.second;});all_.resize(n);if(keep())all_.shrink_to_fit();return all_;}
        void ask(P p,bool lit,std::array<std::pair<float,int>,24>& to,int& n)const{
            const double W=lit?6:12;const int x=at(p.x,W),y=at(p.y,W),z=at(p.z,W);const long long id=key(x,y,z);Shelf& s=shelf[size_t((unsigned long long)(id*0x9E3779B97F4A7C15ull)>>58)];std::lock_guard<std::mutex> hold(s.gate);auto& map=lit?s.lit:s.gloss;auto q=map.find(id);
            if(q==map.end()&&keep()){auto& old=lit?s.litOld:s.glossOld;Best b;const auto o=old.find(id);if(o!=old.end()){b=std::move(o->second);old.erase(o);}else b=find(x,y,z,lit);if(map.size()>=keep()){old=std::move(map);map=std::unordered_map<long long,Best>();}q=map.emplace(id,std::move(b)).first;}
            if(q==map.end())q=map.emplace(id,find(x,y,z,lit)).first;for(const auto& e:q->second)to[size_t(n++)]=e;}
    };
    size_t bulbs=0;std::shared_ptr<const Nearby> town,mine;             // bulbs: the first so many of light are lamps of the houses and streets, the rest signs and stalls; of those only the small ones have a gloss
    void spread(const std::vector<LampSpot>& fixed,std::shared_ptr<const Nearby> known=nullptr){                    // cheap: only sorts the lamps into a grid, those of the town once for good
        town.reset();if(known)town=std::move(known);else if(bulbs&&bulbs==fixed.size()){static std::mutex gate;static std::shared_ptr<const Nearby> kept;static const LampSpot* of=nullptr;static size_t n=0;std::lock_guard<std::mutex> hold(gate);if(!kept||of!=fixed.data()||n!=fixed.size()){kept=std::make_shared<Nearby>(fixed.data(),int(fixed.size()),0,true,false);of=fixed.data();n=fixed.size();}town=kept;}
        else if(bulbs)town=std::make_shared<Nearby>(light.data(),int(bulbs),0,true,true);      // shops with hours of their own: only some of the town's lamps burn
        mine=light.size()>bulbs?std::make_shared<Nearby>(light.data()+bulbs,int(light.size()-bulbs),int(bulbs),false,true):nullptr;}
    struct Few {std::array<int,12> n;int count=0;const int* begin()const{return n.data();}const int* end()const{return n.data()+count;}};
    Few nearest(P p,bool lit)const{std::array<std::pair<float,int>,24> a;int n=0;if(town)town->ask(p,lit,a,n);if(mine)mine->ask(p,lit,a,n);std::sort(a.begin(),a.begin()+n,[](const auto& x,const auto& y){return x.first!=y.first?x.first>y.first:x.second<y.second;});Few f;f.count=std::min(n,lit?6:12);for(int i=0;i<f.count;++i)f.n[size_t(i)]=a[size_t(i)].second;return f;}
    static Box3 around(const Posed& q){
        Box3 r;for(int i=0;i<8;++i){const P c=q.at+q.back({i&1?q.form->hi.x:q.form->lo.x,i&2?q.form->hi.y:q.form->lo.y,i&4?q.form->hi.z:q.form->lo.z});r.add(c,c);}return r;
    }
    int split(int a,int e){
        const int me=int(node.size());node.push_back({});Box3 r;for(int i=a;i<e;++i){const Box3 q=around(all[i]);r.add(q.lo,q.hi);}
        Node n{r.lo-P{.001,.001,.001},r.hi+P{.001,.001,.001},a,a-e};
        if(e-a>2){
            const bool x=r.hi.x-r.lo.x>r.hi.z-r.lo.z;const int m=(a+e)/2;
            std::nth_element(all.begin()+a,all.begin()+m,all.begin()+e,[&](const Posed& p,const Posed& q){return x?p.at.x<q.at.x:p.at.z<q.at.z;});n.a=split(a,m);n.b=split(m,e);
        }
        node[me]=n;return me;
    }
    wide::Tree eight;                                                  // the same boxes, eight to a node: PERI_CIV_WIDE=1
    int core=0;void close(){core=int(std::stable_partition(all.begin(),all.end(),[](const Posed& q){return (q.form->hi-q.form->lo).size()<1500;})-all.begin());if(!core)return;split(0,core);if(wide::on()){eight.clear();for(size_t i=0;i<size_t(core);++i){const Box3 b=around(all[i]);eight.add(int(i),b.lo,b.hi);}eight.close();}}      // core: forms in the tree; the others span the whole section
    unsigned long long serial=[]{static std::atomic<unsigned long long> n{0};return ++n;}();
    // true: nothing of the forms outside the tree lies within far of o
    bool away(P o,double far)const{struct Last {unsigned long long of=0;P at;double r=0;};static thread_local Last q;if(!(far<250))return false;const double x=o.x-q.at.x,y=o.y-q.at.y,z=o.z-q.at.z,s=x*x+y*y+z*z,left=q.r-far;
        if(q.of==serial){if(left>0&&s<left*left)return true;if(s<.25)return false;}double r=1e9;for(size_t i=size_t(core);i<all.size()&&r>0;++i)r=std::min(r,all[i].form->clear(all[i].into(o-all[i].at)));q.of=serial;q.at=o;q.r=r;return far<r;}
    // Boxes made anew after forms were exchanged one for one; the order of the forms stays, so numbers kept elsewhere (airy) stay right.
    void refit(){for(size_t i=node.size();i-->0;){Node& n=node[i];Box3 r;if(n.b<0){for(int k=n.a;k<n.a-n.b;++k){const Box3 q=around(all[size_t(k)]);r.add(q.lo,q.hi);}n.lo=r.lo-P{.001,.001,.001};n.hi=r.hi+P{.001,.001,.001};}else for(const int k:{n.a,n.b}){const Node& c=node[size_t(k)];if(k==n.a){n.lo=c.lo;n.hi=c.hi;}else{n.lo={std::min(n.lo.x,c.lo.x),std::min(n.lo.y,c.lo.y),std::min(n.lo.z,c.lo.z)};n.hi={std::max(n.hi.x,c.hi.x),std::max(n.hi.y,c.hi.y),std::max(n.hi.z,c.hi.z)};}}}
        if(wide::on()){eight.clear();for(size_t i=0;i<size_t(core);++i){const Box3 b=around(all[i]);eight.add(int(i),b.lo,b.hi);}eight.close();}}
    bool empty()const{return all.empty();}
    // use(form) for every form whose box may be met; it may shorten far, and ends the walk by returning true.
    template<bool Wide=false,class Use> bool walk(P o,P d,double from,const double& far,Use use)const{      // Wide: points of light may show beside their form
        craft::sunHigh=sunUp;ships::night=nightNow;
        if(size_t(core)<all.size()&&(Wide||!away(o,far)))for(size_t i=size_t(core);i<all.size();++i)if(use(all[i]))return true;if(!core)return false;if(eight.ready()&&wide::Tree::fits(o))return eight.walk(o,d,from,far,[&](int i){return use(all[size_t(i)]);});
        const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);int st[64],n=0;st[n++]=0;
        while(n){
            const Node& c=node[st[--n]];const double ax=(c.lo.x-o.x)*ix,bx=(c.hi.x-o.x)*ix,ay=(c.lo.y-o.y)*iy,by=(c.hi.y-o.y)*iy,az=(c.lo.z-o.z)*iz,bz=(c.hi.z-o.z)*iz;
            if(std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from})>std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far}))continue;
            if(c.b>=0){st[n++]=c.a;st[n++]=c.b;continue;}
            for(int i=c.a;i<c.a-c.b;++i)if(use(all[i]))return true;
        }
        return false;
    }
};
static bool stairBlocks(){static const bool on=[]{const char* n=std::getenv("PERI_CIV_STAIR");return n&&*n=='1';}();return on;}      // steps as blocks of their own
// PERI_CIV_WASH=1 with PERI_CIV_AFLOAT=1: moored boats lie in every picture as its own time wants it (moor, below) instead of being moved in the town all pictures share.
static bool ownFleet(){static const bool on=[]{const char* n=std::getenv("PERI_CIV_WASH");return n&&*n&&*n!='0'&&civ::Fleet::on();}();return on;}
static bool setts(){static const bool on=[]{const char* n=std::getenv("PERI_CIV_SETT");return n&&*n=='1';}();return on;}
struct Place {
    std::unordered_map<int,std::array<double,2>> pavings;std::unordered_map<unsigned,std::array<double,2>> laidAs;      // kind of stones and age: by number of the way, and by seed of its pattern
    std::unordered_map<unsigned,square::Square> squares;const square::Square* squareOf(unsigned seed)const{if(squares.empty())return nullptr;const auto k=squares.find(seed);return k==squares.end()?nullptr:&k->second;}
    void layAs(sett::Lane& q)const{if(laidAs.empty())return;const auto k=laidAs.find(q.seed);if(k!=laidAs.end()){q.kind=int(k->second[0]);q.age=k->second[1];}}
    std::vector<Wish> wishes;Hollows hollows;                      // hollows: halls carved into the land's rock, see civ-hollow.hpp
    int boxFrom=0,boxTo=0;                                        // PERI_CIV_BOXES=2: these solids of the town's own part are stand-ins, drawn pink
    bool standIn(const Solid* s)const{const auto& all=kit.lib.f.part[root].solid;return boxTo>boxFrom&&s&&s>=all.data()+boxFrom&&s<all.data()+boxTo;}
    // EVERY ray that asks for something of ours goes through here: bodies of the kit, and the rock round our halls.
    bool trace(P o,P d,double from,Found& h,bool any=false)const{
        const bool hit=kit.lib.f.trace(root,o,d,from,h,any);if(hollows.empty()||(hit&&any))return hit;
        Found g;g.t=h.t;if(!hollows.rock(o,d,from,g))return hit;h=g;return true;
    }
    // The short rays used by the weathering solver ask only for a distance.
    // Shadows need just the yes/no answer. Keep full hits for camera and
    // material queries, and use the original walker for layered geometry.
    template<bool any> bool segment(P o,P d,Found& h)const{
        if(!hollows.empty()||h.hit||h.what||h.t<.001||slim::take||slim::eye>0||slitshut::wide>0||
           !::radialQueue88::enabled()||::radialQueue88::mobileRoot()||kit.lib.f.part[root].wide.empty())
            return trace(o,d,.001,h,any);
        bool got=::radialQueue88::walk88::segment<any>(kit.lib.f,root,o,d,h.t);

        return got;
    }
    std::unordered_map<int,char> beneath;                               // of these: the longer ones 3 cm lower, seen only in the wedge at a bend
    struct Paved {way::Ground g;double phase=0;int as=-1,kind=0;double shift=0;int yard=-1;};std::vector<std::vector<std::array<double,4>>> yards;              // phase: makes `along` count from the start of the way, whatever the picture's middle; as: a wedge between two pieces wears the pattern of this one
    std::unordered_map<int,Paved> grounds;                        // paving: solid of the town's own part -> its way
    // PERI_CIV_SEAMS=1: where two paving fields meet. Along every edge of a plate, every 25 cm: is this plate the one seen just inside, and another field, at the same height within 6 cm, the one seen just outside?
    // Then a border course lies along the edge, on this field; on the other one if this is a square, which has a rule of its own.
    std::unordered_map<int,std::vector<sett::Seam>> seams;
    void findSeams(){
        if(!sett::seamed())return;const auto start=std::chrono::steady_clock::now();const auto& all=kit.lib.f.part[size_t(root)].solid;struct Plate {int n;unsigned field;bool own,square;int drain;double half;};std::vector<Plate> L;std::unordered_map<long long,std::vector<int>> at;
        for(const auto& g:grounds){const Paved& p=g.second;const Solid& q=all[size_t(g.first)];if(p.kind||p.g.stairs||q.kind!=Box||q.v.y<.95||p.g.seed>>24)continue;L.push_back({g.first,p.g.seed,!beneath.count(g.first),!!squareOf(p.g.seed),p.g.half<.75?0:p.g.right==way::House?1:p.g.left==way::House?-1:p.g.half>1?1:0,p.g.half});}      // drain as in settLane
        std::sort(L.begin(),L.end(),[](const Plate& a,const Plate& b){return a.n<b.n;});      // the same order in every process
        const auto key=[](double x,double z){return (long long)std::floor(x/4)*1000003+(long long)std::floor(z/4);};
        for(size_t i=0;i<L.size();++i){const Solid& q=all[size_t(L[i].n)];const double X=std::abs(q.u.x)*q.h.x+std::abs(q.w.x)*q.h.z+.3,Z=std::abs(q.u.z)*q.h.x+std::abs(q.w.z)*q.h.z+.3;
            for(double x=std::floor((q.c.x-X)/4)*4;x<=q.c.x+X;x+=4)for(double z=std::floor((q.c.z-Z)/4)*4;z<=q.c.z+Z;z+=4)at[key(x+2,z+2)].push_back(int(i));}
        const auto top=[&](const Solid& q,double x,double z){const P c=q.c+q.v*q.h.y;return c.y-((x-c.x)*q.v.x+(z-c.z)*q.v.z)/q.v.y;};
        const auto seen=[&](double x,double z,double y,double& high){int best=-1;high=-1e9;const auto c=at.find(key(x,z));if(c==at.end())return best;
            for(int i:c->second){const Solid& q=all[size_t(L[size_t(i)].n)];const double h=top(q,x,z);if(h>y+.5||h<y-.5||h<=high)continue;const P d=P{x,h,z}-q.c;if(std::abs(d.dot(q.u))>q.h.x||std::abs(d.dot(q.w))>q.h.z)continue;high=h;best=i;}return best;};
        struct Line {P a,d;double len;unsigned field;double deep;};std::vector<std::vector<Line>> per(L.size());std::atomic<size_t> next{0};std::vector<std::thread> crew;
        for(unsigned w=0;w<std::max(1u,std::thread::hardware_concurrency());++w)crew.emplace_back([&]{for(size_t from_;(from_=next.fetch_add(256))<L.size();)for(size_t i=from_;i<std::min(L.size(),from_+256);++i){auto& lines=per[i];if(!L[i].own)continue;const Solid& q=all[size_t(L[i].n)];const P c=q.c+q.v*q.h.y;
            for(int e=0;e<4;++e){const P out=e==0?q.u:e==1?q.w:e==2?q.u*-1.:q.w*-1.,run=e==0?q.w*-1.:e==1?q.u:e==2?q.w:q.u*-1.;const double far=e&1?q.h.z:q.h.x,half=e&1?q.h.x:q.h.z;      // the field lies on the side (dt, -ds) of run, seen in (u, w)
                const int n=std::max(1,int(std::ceil(2*half/.25)));const double each=2*half/n;const P first=c+out*far-run*half;int from=-1,how=0;unsigned other=0;      // how: 1 course on this field, 2 course on the other one, 3 this field's channel runs along the edge: the other one is only cut, 4 the other's channel: this one is only cut
                const auto end=[&](int to){if(from<0)return;const double a=from*each,l=(to-from)*each;if(l>=.3){const double deep=how<3?sett::border_:0,A=from==0?deep:0,Z=to==n?deep:0;if(how==1||how==4)lines.push_back({first+run*a,run,l,L[i].field,deep});else lines.push_back({first+run*(a+l+Z),run*-1.,l+A+Z,other,deep});if(how==1)lines.push_back({first+run*(a+l),run*-1.,l,other,0});}from=-1;};
                for(int k=0;k<n;++k){const P p=first+run*((k+.5)*each),in=p-out*.07,ot=p+out*.07;double hi,ho;const int A=seen(in.x,in.z,p.y,hi);int on=0;unsigned f=0;
                    if(A==int(i)){const int B=seen(ot.x,ot.z,p.y,ho);if(B>=0&&L[size_t(B)].field!=L[i].field&&std::abs(ho-hi)<.06){const P b=ot-all[size_t(L[size_t(B)].n)].c;const Solid& o=all[size_t(L[size_t(B)].n)];const bool butt=std::abs(std::abs((b-out*.14).dot(o.u))-o.h.x)<.07&&std::abs((b-out*.14).dot(o.u))>o.h.x||std::abs((b-out*.14).dot(o.w))>o.h.z;
                        const Plate& g=L[size_t(B)];f=g.field;const double t=(ot-o.c).dot(o.w)*g.drain;const bool mine=!L[i].square&&(e&1)&&L[i].drain==(e==1?1:-1),its=!g.square&&g.drain&&t>g.half-sett::gutter-.02;
                        on=L[i].square?g.square?0:its?0:2:its?4:mine?g.square?0:3:butt&&!g.square&&f<L[i].field?0:1;}}      // two plates edge to edge: one of the two lays it
                    if(!on||from>=0&&(on!=how||f!=other))end(k);if(on&&from<0){from=k;how=on;other=f;}}
                end(n);}}});
        for(auto& t:crew)t.join();std::vector<Line> lines;for(const auto& q:per)lines.insert(lines.end(),q.begin(),q.end());      // the same order whatever the threads did
        {   // A stretch that, with all it touches end to end, stays under 1.2 m is a patch, not a course: left out.
            std::vector<int> up(lines.size());for(size_t i=0;i<up.size();++i)up[i]=int(i);const auto root_=[&](int i){while(up[size_t(i)]!=i)i=up[size_t(i)]=up[size_t(up[size_t(i)])];return i;};
            const auto spot=[](double x,double z){return (long long)std::floor(x)*1000003+(long long)std::floor(z);};std::unordered_map<long long,std::vector<std::pair<int,P>>> ends;
            for(size_t i=0;i<lines.size();++i)for(int e=0;e<2;++e){const P p=lines[i].a+lines[i].d*(e?lines[i].len:0);ends[spot(p.x,p.z)].push_back({int(i),p});}
            for(size_t i=0;i<lines.size();++i)for(int e=0;e<2;++e){const P p=lines[i].a+lines[i].d*(e?lines[i].len:0);for(int x=-1;x<2;++x)for(int z=-1;z<2;++z){const auto c=ends.find(spot(p.x+x,p.z+z));if(c==ends.end())continue;for(const auto& o:c->second)if(o.first!=int(i)){const P d=o.second-p;if(d.dot(d)<.35*.35)up[size_t(root_(int(i)))]=root_(o.first);}}}
            std::vector<double> whole(lines.size(),0.);for(size_t i=0;i<lines.size();++i)whole[size_t(root_(int(i)))]+=lines[i].len;std::vector<Line> keep;double lost=0;for(size_t i=0;i<lines.size();++i)if(whole[size_t(root_(int(i)))]>=1.2)keep.push_back(lines[i]);else lost+=lines[i].len;
            std::fprintf(stderr,"PERI_CIV_SEAMS: %zu short patches left out, %.0f m\n",lines.size()-keep.size(),lost);lines.swap(keep);
        }
        size_t many=0;double sum=0;for(const Line& l:lines){sum+=l.len;const P m=l.a+l.d*(l.len/2);std::vector<int> done;
            for(double a=0;;a+=2){const P p=l.a+l.d*std::min(a,l.len);for(int i=-1;i<2;++i)for(int j=-1;j<2;++j){const auto c=at.find(key(p.x+.3*i,p.z+.3*j));if(c==at.end())continue;for(int k:c->second){const Plate& g=L[size_t(k)];if(!g.own||g.field!=l.field||std::find(done.begin(),done.end(),k)!=done.end())continue;done.push_back(k);
                const Solid& q=all[size_t(g.n)];if(std::abs(top(q,m.x,m.z)-m.y)>.5)continue;double S=l.d.dot(q.u),T=l.d.dot(q.w);const double z=std::hypot(S,T);if(z<.9)continue;seams[g.n].push_back({l.a.dot(q.u)+grounds.at(g.n).phase,(l.a-q.c).dot(q.w),S/z,T/z,l.len,l.deep});++many;}}if(a>=l.len)break;}}
        std::fprintf(stderr,"PERI_CIV_SEAMS: %zu plates, %zu lines, %.0f m, %zu on plates; %.2f s\n",L.size(),lines.size(),sum,many,std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
    }
    void seamsOf(const Solid* s,sett::Lane& q)const{if(seams.empty())return;const auto k=seams.find(int(s-kit.lib.f.part[size_t(root)].solid.data()));if(k!=seams.end()){q.seam=k->second.data();q.seams=int(k->second.size());}}
    std::unordered_map<long long,std::vector<int>> cutsAt;              // cuts by cells of 16 m
    static long long cell(double x,double z){return (long long)std::floor(x/16)*1000003+(long long)std::floor(z/16);}
    const Paved* ground(const Solid* s)const{
        const auto& all=kit.lib.f.part[root].solid;if(all.empty()||s<all.data()||s>=all.data()+all.size())return nullptr;const auto g=grounds.find(int(s-all.data()));return g==grounds.end()?nullptr:&g->second;
    }
    struct Foot {double x,z,ax,az,hx,hz,level[4];};                    // a house's rectangle and the ground at its corners: front left, front right, back left, back right
    // Age and damp of each house, from `aged AGE DAMP` lines in the order of the houses; `old x z(north) spin half depth low high AGE DAMP` for anything else, a wall or a part of a house: a rectangle placed as `front`, from low to high; the smallest one wins. See civ/worlds/ready-aged-745.
    struct Aged {double age=-1,damp=0;};std::vector<Aged> aged;struct Old {double x,z,s,c,half,deep,low,high;Aged a;};std::vector<Old> olds;std::unordered_map<long long,std::vector<int>> oldAt;
    // `wet x z(north) spin half y_top length amount`: water leaves the stone here, a spout (half under .4) or a coping, a leaking gutter.
    struct Wet {double x,z,s,c,half,top,len,amount;};std::vector<Wet> wets;std::unordered_map<long long,std::vector<int>> wetAt;
    void wetting(wall::Cause& q,P p,P n)const{
        const auto it=wetAt.find(cell(p.x,p.z));if(it==wetAt.end()||std::abs(n.y)>.7)return;
        for(int i:it->second){const Wet& w=wets[size_t(i)];const double dx=p.x-w.x,dz=p.z-w.z,x=dx*w.c-dz*w.s,z=dx*w.s+dz*w.c,D=w.top-p.y;if(D<=0||D>w.len*1.1||std::abs(z)>.30+.2*D||std::abs(x)>w.half+(w.half<.4?.5:0)||n.x*w.s+n.z*w.c>-.5||w.amount*(w.half<.4?2:1)<=q.run*(q.runHalf<.4?2:1))continue;q.run=w.amount;q.runX=x;q.runHalf=w.half;q.runDown=D;q.runLen=w.len;}}
    void closeAges(){for(size_t i=0;i<olds.size();++i){const Old& c=olds[i];const double r=std::hypot(c.half,c.deep);for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)oldAt[cell(x+8,z+8)].push_back(int(i));}
        for(size_t i=0;i<wets.size();++i){const Wet& c=wets[i];const double r=c.half+3;for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)wetAt[cell(x+8,z+8)].push_back(int(i));}}
    // How much this side lies in the shade, by its direction: 32 directions round, 9 slopes, made once.
    double shady(P n)const{
        static const std::array<float,33*9> t=[&]{std::array<float,33*9> q{};const P axis=inside({0,1,0}).unit();for(int i=0;i<=32;++i)for(int j=0;j<9;++j){const double a=2*M_PI*i/32,y=std::clamp(j/4.-1,-.999,.999),r=std::sqrt(1-y*y);q[size_t(j*33+i)]=float(wall::shaded({r*std::cos(a),y,r*std::sin(a)},{0,1,0},axis));}return q;}();
        double u=std::atan2(n.z,n.x)/(2*M_PI);u=(u-std::floor(u))*32;const double v=(std::clamp(n.y,-1.,1.)+1)*4;const int i=std::min(31,int(u)),j=std::min(7,int(v));const double a=u-i,b=v-j;const auto at=[&](int x,int y){return double(t[size_t(y*33+x)]);};
        return (at(i,j)*(1-a)+at(i+1,j)*a)*(1-b)+(at(i,j+1)*(1-a)+at(i+1,j+1)*a)*b;}
    void aging(wall::Cause& q,P p,P n)const{
        if(!wets.empty())wetting(q,p,n);
        if(aged.empty()&&olds.empty())return;const Aged* a=nullptr;double best=1e9;const long long here=cell(p.x,p.z);
        if(oldAt.count(here))for(int i:oldAt.at(here)){const Old& c=olds[size_t(i)];const double x=p.x-c.x,z=p.z-c.z;if(c.half*c.deep<best&&p.y>c.low&&p.y<c.high&&std::abs(x*c.c-z*c.s)<c.half&&std::abs(x*c.s+z*c.c)<c.deep){best=c.half*c.deep;a=&c.a;}}
        if(!a&&!aged.empty()&&feetAt.count(here)){best=1.5;for(int i:feetAt.at(here)){const Foot& f=feet[size_t(i)];const double x=p.x-f.x,z=p.z-f.z,out=std::max({std::abs(x*f.ax+z*f.az)-f.hx,std::abs(z*f.ax-x*f.az)-f.hz,0.});if(out>=best)continue;best=out;a=&aged[size_t(i)];}}
        if(!a||a->age<0)return;const double up_=std::clamp((n.y-.3)/.4,0.,1.);q.age=a->age;q.damp=std::clamp(a->damp*(.05+std::max(shady(n),.5*up_))/.55,0.,1.2);}      // what lies flat keeps its rain, also in the sun
    std::vector<Foot> feet;std::unordered_map<long long,std::vector<int>> feetAt;
    // Metres above the ground at the foot of the house this point belongs to; 1e9 where no house stands. For the stored means: no ray needed.
    double above(P p)const{
        const auto near=feetAt.find(cell(p.x,p.z));if(near==feetAt.end())return 1e9;double best=1.5,high=1e9;       // balconies and eaves reach out up to 1.5 m
        for(int i:near->second){const Foot& f=feet[size_t(i)];const double x=p.x-f.x,z=p.z-f.z,a=x*f.ax+z*f.az,b=z*f.ax-x*f.az,out=std::max({std::abs(a)-f.hx,std::abs(b)-f.hz,0.});if(out>=best)continue;best=out;
            const double u=std::clamp(.5+.5*a/f.hx,0.,1.),v=std::clamp(.5+.5*b/f.hz,0.,1.);high=p.y-((f.level[0]*(1-u)+f.level[1]*u)*(1-v)+(f.level[2]*(1-u)+f.level[3]*u)*v);}
        return high;
    }
    // planned: the house in the plan's own chart (x, street level, -z of the plan; heights above the sea). The kit gets only this, never a place counted from the middle of a picture.
    struct More {int use=-1;double ground[4]={NAN,NAN,NAN,NAN},free=0;bool planned=false;P at;double low=0,own[4]{},spin=0;};
    // Walls at the quay that stand in the damp of the river, see wall::Cause::quay
    struct Shore {double x,z,s,c,half,foot;};std::vector<Shore> shores;std::unordered_map<long long,std::vector<int>> shoreAt;
    static long long shoreCell(double x,double z){return (long long)std::floor(x/16)*1000003+(long long)std::floor(z/16);}
    bool byWater(P p,P out,double& foot,double& corner)const{
        for(int i=-1;i<2;++i)for(int j=-1;j<2;++j){const long long id=shoreCell(p.x+16*i,p.z+16*j);if(!shoreAt.count(id))continue;
            for(int n:shoreAt.at(id)){const Shore& q=shores[size_t(n)];const double dx=p.x-q.x,dz=p.z-q.z,x=dx*q.c-dz*q.s,z=dx*q.s+dz*q.c;
                if(std::abs(x)<q.half+.02&&std::abs(z)<.08&&p.y>q.foot-.3&&p.y<q.foot+2.8&&out.x*q.s+out.z*q.c<-.9){foot=q.foot;corner=std::max(0.,q.half-std::abs(x));return true;}}}
        return false;}
    struct Block {double x,z,low[2],high[2],ax,az,hx,hz;int mat;};      // STAND-IN for a great work of the plan until its real form exists
    shops::List shopList;wares::Plan warePlan;
    std::shared_ptr<pts::Store> small=std::make_shared<pts::Store>();std::vector<More> more;std::vector<size_t> workLamps;std::vector<LampSpot> lamps;                  // from PERI_CIV_EXTRA: `lot` per house in the order of place.txt, `lamp` per street lamp
    // Geometry belongs to the town. Keep the actual body transform
    // beside each of its fixed lamp records before copying the kit.
    // Residual positions preserve tiny lights even in distant parts.
    struct Bulb {float dx[3],u[3],v[3],w[3];int kind;};
    std::vector<Bulb> shapeOfLamp;
    static constexpr double shining=2500;                               // cd/m2 of a lamp's body, a70b2d80e634ea75e allows 100 to 3000; its light follows from its size
    // Colour and strength of a lamp by kind (large hoods in the street are alike, small ones at houses differ) and age (old ones up to a quarter weaker and redder).
    // Smooth in the planet's own coordinates: the same lamp has the same colour in every picture, wherever that picture's middle lies.
    // PERI_CIV_LAMPLUX: how much brighter the lamp at this spot burns than its body's size says; 1 for everything that is not a street lamp.
    static bool lampLux(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_LAMPLUX");return q&&*q=='1';}();return on;}
    std::unordered_map<long long,std::vector<std::array<double,4>>> strong;static long long meter(double x,double z){return (long long)std::floor(x)*1000003+(long long)std::floor(z);}
    void strengthen(P foot,P to,double high,double lumens){
        if(!lampLux())return;const double under=high-.35;double need=(high<=3.4?10:15)*under*under*4*M_PI/1.2;const double has=lumens>0?lumens:M_PI*shining*10.17*.14*.14;const P tip=foot+P{0,high,0}+to*.6;need*=.75+.4*std::abs(std::fmod(std::sin(foot.x*12.9898+foot.z*78.233)*43758.5453,1.));      // no two burn alike: three quarters to 1.15
        if(need>has)strong[meter(tip.x,tip.z)].push_back({tip.x,tip.y,tip.z,need/has});}
    double strength(P q)const{
        if(strong.empty())return 1;for(int i=-1;i<2;++i)for(int j=-1;j<2;++j){const auto c=strong.find(meter(q.x+i,q.z+j));if(c==strong.end())continue;for(const auto& s:c->second)if(std::abs(s[0]-q.x)<.45&&std::abs(s[2]-q.z)<.45&&q.y<s[1]+.1&&q.y>s[1]-1.2)return s[3];}return 1;}
    P tint(P local,double size)const{return tint_(local,size)*strength(local);}
    P tint_(P local,double size)const{
        const P q=origin+outside(local);const auto wave=[&](double a,double b,double c,double long_){return .5+.5*std::sin((q.x*a+q.y*b+q.z*c)/long_);};
        const double kind=.5*wave(.61,.33,.72,1.9)+.5*wave(-.42,.81,.41,3.1),age=wave(.27,-.55,.79,2.3);const P a=size>.13?P{1,.69,.39}:P{1,.60,.29},b=size>.13?P{1,.75,.46}:P{1,.82,.64};
        P c=a+(b-a)*kind;c={c.x,c.y*(1-.06*age),c.z*(1-.14*age)};return c*((1-.25*age)/(.2126*c.x+.7152*c.y+.0722*c.z));
    }
    void lampsOf(int which,P at,P u,P v,P w,int deep=0){                 // every glowing body of the kit, wherever it hangs
        const Part& q=kit.lib.f.part[size_t(which)];
        for(const Solid& s:q.solid)if(s.mat==Lamp){
            const double k=std::cbrt(u.size()*v.size()*w.size()),a=s.h.x*k,b=s.h.y*k,c=s.h.z*k;
            const double area=s.kind==Oval?4*M_PI*std::pow((std::pow(a*b,1.6)+std::pow(a*c,1.6)+std::pow(b*c,1.6))/3,1/1.6):8*(a*b+a*c+b*c);
            const P p=at+u*s.c.x+v*s.c.y+w*s.c.z,power=tint(p,std::max({s.h.x,s.h.y,s.h.z}))*(M_PI*shining*area/(4*M_PI)/250);
            P give=power;if(s.kind==Cylinder){workLamps.push_back(lamps.size());give=tint(p,std::max({s.h.x,s.h.y,s.h.z}))*(peri::civ::lampvalue::workTube*(2*b/1.2)/(4*M_PI)/250);}lamps.push_back({{float(p.x),float(p.y),float(p.z)},{float(give.x),float(give.y),float(give.z)},float(std::max({a,b,c}))});
            const auto turn=[&](P x){return u*x.x+v*x.y+w*x.z;};
            const P a_=turn(s.u)*s.h.x,b_=turn(s.v)*s.h.y,c_=turn(s.w)*s.h.z;
            const auto& l_=lamps.back();
            shapeOfLamp.push_back({{float(p.x-l_.at[0]),float(p.y-l_.at[1]),float(p.z-l_.at[2])},
                       {float(a_.x),float(a_.y),float(a_.z)},{float(b_.x),float(b_.y),float(b_.z)},
                       {float(c_.x),float(c_.y),float(c_.z)},s.kind==Oval?1:s.kind==Cylinder?2:0});
            if(pointing()){                                             // the same brightness as the body has in trace()
                const bool tube=s.kind==Cylinder;const P face=tint(p,std::max({s.h.x,s.h.y,s.h.z}))*((tube?double(peri::civ::lampvalue::tubeBrightness(float(peri::civ::lampvalue::workTube*(2*s.h.y/1.2)),float(s.h.x),float(2*s.h.y))):shining)*M_PI/250),half=v*s.h.y;const double r=s.kind==Oval?std::max({a,b,c}):std::sqrt(a*a+b*b+c*c);
                small->bulb.push_back({{float(p.x),float(p.y),float(p.z)},{float(face.x),float(face.y),float(face.z)},{float(half.x),float(half.y),float(half.z)},float(r),float(std::max({s.h.x,s.h.y,s.h.z})),float(tube?M_PI*a*b:M_PI*r*r*1.0201),int(lamps.size()-1),tube});
            }
            // Under a hood (Houses2::hood: body .85 r, r, .85 r; opening 2 r wide, .35 r below the middle) the metal inside sends light down too.
            // It catches .59 of the body's light; dark bronze returns about .12 of that, a quarter meets the body again: .2 of the body's own strength straight down. White enamel would give over 1.
            if(s.kind==Oval&&s.h.x==s.h.z&&std::abs(s.h.x-.85*s.h.y)<1e-6){
                const P down=v.unit()*-1.,o=p+down*(.35*b);LampSpot l{{float(o.x),float(o.y),float(o.z)},{float(power.x*.2),float(power.y*.2),float(power.z*.2)},float(1.9*b)};
                l.aim[0]=float(down.x);l.aim[1]=float(down.y);l.aim[2]=float(down.z);l.edge=0;l.full=1;l.reach=12;lamps.push_back(l);shapeOfLamp.emplace_back(); // returned light from the hood has no second body
            }
        }
        if(deep<12)for(const Copy& c:q.copy){const auto turn=[&](P e){return u*e.x+v*e.y+w*e.z;};lampsOf(c.part,at+turn(c.at),turn(c.u*c.sx),turn(c.v*c.sy),turn(c.w*c.sz),deep+1);}
    }
    // A street lamp: post or wall bracket, arm, hood, and the glowing body under it.
    // Lumens of a hood lamp of size r at the brightness `shining`: 4 pi * shining * area / 4 with area = 10.17 r r for its body.
    static double lampSize(double lumens){return lumens>0?std::sqrt(lumens/(M_PI*shining*10.17)):.14;}
    std::unordered_map<int,int> kinds;                                  // ways that are not paved: number, kind
    static void streetLamp(Build& b,P foot,P to,double high,bool post,double lumens=0){
        const P top=foot+P{0,high,0},tip=top+to*.6;if(post){b.rod(foot-P{0,.3,0},top,.045,Dark);b.rod(foot-P{0,.1,0},foot+P{0,.35,0},.08,Dark);}
        b.rod(top-(post?P{0,.02,0}:to*.05),tip,.025,Dark);b.rod(top-P{0,.45,0}+(post?P{0,0,0}:to*.0),top+to*.35,.015,Dark);b.rod(tip,tip-P{0,.12,0},.015,Dark);const double r=lampSize(lumens);Houses2::hood(b,tip-P{0,lumens>0?.12+1.857143*r:.38,0},r);
    }
    HouseKit kit{1};civ::Fleet fleet;struct HullAs {unsigned key=0,house=0;int dress=0;};std::vector<HullAs> hullAs;int root=-1,clear=-1;P origin,east,up,north;double zero=0;struct {int number=-1,slab=-1;P end,along;double run=0;unsigned seed=0;} before;std::vector<Floor> floors;std::vector<Cut> cuts,homes;Box3 box;
    P inside(P q)const{return {q.dot(east),q.dot(up),q.dot(north)};}
    P outside(P q)const{return east*q.x+up*q.y+north*q.z;}
    // The soil of an unpaved way runs on past its width and down into the land, one sloping body on each side. Ragged where it ends (track.hpp), so nothing has a straight side.
    void banks(Build& b,P a,P e,P f,P upright,P w,double wide,const way::Ground& g,double run,int kind){
        const double c=.894427,s=.447214,l=(e-a).size();const P mid=(a+e)*.5;
        for(int k:{-1,1}){Solid q;q.kind=Box;q.mat=Slab;q.u=f;q.v=upright*c+w*(k*s);q.w=w*c-upright*(k*s);q.h={l/2+.3,.2,track::bank/2};q.c=mid+w*(k*wide/2)+q.w*(k*track::bank/2)-q.v*.2;
            Paved p{g,run+l/2-q.c.dot(f),-1};p.kind=kind;p.shift=k*(wide/2+track::bank/2);grounds.emplace(int(b.all.size()),p);b.all.push_back(q);}
    }
    int kindOf(int code)const{if(kinds.empty())return 0;const auto k=kinds.find(code>>5);return k==kinds.end()||code&1?0:k->second;}
    void way(Build& b,P a,P e,double wide,int code){
        const int kind=kindOf(code);const size_t first=b.all.size();
        const bool stairs=code&1;way::Ground g;g.half=wide/2;g.right=way::Side(code>>1&3);g.left=way::Side(code>>3&3);g.seed=unsigned(code>>5);g.stairs=stairs;   // the plan's left is +w here
        const P d=e-a;const double l=std::hypot(d.x,d.z);if(l<.3)return;const P u{d.x/l,0,d.z/l},w{-u.z,0,u.x};
        const bool on=(before.number==code>>5||(setts()&&!stairs&&before.number>=0))&&(before.end-a).size()<.02;const auto laidHere=pavings.find(code>>5);if(on&&setts()&&!squares.count(before.seed)&&!squares.count(unsigned(code>>5))&&(laidHere==pavings.end()?!laidAs.count(before.seed):laidAs.count(before.seed)&&laidAs[before.seed]==laidHere->second))g.seed=before.seed;if(laidHere!=pavings.end())laidAs[g.seed]=laidHere->second;const double run=on?before.run:0;
        // At a bend a wedge stays open on the outer side: from the middle of the way to both outer corners. Both edges are level and meet here, so a level triangle closes it exactly.
        if(!stairs&&on&&before.slab>=0){
            const P turn=u-before.along;const double k=turn.size();if(k>5e-4){
                const P out=turn*(-1/k);const double deep=wide/2*std::sqrt(1-k*k/4)+.001,half=wide/2*k/2+.0008;
                Solid q;q.kind=Loft;q.mat=Slab;q.c={a.x+out.x*deep/2,a.y-.025,a.z+out.z*deep/2};q.v=out;q.w={0,1,0};q.u=q.v.cross(q.w);q.h={half,deep/2,.025};const double form[8]={.5,1,.5,0,0,0,0,0};std::copy(form,form+8,q.s);
                grounds.emplace(int(b.all.size()),Paved{g,0,before.slab});b.all.push_back(q);
            }
        }
        before.number=code>>5;before.seed=g.seed;before.end=e;before.along=u;before.run=run+l;before.slab=-1;
        const auto slab=[&](P c,P half,P along,P upright,int mat){Solid q;q.kind=Box;q.mat=mat;q.c=c;q.u=along;q.v=upright;q.w=w;q.h=half;if(mat==Slab)grounds.emplace(int(b.all.size()),Paved{g,(g.step?g.mid:run+l/2)-c.dot(along),-1});b.all.push_back(q);};
        if(stairs){
            const int n=std::max(1,int(std::ceil(std::abs(d.y)/.17)));
            for(int i=0;i<n;++i){const double q=(i+.5)/n,top=a.y+d.y*(d.y>0?(i+1.)/n:double(i)/n);if(stairBlocks()){g.step=i+1;g.mid=run+l*q;g.going=l/n+.03;g.front=d.y>0?-1:1;g.drop=std::abs(d.y)/n;}slab({a.x+d.x*q,top-.15,a.z+d.z*q},{l/n/2+.015,.15,wide/2},u,{0,1,0},Slab);}
            g.step=0;                                                    // the numbers above are for the treads only
            // A sloping slab carries the steps, and a stone cheek on each side closes them: no jagged underside, no gaps.
            const double s=d.size(),rise=std::abs(d.y)/n*(l/s);const P f_=d*(1/s),v=w.cross(f_),over=v.y>0?v:v*-1.;
            slab((a+e)*.5-over*.175,{s/2,.175,wide/2},f_,over,Slab);
            for(int k:{-1,1})slab((a+e)*.5+w*(k*(wide/2-.06))+over*((rise+.08-.36)/2),{s/2+.02,(rise+.08+.36)/2,.07},f_,over,Granite);
        }else{
            const double s=d.size();const P f=d*(1/s),v=w.cross(f);const P upright=v.y>0?v:v*-1.;before.slab=int(b.all.size());
            slab((a+e)*.5-upright*.5,{s/2,.5,wide/2},f,upright,Slab);beneath.emplace(int(b.all.size()),1);slab((a+e)*.5-upright*.53,{s/2+.4,.5,wide/2},f,upright,Slab);      // tops meet edge to edge; the longer one, 3 cm lower, closes the wedge at a bend
            if(kind)banks(b,a,e,f,upright,w,wide,g,run,kind);else for(int k:{-1,1})if((k<0?g.left:g.right)==way::Open)slab((a+e)*.5+w*(k*(wide/2-.12))-upright*.02,{s/2,.07,.12},f,upright,Granite);
        }
        if(kind)for(size_t i=first;i<b.all.size();++i)if(const auto p=grounds.find(int(i));p!=grounds.end())p->second.kind=kind;
        floors.push_back({(a.x+e.x)/2,(a.z+e.z)/2,u.x,u.z,l/2,kind?wide*.36:wide/2,std::min(a.y,e.y)-1.2,std::max(a.y,e.y)});
    }
    // One house of the kit, moved to its place in the picture. With PERI_CIV_PRINTS=FILE: number and fingerprint of every house, to compare two pictures.
    std::vector<Copy> build(const Lot& l,const More* m){
#ifdef CIV_KIT_PLAN
        if(!m||!m->planned){fair::once("plan","house "+std::to_string(l.seed)+" has no `plan` line, left out");return {};}
        Lot q=l;q.plan=true;q.at=m->at;q.low=m->low;q.spin=m->spin;for(int i=0;i<4;++i)q.ground[i]=m->own[i];std::vector<Copy> r=kit.at(q,l.at,l.spin);
        static std::FILE* const file=[]{const char* n=std::getenv("PERI_CIV_PRINTS");return n?std::fopen(n,"w"):nullptr;}();
        if(file){
            static const Marks marks(kit.lib.f);unsigned long long k=1469598103934665603ull;const auto add=[&](const void* p,size_t n){for(size_t i=0;i<n;++i)k=(k^static_cast<const unsigned char*>(p)[i])*1099511628211ull;};
            for(const Copy& c:r){add(&c.part,sizeof c.part);add(&c.dress,sizeof c.dress);add(&c.seed,sizeof c.seed);add(&c.sx,sizeof c.sx);add(&c.sy,sizeof c.sy);add(&c.sz,sizeof c.sz);}
            std::fprintf(file,"%u %016llx %016llx %zu\n",l.seed,(unsigned long long)marks(kit.own(q)),k,r.size());std::fflush(file);
        }
        return r;
#else
        (void)m;return kit.at(l);
#endif
    }
    static void block(Build& b,const Block& q){
        const double rise=(q.high[1]-q.high[0])/(2*q.hx),k=std::sqrt(1+rise*rise),tall=q.high[0]-q.low[0];Solid s;s.kind=Box;s.mat=q.mat;s.c={q.x,(q.low[0]+q.low[1]+q.high[0]+q.high[1])/4,q.z};
        s.u=P{q.ax,rise,q.az}*(1/k);s.w={-q.az,0,q.ax};s.v=s.w.cross(s.u);if(s.v.y<0){s.v=s.v*-1.;s.w=s.w*-1.;}s.h={q.hx*k,tall/2/k,q.hz};b.all.push_back(s);
    }
    // A wall that ends in the open gets a pier with a cap; one that runs on, or into a house, needs none.
    struct End {double x,z,low,top,thick,turn,mat;};
    void finish(Build& b,const std::vector<End>& ends,int)const{
        int made=0;std::unordered_map<long long,std::vector<int>> near;const auto block=[](double x,double z){return (long long)std::floor(x/16)*1000003+(long long)std::floor(z/16);};      // houses by squares of 16 m
        for(size_t i=0;i<homes.size();++i){const Cut& c=homes[i];const double r=std::hypot(c.hx+.12,c.hz+.12)+.01;for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)near[block(x+8,z+8)].push_back(int(i));}
        std::unordered_map<long long,std::vector<size_t>> by;const auto cell=[](double x,double z){return (long long)std::floor(x)*1000003+(long long)std::floor(z);};for(size_t i=0;i<ends.size();++i)by[cell(ends[i].x,ends[i].z)].push_back(i);
        for(size_t i=0;i<ends.size();++i){
            const End& e=ends[i];bool open=true;for(int g=0;g<9&&open;++g)if(const auto there=by.find(cell(e.x+g%3-1,e.z+g/3-1));there!=by.end())for(size_t j:there->second)if((j^1)!=i&&j!=i&&std::hypot(ends[j].x-e.x,ends[j].z-e.z)<.45&&std::abs(ends[j].top-e.top)<.6)open=false;
            if(const auto there=near.find(block(e.x,e.z));open&&there!=near.end())for(const int h:there->second){if(!open)break;const Cut& c=homes[size_t(h)];const double p=e.x-c.x,q=e.z-c.z;if(std::abs(p*c.ax+q*c.az)<c.hx+.12&&std::abs(q*c.ax-p*c.az)<c.hz+.12)open=false;}
            if(!open)continue;++made;const P u{std::cos(e.turn),0,std::sin(e.turn)},w{-u.z,0,u.x};const double r=e.thick/2+.06,top=e.top+.17;
            const auto box=[&](double low,double high,double half,int mat){Solid q;q.kind=Box;q.mat=mat;q.c={e.x,(low+high)/2,e.z};q.u=u;q.v={0,1,0};q.w=w;q.h={half,(high-low)/2,half};b.all.push_back(q);};
            box(std::min(e.low,e.top-.5),top,r,int(e.mat));box(top,top+.09,r+.045,Granite);
        }
        std::fprintf(stderr,"PERI_CIV: %zu wall ends, %d of them free, each with a pier\n",ends.size(),made);
    }
    // Wall along an edge: foot and head at both ends, thickness, material.
    void wall(Build& b,const double* v){
        const double dx=v[2]-v[0],dz=v[3]-v[1],l=std::hypot(dx,dz);if(l<.05)return;const P u{dx/l,0,dz/l},w{-u.z,0,u.x};
        const double low=std::min(v[4],v[5]),top=(v[6]+v[7])/2,s=(v[7]-v[6])/l;Solid q;q.kind=Box;q.mat=int(v[9]);static const bool ownFoot=[]{const char* f=std::getenv("PERI_CIV_WALLFOOT");return f&&*f=='1';}();
        if(ownFoot&&std::abs(v[5]-v[4])>.6){                              // foot and head each on their own line: upright at both ends, 25 cm deeper than the plan's foot
            const double f0=v[4]-.25,f1=v[5]-.25,a=std::max(.05,(v[6]-f0)/2),e=std::max(.05,(v[7]-f1)/2),shift=((v[7]+f1)-(v[6]+f0))/4,M=std::max(a,e)+std::abs(shift),t=v[8]/2;Solid r;r.kind=Loft;r.mat=q.mat;
            r.c={(v[0]+v[2])/2,(v[6]+f0+v[7]+f1)/4,(v[1]+v[3])/2};r.u={0,1,0};r.v=u;r.w=r.u.cross(r.v);r.h={M,l/2+.01,M};
            const double form[8]={(a+e)/2/M,t/M,(e-a)/2/M,0,shift/M,0,0,0};std::copy(form,form+8,r.s);b.all.push_back(r);
        }else if(std::abs(v[7]-v[6])<.02){q.c={(v[0]+v[2])/2,(low+top)/2,(v[1]+v[3])/2};q.u=u;q.v={0,1,0};q.w=w;q.h={l/2+.01,(top-low)/2,v[8]/2};b.all.push_back(q);}
        else{                                                            // sloping top: one loft along the wall, an upright section at either end, both on the same level foot
            const double a=(v[6]-low)/2,e=(v[7]-low)/2,M=std::max(a,e)+std::abs(e-a)/2,t=v[8]/2;Solid r;r.kind=Loft;r.mat=q.mat;r.c={(v[0]+v[2])/2,low+(a+e)/2,(v[1]+v[3])/2};r.u={0,1,0};r.v=u;r.w=r.u.cross(r.v);r.h={M,l/2+.01,M};
            const double form[8]={(a+e)/2/M,t/M,(e-a)/2/M,0,(e-a)/2/M,0,0,0};std::copy(form,form+8,r.s);b.all.push_back(r);
        }
        const P f=P{u.x,s,u.z}.unit(),n=P{-u.x*s,1,-u.z*s}.unit();q.w=w;q.c={(v[0]+v[2])/2,top,(v[1]+v[3])/2};
        q.c.y=top+.05;q.u=f;q.v=n;q.h={l/2*std::sqrt(1+s*s)+.01,.06+std::abs(s)*.1,v[8]/2+.04};q.mat=Granite;b.all.push_back(q);      // coping stone
    }
    // Paving level where the plan cuts into the land at (x,z), else a very large number.
    CutGrid cutGrid;                                               // PERI_CIV_CUTGRID=1: the same answer from cells of 2 m, see civ-cutgrid.hpp
    double cut(double x,double z,double* over=nullptr,const std::vector<Dry>* moved=nullptr)const{const auto lie=[&](const Cut& c,int i){Dry r{i,c.y,c.tilt};if(moved&&c.over==1.6){const auto q=std::lower_bound(moved->begin(),moved->end(),i,[](const Dry& a,int b){return a.cut<b;});if(q!=moved->end()&&q->cut==i)r=*q;}return r;};
        if(!cutGrid.slot.empty()){double low=1e9;const auto* near=cutGrid.find(x,z);if(!near)return low;for(int k=near->from;k<near->from+near->count;++k){const int n_=cutGrid.id[size_t(k)];const Cut& c=cuts[size_t(n_)];const double p=x-c.x,q=z-c.z,a=p*c.ax+q*c.az;if(std::abs(a)<=c.hx&&std::abs(q*c.ax-p*c.az)<=c.hz){const Dry l=lie(c,n_);low=std::min(low,l.y+l.tilt*a);if(over)*over=std::max(*over,l.y+l.tilt*a+c.over);}}return low;}
        double low=1e9;const auto near=cutsAt.find(cell(x,z));if(near==cutsAt.end())return low;for(int i:near->second){const Cut& c=cuts[i];const double p=x-c.x,q=z-c.z,a=p*c.ax+q*c.az;if(std::abs(a)<=c.hx&&std::abs(q*c.ax-p*c.az)<=c.hz){const Dry l=lie(c,i);low=std::min(low,l.y+l.tilt*a);if(over)*over=std::max(*over,l.y+l.tilt*a+c.over);}}return low;
    }
    Place(){
        const auto start=std::chrono::steady_clock::now();
        const char* name=std::getenv("PERI_CIV_PLACE");if(!name)stop("PERI_CIV_PLACE is not set");std::FILE* f=std::fopen(name,"r");if(!f)stop(std::string("cannot open ")+name);{bool lost=false;f=fair::open(f,name,true,[](const char* q){return maker(q)!=nullptr;},&lost);if(lost)stop(std::string("no origin or axes in ")+name);}
        char what[32];Build all;int houses=0;
        struct Post {P at,to;double high;bool post;double lumens=0;};std::vector<Post> posts;std::vector<End> ends;std::vector<Block> blocks;struct Grand {std::string name;P at;double spin;};std::vector<Grand> grand;double clear=6;std::unique_ptr<civ::QuayKit> shore;std::unique_ptr<civ::ShoreUse> use;std::unique_ptr<civ::TerraceKit> high;
        if(const char* extra=std::getenv("PERI_CIV_EXTRA")){
            std::FILE* g=std::fopen(extra,"r");if(!g)stop(std::string("cannot open ")+extra);g=fair::open(g,extra,false,[](const char*){return true;});
            while(std::fscanf(g,"%31s",what)==1){
                double v[12];static const bool plainQuays=[]{const char* q=std::getenv("PERI_CIV_SHORE");return q&&q[0]=='0'&&!q[1];}();const std::string k=plainQuays&&std::string(what)=="bare"?"block":what;const auto read=[&](int n){for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+extra);};
                {   // groundOff(: PERI_CIV_SQUARES=0 leaves out squares, PERI_CIV_SHORE=0 leaves out quays, terrace fronts, boats, goods and boardwalks
                    const auto off=[](const char* n){const char* q=std::getenv(n);return q&&q[0]=='0'&&!q[1];};
                    static const bool noSquares=off("PERI_CIV_SQUARES"),noShore=off("PERI_CIV_SHORE");const auto any=[&](std::initializer_list<const char*> w){for(const char* q:w)if(k==q)return true;return false;};
                    if(k=="bare"||(noSquares&&any({"floor","slab","square"}))||(noShore&&any({"quay","front","solid","thing","boat","beached","boards","slip","plot","gang"}))){for(int c;(c=std::fgetc(g))!=EOF&&c!='\n';);continue;}
                }
                if(k=="hollow"){read(12);if(!(v[5]>0&&v[6]>0&&v[7]>0&&v[9]>=0)||(v[8]>.5&&v[6]<v[5]/2))stop(std::string("bad size of a hollow in ")+extra);hollows.all.emplace_back(v);continue;}
                if(k=="piece"){                                     // name, x, y, z north, spin, size, seed
                char kind[32];if(std::fscanf(g,"%31s",kind)!=1)stop(std::string("bad line piece in ")+extra);read(6);
#ifdef CIV_PIECES
                const std::vector<Copy> made=civ::pieces(kit,kind,{v[0],v[1],v[2]},v[3],v[4],unsigned(v[5]));if(made.empty()){fair::once("piece",std::string("no piece is called ")+kind+", left out");continue;}all.copies.insert(all.copies.end(),made.begin(),made.end());
#else
                stop("this program has no civ/structure/pieces.hpp");
#endif
                continue;}
                if(k=="arch"){read(10);if(!(v[3]>v[2]&&v[4]>v[6]&&v[5]>0&&v[6]>0&&v[7]>0))stop(std::string("bad size of an arch in ")+extra);all.arch(v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],Kit::Round,int(v[9]),v[8]);continue;}      // x, z north, springing line, top, half width, half depth, opening: half width and rise, spin, material
                if(k=="quay"){for(int i=0;i<10;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line quay in "+std::string(extra));if(!shore)shore=std::make_unique<civ::QuayKit>(kit);shore->readRows(extra);shore->piece(all,v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],int(v[8]),unsigned(v[9]));for(const auto& q:shore->paved){way::Ground w;w.half=q.half;w.left=w.right=way::Open;w.seed=q.seed;w.use=.7;grounds.emplace(q.at,Paved{w,0,-1});}shore->paved.clear();continue;}
                if(k=="clear"){if(std::fscanf(g,"%lf",v)!=1)stop("bad line clear in "+std::string(extra));clear=v[0];continue;}
                if(k=="front"){for(int i=0;i<10;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line front in "+std::string(extra));if(!shore)shore=std::make_unique<civ::QuayKit>(kit);if(!high)high=std::make_unique<civ::TerraceKit>(kit,*shore);high->front(all,v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],int(v[8]),unsigned(v[9]));{const double c=std::cos(v[2]),s=std::sin(v[2]),y=(v[6]+v[7])/2;if(v[5]-.3-y>6)cuts.push_back({v[0]+s*1.24,v[1]+c*1.24,c,-s,v[3],1.36,y,(v[7]-v[6])/2/v[3],v[5]-.3-y});}continue;}
                if(k=="climb"){for(int i=0;i<8;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line climb in "+std::string(extra));if(!shore)shore=std::make_unique<civ::QuayKit>(kit);if(!high)high=std::make_unique<civ::TerraceKit>(kit,*shore);high->climb(all,v[0],v[1],v[2],v[3],v[4],v[5],v[6],unsigned(v[7]));continue;}
                if(k=="solid"||k=="thing"||k=="boat"){const int n=k=="solid"?11:k=="thing"?6:11;for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+std::string(extra));if(k=="solid"){block(all,Block{v[0],v[1],{v[2],v[3]},{v[4],v[5]},v[6],v[7],v[8],v[9],int(v[10])});continue;}if(!use)use=std::make_unique<civ::ShoreUse>(kit);const int what=int(v[0]);if(what<0||what>=(k=="boat"?int(civ::ShoreUse::Boats):int(civ::ShoreUse::Things)))stop("unknown "+k+" in "+std::string(extra));const int made=k=="boat"?use->vessel(what,unsigned(std::abs(v[1])*100+std::abs(v[3])*37)):use->thing[what];all.place(made,{v[1],v[2],v[3]},v[4],1,1,1,unsigned(k=="boat"?std::abs(v[1])*100:v[5]));civ::Fleet::Boat afloat_;if(k=="boat"){afloat_.part=made;afloat_.at={v[1],v[2],v[3]};afloat_.spin=v[4];afloat_.hull={use->longest,use->broad,use->draught,what};afloat_.cut=int(cuts.size());afloat_.rim=use->rim;}if(k=="boat")use->dry(what,[&](double m,double hx,double hz,double up){const double c=std::cos(v[4]),n=-std::sin(v[4]);cuts.push_back({v[1]+c*m,v[3]+n*m,c,n,hx,hz,v[2]+up,0,1.6});afloat_.mid.push_back(m);afloat_.level.push_back(up);++afloat_.cuts;});if(k=="boat"&&civ::Fleet::on()){for(int e:{0,1}){civ::Fleet::Line l;l.from={v[5+3*e],v[6+3*e],v[7+3*e]};l.to={(e?-.44:.46)*use->longest,.62,0};l.mat=Wool;fleet.line(kit.lib.f,afloat_,l);}fleet.boat.push_back(afloat_);}else if(k=="boat")for(int e:{0,1}){const double bow=(e?-.44:.46)*use->longest;const P p{v[1]+std::cos(v[4])*bow,v[2]+.62,v[3]-std::sin(v[4])*bow},q{v[5+3*e],v[6+3*e],v[7+3*e]};all.tube(p,(p+q)*.5-P{0,.5,0},q,.016,Wool);}continue;}
                if(k=="beached"){for(int i=0;i<8;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line beached in "+std::string(extra));const int what=int(v[0]);if(what<0||what>=int(civ::ShoreUse::Boats))stop("unknown boat in "+std::string(extra));if(!use)use=std::make_unique<civ::ShoreUse>(kit);use->beach(all,what,{v[1],v[2],v[3]},v[4],v[5],int(v[6]),unsigned(v[7]));continue;}
                if(k=="boards"||k=="slip"){const auto get=[&](int n){for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+std::string(extra));};if(k=="slip"){get(9);civ::BoardKit().slip(all,{v[0],v[1],v[2],0},{v[3],v[4],v[5],0},v[6],v[7],unsigned(v[8]));continue;}get(5);const double wide=v[0],water=v[1];const int flags=int(v[2]);const unsigned seed=unsigned(v[3]);const size_t many=size_t(v[4]);std::vector<civ::BoardKit::Q> line(many);for(auto& q:line){get(4);q={v[0],v[1],v[2],v[3]};}civ::BoardKit().walk(all,line,wide,water,flags,seed);continue;}
                if(k=="plot"){for(int i=0;i<10;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line plot in "+std::string(extra));if(!shore)shore=std::make_unique<civ::QuayKit>(kit);civ::GardenKit(*shore).plot(all,v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],int(v[8]),unsigned(v[9]));continue;}
                if(k=="gang"){for(int i=0;i<3;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line gang in "+std::string(extra));if(civ::Fleet::on()){if(fleet.boat.empty())stop("gang without a boat in "+std::string(extra));auto& b=fleet.boat.back();civ::Fleet::Line l;l.walk=true;l.from={v[0],v[1],v[2]};l.mat=Timber;const double side=(v[0]-b.at.x)*std::sin(b.spin)+(v[2]-b.at.z)*std::cos(b.spin)>0?1:-1;l.to={0,b.rim+.05,side*b.hull.beam*.47};fleet.line(kit.lib.f,b,l);}continue;}
                if(k=="light"){read(8);if(!(v[7]>0&&v[5]>0))stop(std::string("bad light in ")+extra);posts.push_back({{v[0],v[1],v[2]},P{v[3],0,v[4]}.unit(),v[5],v[6]>.5,v[7]});continue;}      // foot, direction of the arm, height, post or bracket, lumens
                if(k=="yard"){                                      // earth with trodden lines, one flat body
                    read(8);const int n=int(v[7]);if(!(v[3]>0&&v[4]>0)||n<0||n>8)stop(std::string("bad yard in ")+extra);std::vector<std::array<double,4>> lines;const double y=v[5];Solid q;q.kind=Box;q.mat=Slab;q.c={v[0],y-.15,v[1]};q.u={std::cos(v[2]),0,-std::sin(v[2])};q.v={0,1,0};q.w={std::sin(v[2]),0,std::cos(v[2])};q.h={v[3],.15,v[4]};const double half=v[4];
                    for(int i=0;i<n;++i){read(4);lines.push_back({v[0],v[1],v[2],v[3]});}Paved p;p.g.half=half;p.kind=track::Yard;p.yard=int(yards.size());yards.push_back(lines);grounds.emplace(int(all.all.size()),p);all.all.push_back(q);continue;}
                if(k=="surface"){read(2);kinds[int(v[0])]=int(v[1]);continue;}      // number of a way, 1 gravel road, 2 trodden earth
                if(k=="square"){read(12);const int n=int(v[11]);if(!(v[5]>1&&v[6]>1&&v[7]>=0&&v[7]<=4&&v[8]>=0&&v[8]<=2)||n<0||n>200)stop(std::string("bad square in ")+extra);square::Square q;q.x=v[1];q.z=v[2];q.ux=v[3];q.uz=v[4];q.along=v[5];q.across=v[6];q.kind=int(v[7]);q.pattern=int(v[8]);q.age=v[9];q.seed=unsigned(v[10]);const unsigned at=unsigned(v[0]);for(int i=0;i<n;++i){read(6);if(!(v[0]>=0&&v[0]<square::Types))stop(std::string("bad part of a square in ")+extra);q.parts.push_back({int(v[0]),v[1],v[2],v[3],v[4],v[5]});}squares[at]=q;continue;}
                if(k=="floor"){                                     // the rule of a floor or flight that has bodies of its own (`slab` lines): number, then as `square`, then tread and outline
                    read(12);const int n=int(v[11]);if(!(v[5]>0&&v[6]>0&&v[7]>=0&&v[7]<=4&&v[8]>=0&&v[8]<=2)||n<0||n>200)stop(std::string("bad floor in ")+extra);square::Square q;q.x=v[1];q.z=v[2];q.ux=v[3];q.uz=v[4];q.along=v[5];q.across=v[6];q.kind=int(v[7]);q.pattern=int(v[8]);q.age=v[9];q.seed=unsigned(v[10]);const unsigned at=(1u<<24)+unsigned(v[0]);
                    for(int i=0;i<n;++i){read(6);if(!(v[0]>=0&&v[0]<square::Types))stop(std::string("bad part of a square in ")+extra);q.parts.push_back({int(v[0]),v[1],v[2],v[3],v[4],v[5]});}
                    read(2);q.tread=v[0];const int m=int(v[1]);if(m<3||m>16)stop(std::string("bad outline in ")+extra);for(int i=0;i<m;++i){read(2);q.outline.push_back({v[0],v[1]});}squares[at]=q;continue;}
                if(k=="slab"){                                      // one body of it: number of the floor, middle of its lower and upper edge (x y z each), half their lengths, thickness, then the direction uphill, x z
                    read(12);const P a{v[1],v[2],v[3]},e{v[4],v[5],v[6]},flat{v[10],0,v[11]};const double wa=v[7],wb=v[8],thick=v[9],run=(e-a).dot(flat);if(!(run>0&&wa>=0&&wb>=0&&thick>0))stop(std::string("bad slab in ")+extra);
                    const P along=P{flat.x,(e.y-a.y)/run,flat.z}.unit(),side=along.cross(P{0,1,0}).unit(),up=side.cross(along);const double L=(e-a).dot(along)/2,lean=(e-a).dot(side)/2,M=std::max({wa,wb,thick})+std::abs(lean)+.01;Solid b;b.kind=Loft;b.mat=Slab;b.u=side;b.v=along;b.w=up;b.c=(a+e)*.5-up*(thick/2);b.h={M,L+.001,M};const double s[8]={(wa+wb)/2/M,thick/2/M,(wb-wa)/2/M,0,lean/M,0,0,0};std::copy(s,s+8,b.s);
                    Paved p;p.g.half=std::max({wa,wb,1.2});p.g.seed=(1u<<24)+unsigned(v[0]);grounds.emplace(int(all.all.size()),p);all.all.push_back(b);continue;}
                if(k=="paving"){read(3);if(!(v[1]>=0&&v[1]<=4&&v[2]>=0&&v[2]<=1))stop(std::string("bad paving in ")+extra);pavings[int(v[0])]={v[1],v[2]};continue;}
                if(k=="shorewall"){                                          // x z(north) spin half foot, as `front`
                    for(int i=0;i<5;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line shorewall in "+std::string(extra));
                    static const bool on=[]{const char* q=std::getenv("PERI_CIV_QUAYWALL");return !(q&&*q=='0');}();if(!on)continue;
                    const Shore w{v[0],v[1],std::sin(v[2]),std::cos(v[2]),v[3],v[4]};const int n=int(shores.size());shores.push_back(w);
                    for(double a=-w.half-8;a<w.half+8;a+=6){auto& l=shoreAt[shoreCell(w.x+w.c*a,w.z-w.s*a)];if(l.empty()||l.back()!=n)l.push_back(n);}
                    continue;}
                if(k=="aged"||k=="old"||k=="wet"){const int n=k=="old"?9:k=="wet"?7:2;for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+std::string(extra));
                    static const bool on=[]{const char* q=std::getenv("PERI_CIV_AGED");return !(q&&*q=='0');}();if(!on)continue;wall::Means::aged()=true;if(n==7)wets.push_back({v[0],v[1],std::sin(v[2]),std::cos(v[2]),v[3],v[4],v[5],v[6]});else if(n==2)aged.push_back({v[0],v[1]});else olds.push_back({v[0],v[1],std::sin(v[2]),std::cos(v[2]),v[3],v[4],v[5],v[6],{v[7],v[8]}});continue;}
                if(k=="great"){char who[32];if(std::fscanf(g,"%31s%lf%lf%lf%lf",who,v,v+1,v+2,v+3)!=5)stop("bad line great in "+std::string(extra));grand.push_back({who,{v[0],v[1],v[2]},v[3]});continue;}      // name, x, underside, z north, spin
                const int n=k=="lot"?6:k=="lamp"?7:k=="plan"?9:k=="block"?11:0;if(!n){fair::once("word in extra","unknown word "+k+" in "+extra+", line left out");fair::skipLine(g);continue;}for(int i=0;i<n;++i)if(std::fscanf(g,"%lf",v+i)!=1)stop("bad line "+k+" in "+extra);
                if(k=="lot"){More m;m.use=int(v[0]);for(int i=0;i<4;++i)m.ground[i]=v[1+i];m.free=v[5];more.push_back(m);}
                else if(k=="plan"){if(more.empty())stop("plan without lot in "+std::string(extra));More& m=more.back();m.planned=true;m.at={v[0],v[1],v[2]};m.low=v[3];for(int i=0;i<4;++i)m.own[i]=v[4+i];m.spin=v[8];}
                else if(k=="block")blocks.push_back({v[0],v[1],{v[2],v[3]},{v[4],v[5]},v[6],v[7],v[8],v[9],int(v[10])});
                else posts.push_back({{v[0],v[1],v[2]},P{v[3],0,v[4]}.unit(),v[5],v[6]>.5});
            }
            std::fclose(g);
        }
        civ::SlopeFile slopes;if(!slopes.fault.empty())fair::once("slopes",slopes.fault+", the rest of the slope file is left out");civ::WorksFile worksFile;if(!worksFile.fault.empty())fair::once("works",worksFile.fault+", the rest of the works file is left out");
        for(const auto& q:worksFile.great)grand.push_back({q.name,q.at,q.spin});
        worksFile.clear(blocks,kinds);
        worksFile.build(kit,all);slopes.build(kit,all);
        if(!grand.empty()){                                          // before the houses: the works add their parts to the kit
#ifdef CIV_GREAT
            const char* works=std::getenv("PERI_CIV_WORKS");if(!works)stop("PERI_CIV_WORKS is not set");const auto begun=std::chrono::steady_clock::now();const civ::Great great(kit,works);
            for(const Grand& q:grand){size_t i=0;while(i<great.work.size()&&great.work[i].name!=q.name)++i;if(i==great.work.size()){fair::once("great","no great work "+q.name+" in "+works+", left out");continue;}
                const std::vector<Copy> c=great.at(int(i),q.at,q.spin);all.copies.insert(all.copies.end(),c.begin(),c.end());
                std::fprintf(stderr,"PERI_CIV: great work %s, %zu pieces, %d houses, built in %.2f s\n",q.name.c_str(),c.size(),great.work[i].houses,std::chrono::duration<double>(std::chrono::steady_clock::now()-begun).count());}
#else
            stop("this program has no great works");
#endif
        }
        while(std::fscanf(f,"%31s",what)==1){
            const std::string k=what;double v[12];const auto read=[&](int n){for(int i=0;i<n;++i)if(std::fscanf(f,"%lf",v+i)!=1)stop("bad line "+k+" in "+name);};
            if(k=="gone"){read(1);const int w=int(v[0]);if(w==0){if(feet.size()<aged.size())aged.erase(aged.begin()+long(feet.size()));++houses;}else if(w==1){++worksFile.ways;}else{slopes.nextWall();worksFile.nextWall();}}      // a line that could not be read: its neighbours keep their numbers
            else if(k=="origin"){read(4);origin={v[0],v[1],v[2]};zero=v[3];}
            else if(k=="axes"){read(9);east={v[0],v[1],v[2]};up={v[3],v[4],v[5]};north={v[6],v[7],v[8]};}
            else if(k=="house"){                                     // x, street level, z north, spin, width, depth, low, high, epoch, frame, street, seed
                read(12);Lot l;l.at={v[0],v[1],v[2]};l.spin=v[3];l.wide=v[4];l.deep=v[5];l.low=v[6];l.high=v[7];l.epoch=int(v[8]);l.frame=int(v[9]);l.street=int(v[10]);l.seed=unsigned(v[11]);
                {bool fine=l.wide>.5&&l.wide<400&&l.deep>.5&&l.deep<400&&l.high>=2&&l.high<900&&l.at.y+l.high-l.low>=2&&l.at.y+l.high-l.low<1500;for(int i=0;i<12;++i)fine=fine&&std::isfinite(v[i]);      // written so that a NaN fails
                    if(!fine){static int bad=0;if(++bad<=20)std::fprintf(stderr,"PERI_CIV: house %d (seed %u, at %.1f %.1f %.1f, %.2f x %.2f m, floor to roof %.2f, foot to roof %.2f) left out: impossible size in %s%s\n",houses,l.seed,v[0],v[1],v[2],l.wide,l.deep,l.high,l.at.y+l.high-l.low,name,bad==20?"; further ones are not named":"");if(feet.size()<aged.size())aged.erase(aged.begin()+long(feet.size()));++houses;continue;}}
                if(!more.empty()){if(size_t(houses)>=more.size()){fair::once("lots","fewer lots than houses in PERI_CIV_EXTRA");more.resize(size_t(houses)+1);}const More& m=more[size_t(houses)];l.use=m.use;l.free=m.free;for(int i=0;i<4;++i)l.ground[i]=m.ground[i];}
                const int bath_=bathLot(l.at,l.wide,l.deep);const std::vector<Copy> built=bath_==0?bathHouse(kit,l.at,l.spin,1,14967):bath_==1?std::vector<Copy>{}:build(l,more.empty()?nullptr:&more[size_t(houses)]);all.copies.insert(all.copies.end(),built.begin(),built.end());++houses;
                floors.push_back({l.at.x,l.at.z,std::cos(l.spin),-std::sin(l.spin),l.wide/2,l.deep/2,l.low,l.at.y+l.high});
                cuts.push_back({l.at.x,l.at.z,std::cos(l.spin),-std::sin(l.spin),l.wide/2,l.deep/2,l.at.y,0,std::max(6.,l.high)});homes.push_back(cuts.back());{Foot t{l.at.x,l.at.z,std::cos(l.spin),-std::sin(l.spin),l.wide/2,l.deep/2,{}};for(int i=0;i<4;++i)t.level[i]=std::isfinite(l.ground[i])?l.ground[i]:l.at.y;feet.push_back(t);}      // no hillside inside a house either: from its street level up
            }else if(k=="way"){read(8);worksFile.nextWay(v);way(all,{v[0],v[1],v[2]},{v[3],v[4],v[5]},v[6],int(v[7]));}
            else if(k=="wall"){read(10);{const bool gone=!slopes.nextWall();if(!worksFile.nextWall()||gone)continue;}wall(all,v);for(int q=0;q<2;++q)ends.push_back({v[2*q],v[2*q+1],v[4+q],v[6+q],v[8],std::atan2(v[3]-v[1],v[2]-v[0]),v[9]});}
            else if(k=="form"){                                      // name, x, y, z north, spin, seed
                char kind[32];if(std::fscanf(f,"%31s",kind)!=1)stop(std::string("bad line form in ")+name);read(5);
                const Make m=maker(kind);if(!m)stop(std::string("no form is called ")+kind);wishes.push_back({m,{v[0],v[1],v[2]},v[3],unsigned(v[4])});m(unsigned(v[4]),0);      // asked for once now: what it reads from disk is read before the first picture
            }else if(k=="cut"){read(8);cuts.push_back({v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],clear});}
            else{fair::once("word in place","unknown word "+k+" in "+name+", line left out");fair::skipLine(f);}
        }
        if(const char* list=std::getenv("PERI_CIV_EDGEWALLS");list&&*list){      // retaining walls at open paving edges, in a file of their own made for this very place file: `wall` and its ten numbers, as if they stood at its end. A bad line costs only itself
            int made=0,bad=0;std::FILE* h=std::fopen(list,"r");char row[256];
            if(h){while(std::fgets(row,sizeof row,h)){if(row[std::strspn(row," \t\r\n")]==0||row[0]=='#')continue;double v[12];
                    bool fine=std::sscanf(row," wall %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf",v,v+1,v+2,v+3,v+4,v+5,v+6,v+7,v+8,v+9)==10;
                    if(fine)for(int i=0;i<10;++i)fine=fine&&std::isfinite(v[i])&&std::abs(v[i])<1e6;
                    if(!fine||made>=200000){++bad;continue;}
                    slopes.nextWall();worksFile.nextWall();wall(all,v);for(int q=0;q<2;++q)ends.push_back({v[2*q],v[2*q+1],v[4+q],v[6+q],v[8],std::atan2(v[3]-v[1],v[2]-v[0]),v[9]});++made;}
                std::fclose(h);}
            if(!h||bad)fair::once("edge walls",std::string(list)+(h?": "+std::to_string(bad)+" lines left out":": cannot be read, no edge walls"));
            std::fprintf(stderr,"PERI_CIV: %d edge walls from %s\n",made,list);
        }
        if(const char* crowd=std::getenv("PERI_CIV_PEOPLE");crowd&&*crowd){const size_t before=wishes.size();      // the people of the place, in a file of their own: `form name x y z spin seed`, `route n speed` and its points, `walk seed metres` (people-maker.hpp)
            const std::string bad=people::read(crowd,[&](Make m,double x,double y,double z,double spin,unsigned seed){if(wishes.size()>=16384)stop("too many forms");wishes.push_back({m,{x,y,z},spin,seed});});if(!bad.empty())stop(bad);civ::life::warmHeads(wishes.size()-before,[&](size_t i){const auto& q=wishes[before+i];q.make(q.seed,0);});}
#ifdef CIV_CARTS
        if(const carts::Fleet* fleet=carts::fleet())for(size_t i=0;i<fleet->cart.size();++i)wishes.push_back({&carts::make,{0,0,0},0,unsigned(i)});      // vehicles: each carries its own place, worked out from the clock
#endif
        if(const char* list=std::getenv("PERI_CIV_HOLO");list&&*list){      // the large holograms (A058), in a file of their own: `form name x y z spin seed`. Any fault in it leaves out ALL holograms and never the city
            std::vector<decltype(wishes)::value_type> found;std::string bad;std::FILE* h=std::fopen(list,"r");if(!h)bad="cannot be read";
            else{char row[256],kind[32];double q[5];
                try{while(bad.empty()&&std::fgets(row,sizeof row,h)){if(row[std::strspn(row," \t\r\n")]==0||row[0]=='#')continue;
                    if(std::sscanf(row," form %31s %lf %lf %lf %lf %lf",kind,q,q+1,q+2,q+3,q+4)!=6){bad="has a bad line";break;}
                    bool fine=q[4]>=0&&q[4]<4e9;for(double x:q)fine=fine&&std::isfinite(x)&&std::abs(x)<4e9;if(!fine){bad="has an impossible number";break;}
                    const Make m=land::maker(kind);if(!m){bad=std::string("asks for an unknown hologram ")+kind;break;}
                    if(found.size()>=64||wishes.size()+found.size()>=16384){bad="has too many lines";break;}
                    if(!m(unsigned(q[4]),0)){bad="has a hologram that cannot be made";break;}
                    found.push_back({m,{q[0],q[1],q[2]},q[3],unsigned(q[4])});}}
                catch(const std::exception& x){bad=std::string("failed: ")+x.what();}catch(...){bad="failed";}
                std::fclose(h);}
            if(bad.empty())wishes.insert(wishes.end(),found.begin(),found.end());
            std::fprintf(stderr,"PERI_CIV_HOLO: %s %s, %zu holograms\n",list,bad.empty()?"read":(bad+"; ALL LEFT OUT, the city goes on").c_str(),bad.empty()?found.size():size_t(0));}
        int ships_=0;for(const char* list:{std::getenv("PERI_CIV_PARKED"),std::getenv("PERI_CIV_FLYING")})if(list&&*list){      // ships, parked and in the air: lines `form name x y z spin number`
            std::FILE* h=std::fopen(list,"r");if(!h){fair::once("list",std::string("cannot open ")+list);continue;}char kind[32];double q[5];int got;
            while((got=std::fscanf(h," form %31s %lf %lf %lf %lf %lf",kind,q,q+1,q+2,q+3,q+4))!=EOF){if(got!=6){fair::once("line in list",std::string("bad line in ")+list+", left out");fair::skipLine(h);continue;}const Make m=maker(kind);if(!m){fair::once("name in list",std::string("no form is called ")+kind+" in "+list+", left out");continue;}if(++ships_>4096)stop("too many forms");wishes.push_back({m,{q[0],q[1],q[2]},q[3],unsigned(q[4])});m(unsigned(q[4]),0);}
            if(got!=EOF)stop(std::string("bad line in ")+list);std::fclose(h);}
        {const auto from=std::chrono::steady_clock::now();const size_t heads=civ::life::headShelf().made.size(),n=ships::warmCrews();if(n)std::fprintf(stderr,"PERI_CIV: %zu people aboard craft, %zu more faces, %.2f s\n",n,civ::life::headShelf().made.size()-heads,std::chrono::duration<double>(std::chrono::steady_clock::now()-from).count());}      // after the town's own people: who has a face first decides it
        std::fclose(f);if(!houses&&wishes.empty()&&all.copies.empty()&&all.all.empty()&&blocks.empty())stop(std::string("nothing at all in ")+name);
        if(!houses&&all.copies.empty()&&all.all.empty())all.put(Oval,{0,0,0},{.0004,.0004,.0004},Dark);      // a place of forms only: a grain, so that the town itself has a box
        if(number("PERI_CIV_CUTGRID",0)){cutGrid.set(cuts);std::fprintf(stderr,"PERI_CIV: %zu cuts, %zu cells of 2 m, %zu entries, %.1f MB\n",cuts.size(),cutGrid.cells,cutGrid.id.size(),cutGrid.bytes()/1048576.);}
        for(size_t i=0;i<cuts.size();++i){
            const Cut& c=cuts[i];const double r=std::hypot(c.hx,c.hz)+.01;
            for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)cutsAt[cell(x+8,z+8)].push_back(int(i));
        }
        if(!aged.empty()&&aged.size()!=feet.size()){fair::once("aged","`aged` lines and houses differ in number in PERI_CIV_EXTRA");aged.resize(feet.size());}closeAges();
        for(size_t i=0;i<feet.size();++i){const Foot& c=feet[i];const double r=std::hypot(c.hx,c.hz)+1.5;for(double x=std::floor((c.x-r)/16)*16;x<=c.x+r;x+=16)for(double z=std::floor((c.z-r)/16)*16;z<=c.z+r;z+=16)feetAt[cell(x+8,z+8)].push_back(int(i));}
        finish(all,ends,houses);
        const int boxes=number("PERI_CIV_BOXES",1);boxFrom=int(all.all.size());if(boxes)for(const Block& q:blocks)block(all,q);      // 0: stand-ins left out, 1: grey stone, 2: pink, to find them
        boxTo=boxes==2?int(all.all.size()):boxFrom;if(!blocks.empty())std::fprintf(stderr,"PERI_CIV: %zu plain blocks stand for works that are not built yet: %s\n",blocks.size(),boxes==2?"PINK":boxes?"drawn as they are, NOT for showing":"left out");
        hollows.plant();if(!hollows.empty())std::fprintf(stderr,"PERI_CIV: %zu hollows in the rock\n",hollows.all.size());
        for(const Post& q:posts){streetLamp(all,q.at,q.to,q.high,q.post,q.lumens);strengthen(q.at,q.to,q.high,q.lumens);}
        if(const char* n=std::getenv("PERI_CIV_MYBEDS")){std::FILE* o=std::fopen(n,"w");if(!o)stop(std::string("cannot write ")+n);for(const auto& q:all.beds)std::fprintf(o,"%.4f %.4f %.4f %.6f %.6f %.6f %.6f %.6f %.6f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %d %d\n",q.at.x,q.at.y,q.at.z,q.u.x,q.u.y,q.u.z,q.w.x,q.w.y,q.w.z,q.hx,q.hz,double(q.soil),double(q.headroom),double(q.side),double(q.water),double(q.care),int(q.hangs),int(q.climbs));std::fclose(o);}
        int none_=-1;if(ownFleet()){const int none=none_=kit.lib.f.add(civ::Part{});for(const auto& b:fleet.boat)for(auto& c:all.copies)if(c.part==b.part&&(c.at-b.at).size()<1e-6)c.part=none;}else if(civ::Fleet::on())fleet.room(kit.lib.f,all);root=kit.lib.f.add(all.take());findSeams();if(civ::Fleet::on()&&!ownFleet())fleet.settle(kit.lib.f,{root});lampsOf(root,{0,0,0},{1,0,0},{0,1,0},{0,0,1});if(ownFleet()){/* a boat drawn on its own keeps the number, materials and house it has in the town: rooms, curtains and tones are drawn from them */hullAs.assign(fleet.boat.size(),{});size_t same=0;for(size_t i=0;i<fleet.boat.size();++i)for(const auto& c:kit.lib.f.part[size_t(root)].copy)if(c.part==none_&&(c.at-fleet.boat[i].at).size()<1e-6){hullAs[i]={(1u^c.seed)*2654435761u+c.name,c.house,c.dress};++same;break;}std::fprintf(stderr,"PERI_CIV: %zu of %zu boats keep their number in the town\n",same,fleet.boat.size());}if(ownFleet())for(const auto& b:fleet.boat){const auto q=civ::afloat::frame(b.at,b.spin,{});lampsOf(b.part,q.at,q.u,q.v,q.w);}if(ShopFronts::on()){std::vector<P> where;for(const LampSpot& l:lamps)where.push_back({l.at[0],l.at[1],l.at[2]});shopList.find(kit,root,{0,0,0},{1,0,0},{0,1,0},{0,0,1});shopList.lamps(where);if(wares::on())warePlan.make(shopList.all,int(shops::lane()));size_t in=0;for(int i:shopList.ofLamp)in+=i>=0;std::fprintf(stderr,"PERI_CIV: %zu shops with hours of their own, %zu of them empty, %zu lamps in them\n",shopList.all.size(),shopList.dusty.size(),in);}box=kit.lib.f.part[root].box;{std::vector<Copy> g;glass::gather<HouseKit,P,Copy>(kit,root,{0,0,0},{1,0,0},{0,1,0},{0,0,1},g);if(!g.empty()){Build b;b.copies=std::move(g);const size_t n=b.copies.size();const int panes_=kit.lib.f.add(b.take());if(number("PERI_CIV_PANES",0)!=0)this->clear=panes_;else clear=panes_;std::fprintf(stderr,"PERI_CIV: clear glass before the rooms of %zu blocks\n",n);}}
        std::fprintf(stderr,"PERI_CIV: %d houses, %.0f bodies shown, %zu lamps, %zu of them street lamps, box %.1f %.1f %.1f to %.1f %.1f %.1f\n",houses,kit.lib.f.shown(root),lamps.size(),posts.size(),box.lo.x,box.lo.y,box.lo.z,box.hi.x,box.hi.y,box.hi.z);
        double bytes=0;for(const Part& q:kit.lib.f.part)bytes+=double(q.solid.size()*sizeof(Solid)+q.copy.size()*sizeof(Copy)+q.two.size()*sizeof(Part::Node)+q.wide.size()*sizeof(Part::Wide)+q.order.size()*4);
        std::fprintf(stderr,"PERI_CIV: %zu stored parts, %.1f MB, of these %.1f MB for the town's %zu copies; made in %.2f s\n",kit.lib.f.part.size(),bytes/1e6,kit.lib.f.part[root].copy.size()*sizeof(Copy)/1e6,kit.lib.f.part[root].copy.size(),std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
        kit.slim();
        {auto& all=kit.lib.f.part;std::vector<char> used(all.size(),0);std::vector<int> todo{int(root)};
            while(!todo.empty()){const int k=todo.back();todo.pop_back();if(used[size_t(k)])continue;used[size_t(k)]=1;for(const Copy& c:all[size_t(k)].copy)if(!used[size_t(c.part)])todo.push_back(c.part);}
            const char* ask=std::getenv("PERI_CIV_UNUSED");const bool give=ask&&std::atoi(ask)>0;double idle=0;size_t many=0;
            for(size_t k=0;k<all.size();++k)if(!used[k]){Part& q=all[k];const double b=double(q.solid.capacity()*sizeof(Solid)+q.copy.capacity()*sizeof(Copy)+q.two.capacity()*sizeof(Part::Node)+q.wide.size()*sizeof(Part::Wide)+q.order.capacity()*sizeof(int));if(b==0)continue;++many;idle+=b;
                if(give){Part e;e.box=q.box;e.bed=std::move(q.bed);e.gone=true;q=std::move(e);}}
            if(give)malloc_trim(0);      // the many small pieces go back to the machine, not only to the heap
            std::fprintf(stderr,"PERI_CIV_UNUSED: %zu of %zu stored parts are used by nothing here, %.1f MB, %s\n",many,all.size(),idle/1e6,give?"given back":"kept");}
    }
};
static void joints(const Place&);
static Place& harbour(){static Place p;return p;}
static const Place& place(){static const Place& p=harbour();static const bool told=(joints(p),true);(void)told;return p;}
static const Rooms& rooms(){static const Rooms r;return r;}
// Light from sky and walls at one pixel. Each pixel of a 4 x 4 block has its own directions; their mean over the block's 16 sets,
// taken only from the same surface, has no pattern. Kept per picture, because neighbours are asked before their own turn comes.
struct Gathered {P p,flat;bool any=false;double up[2]{0,0},down[2]{0,0};double seen=0;P around,aroundLand,back[2],toward;};
struct Dots;
// The nearest form on the ray through a pixel's middle (once.py). t: its distance; no form met: up to where was looked.
struct Eyed {double t=0;float v[16];bool met=false;};
static int skySets(){static const int n=number("PERI_CIV_SKYSETS",16)==64?64:16;return n;}      // different sets of sky directions among neighbouring pixels
// PERI_CIV_SKYSETS=64: the sky light of a picture, one record per pixel and one half smoothed row, in pages made where they are needed. Every field of Gathered is in here (sky64.py reads them from it).
struct Wide {
    static constexpr int N=20,cw=32,ch=16;
    static void keep(const Gathered& g,float* v){const float f[N]={float(g.up[0]),float(g.up[1]),float(g.down[0]),float(g.down[1]),float(g.seen),float(g.around.x),float(g.around.y),float(g.around.z),float(g.aroundLand.x),float(g.aroundLand.y),float(g.aroundLand.z),float(g.back[0].x),float(g.back[0].y),float(g.back[0].z),float(g.back[1].x),float(g.back[1].y),float(g.back[1].z),float(g.toward.x),float(g.toward.y),float(g.toward.z)};std::copy(f,f+N,v);}
    static void read(const double* q,double u,Gathered& g){g.up[0]=q[0]*u;g.up[1]=q[1]*u;g.down[0]=q[2]*u;g.down[1]=q[3]*u;g.seen=q[4]*u;g.around.x=q[5]*u;g.around.y=q[6]*u;g.around.z=q[7]*u;g.aroundLand.x=q[8]*u;g.aroundLand.y=q[9]*u;g.aroundLand.z=q[10]*u;g.back[0].x=q[11]*u;g.back[0].y=q[12]*u;g.back[0].z=q[13]*u;g.back[1].x=q[14]*u;g.back[1].y=q[15]*u;g.back[1].z=q[16]*u;g.toward.x=q[17]*u;g.toward.y=q[18]*u;g.toward.z=q[19]*u;}
    struct Small {float p[3]{},flat[3]{},v[N]{};bool any=false;};      // p from the eye
    struct Row {float v[N],all;};
    template<class T> struct Page {T value[cw*ch];std::atomic<unsigned char> state[cw*ch];Page(){for(auto& x:state)x.store(0,std::memory_order_relaxed);}};
    int w,h,across;size_t count;std::unique_ptr<std::atomic<Page<Small>*>[]> smalls;std::unique_ptr<std::atomic<Page<Row>*>[]> rows;
    Wide(int w_,int h_):w(w_),h(h_),across((w_+cw-1)/cw),count(size_t(across)*((h_+ch-1)/ch)),smalls(new std::atomic<Page<Small>*>[count]),rows(new std::atomic<Page<Row>*>[count]){for(size_t i=0;i<count;++i){smalls[i].store(nullptr,std::memory_order_relaxed);rows[i].store(nullptr,std::memory_order_relaxed);}}
    ~Wide(){for(size_t i=0;i<count;++i){delete smalls[i].load(std::memory_order_relaxed);delete rows[i].load(std::memory_order_relaxed);}}
    Wide(const Wide&)=delete;Wide& operator=(const Wide&)=delete;
    template<class T> Page<T>& page(std::unique_ptr<std::atomic<Page<T>*>[]>& all,int x,int y){auto& slot=all[size_t(y/ch)*across+x/cw];Page<T>* p=slot.load(std::memory_order_acquire);if(!p){std::unique_ptr<Page<T>> fresh(new Page<T>);if(slot.compare_exchange_strong(p,fresh.get(),std::memory_order_acq_rel,std::memory_order_acquire))p=fresh.release();}return *p;}
    static int at(int x,int y){return (y%ch)*cw+x%cw;}
};
// Nearest possible moving geometry per angular cell from a single eye.
// No hits, materials or lighting are sampled here. A cell can only reject
// a query whose complete segment lies in front of every candidate box.
struct MovingBounds {
    bool inside=false;
    static constexpr int half=128,width=2*half;
    static constexpr double pixelLimit=.0016;
    float depth[6][width][width];
    P origin;
    // A copy may have the original crowd serial but a different vehicle
    // pose. Compare ownership as well as the object address. The weak
    // reference prevents control-block reuse while this map survives.
    using Snapshot=std::shared_ptr<const Crowd>;
    std::weak_ptr<const Crowd> snapshot;
    const Crowd* owner;
    bool same(const Snapshot& q)const{
        return q.get()==owner&&!snapshot.owner_before(q)&&!q.owner_before(snapshot);
    }
    bool valid=true;
    static int bin(double d){return std::clamp(int((d+1.)*half),0,width-1);}
    // A bit covers a column cell. The boxes in it are dilated so that
    // any five-metre ray segment touching a form has its midpoint marked.
    // Unknown space and longer queries retain the original traversal.
    struct Columns {
        static constexpr int side=512;
        uint64_t bits[side][side]{};
        static int index(double a){return int(a*.125+side*.5);}
        static int level(double h){return int(h*.25+32.);}
        void insert(P c,P r){
            constexpr double spread=2.56;
            const int x0=std::max(0,index(c.x-r.x-spread)),x1=std::min(side-1,index(c.x+r.x+spread));
            const int z0=std::max(0,index(c.z-r.z-spread)),z1=std::min(side-1,index(c.z+r.z+spread));
            const int y0=std::max(0,level(c.y-r.y-spread)),y1=std::min(63,level(c.y+r.y+spread));
            if(y0>y1)return;
            uint64_t mask=(~uint64_t(0)<<y0)&(~uint64_t(0)>>(63-y1));
            for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++)bits[z][x]|=mask;
        }
        bool clear(P p,P d,double reach)const{
            if(!(reach>0&&reach<=20&&p.dot(p)<1.e8&&d.dot(d)<1.02))return false;
            const int n=reach<=5?1:reach<=10?2:4;
            const P leg=d*(reach/n);
            P mid=p+leg*.5;
            for(int j=0;j<n;j++,mid=mid+leg){
                const int x=index(mid.x),z=index(mid.z),y=level(mid.y);
                // Truncation toward zero also rounds small negative values
                // to zero. Leave that border row and column unaccelerated.
                if(unsigned(x-1)>=side-1||unsigned(z-1)>=side-1||unsigned(y-1)>=63||((bits[z][x]>>y)&1))return false;
            }
            return true;
        }
    } columns;
    bool empty(const Snapshot& crew,P o,P d,double far)const{
        if(!valid||!same(crew)||!columns.clear(o-origin,d,far))return false;
        craft::sunHigh=crew->sunUp;ships::night=crew->nightNow;
        return true;
    }
    // A parallel ray has invariant u and v. Mark the largest projected
    // depth of each moving box. Only a strictly later start can miss.
    struct Parallel {
        static constexpr int side=768;
        float back[side][side];
        P direction;
        double s,t,sign;
        int a,b,c;
        void start(P d){
            direction=d;
            if(!(d.dot(d)<1.02)){sign=0;return;}
            double v[3]={d.x,d.y,d.z};
            a=0;
            for(int i=1;i<3;i++)if(std::abs(v[i])>std::abs(v[a]))a=i;
            b=(a+1)%3;c=(a+2)%3;
            sign=std::abs(v[a])<.5?0:v[a]<0?-1:1;
            if(!sign)return;
            s=v[b]/v[a];t=v[c]/v[a];
            for(auto& row:back)std::fill_n(row,side,-1.e30f);
        }
        static int index(double x){return int(x*.25+side*.5);}
        void insert(P p,P r){
            if(!sign)return;
            double o[3]={p.x,p.y,p.z},e[3]={r.x,r.y,r.z};
            const double x=o[b]-o[a]*s,y=o[c]-o[a]*t;
            const double w=e[b]+e[a]*std::abs(s)+.05,h=e[c]+e[a]*std::abs(t)+.05;
            const int x0=std::max(0,index(x-w)),x1=std::min(side-1,index(x+w));
            const int y0=std::max(0,index(y-h)),y1=std::min(side-1,index(y+h));
            const float z=float(o[a]*sign+e[a]+.05);
            for(int j=y0;j<=y1;j++)for(int i=x0;i<=x1;i++)back[j][i]=std::max(back[j][i],z);
        }
        bool clear(P p,P d)const{
            if(!sign||d.x!=direction.x||d.y!=direction.y||d.z!=direction.z||!(p.dot(p)<1.e8))return false;
            const double o[3]={p.x,p.y,p.z};
            const int x=index(o[b]-s*o[a]),y=index(o[c]-t*o[a]);
            return unsigned(x-1)<side-1&&unsigned(y-1)<side-1&&o[a]*sign>back[y][x];
        }
    } parallel[2];
    bool clearSun(const Snapshot& crew,P o,P d)const{
        if(!valid||!same(crew)||!(parallel[0].clear(o-origin,d)||parallel[1].clear(o-origin,d)))return false;
        craft::sunHigh=crew->sunUp;ships::night=crew->nightNow;
        return true;
    }
    // The major coordinate is the infinity norm along this ray. Its
    // minimum over the box is a lower bound for every cell covered.
    // Project the whole interval onto all cube faces it can intersect.
    // The numerator endpoint tells which denominator minimizes the ratio.
    void project(P p,P extent){
        double lo[3]={p.x-extent.x,p.y-extent.y,p.z-extent.z};
        double hi[3]={p.x+extent.x,p.y+extent.y,p.z+extent.z};
        for(int i=0;i<3;i++)if(!(lo[i]>=-65536.&&lo[i]<=hi[i]&&hi[i]<=65536.)){valid=false;return;}
        columns.insert(p,extent);
        for(auto& map:parallel)map.insert(p,extent);
        const double near=std::max({lo[0],lo[1],lo[2],-hi[0],-hi[1],-hi[2],0.});
        if(near==0){inside=true;return;}
        for(int face=0;face<6;face++){
            const int a=face/2,b=(a+1)%3,c=(a+2)%3;
            const double far=(face&1)?-lo[a]:hi[a];
            if(far<near)continue;
            const auto first=[&](int i){return bin(std::max(-1.,lo[i]/(lo[i]<0?near:far)-1.e-6));};
            const auto last=[&](int i){return bin(std::min(1.,hi[i]/(hi[i]>0?near:far)+1.e-6));};
            const int x0=first(b),x1=last(b),y0=first(c),y1=last(c);
            const float z=float(near*.99999);
            for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++)
                depth[face][y][x]=std::min(depth[face][y][x],z);
        }
    }
    void add(const Posed& q,P o,P l,P h,double pad){
        const P c=(l+h)*.5-o,w=(h-l)*.5+P{pad,pad,pad};
        if(!(l.x<=h.x&&l.y<=h.y&&l.z<=h.z&&pad>=0&&l.dot(l)<1.4e10&&h.dot(h)<1.4e10)){valid=false;return;}
        const double x=std::abs(q.c),z=std::abs(q.s);
        project(q.back(c),{x*w.x+z*w.z,w.y,x*w.z+z*w.x});
    }
    template<class Fleet> void vehicles(const Posed& q,P o,const Fleet& f){
        if(f.eight.empty()&&!f.all.empty()){valid=false;return;}
        for(const auto& w:f.eight)for(int j=0;j<w.n;j++){
            if(w.to[j]>=0)continue;
            P l{w.lo[0][j],w.lo[1][j],w.lo[2][j]},h{w.hi[0][j],w.hi[1][j],w.hi[2][j]};
            P m{w.mid[0][j],w.mid[1][j],w.mid[2][j]};
            // Car lights expand more than ship lights. Use twice the
            // maximum accepted pixel width (the largest expansion is
            // 1.5*1.1*1.05 pixel). In the bounded domain below a local
            // coordinate is at most 2^16 and a relevant ray length at
            // most 2^18. Half a metre covers float conversions, slab
            // subtraction, reciprocal, multiplication and comparison.
            double pad=2*pixelLimit*((m-o).size()+w.half[j])+.5;
            add(q,o,l,h,pad);
        }
    }
    MovingBounds(const Snapshot& crew,P eye,P a,P b):origin(eye),snapshot(crew),owner(crew.get()){
        parallel[0].start(a);parallel[1].start(b);
        for(auto& face:depth)for(auto& row:face)std::fill_n(row,width,1.e30f);
        // The inverse of into() is back() divided by c*c+s*s on
        // horizontal axes. With the guards here and in project(), both
        // the rotation error and the parallel-axis 1e-12 cutoff are far
        // below the 2 mm padding on the double-precision form boxes.
        for(const auto& q:crew->all){
            P o=q.into(eye-q.at);
            if(!(std::abs(q.s*q.s+q.c*q.c-1.)<1.e-10&&o.dot(o)<65536.*65536.)){valid=false;break;}
            const Form* base=q.form.get();
            if(const auto* lit=dynamic_cast<const ships::Lit*>(base))base=lit->in.get();
            if(const auto* traffic=dynamic_cast<const ships::Traffic*>(base))vehicles(q,o,*traffic);
            else if(const auto* cars=dynamic_cast<const ships::Cars*>(base))vehicles(q,o,*cars);
            else add(q,o,q.form->lo,q.form->hi,.002);
            if(!valid)break;
        }
    }
    bool clear(const Snapshot& crew,P eye,P d,double far,double pixel)const{
        if(!valid||inside||!same(crew)||eye.x!=origin.x||eye.y!=origin.y||eye.z!=origin.z||!(pixel>=0&&pixel<=pixelLimit))return false;
        const double x=std::abs(d.x),y=std::abs(d.y),z=std::abs(d.z);
        int face;double u,v,m;
        if(x>=y&&x>=z){face=(d.x<0);u=d.y;v=d.z;m=x;}
        else if(y>=z){face=2+(d.y<0);u=d.z;v=d.x;m=y;}
        else {face=4+(d.z<0);u=d.x;v=d.y;m=z;}
        if(!(m>=.5&&m<=1.1&&std::abs(u)<=m&&std::abs(v)<=m))return false;
        const double r=1./m;
        if(!(far*m<depth[face][bin(v*r)][bin(u*r)]))return false;
        // Crowd::walk sets the per-thread lighting state before traversal.
        craft::sunHigh=crew->sunUp;ships::night=crew->nightNow;
        return true;
    }
};
struct Kept {
    std::unique_ptr<MovingBounds> moving;
    std::once_flag widened;std::unique_ptr<Wide> wide_;Wide& wide(){std::call_once(widened,[&]{wide_=std::make_unique<Wide>(w,h);});return *wide_;}
    std::once_flag dotted;std::shared_ptr<Dots> dots;                   // PERI_CIV_POINTS: the small lamps of this picture
    std::vector<double> key;int w=0,h=0;
    std::once_flag baked;std::unique_ptr<peri::civ::SkyStore> store;
    // Storage only. Keep the existing absolute pixel centers and the full 5 by 5 filter across page boundaries.
    static constexpr int cw=32,ch=16;
    struct Page {
        Gathered value[cw*ch];
        static_assert(cw==32&&ch==16);
        // Hints only. The per-site state remains the publication barrier.
        // A racing scalar query can still claim any unfinished center.
        std::atomic<unsigned> requested{0};
        std::atomic<unsigned char> state[cw*ch]; // 0 untouched, 1 tracing, 2 published
        Page(){for(auto& x:state)x.store(0,std::memory_order_relaxed);}
    };
    const int across; const size_t count;
    // Allocate the per-view center data as a single fresh anonymous
    // mapping when available. It contains no previous camera's samples.
    // Keep lazy page initialization, including the original publication
    // order, so unrequested parts require no constructors.
    struct Pages {
        static constexpr size_t huge=2u<<20;
        unsigned char* memory=nullptr;
        size_t bytes=0;
        std::mutex first[64];
        explicit Pages(size_t count){
#ifdef MADV_HUGEPAGE
            if(count<64||count>16384)return;
            bytes=(sizeof(Page)*count+huge-1)&~(huge-1);
            void* p=mmap(nullptr,bytes,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
            if(p==MAP_FAILED)return;
            madvise(p,bytes,MADV_HUGEPAGE);
            memory=static_cast<unsigned char*>(p);
#endif
        }
        ~Pages(){
            static_assert(std::is_trivially_destructible_v<Page>);
            if(memory)munmap(memory,bytes);
        }
        __attribute__((noinline)) Page* create(size_t i,std::atomic<Page*>& entry){
            std::lock_guard<std::mutex> hold(first[i%64]);
            Page* p=entry.load(std::memory_order_acquire);
            if(!p){
                p=new (memory+i*sizeof(Page)) Page;
                entry.store(p,std::memory_order_release);
            }
            return p;
        }
    };
    Pages pages;
    const std::unique_ptr<std::atomic<Page*>[]> slots;
    struct Eyes {Eyed value[cw*ch];std::atomic<unsigned char> state[cw*ch];Eyes(){for(auto& x:state)x.store(0,std::memory_order_relaxed);}};      // 0 untouched, 1 being written, 2 there
    std::unique_ptr<std::atomic<Eyes*>[]> eyed;                         // only with PERI_CIV_ONCE
    Eyes& eyes(int x,int y){auto& slot=eyed[size_t(y/ch)*across+x/cw];Eyes* p=slot.load(std::memory_order_acquire);
        if(!p){std::unique_ptr<Eyes> fresh(new Eyes);if(slot.compare_exchange_strong(p,fresh.get(),std::memory_order_acq_rel,std::memory_order_acquire))p=fresh.release();}return *p;}
    static bool once(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_ONCE"),*w=std::getenv("PERI_CIV_EVENWIDTH");return e&&*e=='1'&&w&&*w=='1';}();return on;}
    Kept(std::vector<double> k,int width,int height):key(std::move(k)),w(width),h(height),
        across((w+cw-1)/cw),count(size_t(across)*((h+ch-1)/ch)),pages(count),slots(new std::atomic<Page*>[count]){
        for(size_t i=0;i<count;++i)slots[i].store(nullptr,std::memory_order_relaxed);
        if(once()){eyed.reset(new std::atomic<Eyes*>[count]);for(size_t i=0;i<count;++i)eyed[i].store(nullptr,std::memory_order_relaxed);}
    }
    // A caller holds the view, and hence this Kept, from lookup through the last read.
    ~Kept(){for(size_t i=0;i<count;++i){if(!pages.memory)delete slots[i].load(std::memory_order_relaxed);if(eyed)delete eyed[i].load(std::memory_order_relaxed);}}
    Page& page(int x,int y){
        auto& slot=slots[size_t(y/ch)*across+x/cw];
        Page* p=slot.load(std::memory_order_acquire);
        if(!p){
            if(pages.memory)return *pages.create(size_t(y/ch)*across+x/cw,slot);
            std::unique_ptr<Page> fresh(new Page);
            if(slot.compare_exchange_strong(p,fresh.get(),std::memory_order_acq_rel,std::memory_order_acquire))p=fresh.release();
        }
        return *p;
    }
};
extern "C" __attribute__((weak)) int civSunGives(int,const double*,double,double);
struct View {const Place& at;P eye,sun[2];double radius[2];int open,rays;double reach;std::FILE* probe;std::shared_ptr<const Crowd> forms;double hour;int more;bool turn;P ahead,right,over;double scale;int w,h;std::shared_ptr<Kept> kept;int test=0,gives=-1;bool gone(int k)const{return gives>=0&&!(gives>>k&1);}std::shared_ptr<const sunlist::Picture<Crowd>> list;
    dusk::Now late;                                                    // this picture's own dusk (PERI_CIV_LAMPDUSK_OWN)
#ifdef CIV_GLOW
    std::shared_ptr<const glow::Airy> shine;                            // what shines in the air, sorted by direction from this eye
#endif
    std::shared_ptr<const peri::civ::FarStore::Now> far;                   // PERI_CIV_FARMAP, else empty
    int cellOf(P d)const{const double z=d.dot(ahead);if(z<=0)return 0;const int x=int(std::floor(d.dot(right)/z*scale+w*.5)),y=int(std::floor(d.dot(over)/z*scale+h*.5));return (x&3)|(y&3)<<2;}};      // place of a pixel in its 4 x 4 block
static dusk::Now duskOf(const View& v){return dusk::own()?v.late:dusk::shared().get();}
static bool meet(const View& v,P o,P d,double from,double far,double pixel,FormHit& best){
    if(v.kept&&from>=0&&v.kept->moving->empty(v.forms,o,d,far))return false;
    bool any=false;const Form* who=nullptr;const civ::slim::Eye now_(o.x==v.eye.x&&o.y==v.eye.y&&o.z==v.eye.z?pixel:0);
    v.forms->walk(o,d,from,far,[&](const Posed& q){
        const P a=q.into(o-q.at),b=q.into(d);FormHit h;
        if(q.near(a,b,from,far)&&q.form->trace(a,b,from,far,pixel,h)&&h.t<far){far=h.t;best=h;best.flat=q.back(h.flat);best.normal=q.back(h.normal);if(h.sideShare>0)best.side=q.back(h.side);best.paneN=q.back(h.paneN);best.wholeAt=q.at;any=true;who=q.form.get();}
        return false;
    });
    if(any&&dusk::own())if(const auto* r=dynamic_cast<const my::Rise*>(who))my::Rise::dim(best,dusk::rise(r->rank,v.late));
    return any;
}
// As meet() for the ray through the middle of pixel i j, searched once. Kept rounded, and the one who searched gets it rounded too: all see the same.
static bool meetEyed(const View& v,int i,int j,P way,double far,double pixel,FormHit& h){
    if(v.kept->moving->clear(v.forms,v.eye,way,far,pixel))return false;
    bool there=false;v.forms->walk(v.eye,way,.02,far,[&](const Posed& q){there=there||q.near(q.into(v.eye-q.at),q.into(way),.02,far);return there;});if(!there)return false;      // most of the picture: no box on the way, nothing to keep
    Kept& k=*v.kept;auto& page=k.eyes(i,j);const int at=(j%Kept::ch)*Kept::cw+i%Kept::cw;Eyed& e=page.value[at];auto& state=page.state[at];
    const auto give=[&](const Eyed& e){if(!e.met||!(e.t<far))return false;const float* a=e.v;h=FormHit{};h.t=e.t;h.flat={a[0],a[1],a[2]};h.normal={a[3],a[4],a[5]};h.colour={a[6],a[7],a[8]};h.glow={a[9],a[10],a[11]};h.rough=a[12];h.metal=a[13];h.soft=a[14];return true;};
    if(state.load(std::memory_order_acquire)==2&&(e.met||far<=e.t))return give(e);
    FormHit g;const bool met=meet(v,v.eye,way,.02,far,pixel,g);if(met&&g.pane){h=g;return true;}      // clear glass is never kept
    Eyed mine;mine.met=met;mine.t=met?g.t:far;const P* from[4]={&g.flat,&g.normal,&g.colour,&g.glow};for(int n=0;n<4;++n){mine.v[3*n]=float(from[n]->x);mine.v[3*n+1]=float(from[n]->y);mine.v[3*n+2]=float(from[n]->z);}mine.v[12]=float(g.rough);mine.v[13]=float(g.metal);mine.v[14]=float(g.soft);mine.v[15]=0;
    unsigned char none=0;if(state.compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_acquire)){e=mine;state.store(2,std::memory_order_release);}      // somebody else writing: they write the same
    return give(mine);
}
static double radiusOf(int m,const Solid& s){                       // metres, a guess by material; 0 for large pieces, because a wall is often several of them side by side
    if(std::max({s.h.x,s.h.y,s.h.z})>1.6)return 0;
    switch(m){case Timber:case Bark:return .002;case Hull:case Coat:case Dark:case Plate:case Rust:case Copper:case Bronze:return .001;case Granite:case Ashlar:case Lime:case Sand:case Pave:case Concrete:return .008;case Slab:return .014;case Pane:case Shopfront:case Workpane:case Lamp:return 0;default:return .004;}
}
static const Weather weather{.45,.42,.4,.35,{.43,.335,.235}};
// PERI_CIV_JOINTS=FILE: one line `joint X Y Z size way` for every place in the joints where a small plant may stand; metres from the planet's middle,
// on the drawn surface, from the very numbers the paving is drawn with. Not on stairs. Off without the variable.
static void joints(const Place& p){
    const char* name=std::getenv("PERI_CIV_JOINTS");if(!name||(name[0]=='1'&&!name[1]))return;std::FILE* f=std::fopen(name,"w");if(!f)stop(std::string("cannot write ")+name);int count=0;
    const auto& all=p.kit.lib.f.part[p.root].solid;
    for(size_t i=0;i<all.size();++i){
        const auto g=p.grounds.find(int(i));if(g==p.grounds.end()||g->second.as>=0||g->second.g.stairs||p.beneath.count(int(i)))continue;const Solid& q=all[i];if(q.kind!=Box)continue;
        const double mid=q.c.dot(q.u)+g->second.phase;way::tufts(mid-q.h.x,mid+q.h.x,g->second.g,weather,[&](double s,double x,double size){
            const P at=p.origin+p.outside(q.c+q.u*(s-mid)+q.w*x+q.v*q.h.y);std::fprintf(f,"joint %.4f %.4f %.4f %.3f %u\n",at.x,at.y,at.z,size,g->second.g.seed);++count;});
    }
    std::fclose(f);std::fprintf(stderr,"PERI_CIV: %d places for small plants in the joints\n",count);
}
// PERI_CIV_MEANS=1: detail finer than a pixel is read from stored means of walls, paving and metal (civ/worlds/engine). Made ahead (civ-ahead.hpp), then only read.
static sett::Lane settLane(const way::Ground& g,const Weather& w){
    sett::Lane q;q.half=g.half;q.seed=g.seed;q.use=g.use;q.shade=std::max(g.shade,.3+.2*((g.left==way::House)+(g.right==way::House)));q.earth=sett::soilOf(w);
    q.age=.25+.6*skin::rnd(int(g.seed),5,77);q.kind=g.half>3.2?sett::Slab:g.half>2.3?sett::Main:g.half>1.9?sett::Market:g.half<1.1||g.seed%5==0?sett::Poor:sett::Plain;
    q.drain=g.half<.75?0:g.right==way::House?1:g.left==way::House?-1:g.half>1?1:0;return q;
}
#include "civ-means-key.hpp"
struct Stored {wall::Means onWall;way::Means onWay;metal::Means onMetal;std::atomic<bool> done{false};static constexpr int walls=wall::Means::rows,ways=way::Means::rows,metals=metal::Means::rows;};
static Stored& storing(){static const std::unique_ptr<Stored> s=std::make_unique<Stored>();return *s;}
static bool meansOn(){static const bool on=number("PERI_CIV_MEANS",0)!=0;return on;}
static const Stored* stored(){return meansOn()&&storing().done.load(std::memory_order_acquire)?&storing():nullptr;}
// A flat box of cloth: its weave, seams and hems, and the light it lets through. Shape (sag, folds, wind) comes with the kit's own cloth body.
struct Drape {cloth::Result r;double thick;};
template<class Hit> static bool drape(const Hit& h,double px,Drape& out){
    if(h.mat!=Cloth&&h.mat!=Saffron&&h.mat!=Indigo&&h.mat!=Wool&&h.mat!=Olive||!h.what||h.what->kind!=Box)return false;
    const Solid& q=*h.what;const double a=q.h.x,b=q.h.y,c=q.h.z,thin=std::min({a,b,c});if(thin>.03||a+b+c-thin-std::max({a,b,c})<.06)return false;
    sag::Hang g;g.sag=g.folds=0;g.spans=1;g.seed=h.key%100003u;P x=q.u,y=q.v,z=q.w;
    if(b==thin){g.X=a;g.Z=c;g.hung=false;}else if(c==thin){y=q.w;z=q.v*-1.;g.X=a;g.Z=b;g.hung=true;}else{x=q.w;y=q.u;z=q.v*-1.;g.X=c;g.Z=b;g.hung=true;}
    const double face=h.ln.dot(y);if(std::abs(face)<.5)return false;
    const P at=h.local-q.c;out.r=cloth::surface(g,h.mat,at.dot(x),at.dot(z),face>0?1:-1,px,h.key,weather);
    const auto turn=[&](P n){return (x*n.x+y*n.y+z*n.z).unit();};out.r.s.normal=turn(out.r.s.normal);out.r.s.flat=turn(out.r.s.flat);out.thick=2*thin;return true;
}
// Single pieces of wood and metal. body: the piece as the material wants it; a flat metal roof is turned so that w points down its fall.
struct Piece {bool isWood=false,isMetal=false;metal::Use use;Solid body;};
template<class Hit> static unsigned homeOf(const Hit& h){return h.house?h.house:h.owner|1u;}             // one number per house, never 0
static Piece pieceOf(const Found& h){
    Piece r;if(!h.what)return r;const P e=h.what->h;const double big=std::max({e.x,e.y,e.z});
    if(h.mat==Timber||h.mat==Bark){r.isWood=big<2.5;if(r.isWood)r.body=*h.what;return r;}
    if(h.mat!=Rust&&h.mat!=Dark&&h.mat!=Hull&&h.mat!=Coat&&h.mat!=Plate&&h.mat!=Copper&&h.mat!=Bronze)return r;
    if(h.mat==Plate&&big>1.6)return r;                               // hull walls belong to wall.hpp: belts and rows of plates
    r.isMetal=true;r.use.house=homeOf(h);r.body=*h.what;Solid& b=r.body;
    if(b.kind==Box&&e.y<.12&&std::min(e.x,e.z)>.8&&b.v.y>.7&&h.mat!=Bronze&&h.mat!=Copper){
        if(std::abs(b.u.y)>std::abs(b.w.y)){const P u=b.u;b.u=b.w;b.w=u*-1.;std::swap(b.h.x,b.h.z);}
        if(b.w.y>0){b.w=b.w*-1.;b.u=b.u*-1.;}
        r.use.as=metal::Ribbed;
    }
    return r;
}
static int looksMost(){static const int n=std::clamp(int(number("PERI_CIV_LOOKS",6)),1,6);return n;}      // 1: one look per pixel, as wide as its long side, as before 22 December 2026 15:00
static bool plain(){static const bool on=number("PERI_CIV_PLAIN",0);return on;}      // materials and glass left out altogether: only for measuring what they cost
static Surface grey(P n){Surface s;s.colour={.4,.36,.3};s.rough=.9;s.metal=0;s.normal=n;return s;}
static bool dark(const View& v){return dusk::dark(v.sun[0].y,v.sun[1].y);}         // the lamps come on when both suns are low
// PERI_CIV_THIN: the eye's own rays pass bodies thinner than the pixel; thinOf() gives their shares.
static bool eyed(const View& v,const Forest& f,double pixel,P d,double from,Found& h){const civ::slim::Eye now(pixel);
#ifdef __AVX2__
    if(f.distantEye(v.at.root,v.eye,pixel))return f.traceDistant(v.at.root,v.eye,d,from,h);
#endif
    return f.trace(v.at.root,v.eye,d,from,h);}
// The first ray of a pixel: the search collects what is thin on its way. Good up to the body it met (reach); whoever looks further asks thinList().
struct ThinCaught {const void* of=nullptr;P d;double pixel=0,reach=-1;civ::slim::List q;};
static thread_local ThinCaught thinCaught;
static bool eyedFirst(const View& v,const Forest& f,double pixel,P d,Found& h){
    static const bool one=[]{const char* q=std::getenv("PERI_CIV_THINTWICE");return civ::slim::on()&&!(q&&*q=='1');}();if(!one)return eyed(v,f,pixel,d,.02,h);
    ThinCaught& c=thinCaught;c.of=&v;c.d=d;c.pixel=pixel;c.q.n=0;const civ::slim::Take now(&c.q);const bool found=eyed(v,f,pixel,d,.02,h);c.reach=h.t;return found;}
// Mean colour of each material, made once: 60 places on it, all directions, no weather marks of a place.
static P thinColour(int mat){
    static const std::array<P,64> all=[]{std::array<P,64> to;for(int m=0;m<64;++m){P sum{0,0,0};int n=0;for(int i=0;i<60;++i){const P at{i*1.37,i*.83+.4,i*2.11},side=i%3==0?P{0,1,0}:i%3==1?P{1,0,0}:P{0,0,1};const Surface one=wall::surface(m,at,side,.05,unsigned(i)*2654435761u,weather,wall::Cause{});if(one.colour.x>=0&&one.colour.x<2){sum=sum+one.colour;++n;}}to[size_t(m)]=n?sum*(1./n):P{.3,.28,.25};}return to;}();
    return all[size_t(std::clamp(mat,0,63))];}
// What trace() found thin in front of a pixel waits here for veils(), which the same thread asks a little later for the same rays.
struct ThinKept {const void* of=nullptr;P d;civ::slim::Sheet_ far;};
static thread_local std::array<ThinKept,128> thinKept;static thread_local unsigned thinNext=0;
static void thinList(const View& v,P d,double pixel,double far,civ::slim::List& q){v.at.kit.lib.f.slims(v.at.root,v.eye,d,.02,far,pixel,q);for(int i=0;i<q.n;++i)q.l[i].colour=thinColour(q.l[i].mat);}
// PERI_CIV_THINMAP=FILE (lab, needs PERI_CIV_THIN=1): one byte for each pixel of the first 1920 wide picture, rows from the top: how much of the pixel thin parts cover in front of the first whole body.
// Asked with twice the pixel's width, so that parts just beside the pixel count too: they are the ones that flash when the camera turns.
static void thinMap(const View& v,P d,double pixel,double far){
    static const char* file=std::getenv("PERI_CIV_THINMAP");if(!file||!*file||v.w!=1920)return;
    static unsigned char* map=[]()->unsigned char*{const size_t n=size_t(1920)*1080;const int f=::open(file,O_RDWR|O_CREAT|O_TRUNC,0644);if(f<0||::ftruncate(f,off_t(n)))return nullptr;void* p=::mmap(nullptr,n,PROT_READ|PROT_WRITE,MAP_SHARED,f,0);return p==MAP_FAILED?nullptr:static_cast<unsigned char*>(p);}();
    static std::once_flag first;static P eye,ahead;std::call_once(first,[&]{eye=v.eye;ahead=v.ahead;});if(!map||(v.eye-eye).size()>1e-6||(v.ahead-ahead).size()>1e-9)return;
    const double z=d.dot(v.ahead);if(z<=0)return;const int x=int(std::floor(d.dot(v.right)/z*v.scale+960)),y=1079-int(std::floor(d.dot(v.over)/z*v.scale+540));if(x<0||y<0||x>=1920||y>=1080)return;
    civ::slim::List q;v.at.kit.lib.f.slims(v.at.root,v.eye,d,.02,far,2*pixel,q);const double all=q.n?civ::slim::sheet(q,0,far,2*pixel).share:0;unsigned char& to=map[size_t(y)*1920+x];to=std::max(to,(unsigned char)std::lround(255*std::clamp(all,0.,1.)));
}
// The hit at t: all thin things in front of it take the light, the shadow and the share of sky that this ray really found there. Only what stands before the open sky is kept for veils().
// Known limit: a thin thing far in front of its background gets the haze and the light of the background.
static bool thinHit(const View& v,P d,double pixel,double t,bool mix_,Surface* s,const P* flat_=nullptr,double* to=nullptr,P* face=nullptr,double* part_=nullptr){
    thinMap(v,d,pixel,t);civ::slim::List q;ThinCaught& c_=thinCaught;if(c_.of==&v&&c_.d.x==d.x&&c_.d.y==d.y&&c_.d.z==d.z&&c_.pixel==pixel&&t<=c_.reach){for(int i=0;i<c_.q.n;++i)if(c_.q.l[i].t<t){q.l[q.n]=c_.q.l[i];q.l[q.n].colour=thinColour(q.l[q.n].mat);++q.n;}}else thinList(v,d,pixel,t,q);ThinKept& k=thinKept[thinNext++%128];k.of=&v;k.d=d;k.far=civ::slim::Sheet_{};if(!q.n)return false;if(flat_)civ::slim::settle(q,v.eye,d,t,*flat_,pixel);
    const double near_=mix_?0:t;k.far=civ::slim::sheet(q,0,near_,pixel);if(!mix_)return false;const auto a=civ::slim::sheet(q,near_,t,pixel);if(a.share>0){s->colour=s->colour*(1-a.share)+a.colour*a.share;s->metal*=1-a.share;s->rough+=(.8-s->rough)*a.share;}
    static const bool side=[]{const char* q=std::getenv("PERI_CIV_THINSIDE");return !(q&&*q=='0');}();if(side&&part_&&a.share>.02&&a.share<=.5&&a.face.dot(a.face)>1e-12){part_[0]=a.share;part_[1]=a.at;*face=a.face.unit();if(face->dot(d)>0)*face=*face*-1.;}      // less than half: it keeps its own side towards the light
    if(!side||!to||a.share<=.5||a.face.dot(a.face)<1e-12)return false;
    *to=a.at;*face=a.face.unit();if(face->dot(d)>0)*face=*face*-1.;if(part_)part_[0]=1-a.share;return true;}
// Lamps on a thin thing before the open sky: the two strongest, each only if nothing stands between.
static P thinLamps(const View& v,P on,P m,P colour){
    P all{0,0,0};if(v.forms->light.empty()||!dark(v))return all;struct One {double much=0,far=0;P light,way;};One best[2];
    for(int n:v.forms->nearest(on,true)){const LampSpot l=dusk::lit(v.forms->light[size_t(n)],duskOf(v));const P e=P{l.at[0],l.at[1],l.at[2]}-on;const double rr=e.dot(e),r=std::sqrt(rr);if(r>l.reach||r<1e-6)continue;const double c=e.dot(m)/r;if(c<=0)continue;
        const auto soft_=[](double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);};const double beam=l.edge<=-1?1:soft_((-(e.x*l.aim[0]+e.y*l.aim[1]+e.z*l.aim[2])/r-l.edge)/std::max(1e-3f,l.full-l.edge));One q;q.light=P{l.power[0],l.power[1],l.power[2]}*(c*beam*soft_((l.reach-r)/(l.reach/3))/(rr+l.size*l.size+.04));q.much=q.light.x+q.light.y+q.light.z;q.way=e*(1/r);q.far=r-l.size-.1;
        if(q.much>best[0].much)best[1]=best[0],best[0]=q;else if(q.much>best[1].much)best[1]=q;}
    for(const One& q:best)if(q.much>1e-4){Found h;h.t=q.far;if(q.far<=.05||!v.at.segment<true>(on+m*.05,q.way,h))all=all+q.light;}
    return {all.x*colour.x,all.y*colour.y,all.z*colour.z};}
// Rank of every lamp: in the open those in shade rather first, those under the free sky rather last, evenly spread, half of it chance, so a lane never comes on as one. Rooms: 5 + chance. -1: burns by day too (shops, work places), left alone. Made once.
static const std::vector<float>& lampRanks(){
    static const std::vector<float> rank=[]{const Place& p=place();const size_t n=p.lamps.size();const auto since=std::chrono::steady_clock::now();std::vector<float> key(n,-1.f),r(n,-1.f);
        const auto room=[&](size_t i){(void)i;return [&]{if(std::binary_search(p.workLamps.begin(),p.workLamps.end(),i))return 2;const auto in=[&](const std::vector<int>& q){return i<q.size()&&q[i]>=0;};if(in(p.shopList.ofLamp)&&p.shopList.burns(i,12.5))return 2;if(in(p.shopList.ofLamp)||in(p.shopList.ofRoom)||in(p.shopList.ofHome))return 1;return 0;}();};std::atomic<size_t> next{0};std::vector<std::thread> team;
        for(int k=0;k<8;++k)team.emplace_back([&]{for(size_t a;(a=next.fetch_add(256))<n;)for(size_t i=a;i<std::min(n,a+256);++i){if(const int k_=room(i)){if(k_==1)r[i]=float(3+civ::skin::rnd(int(i%1000003u),int(i/1000003u),979));continue;}const LampSpot& l=p.lamps[i];const P o{l.at[0],l.at[1],l.at[2]};int free=0;
            for(int j=0;j<8;++j){const P d{.819152*std::cos(.7853982*j+.3),.573576,.819152*std::sin(.7853982*j+.3)};Found g;g.t=60;free+=!p.trace(o+d*.5,d,1e-3,g,true);}
            key[i]=float(.45*free/8+.55*civ::skin::rnd(int(std::floor(o.x*4)),int(std::floor(o.z*4))*13+int(std::floor(o.y*4)),977));}});
        for(auto& t:team)t.join();std::vector<int> order;for(size_t i=0;i<n;++i)if(key[i]>=0)order.push_back(int(i));std::stable_sort(order.begin(),order.end(),[&](int a,int b){return key[size_t(a)]<key[size_t(b)];});
        for(size_t i=0;i<order.size();++i)r[size_t(order[i])]=float((i+.5)/order.size());
        for(size_t i=1;i<n;++i){const LampSpot &a=p.lamps[i-1],&b=p.lamps[i];if(r[i]>=0&&r[i-1]>=0&&b.edge>-1&&std::abs(a.at[0]-b.at[0])+std::abs(a.at[1]-b.at[1])+std::abs(a.at[2]-b.at[2])<.6f)r[i]=r[i-1];}      // the light a hood throws down belongs to the lamp in it
        if(std::getenv("PERI_CIV_CHECK"))std::fprintf(stderr,"PERI_CIV: ranks of %zu lamps in %.2f s, %zu in the open, %zu in rooms\n",n,std::chrono::duration<double>(std::chrono::steady_clock::now()-since).count(),order.size(),size_t(std::count_if(r.begin(),r.end(),[](float q){return q>=3;})));return r;}();return rank;}
static LampSpot ranked(size_t i){LampSpot l=place().lamps[i];if(dusk::wanted()){const float r=lampRanks()[i];if(r>=0)dusk::mark(l,2+r);}return l;}
static double rankAt(P p){return civ::skin::rnd(int(std::floor(p.x*4)),int(std::floor(p.z*4))*13+int(std::floor(p.y*4)),978)*.5;}      // stalls and strings: in the first half of dusk
// How far the lamp whose body is hit here has come up
static double bodyUp(const View& v,P on){
    if(!dusk::wanted())return 1;double best=.36,a=1;for(int n:v.forms->nearest(on,true)){const LampSpot& l=v.forms->burns()[size_t(n)];const double r=(P{l.at[0],l.at[1],l.at[2]}-on).size();if(r<best){best=r;a=dusk::length(l);}}
    return a<1.5||(a>3.5&&a<4.5)?1:dusk::rise(a>4.5?a-5:a-2,duskOf(v));}
static void glowing(Crowd& c){                                      // signs and holograms: their light, and which of them shine in the air
#ifdef CIV_GLOW
    std::vector<size_t> bright;for(size_t i=0;i<c.all.size();++i)if(dynamic_cast<const glow::Bright*>(c.all[i].form.get()))bright.push_back(i);
    std::stable_sort(bright.begin(),bright.end(),[&](size_t i,size_t j){const P& a=c.all[i].at;const P& b=c.all[j].at;return a.x!=b.x?a.x<b.x:a.z!=b.z?a.z<b.z:a.y<b.y;});      // by place: the order in c.all changes when a boat or a walker moves, and with it the list of lamps would be sorted anew
    for(size_t i:bright)c.airy.push_back(int(i));
    for(const bool last:{false,true})for(size_t i:bright){const auto* b=dynamic_cast<const glow::Bright*>(c.all[i].form.get());if(b->wanders()!=last)continue;      // what moves stands last, so that the sorting of the others can stay
        const Posed& q=c.all[i];
        for(const auto& s:b->spots()){const P at=q.at+q.back(s.at),aim=q.back(s.aim);LampSpot l;l.at[0]=float(at.x);l.at[1]=float(at.y);l.at[2]=float(at.z);l.aim[0]=float(aim.x);l.aim[1]=float(aim.y);l.aim[2]=float(aim.z);
            l.power[0]=float(s.power.x);l.power[1]=float(s.power.y);l.power[2]=float(s.power.z);l.size=float(s.size);l.edge=float(s.edge);l.full=float(s.full);l.reach=float(s.reach);if(dusk::wanted())dusk::mark(l,dynamic_cast<const civ::glow::Own*>(c.all[i].form.get())?2+rankAt(q.at):last?4.25:4);c.light.push_back(l);}
    }
#endif
}
static bool steady(){static const bool on=number("PERI_CIV_HOURS",0)!=0;return on;}
static double hourOf(const Place& p,const float* a){const double up[3]={p.up.x,p.up.y,p.up.z},s[3]={a[0],a[1],a[2]};const double h=peri::civ::localHour(up,s,number("PERI_CIV_BODY",0),number("PERI_CIV_OWNAXIS",0)!=0);if(!steady())return h;const double d=std::fmod(h+24,24.);if(d>=23.5||d<6.5)return 2.5;if(static const bool late_=number("PERI_CIV_LATE",0)!=0;late_&&d>=22.4)return 23.;return d<19&&up[0]*s[0]+up[1]*s[1]+up[2]*s[2]>=(dusk::wanted()?.20791169:.05)?12.5:21.;}
// What this file makes ahead of the picture (civ-ahead.hpp): the forms as they stand at this time, and for stills the stored sky.
struct Posing {std::shared_ptr<const Crowd> kept,burning[2];double when=0,madeFor=-1;std::vector<std::shared_ptr<const Form>> made;P sun[2];double hour=12,litAt[2]={-1,-1};
    struct Burnt {bool on;double hour;std::vector<LampSpot> light;std::shared_ptr<const Crowd::Nearby> town;};std::vector<std::shared_ptr<const Burnt>> burnt;};      // PERI_CIV_HOURS=1: the lamps of a time of day, sorted once
static Posing& posing(){static Posing q;return q;}
// PERI_CIV_LAMPREUSE=1: the lamp list of a picture nobody holds any more goes to the next picture. Its first part, the lamps of houses and streets, is the same for one state of the lamps
// and only ever read; the signs behind it are put on again each time. Without it 670 000 lamps are copied twice per picture on one core: once into the list, once more when the first sign makes it grow.
struct LampPool {
    struct Old {std::shared_ptr<const Posing::Burnt> of;std::vector<LampSpot> light;};
    std::mutex gate;std::vector<Old> old;                                   // at most three, the newest last
    static LampPool& get(){static LampPool* q=new LampPool;return *q;}      // never destroyed: pictures may outlive the statics
    static bool on(){static const bool q=number("PERI_CIV_LAMPREUSE",0)!=0;return q;}
    void give(std::shared_ptr<const Posing::Burnt> of,std::vector<LampSpot>&& light){Old gone;std::lock_guard<std::mutex> hold(gate);if(old.size()>=3){gone=std::move(old.front());old.erase(old.begin());}old.push_back({std::move(of),std::move(light)});}
    void take(const std::shared_ptr<const Posing::Burnt>& of,std::vector<LampSpot>& to){
        {std::lock_guard<std::mutex> hold(gate);for(size_t i=old.size();i--;)if(old[i].of==of){to=std::move(old[i].light);old.erase(old.begin()+std::ptrdiff_t(i));to.resize(of->light.size());return;}}
        to.reserve(of->light.size()+of->light.size()/16+4096);to.assign(of->light.begin(),of->light.end());}
};
// The kept forms with the lamps that burn under these suns: [0] street lamps off, [1] on. The forms themselves are shared, not made again. The caller holds the gate.
static std::shared_ptr<const Crowd> burning(Posing& q){
    ships::night=q.sun[0].y<.05&&q.sun[1].y<.02;craft::sunHigh=q.sun[0].y;      // ships: headlamps in the dark, cabin lamps as the sun sinks
    const bool on=dusk::dark(q.sun[0].y,q.sun[1].y)&&number("PERI_CIV_LAMPS",1);auto& to=q.burning[on?1:0];auto& at_=q.litAt[on?1:0];const Place& p=place();      // the suns as in dark() above
    if(to&&(std::abs(to->sunUp-q.sun[0].y)>1e-5||to->nightNow!=ships::night))to=nullptr;      // a kept set counts only for its own suns
    if(to&&at_!=q.hour){std::vector<int> turned;p.shopList.switched(at_,q.hour,turned);if(!turned.empty())to=nullptr;at_=q.hour;}
    if(!to){at_=q.hour;std::shared_ptr<const Posing::Burnt> known;if(steady())for(const auto& b:q.burnt)if(b->on==on&&b->hour==q.hour)known=b;const bool again=known&&LampPool::on();
        auto c=again?std::shared_ptr<Crowd>(new Crowd(*q.kept),[known](Crowd* x){LampPool::get().give(known,std::move(x->light));delete x;}):std::make_shared<Crowd>(*q.kept);c->sunUp=q.sun[0].y;c->nightNow=ships::night;c->light.clear();c->airy.clear();
        if(again)LampPool::get().take(known,c->light);else if(known)c->light=known->light;else if(!ShopFronts::on()){if(on){for(size_t k=0;k<place().lamps.size();++k)c->light.push_back(ranked(k));}else if(number("PERI_CIV_LAMPS",1))for(size_t i:p.workLamps)c->light.push_back(p.lamps[i]);}else if(number("PERI_CIV_LAMPS",1))for(size_t i=0;i<p.lamps.size();++i)if(((on||p.shopList.ofLamp[i]>=0)&&p.shopList.burns(i,q.hour))||(!on&&std::binary_search(p.workLamps.begin(),p.workLamps.end(),i)))c->light.push_back(ranked(i));for(Posed& o:c->all)o.form=my::day(std::move(o.form),!dusk::dark(q.sun[0].y,q.sun[1].y),rankAt(o.at));for(Posed& o:c->all)if(const auto* w=dynamic_cast<const land::Fades*>(o.form.get()))o.form=w->faded(land::evening(q.sun[0].y,q.sun[1].y));c->bulbs=c->light.size();glowing(*c);c->spread(place().lamps,known?known->town:nullptr);if(steady()&&!known){auto b=std::make_shared<Posing::Burnt>();b->on=on;b->hour=q.hour;b->light.assign(c->light.begin(),c->light.begin()+std::ptrdiff_t(c->bulbs));b->town=c->town;q.burnt.push_back(std::move(b));}to=std::move(c);}
    return to;
}
static void bake(const View& v);
#ifdef CIV_CARTS
// PERI_CIV_GIVEWAY=1: the crowd as this one eye sees it: vehicles near it bend their way round it. The caller holds the gate. Kept for the last eight eyes: the strips of a picture share it.
struct Given {std::shared_ptr<const Crowd> of,own;P eye;double when;};static std::vector<Given>& given(){static std::vector<Given> q;return q;}
static void forgetGiven(double time){auto& q=given();q.erase(std::remove_if(q.begin(),q.end(),[&](const Given& k){return k.when!=time;}),q.end());}      // the caller holds the gate
static std::shared_ptr<const Crowd> giving(const std::shared_ptr<const Crowd>& all,P eye,double time){
    auto& kept=given();for(const Given& k:kept)if(k.of==all&&(k.eye-eye).size()<1e-9)return k.own;
    std::shared_ptr<Crowd> own;for(size_t i=0;i<all->all.size();++i){const auto* dark=dynamic_cast<const my::Out*>(all->all[i].form.get());const auto* rise=dynamic_cast<const my::Rise*>(all->all[i].form.get());const auto* v=dynamic_cast<const carts::Vehicle*>(dark?dark->of.get():rise?rise->of.get():all->all[i].form.get());if(!v||v->number<0)continue;const P m=v->q.at-eye;if(m.x*m.x+m.z*m.z>20*20)continue;auto f=carts::makeFor(unsigned(v->number),time,eye);if(!f)continue;if(!own){own=std::make_shared<Crowd>();own->lender=all->lender?all->lender:all;own->all=all->all;own->node=all->node;own->airy=all->airy;own->bulbs=all->bulbs;own->town=all->town;own->mine=all->mine;own->dry=all->dry;own->nightNow=all->nightNow;own->sunUp=all->sunUp;own->core=all->core;}if(dark)own->all[i].form=std::make_shared<const my::Out>(std::move(f));else if(rise){const auto* b=dynamic_cast<const glow::Bright*>(f.get());own->all[i].form=std::make_shared<const my::Rise>(f,b,rise->rank);}else own->all[i].form=std::move(f);}      // by day the vehicle comes in a cover that keeps its lamps out
    if(own)own->refit();const std::shared_ptr<const Crowd> out=own?std::shared_ptr<const Crowd>(own):all;if(kept.size()>=8)kept.erase(kept.begin());kept.push_back({all,out,eye,time});return out;}
#endif
// The renderer's own river at a boat (end of civ-city-draw.hpp): the very waves the picture shows. at: metres from the planet's middle; off: metres from there. out: height against still water, slope (planet's axes), depth.
#include "wash-track.hpp"
extern "C" __attribute__((weak)) int periCivWaterAt(const double at[3],const float off[3],double time,float out[5]);
#define CIV_WATER_CONTACT
static civ::afloat::Water contact(const Place& p,P at,double x,double z,double t){
    civ::afloat::Water w;if(!periCivWaterAt)return w;const P c=p.origin+p.outside(at),o=p.outside(P{x-at.x,0,z-at.z});const double c_[3]={c.x,c.y,c.z};const float o_[3]={float(o.x),float(o.y),float(o.z)};float q[5];
    if(!periCivWaterAt(c_,o_,t,q))return w;const P s{q[1],q[2],q[3]};w.wet=true;w.height=q[0];w.ahead=s.dot(p.east);w.port=s.dot(p.north);w.depth=q[4];return w;
}
// Boats under way. No list: every so often a workboat at the quay has a sister that goes up and down the river before it, if the water there is free. Same hull, same planks: a form that looks into the town's own store of parts.
// How far up the water has reached on a hull in the last two seconds: nine points along either side, asked when the first ray needs them, from the very waves the picture shows. Metres in the boat's own height.
struct Lap {
    const Place* place;P at,middle;double spin,time,length,beam;civ::afloat::Frame f;mutable std::once_flag once;mutable float top[2][9];
    Lap(const Place* p,P at_,P middle_,double spin_,double time_,double length_,double beam_,civ::afloat::Frame f_):place(p),at(at_),middle(middle_),spin(spin_),time(time_),length(length_),beam(beam_),f(f_){}
    double reach(double along,double side)const{
        std::call_once(once,[&]{const double c=std::cos(spin),n=std::sin(spin);for(int s=0;s<2;++s)for(int i=0;i<9;++i){const double x=(i/8.-.5)*.96*length,z=(s?.42:-.42)*beam,wx=c*x+n*z,wz=-n*x+c*z;double most=-1;
            for(int k=0;k<6;++k){const civ::afloat::Water w=contact(*place,middle,at.x+wx,at.z+wz,time-.35*k);most=std::max(most,(P{wx,w.wet?double(w.height):0.,wz}-f.at).dot(f.v)-.03*k);}top[s][i]=float(std::clamp(most,-.4,.7));}});
        const double u=std::clamp((along/(.96*length)+.5)*8,0.,7.9999);const int i=int(u);const double a=skin::soft(u-i),b=std::clamp(.5+.5*side/(.42*beam),0.,1.);const auto on=[&](int s){return top[s][i]*(1-a)+top[s][i+1]*a;};return on(0)*(1-b)+on(1)*b;
    }
};
struct Sailing final:Form {
    std::shared_ptr<const Lap> lap;
    const Forest& in;int part;civ::afloat::Frame f;unsigned key;int dress=0;unsigned house=0;std::shared_ptr<const Forest> own;      // own: a rope has its form from this picture alone
    Sailing(const Forest& q,int part_,civ::afloat::Frame g,unsigned key_=0,std::shared_ptr<const Forest> own_=nullptr):in(q),part(part_),f(g),key(key_?key_:unsigned(part_)*7u+1u),own(std::move(own_)){const Box3& b=in.part[size_t(part)].box;lo={1e9,1e9,1e9};hi=lo*-1.;for(int i=0;i<8;++i){const P c=f.out({i&1?b.hi.x:b.lo.x,i&2?b.hi.y:b.lo.y,i&4?b.hi.z:b.lo.z});lo={std::min(lo.x,c.x),std::min(lo.y,c.y),std::min(lo.z,c.z)};hi={std::max(hi.x,c.x),std::max(hi.y,c.y),std::max(hi.z,c.z)};}}
    Sailing(const Forest& q,int part_,civ::afloat::Frame g,const Place::HullAs& a):Sailing(q,part_,g,a.key){dress=a.dress;house=a.house;}
    bool meets(P o,P d,double from,double far,Found& h,bool any)const{const P q=o-f.at;h.t=far;const bool met=in.trace(part,{q.dot(f.u),q.dot(f.v),q.dot(f.w)},{d.dot(f.u),d.dot(f.v),d.dot(f.w)},from,h,any,key);if(met){if(dress)h.mat=civ::dressed(dress,h.mat);if(house)h.house=house;}return met;}
    struct Memo {long long boat=0;P o,d;double from=0,far=0;bool met=false;Found h;};static Memo& memo(){static thread_local Memo m;return m;}      // the last ray that asked its own hull first
    const long long id=[]{static std::atomic<long long> n{0};return ++n;}();      // an address comes back in a later picture, a number does not
    static bool& bare(){static thread_local bool b=false;return b;}      // true: only where the hull is, not what it looks like
    struct Bare {const bool was=bare();Bare(){bare()=true;}~Bare(){bare()=was;}};
    bool trace(P o,P d,double from,double far,double pixel,FormHit& out)const override{
        const Memo& k=memo();const auto same=[](P a,P b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
        Found h;if(k.boat==id&&k.from==from&&k.far>=far&&same(k.o,o)&&same(k.d,d)){if(!k.met||!(k.h.t<far))return false;h=k.h;}else if(!meets(o,d,from,far,h,false))return false;const auto turn=[&](P n){return (f.u*n.x+f.v*n.y+f.w*n.z).unit();};P flat=turn(h.n);if(flat.dot(d)>0)flat=flat*-1.;if(bare()&&!own){out=FormHit{};out.t=h.t;out.flat=out.normal=flat;out.whole=this;last()=whole(h);return true;}const double px=h.t*pixel/std::max(.2,std::abs(flat.dot(d)));
        const Piece w=pieceOf(h);const Surface s=w.isWood?wood::surface(w.body,h.local,h.ln.unit(),px,h.key,weather):w.isMetal?metal::surface(w.body,h.local,h.ln.unit(),px,h.key,weather,w.use):wall::surface(h.mat,h.local,h.ln.unit(),px,h.key,weather,wall::Cause{});
        P n=turn(h.ax[0]*s.normal.x+h.ax[1]*s.normal.y+h.ax[2]*s.normal.z);if(n.dot(d)>0)n=flat;out=FormHit{};out.t=h.t;out.flat=flat;out.normal=n;out.colour=s.colour;out.rough=s.rough;out.metal=s.metal;
        if(!own){out.whole=this;last()=whole(h);}return true;}
    bool blocks(P o,P d,double from,double far,double)const override{Found h;return meets(o,d,from,far,h,true);}
    // A hull is built like the town, so close by it is drawn like the town: joints, edges, panes with a room behind them. For that trace() takes the full hit, in the town's axes.
    Found whole(Found h)const{const auto turn=[&](P n){return f.u*n.x+f.v*n.y+f.w*n.z;};h.n=turn(h.n);for(P& a:h.ax)a=turn(a);return h;}
    static Found& last(){static thread_local Found h;return h;}
};
static bool solid(const Place& p,P o,P d,double from,Found& h,bool any);
struct Round {washtrack::Track way;P middle,along,out;int part=-1;size_t as=0;civ::afloat::Craft hull;};
static const std::vector<Round>& rounds(){static const std::vector<Round> all=[]{
    std::vector<Round> r;const char* s=std::getenv("PERI_CIV_WASH");if(!s||*s=='0'||!civ::Fleet::on()||!periCivHulls||!number("PERI_CIV_WASHBOATS",1))return r;const Place& p=harbour();
    for(const auto& b:p.fleet.boat){if(b.hull.size!=civ::ShoreUse::Workboat||b.line.empty())continue;bool room=true;for(const Round& q:r)room&=(q.middle-b.at).size()>500;if(!room||r.size()>=6)continue;
        const P along{std::cos(b.spin),0,-std::sin(b.spin)};P out{-along.z,0,along.x};if((b.at-b.line[0].from).dot(out)<0)out=out*-1.;
        for(double half:{90.,60.}){Round q;q.way.half=half;q.way.radius=15;q.way.length=b.hull.length;q.way.beam=b.hull.beam;q.way.phase=std::fmod(std::abs(b.at.x)*7+std::abs(b.at.z)*3,300.);q.middle=b.at+out*(q.way.radius+13);q.along=along;q.out=out;q.part=b.part;q.hull=b.hull;q.as=size_t(&b-p.fleet.boat.data());
            bool clear=true;const double L=washtrack::round(q.way);for(int i=0;i<40&&clear;++i){const auto a=washtrack::at(q.way,(i*L/40-q.way.phase)/q.way.speed),c=washtrack::at(q.way,((i+1)*L/40-q.way.phase)/q.way.speed);const P u=q.middle+along*a.x+out*a.z,v=q.middle+along*c.x+out*c.z,w=(v-u).unit(),side{-w.z,0,w.x};
                clear=contact(p,q.middle,u.x,u.z,0).wet;for(double e:{-3.,0.,3.})for(double y:{.25,2.2}){Found h;h.t=(v-u).size()+1;clear=clear&&!solid(p,u+side*e+P{0,y,0},w,1e-3,h,true);}}
            if(!clear)continue;const P m=p.origin+p.outside(q.middle),x=p.outside(along),z=p.outside(out);q.way.c[0]=m.x;q.way.c[1]=m.y;q.way.c[2]=m.z;q.way.a[0]=float(x.x);q.way.a[1]=float(x.y);q.way.a[2]=float(x.z);q.way.o[0]=float(z.x);q.way.o[1]=float(z.y);q.way.o[2]=float(z.z);r.push_back(q);std::fprintf(stderr,"PERI_CIV: a boat under way at %.1f %.1f %.1f, run %.0f m\n",q.middle.x,q.middle.y,q.middle.z,2*half);break;}
    }return r;}();return all;}
// Moored boats belong to the picture: how they lie follows from its time alone, and nothing shared is ever moved. The town's own part holds an empty stand-in for each (ownFleet), so nobody else's number changes.
struct Moored {double time=0;std::vector<Posed> form;std::shared_ptr<const std::vector<Dry>> dry;};
// How every moored boat would lie at the moment k/4 s if it had no weight. Follows from k alone; pictures close in time, of any player, share it.
static std::shared_ptr<const std::vector<civ::afloat::Pose>> momentAt(long long k){
    using All=std::vector<civ::afloat::Pose>;static std::mutex gate;static std::vector<std::pair<long long,std::shared_ptr<const All>>> held;std::lock_guard<std::mutex> hold(gate);
    for(size_t i=0;i<held.size();++i)if(held[i].first==k){auto q=held[i];if(i+1<held.size()){held.erase(held.begin()+long(i));held.push_back(q);}return q.second;}
    const Place& p=harbour();auto r=std::make_shared<All>();r->reserve(p.fleet.boat.size());
    for(const auto& b:p.fleet.boat){const double c=sure::cos(b.spin),s=sure::sin(b.spin);civ::afloat::Craft hull=b.hull;hull.lag=0;
        r->push_back(civ::afloat::pose(hull,k*.25,[&](double x,double z,double t){civ::afloat::Water w=contact(p,b.at,b.at.x+c*x+s*z,b.at.z-s*x+c*z,t);const double e=w.ahead,n=w.port;w.ahead=c*e-s*n;w.port=s*e+c*n;return w;}));}
    if(held.size()>=96)held.erase(held.begin());held.push_back({k,r});return r;
}
static std::shared_ptr<const Moored> moor(double time,bool rest){
    const Place& p=harbour();auto r=std::make_shared<Moored>();r->time=time;std::shared_ptr<std::vector<Dry>> dry;if(!rest)dry=std::make_shared<std::vector<Dry>>();int moved=0,asked=0;double high=0,lean=0;
    for(const auto& b:p.fleet.boat){const double c=sure::cos(b.spin),s=sure::sin(b.spin);civ::afloat::Pose o;
        if(!rest){                                                // its weight evens out short waves: the smooth mean over its own time of answer, from shared moments a quarter of a second apart
            constexpr double span[4]={.6,1.2,1.6,1.4};const double H=span[std::clamp(b.hull.size,0,3)],h=.25;const size_t me=size_t(&b-p.fleet.boat.data());double all=0;
            for(long long k=(long long)std::ceil((time-H)/h);k*h<time+H;++k){const double g=1+sure::cos(3.14159265358979*(time-k*h)/H);const auto q=(*momentAt(k))[me];all+=g;o.rise+=g*q.rise;o.pitch+=g*q.pitch;o.roll+=g*q.roll;o.asked+=q.asked;}
            o.rise/=all;o.pitch/=all;o.roll/=all;}
        moved+=o.rise!=0||o.pitch!=0||o.roll!=0;asked+=o.asked;high=std::max(high,std::abs(o.rise));lean=std::max({lean,std::abs(o.pitch),std::abs(o.roll)});
        const civ::afloat::Frame f=civ::afloat::frame(b.at,b.spin,o),g=civ::afloat::frame({0,0,0},b.spin,o);auto hull_=std::make_shared<Sailing>(p.kit.lib.f,b.part,g,p.hullAs[size_t(&b-p.fleet.boat.data())]);if(!rest)hull_->lap=std::make_shared<Lap>(&p,b.at,b.at,b.spin,time,b.hull.length,b.hull.beam,g);r->form.push_back({std::move(hull_),b.at,1,0});
        if(dry)for(int i=0;i<b.cuts;++i)dry->push_back({b.cut+i,f.out({b.mid[size_t(i)],b.level[size_t(i)],0}).y,sure::tan(o.pitch)});
        for(const auto& l:b.line){auto own=std::make_shared<Forest>();civ::Part n=civ::Fleet::build(l,b,f);own->finish(n);own->part.push_back(std::move(n));const Forest& in=*own;r->form.push_back({std::make_shared<Sailing>(in,0,civ::afloat::Frame{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},unsigned(l.part)*7u+1u,std::move(own)),l.from,1,0});}}
    if(!rest)std::fprintf(stderr,"PERI_CIV: %d of %zu boats moved at %.3f s, %d questions to the water, highest %.3f m, most tilted %.3f, the picture's own\n",moved,p.fleet.boat.size(),time,asked,high,lean);
    r->dry=std::move(dry);return r;
}
static std::shared_ptr<const Moored> mooredAt(double time){           // the last few times are kept: pictures of several players take turns
    static std::mutex gate;static std::vector<std::shared_ptr<const Moored>> held;std::lock_guard<std::mutex> hold(gate);for(const auto& q:held)if(q->time==time)return q;
    auto q=moor(time,false);if(held.size()>=2)held.erase(held.begin());held.push_back(q);return q;      // each holds the ropes of every boat, some 5 MB; pictures in the making keep their own alive
}
// The boats as they were built, for whoever asks what is solid here at no particular time: feet, and the water that looks for its walls.
static const Crowd& resting(){static const Crowd all=[]{Crowd c;if(ownFleet()){const auto m=moor(0,true);for(const Posed& q:m->form)c.add(q);c.close();}return c;}();return all;}
static bool solid(const Place& p,P o,P d,double from,Found& h,bool any){
    bool hit=p.trace(o,d,from,h,any);if((hit&&any)||resting().empty())return hit;
    resting().walk(o,d,from,h.t,[&](const Posed& q){const P a=q.into(o-q.at),b=q.into(d);if(!q.near(a,b,from,h.t))return false;const auto* s=static_cast<const Sailing*>(q.form.get());Found g;if(!s->meets(a,b,from,h.t,g,any))return false;g.n=q.back((s->f.u*g.n.x+s->f.v*g.n.y+s->f.w*g.n.z).unit());h=g;hit=true;return any;});return hit;
}
static void launch(Crowd& to,double time){
    if(ownFleet()){const auto m=mooredAt(time);for(const Posed& q:m->form)to.add(q);to.dry=m->dry;}
    const auto& all=rounds();if(all.empty())return;const Place& p=harbour();std::vector<washtrack::Track> told;
    for(const Round& q:all){const auto s=washtrack::at(q.way,time);const P at=q.middle+q.along*s.x+q.out*s.z,ahead=q.along*s.cx+q.out*s.cz;const double spin=std::atan2(-ahead.z,ahead.x),c=std::cos(spin),n=std::sin(spin);
        civ::afloat::Pose o=civ::afloat::pose(q.hull,time,[&](double x,double z,double t){civ::afloat::Water w=contact(p,q.middle,at.x+c*x+n*z,at.z-n*x+c*z,t);const double e=w.ahead,m=w.port;w.ahead=c*e-n*m;w.port=n*e+c*m;return w;});o.pitch+=.018;
        auto hull_=std::make_shared<Sailing>(p.kit.lib.f,q.part,civ::afloat::frame({0,0,0},spin,o),p.hullAs[q.as]);hull_->lap=std::make_shared<Lap>(&p,at,q.middle,spin,time,q.hull.length,q.hull.beam,hull_->f);to.add({std::move(hull_),at,1,0});told.push_back(q.way);}
    periCivHulls(time,int(told.size()),told.data());
}
static void sail(double time){
    if(ownFleet())return;
    if(!civ::Fleet::on())return;Place& p=harbour();
    p.fleet.sail(p.kit.lib.f,p.cuts,time,[&](const civ::Fleet::Boat& b,double x,double z,double t){(void)b;(void)x;(void)z;(void)t;civ::afloat::Water w;      // not wet: the boat stays as it was placed
#ifdef CIV_WATER_CONTACT
        w=contact(p,b.at,x,z,t);
#endif
        return w;});
}
static void aheadParts(){
    using peri::civ::ahead::Where;static std::once_flag once;std::call_once(once,[]{
        const auto there=[](const Where& w){const Posing& q=posing();return q.kept&&q.when==w.time&&std::abs(q.madeFor-q.hour)<1e-4;};      // goods and signs depend on the hour too: two hours asked for at one time (the preparation does) are two crowds
        peri::civ::ahead::add({"forms",0,[there](const Where& w)->size_t{if(there(w))return 0;posing().made.assign(place().wishes.size(),nullptr);return std::max<size_t>(1,place().wishes.size());},
            [](const Where& w,size_t i){if(i<place().wishes.size()){const Wish& q=place().wishes[i];posing().made[i]=q.make(q.seed,w.time);}},
            [](const Where& w){sail(w.time);Posing& q=posing();const Place& p=place();auto fresh=std::make_shared<Crowd>();
#ifdef CIV_GLOW
                for(size_t i=0;i<q.made.size();++i)if(q.made[i]&&dynamic_cast<const glow::Bright*>(q.made[i].get())){const int k=p.shopList.near(p.wishes[i].at);if(k>=0&&!dynamic_cast<const civ::glow::Own*>(q.made[i].get())&&!shops::isOpen(p.shopList.all[size_t(k)],q.hour))q.made[i]=std::make_shared<shops::Dark>(std::move(q.made[i]));}      // a sign goes out with its shop
#endif
                {for(size_t i=0;i<p.warePlan.of.size();++i){const shops::Front& f=p.shopList.all[i];const wares::Ware w=p.warePlan.of[i];if(!w.kind||!shops::isOpen(f,q.hour))continue;      // put away when the shop shuts
                    const P in=f.gw*(1/std::sqrt(f.gw.dot(f.gw))),along=f.gu*(1/std::sqrt(f.gu.dot(f.gu)));fresh->add({wares::form(w),f.gate-in*.34-P{0,.25,0},-along.x,along.z});}}
                {static int said=0;const bool say=said<3;said+=say;int up=0;for(const shops::Front& f:p.shopList.all){auto s=shops::stands(f,q.hour);up+=shops::isOpen(f,q.hour);if(s.form)fresh->add({std::move(s.form),s.at,s.c,s.s});}if(say&&!p.shopList.all.empty())std::fprintf(stderr,"PERI_CIV: %d of %zu shops open at %.2f h\n",up,p.shopList.all.size(),q.hour);if(const size_t n=say?p.shopList.upper.size():0){size_t on=0;for(size_t i=0;i<n;++i)on+=p.shopList.upperOn(int(i),q.hour);std::fprintf(stderr,"PERI_CIV: %zu of %zu real upper rooms lit\n",on,n);}}
                for(size_t i=0;i<q.made.size();++i)if(q.made[i])fresh->add({std::move(q.made[i]),p.wishes[i].at,std::cos(p.wishes[i].spin),std::sin(p.wishes[i].spin)});launch(*fresh,w.time);fresh->close();
                q.kept=std::move(fresh);q.burning[0]=q.burning[1]=nullptr;q.when=w.time;q.madeFor=q.hour;},there});
        const auto kept=[](const Where&){return !meansOn()||storing().done.load(std::memory_order_acquire);};
        peri::civ::ahead::add({"means of materials",0,[kept](const Where& w)->size_t{if(!kept(w)&&civ::meansfile::load(storing(),civ::meansfile::agedOf<wall::Means>(0),PERI_CIV_MEANS_SOURCE))storing().done.store(true,std::memory_order_release);return kept(w)?0:size_t(Stored::walls+Stored::ways+Stored::metals);},
            [](const Where&,size_t n){Stored& s=storing();int i=int(n);if(i<Stored::walls){s.onWall.make(i,weather);return;}i-=Stored::walls;if(i<Stored::ways)s.onWay.make(i,weather);else s.onMetal.make(i-Stored::ways,weather);},
            [](const Where&){if(!storing().done.load(std::memory_order_acquire))civ::meansfile::save(storing(),civ::meansfile::agedOf<wall::Means>(0),PERI_CIV_MEANS_SOURCE);storing().done.store(true,std::memory_order_release);},kept});
        const auto view=[](const Where& w){return static_cast<const View*>(w.view);};const auto wanted=[view](const Where& w){return view(w)&&view(w)->kept&&number("PERI_CIV_STORE",0);};
        peri::civ::ahead::add({"stored sky",1,[=](const Where& w)->size_t{return wanted(w)&&!view(w)->kept->store;},[=](const Where& w,size_t){bake(*view(w));},{},[=](const Where& w){return !wanted(w)||view(w)->kept->store;}});
    });
}
static void ahead(const peri::civ::ahead::Where& w){std::string why;if(!peri::civ::ahead::complete(w,6,why))stop("not ready for this picture: "+why);}
// How far away the place is still drawn, metres: PERI_CIV_REACH, usual 60 km. And how far a ray is followed inside our own part.
static double reach(){static const double r=[]{const char* q=std::getenv("PERI_CIV_REACH");return q?std::atof(q):60000.;}();return r;}
static double longest(){return std::max(1e6,2*reach());}
static bool glassLight(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_GLASSLIGHT");return q&&*q=='1';}();return on;}
extern "C" __attribute__((weak)) void civPlaceGlass(const void*,const void*);using GlassAsk=std::function<void(const float(&)[3],float,std::vector<std::array<float,9>>&)>;
static void glassNear(const View& v,P mid,double reach,std::vector<std::array<float,9>>& out){
const Forest& f=v.at.kit.lib.f;const auto pane=[](int m){return m==Pane||m==Shopfront||m==Workpane;};std::vector<char> has(f.part.size(),0);double area[2]={0,0};const bool count=number("PERI_CIV_CHECK",0)!=0;double ray[4][5]{};std::vector<float> straight;std::vector<std::array<float,2>> each;      // for the count below: all glass, lit glass; per piece lumens and m2
for(size_t i=0;i<f.part.size();++i){for(const Solid& s:f.part[i].solid)if(pane(s.mat)){has[i]=1;break;}if(!has[i])for(const Copy& c:f.part[i].copy)if(c.part>=0&&size_t(c.part)<i&&has[size_t(c.part)]){has[i]=1;break;}}
const std::function<void(int,P,P,P,P,int)> go=[&](int which,P at,P u,P b,P w,int deep){
const Part& q=f.part[size_t(which)];const auto turn=[&](P e){return u*e.x+b*e.y+w*e.z;};
for(const Solid& s:q.solid)if(pane(s.mat)){
const P c=at+turn(s.c);if((c-mid).size()>reach)continue;P e[3]={turn(s.u*s.h.x),turn(s.v*s.h.y),turn(s.w*s.h.z)};if(e[1].size()<e[0].size())std::swap(e[0],e[1]);if(e[2].size()<e[0].size())std::swap(e[0],e[2]);      // e[0]: the thin way
const double a=e[1].size(),d=e[2].size(),thick=e[0].size();const P flat=e[1].cross(e[2]).unit();if(std::abs(flat.y)>.7||a*d<.01)continue;const int na=std::clamp(int(std::ceil(a)),1,12),nd=std::clamp(int(std::ceil(d)),1,12);
for(double side:{1.,-1.}){const P n=flat*side,along=P{n.z,0,-n.x}.unit();
for(int i=0;i<na;++i)for(int j=0;j<nd;++j){P sum{0,0,0};int seen=0;
for(int k=0;k<12;++k){const int spot=k/4;const double x=(2*(i+.5+(spot-1)*.27)/na-1),y=(2*(j+.5+(spot==1?.23:-.19))/nd-1);const P on=c+e[1]*x+e[2]*y+n*thick;      // three spots, each looked at straight, from both sides and from below
const P to=(n*-1.+(k%4==1?along*.7:k%4==2?along*-.7:k%4==3?P{0,.6,0}:P{0,0,0})).unit();const double run=.25/-to.dot(n);Found h;h.t=run+.5;const bool met=v.at.trace(on-to*run,to,1e-3,h);ray[k%4][0]+=1;if(!met||std::abs(h.t-run)>.05||!pane(h.mat)||!h.what){ray[k%4][!met?1:pane(h.mat)?2:3]+=1;continue;}
const Inside r=rooms().look(h,2.,v.hour,v.sun);if(r.glass){sum=sum+r.glow;++seen;ray[k%4][4]+=r.glow.y;if(count&&k%4==0)straight.push_back(float(r.glow.y*M_PI*.92));}}
const double here=4*a*d/(na*nd);area[0]+=here;if(!seen)continue;const P g=sum*(.92*M_PI/250/12*(4*a*d/(na*nd)));if(g.y<1e-4)continue;area[1]+=here;each.push_back({float(g.y*250),float(here)});const P m=c+e[1]*(2*(i+.5)/na-1)+e[2]*(2*(j+.5)/nd-1)+n*(thick+.02);
out.push_back({float(m.x),float(m.y),float(m.z),float(n.x),float(n.y),float(n.z),float(g.x),float(g.y),float(g.z)});}}}
if(deep<12)for(const Copy& c:q.copy)if(c.part>=0&&has[size_t(c.part)]){const Box3& x=f.part[size_t(c.part)].box;const P nu=turn(c.u*c.sx),nv=turn(c.v*c.sy),nw=turn(c.w*c.sz),na=at+turn(c.at),m=(x.lo+x.hi)*.5,h=(x.hi-x.lo)*.5;
const P o=na+nu*m.x+nv*m.y+nw*m.z;if((o-mid).size()-(nu.size()*h.x+nv.size()*h.y+nw.size()*h.z)>reach)continue;go(c.part,na,nu,nv,nw,deep+1);}};
go(v.at.root,{0,0,0},{1,0,0},{0,1,0},{0,0,1},0);
if(number("PERI_CIV_CHECK",0)&&!each.empty()){std::sort(each.begin(),each.end(),[](const auto& a,const auto& b){return a[0]/a[1]<b[0]/b[1];});const auto at=[&](double q){const auto& e=each[size_t(q*(each.size()-1))];return e[0]/e[1];};
std::fprintf(stderr,"GLASSLIGHT: %.0f m2 of glass (both sides), %.0f m2 give light; lumens a m2 at 5 25 50 75 95 %%: %.1f %.1f %.1f %.1f %.1f; a piece has %.2f m2\n",area[0],area[1],at(.05),at(.25),at(.5),at(.75),at(.95),area[1]/each.size());
for(int k=0;k<4;++k)std::fprintf(stderr,"GLASSLIGHT way %d: %.0f rays, missed all %.3f, pane at another depth %.3f, other thing first %.3f, lumens a m2 over all rays %.2f\n",k,ray[k][0],ray[k][1]/ray[k][0],ray[k][2]/ray[k][0],ray[k][3]/ray[k][0],ray[k][4]*M_PI*.92/ray[k][0]);
if(!straight.empty()){std::sort(straight.begin(),straight.end());double all=0;for(float x:straight)all+=x;const auto q=[&](double z){return double(straight[size_t(z*(straight.size()-1))]);};std::fprintf(stderr,"GLASSLIGHT straight looks that met a pane: %zu, lumens a m2 mean %.1f, at 10 25 50 75 90 95 99 %%: %.2f %.2f %.2f %.2f %.1f %.1f %.1f\n",straight.size(),all/straight.size(),q(.1),q(.25),q(.5),q(.75),q(.9),q(.95),q(.99));}}
}
// The far map (civ-far-shared.hpp): the city as it asks for it.
static int farCell(){static const int q=std::clamp(number("PERI_CIV_FARMAP",0),0,32);return q;}
static double farNear(int leg){static const double q[2]={farCell()?std::clamp(double(number("PERI_CIV_FARNEAR",40)),1.,40.):40.,farCell()?std::clamp(double(number("PERI_CIV_FARLATER",40)),1.,40.):40.};return q[leg];}
// Far-grid patches use the same immutable ordinary geometry as the
// nearby angular wave. The active city may still own carved rock.
static bool fieldSegment88(const Place& p,P o,P d,Found& h){
    if(!(::radialQueue88::enabled()&&!::radialQueue88::mobileRoot()&&
         slim::eye<=0&&slitshut::wide<=0&&p.root>=0&&h.t>.001))
        return p.trace(o,d,1e-3,h);
    ::radialQueue88::walk88::Ray r;
    r.on=o;r.to=d;
    ::radialQueue88::walk88::trace(p.kit.lib.f,p.root,&r,1,h.t);
    if(r.wall)h=r.hit.full();
    if(!p.hollows.empty()){
        Found g;g.t=h.t;
        if(p.hollows.rock(o,d,1e-3,g)){h=g;return true;}
    }
    return r.wall;
}
static peri::civ::FarStore& farStore(){
    static const Place& p=place();                                         // made before the store, so it outlives it
    static peri::civ::FarStore s({[](const double* o,const double* d,double far,double& t,double* n){Found h;h.t=far;const P way{d[0],d[1],d[2]};if(!fieldSegment88(p,{o[0],o[1],o[2]},way,h))return false;const P m=h.n.dot(way)>0?h.n*-1.:h.n;t=h.t;n[0]=m.x;n[1]=m.y;n[2]=m.z;return true;},
        [](const double* o,const double* d,double far,float* c){Found w;w.t=far;const P on{o[0],o[1],o[2]},to{d[0],d[1],d[2]};if(!fieldSegment88(p,on,to,w))return;const P m=w.n.dot(to)>0?w.n*-1.:w.n;Surface q;Drape veil;
            if(plain())q=grey(m);else if(drape(w,.4,veil))q=veil.r.s;else{wall::Cause of;of.house=homeOf(w);p.aging(of,on+to*w.t,m);double wide=.4;if(const Stored* s=stored()){of.stored(&s->onWall,p.above(on+to*w.t));wide=std::max(wide,wall::Means::to);}q=wall::surface(w.mat,w.local,w.ln.unit(),wide,w.key,weather,of);}
            c[0]=float(q.colour.x);c[1]=float(q.colour.y);c[2]=float(q.colour.z);},
        [](const double* o,const double* d){static const double all=(p.box.hi-p.box.lo).size();Found h;h.t=all;return p.segment<true>({o[0],o[1],o[2]},{d[0],d[1],d[2]},h);}},farCell(),number("PERI_CIV_FARREACH",600),std::max(80,number("PERI_CIV_FARFINE",320)),farNear(0),farNear(1));
    static std::once_flag once;std::call_once(once,[]{if(number("PERI_CIV_CHECK",0)){s.say=number("PERI_CIV_CHECK",0)>1;std::atexit([]{farStore().told();});}});return s;
}
static peri::civ::FarLight farLight(const peri::civ::FarStore::Now& t,P p,P d,double far,int leg=0){const double a[3]={p.x,p.y,p.z},b[3]={d.x,d.y,d.z};return farStore().at(t,a,b,far,leg);}
bool middle(double (&o)[3]){const P q=place().origin;if(!plain())(void)rooms();if(farCell())(void)farStore();o[0]=q.x;o[1]=q.y;o[2]=q.z;return true;}
std::shared_ptr<const View> prepare(const Camera& c,const float a[3],const float b[3],float ra,float rb){
    const Place& p=place();const P e=P{c.nearEye[0],c.nearEye[1],c.nearEye[2]}*1e6-p.origin;
    static const bool several_=number("PERI_CIV_SEVERAL",0)==1;static const int small_=number("PERI_CIV_SMALL",12);      // by size in the picture instead: thousandths of half its height
    if(several_?1000*.5*(p.box.hi-p.box.lo).size()<small_*e.size()*c.tanHalf:e.size()*c.tanHalf/.55>reach())return {};                         // as far as it looks, not metres alone: binoculars bring things nearer
    if(number("PERI_CIV_CHECK",0)){                                     // is something of ours right in front of the lens?
        static std::mutex one;static P last{1e30,0,0};static double then=-1;std::lock_guard<std::mutex> hold(one);const P at=p.inside(e);
        if((at-last).size()>1e-6||then!=c.preciseTime()){last=at;then=c.preciseTime();const auto high=[&](const float* q){return std::asin(std::clamp(p.inside(P{q[0],q[1],q[2]}).unit().y,-1.,1.))*180/M_PI;};const P f{c.forward.x,c.forward.y,c.forward.z},r{c.right.x,c.right.y,c.right.z},u{c.up.x,c.up.y,c.up.z};Found best;best.t=longest();
            for(int j=-6;j<=6;++j)for(int i=-10;i<=10;++i){Found h;h.t=best.t;const P d=p.inside((f+r*(c.tanHalf*c.w/c.h*i/10.)+u*(c.tanHalf*j/6.)).unit());if(p.trace(at,d,1e-4,h)&&h.t<best.t)best=h;}
            std::fprintf(stderr,"PERI_CIV: engine time %.0f, local time %.1f h, main sun %.1f and second sun %.1f degrees high, nearest thing in view %.2f m away, material %d%s\n",then,hourOf(p,a),high(a),high(b),best.t,best.mat,best.t<1.5?"  <-- TOO CLOSE TO THE LENS":"");}
    }
    static std::FILE* const probe=[]{const char* n=std::getenv("PERI_CIV_PROBE");return n?std::fopen(n,"a"):nullptr;}();
    const auto sun=[&](const float* q){return p.inside(P{q[0],q[1],q[2]}).unit();};
    // Made ahead, once per picture: prepare() runs for every strip. For stills the other strips wait here, before their first ray.
    aheadParts();
#ifdef CIV_GLOW
    static std::shared_ptr<const glow::Airy> shine;static double wide_=0;std::shared_ptr<const glow::Airy> seenAir;
#endif
    static std::mutex gate;std::shared_ptr<const Crowd> forms;peri::civ::ahead::Where where{{c.nearEye[0]*1e6,c.nearEye[1]*1e6,c.nearEye[2]*1e6},p.box.hi.x-p.box.lo.x,c.preciseTime(),2.*c.tanHalf/c.h};
    {std::lock_guard<std::mutex> hold(gate);Posing& q=posing();q.sun[0]=sun(a);q.sun[1]=sun(b);const dusk::Now late_=dusk::now(q.sun[0].y,q.sun[1].y);if(!dusk::own())dusk::shared().set(late_);if(dusk::wanted()&&!dusk::own())my::rising=[](double rank){return dusk::rise(rank,dusk::shared().get());};q.hour=hourOf(p,a);
#ifdef CIV_CARTS
        forgetGiven(where.time);
#endif
        ahead(where);forms=burning(q);
#ifdef CIV_CARTS
        if(carts::gives()&&carts::fleet())forms=giving(forms,p.inside(e),where.time);
#endif
#ifdef CIV_GLOW
        // One to two ms for a street, once per eye and moment, before the first ray; strips of the same picture share it.
        static std::shared_ptr<const Crowd> of;static P from{1e30,0,0};static dusk::Now lit_;const P eye=p.inside(e);if(of!=forms||(from-eye).size()>1e-9||wide_!=where.pixel||(dusk::own()&&(lit_.turn!=late_.turn||lit_.day!=late_.day))){lit_=late_;auto list=std::make_shared<my::Airier>();for(int i:forms->airy){const Posed& a=forms->all[size_t(i)];if(dusk::own())list->put(a.form.get(),a.at,std::atan2(a.s,a.c),late_);else list->add(a.form.get(),a.at,std::atan2(a.s,a.c));}list->set(eye,where.pixel);shine=std::move(list);of=forms;from=eye;wide_=where.pixel;}
        seenAir=shine;
#endif
    }
    // Local solar time from the main sun's place on its daily circle: 12 when it stands highest, before that it is in the east.
    const double hour=hourOf(p,a);
    std::shared_ptr<Kept> sky;
    if(number("PERI_CIV_EVEN",1)&&number("PERI_CIV_TURN",1)&&number("PERI_CIV_OPEN",6)>0){      // one store per picture, shared by its strips
        const P m=sun(a),q=sun(b);std::vector<double> id{e.x,e.y,e.z,double(c.forward.x),double(c.forward.y),double(c.forward.z),double(c.right.x),double(c.right.y),double(c.right.z),double(c.tanHalf),double(c.w),double(c.h),c.preciseTime(),m.x,m.y,m.z,q.x,q.y,q.z};
        static std::mutex door;static std::vector<std::shared_ptr<Kept>> held;std::lock_guard<std::mutex> hold(door);if(!number("PERI_CIV_FRESH",0))for(const auto& q:held)if(q->key==id)sky=q;      // several cameras may be drawn at once: the last four pictures keep their store
        if(!sky){
            sky=std::make_shared<Kept>(id,c.w,c.h);
            sky->moving=std::make_unique<MovingBounds>(forms,p.inside(e),m,q);
            static const size_t most=size_t(std::clamp(number("PERI_CIV_HELD",4),1,4));while(held.size()>=most)held.erase(held.begin());held.push_back(sky);}}
    auto made=std::make_shared<View>(View{p,p.inside(e),{sun(a),sun(b)},{ra,rb},std::clamp(number("PERI_CIV_OPEN",6),0,64),std::clamp(number("PERI_CIV_SUN",4),1,64),(p.box.hi-p.box.lo).size(),probe,std::move(forms),hour,number("PERI_CIV_MORE",0),number("PERI_CIV_TURN",1)!=0,
        p.inside(P{c.forward.x,c.forward.y,c.forward.z}),p.inside(P{c.right.x,c.right.y,c.right.z}),p.inside(P{c.up.x,c.up.y,c.up.z}),c.h*.5/c.tanHalf,c.w,c.h,std::move(sky)});
    if(sunlist::Picture<Crowd>::wanted())made->list=sunlist::carved(std::make_shared<sunlist::Picture<Crowd>>(p.kit.lib.f,p.root,made->forms,made->sun,made->radius,made->eye,1/made->scale,made->reach),p.hollows);
    made->late=dusk::now(made->sun[0].y,made->sun[1].y);
#ifdef CIV_GLOW
    made->shine=std::move(seenAir);
#endif
    if(farCell()){const double a_[3]={made->sun[0].x,made->sun[0].y,made->sun[0].z},b_[3]={made->sun[1].x,made->sun[1].y,made->sun[1].z};made->far=farStore().now(a_,b_);}
    if(glassLight()&&civPlaceGlass){const std::weak_ptr<const View> own=made;const GlassAsk ask=[own](const float(&m)[3],float r,std::vector<std::array<float,9>>& out){if(const auto v=own.lock())glassNear(*v,P{m[0],m[1],m[2]},r,out);};civPlaceGlass(made->forms->burns().data(),&ask);}
if(number("PERI_CIV_TEST",0))made->test=int((c.preciseTime()-std::floor(c.preciseTime()))*64+.5);      // 64ths of the engine's time choose the test: several in one run
    if(static const int ask_=number("PERI_CIV_SUNGIVES",0);ask_&&civSunGives){const P o_=p.origin,size_=p.box.hi-p.box.lo;const double R=o_.size(),half=.5*std::hypot(size_.x,size_.z)+std::hypot(.5*(p.box.hi.x+p.box.lo.x),.5*(p.box.hi.z+p.box.lo.z))+500,up_[3]={o_.x/R,o_.y/R,o_.z/R};made->gives=civSunGives(c.nearBody,up_,p.zero+std::max(0.,p.box.hi.y)+300+half*half/(2*R),half/R);
        if(static const bool say_=number("PERI_CIV_SUNGIVESSAY",0)!=0;say_)std::fprintf(stderr,"SUNGIVES %.0f: suns %.2f %.2f degrees, gives %d\n",c.preciseTime(),std::asin(made->sun[0].y)*57.2957795,std::asin(made->sun[1].y)*57.2957795,made->gives);}
    if(made->kept&&number("PERI_CIV_STORE",0)){where.view=made.get();std::call_once(made->kept->baked,[&]{std::lock_guard<std::mutex> hold(gate);ahead(where);});}      // only the stored sky is left to make here. Without the lock a picture of another moment could make the shared forms anew at the same time: a crash
    return made;
}
static double bodyShare(double wide,double far,double pixel){if(pointing()==3)return 0;const double x=std::clamp(2*wide/(far*pixel)-1.5,0.,1.);return x*x*(3-2*x);}      // how much of a lamp is drawn as a body: 0 under 1.5 pixels, 1 over 2.5
struct Aboard {const Sailing* boat=nullptr;P at{0,0,0};bool outer=false;};static thread_local Aboard aboard;      // the boat this pixel lies on, while it is being drawn; else none
static bool meetBare(const View& v,P o,P d,double from,double far,double pixel,FormHit& best){const Sailing::Bare b;return meet(v,o,d,from,far,pixel,best);}      // for this one ray only
static double hullFirst(P o,P d,double from,double far){if(!aboard.boat)return far;auto& k=Sailing::memo();k.boat=aboard.boat->id;k.o=o-aboard.at;k.d=d;k.from=from;k.far=far;k.h=Found{};k.met=aboard.boat->meets(k.o,d,from,far,k.h,false);return k.met?std::min(far,k.h.t*(1+1e-12)+1e-9):far;}
static bool blocked(const View& v,P o,P d,double far){
    if(aboard.boat){Found h;if(aboard.boat->meets(o-aboard.at,d,1e-3,far,h,true))return true;}
    Found h;h.t=far;if(v.at.segment<true>(o,d,h))return true;
    if(v.kept&&v.kept->moving->clearSun(v.forms,o,d))return false;
    return v.forms->walk(o,d,1e-3,far,[&](const Posed& q){if(aboard.boat&&q.form.get()==aboard.boat)return false;const P a=q.into(o-q.at),b=q.into(d);return q.near(a,b,1e-3,far)&&q.form->blocks(a,b,1e-3,far,0);});
}
// Free share of a sun's disc. Fixed points on the disc: nothing flickers, the half shadow has as many steps as rays.
static double thinned(const View& v,P o,P d){                       // share of light that thin layers let through, along the sun's middle
    if(v.kept&&v.kept->moving->clearSun(v.forms,o,d))return 1.;
    double f=1;v.forms->walk(o,d,1e-3,v.reach,[&](const Posed& q){const P a=q.into(o-q.at),b=q.into(d);if(q.near(a,b,1e-3,v.reach))f*=q.form->open(a,b,1e-3,v.reach);return f<=0;});return f;
}
static float discOf(const View& v,int k,P from,int rays);
static float discHere(const View& v,int k,P from,int rays);
static float disc(const View& v,int k,P from,int rays){return v.gone(k)?0.f:discHere(v,k,from,rays);}
static float discLand(const View& v,int k,P from,int rays){static const bool too=number("PERI_CIV_SUNGIVES",0)>1;return too?disc(v,k,from,rays):discHere(v,k,from,rays);}
static bool formsBlock(const View& v,P o,P d,double far){if(v.kept&&v.kept->moving->clearSun(v.forms,o,d))return false;return !v.forms->empty()&&v.forms->walk(o,d,1e-3,far,[&](const Posed& q){const P a=q.into(o-q.at),b=q.into(d);return q.near(a,b,1e-3,far)&&q.form->blocks(a,b,1e-3,far,0);});}
// PERI_CIV_THINFAR=2, a place whose pixel is wide metres across: the share of the sun that comes through what stands before it.
template<class Near> static float thinDisc(const View& v,int k,P from,double wide,bool gone,const Near& near){
    if(!civ::thinSum()||!(wide>.5))return near();if(gone)return 0;const P s=v.sun[k];float far=formsBlock(v,from,s,v.reach)?0.f:float(v.at.kit.lib.f.clear(v.at.root,from,s,1e-3,v.reach,wide));if(far>0&&!v.forms->empty())far*=float(thinned(v,from,s));
    if(wide>=1)return far;const double x=2*wide-1;return float(near()*(1-x)+far*x);
}
static float discHere(const View& v,int k,P from,int rays){
    bool veiled=true;
    const float free=v.list&&v.list->can(rays)?v.list->free(k,from,rays,veiled,[&](P d){return blocked(v,from,d,v.reach);}):discOf(v,k,from,rays);return free>0&&veiled&&!v.forms->empty()?free*float(thinned(v,from,v.sun[k])):free;}
static float discOf(const View& v,int k,P from,int rays){
    const P s=v.sun[k];if(rays<2)return blocked(v,from,s,v.reach)?0.f:1.f;
    const P a=(std::abs(s.y)<.9?P{0,1,0}:P{1,0,0}).cross(s).unit(),b=s.cross(a);int seen=0;
    for(int i=0;i<rays;++i){const double r=v.radius[k]*std::sqrt((i+.5)/rays),q=2.399963*i;seen+=!blocked(v,from,(s+a*(r*std::cos(q))+b*(r*std::sin(q))).unit(),v.reach);}
    return float(seen)/rays;
}
// One ray: true if it leaves our city, else the light of the wall it meets, added to `sky` and `suns`.
// Insert in the city's namespace after blocked(), formsBlock() and discOf().
// The static forest groups cast directions. Moving forms, natural hollows
// and the atmosphere remain per event. No exposure result is carried forward.
struct RadialLedger {
    using Group=::radialQueue88::pulse::Group;
    using Result=::radialQueue88::pulse::Response;
    struct Line {P value[2];Gathered* target;unsigned mask;int slot;};
    struct Record {Gathered* entry;std::atomic<unsigned char>* state;};
    static constexpr int limit=128;
    ::radialQueue88::beam8::Contact positions[limit];
    Group rays;
    Line lines[limit];
    Record records[64];
    int written=0,claimed=0;
    bool busy=false;
    const View* view=nullptr;
    unsigned char column=0;
    double depth=0;
    void begin(const View& v) {
        busy=true;view=&v;written=claimed=0;rays.hit=positions;
        rays.count=0;rays.reach=v.reach;rays.disk[0]=v.sun[0];rays.disk[4]=v.sun[1];
    }
    int cursor=0;
    void select(int slot,int x,double t) {
        cursor=slot;column=static_cast<unsigned char>(x&127);depth=t;
    }
    void take(Gathered& entry,std::atomic<unsigned char>& state,int x,double t) {
        column=static_cast<unsigned char>(x&127);depth=t;
        cursor=claimed;records[claimed++]={&entry,&state};
    }
    bool covered(unsigned slot,int k)const {
        const auto& v=*view;const P o=rays.hit[slot].origin;
        if(!v.at.hollows.empty()){
            Found h;h.t=v.reach;
            if(v.at.hollows.rock(o,v.sun[k],.001,h))return true;
        }
        // No aboard boat is admitted here. The original form traversal
        // still checks openings, moving people, traffic and interior props.
        return formsBlock(v,o,v.sun[k],v.reach);
    }
    void resolve(){
        Result hit;
        if(rays.count)::radialQueue88::pulse::shades(view->at.kit.lib.f,view->at.root,rays,hit);
        for(int i=0;i<written;++i){
            auto& e=lines[i];
            unsigned mask=e.mask;
            if(e.slot>=0)mask&=~unsigned(hit.blocked[e.slot]);
            for(int k=0;k<2;k++)if((mask&(k?16u:1u))&&(e.slot<0||!covered(e.slot,k)))
                e.target->back[k]=e.target->back[k]+e.value[k];
        }
        written=0;rays.count=0;
    }
    void submit(P o,P a,P b,unsigned flags,bool fixed=false){
        if(!flags)return;
        if(written==limit)resolve();
        int slot=-1;
        if(!fixed){
            slot=int(rays.count++);
            rays.hit[slot]={o,depth,column,static_cast<unsigned char>(flags)};
        }
        lines[written++]={{a,b},records[cursor].entry,flags,slot};
    }
    void constant(P a,P b){submit({},a,b,17,true);}
    void incident(P spot,P n,P left,P was,bool thin,double thick,P through){
        double z[2];P front[2],reverse[2];
        unsigned a=0,b=0;
        for(int k=0;k<2;++k){
            if(view->gone(k))continue;
            z[k]=n.dot(view->sun[k]);unsigned bit=k?16:1;
            if(z[k]>0){a|=bit;front[k]=left*z[k];}
            if(thin&&z[k]<0){
                b|=bit;
                reverse[k]=P{was.x*through.x,was.y*through.y,was.z*through.z}*-z[k];
            }
        }
        if(a)submit(spot,front[0],front[1],a);
        if(b)submit(spot-n*(.02+thick),reverse[0],reverse[1],b);
    }
    void publish(){
        if(written)resolve();
        const double weight=1./view->open;
        for(int i=0;i<claimed;++i){
            auto& e=records[i];
            for(P& p:e.entry->back)p=p*weight;
            e.state->store(2,std::memory_order_release);
        }
        claimed=0;
    }
    void finish(){publish();view=nullptr;busy=false;}
};
static bool look(const View& v,double j1,double j2,P o_,P way,double far,double px_,int q,P& sky,P (&suns)[2],double* first=nullptr,P* land=nullptr,int spread=1,int most_=3,RadialLedger* flow=nullptr){
    // Up to three walls one after the other: a room behind an opening gets its light from its own floor and walls.
    P on=o_,to=way,left{1,1,1};
    for(int turn=0;turn<most_;++turn){
        Found w;w.t=hullFirst(on,to,1e-3,turn?farNear(1):far);FormHit g;const bool wall=v.at.trace(on,to,1e-3,w),body=!v.forms->empty()&&meet(v,on,to,1e-3,wall?w.t:turn?farNear(1):far,px_,g);
        if(!wall&&!body){if(!turn)return true;P& to_=land&&to.y<0?*land:sky;if(v.far){const auto g=farLight(*v.far,on,to,(on-v.eye).size(),1);to_=to_+P{left.x*(g.open+g.sky[0]),left.y*(g.open+g.sky[1]),left.z*(g.open+g.sky[2])};if(flow)flow->constant(P{left.x*g.sun[0][0],left.y*g.sun[0][1],left.z*g.sun[0][2]},P{left.x*g.sun[1][0],left.y*g.sun[1][1],left.z*g.sun[1][2]});else for(int k=0;k<2;++k)suns[k]=suns[k]+P{left.x*g.sun[k][0],left.y*g.sun[k][1],left.z*g.sun[k][2]};return false;}to_=to_+left;return false;}
        if(!turn&&first)*first=body?g.t:w.t;
        P m=body?g.flat:w.n;if(m.dot(to)>0)m=m*-1.;Surface o;Drape veil_;bool thin_=false;const double run=body?g.t:w.t,wide=std::max(px_,.002)*(px_>.1||turn?1:run);
        if(body)o.colour=g.colour;else if(plain())o=grey(m);else if((thin_=drape(w,wide,veil_)))o=veil_.r.s;else{wall::Cause of;of.house=homeOf(w);v.at.aging(of,on+to*run,m);double wide_=wide;if(const Stored* s=stored()){of.stored(&s->onWall,v.at.above(on+to*run));if(px_>.1||turn)wide_=std::max(wide,wall::Means::to);}o=wall::surface(w.mat,w.local,w.ln.unit(),wide_,w.key,weather,of);}
        const P spot=on+to*run+m*.01,was=left;left={left.x*o.colour.x,left.y*o.colour.y,left.z*o.colour.z};
        if(flow)flow->incident(spot,m,left,was,thin_,thin_?veil_.thick:0.,thin_?veil_.r.through:P{});else
        for(int k=0;k<2;++k){if(v.gone(k))continue;const double z=m.dot(v.sun[k]);if(z>0&&!blocked(v,spot,v.sun[k],v.reach))suns[k]=suns[k]+left*z;
            if(thin_&&z<0&&!blocked(v,spot-m*(.02+veil_.thick),v.sun[k],v.reach)){const P c=veil_.r.through;suns[k]=suns[k]+P{was.x*c.x,was.y*c.y,was.z*c.z}*-z;}}
if(spread>1){      // a pane shows this wall sharply: its light from around is the mean over fixed directions, the same for every pixel (one direction per pixel drew a grid of 4 x 4)
            const P a_=(std::abs(m.y)<.9?P{0,1,0}:P{1,0,0}).cross(m).unit(),b_=m.cross(a_);const double part=1./spread;
            for(int s=0;s<spread;++s){const double r_=(s+.5)/spread,f_=2.399963*s,e_=std::sqrt(r_);P in{0,0,0},lit_[2]{{0,0,0},{0,0,0}};const P go=m*std::sqrt(1-r_)+a_*(e_*std::cos(f_))+b_*(e_*std::sin(f_));
                if(look(v,.5,0,spot,go,farNear(0),.2,s,in,lit_,nullptr,nullptr,1,most_-1)){in=P{1,1,1};if(v.far){const auto g=farLight(*v.far,spot,go,(spot-v.eye).size());in=P{g.open+g.sky[0],g.open+g.sky[1],g.open+g.sky[2]};for(int k=0;k<2;++k)lit_[k]=lit_[k]+P{g.sun[k][0],g.sun[k][1],g.sun[k][2]};}}
                sky=sky+P{left.x*in.x,left.y*in.y,left.z*in.z}*part;for(int k=0;k<2;++k)suns[k]=suns[k]+P{left.x*lit_[k].x,left.y*lit_[k].y,left.z*lit_[k].z}*part;}
            return false;}
        const P mu=(std::abs(m.y)<.9?P{0,1,0}:P{1,0,0}).cross(m).unit(),mv=m.cross(mu);      // fixed by pixel and ray, never by chance: a still picture stays still
        on=spot;to=civ::scatter::next(j1,j2,q,turn).from(m,mu,mv);
    }
    return false;
}
// Own light and lamp light that one mirrored ray meets: signs, lamps, lit windows, walls and people under lamps, and holograms on the way. before: metres from the eye to the mirror; spread: opening of the ray by the mirror's roughness.
static P atNight(const View& v,P o,P to,double far,double pixel,double before,double spread,bool bulbs){
    const Forest& f=v.at.kit.lib.f;Found w;w.t=far;FormHit g;const bool wall=f.trace(v.at.root,o,to,1e-3,w);const double near_=wall?w.t:far,wide=pixel*(1+before/std::max(.3,near_))+spread;
    const bool body=!v.forms->empty()&&meet(v,o,to,1e-3,near_,wide,g);const double run=body?g.t:near_;P sum{0,0,0};
    if(wall||body){
        const P on=o+to*run;P m=body?g.flat:w.n,colour;if(m.dot(to)>0)m=m*-1.;bool matt=true;
        if(body){colour=g.colour;sum=g.glow;if(!bulbs&&.2126*sum.x+.7152*sum.y+.0722*sum.z>25)sum=P{0,0,0};}      // over 2000 cd/m2: a bulb of a stall or sign, see glossOf
        else if(w.mat==Lamp){if(bulbs&&v.at.shopList.burnsAt(on,v.hour))sum=v.at.tint(on,w.what?std::max({w.what->h.x,w.what->h.y,w.what->h.z}):0)*(bodyUp(v,on)*Place::shining*M_PI/250);matt=false;}
        else if(w.mat==Pane||w.mat==Shopfront||w.mat==Workpane){Found look=w;const Inside room=rooms().look(look,std::max(.01,run*wide),v.hour,v.sun);if(room.glass){sum=room.glow*(.92*M_PI/250);matt=false;}else colour={.1,.1,.1};}
        else if(plain())colour={.4,.36,.3};
        else{wall::Cause of;of.house=homeOf(w);double px=std::max(.01,run*wide);if(const Stored* s=stored()){of.stored(&s->onWall,v.at.above(on));px=std::max(px,wall::Means::to);}colour=wall::surface(w.mat,w.local,w.ln.unit(),px,w.key,weather,of).colour;}
        if(matt){
            P all{0,0,0};int asked=0;for(int n:v.forms->nearest(on,true)){const LampSpot l=dusk::lit(v.forms->burns()[size_t(n)],duskOf(v));const P e=P{l.at[0],l.at[1],l.at[2]}-on;const double rr=e.dot(e),r=std::sqrt(rr),c=e.dot(m)/std::max(r,1e-6);if(c<=0||r>l.reach)continue;
                const auto soft_=[](double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);};const double beam=l.edge<=-1?1:soft_((-(e.x*l.aim[0]+e.y*l.aim[1]+e.z*l.aim[2])/r-l.edge)/std::max(1e-3f,l.full-l.edge)),give=c*beam*soft_((l.reach-r)/(l.reach/3))/(rr+l.size*l.size);if(give*std::max({l.power[0],l.power[1],l.power[2]})<.002)continue;
                if(asked<3){++asked;if(r>l.size+.12&&blocked(v,on+m*.01,e*(1/r),r-l.size-.08))continue;}all=all+P{l.power[0],l.power[1],l.power[2]}*give;}
            sum=sum+P{all.x*colour.x,all.y*colour.y,all.z*colour.z};}
    }
#ifdef CIV_GLOW
    if(v.shine)sum=sum+v.shine->along(o,to,run,pixel,before,spread);
#endif
    return sum;
}
// Gloss of the bulbs on a dull mirror: each one's light spread over the lobe of the roughness, its size included, so nothing sparkles from pixel to pixel.
static P glossOf(const View& v,P from,P d,P n,P flat,P f,double rough){
    P sum{0,0,0};const double a0=rough*rough,nv=std::max(.02,-n.dot(d));
    for(int k:v.forms->nearest(from,false)){
        const LampSpot l=dusk::lit(v.forms->burns()[size_t(k)],duskOf(v));const P e=P{l.at[0],l.at[1],l.at[2]}-from;const double rr=e.dot(e),r=std::sqrt(rr);const P to=e*(1/std::max(r,1e-6));const double nl=n.dot(to);if(nl<=.001||to.dot(flat)<=.001||r>l.reach)continue;
        const auto soft_=[](double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);};const double beam=l.edge<=-1?1:soft_((-(to.x*l.aim[0]+to.y*l.aim[1]+to.z*l.aim[2])-l.edge)/std::max(1e-3f,l.full-l.edge));if(beam<=0)continue;
        const P h=(to-d).unit();const double nh=std::clamp(n.dot(h),0.,1.),a=std::min(1.,a0+.5*l.size/std::max(r,.1)),q=nh*nh*(a*a-1)+1,D=a0*a0/(M_PI*q*q),V=.5/(nl*std::sqrt(nv*nv*(1-a0*a0)+a0*a0)+nv*std::sqrt(nl*nl*(1-a0*a0)+a0*a0)),c=std::pow(1-std::clamp(h.dot(to),0.,1.),5);
        const double give=M_PI*D*V*nl*beam*soft_((l.reach-r)/(l.reach/3))/(rr+l.size*l.size);const P one{give*l.power[0]*(f.x+(1-f.x)*c),give*l.power[1]*(f.y+(1-f.y)*c),give*l.power[2]*(f.z+(1-f.z)*c)};
        if(std::max({one.x,one.y,one.z})<4e-5)continue;if(r>l.size+.12&&blocked(v,from,to,r-l.size-.08))continue;sum=sum+one;}
    return sum;
}
// The mirror as a whole: up to eight rays inside the opening that its roughness gives, the same ones for every pixel, each as wide as its share: calm in motion, no grain.
static P mirroredNight(const View& v,P from,P d,P n,P flat,P colour,double metal,double rough,double pixel,double before){
    const double a=rough*rough;const int rays=rough<.09?1:rough<.22?4:8;const P s=(std::abs(n.y)<.9?P{0,1,0}:P{1,0,0}).cross(n).unit(),u=n.cross(s);P sum{0,0,0};double all=0;
    for(int k=0;k<rays;++k){
        const double q=(k+.5)/rays,t=rays==1?0:a*std::sqrt(q/(1-q*.93)),g=2.399963*k;P h=(n+s*(t*std::cos(g))+u*(t*std::sin(g))).unit();P to=(d-h*(2*h.dot(d))).unit();all+=1;if(to.dot(flat)<.004)to=(to+flat*(.004-to.dot(flat))).unit();
        const double c=std::pow(1-std::clamp(-h.dot(d),0.,1.),5);const P f{.04+(colour.x-.04)*metal,.04+(colour.y-.04)*metal,.04+(colour.z-.04)*metal},F{f.x+(1-f.x)*c,f.y+(1-f.y)*c,f.z+(1-f.z)*c},l=atNight(v,from,to,std::min(v.reach,400.),pixel,before,rays==1?a:1.1*a/std::sqrt(double(rays)),rays==1);
        sum=sum+P{l.x*F.x,l.y*F.y,l.z*F.z};}
    sum=sum*((1-.5*rough)/all);if(rays>1)sum=sum+glossOf(v,from,d,n,flat,P{.04+(colour.x-.04)*metal,.04+(colour.y-.04)*metal,.04+(colour.z-.04)*metal},rough);return sum;
}
static double wetness(){static const double q=std::clamp(number("PERI_CIV_WET",0)*.01,0.,1.);return q;}      // PERI_CIV_WET=0..100: rain on the paving, 0 as before
static void turns(const View& v,int place,double& j1,double& j2){
    civ::scatter::offsets(place,v.turn,place&64,j1,j2);
}
// Sky and the walls around: rays spread by the cosine. Where one meets a wall, that wall's own sunlight comes back once.
static bool splitShade(){static const bool on=number("PERI_CIV_SHADE",0)>0;return on;}
static Gathered gather(const View& v,P p,P flat,int place,RadialLedger* flow=nullptr){
    Gathered g;g.p=p;g.flat=flat;g.any=true;double j1,j2;turns(v,place,j1,j2);const P from=p+flat*(.004+1e-9*(p-v.eye).size()),side=(std::abs(flat.y)<.9?P{0,1,0}:P{1,0,0}).cross(flat).unit(),over=flat.cross(side);
    for(int n=v.open;;n=v.more){
        double free=0,upFree=0,downFree=0;int upAll=0,downAll=0;P sky{0,0,0},land{0,0,0},toward{0,0,0},back[2]{{0,0,0},{0,0,0}};
        for(int q=0;q<n;++q){
            const P way=civ::scatter::start(j1,j2,q,n).from(flat,side,over);
            ++(way.y<0?downAll:upAll);
            if(!look(v,j1,j2,from,way,farNear(0),.4,q,sky,back,nullptr,splitShade()?&land:nullptr,1,3,flow))continue;
            double f_=1;if(v.far){const auto g=farLight(*v.far,from,way,(from-v.eye).size());f_=g.open;P& to_=splitShade()&&way.y<0?land:sky;to_=to_+P{g.sky[0],g.sky[1],g.sky[2]};if(flow)flow->constant(P{g.sun[0][0],g.sun[0][1],g.sun[0][2]},P{g.sun[1][0],g.sun[1][1],g.sun[1][2]});else for(int k=0;k<2;++k)back[k]=back[k]+P{g.sun[k][0],g.sun[k][1],g.sun[k][2]};}
            (way.y<0?downFree:upFree)+=f_;
#ifdef CIV_HITS_TOWARD
            if(way.y<0){if(!splitShade())sky=sky+P{.15,.2,.13}*f_;continue;}                  // what leaves the city downwards meets land, as in sky-2: a guess for its light
#endif
            free+=f_;toward=toward+way*f_;
        }
        g.up[0]=double(upFree)/n;g.up[1]=double(upAll)/n;g.down[0]=double(downFree)/n;g.down[1]=double(downAll)/n;
        g.seen=double(free)/n;g.toward=toward*(1./n);g.around=sky*(1./n);g.aroundLand=land*(1./n);for(int k=0;k<2;++k)g.back[k]=back[k]*(1./n);
        if(n!=v.open||v.more<=v.open||free==n||(splitShade()&&upFree+downFree==n))return g;              // more rays only where something stands in the way
    }
}
// PERI_CIV_STORE=1: the same light from sky-1, for everything that stands still. Made by the first strip; the others wait: for stills, never for flight.
static void bake(const View& v){
    using namespace peri::civ;const auto start=std::chrono::steady_clock::now();View still=v;{auto none=std::make_shared<Crowd>();none->close();still.forms=std::move(none);}
    auto store=std::make_unique<SkyStore>();store->pixel=float(1/v.scale);SkyBake b;b.scene=&still;b.rays=number("PERI_CIV_CELL",64);b.threads=6;
    b.face=[](const void* s,const double* o,const double* d,double far,double& t,double* n){const View& w=*static_cast<const View*>(s);Found h;h.t=far;if(!w.at.trace({o[0],o[1],o[2]},{d[0],d[1],d[2]},1e-6,h))return false;t=h.t;n[0]=h.n.x;n[1]=h.n.y;n[2]=h.n.z;return true;};
    b.look=[](const void* s,int q,double j1,double j2,const double* o,const double* d,double& first,double* sky,double (*sun)[3]){
        P a{0,0,0},c[2]{{0,0,0},{0,0,0}};const bool out=look(*static_cast<const View*>(s),j1,j2,{o[0],o[1],o[2]},{d[0],d[1],d[2]},40,.4,q,a,c,&first);sky[0]=a.x;sky[1]=a.y;sky[2]=a.z;for(int k=0;k<2;++k){sun[k][0]=c[k].x;sun[k][1]=c[k].y;sun[k][2]=c[k].z;}return out;};
    for(int j=0;j<v.h;++j)for(int i=0;i<v.w;++i){
        const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=longest();if(!eyed(v,v.at.kit.lib.f,way.dot(v.ahead)/v.scale,way,.02,h))continue;
        const P p=v.eye+way*h.t,n=h.n.dot(way)>0?h.n*-1.:h.n;const float a[3]={float(p.x),float(p.y),float(p.z)},c[3]={float(n.x),float(n.y),float(n.z)};b.want(*store,a,c,float(h.t));
    }
    const double asked=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();b.bake(*store);
    std::fprintf(stderr,"PERI_CIV: stored sky: %zu blocks, %zu cells, %zu of them measured with %d rays, %.2f %% started inside a body, %.1f MB; %.1f s to ask, %.1f s to bake\n",b.result.blocks,b.result.cells,b.result.nodes,b.rays,b.result.inside,store->bytes()/1e6,asked,std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()-asked);
    v.kept->store=std::move(store);
}
// The pixel's own light, evened out over the 5 x 5 pixels around it, outer ones half: every one of the 16 sets then counts the same.
// PERI_CIV_EVENWIDTH=1: a neighbour's forms are met with the same width of ray as the eye's (scene.cpp: 2*pixel*dot(d,forward)), not with that of the picture's middle.
static bool evenWidth(){static const bool on=number("PERI_CIV_EVENWIDTH",0)>0;return on;}
// One pixel's own light, seen through its middle, so that it does not matter who asks first; the maker never waits for anybody.
static const Wide::Small& smallAt(const View& v,int i,int j){
    Wide& wide=v.kept->wide();auto& page=wide.page(wide.smalls,i,j);auto& entry=page.value[Wide::at(i,j)];auto& state=page.state[Wide::at(i,j)];
    unsigned char none=state.load(std::memory_order_acquire);if(none==2)return entry;
    if(none==0&&state.compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_acquire)){
        Gathered g;
        const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=hullFirst(v.eye,way,.02,longest());FormHit form;bool found=eyed(v,v.at.kit.lib.f,way.dot(v.ahead)/v.scale,way,.02,h);P n=h.n;double t=h.t;
            if(!v.forms->empty()&&(Kept::once()?meetEyed(v,i,j,way,found?h.t:longest(),way.dot(v.ahead)/v.scale,form):meet(v,v.eye,way,.02,found?h.t:longest(),(evenWidth()?way.dot(v.ahead):1.)/v.scale,form))){found=true;n=form.flat;t=form.t;if(form.whole){aboard.boat=static_cast<const Sailing*>(form.whole);aboard.at=form.wholeAt;}}
            if(found){if(n.dot(way)>0)n=n*-1.;g=gather(v,v.eye+way*t,n,64|(i&7)|(j&7)<<3);}
        if(g.any){const P o=g.p-v.eye;entry.p[0]=float(o.x);entry.p[1]=float(o.y);entry.p[2]=float(o.z);entry.flat[0]=float(g.flat.x);entry.flat[1]=float(g.flat.y);entry.flat[2]=float(g.flat.z);Wide::keep(g,entry.v);entry.any=true;}
        state.store(2,std::memory_order_release);
    }else while(state.load(std::memory_order_acquire)!=2)std::this_thread::yield();
    return entry;
}
static bool sameFace(const Wide::Small& g,P p,P flat,double foot){if(!g.any||P{g.flat[0],g.flat[1],g.flat[2]}.dot(flat)<.92)return false;const P off=P{g.p[0],g.p[1],g.p[2]}-p;return std::abs(off.dot(flat))<=.2*off.size()+.05*foot+1e-3;}
// The tent over 15 x 15 pixels, first along the row, then down the column.
static Gathered evenedWide(const View& v,int x,int y,P p,P flat){
    constexpr int wide=8;Wide& k=v.kept->wide();
    const auto row=[&](int i,int j)->const Wide::Row*{
        const Wide::Small& own=smallAt(v,i,j);if(!own.any)return nullptr;const P ownP{own.p[0],own.p[1],own.p[2]},ownFlat{own.flat[0],own.flat[1],own.flat[2]};auto& page=k.page(k.rows,i,j);auto& entry=page.value[Wide::at(i,j)];auto& state=page.state[Wide::at(i,j)];
        unsigned char none=state.load(std::memory_order_acquire);if(none==2)return &entry;
        if(none==0&&state.compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_acquire)){
            double q[Wide::N]{},all=0;const double foot=ownP.size()/v.scale;
            for(int a=1-wide;a<wide;++a){if(i+a<0||i+a>=k.w)continue;const Wide::Small& g=smallAt(v,i+a,j);if(!sameFace(g,ownP,ownFlat,foot))continue;const double w=double(wide-std::abs(a))/wide;all+=w;for(int c=0;c<Wide::N;++c)q[c]+=g.v[c]*w;}
            for(int c=0;c<Wide::N;++c)entry.v[c]=float(q[c]);entry.all=float(all);state.store(2,std::memory_order_release);
        }else while(state.load(std::memory_order_acquire)!=2)std::this_thread::yield();      // its maker waits only for makers of single pixels, and those wait for nobody
        return &entry;
    };
    double q[Wide::N]{},all=0;const double foot=(p-v.eye).size()/v.scale;
    for(int b=1-wide;b<wide;++b){if(y+b<0||y+b>=k.h||!sameFace(smallAt(v,x,y+b),p-v.eye,flat,foot))continue;const Wide::Row* r=row(x,y+b);if(!r)continue;const double w=double(wide-std::abs(b))/wide;all+=r->all*w;for(int c=0;c<Wide::N;++c)q[c]+=r->v[c]*w;}
    if(!(all>0))return gather(v,p,flat,64|(x&7)|(y&7)<<3);Gathered g;g.p=p;g.flat=flat;g.any=true;Wide::read(q,1/all,g);return g;
}
// PERI_CIV_EVENFILL=1: too few neighbours on the same surface (a joint, a thin edge): look further along it, then sample on the surface itself.
static int evenFill(){static const int n=[]{const char* q=std::getenv("PERI_CIV_EVENFILL");return q?std::atoi(q):0;}();return n;}
struct FillCount {std::atomic<long> all{0},few{0},own{0};static FillCount& it(){static FillCount c;return c;}~FillCount(){if(evenFill()>1)std::fprintf(stderr,"EVENFILL: %ld points, %ld of them with too few neighbours, %ld with rays of their own\n",all.load(),few.load(),own.load());}};
static RadialLedger* pulseQueue(){
    static thread_local std::unique_ptr<RadialLedger> local(new(std::nothrow) RadialLedger);
    return local.get();
}
struct Lanes88 {
    using State=std::atomic<unsigned char>;
    struct Need {Gathered* entry;State* state;P p,flat;int x,y;double t;bool reused;};
    // pulseQueue is exclusive from begin through finish. Only the
    // occupied prefix of these arrays is read, and is rewritten on each use.
    inline static thread_local Need need[64];
    int count=0;
    const View& v;
    RadialLedger* pending;
    bool started;
    explicit Lanes88(const View& view,bool use=true):v(view),pending(use&&v.kept&&skySets()==16?pulseQueue():nullptr),started(pending&&!pending->busy&&!aboard.boat&&v.open>0&&v.open<=6&&v.more<=v.open&&!(v.gone(0)&&v.gone(1))&&
       slim::eye<=0&&slitshut::wide<=0&&::radialQueue88::enabled()&&!::radialQueue88::mobileRoot()&&!v.at.kit.lib.f.part[v.at.root].wide.empty()){
        if(started)pending->begin(v);
    }
    // Only the basis changes from one surface to the next. These factors
    // are functions solely of the sample phase, index and bounce.
    struct Basis {
        using Angle=civ::scatter::Angle;
        struct Step {Angle start[7],next[2];};
        Step phase[17][6];
        Basis(){
            for(int i=0;i<17;i++){
                double j1=i==16?.5:(i+.5)/16,j2=i==16?0:(i*7%16)/16.;
                for(int q=0;q<6;q++){
                    Step& s=phase[i][q];
                    for(int n=q+1;n<=6;n++)s.start[n]=civ::scatter::sky(j1,j2,q,n);
                    for(int turn=0;turn<2;turn++)s.next[turn]=civ::scatter::bounce(j1,j2,q,turn);
                }
            }
        }
        const Step* at(const View& v,int place)const{
            return phase[v.turn?civ::scatter::order[place]:16];
        }
    };
    // One angular direction at a time. A center's floating-point sums advance
    // in the original sample, bounce and light order, even after compaction.
    void advance(){
        static const Basis basis;
        auto& batch=*pending;
        struct State {
            P side,over,from;
            const Basis::Step* phase;
        };
        static thread_local State state[64];
        using Ray=::radialQueue88::walk88::Ray;
        static thread_local Ray row[64];
        for(int i=0;i<count;++i){
            auto& e=need[i];auto& r=state[i];
            // A successful claim owns a freshly constructed page entry.
            // Private 16-sample arrays are reused and must be cleared here.
            auto& g=*e.entry;
            if(e.reused)g=Gathered{};
            g.flat=e.flat;g.p=e.p;g.any=true;
            r.phase=basis.at(v,(e.x&3)|((e.y&3)<<2));
            r.side=(std::abs(e.flat.y)<.9?P{0,1,0}:P{1,0,0}).cross(e.flat).unit();
            r.over=e.flat.cross(r.side);
            r.from=e.p+e.flat*(.004+1e-9*(e.p-v.eye).size());
            batch.take(g,*e.state,e.x,e.t);
        }
        const int n=v.open;
        for(int q=0;q<n;++q){
            for(int i=0;i<count;++i){
                auto& r=state[i];auto& e=need[i];
                const auto& a=r.phase[q].start[n];
                auto& ray=row[i];ray.on=r.from;ray.to=a.from(e.flat,r.side,r.over);
                ray.source=i;ray.left={1.,1.,1.};
                (ray.to.y<0?e.entry->down:e.entry->up)[1]+=1.;
            }
            int active=count;
            for(int turn=0;turn<3&&active;++turn){
                const double far=turn?farNear(1):farNear(0);
                ::radialQueue88::walk88::trace(v.at.kit.lib.f,v.at.root,row,active,far);
                int kept=0;
                for(int slot=0;slot<active;++slot){
                    const auto& ray=row[slot];
                    const int i=ray.source;
                    const auto& r=state[i];const auto& e=need[i];
                    auto& g=*e.entry;
                    batch.select(i,e.x,e.t);
                    P on=ray.on,to=ray.to,left=ray.left;
                    auto& w=row[slot].hit;bool wall=ray.wall;
                    if(!v.at.hollows.empty()){
                        Found h;h.t=w.t;
                        if(v.at.hollows.rock(on,to,.001,h)){wall=true;w.record(h);}
                    }
                    FormHit form;
                    const bool body=!v.forms->empty()&&meet(v,on,to,.001,wall?w.t:far,.4,form);
                    if(!wall&&!body){
                        P& into=splitShade()&&to.y<0?g.aroundLand:g.around;
                        if(!turn){
                            double f=1;
                            if(v.far){
                                const auto x=farLight(*v.far,on,to,(on-v.eye).size());
                                f=x.open;
                                into=into+P{x.sky[0],x.sky[1],x.sky[2]};
                                batch.constant(P{x.sun[0][0],x.sun[0][1],x.sun[0][2]},P{x.sun[1][0],x.sun[1][1],x.sun[1][2]});
                            }
                            (to.y<0?g.down:g.up)[0]+=f;
#ifdef CIV_HITS_TOWARD
                            if(to.y<0){if(!splitShade())g.around=g.around+P{.15,.2,.13}*f;continue;}
#endif
                            g.seen+=f;g.toward=g.toward+to*f;
                        }else if(v.far){
                            const auto x=farLight(*v.far,on,to,(on-v.eye).size(),1);
                            into=into+P{left.x*(x.open+x.sky[0]),left.y*(x.open+x.sky[1]),left.z*(x.open+x.sky[2])};
                            batch.constant(P{left.x*x.sun[0][0],left.y*x.sun[0][1],left.z*x.sun[0][2]},
                                           P{left.x*x.sun[1][0],left.y*x.sun[1][1],left.z*x.sun[1][2]});
                        }else into=into+left;
                        continue;
                    }
                    P m=body?form.flat:w.n;if(m.dot(to)>0)m=m*-1.;
                    Surface o;Drape veil;bool thin=false;
                    const double run=body?form.t:w.t,wide=.4;
                    if(body)o.colour=form.colour;
                    else if(plain())o=grey(m);
                    else if((thin=drape(w,wide,veil)))o=veil.r.s;
                    else{
                        wall::Cause of;of.house=homeOf(w);v.at.aging(of,on+to*run,m);
                        double size=wide;
                        if(const Stored* table=stored()){
                            of.stored(&table->onWall,v.at.above(on+to*run));
                            size=std::max(wide,wall::Means::to);
                        }
                        // This bounce consumes only reflectance. The
                        // geometric normal supplies every outgoing ray.
                        o=wall::surface<true>(w.mat,w.local,w.ln.unit(),size,w.key,weather,of);
                    }
                    const P spot=on+to*run+m*.01,was=left;
                    left={left.x*o.colour.x,left.y*o.colour.y,left.z*o.colour.z};
                    batch.incident(spot,m,left,was,thin,thin?veil.thick:0.,thin?veil.r.through:P{});
                    if(turn==2)continue;
                    const P mu=(std::abs(m.y)<.9?P{0,1,0}:P{1,0,0}).cross(m).unit(),mv=m.cross(mu);
                    const auto& a=r.phase[q].next[turn];
                    auto& out=row[kept++];
                    out.source=i;out.on=spot;out.left=left;
                    out.to=a.from(m,mu,mv);
                }
                active=kept;
            }
        }
        const double inv=1./n;
        for(int i=0;i<count;++i){
            auto& g=*need[i].entry;
            g.up[0]/=n;g.up[1]/=n;g.down[0]/=n;g.down[1]/=n;
            g.seen/=n;g.toward=g.toward*inv;
            g.around=g.around*inv;
            g.aroundLand=g.aroundLand*inv;
        }
    }
    void flush(){
        if(!count)return;
        advance();
        pending->publish();count=0;
    }
    bool grouped()const{
        return !aboard.boat&&v.at.hullAs.empty()&&slim::on()&&!slim::take&&
               slim::eye<=0&&slitshut::wide<=0&&!v.probe;
    }
    void request(Kept& k,int x,int y){
        auto& page=k.page(x,y);
        const int group=(y%Kept::ch)/4*8+(x%Kept::cw)/4;
        const unsigned bit=1u<<group;
        if(page.requested.load(std::memory_order_relaxed)&bit)return;
        if(!(page.requested.fetch_or(bit,std::memory_order_relaxed)&bit))square(k,x,y);
    }
    int lastX=-100,lastY=-100;
    void offer(P d){
        if(!started||aboard.boat)return;
        const double z=d.dot(v.ahead);
        if(z<=0)return;
        Kept& k=*v.kept;
        const int x=int(std::floor(d.dot(v.right)/z*v.scale+v.w*.5)),y=int(std::floor(d.dot(v.over)/z*v.scale+v.h*.5));
        if(x<0||y<0||x>=k.w||y>=k.h)return;
        // A claimed center never becomes vacant again. When two squares
        // overlap in this row, only their difference can produce new work.
        int first=std::max(0,x-2),end=std::min(k.w,x+3);
        if(lastY==y){
            if(x>=lastX)first=std::max(first,lastX+3);
            else end=std::min(end,lastX-2);
        }
        if(first<end&&grouped()){
            for(int j=std::max(0,y-2)&-4;j<std::min(k.h,y+3)&&!aboard.boat;j+=4)
                for(int i=first&-4;i<end&&!aboard.boat;i+=4)request(k,i,j);
        }else for(int j=std::max(0,y-2);j<std::min(k.h,y+3)&&!aboard.boat;++j)
            for(int i=first;i<end&&!aboard.boat;++i)claim(k,i,j);
        if(!aboard.boat){lastX=x;lastY=y;}
    }
    // Each lane uses its exact reconstructed center ray. Only tree
    // projections are shared. An overlap, unusual footprint or tie can
    // send an individual lane through the original scalar eye query.
    __attribute__((noinline)) void square(Kept& k,int x,int y){
        constexpr int width=4,height=16/width;
        auto& page=k.page(x,y);
        const int base=(y%Kept::ch)*Kept::cw+x%Kept::cw;
        P way[16];Found first[16];double px[16]{};
        unsigned taken=0,eligible=0;
        const Forest& f=v.at.kit.lib.f;
        const double far=longest();
        for(int n=0;n<16;n++){
            int i=x+n%width,j=y+n/width;
            if(i>=k.w||j>=k.h)continue;
            int at=base+(n/width)*Kept::cw+n%width;
            auto& state=page.state[at];
            unsigned char empty=state.load(std::memory_order_acquire);
            if(empty||!state.compare_exchange_strong(empty,1,std::memory_order_acq_rel,std::memory_order_relaxed))continue;
            way[n]=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();
            px[n]=way[n].dot(v.ahead)/v.scale;
            first[n].t=far;
            taken|=1u<<n;
            if(px[n]>0&&px[n]<1&&!f.distantEye(v.at.root,v.eye,px[n]))eligible|=1u<<n;
        }
        if(!taken)return;
        if(__builtin_popcount(eligible)>=4){
            ::eyeSpan90::Scan<true> pass{f,px,first,nullptr};
            for(int n=0;n<16;n++)pass.maxZ[n]=float(far)*1.0000002f;
            pass.visit(v.at.root,nullptr,nullptr,v.eye,way,1,0,eligible);
            eligible&=~pass.retry;
        }else eligible=0;
        for(unsigned bits=taken;bits;bits&=bits-1){
            int n=__builtin_ctz(bits),i=x+n%width,j=y+n/width;
            int at=base+(n/width)*Kept::cw+n%width;
            auto& state=page.state[at];auto& entry=page.value[at];
            Found& h=first[n];bool found=h.hit;
            if(!(eligible&(1u<<n))){
                h=Found{};h.t=far;found=eyed(v,f,px[n],way[n],.02,h);
            }

            P flat=h.n;double t=h.t;FormHit form;
            if(!v.forms->empty()&&(Kept::once()?meetEyed(v,i,j,way[n],found?t:far,px[n],form):
                meet(v,v.eye,way[n],.02,found?t:far,evenWidth()?px[n]:1./v.scale,form))){
                found=true;flat=form.flat;t=form.t;
                if(form.whole){flush();aboard.boat=static_cast<const Sailing*>(form.whole);aboard.at=form.wholeAt;}
            }
            if(!found){ state.store(2,std::memory_order_release);continue;}
            if(flat.dot(way[n])>0)flat=flat*-1.;
            const P p=v.eye+way[n]*t;

            if(aboard.boat){
                entry=gather(v,p,flat,(i&3)|(j&3)<<2);
                state.store(2,std::memory_order_release);continue;
            }
            if(count==64)flush();
            need[count++]={&entry,&state,p,flat,i,j,t};
        }
    }
    void claim(Kept& k,int i,int j){
        if(!aboard.boat&&slim::on()&&!slim::take&&slim::eye<=0&&slitshut::wide<=0&&!v.probe){
            auto& tile=k.page(i,j);
            if(tile.state[(j%Kept::ch)*Kept::cw+i%Kept::cw].load(std::memory_order_acquire))return;
            constexpr int w=4,h=4;
            int x=i&-w,y=j&-h;
            for(int row=y;row<std::min(y+h,k.h)&&!aboard.boat;row+=16/w)square(k,x,row);
            return;
        }
                auto& page=k.page(i,j);const int at=(j%Kept::ch)*Kept::cw+i%Kept::cw;
                auto& entry=page.value[at];auto& state=page.state[at];
                unsigned char empty=state.load(std::memory_order_acquire);
                if(empty||!state.compare_exchange_strong(empty,1,std::memory_order_acq_rel,std::memory_order_relaxed))return;
            const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=hullFirst(v.eye,way,.02,longest());FormHit form;bool found=eyed(v,v.at.kit.lib.f,way.dot(v.ahead)/v.scale,way,.02,h);P n=h.n;double t=h.t;
            if(!v.forms->empty()&&(Kept::once()?meetEyed(v,i,j,way,found?h.t:longest(),way.dot(v.ahead)/v.scale,form):meet(v,v.eye,way,.02,found?h.t:longest(),(evenWidth()?way.dot(v.ahead):1.)/v.scale,form))){found=true;n=form.flat;t=form.t;if(form.whole){flush();aboard.boat=static_cast<const Sailing*>(form.whole);aboard.at=form.wholeAt;}}
                if(!found){state.store(2,std::memory_order_release);return;}
                if(n.dot(way)>0)n=n*-1.;

                if(aboard.boat){
                    entry=gather(v,v.eye+way*t,n,(i&3)|(j&3)<<2);
                    state.store(2,std::memory_order_release);return;
                }
                if(count==64)flush();
                need[count++]={&entry,&state,v.eye+way*t,n,i,j,t};
    }
    void finish(){if(started){flush();pending->finish();}}
};

// Combine the 20 sky channels in parallel. Across terms, including
// the four half-weight fringes, additions continue in row-major order.
struct Fold88 {
    static_assert(sizeof(P)==24&&offsetof(Gathered,toward)==offsetof(Gathered,up)+17*8);
    __m512d a,b;
    __m256d c;
    explicit Fold88(const Gathered& s){set(s);}
    inline void set(const Gathered& s){
        auto src=reinterpret_cast<const unsigned char*>(&s)+offsetof(Gathered,up);
        std::memcpy(&a,src,64);std::memcpy(&b,src+64,64);std::memcpy(&c,src+128,32);
    }
    inline void save(Gathered& s){
        auto dst=reinterpret_cast<unsigned char*>(&s)+offsetof(Gathered,up);
        std::memcpy(dst,&a,64);std::memcpy(dst+64,&b,64);std::memcpy(dst+128,&c,32);
    }
    inline void add(const Gathered& term,double w){
        const auto scale=_mm512_set1_pd(w);
        const Fold88 g(term);
        a+=g.a*scale;b+=g.b*scale;c+=g.c*_mm256_set1_pd(w);
    }
    __attribute__((noinline)) static void reduce(Gathered& s,const Gathered* const* src,int n,double w){
        Fold88 acc(s);
        if(w==1.){
            for(int i=0;i<n;++i){
                Fold88 v(*src[i]);acc.a+=v.a;acc.b+=v.b;acc.c+=v.c;
            }
        }else for(int i=0;i<n;++i)acc.add(*src[i],w);
        acc.save(s);
    }
};
struct Request88 {P direction,at,normal;bool mirror;};

// Adjacent primary hits normally overlap in most of their 25 or 169
// neighbours. Read each candidate face once, share the acceptance inputs,
// and request the union of missing centres before reducing any ring.
#pragma clang attribute push(__attribute__((target("avx512f,avx512dq,avx512vl"))), apply_to=function)
struct Neighbourhood {
    static constexpr int side=32;
    struct alignas(64) Row {
        double x[side],y[side],z[side],a[side],b[side],c[side];
        const Gathered* source[side];
        unsigned requested,loaded,any;
        bool read(Kept& k,int left,int top){
            unsigned bits=requested&~loaded;
            while(bits){
                int first=__builtin_ctz(bits);
                int col=left+first;
                auto& page=k.page(col,top);
                const int start=(top%Kept::ch)*Kept::cw+col%Kept::cw;
                const int end=first+(Kept::cw-col%Kept::cw);
                unsigned span=bits&(end>=32?~0u:(1u<<end)-1);
                bits^=span;
                for(;span;span&=span-1){
                    int j=__builtin_ctz(span),i=start+j-first;
                    if(page.state[i].load(std::memory_order_acquire)!=2)return false;
                    auto& q=page.value[i];
                    if(!q.any)continue;
                    source[j]=&q;any|=1u<<j;
                    x[j]=q.p.x;y[j]=q.p.y;z[j]=q.p.z;
                    a[j]=q.flat.x;b[j]=q.flat.y;c[j]=q.flat.z;
                }
            }
            loaded=requested;return true;
        }
        inline unsigned accepted(int first,unsigned wanted,P p,P n,double foot)const{
            auto one=[](double t){return _mm512_set1_pd(t);};
            unsigned mask=wanted&(any>>first),result=0;
            const auto u=one(n.x),v=one(n.y),w=one(n.z);
            for(int j=0;mask;j+=8,mask>>=8){
                __mmask8 live=mask&255;
                if(!live)continue;
                auto get=[&](const double* q){return _mm512_maskz_loadu_pd(live,q+first+j);};
                auto dot=(get(a)*u+get(b)*v)+get(c)*w;
                live&=_mm512_cmp_pd_mask(dot,one(.92),_CMP_NLT_UQ);
                if(!live)continue;
                auto dx=get(x)-one(p.x),dy=get(y)-one(p.y),dz=get(z)-one(p.z);
                auto gap=_mm512_abs_pd((dx*u+dy*v)+dz*w);
                auto margin=one(.05*foot);
                if(!_mm512_mask_cmp_pd_mask(live,gap,margin+one(.001),_CMP_GT_OQ)){
                    result|=unsigned(live)<<j;continue;
                }
                auto distance=_mm512_sqrt_pd((dx*dx+dy*dy)+dz*dz);
                auto limit=(one(.2)*distance+margin)+one(.001);
                result|=unsigned(live&_mm512_cmp_pd_mask(gap,limit,_CMP_NGT_UQ))<<j;
            }
            return result;
        }
    };
    struct Work { int x,y;double foot,all,own; };
    Row rows[side];
    Work item[most];
    void near(int i,const Request88& q,Gathered& sum){
        auto& m=item[i];
        sum.p=q.at;sum.flat=q.normal;sum.any=true;
        Fold88 acc(sum);
        m.all=0;
        for(int j=-2;j<=2;j++){
            auto& row=rows[m.y+j];
            unsigned mask=row.accepted(m.x-2,31u,q.at,q.normal,m.foot);
            while(mask){
                int k=__builtin_ctz(mask);mask&=mask-1;
                double weight=(k==0||k==4?.5:1.)*(std::abs(j)==2?.5:1.);
                m.all+=weight;
                acc.add(*row.source[m.x-2+k],weight);
            }
        }
        acc.save(sum);
    }
    void ring(int i,const Request88& q,Gathered& sum){
        auto& m=item[i];
        const double weight=std::min(1.,(.75-m.all/16.)/.375);
        const Gathered* same[144];int n=0;
        for(int j=-6;j<=6;j++){
            auto& row=rows[m.y+j];
            unsigned mask=row.accepted(m.x-6,std::abs(j)>2?8191u:0x1e0fu,q.at,q.normal,m.foot);
            while(mask){
                int k=__builtin_ctz(mask);mask&=mask-1;
                m.all+=weight;
                same[n++]=row.source[m.x-6+k];
            }
        }
        if(n)Fold88::reduce(sum,same,n,weight);
    }
    static void normalize(Gathered& g,double all){
        const double u=1/all;
        g.seen*=u;g.around=g.around*u;g.aroundLand=g.aroundLand*u;g.toward=g.toward*u;
        for(auto& q:g.back)q=q*u;
    }
    bool privateSamples(const View& v,unsigned mask,const Request88* requests,Gathered* sums){
        constexpr int samples=civ::scatter::isolatedCount,group=4;
        static_assert(samples*group<=64);
        static thread_local Gathered values[samples*group];
        static thread_local Lanes88::State states[samples*group];
        Lanes88 pack(v);
        if(!pack.started)return false;
        while(mask){
            int indices[group],count=0;
            do{
                int i=__builtin_ctz(mask);mask&=mask-1;indices[count++]=i;
                const auto& q=requests[i];
                const double depth=(q.at-v.eye).size();
                for(int j:civ::scatter::isolated){
                    int k=pack.count++;
                    pack.need[k]={values+k,states+k,q.at,q.normal,j&3,j>>2,depth,true};
                }
            }while(mask&&count<group);
            pack.flush();
            for(int n=0;n<count;n++){
                int i=indices[n];auto& sum=sums[i];
                double all=item[i].all;
                double keep=std::clamp((all/16.-.125)/.125,0.,1.);
                double old=all>0?keep/all:0,weight=(1-keep)/samples;
                Gathered mix;mix.p=sum.p;mix.flat=sum.flat;mix.any=true;
                Fold88 acc(mix);
                if(old>0)acc.add(sum,old);
                for(int j=0;j<samples;j++)acc.add(values[samples*n+j],weight);
                acc.save(mix);sum=mix;
            }
        }
        pack.finish();return true;
    }
    __attribute__((noinline)) bool solve(const View& v,unsigned work,const Request88* requests,Gathered* sums){
        if(__builtin_popcount(work)<4||!v.turn||evenFill()<=0||aboard.boat||!v.at.hullAs.empty())return false;
        Kept& k=*v.kept;
        int left=k.w,top=k.h,right=0,bottom=0;
        for(unsigned bits=work;bits;bits&=bits-1){
            auto i=__builtin_ctz(bits);
            const auto& q=requests[i];auto& m=item[i];
            const double z=q.direction.dot(v.ahead);
            if(!(z>0))return false;
            m.x=int(std::floor(q.direction.dot(v.right)/z*v.scale+v.w*.5));
            m.y=int(std::floor(q.direction.dot(v.over)/z*v.scale+v.h*.5));
            m.foot=(q.at-v.eye).size()/v.scale;
            left=std::min(left,m.x-6);top=std::min(top,m.y-6);
            right=std::max(right,m.x+7);bottom=std::max(bottom,m.y+7);
        }
        if(left<0||top<0||right>k.w||bottom>k.h||right-left>side||bottom-top>side)return false;
        const int h=bottom-top;
        for(int j=0;j<h;j++){rows[j].any=rows[j].loaded=rows[j].requested=0;}
        for(unsigned bits=work;bits;bits&=bits-1){
            auto& m=item[__builtin_ctz(bits)];
            m.x-=left;m.y-=top;
            for(int j=m.y-2;j<=m.y+2;j++)rows[j].requested|=31u<<(m.x-2);
        }
        for(int j=0;j<h;j++)if(!rows[j].read(k,left,top+j))return false;
        unsigned edges=0;
        for(unsigned bits=work;bits;bits&=bits-1){
            int i=__builtin_ctz(bits);auto& m=item[i];
            near(i,requests[i],sums[i]);
            if(m.all>=12){normalize(sums[i],m.all);continue;}
            edges|=1u<<i;
            for(int j=m.y-6;j<=m.y+6;j++)rows[j].requested|=8191u<<(m.x-6);
        }
        if(!edges){
            if(evenFill()>1)FillCount::it().all.fetch_add(__builtin_popcount(work),std::memory_order_relaxed);
            return true;
        }
        Lanes88 missing(v);
        if(!missing.started)return false;
        if(missing.grouped()){
            // A claim covers a full 4x4 square. Form the union while
            // respecting absolute grid boundaries and window edges.
            for(int j=0;j<h;){
                int y=(top+j)&-4;
                unsigned mask=0;
                do{
                    mask|=rows[j].requested&~rows[j].loaded;
                    ++j;
                }while(j<h&&top+j<y+4);
                while(mask){
                    int x=(left+__builtin_ctz(mask))&-4;
                    missing.request(k,x,y);
                    int next=x+4-left;
                    mask=next>=32?0:mask&(~0u<<next);
                }
            }
        }else for(int j=0;j<h;j++)
            for(unsigned bits=rows[j].requested&~rows[j].loaded;bits;bits&=bits-1)
                missing.claim(k,left+__builtin_ctz(bits),top+j);
        missing.finish();
        for(int j=0;j<h;j++)if(!rows[j].read(k,left,top+j))return false;
        unsigned own=0;
        for(unsigned bits=edges;bits;bits&=bits-1){
            int i=__builtin_ctz(bits);auto& m=item[i];
            ring(i,requests[i],sums[i]);
            if(m.all<4)own|=1u<<i;
            else normalize(sums[i],m.all);
        }
        if(own&&!privateSamples(v,own,requests,sums))return false;
        if(evenFill()>1){
            auto& report=FillCount::it();
            report.all.fetch_add(__builtin_popcount(work),std::memory_order_relaxed);
            report.few.fetch_add(__builtin_popcount(edges),std::memory_order_relaxed);
            if(own)report.own.fetch_add(__builtin_popcount(own),std::memory_order_relaxed);
        }
        return true;
    }
};
#pragma clang attribute pop
static Gathered evened(const View& v,P d,P p,P flat,bool offered=false){
    const double z=d.dot(v.ahead);const int place=v.cellOf(d);if(!v.kept||z<=0)return gather(v,p,flat,place);
    Kept& k=*v.kept;const int x=int(std::floor(d.dot(v.right)/z*v.scale+v.w*.5)),y=int(std::floor(d.dot(v.over)/z*v.scale+v.h*.5));if(x<0||y<0||x>=k.w||y>=k.h)return gather(v,p,flat,place);if(skySets()==64)return evenedWide(v,x,y,p,flat);
    if(!offered&&!aboard.boat&&v.open>0&&v.open<=6&&v.more<=v.open&&!(v.gone(0)&&v.gone(1))&&
       slim::eye<=0&&slitshut::wide<=0&&::radialQueue88::enabled()&&!::radialQueue88::mobileRoot()&&!v.at.kit.lib.f.part[v.at.root].wide.empty()){
        auto* pending=pulseQueue();
        if(pending&&!pending->busy){
            auto& batch=*pending;
            batch.begin(v);
            for(int j=std::max(0,y-2);j<std::min(k.h,y+3)&&!aboard.boat;++j)
            for(int i=std::max(0,x-2);i<std::min(k.w,x+3)&&!aboard.boat;++i){
                auto& page=k.page(i,j);const int at=(j%Kept::ch)*Kept::cw+i%Kept::cw;
                auto& entry=page.value[at];auto& state=page.state[at];
                unsigned char empty=state.load(std::memory_order_acquire);
                if(empty||!state.compare_exchange_strong(empty,1,std::memory_order_acq_rel,std::memory_order_relaxed))continue;
            const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=hullFirst(v.eye,way,.02,longest());FormHit form;bool found=eyed(v,v.at.kit.lib.f,way.dot(v.ahead)/v.scale,way,.02,h);P n=h.n;double t=h.t;
            if(!v.forms->empty()&&(Kept::once()?meetEyed(v,i,j,way,found?h.t:longest(),way.dot(v.ahead)/v.scale,form):meet(v,v.eye,way,.02,found?h.t:longest(),(evenWidth()?way.dot(v.ahead):1.)/v.scale,form))){found=true;n=form.flat;t=form.t;if(form.whole){batch.publish();aboard.boat=static_cast<const Sailing*>(form.whole);aboard.at=form.wholeAt;}}
                if(!found){state.store(2,std::memory_order_release);continue;}
                if(n.dot(way)>0)n=n*-1.;
                if(aboard.boat){
                    entry=gather(v,v.eye+way*t,n,(i&3)|(j&3)<<2);
                    state.store(2,std::memory_order_release);
                }else{
                    if(batch.written>batch.limit-36)batch.publish();
                    batch.take(entry,state,i,t);
                    entry=gather(v,v.eye+way*t,n,(i&3)|(j&3)<<2,&batch);
                }
            }
            batch.finish();
        }
    }
    const auto made=[&](int i,int j)->const Gathered&{              // from the pixel's middle, so that it does not matter who asks first
        auto& page=k.page(i,j);const int at=(j%Kept::ch)*Kept::cw+i%Kept::cw;
        auto& entry=page.value[at];auto& state=page.state[at];
        unsigned char none=state.load(std::memory_order_acquire);
        if(none==2)return entry;
        if(none==0&&state.compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_acquire)){
            const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=hullFirst(v.eye,way,.02,longest());FormHit form;bool found=eyed(v,v.at.kit.lib.f,way.dot(v.ahead)/v.scale,way,.02,h);P n=h.n;double t=h.t;
            if(!v.forms->empty()&&(Kept::once()?meetEyed(v,i,j,way,found?h.t:longest(),way.dot(v.ahead)/v.scale,form):meet(v,v.eye,way,.02,found?h.t:longest(),(evenWidth()?way.dot(v.ahead):1.)/v.scale,form))){found=true;n=form.flat;t=form.t;if(form.whole){aboard.boat=static_cast<const Sailing*>(form.whole);aboard.at=form.wholeAt;}}
            if(found){if(n.dot(way)>0)n=n*-1.;entry=gather(v,v.eye+way*t,n,(i&3)|(j&3)<<2);}
            state.store(2,std::memory_order_release);
        }else while(state.load(std::memory_order_acquire)!=2)std::this_thread::yield();      // the maker never waits for anybody
        return entry;
    };
    Gathered sum;sum.p=p;sum.flat=flat;sum.any=true;double all=0;const double foot=(p-v.eye).size()/v.scale;
    Fold88 nearSum(sum);
    for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i){
        if(x+i<0||y+j<0||x+i>=k.w||y+j>=k.h)continue;const Gathered& g=made(x+i,y+j);if(!g.any||g.flat.dot(flat)<.92)continue;
        const P off=g.p-p;if(std::abs(off.dot(flat))>.2*off.size()+.05*foot+1e-3)continue;      // another surface, a step or an edge
        const double w=(std::abs(i)==2?.5:1.)*(std::abs(j)==2?.5:1.);all+=w;nearSum.add(g,w);
    }
    nearSum.save(sum);
    constexpr int reach=2;                        // the 5 x 5 neighbours above
    if(evenFill()>0&&v.turn){
        const double full=4.*reach*reach,near_=all/full;if(evenFill()>1)FillCount::it().all.fetch_add(1,std::memory_order_relaxed);
        if(near_<.75){
            Lanes88 repair88(v,v.at.root>=0&&v.at.hullAs.empty());
            // The ring will be consumed in full. Claim its missing
            // centers before using any, and publish before any wait.
            if(repair88.started){
                constexpr int r=3*reach;
                static thread_local int lastX=-1,lastY=-1;
                // Scan the forward fringe of the previous hint. A stale
                // hint can only omit prefetch. The complete ordered sweep
                // below still calls made() for every neighbor and miss.
                int first=std::max(x-r,0);
                if(lastY==y&&lastX<x)first=std::max(first,lastX+r+1);
                lastX=x;lastY=y;
                for(int j=std::max(y-r,0);j<std::min(y+r+1,k.h)&&!aboard.boat;j++){
                    for(int i=first;i<std::min(x+r+1,k.w)&&!aboard.boat;i++){
                        if(std::max(std::abs(x-i),std::abs(y-j))<=reach)continue;
                        repair88.claim(k,i,j);
                    }
                }
                repair88.flush();
            }
            const double w=std::min(1.,(.75-near_)/.375);if(evenFill()>1)FillCount::it().few.fetch_add(1,std::memory_order_relaxed);
            // Visit each page span once and keep the original row-major
            // order for agreement, including fractional and moving surfaces.
            const Gathered* same88[144];int accepted88=0;
            const auto collect88=[&](int a,int b,int row){
                for(int first=std::max(a,0),end=std::min(b,k.w);first<end;){
                    auto& page=k.page(first,row);
                    const int limit=std::min(end,first+Kept::cw-first%Kept::cw);
                    int at=(row%Kept::ch)*Kept::cw+first%Kept::cw;
                    for(;first<limit;++first,++at){
                        const auto& g=page.state[at].load(std::memory_order_acquire)==2?page.value[at]:made(first,row);
                        if(!g.any||g.flat.dot(flat)<.92)continue;
                        const P off=g.p-p;if(std::abs(off.dot(flat))>.2*off.size()+.05*foot+1e-3)continue;
                        all+=w;same88[accepted88++]=&g;
                    }
                }
            };
            for(int j=std::max(y-3*reach,0);j<std::min(y+3*reach+1,k.h);++j){
                if(std::abs(j-y)>reach)collect88(x-3*reach,x+3*reach+1,j);
                else {collect88(x-3*reach,x-reach,j);collect88(x+reach+1,x+3*reach+1,j);}
            }
            if(accepted88)Fold88::reduce(sum,same88,accepted88,w);
            const double keep=std::clamp((all/full-.125)/.125,0.,1.);
            if(keep<1){if(evenFill()>1)FillCount::it().own.fetch_add(1,std::memory_order_relaxed);
                const double old_=all>0?keep/all:0,own=(1-keep)/civ::scatter::isolatedCount;const auto add=[](Gathered& to,const Gathered& g,double w){for(int q=0;q<2;++q){to.up[q]+=g.up[q]*w;to.down[q]+=g.down[q]*w;to.back[q]=to.back[q]+g.back[q]*w;}to.seen+=g.seen*w;to.around=to.around+g.around*w;to.aroundLand=to.aroundLand+g.aroundLand*w;to.toward=to.toward+g.toward*w;};
                Gathered mix;mix.p=p;mix.flat=flat;mix.any=true;if(old_>0)add(mix,sum,old_);
                // Distinct deterministic phases of this same physical surface.
                if(repair88.started&&!aboard.boat){
                    Gathered replies[civ::scatter::isolatedCount];
                    Lanes88::State privateState[civ::scatter::isolatedCount]{};
                    const double depth=(p-v.eye).size();
                    for(int m=0;m<civ::scatter::isolatedCount;++m){
                        const int cell=civ::scatter::isolated[m];
                        repair88.need[repair88.count++]={replies+m,privateState+m,p,flat,cell&3,cell>>2,depth,true};
                    }
                    repair88.flush();
                    for(const auto& g:replies)add(mix,g,own);
                }else for(int cell:civ::scatter::isolated)add(mix,gather(v,p,flat,cell),own);
                sum=mix;all=1;}
            repair88.finish();
        }}
    if(!(all>0))return gather(v,p,flat,place);const double u=1/all;sum.seen*=u;sum.around=sum.around*u;sum.aroundLand=sum.aroundLand*u;sum.toward=sum.toward*u;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]*u;return sum;
}
// PERI_CIV_BODYSMOOTH=1: from close up each of the 16 sets of rays drew the outline of posts and awnings on a face. The same 25 samples, taken further apart: an odd step meets all 16 sets.
static bool bodySmooth(){static const bool on=number("PERI_CIV_BODYSMOOTH",0)>0;return on;}
__attribute__((noinline)) static Gathered evenedBody(const View& v,P d,P p,P flat){
    const double foot_=(p-v.eye).size()/v.scale;const int step=std::clamp(int(.006/std::max(foot_,1e-5)),1,9)|1;if(step<3)return evened(v,d,p,flat);
    const double z=d.dot(v.ahead);const int place=v.cellOf(d);if(!v.kept||z<=0)return gather(v,p,flat,place);
    Kept& k=*v.kept;const int x=int(std::floor(d.dot(v.right)/z*v.scale+v.w*.5)),y=int(std::floor(d.dot(v.over)/z*v.scale+v.h*.5));if(x<0||y<0||x>=k.w||y>=k.h)return gather(v,p,flat,place);if(skySets()==64)return evenedWide(v,x,y,p,flat);
    const auto made=[&](int i,int j)->const Gathered&{              // from the pixel's middle, so that it does not matter who asks first
        auto& page=k.page(i,j);const int at=(j%Kept::ch)*Kept::cw+i%Kept::cw;
        auto& entry=page.value[at];auto& state=page.state[at];
        unsigned char none=state.load(std::memory_order_acquire);
        if(none==2)return entry;
        if(none==0&&state.compare_exchange_strong(none,1,std::memory_order_acq_rel,std::memory_order_acquire)){
            const P way=(v.ahead+v.right*((i+.5-v.w*.5)/v.scale)+v.over*((j+.5-v.h*.5)/v.scale)).unit();Found h;h.t=hullFirst(v.eye,way,.02,longest());FormHit form;bool found=eyed(v,v.at.kit.lib.f,way.dot(v.ahead)/v.scale,way,.02,h);P n=h.n;double t=h.t;
            if(!v.forms->empty()&&(Kept::once()?meetEyed(v,i,j,way,found?h.t:longest(),way.dot(v.ahead)/v.scale,form):meet(v,v.eye,way,.02,found?h.t:longest(),(evenWidth()?way.dot(v.ahead):1.)/v.scale,form))){found=true;n=form.flat;t=form.t;if(form.whole){aboard.boat=static_cast<const Sailing*>(form.whole);aboard.at=form.wholeAt;}}
            if(found){if(n.dot(way)>0)n=n*-1.;entry=gather(v,v.eye+way*t,n,(i&3)|(j&3)<<2);}
            state.store(2,std::memory_order_release);
        }else while(state.load(std::memory_order_acquire)!=2)std::this_thread::yield();      // the maker never waits for anybody
        return entry;
    };
    Gathered sum;sum.p=p;sum.flat=flat;sum.any=true;double all=0;const double foot=(p-v.eye).size()/v.scale;
    for(int ring=step;ring>=1;ring=ring>1?(ring/3)|1:0)for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i){if(ring<step&&!i&&!j)continue;
        if(x+i*ring<0||y+j*ring<0||x+i*ring>=k.w||y+j*ring>=k.h)continue;const Gathered& g=made(x+i*ring,y+j*ring);if(!g.any)continue;const double lean=g.flat.dot(flat);if(lean<=.8)continue;
        const P off=g.p-p;if(std::abs(off.dot(flat))>.35*off.size()+.05*foot+1e-3||off.size()>.06)continue;      // another surface, a step or an edge
        const double w=(std::abs(i)==2?.5:1.)*(std::abs(j)==2?.5:1.)*std::min(1.,(lean-.8)*8);all+=w;for(int q=0;q<2;++q){sum.up[q]+=g.up[q]*w;sum.down[q]+=g.down[q]*w;}sum.seen+=g.seen*w;sum.around=sum.around+g.around*w;sum.aroundLand=sum.aroundLand+g.aroundLand*w;sum.toward=sum.toward+g.toward*w;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]+g.back[q]*w;
    }
    if(!(all>0))return gather(v,p,flat,place);const double u=1/all;sum.seen*=u;sum.around=sum.around*u;sum.aroundLand=sum.aroundLand*u;sum.toward=sum.toward*u;for(int q=0;q<2;++q)sum.back[q]=sum.back[q]*u;return sum;
}
static void clothOpen(const View& v,unsigned which,const P o[],const P flat[],const P side[],const P over[],int free[]);      // free[i]: how many of the 16 ways out of the far side of lane i's cloth are open for 40 m
// Collect the primary disc segments of a 16-lane worker packet. Do not
// change any origin, angle, reach, form, material or pixel. The existing
// wall shader supplies a factor. Apply it only after visibility is known.
struct RadialDirect {
    const View& view;
    unsigned allowed;
    int count=0;
    int lane[16];
    unsigned flags[16]{},edge[16]{};
    P from[16];
    explicit RadialDirect(const View& v,int lanes):view(v){
        allowed=lanes<=16&&(v.rays==4||v.rays==1)&&(v.gone(0)&&v.gone(1))==false&&
            (!v.list||(!v.list->can(v.rays)&&!v.list->can(std::max(1,v.rays/2))))&&
            ::radialQueue88::enabled()&&!::radialQueue88::mobileRoot()&&!v.at.kit.lib.f.part[v.at.root].wide.empty();
    }
    bool take(int i,P o,P n,double width,Hits& out){
        if(!allowed||aboard.boat||(civ::thinSum()&&width>.5)||slim::eye>0||slitshut::wide>0)return false;
        int a=n.dot(view.sun[0])>0&&!view.gone(0),b=n.dot(view.sun[1])>0&&!view.gone(1);
        unsigned bits=(a?15u:0)|(b?48u:0);
        out.main[i]=float(a);out.second[i]=float(b);
        if(bits){
            lane[count++]=i;flags[i]=bits;from[i]=o;
        }
        return true;
    }
    void edgeOf(int i,P n,P face) {
        if(flags[i])edge[i]=(face.dot(view.sun[0])>0&&n.dot(view.sun[0])>0?1u:0u)|
                            (face.dot(view.sun[1])>0&&n.dot(view.sun[1])>0?2u:0u);
    }
    void sideOf(int i){edge[i]=0;}
    void resolve(Hits& out){
        if(!count)return;
        using namespace ::radialQueue88::beam8;
        const auto& v=view;
        Contact positions[16];Group g;g.hit=positions;
        g.reach=v.reach;g.count=unsigned(count);
        for(int k=0;k<2;k++){
            const P s=v.sun[k],a=(std::abs(s.y)<.9?P{0,1,0}:P{1,0,0}).cross(s).unit(),b=s.cross(a);
            if(v.rays==1){g.disk[k?4:0]=s;continue;}
            const int n=k?2:4;
            for(int i=0;i<n;++i){
                const double r=v.radius[k]*std::sqrt((i+.5)/n),q=2.399963*i;
                g.disk[(k?4:0)+i]=(s+a*(r*std::cos(q))+b*(r*std::sin(q))).unit();
            }
        }
        for(int j=0;j<count;++j){
            int i=lane[j];
            g.hit[j]={from[i],(from[i]-v.eye).size(),uint8_t(i),uint8_t(flags[i])};
        }
        Response result;
        if(v.rays==1)::radialQueue88::pulse::shades(v.at.kit.lib.f,v.at.root,g,result);
        else shades(v.at.kit.lib.f,v.at.root,g,result);
        for(int j=0;j<count;++j){
            const int i=lane[j];
            for(int k=0;k<2;k++){
                const unsigned mask=k?48u:15u;
                if(!(flags[i]&mask))continue;
                int total=v.rays==1?1:(k?2:4),seen=0;
                for(int n=k?4:0;n<(k?4:0)+total;++n)if(!(result.blocked[j]&(1u<<n))){
                    P d=g.disk[n];
                    if(!v.at.hollows.empty()){
                        Found h;h.t=v.reach;
                        if(v.at.hollows.rock(from[i],d,.001,h))continue;
                    }
                    seen+=!formsBlock(v,from[i],d,v.reach);
                }
                float free=float(seen)/total;
                if(free>0&&!v.forms->empty())free*=float(thinned(v,from[i],v.sun[k]));
                auto& value=(k?out.second:out.main)[i];
                value=free>0?free*value:free;
                if(edge[i]&(1u<<k))(k?out.edgeSecond:out.edgeMain)[i]=value;
            }
        }
    }
};

#ifdef __AVX2__
namespace {
// Prepared only for this call and these exact immutable rays. A nested call,
// camera displacement or an intervening hull keeps the original query.
struct VisualRun90 {
    static constexpr int N=16;
    static_assert(most==N,"primary ABI");
    struct Cell {
        P beams[N];
        double far[N],width[N];
        Found first[N];
        slim::List pieces[N];
        bool busy=false;
    };
    Cell* slot=nullptr;
    unsigned valid=0;
    VisualRun90(const View& v,const Forest& f,const Rays& r,int lanes){
        static const bool single=[](){
            const char* t=std::getenv("PERI_CIV_THINTWICE");
            const char* a=std::getenv("PERI_CIV_AFLOAT");
            const char* w=std::getenv("PERI_CIV_WASH");
            return slim::on()&&slitshut::on()&&!(t&&*t=='1')&&
                   !(a&&*a&&*a!='0'&&!(w&&*w&&*w!='0'));
        }();
        if(!single||lanes!=N||r.moved||v.probe||slim::take||slim::eye>0||slitshut::wide>0||
           slitshut::unit.x!=1||slitshut::unit.y!=1||slitshut::unit.z!=1||
           f.part[v.at.root].wide.empty())return;
        static thread_local std::unique_ptr<Cell> storage;
        if(!storage)storage.reset(new Cell);
        if(storage->busy)return;
        slot=storage.get();slot->busy=true;
        auto& b=*slot;
        {
            const slim::Take capture(b.pieces);
            for(int i=0;i<N;i++){
                const double t=r.far[i],px=r.pixel[i];
                b.first[i]=Found{};b.first[i].t=b.far[i]=t;
                b.width[i]=px;b.pieces[i].n=0;
                b.beams[i]=v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]});
                if(t>.05&&t<1.e30&&px>0&&px<1&&
                   !f.distantEye(v.at.root,v.eye,px))valid|=1u<<i;
            }
        }
        if(!valid)return;
        const P unit=slitshut::unit;const double wide=slitshut::wide;
        ::eyeSpan90::Scan<false> pass{f,b.width,b.first,b.pieces};
        for(int i=0;i<N;i++)pass.maxZ[i]=float(b.far[i])*1.0000002f;
        pass.visit(v.at.root,nullptr,nullptr,v.eye,b.beams,1,0,valid);
        valid&=~pass.retry;
        slitshut::wide=wide;slitshut::unit=unit;
    }
    VisualRun90(const VisualRun90&)=delete;
    VisualRun90& operator=(const VisualRun90&)=delete;
    ~VisualRun90(){if(slot)slot->busy=false;}
    bool use(const View& v,const Forest& f,int i,double pixel,P d,Found& h)const{
        if(!(valid&(1u<<i))||h.t!=slot->far[i]||pixel!=slot->width[i]||
           d.x!=slot->beams[i].x||d.y!=slot->beams[i].y||d.z!=slot->beams[i].z)
            return eyedFirst(v,f,pixel,d,h);
        auto& b=*slot;auto& c=thinCaught;
        h=b.first[i];c.of=&v;c.d=d;c.pixel=pixel;c.reach=h.t;
        const auto& l=b.pieces[i];c.q.n=l.n;
        for(int q=0;q<l.n;q++)c.q.l[q]=l.l[q];
        return h.hit;
    }
};
}
#endif
// Both paths meet the same living emitters through the same glazing.
// Only resolve the direct source term when refining its support. The
// original surface still supplies reflection, sun, shadow and room light.
template<bool emissionOnly>
static unsigned traceSurface(const View& v,const Rays& r_,int lanes,Hits& out){
    RadialDirect stellarPacket(v,lanes);
    unsigned thin8=0;P thinO[most],thinF[most],thinS[most],thinU[most],thinC[most];
    unsigned all=0;const Forest& f=v.at.kit.lib.f;Rays bare;if(v.test&2){bare=r_;for(int i=0;i<lanes;++i)if(bare.far[i]>.05f)bare.far[i]=1e6f;}const Rays& r=v.test&2?bare:r_;      // test 2: as if the engine's land were not there
    const peri::civ::SkyStore* store=v.kept?v.kept->store.get():nullptr;unsigned later=0;alignas(64) float at[3][most]{},up[3][most]{},away_[most]{};
    Request88 requests88[most];
    unsigned pending88=0;
    Lanes88 packet88(v,!emissionOnly&&!store&&lanes>0&&lanes<=16&&v.at.root>=0&&v.at.hullAs.empty());
#ifdef __AVX2__
    const VisualRun90 run90(v,f,r,lanes);
#endif
    struct Ashore {~Ashore(){aboard={};}} ashore;Aboard beside;      // beside: the boat an earlier ray of this packet has met
    for(int i=0;i<lanes;++i){
        aboard=beside;const P world{r.d[0][i],r.d[1][i],r.d[2][i]};
        if(v.probe&&r.far[i]<1e5f){static std::mutex one;const P q=v.at.origin+v.at.outside(v.eye)+world*double(r.far[i]);std::lock_guard<std::mutex> hold(one);std::fprintf(v.probe,"%.3f %.3f %.3f %.3f\n",q.x,q.y,q.z,double(r.far[i]*r.pixel[i]));}
        // Land at the lens itself: the eye stands lower than the engine's uncut land. In a cut lane or a hall we look on, anywhere else it is land.
        const bool under=!(r.far[i]>.05f);if(under){if(!(r.far[i]>=0))continue;double over=-1e9;const double y=v.at.cut(v.eye.x,v.eye.z,&over,v.forms->dry.get());if(!(v.eye.y>y-.05&&v.eye.y<over)&&!v.at.hollows.at(v.eye))continue;}
        const P d=v.at.inside(world);Found h;h.t=hullFirst(v.eye,d,.02,r.far[i]);aboard={};double lift=0;bool found,own=false;FormHit form;const Hollow* hall=nullptr;const Sailing* boat=nullptr;P boatAt{0,0,0};double open_=0,cover=-1e9;      // open_: so far the way is dug free behind the engine's land, cover: height of that land
        {if(slitshut::on())slitshut::wide=r.pixel[i];
#ifdef __AVX2__
            found=run90.use(v,f,i,r.pixel[i],d,h);
#else
            found=eyedFirst(v,f,r.pixel[i],d,h);
#endif
            slitshut::wide=0;
            if(!v.at.cuts.empty()&&r.far[i]<1e9f&&60>.5*r.far[i]*r.pixel[i]&&!found){          // the engine's land covers a way here: look through it, but only down to the paving
                const P p=v.eye+d*double(r.far[i]);double over=-1e9;const double y=v.at.cut(p.x,p.z,&over,v.forms->dry.get());
                if(p.y>y-.05&&p.y<over){
                    double leave=r.far[i],sunk_=1e9;while(leave<r.far[i]+(under?600:60)){const P q=v.eye+d*leave;const double low_=v.at.cut(q.x,q.z,nullptr,v.forms->dry.get());if(low_>1e8)break;if(sunk_>1e8&&q.y<low_-.1)sunk_=leave;leave+=under?std::max(.2,.01*leave):.2;}
                    Found g;g.t=leave+.6;if(eyed(v,f,r.pixel[i],d,std::max(.02,r.far[i]-.05),g)){h=g;found=true;lift=std::max(0.,p.y-(v.eye+d*g.t).y);}
                    static const bool people_=number("PERI_CIV_THROUGH",0)!=0;if(people_){open_=std::min(leave,sunk_);cover=p.y;}
                }
            }
            if(!v.at.hollows.empty()&&!found&&r.far[i]<1e9f)if((hall=v.at.hollows.at(v.eye+d*double(r.far[i])))){      // the land here is the mouth of a hall: look on into it
                Found g;g.t=longest();const bool rock=v.at.hollows.rock(v.eye,d,double(r.far[i]),g,true);Found b;b.t=rock?g.t:double(r.far[i])+hall->front+hall->deep;
                if(eyed(v,f,r.pixel[i],d,std::max(.02,r.far[i]-.05),b)){h=b;found=true;}else if(rock){h=g;found=true;}else hall=nullptr;
            }
            const auto met=[&]{const double far=found?h.t:std::max(open_,under?0.:double(r.far[i]));
                if(Kept::once()&&v.kept&&!under){const double z=d.dot(v.ahead);if(z>0){const double a=d.dot(v.right)/z*v.scale+v.w*.5,b=d.dot(v.over)/z*v.scale+v.h*.5;const int x=int(std::floor(a)),y=int(std::floor(b));
                    if(x>=0&&y>=0&&x<v.kept->w&&y<v.kept->h&&std::abs(a-x-.5)<.02&&std::abs(b-y-.5)<.02){const P way=(v.ahead+v.right*((x+.5-v.w*.5)/v.scale)+v.over*((y+.5-v.h*.5)/v.scale)).unit();const double wide=way.dot(v.ahead)/v.scale;if(std::abs(r.pixel[i]-wide)<1e-3*wide)return meetEyed(v,x,y,way,far,wide,form);}}}
                return meet(v,v.eye,d,.02,far,r.pixel[i],form);};
            if(!v.forms->empty()&&met()){own=found=true;lift=open_>0&&form.t>r.far[i]?std::max(0.,cover-(v.eye+d*form.t).y):0;if(form.t<r.far[i])hall=nullptr;if(form.whole){boat=static_cast<const Sailing*>(form.whole);h=Sailing::last();own=false;boatAt=form.wholeAt;aboard=beside={boat,boatAt,false};/* planks on a round hull never meet quite flush: a few millimetres of the narrow edge of one look out beside the next. That is the caulked joint, not a ledge in the sun: it lies in the plank as its broad face does */if(h.what&&h.what->kind==Box&&h.what->h.z<.035&&h.what->h.y>.05&&std::abs(h.ln.unit().dot(h.what->w))<.7){const P w_=h.what->w*(h.what->w.dot(h.ld)>0?-1.:1.);if(h.what->h.z-(h.local-h.what->c).dot(w_)<.012){h.ln=w_;h.n=(h.ax[0]*w_.x+h.ax[1]*w_.y+h.ax[2]*w_.z).unit();form.flat=h.n;}}}h.t=form.t;h.n=form.flat;}}
        const auto ours=[&](P o,P q,double from,Found& w,bool any=false){      // the town, and the boat this ray has met
            bool hit=f.trace(v.at.root,o,q,from,w,any);if(!boat||(hit&&any))return hit;Found g;if(!boat->meets(o-boatAt,q,from,w.t,g,any))return hit;w=boat->whole(g);return true;};
        double glassT=0;P glassN{0,1,0};if(found&&v.at.clear>=0&&!(own&&form.pane)){Found g;g.t=h.t;if(f.trace(v.at.clear,v.eye,d,.02,g)){glassT=g.t;glassN=g.n;}}      // the eye looks through it
        wall::Brink brink;P faceN=h.ln;                                // edges near by: round and broken. Where a break lets the ray pass, it goes on to the next body
        if(found&&!own&&!hall&&lift==0&&wall::closeUp(1))for(int turn=0;turn<5&&h.what&&h.t*r.pixel[i]<wall::closeNone;++turn){
            const P at=v.eye+d*h.t,out_=h.n.dot(d)>0?h.n*-1.:h.n;
            brink=wall::brink(*h.what,h.local,h.ln,h.ld,h.t*r.pixel[i],h.owner,[&](P e,double away){
                const P side=(h.ax[0]*e.x+h.ax[1]*e.y+h.ax[2]*e.z).unit();Found w;w.t=away+.018;if(ours(at+out_*.02,side,1e-4,w,true))return false;      // something stands on this face there: an inner corner
                w=Found{};w.t=.030;return !ours(at+side*(away+.012)+out_*.02,out_*-1.,1e-4,w,true);});                                                  // the next body goes on flush
            faceN=h.ln;if(!brink.gone)break;
            Found g;g.t=r.far[i];if(!ours(v.eye,d,h.t+brink.go+1e-5,g)){found=false;break;}h=g;faceN=h.ln;brink=wall::Brink{};
        }
        if(brink.bent){h.t+=brink.go;h.local=brink.local;}
        bool air=false;if(!found&&v.at.clear>=0){Found g;g.t=std::min(double(r.far[i]),1e5);if(f.trace(v.at.clear,v.eye,d,.02,g)){h=g;found=air=true;lift=0;hall=nullptr;}}      // rooms: a pane with only sky or land behind it
        if(!found){if(civ::slim::on())thinHit(v,d,r.pixel[i],std::min(double(r.far[i]),longest()),false,nullptr);continue;}
        // Resolve ownership, room cuts, breaks, clear films and foreground
        // occlusion with the normal primary solver. A receiver can only
        // reflect. The caller retains its original reflected and room light.
        if constexpr(emissionOnly)if(!own&&h.mat!=Lamp)continue;
        double closed=0;                                            // the seam between two pieces of a way is no slot: what lies in it is lit as if level with the paving
        double slimShare_=0,slimAt_=0;P slimSide_{0,0,0};double skyShare_=0;P skySide_{0,0,0},skyAt_{0,0,0};double moved_=0,above_=own?form.sideLift:0;P movedN{0,0,0};      // above_: how far the front lies above the narrow side that the ray met
              // PERI_CIV_THINFACE: a hit on a side narrower than half the pixel goes to the front of the same body
        if(civ::slim::faces()&&!own&&h.what&&h.what->kind==Box&&slimMat(h.mat)){const Solid& q=*h.what;const P l=h.ld.unit(),c=h.local-q.c,y=h.ln.unit();civ::slim::Two w_;
            if(civ::slim::side(q.h,{c.dot(q.u),c.dot(q.v),c.dot(q.w)},{y.dot(q.u),y.dot(q.v),y.dot(q.w)},{l.dot(q.u),l.dot(q.v),l.dot(q.w)},h.t*r.pixel[i],w_)&&w_.mine<.5){const P g=q.u*w_.n.x+q.v*w_.n.y+q.w*w_.n.z;
                const P n0_=(h.ax[0]*g.x+h.ax[1]*g.y+h.ax[2]*g.z).unit();const double share_=civ::slim::share(w_,v.eye+d*h.t,h.n,n0_,d,h.t*r.pixel[i],[&](P a,P b,double far){return blocked(v,a,b,far);}),rise_=w_.rise;
                if(share_>.5){movedN=h.n.dot(d)>0?h.n*-1.:h.n;moved_=1-share_;h.local=h.local+g*rise_;h.ln=g;h.n=(h.ax[0]*g.x+h.ax[1]*g.y+h.ax[2]*g.z).unit();brink=wall::Brink{};above_=rise_;}}}
        double t=h.t;const double px=t*r.pixel[i]/std::max(.15,std::abs(h.n.dot(d)));Surface s;wall::Cause cause;way::Ground paved;track::Track soil;soil.kind=0;double seenSoil=0,asked=0,shift=0;bool onWay=false,thin=false,laid=false;sett::Lane lane;P onWall{0,0,0};wall::Lay lay;double openSky=1;const square::Square* ground=nullptr;double gx=0,gz=0,worn=0;const Solid* plate=nullptr;P spot;Drape veil;Piece piece;
        P flat=h.n;if(flat.dot(d)>0)flat=flat*-1.;
        if(own){s.colour=form.colour;s.rough=form.rough;s.metal=form.metal;}
        else if(v.at.standIn(h.what)){s=grey(h.ln.unit());s.colour={.9,.05,.45};}
        else if(plain())s=grey(h.ln.unit());
        else{                                                       // land under the wall is not known here: damp and splashes only above our own bodies
            const Stored* means=stored();const double fine=std::max(t*r.pixel[i],px/6);const bool close=!means||wall::Means::details(fine);
            static const bool lean=number("PERI_CIV_CAUSELEAN",0)!=0;const bool unread=lean&&((h.mat==Slab&&h.what&&v.at.ground(h.what))||[&]{const Piece q=pieceOf(h);return q.isWood||q.isMetal;}());
            if(!unread){
            if(close){cause=wall::causes(v.eye+d*t,flat,{0,1,0},px,[&](P o,P way,double far){Found w;w.t=far;return (boat?ours(o,way,1e-3,w):v.at.segment<false>(o,way,w))?w.t:far;});
                if(wall::Means::aged()&&cause.ground<2.9){Found w;w.t=3;const double low=v.at.segment<false>(v.eye+d*t+flat*.42,{0,-1,0},w)?w.t:1e9;if(low>cause.ground+.06)cause.ground=low;}}
            double atFoot=1e9;if(!v.at.shores.empty()&&(wall::kind(h.mat)==wall::Render||h.mat==Sand||h.mat==Ashlar)&&std::abs(flat.y)<.3){
                const P at=v.eye+d*t;
                if(double foot=0,corner=1e9;v.at.byWater(at,flat,foot,corner)){
                    cause.quay=1;cause.corner=std::min(cause.corner,corner);cause.ground=std::min(cause.ground,std::max(0.,at.y-foot));atFoot=at.y-foot;      // land is not known to the rays: the line itself says where the foot is
                    // the side of a door or window: where the wall is missing a hand's breadth beside this point
                    if(close&&cause.ground<1.95&&px<.08)for(int e:{-1,1}){
                        const P along=P{flat.z,0,-flat.x}*double(e);const auto wallAt=[&](double m){Found w;w.t=.17;return v.at.segment<false>(at+along*m+flat*.05,flat*-1.,w);};
                        double a=0,b=1e9;for(double m:{.06,.14,.24}){if(!wallAt(m)){b=m;break;}a=m;}
                        if(b<1e8){for(int k=0;k<4;++k){const double m=(a+b)/2;(wallAt(m)?a:b)=m;}cause.gap=std::min(cause.gap,(a+b)/2);}}
                }
            }
            cause.house=homeOf(h);if(means)cause.stored(&means->onWall,atFoot<1e8?atFoot:v.at.above(v.eye+d*t));
            if(close){cause.shade=wall::shaded(flat,{0,1,0},v.at.inside({0,1,0}).unit());}
            v.at.aging(cause,v.eye+d*t,flat);
            }
            if(h.mat==Slab&&h.what)if(const Place::Paved* g=v.at.ground(h.what)){paved=g->g;paved.water=wetness();if(means)paved.far=&means->onWay;paved.shade=std::clamp(1-flat.dot(v.at.inside({0,1,0}).unit()),0.,1.)*.5;onWay=true;      // shade: a stand-in, no neighbours counted
                const P faceBefore=h.ln.unit();
                if(g->as>=0){plate=&f.part[v.at.root].solid[size_t(g->as)];g=v.at.ground(plate);h.ln=plate->v;}else plate=h.what;
                spot=h.local+plate->u*g->phase;
                if(g->kind){soil.kind=g->kind;soil.half=paved.half;soil.use=paved.use;soil.shade=paved.shade;shift=g->shift;if(g->yard>=0)soil.walked=track::tread(v.at.yards[size_t(g->yard)],h.local.x,h.local.z,px);}else soil.kind=0;
                if(setts()&&!paved.stairs&&!g->kind){
                    laid=true;lane=settLane(paved,weather);v.at.layAs(lane);v.at.seamsOf(plate,lane);ground=v.at.squareOf(paved.seed);const P l{d.dot(h.ax[0]),d.dot(h.ax[1]),d.dot(h.ax[2])};const double s0=spot.dot(plate->u),t0=(spot-plate->c).dot(plate->w),m=plate->c.dot(plate->u)+g->phase;double s1=s0,t1=t0;
                    if(ground){gx=h.local.x;gz=h.local.z;worn=square::wear(*ground,gx,gz);if(plate==h.what&&h.ln.y>.9){square::sink(*ground,gx,gz,worn,l.x,l.z,l.y,fine);}}else
                    if(plate==h.what&&sett::sink(lane,s1,t1,l.dot(plate->u),l.dot(plate->w),l.dot(plate->v),fine,m-plate->h.x,m+plate->h.x))spot=spot+plate->u*(s1-s0)+plate->w*(t1-t0);
                }
                if(!paved.stairs&&plate==h.what){const Solid& q=*h.what;const bool end=std::abs(h.ln.dot(q.v))<.5;if(!end&&v.at.beneath.count(int(&q-v.at.kit.lib.f.part[v.at.root].solid.data())))closed=.034;else if(end&&std::abs(h.ln.dot(q.u))>.5&&q.h.y-(h.local-q.c).dot(q.v)<.035){closed=.035;h.ln=flat=q.v;}}
                // PERI_CIV_STONESIDE=1: the low side of a stone that is drawn as its top. The pattern goes on over the edge, one to one; before, the last line of the top was pulled down the side in streaks.
                static const bool stoneSide=number("PERI_CIV_STONESIDE",0)!=0;
                if(stoneSide&&laid){const Solid& b=*h.what;P out=faceBefore-b.v*faceBefore.dot(b.v);if(std::abs(faceBefore.dot(b.v))<.5&&h.ln.dot(plate->v)>.9&&out.size()>.5){const double down=std::clamp(b.h.y-(h.local-b.c).dot(b.v),0.,.3);out=out.unit()*down;spot=spot-out;if(ground){gx-=out.x;gz-=out.z;}}}}
            thin=!onWay&&drape(h,px,veil);
            if(!thin&&!onWay)piece=pieceOf(h);
            if(means)piece.use.far=&means->onMetal;
            if(!thin&&!onWay&&!piece.isWood&&!piece.isMetal&&h.what&&wall::closeUp(127)&&wall::kind(h.mat)!=wall::None){
                if(wall::closeUp(32)&&px<.25&&h.what->kind==Box&&h.ln.y>.9)wall::runoff(*h.what,h.local,h.owner,cause);
                if(wall::closeUp(128)&&wall::thinPlate(*h.what,h.mat)&&cause.as==wall::None)cause.as=wall::Painted;
                if(wall::closeUp(64))lay=wall::unrolled(*h.what,h.local,h.ln.unit());const P n_=lay.on?lay.n:h.ln.unit(),p_=lay.on?lay.p:h.local;if(wall::closeUp(8))onWall=wall::apart(h.mat,n_,h.owner,cause);
                if(px<wall::closeNone&&!lay.on){const P l{d.dot(h.ax[0]),d.dot(h.ax[1]),d.dot(h.ax[2])};onWall=onWall+wall::sunk(h.mat,p_+onWall,n_,l,fine,h.key,weather,cause,openSky);}
            }
            const auto onWallAt=[&](P add,double wide){
                if(!lay.on)return wall::surface(h.mat,h.local+add+onWall,h.ln.unit(),wide,h.key,weather,cause);
                Surface o=wall::surface(h.mat,lay.p+lay.to(add)+onWall,lay.n,wide,h.key,weather,cause);o.normal=lay.back(o.normal).unit();o.flat=h.ln.unit();return o;};
            const auto skin=[&](P add,double wide){if(onWay&&soil.kind){double c=1;const P q=h.local+add;const Surface o=track::surface(q,(q-plate->c).dot(plate->w)+shift,h.ln.unit(),wide,weather,soil,&c);seenSoil+=c;++asked;return o;}return piece.isWood?wood::surface(piece.body,h.local+add,h.ln.unit(),wide,h.key,weather):piece.isMetal?metal::surface(piece.body,h.local+add,h.ln.unit(),wide,h.key,weather,piece.use):laid&&ground?square::surface(*plate,spot,gx+P(add).x,gz+P(add).z,h.ln.unit(),wide,h.key,weather,*ground,lane.earth):laid?sett::surface(*plate,spot+add,h.ln.unit(),wide,h.key,weather,lane):onWay?way::surface(*plate,spot+add,h.ln.unit(),wide,h.key,weather,paved):onWallAt(add,wide);};
            // What a pixel covers on a face seen at a low angle is long and narrow. One look with the long side as its width would blur stones away that are many pixels wide:
            // so up to six looks along it, each as wide as the pixel. The width changes smoothly with distance and angle, only the number of looks goes in steps.
            const int looks=thin||looksMost()==1||fine>.7?1:std::clamp(int(std::ceil(px/fine-1e-6)),1,6);
            if(thin)s=veil.r.s;else if(looks==1)s=skin({0,0,0},px);
            else{
                P run=d-flat*d.dot(flat);run=run*(px/std::max(1e-9,run.size()));const P step{run.dot(h.ax[0]),run.dot(h.ax[1]),run.dot(h.ax[2])};P colour{0,0,0},normal{0,0,0};double rough=0,metal=0;
                for(int q=0;q<looks;++q){const Surface one=skin(step*((q+.5)/looks-.5),fine);if(!q)s=one;colour=colour+one.colour;normal=normal+one.normal.unit();rough+=one.rough;metal+=one.metal;}
                s.colour=colour*(1./looks);s.normal=normal.unit();s.rough=rough/looks;s.metal=metal/looks;
            }
        }
        out.bare[i]=0;if(asked>0){                                  // only where land lies close below; over a drop the way keeps its edge
            const double drop=(double(r.far[i])-t)*std::abs(d.y),k=std::clamp((drop-.5)/.7,0.,1.);out.bare[i]=float((1-seenSoil/asked)*(1-k*k*(3-2*k)));}
        if(brink.bent&&!own){s.normal=(s.normal+brink.normal-faceN.unit()).unit();s.colour=wall::core(h.mat,s.colour,brink.chip);}
        // Windows: the room behind the pane. Units there: cd/m2, and cd/m2 per lux. In ours 1 = 250 lux = 250/pi cd/m2, so per lux becomes times pi.
        Inside room;bool pane=false;
        if(air){s.colour={1,1,1};s.metal=1;s.rough=.03;s.normal=h.ln.unit();out.bare[i]=float(glass::through(h.n.unit().dot(d)));}      // the mirrored share is ours, the rest is what lies behind
        if(!own&&!air&&!plain()&&(h.mat==Pane||h.mat==Shopfront||h.mat==Workpane)){
            Found look=h;room=rooms().look(look,px,v.hour,v.sun);pane=room.glass;
            if(pane){const double f0_=glassMirror()?glassAhead(h.n.unit().dot(d)):.08;s.colour={f0_,f0_,f0_};s.metal=1;s.rough=.03;}      // two faces of clear glass mirror .08 straight on; no matt part
            else s=wall::surface(Dark,h.local,h.ln.unit(),px,h.key,weather,cause);      // bars and frames
        }
        if(civ::slim::on()){double to,part_[2]={0,0};P face{0,0,0};const bool may=!hall&&lift==0&&!(own&&form.glow.x+form.glow.y+form.glow.z>0)&&(own||h.mat!=Lamp);if(thinHit(v,d,r.pixel[i],t,!pane&&!air&&!(own&&form.pane),&s,&flat,may?&to:nullptr,&face,part_)){P rest_=flat;if(rest_.dot(d)>0)rest_=rest_*-1.;static const bool keep_=[]{const char* q=std::getenv("PERI_CIV_THINREST");return !(q&&*q=='0');}();if(keep_&&part_[0]>.02){slimShare_=part_[0];slimAt_=t;slimSide_=rest_;}/* the surface behind keeps its own side towards the light, as the thin part does when it covers less than half */t=to;flat=face;form=FormHit{};form.normal=form.flat=face;own=true;thin=false;openSky=1;closed=0;brink=wall::Brink{};}else if(part_[0]>0){slimShare_=part_[0];slimAt_=part_[1];slimSide_=face;}}
        P n=own?form.normal:(h.ax[0]*s.normal.x+h.ax[1]*s.normal.y+h.ax[2]*s.normal.z).unit();if(n.dot(d)>0)n=flat;
        const P p=v.eye+d*t+flat*above_+flat*brink.below,from=p+flat*(.004+closed+1e-9*t);                      // the hit is 64 bit: no more lift with distance, or contact shadows vanish in binoculars
        const auto put=[&](float (&to)[3][most],P q){to[0][i]=float(q.x);to[1][i]=float(q.y);to[2][i]=float(q.z);};
        if(!own&&!pane)if(const double dust=v.at.shopList.dusty.empty()?0:.85*v.at.shopList.dustAt(p,n)){s.colour=s.colour*(1-dust)+P{.33,.31,.28}*dust;s.rough=s.rough+(.95-s.rough)*dust;s.metal=s.metal*(1-dust);}
        if(!own&&h.mat==Lamp&&((h.what&&h.what->kind==Cylinder)?true:!ShopFronts::on()?dark(v):dark(v)?v.at.shopList.burnsAt(p,v.hour):v.at.shopList.byDay(p,v.hour))){own=true;form.glow=v.at.tint(p,h.what?std::max({h.what->h.x,h.what->h.y,h.what->h.z}):0)*((h.what&&h.what->kind==Cylinder?double(peri::civ::lampvalue::tubeBrightness(float(peri::civ::lampvalue::workTube*(2*h.what->h.y/1.2)),float(h.what->h.x),float(2*h.what->h.y))):bodyUp(v,p)*Place::shining)*M_PI/250);if(pointing()&&v.kept&&h.what&&(pointing()==3||v.at.small->ready))form.glow=form.glow*bodyShare(std::max({h.what->h.x,h.what->h.y,h.what->h.z}),t,r.pixel[i]);s.colour={.6,.6,.6};s.metal=0;}      // the body that gives the light
        if(glassT>0){const int how_=glassMirror();const double k=how_==0?glass::through(glassN.dot(d)):how_==3?0.:1-glassBoth(glassN.dot(d));s.colour=s.colour*k;form.glow=form.glow*k;}
        if(!own&&h.slit>0)s.colour=s.colour*(1-.78*double(h.slit)*(1-slimShare_));      // joints: a gap is not black, .78 measured at the gorge tower at noon
        if(boat){                                                      // A hull is painted wood, not the plaster its colour is named after; and where it is wet is known in its own axes, so nothing slides over it when it moves
            const P o_=p+flat*.03-boatAt;Found a_,b_;const P hull_=p-boatAt-boat->f.at;const double lap_=boat->lap&&hull_.dot(boat->f.v)<1.1?boat->lap->reach(hull_.dot(boat->f.u),hull_.dot(boat->f.w)):0.;const bool inside_=hull_.dot(boat->f.v)>lap_+.20+2*std::max(px,1e-4)||boat->meets(o_,boat->f.w,1e-3,8.,a_,true)&&boat->meets(o_,boat->f.w*-1.,1e-3,8.,b_,true);      // above the reach of the water nobody needs to know; below it: planking on both sides at this height: no wave reaches it
            const P at_=p-boatAt-boat->f.at;const double up_=at_.dot(boat->f.v),along_=at_.dot(boat->f.u)+at_.dot(boat->f.w)*.73;const unsigned of_=unsigned(boat->part)*31u+7u;
            const bool painted_=!pane&&!piece.isWood&&!piece.isMetal&&h.what->kind==Box&&(h.mat==Rose||h.mat==Ochre||h.mat==Pale||h.mat==Sage||h.mat==Plaster||h.mat==White||h.mat==Lime);
            double seam_[2]={1e9,1e9},near_=1e9;                      // height of the joints above and below, and how far the nearer one is
            if(h.what->kind==Box&&h.what->h.y<.2&&std::abs(h.ln.unit().dot(h.what->w))>.7){
                const P q_=h.local-h.what->c;const double pv_=q_.dot(h.what->v),hv_=h.what->h.y-.006;const P v_=h.ax[0]*h.what->v.x+h.ax[1]*h.what->v.y+h.ax[2]*h.what->v.z;const double rise_=v_.dot(boat->f.v);
                for(int e_:{0,1})seam_[e_]=up_+((e_?hv_:-hv_)-pv_)*rise_;near_=std::max(0.,hv_-std::abs(pv_));}
            const double see_=std::max(px,1e-4);
            if(painted_){
                const Surface base_=wall::surface(h.mat,h.local,h.ln.unit(),2.,h.key,weather,wall::Cause{}),wood_=wood::surface(*h.what,h.local,h.ln.unit(),px,h.key,weather);
                const double grey_=(wood_.colour.x+wood_.colour.y+wood_.colour.z)/3,grain_=std::clamp(grey_/.22,.6,1.35),fine_=skin::keep(.03,see_),wide_=skin::keep(.35,see_);
                const double worn_=skin::soft((skin::noise(along_*3.1,up_*9.,of_)*wide_+.5*(1-wide_)-.62+.30*skin::soft(1-std::abs(up_-.24)/.16))*4)*(1-fine_+fine_*skin::soft((skin::noise(along_*24.,up_*95.,of_+3)-.35)*3));      // paint rubbed off in the band where lines, fenders and the wash work at it
                s.colour=skin::mix(base_.colour*(.80+.20*grain_),wood_.colour*1.1,.7*worn_);s.rough=.62+.2*worn_;
                P m_=h.ax[0]*wood_.normal.x+h.ax[1]*wood_.normal.y+h.ax[2]*wood_.normal.z;if(m_.dot(d)>0)m_=flat;n=(flat+(m_.unit()-flat)*(.35+.65*worn_)).unit();
            }
            if(near_<1){const double g_=.0035,l_=near_-.5*see_,r_=near_+.5*see_,part_=std::max(0.,std::min(r_,g_)-std::max(l_,-g_))/see_;s.colour=s.colour*(1-.62*part_);}      // the caulked joint: a dark groove 7 mm wide, by the share of the pixel it fills
            if(!inside_&&!pane){
                double top_=lap_+.06+.045*(skin::noise(along_*1.1,.5,of_+5)-.5)+.016*(skin::noise(along_*7.,.5,of_+6)-.5);for(const double y_:seam_)top_+=(y_-top_)*.6*skin::soft(1-std::abs(y_-top_)/.032);      // water runs along a joint and stops there
                top_+=.012*skin::keep(.02,see_)*(skin::noise(along_*55.,.5,of_+8)-.5);const double wet_=std::clamp((top_-up_)/std::max(.007,see_)+.5,0.,1.),salt_=std::clamp(1-std::abs(up_-top_-.012)/std::max(.010,see_),0.,1.)*std::min(1.,.012/see_);
                const double weed_=skin::soft((.045+.05*skin::noise(along_*4.,up_*6.,of_+9)-up_)/.05)*(.55+.45*skin::noise(along_*30.,up_*18.,of_+10));
                s.colour=skin::mix(s.colour*(1-.62*wet_),P{.034,.040,.027},.72*weed_*wet_);s.colour=skin::mix(s.colour,P{.42,.41,.38},.16*salt_);s.rough=s.rough+(.42-s.rough)*wet_;}
            {const P level_=boat->f.u*hull_.dot(boat->f.u)*(std::abs(flat.dot(boat->f.u))>.7?1.:0.)+boat->f.w*hull_.dot(boat->f.w);aboard.outer=flat.dot(level_)>0;}      // the outer side of the hull: below it lies water
            s.rough=-std::max(0.,s.rough)-.001;                        // told by a roughness below zero (civwash::sheltered reads it): this hull has its own wet line, the one from the water is for walls
        }
        put(out.flat,v.at.outside(flat));put(out.normal,v.at.outside(n));put(out.colour,s.colour);put(out.glow,own?form.glow:P{0,0,0});
        if constexpr(emissionOnly){
            if(out.glow[0][i]>0.f||out.glow[1][i]>0.f||out.glow[2][i]>0.f){
                out.t[i]=float(t);
                all|=1u<<i;
            }
            continue;
        }
        if(!(out.bare[i]>0))out.bare[i]=own?-0.f:civ::piece::mark(h.what,cause.under,v.at.hollows.depth(p));      // see civ-city.hpp: people, vehicles, boats; what the weather asks of this piece
        out.t[i]=float(t);out.rough[i]=float(s.rough);out.metal[i]=float(s.metal);out.height[i]=float(p.y+v.at.zero);
        out.lift[i]=float(lift+(v.test&1?.5:0));                      // test 1: the land's own shadow asked for half a metre higher
        if(hall)put(out.shift,v.at.outside(hall->at+hall->back({0,hall->tall/2,-hall->front-1})-p));
        static const bool cutLight=number("PERI_CIV_CUTLIGHT",0)!=0;
        if(cutLight){
            const Hollow* in=nullptr;if(!v.at.hollows.empty()){in=v.at.hollows.at(p);if(!in)in=v.at.hollows.at(p+flat*.3);}
            if(in){
                out.hall[i]=1;if(!hall)put(out.shift,v.at.outside(in->at+in->back({0,in->tall/2,-in->front-1})-p));
                for(int k=0;k<2;++k){                                       // from space to space along the sun's ray. Rock inside the halls has already been met by disc()
                    double s=0;const P o=v.at.hollows.at(p)?p:p+flat*.3;
                    for(int step=0;step<16;++step){const Hollow* q=v.at.hollows.at(o+v.sun[k]*s);if(!q)break;P m;bool open;s+=std::max(0.,q->leave(q->into(o+v.sun[k]*s),q->turn(v.sun[k]),-q->front,m,open))+.01;}
                    put(out.leave[k],v.at.outside(o+v.sun[k]*s-p));
                }
            }else if(!v.at.cuts.empty())for(const P& q:{p,p-flat*.3}){double over=-1e9;const double y=v.at.cut(q.x,q.z,&over,v.forms->dry.get());if(y<1e8&&q.y<over)out.dug[i]=1;}      // .3 m into the body: a wall stands on the very edge of its cut
        }
        if(pane){
            const double clear=glassMirror()?1-glassBoth(h.n.unit().dot(d)):1-(.08+.92*std::pow(1-std::min(1.,std::abs(n.dot(d))),5));put(out.glow,room.glow*(clear*M_PI/250));put(out.day,room.day*(clear*M_PI));
            for(int k=0;k<2;++k)if(room.sun[k].x+room.sun[k].y+room.sun[k].z>0){
                const P o=room.at[k]-h.local;put(out.sunIn[k],room.sun[k]*(clear*M_PI*disc(v,k,p+h.ax[0]*o.x+h.ax[1]*o.y+h.ax[2]*o.z+flat*.01,4)));
            }
        }
        {
            if(!stellarPacket.take(i,from,flat,t*r.pixel[i],out)){
            out.main[i]=flat.dot(v.sun[0])>0?thinDisc(v,0,from,t*r.pixel[i],v.gone(0),[&]{return disc(v,0,from,v.rays);}):0.f;out.second[i]=flat.dot(v.sun[1])>0?thinDisc(v,1,from,t*r.pixel[i],v.gone(1),[&]{return disc(v,1,from,std::max(1,v.rays/2));}):0.f;
            }
            if(!own&&!plain()&&!thin&&!piece.isWood&&(!piece.isMetal||piece.use.as==metal::Ribbed))for(int k=0;k<2;++k)if(float& free=(k?out.second:out.main)[i];free>0){   // joints and ledges shade the wall they are part of
                const P s_=v.sun[k],in{s_.dot(h.ax[0]),s_.dot(h.ax[1]),s_.dot(h.ax[2])};
                free*=float(piece.isMetal?metal::lit(piece.body,h.local,h.ln.unit(),in,px,h.key,weather,piece.use):onWay&&(v.test&4||soil.kind)?1.:laid&&ground?square::lit(*ground,gx,gz,worn,in.x,in.z,in.y,px):laid?sett::lit(lane,spot.dot(plate->u),(spot-plate->c).dot(plate->w),in.dot(plate->u),in.dot(plate->w),in.dot(plate->v),px):onWay?way::lit(*plate,spot,h.ln.unit(),in,px,weather,paved):lay.on?wall::lit(h.mat,lay.p+onWall,lay.n,lay.to(in),px,h.key,weather,cause):wall::lit(h.mat,h.local+onWall,h.ln.unit(),in,px,h.key,weather,cause));
            }
            Edge e=!own&&h.what&&!brink.looked?roundedAt(*h.what,h.local,h.ln.unit(),px,radiusOf(h.mat,*h.what)):Edge{};
            if(boat&&e.share>0){                                       // planks lie flush, one beside the other: where the next one goes on in the same plane there is no edge that could catch the light
                const P l_=h.ln.unit(),a_=e.normal-l_*e.normal.dot(l_);if(a_.size()>1e-6){const P side_=(h.ax[0]*a_.x+h.ax[1]*a_.y+h.ax[2]*a_.z).unit();Found w_;w_.t=.026;
                    if(ours(v.eye+d*t+side_*std::max(.03,1.5*px)+flat*.02,flat*-1.,1e-4,w_)&&std::abs(w_.n.unit().dot(flat))>.98)e=Edge{};}
            }
            out.share[i]=float(e.share);out.variance[i]=float(e.variance);
            if(e.share>0){
                const P g=e.normal+(s.normal-h.ln.unit());P m=(h.ax[0]*g.x+h.ax[1]*g.y+h.ax[2]*g.z).unit();if(m.dot(d)>-.001)m=(m-d*(m.dot(d)+.001)).unit();put(out.edge,v.at.outside(m));
                stellarPacket.edgeOf(i,m,flat);
                for(int k=0;k<2;++k)(k?out.edgeSecond:out.edgeMain)[i]=m.dot(v.sun[k])<=0?0.f:flat.dot(v.sun[k])>0?(k?out.second:out.main)[i]:disc(v,k,p+(flat+m)*.006,k?std::max(1,v.rays/2):v.rays);
            }
            if(civ::slim::on()&&!pane&&!air){P side_{0,0,0};double share_=0,rise_=0,far_=-1;if(own){side_=form.side;share_=form.sideShare;rise_=form.sideRise;far_=form.sideAt;}else if(moved_>0){side_=movedN;share_=moved_;}else if(civ::slim::faces()&&h.what&&h.what->kind==Box&&!thin&&slimMat(h.mat)){const Solid& q=*h.what;const P l=h.ld.unit(),c=h.local-q.c,y=h.ln.unit();civ::slim::Two w_;if(civ::slim::side(q.h,{c.dot(q.u),c.dot(q.v),c.dot(q.w)},{y.dot(q.u),y.dot(q.v),y.dot(q.w)},{l.dot(q.u),l.dot(q.v),l.dot(q.w)},t*r.pixel[i],w_)){const P g=q.u*w_.n.x+q.v*w_.n.y+q.w*w_.n.z;rise_=w_.rise;side_=(h.ax[0]*g.x+h.ax[1]*g.y+h.ax[2]*g.z).unit();
                share_=civ::slim::share(w_,p,flat,side_,d,t*r.pixel[i],[&](P a,P b,double far){return blocked(v,a,b,far);});}else share_=0;}
                if(slimShare_>share_){share_=slimShare_;side_=slimSide_;rise_=0;far_=slimAt_;}
                const P q_=far_>0?v.eye+d*far_:p;if(share_>e.share&&side_.dot(d)<0){stellarPacket.sideOf(i);if(!(far_>0)){skyShare_=share_;skySide_=side_;skyAt_=p+side_*rise_+flat*.002;}out.share[i]=float(share_);out.variance[i]=0;put(out.edge,v.at.outside(side_));const P o_=q_+side_*(rise_+.006)+flat*.006;for(int k=0;k<2;++k)(k?out.edgeSecond:out.edgeMain)[i]=side_.dot(v.sun[k])<=0?0.f:disc(v,k,o_,k?std::max(1,v.rays/2):v.rays);}}}
        // Sun on the other face of a cloth comes through and is scattered: the underside of an awning glows.
        if(thin){const P other=p-flat*(veil.thick+.004);for(int k=0;k<2;++k)if(const double z=-flat.dot(v.sun[k]);z>0)put(out.sunIn[k],veil.r.through*(z*disc(v,k,other,k?std::max(1,v.rays/2):v.rays)));}
        {
            const P side=(std::abs(flat.y)<.9?P{0,1,0}:P{1,0,0}).cross(flat).unit(),over=flat.cross(side);double j1,j2;turns(v,v.cellOf(d),j1,j2);
            Gathered sky_;sky_.seen=1;sky_.toward=flat*(2/3.);if(store&&!own&&!hall){later|=1u<<i;const double q[3]={p.x,p.y,p.z},m[3]={flat.x,flat.y,flat.z};for(int c=0;c<3;++c)at[c][i]=float(q[c]),up[c][i]=float(m[c]);away_[i]=float(t);}else if(packet88.started&&!own&&!hall&&!boat&&!aboard.boat&&!(skyShare_>0)&&!(openSky<1)){
                packet88.offer(d);
                requests88[i]={d,p,flat,s.rough<.3};
                pending88|=1u<<i;
            }else if(v.open){
                if(packet88.started)packet88.finish();
                sky_=own&&bodySmooth()?evenedBody(v,d,p,flat):evened(v,d,p,flat);static const bool both_=[]{const char* q=std::getenv("PERI_CIV_THINSKY");return !(q&&*q=='0');}();if(both_&&skyShare_>0){const Gathered o_=evened(v,d,skyAt_,skySide_);const double a_=1-skyShare_,b_=skyShare_;for(int q=0;q<2;++q){sky_.up[q]=sky_.up[q]*a_+o_.up[q]*b_;sky_.down[q]=sky_.down[q]*a_+o_.down[q]*b_;sky_.back[q]=sky_.back[q]*a_+o_.back[q]*b_;}sky_.seen=sky_.seen*a_+o_.seen*b_;sky_.around=sky_.around*a_+o_.around*b_;sky_.aroundLand=sky_.aroundLand*a_+o_.aroundLand*b_;sky_.toward=sky_.toward*a_+o_.toward*b_;}
                if(packet88.started)packet88.pending->begin(v);
            }
            if(openSky<1){sky_.seen*=openSky;for(int q=0;q<2;++q){sky_.up[q]*=q?1:openSky;sky_.down[q]*=q?1:openSky;sky_.back[q]=sky_.back[q]*openSky;}sky_.around=sky_.around*openSky;sky_.aroundLand=sky_.aroundLand*openSky;}
            out.mirror[i]=float(sky_.seen);
            // Smooth things show the real street, not only the sky. Duller ones keep the mean over the half space.
            if(s.rough<.3){
                P away=(d-n*(2*n.dot(d))).unit();if(away.dot(flat)<.01)away=(away+flat*(.01-away.dot(flat))).unit();P sky{0,0,0},suns[2]{{0,0,0},{0,0,0}};
                out.mirror[i]=look(v,j1,j2,from,away,v.reach,r.pixel[i],0,sky,suns,nullptr,nullptr,std::max(2,glassSpread()))?1.f:0.f;      /* fixed directions for every smooth mirror: one per pixel drew a grid of 4 x 4 */put(out.mirrorAround,sky);for(int k=0;k<2;++k)put(out.mirrorLit[k],suns[k]);
            }
            // At night the mirror also shows what shines by itself and what stands under lamps. Wet stone does so up to a much duller finish, less and less.
            if(const double most=onWay&&paved.water>0?.62:.3;s.rough<most&&dark(v)&&number_("PERI_CIV_NIGHT",1)){
                const P l=mirroredNight(v,from,d,n,flat,s.colour,s.metal,std::max(.02,double(s.rough)),r.pixel[i],t)*std::min(1.,(most-s.rough)/(most>.5?.14:.05));out.glow[0][i]+=float(l.x);out.glow[1][i]+=float(l.y);out.glow[2][i]+=float(l.z);}
            // Bare metal has no matt light and the renderer gives it none from lamps: a dull sheet under a lamp was black. Its broad sheen, where the mirror above ends.
            if(s.metal>.05&&s.rough>.25&&!v.forms->burns().empty()&&dark(v)&&number_("PERI_CIV_NIGHT",1)){
                const P l=glossOf(v,from,d,n,flat,s.colour,s.rough)*(s.metal*std::min(1.,(s.rough-.25)/.05));out.glow[0][i]+=float(l.x);out.glow[1][i]+=float(l.y);out.glow[2][i]+=float(l.z);}
            if((own&&form.pane)||glassT>0){
                if(glassT>0){form.paneT=glassT;form.paneN=glassN;}P g=form.paneN;if(g.dot(d)>0)g=g*-1.;const P at=v.eye+d*form.paneT+g*.004;P none{0,0,0},no[2]{{0,0,0},{0,0,0}};
                out.pane[i]=1;out.paneT[i]=float(form.paneT);put(out.paneN,v.at.outside(g));
                out.paneMain[i]=g.dot(v.sun[0])>0?disc(v,0,at,v.rays):0.f;out.paneSecond[i]=g.dot(v.sun[1])>0?disc(v,1,at,std::max(1,v.rays/2)):0.f;
                out.paneMirror[i]=look(v,j1,j2,at,(d-g*(2*g.dot(d))).unit(),v.reach,r.pixel[i],0,none,no,nullptr,nullptr,glassMirror()>0?glassSpread():1)?1.f:0.f;const bool walls_=glassMirror()>0;put(out.paneAround,walls_?none:P{0,0,0});for(int k=0;k<2;++k)put(out.paneLit[k],walls_?no[k]:P{0,0,0});       // a wall mirrored in this glass stays black for now
            }
            out.sky[i]=float(sky_.seen);
            {const double u=sky_.up[1],l=sky_.down[1],both=u+l>0?(sky_.up[0]+sky_.down[0])/(u+l):sky_.seen;      // no ray that way: the joint opening
                out.skySeen[i]=float(u>0?sky_.up[0]/u:both);out.landSeen[i]=float(l>0?sky_.down[0]/l:both);}
#ifdef CIV_HITS_TOWARD
            put(out.toward,v.at.outside(sky_.toward));
#endif
            if(thin){                                               // sky on the other face of a cloth
                const P other=p-flat*(veil.thick+.004);if(aboard.boat){int free=0;for(int j=0;j<16;++j){const double b=2.399963*j+.4,r=std::sqrt((j+.5)/16),z=std::sqrt(1-r*r);free+=!blocked(v,other,flat*-z+side*(r*std::cos(b))+over*(r*std::sin(b)),40);}      /* the same for every pixel */
                put(out.beyond,veil.r.through*(free/16.));}
                else{thin8|=1u<<i;thinO[i]=other;thinF[i]=flat;thinS[i]=side;thinU[i]=over;thinC[i]=veil.r.through;}
            }
            if(boat&&aboard.outer){                                // The rays round a wall know the town, not the river: what lies open below a hull counted as sunlit ground, so planks grew brighter towards the water. Water sends back a third of that, and mirrors more only where it is seen flat
                constexpr double dark_=.3;const double below=.5*(1-flat.y);out.landSeen[i]*=float(dark_);out.sky[i]*=float(1-(1-dark_)*below);
                const P back_=d-n*(2*n.dot(d));if(back_.y<0){const double m_=1+std::max(-1.,back_.y),m2_=m_*m_;out.mirror[i]*=float(dark_+(1-dark_)*(.02+.98*m2_*m2_*m_));}
            }
            put(out.around,sky_.around);put(out.aroundLand,sky_.aroundLand);for(int k=0;k<2;++k)put(out.bounce[k],sky_.back[k]);}
        all|=1u<<i;
    }
    if constexpr(emissionOnly)return all;
    if(packet88.started){
        packet88.finish();
        Gathered answers[most];
        static thread_local Neighbourhood group;
        bool complete=group.solve(v,pending88,requests88,answers);
        for(unsigned bits=pending88;bits;bits&=bits-1){
            const int i=__builtin_ctz(bits);
            const auto& q=requests88[i];
            const Gathered sky_=complete?answers[i]:evened(v,q.direction,q.at,q.normal,true);
            if(!q.mirror)out.mirror[i]=float(sky_.seen);
            const auto put=[&](float (&to)[3][most],P q){to[0][i]=float(q.x);to[1][i]=float(q.y);to[2][i]=float(q.z);};
            out.sky[i]=float(sky_.seen);
            {const double u=sky_.up[1],l=sky_.down[1],both=u+l>0?(sky_.up[0]+sky_.down[0])/(u+l):sky_.seen;      // no ray that way: the joint opening
                out.skySeen[i]=float(u>0?sky_.up[0]/u:both);out.landSeen[i]=float(l>0?sky_.down[0]/l:both);}
#ifdef CIV_HITS_TOWARD
            put(out.toward,v.at.outside(sky_.toward));
#endif
            put(out.around,sky_.around);put(out.aroundLand,sky_.aroundLand);for(int k=0;k<2;++k)put(out.bounce[k],sky_.back[k]);
        }
    }
    stellarPacket.resolve(out);
    if(thin8){int free[most]{};clothOpen(v,thin8,thinO,thinF,thinS,thinU,free);for(int i=0;i<lanes;++i)if(thin8>>i&1){const P q=thinC[i]*(free[i]/16.);out.beyond[0][i]=float(q.x);out.beyond[1][i]=float(q.y);out.beyond[2][i]=float(q.z);}}
    if(later){
        alignas(64) float sky[most]{},round[3][most]{},back[2][3][most]{};const float *P_[3]={at[0],at[1],at[2]},*N_[3]={up[0],up[1],up[2]};float *A[3]={round[0],round[1],round[2]},*B[2][3]={{back[0][0],back[0][1],back[0][2]},{back[1][0],back[1][1],back[1][2]}};
#ifdef CIV_HITS_TOWARD
        alignas(64) float open_[3][most]{};float* T[3]={open_[0],open_[1],open_[2]};peri::civ::SkyBake::read(*store,P_,N_,away_,lanes,later,sky,A,B,T);
        for(int i=0;i<lanes;++i)if(later>>i&1){const P q=v.at.outside({open_[0][i],open_[1][i],open_[2][i]});out.toward[0][i]=float(q.x);out.toward[1][i]=float(q.y);out.toward[2][i]=float(q.z);}
#else
        peri::civ::SkyBake::read(*store,P_,N_,away_,lanes,later,sky,A,B);
#endif
        for(int i=0;i<lanes;++i)if(later>>i&1){out.sky[i]=out.skySeen[i]=out.landSeen[i]=sky[i];if(!(out.rough[i]<.3f))out.mirror[i]=sky[i];for(int c=0;c<3;++c){out.around[c][i]=round[c][i];for(int k=0;k<2;++k)out.bounce[k][c][i]=back[k][c][i];}}
    }
    return all;
}
unsigned trace(const View& v,const Rays& r,int lanes,Hits& out){
    return traceSurface<false>(v,r,lanes,out);
}
unsigned traceEmission(const View& v,const Rays& r,int lanes,Hits& out){
    return traceSurface<true>(v,r,lanes,out);
}
int veils(const View& v,const Rays& r,int lanes,Veil out[veilsMost]){
    int used=0;if(v.forms->empty()&&!civ::slim::on())return 0;
    for(int i=0;i<lanes;++i){
        if(!(r.far[i]>.05f))continue;const P d=v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]});FormVeil all[veilsMost];int n=0;const double far=std::min(double(r.far[i]),longest());
        if(!(v.kept&&v.kept->moving->clear(v.forms,v.eye,d,far,r.pixel[i])))
        v.forms->walk<true>(v.eye,d,.02,far,[&](const Posed& q){
            const P a=q.into(v.eye-q.at),b=q.into(d);FormVeil one[veilsMost];if(!q.near(a,b,.02,far))return false;
            const int m=q.form->veils(a,b,.02,far,r.pixel[i],one,veilsMost);
            for(int j=0;j<m;++j){one[j].flat=q.back(one[j].flat);int at=n<veilsMost?n++:veilsMost-1;if(at==veilsMost-1&&n==veilsMost&&all[at].share>0&&all[at].t<=one[j].t)continue;      // more than fit: the farthest goes
                while(at>0&&all[at-1].t>one[j].t){all[at]=all[at-1];--at;}all[at]=one[j];}
            return false;
        });
        if(civ::slim::on()){
            const ThinKept* k=nullptr;for(unsigned j=1;j<=128&&!k;++j){const ThinKept& c=thinKept[(thinNext-j)%128];if(c.of==&v&&c.d.x==d.x&&c.d.y==d.y&&c.d.z==d.z)k=&c;}
            civ::slim::Sheet_ one;if(k)one=k->far;else{civ::slim::List q;thinList(v,d,r.pixel[i],far,q);one=civ::slim::sheet(q,0,far,r.pixel[i]);}
            if(one.share>.004&&one.t<far){FormVeil f;f.t=one.t;f.share=one.share;f.flat=one.n;f.colour=one.colour;f.rough=.8;f.metal=0;P m=f.flat;if(m.dot(d)>0)m=m*-1.;f.glow=thinLamps(v,v.eye+d*f.t,m,f.colour);
                int at=n<veilsMost?n++:veilsMost-1;while(at>0&&all[at-1].t>f.t){all[at]=all[at-1];--at;}all[at]=f;}
        }
        for(int k=0;k<n;++k){
            const FormVeil& f=all[n-1-k];if(k>=used){for(int j=0;j<most;++j){out[k].share[j]=out[k].metal[j]=out[k].main[j]=out[k].second[j]=0;out[k].t[j]=100;out[k].rough[j]=1;out[k].height[j]=7790;for(int c=0;c<3;++c)out[k].flat[c][j]=c==1,out[k].colour[c][j]=out[k].glow[c][j]=0;}used=k+1;}
            P m=f.flat;if(m.dot(d)>0)m=m*-1.;const P w=v.at.outside(m),p=v.eye+d*f.t,from=p+m*.004;const double cs[3]={f.colour.x,f.colour.y,f.colour.z},g[3]={f.glow.x,f.glow.y,f.glow.z},ws[3]={w.x,w.y,w.z};
            out[k].t[i]=float(f.t);out[k].share[i]=float(f.share);out[k].rough[i]=float(f.rough);out[k].metal[i]=float(f.metal);out[k].height[i]=float(p.y+v.at.zero);for(int c=0;c<3;++c)out[k].flat[c][i]=float(ws[c]),out[k].colour[c][i]=float(cs[c]),out[k].glow[c][i]=float(g[c]);
            const double foot_=f.t*r.pixel[i];out[k].main[i]=m.dot(v.sun[0])>0?thinDisc(v,0,from,foot_,v.gone(0),[&]{return disc(v,0,from,1);}):0.f;out[k].second[i]=m.dot(v.sun[1])>0?thinDisc(v,1,from,foot_,v.gone(1),[&]{return disc(v,1,from,1);}):0.f;
        }
    }
    return used;
}
void shadow(const View& v,const Rays& r,int lanes,unsigned which,float a[],float b[]){
    float* to[2]={a,b};
    for(int i=0;i<lanes;++i){
        a[i]=b[i]=1;if(!(which>>i&1)||!(r.far[i]>0)||r.far[i]>1e9f||v.reach<2*r.far[i]*r.pixel[i])continue;      // the whole city under two pixels
        const P p=v.eye+v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]})*double(r.far[i])+P{0,.02+2e-7*r.far[i]+.5*r.far[i]*r.pixel[i],0};
        for(int k=0;k<2;++k)if(v.sun[k].y>-.05)to[k][i]=thinDisc(v,k,p,r.far[i]*r.pixel[i],false,[&]{return discLand(v,k,p,k?std::max(1,v.rays/2):v.rays);});
        if(!v.at.kinds.empty()&&(a[i]<1||b[i]<1)){                  // land just under an unpaved way shows through its edge: it is as bright as the way above it
            Found g;g.t=1.2;if(v.at.trace(p+P{0,1.2,0},{0,-1,0},1e-3,g)&&g.what)if(const Place::Paved* w=v.at.ground(g.what);w&&w->kind){
                const P q=p+P{0,1.2-g.t+.006,0};for(int k=0;k<2;++k)if(v.sun[k].y>-.05)to[k][i]=discLand(v,k,q,k?std::max(1,v.rays/2):v.rays);}
        }
    }
}
bool touch(const double a[3],const double b[3],double far,double& t,double normal[3],bool& holds){
    const Place& p=place();const P d=p.inside(P{b[0],b[1],b[2]});Found h;h.t=far;
    if(!solid(p,p.inside(P{a[0],a[1],a[2]}-p.origin),d,1e-3,h,false))return false;
    P n=h.n;if(n.dot(d)>0)n=n*-1.;const P w=p.outside(n);t=h.t;normal[0]=w.x;normal[1]=w.y;normal[2]=w.z;holds=false;
    for(int m:{Lime,Sand,Rock,Ashlar,Granite,Ochre,Rose,Pale,Sage,Brick,Concrete,White,Plaster,Earth,Clay,Bone,Tuff,Cast,Sinter,Timber})holds|=h.mat==m;
    return true;
}
unsigned blocked(const Probe& q,int count){
    const Place& p=place();unsigned bits=0;
    for(int i=0;i<count;++i){Found h;h.t=q.far[i];if(solid(p,{q.o[0][i],q.o[1][i],q.o[2][i]},{q.d[0][i],q.d[1][i],q.d[2][i]},1e-3,h,true))bits|=1u<<i;}
    return bits;
}
unsigned nearest(const Probe& q,int count,float t[],float normal[3][most],int material[]){
    const Place& p=place();unsigned bits=0;
    for(int i=0;i<count;++i){
        const P d{q.d[0][i],q.d[1][i],q.d[2][i]};Found h;h.t=q.far[i];if(!solid(p,{q.o[0][i],q.o[1][i],q.o[2][i]},d,1e-3,h,false))continue;
        const P n=h.n.dot(d)>0?h.n*-1.:h.n;bits|=1u<<i;t[i]=float(h.t);normal[0][i]=float(n.x);normal[1][i]=float(n.y);normal[2][i]=float(n.z);material[i]=h.mat;
    }
    return bits;
}
float openTo(const View& v,const double a[3],const double b[3]){const P o{a[0],a[1],a[2]},e=P{b[0],b[1],b[2]}-o;const double far=e.size();if(far<.002)return 1;Found h;h.t=far;return v.at.trace(o,e*(1/far),1e-3,h,true)?0.f:1.f;}
int emitterBounds(const View& v,void* context,void(*const& visit)(void*,const double*)){
    const auto& crowd=v.forms->lender?*v.forms->lender:*v.forms;
    const auto& active=crowd.light;
    const auto& fixed=v.at.lamps;
    const auto& hulls=v.at.shapeOfLamp;
    if(fixed.size()!=hulls.size()||crowd.bulbs>active.size())return 0;
    size_t i=0;
    // The enabled set is emitted in place order, including timed
    // changes to the shops. Any other list uses its ordinary bounds.
    for(size_t j=0;j<crowd.bulbs;++j){
        const auto& l=active[j];
        while(i<fixed.size()&&(fixed[i].at[0]!=l.at[0]||fixed[i].at[1]!=l.at[1]||fixed[i].at[2]!=l.at[2]))++i;
        if(i==fixed.size())return int(j);
        const auto& h=hulls[i++];
        const double a[13]={double(l.at[0])+h.dx[0],double(l.at[1])+h.dx[1],double(l.at[2])+h.dx[2],
                            h.u[0],h.u[1],h.u[2],h.v[0],h.v[1],h.v[2],h.w[0],h.w[1],h.w[2],double(h.kind)};
        visit(context,a);
    }
    return int(crowd.bulbs);
}
int lamps(const View& v,const LampSpot*& first){first=v.forms->burns().data();return int(v.forms->burns().size());}
#define CIV_POINT_DUSK 1
#include "civ-points-draw.hpp"
bool air(const View& v,const Rays& r,int lanes,float add[3][most]){
#ifdef CIV_GLOW
    bool any=false;if(!v.shine||v.shine->empty())return false;
    for(int i=0;i<lanes;++i){const P d=v.at.inside({r.d[0][i],r.d[1][i],r.d[2][i]});const P sum=v.shine->light(d,r.far[i],r.pixel[i]);
        add[0][i]=float(sum.x);add[1][i]=float(sum.y);add[2][i]=float(sum.z);any|=sum.x+sum.y+sum.z>0;}
    return any;
#else
    return false;
#endif
}
Chart chart(const View& v){
    Chart c{{v.eye.x,v.eye.y,v.eye.z}};const P* axis[3]={&v.at.east,&v.at.up,&v.at.north};float* to[3]={c.east,c.up,c.north};for(int k=0;k<3;++k){to[k][0]=float(axis[k]->x);to[k][1]=float(axis[k]->y);to[k][2]=float(axis[k]->z);}return c;
}
unsigned blocked(const View& v,const Probe& q,int count){
    unsigned bits=0;for(int i=0;i<count;++i)if(q.far[i]>.002f&&blocked(v,P{q.o[0][i],q.o[1][i],q.o[2][i]},P{q.d[0][i],q.d[1][i],q.d[2][i]},double(q.far[i])))bits|=1u<<i;return bits;
}
void shaded(const View& v,const Probe& q,float radius,int count,float hidden[]){
    static const double clear=number("PERI_CIV_CLEAR",0)*.01;      // a test only: what stands within so many cm of a lamp throws no shadow
    for(int i=0;i<count;++i){
        hidden[i]=0;if(!(q.far[i]>.002f))continue;
        const P o{q.o[0][i],q.o[1][i],q.o[2][i]},d{q.d[0][i],q.d[1][i],q.d[2][i]},a=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit(),b=d.cross(a);const double far=q.far[i];
        const auto shut=[&](double r,double turn){const P to=d*far+a*(r*std::cos(turn))+b*(r*std::sin(turn));const double l=to.size();return l>clear&&blocked(v,o,to*(1/l),l-clear);};
        int n=0;for(int j=0;j<6;++j)n+=shut(radius*.95,1.0471976*j+.3);const bool middle=shut(0,0);      // rim and middle first: most points see all of it or nothing
        if((n==0&&!middle)||(n==6&&middle)){hidden[i]=middle;continue;}
        n=0;for(int j=0;j<32;++j)n+=shut(radius*std::sqrt((j+.5)/32),2.399963*j);hidden[i]=n/32.f;
    }
}
// PERI_CIV_LAMPRAY=0: every ray through the whole tree, as before. PERI_CIV_LAMPTEST=1: both ways for every lamp, counts any difference (slow).
struct LampTest {std::atomic<long long> asked{0},wrong{0},hint{0};~LampTest(){if(asked)std::fprintf(stderr,"LAMPTEST: %lld lamps asked both ways, %lld answers differ, %lld settled by the remembered body\n",asked.load(),wrong.load(),hint.load());}};
static LampTest lampTest;
#ifdef CIV_LAMPCOUNT
#define LAMP_COUNTS(X) X(calls)X(rays)X(packets)X(open)X(closed)X(shutRays)X(noted)X(house)X(boxes)X(trees)X(found)X(single)X(singleHit)X(discs)
struct LampCount {
#define X(n) std::atomic<long long> n{0};
    LAMP_COUNTS(X)
#undef X
    ~LampCount(){if(!calls)return;std::fprintf(stderr,"LAMPCOUNT:");
#define X(n) std::fprintf(stderr," " #n " %lld",n.load());
    LAMP_COUNTS(X)
#undef X
    std::fprintf(stderr,"\n");}};
static LampCount lampCount;
struct LampKinds {std::mutex gate;std::map<std::string,std::array<long long,2>> all;~LampKinds(){for(const auto& q:all)std::fprintf(stderr,"LAMPKIND: %s asked %lld hit %lld\n",q.first.c_str(),q.second[0],q.second[1]);}};
static LampKinds lampKinds;
struct LampKindsHere {std::unordered_map<const std::type_info*,std::array<long long,2>> all;~LampKindsHere(){std::lock_guard<std::mutex> hold(lampKinds.gate);for(const auto& q:all){auto& to=lampKinds.all[q.first->name()];to[0]+=q.second[0];to[1]+=q.second[1];}}};
static void lampKind(const Form* f,bool hit){static thread_local LampKindsHere here;auto& q=here.all[&typeid(*f)];++q[0];q[1]+=hit;}
#define LAMPKIND(f,s) lampKind(f,s)
#define LAMPCOUNT(n,k) lampCount.n.fetch_add(k,std::memory_order_relaxed)
#else
#define LAMPCOUNT(n,k) ((void)0)
#define LAMPKIND(f,s) ((void)0)
#endif
#include "civ-lampone.hpp"
void lampShade(const View& v,const Probe& q,float radius,int count,const float live[],int lamp,float hidden[]){
    static const bool fast=number("PERI_CIV_LAMPRAY",0)!=0&&number("PERI_CIV_CLEAR",0)==0,test=number("PERI_CIV_LAMPTEST",0)!=0;
    const auto old=[&](float* to){Probe w=q,s=q;bool full=false;for(int i=0;i<count;++i){if(live[i]>.75f){w.far[i]=0;full=true;}else{s.far[i]=0;if(!(live[i]>0))w.far[i]=0;}}
        if(full)shaded(v,s,radius,count,to);else for(int i=0;i<count;++i)to[i]=0;const unsigned bits=blocked(v,w,count);for(int i=0;i<count;++i)if(w.far[i]>0)to[i]=bits>>i&1;};
    if(!fast){old(hidden);return;}
    struct Turn {double c[6],s[6],C[32],S[32],R[32];Turn(){for(int j=0;j<6;++j)c[j]=std::cos(1.0471976*j+.3),s[j]=std::sin(1.0471976*j+.3);for(int j=0;j<32;++j)C[j]=std::cos(2.399963*j),S[j]=std::sin(2.399963*j),R[j]=std::sqrt((j+.5)/32);}};
    static const Turn turn;const auto& f=v.at.kit.lib.f;auto& note=lampray::memory().of(&f,std::max(0,lamp));if(note.lamp!=lamp){note.lamp=lamp;note.body.what=nullptr;note.form=-1;}
    const auto beyond=[&](P o,P d,double far){                      // rock round the halls, and forms: ray by ray as before
        if(!v.at.hollows.empty()){Found g;g.t=far;if(v.at.hollows.rock(o,d,1e-3,g))return true;}
        return !v.forms->empty()&&v.forms->walk(o,d,1e-3,far,[&](const Posed& e){const P a=e.into(o-e.at),b=e.into(d);return e.near(a,b,1e-3,far)&&e.form->blocks(a,b,1e-3,far,0);});};
    // Forms may remember their last ray (the beds keep a horizon for rays close together), so they are asked in the old order: first all full discs, rim before middle, then the single rays.
#ifdef CIV_BEDFORGET
    if(test)beds::forget();
#endif
    for(int i=0;i<count;++i)hidden[i]=0;
    // 3: the moving forms are looked up once for eight rays; then each ray asks those it meets, in the order of beyond()
    constexpr int crowdMost=96;int seen[crowdMost];unsigned char asks[crowdMost];int near_=0;
    const auto rock=[&](P o,P d,double far){if(v.at.hollows.empty())return false;Found g;g.t=far;return v.at.hollows.rock(o,d,1e-3,g);};
    const auto rest=[&](int j,P o,P d,double far){if(near_<0)return beyond(o,d,far);if(rock(o,d,far))return true;for(int k=0;k<near_;++k)if(asks[k]>>j&1){const Posed& e=v.forms->all[size_t(seen[k])];if(e.form->blocks(e.into(o-e.at),e.into(d),1e-3,far,0))return true;}return false;};
    // PERI_CIV_LAMPFORM: the form that hid this lamp last is asked first, and forms made of solids answer eight rays in one go. Which rays are shut does not depend on the order.
    static const bool together=lampray::formOn();LAMPCOUNT(calls,1);
    const auto formShut=[&](const Posed& e,const lampray::Rays8& o8,const lampray::Rays8& d8,const lampray::V8& far8,unsigned want){       // e.form->solids() is there
        lampray::Rays8 a8,b8;for(int j=0;j<8;++j){const P a=e.into(P{o8.x[j],o8.y[j],o8.z[j]}-e.at),b=e.into(P{d8.x[j],d8.y[j],d8.z[j]});a8.x[j]=a.x;a8.y[j]=a.y;a8.z[j]=a.z;b8.x[j]=b.x;b8.y[j]=b.y;b8.z[j]=b.z;}
        unsigned shut=lampray::Wide::get().tree(*e.form->solids(),a8,b8,far8,want);LAMPCOUNT(trees,1);
        for(int j=0;j<8;++j)if((want&~shut)>>j&1)if(e.form->others({a8.x[j],a8.y[j],a8.z[j]},{b8.x[j],b8.y[j],b8.z[j]},1e-3,far8[j]))shut|=1u<<j;return shut;};
    const auto remembered=[&](const lampray::Rays8& o8,const lampray::Rays8& d8,const lampray::V8& far8,unsigned want){
        if(note.form<0||size_t(note.form)>=v.forms->all.size())return 0u;const Posed& e=v.forms->all[size_t(note.form)];if(!e.form->solids())return 0u;const unsigned s=formShut(e,o8,d8,far8,want);LAMPCOUNT(noted,__builtin_popcount(s));return s;};
    // All moving forms and the rock, for the rays `want`.
    const auto crowdShut=[&](const lampray::Rays8& o8,const lampray::Rays8& d8,const lampray::V8& far8,unsigned want,int first){
        unsigned shut=0;if(v.forms->empty()&&v.at.hollows.empty())return shut;const auto ray=[&](int j,P& o,P& d){o={o8.x[j],o8.y[j],o8.z[j]};d={d8.x[j],d8.y[j],d8.z[j]};};P o,d;
        const int near=lampray::crowd8(*v.forms,o8,d8,far8,want,seen,asks,crowdMost);LAMPCOUNT(boxes,near);
        if(near<0){for(int j=0;j<8;++j)if(want>>j&1){ray(j,o,d);if(beyond(o,d,far8[j]))shut|=1u<<j;}return shut;}
        for(int k=0;k<near;++k){const unsigned ask=asks[k]&want&~shut;const Posed& e=v.forms->all[size_t(seen[k])];if(!ask||!e.form->solids())continue;const unsigned s=formShut(e,o8,d8,far8,ask);if(s){shut|=s;note.form=seen[k];LAMPCOUNT(found,__builtin_popcount(s));}}
        for(int n=0;n<8;++n){const int j=(n+first)%8;if(!((want&~shut)>>j&1))continue;ray(j,o,d);bool s=rock(o,d,far8[j]);
            for(int k=0;k<near&&!s;++k)if(asks[k]>>j&1){const Posed& e=v.forms->all[size_t(seen[k])];if(!e.form->solids()){LAMPCOUNT(single,1);s=e.form->blocks(e.into(o-e.at),e.into(d),1e-3,far8[j],0);if(s)LAMPCOUNT(singleHit,1);LAMPKIND(e.form.get(),s);}}
            if(s)shut|=1u<<j;}
        return shut;};
    static const int wide=int(number("PERI_CIV_LAMPWIDE",0));           // 1: one body, all rays of a point side by side (civ-lampwide.hpp). 2: the single rays of up to eight pixels together too
    for(int pass=0;pass<2;++pass){
      if(pass&&wide>1){                                                 // all lanes with a single ray
        const auto& W=lampray::Wide::get();for(int g=0;g<count;g+=8){lampray::Rays8 o8{},d8{};lampray::V8 far8{};unsigned want=0;const int most_=std::min(8,count-g);
            for(int j=0;j<8;++j){const int i=g+(j<most_?j:0);o8.x[j]=q.o[0][i];o8.y[j]=q.o[1][i];o8.z[j]=q.o[2][i];d8.x[j]=q.d[0][i];d8.y[j]=q.d[1][i];d8.z[j]=q.d[2][i];far8[j]=q.far[i];if(j<most_&&live[i]>0&&q.far[i]>.002f&&!(live[i]>.75f))want|=1u<<j;}
            if(!want)continue;bool deeper=false;
            if(together){
                unsigned shut=remembered(o8,d8,far8,want);if(const unsigned left=want&~shut){const unsigned s=W.many(f,v.at.root,o8,d8,far8,left,note.body,deeper);if(s)note.form=-1;shut|=s;LAMPCOUNT(house,__builtin_popcount(s));}
                if(const unsigned left=want&~shut;left&&!deeper)shut|=crowdShut(o8,d8,far8,left,0);
                LAMPCOUNT(rays,__builtin_popcount(want));LAMPCOUNT(packets,1);LAMPCOUNT(open,shut==0);LAMPCOUNT(closed,shut==want);LAMPCOUNT(shutRays,__builtin_popcount(shut));
                for(int j=0;j<most_;++j)if(want>>j&1)hidden[g+j]=deeper&&!(shut>>j&1)?-1.f:float(shut>>j&1);
                continue;}
            const unsigned shut=W.many(f,v.at.root,o8,d8,far8,want,note.body,deeper);
            near_=wide>2?lampray::crowd8(*v.forms,o8,d8,far8,want&~shut,seen,asks,crowdMost):-1;
            for(int j=0;j<most_;++j)if(want>>j&1){const int i=g+j;if(deeper&&!(shut>>j&1)){hidden[i]=-1;continue;}hidden[i]=(shut>>j&1)||rest(j,{q.o[0][i],q.o[1][i],q.o[2][i]},{q.d[0][i],q.d[1][i],q.d[2][i]},double(q.far[i]));}}
        break;
      }
      for(int i=0;i<count;++i){
        if(!(live[i]>0)||!(q.far[i]>.002f)||(live[i]>.75f)==(pass==1))continue;
        const P o{q.o[0][i],q.o[1][i],q.o[2][i]},d{q.d[0][i],q.d[1][i],q.d[2][i]};const double far=q.far[i];const bool one=!(live[i]>.75f);
        lampray::Cone cone(f);P way[lampray::RAYS],a,b;const auto aim=[&](double r,double c,double s,double& l){const P to=d*far+a*(r*c)+b*(r*s);l=to.size();return to*(1/l);};
        if(one){cone.rays=1;way[0]=d;cone.far[0]=far;}      // as blocked(): the direction as it came
        else{a=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit();b=d.cross(a);cone.rays=7;cone.list=true;way[0]=aim(0,1,0,cone.far[0]);for(int j=0;j<6;++j)way[j+1]=aim(radius*.95,turn.c[j],turn.s[j],cone.far[j+1]);}
        if(wide>0&&!one){
            const auto& W=lampray::Wide::get();lampray::Rays8 rays;lampray::V8 far8;for(int j=0;j<8;++j){const int k=j<7?j:0;rays.x[j]=way[k].x;rays.y[j]=way[k].y;rays.z[j]=way[k].z;far8[j]=cone.far[k];}
            unsigned shut=0;bool known=false,over=false,deeper=false;int count_=0;W.disc(f,v.at.root,o,rays,far8,radius*1.001+1e-6,note.body,cone.found,count_,shut,known,over,deeper);if(known&&test)++lampTest.hint;
            if(deeper){hidden[i]=-1;continue;}
            const auto all8=[&](P e){lampray::Rays8 to;for(int j=0;j<8;++j)to.x[j]=e.x,to.y[j]=e.y,to.z[j]=e.z;return to;};LAMPCOUNT(discs,1);
            // One walk for the point: every form in the cone round all its rays and, of forms made of solids, every solid in that cone. All rays then ask this list. The cone holds every ray, so nothing can be missed.
            if(one::on()){hidden[i]=[&]()->float{
                static thread_local std::vector<const Solid*> solid;static thread_local std::vector<one::Near> near;bool have=false;
                const auto collect=[&]{one::gather(*v.forms,o,way[0],cone.far[0],radius*1.001+1e-6,near,solid);have=true;};
                const auto ask=[&](unsigned want,int first)->unsigned{
                    unsigned s=0;
                    for(const one::Near& g:near)if(g.solids&&g.to>g.from){
                        if(!(want&~s))return s;
                        const Posed& e=v.forms->all[size_t(g.form)];const lampray::V8 c8=lampray::same8(e.c),s8=lampray::same8(e.s);lampray::Rays8 to;to.x=rays.x*c8-rays.z*s8;to.y=rays.y;to.z=rays.x*s8+rays.z*c8;
                        const unsigned hit=W.some(solid.data()+g.from,g.to-g.from,g.o,to,far8,want&~s);s|=hit;if(hit)note.form=g.form;}
                    for(int n=0;n<8;++n){
                        const int j=(n+first)%8;if(!((want&~s)>>j&1))continue;const P d{rays.x[j],rays.y[j],rays.z[j]};bool in=rock(o,d,far8[j]);
                        for(size_t k=0;k<near.size()&&!in;++k){const one::Near& g=near[k];if(!g.rest)continue;const Posed& e=v.forms->all[size_t(g.form)];const P b=e.into(d);if(e.near(g.o,b,1e-3,far8[j]))in=g.solids?e.form->othersOf(g.rest,g.o,b,1e-3,far8[j]):e.form->blocks(g.o,b,1e-3,far8[j],0);}
                        if(in)s|=1u<<j;}
                    return s;};
                if(127&~shut)shut|=remembered(all8(o),rays,far8,127&~shut);
                if(127&~shut){collect();shut|=ask(127&~shut,1);}
                if(shut==0||shut==127)return float(shut&1);
                if(!have)collect();
                int n=0;for(int g=0;g<32;g+=8){
                    P to[8];double l[8];for(int j=0;j<8;++j){to[j]=aim(radius*turn.R[g+j],turn.C[g+j],turn.S[g+j],l[j]);rays.x[j]=to[j].x;rays.y[j]=to[j].y;rays.z[j]=to[j].z;far8[j]=l[j];}
                    if(over){for(int j=0;j<8;++j)n+=blocked(v,o,to[j],l[j]);continue;}
                    const unsigned s=W.edge(cone.found,count_,o,rays,far8);n+=__builtin_popcount(s|(s==255?0u:ask(255&~s,0)));}
                return n/32.f;}();continue;}
            if(together){if(127&~shut)shut|=crowdShut(all8(o),rays,far8,127&~shut,1);}
            else{near_=wide>2?lampray::crowd8(*v.forms,o,rays,far8,127&~shut,seen,asks,crowdMost):-1;for(int n=1;n<=7;++n){const int j=n%7;if(!(shut>>j&1)&&rest(j,o,way[j],cone.far[j]))shut|=1u<<j;}}
            if(shut==0||shut==127){hidden[i]=float(shut&1);continue;}
            int n=0;for(int g=0;g<32;g+=8){P to[8];double l[8];for(int j=0;j<8;++j){to[j]=aim(radius*turn.R[g+j],turn.C[g+j],turn.S[g+j],l[j]);rays.x[j]=to[j].x;rays.y[j]=to[j].y;rays.z[j]=to[j].z;far8[j]=l[j];}
                const unsigned s=over?0:W.edge(cone.found,count_,o,rays,far8);if(together&&!over){n+=__builtin_popcount(s|(s==255?0u:crowdShut(all8(o),rays,far8,255&~s,0)));continue;}
                near_=wide>2&&!over?lampray::crowd8(*v.forms,o,rays,far8,255&~s,seen,asks,crowdMost):-1;for(int j=0;j<8;++j)n+=over?blocked(v,o,to[j],l[j]):(s>>j&1)||rest(j,o,to[j],l[j]);}
            hidden[i]=n/32.f;continue;
        }
        if(note.body.what)for(int j=0;j<cone.rays;++j)if(lampray::hits(note.body,o,way[j],cone.far[j]))cone.shut|=1u<<j;
        const bool known=cone.shut==cone.all();if(known&&test)++lampTest.hint;
        if(!known){cone.walk(v.at.root,o,way,one?0.:radius*1.001+1e-6,0);if(cone.last.what)note.body=cone.last;}
        if(cone.deeper){hidden[i]=-1;continue;}
        for(int n=1;n<=cone.rays;++n){const int j=n%cone.rays;if(!(cone.shut>>j&1)&&beyond(o,way[j],cone.far[j]))cone.shut|=1u<<j;}
        if(one||cone.shut==0||cone.shut==cone.all()){hidden[i]=float(cone.shut&1);continue;}
        int n=0;for(int j=0;j<32;++j){double l;const P w=aim(radius*turn.R[j],turn.C[j],turn.S[j],l);bool s=false;
            if(cone.over)s=blocked(v,o,w,l);else{for(int k=0;k<cone.count&&!s;++k)s=lampray::hits(cone.found[k],o,w,l);s=s||beyond(o,w,l);}
            n+=s;}
        hidden[i]=n/32.f;
      }
    }
    bool ask=test;for(int i=0;i<count;++i)ask|=hidden[i]<0;
#ifdef CIV_BEDFORGET
    if(test)beds::forget();
#endif
    if(ask){float was[most];old(was);for(int i=0;i<count;++i){if(hidden[i]<0)hidden[i]=was[i];if(test&&live[i]>0){++lampTest.asked;if(was[i]!=hidden[i]){++lampTest.wrong;}}}}
}
static void clothOpen(const View& v,unsigned which,const P o[],const P flat[],const P side[],const P over[],int free[]){
    using namespace lampray;
    struct Ways {double z[16],a[16],b[16];Ways(){double turn[16];int by[16];for(int j=0;j<16;++j)turn[j]=std::fmod(2.399963*j+.4,6.283185307),by[j]=j;std::sort(by,by+16,[&](int x,int y){return turn[x]<turn[y];});
        for(int k=0;k<16;++k){const int j=by[k];const double b_=2.399963*j+.4,r=std::sqrt((j+.5)/16);z[k]=std::sqrt(1-r*r);a[k]=r*std::cos(b_);b[k]=r*std::sin(b_);}}};      // neighbours in turn: a lone pixel's eight rays then keep to one side
    static const Ways ways;struct Last {lampray::Body body;int form=-1;};static thread_local Last last[16];static thread_local const void* town=nullptr;
    const auto& f=v.at.kit.lib.f;const auto& W=lampray::Wide::get();if(town!=&f){for(Last& q:last)q=Last{};town=&f;}
    constexpr int crowdMost=96;int seen[crowdMost];unsigned char asks[crowdMost];int lane[most],n=0;for(int i=0;i<most;++i)if(which>>i&1)lane[n++]=i;
    for(int g=0;g<16*n;g+=8){
        const int count=std::min(8,16*n-g);Rays8 o8,d8;V8 far8=same8(40);P to[8];Last& note=last[g/n];
        for(int j=0;j<8;++j){const int q=g+(j<count?j:0),k=q/n,i=lane[q%n];to[j]=flat[i]*-ways.z[k]+side[i]*ways.a[k]+over[i]*ways.b[k];o8.x[j]=o[i].x;o8.y[j]=o[i].y;o8.z[j]=o[i].z;d8.x[j]=to[j].x;d8.y[j]=to[j].y;d8.z[j]=to[j].z;}
        const unsigned want=(1u<<count)-1;unsigned shut=0;bool deeper=false;
        const auto turned=[&](const Posed& e,Rays8& a8,Rays8& b8){for(int j=0;j<8;++j){const P a=e.into(P{o8.x[j],o8.y[j],o8.z[j]}-e.at),b=e.into(to[j]);a8.x[j]=a.x;a8.y[j]=a.y;a8.z[j]=a.z;b8.x[j]=b.x;b8.y[j]=b.y;b8.z[j]=b.z;}};
        const auto form=[&](const Posed& e,unsigned ask){Rays8 a8,b8;turned(e,a8,b8);unsigned s=W.tree(*e.form->solids(),a8,b8,far8,ask);for(int j=0;j<8;++j)if((ask&~s)>>j&1&&e.form->others({a8.x[j],a8.y[j],a8.z[j]},{b8.x[j],b8.y[j],b8.z[j]},1e-3,40))s|=1u<<j;return s;};
        if(note.form>=0&&size_t(note.form)<v.forms->all.size()){const Posed& e=v.forms->all[size_t(note.form)];if(e.form->solids())shut|=form(e,want);}      // a wrong or old memory costs time, never the answer
        if(want&~shut){const unsigned s=W.many(f,v.at.root,o8,d8,far8,want&~shut,note.body,deeper);if(s)note.form=-1;shut|=s;}
        const int near=want&~shut&&!deeper&&!v.forms->empty()?crowd8(*v.forms,o8,d8,far8,want&~shut,seen,asks,crowdMost):0;
        if(deeper||near<0){for(int j=0;j<count;++j)if(!(shut>>j&1)&&blocked(v,o[lane[(g+j)%n]],to[j],40))shut|=1u<<j;}
        else{
            if(!v.at.hollows.empty())for(int j=0;j<count;++j)if(!(shut>>j&1)){Found h;h.t=40;if(v.at.hollows.rock(o[lane[(g+j)%n]],to[j],1e-3,h))shut|=1u<<j;}
            for(int k=0;k<near;++k){const unsigned ask=asks[k]&want&~shut;const Posed& e=v.forms->all[size_t(seen[k])];if(!ask)continue;
                if(e.form->solids()){if(const unsigned s=form(e,ask)){shut|=s;note.form=seen[k];}}
                else for(int j=0;j<count;++j)if(ask>>j&1&&e.form->blocks(e.into(o[lane[(g+j)%n]]-e.at),e.into(to[j]),1e-3,40,0))shut|=1u<<j;}}
        for(int j=0;j<count;++j)free[lane[(g+j)%n]]+=!(shut>>j&1);
    }
}
bool taken(const double w[3],double radius){
    const Place& p=place();const P q=p.inside(P{w[0],w[1],w[2]}-p.origin);
    for(const Floor& f:p.floors){const double x=q.x-f.x,z=q.z-f.z;if(q.y>f.low-3&&q.y<f.high+3&&std::abs(x*f.ax+z*f.az)<f.hx+radius&&std::abs(z*f.ax-x*f.az)<f.hz+radius)return true;}
    return false;
}
}
}
