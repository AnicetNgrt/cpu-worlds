#pragma once
// For the furniture: in every indoor room the largest clear rectangle of floor that leaves the ways between doors and stairs free. Found from the bodies, not written by hand.
#include "homes.hpp"
#include <queue>
namespace civ::fresh {
struct Floor {
    P at;double hx=0,hz=0,yaw=0;                                     // middle on the floor, half sizes, turned like the house
    int door=-1,window=-1;                                           // side: 0 -z, 1 +x, 2 +z, 3 -x of the rectangle; -1 none
    P stove,lamp;bool hasStove=false,hasLamp=false;double high=0;    // stove: on the floor inside the rectangle, a wall behind it; lamp: 35 cm under the ceiling, at most 2.5 m up
    int stoveSide=-1;const char* use="";
};
inline std::vector<Floor> floors(const Homes& h){
    constexpr double G=.2;constexpr int R=32,N=2*R+1;std::vector<Floor> all;
    const size_t count=h.bare?h.bare:h.b.all.size();std::vector<P> reach;for(size_t i=0;i<count;++i)reach.push_back(h.b.all[i].reach());
    for(const Room& r:h.rooms){if(r.outside)continue;Floor f;f.use=r.use;f.yaw=r.yaw;f.at=r.at;const P X{sure::cos(r.yaw),0,-sure::sin(r.yaw)},Z{sure::sin(r.yaw),0,sure::cos(r.yaw)};const double y=r.at.y;
        std::vector<Solid> near;for(size_t i=0;i<count;++i){Solid q=h.b.all[i];const P e=reach[i],d=q.c-r.at;if(std::abs(d.x)-e.x>6.6||std::abs(d.z)-e.z>6.6||d.y-e.y>9||d.y+e.y<-.3)continue;if(q.kind==Cylinder&&q.h.x<.1){q.kind=Box;q.h={std::max(q.h.x,.09),std::max(q.h.y,.09),std::max(q.h.z,.09)};}if(q.kind==Box||q.kind==Cylinder){if(std::abs(q.u.y)<.7)q.h.x=std::max(q.h.x,.105);if(std::abs(q.v.y)<.7)q.h.y=std::max(q.h.y,.105);if(std::abs(q.w.y)<.7)q.h.z=std::max(q.h.z,.105);}q.h=q.h+P{.002,.002,.002};near.push_back(q);}
        // bodies by columns of 50 cm: a point asks only those that can reach it
        constexpr double C=.5,W=9;constexpr int M=int(2*W/C);struct Tall {int i;double lo,hi;};std::vector<std::vector<Tall>> column(size_t(M*M));const auto col=[&](double v){return int(std::floor((v+W)/C));};
        for(size_t i=0;i<near.size();++i){const Solid& q=near[i];const P e=q.reach()+P{.01,.01,.01};const int a=std::max(0,col(q.c.x-e.x-r.at.x)),b=std::min(M-1,col(q.c.x+e.x-r.at.x)),c=std::max(0,col(q.c.z-e.z-r.at.z)),d=std::min(M-1,col(q.c.z+e.z-r.at.z));for(int k=c;k<=d;++k)for(int j=a;j<=b;++j)column[size_t(k*M+j)].push_back({int(i),q.c.y-e.y,q.c.y+e.y});}
        const auto any=[&](P p){const int j=col(p.x-r.at.x),k=col(p.z-r.at.z);if(j<0||k<0||j>=M||k>=M){for(const Solid& q:near)if(within(q,p))return true;return false;}for(const Tall& t:column[size_t(k*M+j)])if(p.y>=t.lo&&p.y<=t.hi&&within(near[size_t(t.i)],p))return true;return false;};
        const auto pos=[&](double i,double k){return r.at+X*(i*G)+Z*(k*G);};const auto id=[&](int i,int k){return size_t((k+R)*N+(i+R));};
        std::vector<char> clear(size_t(N*N),0),in(size_t(N*N),0),way(size_t(N*N),0);
        for(int k=-R;k<=R;++k)for(int i=-R;i<=R;++i){const P p=pos(i,k);bool ok=any(p+P{0,-.05,0});for(double q=.1;ok&&q<1.95;q+=.17)ok=!any(p+P{0,q,0});
            for(const Way& d:h.doors)if(ok&&std::abs(d.at.y-y)<.3){const P e=p-d.at;const P t{d.n.z,0,-d.n.x};if(std::abs(e.dot(d.n))<.25&&std::abs(e.dot(t))<d.w/2+.1)ok=false;}      // a doorway parts two rooms
            clear[id(i,k)]=ok;}
        int s0=0,s1=0;double best=1e9;for(int k=-4;k<=4;++k)for(int i=-4;i<=4;++i)if(clear[id(i,k)]&&i*i+k*k<best){best=i*i+k*k;s0=i;s1=k;}if(best>1e8){all.push_back(f);continue;}
        std::vector<std::pair<int,int>> todo{{s0,s1}};in[id(s0,s1)]=1;for(size_t q=0;q<todo.size();++q)for(int e=0;e<4;++e){const int i=todo[q].first+(e==0)-(e==1),k=todo[q].second+(e==2)-(e==3);if(std::abs(i)>R||std::abs(k)>R||in[id(i,k)]||!clear[id(i,k)])continue;in[id(i,k)]=1;todo.push_back({i,k});}
        const auto cell=[&](P p,int& i,int& k){const P e=p-r.at;i=int(std::lround(e.dot(X)/G));k=int(std::lround(e.dot(Z)/G));return std::abs(i)<=R&&std::abs(k)<=R;};
        const auto broad=[&](int i,int k){for(int a=-1;a<=1;++a)for(int c=-1;c<=1;++c){if(std::abs(i+a)>R||std::abs(k+c)>R||!in[id(i+a,k+c)])return false;}return true;};
        const auto roomy=[&](int i,int k){for(int a=-2;a<=2;++a)for(int c=-2;c<=2;++c)if(a*a+c*c<=5&&(std::abs(i+a)>R||std::abs(k+c)>R||!in[id(i+a,k+c)]))return false;return true;};
        // the ways: from the first doorway to every other doorway and stair, keeping to the walls
        std::vector<std::pair<int,int>> gates;std::vector<P> gateAt;const auto gate=[&](P p){int i,k,bi=0,bk=0;double least=1e9;if(!cell(p,i,k))return false;for(int a=-3;a<=3;++a)for(int c=-3;c<=3;++c)if(std::abs(i+a)<=R&&std::abs(k+c)<=R&&broad(i+a,k+c)&&a*a+c*c<least){least=a*a+c*c;bi=i+a;bk=k+c;}if(least>1e8)return false;gates.push_back({bi,bk});gateAt.push_back(p);return true;};
        for(const Way& d:h.doors)if(std::abs(d.at.y-y)<.3)for(int e:{-1,1}){const P p=d.at+d.n*(e*.7);int i,k;if(cell(p,i,k)){bool mine=false;for(int a=-1;a<=1;++a)for(int c=-1;c<=1;++c)mine|=std::abs(i+a)<=R&&std::abs(k+c)<=R&&in[id(i+a,k+c)];if(mine)gate(p);}}
        const size_t doorsN=gates.size();for(P p:h.steps)if(std::abs(p.y-y)<.3)gate(p);
        std::vector<int> wall(size_t(N*N),0);{std::vector<std::pair<int,int>> q;for(int k=-R;k<=R;++k)for(int i=-R;i<=R;++i)if(!in[id(i,k)])q.push_back({i,k});for(size_t n=0;n<q.size();++n)for(int e=0;e<4;++e){const int i=q[n].first+(e==0)-(e==1),k=q[n].second+(e==2)-(e==3);if(std::abs(i)>R||std::abs(k)>R||!in[id(i,k)]||wall[id(i,k)])continue;wall[id(i,k)]=wall[id(q[n].first,q[n].second)]+1;q.push_back({i,k});}}
        const auto keep=[&](int i,int k){for(int a=-3;a<=3;++a)for(int c=-3;c<=3;++c)if(a*a+c*c<=10&&std::abs(i+a)<=R&&std::abs(k+c)<=R)way[id(i+a,k+c)]=1;};
        for(const Way& d:h.doors)if(std::abs(d.at.y-y)<.3)for(int k=-R;k<=R;++k)for(int i=-R;i<=R;++i){const P e=pos(i,k)-d.at;if(std::abs(e.dot(d.n))<1.05&&std::abs(e.dot(P{d.n.z,0,-d.n.x}))<d.w/2+.15)way[id(i,k)]=1;}      // room to pass the door
        for(P p:h.steps)if(std::abs(p.y-y)<.3)for(int k=-R;k<=R;++k)for(int i=-R;i<=R;++i){const P e=pos(i,k)-p;if(sure::hypot(e.x,e.z)<.6)way[id(i,k)]=1;}
        if(!gates.empty()){std::vector<double> cost(size_t(N*N),1e18);std::vector<int> from(size_t(N*N),-1);using Q=std::pair<double,int>;std::priority_queue<Q,std::vector<Q>,std::greater<Q>> open;const auto [g0,g1]=gates[0];cost[id(g0,g1)]=0;open.push({0,int(id(g0,g1))});
            while(!open.empty()){const auto [c,n]=open.top();open.pop();if(c>cost[size_t(n)])continue;const int i=n%N-R,k=n/N-R;for(int e=0;e<4;++e){const int a=i+(e==0)-(e==1),b=k+(e==2)-(e==3);if(std::abs(a)>R||std::abs(b)>R||!broad(a,b))continue;const double v=c+1+(roomy(a,b)?0:3)+.8*std::min(6,wall[id(a,b)]-1);if(v<cost[id(a,b)]){cost[id(a,b)]=v;from[id(a,b)]=n;open.push({v,int(id(a,b))});}}}
            for(auto [i,k]:gates)for(int n=int(id(i,k));n>=0;n=from[size_t(n)])keep(n%N-R,n/N-R);}
        // two rooms on one open floor: every spot belongs to the room whose standing place is nearer, so no floor is given out twice
        for(const Room& o:h.rooms){int i0,k0;if(&o==&r||o.outside||std::abs(o.at.y-y)>.3||!cell(o.at,i0,k0))continue;bool same=false;for(int a=-4;a<=4;++a)for(int c=-4;c<=4;++c)same|=std::abs(i0+a)<=R&&std::abs(k0+c)<=R&&in[id(i0+a,k0+c)];if(!same)continue;
            for(int k=-R;k<=R;++k)for(int i=-R;i<=R;++i){const P p=pos(i,k),d0=p-r.at,d1=p-o.at;if(sure::hypot(d1.x,d1.z)<=sure::hypot(d0.x,d0.z)+.02)way[id(i,k)]=1;}}
        // largest rectangle of what is left
        std::vector<int> up(size_t(N),0);int area=0,b[4]={0,0,0,0};for(int k=-R;k<=R;++k){for(int i=-R;i<=R;++i)up[size_t(i+R)]=in[id(i,k)]&&!way[id(i,k)]?up[size_t(i+R)]+1:0;for(int i=0;i<N;++i){int m=up[size_t(i)];for(int j=i;j<N&&m>=6;++j){m=std::min(m,up[size_t(j)]);if(j-i>=5&&m>=6&&m*(j-i+1)>area){area=m*(j-i+1);b[0]=i-R;b[1]=j-R;b[2]=k-m+1;b[3]=k;}}}}
        if(!area){all.push_back(f);continue;}f.at=pos((b[0]+b[1])/2.,(b[2]+b[3])/2.);f.hx=(b[1]-b[0])*G/2-.08;f.hz=(b[3]-b[2])*G/2-.08;
        // a sill or a leaning wall within 6 cm of an edge: that side goes in by 6 cm, so that the walker's cells of 10 cm see it clear too
        for(int e=0;e<4;++e){const P n=e==0?Z*-1.:e==1?X:e==2?Z:X*-1.,t=e%2?Z:X;double& ho=e%2?f.hx:f.hz;const double hs=e%2?f.hz:f.hx;bool close=false;for(double q=-hs;!close&&q<=hs+.05;q+=.1)for(double y1=.15;!close&&y1<1.85;y1+=.05)close=any(f.at+n*(ho+.06)+t*std::min(q,hs)+P{0,y1,0});if(close&&ho>.4){ho-=.03;f.at=f.at-n*.03;}}
        const auto side=[&](P p){const P e=p-f.at;const double u=e.dot(X)/f.hx,w=e.dot(Z)/f.hz;return std::abs(u)>std::abs(w)?(u>0?1:3):(w>0?2:0);};
        if(doorsN)f.door=side(gateAt[0]);else if(!gates.empty())f.door=side(gateAt[0]);
        double least=1e9;for(const Way& p:h.panes)if(p.at.y>y+.3&&p.at.y<y+3)for(int e:{-1,1})for(double q:{.5,1.,1.6}){int i,k;const P c=p.at+p.n*(e*q);if(cell(c,i,k)&&in[id(i,k)]){const P d=p.at-f.at;const double v=sure::hypot(d.x,d.z);if(v<least){least=v;f.window=side(p.at);}}}
        const P o[4]={Z*-1.,X,Z,X*-1.};double keepv=1e9;for(int e=0;e<4;++e)for(double t=-1;t<=1.01;t+=.125){const double hs=e%2?f.hz:f.hx,ho=e%2?f.hx:f.hz;if(hs<.4)continue;const P base=f.at+o[e]*(ho-.3)+o[(e+1)%4]*(t*(hs-.35));bool back=false;for(double q=.35;q<=.9;q+=.1)back|=any(base+o[e]*q+P{0,.6,0});if(!back)continue;const double v=std::abs(t)+(e==f.window?1.5:0)+(e==f.door?3:0);if(v<keepv){keepv=v;f.stove=base;f.stoveSide=e;f.hasStove=true;}}
        for(double q=1.9;q<8.9;q+=.02)if(any(f.at+P{0,q,0})){f.high=q;f.lamp=f.at+P{0,std::min(q-.35,2.5),0};f.hasLamp=true;break;}
        all.push_back(f);}
    return all;
}
}
