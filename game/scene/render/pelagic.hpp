#pragma once
#include "parts.hpp"
// Included inside peri after the spectral gas operators. Pressure, cloud
// albedo, heat and diffuse light live on the same rotating 3D grid used by
// the simulator. The pilot can clip its support but cannot move a layer.
#include "precipitation.hpp"
#include "nimbus.hpp"
#include "pressure-grid.hpp"
namespace pelagic {
// The projected pressure and wind columns evolve far more slowly
// than the droplets and objects in front. Their angular quadrature
// has a finite sample aperture while the camera is stationary. This
// is an explicit time rule. It has no history-dependent output.
struct Aperture {
    static constexpr int bins=4,frequency=8;
    struct Tick {double seconds;unsigned stamp;};
    static bool valid(const Camera& c){
        if((c.nearBody!=0&&c.nearBody!=2)||c.w!=1920||c.h!=1080||!maritime::available()||
           !nimbus::water()||!nimbus::synopticWind()||c.count>=16||
           c.ships[15].id!=0x31544f4d||!(c.preciseTime()>=0.&&c.preciseTime()*24.<2147483645.))return false;
        // The fixed pressure shutter is valid only while a star moves
        // less than its own radius between two neighbouring samples.
        // Bound the apparent spin of Pelagos and the minimum angular
        // radius of the smaller star at the far side of the orbit.
        if(ephemeris::enabled()){
            constexpr double far=ephemeris::au*(ephemeris::sea.a*(1.+ephemeris::sea.e)+
                    ephemeris::separation/ephemeris::au*ephemeris::primary/
                    (ephemeris::primary+ephemeris::secondary))+ephemeris::armA;
            constexpr double radius=ephemeris::r2/far;
            const double arc=ephemeris::solarFrame(c).rate*ephemeris::fast*ephemeris::tide;
            // Direct remote chords use the shorter 24 Hz pressure shutter.
            const int hz=c.nearBody==2?24:frequency;
            if(arc>radius*hz)return false;
        }
        Vec v=c.motion();
        return v.x==0&&v.y==0&&v.z==0;
    }
    static constexpr int farBins=15;
    static int band(const Camera& c,int x,int y){
        // A 512-bit packet and its two 256-bit halves are assigned
        // the same aperture, independent of strip cuts or ordering.
        unsigned k=unsigned(x*(sizeof(F)/4))>>4;
        unsigned h=k*11+unsigned(y)*3u+unsigned(y>>2);
        // Each 60 Hz image refreshes 2/5 of the direct sky at
        // 24 Hz. A multiple of five spreads this work evenly between
        // strips and prevents alternating one- and two-band bursts.
        return c.nearBody==2?h%farBins:h&(bins-1);
    }
    static constexpr int division=17;
    static int sector(int x,int y){
        int packet=int(x*(sizeof(F)/4))>>4;
        return (y+packet*0)%division;
    }
    static constexpr int angularHz=12;
    struct Bracket {
        unsigned step;
        double low,high,fraction;
        double time(int next=0)const{return next?high:low;}
    };
    // Both sides of a weather exchange contain the measured endpoint
    // but each has only one of its neighbours. Insert that endpoint in
    // the aperture clock. Interpolating a stationary ray can then never
    // implicitly carry one of the neighbours across the handoff.
    static Bracket span(double seconds,double phase,int hz){
        const double value=seconds*hz-phase;
        int left=int(value);
        if(double(left)>value)--left;
        const double u=(double(left)+phase)/hz,v=(double(left+1)+phase)/hz;
        double a=u,b=v;
        unsigned slot=unsigned(left);
        // A new physical knot also advances the cache stamp. Consecutive
        // slots share the exact same edge. Coincident edges may skip one
        // stamp, in which case both samples are calculated normally.
        auto insert=[&](double k){
            if(k<=seconds){
                ++slot;
                a=std::max(a,k);
            }else b=std::min(b,k);
        };
        auto paired=[&](const synoptic::Interval& f){
            if(f.hasPrevious()){
                insert(f.past.second);
                insert(f.current.second);
            }
        };
        paired(synoptic::circulation);
        paired(synoptic::hydrometeors);
        const auto& local=atmosphere::fields[0];
        if(local.inverse>0&&!local.past.empty()){
            insert(local.start);
            // The common C0 controller schedules both ends on the wire
            // float lattice. Recover the exact upper knot when the
            // transmitted duration has the same stored reciprocal.
            const double estimated=double(local.start)+1./local.inverse;
            const float edge=float(estimated);
            const bool exact=edge>local.start&&1.f/(edge-local.start)==local.inverse&&
                             local.preciseFraction(edge)==1.f;
            insert(exact?double(edge):estimated);
        }
        double f=a==u&&b==v?value-left:
                 b>a?std::clamp((seconds-a)/(b-a),0.,1.):0.;
        return {slot,a,b,f};
    }
    static Bracket samples(double seconds,int i){
        return span(seconds,double(i)/division,angularHz);
    }
    static Tick tick(const Camera& c,int i){
        // The large, distant planetary disk uses the native angular
        // samples and a shorter aperture. At 24 Hz, every direct
        // shutter tick fits the 12-bit stamp during a 128 s bank.
        const double seconds=c.preciseTime();
        const int hz=c.nearBody==2?24:frequency;
        const double phase=double(i)/(c.nearBody==2?farBins:bins);
        auto sample=span(seconds,phase,hz);
        int side=sample.fraction>=.5;
        return {sample.time(side),unsigned(sample.step+side+1)&65535u};
    }
};
// Diffuse transport in the pressure column. The conservative slab
// uses the transport optical depth (1-g)*tau in a two-stream closure.
// Adding the shaded ground first gives the net flux fraction at a
// parcel. Its source includes the first angular moment of that field.
struct Slab {
    static inline V diffuse(F above,F below,F mu,F solar,F amberSun,
                            F whitePower,F orangePower,F sky){
        constexpr float transport=.12f;
        F net=.84f/(1.f+(.84f*transport)*below);
        F down=1.f/(1.f+transport*above*net);
        F moment=down*(1.f-.5f*net*(1.f-1.2800000f*mu));
        F white=whitePower*hi(0,solar);
        F amber=.112f*orangePower*hi(0,amberSun);
        V flux=(V(1,.944f,.843f)*white+V(1.33f,.863f,.527f)*amber)*.72f
              +V(.39f,.609f,1.083f)*(.191f*sky);
        return V(.00053f,.00172f,.00458f)+flux*moment;
    }
};
// The light field lives on a shell outside the cloud deck.
// Integer addresses and a physical receiver cone determine the result.
// The renderer can discard, share or regenerate a tile in any order.
struct Eclipse {
    static constexpr int side=4,count=side*side,layers=8;
    static constexpr float support[]={0.000244140625000f,0.000976562500000f,0.002197265625000f,0.003906250000000f,0.015625000000000f,0.062500000000000f,0.250000000000000f,1.000000000000000f};
    static constexpr int taps(int i){return i>3?1:i==2?3:4;}
    struct Key {
        int x,y,level;
        uint32_t version,meteorology,first;
        double time;
        float phase;
        uint32_t water;
        const uint32_t *older,*newer;
        // A pressure knot and its illumination have independent clocks.
        // The assembled tile also depends on the span between solar knots.
        double solar=0.,speed=1.;
        bool operator==(const Key& k)const{
            return x==k.x&&y==k.y&&level==k.level&&first==k.first&&version==k.version&&
                   meteorology==k.meteorology&&water==k.water&&time==k.time&&
                   solar==k.solar&&speed==k.speed&&
                   older==k.older&&newer==k.newer&&(phase==k.phase||older==newer);
        }
    };
    // Octahedral chart on a physical atmospheric shell. The address
    // of a column follows the supporting weather, never the oblique
    // projection of the planetary centre as the star rotates in the sky.
    static constexpr float chartRadius=16.f,reference=.0316f;
    struct UV {F x,y;};
    static inline UV chart(V point,V light,float radius){
        F b=dot(point,light);
        F reach=sqrtF(sq(b)+sq(F(radius+reference))-dot(point,point))-b;
        V p=point+light*reach;
        F gain=1.f/hi(.01f,absF(p.x)+absF(p.y)+absF(p.z));
        F x=p.x*gain,z=p.z*gain;
        return {sel(p.y<0,signCopy(1.f-absF(z),x),x)*chartRadius,
                sel(p.y<0,signCopy(1.f-absF(x),z),z)*chartRadius};
    }
    static inline V normal(F x,F y){
        F v=1-absF(x)-absF(y),t=sat(-v);
        return norm(V(x-signCopy(t,x),v,y-signCopy(t,y)));
    }
    // A pressure shadow sweeps a short segment of the weather chart.
    // The full unanchored macro and meso displacement is below 73 km.
    // Keep an extra 5 km margin to the outer 5 by 5 angular footprint.
    // At longer slants or near a pole the measured sky remains active.
    static inline F bracket(V midpoint,F length){
        F xz=sqrtF(sq(midpoint.x)+sq(midpoint.z));
        F available=lo(xz,9.9f)*.0194f-.078f;
        // Conservatively reduce the displaced cloud lid. The two
        // transported frontal bands and two vertical displacements
        // lift a pressure surface by less than 6.82 km. Preserve the
        // maximum fallout height regardless of that displacement.
        F limit=hi(.02501f,nimbus::Horizon::maximum(midpoint,F(0))-.00122f);
        return sel(length*.5002f<available,limit,F(.05f));
    }
    struct Atlas {
        Key key{};
        alignas(64) float trans[count*(11*4+1)];
        void build(V beam,float radius,int requested=0,int previous=44);
    };
    // A receiving surface only queries two consecutive levels of the
    // optical column. Cache those exact levels. The vertical index
    // joins the horizontal address in the key, even within a packet.
    struct Pair {
        Key key{};
        float trans[2*count];
        void integrate(V star,float radius){
            // The incident column and all accumulated transmittances
            // above the receiver do not depend on which two levels the
            // interpolation reads. Other physical parameters remain exact.
            struct Entry {
                Atlas column;
                V light;
                float sphere;
                uint32_t generation,lowest;
            };
            constexpr unsigned size=64;
            static thread_local std::unique_ptr<Entry[]> recent;
            if(!recent)recent=std::make_unique<Entry[]>(size);
            Key stamp=key;
            stamp.first=0;
            uint64_t ticks;
            std::memcpy(&ticks,&stamp.time,sizeof(ticks));
            unsigned date=unsigned(ticks)^unsigned(ticks>>32);
            unsigned block=unsigned(stamp.x)*0x792dc847u+unsigned(stamp.y)*0x16e9d54du+
                           unsigned(stamp.level)*0xcabf0177u;
            block^=date*0x2745937fu;
            auto& item=recent[(block^(block>>16))&(size-1)];
            Atlas& column=item.column;
            if(item.generation!=epoch||!(stamp==column.key)||stamp.phase!=column.key.phase||
               radius!=item.sphere||std::memcmp(&item.light,&star,sizeof(star))){
                item.generation=epoch;
                item.light=star;
                item.sphere=radius;
                column.key=stamp;
                item.lowest=key.first;
                column.build(star,radius,int(key.first));
            }else if(key.first<item.lowest){
                column.build(star,radius,int(key.first),int(item.lowest));
                item.lowest=key.first;
            }
            std::memcpy(trans,column.trans+key.first*count,sizeof(trans));
        }
        inline F at(F index)const{
#ifdef __AVX512F__
            return F(_mm512_i32gather_ps(toI(index),trans,4));
#else
            return F(_mm256_i32gather_ps(trans,toI(index),4));
#endif
        }
        inline F read(F x,F y,F altitude)const{
            // A neighbouring live pixel can request this tile while a
            // lane outside the body has no pressure coordinate. A MINPS
            // or MAXPS with an unordered operand returns its second input.
            F i=lo(2,hi(floorF(x),0)),j=lo(2,hi(floorF(y),0));
            F u=sat(x-i),v=sat(y-j);
            float scale=float(taps(key.level));
            F z=altitude*scale;
            F t=sat(z-float(key.first));
#if defined(__AVX512F__)
            // A complete pressure plane fits in a single register. Keep
            // both levels and select the same four vertices in each.
            const I cells=toI(i+j*side);
            auto sample=[&](const float* plane){
                const auto data=_mm512_loadu_ps(plane);
                auto corner=[&](int offset){
                    return F(_mm512_permutexvar_ps(addi(cells,ivec(offset)),data));
                };
                return mix(mix(corner(0),corner(1),u),mix(corner(side),corner(side+1),u),v);
            };
            return mix(sample(trans),sample(trans+count),t);
#else
            F start=i+j*side;
            auto sample=[&](F cell){
                F a=at(cell),b=at(cell+1),c=at(cell+side),d=at(cell+side+1);
                return mix(mix(a,b,u),mix(c,d,u),v);
            };
            return mix(sample(start),sample(start+count),t);
#endif
        }
    };
    V eye,beam;
    float apparent=.0055f;
    float supportWeight=0,radius=0;
    Key stamp{};
    // Every point of the solar shell has a single time quadrature,
    // independent of observer speed and worker cuts. Eight offsets on
    // the 16 Hz clock keep neighboring columns from refreshing in unison.
    static constexpr unsigned phases=8,frequency=16;
    struct Window {
        double at[2];
        Key material[2];
        uint32_t hash[2];
        Vec lamp[2];
        float weight,tau[2];
    };
    Window windows[phases];
    bool timed=false;
    const Window& clock(int x,int y,int layer)const{
        unsigned group=unsigned(x)*13u+unsigned(y)*11u+unsigned(layer)*3u;
        return windows[group&(phases-1)];
    }
    void prepare(V site,V lamp,float height,float r,double time,float tau,const Camera* observer=nullptr){
        eye=site;
        beam=lamp;
        radius=r;
        if(ephemeris::enabled()){
            const auto sun=ephemeris::at(0,time);
            beam=lightVector(sun.key);
            apparent=float(sun.mainAngle);
        }
        const auto& f=atmosphere::fields[0];
        stamp={0,0,0,f.active,synoptic::circulation.revision,0,time,tau,
               synoptic::hydrometeors.revision,f.past.data(),f.current.data(),
               ephemeris::solarTime(time),ephemeris::solarSpeed()};
        timed=false;
        if(time>=0&&time*24.<2147483645.&&maritime::available()&&nimbus::water()&&nimbus::synopticWind()){
            // Only the ephemeris is reused across calls. Weather phase,
            // support, and cut points always come from the active pair.
            struct Sun {double at=-1.e6;Vec dir;};
            static thread_local Sun stars[phases][2];
            for(unsigned i=0;i<phases;i++){
                const auto k=Aperture::span(time,double(i)/phases,frequency);
                auto& w=windows[i];
                w.weight=float(k.fraction);
                for(unsigned j=0;j<2;j++){
                    w.at[j]=k.time(j);
                    w.tau[j]=f.preciseFraction(w.at[j]);
                    auto& key=w.material[j];
                    key=stamp;
                    key.time=w.at[j];
                    key.solar=ephemeris::solarTime(key.time);
                    key.phase=w.tau[j];
                    // A knot at the end of one interval may be the start
                    // of the next. Name a pure endpoint by its committed
                    // field. Interpolated knots still require both fields.
                    // Circulation and condensate can arrive independently.
                    auto identity=[&](const synoptic::Interval& q){
                        const double weight=q.weight(key.time);
                        if(weight==1.&&q.current.provenance)return q.current.provenance*2u;
                        if(weight==0.&&q.hasPrevious()&&q.past.provenance)return q.past.provenance*2u;
                        return q.revision*2u+1u;
                    };
                    key.meteorology=identity(synoptic::circulation);
                    key.water=identity(synoptic::hydrometeors);
                    // Keep the true phase for integration. Only the key
                    // aliases the two roles of a single immutable buffer.
                    if(key.phase==1)key.older=key.newer;
                    else if(key.phase==0&&f.previousActive){
                        key.newer=key.older;
                        key.version=f.previousActive;
                    }
                    // The slot count can change at an exchange even for
                    // a physically identical date. Index by date instead.
                    uint64_t ticks;
                    std::memcpy(&ticks,&key.time,sizeof(ticks));
                    uint32_t code=(uint32_t(ticks)^uint32_t(ticks>>32))*0x2745937fu;
                    w.hash[j]=code^(code>>16);
                    auto& sun=stars[i][(k.step+j)&1u];
                    if(sun.at!=key.solar){
                        auto light=ephemeris::atSolar(0,key.solar).key;
                        sun={key.solar,{float(light.x),float(light.y),float(light.z)}};
                    }
                    w.lamp[j]=sun.dir;
                }
            }
            timed=true;
        }
        supportWeight=1;
    }
    // A worker's strips share world tiles. begin() runs only on the
    // worker command thread while its render threads are idle. During
    // an epoch, every published value is immutable. A busy or full
    // bucket falls back to local recomputation of the identical value.
    inline static std::uint32_t epoch=1;
    struct Slot {
        std::atomic<std::uint32_t> published{0};
        Pair value;
    };
    static constexpr unsigned slots=16384,blocks=65536;
    template<bool physical=false> static Slot* directory(){
        static auto storage=std::make_unique<Slot[]>(physical?blocks:slots);
        return storage.get();
    }
    static void begin(){
        if(++epoch==0x80000000u){
            auto clear=[](Slot* slot,unsigned n){
                for(unsigned i=0;i<n;i++)slot[i].published.store(0,std::memory_order_relaxed);
            };
            clear(directory(),slots);
            clear(directory<true>(),blocks);
            epoch=1;
        }
    }
    // Pressure integration works on disjoint SIMD blocks. Bilinear
    // interpolation needs four corners and therefore uses one cell of
    // overlap. Each shared corner always comes from a single producer.
    template<bool physical=false> inline const Pair& tile(int i,int x,int y,unsigned first,unsigned frame=0)const{
        uint32_t h=uint32_t(x)*0x792dc847u+uint32_t(y)*0x16e9d54du+uint32_t(i)*0xcabf0177u;
        h^=first*0x38a75211u;
        h^=h>>16;
        constexpr int stride=physical?side:side-1;
        Key key;
        V star=beam;
        if constexpr(physical){
            const auto& w=clock(x,y,i);
            key=w.material[frame];
            if(ephemeris::enabled())star=V(w.lamp[frame]);
            h^=w.hash[frame];
        }else key=stamp;
        key.x=x*stride;key.y=y*stride;key.level=i;key.first=first;
        auto build=[&](Pair& value){
            value.key=key;
            if constexpr(physical)value.integrate(star,radius);
            else if(timed)assemble(value);
            else value.integrate(star,radius);
        };
        auto* cells=directory<physical>();
        constexpr unsigned capacity=physical?blocks:slots;
        const auto now=epoch;
        const auto busy=now|0x80000000u;
        for(unsigned j=0;j<3;j++){
            Slot& slot=cells[(h+j*0x3e91u)&(capacity-1)];
            auto state=slot.published.load(std::memory_order_acquire);
            if(state!=now&&state!=busy){
                if(slot.published.compare_exchange_strong(state,busy,std::memory_order_acq_rel)){
                    if(!(slot.value.key==key))build(slot.value);
                    slot.published.store(now,std::memory_order_release);
                    return slot.value;
                }
            }
            if(state==busy){
                for(int attempt=0;attempt<8&&state==busy;attempt++){
                    _mm_pause();
                    state=slot.published.load(std::memory_order_acquire);
                }
            }
            if(state==now&&slot.value.key==key)return slot.value;
        }
        // Long, oblique rows can exceed the shared directory. Several
        // neighbouring pressure levels then compete for the same local
        // address before the next row reaches it. Keep a small set of
        // exact alternatives and allocate storage only as it fills.
        constexpr unsigned bins=physical?32:256,ways=8,batch=32;
        struct Entry {uint32_t hash=0,last=0;Pair* page=nullptr;};
        struct Table {
            Entry rows[bins][ways];
            std::unique_ptr<Pair[]> pool[bins*ways/batch];
            unsigned used=0;
            uint32_t clock=0;
            Pair* acquire(){
                auto& block=pool[used/batch];
                if(!block)block.reset(new Pair[batch]);
                return &block[used++%batch];
            }
        };
        static thread_local std::unique_ptr<Table> table;
        if(!table)table.reset(new Table);
        auto& row=table->rows[h&(bins-1)];
        auto* victim=&row[0];
        const auto turn=++table->clock;
        for(auto& e:row){
            if(!e.page){
                e.page=table->acquire();
                victim=&e;
                break;
            }
            if(e.hash==h&&e.page->key==key){
                e.last=turn;
                return *e.page;
            }
            if(turn-e.last>turn-victim->last)victim=&e;
        }
        victim->last=turn;
        victim->hash=h;
        auto& cell=*victim->page;
        build(cell);
        return cell;
    }
    // At most four physical blocks cover the requested 4 by 4 stencil.
    // Interpolate at the true instant before spatial filtering. Even
    // across a block boundary a shared corner has the same two dates.
    void assemble(Pair& destination)const{
        const auto& key=destination.key;
        for(int y=0;y<side;){
            int v=key.y+y,dy=v&(side-1),h=std::min(side-dy,side-y);
            for(int x=0;x<side;){
                int u=key.x+x,dx=u&(side-1),w=std::min(side-dx,side-x);
                int a=(u-dx)/side,b=(v-dy)/side;
                float t=clock(a,b,key.level).weight;
                const auto& base=tile<true>(key.level,a,b,key.first,t>=1);
                for(int l=0;l<2;l++)for(int j=0;j<h;j++){
                    std::memcpy(&destination.trans[l*count+(y+j)*side+x],
                        &base.trans[l*count+(dy+j)*side+dx],sizeof(float)*w);
                }
                if(t>0&&t<1){
                    const auto& next=tile<true>(key.level,a,b,key.first,1);
                    for(int l=0;l<2;l++)for(int j=0;j<h;j++)for(int r=0;r<w;r++){
                        float& q=destination.trans[l*count+(y+j)*side+x+r];
                        q+=(next.trans[l*count+(dy+j)*side+dx+r]-q)*t;
                    }
                }
                x+=w;
            }
            y+=h;
        }
    }
    template<class M> inline F lookup(int i,F x,F y,F level,M valid)const{
        x=hi(-1.e6f,lo(x,1.e6f));y=hi(-1.e6f,lo(y,1.e6f));
        F tx=floorF(x*(1.f/3)),ty=floorF(y*(1.f/3));
        F u=x-tx*3.f,v=y-ty*3.f;
#if defined(__AVX512F__)
        int bits=int(valid);
#else
        int bits=_mm256_movemask_ps(valid.v);
#endif
        F result=0;
        float scale=float(taps(i));
        F z=lo(11.f*scale-1.f,hi(floorF(level*scale),0));
        while(bits){
            int k=__builtin_ctz(unsigned(bits));bits&=bits-1;
            float a=tx.v[k],b=ty.v[k];
            const float first=z.v[k];
            const auto& entry=tile(i,int(a),int(b),unsigned(first));
            auto selected=(absF(tx-a)<.5f)&(absF(ty-b)<.5f)&(absF(z-first)<.5f);
            F value=entry.read(u,v,level);
            result=sel(selected,value,result);
#if defined(__AVX512F__)
            bits&=~int(selected);
#else
            bits&=~_mm256_movemask_ps(selected.v);
#endif
        }
        return result;
    }
    inline F visibility(V pos,F level,F baseline,F cone=0.f,F projected=0.f)const{
        if(!(supportWeight>0))return baseline;
        auto here=chart(pos,beam,radius);
        F x=here.x,y=here.y;
        F day=smooth(-.04f,.084f,dot(pos,beam)*(1.f/radius));
        // The extra shelf is reserved for broad receivers. Keep
        // the narrow lattice for small near-surface footprints.
        F narrow=cone*12.f;
        F broad=hi(lo(.001f,narrow),lo(support[2]*1.78f,cone*5.25f));
        F scale=mix(narrow,broad,projected);
        F left=mask(day,level<11.f),sum=day-left;
        for(int i=0;i<layers;i++){
            F z=1/support[i];
            F blend=i==layers-1?F(1):smooth(3.2110000f,1.7890000f,scale*z);
            if(i==2)blend=blend*projected;
            F w=left*blend;
            if(any(w>0)){
                F light=lookup(i,x*z,y*z,level,w>0);
                sum=sum+light*w;
                left=hi(0,left-w);
            }
            if(!any(left>0))break;
        }
        return sum+baseline*(1-day);
    }
    // A narrow sunlit packet has no broad-footprint contribution.
    // The daylight interpolation is saturated, so visibility() gives
    // the coarse baseline zero weight on every lane.
    inline bool covered(V pos,F h,F cone=0.f)const{
        return supportWeight>0&&all((cone<.000078f)&(h<.03160f)&
                                     (dot(pos,beam)>.09f*radius));
    }
    struct Footprint {F direct,projected;};
    Footprint surface(V pos,F h,F cone)const;
    F ground(V pos,F h,F baseline,F cone,Footprint footprint)const;
    F ground(V pos,F h,F baseline,F cone=0)const{
        return ground(pos,h,baseline,cone,surface(pos,h,cone));
    }
};

struct Flux {V source;F clear,moment;};
// A local pressure ray knows the camera height independently of its
// rounded world position. Along this ray delta = |eye+s*d|^2 - R^2.
// In the near field evaluate it relative to the reference sphere.
struct Radial {
    float radius,eye,weight,offset;
    F pivot;
    static inline F add(F x,F y,F z){
#ifdef __AVX512F__
        return F(_mm512_fmadd_ps(x.v,y.v,z.v));
#else
        return F(_mm256_fmadd_ps(x.v,y.v,z.v));
#endif
    }
    inline Radial(float r,float h,F along):radius(r),eye(h),pivot(along){
        // Along an orbital ray, height uses the original nearest
        // point. The camera-relative expansion is best conditioned
        // only within a few hundred km of the pressure shell.
        float u=std::clamp((.36f-std::abs(h))*(1.f/.24f),0.f,1.f);
        weight=u*u*(3.f-2.f*u);
        offset=float(double(h)*(2.*r+h));
    }
    inline F height(V position,F distance)const{
        if(!(weight>0))return len(position)-radius;
        F delta=add(distance,distance-2.f*pivot,offset);
        F u=delta*(1.f/(radius*radius));
        // 2/(1+sqrt(1+u)) through the second order. The omitted
        // contribution is below 0.7 mm in the 31.6 km water shell.
        F local=(delta*(.5f/radius))*add(u,add(u,.125f,-.25f),1.f);
        if(weight>=1.f)return local;
        return mix(len(position)-radius,local,weight);
    }
    inline F difference(F z)const{
        return (z-eye)*(2.f*radius+eye+z);
    }
    inline F root(F z,F impact)const{
        if(!(weight>0))return sqrtF(sq(radius+z)-impact);
        F span=add(pivot,pivot,difference(z));
        if(weight>=1.f)return sqrtF(span);
        return sqrtF(mix(sq(radius+z)-impact,span,weight));
    }
    template<class M> inline F site(F z,F rise,M outbound)const{
        F raw=sel(outbound,pivot+rise,pivot-rise);
        if(!(weight>0))return raw;
        // Use the product of the two roots for the one nearest
        // the eye. A negative discriminant keeps the tangent.
        F sign=sel(outbound,F(1),F(-1));
        F small=sign*difference(z)/hi(1.e-12f,rise+absF(pivot));
        F local=sel((sign*pivot<0)&(rise>0),small,raw);
        return weight>=1.f?local:mix(raw,local,weight);
    }
    inline F enter(F z,F rise)const{return site(z,rise,F(0)>0);}
    inline F exit(F z,F rise)const{return site(z,rise,F(1)>0);}
    inline F side(F z,F squared,F distance)const{
        if(!(weight>0))return squared-sq(radius+z);
        F joint=(z-eye)*(2.f*radius+eye+z);
        F near=(distance-2.f*pivot)*distance-joint;
        if(weight>=1.f)return near;
        return mix(squared-sq(radius+z),near,weight);
    }

};

// The C0 wind displacements act on the centre of each updraft.
// A cubic value lattice aligns these cores along its Cartesian edges.
// Use the four nearest vertices of the body-centred cubic lattice;
// skew only the coordinates used to locate the enclosing tetrahedron.
struct Thermal {
    using Foot=maritime::Footprint;
    using Contrast=Foot::Contrast;
    static inline V skew(V p){
        F q=(p.x+p.y+p.z)*(1.f/3);
        return p+V(q,q,q);
    }
    template<class M> static inline I select(M m,I a,I b){
#ifdef __AVX512F__
        return _mm512_mask_blend_epi32(m,b,a);
#else
        return _mm256_blendv_epi8(b,a,_mm256_castps_si256(m.v));
#endif
    }
    template<int bit> static inline F sign(I h){
#ifdef __AVX512F__
        return F(_mm512_castsi512_ps(_mm512_or_si512(ivec(0x3f800000),
            _mm512_and_si512(_mm512_slli_epi32(h,bit),ivec(int(0x80000000u))))));
#else
        return F(_mm256_castsi256_ps(_mm256_or_si256(ivec(0x3f800000),
            _mm256_and_si256(_mm256_slli_epi32(h,bit),ivec(int(0x80000000u))))));
#endif
    }
    // The squared support of 1/2 leaves every omitted vertex outside
    // the kernel. A sorted skew cell has face normals of length sqrt(2).
    // An omitted integer vertex violates a face inequality by at least
    // one, so its physical distance is at least 1/sqrt(2). A tied
    // neighbour contributes zero value and slope.
    template<bool lit>
    __attribute__((always_inline)) static inline Contrast kernel(I seed,V u,V ray){
        F cover=hi(0.f,.5f-dot(u,u));
        I h=muli(xori(seed,shr(seed,15)),0x27d4eb2d);
        V g(sign<0>(h),sign<7>(h),sign<15>(h));
        F projected=dot(g,u);
        F profile=sq(cover);
        F direction=0;
        if constexpr(lit)direction=profile*(cover*dot(g,ray)-6.f*projected*dot(u,ray));
        return {profile*cover*projected,direction};
    }
    template<bool lit>
    __attribute__((always_inline)) static inline Contrast at(const Foot::Cell& cell,V delta,V ray){
        V t=cell.moved(skew(delta));
        V i(floorF(t.x),floorF(t.y),floorF(t.z));
        V base=cell.base+i;
        V raw=t-i;
        F offset=(raw.x+raw.y+raw.z)*(1.f/6);
        V q=raw-V(offset,offset,offset);
        auto xy=q.x>q.y,xz=q.x>q.z,yz=q.y>q.z;
        V first=sel(xy&xz,V(1,0,0),sel(yz,V(0,1,0),V(0,0,1)));
        V last=sel(xy|xz,sel(yz,V(0,0,1),V(0,1,0)),V(1,0,0));
        constexpr int dx=501125321,dy=1136930381,dz=1720413743;
        constexpr int sum=int(unsigned(dx)+unsigned(dy)+unsigned(dz));
        I h=addi(addi(muli(toI(base.x),dx),ivec(0x6412b95f)),addi(muli(toI(base.y),dy),muli(toI(base.z),dz)));
        I step=select(xy&xz,ivec(dx),select(yz,ivec(dy),ivec(dz)));
        I other=select(xy|xz,select(yz,ivec(dx+dy),ivec(int(unsigned(dx)+dz))),
                             ivec(int(unsigned(dy)+dz)));
        auto a=kernel<lit>(h,q,ray);
        auto b=kernel<lit>(addi(h,step),q-first+V(1.f/6),ray);
        auto c=kernel<lit>(addi(h,other),q+last-V(2.f/3),ray);
        auto d=kernel<lit>(addi(h,ivec(sum)),q-V(.5f),ray);
        constexpr float gain=22.15093335f;
        constexpr float pitch=.435941795f;
        F value=((a.density+b.density)+(c.density+d.density))*gain;
        F derivative=((a.slope+b.slope)+(c.slope+d.slope))*(gain*pitch);
        // Keep the existing unit-amplitude bound. Keep the analytic
        // directional derivative continuous at both shoulders.
        F shoulder=hi(0.f,absF(value)-.9375f)*16.f;
        // A zero shoulder leaves the slope unchanged. Most packets
        // need no normalization on either wind endpoint.
        if(!any(shoulder>0.f))return {value,derivative};
        F reduce=1.f/sqrtF(1.f+sq(shoulder));
        F w=.9375f+.0625f*shoulder*reduce;
        return {sel(shoulder>0,sel(value>0,w,-w),value),derivative*cube(reduce)};
    }
    template<bool lit>
    __attribute__((noinline)) static Contrast profile(const Foot& wind,V q,V sun){
        constexpr float rate=68.42f,pitch=.435941795f;
        // Match both the variance and the slope variance of the previous
        // smoothstep trilinear kernel. For W=max(0,.5-r^2)^3 and independent signed
        // gradient components, E[f^2] = 8*pi*integral(r^4 W^2 dr).
        Foot::Cell cell(skew(q),rate*pitch);
        auto sample=[&](V d){return at<lit>(cell,d,sun);};
        if(wind.first>=1.f||wind.first<=0.f)return sample(wind.first>=1.f?wind.a:wind.b);
        F scale=wind.normalization(rate);
        auto a=sample(wind.a),b=sample(wind.b);
        return {Foot::lerpF(b.density,a.density,wind.first)*scale,
                Foot::lerpF(b.slope,a.slope,wind.first)*scale};
    }
};

struct Medium {
    static constexpr float shell[]={
        .00749f,.00930f,.01065f,.01180f,.0132f,.01495f,.0169f,
        .0190f,.02160f,.02470f,.02775f,.0316f
    };
    static constexpr int cells=int(sizeof(shell)/sizeof(float))-1;
    static_assert(cells==11,"Eclipse atlas requires eleven pressure layers");
    struct Parcel {
        F sigma,light,bounce,coverage,structure,precipitation=0,above=0,below=0,stellar=0;
    };
    float R,tau;
    // Both pressure and shadow knots are keyed in absolute time. Only
    // their local interpolation weights and sample values are floats.
    double seconds;
    V p,light;
    const Eclipse* map=nullptr;
    nimbus::Stack volume=nimbus::Stack(seconds);
    nimbus::Passage passage{seconds};
    float eyeHeight=1.f;
    // The local observer moves in the same world frame as its pressure
    // columns. Only a real translational shutter supplies a displacement.
    Vec exposure{};
    F covered=0;
    static Vec travel(const Camera& c){
        if(c.nearBody==0&&c.tanHalf>.035f){
            const auto v=c.motion();
            if(v.x==0.f&&v.y==0.f&&v.z==0.f)return {};
            // The neighboring surface uses 4.1 ms. The precise eye
            // switches to a space packet at R+1.7 Mm. Fade to the
            // ordinary pressure chart before that handoff and zoom.
            const auto* p=c.nearEye;
            const double r2=p[0]*p[0]+p[1]*p[1]+p[2]*p[2];
            const float h=float(std::clamp((11.7*11.7-r2)/(11.7*11.7-11.2*11.2),0.,1.));
            const float zoom=std::min(1.f,(c.tanHalf-.035f)*(1.f/.065f));
            const float span=4.1e-9f*zoom*zoom*(3.f-2.f*zoom)*h*h*(3.f-2.f*h);
            return {v.x*span,v.y*span,v.z*span};
        }
        return {};
    }
    // The projected system is coherent over a longer steering interval
    // than individual rolls. Both epochs follow the S3 material clock.
    nimbus::Passage system{volume.fresh&&nimbus::hasFronts()?
        nimbus::Passage(nimbus::Passage::synopticTime(seconds),144000.):passage};
    struct Motion {
        V drift;
        V flow;
        F storm,drier;
        const maritime::Field* sea;
        F across=0,edgeLine=1.f,fineLine=1.f;
    };
    inline Motion motion(V n)const{
        auto sea=maritime::Field::current(tau);
        if(sea)return {V(0),V(0),F(0),F(0),sea};
        auto gust=airflow::sample(0,n,seconds);
        V east=V(n.z,F(0),-n.x);
        east=east*(1.f/sqrtF(.0001f+dot(east,east)));
        V north=cross(n,east);
        V wind=east*gust.u+north*gust.v+n*gust.w;
        F r2=dot(n-V(-.83902f,-.178f,-.51415f),n-V(-.83902f,-.178f,-.51415f));
        F storm=smooth(.018f,.001f,r2);
        // The mean drift transports the texture coordinates. Apply
        // the local velocity anomaly as height-dependent shear.
        float t=seconds*.000031f;
        V drift=V(t,.12f*t,-.65f*t);
        return {drift,wind*.000001f,storm,smooth(.53f,.31f,gust.q),sea};
    }
    static inline F positive(F x,F width){
        F radius=hi(.0002f,width);
        F u=hi(0,radius-absF(x));
        return hi(0,x)+u*u*(.25f/radius);
    }
    // The pressure trace and adverse wind vary on cells far larger
    // than a resolved cloud ripple. Interpolate these quantities only.
    // The condensate, fall speed and luminous droplets remain evaluated
    // at each physical sample, with no change made to the pressure knots.
    static inline F shearPhase(F h){
        // Taps match the two cubic velocity transitions in
        // maritime::Field::at. Their sum is monotone, so moving up
        // and moving down recover the same velocity trajectory.
        return smooth(.01032f,.01546f,h)+smooth(.01546f,.02207f,h);
    }
    struct Guide {
        V a,b;
        F macro,meso;
        // The inverse wind map carries the same displaced S3/S4
        // address as the pressure front. Interpolate longitude on
        // the nearest branch, then wrap after completing the trace.
        F longitude,latitude;
        F phase=0;
        static inline F nearby(F x,F y){
            F d=y-x;
            return sel(d<-.5f,y+1.f,sel(d>.5f,y-1.f,y));
        }
        inline Guide blend(const Guide& p,F t)const{
            return {mix(a,p.a,t),mix(b,p.b,t),mix(macro,p.macro,t),mix(meso,p.meso,t),
                    mix(longitude,nearby(longitude,p.longitude),t),mix(latitude,p.latitude,t)};
        }
        // Interpolate the slow front and inverse wind maps through a
        // physical midpoint. The quadratic correction vanishes exactly
        // at both ends, so successive intervals share their edge.
        inline Guide curve(const Guide& mid,const Guide& end,F t)const{
            F gain=4.f*t*(1.f-t);
            auto at=[&](auto x,auto m,auto y){
                return mix(x,y,t)+(m-(x+y)*.5f)*gain;
            };
            return {at(a,mid.a,end.a),at(b,mid.b,end.b),at(macro,mid.macro,end.macro),at(meso,mid.meso,end.meso),
                    at(longitude,nearby(longitude,mid.longitude),nearby(longitude,end.longitude)),
                    at(latitude,mid.latitude,end.latitude)};
        }
        // Geometry coefficients of one world-space pressure interval.
        // Reuse the same longitude branch and both wind histories through
        // all optical knots of this interval.
        inline Guide difference(const Guide& p)const{
            return {p.a-a,p.b-b,p.macro-macro,p.meso-meso,
                nearby(longitude,p.longitude)-longitude,p.latitude-latitude};
        }
        inline Guide curvature(const Guide& mid,const Guide& p)const{
            return {mid.a-(a+p.a)*.5f,mid.b-(b+p.b)*.5f,
                mid.macro-(macro+p.macro)*.5f,mid.meso-(meso+p.meso)*.5f,
                nearby(longitude,mid.longitude)-(longitude+nearby(longitude,p.longitude))*.5f,
                mid.latitude-(latitude+p.latitude)*.5f};
        }
        inline Guide evaluate(const Guide& slope,F t)const{
            return {a+slope.a*t,b+slope.b*t,macro+slope.macro*t,meso+slope.meso*t,
                longitude+slope.longitude*t,latitude+slope.latitude*t};
        }
        template<class M> inline Guide pick(M m,const Guide& p)const{
            return {sel(m,p.a,a),sel(m,p.b,b),sel(m,p.macro,macro),sel(m,p.meso,meso),sel(m,p.longitude,longitude),sel(m,p.latitude,latitude)};
        }
    };
    struct Bands { F macro,meso; };
    static inline F broadFront(F width){return 1.f-.32f*smooth(.031f,.149f,width);}
    static constexpr float fineLimit=.009f;
    static inline F fineFront(F width){return 1.f-.817f*smooth(fineLimit,.063f,width);}
    __attribute__((always_inline)) inline Bands bands(const maritime::Footprint& advection,met::Column::UV uv,
                       V q,V n,F h,F width,F ux)const{
        bool active=advection.valid;
        maritime::Footprint carrier=advection;
        if(volume.fresh&&nimbus::synopticWind()){
            auto flow=nimbus::carrier(uv,seconds);
            V east=V(n.z,0,-n.x)*(1.f/hi(.025f,ux));
            V wind=east*flow.a+cross(n,east)*flow.b;
            if(nimbus::hasFronts()){
                // The solver occupies a 98 km mesh. Backtrace a source region
                // through that circulation, then transport its instability
                // and frontal roll-up together through the two epoch charts.
                auto a=nimbus::fronts(uv,seconds);
                V departure=east*a.a+cross(n,east)*a.b;
                V surface=q+departure*(.93f+.14f*h);
                surface=surface*sqrtF(dot(q,q)/hi(.01f,dot(surface,surface)));
                V axis(.4300017811f,-.793849442f,-.4300017811f);
                auto turn=[&](V v){return axis*(2.f*dot(v,axis))-v;};
                auto chart=passage.trace(turn(wind));
                auto macroChart=system.trace(turn(wind));
                constexpr float broad=1.126f,front=10.33f;
                F base=macroChart.advect(turn(surface)+V(12.f/broad,-5.f/broad,9.f/broad),broad);
                F cold=smooth(.064f,.495f,h);
                F impulse=mix(a.c,a.d,cold)*.334f-.012f;
                // Keep the displacement inside the pressure support proven
                // for both frontal modes. The fine detail follows C0 shear.
                F macro=hi(-1.414f,lo(1.414f,base+impulse*3.31f));
                V u=wind*(1.f/sqrtF(35.f+dot(wind,wind)));
                // Trace the smaller roll in local air. Repeating the
                // whole upstream displacement here accelerates filaments
                // whenever a previously distant pressure gradient changes.
                V v=q+(u*.035f+cross(n,u)*.015f)*base;
                F meso=chart.advect(turn(v),front);
                return {macro*broadFront(width),meso*fineFront(width)};
            }
            // Only pressure-scale texture follows the circulation. The
            // more local tower detail retains its measured C0 paths.
            carrier=passage.trace(wind);
            active=true;
        }
        // The middle band is deformed by the same moving broad eddy.
        F macro=active?carrier.advect(q+V(12.f/7.71f,-5.f/7.71f,9.f/7.71f),7.71f):
                       noise(q*7.71f+V(12,-5,9));
        V w=V(q.z,q.x,q.y)*26.9f+V(macro*.72f,-.82f*macro,macro*.47f);
        F middle=active?carrier.advect(q+V(macro*.72f,-.82f*macro,macro*.47f)*(1/26.9f),26.9f):noise(w);
        F meso=middle*fineFront(width);
        return {macro*broadFront(width),meso};
    }
    inline Guide guide(V pos,F height,F width,const Motion& motion)const{
        const F km=height*1000;
        V n=pos*(1/(R+height));
        F ux=sqrtF(sq(n.x)+sq(n.z));
        auto uv=met::Column::UV{frac(.5f+nimbus::geographicAngle(n.x,n.z)*.15915494309f),
                                sat(.5f+nimbus::geographicAngle<true>(n.y,ux)*.31830988618f)};
        F h=smooth(7.86f,27.5f,km);
        maritime::Footprint advection(motion.sea,uv,height,motion.drift-motion.flow*(h*118.f),motion.drier,false);
        bool active=advection.valid;
        V q=active?pos:pos+motion.drift-motion.flow*(h*118.f);
        auto [macro,meso]=bands(advection,uv,q,n,h,width,ux);
        V offset=V(macro+.21f*meso,-.93f*meso+.13f*macro,.63f*macro-.82f*meso);
        // The first falling-water interval shares its exact position
        // with surface deposition. Introduce the displaced inversion
        // smoothly through the next layers, using the same address for
        // incident light, camera rays and local droplet concentration.
        if(volume.fresh&&nimbus::hasFronts())offset=offset*smooth(.00811f,.01437f,height);
        auto site=nimbus::uv(pos+offset*.026f);
        return {advection.a,advection.b,macro,meso,site.u,site.v,shearPhase(height)};
    }
    template<bool anchored=false,bool extinction=false> Parcel parcel(V pos,F height,F width,F segment,const Motion& motion,const Guide* g=nullptr)const
#ifdef PART_AIR
    {
        // An exhausted lane is held on the pressure shell, with
        // segment length zero. It contributes no scattering or depth.
        const auto exposed=segment>0.f;
        const F km=height*1000;
        // Outside these two smoothstep supports the C0 envelope
        // is exactly zero, even in the deepest convective column.
        if constexpr(!anchored)if(!volume.fresh&&!any((km>7.80f)&(km<31.6f)))return {};
        V n=pos*(1/(R+height));
        F ux=sqrtF(sq(n.x)+sq(n.z));
        auto uv=met::Column::UV{frac(.5f+nimbus::geographicAngle(n.x,n.z)*.15915494309f),
                                sat(.5f+nimbus::geographicAngle<true>(n.y,ux)*.31830988618f)};
        const auto gas=(anchored||volume.fresh)?met::Marine{0,0,0,0}:met::Marine::read(tau,uv,height,true);
        const F liquid=gas.liquid;
        // Only C0 multiplies every optical contribution by liquid.
        // The transported stack has its own condensate and rain.
        if constexpr(!anchored)if(!volume.fresh&&!any(liquid>0.f))return {};
        F h=smooth(7.86f,27.5f,km);
        F polar=smooth(.969f,.999997f,absF(n.y));
        auto advection=[&](){
            if constexpr(anchored)return maritime::Footprint(g->a,g->b,motion.sea->weight);
            else return maritime::Footprint(motion.sea,uv,height,motion.drift-motion.flow*(h*118.f),motion.drier,!volume.fresh);
        }();
        bool active=advection.valid;
        V q=active?pos:pos+motion.drift-motion.flow*(h*118.f);
        nimbus::Tetrad moisture{F(.67f),0,F(.47f),F(.23f)};
        F macro,meso;
        if constexpr(anchored){
            macro=g->macro;meso=g->meso;
            active=true;q=pos;
        }else{
            Bands p=bands(advection,uv,q,n,h,width,ux);
            macro=p.macro;
            meso=p.meso;
        }
        F fold=.72f*macro+.63f*meso;
        // A trilinear hash lies in [-1,1]. Advecting between two
        // boxes and compensating for lost variance can at most multiply
        // it by sqrt(2). Therefore the two unresolved displacements
        // contribute <= sqrt(2)*(.61*.436 + .29*.317) < .507.
        if(anchored||volume.fresh){
            const float shift=(advection.first>0.f&&advection.first<1.f)?.507f:.359f;
            F maximum=.025621f+(.00152f+.00269f*h)*(.58f*fold+shift);
            if(!any(exposed&(height<hi(.025f,maximum))))return {};
        }
        V displaced=V(macro+.21f*meso,-.93f*meso+.13f*macro,.63f*macro-.82f*meso);
        const bool depositing=volume.fresh&&nimbus::hasFronts();
        if(depositing)displaced=displaced*smooth(.00811f,.01437f,height);
        auto lifted=[&](){
            if constexpr(anchored){
                auto raw=met::Column::UV{frac(g->longitude),sat(g->latitude)};
                // Longitude becomes singular near a pole. Ease back
                // to the point direction before reaching the cap.
                F pole=smooth(.952f,.978f,absF(n.y));
                // Interpolation across pressure knots can leak a small
                // upper displacement. Use the actual fall cell at contact.
                if(depositing)pole=hi(pole,smooth(.00885f,.00811f,height));
                if(!any(pole>0))return raw;
                auto exact=nimbus::uv(pos+displaced*.026f);
                return met::Column::UV{
                    sel(pole<1.f,frac(mix(raw.u,Guide::nearby(raw.u,exact.u),pole)),exact.u),
                    sel(pole<1.f,mix(raw.v,exact.v,pole),exact.v)
                };
            }
            return nimbus::uv(pos+displaced*.026f);
        };
        // The displaced stack address is used only by the
        // prognostic volume. C0 already has its original coordinates.
        nimbus::Chart location((anchored||volume.fresh)?lifted():uv);
        bool falling=true;
        nimbus::Stack::Bounds limit{};
        if(anchored||volume.fresh){
            limit=volume.bounds(location);
            // A displaced layer outside [.00798,.02562] has zero mass.
            // Reach includes the maximum contribution of tower and cloud
            // on either side, rounded outwards in both clock regimes.
            const float shift=(advection.first>0.f&&advection.first<1.f)?.507f:.359f;
            F cap=lo(.025621f,limit.cloud)+(.00152f+.00269f*h)*(.58f*fold+shift);
            F floor=.007979f+(.00152f+.00269f*h)*(.58f*fold-shift);
            auto suspended=(limit.cloud>0)&(height<cap)&(height>floor);
            auto water=(height<limit.fallout)&(height<.025f);
            if(!any(exposed&(suspended|water)))return {};
            falling=any(exposed&(height<limit.fallout));
        }
        F deep=smooth(.475f,.904f,liquid+.221f*fold);
        F front=.73f*fold+gas.heat;
        F shear=.127f+.34f*h;
        V y=q+n*((height-.014f)*shear);
        // Each resolved component transfers its unrepresented variance
        // to the positive-part condensation integral, avoiding loss of
        // condensate as a pixel/segment spans many eddies.
        F variance=0;
        F span=smooth(.008f,.041f,width);
        F broad=smooth(.00036f,.00167f,width);
        F diameter=sqrtF(sq(width*mix((.396f),(.319f),span))+sq(mix(.19f,(.319796890f),broad)*segment)+motion.across*(1.f/12.f));
        // A uniform detector box has two transverse extents and a
        // longitudinal segment. The cubic corner basis has integral
        // of its square 26/35 and slope energy 12/5. Its normalized
        // covariance therefore starts at 1 - (21/13)*variance*rate^2.
        const F extent=(2.f*sq(width)+sq(segment))*(1.f/12.f);
        auto attenuation=[&](float rate){
            if(!volume.fresh)return smooth(1.11f,.144f,diameter*rate);
            const F q=extent*sq(rate);
            const F x=(21.f/13.f)*q;
            if(rate>400.f&&!any(x<4.f))return F(0);
            // For equal extents, averaging the product of the
            // three cubic autocovariances gives 1 - x + 9/14 x^2
            // through fourth order. Preserve this small-cell law.
            // Taper the weak tail continuously before skipping
            // a fully unresolved band. Keep its residual variance.
            const F spatial=(1.f/(1.f+x+(5.f/14.f)*sq(x)))*smooth(4.f,1.f,x);
            // Tumbling edges decohere in an exposure. Tower and cloud
            // also move the physical inversion. Do not turn the motion
            // of a whole layer into unresolved local moisture.
            if(rate==429.77f)return spatial*motion.edgeLine;
            if(rate==1171.3f)return spatial*motion.fineLine;
            return spatial;
        };
        F gradient=0;
        auto filter=[&](float rate,float weight){
            F a=attenuation(rate);
            variance=variance+(1-sq(a))*sq(weight);
            return a;
        };
        auto texture=[&](V v,float rate,float weight,F a){
            if(!any(exposed&(a>0)))return F(0);
            if(!extinction&&volume.fresh&&active&&rate<=429.77f){
                auto p=advection.profile(v,rate,light);
                float gain=rate==68.42f?.72f:rate==429.77f?1.54f:1.f;
                gradient=gradient+p.slope*(weight*gain*a);
                return p.density*(weight*a);
            }
            F g=active?advection.advect(v,rate):noise(v*rate);
            return g*(weight*a);
        };
        auto band=[&](V v,float rate,float weight){
            return texture(v,rate,weight,filter(rate,weight));
        };
        // The main thermal rises as one elongated column. Smaller
        // structures use the local sheared offsets and retain their
        // full vertical bandwidth, including in an elevated ice deck.
        V columnAxis=volume.fresh?q+n*((.012f-height)*.68f):y;
        const F towerWeight=filter(68.42f,.436f);
        F tower;
        if(active&&volume.fresh){
            const F strength=towerWeight;
            tower=0.f;
            if(any(strength>0.f)){
                auto q=Thermal::profile<!extinction>(advection,columnAxis,light);
                tower=q.density*(.436f*strength);
                if constexpr(!extinction)gradient=gradient+q.slope*(.436f*.72f*strength);
            }
        }else tower=texture(columnAxis,68.42f,.436f,towerWeight);
        F towerVar=variance;
        V r=(active?y:V(y.z,y.x,y.y))+V(tower,meso*.21f+macro*.13f,-.64f*tower)*.00361f;
        const F cloudWeight=filter(141.41f,.317f);
        F cloud=texture(r,141.41f,.317f,cloudWeight);
        auto finishBands=[&](F& edge,F& detail){
            edge=band((active?r:V(r.y,r.z,r.x))+V(cloud,cloud*.38f,tower)*.00146f,429.77f,.191f);
            detail=band(y,1171.3f,.103f);
            return tower+cloud+edge+detail;
        };
        if(anchored||volume.fresh){
            // Evaluate the meteorological stack at the displaced pressure
            // level. The same change of variables applies to the sunlight
            // ray and the camera ray, including at angular LOD merges.
            F lateral=.58f*fold+.61f*tower+.29f*cloud;
            F level=height-(.00152f+.00269f*h)*lateral;
            if(!any(exposed&(((level<.025621f)&(level>.007979f))|(height<.025f))))return {};
            // The prognostic grid resolves the mean pressure field.
            // Moist eddies shift the inversion height and its horizontal
            // intersection together. Keep the displacement smooth and
            // planet-anchored, including across the polar closure.
            auto weather=volume.sample(location,level);
            auto meteor=falling?volume.sample<true>(location,height):nimbus::Optics{0,0};
            F floor=smooth(.00798f,.00867f,level);
            F roof=smooth(.02562f,.02283f,level);
            const auto body=(weather.density*roof*floor>0);
            const auto rainParcel=(meteor.density>0)&(height<.02499f);
            if(!any(exposed&(body|rainParcel)))return {};
            F x=weather.density;
            F edgeWeight=filter(429.77f,.191f),fineWeight=filter(1171.3f,.103f);
            // Frontal ascent carries the broad lid. Turbulent entrainment
            // remains stronger in warm liquid than in the spreading ice.
            const bool organized=volume.fresh&&nimbus::hasFronts();
            F systemGain=1.f,plumeGain=1.f;
            if(organized){
                F cold=smooth(.0112f,.0176f,level);
                systemGain=1.17f+.108f*cold;
                plumeGain=.61f-.132f*cold;
            }
            constexpr float transport=1.67f;
            // Moment-matched box filter of the unresolved activation.
            // A smooth trilinear interpolation of independent U(-1,1)
            // corners has variance (26/35)^3/3. Include frontal modes
            // in the same variance budget as the smaller convective cells.
            F billowVar=sq(.306f*plumeGain)*(variance+(sq(transport)-1.f)*towerVar);
            F frontVar=sq(.344f*systemGain)*(sq(.72f)*(1.f-sq(broadFront(width)))
                              +sq(.63f)*(1.f-sq(fineFront(width))));
            F sigma2=billowVar+frontVar;
            F excess=(.831f*.409935860f)*sigma2;
            F blur=sqrtF(.000132f+excess);
            F rainPower=meteor.overhead+meteor.density*.00087f;
            F skirt=sqrtF(.00007f+.053f*variance*sq(plumeGain));
            // Bound the two finest advected modes before paying for the
            // 429/km profile. A single trilinear lattice has amplitude
            // <= 1. The variance normalization never exceeds sqrt(2).
            const F moistureCap=nimbus::Horizon::moistureMaximum(location)+.737f*x;
            const F sheetCap=.322f*x+.155f*systemGain*fold;
            const F top=moistureCap+.344f*systemGain*fold;
            const F boost=(transport-1.f)*tower;
            const float normCap=(advection.first>0.f&&advection.first<1.f)?1.415f:1.0001f;
            const F highDetail=(.103f*normCap)*fineWeight;
            const F highEdge=(.191f*normCap)*edgeWeight;
            const F rough=tower+cloud+highEdge+highDetail;
            auto candidate=((top+.306f*plumeGain*(rough+boost)+blur>.546f)|
                           (sheetCap+.318f*plumeGain*rough+skirt>.174f)|(rainPower>.042f))&
                           (x*floor*roof>0);
            if(!any(exposed&(candidate|((meteor.density>0)&(height<.02499f)))))return {};
            F edge=texture((active?r:V(r.y,r.z,r.x))+V(cloud,cloud*.38f,tower)*.00146f,
                           429.77f,.191f,edgeWeight);
            // Value noise is bounded by one and the two-history
            // variance correction by sqrt(2). Include the unresolved
            // band at its positive extreme and allow 0.001 of
            // activation headroom for roundoff. A failed bound leaves
            // core, thin sheet, lifted shaft and rain inactive together.
            F ceilingBillow=tower+cloud+edge+highDetail;
            F upperCore=top+.306f*plumeGain*(ceilingBillow+boost);
            F upperSheet=sheetCap+.318f*plumeGain*ceilingBillow;
            auto possible=((upperCore+blur>.546f)|(upperSheet+skirt>.174f)|(rainPower>.042f))&
                          (x*floor*roof>0);
            if(!any(exposed&(possible|((meteor.density>0)&(height<.02499f)))))return {};
            F detail=texture(y,1171.3f,.103f,fineWeight);
            F billow=tower+cloud+edge+detail;
            // The same displaced weather cell now supplies humidity,
            // cloud mass and rain, including inside the guided march.
            if(nimbus::synopticWind())moisture=nimbus::vapor(0,location,seconds);
            F qsum=moisture.c+moisture.d;
            F column=smooth(.009f,.527f,qsum);
            F updraft=smooth(-.03f,.42f,moisture.b);
            F saturation=.32f*smooth(.643f,.947f,moisture.a)+.68f*column;
            // The prognostic volume sets extinction. Resolved eddies
            // redistribute only a fraction of that mass, including in
            // subsiding air just after the storm has lost its updraft.
            F wet=smooth(.39f,1.02f,moisture.a);
            F front=.344f*systemGain*fold;
            F supportHere=.121f*wet+.176f*column+.737f*x+.147f*updraft;
            // A finite fraction of the wet pressure cell is occupied by
            // entrained air. Transfer that portion to denser active
            // plumes, allowing a connected core to reach a thinner lid.
            // The interval is centred on the activation midpoint with
            // the rms width of the transported bands. Moist ascent and
            // spreading ice reduce dry-air entrainment.
            F pressure=smooth(.0082f,.0112f,height)*(1.f-.35f*smooth(.018f,.024f,height));
            F area=sat((supportHere-.4045f)*(1.f/.482f));
            F loss=.36f*area*(.72f+.28f*pressure)*(1.f-.21f*updraft);
            F density=1.f/(1.f-.77f*loss);
            supportHere=lo(supportHere,.8865f)-.482f*area*loss;
            F stimulation=.306f*plumeGain*(billow+(transport-1.f)*tower);
            F base=supportHere+front+stimulation-.557f;
            F half=blur*(1.f/.197f);
            F center=(base+.01f)*(1.f/.197f);
            F shaftDepth=rainPower;
            F sheet=positive(.322f*x-.175f+.155f*systemGain*fold+.318f*plumeGain*billow,skirt);
            // Cover is zero if the supersaturation interval lies below
            // activation. A dry shaft cannot add optical weight below
            // its activation threshold, nor can a particle above its lid.
            auto core=center+half>0;
            auto suspended=(core|(sheet>0)|(shaftDepth>.042f))&(x*floor*roof>0);
            if(!any(exposed&(suspended|((meteor.density>0)&(height<.02499f)))))return {};
            // Integrate smoothstep and its square analytically.
            F cover1=0,missing=0,thick=0;
            if(any(exposed&core)){
                F low=sat(center-half),high=sat(center+half);
                F above=lo(2.f*half,hi(0.f,center+half-1.f));
                auto first=[](F x){return cube(x)*(1.f-.5f*x);};
                auto second=[](F x){return sq(x)*cube(x)*(1.8f+x*(-2.f+4.f/7.f*x));};
                F inv=.5f/half;
                cover1=sat((first(high)-first(low)+above)*inv);
                F cover2=sat((second(high)-second(low)+above)*inv);
                missing=hi(0,cover2-sq(cover1));
                // Include the second cumulant of path extinction over the
                // finite correlation depth of each partly occupied deck.
                F length=.0026f*(.49f+.51f*smooth(.0013f,.0181f,width)+.24f*smooth(.015f,.074f,width));
                // Two uniform exposure times are separated on average
                // by one third of the shutter. Add that distance in
                // quadrature, limited by the physical deck thickness.
                const F moved=sqrtF(sq(length)+motion.across*(1.f/9.f));
                length=sel(motion.across>0.f,lo(moved,.02562f-.00798f),length);
                F gap=(1949.1f*length)*x*missing;
                thick=cover1/(1.f+gap/hi(.003f,cover1));
            }
            // A thin continuation of the occupied sheet. The unsaturated
            // air between groups has its own molecular and aerosol
            // transport and no longer adds a constant cloudy veil.
            F thin=.019f*sat(1.37f*cover1+1.6f*sheet);
            F filling=thin+1.46f*density*thick+.218f*sheet;
            if(organized){
                F coverage=.12f+.88f*smooth(-.22f,.13f,front+.18f*billow);
                filling=(thin+.218f*sheet)*coverage+1.46f*density*thick;
            }
            // The hydrometeors have a settling time. As a column
            // dries they still fall in an evaporating, partly cloudy
            // shaft. Use the same prognostic precipitation mass for the
            // broad cloud floor and the resolved rain integrand.
            filling=filling+.317f*smooth(.042f,.92f,shaftDepth);
            // A resolved turbulent fluctuation redistributes the condensate
            // inside a wet column. The positive square has unit expectation
            // when the variance of the unresolved terms is included. This
            // keeps the mean optical mass when wide rays lose small eddies.
            // Integrate the lifting level over humidity fluctuations and
            // distorted eddy height. Base and depth are in physical units.
            F riseHeight=.000114f+.00238f*hi(0,1.f-moisture.a);
            F eddy=1.44f*edge+1.79f*detail+.48f*cloud+.31f*tower;
            F eddySpread=sqrtF(.000001f+.136645286f*(sq(1.44f*.191f)*(1.f-sq(edgeWeight))
                        +sq(1.79f*.103f)*(1.f-sq(fineWeight))));
            F depression=1.76f*eddy+.58f*fold;
            F lower=height-.00779f-riseHeight-0.000476000f+0.000934000f*depression;
            F rms=.000194f+.00036f*eddySpread+.00077f*smooth(.00074f,.0026f,diameter);
            F openness=smooth(-1.f,1.f,lower/rms);
            F cap=mix(.037f,1.f,openness);
            F wetMass=x*floor*roof*filling*cap;
            F mixing=0;
            F local=1;
            if(any((x>.022f)&(wetMass>0)&(segment>0))){
                F micro=smooth(1.11f,.144f,diameter*2682.f);
                F curl=0;
                if(any((micro>0)&(x>.022f)&(wetMass>0)&(segment>0))){
                    V v=y+V(edge+.21f*detail,-.76f*edge,.68f*detail+.29f*edge)*.000516f;
                    curl=(active?advection.advect(v,2682.f):noise(v*2682.f))*micro;
                }
                constexpr float scale=1.370000f;
                constexpr float a=.176f*.436f,b=.528f*.317f,c=1.87f*.191f,d=3.63f*.103f,e=.342f;
                F change=scale*(.176f*tower+.528f*cloud+1.87f*edge+3.63f*detail+e*curl);
                constexpr float k=.136645286f*scale*scale;
                F variance=k*(a*a+b*b+c*c+d*d+e*e);
                F represented=k*(sq(a*towerWeight)
                                +sq(b*cloudWeight)
                                +sq(c*edgeWeight)
                                +sq(d*fineWeight)+sq(e*micro));
                F redistribution=1.f+(change*(2.f+change)-represented)/(1.f+variance);
                mixing=smooth(.022f,.47f,x)*(.76f+.24f*updraft);
                local=mix(1.f,redistribution,mixing);
            }
            F amount=wetMass*local;
            // Integrate precipitation in the SAME world-space pressure
            // parcel as the cloud. The transport layer includes rain and
            // snow above the observer, around and below the same ridge.
            // Rain falls through the resolved pressure stack. Lookup
            // the column under the same dislocated front as its cloud.
            // Source coverage is the pressure-supported region, even
            // where the local parcel has already lost its condensate.
            F rainTop=smooth(.02499f,.02259f,height);
            // Even a dry frame may have precipitation above
            // the receiver. The envelope includes both its vertical
            // column and all occupied fallout cells.
            F rain=0,shaft=0,shaftSignal=0;
            if(falling&&any(exposed&(rainTop>0)&((meteor.density>0)|(meteor.overhead>0)))){
                F loading=weather.overhead+meteor.overhead*.172f;
                F support=smooth(.034f,1.377f,loading);
                F occupied=.024f+.976f*support;
                F coreCoverage=smooth(.041f,.624f,positive(
                    .49f*saturation+.155f*column+.138f*updraft+.216f*fold+
                    .271f*billow-.411f,sqrtF(.00019f+.0381f*variance)));
                shaft=occupied*(.57f+.58f*hi(coreCoverage,thick));
                F fibre=hi(.071f,1.f+0.46000000f*(.51f*fold+billow));
                // Thin elongated filaments drifting with the low marine
                // wind. Only their transverse plane varies substantially.
                F resolved=smooth(.0021f,.000076f,diameter);
                F raw=meteor.density*fibre;
                if(any((resolved>0)&(raw>0)&(rainTop>0)&(segment>0))){
                    // A wind-strained curtain advects three nested scales of
                    // drop concentration. Use the same moving coordinates as
                    // the water above. Vertical settling makes the texture
                    // long in the radial direction.
                    V site=q-n*((height-.01012f)*.979f);
                    F large=active?advection.advect(site,531.f):noise(site*531.f);
                    V strand=site+V(large,large*-.62f,large*.271f)*.000318f;
                    F a=smooth(1.11f,.144f,diameter*1821.f);
                    F b=smooth(1.11f,.144f,diameter*4910.f);
                    F smaller=0,fine=0;
                    if(any(exposed&(a>0)))smaller=active?advection.advect(strand,1821.f):noise(strand*1821.f);
                    if(any(exposed&(b>0)))fine=active?advection.advect(strand,4910.f):noise(strand*4910.f);
                    F signal=.91f*large*resolved+.675f*smaller*a+.48f*fine*b;
                    F variation=.136645286f*(sq(.91f*resolved)+sq(.675f*a)+sq(.48f*b));
                    constexpr float scale=1.3600000f;
                    F gate=(1.f+scale*signal);
                    F mist=sq(gate)/(1.f+sq(scale)*variation);
                    raw=raw*mix(1.f,mist,.972f);
                    shaftSignal=signal*smooth(0.f,61.f,raw);
                }
                // Expected slant transmission in a porous shower. A short
                // correlation length caps extinction only in dense shafts.
                rain=0.36400000f*rainTop*shaft*(raw/(1+raw*.000335f));
            }
            F sigma=2670.f*amount+rain;
            if constexpr(extinction)return {sigma};
            if(!any(exposed&(sigma>0)))return {};
            F cover=smooth(.016f,.718f,amount);
            // The incident flux is sampled by a scattering particle,
            // not by an arbitrary void. Condition the optical depth
            // over the near portion of that path on a cloud crossing.
            F rise=1.46f*density*(cover1-thick);
            F mass=hi(.003f,filling+rise);
            F shift=(1.46f*1.46f)*sq(density)*missing/mass;
            F conditional=filling+rise*.372f+.421f*shift;
            F projected=weather.overhead*roof*(.076f+1.321f*conditional);
            projected=projected+0.051300f*meteor.overhead*rainTop*shaft;
            // A marginally activated parcel has a shorter path through
            // the bank. Include the unresolved spread when estimating
            // that chord and its directional change towards the star.
            // Use the derivative of the same advected lattice, with
            // bounded response. No extra sample or differencing step.
            F flank=sat(1.f-sq((center-.50f)*1.45f)-.54f*sq(half));
            F facing=gradient/sqrtF(.27f+sq(gradient));
            projected=projected*((1.f-.408f*flank)*(1.f+.57f*facing));
            F depthResponse=1.f+.42f*facing;
            F stellar=projected*1.1f;
            F visibility=nimbus::Stack::direct(stellar,dot(n,light));
            F diffuse=(.047f+.246f*(1.f-visibility))/(1.f+.21f*projected);
            // Transport depths measured from both boundaries. Only the
            // near part of the column sees the particular eddy at this
            // height. The layer boundaries remain in pressure coordinates.
            F total=volume.base(location);
            F depth=weather.overhead*roof;
            F over=.76f+2.18f*smooth(.036f,5.67f,total);
            // The broad eddies lift, condense and entrain neighboring air.
            // Approximate their anisotropic transport as a correlated
            // perturbation of the unresolved vertical pressure integral.
            F load=edge+.89f*detail+.22f*cloud+.13f*tower;
            F shell=1.f-.78f*smooth(.0109f,.024f,height);
            F lowTurbulence=1.f-smooth(.0112f,.0153f,height);
            load=load+lowTurbulence*(.346f*shaftSignal+.997f*detail+.611f*edge)*1.0000000f;
            F delta=shell*load*2.0600000f;
            F rate=.077f+.923f*sq(1.f+delta*1.0000000f);
            const F reference=over;
            over=over*rate;
            F upward=over*depth*depthResponse+.136f*meteor.overhead*rainTop;
            F below=over*hi(0,total-depth);
            F cavity=wetMass*hi(-.792f,local-1.f)*0.5800000f;
            upward=upward+cavity*lo(7.7f,.39f*upward);
            below=below+cavity*lo(6.7f,.39f*below);
            F mixDepth=upward;
            // Each unresolved high-frequency eddy influences the pressure
            // needed to shade the illuminated droplet. Average the transition
            // into diffuse light in optical depth. Keep the pressure, cloud
            // motion, exposure and resolved foreground ray unchanged.
            if(any((width*1171.3f>.25f)&(upward>0.f)&(upward<9.f))){
                F edgeLoss=1.f-sq(edgeWeight),detailLoss=1.f-sq(fineWeight);
                // Start on the finest transported scale at four samples per
                // cell and finish at two. The 1-D projected variance carries
                // half the unresolved power of the two transverse axes.
                F share=smooth(.25f,.5f,width*1171.3f);
                F angularVariance=(.5f*.136645286f)*sq(2.06f*shell)*
                    (sq(.191f*(1.f+.611f*lowTurbulence))*edgeLoss+
                     sq(.103f*(.89f+.997f*lowTurbulence))*detailLoss);
                // The square response has a mean offset and an analytic
                // derivative about the represented loading. The existing
                // smoothstep has a beta(2,2) slope with variance 4.39²/20.
                F path=reference*depth*depthResponse*(1.f+.39f*cavity);
                F mean=upward+(.923f*path)*angularVariance;
                F betaWidth=1.f+(20.f/(4.39f*4.39f))*sq(1.846f*path*(1.f+delta))*angularVariance;
                F broad=2.925f+(mean-2.925f)/sqrtF(betaWidth);
                F use=share*smooth(.15f,.93f,mean)*smooth(9.f,4.7f,upward);
                mixDepth=mix(upward,hi(0.f,broad),use);
            }
            return {sigma,visibility,diffuse,cover,billow,rain/hi(.00001f,sigma),mixDepth,below,stellar};
        }
        F edge,detail;
        F billow=finishBands(edge,detail);
        // A turbulent marine boundary layer, mid-level convection and a
        // sheared high ice deck. Deep convective cells bridge their
        // separating dry intervals, isolated decks need not overlap.
        F z=km-(1+2*h)*(1.252f*front+1.23f*tower+.637f*cloud);
        F floor=smooth(7.80f,9.018f,km);
        F cap=smooth(31.6f,27.37f,km);
        F shelf=smooth(8.13f,9.34f,z)*smooth(12.37f,10.28f,z);
        F alto=smooth(11.04f,13.36f,z)*smooth(18.86f,15.383f,z);
        F cirrus=smooth(16.46f,19.01f,z)*smooth(27.1f,21.25f,z);
        F column=hi(shelf,hi(alto,.736f*cirrus));
        F envelope=(.032f+1.06f*column)*floor*cap;
        envelope=mix(envelope,floor*cap,deep);
        F dryness=.094f*advection.drier;
        F core=liquid-0.50504000f-dryness;
        F base=core+0.46702000f*front+billow;
        F mean=positive(core,.483f);
        F fog=positive(base+(-0.262980551f)*variance*broad,sqrtF(.0003f+mix(.411f,(0.616908073f),broad)*variance));
        F factor=lo(5.731f,fog/hi(.044f,mean));
        F amount=liquid*mix(factor,1.f,0.07022000f+.179f*deep);
        const V axis=n-V(-.83902f,-.178f,-.51415f);
        const F storm=active?smooth(.018f,.001f,dot(axis,axis)):motion.storm;
        if(any(storm>0)){
            V direction=n-V(-.83902f,-.178f,-.51415f);
            F r2=dot(direction,direction);
            F radius=sqrtF(r2);
            F eye=1-smooth(.036f,.074f,radius+.0074f*meso-.019f*h);
            F ring=bell((radius-.091f)/.026f);
            amount=amount*(1+storm*(.62f*ring-.97f*eye));
        }
        F unresolved=variance*broad;
        F dose=hi(.43f,1.f+unresolved*((0.536989748f)+deep*(-0.500000000f)+front*(1.018509630f)));
        F sigma=420.28000000f*amount*envelope*mix(1.f,(0.891448259f),span)/dose;
        if constexpr(extinction)return {sigma};
        F cover=smooth(.026f,.714f,amount*envelope);
        F keyVisibility=gas.light,skyLight=gas.indirect;
        if(met::accelerated()){
            const auto s=atmosphere::sea;
            met::reproject(atmosphere::fields[0],s,tau,uv.u*s.w,uv.v*(s.h-1),height,
                           dot(n,light),keyVisibility,skyLight);
        }
        F light=mix(keyVisibility,.37f+.62f*h,polar*.74f);
        F bounce=mix(skyLight,.142f,.81f*polar);
        return {sigma,light,bounce,cover,billow};
    }
#else
    ;
#endif
    struct Lamps {V companion;F whitePower,orangePower,phase,secondary;unsigned worlds=~0u;};
    inline Lamps incident(V d) const{
        const F mu=hi(-1,lo(1,dot(d,light)));
        // The transfer is stored at this pressure sample's time.
        // Query both stellar discs at the same instant, independently
        // of the camera that first requested the sample.
        const bool movingStars=ephemeris::enabled();
        const auto stars=ephemeris::at(0,seconds);
        const V companion=movingStars?lightVector(stars.amber):sunlight();
        const F whitePower=float(stars.mainFlux),orangePower=float(stars.amberFlux);
        const F amber=hi(-1,lo(1,dot(d,companion)));
        auto hg=[](F mu,float g){
            F x=1.f+g*g-2.f*g*mu;
            return (1.f-g*g)/(x*sqrtF(x));
        };
        F phase=.72f*hg(mu,.689f)+.28f*hg(mu,-.27f);
        F secondary=.72f*hg(amber,.689f)+.28f*hg(amber,-.27f);
        return {companion,whitePower,orangePower,phase,secondary};
    }
    // The local molecular mean excludes reflected light from other
    // worlds. Keep their geometry independent of the pilot and trace
    // illumination at each pressure date, including during a time ramp.
    struct Return {
        using D=ephemeris::Vector;
        using Ring=ringshine::Table;
        static constexpr int sectors=1;
        struct Planet {V center,key,rim,white,orange;float radius;unsigned blockers;};
        struct Arc {V center,flux;float spread;};
        Planet body[4];
        // An entire pressure segment can be outside an emitter's support.
        // Store the scalar product threshold in the emitter's own world
        // basis. Under the radial normal this numerator is affine in
        // distance, so only the two actual chord ends need be tested.
        float plane[4+sectors];

