#pragma once
// HOW MUCH DAY REACHES THE GROUND. For every floor of a place, in cells of a few metres: which of 32 directions of the sky are open above it.
// Two rules read it: street lamps burn by day where the paving gets too little (PERI_CIV_DAYLAMPS), and dark streets are limewashed and paved pale (PERI_CIV_LIMED).
// Made once when the place loads; the same for every machine. Without either switch nothing is made and no pixel changes.
// NOT IN IT: hills of the planet round the place, people and other moving forms.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>
namespace civcity {
struct DaySky {
    static double lampsBelow(){static const double q=[]{const char* s=std::getenv("PERI_CIV_DAYLAMPS");return s?std::atof(s):0.;}();return q;}      // lamps burn fully where the paving gets less than this, not at all above twice as much; 1 = 250 lux
    static double limed(){static const double q=[]{const char* s=std::getenv("PERI_CIV_LIMED");return s?std::atof(s):0.;}();return q;}               // share of the sky below which walls and paving are pale; .25 is meant
    static double skyLight(){static const double q=[]{const char* s=std::getenv("PERI_CIV_DAYSKY");return s?std::atof(s):.25;}();return q;}         // what a whole open sky gives by day here, in the same unit
    // Lamps of dark streets are stronger by day than at night, as in the mouth of a road tunnel: whoever comes from the sun sees nothing by a night lamp. 1: as at night. Only what is thrown into the street; glides with the suns, 1 before every lamp burns for the night.
    static double dayPower(){static const double q=[]{const char* s=std::getenv("PERI_CIV_DAYPOWER");return s?std::max(1.,std::atof(s)):1.;}();return q;}
    static double power(const double (*s)[3]){return 1+(dayPower()-1)*std::max(soft(.10,.45,s[0][1]),.3*soft(.10,.45,s[1][1]));}
    static bool wanted(){return lampsBelow()>0||limed()>0;}
    static constexpr int WAYS=32;
    struct Floor {float y;uint32_t open;};
    double x0=0,z0=0,step=4;int nx=0,nz=0;std::vector<int> first;std::vector<Floor> all;double way[WAYS][3];
    bool ready()const{return !all.empty();}
    static double soft(double a,double b,double x){x=std::clamp((x-a)/(b-a),0.,1.);return x*x*(3-2*x);}
    // trace(origin, direction, from, far, distance, height of the normal): the first body of the place
    template<class Trace> void make(const double lo[3],const double hi[3],Trace trace){
        for(int i=0;i<WAYS;++i){const double u=(i+.5)/WAYS,r=std::sqrt(u),f=i*2.399963229728653;way[i][0]=r*std::cos(f);way[i][1]=std::sqrt(1-u);way[i][2]=r*std::sin(f);}      // as many as the light they bring: each counts alike
        const double X=hi[0]-lo[0],Z=hi[2]-lo[2];step=std::max(4.,std::sqrt(X*Z/250000));nx=int(X/step)+2;nz=int(Z/step)+2;x0=lo[0];z0=lo[2];
        const double far=hi[1]-lo[1]+X+Z;std::vector<std::vector<Floor>> column(size_t(nx)*nz);std::atomic<int> next{0};std::vector<std::thread> t;
        const auto work=[&]{for(int j;(j=next++)<nz;)for(int i=0;i<nx;++i){
            const double x=x0+i*step,z=z0+j*step;auto& c=column[size_t(j)*nx+i];double y=hi[1]+3,above=1e9;
            for(int n=0;n<40;++n){const double o[3]={x,y,z},d[3]={0,-1,0};double at=0,up=0;if(!trace(o,d,.02,far,at,up))break;y-=at;above+=at;
                if(above>=2.2&&up>.9){Floor q{float(y),0};const double e[3]={x,y+.3,z};for(int k=0;k<WAYS;++k){double a,b;if(!trace(e,way[k],.001,far,a,b))q.open|=1u<<k;}c.push_back(q);}
                if(at>.3)above=0;}}};
        for(int k=0;k<8;++k)t.emplace_back(work);for(auto& q:t)q.join();
        first.assign(column.size()+1,0);for(size_t i=0;i<column.size();++i){first[i]=int(all.size());all.insert(all.end(),column[i].begin(),column[i].end());}first[column.size()]=int(all.size());
    }
    const Floor* under(int i,int j,double y,double deep)const{if(i<0||j<0||i>=nx||j>=nz)return nullptr;const Floor* best=nullptr;const size_t c=size_t(j)*nx+i;for(int k=first[c];k<first[c+1];++k)if(all[size_t(k)].y<=y&&all[size_t(k)].y>y-deep&&(!best||all[size_t(k)].y>best->y))best=&all[size_t(k)];return best;}
    struct Seen {bool any=false;double sky=0,y=0,sun[2]={0,0};};
    // The floor below x,y,z, at most deep metres down, smoothly between the cells. covered: floors without any sky count too (under a roof, not inside a house wall).
    Seen at(double x,double y,double z,double deep,bool covered,const double (*suns)[3]=nullptr)const{
        Seen r;if(!ready())return r;const double a=(x-x0)/step,b=(z-z0)/step;const int i=int(std::floor(a)),j=int(std::floor(b));const Floor* q[4];double w[4],sum=0,top=-1e9;
        for(int k=0;k<4;++k){q[k]=under(i+(k&1),j+(k>>1),y+.6,deep+.6);w[k]=((k&1)?a-i:1-a+i)*((k>>1)?b-j:1-b+j)+1e-4;if(q[k]&&!covered&&!q[k]->open)q[k]=nullptr;}
        double most=0;for(int k=0;k<4;++k)if(q[k]&&w[k]>most){most=w[k];top=q[k]->y;}      // the level of the nearest cell; others count only if they are on it
        for(int k=0;k<4;++k){if(!q[k]||std::abs(q[k]->y-top)>1.2)continue;sum+=w[k];r.y+=w[k]*q[k]->y;r.sky+=w[k]*__builtin_popcount(q[k]->open)/double(WAYS);
            if(suns)for(int s=0;s<2;++s){double in=0,of=0;for(int n=0;n<WAYS;++n){const double e=std::exp(9*(way[n][0]*suns[s][0]+way[n][1]*suns[s][1]+way[n][2]*suns[s][2]-1));of+=e;if(q[k]->open>>n&1)in+=e;}r.sun[s]+=w[k]*in/std::max(1e-30,of);}}      // round the sun, some 20 degrees wide: as it moves, the light grows and fades, nothing jumps
        if(sum>0){r.any=true;r.sky/=sum;r.y/=sum;r.sun[0]/=sum;r.sun[1]/=sum;}return r;
    }
    // How strongly a lamp at x,y,z burns, 0 to 1. s: the suns in the place's axes. Reaches 1 before both suns are so low that every lamp burns anyway.
    double burns(double x,double y,double z,const double (*s)[3])const{
        const double night=(1-soft(.05,.15,s[0][1]))*(1-soft(.02,.10,s[1][1]));const Seen q=at(x,y,z,14,true,s);if(!q.any)return night;
        const double day=skyLight()*(q.sky*soft(-.10,.25,std::max(s[0][1],.3*s[1][1])))+std::max(0.,s[0][1])*q.sun[0]+.1*std::max(0.,s[1][1])*q.sun[1],full=lampsBelow();return std::max(night,1-soft(full,2*full,day));
    }
};
}
