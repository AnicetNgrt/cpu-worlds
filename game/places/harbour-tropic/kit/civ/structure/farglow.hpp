#pragma once
// A town at night from afar: lamps and lit windows finer than a pixel, without one extra ray. PERI_CIV_FARGLOW=1; 0 or unset: nothing changes.
// Every node of every part keeps once, at start: the faces it shows, its share of window glass, and the discs of the lamps in it (square metres). A ray that hits anything takes
// the light of the group round the hit that is about two pixels large. The sum over the picture stays the same at every distance: many dark walls each give the little that one lamp in between would have given.
// Light that lamps throw on walls and ground nearby is taken from a group of 30 m, because that is how far it goes.
// Built after civ/far/farmean.hpp by adf1e8b8b01d8d058 (areas by six directions, clamped to the side of the box).
#include "civ/structure/steps.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <atomic>
#include <thread>
namespace civ::farglow {
inline constexpr int Kinds=6;      // what a lamp gives, as square metres of its own disc: seen itself from level, 45 degrees up, straight above; then what the walls and ground near it send there
struct Mean {float top=0,size=0,disc[Kinds]={0,0,0,0,0,0};uint8_t area[6]={0,0,0,0,0,0},glass=0;int up=-1,big=-1;float red=1,blue=1;};      // area: square metres facing -x +x -y +y -z +z, in 255ths of top; glass: share of the walls; disc: sums over its lamps, each weighed by what rays see of it; size: metres. All in the part's own units
struct Seen {double glass=0,disc=0,thrown=0,panes=0,discRed=0,discBlue=0,thrownRed=0,thrownBlue=0;void times(double k){for(double* q:{&disc,&thrown,&discRed,&discBlue,&thrownRed,&thrownBlue})*q*=k;}};                                              // shares of what the group shows: glass, lamp discs; thrown: lamp discs over the faces of the 30 m group; panes: square metres of glass in the group
struct Tree {
    // Groups over 30 m: what rays from outside meet there, as the mean of the 30 m groups round every hit. Walls behind walls and undersides no eye sees are no part of it. Three directions as in Mean; disc, its red, its blue, thrown, its red, its blue, glass.
    // Heights: 7, 45 and 80 degrees. Between them numbers go by ratio: kept and mixed as logarithms, and raised once at the end.
    static double lg(double x){return std::log2(std::max(x,1e-10));}
    static double raise(double x){x=std::clamp(x,-60.,60.);const double i=std::floor(x),f=x-i;const uint64_t b=uint64_t(int64_t(i)+1023)<<52;double s;std::memcpy(&s,&b,8);return s*(1+f*(.69314718+f*(.24022651+f*(.05550411+f*(.00961813+f*(.00133336+f*.00015404))))));}
    static double levelOf(const P& d){const double a=std::asin(std::clamp(-d.y,0.,1.))*57.29577951;return a<45?std::clamp((a-6.875)/38.125,0.,1.):1+std::min(1.,(a-45)/35.21);}
    static double mix3(double a,double b,double c,double h){return h<1?a+(b-a)*h:b+(c-b)*(h-1);}
    struct Big {uint16_t q[3][4]={};      // from the three heights: disc, thrown, glass for each square metre seen; then the square metres seen for each one of its face. As logarithms, 1/1600 of a doubling
        static uint16_t code(double x){return uint16_t(std::lround(std::clamp((lg(x)+34)*1600,0.,65535.)));}double log(int b,int c)const{return q[b][c]*(1/1600.)-34;}double at(double h,int c)const{return raise(mix3(log(0,c),log(1,c),log(2,c),h));}};std::vector<Big> big;struct Balance {double warm[2]={1,1};      // red and blue of the thrown light over those of the lamps alone: the stone it falls on
        double k[3][3]={{1,1,1},{1,1,1},{1,1,1}};bool on=false;double fine[4][3][3]={{{1,1,1},{1,1,1},{1,1,1}},{{1,1,1},{1,1,1},{1,1,1}},{{1,1,1},{1,1,1},{1,1,1}},{{1,1,1},{1,1,1},{1,1,1}}};      // k: against the 30 m group, for the large groups only; fine: against what `cover` says at 1, 4, 16 and 64 m a pixel
        double at(double f,int b,int c)const{if(c==0&&f<1){const double q=f,s=q*q*(3-2*q);return line[1][b][0]*s;}      // lamp heads: up to 2 m a pixel the ball finds the head itself and needs no factor; the start sends too few rays past them to measure one
            const int i=f<1?0:f<2?1:2;const double u=f-i;return line[i][b][c]*(1-u)+line[i+1][b][c]*u;}      // as a logarithm
        float line[4][3][3]={};void lines(){for(int w=0;w<4;++w)for(int b=0;b<3;++b)for(int c=0;c<3;++c)line[w][b][c]=float(lg(std::max(.004,fine[w][b][c])));}};double townFine[4][3][3]={},townWarm[2]={1,1};std::vector<Balance> balance;std::vector<char> upper;      // balance, by repeated part and direction: disc, thrown, glass; what is really seen of all its copies in the finished town over what the small groups say. upper: parts that hold the town itself, not a repeated piece of it
   static constexpr double Fine=30;
    const Forest* f=nullptr;std::vector<std::vector<Mean>> node;std::vector<std::vector<int>> leaf;double all[Kinds]={0,0,0,0,0,0};      // leaf: for every place in `order` the group it lies in; the groups stay when the tree they were made from is freed
    struct Sum {double a[6]={0,0,0,0,0,0},glass=0,disc[Kinds]={0,0,0,0,0,0},red=0,blue=0;double all()const{double s=0;for(double q:disc)s+=q;return s;}double walls()const{return a[0]+a[1]+a[4]+a[5];}
        void face(P n,double area){const double c[3]={n.x,n.y,n.z};for(int k=0;k<3;++k)a[2*k+(c[k]>0)]+=area*std::abs(c[k]);}
        void take(const Sum& o){for(int i=0;i<6;++i)a[i]+=o.a[i];glass+=o.glass;for(int i=0;i<Kinds;++i)disc[i]+=o.disc[i];red+=o.red;blue+=o.blue;}};
    static Sum of(const Mean& m){Sum s;for(int i=0;i<6;++i)s.a[i]=double(m.top)*m.area[i]/255;s.glass=s.walls()*m.glass/255;for(int i=0;i<Kinds;++i)s.disc[i]=m.disc[i];const double a=s.all();s.red=m.red*a;s.blue=m.blue*a;return s;}
    // The boxes of the groups, in 65535ths of their part, and their children: kept here because the forest's own tree may be freed.
    struct Cell {uint16_t lo[3],hi[3];int a,b;};std::vector<std::vector<Cell>> cell;struct Frame {float lo[3],step[3];};std::vector<Frame> frame;
    void keep(size_t i,const Part& p){auto& c=cell[i];c.resize(p.two.size());if(c.empty())return;Frame& e=frame[i];for(int k=0;k<3;++k){e.lo[k]=p.two[0].lo[k];e.step[k]=std::max(1e-9f,(p.two[0].hi[k]-p.two[0].lo[k])/65535);}
        for(size_t j=0;j<c.size();++j){const auto& q=p.two[j];for(int k=0;k<3;++k){c[j].lo[k]=uint16_t(std::clamp(std::floor((q.lo[k]-e.lo[k])/e.step[k]),0.f,65535.f));c[j].hi[k]=uint16_t(std::clamp(std::ceil((q.hi[k]-e.lo[k])/e.step[k]),0.f,65535.f));}c[j].a=q.a;c[j].b=q.b;}}
    // glass(solid): is it a window; lamp(part,number,to): fills the six kinds for a lamp, leaves them for everything else
    template<class G,class L> void build(const Forest& forest,int root,G glass,L lamp){
        f=&forest;node.resize(forest.part.size());leaf.resize(forest.part.size());cell.resize(forest.part.size());frame.resize(forest.part.size());
        for(size_t i=0;i<forest.part.size();++i){const Part& p=forest.part[i];auto& to=node[i];to.assign(p.two.size(),Mean{});keep(i,p);leaf[i].assign(p.order.size(),0);std::vector<Sum> sum(p.two.size());      // a part only uses parts made before it
            for(size_t j=0;j<p.two.size();++j)if(p.two[j].b>=0){to[size_t(p.two[j].a)].up=int(j);to[size_t(p.two[j].b)].up=int(j);}
            for(size_t j=p.two.size();j-->0;){const auto& q=p.two[j];Sum& s=sum[j];      // children stand behind their parent
                if(q.b>=0){s.take(sum[size_t(q.a)]);s.take(sum[size_t(q.b)]);}
                else for(int e=q.a;e<q.a-q.b;++e){const int k=p.order[size_t(e)];leaf[i][size_t(e)]=int(j);Sum o;
                    if(k>=0){const Solid& b=p.solid[size_t(k)];const double full=b.kind==Box?1:.785;const P h=b.h;o.face(b.u,4*full*h.y*h.z);o.face(b.u*-1.,4*full*h.y*h.z);o.face(b.v,4*full*h.x*h.z);o.face(b.v*-1.,4*full*h.x*h.z);o.face(b.w,4*full*h.x*h.y);o.face(b.w*-1.,4*full*h.x*h.y);if(glass(b))o.glass=o.walls();double rb[2]={1,1};lamp(int(i),k,o.disc,rb);const double a=o.all();o.red=rb[0]*a;o.blue=rb[1]*a;}
                    else {const Copy& c=p.copy[size_t(-1-k)];if(node[size_t(c.part)].empty())continue;const Sum u=of(node[size_t(c.part)][0]);o.face(c.u*-1.,u.a[0]*c.sy*c.sz);o.face(c.u,u.a[1]*c.sy*c.sz);o.face(c.v*-1.,u.a[2]*c.sx*c.sz);o.face(c.v,u.a[3]*c.sx*c.sz);o.face(c.w*-1.,u.a[4]*c.sx*c.sy);o.face(c.w,u.a[5]*c.sx*c.sy);o.glass=u.walls()>0?o.walls()*u.glass/u.walls():0;const double l=std::pow(c.sx*c.sy*c.sz,2/3.);for(int i_=0;i_<Kinds;++i_)o.disc[i_]=u.disc[i_]*l;o.red=u.red*l;o.blue=u.blue*l;}
                    s.take(o);}
                // What stands behind something else is not seen: no side shows more than the side of the box.
                const double x=std::max(0.f,q.hi[0]-q.lo[0]),y=std::max(0.f,q.hi[1]-q.lo[1]),z=std::max(0.f,q.hi[2]-q.lo[2]),side[3]={y*z,x*z,x*y},g=s.walls()>0?std::clamp(s.glass/s.walls(),0.,1.):0;double before=0,after=0;for(int k=0;k<6;++k){before+=s.a[k];s.a[k]=std::min(s.a[k],side[k/2]);after+=s.a[k];}(void)before;(void)after;s.glass=g*s.walls();
                Mean& m=to[j];m.top=float(*std::max_element(s.a,s.a+6));if(m.top>0)for(int k=0;k<6;++k)m.area[k]=uint8_t(std::lround(255*s.a[k]/m.top));m.glass=uint8_t(std::lround(255*g));for(int k=0;k<Kinds;++k)m.disc[k]=float(s.disc[k]);if(const double a=s.all();a>0){m.red=float(s.red/a);m.blue=float(s.blue/a);}double e[3]={x,y,z};std::sort(e,e+3);m.size=float(std::sqrt(e[1]*e[2]));}}
        if(!node[size_t(root)].empty())for(int k=0;k<Kinds;++k)all[k]=node[size_t(root)][0].disc[k];
    }
    size_t bytes()const{size_t n=0;for(const auto& q:node)n+=q.capacity()*sizeof(Mean);for(const auto& q:leaf)n+=q.capacity()*4;for(const auto& q:cell)n+=q.capacity()*sizeof(Cell);return n+big.capacity()*sizeof(Big);}
    // The group of about `want` metres round the hit, seen along d (from the eye); softly between two sizes, so that nothing jumps with distance.
    int piece(const Path& path)const{for(int i=path.n-1;i>=0;--i)if(!upper[size_t(path.s[i].part)])return path.s[i].part;return -1;}      // the repeated part a hit lies in: the outermost that is not the town itself
    Seen group(const Path& path,P d,double want)const{
        const int last=path.n-1;double scale[Path::most];P way[Path::most];scale[last]=1;way[last]=d;
        for(int i=last;i>0;--i){const Copy& c=*path.s[i].copy;scale[i-1]=scale[i]*c.sx;way[i-1]={way[i].dot(c.u),way[i].dot(c.v),way[i].dot(c.w)};}
        const double high=std::asin(std::clamp(-d.y,0.,1.))/.7853981634;const auto towards=[&](const float* q){return high<1?q[0]+(q[1]-q[0])*high:q[1]+(q[2]-q[1])*(high-1);};      // d in the town's axes; from below as from level
        const Balance* even=nullptr;if(!hold&&!balance.empty())if(const int q=piece(path);q>=0)even=&balance[size_t(q)];
        const auto show=[&](int i,int j){Seen r;const Mean& m=node[size_t(path.s[i].part)][size_t(j)];const double c[3]={way[i].x,way[i].y,way[i].z};double sum=0,wall=0;for(int k=0;k<3;++k){const double w=double(m.top)/255*m.area[2*k+(c[k]<0)]*std::abs(c[k]);sum+=w;if(k!=1)wall+=w;}if(!(sum>0))return r;
            if(m.big>=0&&!hold){const Big& g=big[size_t(m.big)];const double level=levelOf(d);const auto at_=[&](int q){return g.at(level,q);};r.disc=at_(0);r.thrown=at_(1);r.glass=at_(2);r.discRed=r.disc*m.red;r.discBlue=r.disc*m.blue;r.thrownRed=r.thrown*m.red;r.thrownBlue=r.thrown*m.blue;r.panes=double(m.top)/255*(m.area[0]+m.area[1]+m.area[4]+m.area[5])*m.glass/255*scale[i]*scale[i];return r;}
            r.glass=m.glass/255.*wall/sum;r.disc=towards(m.disc)/sum;r.thrown=towards(m.disc+3)/sum;r.discRed=r.disc*m.red;r.discBlue=r.disc*m.blue;r.thrownRed=r.thrown*m.red;r.thrownBlue=r.thrown*m.blue;r.panes=double(m.top)/255*(m.area[0]+m.area[1]+m.area[4]+m.area[5])*m.glass/255*scale[i]*scale[i];if(even){const auto k_=[&](int q){return high<1?even->k[0][q]+(even->k[1][q]-even->k[0][q])*high:even->k[1][q]+(even->k[2][q]-even->k[1][q])*(high-1);};const double a=k_(0),b=k_(1);r.disc*=a;r.discRed*=a;r.discBlue*=a;r.thrown*=b;r.thrownRed*=b;r.thrownBlue*=b;r.glass=std::min(1.,r.glass*k_(2));}return r;};
        const auto start=[&](int e){return leaf[size_t(path.s[e].part)][size_t(path.s[e].place)];};int i=0,j=start(0);const auto size_=[&](int i_,int j_){return double(node[size_t(path.s[i_].part)][size_t(j_)].size)*scale[i_];};
        // Each group stands for the sizes from its own up to that of the next one round it. The answer is the mean over sizes from want/2 to want*2, evenly by factor: a group no larger than the one inside it gets no share, so nothing can jump.
        const double lo=std::log(want*.5),hi=std::log(want*2);double at_=-1e9,size=size_(0,j);Seen r;
        for(bool top=false;!top&&at_<hi;){int ni=i,nj=j;const int up=node[size_t(path.s[i].part)][size_t(j)].up;if(up>=0)nj=up;else if(i<last){ni=i+1;nj=start(ni);}else top=true;
            const double next=top?1e9:std::log(std::max(1e-6,size=std::max(size,size_(ni,nj)))),part=std::min(hi,next)-std::max(lo,at_);
            if(part>0){const Seen s=show(i,j);const double k=part/(hi-lo);r.glass+=s.glass*k;r.disc+=s.disc*k;r.thrown+=s.thrown*k;r.panes+=s.panes*k;r.discRed+=s.discRed*k;r.discBlue+=s.discBlue*k;r.thrownRed+=s.thrownRed*k;r.thrownBlue+=s.thrownBlue*k;}
            at_=next;i=ni;j=nj;}
        return r;
    }
    // Every leaf of the town's tree is asked from outside, in three heights and from many sides; a ray counts only if it meets that very leaf, with the area it stands for: so every visible square metre counts once.
    // Sums are whole numbers: the same on every machine, whatever thread comes first.
    struct Aim {int part,leaf,above;P at,u,v,w;bool lit;const Copy* piece;};struct Above {int part,leaf,above;const Copy* in;};      // above: the copy that holds this part of the town, if the town itself is stored in pieces; piece: the one repeated part in this leaf
    struct Real {double thrown[3]={0,0,0};double glass=0,lamp=0;P at,n;Path path;alignas(16) unsigned char more[512];};      // more: the caller's own record of the hit
    // shoot(from, way, path, real): what stands there; light(real): the lamplight it gets; glim(piece, place and axes round it, way, number): one lamp of the piece, drawn by lot: its disc times their number if it is seen from there, else 0
    template<class Shoot,class Light,class Glim,class Random> long long measure(int root,int bright,int dim,int sparks,int threads,const Shoot& shoot,const Light& light,const Glim& glim,const Random& random){
        upper.assign(node.size(),0);for(size_t i=0;i<node.size();++i)upper[i]=int(i)==root||f->part[i].copy.size()>10000;
        std::vector<Aim> aim;std::vector<Above> over;struct Open {int part,above;P at,u,v,w;};std::vector<Open> open{{root,-1,{0,0,0},{1,0,0},{0,1,0},{0,0,1}}};
        const auto lamps=[&](const Mean& m){double s=m.glass;for(float q:m.disc)s+=q;return s>0;};
        std::vector<Open> stood;while(!open.empty()){const Open o=open.back();open.pop_back();stood.push_back(o);const Part& p=f->part[size_t(o.part)];for(size_t j=0;j<p.two.size();++j){const auto& q=p.two[j];if(q.b>=0)continue;const Copy* piece=nullptr;
            if(q.b==-1){const int k=p.order[size_t(q.a)];if(k<0){piece=&p.copy[size_t(-1-k)];if(upper[size_t(piece->part)]){const Copy& c=*piece;const auto turn=[&](P e){return o.u*e.x+o.v*e.y+o.w*e.z;};over.push_back({o.part,int(j),o.above,&c});open.push_back({c.part,int(over.size())-1,o.at+turn(c.at),turn(c.u)*c.sx,turn(c.v)*c.sy,turn(c.w)*c.sz});continue;}}}
            aim.push_back({o.part,int(j),o.above,o.at,o.u,o.v,o.w,lamps(node[size_t(o.part)][j]),piece});}}
        int count=0;for(size_t i=0;i<node.size();++i)if(upper[i])for(Mean& m:node[i])if(m.size>Fine&&lamps(m))m.big=count++;
        // First the hits, each with what the 30 m group round it says. Then, per repeated part, how true that is: the lamplight worked out at every third leaf, the lamp bodies asked at every second. Single spots differ too much (a pool of light, a dark corner) to correct a region by its own few hits.
        struct Hit {int aim;int part;float weight,disc,thrown,glass;};std::vector<std::vector<Hit>> hits(static_cast<size_t>(threads));constexpr int Kept=13;constexpr double Whole=1048576;      // sums: 0 disc, 1 thrown, 2 glass as said; 3 hits; 4 thrown as said where the truth is known, 5 the truth; 6 glass hit; 7 lamp discs really seen; 8 area
        std::vector<std::atomic<long long>> sum(node.size()*3*Kept);for(auto& q:sum)q.store(0,std::memory_order_relaxed);constexpr int Told=15;std::vector<std::atomic<long long>> told(node.size()*3*Told);for(auto& q:told)q.store(0,std::memory_order_relaxed);      // one lit leaf in nine: what `cover` says at 1, 4, 16 m (3 each), hits, thrown and glass in truth
        std::atomic<long long> bodies[3]={};std::atomic<size_t> next{0};std::atomic<long long> rays{0};
        const auto work=[&](int me){auto& mine_=hits[size_t(me)];for(size_t from;(from=next.fetch_add(256))<aim.size();){long long mine=0;for(size_t a=from;a<std::min(aim.size(),from+256);++a){const Aim& o=aim[a];const auto& q=f->part[size_t(o.part)].two[size_t(o.leaf)];const P mid{(q.lo[0]+q.hi[0])*.5,(q.lo[1]+q.hi[1])*.5,(q.lo[2]+q.hi[2])*.5},half{(q.hi[0]-q.lo[0])*.5,(q.hi[1]-q.lo[1])*.5,(q.hi[2]-q.lo[2])*.5};const int many=o.lit?bright:dim;const bool truth=o.lit&&a%3==0;
                const P x=o.u*half.x,y=o.v*half.y,z=o.w*half.z,centre=o.at+o.u*mid.x+o.v*mid.y+o.w*mid.z;
                for(int band=0;band<3;++band){const double up=band==0?.12:band==1?.7853981634:1.4;const auto way_=[&](double turn){return P{std::cos(up)*std::cos(6.283185307*turn),std::sin(up),std::cos(up)*std::sin(6.283185307*turn)};};const int id=int(a*3+size_t(band));
                    if(o.lit&&o.piece&&a%2==0){double seen=0;for(int r=0;r<sparks;++r)seen+=glim(*o.piece,o.at,o.u,o.v,o.w,way_(random(id,1000+r)),id*8+r);mine+=2*sparks;if(seen>0)sum[size_t(o.piece->part)*3*Kept+size_t(band)*Kept+7].fetch_add((long long)std::llround(2*seen/sparks*Whole),std::memory_order_relaxed);}
                    for(int r=0;r<many;++r){const P e=way_(random(id,r*3));
                        // a face of the box that looks at the eye, by its share of the outline: then every ray stands for the same area
                        const P n[3]={y.cross(z)*4,z.cross(x)*4,x.cross(y)*4};double part_[3],all=0;for(int k=0;k<3;++k)all+=part_[k]=std::abs(n[k].dot(e));if(!(all>0))continue;double pick=random(id,r*3+1)*all;int k=0;while(k<2&&pick>part_[k])pick-=part_[k++];
                        const double s=2*random(id,r*3+2)-1,t=2*std::fmod(random(id,r*3+1)*977.13+.37*r,1.)-1,side=n[k].dot(e)*(k==0?n[0].dot(x):k==1?n[1].dot(y):n[2].dot(z))>0?1:-1;const P to=centre+(k==0?x*side+y*s+z*t:k==1?y*side+z*s+x*t:z*side+x*s+y*t);
                        Path path;Real real;++mine;if(!shoot(to+e*4000,e*-1.,path,real)||path.n<1)continue;int i=0;while(i<path.n&&!upper[size_t(path.s[i].part)])++i;if(i==path.n)continue;bool here=path.s[i].part==o.part&&leaf[size_t(o.part)][size_t(path.s[i].place)]==o.leaf;for(int b=o.above;here&&b>=0;b=over[size_t(b)].above){++i;here=i<path.n&&path.s[i].copy==over[size_t(b)].in;}if(!here||i!=path.n-1)continue;
                        const double weight=std::min(1e6,all/many);const int part=o.lit?piece(path):-1;const Seen g=o.lit?group(path,e*-1.,Fine):Seen{};mine_.push_back({int(a),part<0?-1-band:part*3+band,float(weight),float(g.disc),float(g.thrown),float(g.glass)});if(part<0)continue;
                        const auto put=[&](int c,double v){if(v>0)sum[size_t(part)*3*Kept+size_t(band)*Kept+size_t(c)].fetch_add((long long)std::llround(v*Whole),std::memory_order_relaxed);};put(0,g.disc*weight);put(1,g.thrown*weight);put(2,g.glass*weight);put(3,1);put(6,real.glass*weight);put(8,real.lamp*weight);if(real.lamp>0)bodies[band].fetch_add(1);
                        if(truth){light(real);put(4,g.thrown*weight);put(5,(.2126*real.thrown[0]+.7152*real.thrown[1]+.0722*real.thrown[2])*weight);if(real.thrown[1]>0&&g.thrown>0){put(9,real.thrown[0]*weight);put(10,real.thrown[2]*weight);const double same=(.2126*real.thrown[0]+.7152*real.thrown[1]+.0722*real.thrown[2])/g.thrown;put(11,g.thrownRed*same*weight);put(12,g.thrownBlue*same*weight);}
                            if(a%9==0){const auto tell=[&](int c,double v){if(v>0)told[(size_t(part)*3+size_t(band))*Told+size_t(c)].fetch_add((long long)std::llround(v*Whole),std::memory_order_relaxed);};for(int w=0;w<4;++w){const Seen s=cover(path,real.at,e*-1.,w==0?1.:w==1?4.:w==2?16.:64.,1.,[](unsigned,int){return 1.;},[](unsigned,double){return 1.;});tell(w*3,s.disc*weight);tell(w*3+1,s.thrown*weight);tell(w*3+2,s.glass*weight);}
                                tell(12,1);tell(13,(.2126*real.thrown[0]+.7152*real.thrown[1]+.0722*real.thrown[2])*weight);tell(14,real.glass*weight);}}}}}
            rays+=mine;}};
        const auto crew=[&](const auto& go){std::vector<std::thread> team;for(int i=0;i<threads;++i)team.emplace_back(go,i);for(auto& t:team)t.join();};hold=true;crew(work);hold=false;      // while measuring, `group` must not read what is not there yet
        const auto of_=[&](size_t part,int b,int c){return double(sum[part*3*Kept+size_t(b)*Kept+size_t(c)].load())/Whole;};for(int b=0;b<3;++b){double lot=0,hit=0,said=0;for(size_t i=0;i<node.size();++i){lot+=of_(i,b,7);hit+=of_(i,b,8);said+=of_(i,b,0);}proof[b][0]=lot;proof[b][1]=hit;proof[b][2]=said;proof[b][3]=double(bodies[b].load());}double town[3][3];for(int b=0;b<3;++b){double s[6]={0,0,0,0,0,0};for(size_t i=0;i<node.size();++i){s[0]+=of_(i,b,7);s[1]+=of_(i,b,0);s[2]+=of_(i,b,5);s[3]+=of_(i,b,4);s[4]+=of_(i,b,6);s[5]+=of_(i,b,2);}for(int c=0;c<3;++c)town[b][c]=s[2*c+1]>0?s[2*c]/s[2*c+1]:1;}
        balance.assign(node.size(),Balance{});for(size_t i=0;i<node.size();++i)for(int b=0;b<3;++b)if(const double n=of_(i,b,3);n>0){const double is[3]={of_(i,b,7),of_(i,b,5),of_(i,b,6)},says[3]={of_(i,b,0),of_(i,b,4),of_(i,b,2)};for(int c=0;c<3;++c){const double few=says[c]*200/n;balance[i].k[b][c]=says[c]>0?std::min(6.,(is[c]+town[b][c]*few)/(says[c]+few)):town[b][c];}}
        const auto told_=[&](size_t i,int b,int c){return double(told[(i*3+size_t(b))*Told+size_t(c)].load())/Whole;};      // the lamp discs in truth come from all leaves, so what is said by one in nine counts nine times
        for(int b=0;b<3;++b){double is[3]={0,0,0},says[4][3]={};for(size_t i=0;i<node.size();++i){is[0]+=of_(i,b,7);is[1]+=told_(i,b,13);is[2]+=told_(i,b,14);for(int w=0;w<4;++w)for(int c=0;c<3;++c)says[w][c]+=told_(i,b,w*3+c)*(c?1:9);}for(int w=0;w<4;++w)for(int c=0;c<3;++c)townFine[w][b][c]=says[w][c]>0?is[c]/says[w][c]:1;}
        for(size_t i=0;i<node.size();++i)for(int b=0;b<3;++b){const double n=told_(i,b,12),is[3]={of_(i,b,7),told_(i,b,13),told_(i,b,14)};for(int w=0;w<4;++w)for(int c=0;c<3;++c){const double says=told_(i,b,w*3+c)*(c?1:9),few=n>0?says*60/n:0;balance[i].fine[w][b][c]=says>0?std::min(6.,(is[c]+townFine[w][b][c]*few)/(says+few)):townFine[w][b][c];}}
        {double s[4]={0,0,0,0};for(size_t i=0;i<node.size();++i)for(int b=0;b<3;++b)for(int c=0;c<4;++c)s[c]+=of_(i,b,9+c);for(int c=0;c<2;++c)townWarm[c]=s[2+c]>0?std::clamp(s[c]/s[2+c],.1,4.):1;
         for(size_t i=0;i<node.size();++i)for(int c=0;c<2;++c){double is=0,says=0,n=0;for(int b=0;b<3;++b){is+=of_(i,b,9+c);says+=of_(i,b,11+c);n+=of_(i,b,3)/3;}const double few=n>0?says*60/n:0;balance[i].warm[c]=says>0?std::clamp((is+townWarm[c]*few)/(says+few),.1,4.):townWarm[c];}}      // at the same brightness: what a ray sees over what the group says
        for(Balance& q:balance)q.lines();
        // Now the large groups: the corrected word of every hit in them
        std::vector<std::atomic<long long>> all(size_t(count)*12);for(auto& q:all)q.store(0,std::memory_order_relaxed);
        crew([&](int me){for(const Hit& h:hits[size_t(me)]){const Aim& o=aim[size_t(h.aim)];const int band=h.part<0?-1-h.part:h.part%3;long long whole[4]={0,0,0,(long long)std::llround(double(h.weight)*64)};if(h.part>=0){const Balance& k=balance[size_t(h.part/3)];whole[0]=(long long)std::llround(double(h.disc)*k.k[band][0]*h.weight*Whole);whole[1]=(long long)std::llround(double(h.thrown)*k.k[band][1]*h.weight*Whole);whole[2]=(long long)std::llround(double(h.glass)*k.k[band][2]*h.weight*Whole);}
            for(int part=o.part,j=o.leaf,b=o.above;;){for(;j>=0;j=node[size_t(part)][size_t(j)].up)if(const int g=node[size_t(part)][size_t(j)].big;g>=0)for(int c=0;c<4;++c)if(whole[c])all[size_t(g)*12+size_t(band)*4+size_t(c)].fetch_add(whole[c],std::memory_order_relaxed);if(b<0)break;part=over[size_t(b)].part;j=over[size_t(b)].leaf;b=over[size_t(b)].above;}}});
        // the face each large group shows, over all the places where it stands and eight directions round about
        std::vector<double> face(size_t(count)*3,0.);for(const Open& o:stood)for(const Mean& m:node[size_t(o.part)])if(m.big>=0)for(int b=0;b<3;++b){const double up=b==0?.12:b==1?.7853981634:1.4;double s=0;for(int j=0;j<8;++j){const P e{std::cos(up)*std::cos(.7853981634*(j+.5)),std::sin(up),std::cos(up)*std::sin(.7853981634*(j+.5))};const P* ax[3]={&o.u,&o.v,&o.w};for(int k=0;k<3;++k){const double c=e.dot(*ax[k])*ax[k]->size();s+=double(m.top)/255*m.area[2*k+(c>0)]*std::abs(c)/8;}}face[size_t(m.big)*3+size_t(b)]+=s;}
        big.assign(size_t(count),Big{});const auto at_=[&](int g,int b,int c){return double(all[size_t(g)*12+size_t(b)*4+size_t(c)].load())/(c==3?64:Whole);};
        for(size_t i=0;i<node.size();++i)if(upper[i])for(Mean& m:node[i])if(m.big>=0){double n[3];for(int b=0;b<3;++b)n[b]=at_(m.big,b,3);if(!(n[0]+n[1]+n[2]>0)){m.big=-1;continue;}for(int b=0;b<3;++b){const int u=n[b]>0?b:n[1]>0?1:n[0]>0?0:2;for(int c=0;c<3;++c)big[size_t(m.big)].q[b][c]=Big::code(at_(m.big,u,c)/n[u]);const double whole=face[size_t(m.big)*3+size_t(b)];big[size_t(m.big)].q[b][3]=Big::code(whole>0?std::clamp(n[b]/whole,.02,2.):1);}}
        for(int b=0;b<3;++b){for(const auto& list:hits)for(const Hit& h:list)if((h.part<0?-1-h.part:h.part%3)==b)total[b][0]+=h.weight;for(size_t i=0;i<node.size();++i){total[b][1]+=of_(i,b,7);total[b][2]+=of_(i,b,1)*balance[i].k[b][1];total[b][3]+=of_(i,b,6);}for(int c=0;c<3;++c)total[b][4+c]=town[b][c];}
        return rays.load();
    }
    // The measured figures as a file, so that a start need not send the rays again. The check covers every group, the kinds of lamps and the rays asked for: another town, or another version of the measurement, does not fit and is measured.
    static constexpr unsigned Version=8;
    uint64_t check(int raysAsked,double burning)const{uint64_t h=1469598103934665603ull;const auto add=[&](const void* p,size_t n){const auto* q=static_cast<const unsigned char*>(p);for(size_t i=0;i<n;++i){h^=q[i];h*=1099511628211ull;}};
        const uint64_t head[3]={Version,uint64_t(raysAsked),node.size()};add(head,sizeof head);add(&burning,sizeof burning);
        for(size_t i=0;i<node.size();++i){const uint64_t n[2]={node[i].size(),leaf[i].size()};add(n,sizeof n);for(const Mean& m:node[i]){add(&m.top,4);add(&m.size,4);add(m.disc,sizeof m.disc);add(m.area,sizeof m.area);add(&m.glass,1);add(&m.up,4);add(&m.red,4);add(&m.blue,4);}}return h;}
    bool save(const char* to,uint64_t key)const{const std::string part=std::string(to)+".part";std::FILE* o=std::fopen(part.c_str(),"wb");if(!o)return false;bool ok=true;const auto put=[&](const void* p,size_t n){ok=ok&&std::fwrite(p,1,n,o)==n;};
        std::vector<int32_t> at;for(const auto& q:node)for(const Mean& m:q)at.push_back(m.big);const uint64_t head[5]={0x31574f4c47495250ull,key,at.size(),big.size(),balance.size()};put(head,sizeof head);
        for(size_t i=0;i<at.size();){size_t j=i;while(j<at.size()&&at[j]<0)++j;const uint32_t skip=uint32_t(j-i);if(j<at.size()){put(&skip,4);put(&at[j],4);}else{const uint32_t end=~0u;put(&end,4);}i=j+1;if(j<at.size()&&i==at.size()){const uint32_t end=~0u;put(&end,4);}}
        if(!big.empty())put(big.data(),big.size()*sizeof(Big));put(townWarm,sizeof townWarm);for(const Balance& b:balance){put(b.warm,sizeof b.warm);put(b.k,sizeof b.k);put(b.fine,sizeof b.fine);}put(townFine,sizeof townFine);put(total,sizeof total);ok=std::fclose(o)==0&&ok;return ok&&std::rename(part.c_str(),to)==0;}
    bool load(const char* from,uint64_t key,int root){std::FILE* o=std::fopen(from,"rb");if(!o)return false;bool ok=true;const auto get=[&](void* p,size_t n){ok=ok&&std::fread(p,1,n,o)==n;};
        size_t groups=0;for(const auto& q:node)groups+=q.size();uint64_t head[5]={};get(head,sizeof head);if(!ok||head[0]!=0x31574f4c47495250ull||head[1]!=key||head[2]!=groups||head[3]>groups||head[4]!=node.size()){std::fclose(o);return false;}
        std::vector<int32_t> at(groups,-1);for(size_t i=0;ok&&i<groups;){uint32_t skip=0;get(&skip,4);if(skip==~0u)break;i+=skip;int32_t g=-1;get(&g,4);if(!ok||i>=groups||g<0||uint64_t(g)>=head[3]){ok=false;break;}at[i++]=g;if(i==groups){get(&skip,4);ok=ok&&skip==~0u;}}
        std::vector<Big> large(head[3]);if(!large.empty())get(large.data(),large.size()*sizeof(Big));double warm_[2];get(warm_,sizeof warm_);std::vector<Balance> even(node.size());for(Balance& b:even){get(b.warm,sizeof b.warm);get(b.k,sizeof b.k);get(b.fine,sizeof b.fine);}double town[4][3][3],whole[3][7];get(town,sizeof town);get(whole,sizeof whole);ok=ok&&std::fgetc(o)==EOF;std::fclose(o);if(!ok)return false;
        size_t i=0;for(auto& q:node)for(Mean& m:q)m.big=at[i++];big=std::move(large);balance=std::move(even);for(Balance& q:balance)q.lines();std::memcpy(townFine,town,sizeof town);std::memcpy(townWarm,warm_,sizeof warm_);std::memcpy(total,whole,sizeof whole);upper.assign(node.size(),0);for(size_t k=0;k<node.size();++k)upper[k]=int(k)==root||f->part[k].copy.size()>10000;return true;}
    bool hold=false;double proof[3][4]={};double total[3][7]={};      // the whole town from 7, 45 and 80 degrees: area, lamp discs, thrown light, glass, in square metres (light as disc); then the correction of disc, thrown, glass over the whole town
    // What a pixel covers: every group that a ball of 1.5 pixels round the hit touches, by its area and by how near it lies. A group enters and leaves softly at the rim, so nothing jumps from pixel to pixel or in flight.
    // share(copy): how many lamps of a repeated piece burn; lively(key,panes): how many of its windows are lit against the mean
    struct Walk {P d;double r,f=2,level=0,high=0;Seen sum,large;double all=0,wide=0;};      // large, wide: from groups over 30 m, whose shares were measured by rays
    template<class Share,class Lively> void spread(Walk& k,int part,int from,P at_,P way,double scale,unsigned key,double on,const Balance* even,const Share& share,const Lively& lively)const{
        const Part& p=f->part[size_t(part)];const auto& cells=cell[size_t(part)];const auto& means=node[size_t(part)];const Frame& e=frame[size_t(part)];const double r=k.r/scale,c[3]={at_.x,at_.y,at_.z},w[3]={way.x,way.y,way.z},high=k.high;
        const auto between=[&](double a,double b,double z){return high<1?a+(b-a)*high:b+(z-b)*(high-1);};int st[96];int n=0;st[n++]=from;
        const auto give=[&](const Mean& m,const Sum* less,double near,int j){double sum=0,wall=0;for(int q=0;q<3;++q){const int s=2*q+(w[q]<0);const double a=std::max(0.,double(m.top)/255*m.area[s]-(less?less->a[s]:0.))*std::abs(w[q]);sum+=a;if(q!=1)wall+=a;}
            double u=scale*scale*near*(less&&sum>M_PI*r*r?M_PI*r*r/sum:1);const bool large=m.big>=0&&!hold&&!less;if(large){const Big& g=big[size_t(m.big)];u*=g.at(k.level,3);}(large?k.wide:k.all)+=sum*u;double disc,thrown,glass;
            if(large){const Big& g=big[size_t(m.big)];disc=g.at(k.level,0)*sum;thrown=g.at(k.level,1)*sum;glass=g.at(k.level,2)*sum;}
            else{const auto of_=[&](int q){return std::max(0.,m.disc[q]-(less?less->disc[q]:0.));};disc=between(of_(0),of_(1),of_(2));thrown=between(of_(3),of_(4),of_(5));glass=wall*m.glass/255;
                if(even&&!hold){const auto fix=[&](int c){return raise(mix3(even->at(k.f,0,c),even->at(k.f,1,c),even->at(k.f,2,c),k.level));};disc*=fix(0);thrown*=fix(1);glass=std::min(wall,glass*fix(2));}}
            const double panes=double(m.top)/255*(m.area[0]+m.area[1]+m.area[4]+m.area[5])*m.glass/255*scale*scale;if(glass>0)glass*=lively(key*31u+unsigned(j),panes);
            disc*=u*on;thrown*=u*on;Seen& s=large?k.large:k.sum;s.disc+=disc;s.discRed+=disc*m.red;s.discBlue+=disc*m.blue;s.thrown+=thrown;const double* warm=even?even->warm:townWarm;s.thrownRed+=thrown*m.red*warm[0];s.thrownBlue+=thrown*m.blue*warm[1];s.glass+=glass*u;s.panes+=panes*near;};
        while(n){const int j=st[--n];const Cell& q=cells[size_t(j)];double away=0,middle=0;for(int i=0;i<3;++i){const double a=e.lo[i]+q.lo[i]*double(e.step[i]),b=e.lo[i]+q.hi[i]*double(e.step[i]),o=std::max({a-c[i],0.,c[i]-b}),m=(a+b)*.5-c[i];away+=o*o;middle+=m*m;}
            if(!(away<r*r))continue;const Mean& m=means[size_t(j)];
            if(!(m.size>r*.5)){const double z=1-middle/(r*r);if(z>0)give(m,nullptr,z*z,j);continue;}
            if(q.b>=0){if(n<94){st[n++]=q.a;st[n++]=q.b;}continue;}
            struct Taken {const void* who=nullptr;int part=-1,cell=-1;Sum less;};static thread_local std::vector<Taken> taken(2048);Taken& kept_=taken[(size_t(unsigned(part))*0x9e3779b1u^size_t(j)*0x85ebca6bu)>>7&2047];Sum less;const bool made_=kept_.who==this&&kept_.part==part&&kept_.cell==j;
            if(made_)less=kept_.less;else{for(int i=q.a;i<q.a-q.b;++i){const int o=p.order[size_t(i)];if(o>=0)continue;const Copy& x=p.copy[size_t(-1-o)];const auto& in=node[size_t(x.part)];if(in.empty())continue;const Sum v=of(in[0]);
                less.face(x.u*-1.,v.a[0]*x.sy*x.sz);less.face(x.u,v.a[1]*x.sy*x.sz);less.face(x.v*-1.,v.a[2]*x.sx*x.sz);less.face(x.v,v.a[3]*x.sx*x.sz);less.face(x.w*-1.,v.a[4]*x.sx*x.sy);less.face(x.w,v.a[5]*x.sx*x.sy);const double l=std::pow(x.sx*x.sy*x.sz,2/3.);for(int y=0;y<Kinds;++y)less.disc[y]+=v.disc[y]*l;}kept_.who=this;kept_.part=part;kept_.cell=j;kept_.less=less;}
            for(int i=q.a;i<q.a-q.b;++i){const int o=p.order[size_t(i)];if(o>=0)continue;const Copy& x=p.copy[size_t(-1-o)];if(node[size_t(x.part)].empty())continue;
                const P o_=at_-x.at;const unsigned key_=key*31u+unsigned(i);const bool enters=upper[size_t(part)]&&!upper[size_t(x.part)];
                spread(k,x.part,0,{o_.dot(x.u)/x.sx,o_.dot(x.v)/x.sy,o_.dot(x.w)/x.sz},{way.dot(x.u),way.dot(x.v),way.dot(x.w)},scale*x.sx,key_,enters?share(key_,int(x.part)):on,enters?(balance.empty()?nullptr:&balance[size_t(x.part)]):even,share,lively);}
            const double z=1-away/(r*r);give(m,&less,z*z,j);}
    }
    template<class Share,class Lively> Seen cover(const Path& path,P hit,P d,double width,double mean,const Share& share,const Lively& lively)const{
        const int last=path.n-1;double scale[Path::most],on[Path::most];P way[Path::most],at_[Path::most];unsigned key[Path::most];const Balance* even[Path::most];scale[last]=1;way[last]=d;at_[last]=hit;key[last]=0;on[last]=mean;even[last]=nullptr;
        for(int i=last;i>0;--i){const Copy& c=*path.s[i].copy;const P o=at_[i]-c.at;scale[i-1]=scale[i]*c.sx;way[i-1]={way[i].dot(c.u),way[i].dot(c.v),way[i].dot(c.w)};at_[i-1]={o.dot(c.u)/c.sx,o.dot(c.v)/c.sy,o.dot(c.w)/c.sz};key[i-1]=key[i]*31u+unsigned(path.s[i].place);
            const int a=path.s[i].part,b=path.s[i-1].part;const bool enters=upper[size_t(a)]&&!upper[size_t(b)];on[i-1]=enters?share(key[i-1],b):on[i];even[i-1]=enters?(balance.empty()?nullptr:&balance[size_t(b)]):even[i];}
        Walk k;k.d=d;k.level=levelOf(d);k.high=std::asin(std::clamp(-d.y,0.,1.))/.7853981634;k.r=1.5*width;k.f=std::clamp(std::log(std::max(width,1e-3))/1.3862943611,0.,3.);int i=0,j=leaf[size_t(path.s[0].part)][size_t(path.s[0].place)];
        for(;;){const size_t q=size_t(path.s[i].part);const Cell& c=cell[q][size_t(j)];const Frame& e=frame[q];const double r=k.r/scale[i],x[3]={at_[i].x,at_[i].y,at_[i].z};bool holds=true;for(int a=0;a<3;++a)holds&=x[a]-r>=e.lo[a]+c.lo[a]*double(e.step[a])&&x[a]+r<=e.lo[a]+c.hi[a]*double(e.step[a]);
            if(holds)break;const int up=node[q][size_t(j)].up;if(up>=0)j=up;else if(i<last){++i;j=leaf[size_t(path.s[i].part)][size_t(path.s[i].place)];}else break;}
        spread(k,path.s[i].part,j,at_[i],way[i],scale[i],key[i],on[i],even[i],share,lively);const double whole=k.all+k.wide;if(!(whole>0))return {};
        // Walls behind walls: what the small groups show together is never more than the cross-section of the ball, weighed like them. Its mean over the ball is pi r2/3. The measured groups need no such limit.
        const double a=k.all>0?k.all/whole/std::min(k.all,M_PI*k.r*k.r/3):0,b=1/whole;Seen s=k.sum,l=k.large;s.times(a);l.times(b);s.glass=std::min(1.,s.glass*a+l.glass*b);s.panes+=l.panes;
        for(double Seen::*q:{&Seen::disc,&Seen::thrown,&Seen::discRed,&Seen::discBlue,&Seen::thrownRed,&Seen::thrownBlue})s.*q+=l.*q;return s;}
    static constexpr double Pixels=1;
    template<class Share,class Lively> Seen at(const Path& path,P hit,P d,double width,double mean,double on,const Share& share,const Lively& lively,bool thrown_=true)const{
        // PERI_CIV_GLOWEVEN=1: no ball wider than the widest one the start has measured against rays (64 m a pixel, `fine`). Wider ones take in groups nobody measured and lose light: the ocean city stood 1.4 times too dark at 1 km a pixel.
        static const bool even=[]{const char* q=std::getenv("PERI_CIV_GLOWEVEN");return q&&*q=='1';}();if(even)width=std::min(width,64./Pixels);
        Seen r=cover(path,hit,d,std::max(.5,Pixels*width),mean,share,lively);if(thrown_&&Pixels*width<16){const Seen w=cover(path,hit,d,16,mean,share,lively);(void)on;r.thrown=w.thrown;r.thrownRed=w.thrownRed;r.thrownBlue=w.thrownBlue;}return r;}
};
}
