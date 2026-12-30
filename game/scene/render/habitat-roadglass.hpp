#pragma once
#include "habitat-causeway.hpp"

namespace peri::metropolis {
// Radiance of a road lens, in the same angular measure as the
// rectangular emitter. Integrate each cell analytically against the
// pixel footprint. The opal face and concentrated ports share a fixed
// budget in every direction, including when both patterns are unresolved.
struct RoadGlass {
    static constexpr float white=1.59f*3.141592654f,scatter=.000542f;
    static F strip(F x,F footprint,F duty){
        auto C=[&](F s){
            F i=floorF(s);
            F v=sat((s-i-.5f)/duty+.5f);
            return i+v*v*(3.f-2.f*v);
        };
        F w=lo(1.f,hi(.004f,footprint)),h=w*.5f;
        return hi(0.f,(C(x+h)-C(x-h))/w);
    }
    template<class Mask> static V visible(const colonies::Surface& s,Mask warm,F level,F size){
        F mu=sat(s.incident.y),inv=1.f/hi(.017f,mu);
        auto link=s.origin>5925363.5f;
        F across=sel(s.origin>5925364.5f,s.incident.z,-s.incident.z);
        F profile=Causeway::optics(mu,across)/hi(.00001f,mu);
        F rating=sel(link,F(1.13f),sel(s.origin>5925360.5f,F(3.05f),F(9.02f)));
        V wide=sel(warm,V(.884f,.851f,.793f),V(.613f,.846f,1.f));
        V core=sel(warm,V(1.f,.595f,.296f),V(.244f,.736f,1.f));
        V spectral=core+wide*CrossBeam::light(mu,across);
        F scale=lo(2.52f,.7425f/hi(.0001f,s.extents.x*s.extents.z));
        F output=white*rating*scale*sq(level);
        // Equal-pitch rows, with full integral cells at both edges.
        F nx=hi(2.f,floorF(16.f*s.extents.x+.5f)),nz=hi(2.f,floorF(17.5f*s.extents.z+.5f));
        F dx=.5f*nx/hi(.0001f,s.extents.x),dz=.5f*nz/hi(.0001f,s.extents.z);
        F x=s.coordinates.x*dx+.5f*nx,z=s.coordinates.z*dz+.5f*nz;
        F wx=size*dx*sqrtF(1+sq(s.incident.x*inv)),wz=size*dz*sqrtF(1+sq(s.incident.z*inv));
        // A moulded reflector diffuses towards the rim instead of
        // terminating the phosphor at an infinitesimal metal joint.
        // Include the finite spread through the cover in the width.
        wx=sqrtF(sq(wx)+.00144f);wz=sqrtF(sq(wz)+.00144f);
        F phosphor=strip(x,wx,.323f)*strip(z,wz,.371f);
        F opal=strip(x,wx,.979f)*strip(z,wz,.983f);
        // Only the diffuse escape component reaches the edges. The
        // moulded beam stays in the forward ports. Partition escape by
        // the projected areas, retaining the same angular intensity.
        constexpr float lip=.266f;
        F side=s.extents.y*(absF(s.incident.x)/hi(.001f,s.extents.x)+absF(s.incident.z)/hi(.001f,s.extents.z));
        F cover=sat(mu/hi(.00001f,mu+lip*side));
        F escape=lo(profile,Causeway::opal);
        F forward=(profile-escape)*mix(phosphor,opal,F(.00226f));
        F bottom=forward+escape*cover*mix(phosphor,opal,F(.0191f));
        F dose=output*(mask(bottom,s.normal.y<-.6f)+mask(escape*cover*lip,absF(s.normal.y)<.6f));
        return spectral*dose;
    }
};
}
