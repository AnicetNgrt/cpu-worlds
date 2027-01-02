#pragma once
// The full cloud calculation still runs on every startup. Store just
// the immutable, quantised column coefficients in clean pages that the
// OS can evict during heavy use by other worlds. The neighbouring-rank
// lookup uses the same pointer and the same two bytes per coefficient
// with or without a writable cache.
struct PressureField {
    std::vector<uint16_t> owned;
    const uint16_t* values=nullptr;
    void* file=nullptr;
    size_t bytes=0,length=0;
    bool reused=false;
    const uint16_t* data()const{return values;}
    size_t size()const{return length;}
    PressureField()=default;
    PressureField(const PressureField&)=delete;
    PressureField& operator=(const PressureField&)=delete;
    ~PressureField(){if(file)::munmap(file,bytes);}

    // The fingerprint rejects stale sources before touching their
    // columns. Every value must also match a fresh solve bit for bit.
    struct Header {
        char magic[8];
        uint64_t volume,elements;
        uint32_t width,depth,knots,bits;
        uint32_t source[4];
        uint64_t revision;
    };
    static_assert(sizeof(Header)==64);
    static void identify(const uint8_t* src,size_t n,uint32_t* sums){
        uint64_t sum[4]={};
        while(n>=32){
            for(int i=0;i<4;i++){
                uint64_t word;
                std::memcpy(&word,src+8*i,8);
                sum[i]=_mm_crc32_u64(sum[i],word);
            }
            n-=32;src+=32;
        }
        for(size_t i=0;i<n;i++)sum[i&3]=_mm_crc32_u8(sum[i&3],src[i]);
        for(int i=0;i<4;i++)sums[i]=uint32_t(sum[i]);
    }
    uint32_t identity[4]={};
    size_t volume=0;
    void capture(const uint8_t* source,size_t size){
        const auto* path=std::getenv("PERI_SKY_CACHE");
        if(path&&*path){identify(source,size,identity);volume=size;}
    }
    template<class Chunks>
    bool map(const char* root,int width,int depth,int knots,const Chunks& chunks){
        if(!root||!*root||!volume)return false;
        Header stamp{{'C','W','P','R','E','S','0','1'},volume,length,
                     uint32_t(width),uint32_t(depth),uint32_t(knots),16,{},1};
        std::memcpy(stamp.source,identity,sizeof identity);
        const uint64_t complete=0x43575052444f4e45ULL;
        const size_t total=sizeof(stamp)+length*2+sizeof(complete);
        auto verify=[&](const char* path){
            const int fd=::open(path,O_RDONLY|O_CLOEXEC|O_NONBLOCK|O_NOFOLLOW);
            if(fd<0)return false;
            struct stat st{};
            const bool regular=::fstat(fd,&st)==0&&S_ISREG(st.st_mode)&&size_t(st.st_size)==total;
            void* p=regular?::mmap(nullptr,total,PROT_READ,MAP_PRIVATE,fd,0):MAP_FAILED;
            ::close(fd);
            if(p==MAP_FAILED)return false;
            const auto* start=static_cast<const uint8_t*>(p)+sizeof(stamp);
            size_t offset=0,released=0;
            const bool valid=std::memcmp(p,&stamp,sizeof(stamp))==0&&
                std::memcmp(start+length*2,&complete,sizeof(complete))==0&&
                chunks([&](const uint16_t* data,size_t n){
                    if(n>length-offset||std::memcmp(start+2*offset,data,2*n)!=0)return false;
                    offset+=n;
                    constexpr size_t stripe=1u<<20;
                    if(offset*2>=released+stripe){
                        ::madvise(static_cast<uint8_t*>(p)+released,stripe,MADV_DONTNEED);
                        released+=stripe;
                    }
                    return true;
                })&&offset==length;
            if(!valid){::munmap(p,total);return false;}
            bytes=total;file=p;values=reinterpret_cast<const uint16_t*>(start);
            ::madvise(p,total,MADV_DONTNEED);
            return true;
        };
        const std::string name=std::string(root)+"/near-pressure.cwp";
        if(verify(name.c_str())){reused=true;return true;}
        // No other reader can see a partial result. Existing mappings
        // refer to their old inode even when two workers finish at once.
        std::string tmp=name+".XXXXXX";
        const int fd=::mkstemp(tmp.data());
        if(fd<0)return false;
        FILE* f=::fdopen(fd,"wb");
        if(!f){::close(fd);::unlink(tmp.c_str());return false;}
        bool ok=std::fwrite(&stamp,sizeof(stamp),1,f)==1&&
            chunks([&](const uint16_t* data,size_t n){return std::fwrite(data,2,n,f)==n;})&&
            std::fwrite(&complete,sizeof(complete),1,f)==1;
        if(std::fclose(f)!=0)ok=false;
        if(ok)ok=verify(tmp.c_str());
        if(!ok||std::rename(tmp.c_str(),name.c_str())!=0)::unlink(tmp.c_str());
        return ok;
    }
    template<class Chunks>
    void prepare(size_t count,int width,int depth,int knots,const Chunks& chunks){
        length=count;
        if(map(std::getenv("PERI_SKY_CACHE"),width,depth,knots,chunks))return;
        owned.reserve(count);
        chunks([&](const uint16_t* data,size_t n){
            owned.insert(owned.end(),data,data+n);return true;
        });
        values=owned.data();
    }
};
