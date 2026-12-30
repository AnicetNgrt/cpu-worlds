#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Planting footprints in the authored deck chart (metres). Keep the path,
// crop and bank equations in sync with craft::look sampled at zero width.
// Biomass, species, pigments and anatomy still come from the natural site.
namespace peri::civ {
struct Plot {
    enum Type { ground,lawn,meadow,rows,orchard,bank };
    Type type=ground;
    double path=1.e7,soil=1.,tree=1.e7,water=0.,tone=.5;
    bool rowX=false;
    // Keep an exact inverse to the bed's original metric planting chart.
    // Individual trees must remain at the same site when shoot detail changes.
    double chartX=0.,chartZ=0.,chartY=0.;
    static constexpr double orchardPitch=6.2;
private:
    static inline double mix(double a,double b,double t){return a+(b-a)*t;}
    static inline double step(double a,double b,double x){x=std::clamp((x-a)/(b-a),0.,1.);return x*x*(3-2*x);}
    template<class... A> static double hash(A... a){unsigned h=2166136261u;((h^=unsigned(int(std::int64_t(std::floor(double(a))))),h*=16777619u,h^=h>>13),...);h=(h^h>>15)*2246822507u;return (h^h>>13)/4294967296.;}
    static inline double frac(double x){return x-std::floor(x);}
    static inline double noise(double x,double y,double s){const double i=std::floor(x),j=std::floor(y),a=x-i,b=y-j,p=a*a*(3-2*a),q=b*b*(3-2*b);return mix(mix(hash(i,j,s),hash(i+1,j,s),p),mix(hash(i,j+1,s),hash(i+1,j+1,s),p),q);}
public:
    static Plot at(int seed,double x,double y,double z){
        Plot p;
        if(seed<0)return p;
        p.chartX=x;p.chartZ=z;p.chartY=y;
        const double g=seed;
        const auto wave=[&](double width,double k){return .5+(noise(x/width,z/width,g+k)-.5);};
        if(seed==9){
            p.type=bank;
            const double level=y-4.;
            const double h=level+.35*(wave(2.3,70)-.5)+.5*(wave(9,71)-.5);
            p.soil=level>0.?step(.75,1.5,h+.5*(wave(.6,76)-.5)):0.;
            p.water=1.-step(.3,1.85,level);
            return p;
        }
        const double bx=9*(noise(x/70,z/90,g+1)-.5)+2.2*(noise(x/17,z/19,g+2)-.5);
        const double bz=9*(noise(x/85,z/65,g+3)-.5)+2.2*(noise(x/16,z/21,g+4)-.5);
        const double a=(x+bx)/37,b=(z+bz)/49;
        const double row=std::floor(b),aa=a+hash(row,3,g+5)*.8,col=std::floor(aa);
        const double da=std::min(aa-col,1-aa+col)*37,db=std::min(b-row,1-b+row)*49;
        const double wide=.75+.5*hash(row,0,g+6),off=std::min(da-.55,db-wide);
        const double kind=hash(col,row,g+7),rag=.35*(wave(.8,10)-.5);
        p.tone=hash(col,row,g+8);
        p.path=off+rag;
        p.soil=step(-.10,.10,p.path);
        if(kind<.46)p.type=lawn;
        else if(kind<.66)p.type=meadow;
        else if(kind<.88){
            p.type=rows;
            p.rowX=hash(col,row,g+9)<.5;
            const double line=(p.rowX?x:z)/.85,l=p.rowX?z:x;
            const double cut=std::abs(frac(line)-.5)*2;
            const double crop=hash(std::floor(line/6),std::floor(l/7),g+17);
            p.soil*=(1.-step(.45,.62,cut))*(.35+.65*crop);
        }else{
            p.type=orchard;
            p.tree=std::hypot(frac(x/orchardPitch)-.5,frac(z/orchardPitch)-.5)*orchardPitch;
            p.soil*=step(.6,1.3,p.tree+rag);
        }
        return p;
    }
};
}
