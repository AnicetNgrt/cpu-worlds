#pragma once
// Whole blocks on real plots: the layout follows from size, slope and streets; the die only sets widths and details.
// Plot: x -w/2..w/2, z 0..d, front street along z = 0. Ground before building: y = sx x + sz z. A block is turned so that it climbs away from its front (sz >= 0).
// Every house stands on a level piece of ground (Pad). Between pads and slope: walls that hold the earth, with a parapet where one could fall, and steps.
#include "floors.hpp"
#include "homes.hpp"
#include "seams.hpp"
#include "../../structure/shore_use.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
namespace civ::fresh {
struct Plot {double w,d,sx,sz;int streets;double low=0;};            // streets: 1 front, 2 right, 4 back, 8 left; low: metres the land lies lower behind a level block
struct Pad {double x0,x1,z0,z1,y,r=0;};                              // r > 0: half ring of six straight bays behind (x0, z0)
struct Blocks:Homes {
    int dress=0;                                                     // front given by the plan, 0: the die decides
    using Homes::Homes;virtual ~Blocks()=default;
    Plot plot{0,0,0,0,1};std::vector<Pad> pads;const char* layout="";int seams=0;
    static double bayRadius(double x,double z){const double a=sure::atan2(z,x),s=M_PI/6,m=(std::floor(a/s)+.5)*s;return sure::hypot(x,z)*sure::cos(a-m);}      // distance as the straight bays of a half ring see it
    double plane(double x,double z)const{return plot.sx*x+plot.sz*z;}
    double height(double x,double z)const{for(size_t i=pads.size();i--;){const Pad& p=pads[i];if(p.r>0?z>=p.z0&&bayRadius(x-p.x0,z-p.z0)<p.r:x>=p.x0&&x<=p.x1&&z>=p.z0&&z<=p.z1)return p.y;}return plane(x,z)-sunk(z);}
    double before(P p)const{const P q=out(p);return plane(q.x,q.z);}
    void pad(P a,P c,double y){const P p=out(a),q=out(c);pads.push_back({std::min(p.x,q.x),std::max(p.x,q.x),std::min(p.z,q.z),std::max(p.z,q.z),y});}
    // Wall along a..c on the border of two levels. tall > 0: at least so high over the higher side. gap: left open, g0..g1 metres from a.
    void bound(P a,P c,double tall=0,double g0=0,double g1=0,int m=Quarry){
        const P u=(c-a).unit(),n{u.z,0,-u.x};const double l=(c-a).size();std::vector<double> cut{0,l};if(g1>g0){cut.push_back(g0);cut.push_back(g1);}std::sort(cut.begin(),cut.end());
        for(size_t k=0;k+1<cut.size();++k){const double A=cut[k],B=cut[k+1];if(B-A<.05||(g1>g0&&A>=g0-.01&&B<=g1+.01))continue;const int N=std::max(1,int(std::ceil((B-A)/2.4)));
            for(int i=0;i<N;++i){const double s=A+(B-A)*i/N,e=A+(B-A)*(i+1)/N;double lo=1e9,hi=-1e9,drop=0;for(int j=0;j<=6;++j){const P p=a+u*(s+(e-s)*j/6);const P q=out(p+n*.3),r=out(p-n*.3);const double y0=height(q.x,q.z),y1=height(r.x,r.z);lo=std::min({lo,y0,y1});hi=std::max({hi,y0,y1});drop=std::max(drop,std::abs(y0-y1));}
                if(drop<.22&&tall<=0)continue;const double top=hi+std::max(tall,drop>.5?1.05:.14);const P m0=a+u*((s+e)/2);const double hw=(e-s)/2;const bool X=std::abs(u.x)>.5;b.box(m0.x-(X?hw:.18),m0.x+(X?hw:.18),lo-.5,top,m0.z-(X?.18:hw),m0.z+(X?.18:hw),m);}}
    }
    double slopeX()const{return before({1,0,0})-before({0,0,0});}double slopeZ()const{return before({0,0,1})-before({0,0,0});}
    void yard(double x0,double x1,double z0,double z1,double y,const char* use){      // a garden or yard behind one house: a bed along its end wall
        if(z1-z0>2.6)lowBed(x0+.5,x1-.5,z1-1.4,z1-.2,y,.5);{In f(b,{0,y,0},0);room({(x0+x1)/2,0,z0+std::min(1.,(z1-z0)/2)},use,true);}
    }

    // ==== RING ====================================================================================================================
    // Hoops side by side in the current frame: street line z = 0, first pier at x = 0. Each takes the height of the street at its own door.
    double hoopStrip(int n,double garden){
        const bool steep=std::abs(slopeX())>.04;const double f=steep?1.9:.4,S=HoopStep;std::vector<double> L;for(int i=0;i<n;++i)L.push_back(before({(i+.5)*S-2.7,0,0}));
        for(int i=0;i<n;++i)pad({i*S,0,0},{(i+1)*S,0,f+8+garden},L[size_t(i)]);
        for(int i=0;i<n;++i){In g(b,{(i+.5)*S,L[size_t(i)],f+4},0);hoop();}
        for(int i=0;i<=n;++i){const double p=L[size_t(std::max(0,i-1))],q=L[size_t(std::min(n-1,i))];b.box(i*S-.4,i*S+.4,std::min(p,q)-1,std::max(p,q)+5.2,f+.3,f+7.7,Concrete);if(steep)bound({i*S,0,0},{i*S,0,f+.3});if(garden>.5)bound({i*S,0,f+7.7},{i*S,0,f+8+garden},1.8,0,0,Concrete);}
        for(int i=0;i<n;++i){if(steep)bound({i*S,0,0},{(i+1)*S,0,0},0,S/2-3.6,S/2-1.8);if(garden>.5){bound({i*S,0,f+8+garden},{(i+1)*S,0,f+8+garden},1.8,0,0,Concrete);yard(i*S,(i+1)*S,f+8,f+8+garden,L[size_t(i)],"garden");}}
        return f+8+garden;
    }
    static constexpr double RowF=8;
    void ringBlock(){
        const double w=plot.w,d=plot.d,sx=std::abs(plot.sx),sz=plot.sz;const int n=std::max(1,int(w/HoopStep));
        if(sz>.1&&w>=25.5&&d>=15){                                   // half rings dug into the slope, open to the valley, one above the other
            layout="half rings";const double R=12.6,S=15.4;const int up=std::max(1,int((d+.6)/S)),wide=std::max(1,int(w/(2*R+.4)));plot.d=up*S-.3;plot.w=wide*(2*R+.4);
            for(int k=0;k<up;++k)for(int j=0;j<wide;++j){const double x=(j-(wide-1)/2.)*(2*R+.4),z=k*S+2.2,L=plane(x,z-1.1);pads.push_back({x-R-.2,x+R+.2,z-2.2,z+.02,L});pads.push_back({x,x,z,z,L,R-.22});}
            for(int k=0;k<up;++k){const double z=k*S+2.2;for(int j=0;j<wide;++j){const double x=(j-(wide-1)/2.)*(2*R+.4),L=plane(x,z-1.1);{In g(b,{x,L,z},0);arcs({0,0,0},6,R,0,M_PI/6,6,3,1,-1,false,true);for(int e:{-1,1})rail({e*6.2,3.15,.12},{e*((R-.15)/sure::cos(M_PI/12)-.03),3.15,.12});for(int e:{-1,1})lowBed(e*2.6-1.5,e*2.6+1.5,2.6,3.8,0,.5);room({0,0,1},"open court",false);rooms.back().outside=true;}}
                const double W=plot.w/2;bound({-W,0,z-2.2},{W,0,z-2.2},k?1.05:0);for(int e:{-1,1})bound({e*W,0,z-2.2},{e*W,0,z},0,.3,1.9);}
        }else if(w>=39&&d>=40&&sx<.02&&sz<.02){layout="court ring";plot.w=39.4;plot.d=40.7;In g(b,{-.2,0,19.9},0);ringPlace();
        }else if(w<22&&d>=2*HoopStep){                               // narrow and deep: hoops turned to a lane of their own
            layout="lane";const int m=int(d/HoopStep);const double lane=3.6;plot.d=m*HoopStep;In g(b,{-w/2+lane,0,plot.d},M_PI/2);hoopStrip(m,std::max(1.6,w-lane-RowF-(sz>.04?1.9:.4)));plot.w=lane+(sz>.04?1.9:.4)+RowF+std::max(1.6,w-lane-RowF-(sz>.04?1.9:.4));
        }else if(d>=22&&(plot.streets&4)){                           // two rows, backs and gardens against each other
            layout="two rows";plot.w=n*HoopStep;const double f=sx>.04?1.9:.4,g=(d-2*(f+RowF))/2;{In a(b,{-plot.w/2,0,0},0);hoopStrip(n,g);}{In a(b,{plot.w/2,0,d},M_PI);hoopStrip(n,g);}
        }else{layout="one row";plot.w=n*HoopStep;const double f=sx>.04?1.9:.4;plot.d=std::min(d,17.5);In a(b,{-plot.w/2,0,0},0);hoopStrip(n,plot.d-f-RowF);}
        done();
    }

