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
    void widen(Part& p,const std::vector<Box3>& own)const{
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
        if(!keepTwo())std::vector<Part::Node>().swap(p.two);
    }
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
    static bool& keepTwo(){static bool k=false;return k;}      // only the test program sets it
#endif
    // Faces of different stuff in one plane: rounding would decide pixel by pixel which one shows. The smaller one stands out 4 mm, one more on top of it 8 mm. Undersides stay.
    static void unflush(Part& p){
        const auto to=[](P& q,int k)->double&{return k==0?q.x:k==1?q.y:q.z;};std::vector<int> f,run;for(size_t i=0;i<p.solid.size();++i){const Solid& q=p.solid[i];if(q.kind==Box&&q.u.x==1&&q.v.y==1&&q.w.z==1)f.push_back(int(i));}if(f.size()<2)return;
        struct Move {int i,k,side;double by;};std::vector<Move> move;std::vector<int> level(p.solid.size(),0);
        for(int k=0;k<3;++k)for(int side:{-1,1}){if(k==1&&side<0)continue;const int a=(k+1)%3,b=(k+2)%3;
            const auto at=[&](int i){Solid& q=p.solid[size_t(i)];return to(q.c,k)+side*to(q.h,k);};const auto lo=[&](int i,int m){Solid& q=p.solid[size_t(i)];return to(q.c,m)-to(q.h,m);};const auto hi=[&](int i,int m){Solid& q=p.solid[size_t(i)];return to(q.c,m)+to(q.h,m);};const auto size=[&](int i){Solid& q=p.solid[size_t(i)];return to(q.h,a)*to(q.h,b);};
            std::sort(f.begin(),f.end(),[&](int x,int y){const double u=at(x),v=at(y);return u<v||(u==v&&x<y);});
            for(size_t e=0,g=0;e<f.size();e=g){g=e+1;while(g<f.size()&&at(f[g])-at(f[g-1])<1e-6)++g;if(g-e<2)continue;
                run.assign(f.begin()+std::ptrdiff_t(e),f.begin()+std::ptrdiff_t(g));std::sort(run.begin(),run.end(),[&](int x,int y){const double u=lo(x,a),v=lo(y,a);return u<v||(u==v&&x<y);});
                std::vector<std::pair<int,int>> on;      // small one, large one
                for(size_t x=0;x<run.size();++x)for(size_t y=x+1;y<run.size()&&lo(run[y],a)<hi(run[x],a)-.005;++y){const int m=run[x],n=run[y];if(p.solid[size_t(m)].mat==p.solid[size_t(n)].mat||std::min(hi(m,a),hi(n,a))-lo(n,a)<.005||std::min(hi(m,b),hi(n,b))-std::max(lo(m,b),lo(n,b))<.005)continue;
                    const double u=size(m),v=size(n);if(u<v||(u==v&&m>n))on.push_back({m,n});else on.push_back({n,m});}
                if(on.empty())continue;std::sort(on.begin(),on.end(),[&](const auto& x,const auto& y){const double u=size(x.first),v=size(y.first);return u!=v?u>v:x.first!=y.first?x.first<y.first:x.second<y.second;});      // large ones first, so that what lies below is known
                for(const auto& q:on)level[size_t(q.first)]=std::max(level[size_t(q.first)],std::min(3,level[size_t(q.second)]+1));for(int i:run)if(level[size_t(i)]){move.push_back({i,k,side,.004*level[size_t(i)]});level[size_t(i)]=0;}
            }}
        for(const Move& m:move){Solid& q=p.solid[size_t(m.i)];to(q.h,m.k)+=m.by/2;to(q.c,m.k)+=m.side*m.by/2;}
#ifdef PERI_LAB_FLUSH
        static std::atomic<long> parts{0},faces{0},solids{0};static struct Tell {~Tell(){std::fprintf(stderr,"FLUSH: %ld parts, %ld bodies, %ld faces moved\n",parts.load(),solids.load(),faces.load());}} tell;++parts;solids+=long(p.solid.size());faces+=long(move.size());
#endif
    }
    void finish(Part& p)const{
        names(p);unflush(p);p.least=1e30;for(const Solid& q:p.solid)if((q.kind==Box||q.kind==Cylinder||q.kind==Oval)&&slimMat(q.mat))p.least=std::min(p.least,2*std::min({q.h.x,q.h.y,q.h.z}));for(const Copy& c:p.copy)p.least=std::min(p.least,part[size_t(c.part)].least*std::min({c.sx,c.sy,c.sz}));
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
    __attribute__((noinline)) bool trace8(const Part& q,[[maybe_unused]] int which,P o,P d,double from,Found& h,bool any,unsigned key,const Way* up)const{
        const double thin_=slim::eye,long_=thin_>0?d.size():1;const P along_=d*(1/long_);slim::List* const take_=thin_>0?slim::take:nullptr;const double wide_=take_&&q.least<slim::wide()*thin_*h.t*long_?thin_*long_*.5:0;
        const Slope slope(d);struct Next{int i;float t;} st[WAITS];int n=0;bool found=false;Way me{up,&q,o,d,from};const bool sum_=wide_>0&&!q.few.empty();const int base_=take_?take_->n:0;
        // One number more or less in the last place must never lose a body: near sides are counted from a start moved forward, far sides from one moved back, and the result gets room.
        const double od[3]={o.x,o.y,o.z},dd[3]={d.x,d.y,d.z};__m256 on[3],of[3],in[3],out[3],own[3];int near_[3];const bool small_=wide_>0&&thinFar();const __m256 dot_=_mm256_set1_ps(float(.03*2*wide_));      // wide_: half a dot at t = 1
        for(int k=0;k<3;++k){const double e=std::abs(dd[k])<1e-14?1e-14:dd[k],room=std::abs(od[k])*3e-7+1e-30;const bool neg=e<0;near_[k]=neg?k+3:k;in[k]=out[k]=own[k]=_mm256_set1_ps(float(1/e));if(wide_>0){const double m=std::abs(e),g=neg?-1:1;in[k]=_mm256_set1_ps(float(g/(m+wide_)));out[k]=_mm256_set1_ps(float(g/std::max(m-wide_,1e-12)));}on[k]=_mm256_set1_ps(float(neg?od[k]-room:od[k]+room));of[k]=_mm256_set1_ps(float(neg?od[k]+room:od[k]-room));}
        const __m256 least=_mm256_set1_ps(float(from)*.999999f),less=_mm256_set1_ps(.9999994f),more=_mm256_set1_ps(1.0000006f);
        const auto high=[](double t){return float(t)*1.0000002f;};float far_=high(h.t);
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
                if(sum_){
                    __m256 size=_mm256_setzero_ps();for(int k=0;k<3;++k){const __m256 e=_mm256_sub_ps(_mm256_load_ps(w.side[k+3]),_mm256_load_ps(w.side[k]));size=_mm256_add_ps(size,_mm256_mul_ps(e,e));}
                    const __m256 foot=_mm256_mul_ps(a,_mm256_set1_ps(float(wide_)));const Part::Few& f=q.few[size_t(s_.i)];unsigned less_=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(size,_mm256_mul_ps(foot,foot),_CMP_LT_OQ)))&~unsigned(f.lamp)&in_;
                    if(less_){in_&=~less_;for(;less_;less_&=less_-1)give(w,f,__builtin_ctz(less_),o,along_,long_,thin_,from,h.t,base_,*take_);if(!in_)continue;}
                }
                if(small_){
                    __m256 size=_mm256_setzero_ps();for(int k=0;k<3;++k){const __m256 e=_mm256_sub_ps(_mm256_load_ps(w.side[k+3]),_mm256_load_ps(w.side[k]));size=_mm256_add_ps(size,_mm256_mul_ps(e,e));}
                    const __m256 foot=_mm256_mul_ps(a,dot_);const unsigned tiny=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(size,_mm256_mul_ps(foot,foot),_CMP_LT_OQ)));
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
                if(k>=0){double t;P m;const Solid& s=q.solid[k];if(thin_>0&&slimMat(s.mat)&&!joined(q,k)){slim::Cover q_;if(slim::of(s,o,along_,long_,thin_,take_?&q_:nullptr)){if(take_&&q_.share>0&&q_.t>from&&q_.t<h.t)take_->add({q_.t,q_.share,q_.n,{0,0,0},s.mat,q_.body});continue;}}double to=h.t;if(!any){long long u;std::memcpy(&u,&to,8);++u;std::memcpy(&to,&u,8);}float slit=0;if((slitshut::wide>0&&((size_t(k)<q.gap.size()&&q.gap[size_t(k)]>0)||slitshut::marked(s))?slitshut::meet(s,size_t(k)<q.gap.size()?q.gap[size_t(k)]:0,o,d,from,to,t,m,slit):meet(s,o,d,from,to,t,m))&&(t<h.t||any||(t==h.t&&wins(s,h,&me)))&&passes(in_node,slot,o,slope,0,from,had)){h.slit=slit;me.was=i;h.t=t;h.n=m;h.mat=s.mat;if(houseOn())h.house=0;h.size=std::max({s.h.x,s.h.y,s.h.z});h.key=s.mat==Sheet||s.mat==Ashlar||s.mat==Lime?key:key*31u+s.name;h.local=o+d*t;h.what=&s;h.ld=d;h.owner=key;h.ln=m;h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};h.hit=found=true;if(any)return true;}}
                else{
                    const Copy& e=q.copy[-1-k];const P r=o-e.at;const double was=h.t;struct Back{P was;bool on;~Back(){if(on)slitshut::unit=was;}} back{slitshut::unit,slitshut::wide>0};if(back.on){const P& U=slitshut::unit;const auto l=[&](const P& x){return std::sqrt(x.x*x.x*U.x*U.x+x.y*x.y*U.y*U.y+x.z*x.z*U.z*U.z);};slitshut::unit={l(e.u)/std::abs(e.sx),l(e.v)/std::abs(e.sy),l(e.w)/std::abs(e.sz)};}
                    if(!(wide_>0)&&!passes(in_node,slot,o,slope,0,from,had))continue;const int before_=take_?take_->n:0;const bool inside_=trace(e.part,{r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz},{d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz},from,h,any,(key^e.seed)*2654435761u+e.name,&me);if(take_)for(int j=before_;j<take_->n;++j){slim::Seen& x=take_->l[j];x.n=(e.u*(x.n.x/e.sx)+e.v*(x.n.y/e.sy)+e.w*(x.n.z/e.sz)).unit();if(e.dress)x.mat=dressed(e.dress,x.mat);x.body.outward(e);}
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
    __attribute__((noinline)) bool trace8Distant(const Part& q,[[maybe_unused]] int which,P o,P d,double from,Found& h,bool any,unsigned key,const Way* up)const{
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
        struct Next{int i;float t;} st[WAITS];int n=0;bool found=false;Way me{up,&q,o,d,from};const bool sum_=wide_>0&&!q.few.empty();const int base_=take_?take_->n:0;
        // One number more or less in the last place must never lose a body: near sides are counted from a start moved forward, far sides from one moved back, and the result gets room.
        const double od[3]={o.x,o.y,o.z},dd[3]={d.x,d.y,d.z};__m256 on[3],of[3],in[3],out[3],own[3];int near_[3];const bool small_=wide_>0&&thinFar();const __m256 dot_=_mm256_set1_ps(float(.03*2*wide_));      // wide_: half a dot at t = 1
        for(int k=0;k<3;++k){const double e=std::abs(dd[k])<1e-14?1e-14:dd[k],room=std::abs(od[k])*3e-7+1e-30;const bool neg=e<0;near_[k]=neg?k+3:k;in[k]=out[k]=own[k]=_mm256_set1_ps(float(1/e));if(wide_>0){const double m=std::abs(e),g=neg?-1:1;in[k]=_mm256_set1_ps(float(g/(m+wide_)));out[k]=_mm256_set1_ps(float(g/std::max(m-wide_,1e-12)));}on[k]=_mm256_set1_ps(float(neg?od[k]-room:od[k]+room));of[k]=_mm256_set1_ps(float(neg?od[k]+room:od[k]-room));}
        const __m256 least=_mm256_set1_ps(float(from)*.999999f),less=_mm256_set1_ps(.9999994f),more=_mm256_set1_ps(1.0000006f);
        const auto high=[](double t){return float(t)*1.0000002f;};float far_=high(h.t);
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
                    __m256 size=_mm256_setzero_ps();for(int k=0;k<3;++k){const __m256 e=_mm256_sub_ps(_mm256_load_ps(w.side[k+3]),_mm256_load_ps(w.side[k]));size=_mm256_add_ps(size,_mm256_mul_ps(e,e));}
                    const __m256 foot=_mm256_mul_ps(a,dot_);const unsigned tiny=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(size,_mm256_mul_ps(foot,foot),_CMP_LT_OQ)));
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
                if(k>=0){double t;P m;const Solid& s=q.solid[k];if(thin_>0&&slimMat(s.mat)&&!joined(q,k)){slim::Cover q_;if(slim::of(s,o,along_,long_,thin_,take_?&q_:nullptr)){if(take_&&q_.share>0&&q_.t>from&&q_.t<h.t)take_->add({q_.t,q_.share,q_.n,{0,0,0},s.mat,q_.body});continue;}}double to=h.t;if(!any){long long u;std::memcpy(&u,&to,8);++u;std::memcpy(&to,&u,8);}float slit=0;if((slitshut::wide>0&&((size_t(k)<q.gap.size()&&q.gap[size_t(k)]>0)||slitshut::marked(s))?slitshut::meet(s,size_t(k)<q.gap.size()?q.gap[size_t(k)]:0,o,d,from,to,t,m,slit):meet(s,o,d,from,to,t,m))&&(t<h.t||any||(t==h.t&&wins(s,h,&me)))&&passes(in_node,slot,o,slope,0,from,had)){h.slit=slit;me.was=i;h.t=t;h.n=m;h.mat=s.mat;if(houseOn())h.house=0;h.size=std::max({s.h.x,s.h.y,s.h.z});h.key=s.mat==Sheet||s.mat==Ashlar||s.mat==Lime?key:key*31u+s.name;h.local=o+d*t;h.what=&s;h.ld=d;h.owner=key;h.ln=m;h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};h.hit=found=true;if(any)return true;}}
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
struct Build:Kit {                                             // a kit that also places copies
    std::vector<Copy> copies;std::vector<Bed> beds;
    static inline int grove=-1,shrubs=-1;                         // previews only: a sketch of plants on the beds, never stored or counted
    // A planting place: its soil's surface at height y, in a kerb. Nothing is planted here; nature does that.
    void bed(double x0,double x1,double y,double z0,double z1,double soil,double headroom,double water,double care,bool hangs=false,bool climbs=false){
        if(x1-x0<.4||z1-z0<.4)return;Bed q;q.at=at+turn({(x0+x1)/2,y,(z0+z1)/2});q.u=turn({1,0,0});q.w=turn({0,0,1});q.hx=(x1-x0)/2;q.hz=(z1-z0)/2;q.soil=soil;q.headroom=headroom;q.side=.4;q.water=float(water);q.care=float(care);q.hangs=hangs;q.climbs=climbs;beds.push_back(q);
        const int what=soil>.7?grove:shrubs;if(soil>0&&what>=0){const int nx=std::max(1,int(std::lround((x1-x0)/13))),nz=std::max(1,int(std::lround((z1-z0)/9)));const double sx=(x1-x0)/nx,sz=(z1-z0)/nz;for(int i=0;i<nx;++i)for(int j=0;j<nz;++j)place(what,{x0+sx*(i+.5),y,z0+sz*(j+.5)},(i+j)%2?M_PI:0,sx/12,1,sz/8,unsigned(i*31+j));}
    }
    void bare(double x0,double x1,double y,double z0,double z1){bed(x0,x1,y,z0,z1,0,0,0,0);if(!beds.empty())beds.back().bare=true;}
    void place(int part,P p,double spin=0,double sx=1,double sy=1,double sz=1,unsigned seed=0){
        Copy c;c.part=part;c.at=at+turn(p);const double a=sure::cos(spin),b=sure::sin(spin);c.u=turn({a,0,-b});c.v={0,1,0};c.w=turn({b,0,a});c.sx=sx;c.sy=sy;c.sz=sz;c.seed=seed;copies.push_back(c);
    }
    Part take(){Part p;p.solid=std::move(all);p.copy=std::move(copies);p.bed=std::move(beds);all.clear();copies.clear();beds.clear();return p;}
};
// In all wall parts: x along the wall, y up, z into it; the outer face is z = 0.
}
#include "shop-fronts.hpp"
namespace civ {
struct Library {
    Forest f;ShopFronts shops;int later=0;int window,row,slot,rail,storeys[3],hall,stairs,tree[4],car[3],lamp,crowd,street,span,shuttle;
    Library(int stone=Sand){
        Build b;Dice d(5);
        // 4 m: one window bay with a deep reveal, sill and pane.
        b.box(-2,-.75,0,4,0,1.1,stone);b.box(.75,2,0,4,0,1.1,stone);b.box(-.75,.75,0,.9,0,1.1,stone);b.box(-.75,.75,3.2,4,0,1.1,stone);b.box(-.95,.95,.78,.92,-.18,.4,stone);b.box(-.75,.75,.9,3.2,.8,1.1,Pane);window=f.add(b.take());
        for(int i=0;i<12;++i)b.place(window,{2+4.*i,0,0},0,1,1,1,unsigned(i*7+1));row=f.add(b.take());
        // 1 m: railing of 6 m.
        b.box(0,6,1.02,1.1,0,.07,Dark);for(int i=0;i<12;++i)b.box(.5*i,.5*i+.05,.1,1.05,.01,.06,Dark);rail=f.add(b.take());
        // 4 m: open gallery, 48 m long, 5 m deep.
        b.box(0,48,-.35,.1,0,5,stone);b.box(0,48,.1,3.65,4.6,5,Workpane);for(int i=0;i<32;++i)b.box(1.5*i+.72,1.5*i+.78,.1,3.65,4.52,4.62,Dark);for(double y:{.1,1.,2.75})b.box(0,48,y,y+.06,4.53,4.62,Dark);for(int i=0;i<8;++i){b.box(6*i-.3,6*i+.3,.1,3.65,.5,1.1,stone);b.box(6*i+2.4,6*i+3.6,.1,3.65,4.4,4.7,stone);b.place(rail,{6.*i,.1,.1});}slot=f.add(b.take());
        // 48 m: twelve storeys, no two rows alike.
        for(int v=0;v<3;++v){
            for(int j=0;j<12;++j){if(d.odds(v==1?.6:.3))b.place(slot,{0,4.*j,0},0,1,1,1,unsigned(j+90*v));else{const double in=d.odds(.3)?1.6:.4;b.place(row,{0,4.*j,in},0,1,1,1,unsigned(j+40*v));b.box(0,48,4*j-.2,4*j+.15,in-.5,in+.3,stone);}}
            b.box(0,48,0,48,4.9,5.4,stone);if(v!=1)for(int i=0;i<3;++i){const double x=d.of(2,42);b.box(x,x+d.of(2,5),0,48,-.6,2,stone);}storeys[v]=f.add(b.take());
        }
        // 20 m: a hall arch, door and five storeys of windows behind it.
        b.arch(0,5,11,24,8,5,6,10.5,Kit::Round,stone);for(int s:{-1,1})b.box(s>0?6:-8,s>0?8:-6,0,11,0,10,stone);b.box(-8,8,0,24,9.6,10,stone);
        for(int j=1;j<5;++j)for(int i=-1;i<2;++i)b.place(window,{4.*i,4.*j,8.4},0,1,1,1,unsigned(i+9*j+3));b.box(-6,6,3.7,4,6.6,8.5,stone);b.place(rail,{-6,4,6.6});b.place(rail,{0,4,6.6});b.box(-1.4,1.4,0,3.1,8.9,9.7,Pane);for(double x:{-1.37,-.7,0.,.7,1.37})b.box(x-.03,x+.03,0,3.1,8.82,8.92,Dark);for(double y:{0.,1.05,2.3,3.04})b.box(-1.4,1.4,y,y+.06,8.83,8.92,Dark);b.box(-6,6,0,3.8,9.2,9.8,stone);hall=f.add(b.take());
        // 1 m: outside stair, 48 m high, twelve flights to and fro.
        for(int j=0;j<12;++j){const int s=j%2?-1:1;for(int i=0;i<12;++i)b.box(s*(i*.6-3.6)-.3,s*(i*.6-3.6)+.3,4*j+i/3.,4*j+i/3.+.34,-2.4+1.2*(j%2),-1.25+1.2*(j%2),stone);
            b.box(s>0?3.4:-5,s>0?5:-3.4,4*j+3.7,4*j+4,-2.4,0,stone);const P a{s*-3.6,4*j+1.1,-2.4+1.2*(j%2)},c{s*3.6,4*j+5.,-2.4+1.2*(j%2)};b.rod(a,c,.05,Dark);}
        stairs=f.add(b.take());
        // STAND-IN for the shared vegetation, previews only: trunk, limbs, twigs, thin leaf sprays with gaps the sky shows through.
        const auto spray=[&](P c,double r,double lean,double turn_){Solid& q=b.put(Oval,c,{r,r*.10,r*.42},Leaf);const P u=P{sure::cos(turn_)*sure::cos(lean),sure::sin(lean),sure::sin(turn_)*sure::cos(lean)}.unit(),w=u.cross({0,1,0}).unit();q.u=u;q.w=w;q.v=w.cross(u);};
        for(int v=0;v<4;++v){const double t=v<2?11:16;const P top{d.of(-.05,.05)*t,t*(v%2?.55:.42),d.of(-.05,.05)*t};b.rod({0,-1,0},top*.55,.024*t,Bark);b.rod(top*.55,top,.018*t,Bark);const int limbs=9+2*v;
            for(int i=0;i<limbs;++i){const double a=i*2.4+d.of(-.3,.3),f=double(i)/limbs,out=t*(.36-.20*f)*d.of(.8,1.15),up=t*(.08+.34*f);const P from=top*(.62+.38*f),to=from+P{out*sure::cos(a),up,out*sure::sin(a)};b.rod(from,to,.0085*t*(1.2-.5*f),Bark);
                for(int k=0;k<6;++k){const P m=from+(to-from)*(.35+.65*(k+.6)/6.);const double g=a+d.of(-1.5,1.5),l=t*d.of(.045,.10);const P e=m+P{l*sure::cos(g),l*d.of(-.1,.7),l*sure::sin(g)};b.rod(m,e,.0028*t,Bark);for(int n=0;n<4;++n){const auto q0_=e+P{d.of(-.04,.04)*t,d.of(-.025,.03)*t,d.of(-.04,.04)*t};const auto q1_=t*d.of(.022,.044);const auto q2_=d.of(-.55,.35);spray(q0_,q1_,q2_,g+d.of(-1.2,1.2));}}}
            tree[v]=f.add(b.take());}
        const int paint_[3]={Hull,Coat,Dark};for(int v=0;v<3;++v){b.box(-.9,.9,.35,.95,-2.2,2.2,paint_[v]);b.loft(.95,1.5,{0,-.1,.85,1.4,.1},{0,-.2,.68,.9,.1},Pane);for(int s:{-1,1})for(int e:{-1,1})b.put(Oval,{.85*s,.35,1.4*e},{.12,.35,.35},Dark);car[v]=f.add(b.take());}
        b.rod({0,0,0},{0,7,0},.09,Dark);b.box(-.12,.12,6.9,7.05,0,1.9,Dark);b.box(-.16,.16,6.8,6.92,1.1,1.9,Lamp);lamp=f.add(b.take());
        for(int i=0;i<9;++i){const auto q0_=d.of(-9,9);b.person(q0_,0,d.of(-1.4,1.4),i%3==0?Coat:i%3==1?Hull:Dark);}crowd=f.add(b.take());
        // 96 m of street along z, 20 m wide: kerbs, lanes, lamps, trees, cars, people.
        b.box(-10,10,-1.5,0,0,96,Dark);for(int s:{-1,1}){b.box(s>0?6:-10,s>0?10:-6,0,.16,0,96,Pave);for(int i=0;i<4;++i){b.place(lamp,{6.5*s,.16,12+24.*i},s>0?-M_PI/2:M_PI/2);if((i+s)%3)b.place(tree[(i+s+4)%4],{8.6*s,.1,24.*i+2},i,.7,.75,.7);}for(int i=0;i<3;++i)b.place(crowd,{8.*s,.16,16+30.*i+5*s},M_PI/2);}
        for(int i=0;i<12;++i)b.box(-.09,.09,0,.02,8*i,8*i+3.5,Hull);for(int i=0;i<7;++i){const int s=i%2?1:-1;b.place(car[i%3],{3.*s,0,6+13.*i},s>0?0:M_PI);}street=f.add(b.take());
        // 96 m of bridge along z with that street on it: three arches of 32 m.
        for(int i=0;i<3;++i)b.arch(0,16+32*i,-14,-1,16,9.4,14.4,11,Kit::Round,stone,M_PI/2);for(int s:{-1,1})for(int i=0;i<16;++i)b.place(rail,{10.05*s,0,6.*i+6},M_PI/2);b.place(street,{0,.02,0});span=f.add(b.take());
        b.Kit::shuttle({0,0,0},0);shuttle=f.add(b.take());
        for(int v=0;v<2;++v){for(int i=0;i<70;++i){const P q0_{d.of(-5.6,5.6),d.of(.1,.9),d.of(-3.6,3.6)};const auto q1_=d.of(.18,.5);const auto q2_=d.of(.1,1.2);spray(q0_,q1_,q2_,d.of(0,6.28));}if(!v)for(int i=0;i<3;++i){const P q0_{-4.+4*i+d.of(-1,1),0,d.of(-2.4,2.4)};const auto q1_=d.of(0,6);const auto q2_=d.of(.4,.7);const auto q3_=d.of(.4,.75);b.place(tree[i],q0_,q1_,q2_,q3_,d.of(.4,.7));}(v?Build::shrubs:Build::grove)=f.add(b.take());}
    }
};
// The way monolith builders build: a core, and a facing of thick pieces in uneven districts. In them, by share: quiet
// wall, deep niche with storeys at its back, rows of hall arches, open storeys. `open(x,y)` is true inside a gate.
struct Monolith {
    Library& lib;Build& b;Dice& d;int mat=Sand;
    // Frame of b: this wall's lower left corner, x along it, z into it. thick: depth of the facing.
    template<class Open> void wall(double x0,double x1,double y0,double y1,double thick,Open open,int level=0){
        const double w=x1-x0,h=y1-y0;int n=0;for(int i=0;i<5;++i)for(int j=0;j<5;++j)n+=open(x0+w*(i+.5)/5,y0+h*(j+.5)/5);
        if(n==25)return;
        const bool mixed=n>0;
        if(mixed?std::max(w,h)>15:(w>125||h>125||(level<2&&std::max(w,h)>70&&d.odds(.5)))){
            const bool across=w*d.of(.8,1.25)>h;const double f=mixed?.5:d.of(.34,.66),m=across?x0+w*f:y0+std::round(h*f/4)*4;
            if(across){wall(x0,m,y0,y1,thick,open,level+1);wall(m,x1,y0,y1,thick,open,level+1);}else{wall(x0,x1,y0,m,thick,open,level+1);wall(x0,x1,m,y1,thick,open,level+1);}return;
        }
        if(mixed){if(n<13)b.box(x0,x1,y0,y1,thick*.45,thick,mat);return;}
        cell(x0,x1,y0,y1,thick);
    }
    void grid(int part,double unitX,double unitY,double x0,double x1,double y0,double y1,double z,double ownX=0,double ownY=0){  // unit: wanted size, own: size of the part
        if(!ownX)ownX=unitX,ownY=unitY;const int nx=std::max(1,int(std::lround((x1-x0)/unitX))),ny=std::max(1,int(std::lround((y1-y0)/unitY)));const double sx=(x1-x0)/nx,sy=(y1-y0)/ny;
        for(int i=0;i<nx;++i)for(int j=0;j<ny;++j){const auto q0_=part<0?lib.storeys[int(d.of(0,2.999))]:part;b.place(q0_,{x0+sx*(i+(part==lib.hall?.5:0)),y0+sy*j,z},0,sx/ownX,sy/ownY,1,unsigned(d.next()));}
    }
    void cell(double x0,double x1,double y0,double y1,double thick){
        const double w=x1-x0,h=y1-y0,r=d.of(0,1);
        if(w<11||h<11||r<.46){                                              // quiet, but cast in lifts, sometimes with a stair
            const double z=d.of(0,.3)*thick;const int n=std::max(1,int(h/d.of(26,44)));const bool climb=h>44&&w>22&&thick-z>5&&d.odds(.55);const double x=x0+w*d.of(.3,.7);
            // Stairs stand in a shaft between two walls, never outside on the wall.
            for(int i=0;i<n;++i){const double lo=y0+h*i/n+(i?.25:0),hi=y0+h*(i+1)/n,f=z+(i%2)*.35;if(climb){b.box(x0+.15,x-5.4,lo,hi,f,thick,mat);b.box(x+5.4,x1-.15,lo,hi,f,thick,mat);}else b.box(x0+.15,x1-.15,lo,hi,f,thick,mat);}
            if(climb){b.box(x-5.4,x+5.4,y0,y1,std::min(thick-.4,z+4.2),thick,mat);b.box(x-5.4,x+5.4,y1-2.2,y1,z,thick,mat);const int k=std::max(1,int(std::lround((h-3)/48)));for(int j=0;j<k;++j)b.place(lib.stairs,{x,y0+(h-3)/k*j,z+3.4},0,1,(h-3)/k/48,1);}
            if(w>20&&d.odds(.6))for(int j=0;j<2;++j){const double y=y0+std::floor(d.of(.1,.8)*h/4)*4,x=x0+d.of(.05,.4)*w;b.place(lib.row,{x,y,z-.35},0,std::min(1.,(x1-x-2)/48),1,1,unsigned(d.next()));}
        }else if(r<.66&&w>30&&h>30&&thick>8){                                  // niche: frame, storeys at the back, ledge with trees
            const double s=w*d.of(.1,.2),t=h*d.of(.08,.18),f=h*d.of(.05,.12);b.box(x0,x0+s,y0,y1,0,thick,mat);b.box(x1-s,x1,y0,y1,0,thick,mat);b.box(x0+s,x1-s,y1-t,y1,0,thick,mat);b.box(x0+s,x1-s,y0,y0+f,0,thick,mat);
            grid(-1,48,48,x0+s,x1-s,y0+f,y1-t,thick-5.2);for(double x=x0+s+4;x<x1-s-3;x+=d.of(6,17)){const auto q0_=lib.tree[int(d.of(0,1.99))];b.place(q0_,{x,y0+f,3},d.of(0,6),.5,.55,.5);}
            for(double x=x0+s;x+6<x1-s;x+=6)b.place(lib.rail,{x,y0+f,.3});
        }else if(r<.84&&thick>5){                                               // one or two rows of halls of unequal size, quiet wall above
            const double size=d.odds(.3)?1.7:d.of(.8,1.15);double y=y0;const int rows=h>70&&d.odds(.6)?2:1;
            for(int j=0;j<rows&&y+27*size<=y1+6;++j){const double c=std::min(y1,y+27*size*(j?.72:1));b.box(x0,x1,c-(c-y)*.1,c,0,thick,mat);grid(lib.hall,16*size*(j?.72:1),24*size*(j?.72:1),x0,x1,y,c-(c-y)*.1,std::min(1.5,thick-5),16,24);y=c;}
            if(y1-y>1){const double z=d.of(.1,.35)*thick;b.box(x0+.15,x1-.15,y,y1,z,thick,mat);if(y1-y>12)for(int j=0;j<2;++j){const P q0_{x0+d.of(.05,.4)*w,y+4+std::floor(d.of(0,.6)*(y1-y-8)/4)*4,z-.35};b.place(lib.row,q0_,0,std::min(1.,.5*w/48),1,1,unsigned(d.next()));}}
        }else grid(-1,48,48,x0,x1,y0,y1,std::max(0.,thick-6));
    }
    // A whole body: core, three faces, and a used roof.
    void block(double x0,double x1,double y0,double y1,double z0,double z1){
        const double t=std::clamp(.12*std::min(x1-x0,z1-z0),5.6,12.);b.box(x0+t,x1-t,y0,y1-.5,z0+t,z1-t*.2,mat);const P at=b.at;const double yaw=b.yaw;auto shut=[](double,double){return false;};
        wallAt(x0,z0,0,x1-x0,y0,y1,t,shut);wallAt(x0,z1,M_PI/2,z1-z0,y0,y1,t,shut);wallAt(x1,z0,-M_PI/2,z1-z0,y0,y1,t,shut);b.at=at;b.yaw=yaw;roof(x0,x1,y1,z0,z1);
    }
    template<class Open> void wallAt(double x,double z,double spin,double w,double y0,double y1,double t,Open open){const P at=b.at;const double yaw=b.yaw;b.at=at+b.turn({x,0,z});b.yaw=yaw+spin;wall(0,w,y0,y1,t,open);b.at=at;b.yaw=yaw;}
    void roof(double x0,double x1,double y,double z0,double z1){
        b.box(x0,x1,y-.6,y,z0,z1,Pave);b.box(x0,x1,y,y+1.1,z0,z0+.5,mat);const double w=x1-x0,q=z1-z0;
        b.bare(x0,x1,y,z0,z1);if(w>9&&q>9){                              // one deep bed along the front, one shallow one at the back; soil in kerbs of cut stone
            const double c=x0+w*d.of(.05,.4),e=c+w*d.of(.3,.55),f=z0+2.6,g=f+std::min(7.,q*.3);b.box(c-.4,e+.4,y,y+.9,f-.4,g+.4,Ashlar);b.bed(c,e,y+.91,f,g,1.2,30,.6,.8,true);
            const double h=z0+q*.62,k=z1-1.5;b.box(x0+1.5,x0+w*.6,y,y+.4,h,k,Bark);b.bed(x0+1.7,x0+w*.6-.2,y+.41,h+.2,k-.2,.35,30,.35,.4);
        }
        for(double x=x0+10;x<x1-10;x+=d.of(14,50))b.place(lib.crowd,{x,y,z0+2.4});
    }
};
// Four unequal arches, H metres high in all. Only the primary form grows with H.
inline Setting arches(Build& b,Library& lib,double H,uint64_t seed){
    Dice d(seed);Monolith m{lib,b,d};const double s=H/740,g=10;                     // g: level of the street
    const double r[4]={95*s,190*s,60*s,125*s},line[4]={90*s,70*s,60*s,110*s},rise[4]={210*s,330*s,130*s,240*s},top[4]={470*s,620*s,360*s,520*s},D=170*s,T=std::clamp(.08*D,5.6,12.);double x=-640*s;
    for(int i=0;i<4;++i){
        const double pier=std::max(14.,(60+20*(i%2))*s),half=r[i]+pier,c=x+half,y1=g+line[i],y2=y1+rise[i]+45*s,tall=g+top[i];
        for(int e:{-1,1}){const double a=e<0?c-half:c+r[i]+T*.6,q=e<0?c-r[i]-T*.6:c+half;b.box(a,q,deep,y1,-D+T,D,Sand);b.box(a-1,q+1,deep,g,-D-2,D,Sand);}
        b.arch(c,T/2,y1,tall-1,half,D-T/2,r[i],rise[i],Kit::Rise,Sand);
        auto open=[&](double u,double y){const double v=(u-half)/r[i];return std::abs(v)<1&&y<y1+rise[i]*(1-v*v)+4;};
        m.wallAt(c-half,-D,0,2*half,g,tall,T,open);
        auto shut=[](double,double){return false;};                              // inner sides of the gate: storeys all the way in
        m.wallAt(c+r[i],D,M_PI/2,2*D-T,g,y1,T*.6,shut);m.wallAt(c-r[i],-D+T,-M_PI/2,2*D-T,g,y1,T*.6,shut);
        const int n=std::max(18,int(r[i]/5));const double fat=1.6+.07*r[i];                                    // ring of single stones, and ribs further in
        for(int k=0;k<1+int(D/60);++k)for(int j=0;j<n;++j){
            auto pt=[&](double q){return P{c+r[i]*q,y1+rise[i]*(1-q*q),0};};const P a=pt(-1+2.*j/n),e=pt(-1+2.*(j+1)/n),dir=(e-a).unit(),out=P{0,0,1}.cross(dir);const double f=k?.45:1;
            const P mid=(a+e)*.5+out*(k?-1.2:fat*.75)+P{0,0,k?-D+120.*k:-D+T*.5-(j%2?1.2:0)};if(mid.z>D)continue;
            // Wedge stones: as wide outside as the curve asks for there, so no gaps open between them.
            auto upright=[&](double q){return P{2*rise[i]*q/r[i],1,0}.unit();};const double lo=(k?-1.2:fat*.75)-fat*f,hi=lo+2*fat*f,deep_=k?2.4:T*.5+2;      // joints stand square to the curve
            const P na=upright(-1+2.*j/n),ne=upright(-1+2.*(j+1)/n),A=a+na*(lo/na.dot(out)),E=e+ne*(lo/ne.dot(out)),A2=a+na*(hi/na.dot(out)),E2=e+ne*(hi/ne.dot(out)),c0=(a+e)*.5;
            const double h0=(E-A).dot(dir)/2-.05,h1=(E2-A2).dot(dir)/2-.05,o0=((A+E)*.5-c0).dot(dir),o1=((A2+E2)*.5-c0).dot(dir),M=std::max(h0,h1)+std::abs(o1-o0);if(h0<=0||h1<=0)continue;
            Solid& q=b.put(Loft,mid+dir*((o0+o1)/2),{M,fat*f,deep_},Sand);const double sv[8]={(h0+h1)/2/M,1,(h1-h0)/2/M,0,(o1-o0)/2/M,0,0,0};std::copy(sv,sv+8,q.s);q.u=b.turn(dir);q.v=b.turn(out);q.w=b.turn({0,0,1});
        }
        if(i==0)m.wallAt(c-half,D,M_PI/2,2*D,g,tall,T,shut);
        if(i==3)m.wallAt(c+half,-D,-M_PI/2,2*D,g,tall,T,shut);
        m.roof(c-half,c+half,tall,-D,D);
        const double w=half*d.of(.35,.6),o=(half-w)*d.of(-1,1),up=tall+d.of(70,120)*s*(i==1?1:1.4);if(i!=1&&up-tall>14)m.block(c+o-w,c+o+w,tall,up,-D*.7,D*.5);
        if(i==1){m.block(c-.42*half,c+.3*half,tall,g+H-.0,-D*.62,D*.4);}
        x+=2*half;
    }
    // The street from the viewer through the great gate, streets along the foot, a bridge across the gate at a third of its height.
    const double c=-640*s+2*(r[0]+std::max(14.,60*s))+r[1]+std::max(14.,80*s),far=1.5*H+140;
    b.box(c-400*s-30,c+900*s+60,-40,g-.02,-D-60,-D+4,Pave);b.box(c-r[1],c+r[1],-40,g-.03,-D-10,D+60,Pave);b.box(c-13,c+13,-40,g-1.4,-far-40,-D-50,Pave);
    const double eye=-D-.86*H-14;                                                  // the viewer's place on the pavement: 1.5 m past a lamp
    for(double z=eye-13.5-96;z<D+100;z+=96)b.place(lib.street,{c,g,z},0,1,1,1,unsigned(z+9999));
    for(double q=c-380*s;q<c+700*s;q+=96)b.place(lib.street,{q,g+.03,-D-26},M_PI/2,1,1,1,unsigned(q+5555));
    for(double q=c-380*s;q<c+800*s;q+=d.of(9,30))if(std::abs(q-c)>16){const auto q0_=lib.tree[int(d.of(0,3.99))];const P q1_{q,g,-D-d.of(40,56)};b.place(q0_,q1_,d.of(0,6));}
    // Low houses along the street, the first thing the eye can measure. None of them near the viewer.
    for(int e:{-1,1})for(double z=-D-75;z>-far+150;){const double w=d.of(16,46),q=d.of(14,34),h=d.of(8,30);if(d.odds(.8)){const double a=e>0?c+24+d.of(0,9):c-24-d.of(0,9)-q;b.box(a-3,a+q+3,-40,g,z-w-3,z+3,Pave);m.block(a,a+q,g,g+h,z-w,z);}z-=w+d.of(5,26);}
    if(r[1]>60){
        const double y=g+line[1]+.18*rise[1],wide=r[1]*std::sqrt(1-.18);const int n=std::max(1,int(std::ceil(2*wide/96)));for(int e=0;e<(H>600?2:1);++e)for(int i=0;i<n;++i)b.place(lib.span,{c-wide+2*wide*i/n,y+e*.3*rise[1]*0+e*62,-D*.35+e*D*.7},M_PI/2,1,1,2*wide/n/96,unsigned(i+77*e));
        for(int i=1;i<n;++i)b.loft(g-2,y-13,{c-wide+2*wide*i/n,-D*.35,5,11,1},{c-wide+2*wide*i/n,-D*.35,3.5,9,1},Sand);
    }
    const int craft=int(3+H/45);for(int i=0;i<craft;++i){const double u=d.of(-.62,.62),v=d.of(.12,.9);{const P q0_{c+u*r[1],g+16+v*(line[1]+rise[1]*(1-u*u)-28),-D-d.of(-.6,1.2)*H*.5};b.place(lib.shuttle,q0_,d.of(-.4,.4)+(i%2?M_PI/2:-M_PI/2));}}
    return {"four arches in steps",0,-1500,90,{c+4.6,g+1.86,eye},{c-.02*H,g+.40*H,0},76};
}
}
