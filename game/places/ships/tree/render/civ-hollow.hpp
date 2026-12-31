#pragma once
// Halls carved into the land's rock. A hollow is empty space with rock all round it, open only at its mouth.
// Line of the EXTRA file (PERI_CIV_EXTRA, eng.py extra=FILE), because the plant side refuses unknown words in the place file:  hollow x y z spin tilt width height depth arch front mat seed
//   x y z        middle of the mouth on its floor: metres east, height as for houses, metres NORTH
//   spin tilt    radians; at spin 0 the hall runs north, at pi/2 east; tilt > 0: the floor climbs inwards
//   width height depth   metres; arch 1: round vault (height is its top, at least width/2), 0: flat ceiling
//   front        metres before the mouth where the land is taken away too, for a cliff that bulges
//   mat          material of the rock (enum Mat), seed: its pattern
// Several hollows that touch or overlap are one space: nave, aisles, doorway, stair shaft.
// Limits today: the eye must be outside (the renderer's own land still closes the hall from within); a hollow has straight walls.
#include <string>
#include <vector>
namespace civcity {
struct Hollow {
    civ::P at,ax[3];double half,tall,deep,front;bool arch;int mat;unsigned key;
    Hollow(const double* v):at{v[0],v[1],v[2]},half(v[5]/2),tall(v[6]),deep(v[7]),front(v[9]),arch(v[8]>.5),mat(int(v[10])),key(unsigned(v[11])*2654435761u|1u){
        const double c=std::cos(v[3]),s=std::sin(v[3]),k=std::cos(v[4]),r=std::sin(v[4]);ax[0]={c,0,-s};ax[2]={s*k,r,c*k};ax[1]=ax[2].cross(ax[0]);
    }
    civ::P turn(civ::P q)const{return {q.dot(ax[0]),q.dot(ax[1]),q.dot(ax[2])};}
    civ::P into(civ::P q)const{return turn(q-at);}
    civ::P back(civ::P q)const{return ax[0]*q.x+ax[1]*q.y+ax[2]*q.z;}
    double spring()const{return tall-half;}
    void box(civ::P& lo,civ::P& hi)const{lo={-half,0,0};hi={half,tall,deep};}      // in the hollow's own axes: all rock a ray can meet lies on or in it
    bool section(double x,double y,double e)const{return std::abs(x)<=half+e&&y>=-e&&y<=tall+e&&(!arch||y<=spring()||std::hypot(x,y-spring())<=half+e);}
    bool holds(civ::P q,double low,double e)const{return q.z>=low-e&&q.z<=deep+e&&section(q.x,q.y,e);}
    // Where a ray from inside leaves (o, d in the hollow's axes), the normal into the space, and whether that is the mouth.
    double leave(civ::P o,civ::P d,double low,civ::P& n,bool& mouth)const{
        double t=1e30;mouth=false;const auto side=[&](double room,double speed,civ::P m,bool open){if(speed>1e-12)if(const double q=std::max(0.,room/speed);q<t){t=q;n=m;mouth=open;}};
        side(half-o.x,d.x,{-1,0,0},false);side(half+o.x,-d.x,{1,0,0},false);side(tall-o.y,d.y,{0,-1,0},false);side(o.y,-d.y,{0,1,0},false);side(deep-o.z,d.z,{0,0,-1},false);side(o.z-low,-d.z,{0,0,1},true);
        if(arch){
            const double y=o.y-spring();
            if(y+d.y*t>0&&std::hypot(o.x+d.x*t,y+d.y*t)>half){             // it meets the vault first
                const double A=d.x*d.x+d.y*d.y,B=o.x*d.x+y*d.y,C=o.x*o.x+y*y-half*half,D=B*B-A*C;
                if(A>1e-18&&D>=0){t=std::max(0.,(-B+std::sqrt(D))/A);n=civ::P{-(o.x+d.x*t),-(y+d.y*t),0}.unit();mouth=false;}
            }
        }
        return t;
    }
};
struct Hollows {
    std::vector<Hollow> all;
    bool empty()const{return all.empty();}
    const Hollow* at(civ::P p)const{for(const Hollow& q:all)if(q.holds(q.into(p),-q.front,0))return &q;return nullptr;}      // with the space before the mouth
    // Metres from a point in a hall to the open air; an aisle whose own mouth lies in another hall counts from that one's mouth. 0 outside.
    double depth(civ::P p)const{double far=0;for(const Hollow& q:all){const civ::P e=q.into(p);if(!q.holds(e,0,.1))continue;double more=0;for(const Hollow& o:all)if(&o!=&q&&o.holds(o.into(q.at),0,.1))more=std::max(more,o.into(q.at).z);far=std::max(far,e.z+more);}return far;}
    // First rock a ray meets inside our halls. land: the ray starts where the engine's land is cut away; otherwise it starts anywhere and may enter through a mouth.
    bool rock(civ::P o,civ::P d,double from,civ::Found& h,bool land=false)const{
        double t=from;const auto low=[&](const Hollow& q){return land?-q.front:0.;};const auto inside=[&](double s){for(const Hollow& q:all)if(q.holds(q.into(o+d*s),low(q),1e-7))return true;return false;};
        if(!inside(t)){
            if(land)return false;double first=h.t;bool any=false;
            for(const Hollow& q:all){const civ::P a=q.into(o),b=q.turn(d);if(b.z<=1e-12)continue;const double s=-a.z/b.z;if(s>from&&s<first&&q.section(a.x+b.x*s,a.y+b.y*s,0)){first=s;any=true;}}
            if(!any)return false;t=first;
        }
        const Hollow* last=nullptr;civ::P n;bool mouth=false;
        for(int step=0;step<64&&t<h.t;++step){                             // from space to space, until no other one goes on
            double best=t+1e-6;const Hollow* next=nullptr;civ::P m;bool open=false;
            for(const Hollow& q:all){
                const civ::P a=q.into(o+d*t),b=q.turn(d);if(!q.holds(a,low(q),1e-6))continue;civ::P k;bool g;const double s=t+q.leave(a,b,low(q),k,g);if(s>best||(!next&&!last&&s>=t)){best=std::max(best,s);next=&q;m=k;open=g;}
            }
            if(!next)break;last=next;n=m;mouth=open;t=best;
        }
        if(!last||mouth||t>=h.t)return false;
        h=civ::Found{};h.t=t;h.n=last->back(n);h.ln=n;h.mat=last->mat;h.key=last->key;h.owner=last->key;h.hit=true;h.local=last->into(o+d*t);for(int i=0;i<3;++i)h.ax[i]=last->ax[i];return true;
    }
};
}
