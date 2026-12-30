#pragma once
// Gas cavities cut into the frozen skin. Trace the exit of the view
// ray inside each elongated pore, then test whether the ray from that
// point toward the sun can escape through the actual opening.
struct Pores {
    V normal;
    F direct,opening,heat;
};
inline Pores bubbles(const Frame& f,V dp,F footprint,V d,V macro,V n,V flow,F foam,F carved=0){
    Pores state{n,1.f,1.f,0.f};
    if(!any(footprint<.026f)||!any(carved<1.f))return state;
    V sun=key();
    F touched=0;
    auto flowBand=mineral::read(f,dp,footprint,12,0xa8317261u);
    F mixin=flowBand.value;
    F mu=sat(-dot(d,macro));
    F angle=dot(sun,macro);
    flow=flow-macro*dot(macro,flow);
    // Jets stretch bubbles along the liquid trajectory. The vertical
    // radius stays small enough to live inside the centimetre crust.
    for(int k:{13,14,15}){
        const auto& a=f.layers[k];
        F cone=footprint*a.scale;
        F resolve=smooth(.259f,.054f,cone)*smooth(.08f,.407f,mu);
        if(!any(resolve>0))break;
        F prior=f.layers[k-1].origin*(a.kind>=9?.075f:1.f);
        // The directions of stretching and the center spacing both
        // change with the surrounding flow band.
        F warp=mixin*(2.381f+.207f*foam);
        F u=dot(V(a.axisU),dp)+(a.phaseX-.391f*prior)+.713f*warp;
        F v=dot(V(a.axisV),dp)+(a.phaseY+.277f*prior)-.847f*warp;
        F w=dot(V(a.axisW),dp)+(a.phaseZ-.197f*prior)+.317f*warp;
        F i=floorF(u),j=floorF(v),l=floorF(w);
        I hash=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(l),pitchZ),ivec(int32_t(uint32_t(a.salt)+0x307435a7u))));
        F e=corner(hash),b=corner(addi(hash,ivec(pitchY))),c=corner(addi(hash,ivec(pitchZ)));
        F chance=corner(addi(hash,ivec(0x7812b393u)));
        F grade=corner(addi(hash,ivec(0xbc52713bu)));
        V point(u-i-.5f-.284f*e,v-j-.5f-.284f*b,w-l-.5f-.284f*c);
        F rim=hi(hi(absF(u-i-.5f),absF(v-j-.5f)),absF(w-l-.5f));
        float wavelength=a.wavelengthMeters;
        V offset=(V(a.axisU)*point.x+V(a.axisV)*point.y+V(a.axisW)*point.z)*wavelength;
        F radius=(k==13?.096f:.155f)+.065f*grade+.019f*foam;
        F stretch=.233f+.183f*e;
        F squeeze=(k==13?.737f:.157f)+.127f*c;
        auto map=[&](V x){return x-flow*(stretch*dot(x,flow))+macro*(squeeze*dot(x,macro));};
        V p=map(offset);
        F inside=sq(radius)-dot(p,p);
        F edge=hi(.0001f,cone*(.16f+.53f*radius));
        F cap=smooth(-1.f,1.f,inside/edge);
        F band=smooth(-.273f,.417f,1.36f*foam+.57f*mixin-.621f+chance);
        // The natural bed now has physical vesicle walls. Retain the
        // older cover only where the protected apron still needs it.
        F weight=cap*resolve*band*smooth(.496f,.371f,rim);
        if(f.carved.live)weight=weight*(1.f-carved);
        if(!any(weight>0))continue;
        V ray=map(d);
        F inv=1/hi(.001f,dot(ray,ray));
        F t=-dot(p,ray)*inv;
        F far=hi(0,t+sqrtF(hi(0,sq(t)+inside*inv)));
        V end=p+ray*far;
        V normal=map(end);
        normal=normal*(-1/sqrtF(hi(1.e-7f,dot(normal,normal))));
        F depth=far*mu;
        V projected=end+map(sun)*(depth/hi(.012f,angle));
        F disk=smooth(-1,1,(sq(radius)-dot(projected,projected))/edge)*smooth(0,.067f,angle);
        F escape=sq(radius)/(sq(radius)+1.4f*sq(depth));
        touched=hi(touched,weight);
        state.normal=mix(state.normal,normal,.893f*weight);
        state.direct=state.direct*mix(1.f,disk,.783f*weight);
        state.opening=state.opening*mix(1.f,.386f+.554f*escape,weight);
        state.heat=hi(state.heat,weight*sat(depth*5.f));
    }
    state.normal=sel(touched>0,state.normal*(1/sqrtF(hi(1.e-6f,dot(state.normal,state.normal)))),n);
    return state;
}
