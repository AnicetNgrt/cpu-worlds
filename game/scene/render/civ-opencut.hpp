#pragma once
// Where a place file takes the engine's land away (its `cut` lines), no loose stone and no rock may lie: it would float over the opening. One rule for all places on all bodies.
// Read once from the list of places (PERI_CIV_PLACES): origin, axes and cut lines of each place.txt. PERI_CIV_STONECUT=1 switches it on; unset or 0: every picture as before. (agent moon)
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
namespace peri::opencut {
// A cave of the place (`hollow` line, civ-hollow.hpp): the land is open from `front` metres before the mouth to its far end, under a vault or a flat ceiling.
struct Cave {double at[3],c,s,k,r,half,tall,deep,front;bool arch;
    // Project the whole tilted chamber, including the apron, onto
    // the horizontal plane. The arch fits inside this box.
    bool near(const double* p,double reach)const{
        const double a=p[0]-at[0],d=p[2]-at[2];
        if(std::abs(c*a-s*d)>half+reach)return false;
        const double mid=.5*((deep-front)*k-tall*r);
        return std::abs(s*a+c*d-mid)<=.5*((deep+front)*std::abs(k)+tall*std::abs(r))+reach;
    }
    bool touches(const double* p,double e)const{const double a=p[0]-at[0],b=p[1]-at[1],d=p[2]-at[2],x=c*a-s*d,z=s*k*a+r*b+c*k*d,y=-s*r*a+k*b-c*r*d,up=tall-half;
        return z>=-front-e&&z<=deep+e&&std::abs(x)<=half+e&&y>=-e&&y<=tall+e&&(!arch||y<=up||std::hypot(x,y-up)<=half+e);}};
struct Cut {double x,z,ax,az,hx,hz,low,tilt,over;};
struct Town {int body=0;double o[3]{},e[3]{},u[3]{},n[3]{},reach=0;std::vector<Cut> cuts;std::vector<Cave> caves;};
inline const std::vector<Town>& towns(){
    static const std::vector<Town> all=[]{
        std::vector<Town> out;const char* on="1";const char* file=std::getenv("PERI_CIV_PLACES");if(!on||std::atoi(on)==0||!file||!*file)return out;
        std::ifstream in(file);std::string base=file,line;base=base.find('/')==std::string::npos?".":base.substr(0,base.rfind('/'));
        while(std::getline(in,line)){
            char name[128]="",folder[512]="";if(std::sscanf(line.c_str(),"place %127s %511s",name,folder)!=2)continue;
            const std::string at=base+"/"+folder;Town t;double clear=6;std::string w;
            {std::ifstream s(at+"/settings.txt");while(std::getline(s,w))if(w.rfind("PERI_CIV_BODY=",0)==0)t.body=std::atoi(w.c_str()+14);}
            {std::ifstream s(at+"/extra.txt");while(std::getline(s,w)){
                if(w.rfind("clear ",0)==0)clear=std::atof(w.c_str()+6);
                double v[10];if(w.rfind("hollow ",0)==0&&std::sscanf(w.c_str()+7,"%lf %lf %lf %lf %lf %lf %lf %lf %lf %lf",v,v+1,v+2,v+3,v+4,v+5,v+6,v+7,v+8,v+9)==10){
                    t.caves.push_back({{v[0],v[1],v[2]},std::cos(v[3]),std::sin(v[3]),std::cos(v[4]),std::sin(v[4]),v[5]/2,v[6],v[7],v[9],v[8]>.5});
                    t.reach=std::max(t.reach,std::hypot(std::hypot(v[0],v[1]),v[2])+std::hypot(std::hypot(v[5],v[6]),v[7]+v[9]));}}}
            std::ifstream s(at+"/place.txt");bool axes=false;
            while(std::getline(s,w)){std::istringstream q(w);std::string k;q>>k;
                if(k=="origin")q>>t.o[0]>>t.o[1]>>t.o[2];
                else if(k=="axes"){for(double* a:{t.e,t.u,t.n})q>>a[0]>>a[1]>>a[2];axes=!q.fail();}
                else if(k=="cut"){Cut c{};q>>c.x>>c.z>>c.ax>>c.az>>c.hx>>c.hz>>c.low>>c.tilt;if(q.fail())continue;c.over=clear;t.cuts.push_back(c);t.reach=std::max(t.reach,std::hypot(c.x,c.z)+std::hypot(c.hx,c.hz));}}
            if(axes&&!(t.cuts.empty()&&t.caves.empty()))out.push_back(std::move(t));
        }
        size_t n=0,m=0;for(const Town& t:out)n+=t.cuts.size(),m+=t.caves.size();std::fprintf(stderr,"PERI_CIV_STONECUT: %zu places with %zu cuts and %zu caves keep stones off\n",out.size(),n,m);return out;}();
    return all;
}
// p: metres from the middle of the body; r: how far the stone reaches
inline bool gone(int body,double px,double py,double pz,double r,bool* nearby=nullptr){
    if(nearby)*nearby=false;
    for(const Town& t:towns()){if(t.body!=body)continue;const double d[3]={px-t.o[0],py-t.o[1],pz-t.o[2]};const double far=t.reach+r;if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]>far*far+4e6)continue;
        // A fragment moves under 1.98 parent radii and has radius
        // below .511 of the parent's. Even a tilted opening expands
        // by at most sqrt(2) fragment radii in horizontal projection.
        double reach=r;
        if(nearby){
            // Both contacts must pass the place sphere. At most its
            // diameter plus the scatter offset can be radial motion.
            const auto flat=[&](const double* a){return std::abs(px*a[0]+py*a[1]+pz*a[2]);};
            const double tilt=(flat(t.e)+flat(t.n))/std::sqrt(px*px+py*py+pz*pz);
            reach=3*r+2*(far+2000.+r)*tilt;
        }
        const auto on=[&](const double* a){return d[0]*a[0]+d[1]*a[1]+d[2]*a[2];};const double x=on(t.e),y=on(t.u),z=on(t.n);
        {const double q[3]={x,y,z};for(const Cave& c:t.caves){
            if(c.touches(q,r))return true;
            if(nearby&&!*nearby&&c.near(q,reach))*nearby=true;
        }}
        for(const Cut& c:t.cuts){const double p=x-c.x,q=z-c.z,a=p*c.ax+q*c.az;
            const double u=std::abs(a),v=std::abs(q*c.ax-p*c.az);
            if(u<=c.hx+r&&v<=c.hz+r){const double low=c.low+c.tilt*a;if(y>low-r&&y<low+c.over)return true;}
            if(nearby&&!*nearby){
                const double pad=reach*std::max(1.,c.ax*c.ax+c.az*c.az);
                if(u<=c.hx+pad&&v<=c.hz+pad)*nearby=true;
            }
        }
    }
    return false;
}
}
