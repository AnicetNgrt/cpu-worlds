#pragma once
#include "parts.hpp"
#include "camera-space.hpp"
#include "ephemeris.hpp"
#include "transport.hpp"
#ifdef PERI_SOLAR_WING
#include "sunfield.hpp"
#endif
#include "catalogue.hpp"
#include "rings.hpp"
// The observer lives in one translated and rotating planetary chart.
// Other planets are many thousands of planetary radii away. Preserve
// their apparent phase and energy when the disk is smaller than a pixel.
namespace peri::orbitmap {
using D=ephemeris::Vector;
struct Disk {
    D direction;
    D power;
    double radius;
};
inline D point(Vec v){return {v.x,v.y,v.z};}
inline D chartEye(const Camera& c){
    const auto p=camera_space::sector(c);
    return {p.x,p.y,p.z};
}
inline Vec vector(D v){return {float(v.x),float(v.y),float(v.z)};}
// Rotate all rays into each body's own chart. Keep depth in common
// megametres and keep the original ray for the inertial sky. Every
// resolved disk uses the ground and atmosphere the pilot can fly to.
struct Family {
    struct Lens {
        bool rotated=false;
        Camera copy;
        const Camera* cam;
        Vec x,y,z;
        Vec turn(Vec a)const{
            if(!rotated)return a;
            return {x.x*a.x+y.x*a.y+z.x*a.z,x.y*a.x+y.y*a.y+z.y*a.z,x.z*a.x+y.z*a.y+z.z*a.z};
        }
        V turn(V a)const{
            if(!rotated)return a;
            return V(x)*a.x+V(y)*a.y+V(z)*a.z;
        }
    };
    Lens lens[5];
    const Camera& camera(int i)const{return *lens[i].cam;}
    bool all;
    Family(const Camera& c,int observer):all(ephemeris::compact()&&ephemeris::travelling()){
        for(auto& q:lens)q.cam=&c;
        if(!all)return;
        const int from=ephemeris::domain(observer);
        const double t=c.preciseTime();
        const auto origin=ephemeris::position(from,t);
        const D anchor=point(from==5?meridian.pos:world[from].pos);
        D eye=chartEye(c)-anchor;
        if(c.nearBody>=0&&c.nearBody<5){
            const auto body=point(world[c.nearBody].pos);
            eye=(body-anchor)+D{c.nearEye[0],c.nearEye[1],c.nearEye[2]};
        }
        for(int i=0;i<5;i++){
            const int target=ephemeris::domain(i);
            if(from==target)continue;
            auto& q=lens[i];
            const auto pose=ephemeris::position(target,t);
            q.rotated=true;
            q.x=vector(pose.local.inverse(origin.local.x));
            q.y=vector(pose.local.inverse(origin.local.y));
            q.z=vector(pose.local.inverse(origin.local.z));
            auto& v=q.copy;
            q.cam=&v;
            v=c;
            const D p=point(world[target].pos)+pose.local.inverse(
                     (origin.center-pose.center)*1.e-6+origin.local.forward(eye));
            v.pos=vector(p);
            v.nearEye[0]=p.x;v.nearEye[1]=p.y;v.nearEye[2]=p.z;
            v.nearBody=-16-target;
            v.forward=q.turn(c.forward);
            v.right=q.turn(c.right);
            v.up=q.turn(c.up);
            v.count=0;
            if(c.count==16)v.ships[15]={};
            else if(c.ships[15].id==0x31544f4d)v.ships[15].pos=q.turn(c.motion());
        }
    }
};
// The observer in the frame of world i, megametres from that world's middle, in double: Family's own copy keeps single numbers (steps of 8 to 30 m between the planets).
inline D eyeAt(const Camera& c,int observer,int i){
    const int from=ephemeris::domain(observer),target=ephemeris::domain(i);
    const D anchor=point(from==5?meridian.pos:world[from].pos);
    D eye=chartEye(c)-anchor;
    if(c.nearBody>=0&&c.nearBody<5)eye=(point(world[c.nearBody].pos)-anchor)+D{c.nearEye[0],c.nearEye[1],c.nearEye[2]};
    if(from!=target){
        const double t=c.preciseTime();const auto origin=ephemeris::position(from,t),pose=ephemeris::position(target,t);
        eye=pose.local.inverse((origin.center-pose.center)*1.e-6+origin.local.forward(eye));
    }
    return eye+(point(world[target].pos)-point(world[i].pos));
}
struct Observatory {
    ephemeris::Light light{};
    LightTransport::Binary sources{ephemeris::legacy()};
    LightTransport::Detector plate{};
    stellar::Detector detector;
    Disk targets[5]{};
    int count=0;
    int chart=5;
    D eye{};
    double date=-1;
    D position{};
    Vec forward{};
    float aperture=0;
    double aspect=0;
    int body=-100;
    static double phase(double cosine){
        double x=std::clamp(cosine,-1.,1.);
        const double a=std::acos(x);
        return (std::sin(a)+(.5*ephemeris::tau-a)*x)/(.5*ephemeris::tau);
    }
    float starlight=1;
#ifdef PERI_SOLAR_WING
    bool groundWing=false;
    float planetWing[2]{},screenWing[2]{};
#endif
    IN_GIANT void begin(const Camera& c,int observer,float sensitivity=1)
#ifdef PART_GIANT
    {
        starlight=sensitivity;
        int id=ephemeris::domain(observer);
        detector.prepare(c);
        plate={c.right,c.up,c.forward,double(c.tanHalf)/c.h,c.w,c.h,&light};
        // The same observer pose can recur with a different stellar clock.
        const double when=ephemeris::solarTime(c.preciseTime());
        const D anchor=point(id==5?meridian.pos:world[id].pos);
        D rel=chartEye(c)-anchor;
        // The annulus uses a co-rotating wire position. Its ordinary
        // global eye is already evaluated at the physical shutter.
        if(c.nearBody>=0&&c.nearBody<5&&c.nearBody!=1){
            const auto body=point(world[c.nearBody].pos);
            rel=(body-anchor)+D{c.nearEye[0],c.nearEye[1],c.nearEye[2]};
        }
        if(date==when&&id==chart&&body==c.nearBody&&aperture==c.tanHalf&&aspect==double(c.w)/c.h&&
           position.x==rel.x&&position.y==rel.y&&position.z==rel.z&&
           !std::memcmp(&forward,&c.forward,sizeof(Vec)))return;
        count=0;date=when;chart=id;body=c.nearBody;aperture=c.tanHalf;aspect=double(c.w)/c.h;
        position=rel;forward=c.forward;
        auto origin=ephemeris::positionSolar(id,date);
        const auto stars=ephemeris::starsSolar(date);
        const auto local=origin.local;
        eye=origin.center+local.forward(rel)*1.e6;
        light=ephemeris::observe({eye,local},stars);
        sources=LightTransport::Binary(light);
#ifdef PERI_SOLAR_WING
        // A detector wing scatters light from the stellar disc, so its
        // total power must account for occultation in the source direction.
        // Leave the direct image on the full pressure and foreground solve.
        static const int mode=[](){
            const char* text=std::getenv("PERI_SOLAR_WING");
            return text&&text[0]>='1'&&text[0]<='3'&&!text[1]?text[0]-'0':0;
        }();
        if(mode&&(id==1||ephemeris::compact())){
            const D offset=id==1?rel:local.inverse(eye-ephemeris::positionSolar(1,date).center)*1.e-6;
            const double range=offset.length();
            if(range>1.e-8){
                const D to=offset*(-1./range);
                // The opaque lower boundary and the optical radius used
                // for the orbital light meter bracket the pressure limb.
                const double r=double(world[1].radius)+(mode==1?-.113:.115);
                const double s=std::min(1.,r/range);
                const double h=std::sqrt(1.-s*s);
                auto open=[&](D d,double a){
                    const double v=to.dot(d);
                    const double margin=s*a+.5*a*a;
                    if(v<h-margin)return 1.f;
                    if(v>h+margin)return 0.f;
                    return float(ephemeris::uncovered(a,std::asin(s),std::acos(std::clamp(v,-1.,1.))));
                };
                sources.main.wingFlux*=open(light.key,light.mainAngle);
                sources.amber.wingFlux*=open(light.amber,light.amberAngle);
            }
        }
        static const bool terrain=[](){
            const char* text="1";
            return text&&text[0]=='1'&&!text[1];
        }();
        groundWing=false;
        if(mode==3){
            // A detector wing carries admitted flux even when its pixel
            // misses the foreground body. Clip its *source* with the
            // observer's actual position and the two independent beams.
            // Keep the photosphere and the atmospheric view ray unchanged.
            for(int i:{0,2,3,4}){
                if(!ephemeris::compact()&&ephemeris::domain(i)!=id)continue;
                const D to=i==id?rel*(-1.):local.inverse(ephemeris::positionSolar(i,date).center-eye)*1.e-6;
                const double range=to.length();
                if(range<=1.e-8)continue;
                const double radius=i==2?1.427683174:radiometry::GasPath::mixture(i).radius;
                const double cap=i==2?0.:radiometry::GasPath::mixture(i).cap;
                const D centre=to*(1./range);
                auto admitted=[&](D d,double angle,bool red){
                    const double ct=centre.dot(d),a=std::sin(angle);
                    if(ct< -a)return 1.f;
                    const double st=centre.cross(d).length(),reach=range*a;
                    const double away=range*st;
                    if(away>radius+cap+reach)return 1.f;
                    if(ct>0.&&away+reach<radius)return 0.f;
                    const double s=std::min(1.,radius/range);
                    F geometric=radiometry::Transit::opening(float(st),float(ct),float(s),
                        float(std::sqrt(1.-s*s)),float(a));
                    // A wing in local air still traverses that air on
                    // its own pixel ray. Outside the atmosphere account
                    // also for partial admission through its distant limb.
                    if(!cap||range<=radius+cap)return geometric.v[0];
                    V path=radiometry::GasPath::orbit(i).light(float(range-radius),
                        float(st),float(ct),float(a));
                    // Use the photopic energies of the two stellar SPDs.
                    const V y=red?V(.2126f*1.33f,.7152f*.863f,.0722f*.527f):
                                  V(.2126f,.7152f*.944f,.0722f*.843f);
                    const F visible=dot(path,y)/(y.x+y.y+y.z);
                    const float h=float((range-radius-cap)/radiometry::GasPath::mixture(i).hm);
                    return sat(mix(geometric,visible,smooth(0.f,1.f,F(h)))).v[0];
                };
                const float main=admitted(light.key,light.mainAngle,false);
                const float amber=admitted(light.amber,light.amberAngle,true);
                if(terrain&&i==c.nearBody){
                    screenWing[0]=main;screenWing[1]=amber;
                    groundWing=true;
                }else{
                    sources.main.wingFlux*=main;
                    sources.amber.wingFlux*=amber;
                }
            }
            if(groundWing){
                planetWing[0]=sources.main.wingFlux;
                planetWing[1]=sources.amber.wingFlux;
                sources.main.wingFlux*=screenWing[0];
                sources.amber.wingFlux*=screenWing[1];
            }
        }
#endif
        if(ephemeris::compact())return;
        // Reject disks outside the whole field once, before packet work.
        // Leave enough margin for overscan and the largest point spread.
        const double halfAngle=std::atan(double(c.tanHalf)*std::hypot(1.,double(c.w)/c.h));
        constexpr D pigment[5]={{.28,.47,.70},{.82,.64,.44},{.31,.295,.25},{.68,.37,.22},{.68,.81,.94}};
        for(int i=0;i<5;i++){
            if(ephemeris::domain(i)==id)continue;
            const auto bodyPose=ephemeris::positionSolar(i,date);
            const D offset=bodyPose.center-eye;
            const double range=offset.length();
            if(range<1.)continue;
            const double radius=std::min(.2,double(world[i].radius)*1.e6/range);
            const D n=offset*(1./range),dir=local.inverse(n);
            if(dir.dot(point(c.forward))<std::cos(halfAngle+radius+.035))continue;
            const auto sources=ephemeris::observe(bodyPose,stars);
            const double a=phase(-bodyPose.local.forward(sources.key).dot(n))*sources.mainFlux;
            const double b=.112*phase(-bodyPose.local.forward(sources.amber).dot(n))*sources.amberFlux;
            targets[count++]={dir,pigment[i]*(.62*(a+b)),radius};
        }
    }
#else
    ;
#endif
    IN_GIANT V sky(V d,F pixel,V backdrop,int x=-1,int y=-1,const V* terrain=nullptr,const F* relief=nullptr)const
#ifdef PART_GIANT
    {
        // The deep sky uses a dark-adapted catalogue calibration.
        // The finite suns and other worlds share the scene's power scale.
        backdrop=backdrop*starlight;
        for(int i=0;i<count;i++){
            const Disk& disk=targets[i];
            const V delta=d-V(vector(disk.direction));
            const F dist=dot(delta,delta);
            const float rho=float(disk.radius);
            if(!any(dist<sq(rho+pixel*3.6f)))continue;
            // Gaussian reconstruction of an unresolved disk in solid
            // angle. Width includes diffraction, aim and pixel extent.
            const F ratio=rho/hi(1.e-7f,pixel);
            const F a=dist/hi(1.e-14f,sq(pixel));
            const F spread=.45f+.35f*sq(ratio);
            const F blurred=.5f*sq(ratio)/spread*ringsim::expNeg(.5f*a/spread);
            const F cover=mix(sat(blurred),ease(sat(.5f+(ratio-sqrtF(a))*(1.f/1.16f))),smooth(.6f,1.9f,ratio));
            const V p=V(vector(disk.power));
            const V beam=p*cover;
            backdrop=backdrop*(1-cover)+beam;
        }
        // Angular sizes and directions from the actual observer, even
        // halfway between worlds. Attenuation under eclipses follows
        // the same disk overlap law as the weather forcing.
        if(terrain){
            auto aperture=plate;
            aperture.terrain=terrain;
            aperture.relief=relief;
            return sources.light(d,pixel,backdrop,&aperture,x,y);
        }
        return sources.light(d,pixel,backdrop,&plate,x,y);
    }
#else
    ;
#endif
};
inline thread_local Observatory observer;
}
