#pragma once
#include "parts.hpp"
#include <cstdio>
#include <array>
// Ballistic exosphere of Cinder. Absolute coordinates are metres in a
// spherical two-body field. The atmospheric pass simply clips a set of
// unresolved grain populations against the forward opaque surface.
namespace peri::geo::meteoric {
using shadeworld::D;
using strata::sample01;
using strata::smoothD;
using strata::length;
using strata::mixHash;
constexpr double tau=shadeworld::tau;
constexpr double radius=1.42e6;
constexpr double gm=ephemeris::tideB;
struct Path {
    double a=0,rate=0,ex=0,ey=0,span=0,distance=0;
    D initial{},velocity{};
    double radius=0,mass=0;
    void init(D p,D v){
        initial=p;velocity=v;
        distance=length(p);
        a=1./(2./distance-v.scalar(v)/gm);
        rate=std::sqrt(gm/a)/a;
        ex=1.-distance/a;
        ey=p.scalar(v)/std::sqrt(gm*a);
        double start=std::atan2(ey,ex);
        span=(tau-2.*(start-ey))/rate;
    }
    struct State { D p,v; };
    struct Envelope { D x,y; };
    template<bool velocityOut=false> State solve(double time,Envelope* basis=nullptr)const{
        // Solve for the change in eccentric anomaly directly. The
        // physical arc lies close to apoapsis so the denominator stays
        // far from zero even for radial launches.
        double mean=rate*time;
        double E=mean/(1.-ex);
        for(int j=0;j<3;j++){
            double s=std::sin(E),c=std::cos(E);
            E-=(E-mean-ex*s+ey*(1.-c))/(1.-ex*c+ey*s);
        }
        double s=std::sin(E),c=std::cos(E);
        double f=1.-a/distance*(1.-c),g=time-(E-s)/rate;
        D p=initial*f+velocity*g;
        if(basis){
            // Exact tangent map for velocity perturbations perpendicular
            // to launch. Energy is fixed to first order so only ey varies.
            D x=initial.cross(velocity).unit();
            D y=velocity.unit().cross(x);
            double eyPrime=initial.scalar(y)/std::sqrt(gm*a);
            double EPrime=-eyPrime*(1.-c)/(1.-ex*c+ey*s);
            D pPrime=initial*(-a/distance*s)+velocity*(-(1.-c)/rate);
            basis->x=x*(g*radius);
            basis->y=(y*g+pPrime*EPrime)*radius;
        }
        if constexpr(!velocityOut)return {p,{}};
        double r=length(p);
        double df=-std::sqrt(gm*a)*s/(r*distance),dg=1.-a/r*(1.-c);
        return {p,initial*df+velocity*dg};
    }
};
// PERI_LUNAR_SHEET=1: streams of grains as bent, stranded arcs with a low skirt; without it as before
inline bool joined(){static const bool on=[]{const char* p="1";return p&&std::atoi(p)!=0;}();return on;}
// PERI_LUNAR_TRY=mass/light/skirt/skirt speed: for trials, instead of the four values below
inline double lunarTry(int i){static const std::array<double,6> v=[]{std::array<double,6> q{.03,.6,6.,.5,.8,1.};if(const char* p=std::getenv("PERI_LUNAR_TRY"))std::sscanf(p,"%lf/%lf/%lf/%lf/%lf/%lf",&q[0],&q[1],&q[2],&q[3],&q[4],&q[5]);return q;}();return v[size_t(i)];}
struct Event {
    static constexpr int bands=13,rays=12;
    static int along(){return joined()?13:9;}
    static int fans(){return joined()?17:12;}
    double lag[17]{};       // how long the stream goes on leaving the ground
    double late(int k,int i)const{return joined()?lag[k]*(1.-double(i)/(along()-1)):0.;}
    // This fictional active stream has an amplified optical load and
    // cadence. Its count and brightness are not lunar flux estimates.
    static constexpr double period=2.173;
    int64_t tick=0;
    unsigned seed=0;
    static constexpr int lobes=17;
    Path mode[bands*lobes];
    struct Grain{double x,y,radius,extent,lag,mass;};
    static constexpr int specks=9;static int strands(){return joined()?9:4;}
    Grain speck[lobes][specks];
    D up{},root{},tangent{},tint{};
    double epoch=0,total=0,sigma=0,span=0;
    void init(int64_t index){
        tick=index;
        seed=mixHash(unsigned(index)*0xb924d773u+0xf8462d7bu);
        epoch=(double(index)+.811*sample01(seed+1))*period;
        // A rotating shower encounters a hemisphere with projected
        // area weighting. The weaker sporadic component is isotropic.
        double precession=.00131*epoch+.361;
        D radiant=D{.617*std::sin(precession),.787,-.617*std::cos(precession)}.unit();
        D west=radiant.cross(D{0,1,0}).unit(),north=radiant.cross(west);
        double angle=tau*sample01(seed+2);
        double q=sample01(seed+3);
        double mu=sample01(seed+4)<.73?std::sqrt(q):2*q-1;
        up=radiant*mu+(west*std::cos(angle)+north*std::sin(angle))*std::sqrt(std::max(0.,1.-mu*mu));
        Frame f;f.init(2,up.x,up.y,up.z);
        root=up*(radius+f.scalarHeight*1.e6);
        D lateral=up.cross(radiant).unit(),ahead=up.cross(lateral);
        double direction=4.82*(sample01(seed+5)-.5);
        tangent=ahead*std::cos(direction)+lateral*std::sin(direction);
        // A broad asymmetric curtain and a smaller, faster, high-angle
        // core. Each sample represents an entire correlated stream in
        // launch-velocity space. Azimuth and inclination have deterministic
        // gradients along it. Only gravity changes an airborne grain.
        double tilt=.631+.396*sample01(seed+6);
        double high=459.+148.*sample01(seed+7);
        double mass=sample01(seed+8);
        total=9.68e8*(.0042+.9958*std::pow(mass,2.638));
        sigma=.057+.058*sample01(seed+9);
        double shade=sample01(seed+10);
        double mare=smoothD(.42-.54*f.layers[0].origin-(f.scalarHeight*1.e6-7550.)*.000164);
        tint=D{.91,.891,.861}+D{.126,.028,-.144}*(shade-.5)-D{.126,.143,.171}*mare;
        double opening=1.86+1.246*sample01(seed+11);
        double gash=sample01(seed+12);
        double yaw=.695*(sample01(seed+13)-.5);
        double sum=0;
        lateral=up.cross(tangent);
        for(int k=0;k<fans();k++){
            const bool skirt=k>=rays,core=!skirt&&k>=rays-3;
            auto random=[&](unsigned i){return sample01(seed+k*173u+i+0xa8879c3bu);};
            double q=core?(k-(rays-3)+random(1))/3.:(k+random(1))/(rays-3);
            double a=skirt?tau*(k-rays+random(1))/5.:opening*(2*q-1);
            double eject=core?1.061+.396*random(2):tilt+.311*(random(2)-.5);
            double top=high*(core?.793+.207*random(3):.584+.379*random(3));
            double gradient=(core?.119:.279)*(random(4)-.5);
            double bend=yaw+.431*(random(5)-.5);
            double width=.474+.903*std::pow(random(6),1.17);
            double preference=1+.64*std::cos(a);
            double solar=core?.064+.615*gash:.304+.837*(1-gash);
            double density=(.037+std::pow(random(7),2.387))*preference*solar;
            if(joined()){
                lag[k]=skirt?45.+35.*random(80):14.+44.*random(80);
                if(skirt){eject=.26+.34*random(81);top=(70.+110.*random(82))*lunarTry(3);gradient=.10;bend=.5*(random(83)-.5);width=1.9+1.3*random(84);density=(.22+.40*random(85))*lunarTry(2);}
                else{top=high*(.34+.66*std::pow(random(82),.8));gradient=-(.16+.36*random(83));eject=std::min(eject,1.47+.5*gradient);bend*=1.7;width=.20+.80*std::pow(random(84),1.7);density*=(.35+1.3*random(85))*std::pow(width,.8);}
            }
            double fraction=0;
            for(int j=0;j<strands();j++){
                auto sample=[&](unsigned i){return random((joined()?300:33)+j*13+i);};
                double angle=(j+sample(1))*tau/strands();
                double rho=.096+.66*std::pow(sample(2),.74);
                double size=.092+.238*sample(3);
                double mass=(.093+sample(4))*std::sqrt(size);
                fraction+=mass;
                speck[k][j]={rho*std::cos(angle),rho*std::sin(angle),size,.387+.349*sample(5),.531*(sample(6)-.5),mass};
            }
            for(int j=0;j<strands();j++)speck[k][j].mass/=fraction;
            for(int i=0;i<along();i++){
                double t=double(i)/(along()-1);
                double angle=eject+gradient*(t-.5);
                double speed=top*(joined()?skirt?.12+.88*t:.045+.955*std::pow(t,1.12):.314+.686*t);
                double theta=a+bend*(t-.5);
                D side=tangent*std::cos(theta)+lateral*std::sin(theta);
                auto& m=mode[bands*k+i];
                m.init(root,(up*std::sin(angle)+side*std::cos(angle))*speed);
                m.radius=speed*sigma*width*(joined()?.55+.75*t:1.);
                double knots=joined()?std::pow(1.-.90*t,1.35)*(.40+1.2*random(90+i))*(.07+.93*smoothD(t*2.6)):.014+1.631*std::pow(random(18+i),2.546);
                m.mass=knots*density*std::pow(.314+.686*t,-.872);
                sum+=m.mass;
                span=std::max(span,m.span+late(k,i));
            }
        }
        for(auto& m:mode)m.mass*=total*(joined()?lunarTry(0):1.)/sum;
    }

