#include <cstddef>
#include <cstdint>
#include <cassert>
#include <array>
#pragma once
#include <algorithm>
#include <atomic>
#include <thread>
#ifdef __AVX2__
#include <immintrin.h>
#endif
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <map>
#include <cstdio>
// Scale in steps. Sizes tied to people are fixed in metres and only their number grows with a body:
//   railing, step, door 1 m / storey, window, car 4 m / hall, tree, shuttle 20 m / district 100 m / gate 200 m and up.
// Each step stands visibly inside the next. Repeated things are parts, placed as copies, up to five levels deep.
#include "sure.hpp"
#include "bodies.hpp"
#include "skin.hpp"
#include "slim.hpp"
namespace civ {
struct Copy {int part=0;P at,u,v,w;double sx=1,sy=1,sz=1;unsigned seed=0;int dress=0;unsigned house=0,name=0;};       // name: as in Solid, 0 = from its place in the part; dress: set of materials, civ.hpp Copy::variant
// One stored house, many faces: the same walls in another material. 1 gorge stone, 2 ochre, 3 rose, 4 pale, 5 sage plaster, 6 brick; for the late town 7 brick, 8 concrete, 9 glazed tile.
// 100+i: a house of set i. 160+i: what stands under it, in the stone or brick of its ground floor. 98, 99: inside a house only, a thing on the ground floor or on a later storey.
struct WallSet {int low,wall,up;};
inline constexpr WallSet wallSets[]={
    {Granite,White,White},{Granite,Ochre,Timber},{Granite,Granite,Brick},{Ashlar,Ashlar,White},{Granite,Rose,Rose},{Brick,Brick,Timber},          // old town: lime over brick, bare stone, brick; timber or brick where somebody built on top
    {Granite,Earth,Earth},{Ashlar,Pale,Plate},{Granite,Sage,Timber},{Clay,Clay,White},{Ashlar,White,Brick},{Granite,Pale,Pale},
    {Concrete,Concrete,Plate},{Concrete,Brick,Brick},{Concrete,White,Timber},{Lime,Lime,Concrete},{Brick,Concrete,Plate},{Concrete,Pale,Brick},{Granite,Concrete,Timber},{Concrete,Ochre,Plate}};      // later town
inline constexpr int quarters[8][4]={{0,2,1,10},{11,5,3,7},{4,0,2,8},{3,1,6,0},{10,9,2,11},{13,12,14,17},{15,16,18,13},{14,12,19,16}};      // which four a quarter builds with, the usual one first; 0..4 old, 5..7 later town
// The set for a house: its place (the plan's metres) only says which quarter it is in, about 120 m with uneven borders; the rest follows from its own number id. other: a second one from the same quarter.
inline int wallSet(double x,double z,int late,int id,int other=0){
    const double r=skin::rnd(id,id>>7,77),e=34*(skin::noise(x/60+9,z/60+4,31)-.5)+9*(r-.5),g=34*(skin::noise(x/60+3,z/60+8,32)-.5);
    const int i=int(std::floor((x+e)/120)),j=int(std::floor((z+g)/120));const int* q=quarters[late?5+int(skin::rnd(i,j,34)*2.999):int(skin::rnd(i,j,33)*4.999)];
    const double t=skin::rnd(id,id>>9,78);const int k=t<.36?0:t<.64?1:t<.85?2:3;return q[(k+other)%4];
}
inline int dressed(int k,int m){
    if(k==98||k==99)return m==Ashlar||m==Lime?(k==98?int(WallLow):int(WallUp)):m;
    if(k>=100){const bool under=k>=160;const WallSet& s=wallSets[size_t(under?k-160:k-100)];if(m==WallLow)return s.low;if(m==WallUp)return under?s.low:s.up;return m==Ashlar||m==Lime?(under?s.low:s.wall):m;}
    if(m==WallLow||m==WallUp)m=k<7?Ashlar:Lime;
    if(k>=45&&m==Brick)return Rust;if(k>=60&&k<65&&(m==Ashlar||m==Lime))return Sheet+(k-60+2)%5;if(k>=60&&k<65)k-=15;      // 60..64: the wall itself is sheet of a second family
    if(k>=20){static const int body[8]={Tuff,Concrete,White,Brick,Granite,Timber,Plate,Hull};return m==Sheet?Sheet+(k-20)%5:m==Ashlar||m==Lime?body[std::min((k-20)/5,7)]:m;}      // 20..44: five families of sheets on five kinds of wall      // clad houses: a cast body, sheets of one family on it
    if(k>=10){static const int wall[7]={Earth,Clay,Bone,Plate,Tuff,Cast,Sinter};return m==Ashlar||m==Lime||(k>14&&m==Sand)?wall[std::min(k,16)-10]:m;}      // kit 2: only the wall changes, never pipes or roofs
    if(k<7){static const int wall[7]={Ashlar,Granite,Ochre,Rose,Pale,Sage,Brick};if(m==Ashlar||m==Plaster)return wall[k];if(m==Copper&&(k==2||k==3||k==4))return Brick;if(m==Ceramic&&k!=5)return Brick;return m;}
    if(m==Lime)return k==7?Brick:k==8?Concrete:Ceramic;if(k==8&&m==Bronze)return Dark;return m;
}
struct Found {double t=1e30;P n;int mat=0;double size=1;unsigned key=0;P local,ln,ax[3];bool hit=false;int id=0;const Solid* what=nullptr;P ld;unsigned owner=0,house=0;float slit=0;};      // house: same number for everything that belongs to one lot, 0 if none
//   // local, ln: point and normal in the hit part's own frame; ax: that frame's axes outside; what: the solid, ld: the ray in its frame, owner: the copy it belongs to (one flat's windows share it)
struct Box3 {P lo{1e30,1e30,1e30},hi{-1e30,-1e30,-1e30};void add(P a,P b){lo={std::min(lo.x,a.x),std::min(lo.y,a.y),std::min(lo.z,a.z)};hi={std::max(hi.x,b.x),std::max(hi.y,b.y),std::max(hi.z,b.z)};}};
struct Part {
    std::vector<Solid> solid;std::vector<Copy> copy;std::vector<Bed> bed;Box3 box;                      // beds: stored once per part
    struct Node {float lo[3],hi[3];int a,b;};
    // PERI_CIV_TREE8: the same tree with eight boxes a step, the very boxes of the tree of two. child: >= 0 a node, else a leaf: ~(place in order * 4 + bodies - 1). cut: which box was opened at step 1 to 7 (three bits each), from bit 24 how many boxes.
    struct alignas(64) Wide {float side[6][8];int child[8];unsigned cut;int many()const{return int(cut>>24&15u);}static unsigned leafBit(int step){return 1u<<(step<4?20+step:24+step);}bool inLeaf(int step)const{return cut&leafBit(step);}};static_assert(sizeof(Wide)==256);std::vector<Wide> wide;
    struct Loose {int at;float lo[3],hi[3];};std::vector<Loose> loose;Box3 snug;      // PERI_CIV_LOFTBOX: the boxes as they were, of node * 8 + place; snug: round all boxes of the first node
    // PERI_CIV_THINFAR=2: what the boxes of a node hold, seen from afar. cover: how much of its faces across x, y, z is covered, as a root in 255ths; mat, first: the two materials with most area and the first one's part of it; lamp: this box holds a lamp and is opened as ever.
    struct Few {unsigned char cover[3][8],mat[2][8],first[8],lamp;};std::vector<Few> few;
    struct Held {float area[3]{0,0,0};int mat[4]{-1,-1,-1,-1};float of[4]{0,0,0,0};bool lamp=false;
        void add(int m,float w){int at=-1,least=0;for(int i=0;i<4;++i){if(mat[i]==m||mat[i]<0){at=i;break;}if(of[i]<of[least])least=i;}if(at<0){if(w>of[least])mat[least]=m;at=least;}else mat[at]=m;of[at]+=w;}} held;
    std::vector<Node> two;std::vector<int> order;std::vector<double> gap;bool gone=false;double least=1e30;       // order: solid i, or copy as -1-i
};
#ifdef __AVX2__
constexpr bool eightPart(int){return true;}
// For rays that only ask "is anything in the way?": every body whose box the ray (widened by r) touches, and a few more, in no order. The caller asks the bodies themselves.
struct Eight {
    __m256 on[3],of[3],in[3];int side[3];
    Eight(P o,P d,double r=0){const double a[3]={o.x,o.y,o.z},b[3]={d.x,d.y,d.z};for(int k=0;k<3;++k){const double e=std::abs(b[k])<1e-14?1e-14:b[k],room=r+(std::abs(a[k])+r)*3e-7+1e-30;const bool neg=e<0;side[k]=neg?k+3:k;in[k]=_mm256_set1_ps(float(1/e));on[k]=_mm256_set1_ps(float(neg?a[k]-room:a[k]+room));of[k]=_mm256_set1_ps(float(neg?a[k]+room:a[k]-room));}}
    static float high(double t){return float(std::min(t,1e30))*1.0000002f;}
    unsigned ask(const Part::Wide& w,float least,float far)const{
        const auto edge=[&](int k,int s,const __m256& from){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[s]),from),in[k]);};
        const auto lo=[&](int k){return edge(k,side[k],on[k]);};const auto hi=[&](int k){return edge(k,side[k]>2?k:k+3,of[k]);};
        const __m256 a=_mm256_max_ps(_mm256_mul_ps(_mm256_max_ps(_mm256_max_ps(lo(0),lo(1)),lo(2)),_mm256_set1_ps(.9999994f)),_mm256_set1_ps(least)),b=_mm256_min_ps(_mm256_mul_ps(_mm256_min_ps(_mm256_min_ps(hi(0),hi(1)),hi(2)),_mm256_set1_ps(1.0000006f)),_mm256_set1_ps(far));
        return unsigned(_mm256_movemask_ps(_mm256_cmp_ps(a,b,_CMP_LE_OQ)));
    }
};
// The same for a bundle: starts between lo and hi, slopes (1/direction) between a and b. A box none of the rays can touch is left out; the caller asks each ray at the leaf.
struct Bundle {
    __m256 on[3],of[3],a[3],b[3];int side[3];bool free_[3];
    // o0,o1: least and greatest start; i0,i1: least and greatest slope
    Bundle(const double* o0,const double* o1,const double* i0,const double* i1){for(int k=0;k<3;++k){free_[k]=i0[k]<0&&i1[k]>0;const bool neg=i1[k]<=0;side[k]=neg?k+3:k;const double room=std::max(std::abs(o0[k]),std::abs(o1[k]))*3e-7+1e-30;on[k]=_mm256_set1_ps(float(neg?o0[k]-room:o1[k]+room));of[k]=_mm256_set1_ps(float(neg?o1[k]+room:o0[k]-room));a[k]=_mm256_set1_ps(float(i0[k]));b[k]=_mm256_set1_ps(float(i1[k]));}}
    unsigned ask(const Part::Wide& w,float least,float far)const{
        __m256 in=_mm256_set1_ps(-1e38f),out=_mm256_set1_ps(1e38f);
        for(int k=0;k<3;++k){if(free_[k])continue;
            const auto edge=[&](int s,const __m256& from){return _mm256_sub_ps(_mm256_load_ps(w.side[s]),from);};
            const __m256 x=edge(side[k],on[k]),y=edge(side[k]>2?k:k+3,of[k]);in=_mm256_max_ps(in,_mm256_min_ps(_mm256_mul_ps(x,a[k]),_mm256_mul_ps(x,b[k])));out=_mm256_min_ps(out,_mm256_max_ps(_mm256_mul_ps(y,a[k]),_mm256_mul_ps(y,b[k])));}
        const __m256 p=_mm256_max_ps(_mm256_sub_ps(in,_mm256_mul_ps(_mm256_andnot_ps(_mm256_set1_ps(-0.f),in),_mm256_set1_ps(1e-6f))),_mm256_set1_ps(least)),q=_mm256_min_ps(_mm256_add_ps(out,_mm256_mul_ps(_mm256_andnot_ps(_mm256_set1_ps(-0.f),out),_mm256_set1_ps(1e-6f))),_mm256_set1_ps(far));
        return unsigned(_mm256_movemask_ps(_mm256_cmp_ps(p,q,_CMP_LE_OQ)))&((1u<<w.many())-1);      // a bundle may have no direction in any axis: then empty places would answer too
    }
};
// The way down for it. Numbers: >= 0 a node, below 0 a leaf, ~(place in order * 4 + bodies - 1).
template<class E=Eight> struct Down {
    const Part& q;const E& e;float least,far;int n=0,st[256];
    static int child(const Part::Wide& w,int k){return w.child[k];}
    // Waiting: >= 0 a node, else a leaf as ~(node * 8 + box). start may also be a leaf in the way of child().
    const Part::Wide* node=nullptr;int slot=0,only=0;
    void open(int i,unsigned some){const Part::Wide& w=q.wide[size_t(i)];for(unsigned in=e.ask(w,least,far)&some;in;){const int k=31-__builtin_clz(in);in^=1u<<k;st[n++]=w.child[k]>=0?w.child[k]:~(i*8+k);}}
    Down(const Part& q_,const E& e_,double from,double to,int start=0,unsigned some=255):q(q_),e(e_),least(float(from)*.999999f),far(Eight::high(to)){if(start<0)only=start;else open(start,some);}
    bool next(int& a,int& end){
        if(only){const int is=~only;only=0;node=nullptr;a=is>>2;end=a+(is&3)+1;return true;}
        while(n){const int i=st[--n];if(i<0){node=&q.wide[size_t((~i)>>3)];slot=(~i)&7;const int is=~node->child[slot];a=is>>2;end=a+(is&3)+1;return true;}open(i,255);}return false;}
};
#endif
// PERI_CIV_THINFAR=1: a box whose diagonal is under .03 of the dot (.0009 of its area, a thin body counts from .002) is left out by the search for thin bodies.
inline bool thinFar(){static const bool q=[]{const char* v=std::getenv("PERI_CIV_THINFAR");return v&&(*v=='1'||*v=='2');}();return q;}
inline bool thinSum(){static const bool q=[]{const char* v=std::getenv("PERI_CIV_THINFAR");return v&&*v=='2';}();return q;}
#ifdef PERI_THIN_COUNT
inline thread_local long long thinBoxes=0,thinBodies=0,thinJudged=0;
#endif
inline bool slimMat(int m){return m!=Lamp&&m!=Pane&&m!=Shopfront&&m!=Workpane;}      // what shines or mirrors stays whole

