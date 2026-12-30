#pragma once
#include "../render/citizens.hpp"
#include "../render/planet-air.hpp"
#include "../render/spindle-live.hpp"
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>

// Immovable files published by the local receiver. Its independent process
// validates CRC and size before atomic rename. We only read the inode we
// opened, even when the receive ring advances during a long camera command.
namespace worker_models {
constexpr uint32_t cached=0x31564c53u;
struct Commit {
    uint32_t session,size;
    double when;
    uint32_t reset,crc;
};
static_assert(sizeof(Commit)==24);
inline void clear(){
    peri::air::clear(3);peri::air::clear(4);
    peri::civic::traffic::clear();
    spindle::history.samples=0;
}
inline bool apply(unsigned channel,unsigned sequence,const Commit& command){
    unsigned city=channel==2?1u:(channel>=6&&channel<=9?channel-4:0);
    if((!city&&channel!=3&&channel!=4&&channel!=5)||!sequence||!command.session||!std::isfinite(command.when)||command.reset>1)return false;
    if(city){
        if(command.size<sizeof(peri::civic::traffic::Census)||command.size>6*1024*1024)return false;
    }else if(channel==5){
        if(command.size!=sizeof(spindle::Snapshot))return false;
    }else if(command.size!=peri::air::bytes(channel))return false;
    char name[96];
    int written=std::snprintf(name,sizeof(name),"flux/%u-%u-%u.dat",channel,command.session,sequence);
    if(written<1||written>=int(sizeof(name)))return false;
    int fd=open(name,O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0)return false;
    struct stat s{};
    if(fstat(fd,&s)!=0||!S_ISREG(s.st_mode)||s.st_size!=command.size||s.st_uid!=getuid()){
        close(fd);return false;
    }
    void* memory=mmap(nullptr,command.size,PROT_READ,MAP_PRIVATE,fd,0);
    close(fd);
    if(memory==MAP_FAILED)return false;
    bool ok=false;
    if(city){
        peri::civic::traffic::Census meta;
        std::memcpy(&meta,memory,sizeof meta);
        if(meta.city==city&&meta.sequence==sequence){
            if(command.reset)peri::civic::traffic::clear(meta.city);
            ok=peri::civic::traffic::commit(command.when,memory,command.size);
        }
    }else if(channel==5){
        ok=spindle::history.add(command.when,sequence,memory,command.size,command.reset!=0);
    }else{
        if(command.reset)peri::air::clear(channel);
        ok=peri::air::commit(channel,command.when,memory,command.size);
    }
    munmap(memory,command.size);
    return ok;
}
}