    static std::shared_ptr<const Event> at(int64_t epoch){
        struct Slot{std::mutex guard;std::shared_ptr<const Event> value;};
        static Slot slots[1024];
        auto& slot=slots[unsigned(epoch)&1023u];
        std::lock_guard<std::mutex> hold(slot.guard);
        if(!slot.value||slot.value->tick!=epoch){
            auto next=std::make_shared<Event>();
            next->init(epoch);
            slot.value=next;
        }
        return slot.value;
    }
};
struct Shower {
    loft::Air channel;
    std::once_flag prepared;
    unsigned seen=0,visible=0;
    double gain=0;
    static double sunlight(D p,double spread,D lamp=shadeworld::solar){
        double axial=p.scalar(lamp);
        if(axial>=0)return 1;
        D transverse=p-lamp*axial;
        double width=std::max(80.,-.0064*axial+.71*spread);
        return smoothD(.5+.5*(length(transverse)-radius-7550.)/width);
    }
    D planetary(D point,D direction)const{
        D amber=shadeworld::illumination(1).direction;
        double warm=sunlight(point,723.,amber);
        D value=D{.027,.015,.010}*(warm*(1.+.27*amber.scalar(direction)));
        double r=length(point);
        D up=point*(1./r),eye=point*1.e-6;
        double horizon=-std::sqrt(std::max(0.,1.-(radius+7550.)*(radius+7550.)/(r*r)));
        if(up.scalar(planetglow::disk)<horizon-.681)return value;
        const auto& light=planetglow::Phase::get(channel.view.time);
        for(const auto& lobe:light.arc){
            D out=(loft::point(lobe.site)-eye).unit();
            double exposure=smoothD(.5+.5*(out.scalar(up)-horizon)/lobe.width);
            D flux=loft::point(lobe.flux)*(1.+eye.scalar(loft::point(lobe.gradient)));
            double phase=1.+.282*out.scalar(direction);
            value=value+flux*(phase*exposure);
        }
        return value;
    }
    igneous::AshShadow scatter;
    bool shadowSupport(D p,double major)const{
        // A receiver along the incident Sun line must be inside both
        // the crustal shell and the faded local terminator. Enclose all
        // admissible receivers by a cylinder, including the angular disk.
        D sun=shadeworld::solar,eye=channel.eye;
        double z=sun.scalar(p);
        constexpr double inner=radius+600.,outer=radius+18400.;
        constexpr double dark=-.094*outer;
        if(z+major<=dark)return false;
        D side=p-sun*z;
        double r=length(side);
        double width=major+.0064*(z+major-dark);
        if(r-width>outer)return false;
        double lo=dark,hi=z+major;
        if((r+width)*(r+width)<inner*inner-dark*dark)
            lo=std::sqrt(inner*inner-(r+width)*(r+width));
        if(hi<=lo)return false;
        width=major+.0064*(hi-lo);
        if(r>width){
            if(r-width>outer)return false;
            hi=std::min(hi,std::sqrt(outer*outer-(r-width)*(r-width)));
        }
        if(hi<=lo)return false;
        D delta=side+sun*(.5*(lo+hi))-eye;
        double span=.5*(hi-lo);
        double support=std::sqrt(span*span+width*width)+3.;
        double fraction=std::clamp(-eye.scalar(delta)/std::max(.0001,delta.scalar(delta)),0.,1.);
        D test=eye+delta*fraction;
        if(support<radius&&test.scalar(test)<(radius-support)*(radius-support))return false;
        const Camera& view=channel.view;
        double forward=loft::point(view.forward).scalar(delta);
        auto inside=[&](Vec axis,int pixels){
            double lateral=std::abs(loft::point(axis).scalar(delta));
            double tan=(.5*pixels+3.)/channel.lens;
            return lateral<=forward*tan+support*std::sqrt(1.+tan*tan);
        };
        return inside(view.right,view.w)&&inside(view.up,view.h);
    }
    void project(D point,D axis,double radius2,double major,double optical){
        double aspect=major/radius2;
        double gain=smoothD((optical*aspect-.00074)/.0031);
        if(gain<=0||!shadowSupport(point,major))return;
        scatter.add(point-channel.eye,axis.unit(),radius2,aspect,gain*optical);
    }
    static D incandescence(const Event& e,double time){
        if(time>34.)return {};
        // Thermally thin, freely radiating submillimetre glass droplets.
        double T=2610.+1024.*sample01(e.seed+14);
        double grain=.000513+.00291*sample01(e.seed+15);
        double rate=9.*.93*5.670374419e-8*T*T*T/(2700.*1170.*grain);
        double invT=std::cbrt(1.+rate*time)/T;
        return D{1./std::expm1(22135.*invT),2.3052/std::expm1(26160.*invT),6.2882/std::expm1(31973.*invT)}*
               (1482.*smoothD((34.-time)*.2));
    }

