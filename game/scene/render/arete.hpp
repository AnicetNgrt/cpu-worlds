#pragma once
// Four compact radial supports on two interpenetrating lattices.
// Normalization prevents a checkerboard of low-amplitude cell centres.
// A quadratic support and its derivative vanish at every cutoff.
namespace arete {
template<class T> struct Point {T h,x,y,z,tint;};
template<class T> struct Sum {
    T value=0,weight=0;
    T du=0,dv=0,dw=0,gu=0,gv=0,gw=0;
};
inline double root(double a){return std::sqrt(a);}
inline F root(F a){return sqrtF(a);}
inline double fade(double a){return std::max(0.,a);}
inline F fade(F a){return hi(0,a);}
template<bool grad,class T> inline void add(Sum<T>& s,T x,T y,T z,T b,T dx,T dy,T dz){
    T a=fade((.5-x*x)-(y*y+z*z));
    T f=a*a;
    T value=b+x*dx+y*dy+z*dz;
    s.value=s.value+value*f;
    s.weight=s.weight+f;
    if constexpr(grad){
        T u=(-4*a)*x,v=(-4*a)*y,w=(-4*a)*z;
        s.du=s.du+u*value+f*dx;
        s.dv=s.dv+v*value+f*dy;
        s.dw=s.dw+w*value+f*dz;
        s.gu=s.gu+u;s.gv=s.gv+v;s.gw=s.gw+w;
    }
}
template<bool grad,class T> inline Point<T> finish(const Sum<T>& s,bool province){
    T inv=1/s.weight;
    T v=s.value*inv;
    if(province){
        T p=.0887+.434*v;
        if constexpr(grad){
            T scale=inv*.434;
            return {p,(s.du-v*s.gu)*scale,(s.dv-v*s.gv)*scale,(s.dw-v*s.gw)*scale,v};
        }
        return {p,0,0,0,v};
    }
    T u=v-0.098;
    T h=root(u*u+.0016);
    T y=0.328+0.455*v-0.887*h;
    if constexpr(grad){
        T slope=0.455-0.887*u/h;
        T scale=inv*slope;
        return {y,(s.du-v*s.gu)*scale,(s.dv-v*s.gv)*scale,(s.dw-v*s.gw)*scale,v};
    }
    return {y,0,0,0,v};
}
inline uint32_t mixBits(uint32_t x){
    x=(x^(x>>16))*0x7feb352du;
    x=(x^(x>>15))*0x846ca68bu;
    return x^(x>>16);
}
inline Point<double> crest(uint32_t seed,double x,double y,double z,bool province=false){
    Sum<double> sum;
    auto radial=[&](uint32_t key,double x,double y,double z){
        uint32_t q=mixBits(key);
        auto at=[&](int n){return (double((q>>n)&255)-127.5)*(1./128);};
        add<true>(sum,x,y,z,.71*at(0),.91*at(8),.91*at(16),.91*at(24));
    };
    auto pair=[&](uint32_t key,double x,double y,double z){
        radial(key,x,y,z);
        double a=std::abs(x),b=std::abs(y),c=std::abs(z);
        if(a>b&&a>c){
            int d=x<0?-1:1;x-=d;key+=uint32_t(d)*pitchX;
        }else if(b>c){
            int d=y<0?-1:1;y-=d;key+=uint32_t(d)*pitchY;
        }else{
            int d=z<0?-1:1;z-=d;key+=uint32_t(d)*pitchZ;
        }
        radial(key,x,y,z);
    };
    uint32_t i=x>.5,j=y>.5,k=z>.5;
    pair(seed+i*pitchX+j*pitchY+k*pitchZ,x-i,y-j,z-k);
    pair(seed+0x68281ff5u,x-.5,y-.5,z-.5);
    return finish<true>(sum,province);
}
template<bool grad> inline Point<F> crest(I seed,F x,F y,F z,bool province=false){
    Sum<F> sum;
    auto radial=[&](I key,F x,F y,F z){
        I q=hash(key);
        // In the binade [32768,65536), each mantissa step is
        // 1/256. Bit placement therefore yields exactly 32768+n/128.
        auto at=[&](I channel){
            I bits=(channel&ivec(510))|ivec(0x47000000);
#ifdef __AVX512F__
            return F(_mm512_castsi512_ps(bits))-(32768.f+255.f/256);
#else
            return F(_mm512_castsi256_ps(bits))-(32768.f+255.f/256);
#endif
        };
        add<grad>(sum,x,y,z,.71f*at(addi(q,q)),.91f*at(shr(q,7)),.91f*at(shr(q,15)),.91f*at(shr(q,23)));
    };
    auto choose=[](auto mask,I yes,I no){
#ifdef __AVX512F__
        return _mm512_mask_blend_epi32(mask,no,yes);
#else
        return _mm512_blendv_epi8(no,yes,_mm512_castps_si512(mask.v));
#endif
    };
    auto pair=[&](I key,F x,F y,F z){
        radial(key,x,y,z);
        F a=absF(x),b=absF(y),c=absF(z);
        auto cross=(a>b)&(a>c);
        F i=sel(cross,sel(x<0,-1.f,1.f),0.f);
        F j=sel(cross,0.f,sel(b>c,sel(y<0,-1.f,1.f),0.f));
        F k=sel(cross,0.f,sel(b>c,0.f,sel(z<0,-1.f,1.f)));
        I dx=choose(x<0,ivec(-pitchX),ivec(pitchX));
        I dy=choose(y<0,ivec(-pitchY),ivec(pitchY));
        I dz=choose(z<0,ivec(-pitchZ),ivec(pitchZ));
        I offset=choose(cross,dx,choose(b>c,dy,dz));
        radial(addi(key,offset),x-i,y-j,z-k);
    };
    F i=sel(x>.5f,1.f,0.f),j=sel(y>.5f,1.f,0.f),k=sel(z>.5f,1.f,0.f);
    I offset=choose(x>.5f,ivec(pitchX),ivec(0));
    offset=addi(offset,choose(y>.5f,ivec(pitchY),ivec(0)));
    offset=addi(offset,choose(z>.5f,ivec(pitchZ),ivec(0)));
    pair(addi(seed,offset),x-i,y-j,z-k);
    pair(addi(seed,ivec(0x68281ff5)),x-.5f,y-.5f,z-.5f);
    return finish<grad>(sum,province);
}
// The two closest sites in each lattice are fixed in an ordered
// octant. A camera chart can reuse their four planes, never a height
// or a gradient. Packets touching any boundary take the general path.
struct Chart {
    struct Plane {float i,j,k,b,x,y,z;};
    Plane plane[4]{};
    bool second[2]{};
    float u=0,v=0,w=0,mu=0,mv=0,mw=0;
    uint32_t salt=0;
    void init(uint32_t seed,float x,float y,float z){
        salt=seed;u=x;v=y;w=z;
        const float a=std::abs(x-.5f),b=std::abs(y-.5f),c=std::abs(z-.5f);
        // Keep the cell, signs and order of all three distances, both
        // from the centre and from its nearest corner. Each ordered gap
        // can shrink by twice the coordinate error.
        auto extent=[](float d,float e,float f){
            return std::min({d,.5f-d,.5f*std::abs(d-e),.5f*std::abs(d-f)})-.000002f;
        };
        mu=extent(a,b,c);mv=extent(b,c,a);mw=extent(c,a,b);
        auto at=[](uint32_t key,float i,float j,float k){
            const auto h=mixBits(key);
            auto channel=[&](int n){return (float((h>>n)&255)-127.5f)*(1.f/128);};
            return Plane{i,j,k,.71f*channel(0),.91f*channel(8),.91f*channel(16),.91f*channel(24)};
        };
        auto pair=[&](Plane* p,uint32_t key,float i,float j,float k){
            p[0]=at(key,i,j,k);
            const float dx=x-i,dy=y-j,dz=z-k;
            const float ax=std::abs(dx),ay=std::abs(dy),az=std::abs(dz);
            int l=0,m=0,n=0;
            if(ax>ay&&ax>az)l=dx<0?-1:1;
            else if(ay>az)m=dy<0?-1:1;
            else n=dz<0?-1:1;
            p[1]=at(key+uint32_t(l)*pitchX+uint32_t(m)*pitchY+uint32_t(n)*pitchZ,l,m,n);
            // A missing second support contributes neither height nor
            // slope. Bound the full chart box, rounding outwards.
            auto distance=[](float x,float margin){return std::max(0.f,std::abs(x)-margin-.000002f);};
            const float du=distance(dx-l,mu),dv=distance(dy-m,mv),dw=distance(dz-n,mw);
            return du*du+dv*dv+dw*dw<.50001f;
        };
        const uint32_t i=x>.5f,j=y>.5f,k=z>.5f;
        second[0]=pair(plane,seed+i*pitchX+j*pitchY+k*pitchZ,i,j,k);
        second[1]=pair(plane+2,seed+0x68281ff5u,.5f,.5f,.5f);
    }
    inline bool contains(uint32_t seed,F x,F y,F z)const{
        return seed==salt&&all((absF(x-u)<mu)&(absF(y-v)<mv)&(absF(z-w)<mw));
    }
    template<bool grad> inline Point<F> eval(F x,F y,F z,bool province)const{
        Sum<F> s;
        auto pair=[&](const Plane& a,const Plane& b,bool visit){
            const F u=x-a.i,v=y-a.j,w=z-a.k;
            add<grad,F>(s,u,v,w,a.b,a.x,a.y,a.z);
            if(visit)add<grad,F>(s,u-b.i,v-b.j,w-b.k,b.b,b.x,b.y,b.z);
        };
        pair(plane[0],plane[1],second[0]);pair(plane[2],plane[3],second[1]);
        return finish<grad>(s,province);
    }
};
// Retain the four lattice planes for each of bands 2, 4 and 5 on
// this thread. No ray, contact, light or screen sample is retained.
inline thread_local Chart crestSites[3]{};
} // namespace arete
