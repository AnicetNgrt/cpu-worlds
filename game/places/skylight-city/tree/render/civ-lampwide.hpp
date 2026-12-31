// The wide body and box tests of civ-lampray.hpp. Included twice by it, for AVX2 and for AVX-512; never by itself. Every operation as in civ::meet and in its order: same answers to the last bit.
inline V8 all8(double v){return V8{v,v,v,v,v,v,v,v};}
#ifdef CIV_WIDE_512
inline unsigned bits8(const M8& m){return _mm512_test_epi64_mask((__m512i)m,(__m512i)m);}
#else
inline unsigned bits8(const M8& m){union{M8 all;__m256d half[2];} u;u.all=m;return unsigned(_mm256_movemask_pd(u.half[0]))|unsigned(_mm256_movemask_pd(u.half[1]))<<4;}
#endif
inline void step8(const Copy& e,P& o,const Rays8& d,Rays8& to){const P r=o-e.at;o={r.dot(e.u)/e.sx,r.dot(e.v)/e.sy,r.dot(e.w)/e.sz};
    const V8 x=(d.x*e.u.x+d.y*e.u.y+d.z*e.u.z)/e.sx,y=(d.x*e.v.x+d.y*e.v.y+d.z*e.v.z)/e.sy,z=(d.x*e.w.x+d.y*e.w.y+d.z*e.w.z)/e.sz;to.x=x;to.y=y;to.z=z;}