    // ==== GARDENERS ===============================================================================================================
    // Houses side by side in the current frame. lane: level ground before the beds. garden 0: open behind. force: one height for the whole row instead of the street's at each door.
    double gardenStrip(const std::vector<double>& l,double lane,double garden,const double* force=nullptr,bool endWalls=true){
        const bool steep=!force&&std::abs(slopeX())>.04;const double f=1+(steep?std::max(lane,1.5):lane),up=slopeZ()>.06?.74:0,T=.6;const size_t n=l.size();std::vector<double> x{0},L;for(double q:l)x.push_back(x.back()+q);
        for(size_t i=0;i<n;++i)L.push_back(force?*force:before({x[i]+1.9,0,0}));
        for(size_t i=0;i<n;++i){pad({x[i],0,0},{x[i+1],0,f+Deep-.02},L[i]);if(garden>0)pad({x[i],0,f+Deep-.02},{x[i+1],0,f+Deep+garden},L[i]+up);}
        for(size_t i=0;i<n;++i){In g(b,{x[i],L[i],f},0);gardenHouse(l[i],T,up);}
        for(size_t i=0;i<=n;++i){const double p=L[i?i-1:0],q=L[std::min(n-1,i)],lo=std::min(p,q),hi=std::max(p,q);{In g(b,{0,lo,f},0);side(x[i],false,T,hi-lo);}if(steep)bound({x[i],0,0},{x[i],0,f});if(garden>0&&(endWalls||(i>0&&i<n)))bound({x[i],0,f+Deep},{x[i],0,f+Deep+garden},1.8,0,0,Brick);}
        for(size_t i=0;i<n;++i){if(steep)bound({x[i],0,0},{x[i+1],0,0},0,1.,2.8);if(garden>0){bound({x[i],0,f+Deep+garden},{x[i+1],0,f+Deep+garden},1.8,0,0,Brick);yard(x[i],x[i+1],f+Deep,f+Deep+garden,L[i]+up,"garden");}}
        return f+Deep+garden;
    }
    std::vector<double> widths(double w){const int n=std::max(1,int(w/8.6));std::vector<double> l;double s=0;for(int i=0;i<n;++i){l.push_back(d.of(8.5,9.5));s+=l.back();}const double k=std::min(9.8,w/n)*n/s;for(double& q:l)q=std::max(8.4,q*k);return l;}
    static double sum(const std::vector<double>& l){double s=0;for(double q:l)s+=q;return s;}
    void gateWall(P a,P c,bool gate){                                // garden wall between two buildings
        const P u=c-a;const double l=sure::hypot(u.x,u.z);In f(b,{(a.x+c.x)/2,a.y,(a.z+c.z)/2},sure::atan2(-u.z,u.x));std::vector<Hole> h;if(gate)h={{-.8,.8,0,2.15,2}};wall(-l/2,l/2,0,.36,-.5,2.6,h,Brick);b.box(-l/2,l/2,2.6,2.7,-.22,.22,Ashlar);
    }
    void gardenBlock(){
        const double w=plot.w,D=plot.d,sx=std::abs(plot.sx),sz=plot.sz;
        if(sz>.06&&(plot.streets&10)&&D>=26){                        // rows above one another along the contour, each with a level lane that meets the side streets
            layout="hill rows";const double lane=3.2,back=1.6,S=lane+1+Deep+back;const int k=int((D+1)/S);const auto l=widths(w);const double W=sum(l);plot.w=W;plot.d=k*S;
            for(int i=0;i<k;++i){const double z=i*S,L=plane(0,z+lane/2);In g(b,{-W/2,0,z},0);gardenStrip(l,lane,back,&L);if(i==0)bound({0,0,0},{W,0,0});for(double x:{0.,W})bound({x,0,0},{x,0,lane+1},0,lane/2-.75,lane/2+.75);}
        }else if(sz>.06&&(plot.streets&4)&&D>=26){                   // two rows; the court between them climbs in steps
            layout="stepped court";const auto l=widths(w);const double W=sum(l),court=D-2*(1+Deep),L1=plane(0,0),L2=plane(0,D)-.74;plot.w=W;In g(b,{-W/2,0,0},0);gardenStrip(l,0,0,&L1);const double z0=1+Deep,base=L1+.74,climb=L2-base;const int k=std::max(1,int(std::ceil(climb/1.5)));
            for(int i=0;i<=k;++i)pad({0,0,z0+court*i/(k+1)-(i?0:.02)},{W,0,z0+court*(i+1)/(k+1)},base+climb*i/k);{In r(b,{0,0,z0+court},0);gardenStrip(l,0,0,&L2);}
            const double s=climb/k,xs=W*d.of(.3,.7);for(int i=0;i<k;++i){const double z=z0+court*(i+1)/(k+1),y=base+s*i;bound({0,0,z},{W,0,z},0,xs-.5,xs+.5,Brick);flight({xs,y,z-run(s)+.18},0,s,1.,Ashlar);for(int e:{-1,1}){const double a=e<0?1.2:xs+2,c=e<0?xs-2:W-1.2;lowBed(a,c,z-1.3,z-.18,y,.5);}}
            for(double x:{0.,W})bound({x,0,z0},{x,0,z0+court},2.2,0,0,Brick);{In r(b,{0,base,0},0);room({W/2,0,z0+.8},"court",true);}
        }else if(w>=31&&D>=31&&sx<.02&&sz<.02&&plot.streets==15){    // streets all round: four rows like a windmill, a square in the middle
            layout="windmill";const double S=std::min(w,D);plot.w=plot.d=S;const double A=S-9.1-4.2;const std::vector<double> l{A*d.of(.48,.52)};std::vector<double> q{l[0],A-l[0]};
            {In g(b,{-S/2,0,0},0);gardenStrip(q,0,0);}{In g(b,{S/2,0,0},-M_PI/2);gardenStrip(q,0,0);}{In g(b,{S/2,0,S},M_PI);gardenStrip(q,0,0);}{In g(b,{-S/2,0,S},M_PI/2);gardenStrip(q,0,0);}
            const double h=S/2,e=h-A,g=9.1-1.2;const P c{0,0,h};for(int i=0;i<4;++i){In f(b,c,-i*M_PI/2);gateWall({-e+.3,0,-h+g-3},{h-9.1+.1,0,-h+g-3},i%2==0);}room({0,0,h-4.2},"square",true);b.ring(0,h,-.4,.5,2.2,2.2,.3,Lime);b.drum(0,h,-.4,.36,1.95,1.95,Pane);for(int e1:{-1,1})for(int e2:{-1,1}){const double x=e1*4.4,z=h+e2*4.4;lowBed(x-1.2,x+1.2,z-.8,z+.8,0,.5);b.box(x-1.2,x+1.2,-.2,.5,z+.8,z+1.04,Brick);}
        }else if(D>=26&&!(plot.streets&14)){                         // one street only: a lane runs in from it, two rows face each other across it
            layout="mews";const double lane=3.6,g=(w-lane)/2-1-Deep-(sz>.04?1.5:0);const auto l=widths(D);const double Z=sum(l);plot.d=Z;{In a(b,{-lane/2,0,0},-M_PI/2);gardenStrip(l,0,std::max(1.6,g));}{In a(b,{lane/2,0,Z},M_PI/2);gardenStrip(std::vector<double>(l.rbegin(),l.rend()),0,std::max(1.6,g));}plot.w=lane+2*(1+Deep+std::max(1.6,g)+(sz>.04?1.5:0));
        }else if(D>=26&&(plot.streets&2)&&sx<.02&&sz<.02){layout="shared court";In g(b,{0,0,15},0);gardenPlace();plot.d=30.2;const double c=(block[0]+block[1])/2;(void)c;
        }else if(D>=26&&(plot.streets&4)&&sz<=.06){                  // street before and behind: two rows, gardens against each other
            layout="two rows";const auto l=widths(w);const double W=sum(l),f=sx>.04?2.5:1.,g=(D-2*(f+Deep))/2;plot.w=W;{In a(b,{-W/2,0,0},0);gardenStrip(l,0,g);}{In a(b,{W/2,0,D},M_PI);gardenStrip(std::vector<double>(l.rbegin(),l.rend()),0,g);}
        }else{layout="one row";const auto l=widths(w);const double W=sum(l),f=sx>.04?2.5:1.;plot.w=W;plot.d=std::min(D,17.);In a(b,{-W/2,0,0},0);gardenStrip(l,0,plot.d-f-Deep);}
        done();
    }

