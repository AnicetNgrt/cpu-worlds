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
// A shell for the rays in maybe, whose boxes are hit already: outer ellipsoid less an inner one, as civ::meet does it: in at the front, and if that lies in the hollow, on at the hollow's far side. By itself, so that the test of the other kinds stays short.
template<class T>__attribute__((noinline)) unsigned shell8(const double* k,const T& p,const Rays8& d,Span8 s,const V8& far,unsigned maybe){
    const auto ball=[&](double mid_,double rx,double ry,double rz,M8& has,V8& a,V8& b)__attribute__((always_inline)){const double x=rx>0?1/(rx*rx):0,y=ry>0?1/(ry*ry):0,z=rz>0?1/(rz*rz):0;const auto ey=p.y-mid_;
        const V8 A=d.x*d.x*x+d.y*d.y*y+d.z*d.z*z,B=d.x*p.x*x+d.y*ey*y+d.z*p.z*z;const M8 thin=A<1e-28;M8 out=M8{};Span8::outside(out,thin,p.x*p.x*x+ey*ey*y+p.z*p.z*z);
        const V8 m=-B/A,ox=p.x+d.x*m,oy=ey+d.y*m,oz=p.z+d.z*m,left=1.-(ox*ox*x+oy*oy*y+oz*oz*z);out|=~thin&(left<=0.);const V8 half=__builtin_elementwise_sqrt((left>0.)?left/A:all8(0.));a=thin?all8(-1e30):m-half;b=thin?all8(1e30):m+half;has=~out;};
    M8 has;V8 a,b;if(k[5]>0){ball(k[4],k[5],k[6],k[7],has,a,b);s.none|=~has;s.a=(a>s.a)?a:s.a;s.b=(b<s.b)?b:s.b;}
    const M8 there=~s.none&(s.b>s.a)&(s.b>FROM)&(s.a<far);maybe&=bits8(there);if(!maybe)return 0;
    M8 open=s.a>FROM;V8 at=open?s.a:all8(FROM);ball(k[0],k[1],k[2],k[3],has,a,b);const M8 on=has&(a<=at+1e-9)&(b>at+1e-9);at=on?b:at;open|=on;
    return maybe&bits8(open&(at>FROM)&(at<far)&(at<s.b));
}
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
    case civ::Oval:{if(!formOn()){settled=false;break;}         // as Quad({0,0,0},{1,1,1}).span()
        const V8 A=d.x*d.x+d.y*d.y+d.z*d.z,B=d.x*p.x+d.y*p.y+d.z*p.z;const M8 thin=A<1e-28;Span8::outside(s.none,thin,p.x*p.x+p.y*p.y+p.z*p.z);
        const V8 mid=-B/A,ox=p.x+d.x*mid,oy=p.y+d.y*mid,oz=p.z+d.z*mid,left=1.-(ox*ox+oy*oy+oz*oz);s.none|=~thin&(left<=0.);const V8 half=__builtin_elementwise_sqrt((left>0.)?left/A:all8(0.)),a=mid-half,b=mid+half;s.a=(~thin&(a>s.a))?a:s.a;s.b=(~thin&(b<s.b))?b:s.b;break;}
    case civ::Curve:s.axis(p.y,d.y);settled=false;break;
    default:s.axis(p.x,d.x);s.axis(p.y,d.y);s.axis(p.z,d.z);settled=q.kind==civ::Box;
    }
    const M8 near=~s.none&(s.b>s.a)&(s.b>FROM)&(s.a<far);
    if(settled)return want&bits8(near&(s.a>FROM));
    unsigned maybe=want&bits8(near),r=0;if(q.kind==civ::Shell&&maybe&&shellOn())return shell8(k,p,d,s,far,maybe);for(;maybe;maybe&=maybe-1){const int i=__builtin_ctz(maybe);double t;P n;if(civ::meet(q,lane(o,i),{dir.x[i],dir.y[i],dir.z[i]},FROM,far[i],t,n))r|=1u<<i;}return r;
}
inline void step8(const Copy& e,Rays8& o,const Rays8& d,Rays8& to){const V8 rx=o.x-e.at.x,ry=o.y-e.at.y,rz=o.z-e.at.z;o.x=(rx*e.u.x+ry*e.u.y+rz*e.u.z)/e.sx;o.y=(rx*e.v.x+ry*e.v.y+rz*e.v.z)/e.sy;o.z=(rx*e.w.x+ry*e.w.y+rz*e.w.z)/e.sz;P none{0,0,0};step8(e,none,d,to);}
template<class T>inline unsigned hits8(const Body& b,T o,const Rays8& dir,const V8& far,unsigned want){Rays8 d=dir;for(int i=0;i<b.deep;++i)step8(*b.by[i],o,d,d);return hits8(*b.what,o,d,far,want);}
// Up to eight single rays (one lamp, eight pixels) down the tree together. The box test is the one of Cone::walk with a radius of 0, for each ray.
inline double lane3(const V8& a,int i){return a[i];}inline double lane3(double a,int){return a;}
constexpr int eachMode(){return 1;}
// Down the tree of eight with rays that go different ways: each asks all eight children for itself, and only the rays that touch one go on into it.
struct Each {
    const Part& q;float far[8];alignas(32) unsigned char room[8*sizeof(civ::Eight)];const Part::Wide* node=nullptr;int slot=0,n=0;unsigned rays=0;struct Wait{int i;unsigned m;} st[256];
    const civ::Eight& ray(int i)const{return *reinterpret_cast<const civ::Eight*>(room+size_t(i)*sizeof(civ::Eight));}
    void open(int i,unsigned m){const Part::Wide& w=q.wide[size_t(i)];unsigned got[8]{};for(;m;m&=m-1){const int r=__builtin_ctz(m);for(unsigned in=ray(r).ask(w,0.f,far[r]);in;in&=in-1)got[__builtin_ctz(in)]|=1u<<r;}
        for(int k=7;k>=0;--k)if(got[k])st[n++]={w.child[k]>=0?w.child[k]:~(i*8+k),got[k]};}
    template<class O>Each(const Part& q_,const O& o,const Rays8& d,const V8& to,unsigned want):q(q_){for(unsigned m=want;m;m&=m-1){const int i=__builtin_ctz(m);new(static_cast<void*>(room+size_t(i)*sizeof(civ::Eight))) civ::Eight(P{lane3(o.x,i),lane3(o.y,i),lane3(o.z,i)},P{d.x[i],d.y[i],d.z[i]});far[i]=civ::Eight::high(to[i]);}open(0,want);}
    bool next(int& a,int& end,unsigned shut){while(n){const Wait w=st[--n];const unsigned m=w.m&~shut;if(!m)continue;if(w.i<0){node=&q.wide[size_t((~w.i)>>3)];slot=(~w.i)&7;rays=m;const int is=~node->child[slot];a=is>>2;end=a+(is&3)+1;return true;}open(w.i,m);}return false;}
};
struct Same:civ::Down<civ::Bundle> {unsigned rays=255;Same(const Part& q_,const civ::Bundle& e_,double most):civ::Down<civ::Bundle>(q_,e_,0,most){}bool next(int& a,int& end,unsigned){return civ::Down<civ::Bundle>::next(a,end);}};
struct Many {const Forest& f;V8 far;unsigned shut=0;bool deeper=false;Body last;const Copy* by[DEEP];
    static V8 lo8(const V8& a,const V8& b){return (b<a)?b:a;}static V8 hi8(const V8& a,const V8& b){return (a<b)?b:a;}
    static V8 inv8(const V8& e){const M8 small=(e<1e-14)&(e>-1e-14);return 1./(small?all8(1e-14):e);}
    void walk(int which,const Rays8& o,const Rays8& d,unsigned want,int deep){
        const Part& q=f.part[size_t(which)];
        if(!q.wide.empty()&&civ::eightPart(1)){
            // One test per node for the whole bundle, each ray for itself only at the leaf: there with the very box and arithmetic of the tree of two.
            const V8 wx=inv8(d.x),wy=inv8(d.y),wz=inv8(d.z);double o0[3],o1[3],i0[3],i1[3],most=0;for(int k=0;k<3;++k)o0[k]=i0[k]=1e300,o1[k]=i1[k]=-1e300;
            for(unsigned m=want&~shut;m;m&=m-1){const int i=__builtin_ctz(m);const double p[3]={lane3(o.x,i),lane3(o.y,i),lane3(o.z,i)},s[3]={wx[i],wy[i],wz[i]};for(int k=0;k<3;++k)o0[k]=std::min(o0[k],p[k]),o1[k]=std::max(o1[k],p[k]),i0[k]=std::min(i0[k],s[k]),i1[k]=std::max(i1[k],s[k]);most=std::max(most,double(far[i]));}
            const auto leaves=[&](auto& to_)->void{int a_,end_;
            while(to_.next(a_,end_,shut)){
                if(!(want&~shut))return;unsigned here=want&~shut&to_.rays;if(!here)continue;
                {Forest::Tight c;Forest::tight(q,*to_.node,to_.slot,c);const V8 ax=(double(c.lo[0])-o.x)*wx,bx=(double(c.hi[0])-o.x)*wx,ay=(double(c.lo[1])-o.y)*wy,by_=(double(c.hi[1])-o.y)*wy,az=(double(c.lo[2])-o.z)*wz,bz=(double(c.hi[2])-o.z)*wz;
                const V8 in=hi8(hi8(lo8(ax,bx),lo8(ay,by_)),hi8(lo8(az,bz),all8(0.))),out=lo8(lo8(hi8(ax,bx),hi8(ay,by_)),lo8(hi8(az,bz),far));here&=~bits8(in>out);if(!here)continue;}
            for(int i=a_;i<end_;++i){
                const int k=q.order[size_t(i)];const unsigned ask=here&~shut;if(!ask)break;
                if(k>=0){const Solid& s=q.solid[size_t(k)];const unsigned hit=hits8(s,o,d,far,ask);if(hit){shut|=hit;last.what=&s;last.deep=deep;for(int j=0;j<deep;++j)last.by[j]=by[j];}}
                else{if(deep>=DEEP){deeper=true;continue;}const Copy& e=q.copy[size_t(-1-k)];Rays8 a=o,w;step8(e,a,d,w);by[deep]=&e;walk(e.part,a,w,ask,deep+1);}
            }
                if(!(want&~shut))return;
            }};
            const bool spread=(i0[0]<0&&i1[0]>0)||(i0[1]<0&&i1[1]>0)||(i0[2]<0&&i1[2]>0);
            if(eachMode()==2||(eachMode()==1&&spread)){Each to_(q,o,d,far,want&~shut);leaves(to_);}
            else{const civ::Bundle e_(o0,o1,i0,i1);Same to_(q,e_,most);leaves(to_);}
            return;
        }
        if(q.two.empty())return;const V8 ix=inv8(d.x),iy=inv8(d.y),iz=inv8(d.z);int st[64],n=0;st[n++]=0;
        while(n){
            const auto& c=q.two[size_t(st[--n])];const V8 ax=(double(c.lo[0])-o.x)*ix,bx=(double(c.hi[0])-o.x)*ix,ay=(double(c.lo[1])-o.y)*iy,by_=(double(c.hi[1])-o.y)*iy,az=(double(c.lo[2])-o.z)*iz,bz=(double(c.hi[2])-o.z)*iz;
            const V8 in=hi8(hi8(lo8(ax,bx),lo8(ay,by_)),hi8(lo8(az,bz),all8(0.))),out=lo8(lo8(hi8(ax,bx),hi8(ay,by_)),lo8(hi8(az,bz),far));const unsigned here=want&~shut&~bits8(in>out);
            if(!here)continue;
            if(c.b>=0){st[n++]=c.b;st[n++]=c.a;continue;}
            for(int i=c.a;i<c.a-c.b;++i){
                const int k=q.order[size_t(i)];const unsigned ask=here&~shut;if(!ask)break;
                if(k>=0){const Solid& s=q.solid[size_t(k)];const unsigned hit=hits8(s,o,d,far,ask);if(hit){shut|=hit;last.what=&s;last.deep=deep;for(int j=0;j<deep;++j)last.by[j]=by[j];}}
                else{if(deep>=DEEP){deeper=true;continue;}const Copy& e=q.copy[size_t(-1-k)];Rays8 a=o,w;step8(e,a,d,w);by[deep]=&e;walk(e.part,a,w,ask,deep+1);}
            }
            if(!(want&~shut))return;
        }
    }
    explicit Many(const Forest& f_):f(f_){}
};
// The cone of seven rays from one point, side by side: Cone::walk with one body test for all of them.
struct Disc {const Forest& f;double far0;V8 far;unsigned want,shut;bool over=false,deeper=false;int count=0;Body* found;Body last;const Copy* by[DEEP];
    bool walk(int which,P o,const Rays8& d,double r,int deep){
        const Part& q=f.part[size_t(which)];
        if(!q.wide.empty()&&civ::eightPart(2)){const P d0{d.x[0],d.y[0],d.z[0]};const civ::Eight e_(o,d0,r);const Forest::Slope s_(d0);civ::Down<> to_(q,e_,0,far0);int a_,end_;while(to_.next(a_,end_)){if(!Forest::passes(*to_.node,to_.slot,o,s_,r,0,far0))continue;
            for(int i=a_;i<end_;++i){
                const int k=q.order[size_t(i)];
                if(k>=0){
                    const Solid& s=q.solid[size_t(k)];const unsigned hit=hits8(s,o,d,far,want&~shut);shut|=hit;
                    if(hit||!over){Body b;b.what=&s;b.deep=deep;for(int j=0;j<deep;++j)b.by[j]=by[j];if(hit)last=b;if(count<MOST)found[count++]=b;else over=true;}
                    if(shut==want)return true;
                }else{
                    if(deep>=DEEP){over=true;deeper=true;continue;}
                    const Copy& e=q.copy[size_t(-1-k)];P a=o;Rays8 w;step8(e,a,d,w);by[deep]=&e;if(walk(e.part,a,w,r/std::min({e.sx,e.sy,e.sz}),deep+1))return true;
                }
            }
        }return false;}
        if(q.two.empty())return false;const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const double ix=inv(d.x[0]),iy=inv(d.y[0]),iz=inv(d.z[0]);int st[64],n=0;st[n++]=0;
        while(n){
            const auto& c=q.two[size_t(st[--n])];const double ax=(c.lo[0]-r-o.x)*ix,bx=(c.hi[0]+r-o.x)*ix,ay=(c.lo[1]-r-o.y)*iy,by_=(c.hi[1]+r-o.y)*iy,az=(c.lo[2]-r-o.z)*iz,bz=(c.hi[2]+r-o.z)*iz;
            if(std::max({std::min(ax,bx),std::min(ay,by_),std::min(az,bz),0.})>std::min({std::max(ax,bx),std::max(ay,by_),std::max(az,bz),far0}))continue;
            if(c.b>=0){st[n++]=c.b;st[n++]=c.a;continue;}
            for(int i=c.a;i<c.a-c.b;++i){
                const int k=q.order[size_t(i)];
                if(k>=0){
                    const Solid& s=q.solid[size_t(k)];const unsigned hit=hits8(s,o,d,far,want&~shut);shut|=hit;
                    if(hit||!over){Body b;b.what=&s;b.deep=deep;for(int j=0;j<deep;++j)b.by[j]=by[j];if(hit)last=b;if(count<MOST)found[count++]=b;else over=true;}
                    if(shut==want)return true;
                }else{
                    if(deep>=DEEP){over=true;deeper=true;continue;}
                    const Copy& e=q.copy[size_t(-1-k)];P a=o;Rays8 w;step8(e,a,d,w);by[deep]=&e;if(walk(e.part,a,w,r/std::min({e.sx,e.sy,e.sz}),deep+1))return true;
                }
            }
        }
        return false;
    }
};
// The moving forms which each of eight rays meets with its box (Crowd::walk and Posed::near, side by side): one way down the tree instead of eight. In the order of Crowd::walk. -1: more than `most`.
inline void aside(M8& none,const M8& flat,double p,double lo,double hi){if(p<lo||p>hi)none|=flat;}inline void aside(M8& none,const M8& flat,const V8& p,double lo,double hi){none|=flat&((p<lo)|(p>hi));}
inline V8 minus(const V8& a,double b){return a-b;}inline double minus(double a,double b){return a-b;}
template<class Crowd,class T>inline int crowd8(const Crowd& c,const T& o,const Rays8& d,const V8& far,unsigned want,int* which,unsigned char* rays,int most){
    if(c.all.empty())return 0;const V8 ix=Many::inv8(d.x),iy=Many::inv8(d.y),iz=Many::inv8(d.z),from=all8(FROM);int st[64],n=0,found=0;if(beside(c,0))st[n++]=0;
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
    if(beside(c,0)<c.all.size()){unsigned ask=0;for(unsigned m=want;m;m&=m-1){const int j=__builtin_ctz(m);if(!afar(c,P{lane3(o.x,j),lane3(o.y,j),lane3(o.z,j)},far[j],0))ask|=1u<<j;}      // the forms beside the tree; rays with nothing of them within reach are done
        if(ask)for(size_t i=beside(c,0);i<c.all.size();++i){if(found==most)return -1;which[found]=int(i);rays[found++]=(unsigned char)ask;}}
    return found;
}
// The hull of two boxes, one round where rays start and one round where they end, against a box: is there a part 0..1 of the way at which the box between them touches it? Six straight lines A+D*part<=0. Too often yes, never wrongly no.
struct Hull {V8 a0,d,i;Hull(const P& ol,const P& oh,const P& el,const P& eh){a0=V8{ol.x,ol.y,ol.z,-oh.x,-oh.y,-oh.z,-1.,-1.};const V8 a1{el.x,el.y,el.z,-eh.x,-eh.y,-eh.z,-1.,-1.};d=a1-a0;const M8 flat=d==0.;i=-1./(flat?all8(1.):d);}
    bool meets(const P& lo,const P& hi)const{const V8 a=a0+V8{-hi.x,-hi.y,-hi.z,lo.x,lo.y,lo.z,0.,0.},b=a+d;const M8 out0=a>0.,out1=b>0.;if(bits8(out0&out1))return false;const V8 at=a*i;return __builtin_reduce_max(out0?at:all8(0.))<=__builtin_reduce_min(out1?at:all8(1.))+1e-6;}};