    // four mouths along a line through the impact; streams share them
    struct Mouth {D at{};double strength=1.;};
    static Mouth lunarMouth(const Event& e,int k){
        const D u=e.up.cross(std::abs(e.up.y)<.861?D{0,1,0}:D{1,0,0}).unit(),v=e.up.cross(u);
        const double way=3.141592653589793*sample01(e.seed+8101),half=35.+70.*sample01(e.seed+8102);
        const int n=std::min(3,int(4.*sample01(e.seed+unsigned(8110+k))));
        const double s=(-1.+2.*(n+.15+.7*sample01(e.seed+unsigned(8140+n)))/4.)*half,w=.22*half*(2.*sample01(e.seed+unsigned(8150+n))-1.);
        return {(u*std::cos(way)+v*std::sin(way))*s+(v*std::cos(way)-u*std::sin(way))*w,.35+1.3*sample01(e.seed+unsigned(8160+n))};
    }
    void emit(const Event& e){
        double t=channel.view.preciseTime()-e.epoch;
        if(t<=0||t>=e.span)return;
        // The curtain remains inside the 1.16R body cap. Include the
        // receiver zone, grazing sunlight, directional spread, and the
        // greatest possible angular displacement during this flight.
        double angle=horizon+1.031+t*(611./radius);
        if(angle<3.141592653589793&&eyeUnit.scalar(e.up)<std::cos(angle))return;
        ++seen;
        D heat=incandescence(e,t);
        const D eye=channel.eye;
        const int n=Event::along();const double now=t;
        for(int k=0;k<Event::fans();k++){
            const auto T=[&](int i){return std::max(0.,now-e.late(k,i));};
            const Path* stream=e.mode+k*Event::bands;const Mouth mouth=joined()?lunarMouth(e,k):Mouth{};
            D p[Event::bands];
            Path::Envelope basis[Event::bands];
            for(int i=0;i<n;i++)if(T(i)<stream[i].span||(i+1<n&&T(i+1)<stream[i+1].span)||(i>0&&T(i-1)<stream[i-1].span))
                {p[i]=stream[i].solve(T(i),basis+i).p;if(joined())p[i]=p[i]+mouth.at;}
            for(int i=0;i<n;i++){
                const double t=T(i);
                double end=stream[i].span;
                if(t>=end||(joined()&&t<=.05))continue;
                double life=smoothD(t*1.194)*smoothD((end-t)/(.129*end));
                D axis=i==0?p[1]-p[0]:i==n-1?p[i]-p[i-1]:(p[i+1]-p[i-1])*.5;
                double major=length(axis)*(joined()?1.7:1.277);
                double width=stream[i].radius*t;
                double minor=joined()?std::sqrt(55.*55.+width*width):std::sqrt(143.*143.+width*width);
                major=std::max(major,minor);
                // Inner-sphere occultation. Each point in the compact
                // support is within one major radius of the segment
                // through its centre at equal fractional depth.
                D delta=p[i]-eye;
                double nearest=std::clamp(-eye.scalar(delta)/std::max(.0001,delta.scalar(delta)),0.,1.);
                D cp=eye+delta*nearest;

                double altitude=length(p[i])-radius;
                double sky=joined()?smoothD((altitude+radius-length(e.root)+120.)/(420.+.08*major)):smoothD((altitude-3500.)/(5110.+.314*major));
                double shell=smoothD((radius*.154-altitude-major)*.000083);
                double tau0=(7./tau)*stream[i].mass*sky*shell*life*gain/(minor*major);if(joined())tau0*=mouth.strength;
                const double soft=joined()?std::min(1.,lunarTry(5)*smoothD((width-120.)/900.)):0.;
                if(tau0<.000021)continue;
                project(p[i],axis,minor,major,tau0);
                if(cp.scalar(cp)<(radius-2.67*major)*(radius-2.67*major))continue;
                double z=delta.scalar(loft::point(channel.view.forward));
                if(z< -2.67*major)continue;
                // The angular cascade shares one frame in launch velocity
                // space along the whole stream. The ballistic Jacobian
                // propagates both axes of this frame with the grains.
                // Coalesce unresolved narrow streams continuously, conserving
                // the integrated cross-section even when partly resolved.
                double distance=length(delta);
                double angular=minor*channel.lens/std::max(distance,1.);
                double resolved=smoothD((angular-14.)/39.)*smoothD((tau0-.000731)/.00471);
                double fine=joined()?.78*smoothD((angular-3.)/9.):resolved*.539;
                auto parcel=[&](D position,D beam,double r,double a,double depth,int fragment){
                    if(depth<.000021)return;
                    D delta=position-eye;
                    double light=sunlight(position,r);
                    D fill=D{.027,.036,.059}*((.74+.26*light)*(joined()?.3:1.));
                    size_t old=channel.parcels.size();
                    double phase=sample01(e.seed+unsigned(39*i+781*k+531*fragment));
                    channel.add(delta,beam,r,a,depth,e.tint,fill,light,0.,phase,t/end);
                    if(channel.parcels.size()==old)return;
                    D reflected=planetary(position,delta.unit());
                    auto& q=channel.parcels.back();
                    q.depth*=float(smoothD((q.depth-.000018)*8163.));
                    double optical=q.depth*q.extent/q.radius;
                    q.drift=float(smoothD((optical-.00114)*243.)*smoothD((q.radius*channel.lens/std::max(length(delta),1.)-10.)/26.)*(joined()?0.:1.));if(joined()){q.drift=float(smoothD((q.radius*channel.lens/std::max(length(delta),1.)-3.)/14.)*(1.-.65*soft));q.phase=float(sample01(e.seed+unsigned(781*k+531*fragment)));}
                    q.ambient.x+=float(heat.x)+.721f*q.flux.x*float(reflected.x);
                    q.ambient.y+=float(heat.y)+.721f*q.flux.y*float(reflected.y);
                    q.ambient.z+=float(heat.z)+.721f*q.flux.z*float(reflected.z);
                };
                parcel(p[i],axis,minor,major,tau0*(1.-fine),0);
                if(fine>0){
                    for(int j=0;j<Event::strands();j++){
                        const auto& grain=e.speck[k][j];
                        auto offset=[&](int m){
                            const double wide=joined()?e.mode[k*Event::bands+m].radius*T(m)*1.35:0.;if(joined()){const D x=basis[m].x,y=basis[m].y;
                            const double go=lunarTry(4)*double(m)/(m+2.5);const auto roam=[&](unsigned a){const double f=.55+.75*sample01(e.seed+a),g=1.5+1.1*sample01(e.seed+a+1);return go*(.70*std::sin(f*m+6.2831853*sample01(e.seed+a+2))+.36*std::sin(g*m+6.2831853*sample01(e.seed+a+3)));};
                            const double gx=grain.x+roam(unsigned(9001+61*k+7*j)),gy=grain.y+roam(unsigned(12001+61*k+7*j));return x*(gx*wide/std::max(1e-9,length(x)))+y*(gy*wide/std::max(1e-9,length(y)));}if(false){const D x=basis[m].x,y=basis[m].y;return x*(grain.x*wide/std::max(1e-9,length(x)))+y*(grain.y*wide/std::max(1e-9,length(y)));}return basis[m].x*grain.x+basis[m].y*grain.y;
                        };
                        D plus=offset(i);
                        D slope=i==0?offset(1)-plus:i==n-1?plus-offset(i-1):(offset(i+1)-offset(i-1))*.5;
                        D beam=axis+slope;
                        double r=joined()?std::sqrt(24.*24.+width*width*grain.radius*grain.radius*(.42+1.5*soft)):std::sqrt(72.*72.+width*width*grain.radius*grain.radius);
                        double a=std::max(r,major*grain.extent*(joined()?.35+1.1*sample01(e.seed+unsigned(613*i+97*k+29*j+7001)):1.));
                        D pos=p[i]+plus+axis*grain.lag;
                        double amount=fine*grain.mass*minor*major/(r*a);if(joined())amount*=(.03+3.1*std::pow(sample01(e.seed+unsigned(911*i+53*k+7*j+4001)),2.4))*(1.-.7*soft)+.7*soft;
                        parcel(pos,beam,r,a,tau0*amount,j+1);
                    }
                }
                ++visible;

            }
        }
    }

