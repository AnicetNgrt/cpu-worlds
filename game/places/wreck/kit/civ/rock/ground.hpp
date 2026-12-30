#pragma once
// The measured ground under one of our places. Text file named by PERI_ROCK_RECORD:
//   site WIDE LEFT RIGHT            metres between the walls at the floor, height of the left and right wall above the floor
//   grid NX NZ STEP                 then NX*NZ heights in metres above the floor, x (along the axis) running fastest, middle = 0,0
#include <cstdio>
#include <cstdlib>
#include <map>
#include <array>
#include <string>
#include <vector>
#include "civ/structure/house_at.hpp"
#include "civ/rock/site.hpp"
namespace civ::rock {
struct Record {
    double wide=1800,left=250,right=250,step=0;int nx=0,nz=0;std::vector<float> h;
    // Close to the middle measured every metre, in a file beside the ground (its name + .near). False: there is none.
    static bool near_(Record& r){const std::string f=site().ground+".near";std::FILE* q=std::fopen(f.c_str(),"r");if(!q)return false;bool ok=std::fscanf(q," site %lf %lf %lf grid %d %d %lf",&r.wide,&r.left,&r.right,&r.nx,&r.nz,&r.step)==6&&r.nx>1&&r.nz>1&&r.nx<4000&&r.nz<4000&&r.step>0;if(ok){r.h.resize(size_t(r.nx)*r.nz);for(float& v:r.h)if(std::fscanf(q,"%f",&v)!=1){ok=false;break;}}std::fclose(q);return ok;}
    static Record open(){
        const SiteFiles s=site();const char* f=s.ground.c_str();std::FILE* q=*f?std::fopen(f,"r"):nullptr;const Record flat=[]{Record r;r.step=1e5;r.nx=r.nz=2;r.h.assign(4,0.f);return r;}();
        const auto bad=[&](const char* why){std::fprintf(stderr,"PERI_ROCK_RECORD %s: %s\n",*f?f:"(not set)",why);if(!s.live)std::exit(9);if(q)std::fclose(q);};
        if(!q){bad("cannot open");return flat;}
        Record r;if(std::fscanf(q," site %lf %lf %lf grid %d %d %lf",&r.wide,&r.left,&r.right,&r.nx,&r.nz,&r.step)!=6||r.nx<2||r.nz<2||r.step<=0){bad("bad head");return flat;}
        r.h.resize(size_t(r.nx)*r.nz);for(float& v:r.h)if(std::fscanf(q,"%f",&v)!=1){bad("too few heights");return flat;}
        std::fclose(q);return r;
    }
    double at(double x,double z)const{
        const double a=std::clamp(x/step+(nx-1)*.5,0.,nx-1.001),b=std::clamp(z/step+(nz-1)*.5,0.,nz-1.001);
        const int i=int(a),j=int(b);const double u=a-i,v=b-j;const auto g=[&](int p,int q){return double(h[size_t(q)*nx+p]);};
        return (g(i,j)*(1-u)+g(i+1,j)*u)*(1-v)+(g(i,j+1)*(1-u)+g(i+1,j+1)*u)*v;
    }
};
// Cuts one large build into parts by place, so that every part has a tight box.
inline std::vector<Copy> packed(HouseKit& kit,Build& b,double cell=48){
    std::map<std::array<int,3>,std::vector<Solid>> in;std::vector<Copy> r=b.copies;
    for(const Solid& s:b.all){const auto q=[&](double v){return int(std::floor(v/cell));};in[{q(s.c.x),q(s.c.y),q(s.c.z)}].push_back(s);}
    for(auto& e:in){Part p;p.solid=std::move(e.second);Copy q;q.part=kit.lib.f.add(std::move(p));q.u={1,0,0};q.v={0,1,0};q.w={0,0,1};r.push_back(q);}
    b.all.clear();b.copies.clear();return r;
}
// One house of the kit at a place in our frame. Its seed comes from the place itself, never from the order.
inline void house(HouseKit& kit,Build& b,P at,double spin,double wide,double deep,double high,int epoch,unsigned seed,int use=-1){
    Lot l;l.plan=true;l.at=at;l.spin=spin;l.wide=wide;l.deep=deep;l.low=at.y-.2;l.high=high;l.epoch=epoch;l.use=use;for(double& g:l.ground)g=l.low;
    uint64_t k=seed*0x9e3779b97f4a7c15ull+77;
    for(double q:{at.x,at.y,at.z}){k=(k^uint64_t(std::llround(q*100)+(1ll<<30)))*0x9e3779b97f4a7c15ull;k^=k>>29;}
    l.seed=unsigned(k>>32)|1u;for(const Copy& q:kit.at(l,at,spin))b.copies.push_back(q);
}
}
