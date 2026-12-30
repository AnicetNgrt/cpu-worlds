#pragma once
#include <sys/socket.h>
#include <sys/un.h>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <unistd.h>
#include <vector>

// The renderer owns the only producer endpoint. Reroute a failed enqueue
// through the ordinary mTLS stream. A partial write closes the IPC generation
// so no incomplete frame can be interpreted as a second access unit.
namespace egress {
constexpr uint32_t capable=0x00200000u;
constexpr uint32_t flag=0x08000000u;
constexpr uint32_t sent=0x80000000u;
using Bytes=std::vector<uint8_t>;
struct Route {
    static constexpr const char* path="egress.sock";
    int fd=-1;
    Bytes meta[4];
    Route()=default;
    Route(const Route&)=delete;
    ~Route(){closePipe();}
    void closePipe(){if(fd>=0)::close(fd);fd=-1;}
    bool configured()const{return ::access(path,W_OK)==0;}
    bool openPipe(){
        if(fd>=0)return true;
        fd=::socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0);
        if(fd<0)return false;
        int n=2<<20;
        ::setsockopt(fd,SOL_SOCKET,SO_SNDBUF,&n,sizeof(n));
        sockaddr_un dest{};
        dest.sun_family=AF_UNIX;
        std::strcpy(dest.sun_path,path);
        if(::connect(fd,reinterpret_cast<sockaddr*>(&dest),sizeof(dest))<0){
            closePipe();return false;
        }
        return true;
    }
    template<class Receive>bool read(int count,Receive consume){
        if(count<1||count>4)return false;
        for(int i=0;i<count;++i){
            uint32_t n=0;
            if(!consume(&n,4)||n>65552u||(n&&n<=16u))return false;
            meta[i].resize(n);
            if(n&&!consume(meta[i].data(),n))return false;
        }
        return true;
    }
    template<class Owner>bool emit(unsigned i,Owner& block,uint32_t elapsed){
        if(i>=4||meta[i].empty())return false;
        const auto n=uint32_t(meta[i].size());
        auto& b=block.jpg;
        if(b.size()<5||b.size()>4194304u||!openPipe())return false;
        uint32_t len=uint32_t(b.size()),total=24+n+len;
        uint32_t head[6]={total,n,len,block.stat.render,block.stat.encode,elapsed};
        iovec parts[3]={{head,24},{meta[i].data(),n},{b.data(),len}};
        msghdr m{};m.msg_iov=parts;m.msg_iovlen=3;
        const auto written=::sendmsg(fd,&m,MSG_DONTWAIT|MSG_NOSIGNAL);
        if(written!=total){
            if(written>=0||(errno!=EAGAIN&&errno!=EINTR))closePipe();
            return false;
        }
        block.stat.bytes=sent|len;
        b.clear();
        return true;
    }
};
}
