#pragma once
// The overshooting jet feeds a gravity intrusion where its parcel's
// buoyancy changes sign. In a stratified atmosphere the outer radius
// of sustained supply obeys R^3 = R0^3 + 3 lambda N Q t^2/(2 pi).
// Recent emission rolls over the head while earlier ejecta move into
// a sheared, vertically settling cap in the ambient flow.
    struct Intrusion {
        // Ash is emitted in short pieces near the column. Once a piece has spread as wide as the wind carries it before the next one, pieces twice as long take over, so a few of them follow the wind in true time without a gap.
        static constexpr int kinds=3,count=52;
        static constexpr double pi=3.141592653589793,lambda=.20,shortest=.16,cross=1.4,reach=12.;
        Boundary neutral;
        double rate=0,coefficient=0,retention=0,duration=0;
        double speed(double diameter)const{
            constexpr double density=2570.,gas=.571,viscosity=.000024;
            double initial=(density-gas)*Jet::gravity*(diameter*diameter)/(18.*viscosity);
            double u=initial;
            for(int i=0;i<8;i++){
                double reynolds=gas*diameter*u/viscosity;
                u=initial/(1.+.15*std::pow(reynolds,.687));
            }
            return u;
        }
        double radius(double age)const{
            double a=1.21*neutral.radius;
            return std::cbrt(a*a*a+coefficient*age*age);
        }
        int release(const Jet& jet,double time,Thermal* out){
            if(jet.peak<700.)return 0;
            jet.march(time,jet.life,jet.seed,32,&neutral);
            if(neutral.radius<=0.||neutral.rise<=0.)return 0;
            retention=fade(float((jet.life-neutral.time)*4.37/jet.life));
            if(retention<=0.)return 0;
            rate=pi*neutral.radius*neutral.radius*neutral.rise;
            coefficient=(1.5/pi)*lambda*Jet::N*rate;
            const double turn=jet.life*(1.-1./3.419),carried=.786*beacons::magnitude(jet.mean)+.2*beacons::magnitude(jet.gust);
            const double fine=speed(.0000057),coarse=speed(.000171),first=1.21*neutral.radius;
            const D downwind=jet.mean.unit();
            double start[kinds+1]={};
            for(int kind=1;kind<kinds;++kind){
                const double wide=std::max(first,(shortest*jet.life*double(1<<kind)*carried*(1./.85)-.39*neutral.radius)*(1./.87));
                start[kind]=std::max(kind==1?.8*jet.life:1.6*start[kind-1],std::sqrt((wide*wide*wide-first*first*first)/coefficient));
            }
            duration=jet.life*reach;
            const auto pieces=[&](double until){double n=0;for(int kind=0;kind<kinds;++kind)n+=std::max(0.,(kind+1<kinds?std::min(until,cross*start[kind+1]):until)-start[kind])/(shortest*jet.life*double(1<<kind));return n;};
            for(int turnwise=0;turnwise<3;++turnwise)duration*=std::min(1.,(count-6)/pieces(duration));      // a thin column in strong wind: a shorter trail
            int made=0;
            for(int kind=0;kind<kinds;++kind){
            const bool last=kind+1==kinds;
            const double packet=jet.life*shortest*double(1<<kind),end=last?duration:std::min(duration,cross*start[kind+1]);
            const double clock=(time-turn)/packet+random(jet.seed+317+kind)*231.;
            const double floor=std::floor(clock),fraction=clock-floor;
            const auto passed=[&](int k,double t){return fade(float((t/start[k]-1.)/(cross-1.)));};
            for(int i=int(start[kind]/packet);i<int(end/packet)+1&&made<count;++i){
                const int64_t epoch=int64_t(floor)-i;
                const unsigned seed=jet.seed+unsigned(epoch)*0xf89173a5u+unsigned(kind)*0x3c6ef35fu;
                const double elapsed=(i+fraction)*packet,share=(kind?passed(kind,elapsed):1.f)*(last?1.f:1.f-passed(kind+1,elapsed));
                if(share<=0.||elapsed>=duration)continue;
                const double age=turn+elapsed,life=elapsed/duration;
                const double aged=1.-std::exp(-elapsed/jet.life);
                double dose=jet.pressure(time-age);dose+=(.92-dose)*aged;      // single puffs have run into one another
                double shell=radius(elapsed);
                double phi=std::remainder(double(epoch)*2.399963229728653+6.28318530718*random(jet.seed)
                                       +.371*(random(seed+93)-.5),6.28318530718);
                double cs=std::cos(phi),sn=std::sin(phi);
                const double grain=random(seed+6),drop=elapsed*fine*std::pow(coarse/fine,grain*grain);      // most of the ash is fine and stays up, the few coarse grains sink out as a thin veil
                double drift=std::log1p(.041*age)/.041;
                D lateral=jet.east*cs+jet.north*sn;
                lateral=lateral-downwind*(.75*aged*lateral.scalar(downwind));      // it spreads across the wind; along it one piece runs into the next
                double thickness=rate*elapsed/(pi*shell*shell);
                double offset=(.317+.535*random(seed+2))*shell;
                double lift=.189*neutral.rise/Jet::N;
                double phase=Jet::N*(age-neutral.time);
                double height=neutral.height+lift*std::sin(phase)*std::exp(-.131*phase);
                height+=thickness*(.297*random(seed+3)-.148)+.55*neutral.radius*aged*(random(seed+11)-.5);
                height-=drop;
                D p=jet.mean*(.786*age)+jet.gust*drift+jet.up*height+lateral*offset;
                double r=shell*(.69+.367*random(seed+4))+.39*neutral.radius;
                double vertical=.677*neutral.radius+.561*thickness+.4*drop;      // grains of a piece differ in size, so it falls as a veil
                double stretch=std::clamp(vertical/r,.121,1.7);
                // The fading tail of the jet transfers continuously
                // into these older parcels. Fine ash persists aloft.
                double ramp=fade(float((age/jet.life-1.)*3.419+1.));
                double alive=retention*share*ramp*fade(float((1.-life)*2.491))*fade(float(1.6*(height-.7*drop)/neutral.height));
                // Grains clump and fall out: what is left in the air shrinks with age, so the far trail is a thin veil.
                const double lost=elapsed/(1.4*jet.life);alive/=1.+lost*std::sqrt(lost);
                double volume=pi*jet.width*jet.width*jet.nozzle*packet;
                double mass=volume*jet.ash*jet.feed*dose*alive;
                double optical=Jet::extinction*mass/(.8975979010256552*r*r*stretch);
                optical-=.006;      // nobody sees less
                if(optical<=0.)continue;
                out[made++]={p,jet.up,r,optical,random(seed+5),0.,stretch,age,turn+duration,
                        0.,neutral.height,volume,mass,seed};
            }}
            return made;
        }
    };
