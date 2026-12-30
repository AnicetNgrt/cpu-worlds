#pragma once
#include "sure.hpp"      // sine, cosine and the like, the same bits on every processor and compiler (house kit, from ready-6a on)
// The moored boats of a place, moved once per picture, before its first ray. A boat stays what it was, a copy of its own part: only the copy's place and
// axes change, so no ray costs more and its materials stay. Boxes in the tree are made with room for the movement (afloat::most, afloat::tilt).
// Ropes and gangways are small parts of their own and are built anew. NOT for two pictures of different times at once in one program.
#include "afloat.hpp"
#include <cstdlib>
#include <functional>
namespace civ {
struct Fleet {
    struct Line {int part=-1;P from,to;double sag=.3,thick=.016,length=0;int mat=0;bool walk=false;afloat::Rope rope;};      // from: fixed, on land; to: on the boat, its own axes; both relative to where the part lies
    struct Boat {int part=-1;P at;double spin=0;afloat::Craft hull;int cut=0,cuts=0;std::vector<double> level,mid;double rim=.6;std::vector<Line> line;std::vector<std::pair<int,int>> copy;};      // copy: (root, number)
    std::vector<Boat> boat;std::vector<std::pair<int,Box3>> kept;
    static bool on(){static const bool q=[]{const char* n=std::getenv("PERI_CIV_AFLOAT");return n&&*n!='0';}();return q;}
    static Part build(const Line& l,const Boat& b,const afloat::Frame& f){Build q;const P to=f.out(l.to)-l.from;if(l.walk)afloat::gangway(q,{0,0,0},to,l.length,.62,l.mat);else afloat::draw(q,l.rope,{0,0,0},to,l.thick,l.mat);(void)b;return q.take();}
    void line(Forest& f,Boat& b,Line l){const afloat::Frame still=afloat::frame(b.at,b.spin,{});const P to=still.out(l.to)-l.from;if(l.walk)l.length=to.size()+.35;else l.rope=afloat::rope({0,0,0},to,l.sag);l.part=f.add(build(l,b,still));b.line.push_back(l);}
    // Before the town's tree is built: larger boxes for everything that moves. After it: the true ones again
    void room(Forest& f,Build& all){for(const Boat& b:boat)for(const Line& l:b.line)all.place(l.part,l.from);      // ropes last: a copy's number decides its tones, and nobody else's may change
        for(const Boat& b:boat){const double pad=afloat::most+afloat::tilt*b.hull.length/2+.35;const auto grow=[&](int k){Box3& q=f.part[size_t(k)].box;kept.push_back({k,q});q.lo=q.lo-P{pad,pad,pad};q.hi=q.hi+P{pad,pad,pad};};grow(b.part);for(const Line& l:b.line)grow(l.part);}}
    void settle(Forest& f,std::initializer_list<int> roots){for(const auto& k:kept)f.part[size_t(k.first)].box=k.second;kept.clear();for(Boat& b:boat)for(int r:roots)if(r>=0){const auto& c=f.part[size_t(r)].copy;for(size_t i=0;i<c.size();++i)if(c[i].part==b.part)b.copy.push_back({r,int(i)});}
        if(on())std::fprintf(stderr,"PERI_CIV: %zu boats can move with the water\n",boat.size());}
    // ask(boat, east, north, time): the water at a point of the place, height against the boat's still water line, slopes to east and north
    template<class Cut,class Ask>void sail(Forest& f,std::vector<Cut>& cuts,double time,Ask ask){
        int asked=0,moved=0,ground=0;double high=0,lean=0;
        for(Boat& b:boat){const double c=sure::cos(b.spin),s=sure::sin(b.spin);
            afloat::Pose p=afloat::pose(b.hull,time,[&](double x,double z,double t){afloat::Water w=ask(b,b.at.x+c*x+s*z,b.at.z-s*x+c*z,t);const double e=w.ahead,n=w.port;w.ahead=c*e-s*n;w.port=s*e+c*n;return w;});
            static const char* test=std::getenv("PERI_CIV_AFLOAT_TEST");if(test){double v[3]={};std::sscanf(test,"%lf:%lf:%lf",v,v+1,v+2);p.rise=v[0];p.pitch=v[1];p.roll=v[2];}                 // one fixed pose for all, to look at ropes, cuts and boxes
            const afloat::Frame q=afloat::frame(b.at,b.spin,p);asked+=p.asked;moved+=p.rise!=0||p.pitch!=0||p.roll!=0;ground+=p.aground;high=std::max(high,std::abs(p.rise));lean=std::max({lean,std::abs(p.pitch),std::abs(p.roll)});
            for(const auto& k:b.copy){Copy& e=f.part[size_t(k.first)].copy[size_t(k.second)];e.at=q.at;e.u=q.u;e.v=q.v;e.w=q.w;}
            for(int i=0;i<b.cuts;++i){Cut& e=cuts[size_t(b.cut+i)];e.y=q.out({b.mid[size_t(i)],b.level[size_t(i)],0}).y;e.tilt=sure::tan(p.pitch);}
            for(const Line& l:b.line){Part n=build(l,b,q);f.finish(n);f.part[size_t(l.part)]=std::move(n);}}
        if(!boat.empty())std::fprintf(stderr,"PERI_CIV: %d of %zu boats moved at %.3f s, %d questions to the water, highest %.3f m, most tilted %.3f, %d aground\n",moved,boat.size(),time,asked,high,lean,ground);
    }
};
}
