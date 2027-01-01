    struct Origin {
        I sum;
        F x,y,z;
        explicit Origin(V p){
            F a=floorF(p.x),b=floorF(p.y),c=floorF(p.z);
            x=ease(p.x-a);y=ease(p.y-b);z=ease(p.z-c);
            constexpr int dx=501125321,dy=1136930381,dz=1720413743;
            auto i=addi(muli(toI(a),dx),ivec(0x6412b95f));
            sum=addi(i,addi(muli(toI(b),dy),muli(toI(c),dz)));
        }

    };
    struct Noise {
        F a,b,c,d,e,f,g,h;
        explicit Noise(I sum){
            constexpr uint32_t dx=501125321u,dy=1136930381u,dz=1720413743u;
            auto hash=[&](uint32_t slot){
                I q=addi(sum,ivec(int(slot)));
                return toF(muli(xori(q,shr(q,15)),0x27d4eb2d));
            };
            a=hash(0);b=hash(dx);c=hash(dy);d=hash(dy+dx);
            e=hash(dz);f=hash(dz+dx);g=hash(dz+dy);h=hash(dz+dy+dx);
        }
        inline F sample(const Origin& site)const{
            F x=site.x,y=site.y;
            // Use one rounding per interpolation on AVX2 and AVX-512.
            auto mix=[](F a,F b,F t){return F(_mm512_fmadd_ps((b-a).v,t.v,a.v));};
            return mix(mix(mix(a,b,x),mix(c,d,x),y),mix(mix(e,f,x),mix(g,h,x),y),site.z)*0x1p-31f;
        }
    };
    static inline F lattice(F px,F py,F pz){
        V p(px,py,pz);
        Origin sample(p);
        return Noise(sample.sum).sample(sample);
    }
    static inline __attribute__((always_inline)) F lattice(V p){
        return lattice(p.x,p.y,p.z);
    }
    struct LatticePair{ F first,next; };
    static __attribute__((noinline)) LatticePair pairAt(F ax,F ay,F az,F bx,F by,F bz){
        Origin a(V(ax,ay,az)),b(V(bx,by,bz));
        return {Noise(a.sum).sample(a),Noise(b.sum).sample(b)};
    }
    static __attribute__((noinline)) F oneAt(F x,F y,F z){return lattice(x,y,z);}
    // Three quarters of the time the clouds carry one history only.
    inline LatticePair paired(V a,V b)const{
        if(travel.one<=0||travel.two<=0){
            const V& p=travel.two<=0?a:b;
            const F only=oneAt(p.x,p.y,p.z);
            return {only,only};
        }
        return pairAt(a.x,a.y,a.z,b.x,b.y,b.z);
    }
// Fixed physical pressure integration from the observer to the far
// limb. Native rays and the three nested angular ranges use the same
// knots, inner pressure boundary and instantaneous atmospheric fields.
static constexpr float localShadowWidth=.00143f,sharedShadowWidth=.0041f;
static constexpr float resolvedShadow=.0018f,integratedShadow=.00412f;
static constexpr float aperture=1.3f,overlapScale=1.1f;
static constexpr float broadAperture=.27f,apertureWidth=.00575f;
static constexpr float filamentTilt=.44f;
struct Outer {
        constexpr static float filter=0.0799388387f;
        constexpr static float corner=0.0070049791f;
        constexpr static float blend0=1.28f;
        constexpr static float blend1=1.615f;
};
using Integration=Outer;
// Statistics of the advected liquid mass. The population closure
// is evaluated in the local pressure frame both for view and light rays.
struct PhaseLaw {
    float shift,lift,population,cut,spread;
    static bool enabled(){
        static constexpr bool active=true;
        return active&&ephemeris::enabled()&&atmosphere::fields[1].hasGyres();
    }
    static PhaseLaw get(){
        return enabled()?PhaseLaw{.46f,1.79f,.96f,.329f,.66f}:PhaseLaw{0,1,0,0,.7f};
    }
    static constexpr float aerosol=.49f;
    static constexpr float conditional=1.1f;
    static constexpr float chord=36.f; // vertical correlation length, km
    // A positive saturation excursion deposits mass proportional to
    // (U+C)^2. Integrate U under this mass distribution. Condensate
    // sits higher in the unresolved cells than their spatial mean.
    static F wetLift(F center,F blur){
        const F low=lo(blur,.75f*blur-.25f*center);
        if(!any(center>blur))return low;
        F x=hi(0,center);
        F all=2.f*x*sq(blur)/hi(1.e-12f,3.f*sq(x)+sq(blur));
        return sel(center>blur,all,low);
    }
    static F fourthMoment(F center,F blur){
        F r=sat((center+blur)*(.5f/blur));
        return sel(center>blur,sq(sq(center))+2.f*sq(center)*sq(blur)+.2f*sq(sq(blur)),
                       sq(sq(r))*r*sq(sq(blur))*(16.f/5));
    }
    static F secondMoment(F center,F blur){
        // E[max(0,center + U)^2] under a symmetric uniform residual.
        F r=sat((center+blur)*(.5f/blur));
        return sel(center>blur,sq(center)+sq(blur)*(1.f/3),cube(r)*sq(blur)*(4.f/3));
    }
};
struct AtmosphereSample {
    F density,air,lit,bright,heat,cover,front,bounce;
    F rim=-1;
};
// Reconstruct the changed stellar path from the same C1 pressure
// columns as the material. Distances are in Mm. The slant factor is the
// length through a curved atmospheric shell divided by its thickness.
struct Incident {
    F direct,indirect;
    static F decay(F tau){return sq(sq(transmit(.25f*tau)));}
    template<bool shadow> static Incident from(const met::Gas& gas,F height,F mu,F pathTau){
        // The indirect source is multiplied by sat(sqrt(indirect)*31).
        // With no diffuse return, use exactly the direct-light solve.
        if constexpr(!shadow){
            if(!any(gas.indirect>0)){
                // An outward, transparent chord has unit transmission.
                if(!any((mu<0)|(absF(pathTau)>0)))return {1,0};
                return from<true>(gas,height,mu,pathTau);
            }
        }
        const F radius=hi(15.87f,16.f+height);
        // A cell occupies only part of the overhead pressure range.
        // Include the inward leg below the geometric horizon.
        const F tau=8.f*sq(gas.light);
        const F width=hi(.005f,lo(.080f,.5f*(.230f-height)));
        const F effective=.5f*(mu+sqrtF(sq(mu)+2.f*width/radius));
        F path=pathTau/hi(.001f,effective);
        F direct;
        // The chord does not enter the lower boundary on outward rays.
        if(!any(mu<0))direct=decay(lo(32.f,path));
        else{
            const F along=mu*radius;
            const F bottom=15.87f;
            const F miss=(radius-bottom)*(radius+bottom)-sq(along);
            const F spread=.001f+.0055f*absF(along);
            const F veil=sel(along<0,sat(.5f+(.25f/15.87f)*miss/spread),F(1));
            path=path+hi(0.f,-along)*174.f*gas.liquid;
            direct=veil*decay(lo(32.f,path));
        }
        if constexpr(shadow)return {direct,0};
        // Isotropic two-stream source iteration with mean hemisphere
        // cosine 1/2 and the same droplet albedo as sim/radiance.hpp.
        // The attenuated primary above the receiver has a closed-form
        // integral. Use a central limit for nearly equal exponents.
        const F low=sqrtF(gas.indirect)*31.f;
        const F base=4.f*sq(sat((low-1.f)*(1.f/30)));
        const F zenith=decay(2.f*tau);
        const F thick=1.f-decay(2.f*base);
        const F delta=path-2.f*tau;
        const F divided=(zenith-direct)/sel(absF(delta)>.08f,delta,F(1));
        const F above=2.f*tau*sel(absF(delta)>.08f,divided,.5f*(zenith+direct));
        const F below=direct*thick*effective/(.5f+effective);
        const F key=sat((mu+.065f)*5.56f)*(.46f+.54f*hi(0.f,mu));
        const F sky=.055f+.32f*hi(0.f,mu);
        const F first=.431f*(key*(hi(0.f,above)+below)+sky*zenith);
        const F second=.431f*first*(1.f-zenith+thick);
        return {direct,sat(low)*sat(first+second)};
    }
};
struct LocalWind {
    F eyeDistance,storm,front,belt,streamline;
    V flow;
    V strain=V(0);
};
inline LocalWind advected(met::Tracer cloud,V flow,V shear)const{
    const F strain=sat(dot(shear,shear)*.0042f);
    const F wet=cloud.wet-cloud.soot;
    const F pigment=smooth(-.11f,-.79f,wet)*(.82f+.18f*strain);
    const F cell=sat(.49f*strain+.31f*absF(cloud.spin)+.19f*absF(cloud.top));
    const F layer=smooth(-.19f,.81f,cloud.top);
    return {1-layer,pigment,cell,wet,cloud.spin,flow,shear};
}
inline LocalWind wind(V n)const{
    const F x=dot(n,u)*(R/1.82f),y=dot(n,v)*(R/1.09f);
    F q=sqrtF(sq(x)+sq(y)+hi(0,-dot(n,V(eye)))*12);
    F pivot=smooth(2.31f,.98f,q);
    F latitude=dot(n,axis);
    F stream=.75f*sine(latitude*40.f)+.31f*sine(latitude*87.f)+.28f*sine(latitude*131.f);
    if(!any(pivot>0))
        return {q,0,bell(8.67f*(q-1.10f)),stream,0,cross(axis,n)*stream};
    V flow=mix(cross(axis,n)*stream,(u*(-y)+v*(x*.69f))*(2.02f/(1+sq(q))),pivot);
    F angle=6.7f/(1+sq(q));
    F sx=sine(angle),cx=sine(angle+1.570796327f);
    F lobe=lattice(V(x*cx-y*sx,x*sx+y*cx,F(2.31f))*5.71f);
    F edge=q+pivot*.047f*lobe;
    F eddy=bell(8.67f*(edge-1.10f));
    return {edge,smooth(1.12f,.895f,edge),eddy,stream,lobe*pivot,flow};
}
// Follow a back-traced air parcel. A sheared, vertically biased vector
// field shapes cauliflower lobes. Optical density uses the exact same
// world position for the light and camera integrals.
// Rotate the interior noise basis between scales. A skewed, zero-mean
// displacement gives compact wet crests, with a continuous reduction
// of their variance as the ray footprint covers more than one crest.
struct Turbulence{F a,b,filament;};
// Read-only views of the packed C1 snapshots, valid during this solve.
struct OpticalPair {
    const std::vector<uint32_t>& current;
    const std::vector<uint32_t>& past;
};
template<bool coarse> inline Turbulence billows(V swept,F width,F main,F detail)const{
    F a=any(main>0)?main*lattice(swept*14.43f+V(12,13,71)):F(0);
    V warp=V(a*.67f,a*1.14f,a*.37f);
    V p=V(swept.z,swept.x,swept.y)*41.71f+warp;
    F b=any(detail>0)?detail*lattice(p):F(0);
    if(atmosphere::fields[1].hasDecks()&&any(main>.0f)){
        V q=V(swept.z+swept.x*.467f,swept.y,swept.x-swept.z*.467f)*13.72f+V(a,b,a+.24f*b)*.269f;
        F z=lattice(V(q.x+q.z*.56f,q.y-q.x*.56f,q.z+q.y*.56f)*1.41f+
                  V(b,a,b*.5f-a)*.472f);
        F bulb=(z*.92f+.371f*(sq(z)-.139f))*(.51f+.49f*smooth(.068f,.011f,width));
        a=main*(.85f*a+.71f*bulb);
        b=detail*(.76f*b+.427f*bulb);
    }
    V fq=V(p.y+p.z*.44f,p.z-p.y*.44f,p.x)*2.617f+V(b,a,b*.45f);
    F mid=smooth(.024f,.003f,width);
    F c=any(mid>0)?mid*lattice(fq):F(0);
    F d=0,l=0,m=0;
    // The fourth noise term is multiplied by a filter which is exactly
    // zero at widths >= .007. All following filters have smaller support.
    if(!coarse&&any(width<.007f)){
        V q=V(fq.z-fq.x*.37f,fq.x+fq.z*.37f,fq.y)*2.624f+V(a,b,c)*1.03f;
        d=lattice(q)*smooth(.007f,.00085f,width);
        if(any(width<.003f)){
            V r=V(q.y-q.z*.44f,q.z+q.y*.44f,q.x)*2.24f+V(d,c,b)*1.43f;
            l=lattice(r)*smooth(.003f,.00039f,width);
            if(any(width<.0013f))m=lattice(r*2.7f+V(l,d,b))*smooth(.0013f,.00014f,width);
        }
    }
    F filament=c+.54f*d+.342f*l+.174f*m;
    return {a,b,filament};
}
struct Filament {
    F width;
    F mid,shorter,grain;
    Filament(F x,const met::Transport& t):width(x),mid(smooth(t.gyres?.0035f:.024f,t.gyres?.0006f:.003f,x)),
                            shorter(smooth(.007f,.00085f,x)),grain(smooth(.003f,.00039f,x)){}
};
// Deform the full turbulent spectrum in the material frame. An
// eddy's lifetime decreases with size. Resolve the parent flow in the
// leading bands and the continuously transported short histories in all
// of them. The displacement is a chord, so intermediate trajectories
// must be returned to the pressure sphere before assigning altitude.
// The two parcels follow independent advection histories. Advance
// each band on both histories before either parcel needs the next
// band's result. They share the exact same footprint and filter.
// The simulated eddies fold the parent modes (fold0, fold1). Detail finer than
// they are grows on the folded billows and keeps its own upright form.
template<bool coarse> inline void intertwined(const V& swept0,const V& swept1,const V& fold0,const V& fold1,F width,F main,F detail,const Filament& band,
                                             const V& chord,Turbulence& first,Turbulence& next)const{
    // Every other band has narrower support than the parent mode.
    if(!any(main>0)){
        first={0,0,0};
        next={0,0,0};
        return;
    }
    const V offset0(0),offset1(1.13f,-.89f,.77f);
    const F h0=(dot(swept0,swept0)-R*R)*(.5f/R);
    const F h1=(dot(swept1,swept1)-R*R)*(.5f/R);
    const V rise0=swept0*(h0*(1.f/R));
    const V rise1=swept1*(h1*(1.f/R));
    const V sheet0=swept0-rise0;
    const V sheet1=swept1-rise1;
    auto level=[&](V x){return x*(1.f+(.5f/(R*R))*(R*R-dot(x,x)));};
    const V body0=level(sheet0+fold0-chord);
    const V body1=level(sheet1+fold1-chord);
    const V middle0=level(sheet0+fold0-chord*0.72f);
    const V middle1=level(sheet1+fold1-chord*0.72f);
    const V filamentBase0=level(sheet0-chord*0.24f);
    const V filamentBase1=level(sheet1-chord*0.24f);
    V major0=body0*0.35f+axis*(dot(body0,axis)*0.21f)+rise0*0.69f+offset0;
    V major1=body1*0.35f+axis*(dot(body1,axis)*0.21f)+rise1*0.69f+offset1;
    V bluff0=middle0*0.55f+axis*(dot(middle0,axis)*0.23f)+rise0*0.83f+offset0;
    V bluff1=middle1*0.55f+axis*(dot(middle1,axis)*0.23f)+rise1*0.83f+offset1;
    V details0=filamentBase0+rise0*0.94f+offset0;
    V details1=filamentBase1+rise1*0.94f+offset1;
    const auto aPair=paired(major0*14.43f+V(12,13,71),major1*14.43f+V(12,13,71));
    F a0=main*aPair.first;
    F a1=main*aPair.next;
    V warp0=V(a0*.67f,a0*1.14f,a0*.37f)*0.52f;
    V warp1=V(a1*.67f,a1*1.14f,a1*.37f)*0.52f;
    V p0=V(bluff0.z,bluff0.x,bluff0.y)*41.71f+warp0;
    V p1=V(bluff1.z,bluff1.x,bluff1.y)*41.71f+warp1;
    const auto bPair=any(detail>0)?paired(p0,p1):LatticePair{0,0};
    F b0=detail*bPair.first;
    F b1=detail*bPair.next;
    if(any(main>.0f)){
        V q0=V(major0.z+major0.x*.467f,major0.y,major0.x-major0.z*.467f)*13.72f+V(a0,b0,a0+.24f*b0)*.269f;
        V q1=V(major1.z+major1.x*.467f,major1.y,major1.x-major1.z*.467f)*13.72f+V(a1,b1,a1+.24f*b1)*.269f;
        const auto zPair=paired(V(q0.x+q0.z*.56f,q0.y-q0.x*.56f,q0.z+q0.y*.56f)*1.41f+
                   V(b0,a0,b0*.5f-a0)*.472f,V(q1.x+q1.z*.56f,q1.y-q1.x*.56f,q1.z+q1.y*.56f)*1.41f+
                   V(b1,a1,b1*.5f-a1)*.472f);
        F z0=zPair.first;
        F z1=zPair.next;
        F bulb0=(z0*.92f+.371f*(sq(z0)-.139f))*(.51f+.49f*smooth(.068f,.011f,width));
        F bulb1=(z1*.92f+.371f*(sq(z1)-.139f))*(.51f+.49f*smooth(.068f,.011f,width));
        a0=main*(.85f*a0+.71f*bulb0);
        a1=main*(.85f*a1+.71f*bulb1);
        b0=detail*(.76f*b0+.427f*bulb0);
        b1=detail*(.76f*b1+.427f*bulb1);
    }
    // Neither the filament nor any of its descendants is resolved
    // when the entire packet lies outside this band.
    const F mid=band.mid,fineWidth=band.width;
    if(!any(mid>0)){
        first={a0,b0,0};
        next={a1,b1,0};
        return;
    }
    // Tilt the compact plume into the local vertical as convection rises.
    const F hot0=smooth(.065f,.005f,h0);
    const F hot1=smooth(.065f,.005f,h1);
    V displaced0=details0-rise0*(.35f*hot0);
    V displaced1=details1-rise1*(.35f*hot1);
    V fine0=V(displaced0.z,displaced0.x,displaced0.y)*32.9509f+warp0;
    V fine1=V(displaced1.z,displaced1.x,displaced1.y)*32.9509f+warp1;
    V fq0=V(fine0.y+fine0.z*filamentTilt,fine0.z-fine0.y*filamentTilt,fine0.x)*2.617f+V(b0,a0,b0*.45f)*0.48f;
    V fq1=V(fine1.y+fine1.z*filamentTilt,fine1.z-fine1.y*filamentTilt,fine1.x)*2.617f+V(b1,a1,b1*.45f)*0.48f;
    const auto cPair=paired(fq0,fq1);
    F c0=mid*cPair.first;
    F c1=mid*cPair.next;
    F d0=0,l0=0,m0=0;
    F d1=0,l1=0,m1=0;
    // The fourth noise term is multiplied by a filter which is exactly
    // zero at widths >= .007. All following filters have smaller support.
    if(!coarse&&any(fineWidth<.007f)){
        V q0=V(fq0.z-fq0.x*.37f,fq0.x+fq0.z*.37f,fq0.y)*2.624f+V(a0,b0,c0)*0.4944f;
        V q1=V(fq1.z-fq1.x*.37f,fq1.x+fq1.z*.37f,fq1.y)*2.624f+V(a1,b1,c1)*0.4944f;
        const auto dPair=paired(q0,q1);
        d0=dPair.first*band.shorter;
        d1=dPair.next*band.shorter;
        if(any(fineWidth<.003f)){
            V r0=V(q0.y-q0.z*.44f,q0.z+q0.y*.44f,q0.x)*2.24f+V(d0,c0,b0)*0.6864f;
            V r1=V(q1.y-q1.z*.44f,q1.z+q1.y*.44f,q1.x)*2.24f+V(d1,c1,b1)*0.6864f;
            const auto lPair=paired(r0,r1);
            l0=lPair.first*band.grain;
            l1=lPair.next*band.grain;
            if(any(fineWidth<.0013f)){
                const auto mPair=paired(r0*2.7f+V(l0,d0,b0),r1*2.7f+V(l1,d1,b1));
                m0=mPair.first*smooth(.0013f,.00014f,fineWidth);
                m1=mPair.next*smooth(.0013f,.00014f,fineWidth);
            }
        }
    }
    F filament0=c0+.54f*d0+.342f*l0+.174f*m0;
    F filament1=c1+.54f*d1+.342f*l1+.174f*m1;
    first={a0,b0,filament0};
    next={a1,b1,filament1};
}
template<bool coarse,bool resolve=false> __attribute__((noinline)) AtmosphereSample condensate(V pos,V n,F h,F width,const LocalWind& w,
                                  const atmosphere::Field& f,float tau,const met::Tracer& sheet,const met::Drift& drift,Turbulence& local,F shared=0,
                                  bool needStellar=true,F projectedWidth=0)const{
    // Integrate an advected hierarchy of cloudy updrafts and fine sheared
    // filaments. Use a rotated basis for each band to avoid a lattice.
    const bool live=f.hasPlumes();
    // Preserve the parent modes. Resolve the tilted filament and its
    // shorter descendants at the same support used in the humidity moments.
    const Filament band(hi(width,projectedWidth),travel);
    F main=live?smooth(travel.gyres?.0067f:.098f,travel.gyres?.0008f:.011f,width):F(1);
    F detail=live?smooth(travel.gyres?.0052f:.036f,travel.gyres?.0007f:.0033f,width):F(1);
    Turbulence cloudlet;
    if(!coarse || any(shared<1.f)){
        if(travel.gyres){
            // Maintain coherent sub-voxel advection when looking into or along
            // a jet. Each bank carries its own three-dimensional inverse map.
            // Shift the second origin to decorrelate the histories.
            Turbulence first,next;
            // The wind also turns with height between the two pressure strata.
            const V p=pos-w.strain*(0.013f*(h-.052f));
            intertwined<coarse&&!resolve>(p-drift.a,p-drift.b,drift.foldA,drift.foldB,width,main,detail,band,w.flow,first,next);
            auto blend=[&](F a,F b){return a*travel.one+b*travel.two;};
            cloudlet={blend(first.a,next.a),blend(first.b,next.b),blend(first.filament,next.filament)};
        }else{
            V anchored=pos-w.flow*(.127f*sine(.000991f*time)+.223f*h+.036f*w.streamline+.028f*sheet.spin);
            cloudlet=billows<coarse>(anchored,width,main,detail);
        }
        if constexpr(coarse){
            auto join=[&](F a,F b){return sel(shared<1.f,mix(a,b,shared),b);};
            cloudlet={join(cloudlet.a,local.a),join(cloudlet.b,local.b),join(cloudlet.filament,local.filament)};
        }else local=cloudlet;
    }else cloudlet=local;
    const auto [a,b,filament]=cloudlet;
    F cluster=.72f*b+.62f*filament;
    // The compressed pressure layers are H2O and NH4SH rich.
    // Convective cells follow the advected thermochemical anomaly
    // and lose support above the colder dry layer.
    const F columnThermal=smooth(.049f,.005f,h-.031f*sheet.top);
    const F coreSize=smooth(.012f,.0008f,width);
    const F convective=travel.gyres?smooth(.085f,.006f,width)*columnThermal:F(0);
    F lift=.020f*a+.012f*b+.009f*filament+.0051f*w.streamline;
    F cover=.63f*a+.37f*b+.29f*filament;
    const F topMask=smooth(.214f,.184f,h);
    F moisture=sheet.wet-.5f,soot=sheet.soot-.5f;
    F uplift=.070f*moisture+.0291f*sheet.top+.008f*sheet.spin;
    F plume=1.f-.61f*w.storm;
    const auto law=PhaseLaw::get();
    const F pressure=smooth(.008f,.075f,h);
    const F plumeRise=pressure*(law.lift-1.f);
    lift=lift*(1+plumeRise)+pressure*(.0068f*w.front+.0027f*sheet.spin)*law.shift;
    // Only the cold tops of the strongest rising columns can
    // hold ice at the low pressures above the main deck.
    const F thinning=.026f*smooth(.082f,.141f,h)*(1.f-.50f*sat(sheet.top));
    F cloudTop=h+thinning-lift-smooth(-.087f,.007f,h)*uplift*plume;
    F variance=0;
    F anomaly=.54f*a+.61f*b+.476f*filament;
    F hidden=.003f;
    // Both the conditional lift and the final crest have this
    // pressure factor. The other density terms stay active.
    const bool moments=travel.gyres&&law.population>0&&any(pressure>0);
    if(moments){
        F ca=.35f*(1.f-sq(main));
        F cb=.23f*(1.f-sq(detail));
        F cf=.28f*(1.f-sq(band.mid))+.117f*(1.f-sq(band.shorter))+.020f*(1.f-sq(band.grain));
        variance=ca+cb+cf;
        hidden=law.spread*sqrtF(hi(.003f,variance+.003f));
        if(any(variance>0)){
            F mean=anomaly-law.cut+.154f+.028f*sheet.top;
            F weight=PhaseLaw::wetLift(mean,hidden);
            // Covariance of unresolved vertical velocity with latent load,
            // divided by the variance of the humidity modes.
            F fit=(ca*(.020f/.54f)+cb*(.011f/.61f)+cf*(.0078f/.476f))/(variance+.003f);
            F rise=fit*weight*(1+plumeRise)*pressure;
            cloudTop=cloudTop-PhaseLaw::conditional*rise*law.population;
        }
    }
    const bool changed=newLighting>0&&f.hasDecks()&&f.optical.current.size()==atmosphere::plume.offset&&
            (tau>=1||!f.optical.past.empty());
    // The blend is past + (current - past) * tau. At the left
    // endpoint all channels are finite and current has zero weight.
    const OpticalPair columns{tau==0.f?f.optical.past:f.optical.current,f.optical.past};
    const float opticalTau=tau==0.f?1.f:tau;
    F rim=-1;
    met::Gas gas;
    // Keep material, extinction and thermal data on the same grid.
    gas=changed?met::giant<coarse>(columns,opticalTau,n,cloudTop,u,v,V(eye)):
                met::giant<coarse>(f,tau,n,cloudTop,u,v,V(eye));
    if(changed&&needStellar){
        // A grazing ray through the finer pressure grid can reach
        // an adjacent updraft before leaving the deck. Evaluate the
        // overhead integral again at its projected midpoint.
        const F mu=dot(n,k),other=dot(n,companion);
        const F distance=hi(.008f,lo(.080f,.5f*(.150f-cloudTop)));
        const F radius=hi(15.87f,16.f+cloudTop);
        const F normal=8.f*sq(gas.light);
        F path=normal;
        if(any(mu<.42f)){
            const F broad=smooth(.914f,.982f,dot(n,V(eye)));
            const F slant=broad*smooth(.42f,.16f,mu)*smooth(-.23f,-.132f,mu);
            if(any(slant>0)){
                const F length=2.f*distance/hi(.001f,mu+sqrtF(sq(mu)+2.f*distance/radius));
                const V at=norm(n*radius+k*length);
                const auto upper=met::giant<true>(columns,opticalTau,at,cloudTop,u,v,V(eye));
                path=mix(normal,8.f*sq(upper.light),.76f*slant);
            }
        }
        const auto lamp=Incident::from<coarse>(gas,cloudTop,mu,path);
        if constexpr(!coarse)rim=Incident::from<true>(gas,cloudTop,other,path).direct;
        gas.light=lamp.direct;
        gas.indirect=lamp.indirect;
        if(newLighting<1){
            auto original=met::giant<coarse>(f,tau,n,cloudTop,u,v,V(eye));
            gas.light=mix(original.light,gas.light,newLighting);
            if constexpr(!coarse){
                rim=mix(original.light,rim,newLighting);
                gas.indirect=mix(original.indirect,gas.indirect,newLighting);
            }
        }
    }
    if(live){
        F amount=hi(.21f,1.f+(1.33f*moisture+.43f*sheet.top)*plume);
        gas.liquid=gas.liquid*amount;
        gas.light=sat(gas.light*hi(.2f,1-(amount-1)*(1-gas.light)));
        if(!coarse&&changed)rim=sat(rim*hi(.2f,1-(amount-1)*(1-rim)));
        gas.tint=sat(.49f+.39f*(gas.tint-.5f)+.84f*moisture-.54f*soot+.23f*sheet.top+.137f*sheet.spin);
        gas.heat=gas.heat+.12f*soot+.046f*sheet.spin;
        cover=cover+.21f*sheet.top+.13f*sheet.spin;
    }
    if(f.hasDecks()){
        auto finish=[&](F leaf)->AtmosphereSample {
            // A sun visibility query consumes only density and direct lighting.
            if constexpr(coarse)return {leaf,0,gas.light,0,0,0,0,0};
            // Density falls with the dry adiabat and then with scale height
            // above the cold trap. Visible clear-gas extinction in km^-1 x1000.
            F h2=hi(.09f,1.f-5.39f*(h-.048f));
            F air=topMask*(.11f+.762f*h2*h2*h2+.156f*smooth(.212f,.153f,h));
            return {leaf,air,gas.light,gas.tint,gas.heat,cover,gas.liquid,gas.indirect,rim};
        };
        // At zero liquid all pressure corrections have zero mass.
        // Leave the convective cover adjustment live on a view ray.
        if(!any(absF(gas.liquid)>0)){
            if(!coarse&&any(convective>0)){
                const F total=.16f*a+0.92510f*b+filament;
                cover=mix(cover,total,convective*.56f);
            }
            return finish(0);
        }
        // Supersaturation is intermittent. In a partially occupied parcel,
        // new crystals form preferentially in the wettest turbulent eddies.
        // Keep the layer mass in the coarse grid and resolve cloud / clear
        // overlap in the fine lattice. Include the missing variance of the
        // modes below the pixel footprint in the positive-part integral.
        F near=smooth(.087f,.012f,width);
        F humidity=sat(gas.liquid*3.1f);
        F factor=1;
        if(any(near>0)){
            F micro=.72f*a+.42f*b+.266f*filament;
            F thresh=mix(.616f,.253f,humidity);
            F supersaturation=.427f+1.97f*micro-thresh;
            // Unresolved lift has a nonzero variance, especially inside
            // the wider cone of an orbital beam.
            F spread=0.333f*smooth(.0012f,.013f,width);
            F blur=hi(.024f,spread+1.023f-.51f*main-.24f*detail-.273f*smooth(.018f,.001f,width));
            F patchy=hi(0,supersaturation)+sq(hi(0,blur-absF(supersaturation)))*(.25f/blur);
            factor=mix(1.f,patchy*(2.83f-1.10f*humidity),near);
        }
        F leaf=topMask*sat(gas.liquid*(.029f+factor));
        if(moments){
            // Gas solution supplies the actual suspended mass. The upper
            // condensation front contains a mixture of cloud and clear air.
            // Retain the pressure-column mass as the unresolved variance
            // approaches the full variance of the transported cascade.
            const F excess=-law.cut+.34f*humidity+.028f*sheet.top;
            // The positive-part moments both vanish when even the
            // upper end of the unresolved interval is below saturation.
            const F center=excess+anomaly;
            F crest=0;
            if(any(center+hidden>0)){
                const F mean=PhaseLaw::secondMoment(excess,F(law.spread));
                const F localAmount=PhaseLaw::secondMoment(center,hidden);
                const F load=gas.liquid*localAmount/hi(.001f,mean);
                crest=topMask*lo(2.07f,load/(1.f+hi(0,load-gas.liquid)*.42f));
                {
                    // Condensed mass is nonnegative. Match the first two
                    // moments by a gamma law. Its integrated survival for
                    // optical depth T and relative variance v is
                    // (1+Tv)^(-1/v). Three-point Gauss quadrature gives
                    // log(1+x)/x without evaluating a transcendental.
                    F fourth=PhaseLaw::fourthMoment(center,hidden);
                    F v=hi(0,fourth/hi(1.e-9f,sq(localAmount))-1.f);
                    F q=lo(20.f,(PhaseLaw::chord*.087f)*crest*v);
                    F ratio=(60.f+q*(60.f+11.f*q))/(60.f+q*(90.f+q*(36.f+3.f*q)));
                    crest=crest*ratio;
                }
            }
            leaf=mix(leaf,crest,pressure*law.population);
        }
        if(travel.gyres&&any(convective>0)){
            // Positive part of the moist anomaly. The projected variance
            // of sub-cell saturation remains finite as the aperture grows.
            // Fit mass and transmitted energy over pressure and humidity
            // bins, then attenuate unresolved saturation fluctuations.
            const F total=.16f*a+0.92510f*b+filament;
            const F core=total-0.39508f+0.21396f*humidity-0.00227f*sheet.top+0.04785f*gas.liquid;
            const F scale=.032f+(1.f-coreSize)*0.5621400f;
            const F latent=hi(0,core)+sq(hi(0,scale-absF(core)))*(.25f/scale);
            const F loaded=gas.liquid*(.014f+latent*7.67637f);
            const F liquid=loaded/(1.f+0.40433f*loaded);
            // The liquid core occupies only part of the parent cell.
            // Retain its full local optical density in the Beer integral.
            const F crest=topMask*lo(2.07f,liquid);
            leaf=mix(leaf,crest,convective);
            cover=mix(cover,total,convective*.56f);
        }
        return finish(leaf);
    }
    const F saturation=gas.liquid*hi(.084f,1+.73f*cover+.547f*cluster);
    const F cloud=sat(1.47f*saturation+.07f*sqrtF(hi(0,saturation)));
    F deep=smooth(-.004f,-.062f,h);
    F leaf=topMask*cloud+deep;
    if constexpr(coarse)return {leaf,0,gas.light,0,0,0,0,0};
    const F fog=topMask*(.267f+2.441f*smooth(.184f,.044f,h)+4.42f*deep);
    return {leaf,fog,gas.light,gas.tint,gas.heat,cover,saturation,gas.indirect};
}
#include "airglow.hpp"
struct Backlight {V fill;F amber,specular;};
#include "molecular.hpp"
inline V illumination(AtmosphereSample a,LocalWind w,F h,F solar,F mu,F rings,F theta,const Backlight& back,F companionSun)const{
    F day=smooth(-.131f,.19f,solar);
    F low=smooth(.39f,-.021f,solar);
    F high=smooth(.038f,.151f,h);
    const bool filaments=atmosphere::fields[1].hasPlumes();
    F bright=sat(a.bright+.181f*a.cover+(filaments?.028f:.092f)*w.belt+(filaments?.049f:.12f)*w.front);
    F ice=smooth(.49f,1.f,bright+.077f*high);
    F red=sat(w.storm*(.98f-.25f*high)+.23f*smooth(.57f,.69f,a.heat));
    F cold=smooth(.59f,.946f,absF(theta));
    if(atmosphere::fields[1].hasDecks()){
        // Ice and water scatter broadly while a transported chromophore
        // absorbs much of the blue. Deeper, long-path light loses red in
        // methane bands and tends to cool, even beneath the red oval.
        F aerosol=smooth(-.065f,.106f,h)*sat(1.09f-.79f*ice+.34f*w.storm-.12f*cold);
        V crystal=mix(V(.869f,.836f,.824f),V(1.061f,1.054f,1.029f),high);
        V dye=mix(V(.691f,.385f,.238f),V(1.19f,1.019f,.847f),bright);
        dye=mix(dye,V(1.049f,.566f,.357f),red*sat(.62f+.48f*a.cover));
        V pigment=mix(crystal,dye,aerosol);
        F direct=sat(a.lit*(1.16f-.46f*sat(.376f+a.cover)));
        F path=sq(1.f-direct);
        F lower=smooth(.072f,-.062f,h);
        V sky=mix(V(.484f,.605f,.836f),V(.792f,.819f,.963f),high);
        F diffuse=hi(.007f,1.14f*a.bounce+.053f*sqrtF(direct));
        // Two lobes. Retain the strong rim of forward scattering, with
        // truncation inside the finite stellar disc.
        F rim=.048f/(1.037f-mu)+.09f*sq(mu);
        V star=mix(V(1.061f,.995f,.926f),V(1.388f,.589f,.272f),low);
        F incidence=.54f+.46f*sat(solar);
        V lit=star*(direct*(1.29f+rim)*incidence)+sky*diffuse;
        lit=lit*mix(V(1.f),V(.566f,.706f,.872f),lower*(.6f+.4f*path));
        if(ephemeris::enabled()){
            const F sun=day*(1.f-.862f*rings)*mainPower;
            const F amber=smooth(-.106f,.182f,companionSun)*back.amber;
            const F alpha=.53f+.47f*sat(companionSun);
            F redPath=sel(a.rim<0,direct,sat(a.rim*(1.16f-.46f*sat(.376f+a.cover))));
            V evening=V(1.335f,.847f,.528f)*(amber*(diffuse+alpha*redPath*(1.29f+back.specular)));
            // Ring illumination enters through the overlying ice and
            // ammonia cloud. The absorbing path grows with local liquid
            // loading, which also resolves silhouettes on the unlit side.
            F open=smooth(.03f,.93f,.57f+.49f*high+.72f*a.cover-.47f*a.front);
            F skyView=(.135f+1.236f*open)*transmit(.782f*lower+.379f*a.density);
            V halo=back.fill*skyView+V(.0057f,.0095f,.0181f)*nightfall::left(solar)*(.38f+.62f*open);
            return pigment*(lit*sun+evening+halo);
        }
        return pigment*(lit*(day*(1.f-.862f*rings))+V(.009f,.014f,.028f));
    }
    V clay=mix(V(.391f,.209f,.157f),V(.999f,.715f,.464f),bright);
    clay=mix(clay,V(.949f,.976f,1.10f),cold*.66f);
    clay=mix(clay,V(1.138f,1.04f,.97f),ice);
    V dye=mix(V(.392f,.153f,.119f),V(1.286f,.891f,.663f),
            sat(.28f+.24f*a.cover+.31f*w.streamline+.47f*a.bright));
    V mineral=mix(clay,dye,red);
    V tint=mix(mineral,V(1.087f,1.027f,.976f),(filaments?.22f:.65f)*w.front);
    const F transmission=sat(a.lit+.064f*a.cover);
    F diffuse=sqrtF(a.lit);
    F phase=.032f/(1.037f-mu)+.082f*sq(mu);
    V lamp=mix(V(1,.975f,.921f),V(1.39f,.68f,.362f),low);
    F lampPower=.49f+.51f*sat(solar);
    F limb=1.46f*smooth(.34f,.01f,a.density);
    V primary=lamp*((.018f+1.09f*transmission)*lampPower+phase*transmission*(.31f+limb));
    V multi=mix(V(.394f,.451f,.706f),V(.793f,.867f,.968f),high)*(.042f+1.013f*a.bounce+.155f*diffuse);
    V dayLight=tint*(primary+multi)*day*(1-.79f*rings);
    if(ephemeris::enabled())dayLight=dayLight*mainPower+tint*back.fill;
    F deep=smooth(.048f,-.059f,h);
    F heater=sat(.18f+2.01f*(a.heat-.49f)+.23f*a.cover);
    V thermal=mix(V(.067f,.028f,.071f),V(.873f,.272f,.105f),heater);
    return (dayLight+tint*.042f)*(1-.61f*deep)+thermal*(.036f+.42f*deep);
}
// A 3D quadrature cache for the tail of an atmospheric path. Store the
// in-scattered source and transmittance separately. Never store sky,
// surface, ship or ring pixels here. Each camera ray samples the first
// physical density and shadow at its own 1080p sample position.
// G71 used 4K unshared references and held-out moving flights to tune
// the support of the lower-frequency tail.
#ifndef PERI_FIRST_LAYERS
#define PERI_FIRST_LAYERS 0
#endif
#ifndef PERI_BEAM_X
#define PERI_BEAM_X 4
#endif
#ifndef PERI_BEAM_Y
#define PERI_BEAM_Y 4
#endif
static constexpr int nx=PERI_BEAM_X,ny=PERI_BEAM_Y,lanes=sizeof(F)/4;
// An equiangular six-chart atlas fixed to direction in the world. The
// coordinate g=1.25*x/(1+.25*x*x) flattens the centre-to-corner
// variation of solid angle and has a closed-form inverse. Opposing
// charts overlap continuously across edges and vertices.
static constexpr int chartN=544,chartPad=48,chartSize=chartN+2*chartPad;
// Second world-space angular plate for the orbital annulus. At these
// distances cumulus features approach the camera aperture. Integrate at
// about twice the directional sampling rate without changing the
// pressure field. The tangent and occulting geometry keep their own rays.
static constexpr int wideN=1472,wideSize=wideN+2*chartPad;
static bool orbitalAperture(){
    static constexpr bool enabled=true;
    return enabled&&refinePressure();
}
// Keep the choice of angular sampling density independent of the
// pressure state. The old aperture remains available at identical
// direction coordinates for paired control measurements.
static inline bool survey(){
    static constexpr bool enabled=false;
    return enabled&&orbitalAperture();
}
static inline int physicalWidth(){
    return survey()?wideN:(orbitalAperture()?1216:1152);
}
// Reserve a shoulder on the orbital plate for the moving window.
// Moving the centre by 64 samples preserves the 16-knot phase.
static constexpr int orbitalSize=1440;
static_assert(orbitalSize<=wideSize&&(orbitalSize-1216-2*chartPad)%32==0);
static inline int plateSize(){return survey()?wideSize:orbitalSize;}
// Footprint of translation through a 1/60 s box shutter. Once its RMS
// spans several pressure planes, allocating more knots to observer
// reconstruction no longer increases the resolved spatial bandwidth.
// Keep the original lattice density as a lower bound. Between the two
// limits only images in rapid transit change their angular address.
static inline float support(const Camera& c){
    if(!survey())return 0;
#ifdef PERI_MOTION
    const Vec v=c.motion();
    constexpr double sigma=.00184*60.*1.e6;
    double variance=(double(v.x)*v.x+double(v.y)*v.y+double(v.z)*v.z)/(12.*sigma*sigma);
    float t=float(std::clamp((variance-1.)/15.,0.,1.));
    return 1.f-t*t*(3.f-2.f*t);
#else
    return 1;
#endif
}
static constexpr int chartLines=32;
static_assert(chartPad>=.026f*wideN+3&&wideSize%4==0);
// Bound the chart projection of q in [-1.09,1.09], stagger and cubic taps.
static_assert(chartPad>=.026f*chartN+3);
static inline bool focused(const Camera& c){
    return c.w==1920&&c.h==1080&&c.tanHalf<0.548f&&atmosphere::fields[1].hasGyres();
}
static inline float density(const Camera& c,bool wide=false){
    float scale=.3329166667f;
    float limit=wide?float(orbitalAperture()?1216:1152):float(chartN);
    if(wide){
        const float fraction=support(c);
        limit+=fraction*(wideN-1216);
        scale=.705f+fraction*(.705f*float(wideN-1216)/1216.f);
    }
    const float usual=std::min(limit,c.h*(scale/std::max(.1f,c.tanHalf)));
    // A close observer sees a short pressure column. Bring the
    // angular resolution back to full support over the first 469 km.
    // The pixel footprint sets an independent floor for a narrow lens.
    if(!wide&&c.w==1920&&c.h==1080&&atmosphere::fields[1].hasGyres()){
        const float taper=std::min(1.f,c.tanHalf*(1.f/0.55f));
        const float half=std::max(.0005f,c.tanHalf);
        const float focus=0.368f-(0.368f-0.138f)*taper;
        const auto* e=c.nearEye;
        const float z=float(std::sqrt(e[0]*e[0]+e[1]*e[1]+e[2]*e[2])-R);
        const float path=std::clamp(z*(1.f/.469f),0.f,1.f);
        const float visible=usual*(.5f+.5f*path*path*path*path*path*(6.f-5.f*path));
        return std::max(visible,c.h*(focus/half));
    }
    if(!focused(c))return usual;
    constexpr float focusScale=.573f;
    // The lens already stores a bounded window. Keep its sample spacing
    // proportional to the angle per pixel down to the narrowest game lens.
    return std::max(usual,c.h*(focusScale/std::max(.0005f,c.tanHalf)));
}
// Under a narrow field of view, keep the same physical aperture
// support per pixel. The global angular lattice is unbounded. Store a
// finite window in the existing cache and align it to entire groups
// of pressure knots. Moving this window never moves a lattice sample.
struct AngularWindow{float x,y,cx,cy;};
static inline AngularWindow lens(const Camera& c,int face,bool wide){
    const float n=density(c,wide);
    if(!(n>float(wide?physicalWidth():chartN)))return {};
    const int axis=face>>1;
    const float p[]={c.forward.x,c.forward.y,c.forward.z};
    const float inv=1.f/std::max(.29f,std::abs(p[axis]));
    auto at=[&](float v){
        const float u=std::clamp(v*inv,-1.09f,1.09f);
        return (n*.625f)*u/(1.f+.25f*u*u);
    };
    // Introduce the moving aperture gradually. The window alone is
    // snapped to 16-knot groups. Its blend is evaluated about the
    // continuous centre, so a change of storage cannot change the path.
    const float a=std::clamp((n/float(wide?physicalWidth():chartN)-1.f)*(1.f/0.095f),0.f,1.f);
    const float shift=a*a*(3.f-2.f*a);
    float x=shift*at(p[(axis+1)%3]),y=shift*at(p[(axis+2)%3]);
    return {16.f*std::nearbyint(x/16.f),16.f*std::nearbyint(y/16.f),x,y};
}
static bool resolveInner(){
    static constexpr bool active=true;
    return active&&atmosphere::fields[1].hasGyres();
}
// The close atmosphere has a separate angular aperture. Leave the
// distant plate and the low-density prefix lattice in their own units.
static constexpr int nearSize=1216;
static inline int extent(bool wide){
    return wide?plateSize():(resolveInner()?nearSize:chartSize);
}
static inline float shoulderOfChart(){
    // The projected major axis of a chart at its closest corner is
    // 1/sqrt(3). A 0.029 overlap thus needs a direction ratio no
    // greater than 1.053, within the 1.09 padded angular domain.
    return resolveInner()?0.029f:.008f;
}
static inline F missedWindow(const Camera& c,V d,bool wide){
    const float n=density(c,wide);
    if(!(n>float(wide?physicalWidth():chartN)))return F(0);
    F high=maxComp(V(absF(d.x),absF(d.y),absF(d.z)));
    F cut=0;
    auto edge=[&](int face,F axis,F u,F v){
        const float edge=shoulderOfChart();
        F cover=smooth(edge+.016f,edge,high-absF(axis));
        if(!any(cover>0))return;
        auto at=lens(c,face,wide);
        F inv=1/hi(absF(axis),.45f);
        auto projected=[&](F x){
            F q=lo(1.09f,hi(-1.09f,x*inv));
            return (.625f*n)*q/(1+.25f*q*q);
        };
        F dist=hi(absF(projected(u)-at.cx),absF(projected(v)-at.cy));
        float r=.5f*extent(wide)-24;
        cut=hi(cut,cover*smooth(r-48,r,dist));
    };
    edge(0,d.x,d.y,d.z);edge(2,d.y,d.z,d.x);edge(4,d.z,d.x,d.y);
    return cut;
}
// Keep adjacent angular knots in two dimensions together. Bounding
// the packet in both chart coordinates reduces overdraw on worker
// boundaries and keeps neighboring pressure rays coherent in depth.
static constexpr int beamX=4,beamY=lanes/beamX;
static constexpr int shiftX=2;
static constexpr int shiftY=beamY==2?1:2;
static constexpr int lines=chartLines/beamY;
static_assert((lanes==8||lanes==16)&&chartSize%beamX==0&&chartSize%beamY==0);
static_assert(chartLines>=32&&!(chartLines&(chartLines-1)));
static inline V worldBeam(const Camera& c,int face,int kx,int ky,int stride,bool shifted,bool wide=false){
    const float h=.5f*extent(wide),scale=2/density(c,wide);
    const auto offset=lens(c,face,wide);
    F x,y;
    for(int lane=0;lane<lanes;lane++){
        const int ax=kx*beamX+(lane%beamX);
        const int ay=ky*beamY+(lane/beamX);
        x.v[lane]=(ax*stride+(shifted&&(ay&1)?.5f:0.f)-h+offset.x)*scale;
        y.v[lane]=(ay*stride-h+offset.y)*scale;
    }
    auto inverse=[](F g){
        g=lo(1.235f,hi(-1.235f,g));
        return 2*g/(1.25f+sqrtF(1.5625f-g*g));
    };
    x=inverse(x);y=inverse(y);
    F a=(face&1)?-1.f:1.f;
    if(face<2)return norm(V(a,x,y));
    if(face<4)return norm(V(y,a,x));
    return norm(V(x,y,a));
}

