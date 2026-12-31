#pragma once
#include "parts.hpp"
// THE EYE UNDER A ROOF. The meter of the eye (iris.hpp) knows suns, worlds and air, but no roof: in a closed town below the ground it stayed set to the full sun outside and everything looked black.
// A place whose rooms are closed off from the sky says how light it is in there, in a file shelter.txt beside place.txt:
//   shelter x0 x1 y0 y1 z0 z1 edge day      box in metres of the place; the eye changes over the last `edge` metres before its faces; day: no longer used (the meter works it out from the openings)
//   column x z inner outer y0 y1 yc share   optional: sunlight led down by mirrors (struct Column); then one line   strength degrees suns degrees suns ...   rising heights of the sun
//   opening x z radius y                    optional: a round hole in the roof at height y; through it sky and sun come in
// ONE NUMBER FOR EYE AND LIGHT: closedAt(body, point) is 0 in the open and 1 in the closed room; it changes gradually over `edge` metres, so there is no line at a door.
//   The eye takes it through the meter of a70b (passesAt(), below), the light at the lit point: light from outside x (1 - closedAt x (1 - openingShare)).
//   Other sources of the same number: closedIn of a5fb (rooms), ringInside of aa8e (ring). The joint value is the largest of them.
// PERI_CIV_SHELTER=1 switches it on; unset or 0: every picture as before. No lamp and no filter: only how far the pupil opens, by the engine's own curve. (agent moon)
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
namespace peri::shelter {
struct Hole {double x=0,z=0,radius=0,y=0;};
// Sunlight that a place leads down by its own mirrors: straight down round the axis x z, full to `inner`, none from `outer`, between the heights y0 and y1; `share` of it goes on below the height yc.
struct Column {double x=0,z=0,inner=0,outer=0,y0=0,y1=0,yc=0,share=1;std::vector<std::pair<double,double>> strength;};      // strength: height of the sun in degrees, full suns on level ground
struct Room {std::vector<Column> columns;int body=0;double o[3]{},e[3]{},u[3]{},n[3]{},lo[3]{},hi[3]{},edge=1,day=0;std::vector<Hole> holes;};
IN_START const std::vector<Room>& rooms()
#ifdef PART_START
{
    static const std::vector<Room> all=[]{
        std::vector<Room> out;const char* on="1";const char* file=std::getenv("PERI_CIV_PLACES");if(!on||std::atoi(on)==0||!file||!*file)return out;
        std::ifstream in(file);std::string base=file,line;base=base.find('/')==std::string::npos?".":base.substr(0,base.rfind('/'));
        while(std::getline(in,line)){
            char name[128]="",folder[512]="";if(std::sscanf(line.c_str(),"place %127s %511s",name,folder)!=2)continue;
            const std::string at=base+"/"+folder;std::ifstream f(at+"/shelter.txt");if(!f)continue;Room r;std::string w;bool axes=false;const size_t first=out.size();
            {std::ifstream s(at+"/settings.txt");while(std::getline(s,w))if(w.rfind("PERI_CIV_BODY=",0)==0)r.body=std::atoi(w.c_str()+14);}
            {std::ifstream s(at+"/place.txt");while(std::getline(s,w)){std::istringstream q(w);std::string k;q>>k;if(k=="origin")q>>r.o[0]>>r.o[1]>>r.o[2];else if(k=="axes"){for(double* a:{r.e,r.u,r.n})q>>a[0]>>a[1]>>a[2];axes=!q.fail();break;}}}
            while(axes&&std::getline(f,w)){std::istringstream q(w);std::string k;q>>k;if(k=="opening"){Hole h;q>>h.x>>h.z>>h.radius>>h.y;if(!q.fail()&&h.radius>0)for(size_t i=first;i<out.size();++i)out[i].holes.push_back(h);continue;}
                if(k=="column"){Column c;q>>c.x>>c.z>>c.inner>>c.outer>>c.y0>>c.y1>>c.yc>>c.share;if(!q.fail()&&c.outer>c.inner&&c.y1>c.y0&&out.size()>first)out[first].columns.push_back(c);continue;}
                if(k=="strength"){double a,b;if(out.size()>first&&!out[first].columns.empty())while(q>>a>>b)out[first].columns.back().strength.push_back({a,b});continue;}
                if(k!="shelter")continue;for(int i=0;i<3;++i)q>>r.lo[i]>>r.hi[i];q>>r.edge>>r.day;if(!q.fail()&&r.edge>0&&r.day>0)out.push_back(r);}
        }
        std::fprintf(stderr,"PERI_CIV_SHELTER: %zu rooms\n",out.size());return out;}();
    return all;
}
#else
;
#endif
inline double smooth(double q){q=std::clamp(q,0.,1.);return q*q*(3-2*q);}
inline double on(const double* a,const double* b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
// point: metres from the middle of the body, its own axes. The room it lies in deepest, and the point in the axes of that place. 0: in the open, 1: closed off
inline double closedAt(int body,const double point[3],const Room** which=nullptr,double* at=nullptr){
    double most=0;for(const Room& r:rooms()){if(r.body!=body)continue;const double d[3]={point[0]-r.o[0],point[1]-r.o[1],point[2]-r.o[2]},p[3]={on(d,r.e),on(d,r.u),on(d,r.n)};
        double k=1;for(int i=0;i<3;++i)k=std::min(k,std::min(p[i]-r.lo[i],r.hi[i]-p[i])/r.edge);if(k<=most)continue;most=k;if(which)*which=&r;if(at)for(int i=0;i<3;++i)at[i]=p[i];}
    return most*most*(3-2*most);
}
// Share of the half sky over a level ground that the openings of the room fill, seen from p (axes of the place): radius^2/(radius^2+height^2) straight below, less to the side. Whoever lights a point multiplies it with a ray to the opening: this number knows no towers.
inline double openingShare(const Room& r,const double p[3]){
    double sum=0;for(const Hole& h:r.holes){const double y=h.y-p[1];if(y<=0){sum=1;continue;}const double s=(p[0]-h.x)*(p[0]-h.x)+(p[2]-h.z)*(p[2]-h.z),a=h.radius*h.radius,b=s+y*y+a;sum+=.5*(1-(s+y*y-a)/std::sqrt(std::max(1e-12,b*b-4*a*s)));}
    return std::min(1.,sum);
}
// What a70b's meter asks (PERI_CIV_INDOOR, FieldLight::shelter): which share of the light passes from direction `way`, for an eye in the room. 1 through an opening, soft at its rim, else 0.
inline double passesAt(int body,const double eye[3],const double way[3]){
    const Room* r=nullptr;double p[3];if(closedAt(body,eye,&r,p)<=0||!r)return 1;const double w[3]={on(way,r->e),on(way,r->u),on(way,r->n)};if(w[1]<=1e-6)return 0;
    double most=0;for(const Hole& h:r->holes){const double t=(h.y-p[1])/w[1];if(t<=0)return 1;const double x=p[0]+w[0]*t-h.x,z=p[2]+w[2]*t-h.z,q=std::clamp((1.08*h.radius-std::sqrt(x*x+z*z))/(.16*h.radius),0.,1.);most=std::max(most,q*q*(3-2*q));}
    return most;
}
// What a70b's meter asks as its third question: how many full suns arrive at the eye by the place's own mirrors. 1: as strong as a surface facing the sun outside; may be more than 1.
// 0 without a column or without sun. The pattern inside the column and the shade of trees are left out: the eye must not flicker.
inline double arrivesAt(int body,const double eye[3],const double sun[3]){
    double sum=0;for(const Room& r:rooms()){if(r.body!=body||r.columns.empty())continue;const double d[3]={eye[0]-r.o[0],eye[1]-r.o[1],eye[2]-r.o[2]},p[3]={on(d,r.e),on(d,r.u),on(d,r.n)};
        const double high=std::asin(std::clamp(on(sun,r.u)/std::sqrt(std::max(1e-30,on(sun,sun))),-1.,1.))*57.29577951308232;
        for(const Column& c:r.columns){const auto& s=c.strength;if(s.size()<2||high<=s[0].first)continue;const double x=p[0]-c.x,z=p[2]-c.z;
            const double side=smooth((c.outer-std::sqrt(x*x+z*z))/(c.outer-c.inner)),level=smooth((p[1]-c.y0+20)/20)*smooth((c.y1+20-p[1])/20);if(side<=0||level<=0)continue;
            double k=s.back().second;for(size_t i=1;i<s.size();++i)if(high<s[i].first){      // a curve without corners through the table that never swings past its points
                const auto rise=[&](size_t j){return (s[j].second-s[j-1].second)/std::max(1e-9,s[j].first-s[j-1].first);};
                const auto lean=[&](size_t j){if(j==0||j+1>=s.size())return 0.;const double a=rise(j),b=rise(j+1);return a*b<=0?0.:2*a*b/(a+b);};
                const double w=s[i].first-s[i-1].first,q=(high-s[i-1].first)/w,q2=q*q,q3=q2*q;k=(2*q3-3*q2+1)*s[i-1].second+(q3-2*q2+q)*w*lean(i-1)+(3*q2-2*q3)*s[i].second+(q3-q2)*w*lean(i);break;}
            sum+=std::max(0.,k)*side*level*(c.share+(1-c.share)*smooth((p[1]-c.yc+15)/30));}}
    return sum*smooth(2*closedAt(body,eye));      // nothing left where the room ends: there the meter stops asking, and any rest would be a jump. Unchanged where the room is at least half closed
}
}
