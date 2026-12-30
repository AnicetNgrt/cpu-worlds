#pragma once
#include "parts.hpp"
#include "retirement.hpp"
#include "habitat-lots.hpp"
#include "metro-live.hpp"
#include "habitat-day.hpp"
#include "habitat-cast.hpp"
#include "habitat-transfer.hpp"
#include "habitat-emitters.hpp"
#include <atomic>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <deque>
#include <list>
#if defined(PERI_SOLID_REV) && defined(__linux__) && defined(__SSE4_2__)
#include <string>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
namespace peri::metropolis::paging {
using colonies::Form;
using colonies::Primitive;
using colonies::Surface;
using colonies::Pt;
using yard::paths::Tree;
using yard::paths::Range;
using yard::umbra::Table;

// Every page is immutable and centered on its lot. A pedestrian looking
// at a pressure seal 28 km from the city center retains local precision.
struct Page {
    // The global tree describes a whole district. An address inside a
    // tilted block has a stronger local basis for its long walls and
    // decks. Refit the existing splits in that basis. No form, tie
    // order, pressure seal, flexible shoot or shade coordinate moves.
    struct Alignment {
        float c=1,s=0;
        // The ordinate and the topology already live in the mesh.
        // Store only the changed horizontal intervals for each node.
        struct Rim {
            float x,z,X,Z;
            Range box(const Range& y)const{
                return {{x,y.low.y,z},{X,y.high.y,Z}};
            }
        };
        std::vector<Rim> nodes;
        V turn(V a)const{return V(a.x*c-a.z*s,a.y,a.x*s+a.z*c);}
        void fit(Tree& tree,const Parcel& lot){
            if(tree.leaves.size()<24||tree.nodes.empty())return;
            c=float(std::cos(lot.yaw));
            s=float(std::sin(lot.yaw));
            if(std::abs(s*c)<.14f)return;
            nodes.resize(tree.nodes.size());
            double prior=0,local=0;
            for(size_t j=nodes.size();j--;){
                const auto& node=tree.nodes[j];
                prior+=node.range.area()*(1+node.count);
                Range bound;
                if(node.count){
                    for(unsigned k=node.offset;k<node.offset+node.count;k++){
                        const auto& b=tree.leaves[k];
                        // Primitive axes contain 1 / half extent. Restore
                        // projected support with the squared half extent.
                        float x=b.p.x*c-b.p.z*s,z=b.p.x*s+b.p.z*c;
                        float dx=.008f,dz=.008f;
                        auto axis=[&](Vec v,float r){
                            dx+=std::abs(v.x*c-v.z*s)*(r*r);
                            dz+=std::abs(v.x*s+v.z*c)*(r*r);
                        };
                        axis(b.u,b.size.x);axis(b.v,b.size.y);axis(b.w,b.size.z);
                        bound.add({{x-dx,node.range.low.y,z-dz},{x+dx,node.range.high.y,z+dz}});
                    }
                }else{
                    const auto& left=tree.nodes[j+1];
                    auto k=left.count?j+2:left.offset;
                    bound=nodes[j+1].box(left.range);
                    bound.add(nodes[k].box(tree.nodes[k].range));
                }
                nodes[j]={bound.low.x,bound.low.z,bound.high.x,bound.high.z};
                local+=bound.area()*(1+node.count);
            }
            if(local>.82*prior){
                std::vector<Rim>().swap(nodes);return;
            }
            // Give the spare construction capacity back to the page cache.
            if(tree.nodes.capacity()>tree.nodes.size()+16)tree.nodes.shrink_to_fit();
        }
        size_t bytes()const{return nodes.capacity()*sizeof(Rim);}
    };
    Alignment alignment;
    Tree mesh;
    unsigned level;
    // A transient layer keeps the exact immutable street or room alive
    // across eviction. Visit built surfaces first. Strict nearest-hit
    // comparisons preserve the same tie winner when a resident moves.
    std::shared_ptr<const Page> structure;
    const Page* first()const{return structure?structure.get():this;}
    const Page* next(const Page* p)const{return p==this?nullptr:this;}
    struct Restore {};
    Page(Restore,unsigned detail):level(detail){}
    Page(const Parcel& lot,const metro::Board::District& district,
         std::shared_ptr<const Page> building):level(0),structure(std::move(building)){
        // Distant upright people have no lamps or flexible leaves. Build
        // their exact level-zero tree in the same primitive order as a
        // retained group, and keep only the resulting immutable mesh.
        static thread_local std::vector<Form> staging;
        yard::Kit world;
        world.parts.swap(staging);
        district.pedestrians(world,lot);
        if(!world.parts.empty())mesh.build(world.parts,false,nullptr,false,0.f,15);
        std::vector<unsigned>().swap(mesh.original);
        if(world.parts.capacity()<=1048576u/sizeof(Form)){
            world.parts.clear();world.parts.swap(staging);
        }
    }
    IN_STREET explicit Page(const Parcel& lot,unsigned detail,const metro::Board::Group* traffic=nullptr,
                  std::shared_ptr<const Page> building={})
#ifdef PART_STREET
    :level(detail),structure(std::move(building)){
        Parcel shape=lot;
        bool tagged=detail>=5;
        if(tagged)detail-=5;
        shape.detail=detail;shape.p={0,0,0};
        static const unsigned storage=[](){
            const char* p=std::getenv("PERI_PAGE_STORAGE");
            return p?unsigned(std::atoi(p)&15):0u;
        }();
        // Keep only an empty forms buffer between jobs. Every page is
        // developed afresh at its selected level, including actor poses.
        static thread_local std::vector<Form> staging;
        yard::Kit world;
        if(storage&4)world.parts.swap(staging);
        world.parts.reserve(detail<=1?24:detail<4?104:208);
        auto develop=[&](yard::Kit& kit){
            if(!structure)developSite(kit,shape);
            metro::Board::append(kit,traffic,lot.p,shape.detail,lot.world<0?lot.style:lot.world);
        };
        develop(world);
        // The fine builder emits the coarser forms in their original
        // order. Only additional forms can reveal a different surface.
        // Authored parcel markers are nonnegative integers below 2^23,
        // so -(x+1) is reversible, including zero. Tags never reach
        // material logic and every cached page stays camera-independent.
        if(tagged&&detail){
            yard::Kit low;
            --shape.detail;
            develop(low);
            size_t k=0;
            for(auto& q:world.parts){
                if(k<low.parts.size()&&!std::memcmp(&low.parts[k],&q,offsetof(Form,origin)+4))++k;
                else q.origin=-q.origin-1.f;
            }
            if(k<low.parts.size()){
                world.parts.clear();++shape.detail;develop(world);
            }
        }
        mesh.build(world.parts,!structure&&detail>=2,nullptr,false,!structure?2.10f:0.f,storage);
        // Page traversal never addresses the original triangle or form
        // array. Only the exact solid parameters and child BVH persist.
        std::vector<unsigned>().swap(mesh.original);
        if(!structure)alignment.fit(mesh,shape);
        // The large roadway and transfer fixtures outlive the near
        // observer grid. Keep their photometry with the immutable mesh
        // rather than rebuilding the street at every camera distance.
        for(const auto& part:world.parts){
            float origin=part.origin<0?-1.f-part.origin:part.origin;
            // The same physical lenses must light their own parcel
            // after leaving the observer-local scene.
            bool publicLens=(origin>=5925360.f&&origin<=5925365.f)||
                            (origin>=6356995.f&&origin<=6356997.f);
            if(!publicLens&&!Carriage::lamp(origin))continue;
            Form lens=part;lens.origin=origin;
            Lanterns::mount(lens,lens.mid,true,standards);
        }
        if((storage&4)&&world.parts.capacity()<=1048576u/sizeof(Form)){
            world.parts.clear();world.parts.swap(staging);
        }
    }
#else
    ;
#endif
    std::vector<Lanterns::Lamp> standards;
    size_t bytes()const{
        return sizeof(*this)+alignment.bytes()+mesh.leaves.capacity()*sizeof(Primitive)+mesh.nodes.capacity()*sizeof(Tree::Node)
             + standards.capacity()*sizeof(Lanterns::Lamp);
    }
};
#if defined(PERI_SOLID_REV) && defined(__linux__) && defined(__SSE4_2__)
#include "habitat-vault.hpp"
#else
struct Vault {
    static std::unique_ptr<Vault> open(unsigned,size_t){return {};}
    std::shared_ptr<const Page> load(unsigned,const Parcel&,unsigned)const{return {};}
};
#endif

// Bounded shared residency. Eviction removes only the directory entry.
// Live frames retain their own read-only view until every packet retires.
struct Library {
    uint64_t identity=Transfer::identity();
    LotIndex index;
    std::unique_ptr<Vault> vault;
    CastBank casting;
    // Keep an immutable working set per library. Each shelf owns an equal
    // share. Live frames retain references even after a shelf eviction.
    static size_t pageBudget(){
        static const size_t bytes=[]{
            const char* s=std::getenv("PERI_PAGE_MIB");
            unsigned mib=0;
            if(s&&*s){
                for(;*s;++s){
                    if(*s<'0'||*s>'9'||mib>768)return size_t(96)<<20;
                    mib=10*mib+unsigned(*s-'0');
                }
            }
            return size_t(mib>=16&&mib<=768?mib:96)<<20;
        }();
        return bytes;
    }
    static constexpr unsigned sectorBits=4,sectors=1u<<sectorBits;
    using Pointer=std::shared_ptr<const Page>;
    // Unchanging first-contact geometry can be demanded again after
    // both the short camera ring and the FIFO have moved on. A single
    // process-wide ceiling covers all resident catalogues. Only a
    // complete, immutable level-zero page can occupy one of these slots.
    struct Pinned {
        std::once_flag once;
        std::atomic<bool> present{false};
        Pointer owner;
    };
    struct Pool {
        std::atomic<size_t> used{0};
        size_t limit=0;
        Pool(){
            auto p=std::getenv("PERI_PAGE_PIN_MIB");
            if(!p||!*p)return;
            unsigned n=0;
            for(;*p;++p){
                if(*p<'0'||*p>'9'||n>4096)return;
                n=10*n+unsigned(*p-'0');
            }
            if(n>=16&&n<=4096)limit=size_t(n)<<20;
        }
        bool acquire(size_t bytes){
            auto have=used.load(std::memory_order_relaxed);
            while(bytes<=limit-have)
                if(used.compare_exchange_weak(have,have+bytes,std::memory_order_relaxed))
                    return true;
            return false;
        }
    };
    static Pool& pins(){static Pool pool;return pool;}
    std::unique_ptr<Pinned[]> registered;
    mutable std::atomic<size_t> owned{0};
    void allocate(size_t n){
        if(!n||!pins().limit||n>pins().limit/sizeof(Pinned))return;
        auto charged=n*sizeof(Pinned);
        if(!pins().acquire(charged))return;
        try{
            registered=std::make_unique<Pinned[]>(n);
            owned.store(charged,std::memory_order_relaxed);
        }catch(const std::bad_alloc&){
            pins().used.fetch_sub(charged,std::memory_order_relaxed);
        }
    }
    ~Library(){
        if(registered){
            registered.reset();
            pins().used.fetch_sub(owned.load(std::memory_order_relaxed),std::memory_order_relaxed);
        }
    }
    inline Pointer pin(unsigned id)const{
        if(registered&&registered[id].present.load(std::memory_order_acquire))
            return registered[id].owner;
        return {};
    }
    inline void retain(unsigned id,const Pointer& page)const{
        auto& slot=registered[id];
        std::call_once(slot.once,[&]{
            // Include the control block and the leaf, node, alignment
            // and lamp allocation headers in the global accounting.
            size_t bytes=page->bytes()+160;
            if(pins().acquire(bytes)){
                owned.fetch_add(bytes,std::memory_order_relaxed);
                slot.owner=page;
                slot.present.store(true,std::memory_order_release);
            }
        });
    }


