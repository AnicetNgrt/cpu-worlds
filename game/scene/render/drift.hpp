#pragma once
// The parcel solver and the optical volume use the same planetary
// orientation. Positions in D below are body-centered meters.
namespace transport {
using shadeworld::D;
inline double length(D v){return std::sqrt(v.scalar(v));}
inline double smooth(double x){x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);}
struct Wind {
    D speed;
    double vertical,moisture,shear;
    static uint32_t version(){
#if __has_include("airflow.hpp")
        return airflow::valid()?atmosphere::fields[0].active:0;
#else
        return 0;
#endif
    }
    static Wind read(int id,D normal,D slope,double scale,double time){
        bool snow=id==4;
        D east=D{normal.z,0,-normal.x}.unit(),north=normal.cross(east);
        double u=snow?-14.2:-13.71,v=snow?-3.14:-5.11,w=0,q=snow?.63:.193;
#if __has_include("airflow.hpp")
        if(airflow::valid()){
            auto field=airflow::sample(id,normal.single(),time);
            u=field.u;v=field.v;w=field.w;q=field.q;
        }
#endif
        // Neutral logarithmic profile below the broad atmospheric
        // boundary samples. Rough lava has larger drag than powder.
        double z=std::clamp(scale*.44,.37,1600.);
        double z0=snow?.0027:.091;
        double profile=std::log1p(z/z0)/std::log1p(1600/z0);
        D bulk=(east*u+north*v)*profile;
        D gravity=slope*(-1./std::sqrt(.25+slope.scalar(slope)));
        D flow=bulk+gravity*((snow?3.81:1.26)*profile);
        // Solenoidal transverse modes. Their phases are shared around
        // the planet. Never multiply a changing wind by elapsed time.
        constexpr D wave[3]={{.27,.83,-.71},{.82,.12,.19},{-.31,.29,.85}};
        constexpr double frequency[3]={73.412,19.347,5.219};
        constexpr double power[3]={.164,.108,.073};
        constexpr double pace[3]={8.36,-5.24,2.77};
        double orbit=planets[id][0]*1.e6;
        double amplitude=std::min(17.,.52+length(bulk));
        for(int i=0;i<3;i++){
            double period=frequency[i]*std::sqrt(scale);
            double phase=(normal.scalar(wave[i])*orbit+pace[i]*time)*(shadeworld::tau/period);
            flow=flow+normal.cross(wave[i])*(amplitude*power[i]*std::sin(phase));
        }
        double relief=slope.scalar(flow);
        w=w+std::clamp(relief*.44,-1.69,2.56);
        return {flow,w,q,profile};
    }
};
} // namespace transport
