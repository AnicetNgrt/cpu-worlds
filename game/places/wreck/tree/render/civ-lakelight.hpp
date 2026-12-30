#pragma once
// Light of glowing ground (Vesper) on built surfaces, from PERI_ROCK_GLOW=FILE:
//   lines beginning with # say where and when it was measured, then `glow NX NZ STEP` and NX*NZ linear red green blue: what the engine's own ground sends out there at night (white = 1), x fastest,
//   middle = the place's origin. Its heights come from PERI_ROCK_RECORD, the measured ground (a flow falls 200 m within one place); without it y = 0. Read once, then never changed. Without the file nothing is lit and no pixel changes.
// below(point, direction): the light that comes from where a ray going down meets the glowing field; 0 outside the field, faded to that over its last 8 cells so that no edge shows. Free of the picture's direction, reads only: any thread may call it.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <atomic>
#include <map>
#include <memory>
#include "civ/rock/site.hpp"
namespace peri::civcitydraw {
struct LakeLight {
    int nx=0,nz=0;double step=0;std::vector<float> e;struct Level {int nx,nz;std::vector<float> e;};std::vector<Level> wide;      // wide[k]: the same field, each cell the mean of 2^k x 2^k
    int hx=0,hz=0;double hs=0;std::vector<float> high;                  // the measured ground
    void ground(const ::civ::rock::SiteFiles& s){
        std::FILE* f=s.ground.empty()?nullptr:std::fopen(s.ground.c_str(),"r");if(!f)return;double a,b,c;
        if(std::fscanf(f," site %lf %lf %lf grid %d %d %lf",&a,&b,&c,&hx,&hz,&hs)==6&&hx>1&&hz>1&&hs>0){high.resize(size_t(hx)*hz);for(float& v:high)if(std::fscanf(f,"%f",&v)!=1){high.clear();break;}}
        std::fclose(f);
    }
    double level(double x,double z)const{
        if(high.empty())return 0;const double a=std::fmin(std::fmax(0,x/hs+(hx-1)*.5),hx-1.001),b=std::fmin(std::fmax(0,z/hs+(hz-1)*.5),hz-1.001);const int i=int(a),j=int(b);const double u=a-i,v=b-j;const float* p=&high[size_t(j)*hx+i];
        return (p[0]*(1-u)+p[1]*u)*(1-v)+(p[hx]*(1-u)+p[hx+1]*u)*v;
    }
    LakeLight()=default;
    explicit LakeLight(const ::civ::rock::SiteFiles& s){
        const char* n=s.glow.c_str();if(!*n)return;std::FILE* f=std::fopen(n,"r");
        if(f){int c;while((c=std::fgetc(f))=='#')while((c=std::fgetc(f))!=EOF&&c!='\n');if(c!=EOF)std::ungetc(c,f);}
        const bool good=f&&std::fscanf(f," glow %d %d %lf",&nx,&nz,&step)==3&&nx>1&&nz>1&&step>0;if(good){e.resize(size_t(nx)*nz*3);for(float& v:e)if(std::fscanf(f,"%f",&v)!=1){e.clear();break;}}
        if(f)std::fclose(f);ground(s);if(e.empty()){std::fprintf(stderr,"PERI_ROCK_GLOW: cannot use %s\n",n);if(!s.live)std::exit(9);return;}
        wide.push_back({nx,nz,e});while(wide.size()<8&&wide.back().nx>8&&wide.back().nz>8){const Level& a=wide.back();Level b{a.nx/2,a.nz/2,{}};b.e.resize(size_t(b.nx)*b.nz*3);for(int j=0;j<b.nz;++j)for(int i=0;i<b.nx;++i)for(int c=0;c<3;++c){const auto q=[&](int x,int z){return a.e[(size_t(z)*a.nx+x)*3+c];};b.e[(size_t(j)*b.nx+i)*3+c]=.25f*(q(2*i,2*j)+q(2*i+1,2*j)+q(2*i,2*j+1)+q(2*i+1,2*j+1));}wide.push_back(std::move(b));}
    }
    bool empty()const{return e.empty();}
    void below(const double o[3],const double d[3],float* rgb,double& far)const{
        rgb[0]=rgb[1]=rgb[2]=0;far=0;if(!(d[1]<-1e-4)||!(o[1]-level(o[0],o[2])>.05))return;for(int k=0;k<7;++k){const double over=o[1]+d[1]*far-level(o[0]+d[0]*far,o[2]+d[2]*far);far=std::fmax(.05,far+over/-d[1]*(k<3?1:.8));}const double a=(o[0]+d[0]*far)/step+(nx-1)*.5,b=(o[2]+d[2]*far)/step+(nz-1)*.5;if(!(a>=0&&b>=0&&a<nx-1&&b<nz-1))return;
        // One direction stands for a cone: the mean over its footprint, about .7 far wide. With a single point the veins of the lake were cast on the stone like a picture.
        const double level=std::fmin(std::fmax(0,std::log2(.7*far/step)),double(wide.size())-1.001);const int k=int(level);const auto one=[&](int n,double share){
            const Level& w=wide[size_t(n)];const double m=double(1<<n),x=std::fmin(std::fmax(0,(a+.5)/m-.5),w.nx-1.001),z=std::fmin(std::fmax(0,(b+.5)/m-.5),w.nz-1.001);const int i=int(x),j=int(z);const double u=x-i,v=z-j;
            for(int c=0;c<3;++c){const float* p=&w.e[(size_t(j)*w.nx+i)*3+c];rgb[c]+=float(share*((p[0]*(1-u)+p[3]*u)*(1-v)+(p[w.nx*3]*(1-u)+p[w.nx*3+3]*u)*v));}};
        one(k,1-(level-k));one(k+1,level-k);
        const float rim=float(std::fmin(1,std::fmin(std::fmin(a,nx-1-a),std::fmin(b,nz-1-b))/8));for(int c=0;c<3;++c)rgb[c]*=rim;
        // No loss on the way up: measured on 22 December 2026 (rock/airfade.py, lake-1, 500 against 2000 m up) the engine's air takes 4 % of the red on 1500 m.
    }
};
// One map per place, read when the place is entered and then never changed; the pointer is all that moves, so any thread may read while another place loads.
inline const LakeLight* lakeLightOf(const ::civ::rock::SiteFiles& s){static std::mutex one;static std::map<std::string,std::unique_ptr<const LakeLight>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[s.glow+"|"+s.ground];if(!q)q=std::make_unique<const LakeLight>(s);return q.get();}
inline std::atomic<const LakeLight*>& lakeNow(){static std::atomic<const LakeLight*> q{lakeLightOf(::civ::rock::site())};return q;}
inline const LakeLight& lakeLight(){return *lakeNow().load(std::memory_order_acquire);}
inline void enterLake(){lakeNow().store(lakeLightOf(::civ::rock::site()),std::memory_order_release);}
}
