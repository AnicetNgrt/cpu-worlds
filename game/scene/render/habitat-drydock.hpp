#pragma once
#include "parts.hpp"
#include "retirement.hpp"
#include "screen-size.hpp"
#include "habitat-shutter.hpp"
#include "habitat-wait.hpp"
#include <atomic>
#include <thread>
#include "habitat-window.hpp"
#include "habitat-armada.hpp"
#include "habitat-alloy.hpp"
#include "habitat-shadow.hpp"
#include "habitat-parallax.hpp"
#include "habitat-day.hpp"
#include "habitat-silver.hpp"
#include "habitat-film.hpp"
#include "ship-size.hpp"
namespace peri::yard {
struct Exposure {
    static constexpr int cw=16,ch=8;
    Camera camera;
    int observer=::ephemeris::body();
    colonies::Aperture aperture;
    Axes frame;
    std::unique_ptr<PlanetLight> skies;
    CargoLight lamps;
    Pt f,u,r;
    int nx;
    double zoom;
    bool station;
    bool carrier=false,parallel=false;
    double convoyStep=0.,cityRadius=0.;
    std::atomic<bool> projected{false};
    SunField broad,fine;
    umbra::Table occult,nearby,dawn,mobile;
    umbra::DayChart hullCompanion,peerCompanion,primary;
    bool deferred=false;
    // At a quay, a kilometre-scale bin can contain every bolt on every
    // lock. Give small receiver footprints an eye-centred index onto the
    // very same casters. Keep the wide chart for long rays. Both indices
    // integrate analytic silhouettes against the physical stellar disc.
    struct Inset:umbra::DayChart {
        umbra::Table local;
        const umbra::Table* far=nullptr;
        const umbra::Table* bind(const umbra::Table& chart,const paths::Tree& tree,
                const std::vector<Form>& source,const SunField& sun,double angle,double zoom,double radius){
            far=&chart;
            local.sunAngle=angle;
            local.relative=true;
            // A local index does not shrink the long hull lofts. Preserve
            // the parent chart's float error budget at their cut planes.
            local.clearanceFloor=std::max(local.clearanceFloor,float(2.32e-7*radius));
            constexpr unsigned side=2048;
            // A 6 m footprint lies within six focal lengths. Reserve
            // another quarter focal length for guard rays and offsets.
            const double step=std::max(.87,12.5*zoom/side);
            prepare(local,tree,source,{sun.a,sun.b,sun.light,{}},side,step,-1.62);
            local.remote=[](const void* ctx,V hit,V n,F width,F fallback){
                auto parent=static_cast<const umbra::DayChart*>(ctx);
                return static_cast<const Inset*>(parent)->far->visibility(hit,n,width,fallback);
            };
            return &local;
        }
    };
    Inset inbound,companion;
    Silver pane;
    paths::Tree traffic,other;
    paths::Tree::Sector sector;
    bool paired=false;
    static bool continuous(){
        static const bool result=[](){
            const char* p="1";
            return !p||(p[0]=='1'&&!p[1]);
        }();
        return result;
    }
    double radial=0;
    static bool split(){
        static const bool result=[](){
            const char* p="1";
            return !p||(p[0]=='1'&&!p[1]);
        }();
        return result;
    }
    paths::Scene rays;
    paths::BounceMap map;
    std::vector<Primitive> pieces;
    // Preserve the established depth order even for coplanar pieces.
    // Projection uses the original sort key. Draw stops only at a suffix
    // minimum of the bounds computed for the actual film cell.
    struct Near{float ordered,oriented;};
    std::vector<Near> limits;
    unsigned strategy=0;
    static unsigned slim(){
        static const unsigned value=[](){
            const char* p=std::getenv("PERI_HABITAT_TAPER");
            return p?unsigned(std::atoi(p)&7):7u;
        }();return value;
    }
    colonies::sight::Tangents tangents;
    using Entry=colonies::sight::Entry<cw,ch>;
    Entry::Lens lens{camera};
    std::vector<Entry> distances;
    struct Range {
        unsigned id;
        int left,right,top,bottom;
        float slope=0,a=0,b=0;
        unsigned fences=0;
        bool clip(int row,int& l,int& r,const colonies::sight::Tangents& tangents)const{
            l=left;r=right;
            if(slope!=0){
                l=std::max(l,int(slope*row+a));
                r=std::min(r,int(slope*row+b));
            }
            return tangents.clip(fences,row,l,r);
        }
    };
    // The top bit marks a suffix minimum. If the measured depth is
    // less than this bound, every later primitive is farther as well.
    struct Cell {
        static constexpr unsigned least=1u<<31;
        unsigned index;
        float start;
        operator unsigned()const{return index&~least;}
    };
    struct Group {
        unsigned count;
        const Cell* head;
        auto begin()const{return head;}
        auto end()const{return head+count;}
        bool empty()const{return count==0;}
        unsigned size()const{return count;}
    };
    struct Row {
        std::array<unsigned,257> offset{};
        std::vector<Cell> flat;
        Group get(int x)const{
            auto k=offset[x],count=offset[x+1]-k;
            return {count,count?flat.data()+k:nullptr};
        }
    };
    std::vector<Row> bins;
    std::vector<Range> ranges;
    std::vector<Form> solids;
    // The full ship manifest belongs to the physical shutter. Independent
    // worker apertures have their own projected rows and depth intervals.
    // A reference always goes straight to the owner, never to another crop.
    std::shared_ptr<Exposure> source;
    momentshared::Team lighting;
    bool visible=false;
    static inline thread_local bool alone=false;               // PERI_BY_PIXEL: the small picture of one ship (ship-points.hpp), without station and carrier
    static bool sharing(){
        static const bool result=[](){
            const char* p="1";
            return !p||(p[0]=='1'&&!p[1]);
        }();
        return result;
    }
    std::atomic<unsigned> next{0},done{0};
    unsigned tasks=0;
    static constexpr int page=5;
    Group list(int x,int y)const{return bins[y/ch].get(x/cw);}
    std::vector<std::array<uint64_t,4>> spans;
    static Pt displacement(const Camera& c,const Ship& s){
        if(c.nearBody==-2){
            if(!(s.id&0x20000000))return {1.e18,0,0};
            return point(s.pos)*1.e6;
        }
        if(s.id&colonies::portRelative)return point(s.pos)*1.e6;
        return (point(s.pos)-point(c.pos))*1.e6;
    }
    static bool peerLens(const Camera& c,const Ship& s){
        static const bool enabled=[](){
            const char* p="1";
            return p&&p[0]=='1'&&!p[1];
        }();
        // Absolute legacy records carry neither the offset precision
        // nor a reliable role for remote on-deck observers.
        // Only a plain pilot may acquire a projected hull. A walker
        // or a signed vehicle marker belongs to its original handler.
        const unsigned bit=c.nearBody==-2?0x20000000u:unsigned(colonies::portRelative);
        const unsigned id=unsigned(s.id)^bit;
        return enabled&&id&&id<0x08000000u;
    }
    static bool peerVisible(const Camera& c,double distance){
        // Keep off-screen contributors for secondary rays. The corner
        // of the full sensor gives the widest perspective magnification.
        const double r=double(shipSize)*1.e6;
        const double x=(c.w+6.)*c.tanHalf/c.h,y=(c.h+6.)*c.tanHalf/c.h;
        const double z=(distance-r)/std::sqrt(1.+x*x+y*y)-r;
        return screen::radius(c,r,z)>=.237;
    }
    static bool potential(const Camera& c){
        if(!referenceOnly()&&stationOffset(c).size()<1.2e6)return true;
        for(int i=0;i<c.count;i++){
            const Pt p=displacement(c,c.ships[i]);
            if(ships::byPixel()?ships::drawn(c,c.ships[i],p.size()):peerLens(c,c.ships[i])?peerVisible(c,p.size()):p.size()<56000.)return true;
        }
        return Watch::present(c);
    }
    static bool referenceOnly(){
        return (::peri::retirement::active().mask&8u)!=0;
    }
    IN_YARD explicit Exposure(const Camera& c,bool wait=true,colonies::Aperture view=colonies::workerFrame,
                      std::shared_ptr<Exposure> owner={})
#ifdef PART_YARD
    :camera(c),frame(owner?owner->frame:meridianAxes(stationOffset(c))),
        f(point(c.forward)),u(point(c.up)),r(point(c.right)),nx((c.w+cw-1)/cw),zoom(.5*c.h/c.tanHalf){
        aperture=view.cover(c.w,c.h);
        bins.resize((c.h+ch-1)/ch);
        spans.resize((c.h+ch-1)/ch);
        if(owner){
            source=std::move(owner);
            radial=source->radial;
            station=source->station;
            carrier=source->carrier;
            convoyStep=source->convoyStep;
            cityRadius=source->cityRadius;
            // Keep the worker's own projected primitive ordering. Its host
            // can be an empty cut that never needed illumination itself.
            project();
            if(ranges.empty())return;
            visible=true;
            source->illuminate();
            tasks=(bins.size()+page-1)/page;
            if(wait)complete();
            return;
        }
        if(!(Watch::staging()&1))skies=std::make_unique<PlanetLight>(c);
        if(::ephemeris::enabled()){
            // Interplanetary cameras can use a nearest-domain observer
            // even when the precision suffix leaves nearBody unset.
            int body=c.nearBody>=0?c.nearBody : ::ephemeris::body();
            const auto sun=::ephemeris::at(body,yard::shutter(c));
            Pt light{sun.key.x,sun.key.y,sun.key.z};
            broad.aim(light);fine.aim(light);
            occult.sunAngle=nearby.sunAngle=sun.mainAngle;
        }
        Armada outpost;
        if(continuous()){
            outpost.focal=zoom;
            // Keep admission independent of view direction. A centre
            // outside the angular cone can still have a visible rim.
            // z >= cos(half-angle) * (distance-radius) - radius.
            const double x=(.5*c.w+3)/zoom,y=(.5*c.h+3)/zoom;
            radial=1./std::sqrt(1.+x*x+y*y);
        }
        Pt hub=frame.base;
        const bool yardHere=!referenceOnly()&&(!ephemeris::travelling()||ephemeris::domain(ephemeris::body())==5);
        station=!alone&&yardHere&&hub.size()<1.2e6&&(hub.dp(f)>-1200||(::ephemeris::enabled()&&hub.size()<(continuous()?61000.:6950.)));
        const auto ship=kalyx(hub);
        carrier=!alone&&yardHere&&ship.base.size()<198000.&&
                    (ship.base.dp(f)>-1270.||ship.base.size()<(continuous()?65500.:6950.));
        outpost.parts.reserve((station?7200u:0u)+(carrier?9300u:0u)+256u*unsigned(std::clamp(c.count,0,16)));
        if(station){
            const bool near=hub.size()<2200;
            outpost.wheel(frame,yard::shutter(c),near);
            outpost.hub(frame,near);
            outpost.grid(frame);
            outpost.schedule(frame,yard::shutter(c));
            outpost.drydock(frame,yard::shutter(c));
        }
        if(carrier){
            outpost.carrier(ship,yard::shutter(c));
            lamps.prepare(ship,yard::shutter(c));
        }
        if(station)lamps.transferDeck(frame);
        for(int i=0;i<c.count;i++){
            const Ship& s=c.ships[i];
            Pt p=displacement(c,s);
            double distance=p.size();
            if((ships::byPixel()?!ships::drawn(c,s,distance):peerLens(c,s)?!peerVisible(c,distance):distance>56000)||(p.dp(f)<-12&&(!paths::active()||distance>700.)))continue;
            if(c.nearBody==-2&&distance<shipSize*1.e6)continue;
            if(s.id&colonies::portRelative){
                if((s.id&colonies::walkCycle)&&s.up.x>=2.f&&traveller(outpost,c,s,p,yard::shutter(c)))continue;
                if((c.nearBody>=0&&c.nearBody<=2)&&(s.id&colonies::walkCycle))continue;
                if(c.nearBody==1&&colonies::walking(colonies::guest(c,s)))continue;
            }
            Axes start=Axes::from(p,point(s.forward),point(s.up));
            if(peerLens(c,s)){
                const double z=std::max(0.,p.dp(f));
                outpost.launch(start,s.id,screen::radius(c,2.4,z)>1.,screen::radius(c,.48,z)>1.,true);
            }else outpost.launch(start,s.id,distance<343,distance<86,true);
        }
        // The worker aperture only limits primary hits. A hull outside a
        // region can still be a shadow caster, a reflected object or the
        // shared light chart origin for another visible vessel.
        outpost.addFleet(c,{0,c.w,0,c.h});
        if(outpost.docked&&!carrier&&!station){
            // The nearest escort group supplies the shared shadow and
            // transport origin, including every off-screen constituent.
            carrier=true;
            hub=frame.base=outpost.focus;
            convoyStep=outpost.chart;
            cityRadius=outpost.cityRadius;
            if(outpost.nearestTrack&&outpost.nearest<7400.)lamps.port(outpost.quay,outpost.nearestTrack->half,*outpost.nearestTrack,c.preciseTime());
        }
        solids=std::move(outpost.parts);
        // A region that cannot see any primary hull surface cannot
        // consume an orbital bounce or a hull shadow. Test the exact
        // same box projection before indexing every object for lighting.
        if((solids.size()>=256||!skies)&&std::none_of(solids.begin(),solids.end(),
            [&](const Form& q){return add(q,true);}))return;
        visible=true;
        illuminate();
        if(wait)complete();
    }
#else
    ;
#endif
    void illuminate(){
        Hands::make(lighting,[&](){prepareLight();});
    }
    void prepareLight(){
        const auto& c=camera;
        const Pt hub=frame.base;
        // Build the physical planet probe on the camera's own thread,
        // only after a primary surface can reach this worker.
        if(!skies)skies=std::make_unique<PlanetLight>(c);
        parallel=umbra::active()&&solids.size()>=256;
        if(!parallel){
            obstruction();
            if(visible)project();
            indexes();
        }
        if(parallel&&carrier&&split()&&hub.size()<shadowReach()&&(!c.count||hub.size()<12600.)){
            // Pull only those caster lists addressed by actual receivers.
            // Rays outside this aperture still trace the complete tree.
            deferred=(Watch::staging()&4)&&::ephemeris::enabled()&&paths::active()&&umbra::DayChart::tileSize();
            if(deferred){
                primary.sourceOrder=true;
                primary.prepare(occult,traffic,solids,{broad.a,broad.b,broad.light,chartCenter(hub)},grid(),chartStep(),-1.62);
            }else occult.divide(solids,{broad.a,broad.b,broad.light,chartCenter(hub)},grid(),chartStep());
            double t=shadowWeight(hub.size());
            occult.extent=float(t*t*(3.-2.*t));
            occult.relative=true;
        }
        // The two ray subtrees consume the same root partition. This
        // changes neither near-surface hits nor material tie-breaking.
        paired=(occult.pieces||deferred)&&solids.size()>2048&&paths::active();
        tasks=(parallel?leading():broad.rows.size()+fine.rows.size())+(visible?(bins.size()+page-1)/page:0);
    }
    // Centre the moving projection on the physical midpoint. Both hulls
    // fit even when their full 3.78 km separation is normal to the star.
    Pt chartCenter(Pt hub)const{
        if(convoyStep)return hub;
        return ::ephemeris::enabled()?(hub+kalyx(hub).base)*.5:hub+broad.a*1010;
    }
    // Double the lateral cell count only on the orbital fleets.
    // Halving the metre spacing preserves the exact outer extent and
    // penumbra support while separating neighbouring berth mechanics.
    bool preciseGrid()const{
        static const bool fine=[](){
            const char* p="1";
            return !p||(p[0]=='1'&&!p[1]);
        }();
        return fine&&convoyStep>0.;
    }
    // Chart resolution controls list length only. The signed planes,
    // analytic silhouette and source penumbra are queried per receiver.
    unsigned grid()const{return cityRadius?192u:preciseGrid()?1024u:carrier?512u:320u;}
    double shadowReach()const{return cityRadius?cityRadius*42.:61000.;}
    double shadowWeight(double d)const{
        return std::clamp((shadowReach()-d)/(cityRadius?cityRadius*18.:27500.),0.,1.);
    }
    double chartStep()const{
        if(cityRadius)return cityRadius*2.52/grid();
        if(convoyStep)return preciseGrid()?convoyStep*.5:convoyStep;
        return carrier?(::ephemeris::enabled()?12.85:8.53):7.1712;
    }
    unsigned leading()const{return (occult.pieces?2+umbra::Table::sectors:3)+unsigned(paired);}
    void indexes(){
        const auto& c=camera;
        if(paths::active()){
            if(paired)traffic.upper=&other;
            traffic.build(solids,false,paired?&sector:nullptr);
            if(station||carrier){
                pane.crop((aperture.x0-.5*c.w-4)/zoom,(aperture.x1-.5*c.w+4)/zoom,
                          (.5*c.h-aperture.y1-4)/zoom,(.5*c.h-aperture.y0+4)/zoom);
                pane.enable(traffic,solids,f,r,u);
            }
            map.prepare(c,f,u,r,frame.base);
            rays={nullptr,&traffic,V(0),&nearby,&occult};
            rays.pigment=[](int skin){
                unsigned i=unsigned(skin)&63;
                if(i>=std::size(properties))return Vec{.19f,.19f,.19f};
                Vec c=properties[i].color;
                float a=1.f-properties[i].metal;
                return Vec{a*c.x*c.x,a*c.y*c.y,a*c.z*c.z};
            };
            const bool inset=cityRadius>0.&&umbra::active()&&umbra::DayChart::tileSize()&&
                frame.base.size()<cityRadius*1.26+6.25*zoom;
            if(inset)rays.moving=inbound.bind(occult,traffic,solids,broad,occult.sunAngle,zoom,cityRadius);
            if(umbra::binaryLight()&&umbra::active()&&!solids.empty()){
                int body=c.nearBody>=0?c.nearBody : ::ephemeris::body();
                const auto sun=::ephemeris::at(body,yard::shutter(c));
                if(sun.amberFlux<=0.)return;
                SunField fill;
                fill.aim({sun.amber.x,sun.amber.y,sun.amber.z});
                dawn.sunAngle=mobile.sunAngle=sun.amberAngle;
                Pt hub=frame.base;
                double range=hub.size();
                if((station||carrier)&&range<shadowReach()){
                    Pt center=carrier?chartCenter(hub):hub;
                    hullCompanion.prepare(dawn,traffic,solids,{fill.a,fill.b,fill.light,center},
                                          grid(),chartStep(),-1.62);
                    double t=shadowWeight(range);
                    dawn.extent=float(t*t*(3.-2.*t));
                    dawn.relative=true;
                    rays.secondary=inset?companion.bind(dawn,traffic,solids,fill,dawn.sunAngle,zoom,cityRadius):&dawn;
                }
                if(c.count&&(!dawn.side||range>=(carrier?12600.:10500.))){
                    peerCompanion.prepare(mobile,traffic,solids,{fill.a,fill.b,fill.light,{}},640,.638,-.253);
                    mobile.margin=18;
                    rays.mobile=&mobile;
                }
            }
        }
    }
    void obstruction(){
        const auto& c=camera;
        auto hub=frame.base;
        if(umbra::active()){
            // The broad field stays resolved over the whole arrival.
            // Retire it only once the station spans a few dozen pixels.
            // This changes radiance smoothly without desynchronizing views.
            double range=hub.size();
            if((station||carrier)&&range<shadowReach()){
                if(carrier)occult.build(solids,{broad.a,broad.b,broad.light,chartCenter(hub)},grid(),chartStep(),-1.62);
                else occult.build(solids,{broad.a,broad.b,broad.light,hub},grid(),chartStep(),-1.62);
                double t=shadowWeight(range);
                occult.extent=float(t*t*(3.-2.*t));
                occult.relative=true;
            }
            if(c.count&&(!occult.side||range>=(carrier?12600.:10500.)))
                nearby.build(solids,{broad.a,broad.b,broad.light,{}},640,.638,-.253,18);
        }else{
            if(convoyStep&&hub.size()<12600.)broad.build(solids,hub,2048,4./convoyStep);
            else if(carrier&&hub.size()<12600.)broad.build(solids,hub+broad.a*1010,2048,.47);
            else if(station&&hub.size()<10500.)broad.build(solids,hub,1536,.8);
            if((station&&hub.size()<1100.)||c.count)fine.build(solids,{0,0,0},672,4.);
        }
    }
    void project(){
        strategy=slim();
        const auto& models=source?source->solids:solids;
        pieces.reserve(models.size());limits.reserve(models.size());ranges.reserve(models.size());
        distances.reserve(models.size());
        for(const auto& q:models)add(q);
        std::sort(ranges.begin(),ranges.end(),[&](const Range& a,const Range& b){
            float x=pieces[a.id].first,y=pieces[b.id].first;
            return x==y?a.id<b.id:x<y;
        });
    }
    // A row of visibility cells uses a compact offset table. Sort the
    // objects once, then stream them into already ordered local lists.
    // The local depth key also accounts for tilted hulls near the eye.
    void assign(int first,int last){
        int y0=std::max(first,aperture.y0/ch);
        int y1=std::min(last,(aperture.y1+ch-1)/ch);
        if(y0>=y1)return;
        constexpr int width=256;
        std::array<std::array<unsigned,width>,page> pointers{};
        std::array<std::array<float,width>,page> scale;
        for(const auto& a:ranges){
            int top=std::max(a.top,first),end=std::min(a.bottom+1,last);
            for(int y=top;y<end;++y){
                int l,r;
                if(!a.clip(y,l,r,tangents))continue;
                auto& at=pointers[y-first];
                at[l]++;
                if(r+1<nx)at[r+1]--;
            }
        }
        for(int y=first;y<last;y++){
            auto& at=pointers[y-first];
            auto& row=bins[y];
            unsigned count=0,total=0;
            for(int x=0;x<nx;x++){
                count+=at[x];
                at[x]=total;
                if(count)spans[y][x>>6]|=uint64_t(1)<<(x&63);
                if(count)scale[y-first][x]=lens.length(x,y);
                row.offset[x]=total;
                total+=count;
            }
            row.offset[nx]=total;row.flat.resize(total);
        }
        for(const auto& a:ranges){
            int top=std::max(a.top,first),end=std::min(a.bottom+1,last);
            for(int y=top;y<end;y++){
                int l,r;
                if(!a.clip(y,l,r,tangents))continue;
                auto& p=pointers[y-first];
                auto out=bins[y].flat.data();
                const auto& d=distances[a.id];
                float near=limits[a.id].oriented;
                for(int k=l;k<=r;++k){
                    auto lower=d.distance(k,y,scale[y-first][k]);
                    out[p[k]++]={a.id,std::max(near,lower)};
                }
            }
        }
        for(int y=first;y<last;y++){
            auto& row=bins[y];
            for(int x=0;x<nx;x++){
                float lower=1.e30f;
                for(unsigned j=row.offset[x+1];j>row.offset[x];){
                    auto& cell=row.flat[--j];
                    if(cell.start<=lower){
                        lower=cell.start;
                        cell.index|=Cell::least;
                    }
                }
            }
        }
    }
    HabitatWait completion;
    // Reuse the renderer's own worker threads. Each stripe has a single
    // writer. The first caller can finish alone if no other thread joins.
    void complete(){
        if(!visible)return;
        if(source)source->completeModel();
        completeModel();
    }
    void completeModel(){
        if(done.load(std::memory_order_acquire)==tasks)return;
        for(;;){
            unsigned job=next.fetch_add(1,std::memory_order_relaxed);
            if(job>=tasks)break;
            if(parallel){
                // All prepasses read the same immutable solids. Buckets
                // depend only on projected bounds. A single thread can
                // complete every task in order without waiting.
                if(job==0){if(occult.pieces)occult.construct(0,solids);else if(!deferred)obstruction();}
                else if(job==1){
                    if(visible)project();
                    projected.store(true,std::memory_order_release);
                    completion.publish();
                }else if(job==2)indexes();
                else if(job==3&&paired)other.build(solids,false,&sector,true);
                else if(job<leading())occult.construct(job-2-unsigned(paired),solids);
                else{
                    completion.until(projected,true);
                    int y=int(job-leading())*page;
                    assign(y,std::min(int(bins.size()),y+page));
                }
            }else if(job<broad.rows.size())broad.batch(solids,job);
            else if((job-=broad.rows.size())<fine.rows.size())fine.batch(solids,job);
            else{
                int y=(job-fine.rows.size())*page;
                assign(y,std::min(int(bins.size()),y+page));
            }
            if(done.fetch_add(1,std::memory_order_acq_rel)+1==tasks){
                completion.publish();
                return;
            }
        }
        completion.until(done,tasks);
    }
    bool add(const Form& q,bool probe=false){
        Pt origin=q.mid;
        double range=origin.dp(f);
        const Pt a=q.u*q.half.x,b=q.v*q.half.y,c=q.w*q.half.z;
        const double radius=q.half.size();
        if(range+radius<.018)return false;
        if(radius*zoom<.237*range&&(!radial||
           radius*zoom<.237*(radial*(origin.size()-radius)-radius)))return false;
        auto half=[&](Pt d){return std::abs(d.dp(a))+std::abs(d.dp(b))+std::abs(d.dp(c));};
        double x=origin.dp(r),y=origin.dp(u),w=half(r),h=half(u),dz=half(f);
        if(range+dz<.018)return false;
        int left=0,right=camera.w-1,top=0,bottom=camera.h-1;
        auto bounds=[&](double center,double width,int extent,int& lo,int& hi){
            double z1=std::max(.01,range-dz),z2=range+dz;
            double low=.5*extent+zoom*(center-width)/(center-width>0?z2:z1);
            double high=.5*extent+zoom*(center+width)/(center+width>0?z1:z2);
            lo=int(std::clamp(low-1.,0.,double(extent)));hi=int(std::clamp(high+1.,-1.,double(extent-1)));
        };
        bounds(x,w,camera.w,left,right);
        bounds(-y,h,camera.h,top,bottom);
        if(!aperture.limit(left,right,top,bottom))return false;
        if(probe)return true;
        unsigned i=unsigned(pieces.size());
        pieces.emplace_back(q,Pt{0,0,0});
        const auto& prop=pieces.back();
        float near=prop.first;
        if(strategy&1){
            auto rim=[](double t,double h){double r=std::max(0.,std::abs(t)-h);return r*r;};
            double d=std::sqrt(rim(origin.dp(q.u),q.half.x)+rim(origin.dp(q.v),q.half.y)+rim(origin.dp(q.w),q.half.z));
            near=std::max(near,float(d-.041-2.e-5*(d+radius)));
        }
        limits.push_back({prop.first,near});
        Range interval{i,left/cw,right/cw,top/ch,bottom/ch};
        // The narrow cone follows the longest projected axis. For a
        // linear form u, u(screen)-u(centre) has numerator bounded by
        // the sum of the three support radii. Its smallest possible
        // positive perspective denominator is range-dz. Keep the old
        // enclosure near the eye plane or on very small projections.
        if((strategy&6)&&range-dz>.025&&(bottom-top)>6&&(right-left)>12){
            const auto eye=[&](Pt d){return Pt{d.dp(r),-d.dp(u),d.dp(f)};};
            const auto A=eye(a),B=eye(b),C=eye(c);
            const Pt o{x,-y,range};
            const double scale=zoom/range;
            const double expand=zoom/(range-dz);
            const double guard=1.75+2.e-6*(zoom+radius*expand);
            const auto span=[&](double slope,Pt axis){
                return guard+expand*(std::abs(A.x*axis.x+A.y*axis.y-A.z*slope)+
                   std::abs(B.x*axis.x+B.y*axis.y-B.z*slope)+std::abs(C.x*axis.x+C.y*axis.y-C.z*slope));
            };
            const auto mid=Pt{.5*camera.w+o.x*scale,.5*camera.h+o.y*scale,0.};
            if(strategy&2){
                double dx=span(x/range,{1,0,0}),dy=span(-y/range,{0,1,0});
                if(dx<1.e7&&dy<1.e7&&std::abs(mid.x)+std::abs(mid.y)<1.e7){
                    interval.left=std::max(interval.left,int(mid.x-dx)/cw);
                    interval.right=std::min(interval.right,int(mid.x+dx)/cw);
                    interval.top=std::max(interval.top,int(mid.y-dy)/ch);
                    interval.bottom=std::min(interval.bottom,int(mid.y+dy)/ch);
                }
            }
            if((strategy&4)&&interval.right>interval.left&&interval.bottom>interval.top){
                const auto axis=q.half.x>q.half.z?(q.half.x>q.half.y?A:B):(q.half.z>q.half.y?C:B);
                const auto facing=axis*range-o*axis.z;
                if(std::abs(facing.x)<32.*std::abs(facing.y)){
                    const auto m=facing.x/facing.y;
                    double radius=span((o.x-o.y*m)/range,{1.,-m,0.})+guard*std::abs(m);
                    double centre=mid.x-m*mid.y;
                    if(std::abs(centre)+radius<1.e6){
                        interval.slope=float(m*ch/cw);
                        interval.a=float((centre+std::min(0.,m*ch)-radius)/cw);
                        interval.b=float((centre+std::max(0.,m*ch)+radius)/cw);
                    }
                }
            }
        }
        // The extra setup is useful only on multi-cell projections.
        if((interval.right-interval.left+1)*(interval.bottom-interval.top+1)>=12){
            interval.fences=tangents.shape<cw,ch>(camera,r,u,f,zoom,prop);
            distances.emplace_back(lens,prop);
        }else distances.emplace_back();
        ranges.push_back(interval);
        return true;
    }
    void cover(uint64_t* occupied,int y)const{
        for(int k=0;k<4;k++)occupied[k]|=spans[y/ch][k];
    }
    static bool sameView(const Camera& camera,const Camera& c){
        auto eq=[](Vec a,Vec b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
        if(c.count!=camera.count||!eq(c.pos,camera.pos)||c.nearBody!=camera.nearBody)return false;
        for(int i=0;i<c.count;i++){
            const auto& guest=c.ships[i];const auto& prior=camera.ships[i];
            if(guest.id!=prior.id||!eq(guest.pos,prior.pos)||!eq(guest.forward,prior.forward)||!eq(guest.up,prior.up))return false;
        }
        // The hull stays at the same dynamical time while its illumination
        // can move. Both the precise and rounded shutter must agree.
        if(::ephemeris::enabled()){
            const auto prior=::ephemeris::solarFrame(camera);
            const auto incoming=::ephemeris::solarFrame(c);
            if(prior.offset!=incoming.offset||prior.rate!=incoming.rate)return false;
        }
        return camera.time==c.time&&camera.preciseTime()==c.preciseTime()&&eq(camera.motion(),c.motion())&&
               camera.w==c.w&&camera.h==c.h&&camera.tanHalf==c.tanHalf&&
               eq(camera.forward,c.forward)&&eq(camera.up,c.up)&&eq(camera.right,c.right)&&
               camera.nearEye[0]==c.nearEye[0]&&camera.nearEye[1]==c.nearEye[1]&&camera.nearEye[2]==c.nearEye[2];
    }
    bool matches(const Camera& c)const{return observer==::ephemeris::body()&&aperture.contains(colonies::workerFrame.cover(c.w,c.h))&&sameView(camera,c);}
    IN_YARD static std::shared_ptr<const Exposure> get(const Camera& c)
#ifdef PART_YARD
    {
        if(c.w<32||c.h<24||c.w>4096||c.h>8192||c.tanHalf<=0||!potential(c))return {};
        // Only the camera key is published under the shared lock. Four
        // pilots can generate their hulls simultaneously. All workers on
        // the same camera share one immutable list and its task counters.
        struct Shutter {
            momentshared::Team assemble;
            std::shared_ptr<Exposure> model;
        };
        struct Ticket {
            Camera camera;
            std::shared_ptr<Shutter> scene;
            int observer=::ephemeris::body();
            colonies::Aperture aperture;
            momentshared::Team init;
            std::shared_ptr<Exposure> value;
            explicit Ticket(const Camera& c):camera(c),aperture(colonies::workerFrame.cover(c.w,c.h)){}
        };
        static std::array<std::shared_ptr<Ticket>,5> cache;
        static std::mutex lock;
        static unsigned next=0;
        static thread_local std::weak_ptr<Exposure> recent;
        if(auto p=recent.lock();p&&p->matches(c))return p;
        std::shared_ptr<Ticket> pending,retired;
        const auto window=colonies::workerFrame.cover(c.w,c.h);
        {
            std::lock_guard<std::mutex> hold(lock);
            std::shared_ptr<Shutter> same;
            for(auto& p:cache)if(p&&p->observer==::ephemeris::body()&&sameView(p->camera,c)){
                if(p->aperture.contains(window)){pending=p;break;}
                if(sharing())same=p->scene;
            }
            if(!pending){
                pending=std::make_shared<Ticket>(c);
                pending->scene=same?std::move(same):std::make_shared<Shutter>();
                auto& slot=cache[next++%cache.size()];
                retired=std::move(slot);slot=pending;
            }
        }
        retired.reset();
        Hands::make(pending->init,[&](){
            // The first worker admitted to the ticket may require a
            // narrower window than the thread that published it.
            auto& lens=*pending->scene;
            Hands::make(lens.assemble,[&](){
                lens.model=pending->value=std::make_shared<Exposure>(pending->camera,false,pending->aperture);
            });
            if(!pending->value)
                pending->value=std::make_shared<Exposure>(pending->camera,false,pending->aperture,lens.model);
        });
        auto q=pending->value;
        q->complete();
        recent=q;
        return q;
    }
#else
    ;
#endif
    F visibility(V hit,V n,F footprint)const{
        const auto& shared=inbound.local.side?inbound.local:occult;
        if(nearby.side){
            F v=nearby.visibility(hit,n,footprint);
            if(!shared.side||!any(v>0))return v;
            return lo(v,shared.visibility(hit,n,footprint));
        }
        if(shared.side)return shared.visibility(hit,n,footprint);
        return fine.visibility(hit,n,broad.visibility(hit,n));
    }
    IN_YARD void draw(int x,int y,V d,F width,V& color,F& depth)const
#ifdef PART_YARD
    {
        auto group=list(x,y);
        if(group.empty())return;
        Surface s(depth*1.e6f);
        for(auto id:group){
            if(!any(s.t>id.start)){
                if(id.index&Cell::least)break;
                continue;
            }
            s.sample<true,false,false,true>(pieces[id],d);
        }
        auto hit=s.skin>0;
        if(!any(hit))return;
        F t=mask(s.t,hit);
        const auto& world=source?*source:*this;
        V lit=Finish{*world.skies,&world.rays,&world.map,x,y,1.f,&world.lamps}.shade(
            s,d,width*t,world.visibility(d*t,unitOrZero(s.n),width*t));
        color=sel(hit,lit,color);
        depth=sel(hit,t*1.e-6f,depth);
    }
#else
    ;
#endif
};
}
