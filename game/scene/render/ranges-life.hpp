#pragma once
#include "parts.hpp"
// Included by fields.hpp in namespace peri::geo, after the brook solver.
// Plants on new land. The life map was solved for the older land and holds nothing in the open sea.
// What grows there follows from the same solution: the mean cover the solver found on all land of the
// same warmth (latitude) and rain. The file and its header stay untouched; only this process's private
// copy of the few cells under new land is filled, before the first ray.
namespace newland {
struct Climate {
    static constexpr int warm=16,rains=8,kinds=11;
    double sum[warm][rains][kinds]{},count[warm][rains]{};
    static void site(int N,int i,int j,double* p){
        double x=(i-.5)/(.5*N)-1.,z=(j-.5)/(.5*N)-1.,y=1.-std::abs(x)-std::abs(z),f=std::max(0.,-y);
        x+=x<0?f:-f;z+=z<0?f:-f;
        const double r=1./std::sqrt(x*x+y*y+z*z);p[0]=x*r;p[1]=y*r;p[2]=z*r;
    }
    static double rain(const double* p){
        const auto& rock=plates::pelagos();
        if(!rock.channels)return .5;
        const int N=int(rock.header->n);
        const double a=1./(std::abs(p[0])+std::abs(p[1])+std::abs(p[2])),f=std::max(0.,-p[1]);
        const int i=std::clamp(int((1.+(p[0]+(p[0]<0?-f:f))*a)*.5*N+1.),0,N+1),j=std::clamp(int((1.+(p[2]+(p[2]<0?-f:f))*a)*.5*N+1.),0,N+1);
        return double((rock.channels[i+size_t(j)*(N+2)]>>27)&31)/31.;
    }
    static double warmth(const double* p){const double l=biosphere::latitude(p[0],p[1],p[2]);return std::min(15.999,16.*l*l);}
};
inline const bool planted=[]{
#ifdef NEWLAND_BARE   // only for measuring what the filled cells change
    return false;
#endif
    const auto& life=biosphere::active;
    bool any=false;for(const auto& q:ranges::active.list)any|=q.body==0;
    if(!any||!life.header)return false;
    const int N=int(life.header->n),W=N+2;
    auto law=std::make_unique<Climate>();
    auto* tree=const_cast<uint32_t*>(life.trees);auto* herb=const_cast<uint32_t*>(life.herbs);auto* rule=const_cast<uint32_t*>(life.regime);
    for(int j=1;j<=N;j++)for(int i=1;i<=N;i++){
        const size_t k=size_t(j)*W+i;
        if(!(tree[k]|herb[k]))continue;
        double p[3];Climate::site(N,i,j,p);
        const int a=int(Climate::warmth(p)),b=std::min(7,int(8.*Climate::rain(p)));
        auto* s=law->sum[a][b];
        for(int c=0;c<4;c++){s[c]+=(tree[k]>>(8*c))&255;s[4+c]+=(herb[k]>>(8*c))&255;if(rule&&c<3)s[8+c]+=(rule[k]>>(8*c))&255;}
        law->count[a][b]+=1.;
    }
    // New land and the cells beside it, so that a shore is not half empty.
    std::vector<size_t> fill;
    const double cell=2.*hydro::R/N;
    std::vector<uint8_t> land(size_t(W)*W);
    for(int j=2;j<N;j++)for(int i=2;i<N;i++){
        double p[3];Climate::site(N,i,j,p);
        if((tree[size_t(j)*W+i]|herb[size_t(j)*W+i])||!ranges::covers(0,p[0]*hydro::R,p[1]*hydro::R,p[2]*hydro::R,cell))continue;
        bool dry=false;
        for(int v=0;v<4&&!dry;v++)for(int u=0;u<4&&!dry;u++){
            double x=(i-.875+.25*u)/(.5*N)-1.,z=(j-.875+.25*v)/(.5*N)-1.,y=1.-std::abs(x)-std::abs(z),f=std::max(0.,-y);
            x+=x<0?f:-f;z+=z<0?f:-f;const double r=hydro::R/std::sqrt(x*x+y*y+z*z);
            dry=ranges::height(0,x*r,y*r,z*r)!=0.&&hydro::elevation(x*r,y*r,z*r)>hydro::sea;
        }
        if(dry)for(int v=-1;v<2;v++)for(int u=-1;u<2;u++)land[size_t(j+v)*W+i+u]=1;
    }
    for(size_t k=0;k<land.size();k++)if(land[k]&&!(tree[k]|herb[k]))fill.push_back(k);
    if(fill.empty())return false;
    void* base=const_cast<biosphere::Header*>(life.header);
    if(mprotect(base,life.bytes,PROT_READ|PROT_WRITE)!=0)throw std::runtime_error("PERI_RANGES cannot plant new land");
    for(size_t k:fill){
        double p[3];Climate::site(N,int(k%W),int(k/W),p);
        const double a=std::clamp(Climate::warmth(p)-.5,0.,15.),b=std::clamp(8.*Climate::rain(p)-.5,0.,7.);
        double mean[Climate::kinds]{},weight=0;
        for(int v=0;v<2;v++)for(int u=0;u<2;u++){
            const int m=std::min(15,int(a)+v),r=std::min(7,int(b)+u);
            const double w=(v?a-std::floor(a):1-a+std::floor(a))*(u?b-std::floor(b):1-b+std::floor(b));
            if(w<=0||law->count[m][r]<40)continue;
            weight+=w;for(int c=0;c<Climate::kinds;c++)mean[c]+=w*law->sum[m][r][c]/law->count[m][r];
        }
        if(weight<=0)continue;
        uint32_t t=0,h=0,q=0;
        for(int c=0;c<4;c++){t|=uint32_t(std::min(255.,mean[c]/weight+.5))<<(8*c);h|=uint32_t(std::min(255.,mean[4+c]/weight+.5))<<(8*c);if(c<3)q|=uint32_t(std::min(255.,mean[8+c]/weight+.5))<<(8*c);}
        tree[k]=t;herb[k]=h;if(rule)rule[k]=(rule[k]&0xff000000u)|q;
    }
    mprotect(base,life.bytes,PROT_READ);
    return true;
}();
// The crust map gives every district its height over the sea: soil, tree line and rock read it. New land has none yet.
inline const bool raised=[]{
#ifdef NEWLAND_BARE   // only for measuring what the filled cells change
    return false;
#endif
    const auto& rock=plates::pelagos();
    bool any=false;for(const auto& q:ranges::active.list)any|=q.body==0;
    if(!any||!rock.channels)return false;
    const int N=int(rock.header->n),W=N+2;auto* word=const_cast<uint32_t*>(rock.channels);
    const double cell=2.*hydro::R/N;
    std::vector<std::pair<size_t,uint32_t>> fill;
    for(int j=2;j<N;j++)for(int i=2;i<N;i++){
        const size_t k=size_t(j)*W+i;double p[3];
        if(word[k]&(32767u|1u<<18))continue;
        Climate::site(N,i,j,p);
        if(!ranges::covers(0,p[0]*hydro::R,p[1]*hydro::R,p[2]*hydro::R,cell))continue;
        double sum=0;int dry=0;
        for(int v=0;v<4;v++)for(int u=0;u<4;u++){
            double x=(i-.875+.25*u)/(.5*N)-1.,z=(j-.875+.25*v)/(.5*N)-1.,y=1.-std::abs(x)-std::abs(z),f=std::max(0.,-y);
            x+=x<0?f:-f;z+=z<0?f:-f;const double r=hydro::R/std::sqrt(x*x+y*y+z*z);
            if(ranges::height(0,x*r,y*r,z*r)==0.)continue;
            const double h=hydro::elevation(x*r,y*r,z*r)-hydro::sea;
            if(h>0){sum+=h;dry++;}
        }
        // The mean of the dry part: water between the islands does not lower their soil.
        if(dry)fill.push_back({k,uint32_t(std::clamp(3.*sum/dry,3.,32767.))});
    }
    if(fill.empty())return false;
    void* base=const_cast<plates::Header*>(rock.header);
    if(mprotect(base,rock.bytes,PROT_READ|PROT_WRITE)!=0)throw std::runtime_error("PERI_RANGES cannot raise new land");
    for(auto [k,h]:fill)word[k]|=h;
    mprotect(base,rock.bytes,PROT_READ);
    return true;
}();
// Rock flour in the water of one land. Ice lies where the year's mean at that height stays below freezing and enough falls; its melt runs down the
// solved ground to the water, stains it there and settles on the way out (half of it every 6 km). 0 where no ice drains to.
IN_FRAME std::vector<float> milk(const ranges::Range& q,const std::vector<uint8_t>& dry,const std::vector<float>& tall)
#ifdef PART_FRAME
{
    constexpr int M=Shelter::M;const double cell=2.*q.half/M;const size_t all=size_t(M)*M;
    std::vector<float> ice(all),out(all);std::vector<int> to(all,-1),order;std::vector<uint8_t> seen(all);
    using Step=std::pair<float,int>;std::vector<Step> heap;const auto later=[](const Step& a,const Step& b){return a.first>b.first||(a.first==b.first&&a.second>b.second);};
    double total=0;
    for(int j=0;j<M;j++)for(int i=0;i<M;i++){
        const int k=j*M+i;
        if(!dry[size_t(k)]){seen[size_t(k)]=1;heap.push_back({tall[size_t(k)],k});continue;}
        const double u=(i+.5)*cell-q.half,v=(j+.5)*cell-q.half;double p[3],r=0;
        for(int a=0;a<3;a++){p[a]=q.c[a]*hydro::R+q.e[a]*u+q.f[a]*v;r+=p[a]*p[a];}
        r=1./std::sqrt(r);const auto w=biome::suitability(p[0]*r,p[1]*r,p[2]*r,double(tall[size_t(k)]));
        ice[size_t(k)]=float(biome::detail::gate(0,-4,w.annualC)*biome::detail::gate(.02,.48,w.supply)*cell*cell*1e-6);total+=ice[size_t(k)];
    }
    std::make_heap(heap.begin(),heap.end(),later);
    while(!heap.empty()){
        std::pop_heap(heap.begin(),heap.end(),later);const auto [h,k]=heap.back();heap.pop_back();
        if(dry[size_t(k)])order.push_back(k);
        const int i=k%M,j=k/M;
        for(int b=-1;b<2;b++)for(int a=-1;a<2;a++){
            if(i+a<0||j+b<0||i+a>=M||j+b>=M)continue;
            const int n=(j+b)*M+i+a;if(seen[size_t(n)])continue;
            seen[size_t(n)]=1;to[size_t(n)]=k;heap.push_back({std::max(h,tall[size_t(n)]),n});std::push_heap(heap.begin(),heap.end(),later);
        }
    }
    for(size_t z=order.size();z-->0;){const int k=order[z];ice[size_t(to[size_t(k)])]+=ice[size_t(k)];}
    for(size_t k=0;k<all;k++)if(!dry[k])out[k]=1.f-std::exp(-ice[k]/4.f);
    const float side=float(std::exp2(-cell/6000.)),corner=float(std::exp2(-cell*1.41421356/6000.));
    for(int turn=0;turn<12;turn++){      // along the water only, back and forth
        const bool back=turn&1;
        for(int z=0;z<M*M;z++){
            const int k=back?M*M-1-z:z,i=k%M,j=k/M;if(dry[size_t(k)])continue;
            for(int b=-1;b<2;b++)for(int a=-1;a<2;a++)if((a||b)&&i+a>=0&&j+b>=0&&i+a<M&&j+b<M&&!dry[size_t(k+b*M+a)])out[size_t(k)]=std::max(out[size_t(k)],out[size_t(k+b*M+a)]*(a&&b?corner:side));
        }
    }
    float most=0;for(float x:out)most=std::max(most,x);
    // Shore cells take the state of the water beside them.
    for(int turn=0;turn<2;turn++){auto o=out;for(int j=1;j<M-1;j++)for(int i=1;i<M-1;i++){const size_t k=size_t(j)*M+i;if(dry[k]&&o[k]==0.f){float s=0;int n=0;for(int b=-1;b<2;b++)for(int a=-1;a<2;a++){const size_t m=k+size_t(b*M+a);if(!dry[m]||o[m]>0.f){s+=o[m];n++;}}if(n)out[k]=s/n;}}}
    if(const char* s=std::getenv("PERI_MILK_SAY");s&&*s=='1'){
        float peak=0;for(float h:tall)peak=std::max(peak,h);
        std::fprintf(stderr,"MILK land at %.4f %.4f %.4f: highest %.0f m, ice %.1f km2, strongest %.2f\n",q.c[0],q.c[1],q.c[2],peak,total,most);
    }
    return out;
}
#else
;
#endif
// How open each stretch of water lies (ranges-shelter.hpp).
inline const bool sheltered=[]{
    constexpr int M=Shelter::M;auto& lands=shelter.lands;

        for(const auto& q:ranges::active.list){
            if(q.body!=0)continue;
            Shelter::Land l{&q,std::vector<float>(size_t(M)*M,1.f)};
            const double cell=2.*q.half/M;std::vector<uint8_t> dry(size_t(M)*M);std::vector<float> tall(size_t(M)*M);bool any=false;double high=0;
            for(int j=0;j<M;j++)for(int i=0;i<M;i++){
                int up=0;
                for(int b=0;b<2;b++)for(int a=0;a<2;a++){
                    const double u=(i+.25+.5*a)*cell-q.half,v=(j+.25+.5*b)*cell-q.half;double p[3];
                    for(int k=0;k<3;k++)p[k]=q.c[k]*hydro::R+q.e[k]*u+q.f[k]*v;
                    const double r=hydro::R/std::sqrt(p[0]*p[0]+p[1]*p[1]+p[2]*p[2]);
                    const double z=hydro::elevation(p[0]*r,p[1]*r,p[2]*r);up+=z>hydro::sea;high=std::max(high,z-hydro::sea);tall[size_t(j)*M+i]+=float(.25*(z-hydro::sea));
                }
                dry[size_t(j)*M+i]=up>1;any|=up>1;
            }
            if(!any)continue;
            l.walls=high>600.;
            std::vector<float> h(size_t(M)*M,-1.f);
            for(int j=0;j<M;j++)for(int i=0;i<M;i++){
                if(dry[size_t(j)*M+i])continue;
                double sum=0;
                for(int d=0;d<16;d++){
                    const double c=std::cos(d*.39269908169872414),s=std::sin(d*.39269908169872414);double way=.6*cell;bool out=false;
                    for(double t=1;;t+=1.){
                        const int a=int(std::floor(i+.5+t*c)),b=int(std::floor(j+.5+t*s));
                        if(a<0||b<0||a>=M||b>=M){out=true;break;}
                        if(dry[size_t(b)*M+a])break;
                        way+=cell;
                    }
                    sum+=out?1.:std::min(1.,way/300e3);
                }
                h[size_t(j)*M+i]=float(std::sqrt(sum/16));
            }
            // A shore cell takes the state of the water beside it.
            for(int turn=0;turn<2;turn++){auto o=h;for(int j=1;j<M-1;j++)for(int i=1;i<M-1;i++)if(o[size_t(j)*M+i]<0){float s=0;int n=0;for(int b=-1;b<2;b++)for(int a=-1;a<2;a++){float x=o[size_t(j+b)*M+i+a];if(x>=0){s+=x;n++;}}if(n)h[size_t(j)*M+i]=s/n;}}
            for(size_t k=0;k<h.size();k++)l.open[k]=h[k]<0?.05f:h[k];
            for(int e=0;e<M;e++)l.open[size_t(e)]=l.open[size_t(M-1)*M+e]=l.open[size_t(e)*M]=l.open[size_t(e)*M+M-1]=1.f;
            if(l.walls)l.flour=milk(q,dry,tall);
            lands.push_back(std::move(l));
        }
        return !lands.empty();
}();
}
