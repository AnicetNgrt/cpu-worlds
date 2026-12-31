#pragma once
#include "parts.hpp"
#include "rings.hpp"
#include "particulate.hpp"
#include "braid-track.hpp"
#include <vector>
#include <mutex>
#include <utility>
#include <memory>
#include <limits>
#include <cstdlib>
#include <type_traits>

// The distribution is produced by a collisional shearing-sheet solver.
// Positions are relative to the reference circular orbit. No camera-
// aligned particle generator, per-strip random sequence or time seed.
namespace peri::sleet {
using ringsim::D;
using ringsim::Ring;

inline float shape(float x){
    x=std::clamp(x,0.f,1.f);
    return x*x*(3-2*x);
}
inline float tone(unsigned i){
    i=(i^0x581b4a7bU)*0x7feb352dU;
    i^=i>>15;i*=0x846ca68bU;i^=i>>16;
    return (i>>8)*(1.f/16777216);
}
struct Cell {int start,stop;float rz,reach;};
struct Site {
    Vec p,step;
    float albedo,radius,quantile,lane;
};
struct Catalog {
    static constexpr int cols=36,rows=48,total=rows*cols;
    static constexpr double stride=braid::lx/cols;
    uint32_t first=0,last=0,trajectory=0;
    Cell cells[total];
    Site list[braid::count];
    float bound=0;
    double floorZ=0,ceilZ=0,radialReach=0;
    void index(braid::Segment span){
        if(first==span.a->header.epoch&&last==span.b->header.epoch&&trajectory==span.a->header.trajectory)return;
        first=span.a->header.epoch;last=span.b->header.epoch;trajectory=span.a->header.trajectory;
        auto at=[&](int i){
            const auto& s=span.a->p[i];
            return (int(s.x)*cols>>16)+cols*(int(s.y)*rows>>16);
        };
        for(auto& c:cells)c=Cell{0,0,0,0};
        for(int i=0;i<braid::count;i++)cells[at(i)].stop++;
        int offset=0;
        for(auto& c:cells){
            int n=c.stop;
            c.start=c.stop=offset;
            offset+=n;
        }
        // Unwrap each trajectory once, on its own physical time line.
        // Querying a new camera never advances the physical state.
        span.ratio=1;
        bound=0;floorZ=ceilZ=radialReach=0;
        for(int i=0;i<braid::count;i++){
            int index=at(i);
            Cell& c=cells[index];
            auto& g=span.a->p[i];
            double x=g.radial(),y=g.along(),z=braid::heightScale(trajectory)*g.height();
            auto dest=span.site(i);
            double a=((index%cols)+.5)*stride-braid::lx*.5;
            double b=((index/cols)+.5)*stride-braid::ly*.5;
            auto size=[&](double u,double v,double w){
                float r=float((u-a)*(u-a)+(v-b)*(v-b)+w*w);
                c.rz=std::max(c.rz,r);
            };
            size(x,y,z);size(dest.x,dest.y,dest.z);
            floorZ=std::min({floorZ,z,dest.z});
            ceilZ=std::max({ceilZ,z,dest.z});
            radialReach=std::max({radialReach,std::abs(x),std::abs(dest.x)});
            list[c.stop++]={{float(x),float(y),float(z)},
                            {float(dest.x-x),float(dest.y-y),float(dest.z-z)},tone(i),float(braid::radiusFor(i,braid::spectrum(trajectory))),tone(i+375601),tone(i+712187)};
        }
        for(auto& c:cells){
            c.reach=std::sqrt(c.rz)+5.91f;
            bound=std::max(bound,c.reach);
        }
    }
};
// A clipped cone whose coordinates are in the local radial/tangential
// frame. Each of the four normalized planes faces into the volume.
struct Culling {
    D f,r,u;
    D side[4];
    double k,hx,hy;
    void setup(const Camera& c,const Ring& ring,int l,int rgt,int top,int bottom){
        auto local=[&](D v){return D(v.dp(ring.ex),v.dp(ring.ey),v.dp(ring.axis));};
        f=local(c.forward);r=local(c.right);u=local(c.up);
        k=c.h/(2.*c.tanHalf);hx=c.w*.5;hy=c.h*.5;
        side[0]=(r+f*((hx+2-l)/k)).unit();
        side[1]=(r*(-1)+f*((rgt+2-hx)/k)).unit();
        side[2]=(u*(-1)+f*((hy+2-top)/k)).unit();
        side[3]=(u+f*((bottom+2-hy)/k)).unit();
    }
    bool contains(D p,double radius)const{
        return side[2].dp(p)>-radius&&side[3].dp(p)>-radius&&
               side[0].dp(p)>-radius&&side[1].dp(p)>-radius;
    }
};
// Orthographic light-space candidate lists. The first epoch's azimuth
// is quantised for the *broad phase only*. At contact we retest the real
// 3-D displacement, true time, real sun and actual radii. The wrapped
// images of a cross-seam neighbour have to slide too.
struct Shield {
    Vec to{0,0,0};
    float radius=0,transmit=1;
    int site=-1;
};
struct SunGrid {
    static constexpr int cols=136,rows=168;
    static constexpr double stride=5.;
    struct Entry {int id,next;float x,y;int box;};
    std::vector<Entry> list;
    int head[cols*rows+1];
    int ax=0,ay=0;
    uint32_t first=0,last=0,trajectory=0;
    static int grid(double x){return int(std::floor(x/stride));}
    static int slot(int x,int y){return (y+rows/2)*cols+(x+cols/2);}
    D sun;
    float t,drift;
    double extra=0;
    double u,v,aspect=1;
    std::pair<int,int> prepare(const Ring& ring,const braid::Segment& span){
        auto& star=ring.stellar.key;
        D light(star.x,star.y,star.z);
        sun={light.dp(ring.ex),light.dp(ring.ey),light.dp(ring.axis)};
        // The light can cross the ring plane. Use a finite local
        // footprint at the equinox, and trace the real signed direction.
        double opening=std::copysign(std::max(.28,std::abs(sun.z)),sun.z);
        int xaxis=std::lround(160*sun.x/opening),yaxis=std::lround(160*sun.y/opening);
        aspect=std::max(1.69,1./std::abs(opening));
        t=float(span.ratio);
        double start=braid::slide(span.a->header.seconds);
        drift=float(braid::wrap(span.shift-start,braid::ly));
        return {xaxis,yaxis};
    }
    void index(Catalog& tab,const Ring& ring,const braid::Segment& span){
        auto [xaxis,yaxis]=prepare(ring,span);
        double start=braid::slide(span.a->header.seconds);
        if(first==tab.first&&last==tab.last&&trajectory==tab.trajectory&&ax==xaxis&&ay==yaxis)return;
        first=tab.first;last=tab.last;trajectory=tab.trajectory;
        ax=xaxis;ay=yaxis;u=ax/160.;v=ay/160.;
        std::fill_n(head,cols*rows,-1);
        list.clear();
        extra=0;
        bool bridge=tab.last>tab.first+1;
        // Keep only a halo around the actual extent, not nine sets of
        // replicated particles. Collision dynamics remain periodic.
        for(int i=0;i<braid::count;i++){
            const auto& g=tab.list[i].p;
            if(bridge){
                auto d=tab.list[i].step;
                // Include endpoint motion in the first-knot search for
                // a caster when the angle spans several solver steps.
                extra=std::max({extra,std::abs(d.x-u*d.z),std::abs(d.y-v*d.z)});
            }
            double x=g.x-u*g.z,y=g.y-v*g.z;
            int lo=int(std::ceil((-335.-x)/braid::lx)),hi=int(std::floor((335.-x)/braid::lx));
            for(int j=lo;j<=hi;j++){
                double dx=j*braid::lx,offset=-j*start;
                int a=int(std::ceil((-415.-y-offset)/braid::ly)),b=int(std::floor((415.-y-offset)/braid::ly));
                for(int k=a;k<=b;k++){
                    double dy=offset+k*braid::ly;
                    int& begin=head[slot(grid(x+dx),grid(y+dy))];
                    list.push_back({i,begin,float(dx),float(dy),j});
                    begin=int(list.size())-1;
                }
            }
        }
        if(bridge)extra=2*extra+braid::shear*braid::lx*(span.b->header.seconds-span.a->header.seconds);
        if(pack())freeze(tab);
    }
    static constexpr int lanes=sizeof(F)/sizeof(float);
    static_assert(lanes==8||lanes==16);
    struct alignas(sizeof(F)) Block {
        float x[lanes],y[lanes],z[lanes],radius[lanes];
        float stepX[lanes],stepY[lanes],stepZ[lanes],phase[lanes];
        int link[lanes];
    };
    std::vector<Block> packets;
    static bool pack(){
        static const bool enabled=[]{
            const char* flag="1";
            return !flag||*flag!='0';
        }();
        return enabled;
    }
    // Visit each cell in the same order as the scalar light query.
    // The catalog owns this index for the duration of a solver interval.
    void freeze(const Catalog& tab){
        packets.resize((list.size()+lanes-1)/lanes);
        int n=0;
        for(int i=0;i<cols*rows;++i){
            int k=head[i];
            head[i]=n;
            for(;k!=-1;k=list[k].next){
                auto& b=packets[n/lanes];
                int lane=n%lanes;
                const auto& e=list[k];
                const auto& g=tab.list[e.id];
                b.x[lane]=g.p.x+e.x;
                b.y[lane]=g.p.y+e.y;
                b.z[lane]=g.p.z;
                b.radius[lane]=g.radius;
                b.stepX[lane]=g.step.x;
                b.stepY[lane]=g.step.y;
                b.stepZ[lane]=g.step.z;
                b.phase[lane]=float(e.box);
                b.link[lane]=k;
                ++n;
            }
        }
        head[cols*rows]=n;
    }
    // In the 8-wide kernel the mask is a vector. The generated 16-wide
    // kernel already returns a bit mask.
    template<class M> static unsigned bits(M m){
        if constexpr(std::is_integral_v<M>)return unsigned(m);
        else return unsigned(__builtin_ia32_movmskps256(m.v));
    }
    Shield light(const Catalog& tab,int id,const SunGrid* exact=nullptr)const{
        const SunGrid& frame=exact?*exact:*this;
        const auto& sun=frame.sun;
        double aspect=frame.aspect;
        float t=frame.t,drift=frame.drift;
        const auto& g=tab.list[id];
        double sx=g.p.x-u*g.p.z,sy=g.p.y-v*g.p.z;
        // A cell test at the first time, followed by pair positions
        // interpolated in metres. Include relative drift and quantisation.
        double extent=(g.radius+5.25)*aspect+1.15+t*extra;
        int a=std::max(-cols/2,grid(sx-extent)),b=std::min(cols/2-1,grid(sx+extent));
        int l=std::max(-rows/2,grid(sy-extent)),r=std::min(rows/2-1,grid(sy+extent));
        Shield s;
        float strongest=0;
        float ax=sun.x,ay=sun.y,az=sun.z;
        auto test=[&](int k){
            auto& e=list[k];
            if(e.id==id)return;
            const auto& q=tab.list[e.id];
            float z=q.p.z-g.p.z+t*(q.step.z-g.step.z);
            float size=q.radius+g.radius;
            if((az<0?-z:z)<-size)return;
            float X=q.p.x+e.x-g.p.x+t*(q.step.x-g.step.x);
            float Y=q.p.y+e.y-g.p.y+t*(q.step.y-g.step.y)-e.box*drift;
            float n=X*ax+Y*ay+z*az;
            if(n<=0)return;
            float d=std::max(0.f,(X*X+Y*Y+z*z)-n*n);
            if(d>size*size)return;
            float f=shape((size-std::sqrt(d))/(2*std::min(q.radius,g.radius)));
            float mask=f*std::min(1.f,(q.radius*q.radius)/(g.radius*g.radius));
            if(mask>strongest){
                s.transmit*=1-.88f*strongest;
                strongest=mask;
                s.to={X,Y,z};
                s.radius=q.radius;s.site=e.id;
            }else s.transmit*=1-.88f*mask;
        };
        if(!pack()){
            for(int y=l;y<=r;++y)for(int x=a;x<=b;++x)
                for(int k=head[slot(x,y)];k!=-1;k=list[k].next)test(k);
            return s;
        }
        if(a>b||l>r)return s;
        const F frac=t;
        auto get=[](const float* p){return F(_mm512_load_ps(p));};
        // Interpolate positions and reject non-casters in parallel. The
        // scalar test keeps the original strongest-hit and product order.
        for(int y=l;y<=r;++y){
            int start=head[slot(a,y)],end=head[slot(b,y)+1];
            for(int base=start&~(lanes-1);base<end;base+=lanes){
                const auto& p=packets[base/lanes];
                F z=get(p.z)-g.p.z+frac*(get(p.stepZ)-g.step.z);
                F size=get(p.radius)+g.radius;
                F X=get(p.x)-g.p.x+frac*(get(p.stepX)-g.step.x);
                F Y=get(p.y)-g.p.y+frac*(get(p.stepY)-g.step.y)-get(p.phase)*drift;
                F n=X*ax+Y*ay+z*az;
                F d=hi(0,(X*X+Y*Y+z*z)-n*n);
                unsigned take=bits(n>0)&~bits(d>size*size)&~bits((az<0?-z:z)<(-size));
                unsigned low=~0u<<std::max(0,start-base);
                unsigned high=(1u<<std::min(lanes,end-base))-1u;
                take&=low&high;
                while(take){
                    test(p.link[__builtin_ctz(take)]);
                    take&=take-1;
                }
            }
        }
        return s;
    }
};
// A collision interval defines the endpoints of every possible
// trajectory. Its spatial index is independent of shutter, receiver and
// camera. A candidate light grid also depends on the rounded axes.
// Interpolation and final shadow tests continue to use true physical time,
// incidence, drift and aspect on every stripe.
struct Frozen {
    struct Interval {
        uint64_t a,b;
        std::once_flag ready;
        Catalog sites;
        Interval(uint64_t a,uint64_t b):a(a),b(b){}
    };
    std::shared_ptr<Interval> band;
    int x,y;
    std::once_flag ready;
    SunGrid grid;
    Frozen(std::shared_ptr<Interval> band,int x,int y):band(std::move(band)),x(x),y(y){}
    static bool enabled(){
        static const bool result=[](){
            const char *p="1";
            return p&&*p=='1';
        }();
        return result;
    }
    static std::shared_ptr<Frozen> get(uint64_t a,uint64_t b,int x,int y,
                                        const Ring& ring,const braid::Segment& span){
        static std::shared_ptr<Frozen> recent[8];
        static unsigned head=0;
        static std::mutex guard;
        std::shared_ptr<Frozen> view,retired;
        {
            std::lock_guard<std::mutex> hold(guard);
            std::shared_ptr<Interval> band;
            for(auto& q:recent)if(q&&q->band->a==a&&q->band->b==b){
                band=q->band;
                if(q->x==x&&q->y==y){view=q;break;}
            }
            if(!view){
                if(!band)band=std::make_shared<Interval>(a,b);
                view=std::make_shared<Frozen>(std::move(band),x,y);
                auto& slot=recent[head++%8];
                retired=std::move(slot);
                slot=view;
            }
        }
        auto& band=*view->band;
        std::call_once(band.ready,[&]{band.sites.index(span);});
        std::call_once(view->ready,[&]{view->grid.index(band.sites,ring,span);});
        return view;
    }
};


struct Drop {
    Vec center;
    float frost,radius,weight,ice;
    int x0,x1,y0,y1;
    Shield shield;
    int index,next;
    float floor,u,v;
    const ringsim::Track* track;
    std::uint32_t strand;
    int solid=-1;
};
struct Swarm {
    std::unique_ptr<Catalog> privateCatalog;
    std::shared_ptr<Frozen> frozen;
    const Catalog *catalog=nullptr;
    const SunGrid *chart=nullptr;
    const ringsim::LocalShadow* casters=nullptr;
    SunGrid sol;
    Culling lens;
    std::vector<Drop> rocks;
    std::vector<int> edges;
    static constexpr int bins=74;
    int firstAt[bins];
    struct Form {
        Vec shortAxis,slope,ridge,spin;
        float real,squash,cleave,half;
    };
    struct Exposure {unsigned epoch=0;Shield shield;};
    std::vector<Form> hulls;
    static int strata(){
        static const int on=[](){
            const char* p="2";
            return p&&(*p=='1'||*p=='2')&&!p[1]?*p-'0':0;
        }();
        return on;
    }
    std::vector<Exposure> table;
    unsigned stamp=0;
    double seconds=0,observerRadius=0;
    D incident{};
    // The local solver is periodic. Independent radial tracks should
    // retain distinct material histories when their trajectories reuse
    // the same collision sample. A fixed whole harmonic around the ring
    // advances the orientation continuously between longitudinal copies.
    static double azimuth(const ringsim::Track& track,float along){
        return strata()>1?track.warp.phase1+double(along)*track.warp.k1:0.;
    }
    Form make(const Site& g,std::uint32_t strand,double phase)const{
        // A stable spin axis and angular speed belong to each
        // solver identity. Larger fragments tumble more slowly.
        unsigned seed=unsigned(g.albedo*16777216)^strand;
        auto signedUnit=[](unsigned k){return double(tone(k))*2.-1.;};
        D axis(signedUnit(seed+17093),signedUnit(seed+63111),signedUnit(seed+12233));
        double rate=(.00034+.00151*tone(seed+32371))/std::sqrt(.34+.44*g.radius);
        double angle=seconds*(.5*rate)+tone(seed+23607)*(.5*ringsim::twoPi);
        double turn=g.albedo*(.5*ringsim::twoPi)+phase*.5;
        double c=std::cos(angle),a0=std::cos(turn);
        D spin=axis*(std::sin(angle)/std::max(1.e-12,axis.length())),offset(0,0,std::sin(turn));
        D q=spin*a0+offset*c+spin.cp(offset);
        double w=c*a0-spin.dp(offset);
        auto turnBody=[&](D p){return p+q.cp(q.cp(p)+p*w)*2.;};
        double r=tone(seed+57191)*1.94-.97,a=std::sqrt(1-r*r);
        D n=turnBody(D(a,0,r)),b=turnBody(D(0,1,0)),t=n.cp(b);
        float j=tone(seed+18107),k=tone(seed+90373);
        D edge=(b+n*(1.12*(j-.5))+t*(k-.5)).unit();
        D tip=(t+n*(1.28*(k-.5))-b*(1.26*(j-.5))).unit();
        float squash=.014f+.84f*j*j;
        return {n.f(),edge.f(),tip.f(),q.f(),float(w),squash,k,1/std::sqrt(1+squash)};
    }
    const Form& form(Drop& g){
        if(g.solid<0){
            g.solid=int(hulls.size());
            hulls.push_back(make(catalog->list[g.index],g.strand,azimuth(*g.track,g.v)));
        }
        return hulls[g.solid];
    }
    std::vector<int> head;
    int first,top,nx;
    V rayX,rayY,up;
    V sun,fill;
    float altitude,mainLight=1,amberLight=1,side=1,angle=.005f;
    float planetBounce=0;
    static constexpr int band=4;
    static constexpr double end=870.;
    static float square(float x){return x*x;}
    int slot(int x,int y)const{return (y/band-top)*nx+(x>>4)-first;}
    IN_GIANT void index(const Camera& c,const Ring& ring,int left,int right,int y0,int y1,const braid::Segment& span)
#ifdef PART_GIANT
    {
        lens.setup(c,ring,left,right,y0,y1);
        altitude=float(ring.height*1e6);observerRadius=ring.radial;
        first=left>>4;top=y0/band;
        nx=((right+15)>>4)-first;
        head.assign(nx*((y1+band-1)/band-top)+1,0);
        std::fill_n(firstAt,bins,-1);
        if(table.empty())table.resize(braid::count);
        rocks.clear();edges.clear();hulls.clear();
        // No resolved intersection is possible outside this strip.
        if(!lens.contains(D(0,0,-altitude),end+48))return;
        uint64_t a=Frozen::enabled()?braid::timeline.publication(span.a):0;
        uint64_t b=a?braid::timeline.publication(span.b):0;
        bool same;
        if(a&&b){
            auto [x,y]=sol.prepare(ring,span);
            same=frozen&&frozen->band->a==a&&frozen->band->b==b;
            if(!same||frozen->x!=x||frozen->y!=y)
                frozen=Frozen::get(a,b,x,y,ring,span);
            catalog=&frozen->band->sites;
            chart=&frozen->grid;
        }else{
            if(!privateCatalog)privateCatalog=std::make_unique<Catalog>();
            auto& spatial=*privateCatalog;
            same=!frozen&&spatial.first==span.a->header.epoch&&spatial.last==span.b->header.epoch&&
                  spatial.trajectory==span.a->header.trajectory;
            if(frozen){frozen.reset();spatial.first=sol.first=0;}
            spatial.index(span);
            sol.index(spatial,ring,span);
            catalog=&spatial;
            chart=&sol;
        }


        double time=span.a->header.seconds+span.ratio*(span.b->header.seconds-span.a->header.seconds);
        if(!stamp||!same||time!=seconds||incident.x!=sol.sun.x||incident.y!=sol.sun.y||incident.z!=sol.sun.z){
            if(!++stamp){for(auto& x:table)x.epoch=0;++stamp;}
            seconds=time;incident=sol.sun;
        }
        rayX=ring.rad;rayY=ring.tan;up=ring.N;
        auto local=[&](V a){return V(dot(a,rayX),dot(a,rayY),dot(a,up));};
        const auto& star=ring.stellar;
        V primary=lightVector(star.key),amber=lightVector(star.amber);
        sun=local(primary);fill=local(amber);
        mainLight=float(star.mainFlux)*ringsim::occultation(ring.p,primary,0,float(star.mainAngle)).v[0];
        amberLight=.112f*float(star.amberFlux)*ringsim::occultation(ring.p,amber,0,float(star.amberAngle)).v[0];
        side=sun.z.v[0]/std::max(.08f,std::abs(sun.z.v[0]));
        angle=float(star.mainAngle);
        planetBounce=.038f+.132f*shape(.5f-.5f*sun.x.v[0]);
        for(int i=0;i<ring.trackCount;++i){
            const auto& track=ring.tracks[i];
            if(track.x<track.low-track.overlap-end-6.||track.x>track.high+track.overlap+end+6.)continue;
            projectTrack(c,ring,track,left,right,y0,y1,span);
        }
        // Build compact front-to-back spans by counting sort. A packet
        // covered by opaque foreground can finish before touching the
        // thousands of overlapping grains in a tangential projection.
        int total=0;
        for(auto& i:head){total+=i;i=total;}
        edges.resize(total);
        for(int bucket=bins-1;bucket>=0;--bucket){
            for(int i=firstAt[bucket];i>=0;i=rocks[i].next){
                auto& g=rocks[i];
                for(int r=g.y0/band;r<=g.y1/band;r++){
                    int row=(r-top)*nx-first;
                    for(int col=g.x0>>4;col<=g.x1>>4;col++)edges[--head[row+col]]=i;
                }
            }
        }
    }
#else
    ;
#endif
    // Overlap populations trade individual opaque grains, rather than
    // fading all solids to translucent copies on a common boundary.
    // Complementary weights still add to unit expected cross-section.
    static float member(float lane,const Site& g){
        return shape((lane*1.25f-g.lane)*4);
    }
    void projectTrack(const Camera& c,const Ring& ring,const ringsim::Track& track,int left,int right,
                      int y0,int y1,const braid::Segment& span){
        const auto& spatial=*catalog;
        static const bool contact=[](){
            const char* text="1";
            return text&&*text=='1'&&!text[1];
        }();
        const double px=track.x,py=track.y;
        // The guiding centres are jittered by at most 52 m inside
        // their 307 m intervals. Recover the exact signed track index.
        const long id=std::lround(((ring.radial-25.)*1.e6-px)/ringsim::Track::stride);
        const std::uint32_t strand=strata()?std::uint32_t(id)*0x9E3779B9u+0x85EBCA77u:0;
        const double ref=track.circumradius;
        auto& spectrum=ringsim::Spectrum::get();
        double h=ring.height*1e6;
        constexpr double dx=Catalog::stride;
        const double bound=spatial.bound+28.;
        // An area-preserving map makes neighbouring solver tiles distinct.
        // Each shear derivative is < .141, so 1.20 covers their composition.
        auto displace=[&](D p){
            p.y+=track.warp.dy(float(px+p.x));
            p.x+=track.warp.dx(float(p.y));
            return p;
        };
        // The narrowest view near the co-orbit spans a few sliding tiles.
        // Whole packets are rejected against the strip before projecting
        // individual centers, then binned in 16 x 4 display cells.
        double xmin=track.low-track.overlap,xmax=track.high+track.overlap;
        // Intersect this track with the actual strip cone. Bound site
        // motion over both collision knots. The extra 0.1 m includes
        // polar curvature and float rounding across the full support.
        double xlo=std::max(-end,xmin-px-.1),xhi=std::min(end,xmax-px+.1);
        double ylo=-end,yhi=end;
        for(D plane:lens.side){
            double room=std::max(plane.x*xlo,plane.x*xhi)-h*plane.z
                       +std::max(plane.z*spatial.floorZ,plane.z*spatial.ceilZ)+6.71;
            if(plane.y>0)ylo=std::max(ylo,-room/plane.y);
            if(plane.y<0)yhi=std::min(yhi,-room/plane.y);
            if(ylo>yhi)return;
        }
        double xReach=spatial.radialReach+14.;
        int i0=int(std::ceil((px+xlo-xReach)/braid::lx));
        int i1=int(std::floor((px+xhi+xReach)/braid::lx));
        float a=float(span.ratio);
        for(int i=i0;i<=i1;++i){
            double x=i*braid::lx-px;
            double wrap=braid::wrap(-py-i*span.shift,braid::ly);
            int k0=int(std::floor((ylo-bound-wrap)/braid::ly+.5));
            int k1=int(std::floor((yhi+bound-wrap)/braid::ly+.5));
            constexpr int d=4;
            double rad=1.20*(spatial.bound+1.+2.122*dx);
            double origin=(i-.5)*braid::lx;
            int uFirst=std::max(0,d*int(std::floor((xmin-origin-rad-14.)/(d*dx))));
            int uLast=std::min(Catalog::cols,d*int(std::ceil((xmax-origin+rad+14.)/(d*dx))));
            if(uFirst>=uLast)continue;
            for(int k=k0;k<=k1;k++){
                double y=k*braid::ly+wrap;
                // Four by four spatial cells form a second, conservative
                // bound. Its margins include the small polar curvature.
                double rowOrigin=y-.5*braid::ly;
                int vFirst=std::max(0,d*int(std::floor((ylo-rowOrigin-bound)/(d*dx))));
                int vLast=std::min(Catalog::rows,d*int(std::ceil((yhi-rowOrigin+bound)/(d*dx))));
                for(int v=vFirst;v<vLast;v+=d){
                    for(int u=uFirst;u<uLast;u+=d){
                        D center(x+dx*(u+.5*d)-.5*braid::lx,y+dx*(v+.5*d)-.5*braid::ly,-h);
                        if(px+center.x<xmin-rad-14||px+center.x>xmax+rad+14||
                           !lens.contains(center,rad+25.1))continue;
                        D group=displace(center);
                        if(!lens.contains(group,rad)||group.dp(group)>(end+rad)*(end+rad))continue;
                        for(int t=0;t<d*d;t++){
                            int j=u+t%d+(v+t/d)*Catalog::cols;
                            auto& cell=spatial.cells[j];
                            D p=center+D(((t%d)-1.5)*dx,((t/d)-1.5)*dx,0);
                            double reach=1.20*cell.reach+.35;
                            if(px+p.x<xmin-reach-14||px+p.x>xmax+reach+14
                                    ||!lens.contains(p,reach+25.1))continue;
                            D curved=displace(p);
                            if(!lens.contains(curved,reach))continue;
                            // Before sampling the two shears at each site,
                            // reject it against a bound on their variation
                            // from the cell centre plus polar curvature.
                            D offset=curved-p;
                            double pad=.72+.35+.21*(cell.reach-5.91);
                            for(int l=cell.start;l<cell.stop;l++){
                                const Site& g=spatial.list[l];
                                double R=x+(g.p.x+a*g.step.x),T=y+(g.p.y+a*g.step.y);
                                D flat(R,T,g.p.z+a*g.step.z-h);
                                if(!lens.contains(flat+offset,g.radius+pad))continue;
                                D mapped=displace(flat);
                                float u=float(px+R),v=float(mapped.y);
                                R=mapped.x;T=mapped.y;
                                D m(R-T*T*(.5/ref),T*((ring.radial*1.e6+R)/ref),mapped.z);
                                if(px+R<xmin||px+R>xmax||m.dp(m)>end*end||!lens.contains(m,g.radius+.72))continue;
                                float lane=1;
                                if(px+R<track.low+track.overlap||px+R>track.high-track.overlap){
                                    lane=member(track.weight(px+R),g);
                                    if(lane<=0)continue;
                                }
                                float ice=0;
                                float fraction=spectrum.resolved(ring.radial+R*1.e-6,&ice);
                                constexpr float range=ringsim::Spectrum::transition;
                                float weight=lane*shape((fraction*(1+range)-g.quantile)*(1/range));
                                if(weight<.00001f)continue;
                                double q=m.dp(lens.f);
                                double radius=g.radius+.05;
                                if(contact?q<=-radius:q<.04)continue;
                                double distance=std::sqrt(m.dp(m));
                                double ratio=distance/g.radius;
                                if(contact&&ratio<1.){
                                    // The eye lies at -m in this body's frame. A tilted,
                                    // truncated solid can expose its wall well inside
                                    // the original spherical support. Start the skin
                                    // fade only on reaching the actual convex core.
                                    const auto solid=make(g,strand,azimuth(track,v));
                                    auto plane=[&](Vec n,float a,float b){
                                        double h=-m.dp(D(n))/g.radius;
                                        ratio=std::max(ratio,h<0?-h/a:h/b);
                                    };
                                    double h=m.dp(D(solid.shortAxis))/g.radius;
                                    ratio=std::sqrt(ratio*ratio+solid.squash*h*h);
                                    float cut=solid.cleave;
                                    plane(solid.shortAxis,(.46f+.33f*cut)*solid.half,
                                                          (.84f-.225f*g.albedo)*solid.half);
                                    plane(solid.slope,.83f+.11f*g.albedo,.51f+.31f*cut);
                                    plane(solid.ridge,.82f-.21f*cut,.87f-.24f*g.albedo);
                                }
                                float skin=shape(float((ratio-.755)/(contact?.245:.326)));
                                weight*=contact?skin:skin*shape(float((q-.04)/(.21*g.radius)));
                                if(weight<.00001f)continue;
                                // A centre behind the eye can still cast a visible
                                // silhouette. A sphere crossing the camera plane
                                // gets the complete surviving detector strip.
                                double cx=lens.hx,cy=lens.hy,rx=c.w,ry=c.h;
                                if(!contact||q>radius){
                                    double S=lens.k/q;
                                    cx=m.dp(lens.r)*S+lens.hx;
                                    cy=lens.hy-m.dp(lens.u)*S;
                                    double sx=(cx-lens.hx)/lens.k,sy=(cy-lens.hy)/lens.k;
                                    double scale=S*radius*(1+(g.radius+.5)/q);
                                    // For a projected component m/q the variation
                                    // is bounded by radius * hypot(1,m/q)/(q-radius).
                                    // The distant expansion is conservative once
                                    // .45*q reaches radius*(g.radius+.5).
                                    if(contact&&.45*q<radius*(g.radius+.5))scale=lens.k*radius/(q-radius);
                                    rx=scale*std::sqrt(1.+sx*sx)+1.2;
                                    ry=scale*std::sqrt(1.+sy*sy)+1.2;
                                }
                                // Clip before converting. An almost lateral
                                // near contact can subtend the whole sensor.
                                int xa=int(std::clamp(std::floor(cx-rx),double(left),double(right)));
                                int xb=int(std::clamp(cx+rx,double(left-1),double(right-1)));
                                int ya=int(std::clamp(std::floor(cy-ry),double(y0),double(y1)));
                                int yb=int(std::clamp(cy+ry,double(y0-1),double(y1-1)));
                                if(xb<xa||yb<ya)continue;
                                int idx=int(rocks.size());
                                int bucket=std::max(0,int((distance-g.radius-.5)/12.));
                                Shield block;block.radius=-1;
                                rocks.push_back({m.f(),g.albedo,g.radius,weight,ice,xa,xb,ya,yb,block,
                                                 l,firstAt[bucket],bucket*12.f,u,v,&track,strand});
                                firstAt[bucket]=idx;
                                for(int r=ya/band;r<=yb/band;r++){
                                    int row=(r-top)*nx-first;
                                    for(int col=xa>>4;col<=xb>>4;col++)++head[row+col];
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    static Swarm* get(const Camera& c,const Ring& ring,int left,int right,int y0,int y1,
                      const ringsim::LocalShadow* cast=nullptr){
        if(!ring.physical||std::abs(ring.height)>.00087)return nullptr;
        const auto& span=ring.grains;
        if(!span)return nullptr;
        static thread_local std::unique_ptr<Swarm> cells;
        if(!cells)cells=std::make_unique<Swarm>();
        cells->casters=cast&&cast->active?cast:nullptr;
        cells->index(c,ring,left,right,y0,y1,span);
        return cells.get();
    }
    static V rotate(V p,V q,F w){
        return p+cross(q,cross(q,p)+p*w)*2.f;
    }
    struct Contact {
        F t=1.e7f;
        F coverage=0;
        V n=V(0),uv=V(0);
        F material=0,mineral=0;
        F z=0;
        F size=1,real=1;
        V spin=V(0);
        V block=V(0);
        F shade=0,light=0;
        void offer(Contact& second,const Contact& p){
            auto first=p.t<t,near=p.t<second.t;
            auto place=[&](F& a,F& b,F incoming){
                b=sel(near,sel(first,a,incoming),b);
                a=sel(first,incoming,a);
            };
            place(t,second.t,p.t);place(coverage,second.coverage,p.coverage);
            place(material,second.material,p.material);place(mineral,second.mineral,p.mineral);
            place(n.x,second.n.x,p.n.x);place(n.y,second.n.y,p.n.y);place(n.z,second.n.z,p.n.z);
            place(z,second.z,p.z);place(size,second.size,p.size);
            place(real,second.real,p.real);
            place(spin.x,second.spin.x,p.spin.x);place(spin.y,second.spin.y,p.spin.y);place(spin.z,second.spin.z,p.spin.z);
            place(uv.x,second.uv.x,p.uv.x);place(uv.y,second.uv.y,p.uv.y);place(uv.z,second.uv.z,p.uv.z);
            place(block.x,second.block.x,p.block.x);place(block.y,second.block.y,p.block.y);
            place(block.z,second.block.z,p.block.z);
            place(shade,second.shade,p.shade);place(light,second.light,p.light);
        }
    };
    void exposure(Drop& g){
        if(g.shield.radius>=0)return;
        auto& e=table[g.index];
        if(e.epoch!=stamp){e.shield=chart->light(*catalog,g.index,&sol);e.epoch=stamp;}
        g.shield=e.shield;
        if(g.shield.radius>0){
            auto& warp=g.track->warp;
            auto& delta=g.shield.to;
            delta.y+=warp.dy(g.u+delta.x)-warp.dy(g.u);
            delta.x+=warp.dx(g.v+delta.y)-warp.dx(g.v);
            // In thin lanes the nearest possible caster may itself be
            // absent. Use its own material selection and track weight.
            const auto& caster=catalog->list[g.shield.site];
            double local=g.u+warp.dx(g.v)+delta.x;
            double radius=observerRadius+(local-g.track->x)*1.e-6;
            float fraction=ringsim::Spectrum::get().resolved(radius);
            constexpr float range=ringsim::Spectrum::transition;
            float lane=g.track->weight(local);
            float keep=member(lane,caster)*shape((fraction*(1+range)-caster.quantile)*(1/range));
            g.shield.radius*=std::sqrt(keep);
            g.shield.transmit=1-(1-g.shield.transmit)*lane*fraction;
        }
        if(casters)casters->cast(g.center,g.radius,g.shield);
    }
    IN_GIANT void draw(int x,int y,V d,F width,F shadow,F detail,ringsim::Particles& visible)
#ifdef PART_GIANT
    {
        int bin=slot(x,y);
        int start=head[bin],end=head[bin+1];
        if(start>=end||!any(detail>.00001f))return;
        V ray(dot(d,rayX),dot(d,rayY),dot(d,up));
        Contact hit,second;
        constexpr int lanes=sizeof(F)/4;
        F endT=visible.limit()*1.e6f;
        for(int p=start;p<end;++p){
            auto& g=rocks[edges[p]];
            if(all(endT<g.floor))break;
            if(g.x1<x||g.x0>=x+lanes||g.y1<y||g.y0>y)continue;
            // Evaluate the analytic sphere SDF along the exact pixel
            // direction. The perpendicular vector avoids cancellation
            // in the quadratic discriminant far from the observer.
            V center(g.center);
            F along=dot(ray,center);
            V q=ray*along-center;
            F d2=dot(q,q);
            F footprint=hi(.00001f,along*width);
            if(!any((d2<sq(g.radius+.57f*footprint))&(along-g.radius<endT)))continue;
            // Intersect an oblate core in its own rotating frame. The
            // closest point of the sphere above keeps this quadratic
            // well conditioned even at the end of the resolved region.
            const auto& body=form(g);
            V face(body.shortAxis);
            F r=dot(face,ray),v=dot(face,q),k=body.squash;
            F inv=1/(1+k*r*r),shift=-k*r*v*inv;
            F metric=d2+k*v*v*inv;
            F z=sqrtF((g.radius*g.radius-metric)*inv);
            F start=shift-z,stop=shift+z;
            F edge=g.radius-sqrtF(metric);
            V normal=(q+ray*start+face*(k*(v+r*start)))*(1.f/g.radius);
            // Oblique, nonparallel cleavage axes differ per fragment.
            // Intersect exact entry and exit, blending grazing coverage.
            auto clip=[&](V axis,float a,float b){
                F direction=dot(axis,ray),projection=dot(axis,q);
                F sign=signCopy(1,direction),denom=hi(.00001f,absF(direction));
                F inv=1/denom,offset=projection*sign;
                F low=(-sel(direction>0,F(a),F(b))*g.radius-offset)*inv;
                F high=(sel(direction>0,F(b),F(a))*g.radius-offset)*inv;
                edge=lo(edge,lo(stop-low,high-start)*denom);
                normal=sel(low>start,-axis*sign,normal);
                start=hi(low,start);stop=lo(high,stop);
            };
            float cut=body.cleave;
            clip(face,(.46f+.33f*cut)*body.half,(.84f-.225f*g.frost)*body.half);
            clip(V(body.slope),.83f+.11f*g.frost,.51f+.31f*cut);
            clip(V(body.ridge),.82f-.21f*cut,.87f-.24f*g.frost);
            if(!any((edge>-.501f*footprint)&(along-g.radius<endT)))continue;
            // Some grains have a missing chip. Subtract a sphere from
            // the front interval and expose its concave wall. The cut is
            // band-limited when the entire hollow is subpixel.
            F wall=0;
            if(cut>.54f&&any(footprint<.174f*g.radius)){
                V bore=face*(.741f*g.radius)+V(body.ridge)*(.284f*g.radius);
                F pit=(.159f+.254f*g.frost)*g.radius*smooth(.174f,.044f,footprint/g.radius);
                V offset=q-bore;
                F mid=-dot(ray,offset);
                V side=offset+ray*mid;
                F span=sqrtF(sq(pit)-dot(side,side));
                auto inside=(start>mid-span)&(start<mid+span);
                start=sel(inside,mid+span,start);
                edge=sel(inside,lo(edge,stop-start),edge);
                normal=sel(inside,-(side+ray*span)*(1/hi(.00001f,pit)),normal);
                wall=mask(F(1),inside);
            }
            // Remove shallow scales from the visible ice. Evaluate the
            // field in the rotating body frame, use its gradient for
            // the exposed edge, and limit displacement to the chord.
            if(any(footprint<.097f*g.radius)){
                V point=(q+ray*start)*(1.f/g.radius);
                V local=rotate(point,V(body.spin),-body.real);
                auto scale=particulate::grain(local*2.83f+V(g.frost*57.17f,19.24f,g.frost*31.63f));
                F level=smooth(.097f,.027f,footprint/g.radius);
                F cut=g.radius*level*(.048f+.047f*scale.value);
                start=start+cut/hi(.35f,-dot(normal,ray));
                edge=sel(level>0,lo(edge-.87f*cut,stop-start),edge);
                V ridge=rotate(scale.slope,V(body.spin),body.real);
                normal=normal+ridge*(.133f*level);
            }
            F t=along+start;
            F invWidth=1/footprint;
            F area=sat(2.58f*sq(g.radius*invWidth));
            F a=ease(sat(.5f+edge*invWidth))*smooth(868,717,along)*smooth(.012f,.148f,t)*area*g.weight;
            auto active=(a>.00001f)&(t>0)&(t*1.e-6f<visible.limit())&(t<endT);
            if(!any(active))continue;
            Contact c;
            c.t=sel(active,t,1.e7f);c.coverage=mask(a,active);
            c.material=g.frost;c.mineral=g.ice*(1-.35f*wall);c.size=g.radius;c.z=altitude+t*ray.z;
            V surface=q+ray*start;
            c.n=normal;
            c.uv=surface*(1.f/g.radius);c.real=body.real;c.spin=V(body.spin);
            exposure(g);
            c.shade=g.shield.radius;c.light=g.shield.transmit*(1-.34f*wall);
            c.block=V(g.shield.to)-surface;
            hit.offer(second,c);
            endT=lo(visible.limit()*1.e6f,sel(hit.coverage>.99999f,hit.t,second.t));
        }
        if(!any(hit.coverage>0))return;
        auto scatter=[&](const Contact& p,F exposure){
            F cone=width*p.t/p.size;
            V n=norm(p.n+V(1.e-6f));
            auto local=[&](V v){return rotate(v,p.spin,-p.real);};
            auto crust=particulate::fracture(local(p.uv),local(n),cone,p.material);
            V m=rotate(crust.n,p.spin,p.real);
            F a=sat(dot(m,sun)),b=sat(dot(m,fill)),c=sat(-dot(ray,m));
            F travel=dot(p.block,sun);
            V proj=p.block-sun*travel;
            F penumbra=hi(.008f*p.size,angle*hi(0,travel)+.59f*p.t*width);
            F occulted=ease(sat(.5f+(.887f*p.shade-len(proj))/penumbra));
            occulted=mask(occulted,(p.shade>0)&(travel>0));
            // A bed sample transfers only where its projected footprint
            // still contains this actual 3-D contact. Nearby contacts
            // carry their own caster, including above and below the bed.
            F bed=hi(0,-altitude/signCopy(hi(.000001f,absF(ray.z)),ray.z));
            F miss=absF(p.t-bed)*sqrtF(1-sq(dot(ray,sun)));
            F u=sat(miss/hi(.002f,2*p.t*width));
            F transfer=1-ease(u);
            if(casters)transfer=transfer*smooth(32.f,48.f,p.t);
            F direct=mix(1,shadow,transfer)*(1-occulted)*p.light*mainLight;
            F up=sat(.5f+.068f*p.z*side+.156f*m.z*side);
            F frost=sat(.043f+.64f*p.material+.365f*p.mineral+.226f*crust.facet+.214f*crust.vein-.24f*crust.cavity);
            F back=sat(.5f-.5f*dot(ray,sun));
            F facet=sat(dot(m,norm(sun-ray+V(1.e-6f))));
            F rough=pow8(facet)*(.084f+.132f*pow16(facet));
            F wrap=sq(1-c)*sat(dot(ray,sun)+.18f)*frost;
            F gleam=direct*((.27f+.39f*back)*a+.22f*a/(.28f+a+c)+rough*a+.12f*wrap);
            F pore=sat(.883f-.56f*crust.cavity-.105f*absF(crust.grit)+.164f*crust.grit+.196f*crust.facet);
            V grain=mix(V(.192f,.138f,.105f),V(.914f,.967f,1.016f),frost);
            V diffuse=V(.003f,.006f,.012f)+V(.84f,.57f,.32f)*(planetBounce*sat(-m.x))
                     +V(.107f,.128f,.159f)*((.12f+.88f*up)*mainLight)+V(.97f,.61f,.31f)*(b*amberLight*p.light);
            V radiance=grain*(diffuse+V(1,.961f,.902f)*gleam)*pore;
            V color=V(sqrtF(radiance.x),sqrtF(radiance.y),sqrtF(radiance.z));
            // A packet may straddle the last few microunits of the
            // aperture. A vanishing hit must not set the depth cutoff
            // on a neighbouring ray which skipped the particle pass.
            F opacity=p.coverage*detail*exposure;
            visible.insert(p.t*1.e-6f,mask(opacity,opacity>.00001f),color);
        };
        scatter(hit,1);
        F through=sat((1-hit.coverage)*12.f);
        if(any(through*second.coverage>.00001f))scatter(second,through);
    }
#else
    ;
#endif
};
}
