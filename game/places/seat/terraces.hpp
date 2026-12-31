#pragma once
// THE RULE for steep ground beside houses, in every town that stands on the ground: nobody leaves a slope as it is where people live. Along lines of one height stand dry walls, each with a level strip of soil up to the foot of the next one.
// So a hill is a flight of steps from afar and a row of gardens from near. Only fill, no cut: the ground stays what the seat says.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>
namespace seat {
struct Terrace {double x,z,ax,az,half,deep,low,top;bool home;};      // middle of the wall's face, direction along it (the hill to its left), half length, depth into the hill, foot of the wall, level of the soil; home: a house stands close by
struct Limits {double rise=2.8,least=.21,most=.95,reach=34,home=16;};      // height of a wall; the slopes that get one (12 to 43 degrees); how far from the nearest house or street people still walk to their garden
// ground(x,z): metres; built(x,z): something of the town lies over this point. x0..z1: the box of the town. rows(n,f): runs f(0..n-1), in any order
template<class Ground,class Built,class Rows> std::vector<Terrace> terraces(const Ground& ground,const Built& built,const Rows& rows,double x0,double z0,double x1,double z1,const Limits& q={}){
    constexpr double Cell=4,Fine=2;const int nx=int((x1-x0)/Cell)+1,nz=int((z1-z0)/Cell)+1;const auto at=[&](int i,int j){return size_t(j)*size_t(nx)+size_t(i);};
    // How far the next thing that people built is, in cells: two sweeps
    std::vector<std::uint16_t> far(size_t(nx)*size_t(nz),9999);rows(nz,[&](int j){for(int i=0;i<nx;++i)if(built(x0+(i+.5)*Cell,z0+(j+.5)*Cell))far[at(i,j)]=0;});
    const auto sweep=[&](int from,int to,int s){for(int j=from;j!=to;j+=s)for(int k=0;k<nx;++k){const int i=s>0?k:nx-1-k;std::uint16_t& f=far[at(i,j)];const auto from_=[&](int di,int dj,int c){const int a=i-s*di,b=j-s*dj;if(a>=0&&a<nx&&b>=0&&b<nz)f=std::min<int>(f,far[at(a,b)]+c);};from_(1,0,2);from_(0,1,2);from_(1,1,3);from_(-1,1,3);}};sweep(0,nz,1);sweep(nz-1,-1,-1);      // half cells
    const auto away=[&](double x,double z){const int i=int((x-x0)/Cell),j=int((z-z0)/Cell);return i<0||j<0||i>=nx||j>=nz?1e9:far[at(i,j)]*Cell/2;};
    // The ground every 2 m where a terrace may stand, evened out over 6 m: a wall runs in a calm line
    const int mx=int((x1-x0)/Fine)+1,mz=int((z1-z0)/Fine)+1;std::vector<float> raw(size_t(mx)*size_t(mz),NAN),h=raw;const auto on=[&](int i,int j){return size_t(j)*size_t(mx)+size_t(i);};
    rows(mz,[&](int j){for(int i=0;i<mx;++i)if(away(x0+i*Fine,z0+j*Fine)<=q.reach+8)raw[on(i,j)]=float(ground(x0+i*Fine,z0+j*Fine));});
    rows(mz,[&](int j){for(int i=0;i<mx;++i){double s=0,w=0;for(int b=std::max(0,j-2);b<=std::min(mz-1,j+2);++b)for(int a=std::max(0,i-2);a<=std::min(mx-1,i+2);++a)if(const float v=raw[on(a,b)];v==v){const double k=(3-std::abs(a-i))*(3-std::abs(b-j));s+=k*v;w+=k;}if(raw[on(i,j)]==raw[on(i,j)])h[on(i,j)]=float(s/w);}});
    const auto calm=[&](double x,double z){const double a=std::clamp((x-x0)/Fine,0.,mx-1.001),b=std::clamp((z-z0)/Fine,0.,mz-1.001);const int i=int(a),j=int(b);const double s=a-i,t=b-j;return (h[on(i,j)]*(1-s)+h[on(i+1,j)]*s)*(1-t)+(h[on(i,j+1)]*(1-s)+h[on(i+1,j+1)]*s)*t;};
    // The lines of one height, as chains of points on the sides of the cells
    struct End {double x,z;};struct Piece {std::uint64_t a,b;End p,r;};std::vector<std::vector<Piece>> found(static_cast<size_t>(mz));
    rows(mz-1,[&](int j){for(int i=0;i+1<mx;++i){const double v[4]={h[on(i,j)],h[on(i+1,j)],h[on(i+1,j+1)],h[on(i,j+1)]};if(!(v[0]==v[0]&&v[1]==v[1]&&v[2]==v[2]&&v[3]==v[3]))continue;const auto [lo,hi]=std::minmax_element(v,v+4);
        for(int k=int(std::ceil(*lo/q.rise));k*q.rise<*hi;++k){const double y=k*q.rise+1e-6;struct Cut {std::uint64_t id;End p;};std::vector<Cut> c;for(int s=0;s<4;++s){const double a=v[s],b=v[(s+1)%4];if((a<y)==(b<y))continue;const double t=(y-a)/(b-a);const int ci[5]={0,1,1,0,0},cj[5]={0,0,1,1,0};const int si=s==3?0:s==1?1:0,sj=s==2?1:0;
                c.push_back({(std::uint64_t(on(i+si,j+sj))*2+(s%2))*64+std::uint64_t(k&63),{x0+(i+ci[s]+(ci[s+1]-ci[s])*t)*Fine,z0+(j+cj[s]+(cj[s+1]-cj[s])*t)*Fine}});}
            // the higher ground always to the left of the way from a to b
            for(size_t e=0;e+1<c.size();e+=2){End a=c[e].p,b=c[e+1].p;std::uint64_t A=c[e].id,B=c[e+1].id;const double gx=(v[1]+v[2]-v[0]-v[3]),gz=(v[2]+v[3]-v[0]-v[1]);if(-(b.z-a.z)*gx+(b.x-a.x)*gz<0)std::swap(a,b),std::swap(A,B);found[size_t(j)].push_back({A,B,a,b});}}}});
    std::vector<Piece> all;for(auto& f:found)all.insert(all.end(),f.begin(),f.end());std::unordered_map<std::uint64_t,int> begin,end;for(size_t i=0;i<all.size();++i)begin[all[i].a]=int(i),end[all[i].b]=int(i);
    std::vector<std::vector<End>> line;std::vector<char> used(all.size());for(int round:{0,1})for(size_t i=0;i<all.size();++i){if(used[i]||(!round&&end.count(all[i].a)))continue;std::vector<End> w{all[i].p};for(int k=int(i);!used[size_t(k)];){used[size_t(k)]=1;w.push_back(all[size_t(k)].r);const auto n=begin.find(all[size_t(k)].b);if(n==begin.end())break;k=n->second;}line.push_back(std::move(w));}
    std::vector<std::vector<Terrace>> made(line.size());
    rows(int(line.size()),[&](int l){const std::vector<End>& w=line[size_t(l)];
        // Straight walls, as long as they stay within 35 cm of the line, at most 14 m
        std::vector<End> p{w[0]};for(size_t i=0;i+1<w.size();){size_t j=i+1;for(size_t k=i+2;k<w.size();++k){const double dx=w[k].x-w[i].x,dz=w[k].z-w[i].z,L=std::hypot(dx,dz);bool flat=L>.5&&L<=14;for(size_t m=i+1;flat&&m<k;++m)flat=std::abs((w[m].x-w[i].x)*dz-(w[m].z-w[i].z)*dx)<=.35*L;if(!flat)break;j=k;}p.push_back(w[j]);i=j;}
        const auto wall=[&](End a,End b)->Terrace{const double dx=b.x-a.x,dz=b.z-a.z,L=std::hypot(dx,dz);if(L<1.5)return {};const double ax=dx/L,az=dz/L,ux=-az,uz=ax,x=(a.x+b.x)/2,z=(a.z+b.z)/2,foot=std::round(calm(x,z)/q.rise)*q.rise,top=foot+q.rise;const double near=away(x,z);if(near>q.reach)return {};
            // how far into the hill until the ground is as high as the soil; the strip ends there
            double deep=0;for(double e:{-1.,0.,1.}){double r=.5;while(r<q.rise/q.least&&calm(x+ax*e*L/2+ux*r,z+az*e*L/2+uz*r)<top)r+=.5;deep=std::max(deep,r);if(r<q.rise/q.most||r>=q.rise/q.least||!(calm(x+ax*e*L/2+ux*r,z+az*e*L/2+uz*r)>=top))return {};}
            double low=1e300;for(double e=-1;e<=1;e+=.25)low=std::min(low,ground(x+ax*e*L/2,z+az*e*L/2));if(!(foot-low<=1.5))return {};
            for(double u=-.8;u<=deep+.4;u+=.8)for(double e=-L/2-.6;e<=L/2+.6;e+=.8)if(built(x+ax*e+ux*u,z+az*e+uz*u))return {};return {x,z,ax,az,L/2+.12,deep+.4,low-.5,top,near<=q.home};};
        // Where something stands in the way of a long one the free half still gets a shorter one. Nobody builds a wall of less than 10 m.
        std::vector<Terrace> run;double length=0;End last{1e300,0};const auto stop=[&]{if(length>=10)made[size_t(l)].insert(made[size_t(l)].end(),run.begin(),run.end());run.clear();length=0;};
        const auto lay=[&](auto& self,End a,End b)->void{const Terrace t=wall(a,b);if(t.half>0){if(std::hypot(a.x-last.x,a.z-last.z)>.01)stop();
                // where the line bends towards the valley the strips part behind the walls: the later one reaches back
                if(!run.empty()){Terrace& o=run.back();const double side=o.ax*t.az-o.az*t.ax,along=o.ax*t.ax+o.az*t.az;if(side<0){const double more=std::min(3.,o.deep*-side/(1+std::max(0.,along)));o.x+=o.ax*more/2;o.z+=o.az*more/2;o.half+=more/2;}}
                run.push_back(t);length+=2*t.half;last=b;return;}
            if(std::hypot(b.x-a.x,b.z-a.z)>5){const End m{(a.x+b.x)/2,(a.z+b.z)/2};self(self,a,m);self(self,m,b);}};
        for(size_t i=0;i+1<p.size();++i)lay(lay,p[i],p[i+1]);stop();});
    std::vector<Terrace> r;for(auto& m:made)r.insert(r.end(),m.begin(),m.end());return r;}
}
