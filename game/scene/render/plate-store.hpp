#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cerrno>
#include <stdexcept>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

// Persistent relief for the solid planet. Little-endian, no entropy
// coding. Each plane is an (N+2)^2 chart with one folded ghost cell.
// Once staged the renderer maps it read-only and the pilot reads the
// identical integer fields. No sampling depends on the worker or camera.
namespace peri::plates {
constexpr uint32_t signature=0x31534c50U;
constexpr uint32_t layout=1;
struct Header {
    uint32_t magic=signature,revision=layout,body=0,n=0;
    uint32_t radius=10000000,sea=7790,layers=2,cells=0;
    uint32_t epochs=0,years=0,check=0,model=0;
    uint32_t spare[20]{};
};
static_assert(sizeof(Header)==128);
inline uint32_t check(const uint32_t* words,size_t len){
    uint32_t c=0x811c9dc5U;
    for(size_t i=0;i<len;i++)c=(c^words[i])*0x01000193U;
    return c;
}

struct Map {
    const Header* header=nullptr;
    const uint32_t* bed=nullptr;
    const uint32_t* channels=nullptr;
    size_t bytes=0;
    explicit Map(const char* path){
        // An explicit empty setting requests the pre-atlas planet.
        // An unset environment follows the activation link in cwd.
        if(!path){
            path="maps/pelagos.pcr";
            struct stat status{};
            if(stat(path,&status)!=0){
                if(errno==ENOENT||errno==ENOTDIR)return;
                throw std::runtime_error("cannot inspect maps/pelagos.pcr");
            }
            if(!S_ISREG(status.st_mode))return;
        }else if(!*path)return;
        int fd=open(path,O_RDONLY|O_CLOEXEC|O_NONBLOCK);
        if(fd<0)throw std::runtime_error("PERI_CRUST not readable");
        struct stat statbuf{};
        if(fstat(fd,&statbuf)!=0||!S_ISREG(statbuf.st_mode)||statbuf.st_size<off_t(sizeof(Header))){
            close(fd);throw std::runtime_error("invalid crust file");
        }
        bytes=size_t(statbuf.st_size);
        void* p=mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,fd,0);
        close(fd);
        if(p==MAP_FAILED)throw std::runtime_error("crust mapping failed");
        auto& h=*static_cast<const Header*>(p);
        auto* z=reinterpret_cast<const uint32_t*>(&h+1);
        if(h.magic!=signature||h.revision!=layout||h.body!=0||h.radius!=10000000||
           h.sea!=7790||h.layers!=2||h.n<256||h.n>8192||h.n%2||
           h.cells!=(h.n+2)*(h.n+2)||h.model!=7302||
           bytes!=sizeof(Header)+sizeof(uint32_t)*h.layers*h.cells||
           plates::check(z,size_t(h.layers)*h.cells)!=h.check){
            munmap(p,bytes);
            throw std::runtime_error("PERI_CRUST schema or data mismatch");
        }
        header=&h;bed=z;channels=z+h.cells;
    }
    Map(const Map&)=delete;
    Map& operator=(const Map&)=delete;
    ~Map(){if(header)munmap(const_cast<Header*>(header),bytes);}
};
// Pin the asset for the complete process lifetime, before any
// camera or solver tick can arrive. Never reopen on a changed symlink.
#ifdef PERI_EROSION_BAKE
inline const Map active("");
#else
inline const Map active(std::getenv("PERI_CRUST"));
#endif
inline const Map& pelagos(){return active;}
}
