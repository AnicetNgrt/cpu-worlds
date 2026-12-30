#pragma once
#include "airflow.hpp"
#include "envelopes.hpp"
#include <memory>
#include "catchment.hpp"
#include <algorithm>
#include <array>
#include <cmath>

// Boundary winds and the upstream spill chart set the local wind sea.
// The closed basins have no path to the two incoming ocean swell bands.
// Adjust energy, never phase, as wind, water depth and shelter evolve.
namespace peri::geo::limnology {
constexpr double g=9.80665, tau=6.283185307179586;
struct Growth {
    double height,period;
    static Growth estimate(double speed,double fetch,double depth){
        // Breugem / Holthuijsen re-fit to Lake George, with the corrected B1.
        if(!(speed>0&&fetch>0&&depth>0))return {};
        const double a=g/(speed*speed),chi=fetch*a,delta=depth*a;
        auto limited=[](double A,double B){
            double t=std::tanh(A);
            return t*std::tanh(B/std::max(1.e-14,t));
        };
        double height=limited(.343*std::pow(delta,1.14),.000441*std::pow(chi,.79));
        double period=limited(.1*std::pow(delta,2.01),.000000277*std::pow(chi,1.45));
        return {.24*std::pow(height,.572)/a,7.69*std::pow(period,.187)*speed/g};
    }
};
constexpr int samples=16;
struct Carrier {
    Vec axis;
    float frequency,k;
    double rate;
};
struct Band {float phase;};
inline const auto& nodes(){
    static const auto terms=[](){
        std::array<Carrier,samples> lines{};
        auto part=[](double t){return t-std::floor(t);};
        // A log-frequency quadrature with scrambled directions. No radius,
        // meridian, camera tile or solver tick may reset a wave phase.
        for(int i=0;i<samples;++i){
            double angle=tau*part(.403+i*.381966011250105);
            double j=part(.293+i*.41421356);
            double y=j*.878+.063;
            if((i%5)<2)y=-y;
            double radius=std::sqrt(1-y*y);
            Vec axis{float(radius*std::sin(angle)),float(y),float(radius*std::cos(angle))};
            double freq=.00935*std::exp(4.834*(i+.35+.31*part(i*.732050807568877))/samples);
            float k=float(tau*freq);
            lines[i]={axis,float(freq),k,std::sqrt(g*k+.000074*k*k*k)/tau};
        }
        return lines;
    }();
    return terms;
}
struct Basin {
    Band waves[samples]{};
    std::shared_ptr<std::array<packets::Fan,samples>> bands;
    float height=0,speed=0,period=0,fetch=0,steepness=0;
    void prepare(Vec n,double x,double y,double z,double clock){
        auto wind=airflow::valid()?airflow::sample(0,n,float(clock)):airflow::Gust{6,2,0,0};
        double length=std::hypot(wind.u,wind.v);
        double h=std::max(1.e-10,std::hypot(double(n.x),double(n.z)));
        double u=length>1e-4?wind.u/length:1.,v=length>1e-4?wind.v/length:0.;
        Vec dir{float((u*n.z-v*n.x*n.y)/h),float(v*h),float((-u*n.x-v*n.z*n.y)/h)};
        Vec side{dir.z*n.y-dir.y*n.z,dir.x*n.z-dir.z*n.x,dir.y*n.x-dir.x*n.y};
        // The lowest pressure layer is faster than a 10-m wind. Account
        // for unresolved shelter and smooth the approach to hurricane force.
        speed=float(std::hypot(1.37,.615*length)/std::sqrt(1.+.00064*length*length));
        // Five rays integrate permeability through the same continental
        // flood mask as the camera. Smooth weights avoid a nearest-cell
        // decision or a hard direction bin as the wind veers past an island.
        double total=0,norm=0;
        for(int i=-2;i<=2;++i){
            double a=.2945*i,c=std::cos(a),s=std::sin(a);
            double tx=(c*dir.x+s*side.x)*1.e-7,ty=(c*dir.y+s*side.y)*1.e-7,tz=(c*dir.z+s*side.z)*1.e-7;
            double pass=1,current=0,last=0;
            for(double d=825.;d<132000.;d*=1.412){
                auto location=basin::get(n.x-d*tx,n.y-d*ty,n.z-d*tz);
                double clear=basin::ramp((location.coverage-.134)*1.674);
                current+=(d-last)*pass*(.5+.5*clear);
                pass*=clear;
                last=d;
                if(pass<.0001)break;
            }
            total+=current*c*c;norm+=c*c;
        }
        fetch=float(total/norm);
        // Use the effective reach depth here and the exact local depth in
        // the run-up model. A dry observer sees distant wind roughness.
        auto target=Growth::estimate(speed,fetch,16.);
        height=float(target.height);
        period=float(target.period);
        steepness=float(target.height*tau/(g*target.period*target.period));
        double phaseNorm=0,forward[samples],reverse[samples];
        for(int i=0;i<samples;++i){
            auto& m=nodes()[i];auto a=m.axis;
            double q=std::clamp(double(n.x*a.x+n.y*a.y+n.z*a.z),-1.,1.);
            double tangent=std::sqrt(std::max(.000001,1.-q*q));
            double align=std::clamp((dir.x*a.x+dir.y*a.y+dir.z*a.z)/tangent,-1.,1.);
            double band=m.rate*target.period;
            double r=(band-1.)/(band>1.?0.264:0.22704000000000002);
            double peak=std::exp(0.936*std::exp(-.5*r*r));
            double f2=1./(band*band),f4=f2*f2;
            // S(omega) d omega on a log-frequency grid. Finite angular
            // quadrature widens the peak, conserving the zeroth moment.
            double gain=std::sqrt(f4*std::exp(-1.25*f4)*peak)*tangent*tangent;
            forward[i]=gain*(1+align)*(1+align);
            reverse[i]=gain*(1-align)*(1-align);
            phaseNorm+=forward[i]*forward[i]+reverse[i]*reverse[i];
        }
        double amp=.25*target.height*std::sqrt(2./std::max(phaseNorm,1.e-10));
        bands=std::make_shared<std::array<packets::Fan,samples>>();
        for(int i=0;i<samples;++i){
            auto& m=nodes()[i];auto& w=waves[i];
            (*bands)[i].prepare(i,m,x,y,z,clock,amp*forward[i],amp*reverse[i]);
            double spatial=(x*m.axis.x+y*m.axis.y+z*m.axis.z)*m.frequency;
            w.phase=float(spatial-std::floor(spatial));
        }
    }
};
} // namespace peri::geo::limnology
