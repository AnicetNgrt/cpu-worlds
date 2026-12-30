#pragma once
#include "habitat-rays.hpp"
#include "habitat-contact.hpp"
#include "habitat-shelter.hpp"
#include <atomic>
#include <memory>

namespace peri::yard::paths {
inline bool bounce(){
    static const bool result=[](){
        auto* p="1";
        return !p||p[0]=='1'&&!p[1];
    }();
    return result;
}
struct Integral {
    Pt incident,projected;
    double open=1;
    float slope=0.f;
};
struct GlossPair {
    Vec tight,wide;
    V sample(F blend)const{return mix(V(tight),V(wide),blend);}
};
struct Cell {
    Vec p,n,change;
    GlossPair gloss;
    float inverse=0;
    std::atomic<unsigned> ready{0};
};
inline float first(F f){return f.v[0];}
inline Vec vector(V v){return {first(v.x),first(v.y),first(v.z)};}
struct Hemisphere {
    static constexpr int lanes=int(sizeof(F)/4);
    static_assert(lanes==8||lanes==16);
    struct alignas(64) Block {float a[lanes],b[lanes],c[lanes];};
    std::vector<Block> pattern;
    explicit Hemisphere(unsigned count=16,double shift=0.0,bool cluster=false){
        count=std::max(16u,(count+15)&~15u);
        pattern.resize(count/lanes);
        constexpr double phi=2.399963229728653322;
        std::vector<unsigned> order(count);
        for(unsigned j=0;j<count;j++)order[j]=j;
        if(cluster)std::sort(order.begin(),order.end(),[&](unsigned a,unsigned b){
            auto angle=[](double t){t*=.381966011250105152;return t-std::floor(t);};
            return angle(a)<angle(b);
        });
        for(unsigned rank=0;rank<count;rank++){
            unsigned j=order[rank];
            // Low-discrepancy quadrature with the Lambertian cosine PDF.
            // Neither sample locations nor reduction order use SIMD width.
            double q=(double(j)+.5)/double(count);
            auto& g=pattern[rank/lanes];
            g.a[rank%lanes]=float(std::sqrt(q)*std::cos(phi*j+shift));
            g.b[rank%lanes]=float(std::sqrt(q)*std::sin(phi*j+shift));
            g.c[rank%lanes]=float(std::sqrt(1.-q));
        }
    }
    template<class Field,class Next>
    Integral integrate(const Scene& scene,const Field& lights,V start,V normal,Next&& receiver,float local=0.f,float spacing=0.f)const{
        V y=normal;
        V x=unitOrZero(cross(y,std::abs(first(y.y))<.823f?V(0,1,0):V(1,0,0)));
        V z=cross(x,y);
        Pt blocked{},total{},arrivals{};
        double solid=0.,power=0.,profile=0.;
        auto lane=[](const float* p){F f;std::memcpy(&f,p,sizeof(F));return f;};
        constexpr float depth=92.f;
        for(auto& group:pattern){
            V d=x*lane(group.a)+z*lane(group.b)+y*lane(group.c);
            V sky=lights.lookup(d);
            Surface ray(depth);
            F density=scene.diffuse(ray,start,d);
            SourceSupport support{lane(group.c)*(float(pattern.size()*lanes)*.318309886f),
                                  spacing*spacing*(1.f/3)};
            V incoming(0);
            F factor=mask(smooth(depth,depth*.69f,ray.t),ray.skin>0);
            if(local>0.f)factor=factor*(1.f-local*sq(sat(1.f-sq(ray.t/NearField::reach))));
            if(any(factor>0)){
                V point=start+d*ray.t;
                F spread=.0019f+ray.t*.053f;
                F key=scene.visibility(point,unitOrZero(ray.n),spread);
                incoming=receive<true>(receiver,scene,ray,d,spread,key,point,nullptr,&support);
                // Limit the influence of a rare subpixel specular glint
                // without clipping the diffuse response or light fixtures.
                incoming=incoming*(1/(1+hi(0,maxComp(incoming)-2.5f)*.38f));
            }
            if(scene.visit&&any(density>0)){
                auto reveal=[&]() __attribute__((noinline)) {
                    Surface low(mask(depth,density>0));
                    scene.trace<true>(low,start,d,true);
                    F g=mask(smooth(depth,depth*.69f,low.t),low.skin>0);
                    // The newly revealed surface also receives the
                    // local integral. Match the radial split on both
                    // branches, otherwise a coarse hit is counted twice.
                    if(local>0.f)g=g*(1.f-local*sq(sat(1.f-sq(low.t/NearField::reach))));
                    V back(0);
                    if(any(g>0)){
                        V point=start+d*low.t;
                        F spread=.0019f+low.t*.053f;
                        F key=scene.visibility(point,unitOrZero(low.n),spread);
                        back=receive<true>(receiver,scene,low,d,spread,key,point,nullptr,&support);
                        back=back*(1/(1+hi(0,maxComp(back)-2.5f)*.38f));
                    }
                    F a=factor*(1.f-density),b=g*density;
                    V next=(incoming*a+back*b)*(1/hi(1.e-12f,a+b));
                    incoming=sel(density>0,next,incoming);
                    factor=sel(density>0,a+b,factor);
                };
                reveal();
            }
            auto extract=[](V v,int i){return Pt{v.x.v[i],v.y.v[i],v.z.v[i]};};
            for(int i=0;i<lanes;i++){
                double w=factor.v[i];
                auto env=extract(sky,i);
                if(local>0.f){
                    // Under the Lambertian measure, mu^2 is uniform.
                    // The axial basis 2 mu^2 - 1 has zero mean and a
                    // second moment of 1/3. Keep the angular bias of
                    // light reaching a street through a narrow opening.
                    auto luminance=[](Pt p){return .2126*p.x+.7152*p.y+.0722*p.z;};
                    double e=luminance(env);
                    if(w>0.)e+=w*(luminance(extract(incoming,i))-e);
                    double mu=group.c[i];
                    power+=e;
                    profile+=e*(2.*mu*mu-1.);
                }
                total=total+env;
                if(w>0){
                    blocked=blocked+env*w;
                    arrivals=arrivals+extract(incoming,i)*w;
                    solid+=w;
                }
            }
        }
        double k=1./double(pattern.size()*lanes);
        double free=1.-solid*k;
        V ambient=lights.ambient(normal);
        Pt prior{first(ambient.x),first(ambient.y),first(ambient.z)};
        auto attenuate=[&](double sky,double loss){
            return sky>1.e-6?1.-loss/sky:free;
        };
        Pt projected{prior.x*attenuate(total.x,blocked.x),prior.y*attenuate(total.y,blocked.y),
                     prior.z*attenuate(total.z,blocked.z)};
        float slope=float(std::clamp(3.*profile/std::max(power,1.e-9),-1.,1.));
        return {projected+arrivals*k,projected,free,slope};
    }
};
// A single quadrature of the visible GGX distribution supplies two
// roughnesses at each surface receiver. Sixteen distinct directions fit
// one production packet. Narrow workers use the same list in two groups.
struct BroadLobe {
    static constexpr int lanes=Hemisphere::lanes,taps=16;
    static constexpr float core=.265f,tail=.47f,alpha=.118f;
    struct Disk {F x,y,u;};
    std::array<Disk,taps/lanes> samples;
    BroadLobe(){
        for(int i=0;i<taps;i++){
            int k=i%lanes;
            auto& g=samples[i/lanes];
            double phi=2.399963229728653322*i+.729;
            g.u.v[k]=float((i+.5)/taps);
            g.x.v[k]=float(std::cos(phi));g.y.v[k]=float(std::sin(phi));
        }
    }
    template<class Field,class Next>
    GlossPair gather(const Scene& scene,const Field& light,V p,V n,V incident,Next&& receiver,float spacing=0.f)const{
        V x=unitOrZero(cross(n,std::abs(first(n.y))<.823f?V(0,1,0):V(1,0,0)));
        V z=cross(x,n);
        F nv=hi(.0001f,-dot(n,incident));
        V eye=unitOrZero((-incident-n*nv)*alpha+n*nv);
        F vz=dot(eye,n);
        struct Sum {
            Pt rgb{};
            double total=0;
            Vec average()const{return (rgb*(1./std::max(1.e-12,total))).f();}
        };
        Sum sums[2];
        for(auto& g:samples){
            // Dupuy and Benyoub, spherical-cap construction. Stretch
            // the eye to a hemisphere, sample its visible cap, then
            // transform each halfway vector back into the real surface.
            F y=1-g.u*(1+vz),r=sqrtF(1-sq(y));
            V a=eye+(x*g.x+z*g.y)*r;
            V h=unitOrZero((a-n*vz)*alpha+n*(vz+y));
            V d=incident-h*(2*dot(incident,h));
            F nl=dot(n,d);
            auto active=nl>.0001f;
            if(!any(active))continue;
            Surface child(mask(390.f,active));
            F density=scene.trace<true>(child,p,d);
            if constexpr(lanes==taps)if(!any(child.skin>0))return {};
            V sky=light.lookup(d);
            // The GGX visible-normal reflection PDF includes the
            // half-vector Jacobian. Both fitted lobes use these same rays.
            F cos2=sq(dot(n,h));
            F densityScale=1+(alpha*alpha-1)*cos2;
            F smith=nv+sqrtF(alpha*alpha+(1.f-alpha*alpha)*sq(nv));
            SourceSupport support{(taps*.159154943f*alpha*alpha)/(sq(densityScale)*smith),
                                  spacing*spacing*(1.f/3)};
            auto measure=[&](const Surface& hit){
                auto on=hit.skin>0;
                if(!any(on))return V(0);
                F t=mask(hit.t,on),width=.0024f+t*.095f;
                V point=p+d*t;
                F visibility=scene.visibility(point,unitOrZero(hit.n),width);
                V incoming=receive<true>(receiver,scene,hit,d,width,visibility,point,nullptr,&support);
                return mask((incoming-sky)*smooth(390,264,t),on);
            };
            V difference=measure(child);
            if(scene.visit&&any(density>0)){
                auto reveal=[&]() __attribute__((noinline)) {
                    Surface low(mask(390.f,density>0));
                    scene.trace<true>(low,p,d,true);
                    return mix(difference,measure(low),density);
                };
                difference=reveal();
            }
            auto accumulate=[&](float rough,Sum& s){
                // Relative target density times correlated Smith G2.
                // Direction-independent factors cancel on normalization.
                float a2=rough*rough*rough*rough;
                F gv=sqrtF(a2+(1-a2)*sq(nv)),gl=sqrtF(a2+(1-a2)*sq(nl));
                F ratio=densityScale/(1+(a2-1)*cos2);
                F weight=mask(sq(ratio)*nl/hi(.00001f,nl*gv+nv*gl),active);
                for(int k=0;k<lanes;k++){
                    double w=weight.v[k];
                    s.total+=w;
                    s.rgb=s.rgb+Pt{difference.x.v[k],difference.y.v[k],difference.z.v[k]}*w;
                }
            };
            accumulate(core,sums[0]);accumulate(tail,sums[1]);
        }
        return {sums[0].average(),sums[1].average()};
    }
};

struct AngularMap {
    // Surface reuse with exact gather rays. Each worker visits only cells
    // touching its own bands. The full primary visibility result stays
    // per pixel. No sampling history or adjacent worker transfer is needed.
#ifdef PERI_PATH_PROBE_PROFILE
    static inline int step=std::getenv("STEP")?std::max(16,std::atoi(std::getenv("STEP"))):32;
#else
    static constexpr int step=40;
#endif
#ifdef PERI_PATH_PROBE_PROFILE
    static int tuning(const char* key,int value){auto v=std::getenv(key);return v?std::atoi(v):value;}
    static inline int taps=tuning("SAMPLES",16);
    static inline bool spin=tuning("SPIN",1);
    static inline float soft=tuning("SOFT",48)*.01f;
    static inline bool grouped=tuning("CLUSTER",1);
#else
    static constexpr int taps=32;
    static constexpr bool spin=true;
    static constexpr float soft=.32f;
    static constexpr bool grouped=true;
#endif
    static constexpr int lanes=Hemisphere::lanes;
    std::unique_ptr<Cell[]> cache;
    int nx=0,ny=0,width=0,height=0;
    V front,right,up;
    float pixel=0;
    void prepare(const Camera& c,Pt f,Pt u,Pt r){
        if(!active()||!bounce())return;
        // A complete, immutable direction chart. The same incoming
        // direction at the same eye addresses the same probe across all
        // view rotations, region boundaries and SIMD widths.
        constexpr int edges=92;
        static_assert(!(edges&1));
        nx=ny=edges+1;
        pixel=1.f/edges;
        cache=std::make_unique<Cell[]>(size_t(nx)*ny);
    }
    template<class Field,class Next>
    __attribute__((noinline)) void populate(Cell& cell,int x,int y,const Scene& scene,const Field& light,Next&& receiver)const{
        unsigned before=0;
        if(!cell.ready.compare_exchange_strong(before,1,std::memory_order_acq_rel)){
            while(cell.ready.load(std::memory_order_acquire)!=2)_mm_pause();
            return;
        }
        F a=float(x)*(2.f*pixel)-1.f,b=float(y)*(2.f*pixel)-1.f;
        V d=octDirection(a,b);
        Surface ray(4100.f);
        scene.trace(ray,scene.eye,d);
        cell.p={};cell.n={};cell.change={};cell.gloss={};
        if(first(ray.skin)>0&&first(ray.t)>.025f){
            V p=scene.eye+d*ray.t,n=unitOrZero(ray.n);
            float r=.0008f+3.69f*pixel*first(ray.t);
            static const std::array<Hemisphere,4> patterns{
                Hemisphere(taps,0.,grouped),Hemisphere(taps,1.256637061436,grouped),
                Hemisphere(taps,3.546911423278,grouped),Hemisphere(taps,5.749261882021,grouped)};
            auto& hemi=patterns[spin?(x&1)+2*(y&1):0];
            V start=p+n*(.0021f+ray.t*.00000076f);
            auto estimate=hemi.integrate(scene,light,start,n,receiver);
            cell.p=vector(p);cell.n=vector(n);
            cell.inverse=1.f/r;
            cell.change=vector(V(estimate.incident.f())-light.ambient(n));
            static const BroadLobe lobe;
            cell.gloss=lobe.gather(scene,light,start,n,d,receiver);
        }
        cell.ready.store(2,std::memory_order_release);
    }
    template<class Field,class Next>
    inline V query(int x,int y,V p,V n,const Scene& scene,const Field& light,Next&& receiver,V* gloss=nullptr,F rough=.316f)const{
        F xs,ys;
        // Missed lanes and outer city proxies may contain the eye itself.
        // Never feed a zero or non-finite denominator to the octahedral map.
        V dir=p-scene.eye;
        F dist2=dot(dir,dir);
        auto valid=(dist2>1.e-16f)&(dist2<1.e30f);
        octEncode(sel(valid,dir,V(0,0,1)),xs,ys);
        xs=(1+xs)*(.5f*(nx-1));ys=(1+ys)*(.5f*(ny-1));
        F ix=lo(float(nx-2),floorF(hi(0,xs))),iy=lo(float(ny-2),floorF(hi(0,ys)));
        F code=ix+float(nx)*iy;
        F u=sat(xs-ix),v=sat(ys-iy);
        V result(0),broad(0);F confidence(0);
        auto bits=umbra::Table::bits;
        unsigned pending=bits(valid);
        while(pending){
            unsigned lane=unsigned(__builtin_ctz(pending));
            float raw=code.v[lane];
            if(!(raw>=0 && raw<float(nx*ny-nx-1))){
                pending&=pending-1;
                continue;
            }
            unsigned key=unsigned(raw);
            auto selected=valid&(absF(code-float(key))<.5f);
            pending&=~bits(selected);
            for(unsigned k=0;k<4;k++){
                const auto where=key+(k&1u)+(k>>1)*nx;
                auto& cell=cache[where];
                if(cell.ready.load(std::memory_order_acquire)!=2)
                    populate(cell,int(where%nx),int(where/nx),scene,light,receiver);
                if(cell.inverse==0)continue;
                V delta=(p-V(cell.p))*cell.inverse;
                V axis(cell.n);
                F angle=dot(n,axis);
                F depth=absF(dot(axis,delta));
                F match=smooth(.579f,.958f,angle)*smooth(.416f,.044f,depth)
                       *smooth(15.f,3.8f,dot(delta,delta));
                F weight=mask(match*(k&1?u:1-u)*(k&2?v:1-v),selected);
                result=result+V(cell.change)*weight;
                broad=broad+cell.gloss.sample(smooth(BroadLobe::core,BroadLobe::tail,rough))*weight;
                confidence=confidence+weight;
            }
        }
        F k=1/hi(soft,confidence);
        if(gloss)*gloss=broad*k;
        return result*k;
    }
};
// World receiver cache. The first lookup projects a surface onto one of
// six axis planes. The four corners of that metre grid are intersected
// against the same geometry seen by the eye. A successful corner is
// illuminated only if a real receiver accepts it. This prevents a light
// or shadow sliding with the eye across a stationary wall.
struct Diffuse {
    Vec change;
    float slope;
};
struct Receiver {
    Vec p,n;
    Diffuse change;
    GlossPair gloss;
    float inverse,fade;
    std::atomic<unsigned> diffuse,reflect;
};
struct Tag {std::atomic<uint64_t> state{0};};
struct SurfaceGrid {
    Shelter shelter;
#ifdef PERI_PATH_PROBE_PROFILE
    static int tuning(const char* key,int value){auto v=std::getenv(key);return v?std::atoi(v):value;}
    static inline int taps=tuning("SAMPLES",16);
    static inline bool spin=tuning("SPIN",1);
    static inline float soft=tuning("SOFT",48)*.01f;
    static inline bool grouped=tuning("CLUSTER",1);
#else
    static constexpr int taps=32;
    static constexpr bool spin=true;
    static constexpr float soft=.32f;
    static constexpr bool grouped=true;
#endif
    static constexpr int lanes=Hemisphere::lanes;
    std::unique_ptr<Receiver[]> cache;
    std::unique_ptr<Tag[]> keys;
    static constexpr int nx=32768;
    static constexpr float reach=0.905f;
    static constexpr float rate=0.0589f;
    V reference;
    // Use a nearby origin on a 1024 m lattice. Every supported grid
    // width divides 1024, with even parity for every pressure-hull phase.
    // Object coordinates at the station have the opposite camera offset.

