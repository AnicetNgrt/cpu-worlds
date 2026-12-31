#pragma once
// Included in peri::geo after iceflow.hpp. Source, view and surface normals
// are in the same frame. RGB path lengths use metres throughout.
namespace firn {
inline F angle(F cosine){
    F x=sat(absF(cosine));
    F a=((-.0187293f*x+.074261f)*x-.2121144f)*x+1.5707288f;
    F r=a*sqrtF(1-x);
    return sel(cosine<0,3.14159265f-r,r);
}
// Negi & Kokhanovsky, The Cryosphere 5 (2011), equations 1, 3, 4 and 6.
// Keep the attenuation exponent and the finite illumination product
// separate. The ideal BRDF diverges at joint grazing incidence.
// The analytic reflection approximation gains 20.7% at the
// grazing limit. Balance the angular kernel symmetrically at both
// endpoints. Coefficients fit a 512-cosine x 512-azimuth quadrature.
// The remaining small margin keeps a nonabsorbing layer below unity.
inline F balance(F u){
    F a=((3.0435032f*u+9.76989212f)*u+2.47516095f)*u+.835425639f;
    F b=((-.595563883f*u-7.20570241f)*u-7.42603639f)*u+.0914083088f;
    return .99972f*(a+sqrtF(u)*b);
}
struct Path {F direct,escape;};
inline Path optical(F theta,F down,F up){
    F p=11.1f*iceflow::extinction(theta*4.98473282f)+
         1.1f*iceflow::extinction(theta*.80214091f);
    F sum=down+up;
    F r=.25f*(1.247f+1.186f*sum+5.157f*down*up+p);
    r=r*balance(down)*balance(up);
    return {down*r/hi(.00001f,sum),(9.f/49.f)*(1+2*down)*(1+2*up)*sum/r};
}
inline V tint(F path,F dust){
    // Wavelength-dependent mineral absorption increases toward blue.
    // Pristine ice uses the same wavelengths as the bulk slab below.
    F red=sqrtF(hi(0,(.27646f+.58f*dust)*path));
    F green=sqrtF(hi(0,(.06370f+.83f*dust)*path));
    F blue=sqrtF(hi(0,(.00523f+1.18f*dust)*path));
    // For weak absorption the [1/1] exponential approximant is
    // sufficient and avoids three vector library calls per ray.
    auto weight=[](F x){return sat((2-x)/(2+x));};
    return V(weight(red),weight(green),weight(blue));
}
// What the air of Glacia leaves of the main sun at this height, against the sun overhead. up: cosine between the vertical and the sun. metres: as the ground's height, from the radius in core.h.
inline V airOf(F metres,F up){
    const auto& air=radiometry::solar<4>();
    const F high=hi(0.f,metres*1.e-6f-radiometry::base(4));
    const V low=air.light(high,up),noon=air.light(high,F(1.f));
    return V(low.x/hi(.01f,noon.x),low.y/hi(.01f,noon.y),low.z/hi(.01f,noon.z));
}
// Its hue alone, brightness 1; for light whose strength is known already.
inline V hueOf(F metres,F up){const V a=airOf(metres,up);return a*(1.f/hi(.02f,dot(a,V(.2126f,.7152f,.0722f))));}
inline V powder(F eyeSun,F mu,F down,F rough,F wet,F exposure,F dirt,F visible,
                F day,V fill,F mineral,F frost,F spark,V star,F left){
    F a=angle(eyeSun);
    F angular=sat(rough/(1+rough));
    F cos0=sat(.5f*(down+sqrtF(sq(down)+angular*sat(1-sq(down))+.0015f)));
    F cosine=sqrtF(sat(sq(mu)+angular*.135f+.0002f));
    Path q=optical(a,cos0,cosine);
    // Effective absorption length. For this synthetic frost B=1.6,
    // g=.84, grain diameters 0.095 to 1.44 mm.
    F age=sat(.47f*wet+.31f*exposure+.87f*mineral-.267f*frost);
    F length=(16.f*1.6f/(9.f*.16f))*(.000095f+.001345f*sq(age));
    F dust=hi(0,.019f+.37f*dirt+3.74f*sq(mineral));
    V albedo=tint(length*sq(q.escape),dust);
    F low=smooth(.41f,-.21f,down);
    V sun=mix(V(1.075f,1.089f,1.14f),V(.951f,1.03f,1.161f),.73f*low);
    // Pure snow reflects all colours nearly alike: the blue of shade is the sky's, given once, by fill.
    V environment=fill*(.82f*(.73f+.46f*exposure));
    V arriving=V(hi(0.f,fill.x),hi(0.f,fill.y),hi(0.f,fill.z))+V(.0005f);
    F strength=dot(arriving,V(.2126f,.7152f,.0722f));
    V fresh=V(.0034f,.0062f,.0112f)*left+arriving*(.0459f*day*sat(.76f+.17f*exposure)/strength);
    V primary=sun*star*(q.direct*visible*0.711f);
    V indirect=environment+fresh;
    V linear=primary*albedo+indirect*tint(length,dust);
    linear=linear+V(.833f,.948f,1.073f)*star*(spark*visible);
    return skylight::display(linear);
}
} // namespace firn
