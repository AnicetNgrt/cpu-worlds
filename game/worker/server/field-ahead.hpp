#pragma once
#include "../render/world-state.hpp"
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

// The field sidecar makes a complete file visible by atomic rename.
// This reader prepares immutable input only. It never advances an epoch.
// The ordered activation still opens its named file and takes a prepared
// vector only if this is the same inode, size and modification time.
namespace field_ahead {
using Words=std::vector<uint32_t>;
struct Identity {
    uint64_t volume,id,bytes,modified,extra;
    bool operator==(const Identity& q)const{
        return volume==q.volume&&id==q.id&&bytes==q.bytes&&modified==q.modified&&extra==q.extra;
    }
};
inline bool identify(std::FILE* f,int c,Identity& r){
#if defined(_WIN32)
    BY_HANDLE_FILE_INFORMATION s{};
    if(!GetFileInformationByHandle(reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(f))),&s))return false;
    const auto pair=[](DWORD a,DWORD b){return uint64_t(a)<<32|uint64_t(b);};
    r={s.dwVolumeSerialNumber,pair(s.nFileIndexHigh,s.nFileIndexLow),pair(s.nFileSizeHigh,s.nFileSizeLow),
       pair(s.ftLastWriteTime.dwHighDateTime,s.ftLastWriteTime.dwLowDateTime),
       pair(s.ftCreationTime.dwHighDateTime,s.ftCreationTime.dwLowDateTime)};
#else
    struct stat s{};
    if(fstat(fileno(f),&s)!=0||!S_ISREG(s.st_mode)||s.st_uid!=getuid())return false;
    r={uint64_t(s.st_dev),uint64_t(s.st_ino),uint64_t(s.st_size),
       uint64_t(s.st_mtim.tv_sec)*1000000000+uint64_t(s.st_mtim.tv_nsec),
       uint64_t(s.st_ctim.tv_sec)*1000000000+uint64_t(s.st_ctim.tv_nsec)};
#endif
    return r.id&&r.bytes<=atmosphere::circulating*4&&atmosphere::compatible(c,int(r.bytes));
}
// No guessed source or camera state. Only the two prescribed basename
// forms are eligible. Identifiers are publisher milliseconds modulo 2^32.
inline bool parse(const std::string& name,unsigned& c,uint32_t& v){
    if(name.size()<11||name.size()>20||name.compare(0,4,"air-")||
       (name[4]!='0'&&name[4]!='1')||name[5]!='-'||name[6]=='0'||
       name.compare(name.size()-4,4,".bin"))return false;
    uint64_t n=0;
    for(size_t i=6;i<name.size()-4;i++){
        unsigned digit=unsigned(name[i]-'0');
        if(digit>9)return false;
        n=n*10+digit;
    }
    if(!n||n>0xffffffffu)return false;
    c=unsigned(name[4]-'0');v=uint32_t(n);return true;
}
inline bool newer(uint32_t p,uint32_t q){return p&&(!q||(uint32_t(p-q)<0x80000000u&&p!=q));}

inline std::FILE* candidate(const char* path){
#if defined(_WIN32)
    return std::fopen(path,"rb");
#else
    // An unsolicited sidecar entry must never block the reader.
    int fd=open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return nullptr;
    std::FILE* f=fdopen(fd,"rb");
    if(!f)close(fd);
    return f;
#endif
}

class Shelf {
    struct Slot {Identity identity{};uint32_t version=0;Words words;};
    using Pair=std::array<Slot,2>;
    Pair found[2];
    std::array<uint32_t,2> consumed{};
    std::mutex guard,rest;
    std::condition_variable wake;
    std::atomic<bool> stop{false};
    Words scratch[2];
    std::thread reader;

    bool wanted(unsigned c,uint32_t v)const{
        return newer(v,consumed[c])&&v!=found[c][0].version&&v!=found[c][1].version;
    }
    void prepare(unsigned c,uint32_t v){
        {
            std::lock_guard<std::mutex> g(guard);
            if(!wanted(c,v))return;
        }
        char name[80];
        std::snprintf(name,sizeof name,"aircache/air-%u-%u.bin",c,v);
        std::unique_ptr<std::FILE,decltype(&std::fclose)> f(candidate(name),std::fclose);
        Identity before{},after{};
        auto& next=scratch[c];
        if(!f||!identify(f.get(),c,before)||!atmosphere::readVolume(f.get(),c,next)||
            !identify(f.get(),c,after)||!(before==after)||next.size()*4!=before.bytes)return;
        // Never hold the shelf while reading, allocating or parsing a file.
        std::lock_guard<std::mutex> g(guard);
        if(!wanted(c,v))return;
        auto& q=found[c];
        auto& slot=newer(q[0].version,q[1].version)?q[1]:q[0];
        slot.version=v;slot.identity=after;slot.words.swap(next);
    }
    void sweep(){
        std::error_code ec;
        std::array<uint32_t,2> latest[2]{};
        namespace fs=std::filesystem;
        for(fs::directory_iterator it("aircache",ec),end;!ec&&it!=end;it.increment(ec)){
            unsigned c;uint32_t v;
            if(!parse(it->path().filename().string(),c,v))continue;
            std::error_code ignored;
            if(!fs::is_regular_file(it->symlink_status(ignored))||ignored)continue;
            auto& current=latest[c];
            if(newer(v,current[0])){
                current[1]=current[0];current[0]=v;
            }else if(newer(v,current[1]))current[1]=v;
        }
        for(unsigned j=0;j<2&&!stop.load();++j)
            for(unsigned c=0;c<2;++c)if(latest[c][j])prepare(c,latest[c][j]);
    }
    void loop(){
        while(!stop.load()){
            try{sweep();}catch(...){/* A cache failure leaves direct reads available. */}
            std::unique_lock<std::mutex> waiting(rest);
            wake.wait_for(waiting,std::chrono::milliseconds(160),[&]{return stop.load();});
        }
    }
public:
    Shelf():reader([this]{loop();}){}
    Shelf(const Shelf&)=delete;
    Shelf& operator=(const Shelf&)=delete;
    ~Shelf(){stop.store(true);wake.notify_all();reader.join();}
    bool claim(std::FILE* f,unsigned c,uint32_t v,Words& buffer){
        Identity observed{};
        if(c>=2||!v||!identify(f,c,observed))return false;
        // The camera command never waits for a future, a lock or another
        // worker. A missing or replaced file is handled by the normal path.
        std::unique_lock<std::mutex> g(guard,std::try_to_lock);
        if(!g)return false;
        if(newer(v,consumed[c]))consumed[c]=v;
        for(auto& slot:found[c])if(slot.version==v){
            slot.version=0;
            if(!(slot.identity==observed))return false;
            slot.words.swap(buffer);
            return true;
        }
        return false;
    }
#ifdef PERI_FIELD_AHEAD_TEST
    bool ready(unsigned c,uint32_t v){
        std::lock_guard<std::mutex> g(guard);
        for(auto& slot:found[c])if(slot.version==v)return true;
        return false;
    }
#endif
};
inline bool read(std::FILE* f,int c,uint32_t v,Words& buffer){
    static std::unique_ptr<Shelf> shelf=[](){
        const char* flag=std::getenv("PERI_FIELD_AHEAD");
        if(flag&&std::strcmp(flag,"1")==0){
            try{return std::make_unique<Shelf>();}catch(...){}
        }
        return std::unique_ptr<Shelf>();
    }();
    return shelf&&shelf->claim(f,unsigned(c),v,buffer);
}
}
