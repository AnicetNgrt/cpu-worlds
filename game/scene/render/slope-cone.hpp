#pragma once
// Fold an isotropic Gaussian slope footprint into an azimuth-symmetric
// GGX microfacet normal distribution. This operates before Fresnel,
// masking and illumination. Slope coordinates use the half vector.
// For r=tan(theta), map r² to x=A/(A+r²). The GGX measure
// with spread A is uniform in x, so preserving the integral of each
// polynomial in x preserves reflected area at every footprint.
namespace slopeCone {
inline F broaden(F a,F unresolved,F sineSquared){
    constexpr float k=5.00000000f;
    F A=a+k*unresolved;
    F D=A+(1.f-A)*sineSquared;
    F x=A*((1.f-sineSquared)/D);
    F core=a/A,m=1.f-core;
    F u=2.f*x-1.f,v=2.f*sqrtF(core)-1.f;
    // The first two terms are the exact far-slope series. Higher
    // terms integrate to 1 - (1+4/k)*core regardless of v.
    F p0=(2.8736954462f)+ u*((-2.2647415367f)+ u*((-1.8145791071f)+ u*((2.8934364498f)+ u*((-0.5646493612f)+ u*((-0.4121992930f))))));
    F p1=(-2.9595505189f)+ u*((-3.0871511756f)+ u*((8.5493589542f)+ u*((-3.2631085708f)+ u*((-6.6198307913f)+ u*((4.9679340653f))))));
    F p2=(-2.5357706479f)+ u*((5.1909860581f)+ u*((-4.3169229769f)+ u*((-3.0503383094f)+ u*((8.2737214498f)+ u*((-4.1784403284f))))));
    F p3=(0.1384945963f)+ u*((2.3105956637f)+ u*((-7.5376992172f)+ u*((4.3468311990f)+ u*((6.1433167278f)+ u*((-5.4248698778f))))));
    F p=p0+v*(p1+v*(p2+v*(p3)));
    F density=core+m*x*(2.f*(1.f+4.f/k)*core+x*p);
    return density*(A/sq(D));
}
}
