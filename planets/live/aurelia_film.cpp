// The file PERI_AURELIA of the live game: aurelia_film aurelia.film eddies.u32 out
//   aurelia.film  simulate/aurelia.cpp film; eddies.u32  simulate/eddies.cpp.
// 1. Threads. The simulation holds cells of 24.5 km, so its threads end at about 100 km. Here the ice of the first moment
//    is carried for DAYS by the simulated wind, on cells half as wide: shear and vortices draw it out and fold it.
//    What is narrower than BLUR of the result joins the ice of the film. Before the first moment the wind runs back and forth through the film.
// 2. Turn. Cities float in fixed places. Of all turns of the map with the clouds LOW to HIGH km under every city in every moment, so that
//    sky and rings stay open, the one with the most varied and whitest air round the cities is taken.
// 3. Packing, without loss but for the threads, which are kept in steps of STEP.
//   make -C planets aurelia-film
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <vector>
#include "../../game/scene/render/film-pack.hpp"
constexpr int CELLS=4096,FINE=2*CELLS,WIND=1024,PARTS=7,STEPS=4;
constexpr size_t AREA=size_t(CELLS)*CELLS/2,WINDS=size_t(WIND)*WIND/2,MOMENT=AREA*85/64+WINDS;
constexpr double PI=3.14159265358979,RADIUS=16e6,DAYS=6,BLUR=150e3,LOW=33,HIGH=60,STEP=peri::pack::threads;
struct P3{double x,y,z;};
static double dot(P3 a,P3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static P3 cross(P3 a,P3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static P3 unit(P3 a){const double l=1/std::sqrt(dot(a,a));return {a.x*l,a.y*l,a.z*l};}
std::vector<uint32_t> film;int count;double apart;
static const uint32_t* moment(int k){return film.data()+4+k*MOMENT;}
template<int N,class R> static inline void sampled(int wide,double lon,double lat,float* out,const R& read){
    const double x=lon*wide-.5,y=std::clamp(lat*(wide/2)-.5,0.,wide/2-1.001),i=std::floor(x),j=std::floor(y);
    const float u=float(x-i),v=float(y-j);const int a=int(i)&(wide-1),b=(a+1)&(wide-1);const size_t row=size_t(j)*wide;
    float p[N],q[N],r[N],s[N];read(row+a,p);read(row+b,q);read(row+wide+a,r);read(row+wide+b,s);
    for(int k=0;k<N;++k)out[k]=(p[k]*(1-u)+q[k]*u)*(1-v)+(r[k]*(1-u)+s[k]*u)*v;
}
static float ice(int k,double lon,double lat){float o;sampled<1>(CELLS,lon,lat,&o,[&](size_t at,float* c){*c=float(moment(k)[at]&255);});return o;}
static void wind(double time,double lon,double lat,float* out){       // m/s; time in moments
    time=std::fabs(time);time=std::fmod(time,2.*(count-1));if(time>count-1)time=2*(count-1)-time;
    const int k=std::min(int(time),count-2);const float t=float(time-k);const uint32_t *a=moment(k)+AREA*85/64,*b=a+MOMENT;
    sampled<2>(WIND,lon,lat,out,[&](size_t at,float* c){
        c[0]=(float(a[at]&65535)*(1-t)+float(b[at]&65535)*t-32768.f)/64;c[1]=(float(a[at]>>16)*(1-t)+float(b[at]>>16)*t-32768.f)/64;});
}
static void back(double time,double& lon,double& lat,double step){
    auto moved=[&](double lo,double la,const float* w,double s,double& outLon,double& outLat){
        const double t=(la-.5)*PI,c=std::cos(t),east=-w[0]*s/RADIUS,north=-w[1]*s/RADIUS;
        if(c>.1){outLon=lo+east/(2*PI*c);outLat=la+north/PI;return;}
        const double z=std::sin(t),e=(lo-.5)*2*PI;const P3 at{c*std::cos(e),c*std::sin(e),z};
        const P3 to=unit({at.x-std::sin(e)*east-z*std::cos(e)*north,at.y+std::cos(e)*east-z*std::sin(e)*north,at.z+c*north});
        outLon=.5+std::atan2(to.y,to.x)/(2*PI);outLat=.5+std::asin(std::clamp(to.z,-1.,1.))/PI;};
    float w[2];double lo,la;wind(time,lon,lat,w);moved(lon,lat,w,step*.5,lo,la);wind(time-.5*step/apart,lo,la,w);
    // The wind at half way, applied from the start.
    moved(lon,lat,w,step,lo,la);lon=lo;lat=la;
}
static void blurred(std::vector<float>& map){                        // three boxes make a bell; as wide everywhere on the globe
    const double cell=PI*RADIUS/CELLS;
    for(int pass=0;pass<3;++pass){
        #pragma omp parallel for schedule(dynamic,16)
        for(int y=0;y<CELLS;++y){
            const int half=std::clamp(int(BLUR/cell/std::max(.02,std::cos(((y+.5)/CELLS-.5)*PI))),1,FINE/4);
            const std::vector<float> line(&map[size_t(y)*FINE],&map[size_t(y)*FINE]+FINE);double sum=0;
            for(int x=-half;x<=half;++x)sum+=line[x&(FINE-1)];
            for(int x=0;x<FINE;++x){map[size_t(y)*FINE+x]=float(sum/(2*half+1));sum+=line[(x+half+1)&(FINE-1)]-line[(x-half)&(FINE-1)];}
        }
        const int half=int(BLUR/cell);
        #pragma omp parallel for schedule(dynamic,4)
        for(int x=0;x<FINE;x+=16){
            std::vector<float> part(size_t(CELLS)*16);for(int y=0;y<CELLS;++y)std::memcpy(&part[size_t(y)*16],&map[size_t(y)*FINE+x],64);
            for(int i=0;i<16;++i){double sum=0;int n=0;for(int y=0;y<half;++y)sum+=part[y*16+i],++n;
                for(int y=0;y<CELLS;++y){if(y+half<CELLS)sum+=part[(y+half)*16+i],++n;if(y>half)sum-=part[(y-half-1)*16+i],--n;map[size_t(y)*FINE+x+i]=float(sum/n);}}
        }
    }
}
int main(int n,char** arg){
    if(n!=4)return fprintf(stderr,"aurelia_film aurelia.film eddies.u32 out\n"),2;
    auto load=[](const char* name){FILE* f=fopen(name,"rb");if(!f)throw std::runtime_error(name);fseek(f,0,SEEK_END);std::vector<uint32_t> w(size_t(ftell(f))/4);rewind(f);
        if(fread(w.data(),4,w.size(),f)!=w.size())throw std::runtime_error(name);fclose(f);return w;};
    film=load(arg[1]);const std::vector<uint32_t> cube=load(arg[2]);count=int(film[1]);apart=film[3];
    if(film[0]!=0x4d4c4641u||film[2]!=CELLS||film.size()<4+count*MOMENT)throw std::runtime_error("not a film of the clouds of Aurelia");
    const double step=apart/STEPS;const int far=int(DAYS*86400/step);
    std::vector<std::vector<int8_t>> threads(count);std::vector<float> carried(AREA*4),wide;
    for(int k=0;k<count;++k){
        const int steps=far+k*STEPS;
        #pragma omp parallel for schedule(dynamic,8)
        for(int y=0;y<CELLS;++y)for(int x=0;x<FINE;++x){
            double lon=(x+.5)/FINE,lat=(y+.5)/CELLS;for(int s=0;s<steps;++s)back(k-double(s)/STEPS,lon,lat,step);
            carried[size_t(y)*FINE+x]=ice(0,lon,lat);
        }
        wide=carried;blurred(wide);threads[k].resize(AREA*4);double all=0;
        #pragma omp parallel for reduction(+:all)
        for(int y=0;y<CELLS;++y)for(int x=0;x<FINE;++x){
            const size_t at=size_t(y)*FINE+x;const float was=ice(k,(x+.5)/FINE,(y+.5)/CELLS),now=std::clamp(was+carried[at]-wide[at],0.f,255.f);
            threads[k][at]=int8_t(std::clamp<long>(std::lround((now-was)/STEP),-127,127));all+=(now-was)*(now-was);
        }
        printf("moment %d: threads of %.1f%% of the ice\n",k,std::sqrt(all/(AREA*4))/2.55);fflush(stdout);
    }
    // The turn.
    const P3 axis=unit({-.28,.94,.20}),east=unit(cross(axis,{-.512852086,.260681562,-.817941233})),zero=cross(east,axis);   // longitude 0: aurelia.hpp, eye
    const P3 cities[]={{-7.0315,3.7710,-14.0086},{-7.8397,3.7552,-13.5744},{-6.9414,3.7631,-14.0541},{-7.8845,3.7566,-13.5492}};
    int best=-1;double most=-1,lowest=0,highest=0,least=1e9;
    for(int turn=0;turn<CELLS;turn+=8){
        double low=1e9,high=-1e9,varied=1e9,white=0;
        for(int k=0;k<count;++k)for(const P3& city:cities){
            const P3 at=unit(city);const int x=int((std::atan2(dot(at,east),dot(at,zero))/(2*PI)+.5)*CELLS)+turn,y=int((std::asin(dot(at,axis))/PI+.5)*CELLS/2);
            const uint32_t c=moment(k)[size_t(y)*CELLS+(x&(CELLS-1))];auto part=[&](int s){return (c>>s&255)/255.;};
            const double under=-(70*(part(0)-.5)+29.1*(2*part(24)-1)+8*(2*part(16)-1));          // as in condensate(), convection.hpp
            low=std::min(low,under);high=std::max(high,under);white+=part(0)/(count*4);
            double sum=0,square=0;int m=0;for(int j=-20;j<=20;j+=2)for(int i=-20;i<=20;i+=2){const double v=(moment(k)[size_t(y+j)*CELLS+((x+i)&(CELLS-1))]&255)/255.;sum+=v;square+=v*v;++m;}
            varied=std::min(varied,std::sqrt(std::max(0.,square/m-sum*sum/m/m)));
        }
        varied*=white;const double off=std::max({0.,LOW-low,high-HIGH});
        if(off<least-.01||(off<least+.01&&varied>most)){least=std::min(least,off);best=turn;most=varied;lowest=low;highest=high;}
    }
    printf("turned by %.1f degrees: clouds %.0f to %.0f km under the cities, worth %.3f\n",best*360./CELLS,lowest,highest,most);
    std::vector<uint8_t> parts[64];if(count*PARTS>64)throw std::runtime_error("too many moments");
    #pragma omp parallel for schedule(dynamic)
    for(int j=0;j<count*PARTS;++j){
        const int k=j/PARTS,part=j%PARTS;
        auto turned=[&](auto* from,int wide,int high,int stride){std::vector<std::remove_const_t<std::remove_pointer_t<decltype(from)>>> to(size_t(wide)*high);
            const int by=int(size_t(best)*wide/CELLS);for(int y=0;y<high;++y)for(int x=0;x<wide;++x)to[size_t(y)*wide+x]=from[(size_t(y)*wide+((x+by)&(wide-1)))*stride];
            return peri::pack::packed(to.data(),wide,high,1);};
        parts[j]=part<4?turned((const uint8_t*)moment(k)+part,CELLS,CELLS/2,4):part<6?turned((const uint16_t*)(moment(k)+AREA*85/64)+part-4,WIND,WIND/2,2):
            turned((const uint8_t*)threads[k].data(),FINE,CELLS,1);
    }
    FILE* out=fopen(arg[3],"wb");if(!out)throw std::runtime_error(arg[3]);
    const uint32_t head[4]={0x504c4641,uint32_t(count),CELLS,uint32_t(apart)};fwrite(head,4,4,out);size_t all=0,thin=0;
    for(int j=0;j<count*PARTS;++j){const uint32_t size=uint32_t(parts[j].size());fwrite(&size,4,1,out);all+=size;if(j%PARTS==6)thin+=size;}
    fwrite(cube.data(),4,cube.size(),out);for(int j=0;j<count*PARTS;++j)fwrite(parts[j].data(),1,parts[j].size(),out);
    const uint64_t end=0;fwrite(&end,8,1,out);printf("%.1f MB, %.1f of them threads\n",(all+cube.size()*4)/1e6,thin/1e6);return fclose(out);
}
