#pragma once
#include "parts.hpp"
#include "cloud-cells.hpp"
#include <atomic>
// Airborne material in metres, relative to a double precision eye.
// Every source is attached to one site on the analytic terrain.
namespace peri::geo::loft {
using shadeworld::D;
using strata::mixHash;
using strata::sample01;
using strata::length;
using strata::smoothD;
using strata::satD;

inline float lane(F x){float v;std::memcpy(&v,&x,sizeof(v));return v;}
inline D point(Vec v){return {v.x,v.y,v.z};}
struct Source {
    uint32_t seed;
    D up,root,slope;
    double elevation,heat,strength;
    mutable double direct=-1;
    int body,tier;
    static double hot(const Frame& f,int index){
        auto sill=mineral::read(f,V(0),0,index-1,0xc17e5a59u);
        auto band=mineral::read(f,V(0),0,index,0x68ac2dbdu,.38f*sill.value);
        auto crust=mineral::read(f,V(0),0,index+1,0x1e495f7bu,.49f*band.value);
        F seal=smooth(-.41f,.476f,-crust.value+.34f*sill.value);
        float width=index==10?.058f:.039f;
        F opening=width*(.217f+1.564f*seal);
        F exposed=band.joint(.038f+.179f*crust.value,opening);
        F w=smooth(-.292f,.209f,sill.value+.281f*band.value-.381f*crust.value);
        return lane(sqrtF(exposed)*sat(.012f+1.34f*w*(.226f+.764f*seal)));
    }
    void prepare(int id,int level,uint32_t key,D normal,double r){
        body=id;tier=level;seed=key;up=normal;direct=-1;
        Frame f;f.init(id,up.x,up.y,up.z);
        elevation=f.scalarHeight*1.e6;
        root=up*(r+elevation);
        D g{0,0,0};
        for(int i=0;i<11-level;++i)g=g+point(f.layers[i].gradient);
        // The emitter is supported on the same strata as the packet.
        // Six bearing radii fit the shortest retained bed wavelength.
        if(id==4&&iceplates::enabled&&f.bedOffset==0.f){
            float radius=f.layers[10-level].wavelengthMeters*(1.f/6.f);
            g=g+point(f.sheet.contactSlope(radius));
        }
        slope=g-up*g.scalar(up);
        heat=0;strength=1;
        if(id==3){
            // The very same conductive channel fields which heat the
            // rock in the opaque surface shader anchor the hot jets.
            heat=std::max(hot(f,8),hot(f,10));
            strength=lakes::inside(up.x*r,up.y*r,up.z*r)?0.:smoothD((8910.-elevation)/1820.)*smoothD((heat-.077)/.28);
        }
        if(id==4){
            double pressure=std::abs(f.layers[7].origin);
            strength=(.422+.53*smoothD(length(slope))+.26*smoothD(pressure*8.));
        }
    }
    // Sample the fixed solar-meridian blockers at this emitter, including
    // the height above its bed. A thin plume can leave the wall's shadow.
    double illumination(double level,double pitch)const{
        if(!ephemeris::enabled())return integrate(level,pitch,0);
        auto t=shadeworld::epoch(body,0);
        double a=integrate(level,pitch,t.tick);
        if(t.fraction==0.f)return a;
        return a+t.fraction*(integrate(level,pitch,t.tick+1)-a);
    }
    IN_LOFT double integrate(double level,double pitch,int64_t tick)const
#ifdef PART_LOFT
    {
        using namespace shadeworld;
        const auto& pole=sourcePole(body,0,tick);
        const D solar=pole.direction,axisA=pole.u,axisB=pole.v;
        double c=up.scalar(solar),sinT=std::sqrt(std::max(0.,1.-c*c));
        if(c<=-.117)return 0;
        double day=smoothD((c+.117)*3.87);
        if(sinT<.07)return day;
        double r=planets[body][0]*1.e6;
        double phi=std::atan2(up.scalar(axisB),up.scalar(axisA));
        if(phi<0)phi+=tau;
        double theta=std::atan2(sinT,c);
        int bits=std::clamp(int(std::log2(tau*r/pitch)),coarseBits,fineBits);
        double scale=std::ldexp(1.,bits)/tau;
        double u=phi*scale,v=theta*scale;
        int x=int(u/edge),y=int(v/edge);
        // The entire packet sees one physical site, including both
        // neighbours of its interpolation cell. Only that quadrant and
        // its shared seam need to be ready for the first exposure.
        static const bool local=[]{
            const char* value="1";
            return value&&std::atoi(value)>0;
        }();
        float left=float(u-edge*x),top=float(v-edge*y);
        unsigned piece=local?1u<<((left>16.f)+2*(top>16.f)):15u;
        const auto* page=acquire(Address{x,y,bits,body,0,tick},piece);
        auto sample=samplePage(page,F(left),F(top),float(sinT),float(level),elevation,float(r/scale),nullptr,piece);
        double visible=lane(sample.vis);
        return day*(.097+.903*visible)+.27*lane(sample.hit);
    }
#else
    ;
#endif
};
#include "artery.hpp"
#include "melt.hpp"
struct Particle {
    Vec center,axis,flux,ambient;
    float radius,extent,depth,drift,phase,elapsed,light,lower;
    int left,right,low,high;
    float shift,metric,back,reciprocal,invArea,invBeam;
    Vec beam;
    struct VentLight {Vec origin,irradiance;float radius;};
    struct IceFacet {Vec normal,arm;float radius;};
    union {VentLight lamp{};IceFacet facet;unsigned tube;};
    void finish(){
        float aspect=radius/extent;
        shift=aspect-1.f;
        metric=aspect*aspect-1.f;
        reciprocal=1.f/radius;
        invArea=1.f/(radius*radius);
        back=axis.x*center.x+axis.y*center.y+axis.z*center.z;
        auto linear=[](Vec c){return Vec{c.x*c.x,c.y*c.y,c.z*c.z};};
        flux=linear(flux);
        ambient=linear(ambient);
        if(drift<0)return;
        V a(axis),k=key();
        V b=k+a*(dot(a,k)*shift);
        beam={lane(b.x),lane(b.y),lane(b.z)};
        invBeam=lane(1/len(b));
    }
};
struct Air {
    static constexpr int binWidth=64,binHeight=32;
    static constexpr double cells[5][5]={{},{},
        {2.838,13.43,74.59,361.69,1934.72},
        {1.381,5.51,25.44,142.58,734.8},
        {1.476,6.42,37.28,183.17,812.83}};
    Camera view{};
    uint32_t weatherVersion=0;
    // Calved ice and drifting crystals copy the dome at creation.
    // Its sun clock and pressure epoch can change without a new wind map.
    skylight::Dome::Location iceSky{};
    std::once_flag prepared;
    int width=0;
    struct Lists {
        std::vector<unsigned> offset,ids;
        struct Slice {
            const unsigned *first,*last;
            bool empty()const{return first==last;}
            auto begin()const{return first;}
            auto end()const{return last;}
        };
        bool empty()const{return ids.empty();}
        Slice operator[](int i)const{
            if(ids.empty())return {nullptr,nullptr};
            return {ids.data()+offset[i],ids.data()+offset[i+1]};
        }
        void finish(){
            unsigned head=0;
            for(auto& n:offset){head+=n;n=head;}
            ids.resize(head);
        }
    };
    Lists bins,ejecta,rubble;
    std::vector<Particle> parcels;
    unsigned vents=0;
    std::vector<beacons::Seed> sources;
    beacons::Grid grid;
    Current current;
    D eye{};
    double lens=0;
    bool same(const Camera& c,const Frame& f)const{
        if(c.nearBody==4&&(f.dome ? !iceSky.same(f.dome->site) : iceSky.id==4))return false;
        return same(c);
    }
    // Meteor, rain and valley bins use the camera and wind only.
    bool same(const Camera& c)const{
        Vec v=view.motion(),w=c.motion();
        return weatherVersion==transport::Wind::version()&&view.nearBody==c.nearBody&&view.w==c.w&&view.h==c.h&&
             view.preciseTime()==c.preciseTime()&&view.tanHalf==c.tanHalf&&v.x==w.x&&v.y==w.y&&v.z==w.z&&
             (!ephemeris::enabled()||ephemeris::solarFrame(view).date(view.preciseTime())==
                                      ephemeris::solarFrame(c).date(c.preciseTime()))&&
             !std::memcmp(view.nearEye,c.nearEye,sizeof(c.nearEye))&&
             !std::memcmp(&view.forward,&c.forward,sizeof(Vec))&&
             !std::memcmp(&view.right,&c.right,sizeof(Vec))&&!std::memcmp(&view.up,&c.up,sizeof(Vec));
    }
    void add(D center,D axis,double radius,double extent,double tau0,D tint,D glow,
             double direct,double drift,double phase,double elapsed){
        if(tau0<.000021)return;
        axis=axis.unit();extent=std::max(radius,extent);
        D forward=point(view.forward),right=point(view.right),up=point(view.up);
        double z=center.scalar(forward);
        if(z+extent<0)return;
        // Pixel cone integration increases projected area. Enlarge the
        // physical scatter width and reduce extinction by the same area.
        double blur=1.31*std::max(0.,z)/lens;
        double minor=std::sqrt(radius*radius+blur*blur),major=std::sqrt(extent*extent+blur*blur);
        tau0*=radius*extent/(minor*major);
        if(tau0<.000018)return;
        // A tangent plane through the eye bounds an ellipsoid on
        // either screen coordinate. Solving this quadratic avoids broad
        // isotropic bins for long, slanted streaks.
        double disk=minor*minor,delta=major*major-disk;
        double dz=forward.scalar(axis);
        double A=z*z-(disk+delta*dz*dz);
        int x0=0,x1=view.w,y0=0,y1=view.h;
        if(z>0&&A>0){
            auto cover=[&](D a,int count,int& low,int& high){
                double spread=axis.scalar(a),coordinate=center.scalar(a);
                double B=z*coordinate-delta*spread*dz;
                double C=coordinate*coordinate-(disk+delta*spread*spread);
                double extent=lens*std::sqrt(std::max(0.,B*B-A*C))/A+2.;
                double projected=.5*count+lens*B/A;
                if(projected+extent<0||projected-extent>count)return false;
                low=int(std::max(0.,projected-extent));
                high=int(std::min(double(count),projected+extent+1.));
                return true;
            };
            if(!cover(right,view.w,x0,x1)||!cover(up*(-1.),view.h,y0,y1))return;
        }else{
            // The ellipsoid straddles the camera plane. Its projected
            // conic is unbounded, often entirely outside the viewport.
            // Test the side planes against the exact support function.
            auto outside=[&](D v,int pixels){
                double k=(pixels*.5+3.)/lens;
                double x=center.scalar(v),d=axis.scalar(v);
                double baseline=disk*(1+k*k);
                double l=x-z*k,r=-x-z*k,dl=d-k*dz,dr=-d-k*dz;
                return (l>0&&l*l>baseline+delta*dl*dl)||(r>0&&r*r>baseline+delta*dr*dr);
            };
            if(outside(right,view.w)||outside(up,view.h))return;
        }
        parcels.push_back({center.single(),axis.single(),tint.single(),glow.single(),
             float(minor),float(major),float(tau0),float(drift),float(phase),float(elapsed),float(direct),float(length(center)-major)-.251f,
             x0,x1,y0,y1});
        parcels.back().finish();
    }
    // Count each packet list once. A reverse scatter fills the exact
    // storage and restores the original launch order for every sum.
    void partition(){
        size_t end=width*((view.h+binHeight-1)/binHeight)+1;
        bins.offset.resize(end);ejecta.offset.resize(end);
        if(view.nearBody==4||view.nearBody==2)rubble.offset.resize(end);
        auto visit=[&](const Particle& p,auto emit){
            auto& target=p.drift< -2.5f?rubble:p.drift<0?ejecta:bins;
            int first=std::max(0,p.left-15)/binWidth;
            for(int y=p.low/binHeight;y*binHeight<p.high;++y)
                for(int x=first;x*binWidth<p.right;++x)
                    emit(target,y*width+x);
        };
        for(auto& p:parcels)visit(p,[](Lists& t,int i){++t.offset[i];});
        bins.finish();ejecta.finish();rubble.finish();
        for(unsigned j=unsigned(parcels.size());j>0;--j)
            visit(parcels[j-1],[&](Lists& t,int i){t.ids[--t.offset[i]]=j-1;});
    }
    // Only the shutter is observer-relative. Positions, launch energy
    // and illumination stay in the local planetary frame. Shorten the
    // exposure smoothly during a fast flyby to bound the angular smear.
    D apparent(D p,D velocity,double interval)const{
        D relative=velocity-point(view.motion());
        double limit=.14+.04*length(p);
        double ratio=interval/limit;
        return relative*(1./std::sqrt(1.+relative.scalar(relative)*ratio*ratio));
    }
    void grain(D p,D v,double radius,double mass,D albedo,D emission,double sun){
        D velocity=apparent(p,v,view.nearBody==3?1./30.:1./120.);
        double exposure=.00006944;
        if(view.nearBody==3){
            // Preserve the second moment of a luminous path. A uniform
            // shutter adds v^2 dt^2/12 to the projected variance. Our
            // compact (1-r^2)^2 kernel has variance radius^2/9.
            double angular=length(p.cross(velocity))/(.0001+p.scalar(p));
            double dt=(1.+smoothD((angular-.47)*.204))/60.;
            exposure=.75*dt*dt;
        }
        double streak=std::sqrt(radius*radius+velocity.scalar(velocity)*exposure);
        double original=std::sqrt(radius*radius+v.scalar(v)*.000009);
        add(p,velocity,radius,streak,mass*original/streak,albedo,emission,sun,0,0,0);
    }
#include "pellet.hpp"
#include "impact.hpp"
#include "breccia.hpp"
    // Entrained incandescent fines radiate as small opaque spheres.
    // Divide Stefan-Boltzmann loss by mass times specific heat, then
    // integrate dT/dt = -3 epsilon sigma T^4/(rho cp radius). Ignore
    // back radiation and phase change during the luminous interval.
    static D sparks(double heat,double age,double cell,double size){
        constexpr double sigma=5.670374419e-8,epsilon=.95,rho=2700.,cp=1225.;
        double r=155e-6*(.82+.36*size)*std::min(5.,std::pow(cell/5.51,.313));
        double t=1278.+124.*heat;
        double cooling=9.*epsilon*sigma*t*t*t/(rho*cp*r);
        double inverse=1423.*std::cbrt(1.+cooling*age)/t-1.;
        D visible{std::exp(-7.77759*inverse),.4158706*std::exp(-9.02756*inverse),.1144001*std::exp(-10.75624*inverse)};
        return visible*(3.13*heat*heat)+D{.092,.062,.047}*(.47+.93*heat);
    }
#include "spouts.hpp"
    // The drift and calving kernels sample one physical solar ray per
    // release, even when the spray splits into many distinct parcels.
    struct DriftRay {
        Source launch;
        double cell;
        size_t first,last;
        bool plume=false;
        double sky=0;
    };
    struct DriftValue {
        std::once_flag ready;
        double light;
    };
    std::vector<DriftRay> rays;
    std::vector<double> rise;
    std::vector<unsigned> membership;
    std::unique_ptr<DriftValue[]> exposure;
    static int driftMode(){
        static const int enabled=[]{
            const char* text="3";
            int mode=text?std::atoi(text):0;
            return mode>=1&&mode<=3?mode:0;
        }();
        return enabled;
    }
    double driftLight(const Source& site,double cell)const{
        if(site.direct<0||ephemeris::enabled())site.direct=site.illumination(.079*cell,.063*cell);
        return site.direct*snow.direct;
    }
    float exposureOf(unsigned i)const{
        if(!exposure||!membership[i])return parcels[i].light;
        unsigned group=membership[i]-1;
        auto& value=exposure[group];
        const auto& q=rays[group];
        std::call_once(value.ready,[&]{
            ephemeris::Scope scope(4,view.preciseTime());
            value.light=q.plume?q.launch.illumination(.097*q.cell,.073*q.cell)
                               :q.launch.illumination(.079*q.cell,.063*q.cell)*snow.direct;
        });
        if(!q.plume)return float(value.light);
        // Keep the original double interpolation, the float conversion
        // and finally the attenuation from the complete caster list.
        double direct=value.light,t=rise[i-waterStart];
        float emitted=float(t<0.?direct:direct+(q.sky-direct)*t);
        return emitted*parcels[i].light;
    }
#include "spindrift.hpp"
#include "flurry.hpp"
#include "calving.hpp"
#include "fissures.hpp"
    // Linear drag and buoyancy over the heated channels of Vesper.
    void loft(const Source& s,D origin,double cell,double fade){
        double scale=cell;
        D up=s.up;
        const auto air=transport::Wind::read(s.body,up,s.slope,cell,view.preciseTime());
        double ambient=length(air.speed);
        D flow=air.speed.unit();
        D side=up.cross(flow);
        // Launch intervals stay fixed in world seconds. Wind modifies
        // the trajectory after launch, preserving emitter identities.
        double speed=std::min(21.,(2.83+2.29*std::sqrt(cell))*(.74+.45*sample01(s.seed+6)));
        double life=1.168*cell/speed;
        double phase=sample01(s.seed+9);
        double gust=.5+.46*std::sin((view.preciseTime()/(life+3.1)+phase)*4.27+4.18*s.up.y);
        double charge=.84+.27*air.moisture+.187*std::min(1.,ambient/7.);
        double strength=s.strength*fade*(.409+.844*gust)*charge;
        if(strength<.00014)return;
        // The clear-sky solar chart on this vent does not depend on
        // camera or age. The same source lives in a thread-local slot.
        if(s.direct<0||ephemeris::enabled())s.direct=s.illumination(cell*(.31),cell*.091);
        double light=s.direct;
        current.flow(view,lens,s,cell,origin,fade,ambient,air.moisture,light,grid.heat);
        double lift=cell/life;
        double gravity=11.35;
        D albedo=D{.337,.212,.133};
        double day=smoothD((s.up.scalar(shadeworld::solar)+.126)*4.2);
        ++vents;
        constexpr int packets=5;
        double epoch=view.preciseTime()*packets/life+phase*93.1;
        double part=epoch-std::floor(epoch);
        size_t start=parcels.size();
        beacons::Fountain jet(origin);
        {
            // The luminous surface follows the same gust and gas supply.
            // A basalt jet radiates close to the visible Wien tail.
            double kelvin=1158.+239.*s.heat;
            double temp=1423./kelvin-1.;
            double radius=cell*(.027+.043*s.heat);
            D tint{std::exp(-7.77759*temp),.4158706*std::exp(-9.02756*temp),.1144001*std::exp(-10.75624*temp)};
            jet.add(origin+up*(.96*radius),radius,tint*3.13,strength);
            spout(s,origin,cell,fade,air,day,jet);
        }
        for(int i=0;i<packets;++i){
            unsigned seed=s.seed+uint32_t(int64_t(std::floor(epoch))-i)*0xd6e8feb9u;
            auto random=[&](unsigned q){return sample01(seed+q);};
            double t=(i+part)/packets,time=t*life;
            double opacity=strength*smoothD(t*7.26)*smoothD((1.-t)*2.21);
            double relax=life*(.276+.21*random(1));
            double inertia=-relax*std::expm1(-time/relax);
            double drift=time-inertia;
            double airflow=std::min(speed*1.188,.148*speed+.826*ambient);
            double breeze=airflow*(.72+.382*random(2));
            double fall=-(.534+.471*s.heat)*lift;
            double launch=1.291*lift*(.653+.537*random(3));
            fall-=std::clamp(.441*air.vertical,-.136*lift,.141*lift);
            double vertical=launch*inertia-fall*drift;
            double lateral=lift*(random(4)-.5)*.618*inertia;
            D center=origin+flow*(breeze*(drift+.21*inertia))+up*vertical+side*lateral;
            D heading=flow*breeze+up*(-fall);
            D initial=flow*(.21*breeze)+up*launch+side*(lift*(random(4)-.5)*.618);
            D axis=initial+(heading-initial)*(inertia/relax);
            double radius=scale*(.045+.114*t)*(.829+.387*random(6));
            D glow=sparks(s.heat,time,cell,random(27));
            jet.add(center,radius,glow,.37*opacity*(1-.62*t));
            add(center,axis,radius,radius*2.273,
                opacity*.49*(1-.62*t),albedo,glow,light,
                1.181,random(12),t);
            if(cell>57)continue;
            for(int j=0;j<4;++j){
                unsigned h=seed+(j+1)*197u;
                double jitter=sample01(h);
                double launch=1.721*lift*(.44+1.481*sample01(h+1));
                double across=(sample01(h+2)-.5)*.938*lift;
                double fall=std::min(gravity*relax,1.39*lift);
                D impulse=flow*(.317*speed)+up*launch+side*across;
                D terminal=flow*breeze-up*fall;
                D position=origin+impulse*inertia+terminal*drift;
                D velocity=impulse+(terminal-impulse)*(inertia/relax);
                double size=scale*(.0021+.0044*jitter);
                D emission=D{2.068,.94,.331}*(.761+s.heat)*std::exp(-t*(1.21+1.47*jitter));
                sources.push_back({h,position,size,
                    D{emission.x*emission.x,emission.y*emission.y,emission.z*emission.z}*(opacity*.721)});
                grain(position,velocity,size,opacity*2.18,albedo,emission,light);
            }
        }
        {
            size_t index=sources.size();
            jet.submit(sources,s.seed,cell*.102);
            if(sources.size()!=index){
                const auto& seed=sources.back();
                for(size_t j=start;j<parcels.size();++j){
                    auto& p=parcels[j];
                    if(p.drift<=0)continue;
                    p.lamp={seed.pos.single(),seed.radiance.single(),float(seed.radius)};
                }
            }
        }
    }
    // Every strip visits the same projected cells, taking every
    // nth column of that walk. Publish the exact sequence once per
    // scale. A strip keeps the same columns and launch order as before.
    struct Column {int axis,i,j,side;};
    struct Survey {
        std::once_flag ready;
        std::vector<Column> columns;
        const std::vector<Column>& get(const Camera& view,double r,double cell){
            std::call_once(ready,[&]{
                D eye=D{view.nearEye[0],view.nearEye[1],view.nearEye[2]}*1.e6;
                std::vector<Column> found;
                cloudcells::walk(view,eye,r,cell,3.77*cell,17800.,[&](int axis,int i,int j,double side){
                    found.push_back({axis,i,j,int(side)});
                });
                columns.swap(found);
            });
            return columns;
        }
    };
    Survey survey[5];
    // Intersect the whole radial line of a potential emitter with
    // the distance taper, before resolving its exact terrain height.
    // The launch planes are linear along that interval. Reject only
    // when both ends fail the same plane, allowing a centimetre of
    // slack on each boundary for rounding in metre coordinates.
    bool inReach(D normal,double cell,double bound)const{
        constexpr double guard=.01;
        const double norm2=normal.scalar(normal);
        const double h=eye.scalar(normal)/norm2;
        const D nearest=normal*h-eye;
        const double limit=cloudcells::far(view,cell)+guard;
        const double rest=limit*limit-nearest.scalar(nearest);
        if(rest<0.)return false;
        const double half=std::sqrt(rest/norm2)+guard;
        const D a=normal*(h-half)-eye,b=normal*(h+half)-eye;
        const double za=point(view.forward).scalar(a),zb=point(view.forward).scalar(b);
        bound+=guard;
        if(std::max(za,zb)< -bound)return false;
        auto visible=[&](D axis,auto slope){
            double x=axis.scalar(a),y=axis.scalar(b);
            double u=za*slope+bound*(1+slope),v=zb*slope+bound*(1+slope);
            return !((x>u&&y>v)||(-x>u&&-y>v));
        };
        return visible(point(view.up),view.tanHalf)&&
               visible(point(view.right),view.tanHalf*double(view.w)/view.h);
    }
    void emit(int level,double r,int begin=-10,int end=10,int row=0,int rows=1,const std::vector<Column>* visible=nullptr){
        const int id=view.nearBody;
        double cell=cells[id][level];
        D unit=eye.unit();
        D ground=unit*r;
        double p[3]={ground.x,ground.y,ground.z};
        int axis=std::abs(p[0])>std::abs(p[1])?0:1;
        if(std::abs(p[2])>std::abs(p[axis]))axis=2;
        int a=(axis+1)%3,b=(axis+2)%3;
        int first=int(std::floor(p[a]/cell)),second=int(std::floor(p[b]/cell));
        // A camera's window only bounds enumeration. Its inside edge lies
        // beyond the support of every emitting cell's distance taper.
        constexpr int reach=10;
        const auto column=[&](int axis,int a,int b,int i,int j,double side,bool seen){
            double u=(i+.5)*cell,w=(j+.5)*cell;
            double z=std::copysign(std::sqrt(std::max(0.,r*r-u*u-w*w)),side);
            int k=int(std::floor(z/cell));
            for(int h=k-2;h<=k+2;++h){
                int grid[3];grid[axis]=h;grid[a]=i;grid[b]=j;
                unsigned seed=unsigned(grid[0])*pitchX+unsigned(grid[1])*pitchY+
                    unsigned(grid[2])*pitchZ+unsigned(3+17*level+id*173)*0xabbc5911u;
                if(sample01(seed)>(id==2?.751:id==3?.94:.431))continue;
                // Most potential sites on Cinder are between impacts.
                // Discard those epochs before touching terrain pages.
                Strike strike;
                if(id==2){
                    if(!strike.advance(seed,view.preciseTime(),cell))continue;
                    seed=strike.key;
                }
                auto location=[&](int c){return (grid[c]+.128+.744*sample01(seed+1+c))*cell;};
                D raw{location(0),location(1),location(2)};
                double l=length(raw);
                if(std::abs(l-r)>.343*cell)continue;
                D normal=raw*(1./l);
                if(seen?cloudcells::face(raw)!=axis:length(normal*r-ground)>8.64*cell)continue;
                double bound=cell*(id==2?2.94:id==3?3.77:2.949);
                struct Cache {D at;Source data;};
                struct Pair {
                    Cache sites[2];
                    unsigned recent;
                    Cache& fetch(unsigned seed) {
                        auto slot=recent;
                        if(sites[slot].data.seed!=seed)slot^=1;
                        recent=slot;
                        return sites[slot];
                    }
                };
                // Most workers do not enter a particulate volume. Keep
                // the large site table outside their static TLS block.
                thread_local auto memo=std::make_unique<Pair[]>(4096);
                auto& slot=memo[mixHash(seed)&4095].fetch(seed);
                if(slot.data.body!=id||slot.data.tier!=level||
                     slot.at.x!=raw.x||slot.at.y!=raw.y||slot.at.z!=raw.z){
                    if(seen&&!inReach(normal,cell,bound))continue;
                    slot.at=raw;
                    slot.data.prepare(id,level,seed,normal,r);
                }
                const Source& s=slot.data;
                if(s.strength<=0)continue;
                D origin=s.root-eye;
                double fade=seen?cloudcells::fade(view,cell,length(origin)):smoothD((8.37-length(origin)/cell)*.344);
                if(fade<=0)continue;
                // Include lateral transport and the largest support.
                double d=point(view.forward).scalar(origin);
                if(d < -bound)continue;
                if(std::abs(point(view.up).scalar(origin))>d*view.tanHalf+bound*(1+view.tanHalf))continue;
                double half=view.tanHalf*double(view.w)/view.h;
                if(std::abs(point(view.right).scalar(origin))>d*half+bound*(1+half))continue;
                if(id==2)eject(s,origin,cell,fade,strike);
                else if(id==4){
                    size_t first=parcels.size();
                    spindrift(s,origin,cell,fade);
                    icefall(s,origin,cell,fade);
                    if(first!=parcels.size()&&driftMode()){
                        if(driftMode()>=2)rays.push_back({s,cell,first,parcels.size()});
                        else{
                            float light=float(driftLight(s,cell));
                            for(size_t u=first;u<parcels.size();++u)parcels[u].light=light;
                        }
                    }
                }
                else loft(s,origin,cell,fade);
            }
        };
        if(visible){
            for(size_t n=row;n<visible->size();n+=rows){
                const auto& c=(*visible)[n];
                column(c.axis,(c.axis+1)%3,(c.axis+2)%3,c.i,c.j,c.side,true);
            }
        }else if(cloudcells::on()){
            int n=0;cloudcells::walk(view,eye,r,cell,3.77*cell,17800.,[&](int x,int i,int j,double side){if(n++%rows==row)column(x,(x+1)%3,(x+2)%3,i,j,side,true);});
        }else for(int j=second+begin;j<=second+end;++j)
        for(int i=first-reach;i<=first+reach;++i)column(axis,a,b,i,j,p[axis],false);
    }
    // Each thermal tier is independent until its bins are assembled.
    // Tile workers join unclaimed source ranges on demand. No extra
    // threads, queue, frame barrier or dependence on the OpenMP width.
    // The results are always concatenated in physical source order.
    static constexpr int thermalJobs=10;
    static int ejectaRows(){
        static const int size=[]{
            const char* p=std::getenv("PERI_LUNAR_ROWS");
            int n=p?std::atoi(p):21;
            return n==2||n==3||n==7||n==21?n:0;
        }();
        return size;
    }
    static int driftRows(){
        static const int size=[]{
            const char* p="21";
            int n=p?std::atoi(p):0;
            return n==2||n==3||n==7||n==21?n:0;
        }();
        return size;
    }
    std::once_flag snowLight,storm;
    static constexpr int limitJobs=5*21;
    static int laneOf(int i,int strips){
        // Alternating rows centred on the camera. Sweep each of
        // the five spatial scales before advancing to the next row.
        int rank=i/5;
        int offset=(rank&1)?-(rank+1)/2:rank/2;
        return (i%5)*strips+strips/2+offset;
    }
    std::once_flag ready[limitJobs];
    std::unique_ptr<Air> slice[limitJobs];
    std::atomic<int> next{0};
    std::atomic<bool> complete{false};
    void configure(){
        lens=.5*view.h/view.tanHalf;
        eye=D{view.nearEye[0],view.nearEye[1],view.nearEye[2]}*1.e6;
        width=(view.w+binWidth-1)/binWidth;
    }
    void assist(){
        if(complete.load(std::memory_order_acquire))return;
        const bool crater=view.nearBody==2;
        const bool ice=view.nearBody==4;
        const int strips=crater?ejectaRows():ice?driftRows():2;
        // Precipitation and fissures jointly own the leading particles,
        // marks and cast shadows. A separate range of rows owns each
        // subsequent group of drifting snow and calving ice.
        auto fronts=[this]{
            std::call_once(storm,[this]{
                snowfall();
                if(glaciology::valid())curtains(planets[4][0]*1.e6);
            });
        };
        const int jobs=strips*5;
        auto work=[&](int i){
            std::call_once(ready[i],[&]{
                int k=i/strips,row=i%strips;
                int id=view.nearBody;
                double r=planets[id][0]*1.e6;
                const auto* visible=cloudcells::on()?&survey[k].get(view,r,cells[id][k]):nullptr;
                if(visible&&size_t(row)>=visible->size())return;
                auto& piece=slice[i];
                piece=std::make_unique<Air>();
                piece->view=view;
                piece->configure();
                if(!visible&&length(piece->eye)>r+17800+8.38*cells[id][k])return;
                if(ice)piece->snow=snow;
                if(!crater)piece->parcels.reserve(420);
                piece->emit(k,r,-10+row*21/strips,-11+(row+1)*21/strips,row,strips,visible);
            });
        };
        for(;;){
            int i=next.fetch_add(1,std::memory_order_relaxed);
            if(ice){
                if(i==0){fronts();continue;}
                --i;
            }
            if(i>=jobs)break;
            work(laneOf(i,strips));
        }
        // Every call_once that may still be running has a unique owner.
        for(int i=0;i<jobs;i++)work(i);
        if(ice)fronts();
        std::call_once(prepared,[this,jobs,crater,ice]{
            // All strips have joined. Empty strips allocated no Air.
            for(auto& level:survey)std::vector<Column>().swap(level.columns);
            if(!ice)configure();
            size_t particles=parcels.size(),lights=0,faces=0,sections=0,heat=0;
            size_t sheets=0,casts=0,scars=0;
            for(int i=0;i<jobs;++i){
                auto& q=slice[i];
                if(!q)continue;
                particles+=q->parcels.size();lights+=q->sources.size();
                sheets+=q->ejectaField.size();
                casts+=q->grid.ejecta.shadows.size();scars+=q->grid.ejecta.scars.size();
                faces+=q->current.faces.size();sections+=q->current.sections.size();
                heat+=q->grid.heat.list.size();
            }
            parcels.reserve(particles);sources.reserve(lights);
            if(crater&&deferSun())projectedSuns.reserve(particles);
            current.faces.reserve(faces);current.sections.reserve(sections);
            grid.heat.list.reserve(heat);
            auto add=[](auto& out,const auto& part){
                out.insert(out.end(),part.begin(),part.end());
            };
            ejectaField.reserve(sheets);
            grid.ejecta.shadows.reserve(casts);grid.ejecta.scars.reserve(scars);
            for(int i=0;i<jobs;++i){
                auto& q=slice[i];
                if(!q)continue;
                if(crater){
                    // Translate only the active excavation-sheet handles.
                    // Bright grains and compact solid fragments use other
                    // members of the union. Retain the launch order.
                    unsigned base=unsigned(ejectaField.size());
                    if(base)for(auto& part:q->parcels)if(part.drift== -2.f)part.tube+=base;
                    for(auto& ray:q->projectedSuns)ray.index+=parcels.size();
                    add(projectedSuns,q->projectedSuns);
                    add(ejectaField,q->ejectaField);
                    add(grid.ejecta.shadows,q->grid.ejecta.shadows);
                    add(grid.ejecta.scars,q->grid.ejecta.scars);
                }
                if(ice){
                    falls+=q->falls;
                    for(auto ray:q->rays){
                        ray.first+=parcels.size();ray.last+=parcels.size();
                        rays.push_back(ray);
                    }
                }
                vents+=q->vents;
                add(parcels,q->parcels);add(sources,q->sources);
                add(grid.heat.list,q->grid.heat.list);
                int start=int(current.sections.size());
                for(auto& d:q->current.sections)d.group+=start;
                add(current.sections,q->current.sections);
                for(auto& f:q->current.faces){
                    f.index+=start;
                    current.faces.push_back(f);
                }
                q.reset();
            }
            finalize();
            complete.store(true,std::memory_order_release);
        });
    }
    void init(const Frame& f){
        const int id=view.nearBody;
        if(id==4){
            snow.init(f);
            if(f.dome)overcast=*f.dome;
        }
        const double r=planets[id][0]*1.e6;
        configure();
        parcels.reserve(id==3?2560:id==4?2875:896);
        if(id==4){
            snowfall();
            if(glaciology::valid())curtains(r);
        }
        for(int k=0;k<5;++k){
            if(!cloudcells::on()&&length(eye)>r+17800+8.38*cells[id][k])continue;
            emit(k,r);
        }
        finalize();
    }
    void finalize(){
        const int id=view.nearBody;
        partition();
        if(id==3){
            current.partition(view);
            if(auto e=igneous::Eruptions::get(view))
                sources.insert(sources.end(),e->sources.begin(),e->sources.end());
        }
        if(!rays.empty()){
            exposure=std::make_unique<DriftValue[]>(rays.size());
            membership.resize(parcels.size());
            for(unsigned i=0;i<rays.size();++i)
                std::fill(membership.begin()+rays[i].first,membership.begin()+rays[i].last,i+1);
        }
        if(!projectedSuns.empty()){
            resolved=std::make_unique<Signal[]>(parcels.size());
            for(auto& ray:projectedSuns)resolved[ray.index].ray=&ray;
        }
        if(id==2||id==3)grid.prepare(view,sources);
    }
    IN_LOFT static std::shared_ptr<const Air> get(const Camera& c,const Frame& f)
#ifdef PART_LOFT
    {
        if(c.nearBody<2||c.nearBody>4)return nullptr;
        bool sheet=c.nearBody==4&&glaciology::valid();
        if(!cloudcells::on()&&f.altitude>17800.f+(c.nearBody==3?4.*wavelength[2]:sheet?5.*wavelength[4]:8.38*cells[c.nearBody][4]))return nullptr;
        struct Slot {std::shared_ptr<Air> p;uint64_t used=0;};
        static Slot slots[8];
        static std::mutex guard;
        static uint64_t clock=0;
        std::shared_ptr<Air> item;
        {
            std::lock_guard<std::mutex> hold(guard);
            Slot* next=slots;
            for(auto& slot:slots){
                if(slot.p&&slot.p->same(c,f)){next=&slot;break;}
                if(slot.used<next->used)next=&slot;
            }
            if(!next->p||!next->p->same(c,f)){
                next->p=std::make_shared<Air>();
                next->p->view=c;
                next->p->weatherVersion=transport::Wind::version();
                if(c.nearBody==4&&f.dome)next->p->iceSky=f.dome->site;
            }
            next->used=++clock;
            item=next->p;
        }
        if(c.nearBody==3||(c.nearBody==2&&ejectaRows()))item->assist();
        else if(c.nearBody==4&&driftRows()){
            std::call_once(item->snowLight,[&]{
                item->snow.init(f);
                if(f.dome)item->overcast=*f.dome;
                item->configure();
            });
            item->assist();
        }else std::call_once(item->prepared,[&]{item->init(f);});
        return item;
    }
#else
    ;
#endif
    // Normalized integral of (1-x^2)^2 between arbitrary depth bounds.
    static inline F cumulative(F a){
        F x=hi(-1,lo(1,a)),q=x*x;
        return x*(.9375f+q*(-.625f+.1875f*q));
    }
    static inline F phase(F cosine,float g){
        F q=hi(.00001f,1+g*g-2*g*cosine);
        return (1-g*g)/(q*sqrtF(q));
    }
    inline void draw(int x,int y,V d,F widthPixel,V& color,F depth)const{
        F blocker=depth*1.e6f;
        F maskIce=0;
        if(!rubble.empty()){
            F z=depth;
            maskIce=view.nearBody==2?breccia(x,y,d,widthPixel,color,z):shards(x,y,d,widthPixel,color,z);
            blocker=sel(maskIce>0,z,blocker);
        }
        cloud(x,y,d,widthPixel,color,depth,blocker,maskIce);
        if(view.nearBody==2&&!ejecta.empty())fallout(x,y,d,widthPixel,color,depth,blocker,maskIce);
        if(view.nearBody==4)snowflakes(x,y,d,widthPixel,color,depth,blocker,maskIce);
    }
    IN_LOFT void cloud(int x,int y,V d,F widthPixel,V& color,F depth,F blocker,F ice)const
#ifdef PART_LOFT
    {
        const auto& group=bins[(y/binHeight)*width+x/binWidth];
        if(group.empty())return;
        V incoming(0);
        F extinction=0;
        V sun=key();
        F mu=dot(d,sun);
        float forward=view.nearBody==4?.671f:view.nearBody==3?.518f:.211f;
        F response=.769f*phase(mu,forward)+.231f*phase(mu,-.273f);
        F far=depth*1.e6f;
        for(unsigned id:group){
            const auto& parcel=parcels[id];
            if(x>=parcel.right||x+int(sizeof(F)/4)<=parcel.left||y<parcel.low||y>=parcel.high)continue;
            if(!any(far>parcel.lower))continue;
            V p(parcel.center),axis(parcel.axis);
            float r=parcel.radius,a=parcel.extent;
            float metric=parcel.metric;
            F along=dot(axis,d);
            F inv=1.f/(1.f+metric*sq(along));
            F center=(dot(d,p)+metric*along*parcel.back)*inv;
            auto visible=(center> -a)&(center<far+a);
            if(!any(visible))continue;
            V q=d*center-p;
            F support=mask(sat(1.f-(dot(q,q)+metric*sq(dot(axis,q)))*parcel.invArea),visible);
            if(!any(support>0))continue;
            F half=r*sqrtF(hi(.0000001f,support*inv));
            F front=-1,back=1;
            F mass=parcel.depth*sq(support)*(half*parcel.reciprocal);
            if(any((center<half)|(far-center<half))){
                front=hi(-1,lo(1,-center/half));
                back=hi(-1,lo(1,(far-center)/half));
                mass=mass*hi(0,cumulative(back)-cumulative(front));
            }
            if(any(ice>0)){
                F stop=hi(front,lo(back,(blocker-center)/half));
                F full=hi(.0000001f,cumulative(back)-cumulative(front));
                F keep=sat((cumulative(stop)-cumulative(front))/full);
                mass=mass*(1-ice*(1-keep));
            }
            if(!any(mass>0))continue;
            const float transfer=exposureOf(id);
            F sunlight=transfer;
            bool water=id>=waterStart&&id<waterEnd;
            V diffuse(parcel.ambient);
            if(parcel.drift>0){
                F position=.5f*(back+front);
                if(water)position=interaction(front,back,mass);
                V site=water?q+d*(half*position):q+d*(half*.5f*(back+front));
                V local=(site+axis*(dot(site,axis)*parcel.shift))*parcel.reciprocal;
                V random(parcel.phase*9.711f,parcel.phase*4.27f,parcel.elapsed*.87f);
                V drift=local*1.631f+random;
                F cone=widthPixel*hi(0.f,center)*parcel.reciprocal;
                F swirl=noise(drift)*smooth(.91f,.41f,cone);
                if(any(cone<.241f))swirl=swirl+.491f*noise(drift*3.017f)*smooth(.241f,.071f,cone);
                if(water){
                    // Two finer eddy scales follow the transport
                    // phase. The compact support and projected-energy
                    // filter prevent a distant hot pixel from appearing.
                    if(any(cone<.103f))swirl=swirl+.313f*noise(drift*8.109f)*smooth(.103f,.026f,cone);
                    if(any(cone<.037f))swirl=swirl+.178f*noise(drift*21.317f)*smooth(.037f,.013f,cone);
                    F porosity=sat(.528f+.943f*parcel.drift*swirl);
                    F coverage=porosity*porosity*(3.f-2.f*porosity);
                    F amount=mass*(.041f+1.817f*coverage);
                    // The parcels represent many unresolved clumps. A
                    // Poisson count with mean N has optical thickness
                    // N*(1-exp(-T/N)), continuous to the thin limit.
                    F count=(1.68f+5.73f*coverage)*sqrtF(support);
                    mass=count*(1.f-iceflow::extinction(amount/hi(.0001f,count)));
                    V normal=local+axis*(dot(local,axis)*parcel.shift);
                    normal=normal*(1.f/sqrtF(.047f+dot(normal,normal)));
                    F bright=sat(.344f+.656f*dot(normal,key())+.216f*swirl);
                    F cover=amount/(1.f+amount);
                    F aperture=sat(.5f+.5f*dot(normal,V(overcast.zenith)));
                    V reflected=overcast.ambient(normal)*(.8f+.24f*coverage);
                    V escape=diffuse*(.183f+.44f*aperture)+reflected*.477f;
                    V indirect=V(.755f,.846f,.967f)*(.451f*transfer*bright);
                    diffuse=mix(diffuse,escape+indirect,cover);
                }else mass=mass*hi(.171f,1+1.317f*parcel.drift*swirl);
                // Optical depth from the illuminated side up to the
                // chord midpoint. The Sun obeys the same ellipsoid.
                V beam(parcel.beam);
                F invLen=parcel.invBeam;
                F u=dot(local,beam)*invLen;
                F voids=hi(.0000001f,1-dot(local,local)+sq(u));
                F chord=sqrtF(voids);
                F shadow=parcel.depth*sq(voids)*chord*invLen*(.5f-cumulative(u/chord));
                sunlight=sunlight*iceflow::extinction(shadow);
            }
            V source=V(parcel.flux)*(.814f*response*sunlight)+diffuse;
            if(id>=waterStart&&id<waterEnd){
                // Use the pre-exposure shoulder on the physical source,
                // leaving the background untouched at the plume edge.
                F peak=maxComp(source);
                F excess=hi(0.f,peak-.528f);
                F gain=(peak-excess+excess/(1.f+2.208f*excess))/hi(.000001f,peak);
                source=source*gain;
            }
            if(parcel.lamp.radius>0){
                // Local incident radiance subtends a finite spherical
                // cap at the optical centroid of this visible segment.
                // Integrate an azimuthally symmetric phase lobe over its
                // solid angle using the mean cosine of the source cone.
                F radius=parcel.lamp.radius;
                V q=V(parcel.lamp.origin)-d*(center+half*(.5f*(back+front)));
                F distance2=dot(q,q);
                F area=sq(radius)/(sq(radius)+distance2+.127f*r*r);
                F aperture=1-sqrtF(sat(1-area));
                F mu=dot(q,d)/sqrtF(hi(1.e-12f,distance2+sq(radius)*.137f));
                F phaseAnisotropy=.518f*(1-.5f*aperture);
                F q2=1+sq(phaseAnisotropy)-2*phaseAnisotropy*mu;
                F fraction=.5f*aperture*(1-sq(phaseAnisotropy))/(q2*sqrtF(q2));
                source=source+V(parcel.lamp.irradiance)*V(parcel.flux)*fraction;
            }
            extinction=extinction+mass;
            incoming=incoming+source*mass;
        }
        if(!any(extinction>0))return;
        // Order-independent extinction-weighted mean source. The floor,
        // primary outcrops and other ships have already clipped each ray.
        F tr=iceflow::extinction(extinction);
        V display=iceflow::display(iceflow::linear(color)*tr+incoming*((1-tr)/hi(.00001f,extinction)));
        color=sel(extinction>0,display,color);
    }
#else
    ;
#endif
};
} // namespace peri::geo::loft
