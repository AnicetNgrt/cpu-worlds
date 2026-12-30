#pragma once
#include "maps.hpp"
#include "terrace.hpp"
#include "plate-store.hpp"
#include "paleo-store.hpp"
#include "catchment.hpp"
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>
#include "spectrum.hpp"
#include <algorithm>
#include <stdexcept>
#include <type_traits>
#include "crater.hpp"
#include "fragments.hpp"
#include "sea-phase.hpp"
#include "wind-fronts.hpp"
namespace peri::geo {
constexpr int pitchX=501125321,pitchY=1136930381;
constexpr float oneBit=1.f/2147483648.f;
inline double corner(uint32_t p){
    const auto h=int32_t((p^(p>>15))*0x27d4eb2du);
    return double(h)*oneBit;
}
inline F corner(I p){
    return toF(muli(xori(p,shr(p,15)),0x27d4eb2d))*oneBit;
}
constexpr int pitchZ=1720413743;
#include "shelves.hpp"
#include "fracture.hpp"
#include "scarps.hpp"
struct SampleD {double h,u,v,w;};
inline SampleD scalar(int kind,uint32_t seed,double x,double y,double z,double* raw=nullptr){
    double a=corner(seed),b=corner(seed+pitchX),c=corner(seed+pitchY),d=corner(seed+pitchX+pitchY);
    if(kind==3||kind==4){
        double s=kind==4?3.78+.62*d:5.29+1.91*d;
        double dx=(x-.5-.17*a)*s,dy=(y-.5-.17*b)*s,dz=(z-.5-.17*c)*s;
        double p0=.63*dx+.79*dy-.32*dz,p1=.71*dz-.47*dx+.21*dy;
        double facet=kind==4?0.:.29*std::abs(p0)+.18*std::abs(p1);
        double q=std::max(0.,1-dx*dx-dy*dy-dz*dz-facet);
        double h=kind==4?q*(3.46-q*4.31):q*(1.54-.54*q)*(.71-.29*d);
        double slope=(q>0?-2*s:0.)*(kind==4?3.46-8.62*q:(1.54-1.08*q)*(.71-.29*d));
        if(kind==3){
            double a=std::copysign(.145,p0),b=std::copysign(.09,p1);
            dx+=.63*a-.47*b;dy+=.79*a+.21*b;dz+=-.32*a+.71*b;
        }
        return {h,slope*dx,slope*dy,slope*dz};
    }
    seed+=pitchZ;
    double e=corner(seed),f=corner(seed+pitchX),g=corner(seed+pitchY),h=corner(seed+pitchX+pitchY);
    double u=x*x*(3-2*x),v=y*y*(3-2*y),w=z*z*(3-2*z);
    double p0=a+(b-a)*u,q0=c+(d-c)*u,p1=e+(f-e)*u,q1=g+(h-g)*u;
    double h0=p0+(q0-p0)*v,h1=p1+(q1-p1)*v;
    double value=h0+(h1-h0)*w;
    if(raw)*raw=value;
    double a0=(b-a)+(d-c-(b-a))*v,a1=(f-e)+(h-g-(f-e))*v;
    double du=6*x*(1-x)*(a0+(a1-a0)*w);
    double dv=6*y*(1-y)*((q0-p0)+(q1-p1-(q0-p0))*w);
    double dw=6*z*(1-z)*(h1-h0);
    if(kind<=-3){
        auto shape=kind<=-6?scarp::fault<true>(kind,a,b,c,d,e,f,g,h,x,y,z,value,du,dv,dw):
                            shelves::breakage<true>(kind,a,b,c,d,e,f,g,h,x,y,z,value,du,dv,dw);
        return {shape.height,shape.x,shape.y,shape.z};
    }
    if(kind==-2){
        double nx=.71*a+.24,ny=.76*b-.14,nz=.83*c+.09;
        double dx=x-.5,dy=y-.5,dz=z-.5;
        double radius=4.11*(dx*dx+dy*dy+dz*dz);
        double cutoff=std::clamp(1-radius,0.,1.);
        double end=cutoff*cutoff*(3-2*cutoff);
        double edge=-49.32*cutoff*(1-cutoff);
        double p=dx*nx+dy*ny+dz*nz+.132*d+.27*dx*dz;
        double dist=std::sqrt(p*p+.000064),r=(dist-.047)/.041,t=dist/.038;
        double ridge=std::max(0.,1-r*r),trough=std::max(0.,1-t*t);
        double slab=.198*ridge*ridge-.218*trough*trough;
        double power=(-.792*r*ridge/.041+.872*t*trough/.038)*p/dist*end;
        double normal=slab*edge;
        return {.271*value+slab*end,
                .271*du+normal*dx+power*(nx+.27*dz),
                .271*dv+normal*dy+power*ny,
                .271*dw+normal*dz+power*(nz+.27*dx)};
    }
    if(kind==-1){
        double dist=std::sqrt(value*value+.0004),x=(dist-.083)/.093,y=dist/.063;
        double ridge=std::max(0.,1-x*x),trough=std::max(0.,1-y*y);
        double h=.17*value+.314*ridge*ridge*ridge-.176*trough*trough-.037;
        double s=.17+(-1.884*x*ridge*ridge/.093+.704*y*trough/.063)*value/dist;
        return {h,s*du,s*dv,s*dw};
    }
    if(kind==1){
        double r=std::sqrt(value*value+.0025),s=-1.42*value/r;
        return {.53-1.42*r,s*du,s*dv,s*dw};
    }
    if(kind==2){
        double phase=x+.39*value,t=phase-std::floor(phase+.5);
        double ee=t*(8-16*std::abs(t)),r=ee*(.775+.225*std::abs(ee));
        double s=.183*(8-32*std::abs(t))*(.775+.45*std::abs(ee)),m=.817+.39*s;
        return {.183*r+.817*value,s+m*du,m*dv,m*dw};
    }
    if(kind==5){
        double r=std::sqrt(value*value+.0016),t=std::clamp(1-1.17*r,0.,1.);
        double s=-3.51*t*t*value/r;
        return {t*t*t-.314,s*du,s*dv,s*dw};
    }
    if(kind==6){
        double t=std::clamp((value+.11)*4.8,0.,1.);
        double s=.309+.691*4.8*6*t*(1-t);
        return {.309*value+.691*(t*t*(3-2*t)-.5),s*du,s*dv,s*dw};
    }
    if(kind==7){
        double phase=value*3.1,f=phase-std::floor(phase),t=std::clamp((f-.281)*2.21,0.,1.);
        double s=1+.221*3.1*(2.21*6*t*(1-t)-1);
        return {value+.221*(t*t*(3-2*t)-f),s*du,s*dv,s*dw};
    }
    if(kind==8){
        double r=std::sqrt(value*value+.0009);
        double s=.68-.54*value/r;
        return {.68*value-.54*r+.14,s*du,s*dv,s*dw};
    }
    return {value,du,dv,dw};
}
// The same low-frequency continental plate coordinates feed the
// collision surface and every level of rendered relief. Positive shelves
// preserve the original land. Negative cells deepen into ocean basins.
inline constexpr double basinWeight[4]={1.,.59,.16,.03};
inline constexpr double basinRange=.54,basinEdge=-.32,basinDepth=3200.;
#include "terrane.hpp"
#include "lithosphere.hpp"
#include "paleo.hpp"
#include "arete.hpp"
#include "fan.hpp"
// Convert the constant lattice frame once. Retain the original
// double division and round each component to float only afterward.
struct Projection {
    Vec u,v,w;
    float scale;
};
constexpr Projection frameAt(int id,int k){
    const auto& b=basis[k];
    double w=wavelength[k]<0?-wavelength[k]*planets[id][0]*1.e6:wavelength[k];
    return {{float(b[0]/w),float(b[1]/w),float(b[2]/w)},
            {float(b[3]/w),float(b[4]/w),float(b[5]/w)},
            {float(b[6]/w),float(b[7]/w),float(b[8]/w)},float(1./w)};
}
inline constexpr auto projectionTable=[](){
    std::array<std::array<Projection,octaves>,5> table{};
    for(int id=0;id<5;id++)for(int k=0;k<octaves;k++)table[id][k]=frameAt(id,k);
    return table;
}();
// A unit-variance corner field has less variance at cell centres.
// Match the conditional RMS to its spatial integral. For cubic ease,
// integral ((1-s)^2+s^2) du = 26/35. Three axes are independent.
inline float pigmentation(float x,float y,float z){
    auto energy=[](float v){float q=v*v*(3.f-2.f*v);return 1.f-2.f*q*(1.f-q);};
    return 0.64026234f/std::sqrt(energy(x)*energy(y)*energy(z));
}
inline F powerAxis(F q){return 1-2*q*(1-q);}
// The survey around Ravel predates surface fragmentation. Preserve
// its relief through the graded shoulder and feather the imprint
// into the surrounding fracture field with zero edge slope.
namespace survey {
constexpr double inner=3200.,outer=8000.,frequency=0.722,strength=0.894;
struct Preserve {
    double old;
    Vec gradient;
    static Preserve at(double x,double y,double z){
        const auto& q=terrace::sites[0];
        x-=q.up[0]*q.radius;y-=q.up[1]*q.radius;z-=q.up[2]*q.radius;
        double square=x*x+y*y+z*z;
        if(square>=outer*outer)return {0.,{}};
        if(square<=inner*inner)return {1.,{}};
        double length=std::sqrt(square);
        double t=(outer-length)/(outer-inner);
        double slope=-6.*t*(1.-t)/((outer-inner)*length);
        return {t*t*(3.-2.*t),{float(slope*x),float(slope*y),float(slope*z)}};
    }
};
struct Band {
    F old=0;
    V gradient=V(0);
    inline void at(V p){
        F square=dot(p,p);
        if(!any(square<float(outer*outer)))return;
        F length=sqrtF(square);
        F t=sat((float(outer)-length)*(1.f/float(outer-inner)));
        old=t*t*(3.f-2.f*t);
        gradient=p*((-6.f/float(outer-inner))*t*(1.f-t)/hi(.1f,length));
    }
};
}
// Solid-angle means of bands 2..8 in the continental chart. Where
// two different rock models overlap, the sample owns the interpolation
// weight for the mean, just as it owns the resolved displacement.
inline constexpr float continentalMean[]={.08891756f,-.00025263f,.04768497f,.04703976f,.08887576f,-.02596012f,-.00225957f};
struct Stratum {
    Vec axisU,axisV,axisW,gradient,vertical{};
    float curvature=0;
    float phaseX,phaseY,phaseZ,origin,originTint,scale,amp,wavelengthMeters,originOffset;
    // The local integer cube is a common case across a horizon packet.
    float table[8]{};
    Vec fracturePhase{};
    int32_t prepared=0;
    bool valid=false;
    int32_t salt;
    int kind;
    float margin=0;
    template<bool rooting=false> double setup(int id,int k,double x,double y,double z,double previous,const Vec& prior,const lithosphere::Location* crust=nullptr){
        const auto& b=basis[k];
        double w=wavelength[k]<0?-wavelength[k]*planets[id][0]*1.e6:wavelength[k];
        kind=types[id][k];
        if(kind>=9)previous*=.075;
        double u=(x*b[0]+y*b[1]+z*b[2])/w+.391*previous;
        double v=(x*b[3]+y*b[4]+z*b[5])/w-.277*previous;
        double l=(x*b[6]+y*b[7]+z*b[8])/w+.197*previous;
        double i=std::floor(u),j=std::floor(v),m=std::floor(l);
        uint32_t hash=uint32_t(int64_t(i))*pitchX+uint32_t(int64_t(j))*pitchY+uint32_t(int64_t(m))*pitchZ+
            uint32_t(int(planets[id][3])+k*231)*0x29184e6du;
        SampleD s;
        Vec terrainGrade{};
        float transported=0,primary=0;
        double pigment=0.;
        if(kind>=9){
            double radius=planets[id][0]*1.e6;
            double nx=(x*b[0]+y*b[1]+z*b[2])/radius,ny=(x*b[3]+y*b[4]+z*b[5])/radius,nz=(x*b[6]+y*b[7]+z*b[8])/radius;
            vertical={float(nx),float(ny),float(nz)};curvature=float(w/radius);
            auto impact=(kind>=15?train<true,double>:crater<true,double>)(kind,corner(hash),corner(hash+pitchX),corner(hash+pitchY),corner(hash+pitchX+pitchY),u-i,v-j,l-m,nx,ny,nz);
            s={impact.h,impact.du,impact.dv,impact.dw};
            if(kind>=15){
                // An independent body-centred cubic field carries the
                // fractured substrate. It keeps the same geodesic address
                // below each crater without a finite set of Fourier modes.
                constexpr double rate=survey::frequency;
                double pu=rate*u,pv=rate*v,pw=rate*l;
                double ii=std::floor(pu),jj=std::floor(pv),kk=std::floor(pw);
                pu-=ii;pv-=jj;pw-=kk;
                fracturePhase={float(pu),float(pv),float(pw)};
                uint32_t base=uint32_t(int64_t(ii))*pitchX+uint32_t(int64_t(jj))*pitchY+uint32_t(int64_t(kk))*pitchZ+
                              uint32_t(int(planets[id][3])+k*231)*0x29184e6du+0x3a0c57b9u;
                prepared=int32_t(base);
                valid=false;
                auto raw=arete::crest(base,pu,pv,pw,true);
                constexpr double gain=rate*survey::strength/.434;
                basement::Shape<double> rock{raw.tint*survey::strength,raw.x*gain,raw.y*gain,raw.z*gain};
                auto saved=survey::Preserve::at(x,y,z);
                auto old=basement::terrain<true>(table,nullptr,u,v,l);
                double extra=(old.value-rock.value)*amplitude(id,k);
                if(saved.old==1.)rock=old;
                else if(saved.old>0.){
                    auto blend=[&](double v,double reference){return v+saved.old*(reference-v);};
                    rock={blend(rock.value,old.value),blend(rock.x,old.x),blend(rock.y,old.y),blend(rock.z,old.z)};
                }
                const auto surface=carrier(kind,rock.value);
                float rateChange=float(extra*surface.g);
                terrainGrade={rateChange*saved.gradient.x,rateChange*saved.gradient.y,rateChange*saved.gradient.z};
                s.h+=surface.h;s.u+=surface.g*rock.x;s.v+=surface.g*rock.y;s.w+=surface.g*rock.z;
                impact.deposit+=raw.tint*survey::strength;
            }
            if(kind==14){
                const auto old=scalar(0,hash,u-i,v-j,l-m);
                s.h+=.948*old.h;s.u+=.948*old.u;s.v+=.948*old.v;s.w+=.948*old.w;
            }
            originTint=float(impact.deposit);
        }else s=scalar(kind,hash,u-i,v-j,l-m,&pigment);
        if(crust&&(kind==5||k==2)&&crust->evolved>0){
            auto a=arete::crest(hash,u-i,v-j,l-m,k==2);
            auto steer=[&](double old,double value){return crust->evolved==1?value:old+crust->evolved*(value-old);};
            transported=float((a.h-s.h)*amplitude(id,k));
            primary=float(steer(pigment,a.tint));
            s={steer(s.h,a.h),steer(s.u,a.x),steer(s.v,a.y),steer(s.w,a.z)};
        }
        // Tree eligibility integrates positions on all 17 strata. The
        // finest slope used by a trunk is the 30 m carrier (index 9).
        if constexpr(rooting){
            origin=float(s.h);
            wavelengthMeters=float(w);
            if(k>=10){gradient={};return s.h;}
        }
        phaseX=float(u-i);phaseY=float(v-j);phaseZ=float(l-m);salt=int32_t(hash);
        if(kind<=-3){
            float m=std::min({phaseX,phaseY,phaseZ,1-phaseX,1-phaseY,1-phaseZ});
            float n=std::min({std::abs(phaseX-phaseY),std::abs(phaseX-phaseZ),std::abs(phaseZ-phaseY)});
            margin=.62f*std::min(m,.707f*n);
        }
        origin=float(s.h);
        if(kind<9)originTint=float(pigment);
        if(kind<=-6)originTint*=pigmentation(phaseX,phaseY,phaseZ);
        if(crust&&(kind==5||k==2)&&crust->evolved>0)originTint=primary;
        amp=float(amplitude(id,k));
        float average=spectra[id][k].mean;
        if(crust&&plates::pelagos().bed&&k>=2&&k<=8){
            // Integrate over sphere area, not equally weighted chart
            // pixels. Intermediate folded bands have a nonzero mean.
            average+=float(crust->evolved)*(continentalMean[k-2]-average);
        }
        const auto& chart=projectionTable[id][k];
        originOffset=(origin-average)*amp;scale=chart.scale;wavelengthMeters=float(w);
        auto slope=[&](int a){return float((b[a]*s.u+b[a+3]*s.v+b[a+6]*s.w)*amplitude(id,k)/w);};
        float coupling=float((s.u*.391-s.v*.277+s.w*.197)*amplitude(id,k));
        if(kind>=9)coupling*=.075f;
        gradient={slope(0)+coupling*prior.x,slope(1)+coupling*prior.y,slope(2)+coupling*prior.z};
        if(kind>=15){
            gradient.x+=terrainGrade.x;gradient.y+=terrainGrade.y;gradient.z+=terrainGrade.z;
        }
        if(transported){
            gradient.x+=crust->dm.x*transported;
            gradient.y+=crust->dm.y*transported;
            gradient.z+=crust->dm.z*transported;
        }
        axisU=chart.u;axisV=chart.v;axisW=chart.w;
        return s.h;
    }
};
#include "watershed.hpp"
#include "nursery.hpp"
struct RiverAtlas;
namespace skylight {struct Dome;}
namespace igneous {struct AshShadow;}
namespace beacons {struct Bin;}
// A world-anchored boundary sample shared by displacement and shading.
// The vector first moment distinguishes incoming waves travelling with or
// against the open channel. Distance is in physical metres.
struct Anchorage {
    F action=1.f,range=64.f,coupling=0.f;
    V first=V(0),out=V(0);
    F wake=0.f,force=0.f,turbulence=0.f;
    F jet=0.f,jetAge=0.f,crossJet=0.f;
    V wakeGradient=V(0);
};
namespace littoral {struct ShorePatch;}
struct WaterBoundary {
    void* data=nullptr;
    Anchorage (*sample)(const void*,V,F)=nullptr;
    explicit operator bool()const{return sample!=nullptr;}
};
struct Frame {
    WaterBoundary boundary{};
    const littoral::ShorePatch* waterSheet=nullptr;
    const skylight::Dome* dome=nullptr;
    const beacons::Bin* emitters=nullptr;
    const igneous::AshShadow* ashShadow=nullptr;
    float now=0;
    Vec shutter{};
    const RiverAtlas* riverImage=nullptr;
    const WindFronts* wind=nullptr;
    hydro::Chart chart;
    bool radialProfile=false;
    float riverWet=0,riverCover=0,riverMargin=1.e6f,bedOffset=0;
    double riverTime=0;
    float plunge=0,riverJet=0;
    float lakeStage=0;
    Vec riverSlope{},riverCourse{};
    int id;
    float r,eye,altitude,raw,level,clearance,low,high;
    Vec up;
    float projection=0.f;
    // Source wavelengths are calibrated in metres per conical sample.
    // 1080/1.386 maps the legacy nominal aperture to unity.
    float catchmentScale()const{return projection>0.f?pixelScale()*.469f:1.f;}
    float pixelScale()const{return projection>0.f?projection*(1080.f/1.386f):1.f;}
    double scalarHeight;
    float shelf=0, headroom=0;
    terrane::Rise rise{};
    lithosphere::Location crust{};
    fan::Coordinates eroded{};
    Stratum layers[octaves];
    // Near the eye, evaluating a mountainous layer as the difference
    // of two kilometre-scale single precision samples loses millimetres.
    // Carry a quadratic differential of the original warped height.
    // Compute the second derivative once per viewpoint from symmetric
    // gradients, using the same scalar evaluation as ground contact.
    static constexpr int curveCount=6;
    struct Curve {Vec dx,dy,dz,slope;float inner,outer;};
    // On a steep cooled ledge the ramp grade is continuous, but its
    // curvature jumps. Differentiate the smooth carrier instead.
    static Vec carrierGrade(const Stratum& l){
        float t=std::clamp((l.originTint+.11f)*4.8f,0.f,1.f);
        float inv=1.f/(.309f+.691f*4.8f*6.f*t*(1-t));
        return {l.gradient.x*inv,l.gradient.y*inv,l.gradient.z*inv};
    }
    Curve profile[curveCount]{};
    bool quadratics=false;
    void calibrate(double x,double y,double z){
        // Above this conservative shell, even the nearest summit
        // lies beyond the interpolation support of the longest band.
        quadratics=(id>=2||(id==0&&crust.evolved==1.))&&altitude<22200.f;
        if(!quadratics)return;
        if(id==0)crust.prepare();
        struct Reuse {int body=-1;double x=0,y=0,z=0;Curve profiles[curveCount];};
        static thread_local Reuse known;
        if(known.body==id&&known.x==x&&known.y==y&&known.z==z){
            std::copy_n(known.profiles,curveCount,profile);
            return;
        }
        const double r=planets[id][0]*1.e6;
        const double gain=r/std::sqrt(x*x+y*y+z*z);
        const double origin[3]={x*gain,y*gain,z*gain};
        const double h=id==2?.080:.125;
        for(int dim=0;dim<3;dim++){
            Vec less[curveCount];
            double base[curveCount];
            for(int side:{-1,1}){
                double v[3]={origin[0],origin[1],origin[2]};
                v[dim]+=side*h;
                double previous=0;
                Vec prior{};
                for(int k=0;k<curveCount;k++){
                    Stratum l{};
                    previous=l.setup(id,k,v[0],v[1],v[2],previous,prior,id==0?&crust:nullptr);
                    auto g=l.gradient;
                    const float amp=l.amp;
                    prior={g.x/amp,g.y/amp,g.z/amp};
                    if(k<2&&id!=2)continue;
                    if(l.kind==6)g=carrierGrade(l);
                    if(side<0){less[k]=g;base[k]=previous;continue;}
                    Vec a=less[k];float w=float(.5/h);
                    Vec b={(g.x-a.x)*w,(g.y-a.y)*w,(g.z-a.z)*w};
                    auto& q=profile[k];
                    // On crater rims the phase warp has steep angular terms.
                    // A derivative of the complete height captures those too.
                    if(l.kind==6)q.slope=carrierGrade(layers[k]);
                    if(id==2||l.kind==13)(dim==0?q.slope.x:dim==1?q.slope.y:q.slope.z)=float((previous-base[k])*(.5/h)*amplitude(id,k));
                    (dim==0?q.dx:dim==1?q.dy:q.dz)=b;
                }
            }
        }
        // Compare the predicted slope with independent samples at a
        // physical radius. Where a fault or sill crosses the stencil,
        // shorten the support of the local differential continuously.
        float residual[curveCount]{};
        auto sq=[](Vec v){return v.x*v.x+v.y*v.y+v.z*v.z;};
        constexpr float radius=2.75f;
        if(id!=2)for(int dim=0;dim<3;dim++)for(float a:{-radius,radius}){
            double v[3]={origin[0],origin[1],origin[2]};
            v[dim]+=a;
            double previous=0;
            Vec prior{};
            for(int k=0;k<curveCount;k++){
                Stratum l{};
                previous=l.setup(id,k,v[0],v[1],v[2],previous,prior,id==0?&crust:nullptr);
                const auto g=l.gradient;
                prior={g.x/l.amp,g.y/l.amp,g.z/l.amp};
                if(id==2||((id==3||id==4)&&k<2))continue;
                const auto& q=profile[k];
                Vec b=dim==0?q.dx:dim==1?q.dy:q.dz,c=layers[k].gradient;
                Vec e={g.x-c.x-a*b.x,g.y-c.y-a*b.y,g.z-c.z-a*b.z};
                residual[k]=std::max(residual[k],sq(e));
            }
        }
        for(int k=id==2?0:2;k<curveCount;k++){
            const auto& l=layers[k];
            auto& q=profile[k];
            float norm=sq(q.dx)+sq(q.dy)+sq(q.dz);
            float slope=sq(l.gradient)+.000064f;
            float radius=l.wavelengthMeters*(id==2?.000335f:.00056f);
            float curvature=norm*(radius*radius);
            float limit=id==2?0.017f:0.023f;
            float moving=curvature/(limit*limit);
            if(id==4||id==3)moving+=540.832883f*curvature/slope;
            float gate=1.f/std::sqrt(1.f+residual[k]*62500.0000f);
            float adapt=1.f/std::sqrt(1.f+moving);
            if(id==2){
                q.inner=.022f*l.scale+(.000079f-.022f*l.scale)*adapt;
                q.outer=.113f*l.scale+(.000335f-.113f*l.scale)*adapt;
            }else if(id==0){
                q.inner=.000031f+.000284f*gate;
                q.outer=.000078f+.00051f*gate;
            }else if(id==3){
                q.inner=.000019f+.000291f*gate*adapt;
                q.outer=.000078f+.001022f*gate*adapt;
            }else{
                q.inner=.000009f+(.000030f+.000088f*adapt)*gate;
                q.outer=.000045f+(.000125f+.000390f*adapt)*gate;
            }
        }
        known.body=id;known.x=x;known.y=y;known.z=z;
        std::copy_n(profile,curveCount,known.profiles);
    }
    SeaPhase sea;
    terrace::Grade grade;
    paleo::Front evolution;

