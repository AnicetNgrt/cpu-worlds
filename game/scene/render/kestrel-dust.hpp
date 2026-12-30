#pragma once
#include "kestrel-state.hpp"

namespace kestrel {
// A slot in the 64-knot ring buffer can name two different parcels
// across a missed snapshot. Never draw the chord from an escaped grain
// back to a newly active vent. A gap can contain unobserved emissions.
// Only the two measured populations are represented here.
struct Plume {
    Ephemeris::Segment poses;
    unsigned steps;
    Basis at[2],birth[2];
    explicit Plume(Ephemeris::Segment p)
        :poses(p),steps(p.b->tick-p.a->tick),
         at{{0,p.time()},{1,p.time()}},birth{{0,p.b->when},{1,p.b->when}}{}
    struct Parcel {
        XYZ center;
        double radius,tau,shade;
    };
    static double blend(double v){
        v=std::clamp(v,0.,1.);return v*v*(3.-2*v);
    }
    static Parcel held(const Point& p,double factor){
        return {{p.x,p.y,p.z},p.r,p.tau*factor,p.shade};
    }
    inline Parcel parcel(int i)const{
        const auto& a=poses.a->dust[i];
        const auto& b=poses.b->dust[i];
        const double t=poses.mix,u=1-t;
        if(!a.tau&&!b.tau)return {};
        if(t<=0||!steps)return held(a,1);
        if(t>=1)return held(b,1);
        const unsigned slot=i/vents;
        const unsigned age=(poses.a->tick-slot)%knots;
        if(a.tau&&b.tau&&steps<knots-age){
            // The projected integral of (1-rho^2)^(5/2) is proportional
            // to tau times radius squared. Conserve this quantity through
            // expansion and the solver's terminal loss of column density.
            double ra=a.r,rb=b.r,r=ra*u+rb*t;
            double column=a.tau*ra*ra*u+b.tau*rb*rb*t;
            return {{a.x*u+b.x*t,a.y*u+b.y*t,a.z*u+b.z*t},r,column/(r*r),a.shade*u+b.shade*t};
        }
        // Old material has zero column by age 63. A new ten-second
        // emission interval starts no earlier than this same instant.
        const double elapsed=t*steps;
        const double remaining=std::min(steps,knots-1-age);
        if(a.tau&&elapsed<remaining)return held(a,1-elapsed/remaining);
        if(!b.tau)return {};
        const unsigned endAge=(poses.b->tick-slot)%knots;
        double visible=blend(1-u*steps/std::min(steps,1+endAge));
        if(!visible)return {};
        auto p=held(b,visible);
        if(!endAge){
            // System::emit attaches a newborn to the rotating host at
            // the end of its flux interval. Follow that mouth during
            // the interval. Vents 0..23 belong to the primary.
            int host=(i%vents)>=24;
            auto& rock=poses.b->solids[host];
            XYZ offset=p.center-XYZ{rock.x,rock.y,rock.z};
            p.center=poses.position(host)+at[host].world(birth[host].local(offset));
        }
        return p;
    }

    // Finite clouds sample each stellar shadow independently. For a
    // centred opaque disc, integrating the compact projected kernel gives
    // 1 - (1 - (disc / radius)^2)^(7/2). Use that upper bound and smoothly
    // approximate off-axis overlap, including the near side of the cloud.
    static double occluded(XYZ delta,XYZ source,double aperture,double disc,double radius){
        double travel=delta.dot(source);
        if(travel<=-radius)return 0;
        double penumbra=aperture*std::max(0.,travel);
        double width=std::sqrt(radius*radius+penumbra*penumbra);
        double d2=(delta-source*travel).mag2();
        if(d2>=(disc+width)*(disc+width))return 0;
        double outer=std::max(0.,1.-disc*disc/(width*width));
        double bound=1.-outer*outer*outer*std::sqrt(outer);
        double separation=std::sqrt(d2);
        double edge=std::max(0.,disc-width);
        double flank=blend((disc+width-separation)/(disc+width-edge));
        double side=blend(.5+.5*travel/radius);
        return bound*flank*side;
    }
};
}
