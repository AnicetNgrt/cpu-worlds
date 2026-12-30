#pragma once
// The overshooting jet feeds a gravity intrusion where its parcel's
// buoyancy changes sign. In a stratified atmosphere the outer radius
// of sustained supply obeys R^3 = R0^3 + 3 lambda N Q t^2/(2 pi).
// Recent emission rolls over the head while earlier ejecta move into
// a sheared, vertically settling cap in the ambient flow.
    struct Intrusion {
        static constexpr int count=22;
        static constexpr double pi=3.141592653589793,lambda=.20;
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
            duration=jet.life*3.13;
            const double turn=jet.life*(1.-1./3.419);
            const double packet=duration/count;
            const double clock=(time-turn)/packet+random(jet.seed+317)*231.;
            double floor=std::floor(clock),fraction=clock-floor;
            const double ashFine=speed(.0000057),ashCoarse=speed(.000171);
            for(int i=0;i<count;++i){
                int64_t epoch=int64_t(floor)-i;
                unsigned seed=jet.seed+unsigned(epoch)*0xf89173a5u;
                double elapsed=(i+fraction)*packet;
                double age=turn+elapsed,life=elapsed/duration;
                double dose=jet.pressure(time-age);
                double shell=radius(elapsed);
                double phi=std::remainder(double(epoch)*2.399963229728653+6.28318530718*random(jet.seed)
                                       +.371*(random(seed+93)-.5),6.28318530718);
                double cs=std::cos(phi),sn=std::sin(phi);
                double settling=(seed&1)?ashFine:ashCoarse;
                double drift=std::log1p(.041*age)/.041;
                D lateral=jet.east*cs+jet.north*sn;
                double thickness=rate*elapsed/(pi*shell*shell);
                double offset=(.317+.535*random(seed+2))*shell;
                double lift=.189*neutral.rise/Jet::N;
                double phase=Jet::N*(age-neutral.time);
                double height=neutral.height+lift*std::sin(phase)*std::exp(-.131*phase);
                height+=thickness*(.297*random(seed+3)-.148);
                height-=elapsed*settling;
                D p=jet.mean*(.786*age)+jet.gust*drift+jet.up*height+lateral*offset;
                double r=shell*(.69+.367*random(seed+4))+.39*neutral.radius;
                double vertical=.677*neutral.radius+.561*thickness;
                double stretch=std::clamp(vertical/r,.121,.81);
                // The fading tail of the jet transfers continuously
                // into these older parcels. Fine ash persists aloft.
                double ramp=fade(float((age/jet.life-1.)*3.419+1.));
                double alive=retention*ramp*fade(float((1.-life)*2.491));
                double volume=pi*jet.width*jet.width*jet.nozzle*packet;
                double mass=volume*jet.ash*jet.feed*dose*alive;
                double optical=Jet::extinction*mass/(.8975979010256552*r*r*stretch);
                out[i]={p,jet.up,r,optical,random(seed+5),0.,stretch,age,turn+duration,
                        0.,neutral.height,volume,mass,seed};
            }
            return count;
        }
    };
