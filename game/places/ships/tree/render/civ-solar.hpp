#pragma once
// The rays through a sun's disc are parallel over the town. Set them up once
// for the view. Boxes only rule out rays, they never substitute a shadow.
#include <cmath>

namespace civcity {
template<class Point> struct SolarDisc {
    Point ways[40], sun, a, b;
    struct Bound {
        Point middle;
        double x, y, z;
    } houses, moving;
    double slope;
    bool closed;

    template<class Forms> void start(Point s, double radius, Point low, Point high, bool carved, const Forms& forms) {
        sun = s;
        a = (std::abs(s.y)<.9 ? Point{0,1,0} : Point{1,0,0}).cross(s).unit();
        b = s.cross(a);
        slope = std::abs(radius)*1.00001 + 1e-8;
        closed = !carved && s.dot(s)>.99999 && s.dot(s)<1.00001;
        auto envelope = [&](Point lo, Point hi) {
            Point mid = (lo+hi)*.5, half = (hi-lo)*.5;
            auto reach = [&](Point d) {return std::abs(d.x*half.x) + std::abs(d.y*half.y) + std::abs(d.z*half.z) + .1;};
            return Bound{mid, reach(a), reach(b), reach(s)};
        };
        houses = envelope(low,high);
        moving = forms.node.empty() ? houses : envelope(forms.node[0].lo,forms.node[0].hi);
        auto way = [&](double r, double q) {return (s+a*(radius*r*std::cos(q))+b*(radius*r*std::sin(q))).unit();};
        ways[0] = ways[7] = way(0,0);
        for(int i=0;i<6;++i)ways[i+1] = way(.9,i*M_PI/3);
        for(int i=0;i<30;++i)ways[i+8] = way(std::sqrt((i+.5)/30),2.399963*i);
        ways[38] = ways[39] = ways[32];
    }
    bool misses(Point p, const Bound& box) const {
        const Point c = box.middle-p;
        // The transverse distance to any ray is at most slope per metre
        // along the central ray. Use the far side of the entire box.
        const double z = c.dot(sun)+box.z;
        return z<0 || std::abs(c.dot(a))>box.x+slope*z || std::abs(c.dot(b))>box.y+slope*z;
    }
};
// Ask the same shadow queries as blocked() in groups of eight in parallel.
// If there are many moving forms or deep copies, finish with the scalar walk.
template<class View, class P> unsigned blocked8(const View& v,const P* o,const P* d,unsigned want,bool clearHouses=false) {
    lampray::Rays8 a,b;
    lampray::V8 far;
    for(int j=0;j<8;++j){
        a.x[j]=o[j].x; a.y[j]=o[j].y; a.z[j]=o[j].z;
        b.x[j]=d[j].x; b.y[j]=d[j].y; b.z[j]=d[j].z;
        far[j]=v.reach;
    }
    unsigned shut=0;
    if(!clearHouses){
        bool scalar=true;
        if((want&(want-1))&&v.at.hollows.empty()){
            lampray::Body last{};
            shut=lampray::Wide::get().many(v.at.kit.lib.f,v.at.root,a,b,far,want,last,scalar)&want;
        }
        if(scalar)for(unsigned q=want&~shut;q;q&=q-1){
            const int j=__builtin_ctz(q);
            civ::Found h; h.t=v.reach;
            if(v.at.trace(o[j],d[j],1e-3,h,true))shut|=1u<<j;
        }
    }
    const unsigned open=want&~shut;
    if(!open||v.forms->empty())return shut;
    const auto& c=*v.forms;
    int which[16]; unsigned char masks[16];
    static const bool wide=__builtin_cpu_supports("avx512f")&&__builtin_cpu_supports("avx512dq")&&__builtin_cpu_supports("avx512vl");
    const int n=wide ? lampray::five::crowd8(c,a,b,far,open,which,masks,16)
                     : lampray::two::crowd8(c,a,b,far,open,which,masks,16);
    if(n<0){
        for(unsigned q=open;q;q&=q-1){
            const int j=__builtin_ctz(q);
            if(c.walk(o[j],d[j],1e-3,v.reach,[&](const auto& e){
                const P p=e.into(o[j]-e.at),w=e.into(d[j]);
                return e.near(p,w,1e-3,v.reach)&&e.form->blocks(p,w,1e-3,v.reach,0);
            }))shut|=1u<<j;
        }
        return shut;
    }
    for(int k=0;k<n;++k){
        const unsigned ask=masks[k]&~shut;
        if(!ask)continue;
        const auto& e=c.all[which[k]];
        if(e.form->sunWide()){
            P p[8],w[8];
            const int first=__builtin_ctz(ask);
            for(int j=0;j<8;++j){
                const int i=ask>>j&1?j:first;
                p[j]=e.into(o[i]-e.at);
                w[j]=e.into(d[i]);
            }
            shut|=e.form->sun8(p,w,v.reach,ask)&ask;
        }else for(unsigned q=ask;q;q&=q-1){
            const int j=__builtin_ctz(q);
            if(e.form->blocks(e.into(o[j]-e.at),e.into(d[j]),1e-3,v.reach,0))shut|=1u<<j;
        }
    }
    return shut;
}
}
