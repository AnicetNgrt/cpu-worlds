#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <deque>
#include <fstream>
#include <vector>

// Called after all deck pieces have been registered. The same geometry
// that owns the surface also bounds the available air at a root. Build a
// temporary tree over the pieces, stream the craft once, and retain only
// the solids whose extents meet a planted region.
namespace peri::civ {
inline bool stemRod(D3 p,D3 n,double h,D3 a,D3 b,double r0,double r1,double pad=0.){
    const D3 edge=b-a;
    const double len=std::sqrt(dot(edge,edge));
    if(len<1.e-6)return false; // craft.hpp skips these records too
    const D3 u=edge*(1./len),q=p-a;
    const double s=dot(q,u),v=dot(n,u);
    double lo=0.,hi=h;
    if(std::abs(v)<1.e-13){
        if(s< -pad||s>len+pad)return false;
    }else{
        const double t0=(-pad-s)/v,t1=(len+pad-s)/v;
        lo=std::max(lo,std::min(t0,t1));hi=std::min(hi,std::max(t0,t1));
        if(lo>hi)return false;
    }
    const D3 f=q-u*s,d=n-u*v;
    const double k=(r1-r0)/len,r=r0+k*s+(pad>0.?pad*std::sqrt(1.+k*k):0.),w=k*v;
    const double A=dot(d,d)-w*w,B=dot(f,d)-r*w,C=dot(f,f)-r*r;
    auto hit=[&](double t){return ((A*t+2.*B)*t+C)<=1.e-11;};
    return hit(lo)||hit(hi)||(A>0.&&-B>lo*A&&-B<hi*A&&hit(-B/A));
}
// Use the three individually normalized CRAFT axes. p,n,h are identical
// to stemRod. When supplying pad on rounded boxes, multiply it by 1.00001
// for the small measured nonorthogonality of the source frame.
inline bool stemBox(D3 p,D3 n,double h,D3 mid,D3 side,D3 up,D3 along,D3 extent,double radius,double pad=0.){
    const D3 q=p-mid;
    const double x[3]={dot(q,side),dot(q,up),dot(q,along)};
    const double d[3]={dot(n,side),dot(n,up),dot(n,along)};
    const double e[3]={extent.x,extent.y,extent.z};
    double lo=0.,hi=h;
    for(int k=0;k<3;++k){
        const double a=e[k]+pad;
        if(std::abs(d[k])<1.e-13){if(std::abs(x[k])>a)return false;continue;}
        const double u=(-a-x[k])/d[k],v=(a-x[k])/d[k];
        lo=std::max(lo,std::min(u,v));hi=std::min(hi,std::max(u,v));
        if(lo>hi)return false;
    }
    const double r=radius+pad;
    if(r<=0.)return true;
    // Distance from the inner box is convex along a ray. Locate its
    // minimum only when both clipped endpoints miss a rounded edge.
    auto sample=[&](double t,double& slope){
        double dist=0.;slope=0.;
        for(int k=0;k<3;++k){
            const double b=e[k]-radius,at=x[k]+t*d[k];
            const double excess=at-std::clamp(at,-b,b);
            dist+=excess*excess;slope+=excess*d[k];
        }
        return dist<=r*r+1.e-11;
    };
    double left,right;
    if(sample(lo,left)||sample(hi,right))return true;
    if(left>=0.||right<=0.)return false;
    for(int k=0;k<32;++k){
        const double m=.5*(lo+hi);double slope;
        if(sample(m,slope))return true;
        if(slope<0.)lo=m;else hi=m;
    }
    return false;
}
class DeckAir {
    enum Kind {box,rod,egg};
    struct Bounds {
        D3 low{},high{};
        bool overlaps(const Bounds& b)const{
            return high.x>=b.low.x&&high.y>=b.low.y&&high.z>=b.low.z&&
                   low.x<=b.high.x&&low.y<=b.high.y&&low.z<=b.high.z;
        }
        void merge(const Bounds& b){
            low={std::min(low.x,b.low.x),std::min(low.y,b.low.y),std::min(low.z,b.low.z)};
            high={std::max(high.x,b.high.x),std::max(high.y,b.high.y),std::max(high.z,b.high.z)};
        }
    };
    struct Shape {
        Kind kind;
        unsigned material;
        D3 p{},a{},b{},c{},size{};
        double radius=0.,r1=0.;
        Bounds bounds{};
        bool read(const std::string& line){
            const auto* at=line.data()+3;const auto* end=line.data()+line.size();
            auto field=[&](auto& value){
                while(at<end&&(*at==' '||*at=='\t'))++at;
                const auto f=std::from_chars(at,end,value);
                if(f.ec!=std::errc{})return false;
                at=f.ptr;return true;
            };
            auto point=[&](D3& d){return field(d.x)&&field(d.y)&&field(d.z);};
            if(!field(material))return false;
            for(int i=0;i<5;++i){
                while(at<end&&(*at==' '||*at=='\t'))++at;
                while(at<end&&*at!=' '&&*at!='\t')++at;
            }
            if(!point(p)||!point(a))return false;
            if(kind==rod){
                if(!field(radius)||!field(r1)||!(radius>=0.&&r1>=0.))return false;
                const double r=std::max(radius,r1)+1.e-5;
                bounds={{std::min(p.x,a.x)-r,std::min(p.y,a.y)-r,std::min(p.z,a.z)-r},
                        {std::max(p.x,a.x)+r,std::max(p.y,a.y)+r,std::max(p.z,a.z)+r}};
            }else{
                if(!point(b)||!point(c)||!point(size)||(kind==box&&!field(radius)))return false;
                if(!(std::min({size.x,size.y,size.z})>0.)||!(radius>=0.))return false;
                radius=std::min({radius,size.x,size.y,size.z});
                a=unit(a);b=unit(b);c=unit(c);
                const auto bc=cross(b,c),ca=cross(c,a),ab=cross(a,b);
                const double det=std::abs(dot(a,bc));
                if(!(det>.5))return false;
                auto span=[&](double x,double y,double z){
                    return (size.x*std::abs(x)+size.y*std::abs(y)+size.z*std::abs(z))/det+1.e-5;
                };
                const D3 edge{span(bc.x,ca.x,ab.x),span(bc.y,ca.y,ab.y),span(bc.z,ca.z,ab.z)};
                bounds={p-edge,p+edge};
            }
            return true;
        }
        bool meets(D3 point,D3 n,double h)const{
            // The fitted Earth face itself is already the root. Start a
            // few millimetres above it when checking another soil body.
            const double start=kind==box&&material==20?.005:1.e-6;
            if(h<start)return false;
            const auto root=point+n*start,top=point+n*h;
            if(std::max(root.y,top.y)<bounds.low.y||std::min(root.y,top.y)>bounds.high.y||
               std::max(root.x,top.x)<bounds.low.x||std::min(root.x,top.x)>bounds.high.x||
               std::max(root.z,top.z)<bounds.low.z||std::min(root.z,top.z)>bounds.high.z)return false;
            if(kind==rod)return stemRod(root,n,h-start,p,a,radius,r1);
            if(kind==box)return stemBox(root,n,h-start,p,a,b,c,size,radius);
            const auto q=root-p;
            const D3 d{dot(q,a)/size.x,dot(q,b)/size.y,dot(q,c)/size.z};
            const D3 v{dot(n,a)/size.x,dot(n,b)/size.y,dot(n,c)/size.z};
            const auto at=d+v*std::clamp(-dot(v,d)/dot(v,v),0.,h-start);
            return dot(at,at)<=1.+1.e-11;
        }
    };
public:
    class Patch {
        friend class DeckAir;
        std::vector<const Shape*> nearby;
    public:
        bool free(D3 p,D3 n,double height)const{
            for(auto s:nearby)if(s->meets(p,n,height))return false;
            return true;
        }
    };
private:
    struct Row {Bounds area;Patch* out;};
    struct Node {Bounds area;unsigned begin=0,end=0,right=0;};
    std::vector<Row> plots;
    std::vector<Node> tree;
    std::deque<Shape> solids;
    unsigned split(unsigned begin,unsigned end){
        const unsigned k=unsigned(tree.size());
        Bounds b=plots[begin].area;
        for(unsigned j=begin+1;j<end;++j)b.merge(plots[j].area);
        tree.push_back({b,begin,end,0});
        if(end-begin>8){
            const auto span=b.high-b.low;
            const int d=span.x>std::max(span.z,span.y)?0:span.z>span.y?2:1;
            const unsigned mid=(begin+end)/2;
            auto at=[&](const Row& row){
                const auto p=row.area.low+row.area.high;
                return d==0?p.x:d==1?p.y:p.z;
            };
            std::nth_element(plots.begin()+begin,plots.begin()+mid,plots.begin()+end,
                [&](const Row& a,const Row& b){return at(a)<at(b);});
            split(begin,mid);const unsigned right=split(mid,end);
            tree[k].right=right;
        }
        return k;
    }
    void assign(unsigned i,const Shape& piece,const Shape*& retained){
        const auto& node=tree[i];if(!node.area.overlaps(piece.bounds))return;
        if(node.right){assign(i+1,piece,retained);assign(node.right,piece,retained);return;}
        for(unsigned j=node.begin;j<node.end;++j)if(plots[j].area.overlaps(piece.bounds)){
            if(!retained){solids.push_back(piece);retained=&solids.back();}
            plots[j].out->nearby.push_back(retained);
        }
    }
public:
    static bool enabled(){
        static const bool used=[](){
            const char* s="1";return s&&s[0]=='1'&&s[1]=='\0';
        }();
        return used;
    }
    void add(Patch& patch,D3 o,D3 u,D3 v,double halfU,double halfV){
        if(!enabled())return;
        auto half=[&](double a,double b){return halfU*std::abs(a)+halfV*std::abs(b)+.211;};
        const D3 extent{half(u.x,v.x),half(u.y,v.y),half(u.z,v.z)};
        plots.push_back({{o-extent,o+extent+D3{0.,3.,0.}},&patch});
    }
    bool resolve(const char* craftPath){
        if(!enabled()||plots.empty())return true;
        std::ifstream input(craftPath);if(!input)return false;
        split(0,unsigned(plots.size()));
        for(std::string line;std::getline(input,line);){
            Shape piece{};
            if(!line.compare(0,4,"box "))piece.kind=box;
            else if(!line.compare(0,4,"rod "))piece.kind=rod;
            else if(!line.compare(0,4,"egg "))piece.kind=egg;
            else continue;
            if(!piece.read(line))return false;
            const Shape* saved=nullptr;
            assign(0,piece,saved);
        }
        std::vector<Row>().swap(plots);
        std::vector<Node>().swap(tree);
        return input.eof();
    }
};
} // namespace peri::civ
