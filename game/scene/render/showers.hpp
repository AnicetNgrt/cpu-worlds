#pragma once
#include "parts.hpp"
// The continuum rain extinction in Weather covers unresolved droplets.
// Realize the optically important large-drop tail near a receiver as
// finite, moving oblate drops. The emission sites are Eulerian
// world cells. Position is a pure function of the cell and weather pair.
namespace peri::geo::showers {
using sunshower::P;
using sunshower::rand01;
using sunshower::smoothf;
inline P point(Vec d){return {d.x,d.y,d.z};}
#include "rain-lens.hpp"
struct Fall {
    P normal,wind;
    double up,fallFactor;
    void sample(P p,double time){
        normal=p.norm();
        P east=P{normal.z,0,-normal.x}.norm(),north=normal.cross(east);
        auto flow=airflow::sample(0,normal.single(),time);
        nimbus::gust(normal.single(),time,flow);
        // Reduce near-ground wind by friction. Match the pressure
        // correction used by the S4 flux solver in thinner air.
        const double altitude=std::sqrt(p.dot(p))-10007790.;
        fallFactor=std::min(1.37,std::exp(std::max(0.,altitude)/27440.));
        double shear=.247+.33*smoothf(140.f,2900.f,float(altitude));
        P v=(east*flow.u+north*flow.v)*shear;
        wind=v*(1./std::sqrt(1.+v.dot(v)/100.));
        up=std::clamp(.65*flow.w,-1.7,1.7);
    }
};
struct Streak {
    Vec center,travel,tint;
    float width2,flux,variation,phase,stretch=0;
    // Signed perpendicular distance from a detector centre to the
    // projected segment. Used only for conservative work rejection.
    float lineX,lineY,lineC,pad;
    Vec face{},gradient{};
    float smear=0;
    bool snow=false;
    int x0,x1,y0,y1;
};
struct View {
    P f,r,u,plane[4];
    double lens,corner;
    void prepare(const Camera& c,const GardenBand& area){
        f=point(c.forward);r=point(c.right);u=point(c.up);
        lens=.5*c.h/c.tanHalf;
        corner=std::sqrt(1.+(.25*c.h*c.h+.25*c.w*c.w)/(lens*lens));
        plane[0]=(f*(.5*c.w-area.left)+r*lens).norm();
        plane[1]=(f*(area.right-.5*c.w)-r*lens).norm();
        plane[2]=(f*(.5*c.h-area.first)-u*lens).norm();
        plane[3]=(f*(area.last-.5*c.h)+u*lens).norm();
    }
    bool possible(P center,P arm,double extent)const{
        for(auto n:plane)if(center.dot(n)+std::abs(arm.dot(n)) < -extent)return false;
        return true;
    }
};
struct Sheet {
    static constexpr int side=16,step=8;
    static constexpr double pitch=3.,radius=12.;
    loft::Air frame;
    GardenBand area;
    unsigned meteorology=0;
    bool illuminated=false;
    View lens;
    DropLight light;
    // Only owned during this sheet's one-time construction.
    const Weather* illumination=nullptr;
    std::vector<Streak> drops;
    int cols=0,left=0,top=0;
    P observer{};
    // The visibility test encloses the velocity-capped half sweep plus
    // the entrance pupil at every accepted distance. Exposure shortens
    // smoothly when the camera travels more than this in a nominal shot.
    static constexpr double armLimit=.047;
    static constexpr double limit(double distance){return .019+.018*distance;}
    double exposure=1./124.000;
    float surround=0.f,loading=1.f;
    static constexpr float rainFloor=.014f,iceFloor=.0016f;
    static bool resolved(const sunshower::Window& window){
        return window.rate>rainFloor||window.snow>iceFloor;
    }
    inline static Vec motion(const Camera& c){
#ifdef PERI_MOTION
        return c.motion();
#else
        (void)c;return Vec{};
#endif
    }
    void add(P center,P velocity,double diameter,float energy,float day,double glint,P face,bool snow,unsigned id=0,double age=0.){
        const auto& c=frame.view;
        // A global shutter integrates a short exposure. Intersect the sweep
        // in ray space, including its endpoint against foreground depth.
        P relative=velocity-observer;
        double nominal=exposure*(snow?.71:.5);
        double speed=relative.dot(relative);
        // Limit the angular extent of the near-field shutter. As relative
        // speed increases, resolved contrast falls continuously into the
        // pressure volume, which already carries the full optical depth.
        const double range=std::sqrt(center.dot(center));
        const double cap=snow?armLimit:limit(range);
        double timed=nominal/std::sqrt(1.+speed*nominal*nominal/(cap*cap));
        P arm=relative*timed;
        P start=center-arm,end=center+arm;
        double a=lens.f.dot(start),b=lens.f.dot(end);
        energy*=smoothf(.044f,.137f,float(std::min(a,b)));
        if(energy<=0)return;
        double z=std::min(a,b);
        double h=.5*c.h,w=.5*c.w;
        double x0=w+lens.lens*lens.r.dot(start)/a,x1=w+lens.lens*lens.r.dot(end)/b;
        double y0=h-lens.lens*lens.u.dot(start)/a,y1=h-lens.lens*lens.u.dot(end)/b;
        // Reserve a conservative circle of confusion around the projected
        // path, then clip to the complete worker window including guards.
        double rad=.0005*diameter;
        // The biweight is compact. In metres its support squared is
        // at most 5*(.49*1.29*r^2 + .00069^2 + .216*(q/f)^2).
        // Here q is the ray's projected depth, at most the segment's
        // optical-axis depth plus that support. Solve the resulting
        // triangle bound and project with the largest detector secant.
        const double scale=lens.lens/z;
        const double cone=std::sqrt(1.081+(3.17*rad*rad+.00000239)*scale*scale)/
                          std::max(.01,1.-1.04/lens.lens);
        const double secant=std::min(lens.corner,(range+cap)/(z*std::max(.01,1.-cone/lens.lens)));
        const double pad=cone*secant+.067;
        double dx=x1-x0,dy=y1-y0;
        double inverse=1./std::sqrt(1.e-14+dx*dx+dy*dy);
        if(x1<x0)std::swap(x0,x1);
        if(y1<y0)std::swap(y0,y1);
        if(x0-pad>=area.right||x1+pad<=area.left||y0-pad>=area.last||y1+pad<=area.first)return;
        Streak s{};
        s.lineX=float(-dy*inverse);s.lineY=float(dx*inverse);
        s.lineC=float(-s.lineX*.5*(x0+x1)-s.lineY*.5*(y0+y1));
        s.pad=float(pad+.025);
        s.x0=std::max(area.left,int(std::floor(x0-pad)));
        s.x1=std::min(area.right,int(std::ceil(x1+pad)));
        s.y0=std::max(area.first,int(std::floor(y0-pad)));
        s.y1=std::min(area.last,int(std::ceil(y1+pad)));
        s.center=center.single();s.travel=arm.single();
        float resolved=float(1./std::sqrt(1.+speed/(167.*167.)));
        // Constant-volume oblate drop. Its equatorial radius increases
        // as the terminal shape flattens. Account for projected area and
        // for the axis of the pupil gradient along its actual trajectory.
        const P direction=center*(1./range);
        // An empty detector region does not observe any precipitation.
        // On the first accepted footprint use exactly the same atmospheric
        // integration before any code consumes either light or lens.
        if(illumination){light.prepare(*illumination);illumination=nullptr;}
        const P up=light.lens?light.up:face;
        const double zenith=direction.dot(up);
        const double flat=snow?1.:std::clamp(1.03-.062*diameter,.69,1.);
        const double projected=std::sqrt(flat*flat+(1.-flat*flat)*zenith*zenith);
        const double area=rad*rad*std::pow(flat,-2./3.);
        s.width2=float(area);
        s.face=up.cross(direction).norm().single();
        // Precondition the ray-space metric for the blurred oblate
        // pupil. Stretch tends to zero when the detector cannot resolve
        // the smaller polar axis. Multiplication by its Jacobian keeps
        // integrated power proportional to projected cross section.
        const double pixel=.5*(a+b)/lens.lens;
        const double confusion=.00069*std::max(0.,1.-range/11.2);
        const double variance=confusion*confusion+.216*pixel*pixel;
        s.stretch=float(std::sqrt((variance+.49*area)/(variance+.49*area*projected*projected))-1.);
        s.flux=energy*loading*resolved*5.79f*float(projected)*(1.f+s.stretch);
        s.phase=float(rand01(id+21));
        s.variation=float(std::clamp((diameter-.92)*.135,0.,.39));
        // Subpixel drops redirect radiance from the visible sky.
        // Their background term is supplied by the actual camera ray.
        float dropLight=day*(.63f+.37f*surround);
        s.tint={.044f+.617f*dropLight,.057f+.673f*dropLight,.081f+.747f*dropLight};
        if(snow){
            s.face=face.single();
            s.snow=true;
            s.flux=resolved*loading*energy*float(1.18+1.31*glint*glint);
            s.tint={.095f+.831f*day,.128f+.853f*day,.183f+.846f*day};
        }
        if(light.lens){
            s.tint=light.radiance(direction,glint,float(rand01(id+13)),snow,s.gradient);
            if(!snow){
                // Quadrupolar Rayleigh-Lamb oscillation. The phase is
                // measured from this drop's physical age, so weather
                // changes cannot accumulate clock or diameter errors.
                const double freq=std::sqrt(8.*.072/(1000.*rad*rad*rad))*.159154943091895;
                double cycle=age*freq+rand01(id+21);
                s.phase=float(cycle-std::floor(cycle));
                s.smear=float(freq*timed);
            }
        }
        // Store linear light once. All subsequent blends happen before
        // the camera response and have an exact zero-visibility path.
        s.tint={s.tint.x*s.tint.x,s.tint.y*s.tint.y,s.tint.z*s.tint.z};
        drops.push_back(s);
    }
    void crystals(const sunshower::Window& window){
        const float amount=window.snow;
        if(!(amount>iceFloor))return;
        const double ageLimit=1.38;
        const double bound=24.;
        const auto& c=frame.view;
        P eye=P{c.nearEye[0],c.nearEye[1],c.nearEye[2]}*1.e6;
        int cx=int(std::floor(eye.x/pitch)),cy=int(std::floor(eye.y/pitch)),cz=int(std::floor(eye.z/pitch));
        int bx=(cx-8)>>5,by=(cy-8)>>5,bz=(cz-8)>>5;
        Fall flow[8];
        for(int i=0;i<8;i++){
            P cell{bx+(i&1)+.5,by+((i>>1)&1)+.5,bz+(i>>2)+.5};
            flow[i].sample(cell*(32.*pitch),c.preciseTime());
        }
        // The slow ice crystals live for 1.38 s with bounded drift.
        // Over half a lifetime each potential contributor stays
        // inside the +/-8 cell stencil. The broader swept cell encloses
        // the diameter-dependent fall speeds before sampling each slot.
        for(int z=cz-8;z<=cz+8;z++)for(int y=cy-8;y<=cy+8;y++)for(int x=cx-8;x<=cx+8;x++){
            P anchor=P{x+.5,y+.5,z+.5}*pitch-eye;
            if(anchor.dot(anchor)>bound*bound)continue;
            const auto& f=flow[(x>>5)-bx+2*((y>>5)-by)+4*((z>>5)-bz)];
            P mean=f.wind+f.normal*(f.up-1.25);
            if(!lens.possible(anchor,mean*(.5*ageLimit),4.15))continue;
            uint32_t key=uint32_t(x)*0x7ded5a31u+uint32_t(y)*0x489cd9a5u+uint32_t(z)*0x42db718bu;
            key^=0x5a5e5eedu;
            for(int i=0;i<23;i++){
                uint32_t seed=key+0xe351ea71u*uint32_t(i);
                double phase=c.preciseTime()/ageLimit+rand01(seed);
                double epoch=std::floor(phase),age=phase-epoch-.5;
                uint32_t stamp=seed+uint32_t(int64_t(epoch))*0xadfa3c0du;
                float emission=smoothf(-.112f,.112f,amount*1.37f-float(rand01(stamp+1))-.11199f);
                if(emission<=0)continue;
                P birth{rand01(stamp+2)-.5,rand01(stamp+3)-.5,rand01(stamp+4)-.5};
                P launch=anchor+birth*pitch;
                P mid=launch+mean*(age*ageLimit);
                if(mid.dot(mid)>13.34*13.34||!lens.possible(mid,{0,0,0},1.26))continue;
                double u=rand01(stamp+5),diameter=1.98+5.73*u*u;
                P east=P{f.normal.z,0,-f.normal.x}.norm(),north=f.normal.cross(east);
                double turn=6.28318530718*(rand01(stamp+8)+age*(.74+.46*u));
                P across=east*std::cos(turn)+north*std::sin(turn);
                double fall=.57+1.36*u;
                P velocity=f.wind*(.954+.092*rand01(stamp+6))+f.normal*(f.up-fall);
                P face=(f.normal+across*(.24+.92*rand01(stamp+9))).norm();
                launch=launch+across*(.032+.072*u);
                velocity=velocity+f.normal*(.017*std::sin(3*turn));
                P center=launch+velocity*(age*ageLimit);
                double d2=center.dot(center);
                if(d2>=radius*radius||d2<=.43*.43||!lens.possible(center,{0,0,0},.133))continue;
                float d=float(std::sqrt(d2));
                float fade=emission*smoothf(.5f,.346f,float(std::abs(age)))*smoothf(.43f,1.25f,d)*smoothf(radius,7.63f,d);
                add(center,velocity,diameter,fade*smoothf(iceFloor,.012f,amount),window.day,rand01(stamp+7),face,true);
            }
        }
    }
    // Each cloud of launch sites is a disjoint Poisson-like approximation
    // of an exponential drop-size spectrum in physical metres. A site is
    // identified by an integer spacetime cell. Its history never depends
    // on which worker, viewer, depth buffer or image size samples it.
    struct ShowerBand {
        double lower,upper,range,pitch,lifetime;
        int periods;
        unsigned salt;
    };
    void rain(const sunshower::Window& window){
        if(!(window.rate>rainFloor))return;
        const auto& c=frame.view;
        const P eye=P{c.nearEye[0],c.nearEye[1],c.nearEye[2]}*1.e6;
        int bx=int(std::floor((eye.x-20.)/96.));
        int by=int(std::floor((eye.y-20.)/96.));
        int bz=int(std::floor((eye.z-20.)/96.));
        Fall flow[8];
        for(int i=0;i<8;i++){
            P cell{bx+(i&1)+.5,by+((i>>1)&1)+.5,bz+(i>>2)+.5};
            flow[i].sample(cell*96.,c.preciseTime());
        }
        const double slope=4.1*std::pow(window.rate,-.21);
        const double intensity=smoothf(rainFloor,.08f,window.rate);
        for(ShowerBand b: {
            ShowerBand{.87,1.58,2.19,.50,.433,6,0xc5cbbc78u},
            ShowerBand{1.58,2.54,4.76,.75,.585,8,0x85789a41u},
            ShowerBand{2.54,5.42,9.91,1.50,.693,9,0x97e851c5u}}){
            const double nz=std::exp(-slope*b.lower),nz1=std::exp(-slope*b.upper);
            const double density=8000.*(nz-nz1)/slope;
            const double crowd=.52*density*b.pitch*b.pitch*b.pitch*1.164/b.periods;
            if(crowd<=.00001)continue;
            // Keep each birth's diameter, speed, oscillation and trajectory
            // independent of local weather changes. Importance weights
            // adapt the fixed proposal spectrum to the measured rate.
            const double proposal=b.lower<1.?3.7:b.lower<2.?3.1:2.55;
            const double first=std::exp(-proposal*b.lower),last=std::exp(-proposal*b.upper);
            const double weight=slope*(first-last)/(proposal*(nz-nz1));
            const double pupil=limit(b.range)+.042;
            // Jittered strata with an unbiased fractional last sample.
            // A fixed-width ramp leaves a finite population of huge
            // drops in almost dry air. Bound it by BOTH stratum edges.
            const int whole=int(crowd);
            const double fraction=crowd-whole;
            const double feather=std::min({.169,fraction,1.-fraction});
            const double target=.74*b.lower+.26*b.upper;
            // Atlas et al. terminal speed in m/s, diameter in mm.
            auto speed=[](double diameter){return 9.65-10.3*std::exp(-.6*diameter);};
            const double seaLevel=speed(target);
            const double rangeSpeed=std::max(seaLevel-speed(b.lower),speed(b.upper)-seaLevel);
            const double ageStep=b.lifetime/b.periods;
            const double tick=c.preciseTime()/ageStep;
            const int64_t stamp=int64_t(std::floor(tick));
            const double phase=tick-std::floor(tick);
            const int stride=int(96./b.pitch);
            for(int block=0;block<8;block++){
                int cell[3]={bx+(block&1),by+((block>>1)&1),bz+(block>>2)};
                const auto& f=flow[block];
                const double terminal=seaLevel*f.fallFactor,spread=rangeSpeed*f.fallFactor;
                const P base=f.wind+f.normal*(f.up-terminal);
                const double slip=std::sqrt(spread*spread+.068*.068*f.wind.dot(f.wind));
                const double swept=.867*b.pitch+.5*ageStep*std::sqrt(base.dot(base))+pupil;
                // The broad stencil includes the entire displaced volume,
                // all cohorts, the finite aperture and the nearest edge.
                auto excludes=[&](double u,int i){return u+20.<i*96.||u-20.>(i+1)*96.;};
                if(excludes(eye.x,cell[0])||excludes(eye.y,cell[1])||excludes(eye.z,cell[2]))continue;
                for(int cohort=0;cohort<=b.periods;cohort++){
                    const double age=(phase+cohort-.5)*ageStep-.5*b.lifetime;
                    P origin=eye-base*age;
                    const double elapsed=std::min(.5*b.lifetime,std::abs(age)+.5*ageStep);
                    const double extent=b.range+swept+slip*elapsed;
                    uint32_t epoch=uint32_t(stamp-cohort)*0xadfa3c0du+b.salt;
                    auto lo=[&](double u,int i){return std::max(int(std::floor((u-extent)/b.pitch)),i*stride);};
                    auto hi=[&](double u,int i){return std::min(int(std::floor((u+extent)/b.pitch))+1,(i+1)*stride);};
                    int x0=lo(origin.x,cell[0]),x1=hi(origin.x,cell[0]);
                    int y0=lo(origin.y,cell[1]),y1=hi(origin.y,cell[1]);
                    int z0=lo(origin.z,cell[2]),z1=hi(origin.z,cell[2]);
                    // Intersect rows of world cells with the four swept
                    // frustum planes. Include the support of the birth cube,
                    // time jitter, wind and terminal-speed uncertainty.
                    // Restricting the integer interval here avoids hashing
                    // almost every off-screen cell for a small worker tile.
                    double support[4];
                    for(int j=0;j<4;j++){
                        const auto n=lens.plane[j];
                        const double cube=.5*b.pitch*(std::abs(n.x)+std::abs(n.y)+std::abs(n.z));
                        const double drift=.5*ageStep*std::abs(n.dot(base));
                        const double spreadArm=.068*std::abs(n.dot(f.wind))+spread*std::abs(n.dot(f.normal));
                        support[j]=cube+drift+elapsed*spreadArm+pupil;
                    }
                    for(int z=z0;z<z1;z++)for(int y=y0;y<y1;y++){
                        const double dz=(z+.5)*b.pitch-origin.z,dy=(y+.5)*b.pitch-origin.y;
                        const double square=extent*extent-(dy*dy+dz*dz);
                        if(square<=0.)continue;
                        double upper=std::sqrt(square),lower=-upper;
                        for(int j=0;j<4;j++){
                            const auto n=lens.plane[j];
                            const double h=-(support[j]+n.y*dy+n.z*dz);
                            if(n.x*upper<h&&n.x*lower<h){lower=upper+1.;break;}
                            if(n.x>0.)lower=std::max(lower,h/n.x);
                            if(n.x<0.)upper=std::min(upper,h/n.x);
                        }
                        if(lower>upper)continue;
                        int begin=std::max(x0,int(std::ceil((origin.x+lower)/b.pitch-.500001)));
                        int end=std::min(x1,1+int(std::floor((origin.x+upper)/b.pitch-.499999)));
                        for(int x=begin;x<end;x++){
                            P anchor{(x+.5)*b.pitch-origin.x,dy,dz};
                            uint32_t key=epoch+uint32_t(x)*0x7ded5a31u+uint32_t(y)*0x489cd9a5u+uint32_t(z)*0x42db718bu;
                            const double lastDrop=fraction-rand01(key+41);
                            const int count=whole+int(lastDrop>-feather);
                            for(int i=0;i<count;i++){
                                uint32_t id=key+0xe351ea71u*uint32_t(i);
                                double t=age+(rand01(id)-.5)*ageStep;
                                double fphase=std::abs(t)/b.lifetime;
                                if(fphase>=.5)continue;
                                P offset{rand01(id+2)-.5,rand01(id+3)-.5,rand01(id+4)-.5};
                                P pos=anchor+offset*b.pitch+base*(t-age);
                                const double bound=b.range+std::abs(t)*slip;
                                if(pos.dot(pos)>bound*bound||!lens.possible(pos,{0,0,0},std::abs(t)*slip+pupil))continue;
                                const double diameter=-std::log(first+(last-first)*rand01(id+7))/proposal;
                                const double v=f.fallFactor*speed(diameter);
                                P change=f.wind*((rand01(id+8)-.5)*.136)+f.normal*(terminal-v);
                                P center=pos+change*t;
                                double d2=center.dot(center);
                                if(d2>=b.range*b.range||d2<=.116*.116||!lens.possible(center,{0,0,0},pupil))continue;
                                double d=std::sqrt(d2);
                                const float accepted=i<whole?1.f:smoothf(float(-feather),float(feather),float(lastDrop));
                                const double sampling=weight*std::exp((proposal-slope)*diameter);
                                float fade=float(intensity*sampling)*accepted*smoothf(.5f,.358f,float(fphase))
                                          *smoothf(.116f,.46f,float(d))*smoothf(1,.659f,float(d/b.range));
                                add(center,base+change,diameter,fade,window.day,rand01(id+9),f.normal,false,id,t);
                            }
                        }
                    }
                }
            }
        }
    }
    void prepare(const sunshower::Window& window,const Weather* air){
        if(!resolved(window))return;
        observer=point(motion(frame.view));
        const float speed=float(std::sqrt(observer.dot(observer)));
        loading=window.concentration*smoothf(12000.f,2700.f,speed);
        if(!(loading>0.f))return;
        if(air&&nimbus::water()){
            static const bool defer=[](){
                const char* p="1";
                return p&&std::atoi(p)==1;
            }();
            if(defer)illumination=air;
            else light.prepare(*air);
        }
        lens.prepare(frame.view,area);
        surround=.37f+.63f*(1.f-window.coverage);
        exposure=(1.-window.coverage)*(1./171.0000)+window.coverage*(1./139.0000);
        rain(window);
        crystals(window);
        illumination=nullptr;
        if(drops.empty())return;
        left=area.left/side;top=area.first/step;
        cols=(area.right+side-1)/side-left;
        int rows=(area.last+step-1)/step-top;
        auto& table=frame.bins;
        table.offset.assign(size_t(rows)*cols+1,0);
        // Preserve world launch order for every packet size and worker
        // split. A partially covered bin still receives every visible ray.
        for(int pass=0;pass<2;pass++){
            for(unsigned i=unsigned(drops.size());i>0;){
                const auto& s=drops[--i];
                for(int y=s.y0/step;y*step<s.y1;y++){
                    // Intersect the expanded segment with this row of
                    // bins. Oblique high-speed streaks occupy a narrow
                    // strip instead of their entire bounding rectangle.
                    int lo=s.x0,hi=s.x1;
                    if(std::abs(s.lineX)>.025f){
                        float mid=-(s.lineY*(y*step+.5f*step)+s.lineC)/s.lineX;
                        float dx=(s.pad+(.5f*step)*std::abs(s.lineY))/std::abs(s.lineX);
                        lo=std::max(lo,int(std::floor(mid-dx)));
                        hi=std::min(hi,int(std::ceil(mid+dx)));
                    }
                    if(hi<=lo)continue;
                    for(int x=lo/side;x*side<hi;x++){
                        auto& slot=table.offset[(y-top)*cols+(x-left)];
                        if(pass)table.ids[--slot]=i;
                        else ++slot;
                    }
                }
            }
            if(!pass)table.finish();
        }
    }
    IN_LOFT void draw(int x,int y,F lanes,V d,F pixel,V& color,F depth,const foliage::Layers* layer=nullptr)const
#ifdef PART_LOFT
    {
        auto list=frame.bins[(y/step-top)*cols+(x/side-left)];
        if(list.empty())return;
        constexpr int count=sizeof(F)/sizeof(float);
        F px=x+.5f*lanes;
        F tau(0);
        V source(0);
        F end=depth*1.e6f,leaf=0,opacity=0;
        if(layer&&ephemeris::enabled()){
            // A filtered leaf and the terrain behind it subtend distinct
            // fractions of the pupil. Keep the opaque terrain endpoint
            // unless an intervening solid replaced the foliage depth.
            F alpha=layer->precipitation.opacity;
            F metres=layer->precipitation.metres();
            auto valid=(alpha>.0001f)&(alpha<.99999f)&(metres>0.f)&
                (layer->base*1.e6f>metres)&(absF(layer->limit-depth)<1.e-12f);
            opacity=mask(alpha,valid);
            leaf=metres;
            end=sel(valid,layer->base*1.e6f,end);
        }
        for(auto id:list){
            const auto& s=drops[id];
            if(y<s.y0||y>=s.y1||x>=s.x1||x+count<=s.x0)continue;
            float distance=s.lineX*(x+.5f*count)+s.lineY*(y+.5f)+s.lineC;
            if(std::abs(distance)>s.pad+.5f*count*std::abs(s.lineX))continue;
            V p(s.center),v(s.travel);
            // The orthogonal projection of a linear trajectory on
            // the detector ray's normal plane is a straight segment.
            // Cross products retain millimetre precision at ten metres.
            V offset=cross(p,d),along=cross(v,d);
            if(s.snow){
                V face(s.face),axis=cross(face,d);
                F aspect=hi(.12f,sq(dot(face,d)));
                F focus=s.width2/(s.width2+sq(dot(p,d)*pixel));
                F gain=.76f*focus/aspect;
                F stretch=gain/(1.f+sqrtF(1.f+gain*dot(axis,axis)));
                offset=offset+axis*(stretch*dot(offset,axis));
                along=along+axis*(stretch*dot(along,axis));
            }else if(s.stretch>0.f){
                V axis(s.face);
                offset=offset+axis*(s.stretch*dot(offset,axis));
                along=along+axis*(s.stretch*dot(along,axis));
            }
            F sweep=dot(along,along);
            F inverse=1.f/hi(1.e-20f,sweep);
            F closest=-dot(offset,along)*inverse;
            F near=hi(-1.f,lo(1.f,closest));
            V miss=offset+along*near;
            F z0=dot(p,d),vz=dot(v,d);
            F z=z0+near*vz;
            F cone=sq(z*pixel);
            F pupil=.00069f*sat(1.f-z*(1.f/11.2f));
            F variance=.49f*s.width2+sq(pupil)+.216f*cone;
            F radius2=5.f*variance;
            F separation=dot(miss,miss);
            F dz=end-z0;
            auto in=(px>s.x0)&(px<s.x1)&(separation<radius2)&(dz+absF(vz)>-.004f);
            if(!any(in))continue;

            // Intersect the actual exposure interval with the support
            // of a compact, unit-area biweight filter. Short streaks
            // and head-on motion converge to the static pupil integral.
            V radial=offset+along*closest;
            F half=sqrtF(hi(0.f,radius2-dot(radial,radial))*inverse);
            F a=hi(-1.f,closest-half),b=lo(1.f,closest+half);
            F occlusion(1.f);
            if(any(dz<absF(vz)+.004f)){
                // Foreground geometry can clip a fraction of a radial
                // trajectory. Use the actual integration limits rather
                // than testing the sample closest to the centre ray.
                F extent=sqrtF(F(s.width2));
                F plane=dz/signCopy(hi(extent,absF(vz)),vz);
                a=sel(vz < -extent,hi(a,plane),a);
                b=sel(vz > extent,lo(b,plane),b);
                occlusion=sel(absF(vz)>extent,F(1),ease(sat(.5f+.5f*dz/extent)));
            }
            F h=.5f*hi(0.f,b-a);
            F t=sel(h>0.f,.5f*(a+b),near);
            V mid=offset+along*t;
            F normalizer=1.f/radius2;
            F r=dot(mid,mid);
            if(layer&&any(opacity>0.f)){
                F width=hi(sqrtF(F(s.width2)),absF(vz)*h);
                F front=ease(sat(.5f+.5f*(leaf-z0-vz*t)/width));
                occlusion=occlusion*(1.f-opacity*(1.f-front));
            }
            // Integrate (A + B u + C u^2)^2 for u in [-1,1].
            // Midpoint form avoids cancellation at grazing endpoints.
            F A=sat(1.f-r*normalizer);
            F B=-2.f*h*dot(mid,along)*normalizer;
            F C=-sq(h)*sweep*normalizer;
            F integral=h*(sq(A)+(sq(B)+2.f*A*C)*(1.f/3.f)+.2f*sq(C));
            V visibleLight(s.tint);
            F profile(1.f);
            if(!s.snow){
                F period=frac(s.phase+s.smear*t)-.5f;
                // Low-pass fast Rayleigh-Lamb oscillations over this
                // pixel's visible subinterval of the exposure.
                F pulse=sunshower::oscillation(period)/(1.f+8.f*sq(s.smear*h));
                profile=profile+s.variation*pulse;
                if(light.lens){
                    F focus=sat(s.width2/variance);
                    F shift=dot(V(s.face),mid)*sqrtF(normalizer);
                    F bias=hi(-1.f,lo(1.f,1.35f*shift*focus+.51f*s.variation*pulse));
                    V lit=visibleLight+V(s.gradient)*bias;
                    visibleLight=V(hi(0,lit.x),hi(0,lit.y),hi(0,lit.z));
                }
            }
            F dose=mask(integral*(3.f*s.flux*s.width2)*normalizer*profile*occlusion,in);
            tau=tau+dose;
            source=source+visibleLight*dose;
        }
        // Unordered unresolved droplets share one linear-light optical
        // depth. Apply the camera transfer once and preserve uncovered
        // lanes bit for bit, including lanes with a nearer opaque surface.
        if(any(tau>0.f)){
            V blended=daylight::root((color*color+source)*(1.f/(1.f+tau)));
            color=sel(tau>0.f,blended,color);
        }
    }
#else
    ;
#endif
    IN_LOFT static std::shared_ptr<const Sheet> get(const Camera& c,const sunshower::Window& window,const Weather* air=nullptr)
#ifdef PART_LOFT
    {
        if(c.nearBody!=0||!resolved(window))return {};
        static std::mutex guard;
        static std::shared_ptr<Sheet> recent[8];
        static unsigned head=0;
        auto area=gardenBand.clipped(c.h,c.w);
        auto sameMotion=[&](const Camera& v){
            Vec a=motion(v),b=motion(c);
            return a.x==b.x&&a.y==b.y&&a.z==b.z;
        };
        std::shared_ptr<Sheet> item;
        {
            std::lock_guard<std::mutex> hold(guard);
            for(auto& p:recent)if(p&&p->illuminated==bool(air)&&p->meteorology==synoptic::revision()&&p->area.same(area)&&p->frame.same(c)&&p->frame.view.preciseTime()==c.preciseTime()&&sameMotion(p->frame.view)){item=p;break;}
            if(!item){
                item=std::make_shared<Sheet>();
                item->frame.view=c;
                item->area=area;
                item->illuminated=bool(air);
                item->meteorology=synoptic::revision();
                item->frame.weatherVersion=transport::Wind::version();
                recent[head++&7]=item;
            }
        }
        std::call_once(item->frame.prepared,[&]{item->prepare(window,air);});
        if(item->drops.empty())return {};
        return item;
    }
#else
    ;
#endif
};
} // namespace peri::geo::showers