namespace slim {
inline bool record(const Solid& s,P o,P e,double L,double pixel,double from,double to,Cover* c){
    if(s.kind!=Box&&s.kind!=Cylinder&&s.kind!=Oval)return false;
    const double h[3]={s.h.x,s.h.y,s.h.z},least=2*std::min({h[0],h[1],h[2]});const P w=s.c-o;
    const double more=wide();if(least*least>2*more*more*pixel*pixel*(w.dot(w)+s.h.dot(s.h)))return false;                       // nearly all bodies end here: too thick at any place of theirs
    const P ax[3]={s.u,s.v,s.w};double k[3],most=-1;int l=0;for(int i=0;i<3;++i){k[i]=ax[i].dot(e);const double q=h[i]*h[i]*(1-k[i]*k[i]);if(q>most)most=q,l=i;}
    const P x=e.cross(ax[l]);const double l2=x.dot(x);if(l2<1e-6)return false;const double lx=std::sqrt(l2);const P side=x*(1/lx);
    const double we=w.dot(e),wa=w.dot(ax[l]),far=(we-k[l]*wa)/l2;if(!(far>0))return false;      // where the ray comes nearest to the long axis
    double half=0,round=0,deep=0;for(int i=0;i<3;++i)if(i!=l){const double q=h[i]*std::abs(ax[i].dot(side));if(s.kind==Box||(s.kind==Cylinder&&i==1))half+=q;else round+=q*q;deep+=h[i]*std::abs(k[i]);}half+=std::sqrt(round);
    const double foot=far*pixel;if(2*half>=foot*more||deep>std::min(.3*far,2*foot))return false;if(!c)return true;
    const auto part=[&](double off,double size){return std::clamp((std::min(off+size,foot*.5)-std::max(off-size,-foot*.5))/foot,0.,1.);};
    c->share=part(std::abs(w.dot(side)),half)*part(std::abs(far*k[l]-wa)*lx,h[l]*lx);if(!(c->share>.002))return true;c->t=std::max(0.,far-deep)/L;if(!(c->t>from&&c->t<to))return true;
    {const double z=std::clamp(far*k[l]-wa,-h[l],h[l]);const int i=(l+1)%3,j=(l+2)%3;c->body={s.c+ax[l]*z,ax[i]*h[i],ax[j]*h[j],side,2*half/foot};}
    P n{0,0,0};if(s.kind==Box){for(int i=0;i<3;++i)if(i!=l){const int j=3-i-l;n=n+ax[i]*(-k[i]*h[j]);}}else n=ax[l]*k[l]-e;c->n=n.dot(n)>1e-18?n.unit():e*-1.;return true;
}
}
struct Forest {
    std::vector<Part> part;static inline bool bare=false;               // bare: leave out the stand-in leaves; the beds stay for real plants
    std::vector<int> none;                                  // PERI_CIV_NATURE: bodies that stood for plants; whoever places one places nothing
    int add(Part p){if(!none.empty())p.copy.erase(std::remove_if(p.copy.begin(),p.copy.end(),[&](const Copy& c){return std::find(none.begin(),none.end(),int(c.part))!=none.end();}),p.copy.end());if(bare)p.solid.erase(std::remove_if(p.solid.begin(),p.solid.end(),[](const Solid& s){return s.mat==Leaf;}),p.solid.end());clearBeds(p);finish(p);p.solid.shrink_to_fit();p.copy.shrink_to_fit();p.bed.shrink_to_fit();p.two.shrink_to_fit();p.order.shrink_to_fit();part.push_back(std::move(p));return int(part.size())-1;}
    Box3 bounds(const Copy& c)const{
        const Box3& b=part[c.part].box;Box3 r;for(int i=0;i<8;++i){const P q=c.at+c.u*((i&1?b.hi.x:b.lo.x)*c.sx)+c.v*((i&2?b.hi.y:b.lo.y)*c.sy)+c.w*((i&4?b.hi.z:b.lo.z)*c.sz);r.add(q,q);}return r;
    }
    // Only what has no name yet gets one. A name says nothing about the neighbours or the place in a list: leave one body out and all others keep theirs.
    static void names(Part& p){std::vector<char> solid(p.solid.size(),0),copy(p.copy.size(),0);size_t i=0;for(Solid& s:p.solid){if(!s.name){s.name=nameAt(s.c,unsigned(s.kind),unsigned(s.mat));solid[i]=1;}++i;}i=0;for(Copy& c:p.copy){if(!c.name){c.name=nameAt(c.at,c.seed,0x40000000u);copy[i]=1;}++i;}
        std::vector<unsigned> all;for(const Solid& s:p.solid)all.push_back(s.name);for(const Copy& c:p.copy)all.push_back(c.name);std::sort(all.begin(),all.end());std::vector<unsigned> twice;for(size_t k=1;k<all.size();++k)if(all[k]==all[k-1]&&(twice.empty()||twice.back()!=all[k]))twice.push_back(all[k]);if(twice.empty())return;      // several bodies round one middle: the size tells them apart, then their order. A name that came with its body stays: pieces of one wall share it on purpose (hollow.hpp)
        const auto is=[&](unsigned n){return std::binary_search(twice.begin(),twice.end(),n);};unsigned k=0;i=0;for(Solid& s:p.solid)if(solid[i++]&&is(s.name))s.name=nameAt(s.h,s.name,++k);i=0;for(Copy& c:p.copy)if(copy[i++]&&is(c.name))c.name=nameAt({c.sx,c.sy,c.sz},c.name,++k);}
    // Every solid body of a part, with those of its copies, in the part's own frame. Leaves and soil clods left out.
    void bodies(const Part& p,std::vector<Solid>& to,P at={0,0,0},P u={1,0,0},P v={0,1,0},P w={0,0,1},int deep=0)const{
        const auto turn=[&](P q){return u*q.x+v*q.y+w*q.z;};
        for(Solid s:p.solid){if(s.mat==Leaf)continue;s.c=at+turn(s.c);const P a=turn(s.u),b=turn(s.v),c=turn(s.w);s.h={s.h.x*a.size(),s.h.y*b.size(),s.h.z*c.size()};s.u=a.unit();s.v=b.unit();s.w=c.unit();to.push_back(s);}
        if(deep<5)for(const Copy& c:p.copy)bodies(part[size_t(c.part)],to,at+turn(c.at),turn(c.u)*c.sx,turn(c.v)*c.sy,turn(c.w)*c.sz,deep+1);
    }
    // No bed lies in a solid body: what stands in it (tank, half barrel, column) cuts it. Kept are the free lengths of the widest free strip, from 40 cm on. A bed with nothing in it stays as it is.
    // The bodies and the frame at,u,v,w of the bed's part are in one and the same frame. True if something was cut.
    static bool cutBed(const Bed& b,P at,P u,P v,P w,const std::vector<Solid>& all,const std::vector<P>& r,std::vector<Bed>& to){
        if(b.bare){to.push_back(b);return false;}
        const auto turn=[&](P q){return u*q.x+v*q.y+w*q.z;};const P mid=at+turn(b.at),U=turn(b.u),W=turn(b.w);const double hx=b.hx*U.size(),hz=b.hz*W.size();
        const int n=std::max(4,int(std::ceil(2*hx/.1))),m=std::max(5,int(std::ceil(2*hz/.1)));const double lx=2*b.hx/n,lz=2*b.hz/m;std::vector<char> full(size_t(n*m),0);bool any=false;const double far=hx+hz+.7;
        // Every point once, not once for every body; a body is only asked where its box can reach the row. Whether a point is covered does not depend on the order, so the outcome is the same bit for bit.
        std::vector<P> point;std::vector<Box3> row;Box3 whole;constexpr double loose=1e-6;
        for(size_t k=0;k<all.size();++k){const P c=all[k].c;if(std::abs(c.x-mid.x)>r[k].x+far||std::abs(c.y-mid.y)>r[k].y+far||std::abs(c.z-mid.z)>r[k].z+far)continue;
            if(point.empty()){point.resize(size_t(n*m));row.resize(size_t(n));for(int i=0;i<n;++i){for(int j=0;j<m;++j){const P q=mid+U*(b.hx*(-.98+1.96*(i+.5)/n))+W*(b.hz*(-.98+1.96*(j+.5)/m));point[size_t(i*m+j)]=q;row[size_t(i)].add(q,q);}whole.add(row[size_t(i)].lo,row[size_t(i)].hi);}}
            const P lo=c-r[k]-P{loose,.6+loose,loose},hi=c+r[k]+P{loose,loose-.05,loose};const auto apart=[&](const Box3& e){return e.lo.x>hi.x||e.hi.x<lo.x||e.lo.y>hi.y||e.hi.y<lo.y||e.lo.z>hi.z||e.hi.z<lo.z;};if(apart(whole))continue;
            for(int i=0;i<n;++i){if(apart(row[size_t(i)]))continue;for(int j=0;j<m;++j)if(!full[size_t(i*m+j)]){const P& q=point[size_t(i*m+j)];for(double y:{.05,.3,.6})if(y<=.05||y<b.headroom){const P g=q+P{0,y,0};if(std::abs(g.x-c.x)<=r[k].x&&std::abs(g.y-c.y)<=r[k].y&&std::abs(g.z-c.z)<=r[k].z&&within(all[k],g)){full[size_t(i*m+j)]=1;any=true;break;}}}}}
        if(!any){to.push_back(b);return false;}
        double best=0;std::vector<Bed> keep;std::vector<char> shut_(size_t(n),0);std::vector<Bed> some;for(int j0=0;j0<m;++j0){std::fill(shut_.begin(),shut_.end(),0);for(int j1=j0+1;j1<=m;++j1){for(int i=0;i<n;++i)shut_[size_t(i)]|=full[size_t(i*m+j1-1)];if((j1-j0)*lz<std::min(.3,2*b.hz*.9))continue;double sum=0;some.clear();for(int i=0,from=0;i<=n;++i){if(i<n&&!shut_[size_t(i)])continue;const double l=(i-from)*lx;if(l>=.4-1e-9){Bed q=b;q.at=b.at+b.u*(-b.hx+(from+i)*lx/2)+b.w*(-b.hz+(j0+j1)*lz/2);q.hx=l/2;q.hz=(j1-j0)*lz/2;some.push_back(q);sum+=l*(j1-j0)*lz;}from=i+1;}if(sum>best+1e-9){best=sum;keep=some;}}}
        to.insert(to.end(),keep.begin(),keep.end());return true;
    }
    // Bodies whose box meets a box, with those of the copies: what lies elsewhere is not unrolled.
    void bodiesNear(const Part& p,const Box3& look,std::vector<Solid>& to,P at={0,0,0},P u={1,0,0},P v={0,1,0},P w={0,0,1},int deep=0)const{
        for(const Solid& s:p.solid)bodyNear(s,look,to,at,u,v,w);
        if(deep<5)for(const Copy& c:p.copy)copyNear(c,look,to,at,u,v,w,deep);
    }
    static bool meets(const Box3& a,const Box3& b){return a.lo.x<=b.hi.x&&a.hi.x>=b.lo.x&&a.lo.y<=b.hi.y&&a.hi.y>=b.lo.y&&a.lo.z<=b.hi.z&&a.hi.z>=b.lo.z;}
    static void bodyNear(const Solid& s_,const Box3& look,std::vector<Solid>& to,P at,P u,P v,P w){
        if(s_.mat==Leaf)return;const auto turn=[&](P q){return u*q.x+v*q.y+w*q.z;};Solid s=s_;s.c=at+turn(s.c);const P a=turn(s.u),b=turn(s.v),c=turn(s.w);s.h={s.h.x*a.size(),s.h.y*b.size(),s.h.z*c.size()};s.u=a.unit();s.v=b.unit();s.w=c.unit();
        const P e=s.reach();Box3 q;q.add(s.c-e,s.c+e);if(meets(q,look))to.push_back(s);
    }
    void copyNear(const Copy& c,const Box3& look,std::vector<Solid>& to,P at,P u,P v,P w,int deep)const{
        const auto turn=[&](P q){return u*q.x+v*q.y+w*q.z;};const P a=at+turn(c.at),x=turn(c.u)*c.sx,y=turn(c.v)*c.sy,z=turn(c.w)*c.sz;const Box3& b=part[size_t(c.part)].box;Box3 r;
        for(int i=0;i<8;++i){const P q=a+x*(i&1?b.hi.x:b.lo.x)+y*(i&2?b.hi.y:b.lo.y)+z*(i&4?b.hi.z:b.lo.z);r.add(q,q);}
        if(meets(r,look))bodiesNear(part[size_t(c.part)],look,to,a,x,y,z,deep+1);
    }
    // Each bed against what stands near it, found through squares of 8 m. A whole city is one part too, with thousands of beds and millions of bodies: never every bed against every body.
    void clearBeds(Part& p)const{
        if(p.bed.empty())return;constexpr double wide=8;const auto cell=[&](double x){return (long long)(std::floor(x/wide));};const auto key=[](long long x,long long z){return x*2147483647LL+z;};
        const size_t solids=p.solid.size();std::map<long long,std::vector<int>> square;std::vector<int> large;
        for(size_t i=0;i<solids+p.copy.size();++i){Box3 q;if(i<solids){const P e=p.solid[i].reach();q.add(p.solid[i].c-e,p.solid[i].c+e);}else q=bounds(p.copy[i-solids]);if(q.hi.x<q.lo.x)continue;
            const long long x0=cell(q.lo.x-.01),x1=cell(q.hi.x+.01),z0=cell(q.lo.z-.01),z1=cell(q.hi.z+.01);if((x1-x0+1)*(z1-z0+1)>256){large.push_back(int(i));continue;}for(long long x=x0;x<=x1;++x)for(long long z=z0;z<=z1;++z)square[key(x,z)].push_back(int(i));}
        std::vector<Bed> to;std::vector<int> some;std::vector<Solid> all;std::vector<P> r;
        for(const Bed& b:p.bed){const double far=b.hx*b.u.size()+b.hz*b.w.size()+.71;Box3 look;look.add(b.at-P{far,far,far},b.at+P{far,far,far});some=large;
            for(long long x=cell(look.lo.x);x<=cell(look.hi.x);++x)for(long long z=cell(look.lo.z);z<=cell(look.hi.z);++z)if(const auto q=square.find(key(x,z));q!=square.end())some.insert(some.end(),q->second.begin(),q->second.end());
            std::sort(some.begin(),some.end());some.erase(std::unique(some.begin(),some.end()),some.end());all.clear();for(int i:some){if(size_t(i)<solids)bodyNear(p.solid[size_t(i)],look,all,{0,0,0},{1,0,0},{0,1,0},{0,0,1});else copyNear(p.copy[size_t(i)-solids],look,all,{0,0,0},{1,0,0},{0,1,0},{0,0,1},0);}
            r.clear();for(const Solid& s:all)r.push_back(s.reach());cutBed(b,{0,0,0},{1,0,0},{0,1,0},{0,0,1},all,r,to);}
        p.bed=std::move(to);
    }
    // The same for a finished house with all beds of the things standing in and on it. Where a thing's bed is cut, its beds move up into the house, and the house uses the thing without beds; that form is stored once for all houses.
    std::map<int,int> bedless_;
    int bedless(int id){const auto was=bedless_.find(id);if(was!=bedless_.end())return was->second;Part p=part[size_t(id)];bool same=p.bed.empty();p.bed.clear();for(Copy& c:p.copy){const int q=bedless(c.part);same&=q==c.part;c.part=q;}if(same)return bedless_[id]=id;part.push_back(std::move(p));return bedless_[id]=int(part.size())-1;}
    bool lift(int id,P at,P u,P v,P w,const std::vector<Solid>& all,const std::vector<P>& r,std::vector<Bed>& to,int deep)const{
        const auto turn=[&](P q){return u*q.x+v*q.y+w*q.z;};bool cut=false;
        for(const Bed& b:part[size_t(id)].bed){std::vector<Bed> some;cut|=cutBed(b,at,u,v,w,all,r,some);for(Bed q:some){q.at=at+turn(q.at);const P x=turn(q.u),z=turn(q.w);q.hx*=x.size();q.hz*=z.size();q.u=x.unit();q.w=z.unit();q.soil*=v.size();q.headroom*=v.size();to.push_back(q);}}
        if(deep<5)for(const Copy& c:part[size_t(id)].copy)cut|=lift(c.part,at+turn(c.at),turn(c.u)*c.sx,turn(c.v)*c.sy,turn(c.w)*c.sz,all,r,to,deep+1);return cut;
    }
    void freeBeds(int id){
        std::vector<Solid> all;bodies(part[size_t(id)],all);std::vector<P> r;for(const Solid& s:all)r.push_back(s.reach());std::vector<Bed> own;for(const Bed& b:part[size_t(id)].bed)cutBed(b,{0,0,0},{1,0,0},{0,1,0},{0,0,1},all,r,own);
        for(size_t i=0;i<part[size_t(id)].copy.size();++i){const Copy c=part[size_t(id)].copy[i];std::vector<Bed> some;if(!lift(c.part,c.at,c.u*c.sx,c.v*c.sy,c.w*c.sz,all,r,some,0))continue;const int plain=bedless(c.part);part[size_t(id)].copy[i].part=plain;own.insert(own.end(),some.begin(),some.end());}
        part[size_t(id)].bed=std::move(own);
    }
    // For the town's own part, where every name must come from the plan: how many have none?
    static size_t nameless(const Part& p){size_t n=0;for(const Solid& s:p.solid)n+=!s.name;for(const Copy& c:p.copy)n+=!c.name;return n;}
#ifdef __AVX2__
    static bool eightOn(){static const bool on=[]{const char* v=std::getenv("PERI_CIV_TREE8");return v&&*v=='1';}();return on;}
    static constexpr int WAITS=256;
    // Built from the finished tree of two: the largest inner box is opened until there are eight.
    static bool loftOn(){static const bool on=[]{const char* v=std::getenv("PERI_CIV_LOFTBOX");return v&&*v=='1';}();return on;}
    // The exact box of a Loft, no room added. false: not a Loft, or it sticks out of the box it had.
    static bool loftBox(const Solid& s,Box3& to){
        if(s.kind!=Loft)return false;const double* k=s.s;Box3 b;
        for(int y:{-1,1})for(int i:{-1,1})for(int j:{-1,1}){const P q=s.c+s.u*((k[4]*y+i*(k[0]+k[2]*y))*s.h.x)+s.v*(y*s.h.y)+s.w*((k[5]*y+j*(k[1]+k[3]*y))*s.h.z);b.add(q,q);}
        const P e=s.reach(),l=s.c-e,h=s.c+e;constexpr double hair=1e-9;
        if(!(b.lo.x>=l.x-hair&&b.lo.y>=l.y-hair&&b.lo.z>=l.z-hair&&b.hi.x<=h.x+hair&&b.hi.y<=h.y+hair&&b.hi.z<=h.z+hair))return false;to=b;return true;
    }
    void shrink(Part& p)const{
        p.loose.clear();if(p.wide.empty())return;
        const auto round=[&](const Part::Wide& w){Tight r;for(int k=0;k<w.many();++k)tight(p,w,k,r);return r;};
        for(int i=int(p.wide.size())-1;i>=0;--i){Part::Wide& w=p.wide[size_t(i)];                    // a node stands behind the one above it
            for(int k=0;k<w.many();++k){const int c=w.child[k];Tight r;
                if(c>=0)r=round(p.wide[size_t(c)]);
                else{if((~c)&3)continue;const int j=p.order[size_t((~c)>>2)];Box3 b;
                    if(j>=0){if(!loftBox(p.solid[size_t(j)],b))continue;Tight whole;body(p,(~c)>>2,whole);bool plain=true;for(int s=0;s<3;++s)plain=plain&&whole.lo[s]==w.side[s][k]&&whole.hi[s]==w.side[s+3][k];if(!plain)continue;}
                    else{const Copy& e=p.copy[size_t(-1-j)];const Part& q=part[size_t(e.part)];if(q.wide.empty())continue;const Box3& s=q.snug;for(int m=0;m<8;++m){const P v=e.at+e.u*((m&1?s.hi.x:s.lo.x)*e.sx)+e.v*((m&2?s.hi.y:s.lo.y)*e.sy)+e.w*((m&4?s.hi.z:s.lo.z)*e.sz);b.add(v,v);}}
                    const float l[3]={float(b.lo.x-.005),float(b.lo.y-.005),float(b.lo.z-.005)},h[3]={float(b.hi.x+.005),float(b.hi.y+.005),float(b.hi.z+.005)};r.add(l,h);}
                Part::Loose was;was.at=i*8+k;bool less=false;
                for(int s=0;s<3;++s){float &l=w.side[s][k],&h=w.side[s+3][k];was.lo[s]=l;was.hi[s]=h;if(r.lo[s]>l)l=r.lo[s],less=true;if(r.hi[s]<h)h=r.hi[s],less=true;}
                if(less)p.loose.push_back(was);}}
        std::sort(p.loose.begin(),p.loose.end(),[](const Part::Loose& a,const Part::Loose& b){return a.at<b.at;});p.loose.shrink_to_fit();
        const Tight a=round(p.wide[0]);p.snug={};p.snug.add({a.lo[0],a.lo[1],a.lo[2]},{a.hi[0],a.hi[1],a.hi[2]});
    }
    static int oneOn(){static const int on=[]{const char* v=std::getenv("PERI_CIV_TREE8ONE");return v&&*v>='1'&&*v<='4'?*v-'0':0;}();return on;}
    // own: the box of every body and copy as the tree of two has it. Never worked out again from the body: PERI_CIV_JOINTS widens some of them.


    static float floorSize(const Part::Wide& w,int offset){
        float v;
        std::memcpy(&v,reinterpret_cast<const unsigned char*>(&w)+offset,4);
        return v;
    }
    static void sizeFloor(Part& p){
        if(p.wide.empty())return;
        float all=1.e30f;
        for(auto& w:p.wide){
            float floor=1.e30f;
            for(int j=0;j<w.many();++j){
                float size=0;
                for(int k=0;k<3;++k){const float e=w.side[k+3][j]-w.side[k][j];size+=e*e;}
                floor=std::min(floor,size);
            }
            all=std::min(all,floor);
            std::memcpy(reinterpret_cast<unsigned char*>(&w)+228,&floor,4);
        }
        std::memcpy(reinterpret_cast<unsigned char*>(&p.wide[0])+232,&all,4);
    }

    static int binArea(float x){
        uint32_t u;
        std::memcpy(&u,&x,4);
        return (int(u)>>20)-896;
    }
    static int areaLimit(const Solid& s){
        if(!slimMat(s.mat)||(s.kind!=Box&&s.kind!=Oval&&s.kind!=Cylinder))return 0;
        if(!(s.u.dot(s.u)<=1.000001&&s.v.dot(s.v)<=1.000001&&s.w.dot(s.w)<=1.000001))return 255;
        const double a=s.h.x,b=s.h.y,c=s.h.z;
        if(!(a>=0&&b>=0&&c>=0&&std::max({a,b,c})<=1.e7))return 255;
        const double giant=std::max({a,b,c});
        // k is the long-axis cosine, x = |e cross axis| >= .001.
        // A nonempty span implies |far*k-wa| <= h_long+foot/(2*x).
        // Hence we <= far*(1+pixel/(2*x)+3e-6)+giant*(1+1e-6).
        // share <= 4*h_long*half*x / (far*pixel)^2. For pixel<=.00121,
        // x*(1+pixel/(2*x)+3e-6)^2 <= 1.002 for all admissible x.
        // The extra margin here covers ordinary binary64 rounding, including
        // the two subtractive overlaps and the two results for the same k.
        const double b2=2048*std::max({a*(b+c),b*(a+c),c*(a+b)});
        const double limit=std::sqrt(b2)+.00125*giant+.0001;
        return std::clamp(binArea(float(limit))+1,1,255);
    }
    static void bakeArea(Part& p){
        if(!p.copy.empty()||p.wide.empty())return;
        for(int i=int(p.wide.size())-1;i>=0;--i){
            auto& w=p.wide[size_t(i)];
            unsigned char code[8]={};
            int all=0;
            for(int j=0;j<w.many();++j){
                int k=w.child[j],bound=0;
                if(k>=0){
                    std::memcpy(&bound,reinterpret_cast<const unsigned char*>(&p.wide[size_t(k)])+236,4);
                }else{
                    const int index=~k;
                    for(int t=0;t<=(index&3);++t)
                        bound=std::max(bound,areaLimit(p.solid[size_t(p.order[size_t((index>>2)+t)])]));
                }
                code[j]=static_cast<unsigned char>(bound);
                all=std::max(all,bound);
            }
            std::memcpy(reinterpret_cast<unsigned char*>(&w)+248,code,8);
            std::memcpy(reinterpret_cast<unsigned char*>(&w)+236,&all,4);
        }
        // Ready tag in the part's root only.
        const uint32_t magic=0x5a4c7831u;
        std::memcpy(reinterpret_cast<unsigned char*>(&p.wide.front())+236,&magic,4);
    }
    static int areaCut(const Part& p,P o,P e,double pixel,double length){
        if(!p.copy.empty()||!(pixel>0&&pixel<=.00121&&length>1e-8&&length<1e8))return 0;
        uint32_t ready;
        std::memcpy(&ready,reinterpret_cast<const unsigned char*>(&p.wide.front())+236,4);
        if(ready!=0x5a4c7831u)return 0;
        const auto& b=p.box;
        if(!(b.lo.dot(b.lo)+b.hi.dot(b.hi)+o.dot(o)<1.e15))return 0;
        const P low{e.x<0?b.hi.x:b.lo.x,e.y<0?b.hi.y:b.lo.y,e.z<0?b.hi.z:b.lo.z};
        const double floor=((low-o).dot(e)-.01)*pixel;
        return floor>.0001?std::min(255,binArea(float(floor))):0;
    }
    static unsigned smaller(const Part::Wide& w,int cut){
        __m128i bins=_mm_setzero_si128();
        std::memcpy(&bins,reinterpret_cast<const unsigned char*>(&w)+248,8);
        const auto mask=_mm256_cmpgt_epi32(_mm256_set1_epi32(cut),_mm256_cvtepu8_epi32(bins));
        return unsigned(_mm256_movemask_ps(_mm256_castsi256_ps(mask)));
    }

    static void admit(Part& p){
        if(p.wide.empty())return;
        uint32_t ok=p.copy.empty()?0x5a4c7831u:0x58544332u;
        for(const auto& w:p.wide){
            for(int j=0;j<w.many();++j){
                const int k=w.child[j];
                if(k<0)continue;
                const auto& c=p.wide[size_t(k)];
                for(int l=0;l<c.many();++l){
                    for(int i=0;i<3;++i)if(!(w.side[i][j]<=c.side[i][l]&&c.side[i+3][l]<=w.side[i+3][j])){
                        ok=0;break;
                    }
                    if(!ok)break;
                }
                if(!ok)break;
            }
            if(!ok)break;
        }
        std::memcpy(reinterpret_cast<unsigned char*>(&p.wide[0])+236,&ok,4);
    }
    static bool admitted(const Part& p){
        uint32_t ok;
        std::memcpy(&ok,reinterpret_cast<const unsigned char*>(&p.wide[0])+236,4);
        return ok==0x5a4c7831u||ok==0x58544332u;
    }
    static bool discDistance(const Part& q,double far){
        if(q.copy.empty())return false;
        double reach;
        std::memcpy(&reach,reinterpret_cast<const unsigned char*>(&q.wide[0])+248,8);
        return far==reach;
    }
    static void stampRoot(Part& p){
        bakeArea(p);
        admit(p);
        if(!p.copy.empty()&&p.wide.size()>=256){
            const double reach=(p.box.hi-p.box.lo).size();
            std::memcpy(reinterpret_cast<unsigned char*>(&p.wide.front())+248,&reach,8);
        }
        sizeFloor(p);
        static_assert(offsetof(Part::Wide,cut)==224&&sizeof(Part::Wide)==256);
        if(p.wide.size()<128)return;
        static std::atomic<uint64_t> serial{0x562b000000000001ull};
        const uint64_t stamp=serial.fetch_add(1,std::memory_order_relaxed);
        std::memcpy(reinterpret_cast<unsigned char*>(&p.wide[0])+240,&stamp,sizeof stamp);
    }
    struct alignas(64) Projection {
        P eye,unit;
        uint64_t tag;
        int copy,axis,sign;
        __m256 m[4],plus[4],depth;double room;
        static double length(const P& x){return std::sqrt(x.x*x.x+x.y*x.y+x.z*x.z);}
        void store(const Copy& e,const Part& p,P o,int id,uint64_t serial) {
            const P r=o-e.at;
            eye={r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz};
            unit={length(e.u)/std::abs(e.sx),length(e.v)/std::abs(e.sy),length(e.w)/std::abs(e.sz)};
            tag=serial;copy=id;axis=-1;window=0;miss=false;
            if(p.wide.empty())return;
            const auto& w=p.wide.front();
            const double v[3]={eye.x,eye.y,eye.z};
            int chosen=0;double best=0;
            for(int j=0;j<3;++j)if(std::abs(v[j])>best){best=std::abs(v[j]);chosen=j;}
            if(!(best>.02&&best<1.e8))return;
            int k=chosen;
            sign=v[k]<0?1:-1;
            const double slope=.00063*unit.size()+2.e-10;
            alignas(32) float zmin[8]={},s[4][8],delta[4][8];
            for(int l=0;l<8;++l){
                if(l>=w.many()){
                    for(int i=0;i<4;i++){s[i][l]=0;delta[i][l]=-1.e30f;}
                    continue;
                }
                double low[3],high[3];
                for(int j=0;j<3;++j){
                    const double a=w.side[j][l],b=w.side[j+3][l];
                    const double pad=.00001*(1+std::abs(v[j])+std::abs(a)+std::abs(b));
                    low[j]=a-v[j]-pad;high[j]=b-v[j]+pad;
                }
                const double z0=sign>0?low[k]:-high[k],z1=sign>0?high[k]:-low[k];
                if(!(z0>.005&&z1<2.e8))return;zmin[l]=float(z0*.99999);
                for(int j=0;j<2;++j){
                    int h=(k+j+1)%3;
                    const double a=low[h]/(low[h]<0?z0:z1),b=high[h]/(high[h]<0?z1:z0);
                    if(!(a>=-1000&&b<=1000))return;
                    s[j*2][l]=float(a);s[j*2+1][l]=float(b);
                    delta[j*2][l]=float(slope*(1+std::abs(a)));
                    delta[j*2+1][l]=float(slope*(1+std::abs(b)));
                }
            }
            for(int i=0;i<4;++i){m[i]=_mm256_load_ps(s[i]);plus[i]=_mm256_load_ps(delta[i]);}
            depth=_mm256_load_ps(zmin);room=slope;axis=k;
        }