        // Gamma is the centre-of-planet phase cosine. From anywhere in
        // the pressure shell its change is bounded by the maximum change
        // in direction of the incoming ray, 10.1/(distance-10.1).
        static double shiftLimit(double gamma,double distance,double r){
            const double excursion=10.1/(distance-10.1)+.0001;
            const double lo=std::max(-1.00001,gamma-excursion);
            const double hi=std::min(1.00001,gamma+excursion);
            const int count=1+int((hi-lo)*128.);
            double result=0;
            for(int i=0;i<count;++i){
                const double a=lo+(hi-lo)*i/count;
                const double b=lo+(hi-lo)*(i+1)/count;
                const double x=a*b<=0.?0.:std::min(a*a,b*b),y=std::max(a*a,b*b);
                // Lower interval bound of phase(). Take each negative
                // finite-radius coefficient at the largest angular radius.
                const double P=.31817198+.5*a+x*(.16322851-.00369787*y+.02229738*x*x);
                const double L=std::min(0.,-.18770976+.37512466*a+x*(.55540037+.01285315*x));
                const double S=std::min(0.,-.10063686-.10126147*b+x*(.72083602-.69832279*y));
                const double limit=std::max(.01299,P+r*(L+r*S)-.00001);
                result=std::max(result,.18751*std::max(.00002,1.00001+b)*std::sqrt(1.0001-x)/limit);
            }
            return result;
        }
        static inline float gate(double distance,double radius,bool annulus,double gamma=0.){
            if(distance<=10.1)return -1.e20f;
            const double angular=radius/(distance-10.1);
            if(!annulus&&angular>=.25)return -1.e20f;
            const double displacement=annulus?0.:shiftLimit(gamma,distance,angular)*radius;
            const double width=(annulus?1.51:.674)*angular;
            const double reach=(distance+10.1+displacement)*(.090+width);
            const double margin=9.85-displacement-reach;
            return float(margin*(margin<0.?10.06:9.94));
        }
        template<class M> inline unsigned candidates(V a,V b,M active)const{
            unsigned list=0;
            auto visible=[&](V axis,int k){
                return any(active&(hi(dot(a,axis),dot(b,axis))>plane[k]));
            };
            for(unsigned k=0;k<4;k++)if(visible(body[k].center,k))list|=1u<<k;
            for(int j=0;j<arcs;j++)if(visible(ring[j].center,4+j))list|=16u<<j;
            return list;
        }

