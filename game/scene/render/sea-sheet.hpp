#pragma once
#include "footprint.hpp"
#include <array>
#include <atomic>
#include <cstring>
#include <memory>
#include <mutex>
#include <vector>
// The wind sea of the open water, worked out as a surface and not as a pattern. Four squares of water, each with the waves of one range of lengths:
// thousands of single waves with the energy and the spread of course that wind gives them, each travelling at its own speed. A square repeats without a seam.
// Every square is kept at all widths up to its own, as true means. What a pixel cannot resolve is taken from the slopes and handed to the glint as roughness, and
// foam becomes its mean share. So the same water is seen at the surface and from space.
// All follows from the time alone, so every VM makes the same water.
namespace peri::geo::seasheet {
constexpr int N=256,LEVELS=9,BANDS=4,COURSES=16;
constexpr double tau=6.283185307179586;
struct Range {float span,longest,shortest,spread;};      // metres; spread: how closely the waves keep to the course of the wind
inline constexpr Range ranges[BANDS]={{409.f,34.f,9.f,20.f},{97.f,9.f,2.3f,8.f},{23.f,2.3f,.55f,8.f},{5.3f,.55f,.12f,3.f}};
constexpr int levelStart(int l){int at=0;for(int i=0;i<l;i++)at+=(N>>i)*(N>>i);return at;}
constexpr int CELLS=levelStart(LEVELS);
// Whole numbers of 16 bits, two in a word: slope along and across the wind; height and foam. In units in which the mean square slope of a square is one.
constexpr float slopeStep=1.f/4096.f,otherStep=1.f/5200.f;
struct Square {
    std::vector<uint32_t> slope,other;
    // Slopes at opposite sides of a crest cancel in the mean, but both
    // scatter light. Keep their second moment in packed slope units until
    // the complete footprint, including grazing taps, has been integrated.
    using Coarser=footprint::Parents<N>;
    std::vector<float> energy;
    void finish(){
        energy.resize(Coarser::count);
        Coarser::build(energy.data(),[&](int x,int y){
            const auto v=slope[x+y*N];
            const float a=float(int16_t(v)),b=float(int16_t(v>>16));
            return a*a+b*b;
        });
    }
    float lost[LEVELS],known[LEVELS];      // share of the slope power that a level no longer shows; share of the foam pattern that it still shows
    float tall=0;                          // metres of height for one unit
};
// 16 cells of two images as pairs of whole numbers, and an image at half the width: means of four cells.
inline void whole(const float* low,const float* high,uint32_t* to,int count,float step){
    const F per(1.f/step);const auto of=[&](const float* p,__mmask16 k){return _mm512_cvtps_epi32(hi(-32767.f,lo(32767.f,F(_mm512_maskz_loadu_ps(k,p))*per)).v);};
    for(int i=0;i<count;i+=16){
        const __mmask16 k=count-i<16?__mmask16((1u<<(count-i))-1u):__mmask16(0xffff);
        _mm512_mask_storeu_epi32(to+i,k,_mm512_or_si512(_mm512_and_si512(of(low+i,k),ivec(0xffff)),_mm512_slli_epi32(of(high+i,k),16)));
    }
}
inline void halve(float* p,int n){
    alignas(64) static constexpr int even[16]={0,2,4,6,8,10,12,14,16,18,20,22,24,26,28,30},odd[16]={1,3,5,7,9,11,13,15,17,19,21,23,25,27,29,31};
    const int h=n/2;for(int y=0;y<h;y++){
        const float *a=p+2*y*n,*b=a+n;float* to=p+y*h;int x=0;
        for(;x+16<=h;x+=16){
            const F a0=_mm512_loadu_ps(a+2*x),a1=_mm512_loadu_ps(a+2*x+16),b0=_mm512_loadu_ps(b+2*x),b1=_mm512_loadu_ps(b+2*x+16);const I e=_mm512_load_si512(even),o=_mm512_load_si512(odd);
            const F mean=footprint::mean(F(_mm512_permutex2var_ps(a0.v,e,a1.v)),F(_mm512_permutex2var_ps(a0.v,o,a1.v)),
                                         F(_mm512_permutex2var_ps(b0.v,e,b1.v)),F(_mm512_permutex2var_ps(b0.v,o,b1.v)));
            _mm512_storeu_ps(to+x,mean.v);
        }
        for(;x<h;x++)to[x]=footprint::mean(a[2*x],a[2*x+1],b[2*x],b[2*x+1]);
    }
}
inline double power(const float* p,int count){double sum=0;int i=0;for(;i+256<=count;i+=256){F part(0.f);for(int k=0;k<256;k+=16)part=part+sq(F(_mm512_loadu_ps(p+i+k)));sum+=_mm512_reduce_add_ps(part.v);}for(;i<count;i++)sum+=double(p[i])*p[i];return sum;}
inline float cellRandom(uint32_t a){a^=a>>16;a*=0x7feb352du;a^=a>>15;a*=0x846ca68bu;a^=a>>16;return (float(a>>8)+.5f)*0x1p-24f;}
inline double quantile(double p){      // of the normal distribution, Acklam's rational form
    static const double a[]={-39.69683028665376,220.9460984245205,-275.9285104469687,138.3577518672690,-30.66479806614716,2.506628277459239},b[]={-54.47609879822406,161.5858368580409,-155.6989798598866,66.80131188771972,-13.28068155288572},
        c[]={-.007784894002430293,-.3223964580411365,-2.400758277161838,-2.549732539343734,4.374664141464968,2.938163982698783},d[]={.007784695709041462,.3224671290700398,2.445134137142996,3.754408661907416};
    p=std::clamp(p,1.e-6,1.-1.e-6);
    if(p<.02425||p>1.-.02425){const double q=std::sqrt(-2.*std::log(p<.5?p:1.-p)),x=(((((c[0]*q+c[1])*q+c[2])*q+c[3])*q+c[4])*q+c[5])/((((d[0]*q+d[1])*q+d[2])*q+d[3])*q+1.);return p<.5?x:-x;}
    const double q=p-.5,r=q*q;return (((((a[0]*r+a[1])*r+a[2])*r+a[3])*r+a[4])*r+a[5])*q/(((((b[0]*r+b[1])*r+b[2])*r+b[3])*r+b[4])*r+1.);
}
// One plane of complex numbers and its transform from waves to places, 16 columns at a time.
struct alignas(64) Plane {
    float re[N*N],im[N*N];
    void clear(){std::memset(this,0,sizeof *this);}
    void pass(){
        struct Turn {float c[N/2],s[N/2];int from[N];Turn(){for(int i=0;i<N/2;i++){c[i]=float(std::cos(tau*i/N));s[i]=float(std::sin(tau*i/N));}for(int i=0;i<N;i++){int r=0;for(int b=0;b<8;b++)r|=(i>>b&1)<<(7-b);from[i]=r;}}};
        static_assert(N==256);static const Turn turn;
        for(int i=0;i<N;i++){const int j=turn.from[i];if(j>i)for(float* p:{re,im})std::swap_ranges(p+i*N,p+i*N+N,p+j*N);}
        for(int half=1;half<N;half*=2)for(int start=0;start<N;start+=2*half)for(int i=0;i<half;i++){
            const F c(turn.c[i*(N/2/half)]),s(turn.s[i*(N/2/half)]);
            float *ar=re+(start+i)*N,*ai=im+(start+i)*N,*br=ar+half*N,*bi=ai+half*N;
            for(int x=0;x<N;x+=16){
                const F pr=_mm512_load_ps(ar+x),pi=_mm512_load_ps(ai+x),qr=_mm512_load_ps(br+x),qi=_mm512_load_ps(bi+x);
                const F tr=qr*c-qi*s,ti=qr*s+qi*c;
                _mm512_store_ps(ar+x,(pr+tr).v);_mm512_store_ps(ai+x,(pi+ti).v);_mm512_store_ps(br+x,(pr-tr).v);_mm512_store_ps(bi+x,(pi-ti).v);
            }
        }
    }
    static void transpose(float* p){for(int by=0;by<N;by+=16)for(int bx=by;bx<N;bx+=16)for(int y=by;y<by+16;y++)for(int x=bx==by?y+1:bx;x<bx+16;x++)std::swap(p[y*N+x],p[x*N+y]);}
    void places(){pass();transpose(re);transpose(im);pass();transpose(re);transpose(im);}
};
// The single waves of a square. Longer than the peak that the wind has raised there are none: the reader takes a square away as a whole.
struct Waves {
    struct Wave {int at;float kx,ky,k,re,im,backRe,backIm;double rate;};
    std::vector<Wave> all;float tall=0;
    explicit Waves(int band){
        const auto& r=ranges[band];const double unit=tau/r.span;const int reach=int(r.span/r.shortest)+1;
        const auto draw=[&](int i,int j,double& re,double& im){
            re=im=0;const double kx=i*unit,ky=j*unit,k=std::hypot(kx,ky);if(!(k>0.))return;
            const double length=tau/k;if(length>r.longest||length<=r.shortest)return;
            // The middle lengths of a square carry most, so that each size has crests of its own; the squares pass into each other without a gap.
            const double off=std::log2(length/std::sqrt(double(r.longest)*r.shortest))/.8,toward=.5+.5*kx/k,power=std::exp(-.5*off*off)*(.004+.98*std::pow(toward,r.spread))/(k*k*k*k);
            const uint32_t seed=uint32_t(i+512)*0x9e3779b1u^uint32_t(j+512)*0x85ebca77u^uint32_t(band)*0xc2b2ae3du;
            const double size=std::sqrt(-std::log(double(cellRandom(seed)))*power),angle=tau*cellRandom(seed^0x5bd1e995u);
            re=size*std::cos(angle);im=size*std::sin(angle);
        };
        double sum=0,high=0;
        for(int j=-reach;j<=reach;j++)for(int i=-reach;i<=reach;i++){
            double re,im,bre,bim;draw(i,j,re,im);draw(-i,-j,bre,bim);const double power=re*re+im*im+bre*bre+bim*bim;if(!(power>0.))continue;
            const double kx=i*unit,ky=j*unit,k=std::hypot(kx,ky);sum+=k*k*power;high+=power;
            all.push_back({(j&(N-1))*N+(i&(N-1)),float(kx),float(ky),float(k),float(re),float(im),float(bre),float(bim),std::sqrt(k*(9.80665+.000074*k*k))});
        }
        const float scale=float(1./std::sqrt(sum));for(auto& w:all){w.re*=scale;w.im*=scale;w.backRe*=scale;w.backIm*=scale;}
        tall=float(std::sqrt(high/sum));
    }
    static const Waves& of(int band){static const Waves w[BANDS]{Waves(0),Waves(1),Waves(2),Waves(3)};return w[band];}
    template<class Put> void at(double time,Put put)const{
        for(const auto& w:all){
            double turn=w.rate*time/tau;turn=(turn-std::floor(turn))*tau;const float c=float(std::cos(turn)),s=float(std::sin(turn));
            // The wave along k as e^-i w t, and the one against it that keeps the field real.
            put(w,(w.re*c+w.im*s)+(w.backRe*c+w.backIm*s),(w.im*c-w.re*s)-(w.backIm*c-w.backRe*s));
        }
    }
};
inline F fetch(const float* image,F u,F v){      // in cells, repeats
    const F i=floorF(u),j=floorF(v),x=u-i,y=v-j;const I n=ivec(N-1);
    const I a=_mm512_and_si512(toI(i),n),b=_mm512_and_si512(toI(j),n),a1=_mm512_and_si512(addi(a,ivec(1)),n),b1=_mm512_and_si512(addi(b,ivec(1)),n);
    const I r=_mm512_slli_epi32(b,8),r1=_mm512_slli_epi32(b1,8);
    const auto at=[&](I k){return F(_mm512_i32gather_ps(k,image,4));};
    return mix(mix(at(addi(r,a)),at(addi(r,a1)),x),mix(at(addi(r1,a)),at(addi(r1,a1)),x),y);
}
// Where the water ran together, moment by moment: there crests break. A crest runs on, its foam stays behind on the water and fades.
constexpr double beat=.8;constexpr int beats=11;constexpr float fades=.20f;
struct Breaking {
    struct Moment {int64_t number=INT64_MIN;std::vector<float> run;};
    Moment kept[beats+5];
    const std::vector<float>& at(int64_t number,int band){
        auto& m=kept[uint64_t(number)%std::size(kept)];
        if(m.number!=number){
            static thread_local std::unique_ptr<Plane> p=std::make_unique<Plane>();p->clear();
            Waves::of(band).at(double(number)*beat,[&](const Waves::Wave& w,float re,float im){p->re[w.at]=w.k*re;p->im[w.at]=w.k*im;});
            p->places();m.run.assign(p->re,p->re+N*N);m.number=number;
        }
        return m.run;
    }
};
struct Set {
    double time;mutable Square square[BANDS];mutable std::atomic<bool> ready[BANDS]{};mutable std::mutex making[BANDS];
    // A square is made when the first pixel wants it: seen from high up most are never needed. Threads that want several share them out.
    void need(const bool* want)const{
        for(int wait=0;wait<2;wait++)for(int b=0;b<BANDS;b++){
            if(!want[b]||ready[b].load(std::memory_order_acquire))continue;
            std::unique_lock<std::mutex> lock(making[b],std::defer_lock);if(wait)lock.lock();else if(!lock.try_lock())continue;
            if(!ready[b].load(std::memory_order_relaxed)){build(b);ready[b].store(true,std::memory_order_release);}
        }
    }
    void build(int band)const{
        struct Room {Plane a,b,c;alignas(64) float foam[N*N],out[4][N*N];};
        static thread_local std::unique_ptr<Room> room=std::make_unique<Room>();
        auto& q=square[band];const auto& waves=Waves::of(band);Room& m=*room;
        m.a.clear();m.b.clear();m.c.clear();
        waves.at(time,[&](const Waves::Wave& w,float re,float im){
            const float ex=w.kx/w.k,ey=w.ky/w.k;
            m.a.re[w.at]=re-w.k*im;m.a.im[w.at]=im+w.k*re;                                  // height, and how the water runs together
            m.b.re[w.at]=-ex*im-ey*re;m.b.im[w.at]=ex*re-ey*im;                             // how far a drop is moved along and across
            m.c.re[w.at]=-w.kx*im-w.ky*re;m.c.im[w.at]=w.kx*re-w.ky*im;                     // slope along and across
        });
        m.a.places();m.b.places();m.c.places();
        if(band<2){
            static std::mutex guard[2];static Breaking runs[2];const std::lock_guard<std::mutex> lock(guard[band]);auto& breaking=runs[band];
            const int64_t last=int64_t(std::floor(time/beat));
            for(int i=0;i<N*N;i+=16)_mm512_store_ps(m.foam+i,_mm512_load_ps(m.a.im+i));
            for(int k=0;k<beats;k++){
                const auto& run=breaking.at(last-k,band);const float age=float(time-double(last-k)*beat),less=fades*age+3.f*float(std::max(0.,1.-age/beat));
                for(int i=0;i<N*N;i+=16)_mm512_store_ps(m.foam+i,hi(F(_mm512_load_ps(m.foam+i)),F(_mm512_loadu_ps(run.data()+i))-less).v);
            }
            // To a normal distribution by rank: then a share of the water under foam says how high the edge lies.
            constexpr int bins=1024;std::array<int,bins+1> count{};const auto bin=[&](float x){return std::clamp(int((x+3.f)*(bins/9.f)),0,bins-1);};
            for(int i=0;i<N*N;i++)count[bin(m.foam[i])+1]++;
            std::array<float,bins+1> score;int below=0;for(int b=0;b<=bins;b++){below+=count[b];score[b]=float(quantile(double(below)/(N*N)));}
            for(int i=0;i<N*N;i++){const float x=std::clamp((m.foam[i]+3.f)*(bins/9.f),0.f,bins-.001f);const int b=int(x);m.foam[i]=std::clamp(score[b]+(score[b+1]-score[b])*(x-float(b)),-5.f,5.f);}
        }else std::memset(m.foam,0,sizeof m.foam);
        // Water piles up under the crests: these are narrow and steep, the troughs wide and flat. Find for each place the drop that lies there now.
        const float cells=float(N)/ranges[band].span,push=.08f;
        alignas(64) float step[16];for(int i=0;i<16;i++)step[i]=float(i);
        for(int y=0;y<N;y++)for(int x=0;x<N;x+=16){
            const F u0=F(float(x))+F(_mm512_load_ps(step)),v0=F(float(y));F u=u0-F(_mm512_load_ps(m.b.re+y*N+x))*(push*cells),v=v0-F(_mm512_load_ps(m.b.im+y*N+x))*(push*cells);
            {const F du=fetch(m.b.re,u,v),dv=fetch(m.b.im,u,v);u=u0-du*(push*cells);v=v0-dv*(push*cells);}
            const F steeper=1.f/hi(.42f,1.f-push*fetch(m.a.im,u,v));const int at=y*N+x;
            const F sx=fetch(m.c.re,u,v)*steeper,sy=fetch(m.c.im,u,v)*steeper;
            _mm512_store_ps(m.out[0]+at,sx.v);_mm512_store_ps(m.out[1]+at,sy.v);_mm512_store_ps(m.out[2]+at,(fetch(m.a.re,u,v)*(1.f/waves.tall)).v);_mm512_store_ps(m.out[3]+at,fetch(m.foam,u,v).v);
        }
        // Horizontal displacement changes the mean height of the
        // sampled grid. Conserve the volume of this square before
        // reducing it. Its last cell is flat water at the datum.
        double shape=0.;
        for(int k=0;k<4;k++){
            float* field=m.out[k];double sum=0.;
            for(int i=0;i<N*N;i+=16)sum+=_mm512_reduce_add_ps(_mm512_load_ps(field+i));
            const F mean(float(sum/(N*N)));
            for(int i=0;i<N*N;i+=16)_mm512_store_ps(field+i,(F(_mm512_load_ps(field+i))-mean).v);
            if(k<2)shape+=power(field,N*N);
        }
        const F even(float(1./std::sqrt(shape/(N*N))));for(float* f:{m.out[0],m.out[1]})for(int i=0;i<N*N;i+=16)_mm512_store_ps(f+i,(F(_mm512_load_ps(f+i))*even).v);
        q.tall=waves.tall;q.slope.resize(CELLS);q.other.resize(CELLS);
        for(int l=0,n=N;l<LEVELS;l++,n/=2){
            const int start=levelStart(l);whole(m.out[0],m.out[1],q.slope.data()+start,n*n,slopeStep);whole(m.out[2],m.out[3],q.other.data()+start,n*n,otherStep);
            q.lost[l]=float(std::max(0.,1.-(power(m.out[0],n*n)+power(m.out[1],n*n))/(n*n)));q.known[l]=float(std::clamp(power(m.out[3],n*n)/(n*n),0.,1.));
            if(l+1<LEVELS)for(auto& p:m.out)halve(p,n);
        }
        q.finish();
    }
};
// The water of one moment, one for all threads and pictures that ask for it. A set that nobody looks at any more is used again.
inline std::shared_ptr<const Set> moment(double time){
    static std::mutex guard;static std::shared_ptr<Set> kept[4];static int next=0;
    std::lock_guard<std::mutex> lock(guard);
    for(const auto& s:kept)if(s&&s->time==time)return s;
    auto& s=kept[next];next=(next+1)&3;if(!s||s.use_count()>1)s=std::make_shared<Set>();
    s->time=time;for(auto& r:s->ready)r.store(false,std::memory_order_relaxed);return s;
}
// How much slope the wind has raised in each range, both directions together. Long waves need wind and way to grow, the ripples follow every gust.
// All together, and what is finer still, is what Cox and Munk measured from the sun's glitter.
struct Raised {
    F power[BANDS],rest,total;
    // wind: of the place. grown: the wind to which the long waves have grown. gust: the wind that presses on the water just here. unseen: how far, in m/s, it differs within what the pixel sees as one. slick: 0 to 1, a film that lets no ripples rise.
    Raised(F wind,F grown,F gust,F unseen,F group,F slick){
        constexpr float level[BANDS]={.0083f,.0130f,.0170f,.0050f},length[BANDS]={17.5f,4.6f,1.13f,.257f};
        const auto roots=[](F x,F& half,F& quarter){x=hi(.02f,x*.1f);half=sqrtF(x);quarter=sqrtF(half);return x;};
        F half,quarter,quick,small;roots(wind,half,quarter);const F strong=roots(gust,quick,small),peak=.92f*sq(hi(.4f,grown));
        // Under some 1.5 m/s the wind no longer grips the water: between the last puffs it lies like a mirror. Where a pixel holds puffs and calms together, the edge between them is as soft as they differ.
        const F ripples=smooth(0.f,1.f,(gust-1.f+1.7f*unseen)/(2.2f+3.4f*unseen))*(1.f-.85f*slick);
        const F follow[BANDS]={quarter*group,half*group,quick*small*(.12f+.88f*ripples),strong*ripples};
        total=(.003f+.00512f*gust)*(.08f+.92f*ripples);F sum(0.f);
        for(int b=0;b<BANDS;b++){const F q=sq(length[b]/peak),e=1.f/(1.f+q*(.3125f+q*(.0488f+q*.0051f)));power[b]=level[b]*follow[b]*sq(sq(e));sum=sum+power[b];}
        rest=hi(.14f*total,total-sum);total=sum+rest;
    }
};
inline F white(F wind){      // Share of the open sea under foam, after Monahan and O'Muircheartaigh 1980, without the oldest film that no eye sees.
    const F l=hi(.01f,wind),q=sqrtF(l),e=sqrtF(sqrtF(q));return lo(.35f,2.3e-6f*l*l*l*sqrtF(q)*sqrtF(sqrtF(e))*smooth(3.4f,5.6f,wind));
}
inline F levelOf(F x){      // logarithm to the base 2, true within .01
    const F e=_mm512_getexp_ps(x.v),m=_mm512_getmant_ps(x.v,_MM_MANT_NORM_1_2,_MM_MANT_SIGN_src);
    return e+(m*(2.f-m*(1.f/3.f))-5.f/3.f);
}
constexpr float lineWide=1730.f,lineLong=13000.f,lineStep[2]={1.f,1.3819f};      // metres after which the foam lines come again, across the wind and along it
constexpr float foamShare[BANDS]={.62f,.50f,.15f,.12f};      // what says where foam lies: the crests that break in the two widest squares, small waves that tear its edges
struct Seen {V slope=V(0);F height=0,lost=0,foam=0,known=0,crest=0;};
// Where the wind presses harder or less on the water: patches of all sizes from 12 km down to 110 m, dark cat's paws on the water. Near the sea a gust of each size is about as strong as one of another (Kaimal and others 1972).
struct Gust {F strength=0,unseen=0,swap=0,group=0;};      // with mean 0 and mean square 1; unseen: the root of the share of that square which the pixel does not show; group: where the waves run high together and where they rest; swap: which of two waters lies here, so that no square shows twice
struct Gusts {
    static constexpr float span=12000.f;
    Square q;
    Gusts(){
        static Plane m;m.clear();const double unit=tau/span;
        for(int j=-108;j<=108;j++)for(int i=-108;i<=108;i++){
            const double k=std::hypot(i,j);if(k<1.||k>108.)continue;
            const uint32_t seed=uint32_t(i+512)*0x9e3779b1u^uint32_t(j+512)*0x85ebca77u^0x27d4eb2fu;
            const double size=std::sqrt(-std::log(double(cellRandom(seed)))*std::pow(k*unit,-2.)),angle=tau*cellRandom(seed^0x5bd1e995u);const int at=(j&(N-1))*N+(i&(N-1));
            m.re[at]=float(size*std::cos(angle));m.im[at]=float(size*std::sin(angle));
        }
        m.places();q.slope.resize(CELLS);q.other.resize(CELLS);float* image[2]={m.re,m.im};
        for(float* f:image){const float even=float(1./std::sqrt(power(f,N*N)/(N*N)));for(int i=0;i<N*N;i++)f[i]*=even;}
        for(int l=0,n=N;l<LEVELS;l++,n/=2){
            whole(m.re,m.im,q.slope.data()+levelStart(l),n*n,slopeStep);q.known[l]=float(power(m.re,n*n)/(n*n));
            if(l+1<LEVELS)for(float* f:image)halve(f,n);
        }
    }
    static const Gusts& all(){static const Gusts g;return g;}
};
// Looking flat over waves one sees the sides that lean towards the eye, the others lie hidden behind them. The slopes of the sheet are those of all the water; this moves each to the one that
// has the same rank among the slopes in sight (Cox and Munk 1954, Heitz 2014). In units of the spread of the slopes. height: of the eye's line above the water, slope: towards the eye.
inline F inSight(F height,F slope){
    constexpr int rows=33,columns=65;
    struct Table {float move[rows*columns];Table(){
        const auto below=[](double x){return .5*std::erfc(-x*.7071067811865476);};const auto bell=[](double x){return .3989422804014327*std::exp(-.5*x*x);};
        for(int j=0;j<rows;j++)for(int i=0;i<columns;i++){
            const double q=j*.125,t=i*.125-4.,all=q*below(q)+bell(q),want=below(t);double low=-q,high=9.;
            for(int k=0;k<48;k++){const double x=.5*(low+high);((q*(below(x)-below(-q))+bell(q)-bell(x))/all<want?low:high)=x;}
            move[j*columns+i]=float(.5*(low+high)-t);
        }}};
    static const Table table;
    const F j=lo(float(rows-1)-.001f,hi(0.f,height)*8.f),i=lo(float(columns-1)-.001f,hi(0.f,slope*8.f+32.f)),j0=floorF(j),i0=floorF(i),a=i-i0,b=j-j0;
    const auto at=[&](float y,float x){return F(_mm512_i32gather_ps(toI((j0+y)*float(columns)+i0+x),table.move,4));};
    return slope+mix(mix(at(0,0),at(0,1),a),mix(at(1,0),at(1,1),a),b)*lo(1.f,4.f/hi(.001f,height));
}
struct View {
    std::shared_ptr<const Set> set;
    // Overlapping tangent charts anchored to the planet. A chart keeps
    // its own orientation even when the number around a latitude changes.
    struct Chart {Vec east,north;float weight,wide[2][4],group[2];alignas(64) float along[BANDS][COURSES],across[BANDS][COURSES],turnedAlong[2][COURSES],turnedAcross[2][COURSES],lines[4][COURSES];};
    Chart chart[4];int charts=0;
    static constexpr float wideStep[2][2]={{1.f,.7237f},{17.f,11.63f}},wideTurn[2][2]={{.8f,.6f},{-.28f,.96f}};      // the same field twice, turned and at another size: together they do not repeat.
    static constexpr float groupSpan=1970.f;
    static constexpr float slant[2]={.9921f,.1254f};      // the second water of the two widest squares lies 7 degrees aside
    static const float* turn(int which){struct T {alignas(64) float v[2][COURSES];T(){for(int i=0;i<COURSES;i++){v[0][i]=float(std::cos(tau*i/COURSES));v[1][i]=float(std::sin(tau*i/COURSES));}}};static const T t;return t.v[which];}
    void prepare(double x,double y,double z,double toMetres,double time){
        charts=0;const double p[3]={x*toMetres,y*toMetres,z*toMetres},radius=std::sqrt(p[0]*p[0]+p[1]*p[1]+p[2]*p[2]);
        if(!(radius>0.))return;
        set=moment(time);
        constexpr double step=.012;      // 120 km
        const double lat=std::asin(std::clamp(p[1]/radius,-1.,1.)),lon=std::atan2(p[0],p[2]);
        // Neighbours have complementary wave power over their shared
        // boundary. Use the two longitudes of each ring independently.
        // Three staggered grids can all have a seam in the same place.
        const auto share=[](double offset){
            const double t=std::clamp((.59-std::abs(offset))/.18,0.,1.);
            return t*t*(3.-2.*t);
        };
        const double y0=lat/step;
        for(int i=0;i<2;i++){
            const double row=std::floor(y0)+i,vertical=share(y0-row);
            if(!(vertical>0.))continue;
            const double middle=std::clamp(row*step,-.25*tau,.25*tau);
            const double around=std::max(1.,std::floor(tau*std::cos(middle)/step)),wide=tau/around,x0=lon/wide;
            for(int j=0;j<(around==1.?1:2);j++){
                const double column=std::floor(x0)+j,horizontal=around==1.?1.:share(x0-column);
                if(!(horizontal>0.))continue;
                const double a=around==1.?0.:(column<0.?column+around:column)*wide;
                const double c=std::cos(middle),s=std::sin(middle),sa=std::sin(a),ca=std::cos(a),up[3]={sa*c,s,ca*c},east[3]={ca,0,-sa},north[3]={-sa*s,c,-ca*s};
                auto& q=chart[charts++];q.weight=float(std::sqrt(vertical*horizontal));q.east={float(east[0]),float(east[1]),float(east[2])};q.north={float(north[0]),float(north[1]),float(north[2])};
                double e=0,n=0;for(int i=0;i<3;i++){const double d=p[i]-up[i]*radius;e+=d*east[i];n+=d*north[i];}
                for(int far=0;far<2;far++)for(int k=0;k<2;k++){const double s=Gusts::span*wideStep[far][k],u=(e*wideTurn[k][0]+n*wideTurn[k][1])/s,v=(n*wideTurn[k][0]-e*wideTurn[k][1])/s;q.wide[far][2*k]=float(u-std::floor(u));q.wide[far][2*k+1]=float(v-std::floor(v));}
                {const double u=e/groupSpan,v=n/groupSpan;q.group[0]=float(u-std::floor(u));q.group[1]=float(v-std::floor(v));}
                for(int k=0;k<COURSES;k++){const double c1=std::cos(tau*k/COURSES),s1=std::sin(tau*k/COURSES);
                    for(int j=0;j<2;j++){const double u=(e*c1+n*s1)/(lineLong*lineStep[j])+.19*k,v=(n*c1-e*s1)/(lineWide*lineStep[j])+.29*k;q.lines[2*j][k]=float(u-std::floor(u));q.lines[2*j+1][k]=float(v-std::floor(v));}
                    for(int b=0;b<BANDS;b++){const double u=(e*c1+n*s1)/ranges[b].span+.11*k,v=(n*c1-e*s1)/ranges[b].span+.23*k;q.along[b][k]=float(u-std::floor(u));q.across[b][k]=float(v-std::floor(v));
                        if(b<2){const double tu=u*slant[0]-v*slant[1]+.43,tv=v*slant[0]+u*slant[1]+.29;q.turnedAlong[b][k]=float(tu-std::floor(tu));q.turnedAcross[b][k]=float(tv-std::floor(tv));}}}
            }
        }
    }
    struct Tap {F sx,sy,height,foam;F energy=0;};
    template<bool moments=false> static inline Tap read(const Square& q,int l,F u,F v){
        const int n=N>>l;const F x=u*float(n)-.5f,y=v*float(n)-.5f,i=floorF(x),j=floorF(y),a=x-i,b=y-j;const I m=ivec(n-1),start=ivec(levelStart(l));
        const I i0=_mm512_and_si512(toI(i),m),j0=_mm512_and_si512(toI(j),m),i1=_mm512_and_si512(addi(i0,ivec(1)),m),j1=_mm512_and_si512(addi(j0,ivec(1)),m);
        const I r0=addi(_mm512_slli_epi32(j0,unsigned(8-l)),start),r1=addi(_mm512_slli_epi32(j1,unsigned(8-l)),start);
        const F w11=a*b,w01=a-w11,w10=b-w11,w00=1.f-a-w10;Tap out{F(0),F(0),F(0),F(0)};
        const auto add=[&](I at,F w){
            const I s=_mm512_i32gather_epi32(at,q.slope.data(),4),o=_mm512_i32gather_epi32(at,q.other.data(),4);
            const auto low=[](I p){return toF(_mm512_srai_epi32(_mm512_slli_epi32(p,16),16));};const auto high=[](I p){return toF(_mm512_srai_epi32(p,16));};
            out.sx=out.sx+w*low(s);out.sy=out.sy+w*high(s);out.height=out.height+w*low(o);out.foam=out.foam+w*high(o);
            if constexpr(moments){
                if(l>0)out.energy=out.energy+w*F(_mm512_i32gather_ps(addi(at,ivec(-N*N)),q.energy.data(),4));
            }
        };
        add(addi(r0,i0),w00);add(addi(r0,i1),w01);add(addi(r1,i0),w10);add(addi(r1,i1),w11);
        if constexpr(moments)if(!l)out.energy=sq(out.sx)+sq(out.sy);
        return out;
    }
    // Each lane its own level: walk the levels that occur, two for each lane.
    template<bool moments=false> static inline Tap read(const Square& q,F level,F u,F v){
        if(!any(level>0.f))return read<moments>(q,0,u,v);
        const F base=floorF(level);Tap out{F(0),F(0),F(0),F(0)};
        const int first=int(_mm512_reduce_min_ps(base.v)),last=int(_mm512_reduce_max_ps(base.v))+1;
        for(int l=first;l<=last&&l<LEVELS;l++){
            const F w=sat(1.f-absF(level-float(l)));if(!any(w>0.f))continue;const Tap a=read<moments>(q,l,u,v);
            out.sx=out.sx+w*a.sx;out.sy=out.sy+w*a.sy;out.height=out.height+w*a.height;out.foam=out.foam+w*a.foam;
            if constexpr(moments)out.energy=out.energy+w*a.energy;
        }
        return out;
    }
    static inline F table(const float* t,F level){if(!any(level>0.f))return F(t[0]);const F b=lo(float(LEVELS-2),hi(0.f,floorF(level)));const auto at=[&](F i){return F(_mm512_i32gather_ps(toI(i),t,4));};return mix(at(b),at(b+1.f),level-b);}
    inline Gust gust(V p,F pixel)const{
        Gust out;const auto& field=Gusts::all();F shown(0.f);
        // Small puffs ride on broad wind patches. Both fields exist at
        // every distance, each reduced over the actual area it covers.
        for(int far=0;far<2;far++)for(int k=0;k<2;k++){
            const float per=1.f/(Gusts::span*wideStep[far][k]);
            const F level=lo(float(LEVELS-1),levelOf(hi(1.f,pixel*(float(N)*per))));
            if(!any(level<float(LEVELS-1)))continue;
            const float share=(far?.45f:1.f)/std::sqrt(2.f*(1.f+.45f*.45f));
            shown=shown+(share*share)*table(field.q.known,level);
            for(int c=0;c<charts;c++){
                const auto& q=chart[c];const F e=dot(p,V(q.east)),w=dot(p,V(q.north));
                const Tap a=read(field.q,level,frac((e*wideTurn[k][0]+w*wideTurn[k][1])*per+q.wide[far][2*k]),frac((w*wideTurn[k][0]-e*wideTurn[k][1])*per+q.wide[far][2*k+1]));
                const F part(share*slopeStep*q.weight);out.strength=out.strength+a.sx*part;out.swap=out.swap+a.sy*part;
            }
        }
        const F fine=hi(3.f,levelOf(hi(1.f,pixel*(float(N)/groupSpan))));      // a group is several waves long
        // Two such fields take turns with the two waters, so that none is seen twice.
        out.swap=smooth(-.4f,.4f,out.swap);
        if(any(fine<float(LEVELS-1)))for(int c=0;c<charts;c++){
            const auto& q=chart[c];const Tap a=read(field.q,lo(float(LEVELS-1),fine),frac(dot(p,V(q.east))*(1.f/groupSpan)+q.group[0]),frac(dot(p,V(q.north))*(1.f/groupSpan)+q.group[1]));
            out.group=out.group+(a.sx*sqrtF(1.f-out.swap)+a.sy*sqrtF(out.swap))*(slopeStep*q.weight);}
        out.unseen=sqrtF(sat(1.f-shown));return out;
    }
    // The wind rolls the upper water over in long rolls that lie along its course: where it runs together lie the slicks of calm days and the foam lines of storms (Langmuir 1938).
    // Mean 0, mean square 1 where all of it is seen; known: how much of it a pixel still shows.
    struct Line {F value=0,known=0;};
    inline Line line(V p,F pixel,F longest,V wind,const Gust& gust)const{
        Line out;const auto& field=Gusts::all().q;const F l=lo(float(LEVELS-1),levelOf(hi(1.f,hi(pixel,.4f*longest)*(float(N)/lineWide))));if(!any(l<float(LEVELS-1)))return out;
        for(int c=0;c<charts;c++){
            const auto& q=chart[c];const V E(q.east),W(q.north);const F course=frac(met::angle(dot(wind,W),dot(wind,E))*.15915494309f)*float(COURSES),first=floorF(course),t=smooth(.30f,.70f,course-first),e=dot(p,E),w=dot(p,W);
            for(int side=0;side<2;side++){
                const F part=(side?sqrtF(t):sqrtF(1.f-t))*q.weight;if(!any(part>0.f))continue;
                const I k=_mm512_and_si512(toI(first+float(side)),ivec(COURSES-1));const auto of=[&](const float* row){return F(_mm512_permutexvar_ps(k,_mm512_load_ps(row)));};
                const F co=of(turn(0)),si=of(turn(1)),along=e*co+w*si,across=w*co-e*si;
                // Two sets of lines of different size, now the one, now the other: so none is seen twice.
                const auto set_=[&](int j,F share){return read(field,l,frac(along*(1.f/(lineLong*lineStep[j]))+of(q.lines[2*j])),frac(across*(1.f/(lineWide*lineStep[j]))+of(q.lines[2*j+1]))).sx*sqrtF(share);};
                out.value=out.value+(set_(0,1.f-gust.swap)+set_(1,gust.swap))*(slopeStep*part);
            }
        }
        out.known=table(field.known,l);return out;
    }
    // p: metres from the foot of the eye. sight: the direction in which the pixel is drawn out on the water, long: how far. wind: its course in the tangent plane.
    inline Seen look(V p,V n,V sight,F pixel,F longest,V wind,const Raised& raised,F ride,const Gust& gust,const Line& line,F lined)const{
        Seen out;out.lost=raised.rest;
        F level[BANDS],count[BANDS];int taps[BANDS];bool seen[BANDS];int from=BANDS;
        for(int b=0;b<BANDS;b++){
            const float cell=ranges[b].span/N;const F narrow=hi(pixel,cell);const F many=longest/(1.4f*narrow);
            // The packet bound limits work only. Even a sliver of the
            // next interval contributes at its own centroid and area.
            count[b]=lo(6.f,hi(1.f,many));
            taps[b]=int(std::ceil(_mm512_reduce_max_ps(count[b].v)));
            const F width=hi(narrow,longest/count[b]);
            level[b]=lo(float(LEVELS-1),hi(0.f,levelOf(width*(1.f/cell))));
            const auto live=level[b]<float(LEVELS-1);
            seen[b]=any(live);if(seen[b]&&from==BANDS)from=b;
            out.lost=out.lost+sel(live,F(0.f),raised.power[b]);
        }
        F foamKnown=sq(lined)*line.known;out.foam=line.value*lined;
        if(from==BANDS){out.known=foamKnown;return out;}
        set->need(seen);
        // This energy is independent of the number of charts and of
        // whether the first wind direction contributes to this packet.
        for(int b=0;b<BANDS;b++)if(seen[b]){
            const auto& band=set->square[b];const float share=foamShare[b];
            const F known=b<2?table(band.known,level[b]):sat(1.f-table(band.lost,level[b]));
            foamKnown=foamKnown+mask(share*share*known/(1.f+.12f*(count[b]-1.f)),level[b]<float(LEVELS-1));
        }
        for(int c=0;c<charts;c++){
            const auto& q=chart[c];const V E(q.east),W(q.north);
            const F wx=dot(wind,E),wy=dot(wind,W),course=frac(met::angle(wy,wx)*.15915494309f)*float(COURSES),first=floorF(course),t=smooth(.30f,.70f,course-first);
            const F e=dot(p,E),w=dot(p,W),me=dot(sight,E),mw=dot(sight,W);
            for(int side=0;side<2;side++){
                const F part=(side?sqrtF(t):sqrtF(1.f-t))*q.weight;if(!any(part>0.f))continue;
                const I k=_mm512_and_si512(toI(first+float(side)),ivec(COURSES-1));const auto of=[&](const float* row){return F(_mm512_permutexvar_ps(k,_mm512_load_ps(row)));};
                const F co=of(turn(0)),si=of(turn(1)),along=e*co+w*si,across=w*co-e*si,ma=me*co+mw*si,mc=mw*co-me*si;
                F carried=ride;
                for(int b=0;b<BANDS;b++){
                    if(!seen[b])continue;
                    const float per=1.f/ranges[b].span;const F u=frac(along*per+of(q.along[b])),v=frac(across*per+of(q.across[b])),du=ma*longest*per,dv=mc*longest*per;
                    Tap sum{F(0),F(0),F(0),F(0)};F square(0.f);const int many=taps[b];
                    // The two widest squares are seen many times over from high up: a second water, turned round, takes their place here and there.
                    const F other=b<2?sqrtF(gust.swap):F(0.f),own=sqrtF(1.f-(b<2?gust.swap:F(0.f)));
                    const F tu=b<2?frac((along*slant[0]-across*slant[1])*per+of(q.turnedAlong[b])):F(0.f),tv=b<2?frac((across*slant[0]+along*slant[1])*per+of(q.turnedAcross[b])):F(0.f);
                    for(int i=0;i<many;i++){const F weight=sat(count[b]-float(i)),at=(float(i)+.5f*weight)/count[b]-.5f;Tap a=read<true>(set->square[b],level[b],u+du*at,v+dv*at);
                        if(b<2&&any(other>0.f)){const Tap z=read<true>(set->square[b],level[b],tu+(du*slant[0]-dv*slant[1])*at,tv+(dv*slant[0]+du*slant[1])*at);
                            // The charts carry independent fluctuations. Retain
                            // the cross term of their resolved directions.
                            a.energy=sq(own)*a.energy+sq(other)*z.energy+2.f*own*other*(a.sx*z.sx+a.sy*z.sy);
                            a.sx=own*a.sx+other*z.sx;a.sy=own*a.sy+other*z.sy;a.height=own*a.height+other*z.height;a.foam=own*a.foam+other*z.foam;}
                        sum.sx=sum.sx+weight*a.sx;sum.sy=sum.sy+weight*a.sy;sum.height=sum.height+weight*a.height;sum.foam=sum.foam+weight*a.foam;square=square+weight*a.energy;}
                    const auto live=level[b]<float(LEVELS-1);const F each=mask(1.f/count[b],live),sx=sum.sx*(each*slopeStep),sy=sum.sy*(each*slopeStep),height=sum.height*(each*otherStep),apart=hi(0.f,square*(each*slopeStep*slopeStep)-sq(sx)-sq(sy));
                    // Short waves are pressed together and steeper on the crests of the long ones and on their fronts, drawn out in the troughs.
                    // Pressure moves the resolved ripples. The rest
                    // returns to the glint at its measured mean power.
                    const float press=!b?0.f:b<3?.22f:.30f;
                    const F lost=apart;
                    const F power=mask(raised.power[b],live);
                    const F strong=power*(sq(hi(.12f,1.f+press*carried))*(1.f/(1.f+.8f*press*press))),gain=sqrtF(strong)*part;
                    out.slope=out.slope+(E*(sx*co-sy*si)+W*(sx*si+sy*co))*gain;
                    out.lost=out.lost+sq(part)*power*lost;
                    out.height=out.height+height*gain*set->square[b].tall;
                    if(b<2){const float share=foamShare[b];out.foam=out.foam+sum.foam*(each*otherStep*share)*part;out.crest=out.crest+share*height*part;}
                    else{const float share=foamShare[b];out.foam=out.foam+height*share*part;}      // the small waves tear its edges
                    carried=carried+height*(b?.35f:.7f)-sx*.2f;
                }
            }
        }
        out.known=foamKnown;out.slope=out.slope-n*dot(n,out.slope);
        return out;
    }
};
}
