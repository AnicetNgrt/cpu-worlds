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
#include <memory>
#include <type_traits>
// Scale in steps. Sizes tied to people are fixed in metres and only their number grows with a body:
//   railing, step, door 1 m / storey, window, car 4 m / hall, tree, shuttle 20 m / district 100 m / gate 200 m and up.
// Each step stands visibly inside the next. Repeated things are parts, placed as copies, up to five levels deep.
#include "sure.hpp"
#include "bodies.hpp"
#include "skin.hpp"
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
struct Found {double t=1e30;P n;int mat=0;double size=1;unsigned key=0;P local,ln,ax[3];bool hit=false;int id=0;const Solid* what=nullptr;P ld;unsigned owner=0,house=0,crew=0;};      // house: same number for everything that belongs to one lot, 0 if none
//   // local, ln: point and normal in the hit part's own frame; ax: that frame's axes outside; what: the solid, ld: the ray in its frame, owner: the copy it belongs to (one flat's windows share it)
struct Box3 {P lo{1e30,1e30,1e30},hi{-1e30,-1e30,-1e30};void add(P a,P b){lo={std::min(lo.x,a.x),std::min(lo.y,a.y),std::min(lo.z,a.z)};hi={std::max(hi.x,b.x),std::max(hi.y,b.y),std::max(hi.z,b.z)};}};
struct Part {
    std::vector<Solid> solid;std::vector<Copy> copy;std::vector<Bed> bed;Box3 box;                      // beds: stored once per part
    struct Node {float lo[3],hi[3];int a,b;};
    // PERI_CIV_TREE8: the same tree with eight boxes a step, the very boxes of the tree of two. child: >= 0 a node, else a leaf: ~(place in order * 4 + bodies - 1). cut: which box was opened at step 1 to 7 (three bits each), from bit 24 how many boxes.
    struct alignas(64) Wide {float side[6][8];int child[8];unsigned cut;int many()const{return int(cut>>24);}};static_assert(sizeof(Wide)==256);std::vector<Wide> wide;
    struct RayTree {
        std::vector<Node> node;std::vector<int> order,start;
        // A ray's first 40 m lie within 20 m of their midpoint.
        // List every bound in reach of each 32 m cell. The leaf
        // still checks its own exact body or copy subtree.
        std::vector<Node> leaf;
        std::vector<int> begin,items;
        static constexpr int side=128,rows=32,count=side*rows*side;
        static int address(int x,int y,int z){return x+side*(y+rows*z);}
        void index(const std::vector<Box3>& boxes,const std::vector<int>& ids){
            if(ids.empty()||ids.size()>20000)return;
            struct Cell {int x0,x1,y0,y1,z0,z1;};
            std::vector<Cell> spans;spans.reserve(ids.size());int refs=0;
            const auto part=[](double x,int n){return int(std::clamp(x/32.+n*.5,0.,double(n-1)));};
            for(int i:ids){
                const Box3& b=boxes[size_t(i)];
                const Cell c{part(b.lo.x-20.1,side),part(b.hi.x+20.1,side),
                             part(b.lo.y-20.1,rows),part(b.hi.y+20.1,rows),
                             part(b.lo.z-20.1,side),part(b.hi.z+20.1,side)};
                refs+=(1+c.x1-c.x0)*(1+c.y1-c.y0)*(1+c.z1-c.z0);if(refs>2000000)return;
                spans.push_back(c);
            }
            leaf.reserve(ids.size());
            for(int i:ids){
                const Box3& b=boxes[size_t(i)];const int n=int(leaf.size());
                leaf.push_back(Node{{float(b.lo.x-.01),float(b.lo.y-.01),float(b.lo.z-.01)},
                                    {float(b.hi.x+.01),float(b.hi.y+.01),float(b.hi.z+.01)},n,-1});
            }
            begin.assign(count+1,0);
            const auto visit=[&](const auto& put){
                for(size_t i=0;i<spans.size();++i){
                    const Cell& c=spans[i];
                    for(int z=c.z0;z<=c.z1;++z)for(int y=c.y0;y<=c.y1;++y)
                        for(int x=c.x0;x<=c.x1;++x)put(address(x,y,z),int(i));
                }
            };
            visit([&](int c,int){++begin[c+1];});
            for(int i=1;i<=count;++i)begin[i]+=begin[i-1];
            items.resize(size_t(refs));auto next=begin;
            visit([&](int c,int i){items[size_t(next[c]++)]=i;});
        }
        int cell(P o,P d,double from,double far)const{
            if(begin.empty()||!(d.dot(d)<1.001))return -1;
            const P m=o+d*((from+far)*.5);
            if(!(m.x>=-2048&&m.x<2048&&m.z>=-2048&&m.z<2048&&m.y>=-512&&m.y<512))return -1;
            const int c=address(std::min(side-1,int((m.x+2048)/32)),std::min(rows-1,int((m.y+512)/32)),std::min(side-1,int((m.z+2048)/32)));
            return begin[c+1]-begin[c]<=24?c:-1;
        }
    };
    std::shared_ptr<const RayTree> rays;
    std::vector<Node> node;std::vector<int> order;bool gone=false;       // order: solid i, or copy as -1-i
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
struct Spatial;
struct Forest {
    std::shared_ptr<const Spatial> spatial;
    int compiled=-1;
    void compile(int which);
    size_t indexBytes()const;
    bool accelerate(int which,P o,P d,double from,Found& h,bool any,unsigned key)const;
    std::vector<Part> part;static inline bool bare=false;               // bare: leave out the stand-in leaves; the beds stay for real plants
    bool eight=true;                                        // false: nobody asks trace() of these bodies (the hanging city has a walk of its own), so no tree of eight for them
    static Forest noEight(){Forest q;q.eight=false;return q;}
    std::vector<int> none;                                  // PERI_CIV_NATURE: bodies that stood for plants; whoever places one places nothing
    int add(Part p){if(!none.empty())p.copy.erase(std::remove_if(p.copy.begin(),p.copy.end(),[&](const Copy& c){return std::find(none.begin(),none.end(),int(c.part))!=none.end();}),p.copy.end());if(bare)p.solid.erase(std::remove_if(p.solid.begin(),p.solid.end(),[](const Solid& s){return s.mat==Leaf;}),p.solid.end());clearBeds(p);finish(p);p.solid.shrink_to_fit();p.copy.shrink_to_fit();p.bed.shrink_to_fit();p.node.shrink_to_fit();p.order.shrink_to_fit();part.push_back(std::move(p));return int(part.size())-1;}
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
    static bool eightOn(){static const bool on=[]{const char* v=std::getenv("PERI_CIV_TREE8");return !v||*v!='0';}();return on;}      // the tool that makes a seat wants the tree of two
    static constexpr int WAITS=256;
    // Built from the finished tree of two: the largest inner box is opened until there are eight.
    static void widen(Part& p){
        p.wide.clear();if(p.node.empty())return;int deepest=0;
        const auto area=[&](int i){const auto& n=p.node[size_t(i)];const double x=double(n.hi[0])-n.lo[0],y=double(n.hi[1])-n.lo[1],z=double(n.hi[2])-n.lo[2];return x*y+y*z+z*x;};
        const auto fill=[&](const auto& self,int me,int root,int deep)->void{
            int have[8],n=1;unsigned cut=0;have[0]=root;deepest=std::max(deepest,deep);
            while(n<8){int best=-1;double most=-1;for(int i=0;i<n;++i)if(p.node[size_t(have[i])].b>=0){const double a=area(have[i]);if(a>most)most=a,best=i;}if(best<0)break;const auto& c=p.node[size_t(have[best])];have[best]=c.a;cut|=unsigned(best)<<(3*(n-1));have[n++]=c.b;}
            Part::Wide w;std::memset(&w,0,sizeof w);w.cut=cut|unsigned(n)<<24;int in=0,to[8];const int first=int(p.wide.size());
            for(int k=0;k<8;++k){for(int s=0;s<3;++s){w.side[s][k]=1e38f;w.side[s+3][k]=-1e38f;}w.child[k]=-1;if(k>=n)continue;const auto& c=p.node[size_t(have[k])];for(int s=0;s<3;++s){w.side[s][k]=c.lo[s];w.side[s+3][k]=c.hi[s];}
                if(c.b<0){if(c.b<-4){std::fprintf(stderr,"PERI_CIV_TREE8 FAULT: leaf of %d\n",-c.b);std::abort();}w.child[k]=~(c.a*4-c.b-1);}else{to[in]=have[k];w.child[k]=first+in++;}}
            p.wide[size_t(me)]=w;p.wide.resize(p.wide.size()+size_t(in));for(int k=0;k<in;++k)self(self,first+k,to[k],deep+1);
        };
        p.wide.reserve(p.node.size()/5+2);p.wide.resize(1);fill(fill,0,0,0);p.wide.shrink_to_fit();
        if(deepest*7+8>WAITS){std::fprintf(stderr,"PERI_CIV_TREE8: a part is %d deep, it keeps the old walk\n",deepest);for(auto* v:{&p.wide})std::vector<Part::Wide>().swap(*v);return;}
        // Moon: the tree of two stays, lamp rays (civ-lampray, civ-lampwide) and the sun list walk it.
    }
    static bool& keepTwo(){static bool k=false;return k;}      // only the test program sets it
#endif
    void finish(Part& p)const{
        names(p);
        std::vector<Box3> b;p.order.clear();p.node.clear();p.box={};
        for(size_t i=0;i<p.solid.size();++i){const P e=p.solid[i].reach();Box3 q;q.add(p.solid[i].c-e,p.solid[i].c+e);b.push_back(q);p.order.push_back(int(i));}
        for(size_t i=0;i<p.copy.size();++i){b.push_back(bounds(p.copy[i]));p.order.push_back(int(p.solid.size()+i));}
        for(const auto& q:b)p.box.add(q.lo,q.hi);if(b.empty())p.box={{0,0,0},{0,0,0}};
        if(!b.empty())split(p,b,0,int(b.size()));
        for(int& i:p.order)if(i>=int(p.solid.size()))i=-1-(i-int(p.solid.size()));
#ifdef __AVX2__
        if(eightOn()&&eight)widen(p);
#endif
        separate(p,b);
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
    static int split(Part& p,const std::vector<Box3>& b,int a,int e,int depth=0){return Splitter(p,b).go(p.node,a,e,depth,-1);}      // for the whole list only: a=0, e=all. Threads are joined on return, children stand after their box
    // A long thin arch makes a complete valley appear nearly six
    // times wider. A hollow hoop's Cartesian bounds span the whole
    // interior of the wheel. Split those bounds, not the geometry.
    // The original tree stays in use for contacts, lamps and tooling.
    void separate(Part& p,const std::vector<Box3>& boxes)const{
        p.rays.reset();
        if(!p.wide.empty()||p.copy.size()<64||p.solid.size()<32)return;
        const P extent=p.box.hi-p.box.lo;
        if(!(extent.x>2600&&extent.z>2600))return;
        int hoops=0;
        const auto hoop=[](const Solid& b){
            return b.kind==Arch&&b.h.x>800&&b.h.x==b.h.y&&b.h.z<12&&
                b.u.x==1&&b.u.y==0&&b.u.z==0&&b.v.x==0&&b.v.y==0&&b.v.z==1&&
                b.w.x==0&&b.w.y==1&&b.w.z==0&&b.s[0]==0&&b.s[1]==0&&
                b.s[2]>.90&&b.s[2]<1&&b.s[2]==b.s[3]&&b.s[4]==0&&b.s[5]==0&&
                b.s[6]==1&&b.s[7]==1;
        };
        for(const auto& b:p.solid)hoops+=hoop(b);
        if(hoops<2)return;
        std::vector<Box3> bounds_;std::vector<int> ids,start;
        const auto insert=[&](int id,int at,const Box3& b){
            ids.push_back(id);start.push_back(at);bounds_.push_back(b);
        };
        for(size_t i=0;i<p.solid.size();++i){
            const auto& b=p.solid[i];
            if(hoop(b)){
                // Consecutive endpoints do not cross a quadrant.
                // Each coordinate is monotone on this arc for either radius.
                constexpr int pieces=128;
                constexpr double step=6.2831853071795864769/pieces;
                const double r=b.h.x,hole=r*b.s[2];
                for(int j=0;j<pieces;++j){
                    Box3 q;
                    for(double angle:{step*j,step*(j+1)}){
                        const double x=std::sin(angle),z=std::cos(angle);
                        for(double w:{hole,r})q.add(b.c+P{x*w,-b.h.z,z*w},b.c+P{x*w,b.h.z,z*w});
                    }
                    insert(int(i),0,q);
                }
            }else if(b.kind==Cylinder&&b.h.y>110&&b.h.x<5&&b.h.z<5){
                // Diagonal stays between the rim and hub.
                const int n=std::min(24,1+int(b.h.y/45));
                Solid small=b;small.h.y=b.h.y/n;const P h=small.reach();
                for(int j=0;j<n;++j){const P c=b.c+b.v*(small.h.y*(2*j+1-n));Box3 t;t.add(c-h,c+h);insert(int(i),0,t);}
            }else insert(int(i),0,boxes[i]);
        }
        const int solids=int(ids.size());
        for(size_t i=0;i<p.copy.size();++i){
            const auto& c=p.copy[i];const Part& child=part[size_t(c.part)];const int id=-1-int(i);
            const P d=child.box.hi-child.box.lo;
            const auto unit=[](P q){return std::abs(q.dot(q)-1)<1e-10;};
            if(child.node.empty()||!child.wide.empty()||child.gone||
               std::max({d.x,d.y,d.z})<350||c.sx!=1||c.sy!=1||c.sz!=1||
               !unit(c.u)||!unit(c.v)||!unit(c.w)||std::abs(c.u.dot(c.v))>1e-10||
               std::abs(c.v.dot(c.w))>1e-10||std::abs(c.w.dot(c.u))>1e-10){
                insert(id,0,boxes[p.solid.size()+i]);continue;
            }
            // Promote a disjoint cut of the child's existing search
            // tree into this one. Leaves still use the same local ray,
            // source body pointer, transforms and placement key.
            int list[20]={0},n=1;
            while(n<20){
                int pick=-1;double best=0;
                for(int j=0;j<n;++j){
                    const auto& v=child.node[size_t(list[j])];if(v.b<0)continue;
                    const double x=v.hi[0]-v.lo[0],y=v.hi[1]-v.lo[1],z=v.hi[2]-v.lo[2];
                    const double cost=x*y+y*z+z*x;if(cost>best){best=cost;pick=j;}
                }
                if(pick<0)break;
                const auto& v=child.node[size_t(list[pick])];list[pick]=v.a;list[n++]=v.b;
            }
            for(int j=0;j<n;++j){
                const auto& a=child.node[size_t(list[j])];Box3 q;
                for(int k=0;k<8;++k){
                    const P t=c.at+c.u*(k&1?a.hi[0]:a.lo[0])+c.v*(k&2?a.hi[1]:a.lo[1])+c.w*(k&4?a.hi[2]:a.lo[2]);q.add(t,t);
                }
                insert(id,list[j],q);
            }
        }
        Part tmp;tmp.order.resize(ids.size());Splitter build(tmp,bounds_);build.solids=solids;
        build.go(tmp.node,0,int(ids.size()),0,-1);
        auto m=std::make_shared<Part::RayTree>();m->node=std::move(tmp.node);
        m->order.reserve(ids.size());m->start.reserve(ids.size());
        for(int i:tmp.order){m->order.push_back(ids[size_t(i)]);m->start.push_back(start[size_t(i)]);}
        m->index(bounds_,tmp.order);
        p.rays=std::move(m);
    }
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
            const int step=std::max(x,y),left=std::min(x,y);Tight a,b;for(int k=0;k<n;++k){int m=k;while(m>step)m=up(m);if(m==left)tight(q,c,k,a);else if(m==step)tight(q,c,k,b);}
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
    static void tight(const Part&,const Part::Wide& c,int k,Tight& to){const float l[3]={c.side[0][k],c.side[1][k],c.side[2][k]},h[3]={c.side[3][k],c.side[4][k],c.side[5][k]};to.add(l,h);}
    // The same question as stands(), asked of the box in the node.
    static bool passes(const Part::Wide& c,int k,P o,const Slope& d,double r,double from,double far){
        const double ax=(c.side[0][k]-r-o.x)*d.x,bx=(c.side[3][k]+r-o.x)*d.x,ay=(c.side[1][k]-r-o.y)*d.y,by=(c.side[4][k]+r-o.y)*d.y,az=(c.side[2][k]-r-o.z)*d.z,bz=(c.side[5][k]+r-o.z)*d.z;
        return !(std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from})>std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far}));
    }
    bool wins(const Solid& s,const Found& h,const Way* w)const{if(!h.what)return s.kind==Tube;return sooner(w)?h.what->kind!=Tube:s.kind==Tube;}
    __attribute__((noinline)) bool trace8(const Part& q,[[maybe_unused]] int which,P o,P d,double from,Found& h,bool any,unsigned key,const Way* up)const{
        const Slope slope(d);struct Next{int i;float t;} st[WAITS];int n=0;bool found=false;Way me{up,&q,o,d,from};
        // One number more or less in the last place must never lose a body: near sides are counted from a start moved forward, far sides from one moved back, and the result gets room.
        const double od[3]={o.x,o.y,o.z},dd[3]={d.x,d.y,d.z};__m256 on[3],of[3],in[3];int near_[3];
        for(int k=0;k<3;++k){const double e=std::abs(dd[k])<1e-14?1e-14:dd[k],room=std::abs(od[k])*3e-7+1e-30;const bool neg=e<0;near_[k]=neg?k+3:k;in[k]=_mm256_set1_ps(float(1/e));on[k]=_mm256_set1_ps(float(neg?od[k]-room:od[k]+room));of[k]=_mm256_set1_ps(float(neg?od[k]+room:od[k]-room));}
        const __m256 least=_mm256_set1_ps(float(from)*.999999f),less=_mm256_set1_ps(.9999994f),more=_mm256_set1_ps(1.0000006f);
        const auto high=[](double t){return float(t)*1.0000002f;};float far_=high(h.t);
        st[n++]={0,0.f};
        while(n){
            const Next s_=st[--n];if(s_.t>far_)continue;
            if(s_.i>=0){
                const Part::Wide& w=q.wide[size_t(s_.i)];
                const auto lo=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]]),on[k]),in[k]);};
                const auto hi=[&](int k){return _mm256_mul_ps(_mm256_sub_ps(_mm256_load_ps(w.side[near_[k]>2?near_[k]-3:near_[k]+3]),of[k]),in[k]);};
                const auto child=[&](int k){return w.child[k]>=0?w.child[k]:~(s_.i*8+k);};
                const __m256 a=_mm256_max_ps(_mm256_mul_ps(_mm256_max_ps(_mm256_max_ps(lo(0),lo(1)),lo(2)),less),least),b=_mm256_min_ps(_mm256_mul_ps(_mm256_min_ps(_mm256_min_ps(hi(0),hi(1)),hi(2)),more),_mm256_set1_ps(far_));
                unsigned in_=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(a,b,_CMP_LE_OQ)));if(!in_)continue;
                const int k0=__builtin_ctz(in_);in_&=in_-1;alignas(32) float t[8];
                if(!in_){st[n++]={child(k0),_mm256_cvtss_f32(_mm256_permutevar8x32_ps(a,_mm256_castsi128_si256(_mm_cvtsi32_si128(k0))))};continue;}
                _mm256_store_ps(t,a);const int base=n;st[n++]={child(k0),t[k0]};
                while(in_){const int k=__builtin_ctz(in_);in_&=in_-1;int j=n++;const float x=t[k];while(j>base&&st[j-1].t<x){st[j]=st[j-1];--j;}st[j]={child(k),x};}      // the nearest on top
                continue;
            }
            const Part::Wide& in_node=q.wide[size_t((~s_.i)>>3)];const int slot=(~s_.i)&7,is=~in_node.child[slot];const struct {int a,b;} c{is>>2,-((is&3)+1)};const double had=h.t;
            for(int i=c.a;i<c.a-c.b;++i){me.now=i;
                const int k=q.order[i];
                if(k>=0){double t;P m;const Solid& s=q.solid[k];double to=h.t;if(!any){long long u;std::memcpy(&u,&to,8);++u;std::memcpy(&to,&u,8);}if(meet(s,o,d,from,to,t,m)&&(t<h.t||any||(t==h.t&&wins(s,h,&me)))&&passes(in_node,slot,o,slope,0,from,had)){me.was=i;h.t=t;h.n=m;h.mat=s.mat;h.house=0;h.size=std::max({s.h.x,s.h.y,s.h.z});h.key=s.mat==Sheet||s.mat==Ashlar||s.mat==Lime?key:key*31u+s.name;h.local=o+d*t;h.what=&s;h.ld=d;h.owner=key;h.crew=0;h.ln=m;h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};h.hit=found=true;if(any)return true;}}
                else{
                    const Copy& e=q.copy[-1-k];const P r=o-e.at;const double was=h.t;
                    if(!passes(in_node,slot,o,slope,0,from,had))continue;if(trace(e.part,{r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz},{d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz},from,h,any,(key^e.seed)*2654435761u+e.name,&me)&&h.t<=was){me.was=i;
                        for(P& a:h.ax)a=e.u*a.x+e.v*a.y+e.w*a.z;
                        h.n=(e.u*(h.n.x/e.sx)+e.v*(h.n.y/e.sy)+e.w*(h.n.z/e.sz)).unit();if(e.dress)h.mat=dressed(e.dress,h.mat);if(e.house)h.house=e.house;if(key!=1&&q.copy.size()<=128&&h.owner==(key^e.seed)*2654435761u+e.name)h.crew=key;found=true;if(any)return true;
                    }
                }
            }
            far_=high(h.t);
        }
        return found;
    }