struct Transfer { V source; F trans,depth; };
// Inside Aurelia. Published values are bit-identical to local evaluation.
// The command reader changes owners only after all OpenMP draws are drained.
// A miss can probe other blocks from its stencil while the owner works.
// A bounded poll falls back to private evaluation. A failed allocation falls back locally.
// Temporal pressure integration at a fixed aperture. Each cache value is
// the result of a fresh solve at a specified physical instant. A miss,
// an allocator failure or a scheduling collision computes the same value.
// Physical light field. A ray crosses a fixed pressure plane through
// the contributing medium. Its other endpoint follows the predicted
// eye position at a shared solar and meteorological epoch. Sampling
// times depend on the ray, never on a cache hit or the tile schedule.
float pressurePitch=1;
bool pressureSlab=false;
F* pupil=nullptr;
struct Slab {
    // All lengths are in megametres and times are in world seconds.
    // The projected depth limits select angular sampling support, not
    // a separate medium or a terrain-dependent color.
    static constexpr float pitch=.00123f;
    static constexpr float trial=.000244140625f;
    static constexpr float depth=.104f;
    static constexpr float slope=.52f;
    static constexpr float sharp=.535f;
    static constexpr float aperture=.000305f;
    static constexpr int frequency=5;
    static constexpr float forecast=.003f;
    static constexpr float shutter=.58f;
    static constexpr float angular=.5f;
    static constexpr float baseWidth=.73f;
    static constexpr float interior=.44f;
    static constexpr float depthPitch=2.2f;
    static constexpr float exposure=.017f;
    static constexpr float columnLoad=.15f;
    static constexpr float minFocus=.321f;
    static constexpr float condensateGain=6.f;
    static constexpr float coherent=1.75f;
    static constexpr float variance=35.f;
    static constexpr float limit=.35f;
    static constexpr int atlasN=16;
    static constexpr float edge=.022f,margin=.021f,guard=.92f;
    static constexpr float growth=2.14f,ridge=.011f;
    static constexpr float windowStart=.000177f;
    static constexpr int falloff=1;
    static bool enabled(){
        static constexpr bool active=true;
        return active;
    }
    static float transverse(int level){return pitch*float(1<<level);}
    static const Slab& get(){
        static const Slab polar;
        return polar;
    }
    float phase(double x)const{
        float u=std::clamp(float(x),0.f,1.f);
        if(shutter>=1.f)return u;
        u=std::clamp(.5f+(u-.5f)/shutter,0.f,1.f);
        return u;
    }
    float radius(int level)const{
        float a=aperture;
        for(int k=0;k<level;++k)a*=growth;
        return a;
    }
    float slice(int level)const{return depth*float(1<<level);}
    int epochs(int level)const{return frequency?std::max(2,frequency-std::max(0,level-1)*falloff):0;}
    static bool pool(){
        static constexpr bool pooled=true;
        return pooled;
    }
    static bool eligible(const Camera& c){
        if(!enabled()||!storeFlashes()||c.w!=1920||c.h!=1080||c.nearBody!=1)return false;
        const auto& f=atmosphere::fields[1];
        if(!f.hasGyres()||!f.valid()||!(f.inverse>=.001f&&f.inverse<=.5f&&c.preciseTime()>=0.&&std::isfinite(c.preciseTime())))return false;
        if(!Fixed::rolling()&&(c.preciseTime()<f.start||double(c.preciseTime()-f.start)>1./f.inverse))return false;
        const auto* p=c.nearEye;
        const double r2=p[0]*p[0]+p[1]*p[1]+p[2]*p[2];
        constexpr double low=R+bottom-.002,high=R+top;
        return r2>low*low&&r2<high*high;
    }
    struct Schedule{
        int divide;
        float child,coverage;
    };
    Schedule tick(const Camera& c,int level)const{
        Schedule shape{1,0,1};
#ifdef PERI_MOTION
        Vec vel=c.motion();
        double v2=double(vel.x)*vel.x+double(vel.y)*vel.y+double(vel.z)*vel.z;
        if(forecast>0&&epochs(level)>0){
            float pitch=float(1<<level)*.000795f;
            float limit=forecast*float(epochs(level))*(.8f+.2f*pitch/.00159f);
            float ratio=float(1.e-6*std::sqrt(v2)/limit);
            while(ratio>1.f&&shape.divide*epochs(level)<16){ratio*=.5f;shape.divide*=2;}
            if(ratio>guard){
                float x=std::min(1.f,(ratio-guard)/(1.f-guard));
                x=x*x*(3.f-2.f*x);
                if(shape.divide*epochs(level)<16)shape.child=x;
                else shape.coverage=1.f-x;
            }
        }
#endif
        return shape;
    }
    // A lateral movement e shifts a feature at ray depth z by
    // e * (1-d/z) on a focal surface at distance d. Farther plates
    // represent a wider footprint, hence tolerate a larger eye cell.
    Vec at(const Camera& c,int bin,double when,float support,int level)const{
        float increment=trial;
        for(int i=1;i<level;i++)increment*=1.48f;
        auto coordinate=[&](double v,int p){
            if(!increment)return float(v);
            const double shift=(double((bin*p)&15)+.5)/16.;
            double center=(std::floor(v/increment+shift)+.5-shift)*increment;
            return support==1.f?float(center):float(v+support*(center-v));
        };
        double x=c.nearEye[0],y=c.nearEye[1],z=c.nearEye[2];
#ifdef PERI_MOTION
        Vec vel=c.motion();
        double dt=1.e-6*(when-c.preciseTime());
        double speed2=double(vel.x)*vel.x+double(vel.y)*vel.y+double(vel.z)*vel.z;
        if(speed2>1.e-12&&forecast>0.){
            x+=dt*vel.x;y+=dt*vel.y;z+=dt*vel.z;
        }
#endif
        return {coordinate(x,5),coordinate(y,11),coordinate(z,7)};
    }
};

