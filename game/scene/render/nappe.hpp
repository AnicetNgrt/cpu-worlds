#pragma once
// Included within peri::geo::brook.
// A strip carries its own water content from the solved crest to the
// impact roller. No observer location enters the hydraulic calculation.
namespace nappe {
constexpr float gravity=9.81f;
// The solver transports unit discharge and its first time moment for
// both reach classes. Absence of the regional survey says nothing
// about the jet carried by a tributary. The moment is zero at its lip.
inline F airborne(const Surface& g){
    F mapped=sat(g.trunk/hi(.0001f,g.riverWet));
    return sel((g.filmDischarge>0.f)&(g.filmTransit>0.f),F(1.f),mapped);
}
// The pressure solver weights airborne momentum by the open
// fraction of an eroded slot. Recover speed in the exposed part
// for the falling film before applying its area to the detector.
// Do not extrapolate into a submerged roller or a channel bank.
inline F falling(const Surface& g){
    auto slot=(g.filmDischarge>0.f)&(g.filmTransit>0.f)&(g.jet>0.f)
             &(g.riverWet>0.f)&(g.riverWet<g.riverCover)
             &(g.trunk<.00001f)&(g.lake<.00001f)&(g.plunge<.012f);
    F speed=g.jet;
    if(any(slot)){
        F open=g.riverWet/hi(.00001f,g.riverCover);
        F limit=gravity*g.filmTransit/hi(.00000001f,g.filmDischarge);
        F physical=lo(limit,g.jet/hi(.00001f,open));
        F slotWidth=smooth(0.f,.23f,absF(g.filmInset))*smooth(0.f,.23f,-g.margin);
        F weight=mask(slotWidth*smooth(.012f,0.f,g.plunge),slot);
        speed=speed+weight*hi(0.f,physical-speed);
    }
    return speed;
}
// The depth below is measured normal to the chute. Project the
// horizontal velocity onto the inclined stream line and the gravity
// onto the normal. Wood / Chanson's uniform limit is 0.9 sin(theta).
// Use the supercritical part of the momentum budget as a local
// development estimate when no along-stream travel time is stored.
inline F skimming(F slope,F speed,F depth){
    const F cs=1.f/sqrtF(1.f+sq(slope));
    const F supported=9.81f*depth*cs*cs*cs;
    const F rapid=sat(1.f-supported/hi(.0001f,sq(speed)));
    return .9f*slope*cs*rapid;
}
// The disturbance carried over the lip acquires the intrinsic
// gravity and capillary wave clock there. Each band retains its
// own planetary phase, independent of the viewing distance. The
// cubic interpolant has <|s'|²>/<|s|²> = 42/13 in one dimension.
// A shutter covers the same elapsed time for every observer. The
// lens velocity changes only the span projected onto the material.
// time is the relative clock span of the recorded interval and
// side is the transverse displacement measured back at the lip.
struct Exposure {
    static constexpr float interval=1.f/56.f;
    F time=interval,side=0.f;
    bool translated=false;
    inline void sweep(const Frame& f,V d,F incidence,V normal,V unit,V across,
                      F speed,F fall,F crossSlope){
        Vec camera=f.shutter;
        if(camera.x==0.f&&camera.y==0.f&&camera.z==0.f)return;
        // Intersect a translated detector ray with the tangent water
        // plane. Our first derivative is exact away from silhouettes.
        translated=true;
        V step=V(camera)*interval;
        V offset=step+d*(dot(normal,step)/incidence);
        side=dot(offset,across);
        // d(age)/dz = -1/fall on the ballistic branch. Project the
        // gradient onto the current and remove its transverse lift.
        F along=dot(unit,offset)/speed;
        F acrossAge=crossSlope*side*hi(0.f,1.f-sq(fall/speed));
        time=interval-(along-acrossAge);
    }
};
    // Predict the shutter mean from the central transverse phase.
    // The compact cubic footprint has a seventh-degree autocorrelation.
    // Integrate it before fitting off-axis support by the projected span.
    inline F smoothSide(F half){
        F x=lo(1.f,half),r=sq(x);
        F near=1.f+(r/52.f)*(-28.f+r*(14.f+x*(-3.5f+x*(-2.f+.75f*x))));
        if(any(half>1.f)){
            F z=sat(2.f-half);
            F tail=35.f-sq(cube(z))*(3.5f+z*(-2.f+.25f*z));
            near=sel(half>1.f,tail/(52.f*hi(1.f,half)),near);
        }
        return near;
    }
// Average a transverse slope along the chord through the water.
// For cubic covariance C, the mean slope conditional on the centre
// slope has gain C'(h)/(h C''(0)). Here C''(0) = -42/13.
inline F chordSlope(F h){
    F x=lo(1.f,h);
    F gain=1.f+sq(x)*((-5.f/3.f)+x*(.625f+x*(.5f-.25f*x)));
    if(any(h>1.f)){
        F a=sat(2.f-h);
        F far=sq(sq(a))*(.625f+a*(-.5f+a*(1.f/12.f)))/hi(1.f,h);
        gain=sel(h>1.f,far,gain);
    }
    return gain;
}
struct Facet {
    V side;
    F across=0,phase=0;
    explicit Facet(V y):side(y){}
};
struct Carrier {
    float hz;
    F half,amplitude,gain;
    static F localVariance(F a){
        F b=sq(a);
        return 1.f+(b/39.f)*(-42.f+b*(56.f+a*(-24.f+a*(-24.f+a*16.f))));
    }
    static F broadVariance(F a){
        F z=hi(0.f,2.f-2.f*a);
        F tail=sq(cube(z))*z*(.5f+z*(-.25f+z*(1.f/36.f)));
        return (70.f*a-263.f/18.f+tail)/(104.f*sq(a));
    }
    static F variance(F a){
        F power=localVariance(lo(.5f,a));
        if(any(a>.5f))power=sel(a>.5f,broadVariance(hi(.5f,a)),power);
        return power;
    }
    Carrier(const Stratum& s,V across,const Exposure& e,float ratio=1.f){
        const double k=6.283185307179586/double(s.wavelengthMeters*ratio);
        const double omega2=k*(9.81+.000072*k*k);
        hz=float(std::sqrt(omega2*(13./42.)));
        // A non-translating lens sees only the launch-time phase.
        // Its support is constant over the whole detector.
        if(!e.translated){
            float h=.5f*hz*Exposure::interval;
            if(h<=.5f){
                half=e.time*(.5f*hz);
                amplitude=sqrtF(localVariance(half));
                gain=amplitude;
                return;
            }
        }
        // A transverse scan can either oppose or follow an advected
        // wave, in the coordinates of the world-locked carrier.
        F scan=dot(V(s.axisW),across)*e.side;
        F span=absF(e.time*hz+scan)*.5f;
        F rest=sqrtF(hi(0.f,sq(e.side*s.scale)-sq(scan)))*.5f;
        half=lo(1.f,span);
        amplitude=sqrtF(variance(half));
        gain=amplitude*smoothSide(rest);
        if(any(span>1.f)){
            // For a shutter longer than the four adjacent knots,
            // retain the known central integral. The remaining lobes
            // contribute only their conditional mean and variance.
            F w=sat(.5f*(span-1.f));
            F tail=263.f/936.f+w*(-35.f/26.f+2.f*w*variance(w));
            F correlation=(35.f/26.f-tail)/(2.f*hi(1.f,span));
            constexpr float central=(70.f-263.f/18.f)/104.f;
            gain=sel(span>1.f,gain*(correlation/central),gain);
        }
    }
    // Derivatives, when requested, are of the SAME cubic exposure as
    // the mass. The salt and phase never change with orientation.
    template<bool profile=false> inline F read(const Frame& f,int index,V p,uint32_t code,F age,F* point=nullptr,Facet* shape=nullptr)const{
        const auto& s=f.layers[index];
        const float warp=-f.layers[index-1].origin;
        double phase=f.riverTime*double(hz);
        auto tick=int64_t(std::floor(phase));
        int32_t salt=int32_t(uint32_t(s.salt)+code+uint32_t(tick)*uint32_t(pitchZ));
        F u=dot(V(s.axisU),p)+s.phaseX+.391f*warp;
        F v=dot(V(s.axisV),p)+s.phaseY-.277f*warp;
        F w=dot(V(s.axisW),p)+s.phaseZ+.197f*warp+float(phase-tick)-age*hz;
        F i=floorF(u),j=floorF(v),k=floorF(w);
        F x=ease(u-i),y=ease(v-j),z=w-k;
        I t=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(k),pitchZ),ivec(salt)));
        F gx=0,gy=0,dx=0,dz=0;
        if constexpr(profile){
            gx=6.f*(u-i)*(1.f-(u-i))*dot(V(s.axisU),shape->side);
            gy=6.f*(v-j)*(1.f-(v-j))*dot(V(s.axisV),shape->side);
        }
        auto slice=[&](I key,F& dy){
            I b=addi(key,ivec(pitchY));
            F a=corner(key),c=corner(addi(key,ivec(pitchX)));
            F d=corner(b),e=corner(addi(b,ivec(pitchX)));
            F l=mix(a,c,x),r=mix(d,e,x);
            if constexpr(profile)dy=gx*mix(c-a,e-d,y)+gy*(r-l);
            return mix(l,r,y);
        };
        // Orient the exposure about the nearer sample. Integrate the
        // central cubic over [-half, half], then replace the exact
        // section crossing into the neighbouring lobe analytically.
        F i0=0,i1=0,ll=0,rr=0;
        F left=slice(t,i0),right=slice(addi(t,ivec(pitchZ)),i1);
        auto leading=z<.5f;
        F low=sel(leading,left,right),high=sel(leading,right,left);
        F r=lo(z,1.f-z);
        F result=mix(low,high,ease(r)+(1.f-2.f*r)*(half*half));
        if(point)*point=mix(low,high,ease(r));
        if constexpr(profile){
            ll=sel(leading,i0,i1);rr=sel(leading,i1,i0);
            dx=mix(ll,rr,ease(r)+(1.f-2.f*r)*sq(half));
            dz=(high-low)*(6.f*r*(1.f-r)-2.f*sq(half));
        }
        F delta=hi(0.f,half-r);
        if(any(delta>0.f)){
            I offset=muli(toI(sel(leading,F(-1),F(2))),pitchZ);
            F da=0,adjacent=slice(addi(t,offset),da);
            F edge=cube(delta)*(.5f/hi(half,1.e-10f));
            if constexpr(profile){
                dx=dx+edge*((da-ll)*(1.f-.5f*delta)-(rr-ll)*(1.f+.5f*delta));
                F ds=3.f*(adjacent-high)-2.f*delta*(adjacent+high-2.f*low);
                dz=dz-(sq(delta)*(.5f/hi(half,1.e-10f)))*ds;
            }
            result=result+edge*((adjacent-low)*(1.f-.5f*delta)-(high-low)*(1.f+.5f*delta));
        }
        F other=hi(0.f,(half+r)-1.f);
        if(any(other>0.f)){
            I offset=muli(toI(sel(leading,F(2),F(-1))),pitchZ);
            F da=0,adjacent=slice(addi(t,offset),da);
            F edge=cube(other)*(.5f/hi(half,1.e-10f));
            if constexpr(profile){
                dx=dx+edge*((da-rr)*(1.f-.5f*other)-(ll-rr)*(1.f+.5f*other));
                F ds=3.f*(adjacent-low)-2.f*other*(adjacent+low-2.f*high);
                dz=dz+(sq(other)*(.5f/hi(half,1.e-10f)))*ds;
            }
            result=result+edge*((adjacent-high)*(1.f-.5f*other)-(low-high)*(1.f+.5f*other));
        }
        if constexpr(profile){
            dz=sel(leading,dz,0.f-dz);
            shape->across=(dx+dz*dot(V(s.axisW),shape->side))/amplitude;
            shape->phase=dz/amplitude;
        }
        return result*(1.f/amplitude);
    }
};
struct Film {
    F head,clear,air,rate,rupture,rms,turbulence,spread;
    void solve(F flow,F downward){
        // Rectangular falling jet. Compute inception head, issuance
        // turbulence and breakup distance from the local specific flow.
        // Powers of q use relative rational fits on [1e-5,200] m²/s.
        F q=lo(200.f,hi(1.e-5f,flow));
        F u=sqrtF(sqrtF(sqrtF(q)));
        F a=.000579715475f+u*(-.01182119864f+u*(.1643103026f+u*(1.358957619f+u*.6048001645f)));
        F b=1.f+u*(1.065588267f+u*.0512397361f);
        F square=.814596908f*a/b;
        head=sq(square);
        F c=-.000457202835f+u*(.00773498981f+u*(-.06299475282f+u*(.5330325989f+u*.8652892466f)));
        F d=1.f+u*(.3618826895f-u*.01928409032f);
        turbulence=.0196869311f*c/d;
        F e=.000778150534f+u*(-.0167669277f+u*(.2878291779f+u*(1.519808029f+u*.5453188604f)));
        F g=1.f+u*(1.245981678f+u*.09098674568f);
        F breakup=5.591076145f*e/g;
        F drop=sq(downward)*(.5f/gravity);
        F total=drop+head;
        rate=sqrtF((2.f*gravity)*total);
        // Bg U = q, then grow the aerated envelope from inception.
        // Castillo's spread starts one head below the physical crest.
        clear=hi(0.f,flow)/rate;
        spread=4.96f*turbulence*square*hi(0.f,sqrtF(2.f*total)-2.f*square);
        air=spread/(spread+clear+.00001f);
        rupture=drop/breakup;
        // The sheet develops turbulent surface velocity on both
        // faces. Approach fluctuations also exist above inception.
        rms=turbulence*rate;
    }
    F path(F view)const{
        // Film core to dispersed ligaments. At breakup the local
        // Weber limit is reached before the largest drops separate.
        F liberated=smooth(.38f,1.52f,rupture);
        F pressure=1.204f*sq(rate);
        F upper=.864f/(pressure+40.f); // We=12, sigma=0.072 N/m
        F size=mix(.0058f,upper,liberated);
        F seed=lo(.083f,turbulence*1.41f)*smooth(0.f,.31f,rupture);
        F active=1.f-(1.f-air)*(1.f-seed);
        F dispersed=mix(active,hi(active,liberated),liberated);
        // Interfacial area (1.5 / D per dispersed volume) with
        // forward scatter removed from extinction. Slant saturates
        // as a line of sight starts to leave the side of the sheet.
        F incidence=sqrtF(.081f+.919f*sq(view));
        return 1.5f*.118f*clear*dispersed/(size*incidence);
    }
};
// Survival of light through a fluctuating projected water mass
// (1+X)^2/(1+variance). Treat unresolved forcing as normal. Its
// conditional Laplace transform is analytic, including at a fully
// unresolved aperture. This conserves the first mass moment and
// avoids evaluating transmittance at only the mean thickness.
struct Aperture {
    F resolved=0,variance=0,missing=0;
    void add(F variation,F weight,F root){
        F v=.13665f*sq(weight);
        resolved=resolved+weight*root*variation;
        variance=variance+v;
        missing=missing+v*(1.f-sq(root));
    }
    F open(F depth)const{
        F norm=1.f+variance;
        F s=norm+2.f*depth*missing;
        F x=lo(64.f,depth*sq(1.f+resolved)/s)*.0625f;
        F u=1.f/(1.f+x*(1.f+.5f*x));
        return sqrtF(norm/s)*sq(sq(sq(sq(u))));
    }
};
}
inline V cascade(const Frame& f,const Intersection& hit,V d,V ng,V across,V velocity,
                F flow,F pixel,F direct,F visibility,F terminator,V bank,const Lamp* incident,F fallSpeed){
    const auto& s=hit.field;
    V n=hit.up,sun=key();
    F face=sat(-dot(d,ng));
    // The speed vanishes at a covered opening and saturates
    // inside the plunge roller. Follow the actual mass-weighted
    // time instead, retaining the ballistic limit on dry reaches.
    F elapsed=fallSpeed*(1.f/nappe::gravity);
    F seconds=(s.filmTransit+1.e-8f*elapsed)/(s.filmDischarge+1.e-8f);
    V lip=hit.dp-s.issued;
    F q=s.filmDischarge*flow;
    nappe::Film film;
    // During hydraulic reattachment vertical momentum passes to the
    // roller. The incoming jet remains aerated right up to immersion
    // even as the pressure-surface tangent approaches horizontal.
    F incoming=fallSpeed+lo(s.plunge,hi(0.f,nappe::gravity*seconds-fallSpeed))*nappe::airborne(s);
    film.solve(q,incoming);
    F released=smooth(.24f,1.33f,film.rupture);
    F turbulent=sat(film.air+.67f*released);
    F view=hi(.116f,face);
    F detector=pixel*view;
    V motion=velocity-n*fallSpeed;
    F rate=hi(.1f,len(motion));
    V along=motion*(1.f/rate);
    // The age gradient of a free-falling strip is the projected
    // height gradient divided by the local downward speed. Include
    // the receiver's finite shutter while transporting the crest.
    F crossView=dot(across,d)*pixel;
    F lateral=sqrtF(sq(detector)+sq(crossView));
    F releaseWidth=lateral;
    F grad=dot(s.normal,across)/hi(1.f,fallSpeed);
    nappe::Exposure exposure;
    exposure.sweep(f,d,view,ng,along,across,rate,fallSpeed,grad);
    F motionWindow=(sq(detector)+sq(dot(along,d)*pixel))/sq(rate)+sq(lateral*grad);
    F temporal=sqrtF(motionWindow+sq(exposure.time));
    nappe::Carrier swell(f.layers[10],across,exposure),twine(f.layers[11],across,exposure),
        wavelet(f.layers[12],across,exposure),second(f.layers[12],across,exposure,.5f),
        ripple(f.layers[13],across,exposure),mistClock(f.layers[14],across,exposure);
    auto transfer=[&](int k,const nappe::Carrier* clock){
        F x=sq(lateral*f.layers[k].scale);
        F gain;
        if(clock){
            x=x+motionWindow*sq(clock->hz);
            gain=clock->gain;
        }else gain=exposure.translated?nappe::smoothSide(.5f*absF(exposure.side)*f.layers[k].scale):F(1);
        return gain*smooth(4.f,.42f,x)/(1.f+.77f*x);
    };
    F drift=cell(f,10,lip,0x5593f76au);
    F nozzle=cell(f,11,lip,0x1a013955u);
    // The material label follows instantaneous water, independent
    // of shutter interval, velocity and pixel width. Only the return
    // seen by the detector uses the integrated radiance.
    F warpTwist,warpPulse,warpBand,warpTear,warpShiver;
    nappe::Facet pulseSlope(across),backSlope(across),twistSlope(across);
    F twist=twine.read<true>(f,11,lip,0x883b778du,seconds,&warpTwist,&twistSlope);
    F pulse=swell.read<true>(f,10,lip,0x6a088c4bu,seconds,&warpPulse,&pulseSlope);
    // A wide fall carries low-frequency billows fed by the incoming
    // turbulence. Integrate the launch velocity variance along a
    // ballistic flight to estimate displacement in metres. Advect
    // these modes with the exact same hydraulic label and clock as
    // the fine filaments. The same discharge scale applies to every reach.
    F bend9=0.f,gain9=0.f,rise9=0.f,side9=0.f,sigma9=0.f,hz9=0.f,freeAir=0.f;
    if(any(s.filmDischarge>0.f)){
        F gauge=nappe::airborne(s)*smooth(0.f,.0125f,s.filmDischarge);
        nappe::Carrier through(f.layers[9],across,exposure);
        F launch=sqrtF((2.f*nappe::gravity)*film.head);
        F spread=.5f*film.turbulence*(launch+film.rate)*seconds;
        F span=gauge*spread;
        bend9=through.read<true>(f,9,lip,0xd5350ecbu,seconds,&rise9,&backSlope);
        hz9=F(through.hz);
        freeAir=gauge*film.air;
        gain9=transfer(9,&through);
        // Keep the coherent core's width at inception. After breakup
        // diffusion grows with the square root of the number of core
        // crossings. Limit motion only by the measured jet thickness.
        F core=hi(.008f,q/launch);
        side9=span/sqrtF(1.f+span/core);
        sigma9=side9/(side9+core);
    }
    F u=(.12f+.43f*turbulent)*film.rms*seconds;
    F viscosity=.042f+u/(1.f+3.6f*u);
    F phase10=transfer(10,&swell),phase11=transfer(11,&twine),root11=transfer(11,nullptr);
    if(any(side9>0.f)){
        F blur=side9*sqrtF(sq(swell.hz*temporal)+sq(lateral*f.layers[10].scale)+
                                      sq(exposure.side*f.layers[10].scale));
        lateral=sqrtF(sq(lateral)+sq(blur));
    }
    F spread=viscosity*sqrtF(sq(twine.hz*temporal)+sq(lateral*f.layers[11].scale)+
                                    sq(exposure.side*f.layers[11].scale));
    lateral=sqrtF(sq(lateral)+sq(spread));
    F drop12a=transfer(12,&wavelet),drop12b=transfer(12,&second);
    F wander=.18f*nozzle+.057f*drift+viscosity*(warpTwist+.53f*warpPulse);
    wander=wander+side9*(.88f*rise9+.46f*warpPulse);
    V y=lip+across*wander;
    F age=seconds*(1.f+(.024f*nozzle+.013f*warpTwist)*turbulent
                          +sigma9*film.turbulence*rise9);
    nappe::Facet bandSlope(across),tearSlope(across);
    F band=wavelet.read<true>(f,12,y,0xd63f82b9u,age,&warpBand,&bandSlope);
    F tear=second.read<true>(f,12,y+across*(.087f*warpTwist),0xbe76da27u,age,&warpTear,&tearSlope);
    F rib=cell(f,12,y,0x9c9b0ba7u);
    F support=transfer(12,nullptr);
    F tearWidth=.079f*sqrtF(sq(second.hz*temporal)+sq(lateral*f.layers[12].scale));
    lateral=sqrtF(sq(lateral)+sq(tearWidth));
    F drop13=transfer(13,&ripple),drop14=transfer(14,&mistClock);
    F shiver=0,mist=0;
    if(any(drop13>0.f)){
        V sheared=y+across*(.108f*warpBand+.079f*warpTear+.019f*nozzle);
        shiver=ripple.read(f,13,sheared,0x4ab2986bu,age,&warpShiver);
        if(any(drop14>0.f))
            mist=mistClock.read(f,14,sheared+across*(.036f*warpShiver),0xe21442b1u,age);
    }
    nappe::Aperture aperture;
    aperture.add(bend9,sigma9,gain9);
    aperture.add(nozzle,.294f+.52f*released,root11);
    aperture.add(pulse,.18f+.13f*turbulent,phase10);
    aperture.add(twist,.388f+.31f*turbulent,phase11);
    aperture.add(rib,.541f+.36f*released,support);
    aperture.add(band,.44f+.12f*turbulent,drop12a);
    aperture.add(tear,.31f+.15f*turbulent,drop12b);
    aperture.add(shiver,.521f+.39f*turbulent,drop13);
    aperture.add(mist,.451f+.45f*turbulent,drop14);
    F tau=film.path(face);
    {
        // Concentrated releases retain a transparent center between
        // thin aerated faces until the expanding shear layers meet.
        F porous=sat(film.air+.76f*released);
        tau=tau*(.58f+.42f*porous);
    }
    F incidence=sqrtF(.4375f+.5625f*sq(face));
    F body,packing=1.f,interior=1.f;
    {
        // Air enters from both sides and through the gaps between the
        // strands. The longer the drop, the more of the sheet is spray.
        F half=hi(.4f,s.bankSpan),tall=released*smooth(1.1f,3.4f,seconds),reach=half*(.04f+.24f*released+.30f*tall);
        // A mapped river has no local bank span. Its outer filaments
        // still wander by the distance carried from the lip.
        reach=hi(reach,side9*released);
        F fringe=sat((0.f-s.margin)/hi(.08f,reach)+.55f*nozzle*root11+.42f*rib*support+.45f*pulse*phase10+.15f*drift*transfer(10,nullptr));
        // A split jet has two free sides even over the middle of
        // a wet channel. Advect its aerated rim with the same filtered
        // lateral displacement as the interior. Leave the pressure
        // opening in the bank solver and the landing in the pool solver.
        F inset=absF(s.filmInset);
        if(any(inset>0.f)){
            // Wander and the fine shear above are displacements in
            // metres. Their RMS bounds the mixing layer, not a second
            // scale factor on the already resolved motion.
            F a=.88f*side9,b=.46f*side9+.53f*viscosity;
            // The exposed edge carries the aerated envelope as well
            // as the core. Limit each eddy by its correlation length,
            // as on the broad face, before combining the variances.
            F layer=.5f*film.spread*released;
            F side=sqrtF(sq(viscosity)+sq(layer/(1.f+layer*f.layers[11].scale)));
            F shift=a*bend9*gain9+b*pulse*phase10+side*twist*phase11
                   +.108f*band*drop12a+.079f*tear*drop12b;
            F rms=sqrtF(.13665f*(sq(a)+sq(b)+sq(side)+sq(.108f)+sq(.079f)));
            // The open fraction scales bankSpan, but the measured
            // distance to the outer bank remains available.
            F available=hi(half,-s.margin);
            F scale=lo(1.f,.125f*available/hi(.08f,rms));
            F edge=hi(.08f,rms*scale);
            // The eroded clearance is measured from the half-open
            // contour. Centre the resolved footprint on that contour.
            F room=hi(0.f,0.f-s.margin-inset);
            // The moving free boundary already includes the fine
            // shears. Let them tear the interior beyond this layer.
            F slot=smooth(0.f,.5f,inset/edge);
            interior=1.f-slot*smooth(2.f,1.f,room/edge);
            F span=sqrtF(sq(edge)+sq(releaseWidth));
            // Lateral momentum is released at an open edge. Limit
            // the free displacement by the aerated half-depth and
            // the RMS separation of two neighbouring eddies.
            F fall=sq(incoming)*(.5f/nappe::gravity);
            F sweep=film.turbulence*fall*film.rupture/(1.f+film.rupture);
            F clearance=lo(1.41421356f*edge,layer);
            F looseWidth=sweep*clearance/hi(.00001f,sweep+clearance);
            // The one-sided mixing layer reaches sqrt(2/pi) times
            // its RMS width on average. Its two launch bands share
            // that variance, filtered by the same moving aperture.
            F turn=looseWidth*(1.f/.522781f)*(pulse*phase10+twist*phase11);
            F motion=shift*scale+turn;
            F reach=room+.79788456f*looseWidth;
            F rim=sat(.5f+(reach+sel(s.filmInset<0.f,-motion,motion))/span);
            F detached=released*freeAir*(edge/span)*slot;
            fringe=fringe+detached*(lo(fringe,rim)-fringe);
        }
        // A long drop is torn into tongues, not faded evenly.
        fringe=sat(fringe+tall*1.1f*(fringe-.42f));
        body=fringe*fringe*(3.f-2.f*fringe);
        if(any(released*freeAir>0.f)){
            // Differentiate the transported lateral label (wander) at
            // constant release age. Where fewer labels cross one metre,
            // air can enter. The strain variance follows the same cubic
            // kernel and shutter as the displacement. Average unresolved
            // tears over the pixel, retaining their share of open area.
            F a=.88f*side9,b=.46f*side9+.53f*viscosity,c=viscosity;
            // The two finer shears that move the free edge also open
            // gaps within the sheet. Include their linearized strain
            // and its unresolved variance in the same area budget.
            // A gap through one face can have water behind it. The
            // ray traverses a finite transverse span even at perfect
            // focus. Retain the unresolved share in the area average.
            F reach=.5f*film.clear*absF(dot(across,d))/incidence;
            // The two faces of a dispersed sheet carry different
            // fine shears. Integrate their covariance through the
            // growing envelope as well as across the slanted ray.
            // At normal incidence the lateral chord alone is zero.
            F halfDepth=.5f*(film.clear+released*film.spread);
            F chord=nappe::chordSlope(reach*f.layers[12].scale)
                   *nappe::smoothSide(halfDepth*f.layers[12].scale);
            F strain=a*gain9*backSlope.across+b*phase10*pulseSlope.across+c*phase11*twistSlope.across
                    +interior*chord*(.108f*drop12a*bandSlope.across+.079f*drop12b*tearSlope.across);
            F x=sq(a*f.layers[9].scale),y=sq(b*f.layers[10].scale),z=sq(c*f.layers[11].scale);
            F u=sq(interior*(.108f*f.layers[12].scale)),v=sq(interior*(.079f*f.layers[12].scale));
            F inv=1.f/(x+y+z+u+v);
            F known=(x*sq(gain9)+y*sq(phase10)+z*sq(phase11)+sq(chord)*(u*sq(drop12a)+v*sq(drop12b)))*inv;
            F value=-strain*sqrtF((13.f/(42.f*.13665f))*inv);
            F gaps=.42f*released*freeAir*sq(sigma9);
            body=body*(1.f-whitewater::cover(gaps,value,known));
            // Conserve the liquid column in the surviving strands.
            packing=1.f/(1.f-gaps);
        }
    }
    tau=tau*packing;
    F trans=aperture.open(tau);
    // Turbulent faces redistribute incident light. The inward
    // normal perceives mostly diffuse sky, and the outward side
    // sees solar discs with their actual weather shadow.
    F bend=sat(.071f+2.31f*film.turbulence+.38f*turbulent);
    F lean=(.81f*twist*phase11+.63f*tear*drop12b+.41f*shiver*drop13);
    F billow=sigma9*bend9*gain9;
    V facet=norm(ng+(across*(lean+.72f*billow)+along*(.48f*band*drop12a+.39f*shiver*drop13+.59f*billow))*bend);
    // Resolve the outer folds of the entrainment layer. Their support
    // grows with the physical B90 envelope. Projection along a sloped
    // crest combines lateral and time-of-flight derivatives, while a
    // material trajectory holds the same release label over the drop.
    F shell=freeAir*(1.f-trans);
    V outward=facet;
    F exposureGap=0;
    if(any(shell>0.f)){
        F thickness=.5f*film.spread;
        // Turbulent displacement is correlated over an eddy. At a
        // narrow scale the RMS excursion saturates before the slope
        // of a single filament can turn the whole interface over.
        F radius9=1.f/f.layers[9].scale,radius10=1.f/f.layers[10].scale;
        F rocker=thickness/(1.f+thickness/radius9);
        F coarse=rocker*gain9,small=(thickness/(1.f+thickness/radius10))*phase10;
        F horiz=backSlope.across*coarse+pulseSlope.across*small;
        F radial=hz9*backSlope.phase*coarse+swell.hz*pulseSlope.phase*small;
        F acrossSlope=horiz-radial*grad;
        F longSlope=0.f-radial/rate;
        F den=1.f/sqrtF(1.f+sq(acrossSlope)+sq(longSlope));
        V rise=norm(ng-(across*acrossSlope+along*longSlope)*den);
        // Keep the outside of an unresolved fold visible even when
        // its envelope tangent would face through the water.
        F shift=hi(0.f,dot(d,rise));
        outward=norm(rise-d*(shift+shift));
        exposureGap=sat(1.f-den);
    }
    V keyColor=V(.997f,.829f,.683f);
    F forward=pow4(sat(dot(d,sun)));
    F back=sat(dot(facet,sun));
    F lamp=visibility*direct*(.373f+.342f*back+.323f*forward);
    F ambient=.04f+.389f*terminator;
    V flux=V(.793f,.902f,.972f)*ambient+mix(V(.931f,.978f,1.f),keyColor,.571f*(1.f-direct))*lamp;
    V sky=littoral::monoWater(ambient+lamp);
    if(incident){
        flux=incident->spray(d,facet);
        sky=incident->field.white;
    }
    F sheen=.0204f+.9796f*pow4(1.f-sat(-dot(d,facet)))*(1.f-sat(-dot(d,facet)));
    F projected=film.clear*packing/incidence;
    V liquid(.071f,.197f,.237f);
    V transmitted=bank*bank;
    V ambientSky=sky*sky;
    V caustic(0.f);
    if(incident){
        V reflected=d+facet*(2.f*sat(-dot(d,facet)));
        F elevation=dot(reflected,incident->source.normal);
        V overhead=mix(incident->source.rim,incident->source.up,sat(elevation*1.6f));
        V skylobe=mix(overhead,incident->source.down,sat(-elevation*1.6f));
        F opening=incident->opening;
        ambientSky=mix(incident->source.down,skylobe,opening)+incident->field.artificial;
        // Fresnel return from the same falling surface. Add the stars
        // only through illumination at this receiver. The roughness
        // increases with breakup and unresolved normal variance.
        F r2=.069f+.137f*turbulent+.213f*aperture.missing;
        F eye=hi(0.f,-dot(d,facet));
        F v=1.f/(eye+sqrtF(r2+(1.f-r2)*sq(eye)));
        auto reflectedBeam=[&](V solar,V power){
            F mu=sat(dot(facet,solar));
            V half=solar-d;
            F inv=1.f/sqrtF(hi(1.e-7f,dot(half,half)));
            F h=sat(dot(facet,half)*inv);
            F theta=1.f-sat(-dot(d,half)*inv);
            F area=r2/sq(1.f+(r2-1.f)*sq(h));
            F fresnel=.02040816f+.97959184f*pow4(theta)*theta;
            F light=mu/(mu+sqrtF(r2+(1.f-r2)*sq(mu)));
            return power*(area*fresnel*light*v*smooth(0.f,.083f,eye));
        };
        caustic=reflectedBeam(incident->source.sun,incident->field.primary)+
                reflectedBeam(incident->source.amber,incident->field.secondary);
    }
    auto bandpass=[&](F old,F tint,F background,float loss){
        F fall=littoral::attenuation(projected*loss);
        F water=mix(tint*tint*background,old,fall);
        return mix(water,background,sheen);
    };
    V clear(bandpass(transmitted.x,liquid.x,ambientSky.x,.68f),
            bandpass(transmitted.y,liquid.y,ambientSky.y,.27f),
            bandpass(transmitted.z,liquid.z,ambientSky.z,.21f));
    // Diffuse return of a two-stream slab. Measure scattering and
    // absorption on the same line of sight to preserve the clear
    // blue-green interior of the denser jets.
    auto returnPower=[&](float loss){
        F x=sqrtF(projected*loss);
        F y=sqrtF(.003f+tau+projected*loss);
        return (y-x)/(y+x);
    };
    V albedo(returnPower(.36f),returnPower(.073f),returnPower(.025f));
    V returnColor=littoral::root(albedo);
    if(incident){
        // A wall of water sees the eroded rock and the lit receiving
        // water in the blocked part of its hemisphere. A low opening
        // at the foot cannot stand in for a forest floor behind it.
        const auto& a=incident->source;
        auto y=[](V c){return .2126f*c.x+.7152f*c.y+.0722f*c.z;};
        V upper=a.up+a.keyLight*sat(dot(a.normal,a.sun))+a.red*sat(dot(a.normal,a.amber));
        // Replace the far-field vegetation tint with wet mineral and
        // foam while conserving the reflected hemispheric power.
        V pale=upper*(y(a.down)/hi(1.e-7f,y(upper)));
        F scattered=1.f-trans;
        V lower=mix(a.down,pale,scattered);
        V horizon=a.rim+(lower-a.down)*.5f;
        V dome=(a.up+lower+horizon)*(1.f/3.f);
        F opening=incident->opening,closed=1.f-opening;
        V unblocked=foliage::positive(flux*flux-incident->field.sky);
        F wetAngle=closed*(.27f+.44f*scattered);
        V local=bank*bank;
        V ceiling=a.up+lower;
        V rock=V(lo(local.x,ceiling.x),lo(local.y,ceiling.y),lo(local.z,ceiling.z));
        V ground=mix(lower,rock,.5f*closed);
        V boundary=mix(a.up,dome,scattered);
        if(any(shell>0.f)){
            // At high optical depth use the half-space solution for
            // multiply scattered light. Remove its isotropic first
            // collision and add the angular one at the measured
            // outward normal. The two-stream albedo below already
            // accounts for absorption along the dispersed path.
            F eye=sat(0.f-dot(d,outward));
            auto returnBeam=[&](V axis,V power){
                F mu=sat(dot(axis,outward));
                F phase=sat(.5f+.5f*dot(d,axis));
                constexpr float g=.48f;
                F a=hi(.01f,sq(1.f+g)-4.f*g*phase);
                F first=(1.f-g*g)/(a*sqrtF(a));
                F higher=(1.f+2.f*mu)*(1.f+2.f*eye)-1.f;
                F h=.25f*mu/hi(.03f,eye+mu);
                return power*(h*(first+higher));
            };
            V wall=returnBeam(a.sun,incident->field.primary)+returnBeam(a.amber,incident->field.secondary);
            // The pool behind a deep fold can still illuminate it.
            V wetLight=mix(dome,lower,exposureGap);
            unblocked=mix(unblocked,wall+incident->field.artificial,shell);
            boundary=mix(boundary,wetLight,shell*exposureGap);
        }
        V irradiance=unblocked+boundary*opening+ground*(closed-wetAngle)+dome*(wetAngle*.43f);
        // Sum the diffuse exchange with aerated water. Retain the
        // escape of diffuse light through the finite outward aperture.
        auto diffuse=[&](F value,F rho){return value/(1.f-.57f*wetAngle*rho);};
        flux=littoral::root(V(diffuse(irradiance.x,albedo.x),diffuse(irradiance.y,albedo.y),
                                diffuse(irradiance.z,albedo.z)));
    }
    // The scattering power follows the advecting folds. Integrate
    // above-band variation into total hemispheric energy instead of
    // multiplying point samples at every scale.
    constexpr float b=.47f;
    F wave=.22f*pulse*phase10+.49f*twist*phase11+b*band*drop12a+.254f*tear*drop12b+
                    .17f*shiver*drop13+.169f*mist*drop14;
    F variance=sq(.22f*phase10)+sq(.49f*phase11)+sq(b*drop12a)+sq(.254f*drop12b)+
                 sq(.17f*drop13)+sq(.169f*drop14);
    {
        // Drops scatter light among each other: the deep dark marks of
        // a closed sheet disappear where the water has come apart.
        F loose=1.f-.5f*released*smooth(1.1f,3.4f,seconds);
        wave=wave*loose;variance=variance*sq(loose);
    }
    wave=wave+.58f*billow;
    variance=variance+sq(.58f*gain9*sigma9);
    // Multiple scatter fills in small shadowed ripples. One optical
    // path length has little effect on a ballistic core; after breakup
    // the containing volume returns diffuse light from adjacent folds.
    F multi=sat(1.f-trans)*sigma9;
    // Large folds now appear through the angular transfer itself.
    // The remaining variance is an unresolved microstructure term.
    F response=sat(.24f+.73f*turbulent)*(1.f-.54f*multi)*(1.f-.58f*shell);
    F gain=1.f+.13665f*sq(response)*variance;
    F glisten=(1.f+response*wave)/sqrtF(gain);
    V air=returnColor*flux*hi(.3f,glisten);
    // Fine corrugations shed within the aerated skin. A packet is
    // centred on the spherical chart, long in the current direction.
    // Its source clock is launch time, and its transverse direction is
    // the local flow covector. Neither depends on the observing eye.
    if(any((releaseWidth<.029f)&(turbulent>0.f))){
        F modulation=0.f,power=0.f;
        F churn=.23f*cell(f,12,hit.dp,0x552e16f9u)+.17f*cell(f,13,hit.dp,0xba89f315u);
        churn=churn*2.7f;
        V alongSkin=norm(cross(n,across));
        // sinc for the signed central temporal integral, with the
        // unresolved envelope suppressing distant sampling lobes.
        auto kernel=[](F h){
            F a=absF(h);
            return sel(a<.1f,1.f-sq(a)*(1.f/6.f),sine(a)/hi(.1f,a))*smooth(6.2831853f,3.14159265f,a);
        };
        auto eddy=[&](int k,uint32_t key,float period,float omega,float weight){
            const auto& s=f.layers[k];
            const float length=s.wavelengthMeters;
            const float wave=6.28318530718f/period;
            F freq2=sq(releaseWidth*wave)+motionWindow*sq(omega);
            // Smallest possible frequency factor is .49. Even that
            // packet has zero transfer for det >= sqrt(160). Finer
            // bands have larger det, so they cannot sample its churn.
            if(!any(freq2<160.f))return;
            F det=sqrtF(hi(0.f,freq2));
            F scan=.5f*wave*exposure.side,span=.5f*omega*exposure.time;
            F aperture=kernel(scan+span),reverse=kernel(scan-span);
            constexpr float skew=.62f;
            float warp=-f.layers[k-1].origin;
            F u=dot(V(s.axisU),hit.dp)+s.phaseX+.391f*warp;
            F v=dot(V(s.axisV),hit.dp)+s.phaseY-.277f*warp;
            F w=dot(V(s.axisW),hit.dp)+s.phaseZ+.197f*warp;
            F i=floorF(u),j=floorF(v),m=floorF(w);
            F x=u-i,y=v-j,z=w-m;
            I t=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(m),pitchZ),ivec(int32_t(uint32_t(s.salt)+key))));
            // Compute each crest phase as a distance to the local
            // lattice knot, avoiding cancellation against a noisy
            // metre-scale ballistic displacement at fine magnification.
            V axis=across+alongSkin*churn;
            F taper=1.f/sqrtF(1.f+sq(churn));
            axis=axis*taper;
            F X=dot(V(s.axisU),axis)*(wave*length*length);
            F Y=dot(V(s.axisV),axis)*(wave*length*length);
            F Z=dot(V(s.axisW),axis)*(wave*length*length);
            F r=x*X+y*Y+z*Z;
            F L=dot(V(s.axisU),alongSkin)*(wave*length*length);
            F M=dot(V(s.axisV),alongSkin)*(wave*length*length);
            F north=dot(V(s.axisW),alongSkin)*(wave*length*length);
            F t0=x*L+y*M+z*north;
            F launchPhase=float(std::remainder(f.riverTime*double(omega),6.283185307179586))-seconds*omega;
            auto sample=[&](I code,F phase,F fall){
                F seed=corner(code);
                F size=corner(xori(code,ivec(0x58ab7645u)));
                F drift=corner(addi(code,ivec(int32_t(0x80e53971u))));
                // Each finite packet has its own transverse wavenumber
                // and tilt in the local shear. Renormalise translation,
                // holding its average energy and the physical shutter.
                F direction=drift*skew;
                F frequency=1.f+.51f*size;
                F h=frequency*det;
                F scanRate=scan*taper*frequency;
                F h0=span+sel(seed>0.f,scanRate,0.f-scanRate);
                F temporalGain=exposure.translated?kernel(h0):aperture;
                F gate=kernel(.5f*h)*smooth(5.91608f,4.f,h)*temporalGain;
                F angle=frequency*(phase+direction*fall)+absF(seed)*6.28318530718f;
                return sine(angle+sel(seed>0.f,launchPhase,0.f-launchPhase))*(gate*weight);
            };
            F fx=ease(x),fy=ease(y),fz=ease(z);
            auto slice=[&](I code,F phase,F along){
                I next=addi(code,ivec(pitchY));
                F l=mix(sample(code,phase,along),sample(addi(code,ivec(pitchX)),phase-X,along-L),fx);
                F h=mix(sample(next,phase-Y,along-M),sample(addi(next,ivec(pitchX)),phase-Y-X,along-M-L),fx);
                return mix(l,h,fy);
            };
            F packet=mix(slice(t,r,t0),slice(addi(t,ivec(pitchZ)),r-Z,t0-north),fz);
            modulation=modulation+packet;
            // Each cubic axis contributes an average squared weight of
            // 26/35. Each oscillation has mean-square amplitude 1/2.
            F meanTransfer=kernel(.5f*det)*smooth(7.5f,3.8f,det);
            power=power+.102483965f*sq(weight*meanTransfer)*(sq(aperture)+sq(reverse));
            if(k!=16)
                churn=churn+.17f*(cell(f,k,hit.dp,key^0xa6717f01u));
        };
        eddy(13,0x6ab6cb54u,.0461f,14.861f,.165f);
        eddy(14,0xa07d29fbu,.0103f,31.57f,.228f);
        eddy(15,0x01145c89u,.00226f,54.32f,.21f);
        eddy(16,0x765291a3u,.000569f,87.33f,.175f);
        F dose=turbulent*smooth(.029f,.011f,releaseWidth)*.53f;
        {
            F y=modulation*dose;
            F v=power*sq(dose);
            F intensity=1.f+y*(1.f+y*(.5f+.167f*y));
            air=air*(hi(.01f,intensity)/(1.f+v));
        }
    }
    // The compact film also retains its specular boundary below
    // inception. The dispersed spray shares little coherent surface.
    F skin=1.f-.91f*film.air;
    // Both Fresnel return and absorption belong to the covered area.
    // A fully open gap sees the lit wet bank directly.
    V covered=mix(air*air,clear,trans)+caustic*skin;
    return littoral::root(mix(transmitted,covered,body));
}