    void prepare(Pt datum){
        auto fold=[](double t){return float(std::remainder(t,1024.));};
        shelter.prepare();
        reference=V(fold(datum.x),fold(datum.y),fold(datum.z));
        // Receiver slots remain untouched until a key is claimed. Only
        // their publication tags are initialized at camera setup.
        cache.reset(new Receiver[nx]);
        keys=std::make_unique<Tag[]>(nx);
    }
    __attribute__((noinline)) void populate(Receiver& cell,int x,int y,int z,int axis,float side,const Scene& scene,bool low)const{
        cell.inverse=0;
        float sign=axis<3?1.f:-1.f;
        int plane=axis%3;
        V a=plane==0?V(0,0,sign):plane==1?V(sign,0,0):V(0,sign,0);
        V local=plane==0?V(x,y,z):plane==1?V(z,x,y):V(y,z,x);
        V start=reference+(local+a*reach)*side;
        Surface ray(2*side*reach);
        cell.fade=scene.visit?first(scene.trace<true>(ray,start,-a,low)):first(scene.trace(ray,start,-a));
        if(first(ray.skin)>0&&first(ray.t)>.0005f){
            V p=start-a*ray.t,n=unitOrZero(ray.n);
            cell.p=vector(p);cell.n=vector(n);
            cell.inverse=1.f/(.0008f+side);
            std::atomic_init(&cell.diffuse,0u);
            std::atomic_init(&cell.reflect,0u);
        }
    }
    static int limit(){
        static const int n=[](){
            const char* p=std::getenv("PERI_HABITAT_WAITS");
            return p?std::clamp(std::atoi(p),0,100000):96;
        }();
        return n;
    }
    template<bool gloss,class Field,class Next>
    __attribute__((noinline)) static auto scatter(Receiver& cell,int x,int y,const Scene& scene,const Field& light,Next&& receiver){
        auto& gate=gloss?cell.reflect:cell.diffuse;
        unsigned before=0;
        using Output=std::conditional_t<gloss,GlossPair,Diffuse>;
        auto& memo=[&]() -> Output& {
            if constexpr(gloss)return cell.gloss;
            else return cell.change;
        }();
        bool owner=gate.compare_exchange_strong(before,1,std::memory_order_acq_rel);
        if(!owner){
            if(before==2)return memo;
            for(int i=limit();i>0;i--){
                _mm_pause();
                if(gate.load(std::memory_order_acquire)==2)return memo;
            }
        }
        // A preempted owner may miss several entire image deadlines.
        // Re-evaluate the exact integral privately in that case. Only
        // the owner ever writes the shared result.
        Output value;
        V p(cell.p),n(cell.n),to=p-scene.eye;
        float spacing=1.f/cell.inverse-.0008f;
        V start=p+n*(.0021f+len(to)*.00000076f);
        if constexpr(!gloss){
            if(scene.transport)start=p+n*(.0021f+maxComp(absV(p))*.00000025f);
            static const std::array<Hemisphere,4> patterns{
                Hemisphere(taps,0.,grouped),Hemisphere(taps,1.256637061436,grouped),
                Hemisphere(taps,3.546911423278,grouped),Hemisphere(taps,5.749261882021,grouped)};
            auto& hemi=patterns[spin?(x&1)+2*(y&1):0];
            float local=first(smooth(105.f,65.f,len(to)));
            auto estimate=hemi.integrate(scene,light,start,n,receiver,local,spacing);
            value={vector(V(estimate.incident.f())-light.ambient(n)),estimate.slope};
        }else{
            static const BroadLobe lobe;
            value=lobe.gather(scene,light,start,n,unitOrZero(to),receiver,spacing);
        }
        if(owner){
            memo=value;
            gate.store(2,std::memory_order_release);
        }
        return value;
    }
    // Signed 18-bit coordinates in metres / side. The remaining bits
    // carry axis, scale and a separate ready bit. No hash-only identity.
    static inline uint64_t address(int x,int y,int z,int axis,float side){
        uint32_t bits;std::memcpy(&bits,&side,4);
        uint64_t tag=uint64_t((bits>>23)-120u)*8u+unsigned(axis);
        return (tag<<54)|(uint64_t(unsigned(z)&262143u)<<36)|
                (uint64_t(unsigned(y)&262143u)<<18)|uint64_t(unsigned(x)&262143u);
    }
    inline Receiver& request(Receiver& backup,int x,int y,int z,int axis,float side,const Scene& scene,bool low=false)const{
        // Bit 62 names the receiver underneath an exposed fine form.
        // A 128 m maximum probe spacing leaves bits 61 and 62 unused.
        uint64_t key=address(x,y,z,axis,side)|(uint64_t(low)<<62);
        uint64_t h=key*0x9e3779b97f4a7c15ull;
        h^=h>>30;h*=0xbf58476d1ce4e5b9ull;h^=h>>27;
        static_assert(!(nx&(nx-1)));
        auto completed=key|(uint64_t(1)<<63);
        for(int i=0;i<24;++i){
            unsigned index=(h+i)&(nx-1);
            auto& at=keys[index].state;
            auto prev=at.load(std::memory_order_acquire);
            if(prev==completed)return cache[index];
            if(!prev&&at.compare_exchange_strong(prev,key,std::memory_order_acq_rel)){
                populate(cache[index],x,y,z,axis,side,scene,low);
                at.store(completed,std::memory_order_release);
                return cache[index];
            }
            if(prev==completed)return cache[index];
            if(prev==key){
                for(int n=limit();n>0;n--){
                    _mm_pause();
                    if(at.load(std::memory_order_acquire)==completed)return cache[index];
                }
                break;
            }
        }
        // Saturation is slow but cannot create holes or change quality.
        populate(backup,x,y,z,axis,side,scene,low);
        return backup;
    }
    template<class Field,class Next>
    inline V query(int x,int y,V p,V n,const Scene& scene,const Field& light,Next&& receiver,V* gloss=nullptr,F needMatte=F(1),F needGloss=F(1),F small=F(0),F rough=.316f,F* slope=nullptr)const{
        V dir=p-scene.eye;
        F dist2=dot(dir,dir);
        auto valid=(dist2>1.e-16f)&(dist2<1.681e7f)&((needMatte>0)|(needGloss>0));
        V normal=absV(n);
        auto nr=normal.x>normal.y;
        auto yx=hi(normal.x,normal.y)>normal.z;
        F axis=sel(yx,sel(nr,1.f,2.f),0.f)+sel(sel(yx,sel(nr,n.x,n.y),n.z)<0,3.f,0.f);
        F range=mask(sqrtF(dist2),valid);
        F width=range*rate;
        // Power-of-two spacing keeps probe locations fixed in metres
        // through translations. Adjacent projected surfaces stay distinct
        // in depth and in signed dominant-axis charts.
        auto exponent=ivec(0x7f800000);F exp;std::memcpy(&exp,&exponent,sizeof(F));
        F scale=_mm512_and_ps(hi(.125f,width).v,exp.v);
        F glossBlend=smooth(BroadLobe::core,BroadLobe::tail,rough);
        V result(0),broad(0);F confidence(0),contrast(0);
        // Crossing a power-of-two boundary used to change every secondary
        // origin at once. Crossfade adjacent world grids over the last
        // eighth of each octave, retaining exact tests on both supports.
        F crossfade=mask(smooth(1.75f,2.f,width/scale),scale<128.f);
        bool overlap=any(valid&(crossfade>0));
        auto level=[&](F spacing,F coverage){
            V local=mask((p-reference)*(1/spacing),valid);
            F first=sel(yx,sel(nr,local.y,local.z),local.x);
            F second=sel(yx,sel(nr,local.z,local.x),local.y);
            F depth=sel(yx,sel(nr,local.x,local.y),local.z);
            F ix=floorF(first),iy=floorF(second),iz=floorF(depth+.5f);
            F u=first-ix,v=second-iy;
            auto bits=umbra::Table::bits;
            auto used=valid&(coverage>0)&(maxComp(absV(local))<131070.f);
            unsigned pending=bits(used);
            while(pending){
                unsigned lane=unsigned(__builtin_ctz(pending));
                int i=int(ix.v[lane]),j=int(iy.v[lane]),m=int(iz.v[lane]),k=int(axis.v[lane]);
                float side=spacing.v[lane];
                auto selected=used&(absF(ix-float(i))<.5f)&(absF(iy-float(j))<.5f)
                            &(absF(iz-float(m))<.5f)&(absF(axis-float(k))<.5f)&(absF(spacing-side)<.001f);
                pending&=~bits(selected);
                for(unsigned q=0;q<4;q++){
                    int a=i+(q&1),b=j+(q>>1);
                    Receiver fallback;
                    auto& cell=request(fallback,a,b,m,k,side,scene);
                    auto sum=[&](Receiver& cell,float share){
                        if(cell.inverse==0)return;
                        V delta=(p-V(cell.p))*cell.inverse;
                        V ax(cell.n);
                        F angle=dot(n,ax);
                        F depth=absF(dot(ax,delta));
                        F match=smooth(.579f,.958f,angle)*smooth(.416f,.044f,depth)
                               *smooth(15.f,3.8f,dot(delta,delta));
                        F weight=mask(coverage*share*match*(q&1?u:1-u)*(q&2?v:1-v),selected);
                        auto contributes=weight>0;
                        if(any(contributes&(needMatte>0))){
                            auto diffuse=cell.diffuse.load(std::memory_order_acquire)==2?cell.change:
                                scatter<false>(cell,a,b,scene,light,receiver);
                            result=result+V(diffuse.change)*weight;
                            if(slope)contrast=contrast+diffuse.slope*weight;
                        }
                        if(gloss&&any(contributes&(needGloss>0))){
                            auto term=cell.reflect.load(std::memory_order_acquire)==2?cell.gloss:
                                scatter<true>(cell,a,b,scene,light,receiver);
                            broad=broad+term.sample(glossBlend)*weight;
                        }
                        confidence=confidence+weight;
                    };
                    sum(cell,1.f-cell.fade);
                    if(cell.fade>0){
                        Receiver second;
                        sum(request(second,a,b,m,k,side,scene,true),cell.fade);
                    }
                }
            }
        };
        level(scale,1-crossfade);
        if(overlap)level(2*scale,crossfade);
        F k=smooth(4100.f,3320.f,range)/hi(soft,confidence);
        if(gloss)*gloss=broad*k;
        if(slope)*slope=contrast*k;
        V correction=result*k;
        if(shelter.data){
            F lost=mask(sat(1.f-confidence/soft)*small*smooth(126.f,77.f,range),
                        valid&(needMatte>0));
            if(any(lost>.0001f))
                correction=correction+shelter.gather(p,n,lost,reference,scene,light,receiver,1);
        }
        return correction;
    }
};
struct BounceMap {
    AngularMap angular;
    SurfaceGrid world;
    std::unique_ptr<NearField> contacts;
    const void* cache=nullptr;
    static bool anchored(){
        static const bool result=[](){
            const char* p="1";
            return !p||p[0]=='1'&&!p[1];
        }();
        return result;
    }
    void prepare(const Camera& c,Pt f,Pt u,Pt r,Pt datum={}){
        if(!active()||!bounce())return;
        if(anchored()){world.prepare(datum);cache=world.cache.get();contacts=std::make_unique<NearField>();}
        else{angular.prepare(c,f,u,r);cache=angular.cache.get();}
    }
    template<class Field,class Next>
    inline V query(int x,int y,V p,V n,const Scene& scene,const Field& light,Next&& receiver,V* gloss=nullptr,F matte=1, F shiny=1,F small=0,F rough=.316f,F* slope=nullptr)const{
        if(world.cache)return world.query(x,y,p,n,scene,light,receiver,gloss,matte,shiny,small,rough,slope);
        return angular.query(x,y,p,n,scene,light,receiver,gloss,rough);
    }
};
}