        uint64_t window;
        bool miss;
        bool maybeAny(const Copy& e,P lo,P hi)const{
            if(axis<0)return true;
            const auto upper=[&](P v,double scale,bool wantHigh){
                const bool findHigh=wantHigh!=(scale<0);
                const P t{(v.x>=0)==findHigh?hi.x:lo.x,(v.y>=0)==findHigh?hi.y:lo.y,
                          (v.z>=0)==findHigh?hi.z:lo.z};
                return float(t.dot(v)/scale);
            };
            const float a[3]={upper(e.u,e.sx,false),upper(e.v,e.sy,false),upper(e.w,e.sz,false)};
            const float b[3]={upper(e.u,e.sx,true),upper(e.v,e.sy,true),upper(e.w,e.sz,true)};
            const __m256 z0=_mm256_set1_ps(a[axis]*sign),z1=_mm256_set1_ps(b[axis]*sign);
            const auto side=[&](int k,int j){
                const __m256 l=_mm256_sub_ps(_mm256_min_ps(_mm256_mul_ps(z0,m[j]),_mm256_mul_ps(z1,m[j])),plus[j]);
                const __m256 h=_mm256_add_ps(_mm256_max_ps(_mm256_mul_ps(z0,m[j+1]),_mm256_mul_ps(z1,m[j+1])),plus[j+1]);
                return _mm256_and_ps(_mm256_cmp_ps(l,_mm256_set1_ps(b[k]),_CMP_LE_OQ),_mm256_cmp_ps(_mm256_set1_ps(a[k]),h,_CMP_LE_OQ));
            };
            return _mm256_movemask_ps(_mm256_and_ps(side((axis+1)%3,0),side((axis+2)%3,2)))!=0;
        }
        bool may(P dir,double far)const{
            if(axis<0)return true;
            const double v[3]={dir.x,dir.y,dir.z};
            const __m256 z=_mm256_set1_ps(float(v[axis]*sign)),x=_mm256_set1_ps(float(v[(axis+1)%3])),y=_mm256_set1_ps(float(v[(axis+2)%3]));
            const auto slab=[&](int a,__m256 u){
                const __m256 l=_mm256_sub_ps(_mm256_mul_ps(z,m[a]),plus[a]);
                const __m256 h=_mm256_add_ps(_mm256_mul_ps(z,m[a+1]),plus[a+1]);
                return _mm256_and_ps(_mm256_cmp_ps(l,u,_CMP_LE_OQ),_mm256_cmp_ps(u,h,_CMP_LE_OQ));
            };
            const auto upper=_mm256_set1_ps(float(far*(v[axis]*sign+room)));
            return _mm256_movemask_ps(_mm256_and_ps(_mm256_cmp_ps(depth,upper,_CMP_LE_OQ),_mm256_and_ps(slab(0,x),slab(2,y))))!=0;
        }
    };
    struct Photo {

        P lo,hi,last;
        double reach;
        unsigned delay;
        bool active;
        bool covers(P d,double far)const{
            return active&&far<=reach&&d.x>=lo.x&&d.x<=hi.x&&d.y>=lo.y&&d.y<=hi.y&&d.z>=lo.z&&d.z<=hi.z;
        }
        static bool clear(const Part& q,int i,const Bundle& b,float top){
            const auto& w=q.wide[size_t(i)];
            for(unsigned m=b.ask(w,0.f,top);m;m&=m-1){
                int code=w.child[__builtin_ctz(m)];
                if(code<0||!clear(q,code,b,top))return false;
            }
            return true;
        }
        void certify(const Part& q,P d,double far){
            const P delta=d-last;last=d;
            if(delay){--delay;return;}
            if(delta.dot(delta)>.00001)return;
            P u;
            const auto f=[](double x){return x*34.;};
            u={f(delta.x),f(delta.y),f(delta.z)};
            lo={d.x+std::min(0.,u.x)-.0018,d.y+std::min(0.,u.y)-.0018,d.z+std::min(0.,u.z)-.0018};
            hi={d.x+std::max(0.,u.x)+.0018,d.y+std::max(0.,u.y)+.0018,d.z+std::max(0.,u.z)+.0018};
            reach=far*1.20+10;
            const double a[3]={eye.x,eye.y,eye.z};
            double x[3]={lo.x-.0007,lo.y-.0007,lo.z-.0007},y[3]={hi.x+.0007,hi.y+.0007,hi.z+.0007},il[3],ih[3];
            for(int j=0;j<3;++j)if(x[j]<1.e-11&&y[j]>-1.e-11){il[j]=-1;ih[j]=1;}
                else{il[j]=1/y[j];ih[j]=1/x[j];}
            active=clear(q,0,Bundle(a,a,il,ih),float(reach)*1.00001f);
            if(!active)delay=6;
        }

        uint64_t tag,stamp; P eye;
        Projection list[256];
        Projection& at(const Copy& e,const Part& p,int k){
            Projection& b=list[(uint32_t(k)*2654435761u)>>24];
            if(b.tag!=tag||b.copy!=k)b.store(e,p,eye,k,tag);
            return b;
        }
    };
    static Photo* project(const Part& q,P o){
        static thread_local Photo cache;
        uint64_t stamp;
        std::memcpy(&stamp,reinterpret_cast<const unsigned char*>(&q.wide[0])+240,sizeof stamp);
        if((stamp>>48)!=0x562b)return nullptr;
        if(stamp!=cache.stamp||o.x!=cache.eye.x||o.y!=cache.eye.y||o.z!=cache.eye.z){
            ++cache.tag;cache.eye=o;cache.stamp=stamp;cache.active=false;cache.last={};cache.delay=0;
        }
        return &cache;
    }
    void widen(Part& p,const std::vector<Box3>& own)const;
    // The area of a body across the axes of its part. Bodies with voids count with six tenths of their box.
    static void shown(const Solid& s,float* a){const double x=s.h.x,y=s.h.y,z=s.h.z;const P ax[3]={s.u,s.v,s.w};const auto c=[](P p,int k){return std::abs(k==0?p.x:k==1?p.y:p.z);};const P r=s.reach();
        for(int k=0;k<3;++k){const double u=c(ax[0],k),v=c(ax[1],k),w=c(ax[2],k);double q;
            if(s.kind==Box||s.kind==Loft)q=4*(y*z*u+x*z*v+x*y*w);else if(s.kind==Cylinder)q=M_PI*x*z*v+2*y*2*std::sqrt(x*x*w*w+z*z*u*u);else if(s.kind==Oval)q=M_PI*std::sqrt(y*y*z*z*u*u+x*x*z*z*v*v+x*x*y*y*w*w);
            else q=.6*4*(k==0?r.y*r.z:k==1?r.x*r.z:r.x*r.y);a[k]=float(q);}}
    // From the last node to the first: a node stands behind the one above it. What lies one behind another in a node is counted once: each face is looked at in four by four fields.
    void sums(Part& p)const{
        p.few.clear();p.held={};if(p.wide.empty()){p.held.lamp=true;return;}std::vector<Part::Held> all(p.wide.size());p.few.resize(p.wide.size());
        for(int i=int(p.wide.size())-1;i>=0;--i){const Part::Wide& w=p.wide[size_t(i)];Part::Few& f=p.few[size_t(i)];std::memset(&f,0,sizeof f);Part::Held& to=all[size_t(i)];const int n=w.many();float lo[3]={1e30f,1e30f,1e30f},hi[3]={-1e30f,-1e30f,-1e30f};
            for(int k=0;k<n;++k)for(int s=0;s<3;++s){lo[s]=std::min(lo[s],w.side[s][k]);hi[s]=std::max(hi[s],w.side[s+3][k]);}
            float open_[3][16];for(auto& q:open_)for(float& x:q)x=1;
            for(int k=0;k<n;++k){Part::Held in;const int c=w.child[k];
                if(c>=0)in=all[size_t(c)];
                else for(int j=(~c)>>2,e=j+((~c)&3)+1;j<e;++j){const int o=p.order[size_t(j)];float a[3];
                    if(o>=0){const Solid& s=p.solid[size_t(o)];if(s.mat==Lamp){in.lamp=true;continue;}shown(s,a);for(int x=0;x<3;++x)in.area[x]+=a[x];in.add(s.mat,a[0]+a[1]+a[2]);continue;}
                    const Copy& g=p.copy[size_t(-1-o)];const Part::Held& h=part[size_t(g.part)].held;in.lamp|=h.lamp;const P ax[3]={g.u,g.v,g.w};const double sc[3]={std::abs(g.sx),std::abs(g.sy),std::abs(g.sz)};double sum=0,was=0;
                    for(int x=0;x<3;++x){double q=0;for(int m=0;m<3;++m)q+=std::abs(x==0?ax[m].x:x==1?ax[m].y:ax[m].z)*h.area[m]*sc[(m+1)%3]*sc[(m+2)%3];in.area[x]+=float(q);sum+=q;was+=h.area[x];}
                    for(int m=0;m<4;++m)if(h.mat[m]>=0)in.add(g.dress?dressed(g.dress,h.mat[m]):h.mat[m],float(h.of[m]*sum/std::max(was,1e-12)));}
                if(in.lamp){f.lamp|=(unsigned char)(1u<<k);to.lamp=true;}
                float cover[3];for(int x=0;x<3;++x){const int a=(x+1)%3,b=(x+2)%3;const float face=(w.side[a+3][k]-w.side[a][k])*(w.side[b+3][k]-w.side[b][k]);cover[x]=std::min(1.f,in.area[x]/std::max(face,1e-12f));f.cover[x][k]=(unsigned char)std::lround(255*std::sqrt(cover[x]));
                    const float A=std::max(hi[a]-lo[a],1e-6f)/4,B=std::max(hi[b]-lo[b],1e-6f)/4;
                    for(int v=0;v<4;++v){const float y0=lo[b]+v*B,py=std::max(0.f,std::min(y0+B,w.side[b+3][k])-std::max(y0,w.side[b][k]))/B;if(py<=0)continue;
                        for(int u=0;u<4;++u){const float x0=lo[a]+u*A,px=std::max(0.f,std::min(x0+A,w.side[a+3][k])-std::max(x0,w.side[a][k]))/A;open_[x][v*4+u]*=1-cover[x]*std::min(1.f,px*py);}}}
                int one=0,two=-1;for(int m=1;m<4;++m)if(in.of[m]>in.of[one])one=m;for(int m=0;m<4;++m)if(m!=one&&in.mat[m]>=0&&(two<0||in.of[m]>in.of[two]))two=m;const float s1=in.of[one],s2=two>=0?in.of[two]:0;
                f.mat[0][k]=(unsigned char)std::max(0,in.mat[one]);f.mat[1][k]=(unsigned char)std::max(0,two>=0?in.mat[two]:in.mat[one]);f.first[k]=(unsigned char)std::lround(255*s1/std::max(s1+s2,1e-12f));
                for(int m=0;m<4;++m)if(in.mat[m]>=0)to.add(in.mat[m],in.of[m]);}
            for(int x=0;x<3;++x){const int a=(x+1)%3,b=(x+2)%3;float s=0;for(float q:open_[x])s+=1-q;to.area[x]=s/16*(hi[a]-lo[a])*(hi[b]-lo[b]);}
            float s=0;for(float q:to.of)s+=q;if(s>0){const float k=(to.area[0]+to.area[1]+to.area[2])/s;for(float& q:to.of)q*=k;}}
        p.held=all[0];
    }
    // Box k of a node as one thin body: o, e (one long) in the part's frame, L: how long the ray's own direction is there. base: from here on the list is in this frame; what stands beside one another in one material becomes one entry.
    static void give(const Part::Wide& w,const Part::Few& f,int k,P o,P e,double L,double pixel,double from,double far,int base,slim::List& to){
        const P lo{w.side[0][k],w.side[1][k],w.side[2][k]},hi{w.side[3][k],w.side[4][k],w.side[5][k]},h=(hi-lo)*.5,c=(lo+hi)*.5-o;const double way=c.dot(e),foot=way*pixel,at=(way-(std::abs(e.x)*h.x+std::abs(e.y)*h.y+std::abs(e.z)*h.z))/L;if(!(way>0)||!(at>from)||!(at<far))return;
        const P p1=e.cross(std::abs(e.y)<.9?P{0,1,0}:P{1,0,0}).unit(),p2=e.cross(p1);double part=1;
        for(const P& q:{p1,p2}){const double off=std::abs(c.dot(q)),half=std::max(1e-9,std::abs(q.x)*h.x+std::abs(q.y)*h.y+std::abs(q.z)*h.z);part*=std::clamp((std::min(off+half,foot*.5)-std::max(off-half,-foot*.5))/(2*half),0.,1.);}if(!(part>0))return;
        const auto cover=[&](int x){const double q=f.cover[x][k]*(1/255.);return q*q;};const P a{4*h.y*h.z*cover(0)*std::abs(e.x),4*h.x*h.z*cover(1)*std::abs(e.y),4*h.x*h.y*cover(2)*std::abs(e.z)};const double share=(a.x+a.y+a.z)*part/(foot*foot);if(!(share>5e-4))return;
        const P n=P{e.x>0?-a.x:a.x,e.y>0?-a.y:a.y,e.z>0?-a.z:a.z}.unit();const double first=f.first[k]*(1/255.);
        for(int m=0;m<2;++m){const double s=share*(m?1-first:first);const int mat=f.mat[m][k];if(!(s>2e-4))continue;int j=to.n-1;for(;j>=base;--j){const slim::Seen& q=to.l[j];if(q.body.wide==0&&q.mat==mat&&std::abs(q.t-at)<.004*at)break;}
            if(j>=base){slim::Seen& q=to.l[j];q.t=(q.t*q.share+at*s)/(q.share+s);q.n=(q.n*q.share+n*s).unit();q.share+=s;}
            else if(to.n<slim::List::Most){slim::Seen& q=to.l[to.n++];q=slim::Seen{};q.t=at;q.share=s;q.n=n;q.colour=P{0,0,0};q.mat=mat;}}
    }
    void clusterSums(Part& p)const{
        p.few.clear();p.held={};if(p.wide.empty()){p.held.lamp=true;return;}std::vector<Part::Held> all(p.wide.size());p.few.resize(p.wide.size());
        for(int i=int(p.wide.size())-1;i>=0;--i){const Part::Wide& w=p.wide[size_t(i)];Part::Few& f=p.few[size_t(i)];std::memset(&f,0,sizeof f);Part::Held& to=all[size_t(i)];const int n=w.many();float lo[3]={1e30f,1e30f,1e30f},hi[3]={-1e30f,-1e30f,-1e30f};
            for(int k=0;k<n;++k)for(int s=0;s<3;++s){lo[s]=std::min(lo[s],w.side[s][k]);hi[s]=std::max(hi[s],w.side[s+3][k]);}
            float open_[3][16];for(auto& q:open_)for(float& x:q)x=1;
            for(int k=0;k<n;++k){Part::Held in;const int c=w.child[k];
                if(c>=0)in=all[size_t(c)];
                else for(int j=(~c)>>2,e=j+((~c)&3)+1;j<e;++j){const int o=p.order[size_t(j)];float a[3];
                    if(o>=0){const Solid& s=p.solid[size_t(o)];if(!slimMat(s.mat)||joined(p,o)){in.lamp=true;continue;}shown(s,a);for(int x=0;x<3;++x)in.area[x]+=a[x];in.add(s.mat,a[0]+a[1]+a[2]);continue;}
                    const Copy& g=p.copy[size_t(-1-o)];const Part::Held& h=part[size_t(g.part)].held;in.lamp|=h.lamp||part[size_t(g.part)].wide.empty()||part[size_t(g.part)].few.empty();const P ax[3]={g.u,g.v,g.w};const double sc[3]={std::abs(g.sx),std::abs(g.sy),std::abs(g.sz)};double sum=0,was=0;
                    for(int x=0;x<3;++x){double q=0;for(int m=0;m<3;++m)q+=std::abs(x==0?ax[m].x:x==1?ax[m].y:ax[m].z)*h.area[m]*sc[(m+1)%3]*sc[(m+2)%3];in.area[x]+=float(q);sum+=q;was+=h.area[x];}
                    for(int m=0;m<4;++m)if(h.mat[m]>=0)in.add(g.dress?dressed(g.dress,h.mat[m]):h.mat[m],float(h.of[m]*sum/std::max(was,1e-12)));}
                if(in.lamp){f.lamp|=(unsigned char)(1u<<k);to.lamp=true;}
                // Whole subtrees and complete copies. A final single-body
                // leaf cannot remove another level of traversal.
                if(c<0){bool whole=false;for(int j=(~c)>>2,e=j+((~c)&3)+1;j<e;++j)whole|=p.order[size_t(j)]<0;if(!whole)f.lamp|=(unsigned char)(1u<<k);}
                float cover[3];for(int x=0;x<3;++x){const int a=(x+1)%3,b=(x+2)%3;const float face=(w.side[a+3][k]-w.side[a][k])*(w.side[b+3][k]-w.side[b][k]);cover[x]=std::min(1.f,in.area[x]/std::max(face,1e-12f));f.cover[x][k]=(unsigned char)std::lround(255*std::sqrt(cover[x]));
                    const float A=std::max(hi[a]-lo[a],1e-6f)/4,B=std::max(hi[b]-lo[b],1e-6f)/4;
                    for(int v=0;v<4;++v){const float y0=lo[b]+v*B,py=std::max(0.f,std::min(y0+B,w.side[b+3][k])-std::max(y0,w.side[b][k]))/B;if(py<=0)continue;
                        for(int u=0;u<4;++u){const float x0=lo[a]+u*A,px=std::max(0.f,std::min(x0+A,w.side[a+3][k])-std::max(x0,w.side[a][k]))/A;open_[x][v*4+u]*=1-cover[x]*std::min(1.f,px*py);}}}
                int one=0,two=-1;for(int m=1;m<4;++m)if(in.of[m]>in.of[one])one=m;for(int m=0;m<4;++m)if(m!=one&&in.mat[m]>=0&&(two<0||in.of[m]>in.of[two]))two=m;const float s1=in.of[one],s2=two>=0?in.of[two]:0;
                f.mat[0][k]=(unsigned char)std::max(0,in.mat[one]);f.mat[1][k]=(unsigned char)std::max(0,two>=0?in.mat[two]:in.mat[one]);f.first[k]=(unsigned char)std::lround(255*s1/std::max(s1+s2,1e-12f));
                for(int m=0;m<4;++m)if(in.mat[m]>=0)to.add(in.mat[m],in.of[m]);}
            for(int x=0;x<3;++x){const int a=(x+1)%3,b=(x+2)%3;float s=0;for(float q:open_[x])s+=1-q;to.area[x]=s/16*(hi[a]-lo[a])*(hi[b]-lo[b]);}
            float s=0;for(float q:to.of)s+=q;if(s>0){const float k=(to.area[0]+to.area[1]+to.area[2])/s;for(float& q:to.of)q*=k;}}
        p.held=all[0];
        // The extra mask bytes stay in the same vector, owned by the part.
        // Old unmodified coverage-only readers must never cut these lanes.
        const size_t n=p.wide.size();p.few.resize(n+((n+7)>>3));
        for(size_t i=0;i<n;++i){
            p.few[n+(i>>3)].cover[0][i&7]=static_cast<unsigned char>(~p.few[i].lamp);
            p.few[i].lamp=255;
        }
    }
    static bool giveCluster(const Part::Wide& w,const Part::Few& f,int k,P o,P e,double L,double pixel,double from,double far,int base,slim::List& to){
        const P lo{w.side[0][k],w.side[1][k],w.side[2][k]},hi{w.side[3][k],w.side[4][k],w.side[5][k]},h=(hi-lo)*.5,c=(lo+hi)*.5-o;const double way=c.dot(e),foot=way*pixel,at=(way-(std::abs(e.x)*h.x+std::abs(e.y)*h.y+std::abs(e.z)*h.z))/L;if(!(way>0)||!(at>from)||!(at<far))return false;
        const P p1=e.cross(std::abs(e.y)<.9?P{0,1,0}:P{1,0,0}).unit(),p2=e.cross(p1);double part=1;
        for(const P& q:{p1,p2}){const double off=std::abs(c.dot(q)),half=std::max(1e-9,std::abs(q.x)*h.x+std::abs(q.y)*h.y+std::abs(q.z)*h.z);part*=std::clamp((std::min(off+half,foot*.5)-std::max(off-half,-foot*.5))/(2*half),0.,1.);}if(!(part>0))return false;
        const auto cover=[&](int x){const double q=f.cover[x][k]*(1/255.);return q*q;};const P a{4*h.y*h.z*cover(0)*std::abs(e.x),4*h.x*h.z*cover(1)*std::abs(e.y),4*h.x*h.y*cover(2)*std::abs(e.z)};const double share=(a.x+a.y+a.z)*part/(foot*foot);if(!(share>5e-4))return false;
        const P n=P{e.x>0?-a.x:a.x,e.y>0?-a.y:a.y,e.z>0?-a.z:a.z}.unit();const double first=f.first[k]*(1/255.);
        bool recorded=false;for(int m=0;m<2;++m){const double s=share*(m?1-first:first);const int mat=f.mat[m][k];if(!(s>2e-4))continue;int j=to.n-1;for(;j>=base;--j){const slim::Seen& q=to.l[j];if(q.body.wide==0&&q.mat==mat&&std::abs(q.t-at)<.004*at)break;}
            recorded=true;if(j>=base){slim::Seen& q=to.l[j];q.t=(q.t*q.share+at*s)/(q.share+s);q.n=(q.n*q.share+n*s).unit();q.share+=s;}
            else if(to.n<slim::List::Most){slim::Seen& q=to.l[to.n++];q=slim::Seen{};q.t=at;q.share=s;q.n=n;q.colour=P{0,0,0};q.mat=mat;}}
        return recorded;
    }

