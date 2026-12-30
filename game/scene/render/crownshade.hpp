#pragma once
// Project an angular cap onto the cosine-weighted receiver hemisphere.
// Its projected silhouette is an ellipse where the cap is above the
// horizon. For a clipped cap, close the ellipse with the horizon arc.
namespace undercut {
inline F aperture(F cosine,F sine){
    F z=hi(-1.f,lo(1.f,cosine));
    F s2=sine*sine;
    F projected=s2*sat(z);
    auto partial=absF(z)<sine;
    if(any(partial)){
        F c=sqrtF(sat(1.f-s2));
        F y=sqrtF(hi(1.e-19f,s2-z*z));
        F horizon=met::angle(y,c);
        F ellipse=met::angle(y,-c*z);
        projected=sel(partial,(horizon-c*y+z*s2*ellipse)*(1.f/3.14159265358979f),projected);
    }
    return sat(projected);
}
// The near-field cap approximates the silhouette, with its support
// distance evaluated against the individual shape's actual halfspaces.
// Reference the eroded skin at the receiver to avoid a dark rim at
// the larger convex hull. Empty space cannot cast a finite contact.
struct Shelter {
    float scale,inverse,range,radius,coverage;
    int index;
    Shelter(int i,const Block& b,float visible):scale(b.scale),inverse(1.f/b.scale),
            range(b.extent+1.55f*b.scale),coverage(visible*b.opacity),index(i){
        float width=std::min(b.planes[2].extent,b.planes[4].extent);
        radius=.916f*std::sqrt(width*b.planes[0].extent);
    }
    inline F portion(const Block& b,V receiver,V normal,F width,F weight,F owner)const{
        V away=receiver-V(b.centre);
        F d2=dot(away,away);
        auto active=(weight>0.f)&(d2<range*range)&(absF(owner-float(index))>.5f);
        if(!any(active))return 0;
        V arm=away*inverse;
        F gap=-1.f;
        for(auto& p:b.planes){
            gap=hi(gap,dot(arm,V(p.axis))-p.extent);
        }
        active=active&(gap<1.55f);
        if(!any(active))return 0;
        F erosion=b.wear<.5f?.027f:b.wear<.9f?.071f:.123f;
        if(any(active&(gap<.16f))){
            F fresh=b.spall(arm);
            erosion=mix(erosion,fresh,smooth(.16f,.027f,gap));
        }
        F distance=hi(0.f,gap+erosion);
        // Pixel variance broadens the separation at a grazing contact.
        F span=width*(.289f*inverse);
        F sine=radius/sqrtF(sq(radius+distance)+sq(span));
        F z=-dot(normal,away)/sqrtF(hi(1.e-12f,d2));
        F cone=aperture(z,sine);
        F gate=smooth(1.55f,.52f,distance);
        return mask(cone*gate*coverage,active);
    }
};
}
