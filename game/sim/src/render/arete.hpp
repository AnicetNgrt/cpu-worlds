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
        auto at=[&](I channel){return (toF(shr(channel,24))-127.5f)*(1.f/128);};
        add<grad>(sum,x,y,z,.71f*at(muli(q,16777216)),.91f*at(muli(q,65536)),.91f*at(muli(q,256)),.91f*at(q));
    };
    auto pair=[&](I key,F x,F y,F z){
        radial(key,x,y,z);
        F a=absF(x),b=absF(y),c=absF(z);
        auto cross=(a>b)&(a>c);
        F i=sel(cross,sel(x<0,-1.f,1.f),0.f);
        F j=sel(cross,0.f,sel(b>c,sel(y<0,-1.f,1.f),0.f));
        F k=sel(cross,0.f,sel(b>c,0.f,sel(z<0,-1.f,1.f)));
        I offset=addi(muli(toI(i),pitchX),addi(muli(toI(j),pitchY),muli(toI(k),pitchZ)));
        radial(addi(key,offset),x-i,y-j,z-k);
    };
    F i=sel(x>.5f,1.f,0.f),j=sel(y>.5f,1.f,0.f),k=sel(z>.5f,1.f,0.f);
    I offset=addi(muli(toI(i),pitchX),addi(muli(toI(j),pitchY),muli(toI(k),pitchZ)));
    pair(addi(seed,offset),x-i,y-j,z-k);
    pair(addi(seed,ivec(0x68281ff5)),x-.5f,y-.5f,z-.5f);
    return finish<grad>(sum,province);
}
} // namespace arete