    static bool clustered(const Part& q){return q.few.size()>q.wide.size();}
        static bool& keepTwo(){static bool k=false;return k;}      // only the test program sets it
#endif
    void finish(Part& p)const{
        names(p);p.least=1e30;for(const Solid& q:p.solid)if((q.kind==Box||q.kind==Cylinder||q.kind==Oval)&&slimMat(q.mat))p.least=std::min(p.least,2*std::min({q.h.x,q.h.y,q.h.z}));for(const Copy& c:p.copy)p.least=std::min(p.least,part[size_t(c.part)].least*std::min({c.sx,c.sy,c.sz}));
        std::vector<Box3> b;p.order.clear();p.two.clear();p.box={};
        for(size_t i=0;i<p.solid.size();++i){const P e=p.solid[i].reach();Box3 q;q.add(p.solid[i].c-e,p.solid[i].c+e);b.push_back(q);p.order.push_back(int(i));}
        for(size_t i=0;i<p.copy.size();++i){b.push_back(bounds(p.copy[i]));p.order.push_back(int(p.solid.size()+i));}
        for(const auto& q:b)p.box.add(q.lo,q.hi);if(b.empty())p.box={{0,0,0},{0,0,0}};
        if(!b.empty())split(p,b,0,int(b.size()));if(slitshut::on())joints(p,b);
        for(int& i:p.order)if(i>=int(p.solid.size()))i=-1-(i-int(p.solid.size()));
#ifdef __AVX2__
        if(eightOn())widen(p,b);if(thinSum())sums(p);
#endif
    }
    // The tree of two over the boxes b, the same numbers as sorting anew in every box: the three orders (middle, then number) are made once; dividing them keeps each half in order.
    struct Splitter {
        Part& p;const std::vector<Box3>& b;int solids;std::vector<int> ord[3],turn;std::vector<double> right;std::vector<char> low;std::atomic<int> spare{0};
        static double area(const Box3& q){const P h=q.hi-q.lo;return h.x*h.y+h.y*h.z+h.z*h.x;}
        Splitter(Part& p_,const std::vector<Box3>& b_):p(p_),b(b_),solids(int(p_.solid.size())),turn(b_.size()),right(b_.size()),low(b_.size()){
            const size_t n=b.size();const bool large=n>40000;if(large)spare=int(std::min(8u,std::max(1u,std::thread::hardware_concurrency())))-1;
            const auto one=[&](int k){std::vector<std::pair<double,int>> s(n);for(size_t i=0;i<n;++i){const P u=b[i].lo+b[i].hi;s[i]={k==0?u.x:k==1?u.y:u.z,int(i)};}
                std::sort(s.begin(),s.end(),[](const auto& x,const auto& y){return x.first<y.first||(x.first==y.first&&x.second<y.second);});ord[k].resize(n);for(size_t i=0;i<n;++i)ord[k][i]=s[i].second;};
            if(large){std::thread x([&]{one(0);}),y([&]{one(1);});one(2);x.join();y.join();}else for(int k=0;k<3;++k)one(k);
        }
        // from: the order in which the box above left them, -1 at the top
        int go(std::vector<Part::Node>& two,int a,int e,int depth,int from){
            const auto at=[&](int i){return from<0?i:ord[from][size_t(i)];};
            const int me=int(two.size());two.push_back({});Box3 all;for(int i=a;i<e;++i){const auto& q=b[size_t(at(i))];all.add(q.lo,q.hi);}
            Part::Node n{{float(all.lo.x-.005),float(all.lo.y-.005),float(all.lo.z-.005)},{float(all.hi.x+.005),float(all.hi.y+.005),float(all.hi.z+.005)},a,a-e};
            if(e-a>2||(e-a==2&&std::max(at(a),at(a+1))>=solids)){      // a copy stands alone in its leaf: looking into it costs far more than one more box
                int m=(a+e)/2,axis=0;double best=1e300;
                for(int k=0;k<3;++k){const int* o=ord[k].data();Box3 r;double w=0;for(int i=e-1;i>a;--i){const auto& q=b[size_t(o[i])];r.add(q.lo,q.hi);w+=o[i]<solids?1.:6.;right[size_t(i)]=area(r)*w;}
                    Box3 l;w=0;for(int i=a;i+1<e;++i){const auto& q=b[size_t(o[i])];l.add(q.lo,q.hi);w+=o[i]<solids?1.:6.;const double c=area(l)*w+right[size_t(i+1)];if(c<best)best=c,m=i+1,axis=k;}}
                if(depth>40)m=(a+e)/2;      // depth: the way down must fit into trace()
                for(int i=a;i<e;++i)low[size_t(ord[axis][size_t(i)])]=i<m;
                for(int k=0;k<3;++k)if(k!=axis){int* o=ord[k].data();int x=a,y=m;for(int i=a;i<e;++i)(low[size_t(o[i])]?turn[size_t(x++)]:turn[size_t(y++)])=o[i];std::copy(turn.begin()+a,turn.begin()+e,o+a);}
                bool apart=false;if(std::min(m-a,e-m)>4000){if(spare.fetch_sub(1)>0)apart=true;else spare.fetch_add(1);}
                if(apart){std::vector<Part::Node> l,r;std::thread other([&]{go(l,a,m,depth+1,axis);});go(r,m,e,depth+1,axis);other.join();spare.fetch_add(1);
                    const auto join=[&](const std::vector<Part::Node>& from_){const int first=int(two.size());for(Part::Node q:from_){if(q.b>=0){q.a+=first;q.b+=first;}two.push_back(q);}return first;};n.a=join(l);n.b=join(r);}
                else{n.a=go(two,a,m,depth+1,axis);n.b=go(two,m,e,depth+1,axis);}
            }else for(int i=a;i<e;++i)p.order[size_t(i)]=at(i);
            two[size_t(me)]=n;return me;
        }
    };
    // PERI_CIV_JOINTS: finds the narrow gaps between boxes that stand side by side in one face with a body behind the gap, and notes their width in both boxes. Every part of every place comes through here.
    static void joints(Part& p,std::vector<Box3>& b){
        constexpr double most=.08;const int solids=int(p.solid.size());std::vector<int> near,back;std::vector<double> code(size_t(solids),0);
        const auto plain=[](const Solid& s){if(s.kind==Loft)return true;if(s.kind!=Box)return false;for(double x:s.s)if(x!=0)return false;return true;};
        const auto look=[&](const Box3& q,std::vector<int>& to){to.clear();int st[128],n=0;st[n++]=0;while(n){const Part::Node& c=p.two[size_t(st[--n])];if(c.lo[0]>q.hi.x||c.hi[0]<q.lo.x||c.lo[1]>q.hi.y||c.hi[1]<q.lo.y||c.lo[2]>q.hi.z||c.hi[2]<q.lo.z)continue;
            if(c.b>=0){if(n+2>128)return;st[n++]=c.a;st[n++]=c.b;}else for(int i=c.a;i<c.a-c.b;++i)if(p.order[size_t(i)]<solids)to.push_back(p.order[size_t(i)]);}};
        for(int i=0;i<solids;++i){const Solid& s=p.solid[size_t(i)];if(!plain(s))continue;const P e=s.reach(),m{most,most,most};Box3 q;q.add(s.c-e-m,s.c+e+m);look(q,near);
            double gap[3][3][2]{},cover[3][3][2]{};            // [out of the wall][along][towards minus, plus]; cover: how much of that side has a neighbour this near
            for(int k:near){if(k==i)continue;const Solid& o=p.solid[size_t(k)];if(!plain(o)||std::abs(s.u.dot(o.u))<.99999||std::abs(s.v.dot(o.v))<.99999)continue;const P d=o.c-s.c;const double D[3]{d.dot(s.u),d.dot(s.v),d.dot(s.w)};
                for(int a=0;a<3;++a){const double sa=slitshut::of(s.h,a),oa=slitshut::of(o.h,a),g=std::abs(D[a])-sa-oa;if(!(g>5e-4&&g<=most)||std::min(sa,oa)<1.5*g)continue;
                    for(int out=0;out<3;++out){if(out==a)continue;const int c=3-a-out;const auto over=[&](int x){const double S=slitshut::of(s.h,x),O=slitshut::of(o.h,x);return std::min(S,D[x]+O)-std::max(-S,D[x]-O);};
                        const double beside=over(c);if(beside<std::min(slitshut::of(s.h,c),slitshut::of(o.h,c))*.4||over(out)<=0)continue;const int to_=D[a]>0;const double so=slitshut::of(s.h,out),oo=slitshut::of(o.h,out);
                        for(int side:{-1,1}){if(std::abs(D[out]+side*oo-side*so)>.06)continue;            // faces nearly level on this side
                            const double mid=(std::max(-slitshut::of(s.h,c),D[c]-slitshut::of(o.h,c))+std::min(slitshut::of(s.h,c),D[c]+slitshut::of(o.h,c)))/2,deep=side*std::min(so,side*D[out]+oo);      // a point in the gap, a little behind the lower face; behind it must be a body within 60 cm
                            const P root=s.c+slitshut::axis(s,a)*((D[a]>0?1:-1)*(sa+g/2))+slitshut::axis(s,c)*mid+slitshut::axis(s,out)*deep,way=slitshut::axis(s,out)*double(-side);Box3 r;r.add(root,root);r.add(root+way*.6,root+way*.6);look(r,back);bool shut=false;
                            for(int x:back){double t;P n;if(x!=i&&x!=k&&meet(p.solid[size_t(x)],root,way,-.0005,.6,t,n)){shut=true;break;}}
                            if(!shut&&g<=.07*2*std::min(sa,oa))shut=true;            // facing stones and slabs whose wall is another part: the gap is a small share of the stone, so it is a joint and no opening
                            if(shut){gap[out][a][to_]=std::max(gap[out][a][to_],g);cover[out][a][to_]+=beside*(2*so-over(out)<=.075?2*so:over(out));break;}}}}}
            for(int out=0;out<3;++out)for(int a=0;a<3;++a)if(out!=a)for(int e_=0;e_<2;++e_)if(cover[out][a][e_]<.8*4*slitshut::of(s.h,3-a-out)*slitshut::of(s.h,out))gap[out][a][e_]=0;      // a side that is partly free is seen: it is no joint
            int best=-1;double sum=0;for(int out=0;out<3;++out){double w=0;for(int a=0;a<3;++a)if(a!=out)for(double g:gap[out][a])w+=(g>0)+g;if(w>sum+1e-9||(best>=0&&w>sum-1e-9&&slitshut::of(s.h,out)<slitshut::of(s.h,best)))sum=std::max(w,sum),best=out;}      // a single row of boards has its gaps in the front and in the top edge: the face is across the thinnest way
            if(best>=0){const double *x=gap[best][best==0?1:0],*y=gap[best][best==2?1:2];code[size_t(i)]=slitshut::code(best,std::max(x[0],x[1]),std::max(y[0],y[1]),(x[0]>0)+2*(x[1]>0)+4*(y[0]>0)+8*(y[1]>0));}}
        size_t n=0;for(int i=0;i<solids;++i)if(code[size_t(i)]>0){++n;int out;double g,h;slitshut::read(code[size_t(i)],out,g,h);const double w=.51*std::max(g,h);b[size_t(i)].lo=b[size_t(i)].lo-P{w,w,w};b[size_t(i)].hi=b[size_t(i)].hi+P{w,w,w};p.box.add(b[size_t(i)].lo,b[size_t(i)].hi);}
        if(n)for(size_t k=p.two.size();k-->0;){Part::Node& c=p.two[k];const auto take=[&](const float* lo,const float* hi){for(int x=0;x<3;++x){c.lo[x]=std::min(c.lo[x],lo[x]);c.hi[x]=std::max(c.hi[x],hi[x]);}};
            if(c.b>=0){take(p.two[size_t(c.a)].lo,p.two[size_t(c.a)].hi);take(p.two[size_t(c.b)].lo,p.two[size_t(c.b)].hi);}else for(int i=c.a;i<c.a-c.b;++i){const Box3& q=b[size_t(p.order[size_t(i)])];const float lo[3]{float(q.lo.x-.005),float(q.lo.y-.005),float(q.lo.z-.005)},hi[3]{float(q.hi.x+.005),float(q.hi.y+.005),float(q.hi.z+.005)};take(lo,hi);}}
        p.gap.clear();if(n)p.gap=std::move(code);
        static const bool tell=[]{const char* q=std::getenv("PERI_CIV_JOINTS_COUNT");return q&&*q=='1';}();if(tell&&n)std::fprintf(stderr,"PERI_CIV_JOINTS part of %d bodies: %zu with narrow gaps\n",solids,n);
    }
    static int split(Part& p,const std::vector<Box3>& b,int a,int e,int depth=0){return Splitter(p,b).go(p.two,a,e,depth,-1);}      // for the whole list only: a=0, e=all. Threads are joined on return, children stand after their box
    struct Tight {float lo[3]{1e38f,1e38f,1e38f},hi[3]{-1e38f,-1e38f,-1e38f};void add(const float* l,const float* h){for(int s=0;s<3;++s){lo[s]=std::min(lo[s],l[s]);hi[s]=std::max(hi[s],h[s]);}}};
    struct Slope {double x,y,z;explicit Slope(P d){const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};x=inv(d.x);y=inv(d.y);z=inv(d.z);}};
    // Where the ray stands in each part on the way down. was: place in order of the nearest hit so far, now: the place being looked at.
    struct Way {const Way* up;const Part* q;P o,d;double from;int was=-1,now=-1;};
