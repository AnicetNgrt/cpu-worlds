#include "city/render/civ-far-shared.hpp"
namespace peri::civ {
void FarStore::renew(){
        const World& o=*world;const auto large=[](u32 now,u32 start,u32 limit){return now>limit&&now>start+start/2;};if(!large(o.points,o.startPoints,48000)&&!large(o.patches,o.startPatches,60000))return;
        // How far back: as many positions of the suns as fit about 45,000 patches, at most 40, always the last one. So the next renewal is never far from here and the store cannot fill up and stay full.
        u32 age[41]{};for(u32 i=0;i<World::pointSlots;++i)if(const Point* q=o.point[i].load(std::memory_order_acquire)){const u32 a=epoch-std::min(epoch,q->used.load(std::memory_order_relaxed));if(a<=40)++age[a];}
        const double each=double(o.patches)/std::max(1u,o.points.load());u32 back=1,sum=age[0]+age[1];while(back<40&&(sum+age[back+1])*each<=45000)sum+=age[++back];
        auto n=std::make_shared<World>();const u32 since=epoch>back?epoch-back:0;std::vector<u32> to(World::patchSlots,none);
        const auto carry=[&](u32 i)->u32{if(i==none)return none;if(to[i]!=none)return to[i];const Patch& q=*o.patch[i].load(std::memory_order_acquire);auto c=std::make_unique<Patch>();c->name=q.name;c->used=q.used.load();std::copy(&q.p[0][0],&q.p[0][0]+3*samples,&c->p[0][0]);std::copy(&q.n[0][0],&q.n[0][0]+2*samples,&c->n[0][0]);c->count=q.count;std::copy(q.tint,q.tint+3,c->tint);std::copy(q.sees,q.sees+links,c->sees);for(int k=0;k<16;++k)c->net[k]=q.net[k].load();return to[i]=n->keep(std::move(c));};
        for(u32 i=0;i<World::pointSlots;++i){const Point* q=o.point[i].load(std::memory_order_acquire);if(!q||q->used.load(std::memory_order_relaxed)<since)continue;auto c=std::make_unique<Point>();c->key=q->key;c->used=q->used.load();bool whole=true;for(int k=0;k<dirs;++k){const auto count=__atomic_load_n(&q->open[size_t(k)],__ATOMIC_ACQUIRE);
            c->open[size_t(k)]=count;
            if(count==255){c->wall[size_t(k)]=none;continue;}
            c->wall[size_t(k)]=carry(q->wall[size_t(k)]);whole=whole&&(count==rays||c->wall[size_t(k)]!=none);}if(whole)n->keep(c);}
        lostBefore+=o.lost.load();n->startPoints=n->points;n->startPatches=n->patches;world=std::move(n);++renewed;}
FarLight FarStore::on(const Now& t,const double* p,const double* d,int grid,int leg){
    // Keep a small set of the current trilinear stencils for each
    // direction and leg. These are the individual point light samples,
    // before interpolation. Never force a lookup at a zero-weight corner.
    const int n=wayName(d);
    const double spacing=cell*(1<<grid);
    int c[3];float f[3];
    for(int a=0;a<3;++a){
        const double q=p[a]/spacing,l=std::floor(q);
        c[a]=int(l);f[a]=float(q-l);
    }
    const auto tag=pack(grid+8*leg,c[0],c[1],c[2]);
    struct alignas(64) Table {
        u64 key;u32 epoch,valid;
        alignas(32) float wall[8];
        float channels[8][10];
    };
    constexpr unsigned sets=16;
    static thread_local Table bins[dirs*2][sets];
    static thread_local std::weak_ptr<World> live;
    if(live.owner_before(t.world)||t.world.owner_before(live)){
        live=t.world;
        for(auto& row:bins)for(auto& b:row)b.valid=0;
    }
    auto& memo=bins[n+(leg&1)*dirs][World::hash(tag)&(sets-1)];
    if(memo.key!=tag||memo.epoch!=t.epoch){
        memo.key=tag;memo.epoch=t.epoch;memo.valid=0;
    }
    auto weight=[](__mmask8 right,float s){
        return _mm256_mask_blend_ps(right,_mm256_set1_ps(1-s),_mm256_set1_ps(s));
    };
    auto w=(weight(0xaa,f[0])*weight(0xcc,f[1]))*weight(0xf0,f[2]);
    unsigned active=_mm256_cmp_ps_mask(w,_mm256_setzero_ps(),_CMP_GT_OQ);
    for(unsigned missing=active&~memo.valid;missing;missing&=missing-1){
        int k=__builtin_ctz(missing);
        auto key=pack(grid+8*leg,c[0]+(k&1),c[1]+(k>>1&1),c[2]+(k>>2&1));
        std::unique_ptr<Point> own;
        Point* q=t.world->findPoint(key);
        if(!q){
            ++madePoints;
            own=std::make_unique<Point>();
            own->key=key;own->open.fill(255);own->wall.fill(none);
            q=t.world->keep(own);
            if(!q)q=own.get();
        }
        if(q->used.load(std::memory_order_relaxed)!=t.epoch)
            q->used.store(t.epoch,std::memory_order_relaxed);
        auto count=__atomic_load_n(&q->open[size_t(n)],__ATOMIC_ACQUIRE);
        if(count==255){
            direction(*t.world,q,n);
            count=__atomic_load_n(&q->open[size_t(n)],__ATOMIC_ACQUIRE);
        }
        auto& channels=memo.channels[k];
        channels[0]=count*(1.f/rays);
        memo.wall[k]=1-channels[0];
        if(count<rays)light(t,q->wall[size_t(n)],channels+1);
        else std::fill_n(channels+1,9,0.f);
        if(own.get()!=q){
            memo.valid|=1u<<k;
        }
    }
    // One vector holds visibility and the nine RGB channels. Open
    // receives w, the rest receive w*(1-open). Retain corner order.
    auto weightWall=w*_mm256_load_ps(memo.wall);
    auto sum=_mm512_setzero_ps();
    auto add=[&](int i){
        auto v=_mm512_mask_blend_ps(1,_mm512_set1_ps(weightWall[i]),_mm512_set1_ps(w[i]));
        sum+=v*_mm512_maskz_loadu_ps(0x3ff,memo.channels[i]);
    };
    if(active==255){
        #pragma clang loop unroll(full)
        for(int i=0;i<8;i++)add(i);
    }else{
        for(;active;active&=active-1)add(__builtin_ctz(active));
    }
    FarLight s;
    s.open=sum[0];
    for(int a=0;a<3;++a){
        s.sky[a]=sum[a+1];s.sun[0][a]=sum[4+a];s.sun[1][a]=sum[7+a];
    }
    return s;
}
FarStore::u32 FarStore::patchOf(World& w,u64 name){
    int i=w.findPatch(name);if(i>=0)return u32(i);
    // Only the first constructor for this hash bucket asks the geometry.
    static std::mutex reserved[512];
    std::lock_guard<std::mutex> gate(reserved[World::hash(name)&511u]);
    i=w.findPatch(name);if(i>=0)return u32(i);
    return w.keep(makePatch(name));
}
void FarStore::light(const Now& t,u32 id,float* out){
        if(id==none){for(int a=0;a<9;++a)out[a]=a<3?.1f:0.f;return;}
        Patch& q=*t.world->patch[id].load(std::memory_order_acquire);auto& kept=q.now[t.epoch&3];const u64 tag=u64(1+(t.epoch>>2)%65535)<<48;u64 v[3];bool good=true;for(int k=0;k<3;++k){v[k]=kept[k].load(std::memory_order_relaxed);good=good&&(v[k]>>48)==(tag>>48);}
        if(!good){
            // Other threads can consume the three tagged words directly.
            // Recheck on ownership to avoid repeating all sun-disc probes.
            // No patch constructor enters light().
            static std::mutex slots[512];
            std::lock_guard<std::mutex> hold(slots[id&511u]);
            good=true;
            for(int k=0;k<3;++k){v[k]=kept[k].load(std::memory_order_relaxed);good=good&&(v[k]>>48)==(tag>>48);}
            if(!good){
            if(q.ready.load(std::memory_order_acquire)!=2)ready(*t.world,q);float s[9];for(int a=0;a<3;++a)s[a]=q.sky[a];for(int k=0;k<2;++k){const auto beam=direct(t,q,k);for(int a=0;a<3;++a)s[3+3*k+a]=beam;for(u32 e:q.link){if(e==none)continue;Patch& o=*t.world->patch[e].load(std::memory_order_acquire);const float b=direct(t,o,k)/links;for(int a=0;a<3;++a)s[3+3*k+a]+=b*o.tint[a];}for(int a=0;a<3;++a)s[3+3*k+a]*=q.tint[a];}
            for(int k=0;k<3;++k){v[k]=tag;for(int a=0;a<3;++a)v[k]|=u64(u16(std::clamp(s[3*k+a]/unit+.5f,0.f,65535.f)))<<(16*a);kept[k].store(v[k],std::memory_order_relaxed);}}
        }
        // The high sixteen bits of each atomic word are its sun
        // epoch. Gather the remaining nine fields in original order.
        auto words=_mm256_setr_epi64x(v[0],v[1],v[2],0);
        auto pick=_mm256_setr_epi16(0,1,2,4,5,6,8,9,10,0,0,0,0,0,0,0);
        auto packed=_mm256_permutexvar_epi16(pick,words);
        auto unpacked=_mm512_cvtepu16_epi32(packed);
        _mm512_mask_storeu_ps(out,0x1ff,_mm512_cvtepi32_ps(unpacked)*_mm512_set1_ps(unit));
}
}
