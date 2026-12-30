#pragma once
#include "airflow.hpp"
#include "envelopes.hpp"
#include <memory>
#include <atomic>
#include <mutex>
#include "catchment.hpp"
#include <algorithm>
#include <array>
#include <cmath>

// Boundary winds and the upstream spill chart set the local wind sea.
// The closed basins have no path to the two incoming ocean swell bands.
// Adjust energy, never phase, as wind, water depth and shelter evolve.
namespace peri::geo::limnology {
constexpr double g=9.80665, tau=6.283185307179586;
struct Growth {
    double height,period;
    static Growth estimate(double speed,double fetch,double depth){
        // Breugem / Holthuijsen re-fit to Lake George, with the corrected B1.
        if(!(speed>0&&fetch>0&&depth>0))return {};
        const double a=g/(speed*speed),chi=fetch*a,delta=depth*a;
        auto limited=[](double A,double B){
            double t=std::tanh(A);
            return t*std::tanh(B/std::max(1.e-14,t));
        };
        double height=limited(.343*std::pow(delta,1.14),.000441*std::pow(chi,.79));
        double period=limited(.1*std::pow(delta,2.01),.000000277*std::pow(chi,1.45));
        return {.24*std::pow(height,.572)/a,7.69*std::pow(period,.187)*speed/g};
    }
};
constexpr int samples=16;
struct Carrier {
    Vec axis;
    float frequency,k;
    double rate;
};
struct Band {float phase,shift;};
inline const auto& nodes(){
    static const auto terms=[](){
        std::array<Carrier,samples> lines{};
        auto part=[](double t){return t-std::floor(t);};
        // A log-frequency quadrature with scrambled directions. No radius,
        // meridian, camera tile or solver tick may reset a wave phase.
        for(int i=0;i<samples;++i){
            double angle=tau*part(.403+i*.381966011250105);
            double j=part(.293+i*.41421356);
            double y=j*.878+.063;
            if((i%5)<2)y=-y;
            double radius=std::sqrt(1-y*y);
            Vec axis{float(radius*std::sin(angle)),float(y),float(radius*std::cos(angle))};
            double freq=.00935*std::exp(4.834*(i+.35+.31*part(i*.732050807568877))/samples);
            float k=float(tau*freq);
            lines[i]={axis,float(freq),k,std::sqrt(g*k+.000074*k*k*k)/tau};
        }
        return lines;
    }();
    return terms;
}
// The complete local forcing is independent of the pilot. Only the
// phase reference is shifted into a nearby coordinate system. Positive
// and negative wind projections remain independent until evaluation.
struct GrowthPoint {
    float speed=0,fetch=0,height=0,period=0,steepness=0;
    float positive[samples]{},negative[samples]{};
    void solve(Vec n,double clock){
        auto wind=airflow::valid()?airflow::sample(0,n,clock):airflow::Gust{6,2,0,0};
        double length=std::hypot(wind.u,wind.v);
        double h=std::max(1.e-10,std::hypot(double(n.x),double(n.z)));
        double u=length>1e-4?wind.u/length:1.,v=length>1e-4?wind.v/length:0.;
        Vec dir{float((u*n.z-v*n.x*n.y)/h),float(v*h),float((-u*n.x-v*n.z*n.y)/h)};
        Vec side{dir.z*n.y-dir.y*n.z,dir.x*n.z-dir.z*n.x,dir.y*n.x-dir.x*n.y};
        // The lowest pressure layer is faster than a 10-m wind. Account
        // for unresolved shelter and smooth the approach to hurricane force.
        speed=float(std::hypot(1.37,.615*length)/std::sqrt(1.+.00064*length*length));
        // Five rays integrate permeability through the same continental
        // flood mask as the camera. Smooth weights avoid a nearest-cell
        // decision or a hard direction bin as the wind veers past an island.
        double total=0,norm=0;
        for(int i=-2;i<=2;++i){
            double a=.2945*i,c=std::cos(a),s=std::sin(a);
            double tx=(c*dir.x+s*side.x)*1.e-7,ty=(c*dir.y+s*side.y)*1.e-7,tz=(c*dir.z+s*side.z)*1.e-7;
            double pass=1,current=0,last=0;
            for(double d=825.;d<132000.;d*=1.412){
                auto location=basin::get(n.x-d*tx,n.y-d*ty,n.z-d*tz);
                double clear=basin::ramp((location.coverage-.134)*1.674);
                current+=(d-last)*pass*(.5+.5*clear);
                pass*=clear;
                last=d;
                if(pass<.0001)break;
            }
            total+=current*c*c;norm+=c*c;
        }
        fetch=float(total/norm);
        // Use the effective reach depth here and the exact local depth in
        // the run-up model. The same point receives both forcings.
        auto target=Growth::estimate(speed,fetch,16.);
        height=float(target.height);
        period=float(target.period);
        steepness=float(target.height*tau/(g*target.period*target.period));
        double phaseNorm=0,forward[samples],reverse[samples];
        for(int i=0;i<samples;++i){
            auto& m=nodes()[i];auto a=m.axis;
            double q=std::clamp(double(n.x*a.x+n.y*a.y+n.z*a.z),-1.,1.);
            double tangent=std::sqrt(std::max(.000001,1.-q*q));
            double align=std::clamp((dir.x*a.x+dir.y*a.y+dir.z*a.z)/tangent,-1.,1.);
            double band=m.rate*target.period;
            double r=(band-1.)/(band>1.?0.264:0.22704000000000002);
            double peak=std::exp(0.936*std::exp(-.5*r*r));
            double f2=1./(band*band),f4=f2*f2;
            // S(omega) d omega on a log-frequency grid. Finite angular
            // quadrature widens the peak, conserving the zeroth moment.
            double gain=std::sqrt(f4*std::exp(-1.25*f4)*peak)*tangent*tangent;
            forward[i]=gain*(1+align)*(1+align);
            reverse[i]=gain*(1-align)*(1-align);
            phaseNorm+=forward[i]*forward[i]+reverse[i]*reverse[i];
        }
        double amp=.25*target.height*std::sqrt(2./std::max(phaseNorm,1.e-10));
        for(int i=0;i<samples;++i){
            positive[i]=float(amp*forward[i]);
            negative[i]=float(amp*reverse[i]);
        }
    }
};
// The continental mask itself is filtered at finite scale. Evaluate
// its upwind response on a finer, fixed cube grid. Adjacent faces share
// nodes in the exact same integer Cartesian frame. At a face boundary
// the two cells therefore recover the same source, including both
// directions of travel of every band.
constexpr int side=16384;
struct ClimateCell {
    int face=-1,x=0,y=0;
    uint64_t revision=0;
    GrowthPoint node[4];
};
// Cache the *solved* boundary field at fixed points on the lake chart.
// A shore visit may sample four corners, only one of which is new. A
// moving observer may reuse the same patch for a long atmospheric tick.
// The wind selector, including its endpoint cases, is precisely the one
// in airflow::sample. Carrier phase continues to use the exact clock.
struct Climate {
    struct Vertex {
        int x=0,y=0,z=0;
        uint64_t revision=0;
        GrowthPoint state;
    };
    Vertex points[512];
    ClimateCell quads[64];
    uint64_t revision=0;
    float fraction=0;
    double start=0;
    uint32_t first=0,second=0;
    const void* before=nullptr;
    const void* after=nullptr;
    const void* source=nullptr;
    bool valid=false;
    void bind(double time){
        const auto& weather=atmosphere::fields[0];
        const auto& chart=plates::pelagos();
        float f=weather.preciseFraction(time);
        auto field=airflow::valid();
        if(revision&&field==valid&&first==weather.previousActive&&second==weather.active
            &&fraction==f&&start==weather.start&&before==weather.past.data()
            &&after==weather.current.data()&&source==chart.channels)return;
        valid=field;first=weather.previousActive;second=weather.active;
        fraction=f;start=weather.start;
        before=weather.past.data();after=weather.current.data();
        source=chart.channels;
        ++revision;
    }
    const GrowthPoint& corner(int face,int p,int q,double time){
        int dz=(face&1)?-side:side;
        int a=face<2?dz:p,b=face<2?p:face<4?dz:q,c=face<4?q:dz;
        // A shared corner is addressed by its integer Cartesian
        // location across cube seams, independent of the visible face.
        uint32_t key=uint32_t(a)*0xb364b32du+uint32_t(b)*0x46534c2bu+uint32_t(c)*0xad976e2du;
        auto& v=points[key>>23];
        if(v.revision!=revision||v.x!=a||v.y!=b||v.z!=c){
            double x=a,y=b,z=c;
            double scale=1./std::sqrt(x*x+y*y+z*z);
            v.state.solve({float(x*scale),float(y*scale),float(z*scale)},time);
            v.x=a;v.y=b;v.z=c;v.revision=revision;
        }
        return v.state;
    }
    const ClimateCell& cell(int face,int u,int v,double epoch){
        uint32_t key=uint32_t(u)*0x78532d27u+uint32_t(v)*0x732f292du+uint32_t(face)*0x171b0329u;
        auto& q=quads[(key^(key>>19u))&63u];
        if(q.revision!=revision||q.face!=face||q.x!=u||q.y!=v){
            for(int i=0;i<4;i++)q.node[i]=corner(face,u+(i&1),v+(i>>1),epoch);
            q.revision=revision;q.x=u;q.y=v;q.face=face;
        }
        return q;
    }
};
struct Response {
    F height=0,speed=0,period=0,steepness=0,power=0;V course=V(0);      // course/power: where the energy of the waves goes, 0..1 long
    F residual=0;
};
struct Forcing {
    F positive[samples],negative[samples];
    void read(Response& out,V up,F active,double clock){
        F X=absF(up.x),Y=absF(up.y),Z=absF(up.z);
        auto x=X>hi(Y,Z),y=Y>Z;
        F major=sel(x,up.x,sel(y,up.y,up.z));
        F face=sel(x,F(0),sel(y,F(2),F(4)))+mask(1.f,major<0.f);
        F scale=float(side)/hi(.5f,absF(major));
        // A reciprocal multiply at an exact edge can overshoot by
        // one float step. Both endpoint nodes are available.
        F a=lo(hi(sel(x,up.y,up.x)*scale,-float(side)),float(side));
        F b=lo(hi(sel(x|y,up.z,up.y)*scale,-float(side)),float(side));
        F i=lo(floorF(a),float(side-1)),j=lo(floorF(b),float(side-1));
        F u=ease(a-i),v=ease(b-j);
        static thread_local Climate climate;
        climate.bind(clock);
        bool assigned=false;
        for(int l=0;l<int(sizeof(F)/sizeof(float));l++){
            if(!(active.v[l]>0.f))continue;
            int fa=int(face.v[l]),ix=int(i.v[l]),iy=int(j.v[l]);
            const auto& site=climate.cell(fa,ix,iy,clock);
            const auto* q=site.node;
            auto same=(absF(face-float(fa))<.5f)&(absF(i-float(ix))<.5f)&(absF(j-float(iy))<.5f);
            auto add=[&](F& value,float p0,float p1,float p2,float p3){
                F low=p0*(1.f-u)+p1*u,high=p2*(1.f-u)+p3*u;
                F val=low*(1.f-v)+high*v;
                if(assigned)value=sel(same,val,value);
                else value=val;
            };
            add(out.height,q[0].height,q[1].height,q[2].height,q[3].height);
            add(out.speed,q[0].speed,q[1].speed,q[2].speed,q[3].speed);
            add(out.period,q[0].period,q[1].period,q[2].period,q[3].period);
            for(int k=0;k<samples;k++){
                add(positive[k],q[0].positive[k],q[1].positive[k],q[2].positive[k],q[3].positive[k]);
                add(negative[k],q[0].negative[k],q[1].negative[k],q[2].negative[k],q[3].negative[k]);
            }
            assigned=true;
            active=sel(same,F(0),active);
            if(!any(active>0.f))break;
        }
        // Normalize after interpolation so that turning winds cannot
        // lower an otherwise constant ensemble surface displacement.
        F norm=0;
        for(int k=0;k<samples;k++)norm=norm+(sq(positive[k])+sq(negative[k]));
        F gain=out.height/sqrtF(hi(1.e-16f,8.f*norm));
        for(int k=0;k<samples;k++){
            positive[k]=positive[k]*gain;
            negative[k]=negative[k]*gain;
        }
        out.steepness=out.height*float(tau/g)/hi(.01f,sq(out.period));
    }
};
struct Pair {packets::Fan positive,negative;};
struct Basin {
    Band waves[samples]{};
    using Table=std::array<Pair,samples>;
    static const auto& shapes(){
        static const auto carrier=[]{
            std::array<packets::Fan::Shape,samples> data;
            for(int i=0;i<samples;++i)data[i].init(i,nodes()[i]);
            return data;
        }();
        return carrier;
    }
    // A picture outside fresh water has no need for the 32 inverse
    // transforms. All its strips share a clock, including strips that
    // are still running after the launch thread advances to a new one.
    struct Request {
        const double clock;
        std::once_flag first;
        std::atomic<const Table*> ready{nullptr};
        std::unique_ptr<Table> table;
        explicit Request(double at):clock(at){}
        const Table& get(){
            if(const auto* held=ready.load(std::memory_order_acquire))return *held;
            std::call_once(first,[this]{
                const auto& carrier=shapes();
                table=std::make_unique<Table>();
                for(int i=0;i<samples;++i){
                    auto& pair=(*table)[i];
                    pair.positive.prepare(carrier[i],clock,false);
                    pair.negative.prepare(carrier[i],clock,true);
                }
                ready.store(table.get(),std::memory_order_release);
            });
            return *table;
        }
    };
    std::shared_ptr<Request> bands;
    double epoch=0;
    void prepare(Vec,double x,double y,double z,double clock){
        // Opposed wave trains have the same bisector. Keep the two
        // spatial phases on this observer and share the unshifted
        // quadratures of a mechanical instant.
        static thread_local std::shared_ptr<Request> last;
        if(!last||last->clock!=clock)last=std::make_shared<Request>(clock);
        epoch=clock;
        bands=last;
        const auto& carrier=shapes();
        for(int i=0;i<samples;++i){
            const auto& m=nodes()[i];auto& w=waves[i];
            w.shift=packets::Fan::anchor(x,y,z,carrier[i].slope);
            double spatial=(x*m.axis.x+y*m.axis.y+z*m.axis.z)*m.frequency;
            w.phase=float(spatial-std::floor(spatial));
        }
    }
};
} // namespace peri::geo::limnology
