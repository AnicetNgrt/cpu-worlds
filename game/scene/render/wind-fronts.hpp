#pragma once
// The same low-frequency motion drives resolved shoots and the
// unresolved layer below them. The world phase is split in double
// precision at the observer, with all relative distances in metres.
namespace peri::geo {
struct WindFronts {
    // The response of a damped shoot to a wind harmonic. Forcing angular
    // frequency w, natural frequency w0, damping ratio z. The transfer from
    // applied static deflection to a moving axis is
    //     1 / (1 - (w/w0)^2 + 2 i z w/w0).
    // The slow pressure field controls loading and damping. No accumulated
    // phase or integration step is tied to when a pilot visited the tree.
    struct Response {
        float lag=0,gain=1;
        static Response pole(float w,float w0,float z){
            float r=w/w0,a=1.f-r*r,b=2.f*z*r;
            return {std::atan2(b,a),1.f/std::sqrt(a*a+b*b)};
        }
    };
    Response grassA,grassB,grassC,grassD,frontMode,skirtMode;
    // Two wind fronts carry the shorter wave train across several
    // adjacent stands. Their body-space phases are independent of
    // where the observer stands and which representation is visible.
    static constexpr Vec crest{.0541f,-.0326f,.0271f};
    static constexpr Vec crossing{-.0173f,.0261f,.0419f};
    float advance=0,recede=0,skirt=0,reverse=0,wFront=.5f,wSkirt=.5f;
    float a=0,b=0,c=0,d=0;
    float backA=0,backB=0,backC=0,backD=0;
    float gain=1,direction=1,lateral=0,canopy=1,dew=0;
    Vec flow{},across{};
    static constexpr Vec broad{.107f,-.1195f,.053f};
    static constexpr Vec middle{.393f,-.192f,.408f};
    static constexpr Vec small{1.37f,.831f,.91f};
    static constexpr Vec skew{-.337f,.47f,.282f};
    float wa=1,wb=1,wc=1,wd=1;
    static F oscillate(F x){
        F t=frac(x*.15915494309f+.5f)-.5f;
        F u=t*(8.f-16.f*absF(t));
        return u*(.775f+.225f*absF(u));
    }
    static F pairF(float forward,float reverse,F x,float t){
        return oscillate(forward-x)*t+oscillate(reverse-x)*(1.f-t);
    }
    inline V lean(V p,V n,F width)const{
        F landscape=pairF(skirt-skirtMode.lag,reverse+skirtMode.lag,dot(p,V(crossing)),wSkirt)*skirtMode.gain;
        F front=pairF(advance-frontMode.lag,recede+frontMode.lag,dot(p,V(crest))-.69f*landscape,wFront)*frontMode.gain;
        F gust=pairF(a-grassA.lag,backA+grassA.lag,dot(p,V(broad))-.893f*front,wa)*grassA.gain;
        F wave=pairF(b-grassB.lag,backB+grassB.lag,dot(p,V(middle))-.373f*gust,wb)*grassB.gain;
        F ripple=pairF(c-grassC.lag,backC+grassC.lag,dot(p,V(small))-.684f*wave,wc)*grassC.gain*smooth(1.37f,.231f,width);
        F turn=pairF(d-grassD.lag,backD+grassD.lag,dot(p,V(skew))+.281f*gust,wd)*grassD.gain;
        F gustLoad=-.139f+.631f*front+.267f*landscape+.443f*gust+.226f*wave+.217f*turn;
        F rush=.5f+.5f*gustLoad/sqrtF(.25f+gustLoad*gustLoad);
        F pressure=.674f+1.231f*rush*rush;
        F speed=pressure*(.182f+.141f*front+.112f*gust+.107f*wave+.0261f*ripple+.077f*turn);
        F side=pressure*(.037f*landscape+.067f*wave-.073f*gust+.014f*ripple-.076f*turn);
        V bend=V(flow)*(gain*speed)+V(across)*(gain*side);
        bend=bend-n*dot(n,bend);
        return bend*(1.f/sqrtF(1.f+1.9f*dot(bend,bend)));
    }
};
}