#ifdef __AVX2__
    // Only when two distances are exactly equal: would the walk of two boxes have come to `now` before `was`? Then its rules decide: the first one stays, except that a Tube also wins at the same distance.
    bool sooner(const Way* w)const{
        while(w&&w->was<0)w=w->up;if(!w)return false;if(w->now==w->was)return false;const Part& q=*w->q;const P o=w->o,d=w->d;const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);
        const auto enter=[&](const Tight& c){const double ax=(c.lo[0]-o.x)*ix,bx=(c.hi[0]-o.x)*ix,ay=(c.lo[1]-o.y)*iy,by=(c.hi[1]-o.y)*iy,az=(c.lo[2]-o.z)*iz,bz=(c.hi[2]-o.z)*iz;return std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),w->from});};
        for(int i=0;;){
            const Part::Wide& c=q.wide[size_t(i)];const unsigned cut=c.cut;const int n=c.many();int x=0,y=0,begin[8];
            for(int k=0;k<n;++k){int f=c.child[k];while(f>=0)f=q.wide[size_t(f)].child[0];begin[k]=(~f)>>2;if(begin[k]<=w->now&&(begin[x]>w->now||begin[k]>begin[x]))x=k;if(begin[k]<=w->was&&(begin[y]>w->was||begin[k]>begin[y]))y=k;}
            if(x==y){if(c.child[x]<0)return w->now<w->was;i=c.child[x];continue;}
            const auto up=[&](int k){return int(cut>>(3*(k-1))&7u);};const int first=x;while(true){if(x>y){const int u=up(x);if(u==y)break;x=u;}else{const int u=up(y);if(u==x)break;y=u;}}
            const int step=std::max(x,y),left=std::min(x,y);if(c.inLeaf(step))return w->now<w->was;Tight a,b;for(int k=0;k<n;++k){int m=k;while(m>step)m=up(m);if(m==left)before(q,c,k,a);else if(m==step)before(q,c,k,b);}
            int m=first;while(m>step)m=up(m);const bool right=m==step;return enter(a)<=enter(b)?!right:right;
        }
    }
    // Does the ray (widened by r) pass the box which the tree of two had round these bodies? The very arithmetic of that tree; its larger boxes contain this one, so they need not be asked.
    Tight leafBox(const Part& q,int a,int end)const{Tight t;for(int i=a;i<end;++i)body(q,i,t);return t;}
    bool stands(const Part& q,int a,int end,P o,P d,double r,double from,double far)const{return stands(q,a,end,o,Slope(d),r,from,far);}
    bool stands(const Part& q,int a,int end,P o,const Slope& d,double r,double from,double far)const{
        const Tight c=leafBox(q,a,end);const double ix=d.x,iy=d.y,iz=d.z;
        const double ax=(c.lo[0]-r-o.x)*ix,bx=(c.hi[0]+r-o.x)*ix,ay=(c.lo[1]-r-o.y)*iy,by=(c.hi[1]+r-o.y)*iy,az=(c.lo[2]-r-o.z)*iz,bz=(c.hi[2]+r-o.z)*iz;
        return !(std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from})>std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far}));
    }
    void body(const Part& q,int i,Tight& to)const{
        const int j=q.order[size_t(i)];Box3 b;if(j>=0){const Solid& s=q.solid[size_t(j)];const P e=s.reach();b.add(s.c-e,s.c+e);}else b=bounds(q.copy[size_t(-1-j)]);
        const auto pad=[](double){return .005;};const float l[3]={float(b.lo.x-pad(b.lo.x)),float(b.lo.y-pad(b.lo.y)),float(b.lo.z-pad(b.lo.z))},h[3]={float(b.hi.x+pad(b.hi.x)),float(b.hi.y+pad(b.hi.y)),float(b.hi.z+pad(b.hi.z))};to.add(l,h);
    }
    // The box as the tree of two had it, for equal distances only. tight() is the box in the node, for everybody else.
    static void before(const Part& q,const Part::Wide& c,int k,Tight& to){if(!q.loose.empty()){const int at=int(&c-q.wide.data())*8+k;const auto it=std::lower_bound(q.loose.begin(),q.loose.end(),at,[](const Part::Loose& a,int b){return a.at<b;});if(it!=q.loose.end()&&it->at==at){to.add(it->lo,it->hi);return;}}tight(q,c,k,to);}
    static void tight(const Part&,const Part::Wide& c,int k,Tight& to){const float l[3]={c.side[0][k],c.side[1][k],c.side[2][k]},h[3]={c.side[3][k],c.side[4][k],c.side[5][k]};to.add(l,h);}
    // The same question as stands(), asked of the box in the node.
    static bool passes(const Part::Wide& c,int k,P o,const Slope& d,double r,double from,double far){
        const double ax=(c.side[0][k]-r-o.x)*d.x,bx=(c.side[3][k]+r-o.x)*d.x,ay=(c.side[1][k]-r-o.y)*d.y,by=(c.side[4][k]+r-o.y)*d.y,az=(c.side[2][k]-r-o.z)*d.z,bz=(c.side[5][k]+r-o.z)*d.z;
        return !(std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from})>std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far}));
    }
    bool wins(const Solid& s,const Found& h,const Way* w)const{if(!h.what)return s.kind==Tube;return sooner(w)?h.what->kind!=Tube:s.kind==Tube;}

    // A clipped view of at most two branch levels in the original BVH.
    // The parent lane remains present even when we also pack its children.
    // Sort parents first, then each child group locally, as in plain8.
    struct Wedge {
        Part::Wide front;
        unsigned rootMask,inside[8];
        P pin;
        float limit;
        int count;
        bool empty;
        __attribute__((noinline)) void locate(const Part& q,unsigned oct,double max_){
            constexpr double spread=3.;
            limit=max_<=8.?8.f:40.f;
            // Even the padded float query is inside this octant box for
            // |o| < 10000 and |d|^2 < 1.02. Retain the original leaf box.
            const double pad=spread+.012,far=pad+limit*1.022;
            auto cut=[&](int k,double v,bool positive,const Part::Wide& w){
                auto l=_mm256_cmp_ps(_mm256_load_ps(w.side[k]),_mm256_set1_ps(float(v+(positive?far:pad))),_CMP_LE_OQ);
                auto h=_mm256_cmp_ps(_mm256_load_ps(w.side[k+3]),_mm256_set1_ps(float(v-(positive?pad:far))),_CMP_GE_OQ);
                return _mm256_and_ps(l,h);
            };
            auto test=[&](int deep){
                auto& w=q.wide[size_t(deep)];
                auto c=_mm256_and_ps(cut(0,pin.x,oct&1,w),cut(1,pin.y,oct&2,w));
                return unsigned(_mm256_movemask_ps(_mm256_and_ps(c,cut(2,pin.z,oct&4,w))));
            };
            empty=true;
            int root=0;
            unsigned mask=test(0);
            for(int depth=0;depth<18&&mask&&!(mask&(mask-1));++depth){
                int v=q.wide[size_t(root)].child[__builtin_ctz(mask)];
                if(v<0)break;
                mask=test(root=v);
            }
            if(!mask)return;
            const auto& original=q.wide[size_t(root)];
            int n=0;
            // Only a unique internal child can bypass its parent. The
            // admitted test at construction requires full containment.
            auto descend=[&](int next){
                    for(int depth=0;depth<16;++depth){
                        unsigned c=test(next);
                        if(!c)return -1;
                        if(c&(c-1))break;
                        int k=q.wide[size_t(next)].child[__builtin_ctz(c)];
                        if(k<0)break;
                        next=k;
                    }
                    return next;
            };
            for(unsigned bits=mask;bits;bits&=bits-1){
                int i=__builtin_ctz(bits);
                int next=original.child[i];
                if(next<0)next=~(root*8+i);
                else if((next=descend(next))<0)continue;
                for(int j=0;j<6;++j)front.side[j][n]=original.side[j][i];
                front.child[n++]=next;
            }
            if(!n)return;
            int roots=n;
            rootMask=(1u<<n)-1;
            for(int i=0;i<roots;++i){
                inside[i]=0;int next=front.child[i];
                if(n>=8||next<0)continue;
                unsigned c=test(next);
                if(__builtin_popcount(c)>8-n)continue;
                auto& w=q.wide[size_t(next)];
                // Bit eight marks an expanded parent even if all of its
                // descendants were outside the octant and the mask is empty.
                inside[i]=0x100u;
                for(;c;c&=c-1){
                    int j=__builtin_ctz(c);
                    int k=w.child[j];
                    if(k<0)k=~(next*8+j);
                    else if((k=descend(k))<0)continue;
                    for(int axis=0;axis<6;++axis)front.side[axis][n]=w.side[axis][j];
                    inside[i]|=1u<<n;
                    front.child[n++]=k;
                }
            }
            for(int i=n;i<8;++i)for(int j=0;j<3;++j)front.side[j][i]=1e38f,front.side[j+3][i]=-1e38f;
            front.cut=unsigned(n)<<24;
            empty=false;
        }
    };
    static Wedge* wedge(const Part& q,P o,P d,double far){
        static thread_local Wedge map[8];
        static thread_local P anchor;
        static thread_local uint64_t current;
        static thread_local unsigned misses;
        uint64_t serial;
        std::memcpy(&serial,reinterpret_cast<const unsigned char*>(&q.wide[0])+240,8);
        if((serial>>48)!=0x562b)return nullptr;
        P e=anchor-o;
        if(current!=serial||e.dot(e)>=9.){
            if(current!=serial||++misses>=5){
                anchor=o;current=serial;misses=0;
                for(auto& m:map)m.count=0,m.limit=0;
            }
            return nullptr;
        }
        misses=0;
        unsigned oct=(d.x>-1.e-14)+2*(d.y>-1.e-14)+4*(d.z>-1.e-14);
        auto& m=map[oct];
        if(!(far<=m.limit)){
            if(++m.count<4)return nullptr;
            m.pin=anchor;
            m.locate(q,oct,far);
        }
        return &m;
    }
    template<bool any, bool slice=false>
    __attribute__((noinline)) bool plain8(const Part& q,[[maybe_unused]] int which,P o,P d,double from,Found& h,unsigned key,const Way* up,int first=0,const Wedge* start=nullptr)const{
        const double thin_=0,long_=thin_>0?d.size():1;const P along_=d*(1/long_);slim::List* const take_=thin_>0?slim::take:nullptr;const double wide_=take_&&q.least<slim::wide()*thin_*h.t*long_?thin_*long_*.5:0;
        const Slope slope(d);struct Next{int i;float t;} st[WAITS+8];int n=0;bool found=false;Way me{up,&q,o,d,from};const bool sum_=wide_>0&&!q.few.empty()&&!clustered(q);const int base_=take_?take_->n:0;
        // One number more or less in the last place must never lose a body: near sides are counted from a start moved forward, far sides from one moved back, and the result gets room.
        const double od[3]={o.x,o.y,o.z},dd[3]={d.x,d.y,d.z};__m256 on[3],of[3],in[3],out[3],own[3];int near_[3];const bool small_=wide_>0&&thinFar();const __m256 dot_=_mm256_set1_ps(float(.03*2*wide_));      // wide_: half a dot at t = 1
        for(int k=0;k<3;++k){const double e=std::abs(dd[k])<1e-14?1e-14:dd[k],room=std::abs(od[k])*3e-7+1e-30;const bool neg=e<0;near_[k]=neg?k+3:k;in[k]=out[k]=own[k]=_mm256_set1_ps(float(1/e));if(wide_>0){const double m=std::abs(e),g=neg?-1:1;in[k]=_mm256_set1_ps(float(g/(m+wide_)));out[k]=_mm256_set1_ps(float(g/std::max(m-wide_,1e-12)));}on[k]=_mm256_set1_ps(float(neg?od[k]-room:od[k]+room));of[k]=_mm256_set1_ps(float(neg?od[k]+room:od[k]-room));}
        const __m256 least=_mm256_set1_ps(float(from)*.999999f),less=_mm256_set1_ps(.9999994f),more=_mm256_set1_ps(1.0000006f);
        const auto high=[](double t){return float(t)*1.0000002f;};float far_=high(h.t);
        if constexpr(slice){
                const Part::Wide& w=start->front;
                const auto lo=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]]),on[k]),in[k]);};
                const auto hi=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]>2?near_[k]-3:near_[k]+3]),of[k]),out[k]);};
                const __m256 a=_mm256_max_ps(_mm256_mul_ps(_mm256_max_ps(_mm256_max_ps(lo(0),lo(1)),lo(2)),less),least),b=_mm256_min_ps(_mm256_mul_ps(_mm256_min_ps(_mm256_min_ps(hi(0),hi(1)),hi(2)),more),_mm256_set1_ps(far_));
                unsigned in_=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(a,b,_CMP_LE_OQ)));if(!in_)return false;
#ifdef PERI_THIN_COUNT
                ++thinBoxes;
#endif

                alignas(32) float t[8];_mm256_store_ps(t,a);
                auto push=[&](unsigned mask){
                    const int base=n;
                    for(;mask;mask&=mask-1){
                        int k=__builtin_ctz(mask);float x=t[k];int j=n++;
                        while(j>base&&st[j-1].t<x){st[j]=st[j-1];--j;}
                        st[j]={w.child[k],x};
                    }
                };
                unsigned roots=in_&start->rootMask;
                int order[8],nr=0;
                for(;roots;roots&=roots-1){
                    int k=__builtin_ctz(roots);
                    int j=nr++;
                    while(j&&t[order[j-1]]<t[k]){order[j]=order[j-1];--j;}
                    order[j]=k;
                }
                for(int j=0;j<nr;++j){
                    int k=order[j];
                    unsigned bit=start->inside[k];
                    if(!bit)st[n++]={w.child[k],t[k]};
                    else push(in_&bit);
                }
        }else st[n++]={first,0.f};
        while(n){
            Next s_=st[--n];if(s_.t>far_)continue;
        again:
            if(s_.i>=0){
                const Part::Wide& w=q.wide[size_t(s_.i)];
                const auto lo=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]]),on[k]),in[k]);};
                const auto hi=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]>2?near_[k]-3:near_[k]+3]),of[k]),out[k]);};
                const auto child=[&](int k){return w.child[k]>=0?w.child[k]:~(s_.i*8+k);};
                const __m256 a=_mm256_max_ps(_mm256_mul_ps(_mm256_max_ps(_mm256_max_ps(lo(0),lo(1)),lo(2)),less),least),b=_mm256_min_ps(_mm256_mul_ps(_mm256_min_ps(_mm256_min_ps(hi(0),hi(1)),hi(2)),more),_mm256_set1_ps(far_));
                unsigned in_=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(a,b,_CMP_LE_OQ)));if(!in_)continue;
#ifdef PERI_THIN_COUNT
                ++thinBoxes;
#endif
                const int k0=__builtin_ctz(in_);in_&=in_-1;alignas(32) float t[8];
                // The only surviving child already passed a<=b<=far_.
                if(!in_){s_.i=child(k0);goto again;}
                _mm256_store_ps(t,a);const int base=n;st[n++]={child(k0),t[k0]};
                while(in_){const int k=__builtin_ctz(in_);in_&=in_-1;int j=n++;const float x=t[k];while(j>base&&st[j-1].t<x){st[j]=st[j-1];--j;}st[j]={child(k),x};}      // the nearest on top
                s_=st[--n];goto again;
            }
            const Part::Wide& in_node=q.wide[size_t((~s_.i)>>3)];const int slot=(~s_.i)&7,is=~in_node.child[slot];const struct {int a,b;} c{is>>2,-((is&3)+1)};const double had=h.t;
            for(int i=c.a;i<c.a-c.b;++i){me.now=i;
#ifdef PERI_THIN_COUNT
                ++thinBodies;
#endif
                const int k=q.order[i];
                if(k>=0){double t;P m;const Solid& s=q.solid[k];if(thin_>0&&slimMat(s.mat)&&!joined(q,k)){slim::Cover q_;if(slim::of(s,o,along_,long_,thin_,take_?&q_:nullptr)){if(take_&&q_.share>0&&q_.t>from&&q_.t<h.t)take_->add({q_.t,q_.share,q_.n,{0,0,0},s.mat,q_.body});continue;}}double to=h.t;if(!any){long long u;std::memcpy(&u,&to,8);++u;std::memcpy(&to,&u,8);}float slit=0;if((false&&((size_t(k)<q.gap.size()&&q.gap[size_t(k)]>0)||slitshut::marked(s))?slitshut::meet(s,size_t(k)<q.gap.size()?q.gap[size_t(k)]:0,o,d,from,to,t,m,slit):meet(s,o,d,from,to,t,m))&&(t<h.t||any||(t==h.t&&wins(s,h,&me)))&&passes(in_node,slot,o,slope,0,from,had)){h.slit=slit;me.was=i;h.t=t;h.n=m;h.mat=s.mat;if(houseOn())h.house=0;h.size=std::max({s.h.x,s.h.y,s.h.z});h.key=s.mat==Sheet||s.mat==Ashlar||s.mat==Lime?key:key*31u+s.name;h.local=o+d*t;h.what=&s;h.ld=d;h.owner=key;h.ln=m;h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};h.hit=found=true;if(any)return true;}}
                else{
                    const Copy& e=q.copy[-1-k];const P r=o-e.at;const double was=h.t;struct Back{P was;bool on;~Back(){if(on)slitshut::unit=was;}} back{slitshut::unit,false};if(back.on){const P& U=slitshut::unit;const auto l=[&](const P& x){return std::sqrt(x.x*x.x*U.x*U.x+x.y*x.y*U.y*U.y+x.z*x.z*U.z*U.z);};slitshut::unit={l(e.u)/std::abs(e.sx),l(e.v)/std::abs(e.sy),l(e.w)/std::abs(e.sz)};}
                    if(!(wide_>0)&&!passes(in_node,slot,o,slope,0,from,had))continue;const int before_=take_?take_->n:0;const bool inside_=walkPlain<any>(e.part,{r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz},{d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz},from,h,(key^e.seed)*2654435761u+e.name,&me);if(take_)for(int j=before_;j<take_->n;++j){slim::Seen& x=take_->l[j];x.n=(e.u*(x.n.x/e.sx)+e.v*(x.n.y/e.sy)+e.w*(x.n.z/e.sz)).unit();if(e.dress)x.mat=dressed(e.dress,x.mat);x.body.outward(e);}
                    if(inside_&&h.t<=was){me.was=i;
                        for(P& a:h.ax)a=e.u*a.x+e.v*a.y+e.w*a.z;
                        h.n=(e.u*(h.n.x/e.sx)+e.v*(h.n.y/e.sy)+e.w*(h.n.z/e.sz)).unit();if(e.dress)h.mat=dressed(e.dress,h.mat);if(e.house)h.house=e.house;found=true;if(any)return true;
                    }
                }
            }
            far_=high(h.t);
        }
        return found;
    }

    template<bool any>
    bool walkPlain(int which,P o,P d,double from,Found& h,unsigned key,const Way* up)const{
        const Part& q=part[size_t(which)];
        if(q.wide.empty())return trace(which,o,d,from,h,any,key,up);
        return plain8<any>(q,which,o,d,from,h,key,up);
    }

    struct DiscSlab {
        int near_[3],far_[3];
        __m256 on[3],off[3],short_[3],long_[3],bottom,top;
        bool ready(P o,const P* d,unsigned bits,double from,double far){
            if(!(o.dot(o)<1e20&&from>1.e-10))return false;
            const double eye[3]={o.x,o.y,o.z};
            double low[3]={1e30,1e30,1e30},high[3]={-1e30,-1e30,-1e30};
            for(unsigned left=bits;left;left&=left-1){
                const P t=d[__builtin_ctz(left)];if(!(t.dot(t)<1.e20))return false;
                const double dir[3]={t.x,t.y,t.z};
                for(int k=0;k<3;++k){
                    const double v=std::abs(dir[k])<1e-14?1e-14:dir[k];
                    low[k]=std::min(low[k],v);
                    high[k]=std::max(high[k],v);
                }
            }
            for(int k=0;k<3;++k){
                if((low[k]<0)!=(high[k]<0))return false;
                const bool neg=low[k]<0;
                near_[k]=neg?k+3:k;far_[k]=neg?k:k+3;
                short_[k]=_mm256_set1_ps(float(1/(neg?low[k]:high[k])));
                long_[k]=_mm256_set1_ps(float(1/(neg?high[k]:low[k])));
                const double room=std::abs(eye[k])*3e-7+1e-30;
                on[k]=_mm256_set1_ps(float(neg?eye[k]-room:eye[k]+room));
                off[k]=_mm256_set1_ps(float(neg?eye[k]+room:eye[k]-room));
            }
            bottom=_mm256_set1_ps(float(from)*.999999f);
            top=_mm256_set1_ps(float(far)*1.0000002f);
            return from>=0;
        }

        unsigned covers(const Part::Wide& w,__m256 hi)const{
            const auto back=[&](int k){
                return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[far_[k]]),off[k]),short_[k]);
            };
            const __m256 exit=_mm256_mul_ps(_mm256_min_ps(_mm256_min_ps(back(0),back(1)),back(2)),_mm256_set1_ps(1.0000006f));
            return unsigned(_mm256_movemask_ps(_mm256_cmp_ps(hi,exit,_CMP_LE_OQ)));
        }
        unsigned ask(const Part::Wide& w,__m256& vmin,__m256& vmax)const{
            const auto inner=[&](int k){return _mm256_sub_ps(_mm256_load_ps(w.side[near_[k]]),on[k]);};
            const auto outer=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[far_[k]]),off[k]),long_[k]);};
            const auto lo=[&](const __m256* v){
                const auto t=[&](int k){return _mm256_mul_ps(inner(k),v[k]);};
                return _mm256_max_ps(bottom,_mm256_mul_ps(_mm256_max_ps(_mm256_max_ps(t(0),t(1)),t(2)),_mm256_set1_ps(.9999994f)));
            };
            vmin=lo(short_);vmax=lo(long_);
            const __m256 high=_mm256_min_ps(top,_mm256_mul_ps(_mm256_min_ps(_mm256_min_ps(outer(0),outer(1)),outer(2)),_mm256_set1_ps(1.0000006f)));
            return unsigned(_mm256_movemask_ps(_mm256_cmp_ps(vmin,high,_CMP_LE_OQ)));
        }
    };
    __attribute__((noinline)) unsigned disc8(int which,P o,const P* directions,double from,double far,
                                            Found* state,unsigned key,unsigned live,const Way* up=nullptr)const{
        const Part& q=part[size_t(which)];
        const unsigned initial=live;
        const auto ordinary=[&](int root){
            for(unsigned todo=live;todo;todo&=todo-1){
                int j=__builtin_ctz(todo);
                bool hit=q.wide.empty()?trace(which,o,directions[j],from,state[j],true,key,up):
                                         plain8<true>(q,which,o,directions[j],from,state[j],key,up,root);
                if(hit)live&=~(1u<<j);
            }
        };
        DiscSlab span;
        if(q.wide.empty()||__builtin_popcount(live)<3||!admitted(q)||!span.ready(o,directions,live,from,far)){
            ordinary(0);return initial^live;
        }
        int st[WAITS];int n=0,id=0;
        for(;;){
            if(id>=0){
                const auto& w=q.wide[size_t(id)];
                __m256 keyMin,keyMax;
                unsigned mask=span.ask(w,keyMin,keyMax);
                const auto child=[&](int k){return w.child[k]<0?~(id*8+k):w.child[k];};
                if(mask&&!(mask&(mask-1))){id=child(__builtin_ctz(mask));continue;}
                if(mask){
                    alignas(32) float lo[8],hi[8];
                    _mm256_store_ps(lo,keyMin);_mm256_store_ps(hi,keyMax);
                    const int start=n;
                    for(;mask;mask&=mask-1){
                        const int k=__builtin_ctz(mask);
                        int j=n++;
                        while(j>start&&lo[st[j-1]]<lo[k]){st[j]=st[j-1];--j;}
                        st[j]=k;
                    }
                    bool ordered=true;
                    for(int i=start+1;i<n;++i){
                        const int early=st[i],late=st[i-1];
                        if(hi[early]>lo[late]||(hi[early]==lo[late]&&early<late)){ordered=false;break;}
                    }
                    if(!ordered){n=start;ordinary(id);}
                    else for(int i=start;i<n;++i)st[i]=child(st[i]);
                }
            }else{
                const auto& w=q.wide[size_t((~id)>>3)];
                const int slot=(~id)&7,end=~w.child[slot];
                unsigned allowed=0;
                for(unsigned todo=live;todo;todo&=todo-1){
                    const int j=__builtin_ctz(todo);
                    if(passes(w,slot,o,Slope(directions[j]),0,from,far))allowed|=1u<<j;
                }
                for(int i=end>>2;allowed&&i<=(end>>2)+(end&3);++i){
                    const int k=q.order[size_t(i)];
                    if(k>=0){
                        const auto& s=q.solid[size_t(k)];
                        for(unsigned todo=allowed;todo;todo&=todo-1){
                            const int j=__builtin_ctz(todo);const P d=directions[j];double t;P m;
                            if(!meet(s,o,d,from,far,t,m))continue;
                            auto& h=state[j];
                            h.slit=0;h.t=t;h.n=m;h.mat=s.mat;
                            if(houseOn())h.house=0;
                            h.size=std::max({s.h.x,s.h.y,s.h.z});
                            h.key=s.mat==Sheet||s.mat==Ashlar||s.mat==Lime?key:key*31u+s.name;
                            h.local=o+d*t;h.what=&s;h.ld=d;h.owner=key;h.ln=m;
                            h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};h.hit=true;
                            allowed&=~(1u<<j);live&=~(1u<<j);
                        }
                    }else{
                        const Copy& e=q.copy[size_t(~k)];const P r=o-e.at;
                        P child[8];
                        for(unsigned todo=allowed;todo;todo&=todo-1){
                            const int j=__builtin_ctz(todo);const P d=directions[j];
                            child[j]={d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz};
                        }
                        const unsigned hit=disc8(e.part,{r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz},
                            child,from,far,state,(key^e.seed)*2654435761u+e.name,allowed,up);
                        live&=~hit;allowed&=~hit;
                        for(unsigned todo=hit;todo;todo&=todo-1){
                            auto& h=state[__builtin_ctz(todo)];
                            for(P& a:h.ax)a=e.u*a.x+e.v*a.y+e.w*a.z;
                            h.n=(e.u*(h.n.x/e.sx)+e.v*(h.n.y/e.sy)+e.w*(h.n.z/e.sz)).unit();
                            if(e.dress)h.mat=dressed(e.dress,h.mat);
                            if(e.house)h.house=e.house;
                        }
                    }
                }
            }
            if(!live||!n)return initial^live;
            id=st[--n];
        }
    }

    static inline bool mobileRoot(){
        static const bool choose=[](){
            const char* a=std::getenv("PERI_CIV_AFLOAT");
            const char* w=std::getenv("PERI_CIV_WASH");
            return a&&*a&&*a!='0'&&!(w&&*w&&*w!='0');
        }();
        return choose;
    }
    struct RaySet {
        struct Order {P dir[8];unsigned count;};
        Order pattern[4];
        unsigned replacement,id,next,hit;
        uint64_t stamp;
        P at;
        double from,far;
        unsigned seed;
        bool active;
        Found sample[8];
        static bool same(P a,P b){
            static_assert(sizeof(P)==24);
            return !std::memcmp(&a,&b,sizeof(P));
        }
        int deliver(unsigned j,Found& h){
            if(!(hit&(1u<<j)))return 0;
            h=sample[j];return 1;
        }
    };
    int sequence(const Part& q,int which,P o,P d,double from,Found& h,unsigned key)const{
        static thread_local RaySet w;
        uint64_t stamp;
        std::memcpy(&stamp,reinterpret_cast<const unsigned char*>(&q.wide[0])+240,8);
        if((stamp>>48)!=0x562b||h.hit||h.what||h.id||h.house||
           !(h.t>from&&h.t<1.e9&&from>=0&&d.dot(d)<1.02&&d.dot(d)>.98))return -1;
        if(stamp==w.stamp&&w.seed==key&&w.from==from&&w.far==h.t&&
           w.next<8&&RaySet::same(w.at,o)){
            auto& p=w.pattern[w.id];
            const unsigned j=w.next;
            if(w.active&&j<p.count&&RaySet::same(p.dir[j],d)){
                ++w.next;
                return w.deliver(j,h);
            }
            const auto v=p.dir[0]-d;
            if(v.dot(v)>0&&v.dot(v)<.00065){
                p.dir[j]=d;p.count=w.next=j+1;w.active=false;return -1;
            }
        }
        w.at=o;w.stamp=stamp;w.seed=key;w.from=from;w.far=h.t;w.next=1;w.active=false;
        for(unsigned j=0;j<4;++j){
            auto& p=w.pattern[j];
            if(!p.count||!RaySet::same(p.dir[0],d))continue;
            if(p.count<3){w.id=j;return -1;}
            w.id=j;
            for(unsigned k=0;k<p.count;++k){auto& y=w.sample[k];y.t=h.t;y.what=nullptr;y.hit=false;y.house=0;}
            w.hit=disc8(which,o,p.dir,from,h.t,w.sample,key,(1u<<p.count)-1);
            w.active=true;
            return w.deliver(0,h);
        }
        w.id=w.replacement++&3;
        auto& p=w.pattern[w.id];p.count=1;p.dir[0]=d;return -1;
    }

    struct SpanPlan {
        enum {Limit=20};uint64_t mark_=0;
        int list[Limit],n,visits;
        float first[Limit],last_[Limit];
        bool leaf(int i,int slot,float a,float b){
            if(n>=Limit)return false;
            first[n]=a;last_[n]=b;list[n++]=~(i*8+slot);return true;
        }
        uint64_t stamp;
        P at,lo,hi,last;
        double reach,start;
        unsigned delay;
        bool valid;
        bool save(int j){
            if(n>=Limit)return false;
            list[n++]=j;return true;
        }
        bool filter(const Part& q,int i,const DiscSlab& all,float minSize){
            if(++visits>48)return false;
            const auto& w=q.wide[size_t(i)];
            __m256 least,most;
            unsigned sel=all.ask(w,least,most);
            if(!sel)return true;
            if(!(floorSize(w,228)>=minSize))return save(i);
            int k=__builtin_ctz(sel);
            alignas(32) float near_[8],far_[8];
            _mm256_store_ps(near_,least);_mm256_store_ps(far_,most);
            if(!(sel&(sel-1))){
                if(w.child[k]<0)return (all.covers(w,most)&sel)?leaf(i,k,near_[k],far_[k]):save(i);
                return filter(q,w.child[k],all,minSize);
            }
            unsigned need=0;
            int children[8],len=0;
            for(;sel;sel&=sel-1){
                k=__builtin_ctz(sel);
                if(w.child[k]<0)need|=1u<<k;
                int j=len++;
                while(j>0&&near_[children[j-1]]<near_[k]){children[j]=children[j-1];--j;}
                children[j]=k;
            }
            for(int j=1;j<len;++j){
                const int next=children[j],lastChild=children[j-1];
                if(far_[next]>near_[lastChild]||(far_[next]==near_[lastChild]&&next<lastChild))return save(i);
            }
            if(need&&(need&all.covers(w,most))!=need)return save(i);
            for(int j=0;j<len;++j){
                const int slot=children[j],id=w.child[slot];
                if(!(id<0?leaf(i,slot,near_[slot],far_[slot]):filter(q,id,all,minSize)))return false;
            }
            return true;
        }
        bool prepare(const Part& q,uint64_t mark,P o,P d,double from,double far){
            const P delta=d-last;last=d;
            if(mark!=stamp||at.x!=o.x||at.y!=o.y||at.z!=o.z){
                stamp=mark;at=o;delay=0;valid=false;return false;
            }
            if(valid&&from==start&&far<=reach&&
               lo.x<=d.x&&lo.y<=d.y&&lo.z<=d.z&&d.x<=hi.x&&d.y<=hi.y&&d.z<=hi.z)return true;
            if(delay){--delay;return false;}
            const double advance=delta.dot(delta);
            if(!(advance>1.e-13&&advance<.000003&&far>from&&far<50000))return false;
            const P step=delta*26.;
            lo={d.x+std::min(0.,step.x)-.00064,d.y+std::min(0.,step.y)-.00064,d.z+std::min(0.,step.z)-.00064};
            hi={d.x+std::max(0.,step.x)+.00064,d.y+std::max(0.,step.y)+.00064,d.z+std::max(0.,step.z)+.00064};
            const P radius{.00068,.00068,.00068};
            const P rays[2]={lo-radius,hi+radius};
            start=from;reach=far*1.1+.2;
            n=visits=0;valid=false;
            DiscSlab band;
            const float floor=float(reach*.000038+.00002);
            if(!band.ready(o,rays,3u,from,reach)||!filter(q,0,band,floor*floor)||(n==1&&list[0]==0)){
                delay=13;return false;
            }
            ++mark_;valid=true;
            return true;
        }
    };
    __attribute__((noinline)) bool trace8(const Part& q,[[maybe_unused]] int which,P o,P d,double from,Found& h,bool any,unsigned key,const Way* up)const;

    // Estimate a lower bound for a projected pixel at this town using
    // distance to the complete root part in metres, not the current hit.
    // Choose only at a primary eye ray. Child copies keep the decision.
    bool distantEye(int which,P eye,double pixel)const {
        if(!slim::take || !(pixel>0))return false;
        constexpr double minPixel=4.;
        const Box3& b=part[size_t(which)].box;
        const auto axis=[](double x,double lo,double hi){return std::max({lo-x,x-hi,0.});};
        const P delta{axis(eye.x,b.lo.x,b.hi.x),axis(eye.y,b.lo.y,b.hi.y),axis(eye.z,b.lo.z,b.hi.z)};
        return delta.dot(delta)*(pixel*pixel)>=minPixel*minPixel;
    }
    bool traceDistant(int which,P o,P d,double from,Found& h,bool any=false,unsigned key=1,const Way* up=nullptr)const {
        const Part& q=part[size_t(which)];
        if(!q.wide.empty())return trace8Distant(q,which,o,d,from,h,any,key,up);
        return trace(which,o,d,from,h,any,key,up);
    }
    __attribute__((noinline)) bool trace8Distant(const Part& q,[[maybe_unused]] int which,P o,P d,double from,Found& h,bool any,unsigned key,const Way* up)const;

