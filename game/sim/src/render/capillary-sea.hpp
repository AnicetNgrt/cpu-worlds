#pragma once
// Material-frame capillary and short gravity spectrum. This is sampled in
// metres in the same chart as the sea bed. There is no screen-space grid,
// texture wrap or camera-dependent choice of phases.
namespace peri::geo {
inline unsigned shortWater(){
    static const unsigned mode=[](){
        const char* v=std::getenv("PERI_SHORT_WATER");
        return v?unsigned(std::atoi(v))&7u:7u;
    }();
    return mode;
}
struct CapillarySea {
    static constexpr int bands=5,rays=7;
    static constexpr double tau=6.283185307179586;
    struct Wavelet {
        Vec v;
        float cycles;
        double rate,offset;
    };
    float start[bands*rays]{};
    // Stratify log wavelengths and distribute the planes on S2. A
    // tangent ocean patch sees their continuum of projected azimuths.
    static const Wavelet* bank(){
        struct Spectrum {
            Wavelet k[bands*rays];
            Spectrum(){
                for(int i=0;i<bands*rays;i++){
                    int j=i%rays;
                    double z=2.*(double((3*j+i/rays)%rays)+.45)/rays-1.;
                    double c=std::sqrt(1.-z*z);
                    double turn=2.399963229728653*i+.236*std::sin(7.127*i+1.6);
                    double freq=2.11*std::exp2((i+.31+.25*std::sin(.56+31.7*i))/double(rays));
                    double w=tau*freq;
                    k[i]={{float(std::cos(turn)*c),float(z),float(std::sin(turn)*c)},
                          float(freq),std::sqrt(w*(9.80665+.000074*w*w))/tau,
                          .176+78.5172*std::sin(1.37+i*.91)};
                }
            }
        };
        static const Spectrum table{};
        return table.k;
    }
    void prepare(double x,double y,double z,double scale,double time){
        auto* w=bank();
        for(int i=0;i<bands*rays;i++){
            const auto& a=w[i];
            double spatial=(x*a.v.x+y*a.v.y+z*a.v.z)*scale*double(a.cycles);
            double t=spatial-time*a.rate+a.offset;
            start[i]=float(t-std::floor(t));
        }
    }
};
}