#endif
    // t stays the same number at every level, because the direction is scaled along with the ray.
    // Only the image path uses this routine. Contact tests and external
    // geometry queries still enter the original scalar trace() below.
    template<bool depthOnly>
    static bool imageMeet(const Solid& q,P o,P d,double from,double far,double& t,P& normal){
#ifdef __AVX2__
        if(q.kind==Box){
            // Project o-c and d in the three local axes simultaneously.
            const P e=o-q.c;
            static_assert(sizeof(P)==24&&__builtin_offsetof(Solid,u)==24&&__builtin_offsetof(Solid,v)==48&&__builtin_offsetof(Solid,w)==72&&__builtin_offsetof(Solid,h)==96);
            if(!(q.h.x>0&&q.h.y>0&&q.h.z>0))return meet(q,o,d,from,far,t,normal);
            const auto* data=reinterpret_cast<const unsigned char*>(&q);
            __m256d a,b,c;
            std::memcpy(&a,data+sizeof(P),32);
            std::memcpy(&b,data+2*sizeof(P),32);
            std::memcpy(&c,data+3*sizeof(P),32);
            const __m256d lo=_mm256_unpacklo_pd(a,b),hi=_mm256_unpackhi_pd(a,b);
            const __m256d X=_mm256_permute2f128_pd(lo,c,0x20),Y=_mm256_permute2f128_pd(hi,_mm256_permute_pd(c,5),0x20),Z=_mm256_permute2f128_pd(lo,c,0x31);
            const __m256d zero=_mm256_setzero_pd(),one=_mm256_set1_pd(1.),h=_mm256_setr_pd(q.h.x,q.h.y,q.h.z,1.);
            const auto project=[&](P v){
                const __m256d xy=_mm256_add_pd(_mm256_mul_pd(_mm256_set1_pd(v.x),X),_mm256_mul_pd(_mm256_set1_pd(v.y),Y));
                return _mm256_div_pd(_mm256_blend_pd(_mm256_add_pd(xy,_mm256_mul_pd(_mm256_set1_pd(v.z),Z)),zero,8),h);
            };
            const __m256d p=project(e),v=project(d);
            const __m256d z=_mm256_mul_pd(_mm256_add_pd(p,v),zero);
            if(_mm256_movemask_pd(_mm256_cmp_pd(z,z,_CMP_ORD_Q))!=15)return meet(q,o,d,from,far,t,normal);
            const __m256d sign=_mm256_castsi256_pd(_mm256_slli_epi64(_mm256_set1_epi64x(1),63)),size=_mm256_andnot_pd(sign,v),side=_mm256_xor_pd(p,_mm256_and_pd(sign,v));
            const __m256d flat=_mm256_cmp_pd(size,_mm256_set1_pd(1e-15),_CMP_LT_OQ);
            const __m256d in=_mm256_add_pd(one,side),out=_mm256_sub_pd(one,side);
            if(_mm256_movemask_pd(_mm256_and_pd(flat,_mm256_cmp_pd(_mm256_min_pd(in,out),zero,_CMP_LT_OQ)))&7)return false;
            const __m256d divisor=_mm256_blendv_pd(size,one,flat);
            alignas(32) double start[4],end[4];
            _mm256_store_pd(start,_mm256_blendv_pd(_mm256_div_pd(in,_mm256_or_pd(divisor,sign)),_mm256_set1_pd(-1e30),flat));
            _mm256_store_pd(end,_mm256_blendv_pd(_mm256_div_pd(out,divisor),_mm256_set1_pd(1e30),flat));
            const double enter=std::max(start[0],std::max(start[1],start[2]));
            const double leave=std::min(end[0],std::min(end[1],end[2]));
            if(!(enter>from&&enter<far&&enter<leave&&enter<1e30))return false;
            t=enter;
            if constexpr(!depthOnly){
                const int k=enter==start[0]?0:enter==start[1]?1:2;
                const double r=(_mm256_movemask_pd(v)>>k&1)?1.:-1.;
                const P n{k==0?r:0.,k==1?r:0.,k==2?r:0.};
                normal=(q.u*(n.x/q.h.x)+q.v*(n.y/q.h.y)+q.w*(n.z/q.h.z)).unit();
            }
            return true;
        }
#endif
        return meet(q,o,d,from,far,t,normal);
    }
