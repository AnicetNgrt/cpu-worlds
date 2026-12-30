#pragma once
// patch.hpp : ONE solved piece of ground laid once into a world, for trials (dune field, cliff wall). Nothing here repeats it. DRAFT, 25 Dec 2026.
// Include after render/simd.hpp (F, I, V, Vec of the engine). Files: makepatch.py. PERI_PATCH = files, parted by a colon.
//
// A patch has: the world it lies in, its place (metres from the middle of the world, double), the direction of its first side (turn), size, up to 4 numbers per point, a fade for each of its 4 sides.
//   kind 0 : number 0 = height in metres over the ground of the place, points along the ground (u = along the axis, v = across it, left of it)
//   kind 1 : number 0 = distance outwards in metres (to the left of the axis), points on the wall (u = along the axis, v = height over the place). For overhangs: one distance for each height.
//   the other numbers are free (loose cover, steepness, bed number ...)
// Use:   patch::Seen s; s.init(patch, eye x,y,z);            once per eye, doubles, so nothing shakes 10,000 km from the middle
//        F u,v,w; s.local(p,u,v,w);                          p = metres from the eye; w is the third direction: up (kind 0) or outwards (kind 1)
//        patch::Point q=s.read(u,v,footprint);               q.in = share of the patch 0..1 (its fades), q.n[0..3] = the numbers. Averages over the footprint, so it does not flicker from afar.
//        F d=s.distance(u,v,w,footprint,q);                  PUT YOUR OWN DISTANCE HERE for steep walls: template parameter Rule, see Plain below.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace peri::patch {
struct Head {char magic[4];int32_t body,kind,nx,ny,numbers;double place[3],axis[3];float dx,dy,fade[4],quiet,spare[7];};      // fade: metres at the sides u low, u high, v low, v high; 0 = none. quiet: metres round the patch where the caller holds its own small forms back
static_assert(sizeof(Head)==128);
struct Level {int nx=0,ny=0;size_t at=0;};
struct Field {
    Head h{};std::vector<float> all;std::vector<Level> levels;double up[3]{},side[3]{},first[3]{};      // first, side, up: right-handed frame of the place
    void load(const char* path){
        FILE* f=std::fopen(path,"rb");if(!f||std::fread(&h,sizeof h,1,f)!=1||std::string(h.magic,4)!="PCH1"){if(f)std::fclose(f);throw std::runtime_error("PERI_PATCH not readable");}
        if(h.nx<4||h.ny<4||h.nx>8192||h.ny>8192||h.numbers<1||h.numbers>4||!(h.dx>0)||!(h.dy>0)||h.kind<0||h.kind>1){std::fclose(f);throw std::runtime_error("PERI_PATCH bad head");}
        size_t n=size_t(h.nx)*h.ny*h.numbers;all.resize(n);const bool good=std::fread(all.data(),4,n,f)==n;std::fclose(f);if(!good)throw std::runtime_error("PERI_PATCH too short");
        for(float x:all)if(!std::isfinite(x))throw std::runtime_error("PERI_PATCH holds a number that is none");
        levels.push_back({h.nx,h.ny,0});
        while(levels.back().nx>7&&levels.back().ny>7&&levels.size()<8){const Level a=levels.back();Level b{(a.nx+1)/2,(a.ny+1)/2,all.size()};all.resize(b.at+size_t(b.nx)*b.ny*h.numbers);      // each level the mean of 2 x 2
            for(int j=0;j<b.ny;j++)for(int i=0;i<b.nx;i++)for(int k=0;k<h.numbers;k++){float s=0;for(int m=0;m<4;m++)s+=all[a.at+(size_t(std::min(2*j+(m>>1),a.ny-1))*a.nx+std::min(2*i+(m&1),a.nx-1))*h.numbers+k];all[b.at+(size_t(j)*b.nx+i)*h.numbers+k]=.25f*s;}
            levels.push_back(b);}
        double r=0,t=0,s=0;for(double x:h.place)r+=x*x;r=std::sqrt(r);if(!(r>1))throw std::runtime_error("PERI_PATCH has no place");
        for(int k=0;k<3;k++){up[k]=h.place[k]/r;t+=up[k]*h.axis[k];}for(int k=0;k<3;k++){first[k]=h.axis[k]-t*up[k];s+=first[k]*first[k];}s=std::sqrt(s);if(!(s>1e-9))throw std::runtime_error("PERI_PATCH axis points up");
        for(double& x:first)x/=s;for(int k=0;k<3;k++)side[k]=up[(k+1)%3]*first[(k+2)%3]-up[(k+2)%3]*first[(k+1)%3];
    }
};
struct All {std::vector<Field> list;explicit All(const char* t){std::istringstream in(t?t:"");std::string p;while(std::getline(in,p,':'))if(!p.empty()){list.emplace_back();list.back().load(p.c_str());}}};
inline const All active(std::getenv("PERI_PATCH"));
struct Point {F in=0;F n[4]={F(0.f),F(0.f),F(0.f),F(0.f)};};
// The number at once: height over the surface. Only safe on gentle ground. A steep wall brings a Rule of its own: a type with
//   static F distance(const Seen&, F u,F v,F w,F footprint,const Point&)
struct Plain;
struct Seen {
    const Field* f=nullptr;float u0=0,v0=0,w0=0;V a,b,c;
    bool init(const Field& q,double x,double y,double z,double reach=60000.){      // false: too far away to be of any use
        f=nullptr;const double d[3]={x-q.h.place[0],y-q.h.place[1],z-q.h.place[2]};double s=0,u=0,v=0,w=0;for(int k=0;k<3;k++)s+=d[k]*d[k];if(s>reach*reach)return false;
        const double *B=q.h.kind?q.up:q.side,*C=q.h.kind?q.side:q.up;for(int k=0;k<3;k++){u+=d[k]*q.first[k];v+=d[k]*B[k];w+=d[k]*C[k];}
        const auto vec=[](const double* p){return V(F(float(p[0])),F(float(p[1])),F(float(p[2])));};a=vec(q.first);b=vec(B);c=vec(C);
        u0=float(u+.5*q.h.nx*q.h.dx);v0=float(q.h.kind?v:v+.5*q.h.ny*q.h.dy);w0=float(w);f=&q;return true;      // u, v count from the corner of the patch; kind 0 lies with its middle on the place, kind 1 stands on it
    }
    void local(V p,F& u,F& v,F& w)const{u=dot(a,p)+u0;v=dot(b,p)+v0;w=dot(c,p)+w0;}
    F share(F u,F v)const{const Head& h=f->h;const auto one=[](F d,float fade){return ease(sat(d*(1.f/std::max(fade,.01f))));};
        return one(u,h.fade[0])*one(h.nx*h.dx-u,h.fade[1])*one(v,h.fade[2])*one(h.ny*h.dy-v,h.fade[3]);}
    F away(F u,F v)const{const F x=absF(u-.5f*f->h.nx*f->h.dx)-.5f*f->h.nx*f->h.dx,y=absF(v-.5f*f->h.ny*f->h.dy)-.5f*f->h.ny*f->h.dy;return sqrtF(sq(hi(x,0.f))+sq(hi(y,0.f)));}      // metres to the patch, 0 inside
    static F gather(const float* p,I at){
#ifdef __AVX512F__
        return F(_mm512_i32gather_ps(at,p,4));
#else
        return F(_mm512_i32gather_ps(p,at,4));
#endif
    }
    Point read(F u,F v,F footprint)const{
        Point o;o.in=share(u,v);if(!any(o.in>0.f))return o;const Head& h=f->h;const int last=int(f->levels.size())-1;
        for(int l=0;l<=last;l++){
            const float m=float(1<<l),cell=std::max(h.dx,h.dy)*m;const auto from=[&](int k,float z){return k==0?F(1.f):k>last?F(0.f):smooth(.35f*z,.75f*z,footprint);};
            const F part=from(l,cell)-from(l+1,2.f*cell);if(!any(part>0.f))continue;const Level& q=f->levels[size_t(l)];
            const F x=u*(1.f/(h.dx*m))-.5f,y=v*(1.f/(h.dy*m))-.5f,i=floorF(x+.5f),j=floorF(y+.5f),s=x-i,t=y-j;
            const F wx[3]={.5f*sq(.5f-s),.75f-s*s,.5f*sq(.5f+s)},wy[3]={.5f*sq(.5f-t),.75f-t*t,.5f*sq(.5f+t)};      // smooth in value and slope from cell to cell
            for(int b=-1;b<=1;b++)for(int a=-1;a<=1;a++){
                const I at=muli(addi(muli(toI(lo(hi(j+float(b),0.f),float(q.ny-1))),q.nx),toI(lo(hi(i+float(a),0.f),float(q.nx-1)))),h.numbers);const F w=part*wx[a+1]*wy[b+1];
                for(int k=0;k<h.numbers;k++)o.n[k]=o.n[k]+w*gather(f->all.data()+q.at+k,at);}
        }
        return o;
    }
    template<class Rule=Plain> F distance(F u,F v,F w,F footprint,const Point& q)const{return Rule::distance(*this,u,v,w,footprint,q);}
};
struct Plain {static F distance(const Seen&,F,F,F w,F,const Point& q){return w-q.n[0];}};
} // namespace peri::patch
