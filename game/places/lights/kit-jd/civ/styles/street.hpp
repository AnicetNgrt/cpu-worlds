#pragma once
// A DENSE STREET of a culture: houses wall to wall on both sides, what hangs over it, what stands in it, what closes the view. The street runs along z, middle x = 0, from -Half to +Half.
//   monolith   a canyon between leaning walls; a thread of water in the floor; niches to sit in; cloth between the walls; the slit gate at its end
//   neon       the ground belongs to the market between the legs; dwellings above it; second and third street as bridges; pipes and cables across
//   mast       no walls at all: masts on both sides, houses hang over one another and over the lane; under them cloth roofs and stalls
// Its floor is one smooth line through the land; every house takes its level from it. Lamps are bodies of the houses and stalls: they give their light themselves.
#include "eight.hpp"
namespace civ::styles {
struct Street {
    static constexpr double Half=62;
    Site& s;Dice d;std::vector<double> level;
    explicit Street(Site& s_):s(s_),d(s_.r.seed*7129u+unsigned(s_.r.culture)*37){
        for(int i=-20;i<=20;++i){double sum=0;int n=0;for(int k=-5;k<=5;++k)for(int x:{-8,0,8}){sum+=s.r.g.at(x,(i+k)*4.);++n;}level.push_back(sum/n);}
    }
    double floor(double z)const{const double u=std::clamp(z/4+20,0.,39.999);const int i=int(u);return level[size_t(i)]*(1-(u-i))+level[size_t(i)+1]*(u-i);}
    void part(Build& b,const char* what,double z,double tall){s.stand(b,what,{0,floor(z),z},0,.1,.1,tall,false);}
    // Paving from wall to wall, slabs in courses, a gutter where water runs; the land above it is taken away.
    void paving(double wide,int mat,int edge,bool water){
        for(double z=-Half-10;z<Half+16;z+=4){const double y=floor(z+2);s.q.pads.push_back({0,z+2,1,0,wide/2+9,2.05,y-.12});Build b;b.box(-wide/2-9,wide/2+9,-2.2,-.09,-2,2,Dark);const double w=water?.34:0;
            for(int e:{-1,1})for(double x=w;x<wide/2+1;){const double k=std::min(wide/2+1-x,d.of(.7,1.6));for(double u=-2;u<2;){double l=d.of(.8,1.9);if(2-u-l<.5)l=2-u;b.box(std::min(e*x,e*(x+k))+.008,std::max(e*x,e*(x+k))-.008,-.12,d.of(-.012,.010),u+.008,u+l-.008,x+k>wide/2?edge:mat);u+=l;}x+=k;}
            if(water){for(int e:{-1,1})b.box(e<0?-.36:.28,e<0?-.28:.36,-.12,.035,-2,2,Granite);b.box(-.28,.28,-.11,-.075,-2,2,Pane);}
            s.stand(b,"paving",{0,y,z+2},0,.1,.1,.1,false);}
    }
    // Cloth or net between two walls: hangs through, never two alike
    void cloth(double z,double x0,double x1,double y,double w,int m){
        Build b;const int n=7;for(int i=0;i<n;++i){const double a=double(i)/n,c=double(i+1)/n;const auto h=[&](double t){return -4*t*(1-t)*std::abs(x1-x0)*.13;};const P p{x0+(x1-x0)*a,h(a),0},q{x0+(x1-x0)*c,h(c),0};const P u=(q-p).unit();Solid& g=b.put(Box,(p+q)*.5,{(q-p).size()/2+.01,.006,w/2*d.of(.94,1.)},m);g.u=b.turn(u);g.w=b.turn(P{0,0,1});g.v=g.w.cross(g.u);for(int e:{-1,1})b.rod(p+P{0,.02,e*w/2},q+P{0,.02,e*w/2},.012,Dark);}
        s.stand(b,"cloth",{0,floor(z)+y,z},0,.1,.1,1,false);
    }
    // A stall: a counter, goods, a roof of cloth or tin, one lamp under it. side: which wall it leans on; it opens to the street
    void stall(double x,double z,int side,double l,int kind){
        Build b;const double deep=1.7;const int roofs[4]={Saffron,Wool,Indigo,Rust};const int m=roofs[size_t(kind)%4];for(int a:{-1,1})for(int k:{0,1})b.rod({a*l/2,0,-deep*k+.1},{a*l/2,k?2.25:2.65,-deep*k+.1},.03,kind%2?Bark:Dark);
        {Solid& g=b.put(Box,{0,2.46,-deep/2},{l/2+.2,.012,deep/2+.45},m);const P w=P{0,.4,deep}.unit();g.w=b.turn(w);g.v=b.turn(w.cross({1,0,0}));}b.box(-l/2,l/2,.78,.84,-deep+.1,-deep+.75,Timber);b.box(-l/2+.05,l/2-.05,.05,.78,-deep+.18,-deep+.22,kind%3?Timber:Indigo);
        for(double u=-l/2+.25;u<l/2-.15;u+=d.of(.32,.5)){const double r=d.of(.09,.16);switch(int(d.of(0,3.99))){case 0:b.box(u-r,u+r,.84,.84+r*1.6,-deep+.25,-deep+.6,Timber);for(int i=0;i<5;++i)b.put(Oval,{u+d.of(-r,r)*.7,.86+r*1.6,-deep+.42+d.of(-.12,.12)},{.045,.045,.045},d.odds(.5)?Saffron:Olive);break;case 1:b.put(Oval,{u,.84+r,-deep+.42},{r,r,r},Clay);b.drum(u,-deep+.42,.84+r*1.7,.84+r*2.3,r*.45,r*.45,Clay);break;case 2:for(int i=0;i<4;++i)b.box(u-r,u+r,.84+.045*i,.88+.045*i,-deep+.28,-deep+.56,i%2?Wool:Indigo);break;default:b.drum(u,-deep+.4,.84,.84+r*1.8,r*.6,r*.6,Copper);}}
        for(int i=0;i<3;++i){const double u=d.of(-l*.4,l*.4),r=d.of(.16,.26);b.box(u-r,u+r,0,r*1.7,-.7,-.7+2*r,Timber);}Houses2::hood(b,{d.of(-.3,.3)*l,2.05,-deep*.62},.10);b.rod({0,2.12,-deep*.62},{0,2.5,-deep*.62},.008,Dark);
        s.stand(b,"stall",{x,floor(z),z},side>0?M_PI/2:-M_PI/2,.1,.1,2.7,false);
    }
    void lampOver(double z,double x0,double x1,double y,int n){       // hoods on a wire from wall to wall
        Build b;b.tube({x0,0,0},{(x0+x1)/2,-1.1,0},{x1,0,0},.012,Dark);for(int i=1;i<=n;++i){const double t=double(i)/(n+1),h=-2*t*(1-t)*1.1;b.rod({x0+(x1-x0)*t,h,0},{x0+(x1-x0)*t,h-.35,0},.008,Dark);Houses2::hood(b,{x0+(x1-x0)*t,h-.45,0},.14);}s.stand(b,"lamps on a wire",{0,floor(z)+y,z},0,.1,.1,1,false);
    }
    Plot plot(int c,int kind,double W,double D,double H,double x,double z,double spin){Plot p{c,kind,W,D,H,x,z,spin};p.seed=unsigned(d.next());return p;}
    void house(const Plot& p){s.level=floor(p.z)+.02;raise(s,p);s.level=NAN;}
    // ---- 1
    void canyon(){
        const double w=8.4;paving(w,Slab,Granite,true);Mono m(s);
        for(int e:{-1,1}){double z=-Half;int i=0;while(z<Half-6){const double X=std::min(d.of(10,17),(Half-z)/2+2),Z=d.of(9,12),H=(i%3==1?d.of(34,52):d.of(19,31));s.level=floor(z+X)+.02;const double x=e*(w/2+Z+(i%2?d.of(.2,1.3):0));m.bar(x,z+X,e*M_PI/2,X+1.2,Z,H,d.of(.035,.07));z+=2*X;++i;}}
        s.level=floor(Half+10)+.02;m.gate(0,Half+10,0,17,9,58);
        for(int e:{-1,1})for(double z=-Half+8;z<Half;z+=d.of(24,34)){s.level=floor(z)+1.2;m.court(e*(w/2+24+d.of(9,13)),z,e*M_PI/2,d.of(10,13),d.of(9,12),d.of(7,12));}s.level=NAN;
        // at the foot of the walls: benches cast with them, a trough, a tree's bed, lamps low in the stone
        for(int e:{-1,1})for(double z=-Half+4;z<Half;z+=d.of(7,12)){Build b;const double l=d.of(2.2,5);if(d.odds(.7)){b.box(-l/2,l/2,0,.46,-.62,.3,Granite);b.box(-l/2-.35,-l/2,0,1.15,-.7,.3,Sand);b.box(l/2,l/2+.35,0,1.15,-.7,.3,Sand);lampAt(b,{l/2+.17,1.9,-.1},.42,.10);b.box(l/2+.02,l/2+.32,1.1,2.3,-.1,.3,Sand);}else{b.box(-l/2,l/2,0,.6,-1.0,.3,Granite);b.box(-l/2+.12,l/2-.12,.55,.62,-.88,.2,Earth);b.bed(-l/2+.15,l/2-.15,.63,-.85,.15,.5,6,.6,.9);}s.stand(b,"at the wall",{e*(w/2-.15),floor(z),z},e*M_PI/2,.1,.1,1,false);}
        for(int i=0;i<4;++i){const double z=-34+i*23+d.of(-4,4);cloth(z,-w/2-.7,w/2+.7,d.of(8.5,13),d.of(3.5,6),i%2?Wool:Saffron);}
        for(int i=0;i<4;++i)lampOver(-46+i*27,-w/2-.5,w/2+.5,6.4,1);for(int i=0;i<5;++i)stall((i%2?1:-1)*(w/2-.25),-38+i*17.,i%2?1:-1,d.of(2.2,3.2),i);
    }
    // ---- 2
    void stacks(){
        const double w=9;paving(w+14,Pave,Pave,false);
        for(int e:{-1,1}){double z=-Half;int i=e>0;while(z<Half-7){const double W=std::min(d.of(15,24),Half-z+3),D=d.of(15,19),H=i%3==0?d.of(58,78):d.of(28,46);house(plot(Neon,i%3==0?1:2,W-.6,D,H,e*(w/2+D/2+1.6),z+W/2,e*M_PI/2));z+=W;++i;}}
        house(plot(Neon,1,22,20,84,3,Half+20,0));
        for(int i=0;i<3;++i){                                        // streets above the street
            const double z=-30+31.*i,y=i==1?19.5:11.2;Build b;b.box(-w/2-4,w/2+4,-.35,0,-1.5,1.5,Plate);for(int e:{-1,1}){b.box(-w/2-4,w/2+4,-.9,-.35,e*1.35-.08,e*1.35+.08,Rust);b.rod({-w/2-4,1.08,e*1.45},{w/2+4,1.08,e*1.45},.03,Dark);for(int k=0;k<=12;++k)b.rod({-w/2-4+k*(w+8)/12,0,e*1.45},{-w/2-4+k*(w+8)/12,1.08,e*1.45},.018,Dark);}b.pipe({{-w/2-4,-1.15,.5},{0,-1.15,.5},{w/2+4,-1.15,.5}},.14,Rust,.1);b.pipe({{-w/2-4,-1.1,-.4},{w/2+4,-1.1,-.4}},.07,White,.1);for(double x:{-3.,3.})Houses2::hood(b,{x,-1.35,0},.15);s.stand(b,"bridge",{0,floor(z)+y,z},d.of(-.12,.12),.1,.1,1,false);}
        for(int i=0;i<16;++i){const double z=d.of(-Half,Half),y=d.of(7,26);Build b;const int n=1+int(d.of(0,3.9));for(int k=0;k<n;++k)b.tube({-w/2-2,d.of(-.5,.5),0},{d.of(-1,1),-d.of(.8,2.6),k*.12},{w/2+2,d.of(-1,1),d.of(-2,2)},.014+.012*(k%2),Dark);s.stand(b,"cables",{0,floor(z)+y,z},0,.1,.1,1,false);}
        for(int e:{-1,1}){double z=-Half+3;int i=0;while(z<Half-3){const double l=d.of(2.4,4.2);if(d.odds(.82))stall(e*(w/2+d.of(.6,1.5)),z+l/2,e,l,i);z+=l+d.of(.5,2.4);++i;}}
        for(int i=0;i<9;++i)lampOver(-Half+6+i*14.,-w/2-1.4,w/2+1.4,d.of(4.6,5.8),2);
        for(int e:{-1,1})for(double z=-Half+7;z<Half;z+=d.of(9,15)){Build b;b.drum(0,0,0,.95,.32,.32,Rust);b.drum(.75,.2,0,.8,.3,.3,Plate);b.box(-1.3,-.5,0,1.5,-.3,.4,Plate);b.box(-1.25,-.55,.2,1.4,-.33,-.3,Dark);b.pipe({{-.9,1.5,0},{-.9,3.6,0},{-.9,3.6,.9}},.06,Copper,.2);s.stand(b,"behind the stalls",{e*(w/2+2.9),floor(z),z},e*M_PI/2,.1,.1,1,false);}
    }
    // ---- 3
    void rigging(){
        const double w=5.4;paving(w,Timber,Timber,false);
        for(int e:{-1,1}){double z=-Half+(e>0?6:0);int i=0;while(z<Half-6){const double W=d.of(13,16),D=d.of(12,14);house(plot(Mast,i%4==2?2:1,W,D,i%3==1?d.of(42,56):d.of(26,38),e*(w/2+D/2+.4),z+W/2,e*M_PI/2));z+=W*.86;++i;}
            z=-Half+8;while(z<Half){const double W=d.of(11,14);house(plot(Mast,i%2,W,W,d.of(22,40),e*(w/2+24+d.of(-3,4)),z+W/2,e*M_PI/2+d.of(-.3,.3)));z+=W*1.25;++i;}}
        house(plot(Mast,3,44,26,66,0,Half+16,0));
        for(int i=0;i<7;++i){const double z=-Half+10+i*17.+d.of(-3,3),y=d.of(7,17);Build b;const double x0=-w/2-5,x1=w/2+5,sag=-1.1;for(int e:{-1,1}){b.tube({x0,1.05,e*.6},{0,1.05+2*sag,e*.6},{x1,1.05,e*.6},.02,Dark);b.tube({x0,0,e*.55},{0,2*sag,e*.55},{x1,0,e*.55},.025,Dark);}const int n=56;for(int k=0;k<n;++k){const double t=(k+.5)/n;b.put(Box,{x0+(x1-x0)*t,4*sag*t*(1-t),0},{(x1-x0)/n/2*.86,.02,.58},Timber);if(k%7==0)for(int e:{-1,1})b.rod({x0+(x1-x0)*t,4*sag*t*(1-t),e*.57},{x0+(x1-x0)*t,1.05+4*sag*t*(1-t),e*.6},.008,Dark);}s.stand(b,"rope bridge",{0,floor(z)+y,z},d.of(-.25,.25),.1,.1,1,false);}
        for(int e:{-1,1}){double z=-Half+2;int i=0;while(z<Half-3){const double l=d.of(2.6,4.4);if(d.odds(.74))stall(e*(w/2+.7),z+l/2,e,l,i+(e>0));z+=l+d.of(.8,3);++i;}}
        for(int i=0;i<10;++i)cloth(-Half+5+i*12.5+d.of(-2,2),-w/2-d.of(2,4),w/2+d.of(2,4),d.of(3.9,6.2),d.of(2.6,4.6),i%3==0?Saffron:i%3==1?Wool:Rose);
        for(int i=0;i<9;++i)lampOver(-Half+9+i*13.5,-w/2-1.5,w/2+1.5,3.9,2);
    }
    void make(){if(s.r.culture==Monolith_)canyon();else if(s.r.culture==Neon)stacks();else if(s.r.culture==Mast)rigging();}
};
}
