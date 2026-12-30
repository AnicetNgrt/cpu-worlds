#pragma once
// In peri::geo. All optical path lengths are in metres. Convert the
// existing renderer's display-like values to/from local linear energy.
namespace iceflow {
inline V linear(V c){return c*c;}
inline V display(V c){return V(sqrtF(hi(0,c.x)),sqrtF(hi(0,c.y)),sqrtF(hi(0,c.z)));}
inline F extinction(F x){
    // Exp(-x), with a [1/2] Pade step, followed by four squarings.
    F a=lo(32.f,hi(0,x))*.0625f;
    F e=(1-a*.333333333f)/(1+a*(.666666667f+.166666667f*a));
    return pow16(e);
}
struct Flux{F reflectance,transmittance,clear;};
struct Slab{V reflectance,transmittance,clear;};
inline Flux transport(F absorption,F scatter,F metres){
    // Finite two-flux slab. Direct transmission and scattered
    // transmission share an energy budget. The infinite-slab albedo
    // is the limit as the rear interface recedes into the medium.
    F sum=absorption+scatter;
    F k=sqrtF(absorption*(absorption+2*scatter));
    F asymptote=scatter/(sum+k);
    F tau=extinction(k*metres);
    F norm=1/hi(.00001f,1-sq(asymptote*tau));
    F t=(1-sq(asymptote))*tau*norm;
    F r=(1-sq(tau))*asymptote*norm;
    return {r,t,lo(t,extinction(sum*metres))};
}
inline Slab slab(F scatter,F metres,F impurity){
    // Warren and Brandt (2008), ice Ih. Absorption 4*pi*k/lambda
    // at 650, 560 and 470 nm. Inclusions add selective absorption.
    auto r=transport(.27646f+.033f*impurity,scatter,metres);
    auto g=transport(.06370f+.051f*impurity,scatter,metres);
    auto b=transport(.00523f+.093f*impurity,scatter,metres);
    return {V(r.reflectance,g.reflectance,b.reflectance),V(r.transmittance,g.transmittance,b.transmittance),V(r.clear,g.clear,b.clear)};
}
inline F fresnel(F cosine){
    F m=1-sat(cosine);
    return .0181f+.9819f*m*pow4(m);
}
inline V inward(V d,V n){
    constexpr float eta=1.f/1.3106f;
    F cosine=sat(-dot(d,n));
    F transmitted=sqrtF(hi(0,1-sq(eta)*(1-sq(cosine))));
    return norm(d*eta+n*(eta*cosine-transmitted));
}
} // namespace iceflow
