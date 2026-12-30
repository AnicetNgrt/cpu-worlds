#pragma once
// The stored average of a town: a sparse grid of cells made beforehand from the town's own drawing (far-store-bake.cpp), read by FarOne when a pixel covers more ground than a cell.
// No sunlight in it: how much of a ray a cell stops along each axis; how much surface looks each of 18 ways; and, apart for what looks up and what stands upright, its colour, how open its sky is and how free the way to a sun in each of 13 directions; and the light the town gives off by itself at night.
// Every level halves the one below, so a town costs what is seen of it, however many there are. The file is mapped, never copied; the same bytes everywhere.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
namespace peri::farstore {
constexpr int suns=13,faces=18;
struct Cell {uint8_t stop[3],face[faces],paint[2][3],open[2],sun[2][suns],pad;uint16_t own[3];};      // face: area by the way it looks, largest = 255; [2]: looking up, upright; paint as square roots; sun: free share
static_assert(sizeof(Cell)==62);
struct Brick {uint64_t have[8];uint32_t first,pad;};      // 8 x 8 x 8 cells; `have`: which of them are in the file, in order from `first`
struct Level {float cell;int32_t bricks[3];uint64_t index,brick,cells,count;};      // index: one uint32 per brick position, 0: empty, else number+1
struct Head {char mark[8];char key[72];double origin[3],low[3];float axis[3][3];int32_t body,levels;float half,finest;Level level[16];};      // origin: the city's (0,0,0) in metres from the middle of its world; axis: east, up, north; low: corner of every level's grid, city metres
inline const std::array<std::array<float,3>,suns>& sunWays(){
    static const auto w=[]{std::array<std::array<float,3>,suns> a{};a[0]={0,1,0};for(int k=0;k<12;++k){const bool high=k<4;const double e=(high?50:15)*M_PI/180,t=high?M_PI/4+k*M_PI/2:(k-4)*M_PI/4;a[size_t(k+1)]={float(std::cos(e)*std::cos(t)),float(std::sin(e)),float(std::cos(e)*std::sin(t))};}return a;}();return w;}
// The ways a surface can look: up, eight slopes of 45 degrees, eight walls, down.
inline const std::array<std::array<float,3>,faces>& faceWays(){
    static const auto w=[]{std::array<std::array<float,3>,faces> a{};a[0]={0,1,0};a[17]={0,-1,0};for(int k=0;k<8;++k){const double t=k*M_PI/4,r=std::sqrt(.5);a[size_t(1+k)]={float(r*std::cos(t)),float(r),float(r*std::sin(t))};a[size_t(9+k)]={float(std::cos(t)),0,float(std::sin(t))};}return a;}();return w;}
inline int upright(int f){return f>8;}
inline int faceOf(float x,float y,float z){int best=0;float top=-2;for(int f=0;f<faces;++f){const auto& w=faceWays()[size_t(f)];const float c=x*w[0]+y*w[1]+z*w[2];if(c>top)top=c,best=f;}return best;}
// Cosine towards a direction, as the mean over the normals that share a way (22 degrees around it).
inline float facing(int f,const float (&to)[3]){const auto& w=faceWays()[size_t(f)];const float c=to[0]*w[0]+to[1]*w[1]+to[2]*w[2];if(f==0||f==17)return std::max(0.f,c);constexpr float s=.38f;return .97f*(c>=s?c:c<=-s?0.f:(c+s)*(c+s)/(4*s));}
inline uint16_t half(float v){if(!(v>6e-8f))return 0;v=std::min(v,65000.f);int e;const float m=std::frexp(v,&e);e+=14;if(e<=0)return uint16_t(std::lround(std::ldexp(v,24)));const int f=int(std::lround((m*2-1)*1024));return uint16_t((e<<10)+f);}
inline float whole(uint16_t h){const int e=h>>10,f=h&1023;return e?std::ldexp(1+f/1024.f,e-15):std::ldexp(float(f),-24);}
struct File {
    const char* at=nullptr;size_t size=0;const Head* head=nullptr;
    ~File(){if(at)::munmap(const_cast<char*>(at),size);}
    static std::shared_ptr<const File> open(const std::string& name){
        const int f=::open(name.c_str(),O_RDONLY);if(f<0)return nullptr;struct stat s;auto q=std::make_shared<File>();if(::fstat(f,&s)==0&&size_t(s.st_size)>sizeof(Head)){void* m=::mmap(nullptr,size_t(s.st_size),PROT_READ,MAP_SHARED,f,0);if(m!=MAP_FAILED){q->at=static_cast<const char*>(m);q->size=size_t(s.st_size);}}::close(f);
        if(!q->at)return nullptr;q->head=reinterpret_cast<const Head*>(q->at);const Head& h=*q->head;if(std::memcmp(h.mark,"PERIFAR3",8)||h.levels<1||h.levels>16)return nullptr;
        for(int i=0;i<h.levels;++i)if(h.level[i].cells+h.level[i].count*sizeof(Cell)>q->size)return nullptr;return q;}
    const Cell* cell(int l,int x,int y,int z)const{
        const Level& v=head->level[l];const int bx=x>>3,by=y>>3,bz=z>>3;if(x<0||y<0||z<0||bx>=v.bricks[0]||by>=v.bricks[1]||bz>=v.bricks[2])return nullptr;
        const uint32_t n=reinterpret_cast<const uint32_t*>(at+v.index)[(size_t(by)*size_t(v.bricks[2])+size_t(bz))*size_t(v.bricks[0])+size_t(bx)];if(!n)return nullptr;
        const Brick& b=reinterpret_cast<const Brick*>(at+v.brick)[n-1];const int i=(x&7)|(y&7)<<3|(z&7)<<6,w=i>>6;const uint64_t bit=1ull<<(i&63);if(!(b.have[w]&bit))return nullptr;
        uint32_t k=b.first;for(int j=0;j<w;++j)k+=uint32_t(__builtin_popcountll(b.have[j]));k+=uint32_t(__builtin_popcountll(b.have[w]&(bit-1)));return reinterpret_cast<const Cell*>(at+v.cells)+k;}
    bool empty(int l,int bx,int by,int bz)const{const Level& v=head->level[l];return bx<0||by<0||bz<0||bx>=v.bricks[0]||by>=v.bricks[1]||bz>=v.bricks[2]||!reinterpret_cast<const uint32_t*>(at+v.index)[(size_t(by)*size_t(v.bricks[2])+size_t(bz))*size_t(v.bricks[0])+size_t(bx)];}
};
// What one picture needs to know once per town: the light that falls on each of the six facings, in the city's axes.
struct Lit {float sky[6][3]{},beam[2][3]{},sun[2][3]{},open[2][suns]{},own=0,bounce=.5f,turned[2][faces]{},over[faces][3]{};      // open: how much each stored direction counts for a sun
    void aim(int k,const float (&to)[3]){float sum=0;for(int j=0;j<suns;++j){const auto& w=sunWays()[size_t(j)];const float c=std::max(0.f,w[0]*to[0]+w[1]*std::max(to[1],.05f)+w[2]*to[2]);const float q=c*c*c*c;open[k][j]=q*q*q;sum+=open[k][j];sun[k][0]=to[0];sun[k][1]=to[1];sun[k][2]=to[2];}for(float& q:open[k])q/=std::max(sum,1e-9f);}
    void ready(){for(int f=0;f<faces;++f){const auto& n=faceWays()[size_t(f)];for(int k=0;k<2;++k)turned[k][f]=facing(f,sun[k]);for(int j=0;j<3;++j){over[f][j]=0;for(int a=0;a<3;++a)over[f][j]+=n[size_t(a)]*n[size_t(a)]*sky[2*a+(n[size_t(a)]<0)][j];}}}      // after sky and both suns are set
};
struct Seen {float colour[3]{},cover=0,far=0;};
// One cell as it looks along a ray; `see`: what each way of looking shows of itself to it.
inline void shade(const Cell& c,const Lit& l,const float (&see)[faces],float (&to)[3]){
    for(int k=0;k<3;++k)to[k]=whole(c.own[k])*l.own;
    float free_[2][2],sum=0,light[2][3]={},part[2]={};for(int g=0;g<2;++g)for(int q=0;q<2;++q){free_[g][q]=0;for(int j=0;j<suns;++j)free_[g][q]+=l.open[q][j]*c.sun[g][j];free_[g][q]*=1/255.f;}
    const float open_[2]={c.open[0]*(1/255.f),c.open[1]*(1/255.f)};
    for(int round=0;round<2&&!(sum>0);++round)for(int f=0;f<faces;++f)if(c.face[f]){const float w=c.face[f]*(round?1.f:see[f]);if(!(w>0))continue;const int g=upright(f);sum+=w;part[g]+=w;for(int k=0;k<3;++k)light[g][k]+=w*(l.over[f][k]*open_[g]+l.beam[0][k]*l.turned[0][f]*free_[g][0]+l.beam[1][k]*l.turned[1][f]*free_[g][1]);}
    if(!(sum>0))return;for(int g=0;g<2;++g)if(part[g]>0)for(int k=0;k<3;++k){const float p=c.paint[g][k]*(1/255.f);to[k]+=p*p*light[g][k]/sum*(1+(1-open_[g])*p*p*l.bounce);}      // where no sky shows, the walls around do, lit much like this one
}
// One ray through one level: o in the city's metres, d of length 1; stops at `far`.
inline Seen ray(const File& f,int level,const double (&o)[3],const float (&d)[3],double far,const Lit& l){
    Seen s;const Head& h=*f.head;const Level& v=h.level[level];const double c=v.cell;double t0=0,t1=1e30;double p[3];float see[faces];{const float back[3]={-d[0],-d[1],-d[2]};for(int f_=0;f_<faces;++f_)see[f_]=facing(f_,back);}
    for(int k=0;k<3;++k){const double lo=h.low[k],hi=lo+c*8*v.bricks[k];if(std::abs(d[k])<1e-9){if(o[k]<lo||o[k]>hi)return s;continue;}double a=(lo-o[k])/d[k],b=(hi-o[k])/d[k];if(a>b)std::swap(a,b);t0=std::max(t0,a);t1=std::min(t1,b);}
    const double stop_=std::min(t1,far);if(!(stop_>t0))return s;const double from=t0;      // the land ends the ray, but the cell it lies in counts whole: so its share was measured
    int i[3],step[3];double next[3],by[3];
    for(int k=0;k<3;++k){p[k]=(o[k]+d[k]*t0-h.low[k])/c;i[k]=std::clamp(int(std::floor(p[k])),0,v.bricks[k]*8-1);step[k]=d[k]<0?-1:1;by[k]=std::abs(d[k])<1e-9?1e30:c/std::abs(d[k]);next[k]=std::abs(d[k])<1e-9?1e30:from+((d[k]<0?p[k]-i[k]:i[k]+1-p[k]))*by[k];}
    float left=1;double t=t0,deep=0;for(int n=0;n<4096&&t<stop_;++n){
        const int a=next[0]<next[1]?(next[0]<next[2]?0:2):(next[1]<next[2]?1:2);const double e=std::min(next[a],t1);
        if(f.empty(level,i[0]>>3,i[1]>>3,i[2]>>3)){      // a whole brick of air: to its far side at once
            double out=1e30;for(int k=0;k<3;++k)if(by[k]<1e29){const int rest=step[k]>0?7-(i[k]&7):i[k]&7;out=std::min(out,next[k]+rest*by[k]);}
            out=std::max(out,e);t=out;for(int k=0;k<3;++k)while(next[k]<=out){next[k]+=by[k];i[k]+=step[k];}continue;}
        if(const Cell* q=f.cell(level,i[0],i[1],i[2])){
            float thick=0;for(int k=0;k<3;++k)thick+=d[k]*d[k]*(q->stop[k]>=255?60.f:-std::log1p(-q->stop[k]*(1/255.f)));
            const float stop=1-std::exp(-thick*float((e-t)/c));if(stop>0){float w[3];shade(*q,l,see,w);const float g=left*stop;for(int k=0;k<3;++k)s.colour[k]+=w[k]*g;deep+=double(g)*(t+e)*.5;left-=g;if(left<.004f)break;}}
        t=e;next[a]+=by[a];i[a]+=step[a];}
    s.cover=1-left;if(s.cover>.99f){for(float& q:s.colour)q/=s.cover;deep/=s.cover;s.cover=1;s.far=float(deep);}else s.far=float(deep/std::max(s.cover,1e-6f));return s;
}
}
