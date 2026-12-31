// place-store.cpp   One common limit for what all places hold (PERI_PLACE_LIMIT=MiB, unset or 0 = everything as before).
// Large blocks (64 KiB and more) of each place come from an address range of its own. When the program holds more than the limit, the ranges of the places nobody has looked at for
// longest are written to a file on this machine and the same addresses are mapped to that file, privately. The bytes stay the same, so the pixels stay the same; the system may drop those pages and
// reads them again when somebody comes back. No place knows about it; its object is not built again. link-places-store.py gives every copy its own names for new and mmap.
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cmath>
#include <csignal>
#include <dirent.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <istream>
#include <map>
#include <mutex>
#include <new>
#include <pthread.h>
#include <string>
#include <sys/mman.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <vector>
namespace {
constexpr size_t PAGE=4096,LARGE=65536,CHUNK=size_t(4)<<20,WIDE=size_t(32)<<30;constexpr int MOST=512;      // 32 GiB of addresses (not memory) per place
void* sysmap(void* at,size_t n,int pr,int fl,int fd,off_t off){return (void*)syscall(SYS_mmap,at,n,pr,fl,fd,off);}
double clock_(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
size_t limit(){static const size_t v=[]{const char* e=::getenv("PERI_PLACE_LIMIT");const double q=e?std::atof(e):0;return q>0?size_t(q)<<20:size_t(0);}();return v;}
enum : uint8_t {PLAIN=0,MOVING=1,FILED=2,LEFT=3,LAYING=4,COPYING=5};      // MOVING: on its way to the disk, anybody may call it off (LEFT); LAYING: the disk has it, only the addresses are being changed, that never touches the disk
// An allocation can be returned and a new one given the same address during
// disk I/O. Track changes to this transfer's original mappings under gate.
// The single writer publishes the pointer only while its frame exists.
struct MovingPages {
    size_t start;
    unsigned char gone[CHUNK/PAGE]{};
    void retire(size_t a,size_t b){
        a=std::max(a,start); b=std::min(b,start+CHUNK);
        if(a<b)std::memset(gone+(a-start)/PAGE,1,(b-a)/PAGE);
    }
};
struct Range {
    MovingPages* protecting=nullptr;
    // Give only marks the affected pieces. The single place writer
    // releases old file blocks, including pieces above the new top.
    static constexpr size_t words=WIDE/CHUNK/64;
    static_assert(words*64*CHUNK==WIDE);
    uint64_t retired[words]{};
    std::atomic<bool> pending{false};
    char* base=nullptr;size_t top=0;std::mutex gate;std::multimap<size_t,size_t> bySize;std::map<size_t,size_t> byPlace;      // free runs: length -> offset, offset -> length
    uint32_t* pages=nullptr;uint8_t* fresh=nullptr;std::atomic<uint8_t>* state=nullptr;int file=-1;std::atomic<double> used{0};double moved=-1;size_t live=0;std::atomic<int> reads{0},busy{0};std::atomic<uint8_t> away{0};std::mutex turn;std::vector<uint64_t> sums;};      // pages: length of the block that begins here; fresh: 1 = a page of a new block, what the file holds at its place belongs to an older block
Range* ranges=nullptr;char* whole=nullptr;std::atomic<int> watching{0};struct sigaction before_,bus_;std::string folder;std::atomic<long> waited{0};std::atomic<int> shut{0};std::atomic<int> mine_[4];
// Nobody who draws ever waits for the disk to take something: whoever writes into a piece, gives a block back or reads a file into it calls the move of that piece off, and it stays in memory. A disk that needs more than
// PERI_PLACE_SLOW seconds (1) for a piece of 4 MiB pauses the store for 60 s, then 120, up to 600 s. All files of the program together never take more than PERI_PLACE_DISK MiB (12288). They have no name, so the
// system frees them when the program ends in any way; names left by a system that cannot do that are taken away at the start, in the own folder only and only of programs that are gone.
// The disk must never decide what is drawn. A piece leaves the memory only after the disk has taken it without a fault; on a real fault everything stays in memory
// and the store rests for good. Low free space before a write pauses spills until a piece fits above PERI_PLACE_ROOM (at least 8192 MiB).
// On return every piece is compared with its original sum. A piece that differs or cannot be read ends the program with one line,
// so that it starts anew with fresh places: the bytes have no second copy.
void rest(const char* why,int e){if(!shut.exchange(1))std::fprintf(stderr,"PLACE STORE RESTS: %s (%s). Everything stays in memory from now on.\n",why,e?std::strerror(e):"no system fault");}
double number(const char* n,double d){const char* e=::getenv(n);return e&&*e?std::atof(e):d;}
// Only watch() reads or writes this state. A shortage is advisory, never
// a reason to clear shut. Unlike the slow-disk pause, pressure cannot bypass it.
struct RoomWait {
    double retry=0,delay=0;
    bool blocked(double now) const {return now<retry;}
    bool offer(double now,double freeBytes,double needBytes){
        if(now<retry)return false;
        if(freeBytes>=needBytes){retry=0;return true;}
        delay=delay==0?1:delay<8?delay*2:8;
        retry=now+delay;
        return false;
    }
    bool progress(){
        if(retry!=0||delay==0)return false;
        delay=0;return true;
    }
} roomWait;
bool roomForPiece(int file){
    if(shut||roomWait.blocked(clock_()))return false;
    static const double reserve=std::max(8192.,number("PERI_PLACE_ROOM",8192.));
    struct statvfs v;
    if(file<0?statvfs(folder.c_str(),&v):fstatvfs(file,&v)){rest("the disk space cannot be read",errno);return false;}
    if(!v.f_frsize){rest("the disk block size is unknown",0);return false;}
    const double freeBytes=double(v.f_bavail)*double(v.f_frsize);
    const double needBytes=reserve*1048576.+double(CHUNK)+1048576.;
    const bool first=roomWait.delay==0;
    if(roomWait.offer(clock_(),freeBytes,needBytes))return true;
    if(first)std::fprintf(stderr,"PLACE STORE LOW: %.0f MiB free, need %.0f MiB before a piece. Retrying in the background.\n",freeBytes/1048576.,needBytes/1048576.);
    return false;
}
std::atomic<double> pause_{0};double paused=0;std::atomic<long> off_{0};
// A pause spares a slow disk, but not at any price: from 1,000 MiB over the limit on the store goes on writing through it.
bool pausing(size_t now){return clock_()<pause_&&now<=limit()+(size_t(1000)<<20);}
void slow(double t){paused=paused?std::min(600.,paused*2):60;pause_=clock_()+paused;std::fprintf(stderr,"PLACE STORE PAUSES: the disk needed %.1f s for one piece. No limit for the next %.0f s, unless memory goes 1,000 MiB over it.\n",t,paused);}
void tidy(){static const std::string own=folder+"/perihelion-places";struct stat v;if(mkdir(own.c_str(),0700)&&errno!=EEXIST){rest("the own folder cannot be made",errno);return;}if(lstat(own.c_str(),&v)||!S_ISDIR(v.st_mode)||v.st_uid!=geteuid()){rest("the own folder belongs to somebody else",0);return;}folder=own;
    if(DIR* d=opendir(own.c_str())){while(dirent* e=readdir(d)){int pid=0,k=0,end=0;if(std::sscanf(e->d_name,"place-%d-%d%n",&pid,&k,&end)==2&&!e->d_name[end]&&pid>0&&(pid==getpid()||(kill(pid,0)&&errno==ESRCH)))unlinkat(dirfd(d),e->d_name,0);}closedir(d);}}
void lost(const char* s,size_t n){(void)!write(2,s,n);for(int f=3;f<65536;++f)shutdown(f,SHUT_RDWR);_exit(75);}      // the lines to the outside end first: a thread that hangs in the disk could keep them open
int fake(const char* n){const char* e=::getenv(n);return e?std::atoi(e):0;}      // tests only: PERI_PLACE_TESTFULL=k, the k-th piece finds the disk full; PERI_PLACE_TESTBAD=k, piece k of a file is damaged
uint64_t sumOf(const char* p,size_t n){uint64_t a=0x9E3779B97F4A7C15ull,b=n;const uint64_t* q=(const uint64_t*)p;for(size_t i=0;i<n/8;i+=2){a=(a^q[i])*0xff51afd7ed558ccdull;a^=a>>32;b=(b^q[i+1])*0xc4ceb9fe1a85ec53ull;b^=b>>32;}return (a^(b<<1))|1;}
bool whole_(int f,size_t c,char* to){size_t g=0;while(g<CHUNK){const ssize_t n=pread(f,to+g,CHUNK-g,off_t(c*CHUNK+g));if(n<0&&errno==EINTR)continue;if(n<=0)return false;g+=size_t(n);}return true;}
bool begin(){static const bool ok=[]{if(!limit())return false;void* p=sysmap(nullptr,WIDE*MOST,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);if(p==MAP_FAILED)return false;ranges=new Range[MOST];
        for(int k=0;k<MOST;++k)ranges[k].base=(char*)p+WIDE*k;whole=(char*)p;return true;}();return ok;}
void open_(Range& r){if(r.pages)return;void* a=sysmap(nullptr,WIDE/PAGE*4,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0),*b=sysmap(nullptr,WIDE/CHUNK+PAGE,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);void* c=sysmap(nullptr,WIDE/PAGE,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);if(a==MAP_FAILED||b==MAP_FAILED||c==MAP_FAILED)throw std::bad_alloc();
    r.state=(std::atomic<uint8_t>*)b;r.fresh=(uint8_t*)c;r.pages=(uint32_t*)a;}
void drop(Range& r,size_t at,size_t n){r.bySize.emplace(n,at);r.byPlace.emplace(at,n);}
void lift(Range& r,std::map<size_t,size_t>::iterator i){for(auto q=r.bySize.lower_bound(i->second);;++q)if(q->second==i->first){r.bySize.erase(q);break;}r.byPlace.erase(i);}
void* take(int k,size_t n,size_t al){                          // fresh zeroed pages, as from the system
    Range& r=ranges[k];const size_t need=(n+PAGE-1)&~(PAGE-1);if(al<PAGE)al=PAGE;if(al>PAGE)return nullptr;std::lock_guard<std::mutex> hold(r.gate);open_(r);size_t at;
    const auto q=r.bySize.lower_bound(need);
    if(q!=r.bySize.end()){at=q->second;const size_t len=q->first;r.byPlace.erase(at);r.bySize.erase(q);if(len>need)drop(r,at+need,len-need);}
    else{at=r.top;if(at+need>WIDE)return nullptr;r.top+=need;}
    if(sysmap(r.base+at,need,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED,-1,0)==MAP_FAILED){drop(r,at,need);errno=ENOMEM;return nullptr;}
    std::memset(r.fresh+at/PAGE,1,need/PAGE);r.pages[at/PAGE]=uint32_t(need/PAGE);r.live+=need;r.used.store(clock_(),std::memory_order_relaxed);return r.base+at;}      // a place that is still being built counts as used
bool ours(const void* p){return whole&&uintptr_t(p)-uintptr_t(whole)<WIDE*MOST;}
void give(void* p){
    const size_t d=uintptr_t(p)-uintptr_t(whole);Range& r=ranges[d/WIDE];size_t at=d%WIDE;
    for(;;){                                                    // a block that is being moved right now: call the move off, or its end would lay old bytes over the next block
        std::unique_lock<std::mutex> hold(r.gate);size_t n=size_t(r.pages[at/PAGE])*PAGE;if(!n){static const char s[]="PERI_PLACE_LIMIT: a block was given back twice\n";(void)!write(2,s,sizeof s-1);std::abort();}
        bool busy=false;for(size_t c=at/CHUNK;c<=(at+n-1)/CHUNK;++c){uint8_t w=MOVING;if(!r.state[c].compare_exchange_strong(w,LEFT))busy|=w==LAYING||w==COPYING;}if(busy){hold.unlock();sched_yield();continue;}
        if(sysmap(r.base+at,n,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED|MAP_NORESERVE,-1,0)==MAP_FAILED){
            // Preserve the live accounting if the address could not be retired.
            rest("a returned place allocation cannot be detached",errno);
            return;
        }
        if(r.protecting)r.protecting->retire(at,at+n);
r.pages[at/PAGE]=0;r.live-=n;
        for(size_t c=at/CHUNK;c<=(at+n-1)/CHUNK;++c)r.retired[c>>6]|=uint64_t(1)<<(c&63);
        r.pending.store(true,std::memory_order_release);
        auto i=r.byPlace.lower_bound(at);if(i!=r.byPlace.end()&&i->first==at+n){n+=i->second;const auto j=i;i=std::next(i);lift(r,j);}
        if(i!=r.byPlace.begin()){const auto j=std::prev(i);if(j->first+j->second==at){at=j->first;n+=j->second;lift(r,j);}}
        if(at+n==r.top)r.top=at;else drop(r,at,n);return;}}
void fault(int s,siginfo_t* i,void* u){if(s==SIGBUS){if(i&&ours(i->si_addr)){static const char m[]="PLACE STORE LOST: the disk could not give a page back. The program ends and has to start anew.\n";lost(m,sizeof m-1);}if((bus_.sa_flags&SA_SIGINFO)&&bus_.sa_sigaction){bus_.sa_sigaction(s,i,u);return;}if(bus_.sa_handler!=SIG_DFL&&bus_.sa_handler!=SIG_IGN&&bus_.sa_handler){bus_.sa_handler(s);return;}signal(s,SIG_DFL);raise(s);return;}
                         // somebody writes into a piece that is on its way into the file: the move is called off, then the write is done again
    if(i&&ours(i->si_addr)){const size_t d=uintptr_t(i->si_addr)-uintptr_t(whole);Range& r=ranges[d/WIDE];
        static thread_local uintptr_t last=0;static thread_local int again=0;const uintptr_t page=uintptr_t(i->si_addr)/PAGE;if(last==page)++again;else{last=page;again=0;}
        if(r.state&&again<2000){const int keep=errno;auto& q=r.state[(d%WIDE)/CHUNK];for(;;){uint8_t w=q.load(std::memory_order_acquire);if(w==MOVING)q.compare_exchange_strong(w,LEFT);if(w==LAYING||w==COPYING){++waited;timespec t{0,20000};nanosleep(&t,nullptr);continue;}if(w==MOVING)continue;if(w==LEFT)mprotect((void*)(page*PAGE),PAGE,PROT_READ|PROT_WRITE);break;}if(again>20){timespec t{0,100000};nanosleep(&t,nullptr);}errno=keep;return;}}
    if((before_.sa_flags&SA_SIGINFO)&&before_.sa_sigaction){before_.sa_sigaction(s,i,u);return;}
    if(before_.sa_handler!=SIG_DFL&&before_.sa_handler!=SIG_IGN&&before_.sa_handler){before_.sa_handler(s);return;}
    signal(s,SIG_DFL);raise(s);}
// What only the program's memory holds. Pages of files, its own ones read back and the maps of the worlds, are left out: the system drops them by itself when it needs room.
size_t anon(){size_t v=0;if(std::FILE* f=std::fopen("/proc/self/status","r")){char l[200];long k;while(std::fgets(l,sizeof l,f))if(std::sscanf(l,"RssAnon: %ld",&k)==1){v=size_t(k)<<10;break;}std::fclose(f);}return v;}
// One place into its file. Only pages that are the program's own (changed since the last time) are written; pages nobody ever touched stay holes and read as zeros.
// No syscall writing to the disk may dereference a place allocation. A short
// COPY excludes return, a write fault and Reading just for a CPU copy. It
// never spans disk I/O. A concurrent caller can cancel between copies, and
// remains free to retire and reuse the storage throughout the file write.
bool snapshot(Range& r,size_t c,size_t at,size_t end,char* bytes){
    while(at<end){
        const size_t n=std::min(end-at,size_t(64)<<10);
        uint8_t want=MOVING;
        if(!r.state[c].compare_exchange_strong(want,COPYING))return false;
        std::memcpy(bytes+at-c*CHUNK,r.base+at,n);
        r.state[c].store(MOVING,std::memory_order_release);
        at+=n;
    }
    return true;
}
bool writable(Range& r,MovingPages& p,size_t at,size_t end){
    // gate held. An address returned since protection, reused or not, is
    // owned by its new mapping and must never be touched by stale cleanup.
    while(at<end){
        if(p.gone[(at-p.start)/PAGE]){at+=PAGE;continue;}
        size_t first=at;
        while(at<end&&!p.gone[(at-p.start)/PAGE])at+=PAGE;
        if(mprotect(r.base+first,at-first,PROT_READ|PROT_WRITE))return false;
    }
    return true;
}
size_t move(int k,double scheduled){
    Range& r=ranges[k];if(!r.pages||shut||roomWait.blocked(clock_()))return 0;
    static size_t resume[MOST]={}; // watch only, interrupted chunk index plus one
    const bool recovering=roomWait.delay!=0||resume[k]!=0;
    if(r.file<0){if(!roomForPiece(r.file))return 0;r.file=open(folder.c_str(),O_TMPFILE|O_RDWR|O_CLOEXEC,0600);if(r.file<0){const std::string n=folder+"/place-"+std::to_string(getpid())+"-"+std::to_string(k);r.file=open(n.c_str(),O_RDWR|O_CREAT|O_EXCL|O_CLOEXEC,0600);if(r.file<0){rest("no file can be made",errno);return 0;}unlink(n.c_str());}if(ftruncate(r.file,off_t(WIDE))){rest("the file cannot be sized",errno);close(r.file);r.file=-1;return 0;}}
    static const int map=open("/proc/self/pagemap",O_RDONLY|O_CLOEXEC);if(map<0){rest("the page list cannot be read",errno);return 0;}size_t sum=0,quick=0;
    // One writer, one private anonymous staging area. Never a place buffer.
    static char* const all=(char*)sysmap(nullptr,CHUNK,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(all==MAP_FAILED){rest("the private transfer buffer cannot be mapped",ENOMEM);return 0;}
    std::vector<uint64_t> flag(CHUNK/PAGE);size_t top;{std::lock_guard<std::mutex> hold(r.gate);top=r.top;}
    static const size_t most=size_t(number("PERI_PLACE_DISK",12288))<<20;size_t other=0;for(int j=0;j<MOST;++j){struct stat v;if(j!=k&&ranges[j].file>=0&&!fstat(ranges[j].file,&v))other+=size_t(v.st_blocks)*512;}
    const size_t pieces=(top+CHUNK-1)/CHUNK;
    const size_t first=resume[k]&&resume[k]<=pieces?resume[k]-1:0;
    resume[k]=0;bool pending=false,filed=false;
    for(size_t i=0;i<pieces;++i){
        const size_t c=(first+i)%pieces; // revisit any changed prefix after the tail
        // Never hold the place gate, turn, or protected pages across a free-space probe.
        if(!roomForPiece(r.file)||(recovering&&(r.reads.load()||(r.away.load()==2&&mine_[1].load())||r.used.load()>scheduled))){
            if(!shut){resume[k]=c+1;pending=true;}
            break;
        }
        std::lock_guard<std::mutex> turn_(r.turn);{struct stat v;if(fstat(r.file,&v)){rest("the file cannot be read",errno);break;}if(other+size_t(v.st_blocks)*512+CHUNK+(size_t(1)<<20)>most){static bool told=false;if(!told){told=true;std::fprintf(stderr,"PLACE STORE FULL: the files hold their %zu MiB. The rest stays in memory.\n",most>>20);}break;}}const double begun=clock_();
        // the system itself does not wait for a protected page, it refuses: a file being read into this place goes first, and the next one waits for this piece
        struct Quiet {Range& r;explicit Quiet(Range& a):r(a){for(;;){r.busy=1;if(!r.reads)return;r.busy=0;while(r.reads)usleep(200);}}~Quiet(){r.busy=0;}} quiet(r);
    MovingPages protectedNow{c*CHUNK};
    uint8_t originalFresh[CHUNK/PAGE];
        std::vector<std::pair<size_t,size_t>> runs;                // blocks in this piece: offset, length
        {std::lock_guard<std::mutex> hold(r.gate);const size_t a=c*CHUNK,b=std::min(a+CHUNK,r.top);if(a>=b)break;size_t at=a;auto i=r.byPlace.upper_bound(a);if(i!=r.byPlace.begin()){const auto j=std::prev(i);if(j->first+j->second>a)at=std::min(b,j->first+j->second);}
            while(at<b){i=r.byPlace.lower_bound(at);const size_t e=i==r.byPlace.end()?b:std::min(b,i->first);if(e>at)runs.push_back({at,e-at});at=i==r.byPlace.end()?b:std::min(b,i->first+i->second);}
            if(runs.empty())continue;if(pread(map,flag.data(),CHUNK/PAGE*8,off_t((uintptr_t(r.base)+a)/PAGE*8))!=ssize_t(CHUNK/PAGE*8))continue;size_t mine=0;for(const auto& q:runs)for(size_t o=q.first;o<q.first+q.second;o+=PAGE){const uint64_t f=flag[(o-a)/PAGE];mine+=f>>62;}/* in memory or in swap, its own or read back */
            if(mine<8)continue;/* nearly empty */r.state[c].store(MOVING);bool hard=true;for(const auto& q:runs)hard&=!mprotect(r.base+q.first,q.second,PROT_READ);if(!hard){const int e=errno;for(const auto& q:runs)mprotect(r.base+q.first,q.second,PROT_READ|PROT_WRITE);r.state[c].store(PLAIN,std::memory_order_release);rest("a piece cannot be protected",e);break;}
      std::memcpy(originalFresh,r.fresh+c*(CHUNK/PAGE),CHUNK/PAGE);
      r.protecting=&protectedNow;
      r.busy=2;
    }
        bool good=pread(map,flag.data(),CHUNK/PAGE*8,off_t((uintptr_t(r.base)+c*CHUNK)/PAGE*8))==ssize_t(CHUNK/PAGE*8);size_t fresh=0;bool cancelled=false;const auto stays=[&]{return r.state[c].load(std::memory_order_acquire)==MOVING;};uint64_t before=0;if(good){if(r.sums.size()<=c)r.sums.resize(c+1);before=r.sums[c];}const auto own=[&](size_t o){const uint64_t f=flag[(o-c*CHUNK)/PAGE];return (f>>62&1)||((f>>63&1)&&!(f>>61&1));};
    const char* stage="pagemap";
    size_t offset=c*CHUNK,span=CHUNK;
    for(const auto& q:runs){
        for(size_t o=q.first;o<q.first+q.second&&good;){
            if(!own(o)){o+=PAGE;continue;}
            size_t e=o;
            while(e<q.first+q.second&&own(e))e+=PAGE;
            if(!snapshot(r,c,o,e,all)){cancelled=true;good=false;break;}
            for(size_t w=o;w<e;){
                if(!stays()){cancelled=true;good=false;break;}
                stage="write";offset=w;span=e-w;r.sums[c]=0;
                const ssize_t n=pwrite(r.file,all+(w-c*CHUNK),e-w,off_t(w));
                if(n<=0){
                    if(n<0&&errno==EINTR)continue;
                    if(n==0)errno=EIO;
                    good=false;break;
                }
                w+=size_t(n);
            }
            if(good)fresh+=e-o;
            o=e;
        }
    }
        bool holes=false;for(const auto& q:runs)for(size_t o=q.first;o<q.first+q.second&&good;){const auto old=[&](size_t x){return originalFresh[(x-c*CHUNK)/PAGE]&&!own(x);};if(!old(o)){o+=PAGE;continue;}size_t e=o;while(e<q.first+q.second&&old(e))e+=PAGE;      // never touched, has to read as zeros
            if(!stays()){cancelled=true;good=false;break;}stage="hole";offset=o;span=e-o;r.sums[c]=0;holes=true;if(fallocate(r.file,FALLOC_FL_PUNCH_HOLE|FALLOC_FL_KEEP_SIZE,off_t(o),off_t(e-o)))good=false;o=e;}
        {static const int full=fake("PERI_PLACE_TESTFULL");static int count=0;if(full&&fresh&&++count==full){good=false;errno=ENOSPC;}}
        {static const double late=number("PERI_PLACE_TESTSLOW",0);if(late>0&&fresh)usleep(useconds_t(late*1e6));}      // tests only: every piece takes this many seconds longer
    if(good&&(fresh||holes||!before)){
        stage="readback";offset=c*CHUNK;span=CHUNK;
        good=whole_(r.file,c,all);
        if(good){
            stage="sync";
            good=!sync_file_range(r.file,off_t(c*CHUNK),off_t(CHUNK),SYNC_FILE_RANGE_WAIT_BEFORE|SYNC_FILE_RANGE_WRITE|SYNC_FILE_RANGE_WAIT_AFTER);
        }
        if(good)r.sums[c]=sumOf(all,CHUNK);
    }
    const int e=errno;
    uint8_t observed=MOVING;
    const bool commit=r.state[c].compare_exchange_strong(observed,LAYING);
    if(!good&&!cancelled){
        std::fprintf(stderr,"PLACE TRANSFER: op=%s place=%d piece=%zu offset=%zu bytes=%zu status=%u errno=%d\n",
            stage,k,c,offset,span,unsigned(observed),e);
        rest("a piece did not reach the disk",e);
    }
    if(!commit){good=false;++off_;}
    sum+=good?fresh:0;
    {
        std::lock_guard<std::mutex> hold(r.gate);
        r.protecting=nullptr;
        for(const auto& q:runs){
            if(good&&sysmap(r.base+q.first,q.second,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_FIXED|MAP_NORESERVE,r.file,off_t(q.first))==MAP_FAILED){
                rest("a piece cannot be mapped",errno);good=false;
            }
            if(good)std::memset(r.fresh+q.first/PAGE,0,q.second/PAGE);
            else if(!writable(r,protectedNow,q.first,q.first+q.second)){
                static const char s[]="PLACE STORE LOST: a live page could not be made writable again.\n";
                lost(s,sizeof s-1);
            }
        }
    }
        r.state[c].store(good?FILED:PLAIN,std::memory_order_release);filed|=good;if(shut)break;{static const double most_=number("PERI_PLACE_SLOW",1);const double t=clock_()-begun;if(t>most_&&clock_()>=pause_){slow(t);break;}if(good&&fresh>CHUNK/2)++quick;}}if(quick>200)paused=0;
    // PERI_PLACE_DROP=1 only for tests: throws the pages out of memory at once, so that coming back reads the disk
    if(sum){
        int rc;do{rc=fdatasync(r.file);}while(rc&&errno==EINTR);
        if(rc)rest("the file cannot be synchronized",errno);
        static const bool hard=::getenv("PERI_PLACE_DROP");
        if(hard&&!rc)posix_fadvise(r.file,0,0,POSIX_FADV_DONTNEED);
    }
    if(!pending)r.moved=clock_();
    if(filed){
        uint8_t here=0;r.away.compare_exchange_strong(here,1); // keep an outstanding foreground fetch
        if(!shut&&roomWait.progress())std::fprintf(stderr,"PLACE STORE RESUMES: a piece is file-backed again.\n");
    }
    return sum;}
// Somebody comes back to a place that lies in its file: read it ahead from front to back while the picture already draws. Holes are left out, they would only fill memory with zeros.
void check(int k){Range& r=ranges[k];if(r.file<0)return;std::vector<char> all(CHUNK);static const int bad=fake("PERI_PLACE_TESTBAD");
    for(size_t c=0;;++c){std::lock_guard<std::mutex> turn_(r.turn);if(c>=r.sums.size())return;if(!r.sums[c])continue;if(bad&&size_t(bad)==c+1)(void)!pwrite(r.file,"damaged!",8,off_t(c*CHUNK));
        if(!whole_(r.file,c,all.data())||sumOf(all.data(),CHUNK)!=r.sums[c]){static const char m[]="PLACE STORE LOST: a piece came back from the disk damaged. The program ends and has to start anew.\n";lost(m,sizeof m-1);}}}
void ahead(int k){Range& r=ranges[k];if(r.file<0)return;const off_t end=off_t(r.top);for(off_t a=0;a<end;){const off_t d=lseek(r.file,a,SEEK_DATA);if(d<0||d>=end)break;off_t h=lseek(r.file,d,SEEK_HOLE);if(h<0||h>end)h=end;for(off_t p=d;p<h;p+=off_t(2)<<20)readahead(r.file,p,size_t(std::min(off_t(2)<<20,h-p)));a=h;}}
void* fetch(void*){mine_[1]=int(syscall(SYS_gettid));const bool say=::getenv("PERI_PLACE_SAY");for(;;){usleep(20000);for(int k=0;k<MOST;++k)if(ranges[k].away.load(std::memory_order_relaxed)==2){ranges[k].away=0;const double a=clock_();ahead(k);check(k);if(say)std::fprintf(stderr,"PLACE STORE: place %d read ahead and checked in %.2f s\n",k,clock_()-a);}}return nullptr;}
// Sweep the spill file from the existing writer only. A retired address can
// already belong to a new anonymous allocation. Only move() can back a new
// allocation from this file, and it runs on this same thread.
constexpr size_t perPiece=CHUNK/PAGE;
struct Holes {
    uint8_t dead[perPiece]{};
    size_t count=0;
};
bool retiredPart(Range& r,size_t& c,Holes& h){
    std::lock_guard<std::mutex> hold(r.gate);
    size_t word=0;
    while(word<Range::words&&!r.retired[word])++word;
    if(word==Range::words){r.pending.store(false,std::memory_order_release);return false;}
    c=word*64+size_t(__builtin_ctzll(r.retired[word]));
    r.retired[word]&=r.retired[word]-1;
    if(c>=r.sums.size())return true;
    const size_t a=c*CHUNK,b=a+CHUNK,end=std::min(b,r.top);
    // Anything after top or wholly in the free list has no address mapped
    // from this file. A fresh live page is likewise anonymous until move().
    if(a>=end){h.count=perPiece;return true;}
    const size_t covered=(end-a)/PAGE;
    std::memcpy(h.dead,r.fresh+a/PAGE,covered);
    std::memset(h.dead+covered,1,perPiece-covered);
    auto i=r.byPlace.lower_bound(a);
    if(i!=r.byPlace.begin())--i;
    for(;i!=r.byPlace.end()&&i->first<end;++i){
        const size_t lo=std::max(a,i->first),hi=std::min(end,i->first+i->second);
        if(lo<hi)std::memset(h.dead+(lo-a)/PAGE,1,(hi-lo)/PAGE);
    }
    for(const uint8_t d:h.dead)h.count+=d!=0;
    return true;
}
bool releaseFilePages(Range& r,size_t c,const Holes& h,std::vector<char>& buffer){
    if(!h.count)return true;
    auto& expected=r.sums[c];
    const auto release=[&](size_t at,size_t len){
        if(!fallocate(r.file,FALLOC_FL_PUNCH_HOLE|FALLOC_FL_KEEP_SIZE,
                      off_t(c*CHUNK+at),off_t(len)))return true;
        rest("unused disk pages cannot be released",errno);
        return false;
    };
    if(h.count==perPiece){
        if(!release(0,CHUNK))return false;
        expected=0;
        return true;
    }
    // Never bless old, unchecked bytes in a mixed piece. A cancelled write
    // may leave no checksum. In that case leave it alone for move().
    if(!expected)return true;
    buffer.resize(CHUNK);
    if(!whole_(r.file,c,buffer.data())||sumOf(buffer.data(),CHUNK)!=expected){
        static const char msg[]="PLACE STORE LOST: a mixed piece failed the check before space recovery.\n";
        lost(msg,sizeof msg-1);
        return false;
    }
    bool ok=true;
    for(size_t j=0;j<perPiece;){
        if(!h.dead[j]){++j;continue;}
        const size_t first=j;
        while(j<perPiece&&h.dead[j])++j;
        const size_t n=(j-first)*PAGE;
        if(!release(first*PAGE,n)){ok=false;break;}
        std::memset(buffer.data()+first*PAGE,0,n);
    }
    // The next check still covers every byte, including the resulting zeros.
    expected=sumOf(buffer.data(),CHUNK);
    return ok;
}
void sweepRetired(){
    // Work in bounded passes, including during a low-space pause. No read
    // or write to the filesystem takes place under the allocation gate.
    static unsigned cursor=0;
    unsigned left=48,partial=2;
    std::vector<char> buffer;
    for(int n=0;n<MOST&&!shut&&left&&partial;++n){
        Range& r=ranges[cursor++%MOST];
        if(r.file<0||!r.pending.load(std::memory_order_acquire))continue;
        while(!shut&&left&&partial){
            std::lock_guard<std::mutex> turn(r.turn);
            size_t c=0;Holes holes;
            if(!retiredPart(r,c,holes))break;
            --left;
            if(!holes.count)continue;
            if(holes.count<perPiece)--partial;
            if(!releaseFilePages(r,c,holes,buffer))return;
        }
    }
}
void* watch(void*){
    const bool say=::getenv("PERI_PLACE_SAY");const char* q=::getenv("PERI_PLACE_IDLE");const double idle=q?std::atof(q):20;tidy();mine_[0]=int(syscall(SYS_gettid));
    for(;;){usleep(200000);size_t now=anon();
        if(!shut&&!pausing(now)&&(now>limit()||roomWait.delay!=0))sweepRetired();
        if(now<=limit()||shut||roomWait.blocked(clock_())||pausing(now))continue;const double t=clock_();std::vector<std::pair<double,int>> order;for(int k=0;k<MOST;++k){Range& r=ranges[k];const double u=r.used.load();if(r.live>(size_t(8)<<20)&&t-u>idle&&r.moved<std::max(u,.001))order.push_back({u,k});}
        const size_t quiet=order.size();std::sort(order.begin(),order.end());{std::vector<std::pair<double,int>> rest;for(int k=0;k<MOST;++k)if(ranges[k].live>(size_t(8)<<20)&&t-ranges[k].moved>30&&std::none_of(order.begin(),order.end(),[&](const std::pair<double,int>& o){return o.second==k;}))rest.push_back({ranges[k].moved,k});std::sort(rest.begin(),rest.end());order.insert(order.end(),rest.begin(),rest.end());}(void)quiet;
        for(const auto& o:order){if(now<=limit()||shut||roomWait.blocked(clock_())||pausing(now))break;const double a=clock_();const size_t n=move(o.second,t);const size_t was=now;now=anon();if(say)std::fprintf(stderr,"PLACE STORE: place %d, last move or use %.0f s ago, %.0f MiB written in %.2f s, program holds %.0f -> %.0f MiB, writers waited %ld times, moves called off %ld\n",o.second,t-o.first,n/1048576.,clock_()-a,was/1048576.,now/1048576.,waited.load(),off_.load());}}
    return nullptr;}
}
// A disk that does not answer while somebody needs a page from it: after PERI_PLACE_READ seconds (8) the program ends, so that its strips are given to another worker. It takes both: a small read past the memory that
// gets no answer for that long, and a drawing thread that sleeps in the system without a break for that long.
namespace {std::atomic<double> asked_{0};
void* ask(void*){mine_[2]=int(syscall(SYS_gettid));void* m=nullptr;if(posix_memalign(&m,PAGE,PAGE))return nullptr;for(;;){sleep(1);for(int k=0;k<MOST;++k)if(ranges[k].file>=0){asked_=clock_();const off_t d=lseek(ranges[k].file,0,SEEK_DATA);if(d>=0){const std::string n="/proc/self/fd/"+std::to_string(ranges[k].file);const int f=open(n.c_str(),O_RDONLY|O_DIRECT|O_CLOEXEC);if(f>=0){(void)!pread(f,m,PAGE,d/off_t(PAGE)*off_t(PAGE));close(f);}}asked_=0;if(d>=0)break;}}return nullptr;}
void* guard(void*){const double most=number("PERI_PLACE_READ",8);std::map<int,double> since;for(;;){usleep(500000);const double a=asked_,t=clock_();if(!a||t-a<1){since.clear();continue;}
    std::map<int,double> now;if(DIR* d=opendir("/proc/self/task")){while(dirent* e=readdir(d)){const int id=std::atoi(e->d_name);if(id<=0||id==mine_[0]||id==mine_[1]||id==mine_[2])continue;char n[64],l[512];std::snprintf(n,sizeof n,"/proc/self/task/%d/stat",id);const int f=open(n,O_RDONLY|O_CLOEXEC);if(f<0)continue;const ssize_t g=read(f,l,sizeof l-1);close(f);if(g<=0)continue;l[g]=0;const char* q=std::strrchr(l,')');if(!q||q[1]!=' '||q[2]!='D')continue;const auto i=since.find(id);now[id]=i==since.end()?t:i->second;}closedir(d);}
    since.swap(now);if(t-a<most)continue;for(const auto& q:since)if(t-q.second>=most){static const char m[]="PLACE STORE LOST: the disk does not answer and a picture waits for it. The program ends and has to start anew.\n";lost(m,sizeof m-1);}}return nullptr;}
}
extern "C" void placeSeen(int k){                               // called whenever a picture asks this place for something
    if(k<0||k>=MOST||!begin())return;ranges[k].used.store(clock_(),std::memory_order_relaxed);{uint8_t was=1;if(ranges[k].away.load(std::memory_order_relaxed)==1)ranges[k].away.compare_exchange_strong(was,2);}int z=0;if(watching.load(std::memory_order_relaxed)||!watching.compare_exchange_strong(z,1))return;
    const char* f=::getenv("PERI_PLACE_FOLDER");folder=f&&*f?f:"/var/tmp";struct sigaction a;std::memset(&a,0,sizeof a);a.sa_sigaction=fault;a.sa_flags=SA_SIGINFO|SA_NODEFER|SA_RESTART|SA_ONSTACK;sigemptyset(&a.sa_mask);sigaction(SIGSEGV,&a,&before_);sigaction(SIGBUS,&a,&bus_);
    pthread_t t;if(!pthread_create(&t,nullptr,watch,nullptr))pthread_detach(t);if(!pthread_create(&t,nullptr,ask,nullptr))pthread_detach(t);if(!pthread_create(&t,nullptr,guard,nullptr))pthread_detach(t);if(!::getenv("PERI_PLACE_NOAHEAD")&&!pthread_create(&t,nullptr,fetch,nullptr))pthread_detach(t);}
struct Reading {Range* r=nullptr;Reading(const void* p,size_t n){if(!ours(p)||!n)return;const size_t d=uintptr_t(p)-uintptr_t(whole);r=&ranges[d/WIDE];const size_t at=d%WIDE;
    for(;;){++r->reads;if(r->busy!=1)break;--r->reads;while(r->busy==1)usleep(100);}      // 1: a piece is being protected, that takes microseconds
    if(r->state)for(size_t c=at/CHUNK;c<=(at+n-1)/CHUNK;++c)for(;;){uint8_t w=MOVING;if(r->state[c].compare_exchange_strong(w,LEFT)||w==LEFT){const size_t a=std::max(at&~(PAGE-1),c*CHUNK),b=std::min((at+n+PAGE-1)&~(PAGE-1),(c+1)*CHUNK);mprotect(r->base+a,b-a,PROT_READ|PROT_WRITE);break;}if(w!=LAYING&&w!=COPYING)break;usleep(50);}}
    ~Reading(){if(r)--r->reads;}};
extern "C" size_t placeRead(void* p,size_t a,size_t n,std::FILE* f){Reading hold(p,a*n);return std::fread(p,a,n,f);}
extern "C" void* placeStream(void* i,char* p,long n){Reading hold(p,n>0?size_t(n):0);((std::istream*)i)->read(p,n);return i;}
// What a town needs after the start comes and goes with the pictures: the drawing program has a store for such blocks (server/flight-memory.hpp).
extern "C" void* largeBlock(size_t)noexcept __attribute__((weak));
extern "C" void* placeNew(int k,size_t n,size_t al){
    if(n>=LARGE&&al<=PAGE&&k<MOST&&largeBlock)if(void* p=largeBlock(n))return p;
    if(n>=LARGE&&al<=PAGE&&k<MOST&&begin()){if(void* p=take(k,n,PAGE))return p;}
    if(al>__STDCPP_DEFAULT_NEW_ALIGNMENT__)return ::operator new(n,std::align_val_t(al));return ::operator new(n);}
extern "C" void* placeMap(int k,void* at,size_t n,int pr,int fl,int fd,off_t off){
    if(!at&&(fl&MAP_ANONYMOUS)&&(fl&MAP_PRIVATE)&&!(fl&(MAP_FIXED|MAP_GROWSDOWN))&&pr==(PROT_READ|PROT_WRITE)&&n>=LARGE&&k<MOST&&begin())if(void* p=take(k,n,PAGE))return p;
    return sysmap(at,n,pr,fl,fd,off);}
extern "C" int placeUnmap(int,void* p,size_t n){
    if(!ours(p))return (int)syscall(SYS_munmap,p,n);const size_t d=uintptr_t(p)-uintptr_t(whole);Range& r=ranges[d/WIDE];if(d%PAGE||size_t(r.pages[d%WIDE/PAGE])*PAGE!=((n+PAGE-1)&~(PAGE-1))){errno=EINVAL;return -1;}give(p);return 0;}
// The live worker has its own operator delete (server/flight-memory.hpp); put-store-worker.py makes it ask here first. Returns 1 when the block was ours.
extern "C" int placeTook(void* p)noexcept{if(!ours(p))return 0;give(p);return 1;}
#ifndef PLACE_WORKER
// A block may be given back by the standard library or by another part than the one that asked for it: the address says whose it is.
void operator delete(void* p)noexcept{if(ours(p))give(p);else std::free(p);}
void operator delete[](void* p)noexcept{::operator delete(p);}void operator delete(void* p,size_t)noexcept{::operator delete(p);}void operator delete[](void* p,size_t)noexcept{::operator delete(p);}
void operator delete(void* p,std::align_val_t)noexcept{::operator delete(p);}void operator delete[](void* p,std::align_val_t)noexcept{::operator delete(p);}
void operator delete(void* p,size_t,std::align_val_t)noexcept{::operator delete(p);}void operator delete[](void* p,size_t,std::align_val_t)noexcept{::operator delete(p);}
void operator delete(void* p,const std::nothrow_t&)noexcept{::operator delete(p);}void operator delete[](void* p,const std::nothrow_t&)noexcept{::operator delete(p);}
#endif