    struct Shelf {
        const Vault* vault=nullptr;
        std::mutex lock;
        std::unordered_map<unsigned,Pointer> stored;
        std::deque<unsigned> order;
        size_t used=0;
        Pointer admit(unsigned address,Pointer q){
            std::lock_guard<std::mutex> hold(lock);
            auto it=stored.find(address);
            if(it!=stored.end())return it->second;
            const size_t budget=pageBudget()/sectors;
            size_t bytes=q->bytes();
            if(bytes>budget)return q;
            while(!order.empty()&&used+bytes>budget){
                auto old=stored.find(order.front());
                used-=old->second->bytes();
                stored.erase(old);order.pop_front();
            }
            stored.emplace(address,q);order.push_back(address);used+=bytes;
            return q;
        }
        Pointer create(unsigned address,const Parcel& lot,unsigned level)const{
            if(vault&&!level)if(auto p=vault->load(address/10,lot,level))return p;
            return std::make_shared<const Page>(lot,level);
        }
        Pointer get(unsigned address,const Parcel& lot,unsigned level){
            {
                std::lock_guard<std::mutex> hold(lock);
                auto it=stored.find(address);
                if(it!=stored.end())return it->second;
            }
            return admit(address,create(address,lot,level));
        }
    };
    mutable std::array<Shelf,sectors> bank;
    explicit Library(std::vector<Parcel>&& lots,unsigned catalogue=~0u){
        if(catalogue!=~0u){
            vault=Vault::open(catalogue,lots.size());
            allocate(lots.size());
        }
        for(auto& shelf:bank)shelf.vault=vault.get();
        index.build(std::move(lots));
    }
    explicit Library(const std::vector<Parcel>& lots){index.build(std::vector<Parcel>(lots));}
    Pointer get(unsigned id,unsigned level)const{
        if(!level)if(auto p=pin(id))return p;
        unsigned bucket=(id*1315423911u)>>(32-sectorBits);
        if(!level&&registered){
            static const bool direct=[](){
                const char* p=std::getenv("PERI_PAGE_PIN_DIRECT");
                return p&&*p=='1'&&!p[1];
            }();
            if(direct){
                auto& slot=registered[id];
                auto& store=bank[bucket];
                Pointer rejected;
                // The first complete immutable page is published directly.
                // Keep the FIFO available for other levels and spillover.
                std::call_once(slot.once,[&]{
                    auto& budget=pins();
                    if(budget.limit-budget.used.load(std::memory_order_relaxed)<512)return;
                    auto page=store.create(id*10,index.lots[id],0);
                    const size_t bytes=page->bytes()+160;
                    if(!budget.acquire(bytes)){rejected=std::move(page);return;}
                    owned.fetch_add(bytes,std::memory_order_relaxed);
                    slot.owner=std::move(page);
                    slot.present.store(true,std::memory_order_release);
                });
                if(slot.owner)return slot.owner;
                if(rejected)return store.admit(id*10,std::move(rejected));
                return store.get(id*10,index.lots[id],0);
            }
        }
        auto p=bank[bucket].get(id*10+level,index.lots[id],level);
        if(!level&&registered)retain(id,p);
        return p;
    }
};

// One set of precision and detail choices for primary, reflected, and
// occluding rays. Detail depends only on the camera and authored parcel,
// never on an individual worker's crop or frame history.
struct Atlas {
    const Library& library;
    const LotIndex& city;
    Pt eye;
    double zoom;
    struct Street {
        float reach,centre,kiosks,c,s;
    };
    struct Waiting {
        // The entry owns the initial shell. When demand grows the
        // new page holds that shell before replacing the entry owner.
        // No reader outside wake accesses the shared_ptr while pending.
        const Page* shell=nullptr;
        union {Range box;Street bands;};
        std::once_flag wake;
        bool street=false;
        Waiting():box{}{}
        void pavement(Pt span,double yaw){
            // Both alternatives are immutable when published by entry.once.
            static_assert(std::is_trivially_destructible_v<Range>);
            ::new(static_cast<void*>(&bands)) Street{float(span.x),float(span.y),float(span.z),
                                                      float(std::cos(yaw)),float(std::sin(yaw))};
            street=true;
        }
    };
    struct Beam {
        Vec origin;
        const V& inverse;
        const F& limit;
        bool later=false;
        mutable const Waiting* hidden=nullptr;
        bool primary=false;
        bool reaches(const Range& box)const{
            return Atlas::meets(box,V(origin),inverse,limit);
        }
    };
    static unsigned early(){
        static const unsigned result=[](){
            const char* p=std::getenv("PERI_PAGE_BEAM");
            return p?unsigned(std::atoi(p)&15):0u;
        }();
        return result;
    }
    // A street can be oblique to both the civic grid and the camera.
    // Test the whole infinite line at the centre height, with the full
    // motion across the support thickness. No reciprocal, nearest-depth
    // comparison or projected screen estimate enters this certificate.
    static inline bool onStreet(const Street& bands,Vec p,V d){
        float distance=std::abs(p.x)+std::abs(p.y)+std::abs(p.z);
        if(!(distance<400000.f))return true;
        F v=absF(d.y);
        if(!all((v>.12f)&(v<1.01f)&(absF(d.x)<1.01f)&(absF(d.z)<1.01f)))return true;
        float c=bands.c,s=bands.s;
        F dx=d.x*c-d.z*s,dz=d.x*s+d.z*c;
        float y=1.35f-p.y;
        F x=absF(d.y*(p.x*c-p.z*s)+dx*y);
        F z=absF(d.y*(p.z*c+p.x*s)+dz*y);
        // Horizontal motion is at most .653 m plus .106 m shear.
        // A rotated upright oval adds <.46 m. The entire vertical
        // support, including seated figures, fits in [-.04,2.74] m.
        // Cover subtraction and dot-product roundoff, even on a long
        // oblique line cancelling on a sub-metre object.
        float pad=.08f+5.0e-6f*(distance+bands.reach+bands.kiosks+8.f);
        F hz=(1.42f+pad)*absF(dz)+pad*v;
        auto gate=absF(z-v*bands.centre)<hz+v*1.35f;
        if(bands.kiosks>0.f)gate=gate|(absF(z-v*(bands.kiosks-1.35f))<hz+v*1.65f);
        return any(gate&(x<v*(bands.reach+pad)+(1.42f+pad)*absF(dx)));
    }
    // A distant upright citizen consists of a single oval. Its largest
    // normalised scale is 1.922 / 1.810. Half-widths sum to less than
    // .46 m, and its maximum surveyed seat plus torso is below 2.4 m.
    // Every endpoint also encloses the .0025 m BVH allowance. Decline
    // all articulated people, inclined streets, vehicles and unusual
    // supports. The point of origin is exactly Unit::draw's subtraction.
    static bool span(Range& box,const Parcel& lot,const metro::Board::Group& actors){
        if(actors.empty()||actors.size()>48)return false;
        for(auto& u:actors){
            if(u.kind!=civic::Kind::Person||u.pose||!(u.perceived>592.)||
               u.side||u.grade!=0||u.bearing!=0||!std::isfinite(u.yaw)||
               !(u.seatHeight>=0.f&&u.seatHeight<=1.4f))return false;
            auto p=u.p-lot.p;
            if(!(std::abs(p.x)<65536.&&std::abs(p.y)<65536.&&std::abs(p.z)<65536.))return false;
            box.add({(p-Pt{.55,.04,.55}).f(),(p+Pt{.55,2.50,.55}).f()});
        }
        return true;
    }
    struct Entry {
        std::once_flag once;
        float coarse=0;
        std::atomic<const Page*> ready{nullptr};
        Library::Pointer page;
        Waiting* pending=nullptr;
        const metro::Board::Group* actors=nullptr;
    };
    static constexpr unsigned block=128;
    struct Segment{
        std::atomic<Entry*> rows{nullptr};
        static constexpr unsigned batch=32;
        struct Ticket {
            std::atomic<Waiting*> hints{nullptr};
            ~Ticket(){delete[] hints.load(std::memory_order_relaxed);}
            Waiting* acquire(unsigned k){
                auto* p=hints.load(std::memory_order_acquire);
                if(!p){
                    auto plan=std::make_unique<Waiting[]>(batch);
                    if(hints.compare_exchange_strong(p,plan.get(),std::memory_order_acq_rel))p=plan.release();
                }
                return p+k;
            }
        };
        std::array<Ticket,block/batch> slots;
        Waiting* acquire(unsigned index){return slots[index%block/batch].acquire(index%batch);}
        ~Segment(){delete[] rows.load(std::memory_order_relaxed);}
    };
    // Each directory owns immutable structures and the local actor layer.
    // Nearby shutters may still hold the structure even after the bounded
    // library evicts its address. The same lifetime protects the actor
    // descriptions while a reader compares the previous shutter.
    struct Directory {
        metro::Board traffic;
        std::unique_ptr<Segment[]> pages;
        explicit Directory(size_t n):pages(new Segment[n]){}
    };
    using Window=std::shared_ptr<Directory>;
    using Observer=std::weak_ptr<Directory>;
    static constexpr unsigned views=3;
    Window directory;
    metro::Board& traffic;
    std::array<Observer,views> older;
    unsigned count=0;
    static unsigned policy(){
        static const unsigned n=[](){
            const char* p=std::getenv("PERI_PAGE_LEASE");
            return p?unsigned(std::atoi(p)&7):0u;
        }();
        return n;
    }
    Atlas(const Library& base,Pt origin,double magnification):
        library(base),city(base.index),eye(origin),zoom(magnification),
        directory(std::make_shared<Directory>((city.lots.size()+block-1)/block)),traffic(directory->traffic){
        if(!(policy()&3))return;
        struct Slot {uint64_t city=0;Observer prior;};
        static std::array<Slot,views> ring;
        static std::mutex guard;
        static unsigned head=0;
        std::lock_guard<std::mutex> hold(guard);
        for(unsigned j=0;j<views&&count<(policy()&3);j++){
            auto& p=ring[(head+views-j-1)%views];
            if(p.city==library.identity&&!p.prior.expired())older[count++]=p.prior;
        }
        ring[head]={library.identity,directory};
        head=(head+1)%views;
    }
    // The distant branch in both citizen and person calls Clothes::distant.
    // It uses identity, uniform, seat support, position, frame and action.
    // Gait and expressive timing only enter the nearer articulated branch.
    // Both cohorts must select that distant branch for every actor.
    static bool stationary(const metro::Board::Group* a,const metro::Board::Group* b){
        if(!a||!b||a->size()!=b->size())return false;
        auto same=[](const auto& u,const auto& v){return !std::memcmp(&u,&v,sizeof(u));};
        for(size_t j=0;j<a->size();j++){
            auto& x=(*a)[j];auto& y=(*b)[j];
            if(x.kind!=civic::Kind::Person||x.kind!=y.kind||x.pose||y.pose||
               !(x.perceived>591.&&y.perceived>591.))return false;
            if(x.id!=y.id||x.activity!=y.activity||x.indoor!=y.indoor||x.side!=y.side||
               !same(x.p,y.p)||!same(x.yaw,y.yaw)||!same(x.grade,y.grade)||
               !same(x.length,y.length)||!same(x.bearing,y.bearing)||!same(x.seatHeight,y.seatHeight))
                return false;
        }
        return true;
    }
    Library::Pointer structure(unsigned index,unsigned selected,bool low,
                               const metro::Board::Group* actors)const{
        if(!selected&&(!actors||!count))if(auto p=library.pin(index))return p;
        for(unsigned j=0;j<count;j++){
            auto view=older[j].lock();
            if(!view)continue;
            auto entries=view->pages[index/block].rows.load(std::memory_order_acquire);
            if(!entries)continue;
            for(bool coarse:{low,!low}){
                const auto& cell=entries[index%block+(coarse?block:0)];
                auto p=cell.ready.load(std::memory_order_acquire);
                if(p&&p->level==selected){
                    if(p->structure&&stationary(actors,cell.actors))return cell.page;
                    return p->structure?p->structure:cell.page;
                }
            }
        }
        return library.get(index,selected);
    }