    // ==== SHIP on a slope =========================================================================================================
    static bool folds_(){static const bool q=[]{const char* v=std::getenv("PERI_CIV_FOLDS");return v&&*v&&*v!='0';}();return q;}
    // Cloth over a line: round folds of 7 to 13 cm, each a little longer or shorter than the next. Own dice from the place of the cloth, so nothing else changes.
    void hungCloth(double x0,double x1,double y0,double y1,double z,int m){
        Dice r(uint64_t(std::llround((x0+31)*1000)*131+std::llround(y0*1000)));const double w=x1-x0,skew=r.of(-.035,.035);double x=x0;const double q=z+r.of(-.012,.012);int k=r.odds(.5)?1:-1;
        const int spans=w<.55?1:2;const double hang=r.of(.022,.05)*(spans==1?1.2:1);const auto sag=[&](double x_){const double a=std::clamp((x_-x0)/w,0.,.9999)*spans,f=a-std::floor(a);return hang*4*f*(1-f);};      // held by two or three pegs, it hangs through between them
        for(int i=0;i<=spans;++i){const double p=std::clamp(x0+w*i/spans,x0+.018,x1-.018);b.box(p-.007,p+.007,y1-.035,y1+.03,z-.013,z+.013,Timber);}
        while(x<x1-.001){double l=r.of(.07,.13);if(x+l>x1-.05)l=x1-x;const double amp=r.of(.006,.015),drop=r.of(-.008,.008);double za=0;      // one round fold: five flat strips along half a wave
            for(int i=0;i<5;++i){const double f0=i/5.,f1=(i+1)/5.,zb=k*amp*sure::sin(M_PI*f1),dx=l*(f1-f0),dz=zb-za,len=sure::hypot(dx,dz),mid=x+l*(f0+f1)/2,low=y0+skew*((mid-x0)/w-.5)+drop*sure::sin(M_PI*(f0+f1)/2)-.6*sag(mid),top=y1-sag(mid);
                bar({mid,(low+top)/2,q+(za+zb)/2},{dx/len,0,dz/len},{0,1,0},{len/2+.001,(top-low)/2,.0012},m);za=zb;}
            x+=l;k=-k;}
    }
    void shipBlock(){
        const double sx=std::abs(plot.sx),sz=plot.sz,Lr=9.5;
        // No two hulls came from the same ship: width, height and length differ, some stand back from the street, and on level rows one gap leads through to the yard.
        struct Hull {double B,H,L,back,c;};std::vector<Hull> hulls;std::vector<double> X{0};const bool gaps=sx<=.04&&sz>.02;const int open_=gaps?int(d.of(0,1.999)):-1;
        while(sx>.04||sz>.02){Hull h{};h.B=gaps?d.of(3.15,3.65):d.of(3.2,4.1);h.H=d.of(3.5,5.9);h.L=gaps?d.of(9.5,Lr+.8):Lr;h.back=gaps&&d.odds(.6)?d.of(.1,1.)*(Lr+.8-h.L):0;const double w=2*h.B+.36,free=int(hulls.size())==open_?d.of(1.6,2.2):0;if(hulls.size()>=2&&X.back()+w>plot.w)break;h.c=X.back()+w/2;hulls.push_back(h);X.push_back(X.back()+w+free);}
        const int n=int(hulls.size());if(n&&X.back()-hulls.back().c>hulls.back().B+.2)X.back()=hulls.back().c+hulls.back().B+.18;const auto apart=[&](int i){return i>=0&&i+1<n&&X[size_t(i)+1]-hulls[size_t(i)].c>hulls[size_t(i)].B+.5;};
        const auto row=[&](double f,const double* force,double back){                                    // slices side by side, each at the height of its own door
            std::vector<double> L;for(int i=0;i<n;++i)L.push_back(force?*force:before({hulls[size_t(i)].c-1.6,0,0}));for(int i=0;i<n;++i)pad({X[size_t(i)],0,0},{X[size_t(i)+1],0,f+Lr+back},L[size_t(i)]);
            for(int i=0;i<n;++i){const Hull& h=hulls[size_t(i)];Own own(*this);In g(b,{h.c,L[size_t(i)],f+h.back+h.L/2},0);std::vector<Cut> c;const int m=cols({h.L,h.B,h.H,2.75,-.5,.5,true})/2;if((i==0&&!sx)||apart(i-1))c.push_back({-1,m,1});if((i==n-1&&!sx)||apart(i))c.push_back({1,m,1});upturned(h.L,h.B,h.H,-.5,.5,2,c);}
            for(int i=0;i<n;++i)if(apart(i)){const Hull &h=hulls[size_t(i)],&k=hulls[size_t(i)+1];const double z=f+std::max(h.back,k.back)+1.6;In g(b,{0,L[size_t(i)],0},0);gateWall({h.c+h.B-.12,0,z},{k.c-k.B+.12,0,z},true);}      // the gap has a gate: the yard belongs to the row
            return L;};
        if(sx>.04){layout="stepped row";const double f=1.9,g=std::min(plot.d,18.)-f-Lr;plot.d=f+Lr+g;plot.w=X.back();In a(b,{-plot.w/2,0,0},0);const auto L=row(f,nullptr,g);
            for(int i=0;i<=n;++i){if(i==0||i==n){const double x=i?X.back()+.2:-.2;bound({x,0,0},{x,0,f+Lr/2});bound({x,0,f+Lr/2},{x,0,f+Lr+g},1.9,0,0,SheetSlate);continue;}bound({X[size_t(i)],0,0},{X[size_t(i)],0,f+.2*Lr});bound({X[size_t(i)],0,f+.8*Lr},{X[size_t(i)],0,f+Lr+g},1.9,0,0,SheetSlate);}for(int i=0;i<n;++i){bound({X[size_t(i)],0,0},{X[size_t(i)+1],0,0},0,hulls[size_t(i)].c-X[size_t(i)]-2.5,hulls[size_t(i)].c-X[size_t(i)]-.7);bound({X[size_t(i)],0,f+Lr+g},{X[size_t(i)+1],0,f+Lr+g},1.9,0,0,SheetSlate);yard(X[size_t(i)],X[size_t(i)+1],f+Lr,f+Lr+g,L[size_t(i)],"yard");}
        }else if(sz>.02){                                            // slices along the street, a shut yard behind them, whole ships lying along the contour above it
            layout="ships on the hill";plot.w=X.back();const double y=3.2,z1=.35+Lr+y,lane=2.8,L1=plane(0,0),W=plot.w,L2=plane(0,z1+lane/2);In a(b,{-W/2,0,0},0);row(.35,&L1,y);plot.d=z1+lane+8.8+1.;pad({0,0,z1},{W,0,plot.d},L2);
            bound({0,0,z1},{W,0,z1});for(double x:{-.2,W+.2}){bound({x,0,0},{x,0,.35+Lr/2});bound({x,0,.35+Lr/2},{x,0,z1},2.2,0,0,SheetSlate);bound({x,0,z1},{x,0,plot.d},0,lane/2-.7,lane/2+.7);}bound({0,0,plot.d},{W,0,plot.d});{In g(b,{0,L1,0},0);room({W/2,0,.35+Lr+1.5},"yard",true);}
            const int k[4]={Upturned,OnKeel,Stacked,Upturned};const int m=std::max(1,int(W/18.2)),r=int(d.of(0,3.999));for(int i=0;i<m;++i){In g(b,{W*(i+.5)/m,L2,z1+lane+4.4},M_PI/2);ship(k[(r+i)%4]);}
        }else{{In g(b,{0,0,18.8},0);shipPlace();}layout=plan==0?"yard with corner":plan==1?"working yard":"ship across the yard";for(int i:{2,3})block[i]+=18.8;finish();return;}
        done();
    }
    // ==== ONE SHIP ================================================================================================================
    // One house for a street that is not a row: plot.streets = type + 8 if mirrored. The plot's size follows from the ship; gate: where the path from the street comes in.
    double gate=0;
    void hullHouse(){
        const int type=plot.streets&7,s=plot.streets&8?-1:1;const double B=d.of(3.5,4.1),L=d.of(7.6,8.8),front=d.of(1.7,2.9);
        const int skin[8]={Timber,Ochre,Plaster,Sage,Brick,Pale,Rose,Timber};look.hand=s;look.front=skin[size_t(d.of(0,7.999))];look.wins=int(d.of(0,3.999));const double tall=d.of(3.9,5.);
        if(dress>0){static const int lower[10]={Timber,Ochre,Plaster,Sage,Brick,Pale,Rose,Rose,Plaster,Sage},over[10]={-1,-1,-1,-1,-1,-1,-1,Plaster,Timber,Pale};const int k=(dress-1)%10;look.front=lower[k];look.upper=over[k];}
        static const char* name[8]={"bow to the street","on its keel","half a ship","two hulls high","a pair","broadside","a slice","half, broadside"};layout=name[type];fine=.07;
        double x0=-B-.3,x1=B+.3,z1=0,door=-s*(B*.55-.5);bool flat=false;const double w=2*B+.6;      // flat: a cut end with a door towards the street, room for a porch
        if(type==0){z1=front+1.92*L;In g(b,{0,0,front+.96*L},0);whole(L,B);x0-=1.6;x1+=1.6;door=s*(B+.9);}
        else if(type==1||type==3){const double sl=1.1+run(1.35)+.6*L;z1=front+sl+.96*L;In g(b,{0,0,front+sl},0);Own own(*this);onKeel(L,B,type==3);x0-=1.2;x1+=1.2;door=0;}
        else if(type==2){z1=front+1.35*L*1.02;In g(b,{0,0,front+.081*L},0);half2(L,B,2);flat=true;}
        else if(type==4){z1=front+1.1*L;x0=-2*B-.3;x1=2*B+.3;In g(b,{0,0,front+.55*L},0);const int was=look.hand;look.hand=1;joined(2,L*1.1,B);look.hand=was;door=-B-(B*.55-.5)+.03;flat=true;}
        else if(type==5){z1=front+w;x0=-.98*L-.3;x1=.98*L+.3;In g(b,{0,0,front+w/2},s*M_PI/2);whole(L,B);door=0;}
        else if(type==6){z1=front+L*1.1;In g(b,{0,0,front+L*.55},0);Own own(*this);const int m=cols({L*1.1,B,tall,2.75,-.5,.5,true})/2;upturned(L*1.1,B,tall,-.5,.5,2,{{-1,m,1},{1,m,1}});flat=true;}
        else {z1=front+w;const double q=1.35*L*.55;x0=-q-2.;x1=q+2.;In g(b,{s*-q,0,front+w/2},s*M_PI/2);half2(L,B,2);door=s*(-q-1.1);}
        const double back=d.of(3.2,5.4),side=d.of(1.1,2.);x0-=side*(s>0?.4:1);x1+=side*(s>0?1:.4);const double D=z1+back;gate=door;
        if(flat){                                                    // porch over the door
            const int kind=int(d.of(0,2.999));const double a=door-.95,c=door+.95,deep=d.of(1.1,1.45),z=front-deep,mat=d.odds(.5)?Bark:SheetSlate;
            if(kind<2){b.box(a-.12,c+.12,2.56,2.64,z-.12,front+.1,int(mat));for(double x:{a,c}){b.box(x-.075,x+.075,-.02,.16,z-.035,z+.115,Rust);b.box(x-.06,x+.06,-.4,2.5,z-.02,z+.1,Bark);b.box(x-.05,x+.05,2.46,2.56,z-.1,front+.05,Bark);}if(kind==1)b.box(s>0?a-.03:c-.03,s>0?a+.03:c+.03,.2,2.46,z+.1,front-.05,Bark);}
            else b.tube({a,-.3,z},{a,3.1,z},{door,3.1,z},.07,Rust);
            if(kind==2)b.tube({c,-.3,z},{c,3.1,z},{door,3.1,z},.07,Rust);      // two ribs of the ship meet over the path
        }
        const auto barrel=[&](double x,double z){const double r=d.of(.26,.32),t=d.of(.75,.95);b.drum(x,z,-.1,t,r,r,Timber);b.drum(x,z,t*.25,t*.25+.05,r+.012,r+.012,Rust);b.drum(x,z,t*.75,t*.75+.05,r+.012,r+.012,Rust);};
        const auto stack=[&](double x,double z,double l){for(int j=0;j<6;++j)for(int i=0;i<int(l/.17)-(j%2);++i){const double r=d.of(.064,.08),y=.09+j*.145,p=z-l/2+.09+(i+(j%2)*.5)*.17,e=d.of(-.04,.04);b.rod({x-.45+e,y,p},{x+.45+e,y,p},r,Timber);}for(int e:{-1,1})b.box(x-.05,x+.05,-.3,1.15,z+e*(l/2+.1)-.05,z+e*(l/2+.1)+.05,Timber);};
        // A lean-to on the side away from the door: wood under a roof of plates.
        const double fx=s*(type==4?2*B+.2:type==5||type==7?x1*1.:B+.24);const bool shed=type==2||type==4||type==6;
        if(shed){const double out_=fx+s*1.7,zc=z1-2.6,a=std::min(fx,out_),c=std::max(fx,out_);for(double z:{zc-1.6,zc+1.6})b.box(out_-.06,out_+.06,-.4,2.05,z-.06,z+.06,Timber);b.box(out_-.03,out_+.03,.15,2.,zc-1.54,zc+1.54,Timber);b.box(a,c,-.4,2.2,zc+1.62,zc+1.7,Timber);
            const P p{(a+c)/2,2.3,zc};bar(p,P{1.7,-.28*s,0},{0,0,1},{.98,1.85,.03},SheetSlate);stack((a+c)/2,zc,2.6);x0=std::min(x0,a-.5);x1=std::max(x1,c+.5);}
        else stack(s*(x1-x0>12?3.2:2.6)*(door*s>0?-1:1),D-1.,3.);
        // Before the house: a bed, a bench, barrels; never on the path to the door.
        const double free0=std::max(x0+.4,door+1.3),free1=x1-.4,free2=x0+.4,free3=std::min(x1-.4,door-1.3);const bool right=free1-free0>free3-free2;const double a=right?free0:free2,c=right?free1:free3;const int thing=int(d.of(0,3.999));
        if(c-a>1.7&&front>1.6&&type!=1&&type!=3&&type!=0){if(thing==0)lowBed(a,std::min(c,a+3.6),.35,1.15,0,.42);else if(thing==1){b.box(a+.2,a+1.9,.36,.44,front-.62,front-.26,Timber);for(double x:{a+.35,a+1.65})b.box(x,x+.1,-.2,.36,front-.58,front-.3,Timber);}else if(thing==2){barrel(a+.5,front-.6);barrel(a+1.2,front-.7);}else {lowBed(a,std::min(c,a+2.4),.35,1.05,0,.35);if(c-a>3.4)barrel(c-.5,front-.6);}}
        else {barrel(x0+.7,front+1.);if(thing>1)barrel(x0+.75,front+1.75);}
        if(D-z1>2.6&&x1-x0>5)lowBed(x0+(s>0?.5:4.),x1-(s>0?4.:.5),D-1.5,D-.4,0,d.of(.3,.55));
        {In g(b,{0,0,0},0);room({x0+.8,0,D-2.2},"yard",true);}
        // Water from the plates: a gutter under both gunwales and a downpipe at the front corner. After every older draw, so the house itself stays as it was.
        const auto gutter=[&](const Ship& h,double cx,double cz,int sides_){for(int e:{-1,1})if(sides_&(e<0?1:2)){P was{};for(int i=0;i<=6;++i){const double t=std::clamp(h.t0+(h.t1-h.t0)*i/6,-.93,.93);P q=hullAt(h,t,0,e);q.x+=cx+e*.15;q.z+=cz;q.y=h.lift-.03-.012*(6-i);if(i==0)q.z-=.02;if(i){b.rod(was,q,.062,Copper);if(i%2)b.box(std::min(q.x,q.x-e*.16),std::max(q.x,q.x-e*.16),q.y-.075,q.y-.05,q.z-.02,q.z+.02,Dark);}else{b.rod({q.x,q.y,q.z+.11},{q.x,.12,q.z+.11},.043,Copper);b.rod({q.x,.14,q.z+.11},{q.x+e*.02,.07,q.z-.12},.043,Copper);for(double y:{.8,1.9})b.box(std::min(q.x,q.x-e*.14),std::max(q.x,q.x-e*.14),y,y+.03,q.z+.085,q.z+.135,Dark);}was=q;}}};
        if(type==6)gutter({L*1.1,B,tall,2.75,-.5,.5,true},0,front+L*.55,3);
        if(type==4)for(int i:{0,1})gutter({L*1.1,B,4.3,2.75,-.5,.5,true},(i-.5)*(2*B-.06),front+.55*L,i?2:1);
        if(type==2)gutter({L*1.35,B,4.6,2.75,-.06,1,true},0,front+.081*L,3);
        // An awning of cloth over the shop's window, on two arms. Own dice, only with PERI_CIV_HULLGEAR=1.
        if(gear_()&&(type==2||type==6)&&look.wins!=3){Dice r(uint64_t(std::llround(L*1000)*31+std::llround(B*1000)));const double a_=s>0?-.50:-B*.80,c_=s>0?B*.80:.50,cx=(a_+c_)/2,hw=(c_-a_)/2,out_=r.of(.95,1.2),y1=2.62,y0=y1-r.of(.26,.38);const int m=r.odds(.35)?Saffron:r.odds(.5)?Indigo:r.odds(.5)?Olive:Wool;
            bar({cx,(y0+y1)/2,front-.13-out_/2},{1,0,0},{0,y0-y1,-out_},{hw,sure::hypot(y1-y0,out_)/2,.008},m);b.box(a_,c_,y0-.17,y0+.005,front-.142-out_,front-.128-out_,m);b.rod({a_-.03,y1-.02,front-.15},{c_+.03,y1-.02,front-.15},.024,Rust);b.rod({a_-.03,y0-.015,front-.13-out_},{c_+.03,y0-.015,front-.13-out_},.018,Rust);
            for(double x:{a_-.02,c_+.02}){b.rod({x,y1-.55,front-.10},{x,y0-.015,front-.13-out_},.014,Rust);b.box(x-.03,x+.03,y1-.62,y1+.04,front-.16,front-.10,Rust);}}
        // What people leave before the house, another thing at each: 0 bench and pots, 1 washing, 2 handcart, 3 crates and a ladder.
        if(flat&&c-a>1.7){const int life=int((unsigned(type)*3u+unsigned(d.of(0,3.999)))%4u);const double w0=a+.15,zw=front-.12;const bool bedded=thing==0||thing==3;const double lo_=bedded?1.2:.3;
            if(life==0&&zw-.42>lo_&&thing!=1){b.box(w0,w0+1.5,.40,.45,zw-.40,zw-.04,Timber);b.box(w0,w0+1.5,.62,.80,zw-.05,zw-.02,Timber);for(double x:{w0+.12,w0+1.30}){b.box(x,x+.08,-.2,.40,zw-.37,zw-.07,Timber);b.box(x+.01,x+.07,.45,.82,zw-.02,zw+.01,Timber);}if(c-w0>2.1)b.drum(w0+1.8,zw-.25,-.05,.33,.13,.17,Clay);}
            else if(life==1){const double e1=std::min(c-.1,w0+3.2),z=bedded?1.32:zw-.45;for(double x:{w0,e1})b.rod({x,-.4,z},{x,2.12,z},folds_()?.026:.045,Timber);b.tube({w0,2.05,z},{(w0+e1)/2,1.96,z},{e1,2.05,z},.012,Dark);const int cloth_[4]={Wool,Indigo,Saffron,Olive};double x=w0+.2;while(x<e1-.6){const double l=d.of(.38,.8),h=d.of(.5,1.05);const int m=cloth_[size_t(d.of(0,3.999))];if(x+l>e1-.12)break;if(folds_())hungCloth(x,x+l,1.985-h,2.005,z,m);else b.box(x,x+l,1.985-h,2.005,z-.011,z+.011,m);x+=l+d.of(.1,.35);}}
            else if(life==2&&!bedded){const double z=.75,x=w0+.35;b.box(x,x+1.25,.50,.55,z-.36,z+.36,Timber);for(int e:{-1,1}){b.box(x,x+1.25,.55,.80,z+e*.345-.015,z+e*.345+.015,Timber);b.rod({x+.55,.36,z+e*.41},{x+.55,.36,z+e*.47},.36,Timber);b.rod({x+.55,.36,z+e*.40},{x+.55,.36,z+e*.49},.06,Rust);b.rod({x+1.2,.53,z+e*.28},{x+1.95,.60,z+e*.24},.025,Timber);b.box(x+1.05,x+1.11,-.02,.50,z+e*.25-.03,z+e*.25+.03,Timber);}b.rod({x+.55,.36,z-.41},{x+.55,.36,z+.41},.03,Rust);b.box(x+.1,x+.62,.55,.86,z-.25,z+.2,Cast);}
            else {double x=w0;for(int i=0;i<3&&x+.6<c;++i){const double l=d.of(.42,.58),h=d.of(.28,.42),q=d.of(.02,.10);b.box(x,x+l,-.02,h,zw-.42-q,zw-q,Timber);b.box(x-.015,x+l+.015,h*.7,h*.7+.05,zw-.435-q,zw+.015-q,Timber);if(i==0)b.box(x+.05,x+l-.06,h,h+.26,zw-.38-q,zw-.06-q,SheetOchre);x+=l+d.of(.12,.3);}
                if(c-a>2.6)for(int e:{0,1})b.rod({c-.75+e*.38,-.05,zw-.42},{c-.75+e*.38,2.45,zw+.06},.024,Timber);if(c-a>2.6)for(int i=1;i<8;++i){const double t=i/8.;b.rod({c-.75,-.05+2.5*t,zw-.42+.48*t},{c-.37,-.05+2.5*t,zw-.42+.48*t},.016,Timber);}}
        }
        plot.w=x1-x0;plot.d=D;block[0]=x0;block[1]=x1;block[2]=0;block[3]=D;pads.push_back({x0,x1,0,D,0});finish();
    }
    // What stands between the houses. 16 well, 17 washing roof, 18 garden, 19 a ship being taken apart, 20 shed.
    void frame(double x0,double x1,double D){plot.w=x1-x0;plot.d=D;block[0]=x0;block[1]=x1;block[2]=0;block[3]=D;pads.push_back({x0,x1,0,D,0});finish();}
    // Loose pieces on sloping paving. rise: ground at x, z over the lowest corner of the piece's own ground W x D
    double rise(double x,double z,double W,double D)const{return plane(x,z)-std::min({0.,plane(W,0),plane(0,D),plane(W,D)});}
    void lift(size_t from,size_t to,double y){if(y!=0)for(size_t i=from;i<to;++i)b.all[i].c.y+=y;}
    void stand(size_t from,double W,double D){if(plot.sx!=0||plot.sz!=0)for(size_t i=from;i<b.all.size();++i)b.all[i].c.y+=rise(b.all[i].c.x,b.all[i].c.z,W,D);}      // each on the ground under its own middle, upright
    template<class F> void goods(F make){Build t;t.at=b.at;t.yaw=b.yaw;make(t);b.all.insert(b.all.end(),t.all.begin(),t.all.end());}      // the quay's crates and barrels are made for a kit with copies
    void lean(size_t from,double W,double D){                       // the whole piece follows the slope
        if(plot.sx==0&&plot.sz==0)return;const P n=P{-plot.sx,1,-plot.sz}.unit(),u=P{1,plot.sx,0}.unit(),w=u.cross(n);const double y=rise(0,0,W,D);const auto t=[&](P a){return u*a.x+n*a.y+w*a.z;};
        for(size_t i=from;i<b.all.size();++i){Solid& q=b.all[i];q.c=t(q.c);q.c.y+=y;q.u=t(q.u);q.v=t(q.v);q.w=t(q.w);}}
    void hullThing(){
        const int type=plot.streets;const auto post=[&](double x,double z,double y){b.box(x-.07,x+.07,-.5,y,z-.07,z+.07,Timber);};
        if(type==16){layout="well";const double z=1.7;b.ring(0,z,-.5,.72,1.05,1.05,.22,Quarry);b.ring(0,z,.72,.8,1.1,1.1,.3,Ashlar);b.drum(0,z,-.45,.3,.82,.82,Pane);for(int e:{-1,1})post(e*1.25,z,2.5);b.rod({-1.35,2.1,z},{1.35,2.1,z},.07,Timber);b.rod({-.25,2.1,z},{.25,2.1,z},.13,Cloth);b.rod({0,2.,z},{0,1.05,z},.012,Cloth);b.drum(0,z,.82,1.08,.13,.16,Bronze);
            for(int e:{-1,1})bar({0,2.72,z+e*.46},{0,-.32*e,1.},{1,0,0},{.55,1.6,.03},SheetSlate);b.rod({-1.6,2.9,z},{1.6,2.9,z},.05,Copper);
            const double x=1.9;b.box(x,x+2.1,-.3,.16,z-.42,z+.42,Quarry);b.box(x,x+2.1,.16,.55,z-.42,z-.3,Quarry);b.box(x,x+2.1,.16,.55,z+.3,z+.42,Quarry);b.box(x,x+.12,.16,.55,z-.3,z+.3,Quarry);b.box(x+1.98,x+2.1,.16,.55,z-.3,z+.3,Quarry);b.box(x+.12,x+1.98,.16,.47,z-.3,z+.3,Pane);      // the trough for the animals
            frame(-1.9,4.4,3.4);
        }else if(type==17){layout="washing roof";const double W=5.6,D=3.2;for(double x:{.2,W/2,W-.2})for(double z:{.25,D-.25})post(x,z,z<1?2.25:2.65);for(double z:{.25,D-.25})b.box(0,W,z<1?2.25:2.65,z<1?2.37:2.77,z-.06,z+.06,Timber);bar({W/2,2.6,D/2},{0,.4,D-.5},{1,0,0},{D/2+.25,W/2+.3,.03},SheetOchre);
            for(int i=0;i<2;++i){const double x=.7+i*2.3;b.box(x,x+1.9,-.3,.2,.9,1.9,Quarry);b.box(x,x+1.9,.2,.66,.9,1.02,Quarry);b.box(x,x+1.9,.2,.66,1.78,1.9,Quarry);b.box(x,x+.12,.2,.66,1.02,1.78,Quarry);b.box(x+1.78,x+1.9,.2,.66,1.02,1.78,Quarry);b.box(x+.12,x+1.78,.2,.55,1.02,1.78,Pane);}b.box(.6,W-.6,.38,.45,D-.62,D-.25,Timber);for(double x:{.8,W/2,W-.9})b.box(x,x+.1,-.2,.38,D-.56,D-.3,Timber);b.rod({.25,1.9,D-.25},{W-.25,1.9,D-.25},.012,Cloth);for(int i=0;i<4;++i){const double x=1.+i*1.05+d.of(-.1,.1),l=d.of(.45,.85);b.box(x,x+.62,1.9-l,1.9,D-.262,D-.238,i%2?Wool:Cloth);}
            frame(-.3,W+.3,D);
        }else if(type==18){layout="garden";const double W=d.of(7.,9.),D=d.of(6.,8.);gate=W-1.05;const int n=int((D-1.2)/1.7);for(int i=0;i<n;++i)lowBed(.9,W-1.9,.9+i*1.7,1.95+i*1.7,0,d.of(.25,.45));for(double z=.2;z<D-.1;z+=(D-.4)/3)for(double x:{.15,W-.15})post(x,z,1.15);for(double x:{.15,W-.15})for(double y:{.5,1.})b.box(x-.03,x+.03,y,y+.1,.2,D-.2,Timber);for(double y:{.5,1.})b.box(.15,W-.15,y,y+.1,D-.23,D-.17,Timber);
            b.drum(W-.9,D-.9,-.1,.85,.34,.34,Timber);b.drum(W-.9,D-.9,.85,.87,.29,.29,Pane);frame(0,W,D);
        }else if(type==19){layout="ship taken apart";const double B=3.4,Z=12;b.box(-.22,.22,-.1,.5,1.2,Z-.6,Timber);for(int i=0;i<7;++i){const double z=2.+i*1.5,k=i==0?.55:i==6?.7:1;for(int e:{-1,1})if(!(i==3&&e>0))b.tube({0,.45,z},{e*B*.75*k,.4,z},{e*B*k,d.of(2.1,3.3),z},.1,Rust);}for(int i=1;i<6;++i)b.box(-.5,.5,-.4,.02,1.6+i*1.7,2.+i*1.7,Quarry);
            for(int i=0;i<3;++i)bar({-B*.985-.1,1.6+.02*i,3.5+i*1.5},{0,0,1},{.18,1,0},{.82,.7,.016},i==1?SheetRed:SheetOchre);for(int i=0;i<6;++i)b.box(B+.8,B+2.3,.02+i*.07,.06+i*.07,4+d.of(0,.25),6.2+d.of(0,.25),i%3==1?Rust:Sheet);for(int e:{-1,1})b.box(B+.9,B+1.05,-.2,.02,4.3+(e>0)*1.5,4.45+(e>0)*1.5,Timber);b.box(B+.9,B+2.1,.8,.88,8,10.4,Timber);for(double x:{B+1.,B+1.9})for(double z:{8.2,10.2})b.box(x,x+.1,-.2,.8,z-.05,z+.05,Timber);frame(-B-.9,B+2.7,Z);
        }else if(type==21){layout="handcart";const double x=.15,z=.55;const auto wheel=[&](double cz){const P c{x+.62,.36,cz};for(int i=0;i<8;++i){const double a=i*M_PI/4,m=a+M_PI/8,e=a+M_PI/4,R=.335,Q=R/sure::cos(M_PI/8);b.tube(c+P{R*sure::cos(a),R*sure::sin(a),0},c+P{Q*sure::cos(m),Q*sure::sin(m),0},c+P{R*sure::cos(e),R*sure::sin(e),0},.025,Rust);}for(int i=0;i<4;++i){const double a=.3+i*M_PI/4;b.rod(c-P{.32*sure::cos(a),.32*sure::sin(a),0},c+P{.32*sure::cos(a),.32*sure::sin(a),0},.014,Timber);}b.rod(c-P{0,0,.05},c+P{0,0,.05},.05,Dark);};
            for(int e:{-1,1}){wheel(z+e*.45);b.box(x,x+1.3,.52,.57,z+e*.36-.03,z+e*.36+.03,Timber);for(int j=0;j<2;++j)b.box(x,x+1.3,.62+j*.13,.735+j*.13,z+e*.385-.012,z+e*.385+.012,Timber);for(double q:{.08,.65,1.22})b.box(x+q-.025,x+q+.025,.55,.88,z+e*.36-.012,z+e*.36+.012,Timber);b.rod({x+1.25,.55,z+e*.34},{x+2.05,.72,z+e*.30},.022,Timber);b.box(x+1.02,x+1.07,-.12,.53,z+e*.30-.025,z+e*.30+.025,Timber);}
            b.rod({x+.62,.36,z-.45},{x+.62,.36,z+.45},.022,Rust);for(int i=0;i<8;++i)b.box(x+i*.1625,x+i*.1625+.155,.57,.59,z-.36,z+.36,Timber);b.box(x-.012,x+.012,.60,.86,z-.37,z+.37,Timber);
            if(d.odds(.6)){for(int i=0;i<3;++i){const double q=d.of(-.03,.03);b.box(x+.1,x+1.65+q,.59+i*.045,.63+i*.045,z-.30+i*.03,z-.08+i*.03,Bark);}b.box(x+.35,x+.80,.59,.86,z+.02,z+.32,Timber);}else for(double q:{.32,.82})b.loft(.59,.92,{x+q,z,.15,.15,.07},{x+q,z,.21,.21,.10},Timber);
            lean(0,2.35,1.1);frame(0,2.35,1.1);
        }else if(type==22){layout="washing line";const double W=3.3,z=.35;for(double x:{.1,W-.1}){b.rod({x,-.4,z},{x,2.05,z},.045,Timber);b.rod({x,2.0,z-.26},{x,2.0,z+.26},.028,Timber);}for(int e:{-1,1}){const double q=z+e*.22;b.tube({.1,2.03,q},{W/2,1.93,q},{W-.1,2.03,q},.007,Wool);const int cloth_[5]={Wool,Indigo,Saffron,Olive,Wool};double x=.3+d.of(0,.25);while(x<W-.75){const double l=d.of(.34,.85),h=d.of(.45,1.15);const int m=cloth_[size_t(d.of(0,4.999))];if(x+l>W-.25)break;const double dip=.05*4*((x+l/2)/W)*(1-(x+l/2)/W);if(folds_())hungCloth(x,x+l,2.03-dip-h,2.035-dip,q,m);else b.box(x,x+l,2.03-dip-h,2.035-dip,q-.007,q+.007,m);for(double k:{x+.05,x+l-.05})b.box(k-.008,k+.008,1.99-dip,2.06-dip,q-.014,q+.014,Timber);x+=l+d.of(.06,.45);}}
            lift(0,b.all.size(),rise(W/2,z,W,.7));const size_t k_=b.all.size();b.loft(-.02,.30,{W*.55,z,.20,.16,.05},{W*.55,z,.27,.21,.06},Timber);b.put(Oval,{W*.55,.29,z},{.21,.07,.16},Wool);
            stand(k_,W,.7);frame(0,W,.7);
        }else if(type==23||type==25){layout="workbench";const double W=1.9,z0=.1,z1=.66;for(int i=0;i<4;++i)b.box(0,W,.80,.86,z0+i*.14,z0+i*.14+.135,Timber);for(double x:{.12,W-.12})for(double z:{z0+.08,z1-.08})b.box(x-.045,x+.045,-.15,.80,z-.045,z+.045,Timber);b.box(.12,W-.12,.20,.23,z0+.06,z1-.06,Timber);for(double z:{z0+.08,z1-.08})b.box(.1,W-.1,.70,.78,z-.02,z+.02,Timber);
            b.box(.10,.30,.86,.96,z0-.05,z0+.09,Dark);b.box(.10,.30,.86,1.00,z0+.13,z0+.17,Dark);b.rod({.20,.92,z0-.20},{.20,.92,z0+.15},.013,Rust);b.rod({.10,.92,z0-.19},{.30,.92,z0-.19},.009,Dark);      // vice
            b.rod({.62,.875,.22},{.92,.875,.30},.014,Timber);b.box(.90,.98,.86,.90,.25,.37,Dark);b.box(1.05,1.50,.861,.864,.42,.52,SheetBare);b.box(1.48,1.60,.86,.885,.41,.53,Timber);b.drum(1.68,.26,.86,.98,.05,.05,Rust);for(int i=0;i<4;++i)b.rod({1.68+.02*(i%2),.90,.25+.012*i},{1.66+.03*(i%2),1.10+.02*i,.22+.03*i},.006,i%2?Timber:Dark);      // hammer, saw, tin of files
            b.box(.45,.75,.23,.45,.22,.52,Timber);lift(0,b.all.size(),rise(W/2,(z0+z1)/2,W+.5,.78));const size_t k_=b.all.size();b.loft(-.05,.27,{W+.28,.35,.12,.12,.05},{W+.28,.35,.155,.155,.065},Dark);b.tube({W+.13,.26,.35},{W+.28,.52,.35},{W+.43,.26,.35},.006,Dark);for(int i=0;i<3;++i)b.box(.95+i*.19,1.12+i*.19,-.02,(type==25?.48:1.75)+d.of(-.2,.3)*(type==25?.4:1.),.71+i*.004,.735+i*.004,i==1?Bark:Timber);      // box, pail, boards at the wall; 25 stands behind a low garden wall: short offcuts only
            stand(k_,W+.5,.78);frame(0,W+.5,.78);
        }else if(type==24){layout="pots";double x=.05;for(int i=0;i<4;++i){const double r=d.of(.12,.24),h=r*d.of(1.3,2.),z=.30+d.of(-.05,.05);x+=r;const int m=d.odds(.6)?Clay:d.odds(.5)?Timber:Rust;b.loft(-.02,h,{x,z,r*.72,r*.72,r*.32},{x,z,r,r,r*.44},m);b.loft(h-.04,h+.015,{x,z,r+.018,r+.018,r*.46},{x,z,r+.018,r+.018,r*.46},m);b.loft(h-.02,h+.018,{x,z,r-.03,r-.03,r*.40},{x,z,r-.03,r-.03,r*.40},Earth);bed({x,h+.018,z},r*.7,r*.7,h*.8,false);x+=r+d.of(.03,.14);}
            stand(0,2.,.6);frame(0,2.,.6);
        }else if(type==27){layout="crates";const double x=1.25,z=.55;const auto c=[&](double a,double e,double y,double w,double h,double l,double t){goods([&](Build& k){civ::ShoreUse::crate(k,x+a,y,z+e,w,h,l,t);});};
            c(-.62,.05,0,.95,.55,.7,.06);c(.45,-.05,0,.9,.5,.72,-.12);c(-.5,.02,.555,.8,.45,.6,.22);c(1.25,.35,0,.55,.36,.45,.5);lean(0,2.9,1.2);frame(0,2.9,1.2);
        }else if(type==28){layout="barrels";for(const auto& q:{P{.35,0,.55},P{1.02,0,.73},P{.85,0,.03+.3}}){const size_t k_=b.all.size();goods([&](Build& k){civ::ShoreUse::barrel(k,q.x,0,q.z);});if(plot.sx!=0||plot.sz!=0)lift(k_,b.all.size(),rise(q.x,q.z,1.4,1.1));}frame(0,1.4,1.1);
        }else if(type==29){layout="sacks";for(int i=0;i<6;++i){const double t=d.of(-.2,.2),e=d.of(-.06,.06);b.put(Oval,{.45+.5*(i%3)+(i>2?.22:0),.15+(i>2?.25:0),.4+e},{.31,.16,.21},Cloth,t);}lean(0,1.95,.8);frame(0,1.95,.8);
        }else if(type==30){layout="baskets";for(int i=0;i<4;++i){const size_t k_=b.all.size();const double x=.22+.42*i+d.of(-.03,.03),z=.35+d.of(-.12,.12);b.loft(0,.34,{x,z,.14,.14,.07},{x,z,.19,.19,.09},Timber);b.loft(.30,.36,{x,z,.17,.17,.08},{x,z,.165,.165,.08},i%2?Pale:Sage);b.tube({x-.17,.33,z},{x,.78,z},{x+.17,.33,z},.012,Timber);if(plot.sx!=0||plot.sz!=0)lift(k_,b.all.size(),rise(x,z,1.7,.7));}frame(0,1.7,.7);
        }else if(type==26){layout="drain";      // an iron grate in the paving, one body for the city's tree. Along x, tilted by plot.sx like the way; no foundation, nothing fitted to the ground
            const double g=plot.sx,k=std::sqrt(1+g*g);const auto iron=[&](double x,double z,double hx,double hz,double lo,double hi,int m){Solid q;q.kind=Box;q.mat=m;q.u=P{1,g,0}*(1/k);q.w={0,0,1};q.v=P{-g,1,0}*(1/k);q.c={x,g*x+(lo+hi)/2,z};q.h={hx*k,(hi-lo)/2/k,hz};b.all.push_back(q);};
            iron(.30,.185,.29,.17,-.05,.004,2);for(int e:{-1,1}){iron(.30,.185+e*.165,.30,.02,-.05,.012,3);iron(.30+e*.28,.185,.02,.146,-.05,.0115,3);}for(int i=0;i<7;++i)iron(.09+.07*i,.185,.014,.146,-.05,.010,3);
            plot.w=.6;plot.d=.37;block[0]=0;block[1]=.6;block[2]=0;block[3]=.37;pads.push_back({0,.6,0,.37,0});foot();
        }else{layout="shed";const double W=4.2,D=3.4;wall(0,W,.5,.12,-.4,2.25,{{1.5,2.5,.02,2.05,2}},Timber);wall(0,W,.5+D-.3,.12,-.4,2.25,{},Timber);b.box(-.0,.12,-.4,2.25,.56,D+.14,Timber);b.box(W-.12,W,-.4,2.25,.56,D+.14,Timber);{Ship h{3.2,W/2+.15,1.9,2.2,-.5,.5,true};In g(b,{W/2,0,.5+D/2-.15},0);shell(h,0);}const Ship h{3.2,W/2+.15,1.9,2.2,-.5,.5,true};for(int e:{-1,1}){In g(b,{W/2,0,.5+D/2-.15},0);const Fn in=[&](double y){return std::max(0.,half(h,.5*e,y)-.08);},ou=[&](double y){return half(h,.5*e,y)+.02;};face(0,e*(D/2-.15),.1,2.2,crown(h,.5*e)-.08,in,ou,{},Timber);}
            {In g(b,{W/2,0,1.8},0);room({0,0,0},"shed");}frame(-.5,W+.5,D+1);}
    }
    void whole(double L,double B){Own own(*this);const Ship h{L,B,4.3,2.75,-1,1,true};const int m=cols(h)/2;upturned(L,B,4.3,-1,1,1,{{-1,m,2},{1,m,2},{-1,m-1,1},{1,m-1,1},{-1,m+1,1},{1,m+1,1}});}
    void half2(double L,double B,int door){Own own(*this);upturned(L*1.35,B,4.6,-.06,1,door,{{-1,1,1},{1,1,1}});}
    void done(){if(std::string(layout)=="court ring"||std::string(layout)=="shared court"){const double s=std::string(layout)=="court ring"?19.9:15;block[2]+=s;block[3]+=s;}else{block[0]=-plot.w/2;block[1]=plot.w/2;block[2]=0;block[3]=plot.d;}finish();}

