#pragma once
// Cords and cloth of the bell city. The maker fills the lists while the place loads and closes them; afterwards they are only read, by any number of threads.
//   Line   nets, ropes, hoops: never a solid of the kit, so nobody is stopped by them; my-forms.hpp draws them by their size on screen
//   Cloth  one length of a tent wall between two hoops. Tension shapes it: inward between the hoops, inward again between two lashings, its lower hem drawn up in arcs. A solid hull stands behind it for walls and shadows.
#include "solid.hpp"
#include <algorithm>
#include <array>
#include <immintrin.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
namespace civ::glacia {
struct Line {P a,b;double r;double ice=0;};      // ice: share of its skin that is frozen over
struct Cloth {
    double x=0,z=0,e=1,y0=0,y1=1,a=1,b=1,lob=0,turn=0,dip=0,sag=0,hem=0,phase=0;int n=8,wool=0,dye=0;bool banded=false,warm=false,big=false;unsigned id=0,house=0;int cells=12;double foot=0;unsigned home=0;float soot=0;std::array<float,64> slack{};      // a, b: half widths at top and foot; n: gores; house: dice of the tier; cells: bays with their lamps round the tier, foot: its lowest floor
    double gore(double th)const{const double g=(th/(2*M_PI)+phase)*n;return g-std::floor(g);}
    double around(double th,double y,double* mid=nullptr)const{const double t=std::clamp((y-y0)/(y1-y0),0.,1.),s=std::sin(M_PI*gore(th)),bow=4*t*(1-t);if(mid)*mid=s;const int g=int(std::floor((th/(2*M_PI)+phase)*n));const double own=big?.35+.65*slack[size_t(((g%n)+n)%n)&63]:1.;return b+(a-b)*t-lob*(big?.5*(1+std::cos(3*th+turn))*(.45+.55*bow):.5*(1+std::cos(2*th+turn)))-dip*bow*(big?(1-s)+s*own:1.)-sag*s*own*(.35+.65*bow);}      // on a hall no two lengths hang equally slack
    double level(P p)const{const double X=p.x-x,Z=(p.z-z)/e;return std::hypot(X,Z)-around(std::atan2(Z,X),p.y);}
    P at(double th,double y)const{const double r=around(th,y);return {x+r*std::cos(th),y,z+r*e*std::sin(th)};}
};
struct Boxed {P lo,hi;double big;int item;};
// Search tree for bodies that are no solids of the kit: ropes, cloth, smoke, whatever is thin and many. Eight boxes are asked at once; every item has a box of its own.
// The boxes are kept in single precision and a little too large: the tree only says who is worth a look, the caller's own exact test decides. So the picture does not depend on it.
struct Tree3 {
    static constexpr int W=8;struct alignas(32) Node {float side[6][W],mid[3][W],round[W],big[W];int kid[W];};      // side: low x y z, high x y z; kid: a node, or ~item
    std::vector<Node> node;
    void build(std::vector<Boxed>& all){node.clear();if(!all.empty())make(all,0,int(all.size()));}
    int make(std::vector<Boxed>& all,int from,int to){
        const int me=int(node.size());node.emplace_back();std::array<std::pair<int,int>,W> part;int n=1;part[0]={from,to};
        while(n<W){int k=0;for(int i=1;i<n;++i)if(part[size_t(i)].second-part[size_t(i)].first>part[size_t(k)].second-part[size_t(k)].first)k=i;const auto [a,b]=part[size_t(k)];if(b-a<2)break;
            P lo{1e18,1e18,1e18},hi{-1e18,-1e18,-1e18};for(int i=a;i<b;++i){const Boxed& q=all[size_t(i)];const P c=(q.lo+q.hi)*.5;lo={std::min(lo.x,c.x),std::min(lo.y,c.y),std::min(lo.z,c.z)};hi={std::max(hi.x,c.x),std::max(hi.y,c.y),std::max(hi.z,c.z)};}
            const P s=hi-lo;const int axis=s.x>=s.y&&s.x>=s.z?0:s.y>=s.z?1:2,mid=(a+b)/2;const auto c=[axis](const Boxed& l){return axis==0?l.lo.x+l.hi.x:axis==1?l.lo.y+l.hi.y:l.lo.z+l.hi.z;};
            std::nth_element(all.begin()+a,all.begin()+mid,all.begin()+b,[&](const Boxed& p,const Boxed& q){return c(p)<c(q);});part[size_t(k)]={a,mid};part[size_t(n++)]={mid,b};}
        for(int i=0;i<W;++i){float side[6]={1e30f,1e30f,1e30f,-1e30f,-1e30f,-1e30f},m[3]={0,0,0},round=0,big=0;int kid=0;
            if(i<n){const auto [a,b]=part[size_t(i)];P lo{1e18,1e18,1e18},hi{-1e18,-1e18,-1e18};double most=0;for(int j=a;j<b;++j){const Boxed& q=all[size_t(j)];lo={std::min(lo.x,q.lo.x),std::min(lo.y,q.lo.y),std::min(lo.z,q.lo.z)};hi={std::max(hi.x,q.hi.x),std::max(hi.y,q.hi.y),std::max(hi.z,q.hi.z)};most=std::max(most,q.big);}
                const double l[3]={lo.x,lo.y,lo.z},h[3]={hi.x,hi.y,hi.z};for(int k=0;k<3;++k){const double pad=.002+1e-6*std::max(std::abs(l[k]),std::abs(h[k]));side[k]=float(l[k]-pad);side[k+3]=float(h[k]+pad);m[k]=float((l[k]+h[k])*.5);}
                round=float(((hi-lo)*.5).size()*1.000001+.004);big=float(most*1.000001);kid=b-a==1?~all[size_t(a)].item:make(all,a,b);}
            Node& q=node[size_t(me)];for(int k=0;k<6;++k)q.side[k][i]=side[k];for(int k=0;k<3;++k)q.mid[k][i]=m[k];q.round[i]=round;q.big[i]=big;q.kid[i]=kid;}
        return me;
    }
    // use(item) for every item whose box the ray meets between from and far (far may shrink meanwhile); true from it ends the search. least>0: a branch whose thickest body covers less than that share of a pixel is left out whole. spread: boxes widened by so many pixels.
    // Near=true: the nearest box first, so that a hit found early (far shrinks) spares everything behind it. The same nearest hit, only sooner.
    template<bool Near=false,class Use> void walk(P o,P d,double from,const double& far,double spread,double pixel,double least,Use use)const{
        if(node.empty())return;const double e[3]={o.x,o.y,o.z},v[3]={d.x,d.y,d.z};__m256 at[3],by[3];int near_[3];for(int k=0;k<3;++k){const double s=std::abs(v[k])<1e-14?1e-14:v[k];at[k]=_mm256_set1_ps(float(e[k]));by[k]=_mm256_set1_ps(float(1/s));near_[k]=s>0?k:k+3;}
        const __m256 less=_mm256_set1_ps(.99999f),more=_mm256_set1_ps(1.00001f),bit=_mm256_set1_ps(.002f),start=_mm256_set1_ps(float(from)*.99999f-.002f),thin=_mm256_set1_ps(float(least*pixel*.9999)),wide=_mm256_set1_ps(float(spread*pixel*1.0001));const bool dots=spread>0||least>0;
        struct Wait {float t;int kid;};Wait wait[256];int top=0;wait[top++]={-1e30f,0};
        while(top){const Wait w=wait[--top];if(double(w.t)>far)continue;if(w.kid<0){if(use(~w.kid))return;continue;}
            const Node& q=node[size_t(w.kid)];__m256 t0=start,t1=_mm256_set1_ps(float(std::min(far,1e30))),grow=_mm256_setzero_ps();unsigned in=255;
            if(dots){__m256 r=_mm256_setzero_ps();for(int k=0;k<3;++k){const __m256 x=_mm256_sub_ps(_mm256_load_ps(q.mid[k]),at[k]);r=_mm256_add_ps(r,_mm256_mul_ps(x,x));}r=_mm256_sqrt_ps(r);const __m256 half=_mm256_load_ps(q.round);
                in=~unsigned(_mm256_movemask_ps(_mm256_cmp_ps(_mm256_load_ps(q.big),_mm256_mul_ps(thin,_mm256_sub_ps(_mm256_mul_ps(r,less),half)),_CMP_LT_OQ)))&255u;if(!in)continue;grow=_mm256_mul_ps(wide,_mm256_add_ps(_mm256_mul_ps(r,more),half));}
            for(int k=0;k<3;++k){const bool up=near_[k]<3;const __m256 a=_mm256_load_ps(q.side[near_[k]]),b=_mm256_load_ps(q.side[up?k+3:k]);const __m256 x=_mm256_mul_ps(_mm256_sub_ps(up?_mm256_sub_ps(a,grow):_mm256_add_ps(a,grow),at[k]),by[k]),y=_mm256_mul_ps(_mm256_sub_ps(up?_mm256_add_ps(b,grow):_mm256_sub_ps(b,grow),at[k]),by[k]);t0=_mm256_max_ps(t0,x);t1=_mm256_min_ps(t1,y);}
            t0=_mm256_sub_ps(_mm256_mul_ps(t0,less),bit);t1=_mm256_add_ps(_mm256_mul_ps(t1,more),bit);in&=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(t0,t1,_CMP_LE_OQ)));if(!in)continue;
            alignas(32) float t[W];_mm256_store_ps(t,t0);const int first=top;for(;in;in&=in-1){const int i=__builtin_ctz(in);if(top>=256)break;Wait z{t[i],q.kid[i]};int p_=top++;if(Near)while(p_>first&&wait[p_-1].t<z.t){wait[p_]=wait[p_-1];--p_;}wait[p_]=z;}
        }
    }
};
// A rope that runs slantwise fills a huge box: it stands in the trees in short pieces, each with a tight box. from, to: its share of the rope; whoever looks for the place nearest to a ray finds it in exactly one piece.
struct Piece {int line;double from,to;};
struct Lines {
    std::vector<Line> line;std::vector<Piece> piece;std::vector<Cloth> cloth;std::vector<P> smoke;std::vector<double> smokes;Tree3 fine,body,shade,cloths;bool ready=false;
    void close(){
        std::vector<Boxed> f,b,s,c;for(size_t i=0;i<line.size();++i){const Line& q=line[i];const P m{q.r,q.r,q.r},u=q.b-q.a;std::array<double,3> e{std::abs(u.x),std::abs(u.y),std::abs(u.z)};std::sort(e.begin(),e.end());const int n=std::clamp(int(std::ceil(e[1]/2)),1,128);
            for(int k=0;k<n;++k){const P A=q.a+u*(double(k)/n),B=q.a+u*(double(k+1)/n);piece.push_back({int(i),double(k)/n,double(k+1)/n});const Boxed x{P{std::min(A.x,B.x),std::min(A.y,B.y),std::min(A.z,B.z)}-m,P{std::max(A.x,B.x),std::max(A.y,B.y),std::max(A.z,B.z)}+m,q.r,int(piece.size())-1};f.push_back(x);if(q.r>=.03)b.push_back(x);if(q.r>.15)s.push_back(x);}}
        for(size_t i=0;i<cloth.size();++i){const Cloth& q=cloth[i];const double r=std::max(q.a,q.b)+.05;c.push_back({{q.x-r,q.y0,q.z-r*q.e},{q.x+r,q.y1,q.z+r*q.e},r,int(i)});}
        fine.build(f);body.build(b);shade.build(s);cloths.build(c);ready=true;
    }
};
inline std::shared_ptr<Lines> linesOf(const std::string& key){static std::mutex one;static std::map<std::string,std::shared_ptr<Lines>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[key];if(!q)q=std::make_shared<Lines>();return q;}
}
