#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>
#include <vector>

// Include after civ-ground.hpp. Add only accepted rectangular "bed" rows.
// The two suffixes number pieces cut from one physical panel. A missing
// piece, a change of panel or an exterior edge must remain a real border.
namespace peri::civ {
struct DeckSeams {
    static constexpr size_t invalid=~size_t(0);
    std::unordered_map<std::string,size_t> slots;
    static bool suffix(const std::string& s,size_t a,size_t b,int& out){
        if(a>=b||b-a>7||(s[a]=='0'&&b>a+1))return false;
        out=0;
        for(;a<b;++a){if(s[a]<'0'||s[a]>'9')return false;out=10*out+(s[a]-'0');}
        return true;
    }
    void add(const std::string& name,size_t index){
        if(name.find('_')==std::string::npos)return;
        auto at=slots.emplace(name,index);
        if(!at.second)at.first->second=invalid;
    }
    struct Pair {size_t a,b;int i,j;D3 offset;};
    static D3 corner(const WorldPatch& w,int i){
        return w.origin+w.u*w.outline[i&3][0]+w.v*w.outline[i&3][1];
    }
    static bool match(const Bed& a,const Bed& b,int axis,Pair& p){
        const auto& A=a.w;const auto& B=b.w;
        if(A.count!=4||B.count!=4||dot(A.normal,B.normal)<.999999999||
            dot(A.u,B.u)<.999999999||dot(A.v,B.v)<.999999999)return false;
        const D3 step=axis?A.v:A.u;
        if(std::abs(dot(B.origin-A.origin,step))<.001)return false;
        // Endpoints are rounded to mm in the file. Across the shared
        // edge allow at most 2 mm in total (two centres, two half widths).
        // Along the edge and in height the coordinates must agree.
        for(int i=0;i<4;++i){
            const auto v=corner(A,i+1)-corner(A,i);
            if(dot(v,v)<1.e-8||std::abs(dot(v,step))>1.e-6)continue;
            for(int j=0;j<4;++j){
                const auto d=corner(B,j+1)-corner(A,i);
                const auto z=corner(B,j)-corner(A,i+1);
                const double t=dot(d,step);
                if(std::abs(t)>.0020001)continue;
                const auto u=d-step*t,w=z-step*t;
                if(dot(u,u)>1.e-12||dot(w,w)>1.e-12)continue;
                p.i=i;p.j=j;p.offset=step*(.5*t);
                return true;
            }
        }
        return false;
    }
    static void join(Bed& a,int edge,D3 offset){
        auto& w=a.w;
        w.seams|=1u<<edge;w.sides[edge]=0.;
        // Resolve millimetre overlaps and gaps at the physical midpoint.
        // Move only the inner edge. The panel exterior never moves.
        for(int k=0;k<2;++k){
            const int i=(edge+k)&3;
            w.outline[i][0]+=dot(offset,w.u);
            w.outline[i][1]+=dot(offset,w.v);
            const auto v=corner(w,i)-a.middle;
            a.bound=std::max(a.bound,std::sqrt(dot(v,v)));
        }
    }
    size_t apply(std::vector<Bed>& beds){
        std::vector<Pair> pairs;
        for(const auto& item:slots){
            const auto& s=item.first;const size_t a=item.second;
            if(a>=beds.size())continue;
            const size_t j=s.rfind('_');if(!j||j==s.npos)continue;
            const size_t i=s.rfind('_',j-1);if(!i||i==s.npos)continue;
            int m,n;
            if(!suffix(s,i+1,j,m)||!suffix(s,j+1,s.size(),n))continue;
            for(int k=0;k<2;++k){
                if((k?n:m)==0)continue;
                auto it=slots.find(s.substr(0,i+1)+std::to_string(m-(k==0))+"_"+std::to_string(n-(k==1)));
                if(it==slots.end()||it->second>=beds.size()||it->second==a)continue;
                Pair p{a,it->second,0,0,{}};
                if(match(beds[a],beds[p.b],k,p))pairs.push_back(p);
            }
        }
        // Keep the result independent of the order of the hash buckets.
        std::sort(pairs.begin(),pairs.end(),[](const Pair& a,const Pair& b){
            return a.a<b.a||(a.a==b.a&&a.b<b.b);
        });
        for(const auto& p:pairs){
            join(beds[p.a],p.i,p.offset);
            join(beds[p.b],p.j,p.offset*-1.);
        }
        return pairs.size();
    }
};
}
