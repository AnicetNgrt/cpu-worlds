#pragma once
#include "life-store.hpp"
#include <array>
#include <cstdint>
#include <memory>
#include <mutex>

// Pelagos only. The caller supplies the receiver height above mean water
// and an absolute apparent solar date. No observer or mutable simulation
// state participates. Keep in step with server/season.mjs.
namespace peri::season {
template<class T> struct Result {
    T annualC,airC,freshC,seaC,snowMm,snow,lakeIce,seaIce;
    T growth,senescence,moisture,runoff,daylight,trend;
};
using State=Result<double>;
template<class T> struct Water {T freshC,seaC,lakeIce,seaIce;};
inline const double year=[] {
    constexpr double r=ephemeris::sea.a*ephemeris::au;
    return ephemeris::tau*std::sqrt(r*r*r/ephemeris::totalMu)/ephemeris::fast;
}();

namespace detail {
constexpr int N=128,latN=38,subdivisions=4;
constexpr int temps=81,supplies=17,columns=temps*supplies;
// Refine the caps in angular latitude so narrow partial days survive
// near the poles. The middle of the grid has constant equal-area widths.
inline double indexOf(double lat){
    return std::abs(lat)<=31./32.?32.*lat:std::copysign(38.-7.*std::sqrt(32.*(1.-std::abs(lat))),lat);
}
inline double axisOf(int index){
    if(std::abs(index)<=31)return index/32.;
    double v=(38-std::abs(index))/7.;
    return std::copysign(1.-v*v/32.,index);
}
inline const double step=year/N,days=step*ephemeris::fast/86400.;
inline double clip(double x,double a=0.,double b=1.){return std::clamp(x,a,b);}
inline double lerp(double x,double y,double w){return x+(y-x)*w;}
inline double ease(double a,double b,double v){
    double t=clip((v-a)/(b-a));
    return t*t*(3.-2.*t);
}
inline double meanC(double lat){
    if(!biosphere::seasonal())return 28.7-14.9*lat*lat-35.3*lat*lat*lat*lat;
    const auto* t=biosphere::active.header->spare+2;
    double p=lat*lat*16;
    int i=std::min(15,int(p));
    return .001*lerp(t[i],t[i+1],p-i)-64.;
}
struct Stencil {
    int w,k;
    double a,b;
    Stencil(int n,double x,double y,double z){
        double inv=1./std::max(.001,std::abs(x)+std::abs(y)+std::abs(z)),f=std::max(0.,-y);
        double u=(1.+(x+(x<0.?-f:f))*inv)*(.5*n)+.5;
        double v=(1.+(z+(z<0.?-f:f))*inv)*(.5*n)+.5;
        int i=std::clamp(int(u),0,n),j=std::clamp(int(v),0,n);
        w=n+2;k=i+j*w;a=clip(u-i);b=clip(v-j);
    }
    double get(const uint32_t* p,int shift,uint32_t mask=255)const{
        auto channel=[&](int i){return (p[i]>>shift)&mask;};
        return lerp(lerp(channel(k),channel(k+1),a),lerp(channel(k+w),channel(k+w+1),a),b)/mask;
    }
};
struct Site {double rain,wet;};
inline Site site(double x,double y,double z){
    const auto& rock=plates::pelagos();
    double rain=rock.channels?Stencil(rock.header->n,x,y,z).get(rock.channels,27,31):.5;
    const auto& life=biosphere::active;
    if(!life.trees)return {rain,rain};
    Stencil p(life.header->n,x,y,z);
    double canopy=clip(p.get(life.trees,0)+p.get(life.trees,8)+p.get(life.trees,16)+p.get(life.trees,24));
    double supply=life.regime?.48*p.get(life.regime,0)+.29*(1.-p.get(life.regime,8))+.23*(1.-p.get(life.regime,16)):rain;
    return {rain,clip(.52*rain+.36*supply+.12*canopy)};
}

// Insolation integrated over a full spin, including polar day and night.
inline double angle(double u,double v){
    if(v<1.e-12)return u>0.?ephemeris::tau*.5:u<0.?0.:ephemeris::tau*.25;
    return std::acos(clip(-u/v,-1.,1.));
}
inline double beam(double lat,double d,double s){
    double u=lat*s,v=d*std::sqrt(std::max(0.,1.-s*s));
    double h=angle(u,v);
    return (u*h+v*std::sin(h))/(.5*ephemeris::tau);
}
struct Source {
    double a,b,fa,fb;
    static Source at(double t){
        auto l=ephemeris::sampleSolar(0,t);
        return {clip(l.key.dot(ephemeris::polar),-1.,1.),clip(l.amber.dot(ephemeris::polar),-1.,1.),l.mainFlux,.112*l.amberFlux};
    }
};
using Year=std::array<Source,N*subdivisions>;
inline double relax(double d){return 1.-std::exp(-days/d);}
inline const double dry=relax(12.),wet=relax(28.),lake=relax(43.),ocean=relax(82.),drain=relax(26.);
// Keep 81 temperature samples. Resolve the rain and thaw fronts at
// half-degree intervals and widen the bins in permanently warm or cold air.
inline double heatIndex(double c){
    return 40.+.5*clip(c,-40.,40.)+.5*clip(c,-20.,20.)+clip(c,-10.,10.);
}
inline double heatAt(int i){
    double t=i-40;
    return 2.*t-clip(t,-30.,30.)-.5*clip(t,-20.,20.);
}
struct Storage {double previous,recent,moisture,runoff;};
struct Air {double air,fresh,sea,daylight,trend,previous,recent,moisture,runoff;};
struct Band {
    std::once_flag initialized;
    std::array<double,N> ins,fast,slow;
    double annual,fresh,sea,daylight;
    struct WaterRow {
        std::once_flag ready;
        std::unique_ptr<std::array<Storage,temps>> values;
    };
    std::array<WaterRow,supplies> storage;
    void prepare(int row,const Year& history,double primary){
        double lat=axisOf(row),d=std::sqrt(std::max(0.,1.-lat*lat));
        double a=0.,b=0.,f=0.,s=0.;
        annual=0.;
        for(int i=0;i<N;i++){
            double q=0.;
            for(int j=0;j<subdivisions;j++){
                const auto& l=history[i*subdivisions+j];
                q+=l.fa*beam(lat,d,l.a)+l.fb*beam(lat,d,l.b);
            }
            ins[i]=q/subdivisions;
            annual+=ins[i]/N;
        }
        // Periodic starting values for the four thermal response times.
        for(int i=0;i<N;i++){
            double q=ins[i]-annual;
            a=lerp(a,q,dry);b=lerp(b,q,wet);f=lerp(f,q,lake);s=lerp(s,q,ocean);
        }
        a/=1.-std::pow(1.-dry,N);b/=1.-std::pow(1.-wet,N);
        f/=1.-std::pow(1.-lake,N);s/=1.-std::pow(1.-ocean,N);
        for(int i=0;i<N;i++){
            double q=ins[i]-annual;
            a=lerp(a,q,dry);b=lerp(b,q,wet);
            fast[i]=42.*a;slow[i]=38.*b;
        }
        fresh=30.*f;sea=13.*s;
        daylight=angle(lat*primary,d*std::sqrt(std::max(0.,1.-primary*primary)))/(.5*ephemeris::tau);
    }
    // mm of water over one SI day. A 500 mm snow store is the seasonal
    // surface layer, with deeper burial outside the mobile water budget.
    const std::array<Storage,temps>& water(int m){
        auto& row=storage[m];
        std::call_once(row.ready,[&]{
            const double w=m/16.,rate=.035+6.6*w*w,capacity=42.+95.*w;
            std::array<double,temps> snow{},soil,runoff{},previous{},recent{},mean{};
            for(int t=0;t<temps;t++)mean[t]=heatAt(t);
            soil.fill(capacity*w);
            // Below −6 C and above +13 C every phase and evaporation
            // transfer saturates. Resolve only the intermediate range.
            // Retain one sample of each fully saturated tail.
            const auto [low,high]=std::minmax_element(fast.begin(),fast.end());
            auto [otherLow,otherHigh]=std::minmax_element(slow.begin(),slow.end());
            int start=std::clamp(int(std::floor(heatIndex(-6.-std::max(*high,*otherHigh)))),0,temps-1);
            int stop=std::clamp(int(std::ceil(heatIndex(13.-std::min(*low,*otherLow)))),start,temps-1);
            for(int i=0;i<N;i++){
                int j=(i+N-1)%N;
                double f=ins[i],anomaly=.5*lerp(fast[i]+fast[j],slow[i]+slow[j],w);
                double supply=days*rate*(1.+.62*(f-annual));
                constexpr int split=3*N/4;
                if(i==split)previous=snow;
                #pragma omp simd
                for(int t=start;t<=stop;t++){
                    double c=mean[t]+anomaly;
                    double fall=supply*ease(2.,-2.,c);
                    double pack=snow[t]+fall;
                    double removal=days*(2.15*std::max(0.,c)+.24*f);
                    double ablation=std::min(pack,removal);
                    // Resolve signed melt of the old pack separately
                    // from snow accumulated over the last season. Their
                    // maximum reproduces the bounded balance exactly at
                    // a knot, with no debt carried into fresh snowfall.
                    if(i>=split){
                        double change=fall-removal;
                        previous[t]=std::min(500.,previous[t]+change);
                        recent[t]=clip(recent[t]+change,0.,500.);
                    }
                    // Radiation can sublime a cold pack. Only the liquid
                    // component enters drainage and root-zone storage.
                    double melt=ablation*ease(-3.,.5,c);
                    snow[t]=std::min(500.,pack-ablation);
                    double h=soil[t]+(supply-fall+melt);
                    h-=std::min(h,days*(.16+4.1*f)*ease(-6.,13.,c));
                    double overflow=std::max(0.,h-capacity);
                    h-=overflow;
                    double seep=h*drain;
                    soil[t]=h-seep;
                    runoff[t]=(overflow+seep)/days;
                }
            }
            auto q=std::make_unique<std::array<Storage,temps>>();
            // Interpolate the older pack before clamping. Premature
            // clamping around a thaw leaves white ridges on bare ground.
            for(int t=0;t<temps;t++){
                int k=std::clamp(t,start,stop);
                (*q)[t]={previous[k],std::sqrt(recent[k]),soil[k]/capacity,runoff[k]};
            }
            row.values=std::move(q);
        });
        return *row.values;
    }
    Air read(double c,double w){
        double x=heatIndex(c),y=16.*w;
        int i=std::min(79,int(x)),m=std::min(supplies-2,int(y));
        const auto& u0=water(m);
        const auto& u1=water(m+1);
        auto q=u0[i],r=u0[i+1],a=u1[i],b=u1[i+1];
        auto bilinear=[&](double Storage::*p){
            return lerp(lerp(q.*p,r.*p,x-i),lerp(a.*p,b.*p,x-i),y-m);
        };
        double u=fast[N-1],v=slow[N-1];
        return {lerp(u,v,w),fresh,sea,daylight,clip((u/42.-v/38.)*12.,-1.,1.),
                bilinear(&Storage::previous),bilinear(&Storage::recent),
                bilinear(&Storage::moisture),bilinear(&Storage::runoff)};
    }
};

// Absolute date knots have stable histories. Rows and storage cells are
// materialized once, only in the climate bands that are actually sampled.
struct Knot {
    std::int64_t index;
    Year history;
    double primary;
    std::array<Band,2*latN+1> bands;
    explicit Knot(std::int64_t k):index(k){
        for(int i=0;i<N*subdivisions;i++)
            history[i]=Source::at(((k-N)*subdivisions+i+.5)*(step/subdivisions));
        primary=Source::at(k*step).a;
    }
    Band& band(int j){
        auto& b=bands[j+latN];
        std::call_once(b.initialized,[&]{b.prepare(j,history,primary);});
        return b;
    }
    Air read(int j,double c,double w){
        return band(j).read(c,w);
    }
};
using Entry=std::shared_ptr<Knot>;
inline Entry open(std::int64_t k){
    static std::mutex mutex;
    static std::array<Entry,6> saved;
    std::lock_guard<std::mutex> guard(mutex);
    auto& q=saved[std::uint64_t(k)%saved.size()];
    if(!q||q->index!=k)q=std::make_shared<Knot>(k);
    return q;
}
struct Query {
    Entry a,b;
    double fraction;
    void bind(double t){
        double x=t/step;
        auto k=std::int64_t(std::floor(x));
        if(!a||a->index!=k){a=open(k);b=open(k+1);}
        fraction=x-k;
    }
    State at(double lat,double metres,Site place)const{
        double seaMean=meanC(lat),freshMean=seaMean-.00553*std::max(0.,metres);
        double annualC=freshMean+2.7*(place.rain-.5),w=place.wet;
        double y=indexOf(lat);
        int j=std::min(latN-1,int(std::floor(y)));
        auto p=a->read(j,annualC,w),q=a->read(j+1,annualC,w);
        auto r=b->read(j,annualC,w),s=b->read(j+1,annualC,w);
        auto get=[&](double Air::*m){
            return lerp(lerp(p.*m,q.*m,y-j),lerp(r.*m,s.*m,y-j),fraction);
        };
        double airC=annualC+get(&Air::air),freshC=freshMean+get(&Air::fresh),seaC=seaMean+get(&Air::sea);
        double daylight=get(&Air::daylight),root=get(&Air::recent),moisture=get(&Air::moisture);
        double mm=std::max(root*root,get(&Air::previous));
        double trend=get(&Air::trend);
        double growth=ease(-2.,11.,airC)*ease(.13,.49,daylight)*(.22+.78*ease(.015,.39,moisture));
        double autumn=ease(0.,-.52,trend)*ease(19.,1.,airC)+.45*ease(.21,.02,moisture);
        return {annualC,airC,freshC,seaC,mm,1.-std::exp(-mm/14.),ease(.55,-3.6,freshC),
                ease(-1.45,-4.65,seaC),growth,clip(autumn),moisture,get(&Air::runoff),daylight,trend};
    }
};
inline const Query& query(double t){
    static thread_local Query current;
    current.bind(t);
    return current;
}
} // namespace detail
// Retain the location with an immutable terrain patch. Rebuild only if
// its unit normal or source atlas changes. Height and date stay independent.
struct Site {double latitudeSin,rain,wet;};
inline Site site(double nx,double ny,double nz){
    auto l=detail::clip(ephemeris::polar.dot({nx,ny,nz}),-1.,1.);
    auto p=detail::site(nx,ny,nz);
    return {l,p.rain,p.wet};
}
inline State sample(Site p,double metres,double solarSeconds){
    return detail::query(solarSeconds).at(p.latitudeSin,metres,{p.rain,p.wet});
}
inline State sample(double nx,double ny,double nz,double metres,double solarSeconds){
    return sample(site(nx,ny,nz),metres,solarSeconds);
}
// Exact restriction of sample() to the two water reservoirs. No terrain
// or snow storage is needed for water columns, shore contacts and ice.
inline Water<double> waterAt(double nx,double ny,double nz,double metres,double solarSeconds){
    const auto& q=detail::query(solarSeconds);
    double lat=detail::clip(ephemeris::polar.dot({nx,ny,nz}),-1.,1.);
    double y=detail::indexOf(lat);
    int j=std::min(detail::latN-1,int(std::floor(y)));
    auto& a=q.a->band(j);auto& b=q.a->band(j+1);
    auto& c=q.b->band(j);auto& d=q.b->band(j+1);
    auto get=[&](double detail::Band::*m){
        return detail::lerp(detail::lerp(a.*m,b.*m,y-j),detail::lerp(c.*m,d.*m,y-j),q.fraction);
    };
    double mean=detail::meanC(lat);
    double fresh=mean-.00553*std::max(0.,metres)+get(&detail::Band::fresh),sea=mean+get(&detail::Band::sea);
    return {fresh,sea,detail::ease(.55,-3.6,fresh),detail::ease(-1.45,-4.65,sea)};
}
} // namespace peri::season