    struct Choice {
        unsigned fine;
        float coarse;
    };
    // Coverage is a function of distance, never crop or frame history.
    // The finer level lasts at least as long as before. Distant grades
    // use shorter intervals because each step spans more metres.
    Choice choose(const Parcel& lot)const{
        const auto axis=LotIndex::bearing(lot.yaw);
        return chooseProjected(lot,LotIndex::oriented(lot,axis),axis);
    }
    Choice chooseProjected(const Parcel& lot,const LotIndex::Box& shape,const LotIndex::Bearing& axis)const{
        double range=std::max(0.,(shape.mid-eye).size()-shape.radius);
        auto rank=architecture::choice(lot.seed,731);
        double footprint=range*(.896+double(rank>>8)*(0.218/16777216.))/zoom;
        // A shop's small fittings disappear behind the opening when
        // seen from the service walk or from high above. Keep the
        // public face and the inhabited upper volume at every angle.
        if(lot.family==13&&(lot.style&tenancy::galleryFlag)){
            Pt v=eye-shape.mid;
            double normal=v.x*axis.s+v.z*axis.c;
            double front=std::clamp((normal+shape.radius)/(range+shape.radius+.01),0.,1.);
            footprint*=3.28-1.42*front;
        }
        auto rank0=std::min(lot.detail,footprint<.117?4u:footprint<.362?3u:footprint<1.17?2u:footprint<3.36?1u:0u);
        if(rank0>=lot.detail||rank0>=4)return {rank0,0};
        const double step=rank0==3?.117:rank0==2?.362:rank0?1.17:3.36;
        const double width=architecture::overlap()*(rank0==0?1./6.:rank0==1?.5:1.);
        if(!(width>0.)||footprint>=step*(1.+width))return {rank0,0};
        double x=std::clamp((footprint/step-1.)/width,0.,1.);
        return {rank0+1,float(x*x*(3.-2.*x))};
    }
    unsigned level(const Parcel& lot)const{
        return choose(lot).fine;
    }
    const Page& front(unsigned index,Vec origin,const V& inverse,const F& cutoff)const{
        if(!early())return get(index);
        Beam query{origin,inverse,cutoff};
        return resolve(index,false,nullptr,&query);
    }
    const Page& get(unsigned index,bool low=false,float* mix=nullptr)const{
        return resolve(index,low,mix,nullptr);
    }
    const Page& resolve(unsigned index,bool low,float* mix,const Beam* beam)const{
        auto& current=directory->pages[index/block].rows;
        Entry* row=current.load(std::memory_order_acquire);
        if(!row){
            auto next=std::make_unique<Entry[]>(block*2);
            if(current.compare_exchange_strong(row,next.get(),std::memory_order_acq_rel))row=next.release();
        }
        if(low){
            auto& fine=row[index%block];
            if(auto p=fine.ready.load(std::memory_order_acquire)){
                if(fine.coarse==0){
                    if(mix)*mix=0;
                    return *p;
                }
            }
        }
        auto& entry=row[index%block+(low?block:0)];
        if(auto p=entry.ready.load(std::memory_order_acquire)){
            if(mix)*mix=entry.coarse;
            return *p;
        }
        std::call_once(entry.once,[&]{
            auto decision=choose(city.lots[index]);
            auto selected=decision.fine;
            if(decision.coarse>0)selected=low?selected-1:selected+5;
            entry.coarse=decision.coarse;
            auto& lot=city.lots[index];
            if(beam&&!selected&&!low&&(early()&2)&&traffic.local){
                Pt a,b;
                if(traffic.local->limit(index,lot,a,b)){
                    Range box{a.f(),b.f()};
                    if(beam->later||!beam->reaches(box)){
                        auto* queued=directory->pages[index/block].acquire(index);
                        entry.page=structure(index,selected,low,nullptr);
                        queued->shell=entry.page.get();
                        queued->box=box;
                        entry.pending=queued;
                        return;
                    }
                }
            }
            if(!selected&&!low&&lot.family==9&&traffic.local&&traffic.local->direct(index,lot)){
                auto fixed=structure(index,selected,false,nullptr);
                Pt strip;
                if((early()&8)&&beam&&beam->primary&&traffic.local->pavement(lot,strip)){
                    auto* queued=directory->pages[index/block].acquire(index);
                    entry.page=std::move(fixed);
                    queued->shell=entry.page.get();
                    queued->pavement(strip,lot.yaw);
                    entry.pending=queued;
                    return;
                }
                auto page=std::make_shared<const Page>(lot,*traffic.local,fixed);
                entry.page=page->mesh.leaves.empty()?std::move(fixed):std::move(page);
                entry.ready.store(entry.page.get(),std::memory_order_release);
                return;
            }
            const bool compare=policy()&4;
            if(compare)entry.actors=traffic.find(lot);
            auto built=structure(index,selected,low,entry.actors);
            auto actors=compare?entry.actors:traffic.find(lot);
            if(actors&&!built->structure&&beam&&(early()&1)&&!selected&&!low&&(lot.family<8||lot.family==13)){
                Range box;
                if(span(box,lot,*actors)&&(beam->later||!beam->reaches(box))){
                    entry.pending=directory->pages[index/block].acquire(index);
                    entry.page=std::move(built);
                    entry.pending->shell=entry.page.get();
                    entry.pending->box=box;
                    entry.actors=actors;
                    return;
                }
            }
            if(actors&&!built->structure)
                entry.page=std::make_shared<const Page>(lot,selected,actors,std::move(built));
            else entry.page=std::move(built);
            entry.ready.store(entry.page.get(),std::memory_order_release);
        });
        if(mix)*mix=entry.coarse;
        // A primary-only miss keeps the shell alive. The first beam
        // inside the envelope, or any shadow, mirror or secondary work,
        // builds the original layer. Both objects remain immutable.
        if(auto* wait=entry.pending){
            // The pavement certificate takes one common camera origin.
            // Every secondary, shadow or rebased query wakes the full page.
            if(beam&&beam->later&&(!wait->street||beam->primary)){
                beam->hidden=wait;
                return *wait->shell;
            }
            if(beam&&!wait->street&&!beam->reaches(wait->box))return *wait->shell;
            std::call_once(wait->wake,[&]{
                if(wait->street){
                    auto page=std::make_shared<const Page>(city.lots[index],*traffic.local,entry.page);
                    if(!page->mesh.leaves.empty())entry.page=std::move(page);
                }else{
                    if(!entry.actors)entry.actors=traffic.find(city.lots[index]);
                    if(entry.actors)entry.page=std::make_shared<const Page>(city.lots[index],0,entry.actors,entry.page);
                }
                entry.ready.store(entry.page.get(),std::memory_order_release);
            });
        }
        return *entry.page;
    }
    static V reciprocal(V d){
        auto inv=[](F x){return 1/signCopy(hi(absF(x),1.e-16f),x);};
        return V(inv(d.x),inv(d.y),inv(d.z));
    }
    static inline bool meets(const Range& box,V p,V scale,F cutoff){
        V a=(V(box.low)-p)*scale,z=(V(box.high)-p)*scale;
        F near=hi(lo(a.x,z.x),hi(lo(a.y,z.y),lo(a.z,z.z)));
        F far=lo(hi(a.x,z.x),lo(hi(a.y,z.y),hi(a.z,z.z)));
        // Intersect two open intervals directly. Both limits must
        // exceed both lower bounds. This leaves just one SIMD predicate.
        return any(lo(far,cutoff)>hi(near,.00072f));
    }
    template<bool secondary,bool detail,bool rigid=false,class Collection=std::vector<unsigned>>
    static inline void layer(const Page& page,Surface& hit,V p,V d,V reciprocal,
                             Collection* shoots=nullptr){
        const auto& mesh=page.mesh;
        const auto& frame=page.alignment;
        // The extra projection uses page-relative floats. Fall back
        // to the original bounds before a large offset consumes the
        // support allowance. All lanes share this one decision.
        bool rotated=!frame.nodes.empty()&&!any(hi(absF(p.x),absF(p.z))>4096.f);
        const auto& nodes=mesh.nodes;
        V boundStart=p,boundScale=reciprocal;
        if(rotated){
            boundStart=frame.turn(p);
            auto inv=[](F x){return 1/signCopy(hi(absF(x),1.e-16f),x);};
            V ray=frame.turn(d);
            boundScale=V(inv(ray.x),reciprocal.y,inv(ray.z));
        }
        auto walk=[&](auto local){
            for(unsigned j=0;j<nodes.size();){
                const auto& node=nodes[j];
                Range box;
                if constexpr(decltype(local)::value)box=frame.nodes[j].box(node.range);
                else box=node.range;
                if(!meets(box,boundStart,boundScale,hit.t)){j=node.count?j+1:node.offset;continue;}
                for(unsigned k=0;k<node.count;++k){
                    const auto& shape=mesh.leaves[node.offset+k];
                    if constexpr(rigid){
                        // A fixed tree envelope contains flexible shoots.
                        // Replay both windward hits and windward misses.
                        if(shape.type>1&&colonies::nursery::leaves(shape.origin)){
                            if constexpr(secondary)shoots->push_back(node.offset+k);
                            else shoots->keep(shape);
                            continue;
                        }
                    }
                    hit.sample<detail,secondary,true,false,rigid>(shape,d,p);
                }
                ++j;
            }
        };
        if(rotated)walk(std::true_type{});
        else walk(std::false_type{});
    }
    static inline void primary(const Page& page,Surface& hit,Vec p,V d,V reciprocal,
                               colonies::LeafPass& shoots,float gain){
        shoots.current={p,gain};
        for(auto layer0=page.first();layer0;layer0=page.next(layer0))
            layer<false,true,true>(*layer0,hit,V(p),d,reciprocal,&shoots);
    }
    template<class Fixed> inline void visit(unsigned index,Surface& hit,Vec p,V d,V reciprocal,
                      colonies::LeafPass& shoots,float gain,Fixed fixed)const{
        auto draw=[&](const Page& visible){
            shoots.current={p,gain};
            for(auto q=visible.first();q;q=visible.next(q)){
                if(!q->structure&&fixed(*q))continue;
                layer<false,true,true>(*q,hit,V(p),d,reciprocal,&shoots);
            }
        };
        if(!(early()&4)){
            draw(front(index,p,reciprocal,hit.t));
            return;
        }
        // The front layer can terminate every ray before reaching a
        // small occupied space. Carry the initial enclosure until the
        // shell has established the actual nearest surface. The beam
        // references hit.t and therefore sees the freshly reduced limit.
        Beam beam{p,reciprocal,hit.t,true};
        beam.primary=true;
        auto& shell=resolve(index,false,nullptr,&beam);
        draw(shell);
        if(beam.hidden&&(beam.hidden->street?onStreet(beam.hidden->bands,p,d):beam.reaches(beam.hidden->box))){
            auto& residents=get(index);
            if(residents.structure)
                layer<false,true,true>(residents,hit,V(p),d,reciprocal,&shoots);
        }
    }
    inline void visit(unsigned index,Surface& hit,Vec p,V d,V reciprocal,
                      colonies::LeafPass& shoots,float gain)const{
        visit(index,hit,p,d,reciprocal,shoots,gain,[](const Page&){return false;});
    }
    template<bool secondary,bool detail> static inline void inside(const Page& page,Surface& hit,V p,V d,V reciprocal){
        for(auto p0=page.first();p0;p0=page.next(p0))layer<secondary,detail>(*p0,hit,p,d,reciprocal);
    }
    template<bool detail> F reflect(Surface& ray,V p,V d,bool background=false)const{
        V scale=reciprocal(d);
        F coarse=0.f;
        if(city.tree.empty())return coarse;
        unsigned stack[48],n=0,j=0;
        for(;;){
            const auto& node=city.tree[j];
            if(meets(node.box,p,scale,ray.t)){
                if(node.count>=8){
                    unsigned right=(node.count-8)>>1;
                    float split=0;std::memcpy(&split,&node.end,sizeof split);
                    bool high=(node.count&1?eye.x:eye.z)>=split;
                    stack[n++]=high?j+1:right;
                    j=high?right:j+1;
                    continue;
                }
                for(unsigned k=0;k<node.count;++k){
                    unsigned id=city.address[node.end+k];
                    const auto& footprint=city.feet[id];
                    if(!meets(footprint.box,p,scale,ray.t))continue;
                    if constexpr(detail){
                        float mix;
                        auto& page=get(id,background,&mix);
                        auto before=ray.t;
                        inside<true,detail>(page,ray,p-V(footprint.base),d,scale);
                        if(mix>0)coarse=sel(ray.t<before,F(mix),coarse);
                    }else inside<true,false>(get(id),ray,p-V(footprint.base),d,scale);
                }
            }
            if(!n)break;
            j=stack[--n];
        }
        if constexpr(detail){
            auto faded=ray.origin<0;
            ray.origin=sel(faded,-1.f-ray.origin,ray.origin);
            return mask(coarse,faded);
        }
        return 0.f;
    }
    // Three rays to equal-area points on the stellar disc share one
    // conservative slab traversal. When the three directions have the
    // same sign on an axis, their nearest possible positive entry uses
    // the smallest reciprocal magnitude. The latest exit uses the largest.
    // Negative times never make a positive interval. Sign changes fall
    // back to the separate exact traversals.
    struct Bundle {
        V directions[3],slow,fast;
#if defined(__AVX512F__) && defined(__BMI2__)
        V beams;
        // A leaf crossed by up to five receiver rays fits all three
        // stellar strata in one packet. Keep the same directions, cutoff,
        // primitive order and opaque-entry test as the ordinary traversal.
        static inline F fold(F x,Mask lanes){
            auto packed=_mm512_maskz_compress_ps(lanes,x.v);
            return F(_mm512_permutexvar_ps(_mm512_setr_epi32(0,1,2,3,4,0,1,2,3,4,0,1,2,3,4,5),packed));
        }
        inline void segment(const Primitive* first,unsigned n,V p,Mask lanes,F live,F& c0,F& c1,F& c2)const{
            V origin{fold(p.x,lanes),fold(p.y,lanes),fold(p.z,lanes)};
            F stop=fold(live,lanes);
            for(unsigned k=0;k<n;++k)stop=Surface::transmit(first[k],origin,beams,stop);
            unsigned open=unsigned(stop>0);
            auto scatter=[&](F old,int offset){
                unsigned closed=_pdep_u32(~(open>>offset),unsigned(lanes));
                return sel(Mask(closed),F(0),old);
            };
            c0=scatter(c0,0);c1=scatter(c1,5);c2=scatter(c2,10);
        }
#endif
        bool valid=false;
        bool reverse[3]{};
        void set(const Vec* rays){
            Vec a{},b{};
            for(int j=0;j<3;j++)directions[j]=V(rays[j]);
#if defined(__AVX512F__) && defined(__BMI2__)
            beams=sel(Mask(31),directions[0],sel(Mask(31u<<5),directions[1],directions[2]));
#endif
            auto span=[&](int i,float x,float y,float z,float& first,float& last){
                float large=std::max({x,y,z}),small=std::min({x,y,z});
                if(!(small>1.e-10f||large< -1.e-10f))return false;
                reverse[i]=large<0;
                first=1.f/(reverse[i]?small:large);
                last=1.f/(reverse[i]?large:small);
                return true;
            };
            valid=span(0,rays[0].x,rays[1].x,rays[2].x,a.x,b.x)&&
                  span(1,rays[0].y,rays[1].y,rays[2].y,a.y,b.y)&&
                  span(2,rays[0].z,rays[1].z,rays[2].z,a.z,b.z);
            slow=V(a);fast=V(b);
        }
        inline auto reachesMask(const Range& box,V p,F live)const{
            Vec lo=box.low,up=box.high;
            V a=(V(F(reverse[0]?up.x:lo.x),F(reverse[1]?up.y:lo.y),F(reverse[2]?up.z:lo.z))-p)*slow;
            V z=(V(F(reverse[0]?lo.x:up.x),F(reverse[1]?lo.y:up.y),F(reverse[2]?lo.z:up.z))-p)*fast;
            F near=hi(a.x,hi(a.y,a.z)),far=peri::lo(z.x,peri::lo(z.y,z.z));
            return peri::lo(far,live)>hi(near,.00072f);
        }
        inline bool reaches(const Range& box,V p,F live)const{
            return any(reachesMask(box,p,live));
        }
    };
    static unsigned shadowRoute(){
        static const unsigned mode=[](){
            const char* p=std::getenv("PERI_SHADOW_ROUTE");
            return p?unsigned(std::atoi(p)&3):0u;
        }();
        return mode;
    }
    F blocked(V p,const Bundle& rays,F limit)const{
        const unsigned route=shadowRoute();
        unsigned stack[48],n=0,j=0;
        F c0=limit,c1=limit,c2=limit,live=limit;
        for(;;){
            const auto& node=city.tree[j];
            if(rays.reaches(node.box,p,live)){
                if(node.count>=8){
                    unsigned right=(node.count-8)>>1;
                    float split=0;std::memcpy(&split,&node.end,sizeof split);
                    // Each sample stops on its first opaque entry. Visit
                    // the near side in the direction common to this bundle.
                    bool high=route&1?rays.reverse[node.count&1?0:2]:(node.count&1?eye.x:eye.z)>=split;
                    stack[n++]=high?j+1:right;
                    j=high?right:j+1;
                    continue;
                }
                for(unsigned k=0;k<node.count;++k){
                    unsigned id=city.address[node.end+k];
                    const auto& footprint=city.feet[id];
                    if(!rays.reaches(footprint.box,p,live))continue;
                    V start=p-V(footprint.base);
                    // Resolve the static mesh before its moving occupants.
                    // The pavement test requires a shared camera origin.
                    // Shadow rays still evaluate road occupants immediately.
                    Beam beam{{},rays.fast,live,true};
                    const auto& page=resolve(id,false,nullptr,route&2?&beam:nullptr);
                    const auto* first=page.first();
                    const auto* second=page.next(first);
                    for(auto layer=first;layer;layer=layer==first?second:nullptr){
                        const auto& mesh=layer->mesh;
                        for(unsigned u=0;u<mesh.nodes.size();){
                            const auto& q=mesh.nodes[u];
                            auto lanes=rays.reachesMask(q.range,start,live);
                            if(!any(lanes)){u=q.count?u+1:q.offset;continue;}
                            if(q.count){
#if defined(__AVX512F__) && defined(__BMI2__)
                                if(__builtin_popcount(unsigned(lanes))<=5)
                                    rays.segment(mesh.leaves.data()+q.offset,q.count,start,lanes,live,c0,c1,c2);
                                else
#endif
                                for(unsigned a=0;a<q.count;++a){
                                    const auto& prim=mesh.leaves[q.offset+a];
                                    V local=Surface::relative(prim,start);
                                    c0=Surface::transmit<true>(prim,local,rays.directions[0],c0);
                                    c1=Surface::transmit<true>(prim,local,rays.directions[1],c1);
                                    c2=Surface::transmit<true>(prim,local,rays.directions[2],c2);
                                }
                                live=hi(c0,hi(c1,c2));
                                if(!any(live>0))return mask(3.f,limit>0);
                            }
                            ++u;
                        }
                        // The original three-ray slab predicate receives
                        // the updated live mask and the lot-relative start.
                        if(layer==first&&beam.hidden&&rays.reaches(beam.hidden->box,start,live)){
                            auto& actors=get(id);
                            if(actors.structure)second=&actors;
                        }
                    }
                }
            }
            if(!n)break;
            j=stack[--n];
        }
        return mask(1.f,c0<limit)+mask(1.f,c1<limit)+mask(1.f,c2<limit);
    }
    void attach(yard::paths::Scene& scene)const{
        scene.pager=this;
        scene.transport=[](const void* ctx,Surface& hit,V p,V d){
            return Transfer::cast(*static_cast<const Atlas*>(ctx),hit,p,d);
        };
        scene.neighbours=[](const void* ctx,const Range& bounds,void* arg,yard::paths::Scene::Group add){
            auto& atlas=*static_cast<const Atlas*>(ctx);
            auto& city=atlas.city;
            if(city.tree.empty())return;
            unsigned stack[48],n=0,j=0;
            for(;;){
                const auto& node=city.tree[j];
                if(yard::paths::Scene::overlaps(node.box,bounds)){
                    if(node.count>=8){
                        stack[n++]=(node.count-8)>>1;++j;continue;
                    }
                    for(unsigned k=0;k<node.count;k++){
                        unsigned id=city.address[node.end+k];
                        const auto& footprint=city.feet[id];
                        if(!yard::paths::Scene::overlaps(footprint.box,bounds))continue;
                        float overlap;
                        const auto& page=atlas.get(id,false,&overlap);
                        for(auto p=page.first();p;p=page.next(p))add(arg,p->mesh,footprint.base,overlap);
                    }
                }
                if(!n)break;
                j=stack[--n];
            }
        };
        scene.visit=[](const void* ctx,Surface& ray,V p,V d,bool detail,bool background){
            auto self=static_cast<const Atlas*>(ctx);
            return detail?self->reflect<true>(ray,p,d,background):self->reflect<false>(ray,p,d);
        };
    }
};

// Each sun has a sparse orthographic atlas. Project only the rectangles
// reached by a shading query. Light-space coordinates stay in the same
// global chart on every worker and for every camera band.
struct Sun {
    static constexpr unsigned side=4092;
    unsigned span=6;
    // Preserve the fast immutable prefix on every active light.
    // Charge it as it grows to one global resident-table budget.
    // Three cameras times two lights previously held 136 MiB each.
    static constexpr size_t maxBytes=64u<<20,windowBytes=816u<<20;
    int slabDepth=128;
    mutable std::atomic<size_t> resident{0};
    static constexpr unsigned buckets=8192;
    mutable std::array<std::mutex,512> writers;
    static unsigned policy(){
        static const unsigned mode=[](){
            const char* p=std::getenv("PERI_FABRIC_CAST");
            return p?unsigned(std::atoi(p)&7):7u;
        }();
        return mode;
    }
    struct Tile {
        Table shadows;
        unsigned address;
        Tile* next=nullptr;
    };
    // The projected shapes have no references back into the camera.
    // Keep a small immutable hot prefix on each light. Every overflow
    // competes for the same worker budget, so a grazing view can reuse
    // the space left by views that need only a few cells. The bounded
    // LRU evicts a name, never a table still held by a reader.
    struct WorkingSet {
        using Handle=std::shared_ptr<const Tile>;
        // The lifetime identifies one immutable lighting directory across
        // allocator address reuse. Slots are local to the render thread.
        // Weak ownership lets the global byte policy reclaim a table at
        // any moment. Only the ordinary stack Lease protects a reader.
        static uint64_t acquireLifetime(){
            static std::atomic<uint64_t> next{1};
            return next.fetch_add(1,std::memory_order_relaxed);
        }
        const uint64_t lifetime=acquireLifetime();
        struct Local {
            std::weak_ptr<const Tile> tile;
            uint64_t generation=0;
            unsigned key=0;
        };
        Local& slot(unsigned key)const{
            static thread_local Local cache[256];
            unsigned tag=key*2654435761u+unsigned(lifetime)*0x7feb352du;
            return cache[tag>>24];
        }
        Handle recent(unsigned key,float minimum)const{
            auto& at=slot(key);
            if(at.generation!=lifetime||at.key!=key)return {};
            auto handle=at.tile.lock();
            if(handle&&handle->shadows.minimum<=minimum)return handle;
            return {};
        }
        void remember(const Handle& p)const{
            auto& at=slot(p->address);
            at.generation=lifetime;at.key=p->address;at.tile=p;
        }
        struct Directory;
        struct Item {Handle p;size_t bytes;std::shared_ptr<Directory> host;};
        struct Directory {
            std::unordered_map<unsigned,std::list<Item>::iterator> entries;
        };
        struct Pool {
            std::list<Item> recent;
            std::mutex guard;
            size_t used=0,pinned=0;
            bool admit(size_t bytes){
                if(bytes>windowBytes-pinned)return false;
                while(used+bytes>windowBytes){
                    auto& item=recent.back();
                    item.host->entries.erase(item.p->address);
                    used-=item.bytes;
                    recent.pop_back();
                }
                used+=bytes;
                return true;
            }
        };
        static std::shared_ptr<Pool> worker(){
            static auto p=std::make_shared<Pool>();
            return p;
        }
        const std::shared_ptr<Pool> pool=worker();
        const std::shared_ptr<Directory> directory=std::make_shared<Directory>();
        std::atomic<size_t> reserved{0};
        bool protect(size_t requested){
            // Round up in small blocks so the ordinary miss still
            // publishes without taking the directory lock.
            constexpr size_t block=1u<<20;
            if(requested<=reserved.load(std::memory_order_relaxed))return true;
            std::lock_guard<std::mutex> hold(pool->guard);
            size_t had=reserved.load(std::memory_order_relaxed);
            if(requested<=had)return true;
            size_t next=(requested+block-1)&~(block-1);
            if(!pool->admit(next-had))return false;
            pool->pinned+=next-had;
            reserved.store(next,std::memory_order_relaxed);
            return true;
        }
        ~WorkingSet(){
            std::lock_guard<std::mutex> hold(pool->guard);
            size_t bytes=reserved.load(std::memory_order_relaxed);
            pool->used-=bytes;
            pool->pinned-=bytes;
            for(auto& slot:directory->entries){
                pool->used-=slot.second->bytes;
                pool->recent.erase(slot.second);
            }
        }
        Handle borrow(unsigned key,float minimum){
            auto& entries=directory->entries;
            std::lock_guard<std::mutex> hold(pool->guard);
            auto it=entries.find(key);
            if(it==entries.end()||it->second->p->shadows.minimum>minimum)return {};
            auto& recent=pool->recent;
            recent.splice(recent.begin(),recent,it->second);
            return it->second->p;
        }
        Handle retain(std::unique_ptr<Tile> tile,size_t bytes){
            Handle value=std::move(tile);
            unsigned key=value->address;
            bytes+=128; // shared ownership, list and index node
            std::lock_guard<std::mutex> hold(pool->guard);
            auto& recent=pool->recent;
            auto& used=pool->used;
            auto& entries=directory->entries;
            auto it=entries.find(key);
            if(it!=entries.end()){
                if(it->second->p->shadows.minimum<=value->shadows.minimum)return it->second->p;
                used-=it->second->bytes;
                recent.erase(it->second);
                entries.erase(it);
            }
            if(!pool->admit(bytes))return value;
            recent.push_front({value,bytes,directory});
            entries.emplace(key,recent.begin());
            return value;
        }
    };

