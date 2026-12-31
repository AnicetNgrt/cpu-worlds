#pragma once
// Sea ice as tiles of finished values: banquise.hpp says once what stands at every spot, a ray then only reads.
// The tiles lie on the map round the pole, so they hold for every eye. A cell of a level is twice as wide as one of the level under it.
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <set>
#include <thread>
namespace peri::geo::banquise::tiles {
constexpr int cells=64,pitch=cells+2,area=pitch*pitch,levels=24,words=4,slots=11264,book=1<<12,tops=64+1;
constexpr double finest=.004;                    // metres of a cell of level 0
constexpr double epoch=1./2048;                  // share of a year after which the ice of a tile is asked again
template<class T> inline T* room(size_t n){void* p=mmap(nullptr,n*sizeof(T),PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);madvise(p,n*sizeof(T),MADV_HUGEPAGE);return static_cast<T*>(p);}
inline I byte(F v,int at){return _mm512_slli_epi32(toI(sat(v)*255.f+.5f),at);}
inline F byteAt(I w,int at){return toF(_mm512_and_si512(_mm512_srli_epi32(w,at),ivec(255)))*(1.f/255);}
struct Store {
    float* height=room<float>(size_t(slots)*area);float* top=room<float>(size_t(slots)*tops);uint32_t* paint=room<uint32_t>(size_t(slots)*area*words);      // the words of a cell lie side by side
    struct Name {int side,level;int64_t x,y,time;bool operator==(const Name& o)const{return side==o.side&&level==o.level&&x==o.x&&y==o.y&&time==o.time;}};
    struct Mix {size_t operator()(const Name& n)const{uint64_t h=uint64_t(n.x)*0x9E3779B97F4A7C15ull^uint64_t(n.y)*0xC2B2AE3D27D4EB4Full^uint64_t(n.time)*0x165667B19E3779F9ull^uint64_t(n.level*2+(n.side>0));return h^h>>29;}};
    struct Work;struct Seat {Name name{};std::atomic<int> ready{0};std::atomic<long long> used{0};std::shared_ptr<Work> work;};      // work: the tile while it is made, seen under its bell
    std::unique_ptr<Seat[]> seat{new Seat[slots]};struct Bell {std::mutex guard;std::condition_variable done;} bell[256];
    // Where a tile sits is written on one of many shelves, so that threads seldom wait for each other. Who takes a seat has the turn.
    struct Shelf {std::mutex guard;std::unordered_map<Name,int,Mix> where;} shelf[64];Shelf& of(const Name& n){return shelf[Mix()(n)>>40&63];}std::mutex turn;int filled=1,hand=0;std::atomic<int> laid{1};      // laid: seats whose memory has been written
    // The strips of pictures that read ice at this moment, by number. A tile that only earlier ones have read may go.
    std::multiset<long long> strips;std::mutex count;std::chrono::steady_clock::time_point left;std::atomic<long long> newest{0},oldest{0};std::atomic<int> busy{0},stuck{0};
    long long enter(){std::lock_guard<std::mutex> hold(count);const long long n=newest+1;newest=n;strips.insert(n);oldest=*strips.begin();++busy;return n;}
    void leave(long long n){std::lock_guard<std::mutex> hold(count);strips.erase(strips.find(n));oldest=strips.empty()?newest+1:*strips.begin();--busy;left=std::chrono::steady_clock::now();}
    static Store& all(){static Store* s=new Store;return *s;}
    // A seat takes its memory when the first tile sits down, 0.98 GB for all of them, and there is never more. Seat 0 stays open water.
    Store(){seat[0].ready=1;}
    // Two minutes after the last strip that read ice, strips without ice give the memory back, 512 seats each. While that lasts, no strip can begin to read.
    void rest(){
        if(laid.load(std::memory_order_relaxed)<=1)return;
        std::unique_lock<std::mutex> hold(count,std::try_to_lock);if(!hold||!strips.empty()||laid<=1||std::chrono::steady_clock::now()-left<std::chrono::minutes(2))return;
        if(filled>1){for(Shelf& s:shelf)s.where.clear();filled=1;hand=0;}
        const int from=std::max(1,laid-512);const auto back=[&](auto* p,size_t each){const auto page=[](auto* q){return (uintptr_t(q)+4095)&~uintptr_t(4095);};const uintptr_t a=page(p+from*each),b=page(p+laid*each);if(b>a)madvise(reinterpret_cast<void*>(a),b-a,MADV_DONTNEED);};
        back(height,area);back(top,tops);back(paint,size_t(area)*words);laid=from;
    }
    // A seat for this tile: a new one, else of the first few that may go the one read longest ago. 0: none may go. -1: another thread was quicker, ask again.
    int take(const Name& n,Shelf& own,long long strip){
        std::lock_guard<std::mutex> hold(turn);int k=0;
        if(filled<slots){k=filled++;if(filled>laid)laid=filled;}
        else{
            const long long old=oldest;const auto may=[&](int i){return seat[i].used<old&&seat[i].ready.load(std::memory_order_acquire);};
            for(int look=1,seen=0;look<slots&&seen<8&&!(k&&look>64);++look){hand=hand%(slots-1)+1;if(may(hand)){++seen;if(!k||seat[hand].used<seat[k].used)k=hand;}}
            if(!k)return 0;
            Shelf& its=of(seat[k].name);if(&its!=&own&&!its.guard.try_lock())return -1;
            const bool still=may(k);if(still)its.where.erase(seat[k].name);if(&its!=&own)its.guard.unlock();if(!still)return -1;}
        seat[k].ready.store(0,std::memory_order_relaxed);seat[k].name=n;seat[k].used=strip;return k;
    }
    int get(const Map& m,const Name& n,long long strip){
        int k;bool mine=false;Shelf& s=of(n);
        for(;;){
            {std::lock_guard<std::mutex> hold(s.guard);const auto q=s.where.find(n);
                if(q!=s.where.end()){k=q->second;if(seat[k].used<strip)seat[k].used=strip;break;}
                if((k=take(n,s,strip))>0){s.where.emplace(n,k);mine=true;break;}}
            if(k<0){std::this_thread::yield();continue;}
            // The strips drawn now hold all seats: one of them will end, unless all of them stand here. Then there is water.
            const bool all=++stuck>=busy;if(!all)std::this_thread::sleep_for(std::chrono::microseconds(20));--stuck;if(all)return 0;}
        // Who needs a tile that another thread is making makes a part of it too, instead of waiting.
        Bell& b=bell[k&255];Seat& q=seat[k];
        if(mine){
            auto w=std::make_shared<Work>(m,n);
            if(w->empty()){std::memset(height+size_t(k)*area,0,area*4);std::memset(top+size_t(k)*tops,0,tops*4);std::memset(paint+size_t(k)*area*words,0,size_t(area)*words*4);}
            else{
                {std::lock_guard<std::mutex> hold(b.guard);q.work=w;}b.done.notify_all();help(k,*w,b);
                {std::unique_lock<std::mutex> hold(b.guard);b.done.wait(hold,[&]{return w->made==packets;});q.work.reset();}
                finish(k,w->S);}
            {std::lock_guard<std::mutex> hold(b.guard);q.ready.store(1,std::memory_order_release);}b.done.notify_all();
        }else if(!q.ready.load(std::memory_order_acquire)){
            std::shared_ptr<Work> w;{std::unique_lock<std::mutex> hold(b.guard);b.done.wait(hold,[&]{return q.work||q.ready.load(std::memory_order_acquire)!=0;});w=q.work;}
            if(w)help(k,*w,b);
            std::unique_lock<std::mutex> hold(b.guard);b.done.wait(hold,[&]{return q.ready.load(std::memory_order_acquire)!=0;});
        }
        return k;
    }
    static Map middle(Map m,const Name& n){const double s=std::ldexp(finest,n.level);m.X0=(n.x+.5)*cells*s;m.Y0=(n.y+.5)*cells*s;return m;}
    static F step(){return _mm512_setr_ps(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15);}
    // A tile while it is made: what all its packets share, and which of them are taken.
    struct Work {
        const Map m;const Field f;const double s,clock;const float S;const bool fine;float most=0,shore=-1.e30f;F free;std::atomic<int> next{0};int made=0;
        // It changes over kilometres: a net of points every 16 cells is enough while those lie close.
        static constexpr int knots=cells/16+2;float net[knots*16]{};
        F share(F x,F y)const{      // of the sea that is ice, by its warmth
            const F X=(F(float(m.X0/m.R))+x*float(1/m.R)),Y=(F(float(m.Y0/m.R))+y*float(1/m.R)),z=hi(-.95f,1-.5f*(sq(X)+sq(Y))),k=sqrtF(.5f*(1+z));
            return f.iced(x,y,season::waterField(norm(V(m.a_)*(X*k)+V(m.b_)*(Y*k)+V(m.c_)*z),F(0),clock).seaIce);}
        Work(const Map& base,const Name& n):m(middle(base,n)),f(m),s(std::ldexp(finest,n.level)),clock(n.time*epoch*season::year),S(float(s)),fine(s<60){
            for(int j=0;j<knots;++j){const F x=(step()*16.f-float(cells/2))*S,y=F((j*16.f-cells/2)*S),c=share(x,y),in=f.front(x,y,F(1000.f));float a[16],b[16];_mm512_storeu_ps(a,c.v);_mm512_storeu_ps(b,in.v);for(int i=0;i<knots;++i){net[j*16+i]=a[i];most=std::max(most,a[i]);shore=std::max(shore,b[i]);}}
            F w,k;f.tall(F(0),F(0),F(most),F(S),w,k,&free);free=free-S*(.75f*cells);}      // no iceberg and no cliff can begin anywhere in the tile
        bool empty()const{return fine&&most<1.e-5f&&shore<-300.f-32*S;}
    };
    // Packets of a tile, as long as there are any left to take. They run on over the ends of the rows.
    static constexpr int packets=(area+15)/16;
    void help(int slot,Work& w,Bell& b){
        constexpr int some=24;int mine=0;for(int j;(j=w.next.fetch_add(some,std::memory_order_relaxed))<packets;){const int end=std::min(j+some,packets);for(int q=j;q<end;++q)make(slot,w,std::min(q*16,area-16));mine+=end-j;}
        if(!mine)return;bool last;{std::lock_guard<std::mutex> hold(b.guard);last=(w.made+=mine)==packets;}if(last)b.done.notify_all();
    }
    void make(int slot,const Work& t_,int at){
        const Field& f=t_.f;const double s=t_.s;const float S=t_.S;const float* net=t_.net;const F& free=t_.free;const bool fine=t_.fine;float* H=height+size_t(slot)*area;uint32_t* W=paint+size_t(slot)*area*words;
        const F at_=step()+float(at),j=floorF((at_+.5f)*(1.f/pitch)),u=at_-j*float(pitch),x=(u-float(cells/2))*S,y=(j-float(cells/2))*S,px(S);F c;
        if(fine){const F g=u*(1.f/16),h=j*(1.f/16),a=floorF(g),r=floorF(h);const I k=toI(r*16.f+a);const auto knot=[&](int q){return F(_mm512_i32gather_ps(k,net+q,4));};c=mix(mix(knot(0),knot(1),g-a),mix(knot(16),knot(17),g-a),h-r);}
        else c=t_.share(x,y);
        const Ice q=f.at(x,y,c,px,true,Field::All,&free);_mm512_storeu_ps(H+at,q.high.v);
        // A floe is nine tenths under water: its foot shines pale green through the water round its border.
        const F foot=s<1.6?mask(sq(smooth(-1.1f,1.1f,q.edge))*(1-q.cover)*(1-q.thin)*smooth(1.6f,.3f,px)*.46f,c>.01f):F(0);
        const F dirt=q.age*sat(.45f+.6f*wave(f.drift,x,y,75)+.35f*wave(f.ripple,x,y,76)),tone=.5f+.5f*(.55f*wave(f.nearWind,x,y,71)+.45f*wave(f.wideWind,x,y,72));
        // How fine the pattern of old and fresh snow shows is for the pixel to say: a cell holds it as seen from afar, and as seen from near.
        const F eye=.6f*px;F bared=0,packed=.30f*wave(f.pack0,x,y,81)+.38f*wave(f.pack1,x,y,82);if(s<67)packed=packed+.40f*wave(f.pack2,x,y,83)*smooth(40.f,12.f,eye);if(s<15)packed=packed+.38f*wave(f.pack3,x,y,84)*smooth(9.f,3.f,eye);if(s<2.5)packed=packed+.30f*wave(f.pack4,x,y,85)*smooth(1.5f,.5f,eye);
        F fresh=packed;if(s<2.5){const F lay=wave(f.drift,x,y,51),roll=wave(f.ripples,x,y,52),fine_=wave(f.cross,x,y,86),drift=roll+.55f*lay+.30f*wave(f.tongue,x,y,53)+.30f*fine_+.22f*wave(f.tongue2,x,y,54)*smooth(.16f,.05f,eye),loose=smooth(-.01f,.09f,drift);fresh=packed*.45f+.66f-1.25f*loose+.20f*fine_;bared=smooth(-.18f,-.62f,drift);}
        const I w[3]={_mm512_or_si512(_mm512_or_si512(byte(q.cover,0),byte(q.thin,8)),_mm512_or_si512(byte(q.wall,16),byte(q.blue,24))),
            _mm512_or_si512(_mm512_or_si512(byte((q.edge+.5f)*(1/1.7f),0),byte(dirt,8)),_mm512_or_si512(byte(smooth(-.15f,.75f,packed),16),byte(bared,24))),
            _mm512_or_si512(_mm512_or_si512(byte(tone,0),byte(foot,8)),_mm512_or_si512(byte(smooth(50.f,60.f,q.edge),16),byte(smooth(-.15f,.75f,fresh),24)))};
        for(int k=0;k<3;++k){alignas(64) uint32_t v[16];_mm512_store_si512(v,w[k]);for(int p=0;p<16;++p)W[(size_t(at)+p)*words+1+k]=v[p];}
    }
    // Slopes and highest ice, once all cells stand.
    void finish(int slot,float S){
        const float* H=height+size_t(slot)*area;float* T=top+size_t(slot)*tops;uint32_t* W=paint+size_t(slot)*area*words;
        // The drop at a cliff's edge is no slope: the ice on top lies as flat there as behind it.
        const auto slope=[&](float d){const float g=std::abs(d)>4&&std::abs(d)>2.6f*S?0:d/S;return uint32_t(int(std::lround(std::max(-7.f,std::min(7.f,g))*4096.f))&0xffff);};
        for(int j=0;j<pitch;++j)for(int i=0;i<pitch;++i){const int a=std::min(i,pitch-2),b=std::min(j,pitch-2);const float h=H[b*pitch+a];W[(size_t(j)*pitch+i)*words]=slope(H[b*pitch+a+1]-h)|slope(H[(b+1)*pitch+a]-h)<<16;}
        T[64]=0;for(int j=0;j<8;++j)for(int i=0;i<8;++i){float h=0;for(int b=0;b<=8;++b)for(int a=0;a<=8;++a)h=std::max(h,H[(j*8+b)*pitch+i*8+a]);T[j*8+i]=h;T[64]=std::max(T[64],h);}
    }
};
// A strip of a picture as a reader of tiles, from the first one it asks for.
struct Turn {
    long long number=0;long long operator()(){if(!number)number=Store::all().enter();return number;}
    ~Turn(){if(number)Store::all().leave(number);else Store::all().rest();}
};
// The tiles round one eye, for one strip of a picture. A book of open tiles is filled while the strip is drawn, by the one thread that draws it.
struct Sheet {
    Map m;int64_t time;Turn& turn;alignas(64) float inv[32]{},fu[32]{},fv[32]{},wide[32]{};int64_t bx[32]{},by[32]{};
    std::unique_ptr<int[]> slot{new int[book]},tx{new int[book]},ty{new int[book]};mutable int pages=0;
    Sheet(const Map& q,double clock,Turn& strip):m(q),time(int64_t(std::floor(clock/(epoch*season::year)))),turn(strip){std::fill_n(slot.get(),book,-1);
        for(int k=0;k<levels;++k){const double s=std::ldexp(finest,k),x=m.X0/s,y=m.Y0/s;bx[k]=int64_t(std::floor(x/cells));by[k]=int64_t(std::floor(y/cells));inv[k]=float(1/s);wide[k]=float(s);fu[k]=float(x-double(bx[k])*cells);fv[k]=float(y-double(by[k])*cells);}}
    static F pick(const float* t,I k){return _mm512_permutex2var_ps(_mm512_load_ps(t),k,_mm512_load_ps(t+16));}
    static uint32_t page(int k,int x,int y){return (uint32_t(x)*0x9E3779B1u^uint32_t(y)*0x85EBCA77u^uint32_t(k)*0xC2B2AE3Du)>>20;}
    int open(int k,int x,int y)const{
        const int name=y*32+k;uint32_t p=page(k,x,y);for(;slot[p]>=0;p=(p+1)%book)if(tx[p]==x&&ty[p]==name)return slot[p];
        if(pages>book/2){std::fill_n(slot.get(),book,-1);pages=0;p=page(k,x,y);}
        const int s=Store::all().get(m,{m.c_.x==float(ephemeris::polar.x)?1:-1,k,bx[k]+x,by[k]+y,time},turn());tx[p]=x;ty[p]=name;slot[p]=s;++pages;return s;
    }
    // The tile under these spots at level k, and the cells from its corner.
    I tile(I k,F x,F y,Mask live,F& u,F& v)const{
        const F s=pick(inv,k);u=x*s+pick(fu,k);v=y*s+pick(fv,k);const F i=floorF(u*(1.f/cells)),j=floorF(v*(1.f/cells));u=lo(cells-.001f,hi(0.f,u-i*float(cells)));v=lo(cells-.001f,hi(0.f,v-j*float(cells)));
        const I a=toI(i),b=toI(j),name=addi(_mm512_slli_epi32(b,5),k),p=_mm512_srli_epi32(xori(xori(muli(a,int(0x9E3779B1u)),muli(b,int(0x85EBCA77u))),muli(k,int(0xC2B2AE3Du))),20);
        const I one=ivec(__builtin_ctz(live|0x10000));const auto first=[&](I w){return _mm512_permutexvar_epi32(one,w);};
        if(!(live&Mask(~(_mm512_cmpeq_epi32_mask(a,first(a))&_mm512_cmpeq_epi32_mask(name,first(name)))))){const auto lane=[&](I w){return _mm_cvtsi128_si32(_mm512_castsi512_si128(first(w)));};return ivec(live?open(lane(k),lane(a),lane(b)):0);}
        I s_=_mm512_mask_i32gather_epi32(ivec(-1),live,p,slot.get(),4);
        Mask lack=live&Mask(~(_mm512_mask_cmpge_epi32_mask(live,s_,ivec(0))&_mm512_mask_cmpeq_epi32_mask(live,_mm512_mask_i32gather_epi32(ivec(0),live,p,tx.get(),4),a)&_mm512_mask_cmpeq_epi32_mask(live,_mm512_mask_i32gather_epi32(ivec(0),live,p,ty.get(),4),name)));
        if(__builtin_expect(lack,0)){alignas(64) int q[16],x_[16],y_[16],k_[16];_mm512_store_si512(q,s_);_mm512_store_si512(x_,a);_mm512_store_si512(y_,b);_mm512_store_si512(k_,k);
            for(int e=0;e<16;++e)if(lack>>e&1){q[e]=0;for(int o=0;o<e;++o)if((lack>>o&1)&&x_[o]==x_[e]&&y_[o]==y_[e]&&k_[o]==k_[e]){q[e]=q[o];goto next;}q[e]=open(k_[e],x_[e],y_[e]);next:;}
            s_=_mm512_load_si512(q);}
        return s_;
    }
    struct Spot {I at;F u,v;};
    Spot spot(I k,F x,F y,Mask live)const{F u,v;const I s=tile(k,x,y,live,u,v);const F i=floorF(u),j=floorF(v);return {addi(muli(s,area),toI(j*float(pitch)+i)),u-i,v-j};}
    static F four(const Spot& c,Mask live){const float* H=Store::all().height;const auto g=[&](int o){return F(_mm512_mask_i32gather_ps(_mm512_setzero_ps(),live,c.at,H+o,4));};return mix(mix(g(0),g(1),c.u),mix(g(pitch),g(pitch+1),c.u),c.v);}
    static I level(F width,F& share){const F q=hi(1.f,lo(width*float(1/finest),float(1<<(levels-2))));share=F(_mm512_getmant_ps(q.v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_zero))-1.f;return toI(F(_mm512_getexp_ps(q.v)));}
    F height(F x,F y,F width,Mask live)const{F share;const I k=level(width,share);return mix(four(spot(k,x,y,live),live),four(spot(addi(k,ivec(1)),x,y,live),live),share);}
    // How steep the ice rises over these cells, and which way.
    void climb(F x,F y,F width,Mask live,F& gx,F& gy)const{F share;const I k=level(width,share);const float* H=Store::all().height;gx=gy=F(0);
        for(int side=0;side<2;++side){const I l=addi(k,ivec(side));const Spot c=spot(l,x,y,live);const auto g=[&](int o){return F(_mm512_mask_i32gather_ps(_mm512_setzero_ps(),live,c.at,H+o,4));};const F a=g(0),b=g(1),e=g(pitch),f=g(pitch+1),part=(side?share:1-share)*pick(inv,l);gx=gx+part*mix(b-a,f-e,c.v);gy=gy+part*mix(e-a,f-b,c.u);}}
    // Blocks to step over, by rungs: 1 is 8 cells of a level, 2 is 64, 3 and 4 are 64 cells of the third and sixth level above.
    // A cell of level 13 is 33 metres wide: the smallest iceberg fills one. Wider cells could miss it, so no block is made of them before the picture itself is.
    static I over(I k,I rung){return _mm512_min_epi32(_mm512_max_epi32(k,ivec(13)),addi(k,muli(_mm512_max_epi32(ivec(0),addi(rung,ivec(-2))),3)));}
    // Highest ice in the block of a spot, and metres to its border on the way (gx, gy). Wide cells have lost what is small: that much is added.
    F highest(I k,I rung,F x,F y,F gx,F gy,Mask live,F& leave)const{
        const I lv=over(k,rung);F u,v;const I s=muli(tile(lv,x,y,live,u,v),tops);const Mask eight=_mm512_cmple_epi32_mask(rung,ivec(1));const F n=sel(eight,F(8),F(64)),i=floorF(u/n),j=floorF(v/n),a=u-i*n,b=v-j*n,sc=pick(inv,lv);
        leave=lo(sel(gx>0.f,n-a,a)/hi(1.e-9f,absF(gx)*sc),sel(gy>0.f,n-b,b)/hi(1.e-9f,absF(gy)*sc));
        const F top=_mm512_mask_i32gather_ps(_mm512_setzero_ps(),live,addi(s,toI(sel(eight,j*8.f+i,F(64)))),Store::all().top,4),S=pick(wide,lv);
        const F lost=sel(S<.036f,F(.01f),sel(S<.16f,F(.06f),sel(S<.8f,F(.30f),sel(S<2.5f,F(.45f),F(1.3f))))),full=hi(top+lost,mask(F(Pack+.1f),S>5.f));
        return sel(_mm512_cmpge_epi32_mask(rung,ivec(3))&(top>1.e-4f),full,top);
    }
};
// The ice of one strip, and where the rays of a packet meet it.
struct Scene {
    const View& v;Turn turn;std::vector<std::unique_ptr<const Sheet>> sheets;
    struct Met {Mask use=0,found=0;F spot,H,X,Y,cover,high,gx,gy,thin,wall,blue,edge,dirt,crust,bared,tone,foot,cliff,broad,steep,fx,fy,nx,ny,wide;};      // wide: of the cells a ray meets, finer ones are not asked for
    explicit Scene(const View& q):v(q){for(const Field& f:v.maps)sheets.push_back(std::make_unique<const Sheet>(f.m,v.clock,turn));}
    Scene(const Scene&)=delete;
    // Pixels a cell may be wide: a ray that comes in flat is long on the ice.
    static constexpr float NEAR=.12f;      // metres a pixel is wide: the side of a floe is then 4 pixels high, and the steps of the cells are hard to see
    static F flat_(F fall){return hi(1.5f,.6f+.4f*lo(6.f,1/hi(.05f,F(0)-fall)));}
    // `depth`: how far each ray is free, in the picture's unit.
    bool meet(size_t which,V d,F width,F depth,Met& to)const{
        const Field& field=v.maps[which];const Map& m=field.m;const Start& begin=v.starts[which];const Sheet& sheet=*sheets[which];to.use=0;
        const F L=float(m.l),R=float(m.R),alt=float(m.alt),mu=dot(d,V(m.n_)),seen=depth*1.e6f;
        const auto down=[&](F top){      // first distance at which the ray is `top` over the sea, coming from above
            const F b=L*mu,c=(alt-top)*(L+R+top),q=b*b-c;return sel((q>0.f)&(b<0.f),c/(-b+sqrtF(q)),F(1.e12f));};
        const float top=float(m.shelf>0?130.f+1.55f*std::sqrt(1.6f*m.shelf):60.);
        F t=sel(F(alt)>F(top),down(top),F(.05f)),sea=down(0.f),limit=seen,H,X,Y;{F h,x,y;m.at(d,lo(seen,1.e7f),h,x,y);limit=sel((h<2.6f)&(sea<1.e11f)&(sea<seen*3.f+400.f),hi(seen,sea*1.0001f+1.f),seen);}      // the crest of a swell does not stand above the ice: ice lies on the water and stills it
        Mask alive=(t<limit)&(t<1.e11f)&(t<8.e6f+F(alt)*4.f);if(!any(alive))return false;
        const F end=lo(lo(sea,limit),1.e7f);const float eye=std::sqrt(float(m.X0)*float(m.X0)+float(m.Y0)*float(m.Y0));
        {   // Outside the cold part of the sea nothing is asked; nor where no ice begins, none ends and no shelf lies between.
            m.at(d,end,H,X,Y);const F r1=sqrtF(sq(X+float(m.X0))+sq(Y+float(m.Y0)));alive=alive&((r1<float(m.edge)*1.02f)|(F(eye)<float(m.edge)*1.02f));if(!any(alive))return false;
            const Mask within=end<20000.f;F c=begin.share(X,Y);if(any(alive&no(within)))c=sel(within,c,today(v,field,d,end));
            F here=begin.c;if(any(alive&no(t<.06f)))here=sel(t<.06f,here,today(v,field,d,t));F x,y;m.at(d,t,H,x,y);const F r0=sqrtF(sq(x+float(m.X0))+sq(y+float(m.Y0)));alive=alive&((c>.002f)|(here>.002f)|(lo(r0,r1)<float(m.shelf)*1.5f+30000.f));if(!any(alive))return false;}
        // On through the air to the border of the block, or down to its highest ice; inside a block of eight from cell to cell.
        F hit=0,last=t,gapA=1,gapB=-1,gx,gy,fall;Mask found=0;m.at(d,t,H,X,Y);{F h,x,y;const F e=hi(.5f,t*.001f);m.at(d,t+e,h,x,y);gx=(x-X)/e;gy=(y-Y)/e;fall=(h-H)/e;}
        const Mask asked=alive;const F brink=sea-hi(sea*2.e-6f,.012f/hi(.02f,F(0)-mu-sea/R));      // a finger over the water: no floe is lower
        I rung=ivec(4);F share;
        for(int i=0;i<300&&any(alive);++i){
            const I k=Sheet::level(t*width*flat_(fall),share);const Mask in=alive&_mm512_cmple_epi32_mask(rung,ivec(0));const F s=Sheet::pick(sheet.wide,k);
            F leave;const F high=sheet.highest(k,_mm512_max_epi32(rung,ivec(1)),X,Y,gx,gy,alive,leave);const Mask clear=alive&no(in)&(H>high);
            // Over the block: on to its border, or down to its highest ice. Else into smaller blocks, and from cell to cell in the smallest.
            const F drop=sel(fall<0.f,(H-high)/hi(1.e-6f,F(0)-fall),F(1.e12f))+.1f*s;F leap=mask(lo(leave+.02f*s,drop),clear),gap=H-high;const Mask out=clear&(leave<drop);
            Mask up=out,lower=(alive&no(in|clear))|(clear&no(out));
            if(any(in)){const F g=Sheet::four(sheet.spot(k,X,Y,in),in);gap=sel(in,H-g,gap);const Mask under=in&(gap<0.f);gapB=sel(under,gap,gapB);hit=sel(under,t,hit);found|=under;alive&=~under;
                const F step=hi(s*.9f/hi(.05f,sqrtF(sq(gx)+sq(gy))),gap/hi(.3f,.7f-fall));const Mask gone=in&(step>leave);leap=sel(in,lo(step,leave+.02f*s),leap);up|=gone;}
            rung=_mm512_mask_add_epi32(rung,up,rung,ivec(1));rung=_mm512_mask_sub_epi32(rung,lower,rung,ivec(1));rung=_mm512_max_epi32(ivec(0),_mm512_min_epi32(ivec(4),rung));
            const Mask go=alive&(leap>0.f);if(!any(go))continue;
            gapA=sel(go,gap,gapA);last=sel(go,t,last);const F next=sel(t<brink,lo(t+leap,brink),t+leap);t=sel(go,next,t);
            alive&=~((t>limit)|(t>sea)|((fall>0.f)&(H>top)));if(!any(alive))break;
            F h,x,y;m.at(d,t,h,x,y);const F e=1/hi(1.e-3f,t-last);const Mask turn=go&(t-last>.01f*t);gx=sel(turn,(x-X)*e,gx);gy=sel(turn,(y-Y)*e,gy);fall=sel(turn,(h-H)*e,fall);H=h;X=x;Y=y;
        }
        const Mask flat=asked&(sea<limit*1.0001f+2.f)&(sea<1.e11f);F spot=sea;
        // Four halvings place a spot well on ice that rises gently. A step of metres takes more, else the spot lies behind its edge.
        if(any(found)){F a=last,b=hit,fa=hi(1.e-4f,gapA),fb=gapB;for(int i=0;i<10&&(i<4||any(found&(fa-fb>2.f)));++i){const F mid=a+(b-a)*sel(fa-fb>2.f,F(.5f),lo(.92f,hi(.08f,fa/hi(1.e-5f,fa-fb))));m.at(d,mid,H,X,Y);const F g=H-sheet.height(X,Y,mid*width*flat_(fall),found);const Mask in=g<0.f;b=sel(in,mid,b);fb=sel(in,g,fb);a=sel(in,a,mid);fa=sel(in,fa,g);}
            spot=sel(found,a+(b-a)*sat(fa/hi(1.e-5f,fa-fb)),spot);}
        const Mask use=found|flat;if(!any(use))return false;
        m.at(d,spot,H,X,Y);F px=spot*width;const F cosine=sat(-dot(d,V(m.n_))+spot/R),foot=px/hi(.10f,cosine);F broad=mix(px,lo(foot,px*6.f),.4f),steep=0;
        // A wall is one cell thin: what it is made of stands just behind it, straight up its slope. It meets the ray squarely, however flat that comes in, and its light is asked for just in front (fx, fy). With water there it is the side of a floe.
        const F wide=px*flat_(fall);F Xi=X,Yi=Y,fx=X,fy=Y,nx=0,ny=0,tilt=1;Mask side=0,keen=0;Ice own;F ex,ey;if(any(found)){F cx,cy;sheet.climb(X,Y,wide,found,cx,cy);const F slope=sqrtF(sq(cx)+sq(cy));Mask maybe=found&((slope>.12f)|((H<.25f)&(slope>.01f)));
            // A cell is some pixels wide, so near by the side of a floe would show the grid as teeth. There the ray asks the rules themselves: for the spot, within two cells of where the tiles have it, and for all that stands there.
            keen=maybe&(px<NEAR)&(H<Pack);if(any(keen)){F w,q,away;const F c=begin.share(X,Y);const F berg=field.tall(X,Y,c,px,w,q,&away);keen=keen&(berg<.01f)&(away>8.f*wide);}
            if(any(keen)){const F c=begin.share(X,Y);const auto over=[&](F at){F h,x,y;m.at(d,at,h,x,y);return h-field.at(x,y,c,at*width,false,Field::Heights).high;};
                const F reach=2.f*wide/hi(.10f,sqrtF(sq(gx)+sq(gy)));F a=hi(spot-reach,F(.05f)),b=a,fa=over(a),fb=fa;const Mask deep=keen&(fa<0.f);if(any(deep)){const F back=hi(a-2.f*reach,F(.04f));b=sel(deep,a,b);a=sel(deep,back,a);fa=sel(deep,over(back),fa);}
                Mask got=deep;const F from=sel(deep,b,a);for(int i=1;i<=6&&any(keen&no(got));++i){const F at=from+reach*(float(i)/3.f),g=over(at);const Mask now=keen&no(got)&(g<0.f),free=keen&no(got|now);b=sel(now,at,b);fb=sel(now,g,fb);a=sel(free,at,a);fa=sel(free,g,fa);got|=now;}
                for(int i=0;i<5&&any(got);++i){const F at=a+(b-a)*sel(fa-fb<(b-a)*1.5f,lo(.92f,hi(.08f,fa/hi(1.e-5f,fa-fb))),F(.5f)),g=over(at);const Mask in=g<0.f;b=sel(in,at,b);fb=sel(in,g,fb);a=sel(in,a,at);fa=sel(in,fa,g);}
                spot=sel(got,sel(fa-fb<(b-a)*3.f+.02f,a+(b-a)*sat(fa/hi(1.e-5f,fa-fb)),b),spot);m.at(d,spot,H,X,Y);px=spot*width;      // on a steep side always just behind its face, or neighbours would see now its foot and now its top. A ray that meets nothing there keeps the spot of the tiles
                const F e=hi(broad*.8f,F(.011f));own=field.at(X,Y,c,broad,false,Field::All);ex=lo(7.f,hi(-7.f,(field.at(X+e,Y,c,broad,false,Field::Heights).high-own.high)/e));ey=lo(7.f,hi(-7.f,(field.at(X,Y+e,c,broad,false,Field::Heights).high-own.high)/e));maybe=maybe&no(keen);}
            Xi=fx=X;Yi=fy=Y;if(any(maybe)){
            const F one=wide/hi(1.e-6f,slope),x=X+cx*one*2.5f,y=Y+cy*one*2.5f,rise=sheet.height(x,y,wide,maybe)-H;
            // What lies right at the edge above a drop is top: all ice, not the mean of ice and water, level, and lit as the top is.
            fx=X-cx*one*2.5f;fy=Y-cy*one*2.5f;const F front=sheet.height(fx,fy,wide,maybe),whole=H+hi(0.f,rise)-front;const Mask wet=front<lo(.05f,.2f*(H+hi(0.f,rise))),brim=maybe&(wet|(H-front>2.f)),wall=maybe&(rise>sel(brim,px*.25f+.02f,px+.1f)),ledge=brim&no(wall),in=wall|ledge;
            side=wall&wet;tilt=sel(ledge&(H>2.f),F(0),F(1));H=sel(ledge,H+hi(0.f,rise),H);fx=sel(wall,fx,sel(ledge,x,X));fy=sel(wall,fy,sel(ledge,y,Y));Xi=sel(in,x,X);Yi=sel(in,y,Y);steep=mask(hi(mask(F(1),side),smooth(.6f,1.2f,whole/px)*smooth(4.f,8.f,whole)),wall);
            // Which way a wall looks. Cells tell it too roughly for a high one, so its edge is asked itself.
            if(any(wall)){const Mask high=wall&(whole>2.f);if(any(high)){const F c=begin.share(X,Y);const auto edge=[&](float ex,float ey){F w,q,d;field.tall(X+ex,Y+ey,c,F(.5f),w,q,nullptr,&d);return d;};cx=sel(high,edge(3,0)-edge(-3,0),cx);cy=sel(high,edge(0,3)-edge(0,-3),cy);}
                const F to=1/hi(1.e-6f,sqrtF(sq(cx)+sq(cy)));nx=mask(F(0)-cx*to,wall);ny=mask(F(0)-cy*to,wall);
                const F beyond=hi(wide*2.5f,F(6.5f));fx=sel(high,X+nx*beyond,fx);fy=sel(high,Y+ny*beyond,fy);}}}
        F sum[15];for(auto& q:sum)q=F(0);const I k=Sheet::level(broad,share);const float* hs=Store::all().height;const int* ws=reinterpret_cast<const int*>(Store::all().paint);
        for(int side=0;side<2;++side){const auto c=sheet.spot(addi(k,ivec(side)),Xi,Yi,use);const F part=side?share:1-share,w[4]={(1-c.u)*(1-c.v)*part,c.u*(1-c.v)*part,(1-c.u)*c.v*part,c.u*c.v*part};
            for(int q=0;q<4;++q){const int o=(q&1)+(q>>1)*pitch;sum[0]=sum[0]+w[q]*F(_mm512_mask_i32gather_ps(_mm512_setzero_ps(),use,c.at,hs+o,4));const I at=_mm512_slli_epi32(c.at,2);
                const auto word=[&](int i){return _mm512_mask_i32gather_epi32(_mm512_setzero_si512(),use,at,ws+o*words+i,4);};const I a=word(0),b=word(1),e=word(2),g=word(3);
                sum[1]=sum[1]+w[q]*toF(_mm512_srai_epi32(_mm512_slli_epi32(a,16),16));sum[2]=sum[2]+w[q]*toF(_mm512_srai_epi32(a,16));
                for(int i=0;i<4;++i){sum[3+i]=sum[3+i]+w[q]*byteAt(b,8*i);sum[7+i]=sum[7+i]+w[q]*byteAt(e,8*i);sum[11+i]=sum[11+i]+w[q]*byteAt(g,8*i);}}}
        // Near by, a ray that reached the water beside a floe shows water: only from afar is a pixel part floe, part water.
        to={use,found,spot,H,X,Y,sel(found,sel(H>2.f,F(1),sum[3]),sum[3]*smooth(.05f,.40f,px)),sum[0],sum[1]*tilt*(1.f/4096),sum[2]*tilt*(1.f/4096),sum[4],sum[5],sum[6],sel(side,F(.1f),sum[7]*1.7f-.5f),sum[8],mix(sum[9],sum[14],smooth(.8f,.2f,px)),sum[10]*smooth(.8f,.2f,px),sum[11],sum[12],sum[13],broad,steep,fx,fy,nx,ny,wide};
        if(any(keen)){const auto say=[&](F& was,F is){was=sel(keen,is,was);};say(to.cover,own.cover);say(to.high,own.high);say(to.gx,ex);say(to.gy,ey);say(to.thin,own.thin);say(to.wall,own.wall);say(to.edge,own.edge);say(to.foot,F(0));say(to.cliff,F(0));}
        return true;
    }
    template<class Eclipse> void light(size_t which,const Met& q,V d,F width,V& color,F& depth,const Eclipse* eclipse,float seconds)const{
        const Field& field=v.maps[which];const Map& m=field.m;const Sheet& sheet=*sheets[which];const float L=float(m.l);const F H=q.H,X=q.X,Y=q.Y,spot=q.spot,px=spot*width;
        const F cover=mask(hi(q.cover+(1-q.cover)*q.thin*.86f,q.foot),q.use);const Mask use=cover>.002f;if(!any(use))return;
        const V up=norm(V(m.n_)*L+d*spot),east=norm(V(m.a_)-up*dot(V(m.a_),up)),north=norm(cross(V(m.c_),V(m.a_))-up*dot(cross(V(m.c_),V(m.a_)),up));
        const F calm=smooth(2500.f,250.f,px)*sel(q.thin>.5f,F(.1f),F(1));V n=norm(up-(east*q.gx+north*q.gy)*calm);
        const F struck=mask(hi(q.steep,smooth(0.f,1.f,(q.high-H-.10f-px)*(1/(.20f+1.2f*px)))),q.found);if(any(struck>.01f)){const V look=d-up*dot(d,up);n=norm(n+(up*.18f-look*(1/sqrtF(hi(1.e-4f,dot(look,look))))-n)*struck);}
        // Broken ice is rough and frosted, never a polished pane.
        {const F rough=smooth(.08f,.30f,1-dot(n,up))*smooth(.06f,.012f,px)*smooth(1.1f,.5f,q.edge);if(any(use&(rough>.01f)))n=norm(n+(east*(.34f*wave(field.tongue2,X+.4f*H,Y,87)+.30f*wave(field.crest,X,Y+.6f*H,88))+north*(.34f*wave(field.tongue2,X,Y-.5f*H,89)+.30f*wave(field.crest,X-.7f*H,Y,90)))*rough);}
        // Shade of ridges, bergs and cliffs on the ice: along the way to the sun, over the same heights.
        const V sun=key();const F rise=dot(up,sun);F lit=1;const Mask sunny=use&(rise>-.02f)&(px<40.f);
        if(any(sunny)){const F sx=dot(sun,east),sy=dot(sun,north);F s=hi(.25f,px*2.f);
            for(int i=0;i<8;++i){const F z=H+.04f+s*rise;const Mask low=sunny&(z<Pack);if(!any(low))break;F share;const F ph=hi(q.wide,s*.05f),g=Sheet::four(sheet.spot(Sheet::level(ph,share),q.fx+sx*s,q.fy+sy*s,low),low);lit=sel(low,lo(lit,sat(.5f+(z-g)/(.02f+s*.03f))),lit);s=s*2.f;}
            // Bergs and cliffs throw their shade far: blocks with nothing over 7 metres, or lying wholly under the edge of the sun, are stepped over.
            F far=hi(1.f,px*2.f);Mask open=sunny;I rung=ivec(4);for(int i=0;i<320;++i){open&=(H+far*hi(rise,0.f)<140.f)&(lit>.01f)&(far<6000.f);if(!any(open))break;
                const F z=H+.04f+far*rise,x=q.fx+sx*far,y=q.fy+sy*far,soft=.3f+far*.012f;F share,leave;const I k=Sheet::level(hi(1.05f,hi(px,far*.02f)),share);const Mask in=open&_mm512_cmple_epi32_mask(rung,ivec(0));
                const F high=sheet.highest(k,_mm512_max_epi32(rung,ivec(1)),x,y,sx,sy,open,leave),wide=Sheet::pick(sheet.wide,k);const Mask clear=open&no(in)&((z>high+.5f*soft)|(high<7.f));F step=mask(leave+.05f*wide,clear);
                if(any(in)){const F g=Sheet::four(sheet.spot(k,x,y,in),in);lit=sel(in&(g>6.f),lo(lit,sat(.5f+(z-g)/soft)),lit);step=sel(in,1.5f*wide,step);}
                rung=_mm512_mask_add_epi32(rung,clear|(in&(leave<step)),rung,ivec(1));rung=_mm512_mask_sub_epi32(rung,open&no(clear|in),rung,ivec(1));rung=_mm512_max_epi32(ivec(0),_mm512_min_epi32(ivec(4),rung));far=far+step;}
            lit=sel(sunny,mix(F(1),lit,smooth(40.f,15.f,px)),F(1));}
        // The engine's one light field: both suns after air, cloud and the shadow of other planets, sky and ground. Night and eclipse come with it.
        static thread_local foliage::Field air;air.at(up,hi(7790.f,lo(400.f,H)+7790.f),seconds,eclipse,px);const V beam=air.primary?air.keyLight*smooth(-.007f,.009f,rise):V(0.f),second=air.warm?air.red:V(0.f);const F rise2=dot(up,peri::sunlight()),facing2=sat(dot(n,peri::sunlight()))*smooth(-.007f,.009f,rise2);
        // Its normal is turned to the eye for the look of a wall, but the sun meets it as it stands.
        const F slant=sel(q.found&(sq(q.nx)+sq(q.ny)>.5f),q.nx*dot(sun,east)+q.ny*dot(sun,north),dot(n,sun));lit=lit*mix(F(1),smooth(-.05f,.10f,slant),q.steep);      // a wall that looks away from the sun is in its own shade up to its brim
        const F dir=sat(slant)*lit,wrap=sat(.5f*slant+.5f)*lit*.16f;
        const F side=sat(1-dot(n,up)*1.25f),blue=sat(q.blue*.75f+side*.42f+q.wall*.25f);
        V white(.765f,.800f,.835f),deep(.22f,.46f,.58f),young(.115f,.150f,.170f);V base=mix(white,deep,blue*sel(px<25.f,F(1),F(.35f)));base=base*(1-.07f*sat(1-q.high))*(.9f+.2f*q.tone);
        const F newIce=sat(q.thin*(1-q.cover));base=mix(base,young,newIce);
        // Broken sides: clear and cloudy bands, the foot dark and wet from the swell, a blue rim in the cracks. Old floes carry dust and are grey-yellow in patches.
        const F near=smooth(.8f,.15f,px),walls=smooth(.10f,.34f,1-dot(n,up))*near*hi(smooth(.9f,.35f,q.edge),q.wall);if(any(walls>.01f)){const F sway=wave(field.ripple,X,Y,73),depth_=sat(H*1.35f+.12f*sway),thick=wave(field.bands,X,Y,74,4.3f*H,-2.9f*H),thin=wave(field.bands,X,Y,78,(17.f*H+1.2f*sway),(-11.f*H))*smooth(.09f,.02f,px);
            V ice=mix(V(.13f,.33f,.42f),V(.56f,.70f,.76f),sat(.02f+.72f*depth_+.42f*thick*(.45f+.55f*sway)+.16f*thin));
            const F drip=wave(field.sides,X,Y,79)*smooth(.045f,.015f,px),hang=smooth(.0f,.22f,H-(.62f*lo(1.f,q.high*1.2f+.3f)-.30f*sat(drip*1.6f)-.05f*sway));ice=mix(ice,V(.66f,.76f,.82f),hang*.55f);
            const F line=.09f+.035f*sway+.02f*thin,wet=smooth(.05f,-.015f,H-line),salt=smooth(.05f,0.f,absF(H-line-.055f))*.30f;ice=mix(ice,V(.74f,.80f,.82f),salt)*(V(1.f)-V(.66f,.52f,.45f)*wet);
            base=mix(base,ice,walls*.93f);}
        const F rimmed=smooth(.55f,.05f,q.edge)*smooth(-.4f,0.f,q.edge)*near*(1-walls);base=mix(base,V(.42f,.58f,.65f),.65f*rimmed);
        const F cliff=q.cliff*smooth(.10f,.42f,side)*.85f;if(any(cliff>.001f))base=mix(base,mix(V(.30f,.55f,.66f),V(.60f,.75f,.81f),sat(.55f+.6f*wave(field.bands,X,Y,77,.21f*H,-.13f*H))),cliff);
        const V grime=V(1.f)-V(.20f,.225f,.29f)*q.dirt;base=base*grime;
        const F below=q.foot*(1-q.cover)*(1/hi(.02f,cover));base=mix(base,V(.095f,.27f,.32f),sat(below*1.5f));
        const F slope=sat(.5f+.5f*dot(n,up));const V thrown=white*(beam*sat(rise)+second*sat(rise2)+air.up)*(1-slope),dome=foliage::positive(air.ambient(n)-air.down*(1-slope))+thrown;      // thrown: what the snow round about gives back to walls
        V light=beam*(dir+wrap)+second*facing2+dome;
        const V half=norm(sun-d);const F gloss=(.10f*blue+.35f*newIce)*sq(sq(sq(sq(sat(dot(n,half))))))*lit;
        V energy=skylight::positive(base*light+beam*gloss+beam*V(.02f,.06f,.08f)*(side*sat(dot(-d,sun))*lit));
        // Snow by the engine's own snow formula, with the numbers of ac1f's common rule (firn::cover, PERI_CIV_SNOWLIGHT): warm towards a low sun, blue in the shade.
        const F glance=sat(-dot(n,d)),soft=F(.04f),enter=sat(.5f*(slant+sqrtF(sq(slant)+soft*sat(1.f-sq(slant))+.0015f))),leave=sqrtF(sat(sq(glance)+.03f));
        const firn::Path way=firn::optical(firn::angle(dot(d,sun)),enter,leave);const F grain=(16.f*1.6f/(9.f*.16f))*(.000095f+.001345f*sq(F(.12f+.42f*.25f)));
        const V drifts=firn::tint(grain*sq(way.escape),F(.03f))*beam*(way.direct*lit)+firn::tint(grain,F(.03f))*(dome+second*facing2);
        const V glaze=(V(1.f)-V(.45f,.34f,.25f)*q.crust)*(V(1.f)-V(.36f,.17f,.09f)*q.bared);      // hard glazed crust between the drifts: darker and bluer than fresh snow
        V spark(0.f);{const Mask close=use&(px<.012f)&(lit>.05f);if(any(close)){const Grid& g=field.crest;const F gx_=(X*g.inv+g.fx)*15.f,gy_=(Y*g.inv+g.fy)*15.f,ix=floorF(gx_),iy=floorF(gy_);const I k=addi(muli(toI(ix),pitchX),muli(toI(iy),pitchY));const V tiny=norm(n+east*(.75f*corner(k))+north*(.75f*corner(addi(k,ivec(0x71a65439)))));const F hit_=smooth(.9980f,.9998f,dot(tiny,norm(sun-d))),dot_=smooth(.42f,.10f,sqrtF(sq(gx_-ix-.5f)+sq(gy_-iy-.5f)));spark=beam*mask(hit_*dot_*lit*smooth(.009f,.002f,px)*1.8f,close);}}
        const F bareIce=sat(blue*1.15f+newIce+walls+rimmed+below*1.5f+cliff);energy=mix(drifts*glaze*grime*(.94f+.06f*sat(q.high))+spark,energy,bareIce);
        const F alpha=sat(cover);const Mask take=use;color=sel(take,skylight::display(skylight::positive(mix(skylight::energy(color),energy,alpha))),color);depth=sel(take&(alpha>.5f),spot*1.e-6f,depth);
    }
    // What a packet knows of the ice already.
    struct Held {Met met[2];Mask ice[2]{};F depth;bool asked=false,done=false;};
    // Ice over the whole packet hides the water under it: then nobody asks for that water's light.
    template<class Eclipse> bool covers(V d,F width,F limit,V& color,F& depth,const Eclipse* eclipse,float seconds,Held& held)const
#ifdef PART_ROCKS
    {
        held.asked=true;held.depth=limit;for(size_t i=0;i<sheets.size();++i){Met& q=held.met[i];held.ice[i]=meet(i,d,width,limit,q)?q.use:Mask(0);if(all(held.ice[i]&(q.cover>.997f))){color=V(0);depth=limit;light(i,q,d,width,color,depth,eclipse,seconds);held.done=true;return true;}}
        return false;
    }
#else
    ;
#endif
    template<class Eclipse> void draw(V d,F width,V& color,F& depth,const Eclipse* eclipse,float seconds,Held& held)const
#ifdef PART_ROCKS
    {
        if(held.done)return;
        const bool same=held.asked&&_mm512_cmpeq_epi32_mask(_mm512_castps_si512(held.depth.v),_mm512_castps_si512(depth.v))==0xffff;
        for(size_t i=0;i<sheets.size();++i){Met& q=held.met[i];if(same?held.ice[i]!=0:meet(i,d,width,depth,q))light(i,q,d,width,color,depth,eclipse,seconds);}
    }
#else
    ;
#endif
};
}