#endif
    static bool joined(const Part& q,int k){return slitshut::on()&&size_t(k)<q.gap.size()&&q.gap[size_t(k)]>0;}      // its gaps are closed by the joint cure
    // Every body the pixel touches between from and far that is thinner than the pixel: distance, share, side, material.
    void slims(int which,P o,P d,double from,double far,double pixel,slim::List& to)const{
        const Part& q=part[size_t(which)];const double L=d.size();if(q.least>=slim::wide()*pixel*far*L||to.n>=slim::List::Most)return;const P e=d*(1/L);const slim::Cone cone(o,d,pixel*L*.5);const int base_=to.n;
        const auto leaf=[&](int a,int end){for(int i=a;i<end;++i){const int k=q.order[size_t(i)];
            if(k>=0){const Solid& s=q.solid[size_t(k)];slim::Cover c;if(slimMat(s.mat)&&!joined(q,k)&&slim::of(s,o,e,L,pixel,&c)&&c.share>0&&c.t>from&&c.t<far)to.add({c.t,c.share,c.n,{0,0,0},s.mat,c.body});continue;}
            const Copy& g=q.copy[size_t(-1-k)];const P r=o-g.at;const int had=to.n;slims(g.part,{r.dot(g.u)/g.sx,r.dot(g.v)/g.sy,r.dot(g.w)/g.sz},{d.dot(g.u)/g.sx,d.dot(g.v)/g.sy,d.dot(g.w)/g.sz},from,far,pixel,to);
            for(int j=had;j<to.n;++j){slim::Seen& x=to.l[j];x.n=(g.u*(x.n.x/g.sx)+g.v*(x.n.y/g.sy)+g.w*(x.n.z/g.sz)).unit();if(g.dress)x.mat=dressed(g.dress,x.mat);x.body.outward(g);}}};
        int st[256],n=0;
#ifdef __AVX2__
        if(!q.wide.empty()){
            st[n++]=0;__m256 on[3],nr[3],fr[3];for(int k=0;k<3;++k){on[k]=_mm256_set1_ps(float(cone.o[k]));nr[k]=_mm256_set1_ps(float(cone.near_[k]));fr[k]=_mm256_set1_ps(float(cone.far_[k]));}
            const __m256 dot_=_mm256_set1_ps(float(.03*pixel*L));const auto tiny_=[&](const Part::Wide& w,__m256 a){if(!thinFar())return 0u;__m256 size=_mm256_setzero_ps();for(int k=0;k<3;++k){const __m256 e=_mm256_sub_ps(_mm256_load_ps(w.side[k+3]),_mm256_load_ps(w.side[k]));size=_mm256_add_ps(size,_mm256_mul_ps(e,e));}const __m256 foot=_mm256_mul_ps(a,dot_);return unsigned(_mm256_movemask_ps(_mm256_cmp_ps(size,_mm256_mul_ps(foot,foot),_CMP_LT_OQ)));};
            const auto sum_=[&](const Part::Wide& w,__m256 a,__m256 b){if(q.few.empty())return 0u;__m256 size=_mm256_setzero_ps();for(int k=0;k<3;++k){const __m256 e=_mm256_sub_ps(_mm256_load_ps(w.side[k+3]),_mm256_load_ps(w.side[k]));size=_mm256_add_ps(size,_mm256_mul_ps(e,e));}
                const __m256 foot=_mm256_mul_ps(a,_mm256_set1_ps(float(.5*pixel*L)));const Part::Few& f=q.few[size_t(&w-q.wide.data())];const unsigned less=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(size,_mm256_mul_ps(foot,foot),_CMP_LT_OQ)))&~unsigned(f.lamp)&((1u<<w.many())-1);
                for(unsigned in=less&unsigned(_mm256_movemask_ps(_mm256_cmp_ps(_mm256_mul_ps(a,_mm256_set1_ps(.999999f)),_mm256_mul_ps(b,_mm256_set1_ps(1.000001f)),_CMP_LE_OQ)));in;in&=in-1)give(w,f,__builtin_ctz(in),o,e,L,pixel,from,far,base_,to);return less;};
            while(n){const Part::Wide& w=q.wide[size_t(st[--n])];__m256 a=_mm256_set1_ps(float(from)*.99999f),b=_mm256_set1_ps(float(std::min(far,1e30))*1.00001f);
                for(int k=0;k<3;++k){const int x=cone.back[k]?k+3:k,y=cone.back[k]?k:k+3;a=_mm256_max_ps(a,_mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[x]),on[k]),nr[k]));b=_mm256_min_ps(b,_mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[y]),on[k]),fr[k]));}
                for(unsigned in=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(_mm256_mul_ps(a,_mm256_set1_ps(.999999f)),_mm256_mul_ps(b,_mm256_set1_ps(1.000001f)),_CMP_LE_OQ)))&~tiny_(w,a)&~sum_(w,a,b);in;in&=in-1){const int k=__builtin_ctz(in);if(k>=w.many())break;const int c=w.child[k];if(c>=0){if(n<256)st[n++]=c;}else{const int is=~c;leaf(is>>2,(is>>2)+(is&3)+1);}}}
            return;}
#endif
        if(q.two.empty())return;st[n++]=0;while(n){const auto& c=q.two[size_t(st[--n])];if(!cone.meets(c.lo,c.hi,from,far))continue;if(c.b>=0){if(n<254){st[n++]=c.a;st[n++]=c.b;}}else leaf(c.a,c.a-c.b);}
    }
    // The share of a beam foot metres wide that comes through from o along d. What stands within half its width of the start belongs to the place itself and does not count.
    double clear(int which,P o,P d,double from,double far,double foot)const{
        const Part& q=part[size_t(which)];if(q.wide.empty()||q.few.empty()){Found h;h.t=far;return trace(which,o,d,from,h,true)?0:1;}
        const double L=d.size(),F_=foot*L,r=F_*.5;const P e=d*(1/L),p1=e.cross(std::abs(e.y)<.9?P{0,1,0}:P{1,0,0}).unit(),p2=e.cross(p1);double left=1;
        const auto takes=[&](P c,P h,P a){const P w=c-o;const double way=w.dot(e);if(way<=0)return;double part_=std::min(1.,way/r);for(const P& x:{p1,p2}){const double off=std::abs(w.dot(x)),half=std::max(1e-9,std::abs(x.x)*h.x+std::abs(x.y)*h.y+std::abs(x.z)*h.z);part_*=std::clamp((std::min(off+half,r)-std::max(off-half,-r))/(2*half),0.,1.);}
            left*=1-std::min(1.,(a.x*std::abs(e.x)+a.y*std::abs(e.y)+a.z*std::abs(e.z))*part_/(F_*F_));};
        // One body: how far it reaches across the beam along two directions of its own shadow, and its area seen along the beam.
        const auto solid_=[&](const Solid& s){const P w=s.c-o;const double way=w.dot(e);if(way<=0)return;const P ax[3]={s.u,s.v,s.w};const double h[3]={s.h.x,s.h.y,s.h.z};int l=0;double most=-1;for(int i=0;i<3;++i){const double k=ax[i].dot(e),q=h[i]*h[i]*(1-k*k);if(q>most)most=q,l=i;}
            const P x=e.cross(ax[l]),s1=x.dot(x)>1e-9?x.unit():p1,s2=e.cross(s1);double part_=std::min(1.,way/r);for(const P& y:{s1,s2}){const double off=std::abs(w.dot(y)),half=std::max(1e-9,std::abs(ax[0].dot(y))*h[0]+std::abs(ax[1].dot(y))*h[1]+std::abs(ax[2].dot(y))*h[2]);part_*=std::clamp((std::min(off+half,r)-std::max(off-half,-r))/(2*half),0.,1.);}
            if(!(part_>0))return;float a[3];shown(s,a);left*=1-std::min(1.,(a[0]*std::abs(e.x)+a[1]*std::abs(e.y)+a[2]*std::abs(e.z))*part_/(F_*F_));};
        const double O[3]={o.x,o.y,o.z},D[3]={d.x,d.y,d.z};__m256 near_[3],far_[3],by[3];bool back[3];const float room=float(r*1.000001+1e-6*(std::abs(o.x)+std::abs(o.y)+std::abs(o.z))+1e-9);
        for(int k=0;k<3;++k){const double v=std::abs(D[k])<1e-14?1e-14:D[k];back[k]=v<0;by[k]=_mm256_set1_ps(float(1/v));near_[k]=_mm256_set1_ps(float(O[k])+(back[k]?-room:room));far_[k]=_mm256_set1_ps(float(O[k])-(back[k]?-room:room));}
        const __m256 small=_mm256_set1_ps(float(r*r*4)),low=_mm256_set1_ps(float(from)*.99999f),high=_mm256_set1_ps(float(std::min(far,1e30))*1.00001f);
        int st[256],n=0;st[n++]=0;
        while(n&&left>.02){const int at=st[--n];const Part::Wide& w=q.wide[size_t(at)];const Part::Few& f=q.few[size_t(at)];
            __m256 x=low,y=high,size=_mm256_setzero_ps();for(int k=0;k<3;++k){const __m256 lo=_mm256_load_ps(w.side[k]),hi=_mm256_load_ps(w.side[k+3]),e_=_mm256_sub_ps(hi,lo);size=_mm256_add_ps(size,_mm256_mul_ps(e_,e_));x=_mm256_max_ps(x,_mm256_mul_ps(_mm256_sub_ps(back[k]?hi:lo,near_[k]),by[k]));y=_mm256_min_ps(y,_mm256_mul_ps(_mm256_sub_ps(back[k]?lo:hi,far_[k]),by[k]));}
            const unsigned tiny=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(size,small,_CMP_LT_OQ)));
            for(unsigned in=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(_mm256_mul_ps(x,_mm256_set1_ps(.999999f)),_mm256_mul_ps(y,_mm256_set1_ps(1.000001f)),_CMP_LE_OQ)))&((1u<<w.many())-1);in&&left>.02;in&=in-1){const int k=__builtin_ctz(in);
                if(tiny>>k&1){const P lo{w.side[0][k],w.side[1][k],w.side[2][k]},hi{w.side[3][k],w.side[4][k],w.side[5][k]},h=(hi-lo)*.5;const auto cover=[&](int x){const double v=f.cover[x][k]*(1/255.);return v*v;};takes((lo+hi)*.5,h,{4*h.y*h.z*cover(0),4*h.x*h.z*cover(1),4*h.x*h.y*cover(2)});continue;}
                const int c=w.child[k];if(c>=0){if(n<256)st[n++]=c;continue;}
                for(int j=(~c)>>2,end=j+((~c)&3)+1;j<end&&left>.02;++j){const int s_=q.order[size_t(j)];
                    if(s_>=0){const Solid& s=q.solid[size_t(s_)];const P g=s.reach();if(s.mat==Lamp)continue;const double big=std::max({s.h.x,s.h.y,s.h.z});if(big<1.5*F_&&(s.kind==Box||s.kind==Loft||s.kind==Cylinder||s.kind==Oval||4*g.dot(g)<r*r)){solid_(s);continue;}double t;P m;if(meet(s,o,d,from,far,t,m))return 0;continue;}
                    const Copy& g=q.copy[size_t(-1-s_)];const P v=o-g.at;left*=clear(g.part,{v.dot(g.u)/g.sx,v.dot(g.v)/g.sy,v.dot(g.w)/g.sz},{d.dot(g.u)/g.sx,d.dot(g.v)/g.sy,d.dot(g.w)/g.sz},from,far,foot);}}}
        return left>.02?left:0;
    }
    // t stays the same number at every level, because the direction is scaled along with the ray.
    static bool houseOn(){static const bool on=[]{const char* v=std::getenv("PERI_CIV_HOUSE");if(v&&*v)return *v=='1';const char* e=std::getenv("PERI_CIV_TREE8");return e&&*e=='1';}();return on;}
    bool trace(int which,P o,P d,double from,Found& h,bool any=false,unsigned key=1,const Way* up=nullptr)const{
#ifdef __AVX2__
        if(!part[size_t(which)].wide.empty())return trace8(part[size_t(which)],which,o,d,from,h,any,key,up);
#endif
        (void)up;if(slim::take&&slim::eye>0)slims(which,o,d,from,h.t,slim::eye,*slim::take);const slim::Take none_(nullptr);      // the tree of two collects with its own walk
        const double thin_=slim::eye,long_=thin_>0?d.size():1;const P along_=d*(1/long_);const Part& q=part[which];if(q.two.empty()){if(q.gone){static bool said=false;if(!said){said=true;std::fprintf(stderr,"PERI_CIV_SLIM FAULT: a ray asks for emptied part %d\n",which);}}return false;}
        auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);bool found=false;struct Next{int i;double t;} st[64];int n=0;
        const auto enter=[&](const Part::Node& c){const double ax=(c.lo[0]-o.x)*ix,bx=(c.hi[0]-o.x)*ix,ay=(c.lo[1]-o.y)*iy,by=(c.hi[1]-o.y)*iy,az=(c.lo[2]-o.z)*iz,bz=(c.hi[2]-o.z)*iz;
            const double a=std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from}),b=std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),h.t});return a>b?1e300:a;};
        {const double t=enter(q.two[0]);if(t<1e300)st[n++]={0,t};}
        while(n){
            const Next s_=st[--n];if(s_.t>h.t)continue;const auto& c=q.two[size_t(s_.i)];
            if(c.b>=0){const double ta=enter(q.two[size_t(c.a)]),tb=enter(q.two[size_t(c.b)]);if(ta<=tb){if(tb<1e300)st[n++]={c.b,tb};if(ta<1e300)st[n++]={c.a,ta};}else{if(ta<1e300)st[n++]={c.a,ta};st[n++]={c.b,tb};}continue;}      // the nearer box first
            for(int i=c.a;i<c.a-c.b;++i){
                const int k=q.order[i];
                if(k>=0){double t;P m;const Solid& s=q.solid[k];if(thin_>0&&slimMat(s.mat)&&!joined(q,k)&&slim::of(s,o,along_,long_,thin_))continue;float slit=0;if(slitshut::wide>0&&((size_t(k)<q.gap.size()&&q.gap[size_t(k)]>0)||slitshut::marked(s))?slitshut::meet(s,size_t(k)<q.gap.size()?q.gap[size_t(k)]:0,o,d,from,h.t,t,m,slit):meet(s,o,d,from,h.t,t,m)){h.slit=slit;h.t=t;h.n=m;h.mat=s.mat;if(houseOn())h.house=0;h.size=std::max({s.h.x,s.h.y,s.h.z});h.key=s.mat==Sheet||s.mat==Ashlar||s.mat==Lime?key:key*31u+s.name;h.local=o+d*t;h.what=&s;h.ld=d;h.owner=key;h.ln=m;h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};h.hit=found=true;if(any)return true;}}
                else{
                    const Copy& e=q.copy[-1-k];const P r=o-e.at;const double was=h.t;struct Back{P was;bool on;~Back(){if(on)slitshut::unit=was;}} back{slitshut::unit,slitshut::wide>0};if(back.on){const P& U=slitshut::unit;const auto l=[&](const P& x){return std::sqrt(x.x*x.x*U.x*U.x+x.y*x.y*U.y*U.y+x.z*x.z*U.z*U.z);};slitshut::unit={l(e.u)/std::abs(e.sx),l(e.v)/std::abs(e.sy),l(e.w)/std::abs(e.sz)};}
                    if(trace(e.part,{r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz},{d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz},from,h,any,(key^e.seed)*2654435761u+e.name)&&h.t<=was){
                        for(P& a:h.ax)a=e.u*a.x+e.v*a.y+e.w*a.z;
                        h.n=(e.u*(h.n.x/e.sx)+e.v*(h.n.y/e.sy)+e.w*(h.n.z/e.sz)).unit();if(e.dress)h.mat=dressed(e.dress,h.mat);if(e.house)h.house=e.house;found=true;if(any)return true;
                    }
                }
            }
        }
        return found;
    }
    void beds(int which,double scale,double& area,double& tonnes,double& count)const{      // everything planted in a body, through all levels
        for(const auto& q:part[which].bed)if(!q.bare){area+=4*q.hx*q.hz*scale;tonnes+=q.weight()*scale/1000;++count;}for(const auto& c:part[which].copy)beds(c.part,scale*c.sx*c.sz,area,tonnes,count);
    }
    double stored(int which)const{return double(part[which].solid.size()+part[which].copy.size());}
    double shown(int which)const{double n=double(part[which].solid.size());for(const auto& c:part[which].copy)n+=shown(c.part);return n;}
};

    __attribute__((noinline)) bool Forest::trace8Distant(const Part& q,[[maybe_unused]] int which,P o,P d,double from,Found& h,bool any,unsigned key,const Way* up)const{
        const double thin_=slim::eye,long_=thin_>0?d.size():1;const P along_=d*(1/long_);slim::List* const take_=thin_>0?slim::take:nullptr;const double wide_=take_&&q.least<slim::wide()*thin_*h.t*long_?thin_*long_*.5:0;
        const Slope slope(d);
        // Only solid geometry in this part. The occupied list cannot grow.
        // Match the exact float padding of split() and widen(), then use
        // the double slab arithmetic of passes(). Joint growth is in q.box.
        if(take_ && take_->n>=slim::List::Most && q.copy.empty()){
            const Box3& b=q.box;
            const double ax=(float(b.lo.x-.005)-o.x)*slope.x,bx=(float(b.hi.x+.005)-o.x)*slope.x;
            const double ay=(float(b.lo.y-.005)-o.y)*slope.y,by=(float(b.hi.y+.005)-o.y)*slope.y;
            const double az=(float(b.lo.z-.005)-o.z)*slope.z,bz=(float(b.hi.z+.005)-o.z)*slope.z;
            if(std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from})>
               std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),h.t}))return false;
        }
        struct Next{int i;float t;} st[WAITS];int n=0;bool found=false;Way me{up,&q,o,d,from};const bool sum_=wide_>0&&!q.few.empty()&&!clustered(q);const int base_=take_?take_->n:0;
        // One number more or less in the last place must never lose a body: near sides are counted from a start moved forward, far sides from one moved back, and the result gets room.
        const double od[3]={o.x,o.y,o.z},dd[3]={d.x,d.y,d.z};__m256 on[3],of[3],in[3],out[3],own[3];int near_[3];const bool small_=wide_>0&&thinFar();const __m256 dot_=_mm256_set1_ps(float(.03*2*wide_));      // wide_: half a dot at t = 1
        for(int k=0;k<3;++k){const double e=std::abs(dd[k])<1e-14?1e-14:dd[k],room=std::abs(od[k])*3e-7+1e-30;const bool neg=e<0;near_[k]=neg?k+3:k;in[k]=out[k]=own[k]=_mm256_set1_ps(float(1/e));if(wide_>0){const double m=std::abs(e),g=neg?-1:1;in[k]=_mm256_set1_ps(float(g/(m+wide_)));out[k]=_mm256_set1_ps(float(g/std::max(m-wide_,1e-12)));}on[k]=_mm256_set1_ps(float(neg?od[k]-room:od[k]+room));of[k]=_mm256_set1_ps(float(neg?od[k]+room:od[k]-room));}
        const __m256 least=_mm256_set1_ps(float(from)*.999999f),less=_mm256_set1_ps(.9999994f),more=_mm256_set1_ps(1.0000006f);
        const auto high=[](double t){return float(t)*1.0000002f;};float far_=high(h.t);
        const int area_=small_&&!sum_?areaCut(q,o,along_,thin_,long_):0;
        st[n++]={0,0.f};
        while(n){
            const Next s_=st[--n];if(s_.t>far_)continue;
            if(s_.i>=0){
                const Part::Wide& w=q.wide[size_t(s_.i)];
                const auto lo=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]]),on[k]),in[k]);};
                const auto hi=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]>2?near_[k]-3:near_[k]+3]),of[k]),out[k]);};
                const auto child=[&](int k){return w.child[k]>=0?w.child[k]:~(s_.i*8+k);};
                const __m256 a=_mm256_max_ps(_mm256_mul_ps(_mm256_max_ps(_mm256_max_ps(lo(0),lo(1)),lo(2)),less),least),b=_mm256_min_ps(_mm256_mul_ps(_mm256_min_ps(_mm256_min_ps(hi(0),hi(1)),hi(2)),more),_mm256_set1_ps(far_));
                unsigned in_=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(a,b,_CMP_LE_OQ)));if(!in_)continue;