        Arc ring[sectors];
        V pole;float opening=1;
        static constexpr int radial=24;
        static constexpr double inner=18.94,outer=34.98,delta=(outer-inner)/radial;
        static const std::array<Ring::Annulus,radial>& layers(){
            static const auto bands=[](){
                std::array<Ring::Annulus,radial>b;
                for(int i=0;i<radial;i++)b[i]=Ring::annulus(inner+(i+.5)*delta,delta);
                return b;
            }();
            return bands;
        }
        // Return the luminous area left on the visible oblate projection
        // after the giant's own ring has intercepted incoming or
        // outgoing light. Keep finite penumbra support at either edge.
        static double illuminated(D place,D key,D axis,double radius){
            D view=place.unit()*(-1.);
            D x=axis.cross(view);
            if(x.dot(x)<1.e-10)return 1.;
            x=x.unit();
            D y=view.cross(x);
            const double disk=radius/place.length();
            auto absorption=[&](double slope){
                double loss=0.;
                for(auto& q:layers())loss+=q.area*(1.-std::exp(-q.tau/std::max(.0001,std::abs(slope))));
                return loss/radial;
            };
            const double first=absorption(key.dot(axis)),second=absorption(view.dot(axis));
            auto available=[&](D p,D v,double loss){
                double phi=v.dot(axis),height=p.dot(axis);
                if(phi*height>=0)return 1.;
                double t=-height/phi;
                if(t>54.)return 1.;
                D q=p+v*t;
                double r=q.length();
                double mask=Ring::edge((r-inner+2.)*.25)*Ring::edge((outer+2.-r)*.25);
                return 1.-loss*mask;
            };
            struct Ray{double x,y,r2,z;};
            constexpr int samples=96;
            static const auto points=[](){
                std::array<Ray,samples>b;
                for(int i=0;i<samples;i++){
                    double a=i*2.39996322972865332,t=(i+.5)/samples;
                    b[i]={std::sqrt(t)*std::cos(a),std::sqrt(t)*std::sin(a),t,std::sqrt(1.-t)};
                }
                return b;
            }();
            double total=0.,open=0.;
            for(auto& q:points){
                double c=std::sqrt(std::max(0.,1.-disk*disk*q.r2));
                D n=view*(q.z*c+disk*q.r2)+(x*q.x+y*q.y)*(c-disk*q.z);
                double incidence=n.dot(key);
                if(incidence<=0.)continue;
                D p=n*radius;
                double a=available(p,key,first),b=available(p,view-n*disk,second);
                total+=incidence;open+=incidence*a*b;
            }
            return total>1.e-7?open/total:1.;
        }
        double epoch=0;
        bool valid=false;
        int arcs=0;
        static V vector(D q){return V(float(q.x),float(q.y),float(q.z));}
        static V primary(double flux){return V(1,.944f,.843f)*float(flux);}
        static V amber(double flux){return V(1.33f,.863f,.527f)*float(.112*flux);}
        IN_AIR void prepare(double date)
#ifdef PART_AIR
        {
            constexpr double pi=ephemeris::tau*.5;
            constexpr float radius[5]={10.00779f,16.09f,1.4276832f,14.00772f,11.00741f};
            const auto eye=ephemeris::positionSolar(0,date);
            const auto suns=ephemeris::starsSolar(date);
            D place[5]{};
            for(int i=1;i<=4;i++)place[i]=eye.local.inverse(ephemeris::positionSolar(i,date).center-eye.center)*1.e-6;
            const D a=eye.local.inverse(suns.a-eye.center)*1.e-6;
            const D b=eye.local.inverse(suns.b-eye.center)*1.e-6;
            const D axis=eye.local.inverse(ephemeris::positionSolar(1,date).local.forward(ephemeris::giant.unit()));
            pole=vector(axis);
            for(int i=1;i<=4;i++){
                auto sun=ephemeris::atSolar(i,date);
                auto& q=body[i-1];
                q.radius=radius[i];q.center=vector(place[i]);q.blockers=0;
                for(int j=1;j<=4;j++)if(j!=i){
                    double range=place[j].length(),target=place[i].length();
                    if(range>target+20.1)continue;
                    double angle=(place[j].unit()-place[i].unit()).length();
                    double reach=(10.04+radius[j])/range+(10.04+radius[i])/target;
                    if(angle<1.09*reach)q.blockers|=1u<<(j-1);
                }
                D key=(a-place[i]).unit(),rim=(b-place[i]).unit();
                q.key=vector(key);q.rim=vector(rim);
                plane[i-1]=gate(place[i].length(),radius[i],false,-place[i].unit().dot(key));
                // Area occulted on the reflecting world's projected disc.
                auto lit=[&](D incoming){
                    double amount=1.;
                    for(int j=0;j<=4;j++)if(j!=i){
                        D offset=place[j]-place[i];
                        double f=offset.dot(incoming);
                        if(f<=0.)continue;
                        D shadow=offset-incoming*f;
                        double overlap=radius[i]+radius[j];
                        if(shadow.dot(shadow)<overlap*overlap)
                            amount*=ephemeris::uncovered(radius[i],radius[j],shadow.length());
                    }
                    if(i==1)amount*=illuminated(place[1],incoming,axis,radius[1]);
                    return amount;
                };
                V base=i==1?V(.623f,.462f,.289f):i==2?V(.148f,.126f,.106f):
                       i==3?V(.237f,.103f,.061f):V(.53f,.662f,.725f);
                constexpr float albedo[5]={.30f,.51f,.11f,.21f,.56f};
                float luminance=.2126f*base.x.v[0]+.7152f*base.y.v[0]+.0722f*base.z.v[0];
                V scale=base*((2.f/3.f)*radius[i]*radius[i]*albedo[i]/luminance);
                q.white=scale*primary(sun.mainFlux*lit(key));
                q.orange=scale*amber(sun.amberFlux*lit(rim));
                if(i!=1)continue;
                // Integrate the native annular slab over the full ring,
                // retaining angular spread and the giant's own shadow.
                const D x=eye.local.inverse(ephemeris::positionSolar(1,date).local.forward(
                                  ephemeris::giant.cross(D{1,0,0}).unit()));
                const D y=axis.cross(x);
                const double mu=key.dot(axis),ma=rim.dot(axis),h=-place[i].dot(axis);
                opening=float(std::max(.00001,std::abs(h)));
                constexpr int sub=32;
                struct Sum {double a=0,b=0,w=0,r2=0;D center{};};
                Sum weights[sectors]{};
                D offset[sectors*sub];
                for(int j=0;j<sectors*sub;j++){
                    double az=2*pi*(j+.5)/(sectors*sub);
                    offset[j]=x*std::cos(az)+y*std::sin(az);
                }
                const auto& bands=layers();
                for(int k=0;k<radial;k++){
                    double r=18.94+(k+.5)*delta;
                    auto band=bands[k];
                    if(!(band.area>0.&&band.tau>0.))continue;
                    Ring::Slab l1{},l2{};
                    l1.prepare(band,std::max(1.e-6,std::abs(mu)));
                    l2.prepare(band,std::max(1.e-6,std::abs(ma)));
                    for(int j=0;j<sectors*sub;j++){
                        D dx=offset[j]*r,v=place[1]+dx;
                        double length=v.length();
                        double eta=std::max(1.e-5,std::abs(h)/length);
                        auto visible=[&](D incoming){
                            double f=-dx.dot(incoming);
                            if(f<=0.)return 1.;
                            double d=std::sqrt(std::max(0.,r*r-f*f));
                            return Ring::edge(.5+(d-radius[1])/(delta+r*pi/(sectors*sub)));
                        };
                        double w=visible(v*(-1./length))*2.*r*delta*eta/(sectors*sub*length*length);
                        double s=w*l1.flux(eta,h*mu>0.)*visible(key)*sun.mainFlux;
                        double t=w*l2.flux(eta,h*ma>0.)*visible(rim)*sun.amberFlux;
                        auto& hit=weights[j/sub];
                        double total=.948*s+.105*t;
                        hit.a+=s;hit.b+=t;hit.w+=total;
                        hit.center=hit.center+dx*total;
                        hit.r2+=r*r*total;
                    }
                }
                arcs=0;
                for(auto& hit:weights)if(hit.w>1.e-15){
                    D centre=hit.center*(1./hit.w);
                    double variance=std::max(.0,hit.r2/hit.w-centre.dot(centre));
                    D offset=place[1]+centre;
                    plane[4+arcs]=gate(offset.length(),std::sqrt(.5*variance),true);
                    ring[arcs++]={vector(offset),(primary(hit.a)+amber(hit.b))*float(offset.dot(offset)),float(std::sqrt(.5*variance))};
                }
            }
            epoch=date;valid=true;
        }
#else
        ;
#endif
        static const Return& get(double raw){
            double date=ephemeris::solarTime(raw);
            // A pressure ray can alternate a common direct date with
            // many angular dates. Cache insertion must not follow the
            // last *read* or every alternate date overwrites the same slot.
            static thread_local struct History {Return table[64];unsigned last=0,next=0;} history;
            auto& cache=history.table;
            auto i=history.last;
            if(cache[i].valid&&cache[i].epoch==date)return cache[i];
            for(unsigned k=1;k<64;k++){
                unsigned j=(i+k)&63;
                if(cache[j].valid&&cache[j].epoch==date)return cache[history.last=j];
            }
            history.last=history.next++&63u;
            auto& result=cache[history.last];result.prepare(date);return result;
        }
        // Lambert sphere phase integral at finite range. Coefficients
        // fit the exact azimuthal integral at 72 Gauss ordinates for
        // every radius/distance in [0,.24]. RMS error under .00030.
        static inline F phase(F mu,F radius){
            F x=mu*mu;
            F plane=.31817198f+.5f*mu+x*(.16322851f+x*(-.00369787f+x*.02229738f));
            F linear=-.18770976f+.37512466f*mu+x*(.55540037f+.01285315f*x);
            F square=-.10063686f-.10126147f*mu+x*(.72083602f-.69832279f*x);
            return hi(0.f,plane+radius*(linear+radius*square));
        }
        static inline F hg(F mu,F g){
            F x=hi(.01f,1.f+g*g-2.f*g*mu);
            return (1.f-g*g)/(x*sqrtF(x));
        }
        // For clear upward illumination, evaluate transmission of a
        // physical pencil directly from the spherical path integral.
        // Parameterize attenuation in reciprocal slant, with a small
        // offset near grazing. Fit three Chebyshev points in that
        // coordinate and enforce unit power at zero reciprocal length.
        struct Spectrum {
            using Solar=radiometry::GasPath;
            static constexpr int bins=192;
            static constexpr double offset=.03125,minimum=.23;
            float a[3][3][bins+1];
            Spectrum(){
                constexpr auto air=Solar::mixture(0);
                constexpr double low=1./(1.+offset), high=1./(minimum+offset);
                constexpr double mid=.5*(low+high), width=.4330127018922193*(high-low);
                constexpr double x[]={mid-width,mid,mid+width};
                for(int k=0;k<=bins;++k){
                    double t=double(k)/bins,h=air.cap*t*t;
                    double c[3][3]{};
                    for(int j=0;j<3;j++){
                        const auto transmission=Solar::integrate(air,h,1./x[j]-offset);
                        const double b=x[(j+1)%3],d=x[(j+2)%3];
                        const double s=1./(x[j]*(x[j]-b)*(x[j]-d));
                        for(int i=0;i<3;i++){
                            const double weight=s*(transmission[i]-1.);
                            c[0][i]+=b*d*weight;
                            c[1][i]-=(b+d)*weight;
                            c[2][i]+=weight;
                        }
                    }
                    for(int j=0;j<3;j++)for(int i=0;i<3;i++)a[j][i][k]=float(c[j][i]);
                }
            }
        };
        struct Pencil {
            V a,b,c;
            explicit Pencil(F z){
                static const Spectrum table;
                constexpr int bins=Spectrum::bins;
                constexpr auto cap=Spectrum::Solar::mixture(0).cap;
                F index=sqrtF(sat(z*float(1./cap)))*float(bins);
                F k=lo(float(bins-1),floorF(index));
                F t=index-k;
                I u=toI(k);
#if defined(__AVX512F__)
                int start=std::clamp(int(k.v[0])-7,0,bins-15);
                I cell=addi(u,ivec(-start));
                if(!_mm512_cmpgt_epu32_mask(cell,ivec(14))){
                    auto tap=[&](const float* raw){
                        __m512 curve=_mm512_loadu_ps(raw+start);
                        return mix(F(_mm512_permutexvar_ps(cell,curve)),F(_mm512_permutexvar_ps(addi(cell,ivec(1)),curve)),t);
                    };
                    auto fetch=[&](int j){return V(tap(table.a[j][0]),tap(table.a[j][1]),tap(table.a[j][2]));};
                    a=fetch(0);b=fetch(1);c=fetch(2);
                    return;
                }
#endif
                auto tap=[&](const float* row){
#if defined(__AVX512F__)
                    return mix(F(_mm512_i32gather_ps(u,row,4)),F(_mm512_i32gather_ps(u,row+1,4)),t);
#else
                    return mix(F(_mm256_i32gather_ps(row,u,4)),F(_mm256_i32gather_ps(row+1,u,4)),t);
#endif
                };
                auto fetch=[&](int j){return V(tap(table.a[j][0]),tap(table.a[j][1]),tap(table.a[j][2]));};
                a=fetch(0);b=fetch(1);c=fetch(2);
            }
            inline V above(F mu)const{
                F x=1.f/(lo(1.f,hi(.23f,mu))+float(Spectrum::offset));
                return V(1)+(a+(b+c*x)*x)*x;
            }
            inline V average(F mu,F width,F& first)const{
                // q = 1/(v+w cos psi). The arcsine means of q, q²,
                // q³ follow by differentiating 1/sqrt(v²-w²). Their
                // first moments are evaluated without subtracting two
                // nearly equal numbers when seen edge-on.
                F w2=sq(width),v=hi(width+.23f,mu)+float(Spectrum::offset);
                F root=sqrtF(sq(v)-w2),u=1.f/root,u3=u*sq(u),u5=u3*sq(u);
                first=-w2*(a.y*(u/(v+root))+b.y*u3+c.y*(1.5f*v*u5));
                return V(1)+a*u+b*(v*u3)+c*((sq(v)+.5f*w2)*u5);
            }
        };
        // Every incident direction at this parcel has the same height,
        // horizon dip and fraction between two molecular table rows.
        // On the inner shell GasPath's primary interpolation is exact
        // using these data alone. Preserve the exterior solver.
        struct Row {
            using Solar=radiometry::GasPath;
            static constexpr int nx=Solar::nx,ny=Solar::ny;
            const Solar& clear;
            F dip,extent,slotY,inY;
            bool outside;
            Row(const Solar& gas,F z,F cut):clear(gas),dip(cut){
                outside=any(z>float(clear.p.cap));
                extent=1+float(Solar::step)/(1+float(Solar::disk)+dip);
                F y=sqrtF(sat(z*float(1/clear.p.cap)))*(ny-1);
                slotY=lo(ny-2,floorF(y));
                inY=y-slotY;
            }
            static inline V unpack(I v){
                return V(toF(v&ivec(1023)),toF(shr(v,10)&ivec(1023)),toF(shr(v,20)));
            }
            __attribute__((noinline)) V light(F z,F mu)const{
                if(outside)return clear.light(z,mu);
                F d=hi(0.f,mu+dip+float(Solar::disk));
                if(!any(d>0.f))return V(0);
                F x=lo(nx-1,d/(d+float(Solar::step))*(nx-1)*extent);
                F u=lo(nx-2,floorF(x));
                F fx=x-u;
                auto finish=[&](V a,V b){
                    V q=mix(a,b,inY)*(1.f/1023);
                    return q*q;
                };
                F slot=u+nx*slotY;
                if(all(absF(slot-slot.v[0])<.5f)){
                    const auto* cells=clear.decoded[0]+int(slot.v[0]);
                    auto node=[&](int j){return V(cells[j].start)+V(cells[j].delta)*fx;};
                    return finish(node(0),node(nx));
                }
                I idx=toI(slot);
                auto at=[&](int k){return unpack(met::word(clear.ray[0]+k,idx));};
                return finish(mix(at(0),at(1),fx),mix(at(nx),at(nx+1),fx));
            }
        };
        __attribute__((noinline)) void apply(V p,V d,V n,F z,F depth,V& thin,V& deep,unsigned worlds=~0u)const{
            const auto& table=radiometry::solar<0>();
            // A skip is valid only when every evaluated direction is
            // outside the actual molecular solar table. Use the same
            // parcel horizon as GasPath and the shifted photocentre.
            constexpr float r=float(radiometry::GasPath::mixture(0).radius);
            const F dip=sqrtF(z*(2.f*r+z))/(r+z);
            const Row page(table,z,dip);
            const Pencil column(z);
            auto ray=[&](F mu){
                return page.light(z,mu);
            };
            auto dark=[&](F mu,F width){
                F upper=mu+1.5f*width;
                return !any(upper+dip+float(radiometry::GasPath::disk)>0.f);
            };
            const F dotDN=dot(d,n);
            auto scatter=[&](V aim,F mu,V flux,F width,V direct,F first,bool broad) __attribute__((always_inline)) {
                F upward=mu,view=dot(d,aim);
                if(broad){
                    F delta=first/hi(1.e-6f,direct.y);
                    upward=mu+delta;
                    view=view+(dotDN-mu*view)*delta/hi(.10f,1.f-mu*mu);
                }
                upward=hi(-1.f,lo(1.f,upward));
                view=hi(-1.f,lo(1.f,view));
                F g=hi(.75f,1.f-sq(width));
                F P=.72f*hg(view,.689f*g)+.28f*hg(view,-.27f*g);
                V incident=flux*direct;
                thin=thin+incident*(.25f*P*nimbus::Stack::direct(depth,upward));
                deep=deep+incident*hi(0.f,upward);
            };
            auto beam=[&](V aim,F mu,V flux,F width,bool annulus) __attribute__((always_inline)) {
                F w=width*sqrtF(hi(0.f,1.f-mu*mu));
                V direct;
                F first;
                bool broad=annulus;
                if(annulus){
                    // The elevation projected by a circular ring has
                    // arcsine density. Integrate its inclined semiwidth.
                    F tilt=dot(n,pole)-mu*dot(aim,pole);
                    F u=width*sqrtF(hi(0.f,2.f*(1.f-sq(mu)-sq(tilt))));
                    F a=.9510565163f*u,b=.5877852523f*u;
                    // On upward arcs the cubic pencil law has an exact
                    // azimuthal integral. Join the original finite table
                    // before either the refracted limb or zenith clamp.
                    F weight=0.f,angular=0.f;
                    V mean(0.f);
                    weight=smooth(.23f,.32f,mu-u)*smooth(1.f,.985f,mu+u);
                    weight=sel(z>float(Spectrum::Solar::mixture(0).cap),F(0),weight);
                    if(any(weight>0)){
                        mean=column.average(mu,u,angular);
                        if(!any(weight<1.f))return scatter(aim,mu,flux,width,mean,angular,true);
                    }
                    V mid=ray(mu);
                    V hiA=ray(mu+a),hiB=ray(mu+b);
                    V loA=ray(mu-a),loB=ray(mu-b);
                    direct=(mid+hiA+hiB+loA+loB)*.2f;
                    first=((hiA.y-loA.y)*a+(hiB.y-loB.y)*b)*.2f;
                    direct=sel(weight<1.f,mix(direct,mean,weight),mean);
                    first=sel(weight<1.f,mix(first,angular,weight),angular);
                }else{
                    F weight=0.f;
                    V straight(0);
                    weight=smooth(.32f,.38f,mu);
                    weight=sel(z>float(Spectrum::Solar::mixture(0).cap),F(0),weight);
                    if(any(weight>0)){
                        straight=column.above(mu);
                        if(!any(weight<1.f))return scatter(aim,mu,flux,width,straight,0,false);
                    }
                    direct=ray(mu);first=0;
                    if(any((mu<.32f)&(w>.005f))){
                        broad=true;
                        F spread=1.41421356f*w;
                        V a=ray(mu-spread),b=ray(mu+spread);
                        F blend=smooth(.32f,.16f,mu)*smooth(.005f,.015f,w);
                        direct=mix(direct,(a+b+direct*2.f)*.25f,blend);
                        first=(b.y-a.y)*spread*(.25f*blend);
                    }
                    direct=sel(weight<1.f,mix(direct,straight,weight),straight);
                }
                scatter(aim,mu,flux,width,direct,first,broad);
            };
            for(unsigned candidates=worlds&15u;candidates;candidates&=candidates-1){
                const auto& q=body[__builtin_ctz(candidates)];
                V site=q.center-p;
                F k=1.f/len(site);
                V aim=site*k;
                F radius=q.radius*k;
                const V centre=aim;
                F key=-dot(aim,q.key),phaseMain=phase(key,radius);
                V source=q.white*phaseMain+q.orange*phase(-dot(aim,q.rim),radius);
                // To first order, the photocentre is displaced toward
                // the key star by three sixteenths of the radius times
                // (1+cos(alpha))/phase in the transverse plane.
                F shift=.1875f*radius*(1.f+key)/hi(.013f,phaseMain);
                aim=norm(aim+(q.key+aim*key)*shift);
                F mu=dot(aim,n),width=.4472136f*radius;
                if(dark(mu,width))continue;
                F area=1.f;
                for(unsigned bits=q.blockers;bits;bits&=bits-1){
                    auto& other=body[__builtin_ctz(bits)];
                    V offset=other.center-p;
                    F j=1.f/len(offset),size=other.radius*j;
                    F separation=len(centre-offset*j);
                    F fraction=sq(sat(size/radius))*ease(sat((size+radius-separation)/(2.f*lo(size,radius))));
                    area=area*sel(j>k,1.f-fraction,F(1));
                }
                beam(aim,mu,source*(sq(k)*area),width,false);
            }
            for(int i=0;i<arcs;i++){
                if(!(worlds&(16u<<i)))continue;
                const auto& q=ring[i];
                V site=q.center-p;
                F k=1.f/len(site);
                V aim=site*k;
                F mu=dot(aim,n),width=q.spread*k;
                if(dark(mu,width))continue;
                F face=lo(4.f,absF(dot(site,pole))/opening);
                beam(aim,mu,q.flux*(sq(k)*face),width,true);
            }
        }
    };

