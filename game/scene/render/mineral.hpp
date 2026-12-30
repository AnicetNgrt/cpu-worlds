#pragma once
// Included in peri::geo after Intersection. Independent mineral phases live
// on the same rotating 3-D bases as contact relief. Cancel the previous
// octave's shift before applying the mineral-specific domain warp.
inline V solidPoint(const Frame& f,const Intersection& hit){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on?hit.dp+hit.up*(hit.field.raw-f.low):hit.dp;}
namespace mineral {
struct Layer {
    F value;
    V rise;
    F cone,weight;
    F joint(F offset,F thickness) const {
        F x=value+offset;
        F radius=hi(.00001f,thickness);
        F width=sqrtF(sq(radius)+sq(cone)*(.18f+.13f*dot(rise,rise)));
        // A Gaussian seam convolved with the footprint. Its integral
        // survives the transition to the area mean for unresolved cells.
        F seam=bell(x/width)*(radius/width);
        return mix(1.81f*radius,seam,weight);
    }
};
inline Layer read(const Frame& frame,V dp,F footprint,int k,uint32_t salt,F modulation=0){
    auto layer=frame.layers[k];
    F cone=footprint*layer.scale;
    F w=smooth(.997f,.238f,cone);
    if(!any(w>0))return {0,V(0),cone,0};
    F hold=k?frame.layers[k-1].origin*(layer.kind>=9?.075f:1.f):0.f;
    layer.kind=0;
    layer.salt=int32_t(uint32_t(layer.salt)+salt);
    auto a=sample<true,true>(layer,dp,modulation-hold);
    V rise=(V(layer.axisU)*a.du+V(layer.axisV)*a.dv+V(layer.axisW)*a.dw)*layer.wavelengthMeters;
    return {a.h*w,rise*w,cone,w};
}
// A broken three-dimensional crust. Every face comes from a pair of
// adjacent material domains. All simplex orders reuse the exact same
// corners and pass the same pair of winning weights across an edge.
struct Slab {
    F field,gap,cone,filter;
    F aperture(F width) const {
        F sigma=sqrtF(width*width+1.49f*sq(cone));
        return mix(2.785f*width,bell(gap/sigma)*(width/sigma),filter);
    }
};
inline Slab fracture(const Frame& frame,V dp,F footprint,int k,uint32_t salt,F modulation,V* bevel=nullptr){
    const auto& a=frame.layers[k];
    F cone=footprint*a.scale;
    F projected=smooth(.751f,.084f,cone);
    if(!any(projected>0))return {0,0,cone,0};
    F q=modulation-(k?frame.layers[k-1].origin*(a.kind>=9?.075f:1.f):0.f);
    F u=dot(V(a.axisU),dp)+a.phaseX+.391f*q;
    F v=dot(V(a.axisV),dp)+a.phaseY-.277f*q;
    F w=dot(V(a.axisW),dp)+a.phaseZ+.197f*q;
    F i=floorF(u),j=floorF(v),m=floorF(w);
    F x=u-i,y=v-j,z=w-m;
    I t=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(m),pitchZ),ivec(int32_t(uint32_t(a.salt)+salt))));
    I tx=addi(t,ivec(pitchX)),ty=addi(t,ivec(pitchY)),tz=addi(t,ivec(pitchZ));
    F first=corner(t),last=corner(addi(tz,ivec(pitchX+pitchY)));
    F px=corner(tx),py=corner(ty),pz=corner(tz);
    F xy=corner(addi(tx,ivec(pitchY))),xz=corner(addi(tx,ivec(pitchZ))),yz=corner(addi(ty,ivec(pitchZ)));
    F e=sel(x>y,sel(x>z,px,pz),sel(y>z,py,pz));
    F f=sel(x>y,sel(y>z,xy,xz),sel(x>z,xy,yz));
    F minimum=lo(lo(x,y),z),maximum=hi(hi(x,y),z);
    F middle=x+y+z-maximum-minimum;
    F b0=1-maximum,b1=maximum-middle,b2=middle-minimum,b3=minimum;
    F w0=b0*(1+.728f*first),w1=b1*(1+.728f*e),w2=b2*(1+.728f*f),w3=b3*(1+.728f*last);
    F s0=hi(w0,w1),s1=hi(w2,w3);
    F best=hi(s0,s1),second=hi(lo(s0,s1),hi(lo(w0,w1),lo(w2,w3)));
    if(bevel){
        // Derivative of the winning minus the runner-up barycentric
        // weight. The rounded shoulders of a chilled plate inherit its
        // actual face orientation, even on steeply banked channels.
        auto sign=[&](F w){return sel(w<best,sel(w<second,0.f,-1.f),1.f);};
        F d0=sign(w0)*(1+.728f*first),d1=sign(w1)*(1+.728f*e);
        F d2=sign(w2)*(1+.728f*f),d3=sign(w3)*(1+.728f*last);
        auto rank=[&](F x){return sel(x<maximum,sel(x>minimum,d2-d1,d3-d2),d1-d0);};
        V g=V(a.axisU)*rank(x)+V(a.axisV)*rank(y)+V(a.axisW)*rank(z);
        *bevel=g*(a.wavelengthMeters*projected);
    }
    return {(b0*first+b1*e+b2*f+b3*last)*projected,best-second,cone,projected};
}


inline V lean(V ng,V n,V rise,F strength){
    return norm(ng+(n*dot(n,rise)-rise)*strength);
}
} // namespace mineral
