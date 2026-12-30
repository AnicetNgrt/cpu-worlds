#pragma once
// form croom x y z spin HOME*8+FLOOR      the furniture of one hollow, made by the rooms agent's home_rooms::make (frozen version 5 kit, home-rooms.hpp and open-rooms.hpp, copied unchanged).
// The hollows come from the file in PERI_CIV_CARVEDROOMS, one line a floor: HOME FAMILY WEALTH ADULTS CHILDREN OLD hx hz high     floors of one home stand together, the first is the one at the street; the door is on side 0 (-z).
// PERI_CIV_ROOMS=0 or no file: no furniture. Lamps are drawn as unlit glass only: their hours need the hook a5fb makes after 05:15 UTC.
#include "civ-form.hpp"
#include "carved/building.hpp"
#include "carved/home-rooms.hpp"
#include <map>
#include <mutex>
namespace civcity::carving {
struct Furniture final:Form {
    struct Piece {P c,h;double s,k;int shape;P colour;double rough;P lo,hi;};std::vector<Piece> piece;
    static P tone(civ::open_rooms::Stuff s,float t,unsigned house,const building::Site& site){
        using S=civ::open_rooms::Stuff;const auto coat=[&](int part,unsigned k){return building::coat(site,part,house+7u,0,k).c;};const unsigned k=unsigned(t*7.99f);
        switch(s){case S::Wood:case S::Board:return coat(building::Frame,k);case S::DarkWood:case S::Log:return coat(building::Frame,k)*.62;case S::Metal:return {.30,.29,.28};case S::Iron:case S::Coal:return {.045,.043,.042};case S::Brass:return {.42,.29,.11};
            case S::Cloth:case S::Wool:return coat(building::Cloth,k);case S::Leather:return {.20,.11,.06};case S::Paper:case S::Wax:return {.62,.57,.46};case S::Straw:case S::Bread:case S::Sack:case S::Rope:return {.42,.33,.19};case S::Fruit:return {.45,.16,.05};case S::Root:return {.36,.22,.12};case S::Leaf:return {.09,.15,.05};case S::Fish:return {.33,.34,.35};
            case S::Stone:return building::stone(site.rock).cut;case S::Peat:return {.09,.065,.045};case S::Ember:return {.12,.05,.03};case S::Ice:return {.7,.75,.78};case S::Enamel:return {.62,.60,.54};case S::Glass:case S::LampGlass:return {.50,.49,.44};default:return building::stone(building::Clay).cut*(.8+.4*t);}}
    Furniture(const civ::home_rooms::Room& r,unsigned house){
        const building::Site site=Rock::folk();lo={1e9,1e9,1e9};hi={-1e9,-1e9,-1e9};
        for(const auto& b:r.bodies){if(b.shown==civ::open_rooms::Shown::Closed)continue;Piece q;q.c={b.c.x,b.c.y,b.c.z};q.h={std::max(.002f,b.h.x),std::max(.002f,b.h.y),std::max(.002f,b.h.z)};q.s=b.turn;q.k=std::sqrt(std::max(0.,1-q.s*q.s));q.shape=int(b.shape);q.colour=tone(b.stuff,b.tint,house,site);q.rough=b.stuff==civ::open_rooms::Stuff::Brass||b.stuff==civ::open_rooms::Stuff::Glass||b.stuff==civ::open_rooms::Stuff::LampGlass||b.stuff==civ::open_rooms::Stuff::Enamel?.35:.85;
            const P e{std::abs(q.k)*q.h.x+std::abs(q.s)*q.h.z,q.h.y,std::abs(q.s)*q.h.x+std::abs(q.k)*q.h.z};q.lo=q.c-e;q.hi=q.c+e;lo={std::min(lo.x,q.lo.x),std::min(lo.y,q.lo.y),std::min(lo.z,q.lo.z)};hi={std::max(hi.x,q.hi.x),std::max(hi.y,q.hi.y),std::max(hi.z,q.hi.z)};piece.push_back(q);}
        if(piece.empty()){lo={0,0,0};hi={.01,.01,.01};}}
    static bool slab(P o,P d,P l,P h,double a,double b,double& t,int& side){
        const double O[3]={o.x,o.y,o.z},D[3]={d.x,d.y,d.z},L[3]={l.x,l.y,l.z},H[3]={h.x,h.y,h.z};side=0;for(int k=0;k<3;++k){if(std::abs(D[k])<1e-12){if(O[k]<L[k]||O[k]>H[k])return false;continue;}double u=(L[k]-O[k])/D[k],v=(H[k]-O[k])/D[k];int s=-(k+1);if(u>v){std::swap(u,v);s=k+1;}if(u>a){a=u;side=s;}b=std::min(b,v);if(a>b)return false;}t=a;return true;}
    static P axis(P v,int shape){return shape==1?P{v.y,v.x,v.z}:shape==3?P{v.x,v.z,v.y}:v;}      // a lying cylinder is looked at as a standing one
    static bool hit(const Piece& q,P o,P d,double from,double far,double& t,P& n){
        double g;int side;if(!slab(o,d,q.lo-P{1e-6,1e-6,1e-6},q.hi+P{1e-6,1e-6,1e-6},from,far,g,side))return false;const P w=o-q.c;
        if(q.shape==0){const P a{q.k*w.x-q.s*w.z,w.y,q.s*w.x+q.k*w.z},e{q.k*d.x-q.s*d.z,d.y,q.s*d.x+q.k*d.z};if(!slab(a,e,q.h*-1.,q.h,from,far,t,side)||!side)return false;const double s=side>0?1:-1;P m{0,0,0};(std::abs(side)==1?m.x:std::abs(side)==2?m.y:m.z)=s;n={q.k*m.x+q.s*m.z,m.y,-q.s*m.x+q.k*m.z};return true;}
        const P a=axis(w,q.shape),e=axis(d,q.shape),h=axis(q.h,q.shape);
        if(q.shape==4){const P u{a.x/h.x,a.y/h.y,a.z/h.z},v{e.x/h.x,e.y/h.y,e.z/h.z};const double A=v.dot(v),B=u.dot(v),C=u.dot(u)-1,D=B*B-A*C;if(D<0)return false;t=(-B-std::sqrt(D))/A;if(t<from||t>far)return false;const P m=u+v*t;n=P{m.x/h.x,m.y/h.y,m.z/h.z}.unit();return true;}
        const double ux=a.x/h.x,uz=a.z/h.z,vx=e.x/h.x,vz=e.z/h.z,A=vx*vx+vz*vz,B=ux*vx+uz*vz,C=ux*ux+uz*uz-1;bool ok=false;P m{0,0,0};
        if(A>1e-14){const double D=B*B-A*C;if(D>=0){const double s=(-B-std::sqrt(D))/A,y=a.y+e.y*s;if(s>=from&&s<=far&&std::abs(y)<=h.y){t=s;m=P{(ux+vx*s)/h.x,0,(uz+vz*s)/h.z}.unit();ok=true;}}}
        if(std::abs(e.y)>1e-12){const double y=e.y>0?-h.y:h.y,s=(y-a.y)/e.y,x=ux+vx*s,z=uz+vz*s;if(s>=from&&s<=far&&x*x+z*z<=1&&(!ok||s<t)){t=s;m={0,e.y>0?-1.:1.,0};ok=true;}}
        if(ok)n=axis(m,q.shape);return ok;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& out)const override{
        const Piece* best=nullptr;double t=far;P n{0,1,0};for(const Piece& q:piece){double s;P m;if(hit(q,o,d,from,t,s,m)){t=s;n=m;best=&q;}}if(!best)return false;
        out=FormHit{};out.t=t;out.flat=out.normal=n;const P p=o+d*t;const double fine=noise(p.x/.03,p.y/.03,p.z/.03,71)*(1-ramp(.01,.04,t*pixel));const P c=best->colour*(1+.10*fine);out.colour={std::clamp(c.x,.01,.9),std::clamp(c.y,.01,.9),std::clamp(c.z,.01,.9)};out.rough=best->rough;return true;}
    bool blocks(P o,P d,double from,double far,double)const override{double t;P n;for(const Piece& q:piece)if(hit(q,o,d,from,far,t,n))return true;return false;}
    static std::shared_ptr<const Form> make(unsigned seed,double){
        const char *file=std::getenv("PERI_CIV_CARVEDROOMS"),*on=std::getenv("PERI_CIV_ROOMS");if(!file||!*file||(on&&*on=='0'))return nullptr;
        static std::mutex one;static std::map<std::string,std::map<unsigned,std::vector<std::shared_ptr<const Form>>>> all;std::lock_guard<std::mutex> hold(one);
        if(!all.count(file)){auto& homes=all[file];struct House {civ::home_rooms::Life life;std::vector<civ::home_rooms::Floor> floor;};std::map<unsigned,House> read;std::FILE* f=std::fopen(file,"r");char line[400];
            while(f&&std::fgets(line,sizeof line,f)){unsigned h,family;float wealth,hx,hz,high;int a,c,o;if(std::sscanf(line,"%u %u %f %d %d %d %f %f %f",&h,&family,&wealth,&a,&c,&o,&hx,&hz,&high)!=9)continue;House& q=read[h];q.life.street=family;q.life.place=h;q.life.job=h%3?civ::home_rooms::Job::Herding:civ::home_rooms::Job::Gardening;q.life.mean=27;q.life.dry=.9f;q.life.wealth=wealth;q.life.tidy=.35f+.5f*wealth;q.life.adults=a;q.life.children=c;q.life.old=o;civ::home_rooms::Floor r;r.use="room";r.hx=hx;r.hz=hz;r.high=high;r.door=0;r.z=float(q.floor.size())*20;q.floor.push_back(r);}
            if(f)std::fclose(f);size_t n=0;for(const auto& [h,q]:read){const auto home=civ::home_rooms::make(q.life,q.floor);for(const auto& r:home.rooms){homes[h].push_back(std::make_shared<Furniture>(r,h));n+=r.bodies.size();}}
            std::fprintf(stderr,"PERI_CIV: carved rooms %zu homes, %zu bodies of furniture\n",read.size(),n);}
        const auto& homes=all[file];const auto it=homes.find(seed/8);return it==homes.end()||seed%8>=it->second.size()?nullptr:it->second[seed%8];}
};
}