    // ==== THE LOWER SIDE ==========================================================================================================
    // Level blocks on land that falls away behind them (plot.low metres at the back). No bare wall: rows of vaulted rooms with doors of their own to the lower side, each row's roof the terrace of the one above,
    // outside stairs from terrace to terrace, and beside the block a lane of steps from the street down to the lower ground. Under 3.3 m: planted terraces instead of rooms.
    static constexpr double RowT=5.2;double lowFrom=4,lowEnd=0,brought[4]={0,0,0,0};      // brought: the ground the block brings, lane and lower yard included
    double sunk(double z)const{return lowEnd>0?plot.low*std::clamp((z-lowFrom)/(lowEnd-lowFrom),0.,1.):0;}
    void foot(){
        std::copy(block,block+4,brought);const double low=plot.low;if(low<.6||plot.sx!=0||plot.sz!=0)return;
        const int N=int(low/3.3);bool strip=false;if(!N)for(const Way& w:doors)strip|=std::abs(w.at.z-block[3])<2.6;      // strip: doors at the back need level ground before them, joined to the lane
        const double X0=block[0]-((plot.streets&8)||std::string(layout)=="shared court"?3:0),X1=block[1]+(plot.streets&2?3:0),E=block[3]+(strip?2.2:.2);const int k0=std::max(1,int(std::ceil(low/1.1)));const double H=N?low/N:0,step=1.7;lowEnd=E+(N?N*RowT:std::max(k0*step,strip?7.5:0.));lowFrom=strip?E:4;
        pads.insert(pads.begin(),{X0,X1,0,E,0});
        for(int k=1;k<=N;++k){pads.push_back({X0,X1,E+(k-1)*RowT,E+k*RowT,-k*H});cellars(X0,X1,E+(k-1)*RowT,-k*H,H,low-k*H,k%2?-1:1,k);}
        if(!N){for(int i=1;i<=k0;++i)pads.push_back({X0,X1,E+(i-1)*step,i==k0?lowEnd:E+i*step,-low*i/k0});for(int i=0;i<k0;++i){const double z=E+i*step;bound({X0,0,z},{X1,0,z});if(i)lowBed(X0+.6,X1-.6,z-1.1,z-.18,-low*i/k0,.4);}for(double x:{X0,X1})bound({x,0,E},{x,0,lowEnd});}
        // the lane of steps
        const double a=X1+.35,c=X1+2.65;pads.push_back({X1,X1+3,0,lowEnd,0});const int m=std::max(1,int(std::ceil(low/.175/8))),s=std::max(1,int(std::ceil(low/m/.175-1e-9)));const double g=low/m,flat=.3*s;double from=0;
        for(int i=0;i<=m;++i){const double z=i<m?lowFrom+std::round((lowEnd-lowFrom)*i/m*2)/2:lowEnd,y=-g*i;b.box(c,X1+3,-low-.6,std::max(y,-sunk(from))+1.05,from,i<m?z+flat:z,Quarry);if(i==m)break;pads.push_back({X1,X1+3,z,lowEnd,y-g});for(int j=0;j+1<s;++j)b.box(X1+.02,c+.03,y-g-.2,y-g*(j+1)/s,z+.3*j,z+.3*(j+1)+.02,Ashlar);from=z+flat;}
        b.box(X1,a,-low-.6,strip?-.05:1.05,0,E,Quarry);if(strip){b.box(X1,a,-.1,1.05,0,E-1.7,Quarry);b.box(X1,a,-.1,1.05,E-.4,E,Quarry);}b.box(X0-.35,X0,-low-.6,1.05,0,E,Quarry);for(double z=3;z<E-1;z+=3.6){b.box(a-.02,a+.12,-low-.6,.7,z-.3,z+.3,Ashlar);b.box(X0-.47,X0-.33,-low-.6,.7,z-.3,z+.3,Ashlar);}b.box(X1-.05,a+.05,1.05,1.15,0,strip?E-1.7:E,Ashlar);b.box(X0-.4,X0+.05,1.05,1.15,0,E,Ashlar);
        pads.push_back({X0,X1+3,lowEnd,lowEnd+3.2,-low});brought[0]=X0-.35;brought[1]=X1+3;brought[2]=std::min(0.,block[2]);brought[3]=lowEnd+3.2;
    }
    void cellars(double x0,double x1,double z,double y,double H,double under,int e,int row){      // one row of vaults; e: the end where its stair goes up
        Own own(*this);--houses;In f(b,{0,y,z},0);const double T=RowT;const int n=std::max(2,int(std::lround((x1-x0)/4.8)));const double w=(x1-x0)/n,h=(w-.5)/2,rise=std::clamp(H-2.65,.45,h),sp=H-.45-rise,len=run(H),xe=e<0?x0:x1;const double s0=std::min(xe-e*.35,xe-e*(2.3+len)),s1=std::max(xe-e*.35,xe-e*(2.3+len));
        slab(x0,x1,.1,T-.05,.1,.3,Lime);b.box(x0,x1,-.5,H-.2,0,.4,Quarry);b.box(x0,x1,H-.2,H,0,T,Ashlar);
        for(int i=0;i<=n;++i){const double x=x0+i*w;if(i==0||i==n){b.box(i?x-.5:x-.03,i?x+.03:x+.5,-under-.6,H,.1,T,Quarry);b.box(i?x-.32:x,i?x:x+.32,H,H+1.05,-.15,T,Quarry);continue;}{In g(b,{x,0,0},-M_PI/2);wall(.38,T-.5,0,.5,-.5,sp,{{T/2-.5,T/2+.45,.1,2.15,2}},Quarry);}b.box(x-.32,x+.32,-.5,sp,T-.55,T+.06,Ashlar);}
        const char* use[4]={"storeroom","workshop","wash house","cellar"};for(int i=0;i<n;++i){const double cx=x0+(i+.5)*w;b.arch(cx,T/2+.18,sp,H-.2,w/2,T/2-.2,h,rise,Kit::Round,Brick);
            const Fn in=[=](double v){return v<=sp?h:h*std::sqrt(std::max(0.,1-(v-sp)*(v-sp)/(rise*rise)));},ou=[=](double v){return in(v)+.14;};const double dx=-h*.45;const bool covered=cx+dx+.6>s0&&cx+dx-.6<s1;
            std::vector<Hole> q;if(!covered)q.push_back({dx-.55,dx+.5,.1,2.2,2,-1});if(!covered||cx-h>s1||cx+h<s0)q.push_back({.35,h-.35,.95,2.1,1});if(rise>1.1)q.push_back({-h*.45,h*.45,sp+.1,sp+rise*.72,1});for(Hole& v:q){v.x0+=cx;v.x1+=cx;}face(cx,T-.3,.14,.1,sp+rise-.02,in,ou,q,Timber);
            room({cx,.1,T/2},use[(i+row)%4]);}
        const double la=e<0?x0+.35:x1-1.65,lb=la+1.3;flight({xe-e*(1.65+len),0,T+.75},e*M_PI/2,H,1.1,Ashlar);b.box(la,lb,H-.2,H,T-.02,T+1.3,Ashlar);b.box((la+lb)/2-.15,(la+lb)/2+.15,-.5,H-.2,T+.95,T+1.25,Ashlar);rail({la+.03,H,T+1.24},{lb-.03,H,T+1.24});{const double x=e<0?la+.05:lb-.05;rail({x,H,T+.05},{x,H,T+1.24});const double q=e<0?lb:la-.15;b.box(q,q+.15,H-.2,H+1.05,T-.3,T+.27,Quarry);}
        b.box(x0+.3,la,H,H+1.05,T-.3,T,Quarry);b.box(lb,x1-.3,H,H+1.05,T-.3,T,Quarry);room({(x0+x1)/2,H,T-1.6},"open court",true);
    }

