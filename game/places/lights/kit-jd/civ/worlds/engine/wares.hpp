#pragma once
// What a shop puts out on the street, by its trade, while it is open. Replaces the fixed groups of the old house kit (HouseKit::wares) and of shop-fronts.hpp.
//   wares::Plan plan; plan.make(fronts, lane);      once, when the town stands; fronts: shops::List::all
//   plan.of[i]: what front i shows; wares::form(plan.of[i]): its body, shared by all fronts with the same choice
// Rules: no equal group twice within 60 m; no two neighbours (14 m) with the same kind of thing; a table at most at one shop in three, counted among any three neighbours; many shops with nothing outside.
// Origin on the street at the front's outer face, x along it, z to the street; nothing deeper than .75 m, the middle .6 m stays clear for whoever goes in.
#include "stall.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <unordered_map>
namespace civcity::wares {
using civ::skin::rnd;
enum Kind {Nothing_,Table,Cart,Mat,Crates,Rail,Bulk,Board,kinds};
struct Ware {int trade=0,kind=0,variant=0;int key()const{return kind?trade*128+kind*16+variant:0;}};
constexpr int variants=8;                                            // bit 0: which side of the door; the rest: another choice of things
// Trades in the order of open_rooms::TRADES. What suits each: up to four kinds, the first ones likelier.
inline const std::array<std::array<int,4>,28>& suits(){static const std::array<std::array<int,4>,28> s={{
    {Cart,Crates,Board,Table},{Crates,Table,Mat,Cart},{Rail,Table,Mat,Rail},{Mat,Bulk,Table,Crates},{Board,Table,Rail,Mat},{Cart,Table,Board,Crates},{Rail,Crates,Bulk,Table},{Mat,Bulk,Crates,Table},{Bulk,Board,Table,Crates},{Rail,Mat,Crates,Board},
    {Bulk,Table,Board,Cart},{Bulk,Mat,Cart,Board},{Rail,Board,Table,Rail},{Board,Mat,Crates,Table},{Bulk,Cart,Mat,Board},{Mat,Bulk,Crates,Table},{Bulk,Mat,Cart,Bulk},{Board,Mat,Board,Board},
    {Table,Board,Bulk,Table},{Table,Board,Table,Bulk},{Cart,Board,Table,Crates},{Table,Board,Table,Board},{Bulk,Cart,Crates,Bulk},{Bulk,Cart,Crates,Bulk},{Bulk,Cart,Bulk,Board},{Bulk,Rail,Mat,Crates},{Crates,Cart,Crates,Bulk},{Crates,Cart,Bulk,Crates}}};return s;}
inline bool on(){static const bool v=[]{const char* q=std::getenv("PERI_CIV_WARES");const char* rooms=std::getenv("PERI_CIV_ROOMS");return !(q&&*q=='0')&&rooms&&*rooms=='1';}();return v;}      // PERI_CIV_WARES=0: the groups as they were
struct Plan {
    std::vector<Ware> of;
    template<class Fronts> void make(const Fronts& all,int lane){      // lane as shops::lane(): 0 market .. 3 poor
        struct At {P p;int i;};of.assign(all.size(),Ware{});std::unordered_map<long long,std::vector<At>> grid;const auto cell=[](P p,int a,int b){return ((long long)std::floor(p.x/60)+a)*1000003+(long long)std::floor(p.z/60)+b;};
        std::vector<int> order(all.size());for(size_t i=0;i<order.size();++i)order[i]=int(i);const auto roll=[&](int i,int k){return rnd(int(all[size_t(i)].seed%99991u),k,1301);};
        std::sort(order.begin(),order.end(),[&](int a,int b){const double p=roll(a,0),q=roll(b,0);return p!=q?p<q:a<b;});
        static constexpr double bare[4]={.22,.34,.48,.55};
        for(int i:order){
            const auto& f=all[size_t(i)];const P at=f.gate;std::vector<At> near_;for(int a=-1;a<2;++a)for(int b=-1;b<2;++b)if(const auto it=grid.find(cell(at,a,b));it!=grid.end())for(const At& q:it->second)if((q.p-at).size()<60)near_.push_back(q);
            std::sort(near_.begin(),near_.end(),[&](const At& a,const At& b){const double p=(a.p-at).size(),q=(b.p-at).size();return p!=q?p<q:a.i<b.i;});
            Ware best;double top=1e9;
            if(!f.empty&&!f.face&&roll(i,1)>=bare[std::clamp(lane,0,3)])for(int n=0;n<4;++n)for(int v=0;v<variants;++v){
                const Ware w{f.trade,suits()[size_t(f.trade)][size_t(n)],v};double cost=.55*n+.9*roll(i,20+n*variants+v);bool no=false;int beside=0;
                for(const At& q:near_){const Ware& o=of[size_t(q.i)];const double d=(q.p-at).size();if(o.kind&&o.key()==w.key())no=true;if(o.kind==w.kind&&o.kind&&d<14)cost+=4;if(o.trade==w.trade&&o.kind==w.kind&&o.kind)cost+=1.5;if(w.kind==Table&&d<24&&beside<4){++beside;if(o.kind==Table)no=true;}}
                if(!no&&cost<top){top=cost;best=w;}}
            if(top>3.6)best=Ware{};                                      // rather nothing than the neighbour's thing again
            best.trade=f.trade;of[size_t(i)]=best;grid[cell(at,0,0)].push_back({at,i});}
        if(const char* n=std::getenv("PERI_CIV_WARES_LIST"))if(std::FILE* g=std::fopen(n,"w")){for(size_t i=0;i<all.size();++i)std::fprintf(g,"%.2f %.2f %.2f %.4f %.4f %d %d %d %d %d %.2f %.2f\n",all[i].gate.x,all[i].gate.y,all[i].gate.z,all[i].gu.x,all[i].gu.z,int(all[i].empty),all[i].face,of[i].trade,of[i].kind,of[i].variant,double(all[i].open),double(all[i].close));std::fclose(g);}
    }
};
inline std::shared_ptr<const Form> form(Ware w){                      // one body per choice, made when first shown
    static std::map<int,std::shared_ptr<const Form>> made;static std::mutex gate;std::lock_guard<std::mutex> hold(gate);auto& f=made[w.key()];if(!f)f=std::make_shared<market::Stall>(market::Stall::Out{w.trade,w.kind,w.variant});return f;}
}
namespace civcity::market {
inline Stall::Stall(Out w):kind(40+w.kind),id(unsigned(w.trade*1301+w.kind*97+w.variant*7919+11)),time(0){
    using namespace civ::goods;using g::Body;namespace o=wares;const int t=w.trade;b.id=id;
    const Body::Skin wood{civ::Timber},iron{civ::Dark},brass{civ::Bronze},copper{civ::Copper};const P dyes[6]={{.055,.14,.13},{.23,.055,.035},{.30,.235,.11},{.05,.075,.17},{.33,.30,.24},{.13,.16,.075}};
    const auto dye=[&](int k){return Body::Skin{civ::Hull,dyes[size_t(r(k)*5.99)]*(.75+.5*r(k+1)),{},.9};};const Body::Skin rope{civ::Hull,{.33,.26,.16},{},.96},leather{civ::Hull,P{.16,.085,.04}*(.7+.7*r(2)),{},.55},paper{civ::Hull,{.50,.46,.37},{},.95},tin{civ::Hull,{.30,.31,.31},{},.4},sawn{civ::Hull,{.44,.32,.18},{},.85};
    const double s=w.variant&1?1:-1,X=s*(.86+.05*(r(3)-.5)),Y=-s*(.98+.06*(r(4)-.5));const int form_=w.variant>>1;
    const auto oval=[&](P c,P h,Body::Skin k,P v=P{0,1,0}){b.add(civ::Oval,c,h,k,v);};const auto drum=[&](P c,double R,double h,Body::Skin k){b.add(civ::Cylinder,c+P{0,h,0},{R,h,R},k);};
    const auto basket=[&](P c,double R,double h){good(Basket,civ::Cylinder,c+P{0,h,0},{R,h,R});};
    const auto coilAt=[&](P c,double R,int n){for(int l=0;l<n;++l){constexpr int N=14;const double q=R*(1-.06*(l%2));P was;for(int i=0;i<=N;++i){const double a=2*M_PI*i/N+.4*l;const P e=c+P{q*std::cos(a),.016+.028*l,q*std::sin(a)};if(i)b.rod(was,e,.0145,rope);was=e;}}};
    const auto bench=[&](double x,double z,double half,double h){b.box({x-half,h-.035,z-.15},{x+half,h,z+.15},wood);for(int e:{-1,1}){b.box({x+e*(half-.12)-.025,-.10,z-.13},{x+e*(half-.12)+.025,h-.035,z-.08},wood);b.box({x+e*(half-.12)-.025,-.10,z+.08},{x+e*(half-.12)+.025,h-.035,z+.13},wood);}};
    // Goods of the trade on a surface y high, from x0 to x1, z0 to z1
    const auto lay=[&](double x0,double x1,double y,double z0,double z1,int k){
        const double L=x1-x0,D=z1-z0;const auto grid=[&](double sx,double sz,auto put){const int n=std::max(1,int(L/sx)),m=std::max(1,int(D/sz));for(int j=0;j<m;++j)for(int i=0;i<n;++i)if(r(k+i*7+j*31)>.14)put(x0+L*(i+.5)/n+.12*sx*(r(k+i+j*13+400)-.5),z0+D*(j+.5)/m+.12*sz*(r(k+i*3+j*17+500)-.5),k+i*5+j*23+600);};
        switch(t){
        case 0:case 20:grid(.25,.17,[&](double x,double z,int q){good(Bread,civ::Oval,{x,y+.05,z},{.10+.02*r(q),.05,.068},{0,1,0},{std::cos(.7*(r(q+1)-.5)),0,std::sin(.7*(r(q+1)-.5))});});break;
        case 1:{const What f=r(k)<.4?Apple:r(k)<.75?Citrus:Plum;const double R=f==Plum?.024:.037;grid(2.15*R,2.15*R,[&](double x,double z,int q){good(f,civ::Oval,{x,y+R,z},{R,R*.95,R},P{r(q)-.5,1.2,r(q+1)-.5}.unit());});break;}
        case 2:case 12:grid(.16,D*.98,[&](double x,double z,int q){b.add(civ::Cylinder,{x,y+.062+.02*r(q),z},{.062+.012*r(q),D*.46,.062+.012*r(q)},dye(q),{0,0,1},{1,0,0});});break;
        case 3:case 14:grid(.24,.24,[&](double x,double z,int q){const double R=.075+.03*r(q),h=.045+.045*r(q+1);const Body::Skin m=r(q+2)<.45?tin:r(q+2)<.7?copper:Body::Skin{civ::Hull,dyes[3],{},.35};drum({x,y,z},R,h,m);if(r(q+3)<.5){oval({x,y+2*h,z},{R*.96,.022,R*.96},m);oval({x,y+2*h+.03,z},{.016,.014,.016},iron);}else b.rod({x+R,y+1.6*h,z},{x+R+.15,y+1.7*h,z},.010,iron);});break;
        case 4:grid(.20,.22,[&](double x,double z,int q){drum({x,y,z},.055,.03,r(q)<.6?brass:tin);oval({x,y+.085,z},{.038,.038,.038},r(q)<.6?brass:tin);oval({x,y+.17,z},{.036,.065,.036},{civ::Hull,{.50,.53,.50},{},.08});});break;
        case 5:grid(.046,D*.9,[&](double x,double z,int q){const double h=.10+.035*r(q);b.box({x-.018,y,z-.075},{x+.018,y+2*h*.95,z+.075},{civ::Hull,dyes[size_t(r(q+1)*5.99)]*(.5+.7*r(q+2)),{},.8});});break;
        case 6:case 26:grid(.34,.105,[&](double x,double z,int q){const P v=P{1,0,.25*(r(q)-.5)};oval({x,y+.030,z},{.030,.14+.03*r(q+1),.045},{civ::Hull,P{.33,.34,.33}*(.7+.5*r(q+2)),{},.32},v);b.add(civ::Box,P{x,y+.030,z}+v.unit()*.165,{.004,.030,.035},{civ::Hull,{.23,.24,.24},{},.45},v);});break;
        case 7:case 15:grid(.21,.21,[&](double x,double z,int q){const double R=.055+.035*r(q),h=.05+.07*r(q+1);good(Jar,r(q+2)<.5?civ::Oval:civ::Cylinder,{x,y+h,z},{R,h,R});});break;
        case 8:case 19:grid(.15,.15,[&](double x,double z,int q){const double h=.05+.035*r(q);drum({x,y,z},.048,h,r(q+1)<.5?tin:dye(q+2));drum({x,y+2*h,z},.050,.008,brass);});break;
        case 9:case 13:grid(.24,.30,[&](double x,double z,int q){for(int e:{-1,1}){const double u=x+e*.052;oval({u,y+.040,z+.055},{.040,.040,.105},leather);b.add(civ::Cylinder,{u,y+.14+.05*r(q),z-.02},{.043,.11+.05*r(q),.048},leather);b.box({u-.040,y,z-.065},{u+.040,y+.016,z+.145},iron);}});break;
        case 10:grid(.30,.30,[&](double x,double z,int q){if(r(q)<.5){b.box({x-.12,y,z-.09},{x+.12,y+.10+.06*r(q+1),z+.09},sawn);b.box({x-.125,y+.11+.06*r(q+1),z-.095},{x+.125,y+.125+.06*r(q+1),z+.095},wood);}else{drum({x,y+.19,z},.12,.012,sawn);for(int e=0;e<3;++e)b.rod({x+.06*std::cos(2.09*e),y+.19,z+.06*std::sin(2.09*e)},{x+.10*std::cos(2.09*e),y,z+.10*std::sin(2.09*e)},.011,sawn);}});break;
        case 11:grid(.17,.34,[&](double x,double z,int q){if(r(q)<.5){b.rod({x,y+.012,z-.15},{x,y+.012,z+.13},.011,wood);b.box({x-.05,y,z+.10},{x+.05,y+.034,z+.145},iron);}else for(int e:{-1,1}){b.rod({x+e*.015,y+.010,z-.14},{x-e*.03,y+.010,z+.03},.008,iron);b.rod({x-e*.03,y+.010,z+.03},{x-e*.004,y+.010,z+.12},.008,iron);}});break;
        case 16:grid(.30,.30,[&](double x,double z,int q){basket({x,y,z},.10+.04*r(q),.05+.06*r(q+1));});break;
        case 17:grid(.42,.30,[&](double x,double z,int){oval({x,y+.05,z},{.13,.045,.10},{civ::Hull,{.21,.085,.03},{},.25});b.box({x+.10,y+.05,z-.018},{x+.36,y+.075,z+.018},iron);oval({x-.01,y+.092,z},{.032,.006,.032},iron);});break;
        case 18:case 21:grid(.30,.26,[&](double x,double z,int q){drum({x,y,z},.075,.028,{civ::Hull,{.52,.50,.44},{},.3});drum({x,y+.05,z},.066,.004,{civ::Hull,t==18?P{.26,.12,.04}:P{.10,.055,.02},{},.12});b.rod({x+.05,y+.055,z},{x+.15,y+.075,z+.05*(r(q)-.5)},.005,brass);});break;
        case 22:grid(.13,D*.98,[&](double x,double z,int q){for(int l=0;l<2;++l)b.add(civ::Cylinder,{x+.03*l,y+.055+.10*l,z},{.050+.01*r(q),D*.45,.050+.01*r(q)},{civ::Bark},{0,0,1},{1,0,0});});break;
        case 25:grid(.34,.34,[&](double x,double z,int q){coilAt({x,y,z},.12+.03*r(q),3);});break;
        default:grid(.32,.28,[&](double x,double z,int q){const double h=.07+.07*r(q);b.box({x-.13,y,z-.11},{x+.13,y+2*h,z+.11},r(q+1)<.6?wood:Body::Skin{civ::Hull,{.36,.27,.15},{},.92});b.rod({x-.132,y+h,z+.112},{x+.132,y+h,z+.112},.005,rope);});}
    };
    switch(w.kind){
    case o::Table:{
        if(t>=18&&t<=21){                                                  // a place to sit: round or square top, two stools or a bench
            const double h=.72,R=.30+.05*r(5);if(form_&1){drum({X,h-.03,.40},R,.015,wood);b.rod({X,0,.40},{X,h-.03,.40},.028,iron);drum({X,-.04,.40},.19,.022,iron);}else{b.box({X-R,h-.035,.40-R},{X+R,h,.40+R},dye(6));for(int e:{-1,1})for(int f:{-1,1})b.rod({X+e*(R-.05),h-.03,.40+f*(R-.05)},{X+e*(R-.02),-.05,.40+f*(R-.02)},.018,wood);}
            for(int e:{-1,1}){const double x=X+e*(R+.20);if(form_>=2&&e<0){bench(x,.38,.14,.45);continue;}drum({x,.43,.38+.08*(r(8+e)-.5)},.15,.016,dye(10+e));for(int k=0;k<3;++k){const double a=2.09*k+r(12+e);b.rod({x+.08*std::cos(a),.44,.38+.08*std::sin(a)},{x+.14*std::cos(a),-.05,.38+.14*std::sin(a)},.012,wood);}}
            lay(X-.20,X+.20,h,.26,.54,700);
        }else{                                                             // trestles and boards; with a cloth, with a step, or bare
            const double h=.66+.12*r(5),D0=.12,D1=.66,W=.50+.05*r(6);b.box({X-W,h-.035,D0},{X+W,h,D1},wood);for(int e:{-1,1})for(int f:{-1,1}){const double x=X+e*(W-.12);b.rod({x,h-.04,(D0+D1)/2},{x,-.08,(D0+D1)/2+f*.22},.019,wood);}b.rod({X-W+.12,.30,.39},{X+W-.12,.30,.39},.014,wood);
            if(form_&1)cloth({X,h-.17,D1+.012},{0,-1,0},{0,0,1},W+.02,.18,0,.6,true,r(7)<.4?civ::Olive:r(7)<.7?civ::Wool:civ::Indigo);
            if(form_>=2){b.box({X-W+.04,h+.10,D0+.02},{X+W-.04,h+.12,D0+.24},wood);for(int e:{-1,1})b.box({X+e*(W-.08)-.012,h,D0+.03},{X+e*(W-.08)+.012,h+.10,D0+.23},wood);lay(X-W+.07,X+W-.07,h+.12,D0+.03,D0+.23,720);lay(X-W+.05,X+W-.05,h,D0+.28,D1-.03,760);}else lay(X-W+.05,X+W-.05,h,D0+.05,D1-.04,740);
            if(r(9)<.5)crate({X-.18,0,.38},.24,.22,.18);}
        break;}
    case o::Cart:{                                                         // handcart: two spoked wheels, legs, two shafts along the wall
        const double h=.56+.08*r(5),W=.48,z0=.14,z1=.62,R=.27+.05*r(6);b.box({X-W,h-.03,z0},{X+W,h,z1},wood);for(double z:{z0,z1})b.box({X-W,h,z-.010},{X+W,h+.11,z+.010},dye(7));for(int e:{-1,1})b.box({X+e*W-.010,h,z0},{X+e*W+.010,h+.11,z1},dye(7));
        const double ax=X+s*.10;for(double z:{z0-.05,z1+.05}){P was;for(int i=0;i<=18;++i){const double a=2*M_PI*i/18;const P c{ax+R*std::cos(a),R+R*std::sin(a),z};if(i)b.rod(was,c,.016,wood);was=c;if(i%3==0&&i<18)b.rod({ax,R,z},c,.010,wood);}b.add(civ::Cylinder,{ax,R,z},{.036,.035,.036},iron,{0,0,1},{1,0,0});}b.rod({ax,R,z0-.05},{ax,R,z1+.05},.014,iron);for(double z:{z0+.06,z1-.06})b.box({ax-.03,R,z-.03},{ax+.03,h-.03,z+.03},wood);
        for(double z:{z0+.04,z1-.04}){b.rod({X-s*W*.6,h-.02,z},{X-s*(W+.42),h+.10,z},.017,wood);b.rod({X-s*(W-.05),h-.03,z},{X-s*(W-.02),-.06,z},.018,wood);}
        lay(X-W+.05,X+W-.05,h,z0+.04,z1-.04,800);if(form_&1){b.rod({X-W+.03,h,z0+.03},{X-W+.03,h+.95,z0+.03},.014,wood);b.rod({X+W-.03,h,z0+.03},{X+W-.03,h+.95,z0+.03},.014,wood);cloth({X,h+.97,z0+.24},{0,-.16,.42},{0,1,.38},W+.06,.25,.03,.6,false,r(8)<.5?civ::Saffron:civ::Cloth);for(int e:{-1,1})b.rod({X+e*(W-.03),h+.95,z0+.03},{X+e*(W-.03),h+.86,z0+.50},.010,wood);}
        break;}
    case o::Mat:{                                                          // a cloth on the ground
        const double W=.52,z0=.12,z1=.70;const Body::Skin m=dye(5);b.box({X-W,-.02,z0},{X+W,.008,z1},m);for(int e:{-1,1})b.box({X+e*(W-.05)-.012,.008,z0},{X+e*(W-.05)+.012,.0095,z1},dye(8));lay(X-W+.09,X+W-.09,.009,z0+.05,z1-.05,840);
        if(form_>=2){b.box({X-s*.20-.18,.02,.08},{X-s*.20+.18,.30,.12},wood);}      // a board to lean things on
        break;}
    case o::Crates:{                                                       // crates with goods, the rear ones raised
        const int n=2+(form_&1);for(int i=0;i<n;++i){const double x=X-.30+.60*i/(n-1.),h=.16+.04*r(20+i);const double w_=n==2?.27:.19;crate({x,0,.52},w_,h,.17);lay(x-w_+.03,x+w_-.03,h-.045,.38,.66,860+90*i);
            crate({x+.02*(r(24+i)-.5),0,.17},w_,.22,.15);crate({x,.225,.17},w_,.15,.15);lay(x-w_+.03,x+w_-.03,.33,.05,.29,1100+90*i);}
        break;}
    case o::Rail:{                                                         // a rail on two posts, or a line: garments, nets, split fish, lanterns
        const double h=1.52+.12*r(5),W=.52;for(int e:{-1,1}){b.rod({X+e*W,-.05,.30},{X+e*W,h,.30},.015,iron);b.rod({X+e*W,.02,.10},{X+e*W,.02,.54},.014,iron);}b.rod({X-W-.04,h,.30},{X+W+.04,h,.30},.013,t==6||t==25?rope:iron);
        if(t==6)for(int i=0;i<8;++i){const double x=X-W+.08+.125*i,l=.13+.05*r(30+i);for(int e:{-1,1})oval({x+e*.018,h-.06-l,.30},{.026,l,.010},{civ::Hull,P{.42,.33,.19}*(.8+.4*r(40+i)),{},.6},P{e*.10,1,0});b.rod({x,h,.30},{x,h-.07,.30},.003,rope);}
        else if(t==4)for(int i=0;i<4;++i){const double x=X-W+.16+.24*i;const Body::Skin m=r(30+i)<.6?brass:tin;b.rod({x,h,.30},{x,h-.12,.30},.004,iron);oval({x,h-.15,.30},{.055,.035,.055},m);oval({x,h-.23,.30},{.045,.055,.045},{civ::Hull,{.50,.53,.50},{},.08});drum({x,h-.32,.30},.052,.018,m);}
        else{const int n=t==25?2:5+(form_&1);for(int i=0;i<n;++i){const double x=X-W+(2*W)*(i+.5)/n,l=t==25?.55:.36+.12*r(30+i),q=t==25?.25:.075+.02*r(36+i);static const int dyes_[6]={civ::Wool,civ::Indigo,civ::Olive,civ::Saffron,civ::Cloth,civ::Wool};cloth({x,h-.03-l,.30+.012*(i%2)},{0,-1,0},t==25?P{0,0,1}:P{1,0,.35*(r(50+i)-.5)},t==25?q:.19,l,0,.7,true,dyes_[size_t(r(44+i)*5.99)]);}}
        break;}
    case o::Bulk:{
        if(t==10){for(int i=0;i<7;++i){const double x=X-.34+.11*i,l=1.5+.75*r(30+i);b.add(civ::Box,{x,l/2-.02,.10+.13*(1-.5)+.01*(i%2)},{.045+.02*r(37+i),l/2,.011},i%3?sawn:wood,P{.03*(r(44+i)-.5),1,-.11},{1,0,0});}for(int e:{-1,1})b.rod({X+e*.30,0,.62},{X+e*.30,.46,.42},.02,wood);}
        else if(t==11){barrel(X,.36,.21,.60);for(int i=0;i<9;++i){const double a=2.4*i,q=.05+.10*r(30+i);b.rod({X+q*std::cos(a),.10,.36+q*std::sin(a)},{X+1.9*q*std::cos(a),1.05+.45*r(40+i),.36+1.4*q*std::sin(a)-.06},.009+.004*r(50+i),iron);}if(form_&1)for(int i=0;i<3;++i){P was;const double R=.20+.05*i;for(int k=0;k<=16;++k){const double a=2*M_PI*k/16;const P c{X+s*.44+.02*i,R+R*std::cos(a),.09+.03*i+.06*(1-std::cos(a))};if(k)b.rod(was,c,.009,iron);was=c;}}}
        else if(t==14){b.box({X-.36,-.02,.14},{X+.36,.10,.62},iron);b.box({X-.24,.10,.20},{X+.24,.52,.56},dye(5));for(int i=0;i<4;++i)drum({X-.17+.113*i,.52,.38},.042,.07,tin);b.add(civ::Cylinder,{X+s*.29,.30,.38},{.17,.028,.17},iron,{1,0,0},{0,1,0});b.rod({X-.24,.24,.60},{X+.24,.24,.60},.022,copper);}
        else if(t==7||t==15)for(int i=0;i<5;++i){const double R=.13+.06*r(30+i),x=X-.40+.20*i,z=.24+.28*(i%2);good(Jar,civ::Oval,{x,R*1.15,z},{R,R*1.2,R});good(Jar,civ::Cylinder,{x,R*2.42,z},{R*.45,R*.16,R*.45});}
        else if(t==16){for(int i=0;i<3;++i){const double x=X-.34+.34*i;const int n=2+int(3*r(30+i));for(int k=0;k<n;++k)basket({x+.02*(r(40+i*5+k)-.5),.15*k,.36},.16-.006*k,.095);}}
        else if(t==22){for(int l=0;l<5;++l)for(int i=0;i<7-l%2;++i)b.add(civ::Cylinder,{X-.45+.145*i+.072*(l%2),.07+.125*l,.36},{.064+.008*(r(30+l*7+i)-.5),.21,.066},{civ::Bark},{0,0,1},{1,0,0});for(int e:{-1,1})b.rod({X+e*.56,-.05,.30},{X+e*.56,.80,.30},.022,wood);}
        else if(t==24){barrel(X-.27,.36,.23,.70);barrel(X+.25,.38,.21,.62);if(form_&1)barrel(X-.02,.66,.15,.44);}
        else if(t==25){for(int i=0;i<3;++i)coilAt({X-.36+.36*i,-.01,.30+.18*(i%2)},.17,4+int(4*r(30+i)));}
        else if(t==6){barrel(X-.22,.36,.21,.62);lay(X-.36,X-.08,.61,.26,.48,900);crate({X+.27,0,.36},.22,.26,.17);}
        else if(t==3){for(int i=0;i<3;++i){const double x=X-.34+.34*i;double y=0;const int n=2+int(2.9*r(30+i));for(int k=0;k<n;++k){const double R=.15-.018*k,h=.06;drum({x,y,.36},R,h,k%2?copper:tin);y+=2*h;}}for(int i=0;i<4;++i)b.rod({X+s*.5,0,.18+.07*i},{X+s*(.56+.02*i),1.32,.05+.02*i},.012,wood);}
        else if(t==18||t==19){bench(X,.32,.48,.44);if(form_&1)basket({X+.2,.44,.32},.12,.07);}
        else{sack(X-.26,.36,.20,.56,60);sack(X+.20,.34,.18,.50,64);if(form_&1)sack(X-.02,.56,.16,.38,68);else crate({X+.02,.0,.60},.20,.20,.13);}
        break;}
    default:{                                                              // Board: two leaves hinged at the top, the trade's picture on the street side; beside it a stool, a pot or a pail
        const double h=.94,x=X;for(int f:{0,1}){const double z=f?.56:.24,lean=f?-.16:.16;b.add(civ::Box,{x,h/2,z+lean*.5},{.27,h/2+.01,.011},f?dye(5):wood,P{0,1,lean/h*1.0},{1,0,0});}
        const double a=-.16/h;Solid& q=b.add(civ::Box,{x,h*.55,.56-.08+.0135-.05*.17},{.235,h*.36,.0012},{civ::Hull,{.5,.47,.4},{},.95},P{0,1,a},{1,0,0});(void)q;sheet.push_back({t,false});thing.resize(b.solid.size(),-1);thing.back()=100+int(sheet.size())-1;
        const double x2=X-s*.46;if(form_==0){drum({x2,.43,.34},.15,.016,wood);for(int k=0;k<3;++k)b.rod({x2+.08*std::cos(2.09*k),.44,.34+.08*std::sin(2.09*k)},{x2+.14*std::cos(2.09*k),-.05,.34+.14*std::sin(2.09*k)},.012,wood);}else if(form_==1)drum({x2,0,.30},.12,.14,tin);else if(form_==2)basket({x2,0,.32},.17,.13);
        break;}
    }
    // Something small on the other side of the door, at half of them
    if(w.kind!=o::Board&&r(11)<.5){const double q=r(12);if(q<.25)basket({Y,0,.28},.16,.12+.05*r(13));else if(q<.45)drum({Y,-.02,.26},.12,.14,tin);else if(q<.65){b.rod({Y,.12,.30},{Y+s*.05,1.35,.04},.011,wood);for(int i=0;i<12;++i)b.rod({Y,.18,.30},{Y+.016*(i-5.5),.005,.33},.004,rope);}else if(q<.85)crate({Y,0,.26},.21,.24,.17);else bench(Y,.24,.24,.42);}
    b.close();thing.resize(b.solid.size(),-1);lo=b.lo;hi=b.hi;for(const Sail& q:sail){const P e=q.q.reach();lo={std::min(lo.x,q.q.c.x-e.x),std::min(lo.y,q.q.c.y-e.y),std::min(lo.z,q.q.c.z-e.z)};hi={std::max(hi.x,q.q.c.x+e.x),std::max(hi.y,q.q.c.y+e.y),std::max(hi.z,q.q.c.z+e.z)};}
}
}
