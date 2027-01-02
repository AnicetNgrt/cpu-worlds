#pragma once
// swift.hpp   The way of one ray through the tree of a town, nearest body first.
// 1. A node with one box met goes straight on; the list of what waits holds one 8-byte number per entry.
// 2. A shape is first asked without a division whether the ray SURELY misses it; only the rest goes to meet().
// 3. A common start, found by place and direction, and the last blocker of that pair (below). Callers whose rays scatter ask with root=true and begin at the top.
// Trees are told apart by a number given when they are built, never by their address: a new town can lie where the old one lay. Included by steps.hpp behind Forest.
#ifdef __AVX2__
#include <atomic>
#include <cstdint>
#include <cstring>
#include <immintrin.h>
namespace civ { namespace swift {
struct alignas(32) Ray {double o[4],d[4];};
inline P vec(const double* q){return {q[0],q[1],q[2]};}
// Three dot products with the axes of a body or copy (u, v, w one after the other in memory), each summed from left to right as P::dot does.
struct Axes {__m256d X,Y,Z;explicit Axes(const P* u){const __m256d a=_mm256_loadu_pd(&u[0].x),b=_mm256_loadu_pd(&u[1].x),c=_mm256_insertf128_pd(_mm256_castpd128_pd256(_mm_loadu_pd(&u[2].x)),_mm_load_sd(&u[2].z),1),lo=_mm256_unpacklo_pd(a,b),hi=_mm256_unpackhi_pd(a,b);
        X=_mm256_permute2f128_pd(lo,c,0x20);Y=_mm256_permute2f128_pd(hi,_mm256_permute_pd(c,5),0x20);Z=_mm256_permute2f128_pd(lo,c,0x31);}
    __m256d dot(__m256d g)const{const __m256d x=_mm256_permute4x64_pd(g,0),y=_mm256_permute4x64_pd(g,0x55),z=_mm256_permute4x64_pd(g,0xaa);return _mm256_add_pd(_mm256_add_pd(_mm256_mul_pd(x,X),_mm256_mul_pd(y,Y)),_mm256_mul_pd(z,Z));}};
// Only for bodies that lie wholly in their box: does the ray miss that box, or meet it only outside from..to, for certain? Never yes when meet() could say yes.
inline bool misses(const Solid& q,const Ray& r,double from,double to){
    const __m256d sign=_mm256_set1_pd(-0.),room=_mm256_set1_pd(1+1e-9);const Axes A(&q.u);
    const __m256d c=_mm256_insertf128_pd(_mm256_castpd128_pd256(_mm_loadu_pd(&q.c.x)),_mm_load_sd(&q.c.z),1),h=_mm256_insertf128_pd(_mm256_castpd128_pd256(_mm_loadu_pd(&q.h.x)),_mm_load_sd(&q.h.z),1);
    const __m256d p=A.dot(_mm256_sub_pd(_mm256_load_pd(r.o),c)),d=A.dot(_mm256_load_pd(r.d)),size=_mm256_andnot_pd(sign,d),side=_mm256_xor_pd(p,_mm256_and_pd(sign,d)),far=_mm256_andnot_pd(sign,p);      // side: how far ahead of the middle, along the ray
    const __m256d wide=_mm256_add_pd(_mm256_mul_pd(h,room),_mm256_add_pd(_mm256_mul_pd(far,_mm256_set1_pd(1e-9)),_mm256_set1_pd(1e-9)));
    // entry -h-side >= to*size, or exit h-side <= from*size
    const __m256d late=_mm256_cmp_pd(_mm256_sub_pd(_mm256_sub_pd(_mm256_setzero_pd(),wide),side),_mm256_mul_pd(size,_mm256_set1_pd(to*(1+1e-9))),_CMP_GT_OQ),gone=_mm256_cmp_pd(_mm256_sub_pd(wide,side),_mm256_mul_pd(size,_mm256_set1_pd(from*(1-1e-9))),_CMP_LT_OQ);
    // beside the box, seen along each axis: |p1 d2 - p2 d1| > h1 |d2| + h2 |d1|
    const auto turn=[](__m256d x){return _mm256_permute4x64_pd(x,0xc9);};const __m256d p1=turn(p),d1=turn(d),s1=turn(size),w1=turn(wide);
    const __m256d beside=_mm256_cmp_pd(_mm256_andnot_pd(sign,_mm256_sub_pd(_mm256_mul_pd(p,d1),_mm256_mul_pd(p1,d))),_mm256_add_pd(_mm256_mul_pd(wide,s1),_mm256_mul_pd(w1,size)),_CMP_GT_OQ);
    return _mm256_movemask_pd(_mm256_or_pd(_mm256_or_pd(late,gone),beside))&7;
}
// A COMMON START, found by place and direction. Rays that begin in the same cube (EDGE metres) and point into the same field of a cube map (FIELDS x FIELDS to a side) go down the same way through the upper tree: the slot of
// this pair keeps the few boxes (at most eight) that ANY ray of the pair can meet, and each ray begins there instead of at the root. Which boxes: the test of Bundle for the whole cube and the whole field, so no box is ever lost;
// bodies are asked ray by ray as before, so answers stay the same to the bit. The slot also keeps the way to the body that stopped its last yes/no ray: that one is asked first.
// A leaf holds at most four bodies. Retain the leaf and the offset
// within it in one word, so that a shadow retry can repeat its clipping.
struct Trail {int deep=0,at[6];};
struct alignas(64) Start {std::uint32_t tree;std::int32_t cube[3],field;std::uint32_t seen;std::int32_t many;Trail last;alignas(64) float side[6][8];int child[8];};
constexpr double EDGE=2;constexpr int FIELDS=8,SLOTS=1024,USES=1;      // measured with eight busy threads: more fields need four times the slots for the same gain
inline Trail& kept(){static thread_local Trail t;return t;}
static void keep(const Forest::Way* w){Trail& t=kept();int n=0;for(const Forest::Way* u=w;u;u=u->up)++n;t.deep=0;if(n>6)return;t.deep=n;for(const Forest::Way* u=w;u;u=u->up)t.at[--n]=u->now;}
static bool walk(const Forest& f,int which,const Ray& ray,double from,Found& h,bool any,unsigned key,const Forest::Way* up);
__attribute__((noinline)) static bool walk8(const Forest& f,const Part& q,const Ray& ray,double from,Found& h,bool any,unsigned key,const Forest::Way* up,const Start* begin=nullptr){
    const P o=vec(ray.o),d=vec(ray.d);const Forest::Slope slope(d);std::uint64_t st[Forest::WAITS];int n=0;bool found=false;Forest::Way me{up,&q,o,d,from};
    __m256 on[3],of[3],in[3];int near_[3],off[3];
    for(int k=0;k<3;++k){const double e=std::abs(ray.d[k])<1e-14?1e-14:ray.d[k],room=std::abs(ray.o[k])*3e-7+1e-30;const bool neg=e<0;near_[k]=neg?k+3:k;off[k]=neg?k:k+3;in[k]=_mm256_set1_ps(float(1/e));on[k]=_mm256_set1_ps(float(neg?ray.o[k]-room:ray.o[k]+room));of[k]=_mm256_set1_ps(float(neg?ray.o[k]+room:ray.o[k]-room));}
    const __m256 least=_mm256_set1_ps(float(from)*.999999f),less=_mm256_set1_ps(.9999994f),more=_mm256_set1_ps(1.0000006f);const auto high=[](double t){return float(t)*1.0000002f;};float far_=high(h.t);
    const auto pack=[](int i,float t){std::uint32_t u;std::memcpy(&u,&t,4);return std::uint64_t(u)<<32|std::uint32_t(i);};const auto when=[](std::uint64_t e){const std::uint32_t u=std::uint32_t(e>>32);float t;std::memcpy(&t,&u,4);return t;};
    const Part::Wide* const base_=q.wide.data();int at=0;if(0.f>far_)return false;
    if(begin){const auto edge=[&](int s,const __m256& from_,int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(begin->side[s]),from_),in[k]);};
        const __m256 a=_mm256_max_ps(_mm256_mul_ps(_mm256_max_ps(_mm256_max_ps(edge(near_[0],on[0],0),edge(near_[1],on[1],1)),edge(near_[2],on[2],2)),less),least),b=_mm256_min_ps(_mm256_mul_ps(_mm256_min_ps(_mm256_min_ps(edge(off[0],of[0],0),edge(off[1],of[1],1)),edge(off[2],of[2],2)),more),_mm256_set1_ps(far_));
        unsigned m=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(a,b,_CMP_LE_OQ)));if(!m)return false;alignas(32) float t[8];_mm256_store_ps(t,a);
        while(m){const int k=__builtin_ctz(m);m&=m-1;int j=n++;const float x=t[k];while(j>0&&when(st[j-1])<x){st[j]=st[j-1];--j;}st[j]=pack(begin->child[k],x);}
        at=std::int32_t(std::uint32_t(st[--n]));}
    for(;;){
        while(at>=0){
            const Part::Wide& w=base_[at];const auto edge=[&](int s,const __m256& from_,int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[s]),from_),in[k]);};
            const __m256 a=_mm256_max_ps(_mm256_mul_ps(_mm256_max_ps(_mm256_max_ps(edge(near_[0],on[0],0),edge(near_[1],on[1],1)),edge(near_[2],on[2],2)),less),least),b=_mm256_min_ps(_mm256_mul_ps(_mm256_min_ps(_mm256_min_ps(edge(off[0],of[0],0),edge(off[1],of[1],1)),edge(off[2],of[2],2)),more),_mm256_set1_ps(far_));
            unsigned m=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(a,b,_CMP_LE_OQ)));if(!m)goto next;
            const auto child=[&](int k){const int c=w.child[k];return c>=0?c:~(at*8+k);};const int k0=__builtin_ctz(m);m&=m-1;if(!m){at=child(k0);continue;}
            alignas(32) float t[8];_mm256_store_ps(t,a);const int k1=__builtin_ctz(m);m&=m-1;
            if(!m){const bool first=t[k0]<t[k1];const int x=first?k0:k1,y=first?k1:k0;st[n++]=pack(child(y),t[y]);at=child(x);continue;}
            const int low=n;st[n++]=pack(child(k0),t[k0]);m|=1u<<k1;while(m){const int k=__builtin_ctz(m);m&=m-1;int j=n++;const float x=t[k];while(j>low&&when(st[j-1])<x){st[j]=st[j-1];--j;}st[j]=pack(child(k),x);}
            at=std::int32_t(std::uint32_t(st[--n]));
        }
        {const Part::Wide& w=base_[(~at)>>3];const int slot=(~at)&7,is=~w.child[slot],first=is>>2,last=first+(is&3)+1;const double had=h.t;
        // Closest hits use the order index for ties. A boolean walk
        // uses the same slot for the path to its blocker.
        const int base=any?((~at)<(1<<29)?(~at)*4-first:-4-first):0;
        for(int i=first;i<last;++i){me.now=base+i;const int k=q.order[size_t(i)];
            if(k>=0){
                const Solid& s=q.solid[size_t(k)];double t,to=h.t;P m;if(!any){long long u;std::memcpy(&u,&to,8);++u;std::memcpy(&to,&u,8);}
                if((s.kind==Box||s.kind>=Arch)){if(misses(s,ray,from,to))continue;}else if(!Forest::passes(w,slot,o,slope,0,from,had))continue;
                if(meet(s,o,d,from,to,t,m)&&(t<h.t||any||(t==h.t&&f.wins(s,h,&me)))&&Forest::passes(w,slot,o,slope,0,from,had)){me.was=i;h.t=t;h.n=m;h.mat=s.mat;h.house=0;h.size=std::max({s.h.x,s.h.y,s.h.z});h.key=s.mat==Sheet||s.mat==Ashlar||s.mat==Lime?key:key*31u+unsigned(k);h.local=o+d*t;h.what=&s;h.ld=d;h.owner=key;h.ln=m;h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};h.hit=found=true;if(any){keep(&me);return true;}}
            }else{
                const Copy& e=q.copy[size_t(-1-k)];const double was=h.t;if(!Forest::passes(w,slot,o,slope,0,from,had))continue;Ray in_;
                {const P r=o-e.at;in_={{r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz,0},{d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz,0}};}
                if(walk(f,e.part,in_,from,h,any,(key^e.seed)*2654435761u+unsigned(-k),&me)&&h.t<=was){me.was=i;for(P& a:h.ax)a=e.u*a.x+e.v*a.y+e.w*a.z;
                    h.n=(e.u*(h.n.x/e.sx)+e.v*(h.n.y/e.sy)+e.w*(h.n.z/e.sz)).unit();if(e.dress)h.mat=dressed(e.dress,h.mat);if(e.house)h.house=e.house;found=true;if(any)return true;}
            }}
        far_=high(h.t);}
    next:
        for(;;){if(!n)return found;const std::uint64_t e=st[--n];if(when(e)>far_)continue;at=std::int32_t(std::uint32_t(e));break;}
    }
}
static bool walk(const Forest& f,int which,const Ray& ray,double from,Found& h,bool any,unsigned key,const Forest::Way* up){const Part& q=f.part[size_t(which)];if(!q.wide.empty())return walk8(f,q,ray,from,h,any,key,up);return f.trace(which,vec(ray.o),vec(ray.d),from,h,any,key,up);}
static void make(Start& s,const Part& p,int axis,bool back,int u,int v){
    s.many=0;for(int k=0;k<8;++k){for(int q=0;q<3;++q){s.side[q][k]=1e38f;s.side[q+3][k]=-1e38f;}s.child[k]=-1;}
    double o0[3],o1[3],i0[3],i1[3];for(int k=0;k<3;++k){o0[k]=s.cube[k]*EDGE;o1[k]=o0[k]+EDGE;}i0[axis]=i1[axis]=back?-1:1;
    const auto slopes=[&](int k,int n){double x=2.*n/FIELDS-1,z=2.*(n+1)/FIELDS-1;if(x>=0){x*=1-1e-9;z*=1+1e-9;i0[k]=1/z;i1[k]=x>0?1/x:1e14;}else{x*=1+1e-9;z*=1-1e-9;i1[k]=1/x;i0[k]=z<0?1/z:-1e14;}};slopes((axis+1)%3,u);slopes((axis+2)%3,v);static_assert(FIELDS%2==0);
    const Bundle B(o0,o1,i0,i1);struct One {float s[6],size;int child;} list[24],was_[24];int n=0;
    const auto put=[&](int at){const Part::Wide& w=p.wide[size_t(at)];for(unsigned m=B.ask(w,0.f,1e30f);m;m&=m-1){const int k=__builtin_ctz(m);One& x=list[n++];for(int q=0;q<6;++q)x.s[q]=w.side[q][k];const float a=x.s[3]-x.s[0],b=x.s[4]-x.s[1],c=x.s[5]-x.s[2];x.child=w.child[k]>=0?w.child[k]:~(at*8+k);x.size=w.child[k]>=0?a*b+b*c+c*a:-1.f;}};
    put(0);for(int turn=0;turn<40;++turn){int best=-1;float most=-1;for(int k=0;k<n;++k)if(list[k].child>=0&&list[k].size>most)most=list[k].size,best=k;if(best<0)break;const int old=n;std::memcpy(was_,list,sizeof(One)*size_t(n));const int next=list[best].child;list[best]=list[--n];put(next);if(n>8){n=old;std::memcpy(list,was_,sizeof(One)*size_t(n));break;}}
    for(int k=0;k<n;++k){for(int q=0;q<6;++q)s.side[q][k]=list[k].s[q];s.child[k]=list[k].child;}s.many=n;
}
static bool stops(const Forest& f,const Part* q,Ray r,double from,double far,const Trail& w){
    for(int n=0;n<w.deep;++n){
        const unsigned at=unsigned(w.at[n]);
        if(w.at[n]<0||(at>>5)>=q->wide.size())return false;
        const Part::Wide& node=q->wide[at>>5];
        const int slot=int(at>>2)&7,leaf=~node.child[slot],offset=int(at&3);
        if(leaf<0||offset>(leaf&3))return false;
        // A rounded frame can put a contact beyond its original leaf.
        // Every level of the placement must still admit this ray.
        if(!Forest::passes(node,slot,vec(r.o),Forest::Slope(vec(r.d)),0,from,far))return false;
        const int i=(leaf>>2)+offset;
        if(size_t(i)>=q->order.size())return false;
        const int k=q->order[size_t(i)];
        if(k>=0){const Solid& s=q->solid[size_t(k)];if((s.kind==Box||s.kind>=Arch)&&misses(s,r,from,far))return false;double t;P m;return meet(s,vec(r.o),vec(r.d),from,far,t,m);}
        const Copy& e=q->copy[size_t(-1-k)];const P o=vec(r.o)-e.at,d=vec(r.d);r={{o.dot(e.u)/e.sx,o.dot(e.v)/e.sy,o.dot(e.w)/e.sz,0},{d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz,0}};q=&f.part[size_t(e.part)];}
    return false;}
