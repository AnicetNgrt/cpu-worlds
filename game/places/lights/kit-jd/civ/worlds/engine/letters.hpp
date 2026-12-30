#pragma once
// More signs. Letters: troughs of sheet metal with an opal front on two rails, for a bath, a hall, a harbour roof. Cut: a plate with the word cut through it
// and light behind, so the cut shows its depth: thick stone with stacked beams (slab people), a thin enamel dish with broken rings (station people).
// Lantern: a paper box on a short bracket for lanes of 4 m, a picture of what is sold on two sides, the rope script on the others.
// Axes as in glow.hpp: x along the wall, y up from the middle, wall z = 0, street z > 0.
#include "holo-work.hpp"
#include "lantern-shape.hpp"
namespace civ::glow {
// A word as strokes. Timber words have square ends and joints: thin saw cuts where one beam is let into the other. near(): distance to the middle line, so minus `half` it is the edge.
struct Word {
    std::vector<Stroke> stroke,joint;bool square=false;double half=.01,gap=0,lost=0;      // lost: share of the light the joints take
    double off(const Stroke& s,double x,double y)const{if(!square||s.arc)return s.off(x,y);const double l=std::max(1e-9,s.length()),ux=(s.x1-s.x0)/l,uy=(s.y1-s.y0)/l,a=x-(s.x0+s.x1)/2,b=y-(s.y0+s.y1)/2,p=std::abs(a*ux+b*uy)-l/2,q=std::abs(b*ux-a*uy)-half;return std::hypot(std::max(p,0.),std::max(q,0.))+std::min(std::max(p,q),0.)+half;}
    double near(double x,double y,int& which,double px=0)const{double e=1e9;for(size_t i=0;i<stroke.size();++i){const double d=off(stroke[i],x,y);if(d<e)e=d,which=int(i);}if(!joint.empty()&&e<half+gap){const double k=gap*keep(gap*3,px);if(k>0)for(const Stroke& s:joint)e=std::max(e,half+k-s.off(x,y));}return e;}
    double dim(double px)const{return 1-lost*(1-keep(gap*3,px));}
    void write(int script,double w,double h,unsigned id,double half_,int& n);
};
// Frames: the carvers' script, each stroke cut square at its ends.
inline void timber(Word& o,double w,double h,unsigned id,int& tube){o.square=true;o.gap=0;written(o.stroke,1,0,0,w,h,id,0,tube);}
inline void Word::write(int script,double w,double h,unsigned id,double half_,int& n){half=half_;if(script==0)rope(stroke,0,0,w,h,id,0,n);else if(script==1)timber(*this,w,h,id,n);else ring(stroke,0,0,w,h,id,0,n);double all=0,cut=0;for(const Stroke& s:stroke)all+=s.length()*2*half;for(const Stroke& s:joint)cut+=s.length()*2*gap;lost=std::min(.3,cut/std::max(all,1e-9));}
// The true lit share of a word on a sheet 2a by 2b: crossings are counted once.
inline double covered(const Word& o,double a,double b){int n=0,w;for(int j=0;j<120;++j)for(int i=0;i<240;++i)n+=o.near(a*(2*(i+.5)/240-1),b*(2*(j+.5)/120-1),w)<o.half;return n/28800.;}
// What is sold, in strokes one unit high.
inline void picture(std::vector<Stroke>& o,int trade,double x,double y,double z){
    int t=0;const auto l=[&](double a,double b,double c,double d){o.push_back(line(x+a*z,y+b*z,x+c*z,y+d*z,0,t++));};const auto b=[&](double a,double c,double r,double p,double q){o.push_back(bow(x+a*z,y+c*z,r*z,p,q,0,t++));};const double pi=M_PI;
    switch(trade){
    case FishShop:b(-.08,-.42,.58,pi*.27,pi*.73);b(-.08,.42,.58,pi*1.27,pi*1.73);l(.30,-.01,.50,.20);l(.30,.01,.50,-.20);l(.50,.20,.44,0);l(.50,-.20,.44,0);b(-.32,.04,.022,0,2*pi);b(-.36,0,.17,-.75,.75);break;
    case Bakery:b(0,-.10,.42,0,pi);l(-.42,-.10,-.38,-.24);l(.42,-.10,.38,-.24);l(-.38,-.24,.38,-.24);for(int k=-1;k<2;++k)l(-.05+.22*k,.02,.07+.22*k,.20-.05*std::abs(k));break;
    case Fruit:b(-.13,-.12,.25,0,2*pi);b(.24,-.17,.20,-.62*pi,.72*pi);l(-.13,.13,-.04,.36);b(.10,.24,.18,.28*pi,.95*pi);b(.03,.42,.18,-.72*pi,-.05*pi);break;
    case ClothShop:l(-.40,.30,.40,.30);l(-.40,.30,-.40,.22);l(.40,.30,.40,.22);l(-.28,.30,-.28,-.30);l(.28,.30,.28,-.18);for(int k=0;k<2;++k)b(-.14+.28*k,k?-.18:-.30,.14,k?0:pi,k?pi:2*pi);l(0,-.30,0,-.18);for(int k=0;k<3;++k)l(-.28,.14-.13*k,.28,.14-.13*k);break;
    case Parts:b(0,0,.24,0,2*pi);b(0,0,.08,0,2*pi);for(int k=0;k<8;++k){const double a=k*pi/4+.2;l(.24*std::cos(a),.24*std::sin(a),.38*std::cos(a),.38*std::sin(a));}break;
    case Tea:b(0,.02,.28,pi,2*pi);l(-.28,.02,.28,.02);b(.30,-.06,.10,-.6*pi,.5*pi);l(-.20,-.34,.20,-.34);for(int k=0;k<2;++k){b(-.06+.18*k,.16,.06,.6*pi,1.4*pi);b(-.13+.18*k,.28,.06,-.4*pi,.4*pi);}break;
    default:b(0,.02,.30,pi*1.05,pi*1.95);l(-.30,.02,.30,.02);l(-.12,-.34,.12,-.34);l(0,-.28,0,-.34);l(.05,-.12,.30,.40);l(.27,.41,.34,.38);}      // healer: mortar and pestle
}
// ---- letters
struct Letters final:Sign {
    static constexpr double back=.10,front=.195,lum0=46;double A,B,half;Word word;std::vector<double> level;P tint,paintOf;double inside=0;unsigned id;
    Letters(unsigned id_,double now,int script,double h,double long_):A(h*long_/2),B(h/2),half(h*.052),id(id_){
        int n=0;const double w=2*A-2*half;word.write(script,w,h-2*half,id*13+1,half,n);const auto& stroke=word.stroke;
        level.resize(size_t(n)+1);for(int i=0;i<n;++i){const double r=rnd(int(id),i,951);level[size_t(i)]=r<.05?.05:r<.14?.55+.25*(noise(now/2.7,i,952)>.62&&rnd(int(std::floor(now*15)),i,953)<.4?-1:0):.88+.12*rnd(int(id),i,954);}
        const P tints[4]={{1.,.50,.16},{.34,.72,1.},{1.,.17,.05},{.20,1.,.46}};tint=even(tints[id%4]);paintOf=id%2?P{.10,.105,.10}:P{.16,.06,.045};
        const double area=covered(word,A+half,B+half)*4*(A+half)*(B+half);
        body.id=id;const Body::Skin steel{Dark},box{Hull,{.15,.155,.15}},rubber{Dark,{.02,.02,.021},{},.6};for(double y:{-.26*h,.26*h}){body.box({-A-.05,y-.02,back-.045},{A+.05,y+.02,back},steel);for(int k=0;k<=int(2*A/1.1);++k){const double x=-A+.10+(2*A-.20)*k/std::max(1,int(2*A/1.1));body.rod({x,y,0},{x,y,back-.045},.014,steel);body.box({x-.05,y-.05,0},{x+.05,y+.05,.008},steel);}}
        body.box({A*.6-.12,-B-.24,0},{A*.6+.12,-B-.06,.08},box);body.cable({A*.6,-B-.06,.04},{A*.45,-.26*h-.02,back-.02},.04,.008,rubber);body.close();bounds();lo={std::min(lo.x,-A-half),std::min(lo.y,-B-half),0};hi={std::max(hi.x,A+half),std::max(hi.y,B+half),front+.01};
        Spot q;q.at={0,0,front+.10};q.aim={0,0,1};q.size=.35*B+.25*A;q.edge=-.06;q.full=.75;q.reach=std::clamp(12*h,14.,60.);double steady=0,all=0;for(const Stroke& s:stroke){all+=s.length();steady+=s.length()*(level[size_t(s.tube)]<.1?.05:.92);}q.power=tint*(lum0*area*.90*steady/std::max(1e-9,all)/250);spots.push_back(q);
    }
    bool trace(P o,P d,double from,double far,double pixel,Shine& s)const override{
        int i=-1;bool hit=body.trace(o,d,from,far,pixel,s,i);double t=from,end=hit?s.t:far;const double b[3]={A+half,B+half,0};{const double p[3]={o.x,o.y,o.z},q[3]={d.x,d.y,d.z},l[3]={-b[0],-b[1],back},h[3]={b[0],b[1],front};for(int k=0;k<3;++k){if(std::abs(q[k])<1e-12){if(p[k]<l[k]||p[k]>h[k])return hit;continue;}const double u=(l[k]-p[k])/q[k],v=(h[k]-p[k])/q[k];t=std::max(t,std::min(u,v));end=std::min(end,std::max(u,v));}if(t>=end)return hit;}
        const double flat=std::hypot(d.x,d.y);const P at0=o+d*t;const double px=std::max(1e-5,t*pixel);int w=0;double e=word.near(at0.x,at0.y,w,px)-half;const bool lid=std::abs(at0.z-front)<1e-6||std::abs(at0.z-back)<1e-6;
        const double cover=std::clamp(.5-e/px,0.,1.);
        if(lid&&e<.5*px&&cover>.5-1e-9){const bool face=at0.z>(front+back)/2;s=Shine{};s.t=t;s.flat=s.normal={0,0,face?1.:-1.};if(!face){s.colour=paintOf;return true;}
            const double rim=soft((e+.006)/std::max(.002,px)),lit=level[size_t(word.stroke[size_t(w)].tube)],middle=1.12-.42*sq_(std::clamp((e+half)/half,0.,1.)),seen=keep(half,px),dots=1+.10*keep(.05,px)*std::cos(at0.x*2*M_PI/.05)*std::cos(at0.y*2*M_PI/.05),dirt=1-.25*soft((-at0.y/B-.3)/.7)*(.6+.8*noise(at0.x/.07,at0.y/.3,955));
            s.colour=mix(P{.55,.55,.52},paintOf,rim*seen);s.rough=.22;s.glow=tint*(lum0*lit*dirt*dots*word.dim(px)*mix_(.98*(1-.63*.006/half),middle*(1-rim),seen)*unit_);return true;}
        if(flat<1e-9)return hit;
        for(int k=0;k<48&&t<end;++k){const P p=o+d*t;e=word.near(p.x,p.y,w,px)-half;if(e<std::max(2e-4,.15*px)){const double h=1e-4;int j;P g{word.near(p.x+h,p.y,j)-word.near(p.x-h,p.y,j),word.near(p.x,p.y+h,j)-word.near(p.x,p.y-h,j),0};if(g.size()<1e-9)g={-d.x,-d.y,0};g=g.unit();if(g.dot(d)>=0){t+=std::max(1e-3,.3*px);continue;}
                s=Shine{};s.t=t;s.flat=s.normal=g;const double r=noise(p.x/.03,p.y/.03+p.z/.02,956);s.colour=mix(paintOf*(.85+.3*noise(p.x/.2,p.y/.2+p.z/.1,957)),P{.16,.07,.03},soft((r-.72)/.1)*keep(.03,px)*.8);s.rough=.45;return true;}
            t+=e/flat;}
        return hit;
    }
};
// ---- a word cut through a plate
struct CutMean {P v;double part;};
struct Cut final:Sign {
    P mean{0,0,0};bool stone;double A,B,Z0,Z1,half;Word word;P tint,ground;double lum0;unsigned id;double share=0;
    double edge(double x,double y)const{return stone?plate_(x,y,A,B,.02)+.012*(noise(x/.13,y/.13,961)-.5)+.006*(noise(x/.03,y/.03,962)-.5):std::hypot(x,y)-A;}
    Cut(unsigned id_,double,bool stone_):stone(stone_),A(stone_?.78:.46),B(stone_?.42:.46),Z0(stone_?.10:.09),Z1(stone_?.225:.115),half(stone_?.019:.011),id(id_){
        int n=0;word.write(stone?1:2,stone?1.30:.74,stone?.58:.74,id*17+3,half,n);tint=even(stone?P{1.,.56,.22}:P{.55,.85,1.});lum0=stone?64:52;const P rocks[3]={{.42,.30,.19},{.36,.33,.29},{.30,.20,.14}},enamel[3]={{.03,.05,.09},{.35,.34,.30},{.12,.03,.03}};ground=stone?rocks[id%3]:enamel[id%3];
        body.id=id;const Body::Skin steel{Dark},rubber{Dark,{.02,.02,.021},{},.6};
        if(stone){for(double x:{-.55,.55}){body.box({x-.045,-B-.05,0},{x+.045,-B-.012,Z1+.02},steel);body.box({x-.045,-B-.012,Z1+.006},{x+.045,-B+.05,Z1+.02},steel);body.rod({x,B*.6,0},{x,B*.6,Z0+.02},.016,steel);}}      // it lies on two brackets and is only held at the top
        else{body.rod({0,0,0},{0,0,Z0-.05},.03,steel);body.rod({0,0,Z0-.05},{0,0,Z0-.01},.30,steel);for(int k=0;k<6;++k){const double a=k*M_PI/3+.3;body.rod({.40*std::cos(a),.40*std::sin(a),Z1-.001},{.40*std::cos(a),.40*std::sin(a),Z1+.004},.007,steel);}}
        body.cable({.10,-B*.7,.04},{.32,-B-.22,.02},.05,.007,rubber);body.box({.27,-B-.36,0},{.37,-B-.22,.05},steel);body.close();bounds();lo={std::min(lo.x,-A-.02),std::min(lo.y,-B-.02),0};hi={std::max(hi.x,A+.02),std::max(hi.y,B+.02),std::max(hi.z,Z1+.005)};
        for(int j=0;j<120;++j)for(int i=0;i<160;++i){const double x=A*(2*(i+.5)/160-1),y=B*(2*(j+.5)/120-1);int w;if(edge(x,y)<0)share+=word.near(x,y,w)<half;}share/=19200;
        Spot q;q.at={0,0,Z1+.08};q.aim={0,0,1};q.size=.5*B;q.edge=.02;q.full=.85;q.reach=14;const auto known=kept<CutMean>(id*2+stone,[&]{P sum{0,0,0};int hits=0;for(int j=0;j<90;++j)for(int i=0;i<120;++i){Shine h;if(trace({A*(2*(i+.5)/120-1),B*(2*(j+.5)/90-1),Z1+.4},{0,0,-1},0,2,.001,h))sum=sum+h.glow,++hits;}return std::make_shared<CutMean>(CutMean{sum*(1/(std::max(1,hits)*unit_)),hits/10800.});});mean=known->v;share/=known->part;q.power=mean*(known->part*4*A*B*.95/250);spots.push_back(q);
    }
    P skin_(P p,double px,double& rough)const{
        if(stone){rough=.85;const double bed=grain(p.y*.6+.05*noise(p.x/.5,p.y/.2,963),p.x*.15,.05,4,px,964),grit=(noise(p.x/.004,p.y/.004+p.z/.004,965)-.5)*keep(.008,px),tool=.10*keep(.02,px)*std::cos((p.x*.8+p.y)/.02*2*M_PI+3*noise(p.x/.1,p.y/.1,966));return ground*std::max(.3,1+.35*bed+.35*grit+tool-.3*soft((-p.y/B-.6)/.4));}
        rough=.18;const double r=std::hypot(p.x,p.y),chip=soft((r-A+.035)/.03)*soft((noise(p.x/.02,p.y/.02,967)-.70)/.06)*keep(.02,px);return mix(ground*(1+.12*(noise(p.x/.25,p.y/.25,968)-.5)),P{.17,.075,.035},chip);
    }
    bool trace(P o,P d,double from,double far,double pixel,Shine& s)const override{
        int i=-1;bool hit=body.trace(o,d,from,far,pixel,s,i);const double end=hit?s.t:far;if(std::abs(d.z)<1e-9&&(o.z<Z0||o.z>Z1))return hit;
        double t=from,out=end;{const double p[3]={o.x,o.y,o.z},q[3]={d.x,d.y,d.z},l[3]={-A-.02,-B-.02,Z0},h[3]={A+.02,B+.02,Z1};for(int k=0;k<3;++k){if(std::abs(q[k])<1e-12){if(p[k]<l[k]||p[k]>h[k])return hit;continue;}const double u=(l[k]-p[k])/q[k],v=(h[k]-p[k])/q[k];t=std::max(t,std::min(u,v));out=std::min(out,std::max(u,v));}if(t>=out)return hit;}
        P p=o+d*t;const double px=std::max(1e-5,t*pixel),flat=std::hypot(d.x,d.y);int w=0;
        if(edge(p.x,p.y)>0||std::abs(p.z-Z1)>1e-6&&std::abs(p.z-Z0)>1e-6){       // from the side: the rim
            for(int k=0;k<40&&t<out;++k){p=o+d*t;const double e=edge(p.x,p.y);if(e<2e-4){const double h=1e-3;P g{edge(p.x+h,p.y)-edge(p.x-h,p.y),edge(p.x,p.y+h)-edge(p.x,p.y-h),0};g=g.unit();if(g.dot(d)>=0)return hit;s=Shine{};s.t=t;s.flat=s.normal=g;s.colour=skin_({p.x,p.y,p.z},px,s.rough);return true;}if(flat<1e-9)return hit;t+=std::max(2e-4,.8*e/flat);}
            return hit;}
        const bool front=d.z<0;const double e=word.near(p.x,p.y,w,px)-half;s=Shine{};s.t=t;s.flat=s.normal={0,0,front?1.:-1.};s.colour=skin_(p,px,s.rough);if(!front)return true;
        const double seen=keep(4*half,px),in=std::clamp(.5-e/std::max(px,.00008),0.,1.);if(px>half*1.6){      // cuts finer than a pixel: their mean
            s.glow=mix(mean,mean*(in*std::min(1.,2*half/px)/std::max(share,1e-6)),seen)*unit_;return true;}
        const P beside=times(s.colour,tint*(lum0*std::exp(-std::max(0.,e)/.012)*.05*unit_));if(in<=0){s.glow=beside;return true;}
        // Into the cut: along the ray to its side or to the lit sheet behind.
        double q=t;const double stop=t+(Z1-Z0)/std::max(1e-6,-d.z);P light=tint*lum0;bool entered=e<0;if(e<0||px<half*.15)for(int k=0;k<24&&q<stop;++k){const P c=o+d*q;const double f=word.near(c.x,c.y,w)-half;entered|=f<-2e-4;if(f>-2e-4&&k){const double deep=std::clamp((Z1-c.z)/(Z1-Z0),0.,1.);double r;light=times(skin_(c,px,r)*1.5,tint*(lum0*(.08+.75*deep*deep)));break;}q+=std::max(4e-4,-f/std::max(1e-6,flat));}if(!entered&&px<half*.15)light=times(s.colour,tint*(lum0*.05));
        s.glow=light*(in*unit_)+beside*(1-in);s.colour=s.colour*(1-.85*in);if(in>.5)s.rough=.8;return true;
    }
};
// ---- lanterns over shop doors: each owner's own. A fish of wire and paper, a loaf, strips of dyed cloth, a gear sawn from old sheet, a healer's bottle; tall and round ones,
// and the plain box for a quarter of them. Hung at unlike heights, turned and leaning; paper patched, sooty at the top, stained at the foot; pictures done with a brush.
struct LampMean {P front,side;double area;P all;};
struct Lantern final:Sign {
    static constexpr int shapes=lampShapes;enum Part {Paper,Frame,Sheet,Lit,Glass,Cork,Cloth};
    int shape,trade;unsigned id;double lum0,size,drop,now,mid;P tint,ink,hang,X,Y,Z,e0,e1,front{0,0,0},side{0,0,0};Word word;std::vector<Stroke> sold;P patch,brush;
    double r(int k)const{return rnd(int(id),k,981);}
    Lantern(unsigned id_,double now_,int trade_,int force=-1):shape(force<0?lampShape(id_,trade_):force),trade(trade_),id(id_),now(now_){
        static const P light[7]={{1.,.58,.24},{1.,.70,.40},{1.,.34,.12},{.98,.86,.52},{.70,.86,1.},{1.,.46,.38},{.80,1.,.62}};static const P sap[4]={{.25,1.,.42},{.95,.62,.10},{.20,.72,1.},{1.,.25,.16}};
        tint=even(shape==Bottle?sap[int(r(1)*3.999)]:light[int(r(1)*6.999)]);lum0=70+75*r(2);size=.86+.34*r(3);ink=r(4)<.55?P{.05,.045,.05}:r(4)<.8?P{.42,.04,.02}:P{.04,.10,.26};patch={(r(5)-.5)*.16,(r(6)-.5)*.18,r(7)<.55?1.:0.};brush={.86+.3*r(8),(r(9)-.5)*.28,.8+.5*r(10)};
        static const P least[shapes]={{-.145,-.21,-.145},{-.42,-.17,-.07},{-.25,-.07,-.115},{-.22,-.27,-.07},{-.225,-.225,-.055},{-.095,-.165,-.095},{-.095,-.33,-.095},{-.18,-.16,-.18}},most[shapes]={{.145,.21,.145},{.19,.19,.07},{.25,.135,.115},{.22,.215,.07},{.225,.225,.055},{.095,.225,.095},{.095,.33,.095},{.18,.16,.18}};e0=least[shape]*size;e1=most[shape]*size;
        picture(sold,trade,0,0,1);int n=0;word.write(0,.205,.23,id*19+5,.0052,n);drop=.05+.24*r(11)*r(11);
        const double turn=shape==Fish||shape==Strips||shape==Gear||shape==Loaf?(r(12)<.5?-1:1)*(.80+.45*r(13)):(r(12)-.5)*.9,sway=(.010+.030*noise(now/7.,double(id%53),971))*std::sin(now*2*M_PI/(2*M_PI*std::sqrt((drop+.2)/9.8))+id%7),lean=(r(14)<.25?(r(15)<.5?-1:1)*(.14+.10*r(16)):.05*(r(15)-.5))+sway,nod=.06*(r(17)-.5)+.4*sway;
        const P a{std::cos(turn),0,std::sin(turn)},c{-std::sin(turn),0,std::cos(turn)},up{0,1,0};Y=(up+a*std::tan(lean)+c*std::tan(nod)).unit();X=(a-Y*a.dot(Y)).unit();Z=X.cross(Y);if(Z.dot(c)<0)Z=Z*-1.;
        double back=1e9;P b0{1e9,1e9,1e9},b1{-1e9,-1e9,-1e9};const double top=drop+e1.y;for(int k=0;k<8;++k){const P q{k&1?e1.x:e0.x,(k&2?e1.y:e0.y)-top,k&4?e1.z:e0.z},w=X*q.x+Y*q.y+Z*q.z;b0={std::min(b0.x,w.x),std::min(b0.y,w.y),std::min(b0.z,w.z)};b1={std::max(b1.x,w.x),std::max(b1.y,w.y),std::max(b1.z,w.z)};}back=-b0.z;
        mid=std::max(.20,back+.07);hang={0,.40,mid};body.id=id;const Body::Skin iron{Dark};const Body::Skin wire{Dark,{.02,.02,.021},{},.6};
        body.box({-.026,.20,0},{.026,.46,.008},iron);body.rod({0,.415,0},{0,.415,mid+.04},.0085,iron);if(r(18)<.5)body.rod({0,.22,.008},{0,.412,std::min(.24,mid*.7)},.006,iron);else body.cable({0,.455,.004},{0,.420,mid},.0,.0035,iron);body.rod({0,.42,mid},hang-Y*drop,.0022,wire);body.cable({.012,.45,.006},{.010,.408,mid},.03,.0038,wire);body.close();
        lo={std::min(body.lo.x,b0.x-.01),std::min(body.lo.y,hang.y+b0.y-.01),0};hi={std::max(body.hi.x,b1.x+.01),std::max(body.hi.y,hang.y+b1.y+.01),std::max(body.hi.z,mid+b1.z+.01)};
        const auto known=kept<LampMean>(id*64+unsigned(trade*8+shape),[&]{P sum{0,0,0},f{0,0,0},e{0,0,0};double nf=0,ne=0;int hits=0,all=0;const double R=.5*(e1-e0).size();const P m=(e0+e1)*.5;for(int k=0;k<14;++k){const double g=k*2.39996,h=-.55+1.1*(k+.5)/14,v=std::sqrt(1-h*h);const P d{v*std::cos(g),h,v*std::sin(g)},u=P{0,1,0}.cross(d).unit(),w=d.cross(u);for(int i=0;i<256;++i){++all;P n_,q;int part;double t;const P o=m+u*(R*(2*((i%16)+.5)/16-1))+w*(R*(2*((i/16)+.5)/16-1))-d*(2*R);if(!march(o,d,0,4*R,.0005,t,q,n_,part))continue;++hits;P c;double rough,metal;const P v=face(q,n_,d,part,.0008,c,rough,metal);const double z=d.z*d.z;sum=sum+v;f=f+v*(z*z);nf+=z*z;e=e+v*sq_(1-z);ne+=sq_(1-z);}}
            return std::make_shared<LampMean>(LampMean{f*(1/std::max(nf,1e-9)),e*(1/std::max(ne,1e-9)),4*R*R*hits/all,sum*(1./std::max(1,hits))});});
        front=known->front;side=known->side;Spot q;q.at=hang-Y*(top-(shape==Bottle?-.05:0.));q.size=.12*size;q.edge=-1;q.full=-.99;q.reach=11;q.power=known->all*(known->area/250);spots.push_back(q);
    }
    static double can(P q,double radius,double y0,double y1){const double a=std::hypot(q.x,q.z)-radius,b=std::abs(q.y-(y0+y1)/2)-(y1-y0)/2;return std::hypot(std::max(a,0.),std::max(b,0.))+std::min(std::max(a,b),0.);}
    static double girth(double x){const double s=std::clamp((x+.24)/.42,1e-4,1-1e-4);return .105*std::pow(s,.7)*std::pow(1-s,.45)/.463+.006;}
    static double flask(double y){return y<.03?.086-.012*sq_(std::clamp((-.12-y)/.03,0.,1.)):y<.115?.026+.060*(.5+.5*std::cos((y-.03)/.085*M_PI)):.026+.006*(y>.178);}
    double cog(double x,double y)const{const double R=std::hypot(x,y),a=std::atan2(y,x),n=9+int(r(20)*4.99),u=wave_(a*n/(2*M_PI)+.5);const double tooth=.178+.034*std::clamp((.27-std::abs(u))/.10,0.,1.);double d=(R-tooth)*.75;d=std::max(d,.034-R);const int arms=3+int(r(21)*2.99);const double q=std::remainder(a+r(22)*6,2*M_PI/arms),spoke=std::abs(R*std::sin(q))-.017;return std::max(d,-std::max({R-.142,.066-R,-spoke}));}
    // Distance in the lantern's own axes; its middle is the origin. Works in metres at size 1.
    double sd(P q,int& part,double px)const{
        double d=1e9;const auto put=[&](double v,int p){if(v<d)d=v,part=p;};
        switch(shape){
        case Plain:{const double w=.130*(1+(r(23)-.5)*.35*q.y/.19),a=std::abs(q.x)-w,b=std::abs(q.z)-w,c=std::abs(q.y)-.19;put((std::sqrt(sq_(std::max(a,0.))+sq_(std::max(b,0.))+sq_(std::max(c,0.)))+std::min(std::max({a,b,c}),0.))*.97,Paper);put(std::max({a-.007,b-.007,std::abs(std::abs(q.y)-.193)-.010})*.95,Frame);put(std::max(std::hypot(a+.004,b+.004)-.008,c),Frame);break;}
        case Fish:{const double x=std::clamp(q.x,-.24,.18),ry=girth(x),rz=.52*ry,k=std::hypot(q.y/ry,q.z/rz);put(std::hypot(std::max(0.,(k-1)*rz),q.x-x)*.72+(k<1&&x==q.x?(k-1)*rz*.72:0),Paper);const double g=-.225-q.x;put(std::max({std::abs(q.z)-.006,std::abs(q.y)-.018-.72*std::max(0.,g),-g,g-.115-.45*std::abs(q.y)})*.7,Paper);put(std::max({std::abs(q.z)-.0045,ry*.9-q.y,q.y-ry-.05*(1-sq_((q.x-.0)/.09)),std::abs(q.x)-.09})*.6,Paper);break;}
        case Loaf:{const double X=std::abs(q.x)/.240,k=std::sqrt(X*X*std::sqrt(X)+sq_(q.y/.118)+sq_(q.z/.100)),cut=.013*soft((.20-std::abs(wave_((q.x+.45*q.z)/.115)))/.07)*soft((q.y-.02)/.05);put(std::max((k-1)*.080+cut*.8,-.06-q.y)*.85,Paper);put(std::max({std::abs(q.y+.062)-.006,(std::hypot(q.x/.215,q.z/.088)-1)*.08}),Frame);break;}
        case Strips:{put(std::hypot(std::hypot(q.y-.205,std::max(0.,std::abs(q.x)-.20)),std::abs(q.z)-.045)-.0065,Frame);put(P{q.x,q.y-.03,q.z}.size()-.030,Lit);put(can(q,.006,.06,.21),Frame);const int side=q.z<0,m=int(std::lround(q.x/.055));for(int i=std::max(-3,m-1);i<=std::min(3,m+1);++i){const double w=r(30+i+10*side),l=.33+.12*w,y=std::clamp(q.y,.205-l,.205),z=(side?-1:1)*(.045+.016*std::sin(11*y+i*2.1+7*w+.9*now)*(.205-y)/.3),xx=i*.055+.012*std::sin(5*y+w*9)*(.205-y);put(std::sqrt(sq_(std::max(0.,std::abs(q.x-xx)-.0225))+sq_(std::max(0.,std::abs(q.z-z)-.0009))+sq_(q.y-y))*.82-.0003,Cloth);}break;}
        case Gear:{const double g=cog(q.x,q.y),z=std::abs(q.z);put(std::hypot(std::max(g,0.),std::max(std::abs(z-.038)-.0015,0.))+std::min(std::max(g,std::abs(z-.038)-.0015),0.),Sheet);const double R=std::hypot(q.x,q.y);put(std::max(R-.150,z-.026)*.98,Lit);put(std::max(std::abs(R-.153)-.002,z-.036)*.98,Sheet);put(std::max(R-.012,z-.046),Frame);put(std::max({std::abs(q.x)-.006,std::abs(q.y-.19)-.035,z-.036}),Frame);break;}
        case Bottle:{const double R=std::hypot(q.x,q.z),e=std::max(R-flask(std::clamp(q.y,-.15,.188)),std::abs(q.y-.019)-.169);put(e*.62,Glass);put(can(q,.0225,.18,.214),Cork);put(std::hypot(R-.030,q.y-.150)-.0035,Frame);put(std::max(std::abs(R-.0315-.05*std::max(0.,q.y-.15)),std::max(std::abs(std::abs(q.x)-.0)-.003,std::abs(q.y-.186)-.038))*.9,Frame);break;}
        case Tall:{const double R=std::hypot(q.x,q.z),w=.080*(1-.13*sq_(q.y/.30))+.0022*keep(.03,px)*std::abs(std::cos(M_PI*q.y/.034));put(std::max(R-w,std::abs(q.y)-.30)*.95,Paper);put(can({q.x,std::abs(q.y),q.z},.068,.296,.318),Frame);break;}
        default:{const double R=std::hypot(q.x,q.z),k=std::hypot(R/.170,q.y/.140);put(std::max((k-1)*.138-.0030*keep(.03,px)*std::abs(std::cos(M_PI*q.y/.026)),std::abs(q.y)-.130)*.9,Paper);put(can({q.x,std::abs(q.y),q.z},.060,.124,.146),Frame);}}
        return d;
    }
    bool march(P o,P d,double a,double b,double pixel,double& t,P& q,P& n,int& part)const{
        const double k=1/size;{const double p[3]={o.x,o.y,o.z},v[3]={d.x,d.y,d.z},l[3]={e0.x,e0.y,e0.z},h[3]={e1.x,e1.y,e1.z};for(int i=0;i<3;++i){if(std::abs(v[i])<1e-12){if(p[i]<l[i]||p[i]>h[i])return false;continue;}const double u=(l[i]-p[i])/v[i],w=(h[i]-p[i])/v[i];a=std::max(a,std::min(u,w));b=std::min(b,std::max(u,w));}}
        t=a;const double px=std::max(1e-5,a*pixel*k),eps=std::max(2.5e-4,std::min(.3*px,8e-4));for(int i=0;i<90&&t<b;++i){q=(o+d*t)*k;const double e=sd(q,part,px);if(e<eps){const double h=std::max(4e-4,.3*px);int j;const double g[4]={sd(q+P{h,-h,-h},j,px),sd(q+P{-h,-h,h},j,px),sd(q+P{-h,h,-h},j,px),sd(q+P{h,h,h},j,px)};n=P{g[0]-g[1]-g[2]+g[3],-g[0]-g[1]+g[2]+g[3],-g[0]+g[1]-g[2]+g[3]};n=n.size()<1e-9?d*-1.:n.unit();if(n.dot(d)>-1e-4)n=(n-d*(n.dot(d)+1e-3)).unit();return true;}t+=std::max(e,eps*.6)*size;}
        return false;}
    // The brush: a stroke swells and thins, runs dry towards its end, and no two pictures are drawn alike.
    double painted(double x,double y,double high,double px)const{
        const double c=std::cos(brush.y),s=std::sin(brush.y),k=1/(high*brush.x),X=(x*c+y*s)*k+.05*(noise(x*k*2.3,y*k*2.3,int(id%991)+982)-.5),Y=(y*c-x*s)*k+.05*(noise(x*k*2.3,y*k*2.3,int(id%991)+983)-.5);if(std::abs(X)>.65||std::abs(Y)>.6)return 0;double e=1e9;int w=0;for(size_t i=0;i<sold.size();++i){const double wide=.037*brush.z*(.55+.9*noise(X*4+3*double(i),Y*4,int(id%991)+984)),f=sold[i].off(X,Y)-wide;if(f<e)e=f,w=int(i);}
        const double in=std::clamp(.5-e/k/std::max(px,.0006),0.,1.);const double dry=soft((noise(X*9+w,Y*70,985)-.50-.35*rnd(int(id),w,986))/.12)*keep(.004,px);return in*(1-.75*(1-dry)*(rnd(int(id),w,987)<.6));}
    P face(P q,P n,P d,int part,double px,P& colour,double& rough,double& metal)const{         // own light, cd/m2
        rough=.75;metal=0;const double soot=soft((q.y*size-e1.y+.09)/.10);
        if(part==Frame){colour=shape==Plain||shape==Loaf||shape==Tall||shape==Round?P{.11,.065,.035}*(.7+.6*noise(q.x/.05+q.z/.004,q.y/.004,988)):P{.045,.045,.05};const double up=shape==Round||shape==Tall||shape==Plain?1.:0.,R=std::hypot(q.x,q.z);if(up>0&&std::abs(n.y)>.9&&R<.036){colour={.3,.27,.22};return tint*(lum0*1.6);}return {0,0,0};}
        if(part==Sheet){rough=.55;metal=.35;const double rust=soft((noise(q.x/.05,q.y/.05,989)+.35*noise(q.x/.009,q.y/.009,990)-.62)/.12);colour=mix(P{.20,.21,.20},P{.21,.085,.030},rust);if(r(24)<.5)colour=mix(colour,P{.06,.20,.20},soft((noise(q.x/.07+3,q.y/.07,991)-.45)/.05));const double by=std::max(0.,.5-cog(q.x,q.y)*-22);return times(colour,tint)*(lum0*.10*std::min(1.,by));}
        if(part==Lit){colour={.55,.53,.48};const double rr=q.dot(q);return tint*(lum0*(shape==Gear?.55+1.0/sq_(1+rr/.010):9.)*(.85+.3*noise(q.x/.03,q.y/.03,992)));}
        if(part==Cork){colour=P{.33,.21,.11}*(.7+.6*noise(q.x/.004,q.y/.004+q.z/.004,993));return {0,0,0};}
        if(part==Glass){rough=.06;colour=times({.05,.06,.05},tint);const double c=std::abs(n.dot(d)),level=.012+.10*(r(25)-.5),full=soft((level-q.y)/.004+.5);const P m=P{0,-.055,0}-q;const double along=m.dot(d),near_=std::sqrt(std::max(0.,m.dot(m)-along*along)),core=2.6*std::exp(-sq_(near_/.020))+.55*std::exp(-near_/.05);const double grime=1-.45*soft((noise(q.x/.03+q.z/.03,q.y/.05,994)-.55)/.2);
            const double a=std::atan2(q.x,q.z)*.086,tag=plate_(a,q.y+.055,.038,.045,.004);P v=mix(P{1,1,1},tint,.75)*(lum0*(.12+core)*(full>0?1:.35));v=mix(v,tint*(lum0*(.35*c*c+core)),full)*grime;if(tag<0&&std::cos(std::atan2(q.x,q.z))>0){colour={.55,.48,.36};rough=.8;v=tint*(lum0*.30*(.8+.4*noise(a/.02,q.y/.02,995)))*(1-.85*painted(a,q.y+.055,.075,px));}return v;}
        if(part==Cloth){rough=.9;const int side=q.z<0,i=int(std::lround(q.x/.055));const double w=r(60+i+10*side);const P dye[4]={{.70,.10,.05},{.75,.52,.14},{.08,.22,.42},{.62,.58,.48}};const P c=dye[int(w*3.999)];const double D=P{q.x,q.y-.03,q.z}.dot(P{q.x,q.y-.03,q.z}),thread=1+.25*keep(.0022,px)*std::cos(q.x*2*M_PI/.0022)*std::cos(q.y*2*M_PI/.0022),hem=band(q.y-.215+.33+.12*r(30+i+10*side)-.018,.0016,px);colour=c*.8;return times(tint,even(c)*.5+P{.5,.5,.5})*(lum0*lum(c)*3.2*thread*(1-.5*hem)*(.12+1.3/sq_(1+D/.008)));}
        // Paper: lamp inside, grain, patches, soot above, a tide mark below, wires and ribs, brushwork.
        const double near0=shape==Fish?.05:shape==Loaf?.06:shape==Tall?.08:.13,D=q.dot(q);double v=.32+.98/sq_(1+std::max(0.,D-near0*near0)/.014);double u=q.x,y=q.y;bool drawn=true;double high=.20,dark=0;P wash{1,1,1};
        if(shape==Plain){const bool front=std::abs(n.z)>std::abs(n.x);u=front?(n.z>0?q.x:-q.x):(n.x>0?-q.z:q.z);drawn=front;}else if(shape==Tall||shape==Round){const double a=std::remainder(std::atan2(q.x,q.z),M_PI);u=a*(shape==Tall?.08:.165);high=shape==Tall?.13:.17;}
        v*=1+.12*keep(.02,px)*(noise(u/.010,y/.05,972)-.5)+.14*(noise(u/.09,y/.09+q.z*3,973)-.5);const double wire=shape==Fish?band(wave_(q.x/.047)*.047,.0011,px):shape==Loaf?band(wave_(q.x/.058)*.058,.0011,px):shape==Tall?band(wave_(q.y/.034)*.034,.0010,px):shape==Round?band(wave_(q.y/.026)*.026,.0010,px):.7*band(wave_(y/.0475)*.0475,.0010,px);v*=1-.55*wire;
        if(patch.z>0){const double e=plate_(u-patch.x,y-patch.y*(shape==Loaf?.3:1),.030+.02*r(26),.024+.02*r(27),.004)-.004*(noise(u/.012,y/.012,996)-.5);v*=1-.30*std::clamp(.5-e/std::max(px,.0008),0.,1.)-.22*band(e,.0014,px);wash=mix(wash,P{1.,.90,.72},e<0);}
        v*=(1-.62*soot*(.55+.9*noise(u/.04,y/.03,997)))*(1-.32*soft((e0.y+.05-y*size)/.05)*(.4+noise(u/.03,2,974)));
        if(shape==Fish){const double s=(q.x+.24)/.42,ry=girth(q.x),h=q.y/ry;if(s>.05&&s<.70){const double row=s*13,c=wave_(q.y/.030+.5*(int(std::floor(row))&1)),a=wave_(row)+1.1*c*c-.1;dark+=.62*band(a,.055*brush.z,px/.032)*keep(.02,px)*(noise(row,q.y/.03,998)>.25);}dark+=.85*band(std::hypot(q.x-.135,q.y-.018)-.013,.0035,px)+(std::hypot(q.x-.135,q.y-.018)<.0065)*.9+.7*band(s-.79-.05*(1-h*h),.004,px)*(std::abs(h)<.75)*.42/.42;if(q.x<-.235)dark+=.45*band(wave_((std::abs(q.y)/(.02+.72*(-.225-q.x)))*4),.10,px*40)*keep(.012,px);wash=mix(wash,P{1.,.42,.22},.65*soft((h-.05)/.6)*(r(28)<.7));drawn=false;}
        if(shape==Loaf){const double a=wave_((q.x+.45*q.z)/.115),cut=soft((.20-std::abs(a))/.05)*soft((q.y-.02)/.05);wash=mix(mix(P{1.,.74,.42},P{.55,.23,.06},soft((q.y+.03)/.10)),P{1.,.88,.66},cut);dark+=.55*band(std::abs(a)-.20,.018,px/.115)*soft((q.y-.03)/.03);drawn=false;}
        P c=times(tint,wash)*(lum0*v);colour=times(P{.52,.46,.36},wash)*(1-.6*soot);if(drawn)dark+=.92*painted(u,shape==Tall?y-.10:y,high,px);if((shape==Plain&&!drawn)||(shape==Tall&&y<.02)){int w=0;const double k=shape==Tall?.62:1.,e=(word.near((shape==Tall?y+.13:u)/k,(shape==Tall?-u:y)/k,w)-.0052-.0016*(noise(u/.02,y/.02,975)-.5))*k;dark+=.9*std::clamp(.5-e/std::max(px,.0006),0.,1.);}
        dark=std::clamp(dark,0.,1.);colour=mix(colour,ink,dark);return mix(c,times(c,ink*.9),dark);
    }
    bool trace(P o,P d,double from,double far,double pixel,Shine& s)const override{
        int i=-1;bool hit=body.trace(o,d,from,far,pixel,s,i);const double top=drop+e1.y;const auto in=[&](P v){return P{v.dot(X),v.dot(Y),v.dot(Z)};};P a=in(o-hang);a.y+=top;const P b=in(d);double t;P q,n;int part=0;if(!march(a,b,from,hit?s.t:far,pixel,t,q,n,part))return hit;
        const double px=std::max(1e-5,t*pixel/std::max(.25,std::abs(n.dot(b)))/size),k=keep(.08,px);s=Shine{};s.t=t;s.flat=s.normal=X*n.x+Y*n.y+Z*n.z;P v=face(q,n,b,part,px,s.colour,s.rough,s.metal);s.glow=mix(mix(side,front,b.z*b.z),v,k)*unit_;return true;
    }
};
}
