#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace peri::bladeBank {
// Optional, immutable source for branch-local texels. No camera, world,
// light, time or weather state belongs in this file. Missing, stale or
// damaged records follow the same procedural path as an uncached world.
constexpr uint32_t magic=0x33524442u; // BDR3
constexpr int side=24,words=side*side*side;
constexpr int kinds=8,variants=8,models=48;
constexpr int shoots=kinds*variants,directional=shoots+kinds*models,count=directional*2;
struct Check {
    uint32_t sum,index;
    bool operator==(const Check& b)const{return sum==b.sum&&index==b.index;}
};
inline Check integrate(const uint32_t* data,int n){
    uint32_t a=0,b=0;
    for(int i=0;i<n;i++){
        uint32_t v=data[i];
        a+=v;
        b+=(v^(v>>16))*(1717986919u*uint32_t(i)+1u);
    }
    return {a,b};
}
struct alignas(64) Header {
    uint32_t mark=magic,revision=3,n=count,length=words;
    uint32_t reserved[12]{};
    Check tags[count]{};
    Check signature()const{
        uint32_t temp[2*count];
        for(int i=0;i<count;i++){
            temp[2*i]=tags[i].sum;
            temp[2*i+1]=tags[i].index;
        }
        return integrate(temp,2*count);
    }
};
static_assert(sizeof(Header)==64+sizeof(Check)*count);
constexpr Check expected={0xb9ca9e93u,0xcff3ce02u};
constexpr size_t bytes=sizeof(Header)+sizeof(uint32_t)*size_t(count)*words;
class Planes {
    const Header* head=nullptr;
public:
    explicit Planes(const char* path){
        if(!path||!*path)return;
        int fd=open(path,O_RDONLY|O_CLOEXEC);
        if(fd<0)return;
        struct stat st{};
        void* data=MAP_FAILED;
        if(!fstat(fd,&st)&&S_ISREG(st.st_mode)&&size_t(st.st_size)==bytes)
            data=mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,fd,0);
        close(fd);
        if(data==MAP_FAILED)return;
        const auto* h=static_cast<const Header*>(data);
        if(h->mark==magic&&h->revision==3&&h->n==count&&h->length==words&&
           h->signature()==expected)head=h;
        else munmap(data,bytes);
    }
    Planes(const Planes&)=delete;
    Planes& operator=(const Planes&)=delete;
    ~Planes(){if(head)munmap(const_cast<Header*>(head),bytes);}
    const uint32_t* find(int id)const{
        if(!head||unsigned(id)>=count)return nullptr;
        const auto* data=reinterpret_cast<const uint32_t*>(head+1)+size_t(id)*words;
        return integrate(data,words)==head->tags[id]?data:nullptr;
    }
};
inline const uint32_t* lookup(int id){
    static const Planes planes(std::getenv("PERI_BOTANY"));
    return planes.find(id);
}
}