#ifdef PERI_THIN_COUNT
                ++thinBoxes;
#endif

                // Existing first-hit, shadow, hard-edge and ordinary ray
                // tests stay active. Sum only a whole projected branch off
                // the centreline if its diameter is under one pixel.
                if(!any && wide_>0 && clustered(q) && take_->n<=slim::List::Most-2){
                    const size_t ci_=size_t(s_.i);
                    const unsigned eligible_=in_&q.few[q.wide.size()+(ci_>>3)].cover[0][ci_&7];
                    const float px_=float(2*wide_);
                    if(eligible_ && floorSize(w,228)<(far_*px_)*(far_*px_)){
                        __m256 size=_mm256_setzero_ps();for(int k=0;k<3;++k){const __m256 e=_mm256_sub_ps(_mm256_load_ps(w.side[k+3]),_mm256_load_ps(w.side[k]));size=_mm256_add_ps(size,_mm256_mul_ps(e,e));}
                        const __m256 foot=_mm256_mul_ps(a,_mm256_set1_ps(px_));
                        unsigned lanes=eligible_&unsigned(_mm256_movemask_ps(_mm256_cmp_ps(size,_mm256_mul_ps(foot,foot),_CMP_LT_OQ)));
                        if(lanes){
                            const auto cl=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]]),on[k]),own[k]);};
                            const auto ch=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]>2?near_[k]-3:near_[k]+3]),of[k]),own[k]);};
                            const __m256 x=_mm256_max_ps(_mm256_mul_ps(_mm256_max_ps(_mm256_max_ps(cl(0),cl(1)),cl(2)),less),least);
                            const __m256 y=_mm256_min_ps(_mm256_mul_ps(_mm256_min_ps(_mm256_min_ps(ch(0),ch(1)),ch(2)),more),_mm256_set1_ps(far_));
                            lanes&=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(x,y,_CMP_GT_OQ)));
                            for(;lanes&&take_->n<=slim::List::Most-2;lanes&=lanes-1){
                                const int k=__builtin_ctz(lanes);
                                if(giveCluster(w,q.few[ci_],k,o,along_,long_,thin_,from,h.t,base_,*take_))in_&=~(1u<<k);
                            }
                            if(!in_)continue;
                        }
                    }
                }
                if(sum_){
                    __m256 size=_mm256_setzero_ps();for(int k=0;k<3;++k){const __m256 e=_mm256_sub_ps(_mm256_load_ps(w.side[k+3]),_mm256_load_ps(w.side[k]));size=_mm256_add_ps(size,_mm256_mul_ps(e,e));}
                    const __m256 foot=_mm256_mul_ps(a,_mm256_set1_ps(float(wide_)));const Part::Few& f=q.few[size_t(s_.i)];unsigned less_=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(size,_mm256_mul_ps(foot,foot),_CMP_LT_OQ)))&~unsigned(f.lamp)&in_;
                    if(less_){in_&=~less_;
                        // Only records created since base_ can be merged.
                        if(base_<slim::List::Most)
                            for(;less_;less_&=less_-1)give(w,f,__builtin_ctz(less_),o,along_,long_,thin_,from,h.t,base_,*take_);
                        if(!in_)continue;
                    }
                }
                if(small_){
                    unsigned tiny;
                    if(take_->n>=slim::List::Most && !sum_ && q.copy.empty())tiny=255;
                    else{
                    __m256 size=_mm256_setzero_ps();for(int k=0;k<3;++k){const __m256 e=_mm256_sub_ps(_mm256_load_ps(w.side[k+3]),_mm256_load_ps(w.side[k]));size=_mm256_add_ps(size,_mm256_mul_ps(e,e));}
                    const __m256 foot=_mm256_mul_ps(a,dot_);tiny=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(size,_mm256_mul_ps(foot,foot),_CMP_LT_OQ)));
                    }
                    if(area_>0)tiny|=smaller(w,area_);
                    if(in_&tiny){const auto l2=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]]),on[k]),own[k]);};const auto h2=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]>2?near_[k]-3:near_[k]+3]),of[k]),own[k]);};
                        const __m256 x=_mm256_max_ps(_mm256_mul_ps(_mm256_max_ps(_mm256_max_ps(l2(0),l2(1)),l2(2)),less),least),y=_mm256_min_ps(_mm256_mul_ps(_mm256_min_ps(_mm256_min_ps(h2(0),h2(1)),h2(2)),more),_mm256_set1_ps(far_));
                        in_&=~tiny|unsigned(_mm256_movemask_ps(_mm256_cmp_ps(x,y,_CMP_LE_OQ)));if(!in_)continue;}
                }
                const int k0=__builtin_ctz(in_);in_&=in_-1;alignas(32) float t[8];
                if(!in_){st[n++]={child(k0),_mm256_cvtss_f32(_mm256_permutevar8x32_ps(a,_mm256_castsi128_si256(_mm_cvtsi32_si128(k0))))};continue;}
                _mm256_store_ps(t,a);const int base=n;st[n++]={child(k0),t[k0]};
                while(in_){const int k=__builtin_ctz(in_);in_&=in_-1;int j=n++;const float x=t[k];while(j>base&&st[j-1].t<x){st[j]=st[j-1];--j;}st[j]={child(k),x};}      // the nearest on top
                continue;
            }
            const Part::Wide& in_node=q.wide[size_t((~s_.i)>>3)];const int slot=(~s_.i)&7,is=~in_node.child[slot];const struct {int a,b;} c{is>>2,-((is&3)+1)};const double had=h.t;
            for(int i=c.a;i<c.a-c.b;++i){me.now=i;
#ifdef PERI_THIN_COUNT
                ++thinBodies;
#endif
                const int k=q.order[i];
                // The list cannot grow. A solid outside its original leaf box
                // could neither contribute a thin record nor count as a hit.
                if(k>=0 && take_ && take_->n>=slim::List::Most &&
                   !passes(in_node,slot,o,slope,0,from,had))continue;
                if(k>=0){double t;P m;const Solid& s=q.solid[k];if(thin_>0&&slimMat(s.mat)&&!joined(q,k)){slim::Cover q_;if(slim::record(s,o,along_,long_,thin_,from,h.t,take_&&take_->n<slim::List::Most?&q_:nullptr)){if(take_&&take_->n<slim::List::Most&&q_.share>.002&&q_.t>from&&q_.t<h.t)take_->add({q_.t,q_.share,q_.n,{0,0,0},s.mat,q_.body});continue;}}if(!passes(in_node,slot,o,slope,0,from,had))continue;double to=h.t;if(!any){long long u;std::memcpy(&u,&to,8);++u;std::memcpy(&to,&u,8);}float slit=0;if((slitshut::wide>0&&((size_t(k)<q.gap.size()&&q.gap[size_t(k)]>0)||slitshut::marked(s))?slitshut::meet(s,size_t(k)<q.gap.size()?q.gap[size_t(k)]:0,o,d,from,to,t,m,slit):meet(s,o,d,from,to,t,m))&&(t<h.t||any||(t==h.t&&wins(s,h,&me)))){h.slit=slit;me.was=i;h.t=t;h.n=m;h.mat=s.mat;if(houseOn())h.house=0;h.size=std::max({s.h.x,s.h.y,s.h.z});h.key=s.mat==Sheet||s.mat==Ashlar||s.mat==Lime?key:key*31u+s.name;h.local=o+d*t;h.what=&s;h.ld=d;h.owner=key;h.ln=m;h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};h.hit=found=true;if(any)return true;}}
                else{
                    const Copy& e=q.copy[-1-k];const P r=o-e.at;const double was=h.t;struct Back{P was;bool on;~Back(){if(on)slitshut::unit=was;}} back{slitshut::unit,slitshut::wide>0};if(back.on){const P& U=slitshut::unit;const auto l=[&](const P& x){return std::sqrt(x.x*x.x*U.x*U.x+x.y*x.y*U.y*U.y+x.z*x.z*U.z*U.z);};slitshut::unit={l(e.u)/std::abs(e.sx),l(e.v)/std::abs(e.sy),l(e.w)/std::abs(e.sz)};}
                    if(!(wide_>0)&&!passes(in_node,slot,o,slope,0,from,had))continue;const int before_=take_?take_->n:0;const bool inside_=traceDistant(e.part,{r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz},{d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz},from,h,any,(key^e.seed)*2654435761u+e.name,&me);if(take_)for(int j=before_;j<take_->n;++j){slim::Seen& x=take_->l[j];x.n=(e.u*(x.n.x/e.sx)+e.v*(x.n.y/e.sy)+e.w*(x.n.z/e.sz)).unit();if(e.dress)x.mat=dressed(e.dress,x.mat);x.body.outward(e);}
                    if(inside_&&h.t<=was){me.was=i;
                        for(P& a:h.ax)a=e.u*a.x+e.v*a.y+e.w*a.z;
                        h.n=(e.u*(h.n.x/e.sx)+e.v*(h.n.y/e.sy)+e.w*(h.n.z/e.sz)).unit();if(e.dress)h.mat=dressed(e.dress,h.mat);if(e.house)h.house=e.house;found=true;if(any)return true;
                    }
                }
            }
            far_=high(h.t);
        }
        return found;
    }
    namespace shaped {

template<class Ray> struct Frame90 {
    const Copy* prior;
    Ray* held;
    alignas(Ray) unsigned char storage[sizeof(Ray)];
    Frame90():prior(nullptr),held(nullptr){}
    inline bool same(const Copy& e)const{
        if(!prior)return false;
        static_assert(offsetof(Copy,sz)+8==offsetof(Copy,at)+120);
        // Includes the signs on zero and every component of all three axes.
        // No cache key depends on a cast, tolerance, or truncated hash.
        auto load=[](const Copy* copy,int off){return _mm256_loadu_si256(
               reinterpret_cast<const __m256i*>(reinterpret_cast<const unsigned char*>(copy)+
                                                 offsetof(Copy,at)+off));};
        auto delta=[&](int off){return _mm256_xor_si256(load(&e,off),load(prior,off));};
        auto bits=_mm256_or_si256(_mm256_or_si256(delta(0),delta(32)),
                                  _mm256_or_si256(delta(64),delta(88)));
        return _mm256_testz_si256(bits,bits);
    }
    template<class... Args> inline const Ray& fresh(const Copy& e, const Args&... args){
        prior=&e;
        held=new(storage) Ray(args...);
        return *held;
    }
};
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
    inline unsigned intersect(const Part::Wide& w,float far,__m256& t,double from)const{
        auto into=[&](int i,int n){return (_mm256_load_ps(w.side[n])-_mm256_set1_ps(ahead[i]))*_mm256_set1_ps(rcp[i]);};
        auto leave=[&](int i,int n){return (_mm256_load_ps(w.side[2*i+3-n])-_mm256_set1_ps(behind[i]))*_mm256_set1_ps(rcp[i]);};
        t=_mm256_max_ps(_mm256_max_ps(into(0,nearX),into(1,nearY)),into(2,nearZ));
        t=_mm256_max_ps(t*_mm256_set1_ps(.9999994f),_mm256_set1_ps(float(from)*.999999f));
        __m256 out=_mm256_min_ps(_mm256_min_ps(leave(0,nearX),leave(1,nearY)),leave(2,nearZ));
        out=_mm256_min_ps(out*_mm256_set1_ps(1.0000006f),_mm256_set1_ps(far));
        return unsigned(_mm256_movemask_ps(_mm256_cmp_ps(t,out,_CMP_LE_OQ)));
    }
};
struct Next {int node;float low;};
template<bool camera,bool any> struct Walker {
    double from;
    const Forest& f;
    Found& h;
    using Way=Forest::Way;
    __attribute__((always_inline)) bool inner(const Copy& e,P o,P d,unsigned key,Way& me,const Part::Wide& w,int k,
            const Forest::Slope& slope,double limit,Frame90<Slopes>& shared){
        const auto& q=f.part[e.part];
        unsigned sub=(key^e.seed)*2654435761u+e.name;
        const auto pass=[&](){return Forest::passes(w,k,o,slope,0,from,limit);};
        auto descend=[&](const Slopes& ray){
            __m256 t;
            unsigned active=ray.intersect(q.wide[0],high(h.t),t,from);
            return active&&pass()&&walk(q,ray,sub,&me,active,t);
        };
        if(!me.up&&!q.wide.empty()&&shared.same(e))return descend(*shared.held);
        const P r=o-e.at;
        const __m256d colX=_mm256_setr_pd(e.u.x,e.v.x,e.w.x,0.),
                      colY=_mm256_setr_pd(e.u.y,e.v.y,e.w.y,0.),
                      colZ=_mm256_setr_pd(e.u.z,e.v.z,e.w.z,0.),
                      scale=_mm256_setr_pd(e.sx,e.sy,e.sz,1.);
        const auto project=[&](P x){
            const auto v=(colX*_mm256_set1_pd(x.x)+colY*_mm256_set1_pd(x.y))+colZ*_mm256_set1_pd(x.z);
            return _mm256_div_pd(v,scale);
        };
        auto a=project(r),b=project(d);
        if(q.wide.empty())return pass()&&f.trace(e.part,point(a),point(b),from,h,any,sub,&me);
        if(!me.up)return descend(shared.fresh(e,a,b));
        return descend(Slopes(a,b));
    }
    __attribute__((noinline)) bool walk(const Part& q,const Slopes& ray,unsigned key,const Way* parent,unsigned active,__m256 t){
        P o=point(ray.o),d=point(ray.d);
        // An angular interpolation ray has no list for translucent details.
        // Test the production footprint exactly, including dressed parts.
        const double lens=camera?slim::eye:0.;
        const double length=camera?d.size():1.;
        const P unit=camera?d*(1/length):d;
        Forest::Slope slope(d);
        slope.x=ray.inv[0];slope.y=ray.inv[1];slope.z=ray.inv[2];
        Frame90<Slopes> shared;
        Way me{parent,&q,o,d,from};
        Next pending[Forest::WAITS];int count=0,node=0;bool hit=false;
        float far=high(h.t);
        for(;;){
            if(active){
                auto& w=q.wide[node];
                const auto child=[&](int k){int id=w.child[k];return id>=0?id:~(node*8+k);};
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
            if(node>=0){active=ray.intersect(q.wide[node],far,t,from);continue;}
            const auto& w=q.wide[(~node)>>3];int k=(~node)&7;
            const double had=h.t;
            const int code=~w.child[k],first=code>>2,end=first+(code&3)+1;
            for(int i=first;i<end;++i){
                me.now=i;int idx=q.order[i];
                if(idx>=0){
                    const Solid& s=q.solid[idx];double limit=h.t;
                    if constexpr(!any){uint64_t raw;std::memcpy(&raw,&limit,8);++raw;std::memcpy(&limit,&raw,8);}
                    if constexpr(camera){
                        if(slimMat(s.mat)&&!Forest::joined(q,idx)&&
                           slim::record(s,o,unit,length,lens,from,h.t,nullptr))continue;
                    }
                    P n;double x;
                    if(!meet(s,o,d,from,limit,x,n)||!(any||x<h.t||(x==h.t&&f.wins(s,h,&me)))||!Forest::passes(w,k,o,slope,0,from,had))continue;
                    h.slit=0;h.t=x;h.n=n;h.mat=s.mat;
                    if(Forest::houseOn())h.house=0;
                    h.size=std::max({s.h.x,s.h.y,s.h.z});
                    h.key=s.mat==Sheet||s.mat==Ashlar||s.mat==Lime?key:key*31u+s.name;
                    h.local=o+d*x;h.what=&s;h.ld=d;h.owner=key;h.ln=n;
                    h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};h.hit=true;
                }else{
                    const Copy& e=q.copy[-1-idx];const double was=h.t;
                    if(!inner(e,o,d,key,me,w,k,slope,had,shared)||!(h.t<=was))continue;
                    for(P& a:h.ax)a=e.u*a.x+e.v*a.y+e.w*a.z;
                    h.n=(e.u*(h.n.x/e.sx)+e.v*(h.n.y/e.sy)+e.w*(h.n.z/e.sz)).unit();
                    if(e.dress)h.mat=dressed(e.dress,h.mat);
                    if(e.house)h.house=e.house;
                }
                me.was=i;hit=true;if constexpr(any)return true;
            }
            far=high(h.t);
        }
    }
};
    template<bool camera,bool any> inline bool enter(const Forest& f,const Part& root,P o,P d,double from,Found& h,unsigned key){
        Slopes ray(vec(o),vec(d));
        __m256 t;
        unsigned active=ray.intersect(root.wide[0],high(h.t),t,from);
        return active&&Walker<camera,any>{from,f,h}.walk(root,ray,key,nullptr,active,t);
    }

    }
    __attribute__((noinline)) bool Forest::trace8(const Part& q,[[maybe_unused]] int which,P o,P d,double from,Found& h,bool any,unsigned key,const Way* up)const{
        if(!up&&!h.hit&&!h.what&&slitshut::wide==0&&!slim::take&&from>=0&&h.t>=from){
            using namespace shaped;
            if(slim::eye>0){
                if(!any&&from==.02)return enter<true,false>(*this,q,o,d,from,h,key);
            }else if(!any)return enter<false,false>(*this,q,o,d,from,h,key);
            else {
                if(q.wide.size()>=256&&discDistance(q,h.t)&&!mobileRoot()){
                    int v=sequence(q,which,o,d,from,h,key);
                    if(v>=0)return v!=0;
                }
                return enter<false,true>(*this,q,o,d,from,h,key);
            }
        }


        if(!(slim::eye>0)&&!(slitshut::wide>0)){
            if(!any){
                if(!up&&from==.001&&h.t>4.&&h.t<=40.&&q.wide.size()>=256&&admitted(q)&&!mobileRoot()&&o.dot(o)<1.e8&&d.dot(d)<1.02){
                    auto c=wedge(q,o,d,h.t);
                    if(c)return !c->empty&&plain8<false,true>(q,which,o,d,from,h,key,up,0,c);
                }
                return plain8<false>(q,which,o,d,from,h,key,up);
            }
            if(!up&&q.wide.size()>=256&&discDistance(q,h.t)&&!mobileRoot()){
                int v=sequence(q,which,o,d,from,h,key);
                if(v>=0)return v!=0;
            }
            return plain8<true>(q,which,o,d,from,h,key,up);
        }
        Photo* photo=nullptr;
        if(!up&&q.wide.size()>=128&&!mobileRoot()&&slim::take&&slim::eye>0&&slim::eye<=.0012&&
           d.dot(d)<1.02&&from>=0&&slitshut::unit.x==1&&slitshut::unit.y==1&&slitshut::unit.z==1)
            photo=project(q,o);
        if(photo&&photo->covers(d,h.t))return false;
        SpanPlan* span_=nullptr;
        if(photo&&!q.copy.empty()&&(q.few.empty()||clustered(q))&&admitted(q)){
            static thread_local SpanPlan trial;
            if(trial.prepare(q,photo->stamp,o,d,from,h.t)){
                if(!trial.n)return false;
                span_=&trial;
            }
        }
        bool reached_=false;
        const double thin_=slim::eye,long_=thin_>0?d.size():1;const P along_=d*(1/long_);slim::List* const take_=thin_>0?slim::take:nullptr;const double wide_=take_&&q.least<slim::wide()*thin_*h.t*long_?thin_*long_*.5:0;
        const Slope slope(d);
        // Only solid geometry in this part. The occupied list cannot grow.
        // Match the exact float padding of split() and widen(), then use
        // the double slab arithmetic of passes(). Joint growth is in q.box.
        if(take_ && take_->n>=slim::List::Most && q.copy.empty()){
            const Box3& b=q.box;
            const double ax=(float(b.lo.x-.005)-o.x)*slope.x,bx=(float(b.hi.x+.005)-o.x)*slope.x;
            const double ay=(float(b.lo.y-.005)-o.y)*slope.y,by=(float(b.hi.y+.005)-o.y)*slope.y;
            const double az=(float(b.lo.z-.005)-o.z)*slope.z,bz=(float(b.hi.z+.005)-o.z)*slope.z;
            if(std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from})>
               std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),h.t}))return false;
        }
        struct Next{int i;float t;} st[WAITS+SpanPlan::Limit];int n=0;bool found=false;Way me{up,&q,o,d,from};const bool sum_=wide_>0&&!q.few.empty()&&!clustered(q);const int base_=take_?take_->n:0;
        // One number more or less in the last place must never lose a body: near sides are counted from a start moved forward, far sides from one moved back, and the result gets room.
        const double od[3]={o.x,o.y,o.z},dd[3]={d.x,d.y,d.z};__m256 on[3],of[3],in[3],out[3],own[3];int near_[3];const bool small_=wide_>0&&thinFar();const __m256 dot_=_mm256_set1_ps(float(.03*2*wide_));      // wide_: half a dot at t = 1
        for(int k=0;k<3;++k){const double e=std::abs(dd[k])<1e-14?1e-14:dd[k],room=std::abs(od[k])*3e-7+1e-30;const bool neg=e<0;near_[k]=neg?k+3:k;in[k]=out[k]=own[k]=_mm256_set1_ps(float(1/e));if(wide_>0){const double m=std::abs(e),g=neg?-1:1;in[k]=_mm256_set1_ps(float(g/(m+wide_)));out[k]=_mm256_set1_ps(float(g/std::max(m-wide_,1e-12)));}on[k]=_mm256_set1_ps(float(neg?od[k]-room:od[k]+room));of[k]=_mm256_set1_ps(float(neg?od[k]+room:od[k]-room));}
        const __m256 least=_mm256_set1_ps(float(from)*.999999f),less=_mm256_set1_ps(.9999994f),more=_mm256_set1_ps(1.0000006f);
        const auto high=[](double t){return float(t)*1.0000002f;};float far_=high(h.t);
        // a <= b <= far_ for every remaining child. far_ can only decrease.
        const float initialFoot=far_*_mm256_cvtss_f32(dot_);
        const bool possible_=small_ && !(floorSize(q.wide[0],232)>=initialFoot*initialFoot);
        if(span_)for(int k=0;k<span_->n;++k)st[n++]={span_->list[k],-1.f-k};
        else st[n++]={0,0.f};
        while(n){
            const Next s_=st[--n];if(s_.t>far_)continue;
            if(s_.i>=0){
                const Part::Wide& w=q.wide[size_t(s_.i)];
                const auto lo=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]]),on[k]),in[k]);};
                const auto hi=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]>2?near_[k]-3:near_[k]+3]),of[k]),out[k]);};
                const auto child=[&](int k){return w.child[k]>=0?w.child[k]:~(s_.i*8+k);};
                const __m256 a=_mm256_max_ps(_mm256_mul_ps(_mm256_max_ps(_mm256_max_ps(lo(0),lo(1)),lo(2)),less),least),b=_mm256_min_ps(_mm256_mul_ps(_mm256_min_ps(_mm256_min_ps(hi(0),hi(1)),hi(2)),more),_mm256_set1_ps(far_));
                unsigned in_=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(a,b,_CMP_LE_OQ)));if(!in_)continue;
