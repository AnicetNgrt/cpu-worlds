#pragma once
#include "parts.hpp"
#include "screen-size.hpp"
#include "retirement.hpp"
#include "habitat-urban.hpp"
#include "habitat-watch.hpp"
#include "city-shore.hpp"
#include "city-canopy.hpp"
#include "retirement.hpp"
#include <array>
#include <vector>

// Unresolved lamps and windows. Integrate the same constructed parts that
// primary and secondary rays hit. An entry holds integrated energy in mÂ²
// times relative radiance. Summing children preserves total emitted power.
namespace peri::metropolis {
struct NightMap {
    struct Strength {
        float household=0,business=0,shopping=0,warm=0,cold=0;
        void add(const Strength& s,float w){
            household+=s.household*w;business+=s.business*w;shopping+=s.shopping*w;
            warm+=s.warm*w;cold+=s.cold*w;
        }
    };
    static constexpr int N=256,levels=9;
    static constexpr double extent=8192.;
    std::array<std::vector<Strength>,levels> mip;
    explicit NightMap(const City& c){
        mip[0].resize(N*N);
        for(const auto& part:c.parts){
            int material=part.skin&63;
            if((material<office||material>atrium)&&material!=skylight)continue;
            // Expected lit area on vertical bays. The quadrature is over
            // solid angle at the distant observer, not the rooftop area.
            const float area=float(8.*part.half.y*(part.half.x+part.half.z));
            const float w=.0075f*area;
            Strength s;
            if(material==lounge||material==residence)s.household=w;
            else if(material==galleria||material==waterglass)s.shopping=w;
            else s.business=w;
            put(part.mid.x,part.mid.z,s);
        }
        for(const auto& source:c.avenue.sources){
            // The luminaire points down. Only diffuse road return escapes.
            Strength s;
            if(source.power.z<source.power.x*.6f)s.warm=.024f*source.power.x;
            else s.cold=.024f*source.power.x;
            put(source.aperture.x,source.aperture.z,s);
        }
        for(int i=1;i<levels;i++){
            int n=N>>i;
            mip[i].resize(n*n);
            for(int y=0;y<2*n;y++)for(int x=0;x<2*n;x++)
                mip[i][(y>>1)*n+(x>>1)].add(mip[i-1][y*(2*n)+x],1.f);
        }
    }
    void put(double x,double y,const Strength& s){
        const int u=int(std::floor(x*(N/extent)+.5*N));
        const int v=int(std::floor(y*(N/extent)+.5*N));
        if(u>=0&&v>=0&&u<N&&v<N)mip.front()[v*N+u].add(s,1);
    }
    void sample(Strength& s,int l,double x,double y,double footprint,double w)const{
        int n=N>>l;
        double scale=std::max(l==levels-1?footprint:0.,extent/n);
        x=x/scale+.5*n-.5;y=y/scale+.5*n-.5;
        int u=int(std::floor(x)),v=int(std::floor(y));
        for(int j=v;j<=v+1;j++)for(int i=u;i<=u+1;i++){
            if(j<0||i<0||j>=n||i>=n)continue;
            s.add(mip[l][j*n+i],float((1-std::abs(i-x))*(1-std::abs(j-y))*w/(scale*scale)));
        }
    }
    std::array<double,3> evaluate(double x,double y,double footprint,const Watch& w)const{
        const double l=std::clamp(std::log2(std::max(1.,footprint*N/extent)),0.,double(levels-1));
        const int low=int(l);
        Strength s;
        sample(s,low,x,y,footprint,low+1.-l);
        if(low+1<levels)sample(s,low+1,x,y,footprint,l-low);
        double warm=s.warm*w.night+(s.household*w.homes+.63*s.shopping*w.shops)*w.twilight;
        double blue=s.cold*w.night+(s.business*w.work+.37*s.shopping*w.shops)*w.twilight;
        return {warm+.712*blue,.594*warm+.881*blue,.296*warm+blue};
    }
};
inline Pt cityZenith(int id){
    return id==0?civic::haven::up:id==1?colonies::Up:colonies::basis(geo::terrace::sites[id-2].up);
}
inline const NightMap& nightMap(int id){
    if(id==0){static const NightMap h(City::get(true,0));return h;}
    if(id==1){static const NightMap s(City::get(false,1));return s;}
    static const NightMap r(City::get(false,2));return r;
}
// Coarse radiance is reduced from the very same plans as the close view.
// No periodic mask, artificial city texture, or calendar tied to the eye.
// Keep coverage, lighting schedules and roof area as independent moments.
struct CityPower {
    float cover=0,roof=0,walk=0,home=0,work=0,service=0;
    void add(const CityPower& s,float w){
        cover+=s.cover*w;roof+=s.roof*w;walk+=s.walk*w;
        home+=s.home*w;work+=s.work*w;service+=s.service*w;
    }
};
// Retire the two legacy lift cities independently of towns, ore ports
// and the cable. The same choice governs every distance and shutter.
inline bool retiredCapital(int id){
    return (::peri::retirement::active().mask&(id==0?16u:id==2?32u:0u))!=0;
}
struct Municipal {
    static constexpr int N=1024,levels=11;
    static constexpr double extent=65536.;
    std::array<std::vector<CityPower>,levels> mip;
    void put(double x,double z,const CityPower& p){
        int u=int(std::floor(x*(N/extent)+.5*N)),v=int(std::floor(z*(N/extent)+.5*N));
        if(unsigned(u)<N&&unsigned(v)<N)mip[0][u+N*v].add(p,1.f);
    }
    void corridor(plan::Point a,plan::Point b,double width,bool bridge){
        auto v=b-a;int n=int(v.length()/16.)+1;
        double area=width*v.length()/n;
        CityPower s;
        s.walk=float(area*(bridge?.045:.0142));
        if(bridge)s.cover=float(area);
        for(int j=0;j<n;j++){
            auto p=a+v*((j+.5)/n);
            put(p.x,p.z,s);
        }
    }
    explicit Municipal(int id){
        auto& f=fabric(id);auto& network=plan::routes(id);
        mip[0].resize(N*N);
        for(auto& d:f.islands){
            int m=int(d.x/9.)+1,n=int(d.z/9.)+1;
            CityPower s;s.cover=float(4*d.x*d.z/(m*n));
            for(int j=0;j<n;j++)for(int i=0;i<m;i++){
                auto q=d.world(((2*i+1.)/m-1.)*d.x,((2*j+1.)/n-1.)*d.z);
                put(q.x,q.z,s);
            }
        }
        for(const auto& lane:f.streets)corridor(lane.a,lane.b,lane.width,false);
        for(const auto& way:network.spans)corridor(way.a.p,way.b.p,way.lane?10.24:7.76,true);
        auto occupied=[&](const Parcel& a){
            if(a.family==12){
                const auto& bank=land::foreshore(id).banks[uint32_t(a.seed)];
                auto e=plan::direction(-a.yaw);
                for(int k=1;k<bank.count;k++){
                    auto l=bank.edge[k-1],r=bank.edge[k];
                    int nz=std::max(1,int(std::ceil((r.z-l.z)/24.)));
                    for(int j=0;j<nz;j++){
                        double t=(j+.5)/nz,z=l.z+t*(r.z-l.z);
                        double start=-(l.left+t*(r.left-l.left));
                        double span=l.span()+t*(r.span()-l.span());
                        int nx=std::max(2,int(std::ceil(span/24.)));
                        CityPower solar;solar.cover=float(span*(r.z-l.z)/(nx*nz));
                        for(int i=0;i<nx;i++){
                            auto p=e*(start+span*(i+.5)/nx)+e.right()*z;
                            put(a.p.x+p.x,a.p.z+p.z,solar);
                        }
                    }
                }
                return;
            }
            CityPower s;
            s.roof=float(a.width*a.depth);
            // The four facing areas, multiplied by room occupancy and
            // average projected lit fraction in a distant pixel.
            // The close wall radiometry retains 0.075 linear luminance
            // at a normal view in the evening, and 0.0107 at 73 degrees.
            // Account for occupied room duty and occlusion by lower roofs.
            const float bay=float(.0186*a.occupancy*a.height*2.*(a.width+a.depth));
            if(a.family==1)s.home=bay;
            else if(a.family==2||a.family==3)s.service=bay;
            else if(a.family==0){s.home=.35f*bay;s.work=.45f*bay;s.service=.2f*bay;}
            else s.work=bay;
            put(a.p.x,a.p.z,s);
        };
        for(auto& q:f.lots)occupied(q);
        for(auto& q:land::foreshore(id).lots)occupied(q);
        // The circular terminal is one occupied annulus with 20 bays.
        for(int j=-9;j<=9;j++)for(int k=-9;k<=9;k++){
            double r=(j*j+k*k)*256.;
            if(r<400||r>159*159)continue;
            put(16.*j,16.*k,{256,160,1.8f,0,2.1f,4.7f});
        }
        for(int i=1;i<levels;i++){
            int n=N>>i;
            mip[i].resize(n*n);
            for(int j=0;j<2*n;j++)for(int k=0;k<2*n;k++)
                mip[i][(j/2)*n+k/2].add(mip[i-1][j*2*n+k],1);
        }
    }
    CityPower sample(double x,double z,double size)const{
        CityPower out;
        const double l=std::clamp(std::log2(std::max(1.,size*N/extent)),0.,double(levels-1));
        for(int i=int(l);i<std::min(levels,int(l)+2);i++){
            int n=N>>i;
            double scale=std::max(i==levels-1?size:0.,extent/n);
            double u=x/scale+.5*n-.5,v=z/scale+.5*n-.5;
            int a=int(std::floor(u)),b=int(std::floor(v));
            double f=(1.-std::abs(i-l))/(scale*scale);
            for(int j=b;j<=b+1;j++)for(int k=a;k<=a+1;k++)if(unsigned(j)<unsigned(n)&&unsigned(k)<unsigned(n))
                out.add(mip[i][j*n+k],float((1.-std::abs(u-k))*(1.-std::abs(v-j))*f));
        }
        return out;
    }
    static bool enabled(){
        static const bool result=[](){auto* c="1";return c&&*c=='1'&&!c[1];}();
        return result;
    }
    // Finite sources illuminate the neighbouring street. Integrate a
    // normalized mixture of 64, 256, 1024 and 4096 metre square footprints.
    // These are prefiltered sums over downward fixtures and inhabited walls.
    // There is no screen-history buffer or light in an unoccupied cell.
    static constexpr double fraction[]={.46,.32,.16,.06};
    CityPower neighborhood(double x,double z,double distance,double resolved=0.)const{
        CityPower out;
        for(int i=0;i<4;i++){
            int l=2*i,n=N>>l;
            double radius=extent/n;
            double overlap=1./(1.+distance*distance/(radius*radius));
            if(overlap<.002)continue;
            double u=x/radius+.5*n-.5,v=z/radius+.5*n-.5;
            if(u<=-1.||v<=-1.||u>=n||v>=n)continue;
            int a=int(std::floor(u)),b=int(std::floor(v));
            double f=fraction[i]*overlap*(1.-(i==0?resolved:0.))/(radius*radius);
            for(int j=b;j<=b+1;j++)for(int k=a;k<=a+1;k++)if(unsigned(j)<unsigned(n)&&unsigned(k)<unsigned(n))
                out.add(mip[l][j*n+k],float(f*(1.-std::abs(v-j))*(1.-std::abs(u-k))));
        }
        return out;
    }
    static const Municipal& get(int id){
        if(id==2){static const Municipal moon(2);return moon;}
        static const Municipal port(0);return port;
    }
    static Pt pole(int id){return {spindle::up.x*(id?-1:1),spindle::up.y*(id?-1:1),spindle::up.z*(id?-1:1)};}
};
struct Illumination {
    Watch occupation;double direct,dusk;
    // Irradiance from a district is integrated in linear RGB. In the
    // foreground, this kernel is only the diffuse return and the very
    // short column of air nearest the lamp. The emitting face itself is
    // still ray traced. At longer distances it is an area integral of the
    // same wall lengths, lit storeys and paths.
    Pt radiance(const CityPower& f,double angular=1.)const{
        auto& dial=occupation;
        double w=angular*dial.twilight*(f.home*dial.homes+.63*f.service*dial.shops)+.68*f.walk*dial.night;
        double c=angular*dial.twilight*(f.work*dial.work+.37*f.service*dial.shops)+.32*f.walk*dial.night;
        return {w+.712*c,.594*w+.881*c,.296*w+c};
    }
    void set(int id,double time){
        auto n=Municipal::pole(id);
        Camera cam{};cam.nearBody=id;cam.time=float(time);
        yard::Axes frame;frame.y=n;
        occupation.set(cam,&frame,time);
        auto sun=::ephemeris::at(id,time);
        auto cosine=[&](auto v){return std::max(0.,v.x*n.x+v.y*n.y+v.z*n.z);};
        direct=sun.mainFlux*cosine(sun.key);
        dusk=.112*sun.amberFlux*cosine(sun.amber);
    }
};
inline const conurbation::Directory& settlements(int id){
    using conurbation::Directory;
    if(id==2){static const Directory cinder(2,cityZenith(2),Municipal::pole(2));return cinder;}
    if(id==3){static const Directory vesper(3,cityZenith(3),cityZenith(3));return vesper;}
    if(id==4){static const Directory glacia(4,cityZenith(4),cityZenith(4));return glacia;}
    return conurbation::coastalDirectory();
}
inline std::array<double,3> cityLights(int id,double x,double y,double z,double footprint,double t,
        double* coverage=nullptr,double cosine=1.){
    if(id<0||id>2||!Watch::active())return {};
    const Pt up=cityZenith(id),n{x,y,z};
    if(id!=1&&Municipal::enabled()&&!retiredCapital(id)&&
       !civold_ground::cleared(id,Municipal::pole(id),32400.)){
        const Pt d=(n-Municipal::pole(id))*(id?spindle::moon:spindle::sea);
        const double cap=32256.+footprint*2.;
        if(d.dp(d)<cap*cap){
            const auto& m=Municipal::get(id);
            double e=d.x*spindle::side.x+d.z*spindle::side.z;
            double v=(d.x*spindle::pole.x+d.y*spindle::pole.y+d.z*spindle::pole.z)*(id?-1:1);
            auto power=m.sample(e,v,footprint);
            if(power.cover>0||power.roof>0||power.walk>0){
                struct Pair{conurbation::Directory::LightClock time;Illumination light;};
                static thread_local Pair phases[2];
                auto& w=phases[id==2];
                if(!w.time.matches(t)){w.light.set(id,t);w.time.set(t);}
                auto& k=w.light;
                // Surface fixtures emit toward the street while the
                // projected pane area depends on the obliquity of view.
                // Masking increases in the denser canyons at low angles.
                double angle=1.;
                if(conurbation::policy()&8){
                    double mu=std::clamp(cosine,0.,1.);
                    double side=std::sqrt(std::max(0.,1.-mu*mu));
                    double cover=std::min(1.,power.roof/(.00001+power.cover));
                    angle=(.43+1.24*side)/(1.+.68*cover*side*side/(mu+.33));
                }
                const Pt emission=k.radiance(power,angle)*k.occupation.unitPower;
                auto indirect=k.radiance(m.neighborhood(e,v,0.))*((id?.115:.268)*k.occupation.unitPower);
                double visible=std::min(1.f,power.cover);
                double shell=std::min<double>(power.roof,visible);
                if(coverage)*coverage=visible;
                double land=coverage?(.129*visible+.052*shell):0.;
                return {emission.x+indirect.x+land*(k.direct+k.dusk),
                    emission.y+indirect.y+land*(1.042*k.direct+.65*k.dusk),
                    emission.z+indirect.z+land*(1.109*k.direct+.42*k.dusk)};
            }
        }
    }
    // The municipal return above is independent of the three older ports.
    if(retirement::portsClosed()||civold_ground::cleared(id,up,8200.))return {};
    const double r=world[id].radius*1.e6;
    const Pt delta=(n-up)*r;
    const double cap=8192.+footprint*2;
    if(!(delta.dp(delta)<cap*cap))return {};
    Camera c{};
    c.nearBody=id;c.time=float(t);
    Watch w;w.set(c,nullptr,t);
    if(w.night==0&&w.twilight==0)return {};
    Pt p=id==0?colonies::coastLocal(delta):id==1?colonies::local(delta):colonies::lotLocal(id,delta);
    auto rgb=nightMap(id).evaluate(p.x,p.z,footprint,w);
    if(w.unitPower!=1.f)for(auto& channel:rgb)channel*=w.unitPower;
    return rgb;
}
IN_STREET V unresolved(int id,V n,F footprint,V c,V ray,F distance)
#ifdef PART_STREET
{
    if(id<0||id==1||id>4)return c;
    static const bool pixels=::peri::screen::by("light");if(pixels)distance=F(0);      // the ground a pixel covers decides alone
    if((conurbation::policy()&2)&&ephemeris::enabled()&&Municipal::enabled()){
        F pitch=mask(footprint,(footprint<5.e6f)&((footprint>12.f)|(distance>79000.f)));
        if(any(pitch>0.f))c=settlements(id).apply(n,ray,pitch,c,ephemeris::time(),distance);
    }
    if(id!=0&&id!=2)return c;
    const float limit=id==0?44.f:63.f;
    F far=(conurbation::policy()&8)?smooth(79000.f,122000.f,distance):F(0);
    if(!ephemeris::enabled()||!any((footprint>limit*.58f)|(far>0)))return c;
    const V delta=(n-V(cityZenith(id).f()))*(world[id].radius*1.e6f);
    if(!any(dot(delta,delta)<sq(8200.f+footprint*2))){
        if(!Municipal::enabled()||retiredCapital(id))return c;
        V offset=(n-V(Municipal::pole(id).f()))*(world[id].radius*1.e6f);
        if(!any(dot(offset,offset)<sq(32400.f+footprint*2)))return c;
    }
    V light(0);F cover=0;F cosine=absF(dot(n,ray));
    for(int lane=0;lane<int(sizeof(F)/sizeof(float));++lane){
        const double size=footprint.v[lane];
        if(!(size>0.&&size<5.e6&&(size>limit*.58||far.v[lane]>0)))continue;
        double area=0.;
        auto rgb=cityLights(id,n.x.v[lane],n.y.v[lane],n.z.v[lane],size,ephemeris::time(),&area,cosine.v[lane]);
        light.x.v[lane]=rgb[0];light.y.v[lane]=rgb[1];light.z.v[lane]=rgb[2];cover.v[lane]=float(area);
    }
    const F weight=hi(smooth(limit*.58f,limit*1.1f,footprint),far);
    return sel(((light.x>0)|(cover>0))&(weight>0),daylight::root(c*c*(1-cover*weight)+light*weight),c);
}
#else
;
#endif
inline V unresolved(int id,V n,F footprint,V c){return unresolved(id,n,footprint,c,-n,F(0));}
}
