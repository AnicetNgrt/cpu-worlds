#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <thread>
#include <vector>
#include <memory>
#include <mutex>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <unistd.h>
#include <openssl/ssl.h>

namespace reply {
// peri-worker-4 = 3 and shared pieces. Only offered with PERI_SHARE=1; a gateway that does not know it takes 3 as before.
inline bool offer(SSL* socket,bool rows=false){
    if(rows){
        constexpr unsigned char more[]="\x0d" "peri-worker-4" "\x0d" "peri-worker-3" "\x0d" "peri-worker-2";
        return SSL_set_alpn_protos(socket,more,sizeof(more)-1)==0;
    }
    constexpr unsigned char names[]="\x0d" "peri-worker-3" "\x0d" "peri-worker-2";
    return SSL_set_alpn_protos(socket,names,sizeof(names)-1)==0;
}
inline unsigned revision(SSL* socket){
    const unsigned char* name=nullptr;
    unsigned n=0;
    SSL_get0_alpn_selected(socket,&name,&n);
    if(n!=13||std::memcmp(name,"peri-worker-",12)!=0)return 0;
    return name[12]=='3'||name[12]=='4'?3u:name[12]=='2'?2u:0u;
}
inline bool rows(SSL* socket){
    const unsigned char* name=nullptr;unsigned n=0;SSL_get0_alpn_selected(socket,&name,&n);
    return n==13&&std::memcmp(name,"peri-worker-4",13)==0;
}
inline bool supported(SSL* socket){return revision(socket)>=2;}

// A separate writer owns the reply-only connection. The primary SSL object
// stays confined to the existing worker. One active and one pending packet
// bound the user-space queue. Newer work supersedes unstarted copies.
class Lane {
    using Clock=std::chrono::steady_clock;
    using Time=Clock::time_point;
    static constexpr unsigned limit=256*1024;
    struct Batch {
        std::vector<unsigned char> data;
        unsigned mode=0,id=0,size=0;
        Time at{};
    };
    SSL_CTX* context;
    const addrinfo* address;
    int primary;
    std::mutex guard;
    std::condition_variable signal;
    bool stopped=false,available=false;
    Batch next;
    std::thread writer;
    std::atomic<uint32_t> delivered{0};
    int other=-1;
    SSL* lane=nullptr;
    Time retry{};

    void drop(){
        if(lane){SSL_free(lane);lane=nullptr;}
        if(other>=0){close(other);other=-1;}
        retry=Clock::now()+std::chrono::milliseconds(800);
    }
    bool open(unsigned id){
        if(lane){
            // A reply-only connection may be idle during healthy intervals.
            // Observe disconnects even when there are no copies to write.
            pollfd ready{other,0,0};
#ifdef POLLRDHUP
            ready.events=POLLRDHUP;
#endif
            if(::poll(&ready,1,0)<=0||!ready.revents)return true;
            drop();
        }
        if(Clock::now()<retry)return false;
        other=socket(address->ai_family,SOCK_STREAM,0);
        if(other<0){drop();return false;}
        int yes=1,buffer=int(limit);
        timeval timeout{0,80000};
        if(setsockopt(other,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout))||
           setsockopt(other,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout))||
           setsockopt(other,SOL_SOCKET,SO_SNDBUF,&buffer,sizeof(buffer))||
           setsockopt(other,IPPROTO_TCP,TCP_NODELAY,&yes,sizeof(yes))||
           connect(other,address->ai_addr,address->ai_addrlen)){
            drop();return false;
        }
        lane=SSL_new(context);
        const uint32_t hello[]={0x33524850u,id};
        if(!lane||SSL_set_fd(lane,other)!=1||SSL_set1_host(lane,"gateway")!=1||
           !offer(lane)||SSL_connect(lane)!=1||SSL_get_verify_result(lane)!=X509_V_OK||
           !supported(lane)||SSL_write(lane,hello,sizeof(hello))!=sizeof(hello)){
            drop();return false;
        }
        return true;
    }
    bool done(unsigned id)const{
        return delivered.load(std::memory_order_acquire)==id;
    }
    void run() noexcept{
        try{
            Batch b;
            b.data.reserve(limit);
            unsigned budget=65536;
            for(;;){
                {
                    std::unique_lock<std::mutex> lk(guard);
                    signal.wait(lk,[&]{return stopped||available;});
                    if(stopped)return;
                    available=false;
                    std::swap(b,next);
                }
                // Credit is earned by fresh primary payload, with an explicit
                // cap even if the primary connection remains congested.
                const bool patient=b.mode==1;
                budget=std::min(patient?limit:2u*limit,budget+(b.size*(patient?13u:11u))/100u);
                const unsigned delay=patient?7200u:b.mode==2?4100u:b.mode==3?8400u:1650u;
                const auto due=b.at+std::chrono::microseconds(delay);
                if(done(b.id)||!open(b.id))continue;
                {
                    std::unique_lock<std::mutex> lk(guard);
                    signal.wait_until(lk,due,[&]{return stopped||available||done(b.id);});
                    if(stopped)return;
                    if(available||done(b.id))continue;
                }
                int queued=0,otherq=0;
                if(b.size>budget||Clock::now()>b.at+std::chrono::milliseconds(18)||
                   ioctl(primary,TIOCOUTQ,&queued)||queued<=0||
                   ioctl(other,TIOCOUTQ,&otherq)||otherq<0||unsigned(otherq)+b.size>limit||
                   done(b.id))continue;
                budget-=b.size;
                if(SSL_write(lane,b.data.data(),int(b.size))!=int(b.size))drop();
            }
        }catch(...){drop();}
    }
public:
    Lane(SSL_CTX* ctx,const addrinfo* endpoint,int fd):context(ctx),address(endpoint),primary(fd){
        try{next.data.reserve(limit);writer=std::thread(&Lane::run,this);}
        catch(...){stopped=true;}
    }
    ~Lane(){
        {std::lock_guard<std::mutex> lk(guard); stopped=true;}
        signal.notify_all();
        if(writer.joinable())writer.join();
        drop();
    }
    void submit(unsigned mode,unsigned id,const void* ptr,unsigned n) noexcept{
        if(!mode||!n||n>limit)return;
        try{
            const auto time=Clock::now();
            const auto data=static_cast<const unsigned char*>(ptr);
            std::unique_lock<std::mutex> lk(guard,std::try_to_lock);
            if(!lk.owns_lock()||stopped)return;
            next.data.assign(data,data+n);
            next.mode=mode;next.id=id;next.size=n;next.at=time;
            available=true;
            lk.unlock();
            signal.notify_one();
        }catch(...){}
    }
    void acknowledge(unsigned id) noexcept{
        delivered.store(id,std::memory_order_release);
        signal.notify_one();
    }
};
}
