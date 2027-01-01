#pragma once
#include "parts.hpp"
#include "civ-ground.hpp"
#include "civ-opencut.hpp"
#include "civ-wallstore.hpp"
#include "civ-plantsky.hpp"
#include "civ-tally.hpp"
#include "biomass.hpp"
#include "blade-bank.hpp"
#include "foliage-path.hpp"
#include "seedbed.hpp"
#include "stand-vacancy.hpp"
#include "stand-residency.hpp"
#include "stones.hpp"
#include "habitat-bank.hpp"
#include "city-canopy.hpp"
#include "void-store.hpp"
#include "shoal.hpp"
#include "screen-size.hpp"
#include "climate.hpp"
#include "airflow.hpp"
#include "rookery.hpp"
#include "garden-band.hpp"
#include "cover-grid.hpp"
#include "ground-rows.hpp"
#include "footprint.hpp"
#include "river-echo.hpp"
#include <vector>
#include <memory>
#include <mutex>
#include <functional>
#include <shared_mutex>
#include <condition_variable>
#include <atomic>
#include <exception>
#include <cstring>
namespace peri::geo {
// World-space scatter. A single projected lattice in 3D keeps individual
// plants and stones fixed as the camera moves across coordinate charts.
struct Garden {
    // A worker visits positive contacts far more often than shadows.
    // Keep every ray operand in one aligned record. Row bounds and depth
    // are already present on the fragments that refer to the record.
    struct alignas(64) Blade {
        struct {int x0,x1;} screen;
        Vec center,axis;
        float radius,length,metric,fade,seed;
        int kind;
        float drought;
        // Tissue on stems and exposure on rock. Resolved wood and
        // bud volumes carry their own principal depth instead.
        union {uint32_t rind;float plane;};
    };
    static_assert(sizeof(Blade)==64);
    #include "rounded-shoot.hpp"
    Camera view{};
    GroveLens lens{};
    bool barrenStand=false;
    // Long-term water availability varies by root, even within a single
    // exposed slope. Only the living tissue responds to local drought.
    float dormancy=0,stress=0;
    float crownSeason=0.f;     // this camera's air, shared by every crown representation
    uint8_t leafFamily=0;
    static float waterStress(const Frame& site,float marsh){
        float storage=.229f+.273f*site.layers[8].origin-.196f*site.layers[9].origin+
                      .269f*site.layers[10].origin+.309f*site.layers[11].origin;
        float reserve=smooth1(storage);
        return (1.f-.87f*reserve)*(1.f-.917f*marsh);
    }
    static Vec colorLeaves(Vec p,float dry){
        return crownPopulation::senesce(p,dry);
    }
    Vec dryLeaves(Vec p)const{return colorLeaves(p,stress);}
    V dryLeaves(V p,float dry)const{
        using namespace crownPopulation;
        if(dry<0.f)return mix(p,V(HELD[0],HELD[1],HELD[2]),F(-.62f*dry));
        if(dry>1.f)return mix(dryLeaves(p,1.f),V(TWIGS[0],TWIGS[1],TWIGS[2]),F(std::min(1.f,dry-1.f)));
        if(dry<.001f)return p;
        F age=ease(sat(.17f+(p.y-.76f*p.x-.21f*p.z)*5.f));
        return mix(p,V(.30f*p.x+.80f*p.y,.90f*p.y,.35f*p.z+.30f*p.y),dry*age);
    }
    GardenBand band{};
    Vec upperPlane{},lowerPlane{};
    float upper{},lower{},topCap{},bottomCap{};
    bool columnsClipped=false;
    Vec leftPlane{},rightPlane{};
    float leftLimit{},rightLimit{},leftCap{},rightCap{};
    bool outside(Vec center,float radius)const{
        float z=dot3(view.forward,center),y=dot3(view.up,center);
        if(y>z*upper+radius*topCap||-y>z*lower+radius*bottomCap)return true;
        if(!columnsClipped)return false;
        float x=dot3(view.right,center);
        return (x>z*rightLimit+radius*rightCap)||(-x>z*leftLimit+radius*leftCap);
    }
    void clipTo(const Camera& c){
        columnsClipped=band.left>0||band.right<c.w;
        if(columnsClipped){
            // Include the complete guard tile and an additional four
            // pixels of angular support for filtered silhouettes.
            leftLimit=(c.w-2.f*band.left+8.f)*c.tanHalf/c.h;
            rightLimit=(2.f*band.right-c.w+8.f)*c.tanHalf/c.h;
            leftPlane=step(scale(c.right,-1.f),c.forward,-leftLimit);
            rightPlane=step(c.right,c.forward,-rightLimit);
            leftCap=std::sqrt(1.f+leftLimit*leftLimit);
            rightCap=std::sqrt(1.f+rightLimit*rightLimit);
        }
        upper=(c.h-2.f*band.first+5.f)*c.tanHalf/c.h;
        lower=(2.f*band.last-c.h+5.f)*c.tanHalf/c.h;
        upperPlane=step(c.up,c.forward,-upper);
        lowerPlane=step(scale(c.up,-1.f),c.forward,-lower);
        topCap=std::sqrt(1.f+upper*upper);
        bottomCap=std::sqrt(1.f+lower*lower);
    }
    static constexpr int partsPerView=4;
    // Work inside one preparation, one item at a time. Whoever would wait
    // takes the next item. An item only fills a store by its own key, so
    // neither the order nor the number of threads can change a picture.
    struct Crew {
        std::mutex& guard;
        std::condition_variable& done;
        struct Batch {std::function<void(size_t)> one;size_t n=0,next=0,left=0;};
        std::vector<Batch*> open;
        int idle=0;                               // threads in share() that wait for what others make
        std::unique_ptr<Batch> first;             // what every part needs before it can start
        void start(Batch& b,size_t n){
            b.n=b.left=n;
            if(n){open.push_back(&b);done.notify_all();}
        }
        void take(std::unique_lock<std::mutex>& lock,Batch& b){
            const size_t i=b.next++;
            if(b.next==b.n)open.erase(std::find(open.begin(),open.end(),&b));
            lock.unlock();b.one(i);lock.lock();
            if(!--b.left||idle)done.notify_all();
        }
        template<class Until> void wait(std::unique_lock<std::mutex>& lock,Until until){
            while(!until()){
                if(open.empty())done.wait(lock);
                else take(lock,*open.front());
            }
        }
        void finish(std::unique_lock<std::mutex>& lock,Batch& b){
            while(b.next<b.n)take(lock,b);
            wait(lock,[&]{return !b.left;});
        }
        template<class One> void run(size_t n,One one){
            if(!n)return;
            Batch b;b.one=one;
            std::unique_lock<std::mutex> lock(guard);
            start(b,n);finish(lock,b);
        }
        // Own items and those of the others, oldest first, until none is
        // left to take. Nobody starts to draw while there is one. Until all
        // the caller needs stands, also what others make for it, the caller
        // does other work: other() makes one more thing, or says there is none.
        template<class One,class Until,class Other> void share(size_t n,One one,Until until,Other other){
            Batch b;b.one=one;
            std::unique_lock<std::mutex> lock(guard);
            start(b,n);
            for(;;){
                if(!open.empty()){take(lock,*open.front());continue;}
                if(!b.left&&until())return;
                lock.unlock();const bool did=other();lock.lock();
                if(did){if(idle)done.notify_all();continue;}
                if(!open.empty())continue;
                if(b.left)done.wait(lock);        // its last item wakes everybody
                else if(!until()){++idle;done.wait(lock);--idle;}
            }
        }
        // The first caller names the items. All callers need the same ones.
        template<class One> void once(size_t n,One one){
            std::unique_lock<std::mutex> lock(guard);
            if(!first){first=std::make_unique<Batch>();first->one=one;start(*first,n);}
            finish(lock,*first);
        }
    };
    Crew* crew=nullptr;
    int shard=0,shards=1,nParts=1;
    const Garden* parts[partsPerView*2]{};
    std::vector<int> shadows,branchEnd,standStart;
    int columns=0,body=-1;
    // Projection counts vary by orders of magnitude as nearby hills
    // enter a long view. Reuse fixed pages across cameras so that adding
    // a new row of trees never relocates all the preceding contacts.
    template<class Item> struct Pages {
        static constexpr size_t sizePerPage=256;
        struct Page {Item data[sizePerPage];};
        std::vector<std::unique_ptr<Page>> pages;
        size_t used=0;
        size_t size()const{return used;}
        bool empty()const{return used==0;}
        // Pages no list needs now, for the next list of any view, tile or
        // thread. A list that was long once holds no memory for ever.
        struct Spare {
            static constexpr size_t most=(size_t(128)<<20)/sizeof(Page);
            std::mutex guard;std::vector<std::unique_ptr<Page>> list;
            static Spare& get(){static Spare s;return s;}
        };
        static std::unique_ptr<Page> fetch(){
            {
                auto& s=Spare::get();
                std::lock_guard<std::mutex> hold(s.guard);
                if(!s.list.empty()){auto p=std::move(s.list.back());s.list.pop_back();return p;}
            }
            return std::unique_ptr<Page>(new Page);
        }
        void clear(){
            used=0;
            if(pages.empty())return;
            {
                auto& s=Spare::get();
                std::lock_guard<std::mutex> hold(s.guard);
                while(!pages.empty()&&s.list.size()<Spare::most){s.list.push_back(std::move(pages.back()));pages.pop_back();}
            }
            pages.clear();
        }
        Item& operator[](size_t i){return pages[i/sizePerPage]->data[i%sizePerPage];}
        const Item& operator[](size_t i)const{return pages[i/sizePerPage]->data[i%sizePerPage];}
        void push_back(const Item& item){
            if(used==sizePerPage*pages.size())pages.push_back(fetch());
            (*this)[used++]=item;
        }
        // Takes over the pages of another list behind the present ones and
        // returns the number of its first item. Spare pages go back.
        size_t adopt(Pages& b){
            const size_t first=(used+sizePerPage-1)/sizePerPage,n=(b.used+sizePerPage-1)/sizePerPage;
            if(!n)return used;
            for(size_t i=0;i<n;++i){
                if(first+i<pages.size())pages[first+i].swap(b.pages[i]);
                else pages.push_back(std::move(b.pages[i]));
            }
            size_t kept=0;
            for(auto& p:b.pages)if(p)b.pages[kept++].swap(p);
            b.pages.resize(kept);
            used=first*sizePerPage+b.used;b.used=0;
            return first*sizePerPage;
        }
        Pages()=default;
        Pages(Pages&& b) noexcept { *this=std::move(b); }
        Pages& operator=(Pages&& b) noexcept {
            if(this!=&b){pages.swap(b.pages);used=b.used;b.clear();}
            return *this;
        }
        Pages(const Pages& b){*this=b;}
        Pages& operator=(const Pages& b){
            if(this==&b)return *this;
            clear();
            for(size_t i=0;i<b.size();i++)push_back(b[i]);
            return *this;
        }
    };
    Pages<Blade> list;
    // Each 32 x 16 tile records the covered scanlines and the offset
    // of every covered ray packet. Rejection needs a single local word
    // and does not touch the actual primitive before a possible hit.
    struct Fragment {int index;uint32_t mask; float distance,bound;};
    std::vector<std::vector<Fragment>> tiles;
    static constexpr int rowSize=16;
    // The ground of a part is sown in slices, each a job of its own. A
    // slice keeps what falls on each row of tiles in a plain list. The
    // lists are joined in the order of the slices, never of the threads.
    static constexpr int sowSlices=16,treeSlices=12,mostSlices=16;
    int slice=-1;                    // -1 the whole part, 0 the part itself, above: a helper
    bool streaming=false;
    struct TilePut {int bin;Fragment piece;};
    std::vector<std::vector<TilePut>> tilePuts;
    static constexpr int rays=sizeof(F)/sizeof(float);
    static Vec add(Vec a,Vec b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
    static Vec scale(Vec a,float t){return {a.x*t,a.y*t,a.z*t};}
    static Vec cross3(Vec a,Vec b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
    static float dot3(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
    static Vec unit(Vec a){return scale(a,1.f/std::sqrt(dot3(a,a)));}
    static float smooth1(float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
    #include "focal.hpp"
    #include "sun-brush.hpp"
    #include "tree-light.hpp"
    #include "crown-light.hpp"
    // Keep only the first solid section crossing the soil tangent.
    // Spring blades and loose leaves do not grow opaque collars.
    struct RootStub {
        bool live=false;
        Vec root{},normal{},point{},axis{};
        float radius=0.f,length=0.f;
        void touch(Vec center,Vec direction,float r,float l,float taper){
            float delta=dot3(direction,normal);
            if(std::abs(delta)<.17f||l<.0001f)return;
            float t=dot3(diff(root,center),normal)/delta;
            if(std::abs(t)>l)return;
            float a=r*(1.f+(t/l*.5f+.5f)*(taper-1.f));
            float height=(delta>0.f?l-t:l+t)*std::abs(delta);
            a=std::min(a,height);
            if(a<=radius)return;
            float run=std::min(4.f*a,delta>0.f?l-t:l+t);
            float tip=r*(1.f+((t+(delta>0.f?run:-run))/l*.5f+.5f)*(taper-1.f));
            radius=std::min(a,std::max(.75f*a,.5f*(a+tip)));
            length=std::min(4.f*radius,run);
            point=step(center,direction,t);
            axis=delta>0.f?direction:scale(direction,-1.f);
        }
    } stub;
    // Project the actual limits of a low grass stand. Its enclosing
    // sphere alone can send a shallow bank to many empty tile rows.
    static void standBounds(Bounds& box,const Camera& c,Vec p,Vec axis,float r,float h,float tall){
        const double z=dot3(p,c.forward),w=dot3(axis,c.forward);
        const double rr=double(r)*r,s=double(h)*h-rr;
        const double a=z*z-rr-s*w*w;
        if(z<=0.||a<.00001)return;
        const double f=.5*c.h/c.tanHalf;
        // The clipped ellipsoid can only occupy the part between
        // the anchored soil and the tallest exposed tips. Expand
        // both cuts before projecting to cover eye-space roundoff.
        const double growth=h/GrassStand::height;
        const double pad=.002+.000003*std::sqrt(dot3(p,p));
        const double low=std::max(-double(h),-GrassStand::burial*growth-pad);
        const double cap=(GrassStand::top(tall)-GrassStand::burial)*growth;
        // standLight uses the closest height for rays less than 10
        // microradians from parallel. Include their entire interval.
        const double level=-dot3(p,axis);
        const double drift=.00001*(std::sqrt(dot3(p,p))+r);
        const double upper=level-drift<=h?std::max(cap,level+drift):cap;
        const double top=std::min(double(h),upper+pad);
        auto limit=[&](Vec e,int span,int& lo,int& hi){
            double x=dot3(p,e),u=dot3(axis,e);
            double b=x*z-s*u*w,q=x*x-rr-s*u*u;
            double delta=b*b-a*q;
            if(!(delta>0.))return;
            // If an extremal ray just touches a discarded cap, the
            // clipped extremum is tangent to the circular cut instead.
            const double wing=std::sqrt(delta);
            auto edge=[&](double sign){
                const double m=(b+sign*wing)/a;
                const double lever=m*z-x;
                if(std::abs(lever)<1.e-10)return m;
                const double along=double(h)*h*(u-m*w)/lever;
                if(along>=low&&along<=top)return m;
                const double k=std::clamp(along,low,top);
                const double X=x+u*k,Z=z+w*k;
                const double R=rr*std::max(0.,1.-k*k/(double(h)*h));
                const double A=Z*Z-R*(1.-w*w),B=X*Z+R*u*w,C=X*X-R*(1.-u*u);
                const double D=B*B-A*C;
                if(!(A>.00001&&D>0.))return m;
                return (B+sign*std::sqrt(D))/A;
            };
            const double first=.5*span+f*edge(-1.)-2.;
            const double last=.5*span+f*edge(1.)+2.;
            lo=std::max(lo,int(std::clamp(first,-16.,double(span+16))));
            hi=std::min(hi,int(std::clamp(last,-16.,double(span+16))));
        };
        limit(c.right,c.w,box.x0,box.x1);
        limit(scale(c.up,-1.f),c.h,box.y0,box.y1);
    }
    void addBlade(const Camera& c,Vec center,Vec axis,float r,float l,float fade,float seed,int kind,float endRatio=1.f){
        if(kind==6&&stub.live)stub.touch(center,axis,r,l,endRatio);
        if(brush.hidden)return;
        // Remote sprays intersect in the same frame as the branch
        // generator. Clipping and stellar visibility use eye space.
        const Vec blade=center;
        center=focus.camera(center);
        // project() intentionally falls back to the full frame near the
        // eye plane. Reject off-screen contact patches with the four exact
        // sphere/frustum tests first.
        float z=dot3(center,c.forward);
        float ty=c.tanHalf,tx=ty*float(c.w)/c.h;
        float reach=(kind==6||kind==9?l+r:kind>=14?std::sqrt(l*l+1.79f*r*r):kind==4||kind==-4||kind==-5||kind==-6||kind==-7?std::sqrt(l*l+1.24f*r*r):std::max(r,l))+.008f;
        if(std::abs(dot3(center,c.up))>z*ty+reach*std::sqrt(1.f+ty*ty)||
           std::abs(dot3(center,c.right))>z*tx+reach*std::sqrt(1.f+tx*tx))return;
        // Rounded tube end caps can cross a worker edge even when the
        // projected centre line stays wholly in its neighbour. Include
        // the complete end sphere before rejecting the worker.
        if(body==0&&outside(center,reach))return;
        Bounds box=project(c,0,center,reach);
        if(kind==grassStand)standBounds(box,c,diff(center,c.pos),axis,r,l,endRatio);
        if(box.x1<=0 || box.y1<=0 || box.x0>=c.w || box.y0>=c.h)return;
        if(l>2*r&&kind!=4&&z-l*std::abs(dot3(axis,c.forward))>r+.006f){
            auto a=project(c,0,add(center,scale(axis,-l)),r+.005f);
            auto b=project(c,0,add(center,scale(axis,l)),r+.005f);
            box.x0=std::min(a.x0,b.x0);box.x1=std::max(a.x1,b.x1);
            box.y0=std::min(a.y0,b.y0);box.y1=std::max(a.y1,b.y1);
        }
        if(box.y1<=band.first||box.y0>=band.last||box.x1<=band.left||box.x0>=band.right)return;
        // Shadows can touch only receivers inside the enclosing sphere.
        // Include the linearly expanded screen margin and angular roundoff.
        if(kind<0){
            box.order=std::sqrt(dot3(center,center));
            box.local=.014f+.001f*box.order+1.001f*std::sqrt(l*l+r*r);
            // Inside the high-resolution penumbra footprint every ray
            // has exactly zero contribution from this coarse projection.
            if(kind==-4&&dapple.light==1.f&&box.order+box.local<43.95f)return;
        }
        // An enclosing sphere bounds the entire branch, including
        // rounded ends, inverse projection error and a one-pixel filter.
        box.local=kind<0?box.local:0.f;
        if(kind==grassStand)box.local=std::max(0.f,std::sqrt(dot3(center,center))-r-.032f);
        if(body==0&&((kind>=10&&kind<14)||kind==6||(kind==9&&seed>=0))){
            float distance=std::sqrt(dot3(center,center));
            box.local=std::max(0.f,distance*(.998f-2.f*c.tanHalf/c.h)-.026f-2.02f*(r+l));
            // ShootHit needs along-r-l before the receiver. Its accepted
            // transverse clearance is at most r plus half a pixel of
            // travel, and its station lies in [-l,l]. The spray test
            // similarly requires t-r-l, measured at closest approach.
            // For an aspect ratio at most four, the angular enlargement
            // of that radius is bounded by two pixel footprints. Retain
            // 512 single-precision ulps for dot products and normalization.
            float pitch=2.f*c.tanHalf/c.h;
            if(distance>80.f&&distance>8.f*(r+l)&&pitch<.01f&&
               (kind==9||(kind>=10&&kind<14&&l<=4.f*r&&r<=8.f*l)))
                box.local=std::max(box.local,distance*(.99993896484375f-2.125f*pitch)-.026f-2.02f*(r+l));
        }
        int column0=std::max(band.left,box.x0)/32,column1=std::min(band.right-1,box.x1)/32;
        int row0=std::max(band.first,box.y0)/rowSize,row1=std::min(band.last-1,box.y1)/rowSize;
        for(int y=row0;y<=row1;y++){
            int top=std::clamp(box.y0-rowSize*y,0,rowSize);
            int end=std::clamp(box.y1-rowSize*y,0,rowSize);
            uint32_t rows=(1u<<end)-(1u<<top);
            for(int x=column0;x<=column1;x++){
                int left=std::clamp(box.x0-32*x,0,32)/rays;
                int right=(std::clamp(box.x1-32*x,0,32)+rays-1)/rays;
                if(rows&&left<right){
                    uint32_t segments=(1u<<right)-(1u<<left);
                    const Fragment put{int(list.size()),rows|(segments<<rowSize),
                        kind<0?box.order:box.local,kind<0?(kind==-4?-box.local:box.local):0.f};
                    if(streaming)tilePuts[y-band.first/rowSize].push_back({tileAt(x,y),put});
                    else tiles[tileAt(x,y)].push_back(put);
                }
            }
        }
        list.push_back({{box.x0,box.x1},(kind>=9&&kind<14)?blade:center,axis,r,l,
                        kind==6||(kind==9&&seed>=1.f)?endRatio:(r*r)/(l*l)-1,fade,seed,kind,stress,{0u}});
        if(kind>=9&&kind<14)list[list.size()-1].plane=focus.plane;
    }
    // Each blade is a chain of tapered planar patches in metres, with a
    // real three-dimensional midrib and fixed lateral frame. The camera ray
    // intersects the plane with perspective-correct depth. Four linear edge
    // distances provide a one-pixel filter on thin, backlit silhouettes.
    struct Line {
        float dx,dy,z;
        F at(F x,float y)const {return x*dx+(dy*y+z);}
        float inverseSlope()const {return 1.f/std::sqrt(std::max(1.e-19f,dx*dx+dy*dy));}
    };
    struct Leaf {
        struct Clip { int x0,x1; float order; } screen;
        Line inv,along,across,width;
        float start,end,left,right;
        float fade,detail,phase;
        int16_t outline;
        uint8_t curved; // bit 0 cubic midrib, bit 1 a narrow tuft blade
        uint8_t skyCover; // cosine-weighted cover at the base of this shoot
        float v0,dv,radius;
        Vec base,difference,foot,delta,side;
        float own;
        uint32_t emitter=0;
        float over=-1.f,change=0.f;      // leaf area above its foot, and what the tip has more; below 0: not known
        // A projected leaf retains its location within its parent
        // shoot. The two disks have different incidence directions.
        float above=0.f,deltaAbove=0.f,cutSun=0.f,cutAmber=0.f;
    };
    struct InsideShoot {
        Vec at{},up{};
        float scale=0.f,main=0.f,warm=0.f,sky=0.f;
    } insideShoot;
    struct Stand {float area=-1.f,tall=1.f;Vec base{},up{};} stand;      // the bed's leaves round the plant being drawn, set in civ-beds.hpp
    // Shoot starts and fragments keep integer indices. Allocate leaves
    // in the same fixed pages as other projected contacts so a growing
    // crown never relocates the leaves that were already emitted.
    Pages<Leaf> leaves;
    // A bed and a woody crown never own the same emitting surface.
    // Keep an index in the existing emitter word only on soil contacts.
    static constexpr uint32_t soilIndex=0x80000000u;
    std::vector<foliage::SoilDisk> soilDisks;
    unsigned soilCount=0;
    std::vector<foliage::SoilDisk> sliceDisks[mostSlices];
    foliage::SoilDisk::Hit soilHit(uint32_t emitter)const{
        if(!(emitter&soilIndex))return {};
        const unsigned word=emitter^soilIndex,k=word&0xffffffu,from=word>>24;
        constexpr int rays=foliage::SoilDisk::lanes;
        return {&(from?sliceDisks[from]:soilDisks)[k/rays],int(k%rays)};
    }
    uint32_t disk(Vec p,Vec normal,float radius,float sky,float primary,float companion){
        if(!(radius>0.f&&dot3(p,p)<81.f))return 0;
        constexpr int rays=foliage::SoilDisk::lanes;
        const unsigned k=soilCount++;
        const int i=k%rays;
        if(!i)soilDisks.emplace_back();
        auto& d=soilDisks.back();
        d.at.x.v[i]=p.x;d.at.y.v[i]=p.y;d.at.z.v[i]=p.z;
        d.normal.x.v[i]=normal.x;d.normal.y.v[i]=normal.y;d.normal.z.v[i]=normal.z;
        d.radius.v[i]=radius;d.sky.v[i]=limit(sky);
        d.key.v[i]=limit(primary);d.amber.v[i]=limit(companion);
        return soilIndex|unsigned(std::max(slice,0))<<24|k;
    }
    void atRoot(size_t first,Vec normal,float radius){
        if(first==leaves.size())return;
        const auto& q=insideShoot;
        uint32_t slot=disk(q.at,normal,radius,q.sky,q.main,q.warm);
        if(slot)for(size_t j=first;j<leaves.size();j++)
            if(!leaves[j].emitter)leaves[j].emitter=slot;
    }
    void measureSoil(const Frame& f){
        for(auto& d:soilDisks){
            // Keep the exact exposed bed, not a second unresolved crown.
            V u=norm(V(f.up)+d.at*(1.f/f.r));
            auto c=terrestrial::sample<true>(u,climate::sample(u),ecology::region(u));
            V bed=terrestrial::close(c,f,d.at,d.radius,F(1.f));
            d.rho=bed*bed;
        }
    }
    // The upper bits identify a shoot in this garden. Retain the
    // existing 8x2 tile mask. Extremely dense views have a sorted
    // range fallback, so the index can never wrap into another bud.
    struct ShootGap { float sky=1.f,key=1.f,warm=1.f; };
    struct Shoot { int first; float visible; ShootGap gap; };
    std::vector<Shoot> shoots;
    uint32_t currentShoot=0;
    struct LeafFragment { int index; uint32_t mask; float order; uint16_t cells[8]; };      // cells: rays of each row inside the outline;      // order: nearest inverse depth, so a hidden leaf is never loaded
    std::vector<std::vector<LeafFragment>> leafBin;
    struct LeafPut {int bin;LeafFragment piece;};
    std::vector<std::vector<LeafPut>> leafPuts;
    // What the slices left for this part, in their order. A row of the
    // picture is put together when somebody first draws in it.
    struct Pack {std::vector<std::vector<TilePut>> tiles;std::vector<std::vector<LeafPut>> leaves;};
    Pack packs[mostSlices];
    int packed=0;                    // slices of this part, itself among them; 0 when it was made whole
    void openStreams(){
        streaming=true;
        tilePuts.resize((band.last+rowSize-1)/rowSize-band.first/rowSize);
        for(auto& row:tilePuts)row.clear();
        leafPuts.resize((band.last+7)/8-band.first/8);
        for(auto& row:leafPuts)row.clear();
    }
    int leafColumns=0;
    // Each worker addresses the enclosing whole cells of its guarded
    // rectangle. Projection, filtering and the masks still use global
    // coordinates. Round both extents outwards before linearising.
    static int grid(const GardenBand& clip,int w,int h,int& stride,int& origin){
        const int x=clip.left/w,y=clip.first/h;
        stride=(clip.right+w-1)/w-x;
        origin=x+y*stride;
        return stride*((clip.last+h-1)/h-y);
    }
    int tileOrigin=0,leafOrigin=0;
    bool arranged=false;             // arrangeLeaves() has run on the present lists
    unsigned openBins=~0u;           // of a plot, four rows of four: the leaf cells that take what is being made, see spreadFans()
    int tileAt(int x,int y)const{return y*columns+x-tileOrigin;}
    int leafAt(int x,int y)const{return y*leafColumns+x-leafOrigin;}
    // Leaves of one tile front to back, so that the nearest close the ray first.
    // Loose leaves lead. Behind them the shoots by their nearest leaf, each in one piece.
    void arrangeLeaves(){arrangeLeaves(0,leafBin.size());}
    void arrangeLeaves(size_t from,size_t to){
        if(leaves.empty()||!leafColumns)return;
        // One number per leaf: the inverted bits of its nearness, then its place
        // in the list. Nearer sorts first, and equals keep the order of growth.
        auto rank=[](float near,size_t place){
            uint32_t bits;std::memcpy(&bits,&near,sizeof bits);
            return (uint64_t(~bits)<<32)|uint32_t(place);
        };
        struct Run {uint32_t first,last;bool shared;};
        static thread_local std::vector<uint64_t> loose,groups,inner;
        static thread_local std::vector<Run> runs;
        static thread_local std::vector<LeafFragment> sorted;
        for(size_t at=from;at<to;++at){
            auto& bin=leafBin[at];
            const size_t n=bin.size();
            if(n<2)continue;
            loose.clear();groups.clear();runs.clear();
            for(size_t i=0;i<n;){
                const uint32_t shoot=bin[i].mask>>16;
                if(!shoot){loose.push_back(rank(bin[i].order,i));++i;continue;}
                const size_t first=i;float near=0.f;
                for(;i<n&&bin[i].mask>>16==shoot;++i)near=std::max(near,bin[i].order);
                // Shoots past the 16 bit range share one number, come last and keep their first order.
                const bool shared=shoot==65535u;
                groups.push_back(shared?(uint64_t(~0u)<<32)|uint32_t(runs.size()):rank(near,runs.size()));
                runs.push_back({uint32_t(first),uint32_t(i),shared});
            }
            std::sort(loose.begin(),loose.end());
            std::sort(groups.begin(),groups.end());
            sorted.clear();
            for(uint64_t q:loose)sorted.push_back(bin[uint32_t(q)]);
            for(uint64_t g:groups){
                const Run run=runs[uint32_t(g)];
                if(run.shared||run.last-run.first<2){
                    sorted.insert(sorted.end(),bin.begin()+run.first,bin.begin()+run.last);
                    continue;
                }
                inner.clear();
                for(uint32_t k=run.first;k<run.last;++k)inner.push_back(rank(bin[k].order,k));
                std::sort(inner.begin(),inner.end());
                for(uint64_t q:inner)sorted.push_back(bin[uint32_t(q)]);
            }
            std::copy(sorted.begin(),sorted.end(),bin.begin());
        }
    }
    // Leaves that together cover a ray hide everything beyond the farthest of them.
    static void closeCover(const foliage::BranchLight& layers,F cosRay,F& solid){
        if(!layers.filled)return;
        const auto full=layers.area>.9995f;
        solid=sel(full,hi(solid,1.f/hi(layers.reach*cosRay,1.e-6f)),solid);
    }
    void prepareLeaves(){
        const int cells=grid(band,16,8,leafColumns,leafOrigin);
        if(slice<=0){
            leafBin.resize(cells);
            for(auto& bin:leafBin)bin.clear();
        }
        leaves.clear();shoots.clear();currentShoot=0;
        sprigs.clear();fans.clear();sheds.clear();
        const int plotCount=grid(band,plotWidth,plotHeight,plotColumns,plotOrigin);
        plotPuts.clear();
        if(slice<=0)plots.resize(plotCount);
        if(slice<=0)for(auto& q:plots){
            if(!q)q=std::make_unique<Plot>();
            q->release();
            q->names.clear();q->fans.clear();q->sheds.clear();q->ready.store(false,std::memory_order_relaxed);q->asked.store(false,std::memory_order_relaxed);
        }
    }
    // The leaves of a tree are not made with the tree. A shoot leaves its
    // place, its size and its seed here and is entered in every plot of
    // the picture that it can reach. Whoever draws first in a plot bends
    // its leaves in the wind of this moment and sorts them, for this plot
    // alone. A plot that nobody draws here costs nothing.
    struct Sprig {
        Vec center,axis,bearing;
        float radius,height,fade,seed,skin,shaft,resolved,stress,plane;      // plane: of the focus this tree was set up in
        int species;
        uint32_t code,shoot,emitter;
        uint8_t family;
    };
    static constexpr int plotWidth=64,plotHeight=32;
    struct Plot {
        std::vector<uint32_t> names;                 // its sprigs, in the order of growth
        std::vector<uint32_t> fans;                  // its fans of grass, rooted-grass.hpp
        std::vector<uint32_t> sheds;                 // its low plants and fallen leaves, understory.hpp
        std::vector<uint32_t> owners;                // the shoot of each
        Pages<Leaf> leaves;
        std::vector<std::vector<LeafFragment>> bins;
        int columns=0,origin=0;
        // Its twigs, in the same tiles and 32 at a time as the distant branches.
        Pages<Blade> wood;
        std::vector<std::vector<Fragment>> tiles;
        int tileColumns=0,tileOrigin=0;
        const std::vector<Fragment>& twigs(int x,int y)const{return tiles[(y/rowSize)*tileColumns+x/32-tileOrigin];}
        std::atomic<bool> ready{false},asked{false};
        std::mutex guard;
        const std::vector<LeafFragment>& at(int x,int y)const{return bins[(y/8)*columns+(x>>4)-origin];}
        // What a plot was unfolded into belongs to one picture. The next
        // plot that is unfolded, in whichever view, takes it over.
        struct Sheaf {
            std::vector<std::vector<LeafFragment>> bins;
            std::vector<std::vector<Fragment>> tiles;
            std::vector<uint32_t> owners;
        };
        struct Barn {
            std::mutex guard;std::vector<Sheaf> list;
            static Barn& get(){static Barn b;return b;}
        };
        void release(){
            leaves.clear();wood.clear();
            if(bins.empty()&&tiles.empty())return;
            Sheaf old;old.bins.swap(bins);old.tiles.swap(tiles);old.owners.swap(owners);
            auto& b=Barn::get();
            std::lock_guard<std::mutex> hold(b.guard);
            if(b.list.size()<512)b.list.push_back(std::move(old));
        }
        void borrow(){
            if(!bins.empty()||!tiles.empty())return;
            auto& b=Barn::get();
            std::lock_guard<std::mutex> hold(b.guard);
            if(b.list.empty())return;
            auto& s=b.list.back();
            bins.swap(s.bins);tiles.swap(s.tiles);owners.swap(s.owners);
            b.list.pop_back();
        }
    };
    std::vector<Sprig> sprigs;
    std::vector<std::unique_ptr<Plot>> plots;
    int plotColumns=0,plotOrigin=0;
    struct PlotPut {int plot;uint32_t name;int kind;};
    std::vector<PlotPut> plotPuts;
    void enterPlot(int plot,uint32_t name,int kind){
        if(streaming){plotPuts.push_back({plot,name,kind});return;}
        auto& q=*plots[plot];
        (kind==0?q.fans:kind==1?q.sheds:q.names).push_back(name);
    }
    // Whether shoots may have twigs in this 16 x 8 cell, and whether shoots or grass may have leaves.
    bool twigsAt(int cx,int cy)const{
        if(sprigs.empty()&&sheds.empty())return false;
        const Plot& q=*plots[(cy/(plotHeight/8))*plotColumns+cx/(plotWidth/16)-plotOrigin];
        return !(q.names.empty()&&q.sheds.empty());
    }
    bool fansAt(int cx,int cy)const{
        if(fans.empty()&&sheds.empty())return false;
        const Plot& q=*plots[(cy/(plotHeight/8))*plotColumns+cx/(plotWidth/16)-plotOrigin];
        return !(q.fans.empty()&&q.sheds.empty());
    }
    bool sprigsAt(int cx,int cy)const{return twigsAt(cx,cy)||fansAt(cx,cy);}
    // Every bud of the skeleton lies in the unit ball. The wind turns a
    // side shoot about its knee, a finger about its node, and the leaves
    // reach on from there.
    void enterSprig(const Sprig& q){
        const auto& habit=Sprays::shape[q.species];
        const float major=std::max(q.radius,q.height),size=1.073f*q.radius;
        const float aspect=q.height/(q.radius*Sprays::Orientation::contour[q.species].rise);
        const float leaf=size*habit.length*(std::max(1.f,aspect)*(1.f+1.17f*habit.halfWidth)+1.454f*habit.arch);
        const float room=std::min(1.25f*major+.12f*currentWind.canopy*q.radius+leaf+.02f,1.53f*major+.895f);
        const Bounds box=project(view,0,focus.camera(q.center),room);
        const int left=std::max(band.left,box.x0-4),right=std::min(band.right,box.x1+4);
        const int top=std::max(band.first,box.y0-4),bottom=std::min(band.last,box.y1+4);
        if(left>=right||top>=bottom)return;
        const uint32_t name=uint32_t(sprigs.size());
        sprigs.push_back(q);
        for(int y=top/plotHeight;y<=(bottom-1)/plotHeight;y++)
            for(int x=left/plotWidth;x<=(right-1)/plotWidth;x++)
                enterPlot(y*plotColumns+x-plotOrigin,name,2);
    }
    const Plot* plotAt(int x,int y)const{
        if(sprigs.empty()&&fans.empty()&&sheds.empty())return nullptr;
        const int i=x/plotWidth,j=y/plotHeight;
        Plot& q=*plots[j*plotColumns+i-plotOrigin];
        if(q.names.empty()&&q.fans.empty()&&q.sheds.empty())return nullptr;
        if(!q.ready.load(std::memory_order_acquire)){
            std::lock_guard<std::mutex> hold(q.guard);
            if(!q.ready.load(std::memory_order_relaxed)){
                thread_local std::unique_ptr<Garden> hand;
                if(!hand)hand=std::make_unique<Garden>();
                hand->unfold(*this,q,{std::max(band.first,j*plotHeight),std::min(band.last,(j+1)*plotHeight),
                                      std::max(band.left,i*plotWidth),std::min(band.right,(i+1)*plotWidth)});
                q.ready.store(true,std::memory_order_release);
            }
        }
        return &q;
    }
    void unfold(const Garden& parent,Plot& q,const GardenBand& own){
        view=parent.view;body=0;band=own;clipTo(view);
        focal=parent.focal;focus=parent.focus;lens=parent.lens;
        radialUp=parent.radialUp;sun=parent.sun;daylight=parent.daylight;
        dormancy=parent.dormancy;crownSeason=parent.crownSeason;currentWind=parent.currentWind;air=parent.air;
        projecting=false;brush.active=brush.hidden=false;brush.strength=0.f;
        leafBin.resize(grid(band,16,8,leafColumns,leafOrigin));
        for(auto& bin:leafBin)bin.clear();
        leaves.clear();shoots.clear();sprigs.clear();fans.clear();sheds.clear();
        tiles.resize(grid(band,32,rowSize,columns,tileOrigin));
        for(auto& bin:tiles)bin.clear();
        list.clear();
        q.borrow();q.owners.clear();
        for(uint32_t name:q.names){
            const auto& s=parent.sprigs[name];
            const size_t first=leaves.size();
            stress=s.stress;leafFamily=s.family;focus.plane=s.plane;
            currentShoot=uint32_t(q.owners.size()+1);
            spraysNear(s.center,s.axis,s.radius,s.height,s.fade,s.seed,s.species,s.code,s.bearing,s.skin,s.shaft,s.resolved);
            if(leaves.size()==first)continue;
            q.owners.push_back(s.shoot);
            for(size_t j=first;j<leaves.size();j++)leaves[j].emitter=s.emitter;
        }
        currentShoot=0;
        spreadFans(parent,q);
        spreadSheds(parent,q);
        arrangeLeaves();
        for(auto& row:tiles)transpose(row);
        std::swap(q.wood,list);
        q.tiles.swap(tiles);
        q.tileColumns=columns;q.tileOrigin=tileOrigin;
        std::swap(q.leaves,leaves);
        q.bins.swap(leafBin);
        q.columns=leafColumns;q.origin=leafOrigin;
    }
    float focal=0,daylight=1.f;
    Vec sun{},radialUp{};
    static Vec diff(Vec a,Vec b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
    static Vec step(Vec a,Vec b,float t){return {a.x+t*b.x,a.y+t*b.y,a.z+t*b.z};}
    static Vec blend(Vec a,Vec b,float t){return step(a,diff(b,a),t);}
    static float limit(float x){return std::clamp(x,0.f,1.f);}
    Line plane(Vec a)const{
        return {dot3(a,view.right)/focal,-dot3(a,view.up)/focal,dot3(a,view.forward)};
    }
    // The true normal of a cubic midrib is quadratic in its spline
    // parameter. Its two components in the plane normal to the ribbon's
    // width fit the existing six floats, even through a folded tip.
    struct Midrib {
        Vec chord,start,end;
        float offset,span;
        bool fibre;
    };
    struct BladeGradient {
        Vec across,along;
        explicit BladeGradient(Vec side){
            across=std::abs(side.x)<.75f?Vec{0,side.z,-side.y}:Vec{-side.z,0,side.x};
            along=cross3(side,across);
        }
        // Both basis vectors have the same length. A single scale keeps
        // small stems away from the zero guard in the lighting equation.
        void fit(const Midrib& stem,Vec side,float v0,float dv,Vec& x,Vec& y)const{
            Vec first=cross3(side,stem.start);
            Vec knee=cross3(side,step(scale(stem.chord,3.f),add(stem.start,stem.end),-1.f));
            Vec last=cross3(side,stem.end);
            float mag=std::max({dot3(first,first),dot3(knee,knee),dot3(last,last),1.e-14f});
            float norm=4.f/std::sqrt(mag);
            float u=(v0-stem.offset)/stem.span,w=dv/stem.span;
            auto coefficient=[&](Vec r){
                float a=dot3(r,first)*norm,b=dot3(r,knee)*norm,c=dot3(r,last)*norm;
                float d=2*(b-a),e=(a-b)+(c-b);
                return Vec{a+u*(d+u*e),w*(d+2*u*e),w*w*e};
            };
            x=coefficient(across);y=coefficient(along);
        }
        V normal(Vec x,Vec y,F t)const{
            auto curve=[&](Vec q){return q.x+t*(q.y+t*q.z);};
            return V(across)*curve(x)+V(along)*curve(y);
        }
    };
    void patch(Vec start,Vec end,Vec side,float r0,float r1,
               Vec bottom,Vec top,float fade,float phase,int kind,float v0=0.f,float dv=1.f,
               Vec tangent0={},Vec tangent1={},int outline=0,bool conditioned=false,const Midrib* stem=nullptr){
        if(brush.strength>0.f){
            brush.stroke(start,end,side,r0,r1,fade,outline==rootedLeaf||(stem&&stem->fibre));
            if(brush.hidden)return;
        }
        const Vec originPoint=start,originEnd_=end;
        Vec axis=diff(end,start);
        float over0=-1.f,over1=0.f;
        if(stand.area>=0.f){const float h=dot3(diff(start,stand.base),stand.up),g=h+dot3(axis,stand.up);const auto above=[&](float q){return stand.area*limit(1.f-q/stand.tall);};over0=above(h);over1=above(g)-over0;}
        if(focus.active()){
            start=focus.camera(start);
            end=focus.camera(end);
        }
        // Reject the whole tapered quadrilateral against the two planes
        // of this worker's strip before any camera projection. The gap
        // includes the subpixel filter and conservative rounding margin.
        if(band.first>0||band.last<view.h||columnsClipped){
            auto beyond=[&](Vec plane){
                float extent=std::abs(dot3(side,plane));
                return dot3(start,plane)>r0*extent+.00003f&&dot3(end,plane)>r1*extent+.00003f;
            };
            if(beyond(upperPlane)||beyond(lowerPlane))return;
            if(columnsClipped&&(beyond(leftPlane)||beyond(rightPlane)))return;
        }
        float tilt=dot3(axis,side);
        Vec perp=step(axis,side,-tilt),normal=cross3(side,axis);
        float planeZ=dot3(normal,start),len2=dot3(perp,perp);
        if(std::abs(planeZ)<1.e-7f||len2<1.e-10f||fade<.001f)return;
        // Project both margins of the two ends of the blade together.
        // The near-plane polygon retains the original vertex order.
        const __m128 radii=_mm_setr_ps(-r0,r0,-r1,r1);
        auto points=[&](float a,float b,float w){
            return _mm_setr_ps(a,a,b,b)+_mm_set1_ps(w)*radii;
        };
        __m128 px=points(start.x,end.x,side.x),py=points(start.y,end.y,side.y),pz=points(start.z,end.z,side.z);
        auto camera=[&](Vec w){
            return px*_mm_set1_ps(w.x)+py*_mm_set1_ps(w.y)+pz*_mm_set1_ps(w.z);
        };
        __m128 z4=camera(view.forward);
        __m128 f4=_mm_set1_ps(focal)/_mm_max_ps(z4,_mm_set1_ps(.032f));
        __m128 x4=_mm_set1_ps(.5f*view.w)+camera(view.right)*f4;
        __m128 y4=_mm_set1_ps(.5f*view.h)-camera(view.up)*f4;
        float xs[4],ys[4],zs[4],zmin=1.e7f,zmax=-1.e7f;
        _mm_storeu_ps(xs,x4);_mm_storeu_ps(ys,y4);_mm_storeu_ps(zs,z4);
        float x0=1.e7f,x1=-1.e7f,y0=1.e7f,y1=-1.e7f;
        for(int i=0;i<4;i++){
            zmax=std::max(zmax,zs[i]);zmin=std::min(zs[i],zmin);
            x0=std::min(x0,xs[i]);y0=std::min(y0,ys[i]);
            x1=std::max(x1,xs[i]);y1=std::max(y1,ys[i]);
        }
        // A close leaf may straddle the camera plane. Clip conservatively
        // in screen space, then test distance at each real intersection.
        if(zmax<.032f)return;
        if(zmin<.032f){
            x0=y0=1.e7f;x1=y1=-1.e7f;
            auto addPoint=[&](float x,float y) {
                x0=std::min(x0,x);y0=std::min(y0,y);
                x1=std::max(x1,x);y1=std::max(y1,y);
            };
            for(int i=0;i<4;i++){
                if(zs[i]>=.032f)addPoint(xs[i],ys[i]);
                else for(int j:{i^1,i^2})if(zs[j]>=.032f){
                    float t=(.032f-zs[i])/(zs[j]-zs[i]);
                    float lx=(xs[i]-.5f*view.w)*.032f,ly=(ys[i]-.5f*view.h)*.032f;
                    float rx=(xs[j]-.5f*view.w)*zs[j],ry=(ys[j]-.5f*view.h)*zs[j];
                    addPoint(.5f*view.w+(lx+t*(rx-lx))/.032f,.5f*view.h+(ly+t*(ry-ly))/.032f);
                }
            }
            xs[0]=xs[2]=x0;xs[1]=xs[3]=x1;
            ys[0]=ys[1]=y0;ys[2]=ys[3]=y1;
        }
        if(x1<-.75f||y1<-.75f||x0>view.w+.75f||y0>view.h+.75f)return;
        Bounds box{0,std::max(0,int(x0-1.6f)),std::min(view.w,int(x1+2.6f)),
                     std::max(0,int(y0-1.6f)),std::min(view.h,int(y1+2.6f)),0.f,0.f};
        if(box.y1<=band.first||box.y0>=band.last||box.x1<=band.left||box.x0>=band.right)return;
        // A screen-space slab through the projected midrib clips the long
        // diagonal corner regions of a blade's rectangle. Resolve the
        // sixteen by eight tile into one bit per SIMD packet here. Empty
        // packets can skip the leaf without loading its projected planes.
        float dx=(xs[2]+xs[3]-xs[0]-xs[1])*.5f;
        float dy=(ys[2]+ys[3]-ys[0]-ys[1])*.5f;
        float slope=std::abs(dy)>.5f?dx/dy:0.f;
        float origin=(xs[0]+xs[1]-slope*(ys[0]+ys[1]))*.5f;
        float half=0.f;
        for(int i=0;i<4;i++)half=std::max(half,std::abs(xs[i]-origin-slope*ys[i]));
        half+=1.75f*(1.f+std::abs(slope));
        box.order=1.f/std::max(.01f,zmin-.025f);
        Line il,ul,vl,wl;
        float first,left,right,past;
        if(!(focal>8192.f)){
            Vec n=scale(normal,1.f/planeZ),axisRow=scale(perp,1.f/len2);
            Vec perpRow=step(side,axisRow,-tilt);
            Vec u=step(axisRow,n,-dot3(axisRow,start)),v=step(perpRow,n,-dot3(perpRow,start));
            Vec w=step(scale(n,r0),u,r1-r0);
            // Project the four coordinates together. Project each edge
            // from its world vector too, preserving the original order
            // of subtraction, dot products and focal division.
            const __m128 lens=_mm_set1_ps(focal);
            auto dot=[](__m128 x,__m128 y,__m128 z,Vec d){
                return x*_mm_set1_ps(d.x)+y*_mm_set1_ps(d.y)+z*_mm_set1_ps(d.z);
            };
            auto negative=[](__m128 x){return _mm_xor_ps(x,_mm_set1_ps(-0.f));};
            __m128 x=_mm_setr_ps(n.x,u.x,v.x,w.x),y=_mm_setr_ps(n.y,u.y,v.y,w.y),z=_mm_setr_ps(n.z,u.z,v.z,w.z);
            float dx[4],dy[4],dz[4];
            _mm_storeu_ps(dx,dot(x,y,z,view.right)/lens);
            _mm_storeu_ps(dy,negative(dot(x,y,z,view.up))/lens);
            _mm_storeu_ps(dz,dot(x,y,z,view.forward));
            il={dx[0],dy[0],dz[0]};ul={dx[1],dy[1],dz[1]};
            vl={dx[2],dy[2],dz[2]};wl={dx[3],dy[3],dz[3]};
            auto edges=[](float n,float u,float v,float w){return _mm_setr_ps(u,n-u,w+v,w-v);};
            x=edges(n.x,u.x,v.x,w.x);y=edges(n.y,u.y,v.y,w.y);z=edges(n.z,u.z,v.z,w.z);
            __m128 ex=dot(x,y,z,view.right)/lens,ey=negative(dot(x,y,z,view.up))/lens;
            __m128 slope2=_mm_max_ps(ex*ex+ey*ey,_mm_set1_ps(1.e-19f));
            float inverse[4];
            _mm_storeu_ps(inverse,_mm_set1_ps(1.f)/_mm_sqrt_ps(slope2));
            first=inverse[0];past=inverse[1];left=inverse[2];right=inverse[3];
        }else{
            // Evaluate the tapered surface in a projective chart. With a
            // long lens, subtracting two nearly equal world-space plane
            // gradients can move even a stationary midrib by a pixel.
            // Each homogeneous coordinate is a scalar triple product.
            // The common translation along the chief ray cancels at
            // the principal point, even when it exceeds a kilometre.
            auto bracket=[](Vec a,Vec b,Vec c){
                return double(a.x)*(double(b.y)*c.z-double(b.z)*c.y)
                     + double(a.y)*(double(b.z)*c.x-double(b.x)*c.z)
                     + double(a.z)*(double(b.x)*c.y-double(b.y)*c.x);
            };
            const Vec f=view.forward;
            double near=focus.plane;
            double denominator=bracket(side,axis,originPoint)+near*bracket(side,axis,f);
            if(std::abs(denominator)<1.e-10)return;
            double inv=1./denominator;
            auto basis=[&](Vec ray,double k,double shift,float& ni,float& ui,float& vi){
                ni=float(k*bracket(side,axis,ray));
                ui=float(k*(bracket(originPoint,side,ray)+shift*bracket(f,side,ray)));
                vi=float(k*(bracket(axis,originPoint,ray)+shift*bracket(axis,f,ray)));
            };
            basis(f,inv,0.,il.z,ul.z,vl.z);
            basis(view.right,inv/focal,near,il.dx,ul.dx,vl.dx);
            basis(view.up,-inv/focal,near,il.dy,ul.dy,vl.dy);
            auto thickness=[&](float a,float b){ return a*r0+b*(r1-r0); };
            wl={thickness(il.dx,ul.dx),thickness(il.dy,ul.dy),thickness(il.z,ul.z)};
            left=Line{wl.dx+vl.dx,wl.dy+vl.dy,0}.inverseSlope();
            right=Line{wl.dx-vl.dx,wl.dy-vl.dy,0}.inverseSlope();
            past=Line{il.dx-ul.dx,il.dy-ul.dy,0}.inverseSlope();
            first=ul.inverseSlope();
        }
        // Keep the orientation of a curved surface through its joins.
        // Store pigment and geometry separately so movement under a lamp
        // changes its incident field without altering the blade colors.
        auto normalAt=[&](Vec tangent){
            Vec nn=cross3(side,tangent);
            float mag=dot3(nn,nn);
            return mag>1.e-10f?scale(nn,1.f/std::sqrt(mag)):scale(normal,1.f/std::sqrt(len2));
        };
        Vec foot=stem?Vec{}:normalAt(tangent0),tip=stem?Vec{}:normalAt(tangent1);
        // A grass blade keeps its two margins through the arch.
        // Reversing the second normal would also reverse the roll
        // at the next span, visible even for two-sided membranes.
        if(dot3(foot,tip)<0&&(outline<13||outline>17))tip=scale(tip,-1.f);
        bool membrane=outline==11||outline==12||outline==18||outline==20||outline==21||outline==22||outline==23||outline==26;
        if(membrane){
            // A whole wing is quadratic on each side of its waist.
            // Its unnormalised derivative is linear. Carry that field
            // through every chord refinement using one common scale
            // at the waist, then normalise in the existing lighting ray.
            Vec a=cross3(side,tangent0),b=cross3(side,tangent1);
            Vec waist=blend(a,b,(.5f-v0)/dv);
            float length2=dot3(waist,waist);
            if(length2>1.e-12f){
                float scaleAtWaist=1.f/std::sqrt(length2);
                foot=scale(a,scaleAtWaist);
                tip=scale(b,scaleAtWaist);
            }
        }
        // A curved membrane carries endpoint pigments that have already
        // aged. Reapplying nonlinear senescence at a new knot would
        // change its colour when the same curve is drawn with more chords.
        bool prepared=kind>=7||membrane||conditioned;
        Vec lit=prepared?top:dryLeaves(top),dark=prepared?bottom:dryLeaves(bottom);
        float pixels=std::max(r0,r1)*(left+right)/std::max(1.f,dot3(start,view.forward));
        float detail=kind==1||kind==3?limit(.118f*pixels):.68f*limit(.171f*pixels-.48f);
        Vec variation=diff(tip,foot);
        if(stem){
            BladeGradient(side).fit(*stem,side,v0,dv,foot,variation);
        }
        int idx=int(leaves.size());
        float above_=0.f,step_=0.f;
        if(insideShoot.scale>0.f){
            const auto& g=insideShoot;
            // Keep the unprojected foot, including on clipped bands.
            above_=1.f-dot3(diff(originPoint,g.at),g.up)*g.scale;
            step_=-dot3(diff(originEnd_,originPoint),g.up)*g.scale;
        }
        leaves.push_back({{box.x0,box.x1,box.order},il,ul,vl,wl,first,past,
                          left,right,fade,detail,phase,int16_t(outline),uint8_t(stem?(stem->fibre?3:1):0),
                          uint8_t(255.f*limit(insideShoot.sky)+.5f),v0,dv,kind==3?r0:kind>=9?float(6-kind):kind==8?-2.f:kind==7?-1.f:0.f,dark,diff(lit,dark),foot,variation,side,civOwn,collector.attach(),over0,over1,above_,step_,insideShoot.main,insideShoot.warm});
        // The outline tests of drawLeaf, ray by ray, so that a list holds
        // only rays that this leaf can reach.
        const bool contour=kind==3&&r0>0.f,scrap=outline==17&&!contour&&kind<7;
        const float footEdge=(scrap||v0==0.f)?-.5f/first:-1.e-7f;
        const float tipEdge=(scrap||v0+dv>.9999f)?-.5f/past:-1.e-7f;
        const float sideEdge=outline==rootedLeaf?-.708f:-.586f;
        alignas(64) static constexpr float centres[16]={.5f,1.5f,2.5f,3.5f,4.5f,5.5f,6.5f,7.5f,8.5f,9.5f,10.5f,11.5f,12.5f,13.5f,14.5f,15.5f};
        F centre;std::memcpy(&centre,centres,sizeof centre);
        for(int j=std::max(band.first,box.y0)/8;j<=(std::min(box.y1,band.last)-1)/8;j++){
            float mid=origin+slope*(8*j+4.f);
            float room=half+4.f*std::abs(slope);
            int begin=std::max(std::max(band.left,box.x0),int(std::max(-16.f,mid-room)));
            int end=std::min(std::min(band.right,box.x1),int(std::min(view.w+16.f,mid+room+1.f)));
            if(begin>=end)continue;
            int y0=std::max(0,box.y0-8*j),y1=std::min(8,box.y1-8*j);
            uint32_t rows=(1u<<y1)-(1u<<y0);
            for(int i=begin/16;i<=(end-1)/16;i++){
                if(!(openBins>>((j&3)*4+(i&3))&1u))continue;
                uint32_t mask=0;
                LeafFragment piece{idx,0u,box.order,{}};
                for(int offset=0;offset<16;offset+=rays){
                    int x=i*16+offset;
                    if(!box.packet(x))continue;
                    float a=x+.5f*rays-origin,b=half+.5f*rays;
                    auto hits=[&](__m128 y){
                        __m128 off=_mm_set1_ps(a)-_mm_set1_ps(slope)*y;
                        return uint32_t(_mm_movemask_ps(_mm_cmpngt_ps(
                            _mm_andnot_ps(_mm_set1_ps(-0.f),off),_mm_set1_ps(b))));
                    };
                    __m128 row=_mm_set1_ps(float(8*j));
                    uint32_t block=hits(row+_mm_setr_ps(.5f,1.5f,2.5f,3.5f))
                                  |(hits(row+_mm_setr_ps(4.5f,5.5f,6.5f,7.5f))<<4);
                    const F column=x+centre,xx=column-.5f*view.w;
                    const auto across=(column>box.x0)&(column<box.x1);
                    for(uint32_t left_=block&rows;left_;left_&=left_-1){
                        const int row=__builtin_ctz(left_);
                        const float yy=8*j+row+.5f-.5f*view.h;
                        const F n=il.at(xx,yy),u=ul.at(xx,yy),v=vl.at(xx,yy);
                        // A contour lies inside the full half-width.
                        const F w=hi(0.f,contour?n*r0:wl.at(xx,yy));
                        const unsigned in=unsigned(across&(u>footEdge)&(n-u>tipEdge)&
                                                   ((w+v)*left>sideEdge)&((w-v)*right>sideEdge));
                        if(!in)continue;
                        piece.cells[row]|=uint16_t(in<<offset);
                        mask|=1u<<(row+offset);
                    }
                }
                if(mask){piece.mask=mask|(std::min(currentShoot,65535u)<<16);
                    if(streaming)leafPuts[j-band.first/8].push_back({leafAt(i,j),piece});
                    else leafBin[leafAt(i,j)].push_back(piece);
                }
            }
        }
    }
    // The projected population and the near curve use identical
    // subdivision, including the two exposed tips of a split joint.
    template<class Emit> static void curvedBands(Vec a,Vec b,float r0,float r1,Vec low,Vec high,
        float start,float span,Vec d0,Vec d1,float coarse,float fine,float swell,Emit emit){
        Vec m=step(blend(a,b,.5f),diff(d0,d1),.125f*coarse);
        Vec dm=step(scale(diff(b,a),1.5f),add(d0,d1),-.25f);
        Vec tone=blend(low,high,.5f);
        float radius=.5f*(r0+r1)+coarse*swell;
        auto half=[&](Vec p,Vec q,float rp,float rq,Vec from,Vec to,Vec dp,Vec dq,float u){
            if(fine<.0001f){
                emit(p,q,rp,rq,from,to,u,.5f*span,dp,dq);
                return;
            }
            Vec center=step(blend(p,q,.5f),diff(dp,dq),.0625f*fine);
            Vec tangent=step(scale(diff(q,p),3.f),add(dp,dq),-.25f);
            Vec pigment=blend(from,to,.5f);
            float w=.5f*(rp+rq)+.25f*fine*swell;
            emit(p,center,rp,w,from,pigment,u,.25f*span,dp,tangent);
            emit(center,q,w,rq,pigment,to,u+.25f*span,.25f*span,tangent,dq);
        };
        half(a,m,r0,radius,low,tone,d0,dm,start);
        half(m,b,radius,r1,tone,high,dm,d1,start+.5f*span);
    }
    // Sample a blade's cubic midrib. Derivatives are with respect to the
    // full interval. Odd vertices meet the parent chord before removal,
    // including the width and pigment carried by each of those vertices.
    void curvedPatch(Vec a,Vec b,Vec side,float r0,float r1,Vec low,Vec high,
                     float fade,float phase,int kind,float start,float span,Vec d0,Vec d1,
                     float coarse,float fine,float swell=0.f,int outline=0,bool fibre=false){
        const Midrib parent{diff(b,a),d0,d1,start,span,fibre};
        const Midrib* stem=(span>0.f && (outline==13||outline==14||outline==17||outline==24||outline==25))?&parent:nullptr;
        if(coarse<.0001f){
            patch(a,b,side,r0,r1,low,high,fade,phase,kind,start,span,d0,d1,outline,false,stem);
            return;
        }
        // Keep the tissue colour continuous when one chord divides.
        // Senescence is nonlinear. Apply it at the two original ends
        // of a grass blade or dry fibre, before subdividing the pigment.
        const bool graded=((outline>=13&&outline<=17)||outline==24||outline==25)&&kind<7&&std::abs(stress)>=.001f;
        if(graded){low=dryLeaves(low);high=dryLeaves(high);}
        curvedBands(a,b,r0,r1,low,high,start,span,d0,d1,coarse,fine,swell,
            [&](Vec p,Vec q,float rp,float rq,Vec from,Vec to,float u,float du,Vec dp,Vec dq){
                patch(p,q,side,rp,rq,from,to,fade,phase,kind,u,du,dp,dq,outline,graded,stem);
            });
    }
    // A partially covered edge may lie in front of another blade. Keep
    // one open interval for it, independent of the depth used by solids.
    // The incoming optical layer can include lamps, either star and air.
    // Ribbons rooted on one disk often cross different lanes of a
    // packet. Keep the first crossing of each lane together until a
    // second arrives or the disk changes. Each lane still supplies
    // its own depth, aperture, normal, pigment and two star terms.
    // Four sets stay open, so leaves that overlap on a few rays still
    // fill whole packets. A set is lit when no other can take the hit.
    struct RibbonHits {
        struct Set {
            unsigned lanes,held;
            uint32_t emitter;
            bool shaded;                 // above: leaf area over each hit, known for this set
            V pigment,pole;
            F cover,time,opened,gloss,key,amber,above;
        };
        static constexpr int most=4;
        Set sets[most];
        int used=0,oldest=0;
        unsigned lanes=0;                // some set is open
        F cosRay=1.f;
        F* solid=nullptr;                // closes behind leaves that cover a ray together
        F* branch=nullptr;               // depth of the shoot these leaves belong to
        F gap,reach;                     // light left and farthest hit, open sets included
        bool begun=false;
        inline void light(const Garden& source,V d,const Set& q){
            const metropolis::LampWanted lampsFor_(Mask(q.lanes),3);
            auto bed=source.soilHit(q.emitter);
            const auto* crown=bed.disk?nullptr:source.collector.lookup(q.emitter);
            if(q.shaded)foliage::LampDepth::over=&q.above;
            V power=foliage::flux.shade<1>(q.pigment,q.pole,-d,d*q.time,q.opened,q.gloss,q.key,
                         0.f,nullptr,0.f,nullptr,crown,q.amber,bed,q.lanes);
            foliage::LampDepth::over=nullptr;
            if(branch)foliage::leafLight.lay(power,q.cover,q.time,sel(q.cover>.99999f,q.time*1.e-6f,*branch),*branch);
            else{
                F pending=1.e6f;
                foliage::branchLight.lay(power,q.cover,q.time,sel(Mask(q.held),q.time*1.e-6f,pending),pending);
            }
        }
        inline void flush(const Garden& source,V d){
            for(int i=0;i<used;++i)light(source,d,sets[i]);
            used=oldest=0;lanes=0;begun=false;
        }
        inline void add(const Garden& source,V d,uint32_t disk,Mask own,V color,V normal,
                        F alpha,F metres,F sky,F finish,F white,F warm,bool known,F leafArea){
            const Mask live=alpha>0.f;
            if(!any(live))return;
            if(!begun){
                const auto& laid=branch?foliage::leafLight:foliage::branchLight;
                gap=laid.filled?1.f-laid.area:F(1.f);reach=laid.filled?laid.reach:F(0.f);begun=true;
            }
            gap=gap*(1.f-alpha);reach=hi(reach,mask(metres,live));
            *solid=sel(gap<.0005f,hi(*solid,1.f/hi(reach*cosRay,1.e-6f)),*solid);
            Set* q=nullptr;
            for(int i=0;i<used;++i)
                if(!(sets[i].lanes&live)&&sets[i].emitter==disk&&sets[i].shaded==known){q=sets+i;break;}
            if(!q){
                if(used<most)q=sets+used++;
                else{q=sets+oldest;oldest=(oldest+1)%most;light(source,d,*q);}
                q->pigment=color;q->pole=normal;q->cover=alpha;q->time=metres;
                q->opened=sky;q->gloss=finish;q->key=white;q->amber=warm;
                q->emitter=disk;q->shaded=known;q->above=leafArea;
                q->lanes=live;q->held=own&live;
            }else{
                q->pigment=sel(live,color,q->pigment);q->pole=sel(live,normal,q->pole);
                q->cover=sel(live,alpha,q->cover);q->time=sel(live,metres,q->time);
                q->opened=sel(live,sky,q->opened);q->gloss=sel(live,finish,q->gloss);
                q->key=sel(live,white,q->key);q->amber=sel(live,warm,q->amber);
                q->above=sel(live,leafArea,q->above);
                q->lanes|=live;q->held|=own&live;
            }
            lanes=1;
        }
    };
    struct Cutout {
        F solid,through;
        V base;
        foliage::Field::Contribution sources;
        F moment;
        F* branch=nullptr;
        float expand=1.f;
        RibbonHits* ribbons=nullptr;
        F open=1.f,last=32.f;            // what the leaves so far leave of the ray, and the farthest of them
        // Many thin blades close a ray together. Behind the farthest of
        // them nothing is left to see, so no later blade is looked at.
        inline void close(F alpha,F n){
            open=open*(1.f-alpha);
            last=sel(alpha>0.f,lo(last,n),last);
            solid=sel(open<.0015f,hi(solid,last),solid);
        }
    };
    // Exposed membrane, including the pale network and wound return.
    // The branch inventory samples this same wet and dry cuticle. It
    // must not estimate colour from the bare vertex gradients alone.
    static V fineCuticle(V paint,float phase,float radius,int outline,F age,F side,F whole,F n){
        F q=absF(side),rim=pow4(sat(q));
        F rib=bell(side*(29.f+27.f*age));
        F ridge=age*47.15f-5.931f*q-2.37f*q*q+phase;
        F veinlets=pow16(sat(sine(ridge+.29f*sine(age*18.f+phase))))*(.067f-.031f*q);
        F facet=sine(age*49.7f-q*6.87f+phase+.43f);
        F grain=sine(age*158.f-34.f*q+phase*.88f+facet*.53f);
        F pore=sine(side*54.f+age*18.f+phase*1.72f+facet);
        F edge=sine(side*9.f+age*20.f+phase)*rim;
        F light=.127f*rib+veinlets+.014f*facet+.008f*grain+.006f*pore+.017f*edge;
        light=light+.053f*rim+.038f*side;
        if(radius==0.f){
            F striation=sine(side*14.77f+.391f*facet+phase);
            F split=smooth(.91f,.971f,sine(side*24.4f-.31f*grain+.23f*age));
            light=light+.023f*striation+.047f*split+.041f*side;
        }
        F spot=0;
        if(radius>0.f){
            V uv(age*29.12f,side*7.82f,phase);
            F blot=noise(uv);
            F tissue=noise(uv*5.623f+V(blot*.21f,.31f,2.1f));
            light=light+.046f*blot+.021f*tissue;
            spot=smooth(.41f,.84f,blot+.33f*tissue)*(.41f+.59f*age);
            // A backlit leaf transmits diffuse irradiance. Keep
            // geometric coverage independent of the lighting.
            if(outline!=10&&outline<41){
                F translucency=sat(.079f+.104f*rim-.16f*rib);
                paint=paint+V(.268f,.387f,.097f)*(translucency*whole*sat(2.7f*n));
            }
        }
        V pale(.93f,.95f,.56f);
        if(outline>=1&&outline<=8)pale=pale*.54f+paint*1.14f;
        paint=paint+pale*(light*whole);
        paint=paint+V(.143f,.053f,-.078f)*(spot*whole);
        return paint;
    }
    static F terminalOutline(int outline,F a,float detail,float phase){
        const F slot=sq(2.f*a-1.f),pad=sat(1.f-slot);
        F taper;
        if(outline==1||outline==5){
            // Individual scales are visible only across a resolved
            // fascicle. Its narrow base stays attached to the twig.
            F open=sat(13.f*a+.134f)*sat(3.57f*(1.f-a));
            taper=open*(.8f+.17f*a+.03f*detail*sine(57.7f*a+phase));
        }else if(outline==6){
            // Rounded oak lobes alternate around the major veins.
            F ripple=sine(28.7f*a+phase+.54f*sine(8.7f*a+phase));
            taper=sqrtF(pad)*(.68f+.31f*a)*(.83f+.17f*detail*ripple);
        }else if(outline==3||outline==7){
            // Fan blades broaden distally. Compound umbrella leaves
            // instead narrow gently toward the tip.
            F tip=outline==3?.57f+.74f*a:1.04f-.25f*a;
            taper=sqrtF(pad)*tip*(.968f+.022f*detail*sine(39.f*a+phase));
        }else if(outline==4){
            taper=sqrtF(pad)*(1.32f-.83f*a)*(.964f+.032f*detail*sine(89.f*a+phase));
        }else{
            F ripple=.017f*sine(a*63.f+phase)+.013f*sine(a*126.f+phase);
            taper=pad*(.97f+.07f*slot-.21f*(a-.5f))*(1.f+detail*ripple);
        }
        return taper;
    }
    static constexpr int rootedLeaf=38;
    inline void drawLeaf(const Leaf& b,F x,float y,F column,V& color,F& inverse,V ray,F cosRay,Cutout& edge,const Garden& source,const Shoot* parent)const{
        F n=b.inv.at(x,y),u=b.along.at(x,y);
        const bool scrap=b.outline==17&&b.radius==0.f;
        // Intersect the clipped polygon at the same 32 mm camera plane.
        // Its projected bounds also contain points on the discarded side.
        auto live=(n>edge.solid)&~(n>31.25f)&(edge.solid<b.screen.order)
                   &(column>b.screen.x0)&(column<b.screen.x1)
                   &(u>((scrap||b.v0==0.f)?-.5f/b.start:-1.e-7f))
                   &(n-u>((scrap||b.v0+b.dv>.9999f)?-.5f/b.end:-1.e-7f));
        if(!any(live))return;
        F v=b.across.at(x,y),w=b.width.at(x,y);
        F l=(w+v)*b.left,r=(w-v)*b.right;
        if(b.radius<-3.5f){
            F along=sat(u/hi(n,.000001f)*b.dv+b.v0);
            F arch=(.8f+.2f*smooth(0.f,.39f,along))*(1.f-.896f*smooth(.643f,1.f,along));
            w=w*arch;
            l=(w+v)*b.left;r=(w-v)*b.right;
        }else if(b.outline==12){
            // A rounded valve ends inside its tapered structural plate.
            F t=sat(u/hi(.000001f,n)*b.dv+b.v0);
            F end=sat((t-.674f)*3.0674847f);
            F cap=sqrtF(sat(1.f-sq(end)));
            w=w*cap;
            l=(w+v)*b.left;r=(w-v)*b.right;
        }else if(b.radius>0.f){
            // Every analytic contour is contained in the full half-width.
            // Account for the exact transverse filter before skipping it.
            F envelope=b.radius*n;
            if(!any(live&((envelope+v)*b.left>-.586f)&((envelope-v)*b.right>-.586f)))return;
            // The broadening of an elliptical leaf is evaluated after
            // perspective division. Filtering follows the two tangents.
            F t=sat(u/hi(n,.000001f)),a=sat(t*b.dv+b.v0);
            F slot=sq(2.f*a-1.f),pad=sat(1.f-slot);
            F taper;
            // Contours live in the midrib coordinate system, independent
            // of eye direction, curvature subdivision or illumination.
            if(b.outline>=1&&b.outline<=8){
                taper=terminalOutline(b.outline,a,b.detail,b.phase);
            }else if(b.outline==24){
                // The petiole opens into a cupped blade, wider on
                // the older side. Its fine scallops converge toward
                // the tip. They share the positions of the veins.
                F q=sat((a-.113f)*1.1273957f);
                F oval=sqrtF(sat(4.f*q*(1.f-q)))*(.849f+.227f*q);
                F pulse=38.83f*a+2.691f*sq(a)+b.phase+sel(v<0.f,F(.54f),F(0.f));
                F ripple=.037f*sine(pulse)+.011f*sine(2.f*pulse);
                taper=hi(.116f*(1.f-a),oval*(.986f+b.detail*ripple));
            }else if(b.outline==25){
                // Petal claws overlap the cup even before the corolla
                // opens. The edges broaden and separate at the lip.
                F lip=sqrtF(sat(1.f-sq(sat((a-.639f)*2.770083f))));
                F flange=.356f+.631f*smooth(.031f,.65f,a);
                taper=flange*lip*(.964f+.034f*sine(13.13f*a+b.phase));
            }else if(b.outline==27){
                // Rounded anther held on its own filament.
                taper=sqrtF(pad)*(.937f+.061f*sine(a*8.367f));
            }else if(b.outline==17){
                // The folded margin erodes asymmetrically. Keep a
                // continuous central vein when the outer lobes decay.
                F wavy=sine(25.1f*a+1.173f*sine(a*8.9f)+b.phase+sel(v<0.f,F(.91f),F(0.f)));
                F nick=smooth(.579f,.93f,sine(53.71f*a+b.phase-.371f*wavy));
                F loss=smooth(.187f,.513f,a)*smooth(.981f,.77f,a);
                taper=sqrtF(pad)*(1.017f-.173f*a)*(.831f+.136f*wavy-.281f*nick*loss*b.detail);
            }else if(b.outline==10||b.outline>=41){               // civ: 41 a climber's matt blade, 42 the same with holes
                // The petiolule starts inside the round rachis. Its
                // taper becomes the midrib of a serrated, pointed blade.
                F u=sat((a-.084f)*1.091703f);
                F leaf=sqrtF(sat(4.f*u*(1.f-u)))*(1.118f-.376f*u);
                F phase=61.f*u-4.4f*sq(u)+b.phase;
                F tooth=.031f*sine(phase)+.014f*sine(2.f*phase);
                taper=hi(.071f*(1.f-u),leaf*(.964f+b.detail*tooth));
            }else if(b.outline==9){
                // Fern pinnules. The incisions stop at a common rachis.
                F tooth=sat(.5f+.5f*sine(51.7f*a-7.9f*sq(a)+b.phase));
                F cut=smooth(.03f,.71f,tooth);
                taper=sqrtF(pad)*(1.12f-.44f*a)*(.683f+b.detail*(.55f*cut-.331f));
            }else{
                F ripple=.017f*sine(a*63.f+b.phase)+.013f*sine(a*126.f+b.phase);
                taper=pad*(.97f+.07f*slot-.21f*(a-.5f))*(1.f+b.detail*ripple);
            }
            w=envelope*sat(taper);
            l=(w+v)*b.left;r=(w-v)*b.right;
        }
        // Integrate a slightly wider transverse filter for oblique, thin edges.
        F cover;
        if(b.outline==rootedLeaf){
            // Half a pixel diagonal bounds the transverse filter.
            if(!any(live&(l>-.708f)&(r>-.708f)))return;
            // Integrate each projected margin over a square pixel. The
            // projected square has a linear centre and quadratic corners.
            // A diagonal blade must not brighten on alternating scanlines.
            auto margin=[](F d,float x,float y,float inv){
                const float a=std::max(std::abs(x),std::abs(y))*inv;
                const float b=std::min(std::abs(x),std::abs(y))*inv;
                if(b<.0001f)return sat(.5f+d);
                const F q=absF(d);
                const F end=sq(hi(0.f,.5f*(a+b)-q))*(.5f/(a*b));
                const F area=sel(q<.5f*(a-b),.5f-q*(1.f/a),end);
                return sel(d<0.f,area,1.f-area);
            };
            const F left=margin(l,b.width.dx+b.across.dx,b.width.dy+b.across.dy,b.left);
            const F right=margin(r,b.width.dx-b.across.dx,b.width.dy-b.across.dy,b.right);
            cover=sat(left+right-1.f);
        }else cover=sat(sat(l*.854f+.5f)+sat(r*.854f+.5f)-1.f);
        if(scrap){
            // Both pieces meet at the fold. At the two soil contacts
            // no material extends under the receiving surface.
            cover=cover*sat(u*b.start+(b.v0>0.f?.5f:0.f))*
                        sat((n-u)*b.end+(b.v0+b.dv<.9999f?.5f:0.f));
            // The product of two independent margins can reach beyond
            // an acute corner. The sum of their inward distances must
            // also intersect the pixel. Measure its exact box support.
            const auto corner=[&](F seam,float dx,float dy){
                auto limitEdge=[&](F edgeDistance,float sx,float sy){
                    const float d=std::abs(dx+sx),e=std::abs(dy+sy);
                    const float support=.5f*(d+e);
                    const float scale=1.f/std::max(1.e-6f,std::max(d,e));
                    cover=lo(cover,sat((support+(seam+edgeDistance))*scale));
                };
                limitEdge(l,(b.width.dx+b.across.dx)*b.left,(b.width.dy+b.across.dy)*b.left);
                limitEdge(r,(b.width.dx-b.across.dx)*b.right,(b.width.dy-b.across.dy)*b.right);
            };
            if(b.v0>0.f)corner(u*b.start,b.along.dx*b.start,b.along.dy*b.start);
            else corner((n-u)*b.end,(b.inv.dx-b.along.dx)*b.end,(b.inv.dy-b.along.dy)*b.end);
            // A filtered sample can extrapolate past the nearest
            // physical depth of the folded blade. Only the supported
            // part of that depth interval may cover the receiver.
            cover=cover*sat((b.screen.order-edge.solid)/hi(1.e-9f,n-edge.solid));
        }else{
            if(b.v0==0.f)cover=cover*sat(u*b.start+.5f);
            if(b.v0+b.dv>.9999f)cover=cover*sat((n-u)*b.end+.5f);
        }
        auto valid=(cover>.001f)&live;
        if(!any(valid))return;
        F t=sat(u/hi(n,.000001f)),age=t*b.dv+b.v0;
        V paint=V(b.base)+V(b.difference)*t;
        bool lamina=b.outline>=13&&b.outline<=16;
        F fold=lo(1.f,hi(-1.f,v/hi(.0000001f,w)));
        F curl=fold*(.19f+.28f*age);
        F gloss=b.radius>0.f?.66f:.41f;
        F split(0.f);
        if(b.outline>=1&&b.outline<=8&&b.radius>0.f){
            // What a branch carries here is as long as a forearm: a twig with two rows of leaves, or of needles, each as long as leaves are.
            // They show as soon as a pixel is finer than they are; before that the whole twig has their mean colour.
            constexpr float slender[8]={6.62f,3.46f,4.96f,3.14f,5.76f,2.98f,6.14f,5.74f};      // length of the twig over half its width, from Sprays::shape
            const bool needle=b.outline==1||b.outline==5;
            const float pairs=std::floor(b.radius*slender[b.outline-1]*(needle?45.f:12.f)+.5f);
            if(pairs>=3.f){
                const F pitch=n*(b.start/(b.dv*pairs));split=smooth(1.2f,3.6f,pitch);
                if(any(split>0.f)){
                    const F q=absF(fold),row=age*pairs+sel(fold<0.f,F(.5f),F(0.f))-q*(needle?.9f:.6f),own=floorF(row),middle=absF(row-own-.5f);
                    const F half=needle?.38f*(1.f-.5f*q):.5f*(1.f-sq(sq(2.f*q-.9f)));
                    const F leaf=hi(sat((half-middle)*pitch+.5f),smooth(.12f,.04f,q));
                    const F turned=split*sine(2.4f*own+sel(fold<0.f,F(5.f),F(0.f))+b.phase);
                    cover=cover*(1.f-split*(1.f-leaf));
                    paint=paint*(1.f+.18f*turned);curl=curl*(1.f-split)+.42f*turned;
                }
            }
        }
        const F whole=b.detail*(1.f-split);      // veins and spots of one large blade
        if(!lamina&&b.outline!=17&&b.outline!=24&&b.outline!=rootedLeaf){
            F margin=sat(1.f-lo(l,r))*smooth(.04f,.59f,l+r);
            F shimmer=margin*.039f*(.23f+.77f*age);
            paint=paint+V(.98f,.88f,.38f)*shimmer;
        }
        if(b.outline==rootedLeaf){
            // The folded basal sheath opens into a twisting blade. Both
            // margins keep the same phase at each join. Average the keel
            // into the incident field as its two sides cease to resolve.
            const F extent=absF(w)*std::min(b.left,b.right);
            const F keel=fold/hi(.22f,absF(fold));
            const F exposed=smooth(.41f,2.17f,extent);
            const F twist=age*((b.phase-3.14159265f)*.104f);
            curl=twist+fold*(.081f+.073f*age)+keel*(.371f-.228f*age)*exposed;
            gloss=.092f+.058f*exposed;
        }else if(lamina){
            // A keeled sedge, a folded blade and a cylindrical stem
            // have different cross sections but the same cuticle.
            // Retire parallel veins according to the *local* footprint.
            F width=absF(w)*std::min(b.left,b.right);
            F wide=smooth(.671f,3.719f,width);
            F q=absF(fold);
            F rib=bell(fold*10.31f)*smooth(2.17f,9.43f,width);
            F wing=fold/hi(.186f,q);
            if(b.curved&2){
                // Reflect and transmit through the same tissue for both
                // stars, the sky and lamps. A bleached blade has lost
                // the continuous wax that gives a fresh rush its glint.
                F cured=smooth(.018f,.151f,paint.x-paint.y*.97f);
                F growth=smooth(.06f,.88f,age);
                F dry=cured*growth;
                paint=mix(paint,paint*V(.975f,1.083f,1.224f),cured);
                paint=mix(paint,V(.734f,.652f,.392f),dry*.324f);
                gloss=.142f-.126f*cured;
                if(any(valid&(width>.671f))){
                    F ridge=sine(b.phase*2.83f+age*7.1f+fold*5.7f);
                    F fibre=sine(fold*18.7f+.69f*ridge+b.phase*1.73f)*smooth(2.f,8.f,width);
                    F groove=wing*((b.outline==14?.303f:.17f)-.091f*age);
                    F rolled=fold*(.217f+.091f*q*q);
                    curl=mix(curl,groove+rolled+.19f*ridge+.123f*fibre,wide);
                    paint=paint*(1.f+.057f*ridge*wide+.033f*fibre);
                    paint=mix(paint,V(.799f,.721f,.456f),rib*(.15f-.083f*age));
                }
                // A frayed tip breaks at an oblique line. On the other
                // blades the two margins may part along the central vein.
                if(b.v0+b.dv>.663f){
                    F length=hi(0.f,n)*std::min(b.start,b.end)/b.dv;
                    F drift=sine(F(4.713f*b.phase));
                    F f=sine(7.46f*fold+2.17f*b.phase);
                    F split=fold-.28f*drift+.061f*f;
                    F end=.956f+.116f*drift+.017f*fold+.008f*f;
                    F depth=.5f+(end-age)*length;
                    F tear=smooth(.65f,.91f,age)*smooth(.08f,.743f,drift);
                    F slot=sat(.5f+width*(.32f*tear-absF(split)));
                    cover=cover*sat(depth)*(1.f-slot*tear*wide);
                }
                // Contact is the lit receiver itself and has no separate
                // edge. It smoothly hands off to the unfurling sheath.
                if(b.v0<.086f)cover=cover*smooth(0.f,.086f,age);
            }else if(b.outline<=14){
                bool rush=b.outline==14;
                F groove=wing*((rush?.271f:.167f)-.091f*age);
                F rolled=fold*((rush?.194f:.217f)+q*q*(rush?.147f:.091f));
                curl=mix(curl,groove+rolled,wide);
                // Both the side and midrib filter must support a line.
                // Longitudinal strands bleach independently, sometimes
                // turning cinnamon where the distal tissue has cured.
                F length=hi(0.f,n)*std::min(b.start,b.end)/b.dv;
                F silicon=rib*(.159f-.104f*age);
                F paper=wide*pow4(q);
                F bloom=0.f,scar=0.f;
                F light=1.f+paper*.061f-.037f*wide;
                if(any(valid&(width>1.47f))){
                    F streak=smooth(1.47f,5.719f,width);
                    F fibres=smooth(7.f,21.f,width);
                    F fine=smooth(18.f,33.f,width);
                    F axial=smooth(21.3f,57.1f,length);
                    // Long strands fork from a translucent midrib. They lose
                    // contrast at the margins and disappear in older tissue.
                    F group=sine(6.41f*fold+1.93f*b.phase+age);
                    F ribbon=(.49f+.27f*group+.21f*wing)*sat(1.16f-age*.753f);
                    F u=fold*(33.9f-6.1f*age)+.371f*sine(age*5.3f+b.phase)+1.16f*group;
                    F main=sine(u+b.phase);
                    F fineVein=sine(2.79f*u+.216f*main+1.31f*b.phase);
                    F reed=sine(fold*13.9f+3.1f*age+b.phase);
                    F wound=sine(71.f*age+1.57f*fold+2.17f*b.phase);
                    F scarlet=sine(113.f*age-9.17f*fold+2.31f*reed);
                    light=light+ribbon*(.043f*streak*reed+.039f*fibres*main+.031f*fine*fineVein);
                    light=light+streak*axial*(.028f*wound+.022f*scarlet);
                    F strand=pow4(sat(main)),line=pow4(sat(fineVein));
                    silicon=silicon+ribbon*(.024f*fibres*strand+.017f*fine*line);
                    bloom=streak*axial*smooth(.28f,.95f,age)*sat(.537f+.421f*reed);
                    F band=age*39.7f+1.16f*reed+.79f*fold;
                    F cell=sine(band+b.phase+.87f*wound)*sine(11.17f*fold+age*7.31f+b.phase);
                    scar=streak*axial*smooth(.631f,.927f,cell)*(.216f+.517f*age);
                    curl=curl+ribbon*(.046f*fibres*sine(u+b.phase+1.571f)+.031f*fine*fineVein);
                }
                // Bleaching changes albedo before reflection and
                // transmission. The same membrane still sees both stars.
                paint=paint*light;
                paint=mix(paint,paint*V(1.27f,.953f,.817f),bloom*.367f);
                paint=mix(paint,V(.412f,.231f,.083f),scar*.612f);
                F margin=sat(1.f-lo(l,r))*smooth(.119f,1.19f,l+r);
                F pale=sat(silicon+.056f*paper+.044f*margin);
                paint=mix(paint,V(.851f,.844f,.541f),pale);
                gloss=.393f+wide*(rush?.209f:.134f)-rib*.067f;
            }else{
                curl=mix(curl,fold*(.693f+.517f*q*q),wide);
                paint=paint*(1.f+rib*.089f-wide*.063f*q*q);
                gloss=b.outline==15?.413f+.084f*wide:.317f-.083f*wide;
            }
        }else if(b.outline==17){
            F side=absF(fold);
            F rim=smooth(.63f,.971f,side);
            F tilt=sine(12.13f*age+2.7f*fold+b.phase);
            F relief=bell(11.77f*fold);
            curl=fold*(-.327f-.341f*rim+.246f*tilt);
            gloss=.279f+.183f*relief;
            if(!scrap&&b.detail>.029f){
                F vein=pow16(sat(sine(37.f*age-6.1f*side-1.19f*sq(fold)+b.phase)));
                F grain=noise(V(age*15.3f,fold*5.61f,b.phase));
                F decay=smooth(.201f,.773f,.726f*grain+.421f*rim+.143f*tilt);
                // Veins stay pale and waxy after the soft tissue
                // around them is consumed. Their surfaces still curl.
                F fibre=sat(.27f*relief+.183f*vein*(1.f-side));
                F holes=smooth(.713f,.967f,decay)*smooth(.28f,.613f,side);
                paint=mix(paint,V(.891f,.659f,.314f),b.detail*fibre);
                paint=paint*(1.f+b.detail*(.174f*grain-.647f*decay));
                cover=cover*(1.f-.731f*b.detail*holes);
            }
        }else if(b.radius<-2.5f){
            F side=lo(1.f,hi(-1.f,v/hi(w,.0000001f))),q=absF(side);
            F shaft=bell(side*17.f);
            F threshold=age+.047f*q;
            F bar=smooth(.317f,.424f,threshold)*smooth(.675f,.539f,threshold);
            F hair=sine(118.f*age-16.f*q+b.phase)*(b.detail*.87f);
            F curve=sine(age*19.f+q*.478f+b.phase);
            F speck=noise(V(age*54.f,side*3.31f,b.phase));
            paint=paint*(1.f-.181f*bar+.073f*hair-.161f*pow4(q)+.094f*b.detail*(speck+curve));
            paint=paint+V(.871f,.794f,.54f)*(shaft*b.detail*.24f);
            if(b.radius<-3.5f){
                F terminal=smooth(.707f,.851f,threshold);
                V blue=b.radius<-4.5f?V(.179f,.223f,.29f):V(.016f,.038f,.051f);
                paint=mix(paint,blue,(b.radius<-4.5f?.431f:.662f)*terminal);
                F edge=smooth(.75f,1.f,q);
                cover=cover*(1.f-.084f*edge);
            }
        }else if(b.radius<-1.5f){
            F side=lo(1.f,hi(-1.f,v/hi(w,.0000001f))),q=absF(side);
            F curve=side*(11.f+17.f*age)+2.21f*sine(3.76f*age+b.phase);
            F rim=smooth(.671f,1.f,q);
            F grooves=sine(curve+1.23f*sine(curve*.367f+age*7.f));
            F ribs=pow16(sat(.852f*grooves+.152f));
            V uv(age*9.41f,side*4.211f,b.phase);
            F spores=noise(uv);
            F dust=noise(uv*8.371f+V(spores*.28f,.61f,.41f));
            F freckles=smooth(.431f,.783f,spores+.291f*dust)*smooth(.821f,.22f,age);
            F mid=bell(12.7f*side);
            F fold=.166f*rim+.133f*mid+.129f*ribs+.077f*grooves+.047f*dust;
            F satin=smooth(.57f,.99f,age)*(.181f+.179f*q);
            F detail=sat(.247f+1.28f*b.detail);
            paint=paint*(1.f+detail*(fold-.587f*freckles));
            paint=paint+V(.833f,.551f,.418f)*((satin+.046f*ribs)*detail);
            cover=cover*(1.f-(.045f+.063f*rim));
        }else if(b.radius<0.f){
            // Fine venation is only resolved at close range. The dark
            // marginal band and eye spots remain readable in flight.
            F side=lo(1.f,hi(-1.f,v/hi(w,.0000001f)));
            F lateral=absF(side);
            bool hind=b.phase>=1.f;
            float family=hind?b.phase-1.f:b.phase;
            float bias=family<.334f?.083f:family>.632f?-.119f:0.f;
            F fit=sat(.163f+1.23f*b.detail);
            F rim=sat(smooth(.773f,.983f,lateral)+smooth(.881f,.977f,age));
            F sideSpot=hind?.17f+.151f*side:absF(side-.31f);
            F dab=sq((age-(hind?.732f:.659f)-bias)*(hind?5.4f:8.31f))+
                  sq((sideSpot-(hind?.176f:.082f))*(hind?11.2f:3.47f));
            F spot=bell(1.43f*dab);
            F ring=bell(4.63f*(dab-.783f));
            F ray=side*(8.031f+7.82f*age)+1.08f*sine(age*3.37f+b.phase);
            F rachis=sat(.658f+.488f*sine(ray));
            F forks=sat(.458f+.551f*sine(ray*2.f+1.791f*age));
            F vein=pow16(rachis)+.661f*pow16(forks)*smooth(.19f,.867f,age);
            F scallop=smooth(.671f,.714f,age+.027f*sine(side*13.8f));
            F rail=bell((age-.792f)*35.f)*sat(.49f+.648f*sine(ray*1.471f));
            F speck=noise(V(age*73.6f,side*27.13f,b.phase*13.72f));
            F glitter=noise(V(age*199.47f,side*72.127f,b.phase*23.9f));
            F bar=.266f*vein+.191f*scallop-.146f*speck-.107f*glitter;
            V pigment=paint*(1.f-bar*fit);
            V tint=mix(pigment,V(.027f,.032f,.054f),.813f*rim);
            tint=mix(tint,V(1.033f,.876f,.493f),sat(.672f*fit*ring+.461f*rail*fit));
            tint=mix(tint,V(.028f,.039f,.069f),.961f*spot);
            F iridescence=sq(sat(.454f+.394f*sine(ray*2.186f+age*12.7f)+.168f*speck));
            paint=tint+V(.213f,.249f,.416f)*((1.f-rim)*.126f*fit*iridescence);
            cover=cover*sat(.803f+.126f*rim+.071f*spot+.076f*vein);
        }else if(b.outline==11){
            // Two longitudinal bundles bypass the aperture. Opposed
            // laterals feed the seam, linked by short return arcs. The
            // clear space between returns retains the lamina's own dye.
            F lateral=lo(1.f,hi(-1.f,v/hi(.0000001f,w))),q=absF(lateral);
            // Width and the interpolated growth normal agree across
            // paired patches, including when a new chord first appears.
            V mid=V(b.foot)+V(b.delta)*t;
            F incidence=absF(dot(ray,mid))/sqrtF(hi(.000001f,dot(mid,mid)));
            F transverse=2.f*focal*w*cosRay*incidence;
            F station=age*(1.f-age);
            F measured=smooth(2.f,17.f,transverse);
            F artery=q-(.73f-.916f*station);
            F rails=bell(24.f*artery);
            F hoop=bell(34.f*(q-.948f));
            F pulse=14.19f*age+b.phase;
            F amber=sine(pulse);
            F order=age*47.7f+(14.f*age-9.83f)*q+.663f*amber+b.phase;
            F route=order+.452f*sine(pulse+.57f*lateral);
            F capillary=pow16(sat(sine(route)));
            F seam=bell(30.f*(q-.838f))*pow4(sat(sine(2.f*order-b.phase)));
            F veins=measured*(.234f*rails+.097f*capillary+.106f*hoop);
            F cortex=measured*(.036f*sine(19.1f*age+2.7f*amber+7.3f*lateral)-.038f-.17f*seam);
            // Fade each smaller order with its projected width.
            F resolved=smooth(21.f,74.f,transverse);
            if(any(resolved>0.f)){
                F branch=route*2.f+q*(6.62f-4.81f*age)+1.08f*amber;
                F turns=pow16(sat(sine(branch)));
                F knot=lateral*24.82f-.427f*age+1.141f*sine(route+.373f*amber);
                F anastomosis=pow16(sat(sine(knot)));
                F pits=sine(44.87f*age+4.19f*lateral)*sine(35.41f*lateral+5.73f*age);
                veins=veins+resolved*(.067f*turns+.061f*anastomosis)*sat(1.f-rails);
                cortex=cortex+resolved*(.036f*pits-.017f);
                // The raised vascular bands face opposite ways either
                // side of each crest. The fine pits sit between bundles.
                F sign=sel(lateral>0.f,F(1.f),F(-1.f))*sat(q*13.f);
                F crown=(24.f*artery)*rails*rails;
                F margin=(34.f*(q-.948f))*hoop*hoop;
                F ripple=.05f*(pits*anastomosis-turns*.73f);
                curl=curl+resolved*(sign*(.544f*crown+.376f*margin)+ripple);
                F fields=noise(V(age*8.6f,q*2.7f,lateral*1.1f+b.phase));
                F alluvium=noise(V(age*21.3f+fields,lateral*8.5f,b.phase+fields));
                F seal=sat(.29f+fields*.73f+.28f*alluvium);
                F scar=resolved*smooth(.527f,.809f,alluvium+.442f*fields)*
                       (.234f+.766f*age)*sat(1.f-rails-hoop);
                paint=mix(paint,V(.263f,.179f,.073f),scar*.712f);
                cortex=cortex+resolved*(.098f*fields+.051f*alluvium-.045f*seam);
                gloss=sat(gloss+resolved*(.214f*(seal-.29f)-.198f*rails-.143f*hoop)-.254f*scar);
            }
            F tip=smooth(.671f,.961f,age);
            paint=paint*(1.f+cortex)+(V(.65f,.73f,.23f)-paint)*veins;
            paint=paint*(1.f-.159f*tip*pow4(q)*measured);
        }else if(b.outline==12){
            // Darkened lip around a wax-lined central collecting groove.
            // These are pigments. Lighting and transmission remain in
            // the common optical path, including the stellar response.
            F q=absF(lo(1.f,hi(-1.f,v/hi(.0000001f,w))));
            V lamina=V(b.foot)+V(b.delta)*t;
            F incidence=absF(dot(ray,lamina))/sqrtF(hi(.000001f,dot(lamina,lamina)));
            F scale=smooth(3.f,23.f,2.f*focal*w*cosRay*incidence);
            F chin=smooth(.15f,.719f,age);
            F fold=bell(13.f*(q-.174f-.422f*chin));
            F tube=bell(q*5.7f);
            F ribs=pow16(sat(sine(q*22.48f+2.831f*age+b.phase)));
            F dehiscence=pow4(q)*smooth(.282f,.891f,age);
            F channel=scale*(.176f*fold+.067f*ribs+.115f*tube);
            paint=paint*(1.f-scale*(.039f+.247f*dehiscence))+
                  (V(.823f,.641f,.195f)-paint)*channel;
            // An incised chute carries a glossier film than its lip.
            F stern=13.f*(q-.174f-.422f*chin);
            F signedCross=lo(1.f,hi(-1.f,10.f*v/hi(.0000001f,w)));
            F fit=smooth(16.f,47.f,2.f*focal*w*cosRay*incidence);
            curl=curl+signedCross*fit*(.528f*stern*fold*fold-.513f*5.7f*q*tube*tube);
            gloss=sat(gloss+fit*(.239f*tube-.153f*dehiscence-.116f*fold));
        }else if(b.outline==26){
            // The folded ribbon is stiffer at the keel. Raised
            // longitudinal fibres cross the partitions of the
            // air channels. Filter the two directions separately.
            V lamina=V(b.foot)+V(b.delta)*t;
            F cosine=absF(dot(ray,lamina))/sqrtF(hi(.000001f,dot(lamina,lamina)));
            F width=2.f*focal*w*cosRay*cosine;
            F length=hi(0.f,n)*std::min(b.start,b.end)/b.dv;
            F q=absF(fold);
            F broad=smooth(1.7f,9.3f,width);
            F fine=smooth(8.f,31.f,width);
            F keel=bell(8.67f*q);
            F hollow=bell(10.f*(q-.486f));
            F vein=pow4(sat(sine(q*19.614f-.84f*age)));
            F pore=pow16(sat(sine(97.41f*age+1.236f*q+b.phase)));
            F partition=fine*smooth(36.f,105.f,length)*hollow*pore;
            F edge=pow4(q);
            V fibre=mix(V(.471f,.672f,.297f),V(.797f,.656f,.219f),age);
            F rib=broad*(.197f*keel+.112f*edge)+fine*.078f*vein;
            paint=mix(paint,fibre,rib+.192f*partition);
            F wing=fold/hi(.213f,q);
            F core=.253f*(1.f-.67f*age)*wing;
            F roll=wing*(.196f*edge+.087f*keel-.17f*hollow-.073f*partition);
            F twist=.217f*sine(4.127f*age+b.phase);
            curl=mix(curl,core+roll+twist,broad);
            gloss=sat(.461f+broad*(.146f*hollow-.119f*edge)-.115f*partition);
        }else if(b.outline==23){
            // Flattened hairs carry a paired stiffening rib. The
            // narrowest striations vanish first in a wide pixel.
            F q=absF(fold);
            V blade=V(b.foot)+V(b.delta)*t;
            F cosine=absF(dot(ray,blade))/sqrtF(hi(.000001f,dot(blade,blade)));
            F size=2.f*focal*w*cosRay*cosine;
            F level=smooth(2.f,8.f,size),clear=smooth(10.f,41.f,size);
            F shaft=bell(11.9f*q);
            F channel=26.57f*age-9.78f*q+b.phase;
            F cells=sat(sine(channel+.413f*sine(13.127f*age)));
            F barbules=clear*pow4(cells);
            F spine=level*(.241f*shaft+.183f*pow4(q));
            F flake=level*pow4(sat(sine(17.31f*q+.327f*cells+.729f*age)));
            F shield=level*bell(31.f*(age-.151f));
            V strand=mix(V(.394f,.246f,.136f),V(.797f,.537f,.195f),age);
            paint=mix(paint,strand,sat(spine+.141f*barbules+.117f*flake+.183f*shield));
            F ridge=level*sat(8.f*q)*(.237f*shaft-.316f*pow4(q)+.096f*flake-.14f*barbules);
            curl=curl+sel(fold<0.f,-ridge,ridge);
            gloss=sat(.381f-.223f*barbules+.274f*shaft+.103f*flake);
        }else if(b.outline==22){
            // The broad wax leaves open along a stiff keel. Raised
            // pleats follow the keel around the shoulder, then merge
            // into a scarcer set of pores near the dried margin.
            V lamina=V(b.foot)+V(b.delta)*t;
            F cosine=absF(dot(ray,lamina))/sqrtF(hi(.000001f,dot(lamina,lamina)));
            F size=2.f*focal*w*cosRay*cosine;
            F stripe=smooth(2.f,8.f,size),small=smooth(11.f,35.f,size);
            F q=absF(fold);
            F tube=bell(q*12.7f);
            F aging=smooth(.41f,1.f,age);
            F shoulder=6.4f*q+.57f*sine(5.41f*age+b.phase)+1.736f*age;
            F rib=sine(shoulder);
            F pleat=stripe*pow4(sat(rib));
            F blade=small*pow16(sat(sine(shoulder*2.f+q*.17f)));
            F rim=q*q*q*q;
            F split=aging*rim;
            F shine=small*(.467f*blade+.143f*pleat);
            F sheen=stripe*(.15f*tube+.076f*(1.f-split))+.068f*blade;
            F flaw=0.f;
            if(any(small>0.f)){
                F scar=noise(V(b.phase,age*9.137f+q*.53f,fold*3.823f-rib*.13f));
                F pit=noise(V(38.f*age+scar,11.31f*q+b.phase,b.phase));
                flaw=small*smooth(.42f,.841f,scar+.37f*pit);
                F frill=smooth(28.f,74.f,size);
                sheen=sheen+frill*(.09f*pit+.157f*scar-.22f*flaw);
            }
            paint=mix(paint*(1.f-.131f*pleat-.147f*split-.157f*flaw),
                      V(.79f,.84f,.553f),sat(sheen));
            gloss=sat(.49f+.259f*tube-.123f*pleat-.173f*split+.061f*shine-.211f*flaw);
            F folded=sat(q*8.f)*stripe*(.279f*sat(1.f-1.42f*q)+
                           .194f*sine(shoulder+1.57f)-.391f*rim);
            curl=curl+sel(fold<0.f,-folded,folded);
        }else if(b.outline==21){
            // The common abaxial gutter feeds arched lateral veins.
            // Short wavelengths are returned more strongly near the
            // growth normal. Keep the angular tint in the reflectance
            // term, before sky, direct light and wet-surface reflection.
            F q=sat(.5f+.5f*v/hi(w,.0000001f));
            V blade=V(b.foot)+V(b.delta)*t;
            F cosine=absF(dot(ray,blade))/sqrtF(hi(.000001f,dot(blade,blade)));
            F size=2.f*focal*w*cosRay*cosine;
            F shape=smooth(2.f,14.f,size);
            F groove=bell(q*18.f);
            F wall=bell((q-.87f)*12.f);
            F vein=age*49.21f-q*(2.71f+q*(2.63f-.94f*age))+.43f*sine(13.78f*age+b.phase);
            F branch=pow16(sat(sine(vein)));
            F net=smooth(16.f,66.f,size);
            F fine=smooth(44.f,162.f,size);
            F relief=0.f;
            F ridge=shape*(.33f*groove+.17f*wall+.168f*branch);
            F shade=1.f-shape*(.058f+.187f*groove);
            if(any(net>0.f)){
                F crossing=pow16(sat(sine(q*41.42f+.832f*sine(vein))));
                F frets=pow16(sat(sine(vein*3.f+.85f*sine(31.3f*q+age*7.61f))));
                F layer=noise(V(16.73f*age,6.373f*q,b.phase));
                F pit=noise(V(74.83f*age+layer,22.64f*q+layer,b.phase));
                F scar=net*smooth(.423f,.778f,layer+.46f*pit);
                ridge=ridge+net*(.052f*crossing+.08f*frets*sat(.28f+.47f*crossing));
                shade=shade+net*(.144f*layer-.219f*scar)+fine*.13f*pit;
                relief=net*((.263f-.49f*q)*branch+.12f*layer+.081f*crossing)+.088f*pit*fine;
                gloss=gloss-.213f*scar;
            }
            // The common pigment carries the cuticle fraction.
            // Suppress its angular tint at a porous free margin.
            F resin=smooth(.427f,.819f,paint.z/hi(.12f,paint.y));
            F glint=sq(cosine)*(.034f+.112f*shape)*resin*smooth(.963f,.531f,age);
            paint=mix(paint*shade,V(.449f,.712f,.399f),ridge);
            paint={paint.x*(1.f-.21f*glint),paint.y*(1.f-.127f*glint),
                   lo(1.f,paint.z+.427f*paint.y*glint)};
            gloss=sat(.79f*gloss+.319f*groove+.08f*wall);
            curl=curl+shape*(.296f*groove-.23f*wall-.147f*q)+relief;
        }else if(b.outline==18){
            // In a sealed sector the radial component at the common
            // differential scale is one. The side component at a join
            // is the tangent of half the sector angle, stored in phase.
            // Neighbouring wedges yield the same normal at the suture.
            curl=fold*b.phase;
            V panel=V(b.foot)+V(b.delta)*t+V(b.side)*curl;
            F cosine=absF(dot(ray,panel))/sqrtF(hi(.000001f,dot(panel,panel)));
            F scale=smooth(2.f,17.f,2.f*focal*w*cosRay*cosine);
            F q=absF(fold);
            F seam=smooth(.74f,.99f,q);
            F locule=bell((q-.72f*sat(age*2.f))*15.f);
            F keel=bell(q*8.f);
            F ageRibbon=pow4(1.f-sat(absF(2.f*age-1.f)));
            F shape=.179f*keel+.071f*locule+.082f*ageRibbon-.243f*seam;
            paint=paint*(1.f+scale*shape);
            // The pollen vessel is shared by the open and closed
            // phases. Keep the warm plate fixed to its own hinge.
            F detail=smooth(7.f,27.f,2.f*focal*w*cosRay*cosine);
            if(any(detail>0.f)){
                F fine=smooth(26.f,78.f,2.f*focal*w*cosRay*cosine);
                F mass=(1.f-smooth(.851f,1.f,q))*detail;
                F soft=noise(V(fold*2.7f,age*8.13f,7.f*b.phase));
                F pit=noise(V(fold*14.77f+soft,age*31.37f,15.f*b.phase+.482f*soft));
                F furrow=sine(26.63f*fold+7.13f*age+2.51f*soft);
                F sac=sq(pow4(sat(1.f-absF(.669f-absF(fold)-.37f*soft))));
                F speck=smooth(.207f,.61f,soft+.439f*pit);
                paint=paint*(1.f+mass*(.253f*soft+.193f*fine*pit+.083f*furrow-.131f*speck));
                paint=mix(paint,V(.256f,.068f,.026f),mass*sat(.627f*speck+.152f*sac));
                curl=curl+.087f*mass*furrow;
            }
            gloss=.36f+scale*(.129f*(1.f-seam)+.12f*locule);
            curl=curl+scale*fold*(1.f-q)*(.112f*seam-.071f*keel);
        }else if(b.outline==20){
            // A fused whorl terminates in three stiff ribs and six
            // free drip tips. Store the sector and distal fraction in
            // one float. Use one chart across all the upper sutures.
            int k=int(b.phase);
            float taper=1.f-(b.phase-k);
            F below=sat(2.f*age-1.f);
            F fraction=1.f-taper*sq(below);
            F across=fold*fraction;
            curl=across*.363970234f;
            V panel=V(b.foot)+V(b.delta)*t+V(b.side)*curl;
            F cosine=absF(dot(ray,panel))/sqrtF(hi(.000001f,dot(panel,panel)));
            F width=2.f*focal*w*cosRay*cosine;
            F opened=smooth(2.f,24.f,width);
            F large=smooth(9.f,37.f,width);
            F fine=smooth(25.f,79.f,width);
            F cells=smooth(71.f,167.f,width);
            F reach=1.f-sq(sat(1.f-2.f*age));
            F q=absF(fold);
            F mottled=0.f,grain=0.f,pore=0.f;
            if(any(large>0.f)){
                constexpr float x[]={1.f,.76604444f,.17364818f,-.5f,-.93969262f,-.93969262f,-.5f,.17364818f,.76604444f};
                constexpr float z[]={0.f,.64278761f,.98480775f,.86602540f,.34202014f,-.34202014f,-.86602540f,-.98480775f,-.64278761f};
                V surface(reach*(x[k]+curl*z[k]),reach*(z[k]-curl*x[k]),age*1.14f);
                mottled=large*noise(surface*6.71f);
                if(any(fine>0.f)){
                    grain=fine*noise(surface*23.63f+V(mottled,.513f,.762f*mottled));
                    if(any(cells>0.f))
                        pore=cells*noise(surface*88.9f+V(grain,.139f,mottled));
                }
            }
            // Pigment withdraws from the drainage channels. Their
            // branches turn with the local growth field. Cork deposits
            // surround the drip tip and the oldest exposed pores.
            F upper=smooth(.034f,.19f,age);
            F foldLine=bell((q-.948f)*12.6f);
            F bundle=bell(across*17.f);
            F forks=absF(across)-(.09f+.571f*smooth(.074f,.346f,age)-.532f*smooth(.396f,.801f,age));
            F vein=bell(22.f*(forks+.096f*mottled));
            F streams=pow16(sat(sine(66.2f*age-7.1f*absF(across)+2.25f*mottled+1.6f*grain)));
            F junctions=pow16(sat(sine(43.1f*across+2.7f*streams+7.13f*age+mottled)));
            F net=fine*upper*(.22f*streams+.135f*junctions);
            F edge=smooth(.673f,1.f,age)+.27f*foldLine;
            F fleck=smooth(.198f,.491f,mottled+.411f*grain+.133f*pore);
            F gland=bell(12.f*(age-.794f+.113f*mottled))*bell(13.f*(q-.439f+.108f*grain));
            F pale=sat(upper*(opened*(.293f*bundle+.143f*vein)+net)+.56f*large*gland);
            F russet=sat(large*(.316f*edge+fleck*(.467f+.437f*edge))+.12f*cells*sat(.57f+1.6f*pore));
            V blade=paint*(1.f+.352f*mottled+.214f*grain+.197f*pore
                       -opened*(.079f+.24f*foldLine+.119f*upper));
            blade=mix(blade,V(.443f,.525f,.174f),pale);
            paint=mix(blade,V(.254f,.091f,.037f),russet);
            curl=curl+upper*opened*fold*(1.f-q)*(.386f*bundle-.193f*foldLine-.216f*vein+.262f*grain+.194f*pore);
            gloss=sat(.457f+.342f*gland*large-.173f*opened*foldLine-.247f*russet+.116f*grain);
        }else if(b.detail>.035f){
            F side=lo(1.f,hi(-1.f,v/hi(w,.0000001f)));
            paint=fineCuticle(paint,b.phase,b.radius,b.outline,age,side,whole,n);
        }
        if(b.outline==24||b.outline==25){
            // Preserve the fine tissue inherited from the basal carpet.
            // The midline of the living membrane is slightly raised.
            // Side bundles branch away from it and meet at each scallop.
            F lateral=absF(fold);
            F rim=smooth(.691f,.987f,lateral);
            F width=absF(w)*std::min(b.left,b.right);
            F resolved=smooth(7.5f,24.f,width);
            F pulse=38.83f*age+2.691f*sq(age)+b.phase+sel(fold<0.f,F(.54f),F(0.f));
            F forks=sine(pulse+8.13f*(1.f-lateral)-1.62f*(1.f-sq(fold)));
            F seam=bell(16.f*fold);
            if(b.outline==24){
                F heel=.121f+.12f*smooth(.079f,.327f,age);
                F wing=fold/hi(.093f,lateral);
                F relief=pow16(sat(forks))*resolved;
                F channel=heel*(1.f-rim)-.116f*rim;
                curl=wing*(channel+.051f*forks*resolved)+.156f*fold;
                F bleach=(.061f*seam+.044f*relief*(1.f-rim))*resolved;
                paint=paint+V(.82f,.91f,.39f)*bleach;
                gloss=.478f+.157f*seam-.071f*relief;
            }else{
                F vein=pow16(sat(sine(17.91f*fold-.713f*age+b.phase)))*resolved;
                curl=fold*(.327f+.353f*rim);
                paint=paint*(1.f-.111f*vein*(1.f-age));
                gloss=.327f+.121f*rim;
            }
        }
        if(b.outline==42)cover=cover*(1.f-smooth(.57f,.63f,noise(V(age*6.3f,v/hi(w,.0000001f)*2.1f,F(b.phase*3.f)))));
        F alpha=mask(cover*b.fade,valid);
        // The centre ray owns depth only at a physical crossing. The
        // fractional fringe above still contributes its share of light.
        const auto hold=b.outline==rootedLeaf?
            Mask((u<n)&(alpha>0.f)&~((u<0.f)|(v<-w)|(v>w))):Mask(alpha>.48f);
        {
            V raw;
            if(b.curved){
                raw=BladeGradient(b.side).normal(b.foot,b.delta,t);
                curl=curl*sqrtF(hi(.00000001f,dot(raw,raw)));
            }else{
                raw=V(b.foot)+V(b.delta)*t;
                if(b.outline>=13&&b.outline<=16){
                    float arc=dot3(b.delta,b.delta);
                    if(arc>2.f){
                        // The interpolated arch must still have a normal
                        // when the tangent turns almost half a circle.
                        Vec across=cross3(b.side,b.foot);
                        float bow=std::copysign((arc-2.f)*2.f,dot3(across,b.delta));
                        raw=raw+V(across)*(bow*t*(1.f-t));
                    }
                    // Independent tilt of the rolled margin at all joins.
                    if(arc>.13f)curl=curl*sqrtF(hi(.000001f,dot(raw,raw)));
                }
            }
            raw=raw+V(b.side)*curl;
            V normal=raw*(1.f/sqrtF(hi(.000001f,dot(raw,raw))));
            F lifted=.57f+.43f*sat(age);
            F metres=1.f/hi(.0000001f,n*cosRay);
            V p=ray*metres;
            auto& field=foliage::flux;
            // The raised vein and the narrow petiole scatter more
            // diffusely. Transmission follows the same pair of stars,
            // sky and local lights as the rest of the living membrane.
            if(b.outline>=41)gloss=.30f;
            if(b.outline==10)gloss=.41f+.293f*smooth(.074f,.237f,age)*sat(16.f*absF(fold));
            F keyGap=lifted,warmGap=lifted;
            if(parent){
                // The rest of the tree still shelters this tip when
                // the camera resolves individual blades.
                lifted=lifted*parent->gap.sky;
                keyGap=keyGap*parent->gap.key;
                warmGap=warmGap*parent->gap.warm;
            }else if(b.skyCover){
                // The profile and the blade age describe the same
                // shoot. Count their overlapping sky cover once.
                const F overShoot=sat(b.above+b.deltaAbove*t);
                lifted=lo(lifted,1.f-overShoot*(b.skyCover*(1.f/255.f)));
                keyGap=1.f-overShoot*b.cutSun;
                warmGap=1.f-overShoot*b.cutAmber;
            }
            if(edge.ribbons){
                // One lighting call for hits on different rays, whichever leaves they are on.
                const bool rooted=b.outline==rootedLeaf&&(!b.emitter||(b.emitter&soilIndex));
                if(edge.branch)alpha=sat(alpha*edge.expand);
                edge.ribbons->add(source,ray,b.emitter,hold,paint,normal,alpha,metres,lifted,gloss,
                                  b.own*keyGap,warmGap,!rooted&&b.over>=0.f,b.over+b.change*t);
                edge.solid=sel(alpha>.9999999f,hi(edge.solid,n),edge.solid);
                edge.close(alpha,n);
                return;
            }
            const metropolis::LampWanted lampsFor_(alpha>0.f,3);
            const F over_=b.over+b.change*t;
            if(b.over>=0.f)foliage::LampDepth::over=&over_;
            auto soil=source.soilHit(b.emitter);
            const auto* crown=soil.disk?nullptr:source.collector.lookup(b.emitter);
            V energy=field.shade<1>(paint,normal,-ray,p,lifted,gloss,
                                   b.own*keyGap,0.f,nullptr,0.f,nullptr,crown,warmGap,soil,unsigned(valid));
            foliage::LampDepth::over=nullptr;
            if(edge.branch){
                // During emergence the new blades still belong to the
                // same stack as their parent tips. A thin blade behind
                // another shoot cannot shade its illuminated surface.
                F& depth=*edge.branch;
                alpha=sat(alpha*edge.expand);
                foliage::leafLight.lay(energy,alpha,metres,sel(alpha>.99999f,metres*1.e-6f,depth),depth);
                // An actually opaque cuticle already owns its ray.
                edge.solid=hi(edge.solid,mask(n,alpha>.99999994f));
                closeCover(foliage::leafLight,cosRay,edge.solid);
                return;
            }
            auto& layers=foliage::branchLight;
            if(layers.active){
                F z=metres*1.e-6f;
                F pending=1.e6f;
                layers.lay(energy,alpha,metres,sel(hold,z,pending),pending);
                edge.solid=sel(alpha>.9999999f,hi(edge.solid,n),edge.solid);
                edge.close(alpha,n);
                closeCover(layers,cosRay,edge.solid);
                return;
            }
            auto behind=(n<inverse)&(alpha>0.f);
            if(any(behind)){
                // Front + through * (alpha * next + (1 - alpha) * base).
                // Express it as a new sample for the existing 'over' blend.
                // Do this in power to retain the foreground's lamp term too.
                energy=sel(behind,color*color+(energy-edge.base)*edge.through,energy);
                metres=sel(behind,field.moment+(metres-edge.moment)*edge.through,metres);
                auto under=[&](V& incoming,V visible,V base){
                    incoming=sel(behind,visible+(incoming-base)*edge.through,incoming);
                };
                under(field.sample.main,field.visible.main,edge.sources.main);
                under(field.sample.second,field.visible.second,edge.sources.second);
                under(field.sample.sky,field.visible.sky,edge.sources.sky);
            }
            color=field.composite(color,energy,alpha,metres);
        }
        inverse=sel(hold&(n>inverse),lo(n,b.screen.order),inverse);
        edge.through=edge.through*(1.f-alpha);
        edge.solid=sel(edge.through<.018f,inverse,edge.solid);
    }
    using Dice=wild::Dice;
    #include "xerophyte.hpp"
    #include "saltgrass.hpp"
    #include "alien-botany.hpp"
    #include "rosette-crown.hpp"
    #include "shore-sedge.hpp"
    #include "verge.hpp"
    // A low plant of a bed: only its height is cut, to this share. Its leaves stay as long and wide as ever.
    // Whatever rises turns outward by what it loses; only what stands nearly upright gets shorter.
    static constexpr float broadest=3.3f;      // widest size of such a plant, in its own heights
    float squat=1.f;Vec squatUp{0,1,0};
    float laid(float rise,float out)const{
        const float v=rise*rise,h=out*out;
        if(squat>=1.f||!(h>1.e-12f))return out;
        return std::sqrt(h+std::min(1.f,4.f*h/(h+v))*v*(1.f-squat*squat));
    }
    Vec laid(Vec arm)const{
        if(squat>=1.f)return arm;
        const float rise=dot3(arm,squatUp);const Vec side=step(arm,squatUp,-rise);
        const float out=std::sqrt(dot3(side,side));
        return step(scale(squatUp,rise*squat),side,out>1.e-6f?laid(rise,out)/out:1.f);
    }
    IN_SPROUT void sprout(Vec root,Vec up,Vec east,Vec north,Vec breeze,float size,
                float patchTone,float fade,Dice dice,int layer,float distance,float marsh,float shore,
                heath::Dye<float> dye,Vec site,float patchiness,bool aquatic=false,
                const Colony::Trait* inherited=nullptr,const Verge* edge=nullptr)
#ifdef PART_SPROUT
    {
        if(!aquatic&&layer>0&&shore==0.f&&Colony::enabled()){
            auto trait=inherited?*inherited:Colony::choose(site,patchTone,marsh,patchiness,stress,dye,dice.h,layer);
            if(trait.habit!=Colony::absent){
                trait.rest=Colony::restPhase(site,view.preciseTime());
                AlienDraw model{*this,fade,focal*lensed/std::max(.28f,distance)};
                float loading=currentWind.loading;
                float water=limit((1.f/(loading*loading)-1.f)*(1.f/.29f));
                Colony::grow(model,trait,root,up,east,north,breeze,size,dye,dice.h,layer,water);
                return;
            }
        }
        // Species selection uses an independent stream, unaffected by
        // changes to LOD, shadow work, angular culling or branch topology.
        if(stress>.012f&&marsh<.24f&&shore==0){
            Dice select{mixBits(dice.h^0xa319d4e5u)};
            float arid=select(),kind=select();
            if(arid<stress*(layer==0?.161f:.719f)){
                if(layer==0||kind<.584f){
                    if(Colony::enabled()){
                        AlienDraw model{*this,fade,focal*lensed/std::max(.28f,distance)};
                        float aridity=stress;
                        stress*=.17f;
                        Caudex::grow(model,root,up,east,north,breeze,size,kind,select,layer,
                                     site,patchiness,patchTone,aridity,dye,inherited?inherited->extension:0.f);
                        stress=aridity;
                    }else rosette(root,up,east,north,breeze,size,kind,fade,select,layer,distance);
                }
                else thorns(root,up,east,north,breeze,size,fade,select,patchTone,dye);
                return;
            }
        }
        constexpr float golden=2.39996323f;
        const float phase=dice()*6.283185f;
        const auto spin=[&](float a){return add(scale(east,std::cos(a)),scale(north,std::sin(a)));};
        const auto arch=[&](Vec p,Vec q,Vec r,Vec side,float width,Vec black,Vec green,int kind){
            // A quadratic centerline and a tapered lamina. The veins use a
            // common root-to-tip coordinate across every patch.
            Vec control=step(scale(q,1.56f),add(p,r),-.28f);
            if(brush.strength<=0.f&&(band.first>0||band.last<view.h||columnsClipped)){
                // A quadratic Bezier lies within its three control points.
                // All radial profiles peak below 1.4 times the base width,
                // including the collapsed odd vertices.
                auto behind=[&](Vec plane){
                    float gap=1.41f*width*std::abs(dot3(plane,side))+.00038f;
                    return dot3(p,plane)>gap&&dot3(control,plane)>gap&&dot3(r,plane)>gap;
                };
                if(behind(upperPlane)||behind(lowerPlane))return;
                if(columnsClipped&&(behind(leftPlane)||behind(rightPlane)))return;
            }
            // Continuous distance collapse. Odd vertices meet the coarser
            // chord before they are dropped, keeping the silhouette stable.
            float detail=kind==1?smooth1((18.f-distance)/9.f):
                         kind==2?smooth1((10.f-distance)/5.f):smooth1((5.3f-distance)/2.3f);
            float closeCurve=smooth1((2.72f-distance)/1.83f);
            int steps=closeCurve>0.f?8:detail>0.f?4:2;
            Vec start=p,low=black;
            Vec tangent=diff(control,p);
            auto at=[&](float t){return blend(blend(p,control,t),blend(control,r,t),t);};
            auto radial=[&](float t){
                return width*(kind==0?(.55f+1.83f*t)*(1.f-t):
                    kind==1?(.19f+3.46f*t)*(1.f-t)*(1.12f+.07f*t):
                    (.095f+2.32f*t)*std::sqrt(1.f-t));
            };
            float w=radial(0);
            for(int j=1;j<=steps;j++){
                float t=float(j)/steps;
                Vec end=at(t);
                float next=radial(t);
                float curve=steps==8?closeCurve:detail;
                if(steps>2&&j%2&&curve<1.f){
                    float dt=1.f/steps;
                    end=blend(blend(at(t-dt),at(t+dt),.5f),end,curve);
                    next=next*curve+.5f*(1.f-curve)*(radial(t-dt)+radial(t+dt));
                }
                Vec top=blend(black,green,kind==2?smooth1(t*1.52f):t);
                Vec nextT=blend(diff(control,p),diff(r,control),t);
                patch(start,end,side,w,next,low,top,fade,phase,kind,(j-1.f)/steps,1.f/steps,tangent,nextT);
                tangent=nextT;
                start=end;w=next;low=top;
            }
        };
        if(shore!=0.f){
            saltGrass(root,up,east,north,breeze,size,patchTone,shore,layer,dice,distance,fade,arch);
            return;
        }
        auto stem=[&](Vec p,Vec q,float radius,float seed){
            Vec v=diff(q,p);
            float len=std::sqrt(dot3(v,v));
            if(len<.00001f)return;
            addBlade(view,blend(p,q,.5f),scale(v,1.f/len),radius,.5f*len,fade,seed,6);
        };
        Vec base=step(root,up,-std::min(.12f,size*.18f));
        Vec chartreuse=dye.apply(blend({.692f,.539f,.174f},{.461f,.704f,.231f},patchTone));
        Vec cool=dye.apply(blend({.056f,.262f,.153f},{.37f,.672f,.403f},dice()));
        if(herbField){chartreuse=among(chartreuse);cool=among(cool);}
        if(tended){       // garden plants are leaf green, the bluish wax of the wild ones stays outside
            const auto leaf=[](Vec c){return Vec{std::max(c.x,.50f*c.y),c.y,std::min(c.z,.44f*c.y)};};
            chartreuse=leaf(chartreuse);cool=leaf(cool);
        }
        Vec earth=blend({.045f,.059f,.033f},{.066f,.161f,.073f},dice());
        // Different stiffnesses keep a woody shoot from bending like
        // nearby blades. Even submerged roots stay fixed.
        Vec wind=scale(breeze,size);
        if(layer==0){
            // The first sheaths enclose a common, stationary crown. The
            // youngest two are rolled inside the mature leaves. A crown
            // displaced below grade opens a hole where its rays emerge.
            float thick=dice(),shade=dice(),lean=dice();
            const float own=float(mixBits(dice.h^0x35c1e9d7u)>>8)*(1.f/16777216.f),kin=float(mixBits(dice.h^0x91e1b6a3u)>>8)*(1.f/16777216.f);
            const int count=fieldGrass?6+int(18.f*own*own+4.f*thick):10+int(9*thick);
            float reach=(.80f+.53f*dice())*size*(fieldGrass?.50f+.62f*kin:1.f);
            Vec tint=blend(cool,chartreuse,.26f+.63f*shade);
            if(shade>.88f)tint=blend(tint,{.76f,.573f,.192f},.47f);
            if(fieldGrass){
                // The mean of the grass around it: green blades, tips and one straw in eight. The spread is small.
                tint=scale(blend(blend(fieldInk.body,fieldInk.tip,.35f),{.60f,.50f,.27f},.12f),.80f+.18f*shade);
                tint=blend(tint,shade<.33f?Vec{.44f,.37f,.27f}:fieldInk.body,shade<.33f?.45f:.35f);
                earth=scale(tint,.80f);
            }
            Vec crown=step(root,up,-std::min(.006f,.029f*size));
            float scalePx=focal*lensed/std::max(.23f,distance);
            for(int i=0;i<count;i++){
                Vec radial=spin(phase+golden*i+(dice()-.5f)*.69f);
                Vec side=unit(step(cross3(radial,up),radial,dice()-.5f));
                float h=reach*(.54f+.64f*dice()),r=(.42f+.863f*dice())*h;
                float age=limit((i+.81f*dice())/(count-1));
                float open=smooth1(age*1.72f);
                float rise=h*(.804f+.253f*lean-.414f*age);
                float spread=r*(.116f+.836f*open);
                float drag=.731f+.328f*dice();
                Vec light=scale(tint,.52f+.694f*dice());
                if(fieldGrass)light=scale(tint,.93f+.14f*float(mixBits(dice.h^0x7b1fa2c5u)>>24)*(1.f/255.f));
                float width=(.0023f+.0053f*dice()+.003f*thick)*(.771f+.385f*open);
                if(fieldGrass)width*=.34f+.52f*(1.f-own);
                // Old flags roll back down. A rising sheath stands almost
                // parallel to the tiller before the free part can turn.
                float bend=h*(.467f+.127f*age);
                Vec elbow=step(step(crown,up,bend),radial,spread*(.172f+.125f*age));
                Vec point=step(step(crown,up,rise),radial,spread);
                Vec knee=Wind::bendTo(crown,elbow,scale(breeze,.139f*drag*h));
                Vec tip=add(diff(knee,elbow),Wind::bendTo(elbow,point,scale(breeze,.438f*drag*h)));
                if(edge)edge->bend(crown,knee,tip,width*1.41f+.011f);
                Vec joint=scale(diff(tip,crown),.5f);
                Vec rootAxis=step(scale(diff(knee,crown),1.51f),joint,-.51f);
                Vec tipAxis=step(scale(diff(tip,knee),1.72f),joint,-.72f);
                Vec green=blend(earth,light,.59f+.15f*age);
                float pixels=h*scalePx;
                float coarse=smooth1((pixels-8.f)/21.f),fine=smooth1((pixels-43.f)/59.f);
                curvedPatch(crown,knee,side,.69f*width,width,earth,green,fade,phase+i,1,
                            0,.46f,rootAxis,joint,coarse,fine,.069f*width,13);
                curvedPatch(knee,tip,side,width,.000014f,green,light,fade,phase+i,1,
                            .46f,.54f,joint,tipAxis,coarse,fine,.089f*width,13);
            }
            return;
        }
        // Sedges and rushes colonise the narrow waterline. Each stalk has
        // a bent, tapered lamina. Thicker stems carry spent seed heads.
        if(marsh>.24f&&(dice()<marsh||aquatic)){
            if(!aquatic&&Colony::enabled()){
                AlienDraw model{*this,fade,focal*lensed/std::max(.28f,distance)};
                MarshLeaf::grow(model,root,up,east,north,breeze,size,site,dye,
                                patchiness,stress,marsh,phase,dice,true);
                return;
            }
            const int count=11+int(9*dice());
            Vec green=dye.apply(blend({.187f,.387f,.061f},{.672f,.713f,.210f},dice()));
            Vec dark=blend(earth,cool,.31f);
            float sc=size*(.81f+.632f*dice());
            for(int i=0;i<count;++i){
                Vec radial=spin(phase+golden*i+(dice()-.5f)*.52f);
                Vec side=unit(step(cross3(radial,up),radial,.51f*dice()-.238f));
                float h=sc*(.45f+.55f*dice()),r=h*(.08f+.32f*dice());
                Vec p=step(base,radial,(.026f+.13f*dice())*size);
                Vec mid=Wind::bendTo(p,step(step(p,up,h*.63f),radial,r*.187f),scale(wind,.29f));
                Vec end=Wind::bendTo(p,step(step(p,up,h),radial,r),scale(wind,.62f+.381f*dice()));
                Vec tint=scale(green,.62f+.54f*dice());
                if(i==0||i==4){
                    Vec tip=step(end,up,h*.117f);
                    stem(p,end,.0047f,.28f);
                    stem(end,tip,.014f,.83f);
                }else arch(p,mid,end,side,.006f+.012f*dice(),dark,tint,0);
            }
            return;
        }
        // Ferns share the floor of a birch grove with the grass.
        const float variety=grove.fern?.1f:dice();
        if(variety<.21f){
            // The rachis is a chain of hinged internodes. A pinna starts
            // on its actual moving parent, even between wind gusts. Each
            // leaflet has a cut margin resolved by the leaf ray, leaving
            // the central vein intact as it recedes below a pixel.
            // Two broad fronds of six dark pairs read as black rags in the
            // grass. A crown has five, and light falls between the pinnae.
            const int fans=layer==1?5:5+int(dice()*2);
            const float twist=dice()-.5f;
            for(int m=0;m<fans;m++){
                const float age=(m+.44f)/fans;
                Vec radial=spin(phase+golden*m+.49f*(dice()-.5f));
                Vec side=cross3(radial,up);
                float h=size*(.81f+.38f*dice());
                float spread=h*(.38f+.581f*age+.19f*dice());
                float bend=.72f+.48f*age;
                spread=laid(h*(1.63f-bend),spread);
                float arch=.191f*twist+.074f*(dice()-.5f);
                int pairs=layer==1?9:10+int(3.f*dice());
                Vec olive=blend(cool,chartreuse,.40f+.26f*dice());
                Vec deep=scale(olive,.74f);
                Vec p=base;
                float reach=.186f+.057f*dice();
                float radius=.0074f*h;
                Vec resting=base;
                for(int k=0;k<=pairs;k++){
                    float t=reach+(1.f-reach)*k/pairs;
                    Vec stop=step(step(step(base,up,h*t*(1.63f-bend*t)*squat),radial,spread*t*t),
                                  side,h*t*t*arch);
                    Vec q=Wind::bendTo(p,add(p,diff(stop,resting)),scale(wind,(t+.281f)*(k?.153f:.061f)));
                    float next=.0074f*h*(1.f-.81f*t);
                    Vec tangent=unit(diff(q,p));
                    Vec cross=unit(cross3(side,tangent));
                    float turn=.13f*Wind::pulse(phase+2.7f*t)+.21f*twist;
                    Vec across=unit(step(side,cross,turn));
                    Vec green=blend(olive,chartreuse,.47f*t);
                    patch(p,q,across,radius,next,deep,green,fade,phase,0);
                    if(k){
                        float l=h*(.049f+.152f*(1.f-t*t))*(.83f+.35f*dice());
                        float beat=currentWind.flutter(q,phase+.36f*k);
                        for(float sign:{-1.f,1.f}){
                            Vec start=blend(p,q,sign>0?.29f:.49f);
                            Vec out=step(scale(across,sign),tangent,.317f+.79f*t*t);
                            float rise=.152f+.346f*(dice()-.5f)+.156f*beat;
                            Vec end=step(start,unit(step(out,cross,rise)),l*(.933f+.142f*dice()));
                            Vec rib=step(tangent,across,-sign*.369f);
                            Vec width=unit(step(rib,cross,sign*(.261f*twist+.156f*beat)));
                            float r=l*(.122f+.036f*dice());
                            Vec tip=scale(green,.852f+.322f*dice());
                            Vec d=diff(end,start);
                            Vec curl=scale(cross,l*(.28f+.14f*beat));
                            patch(start,end,width,r,r,deep,tip,fade,phase+t*5.f,3,0,1,
                                  add(d,curl),diff(d,curl),9);
                        }
                    }
                    if(k==pairs){
                        Vec end=step(q,tangent,.092f*h);
                        patch(q,end,across,.013f*h,.013f*h,olive,green,fade,phase,3,0,1,{},{},9);
                    }
                    resting=stop;p=q;radius=next;
                }
            }
            // A juvenile shoot remains curled while older fronds spread.
            float curled=fade*smooth1((6.3f-distance)/3.18f);
            if(layer==2&&curled>.001f){
                Vec side=spin(phase+.58f),out=cross3(up,side);
                Vec p=Wind::bendTo(base,step(step(base,up,size*.85f),out,.107f*size),scale(wind,.302f));
                Vec lime=blend(cool,chartreuse,.68f);
                patch(base,p,side,.012f*size,.007f*size,earth,lime,curled,phase,0);
                for(int j=0;j<12;j++){
                    float a=.659f*j;
                    Vec axis=step(scale(up,std::cos(a)),out,std::sin(a));
                    Vec q=step(p,axis,size*(.033f-.00218f*j));
                    float r=size*(.0072f+.00021f*j);
                    patch(p,q,side,r,r,lime,chartreuse,curled,phase,0);
                    p=q;
                }
            }
            return;
        }
        // A woody, branching shrub. There is one shoot per internode and
        // each shoot bears its own alternating compound leaf. Do not select
        // shoots by distance. They thin out continuously at the boundary.
        if(variety>.401f&&variety<.744f){
            int stems=layer==1?3:4+int(dice()*3.f);
            float vigour=.77f+.37f*dice();
            float hue=dice(),bark=dice()*.76f;
            Vec heart=dye.apply(blend({.021f,.112f,.071f},{.071f,.207f,.047f},hue));
            Vec petiole=dye.apply(blend({.312f,.423f,.172f},{.41f,.59f,.059f},patchTone));
            Vec flush=dye.apply(blend({.219f,.53f,.278f},{.487f,.684f,.177f},hue));
            if(hue<.108f)flush=blend({.256f,.215f,.048f},{.788f,.454f,.149f},patchTone);
            // The support is cylindrical when it spans a pixel. A
            // single flat strip can disappear as the plant turns with
            // the wind, leaving its entire attached shoot suspended.
            const float scalePx=focal*lensed/std::max(.28f,distance);
            auto rachis=[&](Vec p,Vec q,Vec side,float r0,float r1,float angle){
                float round=smooth1((r0*scalePx-.52f)*.83f);
                if(round<.999f)patch(p,q,side,r0,r1,heart,petiole,fade*(1.f-round),angle,0);
                if(round<=.001f)return;
                if(brush.strength>0.f)brush.stroke(p,q,side,r0,r1,fade*round);
                if(brush.hidden)return;
                Vec d=diff(q,p);
                float len=std::sqrt(dot3(d,d));
                if(len>.0003f)
                    addBlade(view,blend(p,q,.5f),scale(d,1.f/len),r0,
                             .5f*len,fade*round,hue,6,r1/r0);
            };
            for(int i=0;i<stems;i++){
                float a=phase+golden*i+(dice()-.5f)*.51f;
                Vec out=spin(a),side=cross3(up,out);
                float rise=size*vigour*(.55f+.47f*dice());
                float width=rise*(.24f+.61f*dice());
                Vec tip=Wind::bendTo(base,step(step(base,up,rise*squat),out,laid(rise,width)),scale(wind,.423f));
                Vec knee=step(step(blend(base,tip,.45f),out,-.08f*rise),up,.097f*rise*squat);
                float radius=(.007f+.009f*dice())*rise;
                wood(base,knee,radius*1.14f,fade,bark);
                rachis(knee,tip,side,.743f*radius,.0013f*size,phase);
                int buds=layer==1?4:6;
                float pigment=.69f+.45f*dice();
                for(int j=0;j<buds;j++){
                    float t=j+1==buds?1.f:(j+.37f)/buds;
                    Vec ray=spin(a+golden*j+(dice()-.5f)*.52f);
                    Vec lateral=cross3(ray,up);
                    float length=rise*(.158f+.22f*dice())*(1.16f-.34f*t);
                    Vec start=blend(knee,tip,t);
                    Vec end=step(step(start,ray,laid(length*(.13f+.84f*t),length)),up,length*(.13f+.84f*t)*squat);
                    float vibrato=currentWind.flutter(start,a+.847f*j);
                    end=Wind::bendTo(start,end,step(scale(breeze,.642f*length),up,.112f*length*vibrato));
                    Vec tone=scale(flush,pigment*(.69f+.36f*dice())*(.81f+.38f*t));
                    rachis(start,end,lateral,.0042f*size*(1.f-.63f*t),.00068f*size,a);
                    int leaves=layer==1?4:6;
                    float stroke=.69f+.48f*dice();
                    for(int k=0;k<leaves;k++){
                        float sign=k%2?-1.f:1.f;
                        float u=k+1==leaves?1.f:(k+.84f)/leaves;
                        Vec leaf=blend(start,end,u);
                        float l=length*(.31f+.34f*dice())*stroke;
                        float r=l*(.159f+.127f*dice());
                        Vec azimuth=k+1==leaves?ray:unit(step(ray,lateral,sign*(1.33f-.98f*u)));
                        Vec cross=unit(step(cross3(azimuth,up),up,(dice()-.5f)*1.12f));
                        float curl=.59f*t+.41f*dice()-.45f+.102f*sign*vibrato;
                        Vec rest=step(step(leaf,azimuth,l),up,l*curl);
                        Vec flex=step(scale(breeze,l*(.138f+.283f*u)),up,l*.113f*sign*vibrato);
                        Vec point=Wind::bendTo(leaf,rest,flex);
                        Vec chord=diff(point,leaf);
                        Vec camber=step(scale(up,l*(.492f+.197f*u)),lateral,.164f*l*sign);
                        Vec center=step(blend(leaf,point,.5f),camber,.25f);
                        Vec highlight=scale(tone,.81f+.39f*dice());
                        Vec low=blend(heart,highlight,.258f);
                        Vec middle=blend(highlight,low,.11f);
                        // Each half owns one half of the same quadratic
                        // midrib, including its endpoint derivatives.
                        // Collapse alternate stations onto their parent
                        // chords before retiring subpixel detail.
                        Vec tangent=scale(chord,.5f);
                        Vec rise=step(tangent,camber,.5f),fall=step(tangent,camber,-.5f);
                        float pixels=l*scalePx;
                        float coarse=smooth1((pixels-8.f)/14.f),fine=smooth1((pixels-32.f)/25.f);
                        float leafPhase=a+1.79f*k+.34f*j;
                        curvedPatch(leaf,center,cross,r,r,low,middle,fade,leafPhase,3,0,.5f,
                                    rise,tangent,coarse,fine,0.f,10);
                        curvedPatch(center,point,cross,r,r,middle,blend(highlight,chartreuse,.21f),
                                    fade,leafPhase,3,.5f,.5f,tangent,fall,coarse,fine,0.f,10);
                    }
                }
            }
            return;
        }
        bool reed=variety>.78f;
        if(reed&&!aquatic&&!herbField&&Colony::enabled()){
            AlienDraw model{*this,fade,focal*lensed/std::max(.28f,distance)};
            MarshLeaf::grow(model,root,up,east,north,breeze,size,site,dye,
                            patchiness,stress,marsh,phase,dice,false);
            return;
        }
        int leaves=reed?8:9+int(dice()*5);
        Vec pigment=blend(cool,chartreuse,limit(.65f-.4f*patchTone));
        if(!reed&&variety<.39f)pigment=dye.apply(blend({.04f,.331f,.263f},{.26f,.658f,.601f},dice()));
        for(int i=0;i<leaves;i++){
            float age=(i+.33f)/leaves;
            Vec radial=spin(phase+i*golden);
            Vec side=unit(step(cross3(radial,up),radial,.52f*dice()-.26f));
            float h=size*(1.09f-.59f*age)*(.539f+.56f*dice());
            float r=size*(.191f+.671f*age)*(.62f+.53f*dice());
            float width=(reed?.0113f:herbField?.015f:.036f)*size*(.52f+.89f*dice());
            r=laid(h*(1.03f-.33f*age),r);h*=squat;
            Vec p=step(base,radial,.039f*r);
            Vec mid=Wind::bendTo(p,step(step(p,up,h*.74f),radial,r*.32f),scale(wind,.26f));
            Vec end=Wind::bendTo(p,step(step(p,up,h*(1.03f-.33f*age)),radial,r),scale(wind,.73f));
            Vec tip=blend(pigment,chartreuse,.13f+.27f*dice());
            if(age>.73f&&dice()>.68f)tip=blend(tip,herbField?Vec{.640f,.535f,.300f}:Vec{.69f,.357f,.098f},.47f);
            arch(p,mid,end,side,width,herbField?scale(fieldInk.body,.55f):scale(earth,.53f),scale(tip,.78f+.52f*dice()),!reed);
        }
        if(reed||variety<.32f){
            int stems=reed?2:1;
            for(int j=0;j<stems;j++){
                Vec radial=spin(phase+j*golden),side=cross3(radial,up);
                float h=std::min(2.42f,size*(1.159f+.525f*dice()))*squat;
                Vec tip=Wind::bendTo(base,step(step(base,radial,h*(.12f+.21f*dice())),up,h),scale(wind,1.36f));
                Vec mid=step(blend(base,tip,.6f),radial,-.085f*h);
                stem(base,mid,.0098f,.17f);
                stem(mid,tip,.00552f,.58f);
                const float breed=dice();
                const Vec core=reed?Vec{.48f,.25f,.082f}:
                    breed<.65f?Vec{.46f,.085f,.066f}:breed<.85f?Vec{.62f,.442f,.153f}:Vec{.316f,.12f,.292f};
                const Vec edge=reed?Vec{.93f,.78f,.51f}:
                    breed<.65f?Vec{1.01f,.43f,.182f}:breed<.85f?Vec{1.012f,.93f,.773f}:Vec{.888f,.49f,.756f};
                int buds=reed?8:7;
                for(int k=0;k<buds;k++){
                    Vec v=spin(phase+k*golden);
                    float u=float(k)/buds;
                    Vec anchor=blend(mid,tip,reed?.61f+.37f*u:.938f+.059f*u);
                    float len=size*(reed?.108f:.142f)*(.66f+.48f*dice());
                    float rise=reed?.94f+u*.44f:.09f+.97f*u;
                    Vec end=step(step(anchor,v,len*(reed?.49f:.98f)*(1-u*.58f)),up,len*rise);
                    Vec archPoint=step(blend(anchor,end,.57f),up,len*(reed?-.059f:.185f));
                    Vec cross=cross3(v,up);
                    arch(anchor,archPoint,end,cross,len*(reed?.095f:.259f),core,edge,2);
                    if(!reed&&k<6){
                        Vec endTip=step(step(tip,v,.17f*len),up,len*(.46f+.32f*dice()));
                        Vec pollen=step(endTip,up,-.027f*size);
                        patch(tip,pollen,cross,.002f,.002f,core,edge,fade,phase,0);
                        arch(pollen,blend(pollen,endTip,.55f),endTip,cross,.007f*size,
                             {.914f,.48f,.082f},{1.08f,.823f,.17f},2);
                    }
                }
            }
        }
    }
#else
    ;
#endif
    // Real wood segments and nested volumetric crowns. Branch radius
    // decreases as daughter limbs share the load of the primary stem.
    #include "woody.hpp"
    void wood(Vec a,Vec b,float radius,float fade,float seed,float taper=.744f){
        if(fade<.001f)return;
        Vec d=diff(b,a);
        float len=std::sqrt(dot3(d,d));
        if(len<.0003f)return;
        addBlade(view,blend(a,b,.5f),scale(d,1.f/len),radius,.5f*len,fade,seed,9,taper);
    }
    struct Illumination;
    static float conductors(int species,uint32_t code){
        // Cross-section of the actual number of first axes. Keep the
        // area rule independent of view and projected aperture.
        constexpr float loads[8]={1.4142135624f,1.7320508076f,1.4142135624f,2.2360679775f,
                                   2.4494897428f,1.7320508076f,1.4142135624f,2.2360679775f};
        return (species==1||species==5)&&(code&4u)?2.f:loads[species];
    }
    void crown(Vec center,Vec axis,float radius,float height,float fade,float seed,int species,uint32_t code,Vec bearing={},
               const Illumination* sky=nullptr,int tip=0,float pipe=0.f){
        if(fade<.001f)return;
        collector.tip(focus.camera(center),axis,radius,height,code);
        if(collector.tracing)return;
        dapple.lobe(center,axis,radius,height,fade,code);
        if(projecting)projections.back().cast(center,axis,radius,height,fade,code);
        float reach=std::max(radius,height)*1.53f+.895f;
        Vec point=focus.camera(center);
        if(outside(point,reach))return;
        float tangent=view.tanHalf*float(view.w)/view.h;
        if(std::abs(dot3(point,view.right))>dot3(point,view.forward)*tangent+reach*std::sqrt(1.f+tangent*tangent))return;
        float distance=std::sqrt(dot3(point,point));
        // A bud is the same size in metres through any lens. Compare
        // its tissue and stem detail with the ray cone, retaining the
        // established near-eye support on wide sensors.
        float cone=std::min(1.f,(2.f*view.tanHalf/view.h)*(1080.f/1.1f));
        float skin=(distance-std::max(radius,height))*cone;
        {
            constexpr float P=20.f;                 // pixels from which every tree leaf is drawn as itself
            // Length of its leaves on the screen, at the side of the crown that is nearest.
            const float px=1.073f*radius*Sprays::shape[species].length/std::max(1.e-9f,std::max(.05f,distance-std::max(radius,height))*(2.f*view.tanHalf/view.h));
            skin=std::min(skin,px>=P?4.19f*P/px:4.19f+8.61f*(P-px)/(.35f*P));
        }
        if(skin<12.8f&&!leafColumns)prepareLeaves();
        float material=smooth1((skin-4.19f)/8.61f);
        // Carry the parent pipe into the spray. The first axes
        // are still visible between leaves on a broad terminal long
        // after their finer side shoots have become subpixel.
        float shaft=.021f*1.073f*radius;
        if(pipe>0.f)shaft=std::min(shaft,pipe/conductors(species,code));
        float pixel=std::max(.00001f,(distance-std::max(radius,height))*(2.f*view.tanHalf/view.h));
        float resolved=smooth1((shaft/pixel-.911f)/.72f);
        if(collector.open)collector.accept(view,point,reach+1.f);
        // The scaffold belongs to the whole terminal. Resolve its
        // apertures once before dividing area between blades and volume.
        ShootGap gap;
        if(sky){
            const auto& q=sky->tree.aperture(tip);
            gap.sky=1.f+crownSky*(q.sky(sky->tree.skyArea)-1.f);
            gap.key=1.f+crownStar*(q.direct(sky->primary,sky->beam)-1.f);
            gap.warm=1.f+crownStar*(q.direct(sky->companion,sky->red)-1.f);
        }
        if(skin<12.8f||resolved>.001f){
            if(skin<12.8f){
                shoots.push_back({int(leaves.size()),smooth1((12.8f-skin)/8.61f)*fade,gap});
                currentShoot=uint32_t(shoots.size());
            }
            // Its twigs and leaves are made in the plots that are drawn.
            // Shoots that also cast on the fine grass map are made at once.
            const float shown=skin<12.8f?shoots.back().visible:0.f;
            if(body==0&&leafColumns&&brush.strength<=0.f){
                if(std::max(shown,fade*resolved)>.001f)
                    enterSprig({center,axis,bearing,radius,height,fade,seed,skin,shaft,resolved,stress,focus.plane,
                                species,code,skin<12.8f?uint32_t(shoots.size()-1):0u,
                                shown>.001f?collector.attach():0u,leafFamily});
            }else spraysNear(center,axis,radius,height,fade,seed,species,code,bearing,skin,shaft,resolved);
        }
        if(material>.001f)puff(center,axis,radius,height,fade,seed,species,code,bearing,material,gap);
        currentShoot=0;
    }
    #include "breeze.hpp"
    #include "arboretum.hpp"
    #include "scaffold.hpp"
    struct Illumination {
        const Scaffold& tree;
        Vec primary,companion;
        float beam,red;
    };
    #include "root-collar.hpp"
    // The feet of a trunk follow its size in the picture: 38 metres through the usual lens, as much further as a longer lens
    // brings it near. Exactly 1 at the usual lens and when the part is off.
    static float terminalSpan(uint8_t family){return birch::is(family)?.86f:1.f;}
    // The litter on the soil contributes over its detector, right
    // through the last child which still resolves the smaller leaves.
    static float contactSpan(float dist){
        return footprint::Square<float>{0.f,0.f,dist}.child(0).side;
    }
    static bool contactResolved(float dist){return contactSpan(dist)<4.2f;}
    static float contactShare(float dist){return smooth1((4.2f-contactSpan(dist))*.479f);}
    static float footLens(const Camera& c){
        // Use the detector footprint for the plant search as well as
        // its rays. Doubling sensor height halves angular pixel support.
        return std::min(1.f,(c.tanHalf/.55f)*(1080.f/float(c.h)));
    }
    #include "birch-fallen.hpp"
    // Snow changes the paint of the leaves. Branch positions, the tips
    // of the twigs and their cached shadow geometry follow the same
    // long-term drought as the root, including the bare-tree override.
    IN_TREES void growTree(Vec base,Vec up,float height,float girth,float type,float amount,float fade,float dist,
                  Dice dice,int species,float drought,const Collar* roots=nullptr,float crownSpan=0.f,float leaning=1.f,
                  const double* fixedRoot=nullptr)
#ifdef PART_TREES
    {
        Vec east=unit(cross3(std::abs(up.y)>.96f?Vec{1,0,0}:Vec{0,1,0},up));
        Vec north=cross3(up,east);
        auto spin=[&](float a){return add(scale(east,std::cos(a)),scale(north,std::sin(a)));};
        const Dice born=dice;
        float phase=dice()*6.283185307f;
        float bark=dice(),hue=dice();
        bool pine=type<.266f,fan=type>.81f;
        Vec bend=spin(phase);
        // A tree traced for its shade stands still: time and wind stay out.
        Spine joints(base,up,bend,east,height,pine,collector.tracing?0.:view.preciseTime(),phase,leaning);
        Vec p0=joints.foot,p1=joints.lower,p2=joints.upper,p3=joints.tip;
        float close=smooth1((38.f-dist*footLens(view))/18.f);
        // Keep the entire three-segment collision hull identical to
        // trees.mjs. The terminal shoot above the solid trunk is thin
        // and flexible. Lateral axes flex around their own fixed pivots.
        Vec wind=collector.tracing?Vec{}:currentWind.sway(focus.camera(base),height,species);
        Vec leader=Wind::bendTo(p3,step(p3,up,Arboretum::apex(species)*height),scale(wind,.747f));
        float medium=smooth1((109.f-dist)/44.f);
        float projected=height/std::max(.00001f,dist*(2.f*view.tanHalf/view.h));
        float twigs=std::max(medium,smooth1((projected-43.f)/21.f));
        float spread=height*(pine?.178f:fan?.371f:.307f)*(.77f+.37f*dice());
        if(crownSpan>0.f)spread=crownSpan;
        // A birch shoot retains its five conducting axes and narrow
        // leaves from the directional crown field to the close mesh.
        // Its ecotype still supplies the bark, dye and hydration.
        const float carry=.51f*.744f*girth;
        const float end=std::min(.913f*carry,spread*Arboretum::tuft(species)*(.021f*1.073f)*conductors(species,dice.h));
        const float mean=.5f*(carry+end);
        projecting=false;
        float angle=dot3(sun,up);
        if(medium>0&&!collector.tracing){
            addBlade(view,base,up,girth*3.1f,girth*3.1f,fade*medium,bark,-1);
            addBlade(view,base,up,spread,spread,.34f*fade*medium,bark,-1);
            // Bound the shadow in three dimensions. At the receiver test
            // the actual ray back toward the star instead of projecting
            // a ground-plane rectangle onto the irregular terrain.
            float length=height*std::min(4.05f,1.33f/std::max(.21f,angle));
            Vec center=step(step(base,up,.553f*height),bend,height*.047f*leaning);
            float strength=fade*medium*smooth1((angle+.013f)*6.f);
            if(strength>.001f){
                float sideways=std::sqrt(std::max(.0f,1.f-angle*angle));
                float radius=std::max(spread*1.486f,height*(.273f+.386f*sideways));
                size_t before=list.size();
                addBlade(view,step(center,sun,-length*.41f),sun,radius,length*.59f,strength,float(projections.size()),-4);
                projecting=list.size()>before;
                if(projecting)projections.emplace_back(center,sun,radius);
            }
        }
        if(!collector.tracing)dapple.tree(dist);
        // A terminal has one physical radius. A lens change must never
        // change its silhouette or the area it presents to a star.
        const float factorOfRadius=terminalSpan(leafFamily);
        // Beyond the foot cache, only projected shadows, solar
        // density and the direct ray cone can include this tree.
        bool hidden=collector.tracing||(dist>=38.f&&outside(focus.camera(base),3.f*height+2.f));
        if(hidden&&!collector.tracing&&!projecting&&!dapple.near.reaches(base,3.f*height+2.f)&&
           !dapple.glade.reaches(base,3.f*height+2.f))return;
        if(!hidden)boles.push_back({base,up,girth,bark,species});
        // Stem IDs are negative for old wood and positive for its
        // attached branches. Unrelated shrubs retain [0,1) seeds.
        float stem=-float(boles.size());
        const float twig=-stem;
        if(projecting){
            auto& light=projections.back();
            light.branch(p0,p1,girth,fade);
            light.branch(p1,p2,girth*.774f,fade);
            light.branch(p2,p3,girth*.51f,fade);
            light.branch(p3,leader,mean,fade);
        }
        if(!collector.tracing)collector.prepare(view,radialUp,sun,
            focus.camera(step(base,up,.624f*height)),dist,height,hidden);
        const Vec calm=collector.open?Spine(base,up,bend,east,height,pine,0.,phase,leaning).tip:p3;
        // The part of a sway across an arm, as bendTo() lets it act.
        auto across=[](Vec arm,float share,Vec& a,Vec& b){
            const float inv=1.f/std::max(1.e-12f,dot3(arm,arm));
            a={share*(1.f-arm.x*arm.x*inv),-share*arm.x*arm.y*inv,-share*arm.x*arm.z*inv};
            b={share*(1.f-arm.y*arm.y*inv),-share*arm.y*arm.z*inv,share*(1.f-arm.z*arm.z*inv)};
        };
        Vec crest0{},crest1{};
        if(collector.tracing){
            across(up,.747f,crest0,crest1);
            collector.give0=collector.give1={};
            collector.branch(focus.camera(p0),focus.camera(p1),girth);
            collector.branch(focus.camera(p1),focus.camera(p2),girth*.774f);
            collector.branch(focus.camera(p2),focus.camera(p3),girth*.51f);
            collector.give0=scale(crest0,.5f);collector.give1=scale(crest1,.5f);
            collector.branch(focus.camera(p3),focus.camera(leader),mean);
        }
        if(!collector.tracing){
            dapple.limb(p0,p1,girth);
            dapple.limb(p1,p2,girth*.774f);
            dapple.limb(p2,p3,girth*.51f);
            dapple.limb(p3,leader,mean);
        }
        if(!hidden){
            wood(p0,p1,girth,fade,stem);
            wood(p1,p2,girth*.774f,fade,stem);
            wood(p2,p3,girth*.51f,fade,stem);
            wood(p3,leader,carry,fade,twig,end/carry);
        }
        if(close>.001f&&!collector.tracing){
            if(roots)buttress(base,fade*close,stem,*roots);
            else{
                // Independent specimens outside a stand have no tile.
                double at[3]={view.nearEye[0]*1.e6+base.x,view.nearEye[1]*1.e6+base.y,view.nearEye[2]*1.e6+base.z};
                Collar tree;
                tree.grow(at,up,bend,girth,dice.h);
                buttress(base,fade*close,stem,tree);
            }
            shelves(base,up,east,north,bend,height,girth,amount,fade*close,dice.h);
        }
        const Scaffold& tree=Scaffold::model(species,dice.h,leafFamily);
        Vec xdir=bend,zdir=cross3(up,bend);
        const Vec source={dot3(xdir,sun),dot3(up,sun),dot3(zdir,sun)};
        Vec companion=source;
        if(ephemeris::enabled()){
            const auto v=ephemeris::sun().amber;
            Vec red={float(v.x),float(v.y),float(v.z)};
            companion={dot3(xdir,red),dot3(up,red),dot3(zdir,red)};
        }
        const Illumination sky{tree,source,companion,tree.projection(source.y),tree.projection(companion.y)};
        if(!hidden){
            auto& trunk=boles.back();
            trunk.stain=weathering(species,girth,bark);
            trunk.pale=birch::is(leafFamily);
            trunk.path[0]=diff(p0,base);
            trunk.path[1]=diff(p1,base);
            trunk.path[2]=diff(p2,base);
            trunk.path[3]=diff(p3,base);
            trunk.inverseHeight=1.f/height;
            trunk.inverseCrown=1.f/(spread*spread);
            for(int j=0;j<4;j++){
                const auto& gap=tree.axial[j];
                trunk.light[j]={gap.direct(source,sky.beam),gap.direct(companion,sky.red),gap.sky(tree.skyArea)};
            }
        }
        auto neck=[&](float t){
            return t<.313f?blend(base,p1,t/.313f):t<.603f?
                blend(p1,p2,(t-.313f)/.29f):blend(p2,p3,(t-.603f)/.319f);
        };
        auto calmNeck=[&](float t){return t<.603f?neck(t):blend(p2,calm,(t-.603f)/.319f);};
        Vec tips[88],tangent[88],still[88],give0[88],give1[88];
        float throat[88];
        float span=spread*(1.f+drought*(pine?-.157f:.183f));
        for(int i=0;i<tree.count;i++){
            const auto& link=tree.links[i];
            const auto& joint=tree.joints[i];
            Vec start=link.parent<0?neck(link.neck):tips[link.parent];
            Vec chord=link.parent<0?Vec{0,link.neck,0}:tree.links[link.parent].p;
            Vec delta=diff(link.p,chord);
            Vec rest=step(step(step(start,xdir,delta.x*span),zdir,delta.z*span),up,height*delta.y);
            float width=spread*joint.reach;
            float age=joint.age;
            // Hanging rachises also present area to the flow. A heavy
            // conducting axis is less compliant than a single shoot.
            float load=(width+.478f*height*std::abs(delta.y))*joint.compliance;
            Vec tip=tips[i]=rest;
            if(collector.tracing){
                // A bough goes with the mean of its two ends.
                Vec from0{},from1{};
                if(link.parent>=0){from0=give0[link.parent];from1=give1[link.parent];}
                across(diff(rest,start),age,give0[i],give1[i]);
                give0[i]=add(give0[i],from0);give1[i]=add(give1[i],from1);
                collector.give0=blend(from0,give0[i],.5f);collector.give1=blend(from1,give1[i],.5f);
            }else{
                Vec flutter=currentWind.tips(focus.camera(rest),link.phase,load);
                tip=tips[i]=Wind::bendTo(start,rest,step(flutter,wind,age));
                if(collector.open){
                    still[i]=add(link.parent<0?calmNeck(link.neck):still[link.parent],diff(rest,start));
                    collector.shift=diff(tip,still[i]);
                }
            }
            float pipe=girth*link.pipe;
            Vec stem=diff(tip,start);
            float l2=std::max(.000001f,dot3(stem,stem));
            const bool terminal=joint.terminal;
            const float duty=link.parent<0?0.f:joint.support;
            auto segment=[&](Vec a,Vec b,float root,float end){
                if(projecting)projections.back().branch(a,b,root,medium*fade);
                collector.branch(focus.camera(a),focus.camera(b),root);
                if(!collector.tracing)dapple.limb(a,b,root);
                if(hidden||twigs*fade<.001f)return;
                Vec d=diff(b,a);
                float l=std::sqrt(dot3(d,d));
                if(l<.0003f)return;
                addBlade(view,blend(a,b,.5f),scale(d,1.f/l),root,.5f*l,twigs*fade,twig,9,end/root);
            };
            // Forward-progress cubic with a free transverse turn.
            // Never elongate a link when its parent is foreshortened.
            // Radius at an attachment cannot exceed the wood carrying
            // it. Share the end cross section in proportion to each
            // daughter pipe. A solitary axis therefore has no exposed
            // spherical joint or sudden increase in diameter.
            float baseR=link.parent<0?std::min(.891f*(girth*joint.support),1.219f*pipe):
                                      throat[link.parent]*duty;
            float tipR=std::min(baseR*.991f,pipe*(terminal?.786f:.998f));
            if(terminal){
                // Stop the taper at the aggregate terminal area.
                // Thick limbs become needles and broad leaves through
                // the same material junction, under the same bend.
                float r=spread*link.size*(1.f-.161f*drought)*factorOfRadius;
                tipR=std::min(tipR,r*(.021f*1.073f)*conductors(species,dice.h));
            }
            throat[i]=tipR;
            // Only a curved link consumes the outgoing tangent of its
            // immediate parent. The largest eligible child pipe bounds
            // that test with precisely the same multiplication and cut.
            // A tracing donor only records segments at least .095 m in
            // radius. Its taper never grows past the attachment radius.
            const bool emit=!collector.tracing||!(baseR<.095f);
            const bool curved=emit&&pipe>.0181f&&joint.longArm;
            if(curved||girth*joint.childPipe>.0181f){
                Vec loadAxis=tree.daughter[i];
                float length=std::sqrt(l2);
                Vec dir=scale(stem,1.f/length);
                Vec next=step(step(scale(up,loadAxis.y),xdir,loadAxis.x),zdir,loadAxis.z);
                tangent[i]=terminal?dir:unit(step(dir,next,.879f));
                if(curved){
                    Vec to=tangent[i];
                    Vec previous=link.parent<0?up:tangent[link.parent];
                    float guide=link.parent<0?.59f:.34f+.66f*duty*duty;
                    guide*=smooth1((dot3(previous,dir)+.838f)/.92f);
                    Vec from=unit(blend(dir,previous,guide));
                    Vec side=cross3(previous,dir);
                    float turn=.114f*(link.tint-.5f)*(1.f-duty);
                    Vec a=step(scale(from,.366f*length),side,turn*length);
                    Vec b=scale(to,-.352f*length);
                    float curvature=dot3(from,to);
                    int joints=2;
                    if(pipe>.033f&&l2>.49f){
                        float sag=length*std::max(0.f,1.f-curvature);
                        joints=std::clamp(int(1.12f+std::sqrt(.94f*sag/pipe)),2,5);
                    }
                    Vec p=start;
                    float r=baseR;
                    for(int at=1;at<joints;at++){
                        float f=float(at)/float(joints);
                        float t=1.f-f;
                        Vec q=step(step(step(start,stem,f*f*(3.f-2.f*f)),a,3.f*f*t*t),b,3.f*f*f*t);
                        float eased=link.parent<0?1.f-t*t:f;
                        float h=baseR+eased*(tipR-baseR);
                        segment(p,q,r,h);
                        p=q;r=h;
                    }
                    segment(p,tip,r,tipR);
                }
            }
            if(emit&&!curved)segment(start,tip,baseR,tipR);
            if(!link.size)continue;
            if(collector.tracing){collector.give0=give0[i];collector.give1=give1[i];}
            float r=spread*link.size*(1.f-.161f*drought),rise=r*link.aspect*(1.f-.231f*drought);
            const float bare=std::clamp(drought-1.f,0.f,1.f);      // without leaves only the twigs are left
            r*=factorOfRadius*(1.f-.62f*bare);
            Vec horizontal=step(scale(xdir,link.p.x),zdir,link.p.z);
            // Parallel transport the shoot's resting frame by the same
            // finite rotation as the supporting tip. bendTo preserves
            // arm length and keeps the angle below ninety degrees.
            Vec resting=diff(rest,start);
            Vec cross=scale(cross3(resting,stem),1.f/l2);
            float inv=l2/(l2+std::max(0.f,dot3(resting,stem)));
            auto carried=[&](Vec v){
                Vec shift=cross3(cross,v);
                return step(add(v,shift),cross3(cross,shift),inv);
            };
            Vec localAxis=unit(carried(step(up,horizontal,link.tilt)));
            horizontal=carried(horizontal);
            float value=.661f*hue+.339f*link.tint;
            // The two habits within a species persist across its
            // crown. New twigs keep their own phyllotaxy and azimuth.
            // The crown and its individual shoots index the same
            // inherited habit. Keep the high bits for live detail.
            uint32_t code=(mixBits(link.key^dice.h)&~7u)|(mixBits(link.key^(dice.h%48))&3u)|(dice.h&4u);
            crown(tip,localAxis,r,rise,fade*(1.f-bare*twigs),value,species,code,horizontal,&sky,i,terminal?tipR:0.f);
        }
        if(collector.tracing){collector.slim=1.f;collector.give0=crest0;collector.give1=crest1;}
        if(collector.open)collector.shift=diff(leader,step(calm,up,Arboretum::apex(species)*height));
        crown(leader,up,spread*Arboretum::tuft(species),spread*Arboretum::plumb(species),fade*(1.f-std::clamp(drought-1.f,0.f,1.f)*twigs),hue,species,dice.h^0x23711u,bend,
              &sky,tree.count,end);
        if(collector.tracing)return;
        if(collector.open&&collector.seen){
            double at[3]={view.nearEye[0]*1.e6+base.x,view.nearEye[1]*1.e6+base.y,view.nearEye[2]*1.e6+base.z};
            if(fixedRoot)for(int i=0;i<3;i++)at[i]=fixedRoot[i];
            crownShade(at,up,height,girth,type,amount,born,species,spread,leaning,drought);
        }
        collector.open=false;
    }
#else
    ;
#endif
    // Grid clipping and scatter match trees.mjs, including the decision
    // order and seed consumed by every plant before its first branch.
    // Heaps (1) and gaps (0) of the sward over the ground of one clump, 8 by 8
    // points along its own two axes. A function of the place alone.
    struct Mounds {
        static constexpr float half=1.77f;      // GrassStand::width
        uint16_t at[64];
        uint8_t left[64];      // what unworn() leaves standing there
        uint8_t room[64];      // metres to the nearest wall or way, -1 to 1
    };
    #include "sprays.hpp"
    // Projection-only branch store. The parent owns the sunlight and
    // shadow fields. Project all geometry with the same global pixel
    // coordinates and the same x/y worker clipping rules.
    bool indexed=false;
    // The nearest first, so that what is in front closes the ray before the
    // rest is looked at. Only the plant and the camera decide.
    static void frontFirst(std::vector<Fragment>& row){
        std::sort(row.begin(),row.end(),[](const Fragment& a,const Fragment& b){
            return a.distance<b.distance||(a.distance==b.distance&&(a.index<b.index||(a.index==b.index&&a.mask<b.mask)));});
    }
    static void transpose(std::vector<Fragment>& row){
        static_assert(rowSize+32/rays<32);
        for(size_t i=0;i+32<=row.size();i+=32){
            auto* group=&row[i];
            uint32_t lines[rowSize+1]{},columns[32/rays]{};
            float limit=group[0].distance;
            for(int j=0;j<32;j++){
                uint32_t on=1u<<j,m=group[j].mask;
                int first=__builtin_ctz(m);
                int past=32-__builtin_clz(m&((1u<<rowSize)-1));
                lines[first]^=on;
                lines[past]^=on;
                for(int k=0;k<32/rays;k++)
                    columns[k]|=on&-((m>>(rowSize+k))&1u);
                limit=std::min(limit,group[j].distance);
            }
            uint32_t live=0;
            for(int j=0;j<rowSize;j++){
                live^=lines[j];
                group[j].mask=live;
            }
            for(int k=0;k<32/rays;k++){
                group[rowSize+k].mask=columns[k];
            }
            group[rowSize+32/rays].bound=limit;
        }
    }
    void indexBranches(){
        arrangeLeaves();
        // A resolved projection has no receivers. Transpose each full
        // group of 32 rectangular fragments into 16 row bit sets and
        // one bit set per ray segment. The terminal count of any run is
        // exclusive, so its end toggles the same bit as its beginning.
        // Leave the final short group in its original form. The ray test
        // intersects row and segment and visits the original ordering.
        for(auto& row:tiles){frontFirst(row);transpose(row);}
        indexed=true;
    }
    // The same picture through a smaller rectangle.
    void lend(const Garden& parent,const GardenBand& own){
        view=parent.view;body=0;band=own;clipTo(view);
        focal=.5f*view.h/view.tanHalf;focus=Focus{};lens=parent.lens;
        radialUp=parent.radialUp;sun=parent.sun;daylight=parent.daylight;
        stress=parent.stress;dormancy=parent.dormancy;crownSeason=parent.crownSeason;currentWind=parent.currentWind;air=parent.air;
    }
    void beginBranches(const Garden& parent){
        collector.reset(parent.view);
        indexed=false;
        view=parent.view;body=0;band=parent.band;
        focal=.5f*view.h/view.tanHalf;
        leafColumns=0;leaves.clear();shoots.clear();currentShoot=0;sprigs.clear();fans.clear();sheds.clear();
        upperPlane=parent.upperPlane;lowerPlane=parent.lowerPlane;
        leftPlane=parent.leftPlane;rightPlane=parent.rightPlane;
        upper=parent.upper;lower=parent.lower;topCap=parent.topCap;bottomCap=parent.bottomCap;
        columnsClipped=parent.columnsClipped;
        leftLimit=parent.leftLimit;rightLimit=parent.rightLimit;
        leftCap=parent.leftCap;rightCap=parent.rightCap;
        radialUp=parent.radialUp;sun=parent.sun;daylight=parent.daylight;
        dormancy=parent.dormancy;crownSeason=parent.crownSeason;currentWind=parent.currentWind;air=parent.air;
        tiles.resize(grid(band,32,rowSize,columns,tileOrigin));
        for(auto& bin:tiles)bin.clear();
        list.clear();boles.clear();logs.clear();sprays.clear();
        projecting=false;brush.hidden=false;brush.strength=0.f;dapple.retire();
    }
    #include "canopy-fields.hpp"
    #include "deep-floor.hpp"
    #include "stands.hpp"
    TreeRange::Clearing clearing;
    #include "stand-optics.hpp"
    // Every active receiver follows the root's own chart. Neighboring
    // trees supply the same branches and tips as primary hits, all of
    // them in their still pose. A donor generates no pixels and never
    // asks for another donor. Do not admit or reject a donor by the
    // current camera rectangle: the map is kept for other pictures.
    IN_TREES std::shared_ptr<const TreeKeep::Buds> stillTree(const double* root,Vec up,float height,float girth,float type,float amount,
                                                    Dice born,int species,float spread,float leaning)
#ifdef PART_TREES
    {
        if(auto kept=TreeKeep::find(root,born.h))return kept;
        struct Still {
            Garden& g;
            const Focus lens;
            const Camera seen;
            const bool casting,tracing;
            std::vector<CrownBeam::Bud> own;
            explicit Still(Garden& q):g(q),lens(q.focus),seen(q.view),casting(q.projecting),tracing(q.collector.tracing){
                own.swap(g.collector.sources);g.focus=Focus{};g.collector.tracing=true;
                // The same tree whoever grows it, through any lens.
                g.view.w=1920;g.view.h=1080;g.view.tanHalf=.55f;
            }
            ~Still(){own.swap(g.collector.sources);g.focus=lens;g.view=seen;g.projecting=casting;g.collector.tracing=tracing;}
        };
        std::shared_ptr<const TreeKeep::Buds> made;
        {
            const Still pose(*this);
            collector.sources.reserve(160);
            constexpr float far=1.e7f;      // detail of the picture stays out of it
            growTree(Vec{},up,height,girth,type,amount,1.f,far,born,species,stress,nullptr,spread,leaning);
            made=std::make_shared<const TreeKeep::Buds>(collector.sources.begin(),collector.sources.end());
        }
        return TreeKeep::keep(root,born.h,std::move(made));
    }
#else
    ;
#endif
    // Gives the shoots of this tree their two maps. Those that do not exist
    // yet are only described here, see CrownKeep::wait.
    std::shared_ptr<CrownShade> crownShade(const double* origin,Vec up,float height,float girth,float type,float amount,
                                           Dice born,int species,float spread,float leaning,float drought){
        auto job=std::make_shared<CrownShade>();
        const uint32_t key=born.h;
        const bool moving=ephemeris::enabled();
        const double turn=double(mixBits(key^0x5bd1e995u))/4294967296.;
        const double moment=moving?ephemeris::solarTime(view.preciseTime())/CrownKeep::interval()+turn:0.;
        const long long tick=(long long)std::floor(moment);
        const float phase=float(moment-double(tick));
        std::shared_ptr<CrownKeep> kept[2];
        bool mine[2]{};
        for(int i=0;i<(moving?2:1);i++)kept[i]=CrownKeep::take(origin,key,tick+i,mine[i]);
        for(size_t i=collector.opened;i<collector.done.size();i++){
            auto& q=collector.done[i];
            q.now=kept[0];q.next=kept[1];q.phase=phase;
        }
        if(!mine[0]&&!mine[1])return {};
        for(int i=0;i<3;i++)job->root[i]=origin[i];
        job->up=up;job->height=height;job->girth=girth;job->type=type;job->amount=amount;
        job->spread=spread;job->leaning=leaning;job->stress=drought;job->seed=key;
        job->species=species;job->family=leafFamily;
        job->moving=moving;job->turn=turn;job->tick=tick;
        for(int i=0;i<2;i++)if(mine[i])job->kept[i]=kept[i];
        for(int i=0;i<2;i++)if(mine[i])kept[i]->hand(job);
        return job;
    }
    // On a Garden that draws nothing. Place, time and tree say it all.
    IN_GARDEN void castShade(const CrownShade& job)
#ifdef PART_GARDEN
    {
        std::shared_ptr<CrownKeep> kept[2];
        bool mine[2]{};
        for(int i=0;i<2;i++){kept[i]=job.kept[i].lock();mine[i]=bool(kept[i]);}
        if(!mine[0]&&!mine[1])return;
        const double* origin=job.root;
        const Vec up=job.up;
        const float height=job.height;
        const bool moving=job.moving;
        const double turn=job.turn;
        const long long tick=job.tick;
        stress=job.stress;leafFamily=job.family;
        try{
            collector.sources=*stillTree(origin,up,height,job.girth,job.type,job.amount,Dice{job.seed},job.species,job.spread,job.leaning);
            const Vec centre=scale(up,.624f*height);
            float receiving=1.f;
            for(const auto& q:collector.sources){
                Vec a=diff(q.p,centre);
                receiving=std::max(receiving,std::sqrt(dot3(a,a))+std::max(q.r,q.h));
            }
            const int side=(int(std::ceil((receiving+1.5f)*4.f))+15)&~15;
            // A star casts here while it stands above the local horizon.
            struct Beam {SolarMap<2,true> *map,*slim;Vec sun;CrownKeep* home;};
            Beam beams[4];
            int count=0;
            for(int i=0;i<2;i++)if(mine[i]&&side>0&&side<=512){
                const auto light=ephemeris::atSolar(0,moving?(double(tick+i)-turn)*CrownKeep::interval():0.);
                auto aim=[&](SolarMap<2,true>& map,SolarMap<2,true>& slim,ephemeris::Vector l){
                    const Vec sun{float(l.x),float(l.y),float(l.z)};
                    const float rise=dot3(up,sun);
                    if(rise<-.05f)return;
                    const auto x=ephemeris::polar.cross(l).unit(),y=l.cross(x).unit();
                    for(auto* m:{&map,&slim}){
                        m->sun=sun;
                        m->a={float(x.x),float(x.y),float(x.z)};
                        m->b={float(y.x),float(y.y),float(y.z)};
                        m->star=.0025f/std::max(.098f,rise);
                        m->light=1.f;m->phase=0.f;m->twin=false;
                        m->side=side;m->count=side*side;
                        m->x0=m->y0=.5f*side;
                        m->ax0=m->ay0=0.f;m->ax1=m->ay1=float(side-1);
                    }
                    beams[count++]={&map,&slim,sun,kept[i].get()};
                };
                aim(kept[i]->first,kept[i]->slimFirst,light.key);
                if(moving)aim(kept[i]->second,kept[i]->slimSecond,light.amber);
            }
            if(count){
                neighbours(origin,centre,receiving+1.f,[&](Vec v,float cover){
                    for(int i=0;i<count;i++){
                        const float along=dot3(v,beams[i].sun);
                        if(std::abs(along)<=48.f+cover&&dot3(v,v)-along*along<cover*cover)return true;
                    }
                    return false;
                });
                bool birch=false;
                for(const auto& q:collector.sources)birch|=q.slim!=1.f;
                // The store of the sums is lent, only the result stays.
                static thread_local std::vector<float> sums;
                auto cast=[&](SolarMap<2,true>& map,bool slim){
                    map.moments.swap(sums);
                    for(const auto& q:collector.sources)
                        map.cast(diff(q.p,centre),q.axis,slim?q.r*q.slim:q.r,q.h,q.s,q.code);
                    map.seal();
                    map.moments.swap(sums);
                };
                for(int i=0;i<count;i++){
                    beams[i].home->birch=birch;
                    cast(*beams[i].map,false);
                    if(birch)cast(*beams[i].slim,true);
                }
            }
        }catch(...){
            for(int i=0;i<2;i++)if(mine[i]){
                kept[i]->first.filled=kept[i]->second.filled=false;kept[i]->birch=false;
                CrownKeep::settle(kept[i],false);
            }
            throw;
        }
        for(int i=0;i<2;i++)if(mine[i])CrownKeep::settle(kept[i],true);
    }
#else
    ;
#endif
    template<class Crosses> void neighbours(const double* origin,Vec middle,float receiving,Crosses&& crosses){
        constexpr float extent=48.f;
        const double d=std::sqrt(origin[0]*origin[0]+origin[1]*origin[1]+origin[2]*origin[2]);
        const int count=int(extent/TreeRange::cell)+2;
        const double factor=planets[0][0]*1.e6/(d*TreeRange::cell);
        auto tile=[](int t){return int(std::floor(t/double(TreeRange::side)));};
        unsigned faces=TreeRange::charts(origin,extent);
        for(;faces;faces&=faces-1){
            int axis=__builtin_ctz(faces);
            int i0=int(std::floor(origin[(axis+1)%3]*factor));
            int j0=int(std::floor(origin[(axis+2)%3]*factor));
            int sign=origin[axis]<0?-1:1;
            for(int y=tile(j0-count);y<=tile(j0+count);++y)
            for(int x=tile(i0-count);x<=tile(i0+count);++x){
                auto source=TreeRange::local(axis,sign,x,y,sun);
                for(size_t k=0;k<source->trees.size();k++){
                    const auto& seed=source->positions[k];
                    const Vec v{float(seed.at[0]-origin[0]),float(seed.at[1]-origin[1]),float(seed.at[2]-origin[2])};
                    float r2=dot3(v,v);
                    if(r2<.0025f||r2>=extent*extent||!TreeRange::owns(seed.at,axis))continue;
                    const auto& q=source->trees[k];
                    if(!crosses(diff(step(v,q.up,q.height*.624f),middle),receiving+q.height*.8f+q.spread+.5f))continue;
                    stress=q.aridity;      // a shadow donor only supplies static branch geometry
                    leafFamily=q.family;
                    const auto parts=stillTree(seed.at,q.up,q.height,q.girth,q.pine?.11f:q.fan?.96f:.437f,
                                               q.amount,Dice{q.branchKey},q.form,q.spread,q.bow());
                    const float taper=smooth1((extent-std::sqrt(r2))*.25f);
                    for(auto bud:*parts){
                        bud.p=add(bud.p,v);bud.s*=taper;
                        collector.sources.push_back(bud);
                    }
                }
            }
        }
    }
    // The test for a site depends on its planet coordinates, never the
    // current observer. Store both negative and positive results using
    // explicit keys. Hash collisions may evict but cannot alias records.
    struct Address {
        int x{},y{},z{},season{-1};
        bool matches(const int* p,int kind)const{
            return x==p[0]&&y==p[1]&&z==p[2]&&kind==season;
        }
    };
    // The local clearance is insufficient for culling a steep approach.
    // Ask the immutable tree tiles whether a trunk can still be resolved.
    bool nearbyTree(const Camera& c,const Frame& frame)const{
        if(frame.clearance<=283.f)return true;
        auto shell=TreeRange::inhabited(frame,185.);
        if(frame.altitude>shell.top+185.f||frame.altitude<shell.bottom-185.f)return false;
        if(!shell.planted&&(DeepFloor::absent(frame)||
           std::abs(biosphere::latitude(frame.up))>biosphere::active.treeEnd+.001f))return false;
        const double eye[3]={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
        const int ax=std::abs(eye[0])>std::abs(eye[1])?(std::abs(eye[0])>std::abs(eye[2])?0:2):
                     (std::abs(eye[1])>std::abs(eye[2])?1:2);
        const double scale=1.e7/std::sqrt(eye[0]*eye[0]+eye[1]*eye[1]+eye[2]*eye[2]);
        const int i0=int(std::floor(eye[(ax+1)%3]*scale/TreeRange::width));
        const int j0=int(std::floor(eye[(ax+2)%3]*scale/TreeRange::width));
        for(int j=j0-2;j<=j0+2;j++)for(int i=i0-2;i<=i0+2;i++){
            auto tile=TreeRange::local(ax,eye[ax]<0?-1:1,i,j,sun);
            Vec origin{float(tile->anchor[0]-eye[0]),float(tile->anchor[1]-eye[1]),float(tile->anchor[2]-eye[2])};
            Vec to=add(origin,tile->center);
            float limit=185.f+tile->bound;
            if(dot3(to,to)>limit*limit)continue;
            for(const auto& q:tile->trees){
                Vec base=add(origin,q.base);
                if(dot3(base,base)<185.f*185.f)return true;
            }
        }
        return false;
    }
    // Three representations share one population. Project a precise
    // geodetic root into the eye plane only after accepting the tile.
    // The row spans preserve the global j,i,k ordering used by optical
    // mass and depth. Pilots never construct their own copies of
    // occupancy, elevation, species, vigor or branch identity.
    struct Pick {std::shared_ptr<const TreeRange::Tile> tile;int at;Vec base;float dist,weight;};
    std::vector<Pick> picks;
    // The list follows from the camera and the stands alone. While both
    // stay, a new time only bends the trees that are on it.
    struct PickedTile {int axis,sign,x,y;std::shared_ptr<const TreeRange::Tile> tile;};
    std::vector<PickedTile> pickedFrom;
    void groves(const Camera& c,const Frame& frame){
        constexpr double range=184.;
        const double eye[3]={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
        const double d=std::sqrt(eye[0]*eye[0]+eye[1]*eye[1]+eye[2]*eye[2]);
        auto shell=TreeRange::inhabited(frame,range);
        if(frame.altitude>shell.top+185.f||frame.altitude<shell.bottom-185.f)return;
        if(!shell.planted&&(std::abs(biosphere::latitude(frame.up))>biosphere::active.treeEnd+.0001f||
           DeepFloor::absent(frame)||TreeRange::unseeded(frame,range)))return;
        unsigned faces=TreeRange::charts(eye,range);
        const bool shared=(faces&(faces-1))!=0;
        if(crew)nearTiles(eye,d,faces);
        bool chosen=picking.rests(*this,c);
        if(chosen)for(const auto& q:pickedFrom)
            if(TreeRange::local(q.axis,q.sign,q.x,q.y,sun)!=q.tile){chosen=false;break;}
        if(!chosen){
            picking.index=-1;
            picks.clear();pickedFrom.clear();
            for(;faces;faces&=faces-1)groveChart(c,eye,d,__builtin_ctz(faces),shared);
            picking.set(*this,c);
        }
        // A slice grows its own stretch of the list. Near trees weigh more.
        float total=0.f,at=0.f;
        for(const auto& q:picks)total+=q.weight;
        for(const auto& pick:picks){
            const int owner=std::min(treeSlices-1,int((at+.5f*pick.weight)*treeSlices/total));
            at+=pick.weight;
            if(slice>=0&&owner!=slice)continue;
            const auto& buf=*pick.tile;
            const auto& root=buf.positions[pick.at];
            const auto& q=buf.trees[pick.at];
            const Vec base=pick.base;const float dist=pick.dist;
            stress=buf.stress(q,crownSeason);
            leafFamily=q.family;
            float show=TreeRange::detail(c,dist,q.height);
            growTree(base,q.up,q.height,q.girth,q.pine?.11f:q.fan?.96f:.437f,
                     q.amount,show,dist,Dice{q.branchKey},q.form,q.aridity,dist*footLens(c)<38.f?&buf.collar(pick.at):nullptr,
                     q.spread,q.bow(),root.at);
            leafFamily=0;
            if(q.bowed<=0.f)fallen(base,q.terrainNormal,q.height,q.girth,dist,q.branchKey,q.form,birch::on()&&birch::is(q.family));
        }
    }
    // All parts read the same stands round the eye, in the same order. Make
    // them side by side instead of one after another with everybody waiting.
    void nearTiles(const double* eye,double d,unsigned faces){
        struct Place {int axis,sign,x,y;};
        std::vector<Place> all;
        const double R=planets[0][0]*1.e6;
        constexpr int count=int(184./TreeRange::cell)+2;
        auto tile=[](int i){return int(std::floor(i/double(TreeRange::side)));};
        for(;faces;faces&=faces-1){
            const int axis=__builtin_ctz(faces),a=(axis+1)%3,b=(axis+2)%3;
            const int i0=int(std::floor(eye[a]*R/(d*TreeRange::cell))),j0=int(std::floor(eye[b]*R/(d*TreeRange::cell)));
            for(int y=tile(j0-count);y<=tile(j0+count);y++)for(int x=tile(i0-count);x<=tile(i0+count);x++)
                if(!TreeRange::local(axis,eye[axis]<0?-1:1,x,y,sun,false))all.push_back({axis,eye[axis]<0?-1:1,x,y});
        }
        const size_t n=all.size();
        crew->once(n,[all=std::move(all),light=sun](size_t i){
            const auto& q=all[i];TreeRange::local(q.axis,q.sign,q.x,q.y,light);
        });
    }
    void groveChart(const Camera& c,const double* eye,double d,int axis,bool shared){
        constexpr double cell=TreeRange::cell,range=184.;
        const double R=planets[0][0]*1.e6;
        int a=(axis+1)%3,b=(axis+2)%3;
        constexpr int count=int(range/cell)+2;
        const int i0=int(std::floor(eye[a]*R/(d*cell)));
        const int j0=int(std::floor(eye[b]*R/(d*cell)));
        constexpr int width=TreeRange::side;
        constexpr int maxTiles=2*count/width+2;
        static_assert(width%partsPerView==0);
        auto tile=[](int i){return int(std::floor(i/double(width)));};
        const int lo=tile(i0-count),hi=tile(i0+count);
        for(int ty=tile(j0-count);ty<=tile(j0+count);ty++){
            std::shared_ptr<const TreeRange::Tile> block[maxTiles];
            for(int tx=lo;tx<=hi;tx++){
                block[tx-lo]=TreeRange::local(axis,eye[axis]<0?-1:1,tx,ty,sun);
                pickedFrom.push_back({axis,eye[axis]<0?-1:1,tx,ty,block[tx-lo]});
            }
            int first=std::max(0,j0-count-ty*width);
            int last=std::min(width,j0+count+1-ty*width);
            for(int v=first;v<last;v++)for(int tx=lo;tx<=hi;tx++){
                const auto& buf=*block[tx-lo];
                for(int l=buf.row[v];l<buf.row[v+1];l++){
                    const auto& root=buf.positions[l];
                    if(shared&&!TreeRange::owns(root.at,axis))continue;
                    if((root.x&(shards-1))!=shard)continue;
                    const int index=tx*width+root.x;
                    if(index<i0-count||index>i0+count)continue;
                    Vec base=TreeRange::relativeRoot(root.at,eye);
                    float dist=std::sqrt(dot3(base,base));
                    if(dist>=range)continue;
                    float z=dot3(base,c.forward),x=dot3(base,c.right);
                    if(z<-66.f||std::abs(x)>z*c.tanHalf*float(c.w)/c.h+99.f)continue;
                    const auto& q=buf.trees[l];
                    if(dist>=127.f&&outside(base,3.f*q.height+2.f))continue;
                    const float near=smooth1((62.f-dist)*(1.f/44.f));
                    picks.push_back({block[tx-lo],l,base,dist,(dist<127.f?1.f:.35f)+(outside(base,3.f*q.height+2.f)?.8f:5.f)*near});
                }
            }
        }
    }
    // A worker prepares many clipped views of the same moving region.
    // Reuse planet-fixed shell columns across camera steps. Each camera
    // shard writes only its own rows during init(). Cold and hot traversals
    // preserve the same j, i, k order for overlapping blades and shadows.

    // The camera may be still while the wind, rain and water evolve.
    // Reuse only immutable source geometry, with exact camera and clip keys.
    // Rebuild every frame while a pilot is moving.
    struct FixedView {
        Camera eye{};
        GardenBand clip{};
        int index=-1,parts=0;
        bool same(const Garden& g,const Camera& c){
            // Projected stone shadows and blade selection depend on the sun.
            if(!ephemeris::enabled())eye.time=c.time;
            return index==g.shard&&parts==g.shards&&clip.same(g.band)&&sameView(eye,c);
        }
        // The same rays from the same place, at any time. Which roots can be
        // seen follows from these alone. Wind and light are applied anew.
        bool rests(const Garden& g,const Camera& c)const{
            const auto from=eye.motion(),to=c.motion();
            return index==g.shard&&parts==g.shards&&clip.same(g.band)&&eye.nearBody==c.nearBody&&
                   from.x==to.x&&from.y==to.y&&from.z==to.z&&
                   eye.w==c.w&&eye.h==c.h&&eye.tanHalf==c.tanHalf&&
                   !std::memcmp(&eye.forward,&c.forward,sizeof(Vec)*3)&&
                   !std::memcmp(eye.nearEye,c.nearEye,sizeof(eye.nearEye));
        }
        void set(const Garden& g,const Camera& c){
            index=g.shard;parts=g.shards;clip=g.band;eye=c;
        }
    };
    // The high-altitude herb budget supplies the pigments of individual
    // grasses. Preserve its four mass fractions through static seed reuse.
    struct Pasture {
        uint8_t grass,tundra,scrub,sedges;
        static Pasture sample(const ecology::Pools<double>& p){
            auto byte=[](double n){return uint8_t(std::clamp(n,0.,1.)*255.+.5);};
            return {byte(p.grass),byte(p.tundra),byte(p.scrub),byte(p.sedges)};
        }
        float weight()const{return grass+tundra+scrub+sedges;}
        Vec straw(Vec local,float moisture,float age)const{
            return community::straw(local,moisture,age,float(grass),float(tundra),
                                    float(scrub),float(sedges));
        }
    };
    struct Root {
        double height{};
        Vec up{},slope{};
        float zone{-1},marsh{},patchiness{},aridity{};
        float snowShare{};
        // Rapid discharge and beach elevations belong to the wet
        // roots and layers 0–2. Dry layers 3–5 carry a pasture instead.
        union {float shore{};Pasture pasture;};
        uint32_t pigment{};
        // Dunes leave seedbed() before the woodland census. Use the
        // same slot for the two disjoint reserves, preserving the root
        // cache layout and the full precision of the dune population.
        float herbReserve{};  // positive in drift sand, negative in woodland
        float psammo()const{return std::max(0.f,herbReserve);}
        float understory()const{return std::max(0.f,-herbReserve);}
        // The local tree allocation supports shade grasses even where
        // the regional pasture is empty. Competing roots share the area.
        // Called for the dry pasture layers, where the union holds Pasture.
        float pastureShare()const{
            const float reserve=pasture.grass+pasture.sedges+.37f*pasture.tundra;
            return smooth1(reserve*(1.f/78.f));
        }
        // Seedbed already drew from the woodland census. Conditional on
        // a live root, leaf margins follow the moisture, vigour and grade
        // of this bed. Keep the unconditioned share for the root spacing.
        float margins(float mat)const{
            if(!(mat>0.f&&understory()>0.f))return mat;
            const float reserve=std::max(understory(),pastureShare());
            const float wood=understory()/reserve;
            return mat+wood*(std::min(1.f,mat/reserve)-mat);
        }
        float sward()const{
            const float moisture=1.f-aridity+.42f*marsh+.26f*patchiness;
            const float occupied=std::max(understory(),pastureShare());
            // The habitat, wood allocation and competition selected this
            // parent before placing it. Scale its daughters with moisture
            // and vigour once, including sparse understory at the margin.
            const float shelter=limit(understory()*(1.f/cover::runnerCover));
            // Dryness shows in height and colour, hardly in the number.
            const float water=.75f+.25f*smooth1((moisture+.16f*shelter-.10f)*1.70f);
            const float live=smooth1(zone*6.f);
            const float carpet=occupied*(1.f+(1.f-occupied)*water);
            // One factor sets the number of tufts and blades, their width and
            // the reach of the runners. A product of three shares left it near
            // a third in dry wood. Ground that is planted at all is closed.
            const float open=1.f-smooth1(understory()*3.f);
            const float closed=.92f*smooth1((occupied-.05f)*6.f)*smooth1(zone*20.f)*
                (1.f-open*smooth1((aridity-.86f)*7.f));
            return std::max(carpet*water*live,closed)*(1.f-smooth1((dot3(slope,slope)-.17f)*1.21f));
        }
    };
    #include "river-plume.hpp"
    #include "salt-spray.hpp"
    struct Seeded {
        double dir[3];
        int i,k;
        Dice dice;
        bool seeded;
        uint8_t space=0;
        uint16_t footing=0;
        Root site;
    };
    struct Stock;
    struct Ribbon {
        int start{},row{},key{-1};
        std::vector<Seeded> plants;
        // A strip spans eight seeded columns. Only a dry shoot
        // carrying a closed organ needs a second soil measurement.
        std::vector<Caudex::Bed> beds;
        // A strip has eight columns of at most five seeds. Some
        // meet a hard edge. Reuse these surveys across views.
        std::vector<Verge> fences;
        // What the place alone decides about each plant of the strip.
        // Views at rest hold on to it after the strip has moved on.
        std::shared_ptr<Stock[]> stocks;
    };
    std::vector<Ribbon> strips[6];
    // The ground belongs to the world, not to one view or one region of
    // it. Views borrow a set of surveyed strips while they sow and hand it
    // back at the end. Any number may sow at once: each takes the free set
    // surveyed nearest to its eye, the same region first, or starts empty.
    struct GroundBank {
        struct Set {double eye[3]{};GardenBand band{};std::vector<Ribbon> strips[6];};
        // Up to this many idle sets stay for each part of the seed grid.
        static constexpr size_t idle=8;
        std::mutex guard;
        std::vector<std::unique_ptr<Set>> free;     // the oldest first
        static GroundBank& of(int part){static GroundBank banks[partsPerView];return banks[part];}
        std::unique_ptr<Set> take(const double* eye,const GardenBand& band){
            std::lock_guard<std::mutex> lock(guard);
            size_t best=free.size();
            double least=60.*60.;                    // farther away nothing would be of use
            for(size_t i=0;i<free.size();i++){
                double gap=free[i]->band.same(band)?0.:.01;
                for(int k=0;k<3;k++){const double q=free[i]->eye[k]-eye[k];gap+=q*q;}
                if(gap<=least){least=gap;best=i;}
            }
            if(best==free.size())return nullptr;
            auto set=std::move(free[best]);
            free.erase(free.begin()+best);
            return set;
        }
        void give(std::unique_ptr<Set> set){
            std::unique_ptr<Set> old;                // its memory goes back outside the lock
            std::lock_guard<std::mutex> lock(guard);
            if(free.size()>=idle){old=std::move(free.front());free.erase(free.begin());}
            free.push_back(std::move(set));
        }
    };
    struct GroundLoan {
        Garden& garden;
        GroundBank* bank;
        std::unique_ptr<GroundBank::Set> set;
        GroundLoan(Garden& g,const Camera& c,bool wanted=true):garden(g),
            bank(wanted&&g.body==0&&g.shards==partsPerView&&g.shard>=0&&g.shard<partsPerView?&GroundBank::of(g.shard):nullptr){
            if(!bank)return;
            const double eye[3]={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
            set=bank->take(eye,g.band);
            if(!set)set=std::make_unique<GroundBank::Set>();
            for(int k=0;k<3;k++)set->eye[k]=eye[k];
            set->band=g.band;
            trade();
        }
        void trade(){for(int i=0;i<6;i++)set->strips[i].swap(garden.strips[i]);}
        ~GroundLoan(){
            if(!bank)return;
            trade();
            bank->give(std::move(set));
        }
        GroundLoan(const GroundLoan&)=delete;
        GroundLoan& operator=(const GroundLoan&)=delete;
    };
    // A fallen blade can rest directly on a block. All living
    // tillers, including the small shoots interleaved with litter,
    // require a covering of soil. The sixth draw after establishment
    // is the species choice in litter(), before wind or projection.
    static constexpr float windfall=.188f;
    static bool fallen(Dice d){
        for(int i=0;i<5;++i)d();
        return d()<windfall;
    }
    // Shared by wild ground, built soil and curbs. The substrate controls
    // moisture, aspect and available root volume. The same perennial
    // reserve, cohort age and competition apply wherever plants survive.
    static float perennial(float habitat,float dry,int layer){
        float carry=layer>=4?.37f*smooth1((.951f-dry)*3.94f):0.f;
        habitat*=1.f-(layer==5?.921f:layer==4?.917f:.731f)*(1.f-carry)*dry;
        return habitat;
    }
    static bool cohort(Root& r,int layer,float survival,float population,float& zone,
                       float edge,float reservoir,float family){
        auto stand=turf::colony(reservoir,family,zone,[](float x){return smooth1(x);});
        float water=stand.water,bank=stand.bank;
        if(layer==5){
#ifdef PERI_PLANT_MEADOW
            // Offset gains and losses at the grassy margin. Do
            // not thin an established bed at a clamped ceiling.
            float reserve=std::min(population,1.f-population);
            population+=reserve*(1.417f*bank-.688f);
#else
            population=std::min(1.f,population*(.312f+1.417f*bank));
#endif
            if(survival>=population)return false;
            float age=smooth1(.836f*bank+.211f*water+.427f*(.5f-survival/population));
            zone=std::clamp(.758f*zone+.519f*age-.13f,0.f,1.f);
            r.patchiness=age-.5f;
        }else{
            // Upright daughter tillers and fallen sheaths belong
            // to the same patch as the mother plant. A dry hollow
            // collects litter, a flushed margin keeps living tissue.
            float age=stand.age;
            float kin=layer==4?.762f:.427f;
            r.patchiness=std::clamp(edge+kin*(age-.724f-edge),-.5f,.5f);
        }
        return true;
    }
    static void seedbed(Root& r,const double *dir,int layer,float survival,Dice clump={0}) {
        // Land herbs never establish above their mapped population
        // at maximum exposure. Reserve the exact maxima of the four
        // shore exceptions. Layers 4 and 5 can carry rapids instead.
        const float settled=layer>=3?float(civ::growth().settled(dir)):0.f;
        if(unsigned(layer)<4u){
            constexpr float tide[4]={.114f,.851f,.814f,.047f};
            const float roof=layer!=3?1.f:30.f;  // the slopes of community::coastal and fed
            if(survival>.93f*settled&&survival>roof*tide[layer]+.00001f&&survival>roof*cover::herbs(dir,1.f,nullptr,layer==3)+.00001f)return;
        }
        Frame site;
        site.atSite(0,dir[0],dir[1],dir[2]);
        const bool drift=site.desert.q&&site.desert.rise>.02f&&site.riverWet<.15f&&site.riverCover<.5f;
        if(drift&&layer!=5)return;
        // The desert map takes plants away by its dryness alone, four in five on a dry coast that the
        // plant map shows green. Kept turf takes grass back below, see community::standing().
        const uint32_t grain=uint32_t(int64_t(dir[0]*4.e9))*501125321u+uint32_t(int64_t(dir[1]*4.e9))*1136930381u+uint32_t(int64_t(dir[2]*4.e9));
        const float barren=!drift&&site.desert.q?std::max(site.desert.over,float(dunes::barren(dir[0],dir[1],dir[2]))*(1.f-landplants::inside(dir))):0.f,lot=1.f-dunes::chance(grain);
        const bool withered=lot>community::standing(barren,0.f);
        if((withered&&layer<3)||std::max(landsheet::openSand(site.landSheet),stones::paved(site.landSheet,dir))>lot)return;
        const float marsh=site.riverCover*smooth1((4.8f-site.riverMargin)*.259f);
        const float bank=community::bank(float(site.riverCover),float(site.riverMargin));
        float shaded=0.f;if(withered&&layer>=3)cover::herbs(dir,1.f,&shaded,true);      // trees on this ground, see underwood()
        if(withered&&!(settled>0.f||bank>0.f||shaded>.046f||(warmcoast::on()&&site.scalarHeight*1.e6<7910.)))return;
        if((layer==4||(layer==5&&site.plunge>.23f))&&site.riverWet>.84f){
            Rapid::seed(r,site);
            if(layer==5)r.shore=-r.shore;
            return;
        }
        if(site.riverWet>.15f&&(site.riverMargin<-.32f||layer==0||layer>=3))return;
        double elevation=site.scalarHeight*1.e6;
        if(elevation<planets[0][2]+.16)return;
        if(volcano::closed(0,planets[0][0]*1.e6,dir)||civ::growth().occupied(dir,planets[0][0]*1.e6+elevation,layer==5?.45:layer==2?.35:layer==3?.2:layer==1?.15:.06,2.,layer>=3))return;
        if(drift){
            const dunes::Axis n{dir[0],dir[1],dir[2]};
            const auto plot=dunes::shelter(n,site.desert.rise);
            if(!(plot.cover>survival))return;
            const Vec tilt{float(plot.grade.x),float(plot.grade.y),float(plot.grade.z)};
            Vec support=alluvial::support(site,13);
            if(site.riverCover>0.f)support=add(scale(support,site.riverBedScale),site.riverSlope);
            Vec total=add(support,tilt);
            r.slope=step(total,site.up,-dot3(total,site.up));
            if(dot3(r.slope,r.slope)>.18f)return;
            r.zone=.3f*plot.water;
            r.patchiness=plot.water-.5f;
            r.aridity=1.f-.28f*plot.water;
            r.herbReserve=plot.reserve;
            r.height=elevation;
            r.up=site.up;
            r.pasture=Pasture{};
            return;
        }
        const bool regional=cover::active.heath();
        ecology::Pools<double> guilds{};
        float zone=std::max(.93f*marsh,biomassAt(site,(regional||biosphere::seasonal())?&guilds:nullptr));
        // Use the physical grade after uplift and erosion. Establishment
        // follows the broad bed. The basal plates also track the two
        // local soil bands beneath them on an inclined surface.
        Vec ridge=alluvial::support(site,11);
        Vec slope=alluvial::support(site,13);
        if(site.riverCover>0){
            // The eroded bed may retain part of the parent derivative.
            // Match the anchorage used by the registered trees above.
            ridge=add(scale(ridge,site.riverBedScale),site.riverSlope);
            slope=add(scale(slope,site.riverBedScale),site.riverSlope);
        }
        ridge=step(ridge,site.up,-dot3(ridge,site.up));
        float cliff=smooth1((std::sqrt(dot3(ridge,ridge))-.38f)/.92f);
        const float high=landplants::alpine(dir,float(elevation));
        float habitat=(1.f-.63f*cliff)*(1.f-site.sanded)*community::unsalted(float(elevation-7790.-site.riverCarved),float(site.riverCover))*
            high*smooth1((.942f-std::abs(biosphere::latitude(site.up)))/.138f);
        const float drySeason=biosphere::seasonal()?float(ecology::drought(guilds)):climate::annual().drought(site.up);
        r.aridity=drySeason*waterStress(site,marsh);
        float dry=r.aridity;
        // Perennial stands hold dry culms after seed set. A proportion
        // survives the current dry spell but not a true desert. Succession
        // cannot create shoots outside the archived population.
        const float place=(1.f-.63f*cliff)*high*
            smooth1((.942f-std::abs(biosphere::latitude(site.up)))/.138f);      // height above the sea: see salt below
        habitat=perennial(habitat,dry,layer);
        float woodland=0.f;
        float census=cover::herbs(dir,std::min(1.f,.36f+.81f*zone),&woodland,layer>=3);
        float population=habitat*census;
        // A short runner can take an empty neighbouring position on
        // moist soil. Zero cover, bare clasts and open sand stay bare.
        if(layer==3&&elevation>=7795.67){
            const float growth=smooth1((.96f-dry)*1.41f)*smooth1(zone*2.44f);
            population+=population*(1.f-population)*growth*1.16f;
            population=std::min(1.f,population);
        }
        // Dryness never thins the grass of ground that the plant map feeds.
        // So it does near the sea. This rule ended 5.67 m above the water, the
        // paint of the ground does not: below that line green stood without grass.
        // Salt keeps the lowest metre bare. On a warm coast turf and open sand
        // lie in patches: the same functions of the place paint the ground in
        // terrain.hpp and the sand in turf.hpp. A patch of turf is a whole sward.
        const float above=float(elevation-7790.-site.riverCarved),warmth=float(biosphere::latitude(site.up));      // of the land that a stream cut into: its banks are fresh
        float isle[3];
        const bool island=above<120.f&&biosphere::islandLife&&biosphere::islandLife(dir[0],dir[1],dir[2],isle);
        const bool palms=island&&!biosphere::islandCool;
        const float river=float(site.riverCover);
        const bool warm=above<120.f&&warmcoast::on();
        const float damp=warm?community::damp(warmth*warmth,above,river):0.f;
        const float sandy=warm&&!island?(1.f-site.coast)*community::sandy(warmth*warmth,above,river):0.f;
        const float beach=damp*smooth1((5.67f-above)*.5f),strand=island?beach:0.f;      // an island of the deep sea has its own beach
        const float green=sandy>0.f?community::turfed(sandy,community::lump(site.crust.xyz)):1.f;
        const float salt=island?smooth1((above-.9f)*.55f)*smooth1((above-.16f)*.31f):
            community::unsalted(above,river)*(1.f-site.sanded);
        float fed=layer>=3&&salt>0.f?place*salt*
            community::fed(census*(1.f-.70f*strand),float(guilds.tree()),dry*(1.f-.25f*(island?0.f:damp))):0.f;
        // The turf closes. Straw stands between the green blades, it is not half of them.
        const float lush=!island&&warm?(1.f-landplants::inside(dir))*place*salt*community::seaAir(warmth*warmth,above)*community::coastal(census)*(1.f-community::parched(drySeason)):0.f;
        if(layer>=3)fed=std::max(fed,lush);
        const float under=layer>=3?place*salt*community::underwood(std::max(woodland*(1.f/cover::runnerCover),float(guilds.tree())),drySeason):0.f;
        fed=std::max(fed,under);
        r.aridity*=1.f-.45f*under;      // shade keeps the dew
        if(!island)r.aridity*=1.f-damp*(.25f+.40f*std::max(fed,lush));      // damp air from the sea
        if(lush>0.f)r.aridity+=(std::min(r.aridity,.10f)-r.aridity)*smooth1(lush*1.25f);      // living turf, few blades are straw
        // Patches of turf add grass. They never take a plant from the thinner
        // cover that stands on the whole coast.
        const float thinFed=layer>=3?place*salt*
            community::fed(census*(1.f-.70f*beach),float(guilds.tree()),dry):0.f;
        float least=std::max(population,thinFed);
        population=std::max(population,fed);
        const float canyonHerbs=::peri::geo::canyonstrata::herbs(site,dir);
#ifdef PERI_PLANT_MEADOW
        // Every shoot belongs to the same persistent community as
        // its receiving bed. Dunes and tidal margins have their own
        // hydraulic test. Never reseed from weather or camera state.
        if(layer>=4&&census>0.f&&elevation>=7795.67){
            float grant=community::density(site.crust.xyz,elevation);
            float stand=community::standing(census,float(guilds.tree()),dry,grant);
            stand=regrowth::meadow(site,guilds,stand,census);
            population=std::max(habitat*stand,fed);
            least=std::max(habitat*stand,thinFed);
        }
#endif
        // Between the houses of a town the grass is kept: a whole sward wherever
        // the map plants anything, down to the salt of the beach. Fewer of the tall
        // tufts. unworn() and swardHeap() then say where feet go.
        const float soil=island?salt:community::watered(above,river,settled);
        // The paint of a town's ground asks the plant map itself, see forestFloor::townTurf(). The inventory behind census may
        // hold less there, most of all by the sea: take the larger, so that no green lies without its grass.
        const float planted=std::max(census,float(guilds.shrubs()+.34*guilds.tree()));
        const float lawn=settled>0.f&&soil>0.f?settled*place*soil*(palms?smooth1((above-2.7f)*.7f):1.f)*
            (layer==4?.62f:1.f)*community::lawn(planted,drySeason):0.f;
        const float mown=smooth1(lawn*(layer==4?2.f:1.25f));
        if(withered&&lot>community::standing(barren,std::max({green*smooth1(lush*1.25f),mown,bank,green*smooth1(under*1.25f)})))return;
        // 1 on soil, 0 where a third of the ground is bare rock: moss there is no turf, and what lies on the rock never roots.
        float soiled=1.f-smooth1(3.f*smooth1((site.layers[10].origin-.03f)*(1.f/.174f))*(1.f-site.riverCover));
        if(lawn>0.f){
            zone=std::max(zone,.34f*soiled*lawn);
            r.aridity=std::min(r.aridity,dry*(1.f-.45f*lawn));r.aridity+=(std::min(r.aridity,.10f)-r.aridity)*mown;
        }
        if(above<5.67f&&site.riverCover<.12f&&std::abs(biosphere::latitude(site.up))<.861f){
            float h=above;
            // Salty dunes support grasses. Bare platform rock and its
            // immediate splash zone have nowhere to bury these roots.
            const bool stony=site.layers[10].origin>.021f||site.layers[13].origin>.119f;
            if(stony&&!(fed>0.f||lawn>0.f))return;
            float drift=site.layers[11].origin+.481f*site.layers[9].origin;
            float seed=drift+.333f*site.layers[12].origin;
            float dune=smooth1((h-.463f)*2.141f)*smooth1((5.67f-h)*.41f);
            float mound=smooth1((seed+.031f)*2.976f);
            float shore=stony?0.f:dune*(1.f-.921f*cliff)*(.031f+.967f*mound);
            if(layer>=3){
                population*=1.f-.45f*strand*(1.f-mound);      // sand lies open between the patches
                least*=1.f-.45f*beach*(1.f-mound);
            }
            if(palms)shore*=.22f*smooth1((h-2.7f)*.7f);      // a coral beach is bare up to the first palms
            if(layer==0){
                float tide=smooth1((h-.23f)*4.69f)*smooth1((.873f-h)*2.71f);
                float wrack=tide*smooth1((.41f-seed)*2.13f)*.114f;
                if(survival<wrack){population=wrack;r.shore=-1.f;}
            }else if(layer==1||layer==2){
                float volume=shore*(layer==1?.851f:.814f)*(1.f-.80f*green*smooth1(lush*1.25f));      // salt grass is for the sand, few stand in the turf
                if(survival<volume){
                    population=volume;
                    r.shore=dune;
                    zone=.271f+.388f*mound+.141f*zone;
                    r.aridity=.216f*dry;
                }
            }else{
                float cover=shore*(layer==3?.047f:layer==4?.786f:.679f);
                if(survival<cover){population=std::max(population,cover);least=std::max(least,cover);zone=.243f+.489f*mound;}
            }
        }
        if(layer>=3)population=std::max(population*green,least);
        population=std::max(population,lawn);      // no open sand between the houses: sand is for the beach
        if(const float steep=cover::crag(dir);steep>=0.f){
            const float heap=cover::bend(-.06f,.20f,site.layers[11].origin+.481f*site.layers[9].origin+.333f*site.layers[12].origin);
            population*=(1.f-cover::bend(.62f,.95f,steep))*(layer>=3?.08f+.92f*heap:1.f);
        }
        // The large exposed block has no soil column for rooted
        // blades. Sediment carried over it can bury the stone again.
        // A windfall can settle on a shallow rock shelf. When it
        // does, there is no living ground cover for the secondary
        // shoots, fungi or seed clusters at that site.
        if(site.layers[10].origin>.03f){
            float clast=smooth1((site.layers[10].origin-.03f)*(1.f/.174f));
            float exposed=clast*(1.f-site.riverCover);
            float bed=population*(1.f-exposed);
            if(layer==3&&fallen(clump)){
                if(exposed>=1.f||survival>bed){
                    Vec grade=step(slope,site.up,-dot3(slope,site.up));
                    if(dot3(grade,grade)>.36f)return;
                    zone=0.f;soiled=0.f;
                }
            }else{
                if(exposed>=1.f)return;
                population=bed;
            }
        }
        // Tussocks compete across neighbouring roots. Runoff collects
        // in hollows, fine litter catches at the edge of a dry patch
        // and exposed humps drain first. Sample rhizome-scale variation
        // in the fixed terrain chart before accepting this root.
#ifdef PERI_PLANT_MEADOW
        if(layer==3){
            // Fallen litter remains a separate, reservoir-limited
            // population even where no standing tissue survives.
            float grant=community::density(site.crust.xyz,elevation);
            population*=.391f+.609f*std::max({grant,fed,lawn});
        }
#elif defined(PERI_PLANT_SWATH)
        if(layer>=3){
            float room=community::density(site.up,float(elevation));
            // Litter still lodges in the lee of bare gaps. The standing
            // vegetation follows the local grant directly.
            float patch=layer==3?.391f+.609f*room:room;
            population*=patch;
        }
#endif
        population*=canyonHerbs;
        if(layer>=3&&layer!=5&&settled<=0.f&&!(layer==3&&fallen(clump)))population*=community::roofed(std::max(woodland*(1.f/cover::runnerCover),float(guilds.tree())));
        if(layer>=3&&layer!=5&&survival>population)return;      // feet only thin the sward further: no need to ask for them
        if(layer>=3)population*=unworn(dir,planets[0][0]*1.e6+elevation);
        else if(layer>0)population*=1.f-.65f*lush;      // a few large plants in the turf, not one beside the other
        if(layer!=5&&survival>population)return;
        if(layer>=3){
            const auto& m=site.layers[10];
            int i=int(std::floor(m.phaseX)),j=int(std::floor(m.phaseY)),k=int(std::floor(m.phaseZ));
            uint32_t strain=uint32_t(m.salt)+0x19bda5b3u+
                uint32_t(i)*pitchX+uint32_t(j)*pitchY+uint32_t(k)*pitchZ;
            float family=float(scalar(0,strain,m.phaseX-i,m.phaseY-j,m.phaseZ-k).h);
            float reservoir=.551f+.761f*marsh-.164f*dry-.237f*cliff-.564f*site.layers[9].origin+
                            .17f*site.layers[11].origin;
            const float edge=site.layers[11].origin+.43f*site.layers[10].origin;
            if(!cohort(r,layer,survival,population,zone,edge,reservoir,family))return;
            zone=std::max(zone,soiled*std::max(.34f*std::max({lush,lawn,under}),layer==5?.18f*fed:0.f));      // a root of the turf lives: without vigour it had neither body nor heads
        }else r.patchiness=site.layers[11].origin+.43f*site.layers[10].origin;
        r.zone=zone;r.marsh=marsh;r.height=elevation;r.aridity=landplants::asleep(site.up,r.aridity,drySeason);
        if(stoneOver(dir)){r.zone=-1.f;return;}
        r.up=site.up;
        if(settled>0.f)r.height+=civ::growth().lifted(dir,planets[0][0]*1.e6+elevation);      // on the level earth round a tree, not under it
        // Cache only the anchored habitat. The date belongs to shoot().
        if(cover::active.roots){
            const auto bed=snow::deposit(site);
            float frost=0.f;
            if(bed.known<1.f&&ecology::temperature(F(biosphere::latitude(site.up)),F(above)).v[0]<4.f)
                frost=snow::at(site,slope,ridge,elevation-7790.);
            // A thin deposit covers the soil before it buries the
            // taller plants. Bare gaps and the exposed tips both count.
            r.snowShare=bed.blend(frost,bed.cover*(1.f-snowExposure(bed.depth,layer)));
        }
        const float coast=smooth1(lush*1.25f),verdant=std::max(coast,mown);      // turf of a warm coast: green and a little blue, not the red of dry scrub
        if((regional||verdant>0.f)&&r.shore==0.f){
            r.pigment=regional?heath::pack(guilds,biosphere::latitude(site.up)):0u;
            if(std::max(verdant,bank)>0.f){
                auto tint=heath::unpack(r.pigment);
                tint.red*=1.f-bank*community::scrubRed(guilds,warmth*warmth);      // water in the ground wins over dry scrub
                tint.red+=(std::min(tint.red,.10f)-tint.red)*verdant;tint.wax+=(.15f-tint.wax)*coast;
                r.pigment=uint32_t(tint.red*65535.f+.5f)|(uint32_t(tint.wax*65535.f+.5f)<<16);
            }
        }
        if(layer>=3){
            r.pasture=Pasture::sample(guilds);
            if(std::max(verdant,bank)>0.f){
                const float scrub=r.pasture.scrub*std::max(verdant,bank);
                r.pasture.scrub=uint8_t(r.pasture.scrub-scrub+.5f);
                r.pasture.grass=uint8_t(std::min(255.f,r.pasture.grass+.6f*scrub+.5f));
            }
            // Scrub and savanna have grass between their shrubs too. Without
            // this share the root stood, but its sward was a single thin tuft.
            const float lack=std::max(44.f*std::max(fed,lawn)*(1.f-smooth1(woodland*3.f)),60.f*std::max(lush,.92f*mown))-
                (r.pasture.grass+r.pasture.sedges+.37f*r.pasture.tundra);
            if(lack>0.f)r.pasture.grass=uint8_t(std::min(255.f,r.pasture.grass+lack+.5f));
            r.herbReserve=-woodland;
        }else if(layer>0)r.herbReserve=-verdant;      // the large plants' share of kept turf, see study()
        r.slope=step(slope,site.up,-dot3(site.up,slope));
        if(site.riverCover>.08f&&dot3(r.slope,r.slope)>1.45f)r.zone=-1.f;
        if((layer==1||layer==2)&&r.shore==0.f&&r.zone>=0.f&&
            Colony::enabled()&&alluvial::mappedSupport(site)&&site.riverCover<1.f){
            // A woody heel spans a patch of soil. The bank fixes its
            // grade, but gravel under one side has limited leverage.
            // Filter each short stratum by its wavelength at the
            // rooting radius. Restore the rock grade first, since
            // support() suppresses that term for recruitment.
            float radius=layer==1?.20f:.44f;
            Vec pickup{};
            for(int k=10;k<=12;k++){
                float q=radius*float(6.28318530718/wavelength[k]);
                float previous=k==10?smooth1(site.layers[k].origin/.68f):1.f;
                pickup=step(pickup,site.layers[k].gradient,1.f/(1.f+q*q)-previous);
            }
            Vec bank=step(r.slope,pickup,1.f-site.riverCover);
            r.slope=step(bank,site.up,-dot3(bank,site.up));
        }
        // The bank owns survival and the visible water datum. A
        // sedge in the still 32 cm emergence strip anchors on the
        // pressure bed. A deeper inlet does not supply that shelf.
        if(r.zone>=0.f&&(layer==1||layer==2)&&site.lakeStage>0.f&&
           site.riverWet>.15f&&site.bedOffset<0.f&&site.bedOffset>=-.32f&&
           std::abs(site.riverMargin-site.bedOffset)<=.0015f&&
           std::abs(elevation-(7790.+double(site.lakeStage)))<.0015){
            const double bed=elevation+double(site.bedOffset);
            if(civ::growth().occupied(dir,planets[0][0]*1.e6+bed,layer==2?.35:.15,2.)){
                r.zone=-1.f;
                return;
            }
            r.height=bed;
        }
        // Mapped plate, bank pressure and the cliff test decide survival.
        // Match only the basal tangent of the accepted ground cover.
        if(r.zone>=0.f&&layer>=3){
            Vec bed=alluvial::mantleSlope(site,slope);
            r.slope=step(bed,site.up,-dot3(site.up,bed));
        }
        return;
    }
    #include "seedbed-sites.hpp"
    // What the ground is at one exact point of the home planet. No light,
    // wind or time enters, so a point is read once and every later picture
    // takes the same bits. The key is the whole address, never a hash.
    template<class Read,class Make> static Read surveyed(double x,double y,double z,Make&& make){
        struct Slot {double x=1.e300,y=0.,z=0.;Read read{};};
        struct Page {std::mutex guard;std::unique_ptr<Slot[]> slots;};
        static Page pages[512];
        auto bits=[](double v){uint64_t q;std::memcpy(&q,&v,sizeof q);return q;};
        uint64_t h=bits(x)*0x9e3779b97f4a7c15ull^bits(y)*0xc2b2ae3d27d4eb4full^bits(z)*0x165667b19e3779f9ull;
        h^=h>>29;h*=0xbf58476d1ce4e5b9ull;h^=h>>32;
        auto& page=pages[h&511u];
        const size_t at=2*size_t((h>>9)&31u);
        auto known=[&](Read& out){
            for(size_t k=at;k<at+2;++k){
                const auto& q=page.slots[k];
                if(q.x==x&&q.y==y&&q.z==z){out=q.read;return true;}
            }
            return false;
        };
        Read out{};
        {
            std::lock_guard<std::mutex> hold(page.guard);
            if(!page.slots)page.slots=std::make_unique<Slot[]>(64);
            if(known(out))return out;
        }
        const Read made=make();
        std::lock_guard<std::mutex> hold(page.guard);
        if(!known(out)){
            page.slots[at+1]=page.slots[at];
            auto& q=page.slots[at];
            q.x=x;q.y=y;q.z=z;q.read=made;
        }
        return made;
    }
    struct StoneSeat {float river=0.f,wet=0.f,clearance=0.f,column=0.f;Vec slope{},course{};};
    struct LeafSeat {double radius=0.;Vec bed{};bool sound=false;};
    struct FlakeSeat {double head=0.;float wet=0.f;uint32_t rind=0;bool dry=false;};
    #include "understory.hpp"
    #include "foragers.hpp"
    #include "sails.hpp"
    // A sprig keeps its planet root and its procedural seed, never a
    // projected pose. Run the entire mechanics and lighting for each frame.
    struct Germ {
        Root site;
        uint32_t seed;
        Vec base;
        Dice dice;
        float dist,pad;
        unsigned fence=~0u;
        float share=1.f;      // cover-by-size.hpp
        mutable float heap=.5f;       // where the root stands between a gap (0) and a heap (1) of the sward
        double range;
        int layer;
        const Stock* stock=nullptr;      // kept with the strip of seeds
        mutable std::shared_ptr<const Mounds> mounds;      // layer 5
        // Where a wild root of the sward stands. shoot() asks for its heap
        // and mounds there, once it knows that the plant is needed.
        double dir[3]{},radius=0.;
        mutable bool laid=false;      // both are known: a kept plant is asked again in every picture
        unsigned foot=~0u; // Only wild roots carry a terrain contact for loose mineral grains.
        Germ()=default;
        Germ(const Root& root,uint32_t code,Vec origin,Dice sequence,float distance,
             float padding,double limit,int plant,unsigned soil=~0u,unsigned face=~0u)
            :site(root),seed(code),base(origin),dice(sequence),dist(distance),pad(padding),
             fence(face),range(limit),layer(plant),foot(soil){}
    };
    // Heaps and gaps of the sward, about a metre apart, fixed in the ground.
    // Short and tall tufts read the same field and so rise together.
    static float swardHeap(const double* dir,double radius){
        const float wild=wildHeap(dir,radius);      // in the gardens of a town too: grass there is as tall and as bright as outside
        const auto q=Footing::at(dir,radius);
        const float tuft=tufted(dir,radius,wild);
        if(!(q.way<4.f||q.wall<4.f))return wild+tuft*(.80f-.45f*wild);
        // Feet keep the sward short beside a way and at the foot of steps. It has
        // its own height again 2.6 m from them. In the lee of a wall that no way
        // passes nobody treads, and rain runs off the roof.
        const float mown=smooth1((2.6f-q.way)*.50f),trod=smooth1((1.5f-q.way)*.80f);
        const float lee=smooth1((.75f-q.wall)*2.2f)*smooth1((q.way-.8f)*1.1f);
        const float kept=wild*(1.f-.72f*mown)-.28f*mown-.38f*trod;      // at the very edge three to eight centimetres
        return std::max(-.45f,kept+std::max(lee,tuft*(1.f-.7f*trod))*(.80f+.55f*wild-kept));
    }
    // 1 close to a post, a lamp or the side of steps, 0 from a ragged half metre
    // on. Neither foot nor scythe gets there, so the grass stands tall and close.
    static float tufted(const double* dir,double radius,float wild){
        return smooth1((.34f+.22f*wild-civ::growth().stakeGap(dir,radius))*4.f);
    }
    // Metres from a root to the nearest way and to the nearest wall, 4 at most.
    // A way is a floor that ends near the soil. A floor on high posts is neither.
    struct Footing {
        float way=4.f,wall=4.f;
        static Footing at(const double* dir,double radius){
            Footing q;
            if(civ::growth().empty())return q;
            civ::growth().beside(dir,radius,4.,[&](civ::D3,float gap,float high,float low){
                if(low>1.2f)return;
                float& near=high<.9f?q.way:q.wall;
                near=std::min(near,std::max(0.f,gap));
            });
            return q;
        }
    };
    // Share of the sward that people leave standing. It thins out over a ragged
    // half metre beside a way and a little between a way and a wall, and leaves a
    // ragged ring of earth round the trunk of a town tree. What feet do
    // to it shows in its height. Only the tracks of the town's own map are bare.
    static float unworn(const double* dir,double radius){
        const auto& town=civ::growth();
        float left=1.f;
        if(!town.empty()&&town.near(dir,6.)){
            const auto q=Footing::at(dir,radius);
            const float edge=.30f+.45f*wildHeap(dir,radius*1.31);
            const float trod=smooth1((edge-q.way)/edge),sill=smooth1((1.7f-q.way)*.9f)*smooth1((1.7f-q.wall)*.9f);
            left=1.f-std::max(.45f*trod,.20f*sill);
            left+=(1.f-left)*.80f*tufted(dir,radius,wildHeap(dir,radius));
            left*=CivBeds::trodden(dir,radius);
        }
        if(openEarth::on()){
            const double p[3]={dir[0]*radius,dir[1]*radius,dir[2]*radius};
            double in,walk,x,z;
            if(openEarth::look(p,in,walk,x,z))
                left*=1.f-smooth1(float(in+.4)*.55f)*float(openEarth::trail(walk));
        }
        return left;
    }
    // Heaps of .83 m ride on slow waves a few metres long. forestFloor::heaps() has the same numbers.
    static float wildHeap(const double* dir,double radius){
        const float sum=.50f*heapGrid(dir,radius*(1./.83),0)+1.10f*heapGrid(dir,radius*(1./2.3),40503)-.30f;
        return smooth1((sum-.22f)*(1.f/.56f));
    }
    static float heapGrid(const double* dir,double radius,int shift){
        int cell[3];float part[3];
        for(int i=0;i<3;i++){
            const double p=dir[i]*radius,q=std::floor(p);
            cell[i]=int(q);part[i]=smooth1(float(p-q));
        }
        float sum=0.f;
        for(int k=0;k<8;k++){
            const uint32_t h=mixBits(uint32_t(cell[0]+shift+(k&1))*0x9e3779b1u^
                mixBits(uint32_t(cell[1]+(k>>1&1))*0x85ebca77u^mixBits(uint32_t(cell[2]+(k>>2))*0xc2b2ae3du)));
            float w=float(h>>8)*0x1p-24f;
            for(int i=0;i<3;i++)w*=(k>>i&1)?part[i]:1.f-part[i];
            sum+=w;
        }
        return sum;
    }
    std::vector<Verge> verges;
    static bool along(Verge& z,const double* dir,double radius,const Root& site,int layer,Dice dice){
        if(layer>=3){
            // A stool carries several independently rooted fans. Shorten
            // the common runner before choosing the buds. Its recorded
            // room also confines the optical crown after the blades merge.
            const float reach=layer==3?.94f:layer==4?2.89f:2.41f;
            z.zenith=site.up;
            civ::growth().beside(dir,radius,reach,[&](civ::D3 n,float gap,float high,float low){
                if(high<-.12f*reach||low>reach)return;
                float room=std::max(gap,low)-.009f;
                z.radius=std::min(z.radius,std::max(.012f,room));
            });
            return z.radius<reach;
        }
        float size=shootSize(dice,site.zone,site.aridity,layer);
        size*=plantHabit::stature(plantHabit::cold(site.up,site.height),layer);
        z.zenith=site.up;
        civ::growth().beside(dir,radius,layer==2?4.:double(size)*2.95+.08,[&](civ::D3 n,float gap,float high,float low){
            z.reserve({float(n.x),float(n.y),float(n.z)},gap,high,low,layer==2?3.7f:2.15f*size+.04f);
        });
        if(!z.count&&z.outer>=size&&z.radius>=size)return false;
        // Keep the independent selection draw in sprout unchanged.
        Dice select{mixBits(dice.h^0xa319d4e5u)};
        bool flags=layer==0&&!(site.aridity>.012f&&site.marsh<.24f&&select()<site.aridity*.161f);
        if(flags)z.radius=z.outer;else if(layer!=2)z.count=0;
        return z.count||z.radius<size;
    }
    // Small mineral grains occupy one of the near herb layers. Retain
    // the exact base of those few roots in the planet frame, separately
    // from the larger store of camera-relative foliage.
    std::vector<std::array<double,3>> litterRoots;
    // Layer three indexes the mineral grains. The three lowest
    // layers use their own root indices for dry growth on stone.
    std::vector<Caudex::Bed> cradles;
    // A tall shoot can stand outside the picture while its crown
    // remains in view. The bound used by outside() is 2.95 × size
    // plus .08 m. Round the two maximum inland sizes outwards.
    static constexpr float herbRadius(int layer){return layer==1?3.43f:5.74f;}
    static bool tipInPicture(const Camera& c,Vec base,float z,int layer){
        float r=herbRadius(layer);
        if(z < -r)return false;
        float y=c.tanHalf,x=y*float(c.w)/c.h;
        float a=std::abs(dot3(base,c.right))-z*x;
        float b=std::abs(dot3(base,c.up))-z*y;
        return (a<=0.f||a*a<=r*r*(1.f+x*x))&&(b<=0.f||b*b<=r*r*(1.f+y*y));
    }
    static float shootSize(Dice& dice,float zone,float stress,int layer){
        float micro=.95f+.24f*float(mixBits(dice.h^0xd30815u)>>8)*(1.f/16777216.f);
        float size=micro*(layer==0?.201f+.249f*dice():layer==1?.323f+.406f*dice():.661f+.786f*dice())*(.63f+.73f*zone);
        return std::min(size,layer==2?1.91f:1.127f)*(1.f-(layer>=3?.30f:.243f)*std::min(1.f,stress));
    }

    FixedView planting;
    FixedView picking;                   // of the list of near trees, see groves()
    std::vector<Germ> plants;
    std::vector<std::shared_ptr<Stock[]>> stocked;      // of these plants
    float lastStress;
    static bool herbAperture(){
        static const bool enabled=[](){
            const char* s="1";
            return s&&s[0]=='1'&&s[1]=='\0';
        }();
        return enabled;
    }
    float herbLight(Vec root,Vec normal,int layer,Colony::Habit habit,float size,float fade,
                   float strength,float range){
        struct Section { float span,shift,length,opacity; };
        struct Profile { float radius,depth,stem; Section light[7]; };
        // One soil profile per anatomical form and exposure tier. The
        // diffuse radial curve is the cosine-weighted upper hemisphere.
        // Each directional section preserves projected area, centroid
        // and transverse variance of shoots raised on the real terrain.
        static constexpr Profile atlas[17]={
            {1.2500000f, 0.3243272f, 0.7907067f,{{0.1245441f, 1.5813269f, 1.3616639f, 0.7061206f},
                {0.2721228f, 1.6748097f, 1.2844312f, 0.5814069f},
                {0.4522097f, 1.4256585f, 1.5395160f, 0.3054278f},
                {0.5773288f, 0.9469478f, 1.0870671f, 0.2332476f},
                {0.6401419f, 0.7129426f, 0.8204848f, 0.2200234f},
                {0.6740826f, 0.6151107f, 0.7323726f, 0.2092026f},
                {0.6950871f, 0.5781729f, 0.6950871f, 0.2011600f}}},
            {1.0750000f, 0.4170223f, 0.7922223f,{{0.2892106f, 1.2359542f, 1.7061649f, 0.3895299f},
                {0.4064753f, 1.4326385f, 1.5236757f, 0.3898640f},
                {0.4763726f, 1.1526822f, 1.6362632f, 0.2544260f},
                {0.5458941f, 0.8110759f, 1.2809855f, 0.1970341f},
                {0.5839823f, 0.5871524f, 0.8755932f, 0.2082551f},
                {0.6093582f, 0.4940246f, 0.7138706f, 0.2138050f},
                {0.6308175f, 0.4606615f, 0.6308175f, 0.2111631f}}},
            {1.3000000f, 0.2166621f, 0.7443366f,{{0.0395460f, 1.3413237f, 1.6010614f, 1.0000000f},
                {0.2997231f, 1.6490712f, 1.3098587f, 0.2143425f},
                {0.4406498f, 1.7097577f, 1.3001502f, 0.2524711f},
                {0.4853038f, 1.2898303f, 1.1971439f, 0.2309704f},
                {0.5068808f, 0.9391577f, 0.7818651f, 0.2804539f},
                {0.5205239f, 0.7935148f, 0.6182074f, 0.3201112f},
                {0.5326562f, 0.7426957f, 0.5326562f, 0.3469016f}}},
            {1.3000000f, 0.7473308f, 0.8709347f,{{0.3232316f, 1.7101073f, 1.2332085f, 1.0000000f},
                {0.3324803f, 1.2627374f, 1.5021693f, 0.7213768f},
                {0.4495649f, 1.2612267f, 1.7300795f, 0.4369921f},
                {0.4963652f, 0.8546158f, 1.2414302f, 0.3901113f},
                {0.5276271f, 0.6277288f, 0.8507386f, 0.4241282f},
                {0.5477504f, 0.5343205f, 0.6788235f, 0.4551508f},
                {0.5664125f, 0.5010701f, 0.5664125f, 0.4762609f}}},
            {1.3000000f, 0.2089296f, 0.7493997f,{{0.0554314f, 1.3517342f, 1.5906772f, 0.7389828f},
                {0.3011593f, 1.6571713f, 1.3018565f, 0.2499752f},
                {0.4599340f, 1.6016525f, 1.4037720f, 0.2097153f},
                {0.5315690f, 1.4152199f, 1.4822445f, 0.1833401f},
                {0.5689262f, 1.0296398f, 0.9556347f, 0.2117971f},
                {0.5901880f, 0.8724839f, 0.7343172f, 0.2388169f},
                {0.6082511f, 0.8181595f, 0.6082511f, 0.2588519f}}},
            {1.2000000f, 0.6460581f, 0.6998646f,{{0.4347976f, 1.7777941f, 1.1656924f, 0.9616819f},
                {0.6621433f, 1.5915078f, 1.3667264f, 0.8719876f},
                {0.7046528f, 1.0524725f, 1.2501544f, 0.6178118f},
                {0.6950113f, 0.6592597f, 0.9063024f, 0.5230263f},
                {0.6918087f, 0.5024191f, 0.7226646f, 0.4616307f},
                {0.6938754f, 0.4411943f, 0.6840758f, 0.3939523f},
                {0.6929184f, 0.4184360f, 0.6929184f, 0.3251955f}}},
            {1.3000000f, 0.3400938f, 0.8351528f,{{0.0703864f, 1.3330270f, 1.6093371f, 1.0000000f},
                {0.2439573f, 1.6385650f, 1.3202380f, 0.5624586f},
                {0.4484333f, 1.6868084f, 1.3221477f, 0.4524508f},
                {0.5424795f, 1.3029754f, 1.3997159f, 0.2828472f},
                {0.5503039f, 0.9697819f, 0.9733186f, 0.2686498f},
                {0.5573413f, 0.8502009f, 0.7357118f, 0.2678026f},
                {0.5658542f, 0.8209845f, 0.5658542f, 0.2822650f}}},
            {1.3000000f, 0.4294176f, 0.7904946f,{{0.2702438f, 1.4721010f, 1.4706141f, 0.3572179f},
                {0.6777156f, 1.8118172f, 1.1490795f, 0.4483916f},
                {0.7202073f, 1.5724547f, 1.4317589f, 0.4139398f},
                {0.7111840f, 1.1621679f, 1.4420484f, 0.2943429f},
                {0.6909022f, 0.8187708f, 1.0580878f, 0.2616404f},
                {0.6742380f, 0.6466405f, 0.8339028f, 0.2495084f},
                {0.6790293f, 0.5796305f, 0.6790293f, 0.2435034f}}},
            {1.3000000f, 0.2931583f, 0.7126456f,{{0.0693090f, 1.3114980f, 1.6308118f, 0.9198004f},
                {0.4521951f, 1.4845633f, 1.4723784f, 0.1802847f},
                {0.9407679f, 1.6266032f, 1.3798561f, 0.1601124f},
                {1.0767900f, 1.3786383f, 1.6268119f, 0.1389337f},
                {1.1404490f, 1.0535650f, 1.3742071f, 0.1435090f},
                {1.1607484f, 0.8989335f, 1.2371098f, 0.1475691f},
                {1.1703243f, 0.8507924f, 1.1703243f, 0.1475211f}}},
            {1.2000000f, 0.4799729f, 0.7626408f,{{0.2773954f, 1.3254822f, 1.6168629f, 0.4133218f},
                {0.4176088f, 1.5820966f, 1.3760238f, 0.5013192f},
                {0.5229053f, 1.3430062f, 1.6226145f, 0.3363731f},
                {0.5952617f, 0.9118239f, 1.2174642f, 0.2855777f},
                {0.6326000f, 0.6709722f, 0.8773027f, 0.3046736f},
                {0.6542671f, 0.5674287f, 0.7407121f, 0.3179090f},
                {0.6685560f, 0.5286149f, 0.6685560f, 0.3259602f}}},
            {1.3000000f, 0.2474728f, 0.6816542f,{{0.0606646f, 1.3556490f, 1.5867722f, 0.6581719f},
                {0.3759880f, 1.7585402f, 1.2017127f, 0.2438819f},
                {0.4823113f, 1.7434823f, 1.2678242f, 0.3069202f},
                {0.5032072f, 1.2676711f, 1.1539212f, 0.2961268f},
                {0.5224155f, 0.9111599f, 0.7700198f, 0.3597179f},
                {0.5338425f, 0.7620548f, 0.6255951f, 0.4053332f},
                {0.5412271f, 0.7078412f, 0.5412271f, 0.4460185f}}},
            {1.3000000f, 0.7466736f, 0.8598449f,{{0.3202243f, 1.7216166f, 1.2217282f, 0.9913317f},
                {0.3366965f, 1.3198430f, 1.5363966f, 0.7338722f},
                {0.4301540f, 1.2511143f, 1.7397725f, 0.4732654f},
                {0.4762045f, 0.8267454f, 1.1926914f, 0.4332579f},
                {0.5074562f, 0.6023980f, 0.8202884f, 0.4657639f},
                {0.5269409f, 0.5087432f, 0.6554017f, 0.4972928f},
                {0.5438189f, 0.4742788f, 0.5438189f, 0.5231814f}}},
            {1.3000000f, 0.2574903f, 0.6718620f,{{0.2234128f, 1.4312490f, 1.5113630f, 0.2108318f},
                {0.4434613f, 1.7209836f, 1.2388154f, 0.2630168f},
                {0.4944245f, 1.5702845f, 1.4338391f, 0.2641108f},
                {0.5333855f, 1.3646326f, 1.4989895f, 0.2496730f},
                {0.5687600f, 0.9830210f, 0.9746466f, 0.2947414f},
                {0.5880005f, 0.8217791f, 0.7473537f, 0.3373042f},
                {0.6024762f, 0.7626300f, 0.6024762f, 0.3823477f}}},
            {1.3000000f, 0.6357052f, 0.6889330f,{{0.4504123f, 1.7552426f, 1.1881871f, 0.9072794f},
                {0.7061944f, 1.6252297f, 1.3334120f, 0.9012372f},
                {0.7709924f, 1.1498187f, 1.3580497f, 0.6197878f},
                {0.7664452f, 0.7435621f, 1.0555892f, 0.4938324f},
                {0.7623884f, 0.5667522f, 0.8243258f, 0.4431115f},
                {0.7642862f, 0.4967200f, 0.7667021f, 0.3842609f},
                {0.7683547f, 0.4685040f, 0.7683547f, 0.3151193f}}},
            {1.3000000f, 0.3523224f, 0.8262184f,{{0.0730817f, 1.3207727f, 1.6215605f, 1.0000000f},
                {0.2411998f, 1.6272516f, 1.3314146f, 0.5660467f},
                {0.4478536f, 1.6917939f, 1.3173689f, 0.4674637f},
                {0.5594385f, 1.3518318f, 1.4363994f, 0.2942280f},
                {0.5679200f, 1.0058091f, 0.9967166f, 0.2823133f},
                {0.5776288f, 0.8821178f, 0.7600296f, 0.2780610f},
                {0.5903645f, 0.8549984f, 0.5903645f, 0.2876675f}}},
            {1.3000000f, 0.4495039f, 0.7752386f,{{0.2434300f, 1.4314723f, 1.5111403f, 0.4077138f},
                {0.6867020f, 1.8072778f, 1.1535641f, 0.4526083f},
                {0.7589969f, 1.5897612f, 1.4151701f, 0.4309032f},
                {0.7538441f, 1.2364171f, 1.5063911f, 0.3102394f},
                {0.7398179f, 0.8801906f, 1.1147923f, 0.2720755f},
                {0.7172444f, 0.7048905f, 0.8905696f, 0.2556666f},
                {0.7155276f, 0.6352514f, 0.7155276f, 0.2537352f}}},
            {1.3000000f, 0.2921271f, 0.7186576f,{{0.0649324f, 1.3050085f, 1.6372849f, 0.9780477f},
                {0.4477778f, 1.4759137f, 1.4809235f, 0.1806879f},
                {0.9527639f, 1.6230614f, 1.3832510f, 0.1557728f},
                {1.0819309f, 1.3826149f, 1.6323700f, 0.1364517f},
                {1.1512174f, 1.0560017f, 1.3747318f, 0.1413351f},
                {1.1762748f, 0.9081591f, 1.2498981f, 0.1433378f},
                {1.1800234f, 0.8707583f, 1.1800234f, 0.1437288f}}}
        };
        const auto& p=atlas[layer==0?0:1+8*(layer-1)+int(habit)];
        // The lowest elevation section contains the measured
        // transverse extent and centre of the canopy. Work in metres
        // and use the same projected area that shades the ground.
        insideShoot={root,normal,1.f/std::max(.0001f,size*(p.light[0].shift+p.light[0].length)),0.f,0.f,p.depth*fade};
        float r=p.radius*size;
        addBlade(view,root,normal,r,r,p.depth*fade,p.stem,-12);
        auto cast=[&](Vec source,int kind,float weight){
            float mu=dot3(normal,source);
            if(mu<=.013f||weight<=0.f)return;
            static constexpr float anchor[]={.071f,.155f,.285f,.5f,.713f,.8660254f,1.f};
            int i=0;
            while(i<5&&mu>anchor[i+1])++i;
            float t=limit((mu-anchor[i])/(anchor[i+1]-anchor[i]));
            auto combine=[&](float a,float b){return a+t*(b-a);};
            const auto& a=p.light[i];const auto& b=p.light[i+1];
            float height=combine(a.shift,b.shift)*squat;
            Vec neg=step(scale(source,-1.f),normal,mu);
            float sine=std::sqrt(std::max(0.f,dot3(neg,neg)));
            float bound=2.94f-height*sine;
            float width=std::min(bound,combine(a.span,b.span));
            float length=std::min(bound,combine(a.length,b.length));
            if(length>width)length=width+(length-width)*squat;
            float amount=combine(a.opacity,b.opacity)*smooth1((mu-.013f)/.058f);
            Vec axis=sine>.00001f?scale(neg,1.f/sine):normal;
            const float loss=limit(fade*weight*amount);
            if(kind==-10)insideShoot.main=loss;
            if(kind==-11)insideShoot.warm=loss;
            addBlade(view,step(root,neg,size*height),axis,size*width,size*length,loss,0.f,kind);
        };
        // Where SunBrush resolves the individual surfaces its intercept
        // already includes the primary. The companion remains independent.
        float closed=strength>0.f?strength*brush.light*smooth1((6.88f-range)*(1.f/3.08f)):0.f;
        cast(sun,-10,1.f-closed);
        const auto s=ephemeris::sun().amber;
        cast({float(s.x),float(s.y),float(s.z)},-11,1.f);
        return r;
    }
    #include "rooted-grass.hpp"
    // Everything about a plant that its root decides: habitat, colour, stand,
    // posture and stature. No wind, no light, no distance and no lens, so it
    // is found once and stays with the root while the camera walks past.
    struct Stock {
        std::atomic<bool> made{false};
        bool field=false,herb=false,bare=false;
        float herbSize=1.f,heap=.5f,mat=0.f,margin=0.f,cold=0.f,extent=1.f,rigidity=0.f;
        RootTint ink{};
        plantHabit::Palette leaf{};
        GrassPigment culm{};
        Vec soil{},up{},east{},north{};
        std::shared_ptr<const Mounds> mounds;
    };
    void study(Stock& q,const Germ& record,Vec lineage,double altitude,bool wild)const{
        const auto& site=record.site;
        const float zone=site.zone,marsh=site.marsh,dry=site.aridity;
        const int layer=record.layer;
        const bool open=site.psammo()==0.f&&body==0&&wild;
        q.mat=layer>=3&&zone>0.f&&open?site.sward():0.f;
        const bool census=open&&(layer>=3||site.shore==0.f)&&zone<2.f;
        ecology::Pools<double> group{};
        if(census||layer>=3)group=ecology::region(lineage.x,lineage.y,lineage.z);
        if(census){
            // A standalone shrub, tussock or flower owns its pigment. Pick it
            // from its root and species before projection, independent of lens.
            // The desert map has shrunk this survey on a dry coast and in a dry town. Kept turf
            // is field all the same: its low leaves are grass, not straw and dead leaves.
            const bool kept=layer>=3?site.pasture.weight()>=48.f:site.understory()>.5f;
            if(kept||group.shrubs()+.55*group.tree()>.24){
                const auto pigment=heath::unpack(site.pigment);
                const auto lot=mixBits(record.seed^0x3d1f7a95u);
                const float patch=std::clamp(site.patchiness,-1.f,1.f);
                const float water=std::clamp(1.f-dry+.35f*marsh+.26f*patch,0.f,1.f);
                Vec stalk=pigment.apply(blend(Vec{.529f,.432f,.212f},Vec{.278f,.452f,.156f},water));
                if(q.mat>0.f){
                    const Vec local=blend(Vec{.510f,.445f,.350f},Vec{.235f,.360f,.165f},water);
                    stalk=blend(stalk,pigment.apply(site.pasture.straw(local,water,zone)),q.mat);
                }
                stalk=community::sleeping(stalk,dry);
                q.ink={stalk,blend(stalk,Vec{.631f,.518f,.309f},.39f),patch,
                    smooth1(water)*(.33f+.30f*patch)};
                q.field=layer!=1&&layer!=2;
                q.herb=layer<=2;
                if(q.herb&&kept&&layer>0){
                    // Large plants stand in groups in kept turf, and one in ten has withered to straw.
                    q.ink.company=smooth1(water)*limit(.12f+.85f*patch);
                    if(float(mixBits(lot^0x5be0cd19u)>>8)*(1.f/16777216.f)<.1f)q.ink.body=blend(stalk,Vec{.660f,.560f,.330f},.80f);
                }
                if(!q.field){
                    q.bare=float(lot>>8)*(1.f/16777216.f)>=q.ink.company;
                    const float u=float(lot&255u)*(1.f/255.f);
                    q.herbSize=.27f+.66f*u*u;
                }
            }
        }
        q.cold=plantHabit::cold(lineage,altitude);
        q.extent=plantHabit::stature(q.cold,layer);
        q.soil=unit(diff(site.up,site.slope));
        if(layer<3)return;
#ifdef PERI_PLANT_COMMUNITY
        q.leaf=community::sample(lineage,float(altitude),group,float(group.tree()),marsh);
#endif
        q.margin=site.margins(q.mat);
        q.up=unit(step(site.up,site.slope,-.42f));
        q.east=unit(cross3(std::abs(q.up.y)<.96f?Vec{0,1,0}:Vec{1,0,0},q.up));
        q.north=cross3(q.up,q.east);
        q.rigidity=limit((layer==3?.874f:.56f)-.391f*site.patchiness+.114f*dry-.124f*zone);
        if(open&&zone>0.f)q.culm=grassPigment(site);
    }
    // kept: where the strip of seeds keeps this plant, if it may be written.
    IN_SPROUT void shoot(const Germ& record,const Camera& c,Vec donor={},double donorMetres=-1.,Stock* kept=nullptr)
#ifdef PART_SPROUT
    {
        const auto& site=record.site;
        auto& local=view;
        Vec base=record.base;
        float zone=site.zone,marsh=site.marsh;
        stress=site.aridity;
        float dist=record.dist,pad=record.pad;
        double range=record.range;
        int layer=record.layer;
        Dice dice=record.dice;
        if(zone>=2.f&&slice>0){falls.push_back(record);return;}      // drops belong to the part itself
        if(zone>=2.f){cascade(site,base,dist,record.seed,c.preciseTime());return;}
        // A plant can serve another surface as a shadow caster.
        // Use the entire caster test before skipping the pigment lookup.
        float bz=dot3(base,c.forward);
        bool culled=bz<-pad*1.3f||std::abs(dot3(base,c.right))>bz*c.tanHalf*float(c.w)/c.h+2.f*pad||
            std::abs(dot3(base,c.up))>bz*c.tanHalf+1.6f*pad;
        if(culled&&(layer==1||layer==2)&&site.shore==0.f&&Colony::enabled())
            culled=!tipInPicture(c,base,bz,layer);
        const bool rooted=body==0&&!tended&&donorMetres<0.&&(layer==3||layer==4)&&
                          zone>0.f&&site.psammo()==0.f;
        const bool caster=brush.active&&(rooted||(layer==5&&Sward::fibre()));
        float strength=brush.active&&((layer<3&&layer>0)||caster)?smooth1((9.8f-dist/lensed)*.342f):0.f;
        if(culled&&strength<=0.f)return;
        const bool clipped=layer>=3&&outside(base,layer==5?2.1f:pad*1.73f);
        if(clipped&&strength<=0.f)return;
        // Outside the picture it is only its shadow, and that has to land
        // where this share looks. The rooms are never below those used later.
        if(clipped&&!brush.reaches(base,layer==5?2.6f:std::max(1.35f,1.73f*pad)))return;
        // Only the botanical objects below use this habitat record.
        fieldGrass=false;herbField=false;herbSize=1.f;
        struct Clear{Garden& g;~Clear(){g.fieldGrass=g.herbField=false;g.herbSize=g.squat=1.f;}} clear{*this};
        bool bare=false;                              // no plant here, though its butterflies may be
        const bool wild=!tended&&donorMetres<0.;
        // Seed provenance affects species and thermal posture. The
        // physical axis, rooted position, incident light and wind still
        // belong to the planted surface, including a detached deck.
        const Vec lineage=donorMetres>=0.?donor:site.up;
        const double altitude=donorMetres>=0.?donorMetres:site.height;
        std::optional<Stock> own;
        const Stock* known=!wild?nullptr:kept?kept:record.stock;
        if(!known||!known->made.load(std::memory_order_acquire)){
            Stock& q=wild&&kept?*kept:own.emplace();
            study(q,record,lineage,altitude,wild);
            if(record.radius>0.){
                if(record.laid){q.heap=record.heap;q.mounds=record.mounds;}
                else{
                    // Trodden and grazed: the sward is short beside houses and ways, and has its own height again 4 m from them.
                    q.heap=swardHeap(record.dir,record.radius);
                    if(layer==5&&zone>0.f&&site.psammo()==0.f)
                        q.mounds=standMounds(record.dir,record.radius,unit(diff(site.up,site.slope)),record.seed);
                }
            }
            q.made.store(true,std::memory_order_release);
            known=&q;
        }
        const Stock& stock=*known;
        if(record.radius>0.&&!record.laid){record.heap=stock.heap;record.mounds=stock.mounds;record.laid=true;}
        const float mat=stock.mat;
        fieldGrass=stock.field;herbField=stock.herb;herbSize=stock.herbSize;
        if(fieldGrass||herbField)fieldInk=stock.ink;
        bare=stock.bare;
        float fade=smooth1(float((range-dist)/(.37*range)))*record.share;
        float burial=0.f;
        if(site.snowShare>0.f&&body==0&&donorMetres<0.){
            if(site.snowShare>=1.f)return;
            const auto s=season::sample(site.up.x,site.up.y,site.up.z,site.height-7790.,ephemeris::solarTime());
            burial=snowbed::buried(F(site.snowShare),F(float(s.snowMm)),F(1.f)).v[0];
            // Litter disappears before the taller seed stalks.
            fade*=(1.f-site.snowShare)*snowExposure(burial,layer);
            if(!(fade>0.f))return;
        }
        const Verge* edge=record.fence<verges.size()?&verges[record.fence]:nullptr;
        if(layer==2&&dist<34.f&&site.shore==0.f)pollinate(site,base,dist,record.seed,c.preciseTime(),edge);
        if(bare)return;
        const auto dye=heath::unpack(site.pigment);
        Vec up=site.up;
        Vec slope=site.slope;
        const float cold=stock.cold,extent=stock.extent;
        if(layer>=3){
            const auto& leaf=stock.leaf;
            const Vec localUp=stock.up,east=stock.east,north=stock.north;
            // The admission range already uses the optically scaled
            // distance on planted beds. These emitters project their
            // own blades with the physical focal length.
            const float metres=dist/lensed;
            const float opened=edge?mat:stock.margin;
            if(layer==5){
                const float cover=fade;
                if(record.range>sowRange(5)){
                    const float area=smooth1((float(sowRange(5))-dist)/(.37f*float(sowRange(5))));
                    fade*=area/std::max(.000001f,smooth1(float((range-dist)/(.37*range))));
                }
                brush.strength=strength;
                brush.hidden=clipped||culled;
                if(mat>.001f&&!brush.hidden&&dist>4.28f){
                    const Vec breeze=currentWind.grass(base,east,north,.63f);
                    const Vec pigment=stock.culm.mean();
                    pastureStand(record,diff(up,slope),breeze,pigment,mat,edge?edge->radius:9.f,fade,burial,cold,opened);
                    meadowHeads(record,stock,localUp,east,north,breeze,edge?edge->radius:9.f,cold,cover,burial,opened);
                }
                tussock(base,localUp,zone,fade,dice,metres,marsh,site.patchiness,leaf,dye,site.pasture,cold,diff(up,slope),edge?edge->radius:9.f,site.psammo(),opened);
                brush.strength=0.f;
                brush.hidden=false;
                if(site.psammo()>0.f&&!culled&&!clipped&&dist<30.f)duneRing(record,stock,localUp,east,north,fade*smooth1((30.f-dist)*.1f),burial);
                return;
            }
            Vec breeze=currentWind.grass(base,east,north,stock.rigidity);
            if(rooted)rootedGrass(record,stock,localUp,east,north,breeze,edge?edge->radius:9.f,
                                   cold,fade,strength,clipped||culled,mat,burial,opened,culled);
            if(clipped||culled)return;
            const bool noted=body==0&&leafColumns&&(slice>0||!plots.empty())&&!tended&&donorMetres<0.&&brush.strength<=0.f;
            const Shed shed{base,localUp,east,north,breeze,zone,fade,dice,layer,metres,marsh,site.patchiness,leaf,dye,site.pasture,
                            diff(up,slope),cold,edge?edge->radius:9.f,opened,stress,focus.plane,fieldGrass,herbField,fieldInk,
                            insideShoot,stand,collector.attach()};
            if(noted)laterShed=&shed;
            litter(base,localUp,east,north,breeze,zone,fade,dice,layer,metres,marsh,site.patchiness,leaf,dye,site.pasture,diff(up,slope),cold,edge?edge->radius:9.f,opened);
            laterShed=nullptr;
            if(layer==3&&record.foot<litterRoots.size()&&zone>0.f&&contactResolved(dist)&&!outside(base,.34f))
                duff(base,up,slope,breeze,zone,fade,dice,dist,marsh,site.patchiness,dye,litterRoots[record.foot]);
            return;
        }
        float size=shootSize(dice,zone,stress,layer);
        size=std::min({size,cramped,lowly*broadest});
        squat=std::min(1.f,lowly/size);
        if(herbField)size*=herbSize;
        if(herbField&&layer>0){const float most=layer==1?.34f:.60f;size=most*(1.f-std::exp(-size/most));}   // knee high at most
        if(site.shore!=0.f)size*=site.shore<0.f?.78f:layer==1?1.26f:.816f;
        else size*=extent;
        if(edge)size=std::min(size,edge->radius);
        Colony::Trait inheritance{};
        bool raised=layer>0&&site.shore==0.f&&Colony::enabled();
        if(raised){
            inheritance=Colony::choose(lineage,zone,marsh,site.patchiness,stress,dye,kinship?kinship:dice.h,layer,float(altitude));
            raised=inheritance.habit>=Colony::cushion;
        }
        if(layer>0&&!raised){
            float end=(layer==1?18.f:34.f)*bedStretch;
            if(dist>=end)return;
            fade=smooth1(float((double(end)-dist)/(.37*end)))*record.share;
        }
        // No ground shadow extends beyond the sprout's existing
        // bound (reach <= 1.46, offset <= .59 of reach).
        bool hidden=culled||outside(base,2.95f*size+.08f);
        if(hidden&&strength<=0.f)return;
        float shade=size*(layer==0?.41f:.58f);
        bool measured=!culled&&site.shore==0.f&&body==0&&herbAperture()&&
                      ephemeris::enabled()&&foliage::landEnabled()&&size>.0001f;
        insideShoot={};
        float footprint=0.f;
        if(measured)footprint=herbLight(base,unit(diff(up,slope)),layer,inheritance.habit,size,fade,strength,(plantedLight()&2)?dist/lensed:dist);
        else if(!culled)addBlade(local,base,up,shade,shade,fade*(.8f-.42f*stress),zone,-1);
        if(!culled&&layer>0&&!measured){
            Vec ground=unit(diff(up,slope));
            float incidence=dot3(ground,sun);
            Vec axis=unit(step(scale(sun,-1),ground,incidence));
            float reach=size*std::min(1.46f,.40f/std::max(.19f,incidence));
            float darkness=smooth1((incidence+.13f)*2.65f);
            if(darkness>.01f)addBlade(local,step(base,axis,reach*.59f),axis,
                shade,reach,fade*darkness,zone,-2);
        }
        // The ground shade is laid. Beside the picture only the fine shadow is left to do.
        if(hidden&&!brush.reaches(base,(squat<1.f?5.9f:2.95f)*size+.18f)){insideShoot={};return;}
        brush.strength=strength;
        brush.hidden=hidden;
        float lean=raised?regionalHerbs::inclination(dot3(slope,slope)):.42f;
        Vec localUp=unit(add(step(up,slope,-lean),leaning));
        Vec east=unit(cross3(std::abs(localUp.y)<.96f?Vec{0,1,0}:Vec{1,0,0},localUp));
        Vec north=cross3(localUp,east);
        Vec breeze=currentWind.grass(base,east,north);
        squatUp=localUp;
        if(record.foot<cradles.size()){
            const auto& seat=cradles[record.foot];
            Caudex::turn(seat,localUp,east,north);
            inheritance.extension=seat.lift;
        }
        stub.live=measured&&!hidden;
        if(stub.live){
            stub.root=base;stub.normal=unit(diff(up,slope));stub.radius=.00035f;
        }
        grove.fern=false;
        if(birch::on()&&body==0&&donorMetres<0.&&site.shore==0.f&&(layer==1||layer==2)){
            const double eye[3]={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
            grove.fern=float(mixBits(record.seed^0x3ad58c1bu)>>8)*(1.f/16777216.f)<.62f*birch::here(eye);
            if(grove.fern)inheritance.habit=Colony::absent;
        }
        const size_t firstLeaf=leaves.size();
        sprout(base,localUp,east,north,breeze,size,zone,fade,dice,layer,dist,marsh,site.shore,dye,site.up,site.patchiness,false,&inheritance,edge);
        if(measured&&!tended&&donorMetres<0.)atRoot(firstLeaf,insideShoot.up,footprint);
        grove.fern=false;
        insideShoot={};
        brush.strength=0;brush.hidden=false;
        if(stub.live){
            stub.live=false;
            float R=stub.radius;
            if(R>.00035f){
                float alpha=fade*smooth1((R*focal*lensed/std::max(.05f,dist)-.18f)*1.6f);
                if(alpha>0.f)addBlade(local,stub.point,stub.axis,5.f*R,stub.length,alpha,R,-13);
            }
        }
    }
#else
    ;
#endif
    #include "seed-column.hpp"
    #include "seed-shell.hpp"
    #include "civic-habitat.hpp"
    #include "civ-beds.hpp"
    #include "cover-by-size.hpp"
    #include "civ-vines.hpp"
    #include "channel-bars.hpp"
    void meadow(const Camera& c,const Frame& frame){
        // The fine grass shadow plane receives only living shoots.
        // Do not touch it above a certified empty seabed. Sea spray,
        // perched birds and the moving surface keep their usual path.
        bool seafloor=DeepFloor::absent(frame);
        const float nearBed=plantedDistance(c);
        if(!seafloor||nearBed<11.f)brush.begin(c,frame,sun,nearBed);
        else{brush.active=brush.hidden=false;brush.strength=0.f;}
        if(slice<=0)dapple.begin(c,frame,sun,air.shade);
        clearRapids();
        prepareLeaves();
        focal=.5f*c.h/c.tanHalf;
        if(slice>0){sow(c,frame,!seafloor);return;}
        if(shard==0){beginLate(c);fallingWater(c,frame);surveySpray(c,frame,true);}
        breakerSpray(c.preciseTime());
        waveSpray(c,frame);
        if(seafloor){if(coverFar(0,6))sow(c,frame,false);return;}
        channelBars(c,frame);
        sow(c,frame,true);
    }
    static double sowCell(int layer){return layer==5?1.779:layer==3?.139:layer==4?.674:layer==0?.227:layer==1?.713:1.63;}
    static double sowRange(int layer){
        return layer==5?111.:layer==3?runnerRange:layer==4?38.:layer==0?9.8:layer==1?(Colony::enabled()?27.:18.):(Colony::enabled()?62.:34.);
    }
    static int sowCount(int body,int layer){return int(sowRange(layer)/sowCell(layer))+(body==0&&layer==5?4:2);}
    // Which slice sows which row of seeds. The slices follow the order of
    // the sowing and hold about the same work. They depend on the camera
    // alone, so that every machine draws the same picture.
    struct SowCuts {
        std::vector<uint8_t> owner[6];
        // Every row is weighed by itself, so that any thread may take a
        // stretch of them. The sums are added up in one order at the end.
        struct Stretch {int layer,first,last;};
        std::vector<Stretch> stretches;
        std::vector<float> load[6];
        size_t open(){
            stretches.clear();
            for(int layer=5;layer>=0;--layer){
                const int rows=2*sowCount(0,layer)+1;
                load[layer].assign(rows,0.f);
                for(int j=0;j<rows;j+=16)stretches.push_back({layer,j,std::min(j+16,rows)});
            }
            return stretches.size();
        }
        void weigh(size_t at,const Camera& c,const Frame& frame){
            const auto [layer,first,last]=stretches[at];
            const double R=planets[0][0]*1.e6;
            const double eye[3]={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
            const double d=std::sqrt(eye[0]*eye[0]+eye[1]*eye[1]+eye[2]*eye[2]);
            const int axis=std::abs(eye[0])>std::abs(eye[1])?(std::abs(eye[0])>std::abs(eye[2])?0:2):
                           (std::abs(eye[1])>std::abs(eye[2])?1:2);
            const int a=(axis+1)%3,b=(axis+2)%3;
            const float ty=c.tanHalf,tx=ty*float(c.w)/c.h,sy=std::sqrt(1.f+ty*ty),sx=std::sqrt(1.f+tx*tx);
            {
                const double cell=sowCell(layer),range=sowRange(layer);
                const int count=sowCount(0,layer);
                const int i0=int(std::floor(eye[a]*R/(d*cell))),j0=int(std::floor(eye[b]*R/(d*cell)));
                auto& rows=load[layer];
                if(frame.clearance>range*1.6f)return;
                for(int j=first-count;j<last-count;++j){
                    float sum=0.f;
                    for(int i=-count;i<=count;i+=2){
                        double p[3];p[a]=(i0+i+.5)*cell;p[b]=(j0+j+.5)*cell;
                        p[axis]=std::copysign(std::sqrt(std::max(0.,R*R-p[a]*p[a]-p[b]*p[b])),eye[axis]);
                        const double lift=1.+frame.level/R;
                        const Vec q{float(p[0]*lift-eye[0]),float(p[1]*lift-eye[1]),float(p[2]*lift-eye[2])};
                        const float far2=dot3(q,q);
                        sum+=.02f;
                        if(far2>float(range*range))continue;
                        const float z=dot3(q,c.forward),room=layer==5||layer==2?3.2f:1.6f;
                        const bool seen=z>-room&&std::abs(dot3(q,c.right))<z*tx+room*sx&&std::abs(dot3(q,c.up))<z*ty+room*sy;
                        // Blades grow finer and more numerous toward the
                        // eye. Outside the picture only shadows are sown.
                        if(seen)sum+=1.f+24.f/(1.f+.16f*far2);
                        else if(far2<96.f)sum+=6.f/(1.f+.16f*far2);
                    }
                    rows[j+count]=sum;
                }
            }
        }
        void close(){
            double total=0;
            for(int layer=5;layer>=0;--layer)for(const float sum:load[layer])total+=sum;
            double at=0;
            for(int layer=5;layer>=0;--layer){
                owner[layer].resize(load[layer].size());
                for(size_t j=0;j<load[layer].size();++j){
                    owner[layer][j]=uint8_t(std::min(sowSlices-1,int((at+.5*load[layer][j])*sowSlices/std::max(total,1.e-9))));
                    at+=load[layer][j];
                }
            }
        }
    };
    const SowCuts* cuts=nullptr;
    Garden* bed=nullptr;                 // the part whose rows of seeds a helper sows
    std::vector<Germ> falls;
    // Before the slices start: rows of seeds are kept with the part, and
    // no slice may move them.
    void openStrips(){
        for(int layer=0;layer<6;++layer){
            const int rows=2*sowCount(0,layer)+1,blocks=rows/(8*partsPerView)+2;
            if(strips[layer].size()!=size_t(rows*blocks))strips[layer].resize(rows*blocks);
        }
    }
    struct Joint {int list=0,leaves=0,sprays=0,count=0,blades=0;uint32_t fans=0,sheds=0,sprigs=0,shoots=0,shades=0;int boles=0,lights=0,logs=0;} joints[mostSlices];
    // One thread: room for everything the helpers have made.
    void joinSlices(const std::unique_ptr<Garden>* helper,int slices){
        for(int k=1;k<slices;++k){
            auto& g=*helper[k-1];auto& at=joints[k];
            at.count=int(g.list.size());at.blades=int(g.leaves.size());at.sprays=int(sprays.size());
            at.list=int(list.adopt(g.list));at.leaves=int(leaves.adopt(g.leaves));
            sprays.resize(sprays.size()+g.sprays.size());
            sliceDisks[k].swap(g.soilDisks);
            packs[k].tiles.swap(g.tilePuts);packs[k].leaves.swap(g.leafPuts);
            at.fans=uint32_t(fans.size());at.sheds=uint32_t(sheds.size());
            fans.resize(fans.size()+g.fans.size());sheds.resize(sheds.size()+g.sheds.size());
            at.sprigs=uint32_t(sprigs.size());at.shoots=uint32_t(shoots.size());
            sprigs.resize(sprigs.size()+g.sprigs.size());shoots.resize(shoots.size()+g.shoots.size());
            at.shades=uint32_t(collector.done.size());at.boles=int(boles.size());at.lights=int(projections.size());at.logs=int(logs.size());
            auto behind=[](auto& to,auto& from){to.insert(to.end(),std::make_move_iterator(from.begin()),std::make_move_iterator(from.end()));};
            behind(collector.done,g.collector.done);behind(boles,g.boles);behind(projections,g.projections);behind(logs,g.logs);
        }
        shadows.resize(tiles.size());branchEnd.resize(tiles.size());standStart.resize(tiles.size());
        arranged=true;packed=slices;
    }
    // Any thread, one helper each.
    void joinPoses(const Garden& g,int k){
        const auto& at=joints[k];
        std::copy(g.sprays.begin(),g.sprays.end(),sprays.begin()+at.sprays);
        std::copy(g.fans.begin(),g.fans.end(),fans.begin()+at.fans);
        std::copy(g.sheds.begin(),g.sheds.end(),sheds.begin()+at.sheds);
        // Numbers of shoots and of shaded crowns move with their lists.
        for(size_t i=0;i<g.sprigs.size();++i){
            auto q=g.sprigs[i];
            q.shoot+=at.shoots;if(q.emitter)q.emitter+=at.shades;
            sprigs[at.sprigs+i]=q;
        }
        for(size_t i=0;i<g.shoots.size();++i){auto q=g.shoots[i];q.first+=at.leaves;shoots[at.shoots+i]=q;}
        if(at.shoots||at.shades)for(size_t i=0;i<g.sprays.size();++i){
            auto& q=sprays[at.sprays+i];
            if(q.shoot)q.shoot+=at.shoots;
            if(q.emitter)q.emitter+=at.shades;
        }
        if(at.shades)for(int i=at.leaves,end=at.leaves+at.blades;i<end;++i){
            auto& e=leaves[i].emitter;
            if(e&&!(e&soilIndex))e+=at.shades;
        }
        if(at.sprays||at.boles||at.lights||at.logs)for(int i=at.list,end=at.list+at.count;i<end;++i){
            auto& q=list[i];
            if(q.kind==9){
                // Stems and twigs name their tree, from one on. Fallen trunks have their own list.
                if(q.seed<-lyingSeed)q.seed-=float(at.logs);
                else if(q.seed>=1.f)q.seed+=float(at.boles);
                else if(q.seed<=-1.f)q.seed-=float(at.boles);
            }else if(q.kind==-4)q.seed+=float(at.lights);
            else if((q.kind>=10&&q.kind<14)||q.kind==19||q.kind==grassStand)q.seed+=float(at.sprays);
        }
    }
    // One row of tiles with its two lines of leaves. One thread for each row.
    void joinRow(int row){
        const int slices=packed;
        const int lines=int(leafPuts.size()),line=2*(row+band.first/rowSize)-band.first/8;
        const int r0=row,r1=std::min(row+1,int(tilePuts.size())),l0=std::max(0,line),l1=std::min(lines,line+2);
        for(int k=1;k<=slices;++k){
            // last what the part itself sowed after the meadow
            const auto& tileRows=k<slices?packs[k].tiles:tilePuts;
            const auto& leafRows=k<slices?packs[k].leaves:leafPuts;
            const int base=k<slices?joints[k].list:0,leaf=k<slices?joints[k].leaves:0;
            const uint32_t shoot=k<slices?joints[k].shoots:0;
            for(int r=r0;r<r1;++r)for(auto q:tileRows[r]){q.piece.index+=base;tiles[q.bin].push_back(q.piece);}
            for(int r=l0;r<l1;++r)for(auto q:leafRows[r]){q.piece.index+=leaf;
                if(const uint32_t s=q.piece.mask>>16;s&&shoot)q.piece.mask=(q.piece.mask&65535u)|std::min(s+shoot,65535u)<<16;
                leafBin[q.bin].push_back(q.piece);}
        }
        arrangeTiles(size_t(r0)*columns,size_t(r1)*columns);
        arrangeLeaves(size_t(l0)*leafColumns,size_t(l1)*leafColumns);
    }
    // Any one thread: which plots the fans and low plants can reach.
    void joinPlots(const std::unique_ptr<Garden>* helper,int slices){
        for(int k=1;k<=slices;++k){
            const Garden& g=k<slices?*helper[k-1]:*this;
            const uint32_t from[3]={k<slices?joints[k].fans:0,k<slices?joints[k].sheds:0,k<slices?joints[k].sprigs:0};
            for(const auto& q:g.plotPuts){
                auto& to=*plots[q.plot];
                (q.kind==0?to.fans:q.kind==1?to.sheds:to.names).push_back(q.name+from[q.kind]);
            }
        }
    }
    // Any one thread: drops thrown up by the rapids the helpers met.
    void joinFalls(const std::unique_ptr<Garden>* helper,int slices,const Camera& c){
        for(int k=1;k<slices;++k)for(const auto& q:helper[k-1]->falls)
            cascade(q.site,q.base,q.dist,q.seed,c.preciseTime());
    }
    IN_SPROUT void sow(const Camera& c,const Frame& frame,const bool rings)
#ifdef PART_SPROUT
    {
        falls.clear();
        soilDisks.clear();soilCount=0;
        const float lens=coverLens(c);struct Looks {float& v;~Looks(){v=1.f;}} looks_{lensed};lensed=lens;
        if(planting.rests(*this,c)){
            for(const auto& plant:plants)shoot(plant,c);
            measureSoil(frame);
            stress=lastStress;
            return;
        }
        const GroundLoan ground_(*this,c,slice<0);
        planting.index=-1;
        plants.clear();stocked.clear();
        litterRoots.clear();cradles.clear();verges.clear();
        bool retain=true;
        sun=ephemeris::enabled()?shadeworld::solar.single():unit({-.82f,.34f,-.085f});
        radialUp=frame.up;
        daylight=.094f+.906f*smooth1((dot3(radialUp,sun)+.21f)/.374f)*shadeworld::displayGain();
        Camera local=c;
        local.pos={};
        const double R=planets[body][0]*1.e6;
        double eye[3]={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
        const double d=std::sqrt(eye[0]*eye[0]+eye[1]*eye[1]+eye[2]*eye[2]);
        const int axis=std::abs(eye[0])>std::abs(eye[1])?(std::abs(eye[0])>std::abs(eye[2])?0:2):
                       (std::abs(eye[1])>std::abs(eye[2])?1:2);
        int a=(axis+1)%3,b=(axis+2)%3;
        const SeedView rays(*this,frame);
        auto& ribbons=slice>0?bed->strips:strips;
        for(int layer=5;layer>=0;--layer){
            const double cell=sowCell(layer),range=sowRange(layer);
            if(!rings&&!coverFar(layer,layer+1))continue;
            if(frame.clearance>range*1.6f&&!coverFar(layer,layer+1))continue;
            // The broad root mat can migrate at most sqrt(3)*1.361
            // cells before the final grounded test. Include the .41
            // radial shell and the fractional outer cell.
            int count=sowCount(body,layer);
            int i0=int(std::floor(eye[a]*R/(d*cell))),j0=int(std::floor(eye[b]*R/(d*cell)));
            auto sowRow=[&](Ribbon& row,const int axis,const int a,const int b,const int j,const int lo,const int hi,const uint32_t shown){
                const Stock* held=nullptr;
                for(auto& record:row.plants){
                    if(record.i<lo||record.i>hi||(record.seeded&&record.site.zone<0))continue;
                    if(shown&&!(shown>>(record.i-row.start)&1u))continue;
                    int index[3];index[a]=record.i;index[b]=j;index[axis]=record.k;
                    const double* dir=record.dir;
                    Dice dice=record.dice;
                    auto relative=[&](double alt){
                        return Vec{float(dir[0]*(R+alt)-eye[0]),float(dir[1]*(R+alt)-eye[1]),float(dir[2]*(R+alt)-eye[2])};
                    };
                    float pad=layer==5?3.14f:layer==3?.56f:layer==4?2.86f:layer==0?.72f:layer==1?1.4f:3.2f;
                    // Asked for every root, also one that another view surveyed:
                    // what is planted never depends on who looked before.
                    if(!shown&&rays.lost(relative(frame.level),dir,frame.level,layer,float(range),pad,dice))continue;
                    float survival=dice();
                    if(!record.seeded){
                        record.site=Seedbeds::get(index,dir,layer,survival,dice.h);
                        record.seeded=true;
                        if(record.site.zone>=0.f&&record.site.zone<2.f&&(layer>=3||record.site.shore==0.f)&&
                           !civ::growth().empty()&&civ::growth().near(dir,6.)){
                            Verge z;
                            if(along(z,dir,R+record.site.height,record.site,layer,dice)){
                                row.fences.push_back(z);
                                record.space=uint8_t(row.fences.size());
                            }
                        }
                    }
                    const auto& site=record.site;
                    if(site.zone<0)continue;
                    float zone=site.zone,marsh=site.marsh;
                    stress=site.aridity;
                    double elevation=site.height;
                    Vec base=relative(elevation);
                    const float real=std::sqrt(dot3(base,base)),dist=real*lens;
                    const double reach=body==0&&zone<2.f?plantReach(c,layer):range;
                    if(dist>=reach||(shown?real<range:real>=range)||(shown&&zone>=2.f))continue;
                    const float share=shown?cellShare(c,cell,base,site.up,site.slope,real,float(range)):1.f;
                    if(!(share>0.f))continue;
                    unsigned foot=layer<3?~0u:unsigned(litterRoots.size());
                    unsigned fence=~0u;
                    if(record.space){
                        fence=unsigned(verges.size());
                        verges.push_back(row.fences[record.space-1]);
                    }
                    if(layer<3&&zone<2.f&&site.shore==0.f&&stress>.012f&&Colony::enabled()&&
                       dist<(layer==2?34.:layer==1?18.:9.8)){
                        // Zero means unsurveyed, one an ordinary root.
                        // A survey depends on seed and ground position
                        // only. Recycle it with the matching strip.
                        if(!record.footing){
                            record.footing=1;
                            Dice cohort=dice;
                            float size=shootSize(cohort,zone,stress,layer);
                            if(Caudex::needsBed(site.up,zone,marsh,stress,site.patchiness,
                                heath::unpack(site.pigment),cohort.h,layer,float(elevation))){
                                size*=plantHabit::stature(plantHabit::cold(site.up,site.height),layer);
                                record.footing=uint16_t(2+row.beds.size());
                                if(record.space)size=std::min(size,verges[fence].radius);
                                row.beds.push_back(Caudex::seat(site.up,site.slope,dir,R+elevation,size));
                            }
                        }
                        if(record.footing>1){
                            foot=unsigned(cradles.size());
                            cradles.push_back(row.beds[record.footing-2]);
                        }
                    }
                    if(layer==3&&contactResolved(dist)){
                        double level=R+elevation;
                        litterRoots.push_back({dir[0]*level,dir[1]*level,dir[2]*level});
                    }
                    Germ plant{site,record.dice.h,base,dice,dist,pad,reach,layer,foot,fence};plant.share=share;
                    if(!row.stocks)row.stocks.reset(new Stock[row.plants.size()]);
                    Stock* kept=row.stocks.get()+(&record-row.plants.data());
                    if(body==0&&layer>=3){
                        for(int k=0;k<3;++k)plant.dir[k]=dir[k];
                        plant.radius=R+elevation;
                    }
                    shoot(plant,c,{},-1.,kept);
                    if(retain){
                        if(plants.size()<12288){
                            plant.stock=kept;
                            if(held!=row.stocks.get()){held=row.stocks.get();stocked.push_back(row.stocks);}
                            plants.push_back(plant);
                        }else retain=false;
                    }
                }
            };
            if(rings&&!(frame.clearance>range*1.6f)){
            const int span=8*shards,rows=2*count+1,blocks=rows/span+2;
            auto& cache=ribbons[layer];
            if(cache.size()!=size_t(rows*blocks))cache.resize(rows*blocks);
            int key=axis*100+10*shards+shard+(eye[axis]<0?1000:0);
            int lo=i0-count,hi=i0+count;
            int start=lo-((lo%span)+span)%span;
            for(int j=j0-count;j<=j0+count;j++)if(slice<0||cuts->owner[layer][j-(j0-count)]==slice)for(int x0=start;x0<=hi;x0+=span){
                Ribbon& row=cache[(((j%rows)+rows)%rows)*blocks+((x0/span)%blocks+blocks)%blocks];
                if(row.key!=key||row.start!=x0||row.row!=j){
                    row.key=key;row.row=j;row.start=x0;
                    row.plants.clear();row.beds.clear();row.fences.clear();row.stocks.reset();
                    if(row.plants.capacity()<10)row.plants.reserve(10);
                    SeedShell::visit<false>(axis,a,b,eye[axis],R,cell,x0+shard,x0+span-1,shards,j,layer,body,
                        [&](const int* index,const double* dir,Dice dice,float){
                            row.plants.push_back({{dir[0],dir[1],dir[2]},index[a],index[axis],dice,false,0,0,{}});
                        });
                }
                sowRow(row,axis,a,b,j,lo,hi,0);
            }
            }
            // The order of sowing shows in single pixels. So the place in the whole list decides who sows a strip, not how many of them
            // this rectangle keeps, and every piece of the picture sows in the same order.
            if(coverFar(layer,layer+1))for(const auto& q:yard->strips[layer])if((slice<0||int((&q-yard->strips[layer].data())%sowSlices)==slice)&&coverHere(q,layer)){
                const int u=(q.axis+1)%3,v=(q.axis+2)%3;
                if(shards==4&&!(q.mask&(0x11111111u<<shard)))continue;
                // Keep the entire world row. Only the camera's current mask
                // decides which sites to survey and which plants to emit.
                GroundRows<Ribbon>::visit({q.key,layer,shard,shards},[&](Ribbon& row){
                    row.start=q.x0;row.row=q.j;
                    row.plants.reserve(8);
                    SeedShell::visit<false>(q.axis,u,v,q.back?-1.:1.,R,cell,q.x0+shard,q.x0+31,shards,q.j,layer,body,
                        [&](const int* index,const double* dir,Dice dice,float){
                            row.plants.push_back({{dir[0],dir[1],dir[2]},index[u],index[q.axis],dice,false,0,0,{}});
                        });
                },[&](Ribbon& row){sowRow(row,q.axis,u,v,q.j,q.x0,q.x0+31,q.mask);});
            }
        }
        measureSoil(frame);
        if(retain){planting.set(*this,c);lastStress=stress;}
    }
#else
    ;
#endif
    #include "garden-shards.hpp"
    inline void drawLeaves(int x,int y,F lanes,V d,V& color,F& depth,unsigned leavesHere=~0u,unsigned distantHere=0u,bool woody=false,int turn=0)const{
        if(leavesHere==~0u)leavesHere=(1u<<nParts)-1;
        if(!(leavesHere|distantHere))return;
        int bin=leafAt(x>>4,y/8);
        const uint32_t packet=1u<<((x&15)+(y&7));
        const F column=x+lanes*.5f;
        const F xx=column-.5f*view.w,cosRay=dot(d,V(view.forward));
        const float yy=y+.5f-.5f*view.h;
        F inverse=1.e-6f/hi(cosRay*depth,1.e-12f),original=inverse;
        Cutout edge{inverse,1.f,color*color,foliage::flux.visible,foliage::flux.moment};
        F within=depth;
        if(woody)edge.branch=&within;
        RibbonHits ribbons;
        if(woody||foliage::branchLight.active){
            ribbons.cosRay=cosRay;ribbons.solid=&edge.solid;ribbons.branch=edge.branch;
            edge.ribbons=&ribbons;
        }
        // What stands in front of all leaves of this pass, and the shoots already laid.
        F wall=original;
        if(foliage::branchLight.active)closeCover(foliage::branchLight,cosRay,wall);
        edge.solid=wall;
        auto paint=[&](const Garden& patch,const std::vector<LeafFragment>& group,const Pages<Leaf>& tissue,const uint32_t* owners){
            if(group.empty()||(woody&&patch.shoots.empty()))return;

            const Shoot* current=nullptr;
            auto close=[&]{
                if(!current)return;
                if(ribbons.lanes)ribbons.flush(patch,d);
                foliage::branchLight.join(current,foliage::leafLight,current->visible,depth);
                if(foliage::branchLight.active)closeCover(foliage::branchLight,cosRay,wall);
            };
            const size_t count=group.size();
            for(size_t at=0;at<count;++at){
                const auto fragment=group[at];
                if(!(fragment.mask&packet))continue;
                uint32_t index=fragment.mask>>16;
                if((index!=0)!=woody)continue;
                // Hidden by what is already laid in front: not even loaded.
                // Only the rays inside its outline count, not the whole packet.
                const F order(fragment.order);
                const unsigned cells=unsigned(fragment.cells[y&7])>>(x&15);
                if(!(unsigned(wall<order)&cells)){if(!woody&&patch.arranged&&all(wall>order))break;continue;}
                if(at+2<count&&(group[at+2].mask&packet)){
                    const char* next=reinterpret_cast<const char*>(&tissue[group[at+2].index]);
                    for(int line=0;line<256;line+=64)_mm_prefetch(next+line,_MM_HINT_T0);
                }
                if(woody){
                    if(owners)index=owners[index-1]+1;
                    else if(index==65535u){
                        auto next=std::upper_bound(patch.shoots.begin(),patch.shoots.end(),fragment.index,
                            [](int i,const Shoot& j){return i<j.first;});
                        index=uint32_t(next-patch.shoots.begin());
                    }
                    const Shoot* shoot=&patch.shoots[index-1];
                    // First the shoots that are leaves alone. One that still
                    // shares its cover with a card is joined to it later.
                    if(turn&&(shoot->visible>=1.f)!=(turn==1))continue;
                    if(current!=shoot){
                        close();
                        current=shoot;
                        foliage::leafLight.begin();
                        within=depth;
                        edge.solid=hi(wall,1.e-6f/hi(cosRay*within,1.e-12f));
                        edge.expand=1.f/std::max(.000001f,shoot->visible);
                    }
                }
                if(!(unsigned(edge.solid<order)&cells)){if(!woody&&patch.arranged&&all(edge.solid>order))break;continue;}
                const auto& shape=tissue[fragment.index];
                drawLeaf(shape,xx,yy,column,color,inverse,d,cosRay,edge,patch,current);
            }
            if(ribbons.lanes)ribbons.flush(patch,d);
            close();
        };
        auto show=[&](const Garden& patch,int cell){
            paint(patch,patch.leafBin[cell],patch.leaves,nullptr);
            if(!(woody?patch.twigsAt(x>>4,y/8):patch.fansAt(x>>4,y/8)))return;
            if(const auto* plot=patch.plotAt(x,y))paint(patch,plot->at(x,y),plot->leaves,plot->owners.data());
        };
        for(unsigned bits=leavesHere;bits;bits&=bits-1)
            show(part(__builtin_ctz(bits)),bin);
        for(unsigned bits=distantHere;bits;bits&=bits-1){
            const auto& patch=part(__builtin_ctz(bits));
            const auto* block=patch.stands.seen(patch,x,y);
            if(!block||!block->hasResolved||!block->resolved->leafColumns)continue;
            show(*block->resolved,block->resolved->leafAt(x>>4,y/8));
        }
        depth=sel(inverse>original,1.e-6f/hi(cosRay*inverse,1.e-12f),depth);
    }
    // Avalanche blocks, frost pinnacles and draped powder. A crack hosts
    // several facets, with a coherent tilt and less regular minor fragments.
    // The base of each large satellite is re-evaluated in planet coordinates.
    void glacier(const Camera& c,const Frame& site,Vec base,float fade,float size,
                 float phase,Dice dice,float dist){
        Vec up=site.up,g{};
        for(const auto& part:site.layers)if(part.wavelengthMeters>.20f)g=add(g,part.gradient);
        g=step(g,up,-dot3(g,up));
        Vec normal=unit(diff(up,g));
        Vec east=unit(cross3(std::abs(normal.z)<.94f?Vec{0,0,1}:Vec{1,0,0},normal));
        Vec north=cross3(normal,east);
        auto spin=[&](float a){return add(scale(east,std::cos(a)),scale(north,std::sin(a)));};
        Vec wind=spin(phase);
        float type=dice();
        bool spire=type>.60f;
        bool ridge=!spire&&type>.22f;
        float reach=size*(spire?1.13f:ridge?.72f:.29f);
        float width=size*(spire?.391f:ridge?.68f:.514f);
        float sunHeight=dot3(normal,sun);
        Vec sunGround=step(sun,normal,-sunHeight);
        Vec axis=dot3(sunGround,sunGround)>.0001f?scale(unit(sunGround),-1.f):east;
        float shadow=reach*std::min(1.74f,.60f/std::max(.18f,sunHeight));
        float illumination=daylight*smooth1((sunHeight+.08f)*2.56f);
        addBlade(c,base,normal,width,width,fade*.56f,type,-1);
        if(illumination>.005f)addBlade(c,step(base,axis,.54f*shadow),axis,
                    width*.93f,shadow,fade*illumination,type,-3);
        // Keep the powder slightly inside the bed, including on steep
        // slopes. The snow is a true volume with a filtered edge.
        float powder=fade*smooth1((57.f-dist)/24.f);
        if(powder>.001f){
            Vec p=step(step(base,wind,size*.18f),normal,-size*.084f);
            float drift=width*(.69f+.31f*dice());
            addBlade(c,p,normal,drift,size*(.151f+.076f*dice()),powder,type,8);
        }else{dice();dice();}
        int n=spire?3+int(dice()*5):ridge?2+int(dice()*4):1+int(dice()*3);
        for(int j=0;j<n;j++){
            float extent=dice(),az=phase+float(j)*2.39996323f+.57f*dice();
            Vec radial=spin(az);
            float bias=.2f+.8f*(1.f-float(j)/n);
            float drift=j==0?0.f:size*(.039f+.036f*j)*(.47f+.82f*dice());
            Vec foot=step(base,radial,drift);
            if(drift>.145f && dist<73.f){
                Frame under;
                under.init(4,c.nearEye[0]+foot.x*1.e-6,c.nearEye[1]+foot.y*1.e-6,c.nearEye[2]+foot.z*1.e-6);
                foot=step(foot,under.up,-under.clearance*smooth1((73.f-dist)/17.f));
            }
            Vec tilt=unit(step(step(blend(up,normal,.71f),wind,spire?.18f:.52f),radial,
                               .11f+float(j)*.077f+extent*.27f));
            float length=std::min(.76f,reach*bias*(.447f+.381f*extent));
            float radius=width*bias*(.32f+.352f*dice());
            float seed=dice();
            float weight=fade*(j==0?1.f:smooth1((74.f-dist)/28.f));
            if(weight<.003f)continue;
            Vec center=step(foot,tilt,.31f*length);
            addBlade(c,center,tilt,radius,length,weight,seed,4);
        }
    }

    // Three nested bands of frost-shattered angular blocks. A large
    // outcrop gets individually grounded spalls rather than a scaled
    // duplicate. Smaller stones accumulate on the strand and crater floor.
    struct TalusSite {
        Address key{};
        Vec up,ground;
        double elevation{-1};
        float shore,thermal,size,riverWet;
        bool coral=false,nearOpening=false;
        uint32_t detritus=0;
        float gravel=0.f,depth=0.f;int rock=-1;
        bool known=false;float round=0.f;int more=0;      // the land is known step by step: stones.hpp says what lies here
        Vec current{};float drop=0;bool lava=false;
    };
    #include "stone-light.hpp"
    #include "river-bottom.hpp"
    #include "stone-view.hpp"
    std::vector<StoneView> horizons;
    struct BoulderPass {
        FixedView key;
        Pages<Blade> blades;
        decltype(rocks) wakes;
        decltype(cones) gaps;
        decltype(immersed) submergedStones;
        std::vector<std::pair<int,Fragment>> pieces;
    } talusView;
    void stonesInView(const Camera& c,const Frame& f){
        const bool rings=!DeepFloor::absent(f)&&f.clearance<=283.f;
        if(!rings&&!coverFar(6,11)&&(DeepFloor::absent(f)||body==0))return;
        auto& m=talusView;
        if(m.key.same(*this,c)){
            list=m.blades;rocks=m.wakes;cones=m.gaps;immersed=m.submergedStones;
            for(const auto& item:m.pieces)tiles[item.first].push_back(item.second);
            return;
        }
        // The negative-eight fragments index this same projection's
        // physical sky hulls. Clear them only on a fresh projection.
        horizons.clear();
        talus(c,f,rings||body!=0);
        m.key.index=-1;
        if(list.size()>8192||rocks.size()>4096)return;
        size_t count=0;
        for(const auto& box:tiles)count+=box.size();
        if(count>32768)return;
        m.blades=list;m.wakes=rocks;m.gaps=cones;m.submergedStones=immersed;
        m.pieces.clear();m.pieces.reserve(count);
        for(int i=0;i<int(tiles.size());i++)
            for(const auto& item:tiles[i])m.pieces.emplace_back(i,item);
        m.key.set(*this,c);
    }
    // The same where the land is known: every size in its own share, one stone at a seed.
    static bool rest(TalusSite& site,const stones::Bed& land,int layer,double cell,const double* dir,float age,float onset){
        const double R=planets[0][0]*1.e6;const auto lot=stones::lot(land,.9f*(layer?float(stoneCell(layer-1)):.09f),.9f*float(cell),age);
        const float chance=std::min(.92f,lot.count*float(cell*cell));
        if(onset>chance*std::exp(-2.f*land.earth/std::max(.01f,lot.width)))return false;
        Frame sample;sample.atSite(0,dir[0],dir[1],dir[2]);
        // Use the same wind-sculpted drift as the ray and the root
        // asking whether a stone stands between them.
        const auto bed=snow::deposit(sample);
        const float packed=bed.blend(land.snow,bed.depth);
        if(lot.width<1.2f*packed)return false;
        const double elevation=sample.scalarHeight*1.e6;const float size=.5f*lot.width;
        if(::peri::landsheet::openSand(sample.landSheet)>.5f)return false;      // the waves keep their beach clean
        if(elevation+sample.bedOffset<7790.012||civ::growth().occupied(dir,R+elevation,2.6f*size,1.))return false;
        if(opencut::gone(0,dir[0]*(R+elevation),dir[1]*(R+elevation),dir[2]*(R+elevation),size,&site.nearOpening))return false;
        site.known=true;site.round=land.round;{const float left=std::min(3.f,lot.count*float(cell*cell)/chance-1.f),part=onset/chance*37.f;site.more=int(left+part-std::floor(part));}site.rock=stones::OWN+stones::rockOf(land,onset/chance);site.gravel=0.f;site.coral=site.lava=false;
        site.elevation=elevation;site.size=size;site.depth=clastDepth(sample)+.6f*packed;site.shore=site.riverWet=site.drop=0.f;site.thermal=.5f;site.current={};
        site.detritus=detritusAt(sample,biomassAt(sample),0.f);site.up=sample.up;site.ground=unit(step(sample.up,land.slope,-1.f));
        return true;
    }
    // How a stone lies: flat on the ground, a little askew. Where the land is known, a river has laid it like a roof tile, against the one before it, its flat side turned upstream.
    static Vec laid(const TalusSite& site,Vec side,float askew){
        if(!site.known)return unit(step(site.ground,side,askew*.787f));
        const Vec down=step(site.ground,site.up,-dot3(site.ground,site.up));const float steep=std::sqrt(dot3(down,down));
        return unit(step(step(site.ground,side,askew*(.787f-.45f*site.round)),down,-.45f*site.round/std::max(.01f,steep)));
    }
    // Whether a stone lies at this seed and which: a function of the place alone, asked by talus() and by every root near it.
    static bool settle(TalusSite& site,int body,int layer,double cell,const double* dir,float age,float onset,bool blocks){
        const double R=planets[body][0]*1.e6;const bool moon=body==2,volcanic=body==3;
                        if(body==0&&::peri::landsheet::on()){
                            const auto land=stones::bed(dir[0]*R,dir[1]*R,dir[2]*R);
                            if(land.inside>.5f)return rest(site,land,layer,cell,dir,age,onset);
                        }
                        float foot=blocks?::peri::geo::canyonstrata::foot(dir,R):0.f;
                        if(layer>2&&onset>.8f*foot)return false;
                        Frame sample;
                        sample.atSite(body,dir[0],dir[1],dir[2]);
                        if(blocks)foot=std::max(foot,sample.steps.rubble);
                        const float river=sample.riverCover*smooth1(1.f-std::abs(sample.riverMargin)*.173f);
                        if(sample.riverWet>.15f&&sample.riverMargin<-(layer==2?4.7f:layer==1?.87f:.062f))return false;
                        double elevation=sample.scalarHeight*1.e6;
                        if(!moon&&!volcanic&&elevation+sample.bedOffset<7790.012)return false;
                        float shore=(moon||volcanic)?0.f:std::max(river,smooth1(float(7807.-elevation)*.078f));
                        float zone=biomassAt(sample);
                        float chance=moon?.248f+.415f*zone:.067f+.183f*(1.f-zone)+shore*.394f;
                        float thermal=std::clamp(.45f+.00066f*(8300.f-sample.level),0.f,1.f);
                        if(volcanic)chance=.23f+.31f*zone-.084f*thermal;
                        if(body==0)chance=cover::pebbles(dir,shore,chance,std::min(layer,2));
                        if(blocks)chance=layer>2?.8f*foot:std::max(chance,.62f*foot);
                        if(blocks&&layer<3&&chance>0){const auto land=::peri::geo::canyonstrata::ground(dir);chance*=1.f-::peri::geo::canyonstrata::ramp((land.slope-.75f)/.40f);}
                        if(sample.desert.q)chance*=1.f-sample.desert.over;
                        site.gravel=0;
                        if(body==0&&sample.riverCover>.09f&&sample.level>7790.47f){
                            const float slope2=dot3(sample.riverSlope,sample.riverSlope);
                            const float shelf=smooth1((slope2-.245f)*1.13f);
                            float cracks=smooth1(.698f+.832f*sample.layers[10].origin-
                                                 .368f*sample.layers[9].origin+.48f*sample.layers[11].origin);
                            // Shields threshold. Bed drag at flood stage
                            // determines which stones are still immobile.
                            float speed2=dot3(sample.riverCourse,sample.riverCourse);
                            float critical=(.0118f/(.047f*1.65f*9.81f))*speed2;
                            float diameter=float(cell)*(.174f+.394f*age*age);
                            if(sample.riverWet>.23f&&diameter<critical)return false;
                            float still=smooth1((diameter-critical)*11.8f);
                            site.gravel=river*(1.f-shelf)*(.38f+.62f*cracks)*
                                ((1.f-sample.riverWet)+still*sample.riverWet);
                            chance=std::max(chance,.879f*site.gravel*(dunes::enabled()&&sample.desert.q?1.f-sample.desert.over:1.f));
                        }
                        site.coral=false;
                        if(body==0&&biosphere::islandLife){       // on a coral beach lies little, and it is pale broken coral
                            float isle[3];site.coral=biosphere::islandLife(dir[0],dir[1],dir[2],isle)&&isle[2]<5.f&&!biosphere::islandCool;
                            if(site.coral)chance*=layer==2?.10f:layer==1?.22f:.45f;
                        }
                        const float steep_=body==0?cover::crag(dir):-1.f;
                        if(steep_>=0.f){
                            const float heap=cover::bend(.02f,.24f,sample.layers[11].origin+.481f*sample.layers[9].origin+.333f*sample.layers[12].origin);
                            site.coral=false;chance=(.006f+.62f*heap)*(.12f+.88f*cover::bend(.22f,.50f,steep_))*(1.f-cover::bend(.80f,1.10f,steep_));
                            if(sample.desert.q)chance*=1.f-sample.desert.over;
                        }
                        if(body==0&&!site.coral&&steep_<0.f&&warmcoast::on()&&elevation<7795.6){      // the same on every warm sand coast
                            const double lat=biosphere::latitude(dir[0],dir[1],dir[2]);const float sandy=warmcoast::share(lat*lat)*(1.f-river);
                            if(sandy>.5f){site.coral=true;chance*=layer==2?.12f:layer==1?.25f:.45f;}
                        }
                        if(onset>chance)return false;
                        if(body==0){
                            site.detritus=detritusAt(sample,zone,site.gravel);
                        }
                        float size=float(cell)*(layer>2?.055f+.20f*age*age*age:layer==2?.061f+.191f*age*age:
                                              layer==1?.043f+.147f*age*age:.037f+.109f*age*age);
                        size*=moon?1.15f:volcanic?1.07f:.72f+.24f*shore+.37f*river;
                        size*=1.f+.25f*site.gravel;
                        if(site.coral)size*=.55f;
                        if(body==0&&civ::growth().occupied(dir,R+elevation,2.6f*size,1.))return false;
                        if(opencut::gone(body,dir[0]*(R+elevation),dir[1]*(R+elevation),dir[2]*(R+elevation),size,&site.nearOpening))return false;
                        Vec up=sample.up;
                        Vec slope{};
                        for(const auto& part:sample.layers)if(part.wavelengthMeters>size*.33f)slope=add(slope,part.gradient);
                        if(sample.riverCover>0)slope=add(scale(slope,1.f-sample.riverCover),sample.riverSlope);
                        slope=step(slope,up,-dot3(up,slope));
                        // A loose stone cannot rest in the falling sheet
                        // or balance on steeper than a talus bank.
                        if(body==0&&sample.riverCover>.055f&&(sample.riverJet>1.f||dot3(slope,slope)>1.23f))return false;
                        Vec ground=unit(step(up,slope,-.76f));
                        site.rock=blocks&&foot>.02f?::peri::geo::canyonstrata::source(sample,dir,R,elevation):-1;
                        site.elevation=elevation;site.size=size;site.thermal=thermal;
                        site.depth=body==0?clastDepth(sample):0.f;
                        if(sample.riverWet>.23f){
                            site.current=step(sample.riverCourse,up,-dot3(up,sample.riverCourse));
                            site.drop=-dot3(sample.riverSlope,site.current);
                        }
                        site.lava=body==0&&volcano::enabled()&&volcano::share(0,planets[0][0]*1.e6,dir)>.4f;if(site.lava){site.coral=false;site.rock=-1;}
                        site.shore=shore;site.riverWet=sample.riverWet;site.up=up;site.ground=ground;
        return true;
    }
    // The projected stone and the root exclusion query use the same
    // planet-fixed seed. Keep accepted and empty sites across views.
    // The hash only selects a bucket. Match all three cell coordinates
    // and the layer before reusing a result on the home planet.
    static bool homeStone(TalusSite& out,const int* index,uint32_t hash,int layer,double cell,
                          const double* dir,float age,float onset,bool blocks){
        struct Pair {TalusSite first{},second{};};
        struct Page {std::mutex guard;std::unique_ptr<Pair[]> slots;};
        static Page pages[512];
        auto& page=pages[hash&511u];
        std::unique_lock<std::mutex> hold(page.guard);
        if(!page.slots)page.slots=std::make_unique<Pair[]>(32);
        auto& pair=page.slots[(hash>>9)&31u];
        if(pair.first.key.matches(index,layer))out=pair.first;
        else if(pair.second.key.matches(index,layer))out=pair.second;
        else{
            TalusSite found{};
            found.key={index[0],index[1],index[2],layer};
            hold.unlock();
            if(!settle(found,0,layer,cell,dir,age,onset,blocks))found.elevation=-1.;
            hold.lock();
            if(!pair.first.key.matches(index,layer)&&!pair.second.key.matches(index,layer)){
                pair.second=pair.first;
                pair.first=found;
            }
            out=found;
        }
        return out.elevation>=0.;
    }
    // A dense rooted field can ask for the same neighbouring stone
    // columns thousands of times. Their addresses are fixed. Cache only
    // the undecided seed list, including its original random draw.
    // Elevation, ecological admission, excavations and the actual prism
    // are still decided from the current root and world below.
    struct StoneColumns {
        struct Seed{
            int key[3];
            double direction[3];
            Dice dice;
            float onset;
        };
        struct Patch{
            int i=0,j=0,face=-1;
            std::vector<Seed> roots;
        };
        static const std::vector<Seed>& at(int axis,int a,int b,double eye,double R,double cell,int i,int j,int layer){
            static thread_local Patch rows[5][128];
            auto& cellRoots=rows[layer][(unsigned(i)+37u*unsigned(j))&127u];
            const int face=2*axis+(eye<0.);
            if(cellRoots.i==i&&cellRoots.j==j&&cellRoots.face==face)return cellRoots.roots;
            cellRoots.i=i;cellRoots.j=j;cellRoots.face=face;
            auto& out=cellRoots.roots;
            out.clear();
            const double x=(double(i)+.5)*cell,y=(double(j)+.5)*cell;
            // Each receiver is within half a projected cell in either
            // chart coordinate. The largest admissible radius below
            // is .46 cells, times the 2.5 distance bound, in any layer.
            const double pad=1.66*cell;
            for(int t=j-2;t<=j+2;t++)
                SeedShell::visit<true>(axis,a,b,eye,R,cell,i-2,i+2,1,t,layer,0,
                    [&](const int* index,const double* d,Dice dice,float onset){
                        if(std::abs(x-R*d[a])>pad||std::abs(y-R*d[b])>pad)return;
                        out.push_back({{index[0],index[1],index[2]},{d[0],d[1],d[2]},dice,onset});
                    });
            return out;
        }
    };
    // Is there a stone on this place of the home planet? Draws in the order of talus(), outline as prism() draws it. Nothing grows under a stone.
    static bool stoneOver(const double* at){
        const bool blocks=::peri::geo::canyonstrata::blocks();const double R=planets[0][0]*1.e6;
        struct Known{TalusSite site;bool lies=false;};static thread_local std::vector<Known> known;if(known.empty())known.resize(1024);
        const int axis=std::abs(at[0])>std::abs(at[1])?(std::abs(at[0])>std::abs(at[2])?0:2):(std::abs(at[1])>std::abs(at[2])?1:2),a=(axis+1)%3,b=(axis+2)%3;
        const bool known_=::peri::landsheet::on()&&stones::bed(at[0]*R,at[1]*R,at[2]*R).inside>.5f;
        for(int layer=blocks&&::peri::geo::canyonstrata::blockLevel()>1?4:2;layer>=0;--layer){
            const double cell=stoneCell(layer);
            const int i0=int(std::floor(at[a]*R/cell)),j0=int(std::floor(at[b]*R/cell));
            for(const auto& seed:StoneColumns::at(axis,a,b,at[axis],R,cell,i0,j0,layer)){
                const auto* index=seed.key;
                const auto* dir=seed.direction;
                Dice dice=seed.dice;
                const float onset=seed.onset;
                const uint32_t slot=dice.h;const float age=dice();
                const float most=known_?.46f*float(cell):float(cell)*1.67f*(layer>2?.055f+.20f*age*age*age:layer==2?.061f+.191f*age*age:layer==1?.043f+.147f*age*age:.037f+.109f*age*age);
                Vec away{float((at[0]-dir[0])*R),float((at[1]-dir[1])*R),float((at[2]-dir[2])*R)};
                if(most<.03f||dot3(away,away)>6.25f*most*most)continue;
                auto& k=known[slot&1023u];
                if(!k.site.key.matches(index,layer)){
                    k.lies=homeStone(k.site,index,slot,layer,cell,dir,age,onset,blocks);
                }
                if(!k.lies)continue;
                const Vec up=k.site.up,east=unit(cross3(std::abs(up.y)<.96f?Vec{0,1,0}:Vec{1,0,0},up)),north=cross3(up,east);
                away=step(away,up,-dot3(away,up));
                const float phase=dice()*6.283185f,pigment=dice();int group=layer==2?3+int(4*dice()):1+int(2.31f*dice());if(k.site.known)group=1;
                for(int n=0;n<group;n++){
                    const float ang=phase+2.39996323f*n+(dice()-.5f)*.662f;const Vec side=add(scale(east,std::cos(ang)),scale(north,std::sin(ang)));
                    float r=k.site.size;Vec from=away;
                    if(n>0){from=step(away,side,-r*(.77f+1.21f*dice()));r*=.137f+.374f*dice();}
                    float tone=.55f*pigment+.45f*dice();if(k.site.coral)tone+=2.f;
                    dice();                                       // its height
                    const Vec tilt=laid(k.site,side,dice()-.5f);dice();
                    if(k.site.lava)tone+=3.f;
                    if(r<.03f)continue;
                    const float turn=tone*3.13f-.899f,f=1.f/(1.f+turn*turn);
                    Vec e=unit(cross3(tilt,Vec{.403f,-.684f,.718f})),m=cross3(tilt,e);e=scale(add(scale(e,1.f-turn*turn),scale(m,2.f*turn)),f);m=cross3(tilt,e);
                    const float u=dot3(from,e)/(.90f*r),v=dot3(from,m)/((.54f+.36f*std::min(1.f,tone))*r);
                    if(u*u+v*v<1.f)return true;
                }
            }
        }
        return false;
    }
    std::vector<TalusSite> stones;
    IN_GARDEN void talus(const Camera& c,const Frame& frame,const bool rings)
#ifdef PART_GARDEN
    {
        const float lens=coverLens(c);
        const bool blocks=body==0&&::peri::geo::canyonstrata::blocks();
        if(stones.empty())stones.resize(blocks?16384:2048);
        const double R=planets[body][0]*1.e6;
        double eye[3]={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
        const double d=std::sqrt(eye[0]*eye[0]+eye[1]*eye[1]+eye[2]*eye[2]);
        const int axis=std::abs(eye[0])>std::abs(eye[1])?(std::abs(eye[0])>std::abs(eye[2])?0:2):
                       (std::abs(eye[1])>std::abs(eye[2])?1:2);
        int a=(axis+1)%3,b=(axis+2)%3;
        bool moon=body==2,volcanic=body==3;
        for(int layer=blocks&&::peri::geo::canyonstrata::blockLevel()>1?4:2;layer>=0;--layer){
            double cell=stoneCell(layer);
            double range=stoneRange(layer,body==0&&frame.landSheet.inside>.5);
            const bool here=rings&&!(frame.clearance>range*1.73f);if(!here&&!coverFar(6+layer,7+layer))continue;
            int count=int(range/cell)+2;
            int i0=int(std::floor(eye[a]*R/(d*cell))),j0=int(std::floor(eye[b]*R/(d*cell)));
            const int start=i0-count+((shard-i0+count)&(shards-1));
            auto lay=[&](const int* index,const double* dir,Dice dice,float onset,const bool far,TalusSite* saved=nullptr){
                    if(body>=2&&terrace::weight(body,dir[0],dir[1],dir[2],2.*cell+1.)>.96)return;
                    auto relative=[&](double alt){
                        return Vec{float(dir[0]*(R+alt)-eye[0]),float(dir[1]*(R+alt)-eye[1]),float(dir[2]*(R+alt)-eye[2])};
                    };
                    Vec plane=relative(frame.level);
                    float z=dot3(plane,c.forward),x=dot3(plane,c.right),reach=float(cell*1.47+.94);
                    if(!far)if(z<-reach||std::abs(x)>z*c.tanHalf*float(c.w)/c.h+reach*1.84f)return;
                    const uint32_t hash=dice.h;
                    auto& site=saved?*saved:stones[hash&unsigned(stones.size()-1)];
                    float age=dice();
                    if(!site.key.matches(index,body*3+layer)){
                        if(body==0){
                            if(!homeStone(site,index,hash,layer,cell,dir,age,onset,blocks))return;
                        }else{
                            site.key={index[0],index[1],index[2],body*3+layer};
                            site.elevation=-1;
                            if(!settle(site,body,layer,cell,dir,age,onset,blocks))return;
                        }
                    }
                    if(site.elevation<0)return;
                    Vec base=relative(site.elevation);
                    float distance=std::sqrt(dot3(base,base));
                    if(distance*lens>=range||(far?distance<range:distance>=range))return;
                    const float share=far?cellShare(c,cell,base,site.up,step(site.up,site.ground,-1.f/std::max(.05f,dot3(site.up,site.ground))),distance,float(range)):1.f;
                    if(!(share>0.f))return;
                    float fade=smooth1(float((range-distance*lens)/(.429*range)))*share;
                    float size=site.size,shore=site.shore,thermal=site.thermal;
                    if(site.known){size*=fade;fade=1.f;}       // it sinks out of sight instead of turning to glass
                    Vec up=site.up,ground=site.ground;
                    Vec east=unit(cross3(std::abs(up.y)<.96f?Vec{0,1,0}:Vec{1,0,0},up));
                    Vec north=cross3(up,east);
                    float phase=dice()*6.283185f,pigment=dice();
                    int group=layer==2?3+int(4*dice()):1+int(2.31f*dice());if(site.known)group=1+site.more;
                    for(int k=0;k<group;k++){
                        float ang=phase+2.39996323f*k+(dice()-.5f)*.662f;
                        Vec side=add(scale(east,std::cos(ang)),scale(north,std::sin(ang)));
                        float column=site.depth,wet=site.riverWet,drop=site.drop;
                        Vec current=site.current;
                        Vec root=base;
                        float r=size;
                        if(k>0){
                            if(site.known){const float gap=dice();r*=.45f+.60f*dice();root=step(base,side,(size+r)*(.72f+.30f*gap));}      // as many as the law asks for beyond one at a seed: they lean on it
                            else{root=step(base,side,r*(.77f+1.21f*dice()));r*=.137f+.374f*dice();}
                            const double px=c.nearEye[0]+root.x*1.e-6,py=c.nearEye[1]+root.y*1.e-6,pz=c.nearEye[2]+root.z*1.e-6;
                            auto look=[&]{
                                Frame anchor;
                                anchor.atSite(body,px,py,pz);
                                return StoneSeat{anchor.riverCover,anchor.riverWet,anchor.clearance,
                                    body==0?clastDepth(anchor):-anchor.bedOffset,anchor.riverSlope,anchor.riverCourse};
                            };
                            const StoneSeat seat=body==0?surveyed<StoneSeat>(px,py,pz,look):look();
                            if(body==0&&seat.river>.055f&&dot3(seat.slope,seat.slope)>1.23f)continue;
                            column=site.known?site.depth:seat.column;
                            if(body==0){
                                wet=seat.wet;
                                if(wet>.23f){
                                    current=step(seat.course,up,-dot3(up,seat.course));
                                    drop=-dot3(seat.slope,current);
                                }
                            }
                            root=step(root,up,-seat.clearance-column);
                        }else if(column>0.f)root=step(root,up,-column);
                        float tone=.55f*pigment+.45f*dice();
                        if(site.coral)tone+=2.f;
                        float h=r*(.37f+.49f*dice());
                        Vec tilt=laid(site,side,dice()-.5f);
                        float direct=dot3(ground,sun);
                        float support=h*(.041f+.29f*dice()-.33f*wet)-(body==0?.34f*h*(1.f-std::min(1.f,wet)):0.f);      // widest at the ground, not above it: a block that lies there for long has sunk in
                        // A displaced fragment can cross a lip even when its
                        // parent is supported. Use its settled contact and
                        // radius after the last draw, before any wake or shadow.
                        if(site.nearOpening&&k&&opencut::gone(body,eye[0]+root.x,eye[1]+root.y,eye[2]+root.z,r))continue;
                        Vec center=step(root,tilt,support);
                        int material=moon?15:shore>.57f?16:14;
                        if(volcanic)material=(tone+.54f*thermal>1.16f)?17:18;
                        if(body==0&&wet>.23f&&distance*lens<54.f){
                            float speed=std::sqrt(dot3(current,current));
                            if(speed>.19f)clastWake(center,tilt,r,h,tone,up,current,speed,limit(drop/speed),
                                                  wet,column-support*dot3(tilt,up),fade,distance*lens,dice.h);
                        }
                        uint32_t source=site.detritus|uint32_t(.5f+31.f*std::clamp(wet,0.f,1.f));
                        if(body==0)immerse(center,tilt,r,h,tone,fade,column,wet,distance*lens,
                                           source|(material==16?0x80000000u:0u));
                        if(site.lava)tone+=3.f;            // basalt: the painter reads it from the seed
                        size_t first=list.size();
                        addBlade(view,center,tilt,r,h,fade,site.rock>=0&&material==14?tone+4.f*float(1+site.rock):tone,material);
                        if(body==0&&list.size()>first){list[first].rind=source;if(site.known)list[first].drought=site.round;}
                        if(body==0&&ephemeris::enabled()){
                            size_t before=list.size();
                            addBlade(view,center,ground,r*2.5f,r*2.5f,fade,float(horizons.size()),-8);
                            if(list.size()>before){horizons.emplace_back(tilt,ground,r,h,tone);if(site.known)horizons.back().brightest=1.10f;}
                        }else addBlade(view,root,up,r*1.49f,r*1.49f,fade,tone,-1);
                        if(body==0){
                            if(direct>-.11f)castStone(center,tilt,r,h,tone,fade,direct,sun,false);
                            if(ephemeris::enabled()&&shadeworld::companion()>0.f){
                                auto source=ephemeris::sun().amber;
                                Vec red={float(source.x),float(source.y),float(source.z)};
                                float warm=dot3(ground,red);
                                if(warm>-.11f)castStone(center,tilt,r,h,tone,fade,warm,red,true);
                            }
                        }
                        else if(direct>-.11f){
                            float len=r*std::min(5.2f,.942f/std::max(.17f,direct));
                            Vec start=step(center,tilt,h*.39f);
                            addBlade(view,step(start,sun,-len*.44f),sun,r*.84f,len*.56f,
                                     fade*smooth1((direct+.11f)*4.7f),tone,-5);
                        }
                    }
                };
            if(here)for(int j=j0-count;j<=j0+count;++j){
                SeedShell::visit<true>(axis,a,b,eye[axis],R,cell,start,i0+count,shards,j,layer,body,
                [&](const int* i_,const double* d_,Dice s_,float o_){lay(i_,d_,s_,o_,false);});
            }
            if(coverFar(6+layer,7+layer))for(const auto& q:yard->strips[6+layer])if(coverHere(q,6+layer,3.2f+5.f*float(cell))){
                const int u=(q.axis+1)%3,v=(q.axis+2)%3;
                if(shards==4&&!(q.mask&(0x11111111u<<shard)))continue;
                // The other worlds have moving terrain. Keep their direct
                // survey and share only the fixed rock beds of this world.
                if(body!=0){
                    SeedShell::visit<true>(q.axis,u,v,q.back?-1.:1.,R,cell,q.x0+shard,q.x0+31,shards,q.j,layer,body,
                        [&](const int* i,const double* d,Dice s,float o){if(q.mask>>(i[u]-q.x0)&1u)lay(i,d,s,o,true);});
                    continue;
                }
                struct Stone {int index[3];double dir[3];Dice dice;float onset;TalusSite site;};
                using Row=std::vector<Stone>;
                GroundRows<Row>::visit({q.key,layer,shard,shards},[&](Row& row){
                    row.reserve(6);
                    SeedShell::visit<true>(q.axis,u,v,q.back?-1.:1.,R,cell,q.x0+shard,q.x0+31,shards,q.j,layer,body,
                        [&](const int* i,const double* d,Dice s,float o){
                            row.push_back({{i[0],i[1],i[2]},{d[0],d[1],d[2]},s,o,{}});
                        });
                },[&](Row& row){
                    for(auto& p:row)if(q.mask>>(p.index[u]-q.x0)&1u)lay(p.index,p.dir,p.dice,p.onset,true,&p.site);
                });
            }
        }
    }
#else
    ;
#endif
    std::unique_ptr<ShoreForest> lakeTrees;
    void prepareReservoir(const Camera& c,const Frame& f){
        // chart.empty bounds the nearest river, not a standing lake.
        // Include dry observers near the opposite bank using the
        // conservative 535 m pressure-support query.
        if(!f.chart.active||f.clearance>=137.f||f.id!=0){
            lakeTrees.reset();
            return;
        }
        const double* u=f.crust.xyz;
        double head=f.lakeStage;
        if(head<=0.||f.altitude>7790.+head+168.)
            head=basin::boundary(u[0],u[1],u[2],f.crust.evolved);
        if(head<=0.||f.altitude>7790.+head+168.){
            lakeTrees.reset();
            return;
        }
        if(!lakeTrees)lakeTrees=std::make_unique<ShoreForest>();
        auto& store=*lakeTrees;
        store.clear(smooth1((137.f-f.clearance)/48.f));
        store.up=f.up;
        const int ax=f.chart.face/2,a=(ax+1)%3,b=(ax+2)%3;
        const double eye[3]={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
        const double rescale=1.e7/std::sqrt(eye[0]*eye[0]+eye[1]*eye[1]+eye[2]*eye[2]);
        const int x0=int(std::floor(eye[a]*rescale/TreeRange::width));
        const int y0=int(std::floor(eye[b]*rescale/TreeRange::width));
        auto first=[](V t){return Vec{t.x.v[0],t.y.v[0],t.z.v[0]};};
        const auto top=first(key()),warm=first(sunlight());
        for(int j=y0-2;j<=y0+2;j++)for(int i=x0-2;i<=x0+2;i++){
            auto tile=TreeRange::local(ax,eye[ax]<0?-1:1,i,j,sun);
            Vec origin{float(tile->anchor[0]-eye[0]),float(tile->anchor[1]-eye[1]),float(tile->anchor[2]-eye[2])};
            for(const auto& q:tile->trees){
                if(q.bed)continue;
                Vec base=add(origin,q.base);
                float dist2=dot3(base,base);
                if(dist2>=165.f*165.f)continue;
                float fade=smooth1((165.f-std::sqrt(dist2))/52.f);
                // The unresolved crown is the same trunk-relative model
                // as the primary ray. Sample its current shared wind.
                int k=q.form;
                const auto& shape=CrownForms::moments(k,q.code,q.family);
                Vec center=step(base,q.axis,q.height*(q.pine?.639f:q.fan?.731f:.683f));
                center=step(center,q.bend,shape.x*q.spread);
                center=step(center,cross3(q.axis,q.bend),shape.z*q.spread);
                center=step(center,q.axis,shape.y*q.height);
                center=step(center,currentWind.sway(base,q.height,k),.538f);
                float r=q.spread*shape.r*(q.pine?.884f:1.f);
                float h=q.height*shape.h*(q.pine?.947f:1.f);
                const auto& leaf=bladeSense::types[k];
                Vec pigment=bladeSense::paint(k,q.hue,tile->stress(q,crownSeason),q.family);
                // One response to the sky and one to each stellar
                // direction, before the water receives their flux.
                Vec view=step(center,f.up,2.f*std::clamp(f.altitude-7790.f-float(head),0.f,137.f));
                view=scale(view,-1.f/std::sqrt(std::max(.0001f,dot3(view,view))));
                float tilt=dot3(q.axis,view);
                float peak=std::min(.953f,leaf.pole*leaf.pole),weight=peak*std::abs(tilt);
                float axis=weight/(weight+.5f*(1.f-peak));
                Vec a=scale(q.axis,tilt<0.f?-1.f:1.f);
                Vec normal=blend(scale(view,2.f/3.f),a,axis);
                auto tissue=foliage::tissue(V(pigment),F(std::clamp(dot3(normal,view),0.f,1.f)),F(0.f),F(.49f));
                Vec rho=first(tissue.reflected);
                Vec tau=scale(first(tissue.transmitted),.158f+.468f*leaf.sky*leaf.sky);
                auto response=[&](Vec sun){
                    const float mu=dot3(q.up,sun);
                    const float c=dot3(sun,view),v=c*c;
                    const float avg=.424413182f+v*(.217f+v*(-.006197724f+.031451209f*v));
                    const float magnitude=avg+(std::abs(dot3(a,sun))-avg)*axis;
                    const float gain=leaf.sky*std::clamp(leaf.mean+mu*(leaf.linear+mu*leaf.square),1.f-crownStar,1.f/(1.f-crownSky));
                    const float n=dot3(normal,sun);
                    return scale(add(scale(rho,std::max(0.f,magnitude+n)),scale(tau,std::max(0.f,magnitude-n))),.5f*gain);
                };
                store.emit(center,q.axis,r,h,shape.edgeOpacity,shape.topOpacity,
                           scale(add(rho,tau),leaf.sky),response(top),response(warm),fade,dot3(diff(center,base),q.up));
                Vec bark{.049f,.032f,.018f};
                store.emit(step(base,q.axis,.295f*q.height),q.axis,.77f*q.girth,.303f*q.height,
                           .95f,.882f,bark,scale(bark,.32f),scale(bark,.32f),fade,.295f*q.height);
            }
        }
        store.finish();
    }
    std::unique_ptr<RiverAtlas> riverImage;
    void prepareRiver(const Camera& c,const Frame& f){
        prepareReservoir(c,f);
        if(!f.chart.active||f.clearance>=131.f||f.chart.empty>=177.f){
            riverImage.reset();
            return;
        }
        if(!riverImage)riverImage=std::make_unique<RiverAtlas>();
        auto& image=*riverImage;
        image.clear(c,f);
        const int ax=f.chart.face/2,a=(ax+1)%3,b=(ax+2)%3;
        const double eye[3]={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
        const double scale=1.e7/std::sqrt(eye[0]*eye[0]+eye[1]*eye[1]+eye[2]*eye[2]);
        const int i0=int(std::floor(eye[a]*scale/TreeRange::width));
        const int j0=int(std::floor(eye[b]*scale/TreeRange::width));
        for(int j=j0-2;j<=j0+2;j++)for(int i=i0-2;i<=i0+2;i++){
            auto tile=TreeRange::local(ax,eye[ax]<0?-1:1,i,j,sun);
            Vec origin{float(tile->anchor[0]-eye[0]),float(tile->anchor[1]-eye[1]),float(tile->anchor[2]-eye[2])};
            for(const auto& q:tile->trees){
                Vec base=add(origin,q.base);
                Vec center=step(base,q.axis,q.height*(q.pine?.639f:q.fan?.731f:.683f));
                float r=q.spread*(q.pine?1.23f:q.fan?1.071f:1.12f);
                float h=q.height*(q.pine?.436f:q.fan?.332f:.372f);
                float strength=(.61f+.56f*q.hue+.163f*q.seed)*daylight;
                image.crown(center,r,h,strength,.85f+.36f*q.amount);
                image.crown(step(base,q.axis,q.height*.289f),.336f,h*.8f,.14f,.41f);
            }
        }
    }
    // Each geographic shard can prepare its ground and its trees in
    // parallel. When the fragments are consumed the ground still comes
    // first within a shard, exactly as with the single-pass builder.
    enum Layer { whole, ground, trees, rangeOnly };
    void arrangeTiles(size_t from,size_t to){
        std::vector<Fragment> solid,branches,clumps;
        for(size_t idx=from;idx<to;++idx){
            auto& bin=tiles[idx];
            solid.clear();branches.clear();clumps.clear();
            int head=0;
            for(auto i:bin){
                int kind=list[i.index].kind;
                if(kind<0)bin[head++]=i;
                else if(body==0&&kind>=9&&kind<14)branches.push_back(i);
                else if(body==0&&kind==grassStand)clumps.push_back(i);
                else solid.push_back(i);
            }
            shadows[idx]=head;
            if(body==0){
                frontFirst(branches);
                std::copy(branches.begin(),branches.end(),bin.begin()+head);
                head+=int(branches.size());
                branchEnd[idx]=head;
            }
            std::copy(solid.begin(),solid.end(),bin.begin()+head);
            if(body==0){
                // Clumps of grass last, the nearest first. They are
                // drawn behind the blades that may already hide them.
                head+=int(solid.size());
                standStart[idx]=head;
                std::sort(clumps.begin(),clumps.end(),[](const Fragment& a,const Fragment& b){
                    return a.distance<b.distance||(a.distance==b.distance&&a.index<b.index);});
                std::copy(clumps.begin(),clumps.end(),bin.begin()+head);
            }
        }
    }
    IN_GARDEN void init(const Camera& c,const Frame& frame,int partition=0,int partitions=1,Layer subset=whole,TreeRange* external=nullptr)
#ifdef PART_GARDEN
    {
        // A quiescent part from a shallow split can return as a full
        // single-pass survey after the eye climbs above the near layers.
        if(subset!=rangeOnly)foreground=false;
        fallReach=-1;if(late)late->any=false;
        collector.reset(c);
        brush.active=false;air={};dapple.retire();
        chartWidth=chartHeight=0;droplets=1;packed=0;
        nParts=1;shard=partition;shards=partitions;
        band=(frame.id==0||frame.id==2||frame.id==3)?gardenBand.clipped(c.h,c.w):GardenBand{0,c.h,0,c.w};
        clipTo(c);
        sprigs.clear();fans.clear();sheds.clear();
        view=c;view.pos={};body=frame.id;
        if(body==0)crownSeason=landplants::yearly(ephemeris::solarFrame(c).date(ephemeris::enabled()?c.preciseTime():0.));
        if(body==0)lens=GroveLens(frame);
        stress=dormancy=body==0?climate::annual().drought(frame.up):0.f;
        if(body==0&&ecology::ready()){
            auto g=ecology::region(frame.up.x,frame.up.y,frame.up.z);
            stress=dormancy=std::min(1.f,landplants::asleep(frame.up,biosphere::seasonal()?float(ecology::drought(g)):.329f*dormancy+.671f*float(ecology::drought(g))));
        }
        // Distant crowns need the same projection, meteorology and root
        // seed as a grove. They write disjoint storage. Give the worker
        // pool a separate job instead of queuing both on one busy core.
        if(subset==rangeOnly){
            radialUp=frame.up;
            sun=ephemeris::enabled()?shadeworld::solar.single():unit({-.82f,.34f,-.085f});
            daylight=.094f+.906f*smooth1((dot3(radialUp,sun)+.21f)/.374f)*shadeworld::displayGain();
            air=SurfaceAir::sample(c,frame);
            currentWind.begin(c,frame.up,air);
            external->init(*this,c,frame);
            return;
        }
        // The spherical page lookup adds at most 90 m toward the
        // eye or 20 m toward either sun. Its nine contributing tiles
        // are at most 1.5 chart cells away along each axis. Even on
        // the steepest usable chart this lifts to less than 370 m.
        // Include both offsets inside the seed test's 256 m padding
        // and another 384 m. This proof does not cover the separately
        // integrated ground pigment, the fine meadow or occupied nests.
        static_assert(TreeRange::width<=98.);
        barrenStand=body==0&&shard==0&&subset!=trees&&slice<=0&&
                     TreeRange::unseeded(frame,double(lens.reach())+384.);
        clearing={};
        if(!barrenStand&&body==0&&shard==0&&subset!=trees&&slice<=0)clearing.prepare(frame,c);
        GardenBand cells=body==0?band:GardenBand{0,c.h,0,c.w};
        const int cellCount=grid(cells,32,rowSize,columns,tileOrigin);
        streaming=false;
        if(slice<=0){
            tiles.resize(cellCount);
            for(auto& bin:tiles)bin.clear();
            if(slice==0){openStreams();streaming=false;}      // nothing of the last picture stays
        }else openStreams();
        list.clear();rocks.clear();cones.clear();immersed.clear();deposit.clear();
        boles.clear();logs.clear();projections.clear();sprays.clear();projecting=false;
        if(body==0||body==2||body==3){
            radialUp=frame.up;
            sun=ephemeris::enabled()?shadeworld::solar.single():unit({-.82f,.34f,-.085f});
            daylight=.094f+.906f*smooth1((dot3(radialUp,sun)+.21f)/.374f)*shadeworld::displayGain();
            if(subset!=trees)findCover(c,frame);else yard.reset();
            if(subset!=trees&&slice<=0&&(body!=0||frame.clearance<=283.f||coverFar(6,11)))stonesInView(c,frame);
            if(body==0){
                air=SurfaceAir::sample(c,frame);
                currentWind.begin(c,frame.up,air);
                if(slice>0){
                    if(subset==ground)meadow(c,frame);
                    else{
                        brush.hidden=false;brush.strength=0.f;
                        dapple.begin(c,frame,sun,air.shade);dapple.note();
                        clearRapids();
                        prepareLeaves();
                        focal=.5f*c.h/c.tanHalf;
                        groves(c,frame);
                    }
                    stands.active=stands.hasResolved=false;
                    return;
                }
                if(nearbyTree(c,frame)){
                    if(subset!=trees){meadow(c,frame);if(slice==0)openStreams();civBeds(c,frame);civVines(c,frame);}
                    else{
                        brush.hidden=false;brush.strength=0.f;
                        dapple.begin(c,frame,sun,air.shade);
                        if(slice==0)dapple.note();
                        clearRapids();
                        prepareLeaves();
                        focal=.5f*c.h/c.tanHalf;
                    }
                    if(subset!=ground){
                        groves(c,frame);
                        if(slice==0)openStreams();
                        if(shard==0)gliders(c);
                    }
                }
                else{
                    // A tall spray can enable the shared leaf grid on
                    // shard zero alone. Retire every former ground and
                    // tree list before that grid inspects the siblings.
                    clearRapids();
                    leaves.clear();shoots.clear();currentShoot=0;
                    leafColumns=0;
                    for(auto& q:plots)if(q)q->release();
                    const bool city=subset==whole&&civInSight(c);
                    if(city)civAlone(c,frame);
                    if(subset!=trees&&coverFar(0,6)){      // ground seen from high up, near enough through the lens
                        if(!leafColumns){clearRapids();prepareLeaves();}
                        focal=.5f*c.h/c.tanHalf;brush.active=brush.hidden=false;brush.strength=0.f;sow(c,frame,false);
                    }
                    static const bool mistHigh=[]{const char* q="1";return q&&*q=='1';}();
                    if(mistHigh&&subset!=trees&&shard==0&&bySize()){       // mist by its size on screen, from any height: put-spray-high.py
                        const bool had=leafColumns>0;
                        if(!had){clearRapids();prepareLeaves();}
                        focal=.5f*c.h/c.tanHalf;
                        beginLate(c);fallingWater(c,frame);surveySpray(c,frame,true);
                        if(!had&&spray.empty()&&plumes.empty()&&!(late&&late->any))leafColumns=0;
                    }
                    else if(subset!=trees)surveySpray(c,frame,city);
                }
                // A former whole-view slot can now be the ground half of a
                // split view. Its old projected branch tree has no live scope.
                if(subset==ground)stands.active=stands.hasResolved=stands.noted=false;
                else if(!external)stands.init(*this,c,frame);
                if(shard==0&&subset!=trees)prepareRiver(c,frame);
            }
            // Keep each tree's resolved wood and tissue in one optical
            // pass. An unrelated rock outside a pixel's cone must never
            // close the open part of its woody layer for neighbouring rays.
            if(slice==0)return;                  // sorted when the slices are joined
            shadows.resize(tiles.size());
            if(body==0){branchEnd.resize(tiles.size());standStart.resize(tiles.size());}
            arrangeTiles(0,tiles.size());
            arranged=false;if(body==0){arrangeLeaves();arranged=true;}
            return;
        }
        radialUp=frame.up;
        sun=ephemeris::enabled()?shadeworld::solar.single():unit({-.82f,.34f,-.085f});
        daylight=.094f+.906f*smooth1((dot3(radialUp,sun)+.21f)/.374f)*shadeworld::displayGain();
        Camera local=c;
        local.pos={};
        const double R=planets[body][0]*1.e6;
        double eye[3]={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
        const double d=std::sqrt(eye[0]*eye[0]+eye[1]*eye[1]+eye[2]*eye[2]);
        const int axis=std::abs(eye[0])>std::abs(eye[1])?(std::abs(eye[0])>std::abs(eye[2])?0:2):
                       (std::abs(eye[1])>std::abs(eye[2])?1:2);
        int a=(axis+1)%3,b=(axis+2)%3;
        const double cell=body==0?2.36:body==2?4.41:body==3?4.21:3.74;
        const double range=body==0?57.:91.;
        int count=int(range/cell)+2;
        int i0=int(std::floor(eye[a]*R/(d*cell))),j0=int(std::floor(eye[b]*R/(d*cell)));
        for(int j=j0-count;j<=j0+count;j++)for(int i=i0-count+((shard-i0+count)&(shards-1));i<=i0+count;i+=shards){
            int index[3];index[a]=i;index[b]=j;
            double da=(i+.5)*cell,db=(j+.5)*cell;
            double radial=std::sqrt(std::max(0.,R*R-da*da-db*db));
            int k0=int(std::floor(std::copysign(radial,eye[axis])/cell));
            for(int k=k0-2;k<=k0+2;k++){
                index[axis]=k;
                uint32_t h=mixBits(uint32_t(index[0])*pitchX+uint32_t(index[1])*pitchY+
                                   uint32_t(index[2])*pitchZ+uint32_t(45791*body));
                if((h&7u)>=(body==0?6u:4u))continue;
                auto rand=[&](){h=mixBits(h+2992727u);return float(h>>8)*(1.f/16777216.f);};
                double pos[3];
                for(int u=0;u<3;u++)pos[u]=cell*(index[u]+.5+(rand()-.5)*.81);
                double l=std::sqrt(pos[0]*pos[0]+pos[1]*pos[1]+pos[2]*pos[2]);
                if(std::abs(l-R)>.372*cell)continue;
                if(body>=2&&terrace::weight(body,pos[0]/l,pos[1]/l,pos[2]/l,4.)>.96)continue;
                double dir[3]={pos[0]/l,pos[1]/l,pos[2]/l};
                auto relative=[&](double alt){
                    return Vec{float(dir[0]*(R+alt)-eye[0]),float(dir[1]*(R+alt)-eye[1]),float(dir[2]*(R+alt)-eye[2])};
                };
                Vec near=relative(frame.level);
                if(dot3(near,c.forward)<-9 || dot3(near,near)>(range+6)*(range+6))continue;
                Frame site;
                site.init(body,dir[0],dir[1],dir[2]);
                if(site.riverWet>.15f)continue;
                if(const float sand=landsheet::openSand(site.landSheet);sand>0.f&&sand>rand())continue;
                if(body==0&&site.desert.q&&site.desert.rise>.02f&&site.riverCover<.5f)continue;
                if(dunes::enabled()&&!site.desert.keeps(uint32_t(int64_t(dir[0]*4.e9))*501125321u+uint32_t(int64_t(dir[1]*4.e9))*1136930381u+uint32_t(int64_t(dir[2]*4.e9)),dir[0],dir[1],dir[2],.035f))continue;
                double elevation=site.scalarHeight*1.e6;
                if(body==0 && elevation<7790.16)continue;
                Vec base=relative(elevation);
                float dist=std::sqrt(dot3(base,base));
                if(dist>=range || dot3(base,c.forward)<-1.6f)continue;
                float fade=smooth1(float((range-dist)/(.32*range)));
                Vec up=site.up,ref=std::abs(up.y)<.96f?Vec{0,1,0}:Vec{1,0,0};
                Vec east=unit(cross3(ref,up)),north=cross3(up,east);
                float n=rand(),type=rand(),phase=rand()*6.283185f;
                float size=body==0?.34f+1.23f*n*n:.29f+1.27f*n*n;
                if(body==4){glacier(local,site,base,fade,size,phase,Dice{h},dist);continue;}
                if(body==2)size*=.61f;
                if(body==0 && elevation<7850.)size*=.65f;
                int stems=body==0?5+int(rand()*5):body==2?1:4;
                addBlade(local,base,up,size*.72f,size*.72f,fade,type,-1);
                for(int m=0;m<stems;m++){
                    float a=phase+2.399963f*m;
                    Vec side=add(scale(east,std::cos(a)),scale(north,std::sin(a)));
                    float tilt=.11f+.18f*m+.17f*rand();
                    if(body!=0)tilt*=.42f;
                    Vec axis=unit(add(up,scale(side,tilt)));
                    float len=size*(.43f+.066f*rand())*(1-.073f*m);
                    float radius=size*(.071f+.037f*rand());
                    if(body==2){radius=size*.49f;len=size*.25f;}
                    if(body==3||body==4)radius*=1.76f;
                    Vec center=add(base,scale(axis,body==2?-.009f:len*.81f));
                    addBlade(local,center,axis,radius,len,fade,type,body==0?0:body);
                    if(body==0 && m==0 && type>.19f){
                        Vec head=add(center,scale(axis,len*.92f));
                        addBlade(local,head,axis,size*.073f,size*.117f,fade,type,5);
                    }
                }
            }
        }
    }
#else
    ;
#endif
    // A worker requests many disjoint scanline ranges of the same view.
    // The first callers build four disjoint pieces of the planet-fixed
    // scatter in parallel. There is deliberately no dependency on an
    // OpenMP team size. A single caller can finish all pieces on its own.
    static bool sameView(const Camera& a,const Camera& b){
        const auto av=a.motion(),bv=b.motion();
        return a.nearBody==b.nearBody &&
               (a.nearBody!=0||(av.x==bv.x && av.y==bv.y && av.z==bv.z)) &&
               ((a.nearBody!=0&&!ephemeris::enabled())||a.preciseTime()==b.preciseTime()) &&
               (!ephemeris::enabled()||ephemeris::solarFrame(a).date(a.preciseTime())==
                                        ephemeris::solarFrame(b).date(b.preciseTime())) &&
               a.w==b.w && a.h==b.h && a.tanHalf==b.tanHalf &&
               !std::memcmp(&a.forward,&b.forward,sizeof(Vec)*3) &&
               !std::memcmp(a.nearEye,b.nearEye,sizeof(a.nearEye));
    }
    bool matches(const Camera& c)const{return sameView(view,c);}
    // A close opaque foreground cannot receive a projection from the
    // far end of a narrow field. This is only a smaller preparation.
    // Every packet with greater or uncertain depth uses the full chart.
    bool foreground=false;
    static constexpr float nearLimit=2048.f;
    static bool shallow(const Camera& c,const Frame& f){
        static const bool enabled=[]{
            const char* v="1";
            return v&&v[0]=='1'&&!v[1];
        }();
        // A steep upward survey generally sees the sky. Skip the
        // speculative pass there, even though fallback is exact.
        return enabled&&c.nearBody==0&&dot3(c.forward,f.up)<.185f&&f.altitude>7791.f&&
               f.clearance>1.f&&f.clearance<=283.f&&c.h>=720&&
               c.tanHalf>.0004f&&c.tanHalf<.0625f;
    }
    static inline thread_local bool afloat=false;      // beds of a place at another world: no wild land below
    static int viewsKept(){static const int n=[]{const char* q=std::getenv("PERI_GARDEN_VIEWS");return q?std::clamp(std::atoi(q),1,64):4;}();return n;}
    static bool viewShared(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
    struct ViewTally {std::atomic<long long> asked{0},planted{0};~ViewTally(){if(std::getenv("PERI_GARDEN_COUNT"))std::fprintf(stderr,"GARDEN views: looked up %lld, planted %lld, places %d, shared %d\n",asked.load(),planted.load(),viewsKept(),int(viewShared()));}static ViewTally& get(){static ViewTally t;return t;}};
    // All pieces of a picture see the same plants. The rectangle of a piece only leaves out what cannot touch it.
    // So one set serves all pieces this process draws of the picture. It ends at the rectangle round those pieces: what other
    // machines draw is planted there. Without a known rectangle, or for a piece outside it, the set is that of the whole picture.
    struct WholeBand {
        GardenBand own=gardenBand;bool on;
        WholeBand(bool q,const Camera& c):on(q){
            if(!on)return;
            const auto r=::peri::colonies::workerFrame.cover(c.w,c.h);
            const GardenBand all{r.y0&~15,std::min(c.h,(r.y1+15)&~15),r.x0&~15,std::min(c.w,(r.x1+15)&~15)};      // whole leaf cells on every side
            gardenBand=holds(all,own.clipped(c.h,c.w))?all:GardenBand{};
        }
        ~WholeBand(){if(on)gardenBand=own;}
        WholeBand(const WholeBand&)=delete;
        WholeBand& operator=(const WholeBand&)=delete;
    };
    static bool holds(const GardenBand& a,const GardenBand& b){
        return a.first<=b.first&&a.last>=b.last&&a.left<=b.left&&a.right>=b.right;
    }
    IN_GARDEN static Garden* forCamera(const Camera& c,const Frame* frames,bool extension=false)
#ifdef PART_GARDEN
    {
        int id=c.nearBody;
        if(id<0 || id>=5 || id==1 || (id==0?!afloat&&TreeRange::above(frames[id],GroveLens(frames[id]).reach()):frames[id].clearance>104.f))return nullptr;
        if(id!=0&&id!=2){
            thread_local std::unique_ptr<Garden> ice;
            if(!ice)ice=std::make_unique<Garden>();
            // The same CPU worker can be reassigned to another clipped
            // strip of the same view. Only body 3 clips this local cache.
            if(!ice->matches(c)||(id==3&&!ice->band.same(gardenBand.clipped(c.h,c.w))))
                ice->init(c,frames[id]);
            return ice.get();
        }
        const WholeBand whole_(id==0&&viewShared(),c);
        const auto atmosphere=SurfaceAir::sample(c,frames[id]);
        struct View {
            uint64_t age=0;
            SurfaceAir local;
            Camera key{};
            bool limited=false;
            GardenBand y{};
            Garden parts[partsPerView*2];
            std::mutex guard;
            std::condition_variable done;
            Crew crew{guard,done,{},{}};
            // Three rounds of small jobs: grow, join, survey. Whoever is
            // free takes the next one.
            int round=0,next=0,completed=0,far=0,farDone=0;
            int planned=0;              // the rows of seeds: 0 not yet, 1 being weighed, 2 dealt out
            // Joining that starts while the last plants of other parts still
            // grow. A part is ready for it when all its own slices stand.
            struct Early {
                int grown[partsPerView*2]{};            // slices that stand, by part
                int joined[partsPerView*2]{},shade=0;   // 0 not yet, 1 being opened, 2 open
                int opening=0,done=0;
                bool rooted=false;                      // the part all others report to has its own slice
                bool taken[256]{};                      // jobs of the second round handed out in the first
            } early;
            SowCuts cuts;
            std::vector<std::unique_ptr<Garden>> helper[partsPerView*2];
            std::unique_ptr<GroundLoan> loan[partsPerView];
        };
        // Helpers are lent for the first two rounds of a picture only.
        struct Helpers {
            std::mutex guard;std::vector<std::unique_ptr<Garden>> idle[partsPerView*2*mostSlices];
            std::unique_ptr<Garden> take(int k){
                {std::lock_guard<std::mutex> hold(guard);if(!idle[k].empty()){auto g=std::move(idle[k].back());idle[k].pop_back();return g;}}
                return std::make_unique<Garden>();
            }
            void give(int k,std::unique_ptr<Garden> g){if(g){std::lock_guard<std::mutex> hold(guard);idle[k].push_back(std::move(g));}}
            static Helpers& get(){static Helpers h;return h;}
        };
        // At most four remembered flight views per CPU process. A busy
        // entry is immutable. A thread-local owner keeps its returned
        // pointer valid across every render interval of that camera.
        // A deeper packet must not retire the primary projection that
        // still owns the wind and river references for this work item.
        thread_local std::shared_ptr<View> primary,complete;
        auto& current=extension?complete:primary;
        const bool prefix=!extension&&id==0&&shallow(c,frames[0]);
        static std::mutex bank;
        static std::shared_ptr<View> cache[64];static uint64_t clock_=0;const int places_=viewsKept();
        GardenBand y=gardenBand.clipped(c.h,c.w);
        // A set made for a wider rectangle holds the same plants and more.
        const auto serves=[&](const GardenBand& made){return whole_.on?holds(made,y):made.same(y);};
        if(current&&current->limited==prefix&&current->local.same(atmosphere)&&serves(current->y)&&sameView(current->key,c))return current->parts;
        current.reset();
        if(!extension)complete.reset();
        {
            std::lock_guard<std::mutex> lock(bank);
            int slot=-1;++ViewTally::get().asked;
            for(int i=0;i<places_;i++){
                if(cache[i]&&cache[i]->limited==prefix&&cache[i]->local.same(atmosphere)&&serves(cache[i]->y)&&sameView(cache[i]->key,c)){current=cache[i];break;}
                // Retain every exact view until the existing budget is full.
                // Only an unpinned least-recently-used slot can be recycled.
                if(!cache[i]){if(slot<0||cache[slot])slot=i;continue;}
                if(cache[i].use_count()==1&&(slot<0||(cache[slot]&&cache[i]->age<cache[slot]->age)))slot=i;
            }
            if(!current){
                ++ViewTally::get().planted;
                current=slot>=0&&cache[slot]?cache[slot]:std::make_shared<View>();
                current->key=c;current->y=y;current->local=atmosphere;
                current->limited=prefix;
                current->round=current->next=current->completed=current->far=current->farDone=current->planned=0;
                current->early={};
                current->crew.first.reset();
                if(slot>=0)cache[slot]=current;
            }
            current->age=++clock_;
        }
        View& job=*current;
        // All who build this set clip its shadow maps to the same rectangle.
        if(whole_.on)gardenBand=job.y;
        std::unique_lock<std::mutex> lock(job.guard);
        const int stride=id==0&&frames[id].clearance<=283.f?2:1;
        const int tasks=partsPerView*stride;
        const bool split=stride==2;
        // Slices of part p, the part itself among them. Trees are odd.
        const auto slices=[](int p){return p&1?treeSlices:sowSlices;};
        constexpr int growing=partsPerView*(sowSlices+treeSlices),strokes=8,rasters=16;
        constexpr int posing=partsPerView*(sowSlices+treeSlices),parts_=partsPerView*2;
        auto& first=job.parts[0];
        const int jobs[3]={split?growing:tasks,
                           split?2+rasters+posing+strokes:5,2};
        // The jobs of one round, by part and slice: all trees, then the ground.
        auto pick=[&](int at,int& part,int& s){
            const int wood=partsPerView*treeSlices;
            if(at<wood){part=2*(at%partsPerView)+1;s=at/partsPerView;}
            else{at-=wood;part=2*(at%partsPerView);s=at/partsPerView;if(s)s=sowSlices-s;}      // near rows are sown last and cost most
        };
        auto grow=[&](int at){
            if(!split){job.parts[at].slice=-1;job.parts[at].crew=&job.crew;job.parts[at].init(c,frames[id],at,partsPerView,whole);return;}
            if(at<growing){
                int p,s;pick(at,p,s);
                const int k=p/2;const bool wood=p&1;
                if(!s){
                    auto& part=job.parts[p];
                    part.slice=0;part.cuts=&job.cuts;part.crew=&job.crew;
                    part.init(c,frames[id],k,partsPerView,wood?trees:ground,wood?&part.stands:nullptr);
                    return;
                }
                auto g=Helpers::get().take(p*mostSlices+s);
                g->slice=s;g->cuts=&job.cuts;g->crew=&job.crew;g->bed=wood?nullptr:&job.parts[p];
                // The stands of a helper are nobody's.
                g->init(c,frames[id],k,partsPerView,wood?trees:ground,wood?&g->stands:nullptr);
                job.helper[p][s-1]=std::move(g);
                return;
            }
        };
        // The distant stands: few and long, and nobody needs them before the
        // survey of the third round. They start first.
        auto distant=[&](int at){
            Garden domain;
            domain.foreground=prefix;domain.crew=&job.crew;
            domain.init(c,frames[id],at,partsPerView,rangeOnly,&job.parts[2*at+1].stands);
        };
        // Everything that was noted for the crown maps, in the order of growth.
        auto noted=[&](auto use){
            std::vector<const TreeLight*> all;
            for(int p=1;p<parts_;p+=2){
                all.push_back(p==1?&first.dapple:&job.parts[p].dapple);
                for(auto& g:job.helper[p])all.push_back(&g->dapple);
            }
            use(all);
        };
        auto join=[&](int at){
            if(at==0){
                if(id==0&&first.riverImage)for(int i=0;i<tasks;i+=stride)
                    for(auto& rock:job.parts[i].rocks)first.riverImage->disturb(rock);
                return;
            }
            if(!split){
                if(at==1){
                    if(first.brush.active)for(int i=stride;i<tasks;i+=stride)first.brush.merge(job.parts[i].brush);
                    return;
                }
                if(!(first.dapple.light>0.f))return;
                auto& d=first.dapple;
                const int stage=at-1;
                for(int i=2*stride-1;i<tasks;i+=stride){
                    const auto& p=job.parts[i].dapple;
                    if(stage==1)d.near.merge(p.near);
                    if(stage==2)d.glade.merge(p.glade);
                    if(stage==3)d.timber.merge(p.timber);
                }
                if(id==0&&stage==1)d.near.seal();
                if(id==0&&stage==2)d.glade.seal();
                if(id==0&&stage==3)d.timber.prepare();
                return;
            }
            const bool lit=first.dapple.light>0.f||first.dapple.glade.twin;
            if(at==1){
                if(!lit)return;
                noted([&](const auto& all){for(size_t i=1;i<all.size();++i)first.dapple.timber.merge(all[i]->timber);});
                first.dapple.timber.prepare();
                return;
            }
            at-=2;
            if(at<rasters){
                if(lit)noted([&](const auto& all){first.dapple.band(all,at,rasters);});
                return;
            }
            at-=rasters;
            if(at<posing){
                int p,s;pick(at,p,s);
                auto& part=job.parts[p];const auto* helper=job.helper[p].data();
                if(s)part.joinPoses(*helper[s-1],s);
                else{
                    if(!(p&1))part.joinFalls(helper,slices(p),c);
                    part.joinPlots(helper,slices(p));
                }
                return;
            }
            at-=posing;
            if(!first.brush.active)return;
            for(int k=0;k<partsPerView;++k){
                if(k)first.brush.merge(job.parts[2*k].brush,at,strokes);
                for(auto& g:job.helper[2*k])first.brush.merge(g->brush,at,strokes);
            }
        };
        static_assert(2+rasters+posing+strokes<=256);
        // One thread: the crown maps of all trees, once these stand.
        auto openShade=[&]{
            std::swap(first.dapple,job.parts[1].dapple);
            if(first.dapple.light>0.f||first.dapple.glade.twin)noted([&](const auto& all){first.dapple.openBands(all);});
        };
        // One thread between two rounds, while the others have nothing.
        auto close=[&](int round){
            if(round==0){
                for(auto& q:job.loan)q.reset();
                first.foreground=prefix;
                first.nParts=tasks;
                for(int i=0;i<tasks;i++)first.parts[i]=job.parts+i;
                if(!split)return;
                for(int p=0;p<parts_;++p)if(!job.early.joined[p])job.parts[p].joinSlices(job.helper[p].data(),slices(p));
                if(!job.early.shade)openShade();
                if(first.brush.active)for(int k=0;k<partsPerView;++k){
                    if(k)first.brush.open(job.parts[2*k].brush);
                    for(auto& g:job.helper[2*k])first.brush.open(g->brush);
                }
            }else if(round==1){
                if(split)for(int p=0;p<parts_;++p)for(int s=1;s<slices(p);++s)
                    Helpers::get().give(p*mostSlices+s,std::move(job.helper[p][s-1]));
                first.openInventory();
            }
        };
        // The next round opens as soon as this one is done. Only the last
        // one also waits for the distant stands.
        auto advance=[&]{
            while(job.round<3&&job.completed==jobs[job.round]&&(job.round!=1||!split||job.farDone==partsPerView)&&
                  (job.round||!job.early.opening)){
                close(job.round);
                ++job.round;job.next=0;job.completed=job.round==1?job.early.done:0;
                job.done.notify_all();
            }
        };
        // What a thread without a plant to grow can join already. Every job
        // is the same as in the second round and reads finished parts only.
        // Drops, plots of the ground and the grass shadows wait for all.
        constexpr int nothing=-1,opener=1000;
        auto soon=[&]{
            const auto& q=job.early;
            if(!split||job.round||job.next<growing)return nothing;
            bool wood=q.rooted;
            for(int p=0;p<parts_;++p){
                const bool stands=q.grown[p]==slices(p);
                if(stands&&!q.joined[p])return opener+p;
                if(p&1)wood=wood&&stands;
            }
            if(wood&&!q.shade)return opener+parts_;
            if(q.shade==2)for(int at=1;at<2+rasters;++at)if(!q.taken[at])return at;
            for(int i=0;i<posing;++i){
                int p,s;pick(i,p,s);
                if(q.joined[p]==2&&(s||(p&1))&&!q.taken[2+rasters+i])return 2+rasters+i;
            }
            return nothing;
        };
        while(job.round<3){
            const int round=job.round;
            if(split&&job.far<partsPerView){
                const int at=job.far++;
                lock.unlock();
                distant(at);
                lock.lock();
                ++job.farDone;
                advance();
                continue;
            }
            if(round==1)while(job.next<jobs[1]&&job.early.taken[job.next])++job.next;
            if(job.next>=jobs[round]){
                const int at=soon();
                if(at==nothing){job.crew.wait(lock,[&]{return job.round!=round||soon()!=nothing;});continue;}
                if(at>=opener){
                    const int p=at-opener;
                    int& state=p<parts_?job.early.joined[p]:job.early.shade;
                    state=1;++job.early.opening;
                    lock.unlock();
                    if(p<parts_)job.parts[p].joinSlices(job.helper[p].data(),slices(p));
                    else openShade();
                    lock.lock();
                    state=2;--job.early.opening;
                    job.done.notify_all();
                }else{
                    job.early.taken[at]=true;
                    lock.unlock();
                    join(at);
                    lock.lock();
                    // The second round may have begun meanwhile. It counts this one too.
                    if(job.round)++job.completed;else ++job.early.done;
                }
                advance();
                continue;
            }
            if(!round&&split&&job.planned==1){job.crew.wait(lock,[&]{return job.planned==2;});continue;}
            if(!round&&split&&!job.planned){
                job.planned=1;
                Crew::Batch rows;rows.one=[&](size_t i){job.cuts.weigh(i,c,frames[id]);};
                job.crew.start(rows,job.cuts.open());job.crew.finish(lock,rows);
                job.cuts.close();
                for(int p=0;p<parts_;++p)job.helper[p].resize(slices(p)-1);
                for(int k=0;k<partsPerView;++k){
                    // The slices share the rows of seeds lent to their part.
                    auto& part=job.parts[2*k];
                    part.body=0;part.shard=k;part.shards=partsPerView;part.band=job.y;
                    job.loan[k]=std::make_unique<GroundLoan>(part,c);
                    part.openStrips();
                }
                job.planned=2;job.done.notify_all();
            }
            const int at=job.next++;
            lock.unlock();
            if(round==0)grow(at);
            else if(round==1)join(at);
            else if(at==0){
                // The lit air reads the finished crown map.
                if(id==0&&first.dapple.light>0.f)first.dapple.veil.fill(first.dapple.glade,c,first.air.flow.q,first.air.cloud,frames[0].clearance);
            }else first.indexBottom();
            lock.lock();
            ++job.completed;
            if(!round&&split){
                int p,s;pick(at,p,s);
                if(!p&&!s)job.early.rooted=true;
                ++job.early.grown[p];
                if(job.next>=growing)job.done.notify_all();
            }
            advance();
        }
        return job.parts;
    }
#else
    ;
#endif
    // What a cell needs before its first ray: the blocks of distant trees
    // and the plots of plants that it covers, longest kind first. They are
    // items for every thread that comes to draw. Each item is asked for by
    // one cell, and is the same as if the first ray had made it.
    IN_GARDEN void ready(int x0,int x1,int y0,int y1)const
#ifdef PART_GARDEN
    {
        if(body||!crew)return;
        x0=std::max(x0,band.left);x1=std::min(x1,band.right);
        y0=std::max(y0,band.first);y1=std::min(y1,band.last);
        if(x0>=x1||y0>=y1)return;
        struct Item {const Garden* patch;int x,y;bool wood;std::atomic<bool>* asked;};
        std::vector<Item> all,rest;
        std::vector<const std::atomic<bool>*> need;
        // Helping others needs the list of pieces, and pays only where these
        // fill at least half of their rectangle. Else nobody waits or helps here.
        const GardenBand box=gardenBand;
        std::shared_ptr<const std::vector<GardenBand>> told;
        if(gardenPieces.box.same(box))told=gardenPieces.list;
        double shown=0.;
        if(told)for(const auto& q:*told)shown+=double(q.last-q.first)*double(q.right-q.left);
        const bool helps=shown>0.&&2.*shown>=double(box.last-box.first)*double(box.right-box.left);
        // Those not asked for yet in a rectangle. For the cell itself they are
        // claimed at once, and all that do not stand yet are remembered.
        const auto name=[&](std::vector<Item>& to,bool own,int left,int right,int top,int bottom){
            if(left>=right||top>=bottom)return;
            for(int wood=1;wood>=0;--wood)for(int k=0;k<nParts;++k){
                const Garden& g=nParts==1?*this:*parts[k];
                const auto& s=g.stands;
                if(wood?!(s.active&&s.noted):g.plots.empty()||(g.sprigs.empty()&&g.fans.empty()&&g.sheds.empty()))continue;
                const int w=wood?TreeRange::blockWidth:plotWidth,h=wood?TreeRange::blockHeight:plotHeight;
                const auto put=[&](auto& q,int i,int j){
                    if(own){
                        if(helps&&!q.ready.load(std::memory_order_acquire))need.push_back(&q.ready);
                        if(q.asked.exchange(true,std::memory_order_relaxed))return;
                    }else if(q.asked.load(std::memory_order_relaxed))return;
                    to.push_back({&g,i*w,j*h,wood!=0,&q.asked});
                };
                for(int j=top/h;j<=(bottom-1)/h;++j)for(int i=left/w;i<=(right-1)/w;++i){
                    if(wood){
                        auto& b=*s.blocks[j*s.blockColumns+i-s.blockOrigin];
                        if(!b.notes.empty())put(b,i,j);
                    }else{
                        auto& q=*g.plots[j*g.plotColumns+i-g.plotOrigin];
                        if(!(q.names.empty()&&q.fans.empty()&&q.sheds.empty()))put(q,i,j);
                    }
                }
            }
        };
        const auto make=[](const Item& q){
            if(q.wood)q.patch->stands.seen(*q.patch,q.x,q.y);
            else q.patch->plotAt(q.x,q.y);
        };
        name(all,true,x0,x1,y0,y1);
        // While another thread still makes something for this cell: what the
        // other pieces need, those that end above it last. Nothing else.
        size_t next=0,at=0;
        crew->share(all.size(),[&](size_t i){make(all[i]);},[&]{
            while(!need.empty()&&need.back()->load(std::memory_order_acquire))need.pop_back();
            return need.empty();
        },[&]{
            if(!helps)return false;
            for(;;){
                while(next<rest.size()){
                    const Item& q=rest[next++];
                    if(q.asked->exchange(true,std::memory_order_relaxed))continue;
                    make(q);return true;
                }
                if(at>=2*told->size())return false;
                const GardenBand& q=(*told)[at%told->size()];
                const bool below=at++<told->size();
                rest.clear();next=0;
                if((q.last>y0)==below)name(rest,false,std::max(q.left,band.left),std::min(q.right,band.right),
                                                      std::max(q.first,band.first),std::min(q.last,band.last));
            }
        });
    }
#else
    ;
#endif
    // An intersection of signed half spaces gives the first contact,
    // facet normal and silhouette of a tapered hexagonal crystal.
    inline void prism(const Blade& b,V center,V axis,V d,F pixel,V& color,F& depth,const Frame* terrain,const Horizon* horizon)const{
        V east=norm(cross(axis,V(.403f,-.684f,.718f)));
        V north=cross(axis,east);
        F low=0,high=depth*1.e6f;
        V normal=axis;
        F nearIncidence=1,farIncidence=1;
        auto pair=[&](V n,float side){
            F h=dot(d,n);
            F inv=1/sel(absF(h)>.0000001f,h,.0000001f);
            F t=dot(center,n)*inv;
            F r=absF(inv)*side,enter=t-r,leave=t+r;
            normal=sel(enter>low,n*signCopy(-1,h),normal);
            nearIncidence=sel(enter>low,absF(inv),nearIncidence);
            farIncidence=sel(leave<high,absF(inv),farIncidence);
            low=hi(low,enter);high=lo(high,leave);
        };
        auto cap=[&](V n,float side){
            F h=dot(d,n);
            F inv=1/sel(absF(h)>.0000001f,h,.0000001f);
            F limit=(dot(center,n)+side)*inv;
            auto front=(h<0)&(limit>low),back=(h>0)&(limit<high);
            normal=sel(front,n,normal);
            nearIncidence=sel(front,absF(inv),nearIncidence);
            farIncidence=sel(back,absF(inv),farIncidence);
            low=sel(front,limit,low);high=sel(back,limit,high);
        };
        if(b.kind>=14){
            const float shape=b.seed>=4.f*(1+stones::OWN)?b.seed-4.f*std::floor(b.seed*.25f):b.seed;      // above it stands the rock
            float turn=shape*3.13f-.899f;
            east=(east*(1.f-turn*turn)+north*(2.f*turn))*(1.f/(1.f+turn*turn));
            north=cross(axis,east);
            float a=.56f+.38f*shape;
            pair(east,b.radius*.942f);
            pair(north,b.radius*a);
            const float worn=body==0&&b.seed>=4.f*(1+stones::OWN)?1.f+.45f*b.drought:1.f;      // how far water has taken the corners back: its flat sides end inside the ellipsoid below
            pair(east*.78f+north*.62578f,b.radius*(.891f-.174f*shape)*worn);
            pair(east*.5145f-north*.85749f,b.radius*(.623f+.219f*shape)*worn);
            pair(axis,b.length*.94f);
            cap(axis*.883f+east*.422f+north*.208f,(b.length*.513f+b.radius*.208f)*worn);
            cap(axis*.694f-east*.55f+north*.464f,(b.length*(.603f-.35f*shape)+b.radius*.374f)*worn);
            cap(axis*.782f-east*.202f-north*.59f,(b.length*(.52f+.128f*shape)+b.radius*.171f)*worn);
            cap(axis*.545f+east*.576f-north*.61f,(b.length*.36f+b.radius*.467f)*worn);
            // Water rolls a stone round: an ellipsoid takes its corners off, all of them on a river pebble.
            if(body==0&&b.seed>=4.f*(1+stones::OWN)){
                const float s=1.55f-.62f*std::min(1.f,1.3f*b.drought);const V in(1.f/(b.radius*.942f*s),1.f/(b.radius*a*s),1.f/(b.length*.94f*s));
                const V o=V(dot(center,east),dot(center,north),dot(center,axis))*in*-1.f,v=V(dot(d,east),dot(d,north),dot(d,axis))*in;
                const F A=dot(v,v),B=dot(o,v),D=B*B-A*(dot(o,o)-1.f),root=sqrtF(hi(D,0.f)),near=(-B-root)/A,far=(-B+root)/A;
                const V q=o+v*near;const auto front=(near>low)&(D>0.f);V n=(east*(q.x*in.x)+north*(q.y*in.y)+axis*(q.z*in.z));n=n*(1.f/sqrtF(hi(1.e-12f,dot(n,n))));
                normal=sel(front,n,normal);nearIncidence=sel(front,1.f/hi(.05f,absF(dot(n,d))),nearIncidence);
                low=sel(D>0.f,hi(low,near),1.e9f);high=sel(D>0.f,lo(high,far),-1.e9f);
            }
        }else if(b.kind==4){
            V right=east;
            // Per-facet rotation. The azimuth is derived from the crystal
            // seed and never depends on which worker or camera sees it.
            float a=b.seed*2.612f-.67f;
            float p=1.f-a*a,r=2.f*a,inv=1.f/(1.f+a*a);
            east=(right*p+north*r)*inv;
            north=cross(axis,east);
            float thickness=.42f+.48f*b.seed;
            pair(east,b.radius*thickness);
            pair(north,b.radius*.79f);
            pair(east*.78f+north*.62578f,b.radius*.808f);
            pair(east*.5145f-north*.85749f,b.radius*.808f);
            pair(axis,b.length);
            cap(axis*.883f+east*.422f+north*.208f,b.length*(.72f+.19f*b.seed));
            cap(axis*.694f-east*.55f+north*.464f,b.length*(.701f-.18f*b.seed));
            cap(axis*.782f-east*.202f-north*.59f,b.length*(.76f+.17f*b.seed));
        }else{
            pair(east,b.radius*.821f);
            pair(east*.5f+north*.8660254f,b.radius*.821f);
            pair(east*.5f-north*.8660254f,b.radius*.821f);
            pair(axis,b.length);
            cap(axis*.66f+east*.74f,b.length*.604f);
            cap(axis*.638f-east*.41f+north*.64f,b.length*.592f);
            cap(axis*.638f-east*.41f-north*.64f,b.length*.592f);
        }
        // The inverse incidence of a parallel face is unbounded, but
        // coverage cannot extend past the enclosing crystal.
        F span=lo(.68f*b.radius,hi(.000001f,low*pixel*(nearIncidence+farIncidence)));
        F coverage=sat(.5f+(high-low)/span)*b.fade;
        auto valid=(low>0)&(high>0)&(coverage>0)&(low<depth*1.e6f)&(high+span*.5f>low);
        if(!any(valid))return;
        if(body==0&&terrain&&b.kind==14&&(b.rind&0x80000000u)){
            // A protruding wall joint samples the same eroded volume as
            // the bank. Include the radial offset of its visible face.
            const auto& f=*terrain;
            F range=sel(valid,low,0.f);
            Ray path(f,d,pixel);
            auto at=path.at(range);
            F footprint=path.footprint(range);
            Intersection rock{};
            rock.t=range*1.e-6f;
            rock.dp=at.dp;
            rock.up=norm(path.up+at.dp*(1.f/f.r));
            rock.field=planetSurface<true,0>(f,at.dp,range,footprint,
                                           1.f+.83f*smooth(.65f,.129f,absF(path.cosine)));
            V exposed=norm(sel(valid,normal,rock.up));
            // Plane i changes ownership across the projected intersection
            // of its face and the visible facet. Project that distance
            // into the ray's tangent plane, preserving the true hit.
            V q=d*range-center;
            F front=hi(.00001f,-dot(exposed,d));
            F cone=hi(.000006f,footprint*1.52f);
            V adjacent=V(0);
            F total=0;
            StoneCone::facets(b.axis,b.radius,b.length,b.seed,[&](Vec plane,float extent){
                V n(plane);
                F incidence=-dot(n,d);
                V crossing=n*front-exposed*incidence;
                F denominator=dot(crossing,crossing);
                F gap=hi(0.f,extent-dot(n,q))*front;
                F width=cone*sqrtF(hi(1.e-10f,denominator));
                F neighbour=mask(sat(.5f-gap/width),(incidence>0)&(denominator>1.e-8f));
                adjacent=adjacent+n*neighbour;
                total=total+neighbour;
            });
            exposed=norm(exposed*hi(.36f,1.f-total)+adjacent);
            brook::Lamina layer;
            brook::Face bank;
            F dry=F(std::clamp(b.drought,0.f,1.f))*(1.f-.62f*(float(b.rind&255u)*(1.f/255.f)));
            brook::schist(f,rock,d,exposed,rock.up,V(0),footprint,
                          F(0),F(0),F(0),dry,bank,nullptr,&layer);
            V stone=summit::facets(f,d,exposed,layer.normal,layer.color,range,
                                    layer.wet,layer.opening);
            // Preserve the actual pressure-bearing face until the two
            // contacts are less than one detector footprint apart.
            // A grazing rise in the face sweeps more than one metre
            // of ray length per transverse metre of the detector.
            F projection=lo(4.5f,hi(1.f,.85f/front));
            F width=hi(.0007f,lo(.37f*b.radius,footprint*projection*1.57f));
            F coat=ease(sat((depth*1.e6f-range-.00015f)/(width-.00015f)));
            F area=mask(coverage*coat,valid);
            color=foliage::flux.composite(color,stone*stone,area,range);
            depth=sel(area>.5f,rock.t,depth);
            return;
        }
        V p=d*low-center;
        F tip=sat(.5f+.5f*dot(p,axis)/b.length);
        F light=sqrtF(sat(dot(normal,key())+.11f));
        F rim=pow4(1-sat(-dot(normal,d)));
        V paint;
        if(b.kind>=14){
            const float seed_=b.seed>=4.f?b.seed-4.f*std::floor(b.seed*.25f):volcano::enabled()&&b.seed>=3.f?b.seed-3.f:b.seed>1.5f?b.seed-2.f:b.seed;
            // Weathered faces, fine lamination, warm iron-rich patches and
            // cooler silicates. Keep narrow bands below the Nyquist limit.
            F cone=low*pixel;
            V grain=V(dot(p,east),dot(p,north),dot(p,axis));
            bool fragment=body==0&&(b.kind==14||b.kind==16)&&(b.rind&0x40000000u);
            float lithology=fragment?float((b.rind>>22)&255u)*(1.f/255.f):seed_;
            V salt(8.33f*seed_,3.98f,1.21f*seed_);
            if(fragment)salt=Shingle(b.rind,b.radius,b.kind==16).salt(seed_);
            F lumps=noise(grain*6.37f+salt);
            F veins=noise(grain*V(12.37f,15.92f,73.6f)+V(lumps*.22f,.83f,seed_*9.41f))*smooth(.031f,.009f,cone);
            F chips=noise(grain*62.7f+salt)*smooth(.021f,.005f,cone);
            F feldspar=noise(grain*234.f+salt)*smooth(.0067f,.0015f,cone);
            F texture=.493f*lumps+.47f*chips+.212f*veins+.42f*feldspar;
            V radial=norm(p+axis*(dot(p,axis)*b.metric));
            F eroded=body==0&&b.seed>=4.f*(1+stones::OWN)?.312f+.3f*b.drought:b.kind==16?.69f:b.kind==15?.419f:.312f;
            V n=norm(mix(normal,radial,eroded)+V(lumps,chips,veins)*.27f);
            F l=sat(dot(n,key()));
            F eye=sat(-dot(n,d));
            F lighting=sqrtF(l);
            F sky=sat(.5f+.5f*dot(n,V(radialUp)));
            F shade=1.f-.382f*sq(1.f-tip);
            F glint=pow16(sat(dot(n,norm(key()-d))));
            F ridge=smooth(.41f,.73f,veins+.32f*lumps);
            F tint=sat(.219f+.54f*lithology+.521f*texture+.142f*ridge);
            if(b.kind==17||b.kind==18){
                F voids=smooth(.29f,.782f,chips-.51f*feldspar+.27f*lumps);
                F stain=smooth(.12f,.68f,seed_*.62f+texture-.21f*veins);
                V crust=mix(V(.076f,.071f,.098f),V(.292f,.147f,.112f),stain);
                F ash=smooth(.39f,.79f,sky*.42f+texture*.31f+.46f*veins);
                crust=mix(crust,V(.453f,.387f,.367f),ash);
                V gloss=V(.224f,.163f,.186f)*(glint*(.27f+.71f*pow4(glint)));
                paint=(crust*(.37f+.73f*lighting+.082f*sky)+gloss)*
                      (daylight*shade*(.92f-.481f*voids+.267f*texture));
                if(b.kind==17){
                    F seam=absF(lumps+.25f*veins+.173f*chips);
                    F width=.037f+3.82f*cone;
                    F exposure=bell(seam/width)*(.037f/width);
                    F heat=sat(.176f+.53f*exposure+.273f*voids+.112f*veins);
                    paint=paint+igneous::incandescent(731.f+627.f*heat)*
                          (.49f+1.23f*exposure)+V(.086f,.021f,.008f)*shade;
                }
            }else if(b.kind==15){
                V basalt=mix(V(.238f,.215f,.208f),V(.859f,.803f,.735f),tint);
                V mineral=mix(basalt,V(.957f,.947f,.903f),ridge*.51f);
                F disk=.31f*l+1.38f*l/hi(.043f,l+eye);
                F back=sat(.51f-.49f*dot(d,key()));
                F direct=sqrtF(disk)*(.687f+.382f*back+.063f*glint);
                F horizon=smooth(-.087f,.039f,dot(V(radialUp),key()));
                V planet=norm(V(world[0].pos)-V(world[2].pos));
                F shine=sat(dot(n,planet))*smooth(-.056f,.048f,dot(V(radialUp),planet));
                V bounce=V(.127f,.174f,.255f)*shine+V(.162f,.154f,.159f)*((.41f+.59f*sky)*daylight);
                paint=mineral*(V(1.074f,1.054f,1.046f)*(direct*horizon)+bounce)*shade+V(.004f,.007f,.012f);
            }else{
                V granite=mix(V(.127f,.092f,.091f),V(.713f,.597f,.459f),tint);
                F moss=smooth(.27f,.786f,.34f*sky+.57f*texture+.397f*chips);
                F rind=smooth(.186f,.673f,.643f*veins+.37f*chips+.214f*feldspar+.27f*lumps);
                F crack=bell((veins+chips*.36f+lumps*.42f)*12.56f)*smooth(.036f,.009f,cone);
                F crystals=smooth(.17f,.71f,feldspar+.21f*chips+.31f*veins);
                F stone=sat(.83f*tint+.194f*feldspar+.261f*ridge+.154f*chips+.134f*rind);
                granite=mix(V(.197f,.183f,.167f),V(.754f,.684f,.591f),stone);
                granite=granite*(1.f-.324f*crack+.17f*crystals);
                granite=mix(granite,V(.531f,.319f,.163f),rind*(.143f+.18f*ridge));
                V mat=b.kind==16?granite*.83f:mix(granite,V(.177f,.317f,.109f)*(.73f+.42f*tint),moss);
                F saturation=sat((b.kind==16?.72f:.129f)+.21f*texture);
                if(fragment){
                    Shingle fabric(b.rind,b.radius,b.kind==16);
                    mat=fabric.albedo(granite,texture,tip,sky,lumps,chips,feldspar,rind,
                                      ridge,crack,crystals,saturation);
                    if(b.seed>=4.f*(1+stones::OWN)){const Vec skin=stones::colour(int(b.seed*.25f)-1-stones::OWN);
                        // Grain of the rock and, in one of three, veins of quartz: flat sheets that cut right through it. What is thinner than a pixel goes into the mean.
                        const float lot=seed_*17.31f-std::floor(seed_*17.31f),wide=.022f*b.radius*(.4f+2.f*lot);
                        mat=V(std::sqrt(skin.x),std::sqrt(skin.y),std::sqrt(skin.z))*((.86f+.26f*seed_+.05f*lumps+.09f*chips+.13f*feldspar)*(1.f-.10f*rind));
                        if(lot<.33f){
                            const F off=dot(grain,V(.62f-1.9f*lot,.71f,.35f))-b.radius*(.55f*lot-.09f)+lumps*(.05f*b.radius),line=cone+wide;
                            const F vein=sat((line-absF(off))*(1.f/hi(cone,.35f*wide)))*(wide*(1.f/line));mat=mix(mat,V(.80f,.79f,.75f),vein*.75f);
                        }}
                    else if(b.seed>=4.f){V own=::peri::geo::canyonstrata::colour(int(b.seed*.25f)-1);F light_=mat.x*.3f+mat.y*.6f+mat.z*.1f;mat=mix(mat,own*(.55f+1.05f*light_),.88f);}
                }
                if(body==0&&b.seed>=2.f&&!(volcano::enabled()&&b.seed>=3.f))mat=mix(V(.86f,.83f,.77f),V(.87f,.66f,.60f),b.seed-2.f)*(.86f+.14f*texture)*(1.f-.22f*saturation);
                if(volcano::enabled()&&b.seed>=3.f&&b.seed<4.f)mat=mat*V(.50f,.49f,.53f);
                V haze=V(.053f,.082f,.122f)*sky;
                V wet=V(.761f,.827f,.934f)*((b.kind==16?.42f:.143f)*glint+.16f*pow4(1.f-eye));
                paint=(mat*(.32f+.827f*lighting)+haze+wet)*(daylight*shade);
                if(body==0&&terrain){
                    const metropolis::LampWanted lampsFor_(valid,4);paint=summit::facets(*terrain,d,normal,n,mat,sel(valid,low,0.f),saturation,shade,b.seed>=4.f*(1+stones::OWN));
                }else if(body==0){
                    const metropolis::LampWanted lampsFor_(valid,4);paint=foliage::display(foliage::flux.shade<0>(mat,n,-d,d*low,shade,.37f));
                }
            }
            F bed=smooth(.0003f,.059f*b.radius,depth*1.e6f-low);
            F portion=.56f+.44f*bed;
            if(body==0){        // a stone is solid down to the ground: only the last fraction of a pixel blends; little sky reaches the foot, so it darkens there
                const F front=hi(.00001f,-dot(normal,d)),wide=hi(.0007f,lo(.37f*b.radius,low*pixel*lo(4.5f,hi(1.f,.85f/front))*1.57f));
                const F blend=sat((depth*1.e6f-low-.00015f)/(wide-.00015f));portion=blend*blend*(3.f-2.f*blend);
                const F above=hi(0.f,depth*1.e6f-low)*hi(.05f,-dot(d,V(radialUp)));paint=paint*(1.f-.22f*smooth(.30f,.0f,above*(1.f/b.radius)));      // STOPGAP on the stone itself only: goes when the general contact shade (seedbed-light.hpp, step 14) covers stones
            }
            if(body==0){
                // Stone is not glass. Only the line where it meets the ground is softened, over the width of one pixel there.
                const F front=hi(.00001f,-dot(normal,d)),wide=hi(.0007f,lo(.37f*b.radius,low*pixel*lo(4.5f,hi(1.f,.85f/front))*1.57f));
                portion=ease(sat((depth*1.e6f-low-.00015f)/(wide-.00015f)));
            }
            if(body==0){
                color=foliage::flux.composite(color,paint*paint,mask(coverage*portion,valid),low);
                depth=sel(valid&(coverage>.5f),low*1.e-6f,depth);
                return;
            }
            paint=mix(color,paint,portion);
        }else if(b.kind==3){
            paint=mix(V(.117f,.065f,.096f),V(.37f,.247f,.264f),tip)*(.22f+.89f*light);
            paint=paint+V(1.36f,.359f,.078f)*(bell(14*(tip-.317f))*(.48f+.84f*b.seed));
            paint=paint+V(.911f,.19f,.032f)*smooth(.72f,.97f,tip);
        }else{
            F thickness=hi(.00001f,high-low);
            F eye=sat(-dot(normal,d)),fresnel=.02f+.98f*rim*(1.f-eye);
            F splash=pow4(sat(dot(d,key())));
            F cone=hi(.0001f,pixel*low);
            F noise0=noise(p*8.9f+V(7.f*b.seed,1.12f,4.503f));
            F flakes=noise(p*74.f+V(.732f,7.f*b.seed,2.4f))*smooth(.016f,.003f,cone);
            V space=V(dot(p,east),dot(p,north),dot(p,axis));
            F fissure=noise(space*V(6.7f,23.1f,13.4f)+V(b.seed,noise0*.43f,b.seed*9.f));
            F layers=bell((fissure+.108f*noise0)*17.f)*smooth(.018f,.002f,cone);
            F bubble=smooth(.41f,.84f,flakes+layers*.16f)*smooth(.82f,.42f,tip);
            F depthFactor=thickness/(.178f+.48f*b.radius);
            F chip=smooth(.036f,.002f,thickness)+.35f*layers;
            F haze=sat(.09f+.236f*b.seed+.21f*noise0+.313f*tip+.24f*bubble+.067f*flakes);
            F lobe=pow16(sat(dot(normal,norm(key()-d))));
            V reflected=d-normal*(2.f*dot(d,normal));
            V path=icePass(depthFactor*(1.17f-.43f*haze));
            F inclusion=.13f*layers+.097f*bubble+.05f*flakes;
            V scatter=mix(V(.026f,.298f,.474f),V(.701f,.936f,1.037f),haze);
            F illumination=.36f+.71f*light+.44f*splash+.17f*chip;
            V back=mix(color,V(.172f,.463f,.629f)*daylight,sat(.116f+.53f*haze));
            paint=back*path*.68f+scatter*(daylight*illumination);
            paint=mix(paint,iceDome(reflected,V(radialUp),daylight),fresnel*.87f);
            F dust=smooth(.12f,.86f,dot(normal,V(radialUp))+.267f*noise0+.21f*flakes);
            paint=mix(paint,V(.846f,.96f,1.018f)*(daylight*(.267f+.776f*light)),dust*.72f);
            paint=paint+V(.874f,.991f,1.09f)*(daylight*(.36f*lobe+inclusion));
            F nearBed=smooth(.002f,.044f,depth*1.e6f-low);
            paint=mix(color,paint,.29f+.71f*nearBed);
        }
        color=mix(color,paint,mask(coverage,valid));
        depth=sel(valid&(coverage>.5f),low*1.e-6f,depth);
    }
    inline void tube(const Blade& b,V center,V axis,V d,F pixel,V& color,F& depth,const Focus::Packet* offset=nullptr)const{
        ShootHit hit(center,axis,d,b.length,b.radius,b.kind==9&&b.seed<1.f?.744f:b.metric);
        F location=focus.travel(hit.t,offset),axisDepth=focus.travel(hit.along,offset);
        F dist=hit.dist;
        F half=hi(.0000001f,hit.radius*pixel*location);
        F pitch=hi(.000001f,pixel*location);
        F reach=b.kind==9?hit.lineBound(pitch):half;
        auto possible=(location>0)&(dist<reach)&(axisDepth-b.radius-b.length<depth*1.e6f);
        if(!any(possible))return;
        F v;
        F front=hit.front(.093f*half,v),t=focus.travel(front,offset);
        possible=possible&(t>0.f)&(t<depth*1.e6f);
        if(!any(possible))return;
        V p=d*front-center;
        V n=norm(p-axis*v);
        F tip=.5f+.5f*v/b.length;
        F coverage=b.kind==9?hit.lineArea(pitch):sat(.5f-.5f*dist/half);
        F alpha=mask(coverage*b.fade,possible);
        if(b.radius<.026f)alpha=alpha*smooth(.073f,.171f,t);
        if(!any(alpha>0.f))return;
        V paint=mix(V(.193f,.28f,.083f),V(.56f,.71f,.188f),sat(.51f*b.seed+.46f*tip));
        if(b.kind==6&&b.rind){
            unsigned bits=b.rind;
            V cuticle(float(bits&127u)/127.f,float((bits>>7)&127u)/127.f,float((bits>>14)&127u)/127.f);
            unsigned organ=bits>>30;
            // Collars and opposite vascular ribs change reflectance
            // only once their own width exceeds a pixel. Orientation
            // comes from the growth axis, independent of observer pose.
            F shape=sat(1.f-absF(2.f*tip-1.f));
            F width=b.radius/hi(.00001f,pixel*t);
            F height=b.length/hi(.00001f,pixel*t);
            F visible=smooth(2.5f,7.f,width);
            F reflectance(1.f);
            if(any(visible>0.f)){
                auto along=[&](int shift){return float((bits>>shift)&7u)-3.5f;};
                Vec run=cross3({along(21),along(24),along(27)},b.axis);
                float support=dot3(run,run);
                F slope=dot(n,V(scale(run,1.f/std::sqrt(support+.314f))));
                F walls=bell(19.f*(absF(slope)-.548f));
                F ring=bell(21.f*(shape-.179f))*smooth(3.2f,14.f,height);
                F furrow=bell(19.f*(shape-.242f))*smooth(6.f,20.f,height);
                reflectance=reflectance+visible*(.166f*walls-.015f+
                            (organ==0u?.153f:.071f)*(ring-.681f*furrow));
                F cortex=smooth(7.f,26.f,width)*smooth(9.f,30.f,height);
                if(any(possible&(cortex>0.f))){
                    // The fibre field is advected by the same internode.
                    // Softened transverse coordinates stay finite even on
                    // a degenerate section with no preferred growth plane.
                    Vec longitudinal=scale(run,1.f/std::sqrt(support+.314f));
                    Vec cross=cross3(b.axis,longitudinal);
                    F u=sel(possible,slope,F(0.f));
                    F v=sel(possible,dot(n,V(cross)),F(0.f));
                    F h=sat(tip);
                    F depth=b.length*(h*2.f-1.f);
                    V chart(u*3.77f,v*3.77f,depth*8.6f+7.13f*cuticle.y);
                    F wood=noise(chart);
                    F weather=noise(chart*3.281f+V(.281f,wood*.747f,.143f));
                    F lenticel=pow16(sat(sine(17.81f*u+4.83f*v+wood)))*
                               bell(6.4f*(.21f+weather));
                    F filament=sine(19.77f*u+12.21f*v+2.66f*wood+3.26f*h);
                    F node=bell(34.f*(shape-.096f-.023f*weather));
                    reflectance=reflectance+cortex*(.174f*wood+.117f*weather+
                        .086f*filament+.283f*lenticel-.197f*node);
                    n=sel(possible&(cortex>0.f),norm(n+V(longitudinal)*(cortex*(.086f*filament+.074f*weather))),n);
                }
            }
            paint=dryLeaves(cuticle,b.drought)*reflectance;
            // Light is continuous across the connected axial cortex.
            tip=F(.586f);
        }else if(b.kind==6&&b.metric<.999f){
            V tissue=mix(V(.049f,.169f,.058f),V(.384f,.511f,.121f),sat(.315f*b.seed+.618f*tip));
            paint=dryLeaves(tissue,b.drought);
        }
        const Bole* stem=b.kind==9&&b.seed>=1.f?&boles[size_t(b.seed)-1]:nullptr;
        V tissuePoint=stem?d*front-V(stem->base):V(0);
        if(stem&&offset)tissuePoint=tissuePoint+offset->shift;
        if(b.kind==9){
            float seed=stem?stem->seed:b.seed;
            V bark=p-axis*v;
            // Large bark plates occupy a single tissue space even
            // across a bending limb. Finer pores follow local fibres.
            V sample=stem?tissuePoint*(2.11f/(.045f+std::min(.21f,stem->girth)))+
                          V(seed*5.1f,seed*6.8f,seed*3.4f):
                          bark*24.7f+axis*(v*2.7f+seed*6.8f);
            F crease=noise(sample);
            F width=pixel*t,pore=0,barkScales=0;
            if(any(width<.018f))pore=noise(sample*3.87f+V(crease*.18f,0,0))*smooth(.018f,.004f,width);
            if(any(width<.007f))barkScales=noise(bark*173.f+axis*(v*63.f))*smooth(.007f,.002f,width);
            F grooved=bell(crease*7.7f+.36f*pore);
            F sap=smooth(.19f,.56f,pore+.41f*crease+.30f*barkScales);
            F grooves=sat(.43f+.498f*crease+.27f*pore+.14f*seed+.21f*barkScales);
            V barkColor=mix(V(.111f,.081f,.041f),V(.536f,.423f,.307f),grooves);
            barkColor=mix(barkColor,V(.24f,.39f,.212f),sap*.71f);
            barkColor=barkColor*(1.f-.36f*grooved);
            paint=stem?barkColor*V(stem->stain):barkColor;
            // Thick limbs of a birch are white as the stem, twigs dark and reddish.
            if(stem&&stem->pale)paint=mix(paint*V(.80f,.72f,.70f),birch::bark(bark,axis,v+20.f,width,seed,.0f),F(smooth1((b.radius-.013f)*(1.f/.034f))));
        }
        // The small lateral and its parent share one light aperture.
        F ao=.91f,rough=.213f,beam=1.f;
        if(stem)collar(*stem,tissuePoint,d,b.radius,pitch,alpha,paint,n,ao,rough,beam);
        const metropolis::LampWanted lampsFor_(alpha>0.f,5);V energy=stem?conduct(*stem,tissuePoint,d,t,paint,n,ao,rough,beam):
                     b.kind==9?foliage::flux.shade<0>(paint,n,-d,d*t,.91f,.213f):
                           foliage::flux.shade<1>(paint,n,-d,d*t,.61f+.39f*tip,.42f);
        if(b.kind==6&&b.rind&&foliage::branchLight.active){
            F pending=depth;
            foliage::branchLight.lay(energy,alpha,t,sel(alpha>.5f,t*1.e-6f,depth),pending);
        }else if(b.kind==9&&foliage::branchLight.active)foliage::branchLight.lay(energy,alpha,t,sel(alpha>.5f,t*1.e-6f,depth),depth);
        else{
            color=foliage::flux.composite(color,energy,alpha,t);
            depth=sel(alpha>.5f,t*1.e-6f,depth);
        }
    }
    #include "leaf-sprigs.hpp"
    inline bool shadow(const Blade& b,V receiver,V& color,F pixelSize,F& beam)const{
        // Only shadow contacts require the world-space receiver box.
        Vec bounds{.01f+b.radius+b.length*std::abs(b.axis.x),
                    .01f+b.radius+b.length*std::abs(b.axis.y),
                    .01f+b.radius+b.length*std::abs(b.axis.z)};
        Vec lower=diff(b.center,bounds),upper=add(b.center,bounds);
        if(!any((receiver.x>lower.x)&(receiver.x<upper.x)&(receiver.y>lower.y)&
            (receiver.y<upper.y)&(receiver.z>lower.z)&(receiver.z<upper.z)))return false;
        V center(b.center),axis(b.axis);
        if(b.kind==-8){
            beam=horizons[int(b.seed)].projected(receiver-center)*b.fade;
            if(body==0)horizons[int(b.seed)].seat(receiver-center,V(radialUp),key(),pixelSize,b.fade,color);
            return true;
        }
        if(b.kind==-6)return movingShade(b,receiver,color);
        if(b.kind==-5||b.kind==-7){
            V relative=receiver-center;
            F along=dot(relative,axis);
            V q=relative-axis*along;
            F footprint=dot(q,q)/(b.radius*b.radius);
            F longitudinal=sat(4.f*(1.f-sq(along/b.length)));
            if(body==0){
                auto valid=(footprint<1.f)&(longitudinal>0.f);
                if(!any(valid))return false;
                F visibility=mask(cones[int(b.seed)].penumbra(receiver,pixelSize,b.kind==-7),valid)*b.fade;
                if(ephemeris::enabled()){beam=visibility;return true;}
                V fill=foliage::flux.fill*V(.048f,.061f,.081f);
                color=color*(V(1)-V(.733f,.672f,.542f)*visibility)+fill*visibility;
                return true;
            }
            F penumbra=smooth(1.f,body==2?.647f:.239f,footprint);
            F shadow=penumbra*longitudinal*b.fade;
            if(body==2)color=color*(V(1)-V(.812f,.797f,.748f)*shadow);
            else color=color*(V(1)-V(.54f,.48f,.37f)*shadow);
            return true;
        }
        if(b.kind==-4){
            V relative=receiver-center;
            F along=dot(relative,axis);
            V q=relative-axis*along;
            F footprint=dot(q,q)/(b.radius*b.radius);
            F longitudinal=sat(3.f*(1.f-sq(along/b.length)));
            F penumbra=smooth(1.f,.756f,footprint);
            if(!any(penumbra*longitudinal>0.f))return false;
            F range2=dot(receiver,receiver);
            if(dapple.light==1.f&&!any((penumbra*longitudinal>0.f)&(range2>44.f*44.f)))return false;
            F holes=projections[int(b.seed)].transmit(q);
            F shade=penumbra*longitudinal*holes*b.fade;
            if(dapple.light>0.f)shade=shade*(1.f-dapple.gate(sqrtF(range2)));
            if(body==0&&ephemeris::enabled()){beam=.933f*shade;return true;}
            V indirect=foliage::flux.fill*V(.122f,.157f,.182f)*(.613f+.387f*dormancy);
            color=color*(V(1)-V(.727f,.613f,.483f)*shade)+indirect*shade;
            return true;
        }
        if(b.kind==-2||b.kind==-3){
            V relative=receiver-center;
            F along=dot(relative,axis);
            V side=relative-axis*along;
            F footprint=sq(along/b.length)+dot(side,side)/(b.radius*b.radius);
            F shade=sat(1.f-footprint)*b.fade;
            if(body==0&&ephemeris::enabled()){beam=.602f*shade;return true;}
            if(b.kind==-3){
                color=color*(V(1)-V(.59f,.467f,.306f)*shade)+foliage::flux.fill*V(.019f,.062f,.081f)*shade;
            }else color=color*(1.f-.37f*shade)+foliage::flux.fill*V(.018f,.025f,.039f)*shade;
            return true;
        }
        if(b.kind<0){
            V offset=receiver-center;
            F radius2=dot(offset,offset);
            if(b.kind==-10||b.kind==-11){
                radius2=hi(0.f,radius2+b.metric*sq(dot(offset,axis)));
                beam=sat(1.f-radius2/(b.radius*b.radius))*b.fade;
                return true;
            }
            if(b.kind==-12){
                F q=radius2/(b.radius*b.radius);
                beam=sq(sat(1.f-q))*b.fade*((1.f-b.seed)+b.seed/(1.f+100.f*q));
                return true;
            }
            if((b.kind==-1||b.kind==-9)&&b.metric<0.f)radius2=hi(0.f,radius2+b.metric*sq(dot(offset,axis)));
            F root=sat(1-radius2/(b.radius*b.radius));
            F occlusion=root*root*b.fade;
            // A stool excludes part of the upper hemisphere. Use only
            // the exposed soil sky fraction under the projected foliage.
            if(b.kind==-9){beam=sat(occlusion);return true;}
            V fill=body==0?foliage::flux.fill*V(.016f,.019f,.026f):V(.007f,.009f,.012f);
            color=color*(1-.44f*occlusion)+fill*occlusion;
            return true;
        }
        return false;
    }
    inline void shade(const Blade& b,V d,F pixel,V& color,F& depth,const Frame* terrain,const Horizon* horizon)const{
        V center(b.center),axis(b.axis);
        if(b.kind==9&&b.seed<-lyingSeed){windthrow(b,center,axis,d,pixel,color,depth);return;}
        if(b.kind==9&&b.seed<0){trunk(b,center,axis,d,pixel,color,depth);return;}
        if(b.kind==6||b.kind==9){tube(b,center,axis,d,pixel,color,depth);return;}
        if(b.kind==26){Reservoir::render(*this,b,center,axis,d,pixel,color,depth);return;}
        if(b.kind==4||b.kind==3||(b.kind>=14&&b.kind<19)){
            prism(b,center,axis,d,pixel,color,depth,terrain,horizon);
            return;
        }
        F proj=dot(center,axis),rd=dot(d,axis);
        F inv=1/hi(.00001f,1+b.metric*sq(rd));
        F t=(dot(d,center)+b.metric*rd*proj)*inv;
        V q=d*t-center;
        F dist=dot(q,q)+b.metric*sq(dot(q,axis))-b.radius*b.radius;
        F half=hi(.0000001f,b.radius*pixel*t);
        auto possible=(t>0)&(dist<half)&(t-b.length-b.radius<depth*1.e6f);
        if(!any(possible))return;
        if(b.kind==25){kiteSkin(b,center,d,pixel,color,depth,t,dist,inv);return;}
        if(b.kind==20){poreCap(b,d,pixel,color,depth,t,dist,inv);return;}
        if(b.kind==19){thicket(b,d,pixel,color,depth,t,dist,inv);return;}
        if(b.kind==grassStand){standLight(b,d,color,depth,t,dist,inv);return;}
        if(b.kind>=10&&b.kind<21){leafy(b,d,pixel,color,depth,t,dist,inv,possible,q);return;}
        t=t-sqrtF(hi(-dist,.29f*half)*inv);
        possible=possible&(t>0)&(t<depth*1.e6f);
        if(!any(possible))return;
        V p=d*t-center;
        F y=dot(p,axis);
        V n=norm(p+axis*(b.metric*y));
        F tip=sat(.5f+.5f*y/b.length);
        F alpha=mask(sat(.5f-.5f*dist/half)*b.fade,possible);
        F light=sqrtF(sat(dot(n,key())+.11f));
        F rim=pow4(1-sat(-dot(n,d)));
        V paint;
        if(b.kind>=25){
            paint=plumeColor(b,n,tip,p,pixel*t);
        }else if(b.kind==24){
            F texture=noise(p*429.f+V(b.seed*31.29f))*smooth(.006f,.0009f,pixel*t);
            F fleck=noise(p*1291.f+V(7.69f))*smooth(.0027f,.0005f,pixel*t);
            F pollen=sat(.511f+.811f*texture+.371f*fleck);
            V tint=mix(V(.631f,.192f,.038f),V(1.243f,.849f,.241f),pollen);
            paint=tint*(1.f+.111f*texture);
        }else if(b.kind>=21){
            V amber=b.seed<.334f?V(1.142f,.521f,.107f):b.seed<.632f?V(.123f,.589f,.717f):V(.972f,.871f,.642f);
            F band=pow4(sat(sine(tip*38.f)));
            V tint=b.kind==23?V(.063f,.129f,.141f):
                   b.kind==22?amber*.41f:mix(V(.082f,.056f,.032f),amber,.623f*band);
            paint=tint;
        }else if(b.kind==8){
            F cone=hi(.0001f,pixel*t);
            F frost=noise(p*19.f+V(.092f,b.seed*9.f,.211f));
            F sparkle=noise(p*119.f+V(.838f,b.seed*15.f,.327f))*smooth(.013f,.002f,cone);
            F sun=sat(dot(n,norm(key()-d)));
            F melt=smooth(.08f,.72f,tip+.119f*frost);
            V snow=V(.846f,.921f,.987f)*((.257f+.73f*light)*daylight);
            snow=snow+V(.17f,.245f,.386f)*((.33f-.29f*light)*daylight);
            snow=snow*(.944f+.063f*frost+.053f*sparkle);
            snow=snow+V(.661f,.755f,.899f)*(daylight*pow16(sun)*(.066f+.21f*sat(sparkle)));
            F edge=smooth(.016f,.137f,-dot(n,d));
            F contact=smooth(.52f,.848f,tip)*smooth(.003f,.098f,depth*1.e6f-t);
            alpha=alpha*edge*contact*.81f;
            paint=mix(color,snow,melt);
        }else if(b.kind==0){
            V base=V(.019f,.103f,.117f);
            V tint=b.seed<.29f?V(.856f,.279f,.149f):b.seed<.53f?V(.122f,.868f,.687f):V(.831f,.927f,.224f);
            F spine=bell((dot(n,V(.53f,.31f,-.41f))+.11f)*17.f);
            F rib=smooth(.52f,.89f,tip);
            paint=mix(base,tint,tip*.93f);
            paint=paint+V(.42f,.421f,.146f)*(.46f*tip*spine);
            paint=paint+V(.13f,.486f,.119f)*(rib*(.15f+.72f*rim));
        }else if(b.kind==5){
            paint=mix(V(.971f,.261f,.116f),V(1.34f,.78f,.36f),tip);
        }else if(b.kind==2){
            F facet=sat(.27f+.41f*b.seed+.23f*dot(n,axis));
            paint=mix(V(.091f,.081f,.094f),V(.562f,.493f,.461f),facet)*(body==0?F(1):.32f+.87f*light);
        }else paint=V(0);
        if(body==0&&(b.kind==0||b.kind==2||b.kind==5||b.kind>=21)){
            const metropolis::LampWanted lampsFor_(alpha>0.f,6);V power=(b.kind==2||b.kind>=25||(b.kind>=21&&b.kind<24))?foliage::flux.shade<0>(paint,n,-d,d*t,.74f+.26f*tip,.37f):
                foliage::flux.shade<1>(paint,n,-d,d*t,.74f+.26f*tip,.42f);
            color=foliage::flux.composite(color,power,alpha,t);
        }else color=mix(color,paint,alpha);
        depth=sel(alpha>.5f,t*1.e-6f,depth);
    }
    inline void distant(const Blade& b,V d,F pixel,V& color,F& depth,const Focus::Packet& offset)const{
        V center=V(b.center)-offset.shift,axis(b.axis);
        if(b.kind==9){
            if(b.seed<-lyingSeed)windthrow(b,center,axis,d,pixel,color,depth,&offset);
            else if(b.seed<0.f)trunk(b,center,axis,d,pixel,color,depth,&offset);
            else tube(b,center,axis,d,pixel,color,depth,&offset);
            return;
        }
        F rd=dot(d,axis),proj=dot(center,axis);
        F inv=1/hi(.00001f,1+b.metric*sq(rd));
        F local=(dot(d,center)+b.metric*rd*proj)*inv;
        V q=d*local-center;
        F t=focus.travel(local,&offset);
        F dist=dot(q,q)+b.metric*sq(dot(q,axis))-b.radius*b.radius;
        F half=hi(.0000001f,b.radius*pixel*t);
        auto possible=(t>0)&(dist<half)&(t-b.length-b.radius<depth*1.e6f);
        if(any(possible))leafy(b,d,pixel,color,depth,t,dist,inv,possible,q);
    }
    // Whole groups of 32 are skipped by their nearest member.
    template<class Visit> static void walk(const std::vector<Fragment>& row,bool grouped,int y,int x,uint32_t rayMask,const F& depth,const Visit& visit){
        size_t i=0;
        if(grouped)while(i+32<=row.size()){
            const auto* group=&row[i];
            i+=32;
            float limit=group[rowSize+32/rays].bound;
            if(limit>0.f&&!any(depth*1.e6f>limit))continue;
            uint32_t subset=group[y%rowSize].mask&group[rowSize+((x&31)/rays)].mask;
            for(;subset;subset&=subset-1)visit(group[__builtin_ctz(subset)]);
        }
        for(;i<row.size();i++)if((row[i].mask&rayMask)==rayMask)visit(row[i]);
    }
    void twigs(const Plot& plot,int x,int y,F column,V d,F pixel,V& color,F& depth,const Frame* terrain,const Horizon* horizon)const{
        const auto& row=plot.twigs(x,y);
        if(row.empty())return;
        const uint32_t rayMask=(1u<<(y%rowSize))|(1u<<(rowSize+((x&31)/rays)));
        auto offset=focus.active()?focus.at(x,y):Focus::Packet{};
        walk(row,true,y,x,rayMask,depth,[&](const Fragment& pick){
            if(pick.distance>0.f&&(!any(depth*1.e6f>pick.distance)||foliage::branchLight.shut(pick.distance)))return;
            const auto& shape=plot.wood[pick.index];
            auto visible=(column>shape.screen.x0)&(column<shape.screen.x1);
            if(!any(visible))return;
            V old=color;F previous=depth;
            foliage::flux.screened=mask(1.f,visible);
            if(focus.active()){
                if(offset.origin!=shape.plane)offset=focus.at(x,y,shape.plane);
                distant(shape,d,pixel,color,depth,offset);
            }else shade(shape,d,pixel,color,depth,terrain,horizon);
            color=sel(visible,color,old);depth=sel(visible,depth,previous);
        });
    }
    inline void branches(int x,int y,F lanes,V d,F pixel,V& color,F& depth)const{
        auto offset=focus.active()?focus.at(x,y):Focus::Packet{};
        int bin=tileAt(x/32,y/rowSize);
        uint32_t rayMask=(1u<<(y%rowSize))|(1u<<(rowSize+((x&31)/rays)));
        const F column=x+lanes*.5f;
        const auto& row=tiles[bin];
        auto visit=[&](const Fragment& pick){
            if(pick.distance>0.f&&(!any(depth*1.e6f>pick.distance)||foliage::branchLight.shut(pick.distance)))return;
            const auto& shape=list[pick.index];
            V old=color;F previous=depth;
            auto visible=(column>shape.screen.x0)&(column<shape.screen.x1);
            if(!any(visible))return;
            foliage::flux.screened=mask(1.f,visible);
            if(focus.active()&&shape.kind>=9&&shape.kind<14){
                if(offset.origin!=shape.plane)offset=focus.at(x,y,shape.plane);
                distant(shape,d,pixel,color,depth,offset);
            }else shade(shape,d,pixel,color,depth,nullptr,nullptr);
            color=sel(visible,color,old);depth=sel(visible,depth,previous);
        };
        walk(row,indexed,y,x,rayMask,depth,visit);
        if(const auto* plot=plotAt(x,y))twigs(*plot,x,y,column,d,pixel,color,depth,nullptr,nullptr);
        foliage::flux.screened=1.f;
    }
    // The projected receiving surface follows the resolved canopy or
    // rock, even when it stands between the lens and a distant hillside.
    // The angular pencil and terrain pages are the ground shader's own.
    inline void settle(const Frame* terrain,const Horizon* horizon,V d,F pixel,V& color,F mistMoment=0.f)const{
        auto& field=foliage::flux;

        field.crownLight=nullptr;
        // shadeworld uses the planet-local chart directly when
        // the camera no longer needs a polar terrain lattice.
        if(!terrain&&afloat&&field.cast&&any(field.coverage>.0001f)){
            const auto here=field.coverage>.0001f;const F metre=mask(field.moment/hi(.0001f,field.coverage),here);
            const auto masks=field.cast(field.city,d,metre*1.e-6f,pixel,field.normal,mask(field.coverage,here));
            alignas(64) float q[sizeof(F)/4];std::memcpy(q,civ::plantSky(),sizeof q);F free;std::memcpy(&free,q,sizeof free);
            field.screen(color,masks[0],masks[1],free+.153f*(1.f-free));return;
        }
        if(!terrain||!any(field.coverage>.0001f))return;
        auto valid=field.coverage>.0001f;
        F metre=mask(field.moment/hi(.0001f,field.coverage),valid);
        auto p=Ray(*terrain,d,pixel).at(metre);
        Intersection hit{};
        hit.coverage=mask(field.coverage,valid);
        hit.t=metre*1.e-6f;
        hit.up=norm(V(terrain->up)+p.dp*(1.f/terrain->r));
        hit.dp=p.dp;
        hit.field.bed=p.delta+terrain->clearance;
        // The mist spans a chord, not a single receiver. Map its
        // depth variance onto the plane perpendicular to each star.
        // A uniform disk of radius r has variance r²/4 per axis.
        auto radius2=[&](V axis){
            // The local horizon clips against a great-circle normal.
            // Project the path variance onto this normal. Lateral
            // displacement parallel to the horizon cannot raise a star.
            F cross=sat(1.f-sq(dot(d,axis)));
            F elevation=dot(hit.up,axis);
            F vertical=sq(dot(d,hit.up)-dot(d,axis)*elevation)/hi(1.e-6f,1.f-sq(elevation));
            cross=lo(cross,vertical);
            return (4.f*mistMoment)*cross/hi(.0001f,field.coverage);
        };
        F occlusion=1.f,keyBeam=1.f,redBeam=1.f;
        {
            auto cast=shadeworld::query(*terrain,hit,horizon,0,radius2(field.sun));
            keyBeam=cast.vis;
            // Keep planetary bounce independent of open sky fraction.
            occlusion=sat(cast.open+.153f*cast.hit);
        }
        if(any((field.visible.second.x+field.visible.second.y+field.visible.second.z)>0.f))
            redBeam=shadeworld::query(*terrain,hit,horizon,1,radius2(field.amber)).vis;
        if(field.cast){
            auto masks=field.cast(field.city,d,hit.t,pixel,hit.up,hit.coverage);
            keyBeam=keyBeam*masks[0];redBeam=redBeam*masks[1];
            {alignas(64) float q[sizeof(F)/4];std::memcpy(q,civ::plantSky(),sizeof q);F free;std::memcpy(&free,q,sizeof free);occlusion=occlusion*(free+.153f*(1.f-free));}      // houses take sky; .153 = what their walls give back, the engine's own share for blocked directions
        }
        field.screen(color,keyBeam,redBeam,occlusion);
    }
    // What stones, trunks and crowns leave of the two suns at one point of the sight line: the pass over the soil in draw(), asked at a blade.
    inline void cast(int x,int y,F lanes,V d,F pixel,F range,F& first,F& second,bool trunks=true,bool stones=true)const{
        const Activity bank=activity(x,y);
        TreeRange::Soil trunk{0,0,0,0};
        if(trunks)for(unsigned bits=bank.support;bits;bits&=bits-1){
            const auto& patch=part(__builtin_ctz(bits));
            if(const auto* block=patch.stands.seen(patch,x,y))block->support(x,y,d,pixel,range,trunk);
        }
        F stone=0,warm=0,canopy=1;
        if(stones&&leafColumns){
            const int bin=tileAt(x/32,y/rowSize);
            const uint32_t rayMask=(1u<<(y%rowSize))|(1u<<(rowSize+((x&31)/rays)));
            const F column=x+lanes*.5f;
            const V receiver=d*range;
            const bool localPenumbra=dapple.light==1.f&&!any(dot(receiver,receiver)>44.f*44.f);
            for(unsigned bits=bank.shade;bits;bits&=bits-1){
                const auto& patch=part(__builtin_ctz(bits));
                const auto& group=patch.tiles[bin];
                for(int j=0,last=patch.shadows[bin];j<last;j++){
                    const auto& pick=group[j];
                    if((pick.mask&rayMask)!=rayMask||(pick.bound<0&&localPenumbra))continue;
                    if(!any(absF(range-pick.distance)<std::abs(pick.bound)))continue;
                    const auto& shape=patch.list[pick.index];
                    if(shape.kind>=0||shape.kind<=-8)continue;       // herbs and open sky stay those of the bed
                    V unused(0.f);F beam=0;
                    if(!patch.shadow(shape,receiver,unused,pixel*range,beam))continue;
                    beam=mask(beam,(column>shape.screen.x0)&(column<shape.screen.x1));
                    if(shape.kind==-5)stone=hi(stone,beam);
                    else if(shape.kind==-7)warm=hi(warm,beam);
                    else canopy=canopy*(1.f-beam);
                }
            }
        }
        first=(1.f-sat(trunk.shade))*(1.f-stone)*canopy;
        second=(1.f-sat(trunk.amber))*(1.f-warm);
    }
    IN_LEAVES void draw(int x,int y,F lanes,V d,F pixel,V& color,F& depth,const Frame* terrain=nullptr,const Horizon* horizon=nullptr,F* illuminated=nullptr,bool* splitMist=nullptr)const
#ifdef PART_LEAVES
    {
        foliage::flux.coverage=0.f;foliage::flux.screened=1.f;
        foliage::flux.moment=0.f;foliage::flux.visible={};foliage::flux.adjusted=false;
        const Activity bank=activity(x,y);
        if(body==0){
            if(submerged::view.active)riverBed(x,y,d,pixel,color,depth);
            auto& field=foliage::flux;
            field.coneAngle=pixel;
            field.receiveCrown();
            // The same early return applies when all of the packet's
            // receivers are inside the verified root-free volume. Keep
            // the independent explicit supports and brush checks.
            const bool clear=barrenStand||clearing.contains(d,depth);
            if(clear&&!bank.support&&!bank.branches&&!bank.crowns&&
               (!leafColumns||(!(bank.leaves|bank.solid|bank.shade)&&!droplets&&!part(0).later(depth)&&
                 !(brush.active&&brush.filled)&&!dapple.active()))){
                field.crownLight=nullptr;
                return;
            }
            TreeRange::Soil occlusion{0,0,0,0};
            for(unsigned bits=bank.support;bits;bits&=bits-1){
                const auto& patch=part(__builtin_ctz(bits));
                if(const auto* block=patch.stands.seen(patch,x,y))block->support(x,y,d,pixel,depth*1.e6f,occlusion);
            }
            if(!clear){
                if(horizon)StandOptics::ridges(*this,*horizon,d,pixel,color,depth);
                StandOptics::apply(*this,d,pixel,color,depth,occlusion);
            }
            if(ephemeris::enabled())
                field.groundShadow(color,occlusion.shade,depth,occlusion.amber,leafColumns>0);
            else color=color*(V(1.f)-V(.762f,.691f,.619f)*occlusion.shade);
            foliage::branchLight.begin();
            if(any(occlusion.alpha>0.f)){
                V bark=occlusion.stain*occlusion.light;
                const metropolis::LampWanted lampsFor_(occlusion.alpha>0.f,7);V power=foliage::flux.shade<0>(bark,occlusion.stem,-d,d*occlusion.shaft,.73f,.22f);
                F hold=sel(occlusion.alpha>.5f,occlusion.shaft*1.e-6f,depth);
                foliage::branchLight.lay(power,occlusion.alpha,occlusion.shaft,hold,depth);
            }
        }
        // Distant trees come after all that grows near the eye, which may
        // hide them. The shade that falls on the ground meanwhile belongs to
        // the plants that root there. Distant boughs keep the open light.
        auto distantTrees=[&,sunny=foliage::flux.overhead,warm=foliage::flux.cool]{
            auto& field=foliage::flux;
            const F first=field.overhead,second=field.cool;
            field.overhead=sunny;field.cool=warm;
            field.screened=1.f;
            for(unsigned bits=bank.crowns;bits;bits&=bits-1){
                const auto& patch=part(__builtin_ctz(bits));
                if(const auto* block=patch.stands.seen(patch,x,y))block->draw(x,y,d,pixel,color,depth);
            }
            for(unsigned bits=bank.branches;bits;bits&=bits-1){
                const auto& patch=part(__builtin_ctz(bits));
                const auto* block=patch.stands.seen(patch,x,y);
                if(block&&block->hasResolved)block->resolved->branches(x,y,lanes,d,pixel,color,depth);
            }
            field.overhead=first;field.cool=second;
        };
        if(body==0&&leafColumns==0){
            distantTrees();
            foliage::flux.screened=1.f;
            if(branchLeaves&bank.branches)drawLeaves(x,y,lanes,d,color,depth,0,branchLeaves&bank.branches,true);
            foliage::branchLight.finish(color,depth);
            settle(terrain,horizon,d,pixel,color);if(illuminated)*illuminated=*illuminated+(1.f-*illuminated)*foliage::flux.coverage;return;}
        int bin=tileAt(x/32,y/rowSize);
        uint32_t rayMask=(1u<<(y%rowSize))|(1u<<(rowSize+((x&31)/rays)));
        const F column=x+lanes*.5f;
        const F receiverDepth=depth*1.e6f;
        const V receiver=d*receiverDepth;
        const bool localPenumbra=body==0&&dapple.light==1.f&&!any(dot(receiver,receiver)>44.f*44.f);
        const int start=body==0||body==2||body==3?0:1;
        // Darken the actual receiving terrain before any occluding stem
        // or stone. Enumeration order is independent of task scheduling.
        F stone=0,warmStone=0,canopy=1,closure=1,herb=1,amberHerb=1;
        for(int pass=start;pass<(body==0?3:2);pass++){
            // Defer closed herbaceous organs. Their optical depth
            // also matters to the flattened shoulder that follows.
            if(pass==2){
                foliage::flux.screened=1.f;
                drawLeaves(x,y,lanes,d,color,depth,bank.leaves,0,true,2);
                drawLeaves(x,y,lanes,d,color,depth,0,bank.branches&branchLeaves,true);
                foliage::branchLight.finish(color,depth);
                foliage::branchLight.begin();
            }
            if(pass==1&&body==0&&any((stone>0.f)|(warmStone>0.f)|(canopy<1.f)|(closure<1.f)))
            {
                F beam=1.f-(1.f-stone)*canopy;
                foliage::flux.groundShadow(color,beam,depth,warmStone,true,1.f-closure);
            }
            if(pass==1&&body==0&&any((herb<1.f)|(amberHerb<1.f))){
                // Project onto the substrate before its own leaves.
                // Keep the receiver of the leaves unoccluded by itself.
                auto& field=foliage::flux;
                F a=field.overhead,b=field.cool;
                field.groundShadow(color,1.f-herb,depth,1.f-amberHerb,true);
                field.overhead=a;field.cool=b;
            }
            if(pass==1&&body==0){
                // The ground has its shade now. Leaves near the eye first,
                // then all parts together, the nearest spray or bough first.
                foliage::flux.screened=1.f;
                drawLeaves(x,y,lanes,d,color,depth,bank.leaves,0,true,1);
                struct Head {const Garden* patch;const Fragment *at,*end;} heads[32];
                int count=0;
                auto ahead=[&](Head& h){
                    while(h.at!=h.end&&(h.at->mask&rayMask)!=rayMask)++h.at;
                    return h.at!=h.end;
                };
                for(unsigned bits=bank.solid;bits;bits&=bits-1){
                    const auto& patch=part(__builtin_ctz(bits));
                    const auto* group=patch.tiles[bin].data();
                    Head h{&patch,group+patch.shadows[bin],group+patch.branchEnd[bin]};
                    if(ahead(h))heads[count++]=h;
                }
                while(count){
                    int k=0;
                    for(int i=1;i<count;i++)if(heads[i].at->distance<heads[k].at->distance)k=i;
                    const Garden& patch=*heads[k].patch;
                    const Fragment& pick=*heads[k].at;
                    // Everything left is farther still.
                    if(pick.distance>0.f&&(!any(depth*1.e6f>pick.distance)||foliage::branchLight.shut(pick.distance)))break;
                    ++heads[k].at;
                    if(!ahead(heads[k])){--count;for(int i=k;i<count;i++)heads[i]=heads[i+1];}
                    const auto& shape=patch.list[pick.index];
                    auto visible=(column>shape.screen.x0)&(column<shape.screen.x1);
                    if(!any(visible))continue;
                    V old=color;F previous=depth;
                    foliage::flux.screened=mask(1.f,visible);
                    patch.shade(shape,d,pixel,color,depth,terrain,horizon);
                    color=sel(visible,color,old);depth=sel(visible,depth,previous);
                }
                for(unsigned bits=bank.solid;bits;bits&=bits-1){
                    const auto& patch=part(__builtin_ctz(bits));
                    if(patch.twigsAt(x>>4,y/8))if(const auto* plot=patch.plotAt(x,y))
                        patch.twigs(*plot,x,y,column,d,pixel,color,depth,terrain,horizon);
                }
                distantTrees();
                continue;
            }
            for(unsigned bits=pass?bank.solid:bank.shade;bits;bits&=bits-1){
                const auto& patch=part(__builtin_ctz(bits));
                const auto& group=patch.tiles[bin];
                int pivot=start?0:patch.shadows[bin];
                int next=body==0?patch.branchEnd[bin]:int(group.size());
                int first=pass==2?next:pass?pivot:0;
                int last=pass==2?patch.standStart[bin]:pass?next:pivot;
                for(int j=first;j<last;j++){
                    if((group[j].mask&rayMask)!=rayMask)continue;
                    auto& pick=group[j];
                    if(!pass){
                        if(pick.bound<0&&localPenumbra)continue;
                        if(!any(absF(receiverDepth-pick.distance)<std::abs(pick.bound)))continue;
                    }else if(!start&&pick.distance>0.f&&!any(depth*1.e6f>pick.distance))continue;
                    auto& shape=patch.list[pick.index];
                    if(shape.kind<0){
                        const F z=start?depth*1.e6f:receiverDepth;
                        if(start&&!any(absF(z-pick.distance)<std::abs(pick.bound)))continue;
                        if(shape.kind==-13){
                            // The nearest exposed section of the shaft is
                            // resolved. A Lambertian plate receives the angle
                            // subtended in azimuth, limited by stalk height.
                            V a(shape.axis),p=V(shape.center)-receiver;
                            float r=shape.seed,h=shape.length;
                            F off=dot(p,p),r2=r*r;
                            auto live=(column>shape.screen.x0)&(column<shape.screen.x1)&(off<25.f*r2);
                            if(!any(live))continue;
                            F k=mask(sat((25.f-off/r2)/16.f)*shape.fade,live);
                            F radius=sqrtF(hi(off,r2)),q=r/radius;
                            F azimuth=.5f-sqrtF(hi(0.f,1.f-q))*(.5f-q*(.0678467f-q*(.0246853f-q*.0068098f)));
                            F aperture=azimuth*(h*h)/(h*h+sq(radius-r)*(1.f+q*(.42f+.36f*q)));
                            closure=closure*(1.f-k*aperture);
                            // Closest point between the finite shaft and each
                            // actual solar direction with detector support.
                            F along=dot(a,p);
                            auto direct=[&](V axis){
                                F ca=dot(a,axis),cs=dot(p,axis);
                                F t=lo(h,hi(.35f*r,(cs*ca-along)/hi(.00001f,1.f-sq(ca))));
                                F d=cs+ca*t;
                                F radial=hi(0.f,off+t*(2.f*along+t)-sq(d));
                                F width=hi(r*.154f,pixel*z+.008f*absF(d));
                                F visibility=sat(.5f+(r2-radial)/(2.f*r*width));
                                return mask(k*visibility*lo(1.f,2.1f*r2/sq(width)),d>0.f);
                            };
                            herb=herb*(1.f-direct(V(sun)));
                            const auto s=ephemeris::sun().amber;
                            amberHerb=amberHerb*(1.f-direct(V(float(s.x),float(s.y),float(s.z))));
                            continue;
                        }
                        V old=color;
                        F beam=0;
                        if(!patch.shadow(shape,start?d*z:receiver,color,pixel*z,beam))continue;
                        auto visible=(column>shape.screen.x0)&(column<shape.screen.x1);
                        // The strongest silhouette bounds correlated solids.
                        // Independent translucent sprays multiply transmission.
                        beam=mask(beam,visible);
                        if(shape.kind==-5)stone=hi(stone,beam);
                        else if(shape.kind==-7)warmStone=hi(warmStone,beam);
                        else if(shape.kind==-10)herb=herb*(1.f-beam);
                        else if(shape.kind==-11)amberHerb=amberHerb*(1.f-beam);
                        else if(shape.kind==-8||shape.kind==-9||shape.kind==-12)closure=closure*(1.f-beam);
                        else canopy=canopy*(1.f-beam);
                        color=sel(visible,color,old);
                    }else{
                        V old=color;
                        F previous=depth;
                        auto visible=(column>shape.screen.x0)&(column<shape.screen.x1);
                        if(!any(visible))continue;
                        foliage::flux.screened=mask(1.f,visible);
                        patch.shade(shape,d,pixel,color,depth,terrain,horizon);
                        color=sel(visible,color,old);
                        depth=sel(visible,depth,previous);
                    }
                }
            }
        }
        if(body==0){
            foliage::flux.screened=1.f;
            auto& layers=foliage::branchLight;
            if(layers.filled){
                // Surface stones can arrive after a stored chamber.
                // Discard the obscured contacts before any blade is laid.
                // A closer surface already contains the correct weight.
                F open=1.f;
                auto clip=[&](foliage::BranchLight::Contact& contact){
                    auto front=contact.time<depth*1.e6f;
                    contact.weight=mask(contact.weight,front);
                    contact.transmit=sel(front,contact.transmit,F(1.f));
                    open=open*contact.transmit;
                };
                clip(layers.first);
                for(auto& contact:layers.layers)clip(contact);
                layers.area=1.f-open;
            }
            drawLeaves(x,y,lanes,d,color,depth,bank.leaves,0);
            // The clumps come after the blades. Solids have set the depth,
            // and a ray closed by near blades never opens a clump.
            // One row over all parts, the nearest first, so that a near clump
            // closes the ray before a far one is lit, whichever part has it.
            struct Row {const Garden* patch;const Fragment *next,*end;} rows[32];
            int live=0;
            const auto seek=[&](Row& row){
                while(row.next!=row.end&&(row.next->mask&rayMask)!=rayMask)++row.next;
                return row.next!=row.end;
            };
            for(unsigned bits=bank.solid;bits;bits&=bits-1){
                const Garden& patch=part(__builtin_ctz(bits));
                const auto& group=patch.tiles[bin];
                rows[live]={&patch,group.data()+patch.standStart[bin],group.data()+group.size()};
                if(seek(rows[live]))++live;
            }
            while(live){
                int k=0;
                for(int i=1;i<live;++i)if(rows[i].next->distance<rows[k].next->distance)k=i;
                Row& row=rows[k];
                const Fragment& pick=*row.next;
                const Garden& patch=*row.patch;
                auto ahead=depth*1.e6f>pick.distance;
                if(!any(ahead))break;
                if(layers.filled&&!any(layers.reach>pick.distance)&&!any((1.f-layers.area>.0015f)&ahead))break;
                ++row.next;
                if(!seek(row))row=rows[--live];
                const auto& shape=patch.list[pick.index];
                auto visible=(column>shape.screen.x0)&(column<shape.screen.x1);
                if(!any(visible))continue;
                foliage::flux.screened=mask(1.f,visible);
                patch.shade(shape,d,pixel,color,depth,terrain,horizon);
            }
            foliage::flux.screened=1.f;
            F mistMoment=0.f;
            layers.finish(color,depth);
            const auto drops=[&]{
                const bool far=part(0).late&&part(0).late->any;
                for(unsigned bits=droplets|(far?1u:0u);bits;bits&=bits-1){
                    const int k=__builtin_ctz(bits);const auto& patch=far&&!k?part(0).fallsFor(depth,terrain):part(k);
                    if(!patch.spray.empty()||!patch.plumes.empty())patch.drawRapids(x,y,column,d,depth,color,mistMoment);
                }
            };
            if(littoral::energySea())drops();
            settle(terrain,horizon,d,pixel,color,mistMoment);
            brush.receive(d,depth,pixel,color);
            dapple.receive(d,depth,pixel,color,splitMist);
            if(!littoral::energySea())drops();
            if(illuminated)*illuminated=*illuminated+(1.f-*illuminated)*foliage::flux.coverage;
        }
    }
#else
    ;
#endif
};
}
#ifdef PART_TREES
namespace peri::geo::crownPopulation {
IN_TREES const Survey& survey(){
    // Integrate all seeds in a fixed order. Averaging the areas before
    // normalizing keeps a small sparse form from carrying the weight of
    // a large dense one. The individual tree paths use the same moments.
    static const Survey population=[](){
        Survey result;
        using Forms=Garden::CrownForms;
        static_assert(Forms::kinds==sizeof(result.formArea)/sizeof(float));
        for(int k=0;k<Forms::kinds;k++){
            double top=0.,edge=0.,center=0.,covered=0.,profile=0.;
            for(int i=0;i<Forms::perKind;i++){
                const auto& m=Forms::moments(k,i);
                const double a=double(m.r)*m.r,b=double(m.r)*m.h;
                top+=a;edge+=b;center+=m.r*(m.y+Forms::rise(k));
                covered+=a*m.topOpacity;profile+=b*m.edgeOpacity;
            }
            result.formArea[k]=float(top/Forms::perKind);
            result.formSide[k]=float(edge/Forms::perKind);
            result.formCenter[k]=float(center/Forms::perKind);
            if(top>0.)result.topOpacity[k]=float(covered/top);
            if(edge>0.)result.edgeOpacity[k]=float(profile/edge);
        }
        return result;
    }();
    return population;
}
}
#ifndef PERI_ROOTS_ONLY
namespace peri::geo::newland {
// Before the first camera. The height-only server reads the same root
// addresses without constructing any of the optical fields.
inline const bool projectedCover=[]{
    foliage::Field::landFloor=&landFloor::colour;
    return resolveCover();
}();
}
#endif
#endif
#include "leaf-inventory.hpp"
#ifdef PART_SPROUT
namespace peri::bladeMeasure {
IN_SPROUT const Table& runnerExposure(){
    // Both the root pigment and the far receiver ask this integral.
    // The emitter is immutable. Its live pigment and moisture are the
    // inputs of the table, evaluated again for each growing site.
    static const Table value([](Census& q,float living,float water){
        for(unsigned family=0;family<geo::Garden::GrassStand::families;++family){
            q.start(geo::Garden::sowCell(5));
            geo::Garden::GrassStand::population(family,{living,living,living},water,
                [&](bool,Vec a,Vec b,Vec side,float l,float r,Vec low,Vec high,float amount,auto...){
                    q.emit(a,b,side,l,r,low,high,amount);
                },1.f);
            q.finish();
        }
    });
    return value;
}
IN_SPROUT const Directions& directions(){
    // Both the root pigment and the far receiver ask this integral.
    // The emitter is immutable. Its live pigment and moisture are the
    // inputs of the table, evaluated again for each growing site.
    static const Directions value([](Census& q,float water,float sideways){
        const float living=1.f;
        for(unsigned family=0;family<geo::Garden::GrassStand::families;++family){
            q.start(geo::Garden::sowCell(5));
            geo::Garden::GrassStand::population(family,{living,living,living},water,
                [&](bool,Vec a,Vec b,Vec side,float l,float r,Vec low,Vec high,float amount,auto...){
                    const float bearing=family*2.39996323f;
                    const float east=sideways*std::cos(bearing),north=sideways*std::sin(bearing);
                    const auto project=[&](Vec p){return Vec{p.x-p.y*east,p.y,p.z-p.y*north};};
                    q.emit(project(a),project(b),project(side),l,r,low,high,amount);
                },1.f);
            q.finish();
        }
    });
    return value;
}
}
#endif
// put-life.py
// put-near.py
