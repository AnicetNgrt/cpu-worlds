#pragma once
#include "parts.hpp"
// Included inside Garden after the shared droplet transport.
struct MappedSpill {
    hydro::trunks::Section<float> section;
    hydro::trunks::Spill rim;
    hydro::trunks::Curve bend;
    uint32_t identity;
    bool operator<(const MappedSpill& other)const{
        if(identity!=other.identity)return identity<other.identity;
        const auto& a=section;const auto& b=other.section;
        if(a.base.x!=b.base.x)return a.base.x<b.base.x;
        if(a.base.y!=b.base.y)return a.base.y<b.base.y;
        if(a.base.z!=b.base.z)return a.base.z<b.base.z;
        if(a.x!=b.x)return a.x<b.x;
        if(a.y!=b.y)return a.y<b.y;
        return a.z<b.z;
    }
};
static uint32_t spillKey(const hydro::trunks::Section<float>& r){
    auto code=[](float high,double low){
        return uint32_t(int32_t(std::llround((double(high)+low)*8.)));
    };
    return mixBits(code(r.base.x,r.x)*uint32_t(pitchX)+
                   code(r.base.y,r.y)*uint32_t(pitchY)+
                   code(r.base.z,r.z)*uint32_t(pitchZ)+0xcb52a98du);
}
struct SpillStrip {float foot,flight,flux,speed;};
static SpillStrip releaseAt(const hydro::trunks::Spill& k,float y){
    return {float(k.start(y)),float(k.runAt(y)),float(k.qAt(y)),float(k.velocity(y))};
}
#include "spill-haze.hpp"
// Enter the air with a fraction of the impulse of the entraining
// sheet. Gravity and drag act on the launched volume while the
// induced updraft decays. An emitter is keyed by its bed survey
// and travels independently of the observer and shutter.
void impactSpray(const SpillAir& wind,double now,Vec pool,Vec axis,Vec normal,Vec cross,
                 float line,float steady,float speed,float span,float weight,float leak,uint32_t key,float humidity){
    if(weight<=0.f||line<=0.f)return;
    const float momentum=std::sqrt(2.f*line*speed*(1.f/9.81f));
    const float rise=.19f*speed;
    constexpr float fine=0.033f;
    // Estimate dissipation from the hydraulic jump equivalent to
    // this strip. Its incoming depth is discharge per width divided
    // by vertical speed. The conjugate-depth ratio is unity at Fr=1.
    // Normalize the jump head loss by the incident kinetic head.
    const float f2=speed*speed*speed/(9.81f*line);
    const float ratio=.5f*(std::sqrt(1.f+8.f*f2)-1.f);
    const float over=std::max(.0f,ratio-1.f);
    const float loss=over*over*over/std::max(.000001f,2.f*ratio*f2);
    if(fine>0.f){
        float tu=.01968693f*std::pow(line,.43f);
        float shelter=momentum/(momentum+speed*speed*(.012f/9.81f));
        float escaped=std::min(.0016f,.096f*tu*tu)*shelter;
        float power=fine*escaped*(.5f*line*span*speed*speed);
        power*=loss;
        spillMist(wind,now,pool,axis,normal,cross,line,steady,speed,span,weight,leak,key,power,humidity);
    }
    // Packet birthdays belong to the surveyed discharge. Dividing
    // absolute time by a rain-dependent lifetime would reset the whole
    // plume on a small change of weather. The current discharge still
    // governs energy, emergence, drag and decay of the updraft.
    auto period=[&](float h){return .42+std::min(3.2,double(h)/(.45*rise+.4));};
    const double lifetime=period(std::sqrt(2.f*steady*speed*(1.f/9.81f)));
    const double release=.52*std::max(.23,period(momentum));
    const double lambda=1./release;
    constexpr int count=8;
    auto integral=[](double t,double rate){return -std::expm1(-t*rate)/rate;};
    Dice clock{key^0xa42464d7u};
    const double cycle=now/lifetime+double(clock());
    for(int k=0;k<count;++k){
        double label=cycle+double(k)/count;
        const auto generation=int64_t(std::floor(label));
        float a=float(label-generation);
        float envelope=smooth1(a*10.f)*smooth1((1.f-a)*2.7f);
        if(envelope<=.0003f)continue;
        Dice birth{mixBits(key+uint32_t(k)*0x31493127u+uint32_t(generation)*uint32_t(pitchZ))};
        double flight=(label-generation)*lifetime;
        float lift=(.18f+.36f*birth())*speed;
        float slip=(.039f+.14f*birth())*speed;
        float wide=(birth()-.5f)*.24f*speed;
        // Each release samples liquid mass. For a finite, approximately
        // uniform number density the volume CDF is (radius/limit)^4.
        // Set the upper radius from aerodynamic breakup and gravity.
        float Weber=std::min(.00271f,.432f/(1.204f*(lift*lift+slip*slip+wide*wide)+8.f));
        float grain=std::sqrt(std::sqrt(birth()));
        float drop=.000049f+std::max(.0f,Weber-.000049f)*grain;
        // Energy per unit mass is the sum of launch energy and
        // new liquid area 3/(rho R). Surface tension 0.072 N/m.
        // Fine spray uses the fraction of mechanical power that
        // remains outside the pressure receiver's recirculation.
        float exchange=.5f*(slip*slip+lift*lift+wide*wide)+.000216f/drop;
        float budget=.5f*line*span*speed*speed;
        // Turbulent fluctuations supply the outgoing spray. The
        // specific kinetic energy fraction follows Tu², attenuated
        // by the fraction of the jump buried below the receiver.
        float tu=.01968693f*std::pow(line,.43f);
        float shelter=momentum/(momentum+speed*speed*(.012f/9.81f));
        float escaped=std::min(.0016f,.096f*tu*tu)*shelter;
        float emitted=(1.f-fine)*escaped*budget*float(lifetime)/(exchange*count);
        emitted*=loss;
        // A release at depth z requires g z of upward kinetic
        // energy to emerge. The suspended volume has a normalized
        // parabolic distribution on [0, M], M = jump momentum depth.
        float reach=std::min(1.f,lift*lift/(19.62f*momentum));
        float escape=reach*(1.5f-.5f*reach*reach);
        float centre=reach*(.75f-.375f*reach*reach)/(1.5f-.5f*reach*reach);
        emitted*=escape;
        lift=std::sqrt(std::max(.0f,lift*lift-19.62f*momentum*centre));
        if(!(emitted>0.f))continue;
        double drag=.000425*std::sqrt(6.25+.23*lift*lift+slip*slip+wide*wide)/(2.*drop);
        double air=std::exp(-lambda*flight),decay=std::exp(-drag*flight);
        double tau=integral(flight,drag),spout=integral(flight,lambda);
        double shift,entrain;
        if(std::abs(drag-lambda)<1.e-5){
            shift=rise*(tau-flight*decay);
            entrain=rise*(drag*flight)*decay;
        }else{
            double strength=rise*drag/(drag-lambda);
            shift=strength*(spout-tau);
            entrain=strength*(air-decay);
        }
        Vec launch=step(step(scale(normal,lift),axis,slip),cross,wide);
        Vec terminal=step(scale(wind.flow,leak),normal,float(-9.81/drag));
        Vec delta=diff(launch,terminal);
        Vec p=step(step(step(pool,terminal,float(flight)),delta,float(tau)),normal,float(shift));
        Vec v=step(step(terminal,delta,float(decay)),normal,float(entrain));
        if(wind.changing)v=step(v,wind.acceleration,leak*float(flight-tau));
        // The chord integral of a parabolic-squared density has
        // projected area 2 pi R²/7. Combine all parcels before Beer.
        // The airborne velocity loses memory over one drag time.
        // Its displacement variance is 2 u'² (t - tau) / drag.
        // Add independent variances for the launch strip, the exposed
        // part of the jump and the spreading drops. Adding their radii
        // spreads even the first compact spray over the whole pool.
        float rms=(.65f+.073f*speed)*(.81f+.45f*birth());
        float variance=float(2.*std::max(0.,flight-tau)/drag)*rms*rms;
        float strip=.59f*span,jump=.26f*momentum*reach;
        float r=std::sqrt(strip*strip+jump*jump+variance);
        // Use the transport cross section. Diffraction and nearly
        // forward refraction leave most of the incident column intact.
        float area=emitted*(.75f/drop)*(.183f*envelope*weight);
        float optical=(3.5f/3.14159265f)*area/(r*r);
        // The aligned upper bound is still available to mix a dense
        // unresolved packet without concentrating it into one sphere.
        soften(r,optical,strip+.26f*momentum+float(flight)*rms);
        droplet<true,true>(p,v,r,optical,1.f,true,true);
    }
}
float spillRange(float height)const{return bySize()?lensRange()*std::max(1.f,height*.04f):1.f;}
void mappedSpray(const Camera& c,const Frame& f,const MappedSpill& reach){
    const auto& r=reach.section;
    const auto& k=reach.rim;
    const auto& curve=reach.bend;
    const auto& chart=f.chart;
    const float height=float(k.drop),duration=float(k.duration);
    const float width=2.f*float(k.radius);
    const double now=c.preciseTime();
    Vec offset{float(r.x),float(r.y),float(r.z)};
    Vec origin=add(diff(r.base,chart.base),diff(offset,chart.rest));
    Vec along{r.ex,r.ey,r.ez},bank{r.nx,r.ny,r.nz};
    Vec normal=unit(step(add(r.base,offset),along,float(r.length*k.at)));
    const SpillAir wind=splashWind(c,normal,along,width,height,now);
    float humidity=airflow::valid()?limit(airflow::sample(0,normal,now).q):.52f;
    auto pulse=brook::tributary::at(V(normal),F(r.silt),F(r.head-k.approach),f.riverTime);
    float loading=pulse.load.v[0];
    const uint32_t root=reach.identity;
    auto station=[&](float t,float y){
        float s=t*t*(3.f-2.f*t);
        float old=r.head+r.dh*(t+r.steep*(s-t));
        if(r.stop<1.f){
            // The gauge chord continues beneath the receiving lake.
            // Use the surface solver's terminal head for the dry part
            // of each aperture, keeping the release label on the chord.
            float a=hydro::trunks::clip01(t*float(1./r.stop));
            old=r.head+hydro::trunks::cubic(a)*r.dh;
        }
        float across=float(k.across(t,y));
        auto target=hydro::trunks::overfall<false>(k,t,across,r.head,old,0.f);
        float h=target.stage;
        Vec g=step(step(origin,along,float(r.length)*t),bank,float(curve.transverse(t))+across);
        return step(scale(g,1.f+(h+7790.f)*1.e-7f),f.up,
                    h-(f.altitude-7790.f)-dot3(g,f.up)-dot3(g,g)*5.e-8f);
    };
    auto guide=[&](float t,float y){
        float turn=float((curve.derivative(t)+k.turnAt(t,y))/r.length);
        return step(along,bank,turn);
    };
    float impact=float(k.duration*k.join*9.81);
    // Distribute the receiving plume by transported mass per strip.
    // The projected fall itself remains in the exact surface solver.
    float critical=std::cbrt(float(k.Q/width)*float(k.Q/width)*(1.f/9.81f));
    constexpr int knots=hydro::trunks::Spill::count-4;
    int columns=knots*std::clamp(int(std::ceil(width/(knots*(1.17f+1.23f*critical)))),1,std::max(1,108/knots));
    // Track finite, entrained packets from the two shear layers.
    // The projected receiving surface accounts for the coherent
    // core. Each sample represents the additional suspended fraction
    // outside that core, with a volume fixed by the emitting strip.
    auto edgeCloud=[&](float span,float flux,float y,float weight,uint32_t key,SpillStrip q){
        if(flux<=.00001f||weight<=0.f)return;
        float opening=float(k.aperture(y));
        if(opening<=1.e-5f)return;
        float line=q.flux*loading/(opening*float(k.areaAt(q.foot,y)));
        float head=std::cbrt(line*line*(1.f/9.81f));
        float tu=.01968693f*std::pow(line,.43f);
        float breakup=5.591076f*std::pow(line,.314f);
        float stop=float(k.duration*k.join);
        if(4.905f*stop*stop<.18f*breakup)return;
        float reaching=weight*smooth1((4.905f*stop*stop/breakup-.18f)*1.12f);
        const int steps=std::clamp(int(4.905f*stop*stop/(.76f*span+.67f*head))+6,6,25);
        float interval=stop/float(steps);
        Dice label{key^0xc948fd3bu};
        const double packet=now/double(stop)+double(label());
        for(int i=0;i<steps;i++){
            const double phase=packet+double(i)/steps;
            const auto period=int64_t(std::floor(phase));
            float age=float((phase-period)*double(stop));
            float descent=4.905f*age*age;
            float burst=smooth1((descent/breakup-.18f)*1.12f);
            float fade=smooth1((stop-age)/(.74f*interval));
            if(burst*fade<=.0001f)continue;
            Dice toss{mixBits(key+uint32_t(i)*uint32_t(pitchZ)+uint32_t(period)*uint32_t(pitchY))};
            float t=q.foot+q.flight*(age/duration);
            float down=9.81f*age;
            Vec carrier=guide(t,y);
            Vec launch=scale(carrier,q.speed);
            Vec axis=unit(carrier),side=unit(cross3(axis,normal));
            float horizontal=std::sqrt(dot3(launch,launch));
            float speed=std::sqrt(horizontal*horizontal+down*down);
            float jac=float(k.areaAt(t,y));
            float thickness=q.flux*loading/(opening*jac*speed);
            // Rectangular jet B90 minus the coherent gravitational
            // thickness. Limit entrainment in the near-launch region.
            float spread=4.96f*tu*std::sqrt(head)*std::max(0.f,std::sqrt(2.f*(head+descent))-2.f*std::sqrt(head));
            float envelope=.5f*spread;
            float carried=spread/(spread+thickness+.00001f);
            float slip=age*burst*carried;
            // A turbulent fraction of the discharge does work on
            // neighbouring air. Its drop sizes follow a Weber limit.
            float diameter=std::min(.0058f,.864f/(40.f+1.204f*speed*speed));
            float atom=diameter*(.28f+.47f*toss());
            float power=std::min(.013f,.74f*tu*tu)*carried*burst;
            float volume=flux*loading*span*interval*power;
            float area=volume*(.75f/atom)*(.118f*reaching*fade);
            float visible=.37f+.99f*toss();
            float offset=(.19f+.88f*toss())*envelope;
            float width=(toss()-.5f)*envelope;
            Vec p=station(t,y);
            Vec v=step(launch,normal,-down);
            // Move outward on the downstream face normal, so
            // accelerated water does not slide along a flat decal.
            Vec outward=step(scale(axis,down/speed),normal,horizontal/speed);
            Vec flow=step(scale(wind.flow,.13f),side,width/std::max(.02f,age));
            p=step(step(p,outward,offset),flow,slip);
            v=step(step(v,outward,offset/std::max(.02f,age)),flow,carried);
            float r=.56f*span*jac+.57f*envelope+interval*speed*.21f;
            float opacity=area*(3.5f/3.14159265f)/(r*r);
            droplet<true,true>(p,v,r,opacity*visible,1.f,true);
        }
    };
    float span=width/columns;
    for(int j=0;j<columns;++j){
        uint32_t seed=mixBits(root+uint32_t(j)*uint32_t(pitchX));
        // No interval crosses a knot of the surveyed cubic. Two
        // Gauss points integrate its discharge exactly even where
        // a partly exposed rib makes the flux highly asymmetric.
        double middle=double(j)+.5-.5*columns;
        constexpr double node=.288675134594812882;
        double leftFlux=k.qAt((middle-node)*span),rightFlux=k.qAt((middle+node)*span);
        if(leftFlux+rightFlux<=.00001)continue;
        float y=float((middle+node*(rightFlux-leftFlux)/(leftFlux+rightFlux))*span);
        float flux=.5f*float(leftFlux+rightFlux);
        auto q=releaseAt(k,y);
        float last=q.foot+q.flight;
        Vec pool=station(last,y);
        float range=std::sqrt(dot3(pool,pool));
        // A fall counts by its height on the sensor, not by its distance.
        float fade=smooth1((1760.f-range/spillRange(height))/576.f)*float(k.mix);
        if(fade<=0.f||q.flux<=.001f)continue;
        Vec axis=unit(guide(last,y));
        float jac=float(k.areaAt(last,y));
        edgeCloud(span,flux,y,fade,seed,q);
        impactSpray(wind,now,pool,axis,normal,unit(cross3(axis,normal)),
                    flux*loading/jac,flux/jac,impact,span*jac,fade,.72f,seed,humidity);
    }
    // A close camera can resolve individual strips and the liquid
    // they shed. Generate exactly the same ballistic particles as a
    // local cascade, with the surveyed release duration and tangent.
    Vec middle=station(float(k.at+.5*k.run),0.f);
    const float resolved=lensRange()*ribbonScale(height);
    float bound=height+float(r.length)+width+13.f+98.f*resolved;
    if(dot3(middle,middle)>bound*bound)return;
    const float stepWidth=.13f+.084f*std::sqrt(critical);
    struct Ledge {float start=0.f,inv=1.f;};
    float edge=-.5f*width;
    for(unsigned i=0;edge<.5f*width;++i){
        uint32_t key=mixBits(root^i*uint32_t(pitchY));
        Dice split{key};
        float first=edge;
        edge=std::min(.5f*width,edge+stepWidth*(.29f+1.42f*split()));
        float span=edge-first;
        if(span<=.001f)continue;
        float y=first+span*(.33f+.34f*split());
        auto q=releaseAt(k,y);
        if(q.flux<=.00001f)continue;
        auto labelAt=[&](float){return y;};
        auto alongReach=[&](float t){return station(t,y);};
        Vec top=alongReach(q.foot),pool=alongReach(q.foot+q.flight);
        Vec centre=alongReach(q.foot+.5f*q.flight);
        float range=std::sqrt(dot3(centre,centre));
        float allowance=3.f+98.f*resolved+height+float(r.length*q.flight);
        if(range>allowance)continue;
        float dpass=q.flight/duration;
        auto tangent=[&](float t,float){
            return scale(guide(t,y),q.speed);
        };
        float opening=float(k.aperture(y));
        if(opening<=1.e-6f)continue;
        // qAt is the unconditioned flux. q/alpha supplies the
        // instantaneous strip thickness while alpha sets its area.
        float jac=float(k.areaAt(q.foot,y));
        q.flux/=(opening*jac);
        span*=jac;
        float carry=float(k.mix)*opening*smooth1(q.flux*(1.f/.006f))*loading;
        float head=std::cbrt(q.flux*q.flux*(1.f/9.81f));
        float tu=.01968693f*std::pow(q.flux,.43f);
        float length=5.591076f*std::pow(q.flux,.314f);
        auto exposed=[&](float at){
            return std::abs(at)<.5f*width?float(k.qAt(at)):0.f;
        };
        Vec imbalance=openingPressure(bank,exposed(y-head),exposed(y+head));
        releaseRibbon(q,Ledge{},station,alongReach,labelAt,tangent,now,top,pool,normal,
            wind,split,root,key,head,carry,span,tu,height,duration,duration,length,dpass,y,imbalance,true);
    }
}
IN_SPROUT void surveySpray(const Camera& c,const Frame& f,bool awake)
#ifdef PART_SPROUT
{
    if(shard!=0||!hydro::trunks::atlas.data||!f.chart.active)return;
    const auto& chart=f.chart;
    // The local hydro window has only a contact halo. Include every
    // adjacent survey whose projection can reach this observer. The
    // face derivative is bounded by sqrt(3), with room for entrainment.
    constexpr float reach=3400.f,w=hydro::width;
    int x0=chart.x<reach?-1:0,x1=chart.x>w-reach?1:0;
    int y0=chart.y<reach?-1:0,y1=chart.y>w-reach?1:0;
    std::vector<MappedSpill> visible;
    auto page=[&](int px,int py){
        const auto* tile=hydro::regional::region(chart.face,px,py);
        if(!tile||tile->spills.empty())return;
        // A region lookup is a cache lease. Copy only surviving
        // controls before consulting any neighboring region.
        for(const auto& r:tile->arcs){
            if(!r.spill||replaced(r.base,r))continue;
            const auto& k=tile->spills[r.spill-1];
            Vec p=add(diff(r.base,chart.base),diff({float(r.x),float(r.y),float(r.z)},chart.rest));
            p=step(p,Vec{r.ex,r.ey,r.ez},float(.5*r.length));
            float height=(r.head+.5f*r.dh)-(f.altitude-7790.f);
            p=step(p,f.up,height-dot3(p,f.up)-dot3(p,p)*5.e-8f);
            float bound=float(.54*r.length+std::abs(r.dh)+k.extent+38.);
            const float limit=1784.f*spillRange(std::abs(float(k.drop)))+bound;
            if(dot3(p,p)>limit*limit||outside(p,bound))continue;
            visible.push_back({r,k,r.bend?tile->curves[r.bend-1]:hydro::trunks::Curve{},spillKey(r)});
        }
    };
    if(bySize()&&!chart.edge)pagesInSight(f,8000.f*std::min(12.f,lensRange()),page);
    else for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x)page(chart.i+x,chart.j+y);
    if(visible.empty())return;
    if(!awake){
        clearRapids();prepareLeaves();focal=.5f*c.h/c.tanHalf;
    }
    std::sort(visible.begin(),visible.end());
    const MappedSpill* last=nullptr;
    for(const auto& reach:visible){
        if(!last||*last<reach)mappedSpray(c,f,reach);
        last=&reach;
    }
    if(!awake&&spray.empty()&&plumes.empty())leafColumns=0;
}
#else
;
#endif
