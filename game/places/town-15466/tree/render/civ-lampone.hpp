// Included inside civ-city.cpp, before lampShade(). PERI_CIV_LAMPONE=1: one walk for a point with a large lamp instead of one for every bundle of eight rays.
// The walk collects every movable body in the cone round all the point's rays; the rays then ask only this list. The cone holds every ray, so the answer is the same bit for bit.
namespace one {
inline bool on(){static const bool n=number("PERI_CIV_LAMPONE",0)!=0;return n;}
struct Near {int form,from,to;bool solids;unsigned long long rest;P o;};                       // one form in the cone; its solids there are from..to of the list; o: the point in its axes
struct Line {P o;double ix,iy,iz,far,r;                                 // a cone as Disc::walk takes it: the middle ray, every box wider by r
    Line(P o_,P d,double far_,double r_):o(o_),far(far_),r(r_){const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};ix=inv(d.x);iy=inv(d.y);iz=inv(d.z);}
    bool box(double lx,double ly,double lz,double hx,double hy,double hz)const{
        const double ax=(lx-r-o.x)*ix,bx=(hx+r-o.x)*ix,ay=(ly-r-o.y)*iy,by=(hy+r-o.y)*iy,az=(lz-r-o.z)*iz,bz=(hz+r-o.z)*iz;
        return !(std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),0.})>std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far}));}
};
// Box, cylinder and oval lie within -1..1 of their own axes: may the cone meet that block? The other kinds always stay in the list.
inline bool may(const Solid& s,P o,P d,double far,double r){
    if(!(s.kind==civ::Box||s.kind==civ::Cylinder||s.kind==civ::Oval)||std::min({s.h.x,s.h.y,s.h.z})<1e-7)return true;
    const P e=o-s.c;double in=0,out=far;const double p[3]={e.dot(s.u),e.dot(s.v),e.dot(s.w)},q[3]={d.dot(s.u),d.dot(s.v),d.dot(s.w)},h[3]={s.h.x,s.h.y,s.h.z};
    for(int i=0;i<3;++i){
        const double w=(h[i]+r)*1.000001+1e-6;if(std::abs(q[i])<1e-12){if(std::abs(p[i])>w)return false;continue;}
        const double a=(-w-p[i])/q[i],b=(w-p[i])/q[i];in=std::max(in,std::min(a,b));out=std::min(out,std::max(a,b));}
    return in<=out;
}
inline void gather(const Crowd& c,P o,P d,double far,double r,std::vector<Near>& near,std::vector<const Solid*>& solid){
    near.clear();solid.clear();if(c.all.empty())return;const Line line(o,d,far,r);int st[64],n=0;
    const auto take=[&](int i){                                 // form number i, if the cone meets its box
        const Posed& e=c.all[size_t(i)];const P a=e.into(o-e.at),b=e.into(d);const Line own(a,b,far,r);if(!own.box(e.form->lo.x,e.form->lo.y,e.form->lo.z,e.form->hi.x,e.form->hi.y,e.form->hi.z))return;
        const civ::Tree* t=e.form->solids();Near g{i,int(solid.size()),0,t!=nullptr,t?e.form->othersNear(a,b,far,r):~0ull,a};
        if(t&&!t->nodes().empty()){
            int st2[64],m=0;st2[m++]=0;
            while(m){
                const auto& u=t->nodes()[size_t(st2[--m])];if(!own.box(u.lo[0],u.lo[1],u.lo[2],u.hi[0],u.hi[1],u.hi[2]))continue;
                if(u.b<0)for(int k=u.a;k<u.a-u.b;++k){const Solid& s=t->all[size_t(t->sorted()[size_t(k)])];if(may(s,a,b,far,r))solid.push_back(&s);}
                else{st2[m++]=u.a;st2[m++]=u.b;}}}
        g.to=int(solid.size());near.push_back(g);};
    // Forms that span the whole section (the flying traffic) stand beside the tree: first those, as in Crowd::walk. The longest ray of the cone is shorter than far+r.
    if(const size_t first=lampray::beside(c,0);first<c.all.size()&&!lampray::afar(c,o,far+r,0))for(size_t i=first;i<c.all.size();++i)take(int(i));
    if(c.node.empty())return;st[n++]=0;
    while(n){
        const auto& q=c.node[size_t(st[--n])];if(!line.box(q.lo.x,q.lo.y,q.lo.z,q.hi.x,q.hi.y,q.hi.z))continue;
        if(q.b>=0){st[n++]=q.a;st[n++]=q.b;continue;}
        for(int i=q.a;i<q.a-q.b;++i)take(i);
    }
}
}
