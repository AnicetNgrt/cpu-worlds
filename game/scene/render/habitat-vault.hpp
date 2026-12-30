// Optional, read-only snapshot of the immutable lowest-detail parcels.
// The writer runs separately against the identical generated renderer.
// Every live actor, moving pose, material evaluation, shadow query and
// higher detail request stays on the normal path.
struct Vault {
    using U=uint32_t;
    using Byte=unsigned char;
    using Node=Tree::Node;
    using Rim=Page::Alignment::Rim;
    using Lamp=Lanterns::Lamp;
    static constexpr uint64_t revision=PERI_SOLID_REV;
    static constexpr uint64_t magic=0x365644494c4f5350ull;
    static constexpr size_t parcelBytes=offsetof(Parcel,world)+sizeof(int);
    static_assert(sizeof(Page)==176,"update writer for changed geometry layout");
    static_assert(parcelBytes==108&&sizeof(Parcel)==112&&std::is_trivially_copyable_v<Parcel>);
    static_assert(std::is_trivially_copyable_v<Primitive>&&sizeof(Primitive)==108);
    static_assert(std::is_trivially_copyable_v<Node>&&std::is_trivially_copyable_v<Rim>);
    // Each substitution changes one 32-bit field of a preceding solid.
    // Frequent groups of literals and their field masks travel once per
    // city. Infrequent layouts use the complete field mask in the record.
    static constexpr U escape=2047,validMask=0x07ffffffu;
    struct Pattern {
        U plain=0,literal=0;
        std::array<U,27> words{};
        bool operator==(const Pattern& b)const{
            return plain==b.plain&&literal==b.literal&&words==b.words;
        }
    };
    static_assert(sizeof(Pattern)==116&&std::is_trivially_copyable_v<Pattern>);
    using Dictionary=std::array<Pattern,escape>;
    std::unique_ptr<Dictionary> dictionary;

