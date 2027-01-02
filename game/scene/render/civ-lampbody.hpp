// One shape against up to eight lamp rays. Included once in each
// target namespace by civ-lampray.hpp, for AVX2 and AVX-512.
// The tests follow civ::meet, including its strict far endpoint.
inline V8 all8(double v){return V8{v,v,v,v,v,v,v,v};}
#ifdef CIV_WIDE_512
inline unsigned bits8(const M8& m){return _mm512_test_epi64_mask((__m512i)m,(__m512i)m);}
#else
inline unsigned bits8(const M8& m){
    union{M8 all;__m256d half[2];} u;
    u.all=m;
    return unsigned(_mm256_movemask_pd(u.half[0]))|unsigned(_mm256_movemask_pd(u.half[1]))<<4;
}
#endif
inline void step8(const Copy& e,P& o,const Rays8& d,Rays8& to){
    const P r=o-e.at;
    o={r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz};
    const V8 x=(d.x*e.u.x+d.y*e.u.y+d.z*e.u.z)/e.sx,
             y=(d.x*e.v.x+d.y*e.v.y+d.z*e.v.z)/e.sy,
             z=(d.x*e.w.x+d.y*e.w.y+d.z*e.w.z)/e.sz;
    to.x=x;to.y=y;to.z=z;
}
struct Span8 {
    V8 a=V8{-1e30,-1e30,-1e30,-1e30,-1e30,-1e30,-1e30,-1e30},
       b=V8{ 1e30, 1e30, 1e30, 1e30, 1e30, 1e30, 1e30, 1e30};
    M8 none=M8{};
    static void shut(M8& none,const M8& flat,double r){if(r<0)none|=flat;}
    static void shut(M8& none,const M8& flat,const V8& r){none|=flat&(r<0.);}
    static void outside(M8& none,const M8& flat,double r){if(r>=1)none|=flat;}
    static void outside(M8& none,const M8& flat,const V8& r){none|=flat&(r>=1.);}
    template<class T>void plane(const P& m,double room,const T& p,const Rays8& d){
        const V8 v=m.x*d.x+m.y*d.y+m.z*d.z;
        const auto r=room-(m.x*p.x+m.y*p.y+m.z*p.z);
        const M8 flat=(v<1e-15)&(v>-1e-15);
        shut(none,flat,r);
        const V8 t=r/v;
        const M8 in=(v<0.)&~flat,out=~(v<0.)&~flat;
        a=(in&(t>a))?t:a;
        b=(out&(t<b))?t:b;
    }
    template<class T>void axis(const T& p,const V8& d){
        const M8 flat=(d<1e-15)&(d>-1e-15);
        shut(none,flat,1.-p);
        shut(none,flat,1.+p);
        const V8 s=(1.-p)/d,t=(1.+p)/-d;
        const M8 neg=d<0.;
        const V8 n=neg?s:t,f=neg?t:s;
        a=(~flat&(n>a))?n:a;
        b=(~flat&(f<b))?f:b;
    }
};
inline P lane(const P& o,int){return o;}
inline P lane(const Rays8& o,int i){return {o.x[i],o.y[i],o.z[i]};}