    static constexpr int jobs=8;
    std::once_flag done[jobs];
    std::unique_ptr<Shower> slices[jobs];
    std::atomic<int> next{0};
    std::atomic<bool> complete{false};
    D eyeUnit{};
    double horizon=0;
    void configure(){
        channel.configure();
        gain=smoothD((7.73e6-length(channel.eye))/2.07e6);
        eyeUnit=channel.eye*(1./std::max(1.,length(channel.eye)));
        horizon=std::acos(std::min(1.,radius/std::max(1.,length(channel.eye))));
    }
    void assist(){
        if(complete.load(std::memory_order_acquire))return;
        auto work=[&](int i){
            std::call_once(done[i],[&]{
                constexpr int edge[jobs+1]={431,202,132,97,66,42,23,10,-1};
                int64_t last=int64_t(std::floor(channel.view.preciseTime()/Event::period));
                auto s=std::make_unique<Shower>();
                s->channel.view=channel.view;
                s->configure();
                for(int64_t k=last-edge[i];k<last-edge[i+1];k++)s->emit(*Event::at(k));
                slices[i]=std::move(s);
            });
        };
        for(;;){
            int i=next.fetch_add(1,std::memory_order_relaxed);
            if(i>=jobs)break;
            work(i);
        }
        // The last worker may complete assigned slices on behalf of late
        // peers. Concatenation is chronological, independent of scheduling.
        std::call_once(prepared,[&]{
            configure();
            size_t particles=0,shadows=0;
            for(int i=jobs-1;i>=0;i--){
                work(i);
                particles+=slices[i]->channel.parcels.size();
                shadows+=slices[i]->scatter.particles.size();
            }
            channel.parcels.reserve(particles);
            scatter.particles.reserve(shadows);
            for(auto& s:slices){
                seen+=s->seen;
                visible+=s->visible;
                auto& visibleList=s->channel.parcels;
                auto& shadowList=s->scatter.particles;
                channel.parcels.insert(channel.parcels.end(),visibleList.begin(),visibleList.end());
                scatter.particles.insert(scatter.particles.end(),shadowList.begin(),shadowList.end());
                s.reset();
            }
            channel.partition();
            scatter.prepare();
            complete.store(true,std::memory_order_release);
        });
    }

