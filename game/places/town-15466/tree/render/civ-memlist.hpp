#pragma once
// PERI_CIV_MEMLIST=1: once, when the town stands: what its stored parts are made of, and how much of it is the same thing stored again. Only counts, changes nothing. In no release.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
namespace civ {
inline void memlist(const Forest& f){
    const char* n=std::getenv("PERI_CIV_MEMLIST");if(!n||*n!='1')return;
    const auto key=[](const void* p,size_t b){return std::string(static_cast<const char*>(p),b);};
    size_t solids=0,slack=0,copies=0,beds=0,nodes=0,orders=0,zero=0,upright=0,plain=0;std::unordered_set<std::string> axes,shape,sizes,whole;std::unordered_map<std::string,size_t> form;std::unordered_map<int,size_t> kinds;
    std::vector<std::pair<size_t,int>> big;size_t twice=0;
    for(size_t i=0;i<f.part.size();++i){const Part& p=f.part[i];std::string all;
        for(const Solid& s:p.solid){double a[9]={s.u.x,s.u.y,s.u.z,s.v.x,s.v.y,s.v.z,s.w.x,s.w.y,s.w.z};axes.insert(key(a,sizeof a));shape.insert(key(s.s,sizeof s.s));double h[3]={s.h.x,s.h.y,s.h.z};sizes.insert(key(h,sizeof h));
            bool z=true;for(double q:s.s)z&=q==0;zero+=z;upright+=a[0]==1&&a[4]==1&&std::abs(a[8])==1;plain+=z&&s.kind==Box;++kinds[s.kind];double k[7]={s.c.x,s.c.y,s.c.z,h[0],h[1],h[2],double(s.mat)};all+=key(k,sizeof k)+key(a,sizeof a)+key(s.s,sizeof s.s);double b[4]={h[0],h[1],h[2],double(s.mat)};whole.insert(key(b,sizeof b)+key(a,sizeof a)+key(s.s,sizeof s.s));}
        const size_t b=p.solid.size()*sizeof(Solid)+p.copy.size()*sizeof(Copy)+p.bed.size()*sizeof(Bed)+p.node.size()*sizeof(Part::Node)+p.order.size()*sizeof(int);
        slack+=(p.solid.capacity()-p.solid.size())*sizeof(Solid)+(p.copy.capacity()-p.copy.size())*sizeof(Copy)+(p.node.capacity()-p.node.size())*sizeof(Part::Node)+(p.order.capacity()-p.order.size())*sizeof(int)+(p.bed.capacity()-p.bed.size())*sizeof(Bed);
        solids+=p.solid.size();copies+=p.copy.size();beds+=p.bed.size();nodes+=p.node.size();orders+=p.order.size();big.push_back({b,int(i)});
        for(const Copy& c:p.copy)all+=key(&c.part,sizeof c.part)+key(&c.at,sizeof c.at)+key(&c.u,sizeof c.u);if(!all.empty()&&form[all]++)twice+=b;}
    const double M=1048576.;std::fprintf(stderr,"PERI_CIV MEMLIST bodies %zu of %zu bytes: %.1f MB; copies %zu: %.1f MB; beds %zu: %.1f MB; boxes %zu: %.1f MB; order %.1f MB; unused room %.1f MB\n",solids,sizeof(Solid),solids*sizeof(Solid)/M,copies,copies*sizeof(Copy)/M,beds,beds*sizeof(Bed)/M,nodes,nodes*sizeof(Part::Node)/M,orders*4/M,slack/M);
    std::fprintf(stderr,"PERI_CIV MEMLIST different axes %zu, different shapes %zu, different sizes %zu, different bodies apart from their place %zu; shape all zero %.1f %%, upright %.1f %%, plain boxes %.1f %%\n",axes.size(),shape.size(),sizes.size(),whole.size(),100.*zero/std::max<size_t>(1,solids),100.*upright/std::max<size_t>(1,solids),100.*plain/std::max<size_t>(1,solids));
    std::fprintf(stderr,"PERI_CIV MEMLIST parts stored again exactly: %.1f MB\n",twice/M);
    std::sort(big.rbegin(),big.rend());size_t sum=0,tot=0;for(auto& q:big)tot+=q.first;for(size_t i=0;i<big.size();++i){sum+=big[i].first;if(i<12||i==49||i==99||i==199||i==399||i==799||i==1599)std::fprintf(stderr,"PERI_CIV MEMLIST part %d: %zu bodies, %zu copies, %.2f MB; the largest %zu together %.1f of %.1f MB\n",big[i].second,f.part[size_t(big[i].second)].solid.size(),f.part[size_t(big[i].second)].copy.size(),big[i].first/M,i+1,sum/M,tot/M);}
    std::vector<std::pair<size_t,int>> k;for(auto& q:kinds)k.push_back({q.second,q.first});std::sort(k.rbegin(),k.rend());for(size_t i=0;i<k.size()&&i<10;++i)std::fprintf(stderr,"PERI_CIV MEMLIST kind %d: %zu bodies\n",k[i].second,k[i].first);
}
}