    // A pressure sample is measured against the incident stellar normal.
    // The molecular solver stores pi times mean diffuse radiance and the
    // two projected hemispheric irradiances, without either direct disc.
    struct CloudSky {V mean,down,beam;};
    static inline V firstOrder(V J,V vertical,V tangent,F radial,F horizon){
        // The first moment of the cloud phase is the mixture-weighted
        // mean cosine. Bound its norm per wavelength, keeping the average
        // intact even at a wholly dark horizontal or grazing direction.
        constexpr float g=.72f*.689f-.28f*.27f;
        auto angular=[&](F j,F v,F t){
            v=v*(.75f*g);t=t*(3.f*g);
            F amplitude=sqrtF(v*v+t*t);
            F factor=j/hi(hi(j,amplitude),1.e-14f);
            return hi(0.f,j+factor*(v*radial+t*horizon));
        };
        return V(angular(J.x,vertical.x,tangent.x),angular(J.y,vertical.y,tangent.y),angular(J.z,vertical.z,tangent.z));
    }
    static inline CloudSky skyAt(F h,F mu,V sun,V n,V d,V power,V beam,V ground){
        const radiometry::Coefficients energy(0);
        const auto f=energy.read(h,mu,V(.122f,.168f,.114f),ground);
        V mean=f.mean;
        const F u=(dot(sun,d)-mu*dot(n,d))/sqrtF(hi(1.e-6f,1.f-sq(mu)));
        mean=firstOrder(mean,f.sky-f.ground,f.tangent,dot(n,d),u);
        return {mean*power,(f.sky+beam*hi(0.f,mu))*power,beam*power};
    }
    __attribute__((noinline)) V twilight(const Lamps& lamp,V d,V n,F h,const Parcel& v,F mu,F red)const{
        const auto& [companion,whitePower,orangePower,phase,secondary,support]=lamp;
        const auto& gas=radiometry::solar<0>();
        F z=hi(0.f,h-.00779f);
        // The entire packet can be outside the support of both the
        // stellar discs and the tabulated diffuse sky. angle() saturates
        // at zero below -.25, and .0335 samples at most rows 11 and 12.
        // Include all four moments (signed tangent has a bias of 512).
        // Keep planetary illumination and the cloud interior independent.
        static_assert([]{
            using namespace radiometry::data;
            static_assert(nx==49 && ny==25);
            for(int c=0;c<4;c++)for(int row=0;row<=12;row++)
                if(p0::light[(c*ny+row)*nx]!=(c==3?0x20080200u:0u))return false;
            return true;
        }());
        static_assert(radiometry::GasPath::mixture(0).radius>=10. &&
                      radiometry::GasPath::mixture(0).cap>=.134 &&
                      radiometry::GasPath::disk<=.006);
        V thin(0),downFlux(0);
        if(!all((mu<-.251f)&(red<-.251f)&(z<.0335f))){
            const auto stars=gas.both(z,mu,red),ground=gas.both(0.f,mu,red);
            const auto a=skyAt(z,mu,light,n,d,V(1.f,.944f,.843f)*whitePower,stars.key,ground.key);
            const auto b=skyAt(z,red,companion,n,d,V(1.33f,.863f,.527f)*(.112f*orangePower),stars.rim,ground.rim);
            // Keep the angular phase of both discs. A fourth of a unit-mean
            // phase converts a normal beam to pi times outgoing radiance.
            F visible=volume.fresh?nimbus::Stack::direct(v.stellar,red):v.light;
            V direct=a.beam*(phase*(.25f*v.light))+b.beam*(secondary*(.25f*visible));
            thin=a.mean+b.mean+direct;
            downFlux=a.down+b.down;
        }
        if(lamp.worlds&&ephemeris::travelling())Return::get(seconds).apply(n*(R+h),d,n,z,v.stellar,thin,downFlux,lamp.worlds);
        if(!volume.fresh)return thin;
        F rain=sat(v.precipitation);
        F elevation=dot(d,n);
        F curtain=.1f+.9f*(.227f+.827f*smooth(-.04f,.93f,elevation));
        V veil=mix(V(1.f),V(.812f,.968f,1.187f)*curtain,rain);
        // A deep deck exchanges the incident flux across its upper and
        // lower faces. Only the projected direct component travels down
        // in addition to the hemispheric sky irradiance.
        const F net=.84f/(1.f+.1008f*v.below);
        const F down=1.f/(1.f+.12f*v.above*net);
        const F moment=down*(1.f-.5f*net*(1.f-1.28f*elevation));
        V interior=downFlux*moment;
        return mix(thin,interior,smooth(.73f,5.12f,v.above))*veil;
    }
    inline V sourceAt(const Lamps& lamp,V d,V n,F height,const Parcel& v)const{
        if(auto* path=radiometry::AtmosphereTransit::get(seconds)){
            const auto pass=path->at(n*(R+height));
            Lamps local=lamp;
            F key=radiometry::AtmosphereTransit::white(pass.key);
            F rim=radiometry::AtmosphereTransit::red(pass.rim);
            local.whitePower=key*lamp.whitePower;
            local.orangePower=rim*lamp.orangePower;
            return fromStars(local,d,n,height,v,sat((key+.112f*rim)*(1.f/1.112f)));
        }
        return fromStars(lamp,d,n,height,v,1.f);
    }
    inline V fromStars(const Lamps& lamp,V d,V n,F height,const Parcel& v,F visible)const{
        if(ephemeris::enabled()){
            const F mu=dot(n,light),red=dot(n,lamp.companion);
            F day=smooth(0.f,.2588190451f,lo(mu,red))*smooth(.0f,.35f,visible);
            if(any(day<1.f)){
                V low=twilight(lamp,d,n,height,v,mu,red);
                if(!any(day>0.f))return low;
                V fill=sourceBright(lamp,d,n,height,v);
                return sel(day<1.f,sel(day>0.f,mix(low,fill,day),low),fill);
            }
        }
        return sourceBright(lamp,d,n,height,v);
    }

