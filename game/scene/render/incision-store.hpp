#pragma once
#include "plate-store.hpp"
namespace incision {
using Header=plates::Header;
struct Map {
    const Header* header=nullptr;
    const uint32_t* words=nullptr;
    size_t bytes=0;
    explicit Map(const char* path){
        // An explicit empty setting requests the pre-atlas planet.
        // An unset environment follows the activation link in cwd.
        const auto& terrain=plates::pelagos();
        if(!path){
            if(!terrain.header)return;
            path="maps/incision.pge";
            struct stat status{};
            if(stat(path,&status)!=0){
                if(errno==ENOENT||errno==ENOTDIR)return;
                throw std::runtime_error("cannot inspect maps/incision.pge");
            }
            if(!S_ISREG(status.st_mode))return;
        }else if(!*path)return;
        int fd=open(path,O_RDONLY|O_CLOEXEC|O_NONBLOCK);
        if(fd<0)throw std::runtime_error("PERI_INCISION not readable");
        struct stat statbuf{};
        if(fstat(fd,&statbuf)!=0||!S_ISREG(statbuf.st_mode)||statbuf.st_size<off_t(sizeof(Header))){
            close(fd);throw std::runtime_error("invalid incision file");
        }
        bytes=size_t(statbuf.st_size);
        void* p=mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,fd,0);
        close(fd);
        if(p==MAP_FAILED)throw std::runtime_error("incision mapping failed");
        auto& h=*static_cast<const Header*>(p);
        auto* z=reinterpret_cast<const uint32_t*>(&h+1);
        if(h.magic!=0x31454750u||h.revision!=1||h.body!=0||h.radius!=10000000||
           h.sea!=7790||h.layers!=3||h.n<256||h.n>4096||(h.n&(h.n-1))||
           h.cells!=(h.n+1)*(h.n+1)||(h.model!=7901&&h.model!=22001)||
           !terrain.header||terrain.header->model!=7302||
           bytes!=sizeof(Header)+sizeof(uint32_t)*h.layers*h.cells||
           plates::check(z,size_t(h.layers)*h.cells)!=h.check){
            munmap(p,bytes);
            throw std::runtime_error("PERI_INCISION terrain, schema or data mismatch");
        }
        header=&h;words=z;
    }
    Map(const Map&)=delete;
    Map& operator=(const Map&)=delete;
    ~Map(){if(header)munmap(const_cast<Header*>(header),bytes);}
};
// A file descriptor bound before workers start keeps a map change
// on disk from changing part of the imagery in the middle of a frame.
#ifdef PERI_EROSION_BAKE
inline const Map active("");
#else
inline const Map active(std::getenv("PERI_INCISION"));
#endif
inline const bool drainage=active.header&&active.header->model==22001;
inline bool ready(){return active.header!=nullptr;}
}
