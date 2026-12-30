#pragma once
// Light that comes back from rock to rock, worked out once for a baked rock. The rock stands still, so what a patch receives by way of other patches depends only on where the suns are.
// Two tables. Near: every patch of half a metre and each of six ways it can face, with its colour and one point from which the sun is looked for.
// Far: what comes back by way of other patches, over a metre: the sky's share, and the share of a sun in each of 81 directions.
// Used only by rays that gather light (never by what the eye sees): such a ray looks for the first wall and its sun as before and takes the rest from here.
#include "carved/brick.hpp"
#include <memory>
namespace carved {
constexpr int RINGS=5,ROUND=16,SUNS=RINGS*ROUND+1;constexpr double RING[RINGS]={4,14,28,45,66},PATCH=.5,WIDE=1;
struct Near {uint32_t key,far;uint8_t colour[3],at[3];int8_t n[3];uint8_t spare[3];};      // at, n: one point of the patch, in 1/255 of its size, and which way it faces there
struct Far {float scale;uint8_t sky[3],tint[3],sun[SUNS],spare[5];};
static_assert(sizeof(Near)==20&&sizeof(Far)==96);
struct FarHead {char magic[8];uint64_t rock;uint32_t slots,used,bounces,fars;};
constexpr char FARMAGIC[8]={'C','A','R','V','L','T','0','3'};
inline V3 sunWay(int i){if(i==SUNS-1)return {0,1,0};const double e=RING[i/ROUND]*M_PI/180,a=(i%ROUND)*2*M_PI/ROUND;return {std::cos(e)*std::sin(a),std::sin(e),std::cos(e)*std::cos(a)};}
// which of the 25 a direction lies between, and how much of each
inline void between(V3 d,int (&at)[4],double (&w)[4]){const double e=std::asin(std::clamp(d.y,-1.,1.))*180/M_PI;double a=std::atan2(d.x,d.z)*ROUND/(2*M_PI);if(a<0)a+=ROUND;const int i=int(a)%ROUND,j=(i+1)%ROUND;const double f=a-std::floor(a);int r=0;double g=0;
    if(e>RING[RINGS-1]){r=RINGS-1;g=(e-RING[r])/(90-RING[r]);}else if(e>RING[0]){while(e>RING[r+1])++r;g=(e-RING[r])/(RING[r+1]-RING[r]);}
    const bool top=r==RINGS-1;at[0]=r*ROUND+i;at[1]=r*ROUND+j;at[2]=top?SUNS-1:at[0]+ROUND;at[3]=top?SUNS-1:at[1]+ROUND;w[0]=(1-f)*(1-g);w[1]=f*(1-g);w[2]=(1-f)*g;w[3]=f*g;}
inline uint32_t farKey(const Pack& p,V3 q,V3 n,double patch=PATCH){const V3 a=q-p.lo;const int per=int(ROOT/patch);int c[3];for(int k=0;k<3;++k){c[k]=int(std::floor(a[k]/patch));if(c[k]<0||c[k]>=p.head.n[k]*per)return ~0u;}const double x=std::abs(n.x),y=std::abs(n.y),z=std::abs(n.z);const int side=x>y&&x>z?(n.x>0?0:1):y>z?(n.y>0?2:3):(n.z>0?4:5);
    return uint32_t(((uint64_t(c[1])*uint64_t(p.head.n[2]*per)+uint64_t(c[2]))*uint64_t(p.head.n[0]*per)+uint64_t(c[0]))*6+uint64_t(side));}
inline uint64_t farRock(const Pack& p){uint64_t h=1469598103934665603ull;const auto eat=[&](const void* d,size_t n){const auto* b=static_cast<const uint8_t*>(d);for(size_t i=0;i<n;++i)h=(h^b[i])*1099511628211ull;};eat(&p.head,sizeof p.head);eat(p.grid,size_t(p.head.n[0])*size_t(p.head.n[1])*size_t(p.head.n[2])*4);return h^p.bytes;}
inline uint32_t farSlot(uint32_t key,uint32_t slots){uint32_t a=key*0x9e3779b1u;a^=a>>15;return uint32_t(uint64_t(a)*slots>>32);}
struct FarLight {
    void* map=nullptr;size_t bytes=0;FarHead head{};const Near* near=nullptr;const Far* far=nullptr;
    FarLight(const std::string& name,const Pack& p){const int f=::open(name.c_str(),O_RDONLY|O_CLOEXEC);struct stat st{};if(f<0||::fstat(f,&st)||size_t(st.st_size)<sizeof head)throw std::runtime_error("light of the carved rock not readable: "+name);bytes=size_t(st.st_size);map=::mmap(nullptr,bytes,PROT_READ,MAP_SHARED,f,0);::close(f);if(map==MAP_FAILED)throw std::runtime_error("light of the carved rock cannot be mapped: "+name);
        std::memcpy(&head,map,sizeof head);if(std::memcmp(head.magic,FARMAGIC,8)||bytes!=sizeof head+size_t(head.slots)*sizeof(Near)+size_t(head.fars)*sizeof(Far))throw std::runtime_error("light of the carved rock has another form: "+name);if(head.rock!=farRock(p))throw std::runtime_error("light belongs to another rock: "+name);near=reinterpret_cast<const Near*>(static_cast<const char*>(map)+sizeof head);far=reinterpret_cast<const Far*>(near+head.slots);}
    FarLight(const FarLight&)=delete;FarLight& operator=(const FarLight&)=delete;~FarLight(){if(map&&map!=MAP_FAILED)::munmap(map,bytes);}
    const Near* find(uint32_t key)const{if(key==~0u)return nullptr;for(uint32_t i=farSlot(key,head.slots);;i=i+1==head.slots?0:i+1){if(near[i].key==key)return near+i;if(near[i].key==~0u)return nullptr;}}
};
// the middle of a patch's cell, from its key
inline V3 farCorner(const Pack& p,uint32_t key){const uint64_t c=key/6,nx=uint64_t(p.head.n[0]*int(ROOT/PATCH)),nz=uint64_t(p.head.n[2]*int(ROOT/PATCH));return p.lo+V3{double(c%nx)*PATCH,double(c/nx/nz)*PATCH,double(c/nx%nz)*PATCH};}
// The patch to read for a point: one up to 0.45 m aside, by chance but from the place alone (no player, no thread), so on average one patch runs over into the next.
// Only a patch of the same surface counts: it faces nearly the same way and its own point lies in the plane of this one. So nothing comes round an edge, off another step or through a wall; else the point keeps its own patch.
inline const Near* blended(const FarLight& g,const Pack& p,V3 q,V3 n,bool guard=true){
    uint64_t w[3];std::memcpy(w,&q.x,8);std::memcpy(w+1,&q.y,8);std::memcpy(w+2,&q.z,8);uint64_t h=(w[0]*0x9e3779b97f4a7c15ull)^(w[1]*0xc2b2ae3d27d4eb4full)^(w[2]*0x165667b19e3779f9ull);h^=h>>29;h*=0xbf58476d1ce4e5b9ull;h^=h>>32;
    const auto side=[&](int k){return (double((h>>k)&0xffff)/65535-.5)*.9;};const uint32_t own=farKey(p,q,n);V3 s{side(0),side(16),side(32)};s=s-n*(s.x*n.x+s.y*n.y+s.z*n.z);const uint32_t key=farKey(p,q+s,n);
    if(key!=own)if(const Near* f=g.find(key)){if(!guard)return f;const V3 c=farCorner(p,key),d=V3{c.x+f->at[0]*(PATCH/255),c.y+f->at[1]*(PATCH/255),c.z+f->at[2]*(PATCH/255)}-q;const double off=d.x*n.x+d.y*n.y+d.z*n.z,same=(f->n[0]*n.x+f->n[1]*n.y+f->n[2]*n.z)/127.;if(std::abs(off)<.16&&same>.8)return f;}
    return g.find(own);}
// The same without chance: the four patches around a point on its own surface, each by its share (bilinear), so the light runs over evenly and no pixel differs from its neighbour by luck. The same guard as above; a patch that fails it gives its share to the others.
struct Four {const Near* f[4];double w[4];int n=0;};
inline void around(const FarLight& g,const Pack& p,V3 q,V3 n,Four& out,bool guard=true){
    out.n=0;const double ax=std::abs(n.x),ay=std::abs(n.y),az=std::abs(n.z);const int side=ax>ay&&ax>az?0:ay>az?1:2,u=side==0?1:0,v=side==2?1:2;const V3 a=q-p.lo;const double nn[3]={n.x,n.y,n.z};
    const double cu=a[u]/PATCH-.5,cv=a[v]/PATCH-.5,fu=cu-std::floor(cu),fv=cv-std::floor(cv);const uint32_t own=farKey(p,q,n);double sum=0;
    for(int k=0;k<4;++k){const int i=k&1,j=k>>1;const double w=(i?fu:1-fu)*(j?fv:1-fv);if(w<.004)continue;const double du=(std::floor(cu)+i+.5)*PATCH-a[u],dv=(std::floor(cv)+j+.5)*PATCH-a[v];double s[3];s[u]=du;s[v]=dv;s[side]=-(du*nn[u]+dv*nn[v])/nn[side];const V3 at=q+V3{s[0],s[1],s[2]};
        const uint32_t key=farKey(p,at,n);const Near* f=g.find(key);if(!f)continue;if(key!=own&&guard){const V3 c=farCorner(p,key),d=V3{c.x+f->at[0]*(PATCH/255),c.y+f->at[1]*(PATCH/255),c.z+f->at[2]*(PATCH/255)}-q;const double off=d.x*n.x+d.y*n.y+d.z*n.z,same=(f->n[0]*n.x+f->n[1]*n.y+f->n[2]*n.z)/127.;if(std::abs(off)>=.16||same<=.8)continue;}
        out.f[out.n]=f;out.w[out.n++]=w;sum+=w;}
    if(!out.n){if(const Near* f=g.find(own)){out.f[0]=f;out.w[0]=1;out.n=1;}return;}
    for(int k=0;k<out.n;++k)out.w[k]/=sum;}
inline double unroot(uint8_t v){const double a=v*(1/255.);return a*a;}
}
