#pragma once
#include "parts.hpp"
// Planet-fixed coordinates for stellar visibility. A directed light ray
// through a sphere stays in one solar meridian. A site at colatitude t
// and elevation h covers projected radius (R+h) sin(t). Sweeping those
// radii toward the pole finds blockers even over a curved horizon.
namespace shadeworld {
constexpr int edge=32,stride=edge+1,lanes=sizeof(F)/4;
constexpr int fineBits=35,coarseBits=10;
constexpr double tau=6.283185307179586476925286766559;
struct D {
    double x,y,z;
    D operator+(D q)const{return {x+q.x,y+q.y,z+q.z};}
    D operator-(D q)const{return {x-q.x,y-q.y,z-q.z};}
    D operator*(double q)const{return {x*q,y*q,z*q};}
    double scalar(D q)const{return x*q.x+y*q.y+z*q.z;}
    D cross(D q)const{return {y*q.z-z*q.y,z*q.x-x*q.z,x*q.y-y*q.x};}
    D unit()const{return *this*(1/std::sqrt(scalar(*this)+1.e-40));}
    Vec single()const{return {float(x),float(y),float(z)};}
};
inline const D launch=D{-.82f,.34f,-.085f}.unit();
inline const D disc=D{world[0].pos.x-world[2].pos.x,
                       world[0].pos.y-world[2].pos.y,world[0].pos.z-world[2].pos.z}.unit();
inline D direction(ephemeris::Vector v){return {v.x,v.y,v.z};}
// All jobs share this view onto the calling thread's bound body and
// world clock. No static aggregate inherits the first submitter's time.
struct Solar {
    D get()const{return ephemeris::enabled()?direction(ephemeris::sun().key):launch;}
    operator D()const{return get();}
    D operator+(D b)const{return get()+b;}
    D operator-(D b)const{return get()-b;}
    D operator*(double t)const{return get()*t;}
    D unit()const{return get().unit();}
    D cross(D b)const{return get().cross(b);}
    double scalar(D b)const{return get().scalar(b);}
    Vec single()const{return get().single();}
};
inline constexpr Solar solar{};
struct Orientation {
    D direction,u,v;
    explicit Orientation(D light={}):direction(light),
        u((std::abs(light.y)>.99999?D{0,0,1}:D{0,1,0}).cross(light).unit()),v(light.cross(u)){}
};
inline D limb(D k){return (disc+(k-disc*disc.scalar(k))*.273).unit();}
inline const Orientation& illumination(int id){
    // Exact vertex, facet and material directions. Pelagos and Cinder
    // are tidally locked but the bright limb follows the binary phase.
    static const D amber=D{sunDir.x,sunDir.y,sunDir.z}.unit();
    static const Orientation axes[]={Orientation(launch),Orientation(amber),Orientation(limb(launch))};
    if(!ephemeris::enabled())return axes[id];
    struct Basis {int body=-2;double time=0;Orientation lights[3];};
    static thread_local Basis memo;
    const double date=ephemeris::solarTime();
    if(memo.body!=ephemeris::body()||memo.time!=date){
        const auto& light=ephemeris::sun();
        D primary=direction(light.key);
        memo.lights[0]=Orientation(primary);
        memo.lights[1]=Orientation(direction(light.amber));
        memo.lights[2]=Orientation(limb(primary));
        memo.body=ephemeris::body();memo.time=date;
    }
    return memo.lights[id];
}
// The emitter meridians drift over the planetary surface as each body
// turns. Integrate both bounding directions on fixed world time knots.
// A receiver blends their finite-disk visibilities, never page indices,
// so camera motion and a crossing of a time knot are both continuous.
inline double interval(int body,int emitter){
    return emitter==2?4.:body==3?0.5:0.125;
}
struct Epoch {int64_t tick;float fraction;};
inline Epoch epoch(int body,int emitter){
    double t=ephemeris::solarTime()/interval(body,emitter);
    double a=std::floor(t);
    return {int64_t(a),float(t-a)};
}
// Ground sections have a slower, integer-nested epoch. Optical
// projection remains a continuous function of both stellar directions.
inline constexpr int sections=8;
inline int reliefStride(int body){
    // Longer openings for this meridional envelope alone. Plumes and
    // individual ejecta continue to use full-rate solar positions.
    return body==4?8:4;
}
inline int poleSlot(int body,int emitter,int64_t tick){
    int plane=int(tick&1);
    if(body!=0&&!emitter){
        int count=reliefStride(body);
        if(tick&(count-1))plane+=2;
        else plane=int((tick/count)&1);
    }
    if(body==0&&emitter==0){
        // Keep adjacent anchors of either resolution out of the
        // other's memoization slot, including their common endpoints.
        plane=(tick&(sections-1))?4+plane:int((tick/sections)&3);
    }
    return body+emitter*5+plane*15;
}
inline const Orientation& sourcePole(int body,int emitter,int64_t tick){
    if(!ephemeris::enabled())return illumination(emitter);
    struct Pole {int64_t tick=INT64_MIN;Orientation axis;};
    static thread_local Pole poles[90];
    auto& p=poles[poleSlot(body,emitter,tick)];
    if(p.tick!=tick){
        // The integer knot already names a solar date. Its geometry
        // must agree for all observers, simulation times and rates.
        auto light=ephemeris::atSolar(body,tick*interval(body,emitter));
        D primary=direction(light.key);
        p.axis=Orientation(emitter==2?limb(primary):emitter==1?direction(light.amber):primary);
        p.tick=tick;
    }
    return p.axis;
}
inline float sourceRadius(int emitter=0){
    if(emitter==2)return .234f;
    if(!ephemeris::enabled())return emitter==1?.0029f:.0055f;
    return float(emitter==1?ephemeris::sun().amberAngle:ephemeris::sun().mainAngle);
}
// Quadrature and material code use linear energy. Most authored
// botanical colors use the square root of that quantity.
inline float watts(){return float(ephemeris::sun().mainFlux);}
inline float companion(){return float(ephemeris::sun().amberFlux);}
inline float displayGain(){return std::sqrt(watts());}
struct Lighting {F vis=1,open=1,hit=0;};
inline Lighting blend(Lighting x,Lighting y,F t){
    return {mix(x.vis,y.vis,t),mix(x.open,y.open,t),mix(x.hit,y.hit,t)};
}
inline F load(const float* p){return _mm512_loadu_ps(p);}
inline void store(float* p,F f){_mm512_storeu_ps(p,f.v);}
// The sky page carries two quantities. Direct visibility is evaluated
// separately at the receiver. Keep all 24 exact integer bits in this
// float for the recursively interpolated sky and reflected irradiance.
// A one-byte bounce step becomes a broad edge after the material's root.
inline F packSky(F open,F returned){
    I a=toI(sat(open)*1023.f+.5f),b=toI(sat(returned)*16383.f+.5f);
    return toF(addi(muli(a,16384),b));
}
inline Lighting unpackSky(F value){
    I q=toI(value);
    return {0,toF(shr(q,14))*(1.f/1023.f),toF(shr(muli(q,262144),18))*(1.f/16383.f)};
}
inline Lighting lookup(const float* page,F x,F y){
    F a=lo(edge-1,floorF(x)),b=lo(edge-1,floorF(y));
    F first=a+b*stride;
    auto row=[&](F cell){
        return blend(unpackSky(Horizon::gather(page,cell)),unpackSky(Horizon::gather(page,cell+1)),x-a);
    };
    return blend(row(first),row(first+stride),y-b);
}
struct Address {
    int x,y,bits,id,emitter=0;
    int64_t tick=0;
    bool operator==(const Address& q)const{
        return x==q.x&&y==q.y&&bits==q.bits&&id==q.id&&emitter==q.emitter&&tick==q.tick;
    }
    Address parent()const{return {x>>1,y>>1,bits-1,id,emitter,tick};}
    unsigned hash()const{
        unsigned a=uint32_t(x)*0x9e3779b9u+uint32_t(y)*0x85ebca6bu+
            (uint32_t(bits)*5+uint32_t(id))*0x165667b1u+uint32_t(emitter)*0xd77b5c29u+uint32_t(tick)*0x92853f4bu;
        a=(a^(a>>16))*0x7feb352du;
        return a^(a>>16);
    }
};
struct Page {
    Address address;
    // Each child consumes just one quadrant of a parent. Publish
    // quadrants separately, retaining the shared 16-column SIMD
    // apron and the 23-row meridional band across partial builds.
    std::atomic<unsigned> ready{0};
    std::mutex filling;
    std::unique_ptr<float[]> overlap;
    double origin=0;
    float bedshade[stride*stride],ceiling[stride*stride],reach[stride*stride],far[stride*stride],span[stride*stride],sky[stride*stride];
    explicit Page(Address where):address(where){}
    bool complete(unsigned section)const{
        return (ready.load(std::memory_order_acquire)&section)==section;
    }
    void build(unsigned section);
};

inline F interpolate(const float* page,F x,F y){
    F a=lo(edge-1,floorF(x)),b=lo(edge-1,floorF(y));
    F first=a+b*stride;
    auto row=[&](F cell){
        return mix(Horizon::gather(page,cell),Horizon::gather(page,cell+1),x-a);
    };
    return mix(row(first),row(first+stride),y-b);
}
struct Deflection{
    F scale=1,rise=0,east=0;
};
inline const bool grainAperture=[](){
    const char* value="1";
    return value&&*value=='1';
}();
// Some receivers use only one channel. They still address and filter
// the same pages and do not alter how a page is built or shared.
enum class Channel {both,beam,sky};
inline Lighting samplePagePart(Channel part,const Page* page,F x,F y,F sine,F h,double elevation,float pitch,const Deflection* motion=nullptr,unsigned piece=15,F receiver2=0.f,F film=0.f){
    F u0=lo(edge-1,floorF(x)),v0=lo(edge-1,floorF(y));
    F fx=x-u0,fy=y-v0,at=u0+v0*stride;
    struct Quad{F a,b,c,d;};
#ifdef __AVX512F__
    // Nearby lanes often share a 4 by 4 stencil. Clamp the predicted
    // window to the published rectangle before forming any pointers.
    // A lane outside it sends the entire packet to ordinary gathers.
    // Both halves of a page own coordinates 16 and 17 at their seam.
    int sx=std::clamp(int(u0.v[lanes/2])-1,(piece&5)?0:16,(piece&10)?29:14);
    int sy=std::clamp(int(v0.v[lanes/2])-1,(piece&3)?0:16,(piece&12)?29:14);
    F du=u0-float(sx),dv=v0-float(sy);
    bool square=!any(hi(absF(du-1),absF(dv-1))>1.f);
    const I pin=toI(du+dv*4),one=toI(F(1)),four=toI(F(4)),five=toI(F(5));
    auto window=[&](const float* plane){
        const float* p=plane+sx+stride*sy;
        __m512 tile=_mm512_castps128_ps512(_mm_loadu_ps(p));
        tile=_mm512_insertf32x4(tile,_mm_loadu_ps(p+stride),1);
        tile=_mm512_insertf32x4(tile,_mm_loadu_ps(p+2*stride),2);
        tile=_mm512_insertf32x4(tile,_mm_loadu_ps(p+3*stride),3);
        return tile;
    };
    auto pick=[&](__m512 tile){
        auto fetch=[&](I ix){return F(_mm512_permutexvar_ps(ix,tile));};
        return Quad{fetch(pin),fetch(addi(pin,one)),fetch(addi(pin,four)),fetch(addi(pin,five))};
    };
    // Only the dimension outside the square can need extension.
    // Wide and tall windows share the same upper and lower halves.
    int px=sx,py=sy;
    int row=0;
    I origin=pin;
    if(!square){
        if(!any(absF(dv-1)>1.f)){
            px=std::clamp(int(u0.v[lanes/2])-3,(piece&5)?0:16,(piece&10)?25:10);
            F col=u0-float(px);
            if(!any(absF(col-3)>3.f)){
                row=8;
                origin=toI(col+8.f*dv);
            }
        }else if(!any(absF(du-1)>1.f)){
            py=std::clamp(int(v0.v[lanes/2])-3,(piece&3)?0:16,(piece&12)?25:10);
            F line=v0-float(py);
            if(!any(absF(line-3)>3.f)){
                row=4;
                origin=toI(du+4.f*line);
            }
        }
    }
    auto extended=[&](const float* plane){
        const float* p=plane+px+stride*py;
        const int half=row==8?4:stride;
        const int step=row==8?stride:stride*2;
        auto loadRows=[&](const float* q){
            __m512 values=_mm512_castps128_ps512(_mm_loadu_ps(q));
            values=_mm512_insertf32x4(values,_mm_loadu_ps(q+half),1);
            values=_mm512_insertf32x4(values,_mm_loadu_ps(q+step),2);
            return _mm512_insertf32x4(values,_mm_loadu_ps(q+step+half),3);
        };
        auto a=loadRows(p),b=loadRows(p+2*step);
        auto cell=[&](int i){return F(_mm512_permutex2var_ps(a,addi(origin,ivec(i)),b));};
        return Quad{cell(0),cell(1),cell(row),cell(row+1)};
    };
#else
    // AVX2. Two adjacent pairs share the middle row. A 4 by 3
    // footprint allows both bilinear pairs one eight-lane shuffle
    // each. The bounds include only the requested published region.
    int sx=std::clamp(int(u0.v[lanes/2])-1,(piece&5)?0:16,(piece&10)?29:14);
    int sy=std::clamp(int(y.v[lanes/2]-.5f),(piece&3)?0:16,(piece&12)?30:15);
    F du=u0-float(sx),dv=v0-float(sy);
    bool square=!any(hi(absF(du-1),absF(dv-.5f))>1.f);
    const I pin=toI(du+dv*4),one=toI(F(1));
    struct Patch {__m512 top,bottom;};
    auto window=[&](const float* plane){
        const float* p=plane+sx+stride*sy;
        __m128 common=_mm_loadu_ps(p+stride);
        return Patch{_mm512_insertf128_ps(_mm512_castps128_ps256(_mm_loadu_ps(p)),common,1),
                     _mm512_insertf128_ps(_mm512_castps128_ps256(common),_mm_loadu_ps(p+2*stride),1)};
    };
    auto pick=[&](Patch a){
        auto fetch=[&](__m512 q,I ix){return F(_mm512_permutevar8x32_ps(q,ix));};
        return Quad{fetch(a.top,pin),fetch(a.top,addi(pin,one)),
                    fetch(a.bottom,pin),fetch(a.bottom,addi(pin,one))};
    };
#endif
    auto corner=[&](const float* plane){
        if(square)return pick(window(plane));
#ifdef __AVX512F__
        if(row)return extended(plane);
        // Take each horizontal neighbor pair as a single 8-byte load.
        // Clipping ensures that the second element is in the same row.
        I indices=toI(at);
        auto low=_mm512_extracti32x8_epi32(indices,0);
        auto high=_mm512_extracti32x8_epi32(indices,1);
        const I even=_mm512_setr_epi32(0,2,4,6,8,10,12,14,16,18,20,22,24,26,28,30);
        const I odd=addi(even,ivec(1));
        auto pair=[&](const float* row,F& a,F& b){
            auto u=_mm512_i32gather_epi64(low,row,4);
            auto v=_mm512_i32gather_epi64(high,row,4);
            a=F(_mm512_castsi512_ps(_mm512_permutex2var_epi32(u,even,v)));
            b=F(_mm512_castsi512_ps(_mm512_permutex2var_epi32(u,odd,v)));
        };
        Quad result;
        pair(plane,result.a,result.b);
        pair(plane+stride,result.c,result.d);
        return result;
#else
        return Quad{Horizon::gather(plane,at),Horizon::gather(plane,at+1),
                    Horizon::gather(plane,at+stride),Horizon::gather(plane,at+stride+1)};
#endif
    };
    auto weight=[&](Quad q){
        return mix(mix(q.a,q.b,fx),mix(q.c,q.d,fx),fy);
    };
    auto apply=[&](const float* plane){return weight(corner(plane));};
    Lighting sample;
    if(part!=Channel::beam){
        auto sky=[](F value){Lighting e=unpackSky(value);e.vis=1;return e;};
        if(square){
#ifdef __AVX512F__
            const auto energy=sky(F(window(page->sky)));
            sample.open=weight(pick(energy.open.v));
            sample.hit=weight(pick(energy.hit.v));
#else
            auto patch=window(page->sky);
            const auto a=sky(F(patch.top)),b=sky(F(patch.bottom));
            sample.open=weight(pick({a.open.v,b.open.v}));
            sample.hit=weight(pick({a.hit.v,b.hit.v}));
#endif
        }else{
            const Quad colors=corner(page->sky);
            sample=blend(blend(sky(colors.a),sky(colors.b),fx),blend(sky(colors.c),sky(colors.d),fx),fy);
        }
        if(part==Channel::sky)return sample;
    }
    F cap=apply(page->ceiling);
    F length=apply(page->reach);
    F proj=(h+float(elevation-page->origin))*sine;
    // A close occluder shares the receiver's unresolved relief.
    // Cancel their common projected-height offset at contact. A
    // detached crest retains its own world-space projection.
    F common=.63f*smooth(4.7f*pitch,1.75f*pitch,length);
    // The solar map stores the still pressure head. The crossing
    // above moves with brook::surge. On the first cell the mapped
    // blocker is the same surface, shifted by a correlated amount.
    // For independent cubic interpolation knots, integrating the
    // product of offset basis functions gives the covariance below.
    // Weight the two carriers by the variance of their heights.
    if(any((film>0.f)&(length<2.5f*pitch))){
        auto pressure=[&](float k){
            F x=lo(1.f,k*length),z=sq(x);
            F inner=1.f+z*(1.f/52.f)*(-84.f+z*(70.f+x*(-21.f+x*(-14.f+6.f*x))));
            F a=sat(2.f-k*length),u=sq(a);
            F tail=a*sq(u)*(1.f/52.f)*(21.f+a*(-14.f+2.f*a));
            return sel(length*k>1.f,tail,inner);
        };
        F low=pressure(float(1./wavelength[11]));
        F high=pressure(float(1./wavelength[12]));
        constexpr float slow=.0317f*.0317f,fast=.0095f*.0095f;
        F same=film*mix(low,high,fast/(slow+fast))*smooth(2.5f*pitch,1.25f*pitch,length);
        common=common+(1.f-common)*same;
    }
    if(any(common>0.f)){
        F base=apply(page->bedshade)*sine;
        cap=cap+common*(proj-base);
    }
    // A stellar disk subtends a fixed angle at a receiver. Convert the
    // stored meridional arc length to light-path length, then project
    // the half angle onto the caster plane.
    // For a projected gap g measured along the reference meridian,
    // a change in solar elevation gives
    // g' = g sin(theta')/sin(theta)
    //    + walk (cos(theta') - cos(theta) sin(theta')/sin(theta)).
    // walk is the distance to the dominant blocking facet in metres.
    F separation=proj-cap;
    if(motion){
        separation=separation*motion->scale+length*motion->rise;
        sine=sine*motion->scale;
    }
    float size=sourceRadius(page->address.emitter);
    // The projected depth of a millimetre-scale receiver can differ
    // slightly across origins. Bound sensitivity at grazing contacts.
    const float nominal=(page->address.id==0?.0026f:.000728f)*.71f;
    // At fine scales a fixed allowance can eclipse a clear grain. Bound
    // the origin term by the pressure footprint used in Page::build.
    // The disk radius and the actual receiver extent remain independent.
    const float tolerance=grainAperture?std::min(nominal,.154f*pitch):nominal;
    // 0.0198 exceeds hypot(0.01679,0.01022). The triangle inequality
    // bounds width by this terrain term plus tolerance and apparent
    // radius. Move the positive divisor to the left, retaining a 0.1%
    // margin for rounding and avoiding the divide on a saturated packet.
    // Once every endpoint saturates, its circular segment is exactly 0 or 1.
    F gap=separation-.0057f*pitch;
    F magnitude=absF(gap);
    // A receiving volume can span both sides of this horizon even
    // if the disk as seen from its centre is completely eclipsed.
    if(!any(receiver2>0.f)&&all(hi(.23f,sine)*(magnitude-(.0198f*pitch+1.001f*tolerance))>absF(1.001f*size*length))){
        sample.vis=sel(gap>0.f,1.f,0.f);
        return sample;
    }
    F radius=size*length/hi(.23f,sine);
    F width=sqrtF(sq(.01679f*pitch*smooth(10.f*pitch,pitch,length))+sq(.01022f*pitch)+sq(radius)+sq(tolerance)+receiver2);
    // Uniform circular disk above a linear horizon. The polynomial
    // area deviates by under .00166 from the exact circular segment.
    F p=hi(-1,lo(1,gap/width));
    F u=sq(p);
    sample.vis=.5f+p*(.5f+(1-u)*(.13293457f+.05236816f*u));
    return sample;
}
inline Lighting samplePage(const Page* page,F x,F y,F sine,F h,double elevation,float pitch,const Deflection* motion=nullptr,unsigned piece=15,F receiver2=0.f,F film=0.f){
    return samplePagePart(Channel::both,page,x,y,sine,h,elevation,pitch,motion,piece,receiver2,film);
}
#ifdef UMBRA_PROFILE
inline std::atomic<uint64_t> created{0},hits{0},loaded{0};
#endif
// Each immutable page belongs to one light knot, independent of the camera.
// Readers keep a shared reference while a bounded bucket may evict it.
struct ReadyPage {std::shared_ptr<Page> p;};
// How far the running query steps from one light knot to the next. Zero on
// the thread that prepares pages, so that no chain of requests can run on.
inline thread_local int64_t stepAhead=0;
inline void foresee(Address next,unsigned section);
IN_GROUND const Page* loadPage(const Address& a,unsigned section,unsigned h,ReadyPage& local)
#ifdef PART_GROUND
{
    struct Slot {std::shared_ptr<Page> p;uint64_t used=0;};
    struct Bucket {std::mutex guard;uint64_t stamp=0;Slot items[24];};
    static Bucket buckets[2048];
    static const unsigned bucketMask=[](){
        const char* text=std::getenv("PERI_SHADOW_LOG");
        return (128u<<std::clamp(text?std::atoi(text):0,0,4))-1;
    }();
    auto& set=buckets[(h>>12)&bucketMask];
    std::shared_ptr<Page> chosen;
    {
        std::lock_guard<std::mutex> hold(set.guard);
        Slot* next=&set.items[0];
        for(auto& q:set.items){
            if(q.p&&q.p->address==a){next=&q;break;}
            if(q.used<next->used)next=&q;
        }
        next->used=++set.stamp;
        if(!next->p||!(next->p->address==a))
            next->p=std::make_shared<Page>(a);
        chosen=next->p;
    }
    if(!chosen->complete(section))chosen->build(section);
    local.p=std::move(chosen);
    // The two coarsest levels carry the light a globe throws on a hull.
    if(stepAhead&&a.bits<=coarseBits+1){
        Address next=a;next.tick+=stepAhead;
        foresee(next,section);
    }
    return local.p.get();
}
#else
;
#endif
__attribute__((always_inline)) inline const Page* acquire(Address a,unsigned section=15){
    static thread_local ReadyPage hot[128];
    const unsigned h=a.hash();
    auto& local=hot[h&127u];
    const auto* page=local.p.get();
    if(page&&page->address==a&&page->complete(section))return page;
    return loadPage(a,section,h,local);
}
// Each child row visits its parent's half-grid in ascending order.
// Clamp the contiguous input block to the published quadrant, including
// the common columns 16 and 17. A row spans at most lanes/2+2 taps.
struct ParentWindow {
    int column;
    I left,right;
    F across;
    ParentWindow(int offset,F packet) {
        static_assert((lanes==8||lanes==16)&&stride==33);
        column=std::min(offset>>1,(offset<32?18:33)-lanes);
        F u=(packet+float(offset))*.5f;
        F i=lo(edge-1,floorF(u));
        left=toI(i-float(column));
        right=addi(left,ivec(1));
        across=u-i;
    }
    F along(F row)const{
#ifdef __AVX512F__
        F a=_mm512_permutexvar_ps(left,row.v);
        F b=_mm512_permutexvar_ps(right,row.v);
#else
        F a=_mm512_permutevar8x32_ps(row.v,left);
        F b=_mm512_permutevar8x32_ps(row.v,right);
#endif
        return mix(a,b,across);
    }
    struct Sample {F open,hit,crest,span;};
    Sample read(const Page& page,int offset)const{
        int row=std::min(edge-1,offset>>1);
        F t=float(offset)*.5f-float(row);
        int start=row*stride+column;
        auto pair=[&](F a,F b){return mix(along(a),along(b),t);};
        auto interpolate=[&](const float* p){
            return pair(load(p+start),load(p+start+stride));
        };
        auto low=unpackSky(load(page.sky+start));
        auto high=unpackSky(load(page.sky+start+stride));
        return {pair(low.open,high.open),pair(low.hit,high.hit),
                interpolate(page.far),interpolate(page.span)};
    }
};

// Count first publications on this worker, including every ancestor.
inline thread_local unsigned opened=0;
inline void Page::build(unsigned section){
    static const bool chain=[](){
        const char* raw="1";
        return raw&&raw[0]=='1'&&!raw[1];
    }();
    auto parent=[&]()->const Page*{
        if(address.bits<=coarseBits)return nullptr;
        return acquire(address.parent(),1u<<((address.x&1)+2*(address.y&1)));
    };
    // Parent and child relief are independent until the final horizon
    // merge. If this level is busy, advance the next coarser one before
    // waiting. Both the writer and helpers follow strictly decreasing
    // levels. A helper releases its coarser lock before waiting here.
    std::unique_lock<std::mutex> hold(filling,std::defer_lock);
    if(!chain)hold.lock();
    else if(!hold.try_lock()){
        parent();
        hold.lock();
    }
    const unsigned done=ready.load(std::memory_order_relaxed);
    if((done&section)==section)return;
    unsigned add=section&~done;
    // Prepare the smallest rectangular span. Neighbouring sections
    // share rows/columns 16,17 where a gather can use the next point.
    // Once published those overlapping values may never be rewritten.
    unsigned xparts=((add&5)?5:0)|((add&10)?10:0);
    unsigned yparts=((add&3)?3:0)|((add&12)?12:0);
    unsigned completed=done|(xparts&yparts);
    int left=(xparts&5)?0:16,right=(xparts&10)?32:17;
    int x0=left,x1=right==17?32:48;
    if(!done)++opened;
    // At y=16 a bilinear sample also reads 17 even though the second
    // row has zero weight. Leave no uninitialized gather lanes.
    const int first=(yparts&3)?0:16;
    const int last=(yparts&12)?edge:17;
#ifdef UMBRA_PROFILE
    if(!done)++created;
#endif
    const Page* base=chain?nullptr:parent();
    constexpr int width=48,height=64,ox=7,oy=23;
    constexpr int half=edge/2;
    // A page asks for its parent, up to 26 levels inside each other. So what a level works on lies on the heap: on the stack it filled the 4 MB of a thread.
    struct Work {alignas(64) float h[width*height],irradiance[width*height];Frame local;};
    const std::unique_ptr<Work> work(new Work);
    float *const h=work->h,*const irradiance=work->irradiance;
    const int id=address.id;
    const auto& pole=sourcePole(id,address.emitter,address.tick);
    const auto& solar=pole.direction;
    const auto& axisA=pole.u;
    const auto& axisB=pole.v;
    const double r=planets[id][0]*1.e6;
    const double delta=std::ldexp(tau,-address.bits),pitch=r*delta;
    const double phi=(int64_t(address.x)*edge+half)*delta;
    const double theta=(int64_t(address.y)*edge+half)*delta;
    const double cp=std::cos(phi),sp=std::sin(phi),ct=std::cos(theta),st=std::sin(theta);
    D meridian=axisA*cp+axisB*sp,east=axisA*(-sp)+axisB*cp;
    D origin=solar*ct+meridian*st,south=meridian*ct-solar*st;
    Frame& local=work->local;
    // Ground farther than the local channel resolution samples the
    // envelope of the valley. Initialize outside the hydraulic shell
    // so distant pages never solve river tiles finer than their pitch.
    const double shell=id==0&&pitch>32.0?planets[0][0]+.031:1.;
    local.init(id,origin.x*shell,origin.y*shell,origin.z*shell);
    // Incision follows the slope of the long waves. A linear chart freezes
    // that slope at its centre, giving the same knot different elevations
    // on adjacent pages. Carry the camera's curvature on the ground survey.
    if(id==0&&pitch<=32.)local.calibrate(origin.x*shell,origin.y*shell,origin.z*shell);
    // A broad octave tends to stay inside the page centre's cube.
    // The sample still checks the seed and every lane's three coordinates.
    for(auto& layer:local.layers){
        if(layer.wavelengthMeters<float(pitch)*64.f)break;
        layer.prepareCorners();
    }
    if(!done)this->origin=local.scalarHeight*1.e6;
    const float reciprocal=float(1./pitch);
    double sine[height],cosine[height];
    alignas(64) float px[width],py[width],pz[width];
    for(int col=0;col<width;col++){
        double x=(col-ox-half)*delta;
        D dp=(meridian*(std::cos(x)-1.)+east*std::sin(x))*r;
        px[col]=float(dp.x);py[col]=float(dp.y);pz[col]=float(dp.z);
    }
    constexpr int apron=16; // inclusive overlap rows 16 through 46
    constexpr int front=oy+17+6;
    if(!done&&completed!=15u)overlap.reset(new float[height*width]);
    for(int row=first;row<=oy+last+6;row++){
        double y=(row-oy-half)*delta;
        double u=sine[row]=std::sin(theta+y);
        cosine[row]=std::cos(theta+y);
        const int north=row<=front?3:0,southHalf=row>=apron?12:0;
        const int available=done&(north|southHalf);
        D dp=(origin*(std::cos(y)-1.)+south*std::sin(y))*r;
        for(int col=x0;col<x1;col+=lanes){
            if(available&((col<32?5:0)|(col>=16?10:0))){
                store(h+row*width+col,load(overlap.get()+row*width+col));
                continue;
            }
            V offset(load(px+col),load(py+col),load(pz+col));
            V p=V(dp.single())+offset*float(u);
            F altitude=evaluate<false>(local,p,len(p),F(float(pitch*0.154))).bed;
            store(h+row*width+col,altitude);
            if(completed!=15u)store(overlap.get()+row*width+col,altitude);
        }
    }
    // Finite differences of the same relief estimate the direct diffuse
    // irradiance that neighbouring walls can return to the receiver.
    if(completed==15u)overlap.reset();
    for(int row=oy+first-5;row<=oy+last+5;row++){
        float sinT=float(sine[row]),cosT=float(cosine[row]);
        float invEast=.5f*reciprocal/std::max(.125f,std::abs(sinT));
        for(int col=x0+1;col<x1-1;col+=lanes){
            int x=std::min(col,x1-1-lanes);
            auto* p=h+row*width+x;
            F du=(load(p+1)-load(p-1))*invEast;
            F dv=(load(p+width)-load(p-width))*(.5f*reciprocal);
            F e=sat((cosT+sinT*dv)/sqrtF(1+sq(du)+sq(dv)));
            store(irradiance+row*width+x,e);
        }
    }
    // Acquire the exact same quadrant only when its values are
    // needed. No further page lookups precede the merge.
    if(chain)base=parent();
    alignas(64) float packet[lanes];
    for(int i=0;i<lanes;i++)packet[i]=float(i);
    for(int y=first;y<=last;y++){
        int row=oy+y;
        float eastPitch=float(pitch*std::max(.125,std::abs(sine[row])));
        float bias[24],slope[24];
        for(int j=1;j<=23;j++){
            bias[j]=float((sine[row-j]-sine[row])*(r+this->origin));
            slope[j]=float(sine[row-j]);
        }
        const int stable=done&((y<=17?3:0)|(y>=16?12:0));
        int begin=(stable&5)?18:left;
        int end=(stable&10)?15:right;
        if(begin>end)continue;
        int originX=std::min(begin,stride-lanes);
        for(int ix=originX;ix<=end;ix+=lanes){
            int x=std::max(left,std::min(ix,right+1-lanes));
            const int pos=row*width+ox+x;
            const float* centre=h+pos;
            F bed=load(centre);
            F first=-1.e15f,outer=-1.e15f,nearT=0,farT=0;
            for(int j=1;j<=23;j++){
                F gap=load(centre-j*width)*slope[j]+bias[j];
                if(j>=10){
                    farT=sel(gap>outer,float(j*pitch),farT);
                    outer=hi(outer,gap);
                }else{
                    nearT=sel(gap>first,float(j*pitch),nearT);
                    first=hi(first,gap);
                }
            }
            F opening=0,returning=0;
            auto walls=[&](int step,float distance){
                F fall=load(centre+step)-bed;
                F rise=load(centre-step)-bed;
                F opposing=hi(0,(fall+rise)*(.5f/distance));
                F loss=sq(opposing)/(1+sq(opposing));
                F towards=sat(.5f+(fall-rise)*(.43f/distance));
                F radiance=mix(load(irradiance+pos-step),load(irradiance+pos+step),towards);
                opening=opening+loss;
                returning=returning+radiance*loss;
            };
            // Opposite directions cancel exactly on a sloping plane.
            walls(5,eastPitch*5);
            walls(5*width,float(pitch)*5);
            float diagonal=float(std::sqrt(pitch*pitch+eastPitch*eastPitch))*4;
            walls(4*width+4,diagonal);
            walls(4*width-4,diagonal);
            F occ=opening*.25f;
            F bounce=returning*.25f;
            if(base){
                ParentWindow window(x+(address.x&1)*edge,load(packet));
                auto parent=window.read(*base,y+(address.y&1)*edge);
                F cap=parent.crest+float((base->origin-this->origin)*sine[row]);
                F range=parent.span;
                farT=sel(cap>outer,range,farT);
                outer=hi(outer,cap);
                F existing=1-parent.open;
                F addition=occ*(1-existing);
                bounce=parent.hit+sq(1-existing)*bounce;
                occ=existing+addition;
            }
            F cover=1-sat(occ);
            int point=y*stride+x;
            auto send=[&](float* dest,F value){
                if(x>=begin&&x+lanes-1<=end){store(dest+point,value);return;}
                alignas(64) float local[lanes];
                store(local,value);
                int start=std::max(0,begin-x),stop=std::min(lanes,end-x+1);
                for(int u=start;u<stop;u++)dest[point+u]=local[u];
            };
            send(bedshade,bed);
            send(far,outer);
            send(span,farT);
            send(ceiling,hi(first,outer));
            send(reach,sel(first>outer,nearT,farT));
            send(sky,packSky(cover,bounce));
        }
    }
    ready.store(completed,std::memory_order_release);
}

// A page is a function of its address alone: body, tile, level, star and the
// knot of solar time. No camera, weather or clock enters it. So one thread can
// make the pages of the next knot while those of this one are in use, with the
// very same values. A request is a guess and nothing else: a page that nobody
// asked for in time, or that was thrown out again, is built by its reader.
struct Foresight {
    struct Request {Address page;unsigned section=0;};
    static constexpr unsigned remembered=1024,waiting=256;
    std::mutex guard;
    std::condition_variable wake;
    std::deque<Request> list;
    Request known[remembered]{};
    bool over=false;
    std::thread worker;
    inline static std::atomic<Foresight*> started{nullptr};
    // Called by peri_civ_shutdown() while every store is still alive. The
    // atexit below only serves an exit() from a thread other than main.
    static void shutdown(){
        if(auto* q=started.load()){
            {std::lock_guard<std::mutex> hold(q->guard);q->over=true;q->list.clear();}
            q->wake.notify_all();
            if(q->worker.joinable())q->worker.join();
        }
    }
    static Foresight& get(){
        static auto* all=[](){
            auto* q=new Foresight;
            q->worker=std::thread([q]{q->work();});
            started.store(q);
            std::atexit(&Foresight::shutdown);
            return q;
        }();
        return *all;
    }
    void ask(const Address& page,unsigned section){
        {
            std::lock_guard<std::mutex> hold(guard);
            if(over)return;
            auto& slot=known[page.hash()&(remembered-1)];
            if(slot.section&&slot.page==page){
                if((slot.section&section)==section)return;
                slot.section|=section;
            }else slot={page,section};
            // A racing clock leaves the oldest guesses behind.
            if(list.size()>=waiting)list.pop_front();
            list.push_back({page,section});
        }
        wake.notify_one();
    }
    void work(){
        pthread_setname_np(pthread_self(),"shade-ahead");
        for(;;){
            Request q;
            {
                std::unique_lock<std::mutex> hold(guard);
                wake.wait(hold,[&]{return over||!list.empty();});
                if(over)return;
                q=list.back();list.pop_back();
            }
            acquire(q.page,q.section);
        }
    }
};
__attribute__((noinline)) inline void foresee(Address next,unsigned section){
    Foresight::get().ask(next,section);
}

// The camera-relative chart preserves submillimetre local differences
// without asking float SIMD to store a full planetary position.
// Full grazing transitions from full width to quarter width. Snap
// the joining plateau to the finest required octave, so enlarging
// a pixel can never select finer ground relief along the way.
inline bool orderedPitch(){
    static const bool enabled=[](){
        const char* s="1";
        return s&&s[0]=='1'&&!s[1];
    }();
    return enabled;
}
inline float grazingPitch(const Frame& f){
    // The former 29..72.5 mm smooth ramp reaches a minimum at
    // 17.935368 mm in width units. Round down to a world pitch.
    const float units=float(std::ldexp(1.,fineBits)/(double(f.r)*tau));
    float cells=.01793536f*(f.id==0?6.750f:8.f)*units;
    uint32_t bits;
    __builtin_memcpy(&bits,&cells,sizeof(bits));
    bits&=0x7f800000u;
    __builtin_memcpy(&cells,&bits,sizeof(bits));
    return cells/units;
}
struct Align {int tileX,tileY;float offsetX,offsetY,reciprocal,pitch;};

// The distance gate represents resolvable pressure detail on the ground.
// A narrower detector footprint can still resolve that detail in orbit.
// Keep geometry, source angles, world keys and physical distances unchanged.
inline float shadowScale(const Frame& f){
    static const bool optical=[](){
        const char* s="1";
        return s&&s[0]=='1'&&!s[1];
    }();
    return optical||Frame::byPixel()?std::min(1.f,f.pixelScale()):1.f;
}

struct Chart {
    double x=0,y=0,z=0;
    int world=-1;
    int64_t tick=0;
    Vec across{},meridian{},pole{};
    float fade=0;
    float sint=0,cost=0,radius=1;
    Align levels[fineBits+1];
    D anchor{};
    static const Chart& get(const Frame& f,const Horizon* h,int emitter=0,int64_t tick=0){
        thread_local Chart views[90];
        auto& chart=views[poleSlot(f.id,emitter,tick)];
        double x=h?h->key.x:f.up.x,y=h?h->key.y:f.up.y,z=h?h->key.z:f.up.z;
        // Past the polar survey the light still meets the measured bed.
        // A unit float direction loses tens of centimetres here. Preserve
        // the double angular datum used to form hit.dp on every solid body.
        if(!h&&f.id!=1){
            const auto& eye=f.crust.xyz;
            if(eye[0]!=0.||eye[1]!=0.||eye[2]!=0.){
                x=eye[0];y=eye[1];z=eye[2];
            }
        }
        if(chart.world==f.id&&chart.tick==tick&&chart.x==x&&chart.y==y&&chart.z==z)return chart;
        const auto& pole=sourcePole(f.id,emitter,tick);
        const auto& solar=pole.direction;
        const auto& axisA=pole.u;
        const auto& axisB=pole.v;
        chart.x=x;chart.y=y;chart.z=z;chart.world=f.id;chart.tick=tick;
        double r=f.r;
        D n=D{x,y,z}.unit();
        chart.anchor=n*r;
        double a=n.scalar(axisA),b=n.scalar(axisB),c=n.scalar(solar),m=std::sqrt(a*a+b*b);
        double phi=std::atan2(b,a),theta=std::atan2(m,c);
        if(phi<0)phi+=tau;
        chart.sint=float(m);chart.cost=float(c);chart.radius=f.r;
        // These terms depend only on this body and solar basis.
        F fade=smooth(.103f,.31f,chart.sint);
        chart.pole=solar.single();
        chart.fade=fade.v[0];
        chart.meridian=(axisA*std::cos(phi)+axisB*std::sin(phi)).single();
        chart.across=(axisB*std::cos(phi)-axisA*std::sin(phi)).single();
        for(int bits=coarseBits;bits<=fineBits;bits++){
            double count=std::ldexp(1.,bits);
            double u=phi*(count/tau),v=theta*(count/tau);
            int i=int(u/edge),j=int(v/edge);
            float reciprocal=float(count/(r*tau));
            chart.levels[bits]={i,j,float(u-double(i)*edge),float(v-double(j)*edge),reciprocal,1.f/reciprocal};
        }
        return chart;
    }
};
inline F arctan2(F y,F x){
    F a=absF(y),b=absF(x);
    // For 0 <= t <= 2^-12 the relative cubic term is at most
    // 2^-24 / 3, below float's smallest relative half-step of
    // 2^-25. Above 2^-12 through .000350001 the absolute correction
    // stays below 1.430e-11, also below the 2^-36 half-step.
    // The test excludes negative x. Clamping a small denominator
    // can only reduce the ratio. Keep the positive-zero convention.
    if(all(a<x*.00035f)){
        F v=a/hi(x,.0000001f);
        return sel(y<0,-v,v);
    }
    if(all(a<x*.41421356f)){
        F t=a/hi(x,.0000001f);
        F s=sq(t);
        F v=t-(t*s)*(.333333313f+s*(-.199995458f+s*(.142640889f+s*(-.107447408f+s*.0645419583f))));
        return sel(y<0,-v,v);
    }
    F p=lo(a,b),q=hi(hi(a,b),.0000001f);
    // Fold each octant about pi/4 before the division. On the reduced
    // interval |t| <= sqrt(2)-1, approximate (t-atan(t))/t^3 as a
    // polynomial in t^2. The unit slope at zero keeps the receiver
    // registered to the sin/cos meridian knots even on a long sightline.
    auto fold=p>q*.41421356f;
    F t=sel(fold,p-q,p)/sel(fold,p+q,q);
    F s=sq(t);
    F v=t-(t*s)*(.333333313f+s*(-.199995458f+s*(.142640889f+s*(-.107447408f+s*.0645419583f))));
    v=sel(fold,.7853981634f+v,v);
    v=sel(a>b,1.57079632679f-v,v);
    v=sel(x<0,3.14159265359f-v,v);
    return sel(y<0,-v,v);
}
// Both endpoints of the light interval observe the same receiver,
// material footprint and level of the meridional hierarchy.
struct Receiver {
    F target,levelBed,newSin,newCos,level,receiver2=0.f,film=0.f;
};
// Large displacements in fine cell units eventually lose a fraction
// of one footprint in a float. Split a high precision address into an
// integer page and a local interpolation coordinate before rounding.
struct LongMeridian {
    struct Location {int x,y;};
    Location place[lanes];
    F group,a,b;
    using T=__m512d;
    static inline T phase(T y,T x){
        const T a=_mm512_max_pd(y,-y),b=_mm512_max_pd(x,-x);
        const T p=_mm512_min_pd(a,b),r=_mm512_max_pd(a,b);
        const T v=_mm512_max_pd(r,_mm512_set1_pd(1.e-100));
        const auto fold=p>v*.414213562373095;
        const T t=(fold?p-v:p)/(fold?p+v:v);
        // H(q) = integral from 0 to 1 of z² / (1 + q z²).
        // Eleven Chebyshev nodes on [0,.172] keep the truncation
        // in atan(t) = t - t³ H(t²) below 6e-18 before rounding.
        const T q=t*t,q2=q*q,q4=q2*q2;
        T h0=(0.3333333333333333+q*(-0.19999999999995416));
        T h1=(0.14285714284644896+q*(-0.11111111013517383));
        T h2=(0.0909090450755384+q*(-0.07692181553432291));
        T h3=(0.06664488411798739+q*(-0.05857949051651406));
        T h4=(0.05084405170196732+q*(-0.03920151873355891));
        T h=(h0+q2*h1)+q4*((h2+q2*h3)+q4*(h4+q2*0.019140021905694565));
        T u=t-(t*q)*h;
        u=fold?tau*.125+u:u;
        u=a>b?tau*.25-u:u;
        u=x<0.?tau*.5-u:u;
        return y<0.?-u:u;
    }
    __attribute__((noinline)) void locate(const Chart& c,const Intersection& hit,
                                        int emitter,F bits,F pending,F needed){
        const auto& pole=sourcePole(c.world,emitter,c.tick);
        const D anchor=c.anchor;
        group=a=b=F(0);
        alignas(64) double across[lanes],south[lanes];
        constexpr int part=lanes/2;
        for(int first=0;first<lanes;first+=part){
            using Half=float __attribute__((vector_size(sizeof(F)/2)));
            auto lift=[&](F f){
                Half half;
                __builtin_memcpy(&half,reinterpret_cast<const char*>(&f.v)+first*sizeof(float),sizeof(half));
                return __builtin_convertvector(half,T);
            };
            const T x=lift(hit.dp.x)+anchor.x,y=lift(hit.dp.y)+anchor.y,z=lift(hit.dp.z)+anchor.z;
            auto dot=[&](D d){return x*d.x+y*d.y+z*d.z;};
            const T u=dot(pole.u),v=dot(pole.v),s=dot(pole.direction);
            T azimuth=phase(v,u);
            azimuth=azimuth<0.?azimuth+tau:azimuth;
            _mm512_store_pd(across+first,azimuth);
            _mm512_store_pd(south+first,phase(_mm512_sqrt_pd(u*u+v*v),s));
        }
        // A complete, single-level packet has one exact double scale.
        // Reduce each position to an integer page and a local remainder
        // before conversion to float. Retain the first owner of each page.
        if(all((pending>0.f)&(needed>0.f)&(absF(bits-bits.v[0])<.5f))){
            const double scale=double(uint64_t(1)<<int(bits.v[0]))/tau;
            alignas(64) int ix[lanes],iy[lanes];
            using Small=int __attribute__((vector_size(sizeof(F)/2)));
            using Half=float __attribute__((vector_size(sizeof(F)/2)));
            auto address=[&](const double* angle,int* tile,F& rem){
                for(int first=0;first<lanes;first+=part){
                    const T u=_mm512_load_pd(angle+first)*scale;
                    const Small i=__builtin_convertvector(u/double(edge),Small);
                    const Half s=__builtin_convertvector(u-__builtin_convertvector(i,T)*double(edge),Half);
                    __builtin_memcpy(tile+first,&i,sizeof(i));
                    __builtin_memcpy(reinterpret_cast<char*>(&rem.v)+first*sizeof(float),&s,sizeof(s));
                }
            };
            address(across,ix,a);address(south,iy,b);
            unsigned variation=0u;
            for(int i=0;i<lanes;i++){
                place[i]={ix[i],iy[i]};
                variation|=unsigned(ix[i]^ix[0])|unsigned(iy[i]^iy[0]);
            }
            if(!variation){group=F(1);return;}
            int leader=0;
            for(int i=0;i<lanes;i++){
                if(ix[i]!=ix[leader]||iy[i]!=iy[leader]){
                    leader=0;
                    while(ix[i]!=ix[leader]||iy[i]!=iy[leader])++leader;
                }
                group.v[i]=float(leader+1);
            }
            return;
        }
        int previous=-1;
        for(int i=0;i<lanes;++i){
            if(!(pending.v[i]>0.f&&needed.v[i]>0.f))continue;
            const int n=int(bits.v[i]);
            const double scale=double(uint64_t(1)<<n)/tau;
            const double u=across[i]*scale,v=south[i]*scale;
            int tx=int(u/edge),ty=int(v/edge);
            a.v[i]=float(u-tx*double(edge));
            b.v[i]=float(v-ty*double(edge));
            place[i]={tx,ty};
            if(previous<0||tx!=place[previous].x||ty!=place[previous].y||n!=int(bits.v[previous])){
                previous=i;
                for(int j=0;j<i;++j)if(group.v[j]>0.f&&tx==place[j].x&&ty==place[j].y&&n==int(bits.v[j])){
                    previous=j;
                    break;
                }
            }
            group.v[i]=float(previous+1);
        }
    }
};

inline Lighting lookupEpochPart(Channel part,const Receiver& cell,const Frame& f,const Intersection& hit,const Horizon* horizon,int emitter,int64_t tick,bool reproject=false,unsigned forecast=0){
    const auto& c=Chart::get(f,horizon,emitter,tick);
    Lighting result;
    const auto& [target,levelBed,newSin,newCos,level,receiver2,film]=cell;
    F contribution=F(c.fade)*smooth(.85f,.42f,(hit.t*shadowScale(f))*1.e6f/f.r);
    if(!any((contribution>0)&(hit.coverage>0)))return result;
    F east=dot(hit.dp,V(c.across)),out=dot(hit.dp,V(c.meridian)),along=dot(hit.dp,V(c.pole));
    F u=f.r*c.sint+out;
    F cross=sqrtF(sq(u)+sq(east));
    F lateral=sel(u>0,out+sq(east)/hi(.001f,cross+u),cross-f.r*c.sint);
    F dx=arctan2(east,u)*f.r;
    F dy=arctan2(lateral*c.cost-along*c.sint,f.r+lateral*c.sint+along*c.cost)*f.r;
    Deflection correction;
    bool mobile=reproject&&part!=Channel::sky;
    if(mobile){
        V basis=V(c.pole);
        F oldCos=dot(hit.up,basis);
        F oldSin=hi(.069f,sqrtF(1.f-sq(oldCos)));
        correction.scale=newSin/oldSin;
        correction.rise=newCos-oldCos*correction.scale;
    }
    auto pending=(hit.coverage>0)&(contribution>0)&(absF(dx)<4*f.r)&(absF(dy)<4*f.r);
    // Bound precision in units of the receiver's physical filter.
    // The trigger depends on the ray, without a camera or zoom key.
    F needed=sel(hi(absF(dx),absF(dy))>target*8192.f,1,0);
    LongMeridian projection;
    const bool refine=any((needed>0)&pending);
    if(refine)projection.locate(c,hit,emitter,level,sel(pending,1,0),needed);
    // Visit the first remaining lane each time. The common case
    // broadcasts lane zero directly. A partial packet or a page
    // boundary selects the first live lane by its actual index.
    for(int pass=0;pass<lanes;pass++){
#ifdef __AVX512F__
        const unsigned active=unsigned(pending);
#else
        const unsigned active=unsigned(_mm512_movemask_ps(pending.v));
#endif
        if(!active)break;
        const int cursor=__builtin_ctz(active);
        const I lane=ivec(cursor);
        auto pick=[&](F value){
            if(!cursor)return F(value.v[0]);
#ifdef __AVX512F__
            return F(_mm512_permutexvar_ps(lane,value.v));
#else
            return F(_mm512_permutevar8x32_ps(value.v,lane));
#endif
        };
        int n=int(pick(level).v[0]);
        auto where=c.levels[n];
        const int maskX=int((uint64_t(1)<<n)/edge-1);
        int sx,sy;
        F a,b;
        auto here=pending;
        const float leader=refine?projection.group.v[cursor]:0.f;
        if(leader>0.f){
            // The accurate meridian already supplies this owner's page.
            sx=projection.place[cursor].x-where.tileX;
            sy=projection.place[cursor].y-where.tileY;
            here=pending&(absF(projection.group-leader)<.5f);
            a=projection.a;
            b=projection.b;
        }else{
            F x=dx*where.reciprocal+where.offsetX;
            F y=dy*where.reciprocal+where.offsetY;
            F tileX=floorF(x*(1.f/edge)),tileY=floorF(y*(1.f/edge));
            sx=int(pick(tileX).v[0]);
            sy=int(pick(tileY).v[0]);
            auto match=[](F a,float b){
#ifdef __AVX512F__
                return _mm512_cmp_ps_mask(a.v,F(b).v,_CMP_EQ_OQ);
#else
                return F(_mm512_cmp_ps(a.v,F(b).v,_CMP_EQ_OQ));
#endif
            };
            here=pending&match(level,float(n))&match(tileX,float(sx))&match(tileY,float(sy));
            a=hi(0,lo(edge,x-float(sx)*edge));
            b=hi(0,lo(edge,y-float(sy)*edge));
            if(refine)here=here&(needed<1.f);
        }
        Address address{(where.tileX+sx)&maskX,std::max(0,std::min(maskX/2,where.tileY+sy)),n,f.id,emitter,tick};
        float pitch=where.pitch;
        // Park unused lanes on the first live sample before selecting
        // quadrants. Its coordinates already occur in both extrema.
        if(!all(here)){
            a=sel(here,a,pick(a));
            b=sel(here,b,pick(b));
        }
        unsigned pieceX=!any(a>16.f)?5u:!any(a<16.f)?10u:15u;
        unsigned pieceY=!any(b>16.f)?3u:!any(b<16.f)?12u:15u;
        unsigned piece=pieceX&pieceY;
        // Keep anticipatory pages optically invisible. A fast pan
        // or abrupt lighting change can waste a prefetch, never use
        // an old address for new geometry.
        if(forecast){
            if((address.hash()>>24)<forecast) acquire(address,piece);
            break;
        }
        auto close=samplePagePart(part,acquire(address,piece),a,b,cross/f.r,levelBed,
                              f.scalarHeight*1.e6,pitch,mobile?&correction:nullptr,piece,receiver2,film);
        F t=sat(target*where.reciprocal-1.f);
        // At an exact octave the distant result has zero weight.
        // The near page construction still reads every required parent.
        auto local=close;
        if(!orderedPitch()||any(here&(t>0.f))){
            F gx=(a+(address.x&1)*edge)*.5f,gy=(b+(address.y&1)*edge)*.5f;
            const unsigned quadrant=1u<<((address.x&1)+2*(address.y&1));
            auto far=samplePagePart(part,acquire(address.parent(),quadrant),gx,gy,cross/f.r,levelBed,
                                f.scalarHeight*1.e6,pitch*2,mobile?&correction:nullptr,quadrant,receiver2,film);
            F mixWeight=3.f*t/(2.f+t);
            local=blend(close,far,mixWeight);
        }
        if(all(here))return blend({},local,contribution);
        result.vis=sel(here,local.vis,result.vis);
        result.open=sel(here,local.open,result.open);
        result.hit=sel(here,local.hit,result.hit);
#ifdef __AVX512F__
        pending&=~here;
#else
        pending=sel(here,0,pending);
#endif
    }
    return blend({},result,contribution);
}
inline Lighting lookupEpoch(const Receiver& cell,const Frame& f,const Intersection& hit,const Horizon* horizon,int emitter,int64_t tick,bool reproject=false,unsigned forecast=0){
    return lookupEpochPart(Channel::both,cell,f,hit,horizon,emitter,tick,reproject,forecast);
}
IN_GROUND Lighting queryPart(Channel part,const Frame& f,const Intersection& hit,const Horizon* horizon,int emitter=0,F receiver2=0.f,F film=0.f)
#ifdef PART_GROUND
{
    F newCos=0,newSin=0;
    if(!emitter){
        newCos=dot(hit.up,key());
        if(part!=Channel::sky)newSin=hi(.069f,sqrtF(1.f-sq(newCos)));
    }
    F radius=hit.t*1.e6f;
    F target=hi(.0007f,radius*(f.projection*(emitter==2?72.f:emitter==1?29.f:f.id==0?6.750f:8.f)));
    if(!emitter){
        // Resolve the narrow cross-slope field of a grazing star. At very
        // small footprints, the receiver already has sub-centimetre support.
        F footprint=radius*f.projection;
        F grazing=smooth(.50f,.18f,absF(newCos));
        if(orderedPitch()){
            const float pivot=grazingPitch(f);
            F bound=hi(lo(target,pivot),target*.25f);
            F ordered=sel(grazing>0.f,mix(bound,target,1.f-grazing),target);
            target=sel(footprint<.0725f,ordered,target*(1.f-.75f*grazing));
        }else{
            F wide=smooth(.029f,.0725f,footprint);
            F resolve=grazing*wide;
            target=target*(1.f-.75f*resolve);
        }
    }
    F levelBed=hit.field.bed;
    if(!emitter&&part!=Channel::sky){
        // The unresolved positive tail of the relief can eclipse part
        // of the star. Estimate its projection from the omitted spectrum.
        F sigma=sqrtF(hi(0.f,hit.field.heightVariance));
        F opening=smooth(.75f,.15f,absF(newCos));
        F n=radius*f.projection;
        levelBed=levelBed-smooth(.002f,.032f,n)*opening*
           (lo(sigma,n*.13f)*.25f);
    }
    F scale=target*float(std::ldexp(1.,fineBits)/(double(f.r)*tau));
    F log=toF(shr(_mm512_castps_si512(scale.v),23))-127;
    F level=hi(coarseBits+1,lo(fineBits,fineBits-log));
    Receiver cell{target,levelBed,newSin,newCos,level,receiver2,film};
    if(!ephemeris::enabled())return lookupEpochPart(part,cell,f,hit,horizon,emitter,0);
    auto clock=epoch(f.id,emitter);
    // The survey stores an angular basis and the blocking distance.
    // Reproject both endpoint horizons onto the actual solar disk, then
    // blend their visible solid angles. Every knot is world-aligned.
    const int stride=emitter?1:reliefStride(f.id);
    const int64_t phaseIndex=clock.tick&(stride-1);
    clock.fraction=(clock.fraction+float(phaseIndex))/float(stride);
    clock.tick-=phaseIndex;
    // When both stellar endpoints are required, allow neighboring render
    // threads to begin at opposite ends of the interval. Each page keeps
    // the same world key, and the final blend still runs in time order.
    static const bool paired=[](){
        const char* p="1";
        return p&&p[0]=='1'&&!p[1];
    }();
    auto pair=[&](int64_t tick,int step,float weight){
        static std::atomic<unsigned> arrivals{0};
        static thread_local const bool late=paired&&(arrivals.fetch_add(1,std::memory_order_relaxed)&1u);
        stepAhead=step;
        if(late&&weight!=0.f){
            auto b=lookupEpochPart(part,cell,f,hit,horizon,emitter,tick+step,!emitter);
            auto a=lookupEpochPart(part,cell,f,hit,horizon,emitter,tick,!emitter);
            return blend(a,b,weight);
        }
        auto a=lookupEpochPart(part,cell,f,hit,horizon,emitter,tick,!emitter);
        if(weight==0.f)return a;
        return blend(a,lookupEpochPart(part,cell,f,hit,horizon,emitter,tick+step,!emitter),weight);
    };
    auto fine=[&](){return pair(clock.tick,stride,clock.fraction);};
    if(f.id!=0||emitter!=0)return fine();
    // In a steep solar cone the geometrical support of a shadow
    // remains local while the meridian basis rotates rapidly. Keep
    // the footprint and every altitude level, stabilize the basis,
    // and transport the projected horizon with the actual light.
    // The overlap is defined on the receiving globe, independent of
    // camera and packet width. Both schedules meet at identical knots.
    F gate=smooth(0.94f,0.951f,dot(hit.up,key()));
    if(!any(gate>0.f))return fine();
    int64_t first=clock.tick&~int64_t(sections-1);
    float phase=(float(clock.tick-first)+float(stride)*clock.fraction)/sections;
    if(phase==0.f){stepAhead=sections;return lookupEpochPart(part,cell,f,hit,horizon,emitter,first);}
    auto near=pair(first,sections,phase);
    // During steady motion spread first touches of the upcoming
    // meridian over the preceding second. If this caller just entered
    // a new chart or has already computed many pages, skip speculation.
    // Normal lookup always completes any remaining sections.
    struct Pace {double t=-1.;unsigned initial=0,eligible=0,serial=0;};
    static thread_local Pace pace;
    if((++pace.serial&7u)==0){
        const double t=ephemeris::solarTime();
        if(t!=pace.t){
            pace.eligible=t>pace.t&&t-pace.t<.37;
            pace.t=t;pace.initial=opened;
        }
        if(phase>0.115f&&pace.eligible&&opened-pace.initial<26u){
            unsigned quota=unsigned((phase-0.115f)*364.f)+1u;
            stepAhead=0;
            lookupEpochPart(part,cell,f,hit,horizon,emitter,first+2*sections,false,quota);
        }
    }
    if(!any(gate<1.f))return near;
    auto low=fine(),both=blend(low,near,gate);
    // Exact limiting values even where a packet crosses the band.
    auto finish=[&](F a,F b,F c){return sel(gate<1.f,sel(gate>0.f,c,a),b);};
    return {finish(low.vis,near.vis,both.vis),
            finish(low.open,near.open,both.open),finish(low.hit,near.hit,both.hit)};
}
#else
;
#endif
inline Lighting query(const Frame& f,const Intersection& hit,const Horizon* horizon,int emitter=0,F receiver2=0.f,F film=0.f){
    return queryPart(Channel::both,f,hit,horizon,emitter,receiver2,film);
}
inline F sunOnly(const Frame& f,const Intersection& hit,const Horizon* horizon,int emitter=0){
    return queryPart(Channel::beam,f,hit,horizon,emitter).vis;
}
inline F skyOnly(const Frame& f,const Intersection& hit,const Horizon* horizon){
    return queryPart(Channel::sky,f,hit,horizon).open;
}
} // namespace shadeworld
