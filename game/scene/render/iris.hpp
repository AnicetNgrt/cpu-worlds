#pragma once
#include "detector-sum.hpp"
#include "parts.hpp"
#include <array>
#include <mutex>
#include "photospheres.hpp"
#include "orbit-map.hpp"
#include "airlight.hpp"
#include "film.hpp"
#include "ground-meter.hpp"
#include "nocturne.hpp"
#include "foliage-path.hpp"
#include "arriving.hpp"
#include "film-glow.hpp"

namespace peri_glow {
inline thread_local Grid* sensor=nullptr;
inline thread_local int leftEdge=0,rightEdge=65535;
inline thread_local std::uint64_t litPackets=0;

// Strided scratch packets can extend past a work item at either side.
// Intersect them with the original pixel cuts, even for a shared sink.
struct Clip {
    int left=leftEdge,right=rightEdge;
    Clip(int x,int end){leftEdge=std::max(left,x);rightEdge=std::min(right,end);}
    ~Clip(){leftEdge=left;rightEdge=right;}
};

// Work only on exposed samples above white. The remainder is collinear
// with the source, so no colour component is independently thresholded.
__attribute__((noinline)) inline void collect(peri::V power,peri::F exposure,peri::F light,
        unsigned lanes,int x,int y,int count,const peri::F* area){
    ++litPackets; // A cache of RGB bytes alone cannot replay this packet.
    Grid* out=sensor;
    if(!out||y<out->y0()||y>=out->y1()||x<0||count<=0)return;
    const int first=std::max({leftEdge,out->x0(),x})-x;
    const int last=std::min({rightEdge,out->x1(),x+std::min(count,16)})-x;
    if(first>=last)return;
    lanes&=(1u<<last)-(1u<<first);
    if(area)lanes&=unsigned(*area>0.f);
    if(!lanes)return;
    // At most 64 clamped rays (4096 squared) per cell. Even after
    // white-balance and compensation, the peak sum fits below 2^32.
    peri::F factor=_mm512_maskz_div_ps(peri::Mask(lanes),((light-1.f)*exposure).v,light.v);
    if(area)factor=factor*(*area);
    power=power*factor;
    while(lanes){
        const int cx=(x+__builtin_ctz(lanes))/8;
        Sum part;
        const int end=std::min(16,(cx+1)*8-x);
        unsigned batch=lanes&((1u<<end)-1u);
        lanes^=batch;
        do {
            const int i=__builtin_ctz(batch);
            part.sample(power.x.v[i],power.y.v[i],power.z.v[i],x+i,y);
            batch&=batch-1;
        } while(batch);
        out->deposit(cx,y/8,part);
    }
}
} // namespace peri_glow

