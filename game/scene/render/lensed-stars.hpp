#pragma once
#include "catalogue.hpp"
#include "null-rays.hpp"
#include <memory>

// The point-spread function belongs on the observer side of the lens.
// Project each catalogue source through the inverse Schwarzschild map,
// then distribute the image's *magnified flux* on the detector. Sampling
// the stars through bent rays instead stretches each PSF into an arc and
// intermittently misses the narrow secondary images.
namespace peri::gr {
struct InverseLens {
    // Primary, reversed secondary and first additional winding.
    static constexpr int bins=1024,orders=3;
    struct Image {float c,s,gradient;};
    float samples[orders][3*(bins+1)];
    static double phase(double r,double theta){
        const auto& a=geometry();
        const double u=1/r,y=std::sin(theta)/std::sqrt(1-u);
        const double start=a.camera.get(std::abs(std::cos(theta)),u*closest).phi*y;
        if(theta<=pi/2)return start;
        const double delta=std::max(0.,1-critical/(r*y));
        return 2*a.tangent.get(std::sqrt(std::sqrt(delta))).phi-start;
    }
    explicit InverseLens(double r){
        // phi(theta) is increasing from the outward axis to capture.
        // Resolve its logarithmic divergence in a fourth-root coordinate.
        constexpr int n=2048;
        const double boundary=pi-std::asin(critical/r*std::sqrt(1-1/r));
        struct Node {double theta,phi;};
        Node path[n+1];
        for(int i=0;i<n;i++){
            const double a=1.-double(i)/n;
            const double angle=boundary*(1-a*a*a*a);
            path[i]={angle,phase(r,angle)};
        }
        path[n]={boundary,100*pi};
        int j=0;
        for(int order=0;order<orders;order++){
            for(int i=0;i<=bins;i++){
                // q=sqrt(1-|cos(psi)|) is close to uniform in source
                // angle at BOTH caustics. It requires no per-star acos.
                const double q=std::min(i,bins-i)*(2./bins);
                const double z=i*2<bins?1-q*q:q*q-1;
                const double alpha=order*pi+std::acos(z);
                while(j<n-1&&path[j+1].phi<alpha)++j;
                const auto a=path[j],b=path[j+1];
                const double g=(b.theta-a.theta)/std::max(1.e-12,b.phi-a.phi);
                const double angle=a.theta+g*(alpha-a.phi);
                float* v=samples[order]+3*(order&1?bins-i:i);
                v[0]=float(std::cos(angle));v[1]=float(std::sin(angle));v[2]=float(g);
            }
        }
    }
    static inline float address(float z){
        const float q=std::sqrt(std::max(0.f,1.f-std::abs(z)))*(.5f*bins);
        return z<0?bins-q:q;
    }
    inline Image sample(int order,float u)const{
        const int i=std::min(bins-1,int(u));
        const float f=u-i;
        const auto* p=samples[order]+3*i;
        return {p[0]+(p[3]-p[0])*f,p[1]+(p[4]-p[1])*f,p[2]+(p[5]-p[2])*f};
    }
};
struct BeamPlate {
    // Sparse buckets only hold unordered image references. All buckets
    // are built in catalogue order. Reads are local and branch only for
    // the few pixels that can receive an image.
    static constexpr int packet=sizeof(F)/sizeof(float),rows=3;
    struct Star {float x,y;Vec energy;};
    struct Link {int star,previous;};
    std::vector<Star> sources;
    std::vector<Link> links;
    const int stride;
    std::vector<int> head;
    using D=ephemeris::Vector;
    static D point(Vec v){return {v.x,v.y,v.z};}
    void deposit(const Camera& c,float x,float y,Vec energy){
        const int left=std::max(0,int(std::floor(x-1.5f)))/packet;
        const int right=std::min(c.w-1,int(std::floor(x+1.5f)))/packet;
        const int top=std::max(0,int(std::floor(y-1.5f)))/rows;
        const int bottom=std::min(c.h-1,int(std::floor(y+1.5f)))/rows;
        const int source=int(sources.size());
        sources.push_back({x,y,energy});
        for(int row=top;row<=bottom;row++)for(int col=left;col<=right;col++){
            int& first=head[stride*row+col];
            links.push_back({source,first});first=int(links.size())-1;
        }
    }
    // I_nu / nu^3 is invariant. For a Planck source this is equivalent
    // to replacing T by g*T. Tabulate the ratio per passband in 1/T.
    struct Shift {
        static constexpr int bins=64;
        float factor[3][bins+1];
        explicit Shift(double r){
            const double inverseG=std::sqrt(1-1/r);
            constexpr double wavelength[]={627.,550.,462.};
            for(int j=0;j<3;j++)for(int i=0;i<=bins;i++){
                const double x=1.438776877e7/wavelength[j]*(double(i)/(bins*2700.));
                factor[j][i]=float(i?std::expm1(x)/std::expm1(x*inverseG):1/inverseG);
            }
        }
        inline V apply(V power,F address)const{
            const I i=toI(lo(bins-1,address));
            const F u=address-toF(i);
            auto channel=[&](const float* p){
#ifdef __AVX512F__
                return mix(_mm512_i32gather_ps(i,p,4),_mm512_i32gather_ps(i,p+1,4),u);
#else
                return mix(_mm512_i32gather_ps(p,i,4),_mm512_i32gather_ps(p+1,i,4),u);
#endif
            };
            return power*V(channel(factor[0]),channel(factor[1]),channel(factor[2]));
        }
    };
    // Stream a structure-of-arrays view of the same catalogue through
    // the lens. Ordinary sky rays keep their compact angular index.
    struct Bundle {V position,energy;F inverseDistance,temperatureBin;};
    static const std::vector<Bundle>& packets(){
        static const std::vector<Bundle> data=[](){
            const auto& stars=stellar::field().census.objects;
            std::vector<Bundle> output((stars.size()+packet-1)/packet,{V(0),V(0),F(0),F(0)});
            for(size_t i=0;i<stars.size();i++){
                auto& b=output[i/packet];
                const int k=i%packet;
                const Vec d=stars[i].direction,e=stars[i].energy;
                b.position.x.v[k]=d.x;b.position.y.v[k]=d.y;b.position.z.v[k]=d.z;
                b.energy.x.v[k]=e.x;b.energy.y.v[k]=e.y;b.energy.z.v[k]=e.z;
                b.inverseDistance.v[k]=1.f/stars[i].parsec;
                b.temperatureBin.v[k]=std::min(float(Shift::bins),Shift::bins*2700.f/stars[i].temperature);
            }
            return output;
        }();
        return data;
    }
    static constexpr int partitions=4;
    BeamPlate(const Camera& c,double r,ephemeris::Frame frame):
        BeamPlate(c,r,frame,InverseLens(r),0,1){}
    BeamPlate(const Camera& c,double r,ephemeris::Frame frame,const InverseLens& lens,int index,int parts):
        stride((c.w+packet-1)/packet),head(stride*((c.h+rows-1)/rows),-1){
        const D eye{c.nearEye[0],c.nearEye[1],c.nearEye[2]};
        const V axis=lightVector(frame.forward(eye.length()>0?eye.unit():D{0,0,-1}));
        const V forward=lightVector(frame.forward(point(c.forward)));
        const V right=lightVector(frame.forward(point(c.right))),up=lightVector(frame.forward(point(c.up)));
        // Meridian and Nadir are separated by 0.057 parsec. Preserve
        // finite foreground-star distances across the interstellar route.
        constexpr double pcInMm=3.0856775814913673e10;
        const V origin=lightVector(frame.forward(point(c.pos)-point(meridian.pos))*(1./pcInMm));
        const float focal=.5f*c.h/c.tanHalf;
        const float cosLimit=1.f/std::sqrt(1.f+(std::pow(c.w*.5f+2,2)+std::pow(c.h*.5f+2,2))/(focal*focal));
        const F z0=dot(axis,forward),x0=dot(axis,right),y0=dot(axis,up);
        const Shift shift(r);
        // The two higher images each fit nearly the whole catalogue
        // around the capture cone. Avoid reallocations within that ring.
        const auto& input=packets();
        const size_t first=input.size()*index/parts,end=input.size()*(index+1)/parts;
        const size_t count=(end-first)*packet;
        sources.reserve(count*5/2);links.reserve(count*6);
        for(size_t group=first;group<end;group++){
            const auto& src=input[group];
            const V ray=src.position-origin*src.inverseDistance;
            const F inverseSquare=1/hi(1.e-8f,dot(ray,ray));
            const V source=ray*sqrtF(inverseSquare);
            const V energy=shift.apply(src.energy,src.temperatureBin)*inverseSquare;
            const F z=dot(axis,source);
            const V transverse=source-axis*z;
            const F st=hi(1.e-9f,len(transverse)),inv=1/st;
            const F q=(.5f*InverseLens::bins)*st/sqrtF(1+absF(z));
            const F address=sel(z<0,InverseLens::bins-q,q);
            const F f=dot(transverse,forward),h=dot(transverse,right),v=dot(transverse,up);
            const I i=toI(lo(address,InverseLens::bins-1));
            const F fraction=address-toF(i);
            const I indices=muli(i,3);
            auto load=[&](const float* p){
#ifdef __AVX512F__
                return _mm512_i32gather_ps(indices,p,4);
#else
                return _mm512_i32gather_ps(p,indices,4);
#endif
            };
            auto sample=[&](const float* p){return mix(load(p),load(p+3),fraction);};
            for(int order=0;order<InverseLens::orders;order++){
                const float* p=lens.samples[order];
                const F cs=sample(p),sn=sample(p+1);
                const F k=(order&1?-sn:sn)*inv;
                const F front=z0*cs+f*k;
                if(!any(front>cosLimit))continue;
                const F scale=focal/hi(cosLimit,front);
                const F x=.5f*c.w+scale*(x0*cs+h*k);
                const F y=.5f*c.h-scale*(y0*cs+v*k);
                const F amp=absF(k)*sample(p+2);
                const F exposure=sq(scale)*scale*(1.f/focal)*amp;
                // Below a tenth of an 8-bit step even at the PSF peak.
                const auto live=(front>cosLimit)&(x> -1.5f)&(y> -1.5f)&(x<c.w+1.5f)&(y<c.h+1.5f)&
                                 (exposure*maxComp(energy)>3.e-7f);
#ifdef __AVX512F__
                unsigned bits=live;
#else
                unsigned bits=_mm512_movemask_ps(live.v);
#endif
                if(!bits)continue;
                const V power=energy*exposure;
                while(bits){
                    const int j=__builtin_ctz(bits);
                    deposit(c,x.v[j],y.v[j],{power.x.v[j],power.y.v[j],power.z.v[j]});
                    bits&=bits-1;
                }
            }
        }
    }

    inline V light(int x,int y,F centers,V points=V(0))const{
        const int addr=stride*(y/rows)+x/packet;
        for(int p=head[addr];p>=0;p=links[p].previous){
            const auto& star=sources[links[p].star];
            const F u=stellar::aperture(centers+(x-star.x));
            const F v=stellar::aperture(y+.5f-star.y);
            points=points+V(star.energy)*(u*v);
        }
        return points;
    }
    struct Pixel {
        const std::unique_ptr<BeamPlate>* plate;
        int x,y;
        F centers;
        V points;
        bool ready=false;
        inline V sample(){
            if(!ready){
                // deposit() prepends. Walk partitions in reverse to preserve
                // the exact original sum regardless of scheduling order.
                for(int i=partitions-1;i>=0;i--)points=plate[i]->light(x,y,centers,points);
                ready=true;
            }
            return points;
        }
    };
};
}
