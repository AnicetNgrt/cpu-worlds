// Stored values in the air of a town: made once, read without rays. Users: sky light for plants (`sky`), soft light of the lava (13 directions).
// Owner: plants agent a2fbc4b28f64448a3. Standard library, and mmap for map().
//   make:  AirTable t(channels, bits 8|16, step across, step up);  t.want(p) for every place that will ask;  t.fill(threads, reach, value);  t.save(file, id)
//   use:   AirTable t; if(!t.load(file, id)) ...;  float v[16]; if(t.read(p, first, count, v)) ... else the caller's own way
// Places are metres of the town, y up. Steps are one per town. Every point also keeps how far the air is free in six directions, up to 32 steps.
// Reading blends the 8 points around. A point counts only if the place asked for lies on its side of the walls it sees: the plane through the free distances
// (d.x/free.x + d.y/free.y + d.z/free.z < 1), so slanted walls hold as well as straight ones. The weight fades out softly before the wall. Points inside a body never count.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
namespace peri::civ {
class AirTable {
public:
    static constexpr int A=8,B=4,points=(A+1)*(B+1)*(A+1),most=16;   // cells of a block across and up; its border points are kept twice, so one look-up is enough
    struct Reach {double free;bool back;};                          // metres to the first surface, or more than asked; back = that surface was met from inside
    using See=std::function<Reach(const double from[3],const double way[3],double far)>;
    using Value=std::function<void(const double at[3],float* out)>;  // all channels, 0 to 1. Called from several threads
    AirTable()=default;
    AirTable(int channels,int bits,double across,double up):n(std::clamp(channels,1,most)),wide(bits==16?2:1),sx(across),sy(up){}
    int channels()const{return n;}
    size_t blocks()const{return keys.size();}
    size_t bytes()const{return many()+keys.size()*8+slot.size()*4;}
    // Marks the cell round p, and its neighbours within `around` metres, `high` metres up and down (not given: as far as around).
    void want(const double p[3],double around=0,double high=-1){
        if(high<0)high=around;
        for(int z=lot(p[2]-around,sx*A);z<=lot(p[2]+around,sx*A);z++)for(int y=lot(p[1]-high,sy*B);y<=lot(p[1]+high,sy*B);y++)for(int x=lot(p[0]-around,sx*A);x<=lot(p[0]+around,sx*A);x++)asked.insert(key(x,y,z));
    }
    void fill(int threads,const See& see,const Value& value){
        keys.assign(asked.begin(),asked.end());std::sort(keys.begin(),keys.end());asked.clear();
        std::unordered_map<uint64_t,uint32_t> at;std::vector<std::array<int,3>> all;std::vector<uint32_t> of(keys.size()*points);      // border points are worked out once
        for(size_t b=0;b<keys.size();b++){int c[3];open(keys[b],c);for(int i=0;i<points;i++){int q[3];local(i,q);const std::array<int,3> g{c[0]*A+q[0],c[1]*B+q[1],c[2]*A+q[2]};const auto k=at.emplace(key(g[0],g[1],g[2]),uint32_t(all.size()));if(k.second)all.push_back(g);of[b*points+i]=k.first->second;}}
        const int size=head6+n*wide;std::vector<uint8_t> one(all.size()*size,0);std::atomic<size_t> next{0};std::vector<std::thread> pool;
        for(int j=0;j<std::max(1,threads);j++)pool.emplace_back([&]{for(size_t from;(from=next.fetch_add(64))<all.size();)for(size_t k=from;k<std::min(all.size(),from+64);k++){
            const double p[3]={all[k][0]*sx,all[k][1]*sy,all[k][2]*sx};uint8_t* to=&one[k*size];int back=0;uint16_t dist[6];
            for(int d=0;d<6;d++){double way[3]={0,0,0};way[d/2]=d&1?1:-1;const double far=span*(d/2==1?sy:sx);const Reach r=see(p,way,far);back+=r.back&&r.free<far;dist[d]=r.free>=far?65535:uint16_t(std::clamp(std::floor(65535*r.free/far),1.,65534.));}
            if(back>=3)continue;                 // inside a body
            std::memcpy(to,dist,12);
            float v[most]={};value(p,v);for(int c=0;c<n;c++){const float q=std::clamp(v[c],0.f,1.f);if(wide==2){const uint16_t w=uint16_t(std::lround(q*65535));std::memcpy(to+head6+2*c,&w,2);}else to[head6+c]=uint8_t(std::lround(q*255));}}});
        for(auto& t:pool)t.join();
        data.resize(of.size()*size);for(size_t i=0;i<of.size();i++)std::memcpy(&data[i*size],&one[size_t(of[i])*size],size);index();
    }
    // False: nothing stored here, or no point on this side of the walls. out is then untouched. No lock, no ray, same answer for everybody.
    bool read(const double p[3],int first,int count,float* out)const{
        if(slot.empty()||first<0||count<1||first+count>n)return false;
        const double g[3]={p[0]/sx,p[1]/sy,p[2]/sx};int c[3],q[3];double f[3];if(!(std::abs(g[0])<4e6&&std::abs(g[1])<4e6&&std::abs(g[2])<4e6))return false;
        for(int k=0;k<3;k++){const int size=k==1?B:A;const int cell=int(std::floor(g[k]));f[k]=g[k]-cell;c[k]=down(cell,size);q[k]=cell-c[k]*size;}
        const int64_t b=find(key(c[0],c[1],c[2]));if(b<0)return false;
        const int size=head6+n*wide;double sum[most]={},all=0,w[8],box[8],pass=0;uint16_t r[8][6];const uint8_t* from[8];int seen[8];
        for(int k=0;k<8;k++){
            const int o[3]={k&1,k>>1&1,k>>2&1};from[k]=held()+(size_t(b)*points+at(q[0]+o[0],q[1]+o[1],q[2]+o[2]))*size;std::memcpy(r[k],from[k],12);w[k]=box[k]=0;seen[k]=0;
            if(!r[k][0])continue;                                     // inside a body
            double part=1,lean=0,near=1e9,straight=1;
            for(int e=0;e<3;e++){
                const double u=o[e]?1-f[e]:f[e],step=e==1?sy:sx,d=u*step;part*=1-u;const uint16_t s=r[k][2*e+(o[e]?0:1)];if(s==65535)continue;
                const double free=std::max(.001,span*step*(s+.5)/65535);seen[k]++;lean+=d/free;near=std::min(near,free);straight*=std::clamp((free+slack-d)/soft(step),0.,1.);
            }
            w[k]=part*(near>1e8?1:std::clamp(((1-lean)*near+slack)/soft(std::min(sx,sy)),0.,1.));box[k]=part*straight;pass+=w[k];
        }
        if(pass<=1e-9)std::copy(box,box+8,w);                         // no point passes the plane test, as in the corner of a room: walls taken as straight
        // Points that no free edge of the cell joins stand on two sides of a wall. A point outside the corner of a room looks past it and sees no wall: those that see walls are right.
        int group[8];for(int k=0;k<8;k++)group[k]=k;
        for(int turn=0;turn<3;turn++)for(int e=0;e<3;e++)for(int k=0;k<8;k++)if(!(k>>e&1)){const int m=k|1<<e;if(r[k][0]&&r[m][0]&&r[k][2*e+1]>65535/span&&r[m][2*e]>65535/span){const int g=std::min(group[k],group[m]);group[k]=group[m]=g;}}
        int best=-1,sight=-1;bool two=false;for(int k=0;k<8;k++)if(w[k]>1e-12){if(best>=0&&group[k]!=group[best])two=true;if(seen[k]>sight){sight=seen[k];best=k;}}
        if(best<0)return false;
        const int keep=group[best];for(int k=0;k<8;k++)if(w[k]>1e-12&&(!two||group[k]==keep)){all+=w[k];for(int j=0;j<count;j++)sum[j]+=w[k]*value(from[k]+head6,first+j);}
        if(all<=1e-12)return false;
        for(int j=0;j<count;j++)out[j]=float(sum[j]/all);
        return true;
    }
    // id = fingerprint of the town. A file of another town, another make or a broken one is refused.
    bool save(const char* file,uint64_t id)const{
        const Head h=head(id);const uint64_t check=sum();const std::string part=std::string(file)+".part";std::FILE* f=std::fopen(part.c_str(),"wb");if(!f)return false;
        const bool good=std::fwrite(&h,sizeof h,1,f)==1&&std::fwrite(keys.data(),8,keys.size(),f)==keys.size()&&std::fwrite(held(),1,many(),f)==many()&&std::fwrite(&check,8,1,f)==1;
        return !std::fclose(f)&&good&&!std::rename(part.c_str(),file);
    }
    bool load(const char* file,uint64_t id){
        AirTable t;std::FILE* f=std::fopen(file,"rb");if(!f)return false;Head h{};uint64_t check=0;bool good=std::fread(&h,sizeof h,1,f)==1&&h.mark==name&&h.id==id&&h.channels>=1&&h.channels<=most&&(h.wide==1||h.wide==2)&&h.sx>.01&&h.sy>.01&&h.blocks<(1u<<24);
        if(good){t.n=int(h.channels);t.wide=int(h.wide);t.sx=h.sx;t.sy=h.sy;t.keys.resize(size_t(h.blocks));t.data.resize(size_t(h.blocks)*points*(head6+t.n*t.wide));
            good=std::fread(t.keys.data(),8,t.keys.size(),f)==t.keys.size()&&std::fread(t.data.data(),1,t.data.size(),f)==t.data.size()&&std::fread(&check,8,1,f)==1&&std::fgetc(f)==EOF&&check==t.sum();}
        std::fclose(f);if(!good)return false;t.index();*this=std::move(t);return true;
    }
    // Like load(), but the values stay in the file: only the parts that are read take memory, and the system may drop them again. For large tables.
    // The whole file is read once for its check; its pages are let go afterwards.
    bool map(const char* file,uint64_t id){
        const int f=::open(file,O_RDONLY|O_CLOEXEC);if(f<0)return false;struct stat s{};Head h{};const bool sized=!::fstat(f,&s)&&size_t(s.st_size)>sizeof h+8;const size_t whole=sized?size_t(s.st_size):0;
        void* at=sized?::mmap(nullptr,whole,PROT_READ,MAP_SHARED,f,0):MAP_FAILED;::close(f);if(at==MAP_FAILED)return false;
        AirTable t;t.file=std::shared_ptr<const uint8_t>(static_cast<const uint8_t*>(at),[whole](const uint8_t* q){::munmap(const_cast<uint8_t*>(q),whole);});const uint8_t* from=t.file.get();std::memcpy(&h,from,sizeof h);
        if(h.mark!=name||h.id!=id||h.channels<1||h.channels>most||(h.wide!=1&&h.wide!=2)||!(h.sx>.01)||!(h.sy>.01)||h.blocks>=(1u<<24))return false;
        t.n=int(h.channels);t.wide=int(h.wide);t.sx=h.sx;t.sy=h.sy;t.size_=size_t(h.blocks)*points*(head6+t.n*t.wide);if(whole!=sizeof h+h.blocks*8+t.size_+8)return false;
        t.keys.resize(size_t(h.blocks));if(h.blocks)std::memcpy(t.keys.data(),from+sizeof h,t.keys.size()*8);t.first=from+sizeof h+h.blocks*8;uint64_t check=0;std::memcpy(&check,t.first+t.size_,8);if(check!=t.sum())return false;
        ::madvise(at,whole,MADV_DONTNEED);::madvise(at,whole,MADV_RANDOM);t.index();*this=std::move(t);return true;
    }
private:
    std::shared_ptr<const uint8_t> file;const uint8_t* first=nullptr;size_t size_=0;      // only after map()
    const uint8_t* held()const{return file?first:data.data();}
    size_t many()const{return file?size_:data.size();}
    static constexpr uint64_t name=0x3342415452494143ull;static constexpr double slack=.004;static constexpr int head6=12,span=32;   // six distances, 16 bit each: 0 to 32 steps
    struct Head {uint64_t mark,id;uint32_t channels,wide;double sx,sy;uint64_t blocks;};
    int n=1,wide=1;double sx=4,sy=2;std::unordered_set<uint64_t> asked;std::vector<uint64_t> keys;std::vector<uint8_t> data;std::vector<uint32_t> slot;
    static double soft(double step){return .25*step;}
    static int lot(double v,double size){return int(std::floor(v/size));}
    static int down(int a,int b){return a>=0?a/b:-((-a+b-1)/b);}
    static uint64_t key(int x,int y,int z){return uint64_t(uint32_t(x+(1<<20))&0x1fffff)<<42|uint64_t(uint32_t(y+(1<<20))&0x1fffff)<<21|(uint32_t(z+(1<<20))&0x1fffff);}
    static void open(uint64_t k,int c[3]){c[0]=int(k>>42&0x1fffff)-(1<<20);c[1]=int(k>>21&0x1fffff)-(1<<20);c[2]=int(k&0x1fffff)-(1<<20);}
    static int at(int x,int y,int z){return (z*(B+1)+y)*(A+1)+x;}
    static void local(int i,int q[3]){q[0]=i%(A+1);q[1]=i/(A+1)%(B+1);q[2]=i/((A+1)*(B+1));}
    double value(const uint8_t* v,int c)const{if(wide==2){uint16_t w;std::memcpy(&w,v+2*c,2);return w/65535.;}return v[c]/255.;}
    static uint64_t mix(uint64_t x){x^=x>>30;x*=0xbf58476d1ce4e5b9ull;x^=x>>27;x*=0x94d049bb133111ebull;return x^x>>31;}
    Head head(uint64_t id)const{Head h;std::memset(static_cast<void*>(&h),0,sizeof h);h.mark=name;h.id=id;h.channels=uint32_t(n);h.wide=uint32_t(wide);h.sx=sx;h.sy=sy;h.blocks=keys.size();return h;}
    uint64_t sum()const{const uint8_t* d=held();const size_t size=many();uint64_t h=mix(uint64_t(n)<<32^uint64_t(wide)^keys.size());for(uint64_t k:keys)h=mix(h^k)+0x9e3779b97f4a7c15ull;size_t i=0;for(;i+8<=size;i+=8){uint64_t w;std::memcpy(&w,d+i,8);h=mix(h^w)+0x9e3779b97f4a7c15ull;}for(;i<size;i++)h=mix(h^d[i])+1;return h;}
    void index(){size_t m=16;while(m<2*keys.size())m*=2;slot.assign(m,0);for(size_t b=0;b<keys.size();b++){size_t i=size_t(mix(keys[b]))&(m-1);while(slot[i])i=(i+1)&(m-1);slot[i]=uint32_t(b)+1;}}
    int64_t find(uint64_t k)const{const size_t m=slot.size();for(size_t i=size_t(mix(k))&(m-1);slot[i];i=(i+1)&(m-1))if(keys[slot[i]-1]==k)return slot[i]-1;return -1;}
};
}
