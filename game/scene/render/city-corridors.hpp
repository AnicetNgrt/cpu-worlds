#pragma once
#include "city-plan.hpp"
#include <numeric>

namespace peri::metropolis::plan {
// Each port lies on the extension of a middle street. Portals face out
// from the perimeter so a span never starts by cutting across its block.
struct Port {Point p,n;int deck;double y;};
struct Span {
    Port a,b;
    double distance;
    int lane;
};
inline bool segmentHits(Point a,Point b,const Island& m,double rad){
    if(std::max(a.x,b.x)+473<m.p.x||std::min(a.x,b.x)-473>m.p.x||
       std::max(a.z,b.z)+473<m.p.z||std::min(a.z,b.z)-473>m.p.z)return false;
    Point w=a-m.p,d=b-a;
    double near=0.,far=1.;
    auto axis=[&](Point n,double r){
        double u=w.dot(n),v=d.dot(n);
        if(std::abs(v)<1.e-9)return std::abs(u)<=r;
        double l=(-r-u)/v,h=(r-u)/v;
        near=std::max(near,std::min(l,h));far=std::min(far,std::max(l,h));
        return near<=far;
    };
    return axis(m.e,m.x+rad)&&axis(m.e.right(),m.z+rad);
}
struct Routes {
    std::vector<Span> spans;
    std::vector<Port> portals;
    std::vector<int> starts;
    int separate=0;
    Routes()=default;
    template<class City> explicit Routes(const City& town){
        int count=int(town.islands.size()),hub=count;
        constexpr int N=80;
        auto bucket=[](double x){return std::clamp(int(40+x/900.),1,N-2);};
        std::vector<std::vector<int>> bins(N*N);
        for(int i=0;i<count;i++){
            const auto& d=town.islands[i];
            const auto& base=town.decks[i];
            bins[bucket(d.p.z)*N+bucket(d.p.x)].push_back(i);
            starts.push_back(int(portals.size()));
            double x=0,z=0;
            for(unsigned j=base.firstStreet;j<base.lastStreet;j++){
                auto& s=town.streets[j];if(!s.main)continue;
                Point q=s.a-d.p;
                if(std::abs((s.b-s.a).dot(d.e))<.5)x=q.dot(d.e);
                else z=q.dot(d.e.right());
            }
            for(int j:{-1,1}){
                portals.push_back({d.world(j*d.x,z),d.e*j,i,base.y});
                portals.push_back({d.world(x,j*d.z),d.e.right()*j,i,base.y});
            }
        }
        starts.push_back(int(portals.size()));
        for(int j=0;j<20;j++){
            auto n=direction(tau*j*.05);
            portals.push_back({n*154.,n,hub,town.id?15.:12.});
        }
        starts.push_back(int(portals.size()));
        bins[40*N+40].push_back(hub);
        auto point=[&](int i){return i==hub?Point{0,0}:town.islands[i].p;};
        auto each=[&](Point a,Point b,double margin,auto visit){
            int lo=bucket(std::min(a.x,b.x)-margin),hi=bucket(std::max(a.x,b.x)+margin);
            int top=bucket(std::min(a.z,b.z)-margin),bottom=bucket(std::max(a.z,b.z)+margin);
            for(int z=top;z<=bottom;z++)for(int x=lo;x<=hi;x++)
                for(int k:bins[z*N+x])if(!visit(k))return false;
            return true;
        };
        auto clear=[&](const Port& a,const Port& b){
            return each(a.p,b.p,473.,[&](int k){
                if(k==a.deck||k==b.deck)return true;
                if(k==hub){
                    Point d=b.p-a.p;
                    return (a.p+d*std::clamp(-a.p.dot(d)/d.dot(d),0.,1.)).length()>175.;
                }
                return !segmentHits(a.p,b.p,town.islands[k],9.);
            });
        };
        struct Edge {int a,b;double score,length;};
        std::vector<Edge> candidates;
        auto add=[&](int i,int j){
            Edge best{-1,-1,1.e9,0};
            for(int u=starts[i];u<starts[i+1];u++)for(int v=starts[j];v<starts[j+1];v++){
                const auto& a=portals[u];const auto& b=portals[v];
                auto d=b.p-a.p;
                double n=d.length(),m=a.n.dot(d),k=-b.n.dot(d);
                if(m<.108*n||k<.108*n)continue;
                double cost=n+.18*(2*n-m-k)+.45*std::abs(a.y-b.y);
                if(i==hub||j==hub)cost*=.80;
                if(cost<best.score&&clear(a,b))best={u,v,cost,n};
            }
            if(best.a>=0)candidates.push_back(best);
        };
        for(int i=0;i<hub;i++){
            Point p=point(i);
            std::vector<std::pair<double,int>> other;
            each(p,p,4250.,[&](int j){
                if(i!=j){
                    Point d=p-point(j);
                    if(d.dot(d)<4250.*4250.)other.emplace_back(d.dot(d),j);
                }
                return true;
            });
            std::sort(other.begin(),other.end());
            for(int j=0;j<int(other.size())&&j<20;j++)if(other[j].second>i)add(i,other[j].second);
        }
        std::stable_sort(candidates.begin(),candidates.end(),[](auto& a,auto& b){return a.score<b.score;});
        std::vector<int> root(count+1),weight(count+1,1),degree(count+1),used(portals.size());
        std::iota(root.begin(),root.end(),0);
        auto find=[&](int i){
            while(i!=root[i]){root[i]=root[root[i]];i=root[i];}
            return i;
        };
        // Route only a clear corridor. The padded segment distance is a
        // conservative sweep over both bridge railings, including piers.
        std::vector<std::vector<int>> routed(N*N);
        auto corridor=[&](const Edge& e,int insert){
            auto a=portals[e.a].p,b=portals[e.b].p;
            auto segment=[](Point a,Point b,Point p){
                Point u=b-a,q=p-a;
                Point d=q-u*std::clamp(q.dot(u)/u.dot(u),0.,1.);
                return d.dot(d);
            };
            auto side=[](Point a,Point b,Point c){return (b-a).right().dot(c-a);};
            int lo=bucket(std::min(a.x,b.x)-15),hi=bucket(std::max(a.x,b.x)+15);
            int top=bucket(std::min(a.z,b.z)-15),bottom=bucket(std::max(a.z,b.z)+15);
            for(int j=top;j<=bottom;j++)for(int i=lo;i<=hi;i++){
                auto& cell=routed[j*N+i];
                if(insert>=0){cell.push_back(insert);continue;}
                for(int s:cell){
                    auto c=spans[s].a.p,d=spans[s].b.p;
                    if(side(a,b,c)*side(a,b,d)<0&&side(c,d,a)*side(c,d,b)<0)return false;
                    if(std::min({segment(a,b,c),segment(a,b,d),segment(c,d,a),segment(c,d,b)})<15.*15.)return false;
                }
            }
            return true;
        };
        auto take=[&](Edge e,int lane){
            if(!corridor(e,-1))return;
            corridor(e,int(spans.size()));
            auto& a=portals[e.a];auto& b=portals[e.b];
            int x=find(a.deck),y=find(b.deck);
            if(x!=y){
                if(weight[x]<weight[y])std::swap(x,y);
                weight[x]+=weight[y];root[y]=x;
            }
            degree[a.deck]++;degree[b.deck]++;
            used[e.a]++;used[e.b]++;
            spans.push_back({a,b,e.length,lane});
        };
        // A backbone first. A second span at a terminal shares a transfer
        // landing. The last pass supplies redundant pedestrian paths.
        for(int conflict:{0,1,3})for(auto& e:candidates){
            int a=portals[e.a].deck,b=portals[e.b].deck;
            if(find(a)==find(b)||std::max(used[e.a],used[e.b])>conflict)continue;
            take(e,1);
        }
        // Try visible cross-valley paths before declaring a ferry district.
        for(int i=0;i<hub;i++)if(find(i)!=find(hub)){
            int r=find(i);
            if(weight[r]>weight[find(hub)])continue;
            size_t mark=candidates.size();
            for(int j=0;j<=hub;j++)if(find(j)!=r){
                Point d=point(j)-point(i);
                if(d.dot(d)<9600.*9600.)add(i,j);
            }
            std::stable_sort(candidates.begin()+mark,candidates.end(),[](auto a,auto b){return a.score<b.score;});
            for(size_t e=mark;e<candidates.size();e++){
                auto t=spans.size();take(candidates[e],1);if(spans.size()>t)break;
            }
            candidates.resize(mark);
        }
        for(auto& e:candidates){
            int a=portals[e.a].deck,b=portals[e.b].deck;
            if(used[e.a]||used[e.b]||e.length>770.)continue;
            if(a!=hub&&b!=hub&&degree[a]+degree[b]>5)continue;
            take(e,0);
        }
        for(int i=0;i<hub;i++)if(find(i)!=find(hub))separate++;
    }
};
}