struct Span8 {V8 a=V8{-1e30,-1e30,-1e30,-1e30,-1e30,-1e30,-1e30,-1e30},b=V8{1e30,1e30,1e30,1e30,1e30,1e30,1e30,1e30};M8 none=M8{};
    static void shut(M8& none,const M8& flat,double r){if(r<0)none|=flat;}static void shut(M8& none,const M8& flat,const V8& r){none|=flat&(r<0.);}
    static void outside(M8& none,const M8& flat,double r){if(r>=1)none|=flat;}static void outside(M8& none,const M8& flat,const V8& r){none|=flat&(r>=1.);}
    template<class T>void plane(const P& m,double room,const T& p,const Rays8& d){const V8 v=m.x*d.x+m.y*d.y+m.z*d.z;const auto r=room-(m.x*p.x+m.y*p.y+m.z*p.z);const M8 flat=(v<1e-15)&(v>-1e-15);shut(none,flat,r);const V8 t=r/v;const M8 in=(v<0.)&~flat,out=~(v<0.)&~flat;a=(in&(t>a))?t:a;b=(out&(t<b))?t:b;}
    template<class T>void axis(const T& p,const V8& d){const M8 flat=(d<1e-15)&(d>-1e-15);shut(none,flat,1.-p);shut(none,flat,1.+p);const V8 s=(1.-p)/d,t=(1.+p)/-d;const M8 neg=d<0.;const V8 n=neg?s:t,f=neg?t:s;a=(~flat&(n>a))?n:a;b=(~flat&(f<b))?f:b;}      // the planes +1 and -1 of one axis
};
// want: which rays are asked. far: one length per ray.
inline P lane(const P& o,int){return o;}
inline P lane(const Rays8& o,int i){return {o.x[i],o.y[i],o.z[i]};}
template<class T>inline unsigned hits8(const Solid& q,const T& o,const Rays8& dir,const V8& far,unsigned want){
    const T e{o.x-q.c.x,o.y-q.c.y,o.z-q.c.z},p{(e.x*q.u.x+e.y*q.u.y+e.z*q.u.z)/q.h.x,(e.x*q.v.x+e.y*q.v.y+e.z*q.v.z)/q.h.y,(e.x*q.w.x+e.y*q.w.y+e.z*q.w.z)/q.h.z};const Rays8 d{(dir.x*q.u.x+dir.y*q.u.y+dir.z*q.u.z)/q.h.x,(dir.x*q.v.x+dir.y*q.v.y+dir.z*q.v.z)/q.h.y,(dir.x*q.w.x+dir.y*q.w.y+dir.z*q.w.z)/q.h.z};
    Span8 s;const double* k=q.s;bool settled=true;
    switch(q.kind){
    case civ::Cylinder:{
        s.axis(p.y,d.y);const V8 A=d.x*d.x+d.z*d.z,B=d.x*p.x+d.z*p.z;const M8 thin=A<1e-28;Span8::outside(s.none,thin,p.x*p.x+p.z*p.z);
        const V8 mid=-B/A,ox=p.x+d.x*mid,oz=p.z+d.z*mid,left=1.-(ox*ox+oz*oz);s.none|=~thin&(left<=0.);const V8 half=__builtin_elementwise_sqrt((left>0.)?left/A:all8(0.)),a=mid-half,b=mid+half;s.a=(~thin&(a>s.a))?a:s.a;s.b=(~thin&(b<s.b))?b:s.b;break;}
    case civ::Loft:
        s.axis(p.y,d.y);
        for(int i:{-1,1}){s.plane({double(i),-k[2]-k[4]*i,0},k[0],p,d);s.plane({0,-k[3]-k[5]*i,double(i)},k[1],p,d);
            if(k[6]>0||k[7]!=0)for(int j:{-1,1})s.plane({double(i),-k[2]-k[3]+k[7]-k[4]*i-k[5]*j,double(j)},k[0]+k[1]-k[6],p,d);}
        break;
    case civ::Oval:settled=false;break;
    case civ::Curve:s.axis(p.y,d.y);settled=false;break;
    default:s.axis(p.x,d.x);s.axis(p.y,d.y);s.axis(p.z,d.z);settled=q.kind==civ::Box;
    }
    const M8 near=~s.none&(s.b>s.a)&(s.b>FROM)&(s.a<far);
    if(settled)return want&bits8(near&(s.a>FROM));
    unsigned maybe=want&bits8(near),r=0;for(;maybe;maybe&=maybe-1){const int i=__builtin_ctz(maybe);double t;P n;if(civ::meet(q,lane(o,i),{dir.x[i],dir.y[i],dir.z[i]},FROM,far[i],t,n))r|=1u<<i;}return r;
}
inline void step8(const Copy& e,Rays8& o,const Rays8& d,Rays8& to){const V8 rx=o.x-e.at.x,ry=o.y-e.at.y,rz=o.z-e.at.z;o.x=(rx*e.u.x+ry*e.u.y+rz*e.u.z)/e.sx;o.y=(rx*e.v.x+ry*e.v.y+rz*e.v.z)/e.sy;o.z=(rx*e.w.x+ry*e.w.y+rz*e.w.z)/e.sz;P none{0,0,0};step8(e,none,d,to);}
template<class T>inline unsigned hits8(const Body& b,T o,const Rays8& dir,const V8& far,unsigned want){Rays8 d=dir;for(int i=0;i<b.deep;++i)step8(*b.by[i],o,d,d);return hits8(*b.what,o,d,far,want);}
// Up to eight single rays (one lamp, eight pixels) down the tree together. The box test is the one of Cone::walk with a radius of 0, for each ray.
struct Many {const Forest& f;V8 far;unsigned shut=0;bool deeper=false;Body last;const Copy* by[DEEP];
    static V8 lo8(const V8& a,const V8& b){return (b<a)?b:a;}static V8 hi8(const V8& a,const V8& b){return (a<b)?b:a;}
    static V8 inv8(const V8& e){const M8 small=(e<1e-14)&(e>-1e-14);return 1./(small?all8(1e-14):e);}
    void walk(int which,const Rays8& o,const Rays8& d,unsigned want,int deep){
        const Part& q=f.part[size_t(which)];if(q.node.empty())return;const Part& own=f.bodies(which);const V8 ix=inv8(d.x),iy=inv8(d.y),iz=inv8(d.z);int st[64],n=0;st[n++]=0;
        while(n){
            const auto& c=q.node[size_t(st[--n])];const V8 ax=(double(c.lo[0])-o.x)*ix,bx=(double(c.hi[0])-o.x)*ix,ay=(double(c.lo[1])-o.y)*iy,by_=(double(c.hi[1])-o.y)*iy,az=(double(c.lo[2])-o.z)*iz,bz=(double(c.hi[2])-o.z)*iz;
            const V8 in=hi8(hi8(lo8(ax,bx),lo8(ay,by_)),hi8(lo8(az,bz),all8(0.))),out=lo8(lo8(hi8(ax,bx),hi8(ay,by_)),lo8(hi8(az,bz),far));const unsigned here=want&~shut&~bits8(in>out);
            if(!here)continue;
            if(c.b>=0){st[n++]=c.b;st[n++]=c.a;continue;}
            for(int i=c.a;i<c.a-c.b;++i){
                const int k=q.order[size_t(i)];const unsigned ask=here&~shut;if(!ask)break;
                if(k>=0){const Solid& s=own.solid[size_t(k)];const unsigned hit=hits8(s,o,d,far,ask);if(hit){shut|=hit;last.what=&s;last.deep=deep;for(int j=0;j<deep;++j)last.by[j]=by[j];}}
                else{if(deep>=DEEP){deeper=true;continue;}const Copy& e=own.copy[size_t(-1-k)];Rays8 a=o,w;step8(e,a,d,w);by[deep]=&e;walk(e.part,a,w,ask,deep+1);}
            }
            if(!(want&~shut))return;
        }
    }
    explicit Many(const Forest& f_):f(f_){}
};
// The cone of seven rays from one point, side by side: Cone::walk with one body test for all of them.
struct Disc {const Forest& f;double far0;V8 far;unsigned want,shut;bool over=false,deeper=false;int count=0;Body* found;Body last;const Copy* by[DEEP];
    bool walk(int which,P o,const Rays8& d,double r,int deep){
        const Part& q=f.part[size_t(which)];if(q.node.empty())return false;const Part& own=f.bodies(which);const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x[0]),iy=inv(d.y[0]),iz=inv(d.z[0]);int st[64],n=0;st[n++]=0;
        while(n){
            const auto& c=q.node[size_t(st[--n])];const double ax=(c.lo[0]-r-o.x)*ix,bx=(c.hi[0]+r-o.x)*ix,ay=(c.lo[1]-r-o.y)*iy,by_=(c.hi[1]+r-o.y)*iy,az=(c.lo[2]-r-o.z)*iz,bz=(c.hi[2]+r-o.z)*iz;
            if(std::max({std::min(ax,bx),std::min(ay,by_),std::min(az,bz),0.})>std::min({std::max(ax,bx),std::max(ay,by_),std::max(az,bz),far0}))continue;
            if(c.b>=0){st[n++]=c.b;st[n++]=c.a;continue;}
            for(int i=c.a;i<c.a-c.b;++i){
                const int k=q.order[size_t(i)];
                if(k>=0){
                    const Solid& s=own.solid[size_t(k)];const unsigned hit=hits8(s,o,d,far,want&~shut);shut|=hit;
                    if(hit||!over){Body b;b.what=&s;b.deep=deep;for(int j=0;j<deep;++j)b.by[j]=by[j];if(hit)last=b;if(count<MOST)found[count++]=b;else over=true;}
                    if(shut==want)return true;
                }else{
                    if(deep>=DEEP){over=true;deeper=true;continue;}
                    const Copy& e=own.copy[size_t(-1-k)];P a=o;Rays8 w;step8(e,a,d,w);by[deep]=&e;if(walk(e.part,a,w,r/std::min({e.sx,e.sy,e.sz}),deep+1))return true;
                }
            }
        }
        return false;
    }
};
// The disc of a sun, or of its image in a mirror, from one point: up to eight rays that spread by `spread` a metre round ray 0. Hundreds of metres long, so at every box the bundle is as wide as it is there.
struct Beam {const Forest& f;double far0,spread;V8 far;unsigned want,shut;int most;Body* found;int count=0;bool over=false,deeper=false;Body last;const Copy* by[DEEP];
    bool walk(int which,P o,const Rays8& d,double k,int deep){
        const Part& q=f.part[size_t(which)];if(q.node.empty())return false;const Part& own=f.bodies(which);const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const P m0{d.x[0],d.y[0],d.z[0]};const double ix=inv(m0.x),iy=inv(m0.y),iz=inv(m0.z),dd=m0.dot(m0),id=1/std::sqrt(dd);int st[64],n=0;st[n++]=0;
        while(n){
            const auto& c=q.node[size_t(st[--n])];const P m{(c.lo[0]+c.hi[0])*.5-o.x,(c.lo[1]+c.hi[1])*.5-o.y,(c.lo[2]+c.hi[2])*.5-o.z},e{(c.hi[0]-c.lo[0])*.5,(c.hi[1]-c.lo[1])*.5,(c.hi[2]-c.lo[2])*.5};
            const double end=std::min(far0,m.dot(m0)/dd+e.size()*id);if(end<0)continue;const double r=spread*k*end*1.02,ax=(m.x-e.x-r)*ix,bx=(m.x+e.x+r)*ix,ay=(m.y-e.y-r)*iy,by_=(m.y+e.y+r)*iy,az=(m.z-e.z-r)*iz,bz=(m.z+e.z+r)*iz;
            if(std::max({std::min(ax,bx),std::min(ay,by_),std::min(az,bz),0.})>std::min({std::max(ax,bx),std::max(ay,by_),std::max(az,bz),far0}))continue;
            if(c.b>=0){st[n++]=c.b;st[n++]=c.a;continue;}
            for(int i=c.a;i<c.a-c.b;++i){
                const int g=q.order[size_t(i)];
                if(g>=0){
                    const Solid& s=own.solid[size_t(g)];const unsigned hit=hits8(s,o,d,far,want&~shut);shut|=hit;const auto put=[&](Body& b){b.what=&s;b.deep=deep;for(int j=0;j<deep;++j)b.by[j]=by[j];};if(hit)put(last);
                    if(shut==want)return true;if(count<most)put(found[count++]);else over=true;
                }else{
                    if(deep>=DEEP){deeper=true;return true;}
                    const Copy& e_=own.copy[size_t(-1-g)];P a=o;Rays8 w;step8(e_,a,d,w);by[deep]=&e_;if(walk(e_.part,a,w,k/std::min({e_.sx,e_.sy,e_.sz}),deep+1))return true;
                }
            }
        }
        return false;
    }
};
// What civ-city.cpp calls, by pointer.
// The moving forms which each of eight rays meets with its box (Crowd::walk and Posed::near, side by side): one way down the tree instead of eight. In the order of Crowd::walk. -1: more than `most`.
inline void aside(M8& none,const M8& flat,double p,double lo,double hi){if(p<lo||p>hi)none|=flat;}inline void aside(M8& none,const M8& flat,const V8& p,double lo,double hi){none|=flat&((p<lo)|(p>hi));}
inline V8 minus(const V8& a,double b){return a-b;}inline double minus(double a,double b){return a-b;}
template<class Crowd,class T>inline int crowd8(const Crowd& c,const T& o,const Rays8& d,const V8& far,unsigned want,int* which,unsigned char* rays,int most){
    if(c.all.empty())return 0;const V8 ix=Many::inv8(d.x),iy=Many::inv8(d.y),iz=Many::inv8(d.z),from=all8(FROM);int st[64],n=0,found=0;st[n++]=0;
    while(n){
        const auto& q=c.node[size_t(st[--n])];const V8 ax=(q.lo.x-o.x)*ix,bx=(q.hi.x-o.x)*ix,ay=(q.lo.y-o.y)*iy,by_=(q.hi.y-o.y)*iy,az=(q.lo.z-o.z)*iz,bz=(q.hi.z-o.z)*iz;
        const V8 in=Many::hi8(Many::hi8(Many::lo8(ax,bx),Many::lo8(ay,by_)),Many::hi8(Many::lo8(az,bz),from)),out=Many::lo8(Many::lo8(Many::hi8(ax,bx),Many::hi8(ay,by_)),Many::lo8(Many::hi8(az,bz),far));const unsigned here=want&~bits8(in>out);
        if(!here)continue;if(q.b>=0){st[n++]=q.a;st[n++]=q.b;continue;}
        for(int i=q.a;i<q.a-q.b;++i){
            const auto& e=c.all[size_t(i)];const auto rx=minus(o.x,e.at.x),ry=minus(o.y,e.at.y),rz=minus(o.z,e.at.z);const auto px=rx*e.c-rz*e.s,pz=rx*e.s+rz*e.c;const V8 dx=d.x*e.c-d.z*e.s,dz=d.x*e.s+d.z*e.c;V8 a=from,b=far;M8 none=M8{};
            const auto axis=[&](const auto& p,const V8& v,double lo,double hi)__attribute__((always_inline)){const M8 flat=(v<1e-12)&(v>-1e-12);const V8 s=(lo-p)/v,t=(hi-p)/v,l=Many::lo8(s,t),h=Many::hi8(s,t);a=(~flat&(l>a))?l:a;b=(~flat&(h<b))?h:b;aside(none,flat,p,lo,hi);};
            axis(px,dx,e.form->lo.x,e.form->hi.x);axis(ry,d.y,e.form->lo.y,e.form->hi.y);axis(pz,dz,e.form->lo.z,e.form->hi.z);
            const unsigned ask=here&bits8(~none&(a<=b));if(!ask)continue;if(found==most)return -1;which[found]=i;rays[found++]=(unsigned char)ask;
        }
    }
    return found;
}
struct Doors {
    // note: what hid a ray last, asked first and brought up to date. found: every body in the bundle, for more rays inside it; only complete when a ray is free and neither over nor deeper is set.
    static unsigned beam(const Forest& f,int root,const P& o,const Rays8& d,double far,double spread,unsigned want,Body& note,Body* found,int most,int& count,bool& over,bool& deeper){
        const V8 l=all8(far);unsigned shut=note.what?hits8(note,o,d,l,want):0;count=0;over=deeper=false;if(shut==want)return shut;
        Beam c{f,far,spread,l,want,shut,most,found};c.walk(root,o,d,1,0);if(c.last.what)note=c.last;count=c.count;over=c.over;deeper=c.deeper;return c.shut;}
    static void disc(const Forest& f,int root,const P& o,const Rays8& d,const V8& far,double r,Body& note,Body* found,int& count,unsigned& shut,bool& known,bool& over,bool& deeper){
        shut=note.what?hits8(note,o,d,far,127):0;known=shut==127;count=0;over=deeper=false;if(known)return;
        Disc c{f,far[0],far,127,shut};c.found=found;c.walk(root,o,d,r,0);if(c.last.what)note=c.last;shut=c.shut;count=c.count;over=c.over;deeper=c.deeper;}
    static unsigned edge(const Body* found,int count,const P& o,const Rays8& d,const V8& far){unsigned s=0;for(int k=0;k<count&&s!=255;++k)s|=hits8(found[k],o,d,far,255&~s);return s;}
    static unsigned many(const Forest& f,int root,const Rays8& o,const Rays8& d,const V8& far,unsigned want,Body& note,bool& deeper){
        unsigned shut=note.what?hits8(note,o,d,far,want):0;deeper=false;if(shut==want)return shut;Many m(f);m.far=far;m.shut=shut;m.walk(root,o,d,want,0);if(m.last.what)note=m.last;deeper=m.deeper;return m.shut;}
};