static bool ask(const Forest& f,int which,const P& o,const P& d,double from,Found& h,bool any,unsigned name,bool root){
    const Ray r{{o.x,o.y,o.z,0},{d.x,d.y,d.z,0}};const Part& p=f.part[size_t(which)];if(root||!p.wide[0].id||!(from>=0))return walk8(f,p,r,from,h,any,name,nullptr);
    static thread_local std::vector<Start> all(SLOTS);
    const double ax=std::abs(d.x),ay=std::abs(d.y),az=std::abs(d.z);const int a=ax>=ay?(ax>=az?0:2):(ay>=az?1:2);const double A=r.d[a],scale=.5*FIELDS/std::abs(A);const int b=a==2?0:a+1,c=a==0?2:a-1;
    const auto field=[&](double x){return std::min(FIELDS-1,std::max(0,int(x*scale+.5*FIELDS)));};const int u=field(r.d[b]),v=field(r.d[c]);const __m128i cube=_mm256_cvttpd_epi32(_mm256_floor_pd(_mm256_mul_pd(_mm256_load_pd(r.o),_mm256_set1_pd(1/EDGE))));
    alignas(16) std::int32_t g[4];_mm_store_si128(reinterpret_cast<__m128i*>(g),cube);const std::int32_t way=((a*2+(A<0))*FIELDS+u)*FIELDS+v;
    std::uint64_t key=(std::uint64_t(std::uint32_t(g[0]))*0x9e3779b97f4a7c15ull)^(std::uint64_t(std::uint32_t(g[1]))*0xc2b2ae3d27d4eb4full)^(std::uint64_t(std::uint32_t(g[2]))*0x165667b19e3779f9ull)^(std::uint64_t(std::uint32_t(way))*0xd6e8feb86659fd93ull)^std::uint64_t(which);key^=key>>32;key*=0x9e3779b97f4a7c15ull;
    Start& s=all[size_t(key>>40)%SLOTS];if(s.tree!=p.wide[0].id||s.cube[0]!=g[0]||s.cube[1]!=g[1]||s.cube[2]!=g[2]||s.field!=way){s.tree=p.wide[0].id;s.cube[0]=g[0];s.cube[1]=g[1];s.cube[2]=g[2];s.field=way;s.seen=0;s.last.deep=0;}
    if(any&&s.last.deep&&stops(f,&p,r,from,h.t,s.last)){
        h.hit=true;return true;}
    if(s.seen<=USES){if(s.seen++==USES){make(s,p,a,A<0,u,v);
        }else{const bool hit=walk8(f,p,r,from,h,any,name,nullptr);if(any&&hit)s.last=kept();return hit;}}
    if(!s.many)return false;const bool hit=walk8(f,p,r,from,h,any,name,nullptr,&s);if(any&&hit)s.last=kept();return hit;
}
inline bool trace(const Forest& f,int which,const P& o,const P& d,double from,Found& h,bool any,unsigned name,bool root){return ask(f,which,o,d,from,h,any,name,root);}
}}
#endif
