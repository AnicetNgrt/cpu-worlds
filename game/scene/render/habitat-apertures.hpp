#pragma once
#include "habitat-passage-cache.hpp"
#include "habitat-glaze.hpp"
#include "habitat-circuits.hpp"
#include <deque>

namespace peri::metropolis {
// Physical spill near the observer. The source and shadow geometry is
// the same set of parcel solids and actors as for the eye. All tests are
// in metres relative to this eye, keeping a 2 mm reveal resolvable even
// at the opposite edge of a 64 km city. Each crop builds the same list.
struct Passage {
    using Pt=colonies::Pt;
    using Form=colonies::Form;
    using Surface=colonies::Surface;
    Lanterns lights;
    yard::paths::Tree close;
    yard::paths::Scene scene;
    const paging::Atlas* directory=nullptr;
    std::unique_ptr<StreetSupply> circuit;
    static F face(const void* owner,V point,F lanes,F lots,bool low,F level){
        const auto& self=*static_cast<const Passage*>(owner);
        if(!self.circuit)return level;
        const auto& atlas=self.circuit->atlas;
        auto live=(lanes>0)&(lots>-.5f);
        auto bits=yard::umbra::Table::bits;
        unsigned pending=bits(live);
        while(pending){
            unsigned lane=unsigned(__builtin_ctz(pending)),id=unsigned(lots.v[lane]);
            auto selected=live&(absF(lots-float(id))<.5f);
            pending&=~bits(selected);
            const auto& fixed=*atlas.get(id,low).first();
            if(fixed.standards.empty())continue;
            const auto& bank=self.circuit->load(id,fixed);
            V q=point+V((atlas.eye-atlas.city.lots[id].p).f());
            level=bank.level(q,selected,level);
        }
        return level;
    }
    template<class P> static auto structure(const P& p,int)->decltype(p.first()){return p.first();}
    template<class P> static const P* structure(const P& p,long){return &p;}
    // Outside the observer grid a lamp and its receiver share an
    // immutable parcel. Keep the fixture dimensions, lobe, output,
    // material and current moving shadows, in the parcel's own frame.
    // The overlap is complementary in linear incident energy.
    static V along(const void* owner,Metal& m,V n,F t,F lots,bool low){
        const auto& self=*static_cast<const Passage*>(owner);
        const auto& atlas=self.directory?*self.directory:self.circuit->atlas;
        auto bits=yard::umbra::Table::bits;
        auto live=(t>Lanterns::outer*.65f)&(t<3400.f)&(lots>-.5f);
        V value(0);
        unsigned pending=bits(live);
        while(pending){
            unsigned lane=unsigned(__builtin_ctz(pending)),id=unsigned(lots.v[lane]);
            auto selected=live&(absF(lots-float(id))<.5f);
            pending&=~bits(selected);
            if(!self.directory){
                auto family=atlas.city.lots[id].family;
                if(family!=9&&family!=10&&family!=14)continue;
            }
            float transition=0;
            const auto& page=atlas.get(id,low,&transition);
            const auto* fixed=structure(page,0);
            if(fixed->standards.empty()&&(!self.directory||fixed==&page||page.standards.empty()))continue;
            const V eye((atlas.eye-atlas.city.lots[id].p).f());
            const V point=eye+m.ray*t+n*(.00164f+t*.00000072f);
            auto incident=[&](const auto& layer,const auto* building){
                yard::paths::Scene scene;
                scene.eye=eye;
                if(options()&4){
                    scene.architecture=&building->mesh;
                    if(building!=&layer)scene.actors=&layer.mesh;
                }
                V light=value;
                if(!building->standards.empty()){
                    const auto& bank=self.circuit?self.circuit->load(id,*building).bulbs:building->standards;
                    if(!bank.empty())light=light+self.lights.collect<false>(m,scene,point,n,t,selected,&bank).front;
                }
                if(self.directory&&building!=&layer&&!layer.standards.empty())
                    light=light+self.lights.collect<false>(m,scene,point,n,t,selected,&layer.standards).front;
                return light;
            };
            V first=incident(page,fixed);
            // A persistent wall can lose a fixture or a shadow caster at
            // the next scale. Use the same physical receiver in each
            // light field and crossfade incident energy with its parcel.
            if(!low&&transition>0.f){
                const auto& next=atlas.get(id,true);
                V last=incident(next,structure(next,0));
                first=first+(last-first)*transition;
            }
            value=first;
        }
        return value;
    }
    static unsigned options(){
        static const unsigned field=[](){
            const char* p=std::getenv("PERI_HABITAT_SPILL");
            return p?unsigned(std::atoi(p)&15):15u;
        }();
        return field;
    }
    // Estimate integrated exitance from the very same fitted room,
    // tenant schedule and shutters that a ray entering the pane sees.
    // Always use two rows of four samples even for a wider SIMD lane.
    void window(const Form& q,float night){
        bool profile=q.type>=3;
        double w=q.half.x,h=profile?q.half.z:q.half.y;
        double depth=profile?q.half.y:q.half.z;
        if(w<.075||h<.093||depth>.77)return;
        Pt n=profile?q.v:q.w;
        Pt center=q.mid+n*(depth+.004);
        constexpr double limit=Lanterns::outer+16.;
        if(center.dp(center)>limit*limit)return;
        Surface pane(F(.1f));
        pane.origin=q.origin;pane.kind=float(q.type);
        pane.extents=V(q.half.f());
        pane.incident=profile?V(0,-1,0):V(0,0,-1);
        for(unsigned j=0;j<sizeof(F)/4;j++){
            pane.coordinates.x.v[j]=float(w*(.47*(j%4)-.705));
            F& v=profile?pane.coordinates.z:pane.coordinates.y;
            v.v[j]=float(h*((j&4)?.419:-.419));
        }
        V light=Vitrine{F(.246f)}.view(pane,F(float(q.skin>>6)),night);
        Pt power{0,0,0};
        for(int i=0;i<8;i++){
            Pt c{light.x.v[i],light.y.v[i],light.z.v[i]};
            power=power+Pt{c.x*c.x,c.y*c.y,c.z*c.z};
        }
        // Source area times radiance / pi, for diffuse-white units.
        double area=std::min(16.,w*h*(q.type==4?3.141592653589793:4.));
        power=power*(area*.125/3.141592653589793);
        float peak=float(std::max({power.x,power.y,power.z}));
        if(!(peak>.003f))return;
        auto half=float(w*.913),radius=float(.736*h);
        auto reach=std::clamp(float(14.83*std::sqrt(peak)),1.f,12.f);
        lights.bulbs.push_back({center.f(),q.u.f(),n.f(),power.f(),
            half,.001f,radius*radius,reach,-.283f,.001f,peak,float(.873*h),false,false,true});
    }
    static float fade(float night){
        float x=std::clamp(night*4.f,0.f,1.f);
        return x*x*(3.f-2.f*x);
    }
    static unsigned routing(){
        static const unsigned mode=[](){
            const char* p=std::getenv("PERI_PASSAGE");
            return p?unsigned(std::atoi(p)&3):0u;
        }();
        return mode;
    }
    // The pair of disjoint subtrees is obtained by the same root split
    // and recursion as an ordinary close.build(). Lighting and both
    // descendants consume the same sealed, ordered list of solids.
    struct Job {
        std::unique_ptr<yard::paths::Tree::Sector> sector=std::make_unique<yard::paths::Tree::Sector>();
        yard::paths::Tree other;
        std::shared_ptr<yard::Kit> kit;
        std::atomic<unsigned> arrived{0};
        std::atomic<bool> done{false};
        std::once_flag part[3],publish;
    };
    std::unique_ptr<Job> job;
    void finish(){
        if(!job||job->done.load(std::memory_order_acquire))return;
        auto& pending=*job;
        auto lower=[&]{std::call_once(pending.part[0],[&]{
            close.build(pending.kit->parts,false,pending.sector.get(),false);
        });};
        auto upper=[&]{std::call_once(pending.part[1],[&]{
            pending.other.build(pending.kit->parts,false,pending.sector.get(),true);
        });};
        auto bulbs=[&]{std::call_once(pending.part[2],[&]{
            lights.prepare({0,0,0},pending.kit->parts,{},Lanterns::quality());
        });};
        // No fixed worker count. The first caller can complete the entire
        // job serially, even after an unrelated task delays other workers.
        const unsigned rank=pending.arrived.fetch_add(1,std::memory_order_relaxed);
        if(rank==0){lower();upper();bulbs();}
        else if(rank==1){bulbs();upper();lower();}
        else{upper();lower();bulbs();}
        std::call_once(pending.publish,[&]{
            if(!lights.bulbs.empty()){
                close.upper=&pending.other;
                scene.architecture=&close;
            }else{
                close={};
                pending.other={};
            }
            pending.kit.reset();
            pending.sector.reset();
            pending.done.store(true,std::memory_order_release);
        });
    }
    // Clip disjoint parcels while the first caller assembles the actual
    // lighting frame. The coordinator can still complete every parcel
    // itself. Publish in the municipal traversal order before preparing
    // any window, fixture, or near-field occluder.
    struct Collection {
        static constexpr double reach=Lanterns::outer+22.;
        struct Job {
            unsigned lot;
            std::once_flag once;
            std::vector<Form> kept;
        };
        std::once_flag survey;
        std::deque<Job> queue;
        std::atomic<unsigned> arrivals{0},next{0};
        std::atomic<bool> valid{true};
        static unsigned mode(){
            static const unsigned n=[](){
                const char* text=std::getenv("PERI_COLLECT");
                return text?unsigned(std::atoi(text)):0;
            }();return n;
        }
        void layout(const paging::Atlas& atlas){
            std::call_once(survey,[&](){
                const auto eye=atlas.eye;
                atlas.city.swept({1,0,0},{0,0,1},eye.x,eye.z,reach,reach,[&](unsigned index){
                    const auto& lot=atlas.city.lots[index];
                    if(lot.p.y>eye.y+reach||lot.p.y+lot.height<eye.y-reach)return;
                    queue.emplace_back().lot=index;
                });
            });
        }
        void generate(Job& job,const paging::Atlas& atlas){
            std::call_once(job.once,[&](){
                static thread_local yard::Kit work;
                work.parts.clear();work.identity=0;work.focal=0.;
                auto eye=atlas.eye;
                auto lot=atlas.city.lots[job.lot];
                // Observer-local emitters and occluders occupy a fixed
                // physical volume. Keep their authored geometry until
                // their contribution falls to zero at the outer edge.
                const auto* track=atlas.traffic.find(lot);
                const auto base=lot.p;
                lot.p={0,0,0};
                if(Passage::routing()&1){
                    auto fixed=paging::LampForms::get(lot,work);
                    work.parts.assign(fixed->parts.begin(),fixed->parts.end());
                    work.identity=fixed->after;work.focal=fixed->range;
                }else developSite(work,lot);
                if(track)for(auto& actor:*track){
                    if(actor.kind==civic::Kind::Person){
                        auto p=actor.p-eye;
                        if(std::max({std::abs(p.x),std::abs(p.y),std::abs(p.z)})>reach+3.46)continue;
                    }
                    actor.draw(work,base,lot.detail,lot.world<0?lot.style:lot.world);
                }
                // Parcel and vehicle builders restore both fields.
                // A future builder carrying state between lots must
                // instead traverse the entire support in one Kit.
                if(work.identity||work.focal!=0.)valid.store(false,std::memory_order_relaxed);
                size_t used=0;
                for(size_t j=0;j<work.parts.size();j++){
                    auto& q=work.parts[j];
                    q.mid=q.mid+(base-eye);
                    auto box=yard::paths::Range::of(q);
                    if(box.low.x>reach||box.low.y>reach||box.low.z>reach||
                       box.high.x< -reach||box.high.y< -reach||box.high.z< -reach)continue;
                    if(used!=j)work.parts[used]=q;
                    used++;
                }
                job.kept.assign(work.parts.begin(),work.parts.begin()+used);
                if(work.parts.capacity()>16384)std::vector<Form>().swap(work.parts);
            });
        }
        void scan(const paging::Atlas& atlas){
            layout(atlas);
            for(;;){
                size_t i=next.fetch_add(1,std::memory_order_relaxed);
                if(i>=queue.size())return;
                generate(queue[i],atlas);
            }
        }
        // 0 untouched, 1 first caller, 2 at least one helper, 3 sealed.
        bool assist(){
            unsigned s=arrivals.load(std::memory_order_relaxed);
            while(s<2){
                if(arrivals.compare_exchange_weak(s,s+1,std::memory_order_acq_rel))return s==1;
            }
            return s==2;
        }
        bool finish(){return arrivals.exchange(3,std::memory_order_acq_rel)==2;}
    } collection;
    bool gather(const paging::Atlas& atlas,yard::Kit& world,float night,unsigned policy){
        collection.scan(atlas);
        size_t count=0;
        for(auto& q:collection.queue){
            collection.generate(q,atlas);
            count+=q.kept.size();
        }
        if(!collection.valid.load(std::memory_order_relaxed)){
            for(auto& q:collection.queue)std::vector<Form>().swap(q.kept);
            return false;
        }
        world.parts.reserve(count);
        for(auto& q:collection.queue){
            if(policy&2)for(const auto& part:q.kept)
                if((part.skin&63)==porch&&part.origin>=4194304.f&&part.origin<4718592.f)window(part,night);
            world.parts.insert(world.parts.end(),q.kept.begin(),q.kept.end());
            std::vector<Form>().swap(q.kept);
        }
        return true;
    }
    void prepare(const paging::Atlas& atlas,float night,bool deferred=false){
        unsigned policy=options();
        const unsigned route=routing();
        if(!(policy&1)||!Lanterns::active()||night<.003f)return;
        directory=&atlas;
        lights.local=&scene;
        lights.finite=Lanterns::quality();
        lights.exposure=fade(night);
        constexpr double reach=Lanterns::outer+22.;
        auto eye=atlas.eye;
        // First collect the physical support of every possible near
        // lighting path. Both camera and emission points lie inside it.
        static thread_local auto local=std::make_shared<yard::Kit>();
        if(!local.unique())local=std::make_shared<yard::Kit>();
        auto& world=*local;
        world.parts.clear();world.identity=0;
        if(!Collection::mode()||!collection.finish()||!gather(atlas,world,night,policy))
        atlas.city.swept({1,0,0},{0,0,1},eye.x,eye.z,reach,reach,[&](unsigned index){
            auto lot=atlas.city.lots[index];
            if(lot.p.y>eye.y+reach||lot.p.y+lot.height<eye.y-reach)return;
            // Match Collection::generate for the direct assembly path.
            auto track=atlas.traffic.find(lot);
            auto base=lot.p;
            lot.p={0,0,0};
            size_t begin=world.parts.size();
            const auto displacement=base-eye;
            auto visible=[&](const Form& q){
                auto box=yard::paths::Range::of(q);
                if(box.low.x>reach||box.low.y>reach||box.low.z>reach||
                   box.high.x< -reach||box.high.y< -reach||box.high.z< -reach)return false;
                if((policy&2)&&(q.skin&63)==porch&&q.origin>=4194304.f&&q.origin<4718592.f)
                    window(q,night);
                return true;
            };
            if(route&1){
                auto fixed=paging::LampForms::get(lot,world);
                for(const auto& part:fixed->parts){
                    Form q=part;
                    q.mid=q.mid+displacement;
                    if(visible(q))world.parts.push_back(q);
                }
                world.identity=fixed->after;
                world.focal=fixed->range;
                begin=world.parts.size();
            }else developSite(world,lot);
            // append uses the physical displacement from the lot centre.
            // Collect motion in that frame before the observer shift.
            if(track)for(auto& actor:*track){
                if(actor.kind==civic::Kind::Person){
                    auto p=actor.p-eye;
                    if(std::max({std::abs(p.x),std::abs(p.y),std::abs(p.z)})>reach+3.46)continue;
                }
                actor.draw(world,base,lot.detail,lot.world<0?lot.style:lot.world);
            }
            size_t kept=begin;
            for(size_t j=begin;j<world.parts.size();j++){
                auto& q=world.parts[j];
                q.mid=q.mid+displacement;
                if(!visible(q))continue;
                if(kept!=j)world.parts[kept]=q;
                ++kept;
            }
            world.parts.resize(kept);
        });
        if(world.parts.empty())return;
        scene.eye=V(0);
        if(deferred&&(route&2)&&(policy&4)&&world.parts.size()>=1024){
            job=std::make_unique<Job>();
            job->kit=local;
            return;
        }
        lights.prepare({0,0,0},world.parts,{},Lanterns::quality());
        if(lights.bulbs.empty())return;
        if(policy&4){
            close.build(world.parts);
            scene.architecture=&close;
        }
    }
    // Even in daylight a public gallery or street may be in shadow.
    // Gather the lit heads and the nearby solid pages
    // in the same eye-relative chart used for the night pass.
    yard::paths::Tree transient;
    struct Pages {
        std::once_flag layout,assembled;
        std::atomic<size_t> next{0};
        std::vector<unsigned> sites;
    } demand;
    void services(const paging::Atlas& atlas){
        if(!(options()&1)||!Lanterns::active())return;
        // A daylight work plane and its occluders use the exact same
        // physical pages as a primary ray. Resolve those pages in parallel
        // before assembling their lamps and trees in municipal order.
        std::call_once(demand.layout,[&]{
            auto eye=atlas.eye;
            constexpr double end=69.;
            const double road=116.,extent=std::max(93.,road+1.);
            atlas.city.swept({1,0,0},{0,0,1},eye.x,eye.z,extent,extent,[&](unsigned index){
                const auto& lot=atlas.city.lots[index];
                if(lot.p.y>eye.y+extent||lot.p.y+lot.height<eye.y-extent)return;
                demand.sites.push_back(index);
            });
        });
        for(;;){
            size_t k=demand.next.fetch_add(1,std::memory_order_relaxed);
            if(k>=demand.sites.size())break;
            (void)atlas.get(demand.sites[k]);
        }
        // get() has its own acquire or completion. The installer can
        // finish a page even if another caller has only claimed its ID.
        std::call_once(demand.assembled,[&]{assembleServices(atlas);});
    }
    void assembleServices(const paging::Atlas& atlas){
        using Tree=yard::paths::Tree;
        using Range=yard::paths::Range;
        struct Sheet {const Tree* mesh; Pt shift; unsigned moving;};
        std::vector<Sheet> sheets;
        auto eye=atlas.eye;
        Range region;
        constexpr double end=69.;
        constexpr double road=116.;
        for(unsigned index:demand.sites){
            const auto& lot=atlas.city.lots[index];
            const auto& page=atlas.get(index);
            Pt delta=lot.p-eye;
            for(auto p=page.first();p;p=page.next(p)){
                if(!p->mesh.empty())sheets.push_back({&p->mesh,delta,unsigned(p!=page.first())});
                for(auto l:p->standards){
                    if(!Lanterns::controlled(l))continue;
                    Pt q=colonies::point(l.at)+delta;
                    double d2=q.dp(q);
                    if(!(d2<(l.road?road*road:end*end)))continue;
                    l.at=q.f();
                    lights.bulbs.push_back(l);
                    float h=l.reach+l.half+l.breadth+l.depth+.04f;
                    region.add({{l.at.x-h,l.at.y-h,l.at.z-h},{l.at.x+h,l.at.y+h,l.at.z+h}});
                }
            }
        }
        if(lights.bulbs.empty())return;
        lights.local=&scene;
        scene.eye=V(0);
        if(!(options()&4))return;
        // The native tree is stackless. Appending complete subtrees
        // preserves each skip and ray tie. Discard entire pages beyond
        // the union of all supports, including moving actor layers.
        auto translate=[](const Sheet& page,Vec p){
            return (page.shift+colonies::point(p)).f();
        };
        size_t nodes[2]={},leaves[2]={};
        for(auto& page:sheets){
            auto& box=page.mesh->nodes.front().range;
            if(!yard::paths::Scene::overlaps(region,{translate(page,box.low),translate(page,box.high)})){
                page.mesh=nullptr;
                continue;
            }
            nodes[page.moving]+=page.mesh->nodes.size();
            leaves[page.moving]+=page.mesh->leaves.size();
        }
        close.nodes.reserve(nodes[0]);close.leaves.reserve(leaves[0]);
        transient.nodes.reserve(nodes[1]);transient.leaves.reserve(leaves[1]);
        for(auto& page:sheets)if(page.mesh){
            Tree& tree=page.moving?transient:close;
            unsigned base=unsigned(tree.nodes.size()),first=unsigned(tree.leaves.size());
            for(auto n:page.mesh->nodes){
                n.offset+=n.count?first:base;
                n.range={translate(page,n.range.low),translate(page,n.range.high)};
                tree.nodes.push_back(n);
            }
            for(auto p:page.mesh->leaves){
                p.p=translate(page,p.p);
                if(p.origin<0)p.origin=-1.f-p.origin;
                tree.leaves.push_back(p);
            }
        }
        scene.architecture=&close;
        if(nodes[1])scene.actors=&transient;
    }
    const Lanterns* get()const{
        return lights.bulbs.empty()?nullptr:&lights;
    }
};
}
