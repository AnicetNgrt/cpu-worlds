#pragma once
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <queue>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include <nmmintrin.h>
#include <unistd.h>
// The saved state of a city program: everything its next step depends on, as the bytes it has in memory, so the program goes on
// exactly as if it had never stopped. What follows from the plan of the city is worked out again at every start.
// A struct names its parts once, `template<class Book> void keep(Book& b){b(this,that);}`, for writing and for reading.
namespace peri::restart {
struct Title {
    uint32_t magic,program,place,seed,warm,network,sequence,length;
};
struct Book {
    std::FILE* file;
    bool writing;
    uint32_t sum=~0u;
    void bytes(void* data,size_t n){
        if(n&&(writing?std::fwrite(data,1,n,file):std::fread(data,1,n,file))!=n)throw std::runtime_error("The saved state breaks off");
        auto* p=static_cast<const unsigned char*>(data);
        for(;n>=8;n-=8,p+=8){uint64_t v;std::memcpy(&v,p,8);sum=uint32_t(_mm_crc32_u64(sum,v));}
        for(;n;--n)sum=_mm_crc32_u8(sum,*p++);
    }
    template<class... T> void operator()(T&... parts){(one(parts),...);}
private:
    template<class T> void one(T& v){
        if constexpr(requires{v.keep(*this);})v.keep(*this);
        else{static_assert(std::is_trivially_copyable_v<T>);bytes(&v,sizeof v);}
    }
    size_t count(size_t n){
        uint64_t k=n;bytes(&k,sizeof k);
        if(k>(1u<<26))throw std::runtime_error("The saved state is damaged");
        return k;
    }
    template<class T> void one(std::vector<T>& v){
        v.resize(count(v.size()));
        if constexpr(std::is_trivially_copyable_v<T>)bytes(v.data(),v.size()*sizeof(T));
        else for(auto& q:v)one(q);
    }
    template<class T> void one(std::deque<T>& v){
        v.resize(count(v.size()));
        for(auto& q:v)one(q);
    }
    template<class K,class T> void one(std::map<K,T>& v){
        size_t n=count(v.size());
        if(writing){for(auto& [key,q]:v){K k=key;one(k);one(q);}return;}
        v.clear();
        while(n--){K k;T q;one(k);one(q);v.emplace_hint(v.end(),k,q);}
    }
    // As the heap lies in memory: events of the same moment leave it in the same order again
    template<class T,class C,class L> void one(std::priority_queue<T,C,L>& v){
        struct Open:std::priority_queue<T,C,L>{static C& of(std::priority_queue<T,C,L>& q){return q.*&Open::c;}};
        one(Open::of(v));
    }
};
// The number of the state in PATH, 0 without one
template<class State> uint32_t load(const std::string& path,Title want,State& state){
    if(path.empty())return 0;
    std::FILE* f=std::fopen(path.c_str(),"rb");
    if(!f){if(errno==ENOENT)return 0;throw std::runtime_error("The saved state cannot be opened");}
    Title t{};
    Book b{f,false};
    b(t);want.sequence=t.sequence;want.length=sizeof(State);
    if(!t.sequence||std::memcmp(&t,&want,sizeof t))throw std::runtime_error("The saved state is from another program or city");
    b(state);
    const uint32_t sum=b.sum;uint32_t kept=0;
    if(std::fread(&kept,sizeof kept,1,f)!=1||kept!=sum||std::fgetc(f)!=EOF)throw std::runtime_error("The saved state is damaged");
    std::fclose(f);
    return t.sequence;
}
template<class State> void save(const std::string& path,Title title,State& state){
    if(path.empty())return;
    const std::string next=path+".next";
    std::FILE* f=std::fopen(next.c_str(),"wb");
    if(!f)throw std::runtime_error("No place for the saved state");
    title.length=sizeof(State);
    Book b{f,true};
    b(title,state);
    if(std::fwrite(&b.sum,sizeof b.sum,1,f)!=1||std::fflush(f)||::fsync(::fileno(f))||std::fclose(f)||std::rename(next.c_str(),path.c_str()))
        throw std::runtime_error("The state could not be saved");
}
}
