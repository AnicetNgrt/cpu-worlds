// Memory that a worker holds but has not used for some minutes can become slow to reach: the host below the machine takes it away without Linux
// showing it, and the first strip in a place nobody visited for a while then waits page by page. A thread of the lowest priority therefore reads
// one byte of every page the program has in memory, again and again. It only reads, through the kernel: a block given back meanwhile is an error
// code, not a crash. Pages that Linux itself has put into swap, or that were never written, are left alone, so it asks for no memory.
//   PERI_MEMORY_KEEP=45       one round over everything in about 45 seconds. 0 or unset: no thread at all.
//                             The very first round runs on all processors before begin() returns, so that no player meets it.
//   PERI_MEMORY_FIRST=n       only for tests: threads of that first round, 0 = none, the first round then runs beside the players.
//   PERI_MEMORY_SAY=1         a line for every round instead of every twentieth.
// Call begin() once, when the start is finished and before players are admitted.
#pragma once
#ifdef __linux__
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <thread>
#include <utility>
#include <vector>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <time.h>
#include <unistd.h>
namespace memory_keeper {
using Clock=std::chrono::steady_clock;
inline double since(Clock::time_point a){return std::chrono::duration<double>(Clock::now()-a).count();}
struct Range {std::uintptr_t from,to;};
inline std::vector<Range> written(){      // the program's own writable memory, no files, no shared memory
    std::vector<Range> all;if(std::FILE* f=std::fopen("/proc/self/maps","r")){char l[1024];while(std::fgets(l,sizeof l,f)){unsigned long a,b,node;char r[8];
        if(std::sscanf(l,"%lx-%lx %7s %*s %*s %lu",&a,&b,r,&node)==4&&r[0]=='r'&&r[1]=='w'&&r[3]=='p'&&!node)all.push_back({a,b});}std::fclose(f);}
    return all;}
constexpr std::uintptr_t page=4096,block=512*page;
constexpr std::uint64_t here=1ull<<63;
inline int present(int map,std::uintptr_t from,std::uintptr_t to,std::uint64_t* e){      // entries of up to 512 pages
    const size_t n=size_t((to-from)/page);const ssize_t got=pread(map,e,n*8,off_t(from/page*8));return got<0?-1:int(got/8);}
inline void first(int threads){           // one byte of every page in memory, blocks of 2 MB handed out in turn
    const auto t0=Clock::now();std::vector<Range> pieces;for(const Range& r:written())for(std::uintptr_t p=r.from;p<r.to;){const std::uintptr_t end=std::min(r.to,(p/block+1)*block);pieces.push_back({p,end});p=end;}
    std::atomic<size_t> next{0},pages{0};std::vector<std::thread> all;const pid_t self=getpid();
    for(int k=0;k<threads;++k)all.emplace_back([&]{const int map=open("/proc/self/pagemap",O_RDONLY|O_CLOEXEC);if(map<0)return;std::uint64_t e[512];iovec far[512];char to[512];
        for(size_t j;(j=next++)<pieces.size();){const Range r=pieces[j];const int n=present(map,r.from,r.to,e);size_t c=0;
            for(int i=0;i<n;++i)if(e[i]&here)far[c++]={reinterpret_cast<void*>(r.from+std::uintptr_t(i)*page),1};
            for(size_t from=0;from<c;){iovec one{to,c-from};const ssize_t got=process_vm_readv(self,&one,1,far+from,c-from,0);if(got<=0)++from;else{from+=size_t(got);pages+=size_t(got);}}}
        close(map);});
    for(auto& t:all)t.join();
    std::fprintf(stderr,"MEMORY first: %.2f GB with %d threads in %.2f s\n",double(pages.load())*4096/1073741824,threads,since(t0));
}
inline void keep(double every,bool say){
    setpriority(PRIO_PROCESS,id_t(syscall(SYS_gettid)),19);
    const int map=open("/proc/self/pagemap",O_RDONLY|O_CLOEXEC);if(map<0){std::fputs("MEMORY keep: no page map, stopped\n",stderr);return;}
    std::vector<std::uint64_t> e(512);std::vector<iovec> far(512);std::vector<char> to(512);const pid_t self=getpid();
    double lost=0,most=0,used=0;size_t late=0;auto cpu=[]{timespec c;clock_gettime(CLOCK_THREAD_CPUTIME_ID,&c);return double(c.tv_sec)+double(c.tv_nsec)*1e-9;};
    for(long round=1;;++round){
        const std::vector<Range> all=written();double total=0,done=0;for(const Range& r:all)total+=double(r.to-r.from);
        const auto t0=Clock::now();size_t pages=0,failed=0,groups=0;if(total<1)total=1;
        for(const Range& r:all)for(std::uintptr_t p=r.from;p<r.to;){
            const std::uintptr_t end=std::min(r.to,(p/block+1)*block);const int n=present(map,p,end,e.data());size_t k=0;
            for(int i=0;i<n;++i)if(e[size_t(i)]&here)far[k++]={reinterpret_cast<void*>(p+std::uintptr_t(i)*page),1};
            for(size_t from=0;from<k;){iovec one{to.data(),k-from};const auto x=Clock::now();
                const ssize_t got=process_vm_readv(self,&one,1,far.data()+from,k-from,0);const double u=since(x);++groups;
                if(u>1e-3){++late;lost+=u;}if(u>most)most=u;
                if(got<=0){++failed;++from;}else{pages+=size_t(got);from+=size_t(got);}
                if(failed>=4096&&!pages){std::fputs("MEMORY keep: reading is not allowed here, stopped\n",stderr);close(map);return;}}
            done+=double(end-p);p=end;
            const double ahead=done/total*every-since(t0);if(ahead>.02)std::this_thread::sleep_for(std::chrono::duration<double>(ahead));}
        if(say||round==1||round%20==0){const double c=cpu();std::fprintf(stderr,"MEMORY keep %.0f s: round %ld in %.1f s, %.2f GB in memory, %zu given back meanwhile | since the last line: %.2f s of processor, %zu groups over 1 ms with %.2f s, longest %.1f ms\n",
            every,round,since(t0),double(pages)*4096/1073741824,failed,c-used,late,lost,most*1e3);used=c;lost=most=0;late=0;}
        const double rest=every-since(t0);if(rest>0)std::this_thread::sleep_for(std::chrono::duration<double>(rest));}
}
inline void begin(){
    const auto number=[](const char* n){const char* q=std::getenv(n);return q?std::atof(q):0.;};
    const double every=number("PERI_MEMORY_KEEP");if(!(every>0))return;
    const int threads=std::getenv("PERI_MEMORY_FIRST")?int(number("PERI_MEMORY_FIRST")):int(std::thread::hardware_concurrency());
    if(threads>0)first(std::min(threads,64));
    std::thread(keep,every<5?5:every,number("PERI_MEMORY_SAY")>0).detach();
}
}
#else
namespace memory_keeper {inline void begin(){}}
#endif