#ifdef __AVX2__
    // Keep the binary tree, its doubles and its tie order. Evaluate
    // both child boxes together. Adjacent lanes hold t0 and -t1.
    struct TwoBoxes {
        __m256d ox,oy,oz,dx,dy,dz;
        static __m256d slope(double v){return _mm256_setr_pd(v,-v,v,-v);}
        TwoBoxes(P o,double x,double y,double z)
            :ox(_mm256_set1_pd(o.x)),oy(_mm256_set1_pd(o.y)),oz(_mm256_set1_pd(o.z)),
             dx(slope(x)),dy(slope(y)),dz(slope(z)){}
        static __m256d other(__m256d a){
            return _mm256_xor_pd(_mm256_permute_pd(a,5),_mm256_set1_pd(-0.));
        }
        static __m256d edges(__m128 v,__m256d o,__m256d d){
            const auto t=_mm256_mul_pd(_mm256_sub_pd(_mm256_cvtps_pd(v),o),d);
            return _mm256_min_pd(t,other(t));
        }
        static __m128 corners(const Part::Node& c,int offset){
            static_assert(sizeof(c)==32);
            __m128 p;std::memcpy(&p,reinterpret_cast<const unsigned char*>(&c)+offset,sizeof(p));
            return p;
        }
        void enter(const Part::Node& a,const Part::Node& b,double from,double far,double& x,double& y)const{
            __m128 ax=corners(a,0),ay=corners(a,12),az=corners(b,0),other_=corners(b,12);
            _MM_TRANSPOSE4_PS(ax,ay,az,other_);
            const auto x0=edges(ax,ox,dx),x1=edges(ay,oy,dy),x2=edges(az,oz,dz);
            const auto lim=_mm256_setr_pd(from,-far,from,-far);
            const auto t=_mm256_max_pd(_mm256_max_pd(x0,x1),_mm256_max_pd(x2,lim));
            const auto bad=_mm256_cmp_pd(t,other(t),_CMP_GT_OQ);
            const auto answer=_mm256_blendv_pd(t,_mm256_set1_pd(1e300),bad);
            x=_mm_cvtsd_f64(_mm256_castpd256_pd128(answer));
            y=_mm_cvtsd_f64(_mm256_extractf128_pd(answer,1));
        }
    };
