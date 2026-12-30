#pragma once
#include <deque>
#include <vector>
#include <mutex>
// AIR TRAFFIC of a section as ONE form with a tree of its own (agent "craft").
//   form traffic 0 0 0 0 0      all craft of PERI_CIV_AIR/lanes.tab (civ/craft/lanes.py), each at its place at the picture's time
//   form craft x y z spin N     one craft, file vault-N of PERI_CIV_CRAFTS, with its pilot, fans turning
// A body (thousands of exact solids) is loaded once and shared by every craft that wears it; a craft itself is a pose of about 200 bytes.
#include "craft-form.hpp"
#include "people-form.hpp"
#include "air-flights.hpp"
#include <atomic>
#include <immintrin.h>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#if __has_include("air-turns.hpp")
#include "air-turns.hpp"
#define AIR_TURNS 1                                                 // measuring workspace only: the file is never handed in
#endif
namespace civcity { namespace ships {
// The distance grids of a picture, 3 to 4 MB each: lent from a small stock and given back with the picture. New ones for every picture stayed behind on the heap in pieces.
struct Lent {std::vector<unsigned char> v;
    struct Stock {std::mutex door;std::vector<std::vector<unsigned char>> free;};static Stock& stock(){static Stock* s=new Stock;return *s;}      // never destroyed: pictures may go after it at the end of the process
    Lent()=default;Lent(const Lent&)=delete;Lent& operator=(const Lent&)=delete;
    ~Lent(){if(!v.capacity())return;Stock& s=stock();std::lock_guard<std::mutex> hold(s.door);if(s.free.size()<4)s.free.push_back(std::move(v));}
    void assign(size_t n,unsigned char c){if(v.capacity()<n){Stock& s=stock();std::lock_guard<std::mutex> hold(s.door);size_t best=s.free.size();for(size_t i=0;i<s.free.size();++i)if(s.free[i].capacity()>=n&&(best==s.free.size()||s.free[i].capacity()<s.free[best].capacity()))best=i;if(best<s.free.size()){v=std::move(s.free[best]);s.free.erase(s.free.begin()+long(best));}}v.assign(n,c);}
    unsigned char& operator[](size_t i){return v[i];}const unsigned char& operator[](size_t i)const{return v[i];}};
// The camera in the city's axes, set by civ-city.cpp before it asks for the lamps. True: it has moved, the list of lamps must be made anew.
inline P& eye(){static P e{1e9,1e9,1e9};return e;}
inline bool look(P e){const bool moved=(e-eye()).size()>1e-6;eye()=e;return moved;}
// night: in craft-form.hpp                                         // set by civ-city.cpp before it asks for the lamps: both suns low
// Eight pilots share all cockpits: a head takes 2 MB. Which one a landing craft has is its seed in lanes.tab modulo 8, set so that two craft ever within 100 m of each other never have the same.
// A craft with a real person at its controls, seen through its panes. The person is asked only where the ray meets the cabin.
// While a place loads, every craft that is made notes who is aboard. warmCrews() then makes all those faces side by side (each .4 s and 2.3 MB, kept for good): at the first look a face would hold up the picture.
inline std::shared_ptr<const Form> aboard(int how,unsigned seed,const civ::life::Cabin& cabin,double time){return how>0?civ::life::streetPerson(how==1?"bencher":how==2?"reader":how==3?"stander":how==4?"pair:0":"pair:1",seed,time):civ::life::pilotForm(seed,time,cabin);}
struct Roll {struct One {int how;unsigned seed;civ::life::Cabin cabin;};std::mutex door;std::atomic<bool> open{true};std::vector<One> all;
    void note(int how,unsigned seed,const civ::life::Cabin& cabin){std::lock_guard<std::mutex> hold(door);for(const One& q:all)if(q.how==how&&q.seed==seed)return;all.push_back({how,seed,cabin});}};
inline Roll& roll(){static Roll r;return r;}
inline size_t warmCrews(){Roll& r=roll();std::vector<Roll::One> list;{std::lock_guard<std::mutex> hold(r.door);r.open=false;list.swap(r.all);}civ::life::warmHeads(list.size(),[&](size_t i){aboard(list[i].how,list[i].seed,list[i].cabin,0);});return list.size();}
struct Crewed final:Form {
    // feet>0: at the controls. -1 sits, -2 reads, -3 stands, -4 and -5 talk to each other; back is then the way they face, in radians from the bow to port.
    struct Some {P at;double c=1,s=0;int how=0;unsigned seed=0;civ::life::Cabin cabin;P lo,hi;mutable std::once_flag made;mutable std::shared_ptr<const Form> form;
        P into(P q)const{return {q.x*c-q.z*s,q.y,q.x*s+q.z*c};}P back(P q)const{return {q.x*c+q.z*s,q.y,q.z*c-q.x*s};}
        const Form& body(double time)const{std::call_once(made,[&]{form=aboard(how,seed,cabin,time);});return *form;}};
    std::shared_ptr<const Form> still,body;const craft::Craft& c;std::deque<Some> crew;double time;P low{1e9,1e9,1e9},high{-1e9,-1e9,-1e9};
    Crewed(std::shared_ptr<const Form> s_,std::shared_ptr<const Form> b,unsigned who,double t):still(std::move(s_)),body(std::move(b)),c(static_cast<const craft::Standing&>(*still).c),time(t){lo=body->lo;hi=body->hi;
        for(const auto& q:c.crew){Some& m=crew.emplace_back();m.at=q.at;const unsigned k=unsigned(crew.size()-1);
            if(q.feet<0){m.how=int(std::lround(-q.feet));m.c=std::cos(q.back);m.s=std::sin(q.back);m.seed=9100+who*37+7*k;const double w=m.how>2?.62:.78;m.lo={-w,-.05,-w};m.hi={w,m.how>2?2.05:1.62,w};}
            else {m.seed=7001+(who*5+3*k)%8;m.cabin.seat=float(q.seat);m.cabin.back=float(q.back);m.cabin.rest=float(q.rest);m.cabin.feet=float(q.feet);
                const auto grip=[](auto& g,const craft::Post::Lever& l){g.on=l.r>0;if(g.on){g.side=float(l.side);g.up=float(l.up);g.ahead=float(l.ahead);g.r=float(l.r);}};grip(m.cabin.left,q.plus);grip(m.cabin.right,q.minus);m.lo={-.78,-.05,-.78};m.hi={.78,1.62,1.05};}
            const double r=std::max(-m.lo.x,m.hi.z);low={std::min(low.x,q.at.x-r),std::min(low.y,q.at.y-.05),std::min(low.z,q.at.z-r)};high={std::max(high.x,q.at.x+r),std::max(high.y,q.at.y+2.05),std::max(high.z,q.at.z+r)};if(roll().open.load(std::memory_order_relaxed))roll().note(m.how,m.seed,m.cabin);}}
    static bool box(P l_,P h_,P o,P d,double from,double far){const double a[3]={o.x,o.y,o.z},b[3]={d.x,d.y,d.z},l[3]={l_.x,l_.y,l_.z},h[3]={h_.x,h_.y,h_.z};
        for(int i=0;i<3;++i){const double k=1/(std::abs(b[i])<1e-14?1e-14:b[i]),p=(l[i]-a[i])*k,q=(h[i]-a[i])*k;from=std::max(from,std::min(p,q));far=std::min(far,std::max(p,q));}return from<=far;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{
        const auto& own=static_cast<const craft::Standing&>(*still);constexpr bool layered=craft::Standing::Layered;craft::Seen hull;hull.t=far;const bool wall=c.trace(o,d,from,hull,false,layered?pixel:-1);      // the hull first, its shape only: nobody behind a wall is asked
        FormHit someone;bool met=false;double end=wall?hull.t:far;if(box(low,high,o,d,from,end))for(const Some& m:crew){const P a=m.into(o-m.at),b=m.into(d);FormHit g;if(box(m.lo,m.hi,a,b,from,end)&&m.body(time).trace(a,b,from,end,pixel,g)){met=true;end=g.t;someone=g;someone.flat=m.back(g.flat);someone.normal=m.back(g.normal);}}
        if(!met){if(wall)own.finish(o,d,pixel,hull,h);return wall;}
        craft::Seen s;s.t=end;c.trace(o,d,from,s,false,pixel);h=someone;h.colour=h.colour*s.through;if(s.pane){h.pane=true;h.paneT=s.paneT;h.paneN=s.paneN;}
        if((c.rules>1||own.gain>1)&&pixel<.015&&own.power()>0){const P w=own.lit(o+d*end,h.normal)*(own.power()*own.gain);h.glow=h.glow+P{h.colour.x*w.x,h.colour.y*w.y,h.colour.z*w.z};}      // the cabin's lamps light whoever sits there, as they light the seat
        return true;}      // what the pane before somebody mirrors comes as a layer: mirrors() in craft.hpp
    bool blocks(P o,P d,double from,double far,double pixel)const override{if(body->blocks(o,d,from,far,pixel))return true;if(box(low,high,o,d,from,far))for(const Some& m:crew){const P a=m.into(o-m.at),b=m.into(d);if(box(m.lo,m.hi,a,b,from,far)&&m.body(time).blocks(a,b,from,far,pixel))return true;}return false;}
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const override{return body->veils(o,d,from,far,pixel,out,most);}
    double open(P o,P d,double from,double far)const override{return body->open(o,d,from,far);}
};
inline std::shared_ptr<const Form> crewed(unsigned file,unsigned who,double time){auto still=craft::stand("vault",file),body=craft::stand("vault",file,time);if(static_cast<const craft::Standing&>(*still).c.crew.empty())return body;return std::make_shared<Crewed>(std::move(still),std::move(body),who,time);}
// A lamp of a craft, in the craft's axes. Strength in candela along its axis; edge, full: cosines of the beam; around: share it sends everywhere else.
struct Beam {P at,aim,tint;double candela,edge,full,around,r;int flash;};      // flash: 1 = blinks (warning lamp on the belly and tail); 2 = stands for the whole cabin or an engine's mouth, only from 25 to 50 cm a pixel on: nearer, its real lamps are seen
inline std::vector<Beam> beams(const craft::Craft& c,bool landing=false){      // landing: close to the ground, with the lamp under the hull on
    std::vector<Beam> out;const P lo=c.low(),hi=c.high();double warm=0;P mid{0,0,0};
    for(const auto& p:c.piece){if(p.kind!=craft::Lamp)continue;const P t=p.tint,at=p.mid;const double r=std::min({p.reach.x,p.reach.y,p.reach.z})<.03?std::max({p.reach.x,p.reach.y,p.reach.z}):std::cbrt(p.reach.x*p.reach.y*p.reach.z);
        if(r<.012&&!(t.x>t.z&&t.y>.4*t.x))continue;                    // pilot lights on the instrument panel are no position lamps
        if(std::abs(p.glow-3)<1e-6){out.push_back({at,P{at.x<0?1.:-1.,.35,0}.unit(),t,110,.1,.8,.02,r,0});continue;}                       // hull flood: throws its light back on the ship
        if(std::abs(p.glow-5)<1e-6){out.push_back({at-P{0,.08,0},P{-.09*at.x,-1,-.09*at.z}.unit(),t,700,.25,.60,.02,r,3});continue;}         // mast lamp of a landing place
        if(std::abs(p.glow-.9)<1e-6){out.push_back({at-P{0,0,.05},{0,0,-1},t,20,-.25,.3,.0,r,0});continue;}                                // white stern light
        if(p.glow>6.5){if(landing)out.push_back({at-P{0,.06,0},P{0,-1,.2}.unit(),t,2500,.15,.98,.004,r,4});continue;}                     // landing lamp: a wide soft pool, turned down as the legs come out (One::lamp)
        if(p.glow<.5&&t.z>1.5*t.x&&r>.07){const bool aft=p.reach.y>p.reach.z;out.push_back({at+(aft?P{0,0,-.05}:P{0,-.05,0}),aft?P{0,0,-1}:P{0,-1,0},t,p.glow*320*(.2126*t.x+.7152*t.y+.0722*t.z)*M_PI*r*r,-.05,1,.0,r,2});continue;}      // glow of an engine, from where its disc is too small to see
        const bool red=t.x>3*t.y&&t.x>3*t.z,green=t.y>2*t.x&&t.y>2*t.z,cool=!red&&!green&&t.z>=t.x&&p.glow>1,amber=!red&&!green&&t.x>t.z;
        if(cool&&at.z>.15*hi.z&&at.y>.35)out.push_back({at+P{0,0,.05},P{0,-.17,1}.unit(),t,9000,.88,.985,.0004,std::min(r,.10),0});       // headlamp, dipped by ten degrees
        else if(cool&&at.y<.35)out.push_back({at-P{0,.05,0},P{0,-1,.25}.unit(),t,900,.70,.93,.002,std::min(r,.08),0});                     // landing lamp
        else if(red&&std::abs(at.x)<.6*hi.x)out.push_back({at+P{0,0,at.z<0?-.05:.05},P{0,0,at.z<0?-1.:1.},t,20,.2,.8,.03,std::min(r,.06),0});      // tail
        else if(red||green)out.push_back({at+P{at.x<0?-.04:.04,0,0},P{at.x<0?-1.:1.,0,0},t,30,-.25,.4,.0,std::min(r,.04),0});               // sides: red and green
        else if(amber){warm+=1;mid=mid+at;}}
    if(warm>0)out.push_back({mid*(1/warm)+P{0,.05,0},{0,1,0},{1,.70,.40},9*std::sqrt(warm),-1,-.99,1,.35,2});                             // the lit cabin as a whole, seen from afar
    out.push_back({{0,lo.y+.18,.15*lo.z},{0,-1,0},{1,.16,.10},260,-.35,.2,.0,.05,1});return out;
}
// Light lost on the way, per metre: the engine's own air (GasPath::mixture(0) in sunfield.hpp) at the city's height, 2.4 km over the sea: gas exp(-2.4/8.7), dust its sixth power.
// Weather's extra dust, fog and cloud are not in it.
inline constexpr double gas=.759,dust=3.76e-6*.191,hazeR=5.802e-6*gas+dust,hazeG=13.558e-6*gas+dust,hazeB=33.1e-6*gas+dust;
struct Body {std::shared_ptr<const Form> form;std::vector<Beam> lamp;};
// Legs that move. legs-N.txt (civ/craft/air/legs.mjs) holds the legs of ship N at even steps from standing to folded, part by part in the same order; between two steps every number runs straight.
struct Legs {std::string top;struct Part {std::string word,tail;std::vector<double> v;};std::vector<std::vector<Part>> key;
    static const Legs& of(unsigned file){static std::mutex gate;static std::map<unsigned,Legs> kept;std::lock_guard<std::mutex> hold(gate);const auto k=kept.find(file);if(k!=kept.end())return k->second;return kept.emplace(file,load(file)).first->second;}
    static Legs load(unsigned file){const char* n=std::getenv("PERI_CIV_CRAFTS");const std::string name=std::string(n?n:"")+"/legs-"+std::to_string(file)+".txt";std::ifstream in(name);const auto stop=[&]{std::fprintf(stderr,"PERI_CIV: no legs or bad legs in '%s'\n",name.c_str());std::exit(9);};
        Legs l;std::string row,word;int keys=0;if(!(in>>word>>keys)||word!="keys"||keys<1)stop();std::getline(in,row);
        while(std::getline(in,row)){if(row.empty())continue;if(row.compare(0,6,"craft ")==0){if(l.key.empty())l.top=row;l.key.push_back({});continue;}if(l.key.empty())stop();
            Part p;std::istringstream s(row);s>>p.word;while(s>>word){char* end=nullptr;const double x=std::strtod(word.c_str(),&end);if(*end||!p.tail.empty())p.tail+=" "+word;else p.v.push_back(x);}l.key.back().push_back(std::move(p));}
        if(int(l.key.size())!=keys+1)stop();for(const auto& k:l.key){if(k.size()!=l.key[0].size())stop();for(size_t i=0;i<k.size();++i)if(k[i].word!=l.key[0][i].word||k[i].v.size()!=l.key[0][i].v.size())stop();}return l;}
    std::shared_ptr<const Form> at(double fold)const{const double u=std::clamp(fold,0.,1.)*double(key.size()-1);const size_t i=std::min(key.size()-2,size_t(u));const double e=u-double(i);std::ostringstream o;o.precision(10);o<<top<<'\n';
        for(size_t j=0;j<key[i].size();++j){const Part &a=key[i][j],&b=key[i+1][j];o<<a.word;for(size_t k=0;k<a.v.size();++k)o<<' '<<a.v[k]+(b.v[k]-a.v[k])*e;o<<a.tail<<'\n';}
        std::istringstream in(o.str());return std::make_shared<craft::Standing>(craft::Craft::read(in,"legs"));}
    static std::shared_ptr<const Form> out(unsigned file){static std::mutex gate;static std::map<unsigned,std::shared_ptr<const Form>> kept;const Legs& l=of(file);std::lock_guard<std::mutex> hold(gate);auto& q=kept[file];if(!q)q=l.at(0);return q;}};      // standing: made once
struct Lane {double length=0,speed=0;std::vector<P> at;
    P point(double s,P& way,P& bend)const{const int n=int(at.size());double u=std::fmod(s,length);if(u<0)u+=length;u=u/length*n;const int i=int(u)%n;const double e=u-std::floor(u);
        const P &a=at[(i+n-1)%n],&b=at[i],&c=at[(i+1)%n],&d=at[(i+2)%n];const double h=n/length;                             // one smooth curve through all points
        const P k1=(c-a)*.5,k2=a-b*2.5+c*2-d*.5,k3=(b-c)*1.5+(d-a)*.5;way=(k1+k2*(2*e)+k3*(3*e*e))*h;bend=(k2*2+k3*(6*e))*(h*h);return b+(k1+(k2+k3*e)*e)*e;}};
struct Ship {int lane;double s,side,up;unsigned file,seed;};
struct Pilot {int craft;unsigned file,seed;};
struct Plan {std::vector<Pilot> pilot;fleet::Flights flights;double mx=0,mz=0,round=0;std::vector<Lane> lane;std::vector<Ship> ship;std::vector<unsigned> files;
    static Plan load(){Plan q;const char* n=std::getenv("PERI_CIV_AIR");const std::string name=std::string(n?n:"")+"/lanes.tab";std::ifstream in(name);if(!in){std::fprintf(stderr,"PERI_CIV: no air traffic in '%s'\n",name.c_str());std::exit(9);}
        std::string row,word;while(std::getline(in,row)){std::istringstream s(row);s>>word;if(word=="lane"){Lane l;int k=0;s>>k>>l.length>>l.speed;for(int i=0;i<k&&std::getline(in,row);++i){std::istringstream p(row);P x;p>>x.x>>x.y>>x.z;if(!p)break;l.at.push_back(x);}if(int(l.at.size())!=k||k<4){std::fprintf(stderr,"PERI_CIV: broken lane in %s\n",name.c_str());std::exit(9);}q.lane.push_back(std::move(l));}
            else if(word=="chart"){s>>q.mx>>q.mz>>q.round;q.flights=fleet::Flights::load(n);}
            else if(word=="lands"){Pilot p;s>>p.craft>>p.file>>p.seed;if(!s||p.craft<0||size_t(p.craft)>=q.flights.crafts.size()){std::fprintf(stderr,"PERI_CIV: bad landing craft in %s\n",name.c_str());std::exit(9);}q.pilot.push_back(p);}
            else if(word=="craft"){Ship c;s>>c.lane>>c.s>>c.side>>c.up>>c.file>>c.seed;if(!s||c.lane<0||size_t(c.lane)>=q.lane.size()){std::fprintf(stderr,"PERI_CIV: bad craft in %s\n",name.c_str());std::exit(9);}q.ship.push_back(c);if(std::find(q.files.begin(),q.files.end(),c.file)==q.files.end())q.files.push_back(c.file);}}
        return q;}};
inline const Plan& plan(){static const Plan q=Plan::load();return q;}
struct Traffic final:Form,glow::Bright {
    struct One {const Body* body;P at,x,y,z,lo,hi;unsigned seed;bool stands=false;double lamp=1;P into(P q)const{return {q.dot(x),q.dot(y),q.dot(z)};}P back(P q)const{return x*q.x+y*q.y+z*q.z;}};
    struct Node {P lo,hi;int a,b;};
    // The same tree, eight boxes tested at once. Boxes are 5 cm larger, so that single precision never loses a ship.
    struct Wide {alignas(32) float lo[3][8],hi[3][8],mid[3][8],half[8];int to[8];int n=0;};std::vector<Wide> eight;      // to: >=0 the next Wide, else ship -1-to
    int widen(int from){
        const int me=int(eight.size());eight.push_back({});std::vector<int> kids{from};
        for(;;){int best=-1;double big=-1;for(size_t i=0;i<kids.size();++i){const Node& c=node[size_t(kids[i])];if(c.b<0)continue;const double v=(c.hi-c.lo).size();if(v>big){big=v;best=int(i);}}if(best<0||kids.size()>=8)break;const Node c=node[size_t(kids[size_t(best)])];kids[size_t(best)]=c.a;kids.push_back(c.b);}
        Wide w;for(int l=0;l<8;++l){for(int c=0;c<3;++c){w.lo[c][l]=1e30f;w.hi[c][l]=-1e30f;w.mid[c][l]=0;}w.half[l]=0;w.to[l]=0;}w.n=int(kids.size());
        for(int l=0;l<w.n;++l){const Node c=node[size_t(kids[size_t(l)])];const double a[3]={c.lo.x,c.lo.y,c.lo.z},b[3]={c.hi.x,c.hi.y,c.hi.z};for(int k=0;k<3;++k){w.lo[k][l]=float(a[k]-.05);w.hi[k][l]=float(b[k]+.05);w.mid[k][l]=float((a[k]+b[k])*.5);}w.half[l]=float((c.hi-c.lo).size()*.5+.1);w.to[l]=c.b<0?-1-c.a:widen(kids[size_t(l)]);}
        eight[size_t(me)]=w;return me;}
    // How far every place in the city is from the nearest ship at least, in whole metres up to 160 (cells of 16 m, box to box): a ray shorter than that leaves at once. Most rays of a picture are short ones from houses and streets to a lamp nearby.
    static constexpr double cell=16,most=160,town=2200;int gx=0,gy=0,gz=0;P corner{0,0,0};Lent room;
    void rooms(){double low=1e30,high=-1e30;const auto here=[](const One& q){return q.hi.x>-town-most&&q.lo.x<town+most&&q.hi.z>-town-most&&q.lo.z<town+most;};
        for(const One& q:all)if(here(q)){low=std::min(low,q.lo.y);high=std::max(high,q.hi.y);}if(low>high)return;
        corner={-town,low-most,-town};gx=gz=int(2*town/cell);gy=std::min(120,int((high-low+2*most)/cell)+1);room.assign(size_t(gx)*size_t(gy)*size_t(gz),static_cast<unsigned char>(most));
        for(const One& q:all)if(here(q)){const auto span=[](double lo,double hi,double from,int n){return std::pair<int,int>{std::clamp(int(std::floor((lo-most-from)/cell)),0,n),std::clamp(int(std::floor((hi+most-from)/cell))+1,0,n)};};
            const auto off=[](double lo,double hi,double c){return std::max({0.,lo-(c+cell),c-hi});};const auto [x0,x1]=span(q.lo.x,q.hi.x,corner.x,gx);const auto [y0,y1]=span(q.lo.y,q.hi.y,corner.y,gy);const auto [z0,z1]=span(q.lo.z,q.hi.z,corner.z,gz);
            for(int k=z0;k<z1;++k){const double ez=off(q.lo.z,q.hi.z,corner.z+k*cell);for(int j=y0;j<y1;++j){const double ey=off(q.lo.y,q.hi.y,corner.y+j*cell);unsigned char* w=&room[(size_t(k)*size_t(gy)+size_t(j))*size_t(gx)];for(int i=x0;i<x1;++i){const double ex=off(q.lo.x,q.hi.x,corner.x+i*cell);w[i]=static_cast<unsigned char>(std::min(double(w[i]),std::sqrt(ex*ex+ey*ey+ez*ez)));}}}}}
    double clear(P o)const override{const double x=(o.x-corner.x)*(1/cell),y=(o.y-corner.y)*(1/cell),z=(o.z-corner.z)*(1/cell);if(!tells||all.empty()||!(x>=0&&y>=0&&z>=0&&x<gx&&y<gy&&z<gz))return 0;
        return room[(size_t(z)*size_t(gy)+size_t(y))*size_t(gx)+size_t(x)]-.1;}
    // true: nothing of the traffic within reach of o, not even widened by wide*distance
    bool alone(P o,double far,double wide)const{if(!(far<most))return false;const double x=(o.x-corner.x)*(1/cell),y=(o.y-corner.y)*(1/cell),z=(o.z-corner.z)*(1/cell);if(!(x>=0&&y>=0&&z>=0&&x<gx&&y<gy&&z<gz))return false;
        return far*(1+wide)+wide*40+.1<room[(size_t(z)*size_t(gy)+size_t(y))*size_t(gx)+size_t(x)];}
#ifdef AIR_COUNT
    struct Count {std::atomic<long long> n[4][5][2]{};};static Count& count(){static Count c;return c;}
    void tell(int what,double far,bool left)const{const int b=far<16?0:far<64?1:far<256?2:far<2000?3:4;count().n[what][b][left].fetch_add(1,std::memory_order_relaxed);}
    static void told(){static const char* w[4]={"trace","blocks","open","veils"};for(int i=0;i<4;++i){std::fprintf(stderr,"AIR_COUNT %s (under 16, 64, 256, 2000 m, longer; left at once / walked):",w[i]);for(int b=0;b<5;++b)std::fprintf(stderr," %lld/%lld",count().n[i][b][1].exchange(0),count().n[i][b][0].exchange(0));std::fprintf(stderr,"\n");}}
#else
    void tell(int,double,bool)const{}
#endif
    // High in the air a ship sees the whole sunlit valley from below. The city looks for bounced light only close by, and its bellies were darker than the sky behind them. Sunlit ground reflects about a fifth of the light, half of it lies in the shade.
    static constexpr double valley=.18;
    // OFF. A lamp that moves changes the city's list of lamps, and civ-city-draw.hpp then sorts all lamps of the city anew: 5 to 8 s for every picture. Moving lamps need a small list of their own there first.
    bool lit=false;
#ifdef AIR_TURNS
    bool tells=!std::getenv("AIR_NOSKIP");                       // for measuring: does it say how far away it is
#else
    static constexpr bool tells=true;
#endif
    int heads=2;                                                // so many headlamps light their surroundings
          // measuring only
    std::map<unsigned,Body> body,parked,bare;std::vector<std::unique_ptr<Body>> legs;std::vector<One> all;std::vector<Node> node;double time;
    int split(int a,int e){const int me=int(node.size());node.push_back({});Node n;n.lo=all[a].lo;n.hi=all[a].hi;n.a=a;n.b=a-e;for(int i=a;i<e;++i){const One& q=all[i];n.lo={std::min(n.lo.x,q.lo.x),std::min(n.lo.y,q.lo.y),std::min(n.lo.z,q.lo.z)};n.hi={std::max(n.hi.x,q.hi.x),std::max(n.hi.y,q.hi.y),std::max(n.hi.z,q.hi.z)};}
        if(e-a>1){const P w=n.hi-n.lo;const int m=(a+e)/2,k=w.x>w.z?(w.x>w.y?0:1):(w.z>w.y?2:1);const auto key=[k](const One& q){return k==0?q.lo.x+q.hi.x:k==1?q.lo.y+q.hi.y:q.lo.z+q.hi.z;};std::nth_element(all.begin()+a,all.begin()+m,all.begin()+e,[&](const One& p,const One& q){return key(p)<key(q);});n.a=split(a,m);n.b=split(m,e);}
        node[me]=n;return me;}
    explicit Traffic(double t):time(t){
#ifdef AIR_COUNT
        told();airprof::tell();                                                      // the rays of the picture before
#endif
        const Plan& f=plan();for(unsigned i:f.files){Body b;b.form=crewed(i,7000+i,t);b.lamp=beams(static_cast<const craft::Standing&>(*craft::stand("vault",i)).c);body[i]=std::move(b);}
        for(const Ship& s:f.ship){const Lane& l=f.lane[s.lane];P way,bend;const double v=l.speed;P p=l.point(s.s+v*t,way,bend);way=way.unit();P side=P{way.z,0,-way.x}.unit();
            One q;q.seed=s.seed;const double sway=t*.37+s.seed%997;q.at=p+side*(s.side+.35*std::sin(sway*.61))+P{0,s.up+.18*std::sin(sway),0};      // the air is never quite still
            // It leans into its bend: the belly points against the push, as in any aircraft.
            // The push is taken from how the heading changes over 60 to 180 m, not at one point: the curve's own bend jumps at every point of the lane, and the ship would jerk over with it (8 degrees from one picture to the next).
            const auto heading=[&](double s){P w,k;l.point(s,w,k);return w.unit();};P push{0,0,0};for(const auto& [r,share]:{std::pair<double,double>{30,.3},{60,.5},{90,.2}}){const P ahead=heading(s.s+v*t+r),behind=heading(s.s+v*t-r);push=push+(ahead-behind)*(share*v*v/(2*r));}
            push.y=0;{const double big=push.size()/6;push=push*(1/std::pow(1+big*big*big*big,.25));}const P flat=P{way.x,0,way.z}.unit();push=push-flat*push.dot(flat);const P up=(P{0,9.81,0}+push).unit();way=flat;      // lift engines carry it: it climbs and sinks with a level hull, and only leans
                q.z=(way-up*way.dot(up)).unit();q.y=up;q.x=q.y.cross(q.z);q.body=&body[s.file];
            put(q);}
        // Craft that land: the checked plan of real pads. Fans stand still on the pad.
        for(const Pilot& s:f.pilot){const fleet::Pose p=f.flights.at(s.craft,t);const bool still=!p.flying&&p.spin<.05;const unsigned hull=p.fold<1?s.file+2:s.file;auto& set=still?parked:p.fold<1?bare:body;const unsigned who=s.file*8+s.seed%8;auto found=set.find(who);      // legs out or moving: the ship without legs, and its legs as they stand now
            if(found==set.end()){Body b;b.form=still?craft::stand("vault",hull):crewed(hull,s.seed%8,t);b.lamp=beams(static_cast<const craft::Standing&>(*craft::stand("vault",hull)).c,p.fold<1);found=set.emplace(who,std::move(b)).first;}
            One q;q.seed=s.seed;const double x=p.x-f.mx,z=f.mz-p.z;q.at={x,p.y-(x*x+z*z)*f.round,z};q.z={std::sin(p.yaw),0,-std::cos(p.yaw)};q.y={0,1,0};q.x=q.y.cross(q.z);q.body=&found->second;q.stands=still;q.lamp=still?.02:.02+.98*p.fold;put(q);
            if(p.fold<1){auto l=std::make_unique<Body>();l->form=p.fold>0?Legs::of(s.file).at(p.fold):Legs::out(s.file);q.body=l.get();legs.push_back(std::move(l));put(q);}}
#ifdef AIR_TURNS
        if(const char* w=std::getenv("AIR_TURNS")){double e[6];if(std::sscanf(w,"%lf:%lf:%lf:%lf:%lf:%lf",e,e+1,e+2,e+3,e+4,e+5)!=6)std::exit(9);const int kind=int(std::lround((t-std::floor(t))*64))%64;      // 0 none, 1 all, 2 only those behind the camera, 3 only those before it, 4 all and 5 only behind, asked by every ray as before Form::clear
            tells=kind<4;
            if(kind!=1&&kind!=4){std::vector<One> some;for(const One& q:all){const bool behind=(q.at-P{e[0],e[1],e[2]}).dot(P{e[3],e[4],e[5]})<-20;if(kind==2||kind==5?behind:kind==3?!behind:false)some.push_back(q);}all.swap(some);}std::fprintf(stderr,"AIR_TURNS kind %d: %zu ships\n",kind,all.size());}
#endif
        if(all.empty()){lo=hi={0,0,0};return;}split(0,int(all.size()));widen(0);const P e{60,60,60};lo=node[0].lo-e;hi=node[0].hi+e;rooms();}
    void put(One& q){const Form& g=*q.body->form;for(int i=0;i<8;++i){const P c=q.at+q.back({i&1?g.hi.x:g.lo.x,i&2?g.hi.y:g.lo.y,i&4?g.hi.z:g.lo.z});if(!i)q.lo=q.hi=c;q.lo={std::min(q.lo.x,c.x),std::min(q.lo.y,c.y),std::min(q.lo.z,c.z)};q.hi={std::max(q.hi.x,c.x),std::max(q.hi.y,c.y),std::max(q.hi.z,c.z)};}
            all.push_back(q);}
    // Every craft whose box, widened by wide*distance (for points of light), a ray meets; nearer branches first. use returns true to stop.
    template<class Use> bool walk(int what,P o,P d,double from,const double& far,double wide,Use use)const{
        if(all.empty())return false;const bool left=alone(o,far,wide);tell(what,far,left);if(left)return false;const auto inv=[](double e){return _mm256_set1_ps(float(1/(std::abs(e)<1e-12?1e-12:e)));};const __m256 id[3]={inv(d.x),inv(d.y),inv(d.z)},from8=_mm256_set1_ps(float(from)),wide8=_mm256_set1_ps(float(wide)*1.001f);
        const __m256 at[3]={_mm256_set1_ps(float(o.x)),_mm256_set1_ps(float(o.y)),_mm256_set1_ps(float(o.z))};
        struct Wait {int i;float a;} st[96];int n=0;st[n++]={0,0};
        while(n){const Wait w=st[--n];if(w.a>far)continue;if(w.i<0){if(use(all[size_t(-1-w.i)]))return true;continue;}
            const Wide& c=eight[size_t(w.i)];__m256 pad=_mm256_setzero_ps();
            if(wide>0){__m256 r=_mm256_setzero_ps();for(int k=0;k<3;++k){const __m256 e=_mm256_sub_ps(_mm256_load_ps(c.mid[k]),at[k]);r=_mm256_add_ps(r,_mm256_mul_ps(e,e));}pad=_mm256_mul_ps(wide8,_mm256_add_ps(_mm256_sqrt_ps(r),_mm256_load_ps(c.half)));}
            __m256 a=from8,b=_mm256_set1_ps(float(std::min(far*1.000001,1e30)));
            for(int k=0;k<3;++k){const __m256 p=_mm256_mul_ps(_mm256_sub_ps(_mm256_sub_ps(_mm256_load_ps(c.lo[k]),pad),at[k]),id[k]),q=_mm256_mul_ps(_mm256_sub_ps(_mm256_add_ps(_mm256_load_ps(c.hi[k]),pad),at[k]),id[k]);a=_mm256_max_ps(a,_mm256_min_ps(p,q));b=_mm256_min_ps(b,_mm256_max_ps(p,q));}
            unsigned hit=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(a,b,_CMP_LE_OQ)))&((1u<<c.n)-1);if(!hit)continue;
            alignas(32) float near[8];_mm256_store_ps(near,a);const int base=n;
            for(;hit;hit&=hit-1){const int l=__builtin_ctz(hit);Wait q{c.to[l],near[l]};int i=n++;for(;i>base&&st[i-1].a<q.a;--i)st[i]=st[i-1];st[i]=q;}}      // nearest on top
        return false;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{AIR_IN(1);bool any=false;walk(0,o,d,from,far,0,[&](const One& q){AIR_IN(2);FormHit g;if(q.body->form->trace(q.into(o-q.at),q.into(d),from,far,pixel,g)&&g.t<far){far=g.t;g.flat=q.back(g.flat);g.normal=q.back(g.normal);g.paneN=q.back(g.paneN);h=g;any=true;if(!q.stands){const double k=valley*std::clamp(craft::sunHigh.load(std::memory_order_relaxed),0.,1.)*(.5-.5*h.flat.y)*(1-.7*h.metal);h.glow=h.glow+P{h.colour.x*k,h.colour.y*k*.94,h.colour.z*k*.80};}}return false;});return any;}
    bool blocks(P o,P d,double from,double far,double pixel)const override{AIR_IN(3);return walk(1,o,d,from,far,0,[&](const One& q){AIR_IN(4);return q.body->form->blocks(q.into(o-q.at),q.into(d),from,far,pixel);});}
    double open(P o,P d,double from,double far)const override{AIR_IN(5);double f=1;walk(2,o,d,from,far,0,[&](const One& q){AIR_IN(6);f*=q.body->form->open(q.into(o-q.at),q.into(d),from,far);return f<=0;});return f;}
    static double beam(const Beam& b,P d){const double c=b.aim.dot(d),k=std::clamp((c-b.edge)/(b.full-b.edge),0.,1.);return b.candela*(b.around+(1-b.around)*k*k*(3-2*k));}
    double shine(const Beam& b,unsigned seed)const{if(b.flash!=1)return night?1:b.candela>1000?.25:0;const double period=1.1+.4*(seed%7)/7.,x=std::fmod(time+seed%1000*.013,period);return x<.12?1:0;}      // warning lamp: a flash of an eighth of a second, every craft with its own beat
    // Rotor discs, wires and dirt of near craft; lamps as points of light: their light is spread over at least 1.5 pixels and stays the same in sum at any distance.
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const override{AIR_IN(7);int n=0;const double spread=1.1*pixel;      // a lamp smaller than a pixel fills one pixel with its true light, never more
        const auto give=[&](const FormVeil& l){int i=n<most?n++:l.t<out[most-1].t?most-1:-1;if(i<0)return;for(;i>0&&out[i-1].t>l.t;--i)out[i]=out[i-1];out[i]=l;};
        walk(3,o,d,from,far,spread+.15*pixel,[&](const One& q){const P a=q.into(o-q.at),b=q.into(d);FormVeil one[8];const double away=a.size();
            if(away*pixel<.12){AIR_IN(8);const int m=q.body->form->veils(a,b,from,far,pixel,one,8);for(int i=0;i<m;++i){one[i].flat=q.back(one[i].flat);give(one[i]);}}      // finer than 12 cm a pixel; beyond that a rotor is a few pixels
            for(const Beam& l:q.body->lamp){const P to=l.at-a;const double t=to.dot(b);if(t<=from||t>=far)continue;const double R=std::max(l.r*1.2,t*spread),e=(to-b*t).size();if(e>=R)continue;
                const double k0=1-e*e/(R*R),k=k0*k0,z=std::clamp((t*pixel-.25)/.25,0.,1.),I=beam(l,b*-1.)*shine(l,q.seed)*(l.flash==4?q.lamp:q.stands&&l.candela>=5000?0:1)*(l.flash==2?z*z*(3-2*z):1);if(!(I>0))continue;const double top=I/(80*M_PI*R*R/3);if(top*k<2e-4)continue;                 // 80 candela a square metre is brightness 1
                FormVeil v;v.t=t;v.share=std::min(.9,top)*k;{const double c=top/std::min(.9,top);const P air{std::exp(-t*hazeR),std::exp(-t*hazeG),std::exp(-t*hazeB)};v.glow={l.tint.x*c*air.x,l.tint.y*c*air.y,l.tint.z*c*air.z};}v.flat=d*-1.;v.colour={0,0,0};v.rough=1;v.metal=0;give(v);}
            return false;});return n;}
    // The same lamps as light on roofs, walls, water and trees.
    bool wanders()const override{return true;}
    std::vector<civ::glow::Spot> spots()const override{std::vector<civ::glow::Spot> s;if(!night||!lit)return s;
        const auto give=[&](const One& q,const Beam& b,double candela){civ::glow::Spot l;l.at=q.at+q.back(b.at);l.aim=q.back(b.aim);l.power=b.tint*(candela/250);l.size=b.r;l.edge=b.edge;l.full=b.full;l.reach=std::min(77.5,std::sqrt(candela/1.5));s.push_back(l);};
        struct Head {double away;const One* q;const Beam* b;};std::vector<Head> head;const P e=eye();
        for(const One& q:all)for(const Beam& b:q.body->lamp){if(b.flash==4&&b.candela*q.lamp>=30)give(q,b,b.candela*q.lamp);else if(b.candela>=5000&&!q.stands)head.push_back({(q.at-e).size(),&q,&b});}
        // Headlamps: the nearest few to the camera light walls and water. Each fades out softly before the next one would take its place, and all of them from 90 to 150 m, so nothing ever switches. Farther ones are seen as lamps only.
        std::sort(head.begin(),head.end(),[](const Head& a,const Head& b){return a.away!=b.away?a.away<b.away:a.q->seed<b.q->seed;});const double next=head.size()>size_t(heads)?head[size_t(heads)].away:1e9;
        const auto soft=[](double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);};
        for(int i=0;i<heads&&i<int(head.size());++i){const double w=soft((next-head[size_t(i)].away)/(.25*next))*soft((150-head[size_t(i)].away)/60);if(w>.004)give(*head[size_t(i)].q,*head[size_t(i)].b,head[size_t(i)].b->candela*w);}
        return s;}
};
inline std::shared_ptr<const Form> traffic(unsigned,double time){return std::make_shared<Traffic>(time);}
// One craft whose headlamps light the ground and the walls after dark, by the same list as the traffic's.
struct Lit final:Form,glow::Bright {
    std::shared_ptr<const Form> in;std::vector<Beam> lamp;std::vector<civ::glow::Spot> fixed;      // fixed: those of a landing stage
    Lit(std::shared_ptr<const Form> f,std::vector<Beam> b):in(std::move(f)),lamp(std::move(b)){lo=in->lo;hi=in->hi;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{return in->trace(o,d,from,far,pixel,h);}
    bool blocks(P o,P d,double from,double far,double pixel)const override{return in->blocks(o,d,from,far,pixel);}
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const override{return in->veils(o,d,from,far,pixel,out,most);}
    double open(P o,P d,double from,double far)const override{return in->open(o,d,from,far);}
    bool wanders()const override{return true;}
    std::vector<civ::glow::Spot> spots()const override{std::vector<civ::glow::Spot> s;if(!fixed.empty()){const double k=craft::Standing::dusk();if(k>.002){s=fixed;for(auto& l:s)l.power=l.power*k;}}if(!night)return s;for(const Beam& b:lamp)if(b.candela>=800||b.flash==3){civ::glow::Spot l;l.at=b.at;l.aim=b.aim;l.power=b.tint*(b.candela/250);l.size=b.r;l.edge=b.edge;l.full=b.full;l.reach=b.flash==3?14:std::sqrt(b.candela/1.5);s.push_back(l);}return s;}
};
inline std::shared_ptr<const Form> single(unsigned file,double time){const auto body=craft::stand("vault",file);const auto& own=static_cast<const craft::Standing&>(*body);auto q=std::make_shared<Lit>(crewed(file,7000+file,time),beams(own.c));
    if(own.stage){for(const auto& t:own.tubes){civ::glow::Spot l;const P open=t.wide>0?t.open:P{0,-1,0};l.at=(t.a+t.b)*.5+open*.05;l.aim=open;l.power=t.tint*(craft::Standing::candela(t)*.75/250);l.size=.45;l.edge=-.05;l.full=.6;l.reach=13;q->fixed.push_back(l);}
        for(const auto& p:own.c.piece)if(p.kind==craft::Lamp&&p.shape==craft::Exact&&p.s.kind==civ::Cylinder&&p.s.h.y<.12&&p.s.h.x>.03&&p.mid.y<.6){civ::glow::Spot l;const double bright=.2126*p.tint.x+.7152*p.tint.y+.0722*p.tint.z;l.at=p.mid+P{0,.05,0};l.aim={0,-1,0};l.power=p.tint*(30/bright/250);l.size=.06;l.edge=-1;l.full=-.99;l.reach=5;q->fixed.push_back(l);}}      // low lamps at the corners of the deck
    return q;}
// Somebody who waits for a craft: stands, shifts the weight, looks out for it, over to the others, down at the deck. All of it from the time alone.
inline std::shared_ptr<const Form> waiter(unsigned seed,double time){namespace L=civ::life;const auto w=L::grownup(seed,L::street());const double u=time*.17+seed%628*.01,turn=.70*std::sin(u)+.30*std::sin(2.3*u+1),up=1.45+.55*std::max(0.,std::sin(.7*u+2));
    auto s=L::standing(w,{0,0,0},0,seed%3?L::Wait:L::Stroll+9,{float(4*std::sin(turn)),float(up),float(-4*std::cos(turn))},seed);L::settle(w,s);s=L::living(s,w,time,1.f,-1.f);return L::passing(L::Passer(w,s));}
inline Make maker(const std::string& name){return name=="traffic"?&traffic:name=="craft"?&single:name=="waiter"?&waiter:nullptr;}
}}