    IN_LOFT static std::shared_ptr<const Shower> get(const Camera& input)
#ifdef PART_LOFT
    {
        Camera view=input;
        if(view.nearBody!=2){
            view.nearBody=2;
            view.nearEye[0]=double(view.pos.x)-world[2].pos.x;
            view.nearEye[1]=double(view.pos.y)-world[2].pos.y;
            view.nearEye[2]=double(view.pos.z)-world[2].pos.z;
        }
        const auto* eye=view.nearEye;
        if(eye[0]*eye[0]+eye[1]*eye[1]+eye[2]*eye[2]>=7.73*7.73)return nullptr;
        struct Slot{std::shared_ptr<Shower> sheet;uint64_t used=0;};
        static Slot slots[8];
        static std::mutex guard;
        static uint64_t stamp=0;
        std::shared_ptr<Shower> item;
        {
            std::lock_guard<std::mutex> hold(guard);
            Slot* pick=slots;
            for(auto& slot:slots){
                if(slot.sheet&&slot.sheet->channel.same(view)){pick=&slot;break;}
                if(slot.used<pick->used)pick=&slot;
            }
            if(!pick->sheet||!pick->sheet->channel.same(view)){
                pick->sheet=std::make_shared<Shower>();
                pick->sheet->channel.view=view;
                pick->sheet->channel.weatherVersion=transport::Wind::version();
            }
            pick->used=++stamp;
            item=pick->sheet;
        }
        item->assist();
        return item;
    }
#else
    ;
#endif
    IN_LOFT void draw(int x,int y,V d,F width,V& color,F depth)const
#ifdef PART_LOFT
    {
        const auto group=channel.bins[(y/loft::Air::binHeight)*channel.width+x/loft::Air::binWidth];
        if(group.empty())return;
        V direct(0),glow(0);
        F extinction=0;
        F limit=depth*1.e6f;
        for(unsigned id:group){
            const auto& p=channel.parcels[id];
            if(x>=p.right||x+int(sizeof(F)/4)<=p.left||y<p.low||y>=p.high)continue;
            if(!any(limit>p.lower))continue;
            V from(p.center),axis(p.axis);
            F along=dot(axis,d);
            F inv=1.f/(1.f+p.metric*sq(along));
            F center=(dot(d,from)+p.metric*along*p.back)*inv;
            auto visible=(center> -p.extent)&(center<limit+p.extent);
            if(!any(visible))continue;
            V v=d*center-from;
            F support=mask(sat(1.f-(dot(v,v)+p.metric*sq(dot(axis,v)))*p.invArea),visible);
            if(!any(support>0))continue;
            F radius=sqrtF(hi(.0000001f,support*inv));
            F half=p.radius*radius;
            F mass=p.depth*sq(support)*radius;
            if(any((center<half)|(limit-center<half))){
                F front=loft::Air::cumulative(-center/half);
                F back=loft::Air::cumulative((limit-center)/half);
                mass=mass*hi(0,back-front);
            }
            if(p.drift>0){
                F midpoint=.5f*(hi(-half,lo(half,-center))+hi(-half,lo(half,limit-center)));
                V position=v+d*midpoint;
                V local=(position+axis*(dot(position,axis)*p.shift))*p.reciprocal;
                V phase=V(34.15f,69.91f,5.641f)*p.phase;
                if(joined()){const V n=(local-axis*(dot(local,axis)*.86f))*5.3f+phase;const F a=noise(n),b=noise(n*2.7f+phase),c=hi(.02f,1.f+1.8f*a+1.1f*b);mass=mass*mix(1.f,sq(c)*.66f,p.drift);direct=direct+V(p.flux)*(mass*p.light);glow=glow+V(p.ambient)*mass;extinction=extinction+mass;continue;}
                F a=noise(local*3.721f+phase);
                F b=noise(local*9.137f+phase*2.821f);
                F c=hi(.13f,1.f+1.153f*a+.576f*b);
                F dose=sq(c)*.815f;
                mass=mass*mix(1.f,dose,p.drift);
            }
            direct=direct+V(p.flux)*(mass*p.light);
            glow=glow+V(p.ambient)*mass;
            extinction=extinction+mass;
        }
        if(!any(extinction>0))return;
        // Exact collinear single scattering in two limits. In transmission
        // every first scatter path traverses the full thickness. A photon
        // returning toward the source crosses its initial path twice.
        // Couple the two limits by angle. A diffuse second-scattering term
        // uses part of the unescaped power. Evaluate thin limits directly
        // to retain dim energy on black at grazing incidences.
        F mu=dot(d,key()),forward=sq(sat(.5f+.5f*mu));
        F transmission=iceflow::extinction(extinction);
        F integral=sel(extinction<.008f,1.f-extinction*(.5f-extinction*.16666667f),
                       (1.f-transmission)/hi(.0001f,extinction));
        F reflection=.5f*(1.f+transmission)*integral;
        F first=mix(reflection,transmission,forward);
        F back=loft::Air::phase(mu,-.338f);
        V scatter(mix(back,loft::Air::phase(mu,.419f),.641f),
                  mix(back,loft::Air::phase(mu,.469f),.662f),
                  mix(back,loft::Air::phase(mu,.547f),.689f));
        F multiple=.174f*hi(0,integral-first);
        if(joined()){const F dim=F(float(lunarTry(1)));direct=direct*dim;glow=glow*dim;}
        V energy=iceflow::linear(color)*transmission+direct*(scatter*(.597f*first)+V(multiple,multiple,multiple))+glow*integral;
        color=sel(extinction>0,iceflow::display(energy),color);

    }
#else
    ;
#endif
};
} // namespace peri::geo::meteoric
