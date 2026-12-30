#pragma once
#include "spindle.hpp"
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <type_traits>

// The solver has no heap references. Its restart record uses the same
// compiler ABI and numerical method as the running producer. Consumers see
// only the portable LFT1 displacement record defined in spindle-state.hpp.
namespace spindle {
struct Restart {
    uint32_t version,bytes,serial,crc;
    String sim;
};
static_assert(std::is_trivially_copyable_v<Restart>);
inline uint32_t checksum(const String& s){
    uint32_t x=~0u;
    auto p=reinterpret_cast<const uint8_t*>(&s);
    for(size_t i=0;i<sizeof(s);i++){
        x^=p[i];
        for(int b=0;b<8;b++)x=x&1?(x>>1)^0xedb88320u:x>>1;
    }
    return ~x;
}
inline uint32_t restore(String& s,const char* path){
    if(!path||!*path)return 0;
    FILE* f=std::fopen(path,"rb");
    if(!f){if(errno==ENOENT)return 0;std::exit(19);}
    Restart r;
    bool valid=std::fread(&r,sizeof(r),1,f)==1&&std::fgetc(f)==EOF&&!std::ferror(f);
    std::fclose(f);
    valid=valid&&r.version==magic&&r.bytes==sizeof(s)&&r.serial>0&&
          r.sim.ticks==uint64_t(r.serial-1)*320&&r.sim.t==double(r.serial-1)*si&&
          r.crc==checksum(r.sim);
    if(!valid)std::exit(20);
    s=r.sim;
    return r.serial;
}
inline void persist(const String& s,uint32_t serial,const char* path){
    if(!path||!*path)return;
    const auto temp=std::string(path)+".next";
    Restart r{magic,sizeof(s),serial,checksum(s),s};
    auto f=std::fopen(temp.c_str(),"wb");
    if(!f)std::exit(21);
    bool wrote=std::fwrite(&r,sizeof r,1,f)==1;
    if(std::fclose(f)||!wrote||std::rename(temp.c_str(),path))std::exit(22);
}
}
