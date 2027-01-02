#pragma once
#include "parts.hpp"
#include "fields.hpp"
#include "shoal.hpp"
#include "coast-travel.hpp"
#include <atomic>
#include <array>
#include <memory>
#include <new>
#include <mutex>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <thread>
#include <vector>
#include "polar-lens.hpp"
namespace peri::geo {
#include "marine-pressure.hpp"
#include "first-interval.hpp"
// An exact world-coordinate terrain field can have several zeros on a
// grazing ray. Store only a camera's radial visibility bounds. Colors and
// the field at the final contact always come from the analytic functions.
// The colour of the land as a mirror shows it: defined behind terrestrial.hpp.
inline bool mirrorGround(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
inline bool lakeWaves(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
inline bool riverFaces(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
inline bool seaCaps(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
inline bool lakeGlitter(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
inline bool lakeFoam(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
inline bool foamReach(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
// How far the water comes on foot: the share left at a height or depth over a bed of this fall.
inline F footShare(F level,V fall,float metres){const F away=absF(level)/hi(.0004f,len(fall));return 1.f/(1.f+sq(sq(away*(1.f/metres))));}
namespace terrestrial { inline V mirrored(V n,F altitude); }
inline bool wetEdge(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
inline bool lowSwash(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
inline bool waveBend(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
inline bool shoalCloud(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
struct Horizon {
    static constexpr int spokes=2048,steps=4288,lanes=sizeof(F)/4;
    static constexpr int groups=spokes/lanes;
    struct Key{
        double x,y,z;
        int id;
        float projection;
        double phase=0,solar=0;
        PolarLens lens{};
        bool sameStrip(const Key& q)const{
            return id==q.id && projection==q.projection && x==q.x && y==q.y && z==q.z && lens.sameArc(q.lens);
        }
        bool sameEye(const Key& q)const{
            return id==q.id && projection==q.projection && x==q.x && y==q.y && z==q.z && lens==q.lens;
        }
        bool operator==(const Key& q)const{
            return phase==q.phase && solar==q.solar && sameEye(q);
        }
    };
    // A rotating star changes the projected blocker but leaves each
    // geodetic bed height untouched. Only those scalar heights outlive a
    // light epoch. Their angular columns publish independently.
    static constexpr int blockRows=32;
    static_assert(blockRows%4==0);
    struct Fine;
    struct Place;
    struct Relief {
        std::once_flag refined;
        std::shared_ptr<Fine> detail;
        std::once_flag widerReady;
        std::shared_ptr<Relief> wider;
        std::once_flag broadReady;
        std::shared_ptr<Relief> broad;
        std::mutex guard;
        std::shared_ptr<Place> place;
        std::shared_ptr<Place> standing(const Frame& f){
            std::lock_guard<std::mutex> hold(guard);
            return place&&place->fits(f)?place:nullptr;
        }
        void keep(const std::shared_ptr<Place>& p){
            std::lock_guard<std::mutex> hold(guard);
            place=p;
        }
        // Sharing is by absolute world plane and angular sector. The
        // same unmoving eye may need a longer column at a later epoch.
        std::atomic<unsigned char> ready[groups][(steps+blockRows-1)/blockRows];
        std::unique_ptr<float[]> height;
        explicit Relief(int count):height(new float[spokes*count]){
            for(auto& lane:ready)for(auto& q:lane)q.store(0,std::memory_order_relaxed);
        }
    };
    std::shared_ptr<Relief> relief;
    // A ground hit needs light at only two nearby radial rows. Keep
    // terrain intersections independent of lighting so an oblique ray
    // never pays for a full column of solar occlusion tests.
    static constexpr int lightRows=16;
    static_assert(lightRows%4==0);
    struct Bands {
        std::atomic<uint64_t> lit[4]{{0},{0},{0},{0}};
        // 0: nobody has begun, 1: under construction, 2: published.
        std::atomic<unsigned char> build[256]{},crossing[256]{};
    };
    std::unique_ptr<Bands[]> bands;
    Key key;
    mutable std::once_flag broadReady;
    mutable std::unique_ptr<Horizon> secondary;
    const Horizon& broad()const{
        std::call_once(broadReady,[&](){
            auto full=key;
            full.lens={};
            if(!relief){secondary=std::make_unique<Horizon>(full,frame);return;}
            std::call_once(relief->broadReady,[&](){
                secondary=std::make_unique<Horizon>(full,frame);
                relief->broad=secondary->relief;
            });
            if(!secondary)secondary=std::make_unique<Horizon>(full,frame,relief->broad);
        });
        return *secondary;
    }
    inline F globalAzimuth(F az)const{return key.lens.grid?key.lens.global(az):az;}
    Frame frame;
    MarinePressure pressure;
    std::shared_ptr<const shoal::Response> breakers;
    Vec a,b;
    // Tile adjacent azimuths. A visibility search reads two nearby
    // spokes at every step. Keep their entire radial columns on a
    // short run of pages to reduce L1 set conflicts and dTLB pressure.
    static constexpr int stripe=32;
    static_assert(stripe%lanes==0 && spokes%stripe==0);
    int firstSample=1,lastSample=steps;
    int ridgeEnd=0;
    static constexpr int tiers=6;
    int boundaryRow[tiers],levels=0;
    // A negative entry is an internal publication point inside a
    // longer geometric tier. Everything already sealed can be read,
    // while the last open segment continues under the next owner.
    bool continues(int part)const{return boundaryRow[part]<0;}
    int through(int part)const{return continues(part)?~boundaryRow[part]:boundaryRow[part];}
    int covering(int row)const{
        int part=0;
        while(part+1<levels&&through(part)<row)++part;
        return part;
    }
    int beginAt(int part)const{return part?through(part-1)+1:firstSample;}
    int certificate(int part)const{
        return through(part)-(bands&&part+1<levels?lightRows:0);
    }
    // Once every radial block has an owner, only the last contributor
    // can publish this tier. A long crest refinement can outlast an
    // entire worker tile. Let the remaining cores run that work.
    struct Publication {std::mutex guard;std::condition_variable done;};
    // A row of Pelagos rays often asks seven workers for one azimuth.
    // Let them take disjoint radial spans of that same physical column.
    // Both endpoints of each span lie between complete four-knot shadow
    // groups. The final contributor applies the prefix maximum and light
    // interpolation in their original order, then publishes the column.
    // First five dyadic levels depend only on a cell's coarse
    // endpoints. Compute them on the threads that own those rows.
    // The ordered visibility pass chooses which values it consumes.
    struct ProbeBlock {
        static constexpr int width=32;
        ProbeBlock* next;
        int first;
        F top;
        unsigned active=0;
        struct Rows {F value[blockRows][width+1];};
        std::unique_ptr<Rows> rows;
    };
    struct alignas(64) Construction {
        std::atomic<int> next{0},done{0};
        std::atomic<ProbeBlock*> probes{nullptr};
        // The Place outlives every caller of calculate. A final owner
        // normally detaches this chain. Reclaim a partial tier too.
        ~Construction(){
            auto* p=probes.load(std::memory_order_relaxed);
            while(p){auto* next=p->next;delete p;p=next;}
        }
    };
    // Everything the ground and the eye decide between them: the radial
    // rows, the visibility profile, its published tiers and the land's
    // signed elevation. No light and no time enters. While the eye stands
    // still every new picture time reads and continues this same table.
    struct Place {
        float lattice[6*(steps+1)],origin[6*(steps+1)];
        float axisAt[spokes],reciprocal[spokes];
        F nativeEdge[groups];
        std::atomic<unsigned char> status[groups];
        Publication publication[groups];
        Construction work[tiers][groups];
        std::shared_ptr<float[]> samples,offsetAt,elevation;
        int firstSample=1,lastSample=steps,ridgeEnd=0;
        MarinePressure pressure;
        float r,eye,altitude,raw,level,clearance,low,high,lakeStage;
        Vec up;
        explicit Place(const Frame& f):r(f.r),eye(f.eye),altitude(f.altitude),raw(f.raw),level(f.level),
            clearance(f.clearance),low(f.low),high(f.high),lakeStage(f.lakeStage),up(f.up){
            for(auto& state:status)state.store(0,std::memory_order_relaxed);
        }
        bool fits(const Frame& f)const{
            return r==f.r&&eye==f.eye&&altitude==f.altitude&&raw==f.raw&&level==f.level&&
                   clearance==f.clearance&&low==f.low&&high==f.high&&lakeStage==f.lakeStage&&
                   up.x==f.up.x&&up.y==f.up.y&&up.z==f.up.z;
        }
    };
    std::shared_ptr<Place> place;
    float *lattice=nullptr,*origin=nullptr,*axisAt=nullptr,*reciprocal=nullptr;
    F* nativeEdge=nullptr;
    std::atomic<unsigned char>* status=nullptr;
    Publication* publication=nullptr;
    Construction (*work)[groups]=nullptr;
    std::shared_ptr<float[]> samples,offsetAt,elevation;
    void settle(const std::shared_ptr<Place>& p){
        place=p;
        lattice=p->lattice;origin=p->origin;axisAt=p->axisAt;reciprocal=p->reciprocal;
        nativeEdge=p->nativeEdge;status=p->status;publication=p->publication;work=p->work;
    }
    // The tables of light belong to one picture time. Hand their memory
    // to the next one instead of asking the kernel for zeroed pages.
    struct Sheet {
        std::unique_ptr<float[]> data;size_t size=0;
        float* get()const{return data.get();}
        explicit operator bool()const{return bool(data);}
        struct Idle {std::mutex guard;std::deque<std::pair<size_t,std::unique_ptr<float[]>>> all;};
        static Idle& idle(){static Idle* p=new Idle;return *p;}
        void open(size_t count){
            auto& bank=idle();
            {
                std::lock_guard<std::mutex> hold(bank.guard);
                for(auto p=bank.all.begin();p!=bank.all.end();++p)if(p->first==count){
                    data=std::move(p->second);size=count;
                    bank.all.erase(p);
                    return;
                }
            }
            data.reset(new float[count]);size=count;
        }
        Sheet()=default;
        Sheet(const Sheet&)=delete;
        Sheet& operator=(const Sheet&)=delete;
        ~Sheet(){
            if(!data)return;
            std::pair<size_t,std::unique_ptr<float[]>> oldest;
            auto& bank=idle();
            std::lock_guard<std::mutex> hold(bank.guard);
            bank.all.emplace_back(size,std::move(data));
            if(bank.all.size()>10){oldest=std::move(bank.all.front());bank.all.pop_front();}
        }
    };
    void awaitTier(int group,unsigned char state)const{
        // Wait just for the current odd state. A later tier may need
        // this caller to claim its first block before it can progress.
        auto changed=[&]{return status[group].load(std::memory_order_acquire)!=state;};
        for(int i=0;i<64;i++){
            if(changed())return;
            _mm_pause();
        }
        auto& gate=publication[group];
        std::unique_lock<std::mutex> hold(gate.guard);
        gate.done.wait(hold,changed);
    }
    // One column of the land's mirror image serves many packets of water
    // at once. All threads that ask for it build it together: first its
    // bands of sunlight, then slices of its rows. Every item reads only
    // published ground, light and eye, so no value depends on who builds
    // it or in which order. The signed elevations belong to the place and
    // stay as they are; the slices write the packed rows of this time.
    struct Draft {
        V tangent=V(0.f);
        F cell=0,scale=0;
        bool young=false;
        int room=0,soilRoom=0;
        std::vector<V> land,soil;
        std::vector<F> share;
        std::unique_ptr<std::atomic<unsigned char>[]> landState,soilState;
        void fit(int count,bool volcanic){
            young=volcanic;
            if(room<count){
                land.resize(count,V(0.f));
                landState.reset(new std::atomic<unsigned char>[count]);
                room=count;
            }
            if(young&&soilRoom<count){
                soil.resize(count,V(0.f));
                share.resize(count,F(0.f));
                soilState.reset(new std::atomic<unsigned char>[count]);
                soilRoom=count;
            }
            for(int i=0;i<count;i++)landState[i].store(0,std::memory_order_relaxed);
            if(young)for(int i=0;i<count;i++)soilState[i].store(0,std::memory_order_relaxed);
        }
    };
    // Drafts outlive the picture, so a new time does not ask the kernel
    // for fresh pages. There are never more than columns building at once.
    struct Drafts {std::mutex guard;std::vector<std::unique_ptr<Draft>> idle;};
    static Drafts& drafts(){static Drafts* all=new Drafts;return *all;}
    static std::unique_ptr<Draft> borrowDraft(){
        auto& all=drafts();
        {
            std::lock_guard<std::mutex> hold(all.guard);
            if(!all.idle.empty()){auto p=std::move(all.idle.back());all.idle.pop_back();return p;}
        }
        return std::make_unique<Draft>();
    }
    static void returnDraft(std::unique_ptr<Draft> p){
        auto& all=drafts();
        std::lock_guard<std::mutex> hold(all.guard);
        all.idle.push_back(std::move(p));
    }
    struct alignas(64) Weave {
        std::atomic<int> phase{0}; // 0 untouched, 1 opening, 2 shared out, 3 published
        std::atomic<int> nextBand{0},nextSlice{0},done{0};
        int bandCount=0,slices=0,chunks=0;
        unsigned char list[256];
        std::unique_ptr<Draft> draft;
    };
    std::unique_ptr<Weave[]> weave;
    // What remains to wait for is shorter than one item.
    static inline void rest(int& turns){
        if(++turns<2048)_mm_pause();
        else std::this_thread::yield();
    }
    Sheet sun,coast,boundary;
    static bool fineRidges(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
    #include "polar-detail.hpp"
    // A dyadic child contains every old world meridian and one new
    // midpoint. All ancestors use this eye, radial lattice and light.
    // The full first parent is also the existing ocean reflection chart.
    mutable std::once_flag priorReady;
    mutable std::unique_ptr<Horizon> predecessor;
    const Horizon& priorChart()const{
        if(key.lens.grid==1024)return broad();
        std::call_once(priorReady,[&](){
            auto parent=key;
            auto& arc=parent.lens;
            arc.grid/=2;
            arc.base=arc.base/2-spokes/4;
            arc.arrival=1.f;
            // Shift the same homogeneous chart into the parent arc.
            auto widen=[&](PolarLens::Line& line,int sign){
                auto term=[&](float a,float u,float v){return .5f*a+(spokes/4)*(u+sign*v);};
                line={term(line.zero,arc.tx.zero,arc.ty.zero),term(line.dx,arc.tx.dx,arc.ty.dx),
                      term(line.dy,arc.tx.dy,arc.ty.dy)};
            };
            widen(arc.neg,-1);widen(arc.pos,1);
            // sameStrip fixes the parent grid, limits, eye and pitch as
            // well as the child. Keep only the parent bed across lighting
            // epochs. Its light stays per epoch, its rows go with the bed.
            if(!relief){
                predecessor=std::make_unique<Horizon>(parent,frame);
                return;
            }
            std::call_once(relief->widerReady,[&](){
                predecessor=std::make_unique<Horizon>(parent,frame);
                relief->wider=predecessor->relief;
            });
            if(!predecessor)predecessor=std::make_unique<Horizon>(parent,frame,relief->wider);
        });
        return *predecessor;
    }
    inline F priorAz(F az)const{
        return key.lens.grid==1024?key.lens.global(az):.5f*az+float(spokes/4);
    }
    // Publish one monotone pressure profile. Interpolate the visibility
    // envelopes at corresponding world ranks before searching for a root.
    // Readers never see a partially corrected tier. A child only waits
    // on its parent, which has no dependency on the child or its neighbours.
    void settleArc(int group,int part,int begin,int limit,int column,F edge)const{
        const auto& parent=priorChart();
        nativeEdge[group]=edge;
        int first=group*lanes;
        int start=key.lens.grid==1024?
            ((key.lens.pole*1024+key.lens.base+first)/2)&(spokes-1):spokes/4+first/2;
        int left=start/lanes,right=((start+lanes/2+1)&(spokes-1))/lanes;
        const int parentPart=parent.covering(limit);
        parent.ready(left,parentPart);
        if(right!=left)parent.ready(right,parentPart);
        auto at=[&](int i){
            i&=spokes-1;
            return float(i+(i&-stripe)*(lastSample-firstSample+1));
        };
        // The parent taps span at most two fully acquired packets.
        // Load each packet once and interleave its midpoints. Wrapped
        // meridians and adjacent stripes keep their own row offsets.
        F a,b;
#ifdef __AVX512F__
        const int baseL=int(at(left*lanes)),baseR=int(at(right*lanes));
        for(int i=0;i<lanes;i++){
            a.v[i]=float(start%lanes+i/2);
            b.v[i]=float(start%lanes+(i+1)/2);
        }
        const I ix0=toI(a),ix1=toI(b);
#else
        for(int i=0;i<lanes;i++){
            a.v[i]=at(start+i/2);
            b.v[i]=at(start+(i+1)/2);
        }
#endif
        for(int i=begin;i<=limit;i++){
            int row=stripe*(i-firstSample+1);
            const float* p=parent.samples.get()+row;
#ifdef __AVX512F__
            F l=_mm512_loadu_ps(p+baseL);
            F r=left==right?l:F(_mm512_loadu_ps(p+baseR));
            F old=.5f*(F(_mm512_permutex2var_ps(l.v,ix0,r.v))+F(_mm512_permutex2var_ps(l.v,ix1,r.v)));
#else
            F old=.5f*(gather(p,a)+gather(p,b));
#endif
            float* dst=samples.get()+column+row;
            F fine=_mm512_loadu_ps(dst);
            _mm512_storeu_ps(dst,mix(old,fine,key.lens.arrival).v);
        }
    }
    IN_ROCKS explicit Horizon(const Key& k,const Frame& f,std::shared_ptr<Relief> shared={})
#ifdef PART_ROCKS
    :relief(std::move(shared)),key(k),frame(f){
        // Keep the omnidirectional broad phase local. Actual primary
        // samples and secant refinements resolve their own catchment.
        frame.radialProfile=true;
        // Keep the original sea-level profile on Pelagos. The airless,
        // volcanic and ice bodies use different radial pitch schedules
        // to resolve their smallest high-relief ridges in profile.
        static const bool certify=[]{
            const char* setting="1";
            return setting&&*setting=='1';
        }();
        // Match the mechanical plate sizes while retaining the fixed
        // Cartesian phases of the original radial lattice. The near
        // corridor can only matter while its samples are still active.
        // Pelagos reflects through broad() with the primary radial rank.
        // Magnification can refine azimuth but must keep that rank's pitch.
        bool close=certify&&(f.id==0||!key.lens.grid)&&f.clearance*.059f<24.f;
        const bool known=f.id==0&&f.landSheet.inside>0.;      // the crests of the sheet are steeper than those of the older land
        auto countAt=[&](int octave){
            // From one eighth to sixteen metres keep at least 128
            // pressure chords per doubling. At the maximum Glacia
            // schedule this is 3168 + 7 * (128 - 32) = 3840 rows.
            if(close&&octave>=-3&&octave<=3)return 128;
            if((f.id==0||f.id==3)&&dunes::enabled(f.id)&&f.desert.close)return octave<4?32:octave<13?256:128;
            return f.id==4?(octave<6?32:octave<13?256:128):
                   f.id==2||known?(octave<6?32:octave<13?128:64):
                   f.id==3?(octave<6?32:64):
                           (octave<6?16:octave<13?32:64);
        };
        static_assert(steps>=2*32+7*128+9*256+8*128); // low solved dunes
        int rows=0;for(int oct=-5;oct<=20;oct++)rows+=countAt(oct);
        if(rows>steps)throw std::runtime_error("Horizon schedule exceeds row storage");
        lastSample=rows;
        auto kept=relief?relief->standing(f):nullptr;
        settle(kept?kept:std::make_shared<Place>(f));
        if(f.id<2)sun.open(size_t(spokes)*(rows+1));
        if(f.id==0){
            coast.open(size_t(spokes)*(rows+16));
            if(!kept)place->elevation.reset(new float[spokes*(rows+16)]);
            elevation=place->elevation;
            echoPitch=(rows+31)&~15;
            softEcho.open(size_t(echoColumns)*echoPitch);
            ceiling.open(size_t(echoColumns)*(echoPitch/8));
            for(auto& state:echoState)state.store(0,std::memory_order_relaxed);
            weave=std::make_unique<Weave[]>(groups);
            if(!kept)place->pressure.prepare(f);
            pressure=place->pressure;
            breakers=shoal::Response::get(f);
        }
        // The visibility spokes and their inverse projection must use
        // the same orthonormal chart. Recover 1/(1+z) as (1-z)/(x²+y²)
        // on the back hemisphere. This preserves the azimuth of the
        // existing chart through the equator and avoids cancellation as
        // z tends to -1. Only the exact pole needs its limiting frame.
        PolarLens::axes(frame.up,a,b);
        // A ray in the planet tangent chart crosses a nested set of
        // Cartesian planes. Anchor every tier to a world coordinate, so
        // an advancing pilot sees the same summit on consecutive frames.
        const double scale=f.r/std::sqrt(k.x*k.x+k.y*k.y+k.z*k.z);
        const double eye[6]={k.x*scale,-k.x*scale,k.y*scale,-k.y*scale,k.z*scale,-k.z*scale};
        if(!kept){
        for(int side=0;side<6;side++)lattice[side*(steps+1)]=0;
        // Beyond the sum of both horizon distances above the lowest
        // possible surface, no terrain can reach a primary sightline.
        double low=double(f.r)+f.level+f.low;
        double height=std::max(0.,double(f.clearance)-f.low),cap=double(f.high)-f.low;
        double outer=std::sqrt(height*(2*low+height))+std::sqrt(cap*(2*low+cap));
        int rank=0;
        for(int octave=-5;octave<=20;octave++){
            int count=countAt(octave);
            double radius=std::ldexp(1.,octave),pitch=radius/count;
            // All pitches divide their octave exactly. Only an octave
            // straddling a cutoff needs individual distance comparisons.
            const double nearLimit=frame.clearance*.059f,farLimit=outer*1.012;
            if(2*radius<nearLimit)firstSample=rank+count+1;
            else if(radius+pitch<nearLimit){
                for(int i=0;i<count&&radius+i*pitch+pitch<nearLimit;i++)firstSample=rank+i+2;
            }
            if(lastSample==rows&&2*radius>farLimit){
                for(int i=0;i<count;i++)if(radius+i*pitch>farLimit){
                    lastSample=std::min(rows,(rank+i+8)&~3);
                    break;
                }
            }
            // The six Cartesian phases are constant across this octave.
            // Write each side in radial order, retaining the double sum
            // at every knot before rounding its distance to float.
            for(int j=0;j<6;j++){
                double u=eye[j]/pitch,plane=std::ceil(u);
                double shift=pitch*(plane-u);
                float phase=float((static_cast<long long>(plane)-1LL)&3LL);
                int start=j*(steps+1)+rank;
                for(int i=0;i<count;i++)lattice[start+i+1]=float((radius+i*pitch)+shift);
                for(int i=4;i<=count;i+=4)origin[start+i]=phase;
            }
            rank+=count;
        }
        // Leave an initialized dummy row for all almost-vertical rays.
        firstSample=1+((firstSample-1)&~3);
        place->samples.reset(new float[spokes*(lastSample-firstSample+2)]);
        if(close){
            for(int i=firstSample+1;i<=lastSample&&lattice[i]<24.f;i++)ridgeEnd=i;
            if(ridgeEnd)place->offsetAt.reset(new float[spokes*(ridgeEnd-firstSample+1)]{});
        }
        place->firstSample=firstSample;place->lastSample=lastSample;place->ridgeEnd=ridgeEnd;
        }
        firstSample=place->firstSample;lastSample=place->lastSample;ridgeEnd=place->ridgeEnd;
        samples=place->samples;offsetAt=place->offsetAt;
        if(ephemeris::enabled()&&f.id==0&&!relief)relief=std::make_shared<Relief>(lastSample-firstSample+2);
        if(relief&&lastSample-firstSample+1<=((dunes::enabled()&&f.desert.close)||known?255:128)*lightRows){
            bands=std::make_unique<Bands[]>(groups);
            boundary.open(size_t(spokes)*2*((lastSample-firstSample)/lightRows+1));
            // The row before the first is always lit. The other suns are
            // private bands, so the ground can be shared between times.
            std::fill_n(sun.get()+size_t(spokes)*(firstSample-1),spokes,1.f);
        }
        // A descending ray often reaches a ridge after only a few
        // octaves. These heuristic radii only divide up the work. Rays
        // must still pass the geometric test in bracket(). Split on
        // complete blocks. Keep a spare band for the next solar anchor.
        static_assert(blockRows%lightRows==0);
        if(f.id>=2||bands){
            const int extra=bands?lightRows:0;
            auto split=[&](float distance){
                int first=levels?boundaryRow[levels-1]+blockRows:firstSample+blockRows-1;
                for(int i=first;i<lastSample;i+=blockRows){
                    if(i-extra<firstSample||lattice[i-extra]<distance)continue;
                    boundaryRow[levels++]=i;
                    break;
                }
            };
            if(f.id>=2){
                split(.49f*f.clearance+.22f);
                split(2.94f*f.clearance+4.f);
                split(18.f*f.clearance+72.f);
            }else split(1.75f*f.clearance+16.f);
        }
        boundaryRow[levels++]=lastSample;
        if(key.lens.grid&&(f.id>=2||bands)){
            int parts=1;
            // One sample per detector pixel over a cell of 1/64 of its range.
            const float density=fineRidges()?.0156f:.0015f;
            while(parts<Fine::parts&&parts*f.projection<density)parts*=2;
            if(parts>1){
                // Only fixed bed intersections can outlive a lighting
                // epoch. Evict them with the coarse geodetic heights.
                if(relief){
                    std::call_once(relief->refined,[&](){
                        relief->detail=std::make_shared<Fine>(parts,true);
                    });
                    detail=relief->detail;
                }else detail=std::make_shared<Fine>(parts,false);
                frame.radialProfile=false;
            }
        }
        // A small area around the nadir can span almost every azimuth.
        // Test after one and three complete radial blocks before
        // committing all of those spokes to the first distant ridge.
        // Keep every original boundary, including the final short tail.
        const int head=firstSample+blockRows-1;
        if((f.id>=2||bands)&&head<boundaryRow[0]){
            const int next=head+2*blockRows;
            const int count=next<boundaryRow[0]?2:1;
            for(int i=levels-1;i>=0;--i)boundaryRow[i+count]=boundaryRow[i];
            levels+=count;
            boundaryRow[0]=head;
            if(count==2)boundaryRow[1]=next;
        }
        // A ray into the ground rarely needs the distant skyline.
        // Publish two more complete, light-aligned prefixes of the
        // last tier. These points change no radial sample positions.
        if(f.id==0&&bands&&detail){
            auto publish=[&](float distance){
                if(levels>=tiers)return;
                int first=levels==1?firstSample+blockRows-1:through(levels-2)+blockRows;
                for(int i=first;i<lastSample;i+=blockRows){
                    if(i-lightRows<firstSample||lattice[i-lightRows]<distance)continue;
                    boundaryRow[levels-1]=~i;
                    ++levels;
                    boundaryRow[levels-1]=lastSample;
                    break;
                }
            };
            publish(3.75f*f.clearance+24.f);
            publish(9.5f*f.clearance+54.f);
        }
        for(int p=0;p<levels;++p)searchRows[p]=solveRows(p);
        if(!kept&&relief&&bands)relief->keep(place);
    }
#else
    ;
#endif
    struct Bisect {
        int upper,iterations;
    };
    Bisect searchRows[tiers];
    Bisect solveRows(int part)const{
        int upper=lastSample;
        const int lower=firstSample-1;
        int n=10+(upper-lower>1024)+(upper-lower>2048);
        if(part+1<levels){
            // Arrival at this tier requires the tested ray to lie
            // below its final row. Clamped probes always take the
            // left branch until the first midpoint inside the tier.
            const int cap=certificate(part);
            while(n>0&&((lower+upper)>>1)>=cap){
                upper=(lower+upper)>>1;
                --n;
            }
        }
        // Once the interval is adjacent its left value has already
        // failed the strict comparison. The dummy -1 row can instead
        // win for a rounded nadir cosine below -1. In that case only
        // successive left branches are possible with a dummy lower
        // endpoint, so keep the extra comparison at powers of two.
        const auto span=unsigned(std::max(1,upper-lower));
        return {upper,std::min(n,32-__builtin_clz(span))};
    }
    inline F sag(F t)const{
        return -sq(t)/(frame.r+sqrtF(frame.r*frame.r-sq(t)));
    }
    inline F extent(F radius)const{return lo(frame.r*.923f,radius);}
    struct Spokes {
        F left,right,u,v,w;
        Spokes(const Horizon& h,F a,F b,F weight):
            left(gather(h.axisAt,a)),right(gather(h.axisAt,b)),
            u(gather(h.reciprocal,a)),v(gather(h.reciprocal,b)),w(weight){}
        inline F at(const Horizon& h,F row)const{
            F x=h.extent(gather(h.lattice,left+row)*u);
            F y=h.extent(gather(h.lattice,right+row)*v);
            return mix(x,y,w);
        }
    };
    // Evaluate the signed height gap at positions along the primary
    // stellar ray. Distances are physical and fixed to the planet.
    inline F directLight(V dp,F height,F range)const{
        if(frame.id==1)return 1;
        V n=V(frame.up)+dp*(1/frame.r);
        V light=peri::key();
        F mu=dot(n,light);
        if(!any(mu>-.13f))return 1;
        V tangent=light-n*mu;
        F c=.5f*(1-sq(mu))/frame.r;
        F visible=1;
        for(float step:{1.31f,4.1f,12.7f,33.f,79.f,183.f,462.f,1100.f,2320.f,4830.f,11100.f,27000.f}){
            F aperture=smooth(49.f,12.f,range*(1/step));
            // No ground cell exceeds the outer radius used by evaluate().
            // Once the lower edge of the source clears that envelope,
            // this sample cannot reduce direct illumination.
            F curvature=c*(step*step);
            F below=(height+curvature)+(mu-.046f)*step;
            if(!any((aperture>0)&(visible>0)&(below<frame.high+2.f)))continue;
            V q=dp+tangent*step-n*curvature;
            F r=len(q);
            F sample=pressure.sampleBed(frame,q,r,hi(step*.011f,range*.007f));
            F gap=mu+(height-sample+curvature)*(1/step);
            visible=lo(visible,1-aperture*smooth(.043f,-.061f,gap));
        }
        return mix(1,visible,smooth(-.13f,-.09f,mu));
    }
    // A group of adjacent meridians usually uses one Cartesian
    // side over its entire length. Only groups that span a seam
    // need per-lane addresses for a fixed radial row.
    struct Meridians {
        F base;
        int common;
        explicit Meridians(F side):base(side),
            common(all(absF(side-side.v[0])<.5f)?int(side.v[0]):-1){}
        inline F row(const float* table,int i)const{
            return common>=0?F(table[common+i]):gather(table,base+i);
        }
    };
    // Preintegrate secondary rays in fixed angular bins, with exact
    // terrain and stellar shadow samples. One meridional fan services
    // every output band. The last three dimensions of the cache are
    // azimuth, radial knot and outgoing beam angle.
    //
    // Each group of eight terrain rows is one receiver. Receivers only
    // read signed elevations, and write their own packed rows.
    static constexpr int beams[19]={1,3,7,12,18,25,34,45,60,76,101,134,174,224,275,338,402,472,554};
    int firstReceiver()const{return (firstSample-1)&~7;}
    inline void skyline(int first,int from,int to,Draft& draft)const{
        const F cell=draft.cell,scale=draft.scale;
        const V tangent=draft.tangent;
        const int origin0=firstReceiver();
        const Meridians plane(cell);
        constexpr float stretch=1+7790.f/1.e7f;
        V up(frame.up),key=peri::key();
        // Each candidate is a physical terrain row, even when only one
        // spoke sees it. Its material is a function of the row alone and
        // is shared by all slices. A thread that meets a row another one
        // is just reading works it out for itself and stores nothing.
        const bool real=mirrorGround()&&frame.id==0,young=draft.young;
        auto shared=[](std::atomic<unsigned char>& state,auto&& load,auto&& make,auto&& store){
            const unsigned char seen=state.load(std::memory_order_acquire);
            if(seen==2){load();return;}
            unsigned char none=0;
            const bool mine=!seen&&state.compare_exchange_strong(none,1,std::memory_order_relaxed);
            make();
            if(mine){store();state.store(2,std::memory_order_release);}
        };
        // The slope of young ground is the one met by the first receiver
        // that looks at this row, counted from the eye.
        auto firstSlope=[&](int row,F x,F y){
            int n=0;
            for(int k=0;k<19;k++)if(row-origin0>=beams[k]&&!((row-origin0-beams[k])&7))n=k;
            const int i=row-beams[n];
            F t=extent(plane.row(lattice,std::min(i,lastSample))*scale);
            F px=t*stretch,py=frame.low-frame.clearance+sag(t)*stretch;
            F here=_mm512_loadu_ps(elevation.get()+first+std::clamp(i,firstSample,lastSample)*spokes);
            py=hi(py,here);
            if(n&&i+beams[n-1]>=firstSample){
                F a=extent(plane.row(lattice,i+beams[n-1])*scale);
                px=a*stretch;
                py=_mm512_loadu_ps(elevation.get()+first+(i+beams[n-1])*spokes);
            }
            return (y-py)/hi(.001f,x-px);
        };
        for(int i=from;i<to;i+=8){
            F t=extent(plane.row(lattice,std::min(i,lastSample))*scale);
            F x0=t*stretch,y0=frame.low-frame.clearance+sag(t)*stretch;
            // Each reflective surface starts at the actual local height.
            // A river can be thousands of metres above the coastline.
            F here=_mm512_loadu_ps(elevation.get()+first+std::clamp(i,firstSample,lastSample)*spokes);
            y0=hi(y0,here);
            V color[8];
            F coverage[8];
            for(int j=0;j<8;++j){coverage[j]=0;color[j]=V(0);}
            F previousX=x0,previousY=y0;
            // Water mirrors the land that is there: lava, ash and the green of old flows. One reading for each row of ground, shared by all beams.
            for(int offset:beams){
                if(i+offset>=lastSample)break;
                int row=i+offset;
                if(row<firstSample)continue;
                F a=extent(plane.row(lattice,row)*scale),dz=sag(a);
                F x=a*stretch;
                F y=_mm512_loadu_ps(elevation.get()+first+row*spokes);
                F altitude=frame.altitude+y-7790.f-dz*stretch;
                F slope=(y-previousY)/hi(.001f,x-previousX);
                previousX=x;previousY=y;
                if(!any(altitude>.048f))continue;
                F distance=x-x0,rise=y-y0;
                F cap=rise/sqrtF(hi(.00001f,sq(distance)+sq(rise)));
                if(bands)ensureBand(first/lanes,(row-firstSample)/lightRows);
                F shade=_mm512_loadu_ps(sun.get()+first+row*spokes);
                F weight=smooth(.048f,.45f,altitude)*smooth(.01f,.14f,distance);
                V n=norm(up-tangent*slope);
                F direct=sqrtF(sat(dot(n,key)+.076f));
                V ground=mix(V(.739f,.561f,.347f),V(.106f,.242f,.147f),smooth(0,160,altitude));
                ground=mix(ground,V(.387f,.317f,.267f),smooth(.176f,.77f,absF(slope)));
                V soil(0.f);F share(0.f);
                if(young){
                    shared(draft.soilState[row],[&]{soil=draft.soil[row];share=draft.share[row];},[&]{
                        const F footprint=a*.02f;const auto r=volcano::at(frame.solved,tangent*a-up*dz,footprint);
                        if(r.any){const F bare=sat(volcano::bare<F>(r.age,r.ash,r.cover));share=r.cover;
                            soil=mix(V(.106f,.242f,.147f),volcano::colour(r,F(0.f),F(0.f),F(0.f),F(0.f),1.f,F(0.f),altitude+7790.f,absF(firstSlope(row,x,y)),footprint),bare);}
                    },[&]{draft.soil[row]=soil;draft.share[row]=share;});
                    ground=mix(ground,soil,share);
                }
                ground=mix(ground,V(.851f,.947f,1.08f),smooth(2030,3360,altitude));
                if(real){
                    F part_[8],most_(0.f);
                    #pragma GCC unroll 8
                    for(int j=0;j<8;++j){
                        float u=j*(1.f/7.f),angle=.24f*u/(1-.76f*u);
                        float radius=.047f+.086f*angle;
                        part_[j]=smooth(-radius,radius,cap-angle)*weight*(1-coverage[j]);most_=hi(most_,part_[j]);
                    }
                    if(!any(most_>.002f))continue;
                    V land_(0.f);
                    shared(draft.landState[row],[&]{land_=draft.land[row];},[&]{
                        land_=terrestrial::mirrored(norm(up*(1.f+dz/frame.r)+tangent*(a/frame.r)),hi(0.f,altitude));
                    },[&]{draft.land[row]=land_;});
                    if(young)land_=mix(land_,soil,share);
                    ground=land_*(.127f+.929f*direct*shade)+V(.023f,.057f,.114f)*(1-shade);
                    ground=mix(ground,V(.36f,.601f,.734f),.61f*distance/(distance+8200));
                    for(int j=0;j<8;++j){coverage[j]=coverage[j]+part_[j];color[j]=color[j]+ground*part_[j];}
                    continue;
                }
                ground=ground*(.127f+.929f*direct*shade)+V(.023f,.057f,.114f)*(1-shade);
                ground=mix(ground,V(.36f,.601f,.734f),.61f*distance/(distance+8200));
                #pragma GCC unroll 8
                for(int j=0;j<8;++j){
                    float u=j*(1.f/7.f),angle=.24f*u/(1-.76f*u);
                    float radius=.047f+.086f*angle;
                    F cover=smooth(-radius,radius,cap-angle)*weight*(1-coverage[j]);
                    coverage[j]=coverage[j]+cover;
                    color[j]=color[j]+ground*cover;
                }
            }
            auto byte=[](F v){return toI(sat(v)*255+.5f);};
            for(int j=0;j<8;++j){
                I r=byte(color[j].x),g=byte(color[j].y),b=byte(color[j].z),a=byte(coverage[j]);
                I packed=addi(addi(r,muli(g,256)),addi(muli(b,65536),muli(a,16777216)));
                _mm512_storeu_si512((I*)(coast.get()+first+(i+j)*spokes),packed);
            }
        }
    }
    // Integrate an azimuthal footprint in premultiplied color. A
    // rough water normal sees many terrain columns even when a primary
    // pixel is narrower than one. The independent filtered cache never
    // changes the visibility or river samples. Readiness is per sector,
    // allowing arbitrary overlap and worker order.
    static constexpr int strideEcho=8,echoColumns=spokes/strideEcho;
    mutable std::array<std::atomic<unsigned char>,echoColumns> echoState;
    int echoPitch=0;
    Sheet softEcho,ceiling;
    inline F upperEcho(F ix,F j,F row)const{
        const int pitch=echoPitch/8;
        return hi(gather(ceiling.get(),ix*pitch+row),gather(ceiling.get(),j*pitch+row));
    }
    // Most camera spokes never intersect water. Pack their mirror image
    // only when a reflection actually asks
    // for the column. Each group consumes and repacks its private lanes
    // once, then publishes them to both rough and clear-water readers.
    static constexpr int sliceRows=64;
    // Share out one column: its axis, a draft, and the bands of sunlight
    // that some receiver will read. Take every other band first. Two
    // neighbours need the same two suns on their common boundary.
    void openColumn(int group,Weave& w)const{
        const int first=group*lanes,start=firstReceiver();
        auto draft=borrowDraft();
        w.chunks=(lastSample+8-start+7)/8;
        w.slices=(w.chunks*8+sliceRows-1)/sliceRows;
        draft->fit(start+w.chunks*8,volcano::enabled()&&frame.solved.count);
        alignas(64) float coord[lanes];
        for(int i=0;i<lanes;i++)coord[i]=key.lens.grid?key.lens.sample(first+i):(first+i)*(4.f/spokes);
        F q=_mm512_load_ps(coord);
        F x=absF(q-2)-1,y=sel(q>3,q-4,1-absF(q-1));
        draft->tangent=norm(V(a)*x+V(b)*y);
        draft->cell=_mm512_loadu_ps(axisAt+first);
        draft->scale=_mm512_loadu_ps(reciprocal+first);
        w.bandCount=0;
        if(bands){
            constexpr float stretch=1+7790.f/1.e7f;
            const Meridians plane(draft->cell);
            int nearest[8];
            for(int& n:nearest)n=steps*2;
            for(int beam:beams)nearest[beam&7]=std::min(nearest[beam&7],beam);
            bool wanted[256]{};
            for(int row=firstSample;row<lastSample;row++){
                if(row-start<nearest[row&7])continue;
                F t=extent(plane.row(lattice,row)*draft->scale),dz=sag(t);
                F rise=_mm512_loadu_ps(elevation.get()+first+row*spokes);
                F altitude=frame.altitude+rise-7790.f-dz*stretch;
                if(!any(altitude>.048f))continue;
                const int slot=(row-firstSample)/lightRows;
                wanted[slot]=true;
                row=firstSample+(slot+1)*lightRows-1;
            }
            for(int odd=0;odd<2;odd++)for(int slot=odd;slot<256;slot+=2)
                if(wanted[slot])w.list[w.bandCount++]=(unsigned char)slot;
        }
        w.draft=std::move(draft);
    }
    void prepareColumn(int group)const{
        auto& w=weave[group];
        if(w.phase.load(std::memory_order_acquire)==3)return;
        ready(group);
        for(int turns=0;;){
            int seen=w.phase.load(std::memory_order_acquire);
            if(seen==3)return;
            if(seen==2)break;
            if(seen==1){rest(turns);continue;}
            if(!w.phase.compare_exchange_strong(seen,1,std::memory_order_acq_rel))continue;
            try{openColumn(group,w);}
            catch(...){w.phase.store(0,std::memory_order_release);throw;}
            w.phase.store(2,std::memory_order_release);
        }
        for(int n;(n=w.nextBand.fetch_add(1,std::memory_order_relaxed))<w.bandCount;)ensureBand(group,w.list[n]);
        const int first=group*lanes,start=firstReceiver();
        for(int n;(n=w.nextSlice.fetch_add(1,std::memory_order_relaxed))<w.slices;){
            const int from=start+n*sliceRows,to=std::min(from+sliceRows,start+w.chunks*8);
            skyline(first,from,to,*w.draft);
            if(w.done.fetch_add(1,std::memory_order_acq_rel)+1!=w.slices)continue;
            returnDraft(std::move(w.draft));
            w.phase.store(3,std::memory_order_release);
            return;
        }
        for(int turns=0;w.phase.load(std::memory_order_acquire)!=3;)rest(turns);
    }
    void preparePair(F ix)const{
        alignas(64) int which[lanes];
        _mm512_store_si512((I*)which,toI(ix));
        int previous=-1;
        for(int i=0;i<lanes;i++){
            int group=which[i]/lanes;
            if(group!=previous){prepareColumn(group);previous=group;}
            if((which[i]&(lanes-1))==lanes-1){
                int neighbor=(group+1)%groups;
                if(neighbor!=previous){prepareColumn(neighbor);previous=neighbor;}
            }
        }
    }
    void columnEcho(int slot)const{
        auto& state=echoState[slot];
        if(state.load(std::memory_order_acquire)==2)return;
        constexpr int radius=8;
        int center=slot*strideEcho+spokes;
        for(int col=(center-radius+1)/lanes;col<=(center+radius-1)/lanes;col++)
            prepareColumn(col%groups);
        // Compute independent primary sectors before claiming the filter.
        // Overlapping threads can help populate nearby spokes instead
        // of serializing on their shared reflected sector.
        unsigned char empty=0;
        if(!state.compare_exchange_strong(empty,1,std::memory_order_relaxed)){
            while(state.load(std::memory_order_acquire)!=2)_mm_pause();
            return;
        }
        int start=(firstSample-1)&~7,end=((lastSample+7)&~7)+8;
        // The circular azimuth sectors publish independently. Record
        // the highest nonempty packed band for each radial interval.
        // Include both endpoint slabs before publishing the sector.
        float* cap=ceiling.get()+slot*(echoPitch/8);
        std::fill_n(cap,echoPitch/8,8.f);
        int last=0;
        for(int row=start;row<end;row++){
            uint32_t rb=0,ga=0;
            constexpr uint32_t channels=0x00ff00ffu;
            #pragma GCC unroll 15
            for(int k=1-radius;k<radius;++k){
                uint32_t word;
                std::memcpy(&word,coast.get()+row*spokes+((center+k)%spokes),4);
                unsigned w=radius-std::abs(k);
                rb+=(word&channels)*w;
                ga+=((word>>8)&channels)*w;
            }
            rb=((rb+0x200020u)>>6)&channels;
            ga=((ga+0x200020u)>>6)&channels;
            uint32_t word=rb|(ga<<8);
            std::memcpy(softEcho.get()+slot*echoPitch+row,&word,4);
            if(word)last=1+(row&7);
            if((row&7)==7){
                int k=row/8;
                if(row>=start+8)cap[k-1]=std::max(cap[k-1],float(last));
                cap[k]=float(last);
                last=0;
            }
        }
        state.store(2,std::memory_order_release);
    }
    void prepareEcho(F ix)const{
        alignas(64) int which[lanes];
        _mm512_store_si512((I*)which,toI(ix));
        if(all(absF(ix-float(which[0]))<.5f)){
            columnEcho(which[0]);
            columnEcho((which[0]+1)%echoColumns);
            return;
        }
        int previous=-2;
        for(int i=0;i<lanes;i++){
            int slot=which[i];
            if(slot!=previous){
                if(slot!=previous+1)columnEcho(slot);
                columnEcho((slot+1)%echoColumns);
                previous=slot;
            }
        }
    }
    struct Echo{V color;F coverage;};
    template<bool sea,bool paired>
    inline Echo readEcho(V outgoing,F az,F radial,const V* twin,Echo* other)const{
        if(!coast){
            if constexpr(paired)*other={V(0),0};
            return {V(0),0};
        }
        if(key.lens.grid){
            if constexpr(!sea)az=globalAzimuth(az);
            return broad().readEcho<sea,paired>(outgoing,az,radial,twin,other);
        }
        constexpr int width=sea?echoColumns:spokes;
        const float* lookup=sea?softEcho.get():coast.get();
        if constexpr(sea)az=lo(width-.00025f,hi(0.f,az*(1.f/strideEcho)));
        F ix=floorF(az),j=sel(ix>width-1.5f,0,ix+1),weight=az-ix;
        if constexpr(sea)prepareEcho(ix);
        else preparePair(ix);
        F upward=dot(outgoing,V(frame.up));
        F elevation=sat(upward/sqrtF(hi(.000001f,dot(outgoing,outgoing))));
        F q=elevation*7/(.24f+.76f*elevation);
        F band=lo(6,floorF(q)),mixB=q-band;
        F base=0;
        F knot=radial*.125f;
        F row=floorF(knot),mixY=knot-row;
        if constexpr(sea&&!paired)if(!any(band<upperEcho(ix,j,row)))return {V(0),0};
        F upper=base+row*8;
        F lower=sel(upper<float(lastSample),upper+8,upper);
        auto slot=[&](F cell,F x){
            F data=gather(lookup,sea?x*float(echoPitch)+cell:cell*width+x);
            I p=_mm512_castps_si512(data.v);
            F r=toF(shr(muli(p,16777216),24));
            F g=toF(shr(muli(p,65536),24));
            F b=toF(shr(muli(p,256),24));
            F a=toF(shr(p,24));
            return Echo{V(r,g,b)*(1.f/255.f),a*(1.f/255.f)};
        };
        auto blend=[](Echo a,Echo b,F w){
            return Echo{mix(a.color,b.color,w),mix(a.coverage,b.coverage,w)};
        };
        auto line=[&](F cell){return blend(slot(cell,ix),slot(cell,j),weight);};
        auto slab=[&](F row){return blend(line(row+band),line(row+band+1),mixB);};
        auto normalize=[](Echo result){
            result.color=result.color*(1/hi(.0001f,result.coverage));
            return result;
        };
        if constexpr(paired){
            // Two elevations through the same azimuth and receiver. Keep
            // both interpolation orders and normalize each lobe separately.
            const F rise=dot(*twin,V(frame.up));
            const F v=sat(rise/sqrtF(hi(.000001f,dot(*twin,*twin))));
            const F q1=v*7/(.24f+.76f*v);
            const F band1=lo(6,floorF(q1)),mix1=q1-band1;
            const F step=band1-band;
            if constexpr(sea)if(!any(lo(band,band1)<upperEcho(ix,j,row))){
                *other={V(0),0};
                return {V(0),0};
            }
            if(all(absF(step)<.5f)){
                const Echo a=line(upper+band),b=line(upper+band+1);
                const Echo c=line(lower+band),d=line(lower+band+1);
                *other=normalize(blend(blend(a,b,mix1),blend(c,d,mix1),mixY));
                return normalize(blend(blend(a,b,mixB),blend(c,d,mixB),mixY));
            }
            if(all(absF(step)<1.5f)){
                auto choose=[](auto mask,Echo t,Echo f){
                    return Echo{sel(mask,t.color,f.color),sel(mask,t.coverage,f.coverage)};
                };
                auto both=[&](F cell){
                    const Echo a=line(cell+band),b=line(cell+band+1);
                    const Echo outer=line(sel(step>0,cell+band1+1,cell+band1));
                    const Echo low=choose(step>0,b,choose(step<0,outer,a));
                    const Echo high=choose(step<0,a,choose(step>0,outer,b));
                    return std::pair<Echo,Echo>{blend(a,b,mixB),blend(low,high,mix1)};
                };
                const auto p=both(upper),r=both(lower);
                *other=normalize(blend(p.second,r.second,mixY));
                return normalize(blend(p.first,r.first,mixY));
            }
            auto second=[&](F cell){return blend(line(cell+band1),line(cell+band1+1),mix1);};
            *other=normalize(blend(second(upper),second(lower),mixY));
        }
        return normalize(blend(slab(upper),slab(lower),mixY));
    }
    template<bool sea=false> inline Echo reflect(V ray,V outgoing,F roughness,F range,F az,F radial)const{
        return readEcho<sea,false>(outgoing,az,radial,nullptr,nullptr);
    }
    template<bool sea=false> inline std::pair<Echo,Echo> reflectPair(
            V ray,V outgoing0,V outgoing1,F roughness,F range,F az,F radial)const{
        Echo other;
        Echo first=readEcho<sea,true>(outgoing0,az,radial,&outgoing1,&other);
        return {first,other};
    }
    template<bool shared> inline void calculate(int group,int part)const{
        const int begin=beginAt(part);
        int limit=through(part);
        auto& pending=work[part][group];
        auto claim=[&](){return begin+pending.next.fetch_add(blockRows,std::memory_order_relaxed);};
        int start=shared?claim():begin;
        if constexpr(shared)if(start>limit)return;
        const int first=group*lanes;
        alignas(64) float coord[lanes];
        for(int i=0;i<lanes;i++)coord[i]=key.lens.grid?key.lens.sample(first+i):(first+i)*(4.f/spokes);
        F q=_mm512_load_ps(coord);
        F x=absF(q-2)-1,y=sel(q>3,q-4,1-absF(q-1));
        V tangent=norm(V(a)*x+V(b)*y),up(frame.up);
        F edge=-1,previousSun=1,lastOffset=0;
        F ax=absF(tangent.x),ay=absF(tangent.y),az=absF(tangent.z);
        F dominant=hi(hi(ax,ay),az);
        F side=sel(ax<dominant,sel(ay<dominant,sel(tangent.z<0,5,4),sel(tangent.y<0,3,2)),sel(tangent.x<0,1,0));
        F scale=1/dominant,base=side*(steps+1);
        const Meridians plane(base);
        const int column=first+(first&~(stripe-1))*(lastSample-firstSample+1);
        const bool defer=shared&&bool(bands);
        if(start==firstSample){
            _mm512_storeu_ps(axisAt+first,base.v);
            _mm512_storeu_ps(reciprocal+first,scale.v);
            const int offset=first+spokes*(firstSample-1);
            _mm512_storeu_ps(samples.get()+column,edge.v);
            if(sun&&!bands)_mm512_storeu_ps(sun.get()+offset,F(1).v);
            if(elevation)_mm512_storeu_ps(elevation.get()+offset,F(-frame.clearance).v);
        }else if constexpr(!shared){
            edge=_mm512_loadu_ps(samples.get()+column+stripe*(start-firstSample));
        }
        auto interpolate=[&](int i,F anchor,F illumination){
            F inv=1/(4+lastOffset-anchor);
            for(int j=0;j<=6&&i-j>=firstSample;j++){
                F frac=(4+lastOffset-j)*inv;
                F shade=mix(previousSun,illumination,sat(frac));
                auto dst=sun.get()+first+spokes*(i-j);
                if(j>=5)shade=sel(frac<0,F(_mm512_loadu_ps(dst)),shade);
                _mm512_storeu_ps(dst,shade.v);
            }
            lastOffset=anchor;
            previousSun=illumination;
        };
        for(;;){
            F anchor=0,anchorT=0,anchorH=0;
            int end=shared?std::min(start+blockRows-1,limit):limit;
            std::atomic<unsigned char>* slot=nullptr;
            bool writer=false;
            if constexpr(shared)if(relief){
                slot=&relief->ready[group][(start-firstSample)/blockRows];
                unsigned char state=slot->load(std::memory_order_acquire);
                if(!state)writer=slot->compare_exchange_strong(state,1,std::memory_order_acq_rel);
                // No block waits on another. Only a coincident light
                // epoch can race the writer of these same bed heights.
                if(!writer)while(state!=2){
                    _mm_pause();
                    state=slot->load(std::memory_order_acquire);
                }
            }
            F priorT=0,priorU=0,priorV=0;
            if(start<=ridgeEnd&&start>firstSample){
                priorT=extent(plane.row(lattice,start-1)*scale);
                F dz=sag(priorT);
                F d=pressure.sampleBed(frame,tangent*priorT+up*dz,priorT,hi(.00001f,priorT*key.projection));
                F jac=1+(d+frame.level)*(1/frame.r);
                priorU=priorT*jac;priorV=(d-frame.clearance)+dz*jac;
            }
            // Work only within this block. Do not cross a ridge refinement,
            // a whole-block early stop, a reused height or a detail probe.
            F second=0;
            bool pendingPair=false;
            const bool canPair=frame.id>=2&&frame.id<=4&&!detail&&(!slot||writer)&&
                               !(pressure.limit2>0.f)&&!(pressure.envelope>0.f);
            const float remoteThreshold=canPair?frame.layers[0].wavelengthMeters*analyticRatio:0.f;
            for(int i=start;i<=end;i++){
                F t=extent(plane.row(lattice,i)*scale),dz=sag(t);
                V dp=tangent*t+up*dz;
                F band=hi(.00001f,t*key.projection);
                const int at=column+stripe*(i-firstSample+1);
                F delta;
                if(pendingPair){
                    delta=second;
                    pendingPair=false;
                }else if(canPair&&i>ridgeEnd&&i<end&&(shared||(i&31))&&all(t>remoteThreshold)){
                    F u=extent(plane.row(lattice,i+1)*scale);
                    if(all(u>remoteThreshold)){
                        const PressureRay a{dp,t,band},b{tangent*u+up*sag(u),u,hi(.00001f,u*key.projection)};
                        if(frame.id==4)pressurePair<4>(frame,a,b,delta,second);
                        else if(frame.id==3)pressurePair<3>(frame,a,b,delta,second);
                        else pressurePair<2>(frame,a,b,delta,second);
                        pendingPair=true;
                    }else delta=pressure.sampleBed(frame,dp,t,band);
                }else delta=slot&&!writer?F(_mm512_loadu_ps(relief->height.get()+at)):(detail?detail->sample(*this,dp,t,dz,F((key.lens.lower+key.lens.upper)*.5f)):
                                                       pressure.sampleBed(frame,dp,t,band));
                if(writer)_mm512_storeu_ps(relief->height.get()+at,delta.v);
                F jac=1+(delta+frame.level)*(1/frame.r);
                F u=t*jac,v=(delta-frame.clearance)+dz*jac;
                F value=v/sqrtF(sq(u)+sq(v));
                if(i<=ridgeEnd){
                    F back=0;
                    if(i>firstSample){
                        // The slope of the chord relative to the ray through
                        // its endpoint. This tests orientation in metres,
                        // without subtracting two nearly equal cosines.
                        F du=u-priorU;
                        F shift=(v-priorV)-du*(v/u);
                        auto active=absF(shift)<du*.75f;
                        if(any(active)){
                            // In a frame tilted through the outer contact,
                            // the other endpoint is at -shift and the new
                            // sample is measured against that same line.
                            auto test=[&](F offset,decltype(active) live){
                                F t0=t+(priorT-t)*offset,drop=sag(t0);
                                F delta0=pressure.sampleBed(frame,tangent*t0+up*drop,t0,
                                    hi(.00001f,t0*key.projection));
                                F jac0=1+(delta0+frame.level)*(1/frame.r);
                                F x=t0*jac0,z=(delta0-frame.clearance)+drop*jac0;
                                F ray=z/sqrtF(sq(x)+sq(z));
                                auto wins=live&(ray>value);
                                back=sel(wins,offset,back);
                                value=sel(wins,ray,value);
                                return z-x*(v/u);
                            };
                            F mid=test(F(.5f),active);
                            // The parabola through the three pressures
                            // locates a possible summit. Only a true bed
                            // evaluation may advance its angular envelope.
                            F turn=mid+mid+shift;
                            auto shoulder=active&((absF(turn)>du*.018f)|(absF(shift)<du*.175f));
                            if(any(shoulder)){
                                auto summit=(turn>du*.002f)&(turn*1.75f>absF(shift));
                                F point=lo(.9375f,hi(.0625f,.5f-shift*.25f/hi(.0000001f,turn)));
                                F trial=sel(summit,point,sel(shift>0.f,F(.25f),F(.75f)));
                                test(trial,shoulder);
                            }
                        }
                    }
                    if(offsetAt)_mm512_storeu_ps(offsetAt.get()+first+(i-firstSample)*spokes,back.v);
                    priorU=u;priorV=v;priorT=t;
                }
                edge=shared?value:hi(edge,value);
                _mm512_storeu_ps(samples.get()+column+stripe*(i-firstSample+1),edge.v);
                // Sample stellar shadows on every fourth *world* plane.
                // Keep the correct phase as the eye crosses the three intervening
                // high-resolution terrain knots. At a coarser tier the fractional
                // span between samples changes separately for each direction.
                if(frame.id<2&&!defer){
                    if((i&3)==1)anchor=plane.row(origin,i+3);
                    F lag=float((-i)&3);
                    auto take=absF(anchor-lag)<.25f;
                    anchorT=sel(take,t,anchorT);anchorH=sel(take,delta,anchorH);
                    if(!(i&3)){
                        F illumination=directLight(tangent*anchorT+up*sag(anchorT),anchorH,anchorT);
                        if constexpr(shared)_mm512_storeu_ps(sun.get()+first+spokes*i,illumination.v);
                        else interpolate(i,anchor,illumination);
                    }
                }
                if(elevation)_mm512_storeu_ps(elevation.get()+first+spokes*i,v.v);
                // Any following sample has a non-decreasing horizontal
                // radius >= t and an elevation <= 17,800 m. Its positive
                // direction cosine cannot beat this bound.
                if(!shared&&frame.id>=2&&!(i&31)&&all(edge*t>std::max(0.f,17800.f-frame.altitude)+1.f)){
                    for(int j=i+1;j<=lastSample;++j)
                        _mm512_storeu_ps(samples.get()+column+stripe*(j-firstSample+1),edge.v);
                    limit=lastSample;
                    break;
                }
            }
            if constexpr(!shared)break;
            if(writer)slot->store(2,std::memory_order_release);
            if(detail)detail->prepare(*this,pending,group,part,start,end,column,base,scale,tangent);
            // Each fetch_add acquires the preceding contributor's writes
            // and releases the whole prefix. Only the last one may read
            // the completed rows and take ownership of the probe list.
            const int count=end+1-start;
            if(pending.done.fetch_add(count,std::memory_order_acq_rel)+count==limit+1-begin)break;
            start=claim();
            if(start>limit)return;
        }
        if constexpr(shared){
            edge=part&&key.lens.arrival<1.f?nativeEdge[group]:
                 F(_mm512_loadu_ps(samples.get()+column+stripe*(begin-firstSample)));
            if(detail)detail->merge(*this,begin,limit,column,base,scale,tangent,edge,group,part);
            for(int i=begin;i<=limit;++i){
                auto* ptr=samples.get()+column+stripe*(i-firstSample+1);
                edge=hi(edge,F(_mm512_loadu_ps(ptr)));
                _mm512_storeu_ps(ptr,edge.v);
                if(frame.id>=2){
                    if(!(i&31)){
                        F t=extent(plane.row(lattice,i)*scale);
                        if(all(edge*t>std::max(0.f,17800.f-frame.altitude)+1.f)){
                            for(int j=i+1;j<=lastSample;++j)
                                _mm512_storeu_ps(samples.get()+column+stripe*(j-firstSample+1),edge.v);
                            limit=lastSample;
                            break;
                        }
                    }
                }else if(!defer&&!(i&3))interpolate(i,plane.row(origin,i),F(_mm512_loadu_ps(sun.get()+first+spokes*i)));
            }
        }
        if(key.lens.arrival<1.f)settleArc(group,part,begin,limit,column,edge);
        if(bands&&!defer)for(auto& part:bands[group].lit)part.store(~uint64_t(0),std::memory_order_relaxed);
        const unsigned char nextTier=2*(limit==lastSample?levels:part+1);
        auto& gate=publication[group];
        {
            std::lock_guard<std::mutex> hold(gate.guard);
            status[group].store(nextTier,std::memory_order_release);
        }
        gate.done.notify_all();
    }
    // Even states publish an immutable prefix. Odd states also open
    // the next disjoint range to all threads, leaving that prefix
    // available for any concurrent ray or secondary reflection.
    inline bool fill(int group,int wanted=tiers-1)const{
        auto& flag=status[group];
        unsigned char state=flag.load(std::memory_order_acquire);
        int part=state>>1;
        if((state&1)||part>wanted||part>=levels||
           !flag.compare_exchange_strong(state,state+1,std::memory_order_acq_rel))return false;
        if(frame.id>=2&&levels==1&&!detail)calculate<false>(group,part);
        else calculate<true>(group,part);
        return true;
    }
    // On a scan line the ray's projected tangent is affine in x.
    // Its angle sweeps monotonically along the arc between the ends,
    // except if the line crosses nadir. Forecast this arc and offer its
    // columns only when blocked on a requested one. The actual bracket
    // and reflection still acquire each exact angular neighbour.
    struct Route { Key eye; int next,delta,count; };
    static inline Route& route(){static thread_local Route path{};return path;}
    IN_GROUND void prime(const Camera& c,int left,int right,int y,const PolarLens* detector=nullptr)const
#ifdef PART_GROUND
    {
        if(key.lens.grid){
            auto sector=[&](int p){return std::clamp(int((detector?*detector:key.lens).column(p,y))/lanes,0,groups-1);};
            int first=sector(left),last=sector(right-1);
            route()={key,first,first<last?1:-1,1+std::abs(last-first)};
            return;
        }
        auto dot=[](Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;};
        const float p=c.tanHalf/c.h;
        const float v=(c.h-2*y-1)*p;
        const float ax=dot(a,c.forward)+dot(a,c.up)*v,ay=dot(b,c.forward)+dot(b,c.up)*v;
        const float bx=dot(a,c.right),by=dot(b,c.right);
        auto sector=[&](int i){
            float t=(2*i-c.w+1)*p;
            float tx=ax+bx*t,ty=ay+by*t;
            float u=std::abs(ty)/std::max(1.e-8f,std::abs(tx)+std::abs(ty));
            if(tx<=0)u=2.f-u;
            if(ty<=0)u=4.f-u;
            return std::min(groups-1,int(u*(.25f*groups)));
        };
        int head=sector(left),tail=sector(right-1),advance=ax*by<ay*bx?-1:1;
        int count=((tail-head)*advance+groups)%groups+1;
        if(count>groups/2+1)count=1;
        route()={key,head,advance,count};
    }
#else
    ;
#endif
    IN_GROUND void ready(int group,int wanted=tiers-1)const
#ifdef PART_GROUND
    {
        int stop=2*std::min(wanted+1,levels);
        for(;;){
            auto state=status[group].load(std::memory_order_acquire);
            if(state>=stop)return;
            if(!(state&1)){
                fill(group,wanted);
                continue;
            }
            const int part=state>>1;
            if(frame.id>=2&&levels==1&&!detail){
                for(int i=1;i<=4&&status[group].load(std::memory_order_acquire)<stop;i++){
                    int next=(group+(i&1?1:-1)*((i+1)/2)+groups)%groups;
                    if(!status[next].load(std::memory_order_relaxed))fill(next);
                }
                awaitTier(group,state);
                return;
            }
            auto& pending=work[part][group];
            if(pending.next.load(std::memory_order_relaxed)<=through(part)-beginAt(part)){
                calculate<true>(group,part);
                continue;
            }
            auto& job=route();
            if(detail&&job.count&&job.eye==key){
                // Converging optical packets often reach one crest
                // together. Advance other meridians in this same
                // row while the owner publishes its final reductions.
                const int next=job.next,last=next+(job.count-1)*job.delta;
                const int low=std::min(next,last),high=std::max(next,last);
                bool helped=false;
                for(int n=1;n<=12&&status[group].load(std::memory_order_acquire)<stop;++n){
                    int candidate=group+n*job.delta;
                    if(candidate<low||candidate>high)break;
                    int at=status[candidate].load(std::memory_order_acquire);
                    if(!(at&1)&&(at>>1)<=part&&fill(candidate,part)){helped=true;break;}
                }
                if(!helped)awaitTier(group,state);
                continue;
            }
            if(job.count&&job.eye==key){
                int next=job.next;
                job.next=(next+job.delta+groups)%groups;
                --job.count;
                if(!status[next].load(std::memory_order_relaxed))fill(next,0);
                continue;
            }
            awaitTier(group,state);
        }
    }
#else
    ;
#endif
    static inline F gather(const float* ptr,F offsets){
#ifdef __AVX512F__
        return _mm512_i32gather_ps(toI(offsets),ptr,4);
#else
        return _mm512_i32gather_ps(ptr,toI(offsets),4);
#endif
    }
    // ready(group) publishes both the axis and the scalar heights. A
    // concurrently built epoch without that ownership kept the original
    // eager lights. These disjoint bands are private to the current sky.
    __attribute__((noinline)) void lightBand(int group,int slot)const{
        auto& table=bands[group];
        unsigned char none=0;
        if(!table.build[slot].compare_exchange_strong(none,1,std::memory_order_relaxed)){
            // Six suns at most are left to wait for: too short to sleep.
            for(int turns=0;!(table.lit[slot>>6].load(std::memory_order_acquire)&(uint64_t(1)<<(slot&63)));)rest(turns);
            return;
        }
        {
            const int first=group*lanes;
            alignas(64) float coord[lanes];
            for(int i=0;i<lanes;i++)coord[i]=float(i);
            F lane=_mm512_load_ps(coord);
            F q=(lane+first)*(4.f/spokes);
            if(key.lens.grid){
                for(int i=0;i<lanes;i++)coord[i]=key.lens.sample(first+i);
                q=_mm512_load_ps(coord);
            }
            F x=absF(q-2)-1,y=sel(q>3,q-4,1-absF(q-1));
            V tangent=norm(V(a)*x+V(b)*y),up(frame.up);
            F base=_mm512_loadu_ps(axisAt+first);
            F scale=_mm512_loadu_ps(reciprocal+first);
            const int column=first+(first&~(stripe-1))*(lastSample-firstSample+1);
            const Meridians plane(base);
            // The chosen world plane lies 0..3 rows behind a multiple of
            // four. Reconstruct the very same height and distance used
            // by the eager path, including a change of pitch.
            auto anchorLight=[&](int i,F offset){
                F h,t;
                if(plane.common>=0){
                    // The four-knot phase is also shared. The bed
                    // heights are a contiguous run in this stripe.
                    int row=i-int(offset.v[0]);
                    h=_mm512_loadu_ps(relief->height.get()+column+stripe*(row-firstSample+1));
                    t=extent(F(lattice[plane.common+row])*scale);
                }else{
                    F at=float(column+stripe*(i-firstSample+1))+lane-offset*stripe;
                    h=gather(relief->height.get(),at);
                    t=extent(gather(lattice,base+i-offset)*scale);
                }
                return directLight(tangent*t+up*sag(t),h,t);
            };
            // The final anchor in a band and the first in the next
            // contribute on *both* sides of that boundary. Share them
            // once, including for a water reflection that needs nearly
            // every illuminated row in a column.
            // Whoever meets a crossing under construction takes the same two
            // suns for itself and stores nothing.
            struct Suns {F at[2]={F(0.f),F(0.f)};};
            auto crossing=[&](int side){
                float* dst=boundary.get()+2*(first+spokes*side);
                auto& state=table.crossing[side];
                Suns suns;
                const unsigned char seen=state.load(std::memory_order_acquire);
                if(seen==2){
                    for(int j=0;j<2;j++)suns.at[j]=_mm512_loadu_ps(dst+j*lanes);
                    return suns;
                }
                unsigned char open=0;
                const bool mine=!seen&&state.compare_exchange_strong(open,1,std::memory_order_relaxed);
                for(int j=0;j<2;j++){
                    int i=firstSample+side*lightRows-1+4*j;
                    suns.at[j]=anchorLight(i,plane.row(origin,i));
                    if(mine)_mm512_storeu_ps(dst+j*lanes,suns.at[j].v);
                }
                if(mine)state.store(2,std::memory_order_release);
                return suns;
            };
            const int start=firstSample+slot*lightRows;
            const int end=std::min(start+lightRows-1,lastSample);
            F previous=1,lastOffset=0;
            Suns before,after;
            const bool left=start!=firstSample,right=end<lastSample;
            if(left){
                lastOffset=plane.row(origin,start-1);
                before=crossing(slot);
                previous=before.at[0];
            }
            if(right)after=crossing(slot+1);
            // The following star sample can overwrite the last three
            // rows of a band. Always include this halo but never publish
            // outside [start,end], so adjacent builders stay disjoint.
            for(int i=start+3;i<=std::min(end+4,lastSample);i+=4){
                F anchor=plane.row(origin,i);
                F light=left&&i==start+3?before.at[1]:
                        right&&i>=end?after.at[i==end?0:1]:
                        anchorLight(i,anchor);
                F inv=1/(4+lastOffset-anchor);
                for(int j=std::max(0,i-end);j<=6&&i-j>=start;j++){
                    F frac=(4+lastOffset-j)*inv;
                    F shade=mix(previous,light,sat(frac));
                    float* dst=sun.get()+first+spokes*(i-j);
                    if(j>=5)shade=sel(frac<0,F(_mm512_loadu_ps(dst)),shade);
                    _mm512_storeu_ps(dst,shade.v);
                }
                lastOffset=anchor;
                previous=light;
            }
            table.lit[slot>>6].fetch_or(uint64_t(1)<<(slot&63),std::memory_order_release);
        }
    }
    inline void ensureBand(int group,int slot)const{
        if(!(bands[group].lit[slot>>6].load(std::memory_order_acquire)&(uint64_t(1)<<(slot&63))))lightBand(group,slot);
    }
    inline void sunlightAt(const int* which,F low)const{
        if(!bands)return;
        int previous=-1;
        for(int i=0;i<lanes;i++){
            int left=which[i]/lanes;
            int row=int(low.v[i])-firstSample;
            int start=row/lightRows,end=(row+1)/lightRows;
            auto fetch=[&](int group){
                int token=group*256+start;
                if(token!=previous)ensureBand(group,start);
                previous=token;
                if(start!=end)ensureBand(group,end);
            };
            fetch(left);
            if((which[i]&(lanes-1))==lanes-1)fetch((left+1)%groups);
        }
    }
    // settleArc has already published both corresponding parent
    // columns through this row. Only the solar bands can still be cold.
    inline F priorLight(F i,F j,F phase,F l,F r,F fraction)const{
        if(bands){
            alignas(64) int which[lanes];
            _mm512_store_si512((I*)which,toI(i));
            sunlightAt(which,l);
        }
        auto shade=[&](F row){
            F at=row*spokes;
            return mix(gather(sun.get(),at+i),gather(sun.get(),at+j),phase);
        };
        return mix(shade(l),shade(r),fraction);
    }
    // The spoke that a ray follows over the ground, and its two parts along the ground.
    inline F azimuth(V ray,int sx,int sy,const PolarLens* detector,F& tx,F& ty)const{
        tx=dot(ray,V(a));ty=dot(ray,V(b));
        F u=absF(ty)/hi(1e-8f,absF(tx)+absF(ty));
        u=sel(tx>0,u,2-u);
        u=sel(ty>0,u,4-u);
        F az=lo(u*(spokes*.25f),spokes-.00025f);
        if(key.lens.grid){
            F refined;
            if(sx>=0&&sy>=0)refined=(detector&&detector->grid?*detector:key.lens).columns(sx,sy);
            else{
                F residual=az*(key.lens.grid/512.f)-float(key.lens.pole*key.lens.grid+key.lens.base);
                refined=residual-floorF(.5f+residual*(.25f/key.lens.grid))*(4.f*key.lens.grid);
            }
            az=lo(spokes-1.00025f,hi(0.f,refined));
        }
        return az;
    }
    // The ridges that a ray clears before it ends. Each is the first row where the running maximum reaches the
    // value that the ray meets behind it. `far`: where the ray ends or the last ridge stood, `t`: the ridge, both in
    // millions of metres. `over`: how far the ray passes above it. Rays without such a ridge get t=0.
    struct Crest {F t,over;};
    IN_ROCKS Crest crest(V ray,F y,F far,int sx=-1,int sy=-1)const
#ifdef PART_ROCKS
    {
        F tx,ty;
        const F az=azimuth(ray,sx,sy,nullptr,tx,ty);
        const F ix=floorF(az),j=sel(ix>spokes-1.5f,0,ix+1),weight=az-ix;
        alignas(64) int which[lanes];
        _mm512_store_si512((I*)which,toI(ix));
        int last=-1;
        for(int i=0;i<lanes;i++){
            const int group=which[i]/lanes,next=(which[i]&(lanes-1))==lanes-1?(group+1)%groups:group;
            if(group!=last)ready(group,levels-1);
            if(next!=group)ready(next,levels-1);
            last=next;
        }
        auto column=[&](F at){return at+floorF(at*(1.f/stripe))*float((lastSample-firstSample+1)*stripe);};
        const F column0=column(ix),column1=column(j);
        auto edge=[&](F row){
            const F base=(row-float(firstSample-1))*stripe;
            return mix(gather(samples.get(),base+column0),gather(samples.get(),base+column1),weight);
        };
        const F tangent=hi(.00001f,sqrtF(tx*tx+ty*ty)),scale=(1+frame.level/frame.r)/tangent;
        const F axis0=gather(axisAt,ix),axis1=gather(axisAt,j),factor0=gather(reciprocal,ix),factor1=gather(reciprocal,j);
        auto range=[&](F row){return mix(extent(gather(lattice,axis0+row)*factor0),extent(gather(lattice,axis1+row)*factor1),weight)*scale;};
        // The last row before `far`, then the first row that is as high as all before it.
        F low=float(firstSample),high=float(lastSample);
        for(int span=lastSample-firstSample;span>0;span>>=1){
            const F middle=floorF((low+high+1.f)*.5f);
            const auto before=range(middle)<far;
            low=sel(before,middle,low);high=sel(before,high,middle-1.f);
        }
        const F top=edge(low);
        F below=float(firstSample-1),reached=low;
        for(int span=lastSample-firstSample+1;span>0;span>>=1){
            const F middle=floorF((below+reached)*.5f);
            const auto found=edge(middle)>top-1.e-7f;
            reached=sel(found,middle,reached);below=sel(found,below,middle);
        }
        const F t=range(reached);
        return {sel(top<y,t,F(0.f)),t*(y-top)};
    }
#else
    ;
#endif
    struct Interval {
        F t0,t1,guess,alpha,fall,light,az,rank;
        F first=0.f,last=0.f,earlier=0.f,ridge=0.f,from=0.f;
    };
    IN_GROUND Interval bracket(V ray,F pixel,F y,F* fraction=nullptr,int sx=-1,int sy=-1,const PolarLens* detector=nullptr)
#ifdef PART_GROUND
    {
        F tx,ty;
        const F az=azimuth(ray,sx,sy,detector,tx,ty);
        F ix=floorF(az),j=sel(ix>spokes-1.5f,0,ix+1),weight=az-ix;
        alignas(64) int which[lanes];
        _mm512_store_si512((I*)which,toI(ix));
        // Avoid walking identical spokes once per component. Leave a
        // final column for the interpolation neighbor in this group.
        const int group0=which[0]/lanes;
        const F center=group0*lanes+(lanes/2-1);
        const bool same=all(absF(ix-center)<lanes*.5f);
        int neighbor=0;
        if(!same){
            if(group0+1<groups&&all(absF(ix-(center+lanes*.5f))<float(lanes)))neighbor=1;
            else if(group0&&all(absF(ix-(center-lanes*.5f))<float(lanes)))neighbor=-1;
        }
        int part=all(y<-.03f)?0:levels-1;
        auto acquire=[&](){
            if(same||neighbor){
                ready(group0,part);
                if(neighbor)ready(group0+neighbor,part);
                return;
            }
            int last=-1;
            for(int i=0;i<lanes;i++){
                int group=which[i]/lanes;
                if(group!=last){ready(group,part);last=group;}
                if((which[i]&(lanes-1))==lanes-1){
                    int neighbor=(group+1)%groups;
                    if(neighbor!=last){ready(neighbor,part);last=neighbor;}
                }
            }
        };
        acquire();
        auto column=[&](F az){
            return az+floorF(az*(1.f/stripe))*float((lastSample-firstSample+1)*stripe);
        };
        F column0=column(ix),column1=column(j);
        // While every receiver follows the same branch, the two
        // angular taps for the packet lie in one or two consecutive
        // rows. Read those rows directly and permute the two taps.
        const bool shared=same||neighbor!=0;
        const int position=(group0-(neighbor<0))*lanes;
        auto at=[&](int origin){
            return origin+(origin&-stripe)*(lastSample-firstSample+1);
        };
        const int tx0=at(position),tx1=at(position+lanes);
        const I ia=addi(toI(ix),ivec(-position)),ib=addi(ia,ivec(1));
        // The acquired groups also publish the direction and
        // radial scale arrays. Use the same two tap indices for
        // these attributes as for the elevation samples.
        auto taps=[&](F firstRow,F secondRow){
#ifdef __AVX512F__
            auto tap=[&](I index){
                return F(_mm512_permutex2var_ps(firstRow.v,index,secondRow.v));
            };
#else
            auto tap=[&](I index){
                F mask=_mm512_castsi256_ps(_mm512_cmpgt_epi32(index,ivec(lanes-1)));
                F a=_mm512_permutevar8x32_ps(firstRow.v,index);
                F b=_mm512_permutevar8x32_ps(secondRow.v,index);
                return sel(mask,b,a);
            };
#endif
            return std::pair<F,F>{tap(ia),tap(ib)};
        };
        auto planar=[&](const float* plane){
            F a=_mm512_loadu_ps(plane+position);
            F b=same?a:F(_mm512_loadu_ps(plane+position+lanes));
            return taps(a,b);
        };
        auto pairColumn=[&](int row){
            F firstRow=_mm512_loadu_ps(samples.get()+tx0+row);
            F secondRow=same?firstRow:F(_mm512_loadu_ps(samples.get()+tx1+row));
            const auto v=taps(firstRow,secondRow);
            return mix(v.first,v.second,weight);
        };
        auto edge=[&](int row){
            if(shared)return pairColumn((row-firstSample+1)*stripe);
            F base=(row-(firstSample-1))*stripe;
            return mix(gather(samples.get(),base+column0),gather(samples.get(),base+column1),weight);
        };
        F tangent=hi(.00001f,sqrtF(tx*tx+ty*ty));
        int nearRow=certificate(part);
        F l=firstSample-1,r=lastSample,loY=-1,hiY=edge(nearRow);
        // A 1000x detector pixel is appreciably smaller than the
        // old broad-field support floor. Keep the angular footprint
        // at one pixel while retaining a nonzero polar denominator.
        F support=hi(key.lens.grid?6.e-8f:.00001f,pixel*tangent);
        // Every stored spoke is a running maximum. For interpolation
        // between two floats in [-1,1], reserve 2e-5 for both roundings.
        // If even one ray lacks full coverage, finish both neighbours.
        while(part+1<levels&&!all(hiY-y>support+.00002f)){
            ++part;
            acquire();
            nearRow=certificate(part);
            hiY=edge(nearRow);
        }
        F cov=sat(.5f+(hiY-y)/support);
        // During the distance handoff even a ray above the sampled
        // skyline may reach the analytic outer shell. Keep its valid
        // spoke indices so every secondary ray reads initialized data.
        if(frame.altitude<=105000.f && !any(cov>0))return {0,0,0,0,0,0,0,F(firstSample-1)};
        // Keep the search in exact sample offsets. The lower endpoint
        // is the initialized dummy row, at offset zero. Each midpoint
        // rounds downward to the next whole stripe before comparison.
        static_assert(stripe==32 && (steps+1)*spokes<(1<<24));
        const auto plan=searchRows[part];
        const I clip=ivec((nearRow-firstSample+1)*stripe);
        const I x0=toI(column0),x1=toI(column1);
        I lower=ivec(0),upper=ivec((plan.upper-firstSample+1)*stripe);
        auto loadRow=[&](I address){
#ifdef __AVX512F__
            return F(_mm512_i32gather_ps(address,samples.get(),4));
#else
            return F(_mm512_i32gather_ps(samples.get(),address,4));
#endif
        };
        auto split=[&](){
            I m=_mm512_and_si512(shr(addi(lower,upper),1),ivec(-stripe));
            I row=_mm512_min_epi32(m,clip);
            F q=mix(loadRow(addi(x0,row)),loadRow(addi(x1,row)),weight);
            auto earlier=q>y;
#ifdef __AVX512F__
            lower=_mm512_mask_blend_epi32(earlier,m,lower);
            upper=_mm512_mask_blend_epi32(earlier,upper,m);
#else
            auto pass=_mm512_castps_si512(earlier.v);
            lower=_mm512_blendv_epi8(m,lower,pass);
            upper=_mm512_blendv_epi8(upper,m,pass);
#endif
            loY=sel(earlier,loY,q);hiY=sel(earlier,q,hiY);
        };
        // The common prefix has one integer midpoint. Retain the
        // two endpoint elevations independently in every lane. At
        // the first disagreement, the same comparison initializes
        // both per-lane offsets before the gather loop takes over.
        int step=0;
        if(shared){
            int a=0,b=(plan.upper-firstSample+1)*stripe;
            for(;step<plan.iterations;){
                ++step;
                const int m=((a+b)>>1)&-stripe;
                F q=pairColumn(std::min(m,(nearRow-firstSample+1)*stripe));
                auto earlier=q>y;
                loY=sel(earlier,loY,q);hiY=sel(earlier,q,hiY);
                if(!any(earlier))a=m;
                else if(all(earlier))b=m;
                else{
#ifdef __AVX512F__
                    lower=_mm512_mask_blend_epi32(earlier,ivec(m),ivec(a));
                    upper=_mm512_mask_blend_epi32(earlier,ivec(b),ivec(m));
#else
                    auto pass=_mm512_castps_si512(earlier.v);
                    lower=_mm512_blendv_epi8(ivec(m),ivec(a),pass);
                    upper=_mm512_blendv_epi8(ivec(b),ivec(m),pass);
#endif
                    break;
                }
                lower=ivec(a);upper=ivec(b);
            }
        }
        for(;step<plan.iterations;++step)split();
        l=toF(shr(lower,5))+(firstSample-1);
        r=toF(shr(upper,5))+(firstSample-1);
        F scale=(1+frame.level/frame.r)/tangent;
        auto attributes=[&](const float* plane){
            if(shared)return planar(plane);
            return std::pair<F,F>{gather(plane,ix),gather(plane,j)};
        };
        auto directions=attributes(axisAt);
        auto factors=attributes(reciprocal);
        // The dominant Cartesian plane is an integer multiple
        // of steps+1. Both directions often share that plane
        // even though their radial scale factors differ.
        const float arrival=key.lens.arrival;
        const Horizon* parent=arrival<1.f?&priorChart():nullptr;
        F a0=0,a1=0,phase=0,axis0=0,axis1=0,g0=0,g1=0;
        if(parent){
            F at=priorAz(az);
            a0=floorF(at);a1=sel(a0>spokes-1.5f,0,a0+1);phase=at-a0;
            axis0=gather(parent->axisAt,a0);axis1=gather(parent->axisAt,a1);
            g0=gather(parent->reciprocal,a0);g1=gather(parent->reciprocal,a1);
        }
        const bool samePlane=all(absF(directions.first-directions.second)<.5f);
        auto chord=[&](F row){
            F left=gather(lattice,directions.first+row);
            F right=samePlane?left:gather(lattice,directions.second+row);
            F hit=mix(extent(left*factors.first),extent(right*factors.second),weight);
            if(!parent)return hit;
            F old=mix(extent(gather(lattice,axis0+row)*g0),extent(gather(lattice,axis1+row)*g1),phase);
            return mix(old,hit,arrival);
        };
        auto first=l<float(firstSample)-.5f;
        F t0=sel(first,0,chord(l)*scale),t1=chord(r)*scale;
        F reach=1.f;
        if(offsetAt&&any(r<float(ridgeEnd+1))){
            F key0=lo(hi(0.f,r-firstSample),float(ridgeEnd-firstSample))*spokes;
            auto applies=(r<float(ridgeEnd+1))&(r>float(firstSample));
            F roll=mix(gather(offsetAt.get(),key0+ix),gather(offsetAt.get(),key0+j),weight);
            if(parent){
                auto* p=parent->offsetAt.get();
                roll=mix(mix(gather(p,key0+a0),gather(p,key0+a1),phase),roll,arrival);
            }
            t1=sel(applies,t1+roll*(t0-t1),t1);
            reach=sel(applies,1.f-roll,reach);
        }
        // A straight height segment is linear in elevation, not
        // direction cosine. Recover signed endpoint gaps in metres.
        // On a plane this eliminates the curvature of t -> dot(up,ray).
        F left=t0*(y-loY*tangent/sqrtF(hi(1.e-9f,1-sq(loY))));
        F right=t1*(hiY*tangent/sqrtF(hi(1.e-9f,1-sq(hiY)))-y);
        left=sel(first,frame.clearance,left);
        F span=hi(.0000001f,left+right);
        F fract=sat(left/span);
        // A normalized ray can round just below -1 at the nadir.
        // In that case the binary search can return the dummy plane
        // at both ends. Preserve that fact alongside the contact.
        F guess=mix(t0,t1,fract);
        F drop=span/hi(.000001f,t1-t0);
        guess=sel(first,frame.clearance/hi(.001f,-y),guess);
        const F firstRange=t0,lastRange=t1;
        // The long-lens path below already compares the continuous
        // angular charts. On wider lenses, the running maximum itself
        // identifies spans that may conceal a nearer silhouette.
        F ridge=0.f,ridgeFrom=0.f;
        if(!detail){
            // A flat prefix means the next sample failed to exceed a
            // previous crest. It can hide an earlier view of that crest
            // even though the rear surface individually solves exactly.
            auto prefix=[&](F row){
                F z=lo(float((nearRow-firstSample+1)*stripe),hi(0.f,(row-(firstSample-1))*stripe));
                return mix(gather(samples.get(),column0+z),gather(samples.get(),column1+z),weight);
            };
            F after=loY,peak=prefix(l-1.f);
            F start=0.f;
            constexpr int count=3;
            for(int step=1;step<=count;step++){
                F row=l-float(step);
                F left=prefix(row-1.f);
                F rise=peak-left;
                F margin=.5f*rise+support;
                F room=rise*.25f;
                const auto possible=(y-peak<margin)&(after-peak<room)&(rise>0.f)&(row>float(firstSample))&(cov>.999f);
                start=sel(possible,row,start);
                after=peak;peak=left;
            }
            if(any(start>0.f)){
                F at=hi(start,float(firstSample+1));
                ridge=mask(chord(at+1.f)*scale,start>0.f);
                ridgeFrom=mask(chord(at-1.f)*scale,start>0.f);
            }
        }
        F earlier=guess;
        if(detail){
            // First select a single visible pressure cell. A finer knot
            // may improve the solve inside polarEndpoint's trust interval,
            // never pull a crossing through a gap to a disconnected ridge.
            struct Root {F a,b,x,d,f;};
            auto refine=[&](const Horizon& h,F i0,F i1,F phase,F& proposal){
                Root z{t0,t1,guess,drop,fract};
                if(h.detail)h.detail->contact(h,part,i0,i1,phase,y,tangent,cov,z.a,z.b,z.x,z.d,scale,z.f,&proposal);
                if(frame.id==0){
                    z=firstInterval(Root{t0,t1,guess,drop,fract},z,pixel);
                }
                return z;
            };
            auto now=refine(*this,ix,j,weight,earlier);
            if(parent){
                F previous=guess;
                auto old=refine(*parent,a0,a1,phase,previous);
                earlier=mix(previous,earlier,arrival);
                now={mix(old.a,now.a,arrival),mix(old.b,now.b,arrival),
                     mix(old.x,now.x,arrival),mix(old.d,now.d,arrival),mix(old.f,now.f,arrival)};
            }
            t0=now.a;t1=now.b;guess=now.x;drop=now.d;fract=now.f;
        }
        // The chord was shortened for the root solve, but illumination
        // and downstream ranks remain on the original pressure lattice.
        if(offsetAt)fract=fract*reach;
        if(fraction)*fraction=sel(l<r,fract,-1.f);
        if(bands){
            int slot=(int(l.v[0])-firstSample)/lightRows;
            F middle=firstSample+slot*lightRows+(lightRows/2-1);
            if((same||neighbor)&&all(absF(l-middle)<lightRows*.5f)){
                ensureBand(group0,slot);
                if(neighbor)ensureBand(group0+neighbor,slot);
            }else sunlightAt(which,l);
        }
        auto visibility=[&](F row){
            F base=row*spokes;
            return mix(gather(sun.get(),base+ix),gather(sun.get(),base+j),weight);
        };
        F light=frame.id>1?F(1):mix(visibility(l),visibility(r),fract);
        if(parent)light=mix(parent->priorLight(a0,a1,phase,l,r,fract),light,arrival);
        return {t0,t1,guess,cov,drop,light,az,l+fract,firstRange,lastRange,earlier,ridge,ridgeFrom};
    }
#else
    ;
#endif
    IN_ROCKS F relight(F az,F rank,F fraction)const
#ifdef PART_ROCKS
    {
        // A rounded rank cannot stand in for the fractional crossing.
        // Recover only its integral interval and use the exact weight
        // saved in place of the old illumination.
        F l=sel(fraction<0,float(firstSample-1),floorF((rank-fraction)+.5f));
        fraction=hi(fraction,0.f);
        F ix=floorF(az),j=sel(ix>spokes-1.5f,0,ix+1),weight=az-ix;
        alignas(64) int which[lanes];
        _mm512_store_si512((I*)which,toI(ix));
        int part=0;
        while(part+1<levels&&!all(l<float(certificate(part))))++part;
        int last=-1;
        for(int i=0;i<lanes;i++){
            int group=which[i]/lanes;
            if(group!=last){ready(group,part);last=group;}
            if((which[i]&(lanes-1))==lanes-1){
                int neighbor=(group+1)%groups;
                if(neighbor!=last){ready(neighbor,part);last=neighbor;}
            }
        }
        sunlightAt(which,l);
        auto visibility=[&](F row){
            F base=row*spokes;
            return mix(gather(sun.get(),base+ix),gather(sun.get(),base+j),weight);
        };
        F value=mix(visibility(l),visibility(l+1),fraction);
        if(key.lens.arrival<1.f){
            F at=priorAz(az),i=floorF(at),j=sel(i>spokes-1.5f,0,i+1);
            value=mix(priorChart().priorLight(i,j,at-i,l,l+1,fraction),value,key.lens.arrival);
        }
        return value;
    }
#else
    ;
#endif
};
IN_GROUND std::shared_ptr<Horizon> horizonFor(const Camera& c,const Frame& f,PolarLens* detector=nullptr)
#ifdef PART_GROUND
{
    if(f.altitude>182000.f || f.clearance<=0)return {};
    Vec b=world[f.id].pos;
    Horizon::Key k{double(c.pos.x)-b.x,double(c.pos.y)-b.y,double(c.pos.z)-b.z,f.id,f.projection};
    // Polar meridians contain baked direct shadow samples and reflected
    // radiance. Only assign the same key to the same illumination.
    if(ephemeris::enabled()&&f.id<2){
        k.phase=c.preciseTime();
        k.solar=ephemeris::solarFrame(c).date(k.phase);
    }
    if(c.nearBody==f.id){k.x=c.nearEye[0];k.y=c.nearEye[1];k.z=c.nearEye[2];}
    k.lens=PolarLens::view(c,f.up,f.id==0?f.projection:0.f);
    if(detector)*detector=k.lens;
    // The lock only finds or reserves a seat. The chart is made outside:
    // by the first caller of this very eye and time, while callers of any
    // other chart go on. A chart of the same strip takes over its ground.
    struct Seat {
        Horizon::Key key;
        std::once_flag once;
        std::atomic<bool> begun{false},ready{false};
        std::shared_ptr<Horizon> p;
        std::shared_ptr<Seat> donor;
    };
    struct Entry {uint64_t used=0;std::shared_ptr<Seat> seat;};
    static std::array<Entry,8> bank;
    static uint64_t stamp=0;
    static std::mutex guard;
    std::shared_ptr<Seat> seat,retired;
    {
        std::lock_guard<std::mutex> hold(guard);
        Entry* slot=&bank[0];
        std::shared_ptr<Seat> donor;
        for(auto& e:bank){
            if(e.seat){
                const auto& prior=e.seat->key;
                // Keep the new ray mapping with the caller. World columns,
                // coverage limits, eye, optical pitch and epoch must match.
                if(prior==k||(detector&&prior.sameStrip(k)&&
                    prior.phase==k.phase&&prior.solar==k.solar)){
                    e.used=++stamp;seat=e.seat;break;
                }
                if(prior.sameStrip(k))donor=e.seat;
            }
            if(e.used<slot->used)slot=&e;
        }
        if(!seat){
            seat=std::make_shared<Seat>();
            seat->key=k;seat->donor=std::move(donor);
            retired=std::move(slot->seat);
            slot->seat=seat;slot->used=++stamp;
        }
    }
    auto make=[&k,&f](Seat& own,auto&& self)->void{
        if(own.ready.load(std::memory_order_acquire))return;
        // A short wait for the one who is already making it.
        if(own.begun.exchange(true,std::memory_order_acq_rel))
            for(int turns=0;turns<2048&&!own.ready.load(std::memory_order_acquire);++turns)_mm_pause();
        std::call_once(own.once,[&]{
            std::shared_ptr<Horizon::Relief> shared;
            if(own.donor){
                // The same strip at another time: this caller's frame has
                // the same eye and ground, so it can also finish the donor.
                if(!own.donor->ready.load(std::memory_order_acquire))self(*own.donor,self);
                shared=own.donor->p->relief;
            }
            own.p=std::make_shared<Horizon>(own.key,f,std::move(shared));
            own.donor.reset();
            own.ready.store(true,std::memory_order_release);
        });
    };
    make(*seat,make);
    return seat->p;
}
#else
;
#endif
}
