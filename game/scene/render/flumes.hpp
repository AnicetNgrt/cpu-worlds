#pragma once
// Included once in geo::brook after alluvium.hpp.
// Two overlapping body-centred lattices carry a scalar potential.
// Parallel transport its derivative into the surface, then rotate the
// gradient by 90 degrees. Away from the bank this secondary velocity
// is divergence free. No screen coordinates enter the construction.
namespace flumes {
struct Tube {F head=0;V slope=V(0);};
inline Tube pressure(const Frame& f,int j,V p,uint32_t salt){
    alluvium::Parcel q(f,j,p,salt);
    const auto& t=f.layers[j];
    auto raw=arete::crest<true>(q.t,q.x,q.y,q.z,true);
    // 0.134 scalar variance in the compact radial basis; the prior
    // wave covariance uses 0.13665. Slopes returned in cell units.
    return {raw.tint*1.0097f,(V(t.axisU)*raw.x+V(t.axisV)*raw.y+V(t.axisW)*raw.z)
                             *(t.wavelengthMeters*(1.f/.434f))};
}
inline Tube history(const Frame& f,int j,V origin,V velocity,uint32_t salt,float seconds){
    auto phase=ParcelClock::Age::at(f.riverTime/seconds);
    V a=origin-velocity*(seconds*phase.a),b=origin-velocity*(seconds*phase.b);
    Tube first=pressure(f,j,a,salt+phase.first),second=pressure(f,j,b,salt+phase.second+0xbc85a629u);
    F h=smooth(.5f,0.f,absF(F(phase.a)));
    F envelope=sqrtF((26.f/35.f)/(sq(h)+sq(1.f-h)));
    return {mix(second.head,first.head,h)*envelope,mix(second.slope,first.slope,h)*envelope};
}
// A downstream ribbon spends a finite time in the vertical shear
// layer before reaching the luminous shoulder. Select the eddy scale
// from the inlet depth and filter it with the projected footprint.
struct Roller {
    F shear=0,advance=0,line=0,edge=0;
    F activity=0;
    void resolve(const Frame& f,V site,V n,V flow,F speed,F column,F g,F grade,F cone,
                 F& broad,F& ripple){
        F x=smooth(7.53f,1.14f,cone)*g;
        if(!any(x>0.f))return;
        V along=flow*(1.f/hi(.091f,speed)),across=cross(n,along);
        // Keep a finite shear velocity at the shoulder and anchor
        // recirculation to the measured section even during a flood.
        V drift=flow*.671f;
        Tube a=history(f,10,site,drift,0x561e314bu,3.985f);
        V twist=cross(n,a.slope);
        F reach=column/(column+1.79f);
        V swirl=twist*(.12f+.78f*reach);
        F lift=dot(twist,across),curl=dot(twist,along);
        F ribbon=a.head;
        F fine=smooth(1.74f,.181f,cone);
        F fold=0;
        if(any((fine>0.f)&(g>0.f))){
            Tube b=history(f,11,site+swirl,flow*.812f,0x13ba1e75u,1.847f);
            F local=dot(b.slope,across);
            fold=b.head+.143f*local;
            F energy=b.head*fine;
            ripple=sel(g<1.f,mix(ripple,energy,g),energy);
        }
        // Integral depths on a roller range from about 0.5 h to 3 h,
        // with a broader, distorted perimeter. A finer packet receives
        // only the power not already integrated by the detector.
        F band=smooth(.75f,5.7f,column);
        F secondary=.11f+.21f*(1.f-band);
        F fringe=fold*secondary*fine;
        F churn=ribbon+fringe;
        F energy=churn*smooth(6.f,.78f,cone);
        broad=sel(g<1.f,mix(broad,energy,g),energy);
        shear=.78f*ribbon-.13f*curl+.48f*fringe;
        advance=.22f*lift-.47f*ribbon+.35f*fringe;
        F section=sat(.39f+.18f*curl+.31f*fold*fine+.27f*grade);
        // A trough stays clear, the curling forward face retains
        // a thin, highly reflective band. Broaden narrow edges.
        F blur=.124f+.113f*cone;
        line=ease(sat((blur-absF(.81f*shear+.193f*lift-.13f*section))/(blur-.011f)));
        edge=section;
        activity=x;
    }
};
}