    // ==== LAMPS ===================================================================================================================
    // Real bodies; the engine takes light and strength from their size (civ-city.cpp, lampsOf: 2,500 cd/m2). Sizes after civ/light/night-rules.md: about 180 lm at a door, 2.3 m up; a room about 550 lm.
    double lit=.35;int doorLamps=0,roomLamps=0,darkDoors=0;std::vector<P> lampAt;std::vector<std::pair<P,double>> hang;struct Hung {P top,low;size_t shade;};std::vector<Hung> hung;      // hung: every lamp of light(): where its rod starts in wall or ceiling, where it ends, first body of its shade; prove.cpp checks both ends
         // lit: share of the rooms with a burning lamp
    void hood(P c,double r){b.dome(c.x,c.z,c.y-r*.35,c.y+r*1.45,r*2.1,r*1.8,r*.16,Bronze);b.drum(c.x,c.z,c.y+r*1.35,c.y+r*1.9,r*.5,r*.5,Dark);b.drum(c.x,c.z,c.y+r*.7,c.y+r*1.35,r*.42,r*.42,Bone);b.put(Oval,c,{r*.85,r,r*.85},Lamp);lampAt.push_back(out(c));}
    void light(){
        bare=b.all.size();const auto F=floors(*this);std::vector<P> size;for(const Solid& q:b.all)size.push_back(q.reach());
        const auto hit=[&](P p,double up){for(size_t i=0;i<bare;++i){const Solid& q=b.all[i];const P e=size[i];if(std::abs(p.x-q.c.x)>e.x||std::abs(p.z-q.c.z)>e.z||q.c.y+e.y<p.y||q.c.y-e.y>p.y+up)continue;for(double y=0;y<=up;y+=.1)if(within(q,p+P{0,y,0}))return true;}return false;};
        const auto open_=[&](P p){return !hit(p+P{0,1.9,0},7.5);};      // nothing overhead: outside
        for(const Way& w:doors){const P t{w.n.z,0,-w.n.x};const bool A=open_(w.at+w.n*1.1),B=open_(w.at-w.n*1.1);if(A==B)continue;const P n=A?w.n:w.n*-1.;bool done=false;
            for(double side:{1.,-1.})for(double off:{.32,.5}){if(done)break;const P base=w.at+t*(side*(w.w/2+off))+P{0,2.3,0};double q=1.7;while(q>-.5&&!hit(base+P{0,.14,0}+n*q,.02))q-=.02;if(q<=-.5||q>1.5)continue;const P wall_=base+n*q,c=wall_+n*.2;if(hit(c-P{0,.1,0},.3))continue;b.rod(wall_-n*.04+P{0,.14,0},c+P{0,.14,0},.012,Dark);b.rod(c+P{0,.14,0},c+P{0,.08,0},.012,Dark);hung.push_back({wall_-n*.04+P{0,.14,0},c+P{0,.08,0},b.all.size()});hood(c,.047);done=true;}
            if(!done&&std::getenv("FRESH_WHY")){const P e=w.at+n*.8;std::fprintf(stderr,"dark door at %.2f %.2f %.2f out %.1f %.1f wide %.2f\n",e.x,e.y,e.z,n.x,n.z,w.w);}++(done?doorLamps:darkDoors);}
        for(const auto& [at,up]:hang){b.rod(at+P{0,.09,0},at+P{0,up,0},.012,Dark);hung.push_back({at+P{0,up,0},at+P{0,.09,0},b.all.size()});hood(at,.06);++doorLamps;}      // under an arch or a vault, on a rod of this length
        for(const auto& f:F)if(f.hx>0&&f.hasLamp&&f.high>2.35&&d.odds(lit)){double top=f.high-.04;while(top<f.high+.03&&!hit(f.at+P{0,top,0},0))top+=.002;double deep=0;while(deep<.06&&hit(f.at+P{0,top+deep,0},0))deep+=.002;top+=std::min(.03,deep/2);      // ends in the middle of the ceiling, at most 3 cm deep: hull plates are only 28 mm thick
            b.rod(f.at+P{0,top,0},f.lamp+P{0,.13,0},.01,Dark);hung.push_back({f.at+P{0,top,0},f.lamp+P{0,.13,0},b.all.size()});hood(f.lamp,.082);++roomLamps;}
    }
    void finish(){foot();if(lit>0)light();seams=settle(b.all,[&](double x,double z){return height(x,z);});}
};
}
