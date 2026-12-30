#pragma once
#include <immintrin.h>
#include <map>
#include <cstring>
#include <chrono>
#include <array>
#include <atomic>
#include <exception>
#include <mutex>
#include <thread>
// Shapes and surfaces of the space elevator, behind civ-cable.hpp. Compiled once, with civ-city.cpp.
// Everything is made by make(Record, seed): the trunk is a function of height, nothing is placed by hand. One kind of body does nearly all:
// a frustum with level circular sections (exactly round), leaning, tapering, hollow if wished, or the same lying along a spoke.
// NEVER FADES: a body thinner than a pixel covers its width's share of it; patterns finer than a pixel are averaged over it.
#include <mutex>
#include "civ-cable.hpp"
#include "civ/sea/trunk.hpp"
#include "civ/sea/foot.hpp"
#include "civ-cable-ride.hpp"
#include "civ-cable-ring.hpp"
#include "civ-cable-stop.hpp"
#include "civ-cable-car.hpp"                                          // before the names below: several are also names of the kit
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <type_traits>
#include <memory>
#include <vector>
namespace cable {
inline namespace v1 {
inline double len_(double x,double z){return std::sqrt(x*x+z*z);}      // the library's hypot guards against overflow and costs several times as much; lengths here stay below 1e8
inline double len_(double x,double y,double z){return std::sqrt(x*x+y*y+z*z);}

struct P3 {
    double x,y,z;
    P3 operator+(P3 b)const{return {x+b.x,y+b.y,z+b.z};}
    P3 operator-(P3 b)const{return {x-b.x,y-b.y,z-b.z};}
    P3 operator*(double k)const{return {x*k,y*k,z*k};}
    double dot(P3 b)const{return x*b.x+y*b.y+z*b.z;}
    double size()const{return std::sqrt(dot(*this));}
    P3 unit()const{return *this*(1/std::max(1e-30,size()));}
};
constexpr double sea=10007790.,pi=3.141592653589793;
// One planet's elevator. Other planets and ages give other numbers.
struct Record {
    civ::trunk::Shape shape;                                             // width and strands: shared with the terminal and the moon
    double wheel=45e3,wheel2=27e3;
};
struct Dice {
    unsigned s;
    double operator()(){s+=0x9e3779b9u;unsigned v=s;v=(v^v>>16)*0x7feb352du;v=(v^v>>15)*0x846ca68bu;return (v^v>>16)*0x1p-32;}
    double in(double a,double b){return a+(b-a)*(*this)();}
    int of(int n){return std::min(n-1,int((*this)()*n));}
};
inline double chance(unsigned a,unsigned b,unsigned c=0){Dice d{a*73856093u^b*19349663u^c*83492791u};return d();}
enum Style:int {Core,Sheath,Dark,Track,House,Tower,Spoke,Land,Hull,Hub,Wagon,Wheeled,Thread,Tube,Blocks,Worked};      // Wheeled: a wheel's far form; near by its real parts take over (civ-cable-ring.hpp)

// lies: along the direction (c, s) in the level plane; y0..y1 are then metres from the axis, at height lift. chain: one piece of a long strand, no ends of its own.
// THE PLAN OF AN OPEN DECK: which 72 m block stands where (civ-cable-deck.hpp makes the blocks). One grid on the deck's plane, turned by the deck's own angle; a block stands only where all of it fits between the wall behind and the parapet and nothing else stands.
struct DeckPlan {double y=0,rin=0,rout=0,hole=0;bool ring=false;int sort=0;double cx=0,cz=0,hu=0,hv=0;      // hu > 0: a rectangle round cx, cz; sort 0 town, 1 garden, 2 old, 3 yard
    double c=1,s=0;int n=0;unsigned seed=0;std::vector<unsigned char> cell;std::vector<float> line[2];      // 0 empty, else 1 + block * 4 + quarter turns
    static constexpr double size=72;
    void to(double x,double z,double& u,double& v)const{u=x*c+z*s;v=-x*s+z*c;}
    void pos(double x,double z,double& u,double& v)const{to(x-cx,z-cz,u,v);}
    int at(int i,int j)const{return i<0||j<0||i>=n||j>=n?0:cell[size_t(j*n+i)];}
    // The strips of the grid, each way: blocks of 72 m, and after every four to nine of them an avenue of 24 to 40 m. line: where strip i begins.
    void lay(){if(hu>0){int most=0,many[2];for(int e:{0,1}){many[e]=std::max(0,int(2*(e?hv:hu)/size));most=std::max(most,many[e]);}for(int e:{0,1}){auto& l=line[e];l.clear();for(int k=0;k<=most;++k)l.push_back(float(-many[e]*size/2+k*size));}n=most;return;}
        for(int e:{0,1}){std::vector<float>& l=line[e];l.clear();double u=-rout-size*chance_(e);int left=2+int(chance_(e+10)*7),k=0;l.push_back(float(u));while(u<rout+size){if(left--){u+=size;}else{u+=24+16*chance_(e+20+2*k++);left=4+int(chance_(e+400+2*k)*5.99);}l.push_back(float(u));}}n=int(std::min(line[0].size(),line[1].size()))-1;}
    double chance_(int k)const;
    int index(int e,double u)const{const auto& l=line[e];return int(std::upper_bound(l.begin(),l.end(),float(u))-l.begin())-1;}
    double middle(int e,int i)const{return .5*(double(line[e][size_t(i)])+line[e][size_t(i+1)]);}bool broad(int e,int i)const{return line[e][size_t(i+1)]-line[e][size_t(i)]<size-1;}};
inline std::vector<DeckPlan>& deckPlans(){static std::vector<DeckPlan> p;return p;}
// THE DECKS OVERHEAD. Under a large plate it is dark at noon, so its lamps burn by day. Plates by height; x: the share of the sky they hide from a place, or whether they stand before a sun, with a soft edge.
struct Overhead {std::vector<std::array<double,2>> plate;std::vector<std::array<double,4>> shaft;      // height, outer radius; the same with the radius of the opening round the trunk
    static const Overhead& get(){static const Overhead q=[]{Overhead o;for(const auto& p:deckPlans()){if(p.hu>0)continue;o.plate.push_back({p.y,p.rout});o.shaft.push_back({p.y,p.rout,p.hole,p.ring?1.:0.});}std::sort(o.plate.begin(),o.plate.end());std::sort(o.shaft.begin(),o.shaft.end());return o;}();return q;}
    template<class F> void above(double y,F&& f)const{auto at=std::lower_bound(plate.begin(),plate.end(),std::array<double,2>{y+40,0});for(int n=0;at!=plate.end()&&n<40;++at,++n){const auto& q=shaft[size_t(at-plate.begin())];if(!f((*at)[0]-y,(*at)[1],q[3]>0?q[2]:0.))break;}}
    static double disc(double rad,double r,double up){const double x=(rad-r)/up;return .5+.5*x/std::sqrt(1+x*x);}      // a wide ring hides what its disc hides, less what its opening leaves free
    double sky(double y,double r)const{double hid=0;above(y,[&](double up,double out,double free_){if(up>6e4)return false;hid=std::max(hid,disc(out,r,up)-(free_>0?disc(free_,r,up):0.));return true;});return 1-std::min(1.,hid);}
    // The sunlit planet, seen past the rim of the plate below. gap: how high over that plate, s: how far its rim is away. For a face that looks down: the share of the planet's whole light; for one that looks to the side: the share of the lower half that is free.
    static double dip(double y){constexpr double R=10007790.;const double q=R/(R+std::max(0.,y));return std::sqrt(std::max(0.,1-q*q));}
    static double down(double gap,double s,double y){const double c=std::sqrt(1-dip(y)*dip(y));return std::clamp((c-s/std::max(1e-6,std::hypot(s,gap)))/(2*c),0.,1.);}
    static double aside(double gap,double s,double y){if(s<=0)return 1;const double d=dip(y);return std::clamp((gap/std::hypot(s,gap)-d)/(1-d),0.,1.);}
    // In the shaft between the trunk and the floors the planet shines up from below. A wall g over a plate sees it through an opening of width w as a level strip: 1 - g / sqrt(g g + w w) of the light it has beside the plate, so it fades with height and never ends at a line. The narrowest view of all plates below counts.
    double up(double y,double r,double wide)const{double free_=1;int n=0;for(auto at=std::upper_bound(shaft.begin(),shaft.end(),std::array<double,4>{y,1e30,0,0});at!=shaft.begin()&&n<40&&free_>.002;++n){--at;const double g=std::max(0.,y-(*at)[0]);if(g>6e4)break;if((*at)[1]<=r||((*at)[3]>0&&r<(*at)[2]))continue;if(r>(*at)[2]+3)free_=std::min(free_,aside(g,(*at)[1]-r,y));else{const double w=std::max(1.,(*at)[2]-std::min(r,wide));free_=std::min(free_,1-g/std::sqrt(g*g+w*w));}}return free_;}
    struct Place {double sky=1,hid=0,side=1,over=0,below=1;};      // free sky; share hidden by the plate above; the planet from the side; how much of the planet's light reaches that plate's underside; and how much a face here gets that looks down
    double hole(const std::array<double,2>& p)const{const auto at=std::lower_bound(shaft.begin(),shaft.end(),std::array<double,4>{p[0],p[1],-1,0});return at!=shaft.end()&&(*at)[0]==p[0]?(*at)[2]:0;}
    const std::array<double,2>* floor(double y,double r)const{for(auto at=std::upper_bound(plate.begin(),plate.end(),std::array<double,2>{y,1e30});at!=plate.begin();){--at;if((*at)[1]>r&&!(shaft[size_t(at-plate.begin())][3]>0&&r<shaft[size_t(at-plate.begin())][2]))return &*at;}return nullptr;}
    Place place(double y,double r,double foot=5,double wide=0)const{Place q;double high=0,out_=0;above(y,[&](double up,double out,double free_){if(up>6e4)return false;const double k=disc(out,r,up)-(free_>0?disc(free_,r,up):0.);if(k>q.hid){q.hid=k;high=up;out_=out;}return true;});q.sky=1-std::min(1.,q.hid);
        const auto* own=floor(y+foot,r);if(own){const double gap=std::max(0.,y-(*own)[0]);q.side=aside(gap,(*own)[1]-r,y);q.below=down(gap,(*own)[1]-r,y);if(foot>0&&wide>0&&r<hole(*own)+3){q.side=up(y,r,wide);q.below=q.side;}}if(q.hid>0)for(double a:{0.,1.}){const double at=std::min(out_,r+a*high);q.over+=.5*(own?down(high+y-(*own)[0],(*own)[1]-at,y+high):1);}return q;}
    double sun(double x,double y,double z,double ux,double uy,double uz)const{if(uy<.01)return 1;double free_=1;above(y,[&](double up,double out,double hole_){const double t=up/uy;if(t>3e5)return false;const double q=std::hypot(x+ux*t,z+uz*t),soft=60+.01*t;free_=std::min(free_,std::max(std::clamp((q-out)/soft+.5,0.,1.),hole_>0?std::clamp((hole_-q)/soft+.5,0.,1.):0.));return free_>.01;});return free_;}
};
struct Body {double y0,y1,x0,z0,x1,z1,r0,r1,b0,b1;int style;unsigned seed;bool chain;double c=1,s=0;bool lies=false;double lift=0;int cords=0;unsigned open=0;double lo=0,hi=1,box=0;int plan=0,mood=0,work=0,hungAt=-1;};      // plan: 1 + the town plan on this deck; box: a house with flat faces; r0: half its diagonal, box: the angle of that diagonal, c, s: how it stands
          // cords: single cables round the outside of a strand; as many at every height, so they taper with it
struct Made {std::vector<Body> body;Record rec;};
inline WheelRecord greatWheel(const Record& r){WheelRecord q;q.R=r.wheel;q.mid=r.shape.ring-9e3;return q;}
// The ring town is large (some 17 s of work). It is built by warm() before a worker joins and never later, so that all
// workers of one picture draw the same; without warm() the ring stays its plain bodies. PERI_CIV_CABLE_TOWN=0: never. PERI_CIV_CABLE_WAIT=1 (picture tool only): build it at the first picture.
inline std::atomic<const Wheel*>& wheelSlot(){static std::atomic<const Wheel*> p{nullptr};return p;}
inline void wheelMake(){static std::once_flag once;std::call_once(once,[]{try{auto q=std::make_unique<Wheel>();q->make(greatWheel(Record{}),11);wheelSlot().store(q.release(),std::memory_order_release);}catch(const std::exception& e){std::fprintf(stderr,"PERI_CIV_CABLE ring town not built: %s\n",e.what());}});}
// From any distance: how much of the ring is drawn is decided by the size of a pixel in layers(), never by metres, or a telescope would find an empty place where the parts have gone and the plain hull has already faded.
inline const Wheel* wheelBuilt(){
    static const bool town=[]{const char* e=std::getenv("PERI_CIV_CABLE_TOWN");return !(e&&*e=='0');}(),wait=[]{const char* e=std::getenv("PERI_CIV_CABLE_WAIT");return e&&*e=='1';}();if(!town)return nullptr;
    if(const Wheel* w=wheelSlot().load(std::memory_order_acquire))return w;if(wait){wheelMake();return wheelSlot().load(std::memory_order_acquire);}
    return nullptr;
}
inline const Wheel& great(){const Wheel* w=wheelSlot().load(std::memory_order_acquire);if(!w){wheelMake();w=wheelSlot().load(std::memory_order_acquire);}return *w;}      // only where View::town says it is there
inline double radius(const Record& r,double h){return civ::trunk::width(std::max(0.,h),r.shape);}
// Heights where the bundle is given exactly; between them it runs straight. Dense where it bends.
inline std::vector<double> stations(const Record& r){
    std::vector<double> h{-6200};const auto& s=r.shape;                     // STAND-IN below 16 km until the terminal is in the same picture
    for(double y=0;y<s.top-s.knot;){h.push_back(y);y+=std::min({400+.09*y,400+.09*(s.top-s.knot-y),2500+.12*std::abs(y-s.ring)});}
    h.push_back(s.top-s.knot);h.push_back(s.top-9e3);return h;
}
// Districts of some 500 m, no two alike: each has a main use, mixed with a few others; the middle of a house district gets its square or its public building.
inline double DeckPlan::chance_(int k)const{return chance(seed,unsigned(k)+7000u);}
inline void fillDecks(Made& m){
    static constexpr int blocks[7][5]={{0,1,2,3,4},{5,6,5,6,5},{7,7,7,7,7},{8,8,8,8,8},{9,10,9,10,9},{11,12,11,12,11},{13,13,13,13,13}};
    std::vector<int> order(m.body.size());for(size_t i=0;i<order.size();++i)order[i]=int(i);std::sort(order.begin(),order.end(),[&](int a,int b){return m.body[size_t(a)].y0<m.body[size_t(b)].y0;});double tallest=0;for(const Body& b:m.body)if(!b.chain&&!b.lies)tallest=std::max(tallest,b.y1-b.y0);
    size_t put=0;double bytes=0;auto& all=deckPlans();const double C=DeckPlan::size;
    for(size_t k=0;k<all.size();++k){DeckPlan& p=all[k];p.lay();p.cell.assign(size_t(p.n)*size_t(p.n),0);bytes+=double(p.cell.size());
        const bool wide_=p.rout>5000;const double D7=wide_?15:7;const double lo=(p.rin+0.)*(p.rin+0.),hi=p.rout*p.rout;
        for(int j=0;j<p.n;++j)for(int i=0;i<p.n;++i){const double u=std::abs(p.middle(0,i)),v=std::abs(p.middle(1,j)),fu=u+C/2,fv=v+C/2,nu=std::max(0.,u-C/2),nv=std::max(0.,v-C/2);if(p.hu>0?(fu>p.hu+.5||fv>p.hv+.5):(fu*fu+fv*fv>hi||nu*nu+nv*nv<lo))continue;if(p.sort==2&&chance(p.seed,unsigned(i)+977u,unsigned(j)+11u)<.42)continue;
            if(const bool a_=p.broad(0,i),b_=p.broad(1,j);a_||b_){if(p.sort==1){p.cell[size_t(j*p.n+i)]=(unsigned char)(1+23*4+(b_?0:1));continue;}const bool rail=wide_&&!(a_&&b_)&&chance(p.seed,unsigned(a_?i:j)+(a_?5000u:9000u),3u)<.3;p.cell[size_t(j*p.n+i)]=(unsigned char)(1+(a_&&b_?16:rail?17:14+int(chance(p.seed,unsigned(i)+977u,unsigned(j)+5u)*1.999))*4+(b_?0:1));continue;}
            // The district is the nearest of points strewn one to a square of seven blocks.
            const int gi=int(std::floor(i/D7)),gj=int(std::floor(j/D7));double best=1e30;unsigned who=0;for(int b=-1;b<=1;++b)for(int a=-1;a<=1;++a){const unsigned h=p.seed+unsigned(gi+a+64)*733u+unsigned(gj+b+64)*4099u;const double x=(gi+a+chance(h,1))*D7-i,z=(gj+b+chance(h,2))*D7-j,l=x*x+z*z;if(l<best){best=l;who=h;}}
            const double q=chance(who,3),one=chance(p.seed,unsigned(i)+977u,unsigned(j)+3u),two=chance(p.seed,unsigned(i)+977u,unsigned(j)+5u),three=chance(p.seed,unsigned(i)+977u,unsigned(j)+7u);int use=wide_?(q<.30?0:q<.46?1:q<.60?3:q<.82?4:5):q<.46?0:q<.57?1:q<.64?3:q<.80?4:5;      // the great plates at the ring carry its works: stores, glasshouses, landing fields, in larger pieces
            if(use==0)use=best<.6?(chance(who,4)<.5?2:6):one<.07?1:one<.12?2:one<.18?5:0;else if(use==3)use=one<.55?3:4;else if(use==1)use=one<.8?1:0;else if(use==4)use=one<.75?4:one<.88?5:3;else use=one<.70?5:one<.85?4:0;
            if(p.sort==1){const int kind=q<.30?18:q<.48?19:q<.68?20:q<.84?22:24;p.cell[size_t(j*p.n+i)]=(unsigned char)(1+(best<.6?21:one<.75?kind:18+int(two*4.999)+(two>.6?1:0))*4+int(three*3.999));continue;}if(p.sort==2)use=one<.35?0:one<.7?5:4;if(p.sort==3)use=one<.62?4:one<.85?5:3;
            const int block=blocks[use][use==0&&two<.6?int(chance(who,5)*4.999):int(two*4.999)];p.cell[size_t(j*p.n+i)]=(unsigned char)(1+block*4+int(three*3.999));}
        // What already stands on this deck keeps its ground.
        auto at=std::lower_bound(order.begin(),order.end(),p.y-tallest,[&](int a,double y){return m.body[size_t(a)].y0<y;});
        for(;at!=order.end();++at){const Body& b=m.body[size_t(*at)];if(b.y0>p.y+60)break;if(b.y1<p.y+.6||b.chain||b.lies||b.b0>0||b.style==Blocks)continue;if(p.hu>0&&b.box>0&&b.r0>190)continue;double u,v;p.pos(b.x0,b.z0,u,v);const double R=std::max(b.r0,b.r1)+4;if(R>p.rout||(p.hu>0&&std::hypot(u,v)>p.rout+R))continue;const int i0=p.index(0,u-R),i1=p.index(0,u+R),j0=p.index(1,v-R),j1=p.index(1,v+R);
            for(int j=std::max(0,j0);j<=std::min(p.n-1,j1);++j)for(int i=std::max(0,i0);i<=std::min(p.n-1,i1);++i){const double x=std::max(0.,std::abs(p.middle(0,i)-u)-C/2),z=std::max(0.,std::abs(p.middle(1,j)-v)-C/2);if(x*x+z*z<R*R)p.cell[size_t(j*p.n+i)]=0;}}
        size_t here=0;for(unsigned char c:p.cell)here+=c>0;put+=here;if(here){Body b{p.y,p.y+90,p.cx,p.cz,p.cx,p.cz,p.rout,p.rout,0,0,Blocks,p.seed,false};b.plan=int(k)+1;m.body.push_back(b);}}
    std::fprintf(stderr,"PERI_CIV_CABLE decks: %zu open decks, %zu town blocks, %.1f MB\n",all.size(),put,bytes/1e6);
}
inline bool clear_(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_CABLE_CLEAR");return e&&*e=='1';}();return on;}      // nothing stands in the cars' lanes
// THE HARBOURS (PERI_CIV_CABLE_HAVENS=1). On the thousands of kilometres of bare cable between the inhabited floors stand ports for ships: one to four in every long gap, 5 to 28 km wide. The gap decides how many and how large, dice decide the kind.
// Kinds: a ring with a town on it; two to four rings of unlike size over each other; a star of long arms with heads. All hang on cables from the bundle, carry piers, sheds, tanks and cranes; trams go round, loads go along the arms.
inline bool havens_(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_CABLE_HAVENS");return e&&*e=='1';}();return on;}
// Characters: what a harbour is and how it is lit. No two neighbours alike: every eight harbours have all eight, in a new order.
struct Haven {double y,R,wide,tall,from;int kind,arms;unsigned seed;std::array<double,9> arm{},reach{};};
enum Mood:int {Homes=0,Old,Building,Market,Garden,Cold,Yard,Town,Spiral,Star};
// Where a ship can lie: middle, direction from x to z, length of the pier, free width.
struct Berth {double x,y,z,heading,length,room;};inline std::vector<Berth>& berths(){static std::vector<Berth> q;return q;}inline std::vector<Haven>& havens(){static std::vector<Haven> q;return q;}
#include "civ-cable-hang.hpp"
inline Made make(const Record& r,unsigned seed){
    Made m;m.rec=r;Dice u{seed};const auto at=stations(r);
    // The oldest cable stands in the middle, three rings of later ones round it, rails outside, two to a car.
    int strands=0;const double knot=r.shape.top-r.shape.knot;
    const auto rope=[&](auto where,int style,bool toGround,double low=-1e9){
        const unsigned id=unsigned(7919*++strands+int(seed));
        for(size_t i=0;i+1<at.size();++i){if(at[i]>=knot-1&&!toGround)break;if(at[i+1]<=low)continue;const double from=std::max(at[i],low);const civ::trunk::Strand a=where(std::max(0.,from)),b=where(at[i+1]);m.body.push_back({from,at[i+1],a.x,a.z,b.x,b.z,a.r,b.r,0,0,style,id,true,1,0,false,0,style==Track?0:int(2*pi*civ::trunk::rope(5e6,r.shape)*(style==Core?civ::trunk::rings[0].thick:a.r/civ::trunk::rope(std::max(0.,at[i]),r.shape))/5+.5)});}
    };
    for(int q=0;q<4;++q)for(int k=0;k<civ::trunk::rings[q].n;++k){const int style=q==0?Core:u()<.22?Dark:Sheath;rope([&](double h){return civ::trunk::strand(q,k,h,r.shape);},style,q==0,q==3?civ::trunk::splitOuter:q==2?civ::trunk::splitMiddle:-1e9);}
    // The foot: clamp ring, and from the ends of the outer and middle strands 240 cables down to the ocean city's roots.
    {const double w=radius(r,civ::trunk::clampLow);m.body.push_back({civ::trunk::clampLow,civ::trunk::clampHigh,0,0,0,0,w+60,w+60,w*1.045+4,w*1.045+4,Hub,77,false});for(double y=civ::trunk::clampLow+25;y<civ::trunk::clampHigh;y+=75)m.body.push_back({y,y+16,0,0,0,0,w+74,w+74,w+50,w+50,Hub,unsigned(y),false});}
    {unsigned n=0;for(const auto& c:civ::trunk::footCable)m.body.push_back({c.y0,c.y1,c.x0,c.z0,c.x1,c.z1,c.r,c.r,0,0,Sheath,9000+n++,true,1,0,false,0,int(2*pi*c.r/5+.5)});}
    for(int l=0;l<civ::trunk::lanes;++l)for(int side:{0,1})for(int e:{-1,1})rope([&](double h){
        auto c=civ::trunk::car(l,side,h,r.shape);const double a=civ::trunk::laneAngle(l),in=civ::trunk::laneOut-14;c.x+=-in*std::cos(a)-e*17*std::sin(a);c.z+=-in*std::sin(a)+e*17*std::cos(a);c.r=3.5;return c;},Track,false,11960);                              // down to the platform; once the ocean city is in the same picture it carries them below 16 km
    // Inhabited rings: groups of floors of unlike reach and thickness, with towers hanging from them and standing on them, tied to the bundle by spokes.
    std::vector<std::array<double,2>> decks;      // every inhabited floor: from, to
    const auto group=[&](double h,double grow){
        const double w=radius(r,h);const int floors=2+u.of(4);double y=h;
        for(int j=0;j<floors;++j){
            const double size_=chance(unsigned(h),unsigned(j),77),tall=u.in(70,300)*grow*(size_<.28?.38:size_<.62?1.:size_<.85?1.6:h<150e3?1.9:2.5),far=u(),in=w+civ::trunk::laneOut+civ::trunk::laneClear+u.in(20,60),out=in+w*(.05+far*far*.9)+u.in(60,240)*grow;const unsigned id=unsigned(u()*1e9);
            const double p=u.in(.93,.99),q=u.in(.97,1.),t=u.in(.86,.97);(void)p;(void)q;(void)t;const unsigned halls=chance(id,71)<.75?(id|1u):0u;decks.push_back({y,y+tall});
            // TERRACES: the floor is no drum with one wall but three to six storey blocks of unlike reach, widest somewhere in the middle, so each has an open terrace in the sun and a dark soffit under the next one.
            struct Tier {double lo,hi,R;};std::vector<Tier> tier;{const int N=tall<110?2:tall<260?3:4+int(chance(id,801)*2.99);const int belly=int(chance(id,803)*N*.999);double at_=0,sum_=0;std::array<double,8> part_{};for(int e=0;e<N;++e)sum_+=part_[size_t(e)]=.55+chance(id,805,unsigned(e));
                for(int e=0;e<N;++e){const double back=e==belly?0:(out-in)*(.05+.17*chance(id,807,unsigned(e)))*std::abs(e-belly)+18*grow*std::abs(e-belly);const double hi_=e==N-1?tall:at_+tall*part_[size_t(e)]/sum_,R_=std::max(in+.38*(out-in),out-back);tier.push_back({y+at_,y+hi_,R_});at_=hi_;}}
            const size_t tierFirst=m.body.size();
            for(size_t e=0;e<tier.size();++e){const auto& q_=tier[e];const bool roomy=q_.hi-q_.lo>45;m.body.push_back({q_.lo,q_.hi,0,0,0,0,q_.R,q_.R*(.985+.015*chance(id,809,unsigned(e))),in,in,House,id+unsigned(e)*613u,false,1,0,false,0,0,roomy&&halls?((halls+unsigned(e)*97u)|1u):0u,.14,.90});
                // A parapet with a gallery runs round every terrace that people use.
                if(chance(id,811,unsigned(e))<.6){const double edge_=q_.R*(.985+.015*chance(id,809,unsigned(e)));m.body.push_back({q_.hi-1.5,q_.hi+5,0,0,0,0,edge_+3,edge_+3,edge_-4,edge_-4,House,id+unsigned(e)*613u+5u,false});}/* on the upper edge: the terrace narrows towards the top */}
            if(Wheel::decks_())for(size_t e=0;e<tier.size();++e){const double inner=e+1<tier.size()?std::max(in,tier[e+1].R):in,a_=inner+10,o_=tier[e].R*.985-12;if(o_-a_<90)continue;DeckPlan p;p.y=tier[e].hi;p.rin=a_;p.rout=o_;p.hole=in;p.seed=id+unsigned(e)*613u;const double w_=chance(p.seed,901)*1.5707963;p.c=std::cos(w_);p.s=std::sin(w_);deckPlans().push_back(std::move(p));
                for(size_t k=tierFirst;k<m.body.size();++k)if(m.body[k].b0>0&&m.body[k].seed==id+unsigned(e)*613u)m.body[k].plan=int(deckPlans().size());}
            const auto topAt=[&](double r){double z=y;for(const auto& q_:tier)if(q_.R>=r)z=std::max(z,q_.hi);return z;};const auto lowAt=[&](double r){double z=y+tall;for(const auto& q_:tier)if(q_.R>=r)z=std::min(z,q_.lo);return z;};const auto reach=[&](double h_){for(const auto& q_:tier)if(h_<=q_.hi)return q_.R;return tier.back().R;};
            // QUARTERS OF HIGH HOUSES on the deck and hanging under it. They stand in groups of four to nine on a common base, tallest near the middle, each stepped back once to three times with a terrace on every step, joined by bridges; between the groups the deck is free.
            const auto quarter=[&](double at_,double ang,bool down,double scale,unsigned own){double cx=at_*std::cos(ang),cz=at_*std::sin(ang),base_=down?lowAt(at_):topAt(at_);const double way=down?-1.:1.;
                const auto box=[&](double x,double z,double y0,double y1,double wide,double deep,double turn,unsigned who){m.body.push_back({std::min(y0,y1),std::max(y0,y1),x,z,x,z,.5*len_(wide,deep),.5*len_(wide,deep),0,0,Tower,who,false,std::cos(turn),std::sin(turn),false,0,0,0u,0.,1.,std::atan2(deep,wide)});};
                const double c=std::cos(ang),q_=std::sin(ang),plinth=(8+16*chance(own,1))*scale;const int many=4+int(chance(own,2)*5.99);const double cell_=(70+45*chance(own,3))*scale;struct House_ {double x,z,h,w;};std::vector<House_> row;double x0=0,x1=0,z0=0,z1=0;
                for(int k=0;k<many;++k){const int gx=k%3-1,gz=k/3-1;const double px=(gx+.28*(chance(own,11,unsigned(k))-.5))*cell_,pz=(gz+.28*(chance(own,13,unsigned(k))-.5))*cell_,mid=1/(1+.55*(std::abs(gx)+std::abs(gz))),h_=(60+520*mid*std::pow(chance(own,15,unsigned(k)),1.5))*scale*(down?1.1:.8),w_=cell_*(.42+.36*chance(own,17,unsigned(k)));row.push_back({px,pz,h_,w_});x0=std::min(x0,px-w_*.7);x1=std::max(x1,px+w_*.7);z0=std::min(z0,pz-w_*.7);z1=std::max(z1,pz+w_*.7);}
                // THE CARS' LANES STAY FREE: a quarter whose inner houses would reach over the deck's inner edge moves outwards as a whole.
                if(clear_()&&at_+x0<in+30){at_=in+30-x0;cx=at_*std::cos(ang);cz=at_*std::sin(ang);base_=down?lowAt(at_):topAt(at_);}
                const auto place=[&](double px,double pz){return std::array<double,2>{cx+px*c-pz*q_,cz+px*q_+pz*c};};{const auto e=place((x0+x1)/2,(z0+z1)/2);box(e[0],e[1],base_,base_+way*plinth,x1-x0,z1-z0,ang,own+1);}
                for(size_t k=0;k<row.size();++k){const auto& r_=row[k];const int steps=1+int(chance(own,19,unsigned(k))*2.99);double low_=plinth,w_=r_.w,d_=r_.w*(.6+.7*chance(own,21,unsigned(k))),px=r_.x,pz=r_.z;for(int e=0;e<steps;++e){const double to=e==steps-1?r_.h:low_+(r_.h-low_)*(.40+.25*chance(own,23+unsigned(e),unsigned(k)));const auto at2=place(px,pz);box(at2[0],at2[1],base_+way*low_,base_+way*to,w_,d_,ang,own+40+unsigned(k)*7+unsigned(e));low_=to;const double cut_=.62+.2*chance(own,29+unsigned(e),unsigned(k));px+=w_*(1-cut_)*.5*(chance(own,31,unsigned(k))<.5?-1:1);w_*=cut_;d_*=.7+.25*chance(own,33+unsigned(e),unsigned(k));}
                    // a bridge to the next house, at a height both reach
                    if(k&&chance(own,35,unsigned(k))<.65){const auto& o_=row[k-1];const double hi_=std::min(o_.h,r_.h)*(.25+.3*chance(own,37,unsigned(k))),dx=r_.x-o_.x,dz=r_.z-o_.z,l_=len_(dx,dz);if(hi_>plinth+8&&l_>1){const auto e=place((r_.x+o_.x)/2,(r_.z+o_.z)/2);box(e[0],e[1],base_+way*hi_,base_+way*(hi_+5*std::min(scale,1.6)),l_,7*scale,ang+std::atan2(dz,dx),own+400+unsigned(k));}}}};
            {const int n=9+u.of(17);for(int k=0;k<n;++k){(void)u();(void)u.in(in*1.03,out*.93);(void)u.in(28,95);(void)u();(void)u.in(180,1100);(void)u.in(.12,.65);}      // keeps the row of dice as it was
             const int up_=3+int(chance(id,841)*4.99),down_=5+int(chance(id,843)*6.99);const double turn_=2*pi*chance(id,845),gap_=out-in;
             for(int k=0;k<up_+down_;++k){const bool down=k>=up_;const int i=down?k-up_:k,N=down?down_:up_;const double a=turn_+(down?.4:0.)+2*pi*(i+.75*chance(id,847,unsigned(k)))/N,d=in+gap_*(.22+.58*chance(id,849,unsigned(k)));if(gap_<150)continue;quarter(d,a,down,std::min(grow,gap_/260),id+9000u+unsigned(k)*1000u);}}
            // DOCKS reach out from the rim, unevenly: arms with a head where ships lie; and pipes and lift shafts as thick as a house run up the wall.
            {const int arms=2+int(chance(id,501)*6);for(int k=0;k<arms;++k){const double a=2*pi*chance(id,503,unsigned(k)),c=std::cos(a),q_=std::sin(a),l=(90+520*std::pow(chance(id,505,unsigned(k)),2.))*std::min(1.6,grow),wide=(7+13*chance(id,507,unsigned(k)))*std::min(1.5,grow),lift=y+tall*(.12+.72*chance(id,509,unsigned(k))),e=reach(lift)*.985;
                m.body.push_back({e-20,e+l,0,0,0,0,wide,wide*.7,0,0,Tower,id+3000+unsigned(k),false,c,q_,true,lift});
                const double hx=(e+l)*c,hz=(e+l)*q_,hr=wide*(1.5+1.6*chance(id,511,unsigned(k)));m.body.push_back({lift-hr*.8,lift+hr*.5,hx,hz,hx,hz,hr,hr*.92,0,0,Tower,id+3100+unsigned(k),false});}
             const int pipes=3+int(chance(id,521)*9);for(int k=0;k<pipes;++k){const double a=2*pi*chance(id,523,unsigned(k)),rr=4+11*std::pow(chance(id,525,unsigned(k)),2.),from=chance(id,527,unsigned(k))*.35,to=.62+.38*chance(id,529,unsigned(k)),foot_=y+tall*from,head_=y+tall*to,d_=std::max(reach(foot_),reach(head_))+rr*.5;m.body.push_back({foot_,head_,d_*std::cos(a),d_*std::sin(a),d_*std::cos(a),d_*std::sin(a),rr,rr,0,0,Tower,id+3200+unsigned(k),false});}}
            // THE RIM stands up and hangs down: slim and stout towers, cranes with a jib over the edge, piers with a deck, from 30 to 500 m, thick in some quarters and missing in others.
            {const double round=2*pi*out;const int all=std::clamp(int(round/170),8,170);for(int k=0;k<all;++k){const double a=2*pi*(k+.8*chance(id,821,unsigned(k)))/all,busy_=chance(id,823,unsigned(int(a/(2*pi)*9)));if(chance(id,825,unsigned(k))>(busy_<.45?.03:busy_<.72?.22:.95))continue;
                const double z1=chance(id,827,unsigned(k)),z2=chance(id,829,unsigned(k)),z3=chance(id,831,unsigned(k)),c=std::cos(a),q_=std::sin(a);const auto& t_=tier[size_t(chance(id,833,unsigned(k))*tier.size()*.999)];const unsigned own=id+5000u+unsigned(k)*17u;const double roof=topAt(t_.R-30*grow);
                if(z1<.50){const double l=(35+330*z2*z2*z2)*std::min(1.6,grow),w_=(22+44*z3)*std::min(1.5,grow),e_=w_*(.6+.8*chance(id,837,unsigned(k))),d_=t_.R-e_*.8;double low_=0,wide=w_,deep=e_;const int steps=l<70?1:l<160?2:3;for(int e=0;e<steps;++e){const double to=e==steps-1?l:low_+(l-low_)*(.4+.2*chance(id,839+unsigned(e),unsigned(k)));const double dd=d_-(e_-deep)*.5;m.body.push_back({roof+low_,roof+to,dd*c,dd*q_,dd*c,dd*q_,.5*len_(deep,wide),.5*len_(deep,wide),0,0,Tower,own+unsigned(e),false,c,q_,false,0,0,0u,0.,1.,std::atan2(wide,deep)});low_=to;wide*=.72;deep*=.64;}}
                else if(z1<.76){const double l=(60+150*z2)*std::min(1.5,grow),r_=2.6*grow+1.5,d_=t_.R-14*grow,x=d_*c,z=d_*q_,jib=(70+130*z3)*std::min(1.5,grow);m.body.push_back({roof,roof+l,x,z,x,z,r_*1.3,r_,0,0,Tower,own,false});m.body.push_back({d_-jib*.35,d_+jib,0,0,0,0,r_*.9,r_*.6,0,0,Tower,own+1,false,c,q_,true,roof+l*.93});const double h_=d_+jib*(.55+.4*z2),hang=l*(.3+.8*z3);m.body.push_back({roof+l*.93-hang,roof+l*.93,h_*c,h_*q_,h_*c,h_*q_,.8*grow,.8*grow,0,0,Tower,own+2,false});}
                else{const double l=(60+330*z2*z2)*std::min(1.6,grow),r_=(6+9*z3)*std::min(1.5,grow),lift=t_.lo+(t_.hi-t_.lo)*(.2+.6*z3);m.body.push_back({t_.R*.985,t_.R+l,0,0,0,0,r_,r_,0,0,Tower,own,false,c,q_,true,lift});const double at_=t_.R+l*.9,hang=(20+90*z3)*grow;m.body.push_back({lift-hang,lift+r_*1.6,at_*c,at_*q_,at_*c,at_*q_,r_*2.1,r_*2.4,0,0,Tower,own+1,false});}}}
            // Spokes stand on strands of the outer ring, so the lanes in the gaps between them stay free.
            for(int k=0;k<civ::trunk::rings[3].n;++k){const double a=2*pi*(k+civ::trunk::rings[3].turn)/civ::trunk::rings[3].n,wide=std::min(.045*w,u.in(12,34)*grow),lift=y+tall*u.in(.2,.8);if(u()<.25)continue;m.body.push_back({w*.9,in+20,0,0,0,0,wide,wide*1.4,0,0,Spoke,id+90,false,std::cos(a),std::sin(a),true,lift});}
            y+=tall*u.in(1.15,2.7);
        }
    };
    int groups=0;
    for(double y=50e3;y<r.shape.ring-160e3;y+=u.in(.75,1.5)*(1300+.16*y),++groups)group(y,1+std::min(2.2,y/70e3));
    for(double e=4000;e<r.shape.top-r.shape.knot-r.shape.ring-160e3;e+=u.in(.75,1.5)*(1600+.18*e),++groups)group(r.shape.top-r.shape.knot-e,1+std::min(2.2,e/70e3));
    if(havens_()){havens().clear();berths().clear();Dice e{seed*7717u+5u};std::vector<int> bag;int last=-1,made_=0;const int raw=9+int(e()*9);auto was=decks;std::sort(was.begin(),was.end());std::vector<std::array<double,2>> gap;for(size_t i=0;i+1<was.size();++i)if(was[i+1][0]-was[i][1]>90e3&&!(was[i][1]<r.shape.ring&&was[i+1][0]>r.shape.ring))gap.push_back({was[i][1],was[i+1][0]});
        const auto box=[&](double x,double z,double y0,double y1,double wide,double deep,double turn,unsigned who,int style){m.body.push_back({std::min(y0,y1),std::max(y0,y1),x,z,x,z,.5*len_(wide,deep),.5*len_(wide,deep),0,0,style,who,false,std::cos(turn),std::sin(turn),false,0,0,0u,0.,1.,std::atan2(deep,wide)});};
        // One floor in the form of a ring: body, town on its roof, rail under its rim, tanks and houses hanging and standing, piers in groups.
        const auto floor_=[&](double y,double R,double wide,double tall,unsigned id,bool garden=false){
            m.body.push_back({y,y+tall,0,0,0,0,R,R*.994,R-wide,R-wide,House,id,false,1,0,false,0,0,id|1u,.14,.90});
            if(Wheel::decks_()){DeckPlan p;p.sort=garden?1:0;p.y=y+tall;p.rin=R-wide+14;p.rout=R*.994-16;p.hole=R-wide;p.ring=true;p.seed=id;const double w_=chance(id,901)*1.5707963;p.c=std::cos(w_);p.s=std::sin(w_);deckPlans().push_back(std::move(p));m.body.back().plan=int(deckPlans().size());}
            m.body.push_back({y+tall-2,y+tall+7,0,0,0,0,R*.994+4,R*.994+4,R*.994-5,R*.994-5,House,id+5u,false});
            for(double x:{R+70,R-wide-70})m.body.push_back({y+tall*.4-9,y+tall*.4+9,0,0,0,0,x+16,x+16,x-16,x-16,Hub,id+7u,false});      // the trams' rail outside and inside
            const double round=2*pi*R;const int ties=std::max(12,int(round/900));for(int k=0;k<ties;++k){const double a=2*pi*k/ties;m.body.push_back({R-wide-90,R+90,0,0,0,0,11,11,0,0,Spoke,id+8u,false,std::cos(a),std::sin(a),true,y+tall*.4});}
            // houses, sheds and tanks under the floor, in quarters; the free stretches between them show the floor's underside
            const int all=int(round/210);for(int k=0;k<all;++k){const double a=2*pi*(k+.7*chance(id,31,unsigned(k)))/all,busy=chance(id,33,unsigned(int(a/(2*pi)*13)));if(chance(id,35,unsigned(k))>(busy<.3?.06:busy<.6?.4:.95))continue;const double z1=chance(id,37,unsigned(k)),z2=chance(id,39,unsigned(k)),z3=chance(id,41,unsigned(k)),d=R-wide*(.12+.76*z3),x=d*std::cos(a),z=d*std::sin(a);const unsigned own=id+2000u+unsigned(k)*11u;
                if(z1<.62){double w_=70+110*z2,l=(110+1300*std::pow(chance(id,43,unsigned(k)),2.6)),low=0;const int steps=l<250?1:l<600?2:3;for(int q=0;q<steps;++q){const double to=q==steps-1?l:low+(l-low)*(.4+.2*chance(own,unsigned(q),3));box(x,z,y-low,y-to,w_,w_*(.6+.7*z3),a,own+unsigned(q),Tower);low=to;w_*=.72;}}
                else{const double q=55+75*z2,l=130+260*z3;m.body.push_back({y-24-l,y-24,x,z,x,z,q,q,0,0,House,own,false});m.body.push_back({y-24-l-q*.4,y-24-l,x,z,x,z,q*.45,q*.94,0,0,House,own,false});box(x,z,y-24,y,30,30,a,own+3,Spoke);}}
            // PIERS: groups of two to five beside each other, 480 to 900 m apart, so that a ship lies between two; a shed at the root, cranes along them, a round head with a light at the end.
            const int groups_=3+int(chance(id,51)*5.99);const double turn=2*pi*chance(id,53);for(int g=0;g<groups_;++g){const double a=turn+2*pi*(g+.6*(chance(id,55,unsigned(g))-.5))/groups_,c=std::cos(a),s=std::sin(a);const int many=2+int(chance(id,57,unsigned(g))*3.99);const double step=480+420*chance(id,59,unsigned(g)),l=900+2300*chance(id,61,unsigned(g)),lift=y+tall*(.55+.2*chance(id,63,unsigned(g)));if(step*many>R*.7)continue;
                const auto pt=[&](double out_,double e_){return std::array<double,2>{out_*c-e_*s,out_*s+e_*c};};
                for(int k=0;k<many;++k){const double o=(k-(many-1)*.5)*step,root=std::sqrt(std::max(1.,R*R-o*o))-30,own_l=l*(.75+.4*chance(id,65,unsigned(g*7+k))),end=root+own_l;const unsigned own=id+6000u+unsigned(g*7+k)*40u;const auto mid=pt((root+end)*.5,o);if(k){const auto lie=pt((root+end)*.5+60,o-step*.5);berths().push_back({lie[0],lift,lie[1],a,own_l,step-64});}box(mid[0],mid[1],lift-13,lift+13,end-root,64,a,own,Tower);
                    const auto h_=pt(end,o);m.body.push_back({lift-70,lift+34,h_[0],h_[1],h_[0],h_[1],62,74,0,0,House,own+1,false});m.body.push_back({lift+34,lift+190,h_[0],h_[1],h_[0],h_[1],7,4,0,0,Tower,own+2,false});
                    const auto q0=pt(root+130,o);box(q0[0],q0[1],lift+13,lift+75,230,120,a,own+3,Tower);
                    const int cranes=1+int(own_l/700);for(int j=0;j<cranes;++j){const double at_=root+own_l*(j+.55+.3*chance(own,71,unsigned(j)))/(cranes+.4),h=90+60*chance(own,73,unsigned(j));for(int f_:{-1,1}){const auto t_=pt(at_,o+f_*26);box(t_[0],t_[1],lift+13,lift+13+h,12,9,a,own+5,Spoke);}const double side=chance(own,75,unsigned(j))<.5?-1:1;const auto j_=pt(at_,o+side*70);box(j_[0],j_[1],lift+13+h,lift+24+h,12,290,a,own+6,Spoke);const auto l_=pt(at_,o+side*170);const double low=lift+13+h-(20+70*chance(own,77,unsigned(j)));box(l_[0],l_[1],low,low+18,42,20,a,own+7,Wagon);m.body.push_back({low+18,lift+13+h,l_[0],l_[1],l_[0],l_[1],1.2,1.2,0,0,Tower,own+8,false});}
                }}
        };
        // Cables from a floor to the bundle, up and down. They meet it at the outer strands, so the lanes between those stay free.
        const auto hang=[&](double y,double R,double rise,int each,unsigned id){for(int k=0;k<civ::trunk::rings[3].n;++k){const double a=2*pi*(k+civ::trunk::rings[3].turn)/civ::trunk::rings[3].n;for(int j=0;j<each;++j)for(int up:{-1,1}){const double b=a+(j-(each-1)*.5)*2*pi/civ::trunk::rings[3].n/each,at_=y+up*rise*(.8+.2*chance(id,81,unsigned(j))),w_=radius(r,at_)*.99,thick=(9+13*chance(id,83,unsigned(j)))*std::sqrt(R/9e3);const double x0=R*std::cos(b),z0=R*std::sin(b),x1=w_*std::cos(a),z1=w_*std::sin(a);
            if(up>0)m.body.push_back({y,at_,x0,z0,x1,z1,thick,thick,0,0,Sheath,id+90u+unsigned(k*8+j),true,1,0,false,0,int(2*pi*thick/5+.5)});else m.body.push_back({at_,y,x1,z1,x0,z0,thick,thick,0,0,Sheath,id+190u+unsigned(k*8+j),true,1,0,false,0,int(2*pi*thick/5+.5)});}}};
        // A town of steps: blocks of 420 m side by side along a line round the bundle, each at its own height. Leaning ring, spiral, or a ring with holes where parts are missing.
        const auto steps_=[&](double y,double R0,double R1,double wide,double tall,double lean,double climb,double turns,double have,unsigned id,int sort){const double way=2*pi*turns*(R0+R1)*.5,first=2*pi*chance(id,201);const int n=std::max(12,int(way/400));for(int k=0;k<n;++k){const double t=(k+.5)/n,a=first+2*pi*turns*t,R=R0+(R1-R0)*t,z=y+lean*std::sin(a)+climb*(t-.5),l=2*pi*turns*R/n*1.04+20,c=std::cos(a),q=std::sin(a);const unsigned own=id+300u+unsigned(k)*9u;
                const bool there=have>=1||(have>=.7?chance(id,203,unsigned(k/3))<have:t<have);if(!there){for(int f_:{-1,1})for(int g_:{0,1}){const double d=R+f_*wide*.46;box(d*c,d*q,z+g_*tall-6,z+g_*tall+6,l,12,a+pi/2,own,Spoke);}{      // a frame of posts, beams and braces; every third already carries a floor of plates
                    for(int g_=0;g_<=6;++g_){const double d=R+(g_/3.-1)*wide*.46;box(d*c,d*q,z,z+tall,g_%6?7:13,g_%6?7:13,a,own+1,Spoke);if(g_<6){const double e_=R+((g_+1)/3.-1)*wide*.46;const bool up=g_%2;m.body.push_back({z,z+tall,(up?e_:d)*c,(up?e_:d)*q,(up?d:e_)*c,(up?d:e_)*q,4.5,4.5,0,0,Spoke,own+1,true});}}
                    for(int g_:{0,1})box(R*c,R*q,z+g_*tall-5,z+g_*tall+5,10,wide*.92,a+pi/2,own+1,Spoke);if(k%3==0){const double part=.25+.5*chance(own,231);box((R-wide*.46*(1-part))*c,(R-wide*.46*(1-part))*q,z+tall*.48,z+tall*.52,l*.8,wide*.92*part,a+pi/2,own+1,Hub);}}if(have<.7&&k%5==0){const double h=260+240*chance(own,205);box((R+wide*.3)*c,(R+wide*.3)*q,z,z+h,14,14,a,own+2,Spoke);box((R+wide*.3+90)*c,(R+wide*.3+90)*q,z+h-14,z+h,380,11,a,own+3,Spoke);}continue;}
                const double t_=tall*(.75+.5*chance(own,207));const double deep_=wide*(.86+.14*chance(own,209));box(R*c,R*q,z,z+t_,l,deep_,a+pi/2,own+4,Tower);
                if(Wheel::decks_()){DeckPlan p;p.y=z+t_;p.sort=sort;p.cx=R*c;p.cz=R*q;p.hu=l*.5-6;p.hv=deep_*.5-6;p.rout=std::hypot(p.hu,p.hv);p.c=std::cos(a+pi/2);p.s=std::sin(a+pi/2);p.seed=own+4;deckPlans().push_back(std::move(p));m.body.back().plan=int(deckPlans().size());}
                for(int side:{-1,1}){const double d=R+side*deep_*.5;for(int j=0;j<4;++j){const double e_=(j-1.5)*l*.25+(chance(own,251,unsigned(j*2+side))-.5)*l*.1,out_=5+9*chance(own,253,unsigned(j));box((d+side*out_*.5)*c-e_*q,(d+side*out_*.5)*q+e_*c,z-8,z+t_+5,out_,7+8*chance(own,255,unsigned(j)),a,own+4u,Spoke);}
                    for(int j=0;j<2;++j){const double at_=z+t_*(.22+.36*j+.2*chance(own,257,unsigned(j*2+side))),out_=9+8*chance(own,259,unsigned(j));box((d+side*out_*.5)*c,(d+side*out_*.5)*q,at_,at_+3.2,l*.99,out_,a+pi/2,own+4u,Hub);}}
                // tanks, sheds and pipes hang on both walls and under the floor
                for(int side:{-1,1})for(int j=0;j<3;++j){const double z1=chance(own,241,unsigned(j*2+side)),z2=chance(own,243,unsigned(j*2+side)),d=R+side*deep_*.5,e_=(j-1+.6*(z2-.5))*l*.3;if(z1<.25)continue;const double x=d*c-e_*q,zz=d*q+e_*c;if(z1<.5){const double r_=16+24*z2;m.body.push_back({z+t_*.12,z+t_*(.5+.4*z2),x,zz,x,zz,r_,r_,0,0,House,own+5u,false});}else if(z1<.75)box(x,zz,z+t_*(.15+.3*z2),z+t_*(.45+.5*z2),40+50*z2,50,a,own+6u,Tower);else m.body.push_back({z-60*z2,z+t_+14,x,zz,x,zz,6+7*z2,6+7*z2,0,0,Tower,own+7u,false});}
                for(int j=0;j<2;++j){const double z2=chance(own,247,unsigned(j)),d=R+(z2-.5)*deep_*.7,r_=24+40*chance(own,249,unsigned(j));if(z2<.3)continue;m.body.push_back({z-20-150*z2,z,d*c,d*q,d*c,d*q,r_*.8,r_,0,0,House,own+8u,false});}
                const int many=1+int(chance(own,211)*2.99);for(int j=0;j<many;++j){const double z1=chance(own,213,unsigned(j)),z2=chance(own,215,unsigned(j)),d=R+wide*(z1-.5)*.7,h=70+620*z2*z2*z2,w_=70+120*chance(own,217,unsigned(j)),e_=(chance(own,219,unsigned(j))-.5)*l*.6,x=d*c-e_*q,zz=d*q+e_*c;const bool down=chance(own,221,unsigned(j))<.4;if(down)box(x,zz,z-h,z,w_,w_*.8,a,own+5u+unsigned(j),Tower);else{box(x,zz,z+t_,z+t_+h*.6,w_,w_*.8,a,own+5u+unsigned(j),Tower);box(x,zz,z+t_+h*.6,z+t_+h,w_*.6,w_*.55,a,own+6u+unsigned(j),Tower);}}
                if(k%3==0){const double d=R-wide*.4;const int s_=int(std::floor((a/(2*pi)*9)-civ::trunk::rings[3].turn+.5));const double b=2*pi*(s_+civ::trunk::rings[3].turn)/9,rise_=R*(.45+.3*chance(own,223));for(int up:{-1,1}){const double z1=z+up*rise_,r1=radius(r,z1)*.99;if(up>0)m.body.push_back({z+t_,z1,d*c,d*q,r1*std::cos(b),r1*std::sin(b),13,13,0,0,Sheath,own+7u,true,1,0,false,0,16});else m.body.push_back({z1,z,r1*std::cos(b),r1*std::sin(b),d*c,d*q,13,13,0,0,Sheath,own+8u,true,1,0,false,0,16});}}
                if(have>=1&&chance(id,225,unsigned(k/4))<.35&&k%2==0){const double pl=700+1500*chance(id,227,unsigned(k/4)),x=(R+wide*.5+pl*.5);box(x*c,x*q,z+t_*.4-12,z+t_*.4+12,pl,58,a,own+8u,Tower);berths().push_back({x*c-l*.5*q,z+t_*.4,x*q+l*.5*c,a,pl,l*2-58});}}};
        for(const auto& g:gap){const double G=g[1]-g[0];const int n=std::clamp(int(std::lround(G/170e3)),1,4);for(int i=0;i<n;++i){
            const unsigned id=unsigned(e()*1e9);const double y=g[0]+G*(i+.5+.4*(e()-.5))/n,size=e(),w=radius(r,y),in=w+civ::trunk::laneOut+civ::trunk::laneClear+60;Haven h{};h.y=y;h.seed=id;h.R=std::min((size<.36?in+2600+3000*e():size<.70?in+7e3+9e3*e():size<.88?in+20e3+14e3*e():in+38e3+16e3*e()),G/n*.30);if(bag.empty()){for(int k=0;k<8;++k)bag.push_back(k);for(int k=7;k>0;--k)std::swap(bag[size_t(k)],bag[size_t(e()*(k+.999))]);if(bag.back()==last)std::swap(bag[0],bag.back());}h.kind=last=bag.back();bag.pop_back();if(made_++==raw)h.kind=8;if(h.kind==2||h.kind==5)h.R=std::max(h.R,std::min(h.R+6e3+9e3*size,G/n*.30));const size_t begin_=m.body.size();h.wide=(760+1300*e())*std::sqrt(h.R/9e3);h.tall=(260+420*e())*std::sqrt(h.R/9e3);h.from=in;const double rise=h.R*(.55+.35*e());
            decks.push_back({y-rise,y+rise+h.tall});
            // the collar round the bundle: a town of its own, with its deck
            {const double R0=in+420+500*e(),t0=h.tall*(.9+.8*e());m.body.push_back({y-t0*.3,y+t0,0,0,0,0,R0,R0*.99,in,in,House,id+50u,false,1,0,false,0,0,(id+50u)|1u,.14,.90});if(Wheel::decks_()){DeckPlan p;p.y=y+t0;p.rin=in+12;p.rout=R0*.99-14;p.hole=in;p.seed=id+50u;p.c=1;p.s=0;deckPlans().push_back(std::move(p));m.body.back().plan=int(deckPlans().size());}h.from=R0;}
            if(h.kind==0){floor_(y,h.R,h.wide,h.tall,id);hang(y+h.tall,h.R-h.wide*.5,rise,1+int(h.R/7e3),id);}
            else if(h.kind==3)steps_(y,h.R,h.R,h.wide,h.tall,h.R*(.12+.16*e()),0,1,1,id,3);      // the leaning ring
            else if(h.kind==4)steps_(y,std::max(h.from+h.wide,h.R*.42),h.R,h.wide*.8,h.tall,0,h.R*(.5+.4*e()),1.6+.9*e(),1,id,0);      // the spiral
            else if(h.kind==5){const int levels=3+int(e()*2.99);for(int q=0;q<levels;++q){const double at_=y+(q-(levels-1)*.5)*(700+500*e()),R_=h.from+350*(q%2);m.body.push_back({at_-70,at_+90,0,0,0,0,R_,R_*.99,in,in,House,id+400u+unsigned(q),false,1,0,false,0,0,(id+400u+unsigned(q))|1u,.14,.90});const int many=std::clamp(int(2*pi*R_/900),9,22);const double turn=2*pi*e();
                    for(int k=0;k<many;++k){const double a=turn+2*pi*k/many,l=(h.R-R_)*(.35+.65*chance(id,231,unsigned(q*40+k))),c=std::cos(a),q_=std::sin(a);const unsigned own=id+5000u+unsigned(q*40+k)*30u;box((R_+l*.5)*c,(R_+l*.5)*q_,at_-14,at_+14,l,80,a,own,Tower);berths().push_back({(R_+l*.6)*std::cos(a+pi/many),at_,(R_+l*.6)*std::sin(a+pi/many),a+pi/many,l*.8,2*pi*(R_+l*.6)/many-80});
                        const int stalls=int(l/230);for(int j=0;j<stalls;++j){const double z1=chance(own,233,unsigned(j));if(z1<.2)continue;const double d=R_+l*(j+.5)/stalls,h_=26+130*z1*z1,f_=j%2?21:-21;box(d*c-f_*q_,d*q_+f_*c,at_+14,at_+14+h_,130,34,a,own+1u+unsigned(j),Tower);}
                        m.body.push_back({at_-60,at_+120,(R_+l)*c,(R_+l)*q_,(R_+l)*c,(R_+l)*q_,70,58,0,0,House,own+29u,false});}}}      // the ship market: piers in every direction on several levels, stalls along them
            else if(h.kind==6){floor_(y,h.R,h.wide*1.35,h.tall*.8,id,true);const double wide_=h.wide*1.35,R_=h.R-wide_*.5,half=wide_*.5-20,top_=y+h.tall*.8;hang(y+h.tall*.4,h.R-wide_*.5,rise,1+int(h.R/7e3),id);
                const int ribs=int(2*pi*R_/420);for(int k=0;k<ribs;++k){const double a=2*pi*k/ribs,c=std::cos(a),q_=std::sin(a);constexpr int N=8;double u0=-half,v0=0;for(int j=1;j<=N;++j){const double t=pi*j/N,u1=-half*std::cos(t),v1=half*.62*std::sin(t),lo=std::min(v0,v1),hi=std::max(v0,v1);const double ul=v0<v1?u0:u1,uh=v0<v1?u1:u0;m.body.push_back({top_+lo,top_+std::max(hi,lo+.5),(R_+ul)*c,(R_+ul)*q_,(R_+uh)*c,(R_+uh)*q_,k%5?4.5:11,k%5?4.5:11,0,0,Spoke,id+500u,true});u0=u1;v0=v1;}
                    if(k%2==0)for(double f_:{-.5,0.,.5}){const double d=R_+f_*wide_*.7,z=top_+half*.62*std::sqrt(1-f_*f_*1.7)-20;box(d*c,d*q_,z-3,z+3,360,7,a+pi/2,id+520u,Tube);}}}      // the lit garden under its ribs
            else if(h.kind==7)steps_(y,h.R,h.R,h.wide,h.tall,h.R*.05,0,1,.78,id,2);      // old, dark, with holes
            else if(h.kind==8)steps_(y,h.R*1.1,h.R*1.1,h.wide*1.2,h.tall*1.2,0,0,1,.58,id,3);      // the one that is still being built
            else if(h.kind==1){const int rings_=2+int(e()*2.99);double at_=y;for(int q=0;q<rings_;++q){const double R_=std::max(h.from+900,h.R*(q==0?1.:.35+.6*e())),wide_=std::min(h.wide*(.6+.5*e()),(R_-h.from)*.5);floor_(at_,R_,wide_,h.tall*(.7+.6*e()),id+unsigned(q)*100003u);hang(at_+h.tall*.5,R_-wide_*.5,rise,1,id+unsigned(q)*100003u);
                    if(q){for(int k=0;k<9;++k){const double a=2*pi*(k+civ::trunk::rings[3].turn)/9;m.body.push_back({w*.9,R_-wide_+30,0,0,0,0,55,75,0,0,Spoke,id+70u,false,std::cos(a),std::sin(a),true,at_+h.tall*.3});}}at_+=h.R*(.10+.16*e());}}
            // Arms lie in line with the outer strands: six to nine, in the star of unlike length.
            h.arms=0;for(int k=0;k<9;++k){if(h.kind==5||h.kind==4)break;if(h.kind!=2&&chance(id,91,unsigned(k))<(h.kind==7||h.kind==3?.6:.25))continue;const double a=2*pi*(k+civ::trunk::rings[3].turn)/9,c=std::cos(a),s=std::sin(a),thick=(48+70*chance(id,93,unsigned(k)))*std::sqrt(h.R/9e3),lift=y+h.tall*.35,to=h.kind==2?h.from+(h.R-h.from)*(.35+.65*chance(id,95,unsigned(k))):h.R-h.wide+20;h.arm[size_t(h.arms)]=a;h.reach[size_t(h.arms++)]=to;{const double slim_=std::min(thick*1.25,.342*(w+civ::trunk::laneOut)-civ::trunk::laneHalf-civ::trunk::laneClear-14);m.body.push_back({w*.9,h.from-60,0,0,0,0,slim_,slim_,0,0,Spoke,id+60u,false,c,s,true,lift});m.body.push_back({h.from-60,to,0,0,0,0,thick*1.25,thick,0,0,Spoke,id+60u,false,c,s,true,lift});}      // inside the collar an arm is slim: the cars pass 60 m clear on either side
                const int huts=int((to-h.from)/650);for(int j=0;j<huts;++j){const double z1=chance(id,97,unsigned(k*40+j));if(z1<.35)continue;const double d=h.from+(to-h.from)*(j+.5+.4*(z1-.5))/huts,size_=90+190*chance(id,99,unsigned(k*40+j)),up=80+420*std::pow(chance(id,101,unsigned(k*40+j)),2.);box(d*c,d*s,lift-(z1>.75?up:thick*.8),lift+(z1>.75?thick*.8:up),size_,size_*.7,a,id+700u+unsigned(k*40+j),Tower);}
                if(h.kind==2){const double hr=(280+420*chance(id,103,unsigned(k)))*std::sqrt(h.R/9e3),ht=hr*(.5+1.5*chance(id,105,unsigned(k)));m.body.push_back({lift-ht*.6,lift+ht*.4,to*c,to*s,to*c,to*s,hr,hr*.9,0,0,House,id+800u+unsigned(k),false});m.body.push_back({lift+ht*.4,lift+ht,to*c,to*s,to*c,to*s,hr*.55,hr*.4,0,0,House,id+820u+unsigned(k),false});m.body.push_back({lift+ht,lift+ht+420,to*c,to*s,to*c,to*s,12,5,0,0,Tower,id+840u+unsigned(k),false});
                    for(int f_:{-1,0,1})for(int g_:{0,1}){const double b=a+f_*1.1+g_*.35,l=500+900*chance(id,107,unsigned(k*9+f_*2+g_+3)),x=to*c+(hr*.8+l*.5)*std::cos(b),z=to*s+(hr*.8+l*.5)*std::sin(b),q=lift-ht*.2+g_*70;box(x,z,q-11,q+11,l+hr*.4,52,b,id+900u+unsigned(k*9+f_*2+g_+3),Tower);}
                    for(int up:{-1,1}){const double y1=y+up*rise*(.4+.6*(to/h.R)),w_=radius(r,y1)*.99;if(up>0)m.body.push_back({lift,y1,to*c,to*s,w_*c,w_*s,18,18,0,0,Sheath,id+940u+unsigned(k),true,1,0,false,0,22});else m.body.push_back({y1,lift,w_*c,w_*s,to*c,to*s,18,18,0,0,Sheath,id+950u+unsigned(k),true,1,0,false,0,22});}}}
            // EVERY KIND HAS ITS OWN LAMPS, so that in the planet's shadow a harbour is known from far away. All are bodies: strips and lanterns that hang on the walls, arms and piers.
            // Town: warm dashes along both rims. Stack: unbroken cold rings. Star: blue lines along the arms, a ring round each head. Leaning ring: orange bars over every third group of blocks. Spiral: one warm line that climbs.
            // Market: coloured lanterns along every pier. Garden: the tubes under its ribs. Old: a few that still work. Building: floods and welding on the new floors.
            {const size_t end_=m.body.size();int step_=0;const auto strip=[&](double x,double z,double y_,double l,double turn,unsigned who){box(x,z,y_,y_+2,l,3,turn,who,Tube);};
             const auto hoop_=[&](double y_,double x,double z,double R_,unsigned who){m.body.push_back({y_,y_+3,x,z,x,z,R_+2,R_+2,R_-2,R_-2,Tube,who,false});};
             for(size_t k=begin_;k<end_;++k){const Body b=m.body[k];const double dx=b.c,dz=b.s,L=b.r0*std::cos(b.box),D_=b.r0*std::sin(b.box),turn=std::atan2(dz,dx);
                if(b.style==House&&b.b0>0&&b.r0>4e3&&b.y1-b.y0>60){
                    if(h.kind==0)for(double R_:{b.r1+7,b.b1-7}){const int all=int(2*pi*R_/200);for(int j=0;j<all;++j){const double a=2*pi*j/all;strip(R_*std::cos(a),R_*std::sin(a),b.y1-7,110,a+pi/2,b.seed+unsigned(j));}}
                    if(h.kind==1){hoop_(b.y1-7,0,0,b.r1+6,b.seed);hoop_(b.y1-7,0,0,b.b1-6,b.seed);hoop_(b.y0-6,0,0,(b.r0+b.b0)*.5,b.seed);}}
                else if(b.style==Tower&&b.plan&&b.box>0){const int j=step_++;const double side=(-dz*b.x0+dx*b.z0)>0?1:-1,ex=-dz*side,ez=dx*side;
                    if(h.kind==3&&(j/3)%3==0)for(int q=0;q<4;++q){const double e_=(q-1.5)*L*.5,x=b.x0+dx*e_,z=b.z0+dz*e_;strip(x,z,b.y1+72,D_*1.7,turn+pi/2,b.seed+unsigned(q));for(int g_:{-1,1})box(x-dz*g_*D_*.8,z+dx*g_*D_*.8,b.y1,b.y1+72,2.4,2.4,turn,b.seed,Spoke);}
                    if(h.kind==4)strip(b.x0+ex*(D_+19),b.z0+ez*(D_+19),b.y1-9,L*2,turn,b.seed);
                    if(h.kind==7&&chance(b.seed,261)<.12)strip(b.x0+ex*(D_+17),b.z0+ez*(D_+17),b.y0+(b.y1-b.y0)*.7,22,turn,b.seed);}
                else if(h.kind==8&&b.style==Hub&&b.box>0&&b.y1-b.y0>4&&L>60){for(int g_:{-1,1}){const double x=b.x0+dx*L*.8*g_,z=b.z0+dz*L*.8*g_;box(x,z,b.y1+1,b.y1+2.6,2,2,turn,(b.seed+unsigned(g_+1))*2u+1u,Tube);box(x-dz*30,z+dx*30,b.y1,b.y1+26,1.6,1.6,turn,b.seed,Spoke);strip(x-dz*30,z+dx*30,b.y1+26,14,turn,(b.seed+unsigned(g_+1))*2u);}}
                else if(h.kind==2&&b.style==Spoke&&b.lies&&b.y1>3e3&&b.seed==id+60u){const double m_=(b.y0+b.y1)*.5,l=b.y1-b.y0;for(int g_:{-1,1}){const double o=g_*(std::max(b.r0,b.r1)+4);strip(m_*dx-o*dz,m_*dz+o*dx,b.lift,l*.98,turn,b.seed);}}
                else if(h.kind==2&&b.style==House&&b.seed>=id+800u&&b.seed<id+810u)hoop_(b.y1-9,b.x0,b.z0,std::max(b.r0,b.r1)+5,b.seed);
                else if(h.kind==5&&b.style==Tower&&b.box>0&&L>300&&b.y1-b.y0<40){const int all=int(2*L/150);for(int j=0;j<all;++j)for(int g_:{-1,1}){const double e_=((j+.5)/all*2-1)*L,o=g_*(D_+3);strip(b.x0+dx*e_-dz*o,b.z0+dz*e_+dx*o,b.y1+7,46,turn,b.seed*31u+unsigned(j*2+(g_>0)));}}}}
            {const int mood_[9]={Town,Cold,Star,Yard,Spiral,Market,Garden,Old,Building};for(size_t k=begin_;k<m.body.size();++k)m.body[k].mood=mood_[h.kind];}havens().push_back(h);std::fprintf(stderr,"PERI_CIV_CABLE harbour at %.0f km: kind %d, %.1f km from the axis, %d arms\n",y/1e3,h.kind,h.R/1e3,h.arms);}}
    }
    // MACHINE FLOORS and hoops. Nothing goes round the bundle as an ornament: a hoop closes the top and the bottom of every inhabited floor and carries it; far from all floors stand machine houses that drive and brake the lifts,
    // each a drum with a ring under and over it. Between them there is only the bundle.
    {int hoops=0;const auto hoop=[&](double y){if(y<16e3||y>knot-500)return;const double w=radius(r,y),tall=26;++hoops;m.body.push_back({y-tall,y+tall,0,0,0,0,w*.985,w*.985,w*.955,w*.955,Hub,unsigned(hoops*31+5),false});
         for(int l=0;l<civ::trunk::lanes;++l){const double a=civ::trunk::laneAngle(l),c=std::cos(a),s=std::sin(a);for(int side:{-1,1}){const double e=side*civ::trunk::laneHalf;m.body.push_back({w*.97,w+12,-e,0,-e,0,9,5.5,0,0,Spoke,unsigned(hoops*31+6),false,c,s,true,y});}}};
     for(const auto& q:decks){hoop(q[0]-34);hoop(q[1]+34);}std::sort(decks.begin(),decks.end());size_t k=0;int n=0;
     for(double y=16e3;y<knot-500;++n){const double z=chance(unsigned(n),4731),tall=60+190*std::pow(chance(unsigned(n),4733),2.),ends=std::min({y-16e3,std::abs(y-r.shape.ring),knot-y});while(k<decks.size()&&decks[k][1]<y-900)++k;const bool room=(k>=decks.size()||decks[k][0]>y+tall+900)&&std::abs(y-r.shape.ring)>60e3;
         if(room){const double w=radius(r,y);hoop(y-30);hoop(y+tall+30);m.body.push_back({y,y+tall,0,0,0,0,w*.992,w*.992,w*.95,w*.95,Hub,unsigned(9000+n*7),false});}y+=(3500+std::min(9000.,.03*ends))*(z<.4?.45+.5*z:z<.8?1.+z:2.4+z);}}
    // Ring city: two wheels of unlike size turning against each other round the still spindle. FIRST OUTLINE, it does not turn yet.
    const auto wheel=[&](double R,double mid,double wide,double deep,int spokes){
        const unsigned id=unsigned(u()*1e9);m.body.push_back({mid-wide*.5,mid+wide*.5,0,0,0,0,R+deep*.3,R+deep*.3,R,R,Land,id,false});
        for(int k:{-1,1}){const double y=mid+k*wide*.5,t=wide*.035,in=R-deep*u.in(.6,.95);m.body.push_back({y-t,y+t,0,0,0,0,R+deep*.45,R+deep*.45,in,in,Hull,id+k+5,false});}
        for(int k=0;k<4;++k){const double y=mid+wide*u.in(-.42,.42),t=wide*u.in(.02,.07),p=R+deep*u.in(.5,.95),q=R+deep*u.in(.45,.8);m.body.push_back({y-t,y+t,0,0,0,0,p,q,R+deep*.25,R+deep*.25,House,id+20+k,false});}
        for(int k=0;k<spokes;++k){
            const double a=2*pi*k/spokes,t=k%3?150:480;m.body.push_back({6000,R,0,0,0,0,t,t*1.5,0,0,Spoke,id+40+k,false,std::cos(a),std::sin(a),true,mid});
            for(int j=0;j<9;++j){const double b=2*pi*(k+u())/spokes,l=u.in(300,2600),t2=u.in(70,230),slim=t2*u.in(.2,.7),lift=mid+wide*u.in(-.4,.4);m.body.push_back({R-l,R+10,0,0,0,0,slim,t2,0,0,Tower,id+100+k*9+j,false,std::cos(b),std::sin(b),true,lift});}
        }
    };
    {const WheelRecord q=greatWheel(r);const double Z=q.wide/2;m.body.push_back({q.mid-Z,q.mid+Z,0,0,0,0,q.R+q.deep,q.R+q.deep,q.R,q.R,Wheeled,1,false});
        for(int e:{-1,1}){const double a=q.mid+e*Z,b=q.mid+e*(Z+q.rim);m.body.push_back({std::min(a,b),std::max(a,b),0,0,0,0,q.R+q.skirt,q.R+q.skirt,q.R-q.wall,q.R-q.wall,Wheeled,1,false});}
        for(int k=0;k<18;++k){const double a=2*pi*k/18,w=k%3?150:480;const double c=std::cos(a),s=std::sin(a);const auto beam=[&](double from,double to){const auto wide=[&](double x){return w*(1+.5*(x-6000)/(q.R-10-6000));};m.body.push_back({from,to,0,0,0,0,wide(from),wide(to),0,0,Spoke,unsigned(4040+k),false,c,s,true,q.mid});};
            // Six of the eighteen spokes cross a lane. There the spoke carries a drum with a shaft of 290 m through it, and both cars pass inside.
            int lane=-1;if(clear_())for(int l=0;l<civ::trunk::lanes;++l)if(std::cos(civ::trunk::laneAngle(l)-a)>.9999)lane=l;if(lane<0){beam(6000,q.R-10);continue;}
            const double rl=civ::trunk::laneOff(q.mid,r.shape),thick=w*(1+.5*(rl-6000)/(q.R-6010)),out_=std::max(330.,thick*1.05+110),half=thick*1.18+30;beam(6000,rl-200);beam(rl+200,q.R-10);const double ra=civ::trunk::laneOff(q.mid-half,r.shape),rb=civ::trunk::laneOff(q.mid+half,r.shape);m.body.push_back({q.mid-half,q.mid+half,ra*c,ra*s,rb*c,rb*s,out_,out_,145,145,Hub,unsigned(4080+k),false});}}
    // Light tubes under the roof ribs, as bodies with exact coverage: from far away they are fine lines and not rows of dots.
    {const WheelRecord q=greatWheel(r);const int n=int(std::lround(2*pi*q.R/785));for(int i=0;i<n;++i){const int k=Wheel::sortAt(i);if(k>=0&&(!Wheel::hasLand(k)||k==Wheel::Plated))continue;const bool garden=k==Wheel::Garden0||k==Wheel::Garden1;const int N=garden?44:26;const double rise=garden?900:620,Z=q.wide/2;
        for(int e:{-1,1}){const double a=2*pi*(i+.5+e*(garden?.2:.25))/n,c=std::cos(a),s=std::sin(a);const auto pt=[&](int j){const double u=pi*j/N;return std::array<double,2>{-(Z+60)*std::cos(u),q.R-(q.wall+8+(rise-12)*std::sin(u))};};for(int j=0;j<N;++j){const auto u=pt(j),v=pt(j+1);m.body.push_back({q.mid+u[0],q.mid+v[0],u[1]*c,u[1]*s,v[1]*c,v[1]*s,2.4,2.4,0,0,Tube,1,true});}}}}
    (void)wheel;                                                          // the second, smaller wheel stays away until it is built from real parts
    for(const double y:{-24e3,-13e3,-3e3,8e3,17e3,29e3}){const double w=radius(r,r.shape.ring+y)*.93,t=u.in(700,2300),q=u.in(.8,1.);m.body.push_back({r.shape.ring+y,r.shape.ring+y+t,0,0,0,0,w,w*q,w*.35,w*.35,Hub,unsigned(u()*1e9),false});
        if(Wheel::decks_()){DeckPlan p;p.y=r.shape.ring+y+t;p.rin=w*.35+20;p.rout=w*q-20;p.hole=w*.35;p.seed=m.body.back().seed;const double w_=chance(p.seed,901)*1.5707963;p.c=std::cos(w_);p.s=std::sin(w_);deckPlans().push_back(std::move(p));m.body.back().plan=int(deckPlans().size());}}
    // THE WORKS ON THE GREAT PLATES AT THE RING'S HUB: long halls with a raised middle, tall stores, round stores in rows; between them the town blocks, avenues and rail yards of the plan. They keep clear of every cable, shaft and spoke that comes through.
    if(Wheel::decks_())for(const DeckPlan& p:deckPlans()){if(p.rout<=5000||p.sort==1)continue;std::vector<Body> pass;for(const Body& b:m.body)if((b.lies?std::abs(b.lift-p.y)<b.r0+260:b.y0<p.y+260&&b.y1>p.y+4)&&!(b.b0>0&&b.r0>p.rin))pass.push_back(b);
        struct Lot{double u,v,hu,hv;};std::vector<Lot> lot;Dice e{p.seed*31u+7u};for(int tries=0,n=0;tries<900&&n<74;++tries){const double a=e.in(0,6.2832),r=std::sqrt(e.in(p.rin*p.rin,p.rout*p.rout));const bool along=e()<.5;const int sort=e()<.55?0:e()<.55?1:2;const double L=sort==0?e.in(150,290):sort==1?e.in(60,110):e.in(150,230),W=sort==0?e.in(56,96):sort==1?e.in(50,80):52;
            const Lot q{r*std::cos(a),r*std::sin(a),along?L:W,along?W:L};const double far_=std::hypot(std::abs(q.u)+q.hu,std::abs(q.v)+q.hv),near_=std::hypot(std::max(0.,std::abs(q.u)-q.hu),std::max(0.,std::abs(q.v)-q.hv));if(far_>p.rout-60||near_<p.rin+60)continue;bool ok=true;for(const Lot& o:lot)if(std::abs(o.u-q.u)<o.hu+q.hu+46&&std::abs(o.v-q.v)<o.hv+q.hv+46){ok=false;break;}if(!ok)continue;
            const auto world=[&](double du,double dv){return std::array<double,2>{(q.u+du)*p.c-(q.v+dv)*p.s,(q.u+du)*p.s+(q.v+dv)*p.c};};const auto mid=world(0,0);const double round_=std::hypot(q.hu,q.hv);
            for(const Body& b:pass){double d_;if(b.lies){const double t=std::clamp(mid[0]*b.c+mid[1]*b.s,b.y0,b.y1);d_=std::hypot(mid[0]-t*b.c,mid[1]-t*b.s);}else{const double t=std::clamp((p.y-b.y0)/std::max(1.,b.y1-b.y0),0.,1.);d_=std::hypot(mid[0]-b.x0-(b.x1-b.x0)*t,mid[1]-b.z0-(b.z1-b.z0)*t);}if(d_<round_+std::max(b.r0,b.r1)+40){ok=false;break;}}if(!ok)continue;lot.push_back(q);++n;const unsigned who=unsigned(e()*1e9);
            const auto hall=[&](double du,double dv,double hu,double hv,double y0,double y1,unsigned id){const auto at_=world(du,dv);m.body.push_back({p.y+y0,p.y+y1,at_[0],at_[1],at_[0],at_[1],std::hypot(hu,hv),std::hypot(hu,hv),0,0,Tower,id,false,p.c,p.s,false,0,0,0u,0.,1.,std::atan2(hv,hu)});};
            if(sort==0){const double h=e.in(30,58);hall(0,0,q.hu,q.hv,0,h,who);const double k=e.in(.25,.5);hall(0,0,along?q.hu*.94:q.hu*k,along?q.hv*k:q.hv*.94,h,h+e.in(9,20),who+1);if(e()<.5)hall(along?q.hu*.7:0,along?0:q.hv*.7,along?q.hu*.14:q.hu*.8,along?q.hv*.8:q.hv*.14,h,h+e.in(24,60),who+2);}
            else if(sort==1){const double h=e.in(90,190);hall(0,0,q.hu,q.hv,0,h*.55,who);hall(0,0,q.hu*.78,q.hv*.78,h*.55,h,who+1);}
            else for(int k=0;k<4;++k){const double t=((k+.5)/4*2-1)*(L-6);const auto at_=world(along?t:0,along?0:t);const double r_=std::min(48.,L/4-5),h=e.in(46,88);m.body.push_back({p.y,p.y+h,at_[0],at_[1],at_[0],at_[1],r_,r_,0,0,House,who,false});m.body.push_back({p.y+h,p.y+h+6,at_[0],at_[1],at_[0],at_[1],r_*.8,r_*.55,0,0,House,who,false});}}
        std::fprintf(stderr,"PERI_CIV_CABLE works on the plate at %.0f m: %zu\n",p.y,lot.size());}
    if(Wheel::decks_())fillDecks(m);
    if(havens_()&&std::getenv("PERI_CIV_CABLE_TELL"))for(const Berth& q:berths())std::fprintf(stderr,"PERI_CIV_CABLE berth %.0f %.0f %.0f heading %.3f length %.0f room %.0f\n",q.x,q.y,q.z,q.heading,q.length,q.room);
    std::fprintf(stderr,"PERI_CIV_CABLE: %zu bodies, %zu strands, %zu stations, %d inhabited groups, %.1f MB\n",m.body.size(),size_t(strands),at.size(),groups,m.body.size()*sizeof(Body)/1e6);hangWorks(m,r,at);return m;
}
struct Hit {double t,alpha;P3 n,at;double along,arc,foot,round;const Body* b;bool cap,bore,deck=false;float dock=0,roof=0,set=0;unsigned char kind=0,part=0;float fine=0,recess=0,sky=1;bool rib=false;bool mesh=false;};      // kind: how the front is built (0: plain); part 1: the back of a recess, 2: its side, sill or lintel; fine: how much of the real depth is there; recess: metres behind the front      // set: metres behind the front; dock: inside a great bay of the wall, 1..2 by the bay's own number; roof: metres below its ceiling
inline double overlap(double q,double r,double w){return std::clamp((std::min(q+w/2,r)-std::max(q-w/2,-r))/w,0.,1.);}
// Where a ray is inside a cone |m + w t| < r0 + rr t: from a to e.
inline bool within(double ww,double mw,double m0,double r0,double rr,double& a,double& e){
    const double A=ww-rr*rr,B=mw-r0*rr,C=m0-r0*r0;
    if(std::abs(A)<1e-16){if(std::abs(B)<1e-30)return false;const double q=-C/(2*B);if(B>0)a=-1e30,e=q;else a=q,e=1e30;return true;}
    const double D=B*B-A*C;if(D<0){if(A>0)return false;a=-1e30;e=1e30;return true;}
    const double s=std::sqrt(D);double p=(-B-s)/A,q=(-B+s)/A;if(p>q)std::swap(p,q);
    if(A>0)a=p,e=q;else if(rr<0)a=-1e30,e=p;else a=q,e=1e30;           // steeper than the cone's own side: open towards its wide end
    return true;
}
// OPEN DECKS of a storey block: covered halls, 150 to 800 m along the rim, cut in from the outside behind a floor and a roof. Real openings: rays go in, meet the floor, the ceiling, the back wall or an end wall, or leave again.
// They close smoothly where a pixel is no longer smaller than they are.
struct Notch {double mid,half,in;};
inline bool notch(const Body& b,double angle,double R,double foot,Notch& n){
    const int N=std::max(3,int(std::lround(2*pi*R/2100)));const double step=2*pi/N;const int k=int(std::floor((angle+pi)/step));const unsigned c=unsigned(((k%N)+N)%N);if(chance(b.open,c,1)>.5)return false;
    const double size=150+650*std::pow(chance(b.open,c,2),2.),q=std::clamp(1.5-foot/(.25*size),0.,1.);if(!(q>0))return false;n.half=.5*size*q/R;n.mid=-pi+(c+.3+.4*chance(b.open,c,3))*step;
    if(std::abs(std::remainder(angle-n.mid,2*pi))>=n.half)return false;const double r=std::min(b.r0,b.r1),in=std::max(b.b0,b.b1);n.in=in+(r-in)*(.45+.4*chance(b.open,c,4));return r-n.in>4;
}
// THE WALLS STAND IN AND OUT. The rim of a storey block or a clamp ring is cut into houses 60 to 260 m wide and rows some 60 m high; each stands back by its own depth, between ribs and under ledges that reach the full radius.
// Real depth: rays walk from field to field, so ledges and ribs throw shadows on the walls. The depth shrinks to nothing where a pixel is no longer smaller than it.
inline bool fronts(){static const bool q=[]{const char* e=std::getenv("PERI_CIV_CABLE_FRONTS");return !(e&&*e=='0');}();return q;}
struct Relief {double R,lo,H,q;int rows,N;unsigned seed;double most,Q=0,big=0,fine=0;};      // q, most: houses, up to 46 m deep; Q, big: bays and arcades several floors high, up to 260 m deep, kept while a pixel can still tell them apart
inline bool relief(const Body& b,double foot,Relief& f){
    if(b.lies||b.chain||!(b.b0>0)||!(b.style==House||b.style==Hub))return false;const double R=std::max(b.r0,b.r1),H=b.y1-b.y0,room=std::min(b.r0,b.r1)-std::max(b.b0,b.b1);
    f.q=std::clamp(1.6-foot/9,0.,1.);f.big=std::min({260.,.55*room,30+.55*H});f.Q=H>=100?std::clamp(1.7-foot/std::max(6.,f.big*.28),0.,1.):0.;if(!(f.q>0||f.Q>0)||R<400||room<20)return false;f.R=R;f.lo=b.y0;f.H=H;f.rows=std::max(1,int(std::lround(H/60)));f.N=std::max(6,int(std::lround(2*pi*R/64)));f.seed=b.seed;f.most=std::min(H<60?9.:46.,.42*room);{const double q=std::clamp(1.6-foot/1.1,0.,1.);f.fine=fronts()?q*q*(3-2*q):0;}return true;
}
// One field of the wall: its edges as angles and heights, and how far it stands back.
struct Field {double a0,a1,y0,y1,in;float dock=0,roof=0;unsigned char kind=0,part=0;float recess=0,sky=1;};      // sky: how much of the outside a point in a recess sees
// FRONTS WITH REAL DEPTH. A wall is ribbons of glass between parapets (1), loggias (2), tall piers (3) or plant bays between ribs (4); the back wall of a dock carries galleries (5). Period, start and width of the opening along the wall; the same up the wall; depth. All in metres,
// on the same grid as the rooms, so the glass stands in the back of the recess. PERI_CIV_CABLE_FRONTS=0: painted only.
static constexpr double front_[6][7]={{1,0,1,1,0,1,0},{19.2,-.5,18,4,-.25,2.35,.8},{6.4,-.4,5.6,4,-.25,3.2,2},{12.8,-.6,10.2,12,-.4,10.8,1.6},{16,-.6,12.3,12,-.4,10.8,1.1},{26,1.2,23.6,9,0,7.6,3}};
struct Cell {double x0,x1,y0,y1,in;};
inline Cell frontAt(const Relief& f,const Field& g,double angle,double y){
    const double x=angle*f.R,m=1;Cell c{g.a0*f.R,g.a1*f.R,g.y0,g.y1,0};
    if(x-c.x0<m){c.x1=c.x0+m;return c;}if(c.x1-x<m){c.x0=c.x1-m;return c;}if(y-c.y0<m){c.y1=c.y0+m;return c;}if(c.y1-y<m){c.y0=c.y1-m;return c;}
    c.x0+=m;c.x1-=m;c.y0+=m;c.y1-=m;const double* t=front_[g.kind];const double ax=std::remainder(angle+2*pi*chance(f.seed,191),2*pi)*f.R,off=ax-x;
    const double k=std::floor((ax-t[1])/t[0]),s=k*t[0]+t[1]-off,u=x-s;if(u>=t[2]){c.x0=std::max(c.x0,s+t[2]);c.x1=std::min(c.x1,s+t[0]);return c;}c.x0=std::max(c.x0,s);c.x1=std::min(c.x1,s+t[2]);
    const double j=std::floor((y-t[4])/t[3]),q=j*t[3]+t[4];if(y-q>=t[5]){c.y0=std::max(c.y0,q+t[5]);c.y1=std::min(c.y1,q+t[3]);return c;}c.y0=std::max(c.y0,q);c.y1=std::min(c.y1,q+t[5]);c.in=t[6]*f.fine;return c;
}
inline unsigned char builtAs(double q){return q<.28?1:q<.58?2:q<.80?3:4;}
inline Field fieldAt(const Relief& f,double angle,double y){
    Field g;const double step=2*pi/f.N,row=f.H/f.rows;int i=std::clamp(int(std::floor((y-f.lo)/row)),0,f.rows-1);const double yr=y-f.lo-i*row,ledge=std::min(2.2,.08*row);
    double u=(angle+pi)/step;int k=int(std::floor(u));k=((k%f.N)+f.N)%f.N;
    // QUARTERS of 1.5 km and two or three rows, each of one kind. Quiet: one plain wall, its joints on the floors, broken only by a few gates as high as the quarter where ships and lifts go in. Colonnade: open floors, the wall far behind a row of pillars. The rest: single houses.
    if(f.N>=72&&f.rows>=2&&f.H>=100){const int wide=24,Q=k/wide,q0=Q*wide,q1=std::min(f.N,q0+wide),band=2+int(chance(f.seed+641,7)*1.999),B=i/band,r0=B*band,r1=std::min(f.rows,r0+band);const double kind=chance(f.seed+631,unsigned(Q),unsigned(B));
        const auto edge=[&](int c){return -pi+c*step;};const double top_=f.lo+f.H;
        const double sill=std::min(5.,.05*row);const auto quiet=[&](double back){const auto gate=[&](int c){return chance(f.seed+643,unsigned(c),unsigned(B))<.05;};g.y0=f.lo+r0*row;g.y1=std::min(top_,f.lo+r1*row);
            if(y>g.y1-sill){g.y0=g.y1-sill;g.a0=edge(q0);g.a1=edge(q1);g.in=0;return;}g.y1-=sill;
            if(gate(k)){g.kind=5;g.a0=edge(k);g.a1=edge(k+1);g.in=std::min(f.big,back+.8*f.big)*f.Q;g.dock=float(1+chance(f.seed+645,unsigned(k),unsigned(B)));g.roof=float(g.y1);return;}
            int a=k,e=k+1;while(a>q0&&!gate(a-1))--a;while(e<q1&&!gate(e))++e;g.a0=edge(a);g.a1=edge(e);g.in=back*f.q;g.kind=builtAs(chance(f.seed+733,unsigned(Q),unsigned(B)));};
        if(kind<.30){quiet((chance(f.seed+647,unsigned(Q),unsigned(B))<.5?.04:.30)*f.most);return g;}
        // DOCKS: bays of 130 to 450 m, as high as the quarter, their back wall up to 260 m behind the front, between piers of one house's width; ships and lifts go in under a heavy lintel.
        if(kind<.62){const auto pier=[&](int c){const int o=c-q0;if(o==0||o==wide-1)return true;int at_=0;for(int e=0;at_<o;++e){at_+=3+int(chance(f.seed+651,unsigned(Q*31+B),unsigned(e))*5.99);if(at_==o)return true;}return false;};
            g.y0=f.lo+r0*row;g.y1=std::min(top_,f.lo+r1*row);const double lintel=std::max(sill,(.05+.10*chance(f.seed+653,unsigned(Q),unsigned(B)))*(g.y1-g.y0));
            if(y>g.y1-lintel){g.y0=g.y1-lintel;g.a0=edge(q0);g.a1=edge(q1);g.in=0;return g;}g.y1-=lintel;
            if(pier(k)){g.a0=edge(k);g.a1=edge(k+1);g.in=.10*f.most*f.q;return g;}
            int a=k,e=k+1;while(!pier(a-1))--a;while(!pier(e))++e;g.a0=edge(a);g.a1=edge(e);const double z=chance(f.seed+655,unsigned(a),unsigned(B));g.kind=5;g.in=(.45+.55*z)*f.big*f.Q;g.dock=float(1+z);g.roof=float(g.y1);return g;}
        // ARCADES: open floors two rows high round a street, the wall far behind a row of stout pillars.
        if(kind<.80){const double slab=std::min(7.,.10*row),pillar=std::min(.22*step,14/f.R),here=-pi+(std::clamp(u-std::floor(u),0.,1.)+k)*step,y1_=std::min(top_,f.lo+r1*row);
            if(y>y1_-slab){g.y0=y1_-slab;g.y1=y1_;g.a0=edge(q0);g.a1=edge(q1);g.in=0;return g;}
            g.y0=f.lo+r0*row;g.y1=y1_-slab;if(here<edge(k)+pillar){g.a0=edge(k);g.a1=g.a0+pillar;g.in=std::min(2.,.1*f.most)*f.q;return g;}
            g.a0=edge(k)+pillar;g.a1=edge(k+1);g.kind=5;g.in=std::min(f.big*.6,90.)*f.Q;g.dock=float(1+chance(f.seed+657,unsigned(k/6),unsigned(B)));g.roof=float(g.y1);return g;}
        if(!(f.q>0)){g.y0=f.lo+r0*row;g.y1=std::min(top_,f.lo+r1*row);g.a0=edge(q0);g.a1=edge(q1);g.in=0;return g;}}
    // Neighbours of 64 m join to one house, up to four of them.
    const auto starts=[&](int c,int w){c=((c%f.N)+f.N)%f.N;return c%4==0||chance(f.seed+601,unsigned(c),unsigned(w))<.42;};
    // Two rows out of three belong to one house, so that some stand through several storeys.
    int w=i;while(w%3&&chance(f.seed+607,unsigned(w),unsigned(k/16))<.55)--w;
    int a=k,e=k+1;for(int j=0;j<3&&!starts(a,w);++j)--a;for(int j=0;j<3&&!starts(e,w);++j)++e;
    const double q=chance(f.seed+613,unsigned(((a%f.N)+f.N)%f.N),unsigned(w)),deep=(q<.24?.05:q<.50?.16:q<.74?.36:q<.91?.65:1.)*f.most;
    const double base=-pi+a*step,top=-pi+e*step,rib=std::min(.12*step,2.6/f.R),here=-pi+(std::clamp(u-std::floor(u),0.,1.)+k)*step;
    if(here<base+rib){g.a0=base-rib*0;g.a1=base+rib;g.y0=f.lo+i*row;g.y1=g.y0+row;g.in=chance(f.seed+617,unsigned(((a%f.N)+f.N)%f.N),3)<.4?0.:std::min(deep*.6,3.);g.in*=f.q;return g;}
    g.a0=base+rib;g.a1=top;
    if(yr<ledge){g.y0=f.lo+i*row;g.y1=g.y0+ledge;g.in=chance(f.seed+619,unsigned(((a%f.N)+f.N)%f.N),unsigned(i))<.55?std::max(0.,deep-9):deep;}
    else{g.y0=f.lo+i*row+ledge;g.y1=f.lo+(i+1)*row;g.in=deep;g.kind=builtAs(chance(f.seed+733,unsigned(((a%f.N)+f.N)%f.N),unsigned(w)));}
    if(i==f.rows-1&&f.lo+f.H-y<ledge){g.kind=0;g.y0=f.lo+f.H-ledge;g.y1=f.lo+f.H;g.in=0;}else if(i==f.rows-1)g.y1=std::min(g.y1,f.lo+f.H-ledge);
    g.in*=f.q;return g;
}
// Walks from t0 (on or inside the rim's outer face) to the first real wall. how: 1 the wall of a field, 2 a side wall, 3 a ledge or the underside of one; 0: the ray leaves again.
// m, w: the ray in the block's own level plane, y, dy: its height; ro, ry: the outer radius along the ray.
inline int walk(const Relief& f,double mx,double mz,double wx,double wz,double oy,double dy,double ro,double ry,double t0,double far,double& t,double& turn,Field& seen){
    const double ww=wx*wx+wz*wz,mw=mx*wx+mz*wz,m0=mx*mx+mz*mz,nudge=1e-4;t=t0;double a,e;
    bool within_=false;      // inside a recess of the front
    for(int go=0;go<140;++go){
        const double q=t+nudge,x=mx+wx*q,z=mz+wz*q,y=oy+dy*q,l=len_(x,z),R=ro+ry*q;if(l>=R+1e-3||y<=f.lo||y>=f.lo+f.H||t>=far)return 0;
        const double angle=std::atan2(z,x);const Field g=fieldAt(f,angle,y);seen=g;const double base=R-g.in;const bool fine=f.fine>0&&g.kind;
        if(!within_&&l<base-1e-3){if(!fine)return go?-1:-2;within_=true;}
        if(within_){
            if(!fine)return go?-1:-2;const Cell c=frontAt(f,g,angle,y);if(!(c.in>1e-9)||l<base-c.in-2e-3)return go?-1:-2;
            double next=1e30;int how=0;if(within(ww,mw,m0,ro-g.in,ry,a,e)&&e>=t)next=e;
            if(within(ww,mw,m0,ro-g.in-c.in,ry,a,e)&&a>=t-1e-3&&a<next){next=std::max(a,t);how=1;}
            if(std::abs(dy)>1e-12){const double p=((dy>0?c.y1:c.y0)-oy)/dy;if(p<next){next=std::max(p,t);how=3;}}
            for(int k:{0,1}){const double w_=(k?c.x1:c.x0)/f.R,c_=std::cos(w_),s_=std::sin(w_),v=wz*c_-wx*s_;if((k?1:-1)*v<=1e-15)continue;const double p=-(mz*c_-mx*s_)/v;if(p>=t-1e-6&&p<next&&(mx+wx*p)*c_+(mz+wz*p)*s_>0){next=std::max(p,t);how=2;turn=w_;}}
            if(next>=far)return 0;t=next;seen.recess=float(c.in);seen.part=how==1?1:2;
            {const double p_=t,x_=mx+wx*p_,z_=mz+wz*p_,y_=oy+dy*p_,an=std::atan2(z_,x_),deep=how==1?c.in:std::clamp(ro+ry*p_-g.in-len_(x_,z_),.05,std::max(.05,c.in)),u0=std::max(.02,an*f.R-c.x0),u1=std::max(.02,c.x1-an*f.R),v0=std::max(.02,y_-c.y0),v1=std::max(.02,c.y1-y_);
            const auto free_=[&](double e){return e/std::sqrt(e*e+deep*deep);};seen.sky=float(std::clamp(how==1?.5*(free_(v1)+.35*free_(v0)+.15+.5*(free_(u0)+free_(u1)))*1.0:.55*std::exp(-deep/2.2),.08,1.));}      // the front half of the sky, cut by lintel, sill and cheeks at this depth
            if(how==1)return 1;
            if(how==0){if(g.in<=1e-9)return 0;within_=false;continue;}
            const double p=t+nudge*2,xx=mx+wx*p,zz=mz+wz*p,yy=oy+dy*p,l2=len_(xx,zz);if(yy<=f.lo||yy>=f.lo+f.H)return 0;
            const double a2=std::atan2(zz,xx);const Field n=fieldAt(f,a2,yy);const double b2=ro+ry*p-n.in;if(l2<b2-(n.kind?frontAt(f,n,a2,yy).in:0.)-1e-3)return how;within_=l2<b2-1e-3;continue;
        }
        double next=1e30;int how=0;
        if(within(ww,mw,m0,ro,ry,a,e)&&e>=t)next=e;
        if(g.in<=1e-9){if(fine&&frontAt(f,g,angle,y).in>1e-9){within_=true;continue;}return 1;}
        if(within(ww,mw,m0,ro-g.in,ry,a,e)&&a>=t-1e-3&&a<next){next=std::max(a,t);how=1;}
        if(std::abs(dy)>1e-12){const double p=((dy>0?g.y1:g.y0)-oy)/dy;if(p<next){next=std::max(p,t);how=3;}}
        for(int k:{0,1}){const double c_=std::cos(k?g.a1:g.a0),s_=std::sin(k?g.a1:g.a0),v=wz*c_-wx*s_;if((k?1:-1)*v<=1e-15)continue;const double p=-(mz*c_-mx*s_)/v;if(p>=t-1e-6&&p<next&&(mx+wx*p)*c_+(mz+wz*p)*s_>0){next=std::max(p,t);how=2;turn=k?g.a1:g.a0;}}
        if(next>=far)return 0;t=next;if(how==0)return 0;if(how==1){if(fine&&frontAt(f,g,std::atan2(mz+wz*(t+nudge),mx+wx*(t+nudge)),oy+dy*(t+nudge)).in>1e-9){within_=true;continue;}return 1;}
        // On the border: does the neighbour stand further out here?
        const double p=t+nudge*2,xx=mx+wx*p,zz=mz+wz*p,yy=oy+dy*p;if(yy<=f.lo||yy>=f.lo+f.H)return 0;
        const Field n=fieldAt(f,std::atan2(zz,xx),yy);if(len_(xx,zz)<ro+ry*p-n.in-1e-3)return how;
    }
    return -1;
}
inline double near(double w,double size);
inline double stripe(double s,double period,double on,double w);
// THE BLOCKS OF A DECK. The ray walks through the grid from block to block; each asks the real houses. Down to a pixel of 4 m they stand alone, up to 8 m they give way to the same blocks seen from above, painted on the deck.
inline thread_local double deckNow=0;      // the clock of the picture being drawn
struct DeckSeen {const Wheel::DeckPiece* piece=nullptr;int i=0,j=0,turn=0,beside=0;P local,ln;};
inline void quarterTurn(int t,double& x,double& z){for(;t>0;--t){const double q=x;x=-z;z=q;}}
inline bool blockHit(const DeckPlan& p,P3 o,P3 d,double from,double far,civ::Found& out,DeckSeen& seen){
    const Wheel& w=great();const double y0=p.y-.4,y1=p.y+90;double a=from,e=far;if(std::abs(d.y)<1e-12){if(o.y<y0||o.y>y1)return false;}else{double q=(y0-o.y)/d.y,z=(y1-o.y)/d.y;if(q>z)std::swap(q,z);a=std::max(a,q);e=std::min(e,z);}if(!(a<e))return false;
    double ou,ov,du,dv;p.pos(o.x,o.z,ou,ov);p.to(d.x,d.z,du,dv);const double A=du*du+dv*dv,B=ou*du+ov*dv,R=p.rout;if(A>1e-18){const double D=B*B-A*(ou*ou+ov*ov-R*R);if(D<=0)return false;const double q=std::sqrt(D);a=std::max(a,(-B-q)/A);e=std::min(e,(-B+q)/A);if(!(a<e))return false;}else if(ou*ou+ov*ov>R*R)return false;
    int i=p.index(0,ou+du*(a+1e-7)),j=p.index(1,ov+dv*(a+1e-7));const int si=du>0?1:-1,sj=dv>0?1:-1;
    const auto edge=[&](int w_,int k,int s_,double o_,double d_){k+=s_>0?1:0;return std::abs(d_)<1e-12||k<0||k>=int(p.line[w_].size())?1e30:(p.line[w_][size_t(k)]-o_)/d_;};double tu=edge(0,i,si,ou,du),tv=edge(1,j,sj,ov,dv),t=a;
    for(int step=0;step<400&&t<e;++step){const double next=std::min(tu,tv);if(const int c=p.at(i,j)){const int block=(c-1)>>2,turn=(c-1)&3;double x=ou-p.middle(0,i),z=ov-p.middle(1,j),dx=du,dz=dv;quarterTurn(turn,x,z);quarterTurn(turn,dx,dz);civ::Found f;f.t=std::min(e,next+.02);const auto& piece=w.deckPiece[size_t(block)];
            const int use=Wheel::deckUse[block];bool got=w.kit.lib.f.trace(piece.part,{x,o.y-p.y-.05,z},{dx,d.y,dz},std::max(from,t-.02),f);
            // The cars: every 72 m of a direction has its own group, and the groups move on with the clock.
            if((use==7||use==8)&&o.y+d.y*(d.y<0?std::min(e,next):std::max(a,t))<p.y+5)for(int axis:{0,1}){if(axis?!p.broad(0,i):!p.broad(1,j))continue;for(int g:{-1,1}){const double ru=axis?ou-p.middle(0,i):ou,rv=axis?ov:ov-p.middle(1,j);const double X=g*(axis?rv:ru)-13.5*deckNow,Z=axis?-g*ru:g*rv,DX=g*(axis?dv:du),DZ=axis?-g*du:g*dv;const double q0=X+DX*t,q1=X+DX*std::min(next,e);const long k0=long(std::floor((std::min(q0,q1)+36)/72)),k1=std::min(k0+2,long(std::floor((std::max(q0,q1)+36)/72)));
                for(long k=k0;k<=k1;++k){const double pick=chance(p.seed+unsigned(g+2)*77u,unsigned(k+100000),unsigned(axis?i:j)*2u+unsigned(axis));if(pick>.86)continue;civ::Found c_=f;if(!w.kit.lib.f.trace(w.trafficPart[size_t(pick/.86*3.999)],{X-72.*double(k),o.y-p.y-.05,Z},{DX,d.y,DZ},std::max(from,t-.02),c_)||c_.t>=f.t)continue;
                    const auto into=[&](P m){double u_=axis?-g*m.z:g*m.x,v_=axis?g*m.x:g*m.z;quarterTurn(turn,u_,v_);return P{u_,m.y,v_};};c_.n=into(c_.n);for(P& m:c_.ax)m=into(m);f=c_;got=true;}}}
            if(got){out=f;seen.piece=&piece;seen.i=i;seen.j=j;seen.turn=turn;seen.beside=0;for(int k=0;k<4;++k){double x_=std::sin(k*pi/2),z_=std::cos(k*pi/2);quarterTurn((4-turn)&3,x_,z_);if(const int nb=p.at(i+int(std::lround(x_)),j+int(std::lround(z_)));nb&&use<7&&Wheel::deckUse[(nb-1)>>2]<7)seen.beside|=1<<k;}seen.local={x+dx*f.t,o.y-p.y-.05+d.y*f.t,z+dz*f.t};seen.ln=f.n.unit();
                const auto back=[&](P q){double x_=q.x,z_=q.z;quarterTurn((4-turn)&3,x_,z_);return P{x_*p.c-z_*p.s,q.y,x_*p.s+z_*p.c};};out.n=back(f.n);for(P& q:out.ax)q=back(q);return true;}}
        t=next;if(tu<tv){i+=si;tu=edge(0,i,si,ou,du);}else{j+=sj;tv=edge(1,j,sj,ov,dv);}if(i<0||j<0||i>=p.n||j>=p.n)break;}
    return false;
}
#include "civ-cable-hung.hpp"
// THE SAMPLES OF ONE PIXEL: the same eight or four places as with whole looks, no two in one row or column.
struct SubRays {P3 d,a,b;explicit SubRays(P3 d_):d(d_){a=(std::abs(d.y)<.9?P3{-d.z,0,d.x}:P3{0,d.z,-d.y}).unit();b=P3{d.y*a.z-d.z*a.y,d.z*a.x-d.x*a.z,d.x*a.y-d.y*a.x};}
    P3 at(int k,int n,double pixel)const{static constexpr double X[8]={-.4375,-.3125,-.1875,-.0625,.0625,.1875,.3125,.4375},Y[8]={-.0625,.3125,-.3125,.1875,-.4375,.4375,-.1875,.0625},x[4]={-.375,.125,-.125,.375},y[4]={-.125,-.375,.375,.125};return (d+a*((n==8?X[k]:x[k&3])*pixel)+b*((n==8?Y[k]:y[k&3])*pixel)).unit();}};
inline thread_local bool worksSingle=false;inline thread_local int worksSkip=-1;      // a shadow ray looks once; and it leaves out the works of the strand whose own shadows are already taken
inline int worksLooks(const Body& b,P3 o,P3 d,double pixel);
inline constexpr int eightOrder[8]={0,7,4,5,1,2,3,6};      // the four that lie farthest out come first
// What the samples of a pixel found is kept until it is coloured. Only the last pixels: whoever does not find it looks again and gets the same.
struct WorkSamples {const Body* b=nullptr;double t=0;P3 d{0,0,0};unsigned mask=0;civ::Found f[8];DeckSeen seen[8];};
struct SampleStore {std::vector<WorkSamples> at=std::vector<WorkSamples>(48);int n=0;WorkSamples& next(){n=(n+1)%48;return at[size_t(n)];}const WorkSamples* find(const Body* b,double t,const P3& d)const{for(int i=0;i<48;++i){const auto& q=at[size_t((n-i+48)%48)];if(q.b==b&&q.t==t&&q.d.x==d.x&&q.d.y==d.y&&q.d.z==d.z)return &q;}return nullptr;}};
inline SampleStore& workSamples(){static thread_local SampleStore s;return s;}
inline double fadeOf(){static const double q=[]{const char* e=std::getenv("PERI_CIV_CABLE_DECKFADE");return e?std::atof(e):1.;}();return q;}      // for checks only: where stored picture and real houses change over
inline thread_local double deckWide=1;      // 2 while a pixel is looked at with four rays of half its width: where real houses and stored picture change over hangs on the pixel, not on the ray
inline double blockShare(double foot){foot*=deckWide/fadeOf();const double t=std::clamp((8-foot)/4,0.,1.);return t*t*(3-2*t);}
// THE MEANS OF A BLOCK. Seen from afar a block of the deck is as bright as its real houses are together: rays go through the real block, with blocks of its own kind all round it, at eight slants, and what they meet is
// added up: colour, lamplight on what lies flat and on walls, and windows. Made once, with the first look; nothing here is set by hand.
struct DeckMean {std::array<double,3> flat{},wall{},lampFlat{},lampWall{},pane{},deep{},beside{},bulb{};};      // beside: what the posts across all four streets give; bulb: the lamps themselves, light towards the eye per square metre of the plane; deep: what lies in corners, colour times the part of the sky that is hidden there
inline constexpr std::array<double,8> deckSlant{.03,.07,.13,.22,.36,.55,.78,.98};
inline const DeckMean& deckMeans(int piece,int slant);
// THE SUN ON A STORED TOWN (PERI_CIV_CABLE_TOWNSUN=1). What the real houses send back of a sun at height sunSlant to an eye at deckSlant, their own shadows and those of the next blocks counted: colour times cosine times what
// is not shaded, as mean over all sides (first three) and how much more it is with the sun behind the eye (last three, times the cosine of the angle between the two in plan).
inline constexpr std::array<double,8> sunSlant{.02,.06,.13,.24,.40,.60,.82,.99};
using DeckSun=std::array<std::array<float,6>,sunSlant.size()>;
inline bool townSun(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_CABLE_TOWNSUN");return e&&*e=='1';}();return on;}
inline const DeckSun& deckSuns(int piece,int slant);
inline DeckMean deckMean(int piece,double c){size_t k=0;while(k+2<deckSlant.size()&&c>deckSlant[k+1])++k;const double f=std::clamp((c-deckSlant[k])/(deckSlant[k+1]-deckSlant[k]),0.,1.);const DeckMean &a=deckMeans(piece,int(k)),&b=deckMeans(piece,int(k+1));DeckMean m;
    for(size_t g=0;g<3;++g){const auto mix_=[&](const std::array<double,3>& x,const std::array<double,3>& y){return x[g]*(1-f)+y[g]*f;};m.flat[g]=mix_(a.flat,b.flat);m.wall[g]=mix_(a.wall,b.wall);m.lampFlat[g]=mix_(a.lampFlat,b.lampFlat);m.lampWall[g]=mix_(a.lampWall,b.lampWall);m.pane[g]=mix_(a.pane,b.pane);m.deep[g]=mix_(a.deep,b.deep);m.beside[g]=mix_(a.beside,b.beside);m.bulb[g]=mix_(a.bulb,b.bulb);}return m;}
using DeckBulb=std::array<std::array<float,3>,deckSlant.size()>;inline const std::vector<DeckBulb>& deckBulbs(int piece);      // each lamp of a block: its light towards the eye at every slant, times the square metre
inline std::array<double,4> deckMapMean(int piece);      // the stored picture's own mean: colour, and lamplight times colour
inline P3 deckSunny(const DeckPlan& p,double x,double z,double wide,double c_,P3 d,P3 sun){
    const Wheel& w=great();double u,v;p.pos(x,z,u,v);const int N=wide>150?4:wide>20?2:1;size_t k=0,g=0;while(k+2<deckSlant.size()&&c_>deckSlant[k+1])++k;while(g+2<sunSlant.size()&&sun.y>sunSlant[g+1])++g;const double f=std::clamp((c_-deckSlant[k])/(deckSlant[k+1]-deckSlant[k]),0.,1.),t=std::clamp((sun.y-sunSlant[g])/(sunSlant[g+1]-sunSlant[g]),0.,1.);
    const double low=std::min(1.,sun.y/sunSlant[0]),l1=len_(d.x,d.z),l2=len_(sun.x,sun.z),turn=l1>1e-6&&l2>1e-6?-(d.x*sun.x+d.z*sun.z)/(l1*l2):0;P3 all{0,0,0};
    for(int b=0;b<N;++b)for(int a=0;a<N;++a){const double q=u+((a+.5)/N-.5)*wide,r=v+((b+.5)/N-.5)*wide;const int i=p.index(0,q),j=p.index(1,r);std::array<double,3> e{.27*sun.y,.255*sun.y,.235*sun.y};
        if(const int c=p.at(i,j)){const int block=(c-1)>>2;double lx=q-p.middle(0,i),lz=r-p.middle(1,j);quarterTurn((c-1)&3,lx,lz);const auto m=w.deckPiece[size_t(block)].map.look(lx/DeckPlan::size+.5,lz/DeckPlan::size+.5,wide/N/.75);const DeckMean mean=deckMean(block,c_);const auto all_=deckMapMean(block);const auto &A=deckSuns(block,int(k)),&B=deckSuns(block,int(k+1));
            for(size_t n=0;n<3;++n){const auto at=[&](size_t h){return (A[g][h]*(1-t)+A[g+1][h]*t)*(1-f)+(B[g][h]*(1-t)+B[g+1][h]*t)*f;};const double is=mean.wall[n]+mean.flat[n];e[n]=std::max(0.,at(n)+turn*at(n+3))*low*(mean.wall[n]+mean.flat[n]*m[n]/std::max(1e-3,all_[n]))/std::max(1e-4,is);}}
        all=all+P3{e[0],e[1],e[2]}*(1./(N*N));}
    return all;}
// What the deck wears from afar at a place of its plane: colour, lamplight, windows. The stored picture gives the pattern, the means of the block give how much there is. wide: metres a pixel covers there; c: how steeply one looks at it.
inline std::array<double,15> deckFace(const DeckPlan& p,double x,double z,double wide,double c_,P3 d_){
    const Wheel& w=great();double u,v;p.pos(x,z,u,v);std::array<double,15> s{};const int N=wide>150?4:wide>20?2:1;const double c1=std::max(.03,c_),across=wide*c1,near_=[&]{const double t=std::clamp((48-wide)/24,0.,1.);return t*t*(3-2*t);}();for(int b=0;b<N;++b)for(int a=0;a<N;++a){const double q=u+((a+.5)/N-.5)*wide,r=v+((b+.5)/N-.5)*wide;const int i=p.index(0,q),j=p.index(1,r);std::array<double,15> e{.27,.255,.235};
        if(const int c=p.at(i,j)){const int block=(c-1)>>2;double lx=q-p.middle(0,i),lz=r-p.middle(1,j);quarterTurn((c-1)&3,lx,lz);const auto m=w.deckPiece[size_t(block)].map.look(lx/DeckPlan::size+.5,lz/DeckPlan::size+.5,wide/N/.75);const DeckMean k=deckMean(block,c_);const double room_=Wheel::deckUse[block]<7?1:DeckPlan::size*DeckPlan::size/std::max(1.,double(p.line[0][size_t(i+1)]-p.line[0][size_t(i)])*(p.line[1][size_t(j+1)]-p.line[1][size_t(j)]));double next_=0;if(Wheel::deckUse[block]<7)for(const auto& n:{std::array<int,2>{1,0},{-1,0},{0,1},{0,-1}})if(const int nb=p.at(i+n[0],j+n[1]);nb&&Wheel::deckUse[(nb-1)>>2]<7)next_+=.25;const auto all_=deckMapMean(block);
            const double lamp_=m[3]*(m[0]+m[1]+m[2])/3/std::max(1e-6,all_[3]);for(size_t g=0;g<3;++g){e[g]=k.wall[g]+k.flat[g]*m[g]/std::max(1e-3,all_[g]);e[3+g]=k.lampWall[g]+k.lampFlat[g]*lamp_+k.beside[g]*next_+k.bulb[g]*room_/c1*(1-near_);e[6+g]=k.pane[g];e[9+g]=k.wall[g];e[12+g]=k.deep[g];}}
        else{const double k=near(wide*1.3,6.);const double joint=std::max(stripe(q,6,.03,wide),stripe(r,9,.02,wide));for(int g=0;g<3;++g)e[size_t(g)]*=1-.45*joint*k-.0125*(1-k);}
        for(size_t g=0;g<15;++g)s[g]+=e[g]/(N*N);}
    // THE LAMPS AS POINTS. From afar a town at night is its lamps. Each one shines into the pixels it stands before, with a tent two pixels wide, so its light is always the same and moves on without a jump; where a pixel holds a whole block they become the block's mean.
    if(near_>0){double eu,ev;p.to(d_.x,d_.z,eu,ev);const double l=std::hypot(eu,ev),lean=l/c1;if(l>1e-9){eu/=l;ev/=l;}else{eu=1;ev=0;}
        size_t k=0;while(k+2<deckSlant.size()&&c_>deckSlant[k+1])++k;const double f=std::clamp((c_-deckSlant[k])/(deckSlant[k+1]-deckSlant[k]),0.,1.);
        const double mu=u-eu*7*lean,mv=v-ev*7*lean,ru=wide*std::abs(eu)+across*std::abs(ev)+std::abs(eu)*5*lean,rv=wide*std::abs(ev)+across*std::abs(eu)+std::abs(ev)*5*lean;const int i0=p.index(0,mu-ru),i1=std::min(p.index(0,mu+ru),i0+4),j0=p.index(1,mv-rv),j1=std::min(p.index(1,mv+rv),j0+4);
        for(int j=j0;j<=j1;++j)for(int i=i0;i<=i1;++i)if(const int c=p.at(i,j)){const int block=(c-1)>>2;const auto& lamp=w.deckPiece[size_t(block)].lamp;const auto& bulb=deckBulbs(block);
            for(size_t n=0;n<lamp.size();++n){double X=lamp[n].at.x,Z=lamp[n].at.z;quarterTurn((5-c%4)&3,X,Z);X+=p.middle(0,i)-u+eu*lamp[n].at.y*lean;Z+=p.middle(1,j)-v+ev*lamp[n].at.y*lean;const double a=std::abs(X*eu+Z*ev)/wide,b=std::abs(Z*eu-X*ev)/across;if(a>=1||b>=1)continue;const double q=(1-a)*(1-b)/(wide*across)/c1*near_;for(size_t g=0;g<3;++g)s[3+g]+=q*(bulb[n][k][g]*(1-f)+bulb[n][k+1][g]*f);}}}
    return s;
}
// A house found on a deck is kept for the colouring, which would otherwise search for it once more. PERI_CIV_CABLE_KEEP=0: searched twice (only for comparing).
struct DeckKept {const Body* b=nullptr;double t=-1;civ::Found f;DeckSeen seen;};
struct DeckStore {int n=0;DeckKept at[3];const DeckKept* find(const Body* b,double t)const{for(int i=0;i<std::min(n,3);++i)if(at[i].b==b&&at[i].t==t)return at+i;return nullptr;}};
inline thread_local DeckStore* deckStore=nullptr;
struct DeckKeeping {DeckKeeping(DeckStore* s){static const bool on=[]{const char* e=std::getenv("PERI_CIV_CABLE_KEEP");return !(e&&*e=='0');}();s->n=0;deckStore=on?s:nullptr;}~DeckKeeping(){deckStore=nullptr;}};
inline thread_local Hanging* hanging=nullptr;
inline void hangsNear(const Body& b,P3 o,P3 d,double from,double pixel){if(b.work==worksSkip)return;const double H=b.y1-b.y0,cx=(b.x1-b.x0)/H,cz=(b.z1-b.z0)/H,k=o.y-b.y0,mx=o.x-b.x0-k*cx,mz=o.z-b.z0-k*cz,wx=d.x-cx*d.y,wz=d.z-cz*d.y,ww=wx*wx+wz*wz,mw=mx*wx+mz*wz;double t0=from,t1=1e30;
    if(ww>1e-18){const double tc=std::max(0.,-mw/ww),R=std::max(b.r0,b.r1)+workDeep+pixel*tc,D=mw*mw-ww*(mx*mx+mz*mz-R*R);if(D<=0)return;const double q=std::sqrt(D);t0=std::max(from,(-mw-q)/ww);t1=(-mw+q)/ww;}
    if(!(t0<=t1)||pixel*deckWide*t0>6)return;const double ya=o.y+d.y*t0,yb=o.y+d.y*std::min(t1,1e9),m=1+2*pixel*t0;if(std::max(ya,yb)<b.y0-m||std::min(ya,yb)>b.y1+m)return;hanging->add(b.hungAt,t0*.9999);}
inline int worksLooks(const Body& b,P3 o,P3 d,double pixel){if(worksSingle||deckWide!=1)return 0;      // 0: one look, -1: the pixel passes beside the strand
    const double H=b.y1-b.y0,cx=(b.x1-b.x0)/H,cz=(b.z1-b.z0)/H,k=o.y-b.y0,mx=o.x-b.x0-k*cx,mz=o.z-b.z0-k*cz,wx=d.x-cx*d.y,wz=d.z-cz*d.y,ww=wx*wx+wz*wz,mw=mx*wx+mz*wz,t=ww>1e-18?std::max(0.,-mw/ww):0.,foot=pixel*t;if(foot<=.25)return 0;if(len_(mx+wx*t,mz+wz*t)>std::max(b.r0,b.r1)+foot)return -1;return foot>.6?8:4;}
inline bool meet(const Body& b,P3 o,P3 d,double from,double far,double pixel,Hit& h){
    if(b.hungAt>=0&&hanging)hangsNear(b,o,d,from,pixel);
    if(b.style==Worked){if(b.work==worksSkip||!wheelBuilt())return false;const double end=std::min(far,6/(pixel*deckWide));if(!(from<end))return false;civ::Found f;DeckSeen seen;{const double D=d.x*d.x+d.z*d.z;worksFoot=D>1e-12?pixel*std::max(0.,-((o.x-b.x0)*d.x+(o.z-b.z0)*d.z)/D):0;}
        if(const int many=worksLooks(b,o,d,pixel)){if(many<0)return false;const double whole=6/pixel;NearCells cells__;{const double D=std::max(1e-9,d.x*d.x+d.z*d.z),R_=std::max(b.r0,b.r1)+std::abs(b.x1-b.x0)+std::abs(b.z1-b.z0),x_=o.x-b.x0,z_=o.z-b.z0,near_t=(-(x_*d.x+z_*d.z)-R_*std::sqrt(D))/D;if(near_t*.98>far)return false;const double tc=-(x_*d.x+z_*d.z)/D;if(!worksNear(b,o,d,whole,std::max(0.,pixel*tc),&cells__))return false;}      // what is found must not hang on far, or two pictures would differ by what was drawn before
            double t=1e30;int got=0,n=many;WorkSamples& w_=workSamples().next();w_.b=nullptr;w_.mask=0;const SubRays sub(d);bool near__=false,same__=true;
            for(int q=0;q<n;++q){const int k=many==8?eightOrder[q]:q;const P3 e=sub.at(k,many,pixel);bool touch=false;civ::Found& f_=w_.f[k];f_=civ::Found{};if(nearHit(b,cells__,o,e,from,whole,f_,w_.seen[k],&touch)){++got;t=std::min(t,f_.t);w_.mask|=1u<<k;const int k0=many==8?eightOrder[0]:0;same__=same__&&(w_.mask>>k0&1u)&&f_.mat==w_.f[k0].mat&&w_.seen[k].piece==w_.seen[k0].piece&&w_.seen[k].i==w_.seen[k0].i&&f_.n.unit().dot(w_.f[k0].n.unit())>.9995;}else same__=false;near__=near__||touch;
                if(many==8&&q==3&&(!near__||same__))n=4;else if(many==4&&q==1&&!near__)n=2;}      // nothing near the first four, or all four on one and the same face: the other four would say the same
            if(!got||!(t<far))return false;const double foot=std::max(1e-4,pixel*t),a=worksShare(foot)*got/n;if(a<1e-4)return false;
            const P3 p=o+d*t;const double q=(p.y-b.y0)/(b.y1-b.y0);h={};h.t=t;h.alpha=a;h.b=&b;h.foot=foot;h.round=b.r0;h.n=P3{p.x-(b.x0+(b.x1-b.x0)*q),0,p.z-(b.z0+(b.z1-b.z0)*q)}.unit();if(h.n.dot(d)>0)h.n=(h.n-d*(1.02*h.n.dot(d))).unit();h.set=float(many);w_.b=&b;w_.t=t;w_.d=d;return true;}if(!workHit(b,o,d,from,end,f,seen))return false;const double foot=std::max(1e-4,pixel*f.t),a=worksShare(foot*deckWide);if(a<1e-4)return false;
        h={};h.t=f.t;h.alpha=a;h.b=&b;h.foot=foot;h.round=b.r0;h.n=P3{f.n.x,f.n.y,f.n.z}.unit();if(h.n.dot(d)>0)h.n=h.n*-1.;if(deckStore){DeckKept& k=deckStore->at[deckStore->n++%3];k.b=&b;k.t=f.t;k.f=f;k.seen=seen;}return true;}
    if(b.style==Blocks){if(!wheelBuilt()||!Wheel::decks_())return false;const double end=std::min(far,8*fadeOf()/(pixel*deckWide));if(!(from<end))return false;civ::Found f;DeckSeen seen;if(!blockHit(deckPlans()[size_t(b.plan-1)],o,d,from,end,f,seen))return false;const double foot=std::max(1e-4,pixel*f.t),a=blockShare(foot);if(a<1e-4)return false;
        h={};h.t=f.t;h.alpha=a;h.b=&b;h.foot=foot;h.round=b.r0;h.n=P3{f.n.x,f.n.y,f.n.z}.unit();if(h.n.dot(d)>0)h.n=h.n*-1.;if(deckStore){DeckKept& k=deckStore->at[deckStore->n++%3];k.b=&b;k.t=f.t;k.f=f;k.seen=seen;}return true;}
    if(b.box>0){const double ox=o.x-b.x0,oz=o.z-b.z0,foot0=pixel*std::max(from,len_(ox,oz,o.y-(b.y0+b.y1)*.5));if(foot0<b.r0*.7){
        const double A[3]={b.r0*std::cos(b.box),(b.y1-b.y0)/2,b.r0*std::sin(b.box)},p[3]={ox*b.c+oz*b.s,o.y-(b.y0+b.y1)/2,-ox*b.s+oz*b.c},v[3]={d.x*b.c+d.z*b.s,d.y,-d.x*b.s+d.z*b.c};double t0=from,t1=far;int face=-1;
        for(int k=0;k<3;++k){if(std::abs(v[k])<1e-12){if(std::abs(p[k])>A[k])return false;continue;}double e=(-A[k]-p[k])/v[k],f=(A[k]-p[k])/v[k];if(e>f)std::swap(e,f);if(e>t0){t0=e;face=k;}t1=std::min(t1,f);if(t0>t1)return false;}
        if(face<0)return false;const double q=p[0]+v[0]*t0,y=p[1]+v[1]*t0,z=p[2]+v[2]*t0;h.t=t0;h.alpha=1;h.b=&b;h.foot=pixel*t0;h.cap=face==1;h.bore=h.deck=false;h.dock=h.roof=h.set=0;h.kind=h.part=0;h.fine=h.recess=0;h.sky=1;h.round=b.r0;h.along=h.cap?q+400:o.y+d.y*t0;
        h.arc=h.cap?z:face==0?(p[0]>0?z:-z)+(p[0]>0?0.:2*b.r0):(p[2]>0?-q:q)+(p[2]>0?1.:3.)*b.r0;(void)y;const double g=v[face]>0?-1:1;h.n=face==1?P3{0,g,0}:face==0?P3{g*b.c,0,g*b.s}:P3{-g*b.s,0,g*b.c};return true;}}
    if(b.lies){o={-o.x*b.s+o.z*b.c,o.x*b.c+o.z*b.s,o.y-b.lift};d={-d.x*b.s+d.z*b.c,d.x*b.c+d.z*b.s,d.y};}       // across, along, height
    const double H=b.y1-b.y0,cx=(b.x1-b.x0)/H,cz=(b.z1-b.z0)/H,rs=(b.r1-b.r0)/H,k=o.y-b.y0;
    const double mx=o.x-b.x0-k*cx,mz=o.z-b.z0-k*cz,wx=d.x-cx*d.y,wz=d.z-cz*d.y,ro=b.r0+k*rs,ry=rs*d.y;
    double ta=from,tb=far;
    if(std::abs(d.y)>1e-12){double p=(b.y0-o.y)/d.y,q=(b.y1-o.y)/d.y;if(p>q)std::swap(p,q);ta=std::max(ta,p);tb=std::min(tb,q);}else if(k<0||k>H)return false;
    if(b.chain&&!(ta<=tb))return false;
    const double ww=wx*wx+wz*wz,mw=mx*wx+mz*wz,free=ww>1e-18?-mw/ww:from;
    const double tc=std::clamp(std::clamp(free,ta,std::max(ta,tb)),from,far),foot=std::max(1e-4,pixel*tc),q=len_(mx+wx*tc,mz+wz*tc),R=ro+ry*tc;
    if(q>R+foot*.5)return false;
    const double m0=mx*mx+mz*mz;double t0,t1,t=tc;bool hit=false,bore=false,cap=false;
    if(ta<=tb&&within(ww,mw,m0,ro,ry,t0,t1)&&std::max(t0,ta)<=std::min(t1,tb)){
        const double in=std::max(t0,ta),out=std::min(t1,tb),bs=(b.b1-b.b0)/H,br=b.b0+k*bs;double h0=1e30,h1=-1e30;
        if(b.b0>0&&!within(ww,mw,m0,br,bs*d.y,h0,h1))h0=1e30,h1=-1e30;
        if(!(h0<in&&h1>in)){if(in>from+1e-6)t=in,hit=true,cap=in>t0;}
        else if(h1<out&&h1>from)t=h1,hit=bore=true;
    }
    // A ray that starts between the walls of the rim (light on its way to a wall that stands back) walks on from there.
    // How wide a pixel is where the wall is met. (foot is taken where the ray passes the axis, up to 3 km behind the wall: with it every level look was blurred and lost its depth.)
    const double met=std::max(1e-4,pixel*(hit?t:std::min(tc,from)));
    Relief rf;const bool deep_=b.b0>0&&relief(b,met,rf);
    if(deep_&&!hit&&ta<=from+1e-6&&ta<=tb&&within(ww,mw,m0,ro,ry,t0,t1)&&t0<from&&t1>from){const double l=len_(mx+wx*from,mz+wz*from);if(l>std::max(b.b0,b.b1)){double u,z=0;Field fd{};const int how=walk(rf,mx,mz,wx,wz,o.y,d.y,ro,ry,from,std::min(far,tb),u,z,fd);
        if(how==0)return false;
        if(how>0){h.t=u;h.alpha=1;h.cap=how==3;h.bore=false;h.deck=false;h.dock=fd.dock;h.roof=float(fd.roof-(o.y+d.y*u));h.set=float(std::max(0.,ro+ry*u-len_(mx+wx*u,mz+wz*u)));h.kind=fd.kind;h.part=fd.part;h.recess=fd.recess;h.sky=fd.sky;h.fine=float(rf.fine);const double px=mx+wx*u,pz=mz+wz*u,r_=std::max(1e-9,len_(px,pz));h.along=h.cap?r_:o.y+d.y*u;h.round=std::max(1.,ro+ry*u);h.arc=std::atan2(pz,px)*h.round;h.foot=std::max(1e-4,pixel*u);h.b=&b;h.n=how==3?P3{0,d.y>0?-1.:1.,0}:how==1?P3{px/r_,0,pz/r_}:P3{-std::sin(z),0,std::cos(z)};if(h.n.dot(d)>0)h.n=h.n*-1.;return u>from&&u<far;}}}
    if(b.b0>0&&!hit&&q<R-foot*.5)return false;                          // looks through the hollow middle
    double alpha;const double wide=overlap(q,R,foot);
    if(b.chain)alpha=wide;
    else{
        const double level=std::sqrt(std::max(1e-6,1-d.y*d.y)),up=foot/std::max(.05,level),y=o.y+d.y*std::clamp(free,from,far),tall_=std::clamp((std::min(y+up/2,b.y1)-std::max(y-up/2,b.y0))/up,0.,1.);double tall=tall_;if(foot>H*.5&&ww>1e-12){const double q2=std::max(0.,m0-mw*mw/ww),dy=std::abs(d.y),s=(o.y+d.y*free-(b.y0+b.y1)/2)*level,e=H*.5*level+std::sqrt(std::max(0.,R*R-q2))*dy;tall=overlap(s,e,foot);const double Ri=b.b0>0?.5*(b.b0+b.b1):0,in_=std::sqrt(std::max(0.,Ri*Ri-q2))*dy-H*.5*level;if(in_>0)tall=std::max(0.,tall-overlap(s,in_,foot));}
        const bool inner=hit&&(cap||bore||std::abs(tc-free)>1e-6*std::max(1.,std::abs(tc)));alpha=foot>H*.5?wide*tall:inner?1.:hit?std::max(wide,.5):std::min(wide,.5)*tall;
    }
    if(!(alpha>1e-6)||t<=from||t>=far)return false;
    double px=mx+wx*t,pz=mz+wz*t,l=std::max(1e-9,len_(px,pz));P3 n{px/l,-(px*cx+pz*cz)/l-rs,pz/l};h.deck=false;h.dock=h.roof=h.set=0;h.kind=h.part=0;h.fine=h.recess=0;h.sky=1;
    if(b.open&&hit&&!bore&&met<300){Notch g;const double lo=b.y0+b.lo*H,hi=b.y0+b.hi*H,y=o.y+d.y*t;
        if(y>lo-1e-6&&y<hi+1e-6&&notch(b,std::atan2(pz,px),std::max(b.r0,b.r1),met,g)&&l>g.in+1e-6){
            // Where the ray leaves the hall: 0 outside, 1 floor or ceiling, 2 the back wall, 3 an end wall.
            double best=1e30,a,e;int how=0;if(within(ww,mw,m0,ro,ry,a,e)&&e>t)best=e;
            if(std::abs(d.y)>1e-12){const double q=((d.y>0?hi:lo)-o.y)/d.y;if(q>=t&&q<best){best=q;how=1;}}
            if(within(ww,mw,m0,g.in,0,a,e)&&a>=t&&a<best){best=a;how=2;}
            for(int k:{-1,1}){const double w=g.mid+k*g.half,c=std::cos(w),q=std::sin(w),v=wz*c-wx*q;if(k*v<=1e-15)continue;const double u=-(mz*c-mx*q)/v;if(u>=t&&u<best&&(mx+wx*u)*c+(mz+wz*u)*q>0){best=u;how=3;}}
            const bool through=how==1&&((d.y>0&&b.hi>=1)||(d.y<0&&b.lo<=0));      // the hall goes on in the other half of the block
            if(how==0||through||best>=far)return false;
            t=best;alpha=1;px=mx+wx*t;pz=mz+wz*t;l=std::max(1e-9,len_(px,pz));h.deck=true;cap=how==1;const double w=g.mid;
            if(how==2)n={px/l,0,pz/l};if(how==3){const double k=std::remainder(std::atan2(pz,px)-w,2*pi)>0?1:-1,z=w+k*g.half;n={std::sin(z)*k,0,-std::cos(z)*k};}
        }}
    double aside=0;
    if(deep_&&hit&&!bore&&!cap&&!h.deck){double u,z=0;Field fd{};const int how=walk(rf,mx,mz,wx,wz,o.y,d.y,ro,ry,t,std::min(far,tb),u,z,fd);if(how==0)return false;
        if(how>0){t=u;alpha=1;h.dock=fd.dock;h.roof=float(fd.roof-(o.y+d.y*u));h.set=float(std::max(0.,ro+ry*u-len_(mx+wx*u,mz+wz*u)));h.kind=fd.kind;h.part=fd.part;h.recess=fd.recess;h.sky=fd.sky;h.fine=float(rf.fine);px=mx+wx*t;pz=mz+wz*t;l=std::max(1e-9,len_(px,pz));if(how==3)cap=true;else if(how==2){n={-std::sin(z),0,std::cos(z)};if(n.dot(d)>0)n=n*-1.;aside=ro+ry*t-l;}else n={px/l,n.y,pz/l};}
        if(t>=far)return false;}
    if(cap)n={0,d.y>0?-1.:1.,0};else if(bore)n=n*-1.;
    n=n.unit();if(n.dot(d)>0)n=(n-d*(1.02*n.dot(d))).unit();
    h.t=t;h.alpha=alpha;h.cap=cap;h.bore=bore;h.along=cap?l:o.y+d.y*t;h.arc=std::atan2(pz,px)*std::max(1.,ro+ry*t)+aside;h.foot=hit?std::max(1e-4,pixel*t):foot;h.round=std::max(1.,ro+ry*t);h.b=&b;      // aside: on a side wall the rooms go on into the depth
    h.n=b.lies?P3{-n.x*b.s+n.y*b.c,n.z,n.x*b.c+n.y*b.s}:n;return true;
}
// THE HOLLOW. Nearly everything of the elevator stands round its axis: hoops, ring houses, strands. How far from the axis a part begins; a ray that stays nearer than that cannot touch it.
inline double clearOf(const Body& b){
    if(b.lies)return std::max(0.,b.y0);
    if(b.b0>0||b.b1>0)return b.x0==0&&b.z0==0&&b.x1==0&&b.z1==0?std::max(0.,std::min(b.b0,b.b1)):0.;
    const double x=b.x1-b.x0,z=b.z1-b.z0,w=x*x+z*z,q=w>0?std::clamp(-(b.x0*x+b.z0*z)/w,0.,1.):0.;return std::max(0.,(b.hungAt>=0?-workDeep:0.)+len_(b.x0+q*x,b.z0+q*z)-std::max(b.r0,b.r1));
}
struct Tree {
    struct Node {P3 lo,hi;int a,n;double hole=0;};      // hole: no part in here begins nearer to the axis                                     // n>0: bodies a..a+n; else the nodes behind it and a
    std::vector<Body> all,hung;std::vector<Node> node;
    static void box(const Body& b,P3& lo,P3& hi){
        const double r=std::max(b.r0,b.r1)+(b.hungAt>=0?workDeep:0.)+(b.lies?std::max(len_(b.x0,b.z0),len_(b.x1,b.z1)):0.);
        if(!b.lies){lo={std::min(b.x0,b.x1)-r,b.y0,std::min(b.z0,b.z1)-r};hi={std::max(b.x0,b.x1)+r,b.y1,std::max(b.z0,b.z1)+r};return;}
        const double xa=b.c*b.y0,xb=b.c*b.y1,za=b.s*b.y0,zb=b.s*b.y1;lo={std::min(xa,xb)-r,b.lift-r,std::min(za,zb)-r};hi={std::max(xa,xb)+r,b.lift+r,std::max(za,zb)+r};
    }
    int split(int a,int e){
        const int me=int(node.size());node.push_back({});P3 lo{1e30,1e30,1e30},hi{-1e30,-1e30,-1e30};
        for(int i=a;i<e;++i){P3 l,h;box(all[size_t(i)],l,h);lo={std::min(lo.x,l.x),std::min(lo.y,l.y),std::min(lo.z,l.z)};hi={std::max(hi.x,h.x),std::max(hi.y,h.y),std::max(hi.z,h.z)};}
        double hole=1e30;for(int i=a;i<e;++i)hole=std::min(hole,clearOf(all[size_t(i)]));
        if(e-a<=3){node[size_t(me)]={lo,hi,a,e-a,hole};return me;}
        const P3 s=hi-lo;const int ax=s.y>=s.x&&s.y>=s.z?1:s.x>s.z?0:2;const auto mid=[&](const Body& b){P3 l,h;box(b,l,h);return ax==0?l.x+h.x:ax==1?l.y+h.y:l.z+h.z;};
        const int m=(a+e)/2;std::nth_element(all.begin()+a,all.begin()+m,all.begin()+e,[&](const Body& p,const Body& q){return mid(p)<mid(q);});
        split(a,m);const int r=split(m,e);node[size_t(me)]={lo,hi,r,0,hole};return me;
    }
    explicit Tree(Made m):all(std::move(m.body)){
        // The works are no bodies of the tree: each strand knows its own.
        std::map<std::pair<int,double>,int> of;std::vector<Body> rest;for(const Body& b:all)if(b.style==Worked){of[{b.work,b.y0}]=int(hung.size());hung.push_back(b);}else rest.push_back(b);if(!hung.empty()){all=std::move(rest);for(Body& b:all)if(b.work)if(const auto q=of.find({b.work,b.y0});q!=of.end())b.hungAt=q->second;}
        node.reserve(all.size());split(0,int(all.size()));if(eightOn())widen();}
    // EIGHT BOXES A STEP (after a4a82's tree of eight): the finished tree of two, its largest inner box opened until there are eight, kept in the old order, so that bodies are met in the same order as before.
    // Boxes still grow with the pixel at their far corner, worked out for all eight at once. Sides are rounded outwards. PERI_CIV_CABLE_EIGHT=0: the tree of two.
    struct alignas(64) Wide {float side[6][8],mid[3][8],half[8];int child[8];int many=0;};      // child: >=0 a node, else ~(first body*4+bodies)
    std::vector<Wide> wide;
    static bool eightOn(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_CABLE_EIGHT");return !(e&&*e=='0');}();return on;}
    void widen(){
        const auto area=[&](int i){const P3 s=node[size_t(i)].hi-node[size_t(i)].lo;return s.x*s.y+s.y*s.z+s.z*s.x;};
        const auto fill=[&](const auto& self,int root)->int{
            std::vector<int> have{root};while(have.size()<8){int best=-1;double most=-1;for(int i=0;i<int(have.size());++i)if(!node[size_t(have[size_t(i)])].n&&area(have[size_t(i)])>most)most=area(have[size_t(i)]),best=i;if(best<0)break;const int me=have[size_t(best)];have[size_t(best)]=me+1;have.insert(have.begin()+best+1,node[size_t(me)].a);}
            const int at=int(wide.size());wide.emplace_back();{Wide& w=wide.back();w.many=int(have.size());
            for(int k=0;k<8;++k){const bool in=k<w.many;const Node* c=in?&node[size_t(have[size_t(k)])]:nullptr;const double lo[3]={in?c->lo.x:1e30,in?c->lo.y:1e30,in?c->lo.z:1e30},hi[3]={in?c->hi.x:-1e30,in?c->hi.y:-1e30,in?c->hi.z:-1e30};
                for(int e=0;e<3;++e){w.side[e][k]=in?std::nextafterf(float(lo[e]),-3e38f):1e30f;w.side[e+3][k]=in?std::nextafterf(float(hi[e]),3e38f):-1e30f;w.mid[e][k]=in?float((lo[e]+hi[e])*.5):0.f;}w.half[k]=in?float(((c->hi-c->lo)*.5).size()*1.000001):0.f;w.child[k]=in&&c->n?~(c->a*4+c->n):0;}}
            for(int k=0;k<int(have.size());++k)if(!node[size_t(have[size_t(k)])].n){const int to=self(self,have[size_t(k)]);wide[size_t(at)].child[k]=to;}return at;};
        wide.reserve(node.size()/4+2);fill(fill,0);}
    template<class Use> void walk8(P3 o,P3 d,double from,double& far,double pixel,Use use)const{
        const double a[3]={o.x,o.y,o.z},b[3]={d.x,d.y,d.z};__m256 oh[3],ol[3],om[3],in[3];int neg[3];for(int k=0;k<3;++k){const double e=std::abs(b[k])<1e-14?1e-14:b[k],room=std::abs(a[k])*3e-7+1e-3;neg[k]=e<0;in[k]=_mm256_set1_ps(float(1/e));om[k]=_mm256_set1_ps(float(a[k]));oh[k]=_mm256_set1_ps(float(a[k]+room));ol[k]=_mm256_set1_ps(float(a[k]-room));}
        const __m256 grow=_mm256_set1_ps(float(pixel*.51*1.00001)),least=_mm256_set1_ps(float(from*.999999)),sgn=_mm256_set1_ps(-0.f);struct Wait {int to;float near;};Wait st[512];int n=0;st[n++]={0,-1e30f};
        while(n){const Wait q=st[--n];if(double(q.near)>far)continue;if(q.to<0){const int v=~q.to,first=v>>2,count=v&3;for(int i=first;i<first+count;++i){Hit h;if(meet(all[size_t(i)],o,d,from,far,pixel,h))use(h);}continue;}
            const Wide& w=wide[size_t(q.to)];__m256 l=_mm256_setzero_ps();for(int k=0;k<3;++k){const __m256 e=_mm256_sub_ps(_mm256_load_ps(w.mid[k]),om[k]);l=_mm256_add_ps(l,_mm256_mul_ps(e,e));}const __m256 g=_mm256_mul_ps(grow,_mm256_add_ps(_mm256_sqrt_ps(l),_mm256_load_ps(w.half)));
            __m256 lo=least,hi=_mm256_set1_ps(float(std::min(far,1e30))*1.000001f);for(int k=0;k<3;++k){const __m256 x=_mm256_mul_ps(_mm256_sub_ps(_mm256_sub_ps(_mm256_load_ps(w.side[k]),g),oh[k]),in[k]),y=_mm256_mul_ps(_mm256_sub_ps(_mm256_add_ps(_mm256_load_ps(w.side[k+3]),g),ol[k]),in[k]);lo=_mm256_max_ps(lo,neg[k]?y:x);hi=_mm256_min_ps(hi,neg[k]?x:y);}
            const __m256 room=_mm256_set1_ps(1e-6f);lo=_mm256_sub_ps(lo,_mm256_mul_ps(_mm256_andnot_ps(sgn,lo),room));hi=_mm256_add_ps(hi,_mm256_mul_ps(_mm256_andnot_ps(sgn,hi),room));alignas(32) float t[8];_mm256_store_ps(t,lo);
            unsigned bits=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(lo,hi,_CMP_LE_OQ)))&((1u<<w.many)-1);while(bits){const int k=31-__builtin_clz(bits);bits^=1u<<k;if(n<510)st[n++]={w.child[k],t[k]};}}      // last first, so that the first is taken next
    }
    // use(hit) may shorten far. Boxes grow by what a pixel covers at their farthest corner, so that nothing thin is missed between two rays.
    template<class Use> void walk(P3 o,P3 d,double from,double& far,double pixel,Use use)const{
        if(!wide.empty()){walk8(o,d,from,far,pixel,use);return;}
        const auto inv=[](double e){return 1/(std::abs(e)<1e-14?1e-14:e);};const P3 v{inv(d.x),inv(d.y),inv(d.z)};int st[64],n=0;st[n++]=0;
        while(n){
            const int me=st[--n];const Node& c=node[size_t(me)];const P3 mid=(c.lo+c.hi)*.5,h=(c.hi-c.lo)*.5;const double g=pixel*((mid-o).size()+h.size())*.51;
            const double ax=(c.lo.x-g-o.x)*v.x,bx=(c.hi.x+g-o.x)*v.x,ay=(c.lo.y-g-o.y)*v.y,by=(c.hi.y+g-o.y)*v.y,az=(c.lo.z-g-o.z)*v.z,bz=(c.hi.z+g-o.z)*v.z;
            if(std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),from})>std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far}))continue;
            if(!c.n){if(n<62){st[n++]=c.a;st[n++]=me+1;}continue;}
            for(int i=c.a;i<c.a+c.n;++i){Hit q;if(meet(all[size_t(i)],o,d,from,far,pixel,q))use(q);}
        }
    }
    // Light let through towards a sun: a beam as wide as the pixel it lights, so that thin shadows average instead of flickering. What is wider than the pixel shades all of it: a platform's shadow does not grow pale with distance. Its narrowest side counts: a disc seen from its edge is thin. The houses' own shadows still do: the stored town they change over to has none yet.
    double open(P3 o,P3 d,double lit,bool wheel=true)const{      // wheel=false: without the ring, whose shadow the asker takes by the size of the sun's disc
        struct Single {bool was=worksSingle;Single(){worksSingle=true;}~Single(){worksSingle=was;}} single_;double f=1,far=4e6;const auto dim=[&](const Hit& h){if(h.b&&h.b->style==Worked)return 1-h.alpha*worksShare(lit);const double wide=!h.b||h.b->style==Blocks?(townSun()&&h.b?std::max(h.foot,8.):h.foot):std::max(h.foot,std::min(2*h.round,h.b->lies||h.b->chain?1e9:h.b->y1-h.b->y0));      // a strand is a chain of pieces: its length is not that of one piece
        return 1-h.alpha*std::min(1.,wide/std::max(wide,lit));};
        // The body that kept the sun off the last point mostly does so here too: it is asked first. The answer is the same with and without it.
        struct Last {const Tree* of=nullptr;P3 d{0,0,0};int body=-1;};static thread_local Last last[2];Last& mine=last[last[0].of==this&&last[0].d.dot(d)>.9999?0:last[1].of==this&&last[1].d.dot(d)>.9999?1:last[0].body<0?0:1];
        if(mine.of==this&&mine.d.dot(d)>.9999&&mine.body>=0&&(wheel||all[size_t(mine.body)].style!=Wheeled)){Hit q;if(meet(all[size_t(mine.body)],o,d,0,far,.009,q)&&dim(q)<.004)return 0;}
        Hanging noted;struct Note {Hanging* was=hanging;~Note(){hanging=was;}} note_;hanging=hung.empty()?nullptr:&noted;int by=-1;walk(o,d,0,far,.009,[&](const Hit& h){if(!wheel&&h.b&&h.b->style==Wheeled)return;const double k=dim(h);f*=k;if(k<.004&&h.b>=all.data()&&h.b<all.data()+all.size())by=int(h.b-all.data());if(f<.004)far=0;});if(by>=0)mine={this,d,by};hanging=nullptr;for(int i=0;i<noted.n&&f>=.004;++i){Hit h;if(meet(hung[size_t(noted.at[i])],o,d,0,far,.009,h))f*=dim(h);}return f<.004?0:f;
    }
};
// A stairwell: two flights of eleven steps with a half landing, rails, a lamp under every floor. It burns all night and has no curtains.
inline void stairwell(civ::Rooms::Tools& t,civ::Dice&,int,double w,double D){
    const double rise=4./22,go=(w-1.1)/11;for(int k=0;k<11;++k){const double x=.15+go*k;t.put(x,x+go+.03,rise*k,rise*(k+1),.55,1.5,civ::Slab,.004);t.put(w-1.0-go*(k+1)-.03,w-1.0-go*k,2+rise*k,2+rise*(k+1),1.6,2.55,civ::Slab,.004);}
    t.put(w-.98,w,1.86,2.,.55,2.55,civ::Slab,.01);
    for(int k=0;k<11;k+=2){const double x=.15+go*(k+.5),y=rise*(k+1),q=w-1.0-go*(k+.5);t.b.rod({x,y,.6},{x,y+.95,.6},.012,civ::Dark);t.b.rod({q,y+2,1.65},{q,std::min(3.98,y+2.95),1.65},.012,civ::Dark);}
    t.b.rod({.15,rise+.9,.6},{w-1.0,2+.95,.6},.024,civ::Bronze);t.b.rod({w-1.0,2+.95,1.65},{w-1.0-go*5.2,3.95,1.65},.024,civ::Bronze);
    t.lamp({w*.5,3.86,D-.6},.09,1500,{1.,.86,.66},0);t.lamp({w-.5,1.74,1.0},.06,500,{1.,.86,.66},0);
}
inline const civ::Rooms& rooms(){static const civ::Rooms r(5,{civ::Rooms::Kind{3.6,4.,stairwell,civ::Rooms::Always}});return r;}
// The room behind a painted window: x, y on the pane from its middle, right along the wall and up. flat: whose window it is; only called where the light is on. cx, cy: the pane's middle in the flat, from its left end and its floor.
inline P3 roomBehind(const Hit& h,P3 d,double px,unsigned flat,int use,int bays,double wide,double x,double y,double hw,double hh,double cx,double cy){
    const double z=std::max(1e-6,len_(h.n.x,h.n.z)),nx=h.n.x/z,nz=h.n.z/z;civ::Solid q{};q.c={0,0,0};q.u={1,0,0};q.v={0,1,0};q.w={0,0,1};q.h={hw,hh,.01};civ::Rooms::glaze(q,1,wide-cx,cy,wide,use,bays,4);
    civ::Found f;f.what=&q;f.ln={0,0,1};f.local={x,y,0};f.ax[0]={-nz,0,nx};f.ax[1]={0,1,0};f.ax[2]={nx,0,nz};f.ld=civ::P{d.z*nx-d.x*nz,d.y,std::min(-.02,d.x*nx+d.z*nz)}.unit();f.key=flat*31u+unsigned(cx*16);
    for(unsigned k=0;k<24;++k){f.owner=flat+k*7919u;if(use>=civ::Rooms::Uses||civ::Rooms::lamps((f.owner^0x9e3779b1u)*2654435761u,use,19.5)[0]>0)break;}
    const auto e=rooms().look(f,px,19.5);return e.glass?P3{e.glow.x,e.glow.y,e.glow.z}*(pi/250*.85):P3{0,0,0};}
struct DeckSums {std::vector<std::array<DeckMean,deckSlant.size()>> at;std::vector<std::array<DeckSun,deckSlant.size()>> sun;std::vector<std::array<double,4>> map;std::vector<std::vector<DeckBulb>> bulb;};
struct Tree;inline const Tree& tree();
inline const DeckSums& deckSums(){static const DeckSums all=[]{(void)tree();      // the plans of the towns must be laid: they say which blocks are neighbours
    const Wheel& w=great();const auto& f=w.kit.lib.f;using civ::P;const size_t pieces=w.deckPiece.size();DeckSums q;q.at.resize(pieces);q.sun.resize(pieces);for(auto& x:q.sun)for(auto& y:x)for(auto& z:y)z.fill(0);q.map.resize(pieces);q.bulb.resize(pieces);for(size_t n=0;n<pieces;++n)q.bulb[n].resize(w.deckPiece[n].lamp.size());constexpr double L=DeckPlan::size,E=L/2;constexpr int side=28;
    const auto strip=[](int use,bool across){return use<7||(use<9&&!across)?1.:32./72;};      // an avenue is 24 to 40 m wide: only its own strip is seen
    for(size_t n=0;n<pieces;++n){auto& m=q.map[n];const double sx=strip(Wheel::deckUse[n],false),sz=strip(Wheel::deckUse[n],true);for(int j=0;j<96;++j)for(int i=0;i<96;++i){const auto e=w.deckPiece[n].map.look(.5+((i+.5)/96-.5)*sx,.5+((j+.5)/96-.5)*sz,.01);for(size_t g=0;g<3;++g)m[g]+=e[g]/9216;m[3]+=e[3]*(e[0]+e[1]+e[2])/3/9216;}}
    // Which blocks stand in the towns, as often as they do: they are the neighbours that cover a lamp. (A square does not lie among squares, but among houses.)
    std::vector<int> usual;{std::vector<long> many(pieces);long sum=0;for(const auto& p:deckPlans())for(int j=0;j<p.n;++j)for(int i=0;i<p.n;++i)if(const int c=p.at(i,j)){const long area=long((p.line[0][size_t(i+1)]-p.line[0][size_t(i)])*(p.line[1][size_t(j+1)]-p.line[1][size_t(j)]));many[size_t((c-1)>>2)]+=area;sum+=area;}if(sum)for(size_t n=0;n<pieces;++n)for(long k=0;k<(many[n]*256+sum/2)/sum;++k)usual.push_back(int(n));}
    std::atomic<size_t> next{0};const auto work=[&]{for(size_t job;(job=next++)<pieces*deckSlant.size();){const size_t n=job/deckSlant.size(),s=job%deckSlant.size();const auto& piece=w.deckPiece[n];const int use=Wheel::deckUse[n];DeckMean& m=q.at[n][s];const double c=deckSlant[s],l=std::sqrt(1-c*c);
        // The bulbs themselves are left out: they are points and not a part of the surface.
        for(int j=0;j<side;++j)for(int i=0;i<side;++i){const int k=j*side+i;const double a=2*pi*std::fmod(k*.6180339887+.31,1.);const P d{l*std::cos(a),-c,l*std::sin(a)};      // one ray for every small square of the ground, each from another side
            const P aim{((i+.5)/side-.5)*L*strip(use,false),0,((j+.5)/side-.5)*L*strip(use,true)};const double back=90/c;const P o=aim-d*back;double t=0;civ::Found h;bool got=false;double X=o.x,Z=o.z;
            for(int step=0;step<200&&t<back+2;++step){const double ci=std::floor((X+d.x*1e-6+E)/L),cj=std::floor((Z+d.z*1e-6+E)/L);const double tx=std::abs(d.x)<1e-9?1e30:((d.x>0?ci+1:ci)*L-E-o.x)/d.x,tz=std::abs(d.z)<1e-9?1e30:((d.z>0?cj+1:cj)*L-E-o.z)/d.z,end=std::max(t+1e-5,std::min(tx,tz));h=civ::Found{};h.t=std::min(end,back+2)+.02;
                if(f.trace(piece.part,{o.x-ci*L,o.y,o.z-cj*L},d,std::max(1e-3,t-.02),h)){got=true;break;}t=end;X=o.x+d.x*t;Z=o.z+d.z*t;}
            if(!got)continue;const double ci=std::floor((o.x+d.x*(h.t-1e-3)+E)/L),cj=std::floor((o.z+d.z*(h.t-1e-3)+E)/L);P N=h.n.unit();if(N.dot(d)>0)N=N*-1.;const P at=P{o.x-ci*L,o.y,o.z-cj*L}+d*h.t+N*.03;if(h.mat==civ::Lamp||h.mat==Wheel::Lantern)continue;const double part=1./(side*side);
            if(Wheel::glassy(h.mat)){const auto r=rooms().look(h,L/side,19.5);if(r.glass){const double g=pi/250*.85*part;m.pane[0]+=r.glow.x*g;m.pane[1]+=r.glow.y*g;m.pane[2]+=r.glow.z*g;for(size_t e=0;e<3;++e)m.wall[e]+=.02*part;continue;}}
            const P u=std::abs(N.y)<.9?P{N.z,0,-N.x}.unit():P{1,0,0},v{N.y*u.z-N.z*u.y,N.z*u.x-N.x*u.z,N.x*u.y-N.y*u.x};double open=0;for(int e=0;e<4;++e){const double b=e*2.39996+k,z=std::sqrt((e+.5)/4),y=std::sqrt(1-z*z);civ::Found g;g.t=40;open+=f.trace(piece.part,at,u*(y*std::cos(b))+v*(y*std::sin(b))+N*z,.02,g)?.18+.5*g.t/40:1;}open/=4;
            const P k_=w.skin(h,L/side).colour;const double e=Wheel::deckLight(piece,at,N),e2=use<7?w.deckBeside(at,N,15):0;const bool lies=N.y>.7;auto& A=lies?m.flat:m.wall;auto& B=lies?m.lampFlat:m.lampWall;const double K[3]={k_.x,k_.y,k_.z},T[3]={1.,.74,.46};for(size_t g=0;g<3;++g){A[g]+=K[g]*open*part;m.deep[g]+=K[g]*(1-open)*part;B[g]+=K[g]*T[g]*e*part;m.beside[g]+=K[g]*T[g]*e2*part;}
            if(townSun())for(size_t h=0;h<sunSlant.size();++h)for(int e_=0;e_<2;++e_){const double sy=sunSlant[h],sl=std::sqrt(1-sy*sy),turn=2*pi*std::fmod(k*.7548776662+h*.31+e_*.5,1.),ca=std::cos(turn),sa=std::sin(turn);const double bx=-d.x/std::max(1e-6,l),bz=-d.z/std::max(1e-6,l);const P to_{(bx*ca-bz*sa)*sl,sy,(bx*sa+bz*ca)*sl};const double cs=N.dot(to_);if(cs<=0)continue;      // turn: from the eye's side round to the sun's
                double go=0;bool shut=false;const double stop=std::min(1800.,std::max(0.,90-at.y)/sy);for(int step=0;step<30&&go<stop&&!shut;++step){const double X_=at.x+to_.x*(go+1e-4),Z_=at.z+to_.z*(go+1e-4),I=std::floor((X_+E)/L),J_=std::floor((Z_+E)/L);const double tx=std::abs(to_.x)<1e-9?1e30:((to_.x>0?I+1:I)*L-E-at.x)/to_.x,tz=std::abs(to_.z)<1e-9?1e30:((to_.z>0?J_+1:J_)*L-E-at.z)/to_.z,next_=std::max(go+1e-3,std::min({tx,tz,stop}));civ::Found b_;b_.t=next_+.02;shut=f.trace(piece.part,{at.x-I*L,at.y,at.z-J_*L},to_,std::max(1e-3,go-.02),b_,true);go=next_;}
                if(shut)continue;auto& S=q.sun[n][s][h];for(size_t g=0;g<3;++g){const double v=K[g]*cs*part*.5;S[g]+=float(v);S[g+3]+=float(v*2*ca);}}}
        // What the eye gets from each lamp itself: rays through a small round round it, from four sides, past the block's own houses and past the houses in the streets before it: seen flat, a neighbour covers most lamps.
        // Each side has its grid shifted by half a square, so that a small ball is neither missed nor counted double. A head that hangs beside another one's lamp counts for the nearer.
        for(size_t e=0;e<piece.lamp.size();++e){const P a=piece.lamp[e].at;double sum[3]{};constexpr double R=.9;constexpr int M=12,turns=4;for(int k=0;k<turns;++k){const double b=(k+.37)*pi/2;const P d{l*std::cos(b),-c,l*std::sin(b)},u=P{d.z,0,-d.x}.unit(),v{u.y*d.z-u.z*d.y,u.z*d.x-u.x*d.z,u.x*d.y-u.y*d.x};
                for(int j=0;j<M;++j)for(int i=0;i<M;++i){const double x=((i+.25+.5*(k&1))/M*2-1)*R,y=((j+.25+.5*(k>>1))/M*2-1)*R;if(x*x+y*y>R*R)continue;const P g=a+u*x+v*y;civ::Found h;h.t=72;if(!f.trace(piece.part,g-d*70,d,1e-3,h)||(h.mat!=civ::Lamp&&h.mat!=Wheel::Lantern))continue;const P at=g+d*(h.t-70);const double mine=(at-a).size();bool other=mine>1.3;for(size_t q_=0;q_<piece.lamp.size()&&!other;++q_)other=q_!=e&&(at-piece.lamp[q_].at).size()<mine;if(other)continue;
                    // back towards the eye, from block to block, until the ray is above the roofs
                    const P r=d*-1.;const double end=std::min(1500.,(90-at.y)/c);double t=.03;bool shut=false;
                    // Its own cell is as wide as it really is: beside an avenue the houses begin after 16 m, not after 36, and along it the avenue itself runs on.
                    struct Way {double lo,hi,mid;bool own;int k;};const auto cell_=[&](double v,double half_){if(std::abs(v)<=half_)return Way{-half_,half_,0,true,0};const int k_=int(std::floor((std::abs(v)-half_)/L));const double g_=v>0?1:-1,a_=half_+k_*L;return Way{v>0?a_:-a_-L,v>0?a_+L:-a_,g_*(a_+E),false,int(g_)*(k_+1)};};const double halfX=E*strip(use,false),halfZ=E*strip(use,true);
                    for(int step=0;step<40&&t<end&&!shut;++step){const Way i_=cell_(at.x+r.x*(t+1e-4),halfX),j_=cell_(at.z+r.z*(t+1e-4),halfZ);const double tx=std::abs(r.x)<1e-9?1e30:((r.x>0?i_.hi:i_.lo)-at.x)/r.x,tz=std::abs(r.z)<1e-9?1e30:((r.z>0?j_.hi:j_.lo)-at.z)/r.z,to=std::max(t+1e-3,std::min({tx,tz,end}));
                        if(!i_.own||!j_.own){const bool runs=use>=7&&(use==7?j_.own:use==8&&(i_.own||j_.own));const unsigned who_=unsigned(i_.k*31+j_.k*977+int(e)*7919+k*131+i*3571+j*6353);const int other_=runs||usual.empty()?int(n):usual[size_t(chance(who_,5)*usual.size())];double x_=at.x-i_.mid,z_=at.z-j_.mid,dx_=r.x,dz_=r.z;if(!runs){const int spin=int(chance(who_,6)*4);quarterTurn(spin,x_,z_);quarterTurn(spin,dx_,dz_);}civ::Found q_;q_.t=to+.02;shut=f.trace(w.deckPiece[size_t(other_)].part,{x_,at.y,z_},{dx_,r.y,dz_},std::max(1e-3,t-.02),q_);}
                        t=to;}if(shut)continue;
                    const double part=4*R*R/(M*M)/turns;if(h.mat==civ::Lamp){sum[0]+=31*part;sum[1]+=31*.78*part;sum[2]+=31*.52*part;}else{sum[0]+=2*part;sum[1]+=2*.58*part;sum[2]+=2*.26*part;}}}
            for(size_t g=0;g<3;++g){q.bulb[n][e][s][g]=float(sum[g]);m.bulb[g]+=sum[g]/(L*L);}}}};
    std::vector<std::thread> team;for(unsigned i=0;i<std::max(1u,std::thread::hardware_concurrency());++i)team.emplace_back(work);for(auto& x:team)x.join();
    if(std::getenv("PERI_CIV_CABLE_TELL"))for(size_t n=0;n<pieces;++n){std::fprintf(stderr,"PERI_CIV_CABLE block %zu use %d:",n,Wheel::deckUse[n]);for(const auto& m:q.at[n])std::fprintf(stderr," %.4f/%.4f/%.4f",m.lampFlat[1],m.lampWall[1],m.pane[1]);std::fprintf(stderr,"\n");}
    return q;}();return all;}
inline const DeckMean& deckMeans(int piece,int slant){return deckSums().at[size_t(piece)][size_t(slant)];}
inline const DeckSun& deckSuns(int piece,int slant){return deckSums().sun[size_t(piece)][size_t(slant)];}
inline const std::vector<DeckBulb>& deckBulbs(int piece){return deckSums().bulb[size_t(piece)];}
inline std::array<double,4> deckMapMean(int piece){return deckSums().map[size_t(piece)];}
inline const Tree& tree(){static const Tree t{make(Record{},[]{const char* p=std::getenv("PERI_CIV_CABLE_SEED");return unsigned(p?std::atoi(p):61);}())};return t;}
// One car as it stands in this picture: place, axes (x sideways, y up, z away from the trunk), and the eye seen from it.
inline const WheelRecord& wheelOf(){static const WheelRecord q=greatWheel(Record{});return q;}
struct Riding {
    std::shared_ptr<const Car> car;P3 at,side,out,up{0,1,0};P eye;bool inside=false;
    P to(P3 v)const{return {v.dot(side),v.dot(up),v.dot(out)};}
    bool may(P d)const{if(inside)return true;const double r=95,b=eye.dot(d),c=eye.dot(eye)-r*r;return c<0||(b<0&&b*b>c);}
};
// All other cars, as they stand at this moment: evenly spread over the ride's own measure of the way, close together near the stations, far apart between them.
inline double wayOf(double q,double from,double to){q-=std::floor(q);const double all=to-from,m=q<.5?q*2:2-q*2,far=(std::exp(m*7.2)-1)/(std::exp(7.2)-1)*all*.5;return q<.5?from+far:to-far;}
inline Made traffic(const Record& r,double time,const P3* leave,const Riders* riders=nullptr){
    const auto taken=[&](int l,double h){const auto near_=[&](const Rider& q){return q.lane==l&&std::abs(q.height-h)<400;};if(near_(riders->own))return true;for(int i=0;i<riders->count;++i)if(near_(riders->others[i]))return true;return false;};
    Made m;m.rec=r;for(int l=0;l<civ::trunk::lanes;++l)for(bool down:{false,true})for(const auto& part:{std::array<double,2>{12e3,r.shape.ring-40e3},std::array<double,2>{r.shape.ring+40e3,r.shape.top-civ::trunk::hall}})for(int i=0;i<34;++i){
        const double q=(i+.8*chance(unsigned(i),unsigned(l*2+down),9))/34+(down?-1:1)*time/900,h=wayOf(q,part[0],part[1]);const auto c=civ::trunk::car(l,down,h,r.shape);if(riders?!down&&taken(l,h):leave&&!down&&l==0&&std::abs(leave->y-h)<400)continue;
        const unsigned id=unsigned(i*97+l*13+down);const double big=chance(id,3)<.3?1.35:1;for(const auto& b:{std::array<double,4>{-40,-8,14,21},std::array<double,4>{-8,14,22,22},std::array<double,4>{14,44,21,17},std::array<double,4>{44,53,17,5}})m.body.push_back({h+b[0]*big,h+b[1]*big,c.x,c.z,c.x,c.z,b[2],b[3],0,0,Wagon,id,false});}
    // The harbours' own traffic: trams of three wagons round every ring, loads that go out and back along the arms.
    if(havens_())for(const Haven& q:havens()){const auto car=[&](double d,double a,double y,double turn,double l,unsigned who){const double c=std::cos(a),s=std::sin(a);m.body.push_back({y-13,y+13,d*c,d*s,d*c,d*s,.5*len_(l,24),.5*len_(l,24),0,0,Wagon,who,false,std::cos(turn),std::sin(turn),false,0,0,0u,0.,1.,std::atan2(24.,l)});};
        if(q.kind<2||q.kind==6)for(int side:{-1,1}){const double d=side>0?q.R+70:q.R-q.wide-70;for(int k=0;k<7;++k){const double at_=2*pi*(k+.6*chance(q.seed,301,unsigned(k)))/7+side*time*70/d;for(int j=0;j<3;++j){const double a=at_+j*74/d;car(d,a,q.y+q.tall*.4+24,a+pi/2,68,q.seed+unsigned(k));}}}
        for(int k=0;k<q.arms;++k)for(int side:{-1,1}){const double a=q.arm[size_t(k)],l=std::max(1.,q.reach[size_t(k)]-q.from-300),z=time*38/l+chance(q.seed,303,unsigned(k*2+side)),m_=std::abs(2*(z-std::floor(z))-1),d=q.from+150+l*m_*m_*(3-2*m_);car(d,a+side*95/d,q.y+q.tall*.35+20,a,90,q.seed+40u+unsigned(k));}}
    if(riders)for(int i=0;i<riders->count;++i){const Rider& q=riders->others[i];const auto c=civ::trunk::car(q.lane,false,q.height,r.shape);const bool up=std::cos(q.roll)>=0;
        for(const auto& b:{std::array<double,4>{-40,-8,14,21},std::array<double,4>{-8,14,22,22},std::array<double,4>{14,44,21,17},std::array<double,4>{44,53,17,5}})m.body.push_back({q.height+(up?b[0]:-b[1]),q.height+(up?b[1]:-b[0]),c.x,c.z,c.x,c.z,up?b[2]:b[3],up?b[3]:b[2],0,0,Wagon,q.seed*97u+unsigned(q.lane)*13u,false});}
    return m;
}
inline bool watch_(){static const bool on=[]{const char* e=std::getenv("PERI_CIV_CABLE_WATCH");return e&&*e=='1';}();return on;}      // lamps on the catwalks of plant and stores
struct View {P3 eye;double time,pixel;Riding ride;std::shared_ptr<const Tree> moving;const Wheel* town=nullptr;double away=0;};      // town: decided once per picture; away: metres to the middle of the ring
// The last results by exact key. Finding a place is short and under the lock; the work is done outside it, and only threads that need this very result wait for it. An entry pushed out lives on as long as somebody uses it.
#ifndef CABLE_KEEP
#define CABLE_KEEP 64
#endif
template<class Key,class Value,int many=CABLE_KEEP> struct Keep {
    struct Entry {Key key;std::once_flag once;std::shared_ptr<const Value> value;explicit Entry(const Key& k):key(k){}};
    std::mutex door;std::array<std::shared_ptr<Entry>,size_t(many)> slot;size_t next=0;
    template<class Make> std::shared_ptr<const Value> get(const Key& key,Make make){
        std::shared_ptr<Entry> e;{std::lock_guard<std::mutex> hold(door);for(const auto& s:slot)if(s&&s->key==key){e=s;break;}if(!e){e=std::make_shared<Entry>(key);slot[next++%slot.size()]=e;}}
        std::call_once(e->once,[&]{e->value=make();});return e->value;
    }
};
// One car per type and seed, kept: the menu offers 18. A second player asking for the same one waits until it is made.
inline std::shared_ptr<const Car> carOf(int type,unsigned seed){static Keep<std::array<unsigned,2>,Car,18> kept;const std::array<unsigned,2> id{unsigned(std::clamp(type,0,2)),seed};
    return kept.get(id,[&]{const auto t0=std::chrono::steady_clock::now();auto q=std::make_shared<Car>();q->make(carRecord(int(id[0])),seed);if(std::getenv("PERI_CIV_CABLE_TELL"))std::fprintf(stderr,"cable: car %u.%u built in %.2f s\n",id[0],seed,std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count());return q;});}
static std::shared_ptr<const View> prepareNew(const double e[3],double time,double pixel,const Riders* riders=nullptr){
    tree();auto v=std::make_shared<View>();v->eye={e[0],e[1],e[2]};v->time=time;v->pixel=pixel;v->town=wheelBuilt();v->away=len_(len_(e[0],e[2]),e[1]-wheelOf().mid);
    // Until the menu starts a ride: PERI_CIV_CABLE_RIDE=seconds of the full ride, or PERI_CIV_CABLE_CAR=height, one car on lane 0.
    const char *ride=std::getenv("PERI_CIV_CABLE_RIDE"),*still=std::getenv("PERI_CIV_CABLE_CAR");
    const auto sit=[&](const std::shared_ptr<const Car>& made,const Placed& s){Riding& r=v->ride;r.car=made;r.at={s.at.x,s.at.y,s.at.z};r.side={s.side.x,s.side.y,s.side.z};r.up={s.up.x,s.up.y,s.up.z};r.out={s.out.x,s.out.y,s.out.z};
        r.eye=r.to(v->eye-r.at);r.inside=len_(r.eye.x,r.eye.z)<made->rec.glass&&r.eye.y>0&&r.eye.y<made->rec.high;};
    if(riders){if(riders->own.lane>=0)sit(carOf(riders->own.type,riders->own.seed),placed(riders->own.lane,riders->own.height,riders->own.roll));}
    else if(ride||still){
        static const std::shared_ptr<const Car> made=[]{const char* s=std::getenv("PERI_CIV_CABLE_SEED");const char* type=std::getenv("PERI_CIV_CABLE_TYPE");return carOf(type?std::atoi(type):0,unsigned(s?std::atoi(s):1));}();
        const Placed s=ride?placed(0,fullRide().height(std::atof(ride)),fullRide().roll(std::atof(ride))):placed(0,std::atof(still),0);
        sit(made,s);
    }
    static const bool cars=[]{const char* c=std::getenv("PERI_CIV_CABLE_CARS");return !(c&&*c=='0');}();
    if(cars)v->moving=std::make_shared<Tree>(traffic(Record{},time,v->ride.car?&v->ride.at:nullptr,riders));return v;
}
// With several players the strips of their pictures alternate; one slot (as in the renderer) would build everything anew for every strip. The ring is part of the key: a view made before it was built must not come back.
std::shared_ptr<const View> prepare(const double e[3],double time,double pixel){
    struct Key {std::array<double,5> at;const Wheel* town;bool operator==(const Key& o)const{return at==o.at&&town==o.town;}};
    static Keep<Key,View,16> kept;return kept.get(Key{{e[0],e[1],e[2],time,pixel},wheelSlot().load(std::memory_order_acquire)},[&]{return prepareNew(e,time,pixel);});
}
// With riders. Whatever cannot be drawn (no such lane, no number) is left out here, so nothing behind this has to ask again. Everybody rides nowhere: the picture without riders, from the same store.
std::shared_ptr<const View> prepare(const double e[3],double time,double pixel,const Riders* asked){
    const auto good=[](const Rider& q){return q.lane>=0&&q.lane<civ::trunk::lanes&&std::isfinite(q.height+q.roll);};
    Rider own;std::vector<Rider> others;if(asked){if(good(asked->own))own=asked->own;for(int i=0;i<asked->count&&others.size()<64;++i)if(good(asked->others[i]))others.push_back(asked->others[i]);}
    if(own.lane<0&&others.empty())return prepare(e,time,pixel);
    struct Key {std::array<double,5> at;const Wheel* town;std::vector<double> who;bool operator==(const Key& o)const{return at==o.at&&town==o.town&&who==o.who;}};Key key{{e[0],e[1],e[2],time,pixel},wheelSlot().load(std::memory_order_acquire),{}};
    const auto note_=[&](const Rider& q){for(double x:{double(q.lane),double(q.type),double(q.seed),q.height,q.roll})key.who.push_back(x);};note_(own);for(const auto& q:others)note_(q);
    static Keep<Key,View,16> kept;return kept.get(key,[&]{const Riders all{own,others.data(),int(others.size())};return prepareNew(e,time,pixel,&all);});
}
double warm();
double lamplight(const View&);double lamplight(const View&,float*);
inline const Body personTag{0,1,0,0,0,0,1,1,0,0,Hull,2,false};
// People on the avenue 580 m from the middle of the land, in the eye's own segment: forms of the shared set, standing on the ground, heads towards the axis.
struct Crowd {
    std::vector<std::shared_ptr<const civcity::Form>> form;
    Crowd(){for(unsigned i=0;i<14;++i)form.push_back(civ::life::streetPerson(i%5==0?"talker":i%5==1?"listener":i%5==2?"walker":i%5==3?"speaker":"stander",311+i*77,1+i*.7));
        // Where everybody stands and which way they face, worked out once: 360 segments of up to 150.
        const Wheel& w=great();stand.resize(w.kindOf.size()*150);for(int i=0;i<int(w.kindOf.size());++i){if(!Wheel::hasLand(w.kindOf[size_t(i)]))continue;const bool station=w.kindOf[size_t(i)]>=Wheel::Fore0;for(int k=0;k<(station?150:70);++k){const unsigned id=unsigned(i*150+k);const int kind=w.kindOf[size_t(i)];const auto& sq=w.square[size_t(kind)];P at;
            if(station){const double side=kind==Wheel::Fore0?1:-1;at={side*(-335+48+530*chance(id,1)),13.115,Wheel::railZ-180+90*(k%5)+(chance(id,2)-.5)*22};}else if(k%2&&!sq.empty()){const auto& s=sq[size_t(k/2)%sq.size()];const double u=6.2832*chance(id,1),m=s[2]*(.55+.42*chance(id,2));at={s[0]+m*std::cos(u),.08,s[1]+m*std::sin(u)};}else{const double x=-w.half+8+(k+chance(id,1)*.8)*11;at={x,.06,w.promenade(kind,x)+(chance(id,2)-.5)*9};}const double a=chance(id,3)*6.2832,cs=std::cos(a),sn=std::sin(a);stand[size_t(id)]={at,cs,sn};}}
        // Field hands: in every segment up to twelve fields with three to seven people each, in a loose line across the rows. One ball round each group is asked first, so far groups cost nothing.
        gang.resize(w.kindOf.size());if(Wheel::tilled())for(int i=0;i<int(w.kindOf.size());++i){const int kind=w.kindOf[size_t(i)];if(!Wheel::hasLand(kind)||size_t(kind)>=w.plots.size()||w.plots[size_t(kind)].empty())continue;const auto& all=w.plots[size_t(kind)];int first_=0;while(first_<int(all.size())&&all[size_t(first_)].y>=0)++first_;for(int g=0;g<12+first_;++g){const unsigned id=unsigned(900000+i*600+g*20);const auto& f=all[size_t(g<first_?g:chance(id,1)*(double(all.size())-.001))];const double floor_=f.y>=0?f.y:.40;Gang q;q.first=int(hand.size());const int n=3+int(chance(id,2)*4.99);const double u0=(chance(id,3)-.5)*1.6*(f.hx-6);double far_=0;q.at={f.x+f.cs*u0,.9,f.z+f.sn*u0};
            for(int k=0;k<n;++k){const unsigned me=id+unsigned(k)+1;const double u=u0+(chance(me,4)-.5)*5,v=((k+.5+(chance(me,5)-.5)*.6)/n*2-1)*std::min(f.hz-1.5,9.),a=chance(me,6)*6.2832;const P at{f.x+f.cs*u-f.sn*v,floor_,f.z+f.sn*u+f.cs*v};far_=std::max(far_,(at-q.at).size());hand.push_back({at,std::cos(a),std::sin(a)});}q.n=n;q.r=far_+1.6;gang[size_t(i)].push_back(q);}}
        // The camp before the building site: people on the path and before the huts. The wall stands in the next segment, the ground is this one's.
        if(Wheel::bulk())for(int i=0;i<int(w.kindOf.size());++i)if(w.kindOf[size_t(i)]==Wheel::KeelEnd)for(int e:{-1,1}){const int j=(i+e+int(w.kindOf.size()))%int(w.kindOf.size());if(!Wheel::hasLand(w.kindOf[size_t(j)]))continue;const auto A=w.chart(i),B=w.chart(j);const double x0=w.rec.R*std::tan(M_PI/w.segments)-30;
            for(double X:{Wheel::railZ*-1.,-2100.,1900.})for(int g=0;g<22;++g){const unsigned id=unsigned(2400000+(e+1)*3000+int(X+3000)*7+g*20);const double x=X+(chance(id,1)*2-1)*330,z=-262+20*std::sin(x/97.)+11*std::sin(x/41.+1.3)+(chance(id,2)<.6?0.:(chance(id,3)*2-1)*24);Gang q;q.first=int(hand.size());q.n=1+int(chance(id,4)*3.99);double far_=0;
                for(int m=0;m<q.n;++m){const unsigned me=id+unsigned(m)+1;const double xm=x+m*.9+chance(me,5)*.5,zm=z+(chance(me,6)-.5)*2.2,a=chance(me,7)*6.2832;const P l{-(x0-zm),std::max(0.,(-zm-30)*.01745)+.32,-xm},v=A.at+A.x*l.x+A.y*l.y+A.z*l.z-B.at;const P at{v.dot(B.x),v.dot(B.y),v.dot(B.z)};if(!m)q.at=at+P{0,.9,0};far_=std::max(far_,(at-q.at).size());hand.push_back({at,std::cos(a),std::sin(a)});}q.r=far_+1.6;gang[size_t(j)].push_back(q);}}
        // The way to the gate: small groups on the slab walks and between the stalls on both sides of the viaduct, a few on the carriageway.
        if(Wheel::bulk())for(int i=0;i<int(w.kindOf.size());++i)if(w.kindOf[size_t(i)]==Wheel::Fore0)for(int e:{-1,1})for(int g=0;g<26;++g){const unsigned id=unsigned(1400000+i*1200+(e+1)*300+g*20);const double way=chance(id,1),z0=way<.42?29.4:way<.62?11.7:way<.92?37.5:20,wide=way<.42?2.4:way<.62?1.2:way<.92?3.6:4.;const double x0=-352+(g+chance(id,2))*7.4;Gang q;q.first=int(hand.size());q.n=1+int(chance(id,3)*4.99);q.at={x0,.9,Wheel::railZ+e*z0};double far_=0;const bool walk=chance(id,6)<.5;const double turn=chance(id,7)<.5?0:M_PI;
            for(int k=0;k<q.n;++k){const unsigned me=id+unsigned(k)+1;const double u=(k-(q.n-1)*.5)*.95+(chance(me,4)-.5)*.5,v=(chance(me,5)-.5)*wide,a=walk?turn+(chance(me,6)-.5)*.5:chance(me,6)*6.2832;const P at{x0+u,way<.62?.17:.05,Wheel::railZ+e*z0+v};far_=std::max(far_,(at-q.at).size());hand.push_back({at,std::cos(a),std::sin(a)});}q.r=far_+1.6;gang[size_t(i)].push_back(q);}
    }
    struct Gang {P at;double r=0;int first=0,n=0;};std::vector<std::vector<Gang>> gang;
    struct Stand {P at;double cs=1,sn=0;};std::vector<Stand> stand,hand;
    bool trace(P o,P d,double far,double pixel,civcity::FormHit& best,P3 n[2],double& t)const{
        const Wheel& w=great();const double r=len_(o.x,o.z);if(r>w.rec.R+5||r<w.rec.R-400||std::abs(o.y)>w.rec.wide/2)return false;const int i=w.segmentAt(o.x,o.z);if(!Wheel::hasLand(w.kindOf[size_t(i)]))return false;const auto c=w.chart(i);const P q=o-c.at,O{q.dot(c.x),q.dot(c.y),q.dot(c.z)},D{d.dot(c.x),d.dot(c.y),d.dot(c.z)};bool hit=false;t=far;
        const bool station=w.kindOf[size_t(i)]>=Wheel::Fore0;const auto one=[&](const Stand& now,unsigned id){const auto& f=*form[size_t(id*7u%14u)];const P at=now.at;const double cs=now.cs,sn=now.sn;const P v=O-at,A{v.x*cs-v.z*sn,v.y,v.x*sn+v.z*cs},B{D.x*cs-D.z*sn,D.y,D.x*sn+D.z*cs};
            double lo=.02,hi=t;const double a0[3]={A.x,A.y,A.z},b0[3]={B.x,B.y,B.z},l0[3]={f.lo.x,f.lo.y,f.lo.z},h0[3]={f.hi.x,f.hi.y,f.hi.z};for(int e=0;e<3;++e){const double g=1/(std::abs(b0[e])<1e-12?1e-12:b0[e]);double p=(l0[e]-a0[e])*g,s=(h0[e]-a0[e])*g;if(p>s)std::swap(p,s);lo=std::max(lo,p);hi=std::min(hi,s);}if(lo>hi)return;
            civcity::FormHit g;if(!f.trace(A,B,.02,t,pixel,g)||g.t>=t)return;t=g.t;best=g;hit=true;const auto out=[&](P m){const P u{m.x*cs+m.z*sn,m.y,m.z*cs-m.x*sn};const P s=c.x*u.x+c.y*u.y+c.z*u.z;return P3{s.x,s.y,s.z};};n[0]=out(g.flat);n[1]=out(g.normal);};
        for(int k=0;k<(station?150:70);++k){const unsigned id=unsigned(i*150+k);one(stand[size_t(id)],id);}
        for(const Gang& q:gang[size_t(i)]){const P v=q.at-O;const double m=v.dot(D);if(v.dot(v)-m*m>q.r*q.r||m<-q.r||m>t+q.r)continue;for(int k=0;k<q.n;++k)one(hand[size_t(q.first+k)],unsigned(q.first+k)*3u+1);}
        return hit;}
};
inline const Crowd& crowd(){static const Crowd c;return c;}
inline const Body farTag{0,1,0,0,0,0,1,1,0,0,Wheeled,1,false},threadTag{0,1,0,0,0,0,1000,1000,0,0,Thread,7,true,1,0,false,0,400};
// The halls: the closed one at the ring stop, lane 0, before the car rolls over, and one with an open front on every lane where the ride begins. They stand still in the elevator's axes.
struct Docked {std::shared_ptr<const RingHall> made;const RingHall& hall;P3 at,side,out;P to(P3 v)const{return hall.into({v.dot(side),v.y,v.dot(out)});}P3 from(P v)const{const P q=hall.out(v);return side*q.x+P3{0,q.y,0}+out*q.z;}
    Docked(std::shared_ptr<const RingHall> h,int lane,double y):made(std::move(h)),hall(*made){const Placed s=placed(lane,y,0);at={s.at.x,s.at.y,s.at.z};side={s.side.x,s.side.y,s.side.z};out={s.out.x,s.out.y,s.out.z};}};
inline const std::vector<Docked>& halls(){static const std::vector<Docked> q=[]{std::vector<Docked> l;const auto one=[](double open){auto h=std::make_shared<RingHall>();StopRecord r;r.open=open;h->make(r,7);return std::shared_ptr<const RingHall>(h);};l.reserve(1+civ::trunk::lanes);l.emplace_back(one(0),0,civ::trunk::Shape{}.ring);const auto low=one(3);for(int k=0;k<civ::trunk::lanes;++k)l.emplace_back(low,k,fullRide().k.front().h);return l;}();return q;}
inline const Docked& hallAt(const P3& p){const auto& l=halls();const Docked* b=&l[0];double m=1e300;for(const Docked& q:l)if(const double s=(p-q.at).dot(p-q.at);s<m){m=s;b=&q;}return *b;}      // the hall a point belongs to
template<class Use> inline void hallsOn(const P3& eye,const P3& d,double far,const Use& use){for(const Docked& q:halls()){const P3 c=q.at-eye;const double r2=c.dot(c),k=c.dot(d);if(r2>3.6e9||k<-120||k>far+120||r2-k*k>1.44e4)continue;use(q);}}      // those a ray comes near
inline const Body stopTag{0,1,0,0,0,0,1,1,0,0,Hull,3,false},glassTag{0,1,0,0,0,0,1,1,0,0,Hull,4,false};
// Seen from outside the car: does the hall stand in front of it?
inline bool hallFirst(const P3& eye,const P3& d,double far,double pixel){bool hit=false;hallsOn(eye,d,far,[&](const Docked& q){RingHall::Near g;hit=hit||q.hall.nearest(q.to(eye-q.at),q.to(d),far,pixel,g);});return hit;}
struct Layers {RingHall::Near stop;double pane=0;int n=0;Hit h[24];civ::Found ring,proxy;double share=0;bool filled=false;civcity::FormHit person;P3 personN[2];DeckStore decks;};      // share: how much of the wheel is seen as its real parts, 1 near by, 0 far away
#include "civ-cable-window.hpp"
inline double stripe(double s,double period,double on,double w);
// THE ROOF'S RIBS FROM FAR AWAY. A rib of the far form is 34 m wide, a purlin 14 m: once a pixel is about as wide, one ray hits or misses, and the roof becomes dashed lines that flicker. From 8 m a pixel on single rays
// pass through them, and where the look crosses the roof they come back with their exact share of the pixel. PERI_CIV_CABLE_RIBS=1.
static bool ribs_(){static const bool q=[]{const char* e=std::getenv("PERI_CIV_CABLE_RIBS");return e&&*e=='1';}();return q;}
// WHAT IS THINNER THAN A PIXEL, AND THE EDGE OF A LONG SHADOW (PERI_CIV_CABLE_AFAR=1).
static bool afar_(){static const bool q=[]{const char* e=std::getenv("PERI_CIV_CABLE_AFAR");return e&&*e=='1';}();return q;}
// The share of a sun's disc that the ring leaves open at a place outside it: spokes, hub, trunk, harbours. Far from the edge no ray is needed; near it the rays to the disc's rim decide.
static double ringSun(int slot,P3 p,P3 d){
    const auto& q=great().rec;const P3 o{p.x,p.y-wheelOf().mid,p.z};const double A=d.x*d.x+d.z*d.z,B=o.x*d.x+o.z*d.z,rr=o.x*o.x+o.z*o.z,edge=q.wide/2+q.rim,in_=q.R-q.wall-60,out_=q.R+2700;const bool on_=rr>in_*in_&&rr<out_*out_&&std::abs(o.y)<edge+1200;
    if(A<1e-9)return on_?great().openFar(slot,{o.x,o.y,o.z},{d.x,d.y,d.z},40,9.2e4):1;
    if(!on_){      // where the look is between the ring's inner and outer radius: once or twice
        const auto root=[&](double r,double& a,double& b){const double D=B*B-A*(rr-r*r);if(D<=0)return false;const double k=std::sqrt(D);a=(-B-k)/A;b=(-B+k)/A;return true;};double a1,b1,a0,b0;if(!root(out_,a1,b1)||b1<=0)return 1;const bool inner=root(in_,a0,b0);double part[2][2]={{a1,b1},{1,0}};if(inner){part[0][1]=a0;part[1][0]=b0;part[1][1]=b1;}
        bool near_=false;for(const auto& e:part){const double a=std::max(0.,e[0]),b=e[1];if(b<=a)continue;const double y0=o.y+d.y*a,y1=o.y+d.y*b,wide=edge+80+.008*b;if(std::max(y0,y1)>-wide&&std::min(y0,y1)<wide)near_=true;}
        if(!near_)return 1;}
    return great().openFar(slot,{o.x,o.y,o.z},{d.x,d.y,d.z},on_?40:1,1.4e5);}
static double meshShare(double foot){const double t=std::clamp((10-foot)/6,0.,1.);return 1-t*t*(3-2*t);}      // what the real girders (fade: bare, 4 to 10 m a pixel) leave to their exact share
static double ribShare(double foot){const double t=std::clamp((foot-8)/8,0.,1.);return t*t*(3-2*t);}
static bool ribbed(int k){return !Wheel::empty(k)&&k!=Wheel::Keel&&k!=Wheel::KeelEnd&&k!=Wheel::Garden0&&k!=Wheel::Garden1;}
static double thinBox(double part,double foot){if(!afar_())return 1.5;const double t=std::clamp((1-part/foot)/.6,0.,1.);return 1.5+4*t*t*(3-2*t);}      // over how many pixels the mean goes: 1.5 while the part is a pixel wide, 5.5 once it is narrower than .4 of one
static bool gardenRoof(int k){return k==Wheel::Garden0||k==Wheel::Garden1;}
static bool onArch(const WheelRecord& q,double x,double y,double z,double rise=640){      // on the roof itself, inside the side walls: the plate along the edge is no rib
    const double Y=q.wide/2+60,u=y/Y;return std::abs(y)<q.wide/2-30&&std::abs(std::hypot(x,z)-(q.R-q.wall-40-rise*std::sqrt(std::max(0.,1-u*u))))<45;}
struct RoofCross {double t,share;P3 n;};
static int roofLines(const Wheel& w,P3 e,P3 d,double far,double pixel,RoofCross (&out)[4],bool garden=false){      // e: from the ring's middle
    const auto& q=w.rec;const double Y=q.wide/2+60,r1=q.R-q.wall-40,rise=garden?920:640,arcs=garden?44:26,r0=r1-rise;double a=8/pixel,b=far;
    if(std::abs(d.y)<1e-12){if(std::abs(e.y)>=Y)return 0;}else{double p=(-Y-e.y)/d.y,z=(Y-e.y)/d.y;if(p>z)std::swap(p,z);a=std::max(a,p);b=std::min(b,z);}if(b<=a)return 0;
    const double A=d.x*d.x+d.z*d.z,B=e.x*d.x+e.z*d.z,rr=e.x*e.x+e.z*e.z;if(A<1e-12)return 0;const double D=B*B-A*(rr-r1*r1);if(D<=0)return 0;const double k_=std::sqrt(D);a=std::max(a,(-B-k_)/A);b=std::min(b,(-B+k_)/A);if(b<=a)return 0;
    double part[2][2]={{a,b},{0,0}};const double D0=B*B-A*(rr-r0*r0);if(D0>0){const double g=std::sqrt(D0);part[0][1]=std::min(b,(-B-g)/A+1);part[1][0]=std::max(a,(-B+g)/A-1);part[1][1]=b;}
    const auto over=[&](double t){const double x=e.x+d.x*t,z=e.z+d.z*t,y=e.y+d.y*t,u=y/Y;return std::sqrt(x*x+z*z)-(r1-rise*std::sqrt(std::max(0.,1-u*u)));};int n=0;
    for(const auto& p:part){if(p[1]<=p[0])continue;const int S=10;double t0=p[0],f0=over(t0);for(int i=1;i<=S&&n<4;++i){double t1=p[0]+(p[1]-p[0])*i/S,f1=over(t1);if((f0<0)!=(f1<0)){
            double lo=t0,hi=t1,fl=f0,fh=f1;for(int j=0;j<8;++j){const double m=j&1?.5*(lo+hi):lo+(hi-lo)*fl/(fl-fh),fm=over(m);if((fm<0)==(fl<0)){lo=m;fl=fm;}else{hi=m;fh=fm;}}
            const double t=.5*(lo+hi),foot=t*pixel;const P3 at=e+d*t;const int s=w.segmentAt(at.x,at.z),k=w.kindOf[size_t(s)];if((garden?gardenRoof(k):ribbed(k))&&std::abs(at.y)<q.wide/2-30){
                const double r=std::hypot(at.x,at.z),ca=-at.y/Y,sa=std::sqrt(std::max(1e-4,1-ca*ca)),along=std::sqrt(Y*Y*sa*sa+rise*rise*ca*ca);      // metres of roof per unit of the arch's angle
                const P3 out_{at.x/r,0,at.z/r},side=P3{-out_.z,0,out_.x};P3 arch=(P3{0,Y*sa,0}-out_*(rise*ca)).unit();P3 nn{arch.y*side.z-arch.z*side.y,arch.z*side.x-arch.x*side.z,arch.x*side.y-arch.y*side.x};nn=nn.unit();
                const double c=std::max(.04,std::abs(nn.dot(d))),lx=std::sqrt(1+d.dot(side)*d.dot(side)/(c*c)),la=std::sqrt(1+d.dot(arch)*d.dot(arch)/(c*c));      // a slanting look stretches the pixel on the roof, and what a round rib hides of it, alike
                const double P_=M_PI*r/w.segments,x=std::atan2(at.z,at.x)*r+P_*.5+4*M_PI*r,wide=std::min(P_,(34+(afar_()?4.8:0.))*lx);const double cx=stripe(x+wide/2,P_,wide/P_,thinBox(34,foot)*foot*lx);
                double cz=0;if(k!=Wheel::Ribs){const double period=3*M_PI/arcs*along,w2=std::min(period,14*la),z=(std::acos(std::clamp(ca,-1.,1.))*arcs/M_PI-2)/3*period+4*period;cz=stripe(z+w2/2,period,w2/period,thinBox(14,foot)*foot*la);}
                const double share=1-(1-cx)*(1-cz);if(share>1e-4){P3 m=arch*d.dot(arch)-d;if(m.size()<1e-6)m=nn;out[n++]={t,share,m.unit()};}}}
        t0=t1;f0=f1;}}
    return n;
}
// The open frame of keel and ribs: long girders 98 m apart, cross girders 222 m apart, above and below, and the posts between them.
static bool meshed(int k){return k==Wheel::Keel||k==Wheel::KeelEnd||k==Wheel::Ribs;}
static bool inMesh(const Wheel& w,double x,double y,double z,int mat){if(mat==civ::Dark||mat==civ::Lamp||mat==Wheel::Weld)return false;const double r=std::hypot(x,z);return r>w.rec.R+24&&r<w.rec.R+w.rec.deep+4&&std::abs(y)<w.rec.wide/2-1&&meshed(w.kindOf[size_t(w.segmentAt(x,z))]);}
static int meshLines(const Wheel& w,P3 e,P3 d,double far,double pixel,RoofCross (&out)[4]){
    const auto& q=w.rec;const double A=d.x*d.x+d.z*d.z,B=e.x*d.x+e.z*d.z,rr=e.x*e.x+e.z*e.z;if(A<1e-12)return 0;int n=0;
    for(int low=0;low<2;++low){const double r=low?q.R+q.deep-36:q.R+47,D=B*B-A*(rr-r*r);if(D<=0)continue;const double k_=std::sqrt(D);
        for(int side_=-1;side_<2;side_+=2){const double t=(-B+side_*k_)/A,foot=t*pixel;if(foot<4||t>=far)continue;const P3 at=e+d*t;if(std::abs(at.y)>q.wide/2)continue;const int s=w.segmentAt(at.x,at.z),k=w.kindOf[size_t(s)];if(!meshed(k))continue;
            const P3 o_{at.x/r,0,at.z/r},g{-o_.z,0,o_.x};const double c=std::max(.03,std::abs(o_.dot(d))),tg=std::abs(d.dot(g))/c,ty=std::abs(d.y)/c;      // how far a girder's height pushes its cover sideways
            const double px=2*M_PI*r/w.segments/8,wx=std::min(px,(low?20.:16.)+(low?44:30)*tg),x=std::atan2(at.z,at.x)*r+4*M_PI*r-.5*px+wx/2,cx=stripe(x,px,wx/px,thinBox(low?20:16,foot)*foot*std::sqrt(1+tg*tg));
            const double pz=low||k==Wheel::Ribs?222:666,wz=std::min(pz,(low?22.:18.)+30*ty),z=at.y+q.wide/2-60+wz/2+4*pz,cz=stripe(z,pz,wz/pz,thinBox(low?22:18,foot)*foot*std::sqrt(1+ty*ty));
            const double posts=low?std::min(1.,14*(q.deep-78)*std::sqrt(tg*tg+ty*ty)/(444.*98)):0,share=1-(1-cx)*(1-cz)*(1-posts);if(share>1e-4&&n<4)out[n++]={t,share,o_.dot(d)>0?o_*-1.:o_};}}
    return n;
}
static void layers(const View& v,P3 d,double far,double pixel,Layers& l){
    const DeckKeeping keeping(&l.decks);
    // THE LINE. Once a pixel is wider than about the bundle, all its strands, floors and cabins become one thread with their mean colour and light.
    // It is never thinner than about a third of a pixel (the user's wish: a small line till the very max) and its edge is a tent two pixels wide, so its light doesn't jump from pixel to pixel.
    static const Record rec;double thread=0;{
        const double ww=d.x*d.x+d.z*d.z,tc=ww>1e-14?-(v.eye.x*d.x+v.eye.z*d.z)/ww:0;if(tc>1&&tc<far){
            const double foot=pixel*tc,y=v.eye.y+d.y*tc,knot=rec.shape.top-rec.shape.knot,q0=std::clamp((y-knot)/20e3,0.,1.),W=.95*radius(rec,std::min(y,knot))*(1-q0)+.42*civ::trunk::rope(std::max(0.,y),rec.shape)*q0,m=std::clamp((foot/W-.5)/1.5,0.,1.);
            thread=m*m*(3-2*m);if(thread>0){
                const double q=(v.eye.x*d.z-v.eye.z*d.x)/std::sqrt(ww)/foot,H=std::sqrt(W*W+.18*.18*foot*foot)/foot,wy=foot/std::sqrt(ww);const auto sum=[](double s){s=std::clamp(s,-1.,1.);return s<0?.5*(1+s)*(1+s):1-.5*(1-s)*(1-s);};
                const double a=thread*(sum(H-q)-sum(-H-q))*std::clamp(y/wy+.5,0.,1.)*std::clamp((rec.shape.top-y)/wy+.5,0.,1.);
                if(a>1e-6){Hit& h=l.h[l.n++];h={};h.t=tc;h.alpha=std::min(1.,a);h.b=&threadTag;h.foot=foot;h.along=y;h.round=W;h.n=P3{-d.x,0,-d.z}.unit();}}}
    }
    const auto insert=[&](const Hit& h){if(l.n==24&&h.t>=l.h[23].t)return;int i=l.n<24?l.n++:23;while(i>0&&l.h[i-1].t>h.t){l.h[i]=l.h[i-1];--i;}l.h[i]=h;};
    // The great wheel. Near: its real parts. Where they become finer than a pixel: big plain bodies that wear stored pictures of the same parts. Very far: bodies of revolution with exact coverage.
    const WheelRecord& w=wheelOf();if(v.town&&std::max(0.,v.away-6e4)*pixel<2100){      // 2,100 m a pixel: from there on the plain hull stands alone (it has its full share from 2,000 m)
        const P o{v.eye.x,v.eye.y-w.mid,v.eye.z},e{d.x,d.y,d.z};const auto hit=[&](const civ::Found& f,double alpha,const Body* b){Hit h{};h.t=f.t;h.alpha=alpha;h.b=b;h.foot=f.t*pixel;h.n=P3{f.n.x,f.n.y,f.n.z}.unit();if(h.n.dot(d)>0)h.n=h.n*-1.;return h;};
        l.ring={};l.ring.t=std::min(far,16/pixel);double share=0;Wheel::ray()=pixel;civ::Forest::foot()=-1;civ::Forest::unit()=pixel;Wheel::now()=v.time;const bool near_=great().trace(o,e,.05,l.ring);
        // Down to which width of a pixel the real parts alone are drawn, and from which the plain bodies alone.
        const auto fade=[&](P p,double foot,int mat){const double r=std::hypot(p.x,p.z);const bool land=r<w.R+35&&r>w.R-220&&std::abs(p.y)<w.wide/2-2,roof=r<w.R-w.wall-10;const bool dot_=mat==civ::Lamp;const int sort=great().kindOf[size_t(great().segmentAt(p.x,p.z))];const bool bare=sort==Wheel::Keel||sort==Wheel::KeelEnd||sort==Wheel::Ribs;const bool wall_=Wheel::bulk()&&Wheel::walled(sort)&&r<w.R-14&&[&]{const auto c=great().chart(great().segmentAt(p.x,p.z));return (p-c.at).dot(c.x)*(sort==Wheel::GapFirst?1:-1)>great().half-(w.R-r>440?420:190);}();const bool side_=Wheel::bulk()&&!wall_&&Wheel::hasLand(sort)&&std::abs(p.y)>w.wide/2-140&&r<w.R-74&&r>w.R-w.wall;
            const double a=dot_?.06:wall_?.8:side_?1.1:bare?4:land?3:roof?1.5:.6,b=dot_?.35:wall_?2.2:side_?2.6:bare?10:land?8:roof?5:1.6,s=std::clamp((b-foot)/(b-a),0.,1.);return s*s*(3-2*s);};
        if(near_)share=fade(o+e*l.ring.t,l.ring.t*pixel,l.ring.mat);
        if(share<.999){l.proxy={};l.proxy.t=std::min(far,2100/pixel);
            // The plain bodies fill openings of the real wall. So they begin only where the real parts no longer decide alone; behind a real part that is only partly seen, from 60 m before it.
            // Where the real parts leave the way free, the plain body comes in with the same width of a pixel with which the real wall beside it goes: an opening closes slowly, not at a line.
            const bool real_=near_&&(share>0||!ribs_());double begin=std::max(.05,near_?std::min(.6/pixel,l.ring.t-60):.6/pixel);
#ifdef HOLES
            if(holeRule==0)begin=.05;if(holeRule==1)begin=std::max(.05,near_?std::min(.3/pixel,l.ring.t-60):.3/pixel);
#endif
            bool plain_=great().traceFar(o,e,begin,l.proxy);double gone=0;
            // Through an opening the look goes on to what stands behind it. (One record per ray: where the opening is more than half open, the thing behind counts.)
            for(int k=0;plain_;++k){const bool frame_=afar_()&&l.proxy.t*pixel>4&&[&]{const P q_=o+e*l.proxy.t;return inMesh(great(),q_.x,q_.y,q_.z,l.proxy.mat);}();if(!frame_&&real_&&l.proxy.t>=l.ring.t-60){gone=0;break;}
#ifdef HOLES
                if(holeRule<2||(holeRule==2&&near_))break;
#endif
                gone=fade(o+e*l.proxy.t,l.proxy.t*pixel,-1);bool rib=false;if(ribs_()&&l.proxy.mat==Wheel::Skin1&&l.proxy.t*pixel>8){const P q_=o+e*l.proxy.t;const int k_=great().kindOf[size_t(great().segmentAt(q_.x,q_.z))];if((ribbed(k_)&&onArch(w,q_.x,q_.y,q_.z))||(afar_()&&gardenRoof(k_)&&onArch(w,q_.x,q_.y,q_.z,920))){rib=true;gone=std::max(gone,ribShare(l.proxy.t*pixel));}}
                if(frame_){rib=true;gone=1;}
                if(gone<=.5||k==(rib?9:4))break;
#ifdef HOLES
                if(holeRule==2)break;
#endif
                civ::Found next;next.t=std::min(far,2100/pixel);const double on=real_&&!frame_?std::min(l.proxy.t+60,l.ring.t-60):l.proxy.t+60;if(!great().traceFar(o,e,on,next)){if(frame_||(rib&&ribShare(l.proxy.t*pixel)>=1))gone=1;break;}l.proxy=next;}
            if(plain_){const double foot=l.proxy.t*pixel,s=std::clamp((2000-foot)/1300,0.,1.),a=s*s*(3-2*s)*(1-gone);
                // Both shares stay right whichever of the two lies in front.
                const bool front=l.proxy.t<l.ring.t&&share>0;if(a>0)insert(hit(l.proxy,front?a*(1-share):a,&farTag));if(share>0)insert(hit(l.ring,front?1:share,nullptr));if(a>.999)far=std::max(l.proxy.t,share>0?l.ring.t:0)+.01;}
            else if(share>0)insert(hit(l.ring,share,nullptr));}
        else{insert(hit(l.ring,1,nullptr));far=l.ring.t+.01;}
        l.share=share;
        if(ribs_()&&far*pixel>8)for(int garden=0;garden<(afar_()?2:1);++garden){RoofCross c[4];const int n=roofLines(great(),P3{o.x,o.y,o.z},d,far,pixel,c,garden==1);for(int i=0;i<n;++i){const double foot=c[i].t*pixel,s=std::clamp((2000-foot)/1300,0.,1.),a=c[i].share*ribShare(foot)*s*s*(3-2*s);if(a<1e-4||c[i].t>=far)continue;Hit h{};h.t=c[i].t;h.alpha=a;h.b=&farTag;h.foot=foot;h.n=c[i].n;h.rib=true;insert(h);}}
        if(afar_()&&far*pixel>4){RoofCross c[4];const int n=meshLines(great(),P3{o.x,o.y,o.z},d,far,pixel,c);for(int i=0;i<n;++i){const double foot=c[i].t*pixel,s=std::clamp((2000-foot)/1300,0.,1.),b_=c[i].share*s*s*(3-2*s);if(b_<1e-4||c[i].t>=far)continue;
            // one girder, two forms: together they cover the pixel as often as it does, whichever of the two is met first
            Hit* real__=nullptr;for(int j=0;j<l.n;++j)if(!l.h[j].b)real__=&l.h[j];double a=b_*meshShare(foot);if(real__&&share<1){if(real__->t<=c[i].t)a=b_;else if(a>0&&a<.999)real__->alpha=std::min(1.,real__->alpha/(1-a));}if(a<1e-4)continue;Hit h{};h.t=c[i].t;h.alpha=a;h.b=&farTag;h.foot=foot;h.n=c[i].n;h.rib=h.mesh=true;insert(h);}}
        {civcity::FormHit g;P3 n[2];double t;if(crowd().trace(o,e,std::min(far,900.),pixel,g,n,t)){Hit h{};h.t=t;h.alpha=1;h.b=&personTag;h.foot=t*pixel;h.n=n[0].unit();if(h.n.dot(d)>0)h.n=h.n*-1.;l.person=g;l.personN[0]=n[0];l.personN[1]=n[1];insert(h);far=t+.001;}}
    }
    const auto use=[&](Hit h){
        if(h.b->style==Tube&&h.b->chain&&afar_()&&h.t*pixel>8){h.alpha*=1-ribShare(h.t*pixel);if(h.alpha<1e-6)return;}
        if(h.b->style==Wheeled&&v.town){const double s=std::clamp((h.t*pixel-700)/1300,0.,1.),m=s*s*(3-2*s),c=h.alpha;h.alpha*=m;const P3 p=v.eye+d*h.t;if(h.alpha<1e-5||(h.b->y1-h.b->y0>5e3&&great().gapAt(p.x,p.z)))return;
            // The two stages of one wall share the pixel: half and half in front of each other would leave a quarter of the sky showing through. So the one behind fills what the front one leaves open.
            for(int i=0;i<l.n;++i)if(l.h[i].b==&farTag&&!l.h[i].rib&&std::abs(l.h[i].t-h.t)<2e4){if(l.h[i].t<=h.t)h.alpha=c;else if(!l.filled){l.h[i].alpha=std::min(1.,l.h[i].alpha/std::max(1e-9,1-h.alpha));l.filled=true;}break;}}
        else if(thread>0&&!(havens_()&&!h.b->chain&&(h.b->r0>=4e3||(h.b->lies&&h.b->y1>5e3)))&&(h.b->chain||h.b->style==House||h.b->style==Tower||h.b->style==Wagon||(h.b->style==Hub&&h.b->r0<4e3)||(h.b->style==Spoke&&h.b->y1<2e4))){h.alpha*=1-thread;if(h.alpha<1e-6)return;}
        insert(h);if(h.alpha>.999&&h.t<far)far=h.t+1e-3*h.t*pixel;
    };
    hallsOn(v.eye,d,std::min(far,6.2e4),[&](const Docked& q_){const Docked* q=&q_;const P o=q->to(v.eye-q->at),e=q->to(d);RingHall::Near g;const bool got=q->hall.nearest(o,e,std::min(far,6.2e4),pixel,g);double from=.02;for(int k=0;k<3;++k){double t;P n;if(!q->hall.glass(o,e,from,got?g.t:std::min(far,6.2e4),t,n))break;from=t+.01;const double c=std::max(.02,-n.dot(e));Hit h{};h.t=t;h.alpha=.08+.92*std::pow(1-c,5.);h.b=&glassTag;h.foot=t*pixel;h.n=q->from(n).unit();insert(h);}
        if(got){l.stop=g;Hit h{};h.t=g.t;h.alpha=1;h.b=&stopTag;h.foot=g.t*pixel;h.n=q->from(g.flat).unit();if(h.n.dot(d)>0)h.n=h.n*-1.;insert(h);far=g.t+.001;}});
    Hanging noted;hanging=tree().hung.empty()?nullptr:&noted;traversal::traverse(v,d,far,pixel,use);hanging=nullptr;
    for(int i=0;i<noted.n&&noted.t[i]<far;++i){Hit h;if(meet(tree().hung[size_t(noted.at[i])],v.eye,d,.05,far,pixel,h))use(h);}
    double left=1;for(int i=0;i<l.n;++i){left*=1-l.h[i].alpha;if(left<.002){l.n=i+1;break;}}
}
// THE AIR UNDER THE ROOF. Three and a half kilometres of it lie over the land, as thick as the lowest third of a planet's air: by day it is blue against black space, and far hills stand in haze.
// Metres of a ray inside it: between the land and the roof, between the side walls, only where the ring is closed.
static double airAlong(const Wheel& w,P3 e,P3 d,double far){
    if(!Wheel::bulk())return 0;const double R=w.rec.R,r0=R-w.rec.wall-420,Z=w.rec.wide/2;double a=0,b=far;e.y-=wheelOf().mid;
    if(std::abs(d.y)<1e-12){if(std::abs(e.y)>Z)return 0;}else{double p=(-Z-e.y)/d.y,q=(Z-e.y)/d.y;if(p>q)std::swap(p,q);a=std::max(a,p);b=std::min(b,q);}if(b<=a)return 0;
    const double A=d.x*d.x+d.z*d.z,B=e.x*d.x+e.z*d.z,rr=e.x*e.x+e.z*e.z;if(A<1e-12)return 0;const double q=B*B-A*(rr-R*R);if(q<=0)return 0;const double s=std::sqrt(q);a=std::max(a,(-B-s)/A);b=std::min(b,(-B+s)/A);if(b<=a)return 0;
    double part[2][2]={{a,b},{0,0}};const double q0=B*B-A*(rr-r0*r0);if(q0>0){const double g=std::sqrt(q0);part[0][1]=std::min(b,(-B-g)/A);part[1][0]=std::max(a,(-B+g)/A);part[1][1]=b;}
    double sum=0;for(const auto& p:part){if(p[1]<=p[0])continue;const double l=(p[1]-p[0])/12;for(int k=0;k<12;++k){const P3 at=e+d*(p[0]+(k+.5)*l);if(Wheel::hasLand(w.kindOf[size_t(w.segmentAt(at.x,at.z))]))sum+=l;}}return sum;
}
// Is a place seen through the ring's own glass? 0: it lies in the same closed land as the eye; 1: beyond the roof, beyond a side wall or beyond a bulkhead's great windows.
static double beyond(const Wheel& w,P3 e,P3 p){
    e.y-=wheelOf().mid;p.y-=wheelOf().mid;const double R=w.rec.R,r0=R-w.rec.wall-420,Z=w.rec.wide/2,re=len_(e.x,e.z);if(re<r0||re>R+5||std::abs(e.y)>Z)return 0;const int a=w.segmentAt(e.x,e.z);if(!Wheel::hasLand(w.kindOf[size_t(a)]))return 0;const auto up=[](double x,double lo,double hi){const double t=std::clamp((x-lo)/(hi-lo),0.,1.);return t*t*(3-2*t);};
    const double dx=p.x-e.x,dz=p.z-e.z,A=dx*dx+dz*dz,t=A>0?std::clamp(-(e.x*dx+e.z*dz)/A,0.,1.):0,low=len_(e.x+dx*t,e.z+dz*t);double out=std::max(up(r0-low,80,200),up(std::abs(p.y)-Z,150,300));if(out>=1)return 1;
    const int b=w.segmentAt(p.x,p.z),n=w.segments;int turn=((b-a)%n+n)%n;const int way=turn<=n/2?1:-1;if(way<0)turn=n-turn;for(int k=1;k<=turn;++k){const int s=((a+way*k)%n+n)%n;if(Wheel::hasLand(w.kindOf[size_t(s)]))continue;const double edge=2*M_PI*(way>0?s:s+1)/n,at=std::atan2(p.z,p.x);return std::max(out,up(std::abs(std::remainder(at-edge,2*M_PI))*R,60,200));}return out;
}
// THE RED WARNING LAMPS AS POINTS. A lamp finer than a pixel, caught by the pixel's square, falls on no pixel or on two as the strand moves by half a pixel. As a square spot of half a pixel, shared among the pixels it covers, its light is the same at every place and tilt.
inline bool specksOn(){static const bool q=[]{const char* e=std::getenv("PERI_CIV_CABLE_POINTS");return e&&*e=='1';}();return q;}
// They pulse slowly, each strand and each height at its own moment; over one pulse the light is the same as without.
inline double speckBeat(unsigned seed,int k){return 1-.65*std::cos(2*pi*(deckNow/7.+chance(seed+991,unsigned(k))));}
struct SpeckKind {double period,off,tall,on,strength;P3 colour;};
inline constexpr SpeckKind speckKind[2]={{4800,40,4800*.0008,.02,2600,{1.,.05,.02}},{960,14,960*.0016,.018,600,{1.,.74,.44}}};
inline double speckCount(int kind,double round){return kind?std::max(6.,std::round(2*pi*round/90)):3.;}
// Share of a lamp's light that the points carry; the painted pattern keeps the rest. foot: metres a pixel; wide: the lamp's width; level: how level the look is.
inline double speckShare(int kind,double foot,double wide,double level){const auto up=[](double x,double a,double b){const double q=std::clamp((x-a)/(b-a),0.,1.);return q*q*(3-2*q);};return up(foot/wide,.5,1.)*up(level,.15,.25)*(1-(kind?up(foot,60,120):up(foot,800,1600)));}      // the gallery lamps stand every 960 m: from a pixel of 60 m on they are a pattern again, a hundred of them in a few pixels
// Where the lamps stand round a strand, worked out once.
inline const std::array<double,2>* speckDial(int kind,int n){static const std::vector<std::array<double,2>> all=[]{std::vector<std::array<double,2>> q(2*64*64);for(int k=0;k<2;++k)for(int n_=1;n_<64;++n_)for(int j=0;j<n_;++j){const double a=-pi+(j+speckKind[k].on*.5)*2*pi/n_;q[size_t((k*64+n_)*64+j)]={std::cos(a),std::sin(a)};}return q;}();return n<64?&all[size_t((kind*64+n)*64)]:nullptr;}
struct Speck {double t,share;P3 at,n;int kind;double wide;unsigned id;double beat;};
// The strands that pass each 960 m of height.
inline const std::vector<std::vector<int>>& speckRopes(){static const std::vector<std::vector<int>> q=[]{std::vector<std::vector<int>> m;const auto& all=tree().all;for(size_t i=0;i<all.size();++i){const Body& b=all[i];if(b.lies||!b.chain||(b.style!=Core&&b.style!=Sheath&&b.style!=Dark))continue;
    for(int k=std::max(0,int(std::floor(b.y0/960)));k<=int(std::floor(b.y1/960));++k){if(size_t(k)>=m.size())m.resize(size_t(k)+1);m[size_t(k)].push_back(int(i));}}return m;}();return q;}
// The picture's own right-hand direction, from the packet's rays, which lie on one row of pixels. Zero if they do not.
inline P3 speckAxis(const Rays& r,int lanes){const auto at=[&](int i){return P3{r.d[0][i],r.d[1][i],r.d[2][i]};};const P3 a=at(0);double best=0;P3 q{};for(int i=1;i<lanes;++i){const P3 e=at(i)-a;if(e.dot(e)>best){best=e.dot(e);q=e;}}
    if(!(best>0))return {};q=q*(1/std::sqrt(best));for(int i=1;i<lanes;++i){const P3 e=at(i)-a,o=e-q*e.dot(q);const double w=.35*r.pixel[0];if(o.dot(o)>w*w)return {};}return q;}
// Share of a spot, w pixels wide, that falls on a pixel x pixels away. Added up over all pixels it is 1 wherever the spot stands.
inline double speckOn(double x,double w){return std::max(0.,std::min(x+w/2,.5)-std::max(x-w/2,-.5))/w;}
template<class Use> void specks(const View& v,P3 d,double far,double pixel,P3 ax,Use use){
    static const Record rec;const double ww=d.x*d.x+d.z*d.z;if(ww<.15*.15)return;const double tc=-(v.eye.x*d.x+v.eye.z*d.z)/ww;if(tc<=0)return;
    const double foot=pixel*tc,level=std::sqrt(ww),q=std::hypot(v.eye.x+d.x*tc,v.eye.z+d.z*tc),yc=v.eye.y+d.y*tc;if(foot>1600||foot<.02)return;
    const double wide=1.1*radius(rec,yc)+60+3*foot;if(q>wide)return;const double reach=std::sqrt(std::max(0.,wide*wide-q*q))/level,y0=yc-std::abs(d.y)*reach-3*foot,y1=yc+std::abs(d.y)*reach+3*foot;
    const auto& ropes=speckRopes();const double slope=std::abs(d.y)/level;const int bin0=std::max(0,int(std::floor(y0/960))),bin1=std::min(int(ropes.size())-1,int(std::floor(y1/960)));
    for(int bin=bin0;bin<=bin1;++bin)for(int id:ropes[size_t(bin)]){const Body& b=tree().all[size_t(id)];if(bin>bin0&&b.y0<bin*960.)continue;      // each strand once, in its first part
        const double tall_=b.y1-b.y0,lean=std::hypot(b.x1-b.x0,b.z1-b.z0)/tall_,ym=std::clamp(yc,b.y0,b.y1),fm=(ym-b.y0)/tall_,xm=b.x0+(b.x1-b.x0)*fm-v.eye.x,zm=b.z0+(b.z1-b.z0)*fm-v.eye.z,tm=(xm*d.x+zm*d.z)/ww,off=std::abs(xm*d.z-zm*d.x)/level,slack=lean*(y1-y0),room_=std::max(1.,std::max(b.r0,b.r1))+4+slack+3*pixel*std::max(0.,tm+(wide+slack)/level);if(off>room_)continue;
        const double yr=v.eye.y+d.y*tm,window=room_+slope*(room_+slack);
        for(int kind=0;kind<1;++kind){const SpeckKind& K=speckKind[kind];const double mid=K.off+K.tall/2;
            for(int k=std::max(0,int(std::ceil((std::max(yr-window,y0)-mid)/K.period)));k<=int(std::floor((std::min(yr+window,y1)-mid)/K.period));++k){const double y=k*K.period+mid;if(y<b.y0||y>=b.y1)continue;const double f=(y-b.y0)/(b.y1-b.y0),R=std::max(1.,b.r0+(b.r1-b.r0)*f);const P3 c{b.x0+(b.x1-b.x0)*f,y,b.z0+(b.z1-b.z0)*f};
                {const P3 e=c-v.eye;const double t=e.dot(d),room=R+K.tall+3*pixel*t;if(t<=0||e.dot(e)-t*t>room*room)continue;}
                const double n=speckCount(kind,R),broad=K.on*2*pi*R/n;
                const auto* dial=speckDial(kind,int(n));for(int j=0;j<int(n);++j){const double a=dial?0:-pi+(j+K.on*.5)*2*pi/n;const P3 out=dial?P3{dial[j][0],0,dial[j][1]}:P3{std::cos(a),0,std::sin(a)},at=c+out*R,e=at-v.eye;const double t=e.dot(d),face=-out.dot(e)/std::max(1e-9,e.size());if(face<=0||t<=0||t>=far)continue;
                    const double px=pixel*t,s=speckShare(kind,px,broad,level);if(s<=0)continue;const double sigma=.6*px,most_=4*sigma+K.tall;if((e-d*t).size()>most_)continue;
                    const int parts=std::clamp(int(std::ceil(K.tall*level/(.5*px))),1,16);double sum=0;const bool square=ax.dot(ax)>.5;const P3 ay{ax.y*d.z-ax.z*d.y,ax.z*d.x-ax.x*d.z,ax.x*d.y-ax.y*d.x};const double wx=std::max(.5,broad/px*std::sqrt(std::max(0.,1-ax.y*ax.y))),wy=std::max(.5,broad/px*std::abs(ax.y));for(int g=0;g<parts;++g){const P3 m=e+P3{0,((g+.5)/parts-.5)*K.tall,0};const P3 r=m-d*m.dot(d);if(square){sum+=speckOn(r.dot(ax)/px,wx)*speckOn(r.dot(ay)/px,wy);continue;}const double rr=r.dot(r)/(2*sigma*sigma);if(rr<8)sum+=std::exp(-rr);}
                    if(sum>0)use(Speck{t,s*sum/parts*broad*K.tall*face/(square?px*px:2*pi*sigma*sigma),at,out,kind,broad,(unsigned(id)*73856093u^unsigned(k)*19349663u^unsigned(j)*83492791u)*2u+unsigned(kind),speckBeat(b.seed,k)});}}}}
}
// What a thread keeps in mind between two questions about widths of pixels. Results kept for all eyes are worked out with fixed values, or they would hang on who asked first; every packet begins with its own.
struct SameForAll {double ray=Wheel::ray(),foot=civ::Forest::foot(),unit=civ::Forest::unit(),works=worksFoot,wide=deckWide;int skip=worksSkip;bool single=worksSingle;Hanging* hung=hanging;
    explicit SameForAll(double width=.001){Wheel::ray()=width;civ::Forest::foot()=-1;civ::Forest::unit()=width;worksFoot=0;deckWide=1;worksSkip=-1;worksSingle=false;hanging=nullptr;}
    ~SameForAll(){Wheel::ray()=ray;civ::Forest::foot()=foot;civ::Forest::unit()=unit;worksFoot=works;deckWide=wide;worksSkip=skip;worksSingle=single;hanging=hung;}};
inline void beginPacket(double pixel){Wheel::ray()=pixel;civ::Forest::foot()=-1;civ::Forest::unit()=pixel;worksFoot=0;}
// Share of the lamp the eye sees: four hard rays from fixed places on it. The same answer for all pixels the lamp falls on.
inline double speckSeen(const View& v,const Speck& q){
    // It hangs on lamp and eye alone, so it is kept: 8 MiB for all pictures together. What covers a lamp has upright edges, so the sixteen places lie side by side; the four outer and middle ones go first, and only if they disagree the other twelve. The full key is compared, an entry pushed out is only worked out again: the same picture whoever asks first.
    static const size_t many=size_t(1)<<20;static std::atomic<std::uint64_t>* const table=static_cast<std::atomic<std::uint64_t>*>(std::calloc(many,8));
    std::uint64_t key=0x9E3779B97F4A7C15ull^q.id;const auto mix=[&](double x){std::uint64_t b;std::memcpy(&b,&x,8);key^=b;key^=key>>31;key*=0xBF58476D1CE4E5B9ull;key^=key>>29;};mix(v.eye.x);mix(v.eye.y);mix(v.eye.z);mix(q.at.x);mix(q.at.y);mix(q.at.z);mix(v.town?1.:2.);key|=32;
    auto& at=table[size_t(key>>44)&(many-1)];const std::uint64_t old=at.load(std::memory_order_relaxed);if((old|31)==(key|31))return double(old&31)*(1./16);
    const SameForAll fixed_;static constexpr int first_[16]={0,5,10,15,1,2,3,4,6,7,8,9,11,12,13,14};int seen=0;for(int k_=0;k_<16;++k_){if(k_==4){if(seen==0||seen==4){seen*=4;break;}}const int k=first_[k_];const P3 side{-q.n.z,0,q.n.x},o=q.at+q.n*.05+side*(q.wide*((k+.5)/16-.5))+P3{0,speckKind[q.kind].tall*((k*7%16+.5)/16-.5),0},w=v.eye-o;double far=w.size();const P3 d=w*(1/far);bool shut=false;tree().walk(o,d,.01,far,0,[&](const Hit& h){if(h.alpha>.5&&!(v.town&&h.b->style==Wheeled)){shut=true;far=0;}});seen+=!shut;}
    at.store((key&~31ull)|std::uint64_t(seen),std::memory_order_relaxed);return seen*(1./16);}
// The nearest thing inside the rider's own car, kept for the packet's next question (boxed, trace, shade ask for the same rays).
struct CarSeen {const Car* car=nullptr;double time=0,pixel=0;P3 at;P eye,d;bool hit=false;Car::Near c;};
inline bool carAhead(const View& v,P d,int i,double pixel,double far,Car::Near& c){
    static thread_local CarSeen seen[most];CarSeen& q=seen[i];const auto same=[](const auto& a,const auto& b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
    if(q.car!=v.ride.car.get()||q.time!=v.time||q.pixel!=pixel||!same(q.at,v.ride.at)||!same(q.eye,v.ride.eye)||!same(q.d,d)){
        q.car=v.ride.car.get();q.time=v.time;q.pixel=pixel;q.at=v.ride.at;q.eye=v.ride.eye;q.d=d;q.c={};q.hit=q.car->nearest(q.eye,d,1e4,pixel,q.c);}
    if(!q.hit)return false;if(!(q.c.t<far))return v.ride.car->nearest(v.ride.eye,d,far,pixel,c);
    c=q.c;return true;
}
bool boxed(const View& v,const Rays& r,int lanes){
    if(!v.ride.car||!v.ride.inside)return false;
    for(int k=0;k<lanes;++k){const int i=k?(k==1?lanes-1:k-1):0;Car::Near c;if(!carAhead(v,v.ride.to(P3{r.d[0][i],r.d[1][i],r.d[2][i]}.unit()),i,r.pixel[i],1e4,c))return false;}      // both ends first: a window is seen at once
    return true;
}
unsigned trace(const View& v,const Rays& r,int lanes,First& f){deckNow=v.time;beginPacket(r.pixel[0]);
    auto* preserve=traversal::Saved::begin(v,r,lanes);
    auto* whole=traversal::Whole::begin(v,r,lanes);
    unsigned bits=0;
    for(int i=0;i<lanes;++i){
        const P3 d=P3{r.d[0][i],r.d[1][i],r.d[2][i]}.unit();
        const double far=double(r.far[i]),ww=d.x*d.x+d.z*d.z,t=std::min(far,ww>1e-14?std::max(0.,-(v.eye.x*d.x+v.eye.z*d.z)/ww):0.);
        if(len_(v.eye.x+d.x*t,v.eye.z+d.z*t)>52e3+t*r.pixel[i]&&!v.ride.inside)continue;      // quick no: the whole elevator lies within 52 km of its axis
        Layers fresh;Layers& l=whole?whole->lane[i]:fresh;if(whole)l=Layers();bool near_=v.ride.car&&v.ride.may(v.ride.to(d));Car::Near c;if(near_&&!v.ride.inside&&v.ride.car->nearest(v.ride.eye,v.ride.to(d),std::min(far,2e4),r.pixel[i],c)){if(hallFirst(v.eye,d,c.t,r.pixel[i]))near_=false;c={};}
        if(near_&&((v.ride.inside?carAhead(v,v.ride.to(d),i,r.pixel[i],std::min(far,2e4),c):v.ride.car->nearest(v.ride.eye,v.ride.to(d),std::min(far,2e4),r.pixel[i],c))||v.ride.inside)){
            if(c.t>1e29){layers(v,d,far,r.pixel[i],l);if(whole)whole->mask|=1u<<i;}                  // through the window: the light where the trunk is, if it is there
            if(!l.n){f.t[i]=c.t>1e29?100.f:float(c.t);f.height[i]=float(v.eye.y);f.up[1][i]=1;bits|=1u<<i;continue;}
        }else{layers(v,d,far,r.pixel[i],l);if(whole)whole->mask|=1u<<i;}
        if(preserve)preserve->retain(i,l);
        if(!l.n&&specksOn()){double at=0;specks(v,d,far,r.pixel[i],speckAxis(r,lanes),[&](const Speck& q){if((!(at>0)||q.t<at)&&speckSeen(v,q)>0)at=q.t;});if(at>0){f.t[i]=float(at);const P3 p=v.eye+d*at,up=P3{p.x,p.y+sea,p.z}.unit();f.height[i]=float(P3{p.x,p.y+sea,p.z}.size()-sea);f.up[0][i]=float(up.x);f.up[1][i]=float(up.y);f.up[2][i]=float(up.z);bits|=1u<<i;continue;}}
        if(!l.n){if(v.town&&!v.ride.car&&airAlong(*v.town,v.eye,d,far)>30){f.t[i]=1000;const P3 p=v.eye+d*1000,up=P3{p.x,p.y+sea,p.z}.unit();f.height[i]=float(P3{p.x,p.y+sea,p.z}.size()-sea);f.up[0][i]=float(up.x);f.up[1][i]=float(up.y);f.up[2][i]=float(up.z);bits|=1u<<i;}continue;}
        double sum=0,mean=0,left=1;for(int k=0;k<l.n;++k){const double w=left*l.h[k].alpha;sum+=w;mean+=w*l.h[k].t;left-=w;}
        const P3 p=v.eye+d*(mean/sum),up=P3{p.x,p.y+sea,p.z}.unit();f.t[i]=float(mean/sum);f.height[i]=float(P3{p.x,p.y+sea,p.z}.size()-sea);
        f.up[0][i]=float(up.x);f.up[1][i]=float(up.y);f.up[2][i]=float(up.z);bits|=1u<<i;
    }
    return bits;
}
// Share of [s-w/2, s+w/2] that lies in the first `on` part of a repeating length: exact, so a pattern far away IS its mean.
inline double stripe(double s,double period,double on,double w){
    const auto area=[&](double u){const double f=std::floor(u);return f*on+std::min(u-f,on);};
    const double x=s/period,k=std::max(1e-5,w/period);return k>40?on:std::clamp((area(x+k/2)-area(x-k/2))/k,0.,1.);
}
inline double near(double w,double size){const double q=std::clamp(1.6-w/size,0.,1.);return q*q*(3-2*q);}      // 1 while something of this size is resolved, 0 once it is averaged
// Lamps of the ring's far forms follow the rule of the near ones: the old tubes under the roof give no light any more (the day comes from the hub), and lamps go down by day. PERI_CIV_CABLE_TUBES=0: as before.
inline bool tubesOut(){static const bool yes=[]{const char* e=std::getenv("PERI_CIV_CABLE_TUBES");return !(e&&*e=='0');}();return yes;}
static bool cordMeans(){static const bool q=[]{const char* e=std::getenv("PERI_CIV_CABLE_CORDS");return e&&*e=='1';}();return q;}
static bool clock_(){static const bool q=[]{const char* e=std::getenv("PERI_CIV_CABLE_NIGHT");return !(e&&*e=='0');}();return q;}
struct Paint {P3 colour;double rough,metal;P3 glow;double bend=0;P3 lean{0,1,0};double open=1,own=0,flute=0,fluteAt=0,fluteLean=0;P3 wall{0,0,0},deep{0,0,0};bool far=false;double held=1;};      // wall, deep, far: a whole block of houses seen as one surface: how much of its colour stands upright, what lies in its corners.      // flute: how much of the round of a cable lies in the pixel (1: all of it), from where, and how far its flanks lean; bend: how far the fine surface leans sideways, -1..1
inline P3 blend(P3 x,P3 y,double t){return x+(y-x)*t;}
inline P3 times_(P3 x,P3 y){return {x.x*y.x,x.y*y.y,x.z*y.z};}
// LIGHT OF A LIT BALL. A place at height y over a ball of radius 10,007.79 km whose ground throws back light evenly; m: sine of the sun's height over the ground straight below. Shares of what the ground below throws back under a sun overhead:
// upright walls get all + way * (cosine between the wall's direction and the sun's), a ceiling gets down. Worked out once by summing the ball's disc; checked: across the wall's direction it is a straight line.
struct BallShare {double all=0,way=0,down=0;};
inline BallShare ballShare(double y,double m){constexpr int Y=24,M=41;static const std::vector<BallShare> T=[]{std::vector<BallShare> t(size_t(Y*M));for(int i=0;i<Y;++i)for(int j=0;j<M;++j){
        const double H=1+2e4*std::pow(5e3,double(i)/(Y-1))/10007790.,m_=-1+2.*j/(M-1),l=std::sqrt(std::max(0.,1-m_*m_)),a=std::asin(1/H);constexpr int R=48,W=72;double A=0,B=0,D=0;
        for(int r=0;r<R;++r){const double c=std::cos(a)+(1-std::cos(a))*(r+.5)/R,s=std::sqrt(std::max(0.,1-c*c)),t_=H*c-std::sqrt(std::max(0.,1-H*H*s*s));for(int w=0;w<W;++w){const double g=2*pi*(w+.5)/W,x=s*std::cos(g),z=s*std::sin(g),L=std::max(0.,x*t_*l+(H-c*t_)*m_);const double to=std::max(0.,x),off=std::max(0.,-x);(void)z;A+=L*(to+off)*.5;B+=L*(to-off)*.5;D+=L*c;}}
        const double part=2*(1-std::cos(a))/(R*W);t[size_t(i*M+j)]={A*part,B*part,D*part};}return t;}();
    const double u=std::clamp(std::log(std::max(1.,y/2e4))/std::log(5e3),0.,1.)*(Y-1),v=(std::clamp(m,-1.,1.)+1)/2*(M-1);const int i=std::min(int(u),Y-2),j=std::min(int(v),M-2);const double f=u-i,g=v-j;const auto mix=[&](double BallShare::*q){const auto at=[&](int a,int b){return T[size_t(a*M+b)].*q;};return (at(i,j)*(1-g)+at(i,j+1)*g)*(1-f)+(at(i+1,j)*(1-g)+at(i+1,j+1)*g)*f;};return {mix(&BallShare::all),mix(&BallShare::way),mix(&BallShare::down)};}
inline Paint paint_(const Hit& h,P3 d,double dark,const Wheel* town){
    const Body& b=*h.b;const double c=std::max(.12,std::abs(h.n.dot(d))),level=std::sqrt(std::max(.02,1-d.y*d.y)),wv0=h.foot/(b.lies?c:std::max(.12,level)),v=h.along;const bool upright=!b.lies&&!h.cap&&(b.style==House||b.style==Tower||b.style==Hub);const double steep=std::abs(d.y)/std::max(.02,std::abs(h.n.dot(d))),wv=upright?h.foot*std::min(30.,std::sqrt(1+steep*steep)):wv0;
    const bool wall=!b.lies&&!h.cap&&(b.style==House||b.style==Tower||b.style==Hub);double wu=h.foot/c;if(wall){const double z=std::max(1e-6,len_(h.n.x,h.n.z)),side=(d.x*-h.n.z+d.z*h.n.x)/z;wu=h.foot*std::min(8.,std::sqrt(1+side*side/(c*c)));}
    const double a=b.style==House||b.style==Tower||b.style==Hub?std::remainder(h.arc/std::max(1.,h.round)+2*pi*chance(b.seed,191),2*pi)*std::max(1.,std::max(b.r0,b.r1)):h.arc;
    Paint p{{.5,.5,.5},.6,0,{0,0,0}};
    const auto cell=[&](double s,double size,double w){const double q=near(w,size);return q>0?(chance(b.seed,unsigned(int(std::floor(s/size))),3)-.5)*q:0.;};
    const double tone=chance(b.seed,11);
    // Floor by floor, room by room; far away their mean. STILL WITHOUT ROOMS BEHIND: seen from nearer than some 300 m this is not good enough (CIV.md 4d).
    const auto windows=[&](double share,double storey,double bay,double strong,double tall_=.52,double broad_=.74){
        const double glass=stripe(v,storey,tall_,wv)*stripe(a,bay,broad_,wu)*share,room=near(2.2*std::max(wv/storey,wu/bay),1.);const unsigned i=unsigned(int(std::floor(v/storey))),j=unsigned(int(std::floor(a/bay)));
        const double lit=room>0?(chance(b.seed,i,j)<.36?room:0.)+.36*(1-room):.36,warm=room>0?.5+(chance(b.seed+5,i,j)-.5)*room:.5;
        if(clock_()){      // NIGHT BY USE: blocks of a few storeys belong together: stores and plant are dark, most homes sleep, workshops and halls are awake. Far away their mean.
            // Who is awake decides the shared clock of all flats (civ::Rooms::lamps), the one the petals' houses use too; here only what a block is for: 0 plant and stores, 1 homes, 2 bedrooms' side, 3 tea rooms, 4 workshops.
            using civ::Rooms;static constexpr int kind[8]={0,0,1,1,1,2,3,4};static constexpr int what[5]={Rooms::Living,Rooms::Living,Rooms::Sleep,Rooms::Tea,Rooms::Craft};static constexpr double warmth[5]={.5,.3,.25,.4,.85},clock=19.5;
            static const std::array<double,5> part=[]{std::array<double,5> m{};for(int k=1;k<5;++k){for(unsigned f=0;f<4096;++f)m[size_t(k)]+=Rooms::lamps(f*7919u+13,what[k],clock)[0];m[size_t(k)]/=4096;}return m;}();static const double mean=[]{double m=0;for(int k:kind)m+=part[size_t(k)]/8;return m;}();
            const double high=storey*(4+int(chance(b.seed,31)*3.999)),wide=b.style==Spoke?std::clamp(2*pi*h.round/8,2*bay,70*bay):12*bay,block=near(std::max(wv/high,wu/wide),.6)*(b.style==House||b.style==Tower||b.style==Hub||h.round<200?.35:1.);const int use=kind[int(chance(b.seed+17,unsigned(int(std::floor(v/high))),unsigned(int(std::floor(a/wide))))*7.999)];const double share_=mean+(part[size_t(use)]-mean)*block;
            const double now=room>0&&use?Rooms::lamps(b.seed*31u+i*1009u+(j/2)*7919u,what[use],clock)[0]:0.,on_=now*room+share_*(1-room),w_=.42+(warmth[use]-.42)*block+(chance(b.seed+5,i,j)-.5)*.4*room,weak=1+(.45+1.1*chance(b.seed+9,i,j)-1)*room;
            p.colour=blend(p.colour,{.035,.045,.055},glass);p.rough+=(.12-p.rough)*glass;p.glow=p.glow+P3{1.,.60+.22*w_,.28+.42*w_}*(glass*on_*weak*(strong>1?strong*.75:.039)*(.12+.88*dark));return;}
        p.colour=blend(p.colour,{.035,.045,.055},glass);p.rough+=(.12-p.rough)*glass;p.glow=p.glow+P3{1.,.60+.22*warm,.28+.42*warm}*(glass*lit*strong*dark);
    };
    switch(b.style){
        case Core:case Sheath:case Dark:case Thread:{
            // A rope of single cables, 5 m thick far up and 15 m at the foot, renewed one by one: each has its own age. In each of them wires of a tenth of that.
            static const P3 age[6]={{.56,.55,.52},{.44,.45,.44},{.33,.34,.34},{.50,.44,.36},{.26,.22,.19},{.60,.60,.58}};static const P3 mean=[]{P3 s{0,0,0};for(const P3& c:age)s=s+c*(1/6.);return s;}();
            const WorkPlan* const own_=b.work>0?&workPlans()[size_t(b.work-1)]:nullptr;const int part_=own_?own_->galleryBelow(v+24):0,kind_=own_?own_->kind(part_):0,length_=own_?own_->length(v):0;
            const int cords=!own_||!b.cords?b.cords:std::max(8,int(b.cords*(kind_==WorkPlan::Wound?.45:kind_==WorkPlan::Plates||kind_==WorkPlan::Smooth?1.:.5+.8*chance(b.seed+855,unsigned(part_)))));double turn=a/std::max(1.,h.round)*cords/(2*pi);const double size=2*pi*h.round/std::max(1,cords);
            // From gallery to gallery the cables are laid anew: straight, or wound to the left or the right, 4 to 16 degrees. Between two clamps some lengths are wrapped smooth; one strand is wrapped more than the other.
            double lay=0,wrap=0,wrapTone=1;const bool built_=b.work>0;if(built_){const WorkPlan& plan=workPlans()[size_t(b.work-1)];const int part=plan.galleryBelow(v+24);const double q=chance(b.seed+801,unsigned(part));lay=kind_==WorkPlan::Wound?(q<.5?1:-1)*(.38+.45*chance(b.seed+803,unsigned(part))):q<.24?0:(q<.62?1:-1)*(.07+.21*chance(b.seed+803,unsigned(part)));turn+=lay*(v-plan.stands(part))/size;}const int k=int(std::floor(turn));double raggedV=v;
            if(built_){      // a sheath does not end at one straight height: cable by cable it was cut where it was cut
                const int k_=((k%cords)+cords)%cords;raggedV=v+(26*(chance(b.seed+837,unsigned(k_))-.5)+44*(WorkPlan::wave(b.seed+839,k_*.21,part_)-.5))*near(wu,size);const int bay=own_->length(raggedV);
                const double much=kind_==WorkPlan::Smooth?1.:.06+.40*std::pow(WorkPlan::wave(b.seed+805,v/5200.,.5),1.5),see=near(wv,240),all_=.30;wrap=all_+((chance(b.seed+807,unsigned(bay))<much?1.:0.)-all_)*see;wrapTone=1+.5*(chance(b.seed+809,unsigned(bay))-.5)*see;}const double f=2*(turn-k)-1,k1=near(wu*1.6,size),k2=near(wu*3,size*.1);
            if(cordMeans()){      // PERI_CIV_CABLE_CORDS=1: tone, lean and shine of the cables and wires are their exact means over the width of one and a half pixels. Cables thinner than a pixel become their mean tone, and nothing can beat against the pixels.
                const double w1=std::max(1e-4,2*(wu+std::abs(lay)*wv)/size),w2=w1*10,t1=turn-w1/2,t2=turn+w1/2;
                const auto hollow=[](double u){const double q=std::floor(u),g=std::clamp(2*(u-q)-1,-1.,1.);return q*pi/4+.25*(g*std::sqrt(std::max(0.,1-g*g))+std::asin(g))+pi/8;};      // integral of the round of a cable, and below of its sideways lean
                const auto leans=[](double u){const double g=2*(u-std::floor(u))-1;return (g*g-1)/4;};const auto kept=[](double w){if(w>=1)return 0.;const double q=std::sin(pi*w)/(pi*w);return q*q;};
                P3 tone=mean;if(w1<6){tone=P3{0,0,0};for(int n=int(std::floor(t1));n<=int(std::floor(t2));++n){const double part=(std::min(t2,n+1.)-std::max(t1,double(n)))/w1;const unsigned n_=unsigned(built_?((n%cords)+cords)%cords:n);tone=tone+age[int(chance(b.seed,n_,5)*5.999)]*((1+.25*(chance(b.seed,n_,6)-.5))*part);}const double far_=std::clamp((w1-3)/3,0.,1.);tone=blend(tone,mean,far_);}
                const double wire=turn*10,g1=(hollow(t2)-hollow(t1))/w1,g2=w2>200?pi/4:(hollow(wire+w2/2)-hollow(wire-w2/2))/w2,l1=(leans(t2)-leans(t1))/w1,l2=(leans(wire+w2/2)-leans(wire-w2/2))/w2,k3=kept(w1),k4=kept(w2);
                p.colour=tone*((.35+.65*g1)*(.68+.32*g2));p.bend=.92*l1+.55*l2;p.rough=.44+.22*(1-k3)+.10*(1-k4);p.metal=.35;p.flute=std::min(1.,w1);p.fluteAt=w1<1?t1:0;p.fluteLean=.92;
                if(built_){const auto& plan=workPlans()[size_t(b.work-1)];const int part=plan.galleryBelow(raggedV+(raggedV-v)*2+24);static constexpr double dye[6]={.95,.74,.58,.48,.80,.62};const double see=near(wv,960),n14=near(wu,14),n90=near(wu,90),soot=n14>0?std::max(0.,WorkPlan::wave(b.seed+821,a/7.,v/260.)-.5)*n14:0.,frost=n90>0?std::max(0.,WorkPlan::wave(b.seed+823,a/45.,v/620.)-.62)*n90:0.;
                    p.colour=p.colour*((.695+(dye[int(chance(b.seed+819,unsigned(part))*5.999)]-.695)*see)*(1-1.1*soot));p.colour=blend(p.colour,{.50,.53,.56},std::min(.55,1.9*frost));}
                if(wrap>0){static constexpr double sheath[4][3]={{.14,.14,.147},{.205,.205,.212},{.29,.295,.30},{.20,.165,.135}};const int which_=int(chance(b.seed+825,unsigned(own_?own_->length(raggedV):0))*3.999);const double see_=near(wv,240);const auto sh=[&](int e){return .21+(sheath[which_][e]-.21)*see_;};const P3 cloth_=P3{sh(0),sh(1),sh(2)}*(wrapTone*(1-.30*(stripe(v,8,.10,wv)-.10))*(1-.35*(stripe(a+3*std::floor(v/36),2*pi*h.round/std::max(5.,std::round(2*pi*h.round/15)),.02,wu)-.02)));p.colour=blend(p.colour,cloth_,wrap);p.flute*=1-wrap;p.bend*=1-wrap;p.fluteLean*=1-wrap;p.metal*=1-wrap;p.rough+=(.75-p.rough)*wrap;}
            }else{
            const P3 own=age[int(chance(b.seed,unsigned(k),5)*5.999)]*(1+.25*(chance(b.seed,unsigned(k),6)-.5));p.colour=blend(mean,own,k1);
            const double groove=std::sqrt(std::max(0.,1-f*f));p.colour=p.colour*((1-k1)*.86+k1*(.35+.65*groove));
            const double wire=turn*10,g=2*(wire-std::floor(wire))-1;p.colour=p.colour*((1-k2)*.93+k2*(.68+.32*std::sqrt(std::max(0.,1-g*g))));
            p.bend=.92*f*k1+.55*g*k2;p.rough=.44+.22*(1-k1)+.10*(1-k2);p.metal=.35;
            }
            {const int k_=built_?((k%cords)+cords)%cords:k;p.colour=p.colour*(1+(.30*cell(v+97.*k_,730,wv)+.22*cell(v+31.*k_,61,wv))*(1-wrap));}                        // lengths laid at different times, stains
            if(built_){const double see=near(wv,480),share=.22+((kind_==WorkPlan::Plates?1.:0.)-.22)*see;
                if(share>0){      // PLATES, about 8 by 12 m in running bond, seams with cover strips, rivets; each was rolled and painted at another time, some still stand in red lead
                    const double wide_=2*pi*h.round/std::max(6.,std::round(2*pi*h.round/8.)),x_=a+pi*h.round,row_=std::floor(v/12),shift_=wide_*.5*(int(row_)&1),one=near(std::max(wu/wide_,wv/12),1.),field=near(std::max(wu/40,wv/90),1.);const unsigned i_=unsigned(int(std::floor((x_+shift_)/wide_))),j_=unsigned(int(row_));
                    const double tone_=1+.15*(chance(b.seed+861,i_,j_)-.5)*one+.11*(chance(b.seed+883,j_/9u)-.5)*near(wv/108,1.)+(field>0?.7*(WorkPlan::wave(b.seed+863,x_/43.,v/97.)-.5)*field:0.),lead=.07+((chance(b.seed+865,i_,j_)<.07?1.:0.)-.07)*one,seam_=1-(1-stripe(x_+shift_,wide_,.05,wu))*(1-stripe(v,12,.045,wv))*(1-stripe(v+3,108,.011,wv)),rivet=(stripe(x_,.42,.3,wu)*stripe(v+.25,12,.045,wv)+stripe(v,.42,.3,wv)*stripe(x_+shift_+.25,wide_,.062,wu))*near(std::max(wu,wv),.6);
                    P3 c_=blend(P3{.205,.208,.212}*tone_,{.22,.085,.05},lead*.8);c_=c_*(1-.62*seam_)*(1+.35*rivet);{const double run_=near(wu,3.2),m_=run_>0?std::clamp((WorkPlan::wave(b.seed+887,x_/1.7,v/140.)-.42)*2.4,0.,1.):0.;c_=c_*(1-.42*(m_*run_+.20*(1-run_)));}c_=blend(c_,{.16,.085,.05},wu<3.5?.5*std::clamp((WorkPlan::wave(b.seed+867,x_/2.2,v/31.)-.6)*3,0.,1.)*near(wu,2.2):0.);      // rust runs down from the seams
                    p.colour=blend(p.colour,c_,share);p.flute*=1-share;p.bend*=1-share;p.fluteLean*=1-share;p.metal+=(.25-p.metal)*share;p.rough+=(.58-p.rough)*share;}
                // Repaired lengths and oil: a few cables side by side, 40 to 200 m, lighter or darker than what lies round them.
                const int k_=((k%cords)+cords)%cords,g_=k_/4;const double y_=v+311*chance(b.seed+869,unsigned(g_)),L_=60+150*chance(b.seed+871,unsigned(g_));const unsigned n_=unsigned(int(std::floor(y_/L_)));const double r_=chance(b.seed+873,unsigned(g_),n_),part_seen=near(std::max(wu/(4*size),wv/L_),1.);if(r_<.10)p.colour=p.colour*(1+(r_<.05?.20:-.18)*part_seen*std::clamp(1.5*(.5-std::abs(y_/L_-n_-.5))/(.10+.25*chance(b.seed+889,unsigned(k_),n_)),0.,1.));}
            if(b.style==Dark)p.colour=p.colour*(built_?.7:.45);
            if(own_){      // WHAT THE STRAND IS COATED WITH: one material for the strand, a second one on a third of its lengths; cable by cable the change is ragged, and the coat is worn off in fields. The relief underneath stays.
                struct Coat {P3 colour;double much,metal,rough;};static const Coat coat[7]={{{.46,.48,.51},.70,.60,.30},{{.60,.585,.53},.80,0,.36},{{.285,.125,.082},.80,0,.66},{{.135,.235,.195},.78,.15,.55},{{.026,.033,.046},.90,0,.09},{{.42,.30,.155},.80,0,.85},{{.072,.112,.185},.82,0,.34}};
                const int first=own_->core?0:1+(own_->strand*5+2)%6,second=(first+2+own_->strand%3)%7;const unsigned long_=unsigned((own_->galleryBelow(raggedV+24)+int(97*chance(own_->seed,601)))/180);const double see=near(wv,60e3),two=.32+((chance(b.seed+891,long_)<.32?1.:0.)-.32)*see;
                const double field=near(std::max(wu/60,wv/700),1.),worn=1-.55*(field>0?.18+(std::clamp((WorkPlan::wave(b.seed+893,a/60.,v/700.)-.58)*5,0.,1.)-.18)*field:.18),form=std::clamp((p.colour.x+p.colour.y+p.colour.z)/.62,.40,1.75);
                P3 colour_{0,0,0};double much_=0,metal_=0,rough_=0;for(int e:{0,1}){const Coat& q=coat[size_t(e?second:first)];const double part=(e?two:1-two)*q.much;colour_=colour_+q.colour*part;much_+=part;metal_+=q.metal*part;rough_+=q.rough*part;}
                const double streak=near(wu,9),bleach=near(std::max(wu/140,wv/2600),1.);const double dirt=1-.55*(streak>0?.16+(std::clamp((WorkPlan::wave(b.seed+895,a/9.,v/420.)-.5)*3,0.,1.)-.16)*streak:.16),pale=bleach>0?.30*std::clamp((WorkPlan::wave(b.seed+897,a/140.,v/2600.)-.45)*3,0.,1.)*bleach+.10*(1-bleach):.10;
                {const double grey=(colour_.x+colour_.y+colour_.z)/3;colour_=blend(colour_,P3{grey*1.12,grey*1.08,grey},pale)*dirt;}
                p.colour=p.colour*(1-much_*worn)+colour_*(worn*form);p.metal+=(metal_/much_-p.metal)*much_*worn;p.rough+=(rough_/much_-p.rough)*much_*worn;}
            // Clamps every 240 m, a wider one with a gallery every 960 m; lamps stand on the galleries, they are points and not rings.
            // No two strands have their galleries at the same heights, and on one strand the gaps go from some 300 m to 1,600 m: seen from afar they are places on a rope and not a ruler.
            const auto stands=[&](int n){return 960*(n+.68*(chance(b.seed+401,unsigned(n))-.5)+chance(b.seed+409,3));};int gn=int(std::floor(v/960-chance(b.seed+409,3)+.5));double gc=stands(gn);for(int e:{-1,1})if(std::abs(stands(gn+e)-v)<std::abs(gc-v)){gn+=e;gc=stands(gn);break;}
            const double sharp=near(wv,480),spot=std::clamp((std::min(v+wv/2,gc+6.7)-std::max(v-wv/2,gc-6.7))/wv,0.,1.),lampAt=std::clamp((std::min(v+wv/2,gc+14.77)-std::max(v-wv/2,gc+13.23))/wv,0.,1.);
            double clamp=stripe(v,240,.018,wv),rustAt=stripe(v+9,240,.03,wv);if(own_){const double see=near(wv,120),y0=own_->seam(length_),y1=own_->seam(length_+1),in=std::clamp((std::min(v+wv/2,y0+4.3)-std::max(v-wv/2,y0))/wv,0.,1.),run=v>y1-90?std::exp((v-y1)/(6+40*WorkPlan::wave(b.seed+875,a/2.6,length_)))*std::clamp(1.7*WorkPlan::wave(b.seed+877,a/3.7,length_)-.35,0.,1.)*1.5:0.;clamp=.018+(in-.018)*see;rustAt=.03+(run-.03)*see;}      // clamps on no common grid; from each the rust runs down in tongues
            const double wide=.014+(spot-.014)*sharp,band=std::max(clamp,wide);p.colour=blend(p.colour,{.17,.17,.18},.9*band);p.bend*=1-band;p.fluteLean*=1-band;p.rough+=(.6-p.rough)*band;
            p.colour=blend(p.colour,{.30,.13,.06},.45*rustAt*near(wv,300)+.45*.03*(1-near(wv,300)));      // rust that runs from the clamps
            const double gallery=!clock_()?1:[&]{const double q=chance(b.seed+43,unsigned(gn));if(built_){const WorkPlan& pl=workPlans()[size_t(b.work-1)];const double all_=near(wv,3e4)>0?1.+(.35+1.25*(1-WorkPlan::lone(pl.use(gn),pl.zone(960.*gn)))-1.)*near(wv,3e4):1.;return all_+((pl.placeKept(gn).tall>0?1.25+.7*q:.35)-all_)*sharp;}return 1+((q<.45?.10:q<.82?1.:1.9)/.757-1)*sharp;}();      // almost half the galleries keep only a night light, some are at work
            const double lamps=std::max(6.,std::round(2*pi*h.round/90));const double lampNo=(a+h.round*pi)/(2*pi*h.round/lamps),which=chance(b.seed+419,unsigned(gn),unsigned(int(std::floor(lampNo)))),seesLamp=near(wu*lamps/(2*pi*h.round)*1.3,1.),burns=.36+((which<.36?1.:0.)-.36)*seesLamp;
            p.glow=P3{1.,.74,.44}*(gallery*(.0016+(lampAt-.0016)*sharp)*stripe(a+h.round*pi,2*pi*h.round/lamps,.018,wu)*300*burns*dark);      // floodlights for work at the cables; two of three are off
            if(clock_()){      // THE GALLERY IS HOUSES ROUND THE STRAND: three storeys of rooms, 4 m wide, with walls between; two or three neighbours are one crew's. Most are dark.
                const double y_=v-(gc-6.7),tall=4.4,in_=(.014+(spot-.014)*sharp),row=std::clamp(std::floor(y_/tall),0.,2.),steep_=std::abs(d.y)/std::max(.02,std::abs(h.n.dot(d))),hidden=std::clamp(1-.6*steep_/2.2,.03,1.),glass=(stripe(y_,tall,.5,wv)*sharp+.5*(1-sharp))*stripe(a,4,.62,wu)*.8;
                const unsigned crew=unsigned(int(std::floor(a/12))),wing=unsigned(int(std::floor(a/70)));const double k3=near(std::max(wu/12,wv/tall)*1.3,1.),k4=near(wu/70*1.3,1.),q3=chance(b.seed+421+unsigned(row),unsigned(gn),crew),q4=chance(b.seed+431,unsigned(gn),wing);
                const double wing_=1+((q4<.5?.15:q4<.85?1.:3.2)/.905-1)*k4,part_=std::min(.8,.17*gallery*wing_),on=part_+((q3<part_?1.:0.)-part_)*k3,w_=.35+.5*(chance(b.seed+433,crew,unsigned(gn))-.5)*k3;
                p.glow=p.glow+P3{1.,.62+.2*w_,.30+.4*w_}*(in_*glass*on*hidden*.9*dark);}
            if(clock_()){const double off_=v-gc-14,pool=std::exp(off_<0?off_/9:-off_/14)*near(wv,60)+.024*(1-near(wv,60));
                // Each burning lamp throws its own cone, wider the farther the wall lies from it, over its neighbours' too; all together as much light as before.
                double cones=1;if(seesLamp>0&&pool*gallery*dark>1e-6){const double gap=2*pi*h.round/lamps,wide_=22+.8*std::min(40.,std::abs(off_)),here=std::floor(lampNo);double sum_=0;for(int j=-2;j<=3;++j){const double no=here+j,m_=no-lamps*std::floor(no/lamps),x_=(lampNo-no)*gap;if(chance(b.seed+419,unsigned(gn),unsigned(int(m_)))<.36)sum_+=std::exp(-x_*x_/(2*wide_*wide_));}cones=1+(sum_*gap/(wide_*2.507)/.36-1)*seesLamp;}
                p.glow=p.glow+times_(p.colour,P3{1.,.74,.44})*(.09*pool*gallery*cones*dark);}      // what they give the strands round the gallery
            // Every warning lamp hangs at its own height: the strand's own, and each of the three round it 200 to 900 m from the next.
            struct Warn {double c=0;int n=0;Warn(unsigned seed,double v,int side){const double at=chance(seed+879,1);n=int(std::floor(v/4800-at+.5));c=4800*(n+at+.36*(chance(seed+881,unsigned(n),unsigned(side))-.5));}double band(double v,double w)const{const double k=near(w,1400);return .0008+(std::clamp((std::min(v+w/2,c+1.92)-std::max(v-w/2,c-1.92))/w,0.,1.)-.0008)*k;}};
            const Warn warn_(b.seed,v,b.style==Thread?0:(int(std::floor((a+h.round*pi)/(2*pi*h.round/3)+.49))+3)%3);
            const double lampFar_=specksOn()?speckShare(0,h.foot,.02*2*pi*h.round/3,std::sqrt(std::max(0.,1-d.y*d.y))):1-near(h.foot,40);if(!specksOn()&&lampFar_>0)p.glow=p.glow+P3{1.,.05,.02}*(warn_.band(v,wv)*(b.style==Thread?.02:stripe(a+h.round*pi,2*pi*h.round/3,.02,wu))*700*.006*(.12+.88*dark)*lampFar_);
            if(b.style!=Thread){      // near by a warning lamp is a lamp: a red glass of 90 cm on the wall and the red pool it throws round itself
                const double gap=2*pi*h.round/3,da=std::remainder(a+h.round*pi-.01*gap,gap),dv=v-warn_.c,rr=da*da+dv*dv,near_=1-lampFar_;if(rr<9e4&&near_>0){const double beat=speckBeat(b.seed,warn_.n),r_=std::max(.9,.6*h.foot),in_=std::clamp((r_-std::sqrt(rr))/std::max(.02,h.foot)+.5,0.,1.),E=700*.006*3.84*.02*gap,core=std::min(12.,.55*E/2.545),wide_=std::hypot(1.7,h.foot),L=(.12+.88*dark)*beat*near_;      // the same light as the far point: a red glass that stays red, the rest a soft pool round it
                    p.glow=p.glow+P3{1.,.05,.02}*(L*(in_*core*.81/(r_*r_)+(E-core*2.545)*wide_/(2*pi*std::pow(rr+wide_*wide_,1.5))*(.6+.4*std::min(2.,(p.colour.x+p.colour.y+p.colour.z)/.45))));}
            }else{      // on a thin thread: one red lamp of 90 cm and its light on the thread above and below
                const double dv=std::abs(v-warn_.c),near_=1-lampFar_;if(dv<400){const double tall_=std::max(.9,1.2*wv),in_=std::clamp((tall_/2-dv)/std::max(.02,wv)+.5,0.,1.)*.9/tall_;p.glow=p.glow+P3{1.,.05,.02}*((in_*5+.16*std::exp(-dv/2.5)*near(wv,8))*(.12+.88*dark)*near_*speckBeat(b.seed,warn_.n));}
            }
            break;}
        case Tube:{const double under=std::clamp(.5+4*d.dot(P3{-h.at.x,0,-h.at.z}.unit()),0.,1.);p.colour=blend({.22,.22,.23},{.7,.7,.7},under);if(!tubesOut())p.glow=P3{1.,.95,.86}*(72*under);break;}      // a reflector covers the side towards the axis: only who looks up from the land sees the light
        case Track:
            p.metal=.7;p.rough=.35;
            {      // marks only at the stops, some 3 to 7 km apart; everywhere else the lifts bring their own light
                p.colour=blend({.15,.15,.155},{.105,.105,.11},stripe(v,12,.25,wv));const int st=int(std::floor(v/4800));const double at_=4800*(st+.2+.6*chance(b.seed+811,unsigned(st))),in_=near(wv,900),stop_=.05+((std::abs(v-at_)<120?1.:0.)-.05)*in_;p.glow=P3{1.,.80,.56}*(stop_*stripe(v-at_,24,.04,wv)*.9*dark);{
                    static const double gaps[5]={36,48,60,78,104};const double s_=gaps[int(chance(b.seed,821)*4.999)],each=near(wv,s_),mean_=.052;
                    const double from_=v/1400+chance(b.seed,823),q_=chance(b.seed+825,unsigned(int(std::floor(from_)))),level=1+((q_<.45?.25:q_<.80?.9:2.6)/.9475-1)*near(wv,1400);double sum_=0;
                    if(each>0){const int n_=int(std::floor(v/s_));for(int j=-1;j<=1;++j){const unsigned m_=unsigned(n_+j);if(chance(b.seed+827,m_)<.125)continue;const double dv=std::abs(v-s_*(n_+j+.5+.4*(chance(b.seed+829,m_)-.5))),tall_=std::max(1.4,1.2*wv),own_=.7+.6*chance(b.seed+831,m_),r_=std::hypot(3.5,wv);const double heads_=stripe(a+chance(b.seed+833,m_)*2*pi*h.round/3,2*pi*h.round/3,.2,wu)/.2;
                        sum_+=own_*(.97*heads_*std::clamp((tall_/2-dv)/std::max(.02,wv)+.5,0.,1.)/tall_+.03*std::exp(-dv/r_)/(2*r_));}sum_*=s_/.875;}
                    p.glow=p.glow+P3{.55,.80,1.}*(mean_*level*(1+(sum_-1)*each)*dark);}break;}
        case House:case Tower:case Hub:{
            static const P3 base[5]={{.60,.55,.47},{.50,.47,.43},{.42,.33,.25},{.62,.61,.58},{.34,.37,.36}};
            p.colour=base[int(chance(b.seed,2)*4.999)]*(1+.10*cell(a,380,wu)+.05*cell(v,22,wv));p.rough=.78;
            if(h.deck&&h.cap){const unsigned i=unsigned(int(std::floor(a/110))),j=unsigned(int(std::floor(v/60))),i2=unsigned(int(std::floor(a/22))),j2=unsigned(int(std::floor(v/18)));const double q=near(wu/110,1.)*near(wv/60,1.),q2=near(wu/22,1.)*near(wv/18,1.),u1=chance(b.seed+163,i,j),u2=chance(b.seed+165,i2,j2),on=.2*(1+((u1<.55?.06:u1<.85?.55:1.)/.348-1)*q)*(1+((u2<.5?.12:u2<.8?.8:3.)/.9-1)*q2);const bool up=h.n.y>0;
                p.colour=blend({.36,.34,.31},{.20,.17,.14},.6*stripe(v,45,.4,wv))*(1+.4*cell(a,30,wu));p.glow=times_(p.colour,P3{1.,.74,.44})*((up?.30:.10)*on*dark)+(up?P3{0,0,0}:P3{1.,.80,.52}*(stripe(v,30,.02,wv)*stripe(a,30,.02,wu)*50*on*dark));break;}
            if(h.part==2&&!(h.dock>0)){p.colour=p.colour*.95;if(!h.deck&&b.style!=Tower)p.glow=times_(p.colour,P3{1.,.76,.46})*(.045*dark*(h.cap&&h.n.y>0?1.:.6));break;}      // sill, lintel or cheek of a recess: bare stone
            // Inside a great bay: bare steel and stone, crane rails and a pale working floor. By night two of three bays are at work: rows of real lamps hang under the ceiling, and the light on walls and floor falls off with the distance from them.
            if(h.dock>0){const double burn=dark+(1-dark)*.8;      // a hall 100 m deep and more needs its lamps by day as well
                const double z=h.dock-1,wr=h.foot/c,shift=z*7.13-std::floor(z*7.13),work=shift<.34?.03:shift<.78?.7:1.25;p.colour=h.cap?(h.n.y>0?P3{.34,.32,.29}:P3{.20,.20,.20}):P3{.40,.38,.35}*(.8+.4*z);p.rough=.75;
                // Lamps hang in rows 26 m apart along the front and 34 m into the depth, two of five are off. Each lights what is under it; between them it is dim, and down at the floor of a high bay hardly half arrives.
                const double deep=h.set;const auto lampOn_=[&](int i,int j){return chance(b.seed+701,unsigned(i),unsigned(j)+unsigned(z*9999))<.6?1.:0.;};
                if(h.cap){p.colour=p.colour*(1-.35*stripe(v,36,.06,wr))*(1+.25*cell(a,22,wr));const int i=int(std::floor(a/26)),j=int(std::floor(v/34));const double du=a-(i+.5)*26,dv=v-(j+.5)*34,k=near(wr/20,1.),r2=du*du+dv*dv,on=.6+(lampOn_(i,j)-.6)*k;
                    if(h.n.y<0){const double dot_=std::clamp((1.6+wr/2-std::sqrt(r2))/wr,0.,1.)*std::min(1.,3.2/wr)*std::min(1.,3.2/wr);p.glow=P3{1.,.82,.56}*((dot_*k+.009*(1-k))*22*on*work*burn)+times_(p.colour,P3{1.,.80,.54})*(.03*work*burn);}
                    else p.glow=times_(p.colour,P3{1.,.80,.54})*((.05+.30*((std::exp(-r2/90)-.31)*k+.31))*on*work*burn);}
                else{p.colour=p.colour*(1-.4*stripe(v,24,.06,wv))*(1+(1-h.fine)*.55*(stripe(a,26,.09,wu)-.09))*(1-(1-h.fine)*.45*(stripe(v,9,.84,wv)-.84))*(1+.22*cell(a+31*std::floor(v/9),13,wu));const double down=std::max(0.,double(h.roof));const int i=int(std::floor(a/26));const double du=a-(i+.5)*26,k=near(wu/20,1.),on=.6+(lampOn_(i,int(deep/34))-.6)*k,cone=down<6?.15:1.,side_=4+.20*down,pool_=std::exp(-du*du/(side_*side_*.5)),fall=1/(1+std::pow(down/26,1.7)),gate_=chance(b.seed+703,unsigned(int(std::floor(a/52))),unsigned(z*9999));
                    p.glow=times_(p.colour,P3{1.,.80,.54})*(.42*on*work*cone*fall*(.12+.88*(pool_*k+.6*(1-k)))*burn);
                    // The back wall has work floors with rooms, dark gates of ships' height and here and there a ship before it that stands black against the light.
                    const double rooms_=stripe(v,4.5,.45,wv)*stripe(a,3.6,.6,wu),floor_=std::floor(v/4.5),open_=chance(b.seed+705,unsigned(int(floor_)),unsigned(int(std::floor(a/11))));const double k3=near(std::max(wv/4.5,wu/11)*1.3,1.),part_=gate_<.4?.02:.16;p.glow=p.glow+P3{1.,.70,.42}*(rooms_*(part_+((open_<part_?1.:0.)-part_)*k3)*.9*burn);
                    if(gate_<.4){const double u_=a-(std::floor(a/52)+.5)*52,in_=std::clamp((19-std::abs(u_))/wu+.5,0.,1.)*std::clamp((down-14)/wv+.5,0.,1.);p.colour=p.colour*(1-.7*in_);p.glow=p.glow*(1-.85*in_);}
                    // A bay 270 m high is not lit from its ceiling alone: lamps stand under every second gallery, 26 m apart where there is work, 52 m apart and one in two dark where the bay rests. Each throws its cone down the wall.
                    if(watch_()){constexpr double lh=18;const double lw=shift<.34?52:26,flat_=58.3/(lw*lh),rest_=shift<.34?.5:.85,cu_=std::floor(a/lw),cv_=std::floor(v/lh),la=a-(cu_+.5)*lw,low_=(cv_+1)*lh-.6-v,kl=near(wu/lw*1.3,1.)*near(wv/lh*1.3,1.),walk_=chance(b.seed+889,unsigned(int(std::floor(cu_/3))),unsigned(int(cv_))+unsigned(z*9999))<rest_?1.:0.,burn_=rest_+(walk_-rest_)*kl,wide_=1.5+.35*std::max(0.,low_),cone_=low_>0?std::exp(-la*la/(2*wide_*wide_)-low_/7):0.,bulb_=la*la+low_*low_<.09?60*near(std::max(wu,wv)/.5,1.):0.;
                        p.glow=p.glow+times_(p.colour,P3{1.,.80,.54})*(.42*burn_*(flat_+(cone_-flat_)*kl)*burn)+P3{1.,.80,.54}*(.42*burn_*kl*bulb_*.1*burn);}}
                break;}
            if(h.cap&&b.plan&&h.n.y>0&&town){const auto e=deckFace(deckPlans()[size_t(b.plan-1)],h.at.x,h.at.z,h.foot/c,std::abs(h.n.dot(d)),d);p.colour={e[0],e[1],e[2]};p.rough=.85;p.glow=P3{e[3],e[4],e[5]}*dark+P3{e[6],e[7],e[8]}*(.15+.85*dark);p.wall={e[9],e[10],e[11]};p.deep={e[12],e[13],e[14]};p.far=true;break;}
            if(h.cap){p.colour=blend({.44,.41,.36},{.10,.17,.06},.27);
                if(b.style==Tower&&clock_()){      // the roof of a tower: plots of 20 to 40 m, each with one use, and ways between them
                    const double wr=h.foot/c;const auto side_=[&](double q,double size,unsigned salt,double& e){int n=int(std::floor(q/size));const auto line=[&](int g){return (g+.6*(chance(b.seed+salt,unsigned(g),7)-.5))*size;};if(q<line(n))--n;else if(q>=line(n+1))++n;e=std::min(q-line(n),line(n+1)-q);return unsigned(n);};
                    double e1,e2;const unsigned i=side_(v,29,811,e1),j=side_(a+97.*chance(b.seed+813,i),36,815+i*3u,e2);const double q=chance(b.seed+817,i,j),k=near(wr/29*1.3,1.),way_=std::clamp((1.7-std::min(e1,e2))/wr+.5,0.,1.)*std::min(1.,3.4/wr);static const P3 plot[5]={{.30,.28,.25},{.10,.145,.055},{.36,.33,.28},{.17,.17,.175},{.24,.20,.16}};static const P3 all_=plot[0]*.30+plot[1]*.26+plot[2]*.18+plot[3]*.14+plot[4]*.12;
                    const int use=q<.30?0:q<.56?1:q<.74?2:q<.88?3:4;p.colour=blend(blend(all_,plot[use]*(.85+.3*chance(b.seed+819,i,j)),k),P3{.33,.31,.285},.85*way_+.10*(1-k));if(h.n.y<0)p.colour=P3{.22,.21,.20};}
                if(b.style!=Tower){const bool up=h.n.y>0;const double wr=h.foot/c;const int i=int(std::floor(v/85)),j=int(std::floor((a+300*chance(b.seed+193,unsigned(i)))/140)),k=int(std::floor(v/24)),m=int(std::floor((a+90*chance(b.seed+197,unsigned(k)))/38));const double k1=near(wr/85*1.3,1.),k2=near(wr/24*1.3,1.),q=chance(b.seed+199,unsigned(i),unsigned(j));
                    const P3 own=!up?P3{.24,.23,.22}*(.6+.8*q):q<.30?P3{.19,.21,.14}:q<.55?P3{.33,.31,.28}:q<.78?P3{.26,.25,.24}:q<.92?P3{.33,.28,.24}:P3{.21,.23,.24};static const P3 top=P3{.19,.21,.14}*.30+P3{.33,.31,.28}*.25+P3{.26,.25,.24}*.23+P3{.33,.28,.24}*.14+P3{.21,.23,.24}*.08;
                    const P3 mean=up?top:P3{.24,.23,.22};
                    // THE GROUND IS A TOWN'S: districts of 500 to 1,400 m, no two alike, with avenues of 26 to 60 m between them. 0 houses round courts, 1 a garden, 2 a square, 3 a landing field, 4 stores and yards without a light, 5 workshops.
                    const auto cut=[&](double q,double size,unsigned salt,double& e){int n=int(std::floor(q/size));const auto border=[&](int g){return (g+.38*(2*chance(b.seed+salt,unsigned(g),7)-1))*size;};if(q<border(n))--n;else if(q>=border(n+1))++n;e=std::min(q-border(n),border(n+1)-q);return n;};
                    double ev,ea;const int ri=cut(v,430,457,ev),rj=cut(a+311.*chance(b.seed+461,unsigned(ri)),950,463+unsigned(ri)*7u,ea);const double k0=near(wr/430*1.3,1.),z0=chance(b.seed+459,unsigned(ri),unsigned(rj)),z1=chance(b.seed+465,unsigned(ri),unsigned(rj));
                    const int use=!up?(z0<.55?4:5):z0<.36?0:z0<.52?1:z0<.61?2:z0<.71?3:z0<.86?4:5;static const P3 floor_[6]={{.27,.25,.22},{.10,.145,.055},{.40,.37,.32},{.15,.15,.155},{.25,.245,.235},{.22,.20,.175}};static const P3 mix_=floor_[0]*.36+floor_[1]*.16+floor_[2]*.09+floor_[3]*.10+floor_[4]*.15+floor_[5]*.14;
                    const double half=13+17*z1,av1=std::clamp((half-ev)/wr+.5,0.,1.)*std::min(1.,2*half/wr),av2=std::clamp((half-ea)/wr+.5,0.,1.)*std::min(1.,2*half/wr),avenue=std::max(av1,av2)*k0+.06*(1-k0);
                    const double street=use==0||use==5?std::max(stripe(v+4,85,.10,wr),stripe(a+300*chance(b.seed+193,unsigned(i))+6,140,.09,wr)):0.;
                    {P3 ground=blend(up?mix_:mean,up?floor_[use]*(.85+.3*z1):mean*(.8+.4*z1),k0);if(use==0||use==5)ground=(ground+(own-mean)*(.45*k1*k0))*(1+(.78+.44*chance(b.seed+211,unsigned(k),unsigned(m))-1)*k2*k0);ground=blend(ground,P3{.13,.13,.13},.75*street*k0);
                        if(use==1&&up){const double s1=v+17*std::sin(a/71.),s2=a+23*std::sin(v/57.),path=std::max(stripe(s1,118,.045,wr),stripe(s2,164,.032,wr)),edge_=std::max(stripe(s1+1.6,118,.072,wr),stripe(s2+1.6,164,.052,wr));ground=blend(blend(ground*(1+.35*cell(a+3*v,47,wr)+.25*cell(v-2*a,19,wr)),P3{.045,.07,.028},.8*edge_*k0),P3{.36,.32,.26},.85*path*k0);}
                        if(use==2&&up)ground=ground*(1+.16*(stripe(v,24,.5,wr)-.5)+.16*(stripe(a,24,.5,wr)-.5));
                        if(use==3&&up){const double cx=(std::floor(a/190)+.5)*190,cy=(std::floor(v/190)+.5)*190,l=len_(a-cx,v-cy),ring_=std::clamp((2.2-std::abs(l-62))/wr+.5,0.,1.)*std::min(1.,4.4/wr);ground=blend(ground*(l<60?1.25:1.),P3{.62,.55,.36},.8*ring_*k0);}
                        p.colour=blend(ground,up?P3{.33,.31,.285}:P3{.17,.17,.17},.9*avenue);}
                    if(clock_()){      // Lamps where people are: both sides of every avenue, few in the streets of the houses, many over squares and workshops, round the landing fields; gardens keep the lamps of their paths; yards are dark.
                        static const double dense[6]={.10,.05,.55,.10,.015,.34};static const double denseMean=dense[0]*.36+dense[1]*.16+dense[2]*.09+dense[3]*.10+dense[4]*.15+dense[5]*.14;const double awake=chance(b.seed+467,unsigned(ri),unsigned(rj)),busy=awake<.4?.45:awake<.8?1.:2.1;
                        const int gi=int(std::floor(v/34)),gj=int(std::floor(a/34));const double k8=near(wr/34*1.3,1.),one=chance(b.seed+447,unsigned(gi),unsigned(gj)),strong=1+([](double q){return .25+3*q*q*q;}(chance(b.seed+449,unsigned(gi),unsigned(gj)))-1)*k8;
                        const double part_=std::min(.85,((up?denseMean:.10)+((up?dense[use]:use==5?.22:.03)*busy-(up?denseMean:.10))*k0)*(1-avenue)+.80*avenue),cu_=(gj+.5)*34,cv_=(gi+.5)*34,
                            nearest=use==1?std::min(std::abs(std::remainder(cv_+17*std::sin(cu_/71.)-2.6,118)),std::abs(std::remainder(cu_+23*std::sin(cv_/57.)-2.6,164))):std::min(std::abs(std::remainder(cv_-.2,85)),std::abs(std::remainder(cu_+300*chance(b.seed+193,unsigned(i))-.3,140))),
                            along=up&&use==1?(nearest<17?2.1:.14):up&&(use==0||use==5)?(nearest<17?1.6:.28):1.,part2=std::min(.95,part_*along),on=part_+((one<part2?1.:0.)-part_)*k8;
                        const double k9=near(wr/34*1.3,1.);double lit9=on*strong*.114,far2=1e9;
                    if(k9>0){double sum9=0;const double tall2=20+.30*wr*wr;for(int q1=-1;q1<=1;++q1)for(int q2=-1;q2<=1;++q2){const unsigned g1=unsigned(gi+q1),g2=unsigned(gj+q2);const double x9=(gj+q2+.5+.5*(chance(b.seed+451,g1,g2)-.5))*34,y9=(gi+q1+.5+.5*(chance(b.seed+453,g1,g2)-.5))*34,r9=(a-x9)*(a-x9)+(v-y9)*(v-y9);if(!q1&&!q2)far2=r9;const double fade=1-r9/(25.5*25.5);if(fade<=0||!(chance(b.seed+447,g1,g2)<part2))continue;const double q9=chance(b.seed+449,g1,g2);sum9+=(.25+3*q9*q9*q9)*20*1.35/(tall2*std::pow(1+r9/tall2,1.5))*fade*fade*(3-2*fade);}lit9+=(sum9-lit9)*k9;}
                    const double dot_=std::clamp((.8+wr/2-std::sqrt(far2))/wr,0.,1.)*std::min(1.,1.6/wr)*std::min(1.,1.6/wr);
                        p.glow=p.glow+times_(p.colour,P3{1.,.76,.48})*(.55*lit9*dark)+P3{1.,.80,.52}*(on*strong*(dot_*k9+.0009*(1-k9))*14*dark);}}
                break;}
            // GLASS STANDS ONLY IN THE BACK OF A RECESS. The front itself is a wall of its own kind: pale parapets, plaster, grey piers, dark ribs of a plant. inside_: the share of this place that lies in a recess, real where the depth is, painted where it has faded.
            const bool built_=clock_()&&b.style!=Tower&&!h.deck&&h.kind>0&&h.kind<6&&!(h.dock>0);const double* t_=front_[built_?h.kind:0];const double ox_=t_[2]/t_[0],oy_=t_[5]/t_[3],inside_=built_?(h.part==1?1.:0.)*h.fine+(1-h.fine)*stripe(a-t_[1],t_[0],ox_,wu)*stripe(v-t_[4],t_[3],oy_,wv):0;
            if(built_){static constexpr P3 made_[6]={{1,1,1},{1.22,1.17,1.08},{1.16,.98,.80},{.92,.93,.95},{.50,.55,.60},{.95,.90,.84}};static constexpr double pane_[6]={.8,.92,.86,.92,.40,.80};p.colour=times_(p.colour,made_[h.kind]);windows(pane_[h.kind]*inside_,4,3.2,1.,.74,.90);}
            else if(!h.deck)windows(b.style==Tower?.95:.8,4,3.2,1.);p.colour=blend(p.colour,{.12,.12,.12},.7*stripe(v,48,.07,wv));
            // THE WALLS OF THE TRUNK'S CITY BY NIGHT. A city at night is dark wall with few lit windows. Every house has its own SHARE of lit rooms, most of them hardly any; a district multiplies it (asleep, awake, or plant without a window), a town quarter once more.
            // Each size counts only while a pixel can tell it apart, beyond that its mean: from afar the wall is by itself the average of dark wall and small windows.
            if(clock_()&&(b.style==House||b.style==Tower||b.style==Hub)){
                const bool ring=b.style!=Tower&&h.round>400;
                const auto part=[&](double q,double size,unsigned salt,double& edge){int j=int(std::floor(q/size));const auto border=[&](int k){return (k+.46*(2*chance(b.seed+salt,unsigned(k),9)-1))*size;};if(q<border(j))--j;else if(q>=border(j+1))++j;edge=std::min(q-border(j),border(j+1)-q);return unsigned(j);};
                const auto fine=[&](double wide,double high){return near(wu/wide*1.3,1.)*near(wv/high*1.3,1.);};
                double e0,e1,e2,e3;const double highA=ring?85:38;const unsigned i=part(v,highA,101,e0);
                const double wideA=ring?300+900*std::pow(chance(b.seed+103,i),2.):90;const unsigned j=part(a+977.*chance(b.seed+105,i),wideA,107+i*13,e1);
                // The district: 0 plant and stores, 1 asleep, 2 quiet, 3 awake, 4 the few places where the night shift works and people go out.
                static const double town[5]={0,.18,.85,1.7,2.8};static const double townMean=.17*0+.33*.18+.27*.85+.16*1.7+.07*2.8;const double q0=chance(b.seed+131,i,j);const int kind=q0<.17?0:q0<.50?1:q0<.77?2:q0<.93?3:4;const double k1=fine(wideA,highA);
                // The house: 14 to 200 m wide as its district has them; and tall houses that stand through all districts.
                static const double sizes[5]={18,30,48,95,210};const double wideB=ring?sizes[int(chance(b.seed+167,i,j)*4.999)]:45;unsigned m=part(a+101.*chance(b.seed+169,i,j),wideB,173+i*11+j*3,e2),row=i;double wideH=wideB,highH=highA;
                if(ring){const unsigned c=part(a,230,223,e3);if(chance(b.seed+227,c)<.24){const double half=18+34*chance(b.seed+229,c);if(e3>115-half&&e3<400){m=7777u+c;row=99999u;e2=e3-(115-half);wideH=2*half;highH=400;}}}
                static const double rooms_[5]={.02,.10,.24,.42,.70};const double q1=chance(b.seed+179,row,m);const int home=q1<.36?0:q1<.67?1:q1<.87?2:q1<.97?3:4;const double k2=fine(wideH,highH);
                struct Shares {double at[5][5],row[5]={},all=0;};static const Shares table=[]{Shares t{};static constexpr double pk[5]={.17,.33,.27,.16,.07},ph[5]={.36,.31,.20,.10,.03};for(int k=0;k<5;++k){for(int o=0;o<5;++o){t.at[k][o]=std::min(.45,town[k]/townMean*rooms_[o]);t.row[k]+=ph[o]*t.at[k][o];}t.all+=pk[k]*t.row[k];}return t;}();
                double share_=table.all+(table.row[kind]-table.all)*k1;share_+=(table.at[kind][home]-table.row[kind])*k1*k2;
                // Inside a house no wall is lit evenly: stair towers and wings of 24 m, bands of three storeys, and blocks of 130 m along the rim, each with its own share. Along the rim and up the wall they fade by themselves, so a slanted look from above still sees the ones it can tell apart.
                double hall_=0;{const auto step_=[](double q){return (q<.34?.12:q<.66?.7:q<.90?1.5:2.6)/.8848;};const double cu=near(wu/24*1.3,1.),cv=near(wv/12*1.3,1.),cb=near(wu/130*1.3,1.);
                if(!ring)share_*=(1+(step_(chance(b.seed+281,unsigned(int(std::floor(a/24))),row))-1)*cu)*(1+(step_(chance(b.seed+283,unsigned(int(std::floor(v/12))),m))-1)*cv*k2)*(1+(step_(chance(b.seed+293,unsigned(int(std::floor(a/130))),i))-1)*cb);
                else hall_=cb;}      // in the hub a hall of 130 m by 24 m is lit or dark as one, see below
                if(ring){const double long_=1300+1900*chance(b.seed+59,1),awake=.15+1.7*chance(b.seed+61,unsigned(int(std::floor(a/long_))));share_*=1+(awake-1)*near(wu/long_*1.3,1.);}
                if(h.deck)share_*=.12;
                const bool hoop=b.style==Hub&&b.y1-b.y0<60;double few=1;if(hoop){const double q=chance(b.seed+307,1),arc=260+900*chance(b.seed+311,1),t=chance(b.seed+313,unsigned(int(std::floor(a/arc))));few=(q<.42?.04:q<.74?.25:q<.93?.7:1.3)*(1+((t<.5?.03:t<.8?.8:2.8)/.815-1)*near(wu/arc*1.3,1.));share_*=few;}
                double same_=0,even_=1;if(ring&&!h.deck&&!built_){share_=std::min(.8,share_*2.1);const unsigned hf=unsigned(int(std::floor(v/8))),hu=unsigned(int(std::floor((a+130*chance(b.seed+295,hf))/(45+100*chance(b.seed+297,hf))))),hv=i*5u+hf;const double lo=share_*.35,up=std::min(.9,std::max(.5,share_*1.4)),want=std::clamp((share_-lo)/std::max(1e-6,up-lo),0.,1.);const double hk=hall_*near(wv/8*1.3,1.)*near(wu/45*1.3,1.);share_+=((chance(b.seed+293,hu,hv)<want?up:lo)-share_)*hk;same_=hall_;even_=1+(.45+1.1*chance(b.seed+727,hu,hv)-1)*hall_;}
                if(h.kind==4)share_*=.15;
                    // At night a wall is not strewn with single lights: blocks of some 60 m by five floors are awake or asleep as one. The mean stays that of the district.
                    if(ring&&!h.deck&&built_){{static constexpr double wake[5]={.1,.25,.9,1.6,1.5};share_=std::min(.6,share_*1.45*(1+(wake[kind]*.80-1)*k1));}const double lo=share_*.45,up=std::min(.9,std::max(.40,share_*1.5)),kb=near(wu/29*1.3,1.)*near(wv/4*1.3,1.);const unsigned fl=unsigned(int(std::floor(v/4)));const double lit_block=chance(b.seed+853,unsigned(int(std::floor((a+58*chance(b.seed+857,fl))/(22+30*chance(b.seed+859,fl))))),fl)<(share_-lo)/(up-lo)?up:lo;share_+=(lit_block-share_)*kb;}
                    share_=std::min(share_,.9);
                // The rooms: 3.2 m by 4 m, two or three side by side are one flat and go dark together.
                const double storey=4,bay=3.2,glass=built_?stripe(v,storey,.70,wv)*stripe(a,bay,.86,wu)*.8*inside_:stripe(v,storey,.46,wv)*stripe(a,bay,.62,wu)*.8,room=near(2.2*std::max(wv/storey,wu/(2*bay)),1.),some=near(std::max(wv/(6*storey),wu/(4*2*bay)),1.);const unsigned y=unsigned(int(std::floor(v/storey))),x=unsigned(int(std::floor(a/(2*bay)))),z=unsigned(int(std::floor(a/bay)));
                double lit_=0;if(some>0){const double fv=std::max(wv,1e-3),fu=std::max(wu,1e-3);const int y0=int(std::floor((v-fv/2)/storey)),y1=int(std::floor((v+fv/2)/storey)),x0=int(std::floor((a-fu/2)/(2*bay))),x1=int(std::floor((a+fu/2)/(2*bay)));
                    for(int r=y0;r<=y1;++r){const double wr=std::min(v+fv/2,(r+1)*storey)-std::max(v-fv/2,r*storey);for(int q=x0;q<=x1;++q)if((built_&&chance(b.seed+863,unsigned(r),unsigned(int(std::floor(q/4.))))<.7?chance(b.seed+877,unsigned(r),unsigned(int(std::floor(q/4.)))):chance(b.seed*31u+7,unsigned(r),unsigned(q)))<share_)lit_+=wr*(std::min(a+fu/2,(q+1)*2*bay)-std::max(a-fu/2,q*2*bay));}lit_/=fv*fu;}
                const double hidden=std::clamp(1-(.45+.9*(chance(b.seed+331,i,j)<.4?k1:.4*(1-k1)))*steep/1.84,.03,1.),on_=(share_+(lit_-share_)*some)*hidden,      // from below or above, sills and balconies stand before the glass
                    one_room=chance(b.seed+9,y,x),weak=(1+(.16+4.2*one_room*one_room*one_room*one_room*(1-same_)+same_*(.34+one_room)-1)*room)*even_,cold=kind==4||home==4?.75*k1:0.,w_=.38+.45*cold+(chance(b.seed+5,y,x)-.5)*.5*room;
                p.glow=P3{1.,.60+.22*w_,.28+.42*w_}*(glass*on_*weak*.049*(.12+.88*dark));
                // Close up a lit window is the flat behind it: real furniture, lamps and curtains, seen through a pane in a frame.
                if(const double kr=near(std::max(wu,wv),.6);kr>0&&glass*on_>1e-3){const double pw=built_?.86*bay:.62*bay,ph=built_?.70*storey:.46*storey,sill=built_?0.:.9;const double fa=std::floor(a/bay),fv=std::floor(v/storey),x_=a-fa*bay-pw/2,y_=v-fv*storey-ph/2;const int side_=int(fa-2*std::floor(fa/2));const unsigned who=b.seed*31u+y*1009u+x*7919u;
                    static constexpr int uses_[8]={civ::Rooms::Living,civ::Rooms::Living,civ::Rooms::Kitchen,civ::Rooms::Living,civ::Rooms::Sleep,civ::Rooms::Tea,civ::Rooms::Study,civ::Rooms::Craft};const int use_=home==4||kind==4?int(civ::Rooms::Craft):uses_[int(chance(who,871)*7.999)];
                    const P3 seen_=roomBehind(h,d,std::max(wu,wv),who,use_,2,2*bay,std::clamp(x_,-pw/2,pw/2),std::clamp(y_,-ph/2,ph/2),pw/2,ph/2,side_*bay+pw/2,sill+ph/2);
                    const double bw=std::max(wu,.03),bh=std::max(wv,.03),bars=std::max(std::clamp((.035+wu/2-std::abs(x_))/bw,0.,1.)*std::min(1.,.07/bw),built_?std::clamp((.035+wv/2-std::abs(y_-.55))/bh,0.,1.)*std::min(1.,.07/bh):0.),rim_=std::max(std::clamp((std::abs(x_)-pw/2+.06)/bw+.5,0.,1.),std::clamp((std::abs(y_)-ph/2+.06)/bh+.5,0.,1.));
                    p.glow=p.glow*(1-kr)+seen_*(kr*glass/.8*on_*(1-bars)*(1-rim_)*(.12+.88*dark));}
                // By day: houses and districts of unlike stone, a joint between two houses, ledges with green on some.
                p.colour=p.colour*(1+(.86+.28*chance(b.seed+151,i,j)-1)*k1)*(1+(.92+.16*chance(b.seed+181,row,m)-1)*k2);
                p.colour=p.colour*(1-.30*(stripe(v,4,.10,wv)-.10)*near(wv,4)-.05*(stripe(a,8,.03,wu)-.03)*near(wu,8));      // the floors' edges, and thin joints between plates
                // The fronts: every house is built in one of four ways, each part several metres wide and in true size: ribbons of glass between bright parapets, loggias set back behind their frames, tall piers, or plant with grilles and ducts.
                if(ring&&!h.deck&&h.kind>0&&h.kind<5&&h.fine<1){const double* t=front_[h.kind];static constexpr double dim_[5]={0,.34,.40,.36,.30};const double on_x=t[2]/t[0],on_y=t[5]/t[3];p.colour=p.colour*(1+dim_[h.kind]*(1-h.fine)*(on_x*on_y-stripe(a-t[1],t[0],on_x,wu)*stripe(v-t[4],t[3],on_y,wv)));}
                if(ring){const double joint=std::clamp((1.-e2)/wu+.5,0.,1.)*std::min(1.,2/wu)*k2;p.colour=p.colour*(1-.5*joint);p.glow=p.glow*(1-joint);
                    if(!h.deck){const double lip=std::clamp((5.5-e0)/wv+.5,0.,1.)*std::min(1.,11/wv);if(chance(b.seed+233,i,j)<.22)p.colour=blend(p.colour,{.09,.13,.05},.8*lip*k1);
                        // Streets under arcades at the foot of two of five districts. No street is one line: stretches of some 90 m are dark, dim, bright, now and then a square; it climbs a few steps from quarter to quarter and is of unlike height.
                        const double low=v-(int(i)+.46*(2*chance(b.seed+101,i,9)-1))*highA;double e5,e6;const unsigned n=part(a+53.*chance(b.seed+241,i),90,243+i*7,e5),g=part(a,240,251+i*5,e6);const double k5=near(wu/90*1.3,1.),q5=chance(b.seed+257,i,n),qg=chance(b.seed+263,i,g);
                        const double way=chance(b.seed+157,i,j)<.4?.4+1.2*chance(b.seed+159,i,j):0.,level5=q5<.24?0.:q5<.56?.35:q5<.86?1.:q5<.96?1.7:3.5,mean5=.32*.35+.30+.10*1.7+.04*3.5,run=1+(level5/mean5-1)*k5;
                        const double off=(qg<.45?0.:qg<.65?4.:qg<.85?8.:13.)*k5,tall=5*(1+(.5+chance(b.seed+269,i,n)-1)*k5),sees=near(wv/highA,1.),covered=std::clamp(1-3.5*steep/5,.04,1.),band=covered*(std::clamp((std::min(low+wv/2,off+tall)-std::max(low-wv/2,off))/wv,0.,1.)*sees+5/highA*(1-sees));
                        const double c1=chance(b.seed+271,unsigned(int(std::floor(a/25))),i),lamp=.35+1.6*(1+(1.6*c1-.8)*near(wu/25,1.))*stripe(a,25,.4,wu);const double hides=chance(b.seed+317,unsigned(int(std::floor(a/13))),i)<.4?0.:1.,seen=.6+(hides-.6)*near(wu/13,1.);
                        // Lamps at the foot of a district, 28 m apart, throw their light up the wall: a pool that widens and fades. Plant and sleeping districts have few of them.
                        {static const double part_[5]={.25,.30,.75,.95,1.};static const double mean_=.17*.25+.33*.30+.27*.75+.16*.95+.07*1.;const double lw=28,la=a-(std::floor(a/lw)+.5)*lw,kl=near(wu/lw*1.3,1.),want=mean_+(part_[kind]-mean_)*k1,one_=chance(b.seed+719,unsigned(int(std::floor(a/(lw*6)))),i),burn_=want+((one_<want?1.:0.)-want)*kl,wide_=3.2+.17*(low>highA*.5?low-highA*.5:std::max(0.,low)),pool_=std::exp(-la*la/(2*wide_*wide_)),flat_=std::min(1.,wide_*2.507/lw)*sees+.31*(1-sees),upper=.35+((chance(b.seed+739,i,j)<.35?1.:0.)-.35)*k1,rise=low>0?std::exp(-low/15):0.,high_=low-highA*.5,rise2=high_>0?std::exp(-high_/13):0.,rises=(rise+.8*upper*rise2)*sees+(15+.8*.35*12.5)/highA*(1-sees);      // cones that stay apart: dark wall between two lamps and above them
                            p.glow=p.glow+times_(p.colour,P3{1.,.77,.49})*((h.kind?.07:.34)*burn_*rises*(flat_+(pool_-flat_)*kl)*(hoop?.45*few:1.)*dark);}
                        p.glow=p.glow*(1-band)+P3{1.,.74,.44}*(band*(way*k1+.4*(1-k1))*run*lamp*seen*(hoop?.45*few:1.)*.11*dark);}}
                // A lit recess: one lamp under its ceiling, bright near it and dim at the floor and in the corners. Lit or dark as a whole; how many are lit is the district's affair.
                if(built_){static constexpr double lit5[5]={0.,.015,.26,.86,.96};static constexpr double mean5_=.17*0.+.33*.015+.27*.26+.16*.86+.07*.96;const double ku=near(wu/t_[0]*1.3,1.),kv=near(wv/t_[3]*1.3,1.),kk_=ku*kv,cu=std::floor((a-t_[1])/t_[0]+.02),cv=std::floor((v-t_[4])/t_[3]+.02),want=mean5_+(lit5[kind]-mean5_)*k1;
                    const double run_=std::floor(cu/5),one_=chance(b.seed+881,unsigned(int(run_)),unsigned(int(cv)))<.75?chance(b.seed+883,unsigned(int(run_)),unsigned(int(cv))):chance(b.seed+751,unsigned(int(cu)),unsigned(int(cv))),slab_=(1-.6*stripe(v,4,.16,wv))/(1-.6*.16),on_=want+((one_<want?1.:0.)-want)*kk_,x_=a-t_[1]-cu*t_[0]-t_[2]/2,down_=t_[5]-(v-t_[4]-cv*t_[3]),fall_=1/(1+4*x_*x_/(t_[2]*t_[2])*3+std::max(0.,down_)*std::max(0.,down_)/(.13*t_[5]*t_[5]+1)),s1_=chance(b.seed+757,unsigned(int(cu)),unsigned(int(cv))),strength_=.30+2.1*s1_*s1_,hue_=chance(b.seed+761,unsigned(int(cu)),unsigned(int(cv)));const P3 lamp_=blend(P3{1.,.79,.53},hue_<.6?P3{1.,.72,.42}:hue_<.86?P3{1.,.84,.64}:P3{.86,.95,1.},kk_);
                    p.glow=p.glow+times_(p.colour*(1/.9),lamp_)*(.16*on_*slab_*(1+(strength_-1)*kk_)*(.33+(fall_-.33)*kk_)*inside_*(.12+.88*dark));
}      // the recesses end here
                    // THE WATCH: plant and stores have no window, but somebody walks their catwalks all night. A caged lamp every 36 m under every fifth floor throws a cone down the ribs; sleeping districts keep one in five. The back wall of a hall cut through a block (deck) has them on seven stretches of ten: ships land before it.
                    if(watch_()&&!h.cap&&(b.style==House||b.box>0)){static constexpr double part_[5]={.86,.20,.10,.06,.06};static constexpr double mean_=.17*.86+.33*.20+.27*.10+.16*.06+.07*.06;constexpr double lw=36,lh=20,flat_=58.3/(lw*lh);const double cu_=std::floor(a/lw),cv_=std::floor(v/lh),la=a-(cu_+.5)*lw,down=(cv_+1)*lh-.6-v,kl=near(wu/lw*1.3,1.)*near(wv/lh*1.3,1.),want_=h.deck?.7:mean_+(part_[kind]-mean_)*k1,walk_=chance(b.seed+887,unsigned(int(std::floor(cu_/5))),unsigned(int(cv_)))<want_?1.:0.,burn_=want_+(walk_-want_)*kl,wide_=1.5+.35*std::max(0.,down),pool_=down>0?std::exp(-la*la/(2*wide_*wide_)-down/7):0.,bulb_=la*la+down*down<.09?60*near(std::max(wu,wv)/.5,1.):0.;
                        p.glow=p.glow+times_(p.colour,P3{1.,.80,.54})*(.42*burn_*(flat_+(pool_-flat_)*kl)*(h.part==1?.55:1.)*dark)+P3{1.,.80,.54}*(.42*burn_*kl*bulb_*.1*dark);}
                    // STAIRS: a house with flat faces has a stairwell every 46 m, a strip of glass 2.4 m wide from the ground to the roof. Its light burns all night on most landings.
                    if(watch_()&&!h.deck&&!h.cap&&b.box>0&&b.r0>14){constexpr double gap_=46,wide_=2.4;const double ks=near(wu/gap_*1.3,1.),ky=near(wv/4*1.3,1.),cs=std::floor(a/gap_),off=(.3+.4*chance(b.seed+893,unsigned(int(cs))))*gap_;const double strip=wide_/gap_+(stripe(a-cs*gap_-off,1e6,wide_/1e6,wu)-wide_/gap_)*ks,pane_=.4+(stripe(v-1.2,4,.4,wv)-.4)*ky,on_=.8+((chance(b.seed+897,unsigned(int(cs)),unsigned(int(std::floor(v/4))))<.8?1.:0.)-.8)*ks*ky;
                        p.colour=blend(p.colour,{.05,.06,.07},.8*strip*pane_);P3 stair_=P3{1.,.86,.66}*.20;if(const double kr=near(std::max(wu,wv),.6);kr>0&&strip*pane_>1e-3)stair_=stair_*(1-kr)+roomBehind(h,d,std::max(wu,wv),b.seed*13u+unsigned(int(cs))*409u+unsigned(int(std::floor(v/4))),civ::Rooms::Uses,1,3.4,std::clamp(a-cs*gap_-off-wide_/2,-wide_/2,wide_/2),std::clamp(v-std::floor(v/4)*4-2.,-.8,.8),wide_/2,.8,1.7,2.)*(kr*1.*(1-std::clamp((.04+wu/2-std::abs(a-cs*gap_-off-wide_/2))/std::max(wu,.03),0.,1.)*std::min(1.,.08/std::max(wu,.03))));
                        p.glow=p.glow*(1-strip)+stair_*(strip*pane_*on_*dark);}
                if(h.deck)p.colour=p.colour*.6;
            }
            break;}
        case Land:
            p.colour=h.bore?P3{.14,.19,.08}*(1+.8*cell(a,900,wu)+.6*cell(v,420,wv)):P3{.5,.5,.5};if(h.bore)p.glow=P3{1.,.75,.45}*(.05*dark);p.rough=.9;break;
        case Wheeled:{if(!town){p.colour={.20,.21,.20};p.rough=.7;p.glow=P3{1.,.72,.42}*(.02*dark);break;}const auto e=great().far({h.at.x,h.at.y-wheelOf().mid,h.at.z},{h.n.x,h.n.y,h.n.z},std::max(wu,1.));p.colour={e[0],e[1],e[2]};p.rough=.7;p.glow=P3{1.,.72,.42}*(4*e[3]*dark);p.own=great().tubes({h.at.x,h.at.y-wheelOf().mid,h.at.z});break;}
        case Wagon:{
            const P3 coat[4]={{.62,.60,.55},{.40,.12,.07},{.10,.20,.24},{.55,.42,.20}};p.colour=blend(coat[int(chance(b.seed,1)*3.999)],{.3,.3,.3},.3*stripe(v,11,.06,wv));p.rough=.35;p.metal=.2;if(!h.cap)windows(.8,5.5,4.8,1.6);
            p.glow=p.glow+P3{1.,.86,.66}*(stripe(v-b.y0,b.y1-b.y0,1.2/(b.y1-b.y0),wv)*7*dark);break;}      // a band of lamps at each deck's edge
        case Spoke:
            p.colour=blend(P3{.52,.51,.48}*(1+.2*cell(v,180,wv)),{.15,.15,.16},stripe(v,60,.1,wv));p.rough=.5;windows(.25,3.5,4,b.y1<2e4?.8:.26);break;
        default:
            p.colour=blend(P3{.48,.49,.50}*(1+.25*cell(a,600,wu)+.2*cell(v,150,wv)),{.14,.15,.16},stripe(a,300,.06,wu));p.rough=.5;p.metal=.2;windows(.3,4,5,.8);
    }
    return p;
}
// THE LIGHT OF A LIT TOWN. Its lamps make the paving and the houses shine; a wall beside it sees that as a bright floor out to the plate's rim: .5 (1 - g / sqrt(g g + s s)) of it at height g, an underside s s / (s s + g g). The floor's mean is asked from the town's own far form.
inline P3 deckGlow(P3 on,P3 n){static const std::vector<std::pair<std::array<double,2>,P3>> town=[]{std::vector<std::pair<std::array<double,2>,P3>> q;for(const auto& p:deckPlans()){if(p.hu>0)continue;P3 sum{0,0,0};int many=0;for(int k=0;k<48;++k){const double in_=std::max(p.hole,p.rin),r=std::sqrt(in_*in_+(p.rout*p.rout-in_*in_)*(k+.5)/48),t=k*2.39996;const auto e=deckFace(p,r*std::cos(t),r*std::sin(t),160,.7,P3{.714,-.7,0}.unit());sum=sum+P3{e[3]+e[6],e[4]+e[7],e[5]+e[8]};++many;}q.push_back({{p.y,p.rout},sum*(1./many)});}std::sort(q.begin(),q.end(),[](const auto& x,const auto& y){return x.first<y.first;});return q;}();
    const double r=len_(on.x,on.z);const auto* own=Overhead::get().floor(on.y+5,r);if(!own)return {0,0,0};auto at=std::lower_bound(town.begin(),town.end(),*own,[](const auto& x,const std::array<double,2>& y){return x.first<y;});if(at==town.end()||at->first!=*own)return {0,0,0};
    const double g=std::max(0.,on.y-(*own)[0]),s=std::max(1.,(*own)[1]-r),side=.5*(1-g/std::sqrt(g*g+s*s)),down=s*s/(s*s+g*g);return at->second*(n.y<0?side*(1+n.y)-down*n.y:side*(1-n.y));}
// THE CHARACTER OF A HARBOUR in its colours and lamps: one factor for everything on it, so near and far stay the same. The town on an open deck keeps its own.
#include "civ-cable-mean.hpp"
inline Paint paint(const Hit& h,P3 d,double dark,const Wheel* town){
    Paint p=paint_(h,d,dark,town);const Body& b=*h.b;if(b.work&&town&&!h.cap)wornWorks(p,h,d,dark);if(!b.mood||b.style==Sheath)return p;if(h.cap&&b.plan&&h.n.y>0)return p;const double q=chance(b.seed,881),z=chance(b.seed,883);
    if(b.style==Tube){static const P3 tone[10]={{1,1,1},{1.,.58,.28},{.80,.92,1.},{1,1,1},{.88,1.,.74},{.74,.90,1.12},{1.,.56,.20},{1.,.72,.42},{1.,.84,.60},{.46,.72,1.25}},cloth_[5]={{1.,.42,.22},{1.,.78,.36},{.42,1.,.72},{1.,.34,.46},{.52,.66,1.2}};      // lamps: they burn when their place is dark, those under the garden's ribs also by day
        p.colour={.55,.55,.55};p.rough=.4;p.metal=0;if(b.mood==Building&&(b.seed&1u)){p.glow=P3{.62,.80,1.}*(Wheel::arc(int(b.seed%100003u),Wheel::now())*600);return p;}
        p.glow=(b.mood==Market?cloth_[int(z*4.999)]:tone[b.mood])*(44*(b.mood==Garden?.35+.65*dark:dark)*(b.mood==Old?.4:1.));return p;}
    switch(b.mood){
        case Old:p.colour=blend(times_(p.colour,{.62,.52,.44}),{.21,.11,.06},.10+.28*q);p.glow=times_(p.glow,P3{1.,.62,.36}*(z<.12?.8:.03));p.rough=.8;break;
        case Building:p.colour=q<.30?blend(p.colour,{.40,.17,.08},.45):blend(p.colour,{.40,.41,.42},.30);p.glow=times_(p.glow,P3{1.,1.05,1.15}*(z<.2?1.4:.08));break;
        case Market:{static const P3 cloth[5]={{.55,.12,.07},{.60,.40,.08},{.08,.30,.30},{.50,.46,.38},{.35,.10,.22}},lamp_[4]={{1.,.55,.25},{1.,.80,.45},{.55,1.,.85},{1.,.42,.40}};if(b.style==Tower)p.colour=blend(p.colour,cloth[int(q*4.999)],.65);p.glow=times_(p.glow,lamp_[int(z*3.999)]*2.);break;}
        case Garden:if(h.cap&&h.n.y>0&&b.style==House&&b.r0>4e3){const double w=h.foot/std::max(.12,std::abs(h.n.dot(d))),u=h.arc,v=h.along;const auto at=[&](double size,unsigned salt){return chance(b.seed+salt,unsigned(int(std::floor(u/size))),unsigned(int(std::floor(v/size))));};static const P3 bed[6]={{.09,.17,.05},{.15,.22,.06},{.06,.12,.05},{.30,.27,.07},{.24,.10,.16},{.05,.10,.12}};const P3 mean=(bed[0]+bed[1]+bed[2]+bed[3]+bed[4]+bed[5])*(1/6.);
                p.colour=blend(blend(mean,bed[int(at(150,1)*5.999)],.75*near(w/150*1.3,1.)),bed[int(at(24,2)*2.999)],.35*near(w/24*1.3,1.));const double path=std::max(stripe(u,150,.035,w),stripe(v,150,.035,w));p.colour=blend(p.colour,{.36,.32,.25},path);p.rough=.9;p.glow=p.colour*(1.5*(.25+.75*dark));}      // the lamps under the ribs light the beds by day too: no sky comes in between the suns' hours
            else{p.colour=blend(p.colour,{.42,.45,.38},.3);p.glow=times_(p.glow,{.95,1.05,.80});}break;
        case Star:case Cold:p.colour=blend(p.colour,{.50,.54,.58},.35);p.glow=times_(p.glow,{.62,.88,1.25});break;
        case Yard:p.colour=blend(p.colour,{.38,.30,.20},.35);p.glow=times_(p.glow,{1.15,.66,.26});break;
        default:break;}
    return p;}
// The wheel's plain bodies: a stored picture where tiles or land stand, else the body's own material.
static double lampOn(unsigned key,double dark){return std::clamp((dark-.13-.5*civ::skin::rnd(int(key%100003),7,517))/.08,0.,1.);}
static Paint plain(const Hit& h,const civ::Found& f,P3 d,double dark){
    const Wheel& w=great();Paint p{{.5,.5,.5},.6,0,{0,0,0}};const double px=h.foot/std::max(.2,std::abs(h.n.dot(d)));p.lean=h.n;const P at{h.at.x,h.at.y-wheelOf().mid,h.at.z};p.own=w.tubes(at);
    if(f.mat==civ::Dark||f.mat==Wheel::Grass){
        // Seen at a slant a pixel is a long strip: several looks along it with its own small width, not one look at a blurred square.
        std::array<double,4> e{};const double lean_=1/std::max(.03,std::abs(h.n.dot(d)));const int looks=std::clamp(int(std::ceil(lean_)),1,14);const P3 way=(d-h.n*h.n.dot(d));const double size=way.size();const P3 s_=size>1e-6?way*(1/size):P3{0,0,0};const double each=h.foot*std::max(1.,lean_/looks);
        if(h.foot>6){      // from afar a pixel holds parts of several tiles: two looks or more each way, each with its own share of the width, so no border between tiles stands as an edge of whole pixels
            const P3 a_=size>1e-6?s_:(std::abs(h.n.y)<.9?P3{-h.n.z,0,h.n.x}.unit():P3{1,0,0}),c_{h.n.y*a_.z-h.n.z*a_.y,h.n.z*a_.x-h.n.x*a_.z,h.n.x*a_.y-h.n.y*a_.x};const int N=std::max(3,looks);const double wide=1.3*h.foot*lean_,part=std::max(wide/N,h.foot*.5);
            for(int q=0;q<N;++q)for(int m=0;m<3;++m){const double u=((q+.5)/N-.5)*wide,z=((m+.5)/3-.5)*1.3*h.foot;const auto g=w.far(at+P{a_.x,a_.y,a_.z}*u+P{c_.x,c_.y,c_.z}*z,{h.n.x,h.n.y,h.n.z},part);for(size_t c=0;c<4;++c)e[c]+=g[c]/(3*N);}}
        else for(int q=0;q<looks;++q){const double u=((q+.5)/looks-.5)*h.foot*lean_;const auto g=w.far(at+P{s_.x,s_.y,s_.z}*u,{h.n.x,h.n.y,h.n.z},each);for(size_t c=0;c<4;++c)e[c]+=g[c]/looks;}p.colour={e[0],e[1],e[2]};p.rough=f.mat==Wheel::Grass?.9:.6;if(f.mat!=Wheel::Grass)p.glow=P3{1.,.74,.45}*(4*e[3]*(clock_()?.15+.85*dark:.1+.9*dark));else if(clock_()){const double c=std::max(.02,std::abs(h.n.dot(d))),x=w.homeLight(at,h.foot/std::max(.1,c))*std::sqrt(1-c*c)/c/790;p.glow=P3{1.,.66,.36}*(x/(1+x/.15)*dark);}return p;}      // only the houses' windows: what the street lamps throw on the ground is in streetLight() already, times the colour of the ground. It stood here a second time without that colour, and from afar whole blocks shone up to four times too bright.      // on the land: the lamps themselves, seen from above
    if(f.mat==Wheel::Weld){const civ::P at{h.at.x,h.at.y-wheelOf().mid,h.at.z};const int s=w.segmentAt(at.x,at.z);const auto c=w.chart(s);const auto q=at-c.at;const civ::P l{q.dot(c.x),q.dot(c.y),q.dot(c.z)};double near2=1e9;int id=1;for(const auto& o:w.work[size_t(w.kindOf[size_t(s)])])if(o.weld){const auto v=o.at-l;if(v.dot(v)<near2){near2=v.dot(v);id=o.weld;}}p.colour={.3,.3,.3};p.glow=P3{.62,.80,1.}*(Wheel::arc(id+s*100,Wheel::now())*9);return p;}
    if(f.mat==Wheel::Daylight){p.colour={.3,.3,.3};return p;}if(f.mat==civ::Lamp){p.glow=tubesOut()?P3{1.,.78,.52}*(31*lampOn(f.key,dark)):P3{1.,.9,.75}*8;return p;}if(f.mat==Wheel::Lantern){p.colour={.5,.47,.40};p.glow=P3{1.,.58,.26}*(2.0*lampOn(f.key,dark));return p;}
    if(f.mat==Wheel::Lattice){const double q=1-(1-stripe(f.local.z+60,222,.10,px))*(1-stripe(f.local.x+10,98,.20,px));p.colour=blend({.025,.026,.03},{.33,.32,.30},q);p.open=.8;return p;}
    civ::Surface s=w.skin(f,px);if(Wheel::twelve()&&Wheel::living(f.mat))s.colour=w.climate(s.colour,civ::P{h.at.x,h.at.y-wheelOf().mid,h.at.z},px);p.colour={s.colour.x,s.colour.y,s.colour.z};p.rough=s.rough;p.metal=s.metal;return p;
}
// One of the wheel's real parts: its material, the room behind a pane, a lamp, and how open the place is.
static Paint real(const Hit& h,const civ::Found& f,P3 d,double dark){
    const Wheel& w=great();Paint p{{.5,.5,.5},.7,0,{0,0,0}};const double c=std::max(.15,std::abs(h.n.dot(d))),px=std::max(Wheel::finest()?1e-4:2e-3,h.foot/c);p.lean=h.n;
    if(f.mat==Wheel::Weld){const civ::P at{h.at.x,h.at.y-wheelOf().mid,h.at.z};const int s=w.segmentAt(at.x,at.z);const auto c=w.chart(s);const auto q=at-c.at;const civ::P l{q.dot(c.x),q.dot(c.y),q.dot(c.z)};double near2=1e9;int id=1;for(const auto& o:w.work[size_t(w.kindOf[size_t(s)])])if(o.weld){const auto v=o.at-l;if(v.dot(v)<near2){near2=v.dot(v);id=o.weld;}}p.colour={.3,.3,.3};p.glow=P3{.62,.80,1.}*(Wheel::arc(id+s*100,Wheel::now())*900);return p;}
    if(f.mat==civ::Lamp){p.colour={.6,.6,.6};p.glow=P3{1.,.78,.52}*(31*lampOn(f.key,dark));return p;}if(f.mat==Wheel::Lantern){p.colour={.5,.47,.40};p.rough=.3;p.glow=P3{1.,.58,.26}*(2.0*lampOn(f.key,dark));return p;}
    if(f.mat==Wheel::Daylight){const double under=std::clamp(.5+4*d.dot(P3{-h.at.x,0,-h.at.z}.unit()),0.,1.);p.colour=blend({.22,.22,.23},{.7,.7,.7},under);(void)under;return p;}      // the tubes give no light any more: the day comes from the hub
    p.own=w.tubes({h.at.x,h.at.y-wheelOf().mid,h.at.z});
    if(f.mat==civ::Pane||(Wheel::nights()&&Wheel::glassy(f.mat))){const auto r=rooms().look(f,std::max(2e-3,px),19.5);if(r.glass){p.colour={.02,.02,.022};p.rough=.05;p.glow=P3{r.glow.x,r.glow.y,r.glow.z}*(pi/250*.85*(clock_()?.15+.85*dark:1)*w.awake({h.at.x,h.at.y-wheelOf().mid,h.at.z},px));const double day=.05*(1-dark);p.glow=p.glow+P3{r.day.x,r.day.y,r.day.z}*day;return p;}}
    civ::Surface s=w.skin(f,px);if(Wheel::twelve()&&Wheel::living(f.mat))s.colour=w.climate(s.colour,civ::P{h.at.x,h.at.y-wheelOf().mid,h.at.z},px);p.colour={s.colour.x,s.colour.y,s.colour.z};p.rough=s.rough;p.metal=s.metal;const P n=f.ax[0]*s.normal.x+f.ax[1]*s.normal.y+f.ax[2]*s.normal.z;P3 q{n.x,n.y,n.z};if(q.size()>.5){q=q.unit();if(q.dot(d)<0)p.lean=q;}
    // Openness: nine looks up to 60 m.
    const P3 u=std::abs(h.n.y)<.9?P3{h.n.z,0,-h.n.x}.unit():P3{1,0,0},t{h.n.y*u.z-h.n.z*u.y,h.n.z*u.x-h.n.x*u.z,h.n.x*u.y-h.n.y*u.x};const P o{h.at.x+h.n.x*.03,h.at.y-wheelOf().mid+h.n.y*.03,h.at.z+h.n.z*.03};double open=0,all=0;civ::Forest::Nearby near_;w.around(o,{h.n.x,h.n.y,h.n.z},60,near_);
    for(int k=0;k<9;++k){const double a=k*2.39996,z=std::sqrt((k+.5)/9),l=std::sqrt(1-z*z);const P3 e=u*(l*std::cos(a))+t*(l*std::sin(a))+h.n*z;civ::Found g;g.t=60;const bool shut=w.look(near_,o,{e.x,e.y,e.z},.02,g);open+=shut?.18+.5*g.t/60:1;all+=1;}p.open=open/all;return p;
}
// A place on a block: the same materials, rooms and lamps as in the ring's towns, lit by the lamps of its own block and by the posts across the street.
static Paint block(const Hit& h,P3 eye,P3 d,double dark,const DeckKept* kept,int looks_=7,int first_=0,int all_=7){
    const Wheel& w=great();const bool hung=h.b->style==Worked;Paint p{{.3,.3,.3},.8,0,{0,0,0}};p.lean=h.n;p.open=.9;if(hung)worksFoot=h.foot;civ::Found f;DeckSeen seen;if(kept){f=kept->f;seen=kept->seen;}else if(const double a_=std::max(0.,h.t*(1-1e-7)-.03),e_=h.t*(1+1e-7)+.03;hung?!workHit(*h.b,eye,d,a_,e_,f,seen):!blockHit(deckPlans()[size_t(h.b->plan-1)],eye,d,a_,e_,f,seen))return p;
    const double c=std::max(.15,std::abs(h.n.dot(d))),px=std::max(2e-3,h.foot/c);
    if(f.mat==civ::Lamp){p.colour={.6,.6,.6};p.glow=P3{1.,.78,.52}*((hung?f.what&&f.what->h.x>.4?11*.11:11.:31.)*lampOn(f.key,dark));return p;}if(f.mat==Wheel::Lantern){p.colour={.5,.47,.40};p.rough=.3;p.glow=P3{1.,.58,.26}*(2.0*lampOn(f.key,dark));return p;}
    if(Wheel::glassy(f.mat)){const auto r=rooms().look(f,px,19.5);if(r.glass){p.colour={.02,.02,.022};p.rough=.05;p.glow=P3{r.glow.x,r.glow.y,r.glow.z}*(pi/250*.85*(.15+.85*dark))+P3{r.day.x,r.day.y,r.day.z}*(.05*(1-dark));return p;}}
    civ::Surface s=w.skin(f,px);if(hung)workAge(s,f.mat,seen.local,unsigned(seen.j),px);p.colour={s.colour.x,s.colour.y,s.colour.z};p.rough=s.rough;p.metal=s.metal;const P n=f.ax[0]*s.normal.x+f.ax[1]*s.normal.y+f.ax[2]*s.normal.z;P3 q{n.x,n.y,n.z};if(q.size()>.5){q=q.unit();if(q.dot(d)<0)p.lean=q;}
    P ln=seen.ln;{const P3 fn=P3{f.n.x,f.n.y,f.n.z}.unit();if(fn.dot(h.n)<0)ln=ln*-1.;}const P o=seen.local+ln*.03;const P u=std::abs(ln.y)<.9?P{ln.z,0,-ln.x}.unit():P{1,0,0},t{ln.y*u.z-ln.z*u.y,ln.z*u.x-ln.x*u.z,ln.x*u.y-ln.y*u.x};double open=0;
    double lampKept_=-1;if(hung&&h.foot>.5){double o_=0,l_=0;if(keptCorner(w,seen,f,ln,o_,l_)){looks_=0;open=o_;lampKept_=l_;}}
    for(int k=first_;k<first_+looks_;++k){const double a=k*2.39996,z=std::sqrt((k+.5)/all_),l=std::sqrt(1-z*z);const P e=u*(l*std::cos(a))+t*(l*std::sin(a))+ln*z;civ::Found g;g.t=hung&&e.z<0?std::min(40.,std::max(.03,-o.z/e.z)):40;const bool wall_=g.t<40;open+=w.kit.lib.f.trace(seen.piece->part,o,e,.02,g)||wall_?.18+.5*g.t/40:1;}p.open=looks_?open/looks_:open;
    if(dark>.01){double e=lampKept_>=0?lampKept_:Wheel::deckLight(*seen.piece,o,ln);if(seen.beside)e+=w.deckBeside(o,ln,seen.beside);p.glow=times_(p.colour,P3{1.,.74,.46})*(e*dark);}
    return p;
}
static Paint docked(const RingHall::Near& r){Paint p{{r.s.colour.x,r.s.colour.y,r.s.colour.z},r.s.rough,r.s.metal,{r.glow.x,r.glow.y,r.glow.z}};return p;}
// Does the first sun reach the ring's mirror? Only the planet stands in the way (its shadow, with a soft edge); then it is night in the ring.
static double hubLight(const View&,P3 to){const double r=std::sqrt(to.x*to.x+to.z*to.z),R=10007790.,H=R+8837000.;return to.y>0?1:std::clamp((H*r-R)/8e4*.5+.5,0.,1.);}
// THE RING'S OWN DAY. Out here the suns hardly ever set, so people make their night: the ring keeps the time of the city at the trunk's foot. When the first sun goes down there, the mirror's facets turn away
// and the blinds under the roof close. PERI_CIV_CABLE_NIGHT=0: always day, as before.
static double ringDay(P3 to){if(!clock_())return 1;const double t=std::clamp((to.y+.12)/.36,0.,1.);return .015+.985*t*t*(3-2*t);}
static double eveningOf(P3 to){if(!clock_())return 0;const double t=std::clamp((.26-to.y)/.34,0.,1.);return t*t*(3-2*t);}
static P3 gold(double e){return blend({1,1,1},{1.12,.60,.27},e);}      // the blinds are amber glass, drawn across from one side      // at night the turned mirror still scatters 1.5 %: the ring's moonlight, with shadows
static double mirrorPart(){return clock_()?.85:.238;}      // of the sun on the land; .85 needs a mirror of 30 km radius instead of 16
// MANY SMALL REAL PARTS (rim, building site, tanks, ships on the outer wall): one look per pixel meets one of them or none, and the wall flickers in flight. Such a pixel gets four looks, each half a pixel wide, turned against the pixel's grid.
// PERI_CIV_CABLE_LOOKS: 0 off, 1 only where the parts are small and many, 2 the whole outside of the ring (for comparing).
static int looks(){static const int n=[]{const char* e=std::getenv("PERI_CIV_CABLE_LOOKS");return e&&*e>='0'&&*e<='2'?*e-'0':0;}();return n;}
inline static thread_local double busyFoot=0;
static bool busy(const Layers& q,const View& v,P3 d,double pixel){busyFoot=0;
    for(int k=0;k<q.n;++k){const Hit& h=q.h[k];if(h.alpha<.05||h.rib)continue;
        // The houses on a deck: from a pixel of 25 cm on, rails, stairs and window frames are finer than one look; from 8 m on the stored picture stands there.
        if(h.b&&h.b->style==Worked)continue;if(h.b&&h.b->style==Blocks){busyFoot=h.t*pixel;return h.t*pixel>.25;}
        if(!looks())return false;if(h.b&&h.b!=&farTag)continue;const double foot=h.t*pixel;if(foot<1.||foot>70)return false;
        const auto& w=great().rec;const P3 p=v.eye+d*h.t;const double y=p.y-wheelOf().mid,r=std::hypot(p.x,p.z),Z=w.wide/2;if(r<w.R+5&&std::abs(y)<Z+5)return false;      // the land and what stands on it
        if(looks()==2)return true;
        const int sort=great().kindOf[size_t(great().segmentAt(p.x,p.z))];if(sort==Wheel::Bare||sort==Wheel::Plated||sort==Wheel::Ribs||sort==Wheel::Keel||sort==Wheel::KeelEnd)return true;      // the building site
        const int m=h.b?q.proxy.mat:q.ring.mat;return !h.b||m==Wheel::Lattice||std::abs(y)>Z-120||r>w.R+130;}
    return false;}
static void shadeOnce(const View& v,const Rays& r,int lanes,const Light& l,float rgb[3][most],float alpha[most],float depth[most],unsigned* again){
    unsigned saved=0;
    const auto* previous=traversal::Saved::consume(v,r,lanes,saved);
    unsigned entire=0;auto* whole=traversal::Whole::consume(v,r,lanes,entire);
    static const Record rec;const P3 to[2]={P3{l.to[0][0],l.to[0][1],l.to[0][2]}.unit(),P3{l.to[1][0],l.to[1][1],l.to[1][2]}.unit()};
    // Kept while the suns stand exactly still (one picture): 1.6 ms. No tolerance, or two workers would differ by what they drew before.
    const double evening_=v.town?eveningOf(to[0]):0;Wheel::evening()=evening_;const P3 tint_=gold(evening_);
    // Several moments are kept, not one: players' clocks differ a little, and with one slot their strips threw out each other's result while all threads waited.
    using Returned=std::vector<std::array<float,3>>;static thread_local std::array<double,6> mine{};static thread_local std::shared_ptr<const Returned> light;std::shared_ptr<const Returned> returned;
    if(v.town){const std::array<double,6> now{to[0].x,to[0].y,to[0].z,to[1].x,to[1].y,to[1].z};if(!light||mine!=now){static Keep<std::array<double,6>,Returned> kept;light=kept.get(now,[&]{const SameForAll fixed_;static const bool tell=std::getenv("PERI_CIV_CABLE_TELL");if(tell)std::fprintf(stderr,"PERI_CIV_CABLE light: time %.1f first sun %.4f %.4f %.4f suns up %.4f %.4f hub %.4f beams %.4f %.4f sky %.4f eye %.0f\n",v.time,to[0].x,to[0].y,to[0].z,to[0].y,to[1].y,hubLight(v,to[0]),l.beam[0][1][0],l.beam[1][1][0],l.up[1][0],v.eye.y);return std::make_shared<const Returned>(great().comesBack({to[0].x,to[0].y,to[0].z},{to[1].x,to[1].y,to[1].z}));});mine=now;}returned=light;}
    double see[2]={-1,-1};const auto times=[](P3 a,P3 b){return P3{a.x*b.x,a.y*b.y,a.z*b.z};};
    for(int i=0;i<lanes;++i){
        if(!(l.up[0][i]+l.down[0][i]+l.rim[0][i]+l.up[1][i]+l.down[1][i]+l.rim[1][i]+l.up[2][i]+l.down[2][i]+l.rim[2][i]>0))continue;
        const P3 d=P3{r.d[0][i],r.d[1][i],r.d[2][i]}.unit();const double far=double(r.far[i]);
        const auto at=[&](const float (&f)[3][most]){return P3{f[0][i],f[1][i],f[2][i]};};const P3 beam[2]={at(l.beam[0]),at(l.beam[1])},top=at(l.up),rim=at(l.rim),low=at(l.down);
        // THE PLANET BELOW LIGHTS WHAT STANDS HIGH OVER IT. The field of the lower air knows only the light of the air; from 20 km the lit planet itself fills nearly half the view. PERI_CIV_CABLE_PLANET=1.
        const auto planet=[&](double y)->std::array<P3,2>{static const bool set=[]{const char* e=std::getenv("PERI_CIV_CABLE_PLANET");return e&&*e=='1';}();const double k=std::clamp((y-2e4)/3e4,0.,1.);if(!set||k<=0)return {rim,low};
            const auto most_=[](P3 a,P3 b){return P3{std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};};const BallShare q0=ballShare(y,to[0].y),q1=ballShare(y,to[1].y);const P3 own{.24*k,.29*k,.36*k};return {most_(rim,times(own,beam[0]*q0.all+beam[1]*q1.all)),most_(low,times(own,beam[0]*q0.down+beam[1]*q1.down))};};
        std::array<P3,2> under{rim,low};P3 lean[2]={{0,0,0},{0,0,0}};      // how much more light a wall gets from the planet that looks along x or z
        const auto leaning=[&](double y){lean[0]=lean[1]=P3{0,0,0};static const bool set=[]{const char* e=std::getenv("PERI_CIV_CABLE_PLANET");return e&&*e=='1';}();const double k=std::clamp((y-2e4)/3e4,0.,1.);if(!set||k<=0)return;for(int s=0;s<2;++s){const double l=std::hypot(to[s].x,to[s].z);if(l<1e-6)continue;const P3 e=times(P3{.24*k,.29*k,.36*k},beam[s])*(ballShare(y,to[s].y).way/l);lean[0]=lean[0]+e*to[s].x;lean[1]=lean[1]+e*to[s].z;}};
        const auto dome=[&](P3 n){const P3 q=n.y>0?blend(under[0],top,n.y):blend(under[0],under[1],-n.y);const P3 e=q+lean[0]*n.x+lean[1]*n.z;return P3{std::max(0.,e.x),std::max(0.,e.y),std::max(0.,e.z)};};
        const double bright=beam[0].y*std::max(0.,to[0].y+.15)+beam[1].y*std::max(0.,to[1].y+.15)+top.y,dark=1/(1+std::pow(bright/.10,2.));
        const P3 V3sun[2]={beam[0],beam[1]};double left=1;P3 sum{0,0,0};
        // Inside the ring it is as dark as the mirror at the hub leaves it, however bright the suns stand on the outer wall. Same threshold as outside. PERI_CIV_CABLE_NIGHT=0: by the light outside, as before.
        const bool own_=clock_();const double day_=ringDay(to[0]),blind=day_;
        const double within=mirrorPart()*beam[0].y*(v.town?hubLight(v,to[0])*day_:0),duskIn=own_&&v.town?1/(1+std::pow(within/.32,2.)):dark;      // .32: the first lamps burn while the evening is still golden
        // Above the air there is no common evening: on a deck, a shaft or a gallery the lamps burn where the suns don't stand on that side, by the same threshold as on the ring's wall. Low down the hour at the foot counts; from 30 km, where the sky turns black, the side takes over, and at 60 km it alone. A deck in the shadow of the trunk is as dark as one that the suns don't reach. PERI_CIV_CABLE_SIDES=1.
        const auto sideDark=[&](P3 p,bool hollow=false,const P3* level=nullptr){static const bool set=[]{const char* e=std::getenv("PERI_CIV_CABLE_SIDES");return e&&*e=='1';}();if(!set)return dark;const double k=std::clamp((p.y-3e4)/3e4,0.,1.),up_=k*k*(3-2*k);if(up_<=0)return dark;
            const double r=std::max(1e-6,std::hypot(p.x,p.z));const double way_=hollow?-1/r:1/r;const P3 n=level?*level:P3{p.x*way_,0,p.z*way_};const auto free_=[&](const P3& u){const double g=u.x*u.x+u.z*u.z;if(!level||g<1e-9)return 1.;const double t=-(p.x*u.x+p.z*u.z)/g;if(t<=0)return 1.;const double R=std::max(1.,radius(Record{},p.y+t*u.y)),q=std::clamp((std::hypot(p.x+t*u.x,p.z+t*u.z)/R-.85)/.3,0.,1.);return q*q*(3-2*q);};
            const bool under_=level&&Wheel::decks_();const auto& over_=Overhead::get();double b=level?top.y*(under_?over_.sky(p.y,r):1):rim.y;for(int s=0;s<2;++s)if(n.dot(to[s])>0)b+=beam[s].y*n.dot(to[s])*free_(to[s])*(under_?over_.sun(p.x,p.y,p.z,to[s].x,to[s].y,to[s].z):1);      // a street lamp goes by the light on the ground, a room by the light at its window
            return dark+(1/(1+std::pow(b/.10,2.))-dark)*up_;};
        const auto darkAt=[&](P3 p){const double r=std::hypot(p.x,p.z);const auto& q=great().rec;const double y=p.y-wheelOf().mid;if(r<q.R+5&&r>q.R-q.wall-1000&&std::abs(y)<=q.wide/2)return duskIn;
            // The outer wall: windows are lit where the suns don't stand on that side of the ring, whatever the hour elsewhere.
            if(Wheel::calm()&&v.town&&r>q.R-q.wall-100&&r<q.R+900&&std::abs(y)<q.wide/2+q.rim+900){const P3 n=std::abs(y)>q.wide/2?P3{0,y>0?1.:-1.,0}:P3{p.x/r,0,p.z/r};double b=top.y;for(int s=0;s<2;++s)b+=beam[s].y*std::max(0.,n.dot(to[s]));return 1/(1+std::pow(b/.10,2.));}
            return sideDark(p);};
        bool before=false;if(v.ride.car&&!v.ride.inside&&v.ride.may(v.ride.to(d))){Car::Near c;before=v.ride.car->nearest(v.ride.eye,v.ride.to(d),2e4,r.pixel[i],c)?hallFirst(v.eye,d,c.t,r.pixel[i]):hallFirst(v.eye,d,30,r.pixel[i]);}
        if(!before&&v.ride.car&&v.ride.may(v.ride.to(d))){
            Car::World w;static const std::array<P,Car::Bins> middles=[]{std::array<P,Car::Bins> q;for(int k=0;k<Car::Bins;++k)q[size_t(k)]=Car::middle(k);return q;}();for(int j=0;j<Car::Up;++j){const P3 e0=dome({0,middles[size_t(j*Car::Around)].y*v.ride.up.y,0}),e1=e0*.35,e2=e0*1.;for(int k=j*Car::Around;k<(j+1)*Car::Around;++k){const P3& e=middles[size_t(k)].z<-.5?e1:e2;w.bin[k]={e.x,e.y,e.z};}}      // STAND-IN: the trunk covers a third of the view, evenly dim
            for(int s=0;s<2;++s){if(see[s]<0){struct Asked {P3 from,to;double open=-1;};static thread_local Asked last[2];const P3 from_=v.ride.at+v.ride.out*30;Asked& q=last[s];const auto same=[](const P3& a,const P3& b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};if(q.open<0||!same(q.from,from_)||!same(q.to,to[s]))q={from_,to[s],tree().open(from_,to[s],20)};see[s]=q.open;}w.to[s]=v.ride.to(to[s]);w.beam[s]={beam[s].x,beam[s].y,beam[s].z};w.see[s]=see[s];}
            double through=1,t=0;Car::Near ahead;const int have_=v.ride.inside?int(carAhead(v,v.ride.to(d),i,r.pixel[i],1e4,ahead)):-1;const P c=v.ride.car->look(v.ride.eye,v.ride.to(d),r.pixel[i],w,through,t,have_,&ahead);sum={c.x,c.y,c.z};left=through;if(t>0)depth[i]=float(t);
        }
        Layers fresh;const bool have=entire>>i&1u;Layers& q=have?whole->lane[i]:fresh;if(have){if(!(left>.002))q.n=0;}else if(saved>>i&1u)previous->fetch(i,q);else if(left>.002)layers(v,d,far,r.pixel[i],q);const bool airy=v.town&&!v.ride.car;if(!q.n&&left>.9999&&!airy&&!specksOn())continue;const double carLeft=left;bool speck_=false;
        if(again&&v.town&&!v.ride.car&&busy(q,v,d,r.pixel[i]))*again|=(busyFoot>.6?1u<<(16+i):0u)|1u<<i;
        for(int k=0;k<q.n;++k){
            Hit& h=q.h[k];const double w=left*h.alpha;if(w<1e-6)continue;
            h.at=v.eye+d*h.t;const double foot_=own_&&v.town&&h.b&&h.b->style==Spoke?[&]{const auto& q_=great().rec;const double r_=std::hypot(h.at.x,h.at.z);return std::abs(h.at.y-wheelOf().mid)<q_.wide/2-150&&r_<q_.R-1?std::clamp((r_-(q_.R-q_.wall-60))/120,0.,1.):0.;}():0;      // a spoke's foot inside the ring gets the ring's own day
            civ::Forest::foot()=std::max(1e-6,h.foot);const bool ringed=!h.b||h.b==&farTag||h.b==&personTag||foot_>0;const auto somebody=[&]{Paint s{{q.person.colour.x,q.person.colour.y,q.person.colour.z},q.person.rough,q.person.metal,{q.person.glow.x,q.person.glow.y,q.person.glow.z}};s.lean=q.personN[1].size()>.5?q.personN[1].unit():h.n;s.open=.8;s.own=great().tubes({h.at.x,h.at.y-wheelOf().mid,h.at.z});return s;};const int many_=h.b&&h.b->style==Worked?int(h.set):0;P3 direct_[2]={{0,0,0},{0,0,0}};h.set=many_?0:h.set;
            // Works finer than the pixel: every sample has its own piece, colour, corner and shadow from the pieces round it; what comes from farther off is the same for all of them.
            const auto manyWorks=[&]{Paint a{{0,0,0},0,0,{0,0,0}};worksFoot=h.foot;P3 n_{0,0,0};double got=0,open_=0,lum_=0;const SubRays sub(d);const double part=many_==8?.35355339:.5,dark_=sideDark(h.at,false,nullptr),end=std::min(far,6/double(r.pixel[i]));
                WorkSamples again_;const WorkSamples* have_=workSamples().find(h.b,h.t,d);if(!have_){Hit z{};if(meet(*h.b,v.eye,d,0,1e30,r.pixel[i],z))have_=workSamples().find(h.b,z.t,d);}if(have_)again_=*have_;have_=&again_;
                struct Same {int first,last,n;};Same same_[8];int kinds_=0;for(int k=0;k<many_;++k){if(!(have_->mask>>k&1u))continue;const auto& f=have_->f[k];const auto& z=have_->seen[k];worksFoot=h.foot;int q=0;for(;q<kinds_;++q){const auto& g=have_->f[same_[q].first];const auto& y=have_->seen[same_[q].first];if(y.piece==z.piece&&y.i==z.i&&y.j==z.j&&g.mat==f.mat&&(g.key==f.key||std::max(g.size,f.size)<h.foot)&&g.n.unit().dot(f.n.unit())>.9995&&(!Wheel::glassy(f.mat)||(g.owner==f.owner&&g.what==f.what)))break;}if(q<kinds_)same_[q].last=k,++same_[q].n;else same_[kinds_++]={k,k,1};}
                for(int q=0;q<kinds_;++q){const int k=same_[q].first,n__=same_[q].n;const P3 e=sub.at(k,many_,r.pixel[i]);DeckKept one;one.f=have_->f[k];one.seen=have_->seen[k];Hit g{};g.t=one.f.t;g.b=h.b;g.foot=std::max(1e-4,r.pixel[i]*part*g.t);g.round=h.round;g.at=v.eye+e*g.t;g.n=P3{one.f.n.x,one.f.n.y,one.f.n.z}.unit();if(g.n.dot(e)>0)g.n=g.n*-1.;
                    const int each=many_==8?1:2;const Paint s=n__>1?block(g,v.eye,e,dark_,&one,std::min(3,n__),0,std::min(3,n__)):block(g,v.eye,e,dark_,&one,each,k*each,many_*each);got+=n__;const double l=(s.colour.x+s.colour.y+s.colour.z+1e-6)*n__;lum_+=l;open_+=l*s.open;a.colour=a.colour+s.colour*n__;a.glow=a.glow+s.glow*n__;a.rough+=s.rough*n__;a.metal+=s.metal*n__;n_=n_+s.lean*n__;
                    const P3 matt=s.colour*(1-s.metal),f0=P3{.04,.04,.04}*(1-s.metal)+s.colour*s.metal;const double nv=std::max(.02,-s.lean.dot(e));for(int u=0;u<2;++u){const double c=s.lean.dot(to[u]);if(c<=0||g.n.dot(to[u])<=0||beam[u].x+beam[u].y+beam[u].z<1e-6)continue;double free_=0;const int asks=n__>2?2:1;for(int w=0;w<asks;++w){const int k2=w?same_[q].last:k;const P3 at2=k2==k?g.at:v.eye+sub.at(k2,many_,r.pixel[i])*have_->f[k2].t;civ::Found z;DeckSeen z_;if(!workHit(*h.b,at2+g.n*(.03+2e-9*g.t),to[u],.02,400,z,z_,nullptr,true))free_+=1./asks;}if(free_<=0)continue;
                        const P3 m=(to[u]-e).unit();const double nh=std::max(0.,s.lean.dot(m)),a2=std::pow(std::max(.05,s.rough),4.),q_=nh*nh*(a2-1)+1,kk=(s.rough+1)*(s.rough+1)/8,lobe=std::min(30.,a2/(q_*q_)*.25/((nv*(1-kk)+kk)*(c*(1-kk)+kk)));direct_[u]=direct_[u]+(matt+f0*lobe)*(c*free_*n__);}}
                if(got<1){a=Paint{{.3,.3,.3},.8,0,{0,0,0}};a.lean=h.n;a.open=.9;return a;}const double w_=1/got;a.colour=a.colour*w_;a.glow=a.glow*w_;a.rough*=w_;a.metal*=w_;a.open=open_/lum_;a.lean=n_.size()>1e-6?n_.unit():h.n;for(P3& q_:direct_)q_=q_*w_;return a;};
            Paint p=many_?manyWorks():h.b==&stopTag?docked(q.stop):h.b==&glassTag?[&]{Paint g{{0,0,0},.05,0,{0,0,0}};const Docked& k=hallAt(v.eye+d*h.t);const P m=k.hall.mirrored(k.to(v.eye+d*h.t+h.n*.01-k.at),k.to(d-h.n*(2*h.n.dot(d))),r.pixel[i]);g.glow={m.x,m.y,m.z};return g;}():h.b==&personTag?somebody():!h.b?real(h,q.ring,d,darkAt(h.at)):h.b==&farTag?plain(h,h.rib?[]()->const civ::Found&{static const civ::Found f=[]{civ::Found g{};g.mat=Wheel::Skin1;return g;}();return f;}():q.proxy,d,darkAt(h.at)):h.b->style==Blocks||h.b->style==Worked?[&]{const P3 up_{0,1,0};return block(h,v.eye,d,sideDark(h.at,false,h.b->style==Worked?nullptr:&up_),entire>>i&1u||!(saved>>i&1u)?q.decks.find(h.b,h.t):nullptr);}():paint(h,d,h.b->style==Wheeled||h.b->style==Spoke?darkAt(h.at):sideDark(h.at,h.bore,h.cap?&h.n:nullptr),v.town);if(h.mesh)p.colour=times(p.colour,{.605,.47,.34});if(foot_>0){p.own=foot_*great().tubes({h.at.x,h.at.y-wheelOf().mid,h.at.z});p.lean=h.n;p.open=.85;}const P3 smooth=h.n;const bool block_=h.b&&(h.b->style==Blocks||h.b->style==Worked);if(ringed||block_)h.n=p.lean;const P3 on=v.eye+d*h.t,from=on+smooth*(.02+h.foot*.5+1e-9*h.t);
            if(p.bend!=0&&!h.cap){const P3 side=P3{-smooth.z,0,smooth.x}.unit();h.n=(smooth*std::sqrt(std::max(0.,1-p.bend*p.bend))+side*p.bend).unit();if(h.n.dot(d)>-.02)h.n=(h.n-d*(h.n.dot(d)+.02)).unit();}
            // STAND-IN for light held back inside the bundle; the real openness comes with stored light.
            const double inside=len_(on.x,on.z)/radius(rec,on.y),open=p.held*(p.far?1.:ringed||block_?p.open:h.b==&stopTag?(hallAt(on).hall.indoors(hallAt(on).to(on+smooth*.05-hallAt(on).at))?.25:.85):h.b->style<=Track?.35+.65*std::clamp((inside-.35)/.65,0.,1.):.85*(h.dock>0?std::clamp(1/(1+std::pow(h.set/(25.+std::max(0.f,h.roof)*.9),1.6)),.05,1.):1/(1+h.set/28.))*(h.recess>0?double(h.sky):1.));
            const P3 matt=p.colour*(1-p.metal),f0=P3{.04,.04,.04}*(1-p.metal)+p.colour*p.metal;const double nv=std::max(.02,-h.n.dot(d)),f5=std::pow(1-nv,5.);
            if(h.b==&glassTag){sum=sum+p.glow*w;left-=w;continue;}      // glass: only what it mirrors
            if(h.b==&stopTag){const P3 fine=hallAt(on).from(q.stop.s.normal).unit();if(fine.dot(h.n)>.2&&fine.dot(d)<-.02)h.n=fine;}
            under=planet(on.y);leaning(on.y);
            // ON A DECK the plate underfoot hides the planet and the plate above hides the sky. What is left by day: the underside above, lit by the planet past the rim, the suns' light thrown back by the paving, and the planet itself for who stands at the edge.
            const bool town_=Wheel::decks_()&&!(p.own>0)&&(block_||p.far||(h.b&&!ringed&&h.b!=&stopTag&&on.y>1.2e4));const double whole_=!town_?0.:block_||p.far?1.:std::clamp((on.y-1.2e4)/1.2e4,0.,1.);P3 e{0,0,0};      // the trunk, its houses and the undersides go by the same rule from 24 km up; from 12 km on it comes in slowly
            if(town_){const double r_=std::hypot(on.x,on.z);const auto& over_=Overhead::get();const bool looks_down=h.cap&&h.n.y<-.5;const auto q_=over_.place(on.y,r_,looks_down?-40:5,block_||p.far?0.:radius(rec,on.y));const P3 out_{on.x/std::max(1.,r_),0,on.z/std::max(1.,r_)};
                // The field of the lower air is made for heights of a few km and still shines at 60 km, where the sky is black. Light of the sky falls with the air overhead, by e every 8.5 km from 12 km up; from 60 to 140 km the renderer passes to the light out in space, which stays.
                const double out__=std::clamp((on.y-6e4)/8e4,0.,1.),space_=out__*out__*(3-2*out__),air_=space_+(1-space_)*std::exp(-std::max(0.,on.y-1.2e4)/8500);
                const P3 roof_=times(under[1],{.36,.34,.31})*(q_.over*q_.hid),above_=top*(air_*q_.sky)+roof_;P3 paving=above_*.25;      // the underside's own colour; .25: what paving throws back
                for(int s=0;s<2;++s)if(to[s].y>.01){const double g=to[s].x*to[s].x+to[s].z*to[s].z,t=-(on.x*to[s].x+on.z*to[s].z)/std::max(1e-9,g);double free_=over_.sun(on.x,on.y,on.z,to[s].x,to[s].y,to[s].z);if(t>0){const double q=std::clamp((std::hypot(on.x+t*to[s].x,on.z+t*to[s].z)/std::max(1.,radius(rec,on.y+t*to[s].y))-.85)/.3,0.,1.);free_*=q*q*(3-2*q);}paving=paving+beam[s]*(to[s].y*free_*.5*.25);}      // half of the paving lies in the shade of houses
                paving=blend(paving,under[1],q_.below);      // what a face sees that looks down: the plate below, past its rim the planet
                const P3 side_=blend(rim*(air_*q_.sky),under[0],q_.side)+above_*.5+paving*(.5*(1-q_.below));
                const auto amb=[&](P3 n){const P3 lean_=roof_*(.5*(n.x*out_.x+n.z*out_.z));const P3 q=n.y>0?blend(side_,above_,n.y):blend(side_,paving,-n.y);return P3{std::max(0.,q.x+lean_.x),std::max(0.,q.y+lean_.y),std::max(0.,q.z+lean_.z)};};      // the plate above is brighter towards its rim
                const P3 m_=d-h.n*(2*h.n.dot(d));e=times(matt,amb(h.n)*open+paving*(block_?.5*(1-open):0.))+times(f0+(P3{1,1,1}-f0)*(f5*(1-p.rough)),amb(m_)*(open*(1-.5*p.rough)));
                if(p.far)e=e+times(p.wall,side_-amb(h.n))+times(p.deep,paving*.5);}      // walls look at the horizon, not up; corners get what the paving throws back, as with the real houses
            static const bool shell__=[]{const char* q=std::getenv("PERI_CIV_CABLE_SHELL");return q&&*q=='1';}();const double shell_=shell__&&ringed&&p.own>0?1-.88*p.own:1.;      // closed land: the planet stands behind the side walls, only the glass roof lets a little of sky and planet in
            if(whole_<1){const P3 was_=e*whole_;e=(block_&&!(p.own>0)?times(matt,under[0]*(.35*(1-open))):P3{0,0,0})+times(matt,dome(h.n)*((h.b&&h.b->work?open/(1-.36*(1-std::clamp(open,0.,1.))):open)*shell_))+times(f0+(P3{1,1,1}-f0)*(f5*(1-p.rough)),dome(d-h.n*(2*h.n.dot(d)))*(shell_*open*(1-.5*p.rough)));
                if(p.far)e=e+times(p.wall,under[0]-dome(h.n))+times(p.deep,under[0]*.35);e=was_+e*(1-whole_);}
            // DAY IN THE RING: the first sun, caught by a mirror disc of 16 km radius round the trunk and thrown outwards by a cone, so it falls from the axis on every part of the land alike. On the suns' own scale, no lamp factor:
            // disc / land = 804 / 2,545 km2, two mirrors .9, glass .93 -> .238 of the sun. Shadows by one ray to under the roof; the roof's ribs are finer than the blur there. Thrown back by the ground close by .18 (ASSUMED); what land and side walls farther off send comes from back(), third source.
            if(p.own>0){const P3 up_=P3{-on.x,0,-on.z}.unit();      // the cone's facets are turned: the beam comes in slanting, like a sun 62 degrees high. The land gets the same light per square metre, so the beam itself is stronger by 1/cos.
                // A fifth is scattered by the roof's frosted glass (ASSUMED), as in a greenhouse.
                const P beam_=Wheel::hubBeam({on.x,0,on.z});const P3 in{beam_.x,beam_.y,beam_.z},sun=times(V3sun[0],tint_)*(mirrorPart()*p.own*hubLight(v,to[0])*day_);const double c=h.n.dot(in),n_=h.n.dot(up_);double lit=0;
                if(c>0&&sun.y>1e-7){const P o{from.x,from.y-wheelOf().mid,from.z},w_{in.x,in.y,in.z};lit=(h.b==&farTag?great().shut(1,true,{o.x+smooth.x*3,o.y+smooth.y*3,o.z+smooth.z*3},w_,.03,3100):great().shut(0,false,o,w_,.03,3100))?0:1;}
                e=e+times(matt,sun)*(.8*std::max(0.,c)/in.dot(up_)*lit+open*(.20*(.5+.5*n_)+(foot_>0?0.:.18)*(.5-.5*n_)));}
            if(ringed){const P at_{on.x,on.y-wheelOf().mid,on.z},n_{h.n.x,h.n.y,h.n.z};const auto b=great().back(at_,n_,*returned);e=e+times(foot_>0?times(matt,{1.04,1.06,.74}):matt,times(V3sun[0],tint_)*(b[0]*blind)+times(V3sun[0],tint_)*(b[2]*(mirrorPart()/.238)*hubLight(v,to[0])*day_)+times(V3sun[1],tint_)*(b[1]*blind))*open;const double s=great().streetLight(at_)*(foot_>0?std::exp(-std::max(0.,great().rec.R-len_(on.x,on.z))/25):1.);const double each=h.b==&farTag||!own_?0:std::clamp((6-h.foot)/4,0.,1.),flat_=std::max(0.,h.n.dot(P3{-on.x,0,-on.z}.unit()));if(s>0&&each<1)e=e+times(matt,P3{1.,.74,.46})*(s*(1-each)*darkAt(on)*(own_?.25+.75*flat_:flat_));if(!h.b||h.b==&personTag){const double dk=darkAt(on);if(dk>.01)e=e+times(matt,P3{1.,.74,.46}*(great().lampLight(at_,n_,each)*dk));}if(own_&&p.own>0)e=e+times(matt,P3{1.,.84,.64}*(.012*duskIn*open));      // what the lit walls and towns of the ring throw back (ASSUMED: 3 lux)
            {const P g=great().workLight(at_,n_,darkAt(on));e=e+times(matt,P3{g.x,g.y,g.z});}if(own_&&!(p.own>0)){const double dk=darkAt(on);if(dk>.01){const double g=great().hullLight(at_,n_,h.foot);if(g>1e-5)e=e+times(matt,P3{1.,.78,.52}*(g*dk));}}}
            if(h.b==&stopTag){const Docked& k=hallAt(on);const P g=k.hall.lamps(k.to(on+smooth*.02-k.at),k.to(h.n),h.foot);e=e+times(matt,P3{g.x,g.y,g.z});}
            if(h.b&&h.b->work&&v.town&&!h.cap&&on.y>16e3)for(int s=0;s<2;++s){const double flat=len_(to[s].x,to[s].z);if(flat<.02||beam[s].x+beam[s].y+beam[s].z<1e-6)continue;const double wide_=len_(h.n.x,h.n.z);if(wide_<.05)continue;e=e+times(times(matt,P3{.40,.38,.35}),beam[s])*(between(workPlans()[size_t(h.b->work-1)].strand,on.y,h.n,to[s])*flat*wide_*open*Overhead::get().sun(on.x,on.y,on.z,to[s].x,to[s].y,to[s].z));}      // what the sunlit strands beside it throw back
            if(h.b&&h.b->work&&v.town&&!h.cap&&on.y>16e3){const double night_=sideDark(h.at,false,nullptr);if(night_>.01)e=e+times(matt,lampsBeside(workPlans()[size_t(h.b->work-1)].strand,on.y,h.n))*(night_*open);}
            if(h.b&&!h.b->work&&v.town&&!ringed&&!block_&&!p.far&&!h.deck&&on.y>1.2e4){const double night_=sideDark(h.at,false,nullptr);if(night_>.01)e=e+times(matt,deckGlow(on,h.n))*(night_*open);}
            for(int s=0;s<2;++s){
                double c=h.n.dot(to[s]);
                if(many_){if(direct_[s].x+direct_[s].y+direct_[s].z<1e-9)continue;c=1;}
                const bool own__=h.b&&h.b->work&&v.town&&!h.cap&&(many_||(h.b->hungAt>=0&&deckWide==1&&h.foot>.25&&h.foot<6));struct Skip {~Skip(){worksSkip=-1;}} skip_;if(own__)worksSkip=h.b->work;
                if(p.flute>0&&!h.cap){      // the sun on round cables: light first, then the mean. Flanks turned to the sun shine even where the bundle as a whole turns away.
                    const P3 side=P3{-smooth.z,0,smooth.x}.unit();const double A=smooth.dot(to[s]),B=side.dot(to[s]);double got=0,all_=0;for(int j=0;j<9;++j){const double u=p.fluteAt+p.flute*(j+.5)/9,g=2*(u-std::floor(u))-1,b_=std::clamp(p.fluteLean*g,-.98,.98),k_=.35+.65*std::sqrt(std::max(0.,1-g*g));all_+=k_;got+=k_*std::max(0.,A*std::sqrt(1-b_*b_)+B*b_);}c=got/all_;}
                if(h.b==&threadTag){const double flat=len_(to[s].x,to[s].z),f=std::acos(std::clamp(c/std::max(1e-6,flat),-1.,1.));c=flat*((pi-f)*std::cos(f)+std::sin(f))/4;}if(h.mesh)c=1;if(c<=0||beam[s].x+beam[s].y+beam[s].z<1e-6)continue;
                double lit=h.b==&threadTag?1:w>.004?tree().open(h.b==&personTag?from:ringed?from+smooth*24:from,to[s],h.foot,!(afar_()&&v.town)):.6;if(h.b&&h.b->work&&h.b->style!=Worked&&!h.cap&&v.town)lit*=worksShade(h,to[s]);
                if(own__&&!many_&&lit>0){const double share_=worksShare(h.foot);if(share_>1e-3){worksFoot=h.foot;const Body& hung_=tree().hung[size_t(h.b->hungAt)];NearCells cells_;if(worksNear(hung_,v.eye+d*h.t+smooth*.05,to[s],400,h.foot,&cells_)){const SubRays sub(d);int shut_=0,n_=h.foot>.6?8:4;const int all_=n_;bool touch_=false;for(int q_=0;q_<n_;++q_){const int k=all_==8?eightOrder[q_]:q_;const P3 e_=sub.at(k,all_,r.pixel[i]);const double t_=h.t*std::clamp(smooth.dot(d)/std::min(-1e-4,smooth.dot(e_)),.98,1.02);civ::Found z;DeckSeen z_;shut_+=nearHit(hung_,cells_,v.eye+e_*t_+smooth*.05,to[s],.02,400,z,z_,&touch_,true);if(q_==(all_==8?3:1)&&(!touch_||shut_==q_+1))n_=q_+1;}lit*=1-share_*shut_/n_;if(lit<=0)continue;}}}
                if(afar_()&&v.town&&!ringed&&h.b!=&threadTag&&w>.004&&lit>0){lit*=ringSun(10+s,from,to[s]);if(lit<=0)continue;}
                if(many_){e=e+times(direct_[s],beam[s])*lit;continue;}
                if(h.mesh&&lit>0){      // an open frame: girders catch the sun on several faces, and through the frame itself about two thirds of it pass (ASSUMED). What stands beyond the frame shades it as one ray tells
                    const double g=h.n.dot(to[s]);c=.40*std::max(0.,g)+.30*std::sqrt(std::max(0.,1-g*g));const auto& q_=great().rec;const P3 a_{on.x,on.y-wheelOf().mid,on.z};const double A=to[s].x*to[s].x+to[s].z*to[s].z,B=a_.x*to[s].x+a_.z*to[s].z,rr=a_.x*a_.x+a_.z*a_.z;double go=3000;if(A>1e-6){const auto way=[&](double r,double sign){const double D=B*B-A*(rr-r*r);return D<=0?-1.:(-B+sign*std::sqrt(D))/A;};const double t0=way(q_.R+20,-1),t1=way(q_.R+q_.deep+20,1);go=std::min(3000.,t0>0?t0:t1>0?t1:3000.);}
                    static const double through=[]{const char* q=std::getenv("PERI_X_MESHSUN");return q?std::atof(q):.5;}();lit*=std::pow(through,1/std::max(.2,std::abs(g)))*1.22*great().openFar(10+s,{a_.x,a_.y,a_.z},{to[s].x,to[s].y,to[s].z},std::max(go+60,7000.),1.4e5);if(lit<=0)continue;e=e+times(matt,beam[s])*(c*lit);continue;}
                if(h.b==&stopTag&&lit>0){civ::Found g;const Docked& k=hallAt(on);(void)g;if(k.hall.blocked(k.to(from-k.at),k.to(to[s]),300,h.foot))lit=0;}
                if(ringed&&lit>0&&p.own>0){      // on the land: houses and hills up to under the roof, then the ring's far side. The roof's ribs (11 m wide, 3 km up) are finer than the sun's own blur of 33 m there: an even loss of a tenth, and .93 for the glass.
                    const P o{from.x+smooth.x*(h.b==&farTag?3:0),from.y-wheelOf().mid+smooth.y*(h.b==&farTag?3:0),from.z+smooth.z*(h.b==&farTag?3:0)},w_{to[s].x,to[s].y,to[s].z};bool shut=h.b==&farTag?great().shut(4+s,true,o,w_,.03,2600):great().shut(2+s,false,o,w_,.03,2600);
                    lit=shut?0:lit*.84*blind*great().openFar(6+s,o,w_,7000,9.2e4);}
                else if(afar_()&&ringed&&lit>0&&std::abs(on.y-wheelOf().mid)<great().rec.wide/2-1&&len_(on.x,on.z)<great().rec.R+60){const double lift=h.b==&farTag?3:0;const P o{from.x+smooth.x*lift,from.y-wheelOf().mid+smooth.y*lift,from.z+smooth.z*lift},w_{to[s].x,to[s].y,to[s].z};lit=great().shut(h.b==&farTag?4+s:2+s,h.b==&farTag,o,w_,.03,2600)?0:lit*.9*great().openFar(6+s,o,w_,7000,9.2e4);if(lit<=0)continue;}
                else if(ringed&&lit>0){if(h.b==&farTag?great().shut(4+s,true,{from.x+smooth.x*3,from.y-wheelOf().mid+smooth.y*3,from.z+smooth.z*3},{to[s].x,to[s].y,to[s].z},.03,9e4):great().shut(2+s,false,{from.x,from.y-wheelOf().mid,from.z},{to[s].x,to[s].y,to[s].z},.03,9e4))lit=0;}if(lit<=0)continue;
                if(own_&&v.town&&!(p.own>0)){const auto& q_=great().rec;const double r_=len_(on.x,on.z),in_=std::abs(on.y-wheelOf().mid)<q_.wide/2-150&&r_<q_.R-1?std::clamp((r_-(q_.R-q_.wall-60))/120,0.,1.):0;lit*=1-in_*(1-blind);}      // what stands inside the ring (the spokes' feet) has the ring's night too
                const P3 m=(to[s]-d).unit();const double nh=std::max(0.,h.n.dot(m)),a2=std::pow(std::max(.05,p.rough),4.),g=nh*nh*(a2-1)+1,kk=(p.rough+1)*(p.rough+1)/8,lobe=std::min(30.,a2/(g*g)*.25/((nv*(1-kk)+kk)*(c*(1-kk)+kk)));
                if(p.far&&townSun()&&to[s].y>0&&h.b&&h.b->plan){const double c_=std::max(1e-6,std::abs(h.n.dot(d)));e=e+times(deckSunny(deckPlans()[size_t(h.b->plan-1)],h.at.x,h.at.z,h.foot/std::max(.02,c_),c_,d,to[s]),beam[s])*lit;continue;}      // a town as one surface: its houses' own shadows are in the stored sum
                e=e+times(matt+f0*lobe,ringed&&p.own>0?times(beam[s],tint_):beam[s])*(c*lit);
            }
            // THE RIVER: villages, walls and sky by one mirror ray through the large form (it wears the houses' lit windows), the lamps on the bank by their mean over all waves.
            // THE PLANET'S LIGHT, by night. From here it is a disc of 32 degrees' radius low over one side wall; its upper half reaches over the wall. Three places of the disc, each as bright as the suns light it there (albedo with cloud ASSUMED .26/.31/.38), each with its shadow, through the roof's glass once.
            if(own_&&Wheel::bulk()&&v.town&&p.own>0&&h.b!=&stopTag&&blind<.98){const P3 up_=P3{-on.x,0,-on.z}.unit(),side_=P3{up_.z,0,-up_.x};static const double el[3]={.12,.30,.46},az[3]={-.10,.14,-.04},area[3]={.20,.17,.10};const double pane_=std::sqrt(.05+.95*blind)*(1-blind);constexpr double Rp=10007790.;P3 got{0,0,0};
                for(int q_=0;q_<3;++q_){const P3 w_=(up_*std::sin(el[q_])+P3{0,-1,0}*std::cos(el[q_])+side_*az[q_]).unit();const double c=h.n.dot(w_);if(c<=0)continue;const P3 e_=on+P3{0,Rp,0};const double B=e_.dot(w_),D=B*B-(e_.dot(e_)-Rp*Rp);if(D<=0)continue;const P3 n_=(e_+w_*(-B-std::sqrt(D)))*(1/Rp);P3 L{0,0,0};for(int s=0;s<2;++s)L=L+beam[s]*std::max(0.,n_.dot(to[s]));if(L.x+L.y+L.z<1e-7)continue;
                    const double lift=h.b==&farTag?3:0;if(great().shut(h.b==&farTag?9:8,h.b==&farTag,{from.x+smooth.x*lift,from.y-wheelOf().mid+smooth.y*lift,from.z+smooth.z*lift},{w_.x,w_.y,w_.z},.03,9000))continue;got=got+times(L,{.26,.31,.38})*(c*area[q_]/pi);}
                e=e+times(matt,got)*(pane_*open);}
            double through_=1;if(own_&&Wheel::bulk()&&v.town&&!v.ride.car&&h.b!=&stopTag&&h.b!=&personTag)through_=1-beyond(*v.town,v.eye,on)*(1-(.05+.95*blind));      // at night the ring's glass darkens: what the suns light outside is then a dim view, not a lit screen
            if(ringed&&own_&&Wheel::bulk()&&v.town){const P at_{on.x,on.y-wheelOf().mid,on.z};const double water=p.own>0?(!h.b&&q.ring.mat==Wheel::Water?1.:h.b==&farTag&&!h.rib&&q.proxy.mat==Wheel::Grass?great().riverShare(at_,h.foot/std::max(.05,std::abs(smooth.dot(d)))):0.):0;
                if(water>.01){const P3 up_=P3{-on.x,0,-on.z}.unit();const double c=std::max(.05,-up_.dot(d)),F=.02+.98*std::pow(1-c,5.);P3 way=(d+up_*(2*c)).unit();if(way.dot(up_)<.01)way=(way+up_*.02).unit();const P o{at_.x+up_.x*.4,at_.y,at_.z+up_.z*.4},w_{way.x,way.y,way.z};
                    const P3 light=times(V3sun[0],tint_)*(mirrorPart()*hubLight(v,to[0])*day_);civ::Found g;g.t=6e4;P3 seen{0,0,0};double long_=6e4;const double was=Wheel::ray();Wheel::ray()=std::max(was,.02);
                    if(great().traceFar(o,w_,.5,g)){long_=g.t;Hit m{};m.t=g.t;m.b=&farTag;m.foot=h.foot+g.t*.05;m.at=P3{on.x+way.x*g.t,on.y+way.y*g.t,on.z+way.z*g.t};m.n=P3{g.n.x,g.n.y,g.n.z}.unit();if(m.n.dot(way)>0)m.n=m.n*-1.;const double dk=darkAt(m.at);const Paint s=plain(m,g,way,dk);const double lamps_=great().streetLight({m.at.x,m.at.y-wheelOf().mid,m.at.z})*dk;
                        seen=times(s.colour,light*.55+P3{1.,.84,.64}*(.012*duskIn)+P3{1.,.74,.46}*lamps_)+s.glow;seen=seen*(1-beyond(*v.town,on+up_*2,m.at)*(1-(.05+.95*blind)));}
                    {const auto lit_=[&](const Paint& s,P3 n){return times(s.colour,light*(.30+.25*std::max(0.,n.dot(up_)))+P3{1.,.84,.64}*(.012*duskIn))+s.glow;};
                        civ::Found c_;c_.t=std::min(220.,g.t);if(great().trace(o,w_,.3,c_)){long_=c_.t;Hit m{};m.t=c_.t;m.foot=h.foot+c_.t*.01;m.at=P3{on.x+way.x*c_.t,on.y+way.y*c_.t,on.z+way.z*c_.t};m.n=P3{c_.n.x,c_.n.y,c_.n.z}.unit();if(m.n.dot(way)>0)m.n=m.n*-1.;const double dk=darkAt(m.at);seen=lit_(real(m,c_,way,dk),m.n)+times(P3{.4,.4,.4},P3{1.,.74,.46})*(great().streetLight({m.at.x,m.at.y-wheelOf().mid,m.at.z})*dk);}
                        double reach=long_;Hit foot{};foot.b=nullptr;tree().walk(on+up_*.4,way,1,reach,.004,[&](const Hit& q_){if(q_.b->style==Spoke&&q_.alpha>.5&&q_.t<reach){foot=q_;reach=q_.t;}});
                        if(foot.b){long_=foot.t;foot.at=on+up_*.4+way*foot.t;foot.foot=std::max(foot.foot,h.foot);seen=lit_(paint(foot,way,darkAt(foot.at),v.town),foot.n);}}
                    Wheel::ray()=was;const double air_=airAlong(*v.town,on+up_*.5,way,long_)*.85;const P3 T{std::exp(-9.8e-6*air_),std::exp(-1.75e-5*air_),std::exp(-3.7e-5*air_)};seen=P3{seen.x*T.x+light.x*.4*(1-T.x),seen.y*T.y+light.y*.4*(1-T.y),seen.z*T.z+light.z*.4*(1-T.z)};
                    const double lamps_=duskIn>.12?great().lampMirrors(at_,{d.x,d.y,d.z},h.t,r.pixel[i])*std::clamp((duskIn-.12)/.4,0.,1.):0;e=e*(1-F*water)+(seen+P3{1.,.74,.46}*lamps_)*(F*water);}}
            sum=sum+(e+p.glow)*(w*through_);left-=w;if(!(depth[i]>0)&&left<.5)depth[i]=float(h.t);
        }
        if(specksOn()&&carLeft>.002)specks(v,d,far,r.pixel[i],speckAxis(r,lanes),[&](const Speck& s){
            double free_=carLeft;for(int k=0;k<q.n;++k){const Hit& h=q.h[k];if(h.t<s.t&&(!h.b||h.b==&farTag||h.b==&personTag||h.b==&stopTag||h.b==&glassTag))free_*=1-h.alpha;}      // the ring's real parts, people and the hall are not in the tree
            if(free_<1e-4)return;free_*=speckSeen(v,s);if(free_<1e-6)return;if(own_&&Wheel::bulk()&&v.town&&!v.ride.car)free_*=1-beyond(*v.town,v.eye,s.at)*(1-(.05+.95*blind));
            const SpeckKind& K=speckKind[s.kind];sum=sum+K.colour*((clock_()?700.:K.strength)*.006*s.beat*(.12+.88*dark)*s.share*free_);speck_=true;});
        if(airy&&own_&&Wheel::bulk()&&left>.002&&blind<1)left*=1-beyond(*v.town,v.eye,v.eye+d*4e6)*(1-std::sqrt(.05+.95*blind));      // the planet and the stars through the darkened roof: one pane; the ring's far side, seen through two, keeps the square of it
        if(airy){const double l_=airAlong(*v.town,v.eye,d,depth[i]>0?double(depth[i]):far)*.85;if(l_>0){const P3 T{std::exp(-9.8e-6*l_),std::exp(-1.75e-5*l_),std::exp(-3.7e-5*l_)},E=times(V3sun[0],tint_)*(mirrorPart()*hubLight(v,to[0])*day_*.40);
            sum=P3{sum.x*T.x+E.x*(1-T.x),sum.y*T.y+E.y*(1-T.y),sum.z*T.z+E.z*(1-T.z)};left*=(T.x+T.y+T.z)/3;}}
        rgb[0][i]=float(sum.x);rgb[1][i]=float(sum.y);rgb[2][i]=float(sum.z);alpha[i]=float(1-left);if(speck_&&alpha[i]<1e-6f)alpha[i]=1e-6f;      // light beside the strand: the renderer drops light without a share
    }
}
void shade(const View& v,const Rays& r,int lanes,const Light& l,float rgb[3][most],float alpha[most],float depth[most]){deckNow=v.time;beginPacket(r.pixel[0]);
    unsigned again=0;shadeOnce(v,r,lanes,l,rgb,alpha,depth,looks()||Wheel::decks_()?&again:nullptr);if(!again)return;struct Four {~Four(){deckWide=1;}} four_;
    for(int i=0;i<lanes;++i)if(again>>i&1u){
        Rays q=r;Light g=l;const P3 d=P3{r.d[0][i],r.d[1][i],r.d[2][i]}.unit(),a=(std::abs(d.y)<.9?P3{-d.z,0,d.x}:P3{0,d.z,-d.y}).unit(),b=P3{d.y*a.z-d.z*a.y,d.z*a.x-d.x*a.z,d.x*a.y-d.y*a.x};
        const int n=again>>(16+i)&1u?8:4;const double part=n==8?.35355339:.5;deckWide=1/part;      // a town from the air, a pixel wider than 60 cm: eight looks, no two in the same row or column
        static constexpr double X8[8]={-.4375,-.3125,-.1875,-.0625,.0625,.1875,.3125,.4375},Y8[8]={-.0625,.3125,-.3125,.1875,-.4375,.4375,-.1875,.0625};
        for(int k=0;k<n;++k){const double x=(n==8?X8[k]:k==0?-.375:k==1?.125:k==2?-.125:.375)*r.pixel[i],y=(n==8?Y8[k]:k==0?-.125:k==1?-.375:k==2?.375:.125)*r.pixel[i];const P3 e=(d+a*x+b*y).unit();
            q.d[0][k]=float(e.x);q.d[1][k]=float(e.y);q.d[2][k]=float(e.z);q.far[k]=r.far[i];q.pixel[k]=float(r.pixel[i]*part);
            for(int c=0;c<3;++c){g.up[c][k]=l.up[c][i];g.down[c][k]=l.down[c][i];g.rim[c][k]=l.rim[c][i];for(int s=0;s<2;++s)g.beam[s][c][k]=l.beam[s][c][i];}}
        float c4[3][most]={},a4[most]={},t4[most]={};shadeOnce(v,q,n,g,c4,a4,t4,nullptr);
        const auto mean=[&](const float* q_){float m=0;for(int k=0;k<n;++k)m+=q_[k];return m/float(n);};for(int c=0;c<3;++c)rgb[c][i]=mean(c4[c]);alpha[i]=mean(a4);if(!(depth[i]>0)&&alpha[i]>.5f)for(int k=0;k<n;++k)if(t4[k]>0)depth[i]=t4[k];
    }
}
double lamplight(const View& v,float* rgb){
    P e{0,0,0};const auto six=[&](const auto& at){P q{0,0,0};for(int k=0;k<6;++k){const double s=k&1?-1:1;q=q+at(P{k>>1==0?s:0.,k>>1==1?s:0.,k>>1==2?s:0.});}return q*(1/6.);};
    const auto fade=[](double out){const double q=std::clamp(out/6,0.,1.);return 1-q*q*(3-2*q);};      // over six metres outside a room
    if(v.ride.car&&v.ride.eye.size()<60){const Car& c=*v.ride.car;const Car::World none{};const P o=v.ride.eye;const double r=len_(o.x,o.z),out=len_(std::max(0.,r-c.rec.glass),std::max({0.,-o.y,o.y-c.rec.high}));
        if(const double k=fade(out);k>0){P in=o;const double w=std::min(1.,(c.rec.glass-.6)/std::max(1e-6,r));in.x*=w;in.z*=w;in.y=std::clamp(o.y,.3,c.rec.high-.3);e=e+six([&](P n){return c.lamps(in,n)+c.stored(in,n,none);})*k;}}
    for(const Docked& q:halls())if((v.eye-q.at).size()<150){const P o=q.to(v.eye-q.at);double out=1e9;for(const auto& r:q.hall.room)out=std::min(out,len_(std::max({0.,r.u0-o.x,o.x-r.u1}),std::max({0.,-o.y,o.y-q.hall.rec.high}),std::max({0.,r.r0-o.z,o.z-r.r1})));
        e=e+six([&](P n){return q.hall.direct(o,n,.002);})+P{1.,.93,.82}*(q.hall.even/250*fade(out));}
    e=e*.45;      // what floor, wood, walls and cloth give back on the average, as for the bounced light
    if(rgb){rgb[0]=float(e.x);rgb[1]=float(e.y);rgb[2]=float(e.z);}return .2126*e.x+.7152*e.y+.0722*e.z;
}
double lamplight(const View& v){return lamplight(v,nullptr);}      // the test scene of 24 December asks this way
double warm(){
    const auto t0=std::chrono::steady_clock::now();const char* e=std::getenv("PERI_CIV_CABLE_TOWN");const bool town=!(e&&*e=='0');if(town){wheelMake();if(wheelSlot().load())crowd();}rooms();if(town&&Wheel::decks_()&&wheelSlot().load())deckSums();
    halls();for(int type=0;type<3;++type)for(unsigned seed=1;seed<4;++seed){Car once;once.make(carRecord(type),seed);}      // the server gives a rider one of these nine: here their files are written if they are missing; stepping in reads them
    // Everything that is made at its first use (people, tables of materials) is used once here: trial rays all round from inside the ring, before it, beside the trunk and at the foot.
    static std::once_flag once;std::call_once(once,[&]{
        const WheelRecord& w=wheelOf();std::vector<P3> eyes{{w.R+9e4,w.mid+3e4,0},{w.R+900,w.mid+500,0},{2500,2e4,300},{9e3,2500,2e3},{4e3,5.8e5,0}};if(town)for(int i=0;i<24;++i){const double a=2*pi*(i+.5)/24;for(double h:{3.,250.})eyes.push_back({(w.R-15-h)*std::cos(a),w.mid+(i%3-1)*1200.,(w.R-15-h)*std::sin(a)});}
        std::atomic<size_t> next{0};const auto work=[&]{for(size_t k;(k=next++)<eyes.size();){const double at[3]={eyes[k].x,eyes[k].y,eyes[k].z};const auto v=prepare(at,20573,.001);
            for(int q=0;q<40;++q){Rays r;std::memset(&r,0,sizeof r);for(int i=0;i<8;++i){const double y=1-2*(q*8+i+.5)/320,a=2.399963*(q*8+i),s=std::sqrt(1-y*y);r.d[0][i]=float(s*std::cos(a));r.d[1][i]=float(y);r.d[2][i]=float(s*std::sin(a));r.far[i]=1e12f;r.pixel[i]=.001f;}
                First f;std::memset(&f,0,sizeof f);if(!trace(*v,r,8,f))continue;Light l;std::memset(&l,0,sizeof l);l.to[0][0]=.8f;l.to[0][1]=.6f;l.to[1][1]=-.6f;l.to[1][2]=.8f;for(int c=0;c<3;++c)for(int i=0;i<8;++i){l.beam[0][c][i]=l.beam[1][c][i]=q&1?.5f:0;l.up[c][i]=l.rim[c][i]=l.down[c][i]=.02f;}
                float rgb[3][most]{},alpha[most]{},depth[most]{};shade(*v,r,8,l,rgb,alpha,depth);}}};
        std::vector<std::thread> team;for(unsigned i=0;i<std::max(1u,std::thread::hardware_concurrency());++i)team.emplace_back(work);for(auto& t:team)t.join();});
    const double s=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();return town&&!wheelSlot().load()?-1:s;      // -1: the ring town could not be built; it then stays plain bodies
}
}
}
