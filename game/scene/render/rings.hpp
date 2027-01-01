#pragma once
// The rings of Aurelia. What they are made of: ring-blocks.hpp. How a ray goes through them: ring-drift.hpp. Science: planets/rules/aurelia.md.
#include "parts.hpp"
#include "camera-space.hpp"
#include "maps.hpp"
#include "ring-drift.hpp"
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace peri::ringsim {
// Distances in renderer units (1000 km). One second is one orbital second.
// A uniform 1000 kg/m^3 planet of radius 16,000 km has GM ~1.145e15 SI.
inline constexpr double GM=.001145;
inline constexpr float outerRadius=34.98f,innerRadius=18.80f;
inline constexpr float dustHalf=.000030f;       // the sheet's half height, blocks and all
inline constexpr double twoPi=6.2831853071795864769;
inline double omega(double r){return std::sqrt(GM/(r*r*r));}

struct D {
    double x,y,z;
    D()=default;
    D(Vec p):x(p.x),y(p.y),z(p.z){}
    D(double x,double y,double z):x(x),y(y),z(z){}
    D operator+(D b)const{return {x+b.x,y+b.y,z+b.z};}
    D operator-(D b)const{return {x-b.x,y-b.y,z-b.z};}
    D operator*(double k)const{return {x*k,y*k,z*k};}
    double dp(D v)const{return x*v.x+y*v.y+z*v.z;}
    D cp(D v)const{return {y*v.z-z*v.y,z*v.x-x*v.z,x*v.y-y*v.x};}
    double length()const{return std::sqrt(dp(*this));}
    D unit()const{return (*this)*(1./length());}
    Vec f()const{return {float(x),float(y),float(z)};}
};
inline D local(const Camera& c){
    const auto p=camera_space::relative(c,1);
    return {p.x,p.y,p.z};
}
// E(-x) on [0,20], repeated squaring of a fourth-order expansion. Avoid
// subtracting nearly equal transmittances in the grazing transmission lobe.
inline F expNeg(F x){
    F y=lo(20.f,hi(0.f,x))*(-1.f/64.f);
    return sq(pow32(1+y*(1+y*(.5f+y*(.16666667f+y*.04166667f)))));
}
inline F occultation(V pos,V l,F footprint,float angle=.0051f){
    F span=hi(0,-dot(pos,l));
    F w=.081f+span*angle+footprint*.63f;
    F radius=len(pos+l*span);
    return ease(sat(.5f+(radius-16.05f)*(.5f/w)));
}
#include "filaments.hpp"
// Same normal optical depth for the observer and for direct illumination
// projected onto the gas giant. Blur the shadow by a finite stellar disc.
inline F shadow(V n,V k,F footprint,float radius=-1){
    // The projected crossing uses signed direction. Optical depth is
    // positive from either face, including after the seasonal equinox.
    const F incidence=dot(k,ringAxis());
    F transit=-dot(n,ringAxis())/signCopy(hi(.000001f,absF(incidence)),incidence);
    V p=(n+k*transit)*16;
    F r=len(p);
    auto active=(transit>0)&(r>innerRadius-.5f)&(r<outerRadius+.5f);
    if(!any(active))return 0;
    F angle=radius;
    if(radius<0.f){
        const auto& star=ephemeris::sun();
        angle=float(star.mainAngle);
        if(ephemeris::enabled())
            angle=sel(dot(k,lightVector(star.amber))>dot(k,lightVector(star.key)),float(star.amberAngle),angle);
    }
    F w=hi(.024f,16*(footprint+absF(transit)*angle*2));
    auto z=zone(r,w);
    return mask(z.area*(1-expNeg((z.tau+z.dust)/hi(.0001f,absF(incidence)))),active);
}
struct Column {F entry,exit,nd,slope;};
// Match flight's double-precision pole. Casting the axis to float
// before projecting the eye offsets the crossing by up to 13 cm.
inline D pole(){return D(-.28,.94,.20).unit();}
struct Ring {
    D axis,origin,ex,ey;
    double height,radial,time;
    // At interplanetary distances both faces of a 60 m sheet can
    // round to the same float. Clip relative to a point still outside
    // the whole annulus. Only angular footprints need the full distance.
    float advance=0;
    ephemeris::Light stellar;
    V p,N,rad,tan;
#include "ring-aperture.hpp"
    // Keep material, pressure and illumination referenced to the same
    // observer, including the two partial shoulders of the ring chart.
    static void align(const Camera& c,double time,D axis,D& origin,
                      D& ex,D& ey,double& height,double& radial){
        height=origin.dp(axis);
        D flat=origin-axis*height;
        radial=flat.length();
        ex=radial<1.e-8?axis.cp(D(0,1,0)).unit():flat.unit();
        ey=axis.cp(ex);
        // ringLocal rotates the nearby eye to the rounded wire time.
        // TMS1/MOT1 restore the shutter. Undo exactly that rotation once
        // so every orbit, epicycle, shadow and guiding centre uses it.
        // With a full peer list the legacy eye and float time stay paired.
        double shift=double(c.time)-time;
        if(c.nearBody==1&&shift!=0&&radial>18.63&&radial<35.37&&std::abs(height)<.62){
            auto fade=[](double t){
                t=std::clamp(t,0.,1.);return t*t*(3.-2.*t);
            };
            double edge=std::max({0.,19.-radial,radial-35.});
            double turn=fade(1.-edge/.37)*fade((.62-std::abs(height))/.56)*omega(radial)*shift;
            ex=ex*std::cos(turn)-ey*std::sin(turn);
            ey=axis.cp(ex);
            origin=ex*radial+axis*height;
        }
    }
    static D eyeAt(const Camera& c){
        D position=local(c),ex,ey;
        double height,radial;
        align(c,c.preciseTime(),pole(),position,ex,ey,height,radial);
        return position;
    }
    // A precise packet carries a local eye turned with the legacy
    // float date. Match the physical observer once for anchored objects.
    // A moving ring always takes the original wire camera in align().
    static Camera station(const Camera& c){
        Camera eye=c;
        if(c.nearBody==1 && double(c.time)!=c.preciseTime()){
            const D p=eyeAt(c);
            eye.nearEye[0]=p.x;
            eye.nearEye[1]=p.y;
            eye.nearEye[2]=p.z;
        }
        return eye;
    }
    std::optional<Drift> drift;
    IN_GIANT explicit Ring(const Camera& c)
#ifdef PART_GIANT
    :axis(pole()),origin(local(c)),time(c.preciseTime()),stellar(ephemeris::at(1,time)){
        align(c,time,axis,origin,ex,ey,height,radial);
        const double range=origin.length();
        if(range>192.)advance=float(range-48.);
        const D base=axis.cp(D(0,1,0)).unit();const auto& all=Spectrum::get();
        drift.emplace(Pieces::get(),std::max(1.,radial)*1e6,std::atan2(ex.dp(axis.cp(base)),ex.dp(base)),height*1e6,time,GM*1e18,[&](double r){return double(all.at(r*1e-6));});
        p=origin.f();N=axis.f();rad=ex.f();tan=ey.f();
        const bool near=std::abs(height)<.0041&&radial>18.5&&radial<35.5;
        detector.init(c,radial,height,near);
    }
#else
    ;
#endif
    inline Column path(V d,F far,Column& tail)const{
        F nd=dot(d,N),slope=dot(d,rad);
        F ny=hi(1.e-13f,absF(nd)),sig=signCopy(1,nd);
        F h=(float(height)+advance*nd)*sig;
        far=far-advance;
        F loT=hi(0,(-dustHalf-h)/ny),hiT=lo(far,(dustHalf-h)/ny);
        // Intersect the actual outside of the finite annular cylinder.
        F k=hi(.0000001f,1-sq(nd));
        F b=slope*float(radial);
        F outer=float(radial*radial-outerRadius*outerRadius),hole=float(radial*radial-innerRadius*innerRadius);
        if(advance>0){
            const F crosswise=dot(d,tan),x=float(radial)+slope*advance,y=crosswise*advance;
            b=x*slope+y*crosswise;
            const F r2=sq(x)+sq(y);
            outer=r2-outerRadius*outerRadius;hole=r2-innerRadius*innerRadius;
        }
        F det=sq(b)-k*outer;
        F r=sqrtF(det);
        F entry=hi(loT,(-b-r)/k);
        F exit=lo(hiT,(-b+r)/k);
        exit=sel(det>0,exit,-1);
        // The hole can remove the middle of the visible segment, or
        // remove all of it when the midplane falls in front of the giant.
        F inner=sq(b)-k*hole;
        F inside=sqrtF(inner);
        F left=(-b-inside)/k,right=(-b+inside)/k;
        auto split=(inner>0)&(left<exit)&(right>entry);
        tail={sel(split,hi(entry,right),exit),exit,nd,slope};
        return {entry,sel(split,lo(left,exit),exit),nd,slope};
    }
    // One stretch of the ray through the sheet, laid over `color`. Returns how much of what stands behind is hidden.
    IN_GIANT F lay(V d,V& color,F& depth,F pixel,const Column& q)const
#ifdef PART_GIANT
    {
        const Mask in=q.exit>q.entry;if(!any(in))return 0;
        const auto& all=Spectrum::get();const V here(dot(d,rad),dot(d,tan),q.nd);
        const auto zone=[&](F X,F width){                  // X, width: metres; near the eye without the steps of a float
            if(radial>all.left+.03&&radial<all.left+all.span-.03&&::peri::all((absF(X)<2.e4f)&(width<400.f))){
                Zone q=all.local(radial,X*1e-6f);q.lean=all.lean(F(float(radial))+X*1e-6f,width*1e-6f);return q;}
            Zone q=all.read(F(float(radial))+X*1e-6f,width*1e-6f);q.lean=all.lean(F(float(radial))+X*1e-6f,width*1e-6f);return q;
        };
        const V one=key(),two=sunlight();const auto turned=[&](V l){return V(dot(l,rad),dot(l,tan),dot(l,N));};
        const Light lights[2]={{turned(one),V(1.f,.968f,.943f)*float(stellar.mainFlux)},{turned(two),V(.112f,.070f,.037f)*float(stellar.amberFlux)}};
        const auto seen=[&](int l,F t){return occultation(p+d*(t*1e-6f),l?two:one,t*1e-6f*pixel,float(l?stellar.amberAngle:stellar.mainAngle));};
        // The lit half of the planet lights the ring.
        const F middle=lo(q.exit,q.entry+.5f);const V at=p+d*(advance+middle);const F r=hi(16.f,len(at)),day=sat(.5f-.5f*dot(one,at)/r);
        const V glow=V(.893f,.593f,.356f)*((.012f+.075f*sq(day))*sq(16.f/r)*float(stellar.mainFlux));
        V light;F solid;const F hidden=mask(drift->trace(here,q.entry*1e6f,q.exit*1e6f,pixel,zone,lights,2,seen,glow,light,solid,
            advance*1e6f,(float(height)+advance*q.nd)*1e6f),in);
        light=light*1.3f;const auto over=[&](F behind,F front){return sqrtF(mix(sq(behind),front,hidden));};color=V(over(color.x,light.x),over(color.y,light.y),over(color.z,light.z));      // colours are kept as roots of light
        depth=sel(in&(solid<1e12f),lo(depth,solid*1e-6f),depth);
        return hidden;
    }
#else
    ;
#endif
};
}
