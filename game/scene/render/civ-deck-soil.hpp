#pragma once
#include "civ-deck-air.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <vector>

// Include after civ-ground.hpp. Keep this table alive with the registered
// Growth. Plant roots and visible soil ask the same immutable Surface.
// Everything is measured in metres in the craft's authored frame.
namespace peri::civ {
class DeckSoil {
    struct Earth {
        D3 mid,side,up,along,extent;
        double radius=0.;
        int garden=0;
        bool rise(D3 point,D3 n,double& h,double* thickness=nullptr)const{
            const D3 d=point-mid;
            const double c=dot(n,up);
            if(c<=.5)return false;
            const double t=(extent.y-dot(d,up))/c;
            if(t<-.20||t>.20+radius/c)return false;
            const D3 top=d+n*t;
            const double x=dot(top,side),z=dot(top,along);
            const double r=radius,a=extent.x-r,b=extent.z-r;
            if(std::abs(x)<=a&&std::abs(z)<=b){
                if(t>.20)return false;
                h=t;if(thickness)*thickness=2.*extent.y;return true;
            }
            if(r<=0.)return false;
            const double dx=dot(n,side)/c,dz=dot(n,along)/c;
            if(std::abs(x)>extent.x+r*std::abs(dx)||
               std::abs(z)>extent.z+r*std::abs(dz))return false;
            // At a rolled lip the height above the central box is the
            // circular section of its rounded edge or spherical corner.
            auto distance=[&](double drop){
                const double u=std::max(0.,std::abs(x-dx*drop)-a);
                const double v=std::max(0.,std::abs(z-dz*drop)-b);
                return u*u+v*v+(r-drop)*(r-drop)-r*r;
            };
            double lo=0.,hi=r;
            if(distance(r)>0.){
                // On an oblique bank the ray can enter and leave a lip
                // before it reaches the centre of its circular section.
                // Squared distance to the core box is convex along a ray.
                auto slope=[&](double drop){
                    const double u=x-dx*drop,v=z-dz*drop;
                    return drop-r-dx*(u-std::clamp(u,-a,a))-dz*(v-std::clamp(v,-b,b));
                };
                if(slope(0.)>=0.||slope(r)<=0.)return false;
                double left=0.;
                for(int i=0;i<28;++i){
                    const double m=.5*(left+hi);
                    if(slope(m)>0.)hi=m;else left=m;
                }
                if(distance(hi)>0.)return false;
            }
            for(int i=0;i<24;++i){
                const double m=.5*(lo+hi);
                if(distance(m)<=0.)hi=m;else lo=m;
            }
            h=t-hi/c;
            if(thickness)*thickness=2.*std::max(0.,extent.y-hi);
            return h>=-.20&&h<=.20;
        }
    };
    struct Panel {
        D3 origin,u,v,n;
        std::vector<const Earth*> faces;
        DeckAir::Patch air;
    };
    D3 o{},x{},y{},z{};
    std::deque<Earth> soil;
    size_t tagged[2]{};
    std::deque<Panel> panels;
    DeckAir air;
    std::unordered_map<std::uint64_t,std::vector<const Earth*>> bins;
    static int cell(double p){return int(std::floor(p/16.));}
    static std::uint64_t key(int a,int b){return std::uint64_t(std::uint32_t(a))<<32|std::uint32_t(b);}
    D3 rotate(D3 p)const{return {dot(p,x),dot(p,y),dot(p,z)};}
    static void at(const void* ptr,double a,double b,float& h,float& ground){
        const auto& q=*static_cast<const Panel*>(ptr);
        const auto p=q.origin+q.u*a+q.v*b;
        double t=-1.;
        for(auto f:q.faces){
            double s;
            if(f->rise(p,q.n,s)&&s>t)t=s;
        }
        // A missing physical face is bare. No seed may rely on the
        // nominal patch plane as a substitute for an absent substrate.
        h=t<-.20?1.e6f:float(t);
        ground=t<-.20?0.f:1.f;
    }
public:
    bool load(const char* craftPath,D3 origin,D3 east,D3 vertical,D3 north){
        if(!craftPath||!panels.empty()||!soil.empty())return false;
        o=origin;x=east;y=vertical;z=north;
        std::ifstream input(craftPath);
        if(!input)return false;
        for(std::string line;std::getline(input,line);){
            if(line.compare(0,7,"box 20 "))continue;
            std::istringstream row(line);
            std::string type;int material;double tint[3],power;unsigned id;
            Earth b;
            if(!(row>>type>>material>>tint[0]>>tint[1]>>tint[2]>>power>>id))return false;
            for(auto p:{&b.mid,&b.side,&b.up,&b.along,&b.extent})
                if(!(row>>p->x>>p->y>>p->z))return false;
            if(!(row>>b.radius)||!(b.radius>=0.)||
               !(std::min({b.extent.x,b.extent.y,b.extent.z})>0.)||
               b.radius>std::min({b.extent.x,b.extent.y,b.extent.z})||
               !(dot(b.side,b.side)>.5&&dot(b.up,b.up)>.5&&dot(b.along,b.along)>.5))return false;
            std::string mark;
            if(row>>mark){
                if(mark!="garden"||!(row>>b.garden)||(b.garden!=7&&b.garden!=9))return false;
                ++tagged[b.garden==9];
            }
            b.side=unit(b.side);b.up=unit(b.up);b.along=unit(b.along);
            double dx=std::abs(b.side.x)*b.extent.x+std::abs(b.up.x)*b.extent.y+std::abs(b.along.x)*b.extent.z+.01;
            double dz=std::abs(b.side.z)*b.extent.x+std::abs(b.up.z)*b.extent.y+std::abs(b.along.z)*b.extent.z+.01;
            if(!(std::abs(b.mid.x)+dx<1.e7&&std::abs(b.mid.z)+dz<1.e7&&dx<1.e4&&dz<1.e4))return false;
            soil.push_back(b);
            for(int i=cell(b.mid.x-dx);i<=cell(b.mid.x+dx);++i)
                for(int j=cell(b.mid.z-dz);j<=cell(b.mid.z+dz);++j)
                    bins[key(i,j)].push_back(&soil.back());
        }
        return input.eof()&&!soil.empty();
    }
    bool deck4()const{
        return (soil.size()==82486&&!tagged[0]&&!tagged[1])||
               (soil.size()==85187&&tagged[0]==63813&&tagged[1]==6934);
    }
    bool measureSky(const char* craft){return air.resolve(craft);}
    static float ceiling(const Surface& surface,double a,double b,float y,double height,D3 up={0.,1.,0.}){
        if(surface.at!=at)return 1.e9f;
        const auto& q=*static_cast<const Panel*>(surface.self);
        const auto root=q.origin+q.u*a+q.v*b+q.n*double(y);
        if(q.air.free(root,up,height))return 1.e9f;
        double lo=0.,hi=height;
        for(int i=0;i<13;++i){
            const double m=.5*(lo+hi);
            if(q.air.free(root,up,m))lo=m;else hi=m;
        }
        return float(lo);
    }
    static double depth(const Surface& surface,double a,double b){
        if(surface.at!=at)return 1.e9;
        const auto& q=*static_cast<const Panel*>(surface.self);
        const auto p=q.origin+q.u*a+q.v*b;
        double height=-1.,depth=0.;
        for(auto f:q.faces){
            double s,d;
            if(f->rise(p,q.n,s,&d)&&s>height){height=s;depth=d;}
        }
        return depth;
    }
    Surface surface(const WorldPatch& w,int garden=0){
        panels.emplace_back();
        Panel& q=panels.back();
        q.origin=rotate(w.origin-o);q.u=rotate(w.u);q.v=rotate(w.v);q.n=rotate(w.normal);
        double ha=0.,hb=0.;
        for(int k=0;k<w.count;++k){
            ha=std::max(ha,std::abs(w.outline[k][0]));
            hb=std::max(hb,std::abs(w.outline[k][1]));
        }
        const double dx=std::abs(q.u.x)*ha+std::abs(q.v.x)*hb+.21;
        const double dz=std::abs(q.u.z)*ha+std::abs(q.v.z)*hb+.21;
        for(int i=cell(q.origin.x-dx);i<=cell(q.origin.x+dx);++i)
            for(int j=cell(q.origin.z-dz);j<=cell(q.origin.z+dz);++j){
                const auto it=bins.find(key(i,j));if(it==bins.end())continue;
                for(auto f:it->second){
                    if(garden&&(tagged[0]||tagged[1])&&f->garden!=garden)continue;
                    const auto d=q.origin-f->mid;
                    auto half=[&](D3 a){return ha*std::abs(dot(a,q.u))+hb*std::abs(dot(a,q.v))+.21;};
                    if(dot(f->up,q.n)<.5||
                        std::abs(dot(f->up,d)-f->extent.y)>half(f->up)+f->radius||
                        std::abs(dot(f->side,d))>half(f->side)+f->extent.x||
                        std::abs(dot(f->along,d))>half(f->along)+f->extent.z)continue;
                    if(std::find(q.faces.begin(),q.faces.end(),f)==q.faces.end())q.faces.push_back(f);
                }
            }
        air.add(q.air,q.origin,q.u,q.v,ha,hb);
        return {at,&q};
    }
    size_t count()const{return soil.size();}
};
}
