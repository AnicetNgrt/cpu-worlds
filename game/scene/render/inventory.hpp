#pragma once
#include "budget.hpp"
#include <memory>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <cstdlib>
#include <cerrno>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

namespace peri::cover {
constexpr int bits=12;
constexpr int size=1<<bits;
constexpr uint32_t version=0x010000bd;
constexpr uint32_t signature=0x314f4350; // PCO1
// Optional radiometric payload. Root coordinates, populations, collision
// queries and the layout of an existing PCO1 remain unchanged.
constexpr uint32_t projectedCrowns=0x31575243; // CRW1
constexpr uint32_t regionalPigments=0x31544750; // PGT1
constexpr uint32_t standPigments=0x32544750; // PGT2
constexpr uint32_t regionalHerb=0x31544248; // HBT1
constexpr int deepest=5;
constexpr double radius=10000000;
constexpr double spacing=radius*3.5449077018110320546/size;
struct Header {
    uint32_t magic=signature,revision=version,n=size,body=0;
    uint32_t crust=0,biome=0,checksum=0,octaves=3*deepest;
    uint32_t reserved[24]{};
};
struct Pigment {uint8_t rgb[3];};
struct Parent {
    uint32_t seed;
    Pigment color[species];
    uint8_t reserve; // CRW1: projected vertical crown fraction
    Mass population()const{return Mass::unpack(seed);}
};
static_assert(sizeof(Parent)==20 && sizeof(Header)==128);
struct Map {
    const Header* head=nullptr;
    const Parent* roots=nullptr;
    size_t bytes=0;
    // The map is the authored distribution of root addresses shared with
    // the simulator. The optical record is rebuilt from the current world.
    std::unique_ptr<Parent[]> current;
    void publish(std::unique_ptr<Parent[]> cells){
        current=std::move(cells);
        roots=current.get();
    }
    Map(const char* path){
        if(!path)path="maps/pelagos.pco";
        if(!*path)return;
        int fd=open(path,O_RDONLY);
        if(fd<0){
            if(!std::getenv("PERI_COVER")&&errno==ENOENT)return;
            throw std::runtime_error("PERI_COVER not readable");
        }
        struct stat st{};
        bytes=sizeof(Header)+sizeof(Parent)*size_t(size)*size;
        if(fstat(fd,&st)||size_t(st.st_size)!=bytes){
            close(fd);throw std::runtime_error("PERI_COVER invalid size");
        }
        void* data=mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,fd,0);
        close(fd);
        if(data==MAP_FAILED)throw std::runtime_error("PERI_COVER cannot map file");
        const auto* header=static_cast<const Header*>(data);
        auto* raw=reinterpret_cast<const uint32_t*>(header+1);
        if(header->magic!=signature||header->revision!=version||header->n!=size||
           header->body!=0||header->octaves!=3*deepest||
           !plates::pelagos().header||!biosphere::active.header||
           header->crust!=plates::pelagos().header->check||header->biome!=biosphere::active.header->check||
           ::peri::plates::check(raw,size_t(size)*size*5)!=header->checksum){
            munmap(data,bytes);throw std::runtime_error("PERI_COVER incompatible terrain, vegetation or file");
        }
        head=header;roots=reinterpret_cast<const Parent*>(header+1);
    }
    const Parent& at(Index p)const{return roots[p.x+size*p.y];}
    bool projected()const{return current||(head&&head->reserved[0]==projectedCrowns);}
    bool grouped()const{return current||!projected()||head->reserved[1]==standPigments;}
    bool regional()const{return grouped()||head->reserved[1]==regionalPigments;}
    bool heath()const{return current||!head||head->reserved[2]==regionalHerb;}
    Map(const Map&)=delete;
    Map& operator=(const Map&)=delete;
    ~Map(){if(head)munmap(const_cast<Header*>(head),bytes);}
};
inline Map inventory(std::getenv("PERI_COVER"));
inline const Map& active=inventory;
}
