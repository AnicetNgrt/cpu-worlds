#pragma once
#include <array>
#include <memory>
#include <mutex>
#include <deque>
#include <unordered_map>

namespace peri::metropolis::paging {
// World-fixed casts have their own cache. Primary and reflected rays use
// a lot-relative frame, while these vertices retain their absolute doubles.
// A Library owns one bank for its exact immutable parcel array.
struct CastBank {
    using Form=colonies::Form;
    using Pt=colonies::Pt;
    static constexpr unsigned sectorBits=3,sectors=1u<<sectorBits,group=8;
    static unsigned mode(){
        static const unsigned value=[](){
            const char* p=std::getenv("PERI_CAST_BANK");
            return p?unsigned(std::atoi(p)&7):7u;
        }();
        return value;
    }
    static size_t limit(){
        static const size_t size=[](){
            const char* p=std::getenv("PERI_CAST_MIB");
            return (size_t(p?std::clamp(std::atoi(p),0,256):64)<<20)/sectors;
        }();
        return size;
    }
#ifdef PERI_CAST_TRACE
    struct Metrics {
        uint64_t calls,misses,source,issued,coarse,culled,evicted,large,created,build,append;
    };
    static inline thread_local Metrics stats{};
#endif
    // Keep source order within a lot. This matters when coplanar beams
    // or nearly coincident glass surfaces share a shadow receiver.
    struct Bounds {
        Pt center,half;
        unsigned feather=0;
        bool outside(Pt n,double t,double radius)const{
            return std::abs(n.dp(center)-t)>radius+std::abs(n.x)*half.x+
                                      std::abs(n.y)*half.y+std::abs(n.z)*half.z;
        }
    };
    struct Cast {
        std::vector<Form> forms;
        std::vector<Bounds> bounds;
        explicit Cast(Parcel lot,bool full,bool fading){
            yard::Kit high;
            if(full)developSite(high,lot);
            else architecture::Builder(high,lot).construct(false);
            forms.swap(high.parts);
            if(forms.capacity()>forms.size()+32)forms.shrink_to_fit();
            bounds.resize((forms.size()+group-1)/group);
            if(fading){
                yard::Kit low;
                --lot.detail;developSite(low,lot);
                size_t k=0;
                for(size_t j=0;j<forms.size();j++){
                    if(k<low.parts.size()&&!std::memcmp(&low.parts[k],&forms[j],offsetof(Form,origin)+4))++k;
                    else bounds[j/group].feather|=1u<<(j%group);
                }
                if(k<low.parts.size())for(auto& part:bounds)part.feather=0;
            }
            if(!(mode()&2))return;
            for(size_t i=0;i<bounds.size();i++){
                size_t a=i*group,b=std::min(forms.size(),a+group);
                Pt low=forms[a].mid,high=low;
                auto expand=[](double e,double u,double v,double w,Pt h,double& lower,double& upper){
                    double r=std::abs(u)*h.x+std::abs(v)*h.y+std::abs(w)*h.z;
                    lower=std::min(lower,e-r);
                    upper=std::max(upper,e+r);
                };
                for(size_t j=a;j<b;++j){
                    auto& q=forms[j];
                    expand(q.mid.x,q.u.x,q.v.x,q.w.x,q.half,low.x,high.x);
                    expand(q.mid.y,q.u.y,q.v.y,q.w.y,q.half,low.y,high.y);
                    expand(q.mid.z,q.u.z,q.v.z,q.w.z,q.half,low.z,high.z);
                }
                bounds[i].center=(low+high)*.5;
                bounds[i].half=(high-low)*.5;
            }
        }
        size_t bytes()const{
            // Include the control block, map node and FIFO address.
            return sizeof(Cast)+128+forms.capacity()*sizeof(Form)+bounds.capacity()*sizeof(Bounds);
        }
        void append(std::vector<Form>& list,Pt a,Pt b,double u,double v,double radius,float fraction)const{
            unsigned mode=CastBank::mode();
            if(!(mode&6)&&!fraction){
                list.insert(list.end(),forms.begin(),forms.end());
                return;
            }
            for(size_t i=0;i<bounds.size();++i){
                auto& cell=bounds[i];
                if((mode&2)&&(cell.outside(a,u,radius)||cell.outside(b,v,radius)))continue;
                size_t start=i*group,end=std::min(forms.size(),start+group);
                if(!(mode&4)&&!cell.feather){
                    list.insert(list.end(),forms.begin()+start,forms.begin()+end);
                    continue;
                }
                for(size_t j=start;j<end;++j){
                    auto& q=forms[j];
                    if(mode&4){
                        auto off=[&](Pt n,double t){
                            return std::abs(n.dp(q.mid)-t)>radius+std::abs(n.dp(q.u))*q.half.x+
                                    std::abs(n.dp(q.v))*q.half.y+std::abs(n.dp(q.w))*q.half.z;
                        };
                        if(off(a,u)||off(b,v))continue;
                    }
                    list.push_back(q);
                    if(!(cell.feather&(1u<<(j-start))))continue;
                    auto& shape=list.back();
                    if(shape.type>1&&colonies::nursery::leaves(shape.origin)){
                        shape.section.dx=-fraction;
                        shape.origin=-1.f-shape.origin;
                    }else shape.origin=-fraction;
                }
            }
        }
    };
    using Handle=std::shared_ptr<const Cast>;
    // A tile borrows immutable shapes directly. Fading materials and
    // animated vehicles have per-frame values. Their exact positions in
    // the original order are restored after the growth of the live kit.
    struct View {
        std::vector<const Form*> ref;
        std::vector<size_t> moving;
        std::vector<Handle> roots;
        void begin(){
            ref.clear();moving.clear();roots.clear();
        }
        void live(size_t n){
            if(!n)return;
            for(size_t j=0;j<n;j++)moving.push_back(ref.size()+j);
            ref.resize(ref.size()+n,nullptr);
        }
        void finish(const std::vector<Form>& list){
            for(size_t i=0;i<moving.size();i++)ref[moving[i]]=&list[i];
        }
        size_t size()const{return ref.size();}
        const Form& operator[](size_t i)const{return *ref[i];}
        void release(){
            roots.clear();
            if(ref.capacity()>393216)std::vector<const Form*>().swap(ref);
            if(moving.capacity()>98304)std::vector<size_t>().swap(moving);
            if(roots.capacity()>16384)std::vector<Handle>().swap(roots);
        }
    };
    struct Bank {
        std::mutex guard;
        // Several adjacent projection cells can revisit the same
        // developed parcel, with many single-use sites in between.
        // Keep the reuse bit in the directory under guard. Readers
        // continue to own a completely immutable geometry object.
        struct Entry {
            Handle shape;
            bool reused=false;
            explicit Entry(Handle h):shape(std::move(h)){}
        };
        std::unordered_map<unsigned,Entry> stored;
        std::deque<unsigned> order;
        size_t used=0;
        Handle find(unsigned address){
            std::lock_guard<std::mutex> hold(guard);
            auto it=stored.find(address);
            if(it==stored.end())return {};
            it->second.reused=true;
            return it->second.shape;
        }
        Handle get(unsigned address,const Parcel& lot,bool full,bool fading,std::mutex& ticket){
            if(auto existing=find(address))return existing;
            std::lock_guard<std::mutex> issue(ticket);
            if(auto existing=find(address))return existing;
#ifdef PERI_CAST_TRACE
            stats.misses++;
            auto begin=__rdtsc();
#endif
            auto value=std::make_shared<const Cast>(lot,full,fading);
            size_t bytes=value->bytes(),capacity=limit();
#ifdef PERI_CAST_TRACE
            stats.created+=bytes;
            stats.large+=bytes>capacity;
            stats.build+=__rdtsc()-begin;
#endif
            if(bytes>capacity)return value;
            std::lock_guard<std::mutex> hold(guard);
            while(!order.empty()&&used+bytes>capacity){
                auto old=stored.find(order.front());
                // A hit earns one extra turn. No reader can replenish
                // the bit until this insertion finishes, so even a
                // completely hot directory drains within two passes.
                if(old->second.reused){
                    order.push_back(old->first);
                    order.pop_front();
                    old->second.reused=false;
                    continue;
                }
                used-=old->second.shape->bytes();
                stored.erase(old);
                order.pop_front();
#ifdef PERI_CAST_TRACE
                ++stats.evicted;
#endif
            }
            stored.emplace(address,value);
            order.push_back(address);used+=bytes;
            return value;
        }
    };
    mutable std::array<Bank,sectors> buckets;
    // Construction runs without holding a directory lock. Only equal keys
    // (or a collision in this small table) wait for the same cold geometry.
    mutable std::array<std::mutex,127> preparing;
    static unsigned projection(){
        static const unsigned bits=[](){
            const char* p=std::getenv("PERI_CAST_VIEW");
            return p?unsigned(std::atoi(p)&1):1u;
        }();return bits;
    }
    void admit(View& view,std::vector<Form>& active,unsigned id,const Parcel& lot,bool full,
                Pt a,Pt b,double u,double v,double radius,float fraction,Pt n,double floor)const{
        bool fading=fraction>0;
        unsigned key=id*32u+lot.detail+(full?8u:0u)+(fading?16u:0u);
        auto owner=buckets[(key*1315423911u)>>(32-sectorBits)].get(key,lot,full,fading,
                                                    preparing[key%preparing.size()]);
        const auto& forms=owner->forms;
        auto& dst=view.ref;
        size_t first=dst.size();
#ifdef PERI_CAST_TRACE
        stats.source+=forms.size();stats.calls++;stats.coarse+=fading;
        auto then=__rdtsc();
#endif
        unsigned flags=mode();
        if(dst.capacity()-dst.size()<forms.size()&&forms.size()<4096)
            dst.reserve(std::max(size_t(1024),std::max(dst.size()*2,dst.size()+forms.size())));
        for(size_t i=0;i<owner->bounds.size();++i){
            auto& cell=owner->bounds[i];
            // The final lens uses float depth. Leave 125 mm slack
            // in this double broad phase over the 66 km city frame.
            if(n.dp(cell.center)+std::abs(n.x)*cell.half.x+std::abs(n.y)*cell.half.y+
               std::abs(n.z)*cell.half.z+.125<floor)continue;
            bool fullBand=false;
            if(flags&2){
                auto classify=[&](Pt n,double t)->int{
                    const double extent=std::abs(n.x)*cell.half.x+std::abs(n.y)*cell.half.y+std::abs(n.z)*cell.half.z;
                    const double d=std::abs(n.dp(cell.center)-t);
                    if(d>radius+extent)return -1;
                    return d+extent<radius-.000001?1:0;
                };
                int x=classify(a,u);if(x<0)continue;
                int y=classify(b,v);if(y<0)continue;
                fullBand=x&&y;
            }
            size_t start=i*group,end=std::min(forms.size(),start+group);
            if((fullBand||!(flags&4))&&!cell.feather){
                size_t base=dst.size();
                dst.resize(base+end-start);
                for(size_t j=start;j<end;++j)dst[base+j-start]=&forms[j];
                continue;
            }
            for(size_t j=start;j<end;++j){
                auto& q=forms[j];
                if((flags&4)&&!fullBand){
                    auto off=[&](Pt n,double t){
                        return std::abs(n.dp(q.mid)-t)>radius+std::abs(n.dp(q.u))*q.half.x+
                            std::abs(n.dp(q.v))*q.half.y+std::abs(n.dp(q.w))*q.half.z;
                    };
                    if(off(a,u)||off(b,v))continue;
                }
                if(!(cell.feather&(1u<<(j-start))))dst.push_back(&q);
                else{
                    active.push_back(q);
                    auto& shape=active.back();
                    if(shape.type>1&&colonies::nursery::leaves(shape.origin)){
                        shape.section.dx=-fraction;
                        shape.origin=-1.f-shape.origin;
                    }else shape.origin=-fraction;
                    view.live(1);
                }
            }
        }
        if(dst.size()!=first)view.roots.push_back(std::move(owner));
#ifdef PERI_CAST_TRACE
        stats.append+=__rdtsc()-then;
        stats.issued+=dst.size()-first;stats.culled+=dst.size()==first;
#endif
    }
    void append(std::vector<Form>& list,unsigned id,const Parcel& lot,bool full,
                Pt a,Pt b,double u,double v,double radius,float fraction)const{
        bool fading=fraction>0;
        unsigned key=id*32u+lot.detail+(full?8u:0u)+(fading?16u:0u);
        auto owner=buckets[(key*1315423911u)>>(32-sectorBits)].get(key,lot,full,fading,
                                                    preparing[key%preparing.size()]);
#ifdef PERI_CAST_TRACE
        size_t count=list.size();
        stats.source+=owner->forms.size();stats.calls++;stats.coarse+=fading;
        auto then=__rdtsc();
#endif
        owner->append(list,a,b,u,v,radius,fraction);
#ifdef PERI_CAST_TRACE
        stats.append+=__rdtsc()-then;
        stats.issued+=list.size()-count;stats.culled+=list.size()==count;
#endif
    }
};
}
