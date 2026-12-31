#pragma once
#include "parts.hpp"
#include "spindle-view.hpp"
#include "habitat-page-projection.hpp"
#include "habitat-footfall.hpp"
#include "habitat-glaze.hpp"
#include "habitat-apertures.hpp"
#include "habitat-photocell.hpp"
#include "habitat-scatter.hpp"
#include "city-fabric.hpp"
#include "city-lights.hpp"
#include "city-return.hpp"
#include "city-commute.hpp"
#include "breakwater.hpp"
#include "foliage-light.hpp"

namespace peri::foliage { struct Layers; }
namespace peri::metropolis {
struct Skyline {
    using Pt=colonies::Pt;
    using Aperture=colonies::Aperture;
    using Surface=colonies::Surface;
    using Range=yard::paths::Range;
    using Motion=spindle::Vec;
    using Atlas=paging::Atlas;
    using Library=paging::Library;
    static constexpr int cw=16,ch=8;
    static bool enabled(){
        static const bool result=[](){
            const char* v="1";
            return v&&*v=='1'&&!v[1];
        }();
        return result;
    }
    static unsigned receiver(){
        static const unsigned mode=[]{
            const char* p=std::getenv("PERI_FABRIC_GROUND");
            return p?unsigned(std::atoi(p)&15):3u;
        }();
        return mode;
    }
    static Pt point(Motion p){return {p.x,p.y,p.z};}
    static Pt local(int id,Motion p){
        return id==2?Pt{p.x,spindle::span-p.y,-p.z}:point(p);
    }
    static yard::Axes coordinate(int id){
        auto up=point(spindle::up)*(id==2?-1.:1.);
        Pt anchor=point(spindle::global({0,id==2?spindle::span:0.,0}))*1.e-6-colonies::point(world[id].pos);
        return {anchor,point(spindle::side),up,point(spindle::pole)*(id==2?-1.:1.)};
    }
    static const Library& get(int id){
        if(id==2){
            static const Library lunar(districtLots(2),2);
            static const bool trained=metro::prepareBerths(lunar.index,2);
            (void)trained;
            return lunar;
        }
        static const Library sea(districtLots(0),0);
        static const bool trained=metro::prepareBerths(sea.index,0);
        (void)trained;
        return sea;
    }
    struct Tile {
        unsigned id;
        Range box;
        Vec origin;
        float first;
        float coarse;
        int left,right,top,bottom;
    };
    Camera camera;
    int body,nx,ny;
    double zoom;
    Pt eye,r,u,f;
    Aperture aperture;
    // The local chart, dynamic geometry, stellar visibility and receiver
    // lighting depend on position and shutter. Each lens retains its
    // own projected tiles and primary rays. The angular fallback builds
    // a camera-space map, so keep its ownership local to a single lens.
    // A practical's diffuse return depends on that light and the finished
    // scene only. Trace contiguous intervals in parallel. Concatenate in
    // source order so the same patch indices and all floating reductions
    // survive arbitrary worker counts and arrival times.
    struct Returns {
        struct Run {
            std::once_flag traced;
            LampReturn result;
        };
        static constexpr size_t group=4;
        std::unique_ptr<Run[]> runs;
        size_t count=0;
        std::atomic<size_t> next{0};
        std::once_flag published;
        void begin(Passage& field,bool coast,const yard::paths::Scene& fallback){
            auto& lights=field.lights;
            size_t n=lights.bulbs.size();
            if(n<2*group||!field.scene.ready()){
                lights.reflected.prepare(lights.bulbs,field.scene.ready()?field.scene:fallback,bouncePigment,coast);
                return;
            }
            count=(n+group-1)/group;
            runs=std::make_unique<Run[]>(count);
        }
        __attribute__((noinline)) void finish(Passage& field,bool coast){
            if(!count)return;
            auto& lights=field.lights;
            auto run=[&](size_t k){
                auto& job=runs[k];
                std::call_once(job.traced,[&]{
                    job.result.prepare(lights.bulbs,field.scene,bouncePigment,coast,k*group,group);
                });
            };
            for(;;){
                size_t k=next.fetch_add(1,std::memory_order_relaxed);
                if(k>=count)break;
                run(k);
            }
            std::call_once(published,[&]{
                size_t total=0;
                for(size_t k=0;k<count;k++){
                    run(k);
                    total+=runs[k].result.patches.size();
                }
                auto& dst=lights.reflected;
                dst.patches.reserve(total);
                dst.address.reserve(lights.bulbs.size()+1);
                for(size_t k=0;k<count;k++){
                    auto& src=runs[k].result;
                    unsigned base=unsigned(dst.patches.size());
                    for(size_t j=0;j+1<src.address.size();j++)dst.address.push_back(base+src.address[j]);
                    dst.patches.insert(dst.patches.end(),src.patches.begin(),src.patches.end());
                    src={};
                }
                dst.address.push_back(unsigned(total));
            });
        }
    };
    struct Transport {
        Vec direction;
        yard::Axes axes;
        std::shared_ptr<const conurbation::Book> library;
        Atlas atlas;
        paging::Sun white,red;
        yard::paths::Scene rays;
        yard::paths::BounceMap map;
        std::unique_ptr<yard::PlanetLight> sky;
        Illumination lamps;
        Passage passage;
        Returns reflections;
        std::once_flag control;
        std::unique_ptr<Photocell::Readings> meters;
        metro::RailLight vehicle;
        std::unique_ptr<Camera> offboard;
        bool nightLight=false;
        std::once_flag mobile,daylight,prepared,relit;
        // A rider's outside camera belongs to this lens. Until the board
        // has classified the crew, another lens may only share a frame
        // that is known to have no peer records.
        std::atomic<bool> reusable{false};
        IN_RAIL Transport(int id,const Camera& c,Pt eye,double zoom,const conurbation::Town* town)
#ifdef PART_RAIL
        :
            direction(c.forward),axes(town?town->chart():coordinate(id)),
            library(town?conurbation::book(*town):nullptr),atlas(library?*library:get(id),eye,zoom){
            const int body=id;
            if(Watch::active()){
                if(town){Camera here=c;here.nearBody=body;lamps.occupation.set(here,&axes);}
                else lamps.set(id,c.preciseTime());
                nightLight=lamps.occupation.twilight>.003f;
            }
            if(!c.count)reusable.store(true,std::memory_order_relaxed);
        }
#else
        ;
#endif
        IN_RAIL void move(int body,const Camera& c,Pt eye,double zoom,const conurbation::Town* town)
#ifdef PART_RAIL
        {
            if(town)conurbation::travel(atlas,eye,zoom,c.preciseTime());
            else{
                bool routed=metro::Board::routePolicy()&1;
                atlas.traffic.gather(body,eye,zoom,c.preciseTime(),routed);
                if(c.count)offboard=atlas.traffic.aboard(c,axes,eye,zoom,c.preciseTime(),body);
                atlas.traffic.motors(body,atlas,c.preciseTime());
                vehicle.mount(atlas.traffic,eye,body);
                metro::promenade(atlas.traffic,atlas.city,body,eye,zoom,c.preciseTime());
            }
            if(c.count&&!offboard)reusable.store(true,std::memory_order_release);
        }
#else
        ;
#endif
    };
    const conurbation::Town* town;
    std::shared_ptr<Transport> transport;
    yard::Axes& axes=transport->axes;
    const std::shared_ptr<const conurbation::Book>& library=transport->library;
    Atlas& atlas=transport->atlas;
    paging::Sun& white=transport->white;
    paging::Sun& red=transport->red;
    yard::paths::Scene& rays=transport->rays;
    yard::paths::BounceMap& map=transport->map;
    std::unique_ptr<yard::PlanetLight>& sky=transport->sky;
    Illumination& lamps=transport->lamps;
    Passage& passage=transport->passage;
    metro::RailLight& vehicle=transport->vehicle;
    bool nightLight=transport->nightLight;
    std::vector<std::array<uint64_t,4>> spans;
    std::vector<unsigned> offsets,items;
    std::vector<Tile> tiles;
    lift::CabinLens rolling;
    struct Close {
        std::once_flag prepared;
        std::unique_ptr<paging::PageProjection> projection;
    };
    unsigned nearby=0;
    std::unique_ptr<Close[]> close;
    unsigned carriage=~0u;
    std::once_flag prepared,scattered;
    std::atomic<unsigned> arrivals{0};
    LampScatter wings;
    Skyline(int id,const Camera& c,Pt e,Aperture clip,const conurbation::Town* site=nullptr,
            std::shared_ptr<Transport> common={}):
        camera(c),body(id),nx((c.w+cw-1)/cw),ny((c.h+ch-1)/ch),zoom(.5*c.h/c.tanHalf),
        eye(e),aperture(clip),town(site),
        transport(common?std::move(common):std::make_shared<Transport>(id,c,eye,zoom,site)){
        r=tangent(c.right);u=tangent(c.up);f=tangent(c.forward);
    }
    static bool shareTransport(){
        static const bool result=[](){
            const char* p="1";
            return !p||(p[0]=='1'&&!p[1]);
        }();
        return result&&yard::paths::BounceMap::anchored();
    }
    // The solar control record is outside the active ship list.
    // The raw camera timestamps are compared by both callers.
    bool sameSolar(const Camera& c)const{
        auto a=::ephemeris::solarFrame(camera),b=::ephemeris::solarFrame(c);
        return a.offset==b.offset&&a.rate==b.rate;
    }
    bool sameObserver(const Camera& c,int id,Pt e,const conurbation::Town* site)const{
        // The finite probe table benefits nearby lens directions. Keep
        // opposite-facing views independent so neither can crowd out
        // the other. Compare with the first lens even after eviction.
        auto d=transport->direction;
        return d.x*c.forward.x+d.y*c.forward.y+d.z*c.forward.z>.819152f
            &&transport->reusable.load(std::memory_order_acquire)&&c.count==camera.count&&
              (!c.count||!std::memcmp(c.ships,camera.ships,c.count*sizeof(Ship)))
            &&town==site&&body==id&&camera.preciseTime()==c.preciseTime()&&camera.time==c.time&&sameSolar(c)
            &&camera.w==c.w&&camera.h==c.h&&camera.tanHalf==c.tanHalf
            &&e.x==eye.x&&e.y==eye.y&&e.z==eye.z
            &&camera.nearBody==c.nearBody&&!std::memcmp(c.nearEye,camera.nearEye,sizeof(c.nearEye))
            &&!std::memcmp(&c.pos,&camera.pos,sizeof(Vec));
    }
    Pt tangent(Vec d)const{
        auto p=colonies::point(d);
        return {p.dp(axes.x),p.dp(axes.y),p.dp(axes.z)};
    }
    bool matches(const Camera& c,int id,Pt e,Aperture crop,const conurbation::Town* site=nullptr)const{
        auto same=[](Vec a,Vec b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
        return town==site&&body==id&&camera.count==c.count&&(!c.count||std::memcmp(camera.ships,c.ships,sizeof(c.ships))==0)&&
            camera.preciseTime()==c.preciseTime()&&sameSolar(c)&&camera.w==c.w&&camera.h==c.h&&camera.tanHalf==c.tanHalf
            &&e.x==eye.x&&e.y==eye.y&&e.z==eye.z&&aperture.contains(crop)
            &&same(camera.forward,c.forward)&&same(camera.up,c.up)&&same(camera.right,c.right);
    }
    IN_STREET static std::shared_ptr<const Skyline> prepare(const Camera& c)
#ifdef PART_STREET
    {
        if(!enabled()||!lift::projects(c))return {};
        const auto origin=lift::observer(c);
        int id=origin.y>.5*spindle::span?2:0;
        Pt eye=local(id,origin);
        const conurbation::Town* site=nullptr;
        if(eye.dp(eye)>sqDistance()||eye.y< -4200.||c.nearBody==3||c.nearBody==4){
            if(!(conurbation::policy()&2))return {};
            // Recover the camera in its own planet's frame with one
            // double-precision subtraction. The municipal index excludes
            // every city that could compete for this same local chart.
            int planet=c.nearBody;
            if(planet<0){
                double best=.151;
                for(int k:{0,2,3,4}){
                    auto v=colonies::point(c.pos)-colonies::point(world[k].pos);
                    double gap=std::abs(v.size()-world[k].radius);
                    if(gap<best){best=gap;planet=k;}
                }
            }
            if(planet<0||planet==1||planet>4)return {};
            Pt pos=planet==c.nearBody?Pt{c.nearEye[0],c.nearEye[1],c.nearEye[2]}:
                colonies::point(c.pos)-colonies::point(world[planet].pos);
            if(std::abs(pos.size()-world[planet].radius)>.151)return {};
            site=settlements(planet).nearest(pos.unit());
            if(!site)return {};
            id=planet;
            auto basis=site->chart();
            auto delta=(pos-basis.base)*1.e6;
            eye={delta.dp(basis.x),delta.dp(basis.y),delta.dp(basis.z)};
            if(eye.dp(eye)>sqDistance())return {};
            // Skip a directory lookup only when every possible fragment
            // is beyond the support of the same angular filter. Include
            // topographic relief and the near side of the largest city.
            double corner=c.tanHalf*std::hypot(1.,double(c.w)/c.h);
            double distance=eye.size()-site->power.extent-20100.;
            if(::ephemeris::enabled()&&distance*2.*c.tanHalf>52.*c.h*std::sqrt(1.+corner*corner))return {};
        }
        // Tether transport and its ground, glass and water returns
        // all have zero weight beyond this point. Preserve the wider
        // 128 km exclusion radius for choosing independent towns.
        if(!site&&(retiredCapital(id)||eye.dp(eye)>=126000.*126000.))return {};
        if(id==0){
            // Sample the geodetic port, independent of observer position
            // and of which worker happened to construct the shared atlas.
            Vec root=site?site->up.f():civic::haven::up.f();
            auto wind=airflow::sample(0,root,c.time);
            nimbus::gust(root,c.time,wind);
            float rain=nimbus::water()?nimbus::deposit(V(root),c.time).c.v[0]:0.f;
            float pressure=std::sqrt(wind.u*wind.u+wind.v*wind.v+wind.w*wind.w);
            constexpr auto pole=::ephemeris::polar;
            float axial=float(root.x*pole.x+root.y*pole.y+root.z*pole.z);
            colonies::nursery::flex.set(c.preciseTime(),pressure,rain,axial);
        }else{
            // Crops on the remaining worlds live behind pressure
            // glass. Air circulation is modest and the light cycle is
            // controlled, independent of the exterior dust weather.
            colonies::nursery::flex.set(c.preciseTime(),.827f,0.f,0.f);
        }
        auto crop=colonies::workerFrame.cover(c.w,c.h);
        static thread_local std::weak_ptr<Skyline> current;
        if(auto v=current.lock();v&&v->matches(c,id,eye,crop,site))return v->tiles.empty()&&!(receiver()&3)?nullptr:v;
        static std::mutex guard;
        static std::array<std::shared_ptr<Skyline>,3> cache;
        static unsigned next=0;
        std::shared_ptr<Skyline> view,retired;
        {
            std::lock_guard<std::mutex> hold(guard);
            for(auto& q:cache)if(q&&q->matches(c,id,eye,crop,site)){view=q;break;}
            if(!view){
                std::shared_ptr<Transport> common;
                if(shareTransport()){
                    for(auto& q:cache)if(q&&q->sameObserver(c,id,eye,site)){
                        common=q->transport;
                        break;
                    }
                }
                view=std::make_shared<Skyline>(id,c,eye,crop,site,std::move(common));
                // Keep the new observer available while the stale
                // transport releases its tables and geometry.
                auto& slot=cache[next++%cache.size()];
                if(metro::Board::routePolicy()&2)retired=std::move(slot);
                slot=view;
            }
        }
        distribute(c,view);
        current=view;
        return view->tiles.empty()&&!(receiver()&3)?nullptr:view;
    }
#else
    ;
#endif
    static constexpr double sqDistance(){return 128000.*128000.;}
    double fractionalRange()const{
        if(eye.dp(eye)<=79000.*79000.)return 0.;
        double x=std::min(1.,(std::sqrt(eye.dp(eye))-79000.)/47000.);
        return x*x*(3.-2.*x);
    }
    static __attribute__((noinline)) void distribute(const Camera& c,const std::shared_ptr<Skyline>& view){
        // A lens table and both light-space bases use only the immutable
        // chart. Let arriving workers start those while the first caller
        // places current traffic. Each stage can still finish on one
        // thread. Register the collection helpers before placing vehicles
        // so the first bulb search knows if it can share the same job.
        auto& motion=*view->transport;
        bool assist=Passage::Collection::mode()&&view->nightLight&&yard::paths::active()&&
            (Passage::options()&1)&&Lanterns::active()&&view->passage.collection.assist();
        auto lens=[&]{view->projectLots();};
        auto stars=[&]{std::call_once(motion.daylight,[&]{view->illuminate();});};
        const bool ground=(receiver()&3)!=0;
        unsigned rank=view->arrivals.fetch_add(1,std::memory_order_relaxed);
        if((rank!=0&&rank!=2)||!ground)lens();
        if(rank==2&&ground)stars();
        std::call_once(motion.mobile,[&]{motion.move(view->body,view->camera,view->eye,view->zoom,view->town);});
        if(assist){
            ::ephemeris::Scope scope(view->body,c.preciseTime());
            view->passage.collection.scan(view->atlas);
        }
        // A worker with no primary tile may still see a ground shadow.
        // In the optional no-ground mode, honor the empty-lens return.
        if(ground||!view->tiles.empty()){
            stars();
            std::call_once(motion.prepared,[&]{view->practicals();});
            if(yard::paths::active()&&!view->passage.directory&&view->sky->survey&&Watch::active())
                view->passage.services(view->atlas);
        }
        lens();
        std::call_once(view->prepared,[&]{view->build();});
        if(!view->tiles.empty()||(receiver()&3))view->passage.finish();
        if(!view->tiles.empty()||(receiver()&3))std::call_once(motion.control,[&]{
            auto& field=view->passage;
            if(view->sky&&view->sky->survey&&Watch::active()&&(Passage::options()&1)&&Lanterns::active()&&
               (!field.directory||view->sky->watch.night<.9999f)){
                ::ephemeris::Scope scope(view->body,c.preciseTime());
                auto s=::ephemeris::at(view->body,c.preciseTime());
                auto up=view->axes.y;
                auto elevation=[&](auto v){return up.x*v.x+up.y*v.y+up.z*v.z;};
                auto local=[&](auto v){
                    Pt p{v.x,v.y,v.z};
                    return Pt{view->axes.x.dp(p),up.dp(p),view->axes.z.dp(p)};
                };
                field.circuit=std::make_unique<StreetSupply>(view->atlas,*view->sky->survey,view->sky->watch,
                    local(s.key),local(s.amber),field.lights.exposure,!field.directory);
                motion.meters=std::make_unique<Photocell::Readings>(field,view->rays,*view->sky->survey,
                    elevation(s.key),elevation(s.amber),view->sky->watch.night);
            }
        });
        if((!view->tiles.empty()||(receiver()&3))&&motion.meters){
            ::ephemeris::Scope scope(view->body,c.preciseTime());
            motion.meters->scan(view->passage);
        }
        if(!view->tiles.empty()||(receiver()&3))std::call_once(view->transport->relit,[&]{
            auto& field=view->passage;
            if(motion.meters){
                ::ephemeris::Scope scope(view->body,c.preciseTime());
                Photocell::balance(field,*motion.meters);
                // Sky, foliage and surface probes share cells. Give
                // every broad ray the same direct-light ownership.
                if(!field.directory&&field.get()){
                    view->rays.sampled=1.f;
                    view->rays.publicOnly=true;
                }
            }
            // The controller above needs physical watts. Apply the
            // conversion after balancing. Every near or parcel return,
            // reflected contribution and scattered wing uses exposure.
            field.lights.exposure*=view->lamps.occupation.unitPower;
            if(field.get()&&(Passage::options()&4))
                view->transport->reflections.begin(field,view->body==0,view->rays);
        });
        if(!view->tiles.empty()||(receiver()&3))
            view->transport->reflections.finish(view->passage,view->body==0);
        if(!view->tiles.empty()||(receiver()&3))
        std::call_once(view->scattered,[&]{
            auto& field=view->passage;
            if(field.get()&&field.scene.ready()){
                view->wings.prepare(c.w,c.h,view->zoom,view->r,view->u,view->f,field.lights,field.scene);
                if(!view->wings.field.light.empty())for(int y=0;y<view->ny;y++)for(int x=0;x<view->nx;x++)
                    if(view->wings.occupied(cw*x,ch*y))view->spans[y][x>>6]|=uint64_t(1)<<(x&63);
            }
        });
    }
    // Source-ordered lots often share a street bearing. One projection
    // run owns this state. No geometry survives the run or a camera cut.
    struct Survey {
        const Parcel* previous=nullptr;
        LotIndex::Bearing axis{};
        LotIndex::Bearing at(const Parcel& lot){
            if(!previous||std::memcmp(&previous->yaw,&lot.yaw,sizeof(lot.yaw))){
                previous=&lot;
                axis=LotIndex::bearing(lot.yaw);
            }
            return axis;
        }
    };
    void project(unsigned id,std::vector<Tile>& output,Survey& survey)const{
        auto& lot=atlas.city.lots[id];
        const auto axis=survey.at(lot);
        auto box=LotIndex::oriented(lot,axis);
        Pt d=box.mid-eye,h=box.half;
        auto half=[&](Pt t){return std::abs(t.x)*h.x+std::abs(t.y)*h.y+std::abs(t.z)*h.z;};
        double z=d.dp(f),dz=half(f);
        if(z+dz<.018)return;
        auto bound=[&](double center,double width,int extent,int& lo,int& hi){
            double z1=std::max(.01,z-dz),z2=z+dz;
            double first=.5*extent+zoom*(center-width)/(center-width>0?z2:z1);
            double last=.5*extent+zoom*(center+width)/(center+width>0?z1:z2);
            lo=int(std::clamp(first-1.,0.,double(extent)));hi=int(std::clamp(last+1.,-1.,double(extent-1)));
        };
        int left,right,low,high;
        bound(d.dp(r),half(r),camera.w,left,right);
        bound(-d.dp(u),half(u),camera.h,low,high);
        if(!aperture.limit(left,right,low,high))return;
        float first=float(std::max(0.,d.size()-box.radius-.11));
        output.push_back({id,{(d-h).f(),(d+h).f()},(eye-lot.p).f(),first,atlas.chooseProjected(lot,box,axis).coarse,left/cw,right/cw,low/ch,high/ch});
    }
    // Arrival order must not affect equal-depth ownership. The lot
    // index emits addresses in increasing source order, so the exact
    // nonnegative float distance and the original position make a key.
    struct Projection {
        static constexpr unsigned block=4096,levels=21;
        using Keys=std::vector<uint64_t>;
        struct Run {
            std::once_flag ready;
            Keys keys;
        };
        struct Part {
            std::vector<Tile> tiles;
            Run first;
        };
        struct Level {
            std::atomic<unsigned> next{0};
            std::unique_ptr<Run[]> output;
            unsigned n=0;
        };
        std::once_flag layout,publish;
        std::atomic<bool> done{false};
        std::vector<unsigned> visible;
        std::unique_ptr<Part[]> parts;
        Level steps[levels];
        unsigned last=0;
        static void order(Keys& values){
            if(values.size()<256){
                std::sort(values.begin(),values.end());
                return;
            }
            // Stable byte passes on the depth alone keep the original
            // order at ties. Every local position fits in sixteen bits.
            static_assert(block<65535&&sizeof(float)==4);
            uint16_t count[4][256]{};
            for(auto key:values)for(unsigned b=0;b<4;b++)count[b][uint8_t(key>>(32+b*8))]++;
            Keys spare(values.size());
            for(unsigned b=0;b<4;b++){
                unsigned sum=0;
                for(uint16_t& n:count[b]){
                    if(n==values.size())break;
                    unsigned begin=sum;
                    sum+=n;n=uint16_t(begin);
                }
                if(!sum)continue;
                for(auto key:values)spare[count[b][uint8_t(key>>(32+b*8))]++]=key;
                values.swap(spare);
            }
        }
    } projection;
    Projection::Keys& prepareRun(unsigned level,unsigned k){
        auto& table=projection;
        auto& run=level?table.steps[level].output[k]:table.parts[k].first;
        std::call_once(run.ready,[&](){
            auto& out=run.keys;
            if(level){
                auto& a=prepareRun(level-1,2*k);
                if(2*k+1<table.steps[level-1].n){
                    auto& b=prepareRun(level-1,2*k+1);
                    out.resize(a.size()+b.size());
                    std::merge(a.begin(),a.end(),b.begin(),b.end(),out.begin());
                    Projection::Keys{}.swap(a);Projection::Keys{}.swap(b);
                }else out.swap(a);
                return;
            }
            const unsigned start=k*Projection::block;
            const size_t count=std::min<size_t>(Projection::block,table.visible.size()-start);
            auto& row=table.parts[k].tiles;
            row.reserve(count);
            Survey survey;
            for(unsigned j=0;j<count;j++)project(table.visible[start+j],row,survey);
            out.resize(row.size());
            for(unsigned j=0;j<row.size();j++){
                uint32_t bits;std::memcpy(&bits,&row[j].first,4);
                out[j]=(uint64_t(bits)<<32)|(start+j);
            }
            Projection::order(out);
        });
        return run.keys;
    }
    __attribute__((noinline)) void projectLots(){
        auto& table=projection;
        if(table.done.load(std::memory_order_acquire))return;
        std::call_once(table.layout,[&]{
            atlas.city.visible(eye,r,u,f,camera.w,camera.h,camera.tanHalf,aperture,
                [&](unsigned id){table.visible.push_back(id);});
            if(table.visible.size()<=Projection::block){
                tiles.reserve(table.visible.size());
                Survey survey;
                for(auto id:table.visible)project(id,tiles,survey);
                std::sort(tiles.begin(),tiles.end(),[](const Tile& a,const Tile& b){
                    return a.first==b.first?a.id<b.id:a.first<b.first;
                });
                std::vector<unsigned>{}.swap(table.visible);
                table.done.store(true,std::memory_order_release);
                return;
            }
            unsigned n=unsigned((table.visible.size()+Projection::block-1)/Projection::block);
            table.parts=std::make_unique<Projection::Part[]>(n);
            table.steps[0].n=n;
            while(n>1){
                n=(n+1)/2;
                auto& step=table.steps[++table.last];
                step.n=n;step.output=std::make_unique<Projection::Run[]>(n);
            }
        });
        if(!table.parts)return;
        // A merge acquires both child runs with call_once. A single
        // caller can complete all unfinished work, even after a worker
        // acquires an interval but has to yield before processing it.
        for(unsigned j=0;j<=table.last;j++){
            auto& step=table.steps[j];
            for(;;){
                unsigned k=step.next.fetch_add(1,std::memory_order_relaxed);
                if(k>=step.n)break;
                prepareRun(j,k);
            }
        }
        std::call_once(table.publish,[&]{
            auto& all=prepareRun(table.last,0);
            tiles.reserve(all.size());
            for(auto key:all){
                auto at=unsigned(key);
                tiles.push_back(table.parts[at/Projection::block].tiles[at%Projection::block]);
            }
            for(unsigned j=0;j<table.steps[0].n;j++)std::vector<Tile>{}.swap(table.parts[j].tiles);
            std::vector<unsigned>{}.swap(table.visible);
            Projection::Keys{}.swap(all);
            table.done.store(true,std::memory_order_release);
        });
    }
    void build(){
        if(tiles.empty()&&!(receiver()&3))return;
        // The transfer page is immutable for this shutter. Project only
        // the transient layer containing the occupied car. The street
        // below it and the rest of the city retain their original order.
        if(vehicle.aboard){
            const auto* host=atlas.traffic.closest(eye);
            for(const auto& q:tiles){
                auto* group=atlas.traffic.find(atlas.city.lots[q.id]);
                if(!group||!std::any_of(group->begin(),group->end(),
                    [&](const metro::Unit& actor){return &actor==host;}))continue;
                const auto& page=atlas.get(q.id);
                if(!page.structure)continue;
                // Flexible shoots stay in the standard deferred pass,
                // including a windward miss of the primary hierarchy.
                if(std::any_of(page.mesh.leaves.begin(),page.mesh.leaves.end(),[](const auto& shape){
                    return shape.type>1&&colonies::nursery::leaves(shape.origin);
                }))continue;
                carriage=q.id;
                rolling.build(camera.w,camera.h,zoom,q.origin,r.f(),u.f(),f.f(),{&page.mesh});
                break;
            }
        }
        // The sorted prefix can cover the observer. Preserve all lazy
        // page resolution. A touched structure builds at most one set
        // of primary spans for this particular lens and shutter.
        while(nearby<tiles.size()&&tiles[nearby].first<2048.f)++nearby;
        if(nearby)close=std::make_unique<Close[]>(nearby);
        spans.resize(ny);
        offsets.resize(size_t(nx)*ny+1);
        if(tiles.empty())return;
        // Start each cursor in the next slot. Forward insertion advances
        // the cursor to its cell's exclusive end, exactly where the next
        // cell expects its start. Slot zero is always the zero prefix.
        auto cursor=offsets.begin()+1;
        int left=nx,right=-1,top=ny,bottom=-1;
        for(const auto& q:tiles){
            left=std::min(left,q.left);right=std::max(right,q.right);
            top=std::min(top,q.top);bottom=std::max(bottom,q.bottom);
            for(int y=q.top;y<=q.bottom;y++){
                cursor[y*nx+q.left]++;
                if(q.right+1<nx)cursor[y*nx+q.right+1]--;
            }
        }
        // Cells outside all tiles share their neighbour's prefix. Leave
        // the zero prefix above the first occupied row untouched.
        unsigned total=0;
        for(int y=top;y<=bottom;y++){
            auto row=cursor+y*nx;
            std::fill(row,row+left,total);
            unsigned n=0;
            for(int x=left;x<=right;x++){
                n+=row[x];row[x]=total;total+=n;
                if(n)spans[y][x>>6]|=uint64_t(1)<<(x&63);
            }
            std::fill(row+right+1,row+nx,total);
        }
        std::fill(cursor+(bottom+1)*nx,offsets.end(),total);
        items.resize(total);
        for(unsigned j=0;j<tiles.size();j++){
            const auto& q=tiles[j];
            for(int y=q.top;y<=q.bottom;y++)for(int x=q.left;x<=q.right;x++)items[cursor[y*nx+x]++]=j;
        }
    }
    __attribute__((noinline)) void practicals(){
        if(yard::paths::active()){
            if(nightLight){
                ::ephemeris::Scope scope(body,camera.preciseTime());
                passage.prepare(atlas,sky->watch.night,true);
                if(Lanterns::active()&&(Passage::options()&8))
                    rays.sampled=passage.fade(sky->watch.night);
            }
        }
    }
    IN_STREET void illuminate()
#ifdef PART_STREET
    {
        Camera datum=camera;datum.nearBody=body;
        auto star=::ephemeris::at(body,datum.preciseTime());
        auto aim=[&](auto v){
            Pt n{v.x,v.y,v.z};return Pt{n.dp(axes.x),n.dp(axes.y),n.dp(axes.z)};
        };
        sky=std::make_unique<yard::PlanetLight>(datum,true,&axes);
        rays.eye=V(eye.f());
        if(yard::paths::active()){
            atlas.attach(rays);
            rays.pigment=bouncePigment;
            map.prepare(datum,f,u,r);
            // Rebase in 1024 m multiples, preserving every shared probe
            // location and the signed address range at outer districts.
            if(map.world.cache)map.world.reference=V(float(eye.x-std::remainder(eye.x,1024.)),
                float(eye.y-std::remainder(eye.y,1024.)),float(eye.z-std::remainder(eye.z,1024.)));
        }
        if(yard::umbra::active()){
            auto first=aim(star.key),second=aim(star.amber);
            white.map.chartFade=red.map.chartFade=float(fractionalRange());
            if(star.mainFlux>0.&&first.y>-.074){
                white.prepare(atlas,first,star.mainAngle);rays.fixed=&white.map;
                    // An entire star can be behind the globe for a low receiver,
                    // while the same star is visible on the floor above. Use
                    // the same local datum and finite aperture as the BRDF.
                    if(first.y<.045&&sky&&sky->survey&&sky->survey->site&&
                        (body==0||body==3||body==4)){
                        static const int mode=[](){
                            const char* p="1";
                            return p?std::atoi(p):0;
                        }();
                        using Site=yard::Observatory::Site;
                        white.map.survey=sky->survey->site.get();
                        if(mode==1)white.map.sunlit=[](const void* ctx,V hit){
                            const auto& site=*static_cast<const Site*>(ctx);
                            const int body=site.air.body;
                            V pos=site.position(hit);
                            F r=len(pos);
                            F h=hi(0,r-world[body].radius-radiometry::base(body));
                            V up=pos*(1.f/r);
                            V light=radiometry::beam(body,up,h,dot(up,peri::key()),
                                float(::ephemeris::sun().mainAngle),site.air.seconds);
                            return maxComp(light)>0;
                        };
                        if(mode==2)white.map.sunlit=[](const void* ctx,V hit){
                            return maxComp(static_cast<const Site*>(ctx)->receive(hit).key)>0;
                        };
                    }
            }
            if(yard::umbra::binaryLight()&&star.amberFlux>0.&&second.y>-.074){
                red.prepare(atlas,second,star.amberAngle);rays.secondary=&red.map;
            }
        }
    }
#else
    ;
#endif
    IN_STREET std::array<F,2> groundVisibility(V d,F t,F width,V up,F alpha)const
#ifdef PART_STREET
    {
        unsigned mode=receiver();
        std::array<F,2> energy{F(1),F(1)};
        if(!(mode&3)||(!rays.fixed&&!rays.secondary))return energy;
        auto good=(alpha>0)&(t>0)&(t<.211f);
        if(!any(good))return energy;
        F range=mask(t*1.e6f,good);
        V p=V(eye.f())+axes.local(d)*range;
        V n=sel(good,axes.local(up),V(0));
        F aperture=range*width;
        auto cast=[&](const paging::Sun& source){
            if(mode&4)return source.distant(p,n,aperture,1.f);
            if(mode&8)return source.map.projected(p,n,aperture,1.f);
            return source.map.visibility(p,n,aperture);
        };
        if(rays.fixed&&(mode&1))energy[0]=cast(white);
        if(rays.secondary&&(mode&2))energy[1]=cast(red);
        if(town&&::ephemeris::enabled()){
            auto w=hi(smooth(16.f,52.f,aperture),F(float(fractionalRange())));
            for(auto& star:energy)star=star+(1.f-star)*w;
        }else if(eye.dp(eye)>79000.*79000.){
            const float tail=float(fractionalRange());
            for(auto& star:energy)star=star+(1.f-star)*tail;
        }
        return energy;
    }
#else
    ;
#endif
    static int waterMode(){
        static const int mode=[](){
            const char* p=std::getenv("PERI_WATER_CITY");
            return p?std::atoi(p):0;
        }();
        return mode;
    }
    bool mirrors()const{return waterMode()&&rays.ready()&&body==0;}
#include "ocean-detail.hpp"
    void cover(uint64_t* occupied,int y)const{
        for(int k=0;k<4;k++)occupied[k]|=spans[y/ch][k];
    }
    // Only packets hitting retiring pieces trace a second complete
    // ray. A missed underlying surface still needs the terrain pass.
    // Blend in linear radiance and interpolate reciprocal range so a
    // distant background cannot pull foreground mist across the image.
    __attribute__((noinline)) bool expose(int x,int y,unsigned first,unsigned end,V d,F width,V color,F depth,bool allRequired,
                                        decltype(F(0)<F(1)) blend,F coarse,V& lit,F& t,F& coverage)const{
        V inverse=Atlas::reciprocal(d);
        Surface other(depth*1.e6f);
        colonies::nursery::Ordered under(width);
        other.panels=&under;
        colonies::LeafPass plants;
        F site=-1;
        for(auto j=first;j<end;++j){
            const auto& q=tiles[items[j]];
            if(!any(other.t>q.first))break;
            if(!Atlas::meets(q.box,V(0),inverse,other.t))continue;
            F before=other.t;
            Atlas::primary(atlas.get(q.id,q.coarse>0.f),other,q.origin,d,inverse,plants,1.f);
            if(passage.directory||passage.circuit)site=sel(other.t<before,F(float(q.id)),site);
        }
        auto active=blend;
        auto match=other.skin>0;
        if(allRequired&&any(active&(other.skin<.5f)))return false;
        F a=mask(other.t,match);
        V light=color;
        if(any(active&match)){
            V p=V(eye.f())+d*a;
            F v=rays.visibility(p,unitOrZero(other.n),width*a);
            Glaze finish{body==0,body,sky.get(),&rays,&map,x,y,passage.get()};
            // The revealing lot and the revealed receiver can be in
            // different transitions. Keep the receiver's own service
            // blend, just as on its directly visible face.
            Glaze::Street street{&passage,Passage::along,site,false};
            if(passage.circuit)street.service=Passage::face;
            if(passage.directory||passage.circuit)finish.street=&street;
            V g=finish.shade(other,d,width*a,v);
            if(nightLight)streets(p,unitOrZero(other.n),a,mask(1.f,match),g);
            light=sel(match,g,light);
        }
        F endpoint=sel(match,a,depth*1.e6f);
        // Only the interval newly revealed behind retiring geometry
        // belongs to this branch. Cut each crown at both real surfaces.
        auto revealed=active&(endpoint>t);
        if((plants.count||under.glazed)&&any(revealed)){
            F low=sel(revealed,t,endpoint);
            if(plants.count)plants.resolve(under,d,endpoint,low);
            F range=endpoint*1.e-6f;
            if(under.started||under.glazed)
                garden(under,d,width,light,range,nullptr,x,y,nullptr,low);
        }
        F w=mask(coarse,active);
        lit=sel(active,daylight::root(lit*lit*(1.f-w)+light*light*w),lit);
        t=sel(active,t/hi(1.e-12f,1.f+(t/hi(.001f,endpoint)-1.f)*w),t);
        t=sel(active&(w>.999999f),endpoint,t);
        coverage=sel(match,1.f,1.f-w);
        return true;
    }
    // Receiver-side diffuse return from local sources. The near-field
    // light arrives before weather and is occluded by intervening rain.
    // Never use the skyline camera to select a building's occupation.
    V streetLight(V p,V normal,F t,F seen,bool surfaceOnly=false)const{
        V extra(0);
        const auto* m=town?nullptr:&Municipal::get(body);
        if(m&&!body&&all(seen>0)&&MunicipalReturn::sample(*m,lamps.occupation,p,normal.y,t,
           passage.get()&&(conurbation::policy()&8),surfaceOnly,extra))return extra*lamps.occupation.unitPower;
        for(int i=0;i<int(sizeof(F)/4);i++){
            if(!seen.v[i])continue;
            double x=p.x.v[i],z=p.z.v[i],y=p.y.v[i];
            if(x*x+z*z>32200.*32200.)continue;
            double distance=t.v[i];
            double resolved=passage.get()?conurbation::fraction((96.-distance)/31.):0.;
            Pt s{};
            if(town){
                // Local filaments are traced in Passage. Only add the
                // diffuse return of the remaining surrounding districts.
                s=library->spill(x,z,lamps.occupation)*(.78-.49*resolved);
            }else{
                double ground=body?plan::elevation({x,z})-.5*(x*x+z*z)/spindle::moon:
                    -.5*(x*x+z*z)/spindle::sea;
                double h=std::max(0.,y-ground-26.);
                auto power=m->neighborhood(x,z,h,(conurbation::policy()&8)?resolved:0.);
                s=lamps.radiance(power);
            }
            double receiver=std::clamp(.24-.125*normal.y.v[i],.09,.34);
            double air=(body||surfaceOnly)?0.:.16*(distance/(distance+680.));
            double scale=(receiver+air)/(1.+.62*(s.x+s.y+s.z));
            extra.x.v[i]=float(s.x*scale);
            extra.y.v[i]=float(s.y*scale);
            extra.z.v[i]=float(s.z*scale);
        }
        return extra*lamps.occupation.unitPower;
    }
    void streets(V p,V normal,F t,F seen,V& lit)const{
        if(nightLight)lit=daylight::root(lit*lit+streetLight(p,normal,t,seen));
    }
    static unsigned leafProbe(){
        static const unsigned opt=[]{
            const char* p=std::getenv("PERI_HABITAT_CANOPY");
            return p?unsigned(std::atoi(p)&127):47u;
        }();
        return opt;
    }
    // A pressure sheet can lie in front of a leaf, behind its
    // silhouette, or across both paths. Trace its return once. Carry
    // the same linear transfer to both receivers before air transport.
    struct Laminate {
        F entry,ratio,through;
        V incoming,tint;
        inline V leaves(V source)const{
            auto active=through>0.f;
            if(!any(active))return source;
            V linear=source*source;
            V inner=mix(linear*tint,incoming,ratio);
            V transmitted=sel(through<1.f,mix(linear,inner,through),inner);
            return sel(active,daylight::root(transmitted),source);
        }
        inline V apply(V source,F t)const{
            return sel(entry<t,daylight::root(mix(source*source*tint,incoming,ratio)),source);
        }
    };
    __attribute__((noinline)) bool leaves(const colonies::nursery::Record& leaf,V d,F width,V& color,F& depth,F* illuminated,int x,int y,foliage::Layers* layer,const Laminate* filmLayer=nullptr)const{
        auto hit=(leaf.opacity>.0001f)&(leaf.depth<depth*1.e6f);
        if(!any(hit))return false;
        ::ephemeris::Scope scope(body,camera.preciseTime());
        F t=mask(leaf.depth,hit);
        V ray=d*t,normal=sel(hit,unitOrZero(leaf.n),V(0,1,0));
        V point=V(eye.f())+ray;
        V star=axes.local(key()),second=axes.local(sunlight());
        F mu=dot(normal,star),v=dot(normal,second);
        V face=sel(mu>0,normal,-normal);
        F visible=rays.visibility(point,face,width*t);
        F wet=Graft::water(sky.get(),point,normal);
        V front(0),back(0),film(0);
        // A projected mixture of randomly oriented leaves is visible
        // on both sides. Integrate |n.L| under a cosine-weighted normal
        // distribution. Its odd part is exactly 2/3 of the mean cosine.
        // Keep the true oriented normal for a resolved blade.
        auto faceLight=[&](F cosine){
            F q=sq(cosine);
            F even=.42441f+q*(.20937f+.03289f*q);
            return mix(hi(0.f,cosine),.5f*even+cosine*(1.f/3.f),leaf.unresolved*.61f);
        };
        if(sky&&sky->survey){
            auto& field=*sky->survey;
            V keyLight=field.main,fill=field.rim;
            unsigned level=leafProbe();
            if((level&1)&&field.site){
                // The center of a city and a leaf in a distant district
                // can be under entirely different weather.
                auto source=field.site->receive(point);
                keyLight=source.key;fill=source.secondary;
            }
            if((level&2)&&(rays.secondary||rays.mobile)&&any(hit&(maxComp(fill)>0)))
                fill=fill*rays.companion(point,sel(v>0,normal,-normal),width*t);
            V beam=keyLight*visible;
            V lit=field.ambient(normal),through=field.ambient(-normal);
            if(rays.ready()&&map.cache&&(level&12)){
                V a(0),b(0);
                auto shade=[&](const Surface& child,V ray,F width,F shade,const yard::paths::Contact* contact){
                    return Glaze{body==0,body,sky.get()}.shade(child,ray,width,shade,true,contact);
                };
                F need=mask(1.f,hit);
                if((level&48)&&map.world.shelter.data){
                    auto& world=map.world;
                    int power=(level&64)?0:1;
                    F footprint=need*smooth(146.f,72.f,t);
                    if(level&32){
                        world.shelter.tissue(point,normal,footprint,world.reference,rays,field,shade,power,a,b);
                    }else{
                        a=world.shelter.gather(point,normal,footprint,world.reference,rays,field,shade,power);
                        b=world.shelter.gather(point,-normal,footprint,world.reference,rays,field,shade,power);
                    }
                }else{
                    if(level&4)a=map.query(x,y,point,normal,rays,field,shade,nullptr,need,F(0));
                    if(level&8)b=map.query(x,y,point,-normal,rays,field,shade,nullptr,need,F(0));
                }
                if(level&4)lit=radiometry::positiveLight(lit+a);
                if(level&8)through=radiometry::positiveLight(through+b);
            }
            // Same incident exposure and display shoulder as the
            // surrounding walls. The water film reflects real stars
            // only. Shield it when the lamina is fully backlit.
            front=(lit*.91f+beam*faceLight(mu)+fill*faceLight(v))*1.41f;
            back=(through*.86f+beam*faceLight(-mu)+fill*faceLight(-v))*1.41f;
            if(any(hit&(wet>.001f)&(leaf.unresolved<1.f))){
                auto highlight=[&](V light,F cosine){
                    V halfway=unitOrZero(light-d);
                    return sq(pow16(sat(dot(normal,halfway))))*sat(cosine);
                };
                F gloss=wet*wet*(1.f-leaf.unresolved)*.22f;
                film=(beam*highlight(star,mu)+fill*highlight(second,v))*gloss;
            }
        }else{
            V beam=radiometry::primary()*visible*smooth(-.004f,.02f,star.y);
            V fill=radiometry::amber()*smooth(-.004f,.02f,second.y);
            front=beam*faceLight(mu)+fill*faceLight(v);
            back=beam*faceLight(-mu)+fill*faceLight(-v);
        }
        if(passage.get()&&!passage.lights.bulbs.empty()){
            auto lamp=passage.lights.incident(ray,normal,rays);
            front=front+lamp.front*1.59f;
            back=back+lamp.back*1.59f;
        }
        if(nightLight){
            // Return from the lit street and occupied windows reaches
            // the two surfaces through the same tissue as a point lamp.
            // Keep the true range for the hand-off from municipal
            // spill to local bulbs. Air is applied after the cuticle.
            V civic=streetLight(point,normal,t,mask(1.f,hit),true);
            front=front+civic*2.7f;
            back=back+civic*1.67f;
        }
        V pigment=Graft::pigment(leaf.tone,wet);
        F wax=(.138f+.181f*wet)*(1.f-.47f*leaf.unresolved);
        V display=displayMetal(foliage::respond(pigment,normal,-d,front,back,wet,wax)+film);
        if(filmLayer)display=filmLayer->leaves(display);
        F w=mask(leaf.opacity,hit);
        F near=t*1.e-6f;
#ifdef PERI_RECEIVER_SPLIT
        // Haze and extinction belong to the two actual paths. Save
        // both until the weather pass, including the sky sentinel.
        if(layer)layer->urban(color,depth,illuminated?*illuminated:F(0),display,near,w);
#else
        (void)layer;
#endif
        color=sel(hit,daylight::root(mix(color*color,display*display,w)),color);
        depth=sel(hit,near,depth);
        if(illuminated)*illuminated=*illuminated+(1.f-*illuminated)*w;
        return true;
    }
    // The railway cabin and the winter garden sample the same return,
    // including the actual moving city and the adjacent pressure ribs.
    __attribute__((noinline)) V glassReturn(F width,V at,V reflection,F t,decltype(F(0)<F(1)) active)const{
            V start=rays.eye+at+reflection*.0021f;
            Surface reflected(mask(14000.f,active));
            F fade=rays.trace<true>(reflected,start,reflection);
            V outside=sky->survey->lookup(reflection);
            auto view=[&](const Surface& target){
                auto valid=active&(target.skin>0);
                if(!any(valid))return outside;
                F a=mask(target.t,valid);
                F cone=width*(t+a);
                V p=start+reflection*a;
                F lit=rays.visibility(p,unitOrZero(target.n),cone);
                yard::paths::Contact where{&rays,p};
                Glaze finish{body==0,body,sky.get()};
                finish.carriage=&vehicle;
                finish.area=passage.get();
                V source=finish.shade(target,reflection,cone,lit,true,&where)*1.59f;
                return sel(valid,source,outside);
            };
            V response=view(reflected);
            if(any(active&(fade>0))){
                Surface compact(mask(14000.f,active&(fade>0)));
                rays.trace<true>(compact,start,reflection,true);
                response=mix(response,view(compact),fade);
            }
            return response;
    }
    __attribute__((noinline)) bool cabinGlass(V d,F width,V& color,F depth)const{
        if(!sky||!sky->survey||!rays.ready())return false;
        ::ephemeris::Scope scope(body,camera.preciseTime());
        return vehicle.laminate(d,depth*1.e6f,color,[&](V at,V reflection,F t,auto active){
            return glassReturn(width,at,reflection,t,active);
        });
    }
    __attribute__((noinline)) bool gardenGlass(const colonies::nursery::Ordered& f,V d,F width,F depth,F low,Laminate& sheet)const{
        if(!sky||!sky->survey)return false;
        auto active=(f.screen<depth*1.e6f)&(f.screen>low);
        if(!any(active))return false;
        F through=f.started?f.behind(f.screen):F(0);
        if(f.started)active=active&((f.front.opacity<1.f)|(through>0.f));
        if(!any(active))return false;
        ::ephemeris::Scope scope(body,camera.preciseTime());
        F t=mask(f.screen,active);
        V n=f.facing;
        F cosine=sat(absF(dot(n,d)));
        V reflected=sel(active,d-n*(2.f*dot(n,d)),V(0,1,0));
        auto near=active&(width*t<.36f);
        V incoming=sky->survey->lookup(reflected);
        if(rays.ready()&&any(near)){
            V local=glassReturn(width,d*t,reflected,t,near);
            incoming=sel(near,mix(local,incoming,smooth(.21f,.36f,width*t)),incoming);
        }
        // A parallel laminate preserves the outgoing direction. The
        // finite edge may shorten the chord. Refract the chord length
        // inside the film, then sum both interfaces in linear light.
        F c=1.f-cosine;
        F r=.0387f+.9613f*sq(sq(c))*c;
        F path=lo(1.f,hi(0.f,f.travel)*cosine*(1.f/.036f))/sqrtF(.5496f+.4504f*sq(cosine));
        sheet={sel(active,f.screen,1.e20f),2.f*r/(1.f+r),mask(through,active),incoming,V(1)-V(.049f,.018f,.024f)*path};
        return true;
    }
    __attribute__((noinline)) bool garden(const colonies::nursery::Ordered& f,V d,F width,V& color,F& depth,
                                         F* illuminated,int x,int y,foliage::Layers* layer,F low=0)const{
        Laminate sheet;
        bool glazed=f.glazed&&gardenGlass(f,d,width,depth,low,sheet);
        if(glazed)color=sheet.apply(color,depth*1.e6f);
        if(f.started&&leaves(f.front,d,width,color,depth,illuminated,x,y,layer,glazed?&sheet:nullptr))return true;
        return glazed;
    }
    IN_STREET bool packet(int x,int y,unsigned first,unsigned end,V dir,F width,V& color,F& depth,F* illuminated,bool allRequired=false,foliage::Layers* layer=nullptr)const
#ifdef PART_STREET
    {
        V d=axes.local(dir);
        Surface hit(depth*1.e6f);
        colonies::nursery::Ordered crowns(width);
        hit.panels=&crowns;
        colonies::LeafPass plants;
        V inverse=Atlas::reciprocal(d);
        F coarse=0,site=-1;
        for(auto j=first;j<end;++j){
            const auto& q=tiles[items[j]];
            if(!any(hit.t>q.first))break;
            if(!Atlas::meets(q.box,V(0),inverse,hit.t))continue;
            F before=hit.t;
            if(q.id==carriage&&rolling.accepts(x,y)){
                const auto& page=atlas.get(q.id);
                Atlas::primary(*page.structure,hit,q.origin,d,inverse,plants,1.f-q.coarse);
                rolling.primary<true>(x,y,hit,d);
            }else if(items[j]<nearby){
                auto& slot=close[items[j]];
                atlas.visit(q.id,hit,q.origin,d,inverse,plants,1.f-q.coarse,[&](const paging::Page& page){
                    std::call_once(slot.prepared,[&]{
                        const auto& tree=page.mesh;
                        if(tree.leaves.size()<12)return;
                        auto lens=std::make_unique<paging::PageProjection>();
                        // Only the cells in this tile can address the
                        // page. Give distant structures just their share
                        // of the worker index.
                        Aperture cells{std::max(aperture.x0,q.left*cw),std::min(aperture.x1,(q.right+1)*cw),
                                       std::max(aperture.y0,q.top*ch),std::min(aperture.y1,(q.bottom+1)*ch)};
                        lens->build(camera.w,camera.h,zoom,q.origin,r.f(),u.f(),f.f(),page,cells);
                        slot.projection=std::move(lens);
                    });
                    if(!slot.projection||slot.projection->source!=&page||!slot.projection->accepts(x,y))return false;
                    slot.projection->primary(x,y,hit,d,inverse,plants);
                    return true;
                });
            }else atlas.visit(q.id,hit,q.origin,d,inverse,plants,1.f-q.coarse);
            if(passage.directory||passage.circuit)site=sel(hit.t<before,F(float(q.id)),site);
            if(q.coarse>0.f)coarse=sel(hit.t<before,F(q.coarse),coarse);
        }
        auto seen=hit.skin>0;
        if(allRequired&&!all(seen))return false;
        // A wide footprint needs the terrain and its integrated urban
        // return even if every central sample landed on an opaque roof.
        if(town&&::ephemeris::enabled()&&allRequired&&any(width*hit.t>16.f))return false;
        if(!any(seen)){
            if(plants.count)plants.resolve(crowns,d,hit.t);
            bool covered=(crowns.started||crowns.glazed)&&garden(crowns,d,width,color,depth,illuminated,x,y,layer);
            return (vehicle.aboard&&cabinGlass(d,width,color,depth))||covered;
        }
        ::ephemeris::Scope scope(body,camera.preciseTime());
        auto blend=hit.origin<0;
        hit.origin=sel(blend,-1.f-hit.origin,hit.origin);
        F t=mask(hit.t,seen);
        F coverage=1.f;
        V point=V(eye.f())+d*t;
        F visible=rays.visibility(point,unitOrZero(hit.n),width*t);
        Glaze optics{body==0,body,sky.get(),&rays,&map,x,y,passage.get()};
        Glaze::Street street{&passage,Passage::along,site,false};
        if(passage.circuit)street.service=Passage::face;
        if(passage.directory||passage.circuit)optics.street=&street;
        optics.carriage=&vehicle;
        V lit=optics.shade(hit,d,width*t,visible);
        // Diffuse return depends on receiver height and orientation.
        // Evaluate it on both real surfaces, before their depth blend.
        if(nightLight)streets(point,unitOrZero(hit.n),t,mask(1.f,seen),lit);
        if(any(blend)&&!expose(x,y,first,end,d,width,color,depth,allRequired,blend,coarse,lit,t,coverage))
            return false;
        // Transition to the integral of the same decks and windows in linear light.
        if(town&&::ephemeris::enabled()){
            // Preserve narrow views into the skyline. As a pixel spans
            // multiple parcels, replace single-hit aliasing with the area
            // integral computed in the terrain pass. Blend inverse range
            // to avoid hauling haze through buildings at the horizon.
            F w=hi(smooth(16.f,52.f,width*t),F(float(fractionalRange())));
            if(any(w>0.f)){
                lit=daylight::root(lit*lit*(1.f-w)+color*color*w);
                t=t/hi(1.e-9f,(1.f-w)+w*t/hi(1.e-5f,depth*1.e6f));
                coverage=coverage*(1.f-w);
            }
        }
        color=sel(seen,lit,color);
        depth=sel(seen,t*1.e-6f,depth);
        if(illuminated)*illuminated=sel(seen,*illuminated+(1.f-*illuminated)*coverage,*illuminated);
        if(plants.count)plants.resolve(crowns,d,hit.t);
        if(crowns.started||crowns.glazed)garden(crowns,d,width,color,depth,illuminated,x,y,layer);
        if(vehicle.aboard)cabinGlass(d,width,color,depth);
        return true;
    }
#else
    ;
#endif
    // Only definitive hits may suppress a whole background packet. A
    // partially covered packet, even one missing lane, follows the
    // ordinary path with its original ground, depth and atmosphere.
    bool seal(int x,int y,V dir,F width,V& color,F& depth,F* illuminated,foliage::Layers* layer=nullptr)const{
        unsigned k=(y/ch)*nx+x/cw,first=offsets[k],last=offsets[k+1];
        return first!=last&&packet(x,y,first,last,dir,width,color,depth,illuminated,true,layer);
    }
    // Clip to the interior of the occupied vehicle. The viewer is
    // already inside this convex box, including when a door is open.
    // Every sample must end on actual city geometry before the exit.
    // A window or gap restores the ordinary pass with its full depth.
    bool saloon(int x,int y,V direction,F width,V& rgb,F& depth,F& illuminated,foliage::Layers* layer)const{
        const auto& a=vehicle.frame;
        const V p=a.local(-V(a.base.f())),d=a.local(axes.local(direction));
        auto limit=[](F p,F d,float half){
            return (half-signCopy(1.f,d)*p)/hi(.00001f,absF(d));
        };
        // The end panes rake inward above the belt. The same 20 cm
        // setback used for the pupil leaves clearance at roof height.
        F reach=lo(limit(p.x,d.x,vehicle.l-.2f),lo(limit(p.z,d.z,1.08f),limit(p.y-1.46f,d.y,1.06f)));
        F cutoff=reach*1.e-6f;
        if(!seal(x,y,direction,width,rgb,cutoff,&illuminated,layer))return false;
        depth=cutoff;
        return true;
    }
    // Resolve the complete physical branch before fading it into
    // terrain. Pressure glass and street crowns can be the only hit.
    // A packet missing every rigid surface still has a through-ray.
    __attribute__((noinline)) void approach(int x,int y,unsigned first,unsigned last,V dir,F width,
                                           V& color,F& depth,F* illuminated)const{
        const float tail=float(fractionalRange());
        if(tail>=1.f)return;
        V front=color;
        F near=depth;
        F covered=illuminated?*illuminated:F(0);
        if(!packet(x,y,first,last,dir,width,front,near,&covered,false,nullptr))return;
        const float visible=1.f-tail;
        auto active=(near<depth)|(maxComp(absV(front-color))>0.f);
        // Interpolate inverse range. A sliver of distant sky must not
        // move the foreground atmosphere thousands of kilometres away.
        F t=near/hi(1.e-12f,visible+tail*near/hi(1.e-10f,depth));
        color=sel(active,daylight::root(front*front*visible+color*color*tail),color);
        depth=sel(near<depth,t,depth);
        if(illuminated)*illuminated=*illuminated+(covered-*illuminated)*visible;
    }
    void draw(int x,int y,V dir,F width,V& color,F& depth,F* illuminated=nullptr,foliage::Layers* layer=nullptr)const{
        unsigned k=(y/ch)*nx+x/cw,first=offsets[k],last=offsets[k+1];
        if(first==last)return;
        if((!town||!::ephemeris::enabled())&&eye.dp(eye)>79000.*79000.){
            approach(x,y,first,last,dir,width,color,depth,illuminated);
            return;
        }
        packet(x,y,first,last,dir,width,color,depth,illuminated,false,layer);
    }
};
}
