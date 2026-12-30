#pragma once
// PERI_CIV_TRIM=N (MiB): a guard, not a cure. When the program occupies more than N MiB, memory that finished pictures left behind goes back to the machine.
// Only between two commands: nothing is being drawn and nothing was for 30 ms. At most once a minute. Unset or 0: no thread, nothing changes.
// It never runs beside a strip: one that arrives meanwhile waits until the memory is back, and the longest such wait is told.
// PERI_CIV_TRIM=N:S for tests: at most once in S seconds instead of 60.
// The machine must need it: with an eighth of its memory (1.5 GiB at least) still free, no strip is made to wait and no picture has to fetch its pages again.
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <malloc.h>
#include <mutex>
#include <thread>
#include <unistd.h>
namespace civtrim {
inline std::atomic<int> busy{0},closing{0},waited{0},entered{0};inline std::atomic<long long> last{0},longest{0};inline std::atomic<bool> on{false};
inline std::mutex gate;inline std::condition_variable open;
inline long long now(){return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();}
// Held while anything is drawn. Either it counts itself in before the guard looks, and the guard stays away, or it sees the guard at work and waits. Both sides write first and read afterwards, in one common order.
struct Scope {
    Scope(){
        busy.fetch_add(1);if(!closing.load()){entered.fetch_add(1);return;}
        busy.fetch_sub(1);const long long t=now();
        {std::unique_lock<std::mutex> hold(gate);open.wait(hold,[]{return !closing.load();});busy.fetch_add(1);entered.fetch_add(1);}      // the guard closes only with the gate in its hand, so nothing slips in between
        const long long w=now()-t;waited.fetch_add(1);for(long long m=longest.load();w>m&&!longest.compare_exchange_weak(m,w););
    }
    ~Scope(){last.store(now());busy.fetch_sub(1);}
    Scope(const Scope&)=delete;Scope& operator=(const Scope&)=delete;
};
inline long held(){long all=0,here=0;if(std::FILE* f=std::fopen("/proc/self/statm","r")){if(std::fscanf(f,"%ld %ld",&all,&here)!=2)here=0;std::fclose(f);}return here/(1048576/sysconf(_SC_PAGESIZE));}      // MiB of this program in memory, files too: what the machine counts
inline bool scarce(){      // true also when the machine does not tell
    std::FILE* f=std::fopen("/proc/meminfo","r");if(!f)return true;
    char line[128];long all=0,free=-1;while(std::fgets(line,sizeof line,f)){if(std::sscanf(line,"MemTotal: %ld",&all)==1)continue;if(std::sscanf(line,"MemAvailable: %ld",&free)==1)break;}
    std::fclose(f);if(free<0||all<=0)return true;const long need=all/8>1572864?all/8:1572864;return free<need;
}
// Own the timer, including on early return from failed admission.
struct Trimmer {
    std::atomic<bool> done{false};
    std::thread worker;
    void stop(){
        done.store(true);
        if(worker.joinable())worker.join();
    }
    ~Trimmer(){stop();}
};
inline Trimmer trimmer;
inline void begin(){
    static const char* q=std::getenv("PERI_CIV_TRIM");char* rest=nullptr;const long most=q?std::strtol(q,&rest,10):0;if(most<=0||on.exchange(true))return;
    const double s=rest&&*rest==':'?std::atof(rest+1):60.;const long long rare=(long long)((s>0?s:60.)*1e6);
    trimmer.worker=std::thread([most,rare]{long long before=0;const long long quiet=30000;int told=0;
        for(;;){std::this_thread::sleep_for(std::chrono::milliseconds(10));if(trimmer.done.load())return;
            if(const int w=waited.load();w!=told){told=w;std::fprintf(stderr,"PERI_CIV_TRIM: %d strips have waited so far, the longest %.0f ms\n",w,longest.load()*1e-3);}
            const long long t=now();if(before&&t-before<rare||busy.load()||t-last.load()<quiet)continue;
            const long full=held();if(full<=most||!scarce())continue;
            {std::lock_guard<std::mutex> hold(gate);closing.store(1);if(busy.load())closing.store(0);}
            if(!closing.load()){open.notify_all();continue;}
            const int in=entered.load();const long long a=now();malloc_trim(0);const long long e=now();const int beside=entered.load()-in;      // strips let in while it worked: must be 0
            {std::lock_guard<std::mutex> hold(gate);closing.store(0);}open.notify_all();before=e;
            std::fprintf(stderr,"PERI_CIV_TRIM: %ld MiB before, %ld after, %.0f ms, strips beside it %d\n",full,held(),(e-a)*1e-3,beside);}
    });}
}