    inline V sourceBright(const Lamps& lamp,V d,V n,F height,const Parcel& v)const{
        const V& companion=lamp.companion;const F& whitePower=lamp.whitePower;const F& orangePower=lamp.orangePower;const F& phase=lamp.phase;const F& secondary=lamp.secondary;
        F solar=dot(n,light),amberSun=dot(n,companion);
        // Illumination follows the two incident stellar discs at
        // the pressure-sample time. Both paths use the same
        // spectral transmission as the molecular sky, including
        // eclipses and the curved horizon at the actual parcel.
        const F sky=smooth(-.159f,.102f,solar)*whitePower
                  +.112f*smooth(-.157f,.102f,amberSun)*orangePower;
        auto mixed=[&](){
            V mixed=Slab::diffuse(v.above,v.below,dot(d,n),solar,amberSun,whitePower,orangePower,sky);
            // More strongly forward-peaked raindrops intercept
            // a narrower solid angle of the diffusing cloud deck.
            F falling=sat(v.precipitation);
            F horizontal=dot(d,n);
            F curtain=.227f+.827f*smooth(-.04f,.93f,horizontal);
            curtain=mix(1.f,curtain,0.9000000f);
            mixed=mixed*mix(V(1.f),V(.812f,.968f,1.187f)*hi(.103f,curtain),falling);
            return mixed;
        };
        bool warm=volume.fresh&&any(v.above>5.119999f);
        V inside(0);
        if(warm){
            inside=mixed();
            if(!any(v.above<5.12f))return inside;
        }
        const auto& gas=radiometry::solar<0>();
        const F clearHeight=height-.00779f;
        const auto disks=gas.both(clearHeight,solar,amberSun);
        const V keyRay=disks.key*V(1,.944f,.843f)*whitePower;
        const V rimRay=disks.rim*V(1.33f,.863f,.527f)*(.112f*orangePower);
        F visibility=v.light;
        F soft=sqrtF(visibility);
        F cold=smooth(.0081f,.024f,height);
        F diffuse=v.bounce*(.79f+.37f*cold);
        F exposed=sqrtF(sat(.061f+.939f*solar));
        F silver=.837f*visibility;
        // The angular mean of P is unity. The conditional phase
        // narrows toward the direct beam and relaxes to isotropic
        // diffuse light for paths in a cloud's interior.
        F forward=.25f*phase;
        F rim=.25f*secondary;
        F first=silver*(.31f+forward);
        F second=.59f*soft*(.47f+.82f*exposed);
        F exposedRim=sqrtF(sat(.061f+.939f*amberSun));
        // Both discs illuminate the same local column at different
        // zenith angles. Carry its normal optical thickness, then use
        // each disc's own slant path, including during mutual eclipses.
        F amber=volume.fresh?nimbus::Stack::direct(v.stellar,amberSun):visibility;
        F other=.837f*amber*(.31f+rim)+.59f*sqrtF(amber)*(.47f+.82f*exposedRim);
        V keyScatter=keyRay*(first+second);
        V rimScatter=rimRay*other;
        V fill=V(.519f,.72f,1.18f)*(.118f*(.36f+.57f*soft)+.039f*cold);
        fill=fill+V(.533f,.688f,.828f)*diffuse;
        V illumination=V(.00053f,.00172f,.00458f)+(fill*sky+keyScatter+rimScatter)*.839f;
        if(volume.fresh){
            const V shower=V(.421f,.611f,1.171f)*((.015f+.052f*soft+.073f*diffuse)*sky);
            const V glint=keyRay*(visibility*(.186f+.127f*phase))+rimRay*(amber*(.186f+.127f*secondary));
            V rainLight=illumination*.43f+glint+shower;
            illumination=mix(illumination,rainLight,v.precipitation);
            F t=smooth(.73f,5.12f,v.above);
            if(any(t>0.f)){
                V interior=warm?inside:mixed();
                return sel(t<1.f,mix(illumination,interior,t),interior);
            }

        }
        return illumination;
    }
    // A stellar disc contributes direct light even after the visible
    // diffuse radiance has converged. The extinction-only pass follows
    // the same pressure knots and skips evaluation of the light field.
    // A circular cone of width w crossing the pressure surface
    // displaces its centre by w / mu along that surface. Use the
    // finite spherical chord near the tangent instead of a divergent
    // tangent plane. Resolve projected widths spanning the mid-scale eddies.
    inline F split(F width,F mu)const{
        const F projected=width/sqrtF(hi(1.e-9f,sq(mu)+width*(2.f/R)));
        return smooth(0.011f,0.013f,projected);
    }
#if defined(__AVX512F__)
    // One stellar epoch and direction pair serve a whole column.
    // Store up to sixteen live source samples in pressure order, with
    // the original lane mask and optical weight of each contribution.
    // This is private to the march. It holds no earlier-frame state.
    struct PendingSource {
        static constexpr int limit=5;
        int groups=0,used=0;
        unsigned active[limit];
        F weights[limit];
        I slot{};
        V normal;
        F height;
        Parcel vapor;
        static inline I lanes(){return _mm512_setr_epi32(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15);}
        static inline F merge(F x,F y,I path){return _mm512_permutex2var_ps(x.v,path,y.v);}
        static inline V merge(V x,V y,I path){return {merge(x.x,y.x,path),merge(x.y,y.y,path),merge(x.z,y.z,path)};}
        static inline F perm(F x,I p){return _mm512_permutexvar_ps(p,x.v);}
        static inline V perm(V x,I p){return {perm(x.x,p),perm(x.y,p),perm(x.z,p)};}
        // A ray may contribute more than once. Restore its original
        // direction and phase at each sample and add in visit order.
        __attribute__((noinline)) void distribute(const Medium& air,const Lamps& lamp,V d,V& source){
            Lamps sun=lamp;
            sun.phase=perm(lamp.phase,slot);
            sun.secondary=perm(lamp.secondary,slot);
            const V lampValue=air.sourceAt(sun,perm(d,slot),normal,height,vapor);
            int k=0;
            for(int i=0;i<groups;++i){
                const I p=_mm512_maskz_expand_epi32(active[i],_mm512_add_epi32(lanes(),_mm512_set1_epi32(k)));
                source=source+perm(lampValue,p)*weights[i];
                k+=__builtin_popcount(active[i]);
            }
            groups=used=0;
        }
        inline void flush(const Medium& air,const Lamps& lamp,V d,V& source){
            if(groups==1){
                source=source+air.sourceAt(lamp,d,normal,height,vapor)*weights[0];
                groups=used=0;
            }else if(groups)distribute(air,lamp,d,source);
        }
        inline void offer(const Medium& air,const Lamps& lamp,V d,V n,F h,const Parcel& v,
                          F scatter,V& source,int cap){
            unsigned bits=unsigned(scatter>0);
            int count=__builtin_popcount(bits);
            if(groups&&used+count>16&&count>cap)flush(air,lamp,d,source);
            if(groups){
                const I first=groups==1?_mm512_maskz_compress_epi32(active[0],lanes()):lanes();
                const I cut=_mm512_maskz_compress_epi32(bits,lanes());
                const __mmask16 next=__mmask16(0xffffu<<used);
                const I path=_mm512_mask_expand_epi32(first,next,_mm512_add_epi32(cut,_mm512_set1_epi32(16)));
                slot=_mm512_mask_expand_epi32(groups==1?first:slot,next,cut);
                auto copy=[&](auto field){return merge(vapor.*field,v.*field,path);};
                vapor=Parcel{copy(&Parcel::sigma),copy(&Parcel::light),copy(&Parcel::bounce),
                    copy(&Parcel::coverage),copy(&Parcel::structure),copy(&Parcel::precipitation),
                    copy(&Parcel::above),copy(&Parcel::below),copy(&Parcel::stellar)};
                normal=merge(normal,n,path);
                height=merge(height,h,path);
                // A partially fitting observation is split only between
                // distinct rays. Every live ray contributes at most once.
                const unsigned extra=used+count>16?
                    _mm512_mask_cmpge_epi32_mask(bits,_mm512_maskz_expand_epi32(bits,lanes()),_mm512_set1_epi32(16-used)):0;
                active[groups]=bits^extra;
                weights[groups]=extra?mask(scatter,bits^extra):scatter;
                ++groups;
                used+=count;
                if(used>=14||groups==limit)distribute(air,lamp,d,source);
                if(!extra)return;
                scatter=mask(scatter,extra);
                bits=extra;
                count=__builtin_popcount(bits);
            }
            if(count<=cap){
                groups=1;used=count;
                active[0]=bits;
                weights[0]=scatter;
                normal=n;height=h;vapor=v;
            }else source=source+air.sourceAt(lamp,d,n,h,v)*scatter;
        }
    };
#endif


