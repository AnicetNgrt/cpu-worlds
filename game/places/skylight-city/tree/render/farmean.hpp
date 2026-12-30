#pragma once
// civ/far: means stored in the tree of building parts, so that a far city is calm without a single extra ray. One common part for every place that is a civ::Forest.
// Works like the stages of a texture: every node of every part keeps, once at start, how much roof, wall and window glass lies under it. A ray that hits something finer than its pixel
// takes the mean of the group round the hit that is about as large as the pixel, softly between two sizes of group, so nothing jumps with distance or zoom.
//   PERI_CIV_FARMEAN  unset or 0: nothing changes.  1: mean surface direction and share of glass.  2: also, the ray stops at groups finer than half a pixel that fill their box (saves the way down).
//   PERI_CIV_FARMEAN_SIZE  size of the group in pixels, 2.
// Use:  Tree means; means.build(forest, glass, stuff);        after the trees are finished. glass(solid): share of glass in its walls, 0..1; stuff(solid): 0..255, its material
//       in the walk: path.start(part,node) at a hit, path.add(part,node,&copy) on the way out of a copy;  then  means.at(path, d, n, width of the pixel at the hit in metres)
// Optional, for places that give them to build(): tone(solid) = its colour, lux(solid) = lamp light lying on its top. Then Seen::colour and Seen::lux are the group's means, too. A direction averaged alone leaves half of the
// flicker, because roof, wall and lit road still change places in colour (measured, moon at 40 km: 19,374 jumps a picture without, 13,835 with direction and glass).
// Sun shadows: a ray to the sun from a roof or a gap finer than a pixel is a yes or a no that changes with every step (measured by day over the ocean capital: black single pixels all over the petals). With the suns given to at(),
// Seen::lit is the share of the group's sunny faces that its own houses leave in the sun, and Seen::reach how far from the hit the ray to the sun has to start, so that it asks only what stands outside the group. PERI_CIV_FARSHADE=0: off.
// Not in it: light and shadow of lamps.
#include "civ/structure/steps.hpp"
#include "farpath.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
namespace civ::farmean {
inline int mode(){static const int m=[]{const char* q=std::getenv("PERI_CIV_FARMEAN");return q?std::clamp(std::atoi(q),0,2):0;}();return m;}
inline bool shades(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_FARSHADE");return mode()>0&&(!q||*q!='0');}();return on;}
inline double wanted(){static const double s=[]{const char* q=std::getenv("PERI_CIV_FARMEAN_SIZE");return q?std::clamp(std::atof(q),.25,16.):2.;}();return s;}
struct Up {uint8_t b[3]={255,255,255};Up& operator=(int v){if(v<-1||v>=0xffffff){std::fprintf(stderr,"FARMEAN FAULT: part too large, %d\n",v);std::abort();}const unsigned q=unsigned(v)&0xffffff;b[0]=uint8_t(q);b[1]=uint8_t(q>>8);b[2]=uint8_t(q>>16);return *this;}operator int()const{const int q=b[0]|b[1]<<8|b[2]<<16;return q==0xffffff?-1:q;}};
struct Mean {float top=0,size=0;uint8_t area[6]={0,0,0,0,0,0},glass=0,stuff=0;Up up;uint8_t roof[3]={0,0,0},side[3]={0,0,0},lux=0,openTop=255,openWall=255;};static_assert(sizeof(Mean)==28);      // area: square metres that face -x +x -y +y -z +z, in 255ths of top; glass: share of the walls; size: metres, in the part's own units
struct Seen {P normal,colour;double lux=0,glass=0,share=0;bool any=false;double lit[2]={1,1},reach=0;};                                  // share: how far the mean has replaced the single hit, 0..1
// SOFT GROUPS (PERI_CIV_SOFTGROUP=1). A mean calms the colour of what a ray hits; whether it hits a house or slips past it to the ground stays a yes or a no per pixel, and that made the hardest jumps. So a group finer than
// PERI_CIV_SOFTGROUP_SIZE pixels (3) is not searched any further: it becomes one surface with its own mean colour, direction, lamp light and share in the sun, and covers exactly the share of the pixel that its outline covers there
// times how full that outline is. What lies behind gets the rest. Near the limit both are drawn and mixed, so nothing jumps with distance.
inline bool softGroups(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_SOFTGROUP");return mode()>0&&q&&*q!='0';}();return on;}
inline bool thinBars(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_THINBARS");return mode()>0&&q&&*q!='0';}();return on;}      // PERI_CIV_THINBARS=1: a bar thinner than the pixel covers its share of it
// A bar stands where its FRONT is, not its middle: a post beside a pane has its middle behind the glass and was left out there, so that a wall of windows and posts became all window. PERI_CIV_BARFRONT=0: as before
inline bool barFronts(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_BARFRONT");return !q||*q!='0';}();return on;}
inline bool softly(){return softGroups()||thinBars();}
inline double softest(){static const double s=[]{const char* q=std::getenv("PERI_CIV_SOFTGROUP_SIZE");return q?std::clamp(std::atof(q),.5,16.):3.;}();return s;}
struct Layer {double t=0,a=0,lux=0,glass=0,open=1;P n,colour;};
struct Layers {static constexpr int Most=24;int n=0;double T=1;Layer l[Most];
    void add(const Layer& q){T*=1-q.a;if(n<Most){l[n++]=q;return;}int w=0;for(int i=1;i<n;++i)if(l[i].a<l[w].a)w=i;if(l[w].a<q.a)l[w]=q;}
    struct Sum {double T=1,W=0,t=0,lux=0,glass=0,open=0;P n,colour;};                       // everything in front of far, front to back; colour, n, lux, glass carry their weights; T: what is left for the thing behind
    Sum over(double far){std::sort(l,l+n,[](const Layer& a,const Layer& b){return a.t<b.t;});Sum s;for(int i=0;i<n&&l[i].t<far;++i){const Layer& q=l[i];const double w=s.T*q.a;s.W+=w;s.t+=w*q.t;s.lux+=w*q.lux;s.glass+=w*q.glass;s.open+=w*q.open;s.n=s.n+q.n*w;s.colour=s.colour+q.colour*w;s.T*=1-q.a;}if(s.W>0)s.t/=s.W,s.open/=s.W;return s;}};
// A bar about as thin as a pixel, or thinner: the share of the pixel that it covers, instead of yes or no. o,d in the part's frame, size: metres per unit, w: width of the pixel at the bar in metres.
// false: not such a bar, meet it as a body. k: 1 only a layer, below 1 also still a body (soft change from 1 to 1.6 pixels). Calls add(t,share,normal).
template<class Fn> inline bool strand(const Solid& e,P o,P d,double size,double from,double pixel,double near_,double& k,Fn add){
    const double w0=near_*pixel;const auto part=[&](double half){const double x=2*half*size/std::max(w0,1e-9),q=std::clamp((1.6-x)/.6,0.,1.);return q*q*(3-2*q)*std::clamp((w0-.4)/.4,0.,1.);};
    if(e.kind==Tube){k=part(e.s[6]);if(!(k>0))return false;const double* b=e.s;const P r=o-e.c,f{r.dot(e.u),r.dot(e.v),r.dot(e.w)},g{d.dot(e.u),d.dot(e.v),d.dot(e.w)};const double A=g.dot(g);
        const auto at=[&](double v){const double m=1-v;return P{m*m*b[0]+2*v*m*b[2]+v*v*b[4],m*m*b[1]+2*v*m*b[3]+v*v*b[5],0}-f;};const auto gap=[&](double v){const P q=at(v);const P e_=q-g*(q.dot(g)/A);return e_.dot(e_);};
        constexpr int N=12;double y[N+1];for(int i=0;i<=N;++i)y[i]=gap(double(i)/N);
        for(int i=0;i<=N;++i){if((i>0&&y[i-1]<y[i])||(i<N&&y[i+1]<=y[i]))continue;double lo=std::max(0,i-1)/double(N),hi=std::min(N,i+1)/double(N);for(int j=0;j<14;++j){const double m=lo+(hi-lo)*.382,n=lo+(hi-lo)*.618;if(gap(m)<gap(n))hi=n;else lo=m;}
            const double v=(lo+hi)/2,t=at(v).dot(g)/A;if(!(t>from))continue;const double w=t*pixel,off=std::sqrt(gap(v))*size,R=e.s[6]*size,a=std::clamp((std::min(off+R,w*.5)-std::max(off-R,-w*.5))/w,0.,1.);if(!(a>0))continue;
            const P run=P{2*(1-v)*(b[2]-b[0])+2*v*(b[4]-b[2]),2*(1-v)*(b[3]-b[1])+2*v*(b[5]-b[3]),0}.unit();P n=g*-1-run*(run.dot(g)*-1);if(!(n.size()>1e-12))continue;n=n.unit();add(barFronts()?std::max(from,t-e.s[6]/std::sqrt(d.dot(d))):t,a*k,e.u*n.x+e.v*n.y+e.w*n.z);}
        return true;}
    if(e.kind!=Box&&e.kind!=Cylinder)return false;P a=e.v,p=e.u,q=e.w;double L=e.h.y,x=e.h.x,y=e.h.z;if(e.kind==Box){if(e.h.x>L&&e.h.x>=e.h.z){a=e.u;p=e.v;L=e.h.x;x=e.h.y;}else if(e.h.z>L){a=e.w;q=e.v;L=e.h.z;y=e.h.y;}}
    if(L<3*std::max(x,y))return false;k=part(std::max(x,y));if(!(k>0))return false;const P r=e.c-o;const double A=d.dot(d),B=d.dot(a),D=A-B*B;if(!(D>1e-3*A))return false;const double t=(r.dot(d)-B*r.dot(a))/D;if(!(t>from))return true;
    const P n=d.cross(a).unit();const double w=t*pixel,off=std::abs(r.dot(n))*size,half=size*(e.kind==Box?x*std::abs(n.dot(p))+y*std::abs(n.dot(q)):std::max(x,y)),s=std::abs(t*B-r.dot(a))*size,wide=w/std::sqrt(D/A),end=std::clamp((std::min(s+wide*.5,L*size)-(s-wide*.5))/wide,0.,1.),share=std::clamp((std::min(off+half,w*.5)-std::max(off-half,-w*.5))/w,0.,1.)*end;if(!(share>0))return true;
    P m;if(e.kind==Box){const double i=p.dot(d),j=q.dot(d);m=p*(-i*y)+q*(-j*x);}else m=d*-1+a*B;if(!(m.size()>1e-12))return true;const double deep=barFronts()?(e.kind==Box?x*std::abs(p.dot(d))+y*std::abs(q.dot(d)):std::max(x,y)*std::sqrt(std::max(0.,A-B*B)))/A:0;add(std::max(from,t-deep),share*k,m.unit());return true;}
struct Tree {
    const Forest* f=nullptr;std::vector<std::vector<Mean>> node;int now=-1;      // now: the part that build() asks about

    struct Sum {double a[6]={0,0,0,0,0,0},glass=0,most=0;int stuff=0;P roof,side;double lux=0,rawTop=0,rawWall=0;bool copies=false;      // roof, side: colour times area, lux times area of the top
        void face(P n,double area){const double c[3]={n.x,n.y,n.z};for(int k=0;k<3;++k)a[2*k+(c[k]>0)]+=area*std::abs(c[k]);}
        double walls()const{return a[0]+a[1]+a[4]+a[5];}double all()const{return walls()+a[2]+a[3];}
        void take(const Sum& o){for(int i=0;i<6;++i)a[i]+=o.a[i];glass+=o.glass;roof=roof+o.roof;side=side+o.side;lux+=o.lux;rawTop+=o.rawTop;rawWall+=o.rawWall;copies|=o.copies;if(o.all()>most){most=o.all();stuff=o.stuff;}}};
    static Sum of(const Mean& m){Sum s;for(int i=0;i<6;++i)s.a[i]=double(m.top)*m.area[i]/255;s.glass=s.walls()*m.glass/255;s.stuff=m.stuff;s.roof=P{m.roof[0]/255.,m.roof[1]/255.,m.roof[2]/255.}*(s.a[2]+s.a[3]);s.side=P{m.side[0]/255.,m.side[1]/255.,m.side[2]/255.}*s.walls();s.lux=m.lux/4.*s.a[3];s.rawTop=s.a[3]*255/std::max<int>(1,m.openTop);s.rawWall=s.walls()*255/std::max<int>(1,m.openWall);return s;}
    template<class G,class M> void build(const Forest& forest,G glass,M stuff){build(forest,glass,stuff,[](const Solid&){return P{0,0,0};},[](const Solid&){return 0.;});}
    template<class G,class M,class C,class L> void build(const Forest& forest,G glass,M stuff,C tone,L lamp){
        f=&forest;node.resize(forest.part.size());
        for(size_t i=0;i<forest.part.size();++i){now=int(i);const Part& p=forest.part[i];auto& to=node[i];to.assign(p.node.size(),Mean{});std::vector<Sum> sum(p.node.size());      // a part only uses parts made before it
            for(size_t j=0;j<p.node.size();++j)if(p.node[j].b>=0){to[size_t(p.node[j].a)].up=int(j);to[size_t(p.node[j].b)].up=int(j);}
            for(size_t j=p.node.size();j-->0;){const auto& q=p.node[j];Sum& s=sum[j];      // children stand behind their parent in the list
                if(q.b>=0){s.take(sum[size_t(q.a)]);s.take(sum[size_t(q.b)]);}
                else for(int e=q.a;e<q.a-q.b;++e){const int k=p.order[size_t(e)];Sum o;
                    if(k>=0){const Solid& b=p.solid[size_t(k)];const double full=b.kind==Box?1:.785;const P h=b.h;o.face(b.u,4*full*h.y*h.z);o.face(b.u*-1.,4*full*h.y*h.z);o.face(b.v,4*full*h.x*h.z);o.face(b.v*-1.,4*full*h.x*h.z);o.face(b.w,4*full*h.x*h.y);o.face(b.w*-1.,4*full*h.x*h.y);o.glass=o.walls()*glass(b);o.stuff=stuff(b);const P c=tone(b);o.roof=c*(o.a[2]+o.a[3]);o.side=c*o.walls();o.lux=lamp(b)*o.a[3];o.rawTop=o.a[3];o.rawWall=o.walls();}
                    else {const Copy& c=p.copy[size_t(-1-k)];if(node[size_t(c.part)].empty())continue;const Sum u=of(node[size_t(c.part)][0]);o.face(c.u*-1.,u.a[0]*c.sy*c.sz);o.face(c.u,u.a[1]*c.sy*c.sz);o.face(c.v*-1.,u.a[2]*c.sx*c.sz);o.face(c.v,u.a[3]*c.sx*c.sz);o.face(c.w*-1.,u.a[4]*c.sx*c.sy);o.face(c.w,u.a[5]*c.sx*c.sy);o.glass=u.walls()>0?o.walls()*u.glass/u.walls():0;o.stuff=u.stuff;const double top=u.a[2]+u.a[3];if(top>0)o.roof=u.roof*((o.a[2]+o.a[3])/top);if(u.walls()>0)o.side=u.side*(o.walls()/u.walls());if(u.a[3]>0)o.lux=u.lux*(o.a[3]/u.a[3]);o.copies=true;o.rawTop=u.a[3]>0?u.rawTop*(o.a[3]/u.a[3]):o.a[3];o.rawWall=u.walls()>0?u.rawWall*(o.walls()/u.walls()):o.walls();}
                    s.take(o);}
                // What stands behind something else is not seen: no side shows more than the side of the box.
                const double x=std::max(0.f,q.hi[0]-q.lo[0]),y=std::max(0.f,q.hi[1]-q.lo[1]),z=std::max(0.f,q.hi[2]-q.lo[2]),side[3]={y*z,x*z,x*y};const double g=s.walls()>0?std::clamp(s.glass/s.walls(),0.,1.):0,flat_=s.a[2]+s.a[3],up_=s.a[3],wall_=s.walls();const P cr=flat_>0?s.roof*(1/flat_):P{0,0,0},cs=wall_>0?s.side*(1/wall_):P{0,0,0};const double lx=up_>0?s.lux/up_:0;for(int k=0;k<6;++k)s.a[k]=std::min(s.a[k],side[k/2]);s.glass=g*s.walls();s.roof=cr*(s.a[2]+s.a[3]);s.side=cs*s.walls();s.lux=lx*s.a[3];if(!s.copies){s.rawTop=s.a[3];s.rawWall=s.walls();}      // faces inside one house touch each other, they do not shade; between houses (copies) what no longer fits into the side of the box lies in shadow
                Mean& m=to[j];m.top=float(*std::max_element(s.a,s.a+6));if(m.top>0)for(int k=0;k<6;++k)m.area[k]=uint8_t(std::lround(255*s.a[k]/m.top));m.glass=uint8_t(std::lround(255*g));m.stuff=uint8_t(s.stuff);m.openTop=uint8_t(std::lround(255*std::clamp(s.rawTop>0?s.a[3]/s.rawTop:1.,.2,1.)));m.openWall=uint8_t(std::lround(255*std::clamp(s.rawWall>0?s.walls()/s.rawWall:1.,.2,1.)));{const double r[3]={cr.x,cr.y,cr.z},w[3]={cs.x,cs.y,cs.z};for(int k=0;k<3;++k)m.roof[k]=uint8_t(std::lround(255*std::clamp(r[k],0.,1.))),m.side[k]=uint8_t(std::lround(255*std::clamp(w[k],0.,1.)));m.lux=uint8_t(std::lround(std::clamp(4*lx,0.,255.)));}
                double e[3]={x,y,z};std::sort(e,e+3);m.size=float(std::sqrt(e[1]*e[2]));}}
    }
    size_t bytes()const{size_t n=0;for(const auto& q:node)n+=q.capacity()*sizeof(Mean);return n;}
    // Seen along d (from the eye), both in the part's own frame. False: nothing to be seen from there.
    struct View {P n,colour;double glass=0,lux=0;};
    static bool look(const Mean& m,P d,View& r){const double c[3]={d.x,d.y,d.z};double v[3]={0,0,0},all=0,wall=0;for(int k=0;k<3;++k){const int i=2*k+(c[k]<0);const double w=m.area[i]*std::abs(c[k]);v[k]=c[k]<0?w:-w;all+=w;if(k!=1)wall+=w;}if(!(all>0))return false;r.n={v[0]/all,v[1]/all,v[2]/all};r.glass=m.glass/255.*wall/all;const double e=wall/all/255,q=(all-wall)/all/255;r.colour={m.roof[0]*q+m.side[0]*e,m.roof[1]*q+m.side[1]*e,m.roof[2]*q+m.side[2]*e};r.lux=d.y<0?m.lux/4.*(all-wall)/all:0;return true;}
    // Share of the faces turned to the sun s that lie in the sun, looked at along d. With the sun in the back no shadow is seen.
    static double lit(const Mean& m,P d,P s){const double top=m.area[3]*std::max(0.,s.y),wall=m.area[s.x>0]*std::abs(s.x)+m.area[4+(s.z>0)]*std::abs(s.z),all=top+wall;if(!(all>0))return 1;const double e=(top*m.openTop+wall*m.openWall)/(255*all),back=std::max(0.,-d.dot(s));return 1-(1-e)*(1-back*back);}
    // Does the group fill its box, seen along d? Only then may a ray stop at the box.
    static bool fills(const Mean& m,const Part::Node& q,P d){const double x=q.hi[0]-q.lo[0],y=q.hi[1]-q.lo[1],z=q.hi[2]-q.lo[2],X=std::abs(d.x),Y=std::abs(d.y),Z=std::abs(d.z);const double box=X*y*z+Y*x*z+Z*x*y,own=double(m.top)/255*(X*m.area[d.x<0]+Y*m.area[2+(d.y<0)]+Z*m.area[4+(d.z<0)]);return own>.6*box;}
    // One node as a soft group. o,d: in the part's frame, size: metres per unit of it, w: width of the pixel there in metres, k: 1 fully a surface, 0 not at all.
    bool soft(int part,int j,const Part::Node& q,P o,P d,double size,double from,double pixel,Layer& r,double& k)const{
        const Mean& m=node[size_t(part)][size_t(j)];const P c{(q.lo[0]+q.hi[0])*.5,(q.lo[1]+q.hi[1])*.5,(q.lo[2]+q.hi[2])*.5},e{q.hi[0]-c.x,q.hi[1]-c.y,q.hi[2]-c.z};const P dir=d*size,at=c-o;const double t=at.dot(dir)*size;if(!(t>from))return false;
        const double w=t*pixel,x=m.size*size/(softest()*w);if(x>=1||w<.5)return false;k=std::clamp((1-x)/.25,0.,1.);k=k*k*(3-2*k)*std::clamp((w-.5)/.5,0.,1.);if(!(k>0))return false;
        const P u=(std::abs(dir.y)<.9?P{0,1,0}:P{1,0,0}).cross(dir).unit(),v=dir.cross(u);const auto part_=[&](P a,double& half){half=size*(e.x*std::abs(a.x)+e.y*std::abs(a.y)+e.z*std::abs(a.z));const double p=size*at.dot(a);return std::clamp((std::min(p+half,w*.5)-std::max(p-half,-w*.5))/w,0.,1.);};
        double hu,hv;const double cover=part_(u,hu)*part_(v,hv);r.a=0;if(!(cover>0))return true;const double own=size*size*double(m.top)/255*(std::abs(dir.x)*m.area[dir.x<0]+std::abs(dir.y)*m.area[2+(dir.y<0)]+std::abs(dir.z)*m.area[4+(dir.z<0)]);
        View s;if(!look(m,dir,s))return true;r.a=std::clamp(cover*std::min(1.,own/std::max(1e-9,4*hu*hv))*k,0.,1.);r.t=t;r.n=s.n.size()>1e-6?s.n.unit():dir*-1;r.colour=s.colour;r.lux=s.lux;r.glass=s.glass;r.open=m.openTop/255.;return true;}
    // n: normal of the hit, glass: its own share of glass; width: metres the pixel covers there.
    Seen at(const Path& path,P d,P n,double glass,double width,const P* suns=nullptr)const{
        Seen r;r.normal=n;r.glass=glass;if(path.n<1||!f)return r;const int last=path.n-1;double scale[8];P way[8];scale[last]=1;way[last]=d;
        for(int i=last;i>0;--i){const Copy& c=*path.s[i].copy;scale[i-1]=scale[i]*c.sx;way[i-1]={way[i].dot(c.u),way[i].dot(c.v),way[i].dot(c.w)};}
        const auto mean=[&](int i,int j,View& q){if(!look(node[size_t(path.s[i].part)][size_t(j)],way[i],q))return false;for(int k=i+1;k<=last;++k){const Copy& c=*path.s[k].copy;q.n=c.u*q.n.x+c.v*q.n.y+c.w*q.n.z;}return true;};
        const auto sunny=[&](int i,int j,double (&to)[2]){for(int k=0;k<2;++k){P s=suns[k];for(int e=last;e>i;--e){const Copy& c=*path.s[e].copy;s={s.dot(c.u),s.dot(c.v),s.dot(c.w)};}to[k]=lit(node[size_t(path.s[i].part)][size_t(j)],way[i],s);}};
        const double want=wanted()*width;int i=0,j=path.s[0].node;if(j<0||size_t(path.s[0].part)>=node.size())return r;double size=node[size_t(path.s[0].part)][size_t(j)].size*scale[0];View a;
        // share below one: the group is not yet as large as the pixel; normal and glass are already mixed with the hit's own, colour and lux are the group's and have to be mixed by the caller
        if(size>=want){double k=std::clamp((want/size-.3)/.7,0.,1.);if(!(k>0))return r;k=k*k*(3-2*k);if(!mean(i,j,a))return r;r.normal=n*(1-k)+a.n*k;r.glass=glass*(1-k)+a.glass*k;r.colour=a.colour;r.lux=a.lux;r.share=k;r.any=true;if(suns){sunny(i,j,r.lit);r.reach=size;}return r;}
        int bi=i,bj=j;double before=size;bool top=false;while(size<want&&!top){bi=i;bj=j;before=size;const int up=node[size_t(path.s[i].part)][size_t(j)].up;if(up>=0)j=up;else if(i<last){++i;j=path.s[i].node;}else top=true;if(!top)size=std::max(before,double(node[size_t(path.s[i].part)][size_t(j)].size)*scale[i]);}
        View b;const bool A=mean(bi,bj,a),B=!top&&mean(i,j,b);if(!A&&!B)return r;if(!A)a=b;if(!B)b=a;const double k=size>before?std::clamp((want-before)/(size-before),0.,1.):1;
        r.normal=a.n*(1-k)+b.n*k;r.glass=a.glass*(1-k)+b.glass*k;r.colour=a.colour*(1-k)+b.colour*k;r.lux=a.lux*(1-k)+b.lux*k;r.share=1;r.any=true;if(suns){double u[2],w[2];sunny(A?bi:i,A?bj:j,u);sunny(B?i:bi,B?j:bj,w);for(int q=0;q<2;++q)r.lit[q]=u[q]*(1-k)+w[q]*k;r.reach=std::min(before*(1-k)+size*k,want);}return r;
    }
};
}
