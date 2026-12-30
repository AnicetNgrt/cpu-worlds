#pragma once
#include <memory>
// Included in peri::geo after the base terrain and settlement functions.
namespace iceplates {
#include "ice-reserve.hpp"
inline const bool enabled=[]{
#ifdef PERI_EROSION_BAKE
    // The survey describes the buried surface before ice is added.
    return false;
#else
    const char* p="1";
    if(!p||p[0]!='1'||p[1])return false;
    const auto* map=paleo::archive(4);
    if(!map||map->checksum!=revision)throw std::runtime_error("Glacia reserve revision mismatch");
    return true;
#endif
}();
constexpr double radius=11000000.,pitch=400.;
inline double cap(double x){return std::clamp(x,0.,1.);}
inline double ramp(double x,double l,double h){
    double t=cap((x-l)*(1./(h-l)));
    return t*t*(3.-2.*t);
}
inline double clearance(double x,double y,double z){
    static constexpr double apron=14000.;
    struct Index {
        std::vector<const Reserve*> bins[256];
        static int address(double x){return std::clamp(int(std::floor((x/radius+1.)*128.)),0,255);}
        Index(){
            for(const auto& p:reserves){
                double r=p.radius+apron;
                for(int i=address(p.x*radius-r);i<=address(p.x*radius+r);i++)bins[i].push_back(&p);
            }
        }
    };
    static const Index survey;
    double gain=1.;
    for(auto* q:survey.bins[Index::address(x)]){
        double u=x-q->x*radius,v=y-q->y*radius,w=z-q->z*radius;
        double d2=u*u+v*v+w*w,inner=q->radius,outer=inner+apron;
        if(d2>=outer*outer)continue;
        if(d2<=inner*inner)return 0.;
        double r=(std::sqrt(d2)-inner)/apron;
        gain*=r*r*(3.-2.*r);
    }
    return gain;
}
// Exact buried height. Do not query Frame::init here. It adds the new
// ice front, which is not part of the survey that selected the basin.
// Four independent probes measure one support knot. Use four double
// lanes even in the 16-pixel kernel. The last two grain octaves exceed
// signed 32-bit addresses. Convert those coordinates in 64 bits before
// taking the low word for the wrapping spatial seed.
namespace probes {
using D=double __attribute__((vector_size(32)));
using L=int64_t __attribute__((vector_size(32)));
using U=uint32_t __attribute__((vector_size(16)));
using S=int32_t __attribute__((vector_size(16)));
struct Four {
    D lane;
    Four()=default;
    Four(double x):lane{x,x,x,x}{}
    Four(D d):lane(d){}
    friend Four operator+(Four a,Four b){return a.lane+b.lane;}
    friend Four operator-(Four a,Four b){return a.lane-b.lane;}
    friend Four operator*(Four a,Four b){return a.lane*b.lane;}
    friend Four operator-(Four a){return -a.lane;}
    friend auto operator>(Four a,Four b){return a.lane>b.lane;}
};
inline Four sel(L m,Four a,Four b){return m?a.lane:b.lane;}
inline Four sat(Four a){return sel(a>1.,1.,sel(a>0.,a,0.));}
inline Four root(Four q){
    const auto& x=q.lane;
    return D{std::sqrt(x[0]),std::sqrt(x[1]),std::sqrt(x[2]),std::sqrt(x[3])};
}
inline U split(Four& q,int k){
    auto d=q.lane;
    D whole{std::floor(d[0]),std::floor(d[1]),std::floor(d[2]),std::floor(d[3])};
    q.lane=d-whole;
    if(k<15)return U(__builtin_convertvector(whole,S));
    return __builtin_convertvector(__builtin_convertvector(whole,L),U);
}
inline Four corner(U p){
    auto h=(p^(p>>15))*0x27d4eb2du;
    return __builtin_convertvector(S(h),D)*oneBit;
}
inline Four layer(int k,Four x,Four y,Four z,Four previous){
    const auto& b=basis[k];
    double w=wavelength[k]<0?-wavelength[k]*radius:wavelength[k];
    Four u=(x.lane*b[0]+y.lane*b[1]+z.lane*b[2])/w;
    Four v=(x.lane*b[3]+y.lane*b[4]+z.lane*b[5])/w;
    Four r=(x.lane*b[6]+y.lane*b[7]+z.lane*b[8])/w;
    u=u+.391*previous;v=v-.277*previous;r=r+.197*previous;
    U key=split(u,k)*uint32_t(pitchX)+split(v,k)*uint32_t(pitchY)+split(r,k)*uint32_t(pitchZ)+
            uint32_t(int(planets[4][3])+k*231)*0x29184e6du;
    Four a=corner(key),l=corner(key+pitchX),c=corner(key+pitchY),d=corner(key+pitchX+pitchY);
    key+=pitchZ;
    Four e=corner(key),f=corner(key+pitchX),g=corner(key+pitchY),h=corner(key+pitchX+pitchY);
    Four tx=u*u*(3.-2.*u),ty=v*v*(3.-2.*v),tz=r*r*(3.-2.*r);
    Four p0=a+(l-a)*tx,q0=c+(d-c)*tx,p1=e+(f-e)*tx,q1=g+(h-g)*tx;
    Four h0=p0+(q0-p0)*ty,h1=p1+(q1-p1)*ty;
    Four value=h0+(h1-h0)*tz;
    int kind=types[4][k];
    if(kind<=-3){
        Four zero=0.;
        return shelves::breakage<false>(kind,a,l,c,d,e,f,g,h,u,v,r,value,zero,zero,zero).height;
    }
    if(kind==-1){
        Four t=root(value*value+.0004);
        Four i=(t-.083).lane/.093,j=t.lane/.063;
        Four ridge=sat(1.-i*i),trough=sat(1.-j*j);
        return .17*value+.314*ridge*ridge*ridge-.176*trough*trough-.037;
    }
    if(kind==1)return .53-1.42*root(value*value+.0025);
    if(kind==5){
        Four p=sat(1.-1.17*root(value*value+.0016));
        return p*p*p-.314;
    }
    if(kind==8)return .68*value-.54*root(value*value+.0009)+.14;
    return value;
}
// Glacia's burial response separates exposure and substrate. Keep
// each byte's input in the exact original order. Final weighting
// occurs only where the two independent measurements meet.
inline double weight(uint32_t m){
    struct Ratio {
        double base[256],area[256],retained[256];
        Ratio(){
            auto cls=paleo::Unroofing::forBody(4);
            auto plain=cls;
            plain.offset=plain.damage=0.;
            for(unsigned k=0;k<256;k++){
                base[k]=plain.weight(k<<16,0,0,0);
                retained[k]=cls.exposed-base[k];
                area[k]=cls.offset+cls.damage*double(k)/255.;
            }
        }
    };
    static const Ratio a;
    unsigned k=(m>>16)&255u;
    return a.base[k]+a.area[m>>24]*a.retained[k];
}
inline double elevation(double x,double y,double z,double ground,double rubble){
    const auto& map=*paleo::archive(4);
    constexpr auto& lot=terrace::sites[2];
    double dx=x-lot.up[0]*radius,dy=y-lot.up[1]*radius,dz=z-lot.up[2]*radius;
    constexpr double hold=paleo::Front::outer+1.;
    if(dx*dx+dy*dy+dz*dz<=hold*hold){
        paleo::Front f;
        terrace::Grade grade;
        double q=f.init(4,x,y,z,ground);
        return grade.init(4,x/radius,y/radius,z/radius,q,rubble);
    }
    double rr=1./(std::abs(x)+std::abs(y)+std::abs(z));
    double fold=std::max(0.,-y);
    int n=int(map.n);
    double u=(x+(x<0?-fold:fold))*rr,v=(z+(z<0?-fold:fold))*rr;
    double t=(1.+u)*(.5*n),w=(1.+v)*(.5*n);
    int i=std::clamp(int(t),0,n-1),j=std::clamp(int(w),0,n-1);
    t-=i+.5;w-=j+.5;
    const auto* words=map.geometry+i+j*map.stride;
    auto lift=[](uint32_t m){return double(int(m&65535u)-32768)*.25;};
    auto row=[](double t,double a,double b,double c){
        using B=paleo::Polynomial;
        return B::base(a,b,c)+t*(B::slope(a,b,c)+t*B::curve(a,b,c));
    };
    double h[3],g[3];
    for(int k=0;k<3;k++){
        auto* p=words+map.stride*k;
        h[k]=row(t,lift(p[0]),lift(p[1]),lift(p[2]));
        g[k]=row(t,weight(p[0]),weight(p[1]),weight(p[2]));
    }
    double relief=ground-planets[4][1];
    return ground+(row(w,h[0],h[1],h[2])+(row(w,g[0],g[1],g[2])-1.)*relief);
}
// Omitted tail bands have amplitude at most 1.10 times the authored
// scale. The quadratic burial mask is a convex combination and amplifies
// the tail by at most 1.247. The local grade's maximum gain is 0.518.
// Include the two endpoints of each chord and both orthogonal axes.
template<int First> constexpr double remaining(){
    double m=0.;
    for(int k=First;k<octaves;++k){
        int kind=types[4][k];
        if(kind!=0&&kind!=1&&kind!=8)return 1.e15;
        double a=amplitude(4,k);
        m+=a<0?-a:a;
    }
    return 2.83*1.25*1.10*m+1.e-6;
}
__attribute__((noinline)) inline unsigned admission(D a,D b,D c,double reserve){
    D norm=root(a*a+b*b+c*c).lane;
    D scale=radius/norm;
    D x=a*scale,y=b*scale,z=c*scale;
    Four value=0.,height=planets[4][1],rubble=0.;
    auto step=[&](int k){
        value=layer(k,x,y,z,value);
        Four add=value*amplitude(4,k);
        height=height+add;
        if(k>=11)rubble=rubble+add;
    };
    auto exposure=[&](){
        D out;
        for(int n=0;n<4;n++){
            double q=elevation(x[n],y[n],z[n],height.lane[n],rubble.lane[n]);
            out[n]=std::clamp(q,std::max(100.,planets[4][2]),17800.);
        }
        double east=out[0]-out[1],north=out[2]-out[3];
        return std::sqrt(east*east+north*north);
    };
    auto quantize=[&](double chord){
        double rise=(chord/2000.)*4.510708503662055;
        return unsigned(cap(1.-rise*rise)*reserve*255.+.5);
    };
    constexpr int prefix=13;
    for(int k=0;k<prefix;++k)step(k);
    if constexpr(prefix<octaves){
        double chord=exposure();
        constexpr double guard=remaining<prefix>();
        unsigned hard=quantize(chord+guard);
        if(hard==quantize(std::max(0.,chord-guard)))return hard;
        // A rounding boundary is inside the envelope. Resume the
        // original octave recurrence with its full phase and precision.
        for(int k=prefix;k<octaves;++k)step(k);
    }
    return quantize(exposure());
}
} // namespace probes
inline uint32_t seed(int x,int y,int z){
    return uint32_t(x)*pitchX+uint32_t(y)*pitchY+uint32_t(z)*pitchZ;
}
inline uint32_t hashed(uint32_t n){
    n=(n^(n>>16))*0x7feb352du;
    n=(n^(n>>15))*0x846ca68bu;
    return n^(n>>16);
}
inline double interpolate(double a,double b,double t){return a+(b-a)*t;}
inline uint16_t sample(int i,int j,int k){
    const auto* map=paleo::archive(4);
    double inv=1./std::sqrt(double(i)*i+double(j)*j+double(k)*k);
    double x=i*inv,y=j*inv,z=k*inv;
    double r=std::sqrt(x*x+z*z),u=r?z/r:1.,w=r?-x/r:0.;
    double hx=x*radius,hy=y*radius,hz=z*radius;
    double reserve=clearance(hx,hy,hz);
    if(!reserve)return 0;
    auto offsets=[](double t,double a,double b){return probes::D{t+a,t-a,t+b,t-b};};
    unsigned allowed=probes::admission(offsets(hx,u*1000.,y*w*1000.),
                                       offsets(hy,0.,(z*u-x*w)*1000.),
                                       offsets(hz,w*1000.,-y*u*1000.),reserve);
    if(!allowed)return 0;
    double inv2=1./(std::abs(x)+std::abs(y)+std::abs(z)),fold=std::max(0.,-y);
    double tx=(1.+(x+(x<0?-fold:fold))*inv2)*(.5*map->n)+.5;
    double ty=(1.+(z+(z<0?-fold:fold))*inv2)*(.5*map->n)+.5;
    unsigned a=unsigned(tx),b=unsigned(ty),stride=map->stride,idx=a+b*stride;
    auto load=[&](unsigned offset){
        uint32_t m=map->texture[idx+offset],v=map->state[idx+offset];
        return .283+(.341*((m>>8)&255)+.287*((v>>8)&255)+.19*(v&255)+.62*(v>>24)+
                    .129*((v>>16)&255)-.184*(m>>24))*(1./255.);
    };
    double climate=interpolate(interpolate(load(0),load(1),tx-a),
                      interpolate(load(stride),load(stride+1),tx-a),ty-b);
    return uint16_t(allowed+(unsigned(cap(climate)*255.+.5)<<8));
}
// Address and contents publish in one word. A concurrent replacement
// is a cache miss. The surface never depends on which view warmed it.
inline uint16_t knot(int i,int j,int k){
    constexpr uint64_t mask=(1ull<<48)-1;
    constexpr int size=1<<18;
    struct alignas(64) Bucket {
        std::atomic<uint64_t> line[8];
    };
    static Bucket cache[size]{};
    // A masked far ray can leave the signed address range. Such a
    // helper must never overwrite a resident in-range surface knot.
    if(i < -32768||i>32767||j < -32768||j>32767||k < -32768||k>32767)
        return sample(i,j,k);
    uint64_t key=uint16_t(i)|(uint64_t(uint16_t(j))<<16)|(uint64_t(uint16_t(k))<<32);
    if(!key)return 0;
    uint32_t hash=hashed(seed(i,j,k));
    auto& way=cache[hash&(size-1)];
    for(auto& line:way.line){
        uint64_t current=line.load(std::memory_order_relaxed);
        if((current&mask)==key)return uint16_t(current>>48);
        if(!current)break;
    }
    uint16_t value=sample(i,j,k);
    uint64_t fresh=key|(uint64_t(value)<<48);
    for(auto& line:way.line){
        uint64_t candidate=0;
        if(line.compare_exchange_strong(candidate,fresh,std::memory_order_relaxed))return value;
        if((candidate&mask)==key)return value;
    }
    way.line[hash>>29].store(fresh,std::memory_order_relaxed);
    return value;
}
struct Cell {
    int i,j,k;
    uint16_t value[8];
    void at(int x,int y,int z){
        i=x;j=y;k=z;
        for(int p=0;p<8;++p)value[p]=knot(x+(p&1),y+((p>>1)&1),z+(p>>2));
    }
    double get(double u,double v,double w,int bit)const{
        auto t=[&](int i){return double((value[i]>>bit)&255)*(1./255.);};
        auto row=[&](int i){return interpolate(t(i),t(i+1),u);};
        return interpolate(interpolate(row(0),row(2),v),interpolate(row(4),row(6),v),w);
    }
};
// A single signed stress field and its independent local history per
// generation. Project in double once. Lanes see only near-cell offsets.
struct Stretch {int band; double x,y,z; uint32_t salt;};
inline constexpr Stretch families[]={
    {7,2488.,4711.,1951.,0x3784a17fu},
    {4,283.,481.,386.,0xc3894db7u},
    {10,47.3,87.6,33.2,0xd66ee471u},
    {12,4.76,8.29,11.38,0xe931c777u}
};
template<bool grad> struct Beam {
    F v;
    V g;
    Beam()=default;
    Beam(float x):v(x),g(0){}
    Beam(F x):v(x),g(0){}
    Beam(F x,V y):v(x),g(y){}
    // Physical coefficients have zero spatial derivative. Avoid
    // constructing a constant-valued field and three zero products.
    friend Beam operator+(Beam a,float b){return {a.v+b,a.g};}
    friend Beam operator+(float a,Beam b){return {a+b.v,b.g};}
    friend Beam operator-(Beam a,float b){return {a.v-b,a.g};}
    friend Beam operator-(float a,Beam b){return {a-b.v,-b.g};}
    friend Beam operator*(Beam a,F b){return {a.v*b,a.g*b};}
    friend Beam operator*(Beam a,float b){return {a.v*b,a.g*b};}
    friend Beam operator*(float a,Beam b){return {a*b.v,b.g*a};}
    friend Beam operator+(Beam a,Beam b){
        if constexpr(grad)return {a.v+b.v,a.g+b.g};
        else return a.v+b.v;
    }
    friend Beam operator-(Beam a,Beam b){
        if constexpr(grad)return {a.v-b.v,a.g-b.g};
        else return a.v-b.v;
    }
    friend Beam operator*(Beam a,Beam b){
        if constexpr(grad)return {a.v*b.v,a.g*b.v+b.g*a.v};
        else return a.v*b.v;
    }
};
template<bool grad> inline Beam<grad> cap(Beam<grad> x){
    if constexpr(grad)return {sat(x.v),mask(x.g,(x.v>0)&(x.v<1))};
    else return sat(x.v);
}
template<bool grad> inline Beam<grad> ramp(Beam<grad> x,double l,double h){
    float slope=float(1./(h-l));
    F w=sat((x.v-float(l))*slope);
    if constexpr(grad)return {ease(w),x.g*((6.f*slope)*w*(1-w))};
    else return ease(w);
}
template<class T> struct Pair {T a,b;};
template<class T> inline T mound(T x){
    T w=cap(1.-x*x);
    return w*w;
}
// Fracture history is evaluated identically at a geometric contact and
// in the three transport channels. The younger rift cuts across the
// welded thrust. Debris concentrates at both heels of the displacement.
template<class T> struct Slip {
    T fault,progress,plate,carina,foot,face,breakage;
    T seam,split,lips,over,rifted,rupture;
    T side,root,roll,span,brash,wedge,fluke,splitter;
    T history;
    T thrust(Pair<T> q,T drive){
        T a=q.a,b=q.b;
        history=b;
        fault=a+.193*b-.061;
        // An older, wider displacement has an exposed steep face and a
        // taper below the talus. The rupture advances part of the face
        // across the younger cut. Both lips remain fixed in body space.
        if constexpr(!std::is_same_v<T,double>){
            if(all(absF(fault.v)>.3141f)){
                face=carina=foot=progress=0.f;
                plate=breakage=sel(fault.v>0.f,1.f,0.f);
                return (.42+.85*drive)*(43.*(plate-.5));
            }
        }
        face=mound(fault*(1./.058));
        breakage=ramp(fault,-.013,.017);
        plate=.156*ramp(fault,-.067,.075)+.844*breakage;
        carina=mound((fault-.036)*(1./.037));
        foot=mound((fault+.032)*(1./.032));
        progress=mound(fault*(1./.314));
        T warmth=.42+.85*drive;
        return warmth*(43.*(plate-.5)+6.7*carina-6.1*foot);
    }
    T opening(Pair<T> q,T drive){
        T c=q.a,d=q.b;
        rupture=ramp(.67*d+.33*history+.36*drive-.13,-.38,.47);
        seam=(c-.24*fault+.089*d)*(.79+.49*rupture);
        if constexpr(!std::is_same_v<T,double>){
            if(all(absF(seam.v)>.3621f)&&!any(face.v>0.f)){
                split=lips=rifted=0.f;
                over=sel(seam.v>0.f,1.f,0.f);
                return (.29+.44*progress+.41*drive)*((4.73+2.24*d+2.31*rupture)*(over-.5));
            }
        }
        split=mound(seam*(1./.096));
        lips=mound((seam-.123)*(1./.133))+.81*mound((seam+.114)*(1./.111));
        over=ramp(seam,-.061,.12);
        rifted=mound(seam*(1./.362));
        T shear=.0172*(over-.5)+.0134*d-.0052*split;
        T slip=face*(ramp(fault+shear,-.013,.017)-breakage);
        T collapse=face*(29.*slip-(2.81+4.1*rupture)*split+1.6*lips);
        return collapse+(.29+.44*progress+.41*drive)*((4.73+2.24*d+2.31*rupture)*(over-.5)+
            (1.13+1.43*rupture)*lips-(.93+1.83*rupture+.51*history)*split);
    }
    T rubble(Pair<T> q,T drive){
        T e=q.a,f=q.b;
        side=e+.315*seam-.072*f;
        root=mound((side+.089)*(1./.107));
        roll=mound((side-.098)*(1./.142));
        span=ramp(side,-.076,.097);
        brash=.18+.49*rifted+.39*progress+.146*drive+1.08*face;
        splitter=f+.193*seam+.239*e-.191*over+.081;
        if constexpr(!std::is_same_v<T,double>){
            if(!any((face.v>0.f)|(foot.v>0.f))){
                wedge=fluke=0.f;
                return brash*((1.41+.84*f)*(span-.5)+.57*roll-.69*root);
            }
        }
        T chute=mound(splitter*(1./.187));
        T sidewall=mound((splitter+.253)*(1./.218));
        T strain=(.62+.45*rupture+.43*rifted)*face*ramp(e+.35*history-.164*seam,-.63,.19);
        T bank=(.21+.48*over)*foot;
        wedge=strain*chute;
        fluke=strain*sidewall+bank*chute;
        return brash*((1.41+.84*f)*(span-.5)+.57*roll-.69*root)
                    -wedge*(2.63+2.42*plate)+fluke*(1.71+1.57*foot);
    }
    T chip(Pair<T> q){
        T edge=q.a-.221*side+.164*q.b-.143*splitter;
        return (.058+.083*root+.061*roll+.117*brash+.091*wedge)*(ramp(edge,-.154,.128)-.5);
    }
};
struct Phase {
    Vec u,v,w,q;
    int32_t salt;
    // The two broad folds usually retain the same tetrahedron across a
    // packet. Store its exact ordered coefficients once in this chart.
    struct Facet {
        float origin,high,mid,low;
        Vec gradient;
        template<bool grad> Beam<grad> read(F x,F y,F z)const{
            F value=origin+high*x+mid*y+low*z;
            if constexpr(grad)return {value,V(gradient)};
            else return value;
        }
    };
    Facet facet[2];
    float centre[2][8];
    int firstAxis,lastAxis;
    Pair<double> init(const Stretch& t,double a,double b,double c){
        const auto& m=basis[t.band];
        auto axis=[&](int dim,double pitch,Vec& gradient,uint32_t step,uint32_t& h){
            double x=(a*m[dim]+b*m[dim+1]+c*m[dim+2])/pitch;
            double ix=std::floor(x);
            gradient={float(m[dim]/pitch),float(m[dim+1]/pitch),float(m[dim+2]/pitch)};
            h+=uint32_t(int64_t(ix))*step;
            return x-ix;
        };
        uint32_t h=t.salt;
        double x=axis(0,t.x,u,pitchX,h),y=axis(3,t.y,v,pitchY,h),z=axis(6,t.z,w,pitchZ,h);
        q={float(x),float(y),float(z)};
        salt=int32_t(h);
        if(t.band==10||t.band==12){
            uint32_t m[8];
            for(int i=0;i<8;i++)m[i]=hashed(h+seed(i&1,(i>>1)&1,i>>2));
            auto ease=[](double t){return t*t*(3.-2.*t);};
            double tx=ease(x),ty=ease(y),tz=ease(z);
            auto field=[&](int bit){
                auto val=[&](int i){return double((m[i]>>bit)&65535u)*(1./32768.)-1.;};
                for(int i=0;i<8;i++)centre[bit>>4][i]=float(val(i));
                auto row=[&](int i){return interpolate(val(i),val(i+1),tx);};
                return interpolate(interpolate(row(0),row(2),ty),interpolate(row(4),row(6),ty),tz);
            };
            return {field(0),field(16)};
        }
        uint32_t A=pitchX,B=pitchY,C=pitchZ;
        if(y>x){std::swap(x,y);std::swap(A,B);}
        if(z>y){std::swap(y,z);std::swap(B,C);}
        if(y>x){std::swap(x,y);std::swap(A,B);}
        uint32_t first=hashed(h),second=hashed(h+A),third=hashed(h+A+B),last=hashed(h+A+B+C);
        firstAxis=A==uint32_t(pitchX)?0:A==uint32_t(pitchY)?1:2;
        lastAxis=C==uint32_t(pitchX)?0:C==uint32_t(pitchY)?1:2;
        auto field=[&](int bit){
            auto t=[&](uint32_t m){return double((m>>bit)&65535u)*(1./32768.)-1.;};
            double a=t(first),b=t(second),c=t(third),d=t(last);
            Facet& piece=facet[bit>>4];
            piece.origin=float(a);piece.high=float(b-a);piece.mid=float(c-b);piece.low=float(d-c);
            auto select=[&](int id){return firstAxis==id?piece.high:lastAxis==id?piece.low:piece.mid;};
            float ax=select(0),ay=select(1),az=select(2);
            piece.gradient={u.x*ax+v.x*ay+w.x*az,u.y*ax+v.y*ay+w.y*az,u.z*ax+v.z*ay+w.z*az};
            return a+(b-a)*x+(c-b)*y+(d-c)*z;
        };
        return {field(0),field(16)};
    }
    template<bool grad,bool round=false> inline Pair<Beam<grad>> at(V p)const{
        F x=q.x+dot(V(u),p),y=q.y+dot(V(v),p),z=q.z+dot(V(w),p);
        if constexpr(!round){
            auto pick=[&](int i){return i==0?x:i==1?y:z;};
            F a=pick(firstAxis),b=pick(3-firstAxis-lastAxis),c=pick(lastAxis);
            // Strict tests return all ties to the general sort. Thus the
            // chosen facet, and its normal, are identical on every edge.
            if(all((a<1.f)&(c>0.f)&(a>b)&(b>c)))
                return {facet[0].read<grad>(a,b,c),facet[1].read<grad>(a,b,c)};
        }
        if constexpr(round){
            if(!any((lo(lo(x,y),z)<0.f)|(hi(hi(x,y),z)>.9999999403953552f))){
                F A=ease(x),B=ease(y),C=ease(z);
                auto field=[&](int half)->Beam<grad>{
                    const float* t=centre[half];
                    F a=t[0],b=t[1],c=t[2],d=t[3],e=t[4],f=t[5],g=t[6],h=t[7];
                    F q=mix(a,b,A),r=mix(c,d,A),s=mix(e,f,A),t0=mix(g,h,A);
                    F p0=mix(q,r,B),p1=mix(s,t0,B),value=mix(p0,p1,C);
                    if constexpr(grad){
                        F dx=mix(mix(b-a,d-c,B),mix(f-e,h-g,B),C)*(6*x*(1-x));
                        F dy=mix(r-q,t0-s,C)*(6*y*(1-y));
                        F dz=(p1-p0)*(6*z*(1-z));
                        return {value,V(u)*dx+V(v)*dy+V(w)*dz};
                    }else return value;
                };
                return {field(0),field(1)};
            }
        }
        F i=floorF(x),j=floorF(y),k=floorF(z);
        I h=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(k),pitchZ),ivec(salt)));
        x=x-i;y=y-j;z=z-k;
        if constexpr(round){
            I b=addi(h,ivec(pitchY)),c=addi(h,ivec(pitchZ)),d=addi(c,ivec(pitchY));
            I raw[8]={hash(h),hash(addi(h,ivec(pitchX))),hash(b),hash(addi(b,ivec(pitchX))),
                      hash(c),hash(addi(c,ivec(pitchX))),hash(d),hash(addi(d,ivec(pitchX)))};
            F A=ease(x),B=ease(y),C=ease(z);
            auto field=[&](int bit)->Beam<grad>{
                auto t=[&](int l){return toF(shr(raw[l],bit)&ivec(65535))*(1.f/32768.f)-1.f;};
                F a=t(0),b=t(1),c=t(2),d=t(3),e=t(4),f=t(5),g=t(6),h=t(7);
                F q=mix(a,b,A),r=mix(c,d,A),s=mix(e,f,A),t0=mix(g,h,A);
                F p0=mix(q,r,B),p1=mix(s,t0,B),value=mix(p0,p1,C);
                if constexpr(grad){
                    F dx=mix(mix(b-a,d-c,B),mix(f-e,h-g,B),C)*(6*x*(1-x));
                    F dy=mix(r-q,t0-s,C)*(6*y*(1-y));
                    F dz=(p1-p0)*(6*z*(1-z));
                    return {value,V(u)*dx+V(v)*dy+V(w)*dz};
                }else return value;
            };
            return {field(0),field(16)};
        }
        auto xy=x>y,xz=x>z,yz=y>z;
        F high=hi(hi(x,y),z),low=lo(lo(x,y),z);
        F mid=lo(hi(x,y),hi(lo(x,y),z));
        // The middle vertex differs from the final corner by only
        // the least advanced coordinate. Evaluate four nodes per ray.
        I firstPitch=toI(sel(xy,sel(xz,0.f,2.f),sel(yz,1.f,2.f)));
        I lastPitch=toI(sel(xy,sel(yz,2.f,1.f),sel(xz,2.f,0.f)));
        auto step=[](I rank){
            I y=muli(rank,int32_t(uint32_t(pitchY)-pitchX));
            I z=muli(shr(rank,1),int32_t(uint32_t(pitchZ)-2u*pitchY+pitchX));
            return addi(ivec(pitchX),addi(y,z));
        };
        I first=hash(h),second=hash(addi(h,step(firstPitch)));
        I third=hash(addi(h,addi(ivec(int32_t(uint32_t(pitchX)+pitchY+pitchZ)),muli(step(lastPitch),-1))));
        I last=hash(addi(h,ivec(int32_t(uint32_t(pitchX)+pitchY+pitchZ))));
        auto field=[&](int bit)->Beam<grad>{
            auto t=[&](I m){return toF(shr(m,bit)&ivec(65535))*(1.f/32768.f)-1.f;};
            F a=t(first),b=t(second),c=t(third),d=t(last);
            F l=b-a,m=c-b,n=d-c;
            F value=a+l*high+m*mid+n*low;
            if constexpr(grad){
                F gx=sel(xy,sel(xz,l,m),sel(xz,m,n));
                F gy=sel(xy,sel(yz,m,n),sel(yz,l,m));
                F gz=sel(xz,sel(yz,n,m),sel(yz,m,l));
                return {value,V(u)*gx+V(v)*gy+V(w)*gz};
            }else return value;
        };
        return {field(0),field(16)};
    }
};
struct Sheet {
    Vec phase;
    Cell anchor;
    Phase shifts[4];
    float relief;
    float unpacked[2][8];
    uint8_t low,high;
    double residual=0.;
    double init(double x,double y,double z){
        double u=x/pitch,v=y/pitch,w=z/pitch;
        int i=int(std::floor(u)),j=int(std::floor(v)),k=int(std::floor(w));
        anchor.at(i,j,k);
        low=255;high=0;
        for(int p=0;p<8;++p){
            uint16_t v=anchor.value[p];
            auto g=uint8_t(v);
            low=std::min(low,g);high=std::max(high,g);
            unpacked[0][p]=float(g)*(1.f/255.f);
            unpacked[1][p]=float(v>>8)*(1.f/255.f);
        }
        u-=i;v-=j;w-=k;
        phase={float(u),float(v),float(w)};
        double gain=ramp(anchor.get(u,v,w,0),0.7395,0.925),drive=anchor.get(u,v,w,8);
        Slip<double> surface;
        double height=surface.thrust(shifts[0].init(families[0],x,y,z),drive);
        height+=surface.opening(shifts[1].init(families[1],x,y,z),drive);
        height+=surface.rubble(shifts[2].init(families[2],x,y,z),drive);
        height+=surface.chip(shifts[3].init(families[3],x,y,z));
        double h=gain*height;
        relief=float(h);
        return h;
    }
    // A ray packet usually stays in one support cell. Other packets
    // are gathered with independent identities for all lanes. The
    // 16384-entry local map never carries a response across positions.
    inline const Cell& cell(int x,int y,int z)const{
        int i=anchor.i+x,j=anchor.j+y,k=anchor.k+z;
        static thread_local const auto map=std::make_unique<Cell[]>(16384);
        auto& current=map[hashed(seed(i,j,k))&16383];
        if(current.i!=i||current.j!=j||current.k!=k)current.at(i,j,k);
        return current;
    }
    __attribute__((noinline)) void gather(F x,F y,F z,F* code)const{
        constexpr int count=sizeof(F)/sizeof(float);
        auto address=[](float v){return std::abs(v)<32760.f?int(v):0;};
        auto same=[&](int i,int j,int k){return (absF(x-i)<.5f)&(absF(y-j)<.5f)&(absF(z-k)<.5f);};
        int i=address(x.v[0]),j=address(y.v[0]),k=address(z.v[0]);
        auto group=same(i,j,k);
        const auto& home=cell(i,j,k);
        if(all(group)){
            for(int t=0;t<8;t++)code[t]=float(home.value[t]);
            return;
        }
        int a=address(x.v[count-1]),b=address(y.v[count-1]),c=address(z.v[count-1]);
        if(all(group|same(a,b,c))){
            // An adjacent cell is allowed to be a cache collision.
            auto copy=home;
            const auto& next=cell(a,b,c);
            for(int t=0;t<8;t++)code[t]=sel(group,float(copy.value[t]),float(next.value[t]));
            return;
        }
        alignas(64) float lanes[8][count];
        auto* current=&home;
        for(int n=0;n<count;n++){
            a=address(x.v[n]);b=address(y.v[n]);c=address(z.v[n]);
            if(a!=i||b!=j||c!=k){
                i=a;j=b;k=c;
                current=&cell(a,b,c);
            }
            for(int t=0;t<8;t++)lanes[t][n]=float(current->value[t]);
        }
        __builtin_memcpy(code,lanes,sizeof lanes);
    }
    template<bool grad> inline Pair<Beam<grad>> support(V p)const{
        V position=V(phase)+p*float(1./pitch);
        F u=position.x,v=position.y,w=position.z;
        F codes[8];
        bool shared=!any((lo(lo(u,v),w)<0)|(hi(hi(u,v),w)>.9999999403953552f));
        if(!shared){
            F i=floorF(u),j=floorF(v),k=floorF(w);
            gather(i,j,k,codes);
            u=u-i;v=v-j;w=w-k;
        }
        auto read=[&](int bit)->Beam<grad>{
            auto t=[&](int k)->F{
                if(shared)return unpacked[bit>>3][k];
                I cell=toI(codes[k]);
                return toF(shr(cell,bit)&ivec(255))*(1.f/255.f);
            };
            F a=t(0),b=t(1),c=t(2),d=t(3),e=t(4),f=t(5),g=t(6),h=t(7);
            F r=mix(a,b,u),s=mix(c,d,u),x=mix(e,f,u),y=mix(g,h,u);
            F top=mix(r,s,v),bot=mix(x,y,v);
            F value=mix(top,bot,w);
            if constexpr(grad){
                F dx=mix(mix(b-a,d-c,v),mix(f-e,h-g,v),w);
                V gradient=V(dx,mix(s-r,y-x,w),bot-top)*float(1./pitch);
                return {value,gradient};
            }else return value;
        };
        if(shared&&high<=188)return {0.f,read(8)};
        if(shared&&low>=236)return {1.f,read(8)};
        return {ramp(read(0),0.7395,0.925),read(8)};
    }
    // The full displacement is retained at the contact. Successive
    // scales retire in projected metres, never at an observer altitude.
    template<bool grad> inline void apply(V p,F cone,F& height,V& normal,V& bed,V& record,F& variance,F& rough,V* age=nullptr)const{
        height=height-relief;
        if constexpr(grad){record=V(0);if(age)*age=V(0);}
        if(!any(cone<54.f))return;
        auto region=support<grad>(p);
        auto gain=region.a,drive=region.b;
        if(!any(gain.v>0))return;
        using Q=Beam<grad>;
        Slip<Q> model;
        Q broad=model.thrust(shifts[0].at<grad>(p),drive);
        F a=smooth(54.f,9.f,cone);
        Q displacement=broad*a;
        F scarp,crest,shelf,front,parting,arrest;
        if constexpr(grad){
            front=a*model.face.v;
            parting=0;
            arrest=0;
            scarp=a*(.42f*model.foot.v+.39f*model.face.v);
            crest=a*(model.carina.v+.19f*model.face.v);
            // The buried interface in units of local shelf thickness.
            shelf=a*((model.plate.v-.5f)*(.95f+.22f*drive.v)+.26f*model.history.v);
            variance=variance+sq(gain.v)*(a*(1-a))*sq(16.f*(.46f+.89f*drive.v));
            rough=rough+sq(gain.v)*(a*(1-a))*.0019f;
        }
        if(any(cone<12.f)){
            Q split=model.opening(shifts[1].at<grad>(p),drive);
            F b=smooth(12.f,2.1f,cone);
            displacement=displacement+split*b;
            if constexpr(grad){
                parting=b*model.split.v*(.47f+.58f*model.rupture.v);
                arrest=b*model.lips.v;
                scarp=scarp+parting+.074f*b*model.rifted.v;
                crest=crest+b*((.36f+.52f*model.rupture.v)*model.lips.v+.076f*model.rifted.v);
                shelf=shelf+b*(.49f*(model.over.v-.5f)+.115f*model.seam.v);
                variance=variance+sq(gain.v)*(b*(1-b))*2.8f;
                rough=rough+sq(gain.v)*(b*(1-b))*.00069f;
            }
            if(any(cone<2.1f)){
                Q debris=model.rubble(shifts[2].at<grad,true>(p),drive);
                F c=smooth(2.1f,.27f,cone);
                displacement=displacement+debris*c;
                if constexpr(grad){
                    parting=parting+c*(model.wedge.v+.47f*model.root.v*model.brash.v);
                    arrest=arrest+c*(model.fluke.v+.46f*model.roll.v*model.brash.v);
                    scarp=scarp+c*(.69f*model.root.v*model.brash.v+.63f*model.wedge.v);
                    crest=crest+c*(.83f*model.roll.v*model.brash.v+.61f*model.fluke.v);
                    shelf=shelf+c*(.25f*(model.span.v-.5f)-.054f*model.wedge.v);
                    variance=variance+sq(gain.v)*(c*(1-c))*.085f;
                    rough=rough+sq(gain.v)*(c*(1-c))*.00081f;
                }
                if(any(cone<.3f)){
                    Q chip=model.chip(shifts[3].at<grad,true>(p));
                    F d=smooth(.3f,.048f,cone);
                    displacement=displacement+chip*d;
                    if constexpr(grad){
                        shelf=shelf+d*.51f*chip.v;
                        variance=variance+sq(gain.v)*(d*(1-d))*.0018f;
                        rough=rough+sq(gain.v)*(d*(1-d))*.00042f;
                    }
                }
            }
        }
        Q layer=gain*displacement;
        height=height+layer.v;
        if constexpr(grad){
            normal=normal+layer.g;
            bed=bed+layer.g;
            record=V(sat(scarp),sat(crest),shelf)*gain.v;
            if(age)*age=V(front,sat(parting),sat(arrest))*gain.v;
        }
    }
    // A block bears on a finite footprint. Use exactly the projected
    // contact derivative at its centre, filtered to its bearing radius.
    Vec contactSlope(float radius)const{
        if(radius>=54.f)return {};
        V g(0),bed(0),info(0);
        F h=0,variance=0,rough=0;
        apply<true>(V(0),F(radius),h,g,bed,info,variance,rough);
        return {g.x.v[0],g.y.v[0],g.z.v[0]};
    }
};
} // namespace iceplates
