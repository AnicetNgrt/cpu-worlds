#pragma once
#include "habitat-craft.hpp"
#include "habitat-parallax.hpp"
#include "ephemeris.hpp"
#include <cstdint>
#include <cstdlib>
#include <atomic>
#include <memory>
#include <mutex>
#include <functional>
#include <cstring>
#include <type_traits>

namespace peri::yard::paths {
using colonies::Form;
using colonies::Pt;
using colonies::Primitive;
using colonies::Surface;
inline bool active(){
    static const bool result=[](){
        const auto* p="1";
        return !p||p[0]=='1'&&!p[1];
    }();
    return result;
}
struct Range {
    Vec low{1.e30f,1.e30f,1.e30f},high{-1.e30f,-1.e30f,-1.e30f};
    void add(const Range& b){
        low={std::min(low.x,b.low.x),std::min(low.y,b.low.y),std::min(low.z,b.low.z)};
        high={std::max(high.x,b.high.x),std::max(high.y,b.high.y),std::max(high.z,b.high.z)};
    }
    float area()const{
        float x=high.x-low.x,y=high.y-low.y,z=high.z-low.z;
        return x*y+x*z+y*z;
    }
    static Range of(const Form& s){
        auto h=s.half;
        // Loft cuts are contained in the original normalized slab.
#if defined(__AVX2__) && (defined(__GNUC__) || defined(__clang__))
        // Keep all three world coordinates in double precision until
        // the final conservative expansion and conversion to metres.
        using Four=double __attribute__((vector_size(32)));
        using Small=float __attribute__((vector_size(16)));
        auto mag=[](Pt a){return Four{std::abs(a.x),std::abs(a.y),std::abs(a.z),0.};};
        auto as=[](Four a){
            auto q=__builtin_convertvector(a,Small);
            return Vec{q[0],q[1],q[2]};
        };
        Four mid{s.mid.x,s.mid.y,s.mid.z,0.};
        Four e=mag(s.u)*h.x+mag(s.v)*h.y+mag(s.w)*h.z+.0025;
        return {as(mid-e),as(mid+e)};
#else
        auto half=[&](double x,double y,double z){
            return std::abs(x)*h.x+std::abs(y)*h.y+std::abs(z)*h.z+.0025;
        };
        Pt e{half(s.u.x,s.v.x,s.w.x),half(s.u.y,s.v.y,s.w.y),half(s.u.z,s.v.z,s.w.z)};
        return {(s.mid-e).f(),(s.mid+e).f()};
#endif
    }
    int longest()const{
        float x=high.x-low.x,y=high.y-low.y,z=high.z-low.z;
        return x>y&&x>z?0:y>z?1:2;
    }
};
inline float coord(Vec p,int axis){return axis==0?p.x:axis==1?p.y:p.z;}
#if defined(PERI_NATIVE) && defined(__cpp_exceptions)
// Every primitive belongs to its source tree. Only released storage
// can migrate to another task. A shared owner also covers a library
// that outlives the original worker thread or its active camera.
template<class T>
struct TreeStorage {
    using value_type=T;
    struct Bank {
        struct alignas(64) Bucket {
            std::mutex guard;
            T* available=nullptr;
        };
        // Through 64 entries, one list per exact length. At larger sizes,
        // round the backing allocation only, never vector capacity.
        static constexpr size_t ceiling=2048;
        static unsigned code(size_t n){
            if(n<=64)return unsigned(n);
            if(n<=256)return unsigned(64+((n-64+7)>>3));
            return unsigned(88+((n-256+63)>>6));
        }
        static size_t width(unsigned bin){
            if(bin<=64)return bin;
            if(bin<=88)return 64+((bin-64)<<3);
            return 256+((bin-88)<<6);
        }
        static constexpr unsigned lists=117;
        Bucket bins[lists];
        std::atomic<size_t> frontier{0};
        size_t count=0;
        T* base=nullptr;
        explicit Bank(size_t bytes){
            static_assert(sizeof(T)>=sizeof(T*));
            count=bytes/sizeof(T);
            base=std::allocator<T>{}.allocate(count);
            // Move page commitment into worker preparation. Initial
            // object construction still happens on the requesting lane.
            auto* p=reinterpret_cast<volatile unsigned char*>(base);
            for(size_t j=0;j<count*sizeof(T);j+=4096)p[j]=0;
            p[count*sizeof(T)-1]=0;
        }
        ~Bank(){std::allocator<T>{}.deallocate(base,count);}
        T* take(size_t n){
            if(!n||n>ceiling)return nullptr;
            unsigned k=code(n);
            auto& bin=bins[k];
            std::lock_guard<std::mutex> hold(bin.guard);
            if(auto p=bin.available){
                std::memcpy(&bin.available,static_cast<void*>(p),sizeof(p));
                return p;
            }
            size_t pos=frontier.load(std::memory_order_relaxed),step=width(k);
            while(pos+step<=count){
                if(frontier.compare_exchange_weak(pos,pos+step,std::memory_order_relaxed))
                    return base+pos;
            }
            return nullptr;
        }
        bool release(T* p,size_t n){
            std::less<T*> before;
            if(before(p,base)||!before(p,base+count))return false;
            auto& bin=bins[code(n)];
            std::lock_guard<std::mutex> hold(bin.guard);
            std::memcpy(static_cast<void*>(p),&bin.available,sizeof(p));
            bin.available=p;
            return true;
        }
    };
    static Bank* open()noexcept{
        const char* p=std::getenv("PERI_TREE_MIB");
        if(!p||!*p)return {};
        unsigned mb=0;
        while(*p){
            if(*p<'0'||*p>'9'||mb>512)return {};
            mb=mb*10+unsigned(*p++-'0');
        }
        if(mb<8||mb>512)return {};
        // The aggregate budget is shared 3:1 between leaf
        // coefficients and the smaller binary traversal records.
        constexpr size_t share=std::is_same_v<T,Primitive>?3u:1u;
        size_t bytes=(size_t(mb)<<18)*share;
        try{return new Bank(bytes);}
        catch(const std::bad_alloc&){return {};}
    }
    // The allocator is empty, keeping Page and its vector layout
    // compatible with the immutable archive. A live allocator protects
    // the whole typed bank, including when a late global owner returns
    // its last vector after ordinary service teardown.
    inline static std::atomic<size_t> owners{0};
    inline static std::atomic<bool> ready{false};
    inline static Bank* region=nullptr;
    static void drop()noexcept{
        if(owners.load(std::memory_order_relaxed)&&owners.fetch_sub(1,std::memory_order_acq_rel)==1)
            delete region;
    }
    struct Origin {
        Origin()noexcept{
            region=open();
            if(region)owners.store(1,std::memory_order_relaxed);
            ready.store(true,std::memory_order_release);
        }
        ~Origin(){drop();}
    };
    static Bank* source()noexcept{
        if(!ready.load(std::memory_order_acquire)){
            static const Origin first;
        }
        return owners.load(std::memory_order_acquire)?region:nullptr;
    }
    TreeStorage()noexcept{
        if(!ready.load(std::memory_order_acquire))source();
        auto count=owners.load(std::memory_order_relaxed);
        while(count&&!owners.compare_exchange_weak(count,count+1,std::memory_order_relaxed)){}
    }
    TreeStorage(const TreeStorage&)noexcept:TreeStorage(){}
    template<class U>TreeStorage(const TreeStorage<U>&)noexcept:TreeStorage(){}
    TreeStorage& operator=(const TreeStorage&)=default;
    ~TreeStorage(){drop();}
    T* allocate(size_t n){
        if(auto* bank=source())if(T* p=bank->take(n))return p;
        return std::allocator<T>{}.allocate(n);
    }
    void deallocate(T* p,size_t n)noexcept{
        auto* bank=source();
        if(!bank||!bank->release(p,n))std::allocator<T>{}.deallocate(p,n);
    }
    bool operator==(const TreeStorage&)const noexcept{return true;}
    bool operator!=(const TreeStorage&)const noexcept{return false;}
};

#else
template<class T>using TreeStorage=std::allocator<T>;
#endif

// Linear AABB hierarchy. Indexing uses world metres in the city's basis
// or metres relative to the orbital camera. Leaves retain the exact loft,
// ellipse and capsule dimensions used to shade the front surfaces.
struct Tree {
    struct Node {Range range;unsigned offset;unsigned count;};
    struct Address {Vec center;unsigned form;};
    static_assert(sizeof(Address)==16);
    static_assert(sizeof(Node)==32);
    // Surface-area and midpoint splits permute the same compact
    // addresses. Only the area solver needs a separate immutable
    // range for each original form.
    struct WorkingSet {
        std::vector<Address> order;
        std::vector<Range> boxes;
        void reset(){
            order.clear();boxes.clear();
        }
        size_t bytes()const{
            return order.capacity()*sizeof(Address)+boxes.capacity()*sizeof(Range);
        }
    };
    struct Sector {
        WorkingSet input;
        std::atomic<unsigned> boundary{~0u};
    };
    const Tree* upper=nullptr;
    void* sheet=nullptr;
    bool (*reflect)(void*,Surface&,V,V)=nullptr;
    std::vector<Node,TreeStorage<Node>> nodes;
    std::vector<Primitive,TreeStorage<Primitive>> leaves;
    std::vector<unsigned> original;
    bool empty()const{return nodes.empty();}
    // Keep the large scratch array out of the midpoint-only recursion
    // and allocate it only for static surface-area splits.
    static __attribute__((noinline)) void choosePlane(const std::vector<Address>& order,const Range* boxes,
        unsigned start,unsigned end,const Range& centers,int& axis,float& pivot){
        constexpr int bins=12;
        // Build a binned SAH on all three axes as the objects
        // stream through cache. The upper half of a box stores
        // the negated maximum. Minima can then reduce both ends at once.
        auto vec=[](Vec p){return _mm_setr_ps(p.x,p.y,p.z,0.f);};
        using Pair=float __attribute__((vector_size(32)));
        struct Box {
            Pair ends{1.e30f,1.e30f,1.e30f,1.e30f,1.e30f,1.e30f,1.e30f,1.e30f};
            void add(Pair coordinates){
                ends=coordinates<ends?coordinates:ends;
            }
            float area()const{
                auto low=__builtin_shufflevector(ends,ends,0,1,2,3);
                auto neg=__builtin_shufflevector(ends,ends,4,5,6,7);
                __m128 size=_mm_sub_ps(_mm_xor_ps(neg,_mm_set1_ps(-0.f)),low);
                return size[0]*size[1]+size[0]*size[2]+size[1]*size[2];
            }
        };
        struct Histogram {Box box[bins];unsigned count[bins]{};};
        Histogram hist[3];
        __m128i active=_mm_setzero_si128();
        __m128 lower=vec(centers.low),span=_mm_sub_ps(vec(centers.high),lower);
        __m128 valid=_mm_cmpgt_ps(span,_mm_set1_ps(.0002f));
        __m128 denom=_mm_blendv_ps(_mm_set1_ps(1.f),span,valid);
        __m128 scale=_mm_and_ps(valid,_mm_div_ps(_mm_set1_ps(float(bins)),denom));
        for(unsigned i=start;i<end;i++){
            const auto& it=order[i];
            // Do not feed the opaque form index to floating-point
            // arithmetic. Its bit pattern is often a subnormal.
            __m128 c;
            std::memcpy(&c,&it,sizeof(c));
            c=_mm_blend_ps(c,_mm_setzero_ps(),8);
            __m128 v=_mm_mul_ps(_mm_sub_ps(c,lower),scale);
            __m128i at=_mm_min_epi32(_mm_set1_epi32(bins-1),_mm_cvttps_epi32(v));
            at=_mm_max_epi32(at,_mm_setzero_si128());
            active=_mm_or_si128(active,_mm_sllv_epi32(_mm_set1_epi32(1),at));
            const auto& box=boxes[it.form];
            // The six extrema of each bin fit a single min operation.
            __m128 low=vec(box.low),high=_mm_xor_ps(vec(box.high),_mm_set1_ps(-0.f));
            Pair ends=__builtin_shufflevector(low,high,0,1,2,3,4,5,6,7);
            auto add=[&](int j,int ix){
                hist[j].count[ix]++;
                hist[j].box[ix].add(ends);
            };
            add(0,_mm_cvtsi128_si32(at));
            add(1,_mm_extract_epi32(at,1));
            add(2,_mm_extract_epi32(at,2));
        }
        const unsigned present[3]={unsigned(_mm_cvtsi128_si32(active)),
                                   unsigned(_mm_extract_epi32(active,1)),unsigned(_mm_extract_epi32(active,2))};
        float best=1.e30f;
        for(int j=0;j<3;j++){
            float a=coord(centers.low,j),b=coord(centers.high,j);
            if(!(b-a>.0002f))continue;
            const auto& h=hist[j];
            // Empty bins repeat the previous split cost. Enumerating
            // occupied positions in order keeps the first such pivot.
            unsigned mask=present[j];
            if(!(mask&(mask-1)))continue;
            Box left,right;
            float cost[bins];
            unsigned n=0;
            // The suffix above an occupied bin is exactly the right
            // cost at the following pivot, even across a gap.
            unsigned rest=mask;
            int i=31-__builtin_clz(rest);
            while((rest^=1u<<i)!=0){
                right.add(h.box[i].ends);
                n+=h.count[i];
                i=31-__builtin_clz(rest);
                cost[i]=right.area()*n;
            }
            n=0;
            for(rest=mask;rest&(rest-1);rest&=rest-1){
                i=__builtin_ctz(rest);
                n+=h.count[i];
                left.add(h.box[i].ends);
                float price=left.area()*n+cost[i];
                if(price<best){best=price;axis=j;pivot=a+(b-a)*float(i+1)/bins;}
            }
        }
    }
#if defined(__AVX512F__) && defined(__AVX512BW__) && defined(__BMI2__) && defined(__GLIBCXX__)
    // Four centres and their source indices fit a register. The fourth
    // word stays with its centre during swaps and never enters a split test.
    static __m512 four(const Address* p){
        __m512 q;std::memcpy(&q,p,sizeof(q));return q;
    }
    static Range wideCenters(const Address* p,const Address* last){
        __m512 lo=_mm512_set1_ps(1.e30f),hi=_mm512_set1_ps(-1.e30f);
        auto fold=[&](__m512 v){
            lo=_mm512_min_ps(lo,v);hi=_mm512_max_ps(hi,v);
        };
        while(last-p>=4){fold(four(p));p+=4;}
        if(p!=last)fold(four(last-4));
        lo=_mm512_min_ps(lo,_mm512_shuffle_f32x4(lo,lo,0x4e));
        hi=_mm512_max_ps(hi,_mm512_shuffle_f32x4(hi,hi,0x4e));
        auto a=_mm_min_ps(_mm512_castps512_ps128(lo),_mm512_extractf32x4_ps(lo,1));
        auto b=_mm_max_ps(_mm512_castps512_ps128(hi),_mm512_extractf32x4_ps(hi,1));
        Range q;
        std::memcpy(&q.low,&a,sizeof(Vec));std::memcpy(&q.high,&b,sizeof(Vec));
        return q;
    }
    // Preserve libstdc++'s bidirectional partition, including the final
    // order of equal-depth surfaces. Its first misplaced left item swaps
    // with its last misplaced right item. A short tail is padded on the
    // right with false comparisons and therefore cannot be swapped in.
    struct Exchanges {
        alignas(64) uint8_t index[256][32]{};
        constexpr Exchanges(){
            for(unsigned mask=0;mask<256;mask++){
                unsigned item[8]={0,1,2,3,4,5,6,7};
                int a=0,b=7;
                for(;;){
                    while(a<8&&(mask&(1u<<a)))++a;
                    while(b>=0&&!(mask&(1u<<b)))--b;
                    if(a>=b)break;
                    const unsigned q=item[a];item[a++]=item[b];item[b--]=q;
                }
                for(unsigned j=0;j<32;j++)index[mask][j]=uint8_t(4*item[j/4]+(j&3));
            }
        }
    };
    static unsigned exchange(Address* first,unsigned n,int axis,float pivot){
        static constexpr Exchanges swaps{};
        const unsigned select=0x1111u<<axis;
        const unsigned tail=(1u<<(4*(n-4)))-1u;
        auto a=four(first),b=_mm512_maskz_loadu_ps(tail,first+4);
        auto limit=_mm512_set1_ps(pivot);
        unsigned lo=_mm512_mask_cmp_ps_mask(select,a,limit,_CMP_LT_OQ);
        unsigned hi=_mm512_mask_cmp_ps_mask(select&tail,b,limit,_CMP_LT_OQ);
        unsigned mask=_pext_u32(lo|(hi<<16),0x11111111u<<axis);
        unsigned count=__builtin_popcount(mask);
        if(mask!=((1u<<count)-1u)){
            auto permute=[&](unsigned offset){
                auto* ptr=reinterpret_cast<const __m128i*>(swaps.index[mask]+offset);
                return _mm512_permutex2var_ps(a,_mm512_cvtepu8_epi32(_mm_loadu_si128(ptr)),b);
            };
            auto x=permute(0),y=permute(16);
            std::memcpy(first,&x,sizeof(x));
            _mm512_mask_storeu_ps(first+4,tail,y);
        }
        return count;
    }
    // In a bidirectional partition the misplaced prefix entries are
    // consumed from the left, while misplaced suffix entries are taken
    // from the right. Only centre values enter the classification mask.
    static unsigned partitionRun(Address* first,unsigned n,int axis,float pivot){
        const unsigned select=0x1111u<<axis;
        const auto limit=_mm512_set1_ps(pivot);
        auto eight=[&](const Address* p){
            unsigned lo=_mm512_mask_cmp_ps_mask(select,four(p),limit,_CMP_LT_OQ);
            unsigned hi=_mm512_mask_cmp_ps_mask(select,four(p+4),limit,_CMP_LT_OQ);
            return _pext_u32(lo|(hi<<16),0x11111111u<<axis);
        };
        auto sixteen=[&](const Address* p){
            return eight(p)|(eight(p+8)<<8);
        };
        unsigned begin=0,left=0,right=0;
        // A strip can be visited repeatedly when the split is uneven.
        // Keep its unpaired positions in registers, avoiding another
        // full load over the addresses exchanged on the previous step.
        while(n>32){
            if(!left){
                left=sixteen(first)^0xffffu;
                if(!left){begin+=16;first+=16;n-=16;continue;}
            }
            if(!right){
                right=sixteen(first+n-16);
                if(!right){n-=16;continue;}
            }
            while(left&&right){
                unsigned i=__builtin_ctz(left);
                unsigned j=31u-__builtin_clz(right);
                std::swap(first[i],first[n-16+j]);
                left&=left-1;
                right^=1u<<j;
            }
            if(!left){begin+=16;first+=16;n-=16;}
            if(!right)n-=16;
        }
        if(n<9){
            if(n>=4)return begin+exchange(first,n,axis,pivot);
            auto it=std::partition(first,first+n,[&](const Address& q){return coord(q.center,axis)<pivot;});
            return begin+unsigned(it-first);
        }
        // The two end masks may overlap, but always read within the
        // current live sector and agree on every repeated comparison.
        unsigned mask=n<=16
            ? eight(first)|(eight(first+n-8)<<(n-8))
            : (left?(left^0xffffu):sixteen(first))|((right?right:sixteen(first+n-16))<<(n-16));
        unsigned count=__builtin_popcount(mask);
        unsigned wrong=mask^unsigned((1ull<<count)-1);
        while(wrong){
            unsigned i=__builtin_ctz(wrong),j=31u-__builtin_clz(wrong);
            std::swap(first[i],first[j]);
            wrong&=wrong-1;
            wrong^=1u<<j;
        }
        return begin+count;
    }
#endif
    static Range centersOf(const Address* first,const Address* last){
#if defined(__AVX512F__) && defined(__AVX512BW__) && defined(__BMI2__) && defined(__GLIBCXX__)
        if(last-first>=4)return wideCenters(first,last);
#endif
        __m128 low=_mm_set1_ps(1.e30f),high=_mm_set1_ps(-1.e30f);
        for(auto p=first;p!=last;++p){
            __m128 v;
            std::memcpy(&v,p,sizeof(v));
            v=_mm_blend_ps(v,_mm_setzero_ps(),8);
            low=_mm_min_ps(low,v);
            high=_mm_max_ps(high,v);
        }
        Range q;
        std::memcpy(&q.low,&low,sizeof(Vec));
        std::memcpy(&q.high,&high,sizeof(Vec));
        return q;
    }
    static constexpr size_t scratchLimit=1048576u/sizeof(Node);
    static Node* stage(size_t count){
        // Fixed and moving pages share one high-water mark per thread.
        // Never retain an oversize page or allow vector growth to exceed
        // the workspace budget after a run of smaller activations.
        static thread_local std::vector<Node> scratch;
        if(count>scratch.size()){
            auto target=std::min(scratchLimit,std::max(count,2*scratch.size()));
            scratch.reserve(target);
            scratch.resize(target);
        }
        return scratch.data();
    }
    // Final clusters contain at most three primitives. Their order
    // cannot change again. Share the original three form bounds with
    // both children when a thin rail separates from its broad wall.
    template<unsigned n>
    static void cluster(Node* draft,unsigned& used,unsigned k,unsigned first,const Range* pieces,const float* cost,float refine,int depth){
        Range box;
        for(unsigned j=0;j<n;++j)box.add(pieces[j]);
        draft[k].range=box;draft[k].count=0;
        if constexpr(n>1){
            float area=box.area();
            float a=cost[0],b=cost[n-1];
            float gain;
            bool pairFirst=false;
            if constexpr(n==2){
                gain=a*(area-pieces[0].area())+b*(area-pieces[1].area());
            }else{
                float c=cost[1];
                Range ab=pieces[1],bc=ab;
                ab.add(pieces[0]);bc.add(pieces[2]);
                float g0=a*(area-pieces[0].area())+(b+c)*(area-bc.area());
                float g1=b*(area-pieces[2].area())+(a+c)*(area-ab.area());
                gain=std::max(g0,g1);
                pairFirst=g1>g0;
            }
            if(gain>area*refine&&depth<=43){
                auto child=[&](){
                    return used++;
                };
                auto single=[&](unsigned i){
                    Range piece;
                    piece.add(pieces[i]);
                    draft[used++]={piece,first+i,1u};
                };
                if constexpr(n==2){
                    single(0);single(1);
                }else if(pairFirst){
                    cluster<2>(draft,used,child(),first,pieces,cost,refine,depth+1);
                    single(2);
                }else{
                    single(0);
                    cluster<2>(draft,used,child(),first+1,pieces+1,cost+1,refine,depth+1);
                }
                draft[k].offset=used;
                return;
            }
        }
        draft[k].offset=first;
        draft[k].count=n;
    }
    template<bool fixed>
    void assemble(const std::vector<Form>& source,Sector* sector,bool upperHalf,float refine,unsigned page){
        nodes.clear();leaves.clear();original.clear();
        // Parcel traversal never consumes emitter-to-source indices.
        const bool keep=!(page&1)&&::ephemeris::enabled();
        if(keep)original.reserve(source.size());
        if(source.empty())return;
        static thread_local WorkingSet scratch;
        WorkingSet local;
        if((page&8)&&!sector)std::swap(scratch,local);
        auto& current=sector?sector->input:local;
        auto& order=current.order;
        auto& boxes=current.boxes;
        unsigned begin=0,last;
        if(!upperHalf){
            order.reserve(source.size());
            if constexpr(fixed)boxes.reserve(source.size());
            for(unsigned i=0;i<source.size();i++){
                const auto& s=source[i];
                if(!(s.half.x>0&&s.half.y>0&&s.half.z>0)){
                    if constexpr(fixed)boxes.emplace_back();
                    continue;
                }
                if constexpr(fixed)boxes.push_back(Range::of(s));
                order.push_back({s.mid.f(),i});
            }
            last=unsigned(order.size());
            if(sector){
                // Partition once at the original root. Independent workers
                // descend into the two disjoint runs, both of which keep
                // the original order for exact equal-depth ties.
                if(last>3){
                    Range centers=centersOf(order.data(),order.data()+last);
                    int axis=centers.longest();
                    float pivot=.5f*(coord(centers.low,axis)+coord(centers.high,axis));
                    auto mid=std::partition(order.begin(),order.end(),[&](const Address& o){
                        return coord(o.center,axis)<pivot;
                    });
                    unsigned at=unsigned(mid-order.begin());
                    last=at==0||at==last?last/2:at;
                }
                sector->boundary.store(last,std::memory_order_release);
            }
        }else{
            while((begin=sector->boundary.load(std::memory_order_acquire))==~0u)_mm_pause();
            last=unsigned(order.size());
        }
        if(begin>=last)return;
        leaves.reserve(last-begin);
        // At most two positions per primitive minus one. For private
        // working sets, build the tree in reusable storage and publish
        // only the prefix claimed by the terminal refinement decisions.
        const size_t limit=2*size_t(last-begin)-1;
        std::vector<Node> localDraft;
        bool reusable=(page&8)&&limit<=scratchLimit;
        bool compact=reusable||(page&2);
        Node* draft;
        if(reusable)draft=stage(limit);
        else if(compact){localDraft.resize(limit);draft=localDraft.data();}
        else{nodes.resize(limit);draft=nodes.data();}
        unsigned used=0;
        // Static neighbourhoods use surface-area splits. Live traffic
        // changes its bounds every tick and uses a fast midpoint split.
        auto split=[&](auto& self,unsigned start,unsigned end,int depth)->void{
            unsigned k=used++;
            if(end-start<=3||depth>43){
                // Small clusters often contain one wide wall and a
                // thin ledge or a spray. Only subdivide where the saved
                // projected intersection work covers two more bounds.
                // Keep leaves in their original order, including ties.
                if(refine>0.f&&end-start>1&&end-start<=3&&depth<=43){
                    Range pieces[3];
                    float cost[3];
                    unsigned base=unsigned(leaves.size());
                    for(unsigned i=start;i<end;++i){
                        const auto& q=source[order[i].form];
                        if constexpr(fixed)pieces[i-start]=boxes[order[i].form];
                        else pieces[i-start]=Range::of(q);
                        if(keep)original.push_back(order[i].form);
                        leaves.emplace_back(q);
                        cost[i-start]=q.type==3?4.2f:
                            q.type>1&&colonies::nursery::leaves(q.origin)?3.4f:q.type==4?2.8f:1.8f;
                    }
                    if(end-start==2)cluster<2>(draft,used,k,base,pieces,cost,refine,depth);
                    else cluster<3>(draft,used,k,base,pieces,cost,refine,depth);
                    return;
                }
                draft[k]={{},unsigned(leaves.size()),end-start};
                for(unsigned i=start;i<end;i++){
                    // The next partition may change the order within
                    // this run, but cannot move any solid out of it.
                    // Never look across a concurrently built sector.
                    if constexpr(!fixed)if(last-i>32){
                        const auto& item=source[order[i+32].form];
                        __builtin_prefetch(&item,0,3);
                        __builtin_prefetch(&item.w,0,3);
                        __builtin_prefetch(&item.section,0,3);
                    }
                    const auto& q=source[order[i].form];
                    if constexpr(fixed)draft[k].range.add(boxes[order[i].form]);
                    else draft[k].range.add(Range::of(q));
                    if(keep)original.push_back(order[i].form);
                    leaves.emplace_back(q);
                }
                return;
            }
            Range centers=centersOf(order.data()+start,order.data()+end);
            int axis=centers.longest();
            float pivot=.5f*(coord(centers.low,axis)+coord(centers.high,axis));
            if constexpr(fixed)if(end-start>6){
                choosePlane(order,boxes.data(),start,end,centers,axis,pivot);
            }
            auto partition=[&](){
#if defined(__AVX512F__) && defined(__AVX512BW__) && defined(__BMI2__) && defined(__GLIBCXX__)
                auto first=order.data()+start;
                if(end-start<=8)return start+exchange(first,end-start,axis,pivot);
                return start+partitionRun(first,end-start,axis,pivot);
#else
                auto mid=std::partition(order.begin()+start,order.begin()+end,[&](const Address& o){
                    return coord(o.center,axis)<pivot;
                });
                return unsigned(mid-order.begin());
#endif
            };
            unsigned at=partition();
            if(at==start||at==end)at=(start+end)/2;
            self(self,start,at,depth+1);
            const auto right=used;
            self(self,at,end,depth+1);
            // Union the two completed boxes once. Repeating the union
            // over every primitive at each level gives identical bounds.
            draft[k].range=draft[k+1].range;
            draft[k].range.add(draft[right].range);
            draft[k].offset=used;draft[k].count=0;
        };
        split(split,begin,last,sector?1:0);
        if(compact)nodes.assign(draft,draft+used);
        else nodes.resize(used);
        if((page&8)&&!sector&&local.bytes()<=1048576u){
            local.reset();std::swap(scratch,local);
        }
    }
    void build(const std::vector<Form>& source,bool fixed=false,Sector* sector=nullptr,bool upperHalf=false,float refine=0.f,unsigned page=0){
        if(fixed)assemble<true>(source,sector,upperHalf,refine,page);
        else assemble<false>(source,sector,upperHalf,refine,page);
    }
    template<bool detail=false>
    __attribute__((noinline)) void intersect(Surface& ray,V p,V d)const{
        if constexpr(detail)if(reflect&&reflect(sheet,ray,p,d))return;
        // Ordered, stackless traversal. The first object in the fixed
        // ordering wins an equal-depth tie independent of packet width.
        auto inv=[](F x){return 1/signCopy(hi(absF(x),1.e-16f),x);};
        V scale(inv(d.x),inv(d.y),inv(d.z));
        for(unsigned i=0;i<nodes.size();){
            const auto& node=nodes[i];
            V a=(V(node.range.low)-p)*scale,z=(V(node.range.high)-p)*scale;
            F near=hi(lo(a.x,z.x),hi(lo(a.y,z.y),lo(a.z,z.z)));
            F far=lo(hi(a.x,z.x),lo(hi(a.y,z.y),hi(a.z,z.z)));
            if(!any(lo(far,ray.t)>hi(near,.00072f))){
                i=node.count?i+1:node.offset;
                continue;
            }
            for(unsigned j=0;j<node.count;j++)
                ray.sample<detail,true>(leaves[node.offset+j],d,p);
            ++i;
        }
        if(upper)upper->intersect<detail>(ray,p,d);
    }
};
struct Scene {
    const Tree *architecture=nullptr,*actors=nullptr;
    V eye=V(0);
    const umbra::Table* fixed=nullptr;
    const umbra::Table* moving=nullptr;
    const umbra::Table* secondary=nullptr;
    const umbra::Table* mobile=nullptr;
    // A nonzero portion of the emissive term is integrated by the
    // luminaire sampler. The grid retains occlusion and reflected light.
    float sampled=0.f;
    const void* pager=nullptr;
    F (*visit)(const void*,Surface&,V,V,bool,bool)=nullptr;
    F (*transport)(const void*,Surface&,V,V)=nullptr;
    // Enumerate the same resident leaves as the ray query, retaining
    // their parcel-local chart until a receiver asks for a small region.
    using Group=void(*)(void*,const Tree&,Vec,float);
    void (*neighbours)(const void*,const Range&,void*,Group)=nullptr;
    Vec (*pigment)(int)=nullptr;
    // Daytime direct sampling covers civic fixtures only. Angular
    // probes share this fact, independent of the requesting material.
    bool publicOnly=false;
    static bool overlaps(const Range& a,const Range& b){
        return a.high.x>=b.low.x&&a.low.x<=b.high.x&&a.high.y>=b.low.y&&a.low.y<=b.high.y&&
               a.high.z>=b.low.z&&a.low.z<=b.high.z;
    }
    void near(const Range& bounds,void* context,Group add)const{
        for(auto tree:{architecture,actors})for(;tree;tree=tree->upper)add(context,*tree,{},0.f);
        if(neighbours)neighbours(pager,bounds,context,add);
    }
    F companion(V p,V n,F width)const{
        F v=1;
        if(secondary&&secondary->side)v=secondary->visibility(p,n,width);
        if(mobile&&mobile->side&&any(v>0))v=lo(v,mobile->visibility(p,n,width));
        return v;
    }
    F visibility(V p,V n,F width)const{
        F v=1;
        if(fixed&&fixed->side)v=fixed->visibility(p,n,width);
        if(moving&&moving->side&&any(v>0))v=lo(v,moving->visibility(p,n,width));
        return v;
    }
    template<bool detail=false>
    F trace(Surface& hit,V origin,V direction,bool background=false)const{
        if(actors&&!actors->empty())actors->intersect<detail>(hit,origin,direction);
        if(architecture&&!architecture->empty())architecture->intersect<detail>(hit,origin,direction);
        return visit?visit(pager,hit,origin,direction,detail,background):F(0);
    }
    bool ready()const{return visit||(architecture&&!architecture->empty())||(actors&&!actors->empty());}
    F diffuse(Surface& ray,V p,V d)const{
        if(transport&&!actors&&!architecture)return transport(pager,ray,p,d);
        return trace<true>(ray,p,d);
    }
};
// Secondary rays need the world point, since a reflected wall can lie
// beyond the terminator or on a different side of a moving caster.
struct NearField;
// The directional estimator represents roughly one cell in the
// sampling measure. A small emitter cannot fill it. Estimate coverage
// from the solid angle of the oriented enclosure at the real hit.
struct SourceSupport {
    F density;
    float spread;
    F coverage(const Surface& hit)const{
        V h=hit.extents;
        V faces(h.y*h.z,h.x*h.z,h.x*h.y);
        F area=4.f*dot(absV(hit.incident),faces);
        // Receiver interpolation is a separable triangular filter. Its
        // second moment is spacing² / 6 in each tangent direction. Include
        // that lateral spread when moving a source across a broad cell.
        F weight=sat(area*density/hi(.000001f,sq(hit.t)+spread));
        return sel(area>0.f,weight,F(1));
    }
};
struct Contact {
    const Scene* scene;
    V point;
    float sampled=0.f;
    const NearField* local=nullptr;
    const SourceSupport* support=nullptr;
};
template<bool estimator=false,class Next>
inline V receive(Next& next,const Scene& scene,const Surface& s,V d,F width,F visible,V p,
                 const NearField* local=nullptr,const SourceSupport* support=nullptr){
    if constexpr(std::is_invocable_v<Next,const Surface&,V,F,F,const Contact*>){
        Contact site{&scene,p,estimator?scene.sampled:0.f,local,support};
        static const bool detail=[](){
            const char* p="1";return !p||*p!='0';
        }();
        return next(s,d,width,visible,scene.secondary||scene.mobile||detail||site.sampled>0||local?&site:nullptr);
    }else return next(s,d,width,visible);
}
}
