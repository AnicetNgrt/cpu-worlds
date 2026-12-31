#pragma once
#include "circulation.hpp"
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <thread>
#include <memory>
#include <limits>
#include <immintrin.h>
#include <unistd.h>
#include <omp.h>
namespace storm {
struct Envelope {
    uint32_t payloadSize,sequence;
    double modelTime;
};
static_assert(sizeof(Envelope)==16&&offsetof(Envelope,modelTime)==8,"solverbus wire layout");
static_assert(__BYTE_ORDER__==__ORDER_LITTLE_ENDIAN__,"wire requires little endian");
struct Checkpoint {
    uint32_t magic,version,channel,sequence,seed,mesh,terrain,check;
};
static_assert(sizeof(Checkpoint)==32);
inline Checkpoint checkpoint(unsigned channel,unsigned seed){
    const auto* bed=peri::plates::pelagos().header;
    return {0x31504d41u,2,channel,0,seed,count,bed?bed->check:0,0};
}
inline uint32_t checksum(std::FILE* f,const Checkpoint& h){
    if(std::fseek(f,sizeof(Checkpoint),SEEK_SET)!=0)throw std::runtime_error("checkpoint seek failed");
    uint32_t crc=0xffffffffu;
    const auto* bytes=reinterpret_cast<const unsigned char*>(&h);
    for(size_t i=0;i<offsetof(Checkpoint,check);i++)crc=_mm_crc32_u8(crc,bytes[i]);
    alignas(64) uint64_t buffer[8192];
    for(;;){
        size_t n=std::fread(buffer,1,sizeof(buffer),f);
        size_t i=0;
        for(;i+8<=n;i+=8)crc=uint32_t(_mm_crc32_u64(crc,buffer[i/8]));
        for(;i<n;i++)crc=_mm_crc32_u8(crc,reinterpret_cast<unsigned char*>(buffer)[i]);
        if(n<sizeof(buffer))break;
    }
    if(std::ferror(f))throw std::runtime_error("checkpoint read failed");
    return ~crc;
}
using File=std::unique_ptr<std::FILE,decltype(&std::fclose)>;
template<class Model> inline unsigned recover(Model& model,const std::string& path,unsigned seed,unsigned first){
    if(path.empty())return 0;
    File file(std::fopen(path.c_str(),"rb"),&std::fclose);
    if(!file){
        if(errno!=ENOENT)throw std::runtime_error("checkpoint unavailable");
        return 0;
    }
    Checkpoint h{};
    auto want=checkpoint(Model::channel,seed);
    bool ok=std::fread(&h,1,sizeof(h),file.get())==sizeof(h);
    want.sequence=h.sequence;
    const bool match=ok&&h.sequence&&std::memcmp(&h,&want,offsetof(Checkpoint,check))==0;
    if(!match||h.check!=checksum(file.get(),h))throw std::runtime_error("incompatible or damaged solver state");
    if(first!=0&&first<h.sequence)return 0;
    if(std::fseek(file.get(),sizeof(h),SEEK_SET)!=0||!model.read(file.get())||std::fgetc(file.get())!=EOF)
        throw std::runtime_error("invalid physical state");
    return h.sequence;
}
template<class Model> inline void save(const Model& model,const std::string& path,unsigned seed,unsigned sequence){
    if(path.empty())return;
    std::string temporary=path+".next";
    File file(std::fopen(temporary.c_str(),"wb+"),&std::fclose);
    if(!file)throw std::runtime_error("no solver checkpoint destination");
    Checkpoint h=checkpoint(Model::channel,seed);
    h.sequence=sequence;
    if(std::fwrite(&h,1,sizeof(h),file.get())!=sizeof(h)||!model.write(file.get())||std::fflush(file.get()))
        throw std::runtime_error("error writing checkpoint");
    h.check=checksum(file.get(),h);
    if(std::fseek(file.get(),0,SEEK_SET)!=0||std::fwrite(&h,1,sizeof(h),file.get())!=sizeof(h)
            ||std::fflush(file.get())||::fsync(::fileno(file.get())))
        throw std::runtime_error("error persisting solver checkpoint");
    file.reset();
    if(std::rename(temporary.c_str(),path.c_str()))throw std::runtime_error("checkpoint commit failed");
}
inline unsigned option(int argc,char** argv,int k,unsigned fallback){
    if(argc<=k)return fallback;
    char* end=nullptr;
    errno=0;
    unsigned long n=std::strtoul(argv[k],&end,10);
    if(errno||!end||*end||end==argv[k]||n>0xffffffffu||*argv[k]=='-')throw std::runtime_error("bad solver option");
    return unsigned(n);
}
template<class Model> int runModel(int argc,char** argv){
    using Clock=std::chrono::steady_clock;
    const auto tic=Clock::now();
    if(argc>6)throw std::runtime_error("arguments: [count] [wall period ms] [first sequence] [seed] [checkpoint]");
    const unsigned limit=option(argc,argv,1,0),millis=option(argc,argv,2,6400);
    unsigned first=option(argc,argv,3,1);
    const unsigned seed=option(argc,argv,4,190741);
    const std::string path=argc>5?argv[5]:"";
    const bool diagnostics=std::getenv("PERI_AIR_STATS")!=nullptr;
    constexpr unsigned channel=Model::channel;
    constexpr uint32_t size=uint32_t(synoptic::bytes(channel));
    vector<uint32_t> packed(synoptic::planes(channel)*plane);
    omp_set_dynamic(0);
    Mesh mesh;
    Model model(mesh,seed);
    unsigned last=recover(model,path,seed,first);
    if(!first)first=last+1;
    if(!first||first==0xffffffffu||limit>0xffffffffu-first)throw std::runtime_error("model sequence overflows");
    if(!last)last=1;
    while(last<first){
        model.advance(last);
        if(++last%16==0)save(model,path,seed,last); // hours of work, and somebody may stop it
    }
    auto until=Clock::now();
    std::fprintf(stderr,"S%u ready %u seed %u cells %d threads %d %.3fs\n",channel,first,seed,count,omp_get_max_threads(),
                 std::chrono::duration<double>(until-tic).count());
    for(unsigned n=0;!limit||n<limit;n++){
        const unsigned sequence=first+n;
        if(!sequence)throw std::runtime_error("model sequence exhausted");
        const auto start=Clock::now();
        if(n)model.advance(sequence-1);
        const auto built=Clock::now();
        model.pack(packed.data());
        const Envelope envelope{size,sequence,synoptic::period*(sequence-1.)};
        const auto header=synoptic::describe(channel,sequence,seed);
        if(diagnostics)model.budget(sequence);
        const auto done=Clock::now();
        if(millis)std::this_thread::sleep_until(until);
        const auto writing=Clock::now();
        if(std::fwrite(&envelope,1,sizeof(envelope),stdout)!=sizeof(envelope)||
            std::fwrite(&header,1,sizeof(header),stdout)!=sizeof(header)||
            std::fwrite(packed.data(),4,packed.size(),stdout)!=packed.size()||std::fflush(stdout))
            throw std::runtime_error("solverbus pipe closed");
        if(sequence%16==0||limit==n+1)save(model,path,seed,sequence);
        if(n<4||diagnostics||sequence%32==0)
            std::fprintf(stderr,"S%u,%u,%u,%.3f,%.3f,%.3f\n",channel,sequence,size,
                 std::chrono::duration<double,std::milli>(built-start).count(),
                 std::chrono::duration<double,std::milli>(done-built).count(),
                 std::chrono::duration<double,std::milli>(Clock::now()-writing).count());
        until+=std::chrono::milliseconds(millis);
    }
    return 0;
}
template<class Model> int mainModel(int argc,char** argv){
    try{return runModel<Model>(argc,argv);}
    catch(const std::exception& e){std::fprintf(stderr,"S%u %s\n",Model::channel,e.what());return 2;}
}
} // namespace storm
