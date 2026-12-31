#pragma once
#include "voxel.hpp"
#include "film-pack.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <fcntl.h>
#include <stdexcept>
#include <filesystem>
#include <string>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <thread>
#include <vector>
// The clouds of Aurelia as its simulation left them, moment after moment, and the wind that carries them.
// The file comes from planets/live/aurelia_film.cpp:
//   4 words: "AFLP", number of moments (even), cells around the equator, seconds of weather between two moments.
//   The bytes of every packed map (film-pack.hpp), a cube of 64 x 64 x 64 words, then the maps: for each moment
//   ice, haze, turning, height (bytes), wind eastward and northward (1/64 m/s around 32768), threads of ice on cells half as wide.
//   Cube: how far simulated turbulence (simulate/eddies.cpp) moves the air, 10 bits for x, y, z.
//   Longitude runs from -180 to 180 degrees, latitude from south to north.
// In memory a moment is: cells of 4 bytes, the same half as fine, four sizes in all; 1024 x 512 winds of 2 x 16 bits;
// then the ice with its threads, a byte for each fine cell, every row with its first cells once more at the end.
namespace peri::met {
struct Film {
    static constexpr int cells=4096,sizes=4,winds=1024,eddies=64;
    // Mm, widths of the cube of eddies. The map holds nothing narrower than the wide one, wide eddies carry the small ones.
    static constexpr float wideFolds=.6f,folds=.1f;
    // Mm that a ray sees at once, at about 200 and 600 km: from there on the wide folds carry the billows of convection too.
    // Closer, towers stand upright: a tower is as wide as high and turns over faster than such an eddy can stretch it.
    static constexpr float nearFolds=.0002f,farFolds=.0006f;
    static constexpr float weather=40.f;                       // seconds of weather in a second of the game
    static constexpr int fine=2*cells,row=fine+4;               // bytes from one row of fine ice to the next
    static constexpr size_t area=size_t(cells)*cells/2,windAt=area*85/64,iceAt=windAt+winds*winds/2,moment=iceAt+size_t(row)*cells/4;
    const uint32_t* first=nullptr;
    int count=0;
    float apart=1;
    Film(){
        const char* path=std::getenv("PERI_AURELIA");
        if(!path||!*path)return;
        const int file=open(path,O_RDONLY|O_CLOEXEC);
        struct stat s{};
        if(file<0||fstat(file,&s)!=0)throw std::runtime_error("the clouds of Aurelia are not readable");
        const size_t bytes=size_t(s.st_size);
        void* at=mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,file,0);
        close(file);
        const auto* head=static_cast<const uint32_t*>(at);
        auto wrong=[](){throw std::runtime_error("not a film of the clouds of Aurelia");};
        if(at==MAP_FAILED||bytes<16||head[0]!=0x504c4641u||head[1]<2||head[1]>64||head[1]%2||head[2]!=cells)wrong();
        const int many=int(head[1]);
        constexpr size_t cube=size_t(eddies)*eddies*eddies;
        std::vector<size_t> from(many*parts+1);
        from[0]=(4+many*parts+cube)*4;
        if(bytes<from[0])wrong();
        for(int j=0;j<many*parts;++j)from[j+1]=from[j]+head[4+j];
        if(bytes!=from.back()+8)wrong();
        count=many;apart=float(head[3]);
        const size_t size=(many*moment+cube)*4;
        const Room room(path,size);
        first=room.at;
        if(room.ready){munmap(at,bytes);return;}
        uint32_t* to=room.at;
        std::memcpy(to+many*moment,head+4+many*parts,cube*4);
        const auto* packed=static_cast<const uint8_t*>(at);
        together(many*parts,[&](int j){
            uint32_t* here=to+j/parts*moment;
            const int part=j%parts;
            if(part<4)pack::unpack(packed+from[j],reinterpret_cast<uint8_t*>(here)+part,cells,cells/2,4);
            else if(part<6)pack::unpack(packed+from[j],reinterpret_cast<uint16_t*>(here+windAt)+part-4,winds,winds/2,2);
            else pack::unpack(packed+from[j],reinterpret_cast<int8_t*>(here+iceAt),fine,cells,1,row);
        });
        together(many,[&](int k){
            uint32_t* here=to+k*moment;
            threaded(here);
            for(int wide=cells;wide>cells>>(sizes-1);wide/=2){coarser(here,wide);here+=size_t(wide)*wide/2;}
        });
        munmap(at,bytes);
    }
    static const Film& get(){static const Film film;return film;}
private:
    static constexpr int parts=7;
    // All programs on a machine share one unpacked copy, a file in PERI_AURELIA_CACHE. The first one makes it, the others wait for it.
    struct Room {
        uint32_t* at=nullptr;
        bool ready=false;                                      // another program has filled it
        std::string name;
        int file=-1,lock=-1;
        Room(const char* packed,size_t size){
            const char* folder=std::getenv("PERI_AURELIA_CACHE");
            if(folder&&*folder){
                name=std::string(folder)+"/"+std::filesystem::path(packed).filename().string()+".open";
                std::error_code none;
                std::filesystem::create_directories(folder,none);
                lock=open((name+".lock").c_str(),O_RDWR|O_CREAT|O_CLOEXEC,0644);
                if(lock>=0)flock(lock,LOCK_EX);
                file=open(name.c_str(),O_RDONLY|O_CLOEXEC);
                struct stat s{};
                ready=file>=0&&fstat(file,&s)==0&&size_t(s.st_size)==size;
                if(!ready){
                    if(file>=0)close(file);
                    file=open((name+".new").c_str(),O_RDWR|O_CREAT|O_TRUNC|O_CLOEXEC,0644);
                    if(file>=0&&posix_fallocate(file,0,off_t(size))!=0){close(file);unlink((name+".new").c_str());file=-1;}
                }
            }
            void* room=mmap(nullptr,size,ready?PROT_READ:PROT_READ|PROT_WRITE,file>=0?MAP_SHARED:MAP_PRIVATE|MAP_ANONYMOUS,file,0);
            if(room==MAP_FAILED)throw std::runtime_error("no room for the clouds of Aurelia");
            at=static_cast<uint32_t*>(room);
        }
        ~Room(){
            if(file>=0){if(!ready)std::rename((name+".new").c_str(),name.c_str());close(file);}
            if(lock>=0)close(lock);
        }
    };
    template<class Work> static void together(int many,const Work& work){
        std::atomic<int> next{0};
        std::vector<std::thread> hands;
        for(int k=std::min(many,int(std::thread::hardware_concurrency()));k>0;--k)hands.emplace_back([&](){for(int j;(j=next++)<many;)work(j);});
        for(auto& hand:hands)hand.join();
    }
    // The fine cells hold only what the threads add to the ice of the cells around them.
    static void threaded(const uint32_t* moment){
        auto* ice=reinterpret_cast<uint8_t*>(const_cast<uint32_t*>(moment)+iceAt);
        for(int y=0;y<cells;++y){
            const float v=std::clamp(.5f*y-.25f,0.f,cells/2-1.001f);
            const int j=int(v);
            const uint32_t *low=moment+size_t(j)*cells,*high=low+cells;
            const float up=v-j;
            uint8_t* line=ice+size_t(y)*row;
            auto column=[&](int x){x&=cells-1;return float(low[x]&255)*(1-up)+float(high[x]&255)*up;};
            float west=column(-1),here=column(0);
            for(int x=0;x<cells;++x){
                const float east=column(x+1);
                for(int half=0;half<2;++half){
                    uint8_t& cell=line[2*x+half];
                    cell=uint8_t(std::clamp(.75f*here+.25f*(half?east:west)+pack::threads*int8_t(cell),0.f,255.f)+.5f);
                }
                west=here;here=east;
            }
            std::memcpy(line+fine,line,4);
        }
    }
    static void coarser(uint32_t* from,int wide){
        uint32_t* to=from+size_t(wide)*wide/2;
        for(int y=0;y<wide/2;y+=2)for(int x=0;x<wide;x+=2){
            const uint32_t* c=from+size_t(y)*wide+x;
            uint32_t sum=0;
            for(int k=0;k<32;k+=8)sum|=((c[0]>>k&255)+(c[1]>>k&255)+(c[wide]>>k&255)+(c[wide+1]>>k&255)+2)/4<<k;
            *to++=sum;
        }
    }
};
struct Drift {
    V a,b;                                                     // Mm, with the wind since the even and the odd moment
    V foldA,foldB;                                             // Mm, along the eddies of the cube
    inline Drift lerp(Drift q,F t)const{return {mix(a,q.a,t),mix(b,q.b,t),mix(foldA,q.foldA,t),mix(foldB,q.foldB,t)};}
};
// Close to the clouds: the weather program's grid. Two banks of its flow, each traced back through up to eight steps.
// A bank reaches zero weight before it starts anew.
struct Grid {
    struct Ways {
        V a,b;
        inline Ways lerp(Ways q,F t)const{return {mix(a,q.a,t),mix(b,q.b,t)};}
    };
    const uint32_t *from=nullptr,*to=nullptr;
    float phase=0,one=0,two=0;
    bool gyres=false;
    bool resetA=false,resetB=false;
    static constexpr int period=8;
    Grid(){}
    Grid(const atmosphere::Field& f,double time){
        if(!f.hasFlow())return;
        gyres=f.hasGyres();
        const int tick=int(f.current[atmosphere::radiant]);
        const float frac=f.preciseFraction(time);
        to=f.current.data()+atmosphere::flow.offset;
        if(!f.past.empty()&&f.past.size()==f.current.size()&&
           f.past[atmosphere::radiant]+1==uint32_t(tick)&&frac<1){
            from=f.past.data()+atmosphere::flow.offset;
            phase=frac;
        }else phase=1.f;
        const int step=(tick-1)&(period-1);
        resetA=step==0;resetB=step==period/2;
        // A map reaches zero weight before a reset, and starts the next
        // interval at identity. Preserve noise variance through the overlap.
        float a=1.f-std::abs((float(step)+phase)*(2.f/period)-1.f);
        a=a*a*(3.f-2.f*a);
        const float b=1.f-a,norm=1/std::sqrt(a*a+b*b);
        one=a*norm;two=b*norm;
    }
    inline Ways query(Material at,Ways* circulation=nullptr)const{
        using namespace atmosphere;
        F x=at.longitude*flow.w;
        F y=lo(flow.h-1,hi(0,at.latitude*flow.h-.5f));
        F ix=lo(floorF(x),flow.w-1),iy=lo(floorF(y),flow.h-2);
        F tx=x-ix,ty=y-iy;
        I base=addi(toI(ix),muli(toI(iy),flow.stride()));
#if defined(__AVX512F__)
        // Fit all 16 addresses plus their eastern neighbours in a single
        // 64-byte load per plane and row. Built from the first address so
        // there is no horizontal reduction. Check both row loads against
        // the source plane, including the final longitude guard.
        const int first=_mm_cvtsi128_si32(_mm512_castsi512_si128(base));
        const bool mono=!_mm512_cmpneq_epi32_mask(base,ivec(first));
        const int start=first-7;
        const I offset=_mm512_sub_epi32(base,ivec(start));
        const bool stripe=!_mm512_cmpgt_epu32_mask(offset,ivec(14))&&
            unsigned(start)<unsigned(flow.plane()-15-flow.stride());
#endif
        auto fetch=[&](const uint32_t* src){
            auto pair=[&](int row){
                auto low=[](I value){return toF(value&ivec(65535))-32768.f;};
                auto high=[](I value){return toF(shr(value,16))-32768.f;};
#if defined(__AVX512F__)
                auto blend=[&](int coord){
                    const uint32_t* p=src+row+coord;
                    I l,r;
                    if(mono){
                        l=ivec(int(p[first]));
                        r=ivec(int(p[first+1]));
                    }else if(stripe){
                        I block=_mm512_loadu_si512(p+start);
                        l=_mm512_permutexvar_epi32(offset,block);
                        r=_mm512_permutexvar_epi32(addi(offset,ivec(1)),block);
                    }else{
                        I lowSlots=_mm512_i32gather_epi64(_mm512_extracti64x4_epi64(base,0),p,4);
                        I highSlots=_mm512_i32gather_epi64(_mm512_extracti64x4_epi64(base,1),p,4);
                        const I even=_mm512_setr_epi32(0,2,4,6,8,10,12,14,16,18,20,22,24,26,28,30);
                        l=_mm512_permutex2var_epi32(lowSlots,even,highSlots);
                        r=_mm512_permutex2var_epi32(lowSlots,addi(even,ivec(1)),highSlots);
                    }
                    return std::pair<F,F>(mix(low(l),low(r),tx),mix(high(l),high(r),tx));
                };
                const auto x=blend(0),y=blend(flow.plane()),z=blend(flow.plane()*2);
                return Ways{{x.first,y.first,z.first},{x.second,y.second,z.second}};
#else
                auto at=[&](int slot){
                    const auto* p=src+row+slot;
                    I x=word(p,base),y=word(p+flow.plane(),base),z=word(p+2*flow.plane(),base);
                    return Ways{{low(x),low(y),low(z)},{high(x),high(y),high(z)}};
                };
                return at(0).lerp(at(1),tx);
#endif
            };
            return pair(0).lerp(pair(flow.stride()),ty);
        };
        Ways o=fetch(to);
        if(from){
            Ways prev=fetch(from);
            if(resetA)prev.a=V(0);
            if(resetB)prev.b=V(0);
            o=prev.lerp(o,phase);
        }
        if(gyres&&circulation){
            static_assert(gyre.w==flow.w&&gyre.h==flow.h&&gyre.d==flow.d);
            constexpr int step=gyre.offset-flow.offset;
            auto longFlow=fetch(to+step);
            if(from)longFlow=fetch(from+step).lerp(longFlow,phase);
            circulation->a=longFlow.a*.000256f;
            circulation->b=longFlow.b*(1.f/64.f);
        }
        // One quantization unit is 25 m. Return in megametres.
        return {o.a*.000025f,o.b*.000025f};
    }
};
// Between two moments of the film the air of both is moved with the wind to the present and blended.
// The blend takes the middle quarter of the time. In the rest one moment is enough.
// Bank a follows the even moments, bank b the odd ones: noise keeps its own moment while the blend passes on to the next.
struct Transport {
    struct Air {Tracer gas; Drift drift; V flow,shear;};       // flow in 500 m/s, shear between the two layers of cloud in 2.5 m/s
    // Mm above the level of 16 Mm where the eye is. Up there clouds come from the film, down among them from the weather grid.
    static constexpr float low=.8f,high=1.1f;
    const atmosphere::Field* weather=nullptr;
    Grid grid;
    double when=0;
    float tau=1,film=0;                                        // film: its part in what the eye sees from there
    const uint32_t *even=nullptr,*odd=nullptr;
    float ageEven=0,ageOdd=0,share=0,one=0,two=0;              // share of the odd moment; one, two keep the variance of noise
    bool gyres=false;
    // A number that the grid and the film need in different sizes.
    inline float above(float grid,float film)const{return grid+(film-grid)*this->film;}
    // How much wider the steps along a ray may be. The film leaves out detail that the grid has; between low and high both are read.
    inline float stride()const{return 1.f+.4f*film+1.6f*film*(1-film);}
    Transport(){}
    Transport(const atmosphere::Field& f,double time,float height):weather(&f),grid(f,time),when(time){
        gyres=grid.gyres;
        if(!gyres)return;
        tau=f.preciseFraction(time);
        one=grid.one;two=grid.two;
        const float up=std::clamp((height-low)*(1/(high-low)),0.f,1.f);
        film=up*up*(3.f-2.f*up);
        if(film<=0)return;
        const Film& film=Film::get();
        if(!film.count)throw std::runtime_error("the clouds of Aurelia are missing");
        const double t=time*(Film::weather/film.apart),whole=std::floor(t);
        const float part=float(t-whole),turn=std::clamp(4*part-1.5f,0.f,1.f),next=turn*turn*(3.f-2.f*turn);
        const long long k=(long long)whole;
        const int now=int(((k%film.count)+film.count)%film.count);
        const uint32_t *from=film.first+now*Film::moment,*to=film.first+(now+1)%film.count*Film::moment;
        const float since=part*film.apart*1.e-6f,before=since-film.apart*1.e-6f;
        const bool swap=now&1;
        even=swap?to:from;odd=swap?from:to;
        ageEven=swap?before:since;ageOdd=swap?since:before;
        share=swap?1.f-next:next;
        const float a=one+((1-share)-one)*this->film,b=two+(share-two)*this->film,norm=1/std::sqrt(a*a+b*b);
        one=a*norm;two=b*norm;
    }
    template<class Read> inline auto blended(const Read& read)const{
        return share<=0?read(false):share>=1?read(true):read(false).lerp(read(true),F(share));
    }
    // Place of n on the map: x and y are towards longitude 0 and 90 degrees.
    struct Place {F x,y,z,ring,longitude,latitude; V zero;};
    inline Place place(V n,V east,V axis)const{
        const V zero=cross(east,axis);
        const F x=dot(n,zero),y=dot(n,east),z=dot(n,axis),ring=sqrtF(sq(x)+sq(y));
        return {x,y,z,ring,.5f+angle(y,x)*.15915494309f,.5f+angle(z,ring)*.31830988618f,zero};
    }
    // Close to the clouds all rays of a packet mostly need the same word.
    static inline I fetch(const uint32_t* from,I at){
        const int one=_mm_cvtsi128_si32(_mm512_castsi512_si128(at));
        return _mm512_cmpneq_epi32_mask(at,ivec(one))?word(from,at):ivec(int(from[one]));
    }
    // Ice with its threads. One read holds a cell and its neighbour to the east.
    static inline F threads(const uint32_t* moment,F longitude,F latitude){
        const F x=longitude*float(Film::fine)-.5f,y=lo(Film::cells-1.001f,hi(0,latitude*float(Film::cells)-.5f));
        const F i=floorF(x),j=floorF(y),u=x-i;
        const I at=addi(muli(toI(j),Film::row),toI(i)&ivec(Film::fine-1));
        auto line=[&](I from){
            const I c=bytes(moment+Film::iceAt,from);
            return mix(toF(c&ivec(255)),toF(shr(c,8)&ivec(255)),u);
        };
        return mix(line(at),line(addi(at,ivec(Film::row))),y-j);
    }
    template<class Read> static inline auto sampled(int wide,F longitude,F latitude,const Read& read){
        const F x=longitude*float(wide)-.5f,y=lo(wide/2-1.001f,hi(0,latitude*float(wide/2)-.5f));
        const F i=floorF(x),j=floorF(y);
        const I row=muli(toI(j),wide),left=toI(i)&ivec(wide-1),right=addi(toI(i),ivec(1))&ivec(wide-1);
        const F u=x-i;
        auto line=[&](I at){return read(addi(at,left)).lerp(read(addi(at,right)),u);};
        return line(row).lerp(line(addi(row,ivec(wide))),y-j);
    }
    struct Pair {F a,b; inline Pair lerp(Pair q,F t)const{return {mix(a,q.a,t),mix(b,q.b,t)};}};
    inline Pair eastNorth(const Place& p)const{
        auto wind=[&](const uint32_t* moment){
            return sampled(Film::winds,p.longitude,p.latitude,[&](I at){
                const I w=fetch(moment+Film::windAt,at);
                return Pair{toF(w&ivec(65535)),toF(shr(w,16))};});
        };
        const Pair w=blended([&](bool second){return wind(second?odd:even);});
        return {(w.a-32768.f)*(1.f/64),(w.b-32768.f)*(1.f/64)};
    }
    // Mm that the clouds at n go in so many seconds.
    inline V way(V n,V east,V axis,double seconds)const{
        V gone(0);
        if(film<1){
            const auto at=material(n,east,axis);
            const auto now=grid.query(at),then=Grid(*weather,when+seconds).query(at);
            gone=((then.a-now.a)*sq(grid.one)+(then.b-now.b)*sq(grid.two))*(1-film);
        }
        if(film>0){
            const Place p=place(n,east,axis);
            const Pair w=eastNorth(p);
            const F inv=1/hi(p.ring,1.e-4f);
            gone=gone+((east*p.x-p.zero*p.y)*(w.a*inv)+(axis*p.ring-(p.zero*p.x+east*p.y)*(p.z*inv))*w.b)*(film*float(seconds*Film::weather*1.e-6));
        }
        return gone;
    }
    // How far eddies too small for the map carried the air at p, both in widths of the cube.
    static inline V folded(V p){
        constexpr int n=Film::eddies;
        const Film& film=Film::get();
        const uint32_t* cube=film.first+film.count*Film::moment;
        p=p*float(n);
        const V low(floorF(p.x),floorF(p.y),floorF(p.z)),t=p-low;
        const I wrap=ivec(n-1);
        // The four corners of the cube's cell on the way from low to high, along the longest side first.
        const Mask xy=t.y<t.x,yz=t.z<t.y,xz=t.z<t.x;
        const F first=hi(t.x,hi(t.y,t.z)),last=lo(t.x,lo(t.y,t.z)),middle=t.x+t.y+t.z-first-last;
        const F x1=mask(F(1),xy&xz),y1=mask(F(1),yz&~xy),z1=1-x1-y1;
        const F x2=1-mask(F(1),~xy&~xz),y2=1-mask(F(1),~yz&xy),z2=2-x2-y2;
        auto at=[&](V corner){
            const I w=fetch(cube,addi(toI(low.x+corner.x)&wrap,muli(addi(toI(low.y+corner.y)&wrap,muli(toI(low.z+corner.z)&wrap,n)),n)));
            return V(toF(w&ivec(1023)),toF(shr(w,10)&ivec(1023)),toF(shr(w,20)&ivec(1023)));
        };
        return (at(V(0))*(1-first)+at(V(x1,y1,z1))*(first-middle)+at(V(x2,y2,z2))*(middle-last)+at(V(1))*last-V(511.5f))*(.5f/511.5f);
    }
    // width: Mm that the ray sees at once.
    inline Air at(V n,V east,V axis,F width)const{
        if(film>=1)return filmed(n,east,axis,width);
        const auto cell=material(n,east,axis);
        Grid::Ways flow{V(0),V(0)};
        const auto ways=grid.to?grid.query(cell,&flow):Grid::Ways{V(0),V(0)};
        const Air near{weather&&weather->hasPlumes()?tracers(*weather,tau,cell):Tracer{.5f,.5f,0,0},{ways.a,ways.b,V(0),V(0)},flow.a,flow.b};
        if(film<=0)return near;
        const Air far=filmed(n,east,axis,width);
        return {near.gas.lerp(far.gas,film),near.drift.lerp(far.drift,film),mix(near.flow,far.flow,F(film)),mix(near.shear,far.shear,F(film))};
    }
    inline Air filmed(V n,V east,V axis,F width)const{
        const Place p=place(n,east,axis);
        const Pair w=eastNorth(p);
        const F inv=1/hi(p.ring,1.e-4f);
        const V eastward=(east*p.x-p.zero*p.y)*inv,northward=axis*p.ring-(p.zero*p.x+east*p.y)*(p.z*inv),flow=eastward*w.a+northward*w.b;
        V folds[2]={V(0),V(0)};
        auto seen=[&](const uint32_t* moment,float age,V own,V& moved){
            // Back to where this air was at that moment, then along the small eddies.
            const V from=n*16.f-flow*age;
            V bent(0);
            for(float wide:{Film::wideFolds,Film::folds}){
                const F fade=sat(wide/(12.f*width)-1.f);
                if(!any(fade>0))continue;
                const V q=(from+bent)*(1/wide);
                bent=bent+folded(V(q.x*.8f+q.y*.6f,q.y*.8f-q.x*.6f,q.z)+own)*(fade*wide);
                if(wide==Film::wideFolds)moved=bent*smooth(Film::nearFolds,Film::farFolds,width);
            }
            const F x=p.longitude+(dot(bent,eastward)*(.15915494309f/16.f)-w.a*(age*.15915494309f/16.f))/hi(p.ring,.05f);
            const F y=p.latitude+(dot(bent,northward)-w.b*age)*(.31830988618f/16.f);
            Tracer sum{0,0,0,0};
            F left=1;
            const uint32_t* size=moment;
            for(int k=0;k<Film::sizes;++k){
                const int wide=Film::cells>>k;
                const float cell=100.53f/wide;
                const F coarser=k+1<Film::sizes?smooth(.7f*cell,1.4f*cell,width):F(0),take=left*(1-coarser);
                if(any(take>0)){
                    const Tracer q=sampled(wide,x,y,[&](I at){
                        const I c=fetch(size,at);
                        return Tracer{toF(c&ivec(255)),toF(shr(c,8)&ivec(255)),toF(shr(c,16)&ivec(255)),toF(shr(c,24))};});
                    sum={sum.wet+take*q.wet,sum.soot+take*q.soot,sum.spin+take*q.spin,sum.top+take*q.top};
                }
                left=left*coarser;
                if(!any(left>0))break;
                size+=size_t(wide)*wide/2;
            }
            const F thin=smooth(1.4f*50.265f/Film::cells,.7f*50.265f/Film::cells,width);
            if(any(thin>0))sum.wet=mix(sum.wet,threads(moment,x,y),thin);
            return sum;
        };
        const Tracer c=blended([&](bool second){return second?seen(odd,ageOdd,V(.38f,.71f,.17f),folds[1]):seen(even,ageEven,V(0),folds[0]);});
        return {{c.wet*(1.f/255),c.soot*(1.f/255),c.spin*(2.f/255)-1,c.top*(2.f/255)-1},{flow*ageEven,flow*ageOdd,folds[0],folds[1]},flow*.002f,flow*.4f};
    }
};
}