namespace peri::meter {
inline bool mesopicEnabled(){
    static const bool enabled=[](){
        const char* p="1";
        return p&&p[0]=='1'&&p[1]==0;
    }();
    return enabled;
}

// Radiometry at the observer, in a wide photometric field. Directions
// and distances are inertial, independent of the current render chart.
struct FieldLight {
    using D=ephemeris::Vector;
    static constexpr double reference=.0021;
    static constexpr double pi=.5*ephemeris::tau;
    static double soft(double x){
        x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);
    }
    // q = 1 - cos(radius) is a disk's solid angle divided by 2 pi.
    // Integrate n dot light over the actual visible spherical cap.
    // This converges to the Lambert phase law at infinity and to
    // max(0, mu) when the observer stands on the surface.
    static double phase(double s,double q,double mu){
        mu=std::clamp(mu,-1.,1.);
        if(s<1.e-6)return (std::sqrt(1.-mu*mu)+(pi-std::acos(mu))*mu)*(2./(3.*pi));
        const double t=std::sqrt(1.-mu*mu);
        if(mu<0.&&s>=t)return 0.;
        // Six-point Gauss-Legendre on cos(theta) = 1 - q*(1-w*w).
        // Squaring w removes the square-root singularity at the limb.
        constexpr double nodes[]={.033765242898424,.169395306766868,.380690406958402,
                                   .619309593041598,.830604693233132,.966234757101576};
        constexpr double weights[]={.171324492379170,.360761573048139,.467913934572691,
                                     .467913934572691,.360761573048139,.171324492379170};
        double mean=0.;
        for(int i=0;i<6;i++){
            const double w=nodes[i],u=q*(1.-w*w),a=u*(2.-u);
            const double normal=std::min(1.,a/s+(1.-u)*std::sqrt(std::max(0.,1.-a/(s*s))));
            const double base=mu*normal,amp=t*std::sqrt(1.-normal*normal);
            // Exact azimuthal integral of max(0,base+amp*cos(phi)).
            if(base<=-amp)continue;
            const double lit=base>=amp?base:
                (base*std::acos(-base/amp)+std::sqrt(amp*amp-base*base))/pi;
            mean+=w*weights[i]*lit;
        }
        return mean;
    }
    struct Disk {
        D n;
        double s,c,q,range;
        // Exact area of the two arcs on the observer's unit sphere.
        double visible(const Disk& b)const{
            if(b.range>=range||!b.s||!s)return 1.;
            const double d=std::clamp(n.dot(b.n),-1.,1.);
            if(d<=c*b.c-s*b.s)return 1.;
            if(d>=c*b.c+s*b.s)return std::max(0.,1.-b.q/q);
            const double h=std::sqrt(1.-d*d);
            auto arc=[](double x){return std::acos(std::clamp(x,-1.,1.));};
            const double a1=arc((b.c-c*d)/(s*h)),a2=arc((c-b.c*d)/(b.s*h));
            const double joint=arc((d-c*b.c)/(s*b.s));
            return std::clamp(1.-(pi-joint-a1*c-a2*b.c)/(pi*q),0.,1.);
        }
        double star(D direction,double r)const{
            const double gap=-n.dot(direction)-c;
            const double margin=s*r+r*r*.5;
            if(gap<-margin)return 1.;
            if(gap>margin)return 0.;
            const double angle=std::acos(std::clamp(-n.dot(direction),-1.,1.));
            return ephemeris::uncovered(r,std::asin(s),angle);
        }
    };
    static D localEye(const Camera& c,int from){
        const D anchor=orbitmap::point(from==5?meridian.pos:world[from].pos);
        if(c.nearBody>=0&&c.nearBody<5){
            const D site=orbitmap::point(world[c.nearBody].pos);
            return (site-anchor)+D{c.nearEye[0],c.nearEye[1],c.nearEye[2]};
        }
        return orbitmap::chartEye(c)-anchor;
    }
    // Keep metering diffuse sky through sunrise and sunset. Dropping
    // this term as reflected light rises can reverse the meter reading.
    // The image still uses its own exact occlusion and material rays.
    struct Transmission {
        double beam=1.,diffuse=0.,open=1.,surround=0.;
        void cross(double visibility,double sky,double angular){
            // A second occulting world can eclipse both the source and
            // the sky it illuminates. Order is immaterial.
            diffuse=diffuse*(visibility*angular)+(beam*open)*sky;
            beam*=visibility;
            open*=angular;
        }
    };
    static void limb(int i,const Disk& disk,D key,D amber,double ra,double rb,
                      Transmission& primary,Transmission& companion,double& correction,
                     const Photospheres* source=nullptr){
        // A rotating limb sweeps a finite angle during visual integration.
        // Match the angular variance of a disk plus a uniform sweep.
        // This is a conservative exposure footprint, independent of the
        // render chart, phase packet or worker history.
        constexpr double integration=1.;
        const double arc=integration*ephemeris::fast*ephemeris::table[i].spin;
        ra=std::sqrt(ra*ra+arc*arc/3.);
        rb=std::sqrt(rb*rb+arc*arc/3.);
        double a=source?source->visible(disk,key,ra,false):disk.star(key,ra);
        double b=source?source->visible(disk,amber,rb,true):disk.star(amber,rb);
        double skyA=0.,skyB=0.;
        // The near field occupies a substantial part of the hemisphere.
        // Fade local sky estimates with solid angle into geometric metering.
        const double w=soft((disk.q-.15)/.45);
        double localWeight=w;
        if(w>0.){
            const double mu=disk.n.dot(key),rim=disk.n.dot(amber);
            const double r=world[i].radius+radiometry::base(i);
            const double h=disk.range*1.e-6,eye=r+h;
            if(i==1){
                // First-order Chapman column at Aurelia's pressure limb.
                // Molecular uses a 46 km scale height at the 165 K
                // reference level and an isothermal tail at 111 K.
                localWeight*=1.-soft((h-.12)/.12);
                const double H=.046*111./165.,edge=8.*H/(pi*r);
                auto column=[&](double z){return .010*std::exp(std::clamp((r-z)/H,-60.,6.));};
                const double local=column(eye);
                const double grazing=local*std::sqrt(.5*pi*eye/H);
                primary.surround=std::max(primary.surround,w*(1.-std::exp(-grazing)));
                auto transmission=[&](double u){
                    const double out=2.*local/(std::abs(u)+std::sqrt(u*u+edge));
                    const double tangent=eye*std::sqrt(std::max(0.,1.-u*u));
                    const double tau=u>=0.?out:4.*column(tangent)/std::sqrt(edge)-out;
                    return std::exp(-std::clamp(tau,0.,60.));
                };
                a+=w*(transmission(mu)-a);
                b+=w*(transmission(rim)-b);
            }else if(i==2){
                // Cinder has no atmospheric veil. Integrate over the
                // terrain survey's spread of relief silhouettes.
                // The signed ray impact offset has a finite derivative at
                // the surface even as the geometric horizon tilts rapidly.
                auto horizon=[&](double u,double angular){
                    const double offset=eye*u*std::abs(u)/(1.+std::sqrt(std::max(0.,1.-u*u)));
                    const double margin=(eye-world[i].radius-.00755)+offset;
                    const double spread=.5*eye*u*angular;
                    const double scale=std::sqrt(.003*.003+spread*spread);
                    return 1./(1.+std::exp(std::clamp(-margin/scale,-40.,40.)));
                };
                a+=w*(horizon(mu,ra)-a);
                b+=w*(horizon(rim,rb)-b);
            }else{
                // Reuse the two atmospheric transport tables on Pelagos,
                // Vesper and Glacia. The distant estimate uses the phase
                // law. Near the surface, include reflected sky and the
                // extinguished direct beam from the same column.
                const auto gas=radiometry::Coefficients(i);
                localWeight*=1.-soft((h-gas.cap)/gas.cap);
                const float z=float(std::max(0.,h));
                // The proportion of the horizon filled by scattered light
                // is 1-exp(-tau) along the local grazing column. At
                // distance l the altitude gain is approximately l^2/(2R).
                // Integrate the molecular and aerosol exponentials over
                // the one-sided ray, using the existing green extinction.
                if(z<gas.cap){
                    const auto mix=radiometry::GasPath::mixture(i);
                    auto column=[&](double k,double H){
                        return k*std::exp(-z/H)*std::sqrt(.5*pi*eye*H)
                            *std::erf(std::sqrt((gas.cap-z)/H));
                    };
                    const double grazing=column(mix.ray[1],mix.hm)+column(mix.aerosol[1],mix.ha);
                    correction=w*(1.-std::exp(-grazing));
                    primary.surround=std::max(primary.surround,correction);
                }
                auto y=[](V c){return .2126*c.x.v[0]+.7152*c.y.v[0]+.0722*c.z.v[0];};
                // Outside the atmosphere the tabulated source narrows
                // with range. Integrate the remaining projected aperture
                // using a five-point Gauss-Chebyshev rule in one vector.
                auto angles=[&](double u,double radius){
                    F q=float(u);
                    if(z>gas.cap){
                        const double s=radius*std::sqrt(std::max(0.,(1.-u*u)*(1.-gas.cap/z)));
                        q.v[0]=float(u-.8660254037844386*s);
                        q.v[1]=float(u+.8660254037844386*s);
                        q.v[2]=float(u-.5*s);
                        q.v[3]=float(u+.5*s);
                    }
                    return q;
                };
                auto average=[](V c){
                    const F f=.2126f*c.x+.7152f*c.y+.0722f*c.z;
                    return (f.v[0]+f.v[1]+3.*(f.v[2]+f.v[3])+4.*f.v[4])/12.;
                };
                // The direct tables are lazily allocated. Skip their cold
                // build when both directions are below the first column.
                const bool dark=z<=gas.cap&&std::max(mu,rim)<-.006-std::sqrt(z*(2.*r+z))/(r+z);
                if(dark){
                    a+=w*(0.-a);
                    b+=w*(0.-b);
                }else{
                    const auto beam=radiometry::solar(i).both(z,angles(mu,ra),angles(rim,rb));
                    a+=w*(average(beam.key)-a);
                    b+=w*(average(beam.rim)-b);
                }
                // Effective lower boundaries. Preserve the existing
                // ground colour ratios. Their scale is chosen so the
                // integrated outgoing visible flux at the atmosphere
                // cap agrees with each planet's distant albedo.
                const V floor=i==4?V(.5372820f,.6121148f,.6491107f):
                    i==3?V(.2644798f,.1552753f,.1006730f):V(.2192183f,.3018744f,.2048433f);
                auto averageSky=[&](double cosine,V ground,V lamp){
                    const radiometry::Coefficients::Position uv(gas,z,float(cosine));
                    const V black=uv.read<0>(gas.a);
                    const double projected=disk.q*y(black);
                    if(correction<=0.)return 2.*w*projected;
                    const V diffuse=gas.lampSource(uv,float(cosine),floor,ground);
                    const V sky=black+uv.reflected<0>(gas.b)*diffuse;
                    const double estimate=y(lamp*sky)/y(lamp);
                    return 2.*w*(projected+correction*(estimate-projected));
                };
                V groundKey(0),groundRim(0);
                if(correction>0.&&std::max(mu,rim)>0.){
                    const auto direct=radiometry::solar(i).both(F(0),F(float(mu)),F(float(rim)));
                    groundKey=direct.key;
                    groundRim=direct.rim;
                }
                skyA=averageSky(mu,groundKey,V(1,.944f,.843f));
                skyB=averageSky(rim,groundRim,V(1.33f,.863f,.527f));
            }
        }
        // Absorption in the near field attenuates the entire source.
        // Seen from space the same limb covers a fraction of its area.
        // Keep the product of those two factors equal to transmission.
        auto accumulate=[&](Transmission& channel,double t,double sky){
            const double clear=t+(1.-localWeight)*(1.-t);
            channel.cross(clear,sky,clear>0.?t/clear:1.);
        };
        accumulate(primary,a,skyA);
        accumulate(companion,b,skyB);
    }
    // When a geometric limb crosses one or both stellar disks, retain
    // both clear beams and the exposed fraction of each disk.
    struct Aperture {
        GroundCard card{};
        float groundView=0.f;
        float key=0,rim=0,first=0,second=0;
        bool divided()const{return key>0.f||rim>0.f;}
    };
    // PERI_EXPOSURE_LENS=1: far from every world the meter reads the lit
    // ground the lens really shows, and a star by its angle from the lens.
    // Where a world fills nearly half of all directions, as it does for
    // anybody standing on it, the old meter returns.
    static bool lensMeter(){static const bool on=[]{const char* p="1";return p&&p[0]=='1'&&!p[1];}();return on;}
    // How closed the space round the eye is, 0 to 1. Nothing asked: open.
    static inline double (*enclosed)(const Camera&)=nullptr;
    // PERI_CIV_INDOOR=1: between walls every source outside counts only as
    // far as it reaches the eye. A structure answers two questions here:
    // how closed the place is, 0 to 1, and which share of the light passes
    // from a direction (camera axes; the second one is the main star's).
    static bool indoorMeter(){static const bool on=[]{const char* p="1";return p&&p[0]=='1'&&!p[1];}();return on;}
    struct Shelter {double (*closed)(const Camera&);double (*passes)(const Camera&,D way,D sun);
        // How many full suns reach the eye by mirrors or a shaft, by whatever
        // way; 1 as a surface facing the main star outside. Not cut to 1.
        double (*arrives)(const Camera&,D sun);};    // left out: nullptr
    // PERI_EXPOSURE_COLUMN=1: read that light as sunlit ground round the eye.
    static bool columnMeter(){static const bool on=[]{const char* p="1";return p&&p[0]=='1'&&!p[1];}();return on;}
    static inline Shelter shelter{nullptr,nullptr};
    // Day outside and a deck overhead, 0 to 1, for the main star's direction
    // in camera axes. Nothing asked: 0. Then no star shows beside sunlit walls.
    static inline double (*deckDay)(const Camera&,D sun)=nullptr;
    struct Reach {double closed=0.,stars=1.,body[5]{1.,1.,1.,1.,1.},key=1.,amber=1.,air=1.,enters=0.,suns=0.;};
    // Solved once per eye and solar time: the taps of an
    // accelerated clock share it, and so does every strip.
    static const Reach& reaching(const Camera& c,int from,D local){
        struct Kept {D eye{};double date=0.;int chart=-99;Reach value{};};
        static thread_local Kept kept;
        // The solar time sets suns and worlds; the picture's own clock can
        // stand still while it moves.
        const double date=ephemeris::solarTime(c.preciseTime());
        if(kept.chart==from&&kept.date==date&&kept.eye.x==local.x&&kept.eye.y==local.y&&kept.eye.z==local.z)return kept.value;
        // One solution for all strips and threads of a picture; the last
        // eyes of several players stay side by side.
        static std::mutex door;static std::array<Kept,16> solved;static unsigned turn=0;
        std::lock_guard<std::mutex> hold(door);
        for(const Kept& k:solved)if(k.chart==from&&k.date==date&&k.eye.x==local.x&&k.eye.y==local.y&&k.eye.z==local.z){kept=k;return kept.value;}
        Reach out;
        out.closed=shelter.closed&&shelter.passes?std::clamp(shelter.closed(c),0.,1.):0.;
        if(deckDay){
            const auto home=ephemeris::positionSolar(from,date);
            const D eye=home.center+home.local.forward(local)*1.e6;
            const double day=std::clamp(deckDay(c,home.local.inverse((ephemeris::starsSolar(date).a-eye).unit())),0.,1.);
            out.stars=(1.-day)*(1.-day);
        }
        if(out.closed>0.){
            const double t=date;
            const auto home=ephemeris::positionSolar(from,t);
            const D eye=home.center+home.local.forward(local)*1.e6;
            const auto binary=ephemeris::starsSolar(t);
            const D key=home.local.inverse((binary.a-eye).unit()),amber=home.local.inverse((binary.b-eye).unit());
            // Mean over even directions in the cone round an axis.
            auto mean=[&](D axis,double low,int rays){
                const D a=(std::abs(axis.y)<.9?axis.cross(D{0.,1.,0.}):axis.cross(D{1.,0.,0.})).unit(),b=axis.cross(a);
                double sum=0.;
                for(int i=0;i<rays;i++){
                    const double z=1.-(1.-low)*(i+.5)/rays,s=std::sqrt(std::max(0.,1.-z*z)),f=2.399963229728653*i;
                    sum+=std::clamp(shelter.passes(c,axis*z+a*(s*std::cos(f))+b*(s*std::sin(f)),key),0.,1.);
                }
                return sum/rays;
            };
            auto share=[&](double open){return 1.+out.closed*(open-1.);};
            // A star's patch wanders over floor and walls: a cone of 20
            // degrees, not the one ray that a spoke can cut.
            if(columnMeter()&&shelter.arrives)out.suns=std::max(0.,shelter.arrives(c,key));
            out.key=share(mean(key,.9397,128));out.amber=share(mean(amber,.9397,128));
            const double round=mean(D{0.,1.,0.},-1.,512);
            out.air=share(round);
            // What falls in lights floor and walls: all of the sunlight
            // where half of all directions are open, as on open ground.
            out.enters=out.closed*std::min(1.,2.*round);
            for(int i=0;i<5;i++){
                if(!ephemeris::compact()&&ephemeris::domain(i)!=from)continue;
                const auto pose=i==from?home:ephemeris::positionSolar(i,t);
                const D way=pose.center-eye;const double far=way.length();
                if(far<1.)continue;
                const double s=std::min(1.,(world[i].radius+radiometry::base(i))*1.e6/far);
                out.body[i]=share(mean(home.local.inverse(way*(1./far)),std::min(.9397,std::sqrt(1.-s*s)),128));
            }
            static const bool tell=std::getenv("PERI_CIV_CHECK")!=nullptr;
            if(tell)std::fprintf(stderr,"INDOOR closed %.3f enters %.3f key %.3f amber %.3f air %.3f worlds %.3f %.3f %.3f %.3f %.3f\n",out.closed,out.enters,out.key,out.amber,out.air,out.body[0],out.body[1],out.body[2],out.body[3],out.body[4]);
        }
        kept={local,date,from,out};
        solved[turn++%solved.size()]=kept;
        return kept.value;
    }
    // PERI_EXPOSURE_WIDE=tan: meter this half height whatever the zoom.
    static double lensWide(){static const double n=[]{const char* p=std::getenv("PERI_EXPOSURE_WIDE");const double q=p?std::atof(p):0.;return std::isfinite(q)?std::clamp(q,0.,2.):0.;}();return n;}
    // PERI_EXPOSURE_GROUND=1: on the ground of a world the eye adapts as it
    // does under air, on an airless moon too; the empty space's eye begins
    // where the horizon has dropped below level.
    static bool groundMeter(){static const bool on=[]{const char* p="1";return p&&p[0]=='1'&&!p[1];}();return on;}
    // PERI_EXPOSURE_CLOUD=1: read both suns as they arrive below the clouds
    // over the eye: what passes, and what the droplets send on downwards.
    // The broad cover of the weather decides, not the gap overhead.
    static bool cloudMeter(){static const bool on=[]{const char* p="1";return p&&p[0]=='1'&&!p[1];}();return on;}
    // The value itself is the towns' own: arriving.hpp, one function for both.
    static double arriving(int i,D up,D sun,double height,double seconds){return peri::arriving::clouds(i,up,sun,height+double(radiometry::base(i)),seconds);}
    struct Lens {
        D f,r,u;
        double x=0.,y=0.;
        double larger=1.;      // solid angle of the usual field over this one's
        // PERI_EXPOSURE_TELE=1: a telescope shows its small field as large as the
        // usual one, so what fills the picture reads the same at every zoom.
        static bool teleMeter(){static const bool on=[]{const char* p="1";return p&&p[0]=='1'&&!p[1];}();return on;}
        Lens(const Camera& c,const ephemeris::Pose& home):
            f(home.local.forward(orbitmap::point(c.forward)).unit()),
            r(home.local.forward(orbitmap::point(c.right)).unit()),
            u(home.local.forward(orbitmap::point(c.up)).unit()),
            x((lensWide()>0.?lensWide():double(c.tanHalf))*c.w/std::max(1,c.h)),
            y(lensWide()>0.?lensWide():double(c.tanHalf)){
            if(teleMeter()&&y>0.&&y<.55){const double X=x*.55/y,Y=.55;larger=std::atan(X*Y/std::sqrt(1.+X*X+Y*Y))/std::atan(x*y/std::sqrt(1.+x*x+y*y));}
        }
        // Integral of the lit surface over the solid angle inside the lens,
        // divided by 2 pi. offset: from the centre of the world to the eye.
        template<class Lit> double inside(D offset,double radius,const Lit& lit)const{
            const double far=offset.length(),reach=std::asin(std::min(1.,radius/far))+std::atan(std::sqrt(x*x+y*y))+1.e-6;
            if(reach<pi&&-offset.dot(f)<far*std::cos(reach))return 0.;
            constexpr int W=128,H=72;
            const double b0=offset.dot(offset)-radius*radius;
            double sum=0.;
            for(int j=0;j<H;j++)for(int i=0;i<W;i++){
                const double a=x*((i+.5)*2./W-1.),b=y*((j+.5)*2./H-1.),k=1./std::sqrt(1.+a*a+b*b);
                const D way=(f+r*a+u*b)*k;
                const double h=offset.dot(way),q=h*h-b0;
                if(h>=0.||q<=0.)continue;
                const double solid=k*k*k*(4.*x*y/(W*H));
                sum+=solid*lit((offset+way*(-h-std::sqrt(q)))*(1./radius));
            }
            return larger==1.?sum/(2.*pi):sum*larger/(2.*pi);
        }
        // Degrees from the edge of the lens, 0 inside.
        double outside(D d)const{
            const double z=std::max(1.e-3,d.dot(f)),a=d.dot(r)/z,b=d.dot(u)/z;
            if(d.dot(f)>0.&&std::abs(a)<=x&&std::abs(b)<=y)return 0.;
            const D rim=(f+r*std::clamp(a,-x,x)+u*std::clamp(b,-y,y)).unit();
            return std::acos(std::clamp(rim.dot(d),-1.,1.))*(180./pi);
        }
    };
    // What the reading depends on besides place, date and aim.
    struct Sight {
        int w=0,h=0;
        float tan=0.f;
        Vec right{},up{};
        double clock=0.;
        unsigned long long weather=0;
        Sight()=default;
        explicit Sight(const Camera& c){
            if(lensMeter()){w=c.w;h=c.h;tan=c.tanHalf;right=c.right;up=c.up;}
            if(cloudMeter()){clock=c.preciseTime();weather=(unsigned long long)(::synoptic::revision());}
        }
        bool operator==(const Sight& q)const{
            return clock==q.clock&&weather==q.weather&&w==q.w&&h==q.h&&tan==q.tan&&right.x==q.right.x&&right.y==q.right.y&&right.z==q.right.z&&
                up.x==q.up.x&&up.y==q.up.y&&up.z==q.up.z;
        }
    };
    static double field(const Camera& c,int from,D local,double& surround,Aperture& aperture){
        return fieldSolar(c,from,local,surround,aperture,ephemeris::solarTime(c.preciseTime()));
    }
    static double fieldSolar(const Camera& c,int from,D local,double& surround,Aperture& aperture,double t){
        const auto origin=ephemeris::positionSolar(from,t);
        const D eye=origin.center+origin.local.forward(local)*1.e6;
        const D forward=origin.local.forward(orbitmap::point(c.forward));
        const auto binary=ephemeris::starsSolar(t);
        auto pair=ephemeris::observe({eye,origin.local},binary);
        const D key=(binary.a-eye).unit(),amber=(binary.b-eye).unit();
        double throughA=1.,throughB=1.,reflected=0.;
        Disk image[5]{};
        ephemeris::Pose pose[5]{};
        for(int i=0;i<5;i++){
            if(!ephemeris::compact()&&ephemeris::domain(i)!=from)continue;
            pose[i]=i==from?origin:ephemeris::positionSolar(i,t);
            const D offset=eye-pose[i].center;
            const double d=offset.length(),radius=(world[i].radius+radiometry::base(i))*1.e6;
            if(d<1.)continue;
            const double s=std::min(1.,radius/d),edge=std::sqrt(1.-s*s);
            image[i]={offset*(1./d),s,edge,s*s/(1.+edge),d-radius};
            throughA*=image[i].star(key,pair.mainAngle);
            throughB*=image[i].star(amber,pair.amberAngle);
        }
        // Integrate the existing weights over all viewing directions.
        // The spherical mean of smoothstep(0,1,cos) is 1/4. The direct
        // weight averages to (1-(.35+.83)/2)/2. Distant observers retain
        // the orbital meter as the local atmosphere falls away.
        float terrestrial=0.f;
        auto& card=aperture.card;
        if(twilightEnabled()&&image[0].s){
            const auto& d=image[0];
            // Use the physical angle of Pelagos to retain the response
            // across surface and orbital cameras in every world chart.
            aperture.groundView=float(soft((d.s-.48)/.45));
            const double cap=1.e6*radiometry::Coefficients(0).cap;
            terrestrial=float(soft((2.*cap-d.range)/cap));
            const float local=float(soft((80000.-d.range)/70000.));
            if(local>0.f){
                card=GroundCard::survey(pose[0].local.inverse(d.n),pose[0],binary);
                card.local=local;
            }
        }
        auto meterWeight=[&](double view,double mean){
            return terrestrial>0.f?mean+(view-mean)*(1.-terrestrial):view;
        };
        // How far the horizon has dropped below level decides, by its sine.
        // It is 0 on the ground of every world, with or without air, and
        // needs no height in metres: 0 up to .16, all lens from .23 on.
        double space=0.;
        if(lensMeter()){
            space=1.;
            for(const auto& a:image)if(a.s)space=std::min(space,double(soft((a.c-.16)/.07)));
            // Between walls the old meter stays as well.
            if(space>0.&&enclosed)space*=1.-enclosed(c);
        }
        Reach reach;
        if(indoorMeter())reach=reaching(c,from,local);
        const bool sheltered=reach.closed>0.;
        if(sheltered&&card.local>0.f){card.sky*=float(reach.air);card.beam*=float(reach.key);}
        // Each sun's share that arrives at the eye below the clouds.
        double veil[5][2]={{1.,1.},{1.,1.},{1.,1.},{1.,1.},{1.,1.}},key0=1.,amber0=1.;
        if(cloudMeter())for(const int i:{0,4})if(image[i].s){
            const double near=1.-soft((image[i].c-.16)/.07);
            if(near<=0.)continue;
            const auto sun=ephemeris::observe(pose[i],binary);
            const D n=pose[i].local.inverse(image[i].n);
            const double height=std::max(0.,image[i].range*1.e-6),seconds=c.preciseTime();
            veil[i][0]=1.-near*(1.-arriving(i,n,sun.key,height,seconds));
            veil[i][1]=1.-near*(1.-arriving(i,n,sun.amber,height,seconds));
            key0*=veil[i][0];amber0*=veil[i][1];
        }
        // Approximate visible-band albedos for the five worlds.
        double bodyLight[5]{};
        constexpr double albedo[]={.30,.51,.11,.21,.56};
        for(int i=0;i<5;i++){
            const auto& a=image[i];
            if(!a.s)continue;
            double open=a.q;
            for(const auto& b:image)open*=a.visible(b);
            if(!open)continue;
            auto sun=ephemeris::observe(pose[i],binary);
            if(cloudMeter()){sun.mainFlux*=veil[i][0];sun.amberFlux*=veil[i][1];}
            const D n=pose[i].local.inverse(a.n);
            const double direct=.948*sun.mainFlux*phase(a.s,a.q,sun.key.dot(n))
                              +.105*sun.amberFlux*phase(a.s,a.q,sun.amber.dot(n));
            const double weight=.18+.82*(a.q+(1.-a.q)*meterWeight(soft(-a.n.dot(forward)),.25));
            bodyLight[i]=weight*open*albedo[i]*direct;
            if(space>0.){
                const double seen=Lens(c,origin).inside(eye-pose[i].center,(world[i].radius+radiometry::base(i))*1.e6,[&](D way){
                    const D m=pose[i].local.inverse(way);
                    return .948*sun.mainFlux*std::max(0.,sun.key.dot(m))+.105*sun.amberFlux*std::max(0.,sun.amber.dot(m));
                });
                const double lens=weight*albedo[i]*(open/a.q)*seen;
                bodyLight[i]=space>=1.?lens:bodyLight[i]+space*(lens-bodyLight[i]);
            }
            if(sheltered)bodyLight[i]*=reach.body[i];
            reflected+=bodyLight[i];
        }
        auto direct=[&](D d,double flux,double radius){
            double view=soft((d.dot(forward)-.35)/.48);
            if(space>0.){
                const Lens glass(c,origin);
                double off=glass.outside(d);if(glass.larger!=1.)off*=std::sqrt(glass.larger);
                const double lens=1./((1.+off*off*.25)*(1.+off*off*.25));      // a sun outside the picture: the square of the fall-off
                view=space>=1.?lens:view+space*(lens-view);
            }
            // The local adaptation mean represents light reaching the ground.
            // Suppress its all-sky floor for a sun visible only above a limb.
            // The lens term and the actual occultation are unchanged.
            static const bool project=[](){
                const char* p="1";
                return p&&p[0]=='1'&&!p[1];
            }();
            if(project&&lensMeter()&&terrestrial>0.){
                const auto& home=image[0];
                const double mu=home.n.dot(d);
                if(mu<0.){
                    const double portion=soft(1.+mu/std::hypot(radius,home.c));
                    const Lens glass(c,origin);
                    const double cosine=std::max(0.,d.dot(glass.f));
                    const double edge=std::sqrt(1.+glass.x*glass.x+glass.y*glass.y);
                    const double gate=soft(std::min(1.,edge*cosine));
                    const double ground=portion*portion;
                    return flux*meterWeight(view,.205*(ground+(1.-ground)*gate));
                }
            }

            return flux*meterWeight(view,.205);
        };
        if(sheltered){
            // The lit hall takes the place of the lit ground. Chosen in
            // pictures: a hall by day keeps its brightness, and by night
            // its streets can be read.
            constexpr double hall=.03;
            reflected+=hall*reach.enters*(throughA*.948*pair.mainFlux+throughB*.105*pair.amberFlux);
            // Half of all directions show ground, about a fifth of its light returns.
            if(reach.suns>0.)reflected+=.10*reach.suns*throughA*.948*pair.mainFlux;
            throughA*=reach.key;throughB*=reach.amber;
        }
        Photospheres source;
        if(mesopicEnabled())source.prepare(eye,binary,key,amber,pair.mainAngle,pair.amberAngle);
        if(cloudMeter()){pair.mainFlux*=key0;pair.amberFlux*=amber0;}
        const double base=reflected+.05*(direct(key,throughA*.948*pair.mainFlux,pair.mainAngle)+direct(amber,throughB*.105*pair.amberFlux,pair.amberAngle));
        if(!mesopicEnabled())return base;
        Transmission a,b;
        for(int i=0;i<5;i++)if(image[i].s){
            double correction=0.;
            limb(i,image[i],key,amber,pair.mainAngle,pair.amberAngle,a,b,correction,&source);
            reflected-=correction*bodyLight[i];
        }
        surround=a.surround;
        if(groundMeter())for(const auto& q:image)if(q.s)surround=std::max(surround,1.-double(soft((q.c-.16)/.07)));
        if(sheltered){a.diffuse*=reach.air;b.diffuse*=reach.air;a.beam*=reach.key;b.beam*=reach.amber;}
        const double ambient=reflected+.948*pair.mainFlux*a.diffuse+.105*pair.amberFlux*b.diffuse;
        const double A=.05*.948*pair.mainFlux*direct(key,a.beam,pair.mainAngle);
        const double B=.05*.105*pair.amberFlux*direct(amber,b.beam,pair.amberAngle);
        if(A>0.&&a.open>0.&&a.open<1.){
            aperture.key=float(A);
            aperture.first=float(a.open);
        }
        if(B>0.&&b.open>0.&&b.open<1.){
            aperture.rim=float(B);
            aperture.second=float(b.open);
        }
        return ambient+(aperture.key?0.:a.open*A)+(aperture.rim?0.:b.open*B);
    }
    static float read(const Camera& c,int observer,float& surround,Aperture& aperture){
        struct Cache {
            double t=0.;
            D eye{};
            Vec aim{};
            int chart=-99;
            float value=0,glow=0;
            Aperture split{};
            Sight sight{};
        };
        static thread_local Cache last;
        auto eq=[](auto a,auto b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
        const int from=ephemeris::domain(observer);
        const D local=localEye(c,from);
        const double date=ephemeris::solarTime(c.preciseTime());
        if(last.chart!=from||date!=last.t||!eq(local,last.eye)||!eq(c.forward,last.aim)||!(last.sight==Sight(c))){
            double fraction=0.;
            Aperture split{};
            const float light=float(field(c,from,local,fraction,split));
            last={date,local,c.forward,from,light,float(fraction),split,Sight(c)};
        }
        surround=last.glow;
        aperture=last.split;
        return last.value;
    }
};

// The same iris setting applies across the whole display. It must not depend
// on which objects a particular worker happens to see. Approximate the
// illumination of the local receiving hemisphere, including the sky arc
// visible beyond the limb. The daylight curve holds in deep space too.
struct SkyMeter {
    using D=ephemeris::Vector;
    static constexpr double reference=.0021;
    static constexpr float vacuum=.0125f;
    static constexpr double pi=.5*ephemeris::tau;
    static double soft(double x){
        x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);
    }
    // q = 1 - cos(radius) is a disk's solid angle divided by 2 pi.
    // Integrate n dot light over the actual visible spherical cap.
    // This converges to the Lambert phase law at infinity and to
    // max(0, mu) when the observer stands on the surface.
    static double phase(double s,double q,double mu){
        mu=std::clamp(mu,-1.,1.);
        if(s<1.e-6)return (std::sqrt(1.-mu*mu)+(pi-std::acos(mu))*mu)*(2./(3.*pi));
        const double t=std::sqrt(1.-mu*mu);
        if(mu<0.&&s>=t)return 0.;
        // Six-point Gauss-Legendre on cos(theta) = 1 - q*(1-w*w).
        // Squaring w removes the square-root singularity at the limb.
        constexpr double nodes[]={.033765242898424,.169395306766868,.380690406958402,
                                   .619309593041598,.830604693233132,.966234757101576};
        constexpr double weights[]={.171324492379170,.360761573048139,.467913934572691,
                                     .467913934572691,.360761573048139,.171324492379170};
        double mean=0.;
        for(int i=0;i<6;i++){
            const double w=nodes[i],u=q*(1.-w*w),a=u*(2.-u);
            const double normal=std::min(1.,a/s+(1.-u)*std::sqrt(std::max(0.,1.-a/(s*s))));
            const double base=mu*normal,amp=t*std::sqrt(1.-normal*normal);
            // Exact azimuthal integral of max(0,base+amp*cos(phi)).
            if(base<=-amp)continue;
            const double lit=base>=amp?base:
                (base*std::acos(-base/amp)+std::sqrt(amp*amp-base*base))/pi;
            mean+=w*weights[i]*lit;
        }
        return mean;
    }
    struct Disk {
        D n;
        double s,c,q,range;
        // Exact area of the two arcs on the observer's unit sphere.
        double visible(const Disk& b)const{
            if(b.range>=range||!b.s||!s)return 1.;
            const double d=std::clamp(n.dot(b.n),-1.,1.);
            if(d<=c*b.c-s*b.s)return 1.;
            if(d>=c*b.c+s*b.s)return std::max(0.,1.-b.q/q);
            const double h=std::sqrt(1.-d*d);
            auto arc=[](double x){return std::acos(std::clamp(x,-1.,1.));};
            const double a1=arc((b.c-c*d)/(s*h)),a2=arc((c-b.c*d)/(b.s*h));
            const double joint=arc((d-c*b.c)/(s*b.s));
            return std::clamp(1.-(pi-joint-a1*c-a2*b.c)/(pi*q),0.,1.);
        }
        double star(D direction,double r)const{
            const double gap=-n.dot(direction)-c;
            const double margin=s*r+r*r*.5;
            if(gap<-margin)return 1.;
            if(gap>margin)return 0.;
            const double angle=std::acos(std::clamp(-n.dot(direction),-1.,1.));
            return ephemeris::uncovered(r,std::asin(s),angle);
        }
    };
    static D localEye(const Camera& c,int from){
        const D anchor=orbitmap::point(from==5?meridian.pos:world[from].pos);
        if(c.nearBody>=0&&c.nearBody<5){
            const D site=orbitmap::point(world[c.nearBody].pos);
            return (site-anchor)+D{c.nearEye[0],c.nearEye[1],c.nearEye[2]};
        }
        return orbitmap::chartEye(c)-anchor;
    }
    // Keep metering diffuse sky through sunrise and sunset. Dropping
    // this term as reflected light rises can reverse the meter reading.
    // The image still uses its own exact occlusion and material rays.
    struct Transmission {
        double beam=1.,diffuse=0.,open=1.,surround=0.;
        void cross(double visibility,double sky,double angular){
            // A second occulting world can eclipse both the source and
            // the sky it illuminates. Order is immaterial.
            diffuse=diffuse*(visibility*angular)+(beam*open)*sky;
            beam*=visibility;
            open*=angular;
        }
    };
    static void limb(int i,const Disk& disk,D key,D amber,double ra,double rb,
                      Transmission& primary,Transmission& companion){
        // A rotating limb sweeps a finite angle during visual integration.
        // Match the angular variance of a disk plus a uniform sweep.
        // This is a conservative exposure footprint, independent of the
        // render chart, phase packet or worker history.
        constexpr double integration=1.;
        const double arc=integration*ephemeris::fast*ephemeris::table[i].spin;
        ra=std::sqrt(ra*ra+arc*arc/3.);
        rb=std::sqrt(rb*rb+arc*arc/3.);
        double a=disk.star(key,ra),b=disk.star(amber,rb),skyA=0.,skyB=0.;
        // The near field occupies a substantial part of the hemisphere.
        // Fade local sky estimates with solid angle into geometric metering.
        const double w=soft((disk.q-.15)/.45);
        double localWeight=w;
        if(w>0.){
            const double mu=disk.n.dot(key),rim=disk.n.dot(amber);
            const double r=world[i].radius+radiometry::base(i);
            const double h=disk.range*1.e-6,eye=r+h;
            if(i==1){
                // First-order Chapman column at Aurelia's pressure limb.
                // Molecular uses a 46 km scale height at the 165 K
                // reference level and an isothermal tail at 111 K.
                localWeight*=1.-soft((h-.12)/.12);
                const double H=.046*111./165.,edge=8.*H/(pi*r);
                auto column=[&](double z){return .010*std::exp(std::clamp((r-z)/H,-60.,6.));};
                const double local=column(eye);
                const double grazing=local*std::sqrt(.5*pi*eye/H);
                primary.surround=std::max(primary.surround,w*(1.-std::exp(-grazing)));
                auto transmission=[&](double u){
                    const double out=2.*local/(std::abs(u)+std::sqrt(u*u+edge));
                    const double tangent=eye*std::sqrt(std::max(0.,1.-u*u));
                    const double tau=u>=0.?out:4.*column(tangent)/std::sqrt(edge)-out;
                    return std::exp(-std::clamp(tau,0.,60.));
                };
                a+=w*(transmission(mu)-a);
                b+=w*(transmission(rim)-b);
            }else if(i==2){
                // Cinder has no atmospheric veil. Integrate over the
                // terrain survey's spread of relief silhouettes.
                // The signed ray impact offset has a finite derivative at
                // the surface even as the geometric horizon tilts rapidly.
                auto horizon=[&](double u,double angular){
                    const double offset=eye*u*std::abs(u)/(1.+std::sqrt(std::max(0.,1.-u*u)));
                    const double margin=(eye-world[i].radius-.00755)+offset;
                    const double spread=.5*eye*u*angular;
                    const double scale=std::sqrt(.003*.003+spread*spread);
                    return 1./(1.+std::exp(std::clamp(-margin/scale,-40.,40.)));
                };
                a+=w*(horizon(mu,ra)-a);
                b+=w*(horizon(rim,rb)-b);
            }else{
                // Reuse the two atmospheric transport tables on Pelagos,
                // Vesper and Glacia. The black-ground moment excludes the
                // ground reflections already counted by the phase law.
                const auto gas=radiometry::Coefficients(i);
                localWeight*=1.-soft((h-gas.cap)/gas.cap);
                const float z=float(std::max(0.,h));
                // The proportion of the horizon filled by scattered light
                // is 1-exp(-tau) along the local grazing column. At
                // distance l the altitude gain is approximately l^2/(2R).
                // Integrate the molecular and aerosol exponentials over
                // the one-sided ray, using the existing green extinction.
                if(z<gas.cap){
                    const auto mix=radiometry::GasPath::mixture(i);
                    auto column=[&](double k,double H){
                        return k*std::exp(-z/H)*std::sqrt(.5*pi*eye*H)
                            *std::erf(std::sqrt((gas.cap-z)/H));
                    };
                    const double grazing=column(mix.ray[1],mix.hm)+column(mix.aerosol[1],mix.ha);
                    primary.surround=std::max(primary.surround,w*(1.-std::exp(-grazing)));
                }
                auto y=[](V c){return .2126*c.x.v[0]+.7152*c.y.v[0]+.0722*c.z.v[0];};
                // Outside the atmosphere the tabulated source narrows
                // with range. Integrate the remaining projected aperture
                // using a five-point Gauss-Chebyshev rule in one vector.
                auto angles=[&](double u,double radius){
                    F q=float(u);
                    if(z>gas.cap){
                        const double s=radius*std::sqrt(std::max(0.,(1.-u*u)*(1.-gas.cap/z)));
                        q.v[0]=float(u-.8660254037844386*s);
                        q.v[1]=float(u+.8660254037844386*s);
                        q.v[2]=float(u-.5*s);
                        q.v[3]=float(u+.5*s);
                    }
                    return q;
                };
                auto average=[](V c){
                    const F f=.2126f*c.x+.7152f*c.y+.0722f*c.z;
                    return (f.v[0]+f.v[1]+3.*(f.v[2]+f.v[3])+4.*f.v[4])/12.;
                };
                // The direct tables are lazily allocated. Skip their cold
                // build when both directions are below the first column.
                const bool dark=z<=gas.cap&&std::max(mu,rim)<-.006-std::sqrt(z*(2.*r+z))/(r+z);
                if(dark){
                    a+=w*(0.-a);
                    b+=w*(0.-b);
                }else{
                    const auto beam=radiometry::solar(i).both(z,angles(mu,ra),angles(rim,rb));
                    a+=w*(average(beam.key)-a);
                    b+=w*(average(beam.rim)-b);
                }
                skyA=2.*disk.q*w*y(gas.average(z,float(mu),V(0)));
                skyB=2.*disk.q*w*y(gas.average(z,float(rim),V(0)));
            }
        }
        // Absorption in the near field attenuates the entire source.
        // Seen from space the same limb covers a fraction of its area.
        // Keep the product of those two factors equal to transmission.
        auto accumulate=[&](Transmission& channel,double t,double sky){
            const double clear=t+(1.-localWeight)*(1.-t);
            channel.cross(clear,sky,clear>0.?t/clear:1.);
        };
        accumulate(primary,a,skyA);
        accumulate(companion,b,skyB);
    }
    // When a geometric limb crosses one or both stellar disks, retain
    // both clear beams and the exposed fraction of each disk.
    struct Aperture {
        float key=0,rim=0,first=0,second=0;
        bool divided()const{return key>0.f||rim>0.f;}
    };
    IN_AIR static double field(const Camera& c,int from,D local,double& surround,Aperture& aperture)
#ifdef PART_AIR
    {
        const double t=c.preciseTime();
        const auto origin=ephemeris::position(from,t);
        const D eye=origin.center+origin.local.forward(local)*1.e6;
        const D forward=origin.local.forward(orbitmap::point(c.forward));
        const auto binary=ephemeris::stars(t);
        const auto pair=ephemeris::observe({eye,origin.local},binary);
        const D key=(binary.a-eye).unit(),amber=(binary.b-eye).unit();
        double throughA=1.,throughB=1.,reflected=0.;
        Disk image[5]{};
        ephemeris::Pose pose[5]{};
        for(int i=0;i<5;i++){
            if(!ephemeris::compact()&&ephemeris::domain(i)!=from)continue;
            pose[i]=ephemeris::position(i,t);
            const D offset=eye-pose[i].center;
            const double d=offset.length(),radius=(world[i].radius+radiometry::base(i))*1.e6;
            if(d<1.)continue;
            const double s=std::min(1.,radius/d),edge=std::sqrt(1.-s*s);
            image[i]={offset*(1./d),s,edge,s*s/(1.+edge),d-radius};
            throughA*=image[i].star(key,pair.mainAngle);
            throughB*=image[i].star(amber,pair.amberAngle);
        }
        // Keep the ground and its horizon on the wide adaptation curve.
        double space=1.;
        for(const auto& disk:image)if(disk.s)space=std::min(space,soft((disk.c-.23)/.25));
        // Approximate visible-band albedos for the five worlds.
        constexpr double albedo[]={.30,.51,.11,.21,.56};
        for(int i=0;i<5;i++){
            const auto& a=image[i];
            if(!a.s)continue;
            double open=a.q;
            for(const auto& b:image)open*=a.visible(b);
            if(!open)continue;
            const auto sun=ephemeris::observe(pose[i],binary);
            const D n=pose[i].local.inverse(a.n);
            const double direct=.948*sun.mainFlux*phase(a.s,a.q,sun.key.dot(n))
                              +.105*sun.amberFlux*phase(a.s,a.q,sun.amber.dot(n));
            const double weight=.18+.82*(a.q+(1.-a.q)*soft(-a.n.dot(forward)));
            // The binoculars enlarge a lit disc too. In open space meter
            // the part inside the lens at its apparent solid angle. Without
            // this an enlarged planet is exposed like an empty night sky.
            reflected+=weight*open*albedo[i]*direct;
            if(space<=0.||c.tanHalf<=0.f)continue;
            double field=open*direct;
            if(c.tanHalf<.55f){
                const double amount=soft((.55-c.tanHalf)/.29);
                const double seen=FieldLight::Lens(c,origin).inside(eye-pose[i].center,
                    (world[i].radius+radiometry::base(i))*1.e6,[&](D way){
                        const D m=pose[i].local.inverse(way);
                        return .948*sun.mainFlux*std::max(0.,sun.key.dot(m))+
                               .105*sun.amberFlux*std::max(0.,sun.amber.dot(m));
                    });
                field+=amount*std::max(0.,(open/a.q)*seen-field);
            }
            // Give the centre of the field a little more weight. A
            // resolved disc in a dark sky should keep its daylight colour.
            // Fade to the wide reading as the disc leaves the field.
            const double aim=-a.n.dot(forward);
            if(aim>0.){
                const double size=a.s/c.tanHalf;
                const double edge=std::sqrt(std::max(0.,1.-aim*aim))/(aim*c.tanHalf);
                const double centre=soft((1.05-edge)/.83)*soft((size-.015)/.10);
                const double spot=.052*direct*(open/a.q);
                field+=centre*std::max(0.,spot-field);
            }
            reflected+=space*weight*albedo[i]*(field-open*direct);
        }
        auto direct=[&](D d,double flux){
            return flux*soft((d.dot(forward)-.35)/.48);
        };
        const double base=reflected+.05*(direct(key,throughA*.948*pair.mainFlux)+direct(amber,throughB*.105*pair.amberFlux));
        if(!mesopicEnabled())return base;
        Transmission a,b;
        for(int i=0;i<5;i++)if(image[i].s)
            limb(i,image[i],key,amber,pair.mainAngle,pair.amberAngle,a,b);
        surround=a.surround;
        // Air already has its own dark-adaptation response.
        const double ambient=reflected+.948*pair.mainFlux*a.diffuse+.105*pair.amberFlux*b.diffuse;
        const double A=.05*.948*pair.mainFlux*direct(key,a.beam);
        const double B=.05*.105*pair.amberFlux*direct(amber,b.beam);
        if(A>0.&&a.open>0.&&a.open<1.){
            aperture.key=float(A);
            aperture.first=float(a.open);
        }
        if(B>0.&&b.open>0.&&b.open<1.){
            aperture.rim=float(B);
            aperture.second=float(b.open);
        }
        return ambient+(aperture.key?0.:a.open*A)+(aperture.rim?0.:b.open*B);
    }
#else
    ;
#endif
    static float read(const Camera& c,int observer,float& surround,Aperture& aperture){
        struct Cache {
            double t=0.;
            D eye{};
            Vec aim{};
            int chart=-99;
            float value=0,glow=0;
            Aperture split{};
            FieldLight::Sight lens{};
        };
        static thread_local Cache last;
        auto eq=[](auto a,auto b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
        const int from=ephemeris::domain(observer);
        const D local=localEye(c,from);
        const double date=ephemeris::solarTime(c.preciseTime());
        if(last.chart!=from||date!=last.t||!eq(local,last.eye)||!eq(c.forward,last.aim)||!(last.lens==FieldLight::Sight(c))){
            double fraction=0.;
            Aperture split{};
            const float light=float(field(c,from,local,fraction,split));
            last={date,local,c.forward,from,light,float(fraction),split,FieldLight::Sight(c)};
        }
        surround=last.glow;
        aperture=last.split;
        return last.value;
    }
};

// The same iris setting applies across the whole display. It must not depend
// on which objects a particular worker happens to see. Approximate the
// illumination of the local receiving hemisphere, including the sky arc
// visible beyond the limb. The daylight curve holds in deep space too.
struct Iris {
    float gain=1,response=0,sensitivity=1,latitude=0,starlight=1,incident=0;
    bool neutral=false;
    float forest=0.f;
    float surround=0;
    float daylight=0.f,compensation=1.f;
    SkyMeter::Aperture aperture{};
    static double soft(double x){
        x=std::clamp(x,0.,1.);
        return x*x*(3.-2.*x);
    }
    static double limit(int id){
        static constexpr double maximum=0.;
        return maximum>0.?maximum:(id==1?2.65:3.85);
    }
    void addLight(float extra){
        if(neutral)adapt(incident+extra);
    }
    void calibrate(float light){
        // The entire eye adapts to the same wide field, independent
        // of worker bounds, packet order or previous camera requests.
        const float ceiling=float(limit(0));
        const float ratio=light/float(SkyMeter::reference);
        gain=1.f+(ceiling-1.f)/(1.f+ratio*ratio);
        // Reduce dark-adapted catalogue sensitivity with field light.
        // Preserve the original daylight calibration when disabled.
        const float shutter=1.f/(1.f+light/.0075f);
        starlight=.4f*(shutter*shutter)/(1.f+.17f*(ceiling*ceiling-1.f));
        if(mesopicEnabled()){
            // The dark pupil would add A L in field power. Cap it by
            // the remaining daylight allowance U, with zero slope at
            // daylight. B varies from the clear sky to dense air.
            constexpr float vacuum=SkyMeter::vacuum,surface=.36f;
            const float B=vacuum+(surface-vacuum)*surround;
            const float gap=std::max(0.f,B-light);
            const float U=.95f*gap*gap/(gap+.05f*B);
            // Exposure added to L is P U / norm(P,U). Both partial
            // derivatives lie in [0,1] and dU/dL >= -.95, so the sum
            // remains increasing even for a custom pupil ceiling.
            auto power=[&](float pupil){
                const float A=pupil*pupil-1.f,P=A*light;
                const float norm=std::sqrt(P*P+U*U+2.f*surround*P*U);
                return norm>0.f?1.f+A*U/norm:1.f;
            };
            const float next=power(ceiling);
            gain=std::sqrt(next);
            // Match the catalogue slope at black. Keep this correction
            // at the calibrated ceiling when an override opens the pupil
            // further, so a rising field does not increase starlight.
            const float pupil=std::min(ceiling,3.85f);
            const float dark=1.f+(pupil-1.f)/(1.f+ratio*ratio);
            const float calibrated=ceiling==pupil?next:power(pupil);
            starlight*=dark*dark/calibrated;
            // Increase visual sensitivity after the pupil without
            // changing the catalogue, airglow or lamp calibration.
            // End one stop above the dark reference in dense air,
            // scaling the transition with the available field power.
            const float edge=2.f*float(SkyMeter::reference)*ceiling*ceiling*(B/surface);
            const float x=light*next/edge;
            if(x<1.f&&surround>0.f){
                // At most two stops. Since d[x(1-x)^3]/dx >= -1/4,
                // the recorded field retains at least 1/4 slope.
                const float f=1.f-x;
                gain*=std::sqrt(1.f+3.f*surround*f*f*f);
            }
        }
    }
    void adapt(float light){
        // Any partial beams stay in aperture so adding local light,
        // such as a nearby hot disk, re-evaluates the same exposure.
        incident=light;
        // Meter the entire aperture, including partially eclipsed disks.
        // Ease in up to 0.8 stops for diffuse subjects, backing off under
        // intense illumination. Keep the catalogue and pupil calibration.
        const float field=light+aperture.key*aperture.first+aperture.rim*aperture.second;
        daylight=float(soft(field/(field+.04f)));
        compensation=std::exp2(.8f*daylight/(1.f+.5f*field));
        if(!aperture.divided()){calibrate(light);return;}
        // Average the aperture in exposure stops. The direct stellar
        // fractions give the weights of the four lighting states.
        // Integrate catalogue sensitivity in the renderer's square-root
        // power units before the nonlinear film response. This keeps
        // both ends of a transit finite without inverting a saturated
        // response curve near the final contact.
        float g=0.f,s=0.f;
        auto sample=[&](float extra,float weight){
            if(weight>0.f){
                calibrate(light+extra);
                g+=weight*(std::log(gain));
                s+=weight*(std::sqrt(starlight));
            }
        };
        const auto& p=aperture;
        sample(0.f,(1.f-p.first)*(1.f-p.second));
        sample(p.key,p.first*(1.f-p.second));
        sample(p.rim,(1.f-p.first)*p.second);
        sample(p.key+p.rim,p.first*p.second);
        gain=std::exp(g);
        starlight=s*s;
    }
    Iris(const Camera& c,int observer,float nearby=0.f){
        if(linear()){
            neutral=true;
            adapt(SkyMeter::read(c,observer,surround,aperture)+nearby);
            return;
        }
        if(!ephemeris::enabled()||limit(observer)<=1.)return;
        const int group=ephemeris::domain(observer);
        double stops=0.,land=0.;
        for(int i=0;i<5;++i){
            if(ephemeris::domain(i)!=group)continue;
            const auto v=orbitmap::chartEye(c)-orbitmap::point(world[i].pos);
            const double r=v.length();
            const double radius=world[i].radius;
            if(r<.1*radius||r>=radius*2.15)continue;
            const auto n=v*(1./r);
            const double h=std::max(0.,r/radius-1.);
            const double limb=std::sqrt(h*(2.+h))/(1.+h);
            land=std::max(land,1.-soft(h/1.05));
            const auto suns=ephemeris::at(i,c.preciseTime());
            auto light=[&](double mu,double intensity){
                return soft((mu+.09+.12*limb)/.25)*soft(intensity/.10);
            };
            const double main=light(suns.key.dot(n),suns.mainFlux);
            const double amber=light(suns.amber.dot(n),suns.amberFlux);
            const double night=(1.-main)*(1.-.55*amber);
            stops=std::max(stops,night*(1.-soft(h/1.15)));
        }
        // The entire display shares the same camera calibration. The
        // linear part grows with solid angle of the local world. It is
        // independent of worker bounds, packet order and image history.
        const int stock=meter::stock();
        response=stock?float(land):0;
        if(stock>1)response=std::min(1.f,response*float(stock)*.7f);
        sensitivity=stock==2?1.32f:stock==3?2.36f:1.88f;
        if(stock>=4){
            // A bright object viewed from shadow must retain all of its
            // daylight texture. Night adaptation has a bounded contribution
            // in the square-root domain. All workers use the same curve.
            response=1.f;
            sensitivity=stock==5?1.58f:stock==6?1.08f:1.32f;
            latitude=stock==5?.15f:stock==6?.052f:.095f;
        }
        if(stops>1e-7)gain=float(std::exp(std::log(limit(observer))*stops));
    }
    // Piecewise sRGB OETF. On the power branch fit 1.055*t^(5/3)-.055
    // in the fourth root of linear light. Error below .001 of one byte.
    static inline F srgb(F root){
        const F x=sq(root),t=sqrtF(root)-.61827252f;
        const F high=.41838923f+t*(1.27608221f+t*(.68811111f+t*(-.12229431f+
                       t*(.06372526f+t*(-.06639326f+t*.06914416f)))));
        return sel(x>.0031308f,high,12.92f*x);
    }
    // What the eye makes of the light, for all worlds and hours. Everything here follows from the light at the
    // pixel and from the one adaptation of the whole picture, so any machine draws the same.
    inline V developNeutral(V color,int x,int py,int count,const F* area)const{
        // Bound only beyond display white, before squaring hot stellar rays.
        auto safe=[](F q){return lo(hi(q,0.f),4096.f);};
        const V exposed(safe(color.x),safe(color.y),safe(color.z));
        // White is daylight on the ground, preserving its luminance.
        using White=radiometry::Daylight;
        constexpr float whiteY=.2126f*White::red+.7152f*White::green+.0722f*White::blue;
        V power=exposed*exposed*V(whiteY/White::red,whiteY/White::green,whiteY/White::blue);
        F y=power.x*.2126f+power.y*.7152f+power.z*.0722f;
        // Rods take over below about a tenth of a candela per square metre: colour goes, red goes first, and
        // what is left looks bluish. By day they are blind, so deep shade keeps its colour.
        const float dark=1.f-daylight,night=dark*dark*dark*dark;
        F rods(0.f);
        if(dark>0.f){
            const F u=y*(1.f/9.e-4f);
            rods=night/(1.f+sq(u)*sqrtF(u));
            const F v=power.x*.02f+power.y*.55f+power.z*.43f;
            power=mix(power,V(v*.80f,v*.99f,v*1.42f),rods*.92f);
            y=power.x*.2126f+power.y*.7152f+power.z*.0722f;
        }
        // Foot, middle and shoulder. By night the middle lifts what lamps light, while land without lamps stays
        // dark on the foot, and the shoulder is long: a lit square, the lamp above it and its wall all keep their shape.
        // By day the foot is long and deep, so haze, far hills and deep water keep their contrast, and only deep shade is lifted.
        auto between=[&](float byNight,float byDay){return byDay+(byNight-byDay)*night;};
        const float lift=between(3.f,1.f),foot=between(.010f,2.28f),start=between(.36f,.135f)*foot,shoulder=between(2.4f,1.85f);
        const F exposure=gain*gain*compensation*between(1.f,3.14f)*lift,seen=y*exposure;
        F bend=(seen+start*lift)/(seen+foot*lift),light=seen*bend;
        if(dark>0.f){
            // Where it is bright at night the eye there closes: lava fields and lit halls keep their colour.
            const F v=1.f+light*(night*night*(1.f/.15f)),root=sqrtF(v),held=1.f/(root*sqrtF(sqrtF(root)));      // v to the power -5/8
            bend=bend*held;light=light*held;
        }
        const Mask bright=light>1.f;
        if(__builtin_expect(any(bright),0))
            peri_glow::collect(power,exposure*bend,light,bright,x,py,count,area);
        const F scale=exposure*bend*(light+1.f)/(light*(light+shoulder)+1.f);
        V result=power*scale;
        const F grey=y*scale,room=hi(0,1-grey);
        // Develop colour along the original hue at constant photopic Y.
        // Fade before the weakest channel would cross zero. The same
        // shoulder below still gathers the brightest colours into white.
        const F least=lo(result.x,lo(result.y,result.z));
        const F floorFraction=sat(least/hi(grey,.00025f));
        const F boost=.32f*room*(1.f-.34f*grey)*(floorFraction*(2.f-floorFraction))*(1.f-rods);
        const V axis(grey,grey,grey);
        result=result+(result-axis)*boost;
        const F delta=hi(0,maxComp(result)-grey);
        const F knee=hi(0,delta-.63f*room);
        if(any(knee>0)){
            // Limit chroma along a line of constant luminance. Even
            // strongly saturated daylight never clips an individual hue.
            const F white=sq(knee)/hi(1.e-12f,delta*(knee+.37f*room));
            result=mix(result,axis,white);
        }
        return V(sqrtF(sat(result.x)),sqrtF(sat(result.y)),sqrtF(sat(result.z)));
    }
    inline V develop(V color,int x=-1,int y=-1,int count=0,const F* area=nullptr)const{
        if(neutral)return developNeutral(color,x,y,count,area);
        if(response>0.f){
            // Input primaries represent the square root of exposure.
            // Map the black point to zero without a constant lift. Use
            // a common luminance response for the toe, then roll off the
            // high channels separately as the sensor approaches white.
            V exposed(hi(0,color.x),hi(0,color.y),hi(0,color.z));
            F exposure=gain*gain*sensitivity;
            if(latitude>0.f && gain>1.f){
                // Scalar gain tends to the fully adapted value at black,
                // to unity for bright sources. The transmitted maximum
                // is strictly monotone and slope never drops below 1.
                F envelope=hi(exposed.x,hi(exposed.y,exposed.z));
                F k=1.f+(latitude*(gain-1.f))/(latitude+envelope*(gain-1.f));
                exposure=sq(k)*sensitivity;
            }
            V power=exposed*exposed*exposure;
            F luminance=power.x*.2126f+power.y*.7152f+power.z*.0722f;
            auto factor=[](F l){
                return (2.24f*l+.124f)/(l*(2.17f*l+.78f)+.25f);
            };
            F scale=factor(luminance);
            V common=power*scale;
            V safe=power*V(factor(power.x),factor(power.y),factor(power.z));
            F peak=hi(common.x,hi(common.y,common.z));
            F shoulder=smooth(.49f,1.21f,peak);
            V lit=mix(common,safe,shoulder);
            V result(sqrtF(sat(lit.x)),sqrtF(sat(lit.y)),sqrtF(sat(lit.z)));
            if(response==1.f)return result;
            F m=hi(0,hi(color.x,hi(color.y,color.z)));
            V raw=color*(gain/sqrtF(1+sq(m)*(gain*gain-1.f)));
            return mix(raw,result,response);
        }
        if(gain==1.f)return color;
        // The intermediate display primaries encode the square root of
        // linear energy. Reinhard on the peak preserves RGB hue and maps
        // input white to white, with a linear toe and no added black level.
        F peak=hi(0,hi(color.x,hi(color.y,color.z)));
        return color*(gain/sqrtF(1.f+peak*peak*(gain*gain-1.f)));
    }
    // Encoding has a single input type. An arbitrary scene colour cannot
    // be used in place of a finished detector exposure.
    void capture(uint8_t* out,const footprint::Detector::Reading& reading,int count)const{
        V value=reading.colour();
        if(neutral)value=V(srgb(value.x),srgb(value.y),srgb(value.z));
        packRGB(out,value,count);
    }
    void full(uint8_t* out,V value,int x,int y,int count)const{
        using Eye=footprint::Detector;
        const auto frame=Eye::one(value,F(0),[&](const Eye::Path& path){
            return Eye::Terminal{develop(path.colour,x,y,count,path.area()),path.depth};
        });
        capture(out,frame,count);
    }
    V record(V value,int,int)const{return value;}
};
}
