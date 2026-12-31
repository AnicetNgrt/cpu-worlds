// The walls of a town in the short form that server/near.node keeps in memory: what is alike is told once, a body then takes 56 bytes and not 192.
//   near NEAR_NODE LONG SHORT      LONG: CIVNEAR1, as `seat` writes it. SHORT: CIVNEAR2
// near.node itself makes the short form and reads it, so the rule for what is alike stands in one place. This file only knows the order of its lists.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <vector>
struct Bytes {const char *first,*last,*end;uint64_t many(size_t one)const{return uint64_t(last-first)/one;}};      // any std::vector
struct Part {Bytes item,twin,shift,node,order;uint64_t rest;};
struct Slim {std::vector<Part> part;Bytes alike,odd,copy;double frame[12],size;};
static_assert(sizeof(Part)==128&&sizeof(Slim)==200);
alignas(64) static char pack[4096],slim[4096];      // never taken down: the program ends
int main(int n,char** a){
    if(n!=4)return std::fprintf(stderr,"near NEAR_NODE LONG SHORT\n"),2;
    void* node=dlopen(a[1],RTLD_LAZY);if(!node)return std::fprintf(stderr,"%s\n",dlerror()),1;
    const auto load=reinterpret_cast<void*(*)(void*,const char*)>(dlsym(node,"_ZN3civ4near4loadEPKc"));
    const auto shorten=reinterpret_cast<void*(*)(void*,const void*)>(dlsym(node,"_ZN3civ4near4slimERKNS0_4PackE"));
    if(!load||!shorten)return std::fprintf(stderr,"%s\n",dlerror()),1;
    load(pack,a[2]);shorten(slim,pack);const Slim& s=*reinterpret_cast<const Slim*>(slim);const char* frame=pack+32;      // the frame stays with the long form
    std::FILE* f=std::fopen(a[3],"wb");if(!f)return std::perror(a[3]),1;
    const auto put=[&](const void* p,size_t one,uint64_t many){if(many&&std::fwrite(p,one,many,f)!=many){std::perror(a[3]);std::exit(1);}};
    const auto list=[&](const Bytes& b,size_t one){put(b.first,one,b.many(one));};
    const uint32_t head[4]={56,60,32,uint32_t(s.part.size())};const uint64_t many[3]={s.alike.many(32),s.odd.many(192),s.copy.many(144)};
    put("CIVNEAR2",8,1);put(head,16,1);put(frame,96,1);put(many,24,1);list(s.alike,32);list(s.odd,192);list(s.copy,144);
    for(const Part& p:s.part){
        const uint64_t c[4]={p.item.many(56),p.twin.many(60),p.node.many(32),p.order.many(4)};
        put(c,32,1);list(p.item,56);list(p.twin,60);list(p.shift,2);list(p.node,32);list(p.order,4);}
    return std::fclose(f)?1:0;
}
