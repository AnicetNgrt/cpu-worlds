#pragma once
// THE RULE that lays streets and foundations on a ground, for every town: a street looks for a way that is never steeper than wished, bends round what is too steep, and lies on a dam or on piers where the ground falls away; a foundation reaches the lowest ground under it.
// Steeper than 1 in 6 a way has steps, steeper than 1 in 1.8 its stairs go to and fro across the slope.
// Pure functions of the ground: the same ground gives the same town. Lengths in metres, x east, z north, y up; ground(x,z) is any function.
#include <algorithm>
#include <cmath>
#include <queue>
#include <utility>
#include <vector>
namespace seat {
struct At {double x,y,z;};
constexpr double Ramp=1/6.,Stair=.55,Rise=.17;
// The steps from a to b, 17 cm high at most: `put` gets the two ends of the middle line of every tread, both at the tread's height.
template<class Put> void steps(At a,At b,Put put){const int n=std::max(1,int(std::ceil(std::abs(b.y-a.y)/Rise)));for(int i=0;i<n;++i){const double t=double(i)/n,u=double(i+1)/n,y=a.y+(b.y-a.y)*(i+.5)/n;put(At{a.x+(b.x-a.x)*t,y,a.z+(b.z-a.z)*t},At{a.x+(b.x-a.x)*u,y,a.z+(b.z-a.z)*u});}}
// The corners of a way up the plane from a to b that is nowhere steeper than Stair, inside a strip `room` metres to both sides; side: where it starts and, afterwards, where it ends.
inline std::vector<At> zigzag(At a,At b,double room,int& side){
    const double run=std::hypot(b.x-a.x,b.z-a.z),s=std::abs(b.y-a.y)/std::max(1e-9,run),nx=-(b.z-a.z)/run,nz=(b.x-a.x)/run;const int n=s<=Stair?0:int(std::ceil(run/(2*room/std::sqrt(s*s/(Stair*Stair)-1))));
    const auto on=[&](double t,int e){return At{a.x+(b.x-a.x)*t+nx*room*e,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t+nz*room*e};};std::vector<At> way{on(0,side)};for(int i=1;i<=n;++i)way.push_back(on(double(i)/n,side=-side));if(!n)way.push_back(on(1,side));return way;}
// The lowest and the highest ground under a rectangle: middle, long axis, half sizes.
struct Bed {double low,high;};
template<class Ground> Bed bed(const Ground& ground,double x,double z,double ax,double az,double half,double wide){
    Bed b{1e300,-1e300};const int n=std::max(2,int(std::ceil(half/1.5))),m=std::max(1,int(std::ceil(wide/1.5)));
    for(int j=-m;j<=m;++j)for(int i=-n;i<=n;++i){const double u=half*i/n,v=wide*j/m,y=ground(x+ax*u-az*v,z+az*u+ax*v);b.low=std::min(b.low,y);b.high=std::max(b.high,y);}return b;}
// The calmest of some places for a rectangle: where its ground differs least.
template<class Ground> size_t calmest(const Ground& ground,const std::vector<At>& places,double half,double wide){
    size_t best=0;double least=1e300;for(size_t i=0;i<places.size();++i){const Bed b=bed(ground,places[i].x,places[i].z,1,0,half,wide);if(b.high-b.low<least-1e-6)least=b.high-b.low,best=i;}return best;}
struct Street {
    std::vector<At> at;std::vector<double> low;double half=0;      // the middle of its surface every few metres, and the lowest ground under the piece from there to the next point
    double far(double x,double z)const{double q=1e300;for(size_t i=0;i+1<at.size();++i){const double dx=at[i+1].x-at[i].x,dz=at[i+1].z-at[i].z,t=std::clamp(((x-at[i].x)*dx+(z-at[i].z)*dz)/std::max(1e-9,dx*dx+dz*dz),0.,1.);q=std::min(q,std::hypot(x-at[i].x-t*dx,z-at[i].z-t*dz));}return q;}};
// A street from a to b, never lower there than a.y and b.y, 2*half wide, rising at most `steepest` metres a metre (.08 for carts, Ramp for feet).
// shut(x,z): where something else stands; the way goes round it when it can.
template<class Ground,class Shut> Street street(const Ground& ground,At a,At b,double half,double steepest,const Shut& shut){
    const double L=std::hypot(b.x-a.x,b.z-a.z),cell=std::max(2*half,L/160),room=std::max(12*cell,L*.6);
    const double x0=std::min(a.x,b.x)-room,z0=std::min(a.z,b.z)-room;const int nx=int((std::max(a.x,b.x)+room-x0)/cell)+2,nz=int((std::max(a.z,b.z)+room-z0)/cell)+2;
    std::vector<float> h(size_t(nx)*nz);for(int j=0;j<nz;++j)for(int i=0;i<nx;++i)h[size_t(j)*nx+i]=float(ground(x0+i*cell,z0+j*cell));std::vector<char> no(h.size());for(int j=0;j<nz;++j)for(int i=0;i<nx;++i)no[size_t(j)*nx+i]=shut(x0+i*cell,z0+j*cell);
    const auto near=[&](At p){return int(std::lround((p.z-z0)/cell))*nx+int(std::lround((p.x-x0)/cell));};const int from=near(a),to=near(b);
    // The cheapest way: every metre costs one, a rise near the limit doubles it, a rise over the limit costs the dam or the cut that it needs.
    std::vector<double> cost(h.size(),1e300);std::vector<int> back(h.size(),-1);typedef std::pair<double,int> Q;std::priority_queue<Q,std::vector<Q>,std::greater<Q>> open;cost[size_t(from)]=0;open.push({0,from});
    while(!open.empty()){const auto [c,k]=open.top();open.pop();if(k==to)break;if(c>cost[size_t(k)])continue;const int i=k%nx,j=k/nx;
        for(int dj=-2;dj<3;++dj)for(int di=-2;di<3;++di){if(di%2==0&&dj%2==0)continue;const int I=i+di,J=j+dj;if(I<0||J<0||I>=nx||J>=nz)continue;
            const int q=J*nx+I;const double l=cell*std::hypot(di,dj),s=std::abs(h[size_t(q)]-h[size_t(k)])/l/steepest,e=c+l*(1+s*s+80*std::max(0.,s-1)+50*no[size_t(q)]);if(e<cost[size_t(q)]-1e-9){cost[size_t(q)]=e;back[size_t(q)]=k;open.push({e,q});}}}
    std::vector<At> way;for(int k=to;k>=0;k=back[size_t(k)]){way.push_back({x0+k%nx*cell,0,z0+k/nx*cell});if(k==from)break;}std::reverse(way.begin(),way.end());way.front()=a;way.back()=b;
    for(int r=0;r<3;++r){std::vector<At> q{way.front()};for(size_t i=0;i+1<way.size();++i){const At &u=way[i],&v=way[i+1];q.push_back({u.x*.75+v.x*.25,0,u.z*.75+v.z*.25});q.push_back({u.x*.25+v.x*.75,0,u.z*.25+v.z*.75});}q.push_back(way.back());way=std::move(q);}      // corners become bends
    Street s;s.half=half;const double step=std::max(3.,half);double left=0;s.at.push_back(way.front());for(size_t i=0;i+1<way.size();++i){const double dx=way[i+1].x-way[i].x,dz=way[i+1].z-way[i].z,l=std::hypot(dx,dz);double t=step-left;for(;t<=l;t+=step)s.at.push_back({way[i].x+dx*t/l,0,way[i].z+dz*t/l});left=l-(t-step);}if(left>.5)s.at.push_back(way.back());else s.at.back()=way.back();
    // Its height: over the highest ground across its width, and no steeper than the limit, so a dam grows where the ground falls faster.
    const size_t n=s.at.size();s.low.assign(n,0);std::vector<double> top(n,-1e300);for(size_t i=0;i+1<n;++i){const double dx=s.at[i+1].x-s.at[i].x,dz=s.at[i+1].z-s.at[i].z,l=std::max(1e-9,std::hypot(dx,dz));const Bed q=bed(ground,s.at[i].x+dx/2,s.at[i].z+dz/2,dx/l,dz/l,l/2,half);s.low[i]=q.low;top[i]=std::max(top[i],q.high);top[i+1]=std::max(top[i+1],q.high);}s.low[n-1]=s.low[n>1?n-2:0];top[0]=std::max(top[0],a.y);top[n-1]=std::max(top[n-1],b.y);
    for(size_t i=1;i<n;++i)top[i]=std::max(top[i],top[i-1]-steepest*std::hypot(s.at[i].x-s.at[i-1].x,s.at[i].z-s.at[i-1].z));for(size_t i=n-1;i-->0;)top[i]=std::max(top[i],top[i+1]-steepest*std::hypot(s.at[i].x-s.at[i+1].x,s.at[i].z-s.at[i+1].z));
    for(size_t i=0;i<n;++i)s.at[i].y=top[i]+.05;return s;}
template<class Ground> Street street(const Ground& ground,At a,At b,double half,double steepest){return street(ground,a,b,half,steepest,[](double,double){return false;});}
}