struct Fixed {
    static constexpr int bins=16,qualities=1;
    static bool slew(){
        static constexpr bool enabled=false;
        return enabled;
    }
    static constexpr double overlap(){return .24;}
    static bool rolling(){
        static constexpr bool enabled=true;
        return enabled&&ephemeris::enabled()&&atmosphere::fields[1].hasGyres();
    }
    static double weather(double time,int segment){
        if(!rolling())return time;
        const auto& f=atmosphere::fields[1];
        // An exposure whose leading edge pre-dates a new pair belongs
        // to the common immutable pressure state. Stellar time stays live.
        const bool sharedEdge=f.previousActive&&time<=f.start+(.5+(segment==4?overlap():0.))/rate[segment];
        return sharedEdge?std::min(time,double(f.start)):time;
    }
    // Near, middle, high and outer segments. The first liquid band
    // evolves fastest. The aperture picks the nearest sample within
    // the current physical interval, including its end points.
    // The projected exterior is a separate whole-column transfer. Its
    // support is large relative to the advected displacement. Individual
    // flashes and foreground cut rays keep instantaneous phase.
    static constexpr int rate[5]={16,12,9,8,1};
    static constexpr int windowCount=1920*1080/lanes;
    struct Slot {
        unsigned* stamp=nullptr;
        Transfer* value=nullptr;
        unsigned epoch=0;
    };
    struct Layer {
        using Values=Transfer[qualities];
        using Tags=unsigned[qualities];
        std::unique_ptr<Values[]> values;
        std::unique_ptr<Tags[]> marks;
        unsigned epoch=0;
        void renew(int count){
            if(!values)values.reset(new(std::nothrow)Values[count]);
            if(!marks)marks.reset(new(std::nothrow)Tags[count]);
            // Only 16 bits are needed by a knot. Reserve the other half
            // for the view generation to invalidate sparse windows in O(1).
            if(marks&&(!epoch||epoch>=0xfffe0000u)){
                std::memset(marks.get(),0,count*sizeof(Tags));
                epoch=0;
            }
            if(marks)epoch+=65536;
        }
        Slot data(int i){return marks&&values?Slot{marks[i],values[i],epoch}:Slot{};}
    };
    struct Mode {
        uint32_t version;
        float start,rate,width;
        double pos[3];
        bool operator==(const Mode& a)const{
            return version==a.version&&start==a.start&&rate==a.rate&&width==a.width&&
                pos[0]==a.pos[0]&&pos[1]==a.pos[1]&&pos[2]==a.pos[2];
        }
    };
    struct Sensor {
        // Used only by complete directional and native apertures. Hull
        // cuts, live discharges and partial transfers keep their exact ray.
        // Cell size follows the observer's smallest physical aperture at
        // the outer pressure boundary. Offset the three axes of the cell
        // by a different deterministic fraction for each temporal bin.
        // A 0.124 pitch bounds the new origin error to sqrt(3)/2 times
        // 0.124 of a central physical pixel on the nearest spherical boundary.
        // As the eye moves, knots cross cell boundaries independently,
        // without ever consulting the set of occupied cache entries.
        bool active=false;
        Vec eye[bins]{};
        bool forecast=false;
        double interval=1.;
        Vec site[2][bins]{};
        double instant[2][bins]{};
        int plane[bins]{},direction[bins]{};
        float weight[bins]{};
        alignas(64) float offset[3][bins]{},slope[3][bins]{},phase[bins]{};
        explicit Sensor(const Camera& c){
#if !defined(PERI_CONTINUOUS_PRESSURE)
            const auto& f=atmosphere::fields[1];
            if(c.nearBody!=1||c.w!=1920||c.h!=1080||!f.hasGyres()||!f.valid()||
                !(f.inverse>=.001f&&f.inverse<=.5f&&c.preciseTime()>=0.&&std::isfinite(c.preciseTime())))return;
            if(ephemeris::enabled()&&!rolling()&&(c.preciseTime()<f.start||c.preciseTime()-f.start>1./f.inverse))return;
            const auto* p=c.nearEye;
            const double range=std::sqrt(p[0]*p[0]+p[1]*p[1]+p[2]*p[2])-double(R+top);
            const double limit=range*(2.*c.tanHalf/c.h)*0.12400000;
            if(!(limit>1.e-6&&limit<1.e2))return;
            int exponent=0;
            // A distant pixel can encompass many radial pressure layers.
            // Cap the lateral support at a fraction of a pressure step to
            // keep transport through the narrowest filaments continuous.
            std::frexp(std::min(limit,0.00092000000),&exponent);
            const double step=std::ldexp(1.,exponent-1);
#ifdef PERI_MOTION
            // A shutter travelling by a complete pressure cell per
            // refresh cannot benefit from the stationary packet table.
            // Trace it at its instantaneous position and solar time.
            const Vec speed=c.motion();
            // The longest visible exterior segment reaches the
            // tangent. Admit the forecast before that tangent subtends
            // even one aperture interval. A shorter ray has zero weight
            // on this angular transfer so cannot reveal the clock change.
            const double tangent2=range*(2.*double(R+top)+range);
            const double pitch=2.*double(c.tanHalf)/double(c.h);
            const bool exterior=survey()&&rolling()&&slew()&&tangent2*pitch*pitch>.00074*.00074;
            const double speed2=double(speed.x)*speed.x+double(speed.y)*speed.y+double(speed.z)*speed.z;
            if(exterior){
                // Translation outside the pressure refresh interval
                // cannot profitably retain the old weather solution.
                // Bring both exposure clocks to the true observer
                // before changing the ownership of a ray.
                const double limitSpeed=std::min(35000.,limit*6.e7);
                const double t=std::clamp((std::sqrt(speed2)/limitSpeed-.77)/.23,0.,1.);
                interval=1.-t*t*(3.-2.*t);
                if(interval<=0)return;
            }else{
                const double limitSpeed=step*72000000.;
                if(speed2>limitSpeed*limitSpeed)return;
            }
#endif
            auto at=[&](double value,int bin){
                double shift=((bin&(bins-1))+.5)/bins;
                return float((std::floor(value/step+shift)+.5-shift)*step);
            };
            for(int k=0;k<bins;++k)eye[k]={at(p[0],k*5),at(p[1],k*11),at(p[2],k*7)};
#ifdef PERI_MOTION
            forecast=exterior||(survey()&&rolling()&&limit>.000226*std::sqrt(1.+4.5*c.tanHalf*c.tanHalf));
            if(forecast){
                // Without this phase term every translation invalidates
                // the entire cache, even when the predicted position at
                // the common pressure time is unchanged. Bound travel to
                // about half a pixel on the nearest spherical boundary.
                const double span=std::sqrt(double(speed.x)*speed.x+double(speed.y)*speed.y+double(speed.z)*speed.z);
                const double unit=limit*1.10;
                int power=0;
                std::frexp(std::min(unit,.0027),&power);
                const double cell=std::ldexp(1.,power-1);
                const double dtMax=std::min((.5+overlap())/rate[4],4.*unit*1.e6/std::max(1.,span));
                for(int k=0;k<bins;++k){
                    // Store consecutive pressure times in alternating planes.
                    // Exposure is defined entirely by physical time, even
                    // for an unseen packet at the centre of a crossing.
                    const auto phase=Fixed::nearest(c,k,4);
                    const double until=phase.time-c.preciseTime();
                    const double w=std::max(overlap(),.00001);
                    const double blend=std::clamp(.5+(std::abs(until)*rate[4]-.5)*(.5/w),0.,.5);
                    weight[k]=float(blend);
                    this->phase[k]=float(std::abs(until)*rate[4]-.5);
                    direction[k]=until>0?-1:1;
                    const int primary=(phase.index+2)&1;
                    for(int i=0;i<2;++i){
                        const int layer=primary^i;
                        const double dt=std::clamp(until+i*direction[k]/double(rate[4]),-dtMax,dtMax);
                        auto point=[&](int axis,double velocity,int stride){
                            const double shift=(double((k*stride)&(bins-1))+.5)/bins;
                            const double x=p[axis]+1.e-6*dt*velocity;
                            const double y=(std::floor(x/cell+shift)+.5-shift)*cell;
                            const float q=float(interval<1.?p[axis]+interval*(y-p[axis]):y);
                            if(!i)offset[axis][k]=float(p[axis])-q;
                            else slope[axis][k]=float(p[axis])-q-offset[axis][k];
                            return q;
                        };
                        site[layer][k]={point(0,speed.x,5),point(1,speed.y,11),point(2,speed.z,7)};
                        instant[layer][k]=phase.time+i*direction[k]/double(rate[4]);
                    }
                    plane[k]=primary;
                }
            }
#endif
            active=true;
#endif
        }
        Sensor()=default;
    };
    static bool photonMode(){return storeFlashes();}
    struct PhotonKey{
        unsigned active,signature;
        int address,face;
        float start,inverse;
        double time,solar;
        float tanHalf,x,y,offsetX,offsetY,offsetZ,sampling=0;
        bool operator==(const PhotonKey& q)const{
            return active==q.active&&signature==q.signature&&address==q.address&&face==q.face&&
                start==q.start&&inverse==q.inverse&&time==q.time&&solar==q.solar&&tanHalf==q.tanHalf&&x==q.x&&y==q.y&&
                offsetX==q.offsetX&&offsetY==q.offsetY&&offsetZ==q.offsetZ&&sampling==q.sampling;
        }
    };
    struct Emission {
        PhotonKey key;
        Transfer base;
        Responses pulses;
        F pupil;
        Transfer compose(const Arcs& a)const{
            Transfer t=base;
            t.source=t.source+pulses.light(a);
            return t;
        }
    };
    struct Pencil {
        // Only the small tags are cleared eagerly. A first look at a
        // narrow cloud column never touches unrelated transfer pages.
        static constexpr unsigned bits=14,total=1u<<bits,ways=8,sets=total/ways;
        std::unique_ptr<Emission[]> entries;
        alignas(64) unsigned marks[sets][ways]={};
        unsigned epoch=0;
        void bind(){
            if(!entries&&photonMode())entries.reset(new(std::nothrow) Emission[total]);
            if(++epoch==65536u){
                std::memset(marks,0,sizeof marks);epoch=1;
            }
        }
        // Keep only small fingerprints and frame epochs in the hot index.
        // Compare the entire optical address under an exclusive lease.
        // A fingerprint collision can evict an entry, but cannot supply
        // a different physical ray.
        static unsigned index(const PhotonKey& key,int kx,int ky,int level){
            const unsigned h=unsigned(kx)*1157695873u+unsigned(ky)*17982913u+
                             unsigned(level)*30124763u+unsigned(key.face)*91816733u;
            return (h^(h>>15))*183331u;
        }
        template<class Fn> static Transfer integrate(Pencil* cache,const PhotonKey& key,
                const Arcs& arcs,int kx,int ky,int level,Fn solve,bool* deferred=nullptr,F* pupil=nullptr){
            if(cache&&cache->entries&&key.address>=0){
                constexpr unsigned busy=1u<<31;
                const unsigned h=index(key,kx,ky,level);
                const unsigned k=h>>(32-(bits-3));
                const unsigned finger=(h&32767u)<<16;
                auto* slots=cache->marks[k];
                for(int attempt=0;attempt<(deferred?1:128);attempt++){
                    int candidate=-1;
                    unsigned age=~0u,prior=0;
                    for(unsigned i=0;i<ways;i++){
                        const unsigned tag=__atomic_load_n(slots+i,__ATOMIC_RELAXED);
                        if((tag&0x7fff0000u)==finger&&tag){
                            if(tag&busy)candidate=-1;
                            else {candidate=i;prior=tag;}
                            break;
                        }
                        if(!(tag&busy)&&(tag&65535u)<age){
                            age=tag&65535u;candidate=i;prior=tag;
                        }
                    }
                    if(candidate>=0&&__atomic_compare_exchange_n(slots+candidate,&prior,busy|finger,
                                            false,__ATOMIC_ACQUIRE,__ATOMIC_RELAXED)){
                        Emission& entry=cache->entries[k*ways+candidate];
                        if(!prior||(prior&0x7fff0000u)!=finger||!(entry.key==key)){
                            entry.key=key;
                            solve(entry);
                        }
                        if(pupil)*pupil=entry.pupil;
                        Transfer result=entry.compose(arcs);
                        __atomic_store_n(slots+candidate,finger|cache->epoch,__ATOMIC_RELEASE);
                        return result;
                    }
                    _mm_pause();
                }
                if(deferred){*deferred=true;return {};}
            }
            Emission ray;
            solve(ray);
            if(pupil)*pupil=ray.pupil;
            return ray.compose(arcs);
        }
    };
    struct Store {
        Layer chart,film,echo;
        Pencil basis;
        Sensor anchor{};
        unsigned generation[bins]{},extra[bins]{};
        // Prefix intervals share storage with the whole-column plate,
        // but originate at the quantized present eye. A predicted plate
        // can stay exactly in place while the near intervals change.
        unsigned prefixGeneration[bins]{};
        unsigned filmGeneration[bins]{};
        Slot filmKnot(int index,int bin){
            Slot s=film.data(index);
            if(anchor.active)s.epoch=filmGeneration[bin&(bins-1)];
            return s;
        }
        Slot get(int index,int bin,int h=0,bool prefix=false){
            Slot s=h?echo.data(index):chart.data(index);
            if(anchor.active)s.epoch=(prefix?prefixGeneration:h?extra:generation)[bin&(bins-1)];
            return s;
        }
        Mode last{};
        double stamp=-1,solarOrigin=0.,solarRate=1.;
        Vec forward{},right{},up{};
        float previous=0;
        void bind(const Camera* c,int chartCount){
            if(!c)return;
            const auto calendar=ephemeris::solarFrame(*c);
            ephemeris::SolarScope scope(calendar);
            Sensor sensor(*c);
            if(!sensor.active&&!accept(*c)){
                if(Slab::eligible(*c))basis.bind();
                return;
            }
            basis.bind();
            const auto& f=atmosphere::fields[1];
            Mode key{f.active,f.start,f.inverse,c->tanHalf,
                {c->nearEye[0],c->nearEye[1],c->nearEye[2]}};
            auto different=[](Vec a,Vec b){return a.x!=b.x||a.y!=b.y||a.z!=b.z;};
            const double moment=c->preciseTime();
            const double reference=accelerated()?incidentDate(0.):
                    calendar.date(std::floor(moment/512.)*512.);
            const bool ordered=moment>=stamp&&std::floor(moment/512.)==std::floor(stamp/512.);
            // On a normal C1 handoff the previous high endpoint is
            // also the next low endpoint. Only knots at that common
            // instant have identical optics. Keep all other atmospheric
            // identities disjoint, including reversed or skipped clocks.
            constexpr double edge=.5/rate[3]+1.e-6;
            const double lastEnd=last.rate>0?double(last.start)+1./last.rate:moment;
            const bool handoff=rolling()&&f.previousActive&&f.previousActive==last.version&&
                stamp<=double(f.start)&&last.rate>0&&ordered&&moment-edge>lastEnd;
            const bool partial=handoff&&sensor.forecast&&moment-(.5+overlap())/rate[4]-1.e-6<=lastEnd;
            const float weight=support(*c);
            const bool continuous=(handoff||(last.version==key.version&&last.start==key.start&&last.rate==key.rate))&&
                                  (!rolling()||ordered)&&previous==weight&&
                                  solarRate==calendar.rate&&solarOrigin==reference;
            solarRate=calendar.rate;
            solarOrigin=reference;
            previous=weight;
            const bool origin=!continuous||last.width!=key.width||
                last.pos[0]!=key.pos[0]||last.pos[1]!=key.pos[1]||last.pos[2]!=key.pos[2];
            stamp=moment;
            const bool basis=different(c->forward,forward)||different(c->right,right)||different(c->up,up);
            const bool changed=origin||anchor.active!=sensor.active||anchor.forecast||sensor.forecast;
            const bool fresh=!anchor.active||!continuous||last.width!=key.width||anchor.forecast!=sensor.forecast;
            auto next=[&](Layer& layer,int count,unsigned* mode,bool all){
                unsigned prior=layer.epoch;
                layer.renew(count);
                if(sensor.active)for(int k=0;k<bins;++k){
                    if(&layer==&chart&&(fresh||prior>=layer.epoch||all||different(anchor.eye[k],sensor.eye[k])))
                        prefixGeneration[k]=layer.epoch;
                    const bool translate=sensor.forecast&&(&layer==&chart||&layer==&echo);
                    const int h=&layer==&echo;
                    const bool moved=translate?different(anchor.site[h][k],sensor.site[h][k]):
                                               different(anchor.eye[k],sensor.eye[k]);
                    const bool expired=partial&&translate&&sensor.instant[h][k]<=lastEnd+1.e-6;
                    if(fresh||prior>=layer.epoch||all||moved||expired)
                        mode[k]=layer.epoch;
                }
            };
            if(changed||!chart.epoch||(basis&&focused(*c)))next(chart,chartCount,generation,basis&&focused(*c));
            if(sensor.forecast)next(echo,chartCount,extra,basis&&focused(*c));
            if(changed||!film.epoch||basis){
                const auto* p=c->nearEye;
                double r=std::sqrt(p[0]*p[0]+p[1]*p[1]+p[2]*p[2]);
                if(r>double(R+top)-1.e-5)next(film,windowCount,filmGeneration,basis);
                else{film.values.reset();film.marks.reset();film.epoch=0;}
                forward=c->forward;right=c->right;up=c->up;
            }
            anchor=sensor;
            last=key;
        }
    };
    static bool accept(const Camera& c){
#if !defined(PERI_MOTION)||defined(PERI_CONTINUOUS_PRESSURE)
        return false;
#else
        const auto& f=atmosphere::fields[1];
        if(c.nearBody!=1||c.w!=1920||c.h!=1080||!f.hasDecks()||!f.valid()||
            !(f.inverse>=.001f&&f.inverse<=.5f&&c.preciseTime()>=0.&&std::isfinite(c.preciseTime())))return false;
        // A stalled pressure stream may clamp transport to one of
        // its endpoints. The illuminating stars must continue to move.
        if(ephemeris::enabled()&&!rolling()&&(c.preciseTime()<f.start||c.preciseTime()-f.start>1./f.inverse))return false;
        if(c.count>=16||c.ships[15].id!=0x31544f4d)return false;
        Vec v=c.motion();
        return v.x==0&&v.y==0&&v.z==0;
#endif
    }
    // A cached pressure solve and a live lightning response must use
    // the same stellar epoch, even if the absolute clock is large.
    struct Tick {int index;double time;};
    static Tick nearest(const Camera& cam,int bin,int segment){
        const auto& f=atmosphere::fields[1];
        const double t=std::clamp(cam.preciseTime()-f.start,0.,1./f.inverse);
        const double phase=(bin&(bins-1))*(1./bins);
        const int frequency=rate[segment];
        if(rolling()){
            // A 15-bit index and an orientation bit share each layer's
            // low word. Invalidate those layers on a global 512 s boundary
            // or clock reversal so an old index can never match by wrap.
            const double n=std::floor(cam.preciseTime()*frequency-phase+.5);
            const unsigned index=unsigned(int(std::fmod(n,32768.)))&32767u;
            return {int(index)-2,(n+phase)/frequency};
        }
        int n=int(std::floor(t*frequency-phase));
        const double p=std::clamp((n+phase)/frequency,0.,1./f.inverse);
        const double q=std::clamp((n+1+phase)/frequency,0.,1./f.inverse);
        const bool right=t>=.5*(p+q);
        return {n+int(right),double(f.start)+(right?q:p)};
    }
    static double knot(const Camera& cam,int bin,int segment){
        return nearest(cam,bin,segment).time;
    }
    template<class Evaluate>
    static Transfer lookup(Slot slot,const Camera& cam,int bin,int segment,Evaluate solve,int shift=0){
        auto tick=nearest(cam,bin,segment);
        if(shift){
            tick.index=((tick.index+2+shift)&32767)-2;
            tick.time+=shift/double(rate[segment]);
        }
        int k=(tick.index+2)%qualities;
        unsigned stamp=slot.epoch+unsigned(tick.index+2);
        constexpr unsigned busy=~0u;
        unsigned previous=0;
        if(slot.stamp){
            previous=__atomic_load_n(slot.stamp+k,__ATOMIC_ACQUIRE);
            if(previous==stamp)return slot.value[k];
        }
        Transfer q=solve(tick.time);
        if(slot.stamp&&previous!=busy&&__atomic_compare_exchange_n(slot.stamp+k,&previous,busy,false,__ATOMIC_RELAXED,__ATOMIC_RELAXED)){
            slot.value[k]=q;
            __atomic_store_n(slot.stamp+k,stamp,__ATOMIC_RELEASE);
        }
        return q;
    }
};
static inline Transfer choose(Transfer a,Transfer b,F f){
    auto high=f>.999999f;
    return {sel(high,b.source,mix(a.source,b.source,f)),sel(high,b.trans,mix(a.trans,b.trans,f)),sel(f>.5f,b.depth,a.depth)};
}
inline F ignition(V d,float first=0.f,float last=100000.f,const Arcs* candidate=nullptr)const{
    const Arcs& lights=candidate?*candidate:arcs;
    F lit=0;
    if(!lights.count)return lit;
    V inv(1/signCopy(hi(.0000001f,absF(d.x)),d.x),
          1/signCopy(hi(.0000001f,absF(d.y)),d.y),
          1/signCopy(hi(.0000001f,absF(d.z)),d.z));
    F r2=dot(o,o),m=-dot(o,d);
    F chord=sqrtF(hi(0,m*m+sq(R+top)-r2));
    for(int k=0;k<lights.count;k++){
        const auto& a=lights.items[k];
        if(!candidate&&!(a.power>0))continue;
        const V v=a.at-o;
        F reach=hi(hi(.077f,12.001f*F(a.cell)),a.radius);
        auto axes=[&](F q,F reciprocal){
            F mid=q*reciprocal,span=absF(reciprocal)*reach;
            return std::pair<F,F>(mid-span,mid+span);
        };
        auto x=axes(v.x,inv.x),y=axes(v.y,inv.y),z=axes(v.z,inv.z);
        F begin=hi(first,hi(x.first,hi(y.first,z.first)));
        F end=lo(last,lo(x.second,lo(y.second,z.second)));
        F low=hi(m-chord,begin),high=lo(m+chord,end);
        lit=hi(lit,smooth(-.025f,-.00001f,high-low));
    }
    return lit;
}
struct SharedBeams {
#ifndef PERI_BEAM_TAPS
#define PERI_BEAM_TAPS 4
#endif
    static constexpr int taps=PERI_BEAM_TAPS;
    static_assert(taps>=4&&taps<=16&&!(taps&(taps-1)));
    static_assert(nx>=1&&ny>=1);
    static constexpr int cols=chartSize/beamX,rows=chartSize/beamY;
    static constexpr int filters=6*cols*rows;
    // Give each 1080p ray a non-aliasing address. Only strips touching
    // a job boundary actually publish. The region origin and job height
    // can vary with packet grouping, direction and load.
    static constexpr int edgeSlots=1080*(1920/lanes);
    static constexpr int earlyCols=(cols+3)/4+taps,earlyRows=rows/4+taps;
    static constexpr int mediumCols=(cols+1)/2+taps,mediumRows=rows/2+taps;
    static constexpr int earlyOffset=filters+edgeSlots;
    static constexpr int mediumOffset=earlyOffset+6*earlyCols*earlyRows;
    static constexpr int wideCols=wideSize/beamX,wideRows=wideSize/beamY;
    static constexpr int wideOffset=mediumOffset+6*mediumCols*mediumRows;
    // Antipodal charts fold onto the same slots. The view assigns each
    // slot to exactly one hemisphere for this frame. A query on the
    // opposite side always evaluates privately and cannot alias it.
    static constexpr int end=wideOffset+3*wideCols*wideRows;
    // Single-pass integration never needs the intermediate pressure
    // grids. Reuse those transient slots. Keep both the unfiltered
    // edge rays and the persistent orbital history disjoint.
    static constexpr int apertures=3*(nearSize/beamX)*(nearSize/beamY);
    static constexpr int count=end+std::max(0,apertures+edgeSlots-wideOffset);
    static_assert(nearSize<=wideSize&&(nearSize-chartSize)%32==0);
    static constexpr int nearAddress(int packed){
        if(packed>=filters)packed+=edgeSlots;
        if(packed>=wideOffset)packed+=end-wideOffset;
        return packed;
    }
    // At most two cameras. As support or the amount of data carried per
    // node increases, use independent local evaluation beyond the cap.
    static constexpr size_t budget=552u<<20;
    static constexpr size_t slotBytes=count*(sizeof(Transfer)+sizeof(unsigned))+128;
    static constexpr int maxViews=slotBytes<=budget/2?2:slotBytes<=budget?1:0;
    static_assert(maxViews>0);
    static constexpr unsigned busy=~0u;
    struct Bank {
        Fixed::Store hold;
        const Camera* owner=nullptr;
        std::unique_ptr<Transfer[]> data;
        alignas(64) unsigned generation[count]={};
        unsigned tag=0;
        void bind(const Camera* c){
            owner=nullptr;
            if(!c||c->w!=1920||c->h!=1080)return;
            if(!data)data.reset(new(std::nothrow) Transfer[count]);
            if(!data)return;
            if(++tag==busy){
                std::memset(generation,0,sizeof(generation));
                tag=1;
            }
            hold.bind(c,end-earlyOffset+filters);
            owner=c;
        }
        enum class Ticket:unsigned {ready,solver,later,local};
        // Claim the pressure ray before computing it. Start other rays
        // in this stencil first if a neighbor is already on that job.
        // Each stage may request only the next lower stage. A bounded
        // poll then falls back to private evaluation, never a barrier.
        Ticket request(int index,Transfer& value,bool defer){
            unsigned old=__atomic_load_n(generation+index,__ATOMIC_ACQUIRE);
            if(old!=tag){
                if(old!=busy&&__atomic_compare_exchange_n(generation+index,&old,busy,
                    false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return Ticket::solver;
                if(old!=tag){
                    if(defer)return Ticket::later;
                    for(unsigned i=0;i<32768;++i){
                        if(__atomic_load_n(generation+index,__ATOMIC_ACQUIRE)==tag){
                            value=data[index];return Ticket::ready;
                        }
                        _mm_pause();
                    }
                    return Ticket::local;
                }
            }
            value=data[index];return Ticket::ready;
        }
        void finish(int index,const Transfer& value){
            data[index]=value;
            __atomic_store_n(generation+index,tag,__ATOMIC_RELEASE);
        }
    };
    static Bank* banks(){
        static Bank slots[maxViews?maxViews:1];
        return slots;
    }
    static void begin(const Camera* cams,int count){
        auto* slots=banks();
        for(int i=0;i<maxViews;i++)slots[i].bind(i<count?cams+i:nullptr);
    }
    static Bank* select(const Camera& c){
        auto* slots=banks();
        for(int i=0;i<maxViews;i++)if(slots[i].owner==&c)return slots+i;
        return nullptr;
    }
};
// First integrate density, transmittance and the illumination along each
// individual direction. The finite pixel filter acts on the transferred
// radiance only. No averaging of foreground objects into the sky.
#include "look.hpp"
struct Footprint {
    Angular sky;
    Fixed::Sensor sensor;
    static constexpr int limit=4096, guard=16, size=limit+2*guard;
    struct Line {
        alignas(64) float c[5][size];
        int tag[size/lanes]={};
    };
    static constexpr int history=lanes==16?4:3;
    Line ring[history];
    int top=0,bottom=0;
    SharedBeams::Bank* shared=nullptr;
};
#if defined(__AVX512F__)
// Trace two 8-pixel rows per vector. The native aperture is still
// evaluated once at every pixel centre. Only the grouping of unrelated
// physical rays changes, bringing neighbouring pressure columns together.
__attribute__((noinline)) void filmPair(Footprint& cache,const Camera& cam,int x,int y)const{
    const int first=y&-2,stride=1920/lanes,offset=x+16;
    const int packet=SharedBeams::filters+first*stride+x/lanes;
    auto* bank=cache.shared;
    const bool shared=bank&&(!cache.bottom||first<=cache.top||first+2>=cache.bottom);
    auto write=[&](int row,const Transfer& t){
        auto& dst=cache.ring[(first+row)%Footprint::history];
        auto copy=[&](int ch,F value){std::memcpy(dst.c[ch]+offset,&value,sizeof(F));};
        copy(0,t.source.x);copy(1,t.source.y);copy(2,t.source.z);copy(3,t.trans);copy(4,t.depth);
        dst.tag[offset/lanes]=first+row+4;
    };
    // A single release on the first row publishes both native transfers.
    // The following row belongs exclusively to this pair for this camera.
    bool owner=false;
    if(shared){
        Transfer t;
        const auto status=bank->request(packet,t,false);
        if(status==SharedBeams::Bank::Ticket::ready){
            write(0,t);write(1,bank->data[packet+stride]);return;
        }
        owner=status==SharedBeams::Bank::Ticket::solver;
    }
    const float s=cam.tanHalf/cam.h;
    const auto half=[&](int dx){
        F u,v;
        for(int i=0;i<lanes;i++){
            u.v[i]=float(1+2*(x+dx+i%8)-cam.w);
            v.v[i]=float(cam.h-2*(first+i/8)-1);
        }
        V row=V(cam.forward)+V(cam.up)*(v*s);
        V d=norm(row+V(cam.right)*(u*s));
        return available(d,2*s*dot(d,V(cam.forward)));
    };
    const auto a=half(0),b=half(8);
    auto join=[](int row,F l,F r){
        return F(row?_mm512_shuffle_f32x4(l.v,r.v,_MM_SHUFFLE(3,2,3,2)):
                     _mm512_shuffle_f32x4(l.v,r.v,_MM_SHUFFLE(1,0,1,0)));
    };
    for(int j=1;j>=0;--j){
        Transfer t{V(join(j,a.source.x,b.source.x),join(j,a.source.y,b.source.y),
                     join(j,a.source.z,b.source.z)),join(j,a.trans,b.trans),join(j,a.depth,b.depth)};
        write(j,t);
        if(owner){
            if(j)bank->data[packet+stride]=t;
            else bank->finish(packet,t);
        }
    }
}
#endif
inline void footprint(Footprint& cache,Footprint::Line& line,const Camera& cam,int x,int y)const{
    const auto& sensor=cache.sensor;
    const auto& sky=cache.sky;
    auto* bank=cache.shared;
    const int top=cache.top,bottom=cache.bottom;
    // Film guards outside the native aperture remain private.
    const int address=x;
    const int packet=y*(1920/lanes)+x/lanes;
    const int key=(address+16)/lanes;
    if(line.tag[key]==y+4)return;
#if defined(__AVX512F__)
    // All callers on this camera must agree on paired slot ownership.
    // Time-sampled beams use their original individual temporal keys.
    if(cam.w==1920&&cam.h==1080&&unsigned(x)<1920&&unsigned(y)<1080&&
            !sky.enabled&&!sensor.active&&!Fixed::accept(cam)){
        filmPair(cache,cam,x,y);return;
    }
#endif
    line.tag[key]=y+4;
    auto put=[&](int i,F f){std::memcpy(line.c[i]+address+16,&f,sizeof(f));};
    auto stash=[&](const Transfer& t){
        put(0,t.source.x);put(1,t.source.y);put(2,t.source.z);put(3,t.trans);put(4,t.depth);
    };
    const bool edge=!bottom||y<=top||y+1>=bottom;
    const bool reusable=bank&&edge&&unsigned(x)<1920&&unsigned(y)<1080;
    int slot=0;bool owner=false;
    if(reusable){
        slot=SharedBeams::filters+packet;
        Transfer old;
        auto status=bank->request(slot,old,false);
        if(status==SharedBeams::Bank::Ticket::ready){stash(old);return;}
        owner=status==SharedBeams::Bank::Ticket::solver;
    }
    const float s=cam.tanHalf/cam.h;
    const V row=V(cam.forward)+V(cam.up)*((cam.h-2*y-1)*s);
    alignas(64) float index[lanes];
    for(int i=0;i<lanes;i++)index[i]=float(1+2*(x+i)-cam.w);
    F u;
    std::memcpy(&u,index,sizeof(u));
    V d=norm(row+V(cam.right)*(u*s));
    F w=2*s*dot(d,V(cam.forward));
    Transfer t;
    if(!sky.enabled&&(sensor.active||Fixed::accept(cam))){
        const int bin=Angular::bin(x&~15,y);
        Fixed::Slot slot;
        if(bank&&unsigned(x)<1920&&unsigned(y)<1080)
            slot=bank->hold.filmKnot(packet,bin);
        t=Fixed::lookup(slot,cam,bin,3,[&](double time){
            Aurelia solve(cam,false);
            solve.lightAtTime(time);
            solve.pressureTime=Fixed::weather(time,3);
            if(sensor.active)solve.o=V(sensor.eye[bin&(Fixed::bins-1)]);
            solve.carried(solve.pressureTime);
            return solve.available(d,w);
        });
        F flash=ignition(d);
        if(any(flash>0))t=choose(t,available(d,w),flash);
    }else t=sky.enabled?angular(sky,cam,x,y,u,d,w):available(d,w);
    if(owner)bank->finish(slot,t);
    stash(t);
}
static bool refinePressure(){
    static constexpr bool active=true;
    return active&&atmosphere::fields[1].hasGyres();
}
inline Transfer centerBeam(Footprint& cache,const Camera& cam,int x,int y)const{
    auto& line=cache.ring[y%Footprint::history];
    int packet=x&-lanes;
    footprint(cache,line,cam,packet,y);
    if(packet!=x)footprint(cache,line,cam,packet+lanes,y);
    auto load=[&](int ch){
        F v;
        std::memcpy(&v,line.c[ch]+x+16,sizeof(v));
        return v;
    };
    return {V(load(0),load(1),load(2)),load(3),load(4)};
}
inline void dense(Footprint& cache,const Camera& c,int x,int y,V d,F pixel,F start,F chord,F center,F edge,V& color,F& depth,F weight=1.f)const{
    auto active=(depth>start)&(center+chord>start)&(chord>0)&(weight>0.f);
    if(!any(active))return;
    F influence=smooth(.001f*Outer::blend0,.001f*Outer::blend1,start*pixel)*smooth(.17f,1.6f,edge);
    auto maskRay=active&(sel(depth<center+chord,F(0),F(1))>.5f);
    const auto raster=maskRay&(influence>0);
    auto foreground=[&](auto need){
        // A grazing native ray can run several thousand kilometres
        // inside the atmosphere. Lanes whose complete transfer already
        // comes from the plate must not lengthen this clipped path.
        F stop=sel(need,depth,F(0));
        V result=color;
        path(d,pixel,result,stop,nullptr,nullptr);
        color=sel(need,result,color);
        depth=sel(need,stop,depth);
    };
    if(!any(raster)||c.w>Footprint::limit){
        foreground(active);return;
    }
    V bg=color;F z=depth;
    // A clipped sample or one beyond the filter support follows the
    // unfiltered physical ray regardless of its neighboring lanes.
    const auto exact=active&(sel(raster,F(0),F(1))>0);
    if(any(exact))foreground(exact);
    auto& p=cache.ring[(y+Footprint::history-1)%Footprint::history];auto& r=cache.ring[y%Footprint::history];auto& q=cache.ring[(y+1)%Footprint::history];
    // Only the active pixels plus a one-sample halo enter this filter.
    // The aligned interval remains valid for unaligned worker cuts.
#if defined(__AVX512F__)
    const unsigned bits=unsigned(raster);
#else
    const unsigned bits=unsigned(_mm512_movemask_ps(raster.v));
#endif
    const int first=(x+__builtin_ctz(bits)-1)&-lanes;
    const int last=(x+32-__builtin_clz(bits))&-lanes;
    auto fill=[&](Footprint::Line& l,int j){
        for(int at=first;at<=last;at+=lanes)footprint(cache,l,c,at,j);
    };
    fill(p,y-1);fill(r,y);fill(q,y+1);
    auto load=[&](const Footprint::Line& l,int k,int gap){
#if defined(__AVX512F__)
        return F(_mm512_maskz_loadu_ps(raster,l.c[k]+x+16+gap));
#else
        return F(_mm512_maskload_ps(l.c[k]+x+16+gap,_mm512_castps_si512(raster.v)));
#endif
    };
    auto resolve=[&](int k){
        F m=load(r,k,0);
        F side=(load(r,k,-1)+load(r,k,1))+(load(p,k,0)+load(q,k,0));
        F diag=(load(p,k,-1)+load(p,k,1))+(load(q,k,-1)+load(q,k,1));
        F far=smooth(.0052f,.0135f,start*pixel);
        return m+influence*(travel.gyres?0.84f:1.f)*((side-4*m)*mix(0.068f,Outer::filter,far)+
                           (diag-4*m)*mix(0.003f,Outer::corner,far));
    };
    const V inScatter(resolve(0),resolve(1),resolve(2));
    const F clear=sat(resolve(3));
    color=sel(raster,Molecular::enabled()?Molecular::display(inScatter,clear,bg):inScatter+bg*clear,color);
    depth=sel(raster,lo(z,load(r,4,0)),depth);
}

// Only the angular footprint changes at these distances. The pressure
// lattice is independent of the caching stages. A clipped interval keeps
// the parent cell's density and changes only its optical path length.
static constexpr float firstRadius=0.00127f,curvature=0.000025f;
struct Span {
    int count=0;
    float origin=0,limit=1.e6f,grade=0.f;
};
static Span stage(int part){
    // Trace one 2x angular plate to 469 km, including the nearest
    // pressure support. A second 4x interpolation there discarded
    // cloud edges and created ridges when adjacent chart axes met.
    constexpr float second=0.469f;
    const float first=resolveInner()?0.f:.173f;
    if(part==0)return {1,0,first};
    if(part==1)return {1,first,second};
    return {1,second,1.e6f};
}
template<int level> struct Prefix {
    static constexpr int ratio=level==0?2*2:2;
    static constexpr int xStep=nx*ratio,yStep=ny*ratio;
    static constexpr int taps=SharedBeams::taps,cols=level==0?SharedBeams::earlyCols:SharedBeams::mediumCols;
    alignas(64) Transfer layer[taps][cols];
    int row[taps][cols]={};
};
struct Beam {
    int face=0;
    Prefix<0> inner;
    Prefix<1> middle;
    Footprint film;
    SharedBeams::Bank* shared=nullptr;
    // A -1 in row identifies an initialized pressure-plane tag.
    static_assert(SharedBeams::wideCols>=256);
    struct Moment {
        alignas(64) F value;
        unsigned tag=0;
    } moment[128];
    uint64_t sheetTag[lines][256];
    alignas(64) float residual[lines][256][2][lanes];
    Beam()=default;
    void window(int top,int bottom){film.top=top;film.bottom=bottom;}
    // A cross-sector lens rotates the observer into a per-window copy.
    // The command camera still owns the frame's pressure bank. All ray,
    // sensor and angular addresses use the rotated, body-local camera.
    explicit Beam(const Camera& c,const Camera* owner=nullptr)
        :shared(SharedBeams::select(owner?*owner:c)){
        film.sensor=Fixed::Sensor(c);
        film.shared=shared;
        film.sky.open(c);
    }
    static constexpr int taps=SharedBeams::taps,cols=SharedBeams::wideCols;
    alignas(64) Transfer layer[lines][cols];
    int row[lines][cols]={};
};

// Preserve both absolute-time solutions longest while light is
// traversing the ring system, at a stellar terminator, or near
// the substellar direction. The same transition weights apply
// to the sampled optical transfer and its parallax correction.
inline F solarInterval(V d)const{
    const F center=-dot(o,d);
    const V closest=o+d*center;
    const F length=hi(0,center-sqrtF(hi(0,sq(F(R+top))-dot(closest,closest))));
    const V n=norm(o+d*length);
    const F height=dot(n,axis);
    auto risk=[&](V ray){
        const F mu=dot(n,ray);
        const F angle=dot(axis,ray);
        const F t=-height/signCopy(hi(.00001f,absF(angle)),angle);
        const F projected=sq(t)+2.f*mu*t+1.f;
        const F crossing=smooth(1.11f*1.11f,1.18f*1.18f,projected)*
            smooth(2.28f*2.28f,2.18f*2.18f,projected)*smooth(0,.15f,t);
        return hi(crossing*smooth(-.23f,-.09f,mu),
            hi(smooth(.925f,.986f,mu),smooth(.166f,.054f,absF(mu))));
    };
    const F secondary=smooth(.14f,-.01f,dot(n,k));
    return mix(.10f,float(Fixed::overlap()),hi(risk(k),secondary*risk(companion)));
}
// Local pressure transfer is linear in the incident radiance. Keep
// each radial interval independent in the temporal table, then compose
// S = S1 + T1*S2 and T = T1*T2. Foreground hull cuts use march directly.
// Any sample influenced by a discharge uses unquantized time.
inline void accumulate(Beam& cache,const Camera& cam,int kx,int ky,V d,F p,
                       const Span& band,int level,int address,Transfer& t)const{
    if(!band.count||!any(t.trans>.002f))return;
    V color=V(0);
    F depth=100000;
    if(cache.film.sky.enabled||(!cache.film.sensor.active&&!Fixed::accept(cam))){
        march(d,p,color,depth,&t,nullptr,&band,cache.face>>1);
        return;
    }
    // A temporal phase belongs to a world-aligned 16 x 16 tile.
    // AVX2, AVX-512, horizontal and vertical packet orders agree.
    const auto offset=lens(cam,cache.face,level==2&&band.origin==0.f);
    int ax=(kx*beamX+(int(offset.x)>>(2-level)))>>4;
    int ay=(ky*beamY+(int(offset.y)>>(2-level)))>>4;
    int bin=ax*3+ay*5+cache.face*3+(level==2?0:(1+level)*5);
    const auto& sensor=cache.film.sensor;
    const int clock=sensor.forecast&&level==2&&band.origin==0.f?4:level;
    const int cell=bin&(Fixed::bins-1);
    const Vec origin=clock==4?sensor.site[sensor.plane[cell]][cell]:sensor.eye[cell];
    const bool schedule=Fixed::photonMode()&&stagger();
    const double moment=schedule?Fixed::knot(cam,bin,clock):0.f;
    Arcs overlap;
    const auto& group=schedule?arcs.support(moment,Fixed::rate[clock],overlap):arcs;
    const F lightPath=ignition(d,band.origin,band.limit,schedule?&group:nullptr);
    const bool separated=clock!=4&&Fixed::photonMode()&&any(lightPath>0);
    if(!separated&&all(lightPath>.999999f)){
        march(d,p,color,depth,&t,nullptr,&band,cache.face>>1);
        return;
    }
    auto history=[&](int plane){
        Fixed::Slot s;
        if(cache.shared&&unsigned(address)<SharedBeams::end-SharedBeams::earlyOffset+SharedBeams::filters)
            s=cache.shared->hold.get(address,bin,plane,clock!=4);
        // Keep antipodal pressure frames distinct in folded plates.
        if(address>=SharedBeams::wideOffset-SharedBeams::earlyOffset+SharedBeams::filters&&
           (cache.face&1))s.epoch+=32768u;
        return s;
    };
    if(separated){
        const auto& f=atmosphere::fields[1];
        const double when=schedule?moment:Fixed::knot(cam,bin,clock);
        const Vec eye=sensor.active?origin:
            Vec{float(cam.nearEye[0]),float(cam.nearEye[1]),float(cam.nearEye[2])};
        Fixed::PhotonKey key{f.active,group.signature,address,cache.face,f.start,f.inverse,
                             when,incidentDate(when),cam.tanHalf,offset.x,offset.y,eye.x,eye.y,eye.z,band.grade};
        auto* array=cache.shared?&cache.shared->hold.basis:nullptr;
        auto q=Fixed::Pencil::integrate(array,key,group,kx,ky,level,[&](Fixed::Emission& ray){
            ray.base=Transfer{V(0),F(1),F(100000)};
            ray.pulses.clear();
            Aurelia solve(cam,false);
            solve.lightAtTime(when);
            solve.pressureTime=Fixed::weather(when,clock);
            solve.o=V(eye);
            solve.carried(solve.pressureTime);
            solve.arcs.count=group.count;
            for(int i=0;i<group.count;i++){
                auto& a=solve.arcs.items[i];
                a=group.items[i];a.power=1.f;a.escape=a.albedo;
            }
            solve.response=&ray.pulses;
            solve.march(d,p,color,depth,&ray.base,nullptr,&band,cache.face>>1);
        });
        F rest=mask(t.trans,t.trans>.002f);
        t.source=t.source+q.source*rest;
        t.trans=sel(t.trans>.002f,q.trans*t.trans,t.trans);
        t.depth=sel(rest>0,lo(t.depth,q.depth),t.depth);
        return;
    }
    auto forecast=[&](int layer,int shift){
        const int chosen=clock==4?(sensor.plane[cell]^layer):0;
        const auto slot=clock==4&&sensor.interval<1.?Fixed::Slot{}:history(chosen);
        return Fixed::lookup(slot,cam,bin,clock,[&](double when){
            Aurelia solve(cam,false);
            const double present=cam.preciseTime();
            auto at=[&](double value){
                return clock==4&&sensor.interval<1.?present+sensor.interval*(value-present):value;
            };
            solve.lightAtTime(at(when));
            solve.pressureTime=at(Fixed::weather(when,clock));
            if(sensor.active)solve.o=V(layer?sensor.site[chosen][cell]:origin);
            solve.carried(solve.pressureTime);
            Transfer part{V(0),F(1),F(100000)};
            solve.march(d,p,color,depth,&part,nullptr,&band,cache.face>>1);
            return part;
        },shift);
    };
    auto segment=forecast(0,0);
    if(clock==4&&sensor.weight[cell]>0){
        const F blend=hi(0,.5f+sensor.phase[cell]*(.5f/solarInterval(d)));
        if(any(blend>0)){
            auto second=forecast(1,sensor.direction[cell]);
            segment=choose(segment,second,blend);
        }
    }
    Transfer prior=t;
    F rest=mask(t.trans,t.trans>.002f);
    t.source=t.source+segment.source*rest;
    t.trans=sel(t.trans>.002f,segment.trans*t.trans,t.trans);
    t.depth=sel(rest>0,lo(t.depth,segment.depth),t.depth);
    if(any(lightPath>0)){
        march(d,p,color,depth,&prior,nullptr,&band,cache.face>>1);
        t=choose(t,prior,lightPath);
    }
}
template<int level> __attribute__((noinline)) bool prefixNode(Beam& cache,const Camera& cam,int kx,int ky,bool defer)const{
    auto& local=[&]()->auto&{if constexpr(level==0)return cache.inner;else return cache.middle;}();
    const int slot=ky&(Beam::taps-1);
    auto& t=local.layer[slot][kx];
    const int tag=ky+1+cache.face*chartSize;
    if(local.row[slot][kx]!=tag){
        constexpr int rowSize=level==0?SharedBeams::earlyCols:SharedBeams::mediumCols;
        constexpr int lineCount=level==0?SharedBeams::earlyRows:SharedBeams::mediumRows;
        constexpr int offset=level==0?SharedBeams::earlyOffset:SharedBeams::mediumOffset;
        const int address=offset+(ky+cache.face*lineCount)*rowSize+kx;
        const bool shared=cache.shared&&unsigned(kx)<rowSize&&unsigned(ky)<lineCount;
        using Ticket=SharedBeams::Bank::Ticket;
        const auto status=shared?cache.shared->request(address,t,defer):Ticket::local;
        if(status==Ticket::later)return false;
        local.row[slot][kx]=tag;
        if(status==Ticket::ready)return true;
        const V d=worldBeam(cam,cache.face,kx,ky,Prefix<level>::ratio,false);
        const F p=1.732f*cam.tanHalf/cam.h;
        t.source=V(0);t.trans=1;t.depth=100000;
        Span band=stage(level);
        if constexpr(level==1)if(band.origin>0)t=prefix<0>(cache,cam,kx,ky);
        accumulate(cache,cam,kx,ky,d,p,band,level,
                   shared?address-SharedBeams::earlyOffset+SharedBeams::filters:-1,t);
        if(status==Ticket::solver)cache.shared->finish(address,t);
    }
    return true;
}
template<int level> inline Transfer prefix(Beam& a,const Camera& c,int kx,int ky)const{
    auto& local=[&]()->auto&{if constexpr(level==0)return a.inner;else return a.middle;}();
    const int x=kx*beamX,y=ky*beamY;
    const int firstX=std::max(0,(x/2-1)>>shiftX),firstY=std::max(0,(y/2-1)>>shiftY);
    const int lastX=(((x+beamX-1)/2+2)>>shiftX),lastY=(((y+beamY-1)/2+2)>>shiftY);
    bool late=false;
    for(int j=firstY;j<=lastY;j++)for(int i=firstX;i<=lastX;i++)late|=!prefixNode<level>(a,c,i,j,true);
    if(late){
        // A neighboring worker has claimed part of this radial slab.
        // Look one packet ahead in the direction of increasing screen x.
        // The extra row must not evict a row of the pending stencil.
        constexpr int cols=level==0?SharedBeams::earlyCols:SharedBeams::mediumCols;
        constexpr int rows=level==0?SharedBeams::earlyRows:SharedBeams::mediumRows;
        const int axis=a.face>>1;
        const float side[]={c.right.x,c.right.y,c.right.z};
        const float sx=side[(axis+1)%3],sy=side[(axis+2)%3];
        if(std::abs(sx)>=std::abs(sy)){
            int k=sx<0?firstX-1:lastX+1;
            if(unsigned(k)<cols)for(int j=firstY;j<=lastY;j++)prefixNode<level>(a,c,k,j,true);
        }else{
            int j=sy<0?firstY-1:lastY+1;
            if(unsigned(j)<rows&&lastY-firstY+1<Beam::taps)
                for(int k=firstX;k<=lastX;k++)prefixNode<level>(a,c,k,j,true);
        }
        for(int j=firstY;j<=lastY;j++)for(int i=firstX;i<=lastX;i++)prefixNode<level>(a,c,i,j,false);
    }
    static_assert(sizeof(Transfer)==lanes*5*sizeof(float));
    const auto* src=(const float*)&local.layer[0][0];
    struct Phase{int x[lanes],y[lanes];float u[lanes],v[lanes];};
    static constexpr auto table=[](){
        Phase t{};
        for(int i=0;i<lanes;i++){
            int u=i%beamX,v=i/beamX;
            t.x[i]=u/2;t.y[i]=v/2;
            t.u[i]=.5f*(u&1)+(level==1?.25f*(v&1):0.f);
            t.v[i]=.5f*(v&1);
        }
        return t;
    }();
    I ix,iy;F u,v;
    std::memcpy(&ix,table.x,sizeof(ix));std::memcpy(&iy,table.y,sizeof(iy));
    std::memcpy(&u,table.u,sizeof(u));std::memcpy(&v,table.v,sizeof(v));
    ix=addi(ix,ivec(x/2));iy=addi(iy,ivec(y/2));
    const F aX=.5f*u*sq(1-u),bX=.5f*sq(u)*(1-u);
    const F aY=.5f*v*sq(1-v),bY=.5f*sq(v)*(1-v);
    I col[4],row[4];
    for(int t=0;t<4;t++){
        I px=addi(ix,ivec(t-1)),py=addi(iy,ivec(t-1));
        if(!t&&x<2)px=toI(hi(0,toF(px)));
        if(!t&&y<2)py=toI(hi(0,toF(py)));
        col[t]=addi(muli(shr(px,shiftX),5*lanes),modulo(px,beamX-1));
        auto line=modulo(shr(py,shiftY),Beam::taps-1);
        row[t]=addi(muli(line,Prefix<level>::cols*lanes*5),muli(modulo(py,beamY-1),beamX));
    }
    auto cubic=[](F p,F a,F b,F q,F v,F left,F right){
        F z=mix(a,b,v)+left*(2*a-p-b)+right*(2*b-a-q);
        return hi(lo(lo(a,b),lo(p,q)),lo(hi(hi(a,b),hi(p,q)),z));
    };
    auto interp=[&](int ch){
        auto column=[&](int i){
            auto fetch=[&](int j){return pickSample(src+ch*lanes,addi(row[j],col[i]));};
            return cubic(fetch(0),fetch(1),fetch(2),fetch(3),v,aY,bY);
        };
        return cubic(column(0),column(1),column(2),column(3),u,aX,bX);
    };
    return {V(interp(0),interp(1),interp(2)),interp(3),interp(4)};
}
inline __attribute__((noinline)) bool node(Beam& cache,const Camera& cam,int kx,int ky,bool defer,bool wide)const{
    const int slot=ky&(lines-1);
    auto& t=cache.layer[slot][kx];
    const int tag=ky+1+(cache.face+(wide?6:0))*wideSize;
    if(cache.row[slot][kx]!=tag){
        const int rows=extent(wide)/beamY;
        const int cols=extent(wide)/beamX;
        int address=(ky+cache.face*rows)*cols+kx;
        bool shared=cache.shared&&unsigned(kx)<cols&&unsigned(ky)<rows;
        if(shared&&(wide||resolveInner())){
            const int axis=cache.face>>1;
            const bool back=(cache.face&1)!=0;
            const int tx=back?cols-1-kx:kx;
            const int ty=back?rows-1-ky:ky;
            address=(ty+axis*rows)*cols+tx;
            if(wide)address+=SharedBeams::wideOffset;
            else address=SharedBeams::nearAddress(address);
            const float f[]={cam.forward.x,cam.forward.y,cam.forward.z};
            float a=f[axis]*density(cam,wide);
            float b=f[(axis+1)%3]*(2*tx*beamX+beamX-extent(wide));
            float c=f[(axis+2)%3]*(2*ty*beamY+beamY-extent(wide));
            shared=back==(a+b+c<0);
        }
        using Ticket=SharedBeams::Bank::Ticket;
        const auto status=shared?cache.shared->request(address,t,defer):Ticket::local;
        if(status==Ticket::later)return false;
        cache.row[slot][kx]=tag;
        if(status==Ticket::ready)return true;
        const V d=worldBeam(cam,cache.face,kx,ky,1,true,wide);
        const F p=1.732f*cam.tanHalf/cam.h;
        t.source=V(0);t.trans=1;t.depth=100000;
        Span band=stage(2);
        int hold=address;
        if(wide){
            hold+=SharedBeams::filters-SharedBeams::earlyOffset;
            band.origin=0;
            band.grade=support(cam);
        }
        if(!wide&&resolveInner()){
            // One ray through the entire atmosphere. At normal zoom,
            // stationary pressure samples can still share time knots.
            // Overlap the two integrals across the lens transition.
            const float wideCone=std::clamp((cam.tanHalf-0.516f)*(1.f/(0.548f-0.516f)),0.f,1.f);
            const float phase=wideCone*wideCone*(3.f-2.f*wideCone);
            const bool anchor=phase>0.f&&!cache.film.sky.enabled&&
                              (cache.film.sensor.active||Fixed::accept(cam));
            if(!anchor || phase<1.f){
                V sample(0); F limit=100000;
                const F cone=(2.f*cam.tanHalf/cam.h)*hi(.00001f,dot(d,V(cam.forward)));
                march(d,cone,sample,limit,&t,nullptr,nullptr,cache.face>>1);
            }
            if(anchor){
                Transfer fixed{V(0),F(1),F(100000)};
                // The time lattice uses the original centred address.
                // Outside it, evaluate the same integral privately.
                const int ix=kx-(nearSize-chartSize)/(2*beamX);
                const int iy=ky-(nearSize-chartSize)/(2*beamY);
                const bool valid=unsigned(ix)<SharedBeams::cols&&unsigned(iy)<SharedBeams::rows;
                const int key=(iy+cache.face*SharedBeams::rows)*SharedBeams::cols+ix;
                const Span whole{1,0,1.e6f};
                accumulate(cache,cam,ix,iy,d,1.732f*cam.tanHalf/cam.h,whole,2,shared&&valid?key:-1,fixed);
                t=phase>=1.f?fixed:choose(t,fixed,F(phase));
            }
        }else{
            if(!wide)t=prefix<1>(cache,cam,kx,ky);
            accumulate(cache,cam,kx,ky,d,p,band,2,shared?hold:-1,t);
        }
        if(status==Ticket::solver)cache.shared->finish(address,t);
    }
    return true;
}
static inline I modulo(I x,int mask){
    return _mm512_and_si512(x,ivec(mask));
}
static inline int least(I x){
#if defined(__AVX512F__)
    return _mm512_reduce_min_epi32(x);
#else
    alignas(32) int p[8];_mm512_store_si512((__m512i*)p,x);
    return *std::min_element(p,p+8);
#endif
}
static inline int most(I x){
#if defined(__AVX512F__)
    return _mm512_reduce_max_epi32(x);
#else
    alignas(32) int p[8];_mm512_store_si512((__m512i*)p,x);
    return *std::max_element(p,p+8);
#endif
}
static inline F pickSample(const float* src,I i){
#if defined(__AVX512F__)
    return _mm512_i32gather_ps(i,src,4);
#else
    return _mm512_i32gather_ps(src,i,4);
#endif
}
__attribute__((noinline)) Transfer resolveChart(Beam& a,const Camera& c,int face,F axis,F u,F v,bool wide,F* detail)const{
    a.face=face;
    F inv=1/hi(absF(axis),.45f);
    F scale=density(c,wide)*.625f;
    auto chart=[&](F x){
        F q=lo(1.09f,hi(-1.09f,x*inv));
        return .5f*extent(wide)+scale*q/(1+.25f*q*q);
    };
    F gx=chart(u),gy=chart(v);
    if(focused(c)){
        auto region=lens(c,face,wide);
        float limit=extent(wide)-12;
        gx=hi(12,lo(limit,gx-region.x));gy=hi(12,lo(limit,gy-region.y));
    }
    // Express the instantaneous ray in the chart of the pressure
    // observer. The four enclosing angular cells have staggered
    // time phases and therefore different reference origins. Blend
    // displacement in metres before crossing the curved lens map.

    if(wide&&a.film.sensor.forecast){
        const auto& sensor=a.film.sensor;
        const auto off=lens(c,face,true);
        const F baseY=floorF(gy);
        const F fy=gy-baseY;
        V d=face<2?V(axis,u,v):face<4?V(v,axis,u):V(u,v,axis);
        const F reciprocalTime=.5f/solarInterval(d);
        V offset(0);
        for(int j=0;j<=1;++j){
            I y=addi(toI(baseY),ivec(j));
            F x=gx-.5f*toF(modulo(y,1));
            I row=shr(addi(y,ivec(int(off.y))),4);
            I col=toI(x);
            F f=x-toF(col);
            for(int i=0;i<2;++i){
                I at=shr(addi(col,ivec(i+int(off.x))),4);
                I id=modulo(addi(addi(muli(at,3),muli(row,5)),ivec(face*3)),15);
                F w=(j>0?fy:1.f-fy)*(i>0?f:1.f-f);
                F turn=hi(0,.5f+pickSample(sensor.phase,id)*reciprocalTime);
                V start(pickSample(sensor.offset[0],id),pickSample(sensor.offset[1],id),
                        pickSample(sensor.offset[2],id));
                V slope(pickSample(sensor.slope[0],id),pickSample(sensor.slope[1],id),
                        pickSample(sensor.slope[2],id));
                offset=offset+(start+slope*turn)*w;
            }
        }
        F center=-dot(o,d),radius=dot(o+d*center,o+d*center);
        F depth=hi(.5f,center-sqrtF(hi(0.f,sq(F(R+.055f))-radius)));
        V moved=d+offset*(1.f/depth);
        V lens=face<2?V(moved.y,moved.z,moved.x):face<4?V(moved.z,moved.x,moved.y):moved;
        const F reciprocal=1.f/hi(.45f,absF(lens.z));
        auto target=[&](F q,float delta){
            q=lo(1.09f,hi(-1.09f,q*reciprocal));
            return hi(12.f,lo(float(plateSize())-12,.5f*plateSize()+scale*q/(1+.25f*q*q)-delta));
        };
        gx=target(lens.x,off.x);gy=target(lens.y,off.y);
    }
    I ix=toI(gx),iy=toI(gy);
    constexpr int radius=2;
    // Every four-row cubic span has both x phases. Only staggered
    // rows can place a sample to the left of the unshifted floor.
    int left=least(toI(gx-.5f))+1-radius,right=most(ix)+radius;
    int up=least(iy)-radius+1,down=most(iy)+radius;
    int x0=left>>shiftX,x1=right>>shiftX;
    int y0=up>>shiftY,y1=down>>shiftY;
    bool late=false;
    // A hit on this private strip cache needs no shared-bank request.
    for(int j=y0;j<=y1;j++){
        const int tag=j+1+(face+(wide?6:0))*wideSize;
        const int* row=a.row[j&(lines-1)];
        for(int k=x0;k<=x1;k++)if(row[k]!=tag)late|=!node(a,c,k,j,true,wide);
    }
    // If a core is solving one of this packet's knots, trace the next
    // column or row in the direction of increasing screen x first. This
    // speculative work uses the same bounded cache keys as the base rays.
    if(late){
        float xSlope=gx.v[lanes-1]-gx.v[0],ySlope=gy.v[lanes-1]-gy.v[0];
        if(std::abs(xSlope)>=std::abs(ySlope)){
            const int extension=xSlope<0?x0-1:x1+1;
            if(unsigned(extension)<(extent(wide)/beamX)){
                for(int j=y0;j<=y1;j++)node(a,c,extension,j,true,wide);
            }
        }else{
            const int extension=ySlope<0?y0-1:y1+1;
            if(unsigned(extension)<(extent(wide)/beamY)){
                for(int k=x0;k<=x1;k++)node(a,c,k,extension,true,wide);
            }
        }
    }
    if(late)for(int j=y0;j<=y1;j++)for(int k=x0;k<=x1;k++)node(a,c,k,j,false,wide);
    static_assert(sizeof(Transfer)==5*lanes*sizeof(float));
    const auto* src=(const float*)&a.layer[0][0];
    struct Entry { I address; F weight; };
    const int compactWidth=right-left+1;
    const int footprintSize=compactWidth*(down-up+1);
    auto interpolate=[&](auto mode)->Transfer{
        constexpr bool compact=decltype(mode)::value;
        I linear[16];
        Entry samples[4*radius*radius];
        int count=0;
        F b=gy-toF(iy);
        F rowX[2];
        const float sharp=refinePressure()?.22f:0.f;
        const bool plate=wide&&orbitalAperture();
        const float blur=plate?.08f:.28f/6*(1-sharp);
        const float tension=plate?.33f:.36f+.14f*sharp;
        // Preserve the cubic's unit gain and exact first moment on both
        // plates. Two staggered x phases serve the four enclosing rows.
        struct Cubic {F w[4];};
        auto weights=[&](F t){
            F x=1-t,y=t;
            F p=wide?x*x*(tension*y-blur*x):.5f*x*x*y;
            F q=wide?y*y*(tension*x-blur*y):.5f*x*y*y;
            return Cubic{{-p,x+2*p-q,y+2*q-p,-q}};
        };
        const Cubic wy=weights(b);
        I col[2][4],origin[2];
        Cubic wx[2];
        for(int j=0;j<2;j++){
            I y=addi(iy,ivec(j));
            F x=gx-.5f*toF(modulo(y,1));
            I base=toI(x);origin[j]=addi(base,ivec(-left-1));
            rowX[j]=x-toF(base);
            wx[j]=weights(rowX[j]);
            for(int i=0;i<4;i++){
                I at=addi(base,ivec(i-1));
                col[j][i]=addi(muli(shr(at,shiftX),5*lanes),modulo(at,beamX-1));
            }
        }
        for(int j=0;j<4;j++){
            I y=addi(iy,ivec(j-1));
            I row=muli(modulo(shr(y,shiftY),lines-1),Beam::cols*lanes*5);
            row=addi(row,muli(modulo(y,beamY-1),beamX));
            const int phase=(j+1)&1;
            I first=addi(origin[phase],muli(addi(y,ivec(-up)),compactWidth));
            for(int i=0;i<4;i++){
                if constexpr(compact)linear[count]=addi(first,ivec(i));
                samples[count++]={addi(row,col[phase][i]),wy.w[j]*wx[phase].w[i]};
            }
        }
        // Cubic weights reproduce smooth gradients, but their negative
        // lobes can subtract an entire sky next to a luminous filament.
        // Fall back continuously to the positive integral on the same
        // four central paths. Its staggered phases agree at every edge.
        auto reconstruct=[&](int ch,auto sample){
            F central[4];
            F value=0;
            for(int j=0;j<16;++j){
                const F tap=sample(j);
                const int x=j%4-1,y=j/4-1;
                if((unsigned)x<2&&(unsigned)y<2)central[2*y+x]=tap;
                value=value+tap*samples[j].weight;
            }
            if(ch==3)return value;
            const F u=central[0]*(1.f-rowX[0])+central[1]*rowX[0];
            const F v=central[2]*(1.f-rowX[1])+central[3]*rowX[1];
            const F base=u*(1.f-b)+v*b;
            const F amount=sat((.90f*base-value)/hi(.000001f,.25f*base));
            return sel(amount>.9999999f,base,mix(value,base,ease(amount)));
        };
        auto sum=[&](int ch){
            return reconstruct(ch,[&](int j){return pickSample(src+ch*lanes,samples[j].address);});
        };
        // A pressure crossing is a distance, and a clear ray carries
        // the far-plane sentinel. Negative cubic sidelobes against that
        // sentinel can invent an occluder at the camera. Use the four
        // positive central weights on the staggered chart in inverse depth.
        auto distanceAt=[&](int i,int j){
            constexpr int stride=2*radius;
            F z=pickSample(src+4*lanes,samples[(radius-1+j)*stride+radius-1+i].address);
            return 1.f/hi(.0000001f,z);
        };
        auto pair=[&](int j){
            return distanceAt(0,j)*(1.f-rowX[j])+distanceAt(1,j)*rowX[j];
        };
        F range=1.f/(pair(0)*(1.f-b)+pair(1)*b);
        if(detail){
            // Estimate the response that the four nearest pressure paths
            // cannot carry. A weighted moment tends to zero at a lattice
            // knot, so refinement never switches across a cell boundary.
            F weight[4]={(1-b)*(1-rowX[0]),(1-b)*rowX[0],b*(1-rowX[1]),b*rowX[1]};
            F power=0,clear=0,second=0;
            for(int i=0;i<4;i++){
                const I address=samples[(radius-1+i/2)*(2*radius)+radius-1+i%2].address;
                F L=sqrtF(hi(0,pickSample(src+lanes,address)));
                F T=pickSample(src+3*lanes,address);
                power=power+weight[i]*L;
                clear=clear+weight[i]*T;
                second=second+weight[i]*(sq(L)+.104f*sq(T));
            }
            *detail=4.f*hi(0,second-sq(power)-.104f*sq(clear));
        }
#if defined(__AVX512F__)
        // Gather the rectangle once per channel if it fits four vectors.
        // The rectangle has at least four rows, so its width is at most
        // sixteen. Repeat the last valid row to pad a partial vector.
        if constexpr(compact){
            I lookup[4];
            struct alignas(64) Plane {int x[64],y[64];};
            struct Offsets {Plane tile[17];};
            static constexpr auto offsets=[](){
                Offsets table{};
                for(int w=1;w<=16;w++)for(int k=0;k<64;k++){
                    table.tile[w].x[k]=k%w;table.tile[w].y[k]=k/w;
                }
                return table;
            }();
            const auto& d=offsets.tile[compactWidth];
            for(int p=0;p<4;++p){
                I x=addi(ivec(left),_mm512_load_si512(d.x+p*16));
                I y=_mm512_min_epi32(addi(ivec(up),_mm512_load_si512(d.y+p*16)),ivec(down));
                I row=muli(modulo(shr(y,shiftY),lines-1),Beam::cols*lanes*5);
                I col=addi(muli(shr(x,shiftX),5*lanes),modulo(x,beamX-1));
                lookup[p]=addi(addi(row,col),muli(modulo(y,beamY-1),beamX));
            }
            // Each local address selects its original chart cell. Keep
            // all sixteen coefficients and the scalar accumulation order.
            auto subset=[&](int ch){
                auto fill=[&](int k){return pickSample(src+ch*lanes,lookup[k]).v;};
                const auto one=fill(0),two=fill(1),three=fill(2),four=fill(3);
                return reconstruct(ch,[&](int j){
                    I i=linear[j];
                    const auto a=_mm512_permutex2var_ps(one,i,two);
                    const auto b=_mm512_permutex2var_ps(three,i,four);
                    return F(_mm512_mask_blend_ps(_mm512_cmpgt_epi32_mask(i,ivec(31)),a,b));
                });
            };
            return {V(hi(0,subset(0)),hi(0,subset(1)),hi(0,subset(2))),sat(subset(3)),range};
        }
#endif
        return {V(hi(0,sum(0)),hi(0,sum(1)),hi(0,sum(2))),sat(sum(3)),range};
    };
#if defined(__AVX512F__)
    if(footprintSize<=64)return interpolate(std::true_type{});
#endif
    return interpolate(std::false_type{});
}
inline Transfer field(Beam& a,const Camera& c,V d,bool wide=false,F* detail=nullptr,F need=1)const{
    F high=maxComp(V(absF(d.x),absF(d.y),absF(d.z)));
    const float overlap=shoulderOfChart();
    F w0=smooth(overlap,0.f,high-absF(d.x));
    F w1=smooth(overlap,0.f,high-absF(d.y));
    F w2=smooth(overlap,0.f,high-absF(d.z));
    Transfer t{V(0),0,0};
    auto add=[&](int face,F weight,F axis,F x,F y){
        auto use=(weight>0)&(need>0);
        if(!any(use))return;
        int which=face+(axis.v[0]<0);
        // Keep the full interpolation footprint of every contributing
        // ray, but avoid extending the reconstruction rectangle to
        // the irrelevant lanes at silhouettes and chart boundaries.
        if(!all(use)){
#if defined(__AVX512F__)
            int first=__builtin_ctz(unsigned(use));
#else
            int first=__builtin_ctz(unsigned(_mm512_movemask_ps(use.v)));
#endif
            axis=sel(use,axis,F(axis.v[first]));
            x=sel(use,x,F(x.v[first]));
            y=sel(use,y,F(y.v[first]));
        }
        F variance=0;
        auto h=resolveChart(a,c,which,axis,x,y,wide,detail?&variance:nullptr);
        if(detail)*detail=*detail+variance*weight;
        t.source=t.source+h.source*weight;
        t.trans=t.trans+h.trans*weight;
        t.depth=t.depth+h.depth*weight;
    };
    add(0,w0,d.x,d.y,d.z);
    add(2,w1,d.y,d.z,d.x);
    add(4,w2,d.z,d.x,d.y);
    F norm=1/(w0+w1+w2);
    if(detail)*detail=*detail*norm;
    return {t.source*norm,t.trans*norm,t.depth*norm};
}

__attribute__((noinline)) void sheetNode(Beam& cache,const Camera& cam,int axis,int z,int kx,int ky,int level,bool* postpone)const{
    const int ax=level*3+axis;
    const int slot=ky&(lines-1),col=kx&255;
    const auto tag=(uint64_t(unsigned(ax))<<56)|(uint64_t(unsigned(z+65536))<<38)|
                   (uint64_t(unsigned(kx))<<19)|unsigned(ky);
    if(cache.row[slot][col]==-1&&cache.sheetTag[slot][col]==tag)return;
    const auto& g=Slab::get();
    const float pitch=g.transverse(level);
    const int bin=3*((kx*beamX)>>4)+5*((ky*beamY)>>4)+3*ax+7*z;

    const auto& f=atmosphere::fields[1];
    bool busy=false;
    const auto schedule=g.tick(cam,level);
    const float valid=schedule.coverage;
    Vec sights[3]{};
    double epochs[3]={};
    float weights[3]={1.f,0.f,0.f};
    F responseDepth[3]={0,0,0};
    int acquired=0;
    auto knot=[&](double when,int count){
        const Vec eye=g.at(cam,bin,when,valid,level);
        epochs[acquired]=when;
        sights[acquired++]=eye;
        // Cull on the same physical four by four rays for either ISA.
        // Changes to a remote thunderstorm cannot invalidate a region
        // of quiet sky. The support includes all escaped-light energy,
        // the scattered voxel box and its leader segments.
        Arcs nearby,overlap;
        if(arcs.volume){
            const double xx=double(kx*beamX-(1<<18)+1.75)*pitch;
            const double yy=double(((ky*beamY)&-4)-(1<<18)+1.5)*pitch;
            const double zz=float(z)*g.slice(level);
            double ux=(axis==0?zz:axis==1?yy:xx)-eye.x;
            double uy=(axis==0?xx:axis==1?zz:yy)-eye.y;
            double uz=(axis==0?yy:axis==1?xx:zz)-eye.z;
            double rr=ux*ux+uy*uy+uz*uz;
            double inv=1./std::sqrt(std::max(1.e-15,rr));
            ux*=inv; uy*=inv; uz*=inv;
            // A corner is within 2.31 pitches of the centre. Inflate
            // the enclosing cone for normalization and float rounding.
            double spread=3.5*pitch*inv;
            for(int j=0;j<arcs.volume;++j){
                const auto& a=arcs.items[j];
                double x=a.at.x.v[0]-eye.x,y=a.at.y.v[0]-eye.y,w=a.at.z.v[0]-eye.z;
                double t=x*ux+y*uy+w*uz,l=x*x+y*y+w*w;
                double r=std::max(a.cell*21.05f,a.radius)+.0001+spread*std::sqrt(l);
                if(spread<1.&&l-t*t>r*r)continue;
                nearby.items[nearby.total++]=a;
                if(j<arcs.count){++nearby.count;nearby.signature|=a.stamp;}
            }
        }
        const auto& group=nearby.support(when,count,overlap,(.5f+.5f*g.shutter)/count+.0001f);
        Fixed::PhotonKey key{f.active,group.signature,kx,6+ax,f.start,f.inverse,
                             when,incidentDate(when),cam.tanHalf,float(ky),float(z),eye.x,eye.y,eye.z};
        // Fitting the angular forecast in physical time retains the first
        // and last pressure state after solver update and between arrivals.
        // Never move the stellar time or the actual discharge response.
        double pressureWhen=when;
        const bool rolling=Fixed::rolling();
        const double support=(.5+.5*g.shutter)/count;
        if(rolling&&valid==1.f&&f.previousActive&&when<f.start+support)
            pressureWhen=std::min(when,double(f.start));
        const float fraction=f.preciseFraction(pressureWhen);
        const bool endpoint=rolling&&!group.count&&
                            (fraction==1.f||(fraction==0.f&&f.previousActive));
        if(endpoint){
            key.active=fraction==1.f?f.active:f.previousActive;
            key.start=0;key.inverse=0;
        }else if(pressureWhen!=when){
            // Distinguish a capped leading-edge sample with active
            // discharge from an unconstrained cell at the same time.
            key.inverse=-key.inverse;
        }
        auto* array=cache.shared?&cache.shared->hold.basis:nullptr;
        if(array&&Slab::pool()){
            // The common forecast cell identifies an actual eye, world
            // position, phase, aperture, light and impulse topology.
            // Opposite pilots can index the same records without any
            // exchange of camera images or shared view orientation.
            auto* primary=SharedBeams::banks();
            if(primary->owner&&Slab::eligible(*primary->owner))
                array=&primary->hold.basis;
        }
        int page=z;
        {
            const unsigned instant=endpoint?unsigned(std::fmod(std::abs(when),32.)*192.):
                                     unsigned(std::clamp(double(when-f.start),0.,32.)*192.);
            page+=int((instant*0x3c6ef35fu)>>24);
            // Turns can move a forecast across an eye cell and back.
            // Retain these distinct physical origins in independent ways.
            auto bits=[](float x){unsigned u; std::memcpy(&u,&x,4); return u;};
            unsigned rotated=(bits(eye.x)*1157695873u)^(bits(eye.y)*17982913u)^(bits(eye.z)*91816733u);
            page+=int((rotated*183331u)>>16);
        }
        return Fixed::Pencil::integrate(array,key,group,kx,ky,page,[&](Fixed::Emission& ray){
            F x,y,h=F(float(z)*g.slice(level));
            for(int i=0;i<lanes;i++){
                int u=kx*beamX+i%beamX-(1<<18),v=ky*beamY+i/beamX-(1<<18);
                x.v[i]=(float(u)+.5f*float(v&1))*pitch;
                y.v[i]=float(v)*pitch;
            }
            V world=axis==0?V(h,x,y):axis==1?V(y,h,x):V(x,y,h);
            V d=norm(world-V(eye));
            const F p=1.732f*cam.tanHalf/cam.h*g.baseWidth;
            Aurelia solve(cam,false);
            solve.lightAtTime(when);
            solve.pressureTime=pressureWhen;
            solve.o=V(eye);
            solve.carried(pressureWhen);
            solve.pressureSlab=true;
            ray.pupil=0;
            solve.pupil=&ray.pupil;
            solve.pressurePitch=g.slope;
            solve.arcs.count=group.count;
            for(int i=0;i<group.count;i++){
                auto& a=solve.arcs.items[i];
                a=group.items[i];a.power=1.f;a.escape=a.albedo;
            }
            auto trace=[&](Transfer& base,Responses& pulses,int axis){
                V color=V(0);
                F depth=100000;
                base=Transfer{V(0),F(1),depth};
                pulses.clear();
                solve.response=&pulses;
                solve.march(d,p,color,depth,&base,nullptr,nullptr,axis);
            };
            // The outer atlas already partitions visibility across all
            // supported axes. Each partition integrates its own fixed
            // pressure planes, including the full lightning response.
            trace(ray.base,ray.pulses,axis);
        },postpone?&busy:nullptr,responseDepth+acquired-1);
    };
    Transfer q;
    int frequency=g.epochs(level)*schedule.divide;
    if(!valid)q=knot(cam.preciseTime(),std::max(2,frequency));
    else if(frequency>0){
        const bool rolling=Fixed::rolling();
        const double t=rolling?cam.preciseTime():std::clamp(double(cam.preciseTime()-f.start),0.,1./f.inverse);
        const double phase=(bin&15)*.0625*schedule.divide;
        const double n=std::floor(t*frequency-phase);
        auto date=[&](double q){
            return rolling?q:f.start+std::clamp(q,0.,1./f.inverse);
        };
        const int support=frequency;
        double a=date((n+phase)/frequency),b=date((n+1+phase)/frequency);
        if(valid<1.f){
            a=cam.preciseTime()+(a-cam.preciseTime())*valid;
            b=cam.preciseTime()+(b-cam.preciseTime())*valid;
        }
        float x=g.phase((cam.preciseTime()-a)/std::max(.000001,b-a));
        if(schedule.child>0.f){
            double c=date((n+.5+phase)/frequency);
            const F u=schedule.child;
            const float v0=g.phase((cam.preciseTime()-a)/std::max(.000001,c-a));
            const float v1=g.phase((cam.preciseTime()-c)/std::max(.000001,b-c));
            F center=u*(v0-v1);
            F left=mix(1.f-x,1.f-v0,u),right=mix(x,v1,u);
            weights[0]=left.v[0];weights[1]=right.v[0];weights[2]=center.v[0];
            // An unweighted subdivision can never contribute even
            // when a transition is active for the other two endpoints.
            auto get=[&](double when,float weight){
                if(weight>0.f)return knot(when,support);
                ++acquired;
                return Transfer{V(0),F(1),F(100000)};
            };
            Transfer l=get(a,left.v[0]);
            if(busy){*postpone=true;return;}
            Transfer r=get(b,right.v[0]);
            if(busy){*postpone=true;return;}
            Transfer middle=get(c,center.v[0]);
            if(!busy)q={l.source*left+r.source*right+middle.source*center,
                         l.trans*left+r.trans*right+middle.trans*center,
                         1.f/(left/hi(.00001f,l.depth)+right/hi(.00001f,r.depth)+center/hi(.00001f,middle.depth))};
        }else if(x==0.f)q=knot(a,support);
        else if(x==1.f)q=knot(b,support);
        else{
            weights[0]=1.f-x;weights[1]=x;
            Transfer left=knot(a,support);
            if(busy){*postpone=true;return;}
            Transfer right=knot(b,support);
            if(!busy)q={mix(left.source,right.source,x),mix(left.trans,right.trans,x),
                         1.f/mix(1.f/hi(.00001f,left.depth),1.f/hi(.00001f,right.depth),x)};
        }
    }else q=knot(Fixed::knot(cam,bin,2),Fixed::rate[2]);
    if(busy){*postpone=true;return;}
    // Recover the local parallax of the pressure witness relative
    // to the chosen focus. Use actual predicted eyes and shutter
    // centroids, including a partially open temporal subdivision.
    {
        const float ox=o.x.v[0],oy=o.y.v[0],oz=o.z.v[0];
        float v[3]={};
        for(int i=0;i<acquired;i++){
            v[0]+=(sights[i].x-ox)*weights[i];
            v[1]+=(sights[i].y-oy)*weights[i];
            v[2]+=(sights[i].z-oz)*weights[i];
        }
        const float centers[]={ox,oy,oz};
        const int ax=(axis+1)%3,ay=(axis+2)%3;
        const float base=z*g.slice(level)-centers[axis];
        F h=base,x,y;
        for(int i=0;i<lanes;i++){
            int u=kx*beamX+i%beamX-(1<<18),w=ky*beamY+i/beamX-(1<<18);
            x.v[i]=(float(u)+.5f*float(w&1))*pitch-centers[ax];
            y.v[i]=float(w)*pitch-centers[ay];
        }
        const F d=sqrtF(x*x+y*y+h*h);
        F projection=q.depth;
        {
            F focus=0;
            for(int i=0;i<acquired;i++)focus=focus+weights[i]*responseDepth[i];
            projection=sel(focus>.001f,1.f/hi(.001f,focus),projection);
        }
        const F scale=mask(1.f-d/hi(projection,.012f),projection<1000.f)*(1.f/pitch);
        const float project=v[axis]/(std::abs(base)<.001f?.001f:base);
        F dx=scale*(v[ax]-project*x),dy=scale*(v[ay]-project*y);
        // The wind carries the clouds between those epochs. Project the way they went onto the same plane.
        if(travel.gyres){
            double dt=0;
            for(int i=0;i<acquired;i++)dt+=(epochs[i]-cam.preciseTime())*weights[i];
            if(std::abs(dt)>1.e-6){
                const F cacheTime=projection;
                V site=o+(axis==0?V(h,x,y):axis==1?V(y,h,x):V(x,y,h));
                const V flow=travel.way(norm(site),u,this->axis,dt);
                V projected=axis==0?V(flow.y,flow.z,flow.x):axis==1?V(flow.z,flow.x,flow.y):flow;
                F a=projected.z/(std::abs(base)<.001f?.001f:base);
                F projective=mask(d/hi(.012f,cacheTime),cacheTime<1000.f)*(1.f/pitch);
                dx=dx+projective*(projected.x-a*x);dy=dy+projective*(projected.y-a*y);
            }
        }
        const float cap=g.limit;
        const F bounded=1.f/sqrtF(1.f+(dx*dx+dy*dy)*(1.f/(cap*cap)));
        dx=dx*bounded;dy=dy*bounded;
        std::memcpy(&cache.residual[slot][col][0][0],&dx,sizeof(F));
        std::memcpy(&cache.residual[slot][col][1][0],&dy,sizeof(F));
    }
    cache.row[slot][col]=-1;
    cache.sheetTag[slot][col]=tag;
    cache.layer[slot][col]=q;
}
__attribute__((noinline)) Transfer sheetPlane(Beam& cache,const Camera& cam,V d,int ax,int z,F weight,int level)const{
    const auto& g=Slab::get();
    const F dir=ax==0?d.x:ax==1?d.y:d.z;
    const F eye=ax==0?o.x:ax==1?o.y:o.z;
    const F at=(float(z)*g.slice(level)-eye)/signCopy(hi(.3f,absF(dir)),dir);
    const V p=o+d*at;
    const float inv=1.f/(g.transverse(level));
    F x=(ax==0?p.y:ax==1?p.z:p.x)*inv;
    F y=(ax==0?p.z:ax==1?p.x:p.y)*inv;
    if(!all(weight>0)){
        int k=0;
        while(k+1<lanes&&!(weight.v[k]>0))++k;
        x=sel(weight>0,x,F(x.v[k])); y=sel(weight>0,y,F(y.v[k]));
    }
    constexpr int offset=1<<18;
    F cx=floorF(x),cy=floorF(y);
    I ix=addi(toI(cx),ivec(offset)),iy=addi(toI(cy),ivec(offset));
    F fx=x-cx,fy=y-cy;
    int x0=(least(ix)-2)>>shiftX,x1=(most(ix)+2)>>shiftX;
    int y0=(least(iy)-1)>>shiftY,y1=(most(iy)+2)>>shiftY;
    // A very oblique packet can span more rows than the rolling
    // scratch. Split the support, never the numerical reconstruction.
    if(y1-y0>=lines||x1-x0>=256){
        bool vertical=y1-y0>=lines;
        const F lane=vertical?cy:cx;
        const int half=vertical?((y0+y1+1)/2)*beamY:((x0+x1+1)/2)*beamX;
        const auto first=lane<float(half-offset);
        Transfer a=sheetPlane(cache,cam,d,ax,z,mask(weight,first),level);
        Transfer b=sheetPlane(cache,cam,d,ax,z,sel(first,F(0),weight),level);
        return {sel(first,a.source,b.source),sel(first,a.trans,b.trans),sel(first,a.depth,b.depth)};
    }
    bool deferred=false;
    auto acquire=[&](bool* later){
        for(int j=y0;j<=y1;j++){
            const F begin=float(j*beamY-offset);
            const auto used=(cy>begin-3.f)&(cy<begin+float(beamY)+1.f)&(weight>0);
            if(!any(used))continue;
            int left=x0,right=x1;
            if(x1-x0>1){
                const I leastX=addi(toI(sel(used,cx,F(65536.f))),ivec(offset-2));
                const I mostX=addi(toI(sel(used,cx,F(-65536.f))),ivec(offset+2));
                left=least(leastX)>>shiftX; right=most(mostX)>>shiftX;
            }
            for(int i=left;i<=right;i++)sheetNode(cache,cam,ax,z,i,j,level,later);
        }
    };
    acquire(&deferred);
    if(deferred)acquire(nullptr);
    const auto* src=(const float*)&cache.layer[0][0];
    struct Term{F w;I i;};
    Term taps[16];
    int count=0;
    F dx=0,dy=0;
    // Bilinearly sample the two-component residual field, then move
    // the cubic support by its first derivative. Keeping the same
    // support avoids a second volume lookup on broad disparities.
    {
        const float* ptr=&cache.residual[0][0][0][0];
        for(int j=0;j<=1;j++){
            I r=addi(iy,ivec(j));
            F u=fx-.5f*toF(modulo(r,1));
            F s=floorF(u),f=u-s;
            const I col=addi(ix,toI(s));
            I row=muli(modulo(shr(r,shiftY),lines-1),256*lanes*2);
            row=addi(row,muli(modulo(r,beamY-1),beamX));
            for(int i=0;i<=1;i++){
                const I q=addi(col,ivec(i));
                const I addr=addi(row,addi(muli(modulo(shr(q,shiftX),255),2*lanes),modulo(q,beamX-1)));
                const F w=(i?f:1.f-f)*(j?fy:1.f-fy);
                dx=dx+w*pickSample(ptr,addr);
                dy=dy+w*pickSample(ptr+lanes,addr);
            }
        }
    }
    auto basis=[&](F f,int i,F delta){
        F x=1-f,y=f;
        F p=x*x*y*g.sharp,q=y*y*x*g.sharp;
        p=p+delta*((x*x-2.f*x*y)*g.sharp);
        q=q+delta*((2.f*x*y-y*y)*g.sharp);
        x=x-delta;y=y+delta;
        if(i<0)return -p;
        if(i>1)return -q;
        return i==0?x+2*p-q:y+2*q-p;
    };
    for(int j=-1;j<=2;j++){
        I r=addi(iy,ivec(j));
        F u=fx-.5f*toF(modulo(r,1));
        F s=floorF(u),f=u-s;
        const I col=addi(ix,toI(s));
        I row=muli(modulo(shr(r,shiftY),lines-1),Beam::cols*lanes*5);
        row=addi(row,muli(modulo(r,beamY-1),beamX));
        const F yWeight=basis(fy,j,dy);
        for(int i=-1;i<=2;i++){
            const I q=addi(col,ivec(i));
            const I addr=addi(muli(modulo(shr(q,shiftX),255),5*lanes),modulo(q,beamX-1));
            taps[count++]={basis(f,i,dx)*yWeight,addi(row,addr)};
        }
    }
    auto sum=[&](int ch){
        F t=0;
        for(int i=0;i<16;i++)t=t+pickSample(src+ch*lanes,taps[i].i)*taps[i].w;
        return t;
    };
    auto depth=[&](int i){return 1.f/hi(.00001f,pickSample(src+4*lanes,taps[i].i));};
    F a=frac(fx-.5f*toF(modulo(iy,1))),b=frac(fx-.5f*toF(modulo(addi(iy,ivec(1)),1)));
    F q=1.f/mix(mix(depth(5),depth(6),a),mix(depth(9),depth(10),b),fy);
    return {V(hi(0,sum(0)),hi(0,sum(1)),hi(0,sum(2))),sat(sum(3)),q};
}
__attribute__((noinline)) Transfer sheetField(Beam& cache,const Camera& cam,V d,F target,F maskWeight)const{
    const auto& g=Slab::get();
    const F a=absF(d.x),b=absF(d.y),c=absF(d.z),m=hi(hi(a,b),c);
    const float edge=shoulderOfChart();
    const F weights[]={smooth(edge,0.f,m-a),smooth(edge,0.f,m-b),smooth(edge,0.f,m-c)};
    Transfer t{V(0),0,0};
    F total=0;
    const V p=o+d*target;
    F span=target*(cam.tanHalf*2.f/cam.h)*(1+g.angular*(1.f-m));
    for(int axis=0;axis<3;++axis){
        F axisWeight=mask(weights[axis],maskWeight>0);
        if(!any(axisWeight>0))continue;
        F last=1;
        for(int level=0;level<6;level++){
            const float end=g.radius(level);
            F next=level==5?F(0):smooth(end*(1-g.margin),end*(1+g.margin),span);
            const F gain=axisWeight*(last-next);
            last=next;
            if(any(gain>0)){
                F z=(axis==0?p.x:axis==1?p.y:p.z)*(1.f/g.slice(level));
                if(!all(gain>0)){
                    int k=0;
                    while(k+1<lanes&&!(gain.v[k]>0))++k;
                    z=sel(gain>0,z,F(z.v[k]));
                }
                const I cell=toI(floorF(z));
                int lo=least(cell),hi=most(cell)+1;
                for(int i=lo;i<=hi;i++){
                    const F w=gain*smooth(.5f+g.edge,.5f-g.edge,absF(z-float(i)));
                    if(!any(w>0))continue;
                    Transfer q=sheetPlane(cache,cam,d,axis,i,w,level);
                    t.source=t.source+q.source*w;
                    t.trans=t.trans+q.trans*w;
                    t.depth=t.depth+q.depth*w;
                    total=total+w;
                }
            }
            if(!any(next>0))break;
        }
    }
    F scale=1.f/hi(total,.000001f);
    return {t.source*scale,t.trans*scale,t.depth*scale};
}


IN_GIANT void integrate(Beam& a,const Camera& c,int x,int y,V d,F pixel,V& color,F& depth)const
#ifdef PART_GIANT
{
    // A fitted footprint over dark pressure columns cannot be applied
    // to the core of a finite star. Its source may still be visible
    // behind more than ten e-foldings of intervening extinction.
    const F peak=maxComp(color);
    if(any(peak>2.f)&&ephemeris::enabled()&&atmosphere::fields[1].valid()){
        const F weight=smooth(2.f,6.f,peak);
        V full=color;
        F z=mask(depth,weight>0.f);
        march(d,pixel,full,z,nullptr,nullptr,nullptr,-1,true);
        if(all(weight>.9999999f)){color=full;depth=z;return;}
        angular(a,c,x,y,d,pixel,color,depth);
        color=sel(weight>.9999999f,full,sel(weight>0,mix(color,full,weight),color));
        depth=sel(weight>.5f,z,depth);
        return;
    }
    angular(a,c,x,y,d,pixel,color,depth);
}
#else
;
#endif
// In the interior, feature size is bounded below by the physical
// humidity and pressure covariance length. An eye displacement shifts
// a feature at ray depth t by e(1/t-1/f). Its angular contrast gradient
// scales with t/sqrt(L0^2+pitch^2*t^2). The minimizer f is therefore
// a ratio of pressure-weighted second and first depth moments.
__attribute__((noinline)) F pressureInterior(V d,F center,F radial2,F start,F fallback)const{
    const auto& g=Slab::get();
    const auto& f=atmosphere::fields[1];
    const float tau=f.preciseFraction(pressureTime);
    const F core=sq(R+bottom)-radial2;
    F end=sel((core>0)&(center>0),center-sqrtF(hi(0,core)),center+sqrtF(hi(0,sq(R+top)-radial2)));
    end=hi(start,end);
    F total=0,first=0,second=0,remain=1;
    F previous=start;
    for(int i=1;i<=9;++i){
        F now=lo(end,start+(.018f*i*i));
        F delta=hi(0,now-previous);
        if(!any((delta>0)&(remain>.0001f)))break;
        F t=.5f*(previous+now);
        V sample=o+d*t;
        F radius=len(sample);
        V n=sample*(1.f/hi(.001f,radius));
        F h=radius-R;
        const auto gas=met::giant<true>(f,tau,n,h-g.ridge,u,v,V(eye));
        const F amount=hi(0,gas.liquid)*smooth(.214f,.184f,h);
        LocalWind w{};met::Tracer sheet{.5f,.5f,0,0};
        auto c=Molecular::column(h,dot(n,axis),w,sheet);
        F extinction=amount*87.f*g.columnLoad+(c.molecule+c.aerosol);
        F x=delta*extinction;
        F w0=mask(remain*(1-sq(sq(transmit(.25f*x)))),remain>.0001f);
        F anchor=previous+delta*(1.f/(2.f+x*(.333333f+.666666f*x/(3.f+x))));
        F weight=w0*(1+g.condensateGain*amount)/(sq(anchor)+g.depthPitch*g.depthPitch);
        total=total+w0;
        first=first+weight*anchor;
        second=second+weight*sq(anchor);
        remain=remain-w0;
        previous=now;
    }
    F raw=second/hi(.00001f,first);
    F focus=hi(start+g.minFocus,raw);
    return mix(fallback,focus,smooth(.018f,.2f,total));
}
// Only choose the projection surface at lower angular frequency.
// Each optical path still resolves the full time-varying C1 volume.
__attribute__((noinline)) F focusAtlas(Beam& cache,V d)const{
    const auto& g=Slab::get();
    const float rate=float(g.atlasN);
    F m=hi(absF(d.x),hi(absF(d.y),absF(d.z)));
    F total=0,moment=0;
    auto chart=[&](int dim,F side,F u,F v){
        F weight=smooth(.058f,0.f,m-absF(side));
        if(!any(weight>0))return;
        int k=0;
        while(k+1<lanes&&!(weight.v[k]>0))++k;
        float sign=side.v[k]>0?1.f:-1.f;
        F inv=sign*rate/hi(.35f,absF(side));
        F x=F(512)+u*inv,y=F(512)+v*inv;
        x=sel(weight>0,x,F(x.v[k]));y=sel(weight>0,y,F(y.v[k]));
        F a=floorF(x),b=floorF(y);
        I ix=toI(a),iy=toI(b);
        int x0=least(ix)>>shiftX,x1=(most(ix)+1)>>shiftX;
        int y0=least(iy)>>shiftY,y1=(most(iy)+1)>>shiftY;
        float cell[8*8];
        if((x1-x0+1)*beamX>8||(y1-y0+1)*beamY>8){
            F center=-dot(o,d),r2=dot(o+d*center,o+d*center);
            F start=hi(0,center-sqrtF(hi(0,sq(R+top)-r2)));
            F exact=pressureInterior(d,center,r2,start,F(g.interior));
            moment=moment+weight*exact;total=total+weight;
            return;
        }
        for(int j=y0;j<=y1;++j)for(int i=x0;i<=x1;++i){
            unsigned tag=(unsigned(1+dim*2+(sign<0))<<20)|(unsigned(i)<<10)|unsigned(j);
            auto& at=cache.moment[(i*119u+j*35u+dim*29u)&127u];
            if(at.tag!=tag){
                F px,py;
                for(int l=0;l<lanes;++l){
                    px.v[l]=float(i*beamX+(l%beamX)-512)/rate;
                    py.v[l]=float(j*beamY+(l/beamX)-512)/rate;
                }
                V dir=norm(dim==0?V(1,px,py):dim==1?V(py,1,px):V(px,py,1))*sign;
                F center=-dot(o,dir),r2=dot(o+dir*center,o+dir*center);
                F start=hi(0,center-sqrtF(hi(0,sq(R+top)-r2)));
                at.value=pressureInterior(dir,center,r2,start,F(g.interior));
                at.tag=tag;
            }
            for(int q=0;q<beamY;++q)
                std::memcpy(cell+((j-y0)*beamY+q)*8+(i-x0)*beamX,
                            ((const float*)&at.value)+q*beamX,sizeof(float)*beamX);
        }
        I addr=addi(ix,muli(iy,8));
        addr=addi(addr,ivec(-x0*beamX-8*y0*beamY));
        F first=mix(pickSample(cell,addr),pickSample(cell+1,addr),x-a);
        F second=mix(pickSample(cell+8,addr),pickSample(cell+9,addr),x-a);
        moment=moment+weight*mix(first,second,y-b);
        total=total+weight;
    };
    chart(0,d.x,d.y,d.z);chart(1,d.y,d.z,d.x);chart(2,d.z,d.x,d.y);
    return moment/hi(.00001f,total);
}
inline void angular(Beam& a,const Camera& c,int x,int y,V d,F pixel,V& color,F& depth)const{
    if(!atmosphere::fields[1].valid()){trace(d,pixel,color,depth);return;}
    const F center=-dot(o,d);
    const V atClosest=o+d*center;
    const F radial2=dot(atClosest,atClosest);
    constexpr float envelope=R+top;
    F chord=sqrtF(envelope*envelope-radial2);
    F start=hi(0,center-chord);
    auto active=(depth>start)&(center+chord>start)&(chord>0);
    if(!any(active))return;
    // Only opaque geometry lying inside a ray segment cuts its transfer.
    // The lower pressure boundary is buried in optically thick gas. A hard
    // change of quadrature near its tangent would draw a moving dark arc.
    // Resolve the *outer* tangent, with a continuous angular shoulder. If
    // the observer is in the volume the incidence can reach zero only at
    // the origin, where the projected footprint also vanishes.
    const F range=(c.w==1920&&c.h==1080)?support(c)*smooth(.0053f,.00855f,(len(o)-envelope)*(2.f*c.tanHalf/c.h)):F(0);
    const F reach=hi(.000002f,hi(center,0)*pixel*(1.640000f*(nx+ny)*envelope)*(1.f-.38f*range));
    const F edge=sq(envelope)-radial2;
    const F silhouette=1-ease(sat((edge/reach-.22f)*1.0f));
    constexpr float chartWidth=0.001215f;
    constexpr float sensorWidth=0.00146f;
    const F resolution=smooth(chartWidth,sensorWidth,pixel*start);
    const bool native=c.w==1920&&c.h==1080&&!a.film.sky.enabled;
    F orbital=native?resolution:F(0);
    // A ray illuminates a longer patch of the pressure surface at
    // grazing incidence. The geometric-mean axis of the projected
    // aperture scales as sqrt(mu) and its short axis as mu. The
    // usable chart support is bounded by these two factors.
    const F cutBase=smooth(.0072f,.0081f,pixel*start);
    F cut=native?cutBase:resolution;
    if(native&&travel.gyres){
        const F mu=sat(chord*(1.f/envelope));
        const F support=density(c,true)*pixel*.5f*sqrtF(mu*sqrtF(mu));
        const F activeWidth=smooth(0.5600000f,0.6920000f,support);
        const F limit=mix(.0072f,0.0137000f,activeWidth);
        const F shoulder=ease(sat((pixel*start-limit)*(1.f/.0009f)));
        cut=sel(activeWidth>0,shoulder,cutBase);
        if(refinePressure()){
            constexpr float horizon=.01390f;
            const F length=mix(.0072f,horizon,smooth(.025f,.14f,mu));
            const F tail=smooth(1.f,1.15f,pixel*start/length);
            cut=lo(cut,tail);
            if(orbitalAperture()){
                // The native sensor takes over for very wide cones. The
                // support is in planet units, including oblique angles.
                // Keep both derivatives zero at either end of the fade.
                cut=smooth(.25f,.75f,hi(cut,smooth(.012f,.0132f,pixel*start)));
                if(survey()){
                    // Resolve the radial support directly at the
                    // silhouette and where the angular cone grows
                    // wider than the scale of a pressure column.
                    F chart=smooth(.02772f,.0759f,mu);
                    cut=mix(cut,smooth(.02444f,.02704f,pixel*start),chart*range);
                }
            }
        }
    }
    if(focused(c)){
        // An uncovered ray always uses direct integration. Keep the
        // overlap between the remaining angular apertures normalized.
        const F a=any(orbital<1.f)?missedWindow(c,d,false):F(0);
        const F b=any(orbital>0.f)?missedWindow(c,d,true):F(0);
        const F gap=(1-orbital)*a+orbital*b;
        if(any(gap>0)){
            cut=mix(cut,1.f,gap);
            orbital=sel(gap>0,sat(orbital*(1-b)/hi(.000001f,1-gap)),orbital);
        }
    }
    const F distant=sel(active,sel(depth<center+chord,F(1),hi(cut,silhouette)),F(1));
    if(!any(distant<1)||c.w>4096){
        const V incident=color;const F hit=depth;
        dense(a.film,c,x,y,d,pixel,start,chord,center,edge,color,depth);
        color=sel(active,color,incident);depth=sel(active,depth,hit);
        return;
    }
    Transfer illum{V(0),F(1),F(100000)},cloud{};
    F carry=0;
    if(Slab::eligible(c)){
        const auto& g=Slab::get();
        F shell=dot(o,o);
        F visible=smooth((R+top)*(R+top),(R+top-.025f)*(R+top-.025f),shell);
        // Keep the true native aperture on narrow lenses. Approaches
        // above the pressure boundary use their normal angular support.
        F near=c.tanHalf<.68f?focusAtlas(a,d):pressureInterior(d,center,radial2,start,F(g.interior));
        F height=near*(2.f*c.tanHalf/c.h);
        F take=smooth(g.windowStart*.77f,g.windowStart,height)*visible;
#ifdef PERI_MOTION
        Vec velocity=c.motion();
        V speed=V(velocity)*1.e-6f;
        F smear=dot(speed,speed)*sq(F(g.exposure));
        // An interior chord may reach high pressure features before its
        // predicted mass centroid. Bound translational reuse by that
        // nearest supported depth to limit overdraw on a fast crossing.
        const F supported=lo(height,(g.minFocus+.066f)*(2.f*c.tanHalf/c.h));
        take=take*smooth(1.44f,.81f,smear/hi(1.e-14f,sq(supported)));
#endif
        take=mask(take,distant<1);
        if(any(take>0)){
            cloud=sheetField(a,c,d,near,take);
            if(!any((take<1)&(distant<1))){
                if(any(active&(distant>0))){
                    V full=color;F hit=depth;
                    dense(a.film,c,x,y,d,pixel,start,chord,center,edge,full,hit,distant);
                    path(d,pixel,color,depth,nullptr,&cloud);
                    color=sel(active,sel(distant<1,mix(color,full,distant),full),color);
                    depth=sel(active&(distant>.5f),hit,depth);
                }else path(d,pixel,color,depth,nullptr,&cloud);
                return;
            }
        }
        carry=take;
    }
    F farVar=0;
    // The finer plate includes the pressure correction in its own
    // quadrature. A second solve on the moving pixel grid would
    // duplicate the illumination and pressure work.
    const bool solve=refinePressure()&&!orbitalAperture()&&any((orbital>0)&(distant<1));
    auto inner=(distant<1)&(orbital<1);
    auto outer=(distant<1)&(orbital>0);
    if(any(inner))illum=field(a,c,d,false,nullptr,mask(1.f,inner));
    if(any(outer))illum=choose(illum,field(a,c,d,true,solve?&farVar:nullptr,mask(1.f,outer)),orbital);
    if(solve){
        // Near a cloud the finite cone already resolves most pressure
        // structure. Allocate direct corrections where the wide sensor
        // projects onto kilometres of illuminated high-altitude cells.
        constexpr float scale=.0038f;
        const F shoulder=smooth(scale,.0072f,pixel*start);
        const F launch=mix(.083f,.022f,shoulder);
        F demand=mask(shoulder*smooth(.55f,2.1f,farVar/sq(launch)),distant<1.f);
        if(any(demand>0)){
            V local(0);F hit=sel(demand>0,F(100000),F(0));
            Transfer exact{V(0),F(1),F(100000)};
            if(native&&(a.film.sensor.active||Fixed::accept(c)))
                exact=centerBeam(a.film,c,x,y);
            else march(d,pixel,local,hit,&exact,nullptr);
            illum=choose(illum,exact,demand*.82f);
        }
    }
    if(any(carry>0))illum=choose(illum,cloud,carry);
    if(any(active&(distant>0))){
        V full=color;F hit=depth;
        dense(a.film,c,x,y,d,pixel,start,chord,center,edge,full,hit,distant);
        path(d,pixel,color,depth,nullptr,&illum);
        color=sel(active,sel(distant<1,mix(color,full,distant),full),color);
        depth=sel(active&(distant>.5f),hit,depth);
    }else path(d,pixel,color,depth,nullptr,&illum);
}

inline void volume(V d,F pixel,V& color,F& depth)const{
    path(d,pixel,color,depth,nullptr,nullptr);
}
// Subdivide a ray at the same optical-depth limits for the cached
// angular transfer and an exact foreground cut. This also applies
// to the long path above a planetary tangent.
inline void path(V d,F pixel,V& color,F& depth,Transfer* store,const Transfer* incoming)const{
    march(d,pixel,color,depth,store,incoming);
}
template<class Schedule=Outer>
inline void march(V d,F pixel,V& color,F& depth,Transfer* store,const Transfer* incoming,
                  const Span* stage=nullptr,int basis=-1,bool stellar=false)const{
    if(stage||incoming||basis>=0){
        traverse<Schedule>(d,pixel,color,depth,store,incoming,stage,basis,stellar);
        return;
    }
    // A clipped ray and an exact outer beam use the same smooth overlap
    // of world planes as the chart. Specialize packets inside one chart.
    const F x=absF(d.x),y=absF(d.y),z=absF(d.z),q=hi(x,hi(y,z));
    const float edge=shoulderOfChart();
    const F weights[]={smooth(edge,0.f,q-x),smooth(edge,0.f,q-y),smooth(edge,0.f,q-z)};
    const bool present[]={any(weights[0]>0),any(weights[1]>0),any(weights[2]>0)};
    if(int(present[0])+int(present[1])+int(present[2])==1){
        int axis=present[0]?0:present[1]?1:2;
        traverse<Schedule>(d,pixel,color,depth,store,incoming,nullptr,axis,stellar);
        return;
    }
    const F scale=1.f/(weights[0]+weights[1]+weights[2]);
    V c(0);F z0=0;
    Transfer joined{V(0),0,0};
    for(int k=0;k<3;++k)if(present[k]){
        // Zero-weight chart lanes cannot affect this component of
        // the angular average or extend its contributing ray segment.
        V part=color;F cut=mask(depth,weights[k]>0.f);
        Transfer temp{V(0),1,depth};
        traverse<Schedule>(d,pixel,part,cut,store?&temp:nullptr,nullptr,nullptr,k,stellar);
        F w=weights[k];
        if(store){
            joined.source=joined.source+temp.source*w;
            joined.trans=joined.trans+temp.trans*w;
            joined.depth=joined.depth+temp.depth*w;
        }else{
            c=c+part*w;
            z0=z0+cut*w;
        }
    }
    if(store)*store=Transfer{joined.source*scale,joined.trans*scale,joined.depth*scale};
    else{color=c*scale;depth=z0*scale;}
}
#if defined(__AVX512F__)
// Only the intercepted eye ray consumes a resolved solar sample.
// Pack these samples across neighboring pressure knots and scatter
// their two scalar responses back in the original eye-ray order.
struct SolarQueue {
    static constexpr int limit=5;
    struct Eye {
        Molecular::Column column;
        AtmosphereSample material;
        F storm,belt,wet,soot,spin;
        F height,solar,other,view,air,cloud,opacity,intercepted;
        F shadow,micro,merged,amount;
        Mask needed;
    };
    Eye eye[limit];
    alignas(64) float packed[34][16*limit];
    int count=0,used=0;
    void append(Mask active,const V& at,F radius,F filter,F projectedWidth,const LocalWind& wind,
                const met::Tracer& sheet,const met::Drift& drift,const Turbulence& local){
        int j=0;
        auto put=[&](F lane){_mm512_mask_compressstoreu_ps(packed[j++]+used,active,lane.v);};
        auto vector=[&](const V& v){put(v.x);put(v.y);put(v.z);};
        vector(at);put(radius);put(filter);put(projectedWidth);
        put(wind.storm);put(wind.front);put(wind.streamline);vector(wind.flow);vector(wind.strain);
        put(sheet.wet);put(sheet.soot);put(sheet.spin);put(sheet.top);
        vector(drift.a);vector(drift.b);vector(drift.foldA);vector(drift.foldB);
        put(local.a);put(local.b);put(local.filament);
        used+=__builtin_popcount(active);
    }
    __attribute__((noinline)) void finish(const Aurelia& owner,const atmosphere::Field& f,float tau,
              F rings,const Backlight& back,const Molecular::Phase& key,
              const Molecular::Phase& amber,V& sum){
        alignas(64) float density[16*limit],lit[16*limit];
        for(int p=0;p<used;p+=16){
            const auto live=Mask((1u<<std::min(16,used-p))-1);
            int j=0;
            auto next=[&](){
                const float* ptr=packed[j++]+p;
                return F(_mm512_mask_loadu_ps(_mm512_set1_ps(*ptr),live,ptr));
            };
            auto vector=[&](){return V{next(),next(),next()};};
            const V at=vector();
            const F radius=next(),filter=next(),projectedWidth=next();
            const LocalWind wind{0,next(),next(),0,next(),vector(),vector()};
            const met::Tracer sheet{next(),next(),next(),next()};
            const met::Drift drift{vector(),vector(),vector(),vector()};
            Turbulence local{next(),next(),next()};
            const auto q=owner.condensate<true,true>(at,at*(1/radius),radius-R,filter,wind,f,tau,sheet,drift,local,0,true,projectedWidth);
            _mm512_store_ps(density+p,q.density.v);
            _mm512_store_ps(lit+p,q.lit.v);
        }
        int p=0;
        for(int k=0;k<count;k++){
            const auto& cell=eye[k];
            const auto maskBits=cell.needed;
            F secondDensity=_mm512_maskz_expandloadu_ps(maskBits,density+p);
            F secondLight=_mm512_maskz_expandloadu_ps(maskBits,lit+p);
            p+=__builtin_popcount(maskBits);
            auto material=cell.material;
            const F upstream=material.lit;
            F second=secondLight*transmit((material.density*.24f+secondDensity*.85f)*(1.13f+1.11f*cell.micro));
            const F locally=hi(.0005f,material.density+secondDensity);
            const F face=(material.density-secondDensity)/locally;
            const F boundary=mask(face*(1.f-cell.merged)*smooth(.005f,.023f,material.density),maskBits);
            const F shadow=sel(maskBits,mix(second,cell.shadow,cell.merged),cell.shadow);
            material.lit=mix(upstream,shadow,cell.amount);
            const LocalWind wind{0,cell.storm,0,cell.belt,0,V(0),V(0)};
            const met::Tracer sheet{cell.wet,cell.soot,cell.spin,0};
            const auto gas=Molecular::radiation(owner.travel,cell.column,material,wind,sheet,cell.height,cell.solar,
               cell.other,rings,back,key,amber,owner.mainPower,owner.rimPower,cell.view,cell.air,
               cell.cloud,cell.opacity,upstream,boundary);
            sum=sum+gas*cell.intercepted;
        }
        count=used=0;
    }
};
#endif
template<class Schedule>
void traverse(V d,F pixel,V& color,F& depth,Transfer* store,
                                       const Transfer* incoming,const Span* stage,int basis,bool stellar)const
#ifdef PART_GIANT
{
    const auto& f=atmosphere::fields[1];
    float tau=f.preciseFraction(pressureTime);
    const F center=-dot(o,d);
    const V atClosest=o+d*center;
    const F radial2=dot(atClosest,atClosest);
    constexpr float envelope=R+top;
    F chord=sqrtF(envelope*envelope-radial2);
    F start=hi(0,center-chord);
    const F core=sq(R+bottom)-radial2;
    F lower=center-sqrtF(core);
    auto opaque=(core>0)&(lower>0)&(lower<depth);
    F end=sel(opaque,lower,lo(depth,center+chord));
    const F origin=start;
    if(stage){
        start=hi(stage->origin,start);
        opaque=opaque&(lower>stage->origin)&(lower<(stage->limit+1.e-7f));
        end=lo(stage->limit,end);
    }
    auto active=(end>start)&(chord>0);
    const bool physical=Molecular::enabled();
    if(stage)active=active&(store->trans>.002f);
    if(!any(active))return;
#if PERI_FIRST_LAYERS == 0
    // A complete angular transfer already includes pressure, both
    // stellar paths, observer shading and participating lightning.
    // Reconstruct only the foreground mask, the far-boundary color
    // and exposure. A hull clipping any cell still traces its ray.
    if(incoming&&!stage&&!store){
        F open=mask(1.f,active);
        V sum=incoming->source*open;
        F remain=open*incoming->trans;
        F first=lo(depth,incoming->depth);
        const F through=mask(remain,opaque&active);
        sum=sum+(physical?V(.000441f,.002116f,.007056f):f.hasDecks()?V(.021f,.046f,.084f):V(.142f,.063f,.049f))*(physical||f.hasDecks()?through*nightfall::left(dot(norm(o+d*lower),key())):through);
        remain=remain-through;
        F shoulder=hi(0,maxComp(sum)-.756f);
        V mapped=sum*((.756f+shoulder/(1+3.33f*shoulder))/(.756f+shoulder));
        V outgoing=physical?Molecular::display(sum,remain,color):mapped+color*remain;
        color=sel(active,outgoing,color);
        depth=sel(active,sel(opaque,lo(first,lower),first),depth);
        return;
    }
#endif
    // Stop only after the remaining unscattered source is below
    // 0.16 of one code value in square-root irradiance. Ordinary
    // diffuse paths retain the historical attenuation criterion.
    F cutoff=.002f;
    if(stellar)cutoff=0x1p-22f/hi(1.f,sq(maxComp(color)));
    F momentA=0,momentB=0;
    Pulse pulse;
    if(arcs.count)pulse.begin(arcs,o,d,start,end,pixel,incoming!=nullptr);
    F mu=lo(dot(d,k),1),range=start,remain=mask(1,active),first=depth;
    V initial=norm(o+d*origin);
    F rings=ringsim::shadow(initial,k,origin*pixel*(1.f/16),mainDisc);
    const bool diurnal=ephemeris::enabled();
    Backlight back{V(0),F(0),F(0)};
    if(diurnal){
        const auto& ring=ringshine::Table::get();
        F primary=ring.read(initial,axis,k);
        F secondary=ring.read(initial,axis,companion);
        F returnFlux=hi(0,(primary*mainPower+secondary*rimPower)*(mainPower+rimPower));
        back.fill=V(.933f,.936f,.978f)*sqrtF(returnFlux);
        F angle=lo(1,dot(d,companion));
        F veil=ringsim::shadow(initial,companion,origin*pixel*(1.f/16),amberDisc);
        back.amber=rimPower*(1-.862f*veil);
        back.specular=.048f/(1.037f-angle)+.09f*sq(angle);
    }
    V sum(0);
    const Molecular::Phase forwardPhase(mu),forwardAmber(lo(1,dot(d,companion)));
    constexpr int firstPass=PERI_FIRST_LAYERS;
    struct Guide {
        F time;
        LocalWind w;
        met::Tracer gas;
        met::Drift drift;
    };
    Guide loSite{},hiSite{};
    F lowerLift=0,upperLift=0;
    auto liftOf=[](const Guide& g){
        const auto& s=g.gas;
        return (.070f*(s.wet-.5f)+.0291f*s.top+.008f*s.spin)*(1.f-.61f*g.w.storm);
    };
    F shear=0;
    // Horizontal pressure and wind tracers vary slowly across the
    // short run of radial samples. Keep each condensate evaluation live.
    // The large-scale pressure fields repeat over a much wider
    // support than condensate. Interpolate the slow wind and humidity
    // on world-anchored, power-of-two groups of the same pressure planes.
    // The local lift, plume density and solar solve retain their own sites.
    static constexpr bool clipPressure=true;
    const bool centered=clipPressure&&travel.gyres;
    constexpr int hop=16;
    const bool guideAir=f.hasPlumes();
    if(stage){
        remain=mask(store->trans,active);
        first=store->depth;
        sum=store->source;
    }
    // The light ray is laterally displaced from the view ray by a
    // few kilometres. Sample the pressure wind on both lines at the
    // same physical knots. The middle of each interval varies smoothly
    // even when a parcel or a slot is first encountered partway in.
    Guide fillLo{},fillHi{};
    int fillBlock=-2*hop;
    // A pressure knot is an intersection with a fixed plane of the
    // planet's coordinate frame. Nearby directions now traverse nearby
    // slices through an updraft, even on a grazing path.
    constexpr float spacing=0.00184f;
    constexpr float optic=50.8f;
    constexpr float advance=0.7f;
    constexpr float cone=0.31f;
    constexpr float factor=0.299f;
    constexpr float cutoff1=0.057f,cutoff2=0.107f,cutoff3=0.312f,
                    cutoff4=0.436f,cutoff5=0.847f,cutoff6=1.2f;
    constexpr float trapBase=0.14f;
    constexpr float trapTop=trapBase+0.0578f;
    constexpr float thinGain=0.329f;
    constexpr float deepBase=-0.08f;
    constexpr float deepLimit=-0.128f;
    constexpr float lowerGain=0.47f;
    // The same plane family is used across a complete chart and all
    // its angular levels. Keep the signed eye coordinate until the last
    // subtraction to retain accuracy for observers already in the gas.
    const F gsel=basis==0?d.x:basis==1?d.y:d.z;
    const F nsel=basis==0?o.x:basis==1?o.y:o.z;
    const F signedEye=sel(gsel<0,-nsel,nsel);
    const F major=hi(.25f,absF(gsel));
    const F inv=1.f/major;
    const F period=spacing*inv;
    auto sample=[&](V m,F at){
        // Do not resolve a horizontal fold narrower than the spacing
        // between guide samples along an oblique ray.
        const F side=.14f*float(hop)*period*len(cross(d,m));
        const auto air=travel.at(m,u,axis,at*pixel,side);
        return Guide{at,travel.gyres?advected(air.gas,air.flow,air.shear):wind(m),air.gas,air.drift};
    };
    const F knotOrigin=(signedEye+start*major)*(1.f/spacing);
    const F base=floorF(knotOrigin*(1.f/hop)-.008f/hop)*float(hop);
    auto radial=[&](F j){return (j*spacing-signedEye)*inv;};
    const F projected=origin*pixel;
    // At a broad aperture the horizontal footprint is not a bound
    // on the support of the solar ray into a rising moist column.
    const F large=travel.gyres?smooth(.0061f,.016f,projected):F(0);
    constexpr float jump=0.02f;
    constexpr float wideNear=0.0051f;
    constexpr float wideFar=0.0105f;
    constexpr float cameraFraction=.152f;
    const F far=smooth(wideNear,wideFar,projected);
    const F sensor=pixel*mix(1.13f,mix(cone,travel.gyres?0.411f:0.701f,far),smooth(.00086f,.00168f,projected));
    const F nearPressure=sel((core>0)&(center<0),center+sqrtF(core),center-chord);
    const F farPressure=sel((core>0)&(center>0),center-sqrtF(core),center+chord);
    // With unresolved angular structure, the projected cone constrains the
    // finest resolvable pressure frequency in addition to the radial grid.
    const F posScale=0.0197f*smooth(.0024f,.008f,projected)
                      +0.0481f*smooth(.0002f,.00138f,projected)
                      +optic*projected+0.116f*smooth(.00105f,.00249f,projected)
                      +jump*smooth(.00196f,.00372f,projected);
    const F visibilityCone=mix(sensor,pixel,cameraFraction);
    // A unit square aperture has variance 1/12 on each axis.
    // Approximate the atmospheric footprint by its RMS radius
    // sqrt(2/12) times 1.12 for pressure interpolation and
    // the transverse solar footprint by sqrt(1/12).
    // Finite radial support already filters the distant plate.
    // Keep fine pressure detail where a coarse transfer would
    // leave the shadow wider than the unresolved condensate.
    const F apertureWeight=smooth(0.00168f,0.0041f,projected);
    const F broad=smooth(0.00865f,0.01225f,projected);
    const F apertureRms=(travel.gyres?0.35207333f:0.457238085f)*apertureWeight*(1.f-broad);
    const F coherence=apertureWeight*(1.f-broad);
    // The filament uses (x + a*y, y - a*x, z). On a
    // square normal to d the mean squared length of its two transformed
    // half-diagonals is side^2/4 times trace(M (I-dd^T) M^T).
    // The band cutoff already includes the lattice pitch.
    // The radial march accounts for slant through the pressure layers.
    const F projectedPitch=travel.gyres?
        broad*pixel*.5f*sqrtF(2.f+filamentTilt*filamentTilt*(1.f+sq(d.z))):F(0);
    const F shadowRms=mix(1.f,0.288675135f,coherence);
    // A wide aperture already integrates over a longer radial span.
    // Couple pressure spacing to the projected support of the advected
    // mode and lower the cost of redundant shadow probes on that span.
    const F radialDemand=smooth(.00015f,.00375f,projected);
    // Spend the saved point correction on the fixed pressure planes.
    // The optical aperture drives all paths, including foreground clips,
    // smoothly restoring the ordinary pitch at smaller footprints.
    F pitch=.8f;
    // The projected pixel is a box in the plane normal to the
    // observer ray. Its side is 2*tanHalf/h and its standard deviation
    // along each axis is one third of the angular pressure footprint
    // sqrt(3)*tanHalf/h. The sum of both variances is therefore 2/9.
    // The path already integrates slant through the pressure planes.
    // Projecting the lens a second time onto a grazing tangent surface
    // washes out the thin upper layers.
    const F apertureVariance=sq(projected)*(2.f/9.f);
    const F screen=stage&&stage->grade>0?
        stage->grade*smooth(.0053f,.00855f,(len(o)-envelope)*pixel)*
        smooth(.032f,.024f,projected):F(0);
    // A wide footprint intercepts enough flux to require a resolved
    // shadow even when the radiance entering one cell is small. Use
    // optical depth for far-side work instead of broadening the filter.
    const F fullPupil=stage&&stage->grade>0?smooth(.0061f,.0095f,projected)*stage->grade:F(0);
    const F radialBudget=orbitalAperture()?mix(1.f,pitch,smooth(.0024f,.0062f,projected)):F(1);
    const F compensation=travel.gyres?mix(1.f,1.26f,radialDemand):F(1);
    const F radialScale=mix(1.f,0.87f,coherence)*
        (travel.gyres?mix(1.f,0.89f,apertureWeight)*mix(1.f,0.560000f,large):F(1));
    const F sensitivity=mix(1.f,4.2f,apertureWeight)*(travel.gyres?mix(1.f,1.12f,radialDemand):F(1));
    // Longest visible path grazes the bottom of the atmosphere.
    // The coarsest pressure support can begin eight cells before entry.
    static_assert(4*((R+top)*(R+top)-(R+bottom)*(R+bottom))<6.60f*6.60f);
    constexpr int limit=int(6.60f/spacing)+hop+8;
#if defined(__AVX512F__)
    SolarQueue backlog;
    const bool packable=physical&&travel.gyres&&!pulse.count&&!pulse.leaders.count&&firstPass==0;
#endif
    // A pressure site has its own integration weight even when its
    // weather and illumination are evaluated alongside other sites.
    struct Parcel {F t,cold,column,mass,left,right,tGuide,firstMoment,integrate,step;};
#if defined(__AVX512F__)
    // Pack the remaining contributing lanes inside one pair of wind
    // guides. Each span in the compact vector belongs to one site.
    struct Batch {
        struct Entry {Mask bits;F at;};
        Entry nodes[8];
        alignas(64) float input[9][16];
        alignas(64) int lanes[16];
        int count=0,used=0,from=0;
        void append(int i,Mask active,F t,F cold,F column,F mass,F left,F right,F tGuide,F firstMoment,F integrate){
            from=i;
            nodes[count++]={active,t};
            int j=0;
            auto put=[&](F value){_mm512_mask_compressstoreu_ps(input[j++]+used,active,value.v);};
            put(t);put(cold);put(column);put(mass);put(left);put(right);put(tGuide);put(firstMoment);put(integrate);
            auto lane=_mm512_setr_epi32(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15);
            _mm512_mask_compressstoreu_epi32(lanes+used,active,lane);
            used+=__builtin_popcount(active);
        }
    } pending;
    // A clipped span at zero aperture grade still uses the original
    // fixed pressure weights. Positive grades and slabs also depend on
    // the current transmission, so resolve those sites immediately.
    const bool tail=packable&&!pressureSlab&&!pupil&&(!stage||stage->grade<=0);
#endif
    auto shade=[&]<bool together>(int i,const Parcel& loaded,auto live,const auto& take) __attribute__((always_inline)){
        const auto& [t,cold,column,mass,left,right,tGuide,firstMoment,integrate,step]=loaded;
        auto vector=[&](V a){return V(take(a.x),take(a.y),take(a.z));};
        auto direction=[&](Molecular::Phase a){
            a.ray=take(a.ray);a.water=take(a.water);a.soot=take(a.soot);return a;
        };
        auto gatherGuide=[&](const Guide& g){
            const auto& w=g.w;const auto& s=g.gas;
            return Guide{take(g.time),LocalWind{take(w.eyeDistance),take(w.storm),take(w.front),
                  take(w.belt),take(w.streamline),vector(w.flow),vector(w.strain)},
                  {take(s.wet),take(s.soot),take(s.spin),take(s.top)},
                  {vector(g.drift.a),vector(g.drift.b),vector(g.drift.foldA),vector(g.drift.foldB)}};
        };
        const V ray=vector(d);
        V pos=o+ray*t;
        F radius=len(pos),h=radius-R;
        V n=pos*(1/hi(.001f,radius));
        F solar=dot(n,k),width=hi(.000018f,t*take(sensor));
        LocalWind w;
        met::Tracer sheet;
        met::Drift drift{V(0),V(0),V(0),V(0)};
        F shape=broadAperture+(aperture-broadAperture)/(1+width/apertureWidth);
        // Pressure varies more slowly in the ice haze above the cold
        // trap and in the deep, well-mixed layers below the condensate.
        F volumeFilter=1.f+0.452f*cold+1.01f*column;
        F blur=take(apertureRms)*(t*take(pixel));
        // The unresolved turbulence filter already contains angular
        // width and finite pressure-step support. Add only the variance
        // left over after the isotropic axial share (one of three axes).
        const F resolved=sq(width*shape),axial=sq(factor*take(period)*mass),coneVariance=sq(blur);
        F variance=resolved+axial+coneVariance;
        if(!together&&stage&&stage->grade>0){
            const F covered=resolved+coneVariance+axial*(1.f/3.f);
            variance=variance+screen*hi(0.f,apertureVariance-covered);
        }
        F filter=sqrtF(variance)*volumeFilter;
        if(travel.gyres){
            const F span=smooth(.049f,.005f,h)*smooth(.007f,.0009f,filter);
            filter=filter*(0.8700000f*mix(1.f,.84f,span));
        }
        const bool moving=travel.gyres&&any(filter<.098f);
        if(together||guideAir){
            auto bridge=[](LocalWind a,LocalWind b,F f){
                return LocalWind{mix(a.eyeDistance,b.eyeDistance,f),mix(a.storm,b.storm,f),
                    mix(a.front,b.front,f),mix(a.belt,b.belt,f),
                    mix(a.streamline,b.streamline,f),mix(a.flow,b.flow,f),mix(a.strain,b.strain,f)};
            };
            const auto lo=gatherGuide(loSite),hi=gatherGuide(hiSite);
            const auto plume=lo.gas.lerp(hi.gas,tGuide);
            const auto windGuide=bridge(lo.w,hi.w,tGuide);
            sheet=plume;w=windGuide;
            if(moving)drift=lo.drift.lerp(hi.drift,tGuide);
            F curve=4*tGuide*(1-tGuide);
            w.streamline=w.streamline+take(shear)*curve;
        }else{
            w=wind(n);
            if(travel.gyres){
                const auto air=travel.at(n,u,axis,filter);
                sheet=air.gas;drift=air.drift;w=advected(sheet,air.flow,air.shear);
            }else sheet=met::Tracer{.5f,.5f,0,0};
        }
        Turbulence local;
        const F companionSun=diurnal?dot(n,companion):F(0);
        // Molecular::radiation has zero direct and diffuse support
        // below both horizons. The shadow gate also has zero daylight.
        const bool needStellar=!physical||!all((solar<-.216f)&(companionSun<-.216f));
        const F projectedWidth=t*take(projectedPitch);
        auto a=condensate<false>(pos,n,h,filter,w,f,tau,sheet,drift,local,0,needStellar,projectedWidth);
        Molecular::Column columnLight;
        F air=a.air,cloud=hi(0,a.density*96.f);
        if(together||physical){
            columnLight=Molecular::column(h,dot(n,axis),w,sheet);
            air=columnLight.molecule+columnLight.aerosol;
            // C1 measures suspended material in fractions of a column
            // with extinction .087 km^-1. Retain the ambient fraction
            // in the parcel when the convective cores are resolved.
            const F stratus=.017f+.034f*smooth(.008f,.130f,h);
            // A narrow beam resolves the clear gaps as well as the
            // denser cores that hold most of a cloud's mass.
            const F core=smooth(.0013f,.00036f,filter);
            // Tenuous ice evaporates first in the dry upper deck. The
            // same pressure profile opens gaps from both sides of a cloud.
            const F high=smooth(.074f,.121f,h);
            const F clear=high*sat(.40f+.76f*(sheet.soot-sheet.wet));
            const F body=hi(0,mix(a.density,a.front,stratus*PhaseLaw::aerosol)-core*(.030f+.18f*high)-.023f*clear);
            cloud=87.f*body*(1.f+1.87f*core*sq(body))*(1.f-.36f*clear)*(1.f-.89f*core*high);
        }
        F opacity=cloud+air;
        F attenuation=f.hasDecks()?sq(sq(transmit(opacity*(integrate*.25f)))):transmit(opacity*integrate);
        F prior=remain;
        V energy=V(0),thermal=V(0);
        bool haveThermal=false;
#if defined(__AVX512F__)
        if constexpr(together){
            alignas(64) float pass[16],before[16];
            _mm512_store_ps(pass,attenuation.v);
            int start=0;
            // Restore the original order of the Beer product and test
            // each stellar or diffuse cutoff on its original ray.
            F liveThrough=remain;
            for(int p=0;p<pending.count;++p){
                auto& site=pending.nodes[p];
                const Mask gate=site.bits;
                F transmit=_mm512_maskz_expandloadu_ps(gate,pass+start);
                const Mask use=gate&(liveThrough>cutoff);
                _mm512_mask_compressstoreu_ps(before+start,gate,mask(liveThrough,use).v);
                liveThrough=sel(use,liveThrough*transmit,liveThrough);
                first=sel(use&(first>site.at)&(liveThrough<.54f),site.at,first);
                start+=__builtin_popcount(gate);
            }
            remain=liveThrough;
            prior=_mm512_maskz_loadu_ps(live,before);
            // Inactive entries already carry exactly zero.
            live=live&(prior>0);
        }
#endif
        F intercepted=prior*(1-attenuation);
        if(together||!store||i>=firstPass){
            F day=smooth(-.16f,.246f,solar)*(1-.73f*take(rings));
            V gas;
            if(!together&&!physical){
                F deep=smooth(.097f,-.031f,h);
                gas=mix(V(.018f,.03f,.056f),V(.536f,.605f,.729f),day);
                gas=gas+V(.955f,.824f,.719f)*(day*.021f/(1.017f-mu));
                gas=mix(gas,V(.241f,.116f,.104f),deep*.74f);
                if(f.hasDecks()){
                    F daylight=day*a.lit;
                    V ice=mix(V(.371f,.417f,.496f),V(.323f,.519f,.882f),smooth(.012f,.177f,h));
                    F rayleigh=.72f*(1+sq(mu));
                    V direct=mix(ice,V(.324f,.488f,.682f),deep)*rayleigh;
                    gas=(direct+V(.986f,.904f,.789f)*(.019f/(1.022f-mu)))*daylight+
                        V(.417f,.503f,.582f)*(day*a.bounce)+V(.008f,.013f,.027f);
                    if(diurnal){
                        const F amber=smooth(-.149f,.209f,companionSun)*back.amber;
                        V rim=V(.782f,.529f,.375f)*(amber*(sel(a.rim<0,a.lit,a.rim)*(.641f+back.specular)+.543f*a.bounce));
                        gas=gas*mainPower+rim+back.fill*(.121f+.291f*(1.f-deep));
                    }
                }
            }
            bool queued=false;
            F boundary=0;
            const F upstream=a.lit;
            auto litCloud=live&(intercepted>0)&(cloud>.0001f);
            if(any(litCloud)){
                // Trace toward the sun through the resolved sub-cell density.
                // Replace the coarse grid's contribution to this segment using
                // the ratio of the two optical depths. The indirect component
                // comes from the shared two-scattering solve.
                if(any(litCloud&(a.density>.005f)&(day>.002f))){
                    const F micro=smooth(.018f,.0015f,width*mix(1.f,0.4400000f,take(large)));
                    // Finite-cone covariance. In a footprint wider than
                    // the physical separation of the two beamlets, use
                    // the conditioned mean optical depth of the shared
                    // parcel. Keep a second displaced sample for every
                    // resolved shadow. The blend has no angular step.
                    F visibilityWidth=hi(width,t*take(visibilityCone));
                    F spread=visibilityWidth*take(shadowRms)*(travel.gyres?0.3200000f:1.f);
                    F merged=smooth(resolvedShadow*1.33f,integratedShadow*1.33f,spread);
                    // Estimate the response of the full physical knot.
                    // Geometry and angular splits may clip its path, but
                    // the source and extinction of the knot are fixed.
                    F support=mass*(right-left);
                    F response=(1.f-sq(sq(transmit(opacity*(support*.25f)))))*
                               smooth(.005f,.023f,a.density);
                    response=response*mix(1.f,day*sat(a.lit+.089f),0.650000f);
                    merged=mix(merged,1.f,smooth(2.35f*0.007050f,0.007050f,response/(take(sensitivity)*mix(1.f,.13f,take(fullPupil)))));
                    // Moment closure of the finite shadow cone. The
                    // least-squares fit uses only local transport variables
                    // from the pressure solution and finite-step extinction.
                    // No camera position, object, world coordinate or shot
                    // identity enters the approximation.
                    const F load=travel.gyres?lo(1.f,a.density):a.density;
                    F loss=+1.570505073f*load
                            +0.373851984f*load*micro
                            -0.762333622f*load*load
                            -0.297244468f*a.front*a.lit
                            +0.137323995f*micro*a.bounce
                            -0.048865349f*solar
                            -0.731098385f*a.front
                            +0.337697664f*a.front*micro
                            -0.3144417f*load*a.lit
                            +0.216904277f*a.front*(h*8.f)
                            -0.059967359f*(h*8.f)*(h*8.f)
                            +0.069490645f*(h*8.f);
                    F penalty=mix(0.94f,1.08f,smooth(.0021f,.0095f,visibilityWidth));
                    F shadow=sat(a.lit*(1.f-penalty*loss));
                    if(travel.gyres)shadow=shadow*transmit(.73f*hi(0,a.density-1.f));
                    const auto needed=litCloud&(a.density>.005f)&(day>.002f)&(merged<1.f);
                    if(any(needed)){
                        V at=pos+k*(.0051f+.0033f*(1-micro));
                        F r=len(at);
                        F shared=smooth(localShadowWidth,sharedShadowWidth,spread*overlapScale);
                        AtmosphereSample nearSun;
                        if(travel.gyres){
                            const int cell=i&-hop;
                            if(cell!=fillBlock){
                                auto lightSite=[&](F knot){
                                    F lm=radial(knot+.5f);
                                    F w=hi(.000018f,lm*sensor);
                                    V pos=o+d*lm+k*(.0051f+.0033f*(1.f-smooth(.018f,.0015f,w)));
                                    return sample(norm(pos),lm);
                                };
                                fillLo=fillBlock+hop==cell?fillHi:lightSite(base+F(cell));
                                fillHi=lightSite(base+F(cell+hop));
                                fillBlock=cell;
                            }
                            const auto a0=gatherGuide(fillLo),a1=gatherGuide(fillHi);
                            F s=sat((t-a0.time)/hi(.000001f,a1.time-a0.time));
                            const auto sunSheet=a0.gas.lerp(a1.gas,s);
                            const auto sunDrift=a0.drift.lerp(a1.drift,s);
                            const LocalWind& l=a0.w;
                            const LocalWind& b=a1.w;
                            LocalWind sunWind{mix(l.eyeDistance,b.eyeDistance,s),mix(l.storm,b.storm,s),
                                mix(l.front,b.front,s),mix(l.belt,b.belt,s),mix(l.streamline,b.streamline,s),
                                mix(l.flow,b.flow,s),mix(l.strain,b.strain,s)};
#if defined(__AVX512F__)
                            if(!together&&packable&&!any((smooth(.116f,-.076f,hi(solar,companionSun-.025f))>0)&live)){
                                const Mask bits=needed;
                                backlog.eye[backlog.count++]={columnLight,a,w.storm,w.belt,sheet.wet,sheet.soot,sheet.spin,
                                    h,solar,companionSun,-dot(d,n),air,cloud,opacity,intercepted,
                                    shadow,micro,merged,mask(smooth(.005f,.023f,a.density),live&(day>.002f)),bits};
                                backlog.append(bits,at,r,filter,projectedWidth,sunWind,sunSheet,sunDrift,local);
                                queued=true;
                            }else
#endif
                                nearSun=condensate<true,true>(at,at*(1/r),r-R,filter,sunWind,f,tau,sunSheet,sunDrift,local,0,true,projectedWidth);
                        }else nearSun=condensate<true>(at,at*(1/r),r-R,filter,w,f,tau,sheet,drift,local,shared,true,projectedWidth);
                        if(!queued){
                            F second=nearSun.lit*transmit((a.density*.24f+nearSun.density*.85f)*(1.13f+1.11f*micro));
                            if(together||physical){
                                const F locally=hi(.0005f,a.density+nearSun.density);
                                const F face=(a.density-nearSun.density)/locally;
                                boundary=mask(face*(1.f-merged)*smooth(.005f,.023f,a.density),needed);
                            }
                            shadow=sel(needed,mix(second,shadow,merged),shadow);
                        }
                    }
                    a.lit=mix(a.lit,shadow,mask(smooth(.005f,.023f,a.density),live&(day>.002f)));
                }
                if(!together&&!physical){
                    V water=illumination(a,w,h,solar,mu,rings,dot(n,axis),back,companionSun);
                    gas=mix(gas,water,mask(cloud/hi(.00001f,opacity),live&(cloud>.0001f)));
                }
            }
#if defined(__AVX512F__)
            if(!together&&backlog.count&&(!queued||backlog.count==SolarQueue::limit))
                backlog.finish(*this,f,tau,rings,back,forwardPhase,forwardAmber,sum);
#endif
            if(together||(physical&&!queued)){
                const Backlight light{vector(back.fill),take(back.amber),take(back.specular)};
                gas=Molecular::radiation(travel,columnLight,a,w,sheet,h,solar,companionSun,take(rings),
                         light,direction(forwardPhase),direction(forwardAmber),mainPower,rimPower,
                         -dot(ray,n),air,cloud,opacity,upstream,boundary);
            }
            if(!together&&pupil){
                const auto& g=Slab::get();
                // Turbulence contributes in proportion to the local
                // condensate and local absorbed power. Accumulate a
                // witness for projected motion separate from hull depth.
                F cloudMix=cloud/hi(.00001f,opacity);
                F weight=intercepted*t*(1.f+g.variance*cloudMix)/(sq(t)+g.coherent*g.coherent);
                momentA=momentA+weight;
                momentB=momentB+weight*t;
            }
            if constexpr(together)energy=gas*intercepted;
            else if(!queued)sum=sum+gas*intercepted;
            if(diurnal&&f.hasDecks()){
                // The sensor's near-IR response falls off as either star
                // climbs. This follows the parcel's local horizon.
                F night=smooth(.116f,-.076f,hi(solar,companionSun-.025f));
                if(any((night>0)&live)){
                    // The strongest thermal gradient is next to the deep
                    // boundary. Integrate its linear term at the optical
                    // interval centroid, retaining the pressure sample
                    // and all geometric and shadow witnesses in place.
                    const F sourceHeight=centered?
                        h+dot(n,ray)*mask(firstMoment/hi(integrate,1.e-7f),integrate>0):h;
                    const V glow=Noctilucent::emission(a,w,sheet,n,sourceHeight,dot(n,axis),night,intercepted,
                                                      integrate,opacity,attenuation,prior,travel.gyres,physical);
                    if constexpr(together){thermal=glow;haveThermal=true;}
                    else sum=sum+glow;
                }
            }
            if(!together&&pulse.count){
                const F length=sel(opacity>.0005f,intercepted/hi(.0005f,opacity),remain*integrate);
                sum=sum+pulse.light(pos,t,hi(t*pixel,.35f*step),length,d,opacity,intercepted,response);
                if(pulse.leaders.count)
                    sum=sum+V(.948f,.932f,1.f)*pulse.conduct(range,range+step,mask(opacity,integrate>0),remain,response);
            }
        }
#if defined(__AVX512F__)
        if constexpr(together){
            alignas(64) float output[6][16];
            auto save=[&](int row,V radiance){
                _mm512_store_ps(output[row],radiance.x.v);
                _mm512_store_ps(output[row+1],radiance.y.v);
                _mm512_store_ps(output[row+2],radiance.z.v);
            };
            // Preserve both roundings in the source addition, including
            // the thermal component at each original pressure knot.
            save(0,energy);if(haveThermal)save(3,thermal);
            int start=0;
            for(int p=0;p<pending.count;++p){
                const auto bits=pending.nodes[p].bits;
                auto channel=[&](int k){return F(_mm512_maskz_expandloadu_ps(bits,output[k]+start));};
                sum=sum+V(channel(0),channel(1),channel(2));
                if(haveThermal)sum=sum+V(channel(3),channel(4),channel(5));
                start+=__builtin_popcount(bits);
            }
        }else
#endif
        {
            remain=remain*attenuation;
            // Zero support means an earlier or coarser knot took this
            // interval. It cannot set a depth witness for a different lane.
            first=sel((integrate>0)&(first>t)&(remain<.54f),t,first);
        }
    };
#if defined(__AVX512F__)
    auto flushParcels=[&]() __attribute__((noinline)){
        if(backlog.count)backlog.finish(*this,f,tau,rings,back,forwardPhase,forwardAmber,sum);
        const int i=pending.from;
        Mask live=(1u<<pending.used)-1;
        const I index=_mm512_maskz_loadu_epi32(live,pending.lanes);
        int j=0;
        auto get=[&](){auto p=pending.input[j++];return F(_mm512_mask_loadu_ps(_mm512_set1_ps(*p),live,p));};
        const F t=get(),cold=get(),column=get(),mass=get(),left=get(),right=get(),tGuide=get(),firstMoment=get(),integrate=get();
        auto take=[&](F a){return F(_mm512_permutexvar_ps(index,a.v));};
        shade.template operator()<true>(i,Parcel{t,cold,column,mass,left,right,tGuide,firstMoment,integrate,0},live,take);
        pending.count=pending.used=0;
    };
#endif
    int stride=1;
    for(int i=0;i<limit;i+=stride){
        stride=1;
        if(i==firstPass){
            if(incoming){
                sum=sum+incoming->source*remain;
                remain=remain*incoming->trans;
                first=lo(first,incoming->depth);
                break;
            }
            if(store&&!stage){sum=V(0);remain=mask(1,active);first=depth;}
        }
#if defined(__AVX512F__)
        if(pending.count&&!(i&(hop-1)))flushParcels();
#endif
        auto live=(remain>cutoff)&(range<end);
        if(!any(live)){
            if(store&&i<firstPass)return;
            break;
        }
        // Clip the first and last cell only. The slow meteorological
        // terms use independent, phase-locked quadrature knots at the
        // centres of fixed groups of cells, even when a hull cuts the interval.
        F knot=base+F(i);
        if(guideAir&&!(i&(hop-1))){
            if(i==0){
                F at=radial(knot+.5f);
                loSite=sample(norm(o+d*at),at);
            }else loSite=hiSite;
            F at=radial(knot+float(hop)+.5f);
            hiSite=sample(norm(o+d*at),at);
            // The same guide endpoints feed every knot in this interval.
            lowerLift=i?upperLift:liftOf(loSite);
            upperLift=liftOf(hiSite);
            // The strongest curvature term along this pressure segment is
            // the displacement of the local stream surface. Evaluate its
            // midpoint once and retain the quadratic remainder. Both ends
            // stay fixed to the shared meteorological samples.
            if(!travel.gyres){
                F half=radial(knot+float(hop/2)+.5f);
                F mid=wind(norm(o+d*half)).streamline;
                shear=mid-.5f*(loSite.w.streamline+hiSite.w.streamline);
            }
        }
        const F site0=radial(knot),site1=radial(knot+1);
        range=hi(start,site0);
        F step=hi(0,site1-range);
        if(!any((step>0)&live))continue;
        step=mask(lo(step,hi(0,end-range)),live);
        const F left=hi(nearPressure,site0);
        const F right=lo(farPressure,site1);
        // Evaluate the uncut physical cell even when a ship or the
        // camera clips its support. Only its Beer path length changes.
        const F t=(left+right)*.5f;
        // Measure the additional physical footprint since entering the
        // gas. A vanishingly narrow beam no longer drops pressure detail
        // merely because its observer starts farther back on that line.
        const F reach=hi(0,t-origin)*pixel*1024.f;
        const F demand=radialBudget*(posScale+advance*reach+(travel.gyres?.037f:0.f)*radialDemand)*radialScale*compensation*pressurePitch*(travel.gyres?1.4f:1.f);
        auto squared=[](float x){return x*x;};
        F elevation=radial2+sq(t-center);
        F tGuide=0;
        if(guideAir){
            // Long-wave condensation height from the same material tracer.
            // Expanding a storm pushes the pressure budget upwards with it.
            tGuide=sat((t-loSite.time)/hi(.000001f,hiSite.time-loSite.time));
            auto dz=mix(lowerLift,upperLift,tGuide);
            elevation=elevation-(2.f*R)*dz*smooth(squared(R-.027f),squared(R+.023f),elevation);
        }
        // Keep full support around the main condensate layer. Far above
        // the cold trap and below the volatile decks the transported gas
        // is much smoother, so the quadrature shares optical support.
        const F cold=smooth(squared(R+trapBase),squared(R+trapTop),elevation);
        const F low=smooth(squared(R+deepBase),squared(R+deepLimit),elevation);
        // Use the altitude of the compressed lower deck to allocate the
        // low-frequency pressure terms. Splitting a ray leaves each
        // parcel with the same physical sampling support.
        const F column=smooth(squared(R+.089f),squared(R-.112f),elevation);
        // When a nearly opaque foreground hides the deeper pressure
        // knots, transfer their remaining optical support continuously
        // to the enclosing pressure cells. Never skip a leader segment.
        F hidden=pressureSlab?.4f*smooth(.16f,.028f,remain)+1.2f*smooth(.028f,.003f,remain):F(0);
        if(stage&&stage->grade>0){
            const F saturated=smooth(.207f,.028f,remain)+.50f*smooth(.028f,.003f,remain);
            hidden=hidden+fullPupil*(1.35f*saturated);
        }
        const F quality=travel.gyres?
            hidden+demand+0.850000f*(.26978f*cold+lowerGain*low+0.1676200f*column):
            demand+thinGain*cold+lowerGain*low+.289f*column;
        // Finer knots retain a fraction of their optical support until
        // the adjacent coarse knot has absorbed the entire interval.
        // Shift mass between nested grids without moving a sample.
        F smooth1=smooth(cutoff1,cutoff2,quality);
        F smooth2=smooth(cutoff3,cutoff4,quality);
        F smooth3=smooth(cutoff5,cutoff6,quality);
        // The extra pressure terms are nonnegative. Only the monotone
        // path demand can prove an entire packet's descendant weights
        // vanish. Never step over a live lightning segment.
        if(!(i&1)&&!pulse.leaders.count&&i>=firstPass&&all(demand>cutoff2+.0001f)){
            stride=2;
            if(!(i&3)&&all(demand>cutoff4+.0001f)){
                stride=4;
                if(!(i&7)&&all(demand>cutoff6+.0001f))stride=8;
            }
        }
        F mass=1.f-smooth1;
        if(!(i&1)){
            mass=mass+2.f*(smooth1-smooth2);
            if(!(i&3)){
                mass=mass+4.f*(smooth2-smooth3);
                if(!(i&7))mass=mass+8.f*smooth3;
            }
        }
        // Each surviving pressure plane owns the projected interval
        // halfway to either neighbour on its own nested grid. Clip the
        // first and last intervals to the ray, including any unsupported
        // tail. Multiplying the clipped fine cell by the coarser stride
        // instead changes the total path as the shell moves past a knot.
        F integrate=step*mass;
        F firstMoment=0;
        if(centered&&!(i&1)){
            auto span=[&](float n,F weight){
                const F jump=n*period,extend=.5f*(jump-period);
                const F a=sel(site1-jump>start,hi(start,site0-extend),start);
                const F b=sel(site0+jump<end,lo(end,site1+extend),end);
                const F length=weight*hi(0.f,b-a);
                firstMoment=firstMoment+length*(.5f*((a-t)+(b-t)));
                return length;
            };
            F q=step*(1-smooth1)+span(2.f,smooth1-smooth2);
            if(!(i&3)){
                q=q+span(4.f,smooth2-smooth3);
                if(!(i&7))q=q+span(8.f,smooth3);
            }
            integrate=mask(q,step>0);
        }
        if(!any((integrate>0)&live)){
            if(pulse.leaders.count)sum=sum+V(.948f,.932f,1.f)*pulse.conduct(range,range+step,F(0),remain,response);
            range=range+step;
            continue;
        }
#if defined(__AVX512F__)
        if(tail){
            Mask slots=live&(integrate>0);
            const int count=__builtin_popcount(slots);
            if(pending.count&&(count>8||pending.used+count>16||pending.count==8)){
                flushParcels();
                live=live&(remain>cutoff);
                slots=live&(integrate>0);
                if(!any(slots)){range=range+step;continue;}
                integrate=mask(integrate,live);
            }
            if(count<=8&&(pending.count||i%hop+stride<hop)){
                pending.append(i,slots,t,cold,column,mass,left,right,tGuide,firstMoment,integrate);
                range=range+step;
                continue;
            }
        }
#endif
        shade.template operator()<false>(i,Parcel{t,cold,column,mass,left,right,tGuide,firstMoment,integrate,step},Mask(live),[](F a){return a;});
        range=range+step;
    }
#if defined(__AVX512F__)
    if(pending.count)flushParcels();
    if(backlog.count)backlog.finish(*this,f,tau,rings,back,forwardPhase,forwardAmber,sum);
#endif
    if(pupil)*pupil=mask(momentA/hi(.0000001f,momentB),momentB>1.e-7f);
    // A pressure horizon has no far-side starlight. A ship in front of it
    // still receives exactly the foreground transfer up to its own depth.
    const F through=mask(remain,opaque&active);
    sum=sum+(physical?V(.000441f,.002116f,.007056f):f.hasDecks()?V(.021f,.046f,.084f):V(.142f,.063f,.049f))*(physical||f.hasDecks()?through*nightfall::left(dot(norm(o+d*lower),key())):through);
    remain=remain-through;
    if(stage){
        opaque=opaque&active;
        store->source=sel(active,sum,store->source);
        store->trans=sel(active,remain,store->trans);
        store->depth=sel(opaque,lo(first,lower),first);
        return;
    }
    if(store){
        store->source=mask(sum,active);
        store->trans=sel(active,remain,F(1));
        store->depth=sel(opaque,lo(first,lower),first);
        return;
    }
    F shoulder=hi(0,maxComp(sum)-.756f);
    V mapped=sum*((.756f+shoulder/(1+3.33f*shoulder))/(.756f+shoulder));
    V outgoing=physical?Molecular::display(sum,remain,color):mapped+color*remain;
    if(stellar&&!physical){
        V energy=mapped*mapped+(color*color)*remain;
        outgoing=Molecular::root(energy);
    }
    color=sel(active,outgoing,color);
    depth=sel(opaque,lo(first,lower),first);
}
#else
;
#endif

struct EclipsingBodies {
    struct Group: radiometry::Neighbours {
        using Base=radiometry::Neighbours;
        using Disc=radiometry::Transit;
        static constexpr int n=24;
        struct Band{float inverse,blocked,weight;};
        int behind=-1;
        V offset;
        Band bands[n];
        float confidence=0,sliver=1;
        void prepare(int id,double t){
            Base::prepare(id,t);
            behind=-1;
            if(!active)return;
            const auto eye=ephemeris::positionSolar(id,t);
            const auto stars=ephemeris::starsSolar(t);
            const auto local=[&](auto q){return eye.local.inverse(q-eye.center);};
            const auto a=local(stars.a),b=local(stars.b);
            const bool second=a.length()<b.length();
            if(black[second])return;
            const auto& lamp=second?system.rim:system.key;
            if(!lamp.count)return;
            const auto d=(second?b:a).unit(),companion=(second?a:b).unit();
            const auto tangent=companion-d*companion.dot(d);
            const double scale=std::sin(lamp.angle);
            const double ratio=std::sin(second?system.key.angle:system.rim.angle)/scale;
            const double distance=tangent.length()/scale;
            if(distance>=1.+ratio||distance+1.<=ratio)return;
            behind=second;
            offset=vec(tangent*(1./std::max(1.e-12,tangent.length())));
            // A disc crossing another source may overlap the planet's
            // silhouette. Integrate the visible part of each sky ring
            // as angle, preserving its limb-darkening weight. The lower
            // bound skips annuli completely covered by the companion.
            constexpr double pi=3.141592653589793;
            const double start=std::asin(std::max(0.,ratio-distance));
            double surviving=0,total=0;
            for(int i=0;i<n;++i){
                const double t=start+(.5*pi-start)*((i+.5)/n);
                const double r=std::sin(t),mu=std::cos(t);
                const double q=(r*r+distance*distance-ratio*ratio)/std::max(1.e-14,2*r*distance);
                const double h=std::acos(std::clamp(q,-1.,1.))/pi;
                const double w=r*mu*(Disc::base+Disc::limb*mu);
                bands[i]={float(1./r),float(h),float(w)};
                surviving+=w*(1.-h);total+=w;
            }
            if(!(surviving>1.e-12)){behind=-1;return;}
            for(auto& q:bands)q.weight=float(q.weight/surviving);
            const double dark=1.-surviving*(.5*pi-start)/(n*(.5-Disc::limb/6.));
            confidence=float(std::clamp(dark*64.,0.,1.));
            sliver=float(std::clamp(1.-16.*std::max(0.,ratio-distance),0.,1.)*(surviving/total));
        }
        F blocked(F p,F theta)const{
            auto partial=(p>.0000001f)&(p<.9999999f);
            if(!any(partial))return p;
            const F x=radiometry::JointTransit::coordinate(p);
            F sum=0,recovered=0;
            for(const auto& q:bands){
                const F alpha=Disc::arc(lo(1.f,hi(-1.f,x*q.inverse)));
                const F beta=q.blocked;
                const F limit=2*lo(alpha,beta);
                const F edge=alpha+beta;
                const F lower=lo(limit,hi(0.f,edge-theta));
                const F upper=lo(limit,hi(0.f,edge+theta-2.f));
                const F both=(lower+upper)*.5f;
                sum=sum+q.weight*hi(0.f,1.f-edge+both);
                recovered=recovered+q.weight*(1.f-alpha);
            }
            // Near a grazing conjunction the visible-source estimate
            // approaches the original, exactly integrated transit.
            const F corrected=sum+(p-recovered*sliver)*hi(0.f,1.f-8.f*(1.f-sliver));
            return sel(partial,sat(mix(p,corrected,confidence)),p);
        }
        V light(V point,bool second)const{
            const V visible=Base::light(point,second);
            if(behind!=int(second))return visible;
            const F amount=visible.x+visible.y+visible.z;
            if(!any((amount>.0000001f)&(amount<2.9999999f)))return visible;
            const auto& lamp=second?system.rim:system.key;
            const V axis=norm(lamp.position-point);
            auto chord=[&](int i){
                const V centre=lamp.body[i].centre-point;
                return centre-axis*dot(centre,axis);
            };
            V track=chord(0);
            for(int i=1;i<lamp.count;++i){
                const auto& b=lamp.body[i];
                const V one=Air::globe(b,b.centre-point,axis,lamp.angle);
                const F total=one.x+one.y+one.z;
                track=sel((total>0.f)&(total<3.f),chord(i),track);
            }
            const F c=dot(track,offset)/sqrtF(hi(1.e-14f,dot(track,track)));
            const F theta=Disc::arc(lo(1.f,hi(-1.f,c)));
            return {blocked(visible.x,theta),blocked(visible.y,theta),blocked(visible.z,theta)};
        }
    };
    using Beams=Group::Beams;
    const Group* entry=nullptr;
    bool partial[2]{};
    F light[2]={F(1),F(1)};
    static int variant(){
        static const int mode=[](){
            const char* p=std::getenv("PERI_GAS_TRANSIT");
            return p&&*p>='1'&&*p<='3'&&!p[1]?*p-'0':0;
        }();return mode;
    }
    static const Group* table(double solar){
        if(!variant()||!ephemeris::enabled()||!ephemeris::travelling()||!ephemeris::compact())return nullptr;
        // A pressure observer may share its physical origin and evaluate
        // both sources at a separate affine solar instant. Cache only the
        // actual argument to the star and planet ephemerides.
        static thread_local struct History {Group entries[16];unsigned last=0;} history;
        auto& table=history.entries;
        auto active=[](const Group& q){return q.active?&q:nullptr;};
        auto& current=table[history.last];
        if(current.system.valid&&current.system.date==solar)return active(current);
        for(unsigned j=0;j<16;++j){
            if(table[j].system.valid&&table[j].system.date==solar)return active(table[history.last=j]);
        }
        history.last=(history.last+1)&15;
        auto& q=table[history.last];
        q.prepare(1,solar);
        return active(q);
    }
    // The projected limb varies on the penumbra scale, normally many
    // pressure layers. Sample its transfer on every eighth world plane
    // and illuminate each gas parcel using its own position between them.
    // The transport cache belongs to one ray and one physical source date.
    bool interpolate=false,unlit=false;
    int cached=-100;
    Beams left,right;
    template<class Ray>
    inline Beams visible(V pos,V o,V d,F t,F base,int i,Ray radial){
        if(!interpolate||(!partial[0]&&!partial[1]))return at(pos);
        constexpr int interval=8;
        const int phase=i&-interval;
        const F first=base+F(phase)+.5f;
        const F t0=radial(first);
        const F t1=radial(first+float(interval));
        if(cached!=phase){
            left=cached+interval==phase?right:at(o+d*t0);
            right=at(o+d*t1);
            cached=phase;
        }
        const F s=sat((t-t0)/hi(.000001f,t1-t0));
        return {mix(left.key,right.key,s),mix(left.rim,right.rim,s)};
    }

    void begin(double date,V origin,V direction,F start,F end,F period){
        entry=table(date);
        if(!entry)return;
        // Up to eight 1.84 km cells along an axis whose minimum absolute
        // directional cosine is 1/4. The end cell may cover a clipped ray
        // even at a pressure plane outside the geometric interval.
        const V at=origin+direction*(.5f*(start+end));
        interpolate=variant()==3;
        const F length=absF(end-start)+(interpolate?hi(.120f,20.f*period):F(.120f));
        for(int j=0;j<2;j++)
            partial[j]=variant()==2||!entry->column(at,length,j!=0,light[j]);
        if(!partial[0]&&!partial[1]){
            if(all((light[0]>0.f)&(light[1]>0.f)))entry=nullptr;
            else if(interpolate&&all((light[0]<.5f)&(light[1]<.5f)))unlit=true;
        }
    }
    Beams at(V position)const{
        auto value=[&](int j){
            return partial[j]?entry->light(position,j!=0):V(light[j],light[j],light[j]);
        };
        return {value(0),value(1)};
    }
};