    // Clipped pressure lines are convex. The radius is at most that of
    // either endpoint. Limit the proof to nearby coordinates for which
    // the forward error of p+d*s fits well inside the physical margins.
    __attribute__((noinline)) bool darkness(V d,F begin,F end,Lamps& lamp)const{
        if(!ephemeris::enabled()||R<9.9999f||R>10.0001f)return false;
        const auto active=end>begin;
        if(any(active&((end>64.f)|(begin<0.f)|(end-begin>1.f))))return false;
        const V a=p+d*begin,b=p+d*end;
        // Avoid even the horizon query in a sunlit column. Declining a
        // proof always leaves all physical illuminants enabled, including
        // during partial solar eclipses.
        if(!any(active&(lo(lo(dot(a,light),dot(b,light)),lo(dot(a,lamp.companion),dot(b,lamp.companion)))<2.61f)))return false;
        const F first=dot(a,a),last=dot(b,b);
        // A unit chord of length at most one drops at most .251 in
        // squared radius relative to its endpoint interpolation. Even at
        // the tangent, the entire active interval lies in [99.34,100.80].
        if(any(active&((hi(first,last)>100.80f)|(lo(first,last)<99.6f)
                       |(absF(dot(d,d)-1.f)>.0001f))))return false;
        if(std::abs(eyeHeight)<.36f){
            // Radial::height blends a camera-relative quadratic near
            // the surface. Verify this second representation too, even
            // if an auxiliary observer supplied a detached eye height.
            if(any(active&(end>24.f)))return false;
            const F pivot=-dot(p,d);
            const Radial ray(R,eyeHeight,pivot);
            auto residual=[&](F s,F length){
                return absF(Radial::add(s,s-2.f*pivot,ray.offset)-(length-R*R));
            };
            if(any(active&(hi(residual(begin,first),residual(end,last))>.005f)))return false;
        }
        if(ephemeris::travelling())
            lamp.worlds=Return::get(seconds).candidates(a,b,active);
        else lamp.worlds=0;
        if(lamp.worlds)return false;
        constexpr float limit=-.252f*10.06f;
        return !any(active&(hi(hi(dot(a,light),dot(b,light)),hi(dot(a,lamp.companion),dot(b,lamp.companion)))>limit));
    }
    template<bool direct=false,bool separate=false,bool terminal=false,bool focus=false>
    void column(V d,F begin,F end,F pixel,V& radiance,F& background,F& range,Flux* record=nullptr,
            F cutoff=.00012f,F pairedWeight=0.f,F pupilNormal=1.f,int interval=0,F aperture=F(0))const
#ifdef PART_AIR
    {
        static_assert(!focus||(!direct&&!separate&&!terminal));
        if(!any(end>begin)){
            if(record)for(int j=0;j<=cells;j++)record[j]=Flux{V(0),F(1),F(0)};
            return;
        }
        const F pivot=-dot(p,d);
        const Radial ray(R,eyeHeight,pivot);
        const V at=p+d*pivot;
        const F r2=dot(at,at);
        const auto outbound=(begin+end>2*pivot);
        auto root=[&](F h){return ray.root(h,r2);};
        auto source=norm(at+d*sel(outbound,root(.016f),-root(.016f)));
        auto flow=motion(source);
        if constexpr(!direct){
            // Translating the eye parallel to a ray leaves the long
            // pressure line fixed. Subtract that component before
            // assigning unresolved variance to the suspended field.
            const V shift=V(exposure);
            const V transverse=shift-d*dot(d,shift);
            if(volume.fresh&&(exposure.x||exposure.y||exposure.z)){
                flow.across=hi(0.f,dot(transverse,transverse)-covered);
                // Regress the exposed detail on its center value. For
                // a cubic corner, normalized covariance starts at
                // 1 - (21/13) var(u) and its line integral is 35/26.
                // Match both limits in units of one eddy wavelength.
                auto across=[&](float rate){
                    const F x=(21.f/(13.f*12.f))*(flow.across*sq(rate));
                    constexpr float c=(26.f*26.f*12.f*13.f)/(35.f*35.f*21.f);
                    return sqrtF((1.f+x)/(1.f+3.f*x+c*sq(x)));
                };
                flow.edgeLine=across(429.77f);
                flow.fineLine=across(1171.3f);
            }
        }
        auto lamp=incident(d);
        const bool night=!direct&&darkness(d,begin,end,lamp);
        // A terminal aperture clip carries the pressure layer selected by
        // the receiver. Its upper interface is also the end of every
        // predecessor's support. Verify the actual chord against that
        // interface before skipping any empty slabs.
        int firstCell=0;
        if constexpr(terminal){
            if(!record&&interval>0&&interval<=cells&&!any((end>begin)&outbound))
                firstCell=cells-interval;
        }
        F firstLevel=sel(outbound,F(shell[firstCell]),F(shell[cells-firstCell]));
        F rise=root(firstLevel);
        F prev=ray.site(firstLevel,rise,outbound);
        if(firstCell&&any((end>begin)&(prev>begin))){
            firstCell=0;
            firstLevel=sel(outbound,F(shell[0]),F(shell[cells]));
            rise=root(firstLevel);
            prev=ray.site(firstLevel,rise,outbound);
        }
        F remaining=1,moment=0;
        V sourceLight(0);
        // A ray entering the first cloud shell should not inherit the
        // fractional phase of a knot hundreds of km behind the eye.
        // Parameterize the path by monotonically increasing optical reach.
        const F gate=hi(0,ray.enter(F(shell[cells]),root(F(shell[cells]))));
        // Preserve the onset and near-field refinement in step space.
        // Narrow stellar images resolve fine extinction along one chord.
        // Fade the added samples as the aperture spans multiple chords.
        F divisions=1.f,revert=1.f;
        if constexpr(direct){
            divisions=1.f+0.5000f*smooth(.00144f,.00036f,pixel*hi(0.f,pivot));
            revert=1.f/divisions;
        }
        // The narrow rain shafts below the marine inversion have
        // wavelengths down to about 200 m. In a thick shaft put extra
        // pressure samples in the first few kilometres of the path.
        // Parameterize the refinement by the nominal slant depth of
        // the local fallout, fading continuously at the inversion.
        F extraSteps=2.93000000f*smooth(0.000322000f,.000026f,gate*pixel);
        F onset=.000485f;
        if(volume.fresh){
            F altitude=ray.weight>0?F(eyeHeight):len(p)-R;
            if(any(altitude<.013f)){
                nimbus::Chart site(nimbus::uv(p));
                auto wet=volume.sample<true>(site,altitude);
                F local=smooth(.013f,.0095f,altitude)*smooth(.12f,.83f,wet.density*(.364f*.0056f));
                extraSteps=extraSteps+local*48.f;
                onset=mix(onset,F(.0056f),local);
            }
        }
        const bool projected=volume.fresh&&flow.sea;
        Guide endpoint{};
        F boundary=0,previousSpread=0;
        bool valid=false;
#if defined(__AVX512F__)
        PendingSource pending;
        const int combine=direct||record?0:10;
#endif
        for(int j=firstCell;j<cells;j++){
            // The analytic crossing and the material-level test can
            // straddle a floating-point boundary. Continue into the
            // next layer whenever its true chord has nonzero support.
            if constexpr(terminal)
                if(!record&&j>firstCell&&!any((end>begin)&(end>prev)))break;
            if(record){
#if defined(__AVX512F__)
                if constexpr(!direct)pending.flush(*this,lamp,d,sourceLight);
#endif
                int k=cells-j;
                record[k]=Flux{sourceLight,remaining,moment};
                if constexpr(separate){
                    if(k==4||k==7){
                        sourceLight=V(0);
                        remaining=1.f;
                        moment=0.f;
                    }
                }
            }
            F z=sel(outbound,F(shell[j+1]),F(shell[cells-1-j]));
            F prior=rise;
            rise=root(z);
            F next=ray.site(z,rise,outbound);
            F entry=prev;
            F a=hi(begin,entry),b=lo(end,next);
            prev=next;
            // The interval belongs to one fixed pressure layer on one
            // side of the tangent. Number knots outwards, even when the
            // pilot looks down. Segment order follows the eye, sample
            // positions and density are the same in both directions.
            F run=hi(0,b-a);
            auto maskBin=(run>0)&(remaining>cutoff);
            if(!any(maskBin))continue;
            F lowHeight=sel(outbound,F(shell[j]),F(shell[cells-1-j]));
            if(volume.fresh&&flow.sea&&R>=9.f&&any(lowHeight>.016f)){
                F limit=nimbus::Horizon::maximum(p+d*((a+b)*.5f),run);
                if(!any(maskBin&(lowHeight<limit)))continue;
            }
            F origin=sel(outbound,prior,rise),roof=sel(outbound,rise,prior);
            F length=roof-origin;
            F incidence=(roof+origin)*(.5f/R);
            F axis=mix(0.001020000f,0.000470000f,smooth(.043f,.35f,incidence));
            F ends=a+b;
            if constexpr(focus)ends=mix(ends,entry+next,aperture);
            F stride=hi(length*(1.f/174),axis+pixel*ends*(.5f*mix(.32f,(0.413360417f),smooth(.00025f,.0009f,pixel*ends*.5f))));
            F spread=1;
            if(projected){
                // Incidence is the height derivative along this pressure
                // chord. A tangent-plane secant without curvature has a
                // singularity at the limb. Here the detector subtends a
                // cone of radius r and the finite chord gives mu^2+2r/R.
                // Keep the eye's direction, each measured receiver and
                // all eleven pressure surfaces. Assign the unresolved
                // transverse variance to the existing condensation model.
                const F baseStride=stride;
                const F mu=hi(.004f,incidence);
                const F diameter=pixel*ends;
                const F active=smooth(.00232f,.00475f,.5f*diameter)*smooth(.865f,.43f,mu);
                const F area=active*hi(0.f,1.f/(sq(mu)+diameter/R)-1.f);
                // Transfer starts as the pixel reaches the 429.77/Mm
                // edge cell. Keep a narrower cone around the resolved
                // updrafts, with a bound on unresolved tangent support.
                constexpr float cap=1.65f,step=.045f;
                spread=lo(cap,sqrtF(1.f+.21f*area));
                stride=stride*lo(cap,sqrtF(1.f+step*area));
                if(!direct){
                    // Resolve oblique columns along the radial image
                    // derivative. The independent azimuthal component
                    // is still filtered over the detector footprint.
                    const F slant=sqrtF(sq(incidence)+diameter*(1.f/R));
                    const F cone=diameter*.5f;
                    const F take=smooth(.241f,.103f,slant)*smooth(.00058f,.00125f,cone);
                    const F visible=split(cone,incidence);
                    const F weight=take*mix(0.74f,1.f,visible);
                    const F wide=smooth(.00181f,.00592f,cone);
                    // The single-ray sample includes both components.
                    // The pair already carries radial variance, so retain
                    // just the residual transverse support in each ray.
                    spread=mix(spread,F(.625f),weight);
                    F refined=weight;
                    if(any(pairedWeight>weight)){
                        // Project the box-filter variance onto the ray.
                        // A resolved radial pair already samples this
                        // component. Let it replace at most half the
                        // additional longitudinal filtering.
                        const F width=cone*pupilNormal;
                        const F axial=width*sqrtF(hi(0.f,1.f-sq(incidence))/
                                                  hi(1.e-7f,sq(incidence)+width*(2.f/R)));
                        const F sigma=(.28867513459f*axial)/baseStride;
                        refined=weight+hi(0.f,pairedWeight-weight)*.5f*smooth(.90f,3.8f,sigma);
                    }
                    stride=mix(stride,baseStride*mix(3.3f,2.18f,wide),refined);
                }
            }
            // A shallow ray can spend hundreds of kilometres in the
            // shell. Anchor its sampling phase to the actual pressure
            // crossing as the cone widens. Keep the existing step cap.
            F anchorWeight=0;
            const bool tangent=projected&&!direct
                            &&any(maskBin&(incidence<.16f)&(gate*pixel>.00022f));
            if(tangent){
                anchorWeight=smooth(.00022f,.00044f,gate*pixel)*smooth(.16f,.08f,incidence);
                stride=hi(length*(1.f/174),stride*(1.f-.10f*anchorWeight));
            }
            auto coordinate=[&](F s){
                F range=hi(0,s-gate);
                return (range/stride+range*extraSteps/(onset+range))*divisions;
            };
            auto distance=[&](F i){
                if constexpr(direct)i=i*revert;
                F b=onset+stride*(extraSteps-i);
                return gate+.5f*(sqrtF(sq(b)+4.f*onset*stride*i)-b);
            };
            F startIndex=coordinate(a);
            const F phase=anchorWeight*startIndex;
            F lower=phase+floorF(startIndex-phase);
            F first;
            F advance=0.f;
            bool mixed=false;
            if constexpr(focus){
                // Conserve the complete chord even at an integer knot count.
                // A knot approaching a boundary has zero optical length there.
                // The old whole-path phase tends smoothly to the shell origin.
                mixed=!all(aperture>0.f);
                startIndex=startIndex*(1.f-aperture);
                lower=sel(aperture>0.f,floorF(startIndex),lower);
                const F extent=hi(0.f,next-entry);
                const F regular=extent/stride;
                // The orbit detector can have a wider angle with the
                // same projected footprint. Retain the complete axial
                // resolution. Compensate for the fractional first knot.
                const F cone=gate*pixel;
                F fraction=smooth(.0012f,.00232f,cone);
                if(any(pixel>.00031f)){
                    F middle=smooth(.00053f,.00118f,cone);
                    fraction=mix(fraction,1.f+(fraction-1.f)*middle,smooth(.00031f,.00059f,pixel));
                }
                const F bias=F(.5f)+.25f*fraction;
                const F units=mix(regular,hi(1.f,regular+bias),aperture);
                const F limit=startIndex+units;
                const F n=floorF(limit);
                first=hi(lower,n-sel(limit>n,F(0.f),F(1.f)));
                if(mixed)first=sel(aperture>0.f,first,phase+floorF(coordinate(b)-phase));
                advance=extent/hi(.000001f,units);
                spread=spread*(1.f+.14f*aperture);
            }else first=phase+floorF(coordinate(b)-phase);
            Guide g0{},mid{},g1{},delta{},bend{};
            constexpr int span=6;
            // Optical steps grow with cone width. At orbital range
            // a single guide can otherwise cross several frontal
            // cells. Return to the direct solution as the trace
            // grows from 24 to 31 percent of a 26.9 / Mm cell.
            F support=projected&&!direct?lo(length,stride*span)*26.9f:stride*(span*26.9f);
            F weight=smooth(0.31f,0.24f,support);
            // In projected pressure transport the linear and quadratic
            // trajectories already blend across the short-chord range.
            // Applying another length taper there samples a third,
            // independent pressure front at every integration point.
            // Keep the bound on guide spacing and all optical knots.
            if(!projected||direct)
                weight=weight*(smooth(.0045f,.0051f,length)*smooth(4.f,4.5f,length/stride));
            // In a short interval, interpolate the slow pressure front
            // by distance and the shear by layer. A longer interval
            // keeps the midpoint sample or the raw pressure solution.
            F linear=projected?smooth(direct?.0051f:0.0063f,direct?.0043f:0.0055f,length):F(0);
            if constexpr(focus)linear=hi(linear,aperture);
            const F weightHere=hi(linear,weight);
            bool anchor=flow.sea&&volume.fresh&&any(maskBin&(weightHere>0));
            const bool pressureRoof=anchor&&!any(maskBin&((weightHere<1.f)|(lowHeight<.0168f)));
            F roofBound=1.f;
            F left=0,right=0,inverse=0;
            auto sampleAt=[&](F at){
                V q=p+d*at;
                return guide(q,ray.height(q,at),pixel*at*spread,flow);
            };
            // Refresh all lanes together at the same march index. Map
            // the continuous index back to each ray's own distance and
            // cap the guide at the pressure boundary. A foreground depth
            // cuts the optical integral only. Each droplet keeps its own
            // position, segment length, extinction and scattering.
            int renew=0;
            // Adjacent physical pressure knots share the same edge,
            // including fractional row starts at the horizon. Keep
            // the independent focus intervals and their own clipping.
            F edge=(!focus||mixed)?distance(lower):F(0);
            if(tangent)edge=sel(anchorWeight>0.f,a,edge);
            // At most 174 regular and 51 near-surface knots,
            // plus both fractional ends.
            for(int m=0;m<(174+54)*(direct?2:1);m++){
                F index=lower+F(m);
                auto live=maskBin&(index>lower-.5f)&(index<first+.5f)&(remaining>cutoff);
                if(!any(live))break;
                // Both interval ends must lie on the same side of the
                // tangent. A clipped antipodal ray whose second interval
                // is empty can have a > pivot > b. Averaging those two
                // sides places the sample at the planet's centre. Keep
                // every exhausted lane at its own shell exit with zero
                // optical path, including lanes still marched by peers.
                // Number both ends from the same origin. Adjacent
                // intervals must share one representable endpoint
                // even when the first sample has a fractional index.
                F loEdge=edge;
                if(!focus||mixed){
                    edge=distance(lower+F(m+1));
                    if(tangent)edge=sel((anchorWeight>0.f)&(index>first-.5f),b,edge);
                }
                F hiEdge=edge;
                if constexpr(focus){
                    F start=entry+advance*(index-startIndex);
                    F finish=sel(index>first-.5f,next,entry+advance*((index+1.f)-startIndex));
                    loEdge=sel(aperture>0.f,start,loEdge);
                    hiEdge=sel(aperture>0.f,finish,hiEdge);
                    live=live&(sel(aperture>0.f,loEdge,a)<b);
                    if(!any(live))break;
                }
                F du=sel(live,hi(a,loEdge),next);
                F dv=sel(live,lo(b,hiEdge),next);
                if constexpr(focus)dv=hi(du,dv);
                F ds=hi(0,dv-du);
                F s=.5f*(du+dv);
                V pos=p+d*s;
                F height=ray.height(pos,s);
                V n=pos*(1/(R+height));
                F width=pixel*s*spread;
                Parcel v;
                if(anchor){
                    if(m==renew){
                        renew+=span;
                        left=m?right:sel(maskBin,a,next);
                        // Centre the join on the fractional entry index.
                        // Rounding the entry would jump a full interval
                        // when the eye passed through a sampling knot.
                        F join;
                        if constexpr(focus){
                            join=entry+advance*(float(renew)-.5f);
                            if(mixed)join=sel(aperture>0.f,join,distance(startIndex+float(renew)-.5f));
                        }else join=distance(startIndex+float(renew)-.5f);
                        right=sel(maskBin,lo(next,join),next);
                        // A pressure boundary belongs to both adjacent
                        // spline intervals. Share its exact world sample.
                        if(m)g0=g1;
                        else{
                            bool reuse=valid&&!std::memcmp(&left,&boundary,sizeof(F));
                            // Both sides of the shell share a world point,
                            // but their projected apertures can differ.
                            // The two frontal bands are invariant below
                            // fineLimit. Preserve the width above it.
                            if(reuse&&std::memcmp(&previousSpread,&spread,sizeof(F)))
                                reuse=!any(pixel*left*hi(previousSpread,spread)>fineLimit);
                            g0=reuse?endpoint:sampleAt(left);
                        }
                        g1=sampleAt(right);
                        delta=g0.difference(g1);
                        if(any(live&(linear<1.f))){
                            mid=sampleAt(.5f*(left+right));
                            bend=g0.curvature(mid,g1);
                        }
                        if(pressureRoof){
                            // q(t)=mix(a,b,t)+4t(1-t) k. The displaced
                            // pressure front is a linear combination of
                            // both guide coordinates, so its upward bend
                            // adds no more than max(k,0) on [0,1].
                            const bool curved=any(live&(linear<1.f));
                            const F start=.72f*g0.macro+.63f*g0.meso;
                            const F finish=.72f*g1.macro+.63f*g1.meso;
                            const F lift=curved?hi(0.f,.72f*bend.macro+.63f*bend.meso):F(0);
                            const F fold=hi(start,finish)+lift+.0001f;
                            const float sway=(flow.sea->weight>0.f&&flow.sea->weight<1.f)?.507f:.359f;
                            const F shift=.00421f*hi(0.f,.58f*fold+sway);
                            const F worst=hi(.025f,.025621f+shift);
                            // Each wrapped guide remains in its first
                            // angular cell when both ends plus the
                            // quadratic excursion fit with headroom.
                            auto wrap=met::Column::UV{frac(g0.longitude),sat(g0.latitude)};
                            nimbus::Chart stencil(wrap);
                            auto limits=volume.bounds(stencil);
                            auto inside=[](F p,F step,F bend){
                                return (lo(p,p+step)+lo(0.f,bend)>.001f)&(hi(p,p+step)+hi(0.f,bend)<.999f);
                            };
                            const auto fixed=inside(stencil.u,delta.longitude*640.f,curved?bend.longitude*640.f:F(0))
                                            &inside(stencil.v,delta.latitude*319.f,curved?bend.latitude*319.f:F(0));
                            const F local=hi(lo(.025f,limits.fallout),lo(.025621f,limits.cloud)+shift);
                            roofBound=sel(fixed,local,worst);
                        }
                        inverse=1.f/hi(.0000001f,right-left);
                    }
                    if(pressureRoof&&!any(live&((height<hi(.009f,roofBound))|(absF(n.y)>.951f))))continue;
                    F fraction=sat((s-left)*inverse);
                    auto value=g0.evaluate(delta,fraction);
                    if(any(live&(linear<1.f))){
                        const auto exact=value.evaluate(bend,4.f*fraction*(1.f-fraction));
                        if(any(linear>0.f)){
                            auto mixed=exact.blend(value,linear);
                            auto curved=exact.pick(linear>0.f,mixed);
                            value=value.pick(linear<1.f,curved);
                        }else value=exact;
                    }
                    if(any((weightHere<1)&live)){
                        auto q=guide(pos,height,width,flow);
                        value=value.pick(weightHere<1,q.blend(value,weightHere));
                    }
                    if(any(linear>0.f)){
                        // Interpolate the slow front by distance and its
                        // wind by pressure. Blending wind by distance
                        // instead advects droplets as the pilot moves.
                        const F gap=g1.phase-g0.phase;
                        F phase=(shearPhase(height)-g0.phase)*gap/hi(.0000001f,sq(gap));
                        F change=smooth(.001f,.007f,absF(gap));
                        F z=mix(fraction,sat(phase),change);
                        V a=mix(g0.a,g1.a,z),b=mix(g0.b,g1.b,z);
                        // If the interval crosses the middle deck, use
                        // local wind data from both flanks of the shear.
                        F both=smooth(0.f,.008f,1.f-lo(g0.phase,g1.phase))
                              *smooth(0.f,.008f,hi(g0.phase,g1.phase)-1.f);
                        if(any(both>0.f)){
                            auto velocity=flow.sea->sample(met::Column::UV{
                                frac(.5f+met::angle(n.x,n.z)*.15915494309f),
                                sat(.5f+met::angle(n.y,sqrtF(sq(n.x)+sq(n.z)))*.31830988618f)},height,false);
                            a=mix(a,-velocity.a,both);
                            b=mix(b,-velocity.b,both);
                        }
                        value.a=mix(value.a,a,linear);
                        value.b=mix(value.b,b,linear);
                    }
                    v=!direct&&night?parcel<true,true>(pos,height,width,ds,flow,&value):parcel<true,direct>(pos,height,width,ds,flow,&value);
                }else v=!direct&&night?parcel<false,true>(pos,height,width,ds,flow):parcel<false,direct>(pos,height,width,ds,flow);
                F optical=ds*v.sigma;
                F transmission=sq(sq(transmit(.25f*optical)));
                if constexpr(direct){
                    remaining=sel(live,remaining*transmission,remaining);
                    continue;
                }
                F scatter=mask(remaining*(1-transmission),live);
                remaining=remaining-scatter;
                if(!any(scatter>0))continue;
                if(!night){
#if defined(__AVX512F__)
                if(combine)pending.offer(*this,lamp,d,n,height,v,scatter,sourceLight,combine);
                else
#endif
                {
                    V illumination=sourceAt(lamp,d,n,height,v);
                    sourceLight=sourceLight+illumination*scatter;
                }
                }
                F x=sq(optical);
                F shift=optical/(12+x/(5+x/(28+x/(9+x/44))));
                moment=moment+(s-ds*lo(.497f,shift))*scatter;
                if(!any(remaining>cutoff))break;
            }
            valid=anchor&&renew>0;
            if(valid){endpoint=g1;boundary=right;previousSpread=spread;}
            if(!record&&!any(remaining>cutoff))break;
        }
#if defined(__AVX512F__)
        if constexpr(!direct)pending.flush(*this,lamp,d,sourceLight);
#endif
        if(record)record[0]=Flux{sourceLight,remaining,moment};
        radiance=sourceLight+radiance*remaining;
        background=background*remaining;
        range=moment+range*remaining;
    }
#else
    ;
#endif
};
// Near a receiving surface, cache high-resolution directional
// transport. Beyond that support, integrate the actual beam's projected
// footprint at the true receiver address. Both modes use the displaced
// pressure field and the same droplets, including far below a cloud.
inline Eclipse::Footprint Eclipse::surface(V pos,F h,F cone)const{
    if(!(supportWeight>0))return {1,0};
    F far=smooth(.000078f,.000260f,cone),projected=0;
    // At low sun, a ray crosses several cloud cells per pressure
    // interval. Keep the resolved slant integral for broad surface
    // footprints too. A pixel covers area proportional to 1/mu.
    // Grazing incidence and high terrain retain the local beam.
    if(any((cone>.000078f)&(cone<.0022f)&(h<Medium::shell[1]))){
        F mu=sat(absF(dot(eye-pos,pos))/hi(.00001f,len(eye-pos)*radius));
        F width=cone/sqrtF(hi(.1f,mu));
        F local=smooth(.00044f,.00034f,width);
        F sun=dot(pos,beam)*(1.f/radius);
        F cut=.00156f+.00064f*smooth(.65f,.39f,sun);
        F low=ease(sat((cut-width)*9.f/cut))*smooth(.72f,.62f,sun);
        F lower=smooth(Medium::shell[1],.008f,h);
        F use=lower*(hi(low,local)*smooth(.24f,.34f,mu));
        // The direct share that now uses the chart joins the
        // original chart share. Interpolate the chart pitch with
        // its conditional weight, avoiding two applications of use.
        const F direct=far;
        far=direct*(1.f-use);
        projected=sel(direct<1.f,direct*use/hi(.000001f,1.f-far),F(1));
    }
    return {far,projected};
}
#ifdef PART_AIR
IN_AIR F Eclipse::ground(V pos,F h,F baseline,F cone,Footprint footprint)const
{
    if(!(supportWeight>0))return baseline;
    F far=footprint.direct,projected=footprint.projected;
    F fine=baseline;
    auto active=(h<.03160f)&(dot(pos,beam)>-.04f*radius);
    if(any(active&(far<1.f))){
        // A ground receiver reaches only the first few knots. All
        // terms above the highest sampled altitude are exactly zero.
        F level=sat((h-.00749f)*(1/.00181f))+sat((h-.00930f)*(1/.00135f));
        if(any(h>.01065f)){
            level=level+sat((h-.01065f)*(1/.00115f))+sat((h-.0118f)*(1/.0014f))
                       +sat((h-.01320f)*(1/.00175f))+sat((h-.01495f)*(1/.00195f));
            if(any(h>.01690f))
                level=level+sat((h-.01690f)*(1/.0021f))+sat((h-.019f)*(1/.0026f))
                           +sat((h-.02160f)*(1/.00310f))+sat((h-.02470f)*(1/.00305f))
                           +sat((h-.02775f)*(1/.00385f));
        }
        fine=visibility(pos,sel(far<1.f,level,F(11)),baseline,cone,projected);
    }
    if(!any(active&(far>0)))return sel(active,fine,baseline);
    F u=dot(pos,beam),base=dot(pos,pos);
    auto point=[&](float height){
        return hi(0,sqrtF(sq(radius+height)-base+sq(u))-u);
    };
    Medium air{radius,stamp.phase,stamp.time,V(0),beam};
    auto motion=air.motion(norm(pos+beam*point(.016f)));
    F tau=0,last=point(Medium::shell[0]);
    F contact=point(Medium::shell[Medium::cells]);
    F maximum=air.volume.fresh?bracket(pos+beam*(.5f*(last+contact)),contact-last):F(100.f);
    for(unsigned i=1;i<=Medium::cells;i++){
        F next=point(Medium::shell[i]);
        F ds=hi(0,next-last);
        auto valid=active&(far>0)&(ds>0)&(tau<12.f);
        if(any(valid)){
            F s=.5f*(last+next);
            V q=pos+beam*s;
            F footprint=sqrtF(sq(cone)+sq(apparent*s));
            F height=len(q)-radius;
            if(all(height>maximum)){last=next;continue;}
            auto cell=air.parcel<false,true>(q,height,footprint,ds,motion);
            tau=tau+mask(ds*cell.sigma,valid);
        }
        last=next;
    }
    F visibility=daylight::transmission(tau);
    F broad=mix(baseline,visibility,smooth(-.04f,.084f,u*(1.f/radius)));
    return sel(active,sel(far<1.f,mix(fine,broad,far),broad),baseline);
}
#endif
inline void Eclipse::Atlas::build(V beam,float radius,int requested,int previous){
    const float pitch=support[key.level];
    const int countZ=taps(key.level);
    Medium air{radius,key.phase,key.time,V(0),beam};
    constexpr int width=sizeof(F)/sizeof(float);
    for(int q=0;q<count;q+=width){
        F x,y;
        for(int j=0;j<width;j++){
            x.v[j]=float(key.x+(q+j)%side);
            y.v[j]=float(key.y+(q+j)/side);
        }
        V anchor=normal(x*(pitch/chartRadius),y*(pitch/chartRadius))*(radius+reference);
        V base=anchor-beam*dot(anchor,beam);
        F r2=dot(base,base);
        F incoming=1;
        auto put=[&](int level,F value){
            std::memcpy(trans+level*count+q,&value,sizeof(F));
        };
        constexpr int layers=Medium::cells;
        int top=std::min(layers*countZ,previous);
        if(top==layers*countZ)put(top,incoming);
        else std::memcpy(&incoming,trans+top*count+q,sizeof(F));
        auto rise=[&](float h){return sqrtF(sq(radius+h)-r2);};
        auto motion=air.motion(norm(base+beam*rise(.016f)));
        F last=rise(Medium::shell[Medium::cells]);
        F contact=rise(Medium::shell[0]);
        F maximum=air.volume.fresh?bracket(base+beam*(.5f*(last+contact)),last-contact):F(100.f);
        // The requested interpolation interval consumes only two rows.
        // Transmission arriving at its lower endpoint is independent
        // of every sample between that endpoint and the ground.
        int start=(top-1)/countZ;
        if(start+1<layers)last=rise(Medium::shell[start+1]);
        for(int j=start;j>=0&&j>=requested/countZ;j--){
            F next=rise(Medium::shell[j]);
            F ds=(last-next)*(1.f/countZ);
            int endIndex=std::min(countZ,(j+1)*countZ-requested);
            for(int s=std::max(0,(j+1)*countZ-top);s<endIndex;s++){
                V pos=base+beam*(last-(s+.5f)*ds);
                F altitude=len(pos)-radius;
                if(!all(altitude>maximum)){
                    auto cell=air.parcel<false,true>(pos,altitude,pitch*.586f,ds,motion);
                    incoming=incoming*sq(sq(transmit(.25f*ds*cell.sigma)));
                }
                put((j+1)*countZ-1-s,incoming);
            }
            last=next;
        }
    }
}

// Angular quadrature through the cloud only, cut at a geometry or
// pressure boundary. Surface geometry,
// sunlight attenuation, particulate weather, molecular atmosphere and the
// final composition remain at the sensor pixel's own position and range.
struct Beam {
    // When in a local sky chart, the two apparent stellar directions
    // include parallax at this observer. Valid for this render call.
    const LightTransport::Binary* observatory=nullptr;
    strata::Lane strataBank[2],depthBank[8],photosphere[2];
    static constexpr int lanes=sizeof(F)/sizeof(float),nx=4,ny=4;
    using Transfer=Flux;
    // A generation word publishes each shared cell. Keep transfer
    // storage untouched until the winning ray computes the whole block.
    struct Block { int key;Transfer result,prefix[Medium::cells+1]; };
    static constexpr int columns=4096/(nx*lanes)+3;
    struct Rows {
        Block cache[2][columns];
        // Private row caches test their keys without a generation word.
        Rows(){for(auto& row:cache)for(auto& b:row)b.key=-1;}
        void forget(){for(auto& row:cache)for(auto& b:row)b.key=-1;}
    };
    // One block a thread, kept for its next beam: a fresh one for each piece of a picture costs more than a tenth of a picture in calls for memory.
    template<class T> struct Kept {
        static inline thread_local std::unique_ptr<T> spare;
        std::unique_ptr<T> mine;
        Kept()=default;
        Kept(const Kept&)=delete;
        Kept& operator=(const Kept&)=delete;
        ~Kept(){if(mine)spare=std::move(mine);}
        explicit operator bool() const {return bool(mine);}
        T* operator->() const {return mine.get();}
        void take(){
            if(!spare){mine.reset(new T);return;}
            mine=std::move(spare);mine->forget();
        }
    };
    Kept<Rows> rows;
    // Per-worker immutable angular samples for the direct rendering
    // request. Adjacent strip jobs, submitted in any order, can request
    // the same integrated pressure prefix. A packet has at most one
    // publisher. An unfinished packet never blocks a dependent strip.
    static constexpr int sharedWidth=1919/(nx*lanes)+2;
    static constexpr int sharedHeight=1079/ny+3;
    static constexpr int points=sharedWidth*sharedHeight;
    static constexpr int limit=(96u<<20)/(points*(sizeof(Block)+sizeof(unsigned)));
    static constexpr int capacity=limit<2?limit:2;
    static constexpr unsigned busy=~0u;
    // Keep only the pressure path through a pixel's visible interval.
    // No RGB surface, object, illumination or final composite is retained.
    struct Native {
        F end;
        Flux transfer;
    };
    // A clipped pressure layer and a complete optical path can both
    // be needed for the same packet. Separate their immutable slots.
    // Time, clipping distance and pressure layer are verified as usual.
    static constexpr int directPlane=1920*1080/lanes;
    static constexpr int directPoints=directPlane*2;
    // A translated eye projects a fixed cloud sample along an epipolar
    // line. Rotate the detector onto the shutter velocity, then unshear
    // the transverse coordinate. Its value is constant during the hold.
    struct Swath {
        V along{},across{};
        float pitch=0.f,shear=0.f,distance=0.f,strength=0.f;
        static constexpr int xBlock=4,yBlock=lanes/4;
        static constexpr int xScale=2,yScale=yBlock==4?2:1;
        static constexpr int width=848,height=2560,rows=32;
        static constexpr int cols=width/xBlock,count=cols*height/yBlock;
        // Longitudinal spacing follows angular pixel size. Transverse
        // samples stay at a single pixel even for a broad sensor.
        float stride=4.f,minimumWidth=4.f,fullWidth=7.f;
        // The cloud density rises across the 7.98 to 8.67 km transition.
        // Leave the last 310 m at sea level for the precise receiver
        // and rain transfer, plus margin for its depth blend.
        static constexpr float joinHeight=.00810f;
        static_assert(Medium::shell[0]<joinHeight&&joinHeight<Medium::shell[1]);
        static constexpr unsigned active=~0u;
        static_assert(width%xBlock==0&&height%yBlock==0);
        static_assert((rows&(rows-1))==0&&rows%yBlock==0);
        static_assert(sizeof(Flux)==5*lanes*sizeof(float));
        struct Shared {
            Flux cache[count];
            unsigned version=0;
            unsigned state[count]{};
            void open(){
                if(++version==active){
                    std::memset(state,0,sizeof(state));
                    version=1;
                }
            }
        };
        struct Ring {
            Flux tape[rows/yBlock][cols];
            int tag[rows/yBlock][cols]{};
        };
        std::unique_ptr<Ring> local;
        static inline bool eligible(const Camera& c){
            const auto v=Medium::travel(c);
            return c.nearBody==0&&c.w==1920&&c.h==1080&&
                   c.tanHalf>.28f&&c.tanHalf<1.225f&&!Aperture::valid(c)&&
                   v.x*v.x+v.y*v.y+v.z*v.z>.00001225f;
        }
        void bind(const Camera& c){
            if(!eligible(c))return;
            const V shift=V(Medium::travel(c));
            float vx=dot(shift,V(c.right)).v[0],vy=dot(shift,V(c.up)).v[0];
            float acrossEye=std::sqrt(vx*vx+vy*vy);
            if(!(acrossEye>.0035f))return;
            pitch=2.f*c.tanHalf/c.h;
            shear=dot(shift,V(c.forward)).v[0]/acrossEye;
            // Keep at least two native blocks outside all reconstructed
            // rays. A translation close to the forward axis has a pole.
            float warp=std::abs(shear)*(1104.f*pitch);
            // The ray coordinates x,y in detector pixels obey
            // x*x+y*y <= 1104^2 after rotation. The largest possible
            // |y/(1-k*x)| is 1104/sqrt(1-warp^2) at x=1104*warp.
            // At warp=.44 it is below 1230, leaving the full support
            // inside the 1280-row half chart even for an oblique turn.
            if(!(warp<.44f))return;
            const auto ramp=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3.f-2.f*x);};
            strength=ramp((.44f-warp)/.08f)*ramp((acrossEye-.0035f)/.003f)
                *ramp((c.tanHalf-.28f)/.03f)*ramp((1.225f-c.tanHalf)/.09f);
            along=V(c.right)*(vx/acrossEye)+V(c.up)*(vy/acrossEye);
            across=V(c.up)*(vx/acrossEye)-V(c.right)*(vy/acrossEye);
            const float wide=ramp((c.tanHalf-.75f)/.30f);
            stride=4.f-wide;
            minimumWidth=4.f-1.2f*wide;
            fullWidth=7.f-3.f*wide;
            distance=acrossEye/pitch;
        }
        // Odd primitive of the compact cubic below. The difference
        // at the two shutter endpoints gives the integrated tap mass.
        static inline F aperture(F x,float b,float a){
            const F u=absF(x);
            const F z=hi(0.f,2.f-u);
            const F shoulder=.5f+sq(z)*z*(a*(1.f/3.f)-.25f*(a+b)*z);
            const F inside=u*((1.f-2.f*b)+u*((-.5f+3.f*b+a)+u*((-2.f*b-5.f/3.f*a)+u*(.75f*(b+a)))));
            const F r=sel(u<1.f,inside,shoulder);
            return sel(x<0.f,-r,r);
        }
        static inline F filter(F x,float b,float a){
            const F u=absF(x),z=hi(0.f,2.f-u);
            const F shoulder=sq(z)*((a+b)*z-a);
            const F inside=(1.f-2.f*b)+u*((-1.f+6.f*b+2.f*a)+u*((-6.f*b-5.f*a)+u*(3.f*(a+b))));
            return sel(u<1.f,inside,shoulder);
        }
        static inline I modulo(I x,int mask){
            return _mm512_and_si512(x,ivec(mask));
        }
        static inline int least(I x){
#if defined(__AVX512F__)
            return _mm512_reduce_min_epi32(x);
#else
            alignas(32) int p[8];_mm256_store_si256((__m256i*)p,x);
            return *std::min_element(p,p+8);
#endif
        }
        static inline int most(I x){
#if defined(__AVX512F__)
            return _mm512_reduce_max_epi32(x);
#else
            alignas(32) int p[8];_mm256_store_si256((__m256i*)p,x);
            return *std::max_element(p,p+8);
#endif
        }
        static inline F gather(const float* src,I i){
#if defined(__AVX512F__)
            return _mm512_i32gather_ps(i,src,4);
#else
            return _mm256_i32gather_ps(src,i,4);
#endif
        }
        // The inverse projection is bilinear in the two coordinates.
        // Over the reconstructed footprint, it is therefore a convex
        // combination of its four corner vectors. The cone of rays
        // entering the join sphere is convex. Require all four extreme
        // vectors to enter, with a small allowance for roundoff.
        inline F cover(const Medium& layer,const Camera& cam,V d,F widthCells)const{
            const F forward=hi(.325f,dot(d,V(cam.forward)));
            const F q=dot(d,along)/forward;
            const F v=dot(d,across)/(forward*(1.f-shear*q));
            const F a=pitch*(hi(.52f,lo(31.f,widthCells*.5f))+2.01f)*stride;
            const F b=2.01f*pitch;
            const F limit=sqrtF(hi(0.f,dot(layer.p,layer.p)-sq(layer.R+joinHeight)));
            auto edge=[&](F x,F y){
                const V n=V(cam.forward)+along*x+across*(y*(1.f-shear*x));
                return -dot(n,layer.p)-limit*sqrtF(dot(n,n));
            };
            const F left=lo(edge(q-a,v-b),edge(q-a,v+b));
            const F right=lo(edge(q+a,v-b),edge(q+a,v+b));
            return smooth(.00009f,.004f,lo(left,right));
        }
        // Keep the terminal interval separate.
        // Every native receiver still supplies its true foreground cut.
        __attribute__((noinline)) Flux form(const Medium& air,const Camera& cam,int kx,int ky)const{
            F x,y;
            for(int t=0;t<lanes;t++){
                const int i=kx*xBlock+t%xBlock,j=ky*yBlock+t/xBlock;
                x.v[t]=float(i-width/2)*stride+.5f;
                y.v[t]=float(j-height/2)+.5f;
            }
            const F q=x*pitch,t=y*pitch*(1.f-shear*q);
            const V d=norm(V(cam.forward)+along*q+across*t);
            const F projection=dot(d,V(cam.forward));
            const F pixel=pitch*projection;
            const F center=-dot(air.p,d);
            const V foot=air.p+d*center;
            const F impact=dot(foot,foot);
            const Radial ray(air.R,air.eyeHeight,center);
            constexpr float high=Medium::shell[Medium::cells],low=joinHeight;
            const F begin=hi(0.f,ray.enter(high,ray.root(high,impact)));
            const F finish=ray.enter(low,ray.root(low,impact));
            const F stop=sel((impact<sq(air.R+low))&(center>0.f),finish,begin);
            Flux value{V(0),F(1),F(0)};
            Medium layer=air;
            // The analytic line integral below accounts for eye motion.
            // Keep the square pupil here without a second shutter term.
            layer.exposure={};
            const F lower=ray.root(Medium::shell[0],impact);
            if(pupil(layer,cam,d,pixel,begin,stop,center,lower,ray,value))return value;
            inbound(layer,d,pixel,begin,stop,lower,ray,F(0.f),F(1.f),value);
            return value;
        }
        inline bool node(const Medium& air,const Camera& cam,int bx,int by,Shared* bank,bool defer){
            auto& key=local->tag[by&(rows/yBlock-1)][bx];
            if(key==by+1)return true;
            auto& result=local->tape[by&(rows/yBlock-1)][bx];
            if(!bank){result=form(air,cam,bx,by);key=by+1;return true;}
            const int index=by*cols+bx;
            auto* p=bank->state+index;
            auto old=__atomic_load_n(p,__ATOMIC_ACQUIRE);
            if(old==bank->version)result=bank->cache[index];
            else if(old!=active&&__atomic_compare_exchange_n(p,&old,active,false,__ATOMIC_RELAXED,__ATOMIC_RELAXED)){
                result=form(air,cam,bx,by);
                bank->cache[index]=result;
                __atomic_store_n(p,bank->version,__ATOMIC_RELEASE);
            }else if(defer)return false;
            else{
                int spins=0;
                while(__atomic_load_n(p,__ATOMIC_ACQUIRE)!=bank->version){
                    if(++spins>=512){result=form(air,cam,bx,by);key=by+1;return true;}
                    _mm_pause();
                }
                result=bank->cache[index];
            }
            key=by+1;
            return true;
        }
        __attribute__((noinline)) Flux read(const Medium& air,const Camera& c,V d,F widthCells,Shared* bank){
            if(!local)local.reset(new Ring);
            const F forward=hi(.325f,dot(d,V(c.forward)));
            const F q=dot(d,along)/forward;
            const F t=dot(d,across)/(forward*(1.f-q*shear));
            // Growing the bank changes storage addresses only. Keep the
            // projected phase anchored to the ordinary 640-column bank.
            constexpr int margin=(width-640)/2;
            const F x=hi(float(36-margin),lo(float(width-36-margin),320.f+(q/pitch-.5f)*(1.f/stride)));
            const F y=hi(12.f,lo(float(height-12),.5f*height+t/pitch-.5f));
            const F base=floorF(x);
            const I ix=addi(toI(base),ivec(margin)),iy=toI(y);
            const F phase=x-base,dy=y-toF(iy);
            const F extent=hi(.52f,lo(31.f,widthCells*.5f));
            const int half=3+most(toI(extent));
            const int x0=(least(ix)+1-half)>>xScale,x1=(most(ix)+half)>>xScale;
            const int y0=(least(iy)-1)>>yScale,y1=(most(iy)+2)>>yScale;
            if(y1-y0>=rows/yBlock){
                const auto group=y<float((least(iy)+most(iy)+1)/2);
#if defined(__AVX512F__)
                const unsigned flags=unsigned(group);
#else
                const unsigned flags=unsigned(_mm256_movemask_ps(group.v));
#endif
                const int i=__builtin_ctz(flags);
                const int j=__builtin_ctz((~flags)&((1u<<lanes)-1));
                auto repeat=[&](int n){return V(d.x.v[n],d.y.v[n],d.z.v[n]);};
                const auto low=read(air,c,sel(group,d,repeat(i)),widthCells,bank);
                const auto high=read(air,c,sel(group,repeat(j),d),widthCells,bank);
                return {sel(group,low.source,high.source),sel(group,low.clear,high.clear),sel(group,low.moment,high.moment)};
            }
            bool late=false;
            for(int j=y0;j<=y1;++j)for(int i=x0;i<=x1;++i)late|=!node(air,c,i,j,bank,true);
            if(late)for(int j=y0;j<=y1;++j)for(int i=x0;i<=x1;++i)node(air,c,i,j,bank,false);
            const float* src=(const float*)&local->tape[0][0];
            F rr=0,gg=0,bb=0,tr=0,moment=0;
            const F norm=1.f/(2.f*extent);
            struct Line {I loc; F gain;bool live;};
            Line lines[4];
            for(int j=-1;j<=2;++j){
                I v=addi(iy,ivec(j));
                lines[1+j].loc=addi(muli(modulo(shr(v,yScale),rows/yBlock-1),cols*lanes*5),muli(modulo(v,yBlock-1),xBlock));
                auto& w=lines[1+j].gain;
                w=filter(dy-float(j),0.f,.5f);
                lines[1+j].live=any(absF(w)>0.f);
            }
            for(int i=1-half;i<=half;++i){
                I u=addi(ix,ivec(i));
                const I off=addi(muli(shr(u,xScale),5*lanes),modulo(u,xBlock-1));
                const F s=phase-float(i);
                const F wx=(aperture(s+extent,.025f,.45f)-aperture(s-extent,.025f,.45f))*norm;
                for(int j=0;j<4;j++)if(lines[j].live){
                    const I m=addi(off,lines[j].loc);
                    const F w=lines[j].gain*wx;
                    rr=rr+gather(src,m)*w;
                    gg=gg+gather(src+lanes,m)*w;
                    bb=bb+gather(src+2*lanes,m)*w;
                    tr=tr+gather(src+3*lanes,m)*w;
                    moment=moment+gather(src+4*lanes,m)*w;
                }
            }
            return {V(hi(0.f,rr),hi(0.f,gg),hi(0.f,bb)),sat(tr),hi(0.f,moment)};
        }
    };
    Swath swath;
    struct Bank {
        std::unique_ptr<Swath::Shared> spans;
        std::unique_ptr<Native[]> direct;
        std::unique_ptr<unsigned[]> marks;
        Camera frame{};
        bool active=false,aperture=false,angular=false;
        std::unique_ptr<Block[]> cells,following;
        unsigned knots[Aperture::division]={};
        alignas(64) unsigned generation[points]={};
        unsigned tag=0,ticks[Aperture::farBins]={};
        unsigned epoch=0;
        float start=0,rate=0;
        const uint32_t *from=nullptr,*to=nullptr;
        // Only a pure shared endpoint has the same material on both
        // sides of a commit. Identify the actual storage consumed by
        // this bank. A publisher step alone cannot certify a replay.
        struct Source {
            unsigned revision=0,provenance=0;
            double time=0;
            const uint32_t* data=nullptr;
            static Source read(const synoptic::Interval& pair){
                const auto& q=pair.current;
                return {pair.revision,q.provenance,q.second,q.raw.data()};
            }
            bool same(const Source& other)const{
                return revision==other.revision&&provenance==other.provenance&&
                       time==other.time&&data==other.data;
            }
            bool retained(const synoptic::Interval& pair,double& edge)const{
                if(same(read(pair)))return true;
                const auto& q=pair.past;
                if(!pair.hasPrevious()||pair.revision!=revision+1u||
                   !provenance||q.provenance!=provenance||data!=q.raw.data()||
                   q.second!=time||pair.weight(time)!=0.||(edge!=none&&edge!=time))return false;
                edge=time;
                return true;
            }
        };
        Source moisture{},wind{};
        static constexpr double none=-1.e35;
        double sharedEpoch()const{
            const auto& f=atmosphere::fields[0];
            double edge=none;
            if(epoch!=f.active||start!=f.start||rate!=f.inverse||
               from!=f.past.data()||to!=f.current.data()){
                if(!epoch||epoch!=f.previousActive||to!=f.past.data()||
                   float((double(f.start)-start)*rate)<1.f||
                   f.preciseFraction(f.start)!=0.f)return none;
                edge=f.start;
            }
            if(!wind.retained(synoptic::circulation,edge)||
               !moisture.retained(synoptic::hydrometeors,edge))return none;
            return edge;
        }
        struct Boundary {
            double low=none,high=none;
            unsigned keep=0,advance=0;
        };
        Boundary boundary[Aperture::division]{};
        unsigned interval[Aperture::farBins]{};
        double directTime[Aperture::farBins]{};

        static bool sameView(const Camera& a,const Camera& b){
            auto equal=[](Vec p,Vec q){return p.x==q.x&&p.y==q.y&&p.z==q.z;};
            return a.nearBody==b.nearBody&&(a.nearBody==0||equal(a.pos,b.pos))&&
                a.tanHalf==b.tanHalf&&equal(a.forward,b.forward)&&
                equal(a.right,b.right)&&equal(a.up,b.up)&&
                a.nearEye[0]==b.nearEye[0]&&a.nearEye[1]==b.nearEye[1]&&a.nearEye[2]==b.nearEye[2];
        }
        unsigned stamp(int x,int y)const{return knots[Aperture::sector(x,y)];}
        bool bind(const Camera& c){
            const auto calendar=ephemeris::solarFrame(c);
            ephemeris::SolarScope scope(calendar);
            // The broad off-world view uses only native pressure
            // rays. Reserve angular tables only if its smallest cone
            // can approach the interpolation support. A local grid
            // remains available for an unusual projection.
            float a=c.tanHalf*c.w/c.h,b=c.tanHalf;
            float narrow=(2.f*b/c.h)/std::sqrt(1.f+a*a+b*b);
            float x=c.pos.x-world[0].pos.x,y=c.pos.y-world[0].pos.y,z=c.pos.z-world[0].pos.z;
            angular=c.nearBody!=2||((std::sqrt(x*x+y*y+z*z)-10.15f)*narrow<.00054f);
            if(angular&&!cells)cells.reset(new(std::nothrow) Block[points]);
            if(angular&&!cells)return false;
            if(Swath::eligible(c)){
                if(!spans)spans.reset(new(std::nothrow) Swath::Shared);
                if(spans)spans->open();
            }
            const auto& f=atmosphere::fields[0];
            bool allow=Aperture::valid(c);
            if(angular&&allow&&!following)following.reset(new(std::nothrow) Block[points]);
            if(angular&&allow&&!following)return false;
            if(allow&&!direct)direct.reset(new(std::nothrow) Native[directPoints]);
            if(allow&&direct&&!marks)marks.reset(new(std::nothrow) unsigned[directPoints]{});
            // Compare the affine clock at a nearby, fixed instant. A
            // remote epoch can lose precision at high apparent speeds.
            const auto previous=ephemeris::solarFrame(frame);
            const double reference=std::floor(c.preciseTime()/128.)*128.;
            const bool fixed=aperture&&allow&&sameView(c,frame)&&
                calendar.rate==previous.rate&&calendar.date(reference)==previous.date(reference)&&
                int(c.preciseTime()/128)==int(frame.preciseTime()/128);
            const auto air=Source::read(synoptic::circulation);
            const auto rain=Source::read(synoptic::hydrometeors);
            double edge=none;
            if(!fixed||epoch!=f.active||start!=f.start||rate!=f.inverse||
               !wind.same(air)||!moisture.same(rain)||
               from!=f.past.data()||to!=f.current.data()){
                if(fixed)edge=sharedEpoch();
                if(++tag==32767u){
                    edge=none;
                    if(marks)std::memset(marks.get(),0,directPoints*sizeof(unsigned));
                    std::memset(generation,0,sizeof(generation));
                    tag=1;
                }
                epoch=f.active;
                start=f.start;rate=f.inverse;
                wind=air;moisture=rain;
                from=f.past.data();to=f.current.data();
            }
            aperture=allow;
            // The old stamp can authorize reuse during this command
            // only. Re-evaluate the exact physical clocks on both sides.
            for(int i=0;i<(c.nearBody==2?Aperture::farBins:Aperture::bins);i++){
                const auto q=allow?Aperture::tick(c,i):Aperture::Tick{};
                interval[i]=edge!=none&&directTime[i]==edge&&q.seconds==edge?ticks[i]&0xffff0fffu:0;
                directTime[i]=q.seconds;
                ticks[i]=(tag<<16)+q.stamp;
            }
            for(int i=0;i<Aperture::division;i++){
                const auto q=allow?Aperture::samples(c.preciseTime(),i):Aperture::Bracket{};
                auto& b=boundary[i];
                const bool keep=edge!=none&&q.low==edge;
                b.keep=keep&&b.low==edge?knots[i]:0;
                b.advance=keep&&b.high==edge?knots[i]:0;
                b.low=q.low;b.high=q.high;
                knots[i]=(tag<<16)+(allow?(unsigned(q.step+1)&65535u):0);
            }
            std::memcpy(&frame,&c,sizeof(c));
            active=true;
            return true;
        }
    };
    static Bank* banks(){
        static Bank slots[capacity?capacity:1];
        return slots;
    }
    static void begin(const Camera* c,int count){
        Eclipse::begin();
        strata::Lane::begin(c,count);
        nimbus::Horizon::begin();
        Bank* slots=banks();
        const Camera* requests[capacity?capacity:1]{};
        bool occupied[capacity?capacity:1];
        int n=0;
        for(int i=0;i<capacity;i++){
            occupied[i]=slots[i].active;
            slots[i].active=false;
        }
        for(int i=0;i<count&&n<capacity;i++){
            const Camera& cam=c[i];
            if(cam.w!=1920||cam.h!=1080)continue;
            const auto eye=cam.pos,center=world[0].pos;
            float x=eye.x-center.x,y=eye.y-center.y,z=eye.z-center.z;
            if(x*x+y*y+z*z>11.4f*11.4f){
                if(cam.nearBody!=2||!Aperture::valid(cam))continue;
                if(x*cam.forward.x+y*cam.forward.y+z*cam.forward.z>10.15f)continue;
            }
            int k=0;
            while(k<n&&std::memcmp(requests[k],&cam,sizeof(Camera)))++k;
            if(k==n)requests[n++]=&cam;
        }
        // A worker can receive the same observers in either order,
        // or a command for just one of them. Reserve matching pressure
        // apertures before assigning the other rays. Bank::bind still
        // verifies every field, timestamp and camera as usual.
        for(int i=0;i<n;i++){
            const auto& cam=*requests[i];
            if(!Aperture::valid(cam))continue;
            int best=-1;
            double distance=0;
            for(int j=0;j<capacity;j++){
                const auto& b=slots[j];
                if(b.active||!b.aperture||!Bank::sameView(cam,b.frame))continue;
                double dt=std::abs(cam.preciseTime()-b.frame.preciseTime());
                if(best<0||dt<distance){best=j;distance=dt;}
            }
            if(best>=0&&slots[best].bind(cam))requests[i]=nullptr;
        }
        for(int i=0;i<n;i++)if(requests[i]){
            int best=-1,rank=4;
            for(int j=0;j<capacity;j++)if(!slots[j].active){
                int r=slots[j].aperture?2+int(occupied[j]):int(!slots[j].cells);
                if(r<rank){best=j;rank=r;}
            }
            if(best>=0)slots[best].bind(*requests[i]);
        }
    }
    Bank* shared=nullptr;
    Block* local[2][sharedWidth]{};
    int lastK=-1,lastJ=-1;
    bool planned=false;
    Beam()=default;
    explicit Beam(const Camera& c){
        swath.bind(c);
        for(int i=0;i<capacity;i++){
            Bank& b=banks()[i];
            if(b.active&&!std::memcmp(&c,&b.frame,sizeof(Camera))){
                shared=&b;
                break;
            }
        }
    }
    static inline Medium open(const Medium& base,const Camera& cam,int packet,int row){
        double when=Aperture::tick(cam,Aperture::band(cam,packet,row)).seconds;
        V star=ephemeris::enabled()?lightVector(ephemeris::at(0,when).key):base.light;
        return {base.R,atmosphere::fields[0].preciseFraction(when),when,base.p,star,base.map,nimbus::Stack(when),nimbus::Passage(when),base.eyeHeight};
    }
    static inline __attribute__((noinline)) Block& integrate(Block& slot,const Medium& base,const Camera& cam,int kx,int ky,int side=0){
        auto& q=slot.result;
        Medium layer=base;
        layer.exposure=Medium::travel(cam);
        if(Aperture::valid(cam)){
            double when=Aperture::samples(cam.preciseTime(),Aperture::sector(kx,ky)).time(side);
            V star=ephemeris::enabled()?lightVector(ephemeris::at(0,when).key):base.light;
            layer=Medium{base.R,atmosphere::fields[0].preciseFraction(when),when,base.p,star,base.map,nimbus::Stack(when),nimbus::Passage(when),base.eyeHeight};
        }
        float half=cam.tanHalf/cam.h;
        V row=V(cam.forward)+V(cam.up)*((cam.h-2*ky*ny-1)*half);
        F u;
        for(int i=0;i<lanes;i++)u.v[i]=float(1+2*nx*(kx*lanes+i)-cam.w);
        V d=norm(row+V(cam.right)*(u*half));
        F pixel=(2.f*half)*dot(d,V(cam.forward));
        F center=-dot(layer.p,d);
        V closest=layer.p+d*center;
        F impact=dot(closest,closest);
        const Radial columns(layer.R,layer.eyeHeight,center);
        F chord=columns.root(Medium::shell[Medium::cells],impact);
        F lower=columns.root(Medium::shell[0],impact);
        constexpr float top=Medium::shell[Medium::cells],low=Medium::shell[0];
        F start=hi(0,columns.enter(top,chord));
        F first=columns.enter(low,lower);
        F end=sel((lower>0)&(center>0),first,columns.exit(top,chord));
        q={V(0),F(1),F(0)};
        layer.column(d,hi(start,columns.exit(low,lower)),end,pixel,q.source,q.clear,q.moment);
        layer.column(d,start,lo(end,first),pixel,q.source,q.clear,q.moment,slot.prefix);
        return slot;
    }
    inline void plan(const Medium& layer,const Camera& cam,int k,int j){
        if(!shared||!shared->angular||(lastK==k&&lastJ==j&&planned))return;
        lastK=k;lastJ=j;planned=true;
        int left=k,top=j;
        // Trace a missing neighbour before revisiting contested knots.
        // This spreads work among the cores without a barrier or a spin.
        for(int y=top;y<=j+1;y++)for(int x=left;x<=k+1;x++){
            int index=y*sharedWidth+x;
            auto& cache=local[y&1][x];
            if(cache&&cache->key==y)continue;
            cache=nullptr;
            unsigned* state=shared->generation+index;
            unsigned old=__atomic_load_n(state,__ATOMIC_ACQUIRE);
            unsigned stamp=shared->stamp(x,y);
            if(old==stamp){
                if(!shared->aperture)cache=shared->cells.get()+index;
                continue;
            }
            if(old==busy||!__atomic_compare_exchange_n(state,&old,busy,false,__ATOMIC_RELAXED,__ATOMIC_RELAXED))continue;
            auto& block=shared->cells[index];
            if(shared->aperture){
                auto& next=shared->following[index];
                const auto& b=shared->boundary[Aperture::sector(x,y)];
                if(((old>>16)==(stamp>>16)&&old+1==stamp)||(old&&old==b.advance))block=next;
                else if(!old||old!=b.keep)integrate(block,layer,cam,x,y);
                integrate(next,layer,cam,x,y,1);
                // The next aperture may copy this entire block.
                next.key=y;
                block.key=y;
            }else{
                integrate(block,layer,cam,x,y);
                block.key=y;cache=&block;
            }
            __atomic_store_n(state,stamp,__ATOMIC_RELEASE);
        }
    }
    inline Block& node(const Medium& layer,const Camera& cam,int kx,int ky){
        const Block* first=nullptr;
        const Block* last=nullptr;
        if(shared&&shared->angular){
            auto& saved=local[ky&1][kx];
            if(saved&&saved->key==ky)return *saved;
            int index=ky*sharedWidth+kx;
            if(__atomic_load_n(shared->generation+index,__ATOMIC_ACQUIRE)==shared->stamp(kx,ky)){
                if(!shared->aperture){
                    saved=shared->cells.get()+index;
                    return *saved;
                }
                first=shared->cells.get()+index;
                last=shared->following.get()+index;
            }
        }
        if(!rows)rows.take();
        auto& slot=rows->cache[ky&1][kx];
        if(shared)local[ky&1][kx]=&slot;
        if(slot.key==ky)return slot;
        slot.key=ky;
        if(!Aperture::valid(cam))return integrate(slot,layer,cam,kx,ky);
        Block tail;
        tail.key=-1;
        if(!first){
            first=&integrate(slot,layer,cam,kx,ky);
            last=&integrate(tail,layer,cam,kx,ky,1);
        }
        float t=Aperture::samples(cam.preciseTime(),Aperture::sector(kx,ky)).fraction;
        auto at=[t](const Flux& a,const Flux& b){
            return Flux{mix(a.source,b.source,t),mix(a.clear,b.clear,t),mix(a.moment,b.moment,t)};
        };
        slot.result=at(first->result,last->result);
        for(int k=0;k<=Medium::cells;k++)
            slot.prefix[k]=at(first->prefix[k],last->prefix[k]);
        return slot;
    }
    // Integrate an independent pair across the normal to the
    // apparent pressure limb. A pinhole pixel has a box second
    // moment of 1/12 per axis. The sum of the two ray transverse
    // projected variances introduces the sqrt(1-(n.forward)^2)
    // term after the spherical camera differential.
    static inline void inbound(const Medium& layer,V d,F pixel,F start,F stop,F lower,
                               const Radial& ray,F amount,F normal,Flux& q){
        constexpr float low=Medium::shell[0];
        const F foreground=lo(stop,ray.enter(low,lower));
        if(layer.volume.fresh&&maritime::available()){
            // Resolve a fine detector viewing an outer pressure
            // chord. Fade out before surface rain shafts, the
            // tangent pupil or the broad angular transfer.
            const F cone=start*pixel;
            const F cosine=lower*(1.f/layer.R);
            F aperture=smooth(.000292f,.00017f,pixel)
                *smooth(.000362f,.000685f,cone)*smooth(.21f,.36f,cosine);
            // The oblique footprint uses its own phase and weighting.
            // Retain every tilted ray exactly. The detector band begins
            // beyond the largest cosine where those rays can contribute.
            aperture=sel(amount>0.f,F(0.f),aperture*smooth(.482f,.546f,cosine));
            if(any((foreground>start)&(aperture>0.f))){
                layer.column<false,false,false,true>(d,start,foreground,pixel,
                    q.source,q.clear,q.moment,nullptr,.00012f,amount,normal,0,aperture);
                return;
            }
        }
        layer.column(d,start,foreground,pixel,q.source,q.clear,q.moment,nullptr,.00012f,amount,normal);
    }
    static inline bool pupil(const Medium& layer,const Camera& c,
            V d,F pixel,F start,F stop,F center,F lower,const Radial& ray,Flux& q){
        constexpr float low=Medium::shell[0],top=Medium::shell[Medium::cells];
        const V foot=layer.p+d*center;
        const F impact=dot(foot,foot);
        const F span=ray.root(top,impact);
        // Measure the angular footprint at the middle pressure deck.
        // Measuring at the ray pivot overestimates it during a dive.
        constexpr float lid=Medium::shell[5];
        const F atLid=ray.root(lid,impact);
        const F reach=lo(stop,hi(start,ray.enter(lid,atLid)));
        // The apparent pressure normal spans less of a pinhole
        // detector away from the principal axis. Use the same
        // differential for choosing and placing its two samples.
        const V axis=foot*(1.f/sqrtF(hi(1.f,impact)));
        const F normal=sqrtF(hi(0.f,1.f-sq(dot(axis,V(c.forward)))));
        const F width=pixel*hi(0.f,reach)*normal;
        const F along=width/sqrtF(hi(1.e-9f,sq(atLid*(1.f/layer.R))+width*(2.f/layer.R)));
        const F split=smooth(.009f,.011f,along);
        const F amount=mask(smooth(.48f,.29f,span*(1.f/layer.R))*split
                           *smooth(.00062f,.00142f,pixel*center),stop>start);
        auto active=amount>0.f;
        if(!any(active))return false;
        Medium pair=layer;
        V displace=axis*(amount*pixel*.28867513459f*normal);
        if(layer.exposure.x||layer.exposure.y||layer.exposure.z){
            // A uniform detector coordinate and a uniform shutter time
            // form two independent intervals. Project each into the apparent
            // pressure-height differential. Conditional on that height, the
            // mean displacement has components C*n/sqrt(n.C.n), for covariance
            // C=(w*n)(w*n)' + e*e' scaled by 1/12.
            const V v=V(layer.exposure);
            const V e=v-d*dot(v,d);
            const F h=dot(axis,e);
            const F scale=1.f/sqrtF(hi(1.e-16f,sq(width)+sq(h)));
            const V lever=(axis*sq(width)+e*h)*scale;
            const F angle=amount*.28867513459f/hi(.00001f,reach);
            displace=sel(amount>0.f,lever*angle,displace);
            pair.covered=sq(amount)*hi(0.f,dot(lever,lever)-sq(width));
        }
        // The beam table is keyed on the exact foreground endpoint.
        // Shift a complete path to its own outer shell intersection.
        // A clipped ground path follows the receiver's spherical height.
        // Fade to the exact distance for elevated foregrounds.
        const F outer=ray.exit(top,span);
        const F radius2=impact+sq(center-stop);
        const F radius=sqrtF(hi(0.f,radius2));
        const F floor=smooth(Medium::shell[3],Medium::shell[1],radius-layer.R)
                     *smooth(0.f,.012f,center-stop);
        auto tilt=[&](F sign){
            V direction=sel(active,norm(d+displace*sign),d);
            F root=sel(active,-dot(layer.p,direction),center);
            V where=layer.p+direction*root;
            F r2=dot(where,where);
            Radial shell(layer.R,layer.eyeHeight,root);
            F ca=shell.root(top,r2),cb=sel(active,shell.root(low,r2),lower);
            F begin=sel(active,hi(0.f,shell.enter(top,ca)),start);
            F far=shell.exit(top,ca);
            F dist=sqrtF(hi(0.f,radius2-r2));
            F cutoff=sel(stop>outer-.00001f,far,mix(stop,root-dist,floor));
            F end=sel(active,lo(cutoff,far),stop);
            Flux r{V(0),F(1),F(0)};
            pair.column(direction,hi(begin,shell.exit(low,cb)),end,pixel,
                         r.source,r.clear,r.moment,nullptr,.00012f,amount,normal);
            inbound(pair,direction,pixel,begin,end,cb,shell,amount,normal,r);
            return r;
        };
        auto a=tilt(1.f);
        auto b=tilt(-1.f);
        q={(a.source+b.source)*.5f,(a.clear+b.clear)*.5f,(a.moment+b.moment)*.5f};
        return true;
    }
    template<bool cut> inline Flux directTrace(const Medium& base,const Camera& c,
            int x,int y,V d,F pixel,F start,F stop,F center,F lower,int interval=0){
        const int column=x/lanes;
        int offset=y*(1920/lanes)+column;
        bool hold=Aperture::valid(c);
        unsigned stamp=0,*state=nullptr;
        if(hold&&x%lanes==0&&shared&&shared->marks&&unsigned(x)<1920&&unsigned(y)<1080){
            const int band=Aperture::band(c,column,y);
            stamp=(shared->ticks[band]&0xffff0fffu)+unsigned(interval)*4096u;
            if constexpr(cut)offset+=directPlane;
            state=shared->marks.get()+offset;
            auto current=__atomic_load_n(state,__ATOMIC_ACQUIRE);
            // Once published, data stay immutable for the running render.
            // A foreground depth change on another draw cannot leak prior air.
            if(current==stamp){
                const auto& entry=shared->direct[offset];
                if(!std::memcmp(&entry.end,&stop,sizeof(F)))return entry.transfer;
                state=nullptr;
            }else if(current==busy||(current>>16&32767u)==shared->tag&&
                (current&4095u)==(stamp&4095u)){
                state=nullptr;
            }else if(!__atomic_compare_exchange_n(state,&current,busy,false,__ATOMIC_RELAXED,__ATOMIC_RELAXED)){
                state=nullptr;
            }else if(current&&shared->interval[band]&&
                     current==shared->interval[band]+unsigned(interval)*4096u){
                // We own the slot exclusively. The old transfer is
                // reusable only with the same foreground clipping depth.
                const auto& entry=shared->direct[offset];
                if(!std::memcmp(&entry.end,&stop,sizeof(F))){
                    auto result=entry.transfer;
                    __atomic_store_n(state,stamp,__ATOMIC_RELEASE);
                    return result;
                }
            }
        }
        auto integrate=[&](int packet){
            Medium layer=hold?open(base,c,packet,y):base;
            layer.exposure=Medium::travel(c);
            Flux q{V(0),F(1),F(0)};
            if constexpr(cut)layer.column<false,false,true>(d,start,stop,pixel,
                q.source,q.clear,q.moment,nullptr,.00012f,0.f,1.f,interval);
            else{
                const Radial ray(layer.R,layer.eyeHeight,center);
                if(layer.volume.fresh&&maritime::available()&&
                   pupil(layer,c,d,pixel,start,stop,center,lower,ray,q))return q;
                constexpr float low=Medium::shell[0];
                layer.column(d,hi(start,ray.exit(low,lower)),stop,pixel,q.source,q.clear,q.moment);
                inbound(layer,d,pixel,start,stop,lower,ray,F(0.f),F(1.f),q);
            }
            return q;
        };
        auto q=integrate(column);
        // A left guard can start at a negative pixel. Its surviving
        // samples all belong to physical packet zero, already selected
        // by the truncating division in column.
        if(hold&&x>=0&&(x&15)+lanes>16){
            // A worker can start its guard window in the middle of
            // an aperture. Preserve the physical time of each pixel.
            auto t=integrate(column+1);
            F f;
            for(int i=0;i<lanes;i++)f.v[i]=float((x&15)+i);
            auto tail=f>15;
            q={sel(tail,t.source,q.source),sel(tail,t.clear,q.clear),sel(tail,t.moment,q.moment)};
        }
        if(state){
            shared->direct[offset]={stop,q};
            __atomic_store_n(state,stamp,__ATOMIC_RELEASE);
        }
        return q;
    }
    inline Transfer field(const Medium& air,const Camera& c,int x,int y,V rayDirection,F pixel,F depth,F center,F base,F impact,F& refine){
        const int k=x/(nx*lanes),j=y/ny;
        plan(air,c,k,j);
        auto& a=node(air,c,k,j);auto& b=node(air,c,k+1,j);
        auto& d=node(air,c,k,j+1);auto& e=node(air,c,k+1,j+1);
        F u;alignas(64) int pick[lanes];
        for(int i=0;i<lanes;i++){
            pick[i]=(x+i)/nx-k*lanes;
            u.v[i]=(x+i)%nx*(1.f/nx);
        }
        I index;std::memcpy(&index,pick,sizeof(index));
        F v=float(y%ny)*(1.f/ny);
        auto pair=[](F l,F r,I z){
#ifdef __AVX512F__
            return F(_mm512_permutex2var_ps(l.v,z,r.v));
#else
            F p=_mm256_permutevar8x32_ps(l.v,z);
            F q=_mm256_permutevar8x32_ps(r.v,z);
            return sel(toF(z)>7,q,p);
#endif
        };
        auto interp=[&](auto f){
            F x=mix(f(a),f(d),v),y=mix(f(b),f(e),v);
            return mix(pair(x,y,index),pair(x,y,addi(index,ivec(1))),u);
        };
        auto sample=[&](auto fetch){
            return Flux{V(interp([&](Block& x){return fetch(x).source.x;}),
                          interp([&](Block& x){return fetch(x).source.y;}),
                          interp([&](Block& x){return fetch(x).source.z;})),
                          interp([&](Block& x){return fetch(x).clear;}),
                          interp([&](Block& x){return fetch(x).moment;})};
        };
        auto result=sample([](Block& b)->const Flux&{return b.result;});
        const auto cut=(depth<center)&(depth<base);
        // A 4x4 angular packet is exact for an affine continuation. At
        // a tangent very small changes in direction pass through white
        // water then clear sky. Detect these from transported extinction
        // and radiance, not camera altitude or scene-specific triggers.
        float radius=air.R;
        auto tangent=(center>0)&(depth>center)&(impact>sq(radius+0.0094000000f));
        if(any(tangent)){
            auto span=[&](auto f){
                F p=pair(f(a.result),f(b.result),index);
                F q=pair(f(a.result),f(b.result),addi(index,ivec(1)));
                F r=pair(f(d.result),f(e.result),index);
                F s=pair(f(d.result),f(e.result),addi(index,ivec(1)));
                return hi(hi(p,q),hi(r,s))-lo(lo(p,q),lo(r,s));
            };
            F opacity=span([](const Flux& u){return u.clear;});
            F signal=span([](const Flux& u){return u.source.y;});
            F cascade=hi(smooth(0.08700000f,0.31000000f,opacity),smooth(0.31000000f,0.45000000f,signal));
            F weight=mask(cascade*smooth((radius+0.0094000000f)*(radius+0.0094000000f),(radius+0.0149000000f)*(radius+0.0149000000f),impact),tangent);
            refine=weight;
        }
        if(!any(cut))return result;
        F squared=impact+sq(center-depth);
        const Radial ray(air.R,air.eyeHeight,center);
        F bottom=ray.side(Medium::shell[0],squared,depth);
        for(int i=0;i<Medium::cells;i++){
            F high=Medium::shell[i+1],low=Medium::shell[i];
            F top=ray.side(high,squared,depth);
            auto hit=cut&(bottom>0)&(sel(top>0,F(0),F(1))>0);
            if(any(hit)){
                F first=hi(0,ray.enter(high,ray.root(high,impact)));
                F last=ray.enter(low,ray.root(low,impact));
                F t=sat((depth-first)/hi(.000001f,last-first));
                auto hiFlux=sample([&](Block& b)->const Flux&{return b.prefix[i+1];});
                auto loFlux=sample([&](Block& b)->const Flux&{return b.prefix[i];});
                // Uniform-opacity segment with the pressure endpoints'
                // actual irradiance and transmission. The quadratic term
                // shifts weight toward the illuminated side in thick cells.
                F opacity=sat(1.f-loFlux.clear/hi(.000001f,hiFlux.clear));
                F w=t+t*(1-t)*opacity*(.50f+.238f*opacity);
                auto close=[&](auto previous,auto first,auto last){
                    return sel(hit,mix(first,last,w),previous);
                };
                result.source=close(result.source,hiFlux.source,loFlux.source);
                result.clear=close(result.clear,hiFlux.clear,loFlux.clear);
                result.moment=close(result.moment,hiFlux.moment,loFlux.moment);
                // A mountain or hull can cut the pressure interval before
                // the first condensate or after a dense bank. Use the actual
                // optical transfer up to that receiver whenever the omitted
                // opacity can alter its visible radiance.
                F blend=mask(smooth(0.00100000f,0.01800000f,hiFlux.clear-loFlux.clear)*
                    smooth(0.f,.009f,t)*smooth(1.f,.986f,t),hit);
                if(any(blend>0)){
                    auto exact=directTrace<true>(air,c,x,y,rayDirection,pixel,first,
                        sel(blend>0,depth,first),0,0,i+1);
                    V direct=exact.source;F transmission=exact.clear,moment=exact.moment;
                    auto finish=[&](auto prior,auto exact){
                        return sel(blend>0,sel(blend<1.f,mix(prior,exact,blend),exact),prior);
                    };
                    result.source=finish(result.source,hiFlux.source+direct*hiFlux.clear);
                    result.clear=finish(result.clear,hiFlux.clear*transmission);
                    result.moment=finish(result.moment,hiFlux.moment+moment*hiFlux.clear);
                }
            }
            bottom=top;
        }
        return result;
    }

    // A close surface, ship or spray clips the optical transfer at its
    // own true distance. Neighboring rays share only short pressure
    // integrals. All knots use the current pressure and subframe time.
    // Smoke has no hard edge: it takes the same knots on to far, each step a little longer than the one before.
    template<int far> struct Path {
        static constexpr int pitch=12,rowPitch=8,even=61,levels=even+far;
        static constexpr int block=(lanes-1-(lanes-1+pitch-1)/pitch)*pitch;
        static constexpr float step=0.0000860000f;
        static constexpr float one=0.0000390000f,two=0.0000840000f;
        static constexpr int spread=24;
        static constexpr float middle=one+two+(spread-2)*step;
        static constexpr float coarse=0.0001570000f;
        static constexpr float rim=middle+(even-spread)*coarse,growth=.05f;
        static constexpr float last=rim+coarse*far*(1.f+growth*far);
        static constexpr float knot(int i){
            return i==0?0.f:i==1?one:i<=spread?one+two+(i-2)*step:i<=even?middle+(i-spread)*coarse:rim+coarse*(i-even)*(1.f+growth*(i-even));
        }

        static_assert(block>=lanes);
        static_assert(sizeof(Flux)==5*lanes*sizeof(float));
        struct Line {
            int key=-1,ready=0;
            Flux at[levels+1];
            void extend(const Medium& air,const Camera& cam,int x0,int y,int count){
                if(key!=y){
                    key=y;ready=0;at[0]={V(0),F(1),F(0)};
                }
                if(ready>=count)return;
                float half=cam.tanHalf/cam.h;
                V row=V(cam.forward)+V(cam.up)*((cam.h-2*y*rowPitch-1)*half);
                F u;
                for(int i=0;i<lanes;i++)u.v[i]=float(1+2*(x0+i*pitch)-cam.w);
                V d=norm(row+V(cam.right)*(u*half));
                F pixel=(2.f*half)*dot(d,V(cam.forward));
                auto lamp=air.incident(d);
                const Radial ray(air.R,air.eyeHeight,-dot(air.p,d));
                auto flow=air.motion(norm(air.p));
                auto q=at[ready];
                for(int i=ready;i<count;i++){
                    if(!any(q.clear>0.000034000f)){
                        for(;i<count;i++)at[i+1]=q;
                        break;
                    }
                    const float step=i==0?one:i==1?two:i<spread?Path::step:i<even?coarse:knot(i+1)-knot(i);
                    F s=i==0?.5f*one:i==1?one+.5f*two:i<spread?one+two+(i-1.5f)*step:i<even?middle+(i-spread+.5f)*coarse:.5f*(knot(i)+knot(i+1));
                    V pos=air.p+d*s;
                    F height=ray.height(pos,s),radius=air.R+height;
                    V n=pos*(1.f/radius);
                    auto v=air.parcel(pos,height,pixel*s,F(step),flow);
                    if(!any(v.sigma>0)){
                        at[i+1]=q;
                        continue;
                    }
                    F optical=step*v.sigma;
                    F scatter=mask(q.clear*(1-sq(sq(transmit(.25f*optical)))),q.clear>0.000034000f);
                    V illumination=air.sourceAt(lamp,d,n,height,v);
                    q.source=q.source+illumination*scatter;
                    q.clear=q.clear-scatter;
                    F x=sq(optical);
                    F shift=optical/(12+x/(5+x/(28+x/(9+x/44))));
                    q.moment=q.moment+(s-step*lo(.497f,shift))*scatter;
                    at[i+1]=q;
                }
                ready=count;
            }
        };
        Line buffer[2][4096/block+2];
        void forget(){for(auto& row:buffer)for(auto& line:row)line.key=-1;}
        static inline F stride(F i){
            const F close=sel(i<1.f,F(one),sel(i<2.f,F(two),sel(i<spread,F(step),F(coarse))));
            if constexpr(far==0)return close;
            else return sel(i<even,close,coarse*(1.f+growth*(2.f*(i-even)+1.f)));
        }
        inline Flux cut(const Medium& air,const Camera& cam,int x,int y,F depth){
            depth=hi(depth,0.f);
            int k=x/block,j=y/rowPitch;
            F z=sat(depth*(1.f/one))+sat((depth-one)*(1.f/two))
                +hi(0,lo(float(spread-2),(depth-(one+two))*(1.f/step)))
                +hi(0,lo(float(even-spread),(depth-middle)*(1.f/coarse)));
            if constexpr(far>0)z=z+lo(float(far),(sqrtF(1.f+4.f*growth*hi(0.f,depth-rim)*(1.f/coarse))-1.f)*(.5f/growth));
            F iz=lo(levels-1,floorF(z));
            int bound=1;
            F col,u;
            for(int i=0;i<lanes;i++){
                bound=std::max(bound,int(iz.v[i])+1);
                int point=x+i-k*block;
                col.v[i]=float(point/pitch);
                u.v[i]=(point%pitch)*(1.f/pitch);
            }
            F v=(y%rowPitch)*(1.f/rowPitch);
            const int same=int(iz.v[0]);
            const bool flat=all(absF(iz-float(same))<.5f);
            Line& a=buffer[j&1][k];
            Line& b=buffer[1-(j&1)][k];
            a.extend(air,cam,k*block,j,bound);b.extend(air,cam,k*block,j+1,bound);
            I index=toI(col+iz*(5*lanes));
            auto field=[&](int f){
                auto along=[&](const Line& line){
                    const float* ptr=reinterpret_cast<const float*>(line.at)+f*lanes;
                    if(flat){
                        F q;
                        std::memcpy(&q,reinterpret_cast<const char*>(line.at+same)+sizeof(F)*f,sizeof(F));
#ifdef __AVX512F__
                        F p=_mm512_permutexvar_ps(toI(col),q.v);
                        F n=_mm512_permutexvar_ps(addi(toI(col),ivec(1)),q.v);
#else
                        F p=_mm256_permutevar8x32_ps(q.v,toI(col));
                        F n=_mm256_permutevar8x32_ps(q.v,addi(toI(col),ivec(1)));
#endif
                        return mix(p,n,u);
                    }
#ifdef __AVX512F__
                    F p=_mm512_i32gather_ps(index,ptr,4),q=_mm512_i32gather_ps(index,ptr+1,4);
#else
                    F p=_mm256_i32gather_ps(ptr,index,4),q=_mm256_i32gather_ps(ptr+1,index,4);
#endif
                    return mix(p,q,u);
                };
                return mix(along(a),along(b),v);
            };
            F s0=field(3),s1=field(8);
            F opacity=sat(1.f-s1/hi(1.e-6f,s0));
            F t=z-iz;
            F ratio=opacity/(2.f-opacity);
            // atanh(x) = x + x^3/3 + ... in optical coordinates.
            // Normalize at the actual end of the knot so no endpoint
            // discontinuity can remain, even on a saturated horizon.
            F z2=sq(ratio);
            F attenuation=ratio*(.5f+z2*(.16666667f+z2*(.1f+z2*(.07142857f+z2*.05555556f))));
            F p=1.f-sq(sq(transmit(t*attenuation)));
            F d=1.f-sq(sq(transmit(attenuation)));
            F w=sel(opacity<.002f,t+t*(1.f-t)*opacity*.5f,p/hi(.00001f,d));
            auto channel=[&](int f){return mix(field(f),field(f+5),w);};
            V energy(channel(0),channel(1),channel(2));
            F adjustment=(1.f-t)*w*(s0-s1)*(.5f*stride(iz));
            return {energy,mix(s0,s1,w),hi(0,channel(4)-adjustment)};
        }
    };
    using ShortPath=Path<0>;
    using LongPath=Path<90>;
    Kept<ShortPath> near;
    Kept<LongPath> veil;
    bool soft=false;      // what stands at the end of this ray is smoke
    IN_AIR void resolve(const Medium& air,const Camera& c,int x,int y,V d,F pixel,
        F start,F finish,F center,F lower,F chord,F impact,F depth,V& clouds,F& clear,F& range)
