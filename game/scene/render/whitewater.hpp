#pragma once
// Included within peri::geo, before brook.hpp and ocean.hpp.
// The caller knows where air enters the water and how it is carried on.
// This file only knows how that much foam looks. It takes no clock, no
// eye and no distance: the size of a pixel on the water is enough.
namespace whitewater {
inline F eighth(F a){return sqrtF(sqrtF(sqrtF(hi(a,1.e-7f))));}
// Normal quantile (Tukey) and normal distribution (Hastings).
inline F quantile(F a){return (eighth(a)-eighth(1.f-a))*5.36f;}
inline F normal(F z){
    F t=absF(z),q=1.f+t*(.196854f+t*(.115194f+t*(.000344f+t*.019527f)));
    q=.5f/sq(sq(q));
    return sel(z>0.f,1.f-q,q);
}
// value: the part of the pattern this pixel resolves, variance known.
// The rest, up to variance 1, is averaged in closed form. The mean over
// the water is the amount at every pixel size, from 1 m to orbit.
inline F cover(F amount,F value,F known){
    constexpr float soft=.20f; // a thin film is not opaque
    F rest=hi(soft,1.f+soft-known);
    return mask(normal((value+quantile(sat(amount))*sqrtF(F(1.f+soft)))/sqrtF(rest)),amount>.0005f);
}
struct Foam {
    F cover=0; // share of the pixel under foam
    F shade=1; // light on the bubbles, mean 1
};
// read(k,offset): cell noise of layer k at the carried position plus the
// offset in metres, mean 0 and variance 1. metres(k): its wavelength.
// run: unit direction of the current. sun: its unit tangent on the water.
template<class Read,class Metres>
inline Foam foam(Read&& read,Metres&& metres,F amount,F age,V run,V sun,F pixel){
    Foam out;
    if(!any(amount>.0005f))return out;
    // Fresh foam is dense and full of bubbles. It drains within seconds
    // to a net of threads that the current draws out.
    F old=smooth(.6f,7.f,age);
    F total=0,known=0,value=0,light=0;
    // A shorter run gives rounder patches. Its five samples then agree with
    // each other: divide by what their sum varies, so the amount stays true.
    auto alike=[&](float steps){return 1.f/sq(1.f+4.f*sq(steps)*dot(run,run));};
    F even=1.f/sqrtF(5.f+8.f*alike(1.f)+6.f*alike(2.f)+4.f*alike(3.f)+2.f*alike(4.f));
    for(int k=11;k<=14;++k){
        const float w=metres(k);
        F share=k==11?F(.42f)+.20f*old:k==12?F(.60f):k==13?F(.56f)-.10f*old:F(.50f)-.20f*old;
        total=total+sq(share);
        F seen=smooth(.95f*w,.22f*w,pixel);
        if(!any(seen>0.f))continue;
        F x;
        if(k==11||k==12){
            x=0;
            for(int j=-2;j<=2;++j)x=x+read(k,run*(.8f*w*float(j)));
            x=x*even;
            x=mix(x,(.7979f-absF(x))*1.6589f,old*.8f);
        }else x=read(k,V(0.f));
        value=value+share*seen*x;
        known=known+sq(share*seen);
        if(k>=12)light=light+seen*(k==12?.13f:k==13?.19f:.15f)*((k==12?read(k,V(0.f)):x)-read(k,sun*(.22f*w)));
    }
    F scale=1.f/total;
    out.cover=cover(amount,value*sqrtF(scale),known*scale);
    out.shade=hi(.55f,1.f+light);
    return out;
}
// What stands in the current at a fixed spot leaves a trail that fades
// downstream. read looks upstream and returns the height of the bed.
template<class Read> inline F trail(Read&& read,V at,V run,float step){
    F best=0;float gain=1.f;
    for(int j=0;j<6;++j){best=hi(best,smooth(.50f,.80f,read(at-run*(step*float(j))))*gain);gain*=.76f;}
    return best;
}
}
