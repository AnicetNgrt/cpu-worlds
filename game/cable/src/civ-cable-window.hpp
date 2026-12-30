#pragma once
// Included after Layers inside cable::v1. Each window is tied to a single
// eye and tree identity. An overflowing window reverts to the regular walk.
namespace traversal {
struct Window {
    struct Entry {
        const Tree::Node* box;
        double scale,first,sure;
        int skip;unsigned selected;
    };
    static constexpr int limit=8192;
    Entry stream[limit];
    int used=0;
    bool initial=false,full=false;
    P3 axis{},eye{};
    double span,aperture,from,fits=1.;                                  // fits: the width that last went into the list
    void clear(){initial=false;}

    static inline double reciprocal(double u){return 1./(std::abs(u)<1.e-14?1.e-14:u);}
    static inline P3 inverse(P3 a){return {reciprocal(a.x),reciprocal(a.y),reciprocal(a.z)};}
    struct Interval {double a,b;};
    inline Interval slab(const Tree::Node& n,P3 inv,double g)const{
        P3 p{(n.lo.x-g-eye.x)*inv.x,(n.lo.y-g-eye.y)*inv.y,(n.lo.z-g-eye.z)*inv.z};
        P3 q{(n.hi.x+g-eye.x)*inv.x,(n.hi.y+g-eye.y)*inv.y,(n.hi.z+g-eye.z)*inv.z};
        return {std::max(std::max(std::min(p.x,q.x),std::min(p.y,q.y)),std::min(p.z,q.z)),
                std::min(std::min(std::max(p.x,q.x),std::max(p.y,q.y)),std::max(p.z,q.z))};
    }
    // The test ray differs from the central ray by at most span in each
    // coordinate. Expanding by span*tmax includes every possible crossing.
    // The inner box omits pixel support and shrinks by the same movement.
    // Inside that interval the whole neighborhood is known to cross.
    // Every successful meet has a radial witness at tc inside the frustum
    // slab. Project that necessary (not sufficient) witness onto the centre
    // direction, allowing all three coordinates of the cone to vary.
    bool possible(const Body& b,double t)const{
        const double height=b.y1-b.y0;
        if(!(height>0.))return true;
        const double mx=(b.x1-b.x0)/height,mz=(b.z1-b.z0)/height;
        const double slope=std::abs(mx)+std::abs(mz);
        if(slope+std::abs(b.r1-b.r0)/height>16.)return true;
        P3 o=eye,d=axis;
        if(b.lies){
            o={-o.x*b.s+o.z*b.c,o.x*b.c+o.z*b.s,o.y-b.lift};
            d={-d.x*b.s+d.z*b.c,d.x*b.c+d.z*b.s,d.y};
        }
        // The extra centimetre and relative allowance exceed the solver's
        // aperture floor, parallel drift, and all coordinate roundoff here.
        const double tol=.01+2.e-8*t;
        const double pad=1.5*span*t+tol;
        double a=from,z=t;
        if(std::abs(d.y)>1.e-14){
            const double p=(b.y0-pad-o.y)/d.y,q=(b.y1+pad-o.y)/d.y;
            a=std::max(a,std::min(p,q));z=std::min(z,std::max(p,q));
            if(a>z)return false;
        }else if(o.y<b.y0-pad||o.y>b.y1+pad)return false;
        const double x=o.x-b.x0-(o.y-b.y0)*mx,s=o.z-b.z0-(o.y-b.y0)*mz;
        const double dx=d.x-d.y*mx,ds=d.z-d.y*mz,w=dx*dx+ds*ds;
        if(!(w>1.e-20))return true;
        const double centre=std::clamp(-(x*dx+s*ds)/w,a,z);
        const double width=std::max(b.r0,b.r1)+(b.hungAt>=0?workDeep:0.)+.5*aperture*t+(1.25+slope)*pad+tol;
        const double X=x+centre*dx,Z=s+centre*ds;
        return X*X+Z*Z<=width*width;
    }
    void gather(const Tree& tr,int id,P3 inv,double floor){
        if(full)return;
        const auto& c=tr.node[size_t(id)];
        const P3 half=(c.hi-c.lo)*.5;
        const double a=((c.lo+c.hi)*.5-eye).size()+half.size();
        // A unit incident ray reaching the enlarged box travels at most
        // a + sqrt(3)*.51*aperture*a, up to bounded inverse clamping.
        const double tmax=a*(1.00001+aperture)+floor;
        const double motion=span*tmax+floor+1.e-10*tmax;
        auto outer=slab(c,inv,motion+.51*a*aperture);
        if(outer.b<from||outer.a>outer.b||outer.a>tmax)return;
        // The hollow round the axis: whatever begins farther out than the whole window ever gets is left out. The order of what remains stays, so every pixel stays.
        // Twelve pixels of room: a part seen along its length spreads that far beyond its end.
        const double ea=std::max(from,outer.a),eb=std::min(outer.b,tmax),off=std::sqrt(std::max((eye.x+axis.x*ea)*(eye.x+axis.x*ea)+(eye.z+axis.z*ea)*(eye.z+axis.z*ea),(eye.x+axis.x*eb)*(eye.x+axis.x*eb)+(eye.z+axis.z*eb)*(eye.z+axis.z*eb)))+1.5*motion+12*tmax*aperture+.05;
        if(off<c.hole)return;                                           // the whole window looks through the hollow
        if(used==limit){full=true;return;}
        unsigned selected=7;
        if(c.n&&aperture<.00008&&c.n<=3){
            selected=0;
            for(int j=0;j<c.n;++j)
                if(off>=clearOf(tr.all[size_t(c.a+j)])&&possible(tr.all[size_t(c.a+j)],tmax+2.))selected|=1u<<j;
            if(!selected)return;
        }
        const int i=used++;
        if(!c.n){
            gather(tr,id+1,inv,floor);
            gather(tr,c.a,inv,floor);
            if(used==i+1){--used;return;}
        }
        double surely=1.e300;
        if(half.x>motion&&half.y>motion&&half.z>motion){
            const auto inner=slab(c,inv,-motion);
            const double enter=std::max(from,inner.a);
            if(enter<=std::min(inner.b,tmax))surely=enter;
        }
        stream[i]={&c,a,std::max(from,outer.a),surely,used,selected};
    }
    void select(const Tree& tr,P3 o,P3 d,double near,double pixel,double limitSpan){
        eye=o;axis=d;from=near;aperture=pixel*1.001;initial=true;
        const double eps=2.e-6+1.e-12*eye.size(),least=std::min(limitSpan,1.5*pixel);
        // Looking along the cables thousands of parts lie in one window. Then a narrower one is tried, down to the ray and its neighbour, and only after that the whole tree.
        // The next window starts a little wider than the one that fitted. What a list leaves out no ray of it can touch, and the order stays: every pixel stays.
        span=std::clamp(fits*1.5,least,limitSpan);
        for(;;){
            full=false;used=0;gather(tr,0,inverse(axis),eps);
            if(!full||span<=least)break;
            span=std::max(least,span*.4);
        }
        fits=span;
    }
    template<class Visitor>
    inline void walk(const Tree& tr,P3 o,P3 d,double near,double& far,double pixel,double size,Visitor& use){
        const P3 delta=d-axis;
        if(!initial||pixel>aperture||std::abs(delta.x)>span||std::abs(delta.y)>span||std::abs(delta.z)>span||near!=from)
            select(tr,o,d,near,pixel,size);
        if(full){tr.walk(o,d,near,far,pixel,use);return;}
        const P3 inv=inverse(d);
        // Preserve the supplied tree order and the exact callback updates
        // to far. With an ambiguous interval use the original slab equation.
        for(int i=0;i<used;){
            const auto& a=stream[i++];
            if(far<a.first){i=a.skip;continue;}
            const auto& n=*a.box;
            if(far<a.sure){
                auto v=slab(n,inv,pixel*a.scale*.51);
                if(std::max(from,v.a)>std::min(far,v.b)){i=a.skip;continue;}
            }
            for(int j=n.a;j<n.a+n.n;++j){
                if(n.n<=3&&!(a.selected>>(j-n.a)&1u))continue;
                Hit h;
                if(cable::meet(tr.all[size_t(j)],o,d,from,far,pixel,h))use(h);
            }
        }
    }
};
// Called only by the two ordinary primary passes, never by shadow rays.
// The object and clipper read the same process environment at first use.
inline unsigned selection(){
    static const unsigned flags=[]{
        const char* e=std::getenv("PERI_CIV_CABLE_RAYS");
        return e&&e[0]>='1'&&e[0]<='3'&&!e[1]?unsigned(e[0]-'0'):0u;
    }();
    return flags;
}
template<class T> inline T* local(){
    static thread_local std::unique_ptr<T> slot(new(std::nothrow) T);
    return slot.get();
}

// Exact, per-thread identity. A new mobile tree may occupy an old address.
// Its shared ownership is then different. Weak references retain no vehicles.
struct Stamp {
    P3 eye{};
    double time=0;
    std::weak_ptr<const Tree> moving;
    const Tree* identity=nullptr;
    bool same(const View& v)const{
        return identity==v.moving.get()&&std::memcmp(&eye,&v.eye,sizeof(P3))==0&&
               std::memcmp(&time,&v.time,sizeof(double))==0&&
               !moving.owner_before(v.moving)&&!v.moving.owner_before(moving);
    }
    void bind(const View& v){
        eye=v.eye;time=v.time;
        identity=v.moving.get();moving=v.moving;
    }
};
struct Culling {
    Stamp last;
    Window fixed,cars;
    void update(const View& v){
        if(!last.same(v)){
            last.bind(v);
            fixed.clear();cars.clear();
        }
    }
};
template<class Visitor>
inline void traverse(const View& v,P3 d,double& far,double pixel,const Visitor& use){
    if((selection()&1u)&&(!v.town||v.away>1.e7||pixel<1.2e-4)&&!v.ride.car&&
       pixel>=0.&&pixel<.002&&std::abs(v.eye.x)<=1.e9&&
       std::abs(v.eye.y)<=1.e9&&std::abs(v.eye.z)<=1.e9&&std::abs(d.dot(d)-1.)<1.e-9){
        if(Culling* window=local<Culling>()){
            window->update(v);
            const double size=std::clamp(pixel*28.,8.e-6,.025);
            window->fixed.walk(tree(),v.eye,d,.05,far,pixel,size,use);
            if(v.moving)window->cars.walk(*v.moving,v.eye,d,.05,far,pixel,size,use);
            return;
        }
    }
    tree().walk(v.eye,d,.05,far,pixel,use);
    if(v.moving)v.moving->walk(v.eye,d,.05,far,pixel,use);
}

// At most six ordinary hits per lane. Other cases repeat the original pass.
// A saved result is consumed at most once and must match all detector fields.
struct Saved {
    static constexpr int limit=6;
    static_assert(std::is_trivially_copyable<Hit>::value,"Hits must be plain values");
    struct Lane { int n; Hit h[limit]; };
    Lane lane[most];
    Stamp owner;
    unsigned mask=0;
    Rays rays;
    int count=0;
    static Saved* begin(const View& v,const Rays& r,int n){
        if(!(selection()&2u))return nullptr;
        Saved* copy=local<Saved>();
        if(!copy)return nullptr;
        copy->mask=0;
        if(v.town||v.ride.car||n<1||n>most)return nullptr;
        if(!copy->owner.same(v))copy->owner.bind(v);
        std::memcpy(&copy->rays,&r,sizeof r);
        copy->count=n;
        return copy;
    }
    inline void retain(int i,const Layers& l){
        if(l.n>limit||l.stop.t<1e29)return;      // a hall: its surface is not in the hits
        lane[i].n=l.n;
        std::memcpy(lane[i].h,l.h,sizeof(Hit)*size_t(l.n));
        mask|=1u<<i;
    }
    static const Saved* consume(const View& v,const Rays& r,int n,unsigned& bits){
        if(!(selection()&2u))return nullptr;
        Saved* copy=local<Saved>();
        if(!copy)return nullptr;
        unsigned active=copy->mask;
        copy->mask=0;
        if(!active||copy->count!=n||v.town||v.ride.car||!copy->owner.same(v))return nullptr;
        const size_t bytes=sizeof(float)*size_t(n);
        if(std::memcmp(copy->rays.far,r.far,bytes)||std::memcmp(copy->rays.pixel,r.pixel,bytes))return nullptr;
        for(int k=0;k<3;++k)if(std::memcmp(copy->rays.d[k],r.d[k],bytes))return nullptr;
        bits=active;
        return copy;
    }
    inline void fetch(int i,Layers& l)const{
        l.n=lane[i].n;
        std::memcpy(l.h,lane[i].h,sizeof(Hit)*size_t(l.n));
    }
};

// The same for the town, where a hit also carries what was hit in the ring:
// the whole record stays where trace() found it, and shade() uses it once.
// PERI_CIV_CABLE_KEEP=0 searches twice as before (only for comparing).
struct Whole {
    Layers lane[most];
    Stamp owner;
    const void* place=nullptr;
    unsigned mask=0;
    Rays rays;
    int count=0;
    static bool on(){static const bool yes=[]{const char* e=std::getenv("PERI_CIV_CABLE_KEEP");return !(e&&*e=='0');}();return yes;}
    static Whole* begin(const View& v,const Rays& r,int n){
        if(!on())return nullptr;
        Whole* w=local<Whole>();
        if(!w)return nullptr;
        w->mask=0;
        if(!v.town||n<1||n>most)return nullptr;
        if(!w->owner.same(v))w->owner.bind(v);
        w->place=&v;std::memcpy(&w->rays,&r,sizeof r);w->count=n;
        return w;
    }
    static Whole* consume(const View& v,const Rays& r,int n,unsigned& bits){
        if(!on()||!v.town)return nullptr;
        Whole* w=local<Whole>();
        if(!w)return nullptr;
        const unsigned active=w->mask;w->mask=0;
        if(!active||w->count!=n||w->place!=&v||!w->owner.same(v))return nullptr;
        const size_t bytes=sizeof(float)*size_t(n);
        if(std::memcmp(w->rays.far,r.far,bytes)||std::memcmp(w->rays.pixel,r.pixel,bytes))return nullptr;
        for(int k=0;k<3;++k)if(std::memcmp(w->rays.d[k],r.d[k],bytes))return nullptr;
        bits=active;return w;
    }
};
}
