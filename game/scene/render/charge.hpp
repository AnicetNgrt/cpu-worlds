#pragma once
// The two suspended grain populations have finite surface area and
// opposite charges. Collisions drive a leaky capacitor during each gas
// pulse. Its current and the breakdown time depend on the conduit alone.
    struct Charge {
        unsigned key=0;
        double start=0,duration=0,gap=0,threshold=0,field=0;
        double time=0,window=0,epoch=0;
        static constexpr double pi=3.141592653589793,epsilon=8.8541878128e-12;
        static double period(const Jet& jet){
            return (9.+2.61*std::log(jet.peak/70.))*(.815+.38*random(jet.seed+372));
        }
        void solve(const Vent& v,const Jet& jet,double now){
            if(v.heat*v.activity<.113f)return;
            const double T=period(jet);
            double origin=random(jet.seed+429)*T;
            epoch=std::floor((now-origin)/T);
            key=jet.seed+unsigned(int64_t(epoch))*0x439ae56bu;
            window=T;
            start=origin+epoch*T;
            duration=(.657+.248*random(key+41))*(v.level==8?1.:v.level==5?1.37:1.62);
            gap=jet.width*(.844+.411*random(key+47));
            threshold=7.41e4*(.742+.536*random(key+43));
            constexpr double density=2570.,fine=.0000057,coarse=.000171;
            double countFine=6*jet.ash/(pi*fine*fine*fine*density);
            double countCoarse=36*6*jet.ash/(pi*coarse*coarse*coarse*density);
            double crossSection=(pi*.25)*(fine+coarse)*(fine+coarse);
            double area=pi*std::min(countFine*fine*fine,countCoarse*coarse*coarse);
            double relative=1.67+.183*jet.nozzle;
            double cap=(.487+.351*random(key+14))*1.e-6*area;
            constexpr int samples=12;
            const double rest=T*(.086+.183*random(key+26));
            const double dt=.53*T/samples;
            for(int j=0;j<samples;++j){
                double t=start+rest+j*dt;
                double pulse=jet.pressure(t+.5*dt);
                double dose=v.heat*v.activity*pulse;
                double k=countCoarse*crossSection*relative*dose;
                double decay=k+2.5/T;
                double target=k*cap*dose*gap/(epsilon*decay);
                double next=target+(field-target)*std::exp(-decay*dt);
                if(next>=threshold){
                    time=t+std::log((target-field)/(target-threshold))/decay;
                    field=threshold;
                    return;
                }
                field=next;
            }
        }
        double luminous(double now,double delay=0.)const{
            if(field<threshold||threshold<=0)return 0.;
            double x=(now-time)/duration-delay;
            return fade(float(x*4.137))*fade(float((1.-x)*1.57));
        }
    };