#endif
    template<bool depthOnly=false>
    bool imageRay(int which,P o,P d,double from,Found& h,unsigned key=1,int first=0)const{
        const Part& q=part[size_t(which)];
        if(q.node.empty()||!q.wide.empty())return trace(which,o,d,from,h,false,key);
        const auto* cuts=first==0?q.rays.get():nullptr;
        const auto& tree=cuts?cuts->node:q.node;const auto& items=cuts?cuts->order:q.order;
        auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);bool found=false;struct Next{int i;double t;} st[64];int n=0;
        const auto enter=[&](const Part::Node& c){const double ax=(c.lo[0]-o.x)*ix,bx=(c.hi[0]-o.x)*ix,ay=(c.lo[1]-o.y)*iy,by=(c.hi[1]-o.y)*iy,az=(c.lo[2]-o.z)*iz,bz=(c.hi[2]-o.z)*iz;
            const double a=std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from}),b=std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),h.t});return a>b?1e300:a;};
#ifdef __AVX2__
        const TwoBoxes children(o,ix,iy,iz);
#endif
        {const double t=enter(tree[size_t(first)]);
            if(t<1e300){
                const double edge=std::min(h.t,from+40.);
                const int cell=cuts&&t<=edge?cuts->cell(o,d,from,edge):-1;
                if(cell<0)st[n++]={first,t};
                else{
                    // The full continuation is only reached when no
                    // closer member has already shortened the ray.
                    if(edge<h.t)st[n++]={first,edge};
                    for(int j=cuts->begin[cell];j<cuts->begin[cell+1];++j){
                        const int id=cuts->items[size_t(j)];
                        const double near=enter(cuts->leaf[size_t(id)]);
                        if(near<=edge)st[n++]={~id,near};
                    }
                }
            }
        }
        while(n){
            const Next s_=st[--n];if(s_.t>h.t)continue;const auto& c=s_.i<0?cuts->leaf[size_t(~s_.i)]:tree[size_t(s_.i)];
            if(c.b>=0){
#ifdef __AVX2__
                double ta,tb;children.enter(tree[size_t(c.a)],tree[size_t(c.b)],from,h.t,ta,tb);
#else
                const double ta=enter(tree[size_t(c.a)]),tb=enter(tree[size_t(c.b)]);
#endif
                if(ta<=tb){if(tb<1e300)st[n++]={c.b,tb};if(ta<1e300)st[n++]={c.a,ta};}else{if(ta<1e300)st[n++]={c.a,ta};st[n++]={c.b,tb};}continue;}      // the nearer box first
            for(int i=c.a;i<c.a-c.b;++i){
                const int k=items[i];
                if(k>=0){
                    double t;P m;const Solid& s=q.solid[k];
                    if(!imageMeet<depthOnly>(s,o,d,from,h.t,t,m))continue;
                    h.t=t;found=true;
                    if constexpr(!depthOnly){
                        h.n=m;h.mat=s.mat;h.house=0;h.size=std::max({s.h.x,s.h.y,s.h.z});h.key=s.mat==Sheet||s.mat==Ashlar||s.mat==Lime?key:key*31u+s.name;h.local=o+d*t;h.what=&s;h.ld=d;h.owner=key;h.crew=0;h.ln=m;h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};h.hit=true;
                    }
                }else{
                    const Copy& e=q.copy[-1-k];const P r=o-e.at;const double was=h.t;
                    const bool unit=e.sx==1&&e.sy==1&&e.sz==1;
                    const auto into=[&](P x){
                        const P a{x.dot(e.u),x.dot(e.v),x.dot(e.w)};
                        return unit?a:P{a.x/e.sx,a.y/e.sy,a.z/e.sz};
                    };
                    if(!imageRay<depthOnly>(e.part,into(r),into(d),from,h,(key^e.seed)*2654435761u+e.name,cuts?cuts->start[size_t(i)]:0)||!(h.t<=was))continue;
                    found=true;
                    if constexpr(!depthOnly){
                        for(P& a:h.ax)a=e.u*a.x+e.v*a.y+e.w*a.z;
                        h.n=(unit?e.u*h.n.x+e.v*h.n.y+e.w*h.n.z:e.u*(h.n.x/e.sx)+e.v*(h.n.y/e.sy)+e.w*(h.n.z/e.sz)).unit();if(e.dress)h.mat=dressed(e.dress,h.mat);if(e.house)h.house=e.house;if(key!=1&&q.copy.size()<=128&&h.owner==(key^e.seed)*2654435761u+e.name)h.crew=key;
                    }
                }
            }
        }
        return found;
    }
    // A shadow asks only for existence. Keep the same open interval,
    // copy scales and child order. No hit record travels up the stack.
    bool blocks(int which,P o,P d,double from,double far)const{
        return occluded(which,o,d,from,far);
    }
    bool occluded(int which,P o,P d,double from,double far,int first=0)const{
        const Part& q=part[size_t(which)];
#ifdef __AVX2__
        if(!q.wide.empty()){Found h;h.t=far;return trace(which,o,d,from,h,true);}
#endif
        if(q.node.empty()){
            if(q.gone){Found h;h.t=far;return trace(which,o,d,from,h,true);}
            return false;
        }
        const auto* cuts=first==0?q.rays.get():nullptr;
        const auto& tree=cuts?cuts->node:q.node;const auto& items=cuts?cuts->order:q.order;
        auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);int st[64];int n=0;
        const auto enter=[&](const Part::Node& c){const double ax=(c.lo[0]-o.x)*ix,bx=(c.hi[0]-o.x)*ix,ay=(c.lo[1]-o.y)*iy,by=(c.hi[1]-o.y)*iy,az=(c.lo[2]-o.z)*iz,bz=(c.hi[2]-o.z)*iz;
            const double a=std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from}),b=std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far});return a>b?1e300:a;};
