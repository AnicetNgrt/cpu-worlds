#pragma once
// The standing blocks of layer 10. Rock comes apart along joints: three
// pairs of parallel faces, two broken corners and a top split along a
// tilted plane, worn round at the edges. Up to three pieces of the same
// joints lie at the foot. The body is a solid in the 7.53 m cell and
// the ground cuts it anywhere, so some are low slabs, some stand, and
// most are partly sunk.
//
// Nothing crosses a cell face: the main radius is at most 2.45 m and its
// centre at most .17*7.53 m from the middle, 3.73 of 3.765 m; the
// pieces are held inside by their own radius. The top is at most
// .99*1.16 = 1.15 m, below the 1.18 m of the layer.
//
// Every number is an exact fraction of 1024 from the hash of the cell, so
// the walking ground (double) and the picture (float) draw the same.
namespace boulder {
constexpr float cell=7.53f,tall=1.18f;
template<class T> struct Word;
template<> struct Word<double>{using type=uint32_t;};
template<> struct Word<F>{using type=I;};
inline uint32_t stir(uint32_t v){v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;return v^(v>>16);}
inline uint32_t step(uint32_t s,uint32_t n){return stir(s+n*0x9e3779b9u);}
inline I step(I s,uint32_t n){return ::peri::hash(addi(s,ivec(int32_t(n*0x9e3779b9u))));}
inline double part(uint32_t h,int n){return double((h>>n)&1023u)*(1./1024.);}
inline F part(I h,int n){return toF(_mm512_and_si512(shr(h,n),ivec(1023)))*(1.f/1024.f);}
inline double unit(double x){return x<0.?0.:x>1.?1.:x;}
inline F unit(F x){return sat(x);}
inline double root(double x){return std::sqrt(x);}
inline F root(F x){return sqrtF(x);}
inline double size(double x){return std::abs(x);}
inline F size(F x){return absF(x);}
inline double pick(bool m,double a,double b){return m?a:b;}
inline F pick(Mask m,F a,F b){return sel(m,a,b);}
inline bool some(bool m){return m;}
inline bool some(Mask m){return any(m);}
template<class T> struct Part {T h,x,y,z;};
// The lower of two faces with a worn edge, k metres wide.
template<bool slope,class T> inline void under(Part<T>& s,T v,T x,T y,T z,float k){
    const T t=unit(T(.5f)+(s.h-v)*(.5f/k));
    s.h=s.h+(v-s.h)*t-t*(T(1.f)-t)*k;
    if constexpr(slope){s.x=s.x+(x-s.x)*t;s.y=s.y+(y-s.y)*t;s.z=s.z+(z-s.z)*t;}
}
// One piece: x,y,z in metres from its middle.
template<bool slope,class T> inline Part<T> piece(const T (&m)[3][3],T x,T y,T z,T r,T g,T steep,
        const T (&d)[3],const T (&o)[3],const T (&w)[3],float wear,float inset,float lift){
    const T lean=g*(T(1.f)/r)*(.42f*1.1547f);
    Part<T> s{g*.74f+lean*(w[0]*x+w[1]*y+w[2]*z)+T(lift),lean*w[0],lean*w[1],lean*w[2]};
    for(int k=0;k<3;k++){
        const T q=m[k][0]*x+m[k][1]*y+m[k][2]*z+o[k];
        // No two opposite sides have the same slope. One of the six lies
        // back like a ramp, and there the snow stays (lift) and does not slide.
        const T p=w[k]+T(.5f),next=w[(k+1)%3]+T(.5f);
        const T here=k==0?steep:k==1?steep*(T(.50f)+w[1]*.30f+T(.15f)):steep*.92f;
        const T back=k==0?steep*(T(.38f)+next*next*.42f):k==1?steep*.96f:steep*(T(.55f)+p*.25f);
        const T one=here*(d[k]-T(inset)+q),other=back*(d[k]-T(k?inset:inset-lift)-q);
        const T fall=pick(one<other,here,T(0.f)-back);
        under<slope>(s,pick(one<other,one,other),fall*m[k][0],fall*m[k][1],fall*m[k][2],wear);
    }
    return s;
}
template<bool slope,class T> inline void rounded(Part<T>& s,T x,T y,T z,T r,T steep,float wear,float inset){
    const T far=root(x*x+y*y+z*z+T(1.e-6f)),fall=(T(0.f)-steep)*(T(1.f)/far);
    under<slope>(s,steep*(r-T(inset)-far),fall*x,fall*y,fall*z,wear);
}
// Height in metres over the ground, below 0 beside the blocks. a,b,c: the
// first three corners of the cell; u,v,w: the place in it, 0 to 1. The snow
// on top is the same body with wide wear, drawn in from the edges, lifted.
template<bool slope,class T> inline Part<T> raised(typename Word<T>::type seed,T a,T b,T c,T u,T v,T w,
        float wear,float inset,float lift){
    const T mx=a*.17f*cell,my=b*.17f*cell,mz=c*.17f*cell;
    const T x=(u-T(.5f))*cell-mx,y=(v-T(.5f))*cell-my,z=(w-T(.5f))*cell-mz;
    const auto h0=step(seed,11u);
    const T big=part(h0,22),r=T(1.10f)+big*big*1.35f;
    Part<T> none{T(-9.f),T(0.f),T(0.f),T(0.f)};
    // The farthest piece ends 1.84 radii from the middle.
    if(!some(x*x+y*y+z*z<r*r*3.3856f))return none;
    const T steep=T(1.7f)+part(h0,2);
    // No block is taller than half its width: with the tilt of its top it
    // reaches .53 of its radius, and its faces stand 1.3 to 1.8 radii apart.
    const T most=r*.46f,want=(T(.24f)+part(h0,12)*.76f)*.99f,g=pick(want<most,want,most);
    const auto h1=step(seed,12u),h2=step(seed,13u),h3=step(seed,14u),h4=step(seed,15u),h5=step(seed,16u),h6=step(seed,17u),h7=step(seed,18u);
    auto both=[](T p){return p*2.f-T(1.f);};
    const T one(1.f);
    const T m[3][3]={{one,both(part(h1,22))*.42f,both(part(h1,12))*.42f},
                     {both(part(h2,12))*.42f,one,both(part(h1,2))*.42f},
                     {both(part(h2,2))*.42f,both(part(h2,22))*.42f,one}};
    const T d[3]={r*(T(.66f)+part(h3,22)*.26f),r*(T(.66f)+part(h3,12)*.26f),r*(T(.66f)+part(h3,2)*.26f)};
    const T o[3]={r*both(part(h4,22))*.16f,r*both(part(h4,12))*.16f,r*both(part(h4,2))*.16f};
    const T t[3]={both(part(h5,22))*.5f,both(part(h5,12))*.5f,both(part(h5,2))*.5f};
    Part<T> s=piece<slope>(m,x,y,z,r,g,steep,d,o,t,wear,inset,lift);
    {   // the split top
        const T lean=g*(T(1.f)/r)*(T(.35f)+part(h7,2)*1.75f)*.577f;      // from nearly level to a wedge
        const T p=lean*both(part(h6,22)),q=lean*both(part(h6,12)),n=lean*both(part(h6,2));
        under<slope>(s,g*1.05f+p*x+q*y+n*z+T(lift),p,q,n,wear);
    }
    const auto ha0=step(seed,30u);
    {   // Beds: one or two steps down along the joints, on two blocks of three.
        // The lower bed is the top itself, set down by a fixed depth. So a
        // step keeps its height to the edge of the block and never thins out
        // into a hairline. Its line breaks once, as a joint does.
        const T low=part(ha0,22),turn=part(ha0,12);
        const T q0=m[0][0]*x+m[0][1]*y+m[0][2]*z-r*(low-T(.5f))*.6f;
        const T bent=(size(q0)-r*.30f)*.35f,way=pick(q0<T(0.f),T(-.35f),T(.35f));
        const T hard=steep*.94f;
        auto bed=[&](T depth,T at,int axis){
            const T q=m[axis][0]*x+m[axis][1]*y+m[axis][2]*z;
            const T riser=hard*(at+bent-q),floor=s.h-depth;
            const auto rises=riser>floor;
            under<slope>(s,pick(rises,riser,floor),pick(rises,hard*(way*m[0][0]-m[axis][0]),s.x),
                pick(rises,hard*(way*m[0][1]-m[axis][1]),s.y),pick(rises,hard*(way*m[0][2]-m[axis][2]),s.z),wear*2.f);
        };
        const T none_(9.f);
        bed(T(.05f)+g*(T(.10f)+low*.22f),pick(turn<T(.66f),r*(turn*.80f),none_),1);
        bed(T(.05f)+g*(T(.14f)+low*.20f),pick(turn<T(.33f),r*(T(.22f)+low*.40f),none_),2);
    }
    for(int k=0;k<3;k++){      // three broken corners
        // Each cuts the edge along one of the three axes, so every way the
        // ground can cut the block shows at least one of them.
        const T p=pick(part(h6,2+k*10)<T(.5f),T(-1.f),T(1.f))*(k==0?.10f:.70f),q=pick(part(h5,2+k*10)<T(.5f),T(-1.f),T(1.f))*(k==1?.10f:.70f),n=pick(part(h4,2+k*10)<T(.5f),T(-1.f),T(1.f))*(k==2?.10f:.70f);
        const T from=r*(T(.58f)+(k<2?part(h7,12+k*10):part(h3,2))*.22f);
        under<slope>(s,steep*(from-T(inset)-(p*x+q*y+n*z)),(T(0.f)-steep)*p,(T(0.f)-steep)*q,(T(0.f)-steep)*n,wear);
    }
    rounded<slope>(s,x,y,z,r,steep,wear,inset);
    // Some lie on the soil, some look out of it by a hand.
    const T deep=part(ha0,2);s.h=s.h-g*deep*deep*.28f;
    for(uint32_t k=0;k<3;k++){      // what fell from it
        const auto h8=step(seed,20u+3u*k),h9=step(seed,21u+3u*k),ha=step(seed,22u+3u*k);
        const T rs=r*(k?T(.28f)+part(h8,22)*.30f:T(.50f)+part(h8,22)*.30f);
        T cx=both(part(h8,12)),cy=both(part(h8,2)),cz=both(part(h9,22));
        const T away=(r*.70f+rs*.42f)*(T(1.f)/root(cx*cx+cy*cy+cz*cz+T(.01f)));
        const T limit=T(.5f*cell-.01f)-rs;
        auto held=[&](T q,T middle){const T at=q*away+middle;return pick(at>limit,limit,pick(at<T(0.f)-limit,T(0.f)-limit,at))-middle;};
        cx=x-held(cx,mx);cy=y-held(cy,my);cz=z-held(cz,mz);
        const auto near=cx*cx+cy*cy+cz*cz<rs*rs;
        if(!some(near))continue;
        const T ds[3]={rs*(T(.60f)+part(ha,22)*.30f),rs*(T(.60f)+part(ha,12)*.30f),rs*(T(.60f)+part(ha,2)*.30f)};
        const T os[3]={T(0.f),T(0.f),T(0.f)};
        const T ts[3]={both(part(ha,12))*.5f,both(part(ha,2))*.5f,both(part(ha,22))*.5f};
        const T low=g*(T(.25f)+part(h9,12)*.55f),half=rs*.42f;
        Part<T> f=piece<slope>(m,cx,cy,cz,rs,pick(low<half,low,half),steep,ds,os,ts,wear,inset,lift);
        rounded<slope>(f,cx,cy,cz,rs,steep,wear,inset);
        f.h=pick(part(h9,2)<T(.36f),f.h,T(-9.f));      // one block in three has a piece beside it
        const auto over=f.h>s.h;
        s.h=pick(over,f.h,s.h);
        if constexpr(slope){s.x=pick(over,f.x,s.x);s.y=pick(over,f.y,s.y);s.z=pick(over,f.z,s.z);}
    }
    return s;
}
// As a value of layer 10: parts of 1.18 m, slope per cell.
template<bool slope,class T> inline Part<T> value(typename Word<T>::type seed,T a,T b,T c,T u,T v,T w){
    Part<T> s=raised<slope>(seed,a,b,c,u,v,w,.022f,0.f,0.f);
    const auto stands=s.h>T(0.f);const T none(0.f);
    s.h=pick(stands,s.h*(1.f/tall),none);
    if constexpr(slope){s.x=pick(stands,s.x*(cell/tall),none);s.y=pick(stands,s.y*(cell/tall),none);s.z=pick(stands,s.z*(cell/tall),none);}
    return s;
}
}