// The intervals match Quad::span. All lanes share the shape and can
// have different origins. A radius of zero leaves that axis out.
inline Rays8 points8(P p){return {all8(p.x),all8(p.y),all8(p.z)};}
inline const Rays8& points8(const Rays8& p){return p;}
struct Interval8 {
    M8 has;
    V8 a,b;
};
inline Interval8 elliptic8(const Rays8& p,const Rays8& d,const civ::Quad& shape){
    const P w=shape.q;
    const V8 x=p.x-shape.m.x,y=p.y-shape.m.y,z=p.z-shape.m.z;
    const V8 a=d.x*d.x*w.x+d.y*d.y*w.y+d.z*d.z*w.z;
    const V8 b=d.x*x*w.x+d.y*y*w.y+d.z*z*w.z;
    const M8 parallel=a<1e-28;
    const V8 speed=parallel?all8(1.):a;
    const V8 mid=-b/speed;
    const V8 u=x+d.x*mid,v=y+d.y*mid,t=z+d.z*mid;
    const V8 room=1.-(u*u*w.x+v*v*w.y+t*t*w.z);
    const V8 half=__builtin_elementwise_sqrt((room>0.)?room/speed:all8(0.));
    const M8 within=x*x*w.x+y*y*w.y+z*z*w.z<1.;
    return {parallel?within:(room>0.),parallel?all8(-1e30):mid-half,parallel?all8(1e30):mid+half};
}
__attribute__((noinline)) inline unsigned hollow8(const Solid& q,const Rays8& p,const Rays8& d,
                                                 Span8 s,const V8& far,unsigned want){
    const double* k=q.s;
    const bool shell=q.kind==civ::Shell;
    // The box is already clipped. Intersect the outside of a rounded
    // wall with it before asking where the opening stops.
    if((shell&&k[5]>0)||(q.kind==civ::Arch&&k[6]>0)){
        const auto shape=shell?civ::Quad({0,k[4],0},{k[5],k[6],k[7]})
                              :civ::Quad({k[4],k[5],0},{k[6],k[7],0});
        const auto outer=elliptic8(p,d,shape);
        s.a=(outer.a>s.a)?outer.a:s.a;s.b=(outer.b<s.b)?outer.b:s.b;
        want&=bits8(outer.has&(s.b>s.a)&(s.b>FROM)&(s.a<far));
        if(!want)return 0;
    }
    const bool point=q.kind==civ::Arch&&k[6]<=0&&k[4]>0;
    const auto hole=shell?civ::Quad({0,k[0],0},{k[1],k[2],k[3]})
                         :civ::Quad({k[0]-(point?k[4]:0.),k[1],0},{k[2],k[3],0});
    auto left=elliptic8(p,d,hole);
    M8 enter=s.a>FROM;
    V8 at=enter?s.a:all8(FROM);
    const auto skip=[&](const Interval8& gap){
        const M8 inside=gap.has&(gap.a<=at+1e-9)&(gap.b>at+1e-9);
        at=inside?gap.b:at;
        enter|=inside;
    };
    if(q.kind==civ::Groin){
        // A cross vault removes either of two barrels. Each move goes
        // to an exit, so only the first barrel can still need a retry.
        const auto across=elliptic8(p,d,civ::Quad({0,k[5],k[4]},{0,k[7],k[6]}));
        skip(left);skip(across);skip(left);
    }else{
        if(point){
            // A pointed opening is the intersection of the two arches.
            const auto right=elliptic8(p,d,civ::Quad({k[0]+k[4],k[1],0},{k[2],k[3],0}));
            left.a=(right.a>left.a)?right.a:left.a;
            left.b=(right.b<left.b)?right.b:left.b;
            left.has&=right.has&(left.b>left.a);
        }
        skip(left);
    }
    return want&bits8(enter&(at>FROM)&(at<far)&(at<s.b));
}
// want selects the rays. Each ray has its own far limit.
template<class T>inline unsigned hits8(const Solid& q,const T& o,const Rays8& dir,const V8& far,unsigned want){
    const T e{o.x-q.c.x,o.y-q.c.y,o.z-q.c.z},
            p{(e.x*q.u.x+e.y*q.u.y+e.z*q.u.z)/q.h.x,
              (e.x*q.v.x+e.y*q.v.y+e.z*q.v.z)/q.h.y,
              (e.x*q.w.x+e.y*q.w.y+e.z*q.w.z)/q.h.z};
    const Rays8 d{(dir.x*q.u.x+dir.y*q.u.y+dir.z*q.u.z)/q.h.x,
                  (dir.x*q.v.x+dir.y*q.v.y+dir.z*q.v.z)/q.h.y,
                  (dir.x*q.w.x+dir.y*q.w.y+dir.z*q.w.z)/q.h.z};
    Span8 s;
    const double* k=q.s;
    bool settled=true;
    switch(q.kind){
    case civ::Cylinder:{
        s.axis(p.y,d.y);
        const V8 A=d.x*d.x+d.z*d.z,B=d.x*p.x+d.z*p.z;
        const M8 thin=A<1e-28;
        Span8::outside(s.none,thin,p.x*p.x+p.z*p.z);
        const V8 mid=-B/A,ox=p.x+d.x*mid,oz=p.z+d.z*mid,left=1.-(ox*ox+oz*oz);
        s.none|=~thin&(left<=0.);
        const V8 half=__builtin_elementwise_sqrt((left>0.)?left/A:all8(0.)),a=mid-half,b=mid+half;
        s.a=(~thin&(a>s.a))?a:s.a;
        s.b=(~thin&(b<s.b))?b:s.b;
        break;
    }
    case civ::Loft:
        s.axis(p.y,d.y);
        for(int i:{-1,1}){
            s.plane({double(i),-k[2]-k[4]*i,0},k[0],p,d);
            s.plane({0,-k[3]-k[5]*i,double(i)},k[1],p,d);
            if(k[6]>0||k[7]!=0)for(int j:{-1,1})
                s.plane({double(i),-k[2]-k[3]+k[7]-k[4]*i-k[5]*j,double(j)},k[0]+k[1]-k[6],p,d);
        }
        break;
    case civ::Oval:{
        const V8 A=d.x*d.x+d.y*d.y+d.z*d.z,B=d.x*p.x+d.y*p.y+d.z*p.z;
        const M8 thin=A<1e-28;
        Span8::outside(s.none,thin,p.x*p.x+p.y*p.y+p.z*p.z);
        const V8 mid=-B/A,ox=p.x+d.x*mid,oy=p.y+d.y*mid,oz=p.z+d.z*mid,left=1.-(ox*ox+oy*oy+oz*oz);
        s.none|=~thin&(left<=0.);
        const V8 half=__builtin_elementwise_sqrt((left>0.)?left/A:all8(0.)),a=mid-half,b=mid+half;
        s.a=(~thin&(a>s.a))?a:s.a;
        s.b=(~thin&(b<s.b))?b:s.b;
        break;
    }
    case civ::Curve:
        s.axis(p.y,d.y);settled=false;
        break;
    default:
        s.axis(p.x,d.x);s.axis(p.y,d.y);s.axis(p.z,d.z);
        settled=q.kind==civ::Box;
    }
    const M8 near=~s.none&(s.b>s.a)&(s.b>FROM)&(s.a<far);
    if(settled)return want&bits8(near&(s.a>FROM));
    unsigned maybe=want&bits8(near),r=0;
    if(!maybe)return 0;
    if(q.kind==civ::Shell||q.kind==civ::Groin||(q.kind==civ::Arch&&!(k[6]<=0&&k[5]>0)))
        return hollow8(q,points8(p),d,s,far,maybe);

    // Parabolic openings, flared walls and curved bars keep their
    // individual tests after the box or end planes have rejected misses.
    for(;maybe;maybe&=maybe-1){
        const int i=__builtin_ctz(maybe);
        double t;
        P n;
        if(civ::meet(q,lane(o,i),{dir.x[i],dir.y[i],dir.z[i]},FROM,far[i],t,n))r|=1u<<i;
    }
    return r;
}
inline void step8(const Copy& e,Rays8& o,const Rays8& d,Rays8& to){
    const V8 rx=o.x-e.at.x,ry=o.y-e.at.y,rz=o.z-e.at.z;
    o.x=(rx*e.u.x+ry*e.u.y+rz*e.u.z)/e.sx;
    o.y=(rx*e.v.x+ry*e.v.y+rz*e.v.z)/e.sy;
    o.z=(rx*e.w.x+ry*e.w.y+rz*e.w.z)/e.sz;
    P none{0,0,0};
    step8(e,none,d,to);
}
template<class T>inline unsigned hits8(const Body& b,T o,const Rays8& dir,const V8& far,unsigned want){
    Rays8 d=dir;
    for(int i=0;i<b.deep;++i)step8(*b.by[i],o,d,d);
    return hits8(*b.what,o,d,far,want);
}

