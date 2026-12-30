#pragma once
// Included in peri::geo::hydro after the channel structures and before
// Tile. The archive owns only fixed angular geometry and height data.
// Channel visibility, time-dependent water and flood apertures still
// use the ordinary solver and its own per-process storage.
namespace drainageStorage {
constexpr uint32_t invalid=0xffffffffu;
constexpr uint32_t maxArcs=(side+12)*(side+12);
inline uint32_t spread(uint32_t x){
    x=(x|(x<<8))&0x00ff00ffu;
    x=(x|(x<<4))&0x0f0f0f0fu;
    x=(x|(x<<2))&0x33333333u;
    return (x|(x<<1))&0x55555555u;
}
inline uint32_t code(Key p){
    if(unsigned(p.face)>=6||uint32_t(p.i)+4096u>=8192u||uint32_t(p.j)+4096u>=8192u)return invalid;
    return (uint32_t(p.face)<<26)|spread(uint32_t(p.i+4096))|(spread(uint32_t(p.j+4096))<<1);
}
// All records are multiples of eight bytes. No addresses, synchronization
// objects or process-local lifetime flags are ever read from the archive.
inline uint32_t check(const void* ptr,size_t bytes){
    const auto* p=static_cast<const unsigned char*>(ptr);
    uint64_t value=0xffffffffu;
    for(size_t i=0;i<bytes;i+=8){
        uint64_t word;
        std::memcpy(&word,p+i,8);
        value=_mm_crc32_u64(value,word);
    }
    return ~uint32_t(value);
}
template<class A,class=void> struct Marine:std::false_type {};
template<class A> struct Marine<A,std::void_t<decltype(A::seaward)>>:std::true_type {};
template<class A,class=void> struct Regional:std::false_type {};
template<class A> struct Regional<A,std::void_t<decltype(A::regional)>>:std::true_type {};
template<class A> struct Outlet {
    static uint32_t flags(const A& q){
        uint32_t value=unsigned(q.receiving);
        if constexpr(Marine<A>::value)value|=unsigned(q.seaward)<<1;
        if constexpr(Regional<A>::value)value|=unsigned(q.regional)<<2;
        value|=unsigned(q.established)<<3;
        return value;
    }
    static void set(A& q,uint32_t bits){
        q.receiving=bits&1;
        if constexpr(Marine<A>::value)q.seaward=(bits&2)!=0;
        if constexpr(Regional<A>::value)q.regional=(bits&4)!=0;
        q.established=typename A::Supply((bits>>3)&3u);
    }
};
static_assert(std::is_standard_layout_v<Arc>&&std::is_trivially_copyable_v<Arc>);
static_assert(sizeof(Vec)==12&&offsetof(Arc,receiving)==156&&offsetof(Arc,section)==160);
struct Record {
    // All values up to the flags are tightly packed float or uint32_t
    // fields. These include the entire projected arc bounding rectangle.
    uint32_t words[39];
    uint32_t flags;
    double from,to;
    static Record freeze(const Arc& a){
        Record out{};
        std::memcpy(out.words,&a,sizeof out.words);
        out.flags=Outlet<Arc>::flags(a);
        out.from=a.section->from;out.to=a.section->to;
        return out;
    }
    void install(Arc& a,Section& s)const{
        std::memcpy(static_cast<void*>(&a),words,sizeof words);
        Outlet<Arc>::set(a,flags);
        s.from=from;s.to=to;
        a.section=&s;
    }
};
static_assert(sizeof(Record)==176);
struct Entry {uint32_t key,first,count,crc;};
static_assert(sizeof(Entry)==16);
struct Header {
    uint32_t tag=0x314d5342u,version=3,bytes=sizeof(Record),unit=span;
    uint64_t revision=PERI_WATERSHED_REV;
    uint32_t tiles=0,records=0,directory=0,projection=0;
    uint32_t maps[3][32]{};
    uint32_t karstDigest=0,padding[21]{};
    static Header current(const uint32_t* rivers){
        Header h{};
        auto p=plates::pelagos().header;
        auto q=fan::incision::active.header;
        // An older incision chart can select either projection at
        // process launch. Its file header stays the same in both modes.
        h.projection=unsigned(q&&fan::incision::mantleActive);
        // A change of regional recharge can alter the contributing
        // area even on a tile whose own limestone fraction is zero.
        h.karstDigest=karst::active.digest;
        if(p)std::memcpy(h.maps[0],p,128);
        if(q)std::memcpy(h.maps[1],q,128);
        if(rivers)std::memcpy(h.maps[2],rivers-32,128);
        return h;
    }
    size_t start()const{return sizeof(*this)+size_t(tiles)*sizeof(Entry);}
    size_t length()const{return start()+size_t(records)*sizeof(Record);}
};
static_assert(sizeof(Header)==512);
#ifdef PERI_WATERSHED_TEST
inline std::atomic<uint64_t> hits{0},miss{0},rejected{0};
#endif
struct Reader {
    const Header* header=nullptr;
    const Entry* entries=nullptr;
    const Record* records=nullptr;
    explicit Reader(const char* path,const uint32_t* rivers=nullptr,bool warm=true){
        if(!path||!*path||!PERI_WATERSHED_REV)return;
        int fd=open(path,O_RDONLY|O_CLOEXEC|O_NONBLOCK);
        if(fd<0)return;
        struct stat st{};
        if(fstat(fd,&st)!=0||!S_ISREG(st.st_mode)||st.st_size<off_t(sizeof(Header))){
            close(fd);return;
        }
        size_t bytes=size_t(st.st_size);
        void* data=mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,fd,0);
        close(fd);
        if(data==MAP_FAILED)return;
        const auto* h=static_cast<const Header*>(data);
        auto required=Header::current(rivers);
        required.tiles=h->tiles;required.records=h->records;required.directory=h->directory;
        const auto* index=reinterpret_cast<const Entry*>(h+1);
        bool valid=h->tiles&&h->length()==bytes&&std::memcmp(&required,h,sizeof required)==0&&
                   check(index,size_t(h->tiles)*sizeof(Entry))==h->directory;
        uint64_t cursor=0;
        for(uint32_t i=0;valid&&i<h->tiles;++i){
            const auto& e=index[i];
            valid=e.count<=maxArcs&&e.first==cursor&&e.key!=invalid&&(!i||e.key>index[i-1].key);
            cursor+=e.count;
        }
        if(!valid||cursor!=h->records){munmap(data,bytes);return;}
        header=h;entries=index;
        records=reinterpret_cast<const Record*>(index+h->tiles);
        // An optional leading range can be faulted in before admission.
        if(!warm)return;
        if(const char* raw=std::getenv("PERI_DRAINAGE_PREFETCH_MIB")){
            char* end=nullptr;
            auto mib=std::strtoull(raw,&end,10);
            if(raw!=end&&!*end&&mib&&mib<=131072){
                size_t length=std::min(bytes,size_t(mib)<<20);
#ifdef MADV_POPULATE_READ
                if(madvise(data,length,MADV_POPULATE_READ)==0)return;
#endif
                madvise(data,length,MADV_WILLNEED);
            }
        }
    }
    ~Reader(){if(header)munmap(const_cast<Header*>(header),header->length());}
    Reader(const Reader&)=delete;
    Reader& operator=(const Reader&)=delete;
    const Entry* find(Key k)const{
        if(!header)return nullptr;
        const uint32_t target=code(k);
        const auto* last=entries+header->tiles;
        const auto* e=std::lower_bound(entries,last,target,[](const Entry& a,uint32_t b){return a.key<b;});
        if(e==last||e->key!=target)return nullptr;
        if(check(records+e->first,e->count*sizeof(Record))!=e->crc){
#ifdef PERI_WATERSHED_TEST
            rejected.fetch_add(1,std::memory_order_relaxed);
#endif
            return nullptr;
        }
        return e;
    }
    template<class Tile> bool restore(Tile& t)const{
        const Entry* e=find(t.key);
#ifdef PERI_WATERSHED_TEST
        (e?hits:miss).fetch_add(1,std::memory_order_relaxed);
#endif
        if(!e)return false;
        if(!e->count){t.local.index.resize(1);t.wide.index.resize(1);return true;}
        t.arcs.resize(e->count);
        t.sections=std::make_unique<Section[]>(e->count);
        for(unsigned j=0;j<e->count;j++)records[e->first+j].install(t.arcs[j],t.sections[j]);
        // Both lookup meshes use the original in-order culling scatter.
        // Omitting those redundant index vectors saves a large fraction
        // of a wet page and keeps every caller's Mesh API unchanged.
        t.local.build(t.arcs);t.wide.build(t.arcs);
        return true;
    }
};
}