template<class Crowd>inline int corridor(const Crowd& c,const P& ol,const P& oh,const P& el,const P& eh,int* list,int most){
    if(c.all.empty())return 0;const Hull way(ol,oh,el,eh);const P om=(ol+oh)*.5,oe=(oh-ol)*.5,em=(el+eh)*.5,ee=(eh-el)*.5;int st[64],n=0,found=0;if(beside(c,0))st[n++]=0;
    while(n){
        const auto& q=c.node[size_t(st[--n])];if(!way.meets(q.lo,q.hi))continue;if(q.b>=0){st[n++]=q.a;st[n++]=q.b;continue;}
        for(int i=q.a;i<q.a-q.b;++i){const auto& e=c.all[size_t(i)];const double C=std::abs(e.c),S=std::abs(e.s);const P a=e.into(om-e.at),b=e.into(em-e.at),x{oe.x*C+oe.z*S,oe.y,oe.x*S+oe.z*C},y{ee.x*C+ee.z*S,ee.y,ee.x*S+ee.z*C};
            if(!Hull(a-x,a+x,b-y,b+y).meets(e.form->lo,e.form->hi))continue;if(found==most)return -1;list[found++]=i;}
    }
    return found;
}
template<class Crowd>inline int crowdOf(const Crowd& c,const int* list,int count,const Rays8& o,const Rays8& d,const V8& far,unsigned want,int* which,unsigned char* rays,int most){
    const V8 from=all8(FROM);const unsigned here=want;int found=0;
        for(int k_=0;k_<count;++k_){const int i=list[k_];
            const auto& e=c.all[size_t(i)];const auto rx=minus(o.x,e.at.x),ry=minus(o.y,e.at.y),rz=minus(o.z,e.at.z);const auto px=rx*e.c-rz*e.s,pz=rx*e.s+rz*e.c;const V8 dx=d.x*e.c-d.z*e.s,dz=d.x*e.s+d.z*e.c;V8 a=from,b=far;M8 none=M8{};
            const auto axis=[&](const auto& p,const V8& v,double lo,double hi)__attribute__((always_inline)){const M8 flat=(v<1e-12)&(v>-1e-12);const V8 s=(lo-p)/v,t=(hi-p)/v,l=Many::lo8(s,t),h=Many::hi8(s,t);a=(~flat&(l>a))?l:a;b=(~flat&(h<b))?h:b;aside(none,flat,p,lo,hi);};
            axis(px,dx,e.form->lo.x,e.form->hi.x);axis(ry,d.y,e.form->lo.y,e.form->hi.y);axis(pz,dz,e.form->lo.z,e.form->hi.z);
            const unsigned ask=here&bits8(~none&(a<=b));if(!ask)continue;if(found==most)return -1;which[found]=i;rays[found++]=(unsigned char)ask;
        }
    if(beside(c,0)<c.all.size()){unsigned ask=0;for(unsigned m=want;m;m&=m-1){const int j=__builtin_ctz(m);if(!afar(c,P{lane3(o.x,j),lane3(o.y,j),lane3(o.z,j)},far[j],0))ask|=1u<<j;}      // the forms beside the tree; rays with nothing of them within reach are done
        if(ask)for(size_t i=beside(c,0);i<c.all.size();++i){if(found==most)return -1;which[found]=int(i);rays[found++]=(unsigned char)ask;}}
    return found;
}
// civ::Tree::trace(..., any=true) for eight rays: which of them meet some solid. The boxes only save work, the answer is that of hits8.
inline unsigned tree8(const civ::Tree& t,const Rays8& o,const Rays8& d,const V8& far,unsigned want){
    const auto& node=t.nodes();if(node.empty())return 0;const V8 ix=Many::inv8(d.x),iy=Many::inv8(d.y),iz=Many::inv8(d.z),from=all8(FROM);unsigned shut=0;int st[64],n=0;st[n++]=0;
    while(n){
        const auto& q=node[size_t(st[--n])];const V8 ax=(double(q.lo[0])-o.x)*ix,bx=(double(q.hi[0])-o.x)*ix,ay=(double(q.lo[1])-o.y)*iy,by_=(double(q.hi[1])-o.y)*iy,az=(double(q.lo[2])-o.z)*iz,bz=(double(q.hi[2])-o.z)*iz;
        const V8 in=Many::hi8(Many::hi8(Many::lo8(ax,bx),Many::lo8(ay,by_)),Many::hi8(Many::lo8(az,bz),from)),out=Many::lo8(Many::lo8(Many::hi8(ax,bx),Many::hi8(ay,by_)),Many::lo8(Many::hi8(az,bz),far));const unsigned here=want&~shut&~bits8(in>out);
        if(!here)continue;
        if(q.b<0){for(int i=q.a;i<q.a-q.b;++i){const unsigned ask=here&~shut;if(!ask)break;shut|=hits8(t.all[size_t(t.sorted()[size_t(i)])],o,d,far,ask);}if(!(want&~shut))return shut;}
        else{st[n++]=q.a;st[n++]=q.b;}
    }
    return shut;
}
// What civ-city.cpp calls, by pointer.
struct Doors {
    static unsigned some(const Solid* const* q,int n,const P& o,const Rays8& d,const V8& far,unsigned want){unsigned s=0;for(int k=0;k<n&&(want&~s);++k)s|=hits8(*q[k],o,d,far,want&~s);return s;}
    static unsigned tree(const civ::Tree& t,const Rays8& o,const Rays8& d,const V8& far,unsigned want){return tree8(t,o,d,far,want);}
    static void disc(const Forest& f,int root,const P& o,const Rays8& d,const V8& far,double r,Body& note,Body* found,int& count,unsigned& shut,bool& known,bool& over,bool& deeper){
        shut=note.what?hits8(note,o,d,far,127):0;known=shut==127;count=0;over=deeper=false;if(known)return;
        Disc c{f,far[0],far,127,shut};c.found=found;c.walk(root,o,d,r,0);if(c.last.what)note=c.last;shut=c.shut;count=c.count;over=c.over;deeper=c.deeper;}
    static unsigned edge(const Body* found,int count,const P& o,const Rays8& d,const V8& far){unsigned s=0;for(int k=0;k<count&&s!=255;++k)s|=hits8(found[k],o,d,far,255&~s);return s;}
    static unsigned many(const Forest& f,int root,const Rays8& o,const Rays8& d,const V8& far,unsigned want,Body& note,bool& deeper){
        unsigned shut=note.what?hits8(note,o,d,far,want):0;deeper=false;if(shut==want)return shut;Many m(f);m.far=far;m.shut=shut;m.walk(root,o,d,want,0);if(m.last.what)note=m.last;deeper=m.deeper;return m.shut;}
};
