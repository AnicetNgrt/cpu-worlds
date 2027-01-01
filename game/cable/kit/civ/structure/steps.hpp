#pragma once
// Scale in steps. Sizes tied to people are fixed in metres and only their number grows with a body:
//   railing, step, door 1 m / storey, window, car 4 m / hall, tree, shuttle 20 m / district 100 m / gate 200 m and up.
// Each step stands visibly inside the next. Repeated things are parts, placed as copies, up to five levels deep.
#include "bodies.hpp"
#include "skin.hpp"
#include <immintrin.h>
namespace civ {
struct Copy {int part=0;P at,u,v,w;double sx=1,sy=1,sz=1;unsigned seed=0;int dress=0;unsigned house=0;};       // dress: set of materials, civ.hpp Copy::variant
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
    if(k>=50&&k<58){static const int set[8][5]={{White,Pale,Rust,Plate,Timber},{Ochre,White,Brick,Rust,Timber},{Rose,Rose,SheetSlate,SheetSlate,Dark},{Bone,Tuff,Brick,Copper,Timber},{Sage,Lime,SheetOchre,Copper,Timber},{Clay,Bone,Dark,Bronze,Dark},{Granite,Ashlar,Copper,Copper,Dark},{Earth,Bone,SheetRed,SheetRed,Timber}};const int* q=set[k-50];return m==White||m==Lime?q[0]:m==Pale||m==Concrete||m==Ashlar?q[1]:m==Rust||m==Copper?q[2]:m==Plate?q[3]:m==Timber?q[4]:m;}      // the ring's villages: light walls, second walls, roofs and fittings, plates, wood
    if(k>=20){static const int body[5]={Tuff,Concrete,White,Brick,Granite};return m==Sheet?Sheet+(k-20)%5:m==Ashlar||m==Lime?body[std::min((k-20)/5,4)]:m;}      // 20..44: five families of sheets on five kinds of wall      // clad houses: a cast body, sheets of one family on it
    if(k>=10){static const int wall[7]={Earth,Clay,Bone,Plate,Tuff,Cast,Sinter};return m==Ashlar||m==Lime||(k>14&&m==Sand)?wall[std::min(k,16)-10]:m;}      // kit 2: only the wall changes, never pipes or roofs
    if(k<7){static const int wall[7]={Ashlar,Granite,Ochre,Rose,Pale,Sage,Brick};if(m==Ashlar||m==Plaster)return wall[k];if(m==Copper&&(k==2||k==3||k==4))return Brick;if(m==Ceramic&&k!=5)return Brick;return m;}
    if(m==Lime)return k==7?Brick:k==8?Concrete:Ceramic;if(k==8&&m==Bronze)return Dark;return m;
}
// The ring's villages (dress 50-57): surfaces that look up wear the village's roof.
inline int roofed(int k,int m,double up){static const int roof[8]={Clay,SheetSlate,Copper,SheetOchre,Brick,Timber,Sage,SheetRed};return k>=50&&k<58&&up>.6&&(m==White||m==Lime||m==Pale||m==Concrete||m==Ashlar||m==Plate||m==Dark||m==Rust||m==Granite||m==Timber||m==Brick||m==Earth)?roof[k-50]:dressed(k,m);}
struct Found {double t=1e30;P n;int mat=0;double size=1;unsigned key=0;P local,ln,ax[3];bool hit=false;int id=0;const Solid* what=nullptr;P ld;unsigned owner=0,house=0;};      // house: same number for everything that belongs to one lot, 0 if none
//   // local, ln: point and normal in the hit part's own frame; ax: that frame's axes outside; what: the solid, ld: the ray in its frame, owner: the copy it belongs to (one flat's windows share it)
struct Box3 {P lo{1e30,1e30,1e30},hi{-1e30,-1e30,-1e30};void add(P a,P b){lo={std::min(lo.x,a.x),std::min(lo.y,a.y),std::min(lo.z,a.z)};hi={std::max(hi.x,b.x),std::max(hi.y,b.y),std::max(hi.z,b.z)};}};
struct Part {
    std::vector<Solid> solid;std::vector<Copy> copy;std::vector<Bed> bed;Box3 box;                      // beds: stored once per part
    struct Node {float lo[3],hi[3];int a,b;};std::vector<Node> node;std::vector<int> order;       // order: solid i, or copy as -1-i
};
struct Forest {
    // Light twins: part i is drawn as light[i] once a pixel is wider than about a metre there. foot: width of a pixel at the place that is being lit; -1: a ray of the eye, its own distance times unit; 0: always the full part.
    std::vector<int> light;static double& foot(){static thread_local double q=0;return q;}static double& unit(){static thread_local double q=0;return q;}
    // A spray of leaves is a flat oval. Near by it is cut into its single leaves, 13 cm long, with gaps between them; from 4 to 17 cm a pixel the gaps close.
    int leaf=-1;
    static bool leafy(const Solid& s,P o,P d,double from,double far,double& t,P& m){
        for(int go=0;go<4;++go){const double px=foot()>0?foot():foot()<0?t*unit():.004,g=std::clamp((.17-px)/.13,0.,1.);if(g<=0)return true;
            const double H[3]={s.h.x,s.h.y,s.h.z};const P ax[3]={s.u,s.v,s.w};const int thin=H[0]<H[1]?(H[0]<H[2]?0:2):(H[1]<H[2]?1:2);const P U=ax[(thin+1)%3],V=ax[(thin+2)%3],p=o+d*t-s.c;const double a=p.dot(U),b=p.dot(V),L=.21;const unsigned id=unsigned(int64_t(std::floor(s.c.x*64))*73856093LL^int64_t(std::floor(s.c.y*64))*19349663LL^int64_t(std::floor(s.c.z*64))*83492791LL);
            for(int e=0;e<2;++e){const double x=a/L+e*.5,y=b/L+e*.5;const int i0=int(std::floor(x)),j0=int(std::floor(y));
                for(int i=i0-1;i<=i0+1;++i)for(int j=j0-1;j<=j0+1;++j){unsigned q=(id^unsigned(i*7919+j*104729+e*15485863))*2654435761u;q^=q>>15;q*=0x85ebca6bu;q^=q>>13;const double r1=(q&255)/255.,r2=((q>>8)&255)/255.,r3=((q>>16)&255)/255.,cx=(i+.5+.5*(r1-.5)-e*.5)*L,cy=(j+.5+.5*(r2-.5)-e*.5)*L;
                    double ux=cx,uy=cy;const double l=std::sqrt(ux*ux+uy*uy)+1e-6;ux/=l;uy/=l;const double k=(r3-.5)*2.2,c=1/std::sqrt(1+k*k),wx=(ux-uy*k)*c,wy=(uy+ux*k)*c,dx=a-cx,dy=b-cy,f=(dx*wx+dy*wy),n=(-dx*wy+dy*wx),grow=1+3*(1-g),u=f/(.105*grow),v=n/(.052*grow*(1-.35*std::clamp(u,-1.,1.)));
                    if(u*u+v*v<1){m=(m+(U*(r1-.5)+V*(r2-.5))*(.9*g)+(U*-wy+V*wx)*(.35*g*std::clamp(v,-1.,1.))).unit();return true;}}}
            double t2;P m2;if(!meet(s,o,d,t+1e-4,far,t2,m2))return false;t=t2;m=m2;}
        return false;}
    int twin(int p)const{return size_t(p)<light.size()?light[size_t(p)]:-1;}
    int shown_(const Copy& e,double away)const{const int k=twin(e.part);if(k<0||foot()==0)return e.part;const double m=foot()>0?foot():away*unit();return m>(.9+.7*double((e.seed*2654435761u)>>24)/255.)*std::min(1.,e.sy)?k:e.part;}
    std::vector<Part> part;static inline bool bare=false;               // bare: leave out the stand-in leaves; the beds stay for real plants
    int add(Part p){if(bare)p.solid.erase(std::remove_if(p.solid.begin(),p.solid.end(),[](const Solid& s){return s.mat==Leaf;}),p.solid.end());finish(p);part.push_back(std::move(p));return int(part.size())-1;}
    Box3 bounds(const Copy& c)const{
        const Box3& b=part[c.part].box;Box3 r;for(int i=0;i<8;++i){const P q=c.at+c.u*((i&1?b.hi.x:b.lo.x)*c.sx)+c.v*((i&2?b.hi.y:b.lo.y)*c.sy)+c.w*((i&4?b.hi.z:b.lo.z)*c.sz);r.add(q,q);}return r;
    }
    void finish(Part& p)const{
        std::vector<Box3> b;p.order.clear();p.node.clear();p.box={};
        for(size_t i=0;i<p.solid.size();++i){const P e=p.solid[i].reach();Box3 q;q.add(p.solid[i].c-e,p.solid[i].c+e);b.push_back(q);p.order.push_back(int(i));}
        for(size_t i=0;i<p.copy.size();++i){b.push_back(bounds(p.copy[i]));p.order.push_back(int(p.solid.size()+i));}
        for(const auto& q:b)p.box.add(q.lo,q.hi);if(b.empty())p.box={{0,0,0},{0,0,0}};
        if(!b.empty())split(p,b,0,int(b.size()));
        for(int& i:p.order)if(i>=int(p.solid.size()))i=-1-(i-int(p.solid.size()));
    }
    static int split(Part& p,const std::vector<Box3>& b,int a,int e,int depth=0){
        const int me=int(p.node.size()),solids=int(p.solid.size());p.node.push_back({});Box3 all;for(int i=a;i<e;++i){const auto& q=b[size_t(p.order[size_t(i)])];all.add(q.lo,q.hi);}
        Part::Node n{{float(all.lo.x-.005),float(all.lo.y-.005),float(all.lo.z-.005)},{float(all.hi.x+.005),float(all.hi.y+.005),float(all.hi.z+.005)},a,a-e};
        if(e-a>2||(e-a==2&&std::max(p.order[size_t(a)],p.order[size_t(a+1)])>=solids)){      // a copy stands alone in its leaf: looking into it costs far more than one more box
            const auto sorted=[&](int k){std::sort(p.order.begin()+a,p.order.begin()+e,[&](int x,int y){const P u=b[size_t(x)].lo+b[size_t(x)].hi,v=b[size_t(y)].lo+b[size_t(y)].hi;const double f=k==0?u.x:k==1?u.y:u.z,g=k==0?v.x:k==1?v.y:v.z;return f<g||(f==g&&x<y);});};
            const auto area=[](const Box3& q){const P h=q.hi-q.lo;return h.x*h.y+h.y*h.z+h.z*h.x;};const auto weight=[&](int i){return p.order[size_t(i)]<solids?1.:6.;};
            int m=(a+e)/2,axis=0;double best=1e300;std::vector<double> right(size_t(e-a));
            for(int k=0;k<3;++k){sorted(k);Box3 r;double w=0;for(int i=e-1;i>a;--i){const auto& q=b[size_t(p.order[size_t(i)])];r.add(q.lo,q.hi);w+=weight(i);right[size_t(i-a)]=area(r)*w;}Box3 l;w=0;for(int i=a;i+1<e;++i){const auto& q=b[size_t(p.order[size_t(i)])];l.add(q.lo,q.hi);w+=weight(i);const double c=area(l)*w+right[size_t(i+1-a)];if(c<best)best=c,m=i+1,axis=k;}}
            if(depth>40)m=(a+e)/2;if(axis!=2)sorted(axis);n.a=split(p,b,a,m,depth+1);n.b=split(p,b,m,e,depth+1);      // depth: the way down must fit into trace()
        }
        p.node[size_t(me)]=n;return me;
    }
    // The body that stopped the last shadow ray, with the copies it stands in, innermost first.
    struct Blocker {const Copy* way[8];const Part::Node* box[9];int deep=-1;const Solid* s=nullptr;bool plant=false;};static Blocker& stopped(){static thread_local Blocker l;return l;}
    // The same side tests as in trace(), one after the other.
    static bool passes(const Part::Node& b,P o,P d,double from,double far){
        const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double O[3]={o.x,o.y,o.z},I[3]={inv(d.x),inv(d.y),inv(d.z)};double a=from,e=far;
        for(int k=0;k<3;++k){const double u=(double(b.lo[k])-O[k])*I[k],v=(double(b.hi[k])-O[k])*I[k];a=std::max(a,std::min(u,v));e=std::min(e,std::max(u,v));}return a<=e;}
    // The remembered body counts only if the ray also goes through its box and through that of every copy around it, as the tree demands: else a body that sticks out of its box would make the answer depend on what this thread drew before.
    // Is anything in the way? The body that stopped this thread's ray before is asked first: neighbours mostly lie in the same shadow. Yes and no stay the same, only sooner.
    bool blocked(Blocker& c,int which,P o,P d,double from,double far)const{
        if(c.deep>=0&&c.deep<=8&&!c.plant){P a=o,b=d;bool in=passes(*c.box[c.deep],a,b,from,far);for(int k=c.deep-1;in&&k>=0;--k){const Copy& e=*c.way[k];const P r=a-e.at;a={r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz};b={b.dot(e.u)/e.sx,b.dot(e.v)/e.sy,b.dot(e.w)/e.sz};in=passes(*c.box[k],a,b,from,far);}double t;P m;if(in&&meet(*c.s,a,b,from,far,t,m))return true;}
        Found h;h.t=far;if(!trace(which,o,d,from,h,true))return false;c=stopped();return true;
    }
    // t stays the same number at every level, because the direction is scaled along with the ray.
    bool trace(int which,P o,P d,double from,Found& h,bool any=false,unsigned key=1,int first=0)const{
        const Part& q=part[which];if(q.node.empty())return false;
        auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);bool found=false;struct Next{int i;double t;} st[64];int n=0;
        // The same differences, products and comparisons as one box side after the other, three at a time; the fourth place carries the ray's own ends.
        const __m256d O=_mm256_set_pd(0,o.z,o.y,o.x),I=_mm256_set_pd(0,iz,iy,ix),F=_mm256_set1_pd(from);
        const auto enter=[&](const Part::Node& c){
            const __m128 l=_mm_loadu_ps(c.lo),u=_mm_castsi128_ps(_mm_and_si128(_mm_loadu_si128(reinterpret_cast<const __m128i*>(c.hi)),_mm_set_epi32(0,-1,-1,-1)));
            const __m256d A=_mm256_mul_pd(_mm256_sub_pd(_mm256_cvtps_pd(l),O),I),B=_mm256_mul_pd(_mm256_sub_pd(_mm256_cvtps_pd(u),O),I);
            const __m256d x=_mm256_blend_pd(_mm256_min_pd(A,B),F,8),y=_mm256_blend_pd(_mm256_max_pd(A,B),_mm256_set1_pd(h.t),8);
            const __m128d x2=_mm_max_pd(_mm256_castpd256_pd128(x),_mm256_extractf128_pd(x,1)),y2=_mm_min_pd(_mm256_castpd256_pd128(y),_mm256_extractf128_pd(y,1));
            const double a=_mm_cvtsd_f64(_mm_max_sd(x2,_mm_unpackhi_pd(x2,x2))),b=_mm_cvtsd_f64(_mm_min_sd(y2,_mm_unpackhi_pd(y2,y2)));return a>b?1e300:a;};
        {const double t=enter(q.node[size_t(first)]);if(t<1e300)st[n++]={first,t};}
        while(n){
            const Next s_=st[--n];if(s_.t>h.t)continue;const auto& c=q.node[size_t(s_.i)];
            if(c.b>=0){const double ta=enter(q.node[size_t(c.a)]),tb=enter(q.node[size_t(c.b)]);if(ta<=tb){if(tb<1e300)st[n++]={c.b,tb};if(ta<1e300)st[n++]={c.a,ta};}else{if(ta<1e300)st[n++]={c.a,ta};st[n++]={c.b,tb};}continue;}      // the nearer box first
            for(int i=c.a;i<c.a-c.b;++i){
                const int k=q.order[i];
                if(k>=0){double t;P m;const Solid& s=q.solid[k];if(meet(s,o,d,from,h.t,t,m)&&(s.mat!=leaf||leafy(s,o,d,from,h.t,t,m))){h.t=t;h.n=m;h.mat=s.mat;h.size=std::max({s.h.x,s.h.y,s.h.z});h.key=s.mat==Sheet||s.mat==Ashlar||s.mat==Lime?key:key*31u+unsigned(k);h.local=o+d*t;h.what=&s;h.ld=d;h.owner=key;h.house=0;h.ln=m;h.ax[0]={1,0,0};h.ax[1]={0,1,0};h.ax[2]={0,0,1};h.hit=found=true;if(any){Blocker& l=stopped();l.deep=0;l.plant=false;l.s=&s;l.box[0]=&c;return true;}}}
                else{
                    const Copy& e=q.copy[-1-k];const P r=o-e.at;const double was=h.t;
                    if(trace(light.empty()?e.part:shown_(e,r.size()),{r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz},{d.dot(e.u)/e.sx,d.dot(e.v)/e.sy,d.dot(e.w)/e.sz},from,h,any,(key^e.seed)*2654435761u+unsigned(-k))&&h.t<=was){
                        for(P& a:h.ax)a=e.u*a.x+e.v*a.y+e.w*a.z;
                        h.n=(e.u*(h.n.x/e.sx)+e.v*(h.n.y/e.sy)+e.w*(h.n.z/e.sz)).unit();if(e.dress)h.mat=roofed(e.dress,h.mat,h.n.y);if(e.house)h.house=e.house;found=true;if(any){Blocker& l=stopped();if(l.deep<8){l.way[l.deep]=&e;l.box[l.deep+1]=&c;}++l.deep;if(!light.empty()&&twin(e.part)>=0)l.plant=true;return true;}
                    }
                }
            }
        }
        return found;
    }
    // The few branches within r metres of a point, on the side its normal looks to: found once, then searched by many short rays from there. Only the distance is asked for, so the order does not matter.
    struct Nearby {struct Frame {const Copy* c;int up,part;P o,n;double r;};struct Item {int frame,node;double far;};Frame f[24];Item it[24];int frames=0,items=0;};
    static double apart(const Part::Node& b,const Nearby::Frame& f){      // squared distance of the box, 1e300: out of reach or behind the plane
        const double x=std::max({double(b.lo[0])-f.o.x,f.o.x-double(b.hi[0]),0.}),y=std::max({double(b.lo[1])-f.o.y,f.o.y-double(b.hi[1]),0.}),z=std::max({double(b.lo[2])-f.o.z,f.o.z-double(b.hi[2]),0.}),s=x*x+y*y+z*z;if(s>f.r*f.r)return 1e300;
        const double top=(double(f.n.x>0?b.hi[0]:b.lo[0])-f.o.x)*f.n.x+(double(f.n.y>0?b.hi[1]:b.lo[1])-f.o.y)*f.n.y+(double(f.n.z>0?b.hi[2]:b.lo[2])-f.o.z)*f.n.z;return top<-1e-6?1e300:s;}
    void gather(int which,P o,P n,double r,Nearby& g,int most=8)const{
        g.frames=1;g.items=0;g.f[0]={nullptr,-1,which,o,n,r*1.0001+1e-6};if(part[size_t(which)].node.empty())return;Nearby::Item wait[24];int a=0,e=0;const double s0=apart(part[size_t(which)].node[0],g.f[0]);if(s0>=1e300)return;wait[e++]={0,0,s0};
        while(a<e){      // wide first, until enough branches are open
            const Nearby::Item q=wait[a++];const Nearby::Frame& F=g.f[q.frame];const Part& p=part[size_t(F.part)];const Part::Node& b=p.node[size_t(q.node)];const int open=g.items+(e-a);
            if(e+2>24||open+2>most){g.it[g.items++]=q;continue;}
            if(b.b>=0){for(int k:{b.a,b.b}){const double s=apart(p.node[size_t(k)],F);if(s<1e300)wait[e++]={q.frame,k,s};}continue;}
            if(b.b==-1&&p.order[size_t(b.a)]<0&&g.frames<24){const Copy& c=p.copy[size_t(-1-p.order[size_t(b.a)])];const Part& in=part[size_t(c.part)];if(in.node.empty())continue;const P v=F.o-c.at;Nearby::Frame w{&c,q.frame,c.part,{v.dot(c.u)/c.sx,v.dot(c.v)/c.sy,v.dot(c.w)/c.sz},{F.n.dot(c.u)*c.sx,F.n.dot(c.v)*c.sy,F.n.dot(c.w)*c.sz},F.r/std::min({c.sx,c.sy,c.sz})};
                const double s=apart(in.node[0],w);if(s<1e300){g.f[g.frames]=w;wait[e++]={g.frames++,0,s};}continue;}
            g.it[g.items++]=q;}
        for(int k=1;k<g.items;++k){const Nearby::Item v=g.it[k];int m=k;while(m>0&&g.it[m-1].far>v.far){g.it[m]=g.it[m-1];--m;}g.it[m]=v;}
    }
    // Distance of the first solid along d, at most h.t; the ray's place in every frame is worked out just as trace() does on its way down.
    bool nearest(const Nearby& g,P d,double from,Found& h)const{
        P e[24];e[0]=d;for(int k=1;k<g.frames;++k){const P& m=e[g.f[k].up];const Copy& c=*g.f[k].c;e[k]={m.dot(c.u)/c.sx,m.dot(c.v)/c.sy,m.dot(c.w)/c.sz};}bool found=false;
        for(int k=0;k<g.items;++k){const auto& q=g.it[k];const auto& F=g.f[q.frame];found|=trace(F.part,F.o,e[q.frame],from,h,false,1,q.node);}return found;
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
        Copy c;c.part=part;c.at=at+turn(p);const double a=std::cos(spin),b=std::sin(spin);c.u=turn({a,0,-b});c.v={0,1,0};c.w=turn({b,0,a});c.sx=sx;c.sy=sy;c.sz=sz;c.seed=seed;copies.push_back(c);
    }
    Part take(){Part p;p.solid=std::move(all);p.copy=std::move(copies);p.bed=std::move(beds);all.clear();copies.clear();beds.clear();return p;}
};
// In all wall parts: x along the wall, y up, z into it; the outer face is z = 0.
struct Library {
    Forest f;int later=0;int window,row,slot,rail,storeys[3],hall,stairs,tree[4],car[3],lamp,crowd,street,span,shuttle;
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
        const auto spray=[&](P c,double r,double lean,double turn_){Solid& q=b.put(Oval,c,{r,r*.10,r*.42},Leaf);const P u=P{std::cos(turn_)*std::cos(lean),std::sin(lean),std::sin(turn_)*std::cos(lean)}.unit(),w=u.cross({0,1,0}).unit();q.u=u;q.w=w;q.v=w.cross(u);};
        for(int v=0;v<4;++v){const double t=v<2?11:16;const P top{d.of(-.05,.05)*t,t*(v%2?.55:.42),d.of(-.05,.05)*t};b.rod({0,-1,0},top*.55,.024*t,Bark);b.rod(top*.55,top,.018*t,Bark);const int limbs=9+2*v;
            for(int i=0;i<limbs;++i){const double a=i*2.4+d.of(-.3,.3),f=double(i)/limbs,out=t*(.36-.20*f)*d.of(.8,1.15),up=t*(.08+.34*f);const P from=top*(.62+.38*f),to=from+P{out*std::cos(a),up,out*std::sin(a)};b.rod(from,to,.0085*t*(1.2-.5*f),Bark);
                for(int k=0;k<6;++k){const P m=from+(to-from)*(.35+.65*(k+.6)/6.);const double g=a+d.of(-1.5,1.5),l=t*d.of(.045,.10);const P e=m+P{l*std::cos(g),l*d.of(-.1,.7),l*std::sin(g)};b.rod(m,e,.0028*t,Bark);for(int n=0;n<4;++n)spray(e+P{d.of(-.04,.04)*t,d.of(-.025,.03)*t,d.of(-.04,.04)*t},t*d.of(.022,.044),d.of(-.55,.35),g+d.of(-1.2,1.2));}}
            tree[v]=f.add(b.take());}
        const int paint_[3]={Hull,Coat,Dark};for(int v=0;v<3;++v){b.box(-.9,.9,.35,.95,-2.2,2.2,paint_[v]);b.loft(.95,1.5,{0,-.1,.85,1.4,.1},{0,-.2,.68,.9,.1},Pane);for(int s:{-1,1})for(int e:{-1,1})b.put(Oval,{.85*s,.35,1.4*e},{.12,.35,.35},Dark);car[v]=f.add(b.take());}
        b.rod({0,0,0},{0,7,0},.09,Dark);b.box(-.12,.12,6.9,7.05,0,1.9,Dark);b.box(-.16,.16,6.8,6.92,1.1,1.9,Lamp);lamp=f.add(b.take());
        for(int i=0;i<9;++i)b.person(d.of(-9,9),0,d.of(-1.4,1.4),i%3==0?Coat:i%3==1?Hull:Dark);crowd=f.add(b.take());
        // 96 m of street along z, 20 m wide: kerbs, lanes, lamps, trees, cars, people.
        b.box(-10,10,-1.5,0,0,96,Dark);for(int s:{-1,1}){b.box(s>0?6:-10,s>0?10:-6,0,.16,0,96,Pave);for(int i=0;i<4;++i){b.place(lamp,{6.5*s,.16,12+24.*i},s>0?-M_PI/2:M_PI/2);if((i+s)%3)b.place(tree[(i+s+4)%4],{8.6*s,.1,24.*i+2},i,.7,.75,.7);}for(int i=0;i<3;++i)b.place(crowd,{8.*s,.16,16+30.*i+5*s},M_PI/2);}
        for(int i=0;i<12;++i)b.box(-.09,.09,0,.02,8*i,8*i+3.5,Hull);for(int i=0;i<7;++i){const int s=i%2?1:-1;b.place(car[i%3],{3.*s,0,6+13.*i},s>0?0:M_PI);}street=f.add(b.take());
        // 96 m of bridge along z with that street on it: three arches of 32 m.
        for(int i=0;i<3;++i)b.arch(0,16+32*i,-14,-1,16,9.4,14.4,11,Kit::Round,stone,M_PI/2);for(int s:{-1,1})for(int i=0;i<16;++i)b.place(rail,{10.05*s,0,6.*i+6},M_PI/2);b.place(street,{0,.02,0});span=f.add(b.take());
        b.Kit::shuttle({0,0,0},0);shuttle=f.add(b.take());
        for(int v=0;v<2;++v){for(int i=0;i<70;++i)spray({d.of(-5.6,5.6),d.of(.1,.9),d.of(-3.6,3.6)},d.of(.18,.5),d.of(.1,1.2),d.of(0,6.28));if(!v)for(int i=0;i<3;++i)b.place(tree[i],{-4.+4*i+d.of(-1,1),0,d.of(-2.4,2.4)},d.of(0,6),d.of(.4,.7),d.of(.4,.75),d.of(.4,.7));(v?Build::shrubs:Build::grove)=f.add(b.take());}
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
        for(int i=0;i<nx;++i)for(int j=0;j<ny;++j)b.place(part<0?lib.storeys[int(d.of(0,2.999))]:part,{x0+sx*(i+(part==lib.hall?.5:0)),y0+sy*j,z},0,sx/ownX,sy/ownY,1,unsigned(d.next()));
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
            grid(-1,48,48,x0+s,x1-s,y0+f,y1-t,thick-5.2);for(double x=x0+s+4;x<x1-s-3;x+=d.of(6,17))b.place(lib.tree[int(d.of(0,1.99))],{x,y0+f,3},d.of(0,6),.5,.55,.5);
            for(double x=x0+s;x+6<x1-s;x+=6)b.place(lib.rail,{x,y0+f,.3});
        }else if(r<.84&&thick>5){                                               // one or two rows of halls of unequal size, quiet wall above
            const double size=d.odds(.3)?1.7:d.of(.8,1.15);double y=y0;const int rows=h>70&&d.odds(.6)?2:1;
            for(int j=0;j<rows&&y+27*size<=y1+6;++j){const double c=std::min(y1,y+27*size*(j?.72:1));b.box(x0,x1,c-(c-y)*.1,c,0,thick,mat);grid(lib.hall,16*size*(j?.72:1),24*size*(j?.72:1),x0,x1,y,c-(c-y)*.1,std::min(1.5,thick-5),16,24);y=c;}
            if(y1-y>1){const double z=d.of(.1,.35)*thick;b.box(x0+.15,x1-.15,y,y1,z,thick,mat);if(y1-y>12)for(int j=0;j<2;++j)b.place(lib.row,{x0+d.of(.05,.4)*w,y+4+std::floor(d.of(0,.6)*(y1-y-8)/4)*4,z-.35},0,std::min(1.,.5*w/48),1,1,unsigned(d.next()));}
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
    for(double q=c-380*s;q<c+800*s;q+=d.of(9,30))if(std::abs(q-c)>16)b.place(lib.tree[int(d.of(0,3.99))],{q,g,-D-d.of(40,56)},d.of(0,6));
    // Low houses along the street, the first thing the eye can measure. None of them near the viewer.
    for(int e:{-1,1})for(double z=-D-75;z>-far+150;){const double w=d.of(16,46),q=d.of(14,34),h=d.of(8,30);if(d.odds(.8)){const double a=e>0?c+24+d.of(0,9):c-24-d.of(0,9)-q;b.box(a-3,a+q+3,-40,g,z-w-3,z+3,Pave);m.block(a,a+q,g,g+h,z-w,z);}z-=w+d.of(5,26);}
    if(r[1]>60){
        const double y=g+line[1]+.18*rise[1],wide=r[1]*std::sqrt(1-.18);const int n=std::max(1,int(std::ceil(2*wide/96)));for(int e=0;e<(H>600?2:1);++e)for(int i=0;i<n;++i)b.place(lib.span,{c-wide+2*wide*i/n,y+e*.3*rise[1]*0+e*62,-D*.35+e*D*.7},M_PI/2,1,1,2*wide/n/96,unsigned(i+77*e));
        for(int i=1;i<n;++i)b.loft(g-2,y-13,{c-wide+2*wide*i/n,-D*.35,5,11,1},{c-wide+2*wide*i/n,-D*.35,3.5,9,1},Sand);
    }
    const int craft=int(3+H/45);for(int i=0;i<craft;++i){const double u=d.of(-.62,.62),v=d.of(.12,.9);b.place(lib.shuttle,{c+u*r[1],g+16+v*(line[1]+rise[1]*(1-u*u)-28),-D-d.of(-.6,1.2)*H*.5},d.of(-.4,.4)+(i%2?M_PI/2:-M_PI/2));}
    return {"four arches in steps",0,-1500,90,{c+4.6,g+1.86,eye},{c-.02*H,g+.40*H,0},76};
}
}