    struct Header {
        uint64_t code,revision;
        U options,body,lots,bytes,table,flags;
    };
    struct Entry {U end,check;};
    struct Shape {U count,nodes,tilted;float c,s;};
    const Byte* data=nullptr;
    size_t size=0,start=0;
    U lots=0;
    Vault()=default;
    Vault(const Vault&)=delete;
    ~Vault(){if(data)::munmap(const_cast<Byte*>(data),size);}
    // The CRC detects damaged records in a trusted local artifact.
    // Compare the actual parcel bytes before admitting any geometry.
    static U checksum(const void* ptr,size_t n,U state=0){
        auto p=static_cast<const Byte*>(ptr);
        for(;n>=8;n-=8,p+=8){
            uint64_t x;std::memcpy(&x,p,8);
            state=U(_mm_crc32_u64(state,x));
        }
        for(;n>0;n--,p++)state=_mm_crc32_u8(state,*p);
        return state;
    }
    static U options(){
        U state=0;
        for(auto key:{"PERI_HABITAT_STREETS","PERI_SETTLEMENTS",
                      "PERI_HABITAT_PLAZA","PERI_HABITAT_STREET","PERI_HABITAT_WALK",
                      "PERI_HABITAT_BAY","PERI_HABITAT_DRONE","PERI_SECTIONS","PERI_GARDEN_SECTION",
                      "PERI_ARMADA","PERI_HABITAT_DISK","PERI_WATER_CITY","PERI_TRANSIT",
                      "PERI_FABRIC_REACH","PERI_FABRIC_TRANSFER","PERI_CLADDING",
                      "PERI_HABITAT_TOWER","PERI_HABITAT_WAY","PERI_HABITAT_EMITTERS",
                      "PERI_HABITAT_ROOMS","PERI_HABITAT_CANOPY","PERI_SOLAR","PERI_COMPACT",
                      "PERI_TRAVEL","PERI_FABRIC","PERI_PAGE_STORAGE"}){
            auto p=std::getenv(key);
            state=_mm_crc32_u8(state,p!=nullptr);
            if(p)state=checksum(p,std::strlen(p)+1,state);
        }
        if(const auto id=retirement::active().identity)state=checksum(&id,sizeof(id),state);
        return state;
    }
    static std::string path(const char* root,unsigned body){
        return std::string(root)+"/solids-"+std::to_string(body)+".bin";
    }
    static std::unique_ptr<Vault> open(unsigned body,size_t count){
        const char* root=std::getenv("PERI_CITY_VAULT");
        if(!root||!*root||!revision||count>(1u<<24))return {};
        auto source=std::make_unique<Vault>();
        int fd=::open(path(root,body).c_str(),O_RDONLY|O_CLOEXEC);
        if(fd<0)return {};
        struct stat st{};
        auto start=sizeof(Header)+count*sizeof(Entry)+sizeof(Dictionary);
        if(::fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size<off_t(start)||st.st_size>off_t(1u<<30)){
            ::close(fd);return {};
        }
        auto p=::mmap(nullptr,st.st_size,PROT_READ,MAP_PRIVATE,fd,0);
        ::close(fd);
        if(p==MAP_FAILED)return {};
        source->data=static_cast<const Byte*>(p);
        source->size=st.st_size;
        source->start=start;
        source->lots=U(count);
        Header h;
        std::memcpy(&h,p,sizeof h);
        if(h.code!=magic||h.revision!=revision||h.options!=options()||h.body!=body||
           h.lots!=count||h.bytes!=source->size||h.flags||
           h.table!=checksum(source->data+sizeof h,start-sizeof h))return {};
        source->dictionary=std::make_unique<Dictionary>();
        std::memcpy(source->dictionary.get(),source->data+start-sizeof(Dictionary),sizeof(Dictionary));
        for(const auto& pat:*source->dictionary)
            if((pat.plain&pat.literal)||((pat.plain|pat.literal)>validMask))return {};
        // Avoid unbatched random disk faults under an aerial camera.
        // Ask the kernel to read contiguous file extents now. A worker
        // may additionally pay the page-in cost at pre-prime time.
        ::madvise(p,st.st_size,MADV_WILLNEED);
        const char* eager=std::getenv("PERI_CITY_VAULT_PRIME");
        if(eager&&*eager=='1'){
#ifdef MADV_POPULATE_READ
            if(::madvise(p,st.st_size,MADV_POPULATE_READ))
#endif
            {
                volatile Byte touched=0;
                for(size_t i=0;i<source->size;i+=4096)touched^=source->data[i];
                (void)touched;
            }
        }
        return source;
    }
    struct Reader {
        const Byte *p,*end;
        size_t left()const{return size_t(end-p);}
        template<class T> bool read(T& out){
            static_assert(std::is_trivially_copyable_v<T>);
            if(sizeof(T)>left())return false;
            std::memcpy(&out,p,sizeof out);p+=sizeof out;return true;
        }
    };
    // The full-precision builder starts with double axes and stores
    // outward bounds. The installed leaf retains only float axes divided
    // by their physical half lengths. Project back from those values,
    // resolving rounding with exact integer differences in the stream.
    struct Bounds {
        __m128 low,high;
        void apply(Range& b,__m128i x,__m128i y)const{
            auto lo=_mm_add_epi32(_mm_castps_si128(low),x);
            auto hi=_mm_add_epi32(_mm_castps_si128(high),y);
            std::memcpy(&b.low,&lo,12);
            std::memcpy(&b.high,&hi,12);
        }
    };
    template<bool tilted>
    static Bounds projected(const Primitive* leaves,unsigned count,float c,float s,Rim& rim){
        __m128 low=_mm_set1_ps(1.e30f),high=_mm_set1_ps(-1.e30f);
        __m128 left=low,right=high;
        static_assert(offsetof(Primitive,w)+16<=sizeof(Primitive));
        const auto first=_mm_setr_ps(c,s,c,s),second=_mm_setr_ps(-s,c,-s,c);
        auto turn=[&](__m128 v){
            auto x=_mm_shuffle_ps(v,v,0),z=_mm_shuffle_ps(v,v,170);
            return _mm_add_ps(_mm_mul_ps(x,first),_mm_mul_ps(z,second));
        };
        do{
            auto& p=*leaves++;
            // All reads are inside the same primitive. The fourth lane
            // contains the next field and never contributes to a bound.
            auto field=[&](size_t offset){
                __m128 v;
                std::memcpy(&v,reinterpret_cast<const Byte*>(&p)+offset,sizeof v);
                return v;
            };
            auto center=field(offsetof(Primitive,p));
            auto world=_mm_set1_ps(.0025f),local=_mm_set1_ps(.008f);
            auto add=[&](__m128 axis,float r){
                auto span=_mm_set1_ps(r*r);
                world=_mm_add_ps(world,_mm_mul_ps(_mm_andnot_ps(_mm_set1_ps(-0.f),axis),span));
                if constexpr(tilted)
                    local=_mm_add_ps(local,_mm_mul_ps(_mm_andnot_ps(_mm_set1_ps(-0.f),turn(axis)),span));
            };
            add(field(offsetof(Primitive,u)),p.size.x);
            add(field(offsetof(Primitive,v)),p.size.y);
            add(field(offsetof(Primitive,w)),p.size.z);
            low=_mm_min_ps(_mm_sub_ps(center,world),low);
            high=_mm_max_ps(_mm_add_ps(center,world),high);
            if constexpr(tilted){
                auto rotated=turn(center);
                left=_mm_min_ps(_mm_sub_ps(rotated,local),left);
                right=_mm_max_ps(_mm_add_ps(rotated,local),right);
            }
        }while(--count);
        if constexpr(tilted){
            auto q=_mm_movelh_ps(left,right);
            std::memcpy(&rim,&q,16);
        }
        return {low,high};
    }
    static void project(const Primitive* leaves,unsigned count,float c,float s,Range& bound,Rim& rim){
        auto b=projected<true>(leaves,count,c,s,rim);
        b.apply(bound,_mm_setzero_si128(),_mm_setzero_si128());
    }
    static bool decode(Reader& input,Page& out,const Dictionary* patterns=nullptr){
        Shape h;
        if(!input.read(h)||h.count>65535||h.nodes>2*h.count||h.tilted>1||
           h.nodes>input.left()||size_t(h.count)*2>input.left())return false;
        auto& mesh=out.mesh;auto& frame=out.alignment;
        frame.c=h.c;frame.s=h.s;
        const Byte* type=input.p;input.p+=h.nodes;
        // Exact 32-bit field substitutions against a preceding solid.
        // Keep real owned C++ objects for deferred leaf and mirror rays.
        mesh.leaves.reserve(h.count);
        Form blank{};blank.half={1,1,1};
        const Primitive initial(blank);
        for(U j=0;j<h.count;++j){
            uint16_t code;
            if(!input.read(code))return false;
            U back=code>>11,entry=code&escape;
            U mask,literal=0;
            const U* fixed=nullptr;
            if(entry==escape){
                if(!input.read(mask)||mask>validMask)return false;
            }else{
                if(!patterns)return false;
                const auto& pattern=(*patterns)[entry];
                mask=pattern.plain;
                literal=pattern.literal;
                fixed=pattern.words.data();
            }
            size_t bytes=4*size_t(__builtin_popcount(mask));
            if(back>j||input.left()<bytes)return false;
            auto& value=mesh.leaves.emplace_back(back?mesh.leaves[j-back]:initial);
            auto words=reinterpret_cast<Byte*>(&value);
#ifdef __AVX512F__
            auto a=_mm512_loadu_si512(words);
            auto b=_mm512_maskz_loadu_epi32(0x7ff,words+64);
            if(literal){
                a=_mm512_mask_loadu_epi32(a,__mmask16(literal),fixed);
                b=_mm512_mask_loadu_epi32(b,__mmask16(literal>>16),fixed+16);
            }
            a=_mm512_mask_expandloadu_epi32(a,__mmask16(mask),input.p);
            b=_mm512_mask_expandloadu_epi32(b,__mmask16(mask>>16),input.p+4*__builtin_popcount(mask&65535u));
            _mm512_storeu_si512(words,a);
            _mm512_mask_storeu_epi32(words+64,0x7ff,b);
            input.p+=bytes;
#else
            for(auto q=literal;q;q&=q-1){
                auto k=__builtin_ctz(q);
                std::memcpy(words+4*k,fixed+k,4);
            }
            for(auto q=mask;q;q&=q-1){
                std::memcpy(words+4*__builtin_ctz(q),input.p,4);input.p+=4;
            }
#endif
        }
        return h.tilted?bounds<true>(input,out,h,type):bounds<false>(input,out,h,type);
    }
    template<bool tilted>
    static bool bounds(Reader& input,Page& out,const Shape& h,const Byte* type){
        auto& mesh=out.mesh;auto& frame=out.alignment;
        mesh.nodes.resize(h.nodes);
        if constexpr(tilted)frame.nodes.resize(h.nodes);
        // Builder order is preorder. Terminal offsets are consecutive.
        // Recreate internal unions exactly from their two children, in
        // the same left-to-right order used by Tree::assemble.
        U end=h.count;
        for(U j=h.nodes;j--;){
            auto& node=mesh.nodes[j];
            if(type[j]){
                U code=type[j];
                if(code==255){
                    Byte count;
                    if(!input.read(count)||!count||count>end||!input.read(node.range))return false;
                    node.count=count;
                    end-=count;node.offset=end;
                    if constexpr(tilted)if(!input.read(frame.nodes[j]))return false;
                }else{
                    if(code>6)return false;
                    U count=code<=3?code:code-3;
                    if(count>end)return false;
                    node.count=count;
                    end-=count;node.offset=end;
                    Rim rim;
                    auto b=projected<tilted>(mesh.leaves.data()+end,count,h.c,h.s,rim);
                    if constexpr(tilted)frame.nodes[j]=rim;
                    __m128i x,y;
                    if(code<=3){
                        U bits=0;
                        if(input.left()<3)return false;
                        std::memcpy(&bits,input.p,3);
                        input.p+=3;
                        auto v=_mm_cvtepu8_epi32(_mm_cvtsi32_si128(int(bits)));
                        x=_mm_srai_epi32(_mm_slli_epi32(v,28),28);
                        y=_mm_srai_epi32(_mm_slli_epi32(v,24),28);
                    }else{
                        uint64_t bits=0;
                        if(input.left()<6)return false;
                        std::memcpy(&bits,input.p,6);
                        input.p+=6;
                        auto v=_mm_cvtsi64_si128(bits);
                        x=_mm_cvtepi8_epi32(v);
                        y=_mm_cvtepi8_epi32(_mm_srli_si128(v,3));
                    }
                    b.apply(node.range,x,y);
                }
            }else{
                if(j+2>=h.nodes)return false;
                auto& left=mesh.nodes[j+1];
                U k=left.count?j+2:left.offset;
                if(k>=h.nodes||k<=j+1)return false;
                auto& right=mesh.nodes[k];
                node.count=0;node.offset=right.count?k+1:right.offset;
                node.range=left.range;node.range.add(right.range);
                if constexpr(tilted){
                    auto a=frame.nodes[j+1].box(left.range);
                    a.add(frame.nodes[k].box(right.range));
                    frame.nodes[j]={a.low.x,a.low.z,a.high.x,a.high.z};
                }
            }
        }
        if(end||(h.nodes&&((mesh.nodes[0].count?1u:mesh.nodes[0].offset)!=h.nodes)))return false;
        return input.p==input.end;
    }
    std::shared_ptr<const Page> load(unsigned id,const Parcel& lot,unsigned level)const{
        if(level||id>=lots)return {};
        Entry here;
        auto row=data+sizeof(Header)+id*sizeof(Entry);
        std::memcpy(&here,row,sizeof here);
        U offset=U(start);
        if(id)std::memcpy(&offset,row-sizeof(Entry),4);
        if(here.end<=offset||offset<start||here.end>size||here.end-offset<parcelBytes)return {};
        const Byte* p=data+offset;
        if(std::memcmp(&lot,p,parcelBytes)||here.check!=checksum(p,here.end-offset,id))return {};
        auto q=std::make_shared<Page>(Page::Restore{},level);
        Reader reader{p+parcelBytes,data+here.end};
        if(!decode(reader,*q,dictionary.get()))return {};
        return q;
    }
};
