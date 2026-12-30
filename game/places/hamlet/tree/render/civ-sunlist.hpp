#pragma once
// Free share of a sun's disc at any point of the city, half shadow included. Same rays, same ray code and so the same answer as asking the whole tree, only sooner.
// (shadowkeep, ac1fd94e49f5e7997.)  Off unless PERI_CIV_SUNLIST=1. Used in civ-city.cpp at one place, discOf().
//   sunlist::Picture pic(forest,root,crowd,sun,radius,eye,pixel,reach);     once per picture or strip: cheap, builds nothing
//   float free=pic.free(k,point,rays);                                       any thread, any point, any order
// How: space is cut into tiles across the sun's direction, about WIDE pixels at the point's distance and DEEP times as long towards the sun. For a tile, a thread lists once which branches of the
// town's tree can reach it at all (the tile, widened by the sun's radius). A point then asks only the branches its own cone touches: none = lit; one solid body hides the whole cone = dark; else the usual rays.
// A list depends on its tile alone and only ever holds too much, never too little. So no pixel can depend on regions, order, threads or what was drawn before; lists are not shared, nobody waits.
// Halls carved into rock (civ-hollow.hpp) only ever add shadow, and only to rays that touch the box of one of them. So each hall is one more box in the lists; a ray whose cone touches any asks the rock once, as Place::trace does.
// Memory: at most BYTES per thread; when full, the thread starts over.
#include "steps.hpp"
#include "civ-form.hpp"
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <immintrin.h>
#include <memory>
namespace civcity {
namespace sunlist {
using civ::P;using civ::Solid;using civ::Copy;using civ::Part;using civ::Forest;
inline int asked_(const char* n,int usual){const char* p=std::getenv(n);return p?std::max(1,std::atoi(p)):usual;}
inline const int WIDE=asked_("PERI_CIV_SUNWIDE",16),DEEP=asked_("PERI_CIV_SUNDEEP",4);constexpr int MOST=1024,FRAMES=192;                 // branches and copies per tile; more: that tile asks the whole tree as before
constexpr size_t BYTES=size_t(4)<<20;
constexpr double FROM=1e-3;                                        // the start distance of every shadow ray in civ-city.cpp
struct Count {uint64_t asked=0,built=0,lit=0,darkTile=0,darkBody=0,rays=0,tests=0,whole=0,items=0,resets=0;};
// A length measured across or along the sun, as a function of a copy's own coordinates.
struct Line {double c;P k;double at(P q)const{return c+k.dot(q);}double span(P h)const{return std::abs(k.x)*h.x+std::abs(k.y)*h.y+std::abs(k.z)*h.z;}
    Line into(const Copy& e)const{return {at(e.at),{k.dot(e.u)*e.sx,k.dot(e.v)*e.sy,k.dot(e.w)*e.sz}};}};
struct Frame {const Copy* copy;int parent,part;};
struct Item {int frame,node;};                                     // frame -1: form number `node`; -2: hall number `node`
struct Tile {uint64_t key=0;uint32_t bounds=0,items=0,frames=0;uint16_t count=0,forms=0;uint8_t dark=0,whole=0;int16_t last=-1;const Solid* body=nullptr;int bodyFrame=0;};
struct Store {
    static constexpr int SLOTS=8192;                                // power of two; at most 3/4 used
    std::vector<Tile> tile;std::vector<float> bounds;std::vector<Item> item;std::vector<Frame> frame;int used=0;Count n;
    P eye,sun[2];const void* town=nullptr;std::shared_ptr<const void> crowd;double pixel=0,radius[2]{};
    // while a list is made
    std::vector<float> b[5];std::vector<Item> list;std::vector<Frame> frames;
    ~Store(){if(n.asked&&std::getenv("PERI_CIV_SUNSAY"))std::fprintf(stderr,"SUNSAY asked %llu built %llu lit %llu darkTile %llu darkBody %llu whole %llu rays %llu tests %llu items %llu resets %llu\n",(unsigned long long)n.asked,(unsigned long long)n.built,(unsigned long long)n.lit,(unsigned long long)n.darkTile,(unsigned long long)n.darkBody,(unsigned long long)n.whole,(unsigned long long)n.rays,(unsigned long long)n.tests,(unsigned long long)n.items,(unsigned long long)n.resets);}
    size_t bytes()const{return tile.capacity()*sizeof(Tile)+bounds.capacity()*4+item.capacity()*sizeof(Item)+frame.capacity()*sizeof(Frame);}
    void clear(){tile.assign(SLOTS,Tile());bounds.clear();item.clear();frame.clear();used=0;}
    Store(){tile.assign(SLOTS,Tile());const size_t left=BYTES-SLOTS*sizeof(Tile);bounds.reserve(left/2/4);item.reserve(left/4/sizeof(Item));frame.reserve(left/4/sizeof(Frame));}
    bool room(size_t f,size_t i,size_t g)const{return used<SLOTS*3/4&&bounds.size()+f<=bounds.capacity()&&item.size()+i<=item.capacity()&&frame.size()+g<=frame.capacity();}
};
inline Store& store(){static thread_local Store s;return s;}
template<class Crowd> class Picture {                               // Crowd: node {lo,hi,a,b}, all[] with form, at, into(), near(), as in civ-city.cpp
    struct Side {P d,u,w;double radius,reach;P fan[4][16];int fans[4];P rim[8];};
    const Forest& f;int root;std::shared_ptr<const Crowd> forms;P eye;double pixel,far;Side side[2];const Solid *boxes=nullptr,*boxesEnd=nullptr;      // boxes: closed blocks standing for houses (civ-closed.hpp)
    struct Hall {P m,ax[3],h;};std::vector<Hall> halls;std::function<bool(P,P)> rock;      // boxes of the halls in the town's axes; does rock stop this ray?
    // A block never counts for a point inside it: that point's house is asked as it really is.
    static bool within(const Solid& s,P p){const P e=p-s.c;return std::abs(e.dot(s.u))<s.h.x+.03&&std::abs(e.dot(s.v))<s.h.y+.03&&std::abs(e.dot(s.w))<s.h.z+.03;}
    static uint64_t mix(uint64_t h,int64_t v){h=(h^uint64_t(v))*0x9e3779b97f4a7c15ull;return h^h>>29;}
    // From one node of a part downwards, any hit. The same steps as Forest::trace.
    bool below(int part,int from_,P o,P d)const{
        const Part& q=f.part[size_t(part)];const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);int st[64],n=0;st[n++]=from_;
        while(n){
            const auto& c=q.node[size_t(st[--n])];const double ax=(c.lo[0]-o.x)*ix,bx=(c.hi[0]-o.x)*ix,ay=(c.lo[1]-o.y)*iy,by=(c.hi[1]-o.y)*iy,az=(c.lo[2]-o.z)*iz,bz=(c.hi[2]-o.z)*iz;
            if(std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),FROM})>std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far}))continue;
            if(c.b>=0){st[n++]=c.b;st[n++]=c.a;continue;}
            for(int i=c.a;i<c.a-c.b;++i){
                const int k=q.order[size_t(i)];
                if(k>=0){double t;P m;const Solid& s=q.solid[size_t(k)];if(boxes&&&s>=boxes&&&s<boxesEnd&&within(s,o))continue;if(civ::meet(s,o,d,FROM,far,t,m))return true;}
                else{const Copy& e=q.copy[size_t(-1-k)];const P r=o-e.at;civ::Found h;h.t=far;if(f.trace(e.part,{r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz},{d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz},FROM,h,true))return true;}
            }
        }
        return false;
    }
    static void step(const Copy& e,P& o,P& d){const P r=o-e.at;o={r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz};d={d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz};}
    static void down(const Frame* all,int i,P& o,P& d){if(all[i].copy){down(all,all[i].parent,o,d);step(*all[i].copy,o,d);}}
    // ---- making a tile's list
    struct Make {const Side& s;Store& m;double u0,w0,z0,size,deep,over;bool full=false;struct Body {double size;const Solid* what;int frame;} body[6];int bodies=0;};
    // Bounds of a box across the sun, relative to the tile's corner, if it can touch the tile.
    static bool touches(const Make& q,double U,double W,double Z,double eu,double ew,double ez,float out[5]){
        const double top=Z+ez-q.z0+.003;if(top<=0)return false;const double r=q.s.reach*top+.003,a=U-eu-q.u0,b=U+eu-q.u0,c=W-ew-q.w0,e=W+ew-q.w0;
        if(a-r>q.size||b+r<0||c-r>q.size||e+r<0)return false;out[0]=float(a-.003);out[1]=float(b+.003);out[2]=float(c-.003);out[3]=float(e+.003);out[4]=float(top);return true;
    }
    static void put(Make& q,const float v[5],Item i){if(q.m.list.size()>=size_t(MOST)){q.full=true;return;}for(int k=0;k<5;++k)q.m.b[k].push_back(v[k]);q.m.list.push_back(i);}
    void collect(Make& q,int frame,int node,const Line& U,const Line& W,const Line& Z)const{
        if(q.full)return;const int part=q.m.frames[size_t(frame)].part;const Part& p=f.part[size_t(part)];if(p.node.empty())return;const auto& c=p.node[size_t(node)];
        const P m{(double(c.lo[0])+c.hi[0])*.5,(double(c.lo[1])+c.hi[1])*.5,(double(c.lo[2])+c.hi[2])*.5},h{(double(c.hi[0])-c.lo[0])*.5,(double(c.hi[1])-c.lo[1])*.5,(double(c.hi[2])-c.lo[2])*.5};
        const double eu=U.span(h),ew=W.span(h);float v[5];if(!touches(q,U.at(m),W.at(m),Z.at(m),eu,ew,Z.span(h),v))return;
        const bool small=2*std::max(eu,ew)<q.size;                      // smaller than the tile: looking further into it would shorten nothing
        if(c.b>=0){if(small)put(q,v,{frame,node});else{collect(q,frame,c.a,U,W,Z);collect(q,frame,c.b,U,W,Z);}return;}
        if(c.b==-1&&p.order[size_t(c.a)]<0&&!small&&q.m.frames.size()<size_t(FRAMES)){
            const Copy& e=p.copy[size_t(-1-p.order[size_t(c.a)])];const int next=int(q.m.frames.size());q.m.frames.push_back({&e,frame,e.part});const size_t had=q.m.list.size();
            collect(q,next,0,U.into(e),W.into(e),Z.into(e));if(q.m.list.size()==had&&int(q.m.frames.size())==next+1)q.m.frames.pop_back();return;
        }
        if(!small)for(int i=c.a;i<c.a-c.b;++i)if(const int k=p.order[size_t(i)];k>=0){      // a body that may hide the whole tile
            const Solid& s=p.solid[size_t(k)];if(s.kind>civ::Loft)continue;const auto span=[&](const Line& l){return std::abs(l.k.dot(s.u))*s.h.x+std::abs(l.k.dot(s.v))*s.h.y+std::abs(l.k.dot(s.w))*s.h.z;};
            const double a=span(U),b=span(W);if(2*std::min(a,b)<q.size+2*q.over||Z.at(s.c)-span(Z)<q.z0+q.deep+.02)continue;
            int at=q.bodies<6?q.bodies++:5;if(at==5&&q.bodies==6&&q.body[5].what&&q.body[5].size>=std::min(a,b))continue;while(at>0&&q.body[at-1].size<std::min(a,b)){q.body[at]=q.body[at-1];--at;}q.body[at]={std::min(a,b),&s,frame};
        }
        put(q,v,{frame,node});
    }
    void crowd(Make& q,int node)const{
        const auto& c=forms->node[size_t(node)];const P m=(c.lo+c.hi)*.5,h=(c.hi-c.lo)*.5;const auto span=[&](P a){return std::abs(a.x)*h.x+std::abs(a.y)*h.y+std::abs(a.z)*h.z;};float v[5];
        if(!touches(q,m.dot(q.s.u),m.dot(q.s.w),m.dot(q.s.d),span(q.s.u),span(q.s.w),span(q.s.d),v))return;if(c.b>=0){crowd(q,c.a);crowd(q,c.b);return;}for(int i=c.a;i<c.a-c.b;++i)put(q,v,{-1,i});
    }
    // sunlist2: forms that are not in the crowd's tree (flying craft) stand behind `core` in its list
    template<class C> static auto coreOf(const C& c,int)->decltype(size_t(c.core)){return size_t(c.core);}
    template<class C> static size_t coreOf(const C& c,long){return c.all.size();}
    void allForms(Make& q)const{
        const size_t core=coreOf(*forms,0);if(core&&!forms->node.empty())crowd(q,0);
        for(size_t i=core;i<forms->all.size()&&!q.full;++i){
            const auto& e=forms->all[i];const P m=e.at+e.back((e.form->lo+e.form->hi)*.5),h=(e.form->hi-e.form->lo)*.5,x=e.back({1,0,0}),y=e.back({0,1,0}),z=e.back({0,0,1});
            const auto span=[&](P a){return std::abs(a.dot(x))*h.x+std::abs(a.dot(y))*h.y+std::abs(a.dot(z))*h.z;};float v[5];
            if(touches(q,m.dot(q.s.u),m.dot(q.s.w),m.dot(q.s.d),span(q.s.u),span(q.s.w),span(q.s.d),v))put(q,v,{-1,int(i)});}
    }
    // One convex body between the whole tile and the whole disc: for one direction the starts that hit it form a convex set, for one start the directions do. So four corners times eight directions prove all.
    // The corners are pushed out by what a ray can wander inside the tile's depth, the directions lie on an octagon round the disc.
    bool dark(const Make& q)const{
        for(int i=0;i<q.bodies;++i){
            bool all=true;for(int c=0;c<4&&all;++c){const P o=q.s.u*(c&1?q.u0+q.size+q.over:q.u0-q.over)+q.s.w*(c&2?q.w0+q.size+q.over:q.w0-q.over)+q.s.d*q.z0;
                for(int j=0;j<8&&all;++j){P a=o,b=q.s.rim[j];down(q.m.frames.data(),q.body[i].frame,a,b);double t;P n;all=civ::meet(*q.body[i].what,a,b,FROM,far*.99,t,n);}}
            if(all)return true;
        }
        return false;
    }
    Tile& tile(Store& m,int k,int l,int64_t a,int64_t b,int64_t c)const{
        const uint64_t key=mix(mix(mix(ownKey()?mix(0x243f6a8885a308d3ull,k*64+l+1+(int64_t(root)<<16)):uint64_t(k*64+l+1)+(uint64_t(root)<<16),a),b),c)|1;size_t at=key>>40&(Store::SLOTS-1);while(m.tile[at].key&&m.tile[at].key!=key)at=(at+1)&(Store::SLOTS-1);
        if(m.tile[at].key)return m.tile[at];
        ++m.n.built;const Side& s=side[k];const double size=std::ldexp(1.,l-16),deep=size*DEEP;Make q{s,m,double(a)*size,double(b)*size,double(c)*deep,size,deep,s.reach*deep+.003};
        for(auto& v:m.b)v.clear();m.list.clear();m.frames.clear();m.frames.push_back({nullptr,-1,root});collect(q,0,0,{0,s.u},{0,s.w},{0,s.d});
        for(size_t i=0;i<halls.size()&&!q.full;++i){const Hall& g=halls[i];const auto span=[&](P a){return std::abs(a.dot(g.ax[0]))*g.h.x+std::abs(a.dot(g.ax[1]))*g.h.y+std::abs(a.dot(g.ax[2]))*g.h.z;};float v[5];if(touches(q,g.m.dot(s.u),g.m.dot(s.w),g.m.dot(s.d),span(s.u),span(s.w),span(s.d),v))put(q,v,{-2,int(i)});}
        const size_t solid=m.list.size();if(!q.full&&!forms->empty())allForms(q);
        Tile t;t.key=key;const size_t n=m.list.size(),lanes=(n+7)/8*8;t.whole=q.full;if(!q.full)t.dark=dark(q);const bool keep=!t.whole&&!t.dark&&n;
        if(!m.room(keep?lanes*5:0,keep?n:0,keep?m.frames.size():0)){m.clear();++m.n.resets;at=key>>40&(Store::SLOTS-1);}
        if(keep){
            t.count=uint16_t(n);t.forms=uint16_t(n-solid);t.bounds=uint32_t(m.bounds.size());t.items=uint32_t(m.item.size());t.frames=uint32_t(m.frame.size());m.n.items+=n;
            for(int j=0;j<5;++j){m.bounds.insert(m.bounds.end(),m.b[j].begin(),m.b[j].end());m.bounds.insert(m.bounds.end(),lanes-n,j==4?-1.f:0.f);}
            m.item.insert(m.item.end(),m.list.begin(),m.list.end());m.frame.insert(m.frame.end(),m.frames.begin(),m.frames.end());
        }
        ++m.used;return m.tile[at]=t;
    }
    // Does this box hide the whole cone of a point? All directions of the cone at one and the same distance inside it, entered well after the start.
    // PERI_CIV_SUNCONE (usual 1): the bodies met by the cone from a point to the disc. None: lit. One box over all of it: dark. Few: the rays ask only them. Many: `over`, the rays go through the branches.
    struct Map {P o,a{1,0,0},b{0,1,0},c{0,0,1};double r=0;P turn(P d)const{return {a.dot(d),b.dot(d),c.dot(d)};}
        void into(const Copy& e){const P x=o-e.at,ka=a,kb=b,kc=c;const auto row=[&](P u,double k){return (ka*u.x+kb*u.y+kc*u.z)*(1/k);};o={x.dot(e.u)/e.sx,x.dot(e.v)/e.sy,x.dot(e.w)/e.sz};a=row(e.u,e.sx);b=row(e.v,e.sy);c=row(e.w,e.sz);r/=std::min({e.sx,e.sy,e.sz});}};
    static void chain(const Frame* all,int i,Map& m){if(all[i].copy){chain(all,all[i].parent,m);m.into(*all[i].copy);}}
    struct Cone {static constexpr int MOST=16,MAPS=8;const Solid* what[MOST];int from[MOST];Map map[MAPS];int n=0,maps=0;double high=0;bool dark=false,over=false;};
    // node, some: as in Item; long_: no point of this branch is farther than this from the start
    void cone(int part,int node,unsigned some,double long_,const Map& M,P sun,Cone& w)const{
        const Part& q=f.part[size_t(part)];if(q.node.empty())return;const P o=M.o,d=M.turn(sun);const double len=1.01/d.size();const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);int mine=-1;
        const auto meets=[&](P c,P h){const P e=c-o;const double wide=M.r*(e.size()+h.size())*len+1e-6;h=h+P{wide,wide,wide};      // a ray to the rim of the disc strays from the middle one by at most this, at the farthest point of the box
            const double x=e.x*ix,y=e.y*iy,z=e.z*iz,u=h.x*std::abs(ix),v=h.y*std::abs(iy),k=h.z*std::abs(iz),in=std::max({x-u,y-v,z-k,0.}),out=std::min({x+u,y+v,z+k,far});return in>out?-1.:out;};
        const auto leaf=[&](int a_,int end_){
            for(int i=a_;i<end_;++i){
                const int k=q.order[size_t(i)];if(k<0){const Copy& e=q.copy[size_t(-1-k)];Map to=M;to.into(e);cone(e.part,0,255,long_,to,sun,w);if(w.dark||w.over)return true;continue;}
                const Solid& s=q.solid[size_t(k)];const double out=meets(s.c,s.reach());if(out<0)continue;if(s.kind==civ::Box&&covers(s,o,d,M.r))return w.dark=true;
                if(w.n==Cone::MOST||(mine<0&&w.maps==Cone::MAPS))return w.over=true;if(mine<0){mine=w.maps++;w.map[mine]=M;}w.what[w.n]=&s;w.from[w.n++]=mine;w.high=std::max(w.high,out);
            }
            return false;};
        int st[64],n=0;st[n++]=node;
        while(n){
            const auto& c=q.node[size_t(st[--n])];if(meets({(double(c.lo[0])+c.hi[0])*.5,(double(c.lo[1])+c.hi[1])*.5,(double(c.lo[2])+c.hi[2])*.5},{(double(c.hi[0])-c.lo[0])*.5,(double(c.hi[1])-c.lo[1])*.5,(double(c.hi[2])-c.lo[2])*.5})<0)continue;
            if(c.b>=0){st[n++]=c.b;st[n++]=c.a;continue;}
            if(leaf(c.a,c.a-c.b))return;
        }
    }
    bool hides(const Solid& s,const Frame* all,int frame,P p,const Side& q)const{
        P o=p,d=q.d;down(all,frame,o,d);
        // the disc's radius in the body's own frame: the copies turn and scale, so the largest stretch counts
        double grow=1;for(int i=frame;all[i].copy;i=all[i].parent)grow/=std::min({all[i].copy->sx,all[i].copy->sy,all[i].copy->sz});const double r=q.reach*grow;return covers(s,o,d,r);
    }
    bool covers(const Solid& s,P o,P d,double r)const{
        const P e=o-s.c;const P axis[3]={s.u,s.v,s.w};const double h[3]={s.h.x,s.h.y,s.h.z};double in=-1e30,out=1e30,soon=-1e30;
        for(int i=0;i<3;++i){const double x=e.dot(axis[i]),v=d.dot(axis[i]),lo=v-r,hi=v+r;
            if(lo>0){in=std::max(in,(-h[i]-x)/(x<-h[i]?lo:hi));soon=std::max(soon,(-h[i]-x)/(x<-h[i]?hi:lo));out=std::min(out,(h[i]-x)/(x<h[i]?hi:lo));}
            else if(hi<0){in=std::max(in,(h[i]-x)/(x>h[i]?hi:lo));soon=std::max(soon,(h[i]-x)/(x>h[i]?lo:hi));out=std::min(out,(-h[i]-x)/(x>-h[i]?lo:hi));}
            else{if(!(std::abs(x)<h[i]))return false;out=std::min(out,std::min((h[i]-x)/std::max(1e-12,hi),(h[i]+x)/std::max(1e-12,-lo)));}}
        return soon>2*FROM&&in+1e-5<out&&out>4*FROM&&in<far*.99;
    }