// An index over placed solids can visit one ray very cheaply. Use it
// when too few rays remain to fill a packet or when they would take
// opposite paths down the tree. Other models keep the packet traversal.
template<class F,class=void> struct Indexed : std::false_type {};
template<class F> struct Indexed<F,std::void_t<decltype(F::compiled)>> : std::true_type {};
template<class Walker,class F>
inline unsigned shadows8(const F& f,int root,const Rays8& o,const Rays8& d,const V8& far,
                         unsigned want,Body& note,bool& deeper){
    unsigned shut=note.what?hits8(note,o,d,far,want):0;
    deeper=false;
    const unsigned lanes=want&~shut;
    if(!lanes)return shut;
    if constexpr(Indexed<F>::value){
        if(root>=0&&root==f.compiled){
            const auto mixed=[&](const V8& v){
                const unsigned back=lanes&bits8(v<0.);
                return back&&back!=lanes;
            };
            if(__builtin_popcount(lanes)<=2||mixed(d.x)||mixed(d.y)||mixed(d.z)){
                for(unsigned m=lanes;m;m&=m-1){
                    const int i=__builtin_ctz(m);
                    if(f.blocks(root,lane(o,i),lane(d,i),FROM,far[i]))shut|=1u<<i;
                }
                return shut;
            }
        }
    }
    Walker m(f);
    m.far=far;
    m.shut=shut;
    m.walk(root,o,d,want,0);
    if(m.last.what)note=m.last;
    deeper=m.deeper;
    return m.shut;
}

