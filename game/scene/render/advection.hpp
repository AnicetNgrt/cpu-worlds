#pragma once
#include "voxel.hpp"
#include "film-pack.hpp"
#include "footprint.hpp"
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
// In memory a moment is: the area hierarchy of the four fields, 1024 x 512 winds of 2 x 16 bits;
// then the ice with its threads, a byte for each fine cell, every row with its first cells once more at the end.
namespace peri::met {
struct Film {
    static constexpr int cells=4096,winds=1024,eddies=64;
    using Fields=footprint::Field<cells>;
    static constexpr int sizes=Fields::levels;
    // Mm, widths of the cube of eddies. The map holds nothing narrower than the wide one, wide eddies carry the small ones.
    static constexpr float wideFolds=.6f,folds=.1f;
    static constexpr float weather=40.f;                       // seconds of weather in a second of the game
    static constexpr int fine=2*cells,row=fine+4;               // bytes from one row of fine ice to the next
    static constexpr size_t windAt=Fields::space,iceAt=windAt+winds*winds/2,moment=iceAt+size_t(row)*cells/4;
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
            Fields::build(here,reinterpret_cast<const uint8_t*>(here+iceAt),row);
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
                name=std::string(folder)+"/"+std::filesystem::path(packed).filename().string()+".sums";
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
};
struct Drift {
    V a,b;                                                     // Mm, with the wind since the even and the odd moment
    V foldA,foldB;                                             // Mm, along the eddies of the cube
    inline Drift lerp(Drift q,F t)const{return {mix(a,q.a,t),mix(b,q.b,t),mix(foldA,q.foldA,t),mix(foldB,q.foldB,t)};}
};
// Between two moments of the film the air of both is moved with the wind to the present and blended.
// The blend takes the middle quarter of the time. In the rest one moment is enough.
// Bank a follows the even moments, bank b the odd ones: noise keeps its own moment while the blend passes on to the next.
struct Transport {
    struct Air {Tracer gas; Drift drift; V flow,shear;};       // flow in 500 m/s, shear between the two layers of cloud in 2.5 m/s
    // A zoom or a change of altitude only changes the footprint passed to at().
    // The positions, phases and wind of the clouds belong to the world.
    const atmosphere::Field* weather=nullptr;
    const uint32_t *even=nullptr,*odd=nullptr;
    float ageEven=0,ageOdd=0,share=0,one=0,two=0;              // share of the odd moment; one, two keep the variance of noise
    bool gyres=false;
    Transport()=default;
    Transport(const atmosphere::Field& f,double time):weather(&f),gyres(f.hasGyres()){
        if(!gyres)return;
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
        const float a=1-share,b=share,norm=1/std::sqrt(a*a+b*b);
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
        const F x=longitude*float(wide)-.5f,y=wide==2?F(0):lo(wide/2-1.001f,hi(0,latitude*float(wide/2)-.5f));
        const F i=floorF(x),j=floorF(y);
        const I row=muli(toI(j),wide),left=toI(i)&ivec(wide-1),right=addi(toI(i),ivec(1))&ivec(wide-1);
        const F u=x-i;
        auto line=[&](I at){return read(addi(at,left)).lerp(read(addi(at,right)),u);};
        if(wide==2)return line(row);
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
        const Place p=place(n,east,axis);
        const Pair w=eastNorth(p);
        const F inv=1/hi(p.ring,1.e-4f);
        return ((east*p.x-p.zero*p.y)*(w.a*inv)+(axis*p.ring-(p.zero*p.x+east*p.y)*(p.z*inv))*w.b)*float(seconds*Film::weather*1.e-6);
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
    // The pixel footprint sets what is resolved across the ray. Long
    // intervals between guides also filter displacement along a grazing ray.
    inline Air at(V n,V east,V axis,F footprint,F along=F(0))const{
        const F across=hi(F(1.e-7f),footprint),width=hi(across,along);
        if(!gyres){
            const auto gas=weather&&weather->hasPlumes()?tracers(*weather,1.f,n,east,axis):Tracer{.5f,.5f,0,0};
            return {gas,{V(0),V(0),V(0),V(0)},V(0),V(0)};
        }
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
                const V turn=folded(V(q.x*.8f+q.y*.6f,q.y*.8f-q.x*.6f,q.z)+own);
                // The jets stretch the ice along a band. The displacement
                // across it is smaller, keeping narrow filaments intact.
                bent=bent+(turn*.82f+eastward*(dot(turn,eastward)*.17f))*(fade*wide);
                if(wide==Film::wideFolds)moved=bent*.82f;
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
                    const size_t n=Film::Fields::count(k);
                    const F scale=Film::Fields::weight(k);
                    const Tracer q=sampled(wide,x,y,[&](I at){
                        const I c=fetch(size,at);
                        if(k==0){
                            const F part=toF(bytes(size+n,at)&ivec(3))*.25f;
                            return Tracer{toF(c&ivec(255))+part,toF(shr(c,8)&ivec(255)),toF(shr(c,16)&ivec(255)),toF(shr(c,24))};
                        }
                        const I d=fetch(size+n,at);
                        if(k<=3)return Tracer{toF(c&ivec(65535))*scale,toF(shr(c,16))*scale,toF(d&ivec(65535))*scale,toF(shr(d,16))*scale};
                        const auto value=[&](I v){return F(_mm512_cvtepu32_ps(v))*scale;};
                        return Tracer{value(c),value(d),value(fetch(size+2*n,at)),value(fetch(size+3*n,at))};
                    });
                    sum={sum.wet+take*q.wet,sum.soot+take*q.soot,sum.spin+take*q.spin,sum.top+take*q.top};
                }
                left=left*coarser;
                if(!any(left>0))break;
                size+=Film::Fields::words(k);
            }
            const F thin=smooth(1.4f*50.265f/Film::cells,.7f*50.265f/Film::cells,width);
            if(any(thin>0))sum.wet=mix(sum.wet,threads(moment,x,y),thin);
            // Small overturning cells carry light ice up and hazy air down.
            // Their horizontal size is independent of the radial march.
            // Both phases follow the same wind as the map and its threads.
            if(any(across<.003f)){
                const V parcel=from+bent*.0625f;
                const V q=parcel*19.f+own;
                const V eddy=folded(V(q.x*.6f+q.y*.8f,q.y*.6f-q.x*.8f,q.z));
                F lift=dot(eddy,n)*smooth(.003f,.00032f,across);
                if(any(across<.00074f)){
                    const V small=V(q.z,q.x,q.y)*3.81f+eddy*1.35f;
                    const V tail=folded(small);
                    lift=lift+.64f*dot(tail,V(n.z,n.x,n.y))*smooth(.00074f,.00012f,across);
                    if(any(across<.00025f)){
                        const V curl=V(small.y,small.z,small.x)*2.42f+tail*.94f;
                        const V fine=folded(curl);
                        lift=lift+.55f*dot(fine,n)*smooth(.00025f,.000042f,across);
                        if(any(across<.000064f)){
                            // The last rolls are about a kilometre wide.
                            // Drop them before their cells shrink to a pixel.
                            const V rolls=V(curl.z,curl.x,curl.y)*5.31f+fine*1.82f;
                            lift=lift+.48f*dot(folded(rolls),V(n.y,n.z,n.x))*smooth(.000064f,.000011f,across);
                        }
                    }
                }
                // Several small cells lie one behind another in a long
                // slanted column. Their contrast drops, but the knot spacing
                // along the ray does not set their apparent size across it.
                const F movedIce=lift*(98.f-26.f*smooth(.0008f,.0048f,along));
                sum.wet=lo(255.f,hi(0.f,sum.wet+movedIce));
                sum.soot=lo(255.f,hi(0.f,sum.soot-.52f*movedIce));
                sum.top=lo(255.f,hi(0.f,sum.top+.87f*movedIce));
            }
            return sum;
        };
        const Tracer c=blended([&](bool second){return second?seen(odd,ageOdd,V(.38f,.71f,.17f),folds[1]):seen(even,ageEven,V(0),folds[0]);});
        return {{c.wet*(1.f/255),c.soot*(1.f/255),c.spin*(2.f/255)-1,c.top*(2.f/255)-1},{flow*ageEven,flow*ageOdd,folds[0],folds[1]},flow*.002f,flow*.4f};
    }
};
}