public:
    Picture(const Forest& f_,int root_,std::shared_ptr<const Crowd> crowd_,const P sun[2],const double radius[2],P eye_,double pixel_,double far_,const Solid* boxes_=nullptr,const Solid* boxesEnd_=nullptr):f(f_),root(root_),forms(std::move(crowd_)),eye(eye_),pixel(pixel_),far(far_),boxes(boxes_),boxesEnd(boxesEnd_){
        for(int k=0;k<2;++k){
            Side& q=side[k];q.d=sun[k];q.radius=radius[k];q.reach=radius[k]*1.0005+1e-7;const P s=sun[k],a=(std::abs(s.y)<.9?P{0,1,0}:P{1,0,0}).cross(s).unit(),b=s.cross(a);q.u=a;q.w=b;
            const int set[4]={16,8,4,2};for(int g=0;g<4;++g){q.fans[g]=set[g];for(int i=0;i<set[g];++i){const double r=radius[k]*std::sqrt((i+.5)/set[g]),e=2.399963*i;q.fan[g][i]=(s+a*(r*std::cos(e))+b*(r*std::sin(e))).unit();}}      // the very same directions as discOf()
            for(int i=0;i<8;++i){const double e=.78539816339744831*i,r=radius[k]*1.09;q.rim[i]=(s+a*(r*std::cos(e))+b*(r*std::sin(e))).unit();}
        }
    }
    // The town's halls. They must stay as they are while this picture is drawn.
    template<class H> void carve(const H& all){
        if(all.empty())return;for(const auto& q:all.all){P lo,hi;q.box(lo,hi);const P m=(lo+hi)*.5,h=(hi-lo)*.5;halls.push_back({q.at+q.back(m),{q.ax[0],q.ax[1],q.ax[2]},h});}
        rock=[&all,far_=far](P o,P d){civ::Found g;g.t=far_;return all.rock(o,d,FROM,g);};
    }
    const P* ways(int k,int rays)const{return rays<2?&side[k].d:fan(k,rays);}
    // One ray through everything, for a tile whose list is full.
    bool slow(P p,P d)const{if(below(root,0,p,d)||(rock&&rock(p,d)))return true;for(const auto& e:forms->all){const P x=e.into(p-e.at),y=e.into(d);if(e.near(x,y,FROM,far)&&e.form->blocks(x,y,FROM,far,0))return true;}return false;}
    const P* fan(int k,int rays)const{for(int g=0;g<4;++g)if(side[k].fans[g]==rays)return side[k].fan[g];return nullptr;}
    static bool wanted(){static const bool on=[]{const char* p=std::getenv("PERI_CIV_SUNLIST");return p&&*p=='1';}();return on;}
    static bool ownKey(){static const bool on=[]{const char* p=std::getenv("PERI_CIV_SUNKEY");const char* e=std::getenv("PERI_CIV_SUNEDGE");return p?*p=='1':wanted()||(e&&std::atoi(e)>0);}();return on;}
    // PERI_CIV_SUNEDGE=n: at most n rays, as many as the half shadow is wide in pixels
    static int edges(){static const int n=[]{const char* p=std::getenv("PERI_CIV_SUNEDGE");const int k=p?std::atoi(p):0;return k>=16?16:k>=8?8:k>=4?4:k>=2?2:0;}();return n;}
    static bool can(int rays){return rays<=2||rays==4||rays==8||rays==16;}
    // Whole(ray direction): the old way, one ray through everything. veiled: set if a form may stand in the light, so that its thin layers have to be asked.
    // mask: which of the rays got through, bit i for direction i of fan(k,rays).
    template<class Whole> float free(int k,P p,int rays,bool& veiled,Whole whole,unsigned* mask=nullptr)const{
        Store& m=store();const Side& s=side[k];
        if(m.town!=&f||m.crowd.get()!=forms.get()||std::memcmp(&m.sun[0],&side[0].d,sizeof(P))||std::memcmp(&m.sun[1],&side[1].d,sizeof(P))||m.radius[0]!=side[0].radius||m.radius[1]!=side[1].radius){
            m.clear();m.town=&f;m.crowd=forms;for(int i=0;i<2;++i)m.sun[i]=side[i].d,m.radius[i]=side[i].radius;}
        ++m.n.asked;const double U=p.dot(s.u),W=p.dot(s.w),Z=p.dot(s.d);int l;std::frexp(std::max((p-eye).size()*pixel*WIDE,.03),&l);l=std::min(l+16,60);const double size=std::ldexp(1.,l-16);
        const double a=std::floor(U/size),b=std::floor(W/size),c=std::floor(Z/(size*DEEP));Tile& t=tile(m,k,l,int64_t(a),int64_t(b),int64_t(c));
        const int edge=rays<0?-rays:0;const P* way=edge?fan(k,edge):rays<2?&s.d:fan(k,rays);int n=edge?edge:rays<2?1:rays;      // rays<0: as many as the edge needs, at most -rays
        veiled=true;unsigned none_,&got=mask?*mask:none_;got=0;
        if(t.whole&&edge>2){int few=0;const int half=edge/2;for(int i=half;i<edge;++i)few+=!whole(way[i]);++m.n.whole;if(few==0||few==half)return few?1.f:0.f;for(int i=0;i<half;++i)few+=!whole(way[i]);return float(few)/edge;}
        if(t.whole){++m.n.whole;int open=0;for(int i=0;i<n;++i)if(!whole(way[i]))++open,got|=1u<<i;return float(open)/n;}
        if(t.dark){++m.n.darkTile;return 0;}
        // which branches does this point's own cone touch?
        int near_[MOST],count=0;veiled=false;const int solid=t.count-t.forms;
        if(t.count){
            const float* v=m.bounds.data()+t.bounds;const size_t lanes=(size_t(t.count)+7)/8*8;const __m256 x=_mm256_set1_ps(float(U-a*size)),y=_mm256_set1_ps(float(W-b*size)),z=_mm256_set1_ps(float(Z-c*size*DEEP)),r=_mm256_set1_ps(float(s.reach)),none=_mm256_setzero_ps();
            for(size_t i=0;i<lanes;i+=8){
                const __m256 up=_mm256_sub_ps(_mm256_loadu_ps(v+4*lanes+i),z),w=_mm256_mul_ps(r,_mm256_max_ps(up,none));
                __m256 in=_mm256_cmp_ps(up,none,_CMP_GT_OQ);in=_mm256_and_ps(in,_mm256_cmp_ps(_mm256_sub_ps(_mm256_loadu_ps(v+i),w),x,_CMP_LE_OQ));in=_mm256_and_ps(in,_mm256_cmp_ps(_mm256_add_ps(_mm256_loadu_ps(v+lanes+i),w),x,_CMP_GE_OQ));
                in=_mm256_and_ps(in,_mm256_cmp_ps(_mm256_sub_ps(_mm256_loadu_ps(v+2*lanes+i),w),y,_CMP_LE_OQ));in=_mm256_and_ps(in,_mm256_cmp_ps(_mm256_add_ps(_mm256_loadu_ps(v+3*lanes+i),w),y,_CMP_GE_OQ));
                for(int g=_mm256_movemask_ps(in);g;g&=g-1){const int j=int(i)+__builtin_ctz(unsigned(g));if(j<t.count){near_[count++]=j;veiled|=j>=solid;}}
            }
        }
        if(!count){++m.n.lit;got=(1u<<n)-1;return 1;}
        const Item* item=m.item.data()+t.items;const Frame* frame=m.frame.data()+t.frames;
        static const bool cones=[]{const char* p=std::getenv("PERI_CIV_SUNCONE");return !p||*p!='0';}();
        if(edge&&cones){
            Cone w;int people=0;bool halls_=false;double high=0;const size_t lanes=(size_t(t.count)+7)/8*8;const float* top=m.bounds.data()+t.bounds+4*lanes;
            for(int i=0;i<count&&!w.over;++i){if(near_[i]>=solid){++people;high=std::max(high,double(top[near_[i]])-(Z-c*size*DEEP));continue;}
                if(item[near_[i]].frame==-2){halls_=true;high=std::max(high,double(top[near_[i]])-(Z-c*size*DEEP));continue;}const Item& q=item[near_[i]];const int in=q.frame&0xffff,some=q.frame>>16;Map M;M.o=p;M.r=s.reach;chain(frame,in,M);cone(frame[in].part,q.node,some?unsigned(some):255u,double(top[near_[i]])-(Z-c*size*DEEP)+.01,M,s.d,w);if(w.dark){++m.n.darkBody;t.last=int16_t(near_[i]);return 0;}}
            if(w.over)++m.n.whole;
            if(!w.over){
                if(!w.n&&!people&&!halls_){++m.n.lit;got=(1u<<n)-1;return 1;}
                const double wide=2*s.radius*std::max(high,w.high)/std::max(1e-9,(p-eye).size()*pixel);int need=1;if(wide>1)while(need<edge&&need<4*wide)need*=2;n=need;way=n<2?&s.d:fan(k,n);int first=0;
                const auto shut=[&](P d){++m.n.rays;P to[Cone::MAPS];for(int i=0;i<w.maps;++i)to[i]=w.map[i].turn(d);
                    for(int i=0;i<w.n;++i){const int j=i?i==first?0:i:first;double at;P no;++m.n.tests;if(civ::meet(*w.what[j],w.map[w.from[j]].o,to[w.from[j]],FROM,far,at,no)){first=j;return true;}}
                    if(halls_&&rock(p,d))return true;if(people)for(int i=0;i<count;++i)if(near_[i]>=solid){const auto& e=forms->all[size_t(item[near_[i]].node)];const P x=e.into(p-e.at),y=e.into(d);if(e.near(x,y,FROM,far)&&e.form->blocks(x,y,FROM,far,0))return true;}
                    return false;};
                int open=0,by=-2;const int ask=n>4?4:n;for(int i=n-ask;i<n;++i)if(!shut(way[i])){++open,got|=1u<<i;}else by=by==-2||by==first?first:-1;
                if(ask<n){if(open==0&&((by>=0&&w.what[by]->kind<=civ::Loft)||people||halls_))return 0;if(open==ask&&(people||halls_))return 1;      // one convex body before the four outer directions stands before all between them
                    for(int i=0;i<n-ask;++i)if(!shut(way[i]))++open,got|=1u<<i;}      // people and craft are dear to ask: four outer rays first
                return float(open)/n;
            }
        }
        if(edge){                                                           // the half shadow's width in pixels at this point
            const size_t lanes=(size_t(t.count)+7)/8*8;const float* top=m.bounds.data()+t.bounds+4*lanes;double high=0;for(int i=0;i<count;++i)high=std::max(high,double(top[near_[i]])-(Z-c*size*DEEP));
            const double wide=2*s.radius*high/std::max(1e-9,(p-eye).size()*pixel);int need=1;if(wide>1)while(need<edge&&need<4*wide)need*=2;n=need;way=n<2?&s.d:fan(k,n);
        }
        int had=-2;const auto run=[&](const P* way,int from_,int n){int open=0;for(int i=from_;i<n;++i){
            ++m.n.rays;bool shut=false;int at=-2,stone=-1;P o,d;
            for(int j=0;j<count;++j){
                const Item& q=item[near_[j]];++m.n.tests;
                if(q.frame==-2){if(stone<0)stone=rock(p,way[i]);shut=stone;}      // all halls at once, once per ray
                else if(q.frame<0){const auto& e=forms->all[size_t(q.node)];const P x=e.into(p-e.at),y=e.into(way[i]);shut=e.near(x,y,FROM,far)&&e.form->blocks(x,y,FROM,far,0);}
                else{if(at!=q.frame){o=p;d=way[i];down(frame,q.frame,o,d);at=q.frame;}shut=below(frame[q.frame].part,q.node,o,d);}
                if(shut){had=had==-2||had==near_[j]?near_[j]:-1;if(j){std::swap(near_[0],near_[j]);}break;}
            }
            open+=!shut;if(!shut)got|=1u<<i;
        }return open;};
        int open=0;if(edge&&n>2){static const int least=asked_("PERI_CIV_SUNPROBE",4);const int ask=std::min(n/2,least),few=run(way,n-ask,n);open=few==0&&(had>=0||(cones&&!run(&s.d,0,1)))?0:few==ask?n:few+run(way,0,n-ask);}else open=run(way,0,n);      // the outer half first: if all get through, or the same part of the town stops them all, so it is for the inner ones
        if(!open&&had>=0&&item[had].frame>=0){                              // every ray stopped by the same branch: remember its box, if it is one, for the next point
            const Item& q=item[had];const Part& e=f.part[size_t(frame[q.frame].part)];const auto& c_=e.node[size_t(q.node)];
            if(c_.b<0)for(int i=c_.a;i<c_.a-c_.b;++i)if(const int j=e.order[size_t(i)];j>=0&&e.solid[size_t(j)].kind==civ::Box){t.body=&e.solid[size_t(j)];t.bodyFrame=q.frame;if(hides(*t.body,frame,q.frame,p,s))break;}
        }
        t.last=int16_t(near_[0]);return float(open)/n;
    }
};
template<class C,class H> std::shared_ptr<Picture<C>> carved(std::shared_ptr<Picture<C>> q,const H& halls){q->carve(halls);return q;}
}
}
