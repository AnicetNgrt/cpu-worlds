#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstdint>
// All systems use worldSecond from the gateway and 40 SI seconds per
// worldSecond. All vectors in this file are double precision, metres.
// Orbit-mean Kepler elements about a shared barycentre, with the binary
// and close moon resolved explicitly. This is a restricted system.
// Long-term secular evolution and other perturbations are omitted.
namespace ephemeris {
// Camera timestamps, weather and all motion clocks remain in world seconds.
// Only astronomy sees the affine map about the observation instant. The
// extra terms occupy a motion record that is already reserved by its tag.
struct SolarFrame {
    double anchor=0.,offset=0.,rate=1.;
    double date(double raw)const{
        if(rate==1.)return offset==0.?raw:raw+offset;
        return raw+offset+(raw-anchor)*(rate-1.);
    }
};
template<class Camera> inline SolarFrame solarFrame(const Camera& c){
    if(c.count<0||c.count>=16)return {};
    const auto& q=c.ships[15];
    if((q.id!=0x31544f4d&&q.id!=0x31534d54)||q.forward.z!=42421.f)return {};
    const float rate=q.up.z;
    if(!(rate>=1.f&&rate<=30.f))return {};
    const double offset=double(q.up.x)+double(q.up.y);
    const double anchor=c.preciseTime();
    if(!std::isfinite(offset)||!std::isfinite(anchor))return {};
    return {anchor,offset,rate};
}
inline thread_local SolarFrame solarFrameNow{};
inline double solarTime(double raw){return solarFrameNow.date(raw);}
inline double solarSpeed(){return solarFrameNow.rate;}
inline double solarOffset(){return solarFrameNow.offset;}
constexpr double tau=6.283185307179586476925286766559;
constexpr double au=149597870700., solarRadius=695700000.;
constexpr double sunMu=1.32712440018e20, fast=40.;
constexpr double primary=1.24, secondary=.82;
constexpr double totalMu=sunMu*(primary+secondary);
constexpr double r1=1.33*solarRadius,r2=.81*solarRadius;
constexpr double separation=.142*au;
constexpr double moonRadius=21377558.32643195;
constexpr double tide=.00031796685304709426;
constexpr double tideA=9.80665*10007790.*10007790.;
constexpr double cinderGravity=2.716;
constexpr double tideB=cinderGravity*1427683.174*1427683.174;
constexpr double armA=moonRadius*tideB/(tideA+tideB);
struct Vector {
    double x,y,z;
    Vector operator+(Vector a) const {return {x+a.x,y+a.y,z+a.z};}
    Vector operator-(Vector a) const {return {x-a.x,y-a.y,z-a.z};}
    Vector operator*(double k) const {return {x*k,y*k,z*k};}
    double dot(Vector a) const {return x*a.x+y*a.y+z*a.z;}
    Vector cross(Vector a) const {return {y*a.z-z*a.y,z*a.x-x*a.z,x*a.y-y*a.x};}
    double length() const {return std::sqrt(dot(*this));}
    Vector unit() const {return *this*(1./length());}
};
constexpr Vector polar{.4300017810761546,-.793849441986747,-.4300017810761546};
constexpr Vector lunar{.5613363236699855,.6081143506424843,-.5613363236699855};
constexpr Vector giant{-.28,.94,.20};
inline const Vector key0=Vector{-.82f,.34f,-.085f}.unit();
inline const Vector amber0=Vector{-.39f,.20f,1.f}.unit();
struct Frame {
    Vector x,y,z;
    Vector forward(Vector a) const {return x*a.x+y*a.y+z*a.z;}
    Vector inverse(Vector a) const {return {x.dot(a),y.dot(a),z.dot(a)};}
    Frame operator*(const Frame& a) const {return {forward(a.x),forward(a.y),forward(a.z)};}
};
inline Frame rotate(Vector k,double angle){
    const double s=std::sin(angle),c=std::cos(angle);
    const auto arm=[&](Vector a){return a*c+k.cross(a)*s+k*(k.dot(a)*(1.-c));};
    return {arm({1,0,0}),arm({0,1,0}),arm({0,0,1})};
}
// At epoch zero the stellar primary is in the preferred launch
// hemisphere on each world. The unlit sky follows the inertial axes.
inline const Frame reference=[](){
    const Vector x=key0*(-1.),y=polar.cross(x).unit();
    return Frame{x,y,x.cross(y)};
}();
struct Orbit {
    double a,e,inclination,node,periapsis,mean,spin;
    Vector axis;
};
constexpr Orbit sea{1.32,.031,-.018,.14,-.38,.22,tide,polar};
constexpr Orbit table[]={
    sea,
    {1.94,.014,.026,1.98,.49,.79,tau/39500.,giant},
    sea,
    {.91,.059,.044,-1.23,.92,1.28,tau/71700.,{.13,-.91,-.36}},
    {2.56,.083,-.031,2.4,.15,2.19,tau/54220.,{-.18,-.71,-.68}},
    // The orbital yard and the Kestrel encounter have their own convoy
    // orbit. Its axes remain inertial. The station rotates internally.
    {1.555,.012,.008,.35,-.18,-.16,0.,{0,1,0}}
};
// Pelagos and Cinder share a rotating chart. The outer planets and the
// Meridian convoy each have a separate, translating world origin.
inline int domain(int id){return id==2?0:id>=0&&id<5?id:5;}
inline bool travelling(){
    static const bool active=[](){
        const char* p=std::getenv("PERI_TRAVEL");
        return p&&p[0]=='1'&&p[1]==0;
    }();
    return active;
}
inline int index(int i){return i>=0&&i<5?i:5;}
inline double phase(double mu,double radius,double seconds){
    return std::remainder(std::sqrt(mu/(radius*radius*radius))*seconds,tau);
}
inline double eccentric(double m,double e){
    double p=m+e*std::sin(m);
    for(int k=0;k<4;k++)p-=(p-e*std::sin(p)-m)/(1.-e*std::cos(p));
    return p;
}
// A deliberately compact satellite family carried around the binary by
// the Pelagos orbit. Orbit radii grow as 2^(2/3), giving the three outer
// periods the ratio 1:2:4. This is a prescribed, restricted model.
// Mutual orbital perturbations and secular stability are not assumed.
inline bool compact(){
    static const bool active=[](){
        const char* p=std::getenv("PERI_COMPACT");
        return p&&p[0]=='1'&&p[1]==0;
    }();
    return active;
}
constexpr double familyMu=3.54e15;
inline Vector satellite(int i,double seconds){
    if(i==1)return {};
    const int k=i==3?1:i==4?2:i==5?3:0;
    constexpr double rad[]={126.e6,200012532.54799312,317500104.573508,61.e6};
    constexpr double anomaly[]={.45,3.54,3.514203673205104,-1.34};
    constexpr double inclination[]={.18,-.086,.034,-.34};
    constexpr double ascending[]={.45,-1.13,1.56,2.4};
    const double u=anomaly[k]+phase(familyMu,rad[k],seconds)-ascending[k];
    const Frame plane=rotate(reference.z,ascending[k])*rotate(reference.x,inclination[k]);
    return plane.forward(reference.x*std::cos(u)+reference.y*std::sin(u))*rad[k];
}
struct Pose {
    Vector center;
    Frame local;
};
inline Pose positionSolar(int body,double t){
    const int i=index(body);
    const Orbit& o=table[i];
    const double seconds=fast*t;
    const auto& path=compact()?sea:o;
    const auto node=rotate(reference.z,path.node);
    const auto plane=node*rotate(reference.x,path.inclination)*rotate(reference.z,path.periapsis);
    const double radius=path.a*au;
    const double u=eccentric(path.mean+phase(totalMu,radius,seconds),path.e);
    Vector orbit=plane.forward(reference.x*(radius*(std::cos(u)-path.e))+
                     reference.y*(radius*std::sqrt(1.-path.e*path.e)*std::sin(u)));
    if(compact())orbit=orbit+satellite(i,seconds);
    const Frame spin=rotate(reference.z,o.node+o.periapsis+o.mean)*
                     rotate(o.axis.unit(),std::remainder(o.spin*seconds,tau));
    if(i==0||i==2)return {orbit+spin.forward(lunar)*(i==2?moonRadius-armA:-armA),spin};
    return {orbit,spin};
}
inline Pose position(int body,double t){return positionSolar(body,solarTime(t));}
struct Binary {Vector a,b;};
inline Binary starsSolar(double t){
    const double u=.85+phase(totalMu,separation,t*fast);
    const Vector link=(reference.x*std::cos(u)+reference.y*std::sin(u))*separation;
    return {link*(-secondary/(primary+secondary)),link*(primary/(primary+secondary))};
}
inline Binary stars(double t){return starsSolar(solarTime(t));}
// Fraction of the emitter's projected solid angle left visible by its
// companion. Small-angle disk intersection. Stellar angular radii below
// 0.01 radians. The large lunar occultation is evaluated at the receiver.
inline double uncovered(double a,double b,double d){
    if(d>=a+b)return 1.;
    if(d<=std::abs(a-b))return b>=a?0.:1.-(b*b)/(a*a);
    const auto segment=[](double r,double s){
        const double x=std::clamp(s/r,-1.,1.);
        return r*r*(std::acos(x)-x*std::sqrt(std::max(0.,1.-x*x)));
    };
    const double x=(a*a-b*b+d*d)/(2.*d);
    return std::clamp(1.-(segment(a,x)+segment(b,d-x))/(.5*tau*a*a),0.,1.);
}
struct Light {
    Vector key,amber;
    double mainFlux,amberFlux;
    double mainAngle,amberAngle;
};
inline Light legacy(){return {key0,amber0,1.,1.,.0055,.0029};}
inline bool enabled(){
    static const bool active=[](){
        const char* p=std::getenv("PERI_SOLAR");
        return p&&p[0]=='1'&&p[1]==0;
    }();
    return active;
}
inline Light observe(const Pose& p,Binary st){
    const Vector a=p.local.inverse(st.a-p.center);
    const Vector b=p.local.inverse(st.b-p.center);
    const double da=std::max(r1,a.length()),db=std::max(r2,b.length());
    Light q{a*(1./da),b*(1./db),2.13*au*au/(da*da),2.13*au*au/(db*db),
            std::asin(r1/da),std::asin(r2/db)};
    const double chord=(q.key-q.amber).length();
    if(chord<q.mainAngle+q.amberAngle+1.e-6){
        const double separationAngle=2.*std::asin(.5*chord);
        if(da>db)q.mainFlux*=uncovered(q.mainAngle,q.amberAngle,separationAngle);
        else q.amberFlux*=uncovered(q.amberAngle,q.mainAngle,separationAngle);
    }
    return q;
}
inline Light sampleSolar(int body,double t){return observe(positionSolar(body,t),starsSolar(t));}
inline Light sample(int body,double t){return sampleSolar(body,solarTime(t));}
inline const Frame& axes(int body,double raw){
    const double t=solarTime(raw);
    struct Basis {double t;Frame value;bool valid;};
    static thread_local Basis memo[6]{};
    auto& q=memo[index(body)];
    if(!q.valid||q.t!=t)q={t,positionSolar(body,t).local,true};
    return q.value;
}
inline Light atSolar(int body,double t){
    if(!enabled())return legacy();
    struct Reuse {double t;Light value;bool valid;};
    static thread_local Reuse memo[6]{};
    auto& q=memo[index(body)];
    if(!q.valid||q.t!=t)q={t,sampleSolar(body,t),true};
    return q.value;
}
inline Light at(int body,double t){return atSolar(body,solarTime(t));}
struct Clock {Light light;double t;int id;double date=0.;};
inline thread_local Clock tick{legacy(),0.,-1};
inline const Light& sun(){return tick.light;}
inline double time(){return tick.t;}
inline double solarTime(){return solarTime(time());}
inline int body(){return tick.id;}
inline void bind(int id,double t){
    if(!enabled())return;
    const double date=solarTime(t);
    if(tick.id!=id||tick.t!=t||tick.date!=date||id<0)tick={atSolar(id,date),t,id,date};
}
// A render thread can alternate cameras or enter another view while
// preparing shared lighting. Restore both the clock and its bound light.
struct SolarScope {
    SolarFrame frame;
    Clock saved;
    explicit SolarScope(SolarFrame next):frame(solarFrameNow),saved(tick){
        solarFrameNow=next;
    }
    template<class Camera> explicit SolarScope(const Camera& c):SolarScope(solarFrame(c)){}
    ~SolarScope(){solarFrameNow=frame;tick=saved;}
    SolarScope(const SolarScope&)=delete;
    SolarScope& operator=(const SolarScope&)=delete;
};
// Use at task boundaries. In particular a cache builder must not inherit
// a neighbouring command's last reference frame on the same thread.
struct Scope {
    Clock saved;
    Scope(int id,double t):saved(tick){bind(id,t);}
    ~Scope(){tick=saved;}
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
};
}
