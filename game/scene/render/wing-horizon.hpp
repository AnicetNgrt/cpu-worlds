#pragma once
#ifdef PERI_SOLAR_WING
// Integrate a finite photosphere against the eye's actual terrain
// profile. The camera scatter wing extends past the occulting ridge,
// even where an individual ray sees only sky.
namespace peri::orbitmap::summit {
template<int N> inline float opening(const geo::Horizon& row,D direction,double radius){
    using H=geo::Horizon;
    constexpr int stripe=H::stripe,spokes=H::spokes;
    const auto& f=row.frame;
    const double r=std::sin(radius),c=std::cos(radius);
    const double y=direction.dot(point(f.up));
    if(y>=r&&f.clearance>=f.high)return 1.f;
    const double along=direction.dot(point(row.a)),across=direction.dot(point(row.b));
    const double tangent=std::sqrt(along*along+across*across);
    if(tangent<=1.05*r)return y>0.?1.f:0.f;
    const double eye=double(f.r)+f.level+f.clearance;
    const double floor=double(f.r)+f.level+f.low;
    const double upper=y*c+tangent*r;
    if(eye>floor&&upper<0.&&upper*upper*eye*eye>(eye-floor)*(eye+floor))return 0.f;
    const H& h=row.key.lens.grid?row.broad():row;
    const int run=h.lastSample-h.firstSample+1;
    auto clipped=[&](int i,int j,double weight,double high){
        const int gi=i/H::lanes,gj=j/H::lanes;
        int offsetI=i+(i/stripe)*run*stripe,offsetJ=j+(j/stripe)*run*stripe;
        // A prefix maximum that already clears the entire chord
        // classifies it without reading the remaining radial levels.
        double z=0.;
        for(int p=0;p<h.levels;p++){
            h.ready(gi,p);
            if(gi!=gj)h.ready(gj,p);
            int index=(h.through(p)-h.firstSample+1)*stripe;
            double left=h.samples[offsetI+index],right=h.samples[offsetJ+index];
            z=left+(right-left)*weight;
            if(z>=high)break;
        }
        return z;
    };
    struct Disk {
        double x[N],z[N];
        Disk(){
            for(int j=0;j<N;j++){
                double a=(j+1)*(.5*ephemeris::tau/(N+1));
                x[j]=std::cos(a);z[j]=std::sin(a);
            }
        }
    };
    static const Disk disk;
    double visible=0.,full=0.;
    const double extent=r/tangent;
    for(int k=0;k<N;k++){
        // Each meridian cuts an exact interval of sine(elevation).
        // Parameterize by x = sin(azimuth offset) / sin(half-span).
        // The chord Jacobian leaves a Chebyshev-II measure divided
        // by 1 - r² x². Elevation interpolation follows terrain tracing.
        double x=disk.x[k],sine=x*extent,cosine=std::sqrt(1.-sine*sine);
        double tx=along*cosine-across*sine,ty=across*cosine+along*sine;
        double a=std::abs(ty)/(std::abs(tx)+std::abs(ty));
        if(tx<=0.)a=2.-a;
        if(ty<=0.)a=4.-a;
        double u=a*(.25*spokes);
        int start=int(u);
        double q=1.-r*r*x*x,half=r*tangent*cosine*disk.z[k];
        double ridge=clipped(start&(spokes-1),(start+1)&(spokes-1),u-start,(y*c+half)/q);
        double opening=std::clamp(.5+.5*(y*c-q*ridge)/half,0.,1.);
        double w=(disk.z[k]*disk.z[k])/q;
        visible+=w*opening;
        full+=w;
    }
    return float(visible/full);
}
inline void apply(Observatory& eye,const geo::Horizon& row){
    if(!eye.groundWing)return;
    const float h=row.frame.altitude;
    float t=std::clamp((105000.f-h)/36000.f,0.f,1.f);
    t=t*t*(3.f-2.f*t);
    // The full scatter profile reaches a half chord. Pad the
    // diagonal detector for mixed packets and split pupil rays.
    double edge=std::cos(.52+std::atan(eye.aperture*std::hypot(1.,eye.aspect)));
    auto clip=[&](int star,D d,double a){
        float base=eye.planetWing[star],admitted=eye.screenWing[star];
        if(!(base>0.f&&t>0.f)||d.dot(point(eye.forward))<edge)return base*admitted;
        // A camera's disjoint work packets all ask for the same
        // stellar aperture. Reuse only the exact terrain and source.
        // Entries own no horizon storage or shared construction lock.
        struct Sample {
            geo::Horizon::Key key{};
            D axis{};
            double radius=-1.;
            float value=0.f;
        };
        static thread_local Sample prior[2];
        auto& m=prior[star];
        if(!(m.radius==a&&m.axis.x==d.x&&m.axis.y==d.y&&m.axis.z==d.z&&m.key==row.key))
            m=Sample{row.key,d,a,opening<31>(row,d,a)};
        float actual=m.value;
        return base*(admitted+(actual-admitted)*t);
    };
    eye.sources.main.wingFlux=clip(0,eye.light.key,eye.light.mainAngle);
    eye.sources.amber.wingFlux=clip(1,eye.light.amber,eye.light.amberAngle);
}
}
#endif
