#pragma once
#include "rings.hpp"
#include "ephemeris.hpp"
// Radiance returning to the giant from both faces of its ring. Tabulate
// a view integral over the same annuli seen from orbit. The three
// directions needed at a receiver are its normal, the star and the ring
// pole. The table contains no camera, time or photographic data.
namespace peri::ringshine {
struct Table {
    static constexpr int slopes=16,ordinates=64,phases=24;
    static constexpr int line=phases+1,page=(ordinates+1)*line;
    alignas(64) float value[(slopes+1)*page]{};
    struct Annulus {double r,tau,albedo,area;};
    static Annulus annulus(double r,double width){
        auto z=ringsim::zone(F(float(r)),F(float(width)));
        return {r,z.tau.v[0]+z.dust.v[0],.519+.399*z.ice.v[0],z.area.v[0]};
    }
    static double edge(double x){
        x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);
    }
    // Diffuse slab, signed opening. The observer sees reflection from
    // above and transmission from below. The shadow of the planet is
    // a separate term, evaluated at the annulus, before integration.
    struct Slab {
        double mu,incident,depth,albedo,area,above,below;
        double first(double eta,double escape,bool same)const{
            return same?mu*(1.-incident*escape)/(mu+eta):
                (std::abs(mu-eta)>1.e-6?mu*(incident-escape)/(mu-eta):escape*depth/eta);
        }
        // First scatter escapes in both directions. Only the energy
        // that remains in the slab can feed further scatter events.
        // Integrate the projected hemisphere once per radius and
        // opening angle. The escaping term below the rings uses the
        // same two-stream depth as the directly visible ring.
        void prepare(const Annulus& a,double slope){
            mu=slope;
            incident=std::exp(-a.tau/mu);
            depth=a.tau;albedo=a.albedo;area=a.area;
            constexpr int samples=64;
            double single=0.,projected=0.;
            for(int i=0;i<samples;i++){
                double eta=(i+.5)/samples,escape=std::exp(-depth/eta);
                double w=(2./samples)*eta;
                single+=w*.25*albedo*(first(eta,escape,true)+first(eta,escape,false));
                projected+=w*(1.-escape);
            }
            double transfer=std::exp(-depth*std::sqrt(3.*(1.-albedo)));
            double extra=std::max(0.,albedo*mu*(1.-incident)-single);
            // A diffuse photon can scatter more than once. Close the
            // series with a finite escape probability per subsequent
            // event. The reflected + transmitted energy never exceeds
            // the incident flux, even at grazing illumination.
            double survive=albedo*.56/(1.-.44*albedo);
            above=extra*survive/(std::max(1.e-9,projected)*(1.+transfer));
            below=above*transfer;
        }
        double flux(double eta,bool same)const{
            double escape=std::exp(-depth/eta);
            return area*(.25*albedo*first(eta,escape,same)+(same?above:below)*(1.-escape));
        }
    };
    Table(){
        constexpr int rays=18,radial=40;
        constexpr double pi=3.141592653589793,body=16.,dr=16./radial;
        Annulus disk[radial];
        for(int i=0;i<radial;i++)disk[i]=annulus(19.+(i+.5)*dr,dr*.51);
        // Precompute the azimuth seen from each side of the illuminated
        // meridian. A grazing stellar angle may light only part of a gap.
        double az[rays][phases+1][2],face[rays];
        for(int j=0;j<rays;j++){
            const double a=(j+.5)*pi*.36/rays;
            face[j]=std::cos(a);
            for(int k=0;k<=phases;k++){
                const double b=std::acos(k*(2./phases)-1.);
                az[j][k][0]=std::cos(a+b);
                az[j][k][1]=std::cos(a-b);
            }
        }
        // A projected area element subtends dA * cos(eta) / distance^2.
        // Integrate over the receiver's upper hemisphere and clip
        // rays whose ring intercepts fall in the planetary umbra.
        Slab slab[radial];
        for(int i=1;i<=slopes;i++)for(int t=0;t<=ordinates;t++){
            double mu=i*(1./slopes),elev=2.*t/ordinates-1.;
            const double m=std::sqrt(1.-mu*mu),h=std::sqrt(1.-elev*elev);
            if(!t)for(int j=0;j<radial;j++)slab[j].prepare(disk[j],mu);
            if(!elev||h<=body/35.)continue;
            double norm=0.,shadowed[phases+1]{};
            for(auto& a:disk){
                const double r=a.r;
                if(r*h<body)continue;
                const double limb=std::sqrt(r*r-body*body);
                // Half an azimuthal bin plus the stellar radius.
                const double pen=.0041*r+.5*pi*.36/rays*std::sqrt(std::max(0.,body*body-r*r*mu*mu));
                for(int j=0;j<rays;j++){
                    const double along=r*h*face[j]-body;
                    if(along<=0.)break;
                    const double d=std::sqrt(r*r-body*body-2.*body*along);
                    const double eta=body*std::abs(elev)/d;
                    const double flux=slab[&a-disk].flux(eta,elev>0.);
                    const double omega=eta*r*(dr*.36/rays)/(d*d);
                    // Lambertian incidence with a small isotropic
                    // component from the upper scattering layer.
                    const double ray=omega*flux*(.23+.72*along/d);
                    if(r*mu>body+pen){norm+=2.*ray;continue;}
                    double off=.5+.5*limb/pen,scale=.5*r*m/pen;
                    for(int k=0;k<=phases;k++)
                        shadowed[k]+=ray*(edge(off+scale*az[j][k][0])+edge(off+scale*az[j][k][1]));
                }
            }
            for(int k=0;k<=phases;k++)value[i*page+t*line+k]=float(norm+shadowed[k]);
        }
    }
    F read(V n,V axis,V lamp)const{
        F lat=dot(n,axis),slope=dot(lamp,axis);
        F norm=sqrtF(hi(1.e-8f,(1-sq(slope))*(1-sq(lat))));
        F azimuth=(dot(n,lamp)-lat*slope)/norm;
        F x=sat(.5f+.5f*azimuth)*phases;
        F y=sat(.5f+.5f*sel(slope<0,-lat,lat))*ordinates;
        F z=sat(absF(slope))*slopes;
        F a=lo(phases-1,floorF(x)),b=lo(ordinates-1,floorF(y)),c=lo(slopes-1,floorF(z));
        I ix=toI(a+b*line+c*page);
        auto load=[&](int k){
#ifdef __AVX512F__
            return F(_mm512_i32gather_ps(ix,value+k,4));
#else
            return F(_mm512_i32gather_ps(value+k,ix,4));
#endif
        };
        auto row=[&](int k){return mix(load(k),load(k+1),x-a);};
        auto plane=[&](int k){return mix(row(k),row(k+line),y-b);};
        return mix(plane(0),plane(page),z-c);
    }
    static const Table& get(){
        static const Table table;
        return table;
    }
};
} // namespace peri::ringshine