#ifdef PART_AIR
    {
        if(c.nearBody==0&&air.volume.fresh&&c.w<=4096){
            const float reach=soft?LongPath::last:ShortPath::last;
            F amount=mask(smooth(reach,reach*0.800000f,depth),
                    (finish>start)&(start<F(.0000001f)));
            if(any(amount>0.f)){
                const auto cut=[&](auto& path){if(!path)path.take();return path->cut(air,c,x,y,sel(amount>0.f,depth,F(0)));};
                auto q=soft?cut(veil):cut(near);
                if(any((amount<1.f)&(finish>start)))
                    transport(air,c,x,y,d,pixel,start,finish,center,lower,chord,impact,depth,clouds,clear,range);
                auto blend=[&](auto a,auto b){
                    return sel(amount>0.f,sel(amount<1.f,mix(a,b,amount),b),a);
                };
                clouds=blend(clouds,q.source);clear=blend(clear,q.clear);range=blend(range,q.moment);
                return;
            }
        }
        transport(air,c,x,y,d,pixel,start,finish,center,lower,chord,impact,depth,clouds,clear,range);
    }
#else
    ;
#endif

    IN_AIR void transport(const Medium& air,const Camera& c,int x,int y,V d,F pixel,
        F start,F finish,F center,F lower,F chord,F impact,F depth,V& clouds,F& clear,F& range)
