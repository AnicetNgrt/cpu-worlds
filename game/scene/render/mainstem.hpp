#pragma once
// Included by trunks.hpp in peri::geo::hydro::trunks. The solver below
// is evaluated once per active escarpment in a survey window. All travel
// coordinates share the gauge chord, even on a curved reach.
struct Spill {
    double at,skew,bow,invR,extent,feather;
    double Q,speed,pool,duration,run,join,drop,approach,tail,mix,radius,strength;
    // Uniform cubic strips. Centres j=3..35 have their entire
    // support in the open interval [−radius,+radius]. Each unit
    // ordinate integrates to radius/18 metres on this cross-section.
    static constexpr int count=40;
    float lip[count]{},flight[count]{},charge[count]{},rib[count]{};
    // A material coordinate y names one released strip. In the
    // converging section Y=(1-a)y/(1+b y/R). The envelope and its
    // derivative vanish at both gauges. |b|<a guarantees that neither
    // edge can expand past the surveyed guard, and all labels retain
    // their ordering. The centre follows the authoritative meander.
    double squeeze=0,tilt=0,lean=0,stop=1.;
    template<class T> T strain(T t)const{
        using C=std::conditional_t<std::is_same_v<T,double>,double,float>;
        T f=4.f*t*(1.f-t);
        return C(squeeze)*f*f*(1.f+C(tilt)*(2.f*t-1.f));
    }
    template<class T> T strainRate(T t)const{
        using C=std::conditional_t<std::is_same_v<T,double>,double,float>;
        T f=4.f*t*(1.f-t);
        return C(squeeze)*f*(8.f*(1.f-2.f*t)*(1.f+C(tilt)*(2.f*t-1.f))+C(2.*tilt)*f);
    }
    template<class T> T across(T t,T y)const{
        using C=std::conditional_t<std::is_same_v<T,double>,double,float>;
        T a=strain(t);
        return (1.f-a)*y/(1.f+C(lean/radius)*a*y);
    }
    double turnAt(double t,double y)const{
        double z=y*(lean/radius),bottom=1.+strain(t)*z;
        return -y*(1.+z)*strainRate(t)/(bottom*bottom);
    }
    double areaAt(double t,double y)const{
        double a=strain(t),bottom=1.+a*y*(lean/radius);
        return (1.-a)/(bottom*bottom);
    }
    double read(const float* table,double across)const{
        const double a=std::clamp(18.+across*(18./radius),0.,36.);
        const int i=int(a);
        const double x=a-i,y=1.-x;
        const double w0=y*y*y/6.,w3=x*x*x/6.;
        const double w2=1./6.+.5*x*(1.+x*y),w1=1.-w2-w0-w3;
        return (w0*table[i]+w1*table[i+1])+(w2*table[i+2]+w3*table[i+3]);
    }
    double start(double across)const{return read(lip,across);}
    double runAt(double across)const{return read(flight,across);}
    double velocity(double across)const{return runAt(across)*(speed/run);}
    double qAt(double across)const{return read(charge,across);}
    double aperture(double across)const{
        double q=std::clamp(qAt(across)*(2.*radius/(.042*Q)),0.,1.);
        return std::sqrt(q)*(1.5-.5*q);
    }
    double tangent(double across)const{
        const double a=std::clamp(18.+across*(18./radius),0.,36.);
        const int i=int(a);
        const double x=a-i,y=1.-x;
        return (18./radius)*(.5*y*y*(lip[i+1]-lip[i])+
            (1.-.5*(y*y+x*x))*(lip[i+2]-lip[i+1])+.5*x*x*(lip[i+3]-lip[i+2]));
    }
};
// A gauge ending inside a reservoir can lie a full reach beyond
// its actual shoreline. Survey the migrated bed on that chord. A
// submerged pair estimates the first stable receiving cross section.
// Keep the original route through the reservoir for downstream mass,
// but spend exposed head only as far as the physical waterline.
inline float receiving(const Gauge& p,const Gauge& q,double length,const Curve* bend,unsigned key=0){
    if(q.mouth||q.speed!=0.||p.speed<=0.||p.h<=q.h||q.h<=0.||p.source)return 1.f;
    // Adjacent windows often end at one of the same receiving bays.
    // Like a surveyed spill, the terminal fraction is map-immutable.
    struct End {unsigned key;float stop;};
    static thread_local End table[256];
    auto& previous=table[((key/words)*0x9e3779b9u)>>24];
    if(key&&previous.key==key)return previous.stop;
    const auto a=p.p,b=q.p;
    const double ex=(b[0]-a[0])/length,ey=(b[1]-a[1])/length,ez=(b[2]-a[2])/length;
    const double nx=a[1]*ez-a[2]*ey,ny=a[2]*ex-a[0]*ez,nz=a[0]*ey-a[1]*ex;
    const double unit=1./std::sqrt(nx*nx+ny*ny+nz*nz);
    const double depth=std::min(12.,p.flux/(2.*p.r*std::max(.22,p.speed)));
    const double buffer=.28+.175*depth;
    double stage=1.,prior=0.;
    constexpr int n=24;
    for(int i=0;i<=n;++i){
        const double t=double(i)/n,s=bend?bend->transverse(t)*unit:0.;
        double x=a[0]+t*(b[0]-a[0])+nx*s;
        double y=a[1]+t*(b[1]-a[1])+ny*s;
        double z=a[2]+t*(b[2]-a[2])+nz*s;
        const double scale=R/std::sqrt(x*x+y*y+z*z);
        x*=scale;y*=scale;z*=scale;
        const auto pool=basin::get(x,y,z,lithosphere::steer(x,y,z));
        double inlet=0.;
        if(pool.head>0.&&std::abs(pool.head-q.h)<1./1024.){
            const double under=std::floor((q.h+sea-datum<true>(x,y,z))*256.+.5)/256.;
            inlet=fade(under/buffer);
        }
        if(i>0)stage=std::min(stage,1.-(1.-(i-1.)/n)*prior*inlet);
        prior=inlet;
        if(stage<=t)break;
    }
    const double space=std::max({.083,3.*depth/length,(p.h-q.h)/(.82*length)});
    const float stop=float(std::min(1.,std::max(stage,space)));
    if(key)previous={key,stop};
    return stop;
}
// Every solved section depends only on the immutable upstream gauge
// and the loaded terrain. Adjacent survey windows and output widths
// reuse those exact physical coefficients. A collision simply falls
// through to the same direct solve.
struct SurveyedSteps {
    struct Entry {uint32_t key;Spill value;};
    static constexpr unsigned size=8192;
    std::atomic<Entry*> data[size]{};
    ~SurveyedSteps(){for(auto& x:data)delete x.load(std::memory_order_relaxed);}
    static unsigned slot(unsigned key){return ((key/words)*0x9e3779b9u)>>19;}
    const Spill* read(unsigned key)const{
        const unsigned p=slot(key);
        for(unsigned j=0;j<3;j++){
            auto* x=data[(p+j)&(size-1)].load(std::memory_order_acquire);
            if(!x)break;
            if(x->key==key)return &x->value;
        }
        return nullptr;
    }
    void publish(unsigned key,const Spill& k){
        const unsigned p=slot(key);
        std::unique_ptr<Entry> fresh;
        for(unsigned j=0;j<3;j++){
            auto& target=data[(p+j)&(size-1)];
            Entry* item=target.load(std::memory_order_acquire);
            if(!item){
                if(!fresh){
                    fresh.reset(new(std::nothrow) Entry{key,k});
                    if(!fresh)return;
                }
                if(target.compare_exchange_strong(item,fresh.get(),std::memory_order_acq_rel,std::memory_order_acquire)){
                    fresh.release();
                    return;
                }
            }
            if(item->key==key)return;
        }
    }
};
inline SurveyedSteps surveyed;
inline uint16_t overflow(std::vector<Spill>& spills,const Gauge& p,const Gauge& q,
                         double length,const Curve* bend,double nx,double ny,double nz,double stop=1.,unsigned key=0){
    length*=stop;
    const double dh=p.h-q.h;
    if(dh<=.10*length||dh<=4.5||p.source||q.mouth||!(p.speed>0.||q.speed>0.))return 0;
    if(key)if(const Spill* saved=surveyed.read(key)){
        if(spills.size()>=65535)throw std::runtime_error("too many river steps in one survey");
        spills.push_back(*saved);
        return uint16_t(spills.size());
    }
    const double gravity=9.81,half=.5*(p.r+q.r);
    const double critical=std::cbrt(gravity*p.flux/(2.*half)),depth=critical*critical/gravity;
    const double gate=fade((dh/length-.10)/.116)*fade((dh-4.5-2.25*depth)/(2.+1.6*depth))*
                      fade(((p.rock-q.rock)/dh-.14)/.46);
    if(!(gate>0.))return 0;
    // The brink loses hydrostatic pressure. A steep incoming stream can
    // retain more momentum than the critical section would supply. Do not
    // accelerate it past the available head or out of this surveyed span.
    const double launch=std::min(1.86*critical,std::max(critical/.715,.78*p.speed));
    const double pool=critical*(.31+.25*depth/(depth+.12*dh));
    const double setup=.5*std::max(0.,launch*launch-p.speed*p.speed)/gravity;
    const double returnHead=.5*std::max(0.,q.speed*q.speed-pool*pool)/gravity;
    const double approach=std::min(.21*dh,setup+.44*depth);
    const double tail=std::min(.24*dh,returnHead+.36*depth);
    const double drop=dh-approach-tail;
    // Vertical velocity grows as g t up to the submerged roller. Its
    // final cubic envelope tends to rest with zero acceleration. Integrate
    // it analytically so the profile reaches the receiving gauge exactly.
    const double join=.91-.24*depth/(depth+.085*drop),s=1.-join;
    const double duration=std::sqrt(drop/(gravity*(.5*join+.15*s*s)));
    const double speed=std::min(launch,.60*length/duration),run=speed*duration/length;
    // Three measured sections locate the rock break. A sharp fall in
    // bed height gets more authority than deep, slowly varying fill.
    // The fraction of rock still supporting the upper ledge separates
    // a receding lip from one protruding over the receiving plain.
    auto location=[&](double lateral){
        double last=0.,area=0.,mass=.075*dh*dh,moment=.5*mass;
        for(int i=0;i<=8;++i){
            const double phase=double(i)/8.,t=phase*stop;
            const double y=lateral+(bend?bend->transverse(t):0.);
            const double x=p.p[0]+t*(q.p[0]-p.p[0])+y*nx;
            const double v=p.p[1]+t*(q.p[1]-p.p[1])+y*ny;
            const double z=p.p[2]+t*(q.p[2]-p.p[2])+y*nz;
            const double rock=std::floor((datum<true>(x,v,z)-sea)*256.+.5)/256.;
            area+=(i==0||i==8?.0625:.125)*fade((rock-q.h)/dh);
            if(i){
                const double change=std::max(0.,last-rock);
                const double weight=change*change/(1.+change/(.34*dh));
                moment+=weight*(phase-.0625);mass+=weight;
            }
            last=rock;
        }
        return .70*(moment/mass)+.30*area-.54*run;
    };
    const double centre=location(0.),left=location(-.8*half),right=location(.8*half);
    const double margin=.125*(1.-run),room=.21*(1.-run);
    const double at=std::clamp(centre,margin+room,1.-run-margin-room);
    const double tilt=.5*(right-left),bow=.5*(right+left)-centre;
    const double scale=std::min(1.,std::min(room,.68*half/length)/(std::abs(tilt)+std::abs(bow)+1.e-12));
    // The dry bank returns to the surveyed grade outside the
    // contracting throat. Limit the normal span on either side to
    // the support of the same invertible transverse deformation.
    const double extent=.965*std::min(p.r,q.r);
    const double bank=std::min(1.36*extent,0.76*extent+0.18*length);
    if(spills.size()>=65535)throw std::runtime_error("too many river steps in one survey");
    spills.push_back({at,tilt*scale,bow*scale,1./half,extent,1./bank,
        p.flux,speed,pool,duration,run,join,drop,approach,tail,gate,
        .965*std::min(p.r,q.r),4.*fade((half/length-.05)/.55)});
    Spill& k=spills.back();
    // Survey a transect on either side of the migrating crest. The
    // curvature of the ledge resists retreat on ribs and focuses flow
    // in the neighbouring notches. No station-specific random stream.
    constexpr int n=Spill::count;
    const double pitch=k.radius/18.;
    double rock[n]{},bed[n]{},water[n]{},chip[n]{};
    // The predicted wetted contraction already moves the contact
    // points upstream of the crest. Survey that throat before applying
    // the small additional correction from the solved flux centroid.
    const double bankBias=.47*(q.bias-p.bias)+.48*k.skew*length/k.radius;
    k.squeeze=gate*std::min(.235,.15*length/k.radius);
    k.tilt=std::clamp((p.r-q.r)/half,-.52,.52);
    k.lean=-.84*bankBias/(.49+std::abs(bankBias));
    for(int j=1;j<=37;j++){
        const double y=(j-19.)*pitch,label=2.*fade(.5+.5*y*k.invR)-1.;
        const double t=at+label*(k.skew+label*k.bow);
        auto level=[&](double x){
            x*=stop;
            const double b=k.across(x,y)+(bend?bend->transverse(x):0.);
            const double px=p.p[0]+x*(q.p[0]-p.p[0])+b*nx;
            const double py=p.p[1]+x*(q.p[1]-p.p[1])+b*ny;
            const double pz=p.p[2]+x*(q.p[2]-p.p[2])+b*nz;
            return std::floor((datum<true>(px,py,pz)-sea)*256.+.5)/256.;
        };
        double d=std::min(.061,.61*pitch/length);
        rock[j]=.5*(level(t-d)+level(t+d));
    }
    // A transverse ramp can tilt a brink without making a second
    // river. Use finite differences over one and two cells to measure
    // local hard and soft zones. A flat ledge keeps a single thread.
    // The thin water layer can shear small asperities but cannot
    // average over separate ribs. Compare the rock's level at a
    // depth-sized contact with its ledge-scale trend. Incomplete
    // support at a sidewall uses the same weighted plane fit.
    const double ratio=depth/(depth+pitch);
    const double fine=2+4*ratio,wide=2.45*fine;
    auto reliefAt=[&](int j,double width){
        double m=0.,x=0.,xx=0.,z=0.,zx=0.;
        for(int i=1;i<=37;i++){
            const double t=double(i-j)/width;
            if(std::abs(t)>=1.)continue;
            const double d=1.-t*t,w=d*d,value=rock[j]-rock[i];
            m+=w;x+=w*t;xx+=w*t*t;z+=w*value;zx+=w*value*t;
        }
        return (z*xx-zx*x)/(m*xx-x*x);
    };
    // Fine rock joints superimposed on the bedform can cleave a
    // continuous lip. Scale their influence by the surveyed roughness
    // relative to the available hydraulic depth.
    double square=.042*depth*depth;
    for(int j=3;j<=35;j++){
        const double rib=reliefAt(j,wide)-.97*reliefAt(j,fine);
        const double joint=rock[j]-.5*(rock[j-1]+rock[j+1])+
                           .35*(rock[j]-.5*(rock[j-2]+rock[j+2]));
        chip[j]=rib+joint*(1.9*(1.45-.9*ratio));
        square+=chip[j]*chip[j];
    }
    const double rough=std::sqrt(square/33.)+.012;
    double eta=0.;
    for(int j=3;j<=35;j++){
        const double y=double(j-19)/17.,y2=y*y;
        const double relief=chip[j]/(rough+.33*std::abs(chip[j]));
        const double rib=2.38*relief+(2.2+.63*relief)*y2*y2;
        bed[j]=rib;
    }
    // A mapped thalweg must feed the next gauge. A finite erosion
    // limit on its connecting saddle leaves that stream open even if
    // a deeper side notch would have captured all of the supply.
    double deepest=bed[3];
    for(int j=4;j<=35;j++)deepest=std::min(deepest,bed[j]);
    for(int j=3;j<=35;j++){
        const double offset=j-19.;
        bed[j]=std::min(bed[j],deepest+.58+.21*offset*offset);
        eta+=bed[j];
    }
    // Solve the hydrostatic head at which the integral of critical
    // discharge sqrt(g)*depth^(3/2) is Q. A power-dependent recession
    // deepens the notches. Redistribute on the exposed ledge after each
    // pass; the final normalization preserves the entire upstream flux.
    double sum=0.;
    for(int phase=0;phase<3;phase++){
        eta=phase?eta:eta/33.+1.2;
        for(int iter=0;iter<7;iter++){
            sum=0.;
            double line=0.;
            for(int j=3;j<=35;j++){
                double depth=std::max(0.,eta-bed[j]);
                const double root=std::sqrt(depth);
                sum+=root*depth;line+=root;
                water[j]=depth;
            }
            if(iter<6)eta+=(36.-sum)/(1.5*std::max(1.,line));
        }
        if(phase<2)for(int j=3;j<=35;j++)
            bed[j]-=.38*water[j]/(.62+water[j]);
    }
    // The local horizontal throw follows critical speed at release.
    // Constrain the moving crest and the toe between their two gauges,
    // with finite along-bank slope and nonzero room for the roller.
    double begin[n]{},end[n]{};
    for(int j=3;j<=35;j++){
        const double y=(j-19.)*pitch,label=2.*fade(.5+.5*y*k.invR)-1.;
        const double h=water[j];
        const double rate=h*std::sqrt(h)/sum;
        const double retreat=std::min(.68*k.radius/length,.29*(1.-run))*(1.-2.4*h/(.92+h));
        const double width=std::min(.68,run*std::sqrt(.36+.64*std::min(2.32,h)));
        begin[j]=std::clamp(at+label*(k.skew+label*k.bow)+retreat,.075,.925-width);
        end[j]=begin[j]+width;
        k.charge[j]=float(rate*p.flux/pitch);
        // Only rock above the solved head can form a dry ridge.
        // Limit its projection to one critical depth where pressure
        // clears the lip. A flowing strip receives no extra lift.
        const double excess=std::max(0.,bed[j]-eta);
        k.rib[j]=float(std::min(.09*drop,depth*excess/(1.+excess)));
    }
    // An exposed rib must have flowing openings on both sides.
    // Past the last notch the dry edge returns continuously to
    // the surveyed bank height.
    double passed=0.;
    for(int j=3;j<=35;j++){
        const double volume=double(k.charge[j])*pitch/p.flux;
        const double offset=passed+.5*volume;
        const double strength=fade(12.*std::min(offset,1.-offset));
        k.rib[j]=float(double(k.rib[j])*strength);
        passed+=volume;
    }
    // Support each exposed rib from both bordering stream beds.
    // The two sweeps give the highest crest below the measured rock
    // whose adjacent rises stay within the weathered flank slope.
    const float flank=float(.68*pitch);
    for(int j=4;j<=35;j++)k.rib[j]=std::min(k.rib[j],k.rib[j-1]+flank);
    for(int j=34;j>=3;j--)k.rib[j]=std::min(k.rib[j],k.rib[j+1]+flank);
    const double step=1.68*pitch/length;
    for(int i=1;i<=16;i++)for(int sign:{-1,1}){
        const int j=19+sign*i;
        const double a=begin[j-sign],b=end[j-sign];
        begin[j]=std::clamp(begin[j],a-step,a+step);
        end[j]=std::clamp(end[j],b-step,b+step);
    }
    for(int j=0;j<n;j++){
        int i=std::clamp(j,3,35);
        k.lip[j]=float(begin[i]*stop);
        k.flight[j]=float((end[i]-begin[i])*stop);
        k.rib[j]=k.rib[i];
    }
    // A rapidly accelerating brink contracts. The strongest surveyed
    // thread retains more lateral room, and widening into the lower
    // pool advances recovery. Keep the extra turning speed bounded
    // even on short reaches several times wider than their run.
    double moment=0.,power=0.;
    for(int j=3;j<=35;j++){
        const double fraction=double(k.charge[j])*pitch/p.flux;
        moment+=fraction*((j-19.)/18.);
        power+=fraction*fraction;
    }
    const double focus=fade(5.*(power-1./33.));
    const double bias=2.1*moment+.47*(q.bias-p.bias)+.48*k.skew*length/k.radius;
    k.squeeze=gate*std::min(.235+.085*focus,.15*length/k.radius);
    k.tilt=std::clamp((p.r-q.r)/half,-.52,.52);
    k.lean=-.84*bias/(.49+std::abs(bias));
    // Convert back to the original chord. Velocities and flight
    // times are physical, only the longitudinal coordinates scale.
    k.at*=stop;k.skew*=stop;k.bow*=stop;k.run*=stop;k.stop=stop;
    if(key)surveyed.publish(key,k);
    return uint16_t(spills.size());
}
