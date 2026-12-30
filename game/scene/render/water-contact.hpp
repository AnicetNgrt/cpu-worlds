#pragma once
// Included from terrain.hpp within peri::geo after ocean.hpp.
#include "inland-raft.hpp"
namespace littoral {
struct WaterContact {
    bool wet=false,lake=false,river=false;
    double height=0.;           // Metres above the 10,007,790 m datum.
    Vec gradient{},current{};    // Tangential rise/run and current (m/s).
    float depth=0,margin=1.e6f,wetness=0;
};
// Conditions for placing a vessel. Partial thermal cover is
// independent of draft, wet support and the moving liquid surface.
struct WaterIce {
    enum class Phase { Dry, Open, Marginal, Frozen };
    Phase phase=Phase::Dry;
    float fraction=0.f;
    bool open()const{return phase==Phase::Open;}
};
namespace mooring {
inline float gust(const Frame& f){
    const auto& field=atmosphere::fields[0];
    if(!field.valid()||!airflow::valid())return 1.f;
    auto layer=airflow::surface(f.up,f.sea.epoch);
    auto flow=airflow::sample(0,f.up,f.sea.epoch);
    float speed=std::sqrt(3.1f+flow.u*flow.u+flow.v*flow.v);
    float activity=.234f*layer.cloud+.142f*layer.shade+.219f*(layer.heat-.43f);
    activity+=.314f*std::abs(flow.w)+.142f*(flow.q-.57f);
    return std::clamp(.417f+.027f*speed+activity,.45f,1.52f);
}
// A bilinear value and its four centred differences need four vertices
// per axis. Each conservative breaker pass adds one neighbour each way.
struct Gauge {
    static constexpr int side=8,count=side*side;
    static constexpr float step=ShorePatch::spacing;
    alignas(64) float depth[count],wave[count];
    float x,z;
    void read(const Frame& f,const shoal::Response* chart,float wind){
        const int a=f.chart.face/2;
        auto coord=[&](int side){
            return shoal::Key::axis(f.chart.base,side)+shoal::Key::axis(f.chart.rest,side);
        };
        double u=coord((a+1)%3),v=coord((a+2)%3);
        double x0=std::floor(u/step)*step,z0=std::floor(v/step)*step;
        x=float((u-x0)/step);z=float((v-z0)/step);
        if(chart){
            float cu=float((x0-chart->key.i*double(shoal::origin))/shoal::dx+shoal::pitch/2);
            float cv=float((z0-chart->key.j*double(shoal::origin))/shoal::dx+shoal::pitch/2);
            for(int j=0;j<side;j++)for(int i=0;i<side;i++)
                depth[j*side+i]=ShorePatch::bed(*chart,cu+(i-3)*step/shoal::dx,cv+(j-3)*step/shoal::dx);
        }else std::fill_n(depth,count,std::clamp(-(f.level-7790.f+f.raw),-60.f,60.f));
        const V n(f.up);
        F nu=a==0?n.y:a==1?n.z:n.x,nv=a==0?n.z:a==1?n.x:n.y;
        float inv=-1.f/float(shoal::Key::axis(f.up,a));
        float energy=ShorePatch::amplitude(f);
        for(int k=0;k<count;k+=ShorePatch::lanes){
            F left,across,column;
            for(int i=0;i<ShorePatch::lanes;i++){
                left.v[i]=(float((k+i)%side-3)-x)*step;
                across.v[i]=(float((k+i)/side-3)-z)*step;
            }
            F w=(nu*left+nv*across)*inv;
            w=w+inv*(sq(left)+sq(across)+sq(w))*(.5f/1.e7f);
            V p=a==0?V(w,left,across):a==1?V(across,w,left):V(left,across,w);
            std::memcpy(&column.v,depth+k,sizeof(F));
            auto knot=ShorePatch::knot(f,chart,p,n,column,wind,energy,0.f);
            std::memcpy(wave+k,&knot.rise.v,sizeof(F));
        }
    }
    void balance(){
        alignas(64) float next[count]{};
        auto load=[](const float* p){
            F q;std::memcpy(&q.v,p,sizeof(F));return q;
        };
        // The outermost row and column of each pass are discarded.
        // No face crossing those edges reaches the central four rows.
        for(int iteration=0;iteration<2;iteration++){
            const float* src=iteration?next:wave;
            float* dst=iteration?wave:next;
            for(int k=side;k<count-side;k+=ShorePatch::lanes){
                F here=load(src+k),volume=hi(0.f,here+load(depth+k));
                auto flux=[&](int d){
                    F other=load(src+k+d),v=hi(0.f,other+load(depth+k+d));
                    return ShorePatch::exchange(here,other,volume,v);
                };
                F value=here+.248f*((flux(-1)+flux(1))+(flux(-side)+flux(side)));
                std::memcpy(dst+k,&value.v,sizeof(F));
            }
        }
    }
    float surface(int offset=0)const{
        const float* p=wave+3*side+3+offset;
        float a=p[0]+(p[1]-p[0])*x,b=p[side]+(p[side+1]-p[side])*x;
        return a+(b-a)*z;
    }
    Vec gradient(const Frame& f)const{
        float du=(surface(1)-surface(-1))*(.5f/step);
        float dv=(surface(side)-surface(-side))*(.5f/step);
        int a=f.chart.face/2;
        return raftTangent(a==0?Vec{0,du,dv}:a==1?Vec{dv,0,du}:Vec{du,dv,0},f.up);
    }
};
} // namespace mooring

// Keep the hydraulic survey of a fixed anchor across pictures. One
// station belongs to one worker. A moving hull can reset the station.
class WaterStation {
    Frame f;
    double x=0,y=0,z=0;
    bool valid=false;
public:
    WaterStation(double a,double b,double c){reset(a,b,c);}
    void reset(double a,double b,double c){
        double length=std::sqrt(a*a+b*b+c*c);
        valid=length>0.&&std::isfinite(length);
        if(!valid)return;
        double scale=10.007790/length;
        x=a*scale;y=b*scale;z=c*scale;
        f.init(0,x,y,z);
    }
    WaterIce ice(double clock,const WaterContact& water)const;
    WaterContact at(double clock,WaterBoundary boundary={}){
        if(!valid||!std::isfinite(clock))return {};
        // Lake sidebands occupy 32 independent spectral transforms.
        // Only a lake station uses those. A dry survey or an upstream
        // channel needs the hydraulic stage alone.
        if(f.lakeStage>0.f&&f.bedOffset<0.f)f.sea.prepare(x,y,z,clock);
        else if(f.scalarHeight*1.e6-7790.<.15)f.sea.prepare(x,y,z,clock,true);
        else f.sea.weather.active=false;
        auto fresh=inlandSeat(f,x,y,z,clock);
        // A terminal stream can carry a positive residual head within
        // the tidal aperture. Use the same 18-150 mm transition as the
        // marine channel sounding, including at a fully surveyed mouth.
        float reach=shoal::ramp((.15f-float(fresh.height))*(1.f/.132f));
        if(fresh.handled&&(fresh.lake||!fresh.wet||reach<=0.f))
            return {fresh.wet,fresh.lake,fresh.wet&&!fresh.lake,fresh.height,
                    fresh.gradient,fresh.current,fresh.depth,fresh.margin,fresh.wetness};
        float depth=std::max(0.f,-f.bedOffset);
        float section=shoal::ramp((f.riverWet-.9f)*10.f);
        float stream=f.riverDepth+f.trunkImmersion/std::max(.5f,f.riverWet);
        depth+=section*std::max(0.f,stream-depth);
        WaterContact out;
        out.current=raftTangent(f.riverCourse,f.up);
        out.river=f.riverWet>=.5f&&stream>0.f;
        out.height=fresh.height;
        out.gradient=fresh.gradient;
        if(f.sea.weather.active){
            auto chart=shoal::Response::get(f,true);
            WindFronts breeze{};
            breeze.gain=mooring::gust(f);
            f.wind=&breeze;
            f.boundary=boundary;
            // On a cube boundary the two projected grids have different
            // axes. The renderer returns continuously to the intrinsic
            // swell and shoal pressure there and below supported ice.
            auto ordinate=[&](int dim){
                return std::abs(shoal::Key::axis(f.chart.base,dim)+shoal::Key::axis(f.chart.rest,dim));
            };
            int axis=f.chart.face/2;
            double gap=ordinate(axis)-std::max(ordinate((axis+1)%3),ordinate((axis+2)%3));
            float support=(ShorePatch::policy()&1)?ShorePatch::surfaceWeight(f,gap):0.f;
            float rise=0.f;
            Vec slope{};
            if(support>0.f){
                mooring::Gauge gauge;
                gauge.read(f,chart.get(),breeze.gain);
                if(ShorePatch::policy()&32)gauge.balance();
                rise=gauge.surface();
                slope=gauge.gradient(f);
            }
            if(support<1.f){
                V n(f.up);
                Anchorage wall;
                if(boundary)wall=boundary.sample(boundary.data,V(0),F(.138f));
                auto wave=oceanTrain(f,-n,n,V(0),.083f,1.f,F(-depth),boundary?&wall:nullptr);
                F weight=runout(f,F(-depth),F(.071f));
                if(any(weight>0.f)){
                    auto shore=surf(f,chart.get(),V(0),n,F(-depth),V(0),true);
                    wave.height=wave.height+weight*shore.height;
                    wave.gradient=wave.gradient+shore.gradient*weight;
                }
                V grad=wave.gradient+wall.wakeGradient;
                float mix=1.f-support;
                rise=support*rise+mix*(wave.height.v[0]+wall.wake.v[0]);
                slope={support*slope.x+mix*grad.x.v[0],support*slope.y+mix*grad.y.v[0],
                       support*slope.z+mix*grad.z.v[0]};
            }
            f.wind=nullptr;
            f.boundary={};
            float amount=reach*rise;
            out.height+=amount;
            out.gradient={out.gradient.x+reach*slope.x,out.gradient.y+reach*slope.y,
                          out.gradient.z+reach*slope.z};
        }
        out.margin=-depth-float(out.height-fresh.height);
        out.depth=std::max(0.f,-out.margin);
        out.wet=out.depth>0.f;
        out.wetness=out.wet?1.f:0.f;
        return out;
    }
};

// One support point on Pelagos. Position in body-fixed megametres,
// clock in mechanical seconds (Camera::preciseTime()). The optional wall
// sampler uses metre offsets from this station's mean-sea position.
// Query the endpoints and both beams separately for a large footprint.
inline WaterContact waterContact(double x,double y,double z,double clock,WaterBoundary boundary={}){
    return WaterStation(x,y,z).at(clock,boundary);
}
} // namespace littoral
