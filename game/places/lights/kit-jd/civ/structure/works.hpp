#pragma once
// Great works on real ground. First: the inhabited vault from rock wall to rock wall.
// World frame here: x east, z north, y metres above the water under the crossing.
#include "sure.hpp"
#include "cultures.hpp"
#include "footing.hpp"
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
namespace civ {
struct Ground {
    gnd::Patch p;double x0=0,z0=0,y0=0;                          // origin of the world frame within the patch
    explicit Ground(const std::string& f):p(f){}
    static std::unique_ptr<Ground> open(){                       // same order as civ/plan/places.json; a set path must exist, no silent change to another ground
        if(const char* f=std::getenv("PERI_CIV_GROUND")){auto g=std::make_unique<Ground>(f);std::printf("ground %s, %d x %d points, %.1f m apart\n",f,g->p.nx,g->p.ny,g->p.step);return g;}
        for(const char* f:{"ground/city.gnd"}){
            if(std::FILE* q=std::fopen(f,"rb")){std::fclose(q);auto g=std::make_unique<Ground>(f);std::printf("ground %s, %d x %d points, %.1f m apart\n",f,g->p.nx,g->p.ny,g->p.step);return g;}}
        throw std::runtime_error("no ground patch");
    }
    double raw(double x,double z)const{
        const double a=std::clamp(x/p.step+(p.nx-1)*.5,0.,p.nx-1.001),b=std::clamp(z/p.step+(p.ny-1)*.5,0.,p.ny-1.001);const int i=int(a),j=int(b);const double u=a-i,v=b-j;
        return (p.top[p.at(i,j)]*(1-u)+p.top[p.at(i+1,j)]*u)*(1-v)+(p.top[p.at(i,j+1)]*(1-u)+p.top[p.at(i+1,j+1)]*u)*v;
    }
    int kind(double x,double z)const{const int i=std::clamp(int(std::lround((x+x0)/p.step+(p.nx-1)*.5)),0,p.nx-1),j=std::clamp(int(std::lround((z+z0)/p.step+(p.ny-1)*.5)),0,p.ny-1);return p.wet[p.at(i,j)];}
    double at(double x,double z)const{return raw(x+x0,z+z0)-y0;}
    double half()const{return (p.nx-1)*.5*p.step;}
};
// Feet of a vault. The rules are the ones the plan was given.
struct Crossing {P a,b;double span=0,rise=0,endA=0,endB=0,score=1e30,half=0,street=11,dropA=0,dropB=0;P flow;std::function<void(double,double,double,double,double,double,double)> house;bool ok()const{return score<1e29;}};
inline double riseOf(double L){return L>600?.30*L:.24*L;}
inline double deckOf(double L){return riseOf(L)+L/26+8;}         // road level above the feet
inline Crossing seek(const Ground& g,double want){                // frame of the patch: world origin still at its middle
    Crossing best;const auto& p=g.p;const int skip=std::max(1,int(48/p.step));const double lim=g.half()-1400;std::vector<Crossing> row(p.ny);
    #pragma omp parallel for schedule(dynamic,4)
    for(int j=0;j<p.ny;j+=skip)for(int i=0;i<p.nx;i+=skip){
        const double x=p.x(i),z=p.y(j);if(p.wet[p.at(i,j)]!=1||std::abs(x)>lim||std::abs(z)>lim)continue;
        P f{p.flowx[p.at(i,j)],0,p.flowy[p.at(i,j)]};if(f.size()<.05)continue;f=f.unit();bool broad=true;for(int s:{-1,1})broad&=g.p.wet[p.at(std::clamp(i+int(s*std::ceil(9/p.step)),0,p.nx-1),j)]>0;if(!broad)continue;
        const double water=p.top[p.at(i,j)];
        for(int k=-2;k<=2;++k){
            const double t=k*.16;const P d=P{-f.z*sure::cos(t)+f.x*sure::sin(t),0,f.x*sure::cos(t)+f.z*sure::sin(t)}.unit();
            for(double up=24;up<460;up*=1.22){
                auto reach=[&](int s,double level,double from){for(double q=from;q<1500;q+=8)if(g.raw(x+d.x*s*q,z+d.z*s*q)>level)return q;return 1e9;};
                const double A=reach(-1,water+up,0),B=reach(1,water+up,0),L=A+B;if(L<.85*want||L>1.15*want||std::min(A,B)<.2*L)continue;
                const double deck=water+up+deckOf(L),eA=reach(-1,deck,A)-A,eB=reach(1,deck,B)-B;if(std::max(eA,eB)>.8*L)continue;
                auto steep=[&](int s,double q){return (g.raw(x+d.x*s*(q+.08*L),z+d.z*s*(q+.08*L))-water-up)/(.08*L);};const double sl=std::min(steep(-1,A),steep(1,B));if(sl<.46)continue;
                const double score=(eA+eB)/L+3*std::abs(L/want-1)+.6*std::abs(t)+.5*std::abs(A-B)/L+(up<40?.3:0);
                if(score<row[j].score){Crossing c;c.a={x-d.x*A,water+up,z-d.z*A};c.b={x+d.x*B,water+up,z+d.z*B};c.span=L;c.rise=riseOf(L);c.endA=eA;c.endB=eB;c.score=score;c.flow=f;row[j]=c;}
            }
        }
    }
    for(const auto& c:row)if(c.score<best.score)best=c;return best;
}
// One library level more: whole houses, so that a body stores a house and not its walls. Front z = 0, 48 m wide, 36 m deep.
struct Houses {
    static constexpr int kinds=7;static constexpr double tall[kinds]={34,68,128,224,64,120,17},broad[kinds]={48,48,48,48,132,116,56};int part[kinds][3],edge,terrace[2],hang[3],shop[4],flat[7],avenue[2],lane,yard,walk[2],hanger,flight;   // 4, 5: great bodies; 6: low
    Houses(Library& lib,uint64_t seed){
        // Ground floor on the street, 8 m wide, 5.4 m high, front z = 0: what you stand in front of.
        for(int v=0;v<4;++v){
            Build b;const int wall=v==1?Ceramic:Ashlar;b.arch(0,2.9,3.2,5.4,4,2.7,v==2?1.5:3.1,1.7,Kit::Round,wall);const double r=v==2?1.5:3.1;for(int s:{-1,1}){b.box(s>0?r:-4,s>0?4:-r,.45,3.2,.2,5.6,wall);b.box(s>0?r-.06:-4,s>0?4:-r+.06,0,.45,.12,5.6,Ashlar);b.box(s>0?r-.1:-4,s>0?4:-r+.1,3.05,3.22,.05,.5,Lime);}
            b.box(-4,4,5.1,5.4,-.12,.4,Lime);b.box(-4,4,0,5.4,5.3,5.6,Plaster);b.box(-r,r,-.05,.1,.2,5.6,Pave);
            if(v==2){for(int s:{-1,1}){b.box(s>0?.03:-1.5,s>0?1.5:-.03,.1,3.1,1.3,1.38,Timber);b.box(s>0?.14:-1.38,s>0?1.38:-.14,1.7,2.8,1.26,1.32,Timber);b.box(s>0?.14:-1.38,s>0?1.38:-.14,.35,1.5,1.26,1.32,Timber);b.put(Oval,{.16*s,1.35,1.22},{.035,.05,.05},Bronze);}b.box(-1.5,1.5,3.1,3.22,1.2,1.5,Bronze);b.box(-1.5,1.5,3.22,4.8,1.36,1.4,Shopfront);
                for(int s:{-1,1}){b.rod({2.5*s,2.5,.2},{2.5*s,2.5,-.35},.025,Bronze);b.put(Oval,{2.5*s,2.42,-.38},{.12,.2,.12},Lamp);}b.box(-1.7,1.7,0,.16,-.35,.2,Ashlar);}
            else{for(int i=0;i<5;++i)b.box(-3.1+1.55*i-.035,-3.1+1.55*i+.035,.1,4.8,1.5,1.62,v==3?Timber:Bronze);b.box(-3.1,3.1,.1,.75,1.48,1.64,v==3?Timber:Bronze);b.box(-3.1,3.1,3.05,3.13,1.48,1.64,v==3?Timber:Bronze);b.box(-3.1,3.1,.75,4.8,1.54,1.57,Shopfront);
                for(int i=0;i<4;++i)b.box(-2.6+1.4*i,-1.7+1.4*i,.1,1.3+.4*(i%2),2.6,3.3,i%2?Timber:Cloth);b.person(-.8,.1,4.1,Hull);
                if(v!=1){Solid& c=b.put(Box,{0,3.25,-.62},{3.3,.025,1.0},Cloth);const double a=.32;c.v=P{0,sure::cos(a),-sure::sin(a)};c.w=P{0,sure::sin(a),sure::cos(a)};for(int s:{-1,1})b.rod({3.2*s,2.5,.2},{3.2*s,2.93,-1.5},.02,Bronze);b.box(-3.3,3.3,2.7,2.93,-1.58,-1.56,Cloth);}
                if(v==3)for(int i=0;i<2;++i){b.box(-2.4+2.9*i,-1.4+2.9*i,.0,.72,-1.1,-.4,Timber);b.box(-2.5+2.9*i,-1.3+2.9*i,.72,.77,-1.15,-.35,Timber);b.person(-1.+2.9*i,0,-.8,i?Coat:Dark);}}
            shop[v]=lib.f.add(b.take());
        }
        // Storeys above the shops, 8 m wide, 3.6 m high, front z = 0. Each house mixes two of them its own way.
        for(int v=0;v<7;++v){
            Build b;const int wall=v==1||v==5?Plaster:v==3?Ceramic:v==4?Sand:Ashlar;auto window=[&](double x,double half,double y0,double y1,double in){b.box(x-half,x+half,y0,y1,in,in+.05,Pane);b.box(x-half,x+half,y0,y0+.08,in-.06,in,Timber);b.box(x-half,x+half,y1-.08,y1,in-.06,in,Timber);b.box(x-.04,x+.04,y0,y1,in-.06,in,Timber);b.box(x-half,x+half,y0+(y1-y0)*.68,y0+(y1-y0)*.68+.06,in-.05,in,Timber);b.box(x-half-.15,x+half+.15,y0-.14,y0,-.14,in,Lime);};
            auto holes=[&](std::initializer_list<double> xs,double half,double y0,double y1){double at=-4;for(double x:xs){b.box(at,x-half,0,3.6,0,5.6,wall);b.box(x-half,x+half,0,y0,0,5.6,wall);b.box(x-half,x+half,y1,3.6,0,5.6,wall);at=x+half;}b.box(at,4,0,3.6,0,5.6,wall);};
            if(v<2){holes({-2.1,2.1},.75,.75,2.9);for(double x:{-2.1,2.1}){window(x,.75,.75,2.9,.34);if(v)for(int s:{-1,1})b.box(x+(s>0?.78:-1.5),x+(s>0?1.5:-.78),.75,2.9,-.07,0,Timber);else{b.box(x-.9,x+.9,.42,.74,-.42,-.02,Timber);b.bed(x-.85,x+.85,.75,-.38,-.05,.25,2,.6,.9,true);}}}
            else if(v==2||v==3){holes({0},1.5,.1,3.);window(0,1.5,.1,3.,.5);b.box(-3.,3.,-.18,.06,-1.45,0,Lime);for(double x:{-2.4,0.,2.4})b.loft(-.8,-.18,{x,-.15,.12,.15},{x,-.65,.14,.65},Lime);b.place(lib.rail,{-3,.05,-1.4});for(int s:{-1,1})b.box(s*2.98-.04,s*2.98+.04,.06,1.12,-1.4,0,Bronze);
                if(v==2){b.bed(-2.9,-1.2,.5,-1.32,-.85,.4,3,.6,.9,true);b.box(-2.95,-1.15,.06,.5,-1.36,-.8,Timber);b.person(1.2,.06,-.7,Coat);}else{Solid& c=b.put(Box,{0,3.05,-.75},{2.1,.02,.95},Cloth);c.v=P{0,.94,-.34};c.w=P{0,.34,.94};b.box(1.6,2.6,.06,.8,-1.1,-.5,Timber);}}
            else if(v==4){b.box(-4,-2.9,0,3.6,0,5.6,wall);b.box(2.9,4,0,3.6,0,5.6,wall);b.arch(0,2.8,1.9,3.6,2.95,2.8,2.7,1.5,Kit::Round,wall);b.box(-2.9,2.9,0,.12,0,5.6,Pave);b.box(-2.9,2.9,0,3.6,3.2,3.3,Pane);for(int i=0;i<5;++i)b.box(-2.9+1.45*i-.05,-2.9+1.45*i+.05,0,3.6,3.05,3.2,Timber);b.place(lib.rail,{-3,.1,.1});b.person(-1.2,.12,1.1,Hull);b.box(.8,1.8,.12,.85,1.3,2.2,Timber);}   // loggia
            else if(v==5){holes({0},2.05,.3,3.2);b.box(-2.1,2.1,.1,.62,-1.05,.3,Timber);b.box(-2.1,2.1,2.95,3.3,-1.1,.3,Copper);b.box(-2.,2.,.62,2.95,-.98,-.94,Pane);for(int s:{-1,1})b.box(s*2.02-.03,s*2.02+.03,.62,2.95,-.98,.3,Pane);for(int i=0;i<5;++i)b.box(-2.08+1.04*i-.05,-2.08+1.04*i+.05,.62,2.95,-1.05,-.92,Timber);b.box(-2.,2.,.62,2.95,1.6,1.7,Plaster);}   // bay window
            else{holes({-2.4},.6,1.,2.7);window(-2.4,.6,1.,2.7,.34);for(int i=0;i<3;++i)b.rod({1.+.45*i,0,-.12-.05*i},{1.+.45*i,3.6,-.12-.05*i},.07+.03*i,i==1?Copper:Bronze);b.box(3.,3.12,.2,3.4,-1.3,-.05,Cloth);b.rod({3.06,3.45,0},{3.06,3.45,-1.4},.03,Bronze);b.box(-.6,.5,1.5,2.4,-.5,0,Dark);}   // pipes, banner, fan
            flat[v]=lib.f.add(b.take());
        }
        // The street on the deck, 96 m along z, 22 m wide: for feet first. Trams in the middle, stalls, benches, lamps, very few cars.
        {
            Build b;Dice d(seed+5);int folk[4],stall[3],bench,light,tram;
            for(int v=0;v<4;++v){const int coat[6]={Coat,Hull,Dark,Cloth,Plaster,Rust};for(int i=0;i<2+v;++i){const P w=b.at;const double r=.55+.12*v;{const auto q0_=r*sure::cos(i*6.28/(2+v))+d.of(-.2,.2);const auto q1_=r*sure::sin(i*6.28/(2+v))+d.of(-.2,.2);b.person(q0_,0,q1_,coat[int(d.of(0,5.99))]);}b.at=w;}folk[v]=lib.f.add(b.take());}
            for(int v=0;v<3;++v){for(int s:{-1,1})for(int e:{-1,1})b.rod({1.5*s,0,1.1*e},{1.5*s,2.5+.25*(e<0),1.1*e},.035,Timber);Solid& c=b.put(Box,{0,2.68,0},{1.9,.02,1.5},v==1?Cloth:Coat);if(v==2)c.mat=Hull;c.v=P{0,.985,.17};c.w=P{0,-.17,.985};b.box(-1.5,1.5,.35,.95,-.9,.1,Timber);for(int i=0;i<16;++i)b.put(Oval,{-1.35+.18*i,1.02,d.of(-.75,-.05)},{.09,.09,.09},i/4%2?Coat:i/4%3?Leaf:Rust);b.person(.4,0,.7,Cloth);for(int i=0;i<3;++i)b.box(-1.4+i,-.8+i,0,.45,.8,1.2,Timber);b.put(Oval,{-1.2,2.2,-1.1},{.14,.18,.14},Lamp);stall[v]=lib.f.add(b.take());}
            for(int i=0;i<4;++i)b.box(-1.1,1.1,.42,.46,-.25+.13*i,-.15+.13*i,Timber);for(int s:{-1,1})b.box(.85*s-.06,.85*s+.06,0,.42,-.22,.25,Bronze);b.box(-1.1,1.1,.6,.85,.27,.31,Timber);bench=lib.f.add(b.take());
            b.rod({0,0,0},{0,4.4,0},.055,Bronze);b.drum(0,0,0,.5,.13,.13,Bronze);b.rod({-.7,4.3,0},{.7,4.3,0},.03,Bronze);for(int s:{-1,1})b.put(Oval,{.7*s,4.05,0},{.17,.22,.17},Lamp);b.box(.06,.6,2.6,3.9,-.01,.01,Cloth);light=lib.f.add(b.take());
            for(int i=0;i<3;++i){const double a=-15.+10*i;b.box(-1.25,1.25,.35,1.15,a+.25,a+9.75,Rust);b.box(-1.25,1.25,2.75,3.25,a+.25,a+9.75,Plaster);b.box(-1.2,1.2,1.15,2.75,a+.35,a+9.65,Pane);for(int j=0;j<6;++j)b.box(-1.27,1.27,1.15,2.75,a+.25+1.86*j,a+.25+1.86*j+.16,Rust);for(double e:{2.,8.})b.box(-1.,1.,.02,.4,a+e-.9,a+e+.9,Dark);}b.rod({0,3.25,0},{0,4.9,1.2},.03,Dark);tram=lib.f.add(b.take());
            for(int v=0;v<2;++v){
                b.box(-11.5,11.5,-1.5,0,0,96,Pave);for(int s:{-1,1})for(int e:{-1,1})b.box(2.1*s+.72*e-.04,2.1*s+.72*e+.04,0,.025,0,96,Bronze);for(int s:{-1,1})b.box(4.*s-.12,4.*s+.12,0,.1,0,96,Ashlar);
                b.place(tram,{2.1,0,v?24.:60.});if(v)b.place(tram,{-2.1,0,72});b.place(lib.car[v],{5.4,0,v?80.:14.},.05);
                for(int s:{-1,1}){double z=d.of(1,5);while(z<92){const double q=d.of(0,1),x=s*d.of(5.4,8.2);if(q<.34){for(int i=0,m_=1+int(d.of(0,2.99));i<m_&&z<92;++i,z+=4.1){const auto q0_=stall[int(d.of(0,2.999))];b.place(q0_,{x,0,z+1.7},s>0?M_PI/2:-M_PI/2,1,1,1,unsigned(d.next()));}}else if(q<.58){b.place(bench,{x,0,z+1},s>0?-M_PI/2:M_PI/2);z+=3;}else if(q<.8){b.box(x-1.1,x+1.1,0,.55,z,z+3.4,Ashlar);b.bed(x-.95,x+.95,.56,z+.15,z+3.25,1.1,14,.5,.8);z+=4.4;}else z+=d.of(3,7);z+=d.of(.4,3);}
                    for(int i=0;i<6;++i)b.place(light,{4.6*s,0,8+16.*i},M_PI/2);for(int i=0;i<17;++i){const auto q0_=folk[int(d.of(0,3.999))];const P q1_{s*(4.9+5.6*std::sqrt(d.of(0,1))),0,d.of(1,95)};b.place(q0_,q1_,d.of(0,6));}}
                for(int i=0;i<5;++i){const double z=10+19.*i;P was{-11,7.2,z};for(int j=1;j<=6;++j){const double u=j/6.;const P now{-11+22*u,7.2-1.5*4*u*(1-u),z};b.rod(was,now,.015,Dark);if(j<6)b.put(Oval,now-P{0,.2,0},{.15,.19,.15},j%2?Lamp:Coat);was=now;}}
                avenue[v]=lib.f.add(b.take());
            }
            // The narrow street of a small vault, 96 m along z, 10 m wide: no trams, stalls on alternating sides.
            b.box(-5.2,5.2,-1.5,0,0,96,Pave);for(int s:{-1,1})b.box(s*4.1-.1,s*4.1+.1,0,.03,0,96,Ashlar);
            for(int i=0;i<12;++i){const int s=i%2?1:-1;const double z=3+8.*i;const int what=int(d.of(0,3.999));if(what<2){const auto q0_=stall[int(d.of(0,2.999))];b.place(q0_,{s*3.6,0,z},s>0?M_PI/2:-M_PI/2,1,1,1,unsigned(d.next()));}else if(what==2)b.place(bench,{s*4.3,0,z},s>0?-M_PI/2:M_PI/2);else{b.box(s*4.2-.7,s*4.2+.7,0,.55,z-1.6,z+1.6,Ashlar);b.bed(s*4.2-.6,s*4.2+.6,.56,z-1.5,z+1.5,1.1,9,.5,.8);}if(i%2)b.place(light,{-s*4.3,0,z+2},M_PI/2);{const auto q0_=folk[int(d.of(0,3.999))];const P q1_{d.of(-2.2,2.2),0,z+d.of(-2,3)};b.place(q0_,q1_,d.of(0,6));}}
            lane=lib.f.add(b.take());
            // A gap between houses, 16 m wide and 24 m deep, open to the gorge: tree beds, stalls, benches at the parapet, stairs down to the rib.
            b.box(-8,8,-.06,.03,0,24,Pave);b.box(-7.4,-3.4,0,.6,6,16,Ashlar);b.bed(-7.2,-3.6,.61,6.2,15.8,1.3,40,.6,.8);for(int i=0;i<3;++i)b.place(bench,{-5.4+3.4*i,0,2.2},0);for(int i=0;i<2;++i)b.place(stall[i],{6.2,0,9.+4.4*i},M_PI/2);for(int i=0;i<6;++i){const P q0_{d.of(-2.6,4.4),0,d.of(1.5,22)};b.place(folk[i%4],q0_,d.of(0,6));}b.place(light,{4.4,0,20});b.place(light,{-1.5,0,5});yard=lib.f.add(b.take());
            // The walk hung below the rib: platforms of 18 x 12 m with planted edges, stalls and lamps above and below; flights of 12 m between them, one metre high here.
            for(int v=0;v<2;++v){b.box(-9,9,-.7,0,-6,6,Timber);for(int i=0;i<4;++i)b.box(-7.5+5*i-.25,-7.5+5*i+.25,-1.5,-.7,-6.3,6.3,Bronze);for(int s:{-1,1}){b.box(-9,9,0,.75,s>0?5.:-6.,s>0?6.:-5.,Timber);b.bed(-8.8,8.8,.76,s>0?5.1:-5.9,s>0?5.9:-5.1,.7,9,.7,.8,true,true);for(int i=0;i<3;++i)b.put(Oval,{-6.+6*i,-1.9,4.*s},{.3,.38,.3},Lamp);}
                b.place(light,{-5,0,3.4});b.place(light,{5,0,-3.4});b.place(stall[v],{v?-3.:3.,0,-2.6},0);b.place(bench,{v?4.:-4.,0,3.6},M_PI);for(int i=0;i<4;++i){const P q0_{d.of(-7,7),0,d.of(-.8,2.4)};b.place(folk[(i+v)%4],q0_,d.of(0,6));}walk[v]=lib.f.add(b.take());}
            for(int i:{-1,1})for(int s:{-1,1})b.rod({8.6*i,0,5.*s},{8.6*i,1,5.*s},.14,Bronze);hanger=lib.f.add(b.take());
            for(int i=0;i<24;++i)b.box(-6+.5*i,-5.5+.5*i,i/24.-.12,(i+1)/24.,-2.5,2.5,Timber);flight=lib.f.add(b.take());
        }
        for(int k=0;k<kinds;++k)for(int v=0;v<3;++v){
            Build b;Dice d(seed*97+k*13+v);Monolith m{lib,b,d};double x0=0,x1=broad[k],z0=0,z1=36,y=0;const int n=k<4?k+1:k<6?k-2:1;
            for(int i=0;i<n;++i){
                const double h=std::round(tall[k]*(i+1<n?d.of(.75,1.25)/n:1)/4)*4,top=i+1<n?y+h:tall[k];
                if(k&&i==(v+1)%n&&top-y>26){                       // an open floor: thick piers with arches, a shaded hall behind
                    const double q=y+d.of(14,20),w=(x1-x0)/3;for(int a=0;a<3;++a)b.arch(x0+w*(a+.5),(z0+z1)/2,y+6,q,w/2,(z1-z0)/2,w/2-2.2,q-y-8,Kit::Round,Sand);
                    for(int a=0;a<4;++a)b.box(std::max(x0,x0+w*a-2.2),std::min(x1,x0+w*a+2.2),y,y+6,z0,z1,Sand);b.place(lib.crowd,{(x0+x1)/2,y,z0+4});y=q;
                }
                // Four faces: the back one looks onto the street. At its foot a row of shops and doors.
                m.mat=k==0||k==6?(v==0?Plaster:v==1?Ashlar:Sand):k==5||v==1?Lime:Sand;const double from=y,T=5.6;m.block(x0,x1,y,top,z0,z1-T);b.box(x0,x1,top-.6,top,z1-T,z1,Pave);b.box(x0,x1,top,top+1.1,z1-.5,z1,m.mat);
                double up=from;if(from==0){up=5.4;const int bays=std::max(1,int(std::lround((x1-x0)/8)));const double q=(x1-x0)/bays;for(int a=0;a<bays;++a){const auto q0_=shop[int(d.of(0,3.999))];b.place(q0_,{x0+q*(a+.5),0,z1},M_PI,q/8,1,1,unsigned(d.next()));}
                    // At least three storeys of windows, balconies, bays and loggias, in columns; a cornice closes them.
                    const int rows=std::max(1,int(std::min(top-up,k>1?14.6:11.2)/3.6)),one=int(d.of(0,6.999)),two=(one+1+int(d.of(0,5.999)))%7;for(int j=0;j<rows;++j)for(int a=0;a<bays;++a){const auto q0_=flat[d.odds(.12)?int(d.of(0,6.999)):(a+(v&1)*j)%3==0?two:one];b.place(q0_,{x0+q*(a+.5),up+3.6*j,z1},M_PI,q/8,1,1,unsigned(d.next()));}
                    up+=3.6*rows;b.box(x0,x1,up,up+.5,z1-T,z1+.45,Lime);up+=.5;}
                if(top-up>2)m.wallAt(x1,z1,M_PI,x1-x0,up,top,T,[](double,double){return false;});y=top;if(i+1<n){const double s=k<4?d.of(7,15):d.of(24,44);((i+v)%2?x0:x1)+=((i+v)%2?s:-s);z0+=d.of(2,8);if(x1-x0<17)break;}
            }
            part[k][v]=lib.f.add(b.take());
        }
        Build b;                                                  // 96 m of the deck's edge: cornice on brackets, wall, railing, people
        b.box(-48,48,-3.4,0,-2.6,3,Sand);b.box(-48,48,0,.55,-2.4,-2,Sand);for(int i=0;i<16;++i){b.place(lib.rail,{-48.+6*i,.5,-2.25});b.loft(-7,-3.4,{-45.+6*i,.2,.55,.3},{-45.+6*i,-1,.7,1.6},Sand);}
        for(int i=0;i<3;++i)b.place(lib.crowd,{-34.+33*i,0,-.4});edge=lib.f.add(b.take());
        // A retaining wall, 48 m long and 24 m high, front z = 0: vaulted rooms or buttresses, stairs in a recess, a deep bed on top.
        for(int v=0;v<2;++v){
            if(v)for(int i=0;i<3;++i)b.place(lib.hall,{8.+16*i,0,1.5},0,1,.92,1,unsigned(i));
            else{b.box(0,30,0,22,2.5,14,Ashlar);b.box(37,48,0,22,2.5,14,Ashlar);b.box(30,37,0,22,9,14,Ashlar);for(int i=0;i<4;++i)b.loft(0,19,{3.+8*i,1.6,1.3,1.9},{3.+8*i,2.7,1,.5},Ashlar);b.place(lib.stairs,{33.5,0,8.9},0,.62,22./48,1);}
            b.box(0,48,22,23,.4,14,Sand);for(int i=0;i<8;++i)b.place(lib.rail,{6.*i,23,.6});b.box(0,48,23,23.8,3.6,4,Ashlar);b.bed(0,48,23.7,4,12.5,1.4,40,.6,.5,true,true);terrace[v]=lib.f.add(b.take());
        }
        // Houses hung below a vault, from y = 0 downwards, on two shafts with lifts. Windows on all four sides, a deck beneath.
        for(int v=0;v<3;++v){
            Dice d(seed*31+v);Monolith m{lib,b,d};const double h=v==0?24:v==1?40:60,w=v==1?32:24;auto shut=[](double,double){return false;};double y=-14;
            for(int e:{-1,1})b.box(e*w*.28-2.2,e*w*.28+2.2,-14.5,6,-2.4,2.4,Sand);
            for(int i=0;i<1+v;++i){const double q=w*(1-.2*i)/2,t=h/(1+v);b.box(-q+4,q-4,y-t,y,-q+4,q-4,Sand);m.wallAt(-q,-q,0,2*q,y-t,y,5.6,shut);m.wallAt(-q,q,M_PI/2,2*q,y-t,y,5.6,shut);m.wallAt(q,-q,-M_PI/2,2*q,y-t,y,5.6,shut);m.wallAt(q,q,M_PI,2*q,y-t,y,5.6,shut);b.box(-q-.6,q+.6,y-t-.5,y-t,-q-.6,q+.6,Sand);if(!i){b.box(-q,q,y,y+.8,-q,q,Sand);b.bed(-q+1,q-1,y+.9,-q+1,-3.5,.5,10,.4,.6,true);}y-=t;}
            hang[v]=lib.f.add(b.take());
        }
    }
    void put(Build& b,Dice& d,double x,double y,double z,double wide,double deep,double h,double spin)const{
        int k=-1;double miss=1e9;for(int i=0;i<kinds;++i){const double e=std::abs(sure::log(h/tall[i]))+1.6*std::abs(sure::log(wide/broad[i]))+(.86*tall[i]>1.15*h?5:0);if(e<miss)miss=e,k=i;}const double s=std::clamp(h/tall[k],.86,1.16);
        const P o=spin?P{wide/2,0,0}:P{-wide/2,0,0};{const auto q0_=part[k][int(d.of(0,2.999))];b.place(q0_,{x+o.x,y,z},spin,wide/broad[k],s,deep/36,unsigned(d.next()));}
    }
};
struct Account {int ribs=0,piers=0,houses=0,hung=0;double deepest=0,off=0,offAt=0,stress=0,weight=0,push=0;P eye,aim;std::vector<Foot> feet;};
// The vault. Frame while building: origin midway between the feet at their level, x from A to B, z across.
inline Account vault(Build& b,Library& lib,const Houses& hs,const Ground& g,const Crossing& c,uint64_t seed){
    Dice d(seed);Account n;const double L=c.span,f=c.rise,Z=c.half>0?c.half:L/28+14,tc=L/26,tf=L/14,road2=c.street;const P mid=(c.a+c.b)*.5,dir=(c.b-c.a).unit();b.at=mid;b.yaw=sure::atan2(-dir.z,dir.x);
    auto ground=[&](double x,double z){const P q=mid+b.turn({x,0,z});return g.at(q.x,q.z)-mid.y;};
    // Underside: circle through both feet and the crown. Top side: circle through the crown + tc and tf square to the curve at the feet.
    const double Ri=(L*L/4+f*f)/(2*f),ci=f-Ri,Fx=L/2*(1+tf/Ri),Fy=-ci*tf/Ri,top=f+tc,co=(Fx*Fx+Fy*Fy-top*top)/(2*(Fy-top)),Ro=top-co;
    auto back=[&](double x){return co+std::sqrt(std::max(0.,Ro*Ro-x*x));};
    auto band=[&](double z,double wide,double in,double out){      // one exact solid from rock to rock: ring part between two circles
        const double low=-L/14,hx=Fx+L/16,hy=(top-low)/2,cy=(top+low)/2;Solid& q=b.put(Arch,{0,cy,z},{hx,hy,wide},Ashlar);
        const double v[8]={0,(ci-cy)/hy,(Ri+in)/hx,(Ri+in)/hy,0,(co-cy)/hy,(Ro-out)/hx,(Ro-out)/hy};std::copy(v,v+8,q.s);++n.ribs;
    };
    auto stand=[&](double x,double z,double hx,double hz,double under,double top_,const char* what){const P q=mid+b.turn({x,0,z});Foot e;e.name=std::string(what)+std::to_string(n.feet.size());e.x=q.x+g.x0;e.z=q.z+g.z0;e.ax=dir.x;e.az=dir.z;e.hx=hx;e.hz=hz;e.under=under+mid.y+g.y0;e.top=top_+mid.y+g.y0;n.feet.push_back(e);};
    // Weights go into bins along the span, for the pressure line at the end. Tonnes.
    constexpr int bins=240;std::vector<double> load(bins,0.);auto weigh=[&](double a,double e,double t){for(int i=0;i<bins;++i){const double p=-L/2+L*i/bins,q=p+L/bins,o=std::min(e,q)-std::max(a,p);if(o>0)load[i]+=t*o/(e-a);}};
    const double wr=.31*Z,slit=3+.05*Z;for(int s:{-1,1}){band(s*(Z-wr),wr,0,0);const double in=(Z-2*wr+1-slit)/2;band(s*(slit+in),in,tc*.42,tc*.12);}   // two ribs, thinner vaults set back between them, a slit of light in the middle
    const int ties=int(L/2/Ri*1.02*Ri/std::max(9.,L/70));for(int i=-ties;i<=ties;++i){                // cross ribs: coffers from below
        const double a=sure::asin(L/2/Ri)*i/(ties+.5),r=Ri+tc*.3;Solid& q=b.put(Box,{r*sure::sin(a),ci+r*sure::cos(a),0},{std::max(.8,L/520),tc*.24,Z-2*wr+1},Sand);q.u=b.turn({sure::cos(a),-sure::sin(a),0});q.v=b.turn({sure::sin(a),sure::cos(a),0});q.w=b.turn({0,0,1});
    }
    // Deck and the arcades that carry it. Piers stand on the arch or, past its feet, in the ground.
    const double road=top+8,under=road-5,x0=-L/2-c.endA-20,x1=L/2+c.endB+20;const int m=std::max(3,int(std::lround(L/2/std::clamp(L/15,22.,84.))));const double sp=L/2/m,pw=sp*.17,leg=.17*Z,gap=Z-2*leg,r=(sp-pw)/2,rise=std::min(r*1.02,sp*.5);
    const int i0=int(std::floor(x0/sp)),i1=int(std::ceil(x1/sp));b.box(i0*sp,i1*sp,under,road-.05,-Z,Z,Sand);const double line=under-rise-sp*.06;
    auto foot=[&](double x){double y=1e9;const bool on=std::abs(x)+pw<Fx;if(on)return std::min(back(x-pw),back(x+pw))-2.5;for(double u=-1.6;u<=1.61;u+=.2)for(double z=-1.15;z<=1.151;z+=.05)y=std::min(y,ground(x+u*pw,z*Z)-3);return y;};
    auto high=[&](double x){return std::max(std::abs(x)<Fx?back(x):-1e9,ground(x,0));};
    for(int i=i0;i<i1;++i){
        const double x=(i+.5)*sp,low=std::max(high(i*sp),high((i+1)*sp));if(std::min(ground(i*sp,0),ground((i+1)*sp,0))>under)continue;
        if(low>line-3){const double y=std::min({high(i*sp),high((i+1)*sp),under-1})-4;b.box(i*sp,(i+1)*sp,y,under,-Z+1.5,Z-1.5,Sand);}   // near the crown: closed
        else b.arch(x,0,line,under,sp/2,Z-.6,r,rise,Kit::Round,Sand);
    }
    // Slender legs on both sides, tied by wide arches; at the first tie a second street runs through all of it in full light.
    const double stage=std::max(46.,2.6*gap),mid2=line-stage;auto tied=[&](double x){return foot(x)<mid2-gap*1.5;};
    const auto inRock=[&](double x,int s){return std::abs(x)+pw>=Fx&&ground(x,s*(Z-leg))>line-2;};   // each leg for itself: a slope may bury only one
    for(int i=i0;i<=i1;++i){
        const double x=i*sp,y=foot(x);weigh(x-sp/2,x+sp/2,.6*(sp*Z*2*5*2.4+sp*Z*2*rise*.35*2.4));if(y>line-2||(std::abs(x)+pw>=Fx&&std::min({ground(x,0),ground(x,Z-leg),ground(x,leg-Z)})>line-2))continue;const double h=line-y,w=pw/2*(1+h/520);++n.piers;n.deepest=std::max(n.deepest,h);weigh(x-pw,x+pw,.6*4*w*2*leg*h*2.4);     // hollow: rooms and lifts inside
        if(std::abs(x)+pw>=Fx)for(int s:{-1,1})if(!inRock(x,s))stand(x,s*(Z-leg),w,leg*(1+h/900),y,line,"pier");
        for(int s:{-1,1})if(!inRock(x,s))b.loft(y,line,{x,s*(Z-leg),w,leg*(1+h/900)},{x,s*(Z-leg),pw/2,leg},Sand);
        for(double q=line;q>y+gap*1.5;q-=stage)b.arch(x,0,q-gap-3,q,gap+1,pw*.42,gap-1.6,gap,Kit::Round,Sand,M_PI/2);
        if(i<i1&&tied(x)&&tied(x+sp)&&gap>10.5){b.place(lib.span,{x,mid2+1,0},M_PI/2,1,1,sp/96,unsigned(i+300));weigh(x,x+sp,sp*20*3*2.4);}
    }
    // People live on the back of the arch too, but low and only here and there: the arcades stay open. Beds hang over the rib's edge.
    for(int i=i0;i<i1;++i)for(int s:{-1,1}){
        const double a=i*sp+pw/2+1,e=(i+1)*sp-pw/2-1,x=(a+e)/2;if(std::abs(x)>L/2-sp*.4||e-a<11)continue;const double low=std::min(back(a),back(e)),base=std::max(back(a),back(e)),room=line-base-6;if(room<8)continue;
        const double z0=s*Z*.98,z1=s*(Z*.98-Z*.46);b.box(a,e,low-3,base,std::min(z0,z1),std::max(z0,z1),Ashlar);const double ze=s*(Z*.98-5.5);
        const bool lives=room>40&&d.odds(.36);b.bed(a+.5,e-.5,base+.05,std::min(z0,ze),std::max(z0,ze),1.2,room,.5,.3,true,true);
        if(lives){const double h=std::min(room*.42,40.);hs.put(b,d,x,base,s*(Z*.98-6),e-a,Z*.40,std::max(15.,h),s>0?M_PI:0);++n.houses;weigh(a,e,(e-a)*Z*.4*h*.4);}
    }
    // Hung below the crown, in groups of unequal length, between the ribs: houses on lift shafts.
    for(int g_=0;g_<std::max(2,int(L/210));++g_){
        const double c=d.of(-.30,.30)*L;for(int i=0,m_=1+int(d.of(0,2.99));i<m_;++i){const double x=c+(i-m_*.5)*d.of(34,46),z=d.of(-.5,.5)*(Z-2*wr-13);const int v=std::min(L>800?2:1,int(d.of(0,2.99)));if(std::abs(x)>.36*L||Z-2*wr<12)continue;
            bool clear=true;for(const auto& q:b.copies)for(int k:hs.hang)if(q.part==k&&(q.at-mid-b.turn({x,q.at.y-mid.y,z})).size()<36)clear=false;if(!clear||std::abs(x)<30)continue;
            b.place(hs.hang[v],{x,ci+std::sqrt(std::max(0.,(Ri+tc*.42)*(Ri+tc*.42)-x*x)),z},0,1,1,1,unsigned(d.next()));++n.hung;weigh(x-14,x+14,24.*24*(24+18*v)*.4);}
    }
    // A public walk under both ribs, stepped with the curve, a lift from the garden above and a bridge across under the crown.
    if(L>500){const double zw=Z-9;const int half=int(.13*L/30);auto level=[&](int i){const double x=30.*i;return ci+std::sqrt(Ri*Ri-(std::abs(x)+9)*(std::abs(x)+9))-9;};
        for(int s:{-1,1}){for(int i=-half;i<=half;++i){const double x=30.*i,y=level(i);b.place(hs.walk[(i+half)%2],{x,y,s*zw},s>0?0:M_PI,1,1,1,unsigned(d.next()));b.place(hs.hanger,{x,y,s*zw},0,1,ci+std::sqrt(Ri*Ri-x*x)+1.5-y,1);weigh(x-9,x+9,190);
                if(i<half){const double e=level(i+1);b.place(hs.flight,{x+15,std::min(y,e),s*zw},e>y?0:M_PI,1,std::max(.3,std::abs(e-y)),1);}}
            b.box(-2.6,2.6,level(0),road+4.6,std::min(s*(zw+1.2),s*(zw+5.8)),std::max(s*(zw+1.2),s*(zw+5.8)),Ashlar);b.box(-1.3,1.3,road,road+3,std::min(s*(zw+1.),s*(zw+1.3)),std::max(s*(zw+1.),s*(zw+1.3)),Lamp);b.box(-1.3,1.3,level(0),level(0)+3,std::min(s*(zw+1.),s*(zw+1.3)),std::max(s*(zw+1.),s*(zw+1.3)),Lamp);}
        b.box(-3,3,level(0)-.7,level(0),-zw+6,zw-6,Timber);for(int s:{-1,1})b.box(s*2.9-.08,s*2.9+.08,level(0),level(0)+1.1,-zw+6,zw-6,Bronze);}
    // Abutments grow out of the slope: unequal terraces with retaining walls, vaulted rooms, stairs and deep beds; the thrust goes into a block behind them.
    for(int s:{-1,1}){
        const double drop=s<0?c.dropA:c.dropB;if(drop>1){                 // uneven feet: tiers of 6 m built into the rock, a row of rooms in each, stairs before them
            const int tiers=int(std::ceil(drop/6));for(int k=0;k<tiers;++k){const double top_=-6.*k,face=L/2-3-5.*k,zz=std::max(12.,Z+3+2.*k),back_=L/2+L/10;double low=top_-6;const bool last=k+1==tiers;
                if(last)for(double z=-zz;z<=zz;z+=4)for(double x=face-1;x<face+9;x+=3)low=std::min(low,ground(s*x,z)-3);
                b.box(std::min(s*(face+5.6),s*back_),std::max(s*(face+5.6),s*back_),low,top_,-zz,zz,Ashlar);b.box(std::min(s*(face-.3),s*(face+5.6)),std::max(s*(face-.3),s*(face+5.6)),top_-.6,top_,-zz,zz,Lime);int rows=0;if(last){double rock=-1e9;for(double z=-zz;z<=zz;z+=4)rock=std::max(rock,ground(s*(face-.5),z));rows=int(std::clamp((top_-6-rock-1)/3.6,0.,12.));}
                b.box(std::min(s*face,s*(face+5.6)),std::max(s*face,s*(face+5.6)),low,top_-6-3.6*rows,-zz,zz,Ashlar);
                {const int n_=std::max(1,int(std::lround(2*zz/8)));for(int j=0;j<rows;++j)for(int i=0;i<n_;++i)b.place(hs.flat[(i*3+j)%7==0?6:(i+j*2)%5==0?4:(i+j)%3?0:1],{s*face,top_-6-3.6*(j+1),-zz+2*zz*(i+.5)/n_},s*M_PI/2,2*zz/n_/8,1,1,unsigned(d.next()));}
                if(last&&zz>12){const double z=zz-9,g_=std::min(ground(s*(face-5),z),ground(s*(face-5),z-6)),up=top_-6-g_;if(up>2&&up<40){const int n_=std::max(1,int(std::ceil(up/7)));for(int j=0;j<n_;++j){const double e=j%2?-1:1;b.place(hs.flight,{s*(face-5-(j%2)*2.2),g_+up*j/n_,z-3},e*M_PI/2,1,up/n_,.42);b.box(std::min(s*(face-8.4),s*(face-3.8)),std::max(s*(face-8.4),s*(face-3.8)),g_+up*(j+1)/n_-.3,g_+up*(j+1)/n_,z-3-e*8.4,z-3-e*6,Lime);b.box(std::min(s*(face-6.4),s*(face-5.6)),std::max(s*(face-6.4),s*(face-5.6)),g_-2,g_+up*(j+1)/n_-.3,z-3-e*7.6,z-3-e*6.8,Ashlar);}}}
                const int bays=std::max(1,int(std::lround(2*zz/8)));for(int i=0;i<bays;++i){const auto q0_=hs.shop[int(d.of(0,3.999))];b.place(q0_,{s*face,top_-6,-zz+2*zz*(i+.5)/bays},s*M_PI/2,2*zz/bays/8,1,1,unsigned(d.next()));}
                b.box(std::min(s*(face-.3),s*face),std::max(s*(face-.3),s*face),top_,top_+1.05,-zz,zz,Lime);
                if(!last){b.box(std::min(s*(face-5),s*face),std::max(s*(face-5),s*face),top_-6.6,top_-6,-zz-2,zz+2,Pave);const int e=k%2?1:-1;b.place(hs.flight,{s*(face-2.4),top_-6,e*(zz-8)},M_PI/2,1,6,.8);}
                else{stand(s*(face+3),0,4,zz,low,top_,"lower");b.box(std::min(s*(face-3.6),s*face),std::max(s*(face-3.6),s*face),top_-6.7,top_-6,-zz,zz,Pave);for(double z=-zz+2;z<zz;z+=4)b.loft(top_-8.6,top_-6.7,{s*(face-.3),z,.3,.35},{s*(face-1.7),z,1.7,.35},Ashlar);for(int e:{-1,1})b.box(std::min(s*(face-3.6),s*(face-3.3)),std::max(s*(face-3.6),s*(face-3.3)),top_-6,top_-4.95,e>0?7:-zz,e>0?zz:-7,Lime);b.box(std::min(s*(face-11),s*face),std::max(s*(face-11),s*face),top_-7,top_-6,-7,7,Timber);for(int i:{-1,1})b.loft(std::min(low,ground(s*(face-9),i*5.5)-2),top_-7,{s*(face-9),i*5.5,.8,.8},{s*(face-9),i*5.5,.6,.6},Ashlar);if(L>120)b.place(lib.shuttle,{s*(face-18),top_-5,0},M_PI/2);}}   // landing stage
        }
        b.loft(-L/9-drop,Fy+L/50,{s*(L/2+L/22),0,L/18,Z+L/60},{s*(L/2+L/22),0,L/16,Z+L/90},Ashlar);stand(s*(L/2+L/22),0,L/18,Z+L/60,-L/9-drop,Fy+L/50,"abutment");
        const int steps=int(std::clamp((road-Fy)/23.,4.,9.));for(int k=0;k<steps;++k){
            const double y=Fy-20+23.*k,push_=L/2+L/70+k*std::max(9.,L/90.);for(int e:{-1,1}){                    // both flanks of the vault, along the slope
                double z=Z+2+d.of(0,6);const int many=int(d.of(1,2.4+L/420));for(int i=0;i<many;++i){
                    // Walk into the slope until this wall's foot stands on rock.
                    double x=push_;const double zc=e*(z+24);while(x<push_+.35*L&&ground(s*x,zc)<y+3)x+=4;if(x>=push_+.35*L||ground(s*x,zc)>y+22){z+=48;continue;}
                    bool dry=true;for(double t=-32;t<=32;t+=8)for(double r_:{-14.,-7.,0.,7.}){const P q_=mid+b.turn({s*(x+r_),0,zc+t});dry&=!g.kind(q_.x,q_.z);}if(!dry){z+=48;continue;}const double turn_=s>0?M_PI/2:-M_PI/2;const P o=s>0?P{x-9,0,zc+24}:P{-x+9,0,zc-24};{const auto q0_=hs.terrace[d.odds(.5)];b.place(q0_,{o.x,y,o.z},turn_,1,1,1,unsigned(d.next()));}
                    double low=1e9;for(double t:{-24.,0.,24.})low=std::min(low,ground(s*(x-9),zc+t));if(low<y)b.box(std::min(s*(x-7),s*(x+5)),std::max(s*(x-7),s*(x+5)),low-4,y,zc-24,zc+24,Ashlar);stand(s*(x-1),zc,6,24,std::min(y,low-4),y+23,"terrace");
                    z+=48+(d.odds(.3)?d.of(4,16):0);
                }
            }
        }
        // Where the road reaches the rock it goes on in a tunnel.
        const double x=s>0?x1:x0;const double tunnel=std::min(road2+1,Z*.7);b.arch(x+s*6,0,road-1,road+2*tunnel+10,Z*.8,9,tunnel,tunnel*1.4,Kit::Round,Ashlar,M_PI/2);b.box(x+s*6-2,x+s*6+2,road-1,road+1.6*tunnel,-tunnel-.5,tunnel+.5,Dark);
    }
    // Road, edges and the city on the deck: low over the crown, high over the feet, with squares left open.
    const int streets=int(std::ceil((x1-x0)/96));for(int i=0;i<streets;++i){const double w=(x1-x0)/streets,x=x0+w*i;b.place(road2>9?hs.avenue[i%2]:hs.lane,{x,road,0},M_PI/2,road2>9?1:road2/5,1,w/96,unsigned(i));for(int s:{-1,1})b.place(hs.edge,{x+w/2,road,s*Z},s>0?M_PI:0,w/96,1,1,unsigned(i*2+s+5));}
    // The city follows the road. It is dense where people arrive (both abutments) and where lifts and stairs cross; at the crown
    // lies a garden, and between them one gap with a view. Many low houses, a few great bodies, very few towers.
    std::vector<std::array<double,2>> cross;for(int s:{-1,1})cross.push_back({s*L*.5,1.});cross.push_back({d.of(-.30,-.20)*L,.6});cross.push_back({d.of(.18,.32)*L,.5});
    for(double e:{x0*.5-L*.25,x1*.5+L*.25})if(std::abs(e)>L*.62)cross.push_back({e,.55});
    auto dense=[&](double x){double v=.12;for(const auto& q:cross)v=std::max(v,q[1]*sure::exp(-sure::pow((x-q[0])/(.085*L+18),2)));return v;};
    const double garden=std::max(24.,.055*L),view=[&]{const auto q0_=(d.odds(.5)?1:-1)*L;return q0_*d.of(.36,.40);}();
    for(int s:{-1,1})for(double u=-garden+3;u<garden-10;){if(std::abs(u)<7){u=7;continue;}const double e=std::min(u<0?-7.:garden-3,u+d.of(14,40));b.box(u-.4,e+.4,road,road+.8,std::min(s*(road2+2.6),s*(Z-5)),std::max(s*(road2+2.6),s*(Z-5)),Ashlar);b.bed(u,e,road+.82,std::min(s*(road2+3),s*(Z-5.4)),std::max(s*(road2+3),s*(Z-5.4)),1.6,60,.7,.9);weigh(u,e,(e-u)*(Z-19)*1.6*1.9);u=e+4;}
    std::vector<double> towers;for(size_t i=0;i<cross.size();++i)if(cross[i][1]>.52&&(!c.house||towers.size()<(L>250?2:0)))towers.push_back(cross[i][0]+d.of(-.03,.03)*L);
    for(int s:{-1,1})for(double x=x0+d.of(4,20);x<x1-20;){
        const double here=dense(x),deep_=Z-1-road2,in=d.of(3,6);double wide=d.odds(.10+.35*here)?d.of(90,135):d.of(24,62),h;wide=std::min(wide,x1-x-2);if(wide<16)break;bool tower=false;const double cx=x+wide/2;
        if(std::abs(cx)<garden+wide/2){x=std::max(x+4,garden);continue;}if(std::abs(cx-view)<.03*L+wide/2){x=std::max(x+4,view+.03*L);continue;}if(ground(cx,s*Z*.6)>road+4){x+=wide;continue;}
        if(d.odds((c.house?.09:.17)*(1-here)-.01)){const double w=d.of(15,19);b.place(hs.yard,{x+w/2,road,s*(Z-2)},s>0?M_PI:0,w/16,1,(Z-2-road2)/24,unsigned(d.next()));x+=w;continue;}   // squares open to the gorge, more of them where it is quiet
        h=(wide>80?1.5:1)*(17+L*.09*here*here)*sure::exp(d.of(-.55,.55));for(size_t i=0;i<towers.size();++i)if((int(i)%2?1:-1)==s&&towers[i]>x-5&&towers[i]<x+wide+30){wide=d.of(30,40);h=L*d.of(.17,.24);tower=true;towers[i]=1e9;break;}
        h=std::clamp(h,15.,std::max(15.,std::min(260.,std::abs(x+wide/2)<L/6+wide/2?.12*L:.24*L)));const double D_=Z-in-road2;if(c.house&&!tower&&D_>4){h=std::clamp(h*1.15,17.,48.);                 // narrow houses, no two alike, with passages between them
            for(double t=x;t<x+wide-4;){double w=std::min(d.of(6,14),x+wide-t);if(x+wide-t-w<5)w=x+wide-t;const double back_=d.of(0,.18)*D_;c.house(t+w/2,road-.05,s*(road2+(D_-back_)/2),s>0?0:M_PI,w-.05,D_-back_,std::clamp(h*sure::exp(d.of(-.5,.4)),7.,50.));++n.houses;t+=w+(d.odds(.13)?d.of(2,3.4):0);}}
        else{hs.put(b,d,x+wide/2,road-.1,s*(Z-in),wide,D_,h,s>0?M_PI:0);++n.houses;}weigh(x,x+wide,wide*(deep_-in)*h*.4);x+=wide+(d.odds(.25)?d.of(4,11):.6);
    }
    n.eye=mid+b.turn({-.33*L,road+1.7,3.35});n.aim=mid+b.turn({-.33*L+100,road+11,0});
    // ESTIMATE of the pressure line: own weight and city, as an arch with hinges at the feet and the crown. Not a proof.
    {
        auto lower=[&](double x){return ci+std::sqrt(std::max(0.,Ri*Ri-x*x));};auto axis=[&](double x){return (lower(x)+back(x))/2;};auto thick=[&](double x){return (back(x)-lower(x))*std::sqrt(std::max(0.,Ri*Ri-x*x))/Ri;};
        for(int i=0;i<bins;++i){const double x=-L/2+L*(i+.5)/bins;load[i]+=(4*wr*(back(x)-lower(x))+2*gap*tc*.5)*L/bins*2.4;}
        double all=0,turn_=0;for(int i=0;i<bins;++i){all+=load[i];turn_+=load[i]*(L-L*(i+.5)/bins);}const double RA=turn_/L;auto moment=[&](double x){double m_=RA*(x+L/2);for(int i=0;i<bins;++i){const double q=-L/2+L*(i+.5)/bins;if(q<x)m_-=load[i]*(x-q);}return m_;};
        const double ya=axis(L*.4999),H=moment(0)/(axis(0)-ya);n.weight=all;n.push=H;
        for(double x=-.47*L;x<=.47*L;x+=L/200){const double e=(ya+moment(x)/H-axis(x))*std::sqrt(std::max(0.,Ri*Ri-x*x))/Ri,t=thick(x),N=H*Ri/std::sqrt(std::max(1.,Ri*Ri-x*x)),A=4*wr*t,o=std::abs(e)/t;if(o>n.off)n.off=o,n.offAt=x;
            const double press=N*9.81e-3/A;n.stress=std::max(n.stress,o<1/6.?press*(1+6*o):o<.49?press*2/(3*(.5-o)):1e9);}
    }
    for(int i=0;i<4+int(L/70);++i){const P q0_{d.of(-.36,.36)*L,d.of(-.05,.6)*f,d.of(-.5,.5)*L};b.place(lib.shuttle,q0_,(i%2?1:-1)*M_PI/2+d.of(-.3,.3));}
    b.at={};b.yaw=0;return n;
}
// A place to stand from where feet, crown and deck are all in sight. up<0: on the ground low down; else near that height.
inline P stand(const Ground& g,const Crossing& c,double up){
    const P mid=(c.a+c.b)*.5,d=(c.b-c.a).unit(),q{-d.z,0,d.x};P best;double score=-1e9;
    for(int s:{-1,1})for(double r=.45;r<1.7;r+=.07)for(double o=-.75;o<=.75;o+=.05){
        P e=mid+q*(s*r*c.span)+d*(o*c.span);if(std::max(std::abs(e.x),std::abs(e.z))>6400||g.kind(e.x,e.z))continue;e.y=g.at(e.x,e.z)+2;if(up<0&&e.y>70)continue;        int seen=0;for(P t:{c.a+d*(.03*c.span)+P{0,20,0},c.b-d*(.03*c.span)+P{0,20,0},mid+P{0,c.rise,0},mid-d*(.3*c.span)+P{0,.6*c.rise,0},mid+d*(.3*c.span)+P{0,.6*c.rise,0},mid-P{0,.4*mid.y,0}}){bool free=true;for(double k=.01;k<1&&free;k+=.01){const P w=e+(t-e)*k;free=g.at(w.x,w.z)<w.y;}seen+=free;}
        const P out=(e-mid).unit();const double v=seen+2.2*(out.x*-.88+out.z*-.47)-(up<0?0:std::abs(e.y-up)/90)-1.1*std::abs(r-(up<0?.75:1.05))-.5*std::abs(std::abs(o)-.18);if(v>score)score=v,best=e;
    }
    return best;
}
struct Work {std::unique_ptr<Ground> ground;Setting set;Crossing at;Account n;};
inline Work vaultPlace(Build& b,Library& lib,double want,uint64_t seed,bool highUp){
    Work w;w.ground=Ground::open();auto& g=*w.ground;Crossing c=seek(g,want);if(!c.ok())throw std::runtime_error("no place for this span");
    const P mid=(c.a+c.b)*.5;const auto up=[&](P e){const auto q=g.p.world(e.x,e.z,e.y);return std::array<double,2>{sure::asin(q[1]/sure::hypot(q[0],q[1],q[2]))*180/M_PI,sure::atan2(q[0],q[2])*180/M_PI};};
    const auto A=up(c.a),B=up(c.b);std::printf("vault: span %.0f, rise %.0f, feet %.1f m above the sea\n  A %.6f %.6f (patch %.0f %.0f), deck reaches ground %.0f m further\n  B %.6f %.6f (patch %.0f %.0f), deck reaches ground %.0f m further\n",c.span,c.rise,c.a.y,A[0],A[1],c.a.x,c.a.z,c.endA,B[0],B[1],c.b.x,c.b.z,c.endB);
    double low=1e9;const P d=(c.b-c.a)*(1/c.span);for(double t=0;t<c.span;t+=8)low=std::min(low,g.raw(c.a.x+d.x*t,c.a.z+d.z*t));
    g.x0=mid.x;g.z0=mid.z;g.y0=low;for(P* e:{&c.a,&c.b})*e=*e-P{mid.x,low,mid.z};
    const Houses hs(lib,seed);w.n=vault(b,lib,hs,g,c,seed);w.at=c;const P m=(c.a+c.b)*.5;const P eye=stand(g,c,highUp?m.y+c.rise*1.25:-1);
    w.set={"vault from wall to wall",0,0,0,eye,m+P{0,highUp?c.rise*.55:c.rise*.75,0},highUp?70.:82.};
    const Footing real_{g.p};const auto bad=real_.check(w.n.feet);std::printf("  %zu feet on the ground, %zu faults\n",w.n.feet.size(),bad.size());for(size_t i=0;i<bad.size()&&i<8;++i)std::printf("    %s %s %.1f\n",w.n.feet[bad[i].foot].name.c_str(),bad[i].what,bad[i].much);
    std::printf("  ESTIMATE, three hinges: %.2f million t on the arch, thrust %.2f million t, pressure line at most %.2f of the rib's thickness off its middle (inside below 0.50, no cracks below 0.17) at x %.0f, stress up to %.0f MPa; %d hung houses\n",w.n.weight/1e6,w.n.push/1e6,w.n.off,w.n.offAt,w.n.stress,w.n.hung);
    std::printf("  feet %.0f m above the water, %d bands, %d piers (longest %.0f m), %d houses; viewer %.0f m from the middle, %.0f m up\n",m.y,w.n.ribs,w.n.piers,w.n.deepest,w.n.houses,(eye-m).size(),eye.y);
    return w;
}
}
