#pragma once
// Freshwater whitewater from dissipated wave energy. Heat, sediment,
// and gas do not have a source merely because a shoreline is present.
namespace lakeBreak {
constexpr float breaker=.73f;
inline F fraction(F x){
    // Solve (1-Q)/(-log Q) = (Hrms / Hmax)^2 with Q in [0,1].
    // This nonnegative rational approximation matches both endpoints
    // and the limiting derivative at x = 1. Max absolute error 1.8e-5.
    F t=1.f-x;
    F numerator=1.f+t*(1.644123367f+t*(1.752566913f+t*(1.39904225f+t*1.192791128f)));
    F denominator=.002740451225f+x*(-.03627360921f+x*(.2427864494f+x*(-.7435905094f+x*1.534337218f)));
    return sat(sq(sq(sq(x)))*numerator/denominator);
}
struct Gas {
    F probability=0.f;
    F alpha=0.f;
    F scale=0.f;
    F head=0.f;
    F power=0.f;
    void solve(F significant,F period,F elevation,F span,F shore,F cosine,F activity){
        if(!any(period>0.f))return;
        significant=mask(significant,period>0.f);
        period=hi(.01f,period);
        constexpr float gravity=9.80665f,tension=.000072f,diameter=.0027f;
        const float rise=std::sqrt(.5f*gravity*diameter+2.f*tension/diameter);
        constexpr float workDepth=12.f*tension/(gravity*diameter);
        // Dissipation per unit area and density on a breaking wave
        // is g (gamma h)^2/(4T). A fraction converts to new surface
        // and immersed-air potential energy. A spherical bubble of
        // diameter D costs 6 sigma/D in surface energy per unit gas
        // volume. Its projected cross section is 1.5/D per unit volume.
        F cost=(.375f*.012f*breaker*breaker)/(diameter*rise*period);
        F path=cost*activity/sqrtF(.4375f+.5625f*sq(cosine));
        F start=lo(1.f,hi(-1.f,elevation));
        F cut=significant*(.7071067812f/breaker);
        F inv=1.f/span;
        F knot=lo(1.f,start+hi(0.f,cut*inv+(elevation-start)));
        F bend=lo(1.f,start+hi(0.f,2.f*cut*inv+(elevation-start)));
        F last=lo(1.f,start+hi(0.f,3.8f*cut*inv+(elevation-start)));
        if(!any((last>start)&(significant>0.f)))return;
        // The wet aperture has density 3(1-z²)/4 over [-1,1].
        // Integrate on both sides of full saturation. This is the
        // same continuous depth distribution used for shore and bed.
        F integral=0.f,chance=0.f,work=0.f,represent=0.f,opaque=0.f;
        auto sample=[&](F z,F weight,bool clipped){
            F h=hi(0.f,(z-elevation)*span);
            F p=clipped?F(1):fraction(sat(sq(cut/hi(.00001f,h))));
            F density=.75f*(1.f-sq(z))*weight*p;
            F energy=density*sq(h);
            F gas=path*sq(h)*h/(h+workDepth);
            integral=integral+density*gas;
            // A quadratic reciprocal on 1/16-th depth limits the
            // residual opacity bias of the small-optical-depth branch.
            F part=gas*.0625f;
            F obstacle=part*(1.f+.5f*part);
            F r=1.f/(1.f+obstacle),s=sq(r),u=sq(s),v=sq(u);
            opaque=opaque+density*obstacle*r*(1.f+r)*(1.f+s)*(1.f+u)*(1.f+v);
            chance=chance+density;
            work=work+energy;
            represent=represent+h*density;
        };
        auto third=[&](F lower,F upper,bool clipped){
            F width=upper-lower;
            sample(lower+.1127016654f*width,.2777777778f*width,clipped);
            sample(lower+.5f*width,.4444444444f*width,clipped);
            sample(lower+.8872983346f*width,.2777777778f*width,clipped);
        };
        if(any(knot>start)){
            F width=knot-start;
            sample(start+.0694318442f*width,.1739274226f*width,true);
            sample(start+.3300094782f*width,.3260725774f*width,true);
            sample(start+.6699905218f*width,.3260725774f*width,true);
            sample(start+.9305681558f*width,.1739274226f*width,true);
        }
        if(any(bend>knot))third(knot,bend,false);
        if(any(last>bend)){
            F tail=last-bend;
            sample(bend+.2113248654f*tail,.5f*tail,false);
            sample(bend+.7886751346f*tail,.5f*tail,false);
        }
        F invArea=1.f/hi(.000001f,1.f-shore);
        scale=integral*invArea;
        probability=chance*invArea;
        power=work*invArea*(.25f*gravity*breaker*breaker/period);
        head=represent/hi(.000001f,chance);
        alpha=sat(opaque*invArea);
    }
};
}
