// civ-sward.hpp   UPRIGHT BLADES in the shading of a meadow. The ray is followed through the thin layer that the plants fill, front to back, so that blades stand in front of each other
// from every angle, also when one looks across the land. Far away (a blade narrower than 1.5 pixels) only turf() is left, four soft layers from 9 cm down; nothing jumps.
//   sward(plant, a, b, va, vb, vn, foot, seed)   a, b: where the ray meets the ground, in the ground's own metres; va, vb, vn: direction of the ray there (unit, vn along the ground's normal, < 0);
//   foot: size of the pixel across the ray in metres. tone and tint are factors on the material's colour with mean 1; da, db: tilt of what is seen, as in civ-fine-ground.hpp.
#pragma once
#include <array>
#include "civ-fine-ground.hpp"
namespace peri_fine {
// Low growth, lengths in metres. Where real plants stand (nature, beds) set tallest = 0: then there are no stalks, the seed heads and flowers are the real plants' own.
struct Plant {double low=.03,high=.12,wide=.0048,lean=.032,tallest=.30,dry=.16,seed=.50,flower=0;double dead[3]={1.50,1.24,.88},bloom[3]={3.2,2.6,.9};
    double cover=1;int kind=0;      // cover: share of the cells that carry a plant, down to .3; kind: row of TABLE, 0 meadow with stalks, 1 without
    // What grows here, from the plant community of the place: straw: share of dry growth, cover: its density. The colour itself is the material's own.
    static Plant local(bool stalks,double straw,double cover){Plant g;if(!stalks){g.tallest=0;g.kind=1;}g.dry=std::clamp(straw,0.,1.);g.cover=std::clamp(cover,.3,1.);return g;}
    double dead_()const{return dry<.3?dry*dry/.42:dry<.7?(dry-.15)/.7:1-(1-dry)*(1-dry)/.42;}};      // of the stalks seed: share with seed heads, flower: with a flower
struct Seen {double tone=1,tint[3]={1,1,1},da=0,db=0;};
constexpr double STEP=.022,STALK=.055;      // one leaf in each cell of the first size, one stalk in each of the second
// Mean colour by kind, cover (.3 .65 1), dead share (0 1) and sine of the view above the ground (.05 .1 .2 .4 .7 1), from sward-table.cpp: the picture keeps the brightness and hue it has from afar.
constexpr double SINE[7]={.05,.1,.2,.4,.55,.7,1};
constexpr float TABLE[2][3][2][7][3]=
#include "civ-sward-table.inc"
;
inline double swardMean(const Plant& g,double sn,int m){
    int i=0;while(i<5&&sn>SINE[i+1])++i;const double t=std::clamp((sn-SINE[i])/(SINE[i+1]-SINE[i]),0.,1.),v=std::clamp((g.cover-.3)/.35,0.,2.),d=g.dead_();const int c=v>=1?1:0;const double f=v-c;
    const auto at=[&](int q){const auto& T=TABLE[g.kind][q];const double x=T[0][i][m]+(T[0][i+1][m]-T[0][i][m])*t,y=T[1][i][m]+(T[1][i+1][m]-T[1][i][m])*t;return x+(y-x)*d;};return at(c)*(1-f)+at(c+1)*f;}
inline unsigned mix(int a,int b,unsigned c){unsigned h=unsigned(a)*0x9e3779b1u^unsigned(b)*0x85ebca6bu^c*0xc2b2ae35u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;return h;}
inline const std::array<std::array<double,2>,256>& compass(){static const auto t=[]{std::array<std::array<double,2>,256> q{};for(int i=0;i<256;++i)q[size_t(i)]={std::cos(i*M_PI/128),std::sin(i*M_PI/128)};return q;}();return t;}
// The meadow without single blades: soft layers, each turned against the last so that no grid shows, each gone by itself before it is finer than a pixel.
inline Fine turf(double a,double b,double px,unsigned seed){
    Fine f;double size=.090,w=.44,c=1,s=0;for(int o=0;o<4;++o){const double k=keep(size,px);if(k<=0)break;const double x=(a*c+b*s)/size,y=(b*c-a*s)/size;const Wave n=wave(x+3.7*o,y-1.9*o,seed+unsigned(o));f.tone+=k*w*n.v;f.da+=k*.35*(n.x*c-n.y*s);f.db+=k*.35*(n.x*s+n.y*c);size*=.47;w*=.85;const double t=c*.7986-s*.6018;s=s*.7986+c*.6018;c=t;}return f;}
inline Seen sward(const Plant& g,double a,double b,double va,double vb,double vn,double foot,unsigned seed,bool raw=false){
    Seen s;const double sn=std::clamp(-vn,.04,1.),cs=std::sqrt(1-sn*sn),k=keep(g.wide/1.125,foot),vh=std::hypot(va,vb);const Fine far=turf(a,b,foot/std::max(.15,sn),seed);
    if(k<=0){s.tone=far.tone;s.da=far.da;s.db=far.db;return s;}
    // Tx, Ty: towards the eye along the ground; Nx, Ny: to the side.
    const double Tx=vh>1e-6?-va/vh:1,Ty=vh>1e-6?-vb/vh:0,Nx=-Ty,Ny=Tx,half=.5*std::max(foot,1e-5),run=sn/std::max(cs,1e-3);const bool alongA=std::abs(Tx)>=std::abs(Ty);const double Tp=alongA?Tx:Ty,Tq=alongA?Ty:Tx,slope=Tq/Tp;const int go=Tp>0?-1:1;
    const auto& way=compass();double open=1,tint[3]={0,0,0},da=0,db=0;
    const double low_=soft((sn-.40)/.35);      // looked at from above, the short second growth between the leaves shows; from the side the leaves hide it
    const auto one=[&](int i,int j,double cell,bool stalk,bool under,double reach,double ray){
        const unsigned h1=mix(i,j,seed+(stalk?503:under?811:201));if(g.cover<1&&(h1*0x9e3779b1u>>24)>=255.*g.cover)return;const double ra=(i+(h1>>8&255)/255.)*cell-a,rb=(j+(h1>>16&255)/255.)*cell-b,x0=ra*Nx+rb*Ny;if(std::abs(x0)>reach)return;
        const unsigned h3=mix((i+int(h1&3))>>3,(j+int(h1>>2&3))>>3,seed+409);const double r3=(h1>>24)/255.,clump=stalk?1:.55+.45*(h3&255)/255.,high=stalk?g.high+(g.tallest-g.high)*r3:(g.low+(g.high-g.low)*r3)*clump*(under?.62*std::clamp(2.2*low_-1.2*r3,0.,1.):1);if(high<ray||high<.004)return;
        const unsigned h2=mix(i,j,seed+(stalk?607:under?907:307));const double s1=(h2>>8&255)/255.,s2=(h2>>16&255)/255.,s3=(h2>>24)/255.;
        // The way this plant leans, and how far: neighbours lie roughly the same way. It belongs to the plant, not to the ray, or blades would bend with the view.
        const unsigned big=mix((i+int(h1&15))>>6,(j+int(h1>>4&15))>>6,seed+443);const auto& w_=way[size_t(((big&255)+(h3>>8&63)+((h2&255)*3>>2))&255)];const double la=w_[0],lb=w_[1],out=g.lean*(.35+.65*s1),ln=(la*Nx+lb*Ny)*out,lu=(la*Tx+lb*Ty)*out;
        const bool head=stalk&&s3<g.seed,flower=stalk&&!head&&s3<g.seed+g.flower;const double wide=stalk?.34*g.wide:g.wide*(.65+.70*s2),least=.62*foot,most=std::max(least,.5*(head?1.3*g.wide:flower?2.6*g.wide:wide))+half;
        if(std::min(x0,x0+ln)>most||std::max(x0,x0+ln)<-most)return;
        // Seen along the ray: x to the side, y upwards; the ray itself is the origin. The blade is a bow of four pieces.
        const double u0=ra*Tx+rb*Ty;double px=x0,py=-u0*sn,best=1e9,at=0,sign=0;
        for(int n=1;n<=4;++n){const double t=.25*n,t2=t*t,X=x0+ln*t2,Y=high*(t-.22*t2)*1.28*cs-(u0+lu*t2)*sn;
            if(std::min(px,X)<most&&std::max(px,X)>-most&&std::min(py,Y)<most&&std::max(py,Y)>-most){const double ex=X-px,ey=Y-py,w=std::clamp(-(px*ex+py*ey)/std::max(1e-12,ex*ex+ey*ey),0.,1.),cx=px+w*ex,cy=py+w*ey,dd=cx*cx+cy*cy;if(dd<best){best=dd;at=.25*(n-1+w);sign=ex*py-ey*px>0?1:-1;}}px=X;py=Y;}
        if(best>=most*most)return;
        const double d=std::sqrt(best),ear=(at-.88)/.12,body=.5*(head&&at>.76?std::max(wide,1.3*g.wide*std::sqrt(std::max(0.,1-ear*ear))):flower&&at>.93?2.6*g.wide:stalk?wide:wide*std::min(1.,.6+2*at)*std::sqrt(std::max(0.,1-at)));
        const double drawn=std::max(body,least),on=open*std::clamp((std::min(d+drawn,half)-std::max(d-drawn,-half))/(2*half),0.,1.)*std::min(1.,body/drawn)*soft((1-at)*high/std::max(foot,1e-5)+.25);if(on<=0)return;      // the tip ends softly within a pixel
        // Dark near the soil, light above; one half of the blade turned to the light, a fold in the middle; dead leaves pale and yellow.
        const double deep=.42+.58*soft(high*at/(.70*g.high)),across=std::clamp(sign*d/std::max(body,1e-4),-1.,1.),fold=1-.22*soft(1-d/std::max(.0004,.7*half))*keep(g.wide,foot);const bool dead=(h3>>16&255)/255.*.3+(h2>>4&255)/255.*.7<g.dry||g.dry>=1||head,bright=flower&&at>.93;
        const double own=deep*(.78+.44*s1)*fold*(1+.18*across);const double* c=bright?g.bloom:g.dead;for(int m=0;m<3;++m)tint[m]+=on*own*(dead||bright?c[m]:1.);
        const double turn=across*.40+(h2&1?.42:-.42),fx=-lb*turn-la*.22,fy=la*turn-lb*.22;da+=on*fx;db+=on*fy;open-=on;
    };
    // Two grids, each walked from the eye's side; rows of stalks come before the leaves that stand behind them.
    struct Grid {double cell,reach,tall,P0,Q0,side;int p,last;bool stalk,under;};
    const auto grid=[&](double cell,double reach,double tall,double longest,bool stalk,bool under){Grid q;q.under=under;q.cell=cell;q.reach=reach;q.tall=tall;q.stalk=stalk;q.P0=(alongA?a:b)/cell;q.Q0=(alongA?b:a)/cell;const double t=std::abs(Tp);q.side=reach/t/cell+.5*std::abs(slope);q.p=whole(q.P0-go*(std::min(tall/run,longest)*t+reach)/cell);q.last=whole(q.P0+go*reach/cell);return q;};
    Grid leaf=grid(STEP,g.lean+g.wide,g.high,2.4,false,false),less=grid(.0125,g.lean+g.wide,.62*g.high,.6,false,true),stem=grid(STALK,g.lean+1.3*g.wide,std::max(g.tallest,g.high),6.,true,false);const bool stalks=g.tallest>g.high;
    const auto ahead=[&](const Grid& q){return (q.p+.5-q.P0)*q.cell/Tp;};
    const auto row=[&](Grid& q){const double u=ahead(q),mid=q.Q0+slope*(q.p+.5-q.P0),ray=(u-q.reach-.5*q.cell/std::abs(Tp))*run;if(ray<=q.tall){const int to=whole(mid+q.side);for(int c=whole(mid-q.side);c<=to&&open>.05;++c)one(alongA?q.p:c,alongA?c:q.p,q.cell,q.stalk,q.under,q.reach,ray);}q.p+=go;};
    while(open>.05){Grid* next=nullptr;double most=-1e9;for(Grid* q:{&stem,&leaf,&less}){if((q->p-q->last)*go>0||q==&stem&&!stalks||q==&less&&low_<=0)continue;const double u=ahead(*q);if(u>most){most=u;next=q;}}if(!next)break;row(*next);}
    // What is left open: the lower growth and, in its gaps, the soil.
    double mat=far.tone;for(int o=0;o<3;++o){const double thin=.0036*(1-.2*o),kk=keep(thin,foot/std::max(.15,sn));if(kk<=0)break;const auto& w=way[size_t((37+o*83)&255)];const Wave bow=wave(a/.05+o,b/.05,seed+621);mat+=kk*.62*wave((a*w[0]+b*w[1])/.021,(b*w[0]-a*w[1]+.012*bow.v)/thin,seed+631+unsigned(o)).v;}      // matted old leaves
    mat=std::max(mat,.16);      // three thin layers can add up to less than nothing: a gap is dark, never negative
    for(double& m:tint)m+=open*.48*mat;if(raw){for(int m=0;m<3;++m)s.tint[m]=tint[m];return s;}
    double sum=0;for(int m=0;m<3;++m){tint[m]=far.tone*(1-k)+k*tint[m]/swardMean(g,sn,m);sum+=tint[m]/3;}s.tone=sum;for(int m=0;m<3;++m)s.tint[m]=tint[m]/std::max(sum,1e-6);
    s.da=far.da*(1-k)+k*da;s.db=far.db*(1-k)+k*db;return s;
}
// Where two kinds of ground meet: how much of its own growth a place still has, inside metres from the edge. Clumps of 10 to 30 cm reach across. For the caller, who blends towards a colour that both sides share.
inline double border(double inside,double a,double b,double px,unsigned seed){const double w=std::max(.05,px);return std::clamp((inside-.17-.22*(wave(a/.21,b/.21,seed+401).v*keep(.21,px)+.6*wave(a/.07,b/.07,seed+402).v*keep(.07,px)))/w+.5,0.,1.);}
}