#ifdef __AVX2__
        const TwoBoxes children(o,ix,iy,iz);
#endif
        {const double t=enter(tree[size_t(first)]);
            if(t<1e300){
                const double edge=std::min(far,from+40.);
                const int cell=cuts&&t<=edge?cuts->cell(o,d,from,edge):-1;
                if(cell<0)st[n++]=first;
                else{
                    if(edge<far)st[n++]=first;
                    for(int j=cuts->begin[cell];j<cuts->begin[cell+1];++j){
                        const int id=cuts->items[size_t(j)];
                        if(enter(cuts->leaf[size_t(id)])<=edge)st[n++]=~id;
                    }
                }
            }
        }
        while(n){
            const int id=st[--n];const auto& c=id<0?cuts->leaf[size_t(~id)]:tree[size_t(id)];
            if(c.b>=0){
#ifdef __AVX2__
                double ta,tb;children.enter(tree[size_t(c.a)],tree[size_t(c.b)],from,far,ta,tb);
#else
                const double ta=enter(tree[size_t(c.a)]),tb=enter(tree[size_t(c.b)]);
#endif
                if(ta<=tb){if(tb<1e300)st[n++]=c.b;if(ta<1e300)st[n++]=c.a;}else{if(ta<1e300)st[n++]=c.a;st[n++]=c.b;}continue;}      // the nearer box first
            for(int i=c.a;i<c.a-c.b;++i){
                const int k=items[i];
                if(k>=0){
                    const Solid& b=q.solid[k];
                    double t;P m;if(imageMeet<true>(b,o,d,from,far,t,m))return true;
                }else{
                    const Copy& e=q.copy[-1-k];
                    const bool unit=e.sx==1&&e.sy==1&&e.sz==1;
                    const auto into=[&](P x){
                        const P a{x.dot(e.u),x.dot(e.v),x.dot(e.w)};
                        return unit?a:P{a.x/e.sx,a.y/e.sy,a.z/e.sz};
                    };
                    if(occluded(e.part,into(o-e.at),into(d),from,far,cuts?cuts->start[size_t(i)]:0))return true;
                }
            }
        }
        return false;
    }
    // Most rays miss a part altogether: one look at the box round it, with room for the rounding of the boxes inside, before anything is made ready for eight.
    static bool beside(const Box3& b,P o,P d,double from,double far){
        const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};double a=from,z=far;
        const auto axis=[&](double lo,double hi,double at,double slope){const double room=3e-7*std::max(std::abs(lo),std::abs(hi)),x=(lo-room-at)*slope,y=(hi+room-at)*slope;a=std::max(a,std::min(x,y));z=std::min(z,std::max(x,y));};
        axis(b.lo.x,b.hi.x,o.x,inv(d.x));axis(b.lo.y,b.hi.y,o.y,inv(d.y));axis(b.lo.z,b.hi.z,o.z,inv(d.z));return a>z;
    }
    bool trace(int which,P o,P d,double from,Found& h,bool any=false,unsigned key=1,const Way* up=nullptr)const{
#ifdef __AVX2__
        if(which==compiled&&!up&&!h.hit&&!h.what&&from>=0&&h.t>from)return accelerate(which,o,d,from,h,any,key);
#endif
        return traceBase(which,o,d,from,h,any,key,up);
    }
    bool traceBase(int which,P o,P d,double from,Found& h,bool any=false,unsigned key=1,const Way* up=nullptr)const{
#ifdef __AVX2__
        if(const Part& w=part[size_t(which)];!w.wide.empty())return !beside(w.box,o,d,from,h.t)&&trace8(w,which,o,d,from,h,any,key,up);
#endif
        (void)up;
        const Part& q=part[which];if(q.node.empty()){if(q.gone){static bool said=false;if(!said){said=true;std::fprintf(stderr,"PERI_CIV_SLIM FAULT: a ray asks for emptied part %d\n",which);}}return false;}
        auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);bool found=false;struct Next{int i;double t;} st[64];int n=0;
        const auto enter=[&](const Part::Node& c){const double ax=(c.lo[0]-o.x)*ix,bx=(c.hi[0]-o.x)*ix,ay=(c.lo[1]-o.y)*iy,by=(c.hi[1]-o.y)*iy,az=(c.lo[2]-o.z)*iz,bz=(c.hi[2]-o.z)*iz;
            const double a=std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from}),b=std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),h.t});return a>b?1e300:a;};
        {const double t=enter(q.node[0]);if(t<1e300)st[n++]={0,t};}
        while(n){
            const Next s_=st[--n];if(s_.t>h.t)continue;const auto& c=q.node[size_t(s_.i)];
            if(c.b>=0){const double ta=enter(q.node[size_t(c.a)]),tb=enter(q.node[size_t(c.b)]);if(ta<=tb){if(tb<1e300)st[n++]={c.b,tb};if(ta<1e300)st[n++]={c.a,ta};}else{if(ta<1e300)st[n++]={c.a,ta};st[n++]={c.b,tb};}continue;}      // the nearer box first
            for(int i=c.a;i<c.a-c.b;++i){
                const int k=q.order[i];
                if(k>=0){double t;P m;const Solid& s=q.solid[k];if(meet(s,o,d,from,h.t,t,m)){h.t=t;h.n=m;h.mat=s.mat;h.house=0;h.size=std::max({s.h.x,s.h.y,s.h.z});h.key=s.mat==Sheet||s.mat==Ashlar||s.mat==Lime?key:key*31u+s.name;h.local=o+d*t;h.what=&s;h.ld=d;h.owner=key;h.crew=0;h.ln=m;h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};h.hit=found=true;if(any)return true;}}
                else{
                    const Copy& e=q.copy[-1-k];const P r=o-e.at;const double was=h.t;
                    if(trace(e.part,{r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz},{d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz},from,h,any,(key^e.seed)*2654435761u+e.name)&&h.t<=was){
                        for(P& a:h.ax)a=e.u*a.x+e.v*a.y+e.w*a.z;
                        h.n=(e.u*(h.n.x/e.sx)+e.v*(h.n.y/e.sy)+e.w*(h.n.z/e.sz)).unit();if(e.dress)h.mat=dressed(e.dress,h.mat);if(e.house)h.house=e.house;if(key!=1&&q.copy.size()<=128&&h.owner==(key^e.seed)*2654435761u+e.name)h.crew=key;found=true;if(any)return true;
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
#include "spatial.hpp"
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
