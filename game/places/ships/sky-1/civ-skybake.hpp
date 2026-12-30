#pragma once
// sky-1, 22 December 2026 14:26. For check pictures. Border steps 5.7 %, limit 1 %, being checked; test skies, not the engine's sky. This copy never changes; the next version gets a folder of its own.
#include "civ-sky.hpp"
#include <array>
#include <atomic>
#include <functional>
#include <thread>
#include <unordered_map>
// Computes the stored sky (civ-sky.hpp) for one still picture: want() for every pixel, then bake(), then read(). No renderer type, no kit type, no camera.
// Metres and axes: the city's own, the same in want(), in both callbacks and in read(). Only things that stand still may be met.
// Each cell has its own turn of rays. What is farther than 4 cells is averaged with 5 x 5 neighbours of the same face; what is nearer stays the cell's own.
namespace peri::civ {
struct SkyBake {
    // Nearest face within far: true normal as the body has it, NOT turned towards the ray (a start inside a body is told by it)
    using Face=bool(*)(const void* scene,const double* from,const double* way,double far,double& t,double* normal);
    // One ray of light. True: it leaves the city. Else first: metres to the first wall; sky: that wall's light for a sky of brightness 1, with its colour; sun: the same for each sun at strength 1.
    // number, turn 0..1 and spin 0..1 choose further directions: use them as civ-city.cpp's look() uses q, j1 and j2
    using Look=bool(*)(const void* scene,int number,double turn,double spin,const double* from,const double* way,double& first,double* sky,double (*sun)[3]);
    const void* scene=nullptr;Face face=nullptr;Look look=nullptr;int rays=64,threads=4;bool colour=true;    // colour: keep suns and wall colour too (12 bytes a cell instead of 4)
    struct Result {size_t blocks=0,cells=0,nodes=0;double inside=0;} result;
    static constexpr double close=4;static constexpr int wide=2;
    void want(const SkyStore& s,const float* p,const float* n,float far){int l=0;const float w=far*s.pixel*s.pixels;while(l+1<SkyStore::levels&&w>=SkyStore::size(l+1))l++;ask(key(p,n,l));if(l+1<SkyStore::levels&&w>1.62f*SkyStore::size(l))ask(key(p,n,l+1));}
    void bake(SkyStore& store){
        std::sort(asked.begin(),asked.end());asked.erase(std::unique(asked.begin(),asked.end()),asked.end());std::vector<Id> id;std::unordered_map<int64_t,int> index;std::vector<std::array<int,81>> of(asked.size());
        for(size_t b=0;b<asked.size();b++)for(int k=0;k<81;k++){const int64_t q=asked[b];const Id n{int(q>>60&7),int(q>>57&7),part(q,38)*8+k%9,part(q,19)*8+k/9,part(q,0)};const auto r=index.emplace(key(n),int(id.size()));if(r.second)id.push_back(n);of[b][k]=r.first->second;}
        std::vector<Raw> raw(id.size());std::atomic<size_t> in{0},out{0};parallel(id.size(),[&](size_t i){raw[i]=node(id[i],in,out);});
        struct Done {float v[5],more[5];};std::vector<Done> done(id.size());parallel(id.size(),[&](size_t i){finish(id,index,raw,int(i),done[i].v,done[i].more);});
        for(size_t b=0;b<asked.size();b++){float v[81][5],m[81][5];bool there[81];for(int k=0;k<81;k++){const int i=of[b][k];there[k]=raw[i].there;std::memcpy(v[k],done[i].v,20);std::memcpy(m[k],done[i].more,20);}store.add(asked[b],v,there,.0025f,colour?m:nullptr);}
        result={asked.size(),0,0,100.*in/std::max<size_t>(1,in+out)};for(auto& r:raw)result.nodes+=r.there;result.cells=store.value.size();asked.clear();seen.clear();last=-1;}
    // Pixels, up to 16: what civ-city.hpp's Hits takes. sky; around = colour x wall light for a sky of 1; bounce per sun. Every count of "live" bits
    static void read(const SkyStore& s,const float* const p[3],const float* const n[3],const float* far,int count,unsigned live,float* sky,float* const around[3],float* const bounce[2][3],float* const toward[3]=nullptr){
        for(int b=0;b<count;b+=8){const int mine=int(live>>b&255);if(!mine)continue;alignas(32) float a[7][8];for(int i=0;i<8;i++){const bool on=mine>>i&1;for(int c=0;c<3;c++)a[c][i]=on?p[c][b+i]:0,a[3+c][i]=on?n[c][b+i]:float(c==1);a[6][i]=on?far[b+i]:1;}
            const __m256 P[3]={_mm256_load_ps(a[0]),_mm256_load_ps(a[1]),_mm256_load_ps(a[2])},N[3]={_mm256_load_ps(a[3]),_mm256_load_ps(a[4]),_mm256_load_ps(a[5])};SkyStore::Seen q=s.at(P,N,_mm256_load_ps(a[6]),mine);alignas(32) float v[SkyStore::parts][8];for(int c=0;c<SkyStore::parts;c++)_mm256_store_ps(v[c],SkyStore::each(q)[c]);
            for(int i=0;i<8;i++)if(mine>>i&1){sky[b+i]=v[0][i];for(int c=0;c<3;c++){around[c][b+i]=v[4][i]*v[7+c][i];for(int k=0;k<2;k++)bounce[k][c][b+i]=v[5+k][i]*v[7+c][i];if(toward)toward[c][b+i]=v[1+c][i];}}}}
private:
    struct Id {int l,f,U,V,C;};struct Raw {bool there=false;float free=1,far[13]{},own[9]{},p[3]{},n[3]{};};          // far: open, direction 3, sky 3, suns 6
    std::vector<int64_t> asked;std::unordered_map<int64_t,char> seen;int64_t last=-1;
    void ask(int64_t k){if(k==last)return;last=k;if(seen.emplace(k,1).second)asked.push_back(k);}
    static int part(int64_t k,int shift){const int v=int(k>>shift&0x7ffff);return v>=0x40000?v-0x80000:v;}
    static int64_t key(const Id& n){return int64_t(n.l)<<61|int64_t(n.f)<<58|int64_t((n.U+(1<<19))&0xfffff)<<38|int64_t((n.V+(1<<19))&0xfffff)<<18|int64_t((n.C+(1<<17))&0x3ffff);}
    static int64_t key(const float* p,const float* n,int l){const float x=std::fabs(n[0]),y=std::fabs(n[1]),z=std::fabs(n[2]);const int a=x>y&&x>z?0:y>z?1:2,u=(a+1)%3,v=(a+2)%3;const float r=SkyStore::inverse()[l];return SkyStore::keyOf(l,a*2+(n[a]>0),int(std::floor((p[u]*r-.5f)*.125f)),int(std::floor((p[v]*r-.5f)*.125f)),int(std::floor(std::fma(p[a]*r,.5f,SkyStore::shift))));}
    static double frac(double x){return x-std::floor(x);}
    void parallel(size_t n,const std::function<void(size_t)>& f)const{std::atomic<size_t> next{0};std::vector<std::thread> t;for(int k=0;k<threads;k++)t.emplace_back([&]{for(size_t i;(i=next.fetch_add(32))<n;)for(size_t j=i;j<std::min(n,i+32);j++)f(j);});for(auto& x:t)x.join();}
    Raw node(const Id& id,std::atomic<size_t>& in,std::atomic<size_t>& out)const{
        const int a=id.f>>1,u=(a+1)%3,v=(a+2)%3;const double h=SkyStore::size(id.l),sign=id.f&1?1:-1,low=(id.C-SkyStore::shift)*2*h,high=low+2*h;struct Spot {double p[3],n[3],deep;} at[4];int found=0;
        // From just above the layer inwards, through what lies above it; only faces that look out count
        const auto probe=[&](double x,double y){double o[3],d[3]{};o[u]=(id.U+.5+x)*h;o[v]=(id.V+.5+y)*h;o[a]=sign>0?high+h:low-h;d[a]=-sign;double left=4*h;for(int turn=0;turn<4&&left>0;turn++){double t=left;Spot s;if(!face(scene,o,d,left,t,s.n))return;for(int c=0;c<3;c++)s.p[c]=o[c]+d[c]*t;s.deep=s.p[a];const double na=s.n[a]*sign,more=na<.99?.5*h:0;if(na<=0)in++;else{out++;if(na>=.35&&s.deep>=low-more&&s.deep<high+more){at[found++]=s;return;}}for(int c=0;c<3;c++)o[c]=s.p[c]+d[c]*1e-4;left-=t+1e-4;}};
        static const double off[4][2]={{-.125,-.375},{.375,-.125},{-.375,.125},{.125,.375}};for(auto& o:off)probe(o[0],o[1]);for(int k=0;k<25&&!found;k++)probe((k%5-2)*.2,(k/5-2)*.2);
        Raw r;if(!found)return r;int best=0,votes=0;for(int k=0;k<found;k++){int c=0;for(int q=0;q<found;q++)c+=std::fabs(at[q].deep-at[k].deep)<.25*h+.01;if(c>votes||(c==votes&&(at[k].deep-at[best].deep)*sign>0))best=k,votes=c;}int m=0;const double base=at[best].deep;for(int k=0;k<found;k++)if(std::fabs(at[k].deep-base)<.25*h+.01)at[m++]=at[k];
        const double j1=frac(.5+.7548777*id.U+.5698403*id.V),j2=frac(.5+.8191725*id.U+.6710436*id.V);double far[13]{},own[9]{};int near=0;
        for(int q=0;q<rays;q++){const Spot& s=at[q%m];const double* n=s.n;double e1[3],e2[3];{const double k=std::fabs(n[1])<.9?1:0,w[3]={1-k,k,0};for(int c=0;c<3;c++)e1[c]=w[(c+1)%3]*n[(c+2)%3]-w[(c+2)%3]*n[(c+1)%3];const double g=1/std::sqrt(e1[0]*e1[0]+e1[1]*e1[1]+e1[2]*e1[2]);for(double& c:e1)c*=g;for(int c=0;c<3;c++)e2[c]=n[(c+1)%3]*e1[(c+2)%3]-n[(c+2)%3]*e1[(c+1)%3];}
            const double b2=(q+j1)/rays,b=std::sqrt(b2),z=std::sqrt(1-b2),t=2.399963229728653*q+6.283185307179586*j2;double o[3],w[3];for(int c=0;c<3;c++)o[c]=s.p[c]+n[c]*.004,w[c]=n[c]*z+e1[c]*(b*std::cos(t))+e2[c]*(b*std::sin(t));
            double first=1e9,sky[3]{},sun[2][3]{};if(look(scene,q,j1,j2,o,w,first,sky,sun)){far[0]++;for(int c=0;c<3;c++)far[1+c]+=w[c];continue;}const bool by=first<close*h;near+=by;double* to=by?own:far+4;for(int c=0;c<3;c++)to[c]+=sky[c],to[3+c]+=sun[0][c],to[6+c]+=sun[1][c];}
        const int left=rays-near;r.there=true;r.free=float(left)/rays;for(int c=0;c<9;c++)r.own[c]=float(own[c]/rays);if(left)for(int c=0;c<13;c++)r.far[c]=float(far[c]/left);for(int c=0;c<3;c++)r.p[c]=float(at[0].p[c]),r.n[c]=float(at[0].n[c]);return r;}
    static void finish(const std::vector<Id>& id,const std::unordered_map<int64_t,int>& index,const std::vector<Raw>& raw,int i,float* v,float* more){
        const Raw& r=raw[i];for(int c=0;c<5;c++)v[c]=more[c]=0;if(!r.there)return;double s[13]{},sum=0;const float h=SkyStore::size(id[i].l);
        for(int y=-wide;y<=wide;y++)for(int x=-wide;x<=wide;x++){int j=i;if(x||y){Id n=id[i];n.U+=x;n.V+=y;const auto it=index.find(key(n));if(it==index.end())continue;j=it->second;}const Raw& q=raw[j];if(!q.there||q.free<=0)continue;if(j!=i){if(r.n[0]*q.n[0]+r.n[1]*q.n[1]+r.n[2]*q.n[2]<.95f)continue;float e=0;for(int c=0;c<3;c++)e+=(q.p[c]-r.p[c])*r.n[c];if(std::fabs(e)>.3f*h)continue;}for(int c=0;c<13;c++)s[c]+=double(q.free)*q.far[c];sum+=q.free;}
        double g[13]{};if(sum>0)for(int c=0;c<13;c++)g[c]=s[c]/sum*r.free;for(int c=0;c<9;c++)g[4+c]+=r.own[c];const auto light=[](const double* c){return .2126*c[0]+.7152*c[1]+.0722*c[2];};
        v[0]=float(g[0]);for(int c=0;c<3;c++)v[1+c]=g[0]>1e-6?float(g[1+c]/g[0]):r.n[c];v[4]=float(light(g+4));more[0]=float(light(g+7));more[1]=float(light(g+10));double all[3];for(int c=0;c<3;c++)all[c]=g[4+c]+g[7+c]+g[10+c];const double k=light(all);for(int c=0;c<3;c++)more[2+c]=k>1e-9?float(all[c]/k):1.f;}
};
}
