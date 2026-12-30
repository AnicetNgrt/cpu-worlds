#pragma once
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace peri::sharedviews {
// One direct worker request owns the whole batch. A 16-pixel packet
// can have one writer and any number of readers. No worker waits for
// another job. Missing packets take the unchanged rendering path.
struct alignas(64) Row {
    std::atomic<uint64_t> writing[4],published[4];
    static uint64_t bits(int k,int a,int b){
        return (~uint64_t(0)<<std::max(0,a-k*64))&(~uint64_t(0)>>std::max(0,(k+1)*64-b));
    }
    bool ready(int a,int b)const{
        for(int k=a/64;k<=(b-1)/64;++k){
            uint64_t mask=bits(k,a,b);
            if((published[k].load(std::memory_order_acquire)&mask)!=mask)return false;
        }
        return true;
    }
    void copy(uint8_t* dst,const uint8_t* src,int a,int b){
        for(int k=a/64;k<=(b-1)/64;++k){
            uint64_t mask=bits(k,a,b);
            // A partial overlap can safely leave a hole in the cache.
            if(writing[k].fetch_or(mask,std::memory_order_relaxed)&mask)return;
        }
        std::memcpy(dst,src,48*(b-a));
        for(int k=a/64;k<=(b-1)/64;++k)
            published[k].fetch_or(bits(k,a,b),std::memory_order_release);
    }
};
struct Field {
    Camera camera;
    std::unique_ptr<Row[]> row;
    std::unique_ptr<uint8_t[]> rgb;
    void reserve(const Camera& c){
        if(!rgb||camera.w!=c.w||camera.h!=c.h){
            rgb.reset(new uint8_t[size_t(c.w)*c.h*3]);
            row.reset(new Row[c.h]);
        }
        camera=c;
        for(int y=0;y<c.h;y++)for(int k=0;k<4;k++){
            row[y].writing[k].store(0,std::memory_order_relaxed);
            row[y].published[k].store(0,std::memory_order_relaxed);
        }
    }
    uint8_t* at(int x,int y)const{return rgb.get()+3*(camera.w*y+x);}
};
struct Member {const Camera* address;Field* field;};
inline Field pool[2];
inline Member members[16];
inline int count=0;
inline void begin(const Camera* c,int n){
    static const bool enabled=[](){
        const char* p=std::getenv("PERI_SHARE_VIEWS");
        return p&&p[0]=='1'&&!p[1];
    }();
    count=0;
    if(!enabled||!c||n<2||n>16)return;
    for(int i=0;i<n;i++)members[i]={};
    int used=0;
    for(int i=0;i<n-1&&used<2;i++){
        auto& a=c[i];
        if(members[i].field||a.w<16||a.w>4096||a.h<1||a.h>2304||a.w%16||a.nearBody==-2)continue;
        for(int j=i+1;j<n;j++){
            if(members[j].field||std::memcmp(&a,c+j,sizeof(a)))continue;
            members[i]={c+i,pool+used};
            members[j]={c+j,pool+used};
        }
        if(members[i].field)pool[used++].reserve(a);
    }
    if(used)count=n;
}
struct Band {
    Field* field=nullptr;
    int x0,x1,y0,y1,stride;
    uint8_t* rgb;
    bool complete=false;
    Band(const Camera& c,int left,int right,int first,int last,uint8_t* dst,int pitch){
        if(!count||left%16||right%16||left<0||left>=right||right>c.w||first<0||last>c.h||first>=last)return;
        for(int i=0;i<count;i++)if(members[i].address==&c){field=members[i].field;break;}
        if(!field)return;
        if(std::memcmp(&field->camera,&c,sizeof(c))){field=nullptr;return;}
        x0=left;x1=right;y0=first;y1=last;rgb=dst;stride=3*pitch;
        for(int y=y0;y<y1;y++)if(!field->row[y].ready(x0/16,x1/16))return;
        for(int y=y0;y<y1;y++)std::memcpy(rgb+stride*(y-y0),field->at(x0,y),3*(x1-x0));
        complete=true;
    }
    void publish()const{
        if(!field)return;
        for(int y=y0;y<y1;y++)
            field->row[y].copy(field->at(x0,y),rgb+stride*(y-y0),x0/16,x1/16);
    }
};
}
