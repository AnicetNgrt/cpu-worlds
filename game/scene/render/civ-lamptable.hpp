#pragma once
// PERI_CIV_LAMPTABLE: how far each fixed lamp sees past the fixed things of its place, made beforehand by lampmake.cpp, read only. See put-lamptable.py.
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
namespace peri::civ {
struct LampTable {
    struct Lamp {float at[3],size,reach;};using Open=std::function<bool(const double[3],const double[3])>;
    struct Head {char word[8];int32_t side,count;char rest[48];};static_assert(sizeof(Head)==64);
    struct Key {uint32_t b[3];bool operator==(const Key& q)const{return !std::memcmp(b,q.b,12);}};struct Hash {size_t operator()(const Key& k)const{uint32_t h=(k.b[0]*2654435761u)^(k.b[1]*2246822519u)^(k.b[2]*3266489917u);return h^h>>15;}};
    int N=0,count=0;size_t bytes=0;const void* file=nullptr;const Lamp* lamp=nullptr;const uint16_t* data=nullptr;std::unordered_map<Key,int,Hash> where;
    LampTable()=default;LampTable(const LampTable&)=delete;LampTable& operator=(const LampTable&)=delete;~LampTable(){if(file)::munmap(const_cast<void*>(file),bytes);}
    struct Say {int on=std::getenv("PERI_CIV_LAMPTABLESAY")?std::max(1,std::atoi(std::getenv("PERI_CIV_LAMPTABLESAY"))):0;std::atomic<long long> asked{0},known{0},moved{0};~Say(){if(on)std::fprintf(stderr,"LAMPTABLE: %lld asked, %.2f %% known, %lld of them shut by people, vehicles and other forms\n",asked.load(),known.load()*100./double(asked.load()?asked.load():1),moved.load());}};static Say& say(){static Say s;return s;}
    // 16 bits: 3900 steps an octave from 1 cm on, 65535: nothing in the way as far as the lamp reaches. free is rounded down, shut up.
    static const float* metres(){static const std::vector<float> t=[]{std::vector<float> q(65536);for(int i=0;i<65535;++i)q[size_t(i)]=float(.01*std::exp2(i/3900.));q[65535]=1e9f;return q;}();return t.data();}
    static uint16_t code(float m,bool up){if(m>1e8f)return 65535;const double e=std::log2(std::max(.01,double(m))/.01)*3900;return uint16_t(std::min(65534.,std::max(0.,up?std::ceil(e):std::floor(e))));}
    static int cell(const double (&d)[3],int N){int a=0;for(int j=1;j<3;++j)if(std::fabs(d[j])>std::fabs(d[a]))a=j;const double k=1/std::fabs(d[a]);const auto at=[&](double t){const int i=int((t*k+1)*.5*N);return i<0?0:i>=N?N-1:i;};return ((a*2+(d[a]<0))*N+at(d[(a+2)%3]))*N+at(d[(a+1)%3]);}
    static void way(int f,double i,double j,int N,double (&q)[3]){const int a=f/2;q[a]=f&1?-1:1;q[(a+1)%3]=(i+.5)*2/N-1;q[(a+2)%3]=(j+.5)*2/N-1;const double s=1/std::sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]);for(double& e:q)e*=s;}
    template<class P>const uint16_t* of(const P& at)const{const float f[3]={float(at.x),float(at.y),float(at.z)};Key k;std::memcpy(k.b,f,12);const auto i=where.find(k);return i==where.end()?nullptr:data+size_t(i->second)*size_t(24)*size_t(N)*size_t(N);}
    // Rays always go TOWARDS the lamp, as the real ones do: housings are open from one side only.
    static bool shutAt(const Lamp& l,const double (&d)[3],double at,double gap,const Open& open){const double a[3]={l.at[0]+d[0]*at,l.at[1]+d[1]*at,l.at[2]+d[2]*at},b[3]={l.at[0]+d[0]*gap,l.at[1]+d[1]*gap,l.at[2]+d[2]*gap};return !open(a,b);}
    static void fill(const Lamp& l,int N,uint16_t* to,const Open& open){
        const size_t all=size_t(6)*size_t(N)*size_t(N);std::vector<float> A(all),D(all);const double gap=std::max(.03,double(l.size)),top=std::max(double(l.reach),gap*2);
        for(size_t k=0;k<all;++k){double d[3];way(int(k/size_t(N*N)),int(k%size_t(N)),int(k/size_t(N)%size_t(N)),N,d);if(!shutAt(l,d,top,gap,open)){A[k]=D[k]=1e9f;continue;}double lo=gap,hi=top;for(int s=0;s<11;++s){const double mid=std::sqrt(lo*hi);(shutAt(l,d,mid,gap,open)?hi:lo)=mid;}A[k]=float(lo);D[k]=float(hi);}
        // Within the lamp's own ball of an edge: free only before the nearer side, shut only behind the farther one; between them the ray is asked.
        std::vector<float> F_=A,S=D;
        for(int f=0;f<6;++f)for(int j=0;j<N;++j)for(int i=0;i<N;++i){const int me=(f*N+j)*N+i;for(int s=0;s<2;++s){double q[3];way(f,i+(s==0),j+(s==1),N,q);const int other=cell(q,N);const float a=std::min(A[size_t(me)],A[size_t(other)]),b=std::max(D[size_t(me)],D[size_t(other)]);if(b<a*1.25f)continue;
            const int r=std::min(N/2,int(std::ceil(std::max(.025,double(l.size))/a*N*.5)));      /* the whole lamp, not a point: a small bar right in front of a lamp hides a part of it over a wide angle */const auto mark=[&](size_t k){F_[k]=std::min(F_[k],a);S[k]=std::max(S[k],b);};for(int y=-r;y<=r;++y)for(int x=-r;x<=r;++x)if(x*x+y*y<=r*r+1){way(f,i+x,j+y,N,q);mark(size_t(cell(q,N)));}mark(size_t(other));}}
        // The lamp's own globe, just where the ray ends: its middle ray touches it, the others of the ball of 2.5 cm end beside it. There the ray is asked.
        for(size_t k=0;k<all;++k)if(double(D[k])<1.02*std::sqrt(gap*gap+.025*.025))S[k]=1e9f;
        for(size_t k=0;k<all;++k){to[k]=code(F_[k],false);to[all+k]=code(S[k],true);to[2*all+k]=code(A[k],false);to[3*all+k]=code(D[k],true);}
    }
    static bool make(const std::string& path,const std::vector<Lamp>& list,int N,const Open& open){
        N=std::min(256,std::max(8,N));const size_t each=size_t(24)*size_t(N)*size_t(N);std::vector<uint16_t> data(each*list.size());std::atomic<size_t> next{0};std::vector<std::thread> t;const unsigned many=std::max(1u,std::thread::hardware_concurrency());
        for(unsigned k=0;k<many;++k)t.emplace_back([&]{for(size_t i;(i=next++)<list.size();)fill(list[i],N,data.data()+i*each,open);});for(auto& e:t)e.join();
        Head h{};std::memcpy(h.word,"LAMPTAB1",8);h.side=N;h.count=int32_t(list.size());std::FILE* f=std::fopen(path.c_str(),"wb");if(!f){std::fprintf(stderr,"LAMPTABLE: cannot write %s\n",path.c_str());return false;}
        bool good=std::fwrite(&h,sizeof h,1,f)==1&&std::fwrite(list.data(),sizeof(Lamp),list.size(),f)==list.size()&&std::fwrite(data.data(),2,data.size(),f)==data.size();good=std::fclose(f)==0&&good;std::fprintf(stderr,"LAMPTABLE %s %s: %zu lamps, side %d, %.1f MB\n",good?"made":"FAILED",path.c_str(),list.size(),N,double(sizeof h+list.size()*sizeof(Lamp)+data.size()*2)/1e6);return good;
    }
    // Mapped, not copied: all programs on a machine share one copy. 1,000 of its answers are asked again first: a file of another build of the place is refused.
    static std::shared_ptr<const LampTable> load(const char* path,const Open& open,std::string& why){
        const int f=::open(path,O_RDONLY);if(f<0){why=std::string("cannot read ")+path;return nullptr;}struct stat s{};if(::fstat(f,&s)||size_t(s.st_size)<sizeof(Head)){::close(f);why="file too short";return nullptr;}
        auto t=std::make_shared<LampTable>();t->bytes=size_t(s.st_size);void* m=::mmap(nullptr,t->bytes,PROT_READ,MAP_SHARED|MAP_POPULATE,f,0);::close(f);if(m==MAP_FAILED){t->bytes=0;why="cannot map the file";return nullptr;}t->file=m;const Head& h=*static_cast<const Head*>(m);
        if(std::memcmp(h.word,"LAMPTAB1",8)||h.side<8||h.side>256||h.count<1||t->bytes!=sizeof(Head)+size_t(h.count)*(sizeof(Lamp)+size_t(48)*size_t(h.side)*size_t(h.side))){why="not a lamp table of this version";return nullptr;}
        t->N=h.side;t->count=h.count;t->lamp=reinterpret_cast<const Lamp*>(static_cast<const char*>(m)+sizeof(Head));t->data=reinterpret_cast<const uint16_t*>(t->lamp+t->count);for(int i=0;i<t->count;++i){Key k;std::memcpy(k.b,t->lamp[i].at,12);t->where[k]=i;}
        const size_t all=size_t(6)*size_t(t->N)*size_t(t->N);uint64_t r=0x9e3779b97f4a7c15ull;const auto roll=[&](size_t n){r^=r<<13;r^=r>>7;r^=r<<17;return size_t(r>>11)%n;};int wrong=0,shut=0;constexpr int most=1000;
        for(int q=0;q<most;++q){const Lamp& l=t->lamp[roll(size_t(t->count))];const size_t k=roll(all);const uint16_t* e=t->of(P3{l.at[0],l.at[1],l.at[2]});double d[3];way(int(k/size_t(t->N*t->N)),int(k%size_t(t->N)),int(k/size_t(t->N)%size_t(t->N)),t->N,d);const double gap=std::max(.03,double(l.size)),top=std::max(double(l.reach),gap*2);
            const float a=metres()[e[2*all+k]],b=metres()[e[3*all+k]];const bool bad=a>1e8f?shutAt(l,d,top,gap,open):shutAt(l,d,std::max(gap,double(a)*.999),gap,open)||!shutAt(l,d,double(b),gap,open);wrong+=bad;shut+=a<1e8f;}
        if(!shut){why="nothing stands in the way of any lamp: the file was made wrongly";return nullptr;}
        if(wrong*50>most){why="made for another build of this place ("+std::to_string(wrong)+" of "+std::to_string(most)+" answers differ)";return nullptr;}if(wrong)std::fprintf(stderr,"LAMPTABLE: %d of %d answers asked again differ\n",wrong,most);return t;
    }
    struct P3 {float x,y,z;};
};
}