// Use the central ray to collect candidates for all seven lamp samples
// and the extra rays at shadow edges. Keep each original copy chain so
// the edge tests and the last-blocker hint use the exact local frame.
#ifdef CIV_WIDE_512
template<class F,class Search>
inline bool area8(const F& f,Search& c,int root,P start,const Rays8& dir,double radius){
    if(root<0||root!=f.compiled)return false;
    const auto& tree=*f.spatial;
    P o=start;Rays8 packet=dir;
    double width=radius;
    const auto enter=[&](const Copy& e,P& a,Rays8& b,double& r){
        step8(e,a,b,b);
        r/=std::min({e.sx,e.sy,e.sz});
    };
    if(tree.relative){
        c.by[0]=&f.part[root].copy[0];
        enter(*c.by[0],o,packet,width);
    }
    const auto d=lane(packet,0);
    using Tree=std::remove_reference_t<decltype(tree)>;
    typename Tree::Sweep scan(tree,o,d,width,c.far0);
    typename Tree::Object id;
    int cached=-1,deep=-1,solid=-3;
    P a;Rays8 b;double scale=0;
    while(scan.next(id)){
        // An enclosing copy can clip this solid. Restart in the exact
        // hierarchy instead of leaving a partial list for edge tests.
        if(id.solid==-2)return false;
        if(cached!=id.path){
            cached=id.path;solid=-3;
            int route[DEEP];deep=0;
            for(int i=id.path;tree.paths[i].parent!=-1;i=tree.paths[i].parent){
                if(deep==DEEP)return false;
                route[deep++]=i;
            }
            a=o;b=packet;scale=width;
            for(int i=int(tree.relative);i<deep;++i){
                const auto x=tree.paths[route[deep-i-1]];
                const auto& e=f.part[tree.paths[x.parent].which].copy[x.index];
                c.by[i]=&e;
                enter(e,a,b,scale);
            }
        }
        if(id.solid==solid)continue;
        solid=id.solid;
        const int part=tree.paths[id.path].which;
        if(solid<0){
            if(c.walk(part,a,b,scale,deep))return !c.deeper;
            if(c.deeper)return false;
        }else{
            const Solid& s=f.part[part].solid[solid];
            const unsigned hit=hits8(s,a,b,c.far,c.want&~c.shut);
            c.shut|=hit;
            if(hit||!c.over){
                Body body;body.what=&s;body.deep=deep;
                for(int i=0;i<deep;++i)body.by[i]=c.by[i];
                if(hit)c.last=body;
                if(c.count<MOST)c.found[c.count++]=body;
                else c.over=true;
            }
            if(c.shut==c.want)return true;
        }
    }
    return !c.over;
}
#endif

template<class Search,class F>
inline void disc8(const F& f,int root,const P& o,const Rays8& d,const V8& far,double r,
                  Body& note,Body* found,int& count,unsigned& shut,bool& known,bool& over,bool& deeper){
    shut=note.what?hits8(note,o,d,far,127):0;
    known=shut==127;
    count=0;over=deeper=false;
    if(known)return;
    Search c{f,far[0],far,127,shut};
    c.found=found;
    bool complete=false;
#ifdef CIV_WIDE_512
    if constexpr(Indexed<F>::value){
        complete=area8(f,c,root,o,d,r);
        if(!complete){
            c.count=0;c.shut=shut;c.deeper=c.over=false;c.last.what=nullptr;
        }
    }
#endif
    if(!complete)c.walk(root,o,d,r,0);
    if(c.last.what)note=c.last;
    shut=c.shut;count=c.count;over=c.over;deeper=c.deeper;
}
