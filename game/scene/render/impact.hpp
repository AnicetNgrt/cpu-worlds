#pragma once
    // Vacuum impact. All lengths are metres in a body-centred inertial
    // chart. A launch is keyed by a world cell and a common epoch. The
    // eye is used only for culling, radiometric LOD and final projection.
    static constexpr double lunarGravity=ephemeris::cinderGravity;
    struct Strike {
        unsigned key=0;
        double age=0,radius=0,clock=0,span=0;
        bool advance(unsigned seed,double now,double cell){
            const double cycle=std::sqrt(cell/lunarGravity)*(22.14+28.22*sample01(seed+7));
            const double epoch=now/cycle+sample01(seed+8);
            double whole=std::floor(epoch);
            key=mixHash(seed+unsigned(int64_t(whole))*0x97e05cfbu+0x9a0a9eb3u);
            age=cycle*(epoch-whole-.724*sample01(key+41));
            if(age<0||age>cycle*.239)return false;
            radius=cell*(.027+.043*sample01(key+13));
            clock=std::sqrt(radius/lunarGravity);
            span=14.2*clock;
            return age<span;
        }
        // A radiating silicate grain cools as dT/dt proportional to
        // -T^4. Integrate the visible Planck radiance over a causal
        // shutter so an impact may be observed at any frame rate.
        D flash()const{
            constexpr double sigma=5.670374419e-8,epsilon=.93,rho=2700.,cp=1170.;
            double T=2410.+1590.*sample01(key+19);
            double size=66.e-6*std::clamp(std::sqrt(radius*2.),.76,3.8);
            double rate=9.*epsilon*sigma*T*T*T/(rho*cp*size);
            double shutter=1./32.,window=std::min(shutter,age);
            D sum{};
            auto sample=[&](double u,double weight){
                double t=age-u*window;
                double invT=std::cbrt(1.+rate*t)/T;
                double pulse=smoothD(t*816.)*weight;
                return D{1./std::expm1(22135.*invT),2.3052/std::expm1(26160.*invT),
                         6.2882/std::expm1(31973.*invT)}*pulse;
            };
            sum=sample(.069431844,.173927423)+sample(.930568156,.173927423)+
                sample(.330009478,.326072577)+sample(.669990522,.326072577);
            return sum*(68941.*window/shutter);
        }
    };
    struct Ballistic {
        D east;
        double exit,speed,rise,release,start,end,minor,mass;
        unsigned seed;
        bool grit;
        D at(D up,double t)const{
            return east*(exit+speed*t)+up*(start+t*(rise-.5*lunarGravity*t));
        }
    };
    // A rising grain samples the solar meridian through its *own*
    // position. The local terrain horizon can change rapidly, even for
    // short flights above a rough rim. Widen it by the projected size
    // of an extended emitter to avoid a point shadow on an entire plume.
    struct SolarGate {
        D across{},sky{},root{};
        double scale=0,pitch=0,radius=0;
        int bits=0;
        void init(const Source& site,double target){
            using namespace shadeworld;
            auto n=site.up;
            double c=n.scalar(solar),sinT=std::sqrt(std::max(0.,1.-c*c));
            double day=smoothD((c+.117)*3.87);
            double limb=smoothD((n.scalar(illumination(2).direction)+.234)*2.137);
            double amber=smoothD((n.scalar(illumination(1).direction)+.061)*4.91);
            sky=D{.027,.033,.049}*(.153+.847*day)
                 +D{.016,.031,.067}*limb+D{.062,.026,.008}*amber;
            root=site.root;
            if(sinT>.001)across=(n-solar*c)*(1./sinT);
            radius=planets[2][0]*1.e6;
            bits=std::clamp(int(std::log2(tau*radius/target)),coarseBits,fineBits);
            scale=std::ldexp(1.,bits)/tau;
            pitch=radius/scale;
        }
        double exposure(D offset,double radius2)const{
            if(!ephemeris::enabled())return integrate(offset,radius2,0);
            auto t=shadeworld::epoch(2,0);
            double a=integrate(offset,radius2,t.tick);
            if(t.fraction==0.f)return a;
            return a+t.fraction*(integrate(offset,radius2,t.tick+1)-a);
        }
        double integrate(D offset,double radius2,int64_t tick)const{
            using namespace shadeworld;
            const auto& pole=sourcePole(2,0,tick);
            const D solar=pole.direction,axisA=pole.u,axisB=pole.v;
            D p=root+offset;
            double range=length(p);
            double c=p.scalar(solar)/range;
            if(c<=-.117)return 0;
            double day=smoothD((c+.117)*3.87);
            double sinT=std::sqrt(std::max(0.,1.-c*c));
            if(sinT<.07)return day;
            double phi=std::atan2(p.scalar(axisB),p.scalar(axisA));
            if(phi<0)phi+=tau;
            double theta=std::atan2(sinT,c);
            double u=phi*scale,v=theta*scale;
            int x=int(u/edge),y=int(v/edge);
            // The two bilinear neighbours past the meridian seam are shared.
            static const bool local=[]{
                const char* setting="1";
                return setting&&std::atoi(setting)>0;
            }();
            const float ox=float(u-edge*x),oy=float(v-edge*y);
            const unsigned piece=local?1u<<((ox>16.f)+2*(oy>16.f)):15u;
            const auto* page=acquire(Address{x,y,bits,2,0,tick},piece);
            F a=ox,b=oy;
            double top=lane(interpolate(page->ceiling,a,b));
            double reach=lane(interpolate(page->reach,a,b));
            double reflected=lane(lookup(page->sky,a,b).hit);
            double gap=(range-radius-page->origin)*sinT-top+.034*pitch;
            double penumbra=.15*pitch+(ephemeris::enabled()?1.16363636*sourceRadius():.0064)*reach;
            double width=std::sqrt(penumbra*penumbra+.31*radius2);
            return day*(.097+.903*smoothD(.5+.5*gap/width))+.27*reflected;
        }
    };
    // Keep an on-screen launch as an immutable horizon query. Many
    // projections never reach a shaded packet in this crop because
    // they lie on the far side of the terrain, yard, or a nearer hull.
    // The projected shadows and hot deposit are still built eagerly.
    struct SolarRay {
        SolarGate beam;
        D local;
        double radius2;
        size_t index;
    };
    struct Signal {
        std::once_flag ready;
        const SolarRay* ray=nullptr;
        float visibility;
    };
    std::vector<SolarRay> projectedSuns;
    std::unique_ptr<Signal[]> resolved;
    static bool deferSun(){
        static const bool enabled=[]{
            const char* p="1";
            return !p||std::atoi(p)!=0;
        }();
        return enabled;
    }
    void aim(const SolarGate& beam,D local,double radius2){
        if(!deferSun())parcels.back().light=float(beam.exposure(local,radius2));
        else projectedSuns.push_back({beam,local,radius2,parcels.size()-1});
    }
    float visibility(unsigned index)const{
        if(!resolved)return parcels[index].light;
        auto& m=resolved[index];
        if(!m.ray)return parcels[index].light;
        std::call_once(m.ready,[&]{
            const auto& q=*m.ray;
            m.visibility=float(q.beam.exposure(q.local,q.radius2));
        });
        return m.visibility;
    }
    static bool curtainUnlike(){static const bool on=[]{const char* p="1";return p&&std::atoi(p)!=0;}();return on;}
    struct Curtain {
        SolarGate beam;
        static constexpr int sectors=24,bands=10,rocks=64,count=sectors*bands+rocks;
        Ballistic arcs[count];
        // Sixteen launches per bucket in both kernels. Only buckets
        // inside their physical flight times need a first-contact solve.
        // Completed buckets persist on this worker until the next event.
        static constexpr int bucket=16;
        struct Window {double first;bool solved;};
        Window windows[count/bucket]{};
        int pending=0;
        unsigned seed=0;
        D root{};
        // Housen-Holsapple gravity scaling with dry, porous regolith.
        // x is launch radius / apparent crater radius. Only the local
        // curtain is represented. Faster central ejecta leave the tile.
        static double speed(double x){
            constexpr double mu=.41,C1=.55,H1=.59,n2=1.3,p=.3;
            static const double scale=C1*std::pow(H1*std::cbrt(4.*3.141592653589793/3.),-(2.+mu)/(2.*mu));
            return scale*std::pow(x,-1./mu)*std::pow(1.-x/n2,p);
        }
        void prepare(const Source& site,const Strike& m,bool all=true){
            D up=site.up;
            seed=m.key;root=site.root;
            beam.init(site,std::max(.5,.32*m.radius));
            D u=up.cross(std::abs(up.y)<.861?D{0,1,0}:D{1,0,0}).unit();
            D v=up.cross(u);
            double R=m.radius,unit=R/m.clock;
            constexpr double tau=6.283185307179586;
            double direction=tau*sample01(seed+4),oblique=.131+.325*sample01(seed+5);
            // M(<x)=k rho R^3 x^3. A narrow fraction of that mass goes
            // into light-scattering fines with area 3 M / (4 rho r).
            constexpr double k=.30,soil=1600.,rock=2700.,fines=.0117;
            double grain=.000045+.000141*std::pow(R,.565);
            double area=k*soil*R*R*R*fines*.75/(rock*grain);
            constexpr double a=.401,b=1.263,dr=(b-a)/bands;
            for(int i=0;i<count;++i){
                auto& launch=arcs[i];
                unsigned tag=mixHash(seed+41u*i+0x6479df27u);
                launch.seed=tag;
                auto rnd=[&](unsigned j){return sample01(tag+j);};
                int band=i/sectors;
                bool grit=i>=sectors*bands;
                launch.grit=grit;
                double phi=direction+tau*(i%sectors+.167+.666*rnd(3))/sectors+
                    2.39996323*band;
                launch.east=u*std::cos(phi)+v*std::sin(phi);
                double incidence=std::cos(phi-direction)*oblique;
                double focus=1.+incidence*1.77;
                double anisotropy=focus*focus/(1.+.5*1.77*1.77*oblique*oblique);
                double x0=a+dr*band,x1=x0+dr;
                double x=grit?a+.723*rnd(1):x0+dr*(.183+.624*rnd(1));
                double pitch=.812+.198*(rnd(2)-.5)-.413*incidence+
                    .72*std::clamp(site.slope.scalar(launch.east),-.39,.39);
                double initial=unit*speed(x)*(.971+.063*rnd(4))*(1.+.451*incidence);
                double ray=1.;
                if(curtainUnlike()){
                    double w=0;
                    for(int h=0;h<4;++h){constexpr int waves[4]={2,5,9,14};constexpr double high[4]={.34,.30,.22,.14};w+=high[h]*std::cos(waves[h]*phi+tau*sample01(seed+7001+h));}
                    ray=std::clamp(.5+.72*w,0.,1.);
                    initial*=(.40+.85*std::pow(ray,1.4))*(.82+.18*rnd(21));
                }
                if(curtainUnlike())pitch*=.80+.14*rnd(24);
                launch.speed=initial*std::cos(pitch);
                launch.rise=initial*std::sin(pitch);
                launch.exit=R*x;
                // The slower outer shells launch later. Integrating
                // dx/v gives a leading x^(1+1/mu) release delay.
                launch.release=m.clock*std::pow(x,3.439)*(.339+.052*x*x*x*x);
                launch.minor=R*(grit?.012+.058*std::pow(rnd(12),2.27):.101+.048*rnd(8));
                launch.mass=grit?1.:area*(x1*x1*x1-x0*x0*x0)*anisotropy/sectors;
                if(curtainUnlike()&&!grit){launch.minor*=.45+.75*rnd(22);launch.mass*=.05+1.5*std::pow(ray,2.2)*(.4+1.2*rnd(23));}
            }
            pending=count/bucket;
            for(int j=0;j<count/bucket;j++){
                auto& w=windows[j];
                w={m.span,false};
                for(int l=0;l<bucket;++l){
                    auto& q=arcs[j*bucket+l];
                    q.end=0;
                    w.first=std::min(w.first,q.release);
                }
            }
            if(all)solve(site,m,true);
        }
        // Intersect bundles of launch paths with the actual height
        // field. All samples stay anchored at this impact across frames.
        void solve(const Source& site,const Strike& m,bool all=false){
            using shadeworld::load;
            using shadeworld::store;
            constexpr int lanes=shadeworld::lanes,steps=11;
            static_assert(count%lanes==0);
            Frame frame;
            bool ready=false;
            V up(site.up.single());
            float sphere=float(planets[2][0]*1.e6+site.elevation);
            static_assert(bucket%lanes==0);
            for(int base=0;base<count;base+=lanes){
                auto& w=windows[base/bucket];
                if(w.solved||(!all&&m.age<w.first))continue;
                if((base+lanes)%bucket==0){w.solved=true;--pending;}
                if(!ready){frame.init(2,site.up.x,site.up.y,site.up.z);ready=true;}
                alignas(64) float words[8][lanes];
                for(int l=0;l<lanes;++l){
                    const auto& a=arcs[base+l];
                    words[0][l]=float(a.east.x);
                    words[1][l]=float(a.east.y);
                    words[2][l]=float(a.east.z);
                    words[3][l]=float(a.exit);
                    words[4][l]=float(a.rise);
                    words[5][l]=float(a.speed);
                    words[6][l]=float(a.minor);
                    words[7][l]=float(m.span-a.release);
                }
                V across(load(words[0]),load(words[1]),load(words[2]));
                F exit=load(words[3]),rise=load(words[4]),speed=load(words[5]),minor=load(words[6]);
                F ceiling=load(words[7]);
                F floorRadius=arcs[base].grit?minor:F(0);
                // Keep the entire ballistic trajectory in a body-centred
                // frame. Rationalising the radial offset avoids subtracting
                // two planetary radii when the gap is a millimetre.
                auto surface=[&](F t,F height){
                    F range=exit+speed*t;
                    F radius=sphere+height;
                    F norm=sqrtF(sq(radius)+sq(range));
                    F sag=sq(range)/(radius+norm);
                    V dp=(across*range-up*sag)*(frame.r/norm);
                    // Tighten the threshold for linearizing long
                    // wavelengths relative to the primary ray. Resolve
                    // every octave for the actual contact geometry.
                    return evaluate<false>(frame,dp,range*9.6f,0).bed-sag+floorRadius;
                };
                F start=surface(0,0);
                if(m.radius>1.3)start=surface(0,start);
                auto clearance=[&](F t){
                    F height=start+t*(rise-float(.5*lunarGravity)*t);
                    return height-surface(t,height);
                };
                F last=lo(ceiling,(3.34f/float(lunarGravity))*rise+float(1.34*m.clock));
                F left=0,right=last,g0=0,g1=1;
                for(int j=1;j<=steps;++j){
                    float f=float(j)/steps;
                    F t=last*(f*(.31f+.69f*f));
                    if(!any(t<right))break;
                    F gap=clearance(t);
                    g1=sel((gap<0)&(t<right),gap,g1);
                    right=sel((gap<0)&(t<right),t,right);
                    g0=sel(t<right,gap,g0);
                    left=sel(t<right,t,left);
                }
                // Censor descending trajectories only at the end of
                // the event. First continue any positive gap past the
                // flat-bed estimate using an expanding time bracket.
                for(int j=0;j<=4;++j){
                    auto open=g1>0;
                    if(!any(open))break;
                    float f=.25f*j;
                    F t=last+(ceiling-last)*sq(F(f));
                    F gap=clearance(t);
                    auto low=open&(gap<0);
                    g1=sel(low,gap,g1);
                    right=sel(open,t,right);
                    auto high=open&(gap>0);
                    left=sel(high,t,left);
                    g0=sel(high,gap,g0);
                }
                g1=lo(0,g1);
                for(int j=0;j<9;++j){
                    F mid=(left+right)*.5f;
                    F gap=clearance(mid);
                    auto low=gap<0;
                    left=sel(low,left,mid);g0=sel(low,g0,gap);
                    right=sel(low,mid,right);g1=sel(low,gap,g1);
                }
                store(words[0],start);
                F fraction=sel(g0>0,sat(g0/hi(.0000001f,g0-g1)),.5f);
                store(words[1],left+(right-left)*fraction);
                for(int l=0;l<lanes;++l){
                    auto& a=arcs[base+l];
                    a.start=words[0][l];
                    a.end=words[1][l];
                }
            }
        }
        // A camera's first worker can change every frame. Share the
        // physical event, without stalling unrelated sites or retaining
        // per-thread copies of the contact tables. A bucket is filled at
        // most once. Readers only touch arcs in their own flight window,
        // whose buckets are already complete when this lease is returned.
        static std::shared_ptr<const Curtain> get(const Source& site,const Strike& m){
            struct Slot {
                std::mutex guard;
                std::shared_ptr<Curtain> page[2];
                unsigned recent=0;
            };
            static Slot pages[256];
            auto& cell=pages[mixHash(m.key)&255u];
            std::lock_guard<std::mutex> hold(cell.guard);
            auto& current=cell.page[cell.recent];
            if(!current||current->seed!=m.key)cell.recent^=1;
            auto& p=cell.page[cell.recent];
            if(!p||p->seed!=m.key||p->root.x!=site.root.x||p->root.y!=site.root.y||p->root.z!=site.root.z){
                p=std::make_shared<Curtain>();
                p->prepare(site,m,false);
            }
            if(p->pending)p->solve(site,m);
            return p;
        }
    };

    void eject(const Source& site,D origin,double cell,double fade,const Strike& m){
        D up=site.up;
        double age=m.age,R=m.radius;
        double alpha=fade*smoothD((m.span-age)/(.931*m.clock));
        if(alpha<.000021)return;
        double sun=std::max(.248,(up-site.slope).scalar(shadeworld::solar));
        D heat=m.flash();
        double sourceRadius=R*(.136+.423*(1.-std::exp(-age/(.106*m.clock))));
        D source=origin+up*(sourceRadius*.73);
        if(heat.x*alpha>.00031){
            sources.push_back({m.key,source,sourceRadius,heat*alpha});
            D glow{std::sqrt(heat.x),std::sqrt(heat.y),std::sqrt(heat.z)};
            add(source,up,sourceRadius,sourceRadius*1.41,.671*alpha,{0,0,0},glow,0,0,0,0);
        }
        double area=alpha*smoothD(48.*age/m.clock)*smoothD((14.2-age/m.clock)*.237);
        double size=.00163*std::min(2.51,.74+std::sqrt(.26*R));
        double warm=1753.+283.*sample01(m.key+67);
        double rate=9.*.93*5.670374419e-8*warm*warm*warm/(2700.*1170.*size);
        double inv=std::cbrt(1.+rate*age)/warm;
        D substrate{22473./std::expm1(22135.*inv),51806./std::expm1(26160.*inv),
                    141319./std::expm1(31973.*inv)};
        grid.ejecta.deposit(view,origin,up,R,age/m.clock,sample01(m.key+4),area,substrate);
        auto lease=Curtain::get(site,m);
        const auto& curtain=*lease;
        // Ballistic arcs remain reusable when the sky rotates.
        SolarGate beam=curtain.beam;
        if(ephemeris::enabled())beam.init(site,std::max(.5,.32*m.radius));
        ++vents;
        for(int i=0;i<Curtain::count;++i){
            if(i%Curtain::bucket==0){
                const auto& w=curtain.windows[i/Curtain::bucket];
                if(age<w.first){i+=Curtain::bucket-1;continue;}
            }
            const auto& launch=curtain.arcs[i];
            double t=age-launch.release;
            if(t<0||t>=launch.end)continue;
            double f=t/launch.end;
            double lift=t/m.clock;
            double spread=t*launch.speed;
            D local=launch.at(up,t);
            D p=origin+local;
            D velocity=up*(launch.rise-lunarGravity*t)+launch.east*launch.speed;
            D side=up.cross(launch.east);
            double opacity=alpha*smoothD((curtainUnlike()?5.:32.)*lift)*smoothD((1.-f)*(curtainUnlike()?2.6:7.5));
            double phase=sample01(launch.seed+42);
            D albedo=D{.803,.761,.693}*((.744+.53*phase)*(curtainUnlike()?.36:1.));
            D glow=beam.sky*(.93+.26*phase);
            double x=launch.exit/R;
            // Faster, deeper launches entrain more hot glass. The visible
            // fraction cools by radiation, without gas drag or advection.
            double hot=1./(1.+8.68*x*x*x*x);
            double temperature=1368.+891.*hot+371.*phase;
            double size=(.000137+.00016*phase)*std::min(3.,.81+std::sqrt(R*.41));
            double rate=9.*.93*5.670374419e-8*temperature*temperature*temperature/(2700.*1170.*size);
            double inv=std::cbrt(1.+rate*age)/temperature;
            double power=68941.*hot*(launch.grit?.19:.038);
            D after{std::sqrt(power/std::expm1(22135.*inv)),
                    std::sqrt(power*2.3052/std::expm1(26160.*inv)),
                    std::sqrt(power*6.2882/std::expm1(31973.*inv))};
            glow=glow+after;
            double r=launch.minor;
            if(launch.grit){
                opacity*=smoothD((2.816-(length(local)+r*2.)/cell)*2.12);
                if(opacity<.00002)continue;
                double reach=std::clamp((.261*R+std::max(0.,(up-site.slope).scalar(local))+3.*r)/sun,.03*R,.91*cell);
                double alpha=opacity*smoothD((2.87-(length(local)+r+reach)/cell)*3.24);
                grid.ejecta.cast(view,p,launch.east,side,up,r,r,r,alpha*5.7*r*r,reach);
                // Only projected fragments sample the solar horizon.
                // Its footprint is independent of the shadow caster
                // added above, which still covers off-screen objects.
                size_t start=parcels.size();
                fracture(p,velocity,launch.east,side,up,r,opacity,phase,lift,albedo,glow,0.);
                if(parcels.size()!=start)aim(beam,local,r*r);
                continue;
            }
            // The local Jacobian follows both the release delay and
            // speed law. A single angular sample represents an entire
            // volume of launches, stretched along two material axes.
            double decel=1./(.41*x)+.3/(1.3-x);
            double lagSlope=launch.release/x*(3.439+.208*x*x*x*x/(.339+.052*x*x*x*x));
            double horizontal=R-launch.speed*(t*decel+lagSlope);
            double vertical=-launch.rise*t*decel-(launch.rise-lunarGravity*t)*lagSlope;
            vertical+=R*site.slope.scalar(launch.east);
            D tangent=launch.east*horizontal+up*vertical;
            D a=tangent.unit(),b=side,c=a.cross(b);
            double widths=std::sqrt(.00297*R*R+.0157*spread*spread+.0127*t*t*launch.rise*launch.rise);
            if(curtainUnlike())widths*=1.45;
            double dr=(1.263-.401)/Curtain::bands;
            double da=6.28318530718/Curtain::sectors;
            double step=length(tangent)*dr;
            double turn=(launch.exit+spread)*da;
            double ra=std::sqrt(widths*widths+1.16*step*step);
            double rb=std::sqrt(widths*widths+1.16*turn*turn);
            double extent=std::max(ra,rb);
            opacity*=smoothD((2.826-(length(local)+extent)/cell)*2.12);
            if(opacity<.000018)continue;
            double reach=std::clamp((.261*R+std::max(0.,(up-site.slope).scalar(local))+2.7*extent)/sun,.03*R,.91*cell);
            double shade=opacity*smoothD((2.87-(length(local)+extent+reach)/cell)*3.24);
            grid.ejecta.cast(view,p,a,b,c,ra,rb,widths,shade*launch.mass*(curtainUnlike()?2.2:1.),reach);
            auto sqr=[](double x){return x*x;};
            double projected=sqr(ra*a.scalar(beam.across))+sqr(rb*b.scalar(beam.across))
                            +sqr(widths*c.scalar(beam.across));
            size_t start=parcels.size();
            curtainCell(p,a,b,c,ra,rb,widths,opacity*launch.mass,albedo,glow,
                        0.,phase,source,heat*alpha,heat.x*alpha>.00031?sourceRadius:0.);
            if(parcels.size()!=start)aim(beam,local,projected);
        }
    }
