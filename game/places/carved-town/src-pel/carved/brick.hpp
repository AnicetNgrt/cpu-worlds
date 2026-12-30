#pragma once
// Solid rock as a distance field in nested bricks. One file, mapped read only, shared by all processes.
// A grid of blocks of 4 m; a block is empty, or a brick of 8x8x8 cells, or eight children of half the size. Cells are 50, 25, 12.5 or 6.25 cm:
// finer where the maker asked for it, never by the distance to an eye. Positive in air, negative in rock.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#if defined(__AVX2__)
#include <immintrin.h>
#endif
#include <stdexcept>
#include <string>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>
namespace carved {
struct V3 {double x=0,y=0,z=0;
    V3 operator+(V3 b)const{return {x+b.x,y+b.y,z+b.z};}V3 operator-(V3 b)const{return {x-b.x,y-b.y,z-b.z};}V3 operator*(double k)const{return {x*k,y*k,z*k};}
    double dot(V3 b)const{return x*b.x+y*b.y+z*b.z;}double size()const{return std::sqrt(dot(*this));}V3 unit()const{return *this*(1/std::max(1e-18,size()));}
    double& operator[](int i){return i==0?x:i==1?y:z;}double operator[](int i)const{return i==0?x:i==1?y:z;}};
constexpr double ROOT=4;constexpr int EDGE=9,CELLS=8,LEVELS=4,MARKS=4;
struct Brick {int16_t d[EDGE*EDGE*EDGE];uint8_t mark[27*MARKS];};              // mark: cut by hand, soot, water, wash; 3x3x3 samples
struct Layer {float y,hard,rgb[3],pad;};                                       // from height y upwards, in the bed's own height
// What people did to one opening or room, kept as its true outline, so that paint and soot have sharp edges at any distance. kind: 1 pointed, 2 a room (else an opening in a wall)
struct Sign {float x,y,z,s,c,half,spring,top,z0,z1,frame,wash,soot,dado;int32_t house,kind;};
struct Head {char magic[8];uint32_t version,layers,children,bricks;double lo[3];int32_t n[3],spare;double dip[2],fold[4];};
// The border to the land. Outside the inner part the engine's land stays, and our rock lies on it as a skin a hand or two thick that grows clearer outwards, until only the land is seen.
// 0 at the outer face of the box, 1 where the inner part begins. Below there is no such border: the rock goes down into the ground.
constexpr double SIDE=28,BACK=18,TOP=16,FRONT=20;      // FRONT: where the wall juts out through the front of the box
inline double rim(V3 p,V3 lo,V3 hi){return std::min({(p.x-lo.x)/SIDE,(hi.x-p.x)/SIDE,(hi.z-p.z)/BACK,(p.z-lo.z)/FRONT,(hi.y-p.y)/TOP});}
constexpr char MAGIC[8]={'C','A','R','V','E','D','0','1'};
// a reference: upper two bits 0 empty (rest: distance in cm + 2^29), 1 children, 2 brick
inline uint32_t empty(double d){return uint32_t(std::clamp(d*100,-5e8,5e8)+(1<<29));}
inline double emptyD(uint32_t r){return (double(r&0x3fffffffu)-(1<<29))*.01;}
#ifdef STEPS
inline unsigned long long steps[2][3];      // nearest, yes or no: all steps, bricks entered, empty blocks entered
#endif
struct Pack {
    Head head{};const Layer* layer=nullptr;const Sign* sign=nullptr;const uint32_t* grid=nullptr;const uint32_t* child=nullptr;const Brick* brick=nullptr;V3 lo,hi;void* map=nullptr;size_t bytes=0;
    Pack()=default;Pack(const Pack&)=delete;Pack& operator=(const Pack&)=delete;
    explicit Pack(const std::string& name){
        const int f=::open(name.c_str(),O_RDONLY|O_CLOEXEC);struct stat st{};if(f<0||::fstat(f,&st)||size_t(st.st_size)<sizeof(Head))throw std::runtime_error("carved rock not readable: "+name);
        bytes=size_t(st.st_size);map=::mmap(nullptr,bytes,PROT_READ,MAP_SHARED,f,0);::close(f);if(map==MAP_FAILED)throw std::runtime_error("carved rock cannot be mapped: "+name);
        std::memcpy(&head,map,sizeof head);const size_t cells=size_t(head.n[0])*size_t(head.n[1])*size_t(head.n[2]);
        if(std::memcmp(head.magic,MAGIC,8)||head.version!=2||bytes!=sizeof(Head)+head.layers*sizeof(Layer)+size_t(head.spare)*sizeof(Sign)+(cells+size_t(head.children)*8)*4+size_t(head.bricks)*sizeof(Brick))throw std::runtime_error("carved rock has another form: "+name);
        const char* p=static_cast<const char*>(map)+sizeof(Head);layer=reinterpret_cast<const Layer*>(p);p+=head.layers*sizeof(Layer);sign=reinterpret_cast<const Sign*>(p);p+=size_t(head.spare)*sizeof(Sign);grid=reinterpret_cast<const uint32_t*>(p);p+=cells*4;child=reinterpret_cast<const uint32_t*>(p);p+=size_t(head.children)*32;brick=reinterpret_cast<const Brick*>(p);
        lo={head.lo[0],head.lo[1],head.lo[2]};hi=lo+V3{head.n[0]*ROOT,head.n[1]*ROOT,head.n[2]*ROOT};
    }
    ~Pack(){if(map&&map!=MAP_FAILED)::munmap(map,bytes);}
    struct Spot {uint32_t ref;V3 lo;double size;};
    [[gnu::always_inline]] inline Spot find(V3 p)const{                                          // p in metres of the pack; clamped to its box
        V3 q=p-lo;int c[3];for(int k=0;k<3;++k)c[k]=std::clamp(int(std::floor(q[k]/ROOT)),0,head.n[k]-1);
        uint32_t r=grid[(size_t(c[1])*size_t(head.n[2])+size_t(c[2]))*size_t(head.n[0])+size_t(c[0])];V3 at=lo+V3{c[0]*ROOT,c[1]*ROOT,c[2]*ROOT};double s=ROOT;
        while(r>>30==1){s*=.5;int o=0;for(int k=0;k<3;++k)if(p[k]>=at[k]+s){o|=1<<k;at[k]+=s;}r=child[size_t(r&0x3fffffffu)*8+size_t(o)];}
        return {r,at,s};
    }
    static double scale(double size){return size/CELLS*6/32767;}
    [[gnu::always_inline]] inline double value(const Spot& s,V3 p)const{
        if(s.ref>>30!=2)return emptyD(s.ref);const Brick& b=brick[s.ref&0x3fffffffu];const double k=CELLS/s.size;double u=std::clamp((p.x-s.lo.x)*k,0.,8.),v=std::clamp((p.y-s.lo.y)*k,0.,8.),w=std::clamp((p.z-s.lo.z)*k,0.,8.);
        const int i=std::min(7,int(u)),j=std::min(7,int(v)),l=std::min(7,int(w));u-=i;v-=j;w-=l;const int16_t* q=b.d+(l*EDGE+j)*EDGE+i;
#if defined(__AVX2__)
        {       // the eight corners at once
            int32_t c0,c1,c2,c3;std::memcpy(&c0,q,4);std::memcpy(&c1,q+EDGE,4);std::memcpy(&c2,q+EDGE*EDGE,4);std::memcpy(&c3,q+EDGE*EDGE+EDGE,4);
            const __m256 e=_mm256_cvtepi32_ps(_mm256_cvtepi16_epi32(_mm_setr_epi32(c0,c1,c2,c3)));const __m128 lo4=_mm256_castps256_ps128(e),hi4=_mm256_extractf128_ps(e,1),z=_mm_add_ps(lo4,_mm_mul_ps(_mm_sub_ps(hi4,lo4),_mm_set1_ps(float(w))));
            const float fv=float(v),fu=float(u);const __m128 y=_mm_add_ps(z,_mm_mul_ps(_mm_sub_ps(_mm_movehl_ps(z,z),z),_mm_set1_ps(fv)));const float l0=_mm_cvtss_f32(y),l1=_mm_cvtss_f32(_mm_shuffle_ps(y,y,1));return double(l0+(l1-l0)*fu)*scale(s.size);
        }
#endif
        const auto row=[&](const int16_t* a){return a[0]+(a[1]-a[0])*u;};const double a=row(q)+(row(q+EDGE)-row(q))*v,c=row(q+EDGE*EDGE)+(row(q+EDGE*EDGE+EDGE)-row(q+EDGE*EDGE))*v;return (a+(c-a)*w)*scale(s.size);
    }
    double at(V3 p)const{return value(find(p),p);}
    void marks(V3 p,double* m)const{
        const Spot s=find(p);for(int k=0;k<MARKS;++k)m[k]=0;if(s.ref>>30!=2)return;const Brick& b=brick[s.ref&0x3fffffffu];const double k=2/s.size;double u=std::clamp((p.x-s.lo.x)*k,0.,2.),v=std::clamp((p.y-s.lo.y)*k,0.,2.),w=std::clamp((p.z-s.lo.z)*k,0.,2.);
        const int i=std::min(1,int(u)),j=std::min(1,int(v)),l=std::min(1,int(w));u-=i;v-=j;w-=l;for(int a=0;a<8;++a){const double g=((a&1)?u:1-u)*((a&2)?v:1-v)*((a&4)?w:1-w);const uint8_t* q=b.mark+(((l+(a>>2))*3+(j+(a>>1&1)))*3+(i+(a&1)))*MARKS;for(int n=0;n<MARKS;++n)m[n]+=g*q[n]*(1/255.);}
    }
    // Slope of the field over a width e: the smooth normal, outwards.
    static bool inside(const Spot& q,V3 p){return p.x>=q.lo.x&&p.y>=q.lo.y&&p.z>=q.lo.z&&p.x<q.lo.x+q.size&&p.y<q.lo.y+q.size&&p.z<q.lo.z+q.size;}
    double by(const Spot& q,V3 p)const{return inside(q,p)?value(q,p):at(p);}          // most points asked together lie in one brick
    V3 normal(V3 p,double e)const{const Spot q=find(p);return V3{by(q,p+V3{e,0,0})-by(q,p-V3{e,0,0}),by(q,p+V3{0,e,0})-by(q,p-V3{0,e,0}),by(q,p+V3{0,0,e})-by(q,p-V3{0,0,e})}.unit();}
    // First way from air into rock with from < t < far. entry: the ray met rock on the pack's outer face, face = axis+1.
    // any: only whether rock stands in the way, not where. Two programs of the same text, so each keeps only its own questions and a profile tells them apart.
    bool trace(V3 o,V3 d,double from,double far,double pixel,double& t,double& cell,int& face,bool any=false)const{return any?march<true>(o,d,from,far,pixel,t,cell,face):march<false>(o,d,from,far,pixel,t,cell,face);}
    template<bool any> [[gnu::noinline]] bool march(V3 o,V3 d,double from,double far,double pixel,double& t,double& cell,int& face)const{
        double a=from,out_=1e30;int in=0;for(int k=0;k<3;++k){if(std::abs(d[k])<1e-12){if(o[k]<lo[k]||o[k]>hi[k])return false;continue;}double u=(lo[k]-o[k])/d[k],v=(hi[k]-o[k])/d[k];if(u>v)std::swap(u,v);if(u>a){a=u;in=d[k]>0?-(k+1):k+1;}out_=std::min(out_,v);}
        const double b=std::min(far,out_);if(!(a<b))return false;
        const V3 inv{std::abs(d.x)>1e-12?1/d.x:0,std::abs(d.y)>1e-12?1/d.y:0,std::abs(d.z)>1e-12?1/d.z:0};const double fine=pixel>.1?.01:2e-5;      // rays that only gather light: 1 cm is enough
        double s=a+1e-5,was=s,held=1e-3;bool air=false,held_=false;Spot q{};V3 top;face=0;
        // The nearest rock is looked for up to the first step beyond `far`, and then compared with `far`: whoever asks further finds the same rock at the same place.
        for(int n=0;n<2000&&(any?s<b:s<out_&&was<b);++n){
            const V3 p=o+d*s;
#ifdef STEPS
            ++steps[any?1:0][0];
#endif
            if(!(held_&&p.x>=q.lo.x&&p.y>=q.lo.y&&p.z>=q.lo.z&&p.x<top.x&&p.y<top.y&&p.z<top.z)){q=find(p);held_=q.ref>>30==2;
#ifdef STEPS
            ++steps[any?1:0][held_?1:2];
#endif
            if(held_)top=q.lo+V3{q.size,q.size,q.size};}      // steps inside one brick need no new search
            if(!held_){
                double out=1e30;if(inv.x!=0)out=((inv.x>0?q.lo.x+q.size:q.lo.x)-p.x)*inv.x;if(inv.y!=0)out=std::min(out,((inv.y>0?q.lo.y+q.size:q.lo.y)-p.y)*inv.y);if(inv.z!=0)out=std::min(out,((inv.z>0?q.lo.z+q.size:q.lo.z)-p.z)*inv.z);out=std::max(out,0.)+1e-5;
                const double v=emptyD(q.ref);if(v<0){if(!air&&in){t=a;cell=q.size/CELLS;face=in;return true;}if(air){t=s;cell=q.size/CELLS;return t<b;}was=s;s+=out;continue;}      // a start inside rock looks on until it comes out
                air=true;was=s;held=v;const V3 c=q.lo+V3{q.size/2,q.size/2,q.size/2};s+=std::max(out,v-(p-c).size());continue;
            }
            cell=q.size/CELLS;const double v=value(q,p);
            if(v<=0){if(!air){if(in){t=a;face=in;return true;}was=s;s+=std::max(.25*cell,-v);continue;}
                if(any){t=s;return true;}
                // the crossing between the last point in air and the first in rock: straight line between both values, halved when one end sticks
                double x=was,y=s,p0=std::max(held,1e-9),p1=std::min(v,-1e-9);int side=0;for(int k=0;k<9&&y-x>fine;++k){const double m=std::clamp(x+(y-x)*p0/(p0-p1),x+.02*(y-x),y-.02*(y-x)),w=by(q,o+d*m);if(w>0){x=m;p0=w;if(side==1)p1*=.5;side=1;if(w<1e-5)break;}else{y=m;p1=std::min(w,-1e-9);if(side==2)p0*=.5;side=2;if(w>-1e-5)break;}}t=pixel>.1?x:y;return t<b;}
            air=true;in=0;was=s;held=v;s+=any?std::max({v*1.35,.35*cell,.15*s*pixel}):std::max({v*.92,.03*cell,.15*s*pixel});
        }
        return false;
    }
};
}
