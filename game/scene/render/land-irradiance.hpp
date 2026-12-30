#pragma once
#include "tree-screen.hpp"
// Local irradiance moments of the land under a mobile receiver. Units
// are diffuse white response (radiance times pi). Support is fixed on
// the planet and never follows camera bearing, tiles or field of view.
namespace peri::foliage {
struct LandIncident {
    using D=::ephemeris::Vector;
    D lower{},horizontal{},gradient[3]{},colour{};
    double mass=0.;
    static D band(V value,int i){return {value.x.v[i],value.y.v[i],value.z.v[i]};}
    static V v(D d){return V(float(d.x),float(d.y),float(d.z));}
    static double luma(D v){return .2126*v.x+.7152*v.y+.0722*v.z;}
    template<int T=16>
    static LandIncident solve(const geo::Frame& f,const Field& light,float head,
                              const LandTransport& path,const TreeScreen* trees){
        LandIncident patch;
        D n=D{f.up.x,f.up.y,f.up.z}.unit();
        D e=(std::abs(n.y)<.98?D{0,1,0}:D{1,0,0}).cross(n).unit();
        D b=n.cross(e);
        const float h=std::clamp(head,.67f,130.f);
        constexpr int rays=int(sizeof(F)/4);
        static_assert(T%rays==0);
        for(int k=0;k<T;k+=rays){
            D fan[rays];
            V axis;
            for(int j=0;j<rays;j++){
                double a=(k+j+.5)*::ephemeris::tau/T;
                D t=e*std::cos(a)+b*std::sin(a);
                fan[j]=t;
                axis.x.v[j]=float(t.x);axis.y.v[j]=float(t.y);axis.z.v[j]=float(t.z);
            }
            // Cosine quadrature on the lower hemisphere. Evaluate the
            // actual local height, normal and surface pigment at the
            // projected radius. Project the shell onto the visible part
            // above preceding relief. At a horizon the distant belt
            // carries little nadir energy but substantial side energy.
            F prior=-1.f;
            const float tangent[6]={.31f,.78f,1.36f,2.38f,4.14f,10.06f};
            for(int r=0;r<6;r++){
                float d=h*tangent[r],foot=std::max(.09f,.304f*d);
                V p=axis*d;
                auto land=geo::planetSurface<true,0>(f,p,F(d),F(foot));
                V side=V(f.up);
                V g=land.normal-side*dot(side,land.normal);
                V ng=norm(side-g);
                V u=norm(side+p*(1.f/f.r));
                auto c=geo::terrestrial::sample<true>(u,geo::climate::sample(u),geo::ecology::region(u));
                auto base=geo::terrestrial::close(c,f,p,F(foot),F(1.f));
                V rho=c.albedo*c.albedo;
                F water=smooth(.16f,-.35f,land.raw+f.level-7790.f-land.lake);
                V brine(.022f,.049f,.073f);
                rho=mix(rho,brine,water);
                V diffuse=light.ambient(ng);
                V key=light.keyLight*sat(dot(ng,light.sun));
                V other=light.red*sat(dot(ng,light.amber));
                V power=rho*(diffuse+key+other);
                if(trees&&!trees->list.empty()){
                    // Measure incoming light at the ground, not at the eye.
                    // The minimum quadrature head changes the sampled ring
                    // radii but must not lift or bury the receiving surface.
                    V site=p+side*(land.bed-f.clearance-.5f*d*d/f.r);
                    constexpr float outer=Shell::radius-9.f;
                    F contact=smooth(outer*outer,.28f*outer*outer,dot(site,site));
                    if(any(contact>0.f)){
                        V local=V(path.shift)+site;
                        auto admit=[&](V beam,V ray,float cone){
                            if(!any((beam.x+beam.y+beam.z)>0.f))return beam;
                            F open=trees->beamAt(local,TreeScreen::dir(band(ray,0)),foot,cone);
                            return beam*mix(open,F(1),1.f-contact);
                        };
                        const auto& sun=ephemeris::sun();
                        key=admit(key,light.sun,float(sun.mainAngle));
                        other=admit(other,light.amber,float(sun.amberAngle));
                        // Keep the unresolved material on open paths.
                        // Crown light from the covered upper hemisphere
                        // reaches the exposed bed, never a second crown.
                        F cover=path.closure(site),tilt=dot(ng,side);
                        V visible=light.closure(diffuse,tilt,1.f,cover,V(0));
                        V canopy=V(path.leaf)*(.5f*(1.f+tilt)*cover);
                        power=rho*(visible+key+other)+mix(base*base,brine,water)*canopy;
                    }
                }

                F delta=land.bed-h-.5f*d*d/f.r;
                F edge=r==5?F(0):lo(0.f,delta/sqrtF(sq(delta)+d*d));
                edge=hi(prior,edge);
                for(int l=0;l<rays;l++){
                    double a=prior.v[l],z=edge.v[l],q=(a*a-z*z)/T;
                    if(q<=0.)continue;
                    D E=band(power,l);
                    double w=(z-a)/T,mu=.5*(z+a),cross=std::sqrt(std::max(0.,1.-mu*mu));
                    patch.lower=patch.lower+E*q;
                    patch.horizontal=patch.horizontal+E*(.63661977236758*w*cross);
                    D v=fan[l]*(w*cross);
                    patch.gradient[0]=patch.gradient[0]+E*v.x;
                    patch.gradient[1]=patch.gradient[1]+E*v.y;
                    patch.gradient[2]=patch.gradient[2]+E*v.z;
                    patch.colour=patch.colour+band(rho,l)*q;patch.mass+=q;
                }
                prior=edge;
            }
        }
        return patch;
    }
};
}
