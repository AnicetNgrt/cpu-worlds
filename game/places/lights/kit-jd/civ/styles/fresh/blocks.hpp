#pragma once
// Whole blocks on real plots: the layout follows from size, slope and streets; the die only sets widths and details.
// Plot: x -w/2..w/2, z 0..d, front street along z = 0. Ground before building: y = sx x + sz z. A block is turned so that it climbs away from its front (sz >= 0).
// Every house stands on a level piece of ground (Pad). Between pads and slope: walls that hold the earth, with a parapet where one could fall, and steps.
#include "floors.hpp"
#include "homes.hpp"
#include "seams.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
namespace civ::fresh {
struct Plot {double w,d,sx,sz;int streets;double low=0;};            // streets: 1 front, 2 right, 4 back, 8 left; low: metres the land lies lower behind a level block
struct Pad {double x0,x1,z0,z1,y,r=0;};                              // r > 0: half ring of six straight bays behind (x0, z0)
struct Blocks:Homes {
    using Homes::Homes;virtual ~Blocks()=default;
    Plot plot{0,0,0,0,1};std::vector<Pad> pads;const char* layout="";int seams=0;
    static double bayRadius(double x,double z){const double a=std::atan2(z,x),s=M_PI/6,m=(std::floor(a/s)+.5)*s;return std::hypot(x,z)*std::cos(a-m);}      // distance as the straight bays of a half ring see it
    double plane(double x,double z)const{return plot.sx*x+plot.sz*z;}
    double height(double x,double z)const{for(size_t i=pads.size();i--;){const Pad& p=pads[i];if(p.r>0?z>=p.z0&&bayRadius(x-p.x0,z-p.z0)<p.r:x>=p.x0&&x<=p.x1&&z>=p.z0&&z<=p.z1)return p.y;}return plane(x,z)-sunk(z);}
    double before(P p)const{const P q=out(p);return plane(q.x,q.z);}
    void pad(P a,P c,double y){const P p=out(a),q=out(c);pads.push_back({std::min(p.x,q.x),std::max(p.x,q.x),std::min(p.z,q.z),std::max(p.z,q.z),y});}
    // Wall along a..c on the border of two levels. tall > 0: at least so high over the higher side. gap: left open, g0..g1 metres from a.
    void bound(P a,P c,double tall=0,double g0=0,double g1=0,int m=Quarry){if(later()&&m==Quarry)m=(uint64_t(plot.w*1000)*7+uint64_t(plot.d*1000)*3)%5<3?int(Ashlar):int(Granite);      // walls are laid of stones with joints; one kind for a whole plot
        const P u=(c-a).unit(),n{u.z,0,-u.x};const double l=(c-a).size();std::vector<double> cut{0,l};if(g1>g0){cut.push_back(g0);cut.push_back(g1);}std::sort(cut.begin(),cut.end());
        for(size_t k=0;k+1<cut.size();++k){const double A=cut[k],B=cut[k+1];if(B-A<.05||(g1>g0&&A>=g0-.01&&B<=g1+.01))continue;const bool laid=later()&&tall>0;Dice r(uint64_t(std::llround((out(a).x+900)*61))*7919+uint64_t(std::llround((out(a).z+900)*53))*31+k);const int N=std::max(1,int(std::ceil((B-A)/(laid?1.7:2.4))));
            for(int i=0;i<N;++i){const double s=A+(B-A)*i/N,e=A+(B-A)*(i+1)/N;double lo=1e9,hi=-1e9,drop=0;for(int j=0;j<=6;++j){const P p=a+u*(s+(e-s)*j/6);const P q=out(p+n*.3),r=out(p-n*.3);const double y0=height(q.x,q.z),y1=height(r.x,r.z);lo=std::min({lo,y0,y1});hi=std::max({hi,y0,y1});drop=std::max(drop,std::abs(y0-y1));}
                if(drop<.22&&tall<=0)continue;const double top=hi+std::max(tall,drop>.5?1.05:.14)+(laid?r.of(-.05,.04):0.);const P m0=a+u*((s+e)/2);const double hw=(e-s)/2;const bool X=std::abs(u.x)>.5;b.box(m0.x-(X?hw:.18),m0.x+(X?hw:.18),lo-.5,top,m0.z-(X?.18:hw),m0.z+(X?.18:hw),m);
                if(laid)for(double q=s+.01;q<e-.06;){double g=q+(m==Ashlar?r.of(.38,.85):r.of(.28,.68));if(e-g<.16)g=e-.01;const double L=(g-q)/2-.004,at=(q+g)/2,h=m==Ashlar?r.of(.055,.085):r.of(.07,.115),t=m==Ashlar?r.of(.195,.225):r.of(.18,.215),k_=std::min(L,t),o=r.of(-.015,.015);      // the last row: flat slabs on a dressed wall, broken stones on a rough one, bedded in
                    const P p=a+u*at+n*o;const double cu=k_*(m==Ashlar?r.of(.04,.14):r.of(.08,.26)),f=m==Ashlar?r.of(.93,.99):r.of(.88,.97);const Sec lo_=X?Sec{p.x,p.z,L,t,cu}:Sec{p.x,p.z,t,L,cu},hi_=X?Sec{p.x,p.z,L*f,t*f,cu}:Sec{p.x,p.z,t*f,L*f,cu};b.loft(top-.05,top+h-.03,lo_,hi_,m==Ashlar?int(Granite):r.odds(.5)?int(Quarry):int(Granite));q=g;}}}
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
            for(int k=0;k<up;++k)for(int j=0;j<wide;++j){const double x=(j-(wide-1)/2.)*(2*R+.4),z=k*S+2.2,L=plane(x,z-1.1);pads.push_back({x-R-.2,x+R+.2,z-2.2,z+.02,L});pads.push_back({x,x,z,z,L,R-.15});}
            for(int k=0;k<up;++k){const double z=k*S+2.2;for(int j=0;j<wide;++j){const double x=(j-(wide-1)/2.)*(2*R+.4),L=plane(x,z-1.1);{In g(b,{x,L,z},0);arcs({0,0,0},6,R,0,M_PI/6,6,3,1,-1,false,true);for(int e:{-1,1})rail({e*6.2,3.15,.12},{e*(R-.15),3.15,.12});for(int e:{-1,1})lowBed(e*2.6-1.5,e*2.6+1.5,2.6,3.8,0,.5);room({0,0,1},"open court",false);rooms.back().outside=true;}}
                const double W=plot.w/2;bound({-W,0,z-2.2},{W,0,z-2.2});for(int e:{-1,1})bound({e*W,0,z-2.2},{e*W,0,z},0,.3,1.9);}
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
        for(size_t i=0;i<=n;++i){const double p=L[i?i-1:0],q=L[std::min(n-1,i)],lo=std::min(p,q),hi=std::max(p,q);{In g(b,{0,lo,f},0);side(x[i],false,T,hi-lo,i==0?1:i==n?-1:0);}if(steep)bound({x[i],0,0},{x[i],0,f});if(garden>0&&(endWalls||(i>0&&i<n)))bound({x[i],0,f+Deep},{x[i],0,f+Deep+garden},1.8,0,0,Brick);}
        for(size_t i=0;i<n;++i){if(steep)bound({x[i],0,0},{x[i+1],0,0},0,1.,2.8);if(garden>0){bound({x[i],0,f+Deep+garden},{x[i+1],0,f+Deep+garden},1.8,0,0,Brick);yard(x[i],x[i+1],f+Deep,f+Deep+garden,L[i]+up,"garden");}}
        return f+Deep+garden;
    }
    std::vector<double> widths(double w){const int n=std::max(1,int(w/8.6));std::vector<double> l;double s=0;for(int i=0;i<n;++i){l.push_back(d.of(8.5,9.5));s+=l.back();}const double k=std::min(9.8,w/n)*n/s;for(double& q:l)q=std::max(8.4,q*k);return l;}
    static double sum(const std::vector<double>& l){double s=0;for(double q:l)s+=q;return s;}
    void gateWall(P a,P c,bool gate){                                // garden wall between two buildings
        const P u=c-a;const double l=std::hypot(u.x,u.z);In f(b,{(a.x+c.x)/2,a.y,(a.z+c.z)/2},std::atan2(-u.z,u.x));std::vector<Hole> h;if(gate)h={{-.8,.8,0,2.15,2}};wall(-l/2,l/2,0,.36,-.5,2.6,h,Brick);b.box(-l/2,l/2,2.6,2.7,-.22,.22,Ashlar);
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
    void shipBlock(){
        const double sx=std::abs(plot.sx),sz=plot.sz,B=3.75,Lr=9.5,S=2*B+.36;const int n=std::max(2,int(plot.w/S));
        const auto row=[&](double f,const double* force,double back){                                    // slices side by side, each at the height of its own door
            std::vector<double> L;for(int i=0;i<n;++i)L.push_back(force?*force:before({(i+.5)*S-1.6,0,0}));for(int i=0;i<n;++i)pad({i*S,0,0},{(i+1)*S,0,f+Lr+back},L[size_t(i)]);
            for(int i=0;i<n;++i){Own own(*this);In g(b,{(i+.5)*S,L[size_t(i)],f+Lr/2},0);std::vector<Cut> c;const int m=cols({Lr,B,4.3,2.75,-.5,.5,true})/2;if(i==0&&!sx)c.push_back({-1,m,1});if(i==n-1&&!sx)c.push_back({1,m,1});upturned(Lr,B,4.3,-.5,.5,2,c);}
            return L;};
        if(sx>.04){layout="stepped row";const double f=1.9,g=std::min(plot.d,18.)-f-Lr;plot.d=f+Lr+g;plot.w=n*S;In a(b,{-plot.w/2,0,0},0);const auto L=row(f,nullptr,g);
            for(int i=0;i<=n;++i){if(i==0||i==n){const double x=i?n*S+.2:-.2;bound({x,0,0},{x,0,f+Lr/2});bound({x,0,f+Lr/2},{x,0,f+Lr+g},1.9,0,0,SheetSlate);continue;}bound({i*S,0,0},{i*S,0,f+.2*Lr});bound({i*S,0,f+.8*Lr},{i*S,0,f+Lr+g},1.9,0,0,SheetSlate);}for(int i=0;i<n;++i){bound({i*S,0,0},{(i+1)*S,0,0},0,S/2-2.5,S/2-.7);bound({i*S,0,f+Lr+g},{(i+1)*S,0,f+Lr+g},1.9,0,0,SheetSlate);yard(i*S,(i+1)*S,f+Lr,f+Lr+g,L[size_t(i)],"yard");}
        }else if(sz>.02){                                            // slices along the street, a shut yard behind them, whole ships lying along the contour above it
            layout="ships on the hill";plot.w=n*S;const double y=3.4,z1=.35+Lr+y,lane=2.8,L1=plane(0,0),W=plot.w,L2=plane(0,z1+lane/2);In a(b,{-W/2,0,0},0);row(.35,&L1,y);plot.d=z1+lane+8.8+1.;pad({0,0,z1},{W,0,plot.d},L2);
            bound({0,0,z1},{W,0,z1});for(double x:{-.2,W+.2}){bound({x,0,0},{x,0,.35+Lr/2});bound({x,0,.35+Lr/2},{x,0,z1},2.2,0,0,SheetSlate);bound({x,0,z1},{x,0,plot.d},0,lane/2-.7,lane/2+.7);}bound({0,0,plot.d},{W,0,plot.d});{In g(b,{0,L1,0},0);room({W/2,0,.35+Lr+1.5},"yard",true);}
            const int k[4]={Upturned,OnKeel,Stacked,Upturned};const int m=std::max(1,int(W/18.2)),r=int(d.of(0,3.999));for(int i=0;i<m;++i){In g(b,{W*(i+.5)/m,L2,z1+lane+4.4},M_PI/2);ship(k[(r+i)%4]);}
        }else{{In g(b,{0,0,18.8},0);shipPlace();}layout=plan==0?"yard with corner":plan==1?"working yard":"ship across the yard";for(int i:{2,3})block[i]+=18.8;finish();return;}
        done();
    }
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
        for(int i=0;i<=n;++i){const double x=x0+i*w;if(i==0||i==n){const double q=i?x-.5:x;b.box(q,q+.5,-under-.6,H,.1,T,Quarry);b.box(i?x-.32:x,i?x:x+.32,H,H+1.05,-.15,T,Quarry);continue;}{In g(b,{x,0,0},-M_PI/2);wall(.38,T-.5,0,.5,-.5,sp,{{T/2-.5,T/2+.45,.1,2.15,2}},Quarry);}b.box(x-.32,x+.32,-.5,sp,T-.55,T+.06,Ashlar);}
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