#ifdef PERI_THIN_COUNT
                ++thinBoxes;
#endif

                // Existing first-hit, shadow, hard-edge and ordinary ray
                // tests stay active. Sum only a whole projected branch off
                // the centreline if its diameter is under one pixel.
                if(!any && wide_>0 && clustered(q) && take_->n<=slim::List::Most-2){
                    const size_t ci_=size_t(s_.i);
                    const unsigned eligible_=in_&q.few[q.wide.size()+(ci_>>3)].cover[0][ci_&7];
                    const float px_=float(2*wide_);
                    if(eligible_ && floorSize(w,228)<(far_*px_)*(far_*px_)){
                        __m256 size=_mm256_setzero_ps();for(int k=0;k<3;++k){const __m256 e=_mm256_sub_ps(_mm256_load_ps(w.side[k+3]),_mm256_load_ps(w.side[k]));size=_mm256_add_ps(size,_mm256_mul_ps(e,e));}
                        const __m256 foot=_mm256_mul_ps(a,_mm256_set1_ps(px_));
                        unsigned lanes=eligible_&unsigned(_mm256_movemask_ps(_mm256_cmp_ps(size,_mm256_mul_ps(foot,foot),_CMP_LT_OQ)));
                        if(lanes){
                            const auto cl=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]]),on[k]),own[k]);};
                            const auto ch=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]>2?near_[k]-3:near_[k]+3]),of[k]),own[k]);};
                            const __m256 x=_mm256_max_ps(_mm256_mul_ps(_mm256_max_ps(_mm256_max_ps(cl(0),cl(1)),cl(2)),less),least);
                            const __m256 y=_mm256_min_ps(_mm256_mul_ps(_mm256_min_ps(_mm256_min_ps(ch(0),ch(1)),ch(2)),more),_mm256_set1_ps(far_));
                            lanes&=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(x,y,_CMP_GT_OQ)));
                            for(;lanes&&take_->n<=slim::List::Most-2;lanes&=lanes-1){
                                const int k=__builtin_ctz(lanes);
                                if(giveCluster(w,q.few[ci_],k,o,along_,long_,thin_,from,h.t,base_,*take_))in_&=~(1u<<k);
                            }
                            if(!in_)continue;
                        }
                    }
                }
                if(sum_){
                    __m256 size=_mm256_setzero_ps();for(int k=0;k<3;++k){const __m256 e=_mm256_sub_ps(_mm256_load_ps(w.side[k+3]),_mm256_load_ps(w.side[k]));size=_mm256_add_ps(size,_mm256_mul_ps(e,e));}
                    const __m256 foot=_mm256_mul_ps(a,_mm256_set1_ps(float(wide_)));const Part::Few& f=q.few[size_t(s_.i)];unsigned less_=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(size,_mm256_mul_ps(foot,foot),_CMP_LT_OQ)))&~unsigned(f.lamp)&in_;
                    if(less_){in_&=~less_;for(;less_;less_&=less_-1)give(w,f,__builtin_ctz(less_),o,along_,long_,thin_,from,h.t,base_,*take_);if(!in_)continue;}
                }
                const float f_=far_*_mm256_cvtss_f32(dot_);
                if(small_ && ((take_->n>=slim::List::Most&&!sum_&&q.copy.empty())||
                    (possible_&&!(floorSize(w,228)>=f_*f_)))){
                    unsigned tiny;
                    if(take_->n>=slim::List::Most && !sum_ && q.copy.empty())tiny=255;
                    else{
                    __m256 size=_mm256_setzero_ps();for(int k=0;k<3;++k){const __m256 e=_mm256_sub_ps(_mm256_load_ps(w.side[k+3]),_mm256_load_ps(w.side[k]));size=_mm256_add_ps(size,_mm256_mul_ps(e,e));}
                    const __m256 foot=_mm256_mul_ps(a,dot_);tiny=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(size,_mm256_mul_ps(foot,foot),_CMP_LT_OQ)));
                    }
                    if(in_&tiny){const auto l2=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]]),on[k]),own[k]);};const auto h2=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]>2?near_[k]-3:near_[k]+3]),of[k]),own[k]);};
                        const __m256 x=_mm256_max_ps(_mm256_mul_ps(_mm256_max_ps(_mm256_max_ps(l2(0),l2(1)),l2(2)),less),least),y=_mm256_min_ps(_mm256_mul_ps(_mm256_min_ps(_mm256_min_ps(h2(0),h2(1)),h2(2)),more),_mm256_set1_ps(far_));
                        in_&=~tiny|unsigned(_mm256_movemask_ps(_mm256_cmp_ps(x,y,_CMP_LE_OQ)));if(!in_)continue;}
                }
                const int k0=__builtin_ctz(in_);in_&=in_-1;alignas(32) float t[8];
                if(!in_){st[n++]={child(k0),_mm256_cvtss_f32(_mm256_permutevar8x32_ps(a,_mm256_castsi128_si256(_mm_cvtsi32_si128(k0))))};continue;}
                _mm256_store_ps(t,a);const int base=n;st[n++]={child(k0),t[k0]};
                while(in_){const int k=__builtin_ctz(in_);in_&=in_-1;int j=n++;const float x=t[k];while(j>base&&st[j-1].t<x){st[j]=st[j-1];--j;}st[j]={child(k),x};}      // the nearest on top
                continue;
            }
            if(s_.t<0){
                const int j=-1-int(s_.t);
                if(span_->first[j]>far_)continue;
                if(span_->last_[j]>far_){
                    const auto& w_=q.wide[size_t((~s_.i)>>3)];
                    const auto clip_=[&](int k){
                        return (w_.side[near_[k]][(~s_.i)&7]-_mm256_cvtss_f32(on[k]))*_mm256_cvtss_f32(in[k]);
                    };
                    const float x_=std::max(std::max(clip_(0),clip_(1)),clip_(2));
                    if(std::max(x_*.9999994f,_mm256_cvtss_f32(least))>far_)continue;
                }
            }
            reached_=true;
            const Part::Wide& in_node=q.wide[size_t((~s_.i)>>3)];const int slot=(~s_.i)&7,is=~in_node.child[slot];const struct {int a,b;} c{is>>2,-((is&3)+1)};const double had=h.t;
            for(int i=c.a;i<c.a-c.b;++i){me.now=i;
#ifdef PERI_THIN_COUNT
                ++thinBodies;
#endif
                const int k=q.order[i];
                // The list cannot grow. A solid outside its original leaf box
                // could neither contribute a thin record nor count as a hit.
                if(k>=0 && take_ && take_->n>=slim::List::Most &&
                   !passes(in_node,slot,o,slope,0,from,had))continue;
                if(k>=0){double t;P m;const Solid& s=q.solid[k];if(thin_>0&&slimMat(s.mat)&&!joined(q,k)){slim::Cover q_;if(slim::record(s,o,along_,long_,thin_,from,h.t,take_&&take_->n<slim::List::Most?&q_:nullptr)){if(take_&&take_->n<slim::List::Most&&q_.share>.002&&q_.t>from&&q_.t<h.t)take_->add({q_.t,q_.share,q_.n,{0,0,0},s.mat,q_.body});continue;}}if(wide_>0&&!passes(in_node,slot,o,slope,0,from,had))continue;double to=h.t;if(!any){long long u;std::memcpy(&u,&to,8);++u;std::memcpy(&to,&u,8);}float slit=0;if((slitshut::wide>0&&((size_t(k)<q.gap.size()&&q.gap[size_t(k)]>0)||slitshut::marked(s))?slitshut::meet(s,size_t(k)<q.gap.size()?q.gap[size_t(k)]:0,o,d,from,to,t,m,slit):meet(s,o,d,from,to,t,m))&&(t<h.t||any||(t==h.t&&wins(s,h,&me)))&&(wide_>0||passes(in_node,slot,o,slope,0,from,had))){h.slit=slit;me.was=i;h.t=t;h.n=m;h.mat=s.mat;if(houseOn())h.house=0;h.size=std::max({s.h.x,s.h.y,s.h.z});h.key=s.mat==Sheet||s.mat==Ashlar||s.mat==Lime?key:key*31u+s.name;h.local=o+d*t;h.what=&s;h.ld=d;h.owner=key;h.ln=m;h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};h.hit=found=true;if(any)return true;}}
                else{
                    const Copy& e=q.copy[-1-k];const double was=h.t;
                    if(!(wide_>0)&&!passes(in_node,slot,o,slope,0,from,had))continue;
                    Projection* view=photo?&photo->at(e,part[size_t(e.part)],~k):nullptr;
                    if(view&&span_&&view->window==span_->mark_&&view->miss)continue;
                    const P direction{d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz};
                    struct Back{P was;bool on;~Back(){if(on)slitshut::unit=was;}} back{slitshut::unit,slitshut::wide>0};
                    P start;
                    if(view){
                        auto& cam=*view;
                        if(!cam.may(direction,h.t)){
                            if(span_&&cam.window!=span_->mark_){
                                cam.window=span_->mark_;cam.miss=!cam.maybeAny(e,span_->lo,span_->hi);
                            }
                            continue;
                        }
                        start=cam.eye;
                        if(back.on)slitshut::unit=cam.unit;
                    }else{
                        const P r=o-e.at;start={r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz};
                        if(back.on){const P& U=slitshut::unit;const auto l=[&](const P& x){return std::sqrt(x.x*x.x*U.x*U.x+x.y*x.y*U.y*U.y+x.z*x.z*U.z*U.z);};slitshut::unit={l(e.u)/std::abs(e.sx),l(e.v)/std::abs(e.sy),l(e.w)/std::abs(e.sz)};}
                    }
                    const int before_=take_?take_->n:0;
                    const bool inside_=trace(e.part,start,direction,from,h,any,(key^e.seed)*2654435761u+e.name,&me);
                    if(take_)for(int j=before_;j<take_->n;++j){slim::Seen& x=take_->l[j];x.n=(e.u*(x.n.x/e.sx)+e.v*(x.n.y/e.sy)+e.w*(x.n.z/e.sz)).unit();if(e.dress)x.mat=dressed(e.dress,x.mat);x.body.outward(e);}
                    if(inside_&&h.t<=was){me.was=i;
                        for(P& a:h.ax)a=e.u*a.x+e.v*a.y+e.w*a.z;
                        h.n=(e.u*(h.n.x/e.sx)+e.v*(h.n.y/e.sy)+e.w*(h.n.z/e.sz)).unit();if(e.dress)h.mat=dressed(e.dress,h.mat);if(e.house)h.house=e.house;found=true;if(any)return true;
                    }
                }
            }
            far_=high(h.t);
        }
        if(photo&&!reached_)photo->certify(q,d,h.t);
        return found;
    }
    void Forest::widen(Part& p,const std::vector<Box3>& own)const{
        p.wide.clear();if(p.two.empty())return;int deepest=0;
        const int one=oneOn();const bool bySize=one==2||one==4,alone=one>2;struct Item {float lo[3],hi[3];int node,a,n;};      // node < 0: n bodies from place a
        const auto item=[&](int i){const auto& c=p.two[size_t(i)];Item r;for(int s=0;s<3;++s){r.lo[s]=c.lo[s];r.hi[s]=c.hi[s];}if(c.b<0){r.node=-1;r.a=c.a;r.n=-c.b;}else{r.node=i;r.a=r.n=0;}return r;};
        const auto some=[&](int from,int n){Tight u;for(int i=from;i<from+n;++i){const int j=p.order[size_t(i)];const Box3& b=own[size_t(j>=0?j:int(p.solid.size())-1-j)];const float l[3]={float(b.lo.x-.005),float(b.lo.y-.005),float(b.lo.z-.005)},h[3]={float(b.hi.x+.005),float(b.hi.y+.005),float(b.hi.z+.005)};u.add(l,h);}Item r;for(int s=0;s<3;++s){r.lo[s]=u.lo[s];r.hi[s]=u.hi[s];}r.node=-1;r.a=from;r.n=n;return r;};
        const auto area=[&](const Item& n){const double x=double(n.hi[0])-n.lo[0],y=double(n.hi[1])-n.lo[1],z=double(n.hi[2])-n.lo[2];return x*y+y*z+z*x;};
        const auto fill=[&](const auto& self,int me,const Item root,int deep)->void{
            Item have[8],to[8];int n=1;unsigned cut=0;have[0]=root;deepest=std::max(deepest,deep);
            while(n<8){int best=-1;double most=-1;const auto look=[&](bool inner,bool leaf){for(int i=0;i<n;++i)if(have[i].node>=0?inner:leaf&&have[i].n>1){const double a=area(have[i]);if(a>most)most=a,best=i;}};
                look(true,bySize);if(best<0&&one)look(false,true);if(best<0)break;const Item c=have[best];cut|=unsigned(best)<<(3*(n-1));
                if(c.node>=0){const auto& w=p.two[size_t(c.node)];have[best]=item(w.a);have[n]=item(w.b);}else{cut|=Part::Wide::leafBit(n);have[best]=some(c.a,1);have[n]=some(c.a+1,c.n-1);}
                ++n;}
            Part::Wide w;std::memset(&w,0,sizeof w);w.cut=cut|unsigned(n)<<24;int in=0;const int first=int(p.wide.size());
            for(int k=0;k<8;++k){for(int s=0;s<3;++s){w.side[s][k]=1e38f;w.side[s+3][k]=-1e38f;}w.child[k]=-1;if(k>=n)continue;const Item& c=have[k];for(int s=0;s<3;++s){w.side[s][k]=c.lo[s];w.side[s+3][k]=c.hi[s];}
                if(c.node<0&&c.n>4){std::fprintf(stderr,"PERI_CIV_TREE8 FAULT: leaf of %d\n",c.n);std::abort();}
                if(c.node<0&&(c.n<2||!alone))w.child[k]=~(c.a*4+c.n-1);else{to[in]=c;w.child[k]=first+in++;}}
            p.wide[size_t(me)]=w;p.wide.resize(p.wide.size()+size_t(in));for(int k=0;k<in;++k)self(self,first+k,to[k],deep+1);
        };
        p.wide.reserve(p.two.size()/5+2);p.wide.resize(1);fill(fill,0,item(0),0);p.wide.shrink_to_fit();
        if(deepest*7+8>WAITS){std::fprintf(stderr,"PERI_CIV_TREE8: a part is %d deep, it keeps the old walk\n",deepest);for(auto* v:{&p.wide})std::vector<Part::Wide>().swap(*v);return;}
        if(loftOn()&&alone)shrink(p);
        stampRoot(p);
        if(thinFar()&&!thinSum())clusterSums(p);
        if(!keepTwo())std::vector<Part::Node>().swap(p.two);
    }
}