#ifdef PART_AIR
    {
        const Radial ray(air.R,air.eyeHeight,center);
        F end=sel((lower>0)&(center>0),ray.enter(Medium::shell[0],lower),ray.exit(Medium::shell[Medium::cells],chord));
        F clearance=depth-end;
        F edge=absF(impact-sq(air.R+Medium::shell[0]));
        F margin=smooth(2.94f,6.1f,edge/(.000031f+2.f*air.R*hi(0,center)*pixel));
        F alternate=smooth(.001f,-.076f,center);
        F avoid=mix(margin,1.f,alternate);
        F partial=smooth(.0013f,.00384f,depth-start)*smooth(.011f,0.14000000f,center-depth);
        F clip=hi(partial,smooth(-.00024f,0.f,clearance));
        // Blend over 74 m of projected aperture. The short interval
        // selects native rays as the bilinear footprint grows past
        // the size of a lower-atmospheric eddy. Each point in the
        // overlap pays for both pressure transfers.
        F outer=smooth(0.00035600f,0.00028200f,start*pixel);
        auto active=finish>start;
        F use=mask(clip*avoid*outer,active);
        if(c.w>4096)use=0.f;
        // A ray traced for pressure coverage also resolves a steep
        // change in opacity at the tangent. Combine the two request
        // sets before marching. Preserve the two blend operations.
        F motion=0.f;
        Flux swept{V(0),F(1),F(0)};
        if(swath.strength>0.f&&air.volume.fresh&&maritime::available()){
            const F projection=dot(d,V(c.forward));
            const F delta=hi(1.e-6f,projection);
            const F q=dot(d,swath.along)/delta;
            const F distance=ray.enter(Medium::shell[5],ray.root(Medium::shell[5],impact));
            // The displacement normal to this ray is a transport
            // along the longitudinal coordinate. At the cloud deck,
            // its projected span sets the integration endpoints.
            const F width=swath.distance*(1.f-swath.shear*q)/hi(.02f,distance*delta);
            constexpr float join=Swath::joinHeight;
            const F boundary=ray.enter(join,ray.root(join,impact));
            motion=mask(swath.strength*smooth(swath.minimumWidth,swath.fullWidth,width)*smooth(122.f,94.f,width)*
                 smooth(.000356f,.000378f,pixel*start)*smooth(.028f,.045f,lower*(1.f/air.R))*
                 smooth(.000025f,.00019f,depth-boundary),active&(center>0.f)&(lower>0.f));
            if(any(motion>0.f)){
                motion=motion*swath.cover(air,c,d,width*(1.f/swath.stride));
            }
            if(any(motion>0.f)){
                swept=swath.read(air,c,d,width*(1.f/swath.stride),shared?shared->spans.get():nullptr);
                F stop=lo(end,depth);
                if(any((motion>0.f)&(stop>boundary))){
                    auto tail=directTrace<true>(air,c,x,y,d,pixel,boundary,sel(motion>0.f,stop,boundary),center,lower,1);
                    swept.source=swept.source+tail.source*swept.clear;
                    swept.moment=swept.moment+tail.moment*swept.clear;
                    swept.clear=swept.clear*tail.clear;
                }
                // An inactive foreground ray has no cloud interval.
                // Keep its incoming source and transmission intact.
                if(!any(motion<1.f)){
                    clouds=swept.source;clear=swept.clear;range=swept.moment;
                    return;
                }
            }
        }
        F refine=0;
        Flux t{V(0),F(1),F(0)};
        bool sharedPath=any(use>0);
        if(sharedPath)t=field(air,c,x,y,d,pixel,depth,center,end,impact,refine);
        auto demand=((use<1.f)|(refine>0))&(motion<1.f);
        if(any(demand&active)){
            F stop=sel(demand,finish,start);
            auto q=directTrace<false>(air,c,x,y,d,pixel,start,stop,center,lower);
            clouds=q.source;clear=q.clear;range=q.moment;
            if(any(refine>0)){
                t.source=mix(t.source,q.source,refine);
                t.clear=mix(t.clear,q.clear,refine);
                t.moment=mix(t.moment,q.moment,refine);
            }
        }
        if(any(motion>0.f)){
            auto interpolate=[&](auto a,auto b){return sel(motion>0.f,sel(motion<1.f,mix(a,b,motion),b),a);};
            clouds=interpolate(clouds,swept.source);
            clear=interpolate(clear,swept.clear);
            range=interpolate(range,swept.moment);
        }
        if(!sharedPath)return;
        auto composite=[&](auto a,auto b){
            return sel(use>0.f,sel(use<1.f,mix(a,b,use),b),a);
        };
        clouds=composite(clouds,t.source);
        clear=composite(clear,t.clear);
        range=composite(range,t.moment);
    }
#else
    ;
#endif
};


} // namespace pelagic
