#pragma once
// What a maker tells the tools about its floors (PERI_ROCK_LIST=1): `LIST stand x y z ax az half-length half-width slope`, the line civ/travel/WALKABLE.md asks for. In the builder's present frame:
// a level or sloping rectangle x0..x1 by z0..z1, y0 at x0 and y1 at x1. Nothing is drawn by it.
#include "ground.hpp"
namespace civ::rock {
struct Told {std::string name;P at;};inline std::vector<Told>& told(){static std::vector<Told> t;return t;}
inline void stand(const Build& b,double x0,double x1,double z0,double z1,double y0,double y1){
    static const bool on=std::getenv("PERI_ROCK_LIST")!=nullptr;if(!on||x1-x0<.05||z1-z0<.05)return;const P m=b.at+b.turn({(x0+x1)/2,(y0+y1)/2,(z0+z1)/2}),u=b.turn({1,0,0});
    std::fprintf(stderr,"LIST stand %.3f %.3f %.3f %.6f %.6f %.3f %.3f %.6f\n",m.x,m.y,m.z,u.x,u.z,(x1-x0)/2,(z1-z0)/2,(y1-y0)/(x1-x0));
}
// A floor that climbs from one point to the next: from and dir in the builder's present frame, rise over the whole length.
inline void standAlong(Build& b,P from,P dir,double len,double half,double rise){
    const P keep=b.at;const double kept=b.yaw;const P w=b.at+b.turn(from),q=b.turn(dir);b.at=w;b.yaw=std::atan2(-q.z,q.x);stand(b,0,len,-half,half,0,rise);b.at=keep;b.yaw=kept;
}
// `LIST path NAME x y z`: one point of a way on foot, in the order one walks it; place.py makes the `enter` lines from them.
inline void tellPath(const Build& b,const char* kind,int i,P local){
    static const bool on=std::getenv("PERI_ROCK_LIST")!=nullptr;if(!on)return;const P q=b.at+b.turn(local);std::fprintf(stderr,"LIST path %s-%d %.3f %.3f %.3f\n",kind,i,q.x,q.y,q.z);told().push_back({std::string(kind)+"-"+std::to_string(i),q});
}
// Does anything stand in a way that was told? Every solid against a person walking it: .35 m wide to each side, from .5 m (what is lower is climbed) to 2.3 m over the floor.
inline void checkPaths(const std::vector<Solid>& all){
    const auto& t=told();int bad=0;for(size_t i=1;i<t.size();++i){if(t[i].name!=t[i-1].name)continue;const P a=t[i-1].at,e=t[i].at-a;const int n=std::max(1,int(e.size()/.3));
        for(const Solid& s:all){const double r=s.h.size()+1.5;const P m=s.c-a;const double k=std::clamp(m.dot(e)/std::max(1e-9,e.dot(e)),0.,1.);if((m-e*k).size()>r+1.5)continue;
            for(int j=0;j<=n;++j){bool in=false;for(double y:{.75,1.1,1.6,2.25})for(double o:{-.35,0.,.35}){const P f=P{-e.z,0,e.x}.unit(),q=a+e*(double(j)/n)+P{0,y,0}+f*o-s.c;const double x=q.dot(s.u),Y=q.dot(s.v),z=q.dot(s.w);
                    if(std::abs(x)>s.h.x||std::abs(Y)>s.h.y||std::abs(z)>s.h.z)continue;if(s.kind==Arch)continue;if(s.kind==Cylinder&&x*x/(s.h.x*s.h.x)+z*z/(s.h.z*s.h.z)>1)continue;if(s.kind==Oval&&x*x/(s.h.x*s.h.x)+z*z/(s.h.z*s.h.z)+Y*Y/(s.h.y*s.h.y)>1)continue;
                    if(s.kind==Loft){const double v=Y/s.h.y,M=s.h.x;if(std::abs(x/M-v*s.s[4])>s.s[0]+v*s.s[2]||std::abs(z/M-v*s.s[5])>s.s[1]+v*s.s[3])continue;}in=true;}
                if(in){const P q=a+e*(double(j)/n);if(++bad<900)std::fprintf(stderr,"BLOCK %s at %.1f %.1f %.1f: kind %d material %d middle %.1f %.1f %.1f half %.2f %.2f %.2f\n",t[i].name.c_str(),q.x,q.y,q.z,int(s.kind),int(s.mat),s.c.x,s.c.y,s.c.z,s.h.x,s.h.y,s.h.z);break;}}}}
    // PERI_ROCK_NEAR="x y z r x y z r ...": what stands near those points (for a way where the walking test stops).
    if(const char* n=std::getenv("PERI_ROCK_NEAR")){double x,y,z,r;int used=0;while(std::sscanf(n,"%lf,%lf,%lf,%lf%n",&x,&y,&z,&r,&used)==4){n+=used;if(*n==';')++n;for(const Solid& s:all){const P o=P{x,y,z}-s.c;const double dx=std::max(0.,std::abs(o.dot(s.u))-s.h.x),dy=std::max(0.,std::abs(o.dot(s.v))-s.h.y),dz=std::max(0.,std::abs(o.dot(s.w))-s.h.z);if(dx*dx+dy*dy+dz*dz<r*r)std::fprintf(stderr,"NEAR %.1f %.1f %.1f: kind %d material %d middle %.2f %.2f %.2f half %.2f %.2f %.2f up %.2f\n",x,y,z,int(s.kind),int(s.mat),s.c.x,s.c.y,s.c.z,s.h.x,s.h.y,s.h.z,s.v.y);}}}
    std::fprintf(stderr,"rock: ways told %zu points, %d solids in the way\n",t.size(),bad);
}
}