    mutable WorkingSet overflow;

    std::array<std::atomic<Tile*>,buckets> cells;
    const Atlas* atlas=nullptr;
    Table map;
    double step=0;
    Sun(){for(auto& it:cells)it.store(nullptr,std::memory_order_relaxed);}
    ~Sun(){
        for(auto& it:cells){
            auto p=it.load(std::memory_order_relaxed);
            while(p){auto q=p->next;delete p;p=q;}
        }
    }
    int samples=0;
    Vec angles[24];
    Atlas::Bundle bundle;
    void prepare(const Atlas& view,Pt direction,double angle){
        atlas=&view;
        static const int trial=[](){
            const char* p=std::getenv("PERI_FABRIC_SPAN");
            return p?std::atoi(p):0;
        }();
        step=std::max(1.75,std::ceil((view.city.radius+200.)*2./side));
        // At altitude, broad pixels may touch a single receiver in
        // a projection cell. Once two or more samples span its side,
        // construct neighboring cells together to share the same caster
        // traversal. Each receiver still uses the original cell, plane
        // order, stellar aperture and slab cut.
        const double distance=view.eye.size();
        const bool high=view.eye.y>34000.;
        const bool sparse=high&&distance>.5*step*view.zoom;
        // The upper half of the 2 to 6 m transition still requests
        // projected silhouettes alongside the stellar rays. Those
        // receivers occupy many neighboring cells. Share their parcel
        // walk while retaining each cell's exact projection and depth.
        const bool blend=high&&distance>=4.*view.zoom&&distance<6.*view.zoom;
        span=trial==1||trial==2||trial==3||trial==6||trial==12||trial==22||trial==31?unsigned(trial):
             (sparse?1u:blend?6u:3u);
        Pt n=direction.unit();
        // One slab spans at most 128 metres vertically, even on an
        // oblique line through developed blocks. At a grazing angle
        // many receivers share almost the same upstream silhouettes.
        // Extend only the upstream candidate set. The optical query
        // always compares each caster against the exact receiver.
        static const int overrideDepth=[](){
            const char* p=std::getenv("PERI_CAST_SLAB");
            return p?std::clamp(std::atoi(p),0,4096):-1;
        }();
        while(slabDepth<1024&&std::abs(n.y)*(2*slabDepth)<=128.)slabDepth*=2;
        if(overrideDepth>=0)slabDepth=overrideDepth;
        Pt a=(std::abs(n.y)<.8?Pt{0,1,0}:Pt{1,0,0}).cp(n).unit();
        map.frame={a,n.cp(a),n,{0,0,0}};
        map.side=side;map.gap=float(step);map.density=float(1./step);
        map.ordered=true;map.sunAngle=angle;map.relative=true;
        map.provider=this;
        samples=[](){
            const char* p=std::getenv("PERI_FABRIC_RAYS");
            return p?std::clamp(std::atoi(p),0,24):3;
        }();
        for(int j=0;j<samples;++j){
            double r=samples==1?0.:std::sqrt((j+.5)/samples)*map.sunAngle;
            double az=2.399963229728653*j;
            angles[j]=(map.frame.l+map.frame.a*(r*std::cos(az))+map.frame.b*(r*std::sin(az))).unit().f();
        }
        if(samples==3)bundle.set(angles);
        if(samples>0){
            map.remote=[](const void* ctx,V hit,V normal,F size,F fallback){
                return static_cast<const Sun*>(ctx)->distant(hit,normal,size,fallback);
            };
        }
        static const bool witness=[](){
            const char* text=std::getenv("PERI_CAST_PROOF");
            return !text||std::atoi(text)!=0;
        }();
        // On shallow sweeps each aperture can overlap kilometres of
        // structure. First search for a complete opaque obstruction.
        constexpr size_t hintBytes=(hints+buckets)*sizeof(std::atomic<uint64_t>);
        if(witness&&slabDepth>0&&std::abs(n.y)*slabDepth<span*step+8.4&&
           (!(CastBank::mode()&1)||(CastBank::mode()&2))&&overflow.protect(hintBytes)){
            resident.store(hintBytes,std::memory_order_relaxed);
            recent=std::make_unique<std::atomic<uint64_t>[]>(hints);
            miss=std::make_unique<std::atomic<uint64_t>[]>(buckets);
            for(unsigned j=0;j<hints;++j)recent[j].store(0,std::memory_order_relaxed);
            for(unsigned j=0;j<buckets;++j)miss[j].store(0,std::memory_order_relaxed);
            map.probe=[](const void* ctx,unsigned x,unsigned y,V p,F w,F bias,Table::Test active){
                return static_cast<const Sun*>(ctx)->covered(x,y,p,w,bias,active);
            };
        }
        map.slabs=[](const void* ctx,unsigned x,unsigned y,float minimum,Table::Lease& lease)->const Table&{
            auto self=static_cast<const Sun*>(ctx);
            return self->at(x/self->span,y/self->span,minimum,lease);
        };
    }
    F distant(V point,V normal,F width,F fallback)const{
        V direction(map.frame.l.f());
        F incidence=dot(normal,direction);
        auto active=incidence>0;
        if(!any(active))return fallback;
        F bias=hi(.00072f,1.53e-6f*len(point));
        V p=point+normal*bias;
        // Equal-area strata of the true stellar disk. Every sample
        // enters the same resident lot geometry as camera and bounce
        // rays, with a deterministic direction independent of sharding.
        if(bundle.valid&&(Table::blockers()&1)&&!atlas->city.tree.empty()){
            F count=atlas->blocked(p,bundle,mask(87000.f,active));
            return lo(fallback,1.f-count*(1.f/samples));
        }
        F count=0;
        for(int i=0;i<samples;++i){
            Surface ray(mask(87000.f,active));
            atlas->reflect<false>(ray,p,V(angles[i]));
            count=count+mask(1.f,active&(ray.t<87000.f));
        }
        return lo(fallback,1.f-count*(1.f/samples));
    }
    // Each remembered address is a hint, never a cached shadow value.
    // Re-evaluate the exact physical silhouette on all active receivers.
    static constexpr unsigned hints=1<<15;
    std::unique_ptr<std::atomic<uint64_t>[]> recent,miss;
    // Static deck hulls and occupied buildings use the same opaque
    // test. Moving vehicles and changing detail remain in projectCell.
    static bool fixedMass(int family){return family<=8;}
    void projectBuilding(Table& q,unsigned id)const{
        auto lot=atlas->city.lots[id];
        auto choice=atlas->choose(lot);
        if(choice.coarse>0||!fixedMass(lot.family))return;
        lot.detail=choice.fine;
        static thread_local yard::Kit structure;
        structure.parts.clear();structure.identity=0;
        if(lot.family<8)architecture::Builder(structure,lot).construct(false);
        else developSite(structure,lot);
        const auto& f=map.frame;
        q.frame=f;
        auto& source=structure.parts;
        constexpr double pad=4.2;
        for(const auto& s:source){
            if(s.type!=3||s.origin<0||colonies::nursery::leaves(s.origin))continue;
            if(std::min({s.half.x,s.half.y,s.half.z})<.12)continue;
            auto size=[&](Pt n){
                return std::abs(n.dp(s.u))*s.half.x+std::abs(n.dp(s.v))*s.half.y+std::abs(n.dp(s.w))*s.half.z;
            };
            auto r=s.mid-f.origin;
            auto o=f.xy(r);
            double ex=size(f.a),ey=size(f.b),ez=size(f.l);
            double blur=std::min(pad,.47+map.sunAngle*std::max(0.,s.mid.y+size(yard::alongY))/std::max(.10,std::abs(f.l.y)));
            if(q.lens.empty()){q.lens.reserve(source.size());q.planes.reserve(12*source.size());}
            yard::umbra::Lens k{float(o.x),float(o.y),float(f.l.dp(r)),float(ex),float(ey),float(ez),
                float(blur),float(std::min(ex,ey)),unsigned(q.planes.size()),s.type,0,0};
            q.addEdges(k,s);
            q.lens.push_back(k);
        }
        if(source.capacity()>4096)std::vector<Form>().swap(source);
    }
    bool covered(unsigned x,unsigned y,V p,F width,F bias,Table::Test active)const{
        const auto& city=atlas->city;
        if(!city.screen.count)return false;
        const auto& f=map.frame;
        unsigned cell=x/span+side*(y/span);
        const float floor=Table::Envelope::range(active,p.z).low;
        unsigned i=(cell*2654435761u)>>(32-13);
        // An unsuccessful preflight pays for the complete ordered
        // table on this packet. Reuse it until the depth extends.
        float level=float(std::floor(double(floor)/slabDepth));
        uint32_t bits;std::memcpy(&bits,&level,sizeof(bits));
        uint64_t stamp=(uint64_t(cell+1)<<32)|bits;
        if(miss[i].load(std::memory_order_relaxed)==stamp)return false;
        // A collision only changes which lot is tested first.
        // Partial proofs are discarded on the ordinary path.
        unsigned lane=unsigned(__builtin_ctz(Table::bits(active)));
        int u4=int(p.x.v[lane]*float(4./step)),v4=int(p.y.v[lane]*float(4./step));
        unsigned h=(unsigned(u4)*257u+unsigned(v4))*2654435761u;
        auto& token=recent[h>>(32-15)];
        auto hit=F(0)>0;
        uint64_t before=token.load(std::memory_order_relaxed),after=before;
        unsigned last=unsigned(before),second=unsigned(before>>32);
        auto consider=[&](unsigned id){
            Table::Lease lease;
            const auto& test=at(id,0,-1.e28f,lease,true);
            auto old=hit;
            hit=test.covered(p,width,bias,active,hit);
            if(Table::bits(hit)==Table::bits(old))return false;
            if(unsigned(after)!=id+1)after=(after<<32)|(id+1);
            if(Table::bits(hit)!=Table::bits(active))return false;
            if(after!=before)token.store(after,std::memory_order_relaxed);
            return true;
        };
        if(last&&consider(last-1))return true;
        if(second&&consider(second-1))return true;
        auto a=Table::Envelope::range(active,p.x),b=Table::Envelope::range(active,p.y);
        LotIndex::Sweep box(f.a,f.b,.5*(a.low+a.high),.5*(b.low+b.high),
                          .5*(a.high-a.low)+city.screen.guard,.5*(b.high-b.low)+city.screen.guard);
        // Visit the existing packet hierarchy along the light.
        // A missed candidate simply falls back to the full solver.
        auto search=[&](auto& call,unsigned tier,unsigned group)->bool{
            const auto& node=city.screen.levels[tier][group];
            unsigned mask=box.mask(node);
            if(!mask)return false;
            V m(F(_mm512_load_ps(node.x)),F(_mm512_load_ps(node.y)),F(_mm512_load_ps(node.z)));
            V size(F(_mm512_load_ps(node.a)),F(_mm512_load_ps(node.b)),F(_mm512_load_ps(node.c)));
            auto n=f.l.f();
            V axis(Vec{std::abs(n.x),std::abs(n.y),std::abs(n.z)});
            mask&=Table::bits(dot(V(n),m)+dot(axis,size)>floor-.125f);
            while(mask){
                unsigned k=group*colonies::sight::lanes+unsigned(__builtin_ctz(mask));
                mask&=mask-1;
                if(tier){
                    if(k>=city.screen.levels[tier-1].size())break;
                    if(call(call,tier-1,k))return true;
                }else{
                    if(k>=city.screen.count)break;
                    unsigned id=city.address[k];
                    if(id+1==last||id+1==second||!fixedMass(city.lots[id].family))continue;
                    if(consider(id))return true;
                }
            }
            return false;
        };
        if(search(search,city.screen.height,0))return true;
        miss[i].store(stamp,std::memory_order_relaxed);
        return false;
    }

