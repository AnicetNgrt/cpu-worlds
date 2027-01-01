#pragma once
#include "parts.hpp"
#include "null-rays.hpp"
#include "catalogue.hpp"
#include "transport.hpp"
#include "lensed-stars.hpp"
#include <memory>
#include <mutex>
#include <atomic>

// Optical transfer in the local static tetrad of a non-rotating hole.
// No screen-space warp. Each camera ray samples the same three universal
// functions of its constants of motion. All radii are in Schwarzschild
// units and times in light-crossing units of that radius.
namespace peri::gr {
constexpr int lanes=sizeof(F)/sizeof(float);
inline F fetch(const float* src,I i){
#if defined(__AVX512F__)
    return _mm512_i32gather_ps(i,src,4);
#else
    return _mm512_i32gather_ps(src,i,4);
#endif
}
struct Values { F phi,t; };
template<int W,int H> inline Values query(const Grid<W,H>& a,F x,F y=0){
    F X=sat(x)*W,Y=sat(y)*H;
    I i=toI(lo(W-1,X)),j=toI(lo(std::max(H-1,0),Y));
    F fx=X-toF(i),fy=Y-toF(j);
    I q=addi(i,muli(j,W+1));
#if defined(__AVX512F__)
    if constexpr(W>=15){
        // The middle ray suggests a 16-knot window. Test the unsigned
        // offset of every ray against 14 to leave room for i+1. The
        // second row, when present, ends at most at the final knot.
        // Look up all requested endpoints in the same contiguous run
        // only after checking every index. Retain the normal gather on
        // folds, wide fields and strong scattering near the photon orbit.
        constexpr int end=(W+1)*(H?H:1);
        int middle;
        std::memcpy(&middle,reinterpret_cast<const char*>(&q)+8*sizeof(int),sizeof(int));
        const int start=std::clamp(middle-7,0,end-16);
        const I first=_mm512_sub_epi32(q,ivec(start));
        if(!_mm512_cmp_epu32_mask(first,ivec(14),_MM_CMPINT_GT)){
            const I next=addi(first,ivec(1));
            auto linear=[&](const std::vector<float>& values){
                auto row=[&](int n){
                    const auto v=_mm512_loadu_ps(values.data()+start+n);
                    return mix(_mm512_permutexvar_ps(first,v),_mm512_permutexvar_ps(next,v),fx);
                };
                const F l=row(0);
                if constexpr(!H)return l;
                return mix(l,row(W+1),fy);
            };
            return {linear(a.angle),linear(a.time)};
        }
    }
#endif
    auto interp=[&](const auto& v){
        auto row=[&](I n){return mix(fetch(v.data(),n),fetch(v.data(),addi(n,ivec(1))),fx);};
        F l=row(q);
        if constexpr(!H)return l;
        return mix(l,row(addi(q,ivec(W+1))),fy);
    };
    return {interp(a.angle),interp(a.time)};
}
struct Rotation{F c,s;};
inline Rotation rotate(F a){
    // Split pi for range reduction. Taylor evaluated only on [-pi/2,pi/2].
    F q=floorF(a*.31830988618379f+.5f);
    F x=(a-q*3.141592741012573242f)+q*8.742278e-8f;
    F p=sq(x),sign=1-4*frac(q*.5f);
    F s=x*(1+p*(-.16666666667f+p*(.008333333333f+p*(-.000198412698f+
            p*(.00000275573192f+p*(-.0000000250521084f+p*.000000000160590f))))));
    F c=1+p*(-.5f+p*(.041666666667f+p*(-.0013888888889f+
            p*(.0000248015873f+p*(-.000000275573192f+p*.000000002087676f)))));
    return {sign*c,sign*s};
}
inline F polar(F y,F x){
    // atan2(y,x) on the upper half plane.
    F a=absF(x),q=lo(y,a)/hi(1.e-16f,hi(a,y));
    auto steep=q>.41421356237f;
    F t=sel(steep,(q-1)/(q+1),q),u=sq(t);
    F z=t*(1+u*(-1.f/3+u*(1.f/5+u*(-1.f/7+u*(1.f/9+
             u*(-1.f/11+u*(1.f/13+u*(-1.f/15))))))));
    z=sel(steep,z+.7853981634f,z);
    z=sel(y>a,1.57079632679f-z,z);
    return sel(x<0,3.14159265359f-z,z);
}
inline F logarithm(F z){
#if defined(__AVX512F__)
    I i=_mm512_castps_si512(z.v);
    F m=_mm512_castsi512_ps(_mm512_or_si512(_mm512_and_si512(i,ivec(0x007fffff)),ivec(0x3f800000)));
#else
    I i=_mm512_castps_si512(z.v);
    F m=_mm512_castsi256_ps(_mm512_or_si512(_mm512_and_si512(i,ivec(0x007fffff)),ivec(0x3f800000)));
#endif
    F t=(m-1)/(m+1),s=sq(t);
    return (toF(shr(i,23))-127)*.69314718056f+2*t*(1+s*(1.f/3+s*(.2f+s*(1.f/7+s*(1.f/9+s/11)))));
}
// Zero-torque circular Schwarzschild thin disk. Normalize the peak of
// the Page-Thorne flux law, then apply gravitational and kinematic shift
// to the actual color temperature. B_nu / nu^3 is conserved on the ray.
// Passbands are three narrow visible bands with a D65-like white balance.
struct Spectrum {
    static constexpr int bins=1024;
    float profile[bins+1],red[bins+1],green[bins+1],blue[bins+1];
    IN_AIR Spectrum()
#ifdef PART_AIR
    {
        constexpr double tmax=4320;
        double peak=0;
        for(int i=0;i<=bins;++i){
            double x=std::sqrt(2*(inner+(outer-inner)*i/bins)),a=std::sqrt(3.),b=std::sqrt(6.);
            double q=x-b-a*.5*std::log((x-a)*(b+a)/((x+a)*(b-a)));
            profile[i]=float(std::max(0.,q/(std::pow(x,4)*(x*x-3))));
            peak=std::max(peak,double(profile[i]));
            auto band=[&](double lambda){
                double k=1.4387768775e7/lambda,T=20000.*i/bins;
                return float(T>400?std::expm1(k/6400)/std::expm1(k/T):0);
            };
            red[i]=band(642);green[i]=band(542);blue[i]=band(453);
        }
        for(float& val:profile)val=float(tmax*std::sqrt(std::sqrt(val/peak)));
    }
#else
    ;
#endif
    inline F sample(const float* p,F u)const{
        F a=bins*sat(u);I i=toI(lo(a,bins-1));
        return mix(fetch(p,i),fetch(p,addi(i,ivec(1))),a-toF(i));
    }
    inline F temperature(F r)const{return sample(profile,(r-inner)*(1/(outer-inner)));}
    inline V light(F temp)const{
        F q=temp*(1.f/20000);
        return V(sample(red,q),sample(green,q),sample(blue,q));
    }
};
inline const Spectrum& spectrum(){static const Spectrum c;return c;}
// Two interleaved histories advected on circular orbits. Full differential
// rotation can shear a feature indefinitely, so retire it continuously
// while an independent family of eddies develops. No wrap in radius or azimuth.
inline F turbulent(F r,F u,F cosAz,F sinAz,F omega,F localTime,F footprint){
    const F large=smooth(2.3f,.62f,15.3f*footprint*u);
    if(!any(large>0))return .052f;
    F phase=localTime*(1.f/58),a=floorF(phase),t=phase-a;
    F logr=logarithm(r);
    // Both histories have the same projected support. Whole-octave
    // rejects avoid hashing invisible eddies along demagnified rays.
    const F medW=smooth(1.7f,.45f,54.f*footprint*u),fineW=smooth(1.53f,.36f,158*footprint*u);
    const F thinW=smooth(1.39f,.39f,398*footprint*u),subW=smooth(1.42f,.42f,891*footprint*u);
    auto field=[&](F epoch,F offset){
        auto rot=rotate(omega*(offset*58));
        F x=cosAz*rot.c+sinAz*rot.s,y=sinAz*rot.c-cosAz*rot.s;
        F id=toF(shr(hash(toI(epoch)),20))*.1365f;
        V origin=V(x*3.47f+id,y*3.47f-id*.413f,logr*15.3f+id*.341f);
        F broad=noise(origin);
        F med=0,fine=0,thin=0,sub=0;
        if(any(medW>0))med=noise(V(y*10.34f+id,logr*54.3f+1.93f*broad+id,x*10.34f))*medW;
        if(any(fineW>0))fine=noise(V(x*26.f+id,logr*158.f-2.67f*med+3.4f*broad,y*26.f+id))*fineW;
        if(any(thinW>0))thin=noise(V(y*62.f+id,x*62.f,logr*398.f-2.9f*fine+3.11f*med+8.f*broad))*thinW;
        if(any(subW>0))sub=noise(V(logr*891.f+5.f*med-4.1f*thin,id+x*143.f,y*143.f))*subW;
        F f=.73f*broad+.535f*med+.386f*fine+.247f*thin+.163f*sub;
        return f+.263f*(f*f-.265f);
    };
    auto blend=rotate(t*1.57079632679f);
    return mix(.052f,blend.c*field(a,t)+blend.s*field(a+1,t-1),large);
}
// The interstellar route begins in the Meridian chart. Do not select
// the nearest planet in a float coordinate system at 11,900 AU.
inline ephemeris::Light binaryAt(const Camera& c,const ephemeris::Pose& origin){
    using D=ephemeris::Vector;
    D local=D{c.pos.x,c.pos.y,c.pos.z}-D{meridian.pos.x,meridian.pos.y,meridian.pos.z};
    const D eye=origin.center+origin.local.forward(local)*1.e6;
    return ephemeris::observe({eye,origin.local},ephemeris::stars(c.preciseTime()));
}
struct IntegratedDisk {V flux;float weight;};
struct Observer {
    V normal,E,U,W;
    float r,u,v,t0,height,starlight=1;
    ephemeris::Frame axes;
    LightTransport::Binary sources;
    explicit Observer(const Camera& c):Observer(c,ephemeris::position(5,c.preciseTime())){}
    Observer(const Camera& c,const ephemeris::Pose& origin):
        axes(ephemeris::enabled()?origin.local:ephemeris::Frame{{1,0,0},{0,1,0},{0,0,1}}),
        sources(binaryAt(c,origin)){
        const auto* eye=c.nearEye;
        double metres=std::hypot(eye[0],eye[1],eye[2]);
        E=metres>0?V(eye[0]/metres,eye[1]/metres,eye[2]/metres):V(0,0,-1);
        normal=norm(V(.14f,.977f,-.09f));
        U=norm(cross(normal,V(0,0,1))); W=cross(normal,U);
        r=float(std::max(closest,metres/radiusMm));u=1/r;v=1/std::sqrt(1-u);
        // Keep the eye-to-apsis constant out of the hot loop.
        t0=float(c.preciseTime()/lightSeconds-double(r)-std::log(double(r)-1));
        height=dot(normal,E).v[0];
    }
    template<bool pupil=false,bool plane=false> V trace(const Maps& maps,V d,F pixel,V veil=V(0),
                 BeamPlate::Pixel* image=nullptr,const IntegratedDisk* distant=nullptr,F* bandwidth=nullptr)const
#ifdef PART_GIANT
    {
        const auto& a=geometry();
        F mu=dot(E,d);
        V l=cross(E,d);
        F normL=hi(len(l),1.e-13f);
        l=l*(1/normL);
        V p=cross(l,E);
        // The impact-plane quadrature supplies a transverse vector
        // in Schwarzschild units, avoiding cancellation when d ~ -E.
        F y=plane?normL/r:normL*v,b=plane?normL:r*y;
        if constexpr(plane)mu=-sqrtF(1-sq(y/v));
        F delta=1-float(critical)/b;
        auto scatter=delta>0;
        auto escaping=(mu>0)|scatter;
        F k=b/(b+3);
        auto eye=query(a.camera,absF(mu),u*float(closest));
        F phi0=eye.phi*y;
        auto bend=query(a.tangent,sqrtF(sqrtF(delta)));
        F phi=sel(mu>0,phi0,2*bend.phi-phi0);
        const auto& spectrum=gr::spectrum();
        F trans(1);
        V sum(0);
        if(any((b<24.f)&((mu<0)|(F(r)<float(outer))))){
            F perp=dot(normal,p),j=dot(normal,l)*b;
            float head=std::max(1.e-8f,std::abs(height));
            F adjacent=(height<0?perp:-perp);
            F beta=polar(head,adjacent);
            V axis=(E*adjacent+p*head)*(1/sqrtF(sq(adjacent)+sq(F(head))));
            F ca=dot(axis,U),sa=dot(axis,W);
            F footprint=hi(.00008f,r*pixel);
            for(int order=0;order<5;order++,beta=beta+float(pi)){
                F advance=phi0+beta;
                auto back=scatter&(advance>bend.phi);
                F angle=sel(mu>0,phi0-beta,sel(back,2*bend.phi-advance,advance));
                F z=angle/k;
                auto visit=(z>0)&(z<float(zSpan))&(b<24.f)&(trans>.0002f);
                if(!any(visit)){
                    if(!any((angle>0)&(b<24.f)&(trans>.0002f)&scatter))break;
                    continue;
                }
                auto radial=query(a.in,z*(1.f/float(zSpan)),k);
                F ir=radial.phi/(b+3);
                auto hit=visit&(ir>float(1/outer))&(ir<float(1/inner));
                if(!any(hit))continue;
                ir=lo(1.f/float(inner),hi(1.f/float(outer),ir));
                F radius=1/ir;
                F gasTime=radial.t*b*k-radius-logarithm(radius-1);
                // Emission precedes reception. At a second-side intersection
                // the trajectory has crossed the apsis before hitting the disk.
                F origin=b*y*eye.t;
                F epoch=t0+origin+sel(back,gasTime-2*b*bend.t,-gasTime);
                if(any(mu>0)){
                    F observer=r+std::log(r-1);
                    epoch=sel(mu>0,t0+2*observer-origin+gasTime,epoch);
                }
                F omega=sqrtF(.5f*cube(ir));
                F shift=v*sqrtF(1-1.5f*ir)/hi(.04f,1+omega*j);
                // Across a winding the outgoing angle diverges as
                // -log(b-b_crit). Convert its derivative to the source
                // radius using |dr/dphi|=r^2 sqrt(1-(b/r)^2(1-1/r))/b.
                // Apply the resulting bandwidth even to the largest
                // eddies when a single pixel spans several of them.
                F smear=hi(.00016f,footprint);
                if(order&&!pupil){
                    F dr=radius*radius*sqrtF(1-sq(b*ir)*(1-ir))/hi(.0001f,b);
                    // Launch azimuth changes the disk crossing angle
                    // beta most rapidly near an edge-on approach.
                    const F radial=mask(mu/(.0005f+absF(b-float(critical))),back);
                    const F angular=(head*j)/hi(1.e-14f,sq(b)*(head*head+sq(perp)));
                    // The pixel's standard deviation is width/sqrt(12).
                    const F scale=.288675135f*v*dr*sqrtF(sq(radial)+sq(angular));
                    smear=smear*(1+scale);
                    if(bandwidth){
                        F unresolved=smooth(.014f,.061f,smear*ir);
                        *bandwidth=hi(*bandwidth,mask(unresolved*trans,hit));
                    }
                }
                F grain=pupil?F(.145f):turbulent(radius,ir,order&1?-ca:ca,order&1?-sa:sa,omega,epoch,smear);
                F temp=shift*spectrum.temperature(radius)*hi(.53f,1+.217f*grain);
                // Orthogonal photon momentum at the equatorial crossing.
                // j is axial angular momentum. The complementary part
                // sqrt(b^2-j^2) controls the comoving emission cosine.
                F limb=sat(sqrtF(sq(b)-sq(j))*ir*shift/v);
                F alpha=mask(smooth(3,3.14f,radius)*smooth(22,16.2f,radius),hit);
                V light=spectrum.light(temp)*(.48f+.92f*limb);
                sum=sum+light*(trans*alpha);
                trans=trans*(1-alpha);
            }
        }
        if constexpr(pupil)return sum;
        V result(0);
        auto beyond=escaping&(trans>.0001f);
        if(any(beyond)){
            auto rot=rotate(sel(beyond,phi,0));
            V remote=norm(E*rot.c+p*rot.s);
            const V global=lightVector(axes.x)*remote.x+lightVector(axes.y)*remote.y+lightVector(axes.z)*remote.z;
            const V diffuse=photometry::diffuse(maps.sky.sample(global,pixel))*starlight;
            const V sky=sources.linear(remote,pixel,diffuse)*(v*v*v*v);
            const V points=image?image->sample()*starlight:V(0);
            result=mask((sky+points)*trans,beyond);
        }
        // The disk spectrum is relative to the 6400 K reference source.
        // Apply its fixed radiance scale, preserving all stellar images
        // in the same linear sum until the common sensor develops it.
        if(distant)sum=distant->weight>=1?distant->flux:mix(sum,distant->flux,distant->weight);
        return (sum*.917f+veil)*3.25f+result;
    }
#else
    ;
#endif
};
// Camera scattering. Integrate the unresolved disk in a wider field than
// the sensor. The input is radiance before the film shoulder. The two
// separable tent filters are small-angle and wide-angle optical wings.
// Every CPU has the entire analytic source, independent of work partition.
struct Veil {
    static constexpr int cw=112,ch=63,pad=12,width=cw+2*pad,height=ch+2*pad,cellCount=width*height;
    float energy[3][cellCount+16]{};
    float diskLight=0;
    Camera cam;
    Veil(const Camera& c,const Observer& eye,const Maps& maps):cam(c){
        // Use the axisymmetric thermal profile for the wide wings. This
        // avoids a flickering low-rate sample of the rapidly orbiting eddies.
        const V v=c.forward,u=c.up,h=c.right;
        F lane;
        for(int i=0;i<lanes;i++)lane.v[i]=i+.5f;
        const float span=c.tanHalf*2;
        for(int j=0;j<height;j++)for(int i=0;i<width;i+=lanes){
            F a=((lane+(i-pad))*(1.f/cw)-.5f)*(span*c.w/c.h);
            V q=norm(v+h*a+u*(span*(.5f-(j-pad+.5f)/ch)));
            V raw=eye.trace<true>(maps,q,F(span/ch));
            std::memcpy(energy[0]+j*width+i,&raw.x.v,sizeof(F));
            std::memcpy(energy[1]+j*width+i,&raw.y.v,sizeof(F));
            std::memcpy(energy[2]+j*width+i,&raw.z.v,sizeof(F));
        }
        // Integrate the time-averaged thermal image in solid angle,
        // once per complete optical field, before the wing convolution.
        // Taper only outside the camera aperture into the padded margin.
        auto support=[](int x,int n){
            double t=std::min(1.,(std::min(x,n-1-x)+.5)/pad);
            return t*t*(3.-2.*t);
        };
        double integral=0.;
        const double cell=double(span)/ch;
        for(int j=0;j<height;j++)for(int i=0;i<width;i++){
            const double x=cell*(i+.5-.5*width),y=cell*(j+.5-.5*height);
            const double q=1.+x*x+y*y;
            const int p=j*width+i;
            const double l=.2126*energy[0][p]+.7152*energy[1][p]+.0722*energy[2][p];
            integral+=l*support(i,width)*support(j,height)/(q*std::sqrt(q));
        }
        diskLight=float(integral*(3.25*cell*cell/(2*pi)));
        float scratch[cellCount],near[cellCount];
        for(auto& channel:energy){
            auto low=[&](int radius){
                for(int y=0;y<height;y++)for(int x=0;x<width;x++){
                    float sum=0;
                    for(int i=-radius;i<=radius;i++)
                        sum+=channel[width*y+std::clamp(x+i,0,width-1)];
                    scratch[y*width+x]=sum/(2*radius+1);
                }
                for(int y=0;y<height;y++)for(int x=0;x<width;x++){
                    float sum=0;
                    for(int i=-radius;i<=radius;i++)
                        sum+=scratch[width*std::clamp(y+i,0,height-1)+x];
                    channel[y*width+x]=sum/(2*radius+1);
                }
            };
            low(1);low(1);std::memcpy(near,channel,sizeof(near));low(4);low(4);
            for(int i=0;i<cellCount;i++)channel[i]=.052f*near[i]+.031f*channel[i];
        }
    }
    // Interpolate the scan line vertically once. At 1080p a whole
    // packet spans at most two horizontal cells. Broadcast their
    // three adjacent endpoints instead of twelve gathers per packet.
    struct Scan {
        float values[3][width];
        float step;
        void begin(const Veil& src,int y){
            step=float(cw)/src.cam.w;
            const float Y=pad-.5f+(y+.5f)*(float(ch)/src.cam.h);
            const int j=int(Y);
            const float w=Y-j;
            for(int band=0;band<3;band++){
                const float* p=src.energy[band]+j*width;
                for(int i=0;i<width;i++)values[band][i]=p[i]+(p[i+width]-p[i])*w;
            }
        }
        inline V light(F x)const{
            const F X=lo(width-2.f,F(pad-.5f)+x*step);
            const I i=toI(X);
            const F u=X-toF(i);
            const int first=std::min(width-3,int(X.v[0]));
            if(X.v[lanes-1]>=first+2){
                auto band=[&](const float* p){return mix(fetch(p,i),fetch(p+1,i),u);};
                return V(band(values[0]),band(values[1]),band(values[2]));
            }
            const auto upper=toF(i)>F(first);
            auto band=[&](const float* p){
                p+=first;
                return mix(sel(upper,F(p[1]),F(p[0])),sel(upper,F(p[2]),F(p[1])),u);
            };
            return V(band(values[0]),band(values[1]),band(values[2]));
        }
    };
};
// When a pixel subtends several Schwarzschild radii, even four eye
// samples can miss the entire emitting region. Integrate the same null
// geodesics on the impact plane and deposit their solid angles instead.
// The impact-plane quadrature has no pixel alignment or absolute range
// cutoff. The handoff is a smooth function of the optical footprint.
struct DistantDisk {
    static constexpr int n=96,extent=64,stride=extent+2*lanes;
    float light[3][stride*extent]{};
    int left=0,top=0;
    float weight=0;
    static inline float kernel(float x){
        const float u=std::max(0.f,2.f-std::abs(x)),v=std::max(0.f,1.f-std::abs(x));
        return (u*u*u-4*v*v*v)*(1.f/6);
    }
    static inline std::unique_ptr<DistantDisk> project(const Camera& c,const Observer& eye,const Maps& maps){
        const V axis=-eye.E;
        const float focal=.5f*c.h/c.tanHalf;
        const float front=dot(axis,V(c.forward)).v[0];
        const float scale=eye.r*eye.v;
        const float pixel=scale*front*front/focal;
        if(front<=0||pixel<=1.05f)return {};
        const float cx=.5f*c.w+focal*dot(axis,V(c.right)).v[0]/front;
        const float cy=.5f*c.h-focal*dot(axis,V(c.up)).v[0]/front;
        if(cx<=-extent*.5f||cx>=c.w+extent*.5f||cy<=-extent*.5f||cy>=c.h+extent*.5f)return {};
        auto result=std::make_unique<DistantDisk>();
        result->left=int(std::floor(cx))-extent/2;
        result->top=int(std::floor(cy))-extent/2;
        result->weight=smooth(1.05f,2.35f,pixel).v[0];
        // Pick a regular transverse basis even on polar approaches.
        const V side=norm(cross(axis,std::abs(eye.height)<.97f?eye.normal:eye.U)),up=cross(side,axis);
        constexpr float db=48.f/n;
        F lane;
        for(int i=0;i<lanes;i++)lane.v[i]=i+.5f;
        for(int j=0;j<n;j++)for(int i=0;i<n;i+=lanes){
            const V q=side*((lane+(i-n/2))*db)+up*((j+.5f-n/2)*db);
            if(!any(dot(q,q)<24.f*24.f))continue;
            const V thermal=eye.trace<true,true>(maps,q,pixel);
            const F cosEye=sqrtF(1-dot(q,q)*(1/(scale*scale)));
            const V ray=axis*cosEye+q*(1/scale);
            const F z=hi(.00001f,dot(ray,V(c.forward)));
            // dOmega/dbx dby = 1/(scale^2 cosEye). Divide by the
            // pixel's projected solid angle z^3/focal^2.
            const F power=sq(F(focal*db/scale))/(cosEye*cube(z));
            const F x=(.5f*c.w-result->left)+focal*dot(ray,V(c.right))/z;
            const F y=(.5f*c.h-result->top)-focal*dot(ray,V(c.up))/z;
            for(int k=0;k<lanes;k++){
                if(!(thermal.x.v[k]>0))continue;
                const int ix=int(std::floor(x.v[k]-1.5f)),iy=int(std::floor(y.v[k]-1.5f));
                if(ix<0||iy<0||ix+3>=extent||iy+3>=extent)continue;
                float row[4];
                for(int b=0;b<4;b++)row[b]=power.v[k]*kernel(ix+b+.5f-x.v[k]);
                for(int a=0;a<4;a++){
                    const float t=kernel(iy+a+.5f-y.v[k]);
                    int address=(iy+a)*stride+ix+lanes;
                    for(int b=0;b<4;b++){
                        const float amount=t*row[b];
                        result->light[0][address+b]+=thermal.x.v[k]*amount;
                        result->light[1][address+b]+=thermal.y.v[k]*amount;
                        result->light[2][address+b]+=thermal.z.v[k]*amount;
                    }
                }
            }
        }
        return result;
    }
    inline bool sample(int x,int y,IntegratedDisk& value)const{
        const int i=x-left,j=y-top;
        if(i<=-lanes||i>=extent||j<0||j>=extent)return false;
        int offset=j*stride+i+lanes;
        std::memcpy(&value.flux.x.v,light[0]+offset,sizeof(F));
        std::memcpy(&value.flux.y.v,light[1]+offset,sizeof(F));
        std::memcpy(&value.flux.z.v,light[2]+offset,sizeof(F));
        value.weight=weight;
        return true;
    }
};

// The optical wings and the lensed catalogue are independent of
// the requested image rectangle. Build one immutable optical solution
// for the pose. Only publication is serialized. Concurrent readers can
// retain old solutions and never wait for an unrelated camera's solve.
struct Film {
    Camera camera;
    static constexpr int count=BeamPlate::partitions;
    std::once_flag built[count+1],geometryReady;
    std::atomic<int> next{0};
    std::atomic<bool> ready{false};
    std::unique_ptr<InverseLens> lens;
    std::unique_ptr<Veil> veil;
    std::unique_ptr<BeamPlate> plate[count];
    std::unique_ptr<DistantDisk> distant;
    explicit Film(const Camera& c):camera(c){}
    inline bool same(const Camera& c)const{
        auto eq=[](Vec a,Vec b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
        return camera.w==c.w&&camera.h==c.h&&camera.tanHalf==c.tanHalf&&eq(camera.pos,c.pos)&&eq(camera.forward,c.forward)&&
            eq(camera.right,c.right)&&eq(camera.up,c.up)&&camera.nearEye[0]==c.nearEye[0]&&
            camera.nearEye[1]==c.nearEye[1]&&camera.nearEye[2]==c.nearEye[2];
    }
    IN_GIANT static std::shared_ptr<const Film> get(const Camera& c,const Observer& eye,const Maps& maps)
#ifdef PART_GIANT
    {
        static std::mutex guard;
        static std::shared_ptr<Film> slots[8];
        static unsigned cursor=0;
        std::shared_ptr<Film> film;
        {
            std::lock_guard<std::mutex> lock(guard);
            for(const auto& entry:slots)if(entry&&entry->same(c)){film=entry;break;}
            if(!film)film=slots[(cursor++)&7]=std::make_shared<Film>(c);
        }
        if(film->ready.load(std::memory_order_acquire))return film;
        // The first callers share the solve on existing rendering threads.
        // Each task writes independent storage. A caller that exhausts the
        // queue joins every call_once before publishing the complete film.
        // A single caller thus needs no external task pool or barrier.
        auto solve=[&](int i){
            std::call_once(film->built[i],[&](){
                if(i==count){
                    if(eye.r<144)film->veil=std::make_unique<Veil>(c,eye,maps);
                    film->distant=DistantDisk::project(c,eye,maps);
                    return;
                }
                std::call_once(film->geometryReady,[&](){
                    film->lens=std::make_unique<InverseLens>(eye.r);
                });
                film->plate[i]=std::make_unique<BeamPlate>(c,eye.r,eye.axes,*film->lens,i,count);
            });
        };
        for(;;){
            const int i=film->next.fetch_add(1,std::memory_order_relaxed);
            if(i>count)break;
            solve(i);
        }
        for(int i=0;i<=count;i++)solve(i);
        film->ready.store(true,std::memory_order_release);
        return film;
    }
#else
    ;
#endif
};

// Build the camera-independent geodesic and spectral tables during
// worker initialization, before a traveller enters the outer chart.
inline void prepare(){
    static const bool built=[](){
        (void)geometry();
        (void)spectrum();
        (void)BeamPlate::packets();
        return true;
    }();
    (void)built;
}
// The impact gradient is perpendicular to the photon ring. Project a
// square pixel onto it. Its 1-D density is a trapezoid with plateau
// width a-b and triangular ends. Sample five equal probability strata
// along that axis. Pair the four noncentral rays orthogonally to cover
// both film coordinates. Fixed rotated grids can put several rays at
// the same impact parameter and break a thin winding into dots.
struct RingFootprint {
    V first,second;
    RingFootprint(V axis,V d,V right,V up){
        const V gradient=axis-d*dot(d,axis);
        F x=dot(gradient,right),y=dot(gradient,up);
        const F scale=1/sqrtF(hi(1.e-14f,x*x+y*y));
        x=x*scale;y=y*scale;
        const F a=hi(absF(x),absF(y)),b=lo(absF(x),absF(y));
        auto quantile=[&](float t){
            return sel(b>2*(.5f-t)*a,(a+b)*.5f-sqrtF(2*a*b*(.5f-t)),a*t);
        };
        const V radial=right*x+up*y,tangent=right*y-up*x;
        const F m=quantile(.2f),n=quantile(.4f);
        first=radial*m+tangent*n;
        second=radial*n-tangent*m;
    }
};
template<class Sensor,class Crew>
inline void draw(const Maps& maps,const Camera& c,int left,int rightEdge,int y0,int y1,
                 uint8_t* rgb,int stride,Sensor sensor,const Crew& vessels){
    Observer cam(c);
    auto film=Film::get(c,cam,maps);
    float lensWeight=std::min(1.f,(144-cam.r)/78);
    // Keep the catalogue calibration continuous at the change of chart.
    // The local disk is an additional luminous source for the same iris.
    if(film->veil)sensor.addLight(film->veil->diskLight*lensWeight);
    cam.starlight=sensor.starlight;
    float pixel=c.tanHalf/c.h;
    const V right=c.right,up=c.up,forward=c.forward;
    F centers;
    for(int i=0;i<lanes;++i)centers.v[i]=2*i+1;
    // The local observer still receives the unmodified geodesic image.
    // Nearby crew are in metres relative to this observer (bit 29).
    // The HUD retains the only marker once a hull falls below resolution.
    Veil::Scan scan;
    for(int y=y0;y<y1;++y){
        if(film->veil)scan.begin(*film->veil,y);
        V line=forward+up*((c.h-2*y-1)*pixel);
        for(int x=left;x<rightEdge;x+=lanes){
            V arg=line+right*((centers+F(2*x-c.w))*pixel);
            V d=norm(arg);
            V glare=film->veil?scan.light(centers*.5f+x)*lensWeight:V(0);
            BeamPlate::Pixel points{film->plate,x,y,centers*.5f,V(0)};
            F cone=2*pixel*dot(d,forward);
            IntegratedDisk disk;
            const auto* distant=film->distant&&film->distant->sample(x,y,disk)?&disk:nullptr;
            F bandwidth(0);
            V energy=cam.trace(maps,d,cone,glare,&points,distant,&bandwidth);
            // Strongly lensed secondary images can have many times the
            // spatial frequency of their source. Integrate the narrow band
            // straddling the capture cone using the centre and four subrays.
            const F impact=len(cross(cam.E,d))*(cam.r*cam.v);
            const F distance=absF(impact-float(critical));
            const F width=hi(bandwidth,mask(smooth(1,.38f,distance/hi(.014f,cam.r*cone*3.1f)),dot(cam.E,d)<0));
            if(any(width>0)){
                const RingFootprint beam(cam.E,d,right,up);
                V sum=energy;
                for(int i=0;i<4;i++){
                    const V offset=i<2?beam.first:beam.second;
                    const V q=norm(arg+offset*(i&1?2*pixel:-2*pixel));
                    // Each stratum covers a fifth of the pixel area.
                    sum=sum+cam.trace(maps,q,cone*.4472135955f,glare,&points,distant);
                }
                energy=sel(width>0,mix(energy,sum*.2f,width),energy);
            }
            V color(sqrtF(energy.x),sqrtF(energy.y),sqrtF(energy.z));
            F opaque=1.e7f;
            if(vessels)vessels->draw(x,y,d,cone,color,opaque);
            sensor.capture(rgb+((y-y0)*stride+x-left)*3,color,x,y,std::min(lanes,c.w-x));
        }
    }
}
}
