#pragma once
// Included in seedbedLight. Linear reflected power from the area
// actually exposing a dielectric interface, averaged over this receiver.
// Height-correlated Smith masking follows Heitz (JCGT 3(2), 2014).
struct Earth {
    F bed,leaves,wet;
    F area,rough,alpha,f0;
    inline Earth(F clast,F planting,F moisture,F fragments,F variance):
        bed(clast),leaves(planting),wet(moisture){
        // Water trapped between grains darkens the pigment before it
        // becomes a coherent film. A fresh plane fills first. Litter
        // interrupts it and a rind of fine grit keeps it broad.
        F pool=sq(wet)*sat(.58f+.418f*bed-.46f*leaves);
        F exposed=sat(.092f+.151f*bed+.081f*fragments-.073f*leaves);
        area=mix(exposed,F(.89f),pool);
        f0=.039f-.0186f*wet;
        F dry=.762f-.304f*bed+.108f*leaves-.083f*fragments;
        rough=lo(.905f,mix(dry,F(.079f),pool)+.48f*variance);
        alpha=sqrtF(rough);
    }
    inline F integrated(F c)const{
        // Hemispherical directional integral of the same single-scatter
        // BSDF used below. Fit the constant and fifth-power moments
        // independently. Values use squared GGX slope parameter rough.
        F g=1.f/(1.f+c*((.07987f+alpha*(2.64853f-1.88074f*alpha))/
                (c+.24454f+.28456f*alpha)+3.89403f*rough-2.11563f*alpha-.12217f));
        F x=pow4(1.f-c)*(.05093f-.00568f*alpha+c*(.04537f+.23659f*c-.15869f*alpha))/
                      (alpha+.01434f+c*(.07442f*alpha-.17558f+.47993f*c));
        return area*(g*f0+(1.f-f0)*x);
    }
    inline F average()const{
        // Hemispherically average the same energy share to normalise
        // diffuse transport through the interface in both directions.
        F g=1.06945f+alpha*(-.7184f+alpha*(-.13914f+.19929f*alpha));
        F x=.03702f+alpha*(-.10494f+alpha*(.11729f-.04733f*alpha));
        return area*(g*f0+(1.f-f0)*x);
    }
    inline F stellar(V normal,V view,V dir,F cosIn,F cosOut)const{
        // Fresnel is set by the ray's angle to the reflecting facet.
        // Using cosOut here makes a rough hillside facing away from
        // the eye shine when the illuminating star is behind the eye.
        V half=dir+view;
        F size=dot(half,half);
        F inv=1.f/sqrtF(hi(1.e-10f,size));
        F oblique=1.f-sat(dot(view,half)*inv);
        F fresnel=f0+(1.f-f0)*pow4(oblique)*oblique;
        F nh=sat(dot(normal,half)*inv);
        F shape=rough/sq(1.f-(1.f-rough)*sq(nh));
        F projection=cosIn*sqrtF(rough+(1.f-rough)*sq(cosOut))+
                      cosOut*sqrtF(rough+(1.f-rough)*sq(cosIn));
        return area*fresnel*shape*(.5f*cosIn/hi(.0015f,projection));
    }
};
// Compose physically tangent slopes before normalisation. The substrate
// sets the fine-scale angle envelope. A vanishing projected face hands
// its normal back to the visible slope instead of turning it inside out.
inline V facet(V ng,V view,V grain,V bank,F coverage,F bed,F growth){
    V t=bank*(.689f+.145f*bed-.232f*growth)+
        (grain-ng)*(coverage*(.392f+.146f*bed-.12f*growth));
    t=t-ng*dot(t,ng);
    F limit=.397f+.243f*bed-.131f*growth;
    t=t*(limit/sqrtF(sq(limit)+dot(t,t)));
    F front=dot(view,ng);
    F drop=hi(0.f,-dot(view,t));
    F clearance=hi(.005f,front);
    F visible=clearance/sqrtF(sq(clearance)+sq(drop));
    // A foreshortened footprint can still hit a visible lip when
    // the mean of its filtered parent normals points behind the eye.
    // Preserve the tangent component on the last visible hemisphere.
    V face=ng+t*visible;
    return norm(face+view*hi(0.f,.001f-dot(face,view)));
}
