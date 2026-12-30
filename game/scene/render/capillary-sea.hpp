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
    // Extend the optical tail to the chop of 8 m: a third of the slope that the wind gives the sea lies in waves of 2 to 13 m.
    // The phase seeds of all previously sampled waves remain fixed.
    static constexpr int added=4,bands=added+5,rays=7;
    static constexpr double tau=6.283185307179586;
    struct Wavelet {
        Vec v;
        float cycles,exposure;
        double rate,offset;
    };
    // A view packet can never recover a plane above its detector band.
    // Bind one normal, footprint and projected-tangent interval to this
    // observer. At traversal, any packet outside the box uses every line.
    struct Filter {
        Vec up{},shear{};
        float du=0.f,ds=0.f,minimum=0.f;
        unsigned active[bands]{};
        void build(Vec center,Vec velocity,float du0,float ds0,float lower){
            up=center;shear=velocity;du=du0;ds=ds0;minimum=lower;
            const auto* table=bank();
            // The interval includes rounded detector arithmetic for
            // |up|∞ <= 2 and |shear|∞ <= 64. Tests below require a
            // full positive margin before rejecting either side.
            auto sq=[](double x){return x*x;};
            for(int j=0;j<bands;j++){
                unsigned visible=0;
                for(int k=0;k<rays;k++){
                    auto& line=table[j*rays+k];
                    Vec a=line.v;
                    double projection=double(a.x)*center.x+double(a.y)*center.y+double(a.z)*center.z;
                    double thickness=double(a.x)*velocity.x+double(a.y)*velocity.y+double(a.z)*velocity.z;
                    double norm1=std::abs(double(a.x))+std::abs(double(a.y))+std::abs(double(a.z));
                    double epsilon=norm1*du+2.e-6,near=0.,far=0.;
                    auto interval=[&](double axis,double n){
                        double x=std::abs(axis-n*projection);
                        double r=du*std::abs(projection)+(std::abs(n)+du)*epsilon+4.e-6;
                        near+=sq(std::max(0.,x-r));
                        far+=sq(x+r);
                    };
                    interval(a.x,center.x);interval(a.y,center.y);interval(a.z,center.z);
                    if(far<.0839)continue;
                    double axis=std::max(0.,std::abs(thickness)-ds*norm1-.00012);
                    double spread=sq(double(lower)*line.cycles)*(std::max(.0839,near)+sq(axis));
                    if(spread<.2311)visible|=1u<<k;
                }
                active[j]=visible;
            }
        }
    } filter;
    float start[bands*rays]{};
    // Slow fields of each band, five to nine of its waves long, fixed to the place: they bend its crests and gather its waves in groups.
    static constexpr int slows=4;float slow[bands*slows]{},slowHere[bands*slows]{};
    struct Slow {Vec v;float cycles;double offset;};
    static const Slow* slowBank(){static const struct All {Slow k[bands*slows];All(){constexpr double over[slows]={5.,7.3,6.1,9.2};for(int i=0;i<bands*slows;i++){const int b=i/slows,j=i%slows;const double z=2.*(double((3*j+b)%slows)+.5)/slows-1.,c=std::sqrt(1.-z*z),turn=2.399963229728653*i+.7+.31*std::sin(5.3*i);
        k[i]={{float(std::cos(turn)*c),float(z),float(std::sin(turn)*c)},float(2.11*std::exp2(double(b-added)+.5)/over[j]),.37+31.71*std::sin(2.1+i*1.27)};}}} all{};return all.k;}
    // A translated representation of the same phases. The full axis
    // projections are tens to hundreds of kilometres on a long lens.
    Vec origin{};
    bool local=false;
    float translated[bands*rays]{};
    void translate(Vec centre){
        origin=centre;local=true;
        const auto* table=bank();
        for(int i=0;i<bands*rays;i++){
            const auto& k=table[i];
            double d=double(origin.x)*k.v.x+double(origin.y)*k.v.y+double(origin.z)*k.v.z;
            double delta=d*k.cycles+start[i];
            translated[i]=float(delta-std::floor(delta));
        }
        for(int i=0;i<bands*slows;i++){const auto& k=slowBank()[i];const double t=(double(origin.x)*k.v.x+double(origin.y)*k.v.y+double(origin.z)*k.v.z)*k.cycles+slow[i];slowHere[i]=float(t-std::floor(t));}
    }
    void aim(const Camera& c){
        if(c.nearBody!=0||!(c.tanHalf>0.f&&c.tanHalf<.18f&&c.h>0))return;
        double d[3]={c.forward.x,c.forward.y,c.forward.z};
        double rr=0,dd=0,dot=0;
        for(int j=0;j<3;j++){
            double q=c.nearEye[j];
            rr+=q*q;dd+=d[j]*d[j];dot+=d[j]*q;
        }
        constexpr double radius=10.007790;
        double h=rr-radius*radius,disc=dot*dot-dd*h;
        if(!(dot<0.&&h>0.&&disc>0.))return;
        double t=h/(std::sqrt(disc)-dot);
        if(t*c.tanHalf*2.e6>2.*c.h)return;
        double scale=1./std::sqrt(rr);
        auto at=[&](int j){
            return float(((c.nearEye[j]+t*d[j])/radius-c.nearEye[j]*scale)*1.e7);
        };
        Vec foot={at(0),at(1),at(2)};
        double ci=std::sqrt(disc)/radius;
        auto tangent=[&](int i){
            double n=(c.nearEye[i]+t*d[i])/radius;
            return float(d[i]/std::max(.023,ci)+n);
        };
        auto normal=[&](int i){return float((c.nearEye[i]+t*d[i])/radius);};
        float k=float(c.tanHalf/std::max(.023,ci));
        float du=float(.00002+6.*k*t/radius);
        float ds=float(.0003+4.*k/std::max(.023,ci));
        float lower=float(2.e6*t*c.tanHalf/c.h)*std::max(.05f,.97f-4.f*k);
        if(ds<2.f&&du<.01f)filter.build({normal(0),normal(1),normal(2)},
            {tangent(0),tangent(1),tangent(2)},du,ds,lower);
        if((foot.x*foot.x+foot.y*foot.y+foot.z*foot.z)>2048.f*2048.f)translate(foot);
    }
    // Stratify log wavelengths and distribute the planes on S2. A
    // tangent ocean patch sees their continuum of projected azimuths.
    static const Wavelet* bank(){
        struct Spectrum {
            Wavelet k[bands*rays];
            Spectrum(){
                for(int q=0;q<bands*rays;q++){
                    int i=q-added*rays;
                    int j=q%rays,band=q/rays-added;
                    double z=2.*(double((3*j+band+rays)%rays)+.45)/rays-1.;
                    double c=std::sqrt(1.-z*z);
                    double turn=2.399963229728653*i+.236*std::sin(7.127*i+1.6);
                    double freq=2.11*std::exp2((i+.31+.25*std::sin(.56+31.7*i))/double(rays));
                    double w=tau*freq;
                    double rate=std::sqrt(w*(9.80665+.000074*w*w))/tau;
                    // The gravity and capillary dispersion and this
                    // part of the shutter integral are world constants.
                    float exposure=smooth(.55f,.071f,F(float(rate)*.013f)).v[0];
                    k[q]={{float(std::cos(turn)*c),float(z),float(std::sin(turn)*c)},
                          float(freq),exposure,rate,
                          .176+78.5172*std::sin(1.37+i*.91)};
                }
            }
        };
        static const Spectrum table{};
        return table.k;
    }
    void prepare(double x,double y,double z,double scale,double time){
        local=false;filter.minimum=0.f;
        auto* w=bank();
        for(int i=0;i<bands*rays;i++){
            const auto& a=w[i];
            double spatial=(x*a.v.x+y*a.v.y+z*a.v.z)*scale*double(a.cycles);
            double t=spatial-time*a.rate+a.offset;
            start[i]=float(t-std::floor(t));
        }
        for(int i=0;i<bands*slows;i++){const auto& a=slowBank()[i];const double t=(x*a.v.x+y*a.v.y+z*a.v.z)*scale*double(a.cycles)+a.offset;slow[i]=float(t-std::floor(t));}
    }
};
}
