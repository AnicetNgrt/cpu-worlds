#pragma once
// share.hpp   one piece, several machines. The owner of a piece takes its rectangles from the front, helpers claim them from the back
// and send finished pixels (RGB, distances where asked). A claim that stays out too long is drawn by the owner itself; whatever arrives
// second for the same rectangle is thrown away, so every rectangle is published exactly once. Off unless PERI_SHARE=1.
// Everything travels on the worker's own encrypted connection, through the gateway.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <mutex>
#include <cstdio>
#include <string>
#include <unistd.h>
#include <vector>

namespace share {
using Time=std::chrono::steady_clock;
constexpr unsigned none=~0u,largest=4u<<20;

// The rectangles of the piece a machine is drawing now.
// A list of the gateway's that comes before the strip's order (kind assign): this machine draws exactly these pieces of its strip, and units anywhere else in the picture for the
// strips of others. Nobody is asked while the strip is drawn. Pieces of the strip that are not in the list count as given away from the start.
// Every rectangle carries its own place and size, so dear areas can be cut small and cheap ones large in the same picture:
// bit 23 set | (h/8-1)<<16 | (w/32-1)<<14 | (y/8)<<6 | x/32, in the whole picture; w 32..128, h 8..32, never across a multiple of 32 rows. The last row of the picture is cut off at 1080.
struct Rect {unsigned x=0,y=0,w=0,h=0;};
constexpr uint32_t coded=0x800000u;
inline bool rect(uint32_t v,Rect& r){
    if((v&0xfffc0000u)!=coded)return false;
    r={(v&63u)*32,(v>>6&255u)*8,((v>>14&3u)+1)*32,((v>>16&3u)+1)*8};
    if(r.x+r.w>1920||r.y>=1080||r.y%32+r.h>32)return false;
    r.h=std::min(r.h,1080-r.y);return true;
}
// PERI_SHARE_HALF=1: finished coded rectangles leave as 4:2:0 (w*h*3/2 bytes: Y, U, V), converted exactly as the owner's encoder would; bit 24 of the word that names the rectangle says so.
// Every worker takes both forms, whatever its switch says. Unset: RGB, as ever.
constexpr uint32_t halved=0x1000000u;
inline bool half(){static const bool on=[]{const char* v=std::getenv("PERI_SHARE_HALF");return v&&v[0]=='1'&&!v[1];}();return on;}
// PERI_SHARE_RACE=1: with an assignment, finished copies of the owner's own rectangles are taken from outside as well, the first result counts. Unset: they are ignored.
inline bool race(){static const bool on=[]{const char* v=std::getenv("PERI_SHARE_RACE");return v&&v[0]=='1'&&!v[1];}();return on;}
struct Assignment {uint32_t patience=0,batch=0;std::vector<uint32_t> own,away,units;};
class Board {
    enum State:uint8_t {open,mine,away,landing,ready,both};   // both: away, and the owner draws it again on the side
    struct Item {State state=open;Time::time_point since{};uint32_t bytes=0,usec=0;bool first=false;};   // first: drawn on the side, but for the first time
    std::mutex gate;
    std::condition_variable news;
    std::vector<Item> items;
    std::vector<unsigned> turn;                               // k-th rectangle to hand out; front from the start, helpers from the end
    std::function<void(unsigned,const uint8_t*,bool)> put;
    uint32_t number=0;
    unsigned front=0,back=0,left=0,landings=0;
    double mean=0;unsigned timed=0;
    bool live=false,cold=false,asked=false;
    bool racing=false;                                        // an assignment is active: a copy from outside counts for the owner's own rectangles too, the first result is taken
    uint32_t fixed=0;                                         // ms an absent rectangle is waited for, given with the assignment; 0 = by the mean, as ever
    Time::time_point started{};
    // PERI_SHARE_COLD=1: the owner lets go of its dearest rectangles first and keeps none back.
    static bool coldStart(){static const bool on=[]{const char* v=std::getenv("PERI_SHARE_COLD");return v&&v[0]=='1'&&!v[1];}();return on;}
    void finish(unsigned j){items[j].state=ready;if(!--left)news.notify_all();}
public:
    std::atomic<unsigned> outside{0};                         // own rectangles that came from outside before they were begun
    struct Tally {unsigned helped=0,redrawn=0,late=0,saved=0;} tally;   // saved: landed although the owner was drawing it again
    // bytes[j] = exact size of the pixels of rectangle j. put copies them into the piece and publishes the rows; it runs on a helper's thread.
    void begin(uint32_t id,const std::vector<uint32_t>& bytes,const std::vector<unsigned>& order,std::function<void(unsigned,const uint8_t*,bool)> f,const Assignment* given=nullptr){
        std::lock_guard l(gate);
        items.assign(bytes.size(),{});for(size_t j=0;j<bytes.size();++j)items[j].bytes=bytes[j];
        put=std::move(f);turn=order;number=id;front=0;back=left=unsigned(bytes.size());mean=0;timed=0;tally={};live=true;started=Time::now();asked=false;cold=coldStart();fixed=0;racing=given&&race();outside=0;
        if(given){
            cold=false;fixed=std::max(1u,given->patience);turn.clear();
            for(auto& i:items){i.state=away;i.since=started;}
            for(auto j:given->own)if(j<items.size()&&items[j].state==away){items[j].state=open;turn.push_back(j);}      // own: numbers on this board by now
            back=unsigned(turn.size());
        }
        news.notify_all();
    }
    // The owner's threads: next rectangle to draw, or none when the piece is whole.
    // again (only with first()): the rectangle is still out. Draw it beside the piece, ask still() between rows, hand it over with settle().
    // wait=false: `later` instead of waiting while every rectangle is drawn or away.
    static constexpr unsigned later=none-1;
    // beside (with an assignment): own rectangles are drawn on the side as well, so that a copy from outside can still win.
    void offerRows(){
        std::lock_guard l(gate);
        news.notify_all();
    }
    unsigned next(bool* again=nullptr,bool wait=true,bool beside=false,
                  const std::atomic<bool>* extra=nullptr){
        if(again)*again=false;
        std::unique_lock l(gate);
        for(;;){
            if(!left)return none;
            // Cold start: the first moments go to the cheap end, so that the dear rectangles are still there when the gateway asks. Nobody asks: the dear ones first, as ever.
            if(cold&&front<back&&(asked||Time::now()-started<std::chrono::milliseconds(12))){auto j=turn[--back];items[j].state=mine;items[j].since=Time::now();return j;}
            while(racing&&front<back&&items[turn[front]].state!=open)++front;      // came from outside before its turn
            if(front<back){auto j=turn[front++];const bool side=racing&&beside&&again;items[j].state=side?both:mine;items[j].first=side;if(side)*again=true;items[j].since=Time::now();return j;}
            // Nothing unclaimed: take back the longest absent rectangle once it is clearly late.
            const auto now=Time::now();
            const auto patience=std::chrono::microseconds(fixed?int64_t(fixed)*1000:int64_t(std::clamp(2*mean,2000.,60000.)));
            unsigned old=none;
            for(unsigned j=0;j<items.size();++j)if(items[j].state==away&&(old==none||items[j].since<items[old].since))old=j;
            if(old!=none&&now-items[old].since>=patience){items[old].state=again?both:mine;if(again)*again=true;items[old].since=now;++tally.redrawn;return old;}
            if(!wait||(extra&&extra->load(std::memory_order_acquire)))return later;
            if(old!=none)news.wait_until(l,items[old].since+patience);
            else news.wait(l);
        }
    }
    void drawn(unsigned j,uint32_t usec){std::lock_guard l(gate);mean+=(usec-mean)/++timed;items[j].usec=std::max(1u,usec);finish(j);}
    bool whole(){std::lock_guard l(gate);return !left;}
    // Taken from outside: the gateway has it, nobody here needs to draw it any more.
    bool delivered(unsigned j){std::lock_guard l(gate);return items[j].state==ready&&!items[j].usec;}
    // No rectangle can land any more (the connection's next message is an order): from now on the ordinary, short patience.
    void hurry(){std::lock_guard l(gate);if(fixed){fixed=0;news.notify_all();}}
    // Is the rectangle drawn on the side still missing? False: its helper was faster, or it is landing now.
    bool still(unsigned j){std::lock_guard l(gate);return items[j].state==both;}
    // The owner's own copy is ready. The first of the two is published, exactly once.
    // Returns whether this was the owner's first drawing of its own rectangle, and it was taken.
    bool settle(unsigned j,const uint8_t* data,uint32_t usec){
        bool first=false;
        {std::lock_guard l(gate);if(items[j].first)mean+=(usec-mean)/++timed;if(items[j].state!=both)return false;first=items[j].first;items[j].state=landing;++landings;}
        put(j,data,false);
        std::lock_guard l(gate);items[j].usec=std::max(1u,usec);finish(j);if(!--landings)news.notify_all();
        return first;
    }
    // Thread time per rectangle of the finished piece, us; 0 = a helper drew it (the gateway has that time already). After end().
    std::vector<uint32_t> times(){std::lock_guard l(gate);std::vector<uint32_t> v;for(const auto& i:items)v.push_back(i.usec);return v;}
    // No rectangle is handed out any more and no copy is running when this returns.
    void end(){
        std::unique_lock l(gate);live=false;news.notify_all();
        news.wait(l,[&]{return !landings;});put=nullptr;
    }
    // Through the gateway: as many as wanted, but the owner keeps one rectangle per thread for itself. Never waits.
    void spare(uint32_t id,unsigned want,unsigned keep,std::vector<uint32_t>& out){
        out.clear();std::lock_guard l(gate);if(!live||number!=id)return;const auto now=Time::now();
        if(cold){asked=true;while(want--&&back>front){auto j=turn[front++];items[j].state=away;items[j].since=now;out.push_back(j);}return;}
        while(want--&&back>front+keep){auto j=turn[--back];if(items[j].state!=open)continue;items[j].state=away;items[j].since=now;out.push_back(j);}
    }
    double usual(){std::lock_guard l(gate);return mean;}
    bool land(uint32_t id,unsigned j,const uint8_t* data,uint32_t bytes,bool half=false){
        {std::lock_guard l(gate);
         if(!live||number!=id||j>=items.size()||bytes!=(half?items[j].bytes/2:items[j].bytes))return false;
         if(racing&&items[j].state==open)++outside;
         else if(items[j].state!=away&&items[j].state!=both){++tally.late;return true;}
         if(items[j].state==both)++tally.saved;
         items[j].state=landing;++landings;}
        put(j,data,half);
        std::lock_guard l(gate);++tally.helped;finish(j);if(!--landings)news.notify_all();
        return true;
    }
    // Not waited for any longer: it keeps the pixels of the picture before, which show() puts in place. False: it is here, landing, or a thread writes it straight into the strip.
    bool wanted(unsigned j){std::lock_guard l(gate);return live&&j<items.size()&&(items[j].state==away||items[j].state==both||(racing&&items[j].state==open));}
    bool missing(unsigned j){std::lock_guard l(gate);return live&&j<items.size()&&items[j].state!=ready&&items[j].state!=landing;}
    template<class Show> bool carry(uint32_t id,unsigned j,const Show& show){
        {std::lock_guard l(gate);if(!live||number!=id||j>=items.size()||!(items[j].state==away||items[j].state==both||(racing&&items[j].state==open)))return false;if(items[j].state==open)++outside;items[j].state=landing;++landings;}
        show(j);
        std::lock_guard l(gate);items[j].usec=0xffffffffu;finish(j);if(!--landings)news.notify_all();
        return true;
    }
    // A helper that leaves gives its rectangles back at once.
    void abandon(uint32_t id,const std::vector<uint32_t>& held){
        std::lock_guard l(gate);if(!live||number!=id)return;
        for(auto j:held)if(j<items.size()&&items[j].state==away)items[j].since={};
        news.notify_all();
    }
};
inline Board board;


// ---- the same through the gateway: control messages on the worker's own connection (Cmd with cams 0, quality = word, grain = kind | ticket << 8)
// PERI_SHARE_TEAM=1: a piece is drawn by all threads together, eight rows each
inline bool team(){static const bool on=[]{const char* v=std::getenv("PERI_SHARE_TEAM");return v&&v[0]=='1'&&!v[1];}();return on;}
constexpr uint32_t word=0x31485350u;
enum Kind:uint32_t {want=1,landed=2,back=3,assign=4,cut=6};
constexpr uint32_t stale=0xffffffffu;                   // in the list of times: this rectangle kept the pixels of the picture before
// cut (PERI_SHARE_CUT=1): {1 = the strip's own ones too, number of the strip's order before, most pixels of own ones, count, rectangles}: do not wait for these.
//  // assign (before the strip's order, with its number): {patience ms, count, own, count, away, batch for the foreign ones, count, foreign}, all as coded rectangles; want: {count}; landed: {rectangle, pixels}; back: {rectangles that will not come}
constexpr uint32_t part=0x40000000u;                    // third word of a reply: part | ticket (owner: list of rectangles) or part | rectangle (helper: pixels)
// Which program and settings draw here: only machines that agree in this may finish each other's pieces.
struct Print {uint64_t a=0,b=0;};
inline Print fingerprint(){
    static const Print mark=[]{
        uint64_t a=1469598103934665603ull,b=0x9e3779b97f4a7c15ull;
        const auto mix=[&](const unsigned char* p,size_t n){
            for(;n>=8;p+=8,n-=8){uint64_t v;std::memcpy(&v,p,8);a=(a^v)*1099511628211ull;a^=a>>29;b=(b+v)*0xff51afd7ed558ccdull;b^=b>>32;}
            for(;n;++p,--n){a=(a^*p)*1099511628211ull;b=(b+*p)*0xff51afd7ed558ccdull;b^=b>>32;}
        };
        std::vector<unsigned char> block(1u<<20);
        if(FILE* f=std::fopen("/proc/self/exe","rb")){for(size_t n;(n=std::fread(block.data(),1,block.size(),f))>0;)mix(block.data(),n);std::fclose(f);}
        std::vector<std::string> set;                    // settings, without paths and without the names that only concern this sharing
        for(char** e=environ;e&&*e;++e){const std::string s=*e;if(s.rfind("PERI_",0)==0&&s.rfind("PERI_SHARE_TELL",0)!=0&&s.find('/')==std::string::npos)set.push_back(s);}
        std::sort(set.begin(),set.end());for(const auto& s:set)mix(reinterpret_cast<const unsigned char*>(s.c_str()),s.size()+1);
        return Print{a,b};
    }();
    return mark;
}
constexpr uint32_t clock=0xfffffeu;                     // part | clock: {x, y, w, h (16 bit each), us} for every rectangle of the piece, on PERI_SHARE_TELL_TILES=1
inline bool tiles(){static const bool on=[]{const char* v=std::getenv("PERI_SHARE_TELL_TILES");return v&&v[0]=='1'&&!v[1];}();return on;}
constexpr uint32_t who=0xffffffu;                       // part | who: the fingerprint, once after the greeting
// PERI_SHARE_FIRST=1: a helper's rectangle counts even while the owner draws it again; the first one ready wins.
inline bool first(){static const bool on=[]{const char* v=std::getenv("PERI_SHARE_FIRST");return v&&v[0]=='1'&&!v[1];}();return on;}
inline bool enabled(){static const bool on=[]{const char* v=std::getenv("PERI_SHARE");return v&&v[0]=='1'&&!v[1];}();return on;}
}
