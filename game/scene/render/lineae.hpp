#pragma once
// Tidal fracture families in kilometres in the planet's Cartesian frame.
// A tensile crack changes direction when the next stress cycle begins.
// Opposing crossings bury the older strain and expose fresh blue ice.
namespace lineae {
struct Ribbon {
    F damage=0,rim=0,stain=0,open=0;
    V rise=V(0);
};
inline Ribbon trace(const Frame& f,V n,F footprint,F wear,F joint){
    Ribbon out;
    auto family=[&](int k,float width,float interval,float run,float phase,float bow,float weight,float iron){
        const auto& layer=f.layers[k];
        float km=layer.wavelengthMeters*(f.r*.001f);
        V pole(layer.axisU),along(layer.axisV),side(layer.axisW);
        F v=dot(n,along)*km,w=dot(n,side)*km;
        // The slow trend bends each plate in a different stress regime.
        // Cell edges are outside the compact taper, including the cusps.
        F u=dot(n,pole)*km+phase+v*w*((k&1?-.169f:.226f)/11000.f);
        F i=floorF(u/interval+.5f);
        I seed=addi(muli(toI(i),pitchZ),ivec(int32_t(0x43f379abu+12389891u*k)));
        F a=corner(seed),b=corner(addi(seed,ivec(pitchY)));
        F spectral=(v+.81f*b*w)/run*(1+.473f*a)+4.839f*a;
        F tide=spectral*.2941f+.32f*b;
        F slow=tide-floorF(tide);
        F heave=sq(slow*(1-slow))*16.f-.433f;
        F lobe=spectral-floorF(spectral);
        F cycle=(4*lobe*(1-lobe)-.64f);
        F sag=w*(.021f*a+.009f*w*(1.f/11000.f))+.063f*interval*heave;
        F offset=u-(i+.212f*a)*interval+sag+bow*cycle*(.84f+.42f*b);
        F cone=footprint*.001f;
        F beam=width*(.873f+.398f*a);
        F tapered=smooth(.471f*interval,.286f*interval,absF(u-i*interval));
        F broken=smooth(-.148f,.29f,.42f*wear+.13f*b+.238f*joint+.45f*heave+.082f);
        F spread=cone*.528f;
        F e=weight*tapered*broken;
        F dist=absF(offset+.187f*beam*joint+.082f*beam*wear);
        F margin=beam*(.85f+.252f*b+.337f*joint+.234f*heave);
        auto stripe=[&](F shift,F half)->F{
            F blur=sqrtF(sq(half)+sq(spread));
            return bell((dist-shift)/blur)*(half/blur)*e;
        };
        F stain=stripe(0,beam*1.72f);
        F rim=stripe(margin*.93f,beam*.21f);
        F split=stripe(0,beam*.194f);
        F suture=stripe(margin*.296f,beam*.094f);
        F damage=stain+.34f*rim;
        out.damage=hi(out.damage,damage);
        out.open=hi(out.open,split);
        out.rim=hi(out.rim,rim+.51f*suture);
        out.stain=hi(out.stain,(stain-.37f*rim-.31f*split)*sat(iron-.436f*b));
        F flank=(dist-.93f*margin)/(.21f*beam+spread);
        F shear=sel(offset>0,F(1.f),F(-1.f))*flank*rim;
        out.rise=out.rise+(pole+along*((4-8*lobe)*bow/run))*(-.068f*layer.wavelengthMeters*shear);
    };
    family(0,103.f,3901.f,1277.f,321.f,148.f,1.f,1.05f);
    family(2,78.f,2530.f,810.f,1411.f,-79.f,.97f,.71f);
    family(5,48.f,2310.f,883.f,-514.f,54.f,.96f,.99f);
    family(9,21.f,1693.f,442.f,612.f,-29.f,.92f,.59f);
    family(12,36.f,1710.f,670.f,-310.f,35.f,.82f,.91f);
    return out;
}
} // namespace lineae