    // A site evaluation requests the exact rooting variables, including
    // river stage and bank displacement. It never feeds a camera or ray.
    template<bool rooting=false> void init(int which,double x,double y,double z,
                                           const nursery::Roots* samples=nullptr,int lane=0){
        id=rooting?0:which;
        quadratics=false;
        const double radius=planets[id][0]*1.e6;
        const double len=std::sqrt(x*x+y*y+z*z);
        const double scale=radius/len;
        const double h=len*1.e6-radius;
        r=float(radius);eye=float(len*1.e6);altitude=float(h);
        up={float(x/len),float(y/len),float(z/len)};
        double ground=planets[id][1],previous=0,plate=0,ridge=0,summit=0,apron=0;
        double uplift=id==0?crust.init(x*scale,y*scale,z*scale,0.):0.;
        double rubble=0.;
        Vec prior{};
        if(rooting&&samples&&crust.evolved==1.&&crust.dm.x==0.f&&crust.dm.y==0.f&&crust.dm.z==0.f){
            samples->restore(lane,layers);
            ground=samples->bed[lane];
            plate=samples->plate[lane];
            ridge=samples->ridge[lane];
            summit=samples->summit[lane];
            apron=samples->apron[lane];
        }else for(int k=0;k<octaves;k++){
            previous=layers[k].setup<rooting>(id,k,x*scale,y*scale,z*scale,previous,prior,id==0?&crust:nullptr);
            ground+=previous*amplitude(id,k);
            if(id>=2&&k>=11)rubble+=previous*amplitude(id,k);
            if(id==0&&k<4)plate+=previous*basinWeight[k];
            if(id==0&&k>=3&&k<=6)ridge+=previous*height[k];
            if(id==0&&k==5)summit=ridge;
            if(id==0&&k>=7&&k<=8&&plates::pelagos().bed)apron+=previous*height[k];
            if(rooting&&k>=9)continue;
            const auto& g=layers[k].gradient;
            prior={g.x/layers[k].amp,g.y/layers[k].amp,g.z/layers[k].amp};
        }
        if(id==0){
            double region=(plate-basinEdge)/basinRange;
            shelf=float(region);
            double b=std::clamp(region,0.,1.);
            ground+=basinDepth*(b*b*(3-2*b)-1.);
            ground+=rise.init(x*scale,y*scale,z*scale,plate);
            crust.ridge=float(ridge+apron);
            ground+=uplift+(crust.amplitude-1.)*(ridge+apron);
            ground+=eroded.init<rooting>(x*scale,y*scale,z*scale,ground,summit,ridge,crust.evolved);
        }
        double sea=std::max(100.,planets[id][2]);
        if(id>=2)ground=evolution.init(id,x*scale,y*scale,z*scale,ground);
        double built=id>=2?grade.init(id,x/len,y/len,z/len,ground,rubble):ground;
        // Build the dry sill first. Reapplying it to the solved
        // river would lift the free surface at each crossing.
        const auto pool=id==0 ? basin::get(x,y,z,crust.evolved) : basin::Pool{};
        if(id==0&&fan::incision::drainage)built-=fan::incision::scour(built,pool);
        if(pool.rim>0.)built=7790.+pool.floor(built-7790.,(ridge-summit)/height[6],summit);
        double surface=std::clamp(built,sea,17800.);
        bedOffset=float(built-surface);
        if(id==0&&(h<28800.||(h-17800.)*catchmentScale()<10760.)){
            chart.init(x*scale,y*scale,z*scale);
            if(built>7730.){
                const float bed=float(built-7790.);
                float a=chart.taper()*hydro::ramp((bed+60.f)*(1.f/45));
                const float banks=2.24f*layers[9].origin+1.29f*layers[10].origin+.655f*layers[11].origin+.23f*layers[12].origin;
                const auto flow=hydro::scalarPoint<true>(chart,chart.x,chart.y,bed,a,banks);
                // Tie at the precision of the packed planetary height.
                // A tiny positive residual over a submerged section
                // must not turn a lake back into a moving tributary.
                const double room=7790.+pool.head-built;
                double change=flow.delta;
                if(pool.head>0.&&room>0.&&change>room&&change<room+1./1024.)change=room;
                const double profile=built+change;
                surface=std::clamp(profile,sea,17800.);
                // The hydraulic stage constrains the contact. Retain the
                // submerged substrate under the terminal mixing reach
                // instead of filling the receiving basin to that height.
                double bottom=profile;
                if(pool.head>0.&&change>0.){
                    double free=change-room;
                    bottom-=change*basin::ramp(room/.84)*basin::ramp((.15-free)/.132);
                }
                riverWet=flow.wet;riverCover=flow.cover;
                riverMargin=flow.margin;plunge=flow.plunge;riverJet=flow.jet;
                bedOffset=float(bottom-surface);
                riverSlope={flow.dx,flow.dy,flow.dz};
                if(!rooting&&flow.db!=0.f)for(int k=9;k<=12;k++){
                    constexpr float band[4]={2.24f,1.29f,.655f,.23f};
                    float m=flow.db*band[k-9]/layers[k].amp;
                    const auto& g=layers[k].gradient;
                    riverSlope.x+=g.x*m;riverSlope.y+=g.y*m;riverSlope.z+=g.z*m;
                }
                // The free surface controls momentum at a lake inlet.
                // Reserve one relief quantisation step for a common stage.
                float moving=pool.head>0.?float(basin::ramp((surface-7790.-pool.head-1./256.)/(.5-1./256.))):1.f;
                riverCourse={flow.fx*moving,flow.fy*moving,flow.fz*moving};
            }
        }
        if(id==0&&plates::pelagos().channels){
            if(pool.coverage>0){
                double bottom=surface+bedOffset-7790.;
                lakeStage=float(pool.head);
                surface=std::min(17800.,std::max(surface,7790.+pool.head));
                bedOffset=float(bottom-(surface-7790.));
                if(pool.head>0&&bottom<pool.head&&surface<=7790.+pool.head){
                    riverWet=riverCover=1;riverMargin=float(bottom-pool.head);
                    riverSlope=riverCourse={};plunge=riverJet=0;
                }
            }
        }
        scalarHeight=surface*1.e-6;
        level=float(surface);
        headroom=float(surface-8047.);
        raw=float(ground-surface);
        low=float(sea-surface);high=float(17800.-surface);
        clearance=float(h-surface);
    }
    void drift(double t){
        // Move each wavelet layer with its own phase velocity. Split
        // translation in double precision before entering the ray loop.
        for(int octave=0;octave<4;++octave){
            const auto& layer=layers[11+octave];
            const auto& m=seaModes[7+octave*3];
            uint32_t salt=uint32_t(layer.salt)+0xa881f32bu;
            auto shift=[&](const Vec& v,double phase,uint32_t step){
                double velocity=m.rate/m.frequency;
                double travel=(double(v.x)*m.axis.x+double(v.y)*m.axis.y+double(v.z)*m.axis.z)*(-velocity*t)+phase;
                double cell=std::floor(travel);
                salt+=uint32_t(int64_t(cell))*step;
                return float(travel-cell);
            };
            float u=shift(layer.axisU,layer.phaseX,pitchX);
            float v=shift(layer.axisV,layer.phaseY,pitchY);
            float w=shift(layer.axisW,layer.phaseZ,pitchZ);
            sea.flow[octave]={{u,v,w},salt};
        }
    }
    void camera(int i,const Camera& c){
        dome=nullptr;emitters=nullptr;ashShadow=nullptr;wind=nullptr;now=c.time;shutter=c.motion();
        projection=2.52f*c.tanHalf/c.h;
        if(c.nearBody==i){
            init(i,c.nearEye[0],c.nearEye[1],c.nearEye[2]);
            if(i==0)sea.prepare(c.nearEye[0],c.nearEye[1],c.nearEye[2],c.preciseTime());
        }
        else{
            Vec b=world[i].pos;
            init(i,double(c.pos.x)-b.x,double(c.pos.y)-b.y,double(c.pos.z)-b.z);
            if(i==0)sea.prepare(double(c.pos.x)-b.x,double(c.pos.y)-b.y,double(c.pos.z)-b.z,c.preciseTime());
        }
        if(id>=2||id==0){
            const auto o=world[i].pos;
            if(c.nearBody==i)calibrate(c.nearEye[0],c.nearEye[1],c.nearEye[2]);
            else calibrate(double(c.pos.x)-o.x,double(c.pos.y)-o.y,double(c.pos.z)-o.z);
        }else quadratics=false;
        if(i==0){riverTime=c.preciseTime();drift(riverTime);
            // A narrow cone may still resolve the channel from high above.
            if(chart.active&&clearance*catchmentScale()<10750.f&&level+raw>7730.f)chart.prepare();
        }
        for(auto& layer:layers){
            // Fracture phases occupy table for the secondary impact bands.
            if(layer.kind>=15)continue;
            layer.prepared=layer.salt;
            layer.valid=true;
            for(int j=0;j<8;j++){
                uint32_t t=uint32_t(layer.salt)+(j&1?pitchX:0)+(j&2?pitchY:0)+(j&4?pitchZ:0);
                layer.table[j]=float(corner(t));
            }
        }
    }
};
struct Wave {F h,du,dv,dw,tint;};
// The Pelagos path omits inactive families including impact trains,
// scarps and fault basins. Fail at build time if a later terrain map
// introduces one of those bands.
static_assert([](){
    for(int kind:types[0])if(kind<0||kind>8||kind==6)return false;
    return true;
}());
template<bool grad,bool simple=false,bool pelagos=false,bool stationary=false> __attribute__((always_inline)) inline Wave sample(const Stratum& s,V p,F warp,F footprint=0.f,
        const survey::Band* saved=nullptr,V* correction=nullptr){
    if(!simple&&!pelagos&&s.kind>=9)warp=warp*.075f;
    F u=dot(V(s.axisU),p)+s.phaseX+.391f*warp;
    F v=dot(V(s.axisV),p)+s.phaseY-.277f*warp;
    F w=dot(V(s.axisW),p)+s.phaseZ+.197f*warp;
    // A changed material seed and every packet crossing a lattice
    // boundary use the original integer corner calculation.
    bool local=!simple&&s.valid&&s.prepared==s.salt&&
        all((lo(lo(u,v),w)>0.f)&(hi(hi(u,v),w)<1.f));
    F a,b,c,d,x,y,z;
    I t{};
    if(local){
        x=u;y=v;z=w;
        a=s.table[0];b=s.table[1];c=s.table[2];d=s.table[3];
    }else{
        F i=floorF(u),j=floorF(v),k=floorF(w);
        x=u-i;y=v-j;z=w-k;
        t=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(k),pitchZ),ivec(s.salt)));
        a=corner(t);b=corner(addi(t,ivec(pitchX)));c=corner(addi(t,ivec(pitchY)));d=corner(addi(t,ivec(pitchX+pitchY)));
    }
    if(!simple&&!pelagos&&s.kind>=9&&s.kind<14){
        V relative(dot(V(s.axisU),p),dot(V(s.axisV),p),dot(V(s.axisW),p));
        V n=V(s.vertical)+relative*s.curvature;
        auto impact=crater<grad>(s.kind,a,b,c,d,x,y,z,n.x,n.y,n.z);
        return {impact.h,impact.du,impact.dv,impact.dw,impact.deposit};
    }
    if(!simple&&(s.kind==3||s.kind==4)){
        F scale=s.kind==4?3.78f+.62f*d:5.29f+1.91f*d;
        F dx=(x-.5f-.17f*a)*scale,dy=(y-.5f-.17f*b)*scale,dz=(z-.5f-.17f*c)*scale;
        F p0=.63f*dx+.79f*dy-.32f*dz,p1=.71f*dz-.47f*dx+.21f*dy;
        F facet=s.kind==4?F(0):.29f*absF(p0)+.18f*absF(p1);
        F q=sat(1-dx*dx-dy*dy-dz*dz-facet);
        F h=s.kind==4?q*(3.46f-q*4.31f):q*(1.54f-.54f*q)*(.71f-.29f*d);
        if constexpr(!grad)return {h,0,0,0,0};
        F slope=mask(-2.f*scale*(s.kind==4?3.46f-8.62f*q:(1.54f-1.08f*q)*(.71f-.29f*d)),q>0);
        slope=slope*smooth(0,s.kind==4?.31f:.51f,q);
        if(s.kind==3){
            F a=signCopy(.145f,p0),b=signCopy(.09f,p1);
            dx=dx+.63f*a-.47f*b;dy=dy+.79f*a+.21f*b;dz=dz-.32f*a+.71f*b;
        }
        return {h,slope*dx,slope*dy,slope*dz,0};
    }
    if(!simple&&!pelagos&&s.kind>=15){
        V relative(dot(V(s.axisU),p),dot(V(s.axisV),p),dot(V(s.axisW),p));
        V n=V(s.vertical)+relative*s.curvature;
        auto scar=train<grad>(s.kind,a,b,c,d,x,y,z,n.x,n.y,n.z);
        F pu=relative.x+.391f*warp,pv=relative.y-.277f*warp,pw=relative.z+.197f*warp;
        V rawPoint=V(pu,pv,pw)*float(survey::frequency)+V(s.fracturePhase);
        F ii=floorF(rawPoint.x),jj=floorF(rawPoint.y),kk=floorF(rawPoint.z);
        I base=addi(addi(muli(toI(ii),pitchX),muli(toI(jj),pitchY)),addi(muli(toI(kk),pitchZ),ivec(s.prepared)));
        auto raw=arete::crest<grad>(base,rawPoint.x-ii,rawPoint.y-jj,rawPoint.z-kk,true);
        constexpr float gain=float(survey::strength*survey::frequency/.434);
        basement::Shape<F> rock{raw.tint*float(survey::strength),raw.x*gain,raw.y*gain,raw.z*gain};
        F extra=0;
        if(saved&&any(saved->old>0)){
            auto old=basement::terrain<grad>(nullptr,s.table,pu,pv,pw);
            extra=old.value-rock.value;
            auto shift=[&](F a,F b){return sel(saved->old>.9999999f,b,mix(a,b,saved->old));};
            rock.value=shift(rock.value,old.value);
            if constexpr(grad){rock.x=shift(rock.x,old.x);rock.y=shift(rock.y,old.y);rock.z=shift(rock.z,old.z);}
        }
        auto surface=carrier(s.kind,rock.value);
        if constexpr(grad)if(correction&&saved)*correction=saved->gradient*(extra*surface.g);
        return {scar.h+surface.h,scar.du+rock.x*surface.g,scar.dv+rock.y*surface.g,
                scar.dw+rock.z*surface.g,scar.deposit+raw.tint*float(survey::strength)};
    }
    F e,f,g,h;
    if(local){
        e=s.table[4];f=s.table[5];g=s.table[6];h=s.table[7];
    }else{
        t=addi(t,ivec(pitchZ));
        e=corner(t);f=corner(addi(t,ivec(pitchX)));g=corner(addi(t,ivec(pitchY)));h=corner(addi(t,ivec(pitchX+pitchY)));
    }
    F s0=ease(x),s1=ease(y),s2=ease(z);
    F p0=mix(a,b,s0),q0=mix(c,d,s0),p1=mix(e,f,s0),q1=mix(g,h,s0);
    F h0=mix(p0,q0,s1),h1=mix(p1,q1,s1),value=mix(h0,h1,s2);
    F du=0,dv=0,dw=0;
    if constexpr(grad){
        du=6*x*(1-x)*mix(mix(b-a,d-c,s1),mix(f-e,h-g,s1),s2);
        dv=6*y*(1-y)*mix(q0-p0,q1-p1,s2);
        dw=6*z*(1-z)*(h1-h0);
    }
    if constexpr(stationary){
        F x2=powerAxis(s0),y2=powerAxis(s1),z2=powerAxis(s2);
        F gain=0.64026234f/sqrtF(x2*y2*z2);
        if constexpr(grad){
            du=gain*(du+value*(1-2*s0)*(6*x*(1-x))/x2);
            dv=gain*(dv+value*(1-2*s1)*(6*y*(1-y))/y2);
            dw=gain*(dw+value*(1-2*s2)*(6*z*(1-z))/z2);
        }
        value=value*gain;
    }
    if constexpr(simple)return {value,du,dv,dw,value};
    if(!pelagos&&s.kind==14){
        V relative(dot(V(s.axisU),p),dot(V(s.axisV),p),dot(V(s.axisW),p));
        V n=V(s.vertical)+relative*s.curvature;
        auto impact=crater<grad>(14,a,b,c,d,x,y,z,n.x,n.y,n.z);
        return {impact.h+.948f*value,impact.du+.948f*du,impact.dv+.948f*dv,
                impact.dw+.948f*dw,impact.deposit};
    }
    if(!pelagos&&s.kind<=-3){
        auto shape=s.kind<=-6?scarp::fault<grad>(s.kind,a,b,c,d,e,f,g,h,x,y,z,value,du,dv,dw):
                              shelves::breakage<grad>(s.kind,a,b,c,d,e,f,g,h,x,y,z,value,du,dv,dw);
        if constexpr(grad)if(s.kind<=-6)value=value*(0.64026234f/sqrtF(powerAxis(s0)*powerAxis(s1)*powerAxis(s2)));
        return {shape.height,shape.x,shape.y,shape.z,value};
    }
    if(!pelagos&&s.kind==-2){
        F nx=.71f*a+.24f,ny=.76f*b-.14f,nz=.83f*c+.09f;
        F dx=x-.5f,dy=y-.5f,dz=z-.5f;
        F cutoff=sat(1.f-4.11f*(dx*dx+dy*dy+dz*dz));
        F end=ease(cutoff),edge=-49.32f*cutoff*(1-cutoff);
        F p=dx*nx+dy*ny+dz*nz+.132f*d+.27f*dx*dz;
        F dist=sqrtF(p*p+.000064f),r=(dist-.047f)*(1/.041f),t=dist*(1/.038f);
        F ridge=sat(1-r*r),trough=sat(1-t*t);
        F slab=.198f*ridge*ridge-.218f*trough*trough;
        F h=.271f*value+slab*end;
        if constexpr(!grad)return {h,0,0,0,0};
        F power=((- .792f/.041f)*r*ridge+(.872f/.038f)*t*trough)*(p/dist)*end;
        F normal=slab*edge;
        return {h,.271f*du+normal*dx+power*(nx+.27f*dz),
                .271f*dv+normal*dy+power*ny,
                .271f*dw+normal*dz+power*(nz+.27f*dx),value};
    }
    if(!pelagos&&s.kind==-1){
        F dist=sqrtF(value*value+.0004f),x=(dist-.083f)*(1.f/.093f),y=dist*(1.f/.063f);
        F ridge=sat(1-x*x),trough=sat(1-y*y);
        F h=.17f*value+.314f*cube(ridge)-.176f*sq(trough)-.037f;
        F g=.17f+((-1.884f/.093f)*x*sq(ridge)+(.704f/.063f)*y*trough)*value/dist;
        return {h,g*du,g*dv,g*dw,value};
    }
    if(s.kind==1){
        F r=sqrtF(value*value+.0025f),g=-1.42f*value/r;
        return {.53f-1.42f*r,g*du,g*dv,g*dw,value};
    }
    if(s.kind==2){
        F q=x+.39f*value,t=q-floorF(q+.5f);
        F ee=t*(8-16*absF(t)),r=ee*(.775f+.225f*absF(ee));
        // Keep the 4 cm relief profile for physical contacts. A
        // repeated cross-slope term can dominate a broad river terrace.
        // Transfer its mean tilt to the resolved shading normal.
        F ripple=smooth(.275f,.103f,footprint*s.scale);
        F g=(.183f*ripple)*(8-32*absF(t))*(.775f+.45f*absF(ee)),m=.817f+.39f*g;
        return {.183f*r+.817f*value,g+m*du,m*dv,m*dw,value};
    }
    if(s.kind==5){
        F r=sqrtF(value*value+.0016f),t=sat(1-1.17f*r);
        F g=-3.51f*t*t*value/r;
        return {cube(t)-.314f,g*du,g*dv,g*dw,value};
    }
    if(!pelagos&&s.kind==6){
        F t=sat((value+.11f)*4.8f);
        F g=.309f+.691f*4.8f*6*t*(1-t);
        return {.309f*value+.691f*(ease(t)-.5f),g*du,g*dv,g*dw,value};
    }
    if(s.kind==7){
        F f=frac(value*3.1f),t=sat((f-.281f)*2.21f);
        // Use the mean slope of a fractured ledge for lighting.
        // The silhouette uses the complete displacement above.
        F g=1+.062f*3.1f*(2.21f*6*t*(1-t)-1);
        return {value+.221f*(ease(t)-f),g*du,g*dv,g*dw,value};
    }
    if(s.kind==8){
        F r=sqrtF(value*value+.0009f);
        F g=.68f-.54f*value/r;
        return {.68f*value-.54f*r+.14f,g*du,g*dv,g*dw,value};
    }
    return {value,du,dv,dw,value};
}
struct Surface {
    V normal;
    F raw,bed,rock,grain,crust,ridges,dune,vein,sediment,fine;
    F heightVariance,slopeVariance,pigmentVariance,veinMean,veinVariance;
    V bedGradient;
    V rangeGradient,divideGradient;
    V stream;
    F riverWet,riverCover,margin,sedimentLoad;
    V residual;
    F plunge,jet;
    F lake=0;
    V issued=V(0.f);
    F aeration=0;
};
// Root solvers need only three vectors. Returning a full material
// writes more than two kilobytes for every 16-lane shadow packet.
// Keep the original aggregate conversion for callers requesting it.
struct Bed {
    F raw,bed,lake;
    operator Surface()const{
        Surface out{};
        out.raw=raw;out.bed=bed;out.lake=lake;
        return out;
    }
};
template<bool shading,int fixedId>
__attribute__((noinline)) inline auto planetSurface(const Frame& frame,V p,F distance,F footprint,F oblique=1){
    const int id=fixedId>=0?fixedId:frame.id;
    F layer=frame.raw,banks=0,unresolvedRidge=0;
    F rubble=0;V rubbleSlope(0); V bankGradient(0);
    F drift=0,mid=0,rim=0;
    V middleSlope(0),rimSlope(0);
    V plateSlope(0),residual(0);
    lithosphere::Detail ground;
    const int lastFold=id==0&&plates::pelagos().bed?8:6;
    if(id==0)ground=frame.crust.sample<shading>(V(frame.up),p,distance);
    layer=layer+ground.height;
    const bool boundary=lastFold==8&&(frame.crust.modern<1.f||any(ground.modern<1.f));
    auto shift=[&](int k){
        return (continentalMean[k-2]-spectra[0][k].mean)*frame.layers[k].amp;
    };
    auto relative=[&](int k){
        F old=frame.layers[k].originOffset;
        if(boundary&&k>=2&&k<=8)old=old-(ground.modern-frame.crust.modern)*shift(k);
        return old;
    };
    Missing missing;
    // The eroded chart damps complete height bands in valleys. Carry
    // the same attenuation into the integral for the unresolved field.
    // These are cumulative suffix moments measured on 393216 normals.
    const bool igneous=id==3||id==4;
    auto unresolved=[&](int k,F a,F b,F c){
        if constexpr(shading){
            if(lastFold==8&&k<=8){
                constexpr float H[]={1884488.5f,1133182.71f,889887.23f,866055.76f,678513.67f,193259.31f,19907.49f,1155.427f,58.25132f,1.9816812f};
                constexpr float S[]={.52934316f,.52934243f,.52933979f,.52929096f,.52838913f,.46159151f,.28757312f,.17337931f,.13803445f,.10225310f};
                F h=sq(a),d=sq(b);
                const int start=k<3?3:k;
                F stress=sq(ground.rough);
                F altitude=H[k]-H[start]+H[9]+(H[start]-H[9])*stress;
                F tilt=S[k]-S[start]+S[9]+(S[start]-S[9])*stress;
                missing.height=missing.height+(missing.prevHeight-h)*altitude;
                missing.slope=missing.slope+(missing.prevSlope-d)*tilt;
                missing.prevHeight=h;missing.prevSlope=d;
            }
            missing.add(spectra[id][k],a,b,c,igneous);
        }
    };
    bool resolved=true;
    const bool volcanic=id==3||id==4;
    V g(0),priorGradient(0),bedGradient(0),rangeGradient(0),divideGradient(0);
    F warp=0;
    survey::Band saved;
    if constexpr(fixedId==2)saved.at(V(frame.grade.offset)+p);
    F rock=0,grain=0,crust=0,ridges=0,dune=0,vein=0,prior=0,older=0,sediment=0,fine=0;
    for(int k=0;k<octaves;k++){
        const Stratum& s=frame.layers[k];
        if(all(footprint>s.wavelengthMeters*1.12f)){
            if constexpr(shading)unresolved(k,0,0,0);
            if(id==0)for(int j=k;j<4;j++){
                const auto& m=frame.layers[j];
                drift=drift-relative(j)*float(basinWeight[j]/(basinRange*m.amp));
            }
            // Preserve the sum order of partially active packets.
            for(int j=k;j<octaves;j++){
                F old=relative(j);
                if(id==0&&j>=3&&j<=lastFold){
                    // Retiring a band replaces its height with the same
                    // ensemble mean as in a mixed packet. Its phase still
                    // locates the edges of the eroded channels.
                    if(j<=6){
                        rim=rim-old;
                        if(j==5){
                            mid=rim;
                            if constexpr(shading)middleSlope=rimSlope;
                        }
                    }
                    if constexpr(shading){
                        g=g-ground.stress*old;
                        if(j==5)rangeGradient=g;
                        if(j==7)divideGradient=g;
                    }
                    old=old*ground.rough;
                }
                layer=layer-old;
            }
            if constexpr(shading){
                if(k<=9)bedGradient=g;
                if(id==0&&lastFold<7&&k<=7)divideGradient=g;
            }
            break;
        }
        F blend=(fixedId!=0&&s.kind<=-3)?smooth(0.128f,0.02304f,footprint*s.scale)
                              :smooth(1.12f,.29f,footprint*s.scale);
        V grad(s.gradient);
        F delta=dot(grad,p);
        const bool profile=frame.quadratics&&(id==2||k>=2)&&k<Frame::curveCount;
        if(profile&&any(distance<s.wavelengthMeters*.00111f)){
            const auto& q=frame.profile[k];
            V curl=V(q.dx)*p.x+V(q.dy)*p.y+V(q.dz)*p.z;
            if(id==2||s.kind==6||s.kind==13)delta=dot(V(q.slope),p);
            delta=delta+.5f*dot(p,curl);
            if(s.kind==6){
                // Compose the ramp with the local Taylor carrier. Evaluate
                // the cubic difference in factored form to keep sub-mm
                // motion instead of subtracting rounded terrain heights.
                float a=(s.originTint+.11f)*4.8f,t=std::clamp(a,0.f,1.f);
                F da=delta*(4.8f/s.amp),b=sat(a+da);
                F dt=a<0?b:a>1?b-1:lo(hi(da,-t),1.f-t);
                F rise=dt*(3.f*(t+b)-2.f*(t*t+t*b+b*b));
                delta=.309f*delta+(.691f*s.amp)*rise;
                if constexpr(shading)grad=(V(q.slope)+curl)*(.309f+.691f*4.8f*6.f*b*(1.f-b));
            }else if constexpr(shading)grad=grad+curl;
        }
        F value=s.origin+delta*(1/s.amp),tint=s.originTint;
        // The narrow Pelagos ridges have sufficient curvature to move
        // close silhouettes when extrapolated linearly for 2–20 m.
        // Switch to the exact field before the error exceeds a pixel.
        // The falloff across a collapsed shield rim also limits
        // extrapolation on secondary contacts lacking a camera profile.
        const bool sharp=id==0||id==3||id==4||s.kind<=-6||s.kind>=15;
        const bool curved=profile;
        // The compound impact overprints can cross two scarps within
        // a few metres. Long wavelength alone is a poor measure of
        // curvature here. Put their transition in physical metres.
        const bool crater=((id==2&&k<=6)||(s.kind==13&&k<=5))&&!curved;
        float inner=curved?frame.profile[k].inner:0.f;
        float outer=curved?frame.profile[k].outer:0.f;
        // Height and pigment carry different error. Keep the original
        // material sampling interval even where height uses a differential.
        const bool glacial=shading&&curved&&id==4;
        const bool impact=shading&&curved&&id==2;
        F gap=(fixedId!=0&&s.kind<=-3)?distance*s.scale+.524f*absF(warp):F(0);
        if(any(distance>((crater||impact)?.022f:s.wavelengthMeters*(curved?(glacial?std::min(inner,.000039f):inner):sharp?.000039f:.00031f)))||((fixedId!=0&&s.kind<=-3)&&any(gap>s.margin))){
            Wave a;
            V additional(0);
            if(id==0&&(s.kind==5||k==2)&&any(ground.modern>0)){
                F u=dot(V(s.axisU),p)+s.phaseX+.391f*warp;
                F v=dot(V(s.axisV),p)+s.phaseY-.277f*warp;
                F w=dot(V(s.axisW),p)+s.phaseZ+.197f*warp;
                F i=floorF(u),j=floorF(v),m=floorF(w);
                I seed=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(m),pitchZ),ivec(s.salt)));
                auto rock=arete::crest<shading>(seed,u-i,v-j,w-m,k==2);
                a={rock.h,rock.x,rock.y,rock.z,rock.tint};
                if(any(ground.modern<1)){
                    Wave b=sample<shading,false,fixedId==0>(s,p,warp,footprint);
                    auto steer=[&](F old,F now){
                        return sel(ground.modern<1,mix(old,now,ground.modern),now);
                    };
                    if constexpr(shading)additional=ground.dm*(a.h-b.h);
                    a={steer(b.h,a.h),steer(b.du,a.du),steer(b.dv,a.dv),steer(b.dw,a.dw),steer(b.tint,a.tint)};
                }
            }else if constexpr(fixedId==2)a=sample<shading,false,false>(s,p,warp,footprint,&saved,&additional);
            else a=sample<shading,false,fixedId==0>(s,p,warp,footprint);
            F actual=(a.h-s.origin)*s.amp;
            V dg(0);
            if constexpr(shading){
                F coupling=.391f*a.du-.277f*a.dv+.197f*a.dw;
                if(fixedId!=0&&s.kind>=9)coupling=coupling*.075f;
                dg=(V(s.axisU)*a.du+V(s.axisV)*a.dv+V(s.axisW)*a.dw+priorGradient*coupling+additional)*s.amp;
            }
            F ratio=distance*s.scale;
            // Beyond the smoothstep endpoint every lane selects the
            // exact field. Retain the pigment mix for identical rounding.
            if((crater?all(distance>0.113f):all(ratio>(curved?outer+.0000004f:sharp?.00018f:.0012f)))||((fixedId!=0&&s.kind<=-3)&&all(gap>s.margin))){
                delta=actual;
                value=a.h;
                if constexpr(shading){
                    tint=mix(tint,a.tint,1.f);
                    grad=dg;
                }
            }else{
                F exact=crater?smooth(0.022f,0.113f,distance):smooth(curved?inner:sharp?.000039f:.00031f,curved?outer:sharp?.00017f:.0011f,ratio);
                if(fixedId!=0&&s.kind<=-3)exact=sel(gap>s.margin,F(1),exact);
                delta=sel(exact>.9999999f,actual,mix(delta,actual,exact));
                value=sel(exact>.9999999f,a.h,mix(value,a.h,exact));
                if constexpr(shading){
                    F material=impact?hi(exact,smooth(.022f,.113f,distance)):
                               glacial?hi(exact,smooth(.000039f,.00017f,ratio)):exact;
                    tint=mix(tint,a.tint,material);
                    grad=sel(material>.9999999f,dg,mix(grad,dg,material));
                }
            }
        }
        F retired=relative(k)*(1-blend);
        if(id==0&&k<4){
            float q=float(basinWeight[k]/(basinRange*s.amp));
            drift=drift+(delta*blend-retired)*q;
            if constexpr(shading)plateSlope=plateSlope+grad*(blend*q);
        }
        if(id==0&&k>=9&&k<=12){
            constexpr float bankScale[4]={2.24f,1.29f,.655f,.23f};
            banks=banks+value*(blend*bankScale[k-9]);
        }
        if(id>=2&&k>=11)rubble=rubble+value*(blend*s.amp);
        warp=delta*(1/s.amp);
        bool folds=id==0&&k>=3&&k<=lastFold;
        if(folds&&k<=6){
            rim=rim+delta*blend-retired;
            if(k==5)mid=rim;
            if constexpr(shading){
                rimSlope=rimSlope+grad*blend;
                if(k==5)middleSlope=rimSlope;
            }
        }
        if(folds)layer=layer+delta*blend*ground.rough-retired*ground.rough;
        else layer=layer+delta*blend-retired;
        if constexpr(shading){
            priorGradient=grad*(1/s.amp);
            if(id==0&&k>=2&&k<=7){
                F q=(value-spectra[0][k].mean)*blend;
                if(k==2)residual.x=q;
                if(k==3)residual.x=residual.x+.691f*q;
                if(k==4)residual.y=q;
                if(k==5)residual.y=residual.y+.61f*q;
                if(k==6)residual.z=q;
                if(k==7)residual.z=residual.z+.348f*q;
            }
            if(id==2){
                // Excavated roof depth, thrust-sheet relief, and
                // deformation against the eroded parent in metres.
                if(k==2)residual.x=(.986f*tint-value)*(blend*s.amp);
                if(k==4)residual.y=(value-.749f*tint+.539f*sqrtF(.0016f+sq(tint))-.129f)*(blend*s.amp);
                if(k==6)residual.z=(.558f-1.527f*sqrtF(.0016f+sq(tint))-value)*(blend*s.amp);
            }
            if(id==4){
                // Preserve deformation relative to the undeformed sheet
                // at each contact. The material can now separate a brine
                // trough from its two clean ridges at their actual depths.
                if(k==4)residual.x=(value-.404f*tint)*blend;
                if(k==6)residual.y=(value-.371f*tint)*blend;
                if(k==8)residual.z=(value-.466f*tint)*blend;
            }
            // Analytic slopes oscillate about zero within a pixel.
            // Filter normal harmonics before evaluating specular terms.
            F band=footprint*(s.scale*oblique);
            F rate=(fixedId!=0&&s.kind<0)?6.39f:((fixedId!=0&&s.kind>=9)||s.kind==3||s.kind==4)?2.66f:(s.kind==5||s.kind==6||s.kind==7)?1.84f:1.f;
            // Sand and soil carry many nearly parallel ripples. At
            // grazing views their phase loses coherence before the
            // coarser bed. Fold the lost slope energy into roughness.
            bool soil=id==0&&k==11;
            // The cumulative unresolved moments and their derivatives
            // vanish while every active weight equals one. Keep this
            // prefix test conservative on oblique and mixed packets.
            resolved=resolved&&!soil&&all(band*rate<.137f)&&
                     (fixedId!=0||all(footprint*s.scale<.286f));
            F normalWeight=resolved?F(1):smooth(.782f,.139f,band*rate);
            if(soil)normalWeight=normalWeight*(1.f-0.927f*smooth(0.00195f,0.024f,band));
            if(id>=2&&k>=11)rubbleSlope=rubbleSlope+grad*normalWeight;
            // d(R H) = R dH + H dR. R is the crustal amplitude. Its
            // deformation already contains the camera's full-height H.
            // Remove that reference using the *height* filter, including
            // the band's mean even when its normal has disappeared.
            if(folds)g=g+(grad*(ground.rough*normalWeight)+
                          ground.stress*(delta*blend-retired));
            else g=g+grad*normalWeight;
            if(id==0&&k>=9&&k<=12){
                constexpr float scale[4]={2.24f,1.29f,.655f,.23f};
                // The projected bank includes the full fine detail in
                // metres. Limit the normal's gain when erosion stretches
                // sub-metre material over a highly sloped channel wall.
                float firmness=k<11?1.f:.201f;
                bankGradient=bankGradient+grad*((normalWeight*firmness)*(scale[k-9]/s.amp));
                if(k==11){
                    // Integral of squared slope across the ripple cycle,
                    // projected on a uniformly oriented tangent plane.
                    constexpr float variance=.6615003f*(2.f/3.f)/(1.85f*1.85f);
                    F response=smooth(.275f,.103f,footprint*s.scale);
                    unresolvedRidge=variance*sq(normalWeight)*(1.f-sq(response));
                }
            }
            if(k==9)bedGradient=g;
            // Direct erosion along the fall of the actual terrain. Use
            // carrier slopes coarser than every incision they control.
            if(id==0){
                if(k==5)rangeGradient=g;
                if(k==7)divideGradient=g;
            }
            F pigment=resolved?F(1):smooth(1.02f,.221f,band);
            if(!resolved)unresolved(k,blend,normalWeight,pigment);
            blend=pigment;
            // Preserve a band of weathering at every physically resolvable
            // wavelength, with zero mean for spatially uniform material.
            F grains=(k>=6?.281f:.121f);
            if(((fixedId==0||s.kind<9)||s.kind>=15)&&s.kind!=3&&s.kind!=4)fine=fine+((tint*tint-.1368f)*2.71f+tint*.51f)*(grains*blend);
            if((fixedId!=0&&s.kind>=9)&&s.kind<15){
                if(s.kind==13)dune=hi(dune,tint*smooth(.104f,.018f,band));
                else vein=hi(vein,tint*blend);
                crust=crust+value*blend;
                tint=0;
            }
            if(s.kind==3)rock=hi(rock,value*blend);
            if(s.kind==2)dune=dune+value*blend;
            if(s.kind==4)crust=crust+value*blend;
            if(fixedId!=0&&s.kind<0)crust=crust+value*blend*(k<=4?1.f:.64f);
            if(k<4)ridges=ridges+value*blend*(k==0?.93f:.49f);
            F relative=footprint*s.scale;
            if(k>=4 && ((fixedId==0||s.kind<9)||s.kind>=15) && s.kind!=3 && s.kind!=4){
                F sign=(k&1)?-1:1;
                // Pigment is tied to rock, independent of observer range.
                // Only frequencies beyond the ray footprint are filtered.
                sediment=sediment+tint*blend*sign*(k>8?.25f:.31f);
                if((id==3 || id==4) && (k==6||k==8||k==11||k==13||k==15)){
                    F stress=tint*.42f+prior*.72f+older*.23f;
                    F fracture=smooth(.19f,.56f,stress)*smooth(-.36f,.42f,tint-.58f*older);
                    vein=hi(vein,fracture*blend);
                }
                older=prior;prior=tint;
            }
            if(k>=4)grain=grain+tint*blend*(k<=7?.41f:.38f);
        }
    }
    if(id==0){
        // Evaluate smoothstep(x+dx)-smoothstep(x) in factored form so
        // translating by millimetres cannot lose the height increment.
        F start=frame.shelf,end=start+drift;
        F a=sat(start),b=sat(end);
        auto clamped=(start<0)|(start>1)|(end<0)|(end>1);
        F span=sel(clamped,b-a,drift);
        F factor=3*(a+b)-2*(a*a+a*b+b*b);
        layer=layer+span*(float(basinDepth)*factor);
        V offset(0);
        if(any(distance>frame.rise.cut))
            layer=layer+frame.rise.change<shading>(V(frame.up),p,drift,plateSlope,offset);
        if constexpr(shading){
            offset=offset+plateSlope*(float(6*basinDepth)*b*(1-b));
            offset=offset+ground.rise;
            g=g+offset;
            bedGradient=bedGradient+offset;
            rangeGradient=rangeGradient+offset;
            divideGradient=divideGradient+offset;
            // A band below the carrier contributes its mean, never the
            // camera's local summit or apron, to the deformation term.
            F omit=relative(6);
            if(lastFold==8){
                omit=omit+(relative(7)+relative(8));
                divideGradient=divideGradient-ground.stress*relative(8);
            }
            rangeGradient=rangeGradient-ground.stress*omit;
        }
        V runoff(0);
        layer=layer+frame.eroded.change<shading>(layer+frame.headroom,p,footprint,mid,rim,middleSlope,rimSlope,g,runoff,missing,ground.modern,ground.dm,layer-frame.raw);
        if constexpr(shading){
            g=g+runoff;
            bedGradient=bedGradient+runoff;
            rangeGradient=rangeGradient+runoff;
            divideGradient=divideGradient+runoff;
        }
    }
    if(id==0&&fan::incision::drainage&&any(ground.pool.head>257.f)){
        F reserve=hi(0.f,ground.pool.head-257.f);
        F q=mask(sat((layer+frame.headroom)/hi(reserve,1.e-6f)),reserve>0);
        F scale=reserve*float(fan::incision::subsidence)*ease(q);
        layer=layer-scale*(1-ground.pool.rim);
        if constexpr(shading){
            F response=1-(1-ground.pool.rim)*(6.f*float(fan::incision::subsidence)*q*(1-q));
            V rim=ground.pool.rise*scale;
            g=g*response+rim;
            bedGradient=bedGradient*response+rim;
            rangeGradient=rangeGradient*response+rim;
            divideGradient=divideGradient*response+rim;
        }
    }
    if(id==0&&any(ground.pool.rim>0)){
        F rise=hi(0,ground.pool.stage+basin::sill-((frame.level-7790.f)+layer));
        // Use the very same filtered ledge and pressure field as the
        // surrounding land. The two endpoints retain their previous
        // values. Holding the ledge fixed gives a nonnegative bed gain.
        F ledge=frame.layers[6].origin+(rim-mid)*(1.f/float(height[6]));
        F summit=mid+(frame.layers[3].origin*float(height[3])+frame.layers[4].origin*float(height[4])+
                       frame.layers[5].origin*float(height[5]));
        F t=sat(.5f+(ledge-float(basin::bankDatum))*float(basin::bankScale)+
                    (summit-float(basin::ridgeDatum))*float(basin::ridgeScale));
        F arm=1.92f*ease(t)-.96f;
        F rim0=ground.pool.rim,r=rim0,dr=1,da=0;
        for(int i=0;i<3;i++){
            F area=r*(1.f-r);
            if constexpr(shading){
                F d=1.f+arm*(1.f-2.f*r);
                dr=dr*d;da=da*d+area;
            }
            r=r+arm*area;
        }
        F q=rise*(r-rim0),s=float(basin::bankDepth)/(float(basin::bankDepth)+absF(q));
        layer=layer+rise*rim0+q*s;
        if constexpr(shading){
            F fade=1-mask(mix(rim0,r,sq(s)),rise>0);
            F strike=rise*sq(s)*da*(float(1.92*6.)*t*(1.f-t));
            V warp=(rimSlope-middleSlope)*float(basin::bankScale/height[6])+
                   middleSlope*float(basin::ridgeScale);
            V grade=ground.pool.rise*(rise*mix(F(1),dr,sq(s)))+warp*strike;
            g=g*fade+grade;
            bedGradient=bedGradient*fade+grade;
            // The spill shoulder attenuates the unresolved substrate
            // as well as the resolved bed. At the dry crest the bed
            // gain is zero. Extrapolating the old variance there would
            // mix open water into the forest at the pressure boundary.
            missing.height=missing.height*sq(fade);
            missing.slope=missing.slope*sq(fade);
            unresolvedRidge=unresolvedRidge*sq(fade);
        }
    }
    F submerged=0;
    V stream(0);
    F riverWet=0,riverCover=0,margin=0,sedimentLoad=0,plunge=0,jet=0;
    V issued(0.f);
    // A narrow optical cone at high altitude can still resolve the
    // river bed directly below. Omnidirectional horizon construction,
    // however, traverses lateral points up to hundreds of kilometres
    // from that bed. Keep its original local chart support and optical
    // taper for the distant neighbouring watersheds.
    F riverRange=distance;
    if(id==0&&frame.chart.active){
        riverRange=distance*frame.catchmentScale();
        if(frame.radialProfile)riverRange=hi(riverRange,len(p));
        else riverRange=hi(riverRange,distance*(1.f/19.f));
    }
    if(id==0&&frame.chart.active&&any((riverRange<10300.f)&(dot(p,p)>frame.chart.empty*frame.chart.empty-.0001f))){
        auto flow=hydro::query<shading>(frame.chart,p,riverRange,layer+(frame.level-7790.f),banks);
        // Solve hydraulic head independently from bathymetry. A local
        // dip in the lake bed must never pull a tributary uphill again.
        if(any(ground.pool.head>0)){
            F depth=(frame.low+ground.pool.head)-layer;
            auto joins=(ground.pool.head>0)&(depth>0)&(flow.delta>depth)&(flow.delta<depth+1.f/1024.f);
            flow.delta=sel(joins,depth,flow.delta);
        }
        layer=layer+flow.delta;
        if constexpr(shading){
            F fill=1;
            const auto deposits=(ground.pool.head>0)&(flow.delta>0);
            if(any(deposits)){
                F free=(layer+(frame.level-7790.f))-ground.pool.head;
                F fraction=mask(smooth(0.f,.84f,flow.delta-free)*smooth(.15f,.018f,free),deposits);
                fill=1-fraction;
                submerged=flow.delta*fraction;
            }
            V gradient=(V(flow.dx,flow.dy,flow.dz)+bankGradient*flow.db)*fill;
            F scale=1-flow.cover*fill;
            g=g*scale+gradient;
            bedGradient=bedGradient*scale+gradient;
            // Bathymetry can differ by a few packed increments on a
            // shallow sill. The exposed head controls momentum there.
            F moving=fill;
            if(any(ground.pool.head>0)){
                F free=(layer+(frame.level-7790.f))-ground.pool.head;
                moving=sel(ground.pool.head>0,smooth(1.f/256.f,.5f,free),fill);
            }
            stream=V(flow.fx,flow.fy,flow.fz)*moving;sedimentLoad=flow.deposit;
            // The eroded bank and soil share the same displacement.
            // Combine the signed gains before integrating the variance.
            unresolvedRidge=unresolvedRidge*sq(scale+(flow.db*fill)*(.655f*.201f/.221f));
            riverWet=flow.wet*fill;riverCover=flow.cover*fill;margin=flow.margin;
            plunge=flow.plunge;jet=flow.jet;issued=V(flow.ox,flow.oy,flow.oz);
        }
    }
    if constexpr(shading){
        if(id==0)missing.slope=missing.slope+unresolvedRidge*(.221f*.221f);
    }
    if(id>=2)frame.evolution.apply<shading>(p,frame.raw,layer,g,bedGradient,missing.height,missing.slope);
    if(id>=2)frame.grade.apply<shading>(p,frame.level,layer,rubble,rubbleSlope,g,bedGradient,missing.height,missing.slope);
    F h=lo(hi(layer,frame.low+ground.pool.head),frame.high);
    rock=rock+(1-rock)*missing.rock;
    if constexpr(!shading)return Bed{layer,h,ground.pool.head};
    else return Surface{g,layer-submerged,h,rock,grain,crust,ridges,dune,vein,sediment,fine,
            missing.height,missing.slope,missing.pigment,missing.vein,missing.spread,bedGradient,rangeGradient,divideGradient,stream,riverWet,riverCover,margin,sedimentLoad,residual,plunge,jet,ground.pool.head,issued};
}
template<bool shading>
inline auto evaluate(const Frame& frame,V p,F distance,F footprint,F oblique=1){
    if(frame.id==0)return planetSurface<shading,0>(frame,p,distance,footprint,oblique);
    if(frame.id==2)return planetSurface<shading,2>(frame,p,distance,footprint,oblique);
    return planetSurface<shading,-1>(frame,p,distance,footprint,oblique);
}
} // namespace peri::geo