    void projectCell(Table& q,float minimum)const{
        const int slab=slabDepth;
        const auto& f=map.frame;
        double u=(q.firstColumn+.5*span-.5*side)*step;
        double v=(q.first+.5*span-.5*side)*step;
        constexpr double pad=4.2;
        double radius=.5*span*step+pad+.11;
        static thread_local yard::Kit reserve;
        yard::Kit fallback;
        auto& occluders=policy()&2?reserve:fallback;
        occluders.parts.clear();occluders.identity=0;
        static thread_local CastBank::View borrowed;
        const bool borrowing=(CastBank::projection()&1)&&(CastBank::mode()&1)&&CastBank::limit();
        if(borrowing)borrowed.begin();
        atlas->city.swept(f.a,f.b,u,v,radius,radius,[&](unsigned id){
            auto lot=atlas->city.lots[id];
            if(slab){
                // The indexed lot bound includes the developed envelope.
                // Keep moving loads and passengers wherever they stand.
                auto box=LotIndex::bound(lot);
                const auto& n=f.l;
                double depth=n.dp(box.mid)+std::abs(n.x)*box.half.x+
                    std::abs(n.y)*box.half.y+std::abs(n.z)*box.half.z;
                if(depth+.125<minimum&&!atlas->traffic.find(lot))return;
            }
            auto choice=atlas->choose(lot);
            lot.detail=choice.fine;
            size_t start=occluders.parts.size();
            bool includeBase=true;
            if((policy()&4)&&lot.family<8){
                // The arcade, seals, signs and canopy are entirely below
                // 9.03 metres. This tests that complete storey against
                // the same guarded projection used by the parcel tree.
                auto shortLot=lot;
                shortLot.height=std::min(lot.height,9.12);
                auto box=LotIndex::bound(shortLot);
                auto touches=[&](Pt axis,double centre){
                    double range=radius+std::abs(axis.x)*box.half.x+
                        std::abs(axis.y)*box.half.y+std::abs(axis.z)*box.half.z;
                    return std::abs(axis.dp(box.mid)-centre)<=range;
                };
                bool visible=touches(f.a,u)&&touches(f.b,v);
                includeBase=visible||choice.coarse>0;
            }
            bool shared=(CastBank::mode()&1)&&CastBank::limit();
            if(shared){
                // Only immutable vertices are shared. Each cut reprojects
                // the same ordered list at the current star and distance.
                if(borrowing)atlas->library.casting.admit(borrowed,occluders.parts,id,lot,includeBase,
                    f.a,f.b,u,v,radius,choice.coarse,f.l,minimum);
                else atlas->library.casting.append(occluders.parts,id,lot,includeBase,
                    f.a,f.b,u,v,radius,choice.coarse);
            }else if(!includeBase)architecture::Builder(occluders,lot).construct(false);
            else developSite(occluders,lot);
            // The common walls are exact. Reduce projected area only
            // on fine pieces lost in the coarser architecture.
            if(!shared&&choice.coarse>0){
                static thread_local yard::Kit low;
                low.parts.clear();
                --lot.detail;developSite(low,lot);
                size_t k=0;
                for(size_t j=start;j<occluders.parts.size();j++){
                    auto& shape=occluders.parts[j];
                    if(k<low.parts.size()&&!std::memcmp(&low.parts[k],&shape,offsetof(Form,origin)+4))++k;
                    else if(shape.type>1&&colonies::nursery::leaves(shape.origin)){
                        shape.section.dx=-choice.coarse;
                        shape.origin=-1.f-shape.origin;
                    }else shape.origin=-choice.coarse;
                }
                if(k<low.parts.size()){
                    occluders.parts.resize(start);
                    ++lot.detail;developSite(occluders,lot);
                }
            }
            // The identical per-camera vehicle poses must also shadow
            // receivers outside this primary ray and tile.
            if(auto actors=atlas->traffic.find(lot))for(auto& actor:*actors){
                if(actor.kind==civic::Kind::Person&&
                    (std::abs(actor.p.dp(f.a)-u)>radius+3.46||
                     std::abs(actor.p.dp(f.b)-v)>radius+3.46))continue;
                size_t head=occluders.parts.size();
                actor.draw(occluders,Pt{0,0,0},choice.fine,lot.world<0?lot.style:lot.world);
                if(borrowing)borrowed.live(occluders.parts.size()-head);
            }
        });
        if(borrowing){
            borrowed.finish(occluders.parts);
            q.build(borrowed,f,side,step,pad);
            borrowed.release();
        }else q.build(occluders.parts,f,side,step,pad);
        if(occluders.parts.capacity()>16384)std::vector<Form>().swap(occluders.parts);
    }
    const Table& at(unsigned x,unsigned y,float z,Table::Lease& lease,bool building=false)const{
        const int slab=slabDepth;
        // For each packet keep the full cell in x/y, removing only
        // geometry wholly behind its least projected depth. A table
        // already covering a greater interval is equally valid.
        const float minimum=slab?float(std::floor(double(z)/slab)*slab):-1.e28f;
        unsigned key=(x+side*y)|(building?0x80000000u:0u);
        auto& head=const_cast<Sun*>(this)->cells[(key*2654435761u)>>(32-13)];
        auto first=head.load(std::memory_order_acquire);
        for(auto p=first;p;p=p->next)if(p->address==key&&p->shadows.minimum<=minimum)return p->shadows;
        // A live name may be reused without the shared construction or
        // recency locks. A miss or expired name uses the full directory.
        if(resident.load(std::memory_order_relaxed)>=maxBytes){
            if(auto cover=overflow.recent(key,minimum)){
                const auto& result=cover->shadows;
                lease=std::move(cover);
                return result;
            }
        }
        // Only callers constructing the same cell share a ticket.
        // Keep the ticket even when the permanent directory is full.
        std::unique_lock<std::mutex> ticket;
        if(policy()&1){
            ticket=std::unique_lock<std::mutex>(writers[(key*2654435761u)>>(32-9)]);
            first=head.load(std::memory_order_acquire);
            for(auto p=first;p;p=p->next)if(p->address==key&&p->shadows.minimum<=minimum)return p->shadows;
        }
        if(resident.load(std::memory_order_relaxed)>=maxBytes){
            if(auto cover=overflow.borrow(key,minimum)){
                overflow.remember(cover);
                const auto& result=cover->shadows;
                lease=std::move(cover);
                return result;
            }
        }
        auto owner=std::make_unique<Tile>();owner->address=key;
        auto& q=owner->shadows;
        q.first=y*span;q.last=(y+1)*span;q.firstColumn=x*span;q.columns=span;
        q.sunAngle=map.sunAngle;q.graduated=true;q.minimum=minimum;
        if(building)projectBuilding(q,x);
        else projectCell(q,minimum);
        auto trim=[](auto& v){if(v.capacity()>v.size()+v.size()/5+128)v.shrink_to_fit();};
        trim(q.lens);trim(q.planes);trim(q.curves);
        trim(q.sprays);trim(q.quadrics);
        auto bytes=sizeof(Tile)+q.lens.capacity()*sizeof(yard::umbra::Lens)+
            q.support.capacity()*sizeof(uint64_t)+q.sprays.capacity()*sizeof(yard::umbra::Table::Frond)+
            q.planes.capacity()*sizeof(yard::umbra::Plane)+
            q.curves.capacity()*sizeof(yard::umbra::Lathe)+
            q.quadrics.capacity()*sizeof(yard::umbra::Table::Outline)+
            (q.spans.capacity()+q.items.capacity())*sizeof(unsigned);
        // Reserve storage before publication. Simultaneous large misses
        // cannot each treat the same remaining capacity as their own.
        size_t used=resident.load(std::memory_order_relaxed);
        while(used<maxBytes){
            const auto planned=used+bytes;
            if(resident.compare_exchange_weak(used,std::min(maxBytes,planned),std::memory_order_relaxed)){
                if(planned>maxBytes)used=maxBytes;
                break;
            }
        }
        if(used>=maxBytes||!overflow.protect(used+bytes)){
            auto cover=overflow.retain(std::move(owner),bytes);
            overflow.remember(cover);
            const auto& result=cover->shadows;
            lease=std::move(cover);
            return result;
        }
        do{
            owner->next=first;
            if(head.compare_exchange_strong(first,owner.get(),std::memory_order_acq_rel)){
                return owner.release()->shadows;
            }
            for(auto p=first;p;p=p->next)if(p->address==key&&p->shadows.minimum<=minimum)return p->shadows;
        }while(true);
    }
};
}
